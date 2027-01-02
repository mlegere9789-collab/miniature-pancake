#!/usr/bin/env python3
"""Independent oracle for the CADNEXT batch (residual drafting rows of the cad-2d split family and two room/stair rows of the Revit split family).

Writes dino8-kernel/tests/extra/data/sq29_cadnext_data.h.  Nothing here calls the repository: every expected value is computed from public
mathematics (rotation by unit quaternions, the eigenvalues of the Gram matrix of a 2 x 2 map, the polar and bearing conventions of surveying,
exact rational arithmetic for risers, printf-style zero padding).  Python 3.9, standard library only.

    python3 tools/xo/family_harness/gen_cadnext.py          # regenerate
    python3 tools/xo/family_harness/gen_cadnext.py --check  # fail when the committed file differs
"""
import math
import os
import random
import re
import sys
from fractions import Fraction as F

OUT = os.path.join(os.path.dirname(__file__), "..", "..", "..", "dino8-kernel", "tests", "extra", "data", "sq29_cadnext_data.h")


# ----------------------------------------------------------------------------------------------------------- formatting
def num(x):
    if isinstance(x, bool):
        return "true" if x else "false"
    if isinstance(x, int):
        return str(x)
    if isinstance(x, F):
        x = float(x)
    r = repr(float(x))
    if r in ("inf", "-inf", "nan"):
        raise ValueError(r)
    if "e" not in r and "." not in r:
        r += ".0"
    return r


def vec(xs):
    return "{" + ", ".join(num(x) for x in xs) + "}"


def s(text):
    return '"' + text.replace("\\", "\\\\").replace('"', '\\"') + '"'


def strs(xs):
    return "{" + ", ".join(s(x) for x in xs) + "}"


# ------------------------------------------------------------------------------------------- polar entry "distance<angle"
NUM = r"[+-]?(?:\d+\.?\d*|\.\d+)(?:E[+-]?\d+)?"
RE_DMS = re.compile(r"^(" + NUM + r")D(?:(" + NUM + r")'(?:(" + NUM + r')")?)?$')


def angle_deg(text, aunits):
    """Degrees counter-clockwise from east for an angle typed at a prompt, or None when it is not an angle.
    Rules (surveying and drafting convention): a bare number is read in the angle unit of the drawing (decimal degrees, degrees-minutes-seconds and
    surveyor's units read as degrees, 2 grads of 400 to the circle, 3 radians); suffix R radians, G grads, D degrees with optional minutes (') and
    seconds ("); a bearing N/S, an angle of 0 to 90 degrees, E/W turns into a direction counter-clockwise from east."""
    t = re.sub(r"\s+", "", text).upper()
    if not t:
        return None
    ns = ew = None
    if t[0] in "NS":
        if len(t) < 3 or t[-1] not in "EW":
            return None
        ns, ew, t = t[0], t[-1], t[1:-1]
    plain = False
    m = re.match(r"^(" + NUM + r")$", t)
    if m:
        plain, deg = True, float(m.group(1))
    elif re.match(r"^(" + NUM + r")R$", t):
        deg = math.degrees(float(t[:-1]))
    elif re.match(r"^(" + NUM + r")G$", t):
        deg = float(t[:-1]) * 360.0 / 400.0
    else:
        m = RE_DMS.match(t)
        if not m:
            return None
        d = float(m.group(1))
        sign = -1.0 if m.group(1).startswith("-") else 1.0
        deg = d
        if m.group(2) is not None:
            deg += sign * float(m.group(2)) / 60.0
        if m.group(3) is not None:
            deg += sign * float(m.group(3)) / 3600.0
    if ns:
        if not (0.0 <= deg <= 90.0):
            return None
        east = {("N", "E"): 90.0 - deg, ("N", "W"): 90.0 + deg, ("S", "W"): 270.0 - deg, ("S", "E"): 270.0 + deg}[(ns, ew)]
        return east
    if plain:
        if aunits == 2:
            deg = deg * 360.0 / 400.0
        elif aunits == 3:
            deg = math.degrees(deg)
    return deg


def polar_case(label, text, last=(0.0, 0.0), aunits=0, base_deg=0.0, angdir=0, expect_ok=None):
    """Oracle for ParsePolarEntry: text is [@] distance < angle."""
    t = text.strip()
    rel = t.startswith("@")
    if rel:
        t = t[1:].strip()
    ok, ex, ey = False, 0.0, 0.0
    if t.count("<") == 1:
        dtxt, atxt = t.split("<")
        dtxt = dtxt.strip()
        if re.match(r"^" + NUM.replace("E", "[eE]") + r"$", dtxt):
            dist = float(dtxt)
            d = angle_deg(atxt.strip(), aunits)
            if d is not None and math.isfinite(dist):
                rad = math.radians(base_deg) + (-1.0 if angdir == 1 else 1.0) * math.radians(d)
                ox, oy = last if rel else (0.0, 0.0)
                ok, ex, ey = True, ox + dist * math.cos(rad), oy + dist * math.sin(rad)
    if expect_ok is not None:
        assert ok == expect_ok, label
    return (label, text, last[0], last[1], aunits, math.radians(base_deg), angdir, ok, ex, ey)


