#!/usr/bin/env python3
"""Brings the corpus text of the acceptance entry of a Register row in line with the family generator's rows file (case counts changed by the repair2 tests).

    sync_repairtwo_corpus.py <repo root> <rows json> <register jsonl> [row id ...]

Only the corpus string of the entry whose test_id equals the rows file's test is replaced, by an exact text replacement inside the line (every other byte of the
line is kept). Python 3.9, standard library only."""
import json
import sys


def main():
    root, rows_path, reg_path = sys.argv[1:4]
    want = set(sys.argv[4:])
    rows = {r["id"]: r for r in json.load(open(rows_path, encoding="utf-8"))}
    lines = open(reg_path, encoding="utf-8").read().split("\n")
    changed = 0
    for i, ln in enumerate(lines):
        if not ln.startswith("{"):
            continue
        d = json.loads(ln)
        rid = d.get("id")
        if rid not in rows or (want and rid not in want):
            continue
        r = rows[rid]
        for a in d.get("acceptance", []):
            if a.get("test_id") == r["test"] and a.get("corpus") != r["corpus"]:
                old = json.dumps(a["corpus"], ensure_ascii=False)
                new = json.dumps(r["corpus"], ensure_ascii=False)
                assert ln.count(old) == 1, (rid, "corpus text not unique in the line")
                lines[i] = ln.replace(old, new)
                changed += 1
    open(reg_path, "w", encoding="utf-8", newline="\n").write("\n".join(lines))
    print("corpus texts replaced:", changed)


if __name__ == "__main__":
    main()
