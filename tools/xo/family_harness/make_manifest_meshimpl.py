#!/usr/bin/env python3
"""Writes the presubmit manifest and the QC mutants record of the meshimpl family from meshimpl_rows.json and the mutation-gate JSONs.

    python3 tools/xo/family_harness/make_manifest_meshimpl.py --gate normals=S/g/normals.json --gate rings=S/g/rings.json ...
        [--claims claims.json] [--justify TEXT ...] [--scope TEXT]

Every --gate is NAME=PATH of one mutgate2 output (one claim group). The gate JSONs are copied unchanged to
parity/qc/w0_p2_meshimpl_gate/<NAME>.json. Outputs: tools/xo/batch_meshimpl.json (manifest for tools/xo/presubmit.sh, with the claim
map and the remainder rows) and parity/qc/w0_p2_meshimpl_mutants.jsonl (one line per row).
"""
import argparse
import json
import os
import shutil

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
ap = argparse.ArgumentParser()
ap.add_argument("--gate", action="append", required=True)
ap.add_argument("--branch", default="w0-p2-meshimpl")
ap.add_argument("--batch-id", default="p2-meshimpl")
ap.add_argument("--rows", default=os.path.join(ROOT, "tools", "xo", "family_harness", "meshimpl_rows.json"))
ap.add_argument("--claims", default=os.path.join(ROOT, "tools", "xo", "family_harness", "meshimpl_claims.json"))
ap.add_argument("--justify", action="append", default=[])
ap.add_argument("--scope", default="")
a = ap.parse_args()
rows = json.load(open(a.rows, encoding="utf-8"))
claims = json.load(open(a.claims, encoding="utf-8")) if os.path.exists(a.claims) else {}
gates = []
os.makedirs(os.path.join(ROOT, "parity", "qc", "w0_p2_meshimpl_gate"), exist_ok=True)
valid = killed = survived = 0
files = set()
for spec in a.gate:
    name, path = spec.split("=", 1)
    g = json.load(open(path, encoding="utf-8"))
    rel = "parity/qc/w0_p2_meshimpl_gate/%s.json" % name
    shutil.copyfile(path, os.path.join(ROOT, rel))
    gates.append(rel)
    valid += g["mutants_tried"] - g.get("compile_failed", 0)
    killed += g["killed"]
    survived += g["survived"]
    files.update(g.get("files", []))
rate = killed / float(killed + survived)
manifest = {"batch_id": a.batch_id, "branch": a.branch,
            "scope_note": "These credits cover new kernel functions (src/mesh_sq29.cpp) for Blender-style mesh data operations (shade flat, corner normals, split, average, merge and smooth normals, loop cut and edge-ring subdivision, split concave and non-planar faces, relax edge loops, reverse and rotate corner UVs and colours) pinned by closed-form tables; none claims equality with Blender output data.",
            "split_rows": [r["split_id"] for r in rows], "claim_map": claims, "rows": []}
lines = []
for r in rows:
    manifest["rows"].append({"id": r["id"], "tests": [r["test"]], "clauses": r["clauses"], "gate_files": gates,
                             "own_mutants": 0, "own_killed": 0, "split_rows": [r["split_id"]]})
    lines.append(json.dumps({"row": r["id"], "tests": [r["test"]], "files": sorted(files), "gate_files": gates,
                             "gate_kill_rate": round(rate, 4), "gate_mutants": valid, "gate_group": "meshimpl_family", "gate_scope": a.scope,
                             "survivors_justified": a.justify, "own_mutants": 0, "own_killed": 0}, sort_keys=False))
json.dump(manifest, open(os.path.join(ROOT, "tools", "xo", "batch_meshimpl.json"), "w"), indent=1)
open(os.path.join(ROOT, "parity", "qc", "w0_p2_meshimpl_mutants.jsonl"), "w").write("\n".join(lines) + "\n")
print("rows %d, gate files %d, valid %d, killed %d, survived %d, rate %.3f" % (len(rows), len(gates), valid, killed, survived, rate))
