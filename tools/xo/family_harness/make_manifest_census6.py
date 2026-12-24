#!/usr/bin/env python3
"""Writes tools/xo/batch_census6.json (presubmit manifest) and parity/qc/w0_p2_census6_mutants.jsonl (row -> gate files) from census6_rows.py and copies the final gate JSONs
(byte-identical) into parity/qc/w0_p2_census6_gate/.
usage: make_manifest_census6.py <dir holding <group>_<seed>.json gate outputs> <seed> <branch commit the gates ran at>"""
import json
import os
import shutil
import sys

sys.path.insert(0, os.path.dirname(__file__))
from census6_rows import ROWS  # noqa: E402

ROOT = os.path.normpath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
GROUPS = {
    "gA": "outscape_anim.h InsertKey (lines 43-56), KeyTangent (79-85), EvaluateChannel (89-111) and EvaluateChannelSlope (116-136)",
    "gB": "mesh_sq15.cpp Bad, the refusal helper every refusal of the rows goes through (lines 13-15), EvaluateRelativeShapeKeys and EvaluateAbsoluteShapeKeys (lines 179-199 and 201-236)",
    "gC": "vertex_weights.cpp CheckGroup (lines 13-15) and NormalizeAllGroups (114-125)",
    "gD": "mesh.cpp NewellNormal (lines 5619-5630) and Mesh::InsetFace (8085-8224); the refusals of a non-planar face, a self-crossing face and a zero-length edge are not claimed (the helpers IsRingPlanar and IsPlanarRingSimple that decide the first two, "
          "and the zero-edge branch, are kept in the remainder row), every line of InsetFace is gated",
    "gE": "render_math.h Clamp (22), Lerp (23-24), MixChannel and MixColors (103-124), Dot and Length (214-215), render_nodes_sq17.h CombineXyz and SeparateXyz (25-30) and outscape_sq24_tex.h CheckerColour (19-22)",
    "gF": "blender_census6.h (lines 17-120: Rgba, CombineRgba, SeparateRgba, CurveValue, ApplyRgbCurves, ApplyVectorCurves, TranslateCoords, ScaleCoords, RotateCoordsZ, SidePosition, AlignShifts) and render_math.h Lerp (23-24) and Vec3 operator+ (211, the whole of TranslateCoords)",
    "gG": "object_transform.h MedianCenter and BoundsCenter (lines 194-212)",
}
ROWGROUP = {}
for n in ("1972", "1993", "1995", "1109"):
    ROWGROUP[n] = "gA"
for n in ("1866", "1868", "1869"):
    ROWGROUP[n] = "gB"
ROWGROUP["1872"] = "gC"
ROWGROUP["0532"] = "gD"
for n in ("0462", "0484", "0466", "0470", "0485"):
    ROWGROUP[n] = "gE"
for n in ("0497", "0500", "0482", "0464", "0503", "0502", "0501", "1853"):
    ROWGROUP[n] = "gF"
for n in ("1793", "1792"):
    ROWGROUP[n] = "gG"
FILES = {
    "gA": ["dino8-kernel/include/dino8/kernel/outscape_anim.h"], "gB": ["dino8-kernel/src/mesh_sq15.cpp"], "gC": ["dino8-kernel/src/vertex_weights.cpp"], "gD": ["dino8-kernel/src/mesh.cpp"],
    "gE": ["dino8-kernel/include/dino8/kernel/render_math.h", "dino8-kernel/include/dino8/kernel/render_nodes_sq17.h", "dino8-kernel/include/dino8/kernel/outscape_sq24_tex.h"],
    "gF": ["dino8-kernel/include/dino8/kernel/blender_census6.h", "dino8-kernel/include/dino8/kernel/render_math.h"], "gG": ["dino8-kernel/include/dino8/kernel/object_transform.h"],
}


def main():
    src, seed, commit = sys.argv[1], sys.argv[2], sys.argv[3]
    out_dir = os.path.join(ROOT, "parity", "qc", "w0_p2_census6_gate")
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
        g = ROWGROUP[rid.split("-")[-1]]
        d = gate[g]
        valid = d["mutants_tried"] - d["compile_failed"]
        gf = ["parity/qc/w0_p2_census6_gate/%s.json" % g]
        rows.append({"id": rid, "tests": spec["tests"], "clauses": [{"id": str(i + 1), "text": c} for i, c in enumerate(spec["clauses"])], "gate_files": gf, "own_mutants": 0, "own_killed": 0})
        lines.append({"row": rid, "tests": spec["tests"], "files": FILES[g], "gate_files": gf, "gate_kill_rate": d["kill_rate"], "gate_mutants": d["mutants_tried"], "gate_group": "census6_" + g,
                      "gate_scope": "every mutant of the claimed lines (" + GROUPS[g] + ") with --max-per-line 100 and --max 3000, so no mutant is sampled out, seed " + seed + ", at the branch tip code",
                      "survivors_justified": ["every survivor is labelled in parity/qc/w0_p2_census6_gate/survivors.json (equivalent with proof, outside the claim with reason, or killed under AddressSanitizer)"],
                      "own_mutants": 0, "own_killed": 0})
    man = {"batch_id": "p2-census6", "branch": "w0-p2-census6", "split_rows": sorted(s["remainder"] for s in ROWS), "legacy": False, "claim_map": GROUPS, "rows": rows}
    with open(os.path.join(ROOT, "tools", "xo", "batch_census6.json"), "w") as f:
        json.dump(man, f, indent=1)
        f.write("\n")
    with open(os.path.join(ROOT, "parity", "qc", "w0_p2_census6_mutants.jsonl"), "w") as f:
        for l in lines:
            f.write(json.dumps(l) + "\n")
    print("wrote manifest with %d rows" % len(rows))


if __name__ == "__main__":
    main()
