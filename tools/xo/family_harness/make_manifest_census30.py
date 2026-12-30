#!/usr/bin/env python3
"""Writes tools/xo/batch_census30.json (presubmit manifest) and parity/qc/w0_p2_census30_mutants.jsonl (row -> gate files) from census30_spec.py and copies the final gate JSONs
(byte-identical) into parity/qc/w0_p2_census30_gate/.
usage: make_manifest_census30.py <dir holding <group>_<seed>.json gate outputs> <seed> <branch commit the gates ran at>"""
import json
import os
import shutil
import sys

sys.path.insert(0, os.path.dirname(__file__))
from census30_spec import ROWS  # noqa: E402

ROOT = os.path.normpath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
GROUPS = {
    "gA": "datamodel_census30.h lines 1-end: Canonical and its number grammars (IsWholeNumber, IsDecimalNumber, AllDigits, SplitItems), Chain, DerivesFrom, AllProps, NameScope, Instance (Set, Reset, PropLines, ApplyLine, Save, Load), "
          "CheckName, ParseHandle and Bank (New, NewIn, Rename, Set, SetFake, Link, Unlink, Copy, Remove, Users, Count, Save, Load, Resolve, SplitFields, NameFree, Unique)",
    "gB": "datamodel_census30_table.h: the generated type and collection table (every literal of the table is mutated; the probes and scenarios pin defaults, bounds, enum items and lengths)",
}
FILES = {"gA": ["dino8-kernel/include/dino8/kernel/datamodel_census30.h"], "gB": ["dino8-kernel/include/dino8/kernel/datamodel_census30_table.h"]}


def main():
    src, seed, commit = sys.argv[1], sys.argv[2], sys.argv[3]
    out_dir = os.path.join(ROOT, "parity", "qc", "w0_p2_census30_gate")
    os.makedirs(out_dir, exist_ok=True)
    gate = {}
    for g in GROUPS:
        shutil.copyfile(os.path.join(src, "%s_%s.json" % (g, seed)), os.path.join(out_dir, "%s.json" % g))
        d = json.load(open(os.path.join(out_dir, "%s.json" % g)))
        assert d["commit"].startswith(commit) or commit.startswith(d["commit"][:8]), (g, d["commit"], commit)
        gate[g] = d
    rows, lines = [], []
    for spec in ROWS:
        rid = spec["id"]
        gf = ["parity/qc/w0_p2_census30_gate/%s.json" % g for g in GROUPS]
        rows.append({"id": rid, "tests": spec["tests"], "clauses": [{"id": str(i + 1), "text": c} for i, c in enumerate(spec["clauses"])], "gate_files": gf, "own_mutants": 0, "own_killed": 0})
        valid = {g: gate[g]["mutants_tried"] - gate[g]["compile_failed"] for g in GROUPS}
        lines.append({"row": rid, "tests": spec["tests"], "files": FILES["gA"] + FILES["gB"], "gate_files": gf, "gate_kill_rate": gate["gA"]["kill_rate"], "gate_mutants": gate["gA"]["mutants_tried"],
                      "gate_group": "census30", "gate_scope": "every mutant of the claimed code (" + "; ".join(GROUPS.values()) + ") with --max-per-line 100 and --max 3000, so no mutant is sampled out, seed " + seed + ", at the branch tip code",
                      "survivors_justified": ["every survivor is labelled in parity/qc/w0_p2_census30_gate/survivors.json"], "own_mutants": 0, "own_killed": 0})
    man = {"batch_id": "p2-census30", "branch": "w0-p2-census30", "split_rows": sorted(s["remainder"] for s in ROWS), "legacy": False, "claim_map": GROUPS, "rows": rows}
    with open(os.path.join(ROOT, "tools", "xo", "batch_census30.json"), "w") as f:
        json.dump(man, f, indent=1)
        f.write("\n")
    with open(os.path.join(ROOT, "parity", "qc", "w0_p2_census30_mutants.jsonl"), "w") as f:
        for l in lines:
            f.write(json.dumps(l) + "\n")
    print("wrote manifest with %d rows" % len(rows))


if __name__ == "__main__":
    main()
