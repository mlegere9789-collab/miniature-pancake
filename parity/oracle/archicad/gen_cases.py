#!/usr/bin/env python3
"""Deterministic generator of the Archicad oracle case corpus (cases.jsonl).

Cases are authored here from our own closed forms and parameter sweeps; nothing comes from Archicad templates, libraries or samples.
A case is language-neutral. Lengths are metres, angles degrees. Record:
  {"id": "ARC-<FAMILY>-<nnnn>", "op": "<operation>", "args": {...}, "family": "...", "measure": [...]}
NOTE: the official JSON command interface of Archicad 29 has no element-creation commands (see parity/oracle/REPORT-2026-12-30-sketchup-archicad.md),
so these cases cannot be executed through it. They are kept for the add-on route (recorded as an Unknown) and for Dino 8's own runner.
Usage: python gen_cases.py [-o cases.jsonl]
"""
import argparse, itertools, json, math

OUT = []
_c = {}


def add(prefix, op, args, family, measure):
    n = _c[prefix] = _c.get(prefix, 0) + 1
    OUT.append({"id": f"ARC-{prefix}-{n:04d}", "op": op, "args": args, "family": family, "measure": measure})


def ngon(n, r):
    return [[round(r * math.cos(2 * math.pi * i / n), 9), round(r * math.sin(2 * math.pi * i / n), 9)] for i in range(n)]


def rect(w, h):
    return [[0, 0], [w, 0], [w, h], [0, h]]


def lshape(a, b, t):
    return [[0, 0], [a, 0], [a, t], [t, t], [t, b], [0, b]]


