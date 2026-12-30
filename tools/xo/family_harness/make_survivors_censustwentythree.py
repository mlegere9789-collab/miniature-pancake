#!/usr/bin/env python3
"""Writes censustwentythree_survivor_labels.json: every survivor of the four census23 gate JSONs with its label and the reason (run from the repository root:
python3 tools/xo/family_harness/make_survivors_censustwentythree.py sq17=PATH bim4=PATH bim3=PATH blend=PATH)."""
import json
import os
import sys

EQ = "equivalent"
OUT = "outside the claim"
ASAN = "killed (AddressSanitizer abort)"
R = {
    ("sq17_bim_arch.cpp", 55): (EQ, "SlopeFromArrow: with len >= 0 a zero-length arrow reaches SlopeFromArrowSlope, whose own guard (same test, same refusal) rejects it, so the result is the same"),
    ("sq17_bim_arch.cpp", 65): (EQ, "SlopeFromVertexHeights: with two vertices the guard `size < 2` lets them through, the loop does not run and k == size gives the same refusal"),
    ("sq17_bim_arch.cpp", 67): (EQ, "SlopeFromVertexHeights: k starting at 1 gives determinant 0 for k = 1 (the same vertex twice), which the loop skips, so k = 2 is the first tried either way"),
    ("sq17_bim_arch.cpp", 68): (EQ, "SlopeFromVertexHeights: the initial determinant is overwritten at the first loop pass, and when the loop does not run the plane is refused"),
    ("sq17_bim_arch.cpp", 79): (EQ, "SlopeFromVertexHeights: the plane is built through vertex 0 (p.c = h0 - a x0 - b y0), so the check at vertex 0 cannot fail by more than rounding"),
    ("sq17_bim_arch.cpp", 81): (EQ, "SlopeFromVertexHeights: p.ok is already false at that point (it is set true only at the end), so the assignment changes nothing"),
    ("sq17_bim_arch.cpp", 110): (EQ, "SlopeFromEdgeAngle: side == 0 is refused two lines earlier, so side > 0 and side >= 0 agree on every value that reaches this line"),
    ("sq17_bim_arch.cpp", 118): (EQ, "PolygonPlanArea: the sign of the sum only flips the sign of s; the area is |s| / 2"),
    ("bim4_calc.h", 277): (EQ, "OffsetPolygonInward: for two vertices the two edge normals are opposite, so the determinant test two lines below refuses them as well"),
    ("bim3_calc.h", 229): (EQ, "PostStations: s is empty at that return, so `return {}` is the same value"),
    ("bim3_calc.h", 230): (EQ, "PostStations: length / max_spacing - 1e-9 is above 0 for every length that reaches this line (max_spacing is finite), so the ceiling is at least 1 and max(1, .) or max(-1, .) or max(0, .) agree"),
    ("bim3_calc.h", 237): (EQ, "BalustersPerBay: `return {}` of an int is 0; and for bay equal to the clear limit the formula gives ceil(0 / w - 1e-12) = 0, the same as the early return"),
    ("bim3_calc.h", 298): (EQ, "TopRailElevation: at s equal to the first station the first segment gives t = 0 and the same elevation as the early return"),
    ("bim3_calc.h", 299): (ASAN, "undefined behaviour: the mutant reads one element past the end of the profile vector when the station lies beyond the end; tools/xo/family_harness/censustwentythree_asan_toprail.cpp aborts under AddressSanitizer with heap-buffer-overflow for both loop-bound mutants and prints done for the unmutated header"),
    ("bim3_calc.h", 300): (OUT, "needs a station exactly 1e-12 beyond a profile vertex, a single double that the table does not name; the 1e-12 slack is separated from 1e-9 and from -1e-12 by the stations 5e-13 and 5e-10 beyond a vertex"),
    ("bim3_calc.h", 302): (OUT, "needs a segment length of exactly 1e-12, a single double; the lengths 5e-13 and 5e-10 are pinned"),
    ("curve.cpp", 1607): (EQ, "EvaluateBlendEnd: the buffer is scratch space that Evaluate overwrites for orders 0 to continuity (the slots above are never read), so initial values are irrelevant; the mutants of the bound (5 * 2, 5 / 3, 4 * 3) have fewer elements than initialisers and do not compile (tool artifact: counted as survivors, not as compile failures)"),
    ("curve.cpp", 1608): (OUT, "Evaluate fails only for an invalid curve; the claim is about valid Bezier hosts"),
    ("curve.cpp", 1611): (EQ, "EvaluateBlendEnd: `k * 3 - 0` is the same index as `k * 3 + 0`"),
    ("curve.cpp", 1612): (EQ, "EvaluateBlendEnd: in C++ k % -2 equals k % 2"),
    ("curve.cpp", 1643): (OUT, "needs two end points exactly 1e-9 times the scale apart, a single double; the gaps 0.99999e-7 and 1.000025e-7 at scale 100, and 0.9e-9 and 1.5e-9 at scale 1, bracket it"),
    ("curve.cpp", 1666): (EQ, "BlendCurves: continuity is at least 1 here (other values throw above), so the guards `>= 1`, `>= 0` and `>= -1` agree"),
    ("curve.cpp", 1667): (EQ, "BlendCurves: the extra control point computed at continuity 1 is overwritten by the backward pass (index d - 1), so it cannot show"),
    ("curve.cpp", 1670): (EQ, "BlendCurves: the extra control point computed at continuity 2 is overwritten by the backward pass (index d - 2)"),
    ("curve.cpp", 1679): (EQ, "BlendCurves: the extra control point computed at continuity 3 is overwritten by the backward pass (index d - 3)"),
    ("curve.cpp", 1684): (EQ, "BlendCurves: continuity is at least 1 here, so the guards `>= 1`, `>= 0` and `>= -1` agree"),
    ("curve.cpp", 1713): (EQ, "`return {}` of a Result is Result::Ok (the first enumerator), the same value"),
}
out = []
for spec in sys.argv[1:]:
    name, path = spec.split("=", 1)
    g = json.load(open(path, encoding="utf-8"))
    for s in g["survivors"]:
        label, reason = R[(os.path.basename(s["file"]), s["line"])]
        out.append({"gate": name, "file": s["file"], "line": s["line"], "operator": s["operator"], "mutation": s["desc"], "label": label, "reason": reason})
json.dump(out, open("tools/xo/family_harness/censustwentythree_survivor_labels.json", "w"), indent=1)
print(len(out), "survivors labelled")
