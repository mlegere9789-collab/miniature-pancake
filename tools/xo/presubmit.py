#!/usr/bin/env python3
"""presubmit: the author's mandatory self-check. Fails closed: any failure -> exit 1, one line per failure.

    tools/xo/presubmit.sh [--manifest tools/xo/batch.json] [--worktree DIR] [--integration-ref REF] [--base REF]
                          [--test-binary PATH] [--skip N[,N...]] [--legacy-ok]

See tools/xo/README.md for the manifest schema and the conventions (clause tags, d8lint annotations).
Standard library only (python 3.9).
"""
import argparse
import glob
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.realpath(__file__))
sys.path.insert(0, HERE)
import lint_cpp  # noqa: E402
from xo_common import (EXTRA_RE, find_body, gate_decision, git, git_out, load_register, register_checks, run,  # noqa: E402
                       strip_cpp, test_functions)

CHECKS = {1: "register", 2: "row-test linkage", 3: "clause coverage", 4: "no weakened tests", 5: "portability lint",
          6: "mutation gate", 7: "merge dry-run + split ids", 8: "oracle independence"}
TEST_PATH_RE = re.compile(r"(^|/)(tests?|test_data|testdata)/|_tests?\.(cpp|h|py|sh)$|(^|/)test_[^/]*\.(cpp|h|py)$")
ASSERT_TOK_RE = re.compile(r"\bCheck\s*\(|\bassert\s*\(|\bD8_EXTRA_TEST\b|\bRunTest\s*\(|\bEXPECT\w*|\bASSERT\w*|\bREQUIRE\b|"
                           r"\bCHECK\b|\bFAIL\b|\bfail\s*=|\bself\.assert|\bgrep\b|\bexit\s+[1-9]|\bTEST_?CASE\b")
TOL_TOK_RE = re.compile(r"\btol\w*|\beps\w*|\brel\w*|\babs\w*|threshold|\bwithin\b|\bNear\s*\(|\bApprox\w*|[0-9]e-[0-9]+", re.I)
SKIP_TOK_RE = re.compile(r"\bSKIP\w*|\bskip\w*|\bDISABLED\w*|\bGTEST_SKIP|#\s*if\s+0\b|\bif\s*\(\s*false\s*\)|\bxfail|\bTODO_SKIP", re.I)
CLAUSE_TAG_RE = r"//\s*clause:\s*%s\s+%s(?![\w.\-])"


class Report:
    def __init__(self):
        self.fails = []
        self.warns = []
        self.skips = []
        self.ok = {}

    def fail(self, check, subject, msg):
        line = "FAIL [%d %s] %s: %s" % (check, CHECKS[check], subject, msg)
        self.fails.append(line)
        print(line, flush=True)

    def warn(self, check, subject, msg):
        line = "WARN [%d %s] %s: %s" % (check, CHECKS[check], subject, msg)
        self.warns.append(line)
        print(line, flush=True)

    def info(self, check, msg):
        print("INFO [%d %s] %s" % (check, CHECKS[check], msg), flush=True)

    def done(self, check, nfail_before):
        status = "PASS" if len(self.fails) == nfail_before else "FAIL"
        self.ok[check] = status
        print("%s check %d: %s" % (status, check, CHECKS[check]), flush=True)


# ------------------------------------------------------------------------------------------------ manifest
def load_manifest(path, rep):
    try:
        m = json.load(open(path, encoding="utf-8"))
    except (OSError, ValueError) as e:
        print("FAIL manifest %s unreadable: %s" % (path, e))
        sys.exit(1)
    errs = []
    for k in ("batch_id", "branch", "rows"):
        if k not in m:
            errs.append("missing top-level key '%s'" % k)
    seen = set()
    for i, r in enumerate(m.get("rows", [])):
        rid = r.get("id", "<row %d>" % i)
        if not isinstance(r, dict) or "id" not in r:
            errs.append("rows[%d] has no id" % i)
            continue
        if rid in seen:
            errs.append("duplicate row id %s" % rid)
        seen.add(rid)
        if not r.get("tests"):
            errs.append("%s: tests[] empty" % rid)
        if not r.get("gate_files"):
            errs.append("%s: gate_files[] empty" % rid)
        for c in r.get("clauses", []) or []:
            if not isinstance(c, dict) or not c.get("id") or not str(c.get("text", "")).strip():
                errs.append("%s: every clause needs an id and a non-empty text" % rid)
    if errs:
        for e in errs:
            print("FAIL manifest %s: %s" % (path, e))
        sys.exit(1)
    return m


