#!/usr/bin/env python3
"""Writes the presubmit manifest and the QC mutants record of the rhinogeom batch from rhinogeom_rows.json and the gate JSON(s).

    python3 tools/xo/family_harness/make_manifest_rhinogeom.py --gate g1.json --gate g2.json ... [--extra FILE ...] [--scope TEXT] [--justify TEXT ...]

Outputs: tools/xo/batch_rhinogeom.json, parity/qc/w0_p2_rhinogeom_gate/*.json (copies of the gate JSONs, byte for byte, and --extra files) and
parity/qc/w0_p2_rhinogeom_mutants.jsonl (one line per row)."""
import argparse
import json
import os
import re
import shutil

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
ap = argparse.ArgumentParser()
ap.add_argument("--gate", action="append", required=True)
ap.add_argument("--extra", action="append", default=[])
ap.add_argument("--branch", default="w0-p2-rhinogeom")
ap.add_argument("--batch-id", default="p2-rhinogeom")
ap.add_argument("--scope", default="")
ap.add_argument("--justify", action="append", default=[])
a = ap.parse_args()
rows = json.load(open(os.path.join(ROOT, "tools", "xo", "family_harness", "rhinogeom_rows.json"), encoding="utf-8"))
gdir = os.path.join(ROOT, "parity", "qc", "w0_p2_rhinogeom_gate")
os.makedirs(gdir, exist_ok=True)
rels, valid, killed, survived = [], 0, 0, 0
for g in a.gate:
    gj = json.load(open(g, encoding="utf-8"))
    rel = "parity/qc/w0_p2_rhinogeom_gate/%s" % os.path.basename(g)
    shutil.copyfile(g, os.path.join(ROOT, rel))
    rels.append(rel)
    valid += gj["mutants_tried"] - gj.get("compile_failed", 0)
    killed += gj["killed"]
    survived += gj["survived"]
for x in a.extra:
    shutil.copyfile(x, os.path.join(gdir, os.path.basename(x)))
rate = killed / float(killed + survived)

HDR = "dino8-kernel/include/dino8/kernel/rhinogeom_calc.h"
SKETCH = "dino8-kernel/include/dino8/kernel/cad2d_sketch.h"
CURVE = "dino8-kernel/src/curve.cpp"
MESH = "dino8-kernel/src/mesh.cpp"


def lines_of(rel):
    return open(os.path.join(ROOT, rel), encoding="utf-8").read().split("\n")


def func_range(rel, start_regex):
    src = lines_of(rel)
    for n, ln in enumerate(src, 1):
        if re.match(start_regex, ln):
            if ln.rstrip().endswith("}") and ln.count("{") == ln.count("}"):
                return [n, n]
            for m in range(n + 1, len(src) + 1):
                if src[m - 1] in ("}", "  }") and (src[m - 1] == "}" or ln.startswith("  ")):
                    return [n, m]
    raise SystemExit("not found: " + start_regex)


def hdr(name):
    return func_range(HDR, r"^inline [A-Za-z_:<>0-9 ,]+ %s\(" % re.escape(name))


CUR = {"Degree": [1716, 1716], "ControlPointCount": [1718, 1718], "WeightAt": [1722, 1722], "ControlPointAt": [1756, 1764], "KnotCount": [1777, 1777],
       "KnotAt": [1779, 1784], "Domain": [2927, 2930], "PointAt": [3065, 3069]}
SK = {"DistToSegment": func_range(SKETCH, r"^inline double DistToSegment\("), "Simplify": func_range(SKETCH, r"^inline std::vector<size_t> Simplify\(")}
for k in ("Degree", "ControlPointCount", "WeightAt", "ControlPointAt", "KnotCount", "KnotAt", "Domain", "PointAt"):
    cl = lines_of(CURVE)[CUR[k][0] - 1]
    assert ("NurbsCurve::" + k) in cl, (k, cl)

