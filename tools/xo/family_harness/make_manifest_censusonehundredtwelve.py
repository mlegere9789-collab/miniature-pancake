#!/usr/bin/env python3
"""Writes the presubmit manifest and the QC mutants record of the census112 family from censusonehundredtwelve_rows.json, defs_censusonehundredtwelve.py
and the mutation-gate JSONs.

    python3 tools/xo/family_harness/make_manifest_censusonehundredtwelve.py --gate textcodes=PATH --gate expandcodes=PATH --gate newheader=PATH --gate layout=PATH \
        [--justify TEXT ...] --scope TEXT

The gate JSONs are copied unchanged to parity/qc/w0_p2_census112_gate/<NAME>.json. Outputs: tools/xo/batch_census112.json and
parity/qc/w0_p2_census112_mutants.jsonl (one line per row)."""
import argparse
import json
import os
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
sys.path.insert(0, HERE)
import defs_censusonehundredtwelve as D  # noqa: E402

ap = argparse.ArgumentParser()
ap.add_argument("--gate", action="append", required=True)
ap.add_argument("--branch", default="w0-p2-census112")
ap.add_argument("--batch-id", default="p2-census112")
ap.add_argument("--justify", action="append", default=[])
ap.add_argument("--scope", default="")
a = ap.parse_args()

GROUP_FILES = {
    "textcodes": ("dino8-kernel/include/dino8/kernel/cad2d_sq11_text.h", "207-223,234-361,364-380,387-411", "multiline text code reader and writer (ReadNumber, ParseMText, Num, EscapeText, WriteMText)"),
    "expandcodes": ("dino8-kernel/include/dino8/kernel/cad2d_draft_extra.h", "22-72", "AppendUtf8, HexDigit and ExpandTextCodes (percent symbols, unicode escape)"),
    "newheader": ("dino8-kernel/include/dino8/kernel/cad2d_censusonehundredtwelve.h", "whole file", "ExpandPercentRuns and the named linetype library with its variants (Resolved, ResolveLinetype, ScaledPattern, LayoutNamedLinetype)"),
    "layout": ("dino8-kernel/include/dino8/kernel/cad2d_sq12_lin.h", "40-77", "LayoutLinetype, the dash layout along a line"),
}


def groups_of(num):
    n = int(num)
    if n <= 1035:
        return ["textcodes"]
    if n <= 1039:
        return ["expandcodes"]
    if n <= 1041:
        return ["newheader", "expandcodes"]
    return ["newheader", "layout"]


os.makedirs(os.path.join(ROOT, "parity", "qc", "w0_p2_census112_gate"), exist_ok=True)
gate_data, rel_of = {}, {}
for spec in a.gate:
    name, path = spec.split("=", 1)
    rel = "parity/qc/w0_p2_census112_gate/%s.json" % name
    shutil.copyfile(path, os.path.join(ROOT, rel))
    rel_of[name] = rel
    gate_data[name] = json.load(open(path, encoding="utf-8"))
tv = tk = ts = 0
for g in gate_data.values():
    tv += g["mutants_tried"] - g.get("compile_failed", 0)
    tk += g["killed"]
    ts += g["survived"]
groups = []
for name in sorted(rel_of):
    f, lines, what = GROUP_FILES[name]
    groups.append({"gate": rel_of[name], "file": f, "lines": lines, "what": what, "excluded": "nothing",
                   "rows": [D.P + n for n in sorted(D.DEFS) if name in groups_of(n)]})
claim_map = {"note": "Claimed code: the multiline text code reader and writer of cad2d_sq11_text.h (ReadNumber, ParseMText, Num, EscapeText, WriteMText, lines 207-223, 234-361, 364-380, 387-411); AppendUtf8, HexDigit and ExpandTextCodes of cad2d_draft_extra.h (lines 22-72); the whole new header cad2d_censusonehundredtwelve.h (percent toggles and the named linetype library); and LayoutLinetype of cad2d_sq12_lin.h (lines 40-77) on which the variants rely. Not claimed: the library files and hatch code of cad2d_sq12_lin.h, SymbolCodePoint of cad2d_draft_extra.h. Every mutant the tool generates (--max-per-line 100, --max 3000, nothing sampled out), at the branch code tip, clean worktree. Survivors are labelled in censusonehundredtwelve_survivor_labels.json.",
             "groups": groups, "tests_run": "all 38 tests of the family"}
manifest = {"batch_id": a.batch_id, "branch": a.branch,
            "scope_note": "These credits cover 38 AutoCAD census rows (multiline text codes, percent and unicode escape codes of single-line text, named linetypes with their half and double scale variants) whose feature the kernel has as a parser, an expander and a dash layout; each row is rewritten into a measurable clause set (declared codes and values, refusals, group scope, write and read back, exact dash layout) and pinned by tables from an independent Python model; none claims equality with the reference application.",
            "claim_map": claim_map, "split_rows": [], "rows": []}
lines = []
for num in sorted(D.DEFS):
    rid = D.P + num
    info = D.INFO[rid]
    split_id = "D8-AUTOCAD-SPLITB-%d" % (9150 + sorted(D.DEFS).index(num))
    manifest["split_rows"].append(split_id)
    gn = groups_of(num)
    rv = sum(gate_data[x]["mutants_tried"] - gate_data[x].get("compile_failed", 0) for x in gn)
    rk = sum(gate_data[x]["killed"] for x in gn)
    rs = sum(gate_data[x]["survived"] for x in gn)
    rfiles = sorted({GROUP_FILES[x][0] for x in gn})
    gfiles = [rel_of[x] for x in gn]
    clauses = [{"id": cid, "text": D.DEFS[num]["clauses"][cid]} for cid in info["clauses"]]
    manifest["rows"].append({"id": rid, "tests": ["extra::" + info["test"]], "clauses": clauses, "gate_files": gfiles, "own_mutants": 0, "own_killed": 0, "split_rows": [split_id]})
    lines.append(json.dumps({"row": rid, "tests": ["extra::" + info["test"]], "files": rfiles, "gate_files": gfiles, "gate_kill_rate": round(rk / float(rk + rs), 4), "gate_mutants": rv,
                             "gate_group": "census112_family", "gate_scope": a.scope, "survivors_justified": a.justify, "own_mutants": 0, "own_killed": 0}))
json.dump(manifest, open(os.path.join(ROOT, "tools", "xo", "batch_census112.json"), "w"), indent=1)
open(os.path.join(ROOT, "parity", "qc", "w0_p2_census112_mutants.jsonl"), "w").write("\n".join(lines) + "\n")
print("rows %d, gates %d, valid %d, killed %d, survived %d, rate %.3f" % (len(lines), len(gate_data), tv, tk, ts, tk / float(tk + ts)))
