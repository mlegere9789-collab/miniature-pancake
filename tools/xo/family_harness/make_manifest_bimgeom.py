#!/usr/bin/env python3
"""Writes the presubmit manifest tools/xo/batch_splitbim.json and the QC records of the bim geometry family from bimgeom_rows.json and one gate JSON.

    python3 tools/xo/family_harness/make_manifest_bimgeom.py --gate S/splitbim_gate_final.json --scope "..." [--justify "..."] [--own-mutants N --own-killed K]
"""
import argparse
import json
import os
import shutil

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
ap = argparse.ArgumentParser()
ap.add_argument("--gate", required=True)
ap.add_argument("--scope", default="")
ap.add_argument("--justify", action="append", default=[])
ap.add_argument("--own-mutants", type=int, default=0)
ap.add_argument("--own-killed", type=int, default=0)
a = ap.parse_args()
rows = json.load(open(os.path.join(ROOT, "tools", "xo", "family_harness", "bimgeom_rows.json"), encoding="utf-8"))
g = json.load(open(a.gate, encoding="utf-8"))
rel = "parity/qc/w0_p1_splitbim_gate/bimgeom_family.json"
os.makedirs(os.path.join(ROOT, "parity", "qc", "w0_p1_splitbim_gate"), exist_ok=True)
shutil.copyfile(a.gate, os.path.join(ROOT, rel))
valid = g["mutants_tried"] - g.get("compile_failed", 0)
rate = g["killed"] / float(g["killed"] + g["survived"])
manifest = {"batch_id": "p1-splitbim", "branch": "w0-p1-splitbim", "scope_note": a.scope, "rows": []}
lines = []
for r in rows:
    manifest["rows"].append({"id": r["id"], "tests": [r["test"]], "clauses": r["clauses"], "gate_files": [rel], "own_mutants": a.own_mutants, "own_killed": a.own_killed})
    lines.append(json.dumps({"row": r["id"], "tests": [r["test"]], "files": g.get("files", []), "gate_files": [rel], "gate_kill_rate": round(rate, 4), "gate_mutants": valid,
                             "gate_group": "bimgeom_family", "gate_scope": a.scope, "survivors_justified": a.justify, "own_mutants": a.own_mutants, "own_killed": a.own_killed}))
json.dump(manifest, open(os.path.join(ROOT, "tools", "xo", "batch_splitbim.json"), "w"), indent=1)
open(os.path.join(ROOT, "parity", "qc", "w0_p1_splitbim_mutants.jsonl"), "w").write("\n".join(lines) + "\n")
print("rows %d, gate valid %d, killed %d, rate %.3f" % (len(rows), valid, g["killed"], rate))
