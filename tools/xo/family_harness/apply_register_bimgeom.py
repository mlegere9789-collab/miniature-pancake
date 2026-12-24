#!/usr/bin/env python3
"""Apply bimgeom_rows.json (made by gen_dxf_entities.py) to the Register: narrowed statement, acceptance (real registered test id,
corpus, tolerance object) and one 'P1 splitbim' notes line. Only the listed rows are touched; every other line stays byte for byte.
Run from the repository root, then parity/tools/normalize_register.py and validate_register.py --strict.
"""
import glob
import json
import os
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
rows = {r["id"]: r for r in json.load(open(os.path.join(ROOT, "tools", "xo", "family_harness", "bimgeom_rows.json"), encoding="utf-8"))}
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
                r["acceptance"] = [{"test_id": p["test"], "corpus": p["corpus"], "tolerance": p["tolerance"]}]
                old = (r.get("notes") or "").strip()
                if "P1 splitbim" in old:  # re-run: replace our own earlier line
                    old = old[:old.index("P1 splitbim")].strip()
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
