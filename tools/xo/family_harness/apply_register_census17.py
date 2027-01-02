#!/usr/bin/env python3
"""Apply geonodes_census17_rows.json (made by gen_geonodes_census17.py) to the Register: narrowed statement, acceptance (real registered test id, corpus,
tolerance object) and one 'P2 census17' notes line, plus one open remainder row D8-BLENDER-SPLITB-78nn per narrowed row (series 7801+).
Only the listed rows are touched; every other line stays byte for byte. Then run parity/tools/normalize_register.py and validate_register.py --strict."""
import glob
import json
import os
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
rows_list = json.load(open(os.path.join(ROOT, "tools", "xo", "family_harness", "geonodes_census17_rows.json"), encoding="utf-8"))
SPLIT_BASE = 7801
for i, r in enumerate(sorted(rows_list, key=lambda r: r["id"])):
    r["split_id"] = "D8-BLENDER-SPLITB-%d" % (SPLIT_BASE + i)
rows = {r["id"]: r for r in rows_list}
done, parents = set(), {}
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
                if "P2 census17" in old:
                    old = old[:old.index("P2 census17")].strip()
                r["notes"] = (old + " " if old else "") + (
                    "P2 census17 2026-12-30: statement narrowed to the model the table pins (own implementation %s, pure data in and out); equality with the reference "
                    "application's node output and the graph wiring are kept in the open remainder row %s." % (p["op"], p["split_id"]))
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
    if p["kind"] == "shade":
        tail = "equality of its shading result with the reference application's for the same inputs within the comparison tolerance, and the node saving and reloading with its settings intact"
        dflt = "render-anim"
    else:
        tail = "equality of its output values and geometry with the reference application's for the same inputs, the node wired into a geometry node graph through its sockets, and the node saving and reloading with its settings intact"
        dflt = "flow"
    new = {"id": p["split_id"], "program": ["blender"],
           "statement": "The part of %s not covered by its narrowed test (modelled with the kernel function %s): %s; and, for the whole node, %s." % (rid, p["op"], p["rest"], tail),
           "source": par["source"], "tier_now": "None", "target": "Strong", "superiority": par.get("superiority", "Match the reference application's node results and exceed them with exact-kernel precision."),
           "acceptance": [{"test_id": "T-" + p["split_id"], "corpus": "to be set by the squad that takes the row; the remainder of %s" % rid,
                           "tolerance": {"class": "BEHAVIOURAL", "threshold": "every clause named in the statement gets a test that fails when that behaviour is removed"}}],
           "budget_ref": None, "factory": par.get("factory", dflt), "domain": "SPLIT", "alias_of": None, "status": "open", "evidence": None,
           "notes": "SPLIT 2026-12-30 by P2 census17: remainder of %s, whose test pins the narrowed statement; this row keeps the clauses named here, which no test exercises yet." % rid}
    lines.append(json.dumps(new, ensure_ascii=False))
with open(split_path, "w", encoding="utf-8", newline="") as f:
    f.write("\n".join(lines) + "\n")
json.dump(rows_list, open(os.path.join(ROOT, "tools", "xo", "family_harness", "geonodes_census17_rows.json"), "w", encoding="utf-8"), indent=1, ensure_ascii=False)
print("split rows written: %d" % len(rows))
print("updated %d rows" % len(done))
missing = set(rows) - done
if missing:
    print("NOT FOUND: %s" % sorted(missing))
    sys.exit(1)
