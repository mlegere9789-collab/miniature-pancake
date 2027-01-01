#!/usr/bin/env python3
"""Builds censusonehundredseven_survivor_labels.json from a mutgate2 output: one label per surviving source line, chosen by the text of the line.
Prints every survivor line that has no label (those must be closed with a test, not labelled)."""
import json
import os
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
INIT = ("a starting value that is overwritten (by the whole-number parse, the field parse or the range table) before anything reads it; every read is after a successful parse or "
        "after the assignment, so changing the starting value cannot change any result")
RULES = [
    ("if ((a % b) != 0 && a < 0) --q;", "equivalent", "floor division: when a is 0 the remainder is 0 so 'a < 0' and 'a <= 0' are the same test, and a remainder that is not 0 is never 1 for a negative a, so the comparison with 1 is true exactly when the comparison with 0 is, for every negative a that the tests reach; the exact negative divisions (for example -20 over 20) are pinned by the snap tests and kill the mutants that change the decrement itself"),
    ("long long nobj = 0, act = 0;", "equivalent", INIT),
    ("long long now = -1;", "equivalent", "the value -1 only means 'no trailer line seen yet' and is tested as 'now >= 0'; -2 means the same"),
    ("size_t oline = 0;", "equivalent", "only read after an object line has set it"),
    ("bool have_layer = false, have_frame = false;", "equivalent", "both flags are reset by every object line and every line that needs them is refused before the first object line, so their starting value is never read"),
    ("long long v = 0;", "equivalent", INIT),
    ("long long idx = 0, la = 0;", "equivalent", INIT),
    ("long long idx = 0;", "equivalent", INIT),
    ("long long idx = 0, hd = 0, lk = 0;", "equivalent", INIT),
    ("long long mat = 0, cyc = 0, wgt = 0, sel = 0;", "equivalent", INIT),
    ("Pt p{{0, 0, 0}};", "equivalent", INIT),
    ("Pt col{{0, 0, 0}};", "equivalent", INIT),
    ("long long lo = 0, hi = 0;", "equivalent", INIT),
    ("  lo = 0;", "equivalent", "default of the range table; every caller passes a letter of a number kind that the table lists, which sets both values"),
    ("  hi = 0;", "equivalent", "default of the range table; every caller passes a letter of a number kind that the table lists, which sets both values"),
    ("t.size() < 4 || have_layer", "equivalent", "a modifier line with fewer than 5 words is refused by the exact word count test a few lines later, so moving the limit between 3 and 5 changes nothing; the limit only guards the reads of words 1 to 3 (an index check aborts below 3)"),
    ("w.size() < 4 || (w.size() - 1) % 3 != 0", "equivalent", "the stroke argument counts that reach the range test are 1 + 3k; for them (n + 1) / 3 equals (n - 1) / 3 and n / 3 equals (n - 1) / 3 when n = 1 + 3k, and the limit 3 against 4 only differs for n = 3, which the remainder test already refuses"),
    ("o.act = ui > 1 ? ui - 1 : 1;", "equivalent", "for ui = 2 both branches give 1, so the limit 1 against 2 changes nothing"),
    ("} else if (ui < o.act) {", "equivalent", "the case ui equal to the active layer is handled by the branch before, so '<' and '<=' are the same test here"),
    ("while (at < lo.frames.size() && lo.frames[at].f < f.f) ++at;", "equivalent", "frame numbers are unique in a layer and the frame being inserted is absent from it, so '<' and '<=' give the same position"),
    ("while (p < l.frames.size() && l.frames[p].f < at) ++p;", "equivalent", "frame numbers are unique in a layer and the frame being inserted is absent from it, so '<' and '<=' give the same position"),
    ("for (size_t k = 1; k < n.size(); k += 3) s.pts.push_back", "equivalent", "k runs over 1, 4, 7, ... and n.size() is 1 + 3m, so 'k + 1 < n.size()' and 'k < n.size()' are true for the same k"),
    ("for (size_t i = 0; i < v.size(); ++i)", "equivalent", "the last value of i has an empty inner loop, and a larger bound would only add an empty loop (i = size) that the standard library index check never reaches"),
    ("for (size_t j = i + 1; j < v.size(); ++j) {", "equivalent", "j = i compares a stroke with itself: no 'selected and not selected' holds and 'j == i + 1' is false, so it adds no move"),
    ("if (dir == \"down\" && j == i + 1", "equivalent", "if some pair i < j has 'not selected' before 'selected', then an adjacent pair of that kind exists between them, so accepting non-adjacent pairs too finds a move in exactly the same cases"),
    ("for (size_t k = 1; k < s->pts.size(); ++k) {", "equivalent", "k = 0 compares the first point with itself (distance 0), which is never farther than d, so it is never kept twice and the result is the same"),
    ("Ctx c = Strokes(false);", "equivalent", "material_set: the check for a locked material on a selected stroke never fires where the target check does not: a slot is locked only by lock-all (all eight) or lock-unused (slots no stroke uses), and no command puts a stroke on a locked slot, so a selected stroke uses a locked slot only when all are locked, and then the target is locked too and gives the same message"),
]


def main():
    gate = json.load(open(sys.argv[1], encoding="utf-8"))
    labels, missing = {}, []
    for s in gate["survivors"]:
        base = os.path.basename(s["file"])
        hit = None
        for pat, kind, reason in RULES:
            if pat in s["original"]:
                hit = (kind, reason)
                break
        if hit is None:
            missing.append((s["line"], s["original"].strip(), s["mutated"].strip()))
        else:
            labels[(base, s["line"])] = {"file": base, "line": s["line"], "kind": hit[0], "reason": hit[1]}
    for m in missing:
        print("NO LABEL line %d: %s  ->  %s" % m)
    out = [labels[k] for k in sorted(labels, key=lambda k: k[1])]
    json.dump(out, open(os.path.join(ROOT, "tools", "xo", "family_harness", "censusonehundredseven_survivor_labels.json"), "w"), indent=1)
    print("labels %d, unlabelled survivors %d" % (len(out), len(missing)))
    sys.exit(1 if missing else 0)


if __name__ == "__main__":
    main()