CLAIM = {
    "D8-RHINO-CURVE-0105": {SKETCH: {"DistToSegment": [SK["DistToSegment"]], "Simplify (Douglas-Peucker)": [SK["Simplify"]]}},
    "D8-RHINO-CURVE-0060": {HDR: {n: [hdr(n)] for n in ("UnitFrom", "HyperbolaFromFociAndPoint", "HyperbolaFromVerticesAndFocus", "HyperbolaFromCoefficients", "HyperbolaArc")},
                            CURVE: {"accessors " + k: [CUR[k]] for k in ("Degree", "ControlPointCount", "WeightAt", "ControlPointAt", "Domain", "PointAt")}},
    "D8-RHINO-CURVE-0011": {HDR: {"MeetLines": [hdr("MeetLines")]}},
    "D8-RHINO-CURVE-0133": {HDR: {n: [hdr(n)] for n in ("GrevilleEditPoints", "ControlPointsAsPoints")},
                            CURVE: {"accessors " + k: [CUR[k]] for k in ("Degree", "ControlPointCount", "ControlPointAt", "KnotCount", "KnotAt", "Domain", "PointAt")}},
    "D8-RHINO-SURF-0035": {HDR: {n: [hdr(n)] for n in ("UnitFrom", "ProjectCurveToPlane")},
                           CURVE: {"accessors " + k: [CUR[k]] for k in ("Degree", "WeightAt", "ControlPointAt", "KnotCount", "KnotAt", "PointAt")}},
    "D8-RHINO-CURVE-0125": {HDR: {"ChainCurves": [hdr("ChainCurves")]}},
    "D8-RHINO-ANNOT-0008": {HDR: {"PolylineCurveLength": [hdr("PolylineCurveLength")]}, CURVE: {"accessors " + k: [CUR[k]] for k in ("Degree", "ControlPointCount", "ControlPointAt")}},
    "D8-RHINO-ANNOT-0006": {HDR: {"PlanarPolygonProperties": [hdr("PlanarPolygonProperties")]}},
    "D8-RHINO-ANNOT-0014": {MESH: {"Mesh::Volume": [func_range(MESH, r"^double Mesh::Volume\(")]}},
}
manifest = {"batch_id": a.batch_id, "branch": a.branch,
            "scope_note": "These %d credits cover small closed-form kernel geometry used by Rhino-lane commands, each narrowed to the model its table pins: Douglas-Peucker reduction of planar vertex lists, hyperbola construction from foci, vertices or coefficients with exact rational arcs, extending and trimming two straight curves to their common point, control and Greville edit points of NURBS curves, orthogonal projection of NURBS curves onto a plane, end-to-end chains of curves, the value of a polyline curve length, the area and centroid of a planar polygon and the signed volume of a closed mesh. Expected values come from independent Python mathematics (exact Fractions, Bernstein and Cox-de Boor forms, breadth-first search). None claims equality with the reference application's commands, curved cases, or the placed dimension objects, which stay in the open remainder rows." % len(rows),
            "split_rows": [r["split_id"] for r in rows], "rows": []}
lines = []
for r in rows:
    cm = CLAIM[r["id"]]
    manifest["rows"].append({"id": r["id"], "tests": r["tests"], "clauses": [{"id": c, "text": t} for c, t in r["clauses"]], "gate_files": rels, "own_mutants": 0, "own_killed": 0,
                             "split_rows": [r["split_id"]], "claim_map": {f: {k: v for k, v in d.items()} for f, d in cm.items()}})
    lines.append(json.dumps({"row": r["id"], "tests": r["tests"], "files": sorted(cm), "gate_files": rels, "gate_kill_rate": round(rate, 4), "gate_mutants": valid,
                             "gate_group": "rhinogeom_family", "gate_scope": a.scope, "survivors_justified": a.justify, "own_mutants": 0, "own_killed": 0}))
json.dump(manifest, open(os.path.join(ROOT, "tools", "xo", "batch_rhinogeom.json"), "w"), indent=1)
open(os.path.join(ROOT, "parity", "qc", "w0_p2_rhinogeom_mutants.jsonl"), "w").write("\n".join(lines) + "\n")
print("rows %d, gate valid %d, killed %d, rate %.4f" % (len(rows), valid, killed, rate))
