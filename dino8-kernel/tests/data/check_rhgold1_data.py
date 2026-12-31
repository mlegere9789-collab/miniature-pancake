#!/usr/bin/env python3
"""Verify that rhgold1_golden.jsonl equals the recorded reference file, record for record.

Independent of the C++ test and of whatever produced the table: it reads the table, the case file and the recorded file and
checks, for every table row, that id/op/args/measure come from the case file and ok/out/tolerance equal the recorded record
exactly (parsed JSON equality, so number formatting does not matter). It also checks completeness (every case of the table's
operations is present, no extra rows, no duplicates) and that the table carries only numbers, booleans and our own keys.

  check_rhgold1_data.py --table rhgold1_golden.jsonl --cases cases.jsonl --golden golden.jsonl [--golden more.jsonl]
Exit status 0 only if every check passes.
"""
import argparse, json, sys

ROW_KEYS = {"id", "op", "args", "measure", "ok", "out", "tolerance"}


def load(paths):
    recs = {}
    for p in paths:
        with open(p, encoding="utf-8") as f:
            for n, line in enumerate(f, 1):
                if line.strip():
                    r = json.loads(line)
                    recs[r["id"]] = r  # later files override earlier ones, as the comparer does
    return recs


def numbers_only(v, path, bad):
    if isinstance(v, dict):
        for k, x in v.items():
            numbers_only(x, path + "." + k, bad)
    elif isinstance(v, list):
        for i, x in enumerate(v):
            numbers_only(x, f"{path}[{i}]", bad)
    elif isinstance(v, str):
        bad.append(f"{path}: string value {v!r}")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--table", required=True)
    ap.add_argument("--cases", required=True)
    ap.add_argument("--golden", required=True, nargs="+")
    a = ap.parse_args()
    cases, golden = load([a.cases]), load(a.golden)
    errors, seen = [], set()
    rows = []
    with open(a.table, encoding="utf-8") as f:
        for n, line in enumerate(f, 1):
            if line.strip():
                rows.append((n, json.loads(line)))
    for n, row in rows:
        cid = row.get("id")
        if set(row) != ROW_KEYS:
            errors.append(f"line {n} {cid}: keys {sorted(row)} != {sorted(ROW_KEYS)}")
        if cid in seen:
            errors.append(f"line {n} {cid}: duplicate")
        seen.add(cid)
        if cid not in cases or cid not in golden:
            errors.append(f"line {n} {cid}: not in the case file / recorded file")
            continue
        c, g = cases[cid], golden[cid]
        for k in ("op", "args", "measure"):
            if row.get(k) != c.get(k):
                errors.append(f"line {n} {cid}: {k} differs from the case file")
        if row.get("ok") != g.get("ok"):
            errors.append(f"line {n} {cid}: ok differs ({row.get('ok')} vs {g.get('ok')})")
        if row.get("out") != g.get("out", {}):
            errors.append(f"line {n} {cid}: out differs from the recorded values")
        if row.get("tolerance") != g.get("tolerance", 0.001):
            errors.append(f"line {n} {cid}: tolerance differs")
        bad = []
        numbers_only({k: row[k] for k in ("args", "out")}, "", bad)
        errors += [f"line {n} {cid}: {b}" for b in bad]
    ops = {row["op"] for _, row in rows}
    expected = {cid for cid, c in cases.items() if c["op"] in ops and cid in golden}
    for cid in sorted(expected - seen):
        errors.append(f"{cid}: a case of a covered operation is missing from the table")
    print(f"table rows {len(rows)}, covered operations {sorted(ops)}, expected {len(expected)}, errors {len(errors)}")
    for e in errors:
        print("ERROR", e)
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
