#!/usr/bin/env python3
"""Hand-made mutants of the word lists of the census127 family (an undeclared extra word in each declared list), which the generated gate does not
add: each mutant is applied to the implementation source in the worktree, the family test is rebuilt and run, and the worktree is restored.
A mutant is killed when a FAILED line names its row id. Python 3.9, standard library only.
usage: own_mutants_censusonehundredtwentyseven.py <worktree> <build dir> <out dir>"""
import json
import os
import subprocess
import sys

CPP = "dino8-kernel/src/gh_censusonehundredtwentyseven.cpp"
MUTANTS = [
    ("D8-GH-TTTOOLBX-6811", '{3, "kgf/cm2", 98066.5},', '{3, "kgf/cm2", 98066.5}, {3, "bar", 1e5},', "extra stress unit bar declared"),
    ("D8-GH-TTTOOLBX-6811", '{0, "mi", 1609.344},', '{0, "mi", 1609.344}, {0, "nmi", 1852.0},', "extra length unit nmi declared"),
    ("D8-GH-HONEYBEE-5354", 'return {"sum", "max"};', 'return {"sum", "max", "min"};', "extra combination word min declared"),
    ("D8-GH-HONEYBEE-5354", 'if (mode != "sum" && mode != "max") return false;', 'if (mode != "sum" && mode != "max" && mode != "min") return false;', "combination word min accepted by the flow function"),
    ("D8-GH-WALLACEI-6302", 'return {"minimise", "maximise", "target"};', 'return {"minimise", "maximise", "target", "reach"};', "extra objective word reach declared"),
    ("D8-GH-WALLACEI-6302", '} else if (word == "target") {', '} else if (word == "target" || word == "reach") {', "objective word reach accepted by the conversion"),
    ("D8-GH-LADYBUG-5008", 'return {"average", "total", "maximum", "minimum"};', 'return {"average", "total", "maximum", "minimum", "median"};', "extra aggregation word median declared"),
    ("D8-GH-LADYBUG-5008", 'if (op != "average" && op != "total" && op != "maximum" && op != "minimum") return false;',
     'if (op != "average" && op != "total" && op != "maximum" && op != "minimum" && op != "median") return false;', "aggregation word median accepted by the function"),
]


def run(cmd, **kw):
    return subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True, **kw)


def main():
    wt, build, out = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]), os.path.abspath(sys.argv[3])
    os.makedirs(out, exist_ok=True)
    path = os.path.join(wt, CPP)
    orig = open(path, encoding="utf-8").read()
    per_row = {}
    try:
        for rid, a, b, what in MUTANTS:
            assert orig.count(a) == 1, (a, orig.count(a))
            line = orig[:orig.index(a)].count("\n") + 1
            open(path, "w", encoding="utf-8", newline="\n").write(orig.replace(a, b))
            r = run(["cmake", "--build", build, "--target", "dino8_kernel_tests", "-j2"])
            status = "compile failed"
            if r.returncode == 0:
                t = run([os.path.join(build, "tests", "dino8_kernel_tests")], env=dict(os.environ, DINO8_TEST_FILTER="FamCensusOneHundredTwentySeven"))
                failed = [l for l in t.stdout.split("\n") if l.startswith("FAILED:") and rid in l]
                status = "killed" if failed else "survived"
            per_row.setdefault(rid, []).append({"file": CPP, "line": line, "original": a, "mutated": b, "status": status, "round": what})
            print(rid, what, status, flush=True)
    finally:
        open(path, "w", encoding="utf-8", newline="\n").write(orig)
        run(["cmake", "--build", build, "--target", "dino8_kernel_tests", "-j2"])
    for rid, recs in per_row.items():
        json.dump(recs, open(os.path.join(out, "own_mutants_%s.json" % rid.split("-")[-1]), "w"), indent=1)


main()