POLAR = []
for args in [
    ("distance and angle from the origin, east", "5<0"),
    ("north", "10<90"),
    ("west", "2<180"),
    ("south by a negative angle", "3<-90"),
    ("thirty degrees", "4<30"),
    ("an absolute entry ignores the last point", "5<90", (10.0, 10.0)),
    ("an absolute entry with a last point far away", "7.5<45", (-123.0, 456.0)),
    ("relative entry from the last point", "@5<90", (1.0, 2.0)),
    ("relative entry at 210 degrees", "@6<210", (-3.0, 4.0)),
    ("relative entry of zero distance is the last point", "@0<33", (8.0, -9.0)),
    ("absolute entry of zero distance is the origin", "0<33", (8.0, -9.0)),
    ("a negative distance goes the opposite way", "-4<30"),
    ("a negative relative distance", "@-3<0", (2.0, 2.0)),
    ("blanks round the parts", "  7 < 30  "),
    ("blanks after the at sign and round the parts", "@  3  <  45 ", (1.0, 1.0)),
    ("an exponent in the distance", "1e1<0"),
    ("a fraction without a leading digit", ".5<90"),
    ("an angle of 360 is the same direction as 0", "2<360"),
    ("an angle beyond a turn", "2<450"),
    ("a fractional angle", "10<22.5"),
    ("decimal degrees with a d suffix", "3<45d"),
    ("degrees and minutes", "3<45d30'"),
    ("degrees, minutes and seconds", "3<45d30'15.5\""),
    ("negative degrees and minutes turn the other way", "3<-45d30'"),
    ("negative degrees, minutes and seconds", "3<-10d15'30\""),
    ("a negative zero degree keeps its sign for the minutes", "3<-0d30'"),
    ("radians suffix", "2<1r"),
    ("radians suffix in capitals", "2<3.141592653589793R"),
    ("grads suffix", "2<100g"),
    ("400 grads is a full turn", "2<400G"),
    ("bearing north east", "5<N30E"),
    ("bearing north west", "5<N30W"),
    ("bearing south west", "5<S30W"),
    ("bearing south east", "5<S30E"),
    ("bearing due north", "5<N0E"),
    ("bearing due east written north 90 east", "5<N90E"),
    ("bearing due south", "5<S0E"),
    ("bearing due west written south 90 west", "5<S90W"),
    ("bearing in lower case with blanks", "5 < n 45 w "),
    ("bearing with degrees and minutes", "5<N45d30'E"),
    ("bearing relative to the last point", "@2<S45E", (1.0, 1.0)),
    ("a bearing is not changed by the grad unit", "5<N30E", (0.0, 0.0), 2),
    ("a bearing is not changed by the radian unit", "5<S30W", (0.0, 0.0), 3),
    ("a plain number is grads when the angle unit is grads", "2<100", (0.0, 0.0), 2),
    ("a plain number is radians when the angle unit is radians", "2<1", (0.0, 0.0), 3),
    ("a plain number is degrees for degrees minutes seconds units", "2<30", (0.0, 0.0), 1),
    ("a plain number is degrees for surveyor's units", "2<30", (0.0, 0.0), 4),
    ("a suffix beats the angle unit", "2<90d", (0.0, 0.0), 3),
    ("the base direction turns angle zero to north", "5<0", (0.0, 0.0), 0, 90.0),
    ("the base direction adds to the typed angle", "5<30", (0.0, 0.0), 0, 90.0),
    ("a clockwise sense subtracts the angle", "5<30", (0.0, 0.0), 0, 0.0, 1),
    ("base direction north with a clockwise sense", "5<30", (0.0, 0.0), 0, 90.0, 1),
    ("base direction and clockwise sense on a relative entry", "@5<45", (3.0, 3.0), 0, 30.0, 1),
    ("base direction in grads", "5<100", (0.0, 0.0), 2, 45.0),
    ("leading blanks before the at sign", "   @5<90", (1.0, 2.0)),
    ("leading and trailing blanks round an absolute entry", "   5<90  ", (1.0, 2.0)),
]:
    POLAR.append(polar_case(*args))
# bearings and every suffix with a base direction and a clockwise sense, absolute and relative, in each angle unit of the drawing
for btxt in ["N30E", "S30W", "N0E", "N30W", "S30E", "N30dE", "N20d30'W", "S50gW", "N0.5rE"]:
    for au, base, ad in [(0, 90.0, 0), (0, 0.0, 1), (0, 45.0, 1), (2, 30.0, 0), (3, 20.0, 1)]:
        tag = "unit %d, base %g, %s" % (au, base, "clockwise" if ad else "counter-clockwise")
        POLAR.append(polar_case("bearing %s absolute, %s" % (btxt, tag), "4<" + btxt, (7.0, -3.0), au, base, ad))
        POLAR.append(polar_case("bearing %s relative, %s" % (btxt, tag), "@4<" + btxt, (7.0, -3.0), au, base, ad))
for atxt in ["30d", "45d30'", "-20d15'30\"", "100g", "-50g", "1r", "0.5R", "30"]:
    for au, base, ad in [(2, 0.0, 0), (3, 0.0, 0), (2, 40.0, 1), (3, 40.0, 1), (1, 40.0, 0), (4, 15.0, 1)]:
        tag = "unit %d, base %g, %s" % (au, base, "clockwise" if ad else "counter-clockwise")
        POLAR.append(polar_case("angle %s absolute, %s" % (atxt, tag), "3<" + atxt, (1.0, 1.0), au, base, ad))
        POLAR.append(polar_case("angle %s relative, %s" % (atxt, tag), "@3<" + atxt, (-2.0, 5.0), au, base, ad))
REFUSE = [
    ("no angle bracket", "5"), ("no distance", "<30"), ("no angle", "5<"), ("empty text", ""), ("only an at sign", "@"), ("at sign and bracket only", "@<"),
    ("a distance that is not a number", "a<30"), ("trailing letters on the distance", "5x<30"), ("an angle that is not an angle", "5<x"),
    ("two angle brackets", "5<30<40"), ("two angle brackets, relative", "@5<30<40"), ("a distance that is not finite", "1e999<0"), ("a double sign on the distance", "--5<0"),
    ("minutes without the apostrophe", "5<45d30"), ("seconds without the quote", "5<45d30'15"), ("something after the seconds", "5<45d30'15\"x"),
    ("a suffix that is not a unit", "5<45x"), ("radians suffix followed by more", "5<1rx"), ("grads suffix followed by more", "5<1gx"),
    ("a bearing that is too short", "5<NE"), ("a bearing that does not end in east or west", "5<N30"), ("a bearing that is not 0 to 90", "5<N90.5E"),
    ("a negative bearing angle", "5<N-5E"), ("a bearing with no angle", "5<N E"), ("a bearing starting with east", "5<E30N"),
    ("an angle that is only the radians suffix", "5<r"), ("an angle that is only the grads suffix", "5<g"), ("an angle that is only the degrees suffix", "5<d"),
    ("minutes that are only an apostrophe", "5<45d'"), ("minutes followed by something other than an apostrophe", "5<45d30x"), ("seconds that are only a quote", "5<45d30'\""),
    ("a second at sign", "@@5<30"), ("a comma point is not a polar entry", "3,4"),
]
for lab, txt in REFUSE:
    POLAR.append(polar_case("refused: " + lab, txt, expect_ok=False))