# ------------------------------------------------------------------------------------------------ helpers
def changed_files(wt, base):
    """(added_paths, modified_paths, deleted_paths) between base and the worktree (committed + uncommitted + untracked)."""
    added, modified, deleted = set(), set(), set()
    out = git_out(["diff", "--name-status", "--no-renames", base], wt)
    for line in out.splitlines():
        st, _, p = line.partition("\t")
        (added if st.startswith("A") else deleted if st.startswith("D") else modified).add(p)
    for p in git_out(["ls-files", "--others", "--exclude-standard"], wt).splitlines():
        added.add(p)
    return added, modified, deleted


def added_line_numbers(wt, base, path, is_new):
    if is_new:
        try:
            n = open(os.path.join(wt, path), encoding="utf-8", errors="replace").read().count("\n") + 1
        except OSError:
            n = 0
        return set(range(1, n + 2))
    res = set()
    for line in git_out(["diff", "-U0", "--no-renames", base, "--", path], wt).splitlines():
        m = re.match(r"@@ -\d+(?:,\d+)? \+(\d+)(?:,(\d+))? @@", line)
        if m:
            start = int(m.group(1))
            cnt = int(m.group(2)) if m.group(2) is not None else 1
            res.update(range(start, start + cnt))
    return res


def scan_tests(wt):
    """{extra test name: (relpath, text)} for every D8_EXTRA_TEST under dino8-kernel/tests, plus the raw texts."""
    reg = {}
    texts = {}
    for f in glob.glob(os.path.join(wt, "dino8-kernel", "tests", "**", "*.cpp"), recursive=True):
        t = open(f, encoding="utf-8", errors="replace").read()
        texts[os.path.relpath(f, wt)] = t
        for m in EXTRA_RE.finditer(t):
            reg.setdefault(m.group(1), []).append(os.path.relpath(f, wt))
    return reg, texts


def literal_in_tree(wt, needle, subdirs):
    for sd in subdirs:
        rc, out, _ = run(["git", "grep", "-l", "-F", "-e", needle, "--", sd], cwd=wt, timeout=120)
        if rc == 0 and out.strip():
            return out.split()[0]
    return None


# ------------------------------------------------------------------------------------------------ checks
def check1(rep, wt, ctx):
    n0 = len(rep.fails)
    for name, ok, tail in register_checks(wt):
        if not ok:
            rep.fail(1, name, tail)
    rep.done(1, n0)


def row_test_sources(wt, test, reg, texts):
    """files that define test `test` (relative paths)."""
    if test.startswith("extra::"):
        return reg.get(test[len("extra::"):], [])
    hit = literal_in_tree(wt, '"%s"' % test, ["dino8-kernel/tests"]) or literal_in_tree(wt, test, ["dino8-kernel/tests"])
    return [hit] if hit else []


def check2(rep, wt, ctx):
    n0 = len(rep.fails)
    reg, texts = ctx["reg"], ctx["texts"]
    register = ctx["register"]
    for r in ctx["manifest"]["rows"]:
        rid = r["id"]
        row = register.get(rid)
        if row is None:
            rep.fail(2, rid, "row id not found in parity/register")
            continue
        acc = [a.get("test_id") for a in row.get("acceptance", []) or []]
        for t in r["tests"]:
            if t not in acc:
                rep.fail(2, rid, "test %s is in the manifest but not in the Register row's acceptance[]" % t)
            if t.startswith("extra::"):
                if t[7:] not in reg:
                    rep.fail(2, rid, "test %s is not registered by any D8_EXTRA_TEST in dino8-kernel/tests" % t)
                elif len(reg[t[7:]]) > 1:
                    rep.fail(2, rid, "test %s is registered %d times (%s)" % (t, len(reg[t[7:]]), ", ".join(reg[t[7:]])))
            else:
                hit = literal_in_tree(wt, t.replace("app/", "", 1) if t.startswith("app/") else t,
                                      ["dino8-kernel/tests", "dino8-app/tests"])
                if not hit:
                    rep.fail(2, rid, "test id %s is not found in dino8-kernel/tests or dino8-app/tests" % t)
        for t in acc:
            if t and t.startswith("extra::") and t[7:] not in reg:
                rep.fail(2, rid, "acceptance test %s of the Register row is not registered (the row could never be credited)" % t)
        if ctx.get("test_binary"):
            for t in r["tests"]:
                if t.startswith("extra::"):
                    env = dict(os.environ, DINO8_TEST_FILTER=t)
                    rc, out, err = run([ctx["test_binary"]], cwd=wt, env=env, timeout=900)
                    if rc != 0 or "FAILED:" in err or ("ok:" not in out):
                        rep.fail(2, rid, "local run of %s failed or ran nothing (exit %d)" % (t, rc))
    if not ctx.get("test_binary"):
        rep.info(2, "local run of the tests not requested (--test-binary): the XO's gate requires it before submission")
    rep.done(2, n0)


