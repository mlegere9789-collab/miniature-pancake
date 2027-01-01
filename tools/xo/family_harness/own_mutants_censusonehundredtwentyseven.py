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
    ("D8-GH-HONEYBEE-5396", "resistances.size() != capacities.size()", "resistances.size() < capacities.size()", "length check refuses only fewer resistances"),
    ("D8-GH-HONEYBEE-5396", "resistances.size() != capacities.size()", "resistances.size() > capacities.size()", "length check refuses only more resistances"),
    ("D8-GH-HONEYBEE-5330", "lux_by_sensor.size() != sensor_area.size()", "lux_by_sensor.size() > sensor_area.size()", "row/area check refuses only more rows"),
    ("D8-GH-HONEYBEE-5330", "lux_by_sensor.size() != sensor_area.size()", "lux_by_sensor.size() < sensor_area.size()", "row/area check refuses only more areas", True),
    ("D8-GH-HONEYBEE-5330", "lux_by_sensor[i].size() != hours", "lux_by_sensor[i].size() < hours", "row length check refuses only shorter rows"),
    ("D8-GH-HONEYBEE-5330", "lux_by_sensor[i].size() != hours", "lux_by_sensor[i].size() > hours", "row length check refuses only longer rows"),
    ("D8-GH-HONEYBEE-5330", "static_cast<double>(count) >= min_hour_share * static_cast<double>(hours)", "static_cast<double>(count) >= min_hour_share * static_cast<double>(hours) - 1e-9", "share comparison with a downward epsilon"),
    ("D8-GH-HONEYBEE-5330", "static_cast<double>(count) >= min_hour_share * static_cast<double>(hours)", "static_cast<double>(count) >= min_hour_share * static_cast<double>(hours) + 1e-9", "share comparison with an upward epsilon"),
    ("D8-GH-LADYBUG-5045", "    if (r >= 360.0) r = 0.0;  // a tiny negative sum rounds up to exactly 360\n", "", "no mapping of 360 back to zero"),
    ("D8-GH-VISARQ-8209", "Overlap(ax, bx, cx, dx) && ", "", "x-interval overlap test dropped"),
    ("D8-GH-VISARQ-8209", "Overlap(ay, by, cy, dy) && ", "", "y-interval overlap test dropped"),
    ("D8-GH-HERON-7610", "!In(x, -100000.0, 100000.0) || !In(y, -100000.0, 100000.0)", "!In(x, -100001.0, 100001.0) || !In(y, -100001.0, 100001.0)", "result offset limit widened by one metre"),
    ("D8-GH-HONEYBEE-5305", "!Pos(ratio, 0.95) || !In(sill, 0.0, wall_h)", "!Pos(ratio, 0.951) || !In(sill, 0.0, wall_h)", "band ratio limit widened"),
    ("D8-GH-HONEYBEE-5305", "if (sill + window_h > wall_h) return false;", "if (sill + window_h > wall_h + 1e-9) return false;", "fit slack of 1e-9"),
]


def run(cmd, **kw):
    return subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True, **kw)


ASAN_MAIN = """#include <vector>
#include "dino8/kernel/gh_censusonehundredtwentyseven.h"
int main() {
  std::vector<std::vector<double>> rows = {{400.0, 400.0}, {400.0, 400.0}};
  std::vector<double> area = {1.0};
  double v = -1.0;
  return dino8::kernel::gh_censusonehundredtwentyseven::SpatialDaylightAutonomy(rows, area, 300.0, 0.5, v) ? 0 : 3;
}
"""


def asan_aborts(wt):
    """compile the (mutated) implementation with the small ASan program, true when the program is aborted by the sanitizer"""
    import tempfile
    tmp = tempfile.mkdtemp()
    src = os.path.join(tmp, "m.cpp")
    open(src, "w").write(ASAN_MAIN)
    exe = os.path.join(tmp, "m")
    c = run(["c++", "-std=c++17", "-g", "-fsanitize=address", "-I", os.path.join(wt, "dino8-kernel", "include"), src, os.path.join(wt, CPP), "-o", exe])
    if c.returncode != 0:
        print(c.stdout[-800:])
        return False
    r = run([exe])
    return r.returncode != 0 and "AddressSanitizer" in r.stdout


def main():
    wt, build, out = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2]), os.path.abspath(sys.argv[3])
    os.makedirs(out, exist_ok=True)
    path = os.path.join(wt, CPP)
    orig = open(path, encoding="utf-8").read()
    per_row = {}
    try:
        for rid, a, b, what, *ub in MUTANTS:
            assert orig.count(a) == 1, (a, orig.count(a))
            line = orig[:orig.index(a)].count("\n") + 1
            open(path, "w", encoding="utf-8", newline="\n").write(orig.replace(a, b))
            r = run(["cmake", "--build", build, "--target", "dino8_kernel_tests", "-j2"])
            status = "compile failed"
            if r.returncode == 0:
                t = run([os.path.join(build, "tests", "dino8_kernel_tests")], env=dict(os.environ, DINO8_TEST_FILTER="FamCensusOneHundredTwentySeven"))
                failed = [l for l in t.stdout.split("\n") if l.startswith("FAILED:") and rid in l]
                status = "killed" if failed else "survived"
                if status == "survived" and ub:
                    # the mutant reads past the end of a vector: run the same input as the test case (two sensor rows, one area) under AddressSanitizer
                    status = "killed" if asan_aborts(wt) else "survived"
                    if status == "killed":
                        status = "killed (address sanitizer abort on the test input: two sensor rows, one area)"
            per_row.setdefault(rid, []).append({"file": CPP, "line": line, "original": a, "mutated": b, "status": status, "round": what})
            print(rid, what, status, flush=True)
    finally:
        open(path, "w", encoding="utf-8", newline="\n").write(orig)
        run(["cmake", "--build", build, "--target", "dino8_kernel_tests", "-j2"])
    for rid, recs in per_row.items():
        json.dump(recs, open(os.path.join(out, "own_mutants_%s.json" % rid.split("-")[-1]), "w"), indent=1)


main()