# ------------------------------------------------------------------------------------------------ rotation about a 3-D axis
def quat_rotate(p, q_pt, axis, deg):
    """Rotate p about the line through q_pt with the unit direction axis by deg (right-hand rule) using the unit quaternion q = (cos(t/2), sin(t/2) axis): v' = q v q*."""
    h = math.radians(deg) / 2.0
    w = math.cos(h)
    ux, uy, uz = (math.sin(h) * a for a in axis)
    vx, vy, vz = (p[i] - q_pt[i] for i in range(3))
    # t = 2 (u x v);  v' = v + w t + u x t
    tx, ty, tz = 2 * (uy * vz - uz * vy), 2 * (uz * vx - ux * vz), 2 * (ux * vy - uy * vx)
    rx = vx + w * tx + (uy * tz - uz * ty)
    ry = vy + w * ty + (uz * tx - ux * tz)
    rz = vz + w * tz + (ux * ty - uy * tx)
    return [q_pt[0] + rx, q_pt[1] + ry, q_pt[2] + rz]


def unit(v):
    n = math.sqrt(sum(c * c for c in v))
    return [c / n for c in v]


ROT3 = []


def add_rot(label, p, pt, axis, ref, new):
    turn = new - ref
    ROT3.append((label, p, pt, axis, ref, new, turn, quat_rotate(p, pt, axis, turn)))


add_rot("X axis through the origin, 90 degrees", [1, 2, 3], [0, 0, 0], [1, 0, 0], 0.0, 90.0)
add_rot("Y axis through the origin, 90 degrees", [1, 2, 3], [0, 0, 0], [0, 1, 0], 0.0, 90.0)
add_rot("Z axis through the origin, 90 degrees", [1, 2, 3], [0, 0, 0], [0, 0, 1], 0.0, 90.0)
add_rot("X axis through a point, 90 degrees", [4, 2, 3], [1, 5, -2], [1, 0, 0], 0.0, 90.0)
add_rot("Y axis through a point, 30 degrees", [4, 2, 3], [1, 5, -2], [0, 1, 0], 0.0, 30.0)
add_rot("Z axis through a point, 180 degrees", [4, 2, 3], [1, 5, -2], [0, 0, 1], 0.0, 180.0)
add_rot("Z axis through a point, 270 degrees", [4, 2, 3], [1, 5, -2], [0, 0, 1], 0.0, 270.0)
add_rot("negative angle turns the other way", [4, 2, 3], [1, 5, -2], [0, 0, 1], 0.0, -45.0)
add_rot("zero angle changes nothing", [4, 2, 3], [1, 5, -2], [0, 1, 0], 0.0, 0.0)
add_rot("a full turn comes back", [4, 2, 3], [1, 5, -2], [1, 0, 0], 0.0, 360.0)
add_rot("two full turns and a quarter", [4, 2, 3], [1, 5, -2], [0, 0, 1], 0.0, 810.0)
add_rot("a point on the axis stays", [1, 5, 7], [1, 5, -2], [0, 0, 1], 0.0, 77.0)
add_rot("a point on an oblique axis stays", [3, 3, 3], [0, 0, 0], unit([1, 1, 1]), 0.0, 123.0)
add_rot("the axis reversed turns the other way", [4, 2, 3], [1, 5, -2], [0, 0, -1], 0.0, 30.0)
add_rot("axis through two points, 3-4-5 in the YZ plane (from (1,1,1) to (1,4,5))", [2, 0, 6], [1, 1, 1], [0, 0.6, 0.8], 0.0, 90.0)
add_rot("axis through two points, 3-4-5 in the XY plane", [2, 0, 6], [-1, 2, 0], [0.6, 0.8, 0], 0.0, 60.0)
add_rot("axis along the diagonal of a cube", [1, 0, 0], [0, 0, 0], unit([1, 1, 1]), 0.0, 120.0)
add_rot("axis (1,2,2)/3 through a point", [5, -1, 2], [2, 2, 2], [1 / 3, 2 / 3, 2 / 3], 0.0, 40.0)
add_rot("axis (2,3,6)/7 through a point", [5, -1, 2], [-3, 1, 0.5], [2 / 7, 3 / 7, 6 / 7], 0.0, -200.0)
add_rot("view direction looking down the Z axis", [3, 1, 0], [0, 0, 0], [0, 0, 1], 0.0, 90.0)
add_rot("view direction along the X axis turned toward the viewer", [0, 2, 5], [0, 0, 0], [-1, 0, 0], 0.0, 30.0)
add_rot("view direction at an angle", [1, 2, 3], [0.5, 0.5, 0.5], unit([0, -1, 1]), 0.0, 55.0)
add_rot("reference angle 30, new angle 120 turns 90", [1, 2, 3], [0, 0, 0], [0, 0, 1], 30.0, 120.0)
add_rot("reference angle 120, new angle 30 turns -90", [1, 2, 3], [0, 0, 0], [0, 0, 1], 120.0, 30.0)
add_rot("reference angle 45, new angle 45 turns nothing", [1, 2, 3], [0, 0, 0], [1, 0, 0], 45.0, 45.0)
add_rot("reference angle -20 about a tilted axis", [1, 2, 3], [1, 1, 1], unit([2, -1, 2]), -20.0, 70.0)
add_rot("reference angle 200 and new angle 10 about Y through a point", [4, 2, 3], [1, 5, -2], [0, 1, 0], 200.0, 10.0)
rng = random.Random(29001)
for k in range(40):
    ax = unit([rng.uniform(-1, 1), rng.uniform(-1, 1), rng.uniform(-1, 1)])
    p = [round(rng.uniform(-50, 50), 3) for _ in range(3)]
    q = [round(rng.uniform(-50, 50), 3) for _ in range(3)]
    ang = round(rng.uniform(-400, 400), 3)
    add_rot("seeded case %d: random axis, point and angle" % (k + 1), p, q, ax, 0.0, ang)

# ------------------------------------------------------------------------------------------------------------- CHPROP
LINETYPES = ["BYLAYER", "BYBLOCK", "CONTINUOUS", "DASHED", "Hidden2"]
MATERIALS = ["ByLayer", "ByBlock", "Global", "Brick"]
# The 24 standard lineweights in hundredths of a millimetre: the list of lineweight values published in the public DXF reference (0.00, 0.05, 0.09, 0.13, 0.15, 0.18,
# 0.20, 0.25, 0.30, 0.35, 0.40, 0.50, 0.53, 0.60, 0.70, 0.80, 0.90, 1.00, 1.06, 1.20, 1.40, 1.58, 2.00, 2.11 mm), written out here from that public list, not from the code under test.
LW_STD = [0, 5, 9, 13, 15, 18, 20, 25, 30, 35, 40, 50, 53, 60, 70, 80, 90, 100, 106, 120, 140, 158, 200, 211]
START = dict(linetype="CONTINUOUS", material="Global", ltscale=2.5, thickness=0.75, lw=50, transp=30, annot=False)
NUMRE = re.compile(r"^[+-]?(?:\d+\.?\d*|\.\d+)(?:[eE][+-]?\d+)?$")


