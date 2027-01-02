#!/usr/bin/env python3
"""Writes the presubmit manifest and the QC mutants record for a family from pilot_rows.json and one family-level gate JSON.

    python3 tools/xo/family_harness/make_manifest.py --gate S/hp/gate_dxf.json [--branch w0-p0-harness] [--batch-id p0-6-harness]
        [--own-mutants N --own-killed K]

Outputs: tools/xo/family_harness/pilot_batch.json (manifest for tools/xo/presubmit.sh), parity/qc/w0_p0_harness_gate/<family>.json
(copy of the gate JSON) and parity/qc/w0_p0_harness_mutants.jsonl (one line per row, same keys as the earlier waves' *_mutants.jsonl).
"""
import argparse
import json
import os
import shutil

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
ap = argparse.ArgumentParser()
ap.add_argument("--gate", required=True)
ap.add_argument("--branch", default="w0-p0-harness")
ap.add_argument("--batch-id", default="p0-6-harness")
ap.add_argument("--family", default="dxf_entities_family")
ap.add_argument("--rows", default=os.path.join(ROOT, "tools", "xo", "family_harness", "pilot_rows.json"))
ap.add_argument("--justify", action="append", default=[], help="one justified survivor, free text (repeatable)")
ap.add_argument("--scope", default="", help="what part of the shared implementation the gate covered")
ap.add_argument("--own-mutants", type=int, default=0)
ap.add_argument("--own-killed", type=int, default=0)
a = ap.parse_args()
rows = json.load(open(a.rows, encoding="utf-8"))
g = json.load(open(a.gate, encoding="utf-8"))
rel = "parity/qc/w0_p0_harness_gate/%s.json" % a.family
os.makedirs(os.path.join(ROOT, "parity", "qc", "w0_p0_harness_gate"), exist_ok=True)
shutil.copyfile(a.gate, os.path.join(ROOT, rel))
valid = g["mutants_tried"] - g.get("compile_failed", 0)
rate = g["killed"] / float(g["killed"] + g["survived"])
manifest = {"batch_id": a.batch_id, "branch": a.branch, "scope_note": "These 25 credits cover one entity-agnostic group codec (dxf_doc Write and Read), differing only in the listed group codes; they do not claim entity geometry.", "rows": []}
lines = []
for r in rows:
    manifest["rows"].append({"id": r["id"], "tests": [r["test"]], "clauses": r["clauses"], "gate_files": [rel],
                             "own_mutants": a.own_mutants, "own_killed": a.own_killed})
    lines.append(json.dumps({"row": r["id"], "tests": [r["test"]], "files": g.get("files", []), "gate_files": [rel],
                             "gate_kill_rate": round(rate, 4), "gate_mutants": valid, "gate_group": a.family, "gate_scope": a.scope, "survivors_justified": a.justify,
                             "own_mutants": a.own_mutants, "own_killed": a.own_killed}, sort_keys=False))
json.dump(manifest, open(os.path.join(ROOT, "tools", "xo", "family_harness", "pilot_batch.json"), "w"), indent=1)
open(os.path.join(ROOT, "parity", "qc", "w0_p0_harness_mutants.jsonl"), "w").write("\n".join(lines) + "\n")
print("rows %d, gate valid %d, killed %d, rate %.3f" % (len(rows), valid, g["killed"], rate))
