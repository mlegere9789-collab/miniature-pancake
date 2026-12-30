#!/usr/bin/env python3
"""Writes the presubmit manifest and the QC mutants record of the dxfspec family from dxfspec_rows.json and the gate JSONs.

    python3 tools/xo/family_harness/make_manifest_dxfspec.py --gate NAME=g.json [...] [--scope TEXT] [--justify TEXT ...]

Outputs: tools/xo/batch_dxfspec.json, parity/qc/w0_p2_dxfspec_gate/<NAME>.json (copies) and parity/qc/w0_p2_dxfspec_mutants.jsonl (one line per row)."""
import argparse
import json
import os
import re
import shutil

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
ap = argparse.ArgumentParser()
ap.add_argument("--gate", action="append", required=True)
ap.add_argument("--branch", default="w0-p2-dxfspec")
ap.add_argument("--batch-id", default="p2-dxfspec")
ap.add_argument("--scope", default="")
ap.add_argument("--justify", action="append", default=[])
a = ap.parse_args()
rows = json.load(open(os.path.join(ROOT, "tools", "xo", "family_harness", "dxfspec_rows.json"), encoding="utf-8"))
os.makedirs(os.path.join(ROOT, "parity", "qc", "w0_p2_dxfspec_gate"), exist_ok=True)
rels, valid, killed, survived = [], 0, 0, 0
for item in a.gate:
    name, path = item.split("=", 1)
    gj = json.load(open(path, encoding="utf-8"))
    rel = "parity/qc/w0_p2_dxfspec_gate/%s.json" % name
    shutil.copyfile(path, os.path.join(ROOT, rel))
    rels.append(rel)
    valid += gj["mutants_tried"] - gj.get("compile_failed", 0)
    killed += gj["killed"]
    survived += gj["survived"]
rate = killed / float(killed + survived)
manifest = {"batch_id": a.batch_id, "branch": a.branch,
            "scope_note": "These 30 credits cover pure-data models of DXF interchange rules (the group layout of 14 OBJECTS record types, CLASS records and the CLASSES section, typed HEADER variables, GUIDs and Julian dates) and of external-reference rules (saved path forms and search order, nesting and circular chains, dependent-name binding, image and underlay adjustment ranges and dimming), pinned by Python models of the public layouts and arithmetic; none claims equality with files or behaviour of the reference application, which stay in the open remainder rows.",
            "rows": []}
OBJ, XR = "dino8-kernel/src/dxf_objects.cpp", "dino8-kernel/src/dxf_xref.cpp"


def extents(path):
    src = open(os.path.join(ROOT, path), encoding="utf-8").read().split("\n")
    funcs, anon, cur, anon_start = {}, [], None, None
    for n, ln in enumerate(src, 1):
        if ln.startswith("namespace {"):
            anon_start = n
        elif ln.startswith("}  // namespace") and anon_start and "dino8" not in ln:
            anon.append([anon_start, n])
            anon_start = None
        m = re.match(r"^[A-Za-z][\w:<>, ]*?[ &*](\w+)\(.*\)\s*(const\s*)?\{\s*$", ln)
        if m and not ln.startswith(("namespace", "template")) and anon_start is None:
            cur = [m.group(1), n]
        if cur and ln == "}" and anon_start is None:
            funcs[cur[0]] = [cur[1], n]
            cur = None
    return funcs, anon


EXT = {OBJ: extents(OBJ), XR: extents(XR)}
lines = []
for r in rows:
    f = OBJ if r["id"].split("-")[2] == "DWGFID" else XR
    funcs, anon = EXT[f]
    manifest["rows"].append({"id": r["id"], "tests": [r["test"]], "clauses": r["clauses"], "gate_files": rels, "own_mutants": 0, "own_killed": 0, "split_rows": [r["split_id"]],
                             "claim_map": {"file": f, "functions": {k: [v] for k, v in sorted(funcs.items())}, "helpers_anonymous_namespace_lines": anon}})
    lines.append(json.dumps({"row": r["id"], "tests": [r["test"]], "files": [f], "gate_files": rels, "gate_kill_rate": round(rate, 4), "gate_mutants": valid,
                             "gate_group": "dxfspec", "gate_scope": a.scope, "survivors_justified": a.justify, "own_mutants": 0, "own_killed": 0}))
json.dump(manifest, open(os.path.join(ROOT, "tools", "xo", "batch_dxfspec.json"), "w"), indent=1)
open(os.path.join(ROOT, "parity", "qc", "w0_p2_dxfspec_mutants.jsonl"), "w").write("\n".join(lines) + "\n")
print("rows %d, gate valid %d, killed %d, rate %.4f" % (len(rows), valid, killed, rate))
