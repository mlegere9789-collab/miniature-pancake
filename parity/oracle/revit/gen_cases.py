#!/usr/bin/env python3
"""Deterministic generator of the Revit oracle case corpus (cases.jsonl).

Cases come from our own closed forms and sweeps; nothing from Autodesk templates, families or samples. Lengths are metres in the case
(the add-in converts to Revit's internal feet through the public unit utilities); the golden record stores internal units (feet, square feet,
cubic feet) because that is what the Dino 8 side must reproduce, plus the converted values where a conversion is the thing being tested.
Record: {"id": "REV-<FAMILY>-<nnnn>", "op": ..., "args": {...}, "family": ..., "measure": [...]}
"""
import argparse, itertools, json, math

OUT = []
_n = {}


def add(prefix, op, args, family, measure):
    k = _n[prefix] = _n.get(prefix, 0) + 1
    OUT.append({"id": f"REV-{prefix}-{k:04d}", "op": op, "args": args, "family": family, "measure": measure})


def ngon(n, r):
    return [[round(r * math.cos(2 * math.pi * i / n), 9), round(r * math.sin(2 * math.pi * i / n), 9)] for i in range(n)]


def rect(w, h):
    return [[0, 0], [w, 0], [w, h], [0, h]]


def lshape(a, b, t):
    return [[0, 0], [a, 0], [a, t], [t, t], [t, b], [0, b]]


def gen():
    # ---- units: public conversion utilities (pure numbers) ----
    F = "units"
    pairs = [("meters", "feet"), ("millimeters", "feet"), ("centimeters", "feet"), ("inches", "feet"), ("feet", "meters"), ("feet", "millimeters"),
             ("squareMeters", "squareFeet"), ("squareFeet", "squareMeters"), ("cubicMeters", "cubicFeet"), ("cubicFeet", "cubicMeters"),
             ("degrees", "radians"), ("radians", "degrees")]
    for a, b in pairs:
        for v in (0.0, 1.0, -1.0, 0.001, 2.5, 100.0, 12345.6789, 1e-6, 1e9):
            add("UNIT", "convert", {"from": a, "to": b, "value": v}, F, ["value"])
    for v in (0.0, 0.5, 1.0, 1.2345, 12.0, 100.25, 3.14159265, 1000.0, 0.0004):
        for acc in (0, 1, 2, 3, 4):
            add("FMT", "format_roundtrip", {"value_m": v, "accuracy": acc, "unit": "meters"}, F, ["roundtrip_ft", "str_len"])
    # ---- tolerances (public application properties) ----
    add("TOL", "read_tolerances", {}, "tolerances", ["short_curve_tol_ft", "vertex_tol_ft", "angle_tol_rad"])
    # ---- walls ----
    F = "walls"
    M = ["length_ft", "height_ft", "area_sqft", "volume_cuft", "faces", "edges", "solid_volume_cuft"]
    for L, H in itertools.product((0.1, 0.5, 1.0, 2.5, 4.0, 7.3, 12.5, 20.0), (1.0, 2.4, 3.0, 6.0)):
        add("WALL", "wall_straight", {"length_m": L, "height_m": H}, F, M)
    for ang in (15, 30, 45, 60, 90, 135):
        add("WALL", "wall_straight_angle", {"length_m": 4.0, "height_m": 3.0, "angle_deg": ang}, F, M)
    for R, sweep in ((3.0, 90), (3.0, 180), (3.0, 270), (10.0, 45), (0.5, 90)):
        add("WALL", "wall_arc", {"radius_m": R, "sweep_deg": sweep, "height_m": 3.0}, F, M)
    # ---- wall joins: closed rooms and open corners ----
    F = "wall_joins"
    M = ["walls", "area_sqft_total", "volume_cuft_total", "solid_volume_cuft_total", "faces_total"]
    for w, h in ((5, 4), (3, 3), (6, 2), (2, 6), (10, 10)):
        add("JOIN", "walls_room_rect", {"w_m": w, "h_m": h, "height_m": 3.0}, F, M)
    for ang in (30, 60, 90, 120, 150):
        add("JOIN", "walls_corner", {"a_m": 4.0, "b_m": 3.0, "angle_deg": ang, "height_m": 3.0}, F, M)
    add("JOIN", "walls_t_junction", {"a_m": 6.0, "b_m": 3.0, "height_m": 3.0}, F, M)
    add("JOIN", "walls_cross", {"a_m": 6.0, "b_m": 6.0, "height_m": 3.0}, F, M)
    # ---- floors ----
    F = "floors"
    M = ["area_sqft", "volume_cuft", "perimeter_ft", "faces", "edges"]
    for n in range(3, 13):
        add("FLR", "floor_poly", {"poly_m": ngon(n, 4.0)}, F, M)
    for w, h in ((3, 3), (10, 2), (0.5, 40), (6, 4)):
        add("FLR", "floor_poly", {"poly_m": rect(w, h)}, F, M)
    for t in (0.5, 1.0, 2.0):
        add("FLR", "floor_poly", {"poly_m": lshape(8, 6, t)}, F, M)
    # ---- rooms ----
    F = "rooms"
    M = ["area_sqft", "perimeter_ft", "volume_cuft", "count"]
    for w, h in ((5, 4), (3, 3), (6, 2), (10, 10)):
        add("ROOM", "room_in_walls", {"w_m": w, "h_m": h, "height_m": 3.0}, F, M)
    return OUT


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("-o", "--out", default="cases.jsonl")
    a = ap.parse_args()
    cases = gen()
    assert len({c["id"] for c in cases}) == len(cases)
    with open(a.out, "w", encoding="utf-8", newline="\n") as f:
        for c in cases:
            f.write(json.dumps(c, sort_keys=True) + "\n")
    fam = {}
    for c in cases:
        fam[c["family"]] = fam.get(c["family"], 0) + 1
    print(f"{len(cases)} cases -> {a.out}", fam)


if __name__ == "__main__":
    main()
