#!/usr/bin/env python3
"""Deterministic generator of the SketchUp oracle case corpus (cases.jsonl).

Every case is authored here from our own closed forms and parameter sweeps; nothing comes from SketchUp samples,
templates, Warehouse content, help text or extensions. A case is language-neutral: the Ruby runner (run_sketchup.rb)
and a future Dino 8 runner interpret the same record.

Record: {"id": "SKP-<FAMILY>-<nnnn>", "op": "<operation>", "args": {...}, "family": "...", "measure": [...]}
All lengths are inches (SketchUp's internal unit). Points are [x, y, z].
Usage: python gen_cases.py [-o cases.jsonl]
"""
import argparse, itertools, json, math

OUT = []
_counters = {}


def add(prefix, op, args, family, measure):
    n = _counters[prefix] = _counters.get(prefix, 0) + 1
    OUT.append({"id": f"SKP-{prefix}-{n:04d}", "op": op, "args": args, "family": family, "measure": measure})


def ngon(n, r, z=0.0, cx=0.0, cy=0.0, ccw=True):
    pts = [[cx + r * math.cos(2 * math.pi * i / n), cy + r * math.sin(2 * math.pi * i / n), z] for i in range(n)]
    return pts if ccw else pts[::-1]


def rect(x0, y0, w, h, z=0.0):
    return [[x0, y0, z], [x0 + w, y0, z], [x0 + w, y0 + h, z], [x0, y0 + h, z]]


def lshape(a, b, t):
    # L outline: a by b overall, arm thickness t (closed form area = a*b - (a-t)*(b-t))
    return [[0, 0, 0], [a, 0, 0], [a, t, 0], [t, t, 0], [t, b, 0], [0, b, 0]]


def plane_map(pts, plane):
    if plane == "xy":
        return pts
    if plane == "xz":
        return [[p[0], p[2], p[1]] for p in pts]
    return [[p[2], p[0], p[1]] for p in pts]  # yz


def r9(x):
    return round(x, 9)


