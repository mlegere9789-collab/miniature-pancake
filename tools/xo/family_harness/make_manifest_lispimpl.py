#!/usr/bin/env python3
"""Writes tools/xo/batch_lispimpl.json (presubmit manifest) and the QC record of the AutoLISP implement-and-test family from lispimpl_rows.json
and the gate JSON of each claim group.

    python3 tools/xo/family_harness/make_manifest_lispimpl.py --base SHA \
        --gate ang=S/lane1gate/final_ang.json --gate dist=... --gate cv=... --gate str=... --gate small=... \
        --scope ang="dino8-app/src/script/Lisp.cpp lines ..." [--justify ang="survivor text" ...]
Outputs: tools/xo/batch_lispimpl.json, parity/qc/w0_p2_lispimpl_gate/<group>.json (copy of each gate JSON, unchanged),
parity/qc/w0_p2_lispimpl_mutants.jsonl (one line per row).
"""
import argparse
import json
import os
import shutil

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
# the gate runs (one per claim group, each over the lines its rows claim) that cover each row
GROUP_OF = {"0113": ["ang_tos"], "0112": ["ang_tof"], "0152": ["dist"], "0141": ["cv"], "0539": ["str_a", "str_b"], "0540": ["str_a", "str_b"], "0510": ["str_a", "str_b"],
            "0560": ["small"], "0085": ["small"], "0086": ["small"], "0087": ["small"], "0227": ["small"]}
ap = argparse.ArgumentParser()
ap.add_argument("--base", required=True)
ap.add_argument("--gate", action="append", default=[])
ap.add_argument("--scope", action="append", default=[])
ap.add_argument("--justify", action="append", default=[])
a = ap.parse_args()
gates = dict(x.split("=", 1) for x in a.gate)
scopes = dict(x.split("=", 1) for x in a.scope)
just = {}
for x in a.justify:
    k, v = x.split("=", 1)
    just.setdefault(k, []).append(v)
rows = json.load(open(os.path.join(ROOT, "tools", "xo", "family_harness", "lispimpl_rows.json"), encoding="utf-8"))
split = {x["parent"]: x["id"] for x in json.load(open(os.path.join(ROOT, "tools", "xo", "family_harness", "lispimpl_split_rows.json"), encoding="utf-8"))}
outdir = os.path.join(ROOT, "parity", "qc", "w0_p2_lispimpl_gate")
os.makedirs(outdir, exist_ok=True)
info = {}
for grp, path in gates.items():
    g = json.load(open(path, encoding="utf-8"))
    rel = "parity/qc/w0_p2_lispimpl_gate/%s.json" % grp
    shutil.copyfile(path, os.path.join(ROOT, rel))
    valid = g["mutants_tried"] - g.get("compile_failed", 0)
    info[grp] = {"rel": rel, "valid": valid, "rate": g["killed"] / float(g["killed"] + g["survived"]), "files": g.get("files", [])}
manifest = {"batch_id": "p2-lispimpl", "branch": "w0-p2-lispimpl", "base": a.base,
            "scope_note": "The credits cover the AutoLISP interpreter (dino8-app/src/script/Lisp.cpp) through one table-driven harness; each statement is narrowed to the functions and notations its table pins.",
            "split_rows": sorted(split.values()), "rows": []}
lines = []
for r in rows:
    grps = GROUP_OF[r["id"][-4:]]
    rels = [info[g]["rel"] for g in grps]
    valid = sum(info[g]["valid"] for g in grps)
    rate = sum(info[g]["rate"] * info[g]["valid"] for g in grps) / float(valid)   # weighted by the valid mutants of each run
    files = sorted(set(f for g in grps for f in info[g]["files"]))
    manifest["rows"].append({"id": r["id"], "tests": [r["test"]], "clauses": r["clauses"], "gate_files": rels, "own_mutants": 0, "own_killed": 0, "split_rows": [split[r["id"]]]})
    lines.append(json.dumps({"row": r["id"], "tests": [r["test"]], "files": files, "gate_files": rels, "gate_kill_rate": round(rate, 4), "gate_mutants": valid,
                             "gate_group": "lispimpl_" + "+".join(grps), "gate_scope": "; ".join("%s: %s" % (g, scopes.get(g, "")) for g in grps),
                             "survivors_justified": [t for g in grps for t in just.get(g, [])], "own_mutants": 0, "own_killed": 0}))
with open(os.path.join(ROOT, "tools", "xo", "batch_lispimpl.json"), "w", encoding="utf-8") as f:
    json.dump(manifest, f, indent=1)
    f.write("\n")
with open(os.path.join(ROOT, "parity", "qc", "w0_p2_lispimpl_mutants.jsonl"), "w", encoding="utf-8") as f:
    f.write("\n".join(lines) + "\n")
print("wrote manifest for %d rows; groups %s" % (len(rows), {k: (v["valid"], round(v["rate"], 3)) for k, v in info.items()}))
