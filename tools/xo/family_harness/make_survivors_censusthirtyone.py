#!/usr/bin/env python3
"""Writes censusthirtyone_survivor_labels.json: every survivor of the three census31 gate JSONs with its label and the reason (run from the repository root:
python3 tools/xo/family_harness/make_survivors_censusthirtyone.py doc=PATH table=PATH apply=PATH)."""
import json
import os
import sys

EQ = "equivalent"
OPT = ("ParseDouble/ParseInt: `return {}` of a std::optional return type is a disengaged optional, which is exactly what `return std::nullopt` is, so the returned value is the same "
       "object state")
R = {
    ("editor_operators.h", 69): lambda s: (EQ, OPT),
    ("editor_operators.h", 72): lambda s: (EQ, OPT),
    ("editor_operators.h", 76): lambda s: (EQ, OPT),
    ("editor_operators.h", 79): lambda s: (EQ, OPT),
    ("editor_operators.h", 117): lambda s: (EQ, "Load: `w[3].rfind(\"next=\", 0) == 0` (and the same test of \"active=\") asks whether the word starts with the prefix; rfind(prefix, 1) returns the last "
     "match at position 0 or 1, and a match at position 1 together with one at position 0 would need the first two letters of the prefix to be equal, which they are not for \"active=\" and "
     "\"next=\"; a match at 1 alone gives 1, not 0, as a no-match gives npos, so the comparison with 0 gives the same truth value for every word"),
}
out = []
for spec in sys.argv[1:]:
    name, path = spec.split("=", 1)
    g = json.load(open(path, encoding="utf-8"))
    for s in g["survivors"]:
        key = (os.path.basename(s["file"]), s["line"])
        label, reason = R[key](s)
        out.append({"gate": name, "file": s["file"], "line": s["line"], "operator": s["operator"], "mutation": s["desc"], "label": label, "reason": reason})
json.dump(out, open("tools/xo/family_harness/censusthirtyone_survivor_labels.json", "w"), indent=1)
print(len(out), "survivors labelled")
