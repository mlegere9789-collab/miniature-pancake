#!/usr/bin/env python3
"""Apply enscape_rows.json (made by gen_enscape.py) to the Register: narrowed statement, acceptance (real registered test id, corpus, tolerance object) and one
'P1 enscape' notes line for each delivered open remainder row, plus one open remainder row D8-ENSCAPE-SPLITB-57nn per narrowed row (series 5701+).
Only the listed rows are touched; every other line stays byte for byte. Then run parity/tools/normalize_register.py and validate_register.py --strict."""
import glob
import json
import os
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
rows_list = json.load(open(os.path.join(ROOT, "tools", "xo", "family_harness", "enscape_rows.json"), encoding="utf-8"))
SPLIT_BASE = 5701
for i, r in enumerate(sorted(rows_list, key=lambda r: r["id"])):
    r["split_id"] = "D8-ENSCAPE-SPLITB-%d" % (SPLIT_BASE + i)
rows = {r["id"]: r for r in rows_list}
done, parents = set(), {}
split_path = os.path.join(ROOT, "parity", "register", "enscape", "SPLIT.jsonl")
for path in sorted(glob.glob(os.path.join(ROOT, "parity", "register", "**", "*.jsonl"), recursive=True)):
    out, changed = [], False
    with open(path, encoding="utf-8", newline="") as f:
        lines = f.read().split("\n")
    for ln in lines:
        if ln.strip():
            r = json.loads(ln)
            p = rows.get(r.get("id"))
            if p:
                r["statement"] = p["statement"]
                tol_class = "EXACT" if p["id"].endswith(("-2603",)) else "TOLERANCE"
                r["acceptance"] = [{"test_id": p["test"], "corpus": p["corpus"], "tolerance": {"class": tol_class, "threshold": p["threshold"]}}]
                old = (r.get("notes") or "").strip()
                if "P1 enscape" in old:
                    old = old[:old.index("P1 enscape")].strip()
                r["notes"] = (old + " " if old else "") + (
                    "P1 enscape 2026-12-24: statement narrowed to the software reference model the table pins (own implementation %s, buffers and bytes in and out); "
                    "nothing a graphics card draws is claimed, and the part left out is kept in the open remainder row %s." % (p["op"], p["split_id"]))
                parents[r["id"]] = r
                ln = json.dumps(r, ensure_ascii=False)
                done.add(r["id"])
                changed = True
        out.append(ln)
    if changed:
        with open(path, "w", encoding="utf-8", newline="") as f:
            f.write("\n".join(out))
lines = [ln for ln in open(split_path, encoding="utf-8").read().split("\n") if ln.strip()]
mine = {p["split_id"] for p in rows.values()}
lines = [ln for ln in lines if json.loads(ln).get("id") not in mine]
for rid, p in sorted(rows.items(), key=lambda kv: kv[1]["split_id"]):
    par = parents[rid]
    new = {"id": p["split_id"], "program": ["enscape"],
           "statement": "The part of %s not covered by its narrowed test (the software reference model %s): %s." % (rid, p["op"], p["rest"]),
           "source": par["source"], "tier_now": "None", "target": "Strong", "superiority": par.get("superiority", "Dino 8 renders this with the same maths, tested against an independent oracle."),
           "acceptance": [{"test_id": "T-" + p["split_id"], "corpus": "to be set by the squad that takes the row; the remainder of %s" % rid,
                           "tolerance": {"class": "BEHAVIOURAL", "threshold": "every clause named in the statement gets a test that fails when that behaviour is removed"}}],
           "budget_ref": None, "factory": par.get("factory", "render-anim"), "domain": "SPLIT", "alias_of": None, "status": "open", "evidence": None,
           "notes": "SPLIT 2026-12-24 by P2 enscape: remainder of %s, whose test pins the narrowed statement; this row keeps what no test exercises yet. Parent: %s." % (rid, rid)}
    lines.append(json.dumps(new, ensure_ascii=False))
with open(split_path, "w", encoding="utf-8", newline="") as f:
    f.write("\n".join(lines) + "\n")
json.dump(rows_list, open(os.path.join(ROOT, "tools", "xo", "family_harness", "enscape_rows.json"), "w", encoding="utf-8"), indent=1, ensure_ascii=False)
print("split rows written: %d" % len(rows))
print("updated %d rows" % len(done))
missing = set(rows) - done
if missing:
    print("NOT FOUND: %s" % sorted(missing))
    sys.exit(1)
