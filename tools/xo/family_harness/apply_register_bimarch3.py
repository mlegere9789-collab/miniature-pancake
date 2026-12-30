#!/usr/bin/env python3
"""Applies the bimarch3 rows to the Register: narrowed statement, acceptance (registered test id, corpus, tolerance), one 'P2 bimarch3' notes line and one open
remainder row per narrowed row (D8-AUTOCAD-SPLITB-6301..) appended to parity/register/autocad/SPLIT.jsonl. Idempotent. Also writes
tools/xo/family_harness/bimarch3_rows.json (consumed by make_manifest_bimarch3.py). Then run normalize_register.py and validate_register.py --strict."""
import glob
import json
import os
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bimarch3_rows  # noqa: E402

T = "tests/extra/fam_bimarch3_tests.cpp"
NOTE = "P2 bimarch3 2026-12-30: table-driven test (" + T + ", tables from tools/xo/family_harness/gen_bimarch3.py); statement narrowed to the model the table pins; "
COUNTS = json.load(open(os.path.join(ROOT, "tools", "xo", "family_harness", "bimarch3_counts.json")))
EXACT = {"class": "EXACT", "threshold": "byte-for-byte equality of written files and group-for-group equality of built and parsed sections; factors compared at relative 1e-12 of the expected value"}
UNIT_TOL = {"class": "NUMERIC", "threshold": "relative 1e-12 of the expected factor"}
START = 6301


def main():
    regs = {}
    for f in glob.glob(os.path.join(ROOT, "parity", "register", "**", "*.jsonl"), recursive=True):
        regs[f] = open(f, encoding="utf-8", newline="").read().split("\n")
    where = {}
    for f, lines in regs.items():
        for i, ln in enumerate(lines):
            if ln.strip():
                where[json.loads(ln)["id"]] = (f, i)
    out, adds = [], []
    n = START
    for r in bimarch3_rows.ROWS:
        f, i = where[r["id"]]
        d = json.loads(regs[f][i])
        nid = "D8-AUTOCAD-SPLITB-%d" % n
        n += 1
        key = r["key"]
        corpus = "%d cases in data/fam_bimarch3_data.h (%s): %s" % (COUNTS[key], key, r["corpus_what"])
        d["statement"] = r["statement"]
        d["acceptance"] = [{"test_id": r["test"], "corpus": corpus, "tolerance": UNIT_TOL if r["kind"] == "unit" else EXACT}]
        old = (d.get("notes") or "").strip()
        if "P2 bimarch3" in old:
            old = old[:old.index("P2 bimarch3")].strip()
        d["notes"] = (old + " " if old else "") + NOTE + r["notes"]
        regs[f][i] = json.dumps(d, ensure_ascii=False)
        adds.append((r, d, nid))
        out.append({"id": r["id"], "test": r["test"], "remainder": nid, "clauses": [{"id": c, "text": t} for c, t, _ in r["clauses"]]})
    sf = os.path.join(ROOT, "parity", "register", "autocad", "SPLIT.jsonl")
    lines = regs[sf]
    have = {json.loads(ln)["id"] for ln in lines if ln.strip()}
    while lines and not lines[-1].strip():
        lines.pop()
    for r, p, nid in adds:
        if nid in have:
            continue
        lines.append(json.dumps({
            "id": nid, "program": p["program"],
            "statement": "Everything in the statement of %s that its test does not pin: %s." % (r["id"], r["rem"]),
            "source": p["source"], "tier_now": "None", "target": p["target"], "superiority": p.get("superiority", "Same."),
            "acceptance": [{"test_id": "T-" + nid, "corpus": "to be set by the squad from the parent row statement and notes",
                            "tolerance": {"class": "BEHAVIOURAL", "threshold": "every clause named in the statement gets a test that fails when that behaviour is removed"}}],
            "budget_ref": None, "factory": p["factory"], "domain": "SPLIT", "alias_of": None, "status": "open", "evidence": None,
            "notes": "SPLIT 2026-12-30 by P2 bimarch3: parent %s is narrowed to the behaviour its test pins; the remainder named here is open." % r["id"]}, ensure_ascii=False))
    lines.append("")
    for f, ls in regs.items():
        new = "\n".join(ls)
        old = open(f, encoding="utf-8", newline="").read()
        if new != old:
            open(f, "w", encoding="utf-8", newline="").write(new)
    json.dump(out, open(os.path.join(ROOT, "tools", "xo", "family_harness", "bimarch3_rows.json"), "w", encoding="utf-8"), indent=1)
    print("rows %d" % len(bimarch3_rows.ROWS))


main()
