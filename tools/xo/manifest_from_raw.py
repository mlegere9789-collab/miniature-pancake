#!/usr/bin/env python3
"""Reconstruct a presubmit batch manifest (tools/xo/batch.json) for one squad of a past wave from the squad
results JSON (a list of dicts like S/w26_raw_full.json).

    manifest_from_raw.py RAW.json SQUAD BASE_COMMIT [--prefix origin/w0-sq26-] [--repo DIR] > batch.json

Clauses are not recoverable from those results, so the manifest is marked "legacy": true (clause coverage is then a
WARN per row instead of a FAIL). Gate files and own-mutant counts come from the branch's parity/qc/*_mutants.jsonl."""
import argparse
import json
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from xo_common import branch_qc, git_out, row_gate_files  # noqa: E402


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("raw")
    ap.add_argument("squad")
    ap.add_argument("base")
    ap.add_argument("--prefix", default="origin/w0-sq26-")
    ap.add_argument("--repo", default=".")
    a = ap.parse_args()
    raw = json.load(open(a.raw))
    x = [e for e in raw if e["squad"] == a.squad][0]
    ref = a.prefix + a.squad
    mut, files = branch_qc(a.repo, a.base, ref)
    rows = []
    for r in x["rows_ready"]:
        gfs, m = row_gate_files(r["id"], mut, files)
        rows.append({"id": r["id"], "tests": r["tests"], "clauses": [], "gate_files": gfs,
                     "own_mutants": m.get("own_mutants", 0), "own_killed": m.get("own_killed", 0),
                     "split_rows": [r["split_row"]] if re.match(r"^D8-[A-Z0-9]+(-[A-Z0-9]+)*-\d+$", r.get("split_row") or "") else []})
    # new SPLIT rows: ids added to parity/register/**/SPLIT.jsonl on the branch
    new_ids = set()
    for f in git_out(["diff", "--name-only", "--diff-filter=AM", a.base, ref, "--", "parity/register"], a.repo).split():
        if f.endswith("SPLIT.jsonl"):
            old = set(re.findall(r'"id": "([^"]+)"', git_out(["show", "%s:%s" % (a.base, f)], a.repo)))
            new_ids |= set(re.findall(r'"id": "([^"]+)"', git_out(["show", "%s:%s" % (ref, f)], a.repo))) - old
    for r in rows:
        r["split_rows"] = []
    json.dump({"batch_id": "%s-%s" % (os.path.basename(a.prefix.rstrip("-")), a.squad), "branch": x["branch"], "base": a.base,
               "legacy": True, "split_rows": sorted(new_ids), "rows": rows}, sys.stdout, indent=1)
    print()


if __name__ == "__main__":
    main()
