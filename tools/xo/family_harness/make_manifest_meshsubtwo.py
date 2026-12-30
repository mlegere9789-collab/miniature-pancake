#!/usr/bin/env python3
"""Writes the presubmit manifest and the QC mutants record of the meshsubtwo family from meshsubtwo_rows.json and the mutation-gate JSONs.

    python3 tools/xo/family_harness/make_manifest_meshsubtwo.py --gate normals=S/g/normals.json --gate rings=S/g/rings.json ...
        [--claims claims.json] [--justify TEXT ...] [--scope TEXT]

Every --gate is NAME=PATH of one mutgate2 output (one claim group). The gate JSONs are copied unchanged to
parity/qc/w0_p2_meshsubtwo_gate/<NAME>.json. Outputs: tools/xo/batch_meshsubtwo.json (manifest for tools/xo/presubmit.sh, with the claim
map and the remainder rows) and parity/qc/w0_p2_meshsubtwo_mutants.jsonl (one line per row).
"""
import argparse
import json
import os
import shutil

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
ap = argparse.ArgumentParser()
ap.add_argument("--gate", action="append", required=True)
ap.add_argument("--branch", default="w0-p2-meshsub2")
ap.add_argument("--batch-id", default="p2-meshsub2")
ap.add_argument("--rows", default=os.path.join(ROOT, "tools", "xo", "family_harness", "meshsubtwo_rows.json"))
ap.add_argument("--claims", default=os.path.join(ROOT, "tools", "xo", "family_harness", "meshsubtwo_claims.json"))
ap.add_argument("--justify", action="append", default=[])
ap.add_argument("--justify-file", default=None)
ap.add_argument("--scope", default="")
a = ap.parse_args()
if a.justify_file:
    a.justify += json.load(open(a.justify_file, encoding="utf-8"))
rows = json.load(open(a.rows, encoding="utf-8"))
claims = json.load(open(a.claims, encoding="utf-8")) if os.path.exists(a.claims) else {}
gates = []
os.makedirs(os.path.join(ROOT, "parity", "qc", "w0_p2_meshsubtwo_gate"), exist_ok=True)
valid = killed = survived = 0
files = set()
for spec in a.gate:
    name, path = spec.split("=", 1)
    g = json.load(open(path, encoding="utf-8"))
    rel = "parity/qc/w0_p2_meshsubtwo_gate/%s.json" % name
    shutil.copyfile(path, os.path.join(ROOT, rel))
    gates.append(rel)
    valid += g["mutants_tried"] - g.get("compile_failed", 0)
    killed += g["killed"]
    survived += g["survived"]
    files.update(g.get("files", []))
rate = killed / float(killed + survived)
manifest = {"batch_id": a.batch_id, "branch": a.branch,
            "scope_note": "These credits cover existing kernel functions for mesh selection and edit operations (select more and less, linked, similar, shortest path, edge loop and ring, sharp edges, non-manifold edges, quad splitting, unwelding, dissolving, duplicating) pinned by closed-form tables on small meshes; none claims equality with Blender or Rhino output data.",
            "claim_map": claims, "rows": []}
lines = []
def gates_for(row_id):
    out = []
    for grp in claims.get("groups", []):
        rel = "parity/qc/w0_p2_meshsubtwo_gate/%s.json" % grp["name"]
        if rel in gates and (grp.get("relied_on_by") == "every row" or row_id in grp.get("rows", [])):
            out.append(rel)
    return out
for r in rows:
    mine = gates_for(r["id"])
    manifest["rows"].append({"id": r["id"], "tests": [r["test"]], "clauses": r["clauses"], "gate_files": mine,
                             "own_mutants": 0, "own_killed": 0, "split_rows": [r["split_id"]]})
    lines.append(json.dumps({"row": r["id"], "tests": [r["test"]], "files": sorted(files), "gate_files": mine,
                             "gate_kill_rate": round(rate, 4), "gate_mutants": valid, "gate_group": "meshsubtwo_family", "gate_scope": a.scope,
                             "survivors_justified": a.justify, "own_mutants": 0, "own_killed": 0}, sort_keys=False))
json.dump(manifest, open(os.path.join(ROOT, "tools", "xo", "batch_meshsubtwo.json"), "w"), indent=1)
open(os.path.join(ROOT, "parity", "qc", "w0_p2_meshsubtwo_mutants.jsonl"), "w").write("\n".join(lines) + "\n")
print("rows %d, gate files %d, valid %d, killed %d, survived %d, rate %.3f" % (len(rows), len(gates), valid, killed, survived, rate))
