#!/usr/bin/env python3
"""Apply censusonehundredseven_rows.json (made by gen_censusonehundredseven.py) to the Register: narrowed statement, acceptance (real registered test id, corpus, tolerance object) and one
'P2 census107' notes line on each parent row, plus one open remainder row D8-<PROGRAM>-SPLITB-60nn per narrowed row in parity/register/<program>/SPLIT.jsonl.
Every other line stays byte for byte. Run from the repository root, then parity/tools/normalize_register.py and validate_register.py --strict."""
import glob
import json
import os

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
rows = {r["id"]: r for r in json.load(open(os.path.join(ROOT, "tools", "xo", "family_harness", "censusonehundredseven_rows.json"), encoding="utf-8"))}
done = set()
LOAD_EDITS = int(open(os.path.join(ROOT, "tools", "xo", "family_harness", "censusonehundredseven_load_edits.txt")).read().strip())
parents = {}
for prog in sorted({r["program"] for r in rows.values()}):
    for path in sorted(glob.glob(os.path.join(ROOT, "parity", "register", prog, "*.jsonl"))):
        if os.path.basename(path) == "SPLIT.jsonl":
            continue
        out, changed = [], False
        with open(path, encoding="utf-8", newline="") as f:
            lines = f.read().split("\n")
        for ln in lines:
            if ln.strip():
                r = json.loads(ln)
                p = rows.get(r.get("id"))
                if p:
                    parents[r["id"]] = dict(r)
                    r["statement"] = p["statement"]
                    r["acceptance"] = [{"test_id": p["test"], "corpus": p["corpus"], "tolerance": p["tolerance"]},
                                       {"test_id": "extra::FamCensusOneHundredSevenLoadCorpus", "corpus": "fam_censusonehundredseven_tests.cpp: %d edited saved texts (line, field, number, word and whitespace edits of two base documents) loaded after one recorded command, accepted or refused with the independent model's message, text and depths" % LOAD_EDITS, "tolerance": p["tolerance"]}]
                    old = (r.get("notes") or "").strip()
                    if "P2 census107" in old:
                        old = old[:old.index("P2 census107")].strip()
                    r["notes"] = (old + " " if old else "") + p["notes"]
                    ln = json.dumps(r, ensure_ascii=False)
                    done.add(r["id"])
                    changed = True
            out.append(ln)
        if changed:
            with open(path, "w", encoding="utf-8", newline="") as f:
                f.write("\n".join(out))
for prog in sorted({r["program"] for r in rows.values()}):
    split_path = os.path.join(ROOT, "parity", "register", prog, "SPLIT.jsonl")
    lines = [ln for ln in open(split_path, encoding="utf-8").read().split("\n") if ln.strip()]
    mine = {p["split_id"] for p in rows.values()}
    lines = [ln for ln in lines if json.loads(ln).get("id") not in mine]
    for rid, p in sorted(rows.items(), key=lambda kv: kv[1]["split_id"]):
        if p["program"] != prog:
            continue
        par = parents[rid]
        new = {"id": p["split_id"], "program": [prog],
               "statement": "The part of %s not covered by its narrowed test (modelled with %s): %s; and, for the whole feature, the reference application's own definition of it, equality of its results with the reference application's for the same input, the clear message it gives for invalid input, and one undo step restoring the original." % (rid, p["op"], p["rest"]),
               "source": par["source"], "tier_now": "None", "target": "Strong", "superiority": par.get("superiority", "Match the reference application's tools and exceed them with exact-kernel precision."),
               "acceptance": [{"test_id": "T-" + p["split_id"], "corpus": "to be set by the squad that takes the row; the remainder of %s" % rid,
                               "tolerance": {"class": "BEHAVIOURAL", "threshold": "every clause named in the statement gets a test that fails when that behaviour is removed"}}],
               "budget_ref": None, "factory": par.get("factory"), "domain": "SPLIT", "alias_of": None, "status": "open", "evidence": None,
               "notes": "SPLIT 2026-12-30 by P2 census107: remainder of %s, whose test pins the narrowed statement; this row keeps the clauses named here, which no test exercises yet." % rid}
        lines.append(json.dumps(new, ensure_ascii=False))
    with open(split_path, "w", encoding="utf-8", newline="") as f:
        f.write("\n".join(lines) + "\n")
print("split rows written: %d, parents updated: %d" % (len(rows), len(done)))
missing = set(rows) - done
if missing:
    print("NOT FOUND: %s" % sorted(missing))
