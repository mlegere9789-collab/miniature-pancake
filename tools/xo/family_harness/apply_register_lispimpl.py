#!/usr/bin/env python3
"""Apply lispimpl_rows.json (made by gen_lisp_impl.py) to the Register: narrowed statement, acceptance (real registered test id,
corpus, tolerance object) and one 'P2 lispimpl' notes line. Only the listed rows are touched; every other line stays byte for byte.
Run from the repository root, then parity/tools/normalize_register.py and validate_register.py --strict.
"""
import glob
import json
import os
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
rows = {r["id"]: r for r in json.load(open(os.path.join(ROOT, "tools", "xo", "family_harness", "lispimpl_rows.json"), encoding="utf-8"))}
done = set()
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
                keep, seen_ids = [], set()   # QC holds placed by the XO stay, each once (a re-run must not double them)
                for x in r.get("acceptance", []):
                    tid = str(x.get("test_id", ""))
                    if tid.endswith("-FULLSCOPE") and tid not in seen_ids:
                        seen_ids.add(tid)
                        keep.append(x)
                r["acceptance"] = [{"test_id": p["test"], "corpus": p["corpus"], "tolerance": p["tolerance"]}] + keep
                old = (r.get("notes") or "").strip()
                if "P2 lispimpl" in old:  # re-run: replace our own earlier line
                    old = old[:old.index("P2 lispimpl")].strip()
                r["notes"] = (old + " " if old else "") + p["notes"]
                ln = json.dumps(r, ensure_ascii=False)
                done.add(r["id"])
                changed = True
        out.append(ln)
    if changed:
        with open(path, "w", encoding="utf-8", newline="") as f:
            f.write("\n".join(out))
missing = set(rows) - done
print("updated %d rows" % len(done))
if missing:
    print("NOT FOUND: %s" % sorted(missing))
    sys.exit(1)

# the open remainder rows (SPLIT) of the narrowed rows: appended to SPLIT.jsonl, or replaced when already there
split = json.load(open(os.path.join(ROOT, "tools", "xo", "family_harness", "lispimpl_split_rows.json"), encoding="utf-8"))
spath = os.path.join(ROOT, "parity", "register", "autocad", "SPLIT.jsonl")
lisp = {}
with open(os.path.join(ROOT, "parity", "register", "autocad", "lisp.jsonl"), encoding="utf-8") as f:
    for ln in f:
        if ln.strip():
            r = json.loads(ln)
            lisp[r["id"]] = r
with open(spath, encoding="utf-8", newline="") as f:
    lines = f.read().split("\n")
ids = {s["id"]: s for s in split}
out = []
seen = set()
for ln in lines:
    if ln.strip():
        r = json.loads(ln)
        if r["id"] in ids:
            ln = None
            continue
    out.append(ln)
while out and not out[-1].strip():
    out.pop()
for s in split:
    par = lisp[s["parent"]]
    row = {"id": s["id"], "program": ["autocad"], "statement": s["statement"], "source": par["source"], "tier_now": "None", "target": "Best", "superiority": "Same.",
           "acceptance": [{"test_id": "T-" + s["id"], "corpus": "to be set from the parent row statement and notes",
                           "tolerance": {"class": "BEHAVIOURAL", "threshold": "every clause named in the statement gets a test that fails when that behaviour is removed"}}],
           "budget_ref": None, "factory": par.get("factory", "scripting-api-ai"), "domain": "SPLIT", "alias_of": None, "status": "open", "evidence": None,
           "notes": "SPLIT 2026-12-23 by P2 lispimpl: parent %s is narrowed to the behaviour its test pins; the remainder named here is open." % s["parent"]}
    out.append(json.dumps(row, ensure_ascii=False))
with open(spath, "w", encoding="utf-8", newline="") as f:
    f.write("\n".join(out) + "\n")
print("split rows: %d" % len(split))
