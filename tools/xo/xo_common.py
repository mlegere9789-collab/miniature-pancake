#!/usr/bin/env python3
"""Shared helpers for presubmit.py and integrate.py (standard library only, python 3.9)."""
import glob
import json
import os
import re
import subprocess


def run(cmd, cwd=None, env=None, timeout=None, input=None):
    """Run a command, return (rc, stdout, stderr) as text. Never raises on a non-zero exit."""
    try:
        p = subprocess.run(cmd, cwd=cwd, env=env, capture_output=True, text=True, timeout=timeout, input=input,
                           errors="replace")
        return p.returncode, p.stdout, p.stderr
    except subprocess.TimeoutExpired as e:
        return 124, (e.stdout or "") if isinstance(e.stdout, str) else "", "timeout after %ss" % timeout


def git(args, cwd, timeout=300):
    return run(["git"] + list(args), cwd=cwd, timeout=timeout)


def git_out(args, cwd, timeout=300):
    rc, out, err = git(args, cwd, timeout)
    return out if rc == 0 else ""


# ----------------------------------------------------------------------------------------------
# Mutation-gate policy (port of the XO's w26_pol.py). One definition, used by presubmit and integrate.
# ----------------------------------------------------------------------------------------------
def gate_counts(gates):
    """Sum (valid, killed) over gate JSON dicts. valid = tried - compile_failed (or mutants_valid)."""
    valid = 0
    killed = 0
    for g in gates:
        if "mutants_valid" in g:
            valid += int(g.get("mutants_valid") or 0)
            killed += int(g.get("raw_killed") or 0)
        else:
            valid += int(g.get("mutants_tried", 0) or 0) - int(g.get("compile_failed", 0) or 0)
            killed += int(g.get("killed", 0) or 0)
    return valid, killed


def gate_decision(gates, own_mutants=0, own_killed=0):
    """Return (clean: bool, note: str). Policy: valid>=20 and rate>=0.90, or valid<20 and rate>=0.90 and
    own_mutants>=8 and own_killed/own_mutants>=0.90. Raw counts only (no equivalence discounts)."""
    own_mutants = own_mutants or 0
    own_killed = own_killed or 0
    if not gates:
        return False, "no gate json"
    valid, killed = gate_counts(gates)
    rate = killed / valid if valid else 0.0
    ok = False
    if valid >= 20 and rate >= 0.90:
        ok = True
    elif valid < 20 and rate >= 0.90 and own_mutants >= 8 and own_killed / own_mutants >= 0.90:
        ok = True
    return ok, "valid=%d rate=%.3f own=%d/%d gates=%d" % (valid, rate, own_killed, own_mutants, len(gates))


# ----------------------------------------------------------------------------------------------
# C++ text helpers
# ----------------------------------------------------------------------------------------------
def strip_cpp(text):
    """Blank out comments and string/char literals, keeping every newline (line numbers stay valid)."""
    out = []
    i = 0
    n = len(text)
    while i < n:
        c = text[i]
        two = text[i:i + 2]
        if two == "//":
            j = text.find("\n", i)
            j = n if j < 0 else j
            out.append(" " * (j - i))
            i = j
        elif two == "/*":
            j = text.find("*/", i + 2)
            j = n if j < 0 else j + 2
            out.append(re.sub(r"[^\n]", " ", text[i:j]))
            i = j
        elif c == 'R' and text[i + 1:i + 2] == '"' and (i == 0 or not (text[i - 1].isalnum() or text[i - 1] == "_")):
            m = re.match(r'R"([^()\\ ]{0,16})\(', text[i:])
            if m:
                end = ")" + m.group(1) + '"'
                j = text.find(end, i + len(m.group(0)))
                j = n if j < 0 else j + len(end)
                out.append(re.sub(r"[^\n]", " ", text[i:j]))
                i = j
            else:
                out.append(c)
                i += 1
        elif c == '"' or c == "'":
            # digit separator 1'000 is not a char literal
            if c == "'" and i > 0 and (text[i - 1].isalnum()) and i + 1 < n and text[i + 1].isalnum() and \
                    (text[i - 1] in "0123456789abcdefABCDEFxX"):
                out.append(c)
                i += 1
                continue
            j = i + 1
            while j < n and text[j] != c and text[j] != "\n":
                j += 2 if text[j] == "\\" else 1
            j = min(j + 1, n)
            out.append(c + " " * max(0, j - i - 2) + (c if j - i >= 2 else ""))
            i = j
        else:
            out.append(c)
            i += 1
    return "".join(out)