def gen():
    # ---------------- face and edge creation ----------------
    F = "face_edge_creation"
    M = ["faces", "edges", "area", "faces_up"]
    for n in range(3, 13):
        for r in (0.5, 12.0, 1000.0):
            add("FACE", "face_poly", {"pts": ngon(n, r)}, F, M)
    for w, h in ((1, 1), (2, 3), (0.01, 5), (100, 0.25), (36, 24)):
        add("FACE", "face_poly", {"pts": rect(0, 0, w, h)}, F, M)
    for plane in ("xy", "xz", "yz"):
        for ccw in (True, False):
            add("FACE", "face_poly", {"pts": plane_map(ngon(5, 4.0, ccw=ccw), plane)}, F, M + ["normal"])
    for dz in (0.0, 1e-6, 1e-4, 1e-3, 1e-2, 0.1):  # non-planar quad: 4th point lifted
        pts = rect(0, 0, 4, 4)
        pts[3][2] = dz
        add("FACE", "face_poly", {"pts": pts}, F, M)
    add("FACE", "face_poly", {"pts": [[0, 0, 0], [1, 0, 0], [2, 0, 0]]}, F, M)            # collinear
    add("FACE", "face_poly", {"pts": [[0, 0, 0], [1, 0, 0], [1, 0, 0], [1, 1, 0]]}, F, M)   # duplicate point
    add("FACE", "face_poly", {"pts": [[0, 0, 0], [1, 0, 0]]}, F, M)                         # two points
    add("FACE", "face_poly", {"pts": rect(0, 0, 2, 2) + [[0, 0, 0]]}, F, M)                 # repeated closing point
    add("FACE", "face_poly", {"pts": [[0, 0, 0], [2, 2, 0], [2, 0, 0], [0, 2, 0]]}, F, M)   # bow-tie
    add("FACE", "face_poly", {"pts": lshape(6, 4, 1.5)}, F, M)
    for dx in (0.0, 0.5, 1.0, 1.5, 2.0, 2.001, 3.0):
        for dy in (0.0, 1.0):
            add("FACE", "face_multi", {"polys": [rect(0, 0, 2, 2), rect(dx, dy, 2, 2)]}, F, M)
    add("FACE", "face_multi", {"polys": [rect(0, 0, 2, 2), rect(2, 0, 2, 2)]}, F, M)         # shared edge: merge
    add("FACE", "face_multi", {"polys": [rect(0, 0, 4, 4), rect(1, 1, 2, 2)]}, F, M)         # nested: hole
    for k in (0.5, 1.0, 1.5, 1.999, 2.0, 2.001):
        add("FACE", "face_multi", {"polys": [rect(0, 0, 4, 4), rect(1, 1, k, k)]}, F, M)
    add("FACE", "face_multi", {"polys": [rect(0, 0, 4, 4), rect(2, 0, 2, 4), rect(0, 0, 2, 4)]}, F, M)
    add("FACE", "face_multi", {"polys": [rect(0, 0, 3, 3), rect(0, 0, 3, 3)]}, F, M)         # duplicate face
    add("FACE", "face_multi", {"polys": [rect(0, 0, 3, 3, 0), rect(0, 0, 3, 3, 0.001)]}, F, M)
    for x in (1.0, 2.0, 3.0, 4.0):  # crossing segments and loop closure
        add("EDGE", "lines", {"segs": [[[0, 0, 0], [4, 0, 0]], [[x, -1, 0], [x, 1, 0]]]}, F, ["edges", "faces", "faces_found"])
    for s in (1.0, 4.0, 10.0):
        add("EDGE", "lines", {"segs": [[[0, 0, 0], [s, 0, 0]], [[s, 0, 0], [s, s, 0]], [[s, s, 0], [0, s, 0]], [[0, s, 0], [0, 0, 0]]]},
            F, ["edges", "faces", "faces_found"])
    add("EDGE", "lines", {"segs": [[[0, 0, 0], [4, 0, 0]], [[1, 0, 0], [3, 0, 0]]]}, F, ["edges", "faces", "faces_found"])  # overlap collinear
    add("EDGE", "lines", {"segs": [[[0, 0, 0], [4, 0, 0]], [[4, 0, 0], [8, 0, 0]]]}, F, ["edges", "faces", "faces_found"])
    add("EDGE", "lines", {"segs": [[[0, 0, 0], [4, 0, 0]], [[0, 0, 0], [4, 0, 0]]]}, F, ["edges", "faces", "faces_found"])  # duplicate
    add("EDGE", "lines", {"segs": [[[0, 0, 0], [4, 4, 4]], [[0, 4, 0], [4, 0, 4]]]}, F, ["edges", "faces", "faces_found"])  # skew in 3D

    # ---------------- push/pull ----------------
    F = "pushpull"
    M = ["faces", "edges", "volume", "manifold"]
    for w, h in ((2, 2), (3, 5), (0.5, 40)):
        for d in (-3.0, -0.5, 0.0, 0.001, 0.5, 2.0, 10.0):
            add("PUSH", "pushpull", {"pts": rect(0, 0, w, h), "d": d}, F, M)
    for n in (3, 4, 5, 6, 8, 16):
        for d in (-1.0, 0.25, 1.0, 5.0, 100.0):
            add("PUSH", "pushpull", {"pts": ngon(n, 3.0), "d": d}, F, M)
    for d in (-1.0, 0.5, 2.0, 7.0):
        add("PUSH", "pushpull", {"pts": lshape(6, 4, 1.5), "d": d}, F, M)
    for d in (-1.0, 0.5, 3.0):
        add("PUSH", "pushpull", {"pts": rect(0, 0, 8, 8), "hole": rect(2, 2, 3, 3), "d": d}, F, M)

    # ---------------- follow me ----------------
    F = "followme"
    M = ["faces", "edges", "volume", "manifold", "created"]
    for pw, ph in ((1, 1), (2, 0.5), (0.25, 3)):
        add("FOLLOW", "followme", {"profile": [[0, 0, 0], [0, pw, 0], [0, pw, ph], [0, 0, ph]],
                                   "path": [[0, 0, 0], [10, 0, 0]]}, F, M)
        add("FOLLOW", "followme", {"profile": [[0, 0, 0], [0, pw, 0], [0, pw, ph], [0, 0, ph]],
                                   "path": [[0, 0, 0], [10, 0, 0], [10, 10, 0]]}, F, M)
        add("FOLLOW", "followme", {"profile": [[0, 0, 0], [0, pw, 0], [0, pw, ph], [0, 0, ph]],
                                   "path": [[0, 0, 0], [10, 0, 0], [10, 10, 0], [0, 10, 0]]}, F, M)
        add("FOLLOW", "followme", {"profile": [[0, 0, 0], [0, pw, 0], [0, pw, ph], [0, 0, ph]],
                                   "path": [[0, 0, 0], [10, 0, 0], [10, 0, 10]]}, F, M)
        add("FOLLOW", "followme", {"profile": [[0, 0, 0], [0, pw, 0], [0, pw, ph], [0, 0, ph]],
                                   "path": [[0, 0, 0], [10, 0, 0], [10, 10, 0], [0, 10, 0], [0, 0, 0]]}, F, M)
        for segs in (8, 24):
            add("FOLLOW", "followme_arc", {"profile": [[0, 0, 0], [0, pw, 0], [0, pw, ph], [0, 0, ph]],
                                           "radius": 20.0, "sweep_deg": 90.0, "segs": segs}, F, M)
    for ang in (30.0, 60.0, 120.0):
        add("FOLLOW", "followme_angle", {"profile": [[0, 0, 0], [0, 1, 0], [0, 1, 1], [0, 0, 1]], "len": 10.0, "turn_deg": ang}, F, M)
    add("FOLLOW", "followme_circle", {"radius": 6.0, "segs": 24, "profile_r": 1.0, "profile_segs": 12}, F, M)
    add("FOLLOW", "followme_circle", {"radius": 6.0, "segs": 12, "profile_r": 1.0, "profile_segs": 8}, F, M)
    add("FOLLOW", "followme_circle", {"radius": 1.0, "segs": 24, "profile_r": 1.0, "profile_segs": 12}, F, M)  # self-touching

    # ---------------- offset ----------------
    F = "offset"
    M = ["faces", "edges", "area", "area2", "created"]
    shapes = {"rect4x4": rect(0, 0, 4, 4), "rect10x2": rect(0, 0, 10, 2), "hex": ngon(6, 3.0), "tri": ngon(3, 4.0), "L": lshape(8, 6, 2)}
    for name, pts in shapes.items():
        for d in (-3.0, -1.0, -0.4, -0.1, 0.1, 0.5, 1.0, 2.0, 5.0):
            add("OFFS", "offset", {"pts": pts, "d": d, "shape": name}, F, M)
    for d in (-0.5, 0.5):
        add("OFFS", "offset", {"pts": rect(0, 0, 8, 8), "hole": rect(2, 2, 3, 3), "d": d, "shape": "holed"}, F, M)

    # ---------------- intersect faces ----------------
    F = "intersect_faces"
    M = ["faces", "edges"]
    for ax in ("x", "y", "z"):
        for off in (0.0, 0.5, 1.0, 1.999, 2.0, 2.001, 3.0, 4.0, 4.001):
            add("ISECT", "intersect_boxes", {"a": [4, 4, 4], "b": [4, 4, 4], "move": [off if ax == "x" else 1, off if ax == "y" else 1, off if ax == "z" else 1]}, F, M)
    add("ISECT", "intersect_boxes", {"a": [4, 4, 4], "b": [2, 2, 2], "move": [1, 1, 1]}, F, M)       # contained
    add("ISECT", "intersect_boxes", {"a": [4, 4, 4], "b": [4, 4, 4], "move": [0, 0, 0]}, F, M)       # coincident
    add("ISECT", "intersect_boxes", {"a": [4, 4, 4], "b": [1, 1, 8], "move": [1.5, 1.5, -2]}, F, M)  # passes through
    add("ISECT", "intersect_boxes", {"a": [4, 4, 4], "b": [4, 4, 4], "move": [4, 4, 4]}, F, M)       # corner touch
    add("ISECT", "intersect_boxes", {"a": [4, 4, 4], "b": [4, 4, 4], "move": [4, 4, 0]}, F, M)       # edge touch

    # ---------------- solid tools ----------------
    F = "solid_tools"
    M = ["result", "volume", "faces", "manifold", "groups", "vol_a", "vol_b", "solid_a", "solid_b"]
    ops = ["union", "subtract", "trim", "split", "intersect", "outer_shell"]
    for op in ops:
        for off in (0.0, 1.0, 2.0, 3.99, 4.0, 4.01, 6.0):
            add("SOLID", "solid_op", {"op": op, "a": {"kind": "box", "dims": [4, 4, 4]},
                                       "b": {"kind": "box", "dims": [4, 4, 4], "move": [off, off / 2, 0]}}, F, M)
    for op in ops:
        for off in (0.0, 1.0, 2.0, 3.0, 4.0):
            add("SOLID", "solid_op", {"op": op, "a": {"kind": "box", "dims": [4, 4, 4]},
                                       "b": {"kind": "cyl", "r": 1.5, "h": 6, "segs": 24, "move": [off, 2, -1]}}, F, M)
    for op in ops:  # contained, coincident-face, edge and corner touch
        for label, mv, dims in (("inside", [1, 1, 1], [2, 2, 2]), ("flush", [0, 0, 4], [4, 4, 2]),
                                ("edge", [4, 4, 0], [4, 4, 4]), ("corner", [4, 4, 4], [4, 4, 4])):
            add("SOLID", "solid_op", {"op": op, "a": {"kind": "box", "dims": [4, 4, 4]},
                                       "b": {"kind": "box", "dims": dims, "move": mv}, "label": label}, F, M)
    for op in ops:  # non-solid (open) operand: refusal behaviour
        add("SOLID", "solid_op", {"op": op, "a": {"kind": "box", "dims": [4, 4, 4], "open": True},
                                   "b": {"kind": "box", "dims": [4, 4, 4], "move": [2, 0, 0]}, "label": "open_a"}, F, M)
        add("SOLID", "solid_op", {"op": op, "a": {"kind": "box", "dims": [4, 4, 4]},
                                   "b": {"kind": "box", "dims": [4, 4, 4], "move": [2, 0, 0], "open": True}, "label": "open_b"}, F, M)
    for s in (0.01, 1000.0):  # scale extremes
        for op in ("union", "subtract", "intersect"):
            add("SOLID", "solid_op", {"op": op, "a": {"kind": "box", "dims": [4 * s, 4 * s, 4 * s]},
                                       "b": {"kind": "box", "dims": [4 * s, 4 * s, 4 * s], "move": [2 * s, 0, 0]}, "label": f"scale{s}"}, F, M)

    # ---------------- groups and components ----------------
    F = "groups_components"
    M = ["volume", "instances", "faces", "edges", "bbox"]
    for kind in ("group", "component"):
        for sc in (0.5, 1.0, 2.0, 10.0, -1.0):
            for rot in (0.0, 30.0, 90.0):
                add("GRP", "instance_transform", {"kind": kind, "dims": [2, 3, 4], "scale": sc, "rot_z": rot, "move": [5, 0, 0]}, F, M)
    for kind in ("group", "component"):
        for copies in (1, 2, 5, 20):
            for explode in (False, True):
                add("GRP", "instancing", {"kind": kind, "dims": [2, 2, 2], "copies": copies, "explode": explode}, F,
                    ["instances", "faces", "edges", "definitions"])
    for sx, sy, sz in ((1, 2, 3), (2, 2, 2), (0.1, 5, 1), (-1, 1, 1), (1, -1, -1)):
        add("GRP", "instance_transform_nonuniform", {"dims": [2, 3, 4], "scale": [sx, sy, sz]}, F, M)
    add("GRP", "nested", {"depth": 3, "dims": [1, 1, 1], "scale": 2.0}, F, ["volume", "instances", "faces", "edges"])
    add("GRP", "nested", {"depth": 5, "dims": [1, 1, 1], "scale": 0.5}, F, ["volume", "instances", "faces", "edges"])

    # ---------------- edge flags ----------------
    F = "edge_flags"
    M = ["edges", "soft", "smooth", "hidden", "visible", "faces"]
    for n in (4, 6, 8, 12, 24):
        for soft, smooth, hidden in itertools.product((False, True), repeat=3):
            add("FLAG", "edge_flags", {"n": n, "soft": soft, "smooth": smooth, "hidden": hidden}, F, M)

    # ---------------- camera and view ----------------
    F = "camera_view"
    M = ["dir", "up", "xaxis", "fov", "perspective", "height"]
    eyes = ([10, 0, 0], [0, -10, 5], [10, 10, 10], [0, 0, 10], [1, 2, 3])
    for eye in eyes:
        for fov in (20.0, 35.0, 60.0, 90.0, 120.0):
            add("CAM", "camera", {"eye": eye, "target": [0, 0, 0], "up": [0, 0, 1], "perspective": True, "fov": fov}, F, M)
        for h in (5.0, 100.0):
            add("CAM", "camera", {"eye": eye, "target": [0, 0, 0], "up": [0, 0, 1], "perspective": False, "height": h}, F, M)
    add("CAM", "camera", {"eye": [0, 0, 10], "target": [0, 0, 0], "up": [0, 0, 1], "perspective": True, "fov": 35.0}, F, M)  # up parallel to view
    add("CAM", "camera", {"eye": [3, 3, 3], "target": [3, 3, 3], "up": [0, 0, 1], "perspective": True, "fov": 35.0}, F, M)  # eye == target
    add("CAM", "camera", {"eye": [3, 3, 3], "target": [0, 0, 0], "up": [0, 0, 0], "perspective": True, "fov": 35.0}, F, M)  # zero up
    for fov in (0.5, 1.0, 179.0, 179.9):
        add("CAM", "camera", {"eye": [10, 0, 0], "target": [0, 0, 0], "up": [0, 0, 1], "perspective": True, "fov": fov}, F, M)
    for eye in ([10, 0, 0], [10, 10, 10]):
        for fov in (35.0, 60.0):
            add("VIEW", "view_pickray", {"eye": eye, "target": [0, 0, 0], "up": [0, 0, 1], "fov": fov}, F, ["pick_center_dot", "halfangle_x", "halfangle_y"])

    # ---------------- units ----------------
    F = "units"
    strings = ["1", "1.5", "-3", "0", "1e2", "1/2", "1 1/2", "3/4\"", "1'", "1'6", "1'6\"", "1' 6\"", "5'-3 1/2\"", "6\"", "12\"", "0.5'", "100mm",
               "2cm", "0.5m", "1m 20cm", "3ft", "2in", "1yd", "1.5 mm", "10 cm", "1,5", "1.000.5", "abc", "", " ", "1 + 2", "1'' ", "1'-", "+4", ".5",
               "5.", "1mm 1in", "1/0", "2 ft 3 in", "0.0001", "1e-3mm", "99999999", "-0"]
    for s in strings:
        for unit in (0, 1, 2, 3, 4):  # inches, feet, mm, cm, m
            add("UNIT", "parse_length", {"s": s, "unit": unit}, F, ["inches", "parsed"])
    for v in (0.1234, 12.0, 100.5, 1 / 3, 1000000.0):
        for unit in (0, 1, 2, 3, 4):
            for fmt in (0, 1, 2, 3):  # decimal, architectural, engineering, fractional
                add("UNIT", "format_roundtrip", {"v": r9(v), "unit": unit, "fmt": fmt}, F, ["roundtrip", "str_len"])

    # ---------------- import / export counts ----------------
    F = "import_export"
    M = ["obj_v", "obj_f", "stl_facets", "dxf_3dface", "dxf_line", "dxf_polyline", "dxf_total", "bytes_nonzero"]
    for n in (3, 4, 8, 24):
        for fmt in ("obj", "obj_tri", "stl_ascii", "stl_binary", "dxf"):
            add("EXPT", "export_counts", {"shape": "prism", "n": n, "h": 3.0, "r": 2.0, "fmt": fmt}, F, M)
    for fmt in ("obj", "obj_tri", "stl_ascii", "stl_binary", "dxf"):
        add("EXPT", "export_counts", {"shape": "box_with_hole", "n": 4, "h": 3.0, "r": 2.0, "fmt": fmt}, F, M)
        add("EXPT", "export_counts", {"shape": "open_box", "n": 4, "h": 3.0, "r": 2.0, "fmt": fmt}, F, M)
        add("EXPT", "export_counts", {"shape": "empty", "n": 0, "h": 0.0, "r": 0.0, "fmt": fmt}, F, M)

    # ---------------- tolerance sweeps ----------------
    F = "tolerance_sweeps"
    sizes = [1e-6, 1e-5, 1e-4, 5e-4, 9e-4, 1e-3, 1.1e-3, 2e-3, 1e-2, 0.1, 1.0, 100.0]
    for s in sizes:
        add("TOL", "tol_edge", {"s": s}, F, ["created", "edges"])
        add("TOL", "tol_face", {"s": s}, F, ["created", "faces", "edges"])
    for g in (1e-6, 1e-5, 1e-4, 5e-4, 1e-3, 2e-3, 1e-2, 0.1):
        add("TOL", "tol_gap", {"g": g}, F, ["edges", "vertices"])
        add("TOL", "tol_t_junction", {"h": g}, F, ["edges", "vertices"])
    for big in (1e3, 1e4, 1e5, 1e6):
        add("TOL", "tol_large", {"s": big}, F, ["created", "faces", "area"])
    for dz in (1e-7, 1e-6, 1e-5, 1e-4, 1e-3):
        add("TOL", "tol_nonplanar", {"dz": dz, "s": 10.0}, F, ["created", "faces", "edges"])
    return OUT


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("-o", "--out", default="cases.jsonl")
    a = ap.parse_args()
    cases = gen()
    ids = [c["id"] for c in cases]
    assert len(ids) == len(set(ids))
    with open(a.out, "w", encoding="utf-8", newline="\n") as f:
        for c in cases:
            f.write(json.dumps(c, sort_keys=True) + "\n")
    fam = {}
    for c in cases:
        fam[c["family"]] = fam.get(c["family"], 0) + 1
    print(f"{len(cases)} cases -> {a.out}")
    for k, v in fam.items():
        print(f"  {k}: {v}")


if __name__ == "__main__":
    main()
