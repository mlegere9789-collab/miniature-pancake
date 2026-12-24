#!/usr/bin/env python3
"""Apply colornodes_rows.json (made by gen_colornodes.py) to the Register: narrowed statement, acceptance (real registered test id,
corpus, tolerance object) and one 'P1 colornodes' notes line, plus one open remainder row D8-BLENDER-SPLITB-43nn per narrowed row.
Only the listed rows are touched; every other line stays byte for byte. Run from anywhere, then parity/tools/normalize_register.py
and validate_register.py --strict."""
import glob
import json
import os
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
rows = {r["id"]: r for r in json.load(open(os.path.join(ROOT, "tools", "xo", "family_harness", "colornodes_rows.json"), encoding="utf-8"))}
done = set()
parents = {}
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
                r["acceptance"] = [{"test_id": p["test"], "corpus": p["corpus"], "tolerance": p["tolerance"]}]
                old = (r.get("notes") or "").strip()
                if "P1 colornodes" in old:  # re-run: replace our own earlier line
                    old = old[:old.index("P1 colornodes")].strip()
                r["notes"] = (old + " " if old else "") + p["notes"]
                parents[r["id"]] = r
                ln = json.dumps(r, ensure_ascii=False)
                done.add(r["id"])
                changed = True
        out.append(ln)
    if changed:
        with open(path, "w", encoding="utf-8", newline="") as f:
            f.write("\n".join(out))
split_path = os.path.join(ROOT, "parity", "register", "blender", "SPLIT.jsonl")
lines = [ln for ln in open(split_path, encoding="utf-8").read().split("\n") if ln.strip()]
mine = {p["split_id"] for p in rows.values()}
lines = [ln for ln in lines if json.loads(ln).get("id") not in mine]
for rid, p in sorted(rows.items(), key=lambda kv: kv[1]["split_id"]):
    par = parents[rid]
    what = "output image" if p["kind"] == "cmp" else "shading result"
    new = {"id": p["split_id"], "program": ["blender"],
           "statement": "The part of %s not covered by its narrowed test (modelled with the kernel function %s): %s; and, for the whole node, equality of its %s with the reference application's for the same inputs within the comparison tolerance, and the node saving and reloading with its settings intact." % (rid, p["op"], p["rest"], what),
           "source": par["source"], "tier_now": "None", "target": "Strong", "superiority": par.get("superiority", "Match the reference application's node results and exceed them with exact-kernel precision."),
           "acceptance": [{"test_id": "T-" + p["split_id"], "corpus": "to be set by the squad that takes the row; the remainder of %s" % rid,
                           "tolerance": {"class": "BEHAVIOURAL", "threshold": "every clause named in the statement gets a test that fails when that behaviour is removed"}}],
           "budget_ref": None, "factory": par.get("factory", "render-anim"), "domain": "SPLIT", "alias_of": None, "status": "open", "evidence": None,
           "notes": "SPLIT 2026-12-24 by P1 colornodes: remainder of %s, whose test pins the narrowed statement; this row keeps the clauses named here, which no test exercises yet." % rid}
    lines.append(json.dumps(new, ensure_ascii=False))
with open(split_path, "w", encoding="utf-8", newline="") as f:
    f.write("\n".join(lines) + "\n")
print("split rows written: %d" % len(rows))
print("updated %d rows" % len(done))
missing = set(rows) - done
if missing:
    print("NOT FOUND: %s" % sorted(missing))
    sys.exit(1)