def check3(rep, wt, ctx):
    n0 = len(rep.fails)
    reg, texts = ctx["reg"], ctx["texts"]
    legacy = ctx["legacy"]
    noclause = []
    for r in ctx["manifest"]["rows"]:
        rid = r["id"]
        clauses = r.get("clauses") or []
        if not clauses:
            if legacy:
                noclause.append(rid)
            else:
                rep.fail(3, rid, "no clauses[] in the manifest (a row without a clause list cannot be checked)")
            continue
        # raw text segments in which a tag may stand: bodies of the row's tests, and the comment block just above them
        segs = []
        for t in r["tests"]:
            if t.startswith("extra::"):
                for rel in reg.get(t[7:], []):
                    text = texts[rel]
                    tf = test_functions(text).get(t[7:])
                    if not tf:
                        continue
                    _, _, b, e, d = tf
                    segs.append(text[b:e])
                    # the contiguous '//' or blank lines directly above the macro
                    lines = text[:d].split("\n")
                    blk = []
                    for ln in reversed(lines[:-1]):
                        if ln.strip().startswith("//") or not ln.strip():
                            blk.append(ln)
                        else:
                            break
                    segs.append("\n".join(reversed(blk)))
            else:
                for rel in row_test_sources(wt, t, reg, texts):
                    try:
                        segs.append(open(os.path.join(wt, rel), encoding="utf-8", errors="replace").read())
                    except OSError:
                        pass
        joined = "\n".join(segs)
        known = set()
        for c in clauses:
            cid = str(c["id"])
            known.add(cid)
            if not re.search(CLAUSE_TAG_RE % (re.escape(rid), re.escape(cid)), joined):
                rep.fail(3, rid, "clause %s has no tag '// clause: %s %s' inside the row's test function (or the comment block just above it)"
                         % (cid, rid, cid))
        for m in re.finditer(r"//\s*clause:\s*%s\s+([\w.\-]+)" % re.escape(rid), joined):
            if m.group(1) not in known:
                rep.warn(3, rid, "tag for clause '%s' which is not in the manifest clause list" % m.group(1))
    if noclause:
        rep.warn(3, "legacy manifest", "%d row(s) have no clause list, clause coverage NOT checked for them (first: %s)" % (len(noclause), noclause[0]))
    rep.done(3, n0)


def check4(rep, wt, ctx):
    n0 = len(rep.fails)
    base = ctx["base"]
    allow = {a.split(":")[0] for a in ctx["manifest"].get("allow_test_edits", [])}
    added, modified, deleted = ctx["changes"]
    for p in sorted(deleted):
        if TEST_PATH_RE.search(p):
            rep.fail(4, p, "test file deleted relative to the base")
    for p in sorted(modified):
        if not TEST_PATH_RE.search(p):
            continue
        if p in allow:
            rep.warn(4, p, "edit of a pre-existing test file allowed by manifest allow_test_edits; reviewer must read the diff")
            continue
        removed, plus = [], []
        for line in git_out(["diff", "-U0", "--no-renames", base, "--", p], wt).splitlines():
            if line.startswith("---") or line.startswith("+++"):
                continue
            if line.startswith("-"):
                removed.append(line[1:])
            elif line.startswith("+"):
                plus.append(line[1:])
        norm = lambda s: re.sub(r"\s+", "", s)  # noqa: E731
        plus_norm = [norm(x) for x in plus]
        for ln in removed:
            if not ln.strip():
                continue
            if (ASSERT_TOK_RE.search(ln) or TOL_TOK_RE.search(ln)) and norm(ln) not in plus_norm:
                kind = "assert/test line" if ASSERT_TOK_RE.search(ln) else "tolerance line"
                rep.fail(4, p, "pre-existing %s deleted or changed: '%s'" % (kind, ln.strip()[:100]))
        for ln in plus:
            if SKIP_TOK_RE.search(ln):
                rep.fail(4, p, "skip/disable token added to a pre-existing test file: '%s'" % ln.strip()[:100])
    rep.done(4, n0)


