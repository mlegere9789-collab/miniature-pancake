#!/usr/bin/env python3
"""Writes tools/xo/batch_census29.json (presubmit manifest) and parity/qc/w0_p2_census29_mutants.jsonl (row -> gate files) from census29_rows.py and copies the final gate JSONs
(byte-identical) into parity/qc/w0_p2_census29_gate/.
usage: make_manifest_census29.py <dir holding <group>_<seed>.json gate outputs> <seed> <branch commit the gates ran at>"""
import json
import os
import shutil
import sys

sys.path.insert(0, os.path.dirname(__file__))
from census29_rows import ROWS  # noqa: E402

ROOT = os.path.normpath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
GROUPS = {
    "gP": "blender_props29.h lines 26-248: NormaliseDecimal, Validate (every kind), Registry (Has, Get, Set, Undo, Redo, ToText, FromText, Find), the unit table Units, FindUnit, ConvertUnit and LengthInMetres",
    "gS": "blender_props29_spec.h lines 22-84: the spec table Spec() (names, kinds, ranges, choices and defaults of the 60 properties)",
}
FILES = {"gP": ["dino8-kernel/include/dino8/kernel/blender_props29.h"], "gS": ["dino8-kernel/include/dino8/kernel/blender_props29_spec.h"]}


def main():
    src, seed, commit = sys.argv[1], sys.argv[2], sys.argv[3]
    out_dir = os.path.join(ROOT, "parity", "qc", "w0_p2_census29_gate")
    os.makedirs(out_dir, exist_ok=True)
    gate = {}
    for g in GROUPS:
        shutil.copyfile(os.path.join(src, "%s_%s.json" % (g, seed)), os.path.join(out_dir, "%s.json" % g))
        d = json.load(open(os.path.join(out_dir, "%s.json" % g)))
        assert d["commit"].startswith(commit) or commit.startswith(d["commit"][:8]), (g, d["commit"], commit)
        gate[g] = d
    rows, lines = [], []
    gf = ["parity/qc/w0_p2_census29_gate/%s.json" % g for g in GROUPS]
    scope = "every mutant of the claimed lines (" + "; ".join(GROUPS.values()) + ") with --max-per-line 100 and a --max above the mutant count, so no mutant is sampled out, seed " + seed + ", at the branch tip code"
    rate = min(gate[g]["kill_rate"] for g in GROUPS)
    total = sum(gate[g]["mutants_tried"] for g in GROUPS)
    for spec in ROWS:
        rows.append({"id": spec["id"], "tests": spec["tests"], "clauses": [{"id": str(i + 1), "text": c} for i, c in enumerate(spec["clauses"])], "gate_files": gf, "own_mutants": 0, "own_killed": 0})
        lines.append({"row": spec["id"], "tests": spec["tests"], "files": sum((FILES[g] for g in GROUPS), []), "gate_files": gf, "gate_kill_rate": rate, "gate_mutants": total,
                      "gate_group": "census29_family", "gate_scope": scope,
                      "survivors_justified": ["every survivor is labelled in parity/qc/w0_p2_census29_gate/survivors.json (equivalent with proof, outside the claim with reason, or killed under AddressSanitizer)"],
                      "own_mutants": 0, "own_killed": 0})
    man = {"batch_id": "p2-census29", "branch": "w0-p2-census29", "split_rows": sorted(s["remainder"] for s in ROWS), "legacy": False, "claim_map": GROUPS, "rows": rows}
    with open(os.path.join(ROOT, "tools", "xo", "batch_census29.json"), "w") as f:
        json.dump(man, f, indent=1)
        f.write("\n")
    with open(os.path.join(ROOT, "parity", "qc", "w0_p2_census29_mutants.jsonl"), "w") as f:
        for l in lines:
            f.write(json.dumps(l) + "\n")
    print("wrote manifest with %d rows" % len(rows))


if __name__ == "__main__":
    main()
