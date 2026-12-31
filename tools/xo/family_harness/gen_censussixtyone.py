#!/usr/bin/env python3
"""Generator of the census61 family (Revit rows with a document-state effect: create, delete, move, copy, rotate, mirror, scale, array, align,
offset, clipboard, project placement) over the element document dino8/kernel/element_edit_census61.h.

SPEC TABLE (the declared behaviour, in the generator's own words; every expected value is computed by censussixtyone_model.py, a separately written
Python model that never reads the C++):
  * kinds: the table KINDS of the model: argument roles P point 'x,y,z', Q point list 'p;p;..', R real, L real above zero, N whole number in a range,
    T text of 1 to 40 characters without control characters, E id of an existing level. Numbers use digits, sign, point and exponent only and may not
    exceed 1e9 in size. The measure of a kind is closed form (length, area, volume or the number the kind is about).
  * edit commands act on selected element ids (duplicates ignored); a command builds its whole result first: if any rule fails it refuses with a
    message and the document, its ids and its undo list stay as they were; a command that leaves the document unchanged adds no undo step.
  * constrain keeps the largest-magnitude component of a vector (x before y before z on equal sizes) and zeroes the rest.
  * pinned elements refuse move, rotate, mirror, scale, align, frame change, offset in move mode and delete; copies are never pinned or grouped.
Script lines: '+op ...' must succeed, '-text|op ...' must be refused with a message containing text (empty text: any), tokens split by blanks, '~' stands
for a blank inside a token, '@empty' is the empty text, '@ctl' a text with a control character, '@long41' and '@long40' texts of 41 and 40 letters,
'none' the empty selection."""
import json
import os
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import censussixtyone_model as M  # noqa: E402

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
BASE_REF = "origin/claude/pdf-audit-i2bvwm"
SPLIT0 = 6830
PROG = "revit"


def q(s):
    out = ['"']
    for b in s.encode("utf-8"):
        ch = chr(b)
        if ch == "\\":
            out.append("\\\\")
        elif ch == '"':
            out.append('\\"')
        elif ch == "\n":
            out.append("\\n")
        elif b < 0x20 or b >= 0x7F:
            out.append("\\%03o" % b)
        else:
            out.append(ch)
    out.append('"')
    return "".join(out)


def tok(t):
    if t == "@empty":
        return ""
    if t == "@ctl":
        return "a\x01b"
    if t == "@long41":
        return "x" * 41
    if t == "@long40":
        return "y" * 40
    return t.replace("~", " ")


def ids_of(t):
    return [] if t == "none" else [int(x) for x in t.split(",")]


def vec_of(t):
    return tuple(float(x) for x in t.split(","))


def run_line(m, line):
    """executes one script line on the model; returns (expect_ok, substring)"""
    exp_ok = line[0] == "+"
    sub = ""
    body = line[1:]
    if not exp_ok:
        sub, body = body.split("|", 1)
    t = body.split(" ")
    op, a = t[0], t[1:]
    res = None
    saved = {k: __import__("copy").deepcopy(v) for k, v in m.__dict__.items()}
    ok = True
    try:
        if op == "create":
            res = m.create(a[0], [tok(x) for x in a[1:]])
        elif op == "move":
            res = m.move(ids_of(a[0]), vec_of(a[1]), a[2] == "1")
        elif op == "copy":
            res = m.copy_(ids_of(a[0]), vec_of(a[1]), int(a[2]), a[3] == "1")
        elif op == "rotate":
            res = m.rotate(ids_of(a[0]), vec_of(a[1]), vec_of(a[2]), float(a[3]), a[4] == "1")
        elif op == "mirror":
            res = m.mirror(ids_of(a[0]), vec_of(a[1]), vec_of(a[2]), a[3] == "1")
        elif op == "scale":
            res = m.scale(ids_of(a[0]), vec_of(a[1]), float(a[2]))
        elif op == "scalepick":
            res = m.scalepick(ids_of(a[0]), vec_of(a[1]), vec_of(a[2]), vec_of(a[3]))
        elif op == "frame":
            res = m.frame(ids_of(a[0]), *[vec_of(x) for x in a[1:7]])
        elif op == "align":
            res = m.align(ids_of(a[0]), int(a[1]), float(a[2]))
        elif op == "offset":
            res = m.offset(int(a[0]), float(a[1]), a[2] == "1")
        elif op == "offsetpick":
            res = m.offsetpick(int(a[0]), vec_of(a[1]), a[2] == "1")
        elif op == "array":
            res = m.array(ids_of(a[0]), int(a[1]), vec_of(a[2]), a[3] == "1", a[4] == "1")
        elif op == "delete":
            res = m.delete(ids_of(a[0]))
        elif op == "pin":
            res = m.setpin(ids_of(a[0]), True)
        elif op == "unpin":
            res = m.setpin(ids_of(a[0]), False)
        elif op == "group":
            res = m.group(ids_of(a[0]), tok(a[1]))
        elif op == "displace":
            res = m.displace(ids_of(a[0]), vec_of(a[1]))
        elif op == "clip":
            res = m.clipcopy(ids_of(a[0]))
        elif op == "paste":
            res = m.paste_same()
        elif op == "pastepick":
            res = m.paste_pick(vec_of(a[0]))
        elif op == "truenorth":
            res = m.truenorth(float(a[0]))
        elif op == "projnorth":
            res = m.projnorth(float(a[0]))
        elif op == "relocate":
            res = m.relocate(vec_of(a[0]))
        elif op == "basepoint":
            res = m.setbase(vec_of(a[0]))
        elif op == "pinbase":
            res = m.pinbase(a[0] == "1")
        elif op == "undo":
            res = m.do_undo()
        elif op == "redo":
            res = m.do_redo()
        elif op == "reload":
            res = m.reload()
        else:
            raise SystemExit("unknown op " + op)
    except M.Refuse:
        ok = False
        m.__dict__.clear()
        m.__dict__.update(saved)
    if ok != exp_ok:
        raise SystemExit("model disagrees with the intended outcome of: " + line)
    if not ok:
        return exp_ok, sub, None
    return exp_ok, sub, ([res] if isinstance(res, int) and op == "create" else (res if isinstance(res, list) else []))


def trace(script):
    m = M.Model()
    out = []
    for n, ln in enumerate(script):
        try:
            _, _, ids = run_line(m, ln)
        except SystemExit as ex:
            raise SystemExit("%s [step %d of %s ...]" % (ex, n, script[6:]))
        out.append((ln, m.state_text() + ("" if ids is None else "R|" + ",".join(str(x) for x in ids) + "\n")))
    return out


def kinds_table():
    return M.KINDS


