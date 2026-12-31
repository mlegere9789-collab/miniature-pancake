#!/usr/bin/env python3
"""Writes censusthirtyfour_survivor_labels.json: every survivor of the census34 gate JSON with its label and reason (run from the repository root:
python3 tools/xo/family_harness/make_survivors_censusthirtyfour.py settings=PATH)."""
import json
import os
import sys

EQ = "equivalent"
R = {
    43: "FlagSpec: lo and hi are only read for the kinds Count and Real (Normalise, branches for those kinds); a Flag spec never reads them, so 0 or 1 behaves the same",
    49: "ChoiceSpec: lo and hi are only read for the kinds Count and Real (Normalise, branches for those kinds); a Choice spec never reads them, so 0 or 1 behaves the same",
    79: "Normalise, Count branch: v is only read after ParseWhole returned true, and ParseWhole assigns *out on every path that returns true, so the initial value is never observed",
    83: "Normalise, Real branch: v is only read after ParseReal returned true, and ParseReal assigns *out on every path that returns true, so the initial value is never observed",
}
out = []
for spec in sys.argv[1:]:
    name, path = spec.split("=", 1)
    g = json.load(open(path, encoding="utf-8"))
    for s in g["survivors"]:
        out.append({"gate": name, "file": s["file"], "line": s["line"], "operator": s["operator"], "mutation": s["desc"], "label": EQ, "reason": R[s["line"]]})
json.dump(out, open("tools/xo/family_harness/censusthirtyfour_survivor_labels.json", "w"), indent=1)
print(len(out), "survivors labelled")
