#!/usr/bin/env python3
"""Writes censusnineteen_survivor_labels.json: every survivor of the two census19 gate JSONs with its label and the reason (run from the repository root:
python3 tools/xo/family_harness/make_survivors_censusnineteen.py a=PATH b=PATH). Undefined-behaviour survivors were re-run under AddressSanitizer with the same
edit applied by hand to a copy of the file (the sanitizer aborts: heap-buffer-overflow), which counts as a kill."""
import json
import os
import sys

EQ = "equivalent"
OUT = "outside the claim"
ASAN = "killed under AddressSanitizer"
UB_ASAN = "undefined behaviour: the loop bound one too far reads or writes one element past the end of a vector; the value tests cannot see it, but the same edit run under AddressSanitizer aborts with a heap-buffer-overflow in the family test binary"
R = {
    28: lambda s: (EQ, "Blank: the initial fill value of the output plane is overwritten for every element by each caller (Convolve3x3, DirectionalBlur, IdMask, Pixelate, RotateQuarter, ScaleNearest, SplitAt write every output pixel and channel before returning), so the fill value is never observable"),
    169: lambda s: (EQ, "ColorSpill: the dividend (channel + 1) is never negative and in C++ a % -3 equals a % 3 for a non-negative a, so the index is unchanged"),
    170: lambda s: (EQ, "ColorSpill: the dividend (channel + 2) is never negative and in C++ a % -3 equals a % 3 for a non-negative a, so the index is unchanged"),
    177: lambda s: (EQ, "LinearToSrgb: for v = 0 the next branch gives 12.92 * 0 = 0, the same as the early return, and `return {}` of a double is 0.0, the same value as the early return"),
    186: lambda s: (ASAN, UB_ASAN),
    211: lambda s: (ASAN, UB_ASAN),
    212: lambda s: (ASAN, UB_ASAN),
    232: lambda s: (EQ, "Despeckle: the offsets -1, 0, 1 are symmetric, so x - i over the three values of i visits the same pixels as x + i and the sum is the same set of terms"),
    245: lambda s: (EQ, "HueCorrect: replacing - 0.5 by + 0.5 shifts the hue by exactly one whole turn, and FromHsv takes the hue modulo 1, so the colour is the same (within rounding of a few 1e-16)"),
    256: lambda s: (ASAN, UB_ASAN),
    266: lambda s: (ASAN, UB_ASAN),
    295: lambda s: (EQ, "Pixelate: a row of blocks starting at by = height has an empty row range (y1 = min(by + s, h) = h = by), so nothing is written; the mean it computes there is never stored"),
    296: lambda s: (EQ, "Pixelate: a block starting at bx = width has an empty column range (x1 = min(bx + s, w) = w = bx), so nothing is written; the mean it computes there is never stored"),
    313: lambda s: (EQ, "RotateQuarter: both operands of the % 4 are non-negative at that point and in C++ a % -4 equals a % 4 for a non-negative a, so the turn count is unchanged"),
    314: lambda s: (EQ, "RotateQuarter: t is 0 to 3, non-negative, and a % -2 equals a % 2 for a non-negative a"),
    358: lambda s: (ASAN, UB_ASAN),
}
out = []
for spec in sys.argv[1:]:
    name, path = spec.split("=", 1)
    g = json.load(open(path, encoding="utf-8"))
    for s in g["survivors"]:
        label, reason = R[s["line"]](s)
        out.append({"gate": name, "file": s["file"], "line": s["line"], "operator": s["operator"], "mutation": s["desc"], "label": label, "reason": reason})
json.dump(out, open("tools/xo/family_harness/censusnineteen_survivor_labels.json", "w"), indent=1)
print(len(out), "survivors labelled")
