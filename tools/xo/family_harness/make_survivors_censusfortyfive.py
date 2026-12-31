#!/usr/bin/env python3
"""Writes censusfortyfive_survivor_labels.json: every survivor of the census45 gate JSONs with its label and reason (run from the repository root:
python3 tools/xo/family_harness/make_survivors_censusfortyfive.py part_a=PATH part_b=PATH)."""
import json
import sys

EQ = "equivalent"
UNUSED = "the spec builders fill every field of the record; lo, hi and multiline are read by Normalise only for the kinds that use them (Count and Real: lo and hi; Text: lo, hi and multiline; Url: hi), so a different value in a field the kind never reads changes no answer"
R = {
    45: UNUSED + " (Flag reads none of them)",
    47: UNUSED + " (Count never reads multiline)",
    49: UNUSED + " (Real never reads multiline)",
    51: UNUSED + " (Choice reads none of them)",
    56: UNUSED + " (Url never reads lo or multiline)",
    57: UNUSED + " (Date reads none of them)",
    106: "CalendarDate: starting the digit check at index 1 leaves index 0 unchecked; a non-digit at index 0 makes atoi of the four year characters at most 999 (leading blanks and a sign are skipped, three digits at most), which the year range check below refuses at 1900, so the answer is the same",
    108: "CalendarDate: atoi stops at the first non-digit, and the pattern check before it guarantees a dash at index 4, so a longer or negative-length substr (the whole text, 'YYYY-' or 'YYYY-MM-DD') gives the same year",
    109: "CalendarDate: atoi stops at the first non-digit, and the pattern check guarantees a dash at index 7, so a longer substr from index 5 (three characters, or the rest of the text) gives the same month",
    110: "CalendarDate: the text has exactly 10 characters, so a substr of three characters from index 8 or of the rest is clamped to the same two characters",
    112: "CalendarDate: in C++ the remainder takes the sign of the dividend, so year % -4 equals year % 4 (likewise 100 and 400), and the result is only compared with 0",
    126: "Normalise, Count branch: v is only read after ParseWhole returned true, and ParseWhole assigns *out on every path that returns true, so the initial value is never observed",
    130: "Normalise, Real branch: v is only read after ParseReal returned true, and ParseReal assigns *out on every path that returns true, so the initial value is never observed",
    167: "UnescapeLine: when the backslash is the last character, k + 1 equals v.size(); the mutant then reads v[v.size()], which std::string defines as the terminating zero character, and that is neither a backslash nor n, so the function still returns false (the same holds for the 1 -> 0 form, where the loop condition makes k < v.size() and the next read is the terminating zero or a following character already covered by the escape check)",
}
out = []
for spec in sys.argv[1:]:
    name, path = spec.split("=", 1)
    g = json.load(open(path, encoding="utf-8"))
    for s in g["survivors"] if "survivors" in g else [m for m in g["all_mutants"] if m.get("status") == "survived"]:
        out.append({"gate": name, "file": s["file"], "line": s["line"], "operator": s["operator"], "mutation": s["desc"], "label": EQ, "reason": R[s["line"]]})
json.dump(out, open("tools/xo/family_harness/censusfortyfive_survivor_labels.json", "w"), indent=1)
print(len(out), "survivors labelled")
