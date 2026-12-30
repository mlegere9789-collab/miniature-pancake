#!/usr/bin/env python3
"""Writes censussixteen_survivor_labels.json: every survivor of the four census16 gate JSONs with its label and the reason (run from the repository root:
python3 tools/xo/family_harness/make_survivors_censussixteen.py arch=PATH bim3=PATH grid=PATH minspace=PATH)."""
import json
import os
import sys

EQ = "equivalent"
OUT = "outside the claim"
R = {
    ("arch_calc.cpp", 50): lambda s: (EQ, "ProposeStairOptions: with `return {}` the vector `out` is still empty at that point, so the same value is returned; with `total_rise >= 0` a rise of 0 gives n_max = floor(0 + 1e-9) = 0 and the loop body never runs, the same empty list")
    if s["operator"] in ("return-default",) else (OUT, "the guard on the minimum riser (a minimum riser that is not positive): it is not claimed here (with a minimum of 0 the next line would convert an infinite quotient to an integer, which is undefined), the rows claim a positive minimum riser; the rise guard of the same line is covered by the rise cases"),
    ("arch_calc.cpp", 53): lambda s: (EQ, "ProposeStairOptions: counts 0 and -1 give a riser of infinity or of -rise, which the next line rejects (above the maximum, below the minimum), so the list is the same"),
    ("arch_calc.cpp", 71): lambda s: (EQ, "ProposeStairOptions: a reference count of 1 (or of 0 with >=) orders the options by |n - 1| = n - 1 (or by n), which is the plain order by n, so the list is the same"),
    ("arch_calc.cpp", 73): lambda s: (EQ, "the comparator: this return is only reached when da != db, so da < db and da <= db agree"),
    ("arch_calc.cpp", 74): lambda s: (EQ, "the comparator: the offered riser counts are all different, so a.risers < b.risers and a.risers <= b.risers agree on every pair that is compared"),
    ("arch_calc.cpp", 76): lambda s: (EQ, "the comparator: the offered riser counts are all different, so a.risers < b.risers and a.risers <= b.risers agree on every pair that is compared"),
    ("arch_calc.cpp", 137): lambda s: (OUT, "a pitch exactly equal to the double nearest 0.5 pi - 1e-12 is a single value that no stated input reaches (the claim is that 90 degrees is refused and 5e-10 and 5e-12 under it are accepted, which the table pins)"),
    ("arch_calc.cpp", 138): lambda s: (EQ, "FromRadians: p is the default pitch (valid false, zeros) when `return p` is reached, so `return {}` is the same value"),
    ("arch_calc.cpp", 149): lambda s: (EQ, "PitchFromRiseRun: `return {}` and `return RoofPitch{}` are the same default value"),
    ("arch_calc.cpp", 157): lambda s: (EQ, "RoofPlaneFromPitch: p is still the default plane at that return, so `return {}` is the same value"),
    ("arch_calc.cpp", 171): lambda s: (EQ, "the array bound in a parameter `double out[3]` is ignored by the language (the parameter is a pointer), so changing it changes no behaviour"),
    ("arch_calc.cpp", 188): lambda s: (EQ, "PolygonAreaSigned: the sign of the sum only flips the sign of the signed area; the claim uses PolygonArea, the absolute value"),
    ("arch_calc.cpp", 190): lambda s: (EQ, "PolygonAreaSigned: a minus sign before 0.5 only flips the sign of the signed area; the claim uses PolygonArea, the absolute value"),
    ("bim3_calc.h", 93): lambda s: (OUT, "tool artifact: the schema form of this loop body statement was not exercised; the same edit made by hand (`? 1 : 0` to `? 0 : 0`) fails 9 checks of FamCensusSixteenCompoundCeiling, and every other value (2, -1, or counting the layers that are not variable) makes a single variable layer give nvar != 1 and the accepting cases fail the same way"),
    ("bim3_calc.h", 101): lambda s: (OUT, "a thickness of exactly -1e-12 is a single double that the sum of two chosen doubles cannot reach (cases 5e-13 and 5e-12 below zero bracket it)"),
    ("bim3_calc.h", 184): lambda s: (OUT, "values other than `valid` of an invalid roof result (the surface and the drop that are set before the refusal) are not claimed"),
    ("bim3_calc.h", 205): lambda s: (EQ, "AnalyseRoof: a three sloped edge roof has exactly one unsloped edge and the loop sets gable_edge to it, so the starting value is overwritten"),
    ("bim3_calc.h", 206): lambda s: (EQ, "AnalyseRoof: gable_edge starts at 0, so a loop that starts at 1 still finds an unsloped edge 0 by the starting value"),
    ("bim3_calc.h", 210): lambda s: (OUT, "values other than `valid` of an invalid roof result are not claimed"),
    ("bim3_calc.h", 217): lambda s: (OUT, "values other than `valid` of an invalid roof result are not claimed"),
    ("bim3_calc.h", 229): lambda s: (EQ, "PostStations: s is empty at that return, so `return {}` is the same value"),
    ("bim3_calc.h", 237): lambda s: (EQ, "BalustersPerBay: `return {}` of an int is 0; and for bay equal to the largest gap the formula gives ceil(0 / w - 1e-12) = 0, the same as the early return"),
    ("bim3_calc.h", 298): lambda s: (EQ, "TopRailElevation: at s equal to the first station the loop's first segment gives t = 0 (or the zero length branch) and the same elevation as the early return"),
    ("bim3_calc.h", 299): lambda s: ("killed (AddressSanitizer abort)", "undefined behaviour: the mutant reads one element past the end of the profile vector when the station lies beyond the end; the value test cannot see it, but under -fsanitize=address the profile cases abort with heap-buffer-overflow at line 300 (reproducer tools/xo/family_harness/censussixteen_asan_toprail.cpp, run for `i + 1 <= size` and `i + 0 < size`: both abort, the unmutated header prints done)"),
    ("bim3_calc.h", 300): lambda s: (OUT, "needs a station exactly 1e-12 beyond a profile point, a single double that the table does not name; the 1e-12 and 1e-9 tolerances are separated by the case 9e-10 past the landing end"),
    ("bim3_calc.h", 302): lambda s: (OUT, "needs a segment length of exactly 1e-12, a single double; the lengths 1e-10 (case very short first flight) and 0 are pinned"),
    ("bim3_calc.h", 346): lambda s: (EQ, "SectorTreadGeometry: t is the default value (zeros) at that return, so `return {}` is the same value"),
    ("sq15_bim_layout.cpp", 15): lambda s: (EQ, "Snap: for q below 1 the result n = ceil(...) is 1 or 0 panels either way (no interior line); the exact-equality case |q - r| = 1e-9 max(1, |q|) is a single double") if s["desc"] != "<= -> <" else (OUT, "needs |q - r| equal to 1e-9 times max(1, q) exactly, a single double"),
    ("sq15_bim_layout.cpp", 34): lambda s: (EQ, "CurtainGridLines: for a spacing of exactly 0 the quotient length / 0 is infinity, which the second operand refuses anyway, so the refusal is the same"),
    ("sq15_bim_layout.cpp", 40): lambda s: (EQ, "CurtainGridLines: for a distance of exactly 0 the quotient length / 0 is infinity, which the second operand refuses anyway, so the refusal is the same"),
    ("sq15_bim_layout.cpp", 43): lambda s: (EQ, "CurtainGridLines: the integer range of the loop is a superset of the needed k (k0 - 1 and kmax + 1 give positions outside (0, length)); changing these by one or the sign of the added term only widens or narrows the part that is outside (0, length) and filtered out by the next line"),
    ("sq15_bim_layout.cpp", 44): lambda s: (EQ, "CurtainGridLines: the last iteration k = kmax = floor((length - ref) / d) + 1 lies beyond the length and is filtered out by the position test"),
    ("sq28_bim_modify.h", 242): lambda s: (EQ, "CurtainGridMinSpacing: a spacing of exactly 0 gives an infinite quotient, which CurtainGridLines then refuses as well"),
    ("sq28_bim_modify.h", 249): lambda s: (EQ, "CurtainGridMinSpacing: the snap tolerance is only meaningful for q above 1; for q at most 1 the panel count is 1 whether or not q is snapped (n = max(1, floor(q)))") if s["desc"] != "<= -> <" else (OUT, "needs |q - round(q)| equal to 1e-9 times max(1, q) exactly, a single double"),
    ("sq28_bim_modify.h", 251): lambda s: (EQ, "CurtainGridMinSpacing: n < 2 and n <= 1 and n < 1 all give the value 1.0 for n = 1 and for n = 0, the same panel count"),
}
out = []
for spec in sys.argv[1:]:
    name, path = spec.split("=", 1)
    g = json.load(open(path, encoding="utf-8"))
    for s in g["survivors"]:
        key = (os.path.basename(s["file"]), s["line"])
        label, reason = R[key](s)
        out.append({"gate": name, "file": s["file"], "line": s["line"], "operator": s["operator"], "mutation": s["desc"], "label": label, "reason": reason})
json.dump(out, open("tools/xo/family_harness/censussixteen_survivor_labels.json", "w"), indent=1)
print(len(out), "survivors labelled")