# --------------------------------------------------------------------------------------------- create rows
FIXLEVELS = ["+create level 1.5", "+create level_named 4.5 L2", "+create point 9,9,9"]
CK = {
    # kind: (pre, [valid arg lists], [(invalid args, message text)])
    "level": ([], [["3.5"], ["-1000000000"], ["1000000000"], ["0"], ["+5."], [".5e1"], ["-0"]],
              [(["abc"], "'elevation'"), (["1e"], "'elevation'"), (["1-2"], "'elevation'"), (["1.2.3"], "'elevation'"), (["e5"], "'elevation'"), (["+"], "'elevation'"), (["-"], "'elevation'"), ([".", ], "'elevation'"), (["--1"], "'elevation'"), (["@empty"], "'elevation'"), (["1e400"], "'elevation'"), (["0x10"], "'elevation'"), (["1000000000.5"], "'elevation'"), (["nan"], "'elevation'"),
               (["-1000000001"], "'elevation'"), (["1", "2"], "expected 1")]),
    "level_named": (["+create level_named 0 A"], [["3.5", "L1"], ["1", "Level~two"], ["2", "@long40"]],
                    [(["1", "A"], "already used"), (["1", "@empty"], "'name'"), (["1", "@long41"], "'name'"), (["1", "@ctl"], "'name'"), (["x", "B"], "'elevation'"), (["1"], "expected 2")]),
    "grid_line": ([], [["0,0,0", "4,3,0"], ["1,1,1", "1,1,5"], ["0,0,0", "0,0,0.000000002"]],
                  [(["0,0,0", "0,0,0"], "must differ"), (["0,0,0", "0,0,1e-9"], "must differ"), (["1,2,3", "1,2,3.0000000005"], "must differ"), (["0,0", "1,1,1"], "'a'"), (["0,0,0", "1,1,1e10"], "'b'"), (["0,0,0,0", "1,1,1"], "'a'"), (["a,b,c", "1,1,1"], "'a'"), (["0,0,0", "1,,1"], "'b'"),
                   (["0,0,0", "0,0,0.0000000005"], "must differ")]),
    "grid_plan": ([], [["0,0,2", "3,4,2"], ["1,1,0", "1,1.5,0"], ["0,0,2", "3,4,2.0000000005"], ["0,0,0", "3,4,1e-9"]],
                  [(["0,0,2", "3,4,2.5"], "same height"), (["0,0,2", "0,0,2"], "must differ"), (["0,0,2", "x"], "'b'"), (["0,0,2", "3,4,2.000000002"], "same height")]),
    "wall_height": ([], [["0,0,0", "6,8,0", "3"], ["1,1,5", "1,4,5", "2.5"]],
                    [(["0,0,0", "6,8,0", "0"], "'height'"), (["0,0,0", "6,8,0", "-2"], "'height'"), (["0,0,0", "6,8,1", "3"], "level"), (["0,0,0", "0,0,0", "3"], "must differ"),
                     (["0,0,0", "6,8,0", "tall"], "'height'"), (["0,0,0", "6,8,0"], "expected 3")]),
    "wall_levels": (list(FIXLEVELS), [["0,0,0", "6,8,0", "1", "2"], ["0,0,5", "0,3,5", "1", "2"]],
                    [(["0,0,0", "6,8,0", "2", "1"], "higher"), (["0,0,0", "6,8,0", "1", "1"], "higher"), (["0,0,0", "6,8,0", "1", "9"], "'top'"), (["0,0,0", "6,8,0", "3", "2"], "existing level"),
                     (["0,0,0", "6,8,0", "0", "2"], "'base'"), (["0,0,0", "6,8,0", "x", "2"], "'base'"), (["0,0,0", "6,8,1", "1", "2"], "level"), (["0,0,0", "0,0,0", "1", "2"], "must differ")]),
    "floor_outline": ([], [["1,1,0;5,1,0;5,4,0;1,4,0", "0.2"], ["1,2,1;4,2,1;1,6,1", "0.1"], ["0,0,0;1,0,0;1,1e-9,0;0,1e-9,0", "1"], ["3,1,2;-2,4,2;0,-3,2;1,5,2", "0.5"]],
                      [(["0,0,0;4,0,0;8,0,0", "0.2"], "enclose"), (["0,0,0;1,0,0;1,9e-10,0;0,9e-10,0", "1"], "enclose"), (["0,0,0;4,0,0.0000000008;4,3,0.0000000016;0,3,0", "0.2"], "same height"), (["0,0,0;4,0,0", "0.2"], "at least 3"), (["0,0,0;4,0,0;4,3,1", "0.2"], "same height"), (["0,0,0;4,0,0;4,3,0", "0"], "'thickness'"),
                       (["0,0,0;4,0,0;4,x,0", "0.2"], "'outline'"), (["0,0,0;4,0,0;", "0.2"], "'outline'")]),
    "model_curve": ([], [["0,0,0", "1,2,2"], ["5,5,5", "5,5,6"]], [(["0,0,0", "0,0,0"], "must differ"), (["0,0,0", "1,2"], "'b'")]),
    "beam": ([], [["0,0,3", "5,0,3"], ["1,1,0", "1,3,0"]],
             [(["0,0,3", "5,0,4"], "same height"), (["0,0,3", "0,0,3"], "must differ"), (["0,0,3", "5,0"], "'b'")]),
    "brace": ([], [["0,0,0", "3,0,4"], ["0,0,0", "-1,-2,2"], ["1,1,1", "4,5,13"], ["0,0,0", "2e-9,0,4"], ["0,0,0", "0,2e-9,4"], ["2,3,1", "2,3.5,5"]],
              [(["0,0,0", "1e-9,0,4"], "differ in the plan"), (["3,4,0", "3,4,5"], "differ in the plan"), (["2,0,0", "2,0,5"], "differ in the plan"), (["0,7,0", "0,7,5"], "differ in the plan"), (["0,0,0", "3,0,1e-9"], "different heights"), (["0,0,0", "3,0,0"], "different heights"), (["0,0,0", "0,0,4"], "differ in the plan"), (["0,0,0", "0,0,0"], "different heights"), (["0,0,0", "x,0,4"], "'b'")]),
    "column": ([], [["1,1,0", "1,1,3"], ["0,0,5", "0,0,-5"], ["0,0,0", "1e-9,0,3"], ["1,1,0", "1,1,2e-9"], ["3,4,5", "3,4,2"]],
               [(["1,1,0", "1,1,1e-9"], "different heights"), (["1,1,0", "1.000000002,1,3"], "one above"), (["1,1,0", "1,1.000000002,3"], "one above"), (["1,1,0", "1.5,1,3"], "one above"), (["1,1,0", "1,1,0"], "different heights"), (["1,1,0", "1"], "'b'")]),
    "cuboid": ([], [["0,0,0", "2", "3", "4"], ["1,1,1", "0.5", "0.5", "0.5"]],
               [(["0,0,0", "0", "3", "4"], "'lx'"), (["0,0,0", "2", "-3", "4"], "'ly'"), (["0,0,0", "2", "3", "x"], "'lz'"), (["0,0", "2", "3", "4"], "'origin'")]),
    "cuboid_corners": ([], [["0,0,0", "2,3,4"], ["5,5,5", "3,1,2"], ["0,0,0", "2e-9,3,4"], ["1,2,3", "-1,-2,-3.5"]],
                       [(["0,0,0", "1e-9,3,4"], "all three"), (["0,0,0", "2,1e-9,4"], "all three"), (["0,0,0", "2,3,1e-9"], "all three"), (["0,0,0", "2,3,0"], "all three"), (["0,0,0", "0,3,4"], "all three"), (["0,0,0", "2,0,4"], "all three"), (["0,0,0", "2,3,4,5"], "'b'")]),
    "cylinder": ([], [["0,0,0", "2", "5"], ["1,2,3", "0.1", "10"]],
                 [(["0,0,0", "0", "5"], "'radius'"), (["0,0,0", "2", "-1"], "'height'"), (["0,0,0", "x", "5"], "'radius'")]),
    "sphere": ([], [["1,1,1", "3"], ["0,0,0", "0.25"]], [(["1,1,1", "0"], "'radius'"), (["1,1,1", "-1"], "'radius'"), (["1,1", "3"], "'centre'")]),
    "circle": ([], [["0,0,0", "2.5"], ["3,4,5", "1000"]], [(["0,0,0", "0"], "'radius'"), (["0,0,0", "1e10"], "'radius'"), (["0,0,0", "x"], "'radius'")]),
    "circle_three": ([], [["0,0,0", "4,0,0", "0,3,0"], ["1,0,0", "0,1,0", "-1,0,0"], ["1,1,1", "5,1,1", "1,4,1"], ["0,0,0", "1,0,0", "0,2e-9,0"], ["2,3,1", "5,7,1", "2,7,5"]],
                     [(["0,0,0", "1,0,0", "0,1e-9,0"], "one line"), (["0,0,0", "1,1,1", "2,2,2"], "one line"), (["0,0,0", "0,0,0", "1,0,0"], "one line"), (["0,0,0", "4,0,0", "0,3"], "'c'")]),
    "arc_sweep": ([], [["0,0,0", "2", "0", "90"], ["0,0,0", "1", "-45", "-360"], ["1,1,0", "3", "360", "360"]],
                  [(["0,0,0", "2", "0", "0"], "'sweep'"), (["0,0,0", "2", "0", "361"], "'sweep'"), (["0,0,0", "2", "-361", "90"], "'start'"), (["0,0,0", "2", "400", "90"], "'start'"), (["0,0,0", "0", "0", "90"], "'radius'"),
                   (["0,0,0", "2", "0", "-361"], "'sweep'")]),
    "polygon_regular": ([], [["0,0,0", "1", "3"], ["2,2,0", "2", "6"], ["0,0,0", "5", "1000"], ["1,3,0", "2", "+4"], ["4,-2,0", "1.5", "5"]],
                        [(["0,0,0", "1", "2"], "from 3 to 1000"), (["0,0,0", "1", "1001"], "from 3 to 1000"), (["0,0,0", "1", "3.5"], "'count'"), (["0,0,0", "1", "abc"], "'count'"), (["0,0,0", "0", "5"], "'radius'")]),
    "rectangle": ([], [["0,0,0", "4,3,0"], ["4,3,1", "0,0,1"], ["1,2,0", "5,6,0"], ["0,0,0", "2e-9,3,0"], ["0,0,0", "3,2e-9,0"]],
                  [(["0,0,0", "1e-9,3,0"], "differ in both"), (["0,0,0", "3,1e-9,0"], "differ in both"), (["0,0,0", "4,3,1"], "same height"), (["0,0,0", "4,0,0"], "differ in both"), (["0,0,0", "0,3,0"], "differ in both"), (["0,0,0", "x"], "'b'")]),
    "polycurve": ([], [["0,0,0;3,4,0"], ["0,0,0;1,0,0;1,1,0;2,1,5"], ["1,2,3;4,6,3;4,6,15"], ["2,2,2;2,2,3;5,2,3"]],
                  [(["0,0,0"], "at least 2"), (["0,0,0;0,0,0"], "neighbouring"), (["0,0,0;1,0,0;1,0,0"], "neighbouring"), (["0,0,0;1,x,0"], "'points'"), (["0,0,0;"], "'points'"), (["1,2,3;4,6,3;4,6,3"], "neighbouring"), (["1,2,3;1,2,3;4,6,3"], "neighbouring")]),
    "line": ([], [["0,0,0", "1,1,1"], ["2,0,0", "-2,0,0"]], [(["0,0,0", "0,0,0"], "must differ"), (["0,0,0"], "expected 2"), (["x", "1,1,1"], "'a'"), (["0,0,0", "1,2"], "'b'")]),
    "point": ([], [["1,2,3"], ["-1000000000,0,1000000000"], ["0.5,-0.25,1e3"]],
              [(["1,2"], "'at'"), (["1,2,3,4"], "'at'"), (["1,,3"], "'at'"), (["1;2;3"], "'at'"), (["1000000001,0,0"], "'at'"), (["1,2,nan"], "'at'")]),
    "vector_xyz": ([], [["3", "4", "0"], ["0", "0", "-2"], ["2e-9", "0", "0"], ["1", "-2", "2"]],
                   [(["1e-9", "0", "0"], "not be zero"), (["0", "0", "0"], "not be zero"), (["x", "0", "1"], "'x'"), (["0", "y", "1"], "'y'"), (["0", "0", "z"], "'z'")]),
    "vector_two": ([], [["1,1,1", "4,5,1"], ["0,0,0", "0,0,-2"]], [(["1,1,1", "1,1,1"], "must differ"), (["1,1,1", "1"], "'b'")]),
    "bbox": ([], [["3,1,2", "0,5,-1"], ["0,0,0", "1,1,0"], ["-1,-2,-3", "-4,5,6"], ["5,5,5", "1,1,1"], ["1,7,-2", "4,2,3"]], [(["3,1", "0,5,-1"], "'a'"), (["3,1,2", "0,5"], "'b'")]),
    "uv": ([], [["0.3", "0.4"], ["-1", "0"]], [(["x", "0"], "'u'"), (["0", "1e400"], "'v'")]),
    "color_argb": ([], [["255", "0", "128", "7"], ["0", "0", "0", "0"], ["1", "2", "3", "4"], ["+5", "-0", "000000255", "7"]],
                   [(["0000000001", "0", "0", "0"], "'a'"), (["+", "0", "0", "0"], "'a'"), (["-", "0", "0", "0"], "'a'"), (["@empty", "0", "0", "0"], "'a'"), (["x5", "0", "0", "0"], "'a'"), (["5x", "0", "0", "0"], "'a'"), (["256", "0", "0", "0"], "from 0 to 255"), (["0", "-1", "0", "0"], "from 0 to 255"), (["0", "0", "1.5", "0"], "'g'"), (["0", "0", "0", "abc"], "'b'"), (["1000000000", "0", "0", "0"], "'a'"), (["0", "0", "0"], "expected 4")]),
}

CREATE_ROWS = [
    ("1789", "level", "a level at an elevation", "Level.ByElevation"), ("1790", "level_named", "a named level at an elevation", "Level.ByElevationAndName"),
    ("1791", "grid_line", "a grid from a line", "Grid.ByLine"), ("1792", "grid_plan", "a plan grid between two points at one height", "Grid.ByStartPointEndPoint"),
    ("1786", "wall_height", "a wall from a level base curve and a height", "Wall.ByCurveAndHeight"), ("1787", "wall_levels", "a wall from a level base curve between two levels", "Wall.ByCurveAndLevels"),
    ("1788", "floor_outline", "a floor from a closed level outline and a thickness", "Floor.ByOutlineTypeAndLevel"), ("1793", "model_curve", "a model curve from two points", "ModelCurve.ByCurve"),
    ("1804", "beam", "a beam along a level line", "StructuralFraming.BeamByCurve"), ("1805", "brace", "a brace along a sloping line that leans", "StructuralFraming.BraceByCurve"),
    ("1806", "column", "a column along a vertical line", "StructuralFraming.ColumnByCurve"), ("1642", "cuboid", "a cuboid from a corner and three lengths", "Cuboid.ByLengths"),
    ("1643", "cuboid_corners", "a cuboid from two opposite corners", "Cuboid.ByCorners"), ("1644", "cylinder", "a cylinder from a base centre, a radius and a height", "Cylinder.ByRadiusHeight"),
    ("1648", "sphere", "a sphere from a centre and a radius", "Sphere.ByCenterPointRadius"), ("1564", "circle", "a circle from a centre and a radius", "Circle.ByCenterPointRadius"),
    ("1566", "circle_three", "a circle through three points", "Circle.ByThreePoints"), ("1561", "arc_sweep", "an arc from a centre, a radius, a start and a sweep angle", "Arc.ByCenterPointRadiusAngle"),
    ("1580", "polygon_regular", "a regular polygon from a centre, a corner radius and a corner count", "Polygon.RegularPolygon"), ("1582", "rectangle", "a plan rectangle from two opposite corners at one height", "Rectangle.ByCornerPoints"),
    ("1575", "polycurve", "a chain of straight segments through points", "PolyCurve.ByPoints"), ("1554", "line", "a line between two points", "Line.ByStartPointEndPoint"),
    ("1544", "point", "a point from Cartesian coordinates", "Point.ByCartesianCoordinates"), ("1666", "vector_xyz", "a vector from three components", "Vector.ByCoordinates"),
    ("1667", "vector_two", "a vector between two points", "Vector.ByTwoPoints"), ("1695", "bbox", "a bounding box from two corners", "BoundingBox.ByCorners"),
    ("1699", "uv", "a parameter pair", "UV.ByCoordinates"), ("1723", "color_argb", "a colour from alpha, red, green and blue", "Color.ByARGB"),
]
MEASURE_TEXT = {
    "level": "the elevation", "level_named": "the elevation", "grid_line": "the length", "grid_plan": "the length", "wall_height": "the wall face area length x height",
    "wall_levels": "the wall face area length x (top elevation - base elevation)", "floor_outline": "the area of the outline (shoelace sum)", "model_curve": "the length", "beam": "the length",
    "brace": "the length", "column": "the length", "cuboid": "lx x ly x lz", "cuboid_corners": "the product of the three corner differences", "cylinder": "pi r^2 h", "sphere": "4/3 pi r^3",
    "circle": "the circumference 2 pi r", "circle_three": "the circumradius (sine rule)", "arc_sweep": "the arc length r x |sweep| in radians", "polygon_regular": "the area from the corner points",
    "rectangle": "the area", "polycurve": "the summed segment lengths", "line": "the length", "point": "zero (no measure)", "vector_xyz": "the length of the vector", "vector_two": "the length of the vector",
    "bbox": "the volume of the box between the lowest and highest corner (the corners are stored in that order)", "uv": "the length of the pair", "color_argb": "the packed number a x 2^24 + r x 2^16 + g x 2^8 + b",
}


