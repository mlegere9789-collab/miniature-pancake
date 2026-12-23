#!/usr/bin/env python3
"""Appends the open remainder rows D8-REVIT-SPLITB-3401.. (one per narrowed row of this batch) to parity/register/revit/SPLIT.jsonl; idempotent."""
import json
import os

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
PATH = os.path.join(ROOT, "parity", "register", "revit", "SPLIT.jsonl")
REM = [
    ("0007", 3401, "roofs over non-convex footprints, roof forms made of anything other than planar facets, the facet area of each edge when an overhang is present (only the tiling of the outline is pinned), and sketching or picking the footprint"),
    ("0010", 3402, "the join cut order between roof and wall solids, walls with thickness or sloped walls, non-convex footprints, and the attach command and its detach behaviour"),
    ("0011", 3403, "edge flag mixtures on non-convex footprints, flagged edges with an overhang (facet areas), and picking edges and the slope-defining toggle in the interface"),
    ("0012", 3404, "ceilings with a slope-defining boundary line, ceilings that are not one plane, the layers and thickness of the ceiling type, and sketching the ceiling boundary in a plan"),
    ("0020", 3405, "openings through hosts that are not one plane, sketches made of true arcs or splines (only polygons are pinned), walls as hosts, openings through several layers, and picking the host face"),
    ("0021", 3406, "vertical cuts through hosts that are not one plane, curved sketches, shaft openings spanning several floors, and the opening edit interface"),
    ("0022", 3407, "how layers join at corners between walls of different stacks, curved walls, door openings in a bounding wall, which element bounds each room edge, and non-rectangular rooms with per-wall layer stacks"),
    ("0029", 3408, "non-convex footprints, curved boundaries, taking the offset layer from the wall type setting instead of a given distance, and joins where the offset lines of adjacent edges are parallel"),
]
rows = {}
order = []
text = open(PATH, encoding="utf-8", newline="").read()
lines = text.split("\n")
for ln in lines:
    if ln.strip():
        r = json.loads(ln)
        rows[r["id"]] = r
new = []
for suf, num, what in REM:
    parent = rows["D8-REVIT-SPLIT-" + suf]
    nid = "D8-REVIT-SPLITB-%d" % num
    if nid in rows:
        continue
    new.append({
        "id": nid, "program": parent["program"],
        "statement": "Everything in the statement of D8-REVIT-SPLIT-%s that its test does not pin: %s." % (suf, what),
        "source": parent["source"], "tier_now": "None", "target": parent["target"], "superiority": parent.get("superiority", "Same."),
        "acceptance": [{"test_id": "T-" + nid, "corpus": "to be set by the squad from the parent row statement and notes",
                        "tolerance": {"class": "BEHAVIOURAL", "threshold": "every clause named in the statement gets a test that fails when that behaviour is removed"}}],
        "budget_ref": None, "factory": parent["factory"], "domain": "SPLIT", "alias_of": None, "status": "open", "evidence": None,
        "notes": "SPLIT 2026-12-23 by P1 splitbim: parent D8-REVIT-SPLIT-%s is narrowed to the cases its table test pins; the remainder named here is open." % suf})
if new:
    while lines and not lines[-1].strip():
        lines.pop()
    lines += [json.dumps(r, ensure_ascii=False) for r in new]
    open(PATH, "w", encoding="utf-8", newline="").write("\n".join(lines) + "\n")
print("added %d rows" % len(new))
