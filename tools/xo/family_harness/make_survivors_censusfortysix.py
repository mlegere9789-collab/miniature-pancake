#!/usr/bin/env python3
"""Writes censusfortysix_survivor_labels.json: every survivor of the census46 gate JSONs with its label and reason (run from the repository root:
python3 tools/xo/family_harness/make_survivors_censusfortysix.py part_a=PATH part_b=PATH)."""
import json
import sys

EQ = "equivalent"
R = {
    94: "Normalise, Count branch: v is only read after ParseWhole returned true, and ParseWhole assigns *out on every path that returns true, so the initial value is never observed",
    98: "Normalise, Real branch: v is only read after ParseReal returned true, and ParseReal assigns *out on every path that returns true, so the initial value is never observed",
    128: "UnescapeLine: when the backslash is the last character, k + 1 equals v.size(); std::string defines v[v.size()] as the terminating zero character, which is not a backslash, so the function returns false whichever way the first comparison is made (k + 1 > size is false at equality and the read yields the terminating zero; k + 0 >= size is false for k < size and the same read follows)",
}
out = []
for spec in sys.argv[1:]:
    name, path = spec.split("=", 1)
    g = json.load(open(path, encoding="utf-8"))
    for s in g["survivors"] if "survivors" in g else [m for m in g["all_mutants"] if m.get("status") == "survived"]:
        out.append({"gate": name, "file": s["file"], "line": s["line"], "operator": s["operator"], "mutation": s["desc"], "label": EQ, "reason": R[s["line"]]})
json.dump(out, open("tools/xo/family_harness/censusfortysix_survivor_labels.json", "w"), indent=1)
print(len(out), "survivors labelled")