def pre_ops(kind):
    return [x for x in CK[kind][0]]


def create_cases(kind):
    pre, valid, invalid = CK[kind]
    cases = {}
    c1 = list(pre)
    for v in valid:
        c1.append("+create %s %s" % (kind, " ".join(v)))
    cases["c1"] = [c1]
    c2 = []
    for inv, sub in invalid:
        c2.append(list(pre) + ["+create %s %s" % (kind, " ".join(valid[0])), "-%s|create %s %s" % (sub, kind, " ".join(inv))])
    cases["c2"] = c2
    v1, v2 = valid[0], valid[1]
    cases["c3"] = [list(pre) + ["+create %s %s" % (kind, " ".join(v1)), "+undo", "+redo", "+undo", "+create %s %s" % (kind, " ".join(v2)), "+undo", "+redo", "-|redo"]]
    cases["c4"] = [list(pre) + ["+create %s %s" % (kind, " ".join(v1)), "+create %s %s" % (kind, " ".join(v2)), "+undo", "+reload", "-|redo", "-|undo", "+create %s %s" % (kind, " ".join(v2))]]
    if any(a[0] in "PQ" for a in M.KINDS[kind][0].split(" ")):
        k = sum(1 for x in pre if x.startswith("+create")) + 1
        cases["c6"] = [list(pre) + ["+create %s %s" % (kind, " ".join(v1)), "+scale %d 1,2,3 2" % k, "+scale %d 0,0,0 0.5" % k, "+undo", "+redo", "+scale %d -1,4,2 3.5" % k, "-factor|scale %d 0,0,0 0" % k]]
    return cases


def create_row(code, kind, what, dyn):
    spec = M.KINDS[kind][0]
    args = ", ".join(a.split(":")[1] for a in spec.split(" "))
    meas = MEASURE_TEXT[kind]
    cl = {
        "c1": "creating the kind with arguments inside its declared domains (both ends of every range included) adds one element holding the given points and numbers and the closed-form measure (%s), takes the next free id and adds one undo step" % meas,
        "c2": "every argument outside its domain (wrong form, out of range, a rule between arguments broken) is refused with a message naming the kind rule or the argument, and the document, the ids and the undo list stay as they were",
        "c3": "undo removes the new element and the next create reuses its id, redo brings it back with the same id, and redo reports false at the end of the list",
        "c4": "saved as text and loaded back, the document holds the same element and measure, with an empty undo and redo list",
    }
    if any(a[0] in "PQ" for a in spec.split(" ")):
        cl["c6"] = "scaling the element about a point by a factor above 0 moves its points to origin + factor x (point - origin) and multiplies its length arguments by the factor and its measure by the factor to the power %d (%s), and undo and redo walk the scale steps" % (M.KINDS[kind][1], {0: "no scaling of the measure", 1: "a length", 2: "an area", 3: "a volume"}[M.KINDS[kind][1]])
    return {
        "id": "D8-REVIT-CENSUS-" + code, "suffix": code, "kind": kind, "dyn": dyn, "what": what, "clauses": cl, "cases": create_cases(kind),
        "op": "the element kind %s of the element document (arguments %s)" % (kind, args),
        "statement": "Dino 8 creates %s as the element kind %s of its element document from the arguments (%s): it takes only arguments inside the declared domains, refuses every other with a message that names the kind rule or the argument and leaves the document unchanged, derives %s in closed form, undoes and redoes the creation as one step and saves and reloads it." % (what, kind, args, meas),
        "rest": "what %s does in the application (its own geometry, host rules, family types and parameters), the reference application's own argument checks and results, and its own file format" % dyn,
    }


# --------------------------------------------------------------------------------------------- edit rows
FIX = ["+create point 1,2,3", "+create line 0,0,0 4,0,0", "+create cylinder 0,0,0 1 2", "+create level 3.5"]
FIX2 = ["+create point 1,2,3", "+create line 0,0,0 4,0,0", "+create rectangle 0,0,0 2,3,0", "+create cuboid 1,1,1 2 3 4", "+create level 3.5"]


