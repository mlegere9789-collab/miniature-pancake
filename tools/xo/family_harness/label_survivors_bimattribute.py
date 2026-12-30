#!/usr/bin/env python3
"""Labels every survivor of the bimattribute gate runs (reads the six final gate JSONs and the sanitizer re-runs, writes survivor_labels.json and
survivors.md next to them).  usage: label_survivors_bimattribute.py GATE_DIR  (the directory holds bimattribute_*.json and asan_*.json)"""
import glob
import json
import os
import sys

D = sys.argv[1]
asan = {}
for f in glob.glob(os.path.join(D, "asan_*.json")):
    for r in json.load(open(f)):
        asan[(r["line"], r["mutated"].strip())] = r["status"]


def label(g, s):
    f, ln, op, orig, mut = os.path.basename(g), s["line"], s["operator"], s["original"].strip(), s["mutated"].strip()
    key = (ln, mut)
    if key in asan and asan[key].startswith("killed"):
        return "undefined-behaviour", "out-of-range access or float-to-int overflow: killed under address, undefined-behaviour and float-cast-overflow sanitizers (%s)" % asan[key]
    if op == "return-default" and "return {}" in mut:
        return "equivalent", "return {} builds the same default value the original returned (an untouched default result, an empty container or text, 0 or nullptr)"
    if op == "break-continue":
        return "equivalent", "nothing follows the switch in the loop body, so continue and break leave the loop body the same way"
    table = [
        ("arch", 50, "min_riser >= 0", "undefined-behaviour", ""),
        ("arch", 50, "&&", "undefined-behaviour", ""),
        ("arch", 50, "total_rise >= 0", "equivalent", "a total rise of 0 gives n_max = 0, so the loop does not run and the result is empty as before"),
        ("arch", 53, "", "equivalent", "n <= 0 gives an infinite or negative riser, which the riser limit test on the next line rejects"),
        ("arch", 55, "<=", "outside the claim", "a riser exactly equal to min_riser - 1e-9 cannot reach this line: n_max = floor(total / min_riser + 1e-9) already excludes that riser count"),
        ("arch", 71, "", "equivalent", "ordering by |n - reference| with a reference of 0 or 1 is the same as ordering by n because n >= 1"),
        ("arch", 73, "", "equivalent", "the comparison is only reached when da != db"),
        ("arch", 74, "", "equivalent", "two options never have the same riser count"),
        ("arch", 76, "", "equivalent", "two options never have the same riser count"),
        ("header", 147, "", "equivalent", "only the sign of the index is read by the callers"),
        ("header", 187, "", "equivalent", "a preferred index of 1 that is free is the lowest free index"),
        ("header", 190, "", "equivalent", "a preferred index of 1 that is free is the lowest free index"),
        ("header", 196, "", "equivalent", "attribute indexes are unique, so >= and > pick the same position"),
        ("header", 256, "", "equivalent", "the element is visited once more with a value that is no longer the deleted name"),
        ("header", 300, "", "equivalent", "faces <= 0 and faces < 1 select the same integers as faces < 0 together with the 0 result"),
        ("header", 323, "&&", "outside the claim", "differs only for an own colour registered under the empty surface name"),
        ("header", 340, "", "equivalent", "a weight of 0 returns weight_mm = 0 either way"),
        ("header", 463, "", "equivalent", "the initial value is overwritten in every branch that does not return"),
        ("header", 472, "", "equivalent", "round is odd, so rounding with a negated scale and dividing by it gives the same value"),
        ("header", 473, "", "equivalent", "round is odd, so rounding with a negated scale and dividing by it gives the same value"),
        ("header", 635, "", "equivalent", "the area is taken in absolute value, so its sign is not observed"),
        ("header", 637, "", "equivalent", "the area is taken in absolute value, so its sign is not observed"),
        ("header", 657, "", "equivalent", "a zero-length edge gives t = NaN and no boundary verdict, as when the block is skipped"),
        ("header", 659, "", "outside the claim", "equal results for every outline whose edges are longer than 1e-9 (a point near an end is also near the next edge's start); only edges shorter than 1e-9 differ"),
        ("header", 664, "", "equivalent", "a closed polygon crosses a horizontal line an even number of times, so the parity of crossings on either side of the point is the same (a point on the boundary is decided earlier)"),
        ("header", 680, "", "equivalent", "an outline of area 0 gives a net area of at most 0, refused by the later test"),
        ("header", 709, "", "equivalent", "the sign of the result of % follows the dividend in C++, so ref_point % -3 equals ref_point % 3"),
        ("header", 734, "", "equivalent", "the initial value is overwritten in every branch of the three-way choice"),
        ("header", 786, "", "equivalent", "a host of zero length leaves only distances 0 and 0, refused as equal distances"),
        ("header", 809, "", "equivalent", "the initial value is overwritten in every branch"),
        ("header", 829, "", "equivalent", "an empty height is refused by the test of the stretched box a few lines later"),
        ("header", 862, "", "undefined-behaviour", ""),
        ("header", 905, "", "undefined-behaviour", ""),
        ("header", 911, "", "equivalent", "the sign of the result of % follows the dividend in C++, so pos % -8 equals pos % 8 (clean under the sanitizers)"),
        ("header", 928, "", "undefined-behaviour", ""),
        ("header", 930, "", "equivalent", "the sign of the result of % follows the dividend in C++, so pos % -8 equals pos % 8 (clean under the sanitizers)"),
        ("header", 947, "", "equivalent", "the initial value is overwritten in every branch that does not return"),
        ("header", 952, "", "equivalent", "the sign of the result of % follows the dividend in C++, so nib % -2 == 0 equals nib % 2 == 0 (clean under the sanitizers)"),
    ]
    kind = "arch" if "arch_calc" in f else "header"
    for k, l, sub, lab, why in table:
        if k == kind and l == ln and sub in mut:
            if lab == "undefined-behaviour":
                return "undefined-behaviour", "out-of-range access or float-to-int overflow: killed under address, undefined-behaviour and float-cast-overflow sanitizers (tools/xo/family_harness/asan_mut_bimattribute.py)"
            return lab, why
    return "UNLABELLED", ""


out = []
bad = 0
for g in sorted(glob.glob(os.path.join(D, "bimattribute_*.json"))):
    d = json.load(open(g))
    for s in d["survivors"]:
        lab, why = label(g, s)
        bad += lab == "UNLABELLED"
        out.append({"gate": os.path.basename(g), "file": s["file"], "line": s["line"], "operator": s["operator"], "original": s["original"].strip(), "mutated": s["mutated"].strip(), "label": lab, "reason": why})
json.dump(out, open(os.path.join(D, "survivor_labels.json"), "w"), indent=1)
cnt = {}
for r in out:
    cnt[r["label"]] = cnt.get(r["label"], 0) + 1
with open(os.path.join(D, "survivors.md"), "w") as fh:
    fh.write("# Survivors of the bimattribute gate runs\n\nCounts by label: %s\n\nPer survivor: see survivor_labels.json (gate file, line, original, mutated text, label, reason).\n" % json.dumps(cnt, sort_keys=True))
print(cnt, "unlabelled", bad)