def check5(rep, wt, ctx):
    n0 = len(rep.fails)
    added, modified, _ = ctx["changes"]
    base = ctx["base"]
    files = sorted(p for p in (added | modified) if p.endswith(lint_cpp.CPP_EXT) and os.path.isfile(os.path.join(wt, p)))
    inc_dirs = ["dino8-kernel/include", "dino8-kernel/tests", "dino8-kernel/src", "dino8-app/src"]
    cache = {}
    for p in files:
        full = os.path.join(wt, p)
        text = open(full, encoding="utf-8", errors="replace").read()
        isnew = p in added
        for lvl, ln, msg in lint_cpp.lint_added_lines(p, text, added_line_numbers(wt, base, p, isnew)):
            (rep.fail if lvl == "FAIL" else rep.warn)(5, "%s:%d" % (p, ln), msg)
        if isnew:
            for ln, msg in lint_cpp.check_std_headers(full, wt, inc_dirs, cache):
                rep.fail(5, "%s:%d" % (p, ln), msg)
    # compile check: kernel sources only (the app needs Qt-free-but-large include sets that are built in CI)
    kernel = [os.path.join(wt, p) for p in files if p.startswith("dino8-kernel/")]
    others = [p for p in files if not p.startswith("dino8-kernel/")]
    if others:
        rep.info(5, "not compile-checked (outside dino8-kernel, built by CI): %d file(s), e.g. %s" % (len(others), others[0]))
    comps, notes = lint_cpp.detect_compilers()
    for n in notes:
        rep.info(5, n)
    if not comps:
        rep.fail(5, "toolchain", "no C++ compiler available: compile check cannot run (fail closed)")
    elif kernel:
        t0 = time.time()
        for lvl, rel, msg in lint_cpp.compile_check(kernel, wt, comps, []):
            rep.fail(5, rel, msg)
        rep.info(5, "compiled %d file(s) with %s in %.0f s" % (len(kernel), " and ".join(c[0] for c in comps), time.time() - t0))
    rep.done(5, n0)


def check6(rep, wt, ctx):
    n0 = len(rep.fails)
    for r in ctx["manifest"]["rows"]:
        rid = r["id"]
        gates = []
        for gf in r["gate_files"]:
            p = os.path.join(wt, gf)
            if not os.path.isfile(p):
                rep.fail(6, rid, "gate file %s does not exist" % gf)
                continue
            try:
                gates.append(json.load(open(p, encoding="utf-8")))
            except ValueError:
                rep.fail(6, rid, "gate file %s is not valid JSON" % gf)
        if not gates:
            continue
        ok, note = gate_decision(gates, r.get("own_mutants", 0), r.get("own_killed", 0))
        if not ok:
            rep.fail(6, rid, "mutation gate below policy (%s); need valid>=20 and >=90%%, or valid<20 and >=90%% with >=8 own mutants at >=90%%" % note)
    rep.done(6, n0)


def new_worktree(wt, ref):
    d = tempfile.mkdtemp(prefix="d8pre_wt_")
    rc, out, err = git(["worktree", "add", "--detach", d, ref], wt)
    if rc != 0:
        shutil.rmtree(d, ignore_errors=True)
        return None, (err or out).strip()
    return d, ""


def drop_worktree(wt, d):
    git(["worktree", "remove", "--force", d], wt)
    shutil.rmtree(d, ignore_errors=True)
    git(["worktree", "prune"], wt)


def base_ref(ctx):
    return ctx["base"]