def edit_rows():
    R = []

    def row(code, op, statement, clauses, cases, rest, dyn):
        R.append({"id": "D8-REVIT-CENSUS-" + code, "suffix": code, "kind": None, "dyn": dyn, "what": dyn, "clauses": clauses, "cases": cases, "op": op, "statement": statement, "rest": rest})

    # 0872 move
    row("0872", "the command Move of the element document",
        "Dino 8 moves the selected elements of its element document by a typed vector: every point of every selected element moves by the vector in one step and measures stay, a pinned, unknown or position-less element or a result outside the model limit of 1e9 refuses the whole move with a message and changes nothing, an empty selection is refused, a zero vector adds no undo step, and undo and redo restore and reapply it.",
        {"c1": "every point of the selected elements moves by the typed vector (several elements, fractional and negative components, duplicate ids counted once), points of other elements and the measures stay as they were",
         "c2": "a pinned element, an unknown id, an element with no position or an empty selection refuses the whole move with a message naming the cause and nothing moves",
         "c3": "a result coordinate of exactly 1e9 in size is accepted and one just beyond it refuses with a message about the model limit, on both signs",
         "c4": "undo restores the points before the move and redo moves them again, and a zero vector adds no undo step"},
        {"c1": [FIX2 + ["+move 1 1,1,1 0", "+move 2,3 -2.5,0,10.25 0", "+move 4,4 0.001,0,0 0"]],
         "c2": [FIX + ["+pin 2", "-pinned|move 1,2 1,0,0 0", "-no element|move 9 1,0,0 0", "-no position|move 4 1,0,0 0", "-nothing|move none 1,0,0 0", "-outside|move 1 2e9,0,0 0"]],
         "c3": [FIX + ["+move 1 999999999,0,0 0", "-outside|move 1 1,0,0 0", "+move 1 -1000000000,0,0 0", "-outside|move 1 -1000000001,0,0 0", "+move 1 0,999999998,0 0", "-outside|move 1 0,0.5,0 0", "-outside|move 1 0,0,2000000000 0", "+move 1 0,0,999999997 0", "-outside|move 1 0,0,1 0", "-outside|move 1 nan,0,0 0", "-outside|move 1 0,inf,0 0", "-outside|move 1 0,0,-inf 0"]],
         "c4": [FIX + ["+move 1 1,0,0 0", "+move 1 0,5,0 0", "+undo", "+undo", "+redo", "+redo", "-|redo", "+move 2 0,0,0 0", "+undo"]]},
        "what the Move tool does in the application (its UI, constraints, joins, hosted elements and the reference application's own results)", "Move")
    # 0919 constrain
    row("0919", "the Constrain option of Move, Copy and Array",
        "Dino 8 offers a Constrain option on Move, Copy and Array of its element document: with it on, the vector is reduced to its component of largest size (x before y before z when sizes are equal) and the other components are zero, and with it off the vector is used whole.",
        {"c1": "Move with constrain on moves along the dominant axis only (each axis dominant, negative dominant, and ties resolved x before y before z)",
         "c2": "Copy with constrain on places every copy along the dominant axis only",
         "c3": "Array with constrain on places every member along the dominant axis only",
         "c4": "with constrain off the same vectors are used whole"},
        {"c1": [FIX + ["+move 1 3,-5,1 1", "+move 1 -9,2,2 1", "+move 1 0,2,-7 1", "+move 1 2,2,2 1", "+move 1 0,3,3 1", "+move 1 -4,4,0 1"]],
         "c2": [FIX + ["+copy 1 3,-5,1 2 1", "+copy 2 1,1,0 1 1", "+copy 1 0,2,-7 1 1"]],
         "c3": [FIX + ["+array 1 3 2,-5,1 1 0", "+array 2 2 0,3,3 1 0", "+array 3 2 1,2,3 1 0"]],
         "c4": [FIX + ["+move 1 3,-5,1 0", "+copy 2 1,1,0 2 0", "+array 3 3 1,2,3 0 0"]]},
        "the reference application's own constraint behaviour (orthogonal to the view or to element axes), the cursor feedback and the option's key shortcuts", "Constrain")
    # 0875 copy
    row("0875", "the command Copy of the element document",
        "Dino 8 copies the selected elements of its element document by a typed vector: the copies take the next free ids in the order of the selected ids, hold the moved points and the same numbers and measure, are never pinned or grouped, the originals stay put (also pinned ones, which can be copied), a bad selection or a result outside the model limit refuses the whole copy, and undo removes all the copies in one step.",
        {"c1": "each selected element gets one copy at the vector with the next free id (in id order), the same kind, numbers, name and measure, and the original unchanged",
         "c2": "a copy of a pinned and of a grouped element is neither pinned nor grouped while the original stays pinned and grouped, and a pinned element can be copied",
         "c3": "an unknown id, an element with no position, an empty selection or a result outside the model limit refuses the whole copy with a message and changes nothing",
         "c4": "undo removes the copies in one step, redo brings them back with the same ids, and the next copy after an undo reuses the ids"},
        {"c1": [FIX2 + ["+copy 3,1 1,0,-1 1 0", "+copy 2 0,0.5,0 1 0"]],
         "c2": [FIX2 + ["+pin 1", "+group 1,2 G1", "+copy 1,2 5,0,0 1 0"]],
         "c3": [FIX + ["-no element|copy 1,9 1,0,0 1 0", "-no position|copy 1,4 1,0,0 1 0", "-nothing|copy none 1,0,0 1 0", "-outside|copy 1 2e9,0,0 1 0", "+move 1 999999998,0,0 0", "-outside|copy 1 1,0,0 2 0"]],
         "c4": [FIX + ["+copy 1,2 1,0,0 1 0", "+undo", "+copy 1 0,3,0 1 0", "+undo", "+redo", "-|redo"]]},
        "what the Copy tool does in the application (its UI, the multiple option, hosted elements and the reference application's own results)", "Copy")
    # 0921 multiple
    row("0921", "the Multiple option of Copy",
        "Dino 8 offers a Multiple option on Copy of its element document: a count of 1 to 100 places that many copies of the selection at 1, 2 up to count times the vector, ordered by copy number and then by id, as one undo step; counts of 0 or below and above 100 are refused with a message naming the count.",
        {"c1": "a count of k places copies at 1 to k times the vector, the ids run in order of copy number and then of selected id, and the originals stay",
         "c2": "counts 1 and 100 are accepted and 0, -1 and 101 are refused with a message naming the count and the document unchanged",
         "c3": "all copies of one command are one undo step: undo removes them all and redo brings them back"},
        {"c1": [FIX + ["+copy 1,2 1,0,0 3 0", "+copy 3 0,0,1.5 2 0"]],
         "c2": [FIX + ["+copy 1 1,0,0 1 0", "+copy 1 0,1,0 100 0", "-count|copy 1 1,0,0 0 0", "-count|copy 1 1,0,0 -1 0", "-count|copy 1 1,0,0 101 0"]],
         "c3": [FIX + ["+copy 1,2 1,0,0 4 0", "+undo", "+redo", "+undo", "+redo", "-|redo"]]},
        "the reference application's own dialog, preview and limits of the Multiple option", "Multiple")
    # 0884 array group and associate
    row("0884", "the Group and Associate option of Array",
        "Dino 8 offers a Group and Associate option on Array of its element document: with it on the original elements and all array members become one new group named array-<group id>, an element already in a group refuses the array, with it off no group is made, a count of 2 to 1000 is accepted, and the group name is freed again when every member is deleted.",
        {"c1": "with the option on, the originals and the members (count-1 copies at k times the vector) all hold one new group id and the group is named array- and its id",
         "c2": "with the option off the members are plain copies with no group and the group counter does not advance",
         "c3": "an element that is already in a group refuses the array with a message and nothing changes, also when other selected elements are free",
         "c4": "counts 2 and 1000 are accepted, 1 and 1001 refused with a message naming the count",
         "c5": "undo removes members and group together, and deleting every member frees the group (it is gone from the document)"},
        {"c1": [FIX + ["+array 1,2 3 1,0,0 0 1", "+array 3 2 0,0,5 0 1", "+reload"]],
         "c2": [FIX + ["+array 1 3 1,0,0 0 0", "+array 2 2 0,1,0 0 0", "+group 1,2 G1"]],
         "c3": [FIX + ["+group 1,2 G1", "-already in a group|array 2,3 2 1,0,0 0 1", "-already in a group|array 1 5 1,0,0 0 1", "+array 1,2 2 1,0,0 0 0"]],
         "c4": [FIX + ["-no position|array 4 2 1,0,0 0 0", "+array 1 2 1,0,0 0 1", "-count|array 2 1 1,0,0 0 1", "-count|array 2 1001 1,0,0 0 1", "-count|array 2 0 1,0,0 0 0", "+array 2 1000 0.001,0,0 0 0", "-no element|array 99999 3 1,0,0 0 0", "-outside|array 1 3 2e9,0,0 0 0", "-outside|array 1 1000 1100000,0,0 0 0", "-nothing|array none 3 1,0,0 0 0"]],
         "c5": [FIX + ["+array 1 3 1,0,0 0 1", "+undo", "+redo", "+delete 1,5", "+delete 6", "-no element|delete 5", "+array 3 2 0,0,5 0 1"]]},
        "the reference application's own group, association and numbering behaviour of arrays", "Array Group and Associate")
    # 0889 array constrain  (shares engine)
    row("0889", "the Constrain option of Array",
        "Dino 8 offers a Constrain option on Array of its element document: with it on the vector between members is reduced to its component of largest size (x before y before z on equal sizes) so every member lies on one axis line through the original, with it off the vector is used whole.",
        {"c1": "with constrain on, member k sits at k times the dominant-axis component for each axis dominant, negative dominant and ties",
         "c2": "with constrain off the members sit at k times the whole vector",
         "c3": "with constrain on the group option and the count rules still apply (grouped members, counts 2 and 1000 accepted, 1 refused)"},
        {"c1": [FIX + ["+array 1 4 2,-5,1 1 0", "+array 2 3 -6,1,1 1 0", "+array 3 3 2,2,2 1 0", "+array 3 2 0,-3,3 1 0"]],
         "c2": [FIX + ["+array 1 4 2,-5,1 0 0", "+array 2 3 -6,1,1 0 0"]],
         "c3": [FIX + ["+array 1 3 1,2,3 1 1", "-count|array 2 1 1,2,3 1 0", "+array 2 1000 0.5,0.25,0.1 1 0"]]},
        "the reference application's own constraint behaviour on arrays and the options bar", "Array Constrain")
    # 0895 delete
    row("0895", "the command Delete of the element document",
        "Dino 8 deletes the selected elements of its element document in one step: unknown ids, pinned elements and an empty selection refuse the whole delete with a message, a level used by a remaining wall refuses with a message naming the user while the same level goes with its wall in one delete, ids are never reused after a delete, and undo restores the elements with their ids.",
        {"c1": "the selected elements are removed (duplicate ids counted once), the others stay, and the next created id continues after the highest id ever used",
         "c2": "an unknown id, a pinned element or an empty selection refuses the whole delete with a message and nothing is removed",
         "c3": "a level used by a wall refuses while the wall stays, and deleting wall and level together succeeds",
         "c4": "undo restores the removed elements with their ids and values, redo removes them again, and a group left without members disappears from the document"},
        {"c1": [FIX + ["+delete 2,2", "+create point 5,5,5", "+delete 5", "+create point 6,6,6"]],
         "c2": [FIX + ["+pin 3", "-pinned|delete 1,3", "-no element|delete 1,9", "-nothing|delete none"]],
         "c3": [["+create level 0", "+create level 4", "+create wall_levels 0,0,0 5,0,0 1 2", "-used by|delete 1", "-used by|delete 1,2", "+delete 3,1", "+undo"]],
         "c4": [FIX + ["+group 1,2 G1", "+delete 1", "+undo", "+delete 1,2", "+undo", "+redo", "+undo", "+undo"]]},
        "what the Delete command does in the application (dependents, hosted elements, warnings and the clipboard), and the reference application's own results", "Delete")
    # 0893 pin
    row("0893", "the command Pin of the element document",
        "Dino 8 pins selected elements of its element document so that they stay where they are: a pinned element refuses move, rotate, mirror, scale, align, offset in move mode and delete (the whole command, with a message naming the pin), while copy, array, clipboard copy, display displacement and pinning itself still work.",
        {"c1": "after pin, each of move, rotate, mirror, scale, align, offset-move and delete refuses with a message saying the element is pinned and changes nothing, also when other selected elements are free",
         "c2": "a pinned element can still be copied (the copy is free), arrayed, copied to the clipboard and given a display displacement",
         "c3": "pinning an element that is already pinned adds no undo step, pinning an unknown id refuses, and undo of a pin makes the element movable again"},
        {"c1": [FIX + ["+pin 1,2", "-pinned|move 1,3 1,0,0 0", "-pinned|rotate 1 0,0,0 0,0,1 45 0", "-pinned|mirror 1 0,0,0 1,0,0 0", "-pinned|scale 1 0,0,0 2", "-pinned|align 1,3 0 5", "-pinned|offset 2 1 0", "-pinned|delete 1,3"]],
         "c2": [FIX + ["+pin 1,2", "+copy 1 1,0,0 1 0", "+array 2 2 0,1,0 0 0", "+clip 1", "+paste", "+displace 1,2 0,0,1", "+rotate 1 0,0,0 0,0,1 90 1", "+mirror 2 0,0,0 1,0,0 1", "+offset 2 1 1", "+pin 4", "-pinned|delete 4", "+reload", "-pinned|delete 4", "+unpin 4", "+delete 4"]],
         "c3": [FIX + ["+pin 1", "+pin 1", "-no element|pin 9", "+undo", "+move 1 1,0,0 0", "+undo", "+pin 3", "-pinned|move 3 1,0,0 0"]]},
        "the reference application's own pin symbol, its warnings and the elements it pins automatically", "Pin")
    # 0894 unpin
    row("0894", "the command Unpin of the element document",
        "Dino 8 unpins selected elements of its element document so that edits are allowed again: after unpin, move, rotate, mirror, scale, align, offset and delete work on them, unpinning an element that is not pinned adds no undo step, an unknown id refuses, and undo of an unpin pins it again.",
        {"c1": "after unpin each of move, rotate, mirror, scale, align, offset-move and delete works on the formerly pinned element",
         "c2": "unpinning an element that is not pinned adds no undo step, an unknown id and an empty selection are refused with a message, and only the named elements are released",
         "c3": "undo of an unpin pins the element again and redo releases it"},
        {"c1": [FIX + ["+pin 1,2,3", "+unpin 1,2,3", "+move 1 1,0,0 0", "+rotate 2 0,0,0 0,0,1 90 0", "+mirror 3 0,0,0 1,0,0 0", "+scale 1 0,0,0 2", "+align 2 2 5", "+offset 2 1 0", "+delete 3"]],
         "c2": [FIX + ["+unpin 1", "+pin 1,2", "+unpin 2", "-no element|unpin 1,9", "-nothing|unpin none", "-pinned|move 1 1,0,0 0", "+move 2 1,0,0 0"]],
         "c3": [FIX + ["+pin 1", "+unpin 1", "+undo", "-pinned|move 1 1,0,0 0", "+redo", "+move 1 1,0,0 0"]]},
        "the reference application's own unpin warnings and its behaviour for elements pinned by other commands", "Unpin")
    # 0015 group
    row("0015", "the command Create Group of the element document",
        "Dino 8 combines selected elements of its element document into a named group: the name is 1 to 40 characters without control characters and not used by another group, at least two elements are needed, an element already in a group refuses, every member holds the new group id, undo removes the group, and a deleted group member does not keep the name occupied once the group is empty.",
        {"c1": "grouping two or more elements gives every member the new group id and the group the typed name, ids counting up from 1",
         "c2": "a name that is empty, over 40 characters, holds a control character or is already used by another group, a selection of one element, a member of another group, an unknown id or an empty selection is refused with a message and nothing changes",
         "c3": "undo removes the group and its ids, redo restores them, and a name of exactly 40 characters is accepted",
         "c4": "after every member of a group is deleted the group is gone and its name can be used again"},
        {"c1": [FIX + ["+group 1,2 First~group", "+group 3,4 Second", "+reload"]],
         "c2": [FIX + ["+group 1,2 G1", "-already used|group 3,4 G1", "-name|group 3,4 @empty", "-name|group 3,4 @long41", "-name|group 3,4 @ctl", "-at least two|group 3 G2", "-already in a group|group 2,3 G2", "-no element|group 3,9 G2", "-nothing|group none G2"]],
         "c3": [FIX + ["+group 1,2 @long40", "+undo", "+group 2,3 X", "+undo", "+redo", "-|redo"]],
         "c4": [FIX + ["+group 1,2 G1", "+delete 1,2", "+group 3,4 G1", "+undo", "+undo"]]},
        "what groups do in the application (editing, nesting, ungrouping, types and properties of a group)", "Create Group")
    # 0855 copy to clipboard + 0860 + 0861
    row("0855", "the command Copy to Clipboard of the element document",
        "Dino 8 copies the selected elements of its element document to a clipboard of the document: the clipboard holds the selected elements in id order whatever the order they were named in, a later copy replaces the earlier clipboard, an unknown id, an element with no position or an empty selection refuses with a message and leaves the old clipboard, and the document and its undo list do not change.",
        {"c1": "after copying ids named out of order, a paste makes the elements in ascending id order with the original values",
         "c2": "a second clipboard copy replaces the first one: only its elements are pasted",
         "c3": "a refused clipboard copy (unknown id, no position, empty selection) leaves the earlier clipboard in place and the document unchanged, and a pasted copy of a clipboard taken from a pinned element is not pinned",
         "c4": "clipboard copy adds no undo step and changes nothing in the document before a paste"},
        {"c1": [FIX2 + ["+clip 3,1,2", "+paste"]],
         "c2": [FIX2 + ["+clip 1,2", "+clip 3", "+paste"]],
         "c3": [FIX2 + ["+pin 1", "+clip 1", "-no element|clip 9", "-no position|clip 5", "-nothing|clip none", "+paste"]],
         "c4": [FIX2 + ["+clip 1,2,3", "+undo", "+paste"]]},
        "the reference application's own clipboard format, cross-document pasting and the Windows clipboard", "Copy to Clipboard")
    row("0860", "the command Paste Aligned: Same Place of the element document",
        "Dino 8 pastes the clipboard of its element document at the same place: new elements take the next free ids in clipboard order, hold the original points with the same numbers and measure, are not pinned and not grouped, an empty clipboard refuses with a message, and a clipboard element whose level no longer exists refuses the whole paste.",
        {"c1": "pasting after a clipboard copy makes one new element per clipboard element at the identical points with new ids in order, and pasting twice makes two sets",
         "c2": "the pasted elements are not pinned and not grouped although the originals are, the references to levels are kept, and the measures are the same",
         "c3": "an empty clipboard refuses with a message naming the clipboard, and a clipboard element that uses a level deleted since refuses the whole paste",
         "c4": "undo removes the pasted set in one step and redo brings it back"},
        {"c1": [FIX2 + ["+clip 1,3", "+paste", "+paste"]],
         "c2": [["+create level 0", "+create level 3", "+create wall_levels 0,0,0 4,0,0 1 2", "+pin 3", "+group 3,1 G", "+clip 3", "+paste"]],
         "c3": [["+create level 0", "+create level 3", "+create wall_levels 0,0,0 4,0,0 1 2", "-clipboard|paste", "+clip 3", "+delete 3", "+delete 1,2", "-no longer exists|paste"]],
         "c4": [FIX2 + ["+clip 1,2", "+paste", "+undo", "+paste", "+undo", "+redo", "-|redo"]]},
        "the reference application's own paste placement, view relations and its Paste Aligned dialog", "Paste Aligned Same Place")
    row("0861", "the command Paste Aligned: Same Picked Place of the element document",
        "Dino 8 pastes the clipboard of its element document at a picked place: the whole clipboard moves so that the lowest coordinates over all its points (x, y and z taken separately) land on the picked point, the relative layout and the measures stay, an empty clipboard or a result outside the model limit refuses with a message, and undo removes the pasted set.",
        {"c1": "the pasted points equal the clipboard points shifted by (picked point - lowest corner of all clipboard points) in each axis, for one and for several elements",
         "c2": "the relative layout of several pasted elements and their measures are unchanged",
         "c3": "an empty clipboard, a picked point or a shifted result outside the model limit refuses with a message and changes nothing",
         "c4": "undo removes the pasted set in one step"},
        {"c1": [FIX2 + ["+clip 3", "+pastepick 10,10,10", "+clip 1,2,3", "+pastepick -5,0,2.5"]],
         "c2": [FIX2 + ["+clip 2,4", "+pastepick 100,200,300"]],
         "c3": [FIX2 + ["-clipboard|pastepick 0,0,0", "+clip 1", "-outside|pastepick 2e9,0,0", "+clip 3", "-outside|pastepick 999999999,0,0", "+pastepick 999999998,0,0"]],
         "c4": [FIX2 + ["+clip 1,2", "+pastepick 5,5,5", "+undo", "+redo"]]},
        "the reference application's own picked-place semantics and view-dependent alignment", "Paste Aligned Same Picked Place")
    # 0863, 0864 align
    row("0863", "the command Align of the element document",
        "Dino 8 aligns a selected element of its element document to a reference value on an axis: the element moves along that axis only so that the lowest coordinate of its points on the axis equals the reference, other coordinates and measures stay, a pinned element, an unknown id, a position-less element, an axis other than 0, 1 or 2 or a result outside the model limit refuses with a message, and undo restores the points.",
        {"c1": "for each axis the element's lowest point coordinate on the axis ends at the reference and the other coordinates are unchanged, for elements with one point and with several points (below and above the reference)",
         "c2": "refusals: pinned, unknown id, no position, axis -1 and 3, a reference or result outside the model limit (the message names the cause) and nothing changes",
         "c3": "undo restores the point coordinates and redo aligns again, and aligning an element already on the reference adds no undo step"},
        {"c1": [FIX2 + ["+align 2 0 -3", "+align 3 1 1.5", "+align 4 2 10", "+align 1 2 -2.5", "+align 3 2 0"]],
         "c2": [FIX + ["+pin 1", "-pinned|align 1 0 0", "-no element|align 9 0 0", "-no position|align 4 0 0", "-axis|align 2 -1 0", "-axis|align 2 3 0", "-outside|align 2 0 2e9", "-nothing|align none 0 0", "-outside|align 3 0 1000000001", "-outside|align 2 0 nan", "-outside|align 2 0 -inf", "+create line 0,0,0 0,0,4", "-outside|align 5 2 999999999", "-outside|align 2 0 999999999", "+create rectangle 0,0,0 2,3,0", "-outside|align 6 1 999999999", "+align 3 0 1000000000", "+align 3 1 -1000000000", "+align 3 2 1000000000"]],
         "c3": [FIX + ["+align 2 0 5", "+undo", "+redo", "+align 2 0 5", "+undo"]]},
        "the reference application's own alignment of walls, faces and references, and its lock option", "Align")
    row("0864", "the option Multiple Alignment of Align",
        "Dino 8 aligns several selected elements of its element document to one reference value on an axis, each element on its own by its own lowest coordinate on the axis, in one undo step; one pinned or unknown element refuses the whole command with a message.",
        {"c1": "several elements end with their own lowest coordinate on the axis at the reference while every other coordinate keeps its value",
         "c2": "one pinned, unknown or position-less element among the selected refuses the whole command and no element moves",
         "c3": "all alignments of one command are one undo step"},
        {"c1": [FIX2 + ["+align 1,2,3,4 0 7", "+align 1,2,3,4 2 -1"]],
         "c2": [FIX2 + ["+pin 3", "-pinned|align 1,2,3 0 7", "-no element|align 1,9 0 7", "-no position|align 1,5 0 7"]],
         "c3": [FIX2 + ["+align 1,2,3 1 4", "+undo", "+redo", "-|redo"]]},
        "the reference application's own multiple alignment and prefer-face options", "Align Multiple")
    # 0866, 0867 offset
    OFF = ["+create line 0,0,0 4,0,0", "+create line 0,0,0 3,4,0", "+create column 1,1,0 1,1,3", "+create point 1,1,1", "+create polycurve 0,0,0;1,0,0;1,1,0"]
    row("0866", "the command Offset of the element document",
        "Dino 8 offsets a straight element of its element document (two points, not vertical) sideways in the plan by a typed nonzero distance, positive to the left of the line from its first to its second point, either by moving it or, in copy mode, by adding a moved copy, the height and the measure staying; vertical, point and multi-segment elements, a zero distance, a pinned element in move mode and a result outside the model limit refuse with a message.",
        {"c1": "move mode shifts both points by the distance along the left unit normal in the plan, for lines along and across the axes, slanted lines and both signs, heights and measures unchanged",
         "c2": "copy mode keeps the original and adds a new unpinned element with the shifted points and the same measure, also when the original is pinned",
         "c3": "refusals: zero distance, a vertical line, a point, a polyline, an unknown id, a pinned element in move mode, a distance or result outside the model limit, all with a message and no change",
         "c4": "undo removes the copy or restores the points"},
        {"c1": [OFF + ["+offset 1 2 0", "+offset 2 -1.5 0", "+create line 1,1,2 1,5,2", "+offset 6 3 0", "+create line 1,2,3 4,6,3", "+offset 7 -2.5 0", "+create line 0,0,0 4,0,0", "+offset 8 1000000000 0", "-outside|offset 8 1 0"]],
         "c2": [OFF + ["+offset 1 2 1", "+pin 2", "+offset 2 -1 1", "+offset 6 0.5 1"]],
         "c3": [OFF + ["-nonzero|offset 1 0 0", "-distance|offset 1 5e-10 0", "+create level 2", "-no position|offset 6 1 0", "+create line 0,0,0 1e-9,0,5", "+offset 7 2 0", "+create line 0,0,0 5e-10,0,5", "-direction|offset 8 2 0", "+offset 1 1e-9 0", "+offset 1 -1e-9 1", "-direction|offset 3 1 0", "-straight|offset 4 1 0", "-straight|offset 5 1 0", "-no element|offset 99999 1 0", "+pin 1", "-pinned|offset 1 1 0", "-model limit|offset 2 2e9 0", "-model limit|offset 2 nan 0", "-model limit|offset 2 inf 0", "+move 2 999999996,0,0 0", "-outside|offset 2 -5 0", "-outside|offset 2 -5 1", "+offset 1 1 1"]],
         "c4": [OFF + ["+offset 1 2 0", "+offset 2 1 1", "+undo", "+undo", "+redo"]]},
        "what the Offset tool does in the application (walls, chains, graphical mode, numeric field and the options bar), and the reference application's own results", "Offset")
    row("0867", "the mode Offset: Graphical of the element document",
        "Dino 8 offsets a straight element of its element document through a picked point: the signed perpendicular distance of the pick from the line in the plan is the offset (left of first-to-second point positive), by moving or copying; a pick on the line or a vertical, point or multi-segment element refuses with a message.",
        {"c1": "the element moves (or is copied) so that it passes through the picked point in the plan, for picks left and right of the line and picks beyond its ends, heights and measures unchanged",
         "c2": "refusals: a pick on the line, a vertical line, a point, a polyline, an unknown id, a pinned element in move mode (not in copy mode) and a pick outside the model limit",
         "c3": "undo restores the point coordinates or removes the copy"},
        {"c1": [OFF + ["+offsetpick 1 2,3,0 0", "+offsetpick 2 -1,5,2 1", "+offsetpick 1 100,-2,7 0", "+create line 1,2,3 4,6,3", "+offsetpick 6 5,0,0 0", "+offsetpick 6 -2,9,1 1", "+create line 0,0,0 1,0,0", "+offsetpick 8 0.5,1e-9,0 0", "+create line 0,0,0 1,0,0", "-distance|offsetpick 9 0.5,9e-10,0 0"]],
         "c2": [OFF + ["-distance|offsetpick 1 2,0,5 0", "-direction|offsetpick 3 5,5,0 0", "-straight|offsetpick 4 5,5,0 0", "-straight|offsetpick 5 5,5,0 0", "-no element|offsetpick 9 5,5,0 0", "+pin 1", "-pinned|offsetpick 1 1,1,0 0", "+offsetpick 1 1,1,0 1", "-outside|offsetpick 2 2e9,0,0 0"]],
         "c3": [OFF + ["+offsetpick 1 2,3,0 0", "+offsetpick 2 3,3,0 1", "+undo", "+undo", "+redo"]]},
        "the reference application's own graphical offset interaction and the numeric entry field", "Offset Graphical")
    # 0891 scale pick, 1651 scale
    SC = ["+create point 1,2,3", "+create line 0,0,0 4,0,0", "+create cylinder 0,0,0 1 2", "+create rectangle 0,0,0 2,3,0", "+create cuboid 1,1,1 2 3 4", "+create level 3.5", "+create floor_outline 0,0,0;2,0,0;2,2,0 0.5", "+create circle_three 0,0,0 4,0,0 0,3,0"]
    row("0891", "the mode Scale: Graphical of the element document",
        "Dino 8 scales selected elements of its element document by a factor given by picks: the factor is the distance of the target point from the origin divided by the distance of the reference point from the origin; points scale about the origin, lengths and the measure follow (length x f, area x f^2, volume x f^3), a reference or target point equal to the origin, a pinned or position-less element or a result outside the model limit refuses with a message.",
        {"c1": "the factor is |target - origin| / |reference - origin| for picks on and off the axes, and every point of every selected element goes to origin + factor x (point - origin)",
         "c2": "lengths of the kinds (radius, height, thickness) and the measure scale with the factor to the power of the measure dimension (point 0, lengths 1, areas 2, volumes 3)",
         "c3": "refusals: reference or target equal to the origin, pinned element, no position, unknown id, result outside the model limit; message names the cause and nothing changes"},
        {"c1": [SC + ["+scalepick 1,2 0,0,0 1,0,0 2,0,0", "+scalepick 2 1,1,1 2,2,2 1,1,2", "+scalepick 3 0,0,0 3,4,0 0,0,1"]],
         "c2": [SC + ["+scalepick 3,4,5,7,8 0,0,0 1,0,0 2.5,0,0", "+scalepick 4,5 0,0,0 1,1,1 0.5,0.5,0.5"]],
         "c3": [SC + ["-reference|scalepick 1 1,1,1 1,1,1 2,2,2", "-target|scalepick 1 1,1,1 2,2,2 1,1,1", "+pin 1", "-pinned|scalepick 1 0,0,0 1,0,0 2,0,0", "-no position|scalepick 6 0,0,0 1,0,0 2,0,0", "-no element|scalepick 99 0,0,0 1,0,0 2,0,0", "+move 2 999,0,0 0", "-outside|scalepick 2 0,0,0 1,0,0 1000000,0,0", "-outside|scalepick 1 2e9,0,0 1,0,0 2,0,0", "-outside|scalepick 1 0,0,0 2e9,0,0 2,0,0", "-outside|scalepick 1 0,0,0 1,0,0 2e9,0,0", "-target|scalepick 1 0,0,0 1,0,0 5e-10,0,0", "-reference|scalepick 1 0,0,0 5e-10,0,0 1,0,0", "+scalepick 3 0,0,0 1e-9,0,0 0.001,0,0", "+scalepick 2 0,0,0 1,0,0 1e-9,0,0"]]},
        "the reference application's own graphical scale interaction (pick order, view scaling), and the scaling of host and type parameters", "Scale Graphical")
    row("1651", "the command Geometry.Scale on the element document",
        "Dino 8 scales selected elements of its element document about an origin by a typed factor above 0 and at most 1e6: points go to origin + factor x (point - origin), lengths and the measure follow (length x f, area x f^2, volume x f^3); a factor of 0 or below or above 1e6, a pinned or position-less element or a result outside the model limit refuses with a message; undo restores the elements.",
        {"c1": "points and lengths scale about several origins for factors below and above 1 and the measure follows the dimension power, for points, lines, areas and volumes together",
         "c2": "factors 1e6 (accepted when the result fits) and 0, -1 and 1000001 (refused with a message naming the factor)",
         "c3": "refusals: pinned, no position, unknown id, empty selection, result outside the model limit",
         "c4": "undo restores the points, lengths and measure and redo scales again"},
        {"c1": [SC + ["+scale 1,2,3,4,5 0,0,0 2", "+scale 7,8 1,1,0 0.5", "+scale 2 -1,0,2 3.5"]],
         "c2": [SC + ["+scale 1 0,0,0 1000000", "-factor|scale 2 0,0,0 0", "-factor|scale 2 0,0,0 -1", "-factor|scale 2 0,0,0 1000001", "+scale 2 0,0,0 1"]],
         "c3": [SC + ["+pin 1", "-pinned|scale 1,2 0,0,0 2", "-no position|scale 6 0,0,0 2", "-no element|scale 99 0,0,0 2", "-nothing|scale none 0,0,0 2", "+move 2 999,0,0 0", "-outside|scale 2 0,0,0 1000000", "-outside|scale 1 2e9,0,0 2", "-factor|scale 1 0,0,0 nan"]],
         "c4": [SC + ["+scale 2,3 0,0,0 2", "+undo", "+redo", "+undo"]]},
        "what the Geometry.Scale node does in the application (non-uniform scaling, scaling of solids and surfaces, the node's own types)", "Geometry.Scale")
    # 1649 translate, 1650 rotate, 1652 mirror, 1653 transform
    G = ["+create point 1,2,3", "+create line 0,0,0 4,0,0", "+create cylinder 0,0,0 1 2", "+create rectangle 0,0,0 2,3,0", "+create level 3.5", "+create polycurve 0,0,0;1,2,3;4,5,-6"]
    row("1649", "the command Geometry.Translate on the element document",
        "Dino 8 moves selected elements of its element document by a vector in three dimensions without limiting any axis: every point moves by the vector, the measures stay, a pinned or position-less element or a result outside the model limit refuses with a message, and undo restores the points.",
        {"c1": "every point of points, lines, solids, rectangles and polylines moves by a general three-dimensional vector (fractional, negative and large components) and the measures stay",
         "c2": "refusals: pinned, no position, unknown id, empty selection, vector or result outside the model limit",
         "c3": "undo restores and redo repeats the translation"},
        {"c1": [G + ["+move 1,2,3,4,6 0.1,-0.2,0.3 0", "+move 6 100000000,-200000000,300000000 0"]],
         "c2": [G + ["+pin 2", "-pinned|move 1,2 1,2,3 0", "-no position|move 5 1,2,3 0", "-no element|move 9 1,2,3 0", "-nothing|move none 1,2,3 0", "-outside|move 1 0,0,2e9 0"]],
         "c3": [G + ["+move 1,6 1,2,3 0", "+undo", "+redo", "+undo"]]},
        "what the Geometry.Translate node does in the application (types of geometry it accepts, its input lists and its outputs)", "Geometry.Translate")
    row("1650", "the command Geometry.Rotate on the element document",
        "Dino 8 rotates selected elements of its element document about a line given by an origin and an axis direction by an angle in degrees from -360 to 360 (counter-clockwise seen from the tip of the axis), in place or as copies: points follow the rotation formula, distances between points and measures stay; a zero axis, an angle beyond 360 either way, a pinned or position-less element or a result outside the model limit refuses with a message.",
        {"c1": "points turn about the z axis, a tilted axis and an off-origin axis by several angles (quarter turns, odd angles, negative angles, full turns) and agree with the quaternion rotation; measures stay",
         "c2": "copy mode keeps the originals and adds rotated copies with the next ids, unpinned, also for pinned originals",
         "c3": "angles of 360 and -360 are accepted and 360.5 and -361 refused with a message naming the angle; a zero axis is refused; the axis length does not matter",
         "c4": "refusals: pinned in place mode, no position, unknown id, result outside the model limit; undo restores"},
        {"c1": [G + ["+rotate 1,2 0,0,0 0,0,1 90 0", "+rotate 3,6 1,1,0 1,2,3 37.5 0", "+rotate 4 0,0,0 0,0,-1 -123.25 0", "+rotate 2 5,5,5 0,1,0 180 0"]],
         "c2": [G + ["+pin 1", "+rotate 1,2 0,0,0 0,0,1 30 1", "+rotate 6 1,0,0 0,0,1 45 1"]],
         "c3": [G + ["+rotate 1 0,0,0 0,0,1 360 0", "+rotate 1 0,0,0 0,0,1 -360 0", "-angle|rotate 1 0,0,0 0,0,1 360.5 0", "-angle|rotate 1 0,0,0 0,0,1 -361 0", "-axis|rotate 1 0,0,0 0,0,0 10 0", "+rotate 6 0,0,0 0,0,0.001 60 0", "+rotate 2 0,0,0 0,0,1000 60 0", "+rotate 1 0,0,0 0,0,1e-9 90 0", "-axis|rotate 1 0,0,0 0,0,5e-10 90 0", "-angle|rotate 1 0,0,0 0,0,1 nan 0", "-outside|rotate 1 2e9,0,0 0,0,1 5 0", "-outside|rotate 1 0,0,0 0,0,2e9 5 0"]],
         "c4": [G + ["+pin 1", "-pinned|rotate 1,2 0,0,0 0,0,1 30 0", "-no position|rotate 5 0,0,0 0,0,1 30 0", "-no element|rotate 9 0,0,0 0,0,1 30 0", "-outside|rotate 2 9e8,9e8,0 0,0,1 90 0", "-outside|rotate 2 9e8,9e8,0 0,0,1 90 1", "+rotate 2 0,0,0 0,0,1 30 0", "+undo", "+redo"]]},
        "what the Geometry.Rotate node does in the application (its input conventions and the geometry types it accepts)", "Geometry.Rotate")
    row("1652", "the command Geometry.Mirror on the element document",
        "Dino 8 mirrors selected elements of its element document across a plane given by a point and a normal (any nonzero length), in place or as copies: each point goes to point - 2 ((point - plane point) . unit normal) unit normal, distances and measures stay; a zero normal, a pinned or position-less element or a result outside the model limit refuses with a message.",
        {"c1": "points mirror across the axis planes, an off-origin plane and a tilted plane, and agree with the reflection matrix; points on the plane stay; the normal's length and sign do not matter",
         "c2": "copy mode keeps the originals and adds mirrored copies with the next ids, unpinned, also for pinned originals",
         "c3": "a zero normal is refused with a message; refusals: pinned in place mode, no position, unknown id, result outside the model limit; undo restores"},
        {"c1": [G + ["+mirror 1,2 0,0,0 1,0,0 0", "+mirror 3,6 2,0,0 0,3,0 0", "+mirror 4 1,1,1 1,2,-2 0", "+mirror 2 0,0,0 0,0,-5 0"]],
         "c2": [G + ["+pin 1", "+mirror 1,2 0,0,0 0,1,0 1", "+mirror 6 1,0,0 1,1,1 1"]],
         "c3": [G + ["-normal|mirror 1 0,0,0 0,0,0 0", "+pin 1", "-pinned|mirror 1,2 0,0,0 1,0,0 0", "-no position|mirror 5 0,0,0 1,0,0 0", "-no element|mirror 9 0,0,0 1,0,0 0", "-outside|mirror 2 6e8,0,0 1,0,0 0", "-outside|mirror 2 6e8,0,0 1,0,0 1", "-outside|mirror 2 2e9,0,0 1,0,0 0", "-outside|mirror 2 0,0,0 2e9,0,0 0", "+mirror 6 0,0,0 1e-9,0,0 0", "-normal|mirror 1 0,0,0 5e-10,0,0 0", "+mirror 2 0,0,0 1,0,0 0", "+undo", "+redo"]]},
        "what the Geometry.Mirror node does in the application (plane types, orientation of mirrored solids)", "Geometry.Mirror")
    row("1653", "the command Geometry.Transform on the element document",
        "Dino 8 moves selected elements of its element document from one coordinate frame into another: each frame is an origin and two perpendicular axis directions (any nonzero length; the third axis is x cross y), a point's coordinates in the source frame become the coordinates of its image in the target frame; a zero or non-perpendicular axis, a pinned or position-less element or a result outside the model limit refuses with a message.",
        {"c1": "points map from a source frame to a target frame (identity frames, a translation, a quarter turn, tilted frames with axes of different lengths) and agree with the matrix product; measures stay",
         "c2": "equal source and target frames leave the points as they were and add no undo step",
         "c3": "a zero axis, axes that are not perpendicular, a frame origin outside the limit, a pinned or position-less or unknown element and a result outside the model limit refuse with a message; undo restores"},
        {"c1": [G + ["+frame 1,2,6 0,0,0 1,0,0 0,1,0 5,0,0 1,0,0 0,1,0", "+frame 1,3 0,0,0 1,0,0 0,1,0 0,0,0 0,1,0 -1,0,0", "+frame 4,6 1,1,1 2,0,0 0,0,3 0,0,0 1,1,0 -1,1,0", "+frame 2 0,0,0 1,1,0 -1,1,0 1,2,3 0,0,1 0,1,0"]],
         "c2": [G + ["+frame 1,2 1,2,3 1,0,0 0,1,0 1,2,3 1,0,0 0,1,0", "+frame 1,2 1,2,3 5,0,0 0,2,0 1,2,3 1,0,0 0,1,0"]],
         "c3": [G + ["-axes|frame 1 0,0,0 0,0,0 0,1,0 0,0,0 1,0,0 0,1,0", "-axes|frame 1 0,0,0 1,0,0 0,1,0 0,0,0 1,0,0 1,1,0", "-axes|frame 1 0,0,0 1,0,0 0,1,0 0,0,0 0,0,0 0,1,0", "-source frame|frame 1 2e9,0,0 1,0,0 0,1,0 0,0,0 1,0,0 0,1,0", "-target frame|frame 1 0,0,0 1,0,0 0,1,0 2e9,0,0 1,0,0 0,1,0", "-axes|frame 1 0,0,0 1,0,0 0,0,0 0,0,0 1,0,0 0,1,0", "-axes|frame 1 0,0,0 1,0,0 0,1,0 0,0,0 1,0,0 0,0,0", "-axes|frame 1 0,0,0 1,0,0 0,1,0 0,0,0 1,0,0 2e-9,1,0", "+frame 1 0,0,0 1,0,0 5e-10,1,0 0,0,0 1,0,0 0,1,0", "+frame 2 0,0,0 1e-9,0,0 0,1,0 1,2,3 1,0,0 0,1,0", "+frame 2 0,0,0 2,0,0 1e-9,3,0 1,2,3 1,0,0 0,1,0", "-axes|frame 2 0,0,0 2,0,0 5e-9,3,0 1,2,3 1,0,0 0,1,0", "+frame 2 0,0,0 1,0,0 1e-9,1,0 1,2,3 1,0,0 0,1,0", "+frame 2 0,0,0 1,0,0 0,1,0 1,2,3 2,0,0 1e-9,3,0", "-axes|frame 2 0,0,0 1,0,0 0,1,0 1,2,3 2,0,0 5e-9,3,0", "+frame 2 0,0,0 1,0,0 0,1,0 1,2,3 1,0,0 1e-9,1,0", "+frame 2 0,0,0 1,0,0 0,1e-9,0 1,2,3 1,0,0 0,1,0", "-axes|frame 2 0,0,0 5e-10,0,0 0,1,0 1,2,3 1,0,0 0,1,0", "-axes|frame 2 0,0,0 1,0,0 0,5e-10,0 1,2,3 1,0,0 0,1,0", "+pin 1", "-pinned|frame 1 0,0,0 1,0,0 0,1,0 1,0,0 1,0,0 0,1,0", "-no position|frame 5 0,0,0 1,0,0 0,1,0 1,0,0 1,0,0 0,1,0", "-no element|frame 9 0,0,0 1,0,0 0,1,0 1,0,0 1,0,0 0,1,0", "-outside|frame 2 0,0,0 1,0,0 0,1,0 1e9,0,0 1,0,0 0,1,0", "+frame 2 0,0,0 1,0,0 0,1,0 9,0,0 1,0,0 0,1,0", "+undo", "+redo"]]},
        "what the Geometry.Transform node does in the application (its coordinate system type, handedness and non-orthogonal systems)", "Geometry.Transform")
    row("2065", "the transform utilities of the element document",
        "Dino 8 offers four transform utilities on the elements of its element document: copy and move by a vector, rotate about an axis line and mirror across a plane, each applied to a selection as one undoable step, with the copy forms returning the new ids in order; a pinned element refuses the in-place forms, and every form refuses with a message when the selection is bad or a result leaves the model limit.",
        {"c1": "move and copy by a vector, rotate in place and in copy mode and mirror in place and in copy mode, applied in turn to the same selection, give the points of the closed-form transforms and the next ids for the copies",
         "c2": "each of the four forms refuses an unknown id, an empty selection and an element with no position, with a message and no change",
         "c3": "each form is one undo step: undo and redo walk the five commands back and forth, and a pinned element refuses move, rotate and mirror in place but not their copy forms"},
        {"c1": [G + ["+copy 1,2 1,1,1 1 0", "+move 7 0,0,5 0", "+rotate 7,8 0,0,0 0,0,1 90 1", "+mirror 9,10 0,0,0 0,1,0 1", "+rotate 1 0,0,0 0,1,0 30 0", "+mirror 2 1,0,0 1,0,0 0"]],
         "c2": [G + ["-no element|copy 9 1,0,0 1 0", "-nothing|copy none 1,0,0 1 0", "-no position|copy 5 1,0,0 1 0", "-no element|move 9 1,0,0 0", "-nothing|move none 1,0,0 0", "-no position|move 5 1,0,0 0",
                      "-no element|rotate 9 0,0,0 0,0,1 5 0", "-nothing|rotate none 0,0,0 0,0,1 5 0", "-no position|rotate 5 0,0,0 0,0,1 5 0", "-no element|mirror 9 0,0,0 1,0,0 0", "-nothing|mirror none 0,0,0 1,0,0 0", "-no position|mirror 5 0,0,0 1,0,0 0"]],
         "c3": [G + ["+copy 1 1,0,0 1 0", "+move 1 0,1,0 0", "+rotate 2 0,0,0 0,0,1 90 0", "+mirror 3 0,0,0 1,0,0 0", "+undo", "+undo", "+undo", "+undo", "+redo", "+redo", "+pin 1,2", "-pinned|move 1 1,0,0 0", "-pinned|rotate 2 0,0,0 0,0,1 5 0", "-pinned|mirror 1 0,0,0 1,0,0 0", "+rotate 1 0,0,0 0,0,1 5 1", "+mirror 1 0,0,0 1,0,0 1", "+copy 1,2 1,0,0 1 0"]]},
        "what the transform utilities of the application's programming interface do (their types, transactions, hosted-element and join behaviour)", "ElementTransformUtils")
    # 0803 displace
    row("0803", "the command Displace Elements of the element document",
        "Dino 8 displaces selected elements of its element document for display: the shown points are the model points plus a displacement vector that replaces any earlier one (a zero vector clears it), the model points, ids and measures never change, pinned elements can be displaced, and a position-less or unknown element, an empty selection or a vector outside the model limit refuses with a message; undo restores the earlier displacement.",
        {"c1": "after displacing, the shown points equal model point + vector for each point of the selected elements, other elements show no displacement, and the model points and measures are unchanged",
         "c2": "a second displacement replaces the first (it does not add to it), and a zero vector clears it",
         "c3": "pinned elements can be displaced; refusals for no position, unknown id, empty selection and a vector outside the model limit give a message and change nothing",
         "c4": "undo restores the earlier displacement, redo applies it again, and moving the model points afterwards keeps the displacement"},
        {"c1": [FIX2 + ["+displace 1,2 0,0,5", "+displace 3 -1,2.5,0"]],
         "c2": [FIX2 + ["+displace 1 0,0,5", "+displace 1 1,1,0", "+displace 1 0,0,0"]],
         "c3": [FIX2 + ["+pin 1", "+displace 1 3,0,0", "-no position|displace 5 1,0,0", "-no element|displace 9 1,0,0", "-nothing|displace none 1,0,0", "-outside|displace 1 2e9,0,0"]],
         "c4": [FIX2 + ["+displace 1,2 0,0,5", "+displace 1 7,7,7", "+undo", "+redo", "+undo", "+undo", "+displace 3 1,0,0", "+move 3 10,0,0 0"]]},
        "what the Displace Elements tool does in the application (displacement sets, path lines, view dependence and its UI)", "Displace Elements")
    # project rows
    P0 = ["+create point 1,0,0", "+create line 0,0,0 4,0,0", "+create cylinder 2,2,0 1 2", "+create level 3.5"]
    row("0520", "the command Rotate True North of the element document",
        "Dino 8 turns the true north of its element document by a typed angle from -360 to 360 degrees: the stored true north angle becomes the sum brought into the range above -180 up to 180, no element changes, an angle of magnitude above 360 refuses with a message, a turn that changes nothing adds no undo step, and undo restores the earlier angle.",
        {"c1": "the true north angle adds up over turns and wraps into (-180, 180]: turns of 30, 170, -20, 200, -360 and 180 give the closed-form angles, with exactly 180 kept as 180 and -180 mapped to 180",
         "c2": "elements, base point and project north angle are unchanged by the turn",
         "c3": "angles 360 and -360 are accepted and 360.5 and -361 refused with a message naming the angle; a turn of 0 adds no undo step",
         "c4": "undo restores the earlier angle and redo applies the turn again"},
        {"c1": [["+truenorth 30", "+truenorth 170", "+truenorth -20", "+truenorth 200", "+truenorth -360", "+truenorth 180", "+truenorth 180", "+truenorth -180", "+truenorth -180"], ["+truenorth 179.5", "+truenorth 0.4", "+truenorth 0.1", "+truenorth 0.5", "+truenorth -0.5", "+truenorth -359.5", "+truenorth 0.5", "+truenorth -0.5", "+truenorth -179.5", "+truenorth -0.4", "+truenorth 0.4", "+truenorth 0.1", "+truenorth -0.1", "+truenorth 360", "+truenorth 1", "+reload", "+truenorth -1"]],
         "c2": [P0 + ["+truenorth 45", "+projnorth 10", "+truenorth 90"]],
         "c3": [["+truenorth 360", "+truenorth -360", "-angle|truenorth 360.5", "-angle|truenorth -361", "-angle|truenorth nan", "+truenorth 0", "+truenorth 1e-300"]],
         "c4": [["+truenorth 50", "+truenorth 60", "+undo", "+redo", "+undo", "+undo", "-|undo"]]},
        "how the reference application defines true north and the survey point, its angle display and its project location dialog", "Rotate True North")
    row("0521", "the command Rotate Project North of the element document",
        "Dino 8 turns the whole model of its element document, pinned elements included, about the vertical line through the project base point by a typed angle from -360 to 360 degrees: every point's x and y turn counter-clockwise, z and measures stay, the project north angle adds up wrapped into (-180, 180], an angle of magnitude above 360 or a result outside the model limit refuses with a message, and undo restores the points and the angle.",
        {"c1": "all points turn about the base point (the origin and an off-origin base point) by several angles, pinned elements too, with z, measures and ids unchanged",
         "c2": "the project north angle adds up and wraps into (-180, 180] like the true north angle, and the true north angle is unchanged",
         "c3": "angles 360 and -360 are accepted and 360.5 and -361 refused with a message; a result outside the model limit refuses and changes nothing",
         "c4": "undo restores points and angle and redo turns again"},
        {"c1": [P0 + ["+pin 2", "+projnorth 90", "+basepoint 1,1,0", "+projnorth -30.5", "+projnorth 200", "+pinbase 1", "+reload"]],
         "c2": [P0 + ["+projnorth 170", "+projnorth 20", "+truenorth 15", "+projnorth -190", "+projnorth 180"]],
         "c3": [P0 + ["+projnorth 360", "+projnorth -360", "-angle|projnorth 360.5", "-angle|projnorth -361", "-angle|projnorth nan", "+create point 999999999,999999999,0", "-outside|projnorth 45", "+projnorth 0"]],
         "c4": [P0 + ["+projnorth 33", "+projnorth 44", "+undo", "+redo", "+undo", "+undo"]]},
        "how the reference application defines project north, its effect on views and annotations and its own dialogs", "Rotate Project North")
    row("0529", "the command Relocate Project of the element document",
        "Dino 8 relocates the whole model of its element document by a vector: every point of every element, pinned ones included, and the project base point move by the vector, measures stay, a pinned base point, a vector or a result outside the model limit refuses with a message, and undo restores everything.",
        {"c1": "all points of all elements (pinned ones too) and the base point move by the vector, ids and measures stay, and relocating on an empty document moves the base point only",
         "c2": "a pinned base point refuses the relocation with a message naming the pin and nothing moves, and unpinning allows it again",
         "c3": "a vector or a result outside the model limit refuses with a message and changes nothing; a result of exactly 1e9 in size is accepted",
         "c4": "undo restores the points and the base point and redo relocates again; a zero vector adds no undo step"},
        {"c1": [["+relocate 1,2,3"] + P0 + ["+pin 1", "+relocate -0.5,10,0.25", "+basepoint 5,5,5", "+relocate 0,0,1"]],
         "c2": [P0 + ["+pinbase 1", "-pinned|relocate 1,0,0", "+pinbase 0", "+relocate 1,0,0"]],
         "c3": [P0 + ["+create point 999999999,0,0", "-outside|relocate 2,0,0", "+relocate 1,0,0", "-outside|relocate 0.5,0,0", "-outside|relocate 2e9,0,0", "+relocate 0,0,0"], P0 + ["+basepoint 999999999,0,0", "-outside|relocate 2,0,0", "+relocate 1,0,0"]],
         "c4": [P0 + ["+relocate 3,0,0", "+relocate 0,4,0", "+undo", "+redo", "+undo", "+undo"]]},
        "how the reference application relocates a project relative to a survey point and shared coordinates, and its own dialogs", "Relocate Project")
    row("0533", "the command Pin Project Base Point of the element document",
        "Dino 8 pins the project base point of its element document so that it cannot be moved: a pinned base point refuses setting a new base point and relocating the project with a message naming the pin, an unpinned one accepts both, pinning twice adds no undo step, pinning does not alter elements, and undo restores the earlier pin state.",
        {"c1": "with the base point pinned, setting the base point and relocating the project are refused with a message naming the pin and nothing changes",
         "c2": "after unpinning, both work again, and a base point outside the model limit is refused with a message either way",
         "c3": "pinning an already pinned base point or unpinning a free one adds no undo step, and undo and redo restore the pin state",
         "c4": "pinning leaves every element, the angles and the base point as they were"},
        {"c1": [P0 + ["+basepoint 1,2,3", "+pinbase 1", "-pinned|basepoint 4,5,6", "-pinned|relocate 1,1,1", "+rotate 1 0,0,0 0,0,1 90 0", "+projnorth 45"]],
         "c2": [P0 + ["+pinbase 1", "+pinbase 0", "+basepoint 7,8,9", "+relocate 1,0,0", "-outside|basepoint 2e9,0,0", "-outside|basepoint 0,1000000001,0"]],
         "c3": [P0 + ["+pinbase 0", "+pinbase 1", "+pinbase 1", "+undo", "+redo", "+undo", "+undo", "+basepoint 1,1,1"]],
         "c4": [P0 + ["+truenorth 20", "+basepoint 1,1,1", "+pinbase 1"]]},
        "how the reference application pins its base and survey points, the shared coordinates they define and its own warnings", "Pin Project Base Point")
    return R


