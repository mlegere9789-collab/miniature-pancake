#!/usr/bin/env python3
"""Writes censusfortytwo_survivor_labels.json: every survivor of the census42 gate JSON with its label and the reason (run from the repository root:
python3 tools/xo/family_harness/make_survivors_censusfortytwo.py settings=PATH)."""
import json
import os
import sys

EQ = "equivalent"
R = {
    ("models", 72): (EQ, "PlainNumber: `i < t.size()` against `<=`: at i equal to size() the read t[i] of a std::string is the terminating null character (defined since C++11), which is not '-', so the sign test is false either way"),
    ("models", 74): (EQ, "PlainNumber: the digit loop with `<=` reads the terminating null at i == size(), which is not a digit, so the loop stops at the same place"),
    ("models", 80): (EQ, "PlainNumber: the fraction digit loop with `<=` reads the terminating null at i == size(), which is not a digit, so the loop stops at the same place"),
    ("models", 88): (EQ, "ShortestText: the search for the fewest places stops at the first count that reads back exactly; every value that reaches it comes from at most 15 digits after the point (the parser's limit) or from the angle rounded to 9 places, so a count of 15 always succeeds and the extra iteration of a bound of 16 is never reached"),
    ("models", 133): (EQ, "Canonicalise (angle): fmod(v, -360.0) equals fmod(v, 360.0) for every v, because the result takes the sign of v and its size depends only on the size of the divisor"),
    ("models", 134): (EQ, "Canonicalise (angle): `v < 0` against `v <= 0` differs only at v == 0 (a +0 or -0 after fmod), where the branch adds 360, the rounding keeps 360 and the next line sets values from 360 up to 0 again, so the stored value is 0 either way"),
    ("models", 237): (EQ, "Store::Find: the value returned for an undeclared name is only compared with 0 by its callers (any negative number means not found)"),
}
out = []
for spec in sys.argv[1:]:
    name, path = spec.split("=", 1)
    g = json.load(open(path, encoding="utf-8"))
    for s in g["survivors"]:
        label, reason = R[(name, s["line"])]
        out.append({"gate": name, "file": s["file"], "line": s["line"], "operator": s["operator"], "mutation": s["desc"], "label": label, "reason": reason})
json.dump(out, open("tools/xo/family_harness/censusfortytwo_survivor_labels.json", "w"), indent=1)
print(len(out), "survivors labelled")
