#!/usr/bin/env python3
"""Deterministic generator of the AutoCAD oracle case corpus (cases.jsonl). Own closed forms and sweeps only.
Record: {"id": "ACD-<FAMILY>-<nnnn>", "op": ..., "args": {...}, "family": ..., "measure": [...]}   Drawing units are unitless numbers (the runner sets no units).
STATUS: written 2026-12-30; AutoCAD is not installed on the Observer machine, so neither this corpus nor the runner has been executed.
"""
import argparse, itertools, json, math

OUT, _n = [], {}


def add(p, op, args, fam, measure):
    k = _n[p] = _n.get(p, 0) + 1
    OUT.append({"id": f"ACD-{p}-{k:04d}", "op": op, "args": args, "family": fam, "measure": measure})


def gen():
    F = "entities_2d"
    for r in (0.001, 0.5, 1.0, 10.0, 1234.5, 1e6):
        add("CIRC", "circle", {"r": r}, F, ["length", "area", "ext"])
    for r, a0, a1 in itertools.product((1.0, 25.0), (0, 45, 90), (30, 180, 270, 359.999)):
        if a1 > a0:
            add("ARC", "arc", {"r": r, "a0": a0, "a1": a1}, F, ["length", "ext"])
    for a, b in ((2, 1), (10, 1), (10, 9.999), (5, 0.01)):
        add("ELL", "ellipse", {"a": a, "b": b}, F, ["length", "area", "ext"])
    for bulge in (0.0, 0.1, 0.5, 1.0, -1.0, 2.0, 100.0):
        add("PLB", "polyline_bulge", {"pts": [[0, 0], [4, 0], [4, 3], [0, 3]], "bulge_first": bulge, "closed": True}, F, ["length", "area", "ext"])
    for n in range(3, 13):
        add("PLG", "polyline_poly", {"n": n, "r": 5.0}, F, ["length", "area", "ext"])
    F = "curve_ops"
    for d in (-2.0, -0.4, -0.1, 0.1, 0.5, 1.0, 5.0):
        add("OFS", "offset_polyline", {"pts": [[0, 0], [4, 0], [4, 3], [0, 3]], "closed": True, "d": d}, F, ["verts", "area", "length", "refused"])
        add("OFS", "offset_polyline", {"pts": [[0, 0], [6, 0], [6, 2], [2, 2], [2, 5], [0, 5]], "closed": True, "d": d}, F, ["verts", "area", "length", "refused"])
    F = "regions"
    for off in (0.0, 1.0, 2.0, 3.999, 4.0, 4.001):
        for op in ("union", "subtract", "intersect"):
            add("REG", "region_boolean", {"op": op, "a": [[0, 0], [4, 0], [4, 4], [0, 4]], "b_offset": [off, off / 2], "b": [[0, 0], [4, 0], [4, 4], [0, 4]]}, F, ["area", "regions", "refused"])
    F = "solids_3d"
    M = ["volume", "cx", "cy", "cz", "ixx", "iyy", "izz", "faces", "edges"]
    for dx, dy, dz in itertools.product((1, 4), (1, 3), (1, 7.25)):
        add("BOX", "solid_box", {"dx": dx, "dy": dy, "dz": dz}, F, M)
    for r in (0.5, 1, 3.75, 10):
        add("SPH", "solid_sphere", {"r": r}, F, M)
    for r, h in itertools.product((0.5, 2, 5), (1, 3, 12)):
        add("CYL", "solid_cylinder", {"r": r, "h": h}, F, M)
        add("CON", "solid_cone", {"r": r, "h": h}, F, M)
    for R, r in ((5, 1), (5, 2), (10, 0.5), (3, 1.5)):
        add("TOR", "solid_torus", {"R": R, "r": r}, F, M)
    for op in ("union", "subtract", "intersect"):
        for off in (0.0, 0.5, 1.0, 1.5, 2.0, 3.0, 3.49, 3.5, 3.51):
            add("BOOL", "solid_boolean_box_sphere", {"op": op, "off": off}, F, M + ["refused"])
        for off in (0.0, 1.0, 2.0, 3.99, 4.0, 4.01):
            add("BOOL", "solid_boolean_box_box", {"op": op, "off": off}, F, M + ["refused"])
    F = "units"
    for v in (0.0, 1.0, 0.5, 12.0, 100.25, 1e-4, 1234.5678):
        for unit in ("inches", "feet", "mm", "cm", "m"):
            add("UNIT", "convert_length", {"value": v, "from": unit, "to": "mm"}, F, ["value"])
    return OUT


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("-o", "--out", default="cases.jsonl")
    a = ap.parse_args()
    cs = gen()
    assert len({c["id"] for c in cs}) == len(cs)
    with open(a.out, "w", encoding="utf-8", newline="\n") as f:
        for c in cs:
            f.write(json.dumps(c, sort_keys=True) + "\n")
    fam = {}
    for c in cs:
        fam[c["family"]] = fam.get(c["family"], 0) + 1
    print(len(cs), "cases", fam)