# --------------------------------------------------------------------------------------------- rows and emission
def all_rows():
    rows = []
    for code, kind, what, dyn in CREATE_ROWS:
        r = create_row(code, kind, what, dyn)
        r["clauses"]["c5"] = "text loaded back with a fault (wrong header, missing counter or project line, element id not below the counter, repeated id, unknown kind, bad flag, a group or reference that does not exist, a wrong count, an unknown line) is refused with a message and the document and its undo list stay as they were, while blank lines in good text are ignored"
        r["cases"]["c5"] = []
        if kind == "level":
            r["cases"]["c2"].append(["-unknown kind|create zzz 1"])
        rows.append(r)
    rows.extend(edit_rows())
    return rows


def camel(s):
    out = []
    for part in s.replace(".", " ").replace(":", " ").replace("-", " ").split():
        out.append(part[0].upper() + part[1:])
    return "".join(out)


def finish(rows):
    seen = set()
    for r in rows:
        r["test"] = "FamCensusSixtyOne" + camel(r["dyn"])
        assert r["test"] not in seen, r["test"]
        seen.add(r["test"])
    rows.sort(key=lambda r: r["suffix"])
    for i, r in enumerate(rows):
        r["split"] = "D8-REVIT-SPLITB-%d" % (SPLIT0 + i)
        assert set(r["cases"]) == set(r["clauses"]), r["id"]
    return rows


