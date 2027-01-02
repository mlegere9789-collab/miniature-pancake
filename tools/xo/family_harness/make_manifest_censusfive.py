#!/usr/bin/env python3
"""Writes the presubmit manifest and the QC mutants record of the census5 family from censusfive_rows.json and the mutation-gate JSONs.

    python3 tools/xo/family_harness/make_manifest_censusfive.py --gate normals=S/g/normals.json --gate rings=S/g/rings.json ...
        [--claims claims.json] [--justify TEXT ...] [--scope TEXT]

Every --gate is NAME=PATH of one mutgate2 output (one claim group). The gate JSONs are copied unchanged to
parity/qc/w0_p2_census5_gate/<NAME>.json. Outputs: tools/xo/batch_census5.json (manifest for tools/xo/presubmit.sh, with the claim
map and the remainder rows) and parity/qc/w0_p2_census5_mutants.jsonl (one line per row; each row carries the gate file, mutant count and rate of its own claim group).
"""
import argparse
import json
import os
import shutil

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
ap = argparse.ArgumentParser()
ap.add_argument("--gate", action="append", required=True)
ap.add_argument("--branch", default="w0-p2-census5")
ap.add_argument("--batch-id", default="p2-census5")
ap.add_argument("--rows", default=os.path.join(ROOT, "tools", "xo", "family_harness", "censusfive_rows.json"))
ap.add_argument("--claims", default=os.path.join(ROOT, "tools", "xo", "family_harness", "censusfive_claims.json"))
ap.add_argument("--justify", action="append", default=[])
ap.add_argument("--scope", default="")
ap.add_argument("--own-mutants", action="append", default=[], help="ROW_ID=PATH of an own-mutant JSON (list of records with a status); copied to the gate directory")
a = ap.parse_args()
rows = json.load(open(a.rows, encoding="utf-8"))
claims = json.load(open(a.claims, encoding="utf-8")) if os.path.exists(a.claims) else {}
gates = []
os.makedirs(os.path.join(ROOT, "parity", "qc", "w0_p2_census5_gate"), exist_ok=True)
files = set()
grp = {}  # gate name -> {"rel", "files", "valid", "killed", "survived"}
for spec in a.gate:
    name, path = spec.split("=", 1)
    g = json.load(open(path, encoding="utf-8"))
    rel = "parity/qc/w0_p2_census5_gate/%s.json" % name
    shutil.copyfile(path, os.path.join(ROOT, rel))
    gates.append(rel)
    grp[name] = {"rel": rel, "files": sorted(g.get("files", [])), "valid": g["mutants_tried"] - g.get("compile_failed", 0), "killed": g["killed"], "survived": g["survived"]}
    files.update(g.get("files", []))
row_group = {}
for cg in claims.get("groups", []):
    gname = os.path.splitext(os.path.basename(cg["gate"]))[0]
    for rid in cg["rows"]:
        row_group[rid] = gname
own = {}
for spec in a.own_mutants:
    rid, path = spec.split("=", 1)
    recs = json.load(open(path, encoding="utf-8"))
    dest = "parity/qc/w0_p2_census5_gate/own_mutants_%s.json" % rid.split("-")[-1]
    shutil.copyfile(path, os.path.join(ROOT, dest))
    own[rid] = (len(recs), sum(1 for r in recs if r["status"].startswith("killed")))
manifest = {"batch_id": a.batch_id, "branch": a.branch,
            "scope_note": "These credits cover 29 census rows of the drafting-docs factory whose feature the kernel has as a small function or gets one for this batch: the filter-rule operators of the Revit filter list (equals to has no value), the phase status of an element and five phase-filter presets (Dino 8's own preset definition), and the decimal text of dimensions with alternate units (decimals, rounding, zero suppression, affixes, placement), each rewritten into a measurable clause set and pinned by closed-form tables from an independent Python oracle; none claims equality with the reference application's output.",
            "claim_map": claims, "rows": []}
lines = []
for r in rows:
    gn = row_group[r["id"]]
    G = grp[gn]
    rate = G["killed"] / float(G["killed"] + G["survived"])
    manifest["rows"].append({"id": r["id"], "tests": [r["test"]], "clauses": r["clauses"], "gate_files": [G["rel"]],
                             "own_mutants": own.get(r["id"], (0, 0))[0], "own_killed": own.get(r["id"], (0, 0))[1], "split_rows": [r["split_id"]]})
    lines.append(json.dumps({"row": r["id"], "tests": [r["test"]], "files": G["files"], "gate_files": [G["rel"]],
                             "gate_kill_rate": round(rate, 4), "gate_mutants": G["valid"], "gate_group": "census5_" + gn, "gate_scope": a.scope,
                             "survivors_justified": a.justify, "own_mutants": own.get(r["id"], (0, 0))[0], "own_killed": own.get(r["id"], (0, 0))[1]}, sort_keys=False))
json.dump(manifest, open(os.path.join(ROOT, "tools", "xo", "batch_census5.json"), "w"), indent=1)
open(os.path.join(ROOT, "parity", "qc", "w0_p2_census5_mutants.jsonl"), "w").write("\n".join(lines) + "\n")
print("rows %d, gate files %d; " % (len(rows), len(gates)) + "; ".join("%s valid %d killed %d survived %d" % (k, v["valid"], v["killed"], v["survived"]) for k, v in grp.items()))
