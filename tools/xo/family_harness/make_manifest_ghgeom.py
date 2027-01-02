#!/usr/bin/env python3
"""Writes the presubmit manifest and the QC mutants record of the ghgeom batch from ghgeom_rows.json and the gate JSON(s).

    python3 tools/xo/family_harness/make_manifest_ghgeom.py --gate g1.json --gate g2.json ... [--scope TEXT] [--justify TEXT ...]

Outputs: tools/xo/batch_ghgeom.json, parity/qc/w0_p2_ghgeom_gate/*.json (copies of the gate JSONs) and parity/qc/w0_p2_ghgeom_mutants.jsonl (one line per row)."""
import argparse
import json
import os
import re
import shutil

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
ap = argparse.ArgumentParser()
ap.add_argument("--gate", action="append", required=True)
ap.add_argument("--branch", default="w0-p2-ghgeom")
ap.add_argument("--batch-id", default="p2-ghgeom")
ap.add_argument("--scope", default="")
ap.add_argument("--justify", action="append", default=[])
a = ap.parse_args()
rows = json.load(open(os.path.join(ROOT, "tools", "xo", "family_harness", "ghgeom_rows.json"), encoding="utf-8"))
os.makedirs(os.path.join(ROOT, "parity", "qc", "w0_p2_ghgeom_gate"), exist_ok=True)
rels, valid, killed, survived = [], 0, 0, 0
for g in a.gate:
    gj = json.load(open(g, encoding="utf-8"))
    rel = "parity/qc/w0_p2_ghgeom_gate/%s" % os.path.basename(g)
    shutil.copyfile(g, os.path.join(ROOT, rel))
    rels.append(rel)
    valid += gj["mutants_tried"] - gj.get("compile_failed", 0)
    killed += gj["killed"]
    survived += gj["survived"]
rate = killed / float(killed + survived)
manifest = {"batch_id": a.batch_id, "branch": a.branch,
            "scope_note": "These %d credits cover the Dino Flow components for vector multiply and divide, To Polar, Points to Numbers, Numbers to Points, Line + Pt, Line + Line, the Unit Y and Unit Z axis vectors, the projection Project Along and the orientation Orient Direction, One Over X, the triangle centres (circumcentre, incentre, orthocentre, centroid), the polyline measures Segment Lengths, Polygon Center and Curve Middle, Knot Vector, and the Line | Plane crossing, evaluated on the table's items with the palette defaults of a node created in a graph, pinned by closed-form Python tables written independently in Python; none claims equality with the reference application's components, the matching of lists and trees by the graph solver, or behaviour in larger graphs, which stay in the open remainder rows." % len(rows),
            "rows": []}
OWN = "dino8-app/src/flow/FlowNodesGhGeom.cpp"
src = open(os.path.join(ROOT, OWN), encoding="utf-8").read().split("\n")
marks = [(n, ln) for n, ln in enumerate(src, 1) if re.match(r"  // ---- .* ----", ln)]
helper_end = next(n for n, ln in enumerate(src, 1) if ln == "}  // namespace")
reg_end = len(src) - 1


def block(name):
    for i, (n, ln) in enumerate(marks):
        if ln.strip() == "// ---- %s ----" % name:
            e = marks[i + 1][0] - 1 if i + 1 < len(marks) else reg_end - 1
            return [n, e]
    raise SystemExit("no block " + name)


BLOCK = {"Unit Y": None, "Unit Z": None, "Unit X": None, "Multiply": "Multiply and Divide (vector by number)", "Divide": "Multiply and Divide (vector by number)"}
ENGINE = {"dino8-app/src/flow/FlowGraph.cpp": {"EvalContext::Out and OutList (without the list flag lines 30-31)": [[24, 29], [32, 33]], "Registry::Add and Registry::Find": [[42, 49]],
                                               "Graph::Add (without the id, type name and position lines 68, 69, 71 and the modified flag line 76)": [[64, 67], [70, 70], [72, 75], [77, 77]]},
          "dino8-app/src/flow/FlowData.cpp": {"Value::AsNumber (numeric kinds and the refusal)": [[127, 129], [138, 139]], "Value::AsPoint (point, vector, number kinds and the refusal)": [[155, 156], [163, 163], [165, 168]],
                                              "Value::AsVector (without the plane line 171)": [[170, 170], [172, 176]], "Value::AsPlane (plane kind)": [[179, 179]], "Value::Transformed (point and vector kinds)": [[233, 237], [243, 246]]},
          "dino8-app/src/flow/FlowData.h": {"Value factories Number, Point, Vector and PlaneV (the kind of every output)": [[67, 67], [71, 73]]},
          "dino8-app/src/flow/FlowGraph.h": {"EvalContext::In, List, Num, Int (body without the default argument and the clamp of huge values) and Fail": [[59, 60], [62, 62], [71, 72], [74, 76], [87, 87]]},
          "dino8-app/src/flow/FlowNodesOutput.cpp": {"the forward declaration and the call of RegisterGhGeomFlowNodes in RegisterBuiltinNodes (the component exists only through them)": [[29, 29], [90, 90]]},
          "dino8-kernel/src/curve.cpp": {"NurbsCurve::Degree, ControlPointCount and ControlPointAt (the vertex accessors of every curve input)": [[1716, 1718], [1756, 1764]]}}
lines = []
for r in rows:
    cm = {OWN: {"helpers (In, Out, vector arithmetic, Frame, Vertices, LineOf, Triangle)": [[16, helper_end - 1]]}}
    for n in r["nodes"]:
        if n in ("Unit X", "Unit Y", "Unit Z"):
            cm.setdefault("dino8-app/src/flow/FlowNodesRows3.cpp", {})["the axis nodes loop (Unit X, Unit Y, Unit Z) and the In and Out helpers"] = [[20, 23], [31, 41]]
        elif n == "Rotate Direction":
            cm["dino8-app/src/flow/FlowNodesSq26Flow.cpp"] = {"helpers In, Out, FiniteVec, FinitePt, CrossOf, DotOf": [[18, 26]], "RotationAbout": [[74, 88]], "kPi": [[108, 108]], "Rotate Direction": [[249, 279]]}
        else:
            cm[OWN][n] = [block(BLOCK.get(n) or n)]
    for f, d in ENGINE.items():
        cm[f] = {k: v for k, v in d.items()}
    manifest["rows"].append({"id": r["id"], "tests": [r["test"]], "clauses": r["clauses"], "gate_files": rels, "own_mutants": 0, "own_killed": 0, "split_rows": [r["split_id"]], "claim_map": cm})
    lines.append(json.dumps({"row": r["id"], "tests": [r["test"]], "files": sorted(cm), "gate_files": rels, "gate_kill_rate": round(rate, 4), "gate_mutants": valid,
                             "gate_group": "ghgeom_family", "gate_scope": a.scope, "survivors_justified": a.justify, "own_mutants": 0, "own_killed": 0}))
json.dump(manifest, open(os.path.join(ROOT, "tools", "xo", "batch_ghgeom.json"), "w"), indent=1)
open(os.path.join(ROOT, "parity", "qc", "w0_p2_ghgeom_mutants.jsonl"), "w").write("\n".join(lines) + "\n")
print("rows %d, gate valid %d, killed %d, rate %.4f" % (len(rows), valid, killed, rate))
