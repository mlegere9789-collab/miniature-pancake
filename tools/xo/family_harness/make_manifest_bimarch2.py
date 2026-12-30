#!/usr/bin/env python3
"""Writes tools/xo/batch_bimarch2.json (presubmit manifest), copies the final gate JSON(s) into parity/qc/w0_p2_bimarch2_gate/ byte for byte and
writes parity/qc/w0_p2_bimarch2_mutants.jsonl (one record per row).  usage: make_manifest_bimarch2.py --gate G.json [--gate G2.json ...] --scope TEXT
[--justify TEXT ...]   (rows and clauses come from bimarch2_rows.json, made by apply_register_bimarch2.py)"""
import argparse
import json
import os
import shutil

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
ap = argparse.ArgumentParser()
ap.add_argument("--gate", action="append", required=True)
ap.add_argument("--scope", default="")
ap.add_argument("--justify", action="append", default=[])
a = ap.parse_args()
d = os.path.join(ROOT, "parity", "qc", "w0_p2_bimarch2_gate")
os.makedirs(d, exist_ok=True)
rel, stats = [], []
for i, g in enumerate(a.gate):
    name = "bimarch2_group_%d.json" % (i + 1)
    shutil.copyfile(g, os.path.join(d, name))
    rel.append("parity/qc/w0_p2_bimarch2_gate/" + name)
    stats.append(json.load(open(g, encoding="utf-8")))
rows = json.load(open(os.path.join(ROOT, "tools", "xo", "family_harness", "bimarch2_rows.json"), encoding="utf-8"))
man = {"batch_id": "p2-bimarch2", "branch": "w0-p2-bimarch2", "scope_note": a.scope, "legacy": False,
       "split_rows": [r["remainder"] for r in rows], "rows": [{"id": r["id"], "tests": [r["test"]], "clauses": r["clauses"], "gate_files": rel, "own_mutants": 0, "own_killed": 0, "split_rows": [r["remainder"]]} for r in rows]}
json.dump(man, open(os.path.join(ROOT, "tools", "xo", "batch_bimarch2.json"), "w"), indent=1)
k = sum(s["killed"] for s in stats)
sv = sum(s["survived"] for s in stats)
lines = []
for r in rows:
    lines.append(json.dumps({"row": r["id"], "tests": [r["test"]], "files": sum((s.get("files", []) for s in stats), []), "gate_files": rel, "gate_kill_rate": round(k / float(k + sv), 4),
                             "gate_mutants": sum(s["mutants_tried"] - s.get("compile_failed", 0) for s in stats), "gate_group": "bimarch2_family", "gate_scope": a.scope,
                             "survivors_justified": a.justify, "own_mutants": 0, "own_killed": 0}))
open(os.path.join(ROOT, "parity", "qc", "w0_p2_bimarch2_mutants.jsonl"), "w").write("\n".join(lines) + "\n")
print("rows %d, killed %d survived %d" % (len(rows), k, sv))