def isnum(v):
    if not NUMRE.match(v):
        return False
    return math.isfinite(float(v))


def change(which, value, lw0=50, annot0=False):
    """Oracle of the properties option: returns (ok, state dict); the object starts with lineweight lw0 and annotative state annot0."""
    start = dict(START)
    start["lw"], start["annot"] = lw0, annot0
    st = dict(start)
    w = which.lower()
    up = value.upper()
    if w == "ltype":
        for l in LINETYPES:
            if l.upper() == up:
                st["linetype"] = l
                return True, st
    elif w == "ltscale":
        if isnum(value) and float(value) > 0:
            st["ltscale"] = float(value)
            return True, st
    elif w == "lweight":
        if up in ("BYLAYER", "BYBLOCK", "DEFAULT"):
            st["lw"] = {"BYLAYER": -1, "BYBLOCK": -2, "DEFAULT": -3}[up]
            return True, st
        if isnum(value):
            h = int(F(value) * 100) if F(value) * 100 == int(F(value) * 100) else None
            if h is not None and h in LW_STD:
                st["lw"] = h
                return True, st
    elif w == "thickness":
        if isnum(value):
            st["thickness"] = float(value)
            return True, st
    elif w == "transparency":
        if up == "BYLAYER":
            st["transp"] = -1
            return True, st
        if up == "BYBLOCK":
            st["transp"] = -2
            return True, st
        if isnum(value) and float(value) == math.floor(float(value)) and 0 <= float(value) <= 90:
            st["transp"] = int(float(value))
            return True, st
    elif w == "material":
        for m in MATERIALS:
            if m.upper() == up:
                st["material"] = m
                return True, st
    elif w == "annotative":
        if up in ("YES", "Y"):
            st["annot"] = True
            return True, st
        if up in ("NO", "N"):
            st["annot"] = False
            return True, st
    return False, start


CHP = []
CHP_CASES = [
    ("LType", "DASHED"), ("LType", "dashed"), ("LTYPE", "hidden2"), ("ltype", "Hidden2"), ("LType", "BYBLOCK"), ("LType", "bylayer"), ("LType", "Continuous"),
    ("LType", "DASHDOT"), ("LType", ""), ("LType", "DASHE"), ("LType", "DASHEDX"),
    ("ltScale", "0.5"), ("ltScale", "2"), ("ltscale", "1e-3"), ("ltScale", "1e-300"), ("LTSCALE", "100"), ("ltScale", "0"), ("ltScale", "-1"), ("ltScale", "-1e-300"),
    ("ltScale", "abc"), ("ltScale", ""), ("ltScale", "2x"), ("ltScale", "nan"), ("ltScale", "inf"),
    ("LWeight", "0.25"), ("LWeight", "0"), ("LWeight", "2.11"), ("LWeight", "2.00"), ("LWeight", "0.05"), ("LWeight", "1.06"), ("LWeight", "0.53"), ("lweight", "0.7"),
    ("LWeight", "BYLAYER"), ("LWeight", "byblock"), ("LWeight", "Default"), ("LWeight", "2.12"), ("LWeight", "0.31"), ("LWeight", "0.04"), ("LWeight", "-0.01"),
    ("LWeight", "-0.25"), ("LWeight", "0.24"), ("LWeight", "abc"), ("LWeight", ""), ("LWeight", "3"),
    ("Thickness", "2.5"), ("Thickness", "-3.5"), ("Thickness", "0"), ("THICKNESS", "1e2"), ("Thickness", "abc"), ("Thickness", ""), ("Thickness", "inf"), ("Thickness", "1,5"),
    ("TRansparency", "50"), ("TRansparency", "0"), ("TRansparency", "90"), ("TRansparency", "1"), ("TRansparency", "91"), ("TRansparency", "-1"), ("TRansparency", "12.5"),
    ("TRansparency", "89"), ("TRansparency", "bylayer"), ("TRansparency", "ByBlock"), ("TRansparency", "abc"), ("TRansparency", ""), ("transparency", "100"),
    ("Material", "Brick"), ("Material", "brick"), ("MATERIAL", "BYBLOCK"), ("Material", "Global"), ("Material", "Stone"), ("Material", ""),
    ("Bogus", "1"), ("", "1"), ("lt", "DASHED"), ("ltype ", "DASHED"),
]
for which, value in CHP_CASES:
    CHP.append((which + "=" + value, which, value, 50, False) + change(which, value))
# every one of the 24 standard widths is accepted (two decimals) and its neighbours one hundredth above and below are refused; the object starts at 50, so the width 0.50 is
# typed on an object that starts at 25: a refusal or a no-op would then leave 25
for w in LW_STD:
    lw0 = 25 if w == 50 else 50
    txt = "%.2f" % (w / 100.0)
    CHP.append(("standard width " + txt + " from " + str(lw0), "LWeight", txt, lw0, False) + change("LWeight", txt, lw0))
    for nb in (w - 1, w + 1):
        if nb in LW_STD:
            continue
        ntxt = ("-%.2f" % (-nb / 100.0)) if nb < 0 else "%.2f" % (nb / 100.0)
        ok, st = change("LWeight", ntxt, lw0)
        assert not ok
        CHP.append(("width " + ntxt + " next to the standard " + txt + " is refused", "LWeight", ntxt, lw0, False, ok, st))
# annotative: the object starts annotative or not
for which, value, an0 in [("ANNotative", "Yes", False), ("ANNotative", "Y", False), ("annotative", "yes", False), ("ANNotative", "no", False), ("ANNotative", "N", False),
                          ("ANNotative", "Yes", True), ("ANNotative", "y", True), ("ANNotative", "no", True), ("ANNotative", "NO", True), ("ANNotative", "n", True), ("ANNotative", "N", True),
                          ("annotative", "No", True), ("ANNotative", "maybe", True), ("ANNotative", "true", True), ("ANNotative", "", True), ("ANNotative", "1", True), ("ANNotative", "ye", True),
                          ("ANNotative", "nope", True), ("ANNotative", "maybe", False), ("ANNotative", "true", False), ("ANNotative", "", False), ("ANNotative", "0", False)]:
    ok, st = change(which, value, 50, an0)
    CHP.append((which + "=" + value + " on an object that is " + ("" if an0 else "not ") + "annotative", which, value, 50, an0, ok, st))

