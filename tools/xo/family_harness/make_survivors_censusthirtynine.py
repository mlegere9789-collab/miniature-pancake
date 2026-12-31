#!/usr/bin/env python3
"""Writes censusthirtynine_survivor_labels.json: every survivor of the two census39 gate JSONs with its label and the reason (run from the repository root:
python3 tools/xo/family_harness/make_survivors_censusthirtynine.py tex=PATH map=PATH)."""
import json
import os
import sys

EQ = "equivalent"
OUT = "outside the claim"
R = {
    ("census39_textures.h", 143): lambda s: (EQ, "GradientPosition: the starting value of t is overwritten by every case of the switch over the four enum values (each assigns t), so it is never read; the enum has no other value"),
    ("census39_textures.h", 241): lambda s: (EQ, "SampleBitmap: `return {0.0, 0.0, 0.0}` and `return {}` are the same value, an Rgb3 with all members default-initialised to 0.0"),
    ("census39_textures.h", 60): lambda s: (EQ, "ClampCell: `return 0LL` and `return {}` are the same value, a long long value-initialised to 0"),
    ("census39_textures.h", 62): lambda s: (EQ, "ClampCell: at c exactly 2^62 the branch returns 2^62 and the fall-through cast of c = 2^62 (representable, inside the long long range) returns the same 2^62, so >= and > give the same result for every double"),
    ("census39_textures.h", 63): lambda s: (EQ, "ClampCell: at c exactly -2^62 the branch returns -2^62 and the fall-through cast of -2^62 gives the same value, so <= and < give the same result for every double"),
    ("census39_mappers.h", 76): lambda s: (OUT, "SolveParameter: 60 halvings of [0, 1] leave an interval of 2^-60 (about 1e-18, below one unit in the last place of a double near 1), which is the precision stated in the Bezier and Conic rows; 59 or 61 halvings or one more or fewer iteration move the parameter by less than 1e-17, far below the 1e-10 tolerance of the table; a count of 30 would be caught (error 1e-9), which is why the count is 60"),
    ("census39_mappers.h", 78): lambda s: (EQ, "SolveParameter: x_of_t(mid) < x versus <=: they differ only when the curve value at the midpoint equals x exactly, in which case either bound moves to mid and the interval still contains the root, so the result is the same to within the interval width"),
    ("census39_mappers.h", 110): lambda s: (EQ, "EvalMapper, Sine Summation: the number of numbers is a positive multiple of 3 (checked above), and i is a multiple of 3, so i + 2 == p.size() never occurs; < and <= give the same loop, and i + 1 < size is true for exactly the same multiples of 3 as i + 2 < size"),
    ("census39_mappers.h", 113): lambda s: (EQ, "EvalMapper, Sinc: sin(u) / u is an even function of u, so the sign of u does not change the value (and u == 0 is tested for equality with 0, unchanged by a sign)"),
}
out = []
for spec in sys.argv[1:]:
    name, path = spec.split("=", 1)
    g = json.load(open(path, encoding="utf-8"))
    for s in g["survivors"]:
        key = (os.path.basename(s["file"]), s["line"])
        label, reason = R[key](s)
        out.append({"gate": name, "file": s["file"], "line": s["line"], "operator": s["operator"], "mutation": s["desc"], "label": label, "reason": reason})
json.dump(out, open("tools/xo/family_harness/censusthirtynine_survivor_labels.json", "w"), indent=1)
print(len(out), "survivors labelled")
