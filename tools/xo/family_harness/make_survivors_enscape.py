#!/usr/bin/env python3
"""Writes parity/qc/w0_p2_enscape_gate/survivors.json from the eleven mutgate2 outputs (<tag>_<group>_<seed>.json in --gatedir) and a label file.

    python3 tools/xo/family_harness/make_survivors_enscape.py --gatedir DIR --tag f --seed N --labels tools/xo/family_harness/enscape_survivor_labels.json

The label file is a list of {"file", "line", "mutated", "label", "reason"} and is matched to a survivor by file, line and mutated text; a survivor with no label stops the
script. A label 'ub-killed-by-asan' needs an AddressSanitizer record (asan_<group>.json beside the output) for the same file, line and mutated text; 'outside the claim'
needs a reason. The mutgate2 outputs themselves are copied byte for byte by make_manifest_enscape.py and never edited."""
import argparse
import json
import os
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
ap = argparse.ArgumentParser()
ap.add_argument("--gatedir", required=True)
ap.add_argument("--tag", default="f")
ap.add_argument("--seed", required=True)
ap.add_argument("--labels", required=True)
ap.add_argument("--out", default=os.path.join(ROOT, "parity", "qc", "w0_p2_enscape_gate", "survivors.json"))
a = ap.parse_args()
GROUPS = ["sq29", "sq21", "calc", "ies", "post", "small", "out", "cam", "grade", "rm", "anim"]
labels = {(l["file"], l["line"], l["mutated"].strip()): l for l in json.load(open(a.labels, encoding="utf-8"))}
outdir = os.path.dirname(a.out)
groups, counts, bad = {}, {}, []
for g in GROUPS:
    name = "%s_%s_%s.json" % (a.tag, g, a.seed)
    d = json.load(open(os.path.join(a.gatedir, name), encoding="utf-8"))
    asan = []
    for gg in ({g, "calc"} if g == "ies" else {g}):  # the table-read group 'ies' and the metering group 'calc' share one header and one record file
        asan_path = os.path.join(outdir, "asan_%s.json" % gg)
        asan += json.load(open(asan_path, encoding="utf-8")) if os.path.exists(asan_path) else []
    asan_keys = {(x["file"], x["line"], x["mutated"].strip()) for x in asan if x["status"] == "killed (asan)"}
    rows = []
    for s in d["survivors"]:
        key = (s["file"], s["line"], s["mutated"].strip())
        l = labels.get(key)
        if not l:
            bad.append("no label: %s:%d %s" % key[:2] + (key[2],))
            continue
        if l["label"] == "ub-killed-by-asan" and key not in asan_keys:
            bad.append("no asan record: %s:%d %s" % (key[0], key[1], key[2]))
        rows.append({"file": s["file"], "line": s["line"], "operator": s["operator"], "desc": s["desc"], "mutated": s["mutated"].strip(), "label": l["label"], "reason": l["reason"]})
        counts[l["label"]] = counts.get(l["label"], 0) + 1
    groups[g] = {"gate": name, "mutants": d["mutants_tried"], "killed": d["killed"], "survived": d["survived"], "rate": d["kill_rate"], "survivors": rows}
if bad:
    sys.exit("\n".join(bad))
total = sum(counts.values())
just = "%d survivors in all over the %s claim groups: %s; reasons per mutant in parity/qc/w0_p2_enscape_gate/survivors.json" % (
    total, "eleven" if len(GROUPS) == 11 else str(len(GROUPS)), ", ".join("%d %s" % (counts[k], k) for k in sorted(counts)))
json.dump({"groups": groups, "justified": [just]}, open(a.out, "w", encoding="utf-8"), indent=1)
print(just)