def check7(rep, wt, ctx):
    n0 = len(rep.fails)
    iref = ctx["iref"]
    head = git_out(["rev-parse", "HEAD"], wt).strip()
    tmp, err = new_worktree(wt, iref)
    if not tmp:
        rep.fail(7, "merge dry-run", "cannot create a temporary worktree at %s: %s" % (iref, err))
        rep.done(7, n0)
        return
    try:
        rc, out, err = git(["merge", "--no-commit", "--no-ff", head], tmp, timeout=600)
        conf = git_out(["diff", "--name-only", "--diff-filter=U"], tmp).split()
        if conf:
            split = [c for c in conf if re.search(r"^parity/register/.*SPLIT\.jsonl$", c)]
            other = [c for c in conf if c not in split]
            for c in other:
                rep.fail(7, c, "merge conflict against %s that is not an auto-resolvable SPLIT.jsonl file" % iref)
            for c in split:
                rc2, o2, e2 = run([sys.executable, os.path.join(HERE, "merge3_jsonl.py"), c], cwd=tmp, timeout=120)
                if rc2 == 0:
                    rep.info(7, "%s conflicts against %s but merge3 resolves it row-by-row (the XO's integrate.py does the same)" % (c, iref))
                else:
                    rep.fail(7, c, "SPLIT.jsonl conflict that merge3_jsonl cannot resolve (same row changed differently on both sides): %s"
                             % (e2 or o2).strip()[:200])
        elif rc != 0 and "Already up to date" not in out:
            rep.fail(7, "merge dry-run", "git merge failed without conflicts: %s" % (err or out).strip()[:200])
        else:
            rep.info(7, "merge of HEAD onto %s is clean" % iref)
        git(["merge", "--abort"], tmp)
    finally:
        drop_worktree(wt, tmp)
    # split id uniqueness
    ids = []
    for r in ctx["manifest"]["rows"]:
        ids += list(r.get("split_rows", []) or [])
    ids += list(ctx["manifest"].get("split_rows", []) or [])
    if len(ids) != len(set(ids)):
        rep.fail(7, "split ids", "duplicate split row ids inside the manifest: %s" % sorted({i for i in ids if ids.count(i) > 1}))
    ids = sorted(set(ids))
    register = ctx["register"]
    # every row id that is new in the Register since the base must be declared in split_rows
    idpat = '"id": ?"D8-[^"]+"'
    rcb, outb, _ = run(["git", "grep", "-h", "-o", "-E", idpat, base_ref(ctx), "--", "parity/register"], cwd=wt, timeout=300)
    rch, outh, _ = run(["git", "grep", "-h", "-o", "-E", idpat, "HEAD", "--", "parity/register"], cwd=wt, timeout=300)
    if rcb != 0 or rch != 0:
        rep.fail(7, "register", "cannot read the Register ids at the base %s or at HEAD" % ctx["base"])
    else:
        base_ids = set(re.findall(r'"id": ?"([^"]+)"', outb))
        head_ids = set(re.findall(r'"id": ?"([^"]+)"', outh))
        declared = set(ids) | {r["id"] for r in ctx["manifest"]["rows"]}
        for rid in sorted(head_ids - base_ids - declared):
            rep.fail(7, rid, "row id is new in the Register since the base but is not declared in split_rows (or rows[])")
    if ids:
        pat = "|".join('"id": ?"%s"' % re.escape(i) for i in ids)
        rc, out, _ = run(["git", "grep", "-l", "-E", pat, iref, "--", "parity/register"], cwd=wt, timeout=300)
        if rc == 0 and out.strip():
            for i in ids:
                rc1, o1, _ = run(["git", "grep", "-l", "-E", '"id": ?"%s"' % re.escape(i), iref, "--", "parity/register"], cwd=wt)
                if rc1 == 0 and o1.strip():
                    rep.fail(7, i, "SPLIT row id already exists at %s (%s)" % (iref, o1.split()[0].split(":", 1)[-1]))
        own = ctx["manifest"].get("branch", "")
        nbr = 0
        # only branches that are not merged into the integration ref and do not contain this branch's HEAD can collide
        refs = git_out(["for-each-ref", "--no-merged", iref, "--no-contains", head, "--format=%(refname:short) %(objectname)",
                        "refs/remotes/origin/w0-*"], wt).splitlines()
        for line in refs:
            name, sha = line.split()
            if name.split("/", 1)[-1] == own or name == own or sha == head:
                continue
            nbr += 1
            rc, out, _ = run(["git", "grep", "-l", "-E", pat, name, "--", "parity/register"], cwd=wt, timeout=300)
            if rc == 0 and out.strip():
                mb = git_out(["merge-base", name, head], wt).strip()
                for i in ids:
                    rc1, o1, _ = run(["git", "grep", "-l", "-E", '"id": ?"%s"' % re.escape(i), name, "--", "parity/register"], cwd=wt)
                    if rc1 != 0 or not o1.strip():
                        continue
                    if mb:  # the id already existed in the shared history: the same row, not a collision
                        rc2, o2, _ = run(["git", "grep", "-l", "-E", '"id": ?"%s"' % re.escape(i), mb, "--", "parity/register"], cwd=wt)
                        if rc2 == 0 and o2.strip():
                            continue
                    rep.fail(7, i, "SPLIT row id collides with branch %s (%s)" % (name, o1.split()[0].split(":", 1)[-1]))
        rep.info(7, "%d split id(s) checked against %s and %d other origin/w0-* branch(es)" % (len(ids), iref, nbr))
    rep.done(7, n0)