# ----------------------------------------------------------------------------------------------------- ellipses (axes and arcs)
ELL = []  # label, centre, ex, ey, major, minor, dir (degrees in [0, 180))


def ell(label, a, b, theta, phi=0.0, mirror=False, c=(0.0, 0.0)):
    """The ellipse with semi-axes a >= b along the directions theta and theta + 90, parametrised from the phase phi:
    point(t) = c + a cos(t + phi) u + b sin(t + phi) v (mirrored: the sense of v reversed)."""
    th, ph = math.radians(theta), math.radians(phi)
    u, v = (math.cos(th), math.sin(th)), (-math.sin(th), math.cos(th))
    sg = -1.0 if mirror else 1.0
    ex = [a * math.cos(ph) * u[i] + sg * b * math.sin(ph) * v[i] for i in range(2)]
    ey = [-a * math.sin(ph) * u[i] + sg * b * math.cos(ph) * v[i] for i in range(2)]
    ELL.append((label, list(c), ex, ey, a, b, theta % 180.0))


ell("axes along x and y", 5, 2, 0)
ell("axes along y and x", 5, 2, 90)
ell("major axis at 30 degrees", 5, 2, 30)
ell("major axis at 60 degrees", 5, 2, 60)
ell("major axis at 120 degrees", 5, 2, 120)
ell("major axis at 150 degrees", 4, 1, 150)
ell("major axis at 179 degrees", 4, 1, 179)
ell("major axis at 1 degree", 4, 1, 1)
ell("major axis at 180 degrees is the direction 0", 3, 1.5, 180)
ell("major axis just under 180 degrees is not folded", 3, 1.5, 180 - 1e-7)
ell("major axis just over 0 degrees", 3, 1.5, 1e-7)
ell("a turned direction beyond 180 folds into 0 to 180", 3, 1.5, 200)
ell("a negative direction folds into 0 to 180", 3, 1.5, -20)
ell("start phase 90 degrees", 5, 2, 30, 90)
ell("start phase 37 degrees", 5, 2, 75, 37)
ell("start phase 200 degrees", 5, 2, 110, 200)
ell("start phase -50 degrees", 6, 2.5, 15, -50)
ell("mirrored sense", 5, 2, 30, 0, True)
ell("mirrored sense with phase", 5, 2, 130, 63, True)
ell("centre elsewhere", 5, 2, 40, 10, False, (100.0, -50.0))
ell("a thin ellipse", 10, 0.1, 55)
ell("a very elongated ellipse", 1000, 1, 12)
ell("a flat ellipse (a segment)", 5, 0, 70)
ell("semi-axes close in size", 2.0, 1.99, 33)
ell("unit-ish semi-axes", 1.0, 0.5, 45)
ell("big and shifted phase", 250, 120, 100, 123, True)

EXP = []  # label, rx(arc centre), ... see below


def explode(label, kind, cx, cy, r, a0, a1, sx, sy, rot, ix, iy):
    """An arc (a0 to a1 degrees counter-clockwise) or circle of radius r about (cx, cy) in a block placed with scale (sx, sy), rotation rot and insertion (ix, iy):
    the placed figure is the image of the original under p -> R(rot) diag(sx, sy) p + insertion, so the exploded ellipse arc runs from the image of the start point to
    the image of the end point over the same sweep, and its semi-axes are the singular values of the 2 x 2 map times r (square roots of the eigenvalues of M M^T)."""
    cs, sn = math.cos(math.radians(rot)), math.sin(math.radians(rot))
    M = [[cs * sx, -sn * sy], [sn * sx, cs * sy]]

    def img(p):
        return [M[0][0] * p[0] + M[0][1] * p[1] + ix, M[1][0] * p[0] + M[1][1] * p[1] + iy]

    full = kind == "circle"
    start = [cx + r * math.cos(math.radians(0 if full else a0)), cy + r * math.sin(math.radians(0 if full else a0))]
    if full:
        sweep = 2 * math.pi
        end = start
    else:
        sw = (a1 - a0) % 360.0
        sweep = math.radians(sw if sw > 0 else 360.0)
        end = [cx + r * math.cos(math.radians(a1)), cy + r * math.sin(math.radians(a1))]
    g = [[sum(M[i][k] * M[j][k] for k in range(2)) for j in range(2)] for i in range(2)]  # M M^T
    tr, det = g[0][0] + g[1][1], g[0][0] * g[1][1] - g[0][1] * g[1][0]
    disc = math.sqrt(max(tr * tr / 4 - det, 0.0))
    major, minor = r * math.sqrt(tr / 2 + disc), r * math.sqrt(max(tr / 2 - disc, 0.0))
    direction = (0.5 * math.degrees(math.atan2(2 * g[0][1], g[0][0] - g[1][1]))) % 180.0
    if major - minor < 1e-6 * major:
        direction = -1.0  # a circle to within rounding has no major axis direction: not checked
    EXP.append((label, kind == "circle", cx, cy, r, a0, a1, sx, sy, rot, ix, iy, img([cx, cy]), img(start), img(end), sweep, major, minor, direction))


explode("quarter arc scaled (2, 1)", "arc", 0, 0, 1, 0, 90, 2, 1, 0, 0, 0)
explode("quarter arc scaled (2, 1) and turned 90", "arc", 0, 0, 1, 0, 90, 2, 1, 90, 0, 0)
explode("arc from 30 to 200 scaled (3, 1.5) turned 25 and moved", "arc", 1, 2, 4, 30, 200, 3, 1.5, 25, 10, -5)
explode("an arc through the zero direction (300 to 40)", "arc", 0, 0, 2, 300, 40, 1, 3, 0, 0, 0)
explode("an arc through the zero direction turned 70", "arc", -2, 1, 2, 300, 40, 1, 3, 70, 3, 3)
explode("scale (1, 2) with the arc centre away from the origin", "arc", 5, -3, 2, 10, 100, 1, 2, 0, 0, 0)
explode("mirrored in x: scale (-2, 1)", "arc", 1, 1, 3, 20, 140, -2, 1, 0, 0, 0)
explode("mirrored in y: scale (2, -1) turned 40", "arc", 1, 1, 3, 20, 140, 2, -1, 40, 7, 8)
explode("both negative: scale (-3, -1) turned -30", "arc", 2, 0, 3, 200, 330, -3, -1, -30, 0, 1)
explode("a nearly full arc", "arc", 0, 0, 1, 10, 5, 2, 1, 15, 0, 0)
explode("an arc of equal start and end angle is a full turn", "arc", 0, 0, 1, 45, 45, 2, 1, 0, 0, 0)
explode("scales that differ by 5e-12 are unequal: an ellipse, not an arc", "arc", 0, 0, 1, 20, 100, 1, 1.000000000005, 0, 0, 0)
explode("a circle scaled (4, 2)", "circle", 0, 0, 3, 0, 0, 4, 2, 0, 0, 0)
explode("a circle scaled (4, 2) turned 35 and moved", "circle", 1, -1, 3, 0, 0, 4, 2, 35, 6, 6)
explode("a circle scaled (1, 5) mirrored", "circle", 2, 2, 1, 0, 0, 1, -5, 12, 0, 0)
explode("a circle scaled (0.5, 0.25) turned 120", "circle", 0, 0, 8, 0, 0, 0.5, 0.25, 120, 0, 0)
explode("arc with a skew from turn and unequal scale (2.5, 0.5) at 80", "arc", 0.5, 0.5, 2, 80, 260, 2.5, 0.5, 80, -4, 4)