def emit(rows):
    D = ["// GENERATED by tools/xo/family_harness/gen_censussixtyone.py - do not edit; regenerate with the script.",
         "// Case tables of the census61 family: every line of every script is followed by the whole document state computed by the Python model.",
         "#pragma once", "", "#include <vector>", "", '#include "../fam_censussixtyone_types.h"', "", "namespace fam_censussixtyone {", "",
         "inline const std::vector<Case> k_cases = {"]
    ncase = 0
    for r in rows:
        for cl in sorted(r["cases"]):
            for script in r["cases"][cl]:
                tr = trace(script)
                D.append("    {%s, %s, {" % (q(r["id"]), q(cl)))
                for ln, st in tr:
                    D.append("        {%s, %s}," % (q(ln), q(st)))
                D.append("    }},")
                ncase += 1
    D.append("};")
    D.append("")
    D.append("}  // namespace fam_censussixtyone")
    T = ["// GENERATED by tools/xo/family_harness/gen_censussixtyone.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_censussixtyone_data.h through fam_censussixtyone_support.h.",
         '#include "data/fam_censussixtyone_data.h"', '#include "fam_censussixtyone_support.h"', '#include "test_registry.h"', ""]
    for r in rows:
        T.append("D8_EXTRA_TEST(%s) {" % r["test"])
        for cl in sorted(r["clauses"]):
            T.append("  // clause: %s %s" % (r["id"], cl))
            if cl == "c5":
                T.append('  fam_censussixtyone::CheckLoadFaults("%s");' % r["id"])
            else:
                T.append('  fam_censussixtyone::RunClause("%s", "%s");' % (r["id"], cl))
        T.append("}")
        T.append("")
    return "\n".join(D) + "\n", "\n".join(T) + "\n", ncase