def declared_names(texts):
    names = set()
    kw = {"if", "for", "while", "switch", "return", "sizeof", "catch", "defined", "static_cast", "const_cast", "reinterpret_cast",
          "dynamic_cast", "alignof", "decltype", "noexcept", "operator", "throw", "new", "delete", "assert"}
    for t in texts:
        for m in re.finditer(r"\b([A-Za-z_]\w*)\s*\(", strip_cpp(t)):
            if m.group(1) not in kw:
                names.add(m.group(1))
    return names


EXPECT_VAR_RE = re.compile(r"^(want\w*|expect\w*|exp(?:_\w+|\d\w*)?|ref(?:_\w+|\d\w*)?|oracle\w*|golden\w*|truth\w*|correct\w*|exact\w*)$", re.I)
INIT_RE = re.compile(r"\b(?:const\s+)?(?:auto|double|float|int|long|size_t|bool|unsigned|std::\w+(?:<[^;=]*>)?)\s*&?\s*(\w+)\s*(?:=|\{)\s*([^;]*);")


def check8(rep, wt, ctx):
    n0 = len(rep.fails)
    reg, texts = ctx["reg"], ctx["texts"]
    for r in ctx["manifest"]["rows"]:
        rid = r["id"]
        for t in r["tests"]:
            if not t.startswith("extra::"):
                continue
            for rel in reg.get(t[7:], []):
                text = texts[rel]
                tf = test_functions(text).get(t[7:])
                if not tf:
                    continue
                st = strip_cpp(text)
                body = st[tf[2]:tf[3]]
                hdrs = [h for k, h in lint_cpp.parse_includes(text) if k == '"' and "test_registry" not in h]
                htexts = []
                for h in hdrs:
                    hp = lint_cpp.resolve_project_header(h, os.path.join(wt, rel), wt,
                                                         ["dino8-kernel/include", "dino8-kernel/tests", "dino8-kernel/src"])
                    if hp:
                        htexts.append(open(hp, encoding="utf-8", errors="replace").read())
                under = declared_names(htexts)
                # helper functions defined in the test file itself are not 'under test'
                local_defs = {m.group(1) for m in re.finditer(r"\b(\w+)\s*\([^;{)]*\)\s*(?:const)?\s*\{", st[:tf[4]])}
                under -= local_defs
                for m in INIT_RE.finditer(body):
                    var, expr = m.group(1), m.group(2)
                    if not EXPECT_VAR_RE.match(var):
                        continue
                    called = sorted({c for c in re.findall(r"\b([A-Za-z_]\w*)\s*\(", expr) if c in under})
                    if called:
                        line = tf[0] + body[:m.start()].count("\n")
                        rep.warn(8, "%s %s:%d" % (rid, rel, line),
                                 "expected value '%s' is initialised by calling %s from the headers under test: is the oracle independent?"
                                 % (var, ", ".join(called)))
                # an expected-named variable handed to a function of the headers under test (output argument)
                for cm in re.finditer(r"\b([A-Za-z_]\w*)\s*\(([^;]*)\)\s*;", body):
                    if cm.group(1) in under:
                        for var in re.findall(r"(?<![\w.])&?\s*([A-Za-z_]\w*)\b(?!\s*\()", cm.group(2)):
                            if EXPECT_VAR_RE.match(var):
                                line = tf[0] + body[:cm.start()].count("\n")
                                rep.warn(8, "%s %s:%d" % (rid, rel, line),
                                         "expected value '%s' is filled in by %s() from the headers under test: is the oracle independent?"
                                         % (var, cm.group(1)))
    rep.done(8, n0)


