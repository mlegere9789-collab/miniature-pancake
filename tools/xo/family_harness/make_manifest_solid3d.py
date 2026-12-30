#!/usr/bin/env python3
"""Writes the presubmit manifest and the QC mutants record of the solid3d batch from solid3d_rows.json and the gate JSON(s).

    python3 tools/xo/family_harness/make_manifest_solid3d.py --gate g1.json --gate g2.json ... [--scope TEXT] [--justify TEXT ...]

Outputs: tools/xo/batch_solid3d.json, parity/qc/w0_p2_solid3d_gate/*.json (copies of the gate JSONs, names kept) and
parity/qc/w0_p2_solid3d_mutants.jsonl (one line per row, with the gate records that cover the row's claim ranges)."""
import argparse
import json
import os
import shutil

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
ap = argparse.ArgumentParser()
ap.add_argument("--gate", action="append", required=True)
ap.add_argument("--branch", default="w0-p2-solid3d")
ap.add_argument("--batch-id", default="p2-solid3d")
ap.add_argument("--scope", default="")
ap.add_argument("--justify", action="append", default=[])
a = ap.parse_args()
rows = json.load(open(os.path.join(ROOT, "tools", "xo", "family_harness", "solid3d_rows.json"), encoding="utf-8"))
claims = json.load(open(os.path.join(ROOT, "tools", "xo", "family_harness", "solid3d_claims.json"), encoding="utf-8"))
os.makedirs(os.path.join(ROOT, "parity", "qc", "w0_p2_solid3d_gate"), exist_ok=True)
rels, valid, killed, survived = {}, 0, 0, 0
for g in a.gate:
    gj = json.load(open(g, encoding="utf-8"))
    rel = "parity/qc/w0_p2_solid3d_gate/" + os.path.basename(g)
    shutil.copyfile(g, os.path.join(ROOT, rel))
    rels[os.path.basename(g)] = rel
    valid += gj["mutants_tried"] - gj.get("compile_failed", 0)
    killed += gj["killed"]
    survived += gj["survived"]
rate = killed / float(killed + survived)
manifest = {"batch_id": a.batch_id, "branch": a.branch,
            "scope_note": "These %d credits cover closed-form mass properties (volume, surface area, centroid, centroidal moments and products of inertia, bounding box) of the kernel's box, sphere, cylinder, cone and frustum, of extrusions and revolutions of rectangles and polygons, and of the union, difference, intersection, plane split and separation of axis-aligned boxes, each pinned by a table whose expected values are computed in Python from closed forms; none claims equality with the reference application's command results, prompts or options, which stay in the open remainder rows." % len(rows),
            "split_rows": [r["split_id"] for r in rows], "rows": []}
lines = []
for r in rows:
    cl = claims[r["id"]]
    gfiles = [rels[n] for n in cl["gates"]]
    manifest["rows"].append({"id": r["id"], "tests": ["extra::" + r["test"]], "clauses": [{"id": c["id"], "text": c["text"]} for c in r["clauses"]], "gate_files": gfiles,
                             "own_mutants": 0, "own_killed": 0, "split_rows": [r["split_id"]], "claim_map": cl["map"]})
    lines.append(json.dumps({"row": r["id"], "tests": ["extra::" + r["test"]], "files": sorted({m["file"] for m in cl["map"]}), "gate_files": gfiles, "gate_kill_rate": round(rate, 4),
                             "gate_mutants": valid, "gate_group": "solid3d_family", "gate_scope": a.scope, "survivors_justified": a.justify, "own_mutants": 0, "own_killed": 0}))
json.dump(manifest, open(os.path.join(ROOT, "tools", "xo", "batch_solid3d.json"), "w"), indent=1)
open(os.path.join(ROOT, "parity", "qc", "w0_p2_solid3d_mutants.jsonl"), "w").write("\n".join(lines) + "\n")
print("rows %d, gate valid %d, killed %d, rate %.4f" % (len(rows), valid, killed, rate))
