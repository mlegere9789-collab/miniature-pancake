#!/usr/bin/env python3
"""Writes censustwentythree_survivor_labels.json: every survivor of the four census23 gate JSONs with its label and the reason (run from the repository root:
python3 tools/xo/family_harness/make_survivors_censustwentythree.py sq17=PATH bim4=PATH bim3=PATH blend=PATH)."""
import json
import os
import sys

EQ = "equivalent"
OUT = "outside the claim"
ASAN = "killed (AddressSanitizer abort)"
# survivors told apart by their mutation text (file, line, mutation)
D = {
    ("curve.cpp", 1607, "0.0 -> 1.0"): (EQ, "EvaluateBlendEnd: the buffer is scratch space that Evaluate overwrites for the orders 0 to continuity (the slots above are never read), so its initial values are irrelevant"),
    ("curve.cpp", 1607, "5 -> 6"): (EQ, "EvaluateBlendEnd: a scratch buffer of 18 doubles instead of 15 (a valid program) is only larger; Evaluate writes at most (continuity + 1) * 3 <= 15 of them and the 15 initialisers fit"),
    ("curve.cpp", 1607, "* -> /"): (OUT, "tool artefact, not a valid mutant: the bound 5 / 3 gives one element for fifteen initialisers, which the compiler rejects; mutgate2 did not fall back to a rebuild for it (its guarded form makes the bound a variable-length array, a compiler extension that accepts the surplus initialisers) and so reports it as a survivor instead of as a compile failure; a plain rebuild of that line does not compile"),
    ("curve.cpp", 1607, "5 -> 4"): (OUT, "tool artefact, not a valid mutant: a bound of 4 * 3 = 12 elements for fifteen initialisers is rejected by the compiler; mutgate2's guarded form (variable-length array, a compiler extension) accepted it and so reported a survivor instead of a compile failure"),
    ("curve.cpp", 1607, "3 -> 2"): (OUT, "tool artefact, not a valid mutant: a bound of 5 * 2 = 10 elements for fifteen initialisers is rejected by the compiler; mutgate2's guarded form (variable-length array, a compiler extension) accepted it and so reported a survivor instead of a compile failure"),
    ("curve.cpp", 1607, "3 -> 4"): (EQ, "EvaluateBlendEnd: a scratch buffer of 20 doubles (a valid program) is only larger; Evaluate writes at most 15 of them"),
}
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
    ("bim3_calc.h", 237): (EQ, "BalustersPerBay: `return {}` of an int is 0; and for bay equal to the clear limit the formula gives ceil(0 / w - 1e-12) = 0, the same as the early return"),
    ("bim3_calc.h", 298): (EQ, "TopRailElevation: at s equal to the first station the first segment gives t = 0 and the same elevation as the early return"),
    ("bim3_calc.h", 299): (ASAN, "undefined behaviour: the mutant reads one element past the end of the profile vector when the station lies beyond the end; tools/xo/family_harness/censustwentythree_asan_toprail.cpp aborts under AddressSanitizer with heap-buffer-overflow for both loop-bound mutants and prints done for the unmutated header"),
    ("curve.cpp", 1608): (OUT, "Evaluate fails only for an invalid curve; the claim is about valid Bezier hosts"),
    ("curve.cpp", 1611): (EQ, "EvaluateBlendEnd: `k * 3 - 0` is the same index as `k * 3 + 0`"),
    ("curve.cpp", 1612): (EQ, "EvaluateBlendEnd: in C++ k % -2 equals k % 2"),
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
        key = (os.path.basename(s["file"]), s["line"])
        label, reason = D.get(key + (s["desc"],)) or R[key]
        out.append({"gate": name, "file": s["file"], "line": s["line"], "operator": s["operator"], "mutation": s["desc"], "label": label, "reason": reason})
json.dump(out, open("tools/xo/family_harness/censustwentythree_survivor_labels.json", "w"), indent=1)
print(len(out), "survivors labelled")
