#!/usr/bin/env python3
"""Apply meshobj_rows.json (made by gen_meshobj.py) to the Register: narrowed statement, acceptance (real registered test id,
corpus, tolerance object) and one 'P2 meshobj' notes line, plus one open remainder row (SPLITB) per narrowed row in the SPLIT file of the row's
program. Only the listed rows are touched; every other line stays byte for byte. Run from the repository root, then
parity/tools/normalize_register.py and validate_register.py --strict."""
import glob
import json
import os
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
rows = {r["id"]: r for r in json.load(open(os.path.join(ROOT, "tools", "xo", "family_harness", "meshobj_rows.json"), encoding="utf-8"))}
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
                parents[r["id"]] = dict(r)
                r["statement"] = p["statement"]
                r["acceptance"] = [{"test_id": p["test"], "corpus": p["corpus"], "tolerance": p["tolerance"]}]
                old = (r.get("notes") or "").strip()
                if "P2 meshobj" in old:  # re-run: replace our own earlier line
                    old = old[:old.index("P2 meshobj")].strip()
                r["notes"] = (old + " " if old else "") + p["notes"]
                ln = json.dumps(r, ensure_ascii=False)
                done.add(r["id"])
                changed = True
        out.append(ln)
    if changed:
        with open(path, "w", encoding="utf-8", newline="") as f:
            f.write("\n".join(out))
by_code = {}
for rid, p in rows.items():
    by_code.setdefault("BLENDER", []).append(p)
for code, plist in by_code.items():
    prog = code.lower()
    split_path = os.path.join(ROOT, "parity", "register", prog, "SPLIT.jsonl")
    lines = [ln for ln in open(split_path, encoding="utf-8").read().split("\n") if ln.strip()]
    mine = {p["split_id"] for p in plist}
    lines = [ln for ln in lines if json.loads(ln).get("id") not in mine]
    for p in sorted(plist, key=lambda x: x["split_id"]):
        par = parents[p["id"]]
        new = {"id": p["split_id"], "program": [prog],
               "statement": "The part of %s not covered by its narrowed test (modelled with the kernel function %s): %s; and, for the whole operation, the reference application's own definition of it, equality of its output data with the reference application's for the same input, and one undo step restoring the original." % (p["id"], p["op"], p["rest"]),
               "source": par["source"], "tier_now": "None", "target": "Strong", "superiority": par.get("superiority", "Match the reference application's edit tools and exceed them with exact-kernel precision."),
               "acceptance": [{"test_id": "T-" + p["split_id"], "corpus": "to be set by the squad that takes the row; the remainder of %s" % p["id"],
                               "tolerance": {"class": "BEHAVIOURAL", "threshold": "every clause named in the statement gets a test that fails when that behaviour is removed"}}],
               "budget_ref": None, "factory": par.get("factory", "mesh-subd-sculpt"), "domain": "SPLIT", "alias_of": None, "status": "open", "evidence": None,
               "notes": "SPLIT 2026-12-30 by P2 meshobj: remainder of %s, whose test pins the narrowed statement; this row keeps the clauses named here, which no test exercises yet." % p["id"]}
        lines.append(json.dumps(new, ensure_ascii=False))
    with open(split_path, "w", encoding="utf-8", newline="") as f:
        f.write("\n".join(lines) + "\n")
# verify: every register acceptance corpus/statement equals the generator's
bad = []
for path in sorted(glob.glob(os.path.join(ROOT, "parity", "register", "**", "*.jsonl"), recursive=True)):
    for ln in open(path, encoding="utf-8").read().split("\n"):
        if ln.strip():
            r = json.loads(ln)
            p = rows.get(r.get("id"))
            if p and (r["acceptance"][0]["corpus"] != p["corpus"] or r["statement"] != p["statement"] or r["acceptance"][0]["tolerance"] != p["tolerance"]
                      or r["acceptance"][0]["test_id"] != p["test"]):
                bad.append(r["id"])
if bad:
    print("REGISTER DIFFERS FROM meshobj_rows.json: %s" % sorted(bad))
    sys.exit(1)
print("register corpus/statement/tolerance equal meshobj_rows.json for %d rows" % len(rows))
print("split rows written: %d" % len(rows))
missing = set(rows) - done
print("updated %d rows" % len(done))
if missing:
    print("NOT FOUND: %s" % sorted(missing))
    sys.exit(1)
