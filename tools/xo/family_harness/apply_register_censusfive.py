#!/usr/bin/env python3
"""Apply censusfive_rows.json (made by gen_censusfive.py) to the Register: narrowed statement, acceptance (real registered test id, corpus,
tolerance object) and one 'P2 census5' notes line; plus one open remainder row per narrowed row (D8-AUTOCAD-SPLITB-51nn for AutoCAD parents,
D8-REVIT-SPLITB-51nn for Revit parents). Only the listed rows are touched; every other line stays byte for byte.
Run from the repository root, then parity/tools/normalize_register.py and validate_register.py --strict.
"""
import glob
import json
import os
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
rows = json.load(open(os.path.join(ROOT, "tools", "xo", "family_harness", "censusfive_rows.json"), encoding="utf-8"))
byid = {r["id"]: r for r in rows}
FN = {"filter": "bimdoc::Test with the operator named in the statement", "phase": "bimdoc::StatusInPhase, PhasePreset and FilterByPhase",
      "dim": "bim8::DimTextStyle with LinearText, AlternateText and DimensionText"}
done = set()
for path in sorted(glob.glob(os.path.join(ROOT, "parity", "register", "**", "*.jsonl"), recursive=True)):
    out, changed = [], False
    with open(path, encoding="utf-8", newline="") as f:
        lines = f.read().split("\n")
    for ln in lines:
        if ln.strip():
            r = json.loads(ln)
            p = byid.get(r.get("id"))
            if p:
                r["statement"] = p["statement"]
                r["acceptance"] = [{"test_id": p["test"], "corpus": p["corpus"], "tolerance": {"class": "EXACT", "threshold": "texts, truth values and status names equal the table exactly; no numeric tolerance"}}]
                old = (r.get("notes") or "").strip()
                if "P2 census5" in old:  # re-run: replace our own earlier line
                    old = old[:old.index("P2 census5")].strip()
                r["notes"] = (old + " " if old else "") + p["notes"] + " The part not pinned lives in %s; the functions are not given inputs they could change, so 'input unchanged' is not claimed; equality with the reference application's own output is not claimed." % p["split_id"]
                ln = json.dumps(r, ensure_ascii=False)
                done.add(r["id"])
                changed = True
        out.append(ln)
    if changed:
        with open(path, "w", encoding="utf-8", newline="") as f:
            f.write("\n".join(out))
parents = {}
for prog in ("autocad", "revit"):
    for path in sorted(glob.glob(os.path.join(ROOT, "parity", "register", prog, "*.jsonl"))):
        for ln in open(path, encoding="utf-8"):
            if ln.strip():
                r = json.loads(ln)
                if r.get("id") in byid:
                    parents[r["id"]] = r
for prog in ("AUTOCAD", "REVIT"):
    split_path = os.path.join(ROOT, "parity", "register", prog.lower(), "SPLIT.jsonl")
    lines = [ln for ln in open(split_path, encoding="utf-8").read().split("\n") if ln.strip()]
    mine = {p["split_id"] for p in rows if p["id"].split("-")[1] == prog}
    lines = [ln for ln in lines if json.loads(ln).get("id") not in mine]
    for p in sorted((p for p in rows if p["id"].split("-")[1] == prog), key=lambda p: p["split_id"]):
        par = parents[p["id"]]
        new = {"id": p["split_id"], "program": [prog.lower()],
               "statement": "The part of %s not covered by its narrowed test (modelled with %s): %s; and, for the whole feature, the reference application's own definition and output, the dialog or command that sets it, and its saved form." % (p["id"], FN[p["remainder_kind"]], p["rest"]),
               "source": par["source"], "tier_now": "None", "target": "Strong", "superiority": par.get("superiority", "Match the reference application's drafting and documentation behaviour and exceed it with exact, scriptable results."),
               "acceptance": [{"test_id": "T-" + p["split_id"], "corpus": "to be set by the squad that takes the row; the remainder of %s" % p["id"],
                               "tolerance": {"class": "BEHAVIOURAL", "threshold": "every clause named in the statement gets a test that fails when that behaviour is removed"}}],
               "budget_ref": None, "factory": par.get("factory", "drafting-docs"), "domain": "SPLIT", "alias_of": None, "status": "open", "evidence": None,
               "notes": "SPLIT 2026-12-24 by P2 census5: remainder of %s, whose test pins the narrowed statement; this row keeps the clauses named here, which no test exercises yet." % p["id"]}
        lines.append(json.dumps(new, ensure_ascii=False))
    with open(split_path, "w", encoding="utf-8", newline="") as f:
        f.write("\n".join(lines) + "\n")
print("split rows written: %d" % len(rows))
missing = set(byid) - done
print("updated %d rows" % len(done))
if missing:
    print("NOT FOUND: %s" % sorted(missing))
    sys.exit(1)
