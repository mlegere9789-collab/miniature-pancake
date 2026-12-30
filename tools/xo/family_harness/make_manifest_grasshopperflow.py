#!/usr/bin/env python3
"""Writes the presubmit manifest and the QC mutants record of the ghflow batch from grasshopperflow_rows.json and the gate JSON(s).

    python3 tools/xo/family_harness/make_manifest_grasshopperflow.py --gate g1.json --gate g2.json ... [--scope TEXT] [--justify TEXT ...]

Outputs: tools/xo/batch_ghflow.json, parity/qc/w0_p2_ghflow_gate/*.json (copies of the gate JSONs) and parity/qc/w0_p2_ghflow_mutants.jsonl (one line per row)."""
import argparse
import json
import os
import re
import shutil

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
ap = argparse.ArgumentParser()
ap.add_argument("--gate", action="append", required=True)
ap.add_argument("--branch", default="w0-p2-ghflow")
ap.add_argument("--batch-id", default="p2-ghflow")
ap.add_argument("--scope", default="")
ap.add_argument("--justify", action="append", default=[])
a = ap.parse_args()
rows = json.load(open(os.path.join(ROOT, "tools", "xo", "family_harness", "grasshopperflow_rows.json"), encoding="utf-8"))
os.makedirs(os.path.join(ROOT, "parity", "qc", "w0_p2_ghflow_gate"), exist_ok=True)
rels, valid, killed, survived = [], 0, 0, 0
for g in a.gate:
    gj = json.load(open(g, encoding="utf-8"))
    rel = "parity/qc/w0_p2_ghflow_gate/%s" % os.path.basename(g)
    shutil.copyfile(g, os.path.join(ROOT, rel))
    rels.append(rel)
    valid += gj["mutants_tried"] - gj.get("compile_failed", 0)
    killed += gj["killed"]
    survived += gj["survived"]
rate = killed / float(killed + survived)
manifest = {"batch_id": a.batch_id, "branch": a.branch,
            "scope_note": "These %d credits cover the Dino Flow components for Maths operators (absolute value, roots, truncation, integer division and modulus, the boolean gates, maximum and minimum), trigonometric and angle-conversion components, the golden ratio multiple, the list components Cull Index, Cull Pattern, Dispatch, Replace Items, Insert Items and Sort List, and Vector Amplitude, evaluated on the table's items with the palette defaults of a node created in a graph, pinned by closed-form Python tables and list models written independently in Python; none claims equality with the reference application's components, the matching of lists and trees by the graph solver, or behaviour in larger graphs, which stay in the open remainder rows." % len(rows),
            "rows": []}
SRC = {"R2": "dino8-app/src/flow/FlowNodesRows2.cpp", "CO": "dino8-app/src/flow/FlowNodesCore.cpp", "FG": "dino8-app/src/flow/FlowGraph.cpp", "FD": "dino8-app/src/flow/FlowData.cpp"}
LINES = {k: open(os.path.join(ROOT, v), encoding="utf-8").read().split("\n") for k, v in SRC.items()}


def unary_range(src, name):
    for n, ln in enumerate(src, 1):
        if ln.startswith('  AddUnary("%s",' % name):
            for m in range(n, len(src) + 1):
                if src[m - 1].rstrip().endswith("});"):
                    return [n, m]
    raise SystemExit("no AddUnary " + name)


def block_range(src, name):
    for n, ln in enumerate(src, 1):
        if ('d.name = "%s";' % name) in ln:
            for m in range(n, len(src) + 1):
                if src[m - 1] == "  }":
                    return [n - 1, m]
    raise SystemExit("no block " + name)


def node_range(name):
    src = LINES["R2"]
    key = "R2"
    if name in ("Sort List", "Cull Pattern"):
        return "CO", block_range(LINES["CO"], name)
    if name.startswith("Gate "):
        s = next(n for n, ln in enumerate(src, 1) if ln.startswith("  struct Gate"))
        e = next(n for n, ln in enumerate(src, 1) if n > s and ln == "  }")
        return key, [s, e]
    if any(ln.startswith('  AddUnary("%s",' % name) for ln in src):
        return key, unary_range(src, name)
    return key, block_range(src, name)


def helper_ranges():
    src = LINES["R2"]

    def fn(prefix):
        n = next(i for i, ln in enumerate(src, 1) if ln.startswith(prefix))
        if src[n - 1].rstrip().endswith("}") and src[n - 1].count("{") == src[n - 1].count("}"):
            return [n, n]
        e = next(i for i in range(n + 1, len(src) + 1) if src[i - 1] == "}")
        return [n, e]
    return {"In": fn("PortDef In("), "Out": fn("PortDef Out("), "AddUnary": fn("void AddUnary("), "Resolve": fn("long long Resolve("), "Matched": fn("const Value& Matched(")}


ENGINE = {"FlowGraph.cpp": {"EvalContext::Out and OutList (without the list flag lines 30-31)": [[24, 29], [32, 33]], "Registry::Add and Registry::Find": [[42, 49]],
                            "Graph::Add (without the id, type name and position lines 68, 69, 71)": [[64, 67], [70, 70], [72, 77]]},
          "FlowData.cpp": {"Value::AsNumber (numeric kinds) and Value::AsBool (numeric part)": [[127, 129], [137, 139], [141, 141], [148, 152]]},
          "FlowData.h": {"Value factories Number, Integer, Boolean and Vector (the kind of every output)": [[67, 69], [72, 72]]},
          "FlowGraph.h": {"EvalContext::In, List, Num, Int, Bool and Vec": [[59, 60], [62, 62], [70, 76], [79, 79]]}}
H = helper_ranges()
lines = []
for r in rows:
    cm = {}
    for n in r["nodes"]:
        k, rg = node_range(n)
        cm.setdefault(SRC[k], {})[n] = [rg]
    cm.setdefault(SRC["R2"], {}).update({"helper " + k: [v] for k, v in H.items()})
    if any(n in ("Sort List", "Cull Pattern") for n in r["nodes"]):
        cm.setdefault(SRC["CO"], {})["helper In and Out"] = [[16, 22]]
    for f, d in ENGINE.items():
        cm["dino8-app/src/flow/" + f] = {k: v for k, v in d.items()}
    manifest["rows"].append({"id": r["id"], "tests": [r["test"]], "clauses": r["clauses"], "gate_files": rels, "own_mutants": 0, "own_killed": 0, "split_rows": [r["split_id"]], "claim_map": cm})
    lines.append(json.dumps({"row": r["id"], "tests": [r["test"]], "files": sorted(cm), "gate_files": rels, "gate_kill_rate": round(rate, 4), "gate_mutants": valid,
                             "gate_group": "ghflow_family", "gate_scope": a.scope, "survivors_justified": a.justify, "own_mutants": 0, "own_killed": 0}))
json.dump(manifest, open(os.path.join(ROOT, "tools", "xo", "batch_ghflow.json"), "w"), indent=1)
open(os.path.join(ROOT, "parity", "qc", "w0_p2_ghflow_mutants.jsonl"), "w").write("\n".join(lines) + "\n")
print("rows %d, gate valid %d, killed %d, rate %.4f" % (len(rows), valid, killed, rate))
