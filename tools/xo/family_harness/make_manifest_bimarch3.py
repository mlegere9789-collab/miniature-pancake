#!/usr/bin/env python3
"""Writes tools/xo/batch_bimarch3.json (presubmit manifest), copies the final gate JSON(s) into parity/qc/w0_p2_bimarch3_gate/ byte for byte and writes
parity/qc/w0_p2_bimarch3_mutants.jsonl (one record per row).
usage: make_manifest_bimarch3.py --gate dxf=G1.json --gate units=G2.json --scope TEXT [--justify TEXT ...]   (rows and clauses come from bimarch3_rows.json)"""
import argparse
import json
import os
import shutil
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
ap = argparse.ArgumentParser()
ap.add_argument("--gate", action="append", required=True)
ap.add_argument("--scope", default="")
ap.add_argument("--justify", action="append", default=[])
a = ap.parse_args()
d = os.path.join(ROOT, "parity", "qc", "w0_p2_bimarch3_gate")
os.makedirs(d, exist_ok=True)
rel, stats, files = {}, {}, {}
for g in a.gate:
    key, path = g.split("=", 1)
    name = "bimarch3_%s.json" % key
    shutil.copyfile(path, os.path.join(d, name))
    rel[key] = "parity/qc/w0_p2_bimarch3_gate/" + name
    stats[key] = json.load(open(path, encoding="utf-8"))
    files[key] = stats[key].get("files", [])
rows = json.load(open(os.path.join(ROOT, "tools", "xo", "family_harness", "bimarch3_rows.json"), encoding="utf-8"))
man = {"batch_id": "p2-bimarch3", "branch": "w0-p2-bimarch3", "scope_note": a.scope, "legacy": False, "allow_test_edits": ["dino8-kernel/tests/extra/data/fam_bimarch3_data.h:generated table regenerated with added cases; every pre-existing line is kept apart from the numbering of the arrays and the counts of the block row (checked by comparing the lines with the numbering removed)"], "rows": []}
lines = []
for r in rows:
    key = "units" if r["test"].endswith("InsertionUnitScale") else "dxf"
    s = stats[key]
    man["rows"].append({"id": r["id"], "tests": [r["test"]], "clauses": r["clauses"], "gate_files": [rel[key]], "own_mutants": 0, "own_killed": 0, "split_rows": [r["remainder"]]})
    valid = s["mutants_tried"] - s.get("compile_failed", 0)
    lines.append(json.dumps({"row": r["id"], "tests": [r["test"]], "files": files[key], "gate_files": [rel[key]], "gate_kill_rate": round(s["killed"] / float(valid), 4) if valid else 0,
                             "gate_mutants": valid, "gate_group": "bimarch3_" + key, "gate_scope": a.scope, "survivors_justified": a.justify, "own_mutants": 0, "own_killed": 0}))
json.dump(man, open(os.path.join(ROOT, "tools", "xo", "batch_bimarch3.json"), "w"), indent=1)
open(os.path.join(ROOT, "parity", "qc", "w0_p2_bimarch3_mutants.jsonl"), "w").write("\n".join(lines) + "\n")
print("rows %d" % len(rows))
