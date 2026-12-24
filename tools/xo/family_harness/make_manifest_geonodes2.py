#!/usr/bin/env python3
"""Writes the presubmit manifest and the QC mutants record of the geonodes2 batch from geonodes_more_rows.json and the gate JSON(s).

    python3 tools/xo/family_harness/make_manifest_geonodes2.py --gate g.json [--scope TEXT] [--justify TEXT ...]

Outputs: tools/xo/batch_geonodes2.json, parity/qc/w0_p2_geonodes2_gate/geonodes2_family*.json (copies of the gate JSONs) and
parity/qc/w0_p2_geonodes2_mutants.jsonl (one line per row)."""
import argparse
import json
import os
import re
import shutil

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
ap = argparse.ArgumentParser()
ap.add_argument("--gate", action="append", required=True)
ap.add_argument("--branch", default="w0-p2-geonodes2")
ap.add_argument("--batch-id", default="p2-geonodes2")
ap.add_argument("--scope", default="")
ap.add_argument("--justify", action="append", default=[])
a = ap.parse_args()
rows = json.load(open(os.path.join(ROOT, "tools", "xo", "family_harness", "geonodes_more_rows.json"), encoding="utf-8"))
os.makedirs(os.path.join(ROOT, "parity", "qc", "w0_p2_geonodes2_gate"), exist_ok=True)
rels, valid, killed, survived = [], 0, 0, 0
for i, g in enumerate(a.gate):
    gj = json.load(open(g, encoding="utf-8"))
    rel = "parity/qc/w0_p2_geonodes2_gate/geonodes2_family%s.json" % ("" if len(a.gate) == 1 else "_%d" % (i + 1))
    shutil.copyfile(g, os.path.join(ROOT, rel))
    rels.append(rel)
    valid += gj["mutants_tried"] - gj.get("compile_failed", 0)
    killed += gj["killed"]
    survived += gj["survived"]
rate = killed / float(killed + survived)
manifest = {"batch_id": a.batch_id, "branch": a.branch,
            "scope_note": "These %d credits cover pure-data models of Blender geometry-node and shader-node maths (face groups of a mesh, instance bounds, rotation and scale of instance matrices, setting instance transforms, splitting elements by group id, index sampling, handle and point-radius, spline-resolution and NURBS-order fields, nearest-surface and UV-surface sampling of a triangle mesh, point merging, layer weight, light falloff, camera data, texture coordinates and vector curves) pinned by closed-form Python tables and a second Python implementation of each stated model; none claims equality with the reference application's output or graph wiring, which stay in the open remainder rows." % len(rows),
            "rows": []}


def extents(src_path):
    src = open(os.path.join(ROOT, src_path), encoding="utf-8").read().split("\n")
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
    body = {f: "\n".join(src[r[0] - 1:r[1]]) for f, r in funcs.items()}
    return funcs, anon, body


EXT = {p: extents(p) for p in {r["src"] for r in rows}}


def closure(funcs, body, name, seen=None):
    seen = seen if seen is not None else set()
    if name in seen or name not in body:
        return seen
    seen.add(name)
    for g in funcs:
        if g != name and re.search(r"\b%s\(" % g, body[name]):
            closure(funcs, body, g, seen)
    return seen


lines = []
for r in rows:
    fn = r["op"].split("::")[-1]
    funcs, anon, body = EXT[r["src"]]
    manifest["rows"].append({"id": r["id"], "tests": [r["test"]], "clauses": r["clauses"], "gate_files": rels, "own_mutants": 0, "own_killed": 0, "split_rows": [r["split_id"]],
                             "claim_map": {"file": r["src"], "functions": {f: [funcs[f]] for f in sorted(closure(funcs, body, fn))}, "helpers_anonymous_namespace_lines": anon}})
    lines.append(json.dumps({"row": r["id"], "tests": [r["test"]], "files": [r["src"]], "gate_files": rels, "gate_kill_rate": round(rate, 4), "gate_mutants": valid,
                             "gate_group": "geonodes2_family", "gate_scope": a.scope, "survivors_justified": a.justify, "own_mutants": 0, "own_killed": 0}))
json.dump(manifest, open(os.path.join(ROOT, "tools", "xo", "batch_geonodes2.json"), "w"), indent=1)
open(os.path.join(ROOT, "parity", "qc", "w0_p2_geonodes2_mutants.jsonl"), "w").write("\n".join(lines) + "\n")
print("rows %d, gate valid %d, killed %d, rate %.4f" % (len(rows), valid, killed, rate))
