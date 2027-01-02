#!/usr/bin/env python3
"""Own mutants of the unit table of bim8_units.h (lines 36-70), where mutgate2 produces no mutant (the lines are data, not operators).

    python3 tools/xo/family_harness/formulas_unit_own_mutants.py OUT_DIR

For every table entry: the factor times 1.001 (a 0.1% error), the symbol changed, the space flag flipped, the prefix flag flipped and the quantity
changed to another one. Each mutant is a copy of the header in an overlay include directory; the family test file, the registry and the formula
engine are compiled against it (no sanitizer, -O0) and the six unit tests are run (DINO8_TEST_FILTER=extra::FamFormulaFunctionsUnits). A
non-zero exit = killed. Writes OUT_DIR/own_mutants_<quantity>.json (one list per Register row) and prints the counts. A survivor is kept in the
file with status 'survived'; the label of each survivor is written by hand in the report, never in this file.
Python 3.9, standard library only; g++ on the path.
"""
import json
import os
import re
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
K = os.path.join(ROOT, "dino8-kernel")
HDR_REL = "dino8/kernel/bim8_units.h"
HDR = os.path.join(K, "include", HDR_REL)
ROWS = {"Length": "D8-REVIT-CENSUS-1015", "Layout": "D8-REVIT-CENSUS-1015", "Area": "D8-REVIT-CENSUS-1016", "Volume": "D8-REVIT-CENSUS-1017",
        "Angle": "D8-REVIT-CENSUS-1018", "Slope": "D8-REVIT-CENSUS-1019", "Currency": "D8-REVIT-CENSUS-1020", "Number": None}
OTHER = {"Length": "Area", "Layout": "Area", "Area": "Volume", "Volume": "Length", "Angle": "Length", "Slope": "Angle", "Currency": "Number", "Number": "Currency"}
ENTRY = re.compile(r'^(\s*\{"[^"]+", Quantity::)(\w+)(, )([^,]+)(, ")((?:[^"\\]|\\.)*)(", )(true|false)(, )(true|false)(\},.*)$')


def label(rec):
    """the reason a survivor is not a gap of a claim, derived from the formatter in bim8_units.h (FormatValue); '' when there is none"""
    q, what = rec["quantity"], rec["what"]
    if q == "Slope" and what in ("symbol changed", "space flag flipped", "prefix flag flipped"):
        return "equivalent: FormatValue returns for the ratio and rise12 units (1:N and N:12) before it reads the symbol, prefix or spaced fields of the entry"
    if q == "Currency" and what == "space flag flipped":
        return "equivalent: FormatValue returns on the prefix flag before it reads spaced, and every currency entry is a prefix entry"
    if q == "Layout" and what in ("symbol changed", "space flag flipped", "prefix flag flipped"):
        return "outside the claim: the display of the sheet-length quantity is not claimed (a Length format with a sheet-length unit is refused; the rows claim only the reading of lmm, lcm and lin as mm, cm and in, whose factors are killed)"
    if q == "Number":
        return "outside the claim: the plain-number quantity belongs to none of the six unit rows"
    return ""


def run(cmd, **kw):
    return subprocess.run(cmd, capture_output=True, text=True, **kw)


def main():
    out_dir = sys.argv[1]
    work = os.path.join(out_dir, "work")
    shutil.rmtree(work, ignore_errors=True)
    os.makedirs(work)
    lines = open(HDR, encoding="utf-8").read().split("\n")
    flags = ["-std=gnu++17", "-O0", "-I", os.path.join(K, "include"), "-I", os.path.join(K, "tests")]
    main_cpp = os.path.join(work, "main.cpp")
    open(main_cpp, "w").write('#include "test_registry.h"\nint main() { d8test::RunExtras(); return d8test::Failures() ? 1 : 0; }\n')
    srcs = [os.path.join(K, "tests", "test_registry.cpp"), os.path.join(K, "tests", "extra", "fam_formula_functions_tests.cpp"), os.path.join(K, "src", "sq15_bim_formula.cpp"), main_cpp]
    mutants = []
    for i, ln in enumerate(lines):
        m = ENTRY.match(ln)
        if not m or not (35 <= i < 70):
            continue
        q = m.group(2)
        fac = m.group(4)
        mutants.append((i, q, "factor times 1.001", ln.replace(fac, "(" + fac + ") * 1.001", 1)) if q in ("Length", "Area", "Volume", "Angle", "Layout") else None)
        sym = m.group(6)
        mutants.append((i, q, "symbol changed", ln.replace('"' + sym + '", ' + m.group(8), '"' + (sym + "x") + '", ' + m.group(8), 1) if sym else ln.replace('"", ' + m.group(8), '"x", ' + m.group(8), 1)))
        mutants.append((i, q, "space flag flipped", m.group(1) + q + m.group(3) + fac + m.group(5) + sym + m.group(7) + m.group(8) + m.group(9) + ("false" if m.group(10) == "true" else "true") + m.group(11)))
        mutants.append((i, q, "prefix flag flipped", m.group(1) + q + m.group(3) + fac + m.group(5) + sym + m.group(7) + ("false" if m.group(8) == "true" else "true") + m.group(9) + m.group(10) + m.group(11)))
        mutants.append((i, q, "quantity changed", m.group(1) + OTHER[q] + ln[m.end(2):]))
    mutants = [m for m in mutants if m]
    results = {}
    for (i, q, what, mut) in mutants:
        ov = os.path.join(work, "ov")
        shutil.rmtree(ov, ignore_errors=True)
        os.makedirs(os.path.join(ov, "dino8", "kernel"))
        new = lines[:]
        new[i] = mut
        open(os.path.join(ov, HDR_REL), "w", encoding="utf-8").write("\n".join(new))
        objs = []
        ok = True
        for s in srcs:
            o = os.path.join(work, "o_%d.o" % len(objs))
            r = run(["g++", "-I", ov] + flags + ["-c", s, "-o", o])
            if r.returncode:
                ok = False
                break
            objs.append(o)
        rec = {"file": "dino8-kernel/include/" + HDR_REL, "line": i + 1, "original": lines[i].strip(), "mutated": mut.strip(), "what": what, "quantity": q}
        if ok:
            exe = os.path.join(work, "t.exe")
            r = run(["g++"] + objs + ["-o", exe])
            if r.returncode:
                ok = False
        if not ok:
            rec["status"] = "compile failed"
        else:
            r = run([exe], env=dict(os.environ, DINO8_TEST_FILTER="extra::FamFormulaFunctionsUnits"))
            rec["status"] = "killed" if r.returncode != 0 else "survived"
        if rec["status"] == "survived":
            rec["label"] = label(rec)
        results.setdefault(q, []).append(rec)
        print("%-9s %4d %-22s %s" % (q, i + 1, what, rec["status"]), flush=True)
    by_row = {}
    for q, recs in results.items():
        row = ROWS[q]
        if row:
            by_row.setdefault(row, []).extend(r for r in recs if r["status"] != "compile failed")
    for row, recs in by_row.items():
        path = os.path.join(out_dir, "own_mutants_%s.json" % row.split("-")[-1])
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            json.dump(recs, f, indent=1)
            f.write("\n")
        print(row, "own mutants", len(recs), "killed", sum(1 for r in recs if r["status"] == "killed"))
    shutil.rmtree(work, ignore_errors=True)


if __name__ == "__main__":
    main()
