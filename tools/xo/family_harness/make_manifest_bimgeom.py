#!/usr/bin/env python3
"""Writes the presubmit manifest tools/xo/batch_splitbim.json (rows of bimgeom_rows.json) and tools/xo/batch_splitbim_held.json (withheld rows, informational)
plus the QC records, from three gate JSONs: --gate4 (bim4_calc.h), --gate3area (bim3_calc.h area functions), --gate3reg (bim3_calc.h BoundedRegions, held rows)."""
import argparse
import json
import os
import shutil

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
ap = argparse.ArgumentParser()
ap.add_argument("--gate4", required=True)
ap.add_argument("--gate3area", required=True)
ap.add_argument("--gate3reg", required=True)
ap.add_argument("--scope", default="")
ap.add_argument("--justify", action="append", default=[])
a = ap.parse_args()
AREA_ROWS = {"D8-REVIT-SPLIT-0007", "D8-REVIT-SPLIT-0011", "D8-REVIT-SPLIT-0012"}
d = os.path.join(ROOT, "parity", "qc", "w0_p1_splitbim_gate")
os.makedirs(d, exist_ok=True)
rel = {}
for key, src, name in (("g4", a.gate4, "bim4_family.json"), ("g3a", a.gate3area, "bim3_area.json"), ("g3r", a.gate3reg, "bim3_regions_held.json")):
    shutil.copyfile(src, os.path.join(d, name))
    rel[key] = "parity/qc/w0_p1_splitbim_gate/" + name
stats = {k: json.load(open(p, encoding="utf-8")) for k, p in (("g4", a.gate4), ("g3a", a.gate3area), ("g3r", a.gate3reg))}
rows = json.load(open(os.path.join(ROOT, "tools", "xo", "family_harness", "bimgeom_rows.json"), encoding="utf-8"))
held = json.load(open(os.path.join(ROOT, "tools", "xo", "family_harness", "bimgeom_rows_held.json"), encoding="utf-8"))


REMAINDER = {"D8-REVIT-SPLIT-0007": "D8-REVIT-SPLITB-3401", "D8-REVIT-SPLIT-0010": "D8-REVIT-SPLITB-3402", "D8-REVIT-SPLIT-0011": "D8-REVIT-SPLITB-3403", "D8-REVIT-SPLIT-0012": "D8-REVIT-SPLITB-3404",
             "D8-REVIT-SPLIT-0020": "D8-REVIT-SPLITB-3405", "D8-REVIT-SPLIT-0021": "D8-REVIT-SPLITB-3406", "D8-REVIT-SPLIT-0022": "D8-REVIT-SPLITB-3407", "D8-REVIT-SPLIT-0029": "D8-REVIT-SPLITB-3408"}


def entry(r, keys):
    e = entry0(r, keys)
    if r["id"] in REMAINDER:
        e["split_rows"] = [REMAINDER[r["id"]]]
    return e


def entry0(r, keys):
    return {"id": r["id"], "tests": [r["test"]], "clauses": r["clauses"], "gate_files": [rel[k] for k in keys], "own_mutants": 0, "own_killed": 0}


man = {"batch_id": "p1-splitbim", "branch": "w0-p1-splitbim", "scope_note": a.scope, "split_rows": [REMAINDER[r["id"]] for r in rows if r["id"] in REMAINDER], "rows": [entry(r, ["g4", "g3a"] if r["id"] in AREA_ROWS else ["g4"]) for r in rows]}
json.dump(man, open(os.path.join(ROOT, "tools", "xo", "batch_splitbim.json"), "w"), indent=1)
hm = {"batch_id": "p1-splitbim-held", "branch": "w0-p1-splitbim", "scope_note": "NOT READY: BoundedRegions gate under 90 percent (equivalent loop-tracing mutants); informational for the XO", "rows": [entry(r, ["g4", "g3r"]) for r in held]}
json.dump(hm, open(os.path.join(ROOT, "tools", "xo", "batch_splitbim_held.json"), "w"), indent=1)
lines = []
for r in rows:
    keys = ["g4", "g3a"] if r["id"] in AREA_ROWS else ["g4"]
    k = sum(stats[x]["killed"] for x in keys)
    sv = sum(stats[x]["survived"] for x in keys)
    lines.append(json.dumps({"row": r["id"], "tests": [r["test"]], "files": sum((stats[x].get("files", []) for x in keys), []), "gate_files": [rel[x] for x in keys], "gate_kill_rate": round(k / float(k + sv), 4),
                             "gate_mutants": sum(stats[x]["mutants_tried"] - stats[x].get("compile_failed", 0) for x in keys), "gate_group": "bimgeom_family", "gate_scope": a.scope, "survivors_justified": a.justify, "own_mutants": 0, "own_killed": 0}))
open(os.path.join(ROOT, "parity", "qc", "w0_p1_splitbim_mutants.jsonl"), "w").write("\n".join(lines) + "\n")
print("rows %d (held %d)" % (len(rows), len(held)))