def gen():
    F = "walls"
    # Length sweep of a straight wall drawn with the tool defaults (a composite wall of two skins, default storey height).
    # These are the cases measured on 2026-12-30 by drawing in the Archicad window and reading built-in quantities over JSON.
    for L in (0.1, 0.5, 1.0, 2.5, 3.0, 4.0, 7.3, 12.5, 20.0):
        add("WLEN", "wall_default", {"length": L}, F,
            ["length", "inside_skin_volume", "outside_skin_volume", "net_inside_area", "height", "end_thickness", "count"])
    # 4 m walls whose height was changed through the tool's top offset; the heights listed are the ones Archicad measured on the drawn walls.
    for ln, hgt in ((4.0, 2.4), (4.0, 5.5), (5.0, 0.1)):
        add("WHGT", "wall_height_default", {"length": ln, "height": hgt}, F,
            ["length", "inside_skin_volume", "outside_skin_volume", "net_inside_area", "height", "end_thickness", "count"])
    # A closed 5 x 4 m room drawn with the rectangular wall method (four walls, wall corner clean-up applied), and a zone placed inside it.
    # wN_* = the N-th wall in drawing order (clockwise from the first corner).
    room_m = [f"w{i}_{k}" for i in (1, 2, 3, 4) for k in ("length", "inside_skin_volume", "outside_skin_volume", "net_inside_area")] + ["count"]
    add("ROOM", "wall_room_rect", {"w": 5.0, "h": 4.0}, "wall_junctions_solid_ops", room_m)
    add("ZROOM", "zone_in_room_rect", {"w": 5.0, "h": 4.0}, "zones",
        ["area", "area_net", "perimeter", "perimeter_net", "walls_perimeter", "walls_area", "floor_thickness", "volume_net", "count"])
    # A column placed with the tool defaults (identical copies measure the same: one record).
    add("COLD", "column_default", {}, "beams_columns",
        ["width", "depth", "volume_gross", "side_area", "top_area", "perimeter_base", "height_max", "height_min", "count"])
    # Rectangular slabs drawn with the tool defaults (composite slab, 0.3 m thick), and beams with the default cross-section.
    for w, h in ((4.0, 3.0), (2.0, 3.0), (5.0, 2.0), (1.0, 1.0), (0.5, 0.5)):
        add("SLABR", "slab_rect_default", {"w": w, "h": h}, "slabs",
            ["area_top", "area_bottom", "edge_area", "holes_area", "thickness", "volume_gross", "volume_net", "perimeter", "top_elev", "bottom_elev", "count"])
    for L in (0.5, 1.0, 2.0, 6.0, 12.0):
        add("BEAMD", "beam_default", {"length": L}, "beams_columns",
            ["length", "side_area_left", "side_area_right", "end_area", "volume_gross", "volume_net", "height", "width", "count"])
    M = ["area_gross", "volume", "length", "count"]
    for L, T, H in itertools.product((1.0, 4.0, 12.5), (0.1, 0.3, 0.5), (2.4, 3.0, 6.0)):
        add("WALL", "wall", {"length": L, "thickness": T, "height": H}, F, M)
    for ang in (15, 45, 90, 135, 180, 270):
        add("WALL", "wall_arc", {"radius": 5.0, "sweep_deg": ang, "thickness": 0.3, "height": 3.0}, F, M)
    for inc in (-20.0, -5.0, 5.0, 20.0):
        add("WALL", "wall_trapezoid", {"length": 6.0, "thickness": 0.3, "height_start": 3.0, "height_end": 3.0 + inc / 10, "slant_deg": inc}, F, M)
    for w, h in ((0.9, 2.1), (1.2, 1.2), (0.01, 0.01), (6.0, 2.9), (6.0, 3.0), (6.1, 3.0)):  # opening in a 6 x 3 wall: boundary and oversize cases
        add("WALL", "wall_with_opening", {"length": 6.0, "thickness": 0.3, "height": 3.0, "open_w": w, "open_h": h, "sill": 0.0}, F, M)
    F = "slabs"
    M = ["area", "perimeter", "volume", "count"]
    for n in range(3, 13):
        for T in (0.2, 0.4):
            add("SLAB", "slab", {"poly": ngon(n, 4.0), "thickness": T}, F, M)
    for w, h in ((3, 3), (10, 2), (0.5, 40)):
        add("SLAB", "slab", {"poly": rect(w, h), "thickness": 0.25}, F, M)
    for hs in (0.5, 1.0, 2.0, 3.99, 4.0, 4.01):
        add("SLAB", "slab_hole", {"poly": rect(8, 8), "hole": [[2, 2], [2 + hs, 2], [2 + hs, 2 + hs], [2, 2 + hs]], "thickness": 0.25}, F, M)
    for t in (0.1, 0.5, 1.0):
        add("SLAB", "slab", {"poly": lshape(8, 6, 2), "thickness": t}, F, M)
    F = "roofs"
    M = ["area", "volume", "ridge_height", "count"]
    for pitch in (0, 5, 15, 30, 45, 60, 80):
        for span in (4.0, 10.0):
            add("ROOF", "roof_gable", {"span": span, "length": 8.0, "pitch_deg": pitch, "thickness": 0.2}, F, M)
    for pitch in (10, 30, 45):
        add("ROOF", "roof_pyramid", {"base": 6.0, "pitch_deg": pitch, "thickness": 0.2}, F, M)
        add("ROOF", "roof_shed", {"span": 5.0, "length": 7.0, "pitch_deg": pitch, "thickness": 0.2}, F, M)
    F = "shells"
    M = ["area", "volume", "count"]
    for r in (2.0, 5.0):
        for ang in (90, 180, 360):
            add("SHELL", "shell_revolved", {"radius": r, "sweep_deg": ang, "thickness": 0.15}, F, M)
    for h in (1.0, 3.0):
        for n in (3, 4, 8):
            add("SHELL", "shell_extruded", {"poly": ngon(n, 2.0), "height": h, "thickness": 0.1}, F, M)
    F = "morphs"
    M = ["volume", "surface_area", "faces", "edges", "count"]
    for dx, dy, dz in itertools.product((1.0, 3.5), (1.0, 2.0), (0.5, 4.0)):
        add("MORPH", "morph_box", {"dims": [dx, dy, dz]}, F, M)
    for n in (3, 5, 8, 16, 32):
        for h in (1.0, 5.0):
            add("MORPH", "morph_prism", {"poly": ngon(n, 1.5), "height": h}, F, M)
    for r in (0.5, 2.0):
        for seg in (8, 16):
            add("MORPH", "morph_sphere", {"radius": r, "segments": seg}, F, M)
    F = "wall_junctions_solid_ops"
    M = ["volume", "area_gross", "count"]
    for ang in (30, 45, 60, 90, 120, 150, 180):
        add("JUNC", "wall_corner", {"angle_deg": ang, "thickness_a": 0.3, "thickness_b": 0.3, "length": 4.0, "height": 3.0}, F, M)
    for ta, tb in ((0.3, 0.2), (0.3, 0.5), (0.1, 0.4)):
        add("JUNC", "wall_t", {"thickness_a": ta, "thickness_b": tb, "length": 4.0, "height": 3.0}, F, M)
        add("JUNC", "wall_cross", {"thickness_a": ta, "thickness_b": tb, "length": 4.0, "height": 3.0}, F, M)
    for op in ("add", "subtract", "intersect", "subtract_with_upwards_extrusion"):
        for off in (0.0, 0.5, 1.0, 2.0, 3.0):
            add("SOLIDOP", "solid_element_op", {"op": op, "target": {"kind": "wall", "length": 4.0, "thickness": 0.3, "height": 3.0},
                                                "operator": {"kind": "morph_box", "dims": [1, 1, 1], "move": [off, 0, 0.5]}}, F, M)
    F = "composites_materials"
    M = ["volume", "area_gross", "layer_volumes", "count"]
    for layers in ([0.1], [0.1, 0.2], [0.05, 0.15, 0.05], [0.1, 0.1, 0.1, 0.1], [0.01, 0.3, 0.01], [0.002, 0.2]):
        for H in (3.0,):
            add("COMP", "wall_composite", {"layers": layers, "length": 5.0, "height": H}, F, M)
    for layers in ([0.1, 0.2], [0.05, 0.15, 0.05]):
        for pitch in (0, 20, 45):
            add("COMP", "slab_composite", {"layers": layers, "poly": rect(4, 4), "tilt_deg": pitch}, F, M)
            add("COMP", "roof_composite", {"layers": layers, "span": 5.0, "length": 6.0, "pitch_deg": pitch}, F, M)
    for layers in ([0.1, 0.2], [0.05, 0.15, 0.05]):
        for skin in ("core_inside", "core_outside", "core_centre"):
            add("COMP", "wall_composite_reference", {"layers": layers, "length": 5.0, "height": 3.0, "reference_line": skin}, F, M)
    F = "zones"
    M = ["area", "perimeter", "volume", "count"]
    for n in range(3, 13):
        add("ZONE", "zone_poly", {"poly": ngon(n, 3.0), "height": 2.8}, F, M)
    for w, h in ((2, 3), (10, 10), (0.5, 20)):
        add("ZONE", "zone_poly", {"poly": rect(w, h), "height": 2.8}, F, M)
    for t in (0.1, 0.2, 0.3, 0.5):  # room bounded by four walls: net area depends on reference lines
        add("ZONE", "zone_by_walls", {"inner_w": 5.0, "inner_h": 4.0, "thickness": t, "height": 2.8}, F, M)
    for ho in (0.0, 0.5, 1.0, 2.0):
        add("ZONE", "zone_with_hole", {"poly": rect(8, 8), "hole": rect(2, 2), "height": 2.8, "hole_offset": ho}, F, M)
    F = "beams_columns"
    M = ["volume", "profile_area", "length", "count"]
    for w, d in itertools.product((0.2, 0.3, 0.5), (0.3, 0.6)):
        for L in (2.0, 6.0):
            add("BEAM", "beam_rect", {"width": w, "depth": d, "length": L}, F, M)
    for r in (0.1, 0.25, 0.5):
        add("BEAM", "column_round", {"radius": r, "height": 3.0}, F, M)
        add("BEAM", "beam_round", {"radius": r, "length": 4.0}, F, M)
    for w, d in ((0.2, 0.2), (0.4, 0.4), (0.3, 0.6)):
        for tilt in (0, 5, 30):
            add("BEAM", "column_rect_slanted", {"width": w, "depth": d, "height": 3.0, "tilt_deg": tilt}, F, M)
    for fl in (0.01, 0.02):
        add("BEAM", "beam_ibeam_profile", {"flange_w": 0.2, "web_t": fl, "depth": 0.4, "flange_t": fl, "length": 5.0}, F, M)
    F = "stairs_curtain_walls"
    M = ["treads", "risers", "panels", "frames", "count"]
    for rise in (2.8, 3.0, 3.3):
        for going in (0.25, 0.28, 0.3):
            add("STAIR", "stair_straight", {"total_rise": rise, "going": going, "width": 1.2}, F, M)
    for w, h in ((3.0, 2.0), (6.0, 3.0)):
        for gw, gh in ((1.0, 1.0), (1.5, 1.2), (2.0, 3.0)):
            add("STAIR", "curtain_wall", {"length": w, "height": h, "panel_w": gw, "panel_h": gh}, F, M)
    F = "object_parameters"
    M = ["value", "ok"]
    for name, vals in (("width", (0.5, 1.0, 2.0, -1.0, 0.0)), ("height", (0.5, 2.1, 100.0)), ("angle", (-720.0, -90.0, 0.0, 90.0, 360.0, 361.0))):
        for v in vals:
            add("OBJ", "param_roundtrip", {"param": name, "value": v}, F, M)
    for name in ("A", "B", "ZZYZX"):
        add("OBJ", "param_range", {"param": name}, F, M)
    F = "working_units"
    M = ["rounded", "inches", "parsed"]
    for v in (0.0004, 0.0005, 0.001, 0.0015, 1.2345, 99.9995):
        for prec in (0, 1, 2, 3, 4):
            for unit in ("m", "mm", "cm", "ft", "in"):
                add("UNIT", "format_length", {"value_m": v, "precision": prec, "unit": unit}, F, M)
    F = "classification_properties"
    M = ["value", "count", "ok"]
    for t in ("string", "integer", "number", "boolean"):
        for n in (0, 1, 10):
            add("PROP", "property_roundtrip", {"type": t, "n_elements": n}, F, M)
    for sys_ in ("A", "B"):
        for depth in (1, 2, 3):
            add("PROP", "classification_assign", {"system": sys_, "depth": depth}, F, M)
    F = "ifc_export"
    M = ["ifc_wall", "ifc_slab", "ifc_roof", "ifc_space", "ifc_column", "ifc_beam", "qto_area", "qto_volume"]
    for kind in ("wall", "slab", "roof", "zone", "column", "beam", "morph"):
        for n in (1, 3, 10):
            add("IFC", "ifc_export_counts", {"kind": kind, "n": n, "view": "design_transfer"}, F, M)
    for kind in ("wall", "slab"):
        for view in ("reference", "coordination"):
            add("IFC", "ifc_export_counts", {"kind": kind, "n": 2, "view": view}, F, M)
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
    print(f"{len(cases)} cases -> {a.out}")
    for k, v in fam.items():
        print(f"  {k}: {v}")


if __name__ == "__main__":
    main()

