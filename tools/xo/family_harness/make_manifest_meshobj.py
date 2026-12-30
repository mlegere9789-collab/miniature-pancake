#!/usr/bin/env python3
"""Builds tools/xo/batch_meshobj.json and parity/qc/w0_p2_meshobj_mutants.jsonl from meshobj_rows.json and the gate records in
parity/qc/w0_p2_meshobj_gate/ (the gate JSONs are the tool's output, never edited).  Run from anywhere; python3.9, standard library only."""
import json, os

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
G = "parity/qc/w0_p2_meshobj_gate/"
rows = json.load(open(os.path.join(ROOT, "tools/xo/family_harness/meshobj_rows.json"), encoding="utf-8"))
gates = {n: json.load(open(os.path.join(ROOT, G + n + ".json"), encoding="utf-8")) for n in ("stack_helpers", "slots_curves", "point_select", "soups", "hide_reveal")}
SRC = "dino8-kernel/src/meshobj_sq32.cpp"
OBJ = "dino8-kernel/src/objops_sq29.cpp"
GROUPS = [
    ("stack_helpers", SRC, "13-154", "shared helpers (CheckStack, CheckIndex, SwappedIndex, CheckCurves, CheckPointFlags, CopyCurve, Lerp, CheckSoup, Key) and StackAdd, StackRemove, StackMove, StackMoveToIndex, StackClear, StackSetActive", "every row (helpers)"),
    ("slots_curves", SRC, "156-342", "CheckSlots, SlotAdd, SlotRemove, SlotMove, SlotRemoveAll, CurvesToggleCyclic, CurvesDelete, CurvesDuplicate, CurvesReverse, CurvesSubdivide, CurvesClearTilt, CurvesSeparate, CurvesAddCircle", None),
    ("point_select", SRC, "345-398", "PointsSelectEnds, PointsSelectMore, PointsSelectLess", None),
    ("soups", SRC, "400-555", "EdgeList, SoupDelete, SoupExtrudeVertices, SelectionFlush, MarkEdges", None),
    ("hide_reveal", OBJ, "11-16,172-198", "Refuse, CheckSize, CheckVisibility, HideElements, RevealElements (existing code, now pinned for the mesh rows)", None)]
FUNC_GATE = {  # kernel function -> gate names that cover it
    "Stack": ["stack_helpers"], "Slot": ["stack_helpers", "slots_curves"], "CurvesAddCircle": ["stack_helpers", "slots_curves"],
    "Curves": ["stack_helpers", "slots_curves"], "Points": ["stack_helpers", "point_select"], "Soup": ["stack_helpers", "soups"], "Selection": ["stack_helpers", "soups"],
    "MarkEdges": ["soups"], "HideElements": ["hide_reveal"], "RevealElements": ["hide_reveal"]}
def gates_of(op):
    for k in ("CurvesAddCircle", "HideElements", "RevealElements", "MarkEdges", "Stack", "Slot", "Curves", "Points", "Soup", "Selection"):
        if op.startswith(k): return FUNC_GATE[k]
    raise SystemExit(op)
def own(op, names):
    tried = killed = 0
    for n in names:
        g = gates[n]
        for m in g["all_mutants"] if "all_mutants" in g else []:
            pass
        for s in g.get("kills", []):
            if ("::" + op + "(") in s.get("function", ""): tried += 1; killed += 1
        for s in g.get("survivors", []):
            if ("::" + op + "(") in s.get("function", ""): tried += 1
    return tried, killed
tot = sum(g["mutants_tried"] - g["compile_failed"] for g in gates.values()); kil = sum(g["killed"] for g in gates.values())
SURV = ["L86 Key: '<' to '<=' is equivalent: the two branches differ only when a == b, and then both return the pair (a, a); a soup never has a repeated corner (refused) and an edge item (a, a) is refused as 'no such edge' on either branch",
        "L110 StackRemove: '>' to '>=' is equivalent: the branch is the else of 'stack.active == index', so active == index cannot reach it and > and >= give the same result",
        "L145 StackClear: 'return Stack();' to 'return {};' is equivalent: both build the same value-initialised empty stack",
        "L519 SelectionFlush: '&&' to '||' in 'from == Edge && to == Face' is equivalent: the branches before it consume every pair that has from == Vertex or (Edge, Vertex), and equal kinds return early, so the only pairs that reach it are (Edge, Face), (Face, Vertex) and (Face, Edge); of these 'from == Edge || to == Face' is true exactly for (Edge, Face), as before"]