EQ = []  # equal scales keep an arc or a circle: label, circle, centre, radius, a0, a1, sx, sy, rot, insert, then the expected centre, radius and the arc angles in degrees (0 to 360)


def equal(label, circle, cx, cy, r, a0, a1, sx, sy, rot, ix, iy):
    """The image of the figure under p -> R(rot) diag(sx, sy) p + insertion with |sx| = |sy| (to within 1e-12) is a similarity: the centre goes to the image of the
    centre, the radius to r |sx|; an arc keeps its sweep: its end points are the images of the old ones, and a mirror (sx sy < 0) reverses the sense, so the image of
    the old end point starts the new arc.  The angles of the new arc are read off the images of the end points about the new centre."""
    cs, sn = math.cos(math.radians(rot)), math.sin(math.radians(rot))
    M = [[cs * sx, -sn * sy], [sn * sx, cs * sy]]

    def img(p):
        return [M[0][0] * p[0] + M[0][1] * p[1] + ix, M[1][0] * p[0] + M[1][1] * p[1] + iy]

    c2 = img([cx, cy])
    p0 = img([cx + r * math.cos(math.radians(a0)), cy + r * math.sin(math.radians(a0))])
    p1 = img([cx + r * math.cos(math.radians(a1)), cy + r * math.sin(math.radians(a1))])
    ang = lambda p: math.degrees(math.atan2(p[1] - c2[1], p[0] - c2[0])) % 360.0
    mirrored = sx * sy < 0
    n0, n1 = (ang(p1), ang(p0)) if mirrored else (ang(p0), ang(p1))
    EQ.append((label, circle, cx, cy, r, a0, a1, sx, sy, rot, ix, iy, c2, r * abs(sx), n0, n1))


for lab, circ, a0, a1, sx, sy in [("arc, scale (2, 2)", False, 20, 100, 2, 2), ("arc, scale (2, -2) mirrored", False, 20, 100, 2, -2), ("arc, scale (-3, 3)", False, 200, 330, -3, 3),
                                  ("arc, scale (-1, -1)", False, 10, 50, -1, -1), ("circle, scale (2, 2)", True, 0, 0, 2, 2), ("circle, scale (-2, 2) mirrored", True, 0, 0, -2, 2),
                                  ("arc, scales that differ by 5e-13 are equal", False, 20, 100, 1, 1.0000000000005)]:
    equal(lab, circ, 0, 0, 1, a0, a1, sx, sy, 0, 0, 0)
for sx, sy in [(2, 2), (2, -2), (-2, 2), (-2, -2), (0.5, 0.5), (1, -1), (3, 3.0000000000005)]:
    for a0, a1 in [(20, 100), (300, 40), (200, 330), (0, 270)]:
        for rot in (0, 35, -70, 200):
            equal("arc %d to %d, scale (%g, %g), turn %d, centre away from the origin" % (a0, a1, sx, sy, rot), False, 1.5, -2.0, 2.5, a0, a1, sx, sy, rot, 3.0, -4.0)
    for rot in (0, 35, -70):
        equal("circle, scale (%g, %g), turn %d, centre away from the origin" % (sx, sy, rot), True, -1.5, 2.0, 2.5, 0, 0, sx, sy, rot, -3.0, 4.0)

# ------------------------------------------------------------------------------------------------------------ stair risers
STAIR = []