def find_body(stripped, start):
    """Given stripped text and index of an opening '{', return the index just past the matching '}'."""
    depth = 0
    for k in range(start, len(stripped)):
        ch = stripped[k]
        if ch == "{":
            depth += 1
        elif ch == "}":
            depth -= 1
            if depth == 0:
                return k + 1
    return len(stripped)


EXTRA_RE = re.compile(r"\bD8_EXTRA_TEST\(\s*(\w+)\s*\)")


def test_functions(text):
    """{test name (without 'extra::'): (start_line, end_line, body_start_idx, body_end_idx, decl_idx)} for D8_EXTRA_TEST."""
    st = strip_cpp(text)
    res = {}
    for m in EXTRA_RE.finditer(st):
        b = st.find("{", m.end())
        if b < 0:
            continue
        e = find_body(st, b)
        res[m.group(1)] = (st.count("\n", 0, b) + 1, st.count("\n", 0, e) + 1, b, e, m.start())
    return res


# ----------------------------------------------------------------------------------------------
# Register access
# ----------------------------------------------------------------------------------------------
def load_register(worktree):
    """{row id: row dict} from parity/register/**/*.jsonl in a worktree."""
    rows = {}
    for f in glob.glob(os.path.join(worktree, "parity", "register", "**", "*.jsonl"), recursive=True):
        with open(f, encoding="utf-8") as fh:
            for line in fh:
                line = line.strip()
                if not line:
                    continue
                try:
                    d = json.loads(line)
                except ValueError:
                    continue
                if isinstance(d, dict) and "id" in d:
                    rows[d["id"]] = d
    return rows


def load_jsonl(path):
    out = []
    with open(path, encoding="utf-8") as fh:
        for line in fh:
            line = line.strip()
            if line:
                out.append(json.loads(line))
    return out


# ----------------------------------------------------------------------------------------------
# Gate-file resolution for a squad branch (port of the XO's w26_pol.py)
# ----------------------------------------------------------------------------------------------
def branch_qc(repo, base, branch_ref):
    """({row id: mutants-jsonl record}, [added/modified parity/qc paths]) of branch_ref relative to base."""
    files = git_out(["diff", "--name-only", "--diff-filter=AM", base, branch_ref, "--", "parity/qc"], repo).split()
    mut = {}
    for f in files:
        if f.endswith("_mutants.jsonl"):
            for line in git_out(["show", "%s:%s" % (branch_ref, f)], repo).splitlines():
                line = line.strip()
                if line:
                    try:
                        j = json.loads(line)
                        mut[j["row"]] = j
                    except Exception:
                        pass
    return mut, files


def row_gate_files(rid, mut, files):
    m = mut.get(rid)
    gfs = list(m.get("gate_files") or []) if m else []
    if not gfs:
        gfs = [f for f in files if f.endswith("/%s.json" % rid)]
    return gfs, (m or {})


def load_gates(repo, branch_ref, gate_files):
    gs = []
    for gf in gate_files:
        t = git_out(["show", "%s:%s" % (branch_ref, gf)], repo)
        try:
            gs.append(json.loads(t))
        except Exception:
            pass
    return gs


REGISTER_CHECKS = [
    ("normalize_register --check", ["python3", "parity/tools/normalize_register.py", "--check"]),
    ("validate_register --strict", ["python3", "parity/tools/validate_register.py", "--strict"]),
    ("check_vendor_text", ["python3", "tools/check_vendor_text.py"]),
    ("test_evidence_summary", ["python3", "parity/tools/test_evidence_summary.py"]),
]


def register_checks(worktree):
    """Run the four register checks in a worktree. Returns [(name, ok, one-line tail)]."""
    res = []
    for name, cmd in REGISTER_CHECKS:
        rc, out, err = run(cmd, cwd=worktree, timeout=900)
        tail = " | ".join([l for l in (out + "\n" + err).splitlines() if l.strip()][-2:])[:300]
        res.append((name, rc == 0, "exit %d: %s" % (rc, tail) if rc else tail))
    return res
