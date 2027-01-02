#!/usr/bin/env python3
"""Apply grasshopperflow_rows.json (made by gen_grasshopperflow.py) to the Register: narrowed statement, acceptance (real registered test id, corpus,
tolerance object) and one 'P2 ghflow' notes line, plus one open remainder row D8-GH-SPLITB-61nn per narrowed row (series 6101+).
Only the listed rows are touched; every other line stays byte for byte. Then run parity/tools/normalize_register.py and validate_register.py --strict."""
import glob
import json
import os
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
rows_list = json.load(open(os.path.join(ROOT, "tools", "xo", "family_harness", "grasshopperflow_rows.json"), encoding="utf-8"))
SPLIT_BASE = 6101
for i, r in enumerate(sorted(rows_list, key=lambda r: r["id"])):
    r["split_id"] = "D8-GH-SPLITB-%d" % (SPLIT_BASE + i)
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
                if "P2 ghflow" in old:
                    old = old[:old.index("P2 ghflow")].strip()
                r["notes"] = (old + " " if old else "") + (
                    "P2 ghflow 2026-12-30: statement narrowed to the model the table pins (the evaluation function of the Dino Flow component(s) %s, run on the table's items with the palette defaults of a node created in a graph); "
                    "equality with the reference application's component and the unpinned graph behaviour are kept in the open remainder row %s." % (", ".join(p["nodes"]), p["split_id"]))
                parents[r["id"]] = r
                ln = json.dumps(r, ensure_ascii=False)
                done.add(r["id"])
                changed = True
        out.append(ln)
    if changed:
        with open(path, "w", encoding="utf-8", newline="") as f:
            f.write("\n".join(out))
split_path = os.path.join(ROOT, "parity", "register", "grasshopper", "SPLIT.jsonl")
lines = [ln for ln in open(split_path, encoding="utf-8").read().split("\n") if ln.strip()]
mine = {p["split_id"] for p in rows.values()}
lines = [ln for ln in lines if json.loads(ln).get("id") not in mine]
for rid, p in sorted(rows.items(), key=lambda kv: kv[1]["split_id"]):
    par = parents[rid]
    new = {"id": p["split_id"], "program": ["grasshopper"],
           "statement": "The part of %s not covered by its narrowed test (modelled with the Dino Flow component(s) %s): %s; and, for the whole component, equality of its results with the reference application's for the same inputs, the matching of lists of different lengths and of trees as the graph solver performs it, and the component wired into graphs (several sources, deeper trees, other components in between) with its settings saved and reloaded intact." % (rid, ", ".join(p["nodes"]), p["rest"]),
           "source": par["source"], "tier_now": "None", "target": "Strong", "superiority": par.get("superiority", "Match the reference application's component results and exceed them with exact-kernel precision."),
           "acceptance": [{"test_id": "T-" + p["split_id"], "corpus": "to be set by the squad that takes the row; the remainder of %s" % rid,
                           "tolerance": {"class": "BEHAVIOURAL", "threshold": "every clause named in the statement gets a test that fails when that behaviour is removed"}}],
           "budget_ref": None, "factory": par.get("factory", "flow"), "domain": "SPLIT", "alias_of": None, "status": "open", "evidence": None,
           "notes": "SPLIT 2026-12-30 by P2 ghflow: remainder of %s, whose test pins the narrowed statement; this row keeps the clauses named here, which no test exercises yet." % rid}
    lines.append(json.dumps(new, ensure_ascii=False))
with open(split_path, "w", encoding="utf-8", newline="") as f:
    f.write("\n".join(lines) + "\n")
json.dump(rows_list, open(os.path.join(ROOT, "tools", "xo", "family_harness", "grasshopperflow_rows.json"), "w", encoding="utf-8"), indent=1, ensure_ascii=False)
print("split rows written: %d" % len(rows))
print("updated %d rows" % len(done))
missing = set(rows) - done
if missing:
    print("NOT FOUND: %s" % sorted(missing))
    sys.exit(1)
