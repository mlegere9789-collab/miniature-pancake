#!/usr/bin/env python3
"""Writes the presubmit manifest and the QC mutants record of the census-modeling family from census_eight_rows.json and the mutation-gate JSONs.

    python3 tools/xo/family_harness/make_manifest_census_eight.py --gate normals=S/g/normals.json --gate rings=S/g/rings.json ...
        [--claims claims.json] [--justify TEXT ...] [--scope TEXT]

Every --gate is NAME=PATH of one mutgate2 output (one claim group). The gate JSONs are copied unchanged to
parity/qc/w0_p2_census8_gate/<NAME>.json. Outputs: tools/xo/batch_census8.json (manifest for tools/xo/presubmit.sh, with the claim
map and the remainder rows) and parity/qc/w0_p2_census8_mutants.jsonl (one line per row).
"""
import argparse
import json
import os
import shutil

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
ap = argparse.ArgumentParser()
ap.add_argument("--gate", action="append", required=True)
ap.add_argument("--branch", default="w0-p2-census8")
ap.add_argument("--batch-id", default="p2-census8")
ap.add_argument("--rows", default=os.path.join(ROOT, "tools", "xo", "family_harness", "census_eight_rows.json"))
ap.add_argument("--claims", default=os.path.join(ROOT, "tools", "xo", "family_harness", "census_eight_claims.json"))
ap.add_argument("--justify", action="append", default=[])
ap.add_argument("--scope", default="")
ap.add_argument("--own-mutants", action="append", default=[], help="ROW_ID=PATH of an own-mutant JSON (list of records with a status); copied to the gate directory")
a = ap.parse_args()
rows = json.load(open(a.rows, encoding="utf-8"))
claims = json.load(open(a.claims, encoding="utf-8")) if os.path.exists(a.claims) else {}
gates = []
os.makedirs(os.path.join(ROOT, "parity", "qc", "w0_p2_census8_gate"), exist_ok=True)
valid = killed = survived = 0
files = set()
for spec in a.gate:
    name, path = spec.split("=", 1)
    g = json.load(open(path, encoding="utf-8"))
    rel = "parity/qc/w0_p2_census8_gate/%s.json" % name
    shutil.copyfile(path, os.path.join(ROOT, rel))
    gates.append(rel)
    valid += g["mutants_tried"] - g.get("compile_failed", 0)
    killed += g["killed"]
    survived += g["survived"]
    files.update(g.get("files", []))
rate = killed / float(killed + survived)
own = {}
for spec in a.own_mutants:
    rid, path = spec.split("=", 1)
    recs = json.load(open(path, encoding="utf-8"))
    dest = "parity/qc/w0_p2_census8_gate/own_mutants_%s.json" % rid.split("-")[-1]
    shutil.copyfile(path, os.path.join(ROOT, dest))
    own[rid] = (len(recs), sum(1 for r in recs if r["status"].startswith("killed")))
manifest = {"batch_id": a.batch_id, "branch": a.branch,
            "scope_note": "These credits cover 17 census rows of the mesh-subd-sculpt and direct-modeling factories that the kernel covers with a small mesh function (add cube, cone, cylinder, UV sphere and ico sphere, extrude region and individual, spin and spin duplicates, smooth vertices, shrink/fatten, inflate, sculpt masks from cavity and boundary, face sets, sharp edges by angle), each rewritten into a measurable clause set and pinned by closed-form or constructive tables from an independent Python oracle; none claims equality with Blender output data.",
            "claim_map": claims, "rows": []}
lines = []
for r in rows:
    mine = [g for g in gates if any(r["id"] in grp["rows"] and grp["gate"] == g for grp in claims.get("groups", []))] or gates
    manifest["rows"].append({"id": r["id"], "tests": [r["test"]], "clauses": r["clauses"], "gate_files": mine,
                             "own_mutants": own.get(r["id"], (0, 0))[0], "own_killed": own.get(r["id"], (0, 0))[1], "split_rows": [r["split_id"]]})
    lines.append(json.dumps({"row": r["id"], "tests": [r["test"]], "files": sorted(files), "gate_files": mine,
                             "gate_kill_rate": round(rate, 4), "gate_mutants": valid, "gate_group": "census_eight_family", "gate_scope": a.scope,
                             "survivors_justified": a.justify, "own_mutants": own.get(r["id"], (0, 0))[0], "own_killed": own.get(r["id"], (0, 0))[1]}, sort_keys=False))
json.dump(manifest, open(os.path.join(ROOT, "tools", "xo", "batch_census8.json"), "w"), indent=1)
open(os.path.join(ROOT, "parity", "qc", "w0_p2_census8_mutants.jsonl"), "w").write("\n".join(lines) + "\n")
print("rows %d, gate files %d, valid %d, killed %d, survived %d, rate %.3f" % (len(rows), len(gates), valid, killed, survived, rate))
