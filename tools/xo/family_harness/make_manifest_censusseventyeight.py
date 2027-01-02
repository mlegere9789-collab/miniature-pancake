#!/usr/bin/env python3
"""Writes the presubmit manifest and the QC mutants record of the censusseventyeight family (Rhino, SketchUp, Archicad rows) from censusseventyeight_rows.json and the mutation-gate JSONs.

    python3 tools/xo/family_harness/make_manifest_censusseventyeight.py --gate normals=S/g/normals.json --gate rings=S/g/rings.json ...
        [--claims claims.json] [--justify TEXT ...] [--scope TEXT]

Every --gate is NAME=PATH of one mutgate2 output (one claim group). The gate JSONs are copied unchanged to
parity/qc/w0_p2_census78_gate/<NAME>.json. Outputs: tools/xo/batch_census78.json (manifest for tools/xo/presubmit.sh, with the claim
map and the remainder rows) and parity/qc/w0_p2_census78_mutants.jsonl (one line per row).
"""
import argparse
import json
import os
import shutil

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
ap = argparse.ArgumentParser()
ap.add_argument("--gate", action="append", required=True)
ap.add_argument("--branch", default="w0-p2-census78")
ap.add_argument("--batch-id", default="p2-census78")
ap.add_argument("--rows", default=os.path.join(ROOT, "tools", "xo", "family_harness", "censusseventyeight_rows.json"))
ap.add_argument("--claims", default=os.path.join(ROOT, "tools", "xo", "family_harness", "censusseventyeight_claims.json"))
ap.add_argument("--justify", action="append", default=[])
ap.add_argument("--scope", default="")
ap.add_argument("--own-mutants", action="append", default=[], help="ROW_ID=PATH of an own-mutant JSON (list of records with a status); copied to the gate directory")
a = ap.parse_args()
rows = json.load(open(a.rows, encoding="utf-8"))
claims = json.load(open(a.claims, encoding="utf-8")) if os.path.exists(a.claims) else {}
gates = []
os.makedirs(os.path.join(ROOT, "parity", "qc", "w0_p2_census78_gate"), exist_ok=True)
valid = killed = survived = 0
files = set()
for spec in a.gate:
    name, path = spec.split("=", 1)
    g = json.load(open(path, encoding="utf-8"))
    rel = "parity/qc/w0_p2_census78_gate/%s.json" % name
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
    dest = "parity/qc/w0_p2_census78_gate/own_mutants_%s.json" % rid.split("-")[-1]
    shutil.copyfile(path, os.path.join(ROOT, dest))
    own[rid] = (len(recs), sum(1 for r in recs if r["status"].startswith("killed")))
gate_data = {}
for rel in gates:
    gate_data[rel] = json.load(open(os.path.join(ROOT, rel), encoding="utf-8"))


def row_gates(rid):
    """the gate files of the claim groups that name this row (all gate files when no claim map names it)"""
    mine = [g["gate"] for g in claims.get("groups", []) if rid in g.get("rows", [])]
    return mine or gates


manifest = {"batch_id": a.batch_id, "branch": a.branch,
            "scope_note": "These credits cover 59 census rows (53 Rhino, 6 Grasshopper) about application, document, layer, print-output, input, gesture, mouse, key, properties-tab, options-page, parameter-menu and preferences-page options, which the kernel holds in one small typed settings model (option_settings_census78.h); each row is rewritten into a measurable clause set (the entry exists with a declared kind, range or words and default; only declared values are accepted; every other value is refused with a message and changes nothing; save and reload round trip; undo and redo; the visible-item list of a group of flags, a closed-form effect, or for the settings manager row the whole export and import) and pinned by tables from an independent Python oracle; none claims equality with the reference application, which stays in the open remainder rows D8-RHINO-SPLITB-2510 to 2562 and D8-GH-SPLITB-2563 to 2568. The digit-limit clause of the whole-number rows and the exponent-letter clause (e or E) of the decimal-number rows are pinned by named cases in the rows that carry such entries (a refused ten-digit text with an in-range value; accepted upper-case exponent texts; the nine-digit negative text); the mutation tool does not mutate string literals, so the character set of ParseReal and the digit limit of ParseInt are covered by the hand-built table sweep.",
            "claim_map": claims, "rows": []}
lines = []
for r in rows:
    rg = row_gates(r["id"])
    rv = sum(gate_data[x]["mutants_tried"] - gate_data[x].get("compile_failed", 0) for x in rg)
    rk = sum(gate_data[x]["killed"] for x in rg)
    rs = sum(gate_data[x]["survived"] for x in rg)
    rr = rk / float(rk + rs)
    rfiles = sorted({f for x in rg for f in gate_data[x].get("files", [])})
    manifest["rows"].append({"id": r["id"], "tests": [r["test"]], "clauses": r["clauses"], "gate_files": rg,
                             "own_mutants": own.get(r["id"], (0, 0))[0], "own_killed": own.get(r["id"], (0, 0))[1], "split_rows": [r["split_id"]]})
    lines.append(json.dumps({"row": r["id"], "tests": [r["test"]], "files": rfiles, "gate_files": rg,
                             "gate_kill_rate": round(rr, 4), "gate_mutants": rv, "gate_group": "census78_family", "gate_scope": a.scope,
                             "survivors_justified": a.justify, "own_mutants": own.get(r["id"], (0, 0))[0], "own_killed": own.get(r["id"], (0, 0))[1]}, sort_keys=False))
json.dump(manifest, open(os.path.join(ROOT, "tools", "xo", "batch_census78.json"), "w"), indent=1)
open(os.path.join(ROOT, "parity", "qc", "w0_p2_census78_mutants.jsonl"), "w").write("\n".join(lines) + "\n")
print("rows %d, gate files %d, valid %d, killed %d, survived %d, rate %.3f" % (len(rows), len(gates), valid, killed, survived, rate))
