#!/usr/bin/env python3
"""Writes parity/qc/w0_p2_census122_gate/survivors.json from the mutgate2 outputs, the sanitizer runs and the label file.

    python3 tools/xo/family_harness/make_survivors_censusonehundredtwentytwo.py --gate falloff=PATH --gate transform=PATH --gate meshedit=PATH \
        [--asan PATH ...] [--labels tools/xo/family_harness/censusonehundredtwentytwo_survivor_labels.json]

Every survivor of every gate must be accounted for: either a label (file name and line, kind 'equivalent' with a proof, or
'outside_claim' with the reason the rows do not claim it) or a sanitizer run that killed it (an out-of-range loop bound is undefined
behaviour; AddressSanitizer abort = kill). A survivor without either makes the script exit 1 and nothing is written. The number of
survivors behind each label comes from the gate files, never from the label file.
"""
import argparse
import json
import os
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
ap = argparse.ArgumentParser()
ap.add_argument("--gate", action="append", required=True)
ap.add_argument("--asan", action="append", default=[])
ap.add_argument("--labels", default=os.path.join(ROOT, "tools", "xo", "family_harness", "censusonehundredtwentytwo_survivor_labels.json"))
ap.add_argument("--out", default=os.path.join(ROOT, "parity", "qc", "w0_p2_census122_gate", "survivors.json"))
ap.add_argument("--seed", default="")
a = ap.parse_args()

labels = json.load(open(a.labels, encoding="utf-8"))
by_key = {}
for lab in labels:
    by_key[(lab["file"], lab["line"])] = lab
asan_runs = []
for p in a.asan:
    for r in json.load(open(p, encoding="utf-8")):
        asan_runs.append(r)
killed_asan = {(os.path.basename(r["file"]), r["line"], r["mutated"].strip()) for r in asan_runs if r.get("status", "").startswith("killed")}

counts = {}
unaccounted = []
asan_used = []
groups = {}
for spec in a.gate:
    name, path = spec.split("=", 1)
    g = json.load(open(path, encoding="utf-8"))
    groups[name] = {"tried": g["mutants_tried"], "killed": g["killed"], "survived": g["survived"], "compile_failed": g["compile_failed"], "kill_rate": g["kill_rate"], "seed": g.get("seed")}
    for s in g["survivors"]:
        base = os.path.basename(s["file"])
        key = (base, s["line"])
        if (base, s["line"], s["mutated"].strip()) in killed_asan:
            asan_used.append((name, s))
            continue
        if key in by_key:
            counts[key] = counts.get(key, 0) + 1
        else:
            unaccounted.append((name, base, s["line"], s["mutated"].strip()))
if unaccounted:
    for u in unaccounted:
        print("UNACCOUNTED survivor:", u)
    sys.exit(1)
stale = [k for k in by_key if k not in counts]
if stale:
    print("labels without a survivor in these gate files:", stale)
    sys.exit(1)

out = {"note": "Survivors of the mutgate2 runs at the branch tip%s. Every survivor is either provably equivalent (proof given), outside what the rows claim (reason given), or an out-of-range loop bound that is undefined behaviour and was killed in a sanitizer run (AddressSanitizer, abort = kill). Nothing is excluded from the gated ranges; counts per label are taken from the gate files." % ((" (seed %s)" % a.seed) if a.seed else ""),
       "gate_groups": groups,
       "sanitizer_runs": [],
       "equivalent": [], "outside_claim": [],
       "not_pinned": [{"file": "dino8-kernel/include/dino8/kernel/model_settings_table.h", "line": 241,
                       "text": "the 'expected a finite number' message of the real branch is not pinned and no row claims it. The isfinite check runs before the range check, so a text such as 1e999 is refused with that message, not with 'outside the allowed range'; the tests pin that such texts are refused and name the setting, not which of the two messages says so"}],
       "gate_coverage_note": "mutgate2 does not generate a delete-if-guard mutant. The 0.968 gate rate therefore did not cover the overflow guard (the 'if (v > lim)' early refusal in the digit loop of the whole-number branch of Canonical, model_settings_table.h). The own mutant 'overflow guard deleted' (own_mutants_<row>.json, round of own_mutants_censusonehundredtwentytwo.py) stands in for it for the six whole-number rows; it is killed by the wrap-around texts 2^64+lo, 2^64+mid, 2^64+hi, 2^63+1, 2^65+1 and their sign and leading-zero variants. A second variant that only raises the guard limit is behaviourally equivalent (the final range check refuses the value) and is not counted."}
for key in sorted(by_key, key=lambda k: (k[0], k[1])):
    lab = by_key[key]
    entry = {"file": lab["file"], "line": lab["line"], "mutants": counts[key], "reason": lab["reason"]}
    out["equivalent" if lab["kind"] == "equivalent" else "outside_claim"].append(entry)
seen_runs = set()
for grp, s in asan_used:
    key = (os.path.basename(s["file"]), s["line"], s["mutated"].strip())
    if key in seen_runs:
        continue
    seen_runs.add(key)
    run = [r for r in asan_runs if (os.path.basename(r["file"]), r["line"], r["mutated"].strip()) == key and r.get("status", "").startswith("killed")][0]
    run = dict(run)
    run["group"] = grp
    run["method"] = ("the mutated file compiled with -fsanitize=address and linked with the family tests; the out-of-range read is inside an uninstrumented library call, so the run adds -D_GLIBCXX_ASSERTIONS and the vector index check aborts"
                     if "assertion" in run["status"] else "the mutated file compiled with -fsanitize=address and linked with the family tests (abort = kill)")
    out["sanitizer_runs"].append(run)
os.makedirs(os.path.dirname(a.out), exist_ok=True)
with open(a.out, "w", encoding="utf-8", newline="\n") as f:
    json.dump(out, f, indent=1)
    f.write("\n")
print("survivors: %d labelled lines (%d equivalent, %d outside the claim), %d sanitizer kills" % (len(by_key), len(out["equivalent"]), len(out["outside_claim"]), len(out["sanitizer_runs"])))
