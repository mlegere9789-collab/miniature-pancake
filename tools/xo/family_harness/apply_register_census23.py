#!/usr/bin/env python3
"""Apply censustwentythree_rows.json (made by gen_censustwentythree.py) to the Register: narrowed statement, acceptance (real registered test id, corpus, tolerance
object) and one 'P2 census23' notes line on each parent SPLIT row, plus one open remainder row D8-<PROGRAM>-SPLITB-84nn per narrowed row appended to the same
SPLIT.jsonl. Every other line stays byte for byte. Run from the repository root, then parity/tools/normalize_register.py and validate_register.py --strict."""
import json
import os
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
rows = {r["id"]: r for r in json.load(open(os.path.join(ROOT, "tools", "xo", "family_harness", "censustwentythree_rows.json"), encoding="utf-8"))}
done = set()
for prog in ("revit", "rhino"):
    path = os.path.join(ROOT, "parity", "register", prog, "SPLIT.jsonl")
    lines = open(path, encoding="utf-8", newline="").read().split("\n")
    out, parents = [], {}
    for ln in lines:
        if ln.strip():
            r = json.loads(ln)
            p = rows.get(r.get("id"))
            if p:
                parents[r["id"]] = dict(r)
                r["statement"] = p["statement"]
                r["acceptance"] = [{"test_id": p["test"], "corpus": p["corpus"], "tolerance": p["tolerance"]}]
                old = (r.get("notes") or "").strip()
                if "P2 census23" in old:
                    old = old[:old.index("P2 census23")].strip()
                r["notes"] = (old + " " if old else "") + p["notes"]
                ln = json.dumps(r, ensure_ascii=False)
                done.add(r["id"])
        out.append(ln)
    mine = {p["split_id"] for p in rows.values()}
    out = [ln for ln in out if not (ln.strip() and json.loads(ln).get("id") in mine)]
    while out and not out[-1].strip():
        out.pop()
    for rid, p in sorted(rows.items(), key=lambda kv: kv[1]["split_id"]):
        if rid not in parents:
            continue
        par = parents[rid]
        new = {"id": p["split_id"], "program": par["program"],
               "statement": "The part of %s not covered by its narrowed test (modelled with the kernel function %s): %s; and, for the whole feature, the reference application's own definition of it, equality of its results with the reference application's for the same input, the clear message it gives for invalid input, and one undo step restoring the original." % (rid, p["op"], p["rest"]),
               "source": par["source"], "tier_now": "None", "target": par.get("target", "Strong"), "superiority": par.get("superiority", "Match the reference application's tools and exceed them with exact-kernel precision."),
               "acceptance": [{"test_id": "T-" + p["split_id"], "corpus": "to be set by the squad that takes the row; the remainder of %s" % rid,
                               "tolerance": {"class": "BEHAVIOURAL", "threshold": "every clause named in the statement gets a test that fails when that behaviour is removed"}}],
               "budget_ref": None, "factory": par.get("factory"), "domain": "SPLIT", "alias_of": None, "status": "open", "evidence": None,
               "notes": "SPLIT 2026-12-30 by P2 census23: remainder of %s, whose test pins the narrowed statement; this row keeps the clauses named here, which no test exercises yet." % rid}
        out.append(json.dumps(new, ensure_ascii=False))
    with open(path, "w", encoding="utf-8", newline="") as f:
        f.write("\n".join(out) + "\n")
print("updated %d rows" % len(done))
missing = set(rows) - done
if missing:
    print("NOT FOUND: %s" % sorted(missing))
    sys.exit(1)
