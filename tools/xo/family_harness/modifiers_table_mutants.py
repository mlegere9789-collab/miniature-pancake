#!/usr/bin/env python3
"""Mutants of the constant tables of src/modifiers_sq29.cpp that mutgate2 cannot reach, run exhaustively by a run-time selector.

The mutation gate takes its candidate lines from line coverage; lines that hold only constant data (the value of pi, the corner sign
table of the skin box, the corner and step tables of the block remesh) have no executable line of their own and so produce no mutants.
This tool covers them: every number inside those tables is replaced, one at a time, by each of the other values the table can hold
(integers: the two others of -1, 0, 1; the value of pi: each of its significant digits raised by one). The source is rewritten ONCE into
a copy in which every table number is `D8TBL(index, original, alternative)`, selected by the environment variable D8_TBL; the kernel
tests are built once, run once per mutant, and the source is restored afterwards (also on an error).

    python3 modifiers_table_mutants.py --worktree W --build-cmd "bash S/kb/build_kernel.sh W B dino8_kernel_tests" \
        --binary B/tests/dino8_kernel_tests --filter extra::FamModifiers --out parity/qc/w0_p2_modifiers_table_mutants.json
"""
import argparse
import json
import os
import re
import subprocess
import sys

SRC = "dino8-kernel/src/modifiers_sq29.cpp"
HELPER = ('#include <cstdlib>\n'
          'static int d8tbl_sel() { static const int s = std::getenv("D8_TBL") ? std::atoi(std::getenv("D8_TBL")) : 0; return s; }\n'
          '#define D8TBL(k, o, a) (d8tbl_sel() == (k) ? (a) : (o))\n')


def alternatives_int(v):
    return [x for x in (-1, 0, 1) if x != v]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--worktree", required=True)
    ap.add_argument("--build-cmd", required=True)
    ap.add_argument("--binary", required=True)
    ap.add_argument("--filter", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--timeout", type=int, default=300)
    a = ap.parse_args()
    path = os.path.join(a.worktree, SRC)
    orig = open(path, encoding="utf-8").read()
    lines = orig.split("\n")
    mutants = []  # (id, line number, description)
    counter = [0]

    def new_id():
        counter[0] += 1
        return counter[0]

    out = list(lines)
    # 1. the value of pi
    for i, ln in enumerate(lines):
        m = re.match(r"^const double kPi = (3\.\d+);$", ln)
        if m:
            lit = m.group(1)
            expr = lit
            digits = [j for j, c in enumerate(lit) if c.isdigit()]
            for pos in digits[:17]:  # the 17 significant digits of a double
                alt = lit[:pos] + str((int(lit[pos]) + 1) % 10) + lit[pos + 1:]
                k = new_id()
                mutants.append((k, i + 1, "kPi digit %d: %s" % (pos, alt)))
                expr = "D8TBL(%d, %s, %s)" % (k, expr, alt)
            out[i] = "const double kPi = %s;" % expr
    # 2. the sign table of the skin box and the corner and step tables of the block remesh
    def mutate_numbers(text, lineno, as_double):
        def sub(m):
            v = int(m.group(0))
            expr = ("%d.0" % v) if as_double else str(v)
            for alt in alternatives_int(v):
                k = new_id()
                mutants.append((k, lineno, "%s -> %d" % (m.group(0), alt)))
                lit = ("%d.0" % alt) if as_double else str(alt)
                expr = "D8TBL(%d, %s, %s)" % (k, expr, lit)
            return "(" + expr + ")"
        return re.sub(r"-?\b\d+\b", sub, text)

    for i, ln in enumerate(lines):
        if ln.startswith("  static const double su[4]"):
            out[i] = re.sub(r"\{[^{}]*\}", lambda m: mutate_numbers(m.group(0), i + 1, True), ln)
        elif ln.startswith("  static const std::array<Corner, 6> corner = "):
            head, body = ln.split(" = ", 1)
            out[i] = head + " = " + mutate_numbers(body, i + 1, False)
            j = i + 1
            while not lines[j].startswith("  static const std::array<std::array<int, 3>, 6> step = "):
                out[j] = mutate_numbers(lines[j], j + 1, False)
                j += 1
        elif ln.startswith("  static const std::array<std::array<int, 3>, 6> step = "):
            head, body = ln.split(" = ", 1)
            out[i] = head + " = " + mutate_numbers(body, i + 1, False)
    # su and sv are on one line; the corner table continuation lines were handled above
    last_inc = max(i for i, ln in enumerate(lines) if ln.startswith("#include"))
    out.insert(last_inc + 1, HELPER.rstrip("\n"))
    results = []
    try:
        open(path, "w", encoding="utf-8", newline="\n").write("\n".join(out))
        b = subprocess.run(a.build_cmd, shell=True, capture_output=True, text=True)
        if b.returncode != 0:
            print(b.stdout[-3000:], b.stderr[-3000:])
            sys.exit("build of the selector copy failed")
        env = dict(os.environ, DINO8_TEST_FILTER=a.filter)
        env.pop("D8_TBL", None)
        base = subprocess.run([a.binary], cwd=os.path.dirname(a.binary), env=env, capture_output=True, text=True, timeout=a.timeout)
        if base.returncode != 0 or "FAILED" in base.stdout:
            sys.exit("the selector copy fails its tests with no mutant selected")
        for k, ln, desc in mutants:
            env["D8_TBL"] = str(k)
            try:
                r = subprocess.run([a.binary], cwd=os.path.dirname(a.binary), env=env, capture_output=True, text=True, timeout=a.timeout)
                killed = r.returncode != 0 or "FAILED" in r.stdout
            except subprocess.TimeoutExpired:
                killed = True
            results.append({"id": k, "line": ln, "mutant": desc, "killed": killed})
            print("%4d line %d %-30s %s" % (k, ln, desc, "killed" if killed else "SURVIVED"), flush=True)
    finally:
        open(path, "w", encoding="utf-8", newline="\n").write(orig)
    surv = [r for r in results if not r["killed"]]
    rec = {"tool": "modifiers_table_mutants.py", "source": SRC, "mutants": len(results), "killed": len(results) - len(surv), "survivors": surv, "all": results}
    json.dump(rec, open(a.out, "w"), indent=1)
    print("mutants %d killed %d survived %d" % (len(results), len(results) - len(surv), len(surv)))


if __name__ == "__main__":
    main()