TOL = {"class": "ABS", "threshold": "every coordinate, number and measure compared with an absolute error of 1e-9 times the larger of 1 and the value (a 0.1 percent error in any formula term is caught); ids, counts, flags, names, group ids, undo depths and every refusal compared exactly, with the refusal message required to hold the named cause"}


def rows_json(rows):
    out = []
    for r in rows:
        split = r["split"]
        notes = ("P2 census61 2026-12-31: test extra::%s in dino8-kernel/tests/extra/fam_censussixtyone_tests.cpp, tables from tools/xo/family_harness/gen_censussixtyone.py "
                 "(oracle: censussixtyone_model.py, a separately written Python model of the element kinds, the transforms by quaternion and reflection matrix and frame matrices, closed-form measures and an undo journal; "
                 "traces compare the whole document after every script line); clauses %s all asserted; narrowed to %s, remainder in open row %s") % (r["test"], ", ".join(sorted(r["clauses"])), r["op"], split)
        out.append({"id": r["id"], "split_id": split, "test": "extra::" + r["test"], "program": PROG, "op": r["op"], "statement": r["statement"],
                    "corpus": "fam_censussixtyone_tests.cpp: %s run through %d script%s of the element document, each line compared with the model's whole document state" % (
                        r["op"], sum(len(v) for v in r["cases"].values()), "s" if sum(len(v) for v in r["cases"].values()) != 1 else ""),
                    "tolerance": TOL, "clauses": [{"id": c, "text": r["clauses"][c]} for c in sorted(r["clauses"])], "rest": r["rest"], "notes": notes})
    return out


def main():
    rows = finish(all_rows())
    data, tests, ncase = emit(rows)
    outs = {
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censussixtyone_data.h"): data,
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censussixtyone_tests.cpp"): tests,
        os.path.join(ROOT, "tools", "xo", "family_harness", "censussixtyone_rows.json"): json.dumps(rows_json(rows), indent=1, ensure_ascii=False) + "\n",
    }
    bad = 0
    for p, txt in outs.items():
        if "--check" in sys.argv:
            if not os.path.exists(p) or open(p, encoding="utf-8").read() != txt:
                print("DIFFERS:", p)
                bad = 1
        else:
            os.makedirs(os.path.dirname(p), exist_ok=True)
            open(p, "w", encoding="utf-8", newline="\n").write(txt)
            print("wrote", os.path.relpath(p, ROOT))
    print("rows", len(rows), "scripts", ncase)
    sys.exit(bad)


if __name__ == "__main__":
    main()
