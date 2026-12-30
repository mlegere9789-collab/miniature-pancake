"""Single source of truth for the Archicad cases that are observed by driving the window (observe_archicad.py) and listed in cases.jsonl (gen_cases.py).
Every case is defined by lengths (m) and angles (degrees, counter-clockwise from +x) only, so an implementer can rebuild the same input.
A wall chain is a list of [length, angle] segments drawn end to end from a start point; "closed" chains end on their start point.
"""
import math

_n = {}


def _add(out, prefix, op, args, family, measure):
    k = _n[prefix] = _n.get(prefix, 0) + 1
    out.append({"id": f"ARC-{prefix}-{k:04d}", "op": op, "args": args, "family": family, "measure": measure})


WALL_MEASURE = ["length", "inside_skin_volume", "outside_skin_volume", "net_inside_area", "height", "end_thickness", "count"]


def rect_cw(w, h):
    return [[w, 0], [h, -90], [w, 180], [h, 90]]


def rect_ccw(w, h):
    return [[w, 0], [h, 90], [w, 180], [h, -90]]


def observed_cases():
    out = []
    _n.clear()
    # isolated walls by length (cell width 1 unless long)
    for L in (0.1, 0.5, 1.0, 2.5, 3.0, 4.0, 7.3, 12.5, 20.0):
        _add(out, "WLEN", "wall_default", {"length": L}, "walls", WALL_MEASURE)
    # open two-wall corners: first wall 4 m along +x, second 3 m turned by the given absolute angle
    for ang in (30, 60, 90, 120, 150, 180):
        _add(out, "CORN", "wall_chain", {"segs": [[4.0, 0], [3.0, ang]], "closed": False}, "wall_junctions_solid_ops", None)
    # closed rooms
    rooms = [
        ("rect 5x4 clockwise", rect_cw(5, 4)), ("rect 5x4 counter-clockwise", rect_ccw(5, 4)), ("square 3x3 clockwise", rect_cw(3, 3)),
        ("rect 6x2 clockwise", rect_cw(6, 2)), ("rect 2x6 clockwise", rect_cw(2, 6)),
        ("triangle side 4 counter-clockwise", [[4, 0], [4, 120], [4, 240]]),
        ("parallelogram 5 and 3 at 60 degrees", [[5, 0], [3, 60], [5, 180], [3, 240]]),
        ("L shape 6x5 arm 2", [[6, 0], [2, 90], [4, 180], [3, 90], [2, 180], [5, 270]]),
    ]
    for label, segs in rooms:
        _add(out, "ROOM", "wall_chain", {"segs": segs, "closed": True, "label": label, "zone": True}, "wall_junctions_solid_ops", None)
    # rectangular slabs
    for w, h in ((4.0, 3.0), (2.0, 3.0), (5.0, 2.0), (1.0, 1.0), (0.5, 0.5), (6.0, 6.0), (3.0, 0.4)):
        _add(out, "SLABR", "slab_rect_default", {"w": w, "h": h}, "slabs", None)
    # beams
    for L in (0.5, 1.0, 2.0, 6.0, 12.0):
        _add(out, "BEAMD", "beam_default", {"length": L}, "beams_columns", None)
    _add(out, "COLD", "column_default", {}, "beams_columns", None)
    return out


def cell_width(case):
    if case["op"] == "wall_default":
        L = case["args"]["length"]
        return 1 if L <= 7.5 else (2 if L <= 13 else 3)
    if case["op"] == "beam_default":
        return 2 if case["args"]["length"] > 7 else 1
    return 1
