#!/usr/bin/env python3
"""Writes tools/xo/batch_census2.json (presubmit manifest) from census2_rows.py and copies the final gate JSONs (byte-identical) into parity/qc/w0_p2_census2_gate/.
usage: make_manifest_census2.py <dir holding <group>_<seed>.json gate outputs> <seed>"""
import json
import os
import shutil
import sys

sys.path.insert(0, os.path.dirname(__file__))
from census2_rows import ROWS  # noqa: E402

ROOT = os.path.normpath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
GROUPS = {
    "g1arc": "cad2d_census2.h Norm360, Degrees and ArcThroughThreePoints (lines 25-30, 59-78)",
    "g2tan": "cad2d_census2.h kTol, IsNegligible, ContactPoints and the tangent-circle code (lines 23, 34-42, 87-223)",
    "g34": "cad2d_census2.h Distance, Degrees, SegmentCount, the polyline edits, grips and point entry (lines 24-25, 43, 229-324, 328-363)",
    "g5grid": "cad2d_sq11_snap.h kMinGridPixels, DisplayedGridSpacing, GridLine, GridLines (lines 100, 174-201)",
    "g6osnap": "cad2d_sq11_snap.h the kZ* mode constants and ParseOsnap3d (lines 56, 61-89) and cad2d_sysvars.h Up and Trim (67-76)",
    "g7sel": "cad2d_sq12_select.h DistSeg, PickDistance, Add, SetRemoveMode, SetSingle, Selected, Last, Pick, Undo, PickId, Apply, ApplyChange (lines 42-47, 114-118, 124-132, 162-170, 181-187, 196-217)",
}
ROWGROUPS = {
    "D8-AUTOCAD-CENSUS-0004": ["g1arc"], "D8-AUTOCAD-CENSUS-0002": ["g2tan"], "D8-AUTOCAD-CENSUS-0003": ["g2tan"],
    "D8-AUTOCAD-CENSUS-0006": ["g34"], "D8-AUTOCAD-CENSUS-0007": ["g34"], "D8-AUTOCAD-CENSUS-0008": ["g34"], "D8-AUTOCAD-CENSUS-0009": ["g34"], "D8-AUTOCAD-CENSUS-0010": ["g34"],
    "D8-AUTOCAD-CENSUS-1360": ["g1arc", "g34"], "D8-AUTOCAD-CENSUS-1361": ["g34"], "D8-AUTOCAD-CENSUS-1364": ["g34"], "D8-AUTOCAD-CENSUS-1365": ["g34"],
    "D8-AUTOCAD-CENSUS-1325": ["g34"], "D8-AUTOCAD-CENSUS-1328": ["g34"],
    "D8-AUTOCAD-CENSUS-0984": ["g5grid"], "D8-AUTOCAD-CENSUS-0986": ["g5grid"], "D8-AUTOCAD-CENSUS-0987": ["g5grid"],
    "D8-AUTOCAD-CENSUS-0990": ["g6osnap"], "D8-AUTOCAD-CENSUS-1346": ["g6osnap"], "D8-AUTOCAD-CENSUS-1347": ["g6osnap"], "D8-AUTOCAD-CENSUS-1348": ["g6osnap"],
    "D8-AUTOCAD-CENSUS-1351": ["g7sel"], "D8-AUTOCAD-CENSUS-1353": ["g7sel"], "D8-AUTOCAD-CENSUS-1354": ["g7sel"], "D8-AUTOCAD-CENSUS-1356": ["g7sel"],
}


def main():
    src, seed = sys.argv[1], sys.argv[2]
    out_dir = os.path.join(ROOT, "parity", "qc", "w0_p2_census2_gate")
    os.makedirs(out_dir, exist_ok=True)
    for g in GROUPS:
        shutil.copyfile(os.path.join(src, "%s_%s.json" % (g, seed)), os.path.join(out_dir, "%s.json" % g))
    rows = []
    for spec in ROWS:
        rid = spec["id"]
        rows.append({"id": rid, "tests": spec["tests"], "clauses": [{"id": str(i + 1), "text": c} for i, c in enumerate(spec["clauses"])],
                     "gate_files": ["parity/qc/w0_p2_census2_gate/%s.json" % g for g in ROWGROUPS[rid]], "own_mutants": 0, "own_killed": 0})
    man = {"batch_id": "p2-census2", "branch": "w0-p2-census2", "split_rows": sorted(s["remainder"] for s in ROWS), "legacy": False, "claim_map": GROUPS, "rows": rows}
    with open(os.path.join(ROOT, "tools", "xo", "batch_census2.json"), "w") as f:
        json.dump(man, f, indent=1)
        f.write("\n")
    print("wrote manifest with %d rows" % len(rows))


if __name__ == "__main__":
    main()
