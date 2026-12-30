#!/usr/bin/env python3
"""Hand-written mutants of the length thresholds of Unit Vector and Cross Product (FlowNodesVector.cpp), which the generated mutants only
touch as operator changes: each replaces one expression, the named test must fail for the mutant to count as killed.
usage: censusten_own_mutants.py <worktree> <build dir> <out dir>   (writes own_<row>.json per row; the source is restored after every mutant)
Python 3.9, standard library only."""
import json
import os
import subprocess
import sys

SRC = "dino8-app/src/flow/FlowNodesVector.cpp"
CROSS = ("D8-REVIT-CENSUS-1675", "extra::FamCensusTenCross")
UNIT = ("D8-REVIT-CENSUS-1673", "extra::FamCensusTenUnitVector")
CL = "if (len > 1e-12) v.Unitize();"
UL = "if (!(v.Length() > 1e-12)) {"
MUTANTS = [
    (CROSS, CL, "if (len > 1e-11) v.Unitize();", "cross threshold raised to 1e-11"),
    (CROSS, CL, "if (len > 1.05e-12) v.Unitize();", "cross threshold raised by 5 percent to 1.05e-12"),
    (CROSS, CL, "if (len >= 1e-12) v.Unitize();", "cross threshold test made inclusive"),
    (UNIT, UL, "if (!(v.Length() > 1.05e-12)) {", "unit vector threshold raised by 5 percent to 1.05e-12"),
    (UNIT, UL, "if (!(v.Length() >= 1e-12)) {", "unit vector threshold test made inclusive"),
    (UNIT, UL, "if (!(v.Length() > 1e-13)) {", "unit vector threshold lowered to 1e-13"),
]


def main():
    wt, build, out = sys.argv[1:4]
    path = os.path.join(wt, SRC)
    orig = open(path, encoding="utf-8").read()
    recs = {CROSS[0]: [], UNIT[0]: []}
    try:
        for (row, test), old, new, why in MUTANTS:
            assert orig.count(old) == 1, old
            open(path, "w", encoding="utf-8", newline="\n").write(orig.replace(old, new))
            b = subprocess.run(["ninja", "-C", build, "dino8_kernel_tests"], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True)
            if b.returncode:
                raise SystemExit("build failed: " + b.stdout[-500:])
            env = dict(os.environ, DINO8_TEST_FILTER=test.split("::")[1])
            r = subprocess.run([os.path.join(build, "tests", "dino8_kernel_tests")], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True, env=env)
            fails = [l for l in r.stdout.splitlines() if l.startswith("FAILED")]
            killed = bool(fails) or r.returncode != 0
            recs[row].append({"file": SRC, "original": old, "mutated": new, "why": why, "test": test, "status": "killed" if killed else "survived",
                              "first_failing_check": (fails[0][:200] if fails else "exit %d" % r.returncode)})
            print(row, why, recs[row][-1]["status"])
    finally:
        open(path, "w", encoding="utf-8", newline="\n").write(orig)
    for row, rs in recs.items():
        json.dump(rs, open(os.path.join(out, "own_%s.json" % row), "w"), indent=1)


main()