def stairs(label, heights, base, lo, hi):
    """Each level keeps the base riser count while its riser is within [lo, hi] (a slack of 1e-12 for rounding), otherwise gets the smallest
    count whose riser does not exceed hi (a slack of 1e-9 on the quotient); the risers then divide the level height equally."""
    H = [F(h) for h in heights]
    lo_f, hi_f = F(lo), F(hi)
    eps, eps9 = F(1, 10 ** 12), F(1, 10 ** 9)
    out = []
    for h in H:
        r = h / base
        if r > hi_f + eps or r < lo_f - eps:
            q = h / hi_f
            n = -((-(q - eps9).numerator) // (q - eps9).denominator)  # ceil
        else:
            n = base
        out.append((n, float(h / n)))
    STAIR.append((label, [float(h) for h in H], base, float(lo_f), float(hi_f), out))


stairs("three levels, base 17, range 0.15 to 0.19", ["3.0", "3.0", "3.2"], 17, "0.15", "0.19")
stairs("a low level is recomputed", ["3.0", "2.7", "1.4"], 17, "0.15", "0.19")
stairs("a tall level is recomputed upward", ["3.4", "3.5", "4.5"], 17, "0.15", "0.19")
stairs("the riser exactly at the largest limit is kept", ["3.04"], 16, "0.15", "0.19")
stairs("the riser exactly at the smallest limit is kept", ["2.4"], 16, "0.15", "0.19")
stairs("a riser just above the largest limit is recomputed", ["3.0401"], 16, "0.15", "0.19")
stairs("a riser just below the smallest limit is recomputed", ["2.399"], 16, "0.15", "0.19")
stairs("a riser 0.5e-12 above the largest limit counts as at it", ["3.040000000008"], 16, "0.15", "0.19")
stairs("a riser 0.5e-12 below the smallest limit counts as at it", ["2.399999999992"], 16, "0.15", "0.19")
stairs("a riser 2e-12 below the smallest limit is recomputed", ["2.399999999968"], 16, "0.15", "0.19")
stairs("recompute: quotient 5e-10 above a whole count rounds down", ["3.0000000001"], 12, "0.19", "0.2")
stairs("recompute: quotient 2e-9 above a whole count rounds up", ["3.0000000004"], 12, "0.19", "0.2")
stairs("recompute: quotient exactly a whole count", ["3.0"], 12, "0.19", "0.2")
stairs("recompute: quotient 0.9e-9 above a whole count rounds down", ["3.00000000018"], 12, "0.19", "0.2")
stairs("recompute: quotient 1.1e-9 above a whole count rounds up", ["3.00000000022"], 12, "0.19", "0.2")
stairs("recompute: quotient 0.9e-9 above a whole count rounds down, other limits", ["4.00000000018"], 10, "0.1", "0.2")
stairs("recompute: quotient 1.1e-9 above a whole count rounds up, other limits", ["4.00000000022"], 10, "0.1", "0.2")
stairs("recompute: quotient 5e-10 above a whole count rounds down, other height", ["4.0000000001"], 10, "0.1", "0.2")
stairs("changing one level height leaves the others alone (before)", ["3.0", "3.0", "3.0"], 17, "0.15", "0.19")
stairs("changing one level height leaves the others alone (after)", ["3.0", "3.6", "3.0"], 17, "0.15", "0.19")
stairs("no levels", [], 17, "0.15", "0.19")
stairs("one level", ["3.3"], 18, "0.15", "0.19")
stairs("tiny risers: a riser 1e-13 above the largest is at it", ["0.01000000001"], 100, "0.00005", "0.0001")
stairs("tiny risers: a riser 2e-9 above the largest is recomputed", ["0.0100000002"], 100, "0.00005", "0.0001")
# base 128 (a power of two) keeps h / 128 exact, so the riser is exactly the double that the code compares with the limit plus or minus its slack
H_HI, H_LO = 128 * (0.0001 + 1e-12), 128 * (0.00005 - 1e-12)
STAIR.append(("a riser exactly the slack above the largest (as a double) is kept", [H_HI], 128, 0.00005, 0.0001, [(128, H_HI / 128)]))
STAIR.append(("a riser exactly the slack below the smallest (as a double) is kept", [H_LO], 128, 0.00005, 0.0001, [(128, H_LO / 128)]))
stairs("a base of one riser per level is recomputed", ["2.7"], 1, "0.1", "0.18")
for base, lo, hi in [(16, "0.15", "0.19"), (14, "0.1", "0.2"), (20, "0.14", "0.18")]:
    stairs("sweep of heights 2.00 to 6.00 in steps of 0.01, base %d" % base, ["%d.%02d" % (k // 100, k % 100) for k in range(200, 601)], base, lo, hi)

# ----------------------------------------------------------------------------------------------------------- room numbers
NUMBERING = []


def numbering(label, prefix, suffix, start, step, digits, count, in_use):
    out, n = [], start
    while len(out) < count:
        t = prefix + ("%0*d" % (digits, n)) + suffix
        n += step if step > 0 else 1
        if t in in_use:
            continue
        out.append(t)
    NUMBERING.append((label, prefix, suffix, start, step, digits, count, sorted(in_use), out))


numbering("plain sequence from 1", "", "", 1, 1, 1, 5, [])
numbering("three digits from 101", "", "", 101, 1, 3, 6, [])
numbering("zero padded to four digits", "", "", 7, 1, 4, 4, [])
numbering("prefix and suffix", "R-", "-N", 1, 1, 2, 4, [])
numbering("a step of 10", "", "", 100, 10, 3, 5, [])
numbering("a step of 5 with a prefix", "A", "", 5, 5, 3, 4, [])
numbering("numbers wider than the digit count are not truncated", "", "", 998, 1, 2, 5, [])
numbering("a wide start is not truncated", "L", "", 12345, 1, 2, 3, [])
numbering("digits of zero means no padding", "", "", 3, 1, 0, 3, [])
numbering("start at zero", "", "", 0, 1, 3, 3, [])
numbering("hand typed numbers are skipped", "", "", 101, 1, 3, 5, ["101", "103"])
numbering("hand typed numbers are skipped with a step", "", "", 10, 10, 3, 4, ["020", "030"])
numbering("a hand typed number with the prefix is skipped", "R", "", 1, 1, 2, 4, ["R02"])
numbering("a hand typed number without the prefix is not a clash", "R", "", 1, 1, 2, 3, ["02"])
numbering("a hand typed number with a different suffix is not a clash", "", "a", 1, 1, 1, 3, ["2b", "2"])
numbering("a hand typed number below the start does not matter", "", "", 5, 1, 2, 3, ["01", "04"])
numbering("hand typed numbers far ahead are met later", "", "", 1, 1, 2, 6, ["04", "05"])
numbering("a run of numbers already taken is passed over", "", "", 1, 1, 1, 2, ["1", "2", "3", "4", "5", "6", "7", "8"])
numbering("a step of zero advances by one", "", "", 1, 0, 2, 4, [])
numbering("a negative step advances by one", "", "", 1, -3, 2, 4, [])
numbering("no rooms", "", "", 1, 1, 3, 0, [])
numbering("partition level 1 starts at 101", "", "", 101, 1, 3, 4, ["102"])
numbering("partition level 2 starts at 201", "", "", 201, 1, 3, 4, ["102"])
numbering("renumbering after a hand edit: the edited room now holds 103", "", "", 101, 1, 3, 4, ["103"])
numbering("renumbering after the edit is removed", "", "", 101, 1, 3, 4, [])
numbering("a long run with every seventh number taken", "N", "", 1, 3, 3, 120, ["N%03d" % k for k in range(1, 1200) if k % 7 == 0])
FORMATS = []
for prefix, suffix, start, step, digits, n in [("", "", 1, 1, 1, 5), ("", "", 1, 1, 3, 5), ("P", "S", 1, 1, 3, 42), ("", "", 1, 1, 2, 123), ("", "", 1, 1, 4, 0),
                                               ("", "", 1, 1, 0, 9), ("", "", 1, 1, 5, 99999), ("", "", 1, 1, 5, 100000), ("", "", 1, 1, 10, 2147483647),
                                               ("", "", 1, 1, 29, 5), ("", "", 1, 1, 30, 5), ("", "", 1, 1, 31, 7), ("", "", 1, 1, 32, 42), ("R", "x", 1, 1, 33, 123), ("", "", 1, 1, 40, 123),
                                               ("A-", "-Z", 1, 1, 64, 9), ("", "", 1, 1, 100, 1), ("", "", 1, 1, 31, 2147483647), ("", "", 1, 1, 32, 2147483647)]:
    FORMATS.append((prefix, suffix, digits, n, prefix + ("%0*d" % (digits, n)) + suffix))
numbering("padding of 30 digits", "", "", 1, 1, 30, 3, [])
numbering("padding of 31 digits", "", "", 1, 1, 31, 3, [])
numbering("padding of 32 digits", "N", "", 1, 1, 32, 3, [])
numbering("padding of 40 digits with a number in use", "", "x", 1, 1, 40, 3, ["%040dx" % 2])


# ----------------------------------------------------------------------------------------------------------------- emit
def emit():
    o = []
    w = o.append
    w("// GENERATED by tools/xo/family_harness/gen_cadnext.py - do not edit; regenerate with the script.")
    w("// Expected values of the CADNEXT batch, computed outside the C++ by closed forms (see the generator).")
    w("#pragma once")
    w("#include <string>")
    w("#include <vector>")
    w("")
    w("namespace sq29data {")
    w("using V = std::vector<double>;")
    w("struct PolarCase { const char* label; const char* text; double lx, ly; int aunits; double angbase; int angdir; bool ok; double ex, ey; };")
    w("struct Rot3Case { const char* label; V p, pt, axis; double ref, now, turn; V want; };")
    w("struct ChpCase { const char* label; const char* which; const char* value; int start_lw; bool start_annot; bool ok; const char* linetype; const char* material; double ltscale, thickness; int lw, transp; bool annot; };")
    w("struct EllCase { const char* label; V c, ex, ey; double major, minor, dir; };")
    w("struct ExpCase { const char* label; bool circle; double cx, cy, r, a0, a1, sx, sy, rot, ix, iy; V centre, start, end; double sweep, major, minor, dir; };")
    w("struct EqCase { const char* label; bool circle; double cx, cy, r, a0, a1, sx, sy, rot, ix, iy; V centre; double radius, n0, n1; };")
    w("struct RiserOut { int n; double riser; };")
    w("struct StairCase { const char* label; V heights; int base; double lo, hi; std::vector<RiserOut> out; };")
    w("struct NumCase { const char* label; const char* prefix; const char* suffix; int start, step, digits; int count; std::vector<std::string> in_use; std::vector<std::string> want; };")
    w("struct FmtCase { const char* prefix; const char* suffix; int digits; int n; const char* want; };")
    w("inline const std::vector<const char*> kLinetypes = %s;" % strs(LINETYPES))
    w("inline const std::vector<const char*> kMaterials = %s;" % strs(MATERIALS))
    w("inline const std::vector<PolarCase> kPolar = {")
    for lab, txt, lx, ly, au, ab, ad, ok, ex, ey in POLAR:
        w("  {%s, %s, %s, %s, %d, %s, %d, %s, %s, %s}," % (s(lab), s(txt), num(lx), num(ly), au, num(ab), ad, num(ok), num(ex), num(ey)))
    w("};")
    w("inline const std::vector<Rot3Case> kRot3 = {")
    for lab, p, pt, ax, ref, new, turn, want in ROT3:
        w("  {%s, %s, %s, %s, %s, %s, %s, %s}," % (s(lab), vec(p), vec(pt), vec(ax), num(ref), num(new), num(turn), vec(want)))
    w("};")
    w("inline const std::vector<ChpCase> kChp = {")
    for lab, which, value, lw0, an0, ok, st in CHP:
        w("  {%s, %s, %s, %d, %s, %s, %s, %s, %s, %s, %d, %d, %s}," % (s(lab), s(which), s(value), lw0, num(an0), num(ok), s(st["linetype"]), s(st["material"]), num(st["ltscale"]),
                                                                   num(st["thickness"]), st["lw"], st["transp"], num(st["annot"])))
    w("};")
    w("inline const std::vector<EllCase> kEll = {")
    for lab, c, ex, ey, a, b, d in ELL:
        w("  {%s, %s, %s, %s, %s, %s, %s}," % (s(lab), vec(c), vec(ex), vec(ey), num(a), num(b), num(d)))
    w("};")
    w("inline const std::vector<ExpCase> kExp = {")
    for lab, circ, cx, cy, r, a0, a1, sx, sy, rot, ix, iy, c2, s2, e2, sw, mj, mn, dr in EXP:
        w("  {%s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s}," % (
            s(lab), num(circ), num(cx), num(cy), num(r), num(a0), num(a1), num(sx), num(sy), num(rot), num(ix), num(iy), vec(c2), vec(s2), vec(e2), num(sw), num(mj), num(mn), num(dr)))
    w("};")
    w("inline const std::vector<EqCase> kEqual = {")
    for lab, circ, cx, cy, r, a0, a1, sx, sy, rot, ix, iy, c2, rad, n0, n1 in EQ:
        w("  {%s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s}," % (s(lab), num(circ), num(cx), num(cy), num(r), num(a0), num(a1), num(sx), num(sy), num(rot), num(ix), num(iy),
                                                                              vec(c2), num(rad), num(n0), num(n1)))
    w("};")
    w("inline const std::vector<StairCase> kStair = {")
    for lab, hs, base, lo, hi, out in STAIR:
        w("  {%s, %s, %d, %s, %s, {%s}}," % (s(lab), vec(hs), base, num(lo), num(hi), ", ".join("{%d, %s}" % (n, num(r)) for n, r in out)))
    w("};")
    w("inline const std::vector<NumCase> kNumbering = {")
    for lab, pre, suf, st, sp, dg, cnt, iu, out in NUMBERING:
        w("  {%s, %s, %s, %d, %d, %d, %d, %s, %s}," % (s(lab), s(pre), s(suf), st, sp, dg, cnt, strs(iu), strs(out)))
    w("};")
    w("inline const std::vector<FmtCase> kFormats = {")
    for pre, suf, dg, n, want in FORMATS:
        w("  {%s, %s, %d, %d, %s}," % (s(pre), s(suf), dg, n, s(want)))
    w("};")
    w("}  // namespace sq29data")
    return "\n".join(o) + "\n"


def main():
    text = emit()
    path = os.path.normpath(OUT)
    if "--check" in sys.argv:
        with open(path) as f:
            if f.read() != text:
                print("DIFFERS: " + path)
                sys.exit(1)
        print("ok: " + path)
        return
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w") as f:
        f.write(text)
    print("wrote %s (%d bytes); polar %d rot3 %d chp %d ell %d exp %d stair %d numbering %d formats %d" % (
        path, len(text), len(POLAR), len(ROT3), len(CHP), len(ELL), len(EXP), len(STAIR), len(NUMBERING), len(FORMATS)))


if __name__ == "__main__":
    main()
