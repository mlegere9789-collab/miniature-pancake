#!/usr/bin/env python3
"""Hand-made mutants of the census104 alias lists (string literals, which the generated gate does not mutate). Each round changes one kind of fact for
EVERY alias line of the further list at once (command, alias, deleted line, commented-out line, command swapped with the next row's, a second definition
that wins) or adds one extra line, in an overlay copy of the header; one more round changes the core-list line of the alias L in the sq11 header. The
family test is built against the overlay and run; a mutant of a row is killed when its row id appears in a FAILED line. Python 3.9, standard library only.
usage: own_mutants_censushundredfour.py <worktree> <scratch dir> <out dir>"""
import json
import os
import re
import shutil
import subprocess
import sys

H = "dino8-kernel/include/dino8/kernel/cad2d_census104_alias.h"
H11 = "dino8-kernel/include/dino8/kernel/cad2d_sq11_text.h"


def run(cmd, **kw):
    return subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, universal_newlines=True, **kw)


def main():
    wt, scratch, outdir = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]), os.path.abspath(sys.argv[3])
    os.makedirs(scratch, exist_ok=True)
    os.makedirs(outdir, exist_ok=True)
    rows = json.load(open(os.path.join(wt, "tools", "xo", "family_harness", "censushundredfour_rows.json"), encoding="utf-8"))
    alias_row = {}
    for r in rows:
        m = re.match(r"Dino 8 provides the command alias (\S+) as a shortcut for (\S+),", r["statement"])
        alias_row[m.group(1)] = r["id"]
    base = ["c++", "-std=gnu++17", "-O1", "-I" + wt + "/dino8-kernel/tests", "-I" + wt + "/dino8-kernel/tests/extra"]
    reg, mini = os.path.join(scratch, "reg.o"), os.path.join(scratch, "m.o")
    if not os.path.exists(reg):
        assert run(base + ["-I" + wt + "/dino8-kernel/include", "-c", wt + "/dino8-kernel/tests/test_registry.cpp", "-o", reg]).returncode == 0
    if not os.path.exists(mini):
        open(os.path.join(scratch, "m.cpp"), "w").write('#include "test_registry.h"\nint main() { d8test::RunExtras(); return d8test::Failures() ? 1 : 0; }\n')
        assert run(base + ["-I" + wt + "/dino8-kernel/include", "-c", os.path.join(scratch, "m.cpp"), "-o", mini]).returncode == 0
    lines = open(os.path.join(wt, H)).read().split("\n")
    idx = {}
    pat = re.compile(r'^(\s+")([A-Za-z0-9_-]+),(\s+)\*([A-Za-z0-9_-]+)(\\n"[;]?)$')
    for n, l in enumerate(lines):
        m = pat.match(l)
        if m and m.group(2) in alias_row:
            idx[m.group(2)] = n
    assert len(idx) == 30, len(idx)
    order = sorted(idx, key=lambda a: idx[a])
    rounds = []

    def rnd(name, fn, target=H, extra_rows=None):
        new, meta = list(lines), {}
        for a in order:
            n = idx[a]
            m = pat.match(lines[n])
            out = fn(m, a, order[(order.index(a) + 1) % len(order)])
            if out is None:
                continue
            new[n] = out
            meta[alias_row[a]] = (n + 1, lines[n].strip(), out.strip())
        rounds.append((name, new, meta, target))

    rnd("command changed", lambda m, a, nxt: m.group(1) + m.group(2) + "," + m.group(3) + "*" + m.group(4) + "X" + m.group(5))
    rnd("alias changed", lambda m, a, nxt: m.group(1) + m.group(2) + "9," + m.group(3) + "*" + m.group(4) + m.group(5))
    # deleted line: the string literal line becomes an empty literal
    rnd("line deleted", lambda m, a, nxt: m.group(1).rstrip('"') + '""' + (";" if m.group(5).endswith(";") else ""))
    rnd("line commented out", lambda m, a, nxt: m.group(1) + ";" + m.group(2) + "," + m.group(3) + "*" + m.group(4) + m.group(5))
    cmds = {a: pat.match(lines[idx[a]]).group(4) for a in order}
    rnd("command taken from the next row", lambda m, a, nxt: m.group(1) + m.group(2) + "," + m.group(3) + "*" + cmds[nxt] + m.group(5))
    rnd("second definition wins", lambda m, a, nxt: m.group(1) + m.group(2) + "," + m.group(3) + "*" + m.group(4) + '\\n"\n         "' + m.group(2) + ", *OTHER" + m.group(5))
    # one extra line in the list: every row's list-exactness check must catch it
    rounds.append(("extra alias line", None, {r["id"]: (idx[order[-1]] + 1, lines[idx[order[-1]]].strip(), "an extra line ZQ, *ZQCMD") for r in rows}, H))
    # the alias L of the core list (sq11 header)
    src11 = open(os.path.join(wt, H11)).read().split("\n")
    ln = [n for n, l in enumerate(src11) if re.match(r'^\s+"L,\s+\*LINE\\n"', l)]
    assert len(ln) == 1
    l11 = list(src11)
    l11[ln[0]] = l11[ln[0]].replace("*LINE", "*LINEX")
    rounds.append(("core alias L command changed", l11, {alias_row["L"]: (ln[0] + 1, src11[ln[0]].strip(), l11[ln[0]].strip())}, H11))
    # the concatenations that build the shipped lists (code the rows rely on): one operand dropped, for every row
    G23 = "dino8-kernel/include/dino8/kernel/cad2d_sq23_alias.h"
    for name, target, old, newtxt in [
            ("shipped list without the drafting list", H11, "std::string(DefaultPgpText()) + DraftingAliasPgpText()", "std::string(DefaultPgpText())"),
            ("shipped list without the core list", H11, "std::string(DefaultPgpText()) + DraftingAliasPgpText()", "std::string(DraftingAliasPgpText())"),
            ("full list without the editing list", H11, "ShippedPgpText() + EditingAliasPgpText()", "ShippedPgpText()"),
            ("all list without the leader list", G23, "sq11::FullShippedPgpText() + LeaderPlotAliasPgpText()", "sq11::FullShippedPgpText()"),
            ("all list without the earlier lists", G23, "sq11::FullShippedPgpText() + LeaderPlotAliasPgpText()", "std::string(LeaderPlotAliasPgpText())")]:
        srcl = open(os.path.join(wt, target)).read().split("\n")
        hit = [n for n, l in enumerate(srcl) if old in l]
        assert len(hit) == 1, (name, hit)
        newl = list(srcl)
        newl[hit[0]] = newl[hit[0]].replace(old, newtxt)
        rounds.append((name, newl, {r["id"]: (hit[0] + 1, srcl[hit[0]].strip(), newl[hit[0]].strip()) for r in rows}, target))
    per_row = {r["id"]: [] for r in rows}
    ovl = os.path.join(scratch, "ovl")
    for name, new, meta, target in rounds:
        shutil.rmtree(ovl, ignore_errors=True)
        dst = os.path.join(ovl, os.path.relpath(target, "dino8-kernel/include"))
        os.makedirs(os.path.dirname(dst))
        if new is None:  # the extra line round
            t = list(lines)
            k = idx[order[-1]]
            t[k] = '         "ZQ,   *ZQCMD\\n"\n' + t[k]
            new = t
        open(dst, "w").write("\n".join(new))
        exe = os.path.join(scratch, "mut.bin")
        c = run(base + ["-I" + ovl, "-I" + wt + "/dino8-kernel/include", wt + "/dino8-kernel/tests/extra/fam_censushundredfour_tests.cpp", reg, mini, "-o", exe, "-lpthread"])
        if c.returncode != 0:
            print("COMPILE-FAILED round %s\n%s" % (name, c.stderr[:800]))
            continue
        r = run([exe], env=dict(os.environ, DINO8_TEST_FILTER="FamCensusHundredFour"), timeout=900)
        failed = r.stderr + r.stdout
        for rid, (ln_, orig, mut) in meta.items():
            dead = ("FAILED: " + rid) in failed
            per_row[rid].append({"file": target, "line": ln_, "original": orig, "mutated": mut, "status": "killed" if dead else "survived", "round": name})
            if not dead:
                print("SURVIVED %s %s: %s -> %s" % (name, rid, orig, mut))
        print("round %s: %d mutants, %d killed" % (name, len(meta), sum(1 for rid in meta if ("FAILED: " + rid) in failed)))
    for rid, recs in per_row.items():
        json.dump(recs, open(os.path.join(outdir, "own_mutants_%s.json" % rid.split("-")[-1]), "w"), indent=0)
    print("rows with records: %d, mutants %d, killed %d" % (sum(1 for v in per_row.values() if v), sum(len(v) for v in per_row.values()), sum(1 for v in per_row.values() for x in v if x["status"] == "killed")))


if __name__ == "__main__":
    main()
