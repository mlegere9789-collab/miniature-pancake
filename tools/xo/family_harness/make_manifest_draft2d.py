#!/usr/bin/env python3
"""Writes the presubmit manifest and the QC mutants record of the draft2d batch from draft2d_rows.json and the gate JSONs.

    python3 tools/xo/family_harness/make_manifest_draft2d.py --cpp-gate g1.json --sq16-gate g2.json --sq19-gate g3.json [--labels survivor_labels.json]

Outputs: tools/xo/batch_draft2d.json, parity/qc/w0_p2_draft2d_gate/draft2d_*.json (copies of the gate JSONs) and parity/qc/w0_p2_draft2d_mutants.jsonl (one line per row)."""
import argparse
import json
import os
import re
import shutil

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
ap = argparse.ArgumentParser()
ap.add_argument("--cpp-gate", required=True)
ap.add_argument("--sq16-gate", required=True)
ap.add_argument("--sq19-gate", required=True)
ap.add_argument("--labels", default="")
ap.add_argument("--branch", default="w0-p2-draft2d")
ap.add_argument("--batch-id", default="p2-draft2d")
a = ap.parse_args()
rows = json.load(open(os.path.join(ROOT, "tools", "xo", "family_harness", "draft2d_rows.json"), encoding="utf-8"))
os.makedirs(os.path.join(ROOT, "parity", "qc", "w0_p2_draft2d_gate"), exist_ok=True)
gates = {}
for key, path in (("cpp", a.cpp_gate), ("sq16", a.sq16_gate), ("sq19", a.sq19_gate)):
    gj = json.load(open(path, encoding="utf-8"))
    rel = "parity/qc/w0_p2_draft2d_gate/draft2d_%s.json" % key
    shutil.copyfile(path, os.path.join(ROOT, rel))
    valid = gj["mutants_tried"] - gj.get("compile_failed", 0)
    gates[key] = dict(rel=rel, valid=valid, killed=gj["killed"], survived=gj["survived"], rate=gj["killed"] / float(gj["killed"] + gj["survived"]), seed=gj["seed"])
labels = json.load(open(a.labels, encoding="utf-8")) if a.labels else {}
CPP = "dino8-kernel/src/cad2d_draft2d.cpp"
src = open(os.path.join(ROOT, CPP), encoding="utf-8").read().split("\n")
funcs, anon, cur, anon_start = {}, [], None, None
for n, ln in enumerate(src, 1):
    if ln.startswith("namespace {"):
        anon_start = n
    elif ln.startswith("}  // namespace") and anon_start and "dino8" not in ln:
        anon.append([anon_start, n])
        anon_start = None
    m = re.match(r"^[A-Za-z][\w:<>, ]*?[ &*](\w+)\(.*\)\s*(const\s*)?\{\s*$", ln)
    if m and anon_start is None:
        cur = [m.group(1), n]
    if cur and ln == "}" and anon_start is None:
        funcs[cur[0]] = [cur[1], n]
        cur = None
body = {f: "\n".join(src[r[0] - 1:r[1]]) for f, r in funcs.items()}


def closure(name, seen=None):
    seen = seen if seen is not None else set()
    if name in seen or name not in body:
        return seen
    seen.add(name)
    for g in funcs:
        if g != name and re.search(r"\b%s\(" % g, body[name]):
            closure(g, seen)
    return seen


HDR = {
    "D8-AUTOCAD-CENSUS-1016": ("sq16", "dino8-kernel/include/dino8/kernel/cad2d_sq16_dim.h", {"DimNumber": [[24, 43]]}),
    "D8-AUTOCAD-CENSUS-0306": ("sq16", "dino8-kernel/include/dino8/kernel/cad2d_sq16_dim.h", {"ComposeDimensionText": [[70, 82]]}),
    "D8-AUTOCAD-CENSUS-1021": ("sq19", "dino8-kernel/include/dino8/kernel/cad2d_sq19_dim.h", {"FeetInchText": [[29, 75]]}),
    "D8-AUTOCAD-CENSUS-1022": ("sq19", "dino8-kernel/include/dino8/kernel/cad2d_sq19_dim.h", {"FeetInchText": [[29, 75]]}),
}
CPP_OPS = {"G0014": ["DivideArc", "MeasureArc", "DividePolyline", "MeasurePolyline"], "G0016": ["TangentCirclesToTwoCircles", "TangentCirclesToLineAndCircle"],
           "G0006": ["ArcFromStartCentreAngle", "ArcFromCentreStartChord", "ArcFromStartEndRadius", "NormalizeDegrees"], "G0008": ["RectangleOutline"], "G0040": ["ReversePolyline"],
           "G6805": ["FilletPolylineCorners"], "G6806": ["ChamferPolylineCorners"], "G7701": ["BlockInsertMatrix", "RectangularArrayOfBlock", "PolarArrayOfBlock"],
           "G6403": ["OffsetCircleRadius", "OffsetArc", "OffsetArcThroughPoint"]}
manifest = {"batch_id": a.batch_id, "branch": a.branch,
            "scope_note": "These %d credits cover closed-form 2D drafting models written for this lane (measure and divide on arcs and polylines, tangent circles of a given radius, arcs from three kinds of data, rectangle outlines with cut or rounded corners, reversing polylines with arcs, rounding and chamfering polyline corners, block insertion and array item matrices, offsets of circles and arcs) and four pins of existing dimension-text code (decimal separator, zero-feet and zero-inch suppression, prefix and suffix), each against a Python oracle (complex-number geometry, exact decimal and fraction arithmetic, matrix products); none claims equality with the reference application's drawing commands, which stay in the open remainder rows." % len(rows),
            "rows": []}
lines = []
for r in rows:
    key = r["key"]
    if key in CPP_OPS:
        g = gates["cpp"]
        fm = {}
        for op in CPP_OPS[key]:
            for f in sorted(closure(op)):
                fm[f] = [funcs[f]]
        cm = {"file": CPP, "functions": fm, "helpers_anonymous_namespace_lines": anon}
        gname = "draft2d_cpp"
    else:
        gk, f, fn = HDR[r["id"]]
        g = gates[gk]
        cm = {"file": f, "functions": fn, "helpers_anonymous_namespace_lines": []}
        gname = "draft2d_" + gk
    manifest["rows"].append({"id": r["id"], "tests": [r["test"]], "clauses": r["clauses"], "gate_files": [g["rel"]], "own_mutants": 0, "own_killed": 0, "split_rows": [r["split_id"]], "claim_map": cm})
    lines.append(json.dumps({"row": r["id"], "tests": [r["test"]], "files": [cm["file"]], "gate_files": [g["rel"]], "gate_kill_rate": round(g["rate"], 4), "gate_mutants": g["valid"], "gate_group": gname,
                             "gate_scope": "all mutants of the claimed ranges (mutgate2, --max-per-line 9, seed %s)" % g["seed"], "survivors_justified": labels.get(gname, []), "own_mutants": 0, "own_killed": 0}))
manifest["split_rows"] = [r["split_id"] for r in rows]
json.dump(manifest, open(os.path.join(ROOT, "tools", "xo", "batch_draft2d.json"), "w"), indent=1)
open(os.path.join(ROOT, "parity", "qc", "w0_p2_draft2d_mutants.jsonl"), "w").write("\n".join(lines) + "\n")
print("rows %d" % len(rows), {k: (v["valid"], v["killed"], round(v["rate"], 4)) for k, v in gates.items()})
