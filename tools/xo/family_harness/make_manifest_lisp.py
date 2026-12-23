#!/usr/bin/env python3
"""Writes tools/xo/batch_lisp.json (presubmit manifest) and the QC record of the AutoLISP family from lisp_rows.json and one family-level gate JSON.

    python3 tools/xo/family_harness/make_manifest_lisp.py --gate S/lisp1/gate_final.json [--scope TEXT] [--justify TEXT ...]
Outputs: tools/xo/batch_lisp.json, parity/qc/w0_p1_lisp_gate/lisp_family.json (copy of the gate JSON), parity/qc/w0_p1_lisp_mutants.jsonl (one line per row).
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
a = ap.parse_args()
rows = json.load(open(os.path.join(ROOT, "tools", "xo", "family_harness", "lisp_rows.json"), encoding="utf-8"))
g = json.load(open(a.gate, encoding="utf-8"))
rel = "parity/qc/w0_p1_lisp_gate/lisp_family.json"
os.makedirs(os.path.join(ROOT, "parity", "qc", "w0_p1_lisp_gate"), exist_ok=True)
shutil.copyfile(a.gate, os.path.join(ROOT, rel))
valid = g["mutants_tried"] - g.get("compile_failed", 0)
rate = g["killed"] / float(g["killed"] + g["survived"])
manifest = {"batch_id": "p1-lisp", "branch": "w0-p1-lisp",
            "scope_note": "The credits cover the AutoLISP interpreter (dino8-app/src/script/Lisp.cpp) through one table-driven harness; each statement is narrowed to the functions its table pins.",
            "rows": []}
split = {x["parent"]: x["id"] for x in json.load(open(os.path.join(ROOT, "tools", "xo", "family_harness", "lisp_split_rows.json"), encoding="utf-8"))}
manifest["split_rows"] = sorted(split.values())
lines = []
for r in rows:
    manifest["rows"].append({"id": r["id"], "tests": [r["test"]], "clauses": r["clauses"], "gate_files": [rel], "own_mutants": 0, "own_killed": 0, "split_rows": [split[r["id"]]]})
    lines.append(json.dumps({"row": r["id"], "tests": [r["test"]], "files": g.get("files", []), "gate_files": [rel], "gate_kill_rate": round(rate, 4), "gate_mutants": valid,
                             "gate_group": "lisp_family", "gate_scope": a.scope, "survivors_justified": a.justify, "own_mutants": 0, "own_killed": 0}))
with open(os.path.join(ROOT, "tools", "xo", "batch_lisp.json"), "w", encoding="utf-8") as f:
    json.dump(manifest, f, indent=1)
    f.write("\n")
with open(os.path.join(ROOT, "parity", "qc", "w0_p1_lisp_mutants.jsonl"), "w", encoding="utf-8") as f:
    f.write("\n".join(lines) + "\n")
print("wrote manifest for %d rows; gate valid %d, rate %.3f" % (len(rows), valid, rate))
