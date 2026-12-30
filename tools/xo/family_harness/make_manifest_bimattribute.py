#!/usr/bin/env python3
"""Writes tools/xo/batch_bimattribute.json (presubmit manifest), copies the final gate JSONs into parity/qc/w0_p2_bimattribute_gate/ byte for byte and
writes parity/qc/w0_p2_bimattribute_mutants.jsonl (one record per row).
usage: make_manifest_bimattribute.py --header G1.json [--header G2.json ...] --arch G.json --thermal G.json --scope TEXT"""
import argparse
import json
import os
import shutil

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
ap = argparse.ArgumentParser()
ap.add_argument("--header", action="append", required=True)
ap.add_argument("--arch", required=True)
ap.add_argument("--thermal", required=True)
ap.add_argument("--scope", default="")
ap.add_argument("--justify", action="append", default=[])
a = ap.parse_args()
d = os.path.join(ROOT, "parity", "qc", "w0_p2_bimattribute_gate")
os.makedirs(d, exist_ok=True)


def put(src, name):
    shutil.copyfile(src, os.path.join(d, name))
    return "parity/qc/w0_p2_bimattribute_gate/" + name, json.load(open(src, encoding="utf-8"))


hdr = [put(g, "bimattribute_header_%d.json" % (i + 1)) for i, g in enumerate(a.header)]
arch = put(a.arch, "bimattribute_arch_calc.json")
therm = put(a.thermal, "bimattribute_thermal.json")


def stats(groups):
    k = sum(s["killed"] for _, s in groups)
    sv = sum(s["survived"] for _, s in groups)
    return k, sv


rows = json.load(open(os.path.join(ROOT, "tools", "xo", "family_harness", "bimattribute_rows.json"), encoding="utf-8"))
man_rows, lines = [], []
for r in rows:
    if r["id"] == "D8-ARCHICAD-TOOLBOX-0035":
        groups = [arch]
        label = "arch_calc"
    elif r["id"] == "D8-ARCHICAD-ATTRIB-0011":
        groups = [therm]
        label = "sq17_bim_arch_thermal"
    else:
        groups = hdr
        label = "sq32_bimattribute_header"
    rel = [g for g, _ in groups]
    k, sv = stats(groups)
    man_rows.append({"id": r["id"], "tests": [r["test"]], "clauses": r["clauses"], "gate_files": rel, "own_mutants": 0, "own_killed": 0, "split_rows": [r["remainder"]]})
    lines.append(json.dumps({"row": r["id"], "tests": [r["test"]], "files": sum((s.get("files", []) for _, s in groups), []), "gate_files": rel, "gate_kill_rate": round(k / float(k + sv), 4),
                             "gate_mutants": sum(s["mutants_tried"] - s.get("compile_failed", 0) for _, s in groups), "gate_group": label, "gate_scope": a.scope,
                             "survivors_justified": a.justify, "own_mutants": 0, "own_killed": 0}))
man = {"batch_id": "p2-bimattribute", "branch": "w0-p2-bimattrib", "scope_note": a.scope, "legacy": False, "split_rows": [r["remainder"] for r in rows], "rows": man_rows}
json.dump(man, open(os.path.join(ROOT, "tools", "xo", "batch_bimattribute.json"), "w"), indent=1)
open(os.path.join(ROOT, "parity", "qc", "w0_p2_bimattribute_mutants.jsonl"), "w").write("\n".join(lines) + "\n")
print("rows %d" % len(rows))
