#!/usr/bin/env python3
"""Writes the presubmit manifest and the QC mutants record of the colornodes family from colornodes_rows.json and the gate JSON(s).

    python3 tools/xo/family_harness/make_manifest_colornodes.py --gate g1.json [--gate g2.json ...] [--scope TEXT] [--justify TEXT ...]

Outputs: tools/xo/batch_colornodes.json (manifest for tools/xo/presubmit.sh), parity/qc/w0_p2_colornodes_gate/colornodes_family*.json (copies of
the gate JSONs) and parity/qc/w0_p2_colornodes_mutants.jsonl (one line per row, same keys as the earlier waves' *_mutants.jsonl)."""
import argparse
import json
import os
import shutil

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
ap = argparse.ArgumentParser()
ap.add_argument("--gate", action="append", required=True)
ap.add_argument("--branch", default="w0-p2-colornodes")
ap.add_argument("--batch-id", default="p2-colornodes")
ap.add_argument("--scope", default="")
ap.add_argument("--justify", action="append", default=[])
a = ap.parse_args()
rows = json.load(open(os.path.join(ROOT, "tools", "xo", "family_harness", "colornodes_rows.json"), encoding="utf-8"))
os.makedirs(os.path.join(ROOT, "parity", "qc", "w0_p2_colornodes_gate"), exist_ok=True)
rels, valid, killed, survived = [], 0, 0, 0
for i, g in enumerate(a.gate):
    gj = json.load(open(g, encoding="utf-8"))
    rel = "parity/qc/w0_p2_colornodes_gate/colornodes_family%s.json" % ("" if len(a.gate) == 1 else "_%d" % (i + 1))
    shutil.copyfile(g, os.path.join(ROOT, rel))
    rels.append(rel)
    valid += gj["mutants_tried"] - gj.get("compile_failed", 0)
    killed += gj["killed"]
    survived += gj["survived"]
rate = killed / float(killed + survived)
manifest = {"batch_id": a.batch_id, "branch": a.branch,
            "scope_note": "These 30 credits cover pixel-wise and value-wise compositor and shader node maths (blend modes, colour models, colour balance, curves, filters, geometry, tone mapping, normal map, checker) pinned by closed-form Python tables for the stated formula of each node; none claims equality with the reference application's output.",
            "rows": []}
lines = []
for r in rows:
    manifest["rows"].append({"id": r["id"], "tests": [r["test"]], "clauses": r["clauses"], "gate_files": rels, "own_mutants": 0, "own_killed": 0, "split_rows": [r["split_id"]]})
    lines.append(json.dumps({"row": r["id"], "tests": [r["test"]], "files": ["dino8-kernel/src/colornodes_sq29.cpp"], "gate_files": rels, "gate_kill_rate": round(rate, 4), "gate_mutants": valid,
                             "gate_group": "colornodes_family", "gate_scope": a.scope, "survivors_justified": a.justify, "own_mutants": 0, "own_killed": 0}))
manifest["split_rows"] = [r["split_id"] for r in rows]
# claim map: for every claimed function the source file and line range, plus the helpers (the anonymous-namespace blocks) it relies on
import re
SRC = "dino8-kernel/src/colornodes_sq29.cpp"
src = open(os.path.join(ROOT, SRC), encoding="utf-8").read().split("\n")
funcs, anon, cur, anon_start = {}, [], None, None
for n, ln in enumerate(src, 1):
    if ln.startswith("namespace {"):
        anon_start = n
    elif ln.startswith("}  // namespace") and anon_start and "dino8" not in ln:
        anon.append([anon_start, n])
        anon_start = None
    m = re.match(r"^[A-Za-z][\w:<>, ]*?\b(\w+)\(.*\)\s*(const\s*)?\{\s*$", ln) or re.match(r"^(?:Rgba|double|Rgba)\s+(\w+)\(.*\{.*\}\s*$", ln)
    if m and not ln.startswith(("namespace", "template")) and anon_start is None:
        cur = [m.group(1), n]
    if cur and ln == "}" and anon_start is None:
        funcs.setdefault(cur[0], []).append([cur[1], n])
        cur = None
deps = {"CurvesRgb": ["CurveEval"], "MixLegacy": []}
for r, mrow in zip(rows, manifest["rows"]):
    name = r["op"].split("::")[-1]
    names = [f for f in funcs if f.startswith(name)] + deps.get(name, [])
    mrow["claim_map"] = {"file": SRC, "functions": {f: funcs[f] for f in sorted(set(names)) if f in funcs}, "helpers_anonymous_namespace_lines": anon}
json.dump(manifest, open(os.path.join(ROOT, "tools", "xo", "batch_colornodes.json"), "w"), indent=1)
open(os.path.join(ROOT, "parity", "qc", "w0_p2_colornodes_mutants.jsonl"), "w").write("\n".join(lines) + "\n")
print("rows %d, gate valid %d, killed %d, rate %.4f" % (len(rows), valid, killed, rate))