scope = ("src/meshobj_sq32.cpp lines 13-555 (every code line) and src/objops_sq29.cpp lines 11-16 and 172-198 (Refuse, CheckSize, CheckVisibility, HideElements, RevealElements), exhaustive: %d valid mutants over five ranges "
         "(the tool generated up to 30 per line, above every per-line count, with a maximum of 3000, above the candidate count, so nothing is sampled out), seed 21, at the branch tip (code and test commit fd91ba54), all 29 FamMeshObj tests" % tot)
batch_rows, jl = [], []
for r in rows:
    names = gates_of(r["op"])
    if r["op"].startswith("Points"): names = ["stack_helpers", "point_select"]
    gf = [G + n + ".json" for n in names]
    files = [OBJ] if r["op"] in ("HideElements", "RevealElements") else [SRC]
    t, k = own(r["op"], names)
    batch_rows.append({"id": r["id"], "tests": [r["test"]], "clauses": r["clauses"], "gate_files": gf, "own_mutants": t, "own_killed": k, "split_rows": [r["split_id"]]})
    jl.append({"row": r["id"], "tests": [r["test"]], "files": files, "gate_files": gf, "gate_kill_rate": round(kil / tot, 4), "gate_mutants": tot, "gate_group": "meshobj_family",
               "gate_scope": scope, "survivors_justified": SURV, "own_mutants": t, "own_killed": k})
batch = {"batch_id": "p2-meshobj", "branch": "w0-p2-meshobj",
         "scope_note": "These credits cover new kernel functions (src/meshobj_sq32.cpp) for ordered stacks with an active item (modifier add, remove, move, move to index, clear, set active), material slots with the face indices they renumber, hair-curve sets (cyclic toggle, delete, duplicate, switch direction, subdivide, clear tilt, separate, circle, select ends, more and less) and polygon-soup edits (delete, extrude vertices, selection-mode flush, seam and sharp marks), plus the existing Hide and Reveal functions of src/objops_sq29.cpp, pinned by closed-form tables from an independent Python oracle; none claims equality with Blender output data.",
         "claim_map": {"file": SRC, "note": "Claimed code: every code line of src/meshobj_sq32.cpp (lines 1-12 are includes and the namespace opener; 89, 155-156 and 556-557 hold only comments, blank lines or closing braces) lies in one of the four gated ranges, and the lines of src/objops_sq29.cpp named below. Each range was gated with every mutant the tool generates for it, seed 21, at the branch tip. Survivors (all equivalent, proofs in the mutants file): " + "; ".join(SURV),
                       "tests_run": "all 29 FamMeshObj tests against every range",
                       "groups": [{"gate": G + n + ".json", "file": f, "lines": ln, "what": w, **({"relied_on_by": rb} if rb else {}),
                                   "rows": [r["id"] for r in rows if n in gates_of(r["op"]) or (n == "point_select" and r["op"].startswith("Points"))]} for n, f, ln, w, rb in GROUPS]},
         "rows": batch_rows}
with open(os.path.join(ROOT, "tools/xo/batch_meshobj.json"), "w", encoding="utf-8", newline="\n") as f: f.write(json.dumps(batch, indent=1) + "\n")
with open(os.path.join(ROOT, "parity/qc/w0_p2_meshobj_mutants.jsonl"), "w", encoding="utf-8", newline="\n") as f:
    for d in jl: f.write(json.dumps(d) + "\n")
print("rows %d, valid mutants %d, killed %d, rate %.4f" % (len(rows), tot, kil, kil / tot))