# ------------------------------------------------------------------------------------------------ main
def main():
    ap = argparse.ArgumentParser(description="Dino 8 author presubmit (fails closed).")
    ap.add_argument("--manifest", default=None, help="batch manifest (default tools/xo/batch.json in the worktree)")
    ap.add_argument("--worktree", default=None, help="the author's worktree (default: git toplevel of the cwd)")
    ap.add_argument("--integration-ref", default="origin/claude/pdf-audit-i2bvwm")
    ap.add_argument("--base", default=None, help="merge base for the diff checks (default manifest.base, else merge-base with the integration ref)")
    ap.add_argument("--test-binary", default=None, help="dino8_kernel_tests binary: run each extra:: test of every row")
    ap.add_argument("--skip", default="", help="comma list of check numbers to skip (logged on the final line)")
    ap.add_argument("--only", default="", help="comma list of check numbers to run (all others skipped and logged)")
    ap.add_argument("--legacy-ok", action="store_true", help="manifest has no clauses (a batch from before the clause convention): WARN not FAIL")
    a = ap.parse_args()

    wt = a.worktree or git_out(["rev-parse", "--show-toplevel"], os.getcwd()).strip()
    if not wt:
        print("FAIL not inside a git worktree")
        return 1
    wt = os.path.abspath(wt)
    mpath = a.manifest or os.path.join(wt, "tools", "xo", "batch.json")
    rep = Report()
    manifest = load_manifest(mpath, rep)
    skip = {int(x) for x in a.skip.split(",") if x.strip()}
    if a.only.strip():
        skip |= set(CHECKS) - {int(x) for x in a.only.split(",") if x.strip()}
    base = a.base or manifest.get("base")
    if not base:
        base = git_out(["merge-base", "HEAD", a.integration_ref], wt).strip()
    if not base:
        print("FAIL cannot determine the merge base (give --base)")
        return 1
    print("presubmit: batch %s, branch %s, HEAD %s, base %s, integration %s, %d row(s)" % (
        manifest["batch_id"], manifest["branch"], git_out(["rev-parse", "--short", "HEAD"], wt).strip(), base[:8],
        a.integration_ref, len(manifest["rows"])), flush=True)
    reg, texts = scan_tests(wt)
    ctx = dict(manifest=manifest, base=base, iref=a.integration_ref, reg=reg, texts=texts, register=load_register(wt),
               changes=changed_files(wt, base), test_binary=a.test_binary,
               legacy=a.legacy_ok or bool(manifest.get("legacy")))
    dirty = [l for l in git_out(["status", "--porcelain", "--untracked-files=no"], wt).splitlines() if l.strip()]
    if dirty:
        rep.warn(5, "worktree", "%d uncommitted tracked change(s): the XO integrates the commit, not the working tree" % len(dirty))
    funcs = {1: check1, 2: check2, 3: check3, 4: check4, 5: check5, 6: check6, 7: check7, 8: check8}
    for n in sorted(funcs):
        if n in skip:
            rep.skips.append(n)
            print("SKIP check %d: %s (--skip)" % (n, CHECKS[n]), flush=True)
            continue
        funcs[n](rep, wt, ctx)
    tail = "%d failure(s), %d warning(s)%s" % (len(rep.fails), len(rep.warns),
                                              ", SKIPPED checks %s" % sorted(rep.skips) if rep.skips else "")
    if rep.fails:
        print("PRESUBMIT FAIL: " + tail)
        return 1
    print("PRESUBMIT PASS: " + tail)
    return 0


if __name__ == "__main__":
    sys.exit(main())
