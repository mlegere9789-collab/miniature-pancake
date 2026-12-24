#!/usr/bin/env python3
"""Oracle generator of the revit-census-bim family (lane census3): 30 Revit census rows of the bim-arch and bim-struct-mep factories whose feature the
kernel has, or now has, as a small closed-form function: curtain-grid layout rules, rebar set layout rules, structural load cases / combinations,
and the plane geometry behind the model-editing commands (mirror, rotate, array, scale, offset, arcs, polygons, corner, snaps).

Every expected value is computed here in pure Python (complex numbers, Fraction arithmetic, the standard maths module, closed forms) and never by
calling the C++ under test.  Outputs (byte-identical on every run):
  dino8-kernel/tests/extra/data/fam_revit_census_bim_data.h   tables
  dino8-kernel/tests/extra/fam_revit_census_bim_tests.cpp     one D8_EXTRA_TEST per Register row
  tools/xo/family_harness/census3_rows.json                   Register edits (statement, acceptance, notes, clauses, remainder text)
`--check` fails if a committed output differs.  python3.9, standard library only."""
import cmath
import json
import math
import os
import sys
from fractions import Fraction

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", "..", ".."))
OUT_DATA = os.path.join(ROOT, "dino8-kernel/tests/extra/data/fam_revit_census_bim_data.h")
OUT_TESTS = os.path.join(ROOT, "dino8-kernel/tests/extra/fam_revit_census_bim_tests.cpp")
OUT_ROWS = os.path.join(ROOT, "tools/xo/family_harness/census3_rows.json")
NS = "fam_revit_census_bim"
NAN = float("nan")
INF = float("inf")
PI = math.pi


def num(x):
    if isinstance(x, bool):
        return "1" if x else "0"
    if isinstance(x, int):
        return str(x) + ".0"
    if x != x:
        return "std::numeric_limits<double>::quiet_NaN()"
    if x == INF:
        return "std::numeric_limits<double>::infinity()"
    if x == -INF:
        return "-std::numeric_limits<double>::infinity()"
    return repr(float(x))


def fr(x):
    """the decimal the table intends (the text of the double), as an exact fraction"""
    return Fraction(repr(float(x)))


def vlist(xs):
    return "{" + ", ".join(num(x) for x in xs) + "}"


def cstr(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


# ------------------------------------------------------------------ oracles: plane geometry
def mirror(p, a, b):
    p, a, b = complex(*p), complex(*a), complex(*b)
    d = b - a
    if abs(d) <= 1e-9:
        return None
    u = d / abs(d)
    r = a + u * u * (p - a).conjugate()
    return (r.real, r.imag)


def turn_rad(deg):
    """degrees to radians after an exact reduction modulo a full turn (so that huge typed angles stay accurate)"""
    f = fr(deg) % 360
    return float(f) * PI / 180.0


def rotate(p, c, deg):
    if not math.isfinite(deg):
        return None
    z = complex(*c) + (complex(*p) - complex(*c)) * cmath.exp(1j * turn_rad(deg))
    return (z.real, z.imag)


def rotate_set(pts, c, deg, copy):
    if not pts or not math.isfinite(deg):
        return None
    turned = [rotate(p, c, deg) for p in pts]
    return (list(pts) if copy else []) + turned


def linear_array(frm, to, count, last):
    if count < 2 or count > 10000:
        return None
    if math.hypot(to[0] - frm[0], to[1] - frm[1]) <= 1e-9:
        return None
    div = (count - 1) if last else 1
    return [(frm[0] + k * (to[0] - frm[0]) / div, frm[1] + k * (to[1] - frm[1]) / div) for k in range(count)]


def radial_array(p, c, count, total):
    if count < 2 or count > 10000 or total == 0 or abs(total) > 360 or math.hypot(p[0] - c[0], p[1] - c[1]) <= 1e-9:
        return None
    step = total / count if abs(total) == 360 else total / (count - 1)
    return [rotate(p, c, k * step) for k in range(count)]


def scale_pts(pts, o, f):
    if not (f > 0) or f == INF:
        return None
    return [(o[0] + f * (p[0] - o[0]), o[1] + f * (p[1] - o[1])) for p in pts]


def offset_segs(a, b, dist, side, copy):
    d = complex(*b) - complex(*a)
    if abs(d) <= 1e-9 or not (dist > 0) or dist == INF or side not in (1, -1):
        return None
    n = 1j * d / abs(d) * side * dist
    seg = [(a[0] + n.real, a[1] + n.imag), (b[0] + n.real, b[1] + n.imag)]
    return ([a, b] if copy else []) + seg


def arc_centre(c, s, e):
    zs, ze, zc = complex(*s) - complex(*c), complex(*e) - complex(*c), complex(*c)
    if abs(zs) <= 1e-9 or abs(ze) <= 1e-9:
        return None
    a0 = math.degrees(cmath.phase(zs))
    a1 = math.degrees(cmath.phase(ze))
    sweep = (a1 - a0) % 360.0
    if sweep <= 1e-9:
        return None
    r = abs(zs)
    end = a0 + sweep
    ep = zc + r * cmath.exp(1j * math.radians(end))
    return [r, a0, end, sweep, r * math.radians(sweep), ep.real, ep.imag]


def arc_chord(s, e, r, bulge):
    d = complex(*e) - complex(*s)
    chord = abs(d)
    if chord <= 1e-9 or not (r > 0) or r == INF or bulge not in (1, -1) or 2 * r < chord:
        return None
    left = 1j * d / chord
    m = (complex(*s) + complex(*e)) / 2
    sagitta = r - math.sqrt(max(0.0, r * r - chord * chord / 4))
    centre = m - bulge * (r - sagitta) * left
    middle = m + bulge * sagitta * left
    sweep = math.degrees(2 * math.atan2(chord / 2, math.sqrt(max(0.0, r * r - chord * chord / 4))))
    return [centre.real, centre.imag, sweep, r * math.radians(sweep), middle.real, middle.imag]


def poly_in(c, r, n, rot):
    if n < 3 or n > 10000 or not (r > 0) or r == INF or not math.isfinite(rot):
        return None
    return [(c[0] + r * math.cos(math.radians(rot + 360.0 * k / n)), c[1] + r * math.sin(math.radians(rot + 360.0 * k / n))) for k in range(n)]


def tangent_meet(c, r, t0, t1):
    """the point where the tangent lines of the circle (c, r) at the directions t0 and t1 (degrees) cross: solve x.u0 = r, x.u1 = r"""
    u0 = (math.cos(math.radians(t0)), math.sin(math.radians(t0)))
    u1 = (math.cos(math.radians(t1)), math.sin(math.radians(t1)))
    det = u0[0] * u1[1] - u0[1] * u1[0]
    x = (r * u1[1] - u0[1] * r) / det
    y = (u0[0] * r - r * u1[0]) / det
    return (c[0] + x, c[1] + y)


def poly_out(c, r, n, rot):
    if n < 3 or n > 10000 or not (r > 0) or r == INF or not math.isfinite(rot):
        return None
    return [tangent_meet(c, r, rot + 360.0 * (k - 1) / n, rot + 360.0 * k / n) for k in range(n)]


def corner(a0, a1, b0, b1):
    ax, ay, bx, by = a1[0] - a0[0], a1[1] - a0[1], b1[0] - b0[0], b1[1] - b0[1]
    la, lb = math.hypot(ax, ay), math.hypot(bx, by)
    if la <= 1e-9 or lb <= 1e-9:
        return None
    # exact solve of a0 + ta a = b0 + tb b with fractions
    Ax, Ay, Bx, By = fr(ax), fr(ay), fr(bx), fr(by)
    cr = Ax * By - Ay * Bx
    if abs(float(cr)) <= 1e-12 * la * lb:
        return None
    Wx, Wy = fr(b0[0]) - fr(a0[0]), fr(b0[1]) - fr(a0[1])
    ta = (Wx * By - Wy * Bx) / cr
    tb = (Wx * Ay - Wy * Ax) / cr
    return [float(fr(a0[0]) + ta * Ax), float(fr(a0[1]) + ta * Ay), float(ta), float(tb)]


def snap_len(v, inc):
    if not (inc > 0) or inc == INF or not math.isfinite(v):
        return None
    q = Fraction(v) / Fraction(inc)
    n = math.floor(abs(q) + Fraction(1, 2))  # nearest, ties away from zero
    return [float(math.copysign(1, q) * n * Fraction(inc))] if q != 0 else [0.0]


def snap_ang(deg, inc):
    if not (inc > 0) or inc > 360 or not math.isfinite(deg):
        return None
    q = Fraction(deg) / Fraction(inc)
    n = math.floor(abs(q) + Fraction(1, 2))
    v = (1 if q >= 0 else -1) * n * Fraction(inc)
    return [float(v % 360)]


# ------------------------------------------------------------------ oracles: grids and bars
def noisy_quotient(q):
    """a quotient within 1e-9 (relative to max(1, q)) of a whole number counts as that number"""
    r = math.floor(q + Fraction(1, 2))
    if abs(q - r) <= Fraction(1, 10 ** 9) * max(1, q):
        return Fraction(r)
    return q


def grid_oracle(L, h, rule, val, just, off, ang):
    if not (math.isfinite(L) and math.isfinite(h) and math.isfinite(ang)):
        return None
    Lf, hf, vf, of = fr(L), fr(h), (fr(val) if math.isfinite(val) else None), fr(off)
    if Lf <= 0 or hf < 0 or not (-90 < ang < 90):
        return None
    eps = Fraction(1, 10 ** 9)
    bases = []
    if rule == 0:
        pass
    elif rule in (2, 4):
        if rule == 2:
            if vf is None or vf < 1 or vf != int(vf) or vf > 10 ** 6:
                return None
            n = int(vf)
        else:
            if vf is None or vf <= 0 or Lf / vf > 10 ** 6:
                return None
            n = max(1, math.floor(noisy_quotient(Lf / vf)))
        bases = [Lf * k / n for k in range(1, n)]
    elif rule == 3:
        if vf is None or vf <= 0 or Lf / vf > 10 ** 6:
            return None
        n = math.ceil(noisy_quotient(Lf / vf))
        bases = [Lf * k / n for k in range(1, n)]
    elif rule == 1:
        if vf is None or vf <= 0 or Lf / vf > 10 ** 6:
            return None
        ref = of if just == 0 else (Lf - of if just == 2 else Lf / 2 + of)
        kmin = math.floor((eps - ref) / vf) - 2
        kmax = math.ceil((Lf - ref) / vf) + 2
        bases = [ref + k * vf for k in range(kmin, kmax + 1) if eps < ref + k * vf < Lf - eps]
    else:
        return None
    lean = float(hf) * math.tan(ang * PI / 180.0)
    fb = [float(b) for b in bases]
    panels, prev = [], Fraction(0)
    for b in bases:
        panels.append(float(b - prev))
        prev = b
    panels.append(float(Lf - prev))
    return [float(len(bases))] + fb + [b + lean for b in fb] + panels


def grid_count_oracle(L, h, rule, val, just, off, ang=0.0):
    """number of interior lines and of panels without building the lists (for the million-panel limits)"""
    Lf, vf, of = fr(L), fr(val), fr(off)
    if rule == 2:
        if vf < 1 or vf > 10 ** 6:
            return None
        n = int(vf)
        return [float(n - 1), float(n)]
    if vf <= 0 or Lf / vf > 10 ** 6:
        return None
    if rule == 3:
        n = math.ceil(noisy_quotient(Lf / vf))
        return [float(n - 1), float(n)]
    if rule == 1:
        eps = Fraction(1, 10 ** 9)
        ref = of if just == 0 else (Lf - of if just == 2 else Lf / 2 + of)
        kmin = math.floor((eps - ref) / vf) + 1
        kmax = math.ceil((Lf - eps - ref) / vf) - 1
        c = max(0, kmax - kmin + 1)
        return [float(c), float(c + 1)]
    return None


def bars_oracle(rule, L, spacing, clear, dia):
    Lf = fr(L)
    if rule == 0:
        if not (spacing > 0) or L < 0:
            return None
        count = math.ceil(Lf / fr(spacing) - Fraction(1, 10 ** 9)) + 1
    else:
        pitch = fr(dia) + fr(clear) if math.isfinite(dia) and math.isfinite(clear) else None
        if pitch is None or not (pitch > 0) or L < 0:
            return None
        count = math.floor(Lf / pitch + Fraction(1, 10 ** 9)) + 1
    sp = float(Lf / (count - 1)) if count > 1 else 0.0
    return [float(count), sp, sp * (count - 1)]


# ------------------------------------------------------------------ oracle: load manager (an explicit state machine of the rules)
GROUP_TYPES = {"permanent", "variable", "accidental"}
GROUP_RELATIONS = {"standard", "exclusive", "together"}
ACTIONS = {"permanent", "variable", "accidental", "seismic"}
NATURES = {"selfweight", "imposed", "snow", "wind", "thermal", "other"}
DURATIONS = {"permanent", "long", "medium", "short", "instantaneous"}


def load_scenario(label, ops):
    groups, cases, combos, out_ops, factors = [], set(), set(), [], []
    for op in ops:
        if op[0] == "g":
            _, n, t, r = op
            ok = n != "" and n not in groups and t in GROUP_TYPES and r in GROUP_RELATIONS
            if ok:
                groups.append(n)
            out_ops.append((0, [n, t, r], [], ok))
        elif op[0] == "c":
            _, g, n, a, l, d = op
            ok = g in groups and n != "" and n not in cases and a in ACTIONS and l in NATURES and d in DURATIONS
            if ok:
                cases.add(n)
            out_ops.append((1, [g, n, a, l, d], [], ok))
        else:
            _, n, cs, fs = op
            ok = n != "" and len(cs) > 0 and n not in combos and all(c in cases for c in cs) and len(set(cs)) == len(cs) and all(math.isfinite(f) for f in fs)
            if ok:
                combos.add(n)
                factors.extend(fs)
            out_ops.append((2, [n] + list(cs), list(fs), ok))
    return {"label": label, "ops": out_ops, "counts": [len(groups), len(cases), len(combos)], "factors": factors}


# ------------------------------------------------------------------ tables
def case(label, inp, want, tol=1e-11):
    return (label, list(inp), [] if want is None else list(want), tol)


def flat(pts):
    return None if pts is None else [v for p in pts for v in p]


def mk(label, fn_args, oracle, tol=1e-11, pre=()):
    """a case whose input vector is `pre + args` and whose expectation comes from the oracle"""
    return case(label, list(pre) + list(fn_args), oracle, tol)


ROWS = []
GROUPS = {}  # (row key, clause id) -> (kind, cases)


def add_row(rid, key, op, statement, rest, clauses, groups, corpus, tol_text, test_note):
    ROWS.append(dict(id=rid, key=key, op=op, statement=statement, rest=rest, clauses=clauses, groups=groups, corpus=corpus, tol=tol_text, note=test_note))


# --------------------------- mirror
PTS8 = [(3.0, 1.0), (-2.5, 4.0), (0.0, 0.0), (1.0, -3.0), (7.25, 2.5), (-1.5, -1.5), (0.3, 8.1), (5.0, 5.0)]
AXES = {"horizontal y=2": ((0.0, 2.0), (4.0, 2.0)), "vertical x=-1": ((-1.0, -5.0), (-1.0, 3.0)), "diagonal y=x": ((0.0, 0.0), (2.0, 2.0)),
        "axis 30 degrees off the origin": ((1.5, -0.5), (1.5 + math.cos(math.radians(30)), -0.5 + math.sin(math.radians(30))))}
c1 = []
for an, (a, b) in AXES.items():
    for i, p in enumerate(PTS8[:4] if an != "axis 30 degrees off the origin" else PTS8):
        c1.append(case("%s, point %d" % (an, i), p + a + b, mirror(p, a, b)))
c2 = []
for an, (a, b) in AXES.items():
    mid = ((a[0] + b[0]) / 2, (a[1] + b[1]) / 2)
    ext = (a[0] + 3 * (b[0] - a[0]), a[1] + 3 * (b[1] - a[1]))
    for nm, p in (("start of the axis", a), ("end of the axis", b), ("middle", mid), ("on the line beyond the end", ext)):
        c2.append(case("%s, %s" % (an, nm), p + a + b, mirror(p, a, b)))
c3 = [case("axis points coincide", (1.0, 2.0, 5.0, 5.0, 5.0, 5.0), None), case("axis of exactly 1e-9 is a coincident axis", (1.0, 2.0, 0.0, 0.0, 1e-9, 0.0), None),
      case("not-a-number axis end", (1.0, 2.0, 5.0, 5.0, NAN, 5.0), None), case("not-a-number point", (NAN, 2.0, 0.0, 0.0, 1.0, 0.0), None)]
add_row("D8-REVIT-CENSUS-0870", "MirrorPickAxis", "MirrorAcrossLine with an existing line as the axis",
        "Mirror about an existing line (kernel MirrorAcrossLine): the image of a point across the straight line through two axis points lies on the opposite side at the same distance along the same perpendicular (for four axes: horizontal, vertical, diagonal and a 30-degree line off the origin); a point on the axis, including beyond its end points, maps to itself; two coincident axis points, or an axis of 1e-9 or less, are refused.",
        "picking the line in a drawing, mirroring whole elements with their parameters and hosts, the copy-or-move choice and the undo step",
        [("c1", "images of 4 points across each of 3 axes and 8 points across a 30-degree off-origin axis equal the reflection of the closed form (conjugate in the axis direction)"),
         ("c2", "the end points, middle and an extension point of every axis map to themselves"),
         ("c3", "coincident axis points, an axis of length exactly 1e-9 and not-a-number input are refused")],
        [("c1", "mirror", c1), ("c2", "mirror", c2), ("c3", "mirror", c3)],
        "table of %d cases for four axes with expected images from the complex-conjugate reflection, 4 refusals" % (len(c1) + len(c2) + len(c3)), "ABS 1e-11 on the coordinates", "")

c1, c2, c3 = [], [], []
for i, (a, b) in enumerate([((0.0, 0.0), (3.0, 1.0)), ((2.0, 5.0), (-1.0, -4.0)), ((-3.0, 1.0), (0.5, 1.0))]):
    p = (4.0 + i, -2.0 + 3 * i)
    c1.append(case("axis %d, drawn start to end" % i, p + a + b, mirror(p, a, b)))
    c1.append(case("axis %d, drawn end to start (same image)" % i, p + b + a, mirror(p, a, b)))
for L in (3.0, 1e-3, 2e-9, 5e3):
    p = (1.0, 2.0)
    a = (0.5, 0.5)
    b = (0.5 + L * 0.6, 0.5 + L * 0.8)
    c2.append(case("axis of length %g" % L, p + a + b, mirror(p, a, b), 1e-9 if L < 1e-6 else 1e-11))
for L, nm in ((1e-9, "exactly 1e-9"), (5e-10, "5e-10"), (0.0, "0")):
    c3.append(case("axis of length %s refused" % nm, (1.0, 2.0, 0.0, 0.0, L, 0.0), None))
c3.append(case("axis of length 2e-9 accepted", (1.0, 2.0, 0.0, 0.0, 2e-9, 0.0), mirror((1.0, 2.0), (0.0, 0.0), (2e-9, 0.0))))
c3.append(case("axis end at infinity refused", (1.0, 2.0, 0.0, 0.0, INF, 0.0), None))
c3.append(case("point at infinity refused", (INF, 2.0, 0.0, 0.0, 1.0, 0.0), None))
add_row("D8-REVIT-CENSUS-0871", "MirrorDrawAxis", "MirrorAcrossLine with two drawn points as the axis",
        "Mirror about a drawn axis (kernel MirrorAcrossLine): the image does not depend on which of the two drawn axis points came first, nor on how far apart they are (axes of length 5e3, 3, 1e-3 and 2e-9 all give the closed-form image); an axis of 1e-9 or shorter, a non-finite axis end or a non-finite point is refused.",
        "drawing the axis with the pointer and its preview, mirroring whole elements, and the copy-or-move choice",
        [("c1", "for three axes the image is identical whichever axis end is given first"), ("c2", "axes of length 5e3, 3, 1e-3 and 2e-9 give the closed-form image"),
         ("c3", "axis lengths 1e-9, 5e-10 and 0 are refused, 2e-9 is accepted, and an infinite axis end or point is refused")],
        [("c1", "mirror", c1), ("c2", "mirror", c2), ("c3", "mirror", c3)],
        "table of %d cases: 3 axes in both orders, 4 axis lengths, 5 threshold and refusal cases" % (len(c1) + len(c2) + len(c3)), "ABS 1e-11 on the coordinates (1e-9 for the 2e-9 axis)", "")

# --------------------------- rotate
c1, c2, c3 = [], [], []
for deg in (90.0, 180.0, 270.0, 30.0, -45.0, 0.0, 135.5):
    for p in ((2.0, 0.0), (1.0, 3.0)):
        c1.append(case("angle %g, point %s" % (deg, p), p + (0.0, 0.0) + (deg,), rotate(p, (0.0, 0.0), deg)))
c3 += [case("angle not a number refused", (1.0, 0.0, 0.0, 0.0, NAN), None), case("angle infinite refused", (1.0, 0.0, 0.0, 0.0, INF), None), case("angle minus infinity refused", (1.0, 0.0, 0.0, 0.0, -INF), None)]
for p in ((5.0, 1.0), (-3.0, 2.0), (0.7, -9.0)):
    c2.append(case("distance to the pivot kept, %s" % (p,), p + (0.0, 0.0, 37.0), rotate(p, (0.0, 0.0), 37.0)))
add_row("D8-REVIT-CENSUS-0877", "RotateAbout", "RotateAbout with the pivot at the origin",
        "Rotate about a point (kernel RotateAbout): a point turned by an angle in degrees about the origin is moved counter-clockwise for a positive angle (90, 180, 270, 30, -45, 0 and 135.5 degrees give the closed-form coordinates of cos and sin), keeps its distance to the pivot, and a non-finite angle is refused.",
        "picking the pivot and the angle with the pointer, rotating whole elements and hosted content, copies and the undo step",
        [("c1", "points (2,0) and (1,3) turned by seven angles equal the closed-form rotation"), ("c2", "three more points turned by 37 degrees keep their distance to the pivot and equal the closed form"),
         ("c3", "an angle that is not a number or infinite is refused")],
        [("c1", "rotate", c1), ("c2", "rotate", c2), ("c3", "rotate", c3)], "table of %d cases for angles 0 to 270 and a fractional angle, expected from complex multiplication by exp(i a)" % (len(c1) + len(c2) + len(c3)), "ABS 1e-11 on the coordinates", "")

c1, c2, c3 = [], [], []
for piv in ((1.0, 1.0), (-2.0, 3.5), (10.0, -4.0)):
    for p in ((4.0, 1.0), (1.0, 5.0)):
        c1.append(case("pivot %s, point %s, 90 degrees" % (piv, p), p + piv + (90.0,), rotate(p, piv, 90.0)))
        c1.append(case("pivot %s, point %s, 25 degrees" % (piv, p), p + piv + (25.0,), rotate(p, piv, 25.0)))
for piv in ((1.0, 1.0), (-2.0, 3.5)):
    c2.append(case("the pivot %s stays where it is" % (piv,), piv + piv + (73.0,), rotate(piv, piv, 73.0)))
for shift in ((3.0, 0.0), (0.0, -2.0), (1.5, 2.5)):
    p = (6.0, 2.0)
    piv = (shift[0], shift[1])
    c3.append(case("moving the pivot by %s moves the result to the rotation about that pivot" % (shift,), p + piv + (60.0,), rotate(p, piv, 60.0)))
add_row("D8-REVIT-CENSUS-0878", "RotatePivot", "RotateAbout with a pivot that is not the origin",
        "Rotate with a movable centre of rotation (kernel RotateAbout): for pivots (1,1), (-2,3.5) and (10,-4) the turned point is the pivot plus the rotated offset (90 and 25 degrees), the pivot itself does not move, and different pivots for the same point and angle give the closed-form different results.",
        "dragging the pivot marker, the pointer prompts and the whole-element rotation",
        [("c1", "two points turned 90 and 25 degrees about three pivots equal the closed form"), ("c2", "a point placed on the pivot stays on it"), ("c3", "one point turned 60 degrees about three different pivots gives three results that equal the closed form")],
        [("c1", "rotate", c1), ("c2", "rotate", c2), ("c3", "rotate", c3)], "table of %d cases with three pivots, expected from c + (p - c) exp(i a)" % (len(c1) + len(c2) + len(c3)), "ABS 1e-11 on the coordinates", "")

c1, c2, c3 = [], [], []
sets = [[(1.0, 0.0), (2.0, 1.0)], [(3.0, 3.0), (-1.0, 2.0), (0.5, -4.0)], [(0.0, 0.0)]]
for i, st in enumerate(sets):
    cp = (1.0, 1.0)
    inp = [cp[0], cp[1], 90.0, 1.0] + [v for p in st for v in p]
    c1.append(case("set %d: originals then turned copies" % i, inp, flat(rotate_set(st, cp, 90.0, True))))
    inp2 = [cp[0], cp[1], 90.0, 0.0] + [v for p in st for v in p]
    c2.append(case("set %d: only the turned points" % i, inp2, flat(rotate_set(st, cp, 90.0, False))))
c3 += [case("an empty set is refused (copy)", (0.0, 0.0, 45.0, 1.0), None), case("an empty set is refused (no copy)", (0.0, 0.0, 45.0, 0.0), None),
       case("not-a-number angle refused (copy)", (0.0, 0.0, NAN, 1.0, 1.0, 1.0), None), case("not-a-number angle refused (no copy)", (0.0, 0.0, NAN, 0.0, 1.0, 1.0), None),
       case("a 360 degree copy repeats every original", (2.0, 2.0, 360.0, 1.0, 5.0, 3.0, -1.0, 0.0), flat(rotate_set([(5.0, 3.0), (-1.0, 0.0)], (2.0, 2.0), 360.0, True)))]
add_row("D8-REVIT-CENSUS-0879", "RotateCopy", "RotateSet with and without keeping the originals",
        "Rotate with the copy option (kernel RotateSet): with copy on, the result lists the original points unchanged and in order, followed by their turned copies in the same order; with copy off only the turned points are returned; an empty set and a non-finite angle are refused for both settings.",
        "the copy check box, creating the copied elements with their parameters, and the undo step",
        [("c1", "with copy on, sets of 2, 3 and 1 points give originals followed by the closed-form turned copies about (1,1)"), ("c2", "with copy off, the same sets give only the turned points"),
         ("c3", "an empty set and a not-a-number angle are refused with copy on and off; a 360 degree copy repeats the originals")],
        [("c1", "rotateset", c1), ("c2", "rotateset", c2), ("c3", "rotateset", c3)], "table of %d cases for three point sets, copy on and off, 5 refusal and edge cases" % (len(c1) + len(c2) + len(c3)), "ABS 1e-11 on the coordinates", "")

c1, c2, c3 = [], [], []
base = (3.0, 1.0)
for a in (20.0, 380.0, -340.0, 740.0, -700.0):
    c1.append(case("angle %g equals 20 degrees (full turns do not matter)" % a, base + (0.0, 0.0, a), rotate(base, (0.0, 0.0), a)))
for a in (30.0, -30.0, 90.0, -90.0):
    c2.append(case("angle %g (sign gives the direction)" % a, base + (0.0, 0.0, a), rotate(base, (0.0, 0.0), a)))
c3.append(case("one tenth of a degree", (10.0, 0.0, 0.0, 0.0, 0.1), rotate((10.0, 0.0), (0.0, 0.0), 0.1)))
c3.append(case("a typed angle of 123456.789 degrees", (10.0, 0.0, 0.0, 0.0, 123456.789), rotate((10.0, 0.0), (0.0, 0.0), 123456.789), 1e-8))
c3.append(case("one thousandth of a degree", (10.0, 0.0, 0.0, 0.0, 0.001), rotate((10.0, 0.0), (0.0, 0.0), 0.001)))
add_row("D8-REVIT-CENSUS-0880", "RotateAngle", "RotateAbout with a typed angle",
        "Rotate with a typed angle (kernel RotateAbout, degrees, counter-clockwise positive): angles that differ by whole turns (20, 380, -340, 740, -700) give the same position, a negative angle turns the other way (30 and -30, 90 and -90 give the mirrored results), and small and large typed angles (0.1, 0.001 and 123456.789 degrees) agree with the closed form.",
        "typing the angle into the options bar, its units and the preview",
        [("c1", "typed angles 20, 380, -340, 740 and -700 degrees give the closed-form position of 20 degrees"), ("c2", "angles 30, -30, 90 and -90 turn in the direction of their sign"),
         ("c3", "a tenth and a thousandth of a degree, and 123456.789 degrees, agree with the closed form")],
        [("c1", "rotate", c1), ("c2", "rotate", c2), ("c3", "rotate", c3)], "table of %d cases for typed angles; the large angle is reduced exactly modulo 360 in the oracle" % (len(c1) + len(c2) + len(c3)), "ABS 1e-11 on the coordinates (1e-8 for the 123456.789 degree case)", "")

# --------------------------- arrays
c1, c2, c3 = [], [], []
for n in (2, 3, 5, 7):
    c1.append(case("%d items, second item at (4,3)" % n, (1.0, 1.0, 4.0, 3.0, float(n), 0.0), flat(linear_array((1.0, 1.0), (4.0, 3.0), n, False))))
c1.append(case("%d items, last item at (4,3)" % 4, (1.0, 1.0, 4.0, 3.0, 4.0, 1.0), flat(linear_array((1.0, 1.0), (4.0, 3.0), 4, True))))
for n, anc in ((10000, 0.0), (10000, 1.0), (2, 0.0), (2, 1.0)):
    c2.append(case("count %d is accepted, anchor %s" % (n, "last" if anc else "second"), (0.0, 0.0, 1.0, 0.0, float(n), anc), [float(n)]))
for n, anc in ((10001, 0.0), (10001, 1.0), (1, 0.0), (1, 1.0), (0, 0.0), (-3, 0.0)):
    c2.append(case("count %d is refused, anchor %s" % (n, "last" if anc else "second"), (0.0, 0.0, 1.0, 0.0, float(n), anc), None))
c3 += [case("second item on the original is refused", (2.0, 2.0, 2.0, 2.0, 3.0, 0.0), None), case("not-a-number target is refused", (0.0, 0.0, NAN, 1.0, 3.0, 0.0), None),
       case("infinite start x is refused", (INF, 0.0, 1.0, 1.0, 3.0, 0.0), None), case("infinite target y is refused", (0.0, 0.0, 1.0, INF, 3.0, 0.0), None),
       case("infinite start y is refused", (0.0, INF, 1.0, 1.0, 3.0, 0.0), None), case("infinite target x is refused", (0.0, 0.0, INF, 1.0, 3.0, 0.0), None),
       case("minus infinite target x is refused", (0.0, 0.0, -INF, 1.0, 3.0, 1.0), None),
       case("not-a-number start is refused", (0.0, NAN, 1.0, 1.0, 3.0, 0.0), None)]
add_row("D8-REVIT-CENSUS-0885", "ArrayNumber", "LinearArray item count",
        "Array with a number of items (kernel LinearArray): the count includes the original, so 2, 3, 5 and 7 items put the original first and then equal steps; counts from 2 to 10000 are accepted and 0, 1, negative counts and counts above 10000 are refused, whichever item the target position names; a coincident or non-finite start or target is refused.",
        "the options-bar field, grouping and associating the copies, and the drawing of the previews",
        [("c1", "counts 2, 3, 5, 7 (second item named) and 4 (last item named) give the closed-form positions"), ("c2", "counts 2 and 10000 give that many items for both anchors; counts 10001, 1, 0 and -3 are refused for both"),
         ("c3", "a target on the start and non-finite starts or targets are refused")],
        [("c1", "linear", c1), ("c2", "linearcount", c2), ("c3", "linear", c3)], "table of %d cases: 5 value sets, count limits for both anchors, 5 refusals" % (len(c1) + len(c2) + len(c3)), "ABS 1e-11 on the coordinates", "")

c1, c2, c3 = [], [], []
for n in (2, 3, 6):
    c1.append(case("%d items, second at (-2,1.5)" % n, (0.0, 0.0, -2.0, 1.5, float(n), 0.0), flat(linear_array((0.0, 0.0), (-2.0, 1.5), n, False))))
c2.append(case("direction with both components negative", (5.0, 5.0, 2.0, 1.0, 4.0, 0.0), flat(linear_array((5.0, 5.0), (2.0, 1.0), 4, False))))
c2.append(case("direction along x", (-1.0, 2.0, 0.5, 2.0, 3.0, 0.0), flat(linear_array((-1.0, 2.0), (0.5, 2.0), 3, False))))
c2.append(case("direction along y", (1.0, -1.0, 1.0, 4.0, 3.0, 0.0), flat(linear_array((1.0, -1.0), (1.0, 4.0), 3, False))))
c3 += [case("distance 2e-9 is accepted", (0.0, 0.0, 2e-9, 0.0, 3.0, 0.0), flat(linear_array((0.0, 0.0), (2e-9, 0.0), 3, False)), 1e-15),
       case("distance 1e-9 is refused", (0.0, 0.0, 1e-9, 0.0, 3.0, 0.0), None), case("distance 5e-10 is refused", (0.0, 0.0, 0.0, 5e-10, 3.0, 0.0), None),
       case("distance 0 is refused", (1.0, 1.0, 1.0, 1.0, 3.0, 0.0), None)]
add_row("D8-REVIT-CENSUS-0886", "ArrayMoveToSecond", "LinearArray with the second item named",
        "Array placed by its second item (kernel LinearArray, second-item anchor): the target is where the second item goes, so every item is the original plus a whole number of times the vector start-to-target; directions along x, along y and negative in both give the closed-form positions; a target 1e-9 or less from the start is refused and 2e-9 is accepted.",
        "picking the second item with the pointer, and associating the group",
        [("c1", "counts 2, 3 and 6 with the second item at (-2,1.5) equal the closed form"), ("c2", "three more directions equal the closed form"), ("c3", "target distances 2e-9 (accepted), 1e-9, 5e-10 and 0 (refused)")],
        [("c1", "linear", c1), ("c2", "linear", c2), ("c3", "linear", c3)], "table of %d cases" % (len(c1) + len(c2) + len(c3)), "ABS 1e-11 on the coordinates (1e-15 for the 2e-9 case)", "")

c1, c2, c3 = [], [], []
for n in (2, 3, 4, 6):
    c1.append(case("%d items, last at (6,-3)" % n, (0.0, 0.0, 6.0, -3.0, float(n), 1.0), flat(linear_array((0.0, 0.0), (6.0, -3.0), n, True))))
c2.append(case("with 2 items the second is the last", (1.0, 1.0, 2.0, 5.0, 2.0, 1.0), flat(linear_array((1.0, 1.0), (2.0, 5.0), 2, True))))
c2.append(case("a start away from the origin, 5 items", (-4.0, 2.5, 3.0, 2.5, 5.0, 1.0), flat(linear_array((-4.0, 2.5), (3.0, 2.5), 5, True))))
c3 += [case("count 1 is refused with the last-item anchor", (0.0, 0.0, 6.0, 0.0, 1.0, 1.0), None), case("distance 2e-9 is accepted", (0.0, 0.0, 0.0, 2e-9, 3.0, 1.0), flat(linear_array((0.0, 0.0), (0.0, 2e-9), 3, True)), 1e-15),
       case("distance 1e-9 is refused", (0.0, 0.0, 1e-9, 0.0, 3.0, 1.0), None), case("distance 0 is refused", (3.0, 3.0, 3.0, 3.0, 3.0, 1.0), None)]
add_row("D8-REVIT-CENSUS-0887", "ArrayMoveToLast", "LinearArray with the last item named",
        "Array placed by its last item (kernel LinearArray, last-item anchor): the target is where the last item goes and the items in between divide the way start-to-target into equal steps (2, 3, 4 and 6 items; with 2 items the second is the last); a count of 1 is refused; a target 1e-9 or less from the start is refused and 2e-9 is accepted.",
        "picking the last item with the pointer, and associating the group",
        [("c1", "counts 2, 3, 4, 6 with the last item at (6,-3) equal the closed form"), ("c2", "two-item case and a start away from the origin equal the closed form"), ("c3", "count 1 and target distances 1e-9 and 0 are refused, 2e-9 is accepted")],
        [("c1", "linear", c1), ("c2", "linear", c2), ("c3", "linear", c3)], "table of %d cases" % (len(c1) + len(c2) + len(c3)), "ABS 1e-11 on the coordinates (1e-15 for the 2e-9 case)", "")

c1, c2, c3 = [], [], []
c1.append(case("4 items over 90 degrees", (2.0, 0.0, 0.0, 0.0, 4.0, 90.0), flat(radial_array((2.0, 0.0), (0.0, 0.0), 4, 90.0))))
c1.append(case("3 items over 180 degrees about (1,1)", (3.0, 1.0, 1.0, 1.0, 3.0, 180.0), flat(radial_array((3.0, 1.0), (1.0, 1.0), 3, 180.0))))
c1.append(case("5 items over -60 degrees", (0.0, 3.0, 0.0, 0.0, 5.0, -60.0), flat(radial_array((0.0, 3.0), (0.0, 0.0), 5, -60.0))))
c2.append(case("6 items over a full 360 turn", (2.0, 0.0, 0.0, 0.0, 6.0, 360.0), flat(radial_array((2.0, 0.0), (0.0, 0.0), 6, 360.0))))
c2.append(case("4 items over minus 360 turn clockwise", (1.0, 1.0, 0.0, 0.0, 4.0, -360.0), flat(radial_array((1.0, 1.0), (0.0, 0.0), 4, -360.0))))
c2.append(case("4 items over 359.5 degrees use the partial rule", (2.0, 0.0, 0.0, 0.0, 4.0, 359.5), flat(radial_array((2.0, 0.0), (0.0, 0.0), 4, 359.5))))
c2.append(case("4 items over 359.9999999 degrees still use the partial rule (the last item is the original turned by the total)", (2.0, 0.0, 0.0, 0.0, 4.0, 359.9999999), flat(radial_array((2.0, 0.0), (0.0, 0.0), 4, 359.9999999)), 1e-9))
c2.append(case("total 0.5 degrees is accepted", (2.0, 0.0, 0.0, 0.0, 3.0, 0.5), flat(radial_array((2.0, 0.0), (0.0, 0.0), 3, 0.5)), 1e-11))
c2.append(case("total 1 degree is accepted", (2.0, 0.0, 0.0, 0.0, 3.0, 1.0), flat(radial_array((2.0, 0.0), (0.0, 0.0), 3, 1.0)), 1e-11))
c2.append(case("total -0.25 degrees is accepted", (2.0, 0.0, 0.0, 0.0, 3.0, -0.25), flat(radial_array((2.0, 0.0), (0.0, 0.0), 3, -0.25)), 1e-11))
c2.append(case("2 items over 360 degrees land opposite", (2.0, 0.0, 0.0, 0.0, 2.0, 360.0), flat(radial_array((2.0, 0.0), (0.0, 0.0), 2, 360.0))))
c3 += [case("total 360.001 is refused", (2.0, 0.0, 0.0, 0.0, 4.0, 360.001), None), case("total -360.001 is refused", (2.0, 0.0, 0.0, 0.0, 4.0, -360.001), None), case("total 0 is refused", (2.0, 0.0, 0.0, 0.0, 4.0, 0.0), None),
       case("count 1 is refused", (2.0, 0.0, 0.0, 0.0, 1.0, 90.0), None),
       case("item at the centre is refused", (1.0, 1.0, 1.0, 1.0, 3.0, 90.0), None), case("item 1e-9 from the centre is refused", (1e-9, 0.0, 0.0, 0.0, 3.0, 90.0), None),
       case("item 2e-9 from the centre is accepted", (2e-9, 0.0, 0.0, 0.0, 3.0, 90.0), flat(radial_array((2e-9, 0.0), (0.0, 0.0), 3, 90.0)), 1e-15),
       case("not-a-number total is refused", (2.0, 0.0, 0.0, 0.0, 4.0, NAN), None)]
c4 = [case("10000 items are accepted", (2.0, 0.0, 0.0, 0.0, 10000.0, 90.0), [10000.0]), case("2 items are accepted", (2.0, 0.0, 0.0, 0.0, 2.0, 90.0), [2.0]),
      case("10001 items are refused", (2.0, 0.0, 0.0, 0.0, 10001.0, 90.0), None), case("10001 items over 360 degrees are refused", (2.0, 0.0, 0.0, 0.0, 10001.0, 360.0), None)]
add_row("D8-REVIT-CENSUS-0888", "ArrayAngle", "RadialArray",
        "Radial array by total angle (kernel RadialArray, degrees, counter-clockwise positive): with a total of magnitude below 360 the first item stays and the last is the original turned by the total (step total/(count-1)); with a total of exactly 360 or -360 the items spread round the full circle (step total/count) so that none repeats; a total of 0, beyond 360 in magnitude or not a number, fewer than 2 or more than 10000 items, and an item within 1e-9 of the centre are refused.",
        "the pointer prompts for the centre and angle, grouping, and the previews",
        [("c1", "4 items over 90, 3 over 180 and 5 over -60 degrees equal the closed form with the last item at the full angle"), ("c2", "full-circle totals of 360 and -360 use step total/count, and 359.5 still uses the partial rule"),
         ("c3", "totals 360.001, -360.001, 0 and nan, count 1, an item at or 1e-9 from the centre are refused; 2e-9 from the centre is accepted"),
         ("c4", "counts 2 and 10000 are accepted and 10001 is refused, for a partial and a full turn")],
        [("c1", "radial", c1), ("c2", "radial", c2), ("c3", "radial", c3), ("c4", "radialcount", c4)], "table of %d cases, rotations by complex multiplication" % (len(c1) + len(c2) + len(c3) + len(c4)), "ABS 1e-11 on the coordinates (1e-15 for the 2e-9 case)", "")

# --------------------------- scale
sc_pts = [(2.0, 1.0), (-3.0, 4.0), (0.5, 0.5)]


def scale_in(o, f, pts):
    return list(o) + [f] + [v for p in pts for v in p]


c1, c2, c3 = [], [], []
for o in ((0.0, 0.0), (1.0, -2.0)):
    for f in (0.5, 2.0, 3.5):
        c1.append(case("origin %s, factor %g" % (o, f), scale_in(o, f, sc_pts), flat(scale_pts(sc_pts, o, f))))
for o in ((0.0, 0.0), (1.0, -2.0)):
    c2.append(case("a point on the origin %s stays" % (o,), scale_in(o, 4.0, [o]), flat(scale_pts([o], o, 4.0))))
for f in (0.0, -1.0, NAN, INF, -1e-9):
    c3.append(case("factor %s is refused" % f, scale_in((0.0, 0.0), f, sc_pts), None))
add_row("D8-REVIT-CENSUS-0890", "ScalePoints", "ScalePoints about an origin",
        "Scale (kernel ScalePoints): every point moves to origin + factor * (point - origin) for factors 0.5, 2 and 3.5 about the origin and about (1,-2); the origin itself stays; factors that are zero, negative, not a number or infinite are refused.",
        "picking the origin and the size graphically, scaling grouped and hosted elements, and the options-bar choices",
        [("c1", "three points scaled by three factors about two origins equal the closed form"), ("c2", "points placed on the origin stay where they are"), ("c3", "factors 0, -1, nan, infinity and -1e-9 are refused")],
        [("c1", "scale", c1), ("c2", "scale", c2), ("c3", "scale", c3)], "table of %d cases" % (len(c1) + len(c2) + len(c3)), "ABS 1e-11 on the coordinates", "")

c1, c2, c3 = [], [], []
c1.append(case("factor 1 changes nothing", scale_in((3.0, 3.0), 1.0, sc_pts), flat(scale_pts(sc_pts, (3.0, 3.0), 1.0)), 0.0))
c1.append(case("factor 1 changes nothing (origin at the origin)", scale_in((0.0, 0.0), 1.0, sc_pts), flat(scale_pts(sc_pts, (0.0, 0.0), 1.0)), 0.0))
sq = [(0.0, 0.0), (4.0, 0.0), (4.0, 3.0), (0.0, 3.0)]
for f in (1.0 / 3.0, 1e-9, 1e6, 0.001):
    c2.append(case("rectangle 4 by 3 scaled by %g about its corner (distances grow by the factor)" % f, scale_in((0.0, 0.0), f, sq), flat(scale_pts(sq, (0.0, 0.0), f)), 1e-9 if f >= 1e6 else 1e-11))
for f, nm in ((0.0, "0"), (-1e-9, "-1e-9"), (1e-12, "1e-12")):
    c3.append(case("factor %s" % nm, scale_in((0.0, 0.0), f, [(1.0, 1.0)]), flat(scale_pts([(1.0, 1.0)], (0.0, 0.0), f)) if f > 0 else None, 1e-18))
add_row("D8-REVIT-CENSUS-0892", "ScaleNumeric", "ScalePoints with a typed factor",
        "Scale by a typed factor (kernel ScalePoints): the factor 1 leaves every point where it is; a typed factor scales all distances from the origin by that factor (a 4 by 3 rectangle scaled by 1/3, 1e-9, 1e6 and 0.001 about its corner has side lengths 4f and 3f); the factor must be above zero: 1e-12 is accepted, 0 and -1e-9 are refused.",
        "the numeric field in the options bar, the graphical alternative, grouped elements",
        [("c1", "factor 1 returns the exact input points (zero tolerance) for two origins"), ("c2", "the rectangle scaled by 1/3, 1e-9, 1e6 and 0.001 equals the closed form"), ("c3", "factor 1e-12 is accepted and 0 and -1e-9 are refused")],
        [("c1", "scale", c1), ("c2", "scale", c2), ("c3", "scale", c3)], "table of %d cases" % (len(c1) + len(c2) + len(c3)), "ABS 1e-11 on the coordinates (0 for the identity factor)", "")

# --------------------------- offsets
c1, c2, c3 = [], [], []
segs = [((0.0, 0.0), (4.0, 0.0)), ((1.0, 1.0), (1.0, 6.0)), ((0.0, 0.0), (3.0, 4.0)), ((5.0, 2.0), (-1.0, -2.0))]
for a, b in segs:
    for side in (1, -1):
        c1.append(case("segment %s-%s, side %d, distance 2.5" % (a, b, side), a + b + (2.5, float(side), 0.0), flat(offset_segs(a, b, 2.5, side, False))))
for d in (1e-12, 1e-6, 1000.0):
    c2.append(case("distance %g is accepted" % d, (0.0, 0.0, 4.0, 0.0, d, 1.0, 0.0), flat(offset_segs((0.0, 0.0), (4.0, 0.0), d, 1, False)), 1e-9 if d == 1000.0 else 1e-15))
for d, nm in ((0.0, "0"), (-1.0, "-1"), (-1e-12, "-1e-12"), (NAN, "nan"), (INF, "infinity")):
    c2.append(case("distance %s is refused" % nm, (0.0, 0.0, 4.0, 0.0, d, 1.0, 0.0), None))
for sd in (0.0, 2.0, -2.0, 3.0):
    c3.append(case("side %g is refused" % sd, (0.0, 0.0, 4.0, 0.0, 1.0, sd, 0.0), None))
c3 += [case("zero-length segment is refused", (1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 0.0), None), case("segment of exactly 1e-9 is refused", (0.0, 0.0, 1e-9, 0.0, 1.0, 1.0, 0.0), None),
       case("segment of 2e-9 is accepted", (0.0, 0.0, 2e-9, 0.0, 1.0, 1.0, 0.0), flat(offset_segs((0.0, 0.0), (2e-9, 0.0), 1.0, 1, False)), 1e-9)]
add_row("D8-REVIT-CENSUS-0868", "OffsetNumeric", "OffsetSegments with a typed distance",
        "Offset by a typed distance (kernel OffsetSegments, move mode): the segment moves parallel to itself by the distance, to its left looking from the first to the second end for side 1 and to its right for side -1 (four segments, both sides, distance 2.5); a distance must be finite and above 0 (1e-12, 1e-6 and 1000 accepted; 0, negative, nan and infinite refused); a side other than 1 and -1 and a segment of 1e-9 or less are refused.",
        "picking the segment or wall and the side with the pointer, offsetting a chain, and the drawing of the preview",
        [("c1", "four segments offset 2.5 to the left and to the right equal the closed form (the unit left normal times the distance)"), ("c2", "distances 1e-12, 1e-6 and 1000 are accepted and 0, -1, -1e-12, nan and infinity refused"),
         ("c3", "sides 0, 2, -2 and 3 are refused, a zero-length and a 1e-9 segment are refused, a 2e-9 segment is accepted")],
        [("c1", "offset", c1), ("c2", "offset", c2), ("c3", "offset", c3)], "table of %d cases, normals by complex multiplication with i" % (len(c1) + len(c2) + len(c3)), "ABS 1e-11 on the coordinates (1e-15 and 1e-9 for the extreme distances)", "")

c1, c2, c3 = [], [], []
for a, b in segs[:3]:
    c1.append(case("copy of %s-%s, left 1.5" % (a, b), a + b + (1.5, 1.0, 1.0), flat(offset_segs(a, b, 1.5, 1, True))))
    c2.append(case("move of %s-%s, left 1.5 (one segment only)" % (a, b), a + b + (1.5, 1.0, 0.0), flat(offset_segs(a, b, 1.5, 1, False))))
c1.append(case("copy to the right", (0.0, 0.0, 0.0, 5.0, 2.0, -1.0, 1.0), flat(offset_segs((0.0, 0.0), (0.0, 5.0), 2.0, -1, True))))
c3 += [case("a refused copy returns nothing (distance 0)", (0.0, 0.0, 4.0, 0.0, 0.0, 1.0, 1.0), None), case("a refused copy returns nothing (side 0)", (0.0, 0.0, 4.0, 0.0, 1.0, 0.0, 1.0), None),
       case("a refused copy returns nothing (zero segment)", (2.0, 2.0, 2.0, 2.0, 1.0, 1.0, 1.0), None)]
add_row("D8-REVIT-CENSUS-0869", "OffsetCopy", "OffsetSegments with the copy option",
        "Offset with the copy option (kernel OffsetSegments): with copy on, the result lists the original segment unchanged and first, then the offset segment; with copy off only the offset segment; a refused request returns nothing for copy on as well.",
        "the options-bar check box, creating the copied elements, and the undo step",
        [("c1", "with copy on, three segments to the left and one to the right return original then offset, equal to the closed form"), ("c2", "with copy off the same left offsets return only the moved segment"),
         ("c3", "with copy on, a zero distance, a side of 0 and a zero-length segment are refused with no result")],
        [("c1", "offset", c1), ("c2", "offset", c2), ("c3", "offset", c3)], "table of %d cases" % (len(c1) + len(c2) + len(c3)), "ABS 1e-11 on the coordinates", "")

# --------------------------- arcs
c1, c2, c3 = [], [], []
for c, s, e in (((0.0, 0.0), (2.0, 0.0), (0.0, 5.0)), ((1.0, 1.0), (4.0, 1.0), (1.0, -7.0)), ((-2.0, 3.0), (-2.0, 5.0), (-5.0, 3.0)), ((0.0, 0.0), (3.0, 4.0), (-1.0, 1.0)), ((0.0, 0.0), (1.0, 0.0), (-3.0, 0.0))):
    c1.append(case("centre %s, start %s, end direction %s" % (c, s, e), c + s + e, arc_centre(c, s, e), 1e-10))
for c, s, e in (((0.0, 0.0), (1.0, -0.1), (1.0, 0.1)), ((0.0, 0.0), (0.0, -1.0), (-1.0, -0.5)), ((0.0, 0.0), (-1.0, 0.01), (-1.0, -0.01))):
    c2.append(case("the arc crosses the cut of the angle range: start %s end %s" % (s, e), c + s + e, arc_centre(c, s, e), 1e-10))
c2.append(case("end opposite the start about a centre away from the origin", (1.0, 1.0, 3.0, 1.0, -1.0, 1.0), arc_centre((1.0, 1.0), (3.0, 1.0), (-1.0, 1.0)), 1e-10))
c2.append(case("end below a centre away from the origin", (1.0, 1.0, 3.0, 1.0, 1.0, -1.0), arc_centre((1.0, 1.0), (3.0, 1.0), (1.0, -1.0)), 1e-10))
c2.append(case("the end point lies on the circle however far the end direction point is", (0.0, 0.0, 2.0, 0.0, 0.0, 100.0), arc_centre((0.0, 0.0), (2.0, 0.0), (0.0, 100.0)), 1e-10))
c2.append(case("the same end direction with a near point gives the same arc", (0.0, 0.0, 2.0, 0.0, 0.0, 0.25), arc_centre((0.0, 0.0), (2.0, 0.0), (0.0, 0.25)), 1e-10))
c3 += [case("start and end on the negative x axis, one with signed zero y, are the same direction and refused", (0.0, 0.0, -2.0, -0.0, -5.0, 0.0), None),
       case("end direction equal to the start direction is refused", (0.0, 0.0, 2.0, 0.0, 5.0, 0.0), None), case("start at the centre is refused", (1.0, 1.0, 1.0, 1.0, 3.0, 3.0), None),
       case("end at the centre is refused", (1.0, 1.0, 3.0, 1.0, 1.0, 1.0), None), case("start 1e-9 from the centre is refused", (0.0, 0.0, 1e-9, 0.0, 0.0, 1.0), None),
       case("end 1e-9 from the centre is refused", (0.0, 0.0, 1.0, 0.0, 0.0, 1e-9), None), case("start 2e-9 from the centre is accepted", (0.0, 0.0, 2e-9, 0.0, 0.0, 1.0), arc_centre((0.0, 0.0), (2e-9, 0.0), (0.0, 1.0)), 1e-10),
       case("end 2e-9 from the centre is accepted", (0.0, 0.0, 1.0, 0.0, 0.0, 2e-9), arc_centre((0.0, 0.0), (1.0, 0.0), (0.0, 2e-9)), 1e-10),
       case("sweep 1e-8 degrees is accepted", (0.0, 0.0, 1.0, 0.0, math.cos(math.radians(1e-8)), math.sin(math.radians(1e-8))), arc_centre((0.0, 0.0), (1.0, 0.0), (math.cos(math.radians(1e-8)), math.sin(math.radians(1e-8)))), 1e-12),
       case("sweep 1e-10 degrees is refused", (0.0, 0.0, 1.0, 0.0, math.cos(math.radians(1e-10)), math.sin(math.radians(1e-10))), None),
       # the end point (1, tan(1e-9 degrees)) is on the ray 1e-9 degrees from the start; atan2 of a quotient this small returns it unchanged in every maths library, so the sweep is exactly 1e-9
       case("sweep of exactly 1e-9 degrees (end point 1, 1.7453292519943295e-11) is refused", (0.0, 0.0, 1.0, 0.0, 1.0, 1.7453292519943295e-11), None)]
add_row("D8-REVIT-CENSUS-0929", "ArcCentreEnds", "ArcFromCentreAndEnds",
        "Centre-ends arc (kernel ArcFromCentreAndEnds): the arc runs counter-clockwise about the centre from the start point, its radius is the distance centre-start, the end point only gives the end direction (a far or a near end point on the same ray gives the same arc), the sweep is the counter-clockwise angle from start to end direction in (0, 360) degrees including across the cut of the angle range, the length is radius times sweep in radians; a start or end within 1e-9 of the centre, equal start and end directions, and a sweep of 1e-9 degrees or less are refused.",
        "the pointer prompts, the arc preview, the constraint to a work plane, and the arc as a sketch element with its handles",
        [("c1", "radius, start angle, end angle, sweep, length and the end point of five arcs equal the closed form"), ("c2", "arcs crossing the angle cut and end points at 100 and 0.25 give the closed-form arc"),
         ("c3", "equal directions, a start or end at or 1e-9 from the centre and sweeps of exactly 1e-9 and of 1e-10 degrees are refused; 2e-9 from the centre and a 1e-8 degree sweep are accepted")],
        [("c1", "arccentre", c1), ("c2", "arccentre", c2), ("c3", "arccentre", c3)], "table of %d cases, angles by the complex phase and the modulo 360 rule" % (len(c1) + len(c2) + len(c3)), "ABS 1e-10 on the values (1e-12 for the tiny sweep)", "")

c1, c2, c3 = [], [], []
for s, e, r, bl in (((0.0, 0.0), (6.0, 0.0), 5.0, 1), ((0.0, 0.0), (6.0, 0.0), 5.0, -1), ((1.0, 1.0), (1.0, 9.0), 10.0, 1), ((-2.0, 3.0), (2.0, -3.0), 13.0, -1), ((0.0, 0.0), (1.0, 0.0), 100.0, 1)):
    c1.append(case("chord %s-%s, radius %g, bulge %d" % (s, e, r, bl), s + e + (r, float(bl)), arc_chord(s, e, r, bl), 1e-9))
c2.append(case("radius equal to half the chord gives a half circle (bulge left)", (0.0, 0.0, 6.0, 0.0, 3.0, 1.0), arc_chord((0.0, 0.0), (6.0, 0.0), 3.0, 1), 1e-9))
c2.append(case("radius equal to half the chord gives a half circle (bulge right)", (0.0, 0.0, 6.0, 0.0, 3.0, -1.0), arc_chord((0.0, 0.0), (6.0, 0.0), 3.0, -1), 1e-9))
c2.append(case("a chord of 2e-9 with radius 1e-8 is accepted", (0.0, 0.0, 2e-9, 0.0, 1e-8, 1.0), arc_chord((0.0, 0.0), (2e-9, 0.0), 1e-8, 1), 1e-9))
c2.append(case("radius 0.5 with chord 0.6 is accepted", (0.0, 0.0, 0.6, 0.0, 0.5, -1.0), arc_chord((0.0, 0.0), (0.6, 0.0), 0.5, -1), 1e-9))
c2.append(case("a very large radius gives a shallow arc", (0.0, 0.0, 2.0, 0.0, 1e6, 1.0), arc_chord((0.0, 0.0), (2.0, 0.0), 1e6, 1), 1e-6))
c3 += [case("radius just below half the chord is refused", (0.0, 0.0, 6.0, 0.0, 2.9999, 1.0), None), case("radius 0 is refused", (0.0, 0.0, 6.0, 0.0, 0.0, 1.0), None), case("negative radius is refused", (0.0, 0.0, 6.0, 0.0, -5.0, 1.0), None),
       case("bulge 0 is refused", (0.0, 0.0, 6.0, 0.0, 5.0, 0.0), None), case("bulge 2 is refused", (0.0, 0.0, 6.0, 0.0, 5.0, 2.0), None), case("coincident ends are refused", (1.0, 1.0, 1.0, 1.0, 5.0, 1.0), None),
       case("chord of exactly 1e-9 is refused", (0.0, 0.0, 1e-9, 0.0, 5.0, 1.0), None), case("nan radius is refused", (0.0, 0.0, 6.0, 0.0, NAN, 1.0), None), case("infinite radius is refused", (0.0, 0.0, 6.0, 0.0, INF, 1.0), None)]
add_row("D8-REVIT-CENSUS-0928", "ArcEndsRadius", "ArcFromEndsAndRadius",
        "Start-end-radius arc (kernel ArcFromEndsAndRadius): the shorter arc of the given radius through both ends that bulges to the left (1) or right (-1) of the way from start to end; its centre lies on the other side of the chord, its sweep is 2 asin(chord/(2 radius)) in (0, 180] degrees, its length is radius times sweep in radians, and its middle point lies on the bulge side; a radius equal to half the chord gives a half circle; a smaller radius, a radius that is not finite and above zero, coincident ends (chord 1e-9 or less) and a bulge other than 1 and -1 are refused.",
        "the pointer prompts, the choice among the four arcs that fit, and the sketch element behaviour",
        [("c1", "centre, sweep, length and middle point of five chords and radii equal the closed form (sagitta and the half-angle atan2)"), ("c2", "the half circle for radius = chord/2 on both sides and a 1e6 radius equal the closed form"),
         ("c3", "radius 2.9999 for chord 6, radius 0 or negative, bulge 0 or 2, coincident ends, a 1e-9 chord and non-finite radius are refused")],
        [("c1", "arcchord", c1), ("c2", "arcchord", c2), ("c3", "arcchord", c3)], "table of %d cases, expected from the sagitta and the half-angle atan2 in the oracle" % (len(c1) + len(c2) + len(c3)), "ABS 1e-9 on the values (1e-6 for the 1e6 radius)", "")

# --------------------------- polygons
c1, c2, c3 = [], [], []
for n in (3, 4, 5, 6, 8):
    c1.append(case("%d corners, radius 2, first corner at 0 degrees" % n, (0.0, 0.0, 2.0, float(n), 0.0), flat(poly_in((0.0, 0.0), 2.0, n, 0.0))))
c2.append(case("5 corners, centre (3,-1), radius 1.5, first corner at 17 degrees", (3.0, -1.0, 1.5, 5.0, 17.0), flat(poly_in((3.0, -1.0), 1.5, 5, 17.0))))
c2.append(case("4 corners, first corner at -90 degrees", (0.0, 0.0, 1.0, 4.0, -90.0), flat(poly_in((0.0, 0.0), 1.0, 4, -90.0))))
c2.append(case("3 corners, first corner at 450 degrees", (1.0, 1.0, 2.0, 3.0, 450.0), flat(poly_in((1.0, 1.0), 2.0, 3, 450.0))))
cnt = []
for n in (3, 10000):
    p = poly_in((0.0, 0.0), 1.0, n, 0.0)
    cnt.append(case("%d corners are accepted (count, first corner, last corner)" % n, (0.0, 0.0, 1.0, float(n), 0.0), [float(len(p)), p[0][0], p[0][1], p[-1][0], p[-1][1]], 1e-9))
for n in (2, 10001, 0, -4):
    cnt.append(case("%d corners are refused" % n, (0.0, 0.0, 1.0, float(n), 0.0), None))
for r in (0.0, -1.0, NAN, INF):
    c3.append(case("radius %s is refused" % r, (0.0, 0.0, r, 6.0, 0.0), None))
c3.append(case("not-a-number first-corner angle is refused", (0.0, 0.0, 1.0, 6.0, NAN), None))
c3.append(case("infinite first-corner angle is refused", (0.0, 0.0, 1.0, 6.0, INF), None))
add_row("D8-REVIT-CENSUS-0925", "PolygonInscribed", "PolygonInscribed",
        "Inscribed polygon (kernel PolygonInscribed): the n corners of a regular polygon lie on the circle of the given radius about the centre, counter-clockwise from a first corner at a given direction in degrees (n = 3, 4, 5, 6 and 8 at 0 degrees, and a shifted centre with 17, -90 and 450 degree first corners give the closed-form coordinates); n from 3 to 10000 is accepted and 2, 0, negative and above 10000 refused; a radius that is not finite and above zero, and a non-finite angle, are refused.",
        "the sketch prompts for the side count and the circle, the polygon as sketch lines with constraints, and the options bar",
        [("c1", "corners of regular polygons with 3, 4, 5, 6 and 8 corners equal r (cos, sin) of the closed form"), ("c2", "a shifted centre and first-corner directions 17, -90 and 450 degrees equal the closed form"),
         ("c3", "radius 0, negative, nan, infinity and a nan or infinite direction are refused"), ("c4", "3 and 10000 corners are accepted (count, first and last corner) and 2, 10001, 0 and -4 refused")],
        [("c1", "polyin", c1), ("c2", "polyin", c2), ("c3", "polyin", c3), ("c4", "polyincount", cnt)], "table of %d cases, corners from the complex roots of unity" % (len(c1) + len(c2) + len(c3) + len(cnt)), "ABS 1e-11 on the coordinates (1e-9 for the 10000-corner counts)", "")

c1, c2, c3 = [], [], []
for n in (3, 4, 6, 8):
    c1.append(case("%d sides, circle radius 2, first side touches at 0 degrees" % n, (0.0, 0.0, 2.0, float(n), 0.0), flat(poly_out((0.0, 0.0), 2.0, n, 0.0))))
c2.append(case("5 sides, centre (3,-1), radius 1.5, first side touches at 17 degrees", (3.0, -1.0, 1.5, 5.0, 17.0), flat(poly_out((3.0, -1.0), 1.5, 5, 17.0))))
c2.append(case("4 sides, first side touches at -90 degrees", (0.0, 0.0, 1.0, 4.0, -90.0), flat(poly_out((0.0, 0.0), 1.0, 4, -90.0))))
cnt = []
for n in (3, 10000):
    p = poly_out((0.0, 0.0), 1.0, n, 0.0)
    cnt.append(case("%d sides are accepted (count, first corner, last corner)" % n, (0.0, 0.0, 1.0, float(n), 0.0), [float(len(p)), p[0][0], p[0][1], p[-1][0], p[-1][1]], 1e-9))
for n in (2, 10001, 0, -4):
    cnt.append(case("%d sides are refused" % n, (0.0, 0.0, 1.0, float(n), 0.0), None))
for r in (0.0, -1.0, NAN, INF):
    c3.append(case("circle radius %s is refused" % r, (0.0, 0.0, r, 6.0, 0.0), None))
c3.append(case("not-a-number touch direction is refused", (0.0, 0.0, 1.0, 6.0, NAN), None))
c3.append(case("infinite touch direction is refused", (0.0, 0.0, 1.0, 6.0, INF), None))
add_row("D8-REVIT-CENSUS-0926", "PolygonCircumscribed", "PolygonCircumscribed",
        "Circumscribed polygon (kernel PolygonCircumscribed): the n sides of a regular polygon all touch the circle of the given radius, the first side at a given direction in degrees; the corners (found as the crossings of neighbouring tangent lines: n = 3, 4, 6 and 8, a shifted centre with 17 and -90 degree touch directions) lie at distance r / cos(pi/n), counter-clockwise, the first half a step before the first touch direction; n from 3 to 10000 is accepted and 2, 0, negative and above 10000 refused; a radius that is not finite and above zero and a non-finite direction are refused.",
        "the sketch prompts, the polygon as sketch lines tangent to the circle, and the options bar",
        [("c1", "corners for 3, 4, 6 and 8 sides equal the crossings of neighbouring tangent lines of the circle"), ("c2", "a shifted centre with touch directions 17 and -90 degrees equals the closed form"),
         ("c3", "radius 0, negative, nan, infinity and a nan or infinite direction are refused"), ("c4", "3 and 10000 sides are accepted (count, first and last corner) and 2, 10001, 0 and -4 refused")],
        [("c1", "polyout", c1), ("c2", "polyout", c2), ("c3", "polyout", c3), ("c4", "polyoutcount", cnt)], "table of %d cases, corners as tangent-line crossings solved by Cramer's rule" % (len(c1) + len(c2) + len(c3) + len(cnt)), "ABS 1e-11 on the coordinates (1e-9 for the 10000-side counts)", "")

# --------------------------- corner
c1, c2, c3 = [], [], []
cross_cases = [((0.0, 0.0), (4.0, 0.0), (2.0, -3.0), (2.0, 5.0), "crossing inside both"), ((0.0, 0.0), (2.0, 0.0), (6.0, 1.0), (6.0, 4.0), "both need extending"),
               ((0.0, 0.0), (4.0, 4.0), (1.0, 5.0), (3.0, 3.0), "one inside, one extended"), ((1.0, 1.0), (3.0, 2.0), (0.0, 6.0), (2.0, 4.0), "oblique lines"),
               ((5.0, 5.0), (7.0, 5.0), (2.0, 0.0), (2.0, 3.0), "the corner lies before both starts")]
for a0, a1, b0, b1, nm in cross_cases:
    c1.append(case(nm, a0 + a1 + b0 + b1, corner(a0, a1, b0, b1), 1e-10))
c2.append(case("segments that meet at a shared end: ta = 1 and tb = 0", (0.0, 0.0, 3.0, 0.0, 3.0, 0.0, 3.0, 4.0), corner((0.0, 0.0), (3.0, 0.0), (3.0, 0.0), (3.0, 4.0)), 1e-10))
c2.append(case("the order of the lines does not move the corner", (2.0, -3.0, 2.0, 5.0, 0.0, 0.0, 4.0, 0.0), corner((2.0, -3.0), (2.0, 5.0), (0.0, 0.0), (4.0, 0.0)), 1e-10))
c2.append(case("a reversed first segment gives negative parameters", (4.0, 0.0, 0.0, 0.0, 2.0, -3.0, 2.0, 5.0), corner((4.0, 0.0), (0.0, 0.0), (2.0, -3.0), (2.0, 5.0)), 1e-10))
c2.append(case("first segment of 2e-9 is accepted", (0.0, 0.0, 2e-9, 0.0, 1e-9, -1.0, 1e-9, 1.0), corner((0.0, 0.0), (2e-9, 0.0), (1e-9, -1.0), (1e-9, 1.0)), 1e-6))
c2.append(case("second segment of 2e-9 is accepted", (-1.0, 0.0, 1.0, 0.0, 0.0, -1e-9, 0.0, 1e-9), corner((-1.0, 0.0), (1.0, 0.0), (0.0, -1e-9), (0.0, 1e-9)), 1e-6))
c2.append(case("long first and unit second segment with sine 5e-12 are solved", (0.0, 0.0, 1000.0, 0.0, 0.0, 1.0, 1.0, 1.0 + 5e-12), corner((0.0, 0.0), (1000.0, 0.0), (0.0, 1.0), (1.0, 1.0 + 5e-12)), 1e-3))
c3 += [case("parallel lines are refused", (0.0, 0.0, 1.0, 0.0, 0.0, 1.0, 1.0, 1.0), None), case("the same line is refused", (0.0, 0.0, 1.0, 0.0, 2.0, 0.0, 3.0, 0.0), None),
       case("zero-length first segment is refused", (1.0, 1.0, 1.0, 1.0, 0.0, 0.0, 1.0, 5.0), None), case("zero-length second segment is refused", (0.0, 0.0, 1.0, 0.0, 3.0, 3.0, 3.0, 3.0), None),
       case("first segment of exactly 1e-9 is refused", (0.0, 0.0, 1e-9, 0.0, 0.0, -1.0, 0.0, 1.0), None), case("second segment of exactly 1e-9 is refused", (0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1e-9), None),
       case("angle with sine 1e-11 gives a far corner", (0.0, 0.0, 1.0, 0.0, 0.0, 1.0, 1.0, 1.0 + 1e-11), corner((0.0, 0.0), (1.0, 0.0), (0.0, 1.0), (1.0, 1.0 + 1e-11)), 1e-3),
       case("sine exactly 1e-12 is refused", (0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0, 1e-12), None),
       case("long first and unit second segment with sine 5e-13 are refused", (0.0, 0.0, 1000.0, 0.0, 0.0, 1.0, 1.0, 1.0 + 5e-13), None),
       case("unit first and long second segment with sine 5e-13 are refused", (0.0, 0.0, 1.0, 0.0, 0.0, 1.0, 1000.0, 1.0 + 5e-10), None),
       case("angle with sine 1e-13 is refused", (0.0, 0.0, 1.0, 0.0, 0.0, 1.0, 1.0, 1.0 + 1e-13), None), case("not-a-number end is refused", (0.0, 0.0, NAN, 0.0, 0.0, 1.0, 1.0, 1.0), None)]
add_row("D8-REVIT-CENSUS-0881", "TrimExtendCorner", "CornerOfSegments",
        "Trim/extend to a corner (kernel CornerOfSegments): the corner is the crossing of the two infinite lines through the segments, reported with where it lies along each segment (0 at the first end, 1 at the second; inside 0..1 means that segment is trimmed, outside it must be extended, negative before the first end); parallel or identical lines (sine of the angle 1e-12 or less), segments of 1e-9 or less and non-finite ends are refused, and a line pair with sine 1e-11 is still solved.",
        "picking the two elements and the side to keep, the host constraints, and the change of the elements' geometry",
        [("c1", "corner point and both parameters of five line pairs equal the exact rational solution"), ("c2", "a shared end gives parameters 1 and 0, swapped order and a reversed first segment give the matching results"),
         ("c3", "parallel and identical lines, a 1e-9 segment, a sine of 1e-13 and non-finite input are refused; a sine of 1e-11 is solved")],
        [("c1", "corner", c1), ("c2", "corner", c2), ("c3", "corner", c3)], "table of %d cases solved exactly with fractions" % (len(c1) + len(c2) + len(c3)), "ABS 1e-10 on the point and parameters (1e-3 for the 1e11 corner)", "")

# --------------------------- snaps
c1, c2, c3 = [], [], []
for v, inc in ((3.2, 1.0), (3.7, 1.0), (-3.2, 1.0), (-3.7, 1.0), (10.0, 2.5), (6.3, 2.5), (0.0, 5.0), (1234.5678, 0.01), (7.0, 20.0), (-7.0, 20.0)):
    c1.append(case("length %g to increment %g" % (v, inc), (v, inc), snap_len(v, inc), 1e-9))
for v, inc in ((0.25, 0.5), (-0.25, 0.5), (1.5, 1.0), (-1.5, 1.0), (2.5, 1.0), (-2.5, 1.0), (0.24, 0.5), (0.2501, 0.5), (-0.2501, 0.5), (-0.24, 0.5)):
    c2.append(case("tie rule: %g to increment %g" % (v, inc), (v, inc), snap_len(v, inc), 1e-12))
for v, inc, nm in ((1.0, 0.0, "increment 0"), (1.0, -1.0, "negative increment"), (1.0, NAN, "nan increment"), (1.0, INF, "infinite increment"), (NAN, 1.0, "nan value"), (INF, 1.0, "infinite value")):
    c3.append(case(nm + " is refused", (v, inc), None))
add_row("D8-REVIT-CENSUS-0950", "SnapLengthIncrement", "SnapLength",
        "Length snap increments (kernel SnapLength): a typed or picked length snaps to the nearest multiple of the increment (3.2 and 3.7 to 1, -3.7, 6.3 to 2.5, 1234.5678 to 0.01, 7 to 20), a value half way between two multiples goes to the one of larger magnitude (0.25 to 0.5, -1.5 to 1, 2.5 to 1) and a value just below half goes down; an increment that is not finite and above zero, and a value that is not finite, are refused.",
        "which increments the application offers, the interplay with other snaps and the on-screen readout",
        [("c1", "ten lengths snapped to increments 1, 2.5, 0.01, 5 and 20 equal the closed form"), ("c2", "ties go to the larger magnitude for positive and negative values and values just off a tie go to the nearer multiple"), ("c3", "an increment of 0, negative, nan or infinity and a nan or infinite value are refused")],
        [("c1", "snaplen", c1), ("c2", "snaplen", c2), ("c3", "snaplen", c3)], "table of %d cases, exact rational arithmetic on the doubles" % (len(c1) + len(c2) + len(c3)), "ABS 1e-9 (1e-12 for the tie cases)", "")

c1, c2, c3 = [], [], []
for v, inc in ((42.0, 15.0), (47.0, 15.0), (100.0, 45.0), (13.0, 5.0), (0.0, 10.0), (200.0, 90.0), (359.0, 1.0), (123.4, 0.5)):
    c1.append(case("angle %g to increment %g" % (v, inc), (v, inc), snap_ang(v, inc), 1e-9))
for v, inc in ((359.0, 10.0), (355.0, 10.0), (-5.0, 10.0), (-4.0, 10.0), (-30.0, 15.0), (725.0, 15.0), (360.0, 360.0), (190.0, 360.0), (170.0, 360.0), (-190.0, 360.0)):
    c2.append(case("wrap: angle %g to increment %g" % (v, inc), (v, inc), snap_ang(v, inc), 1e-9))
for v, inc, nm in ((10.0, 0.0, "increment 0"), (10.0, -5.0, "negative increment"), (10.0, 360.0001, "increment 360.0001"), (10.0, NAN, "nan increment"), (NAN, 5.0, "nan angle"), (INF, 5.0, "infinite angle")):
    c3.append(case(nm + " is refused", (v, inc), None))
c3.append(case("increment 360 is accepted", (100.0, 360.0), snap_ang(100.0, 360.0), 1e-9))
add_row("D8-REVIT-CENSUS-0951", "SnapAngleIncrement", "SnapAngle",
        "Angular snap increments (kernel SnapAngle, degrees): an angle snaps to the nearest multiple of the increment (42 and 47 to 15, 100 to 45, 123.4 to 0.5), ties go to the larger magnitude, and the result is brought into [0, 360) (359 to 10 gives 0, -5 to 10 gives 350, -30 to 15 gives 330, 725 to 15 gives 15); an increment of 360 is accepted and above 360, zero, negative or not finite is refused, and a non-finite angle is refused.",
        "which angular increments the application offers and how they combine with the length increments",
        [("c1", "eight angles snapped to increments 15, 45, 5, 10, 90, 1 and 0.5 equal the closed form"), ("c2", "wrap-around and tie cases (359 and 355 to 10, -5, -4, -30, 725, 360, 190, 170, -190) equal the closed form in [0, 360)"),
         ("c3", "increments 0, negative, 360.0001 and nan and a nan or infinite angle are refused; increment 360 is accepted")],
        [("c1", "snapang", c1), ("c2", "snapang", c2), ("c3", "snapang", c3)], "table of %d cases, exact rational arithmetic on the doubles" % (len(c1) + len(c2) + len(c3)), "ABS 1e-9 on the angle", "")

# --------------------------- curtain grid
def gcase(label, L, h, rule, val, just=0, off=0.0, ang=0.0, tol=1e-9):
    return case(label, (L, h, float(rule), val, float(just), off, ang), grid_oracle(L, h, rule, val, just, off, ang), tol)


def gcount(label, L, rule, val, just=0, off=0.0):
    return case(label, (L, 0.0, float(rule), val, float(just), off, 0.0), grid_count_oracle(L, 0.0, rule, val, just, off), 0.0)


c1, c2, c3 = [], [], []
for L, d, jst, off in ((10.0, 3.0, 0, 0.0), (10.0, 2.0, 0, 0.0), (10.0, 3.0, 2, 0.0), (10.0, 3.0, 1, 0.0), (10.0, 3.0, 0, 1.0), (10.0, 3.0, 2, 0.5), (10.0, 4.0, 1, 1.0), (7.5, 2.5, 0, 0.0), (10.0, 3.0, 0, 4.0), (10.0, 3.0, 0, -1.0), (10.0, 20.0, 0, 0.0)):
    c1.append(gcase("length %g, distance %g, %s, offset %g" % (L, d, ("beginning", "centre", "end")[jst], off), L, 0.0, 1, d, jst, off))
c2.append(gcase("beginning offset -4 (the pattern starts before the wall)", 10.0, 0.0, 1, 3.0, 0, -4.0))
c2.append(gcase("centre offset -8", 10.0, 0.0, 1, 3.0, 1, -8.0))
c2.append(gcase("end offset -3 (the pattern starts beyond the end)", 10.0, 0.0, 1, 3.0, 2, -3.0))
c2.append(gcase("lean 20 degrees at height 3", 10.0, 3.0, 1, 3.0, 0, 0.0, 20.0))
c2.append(gcase("lean -35 degrees at height 2.5", 10.0, 2.5, 1, 4.0, 2, 0.0, -35.0))
for off, nm in ((2e-9, "2e-9 from the start is kept"), (5e-10, "5e-10 from the start is dropped"), (1e-9, "exactly 1e-9 from the start is dropped")):
    c2.append(gcase("line " + nm, 6.0, 0.0, 1, 2.0, 0, off))
for off, nm in ((2e-9, "2e-9 from the end is kept"), (5e-10, "5e-10 from the end is dropped")):
    c2.append(gcase("line " + nm, 6.0, 0.0, 1, 2.0, 2, off))
c2.append(gcase("a very fine layout of 12 panels from a distance of 0.5", 6.0, 0.0, 1, 0.5, 0, 0.0))
c2.append(gcase("line exactly 1e-9 from the end is dropped", 6.0, 0.0, 1, 2.0, 2, 1e-9))

for L, d, nm in ((1e6, 1.0, "exactly a million panels"), (1000001.0, 1.0, "a million and one panels"), (1e6, 2.0, "half a million panels"), (2e6, 2.0, "a million panels of width 2"),
                 (2000002.0, 2.0, "a million and one panels of width 2"), (1e5, 0.05, "two million panels of width 0.05")):
    c3.append(gcount("distance layout, " + nm, L, 1, d))
c3 += [gcase("distance 0 is refused", 10.0, 0.0, 1, 0.0), gcase("negative distance is refused", 10.0, 0.0, 1, -1.0), gcase("nan distance is refused", 10.0, 0.0, 1, NAN),
       gcase("a beginning offset of exactly one distance repeats the pattern", 10.0, 0.0, 1, 3.0, 0, 3.0), gcase("a centre offset of one distance repeats the pattern", 10.0, 0.0, 1, 3.0, 1, 3.0)]
add_row("D8-REVIT-CENSUS-0133", "GridFixedDistance", "CurtainGridLines with the fixed-distance rule",
        "Curtain grid with a fixed distance (kernel CurtainGridLines, FixedDistance): grid lines sit at the pattern reference plus whole multiples of the distance, kept where they fall strictly more than 1e-9 inside the length (the reference is the offset from the start, the length minus the offset from the end, or the middle plus the offset); the lines lean by height times tan(angle); the panel widths between 0, the lines and the length follow; a distance that is zero, negative or not a number is refused, and a layout of more than a million panels (length / distance above 1e6) is refused while exactly a million is accepted.",
        "the grid-line command with its pick options, the mullion generation at the lines, curtain panels and the interplay with the host wall",
        [("c1", "eleven length, distance, justification and offset combinations give the closed-form lines, tops and panel widths"), ("c2", "leaning lines (20 and -35 degrees), lines 2e-9 and 5e-10 and exactly 1e-9 from the ends, and a 12-panel layout equal the exact rational result"),
         ("c3", "999999 lines for a million panels is accepted, a million and one refused, distances 0, negative and nan refused, offsets of one distance repeat the pattern")],
        [("c1", "grid", c1), ("c2", "grid", c2), ("c3", "gridmix", c3)], "table of %d cases solved with exact fractions in the oracle" % (len(c1) + len(c2) + len(c3)), "ABS 1e-9 on the positions (count cases exact)", "")

c1, c2, c3 = [], [], []
for L, n in ((10.0, 1), (10.0, 2), (10.0, 3), (10.0, 4), (9.0, 7), (1.0, 8)):
    c1.append(gcase("%d equal panels over length %g" % (n, L), L, 0.0, 2, float(n)))
for val, nm in ((0.0, "0 panels"), (-2.0, "-2 panels"), (2.5, "2.5 panels"), (0.9999999, "0.9999999 panels"), (NAN, "nan panels"), (INF, "infinite panels")):
    c2.append(gcase(nm + " are refused", 10.0, 0.0, 2, val))
c2.append(gcount("a million panels are accepted", 10.0, 2, 1e6))
c2.append(gcount("a million and one panels are refused", 10.0, 2, 1000001.0))
c3.append(gcase("lean 45 degrees at height 4", 8.0, 4.0, 2, 4.0, 0, 0.0, 45.0))
c3.append(gcase("lean -60 degrees at height 1.5", 8.0, 1.5, 2, 3.0, 0, 0.0, -60.0))
c3.append(gcase("angle 89.9 degrees is accepted", 8.0, 1.0, 2, 2.0, 0, 0.0, 89.9, 1e-6))
for ang in (90.0, -90.0, 95.0, NAN):
    c3.append(gcase("angle %s is refused" % ang, 8.0, 1.0, 2, 2.0, 0, 0.0, ang))
for L in (0.0, -3.0, NAN, INF):
    c3.append(gcase("length %s is refused" % L, L, 1.0, 2, 2.0))
for h in (-1.0, NAN, INF):
    c3.append(gcase("height %s is refused" % h, 8.0, h, 2, 2.0))
c3.append(gcase("height 0 is accepted", 8.0, 0.0, 2, 2.0))
add_row("D8-REVIT-CENSUS-0134", "GridFixedNumber", "CurtainGridLines with the fixed-number rule",
        "Curtain grid with a fixed number of divisions (kernel CurtainGridLines, FixedNumber): n equal panels (n a whole number from 1 to 1e6) put n-1 lines at length * k / n; 1 gives no interior line; 0, negative, fractional, not-a-number and infinite counts and more than a million are refused; the lines lean by height times tan(angle) for angles strictly between -90 and 90 degrees (89.9 accepted, 90, -90, 95 and nan refused); a length that is zero, negative or not finite and a height that is negative or not finite are refused while height 0 is accepted.",
        "the grid-line command with its pick options, the mullion generation at the lines, curtain panels and the interplay with the host wall",
        [("c1", "1, 2, 3, 4, 7 and 8 equal panels give the closed-form lines and panel widths"), ("c2", "counts 0, -2, 2.5, 0.9999999, nan and infinity are refused, a million is accepted and a million and one refused"),
         ("c3", "lean angles 45, -60 and 89.9 give base + height tan(angle); angles 90, -90, 95 and nan, lengths 0, -3, nan and infinity and heights -1, nan and infinity are refused")],
        [("c1", "grid", c1), ("c2", "gridmix", c2), ("c3", "grid", c3)], "table of %d cases" % (len(c1) + len(c2) + len(c3)), "ABS 1e-9 on the positions (1e-6 for the 89.9 degree lean)", "")

c1, c2, c3 = [], [], []
for L, s in ((10.0, 3.0), (10.0, 2.5), (10.0, 5.0), (10.0, 10.0), (10.0, 20.0), (9.0, 2.0), (1.0, 0.3), (0.6, 0.2), (0.9, 0.3), (1.0, 0.1)):
    c1.append(gcase("length %g, largest panel %g" % (L, s), L, 0.0, 3, s))
for L, s, nm in ((3.000000002, 1.0, "quotient 3 + 2e-9 counts as 3 (within 3e-9)"), (3.000000004, 1.0, "quotient 3 + 4e-9 is above 3"), (1.0000000005, 1.0, "quotient 1 + 5e-10 counts as 1"),
                 (1.0000000015, 1.0, "quotient 1 + 1.5e-9 is above 1"), (100.00000005, 1.0, "quotient 100 + 5e-8 counts as 100 (within 1e-7)"), (100.0000002, 1.0, "quotient 100 + 2e-7 is above 100"),
                 (0.9999999995, 1.0, "quotient just below 1 is 1 panel"), (3.0, 1.0, "quotient exactly 3")):
    c2.append(gcase(nm, L, 0.0, 3, s))
for L, s_, nm in ((1e6, 1.0, "exactly a million panels"), (1000001.0, 1.0, "a million and one panels"), (2e6, 2.0, "a million panels of width 2"),
                  (2000002.0, 2.0, "a million and one panels of width 2"), (1e5, 0.05, "two million panels of width 0.05")):
    c3.append(gcount("maximum layout, " + nm, L, 3, s_))
c3 += [gcase("spacing 0 is refused", 10.0, 0.0, 3, 0.0), gcase("negative spacing is refused", 10.0, 0.0, 3, -2.0), gcase("nan spacing is refused", 10.0, 0.0, 3, NAN),
       gcase("lean 30 degrees, height 2, spacing 4", 10.0, 2.0, 3, 4.0, 0, 0.0, 30.0)]
add_row("D8-REVIT-CENSUS-0135", "GridMaxSpacing", "CurtainGridLines with the maximum-spacing rule",
        "Curtain grid with a maximum spacing (kernel CurtainGridLines, MaxSpacing): the fewest equal panels no wider than the spacing, so n = ceil(length / spacing) panels and n-1 lines at length * k / n (a spacing larger than the length gives one panel and no line); a quotient within 1e-9 (relative to max(1, quotient)) of a whole number counts as that number, so 0.6 / 0.2 gives 3 panels, quotient 3 + 2e-9 gives 3 and 3 + 4e-9 gives 4; a million panels are accepted, a million and one refused; spacings of 0, negative and nan are refused.",
        "the grid-line command with its pick options, mullion generation, and how the layout reacts when the host wall is resized",
        [("c1", "ten length and spacing pairs, including 0.6 / 0.2 and 0.9 / 0.3, give the closed-form panels"), ("c2", "quotients just inside and just beyond the 1e-9 relative noise margin (near 1, 3 and 100) give the exact-rational panel counts"),
         ("c3", "a million panels are accepted and a million and one refused; spacings 0, -2 and nan are refused; a 30 degree lean gives the closed-form tops")],
        [("c1", "grid", c1), ("c2", "grid", c2), ("c3", "gridmix", c3)], "table of %d cases, panel counts from the exact rational quotient with the stated noise margin" % (len(c1) + len(c2) + len(c3)), "ABS 1e-9 on the positions (count cases exact)", "")

c1, c2, c3 = [], [], []
for L, m in ((10.0, 3.0), (10.0, 2.5), (10.0, 5.0), (10.0, 10.0), (10.0, 20.0), (9.0, 2.0), (0.9, 0.3), (0.6, 0.2), (7.0, 0.1)):
    c1.append(case("length %g, smallest panel %g" % (L, m), (L, 0.0, 4.0, m, 0.0, 0.0, 0.0), grid_oracle(L, 0.0, 4, m, 0, 0.0, 0.0), 1e-9))
for L, m, nm in ((3.000000002, 1.0, "quotient 3 + 2e-9 counts as 3"), (3.000000004, 1.0, "quotient 3 + 4e-9 is above 3"), (2.9999999980, 1.0, "quotient 3 - 2e-9 counts as 3"), (2.9999999960, 1.0, "quotient 3 - 4e-9 is below 3"),
                 (1.0000000005, 1.0, "quotient 1 + 5e-10 counts as 1"), (0.9999999995, 1.0, "quotient 1 - 5e-10 counts as 1"), (0.9999999985, 1.0, "quotient 1 - 1.5e-9 is below 1: still one panel"),
                 (100.00000005, 1.0, "quotient 100 + 5e-8 counts as 100"), (99.9999998, 1.0, "quotient 100 - 2e-7 is below 100 by more than the margin"), (0.5, 1.0, "length shorter than the minimum gives one panel")):
    c2.append(case(nm, (L, 0.0, 4.0, m, 0.0, 0.0, 0.0), grid_oracle(L, 0.0, 4, m, 0, 0.0, 0.0), 1e-9))
c2.append(case("quotient 2 - 1.5e-9 counts as 2 (margin grows with the quotient)", (1.9999999985, 0.0, 4.0, 1.0, 0.0, 0.0, 0.0), grid_oracle(1.9999999985, 0.0, 4, 1.0, 0, 0.0, 0.0), 1e-9))
c2.append(case("quotient 2 + 1.5e-9 counts as 2", (2.0000000015, 0.0, 4.0, 1.0, 0.0, 0.0, 0.0), grid_oracle(2.0000000015, 0.0, 4, 1.0, 0, 0.0, 0.0), 1e-9))
c3.append(case("one and a half million panels are refused", (1.5e6, 0.0, 4.0, 1.0, 0.0, 0.0, 0.0), None))
c3.append(case("a denormal minimum spacing gives an infinite quotient and is refused", (1.0, 0.0, 4.0, 1e-320, 0.0, 0.0, 0.0), None))
for m in (0.0, -1.0, NAN):
    c3.append(case("minimum spacing %s is refused" % m, (10.0, 0.0, 4.0, m, 0.0, 0.0, 0.0), None))
c3.append(case("1e6 panels (length 1e6, minimum 1) are accepted", (1e6, 0.0, 4.0, 1.0, 0.0, 0.0, 0.0), grid_count_oracle(1e6, 0.0, 2, 1e6, 0, 0.0), 0.0))
c3 += [case("a million panels of width 2 are accepted", (2e6, 0.0, 4.0, 2.0, 0.0, 0.0, 0.0), grid_count_oracle(2e6, 0.0, 2, 1e6, 0, 0.0), 0.0),
       case("a million and one panels of width 2 are refused", (2000002.0, 0.0, 4.0, 2.0, 0.0, 0.0, 0.0), None), case("two million panels of width 0.05 are refused", (1e5, 0.0, 4.0, 0.05, 0.0, 0.0, 0.0), None),
       case("a million and one panels are refused", (1000001.0, 0.0, 4.0, 1.0, 0.0, 0.0, 0.0), None), case("length 0 is refused", (0.0, 0.0, 4.0, 1.0, 0.0, 0.0, 0.0), None),
       case("lean 25 degrees at height 3", (10.0, 3.0, 4.0, 4.0, 0.0, 0.0, 25.0), grid_oracle(10.0, 3.0, 4, 4.0, 0, 0.0, 25.0), 1e-9),
       case("angle 90 is refused", (10.0, 3.0, 4.0, 4.0, 0.0, 0.0, 90.0), None)]
add_row("D8-REVIT-CENSUS-0136", "GridMinSpacing", "CurtainGridMinSpacing (over CurtainGridLines)",
        "Curtain grid with a minimum spacing (kernel CurtainGridMinSpacing): the most equal panels each at least the spacing wide, n = floor(length / spacing) but never fewer than 1, n-1 lines at length * k / n; a quotient within 1e-9 (relative to max(1, quotient)) of a whole number counts as that number (3 + 2e-9 and 3 - 2e-9 give 3 panels, 3 - 4e-9 gives 2, 3 + 4e-9 gives 3); a length shorter than the spacing gives one panel; a spacing of 0, negative or nan, more than a million panels (also for a spacing so small that the quotient is infinite), a length of 0 and a lean angle of 90 degrees are refused.",
        "the grid-line command, the mullion generation, and the host wall",
        [("c1", "nine length and spacing pairs, including 0.9 / 0.3 and 0.6 / 0.2, give the closed-form panels"), ("c2", "quotients inside and beyond the 1e-9 noise margin near 1, 3 and 100 and a length below the spacing give the exact-rational panel counts"),
         ("c3", "spacings 0, -1 and nan, a million and one panels, length 0 and angle 90 are refused; a million panels are accepted; a 25 degree lean gives the closed-form tops")],
        [("c1", "grid", c1), ("c2", "grid", c2), ("c3", "gridmix", c3)], "table of %d cases" % (len(c1) + len(c2) + len(c3)), "ABS 1e-9 on the positions (count cases exact)", "")

# --------------------------- rebar layouts
c1, c2, c3 = [], [], []
for L, s in ((1.0, 0.25), (1.0, 0.3), (0.9, 0.3), (0.0, 0.1), (2.5, 2.5), (2.5, 2.4999), (6.0, 0.15), (0.3, 1.0), (0.6, 0.2)):
    c1.append(case("array length %g, largest spacing %g" % (L, s), (0.0, L, s, 0.0, 0.0), bars_oracle(0, L, s, 0.0, 0.0), 1e-12))
for L, nm in ((3.0000000009, "quotient 3 + 9e-10 counts as 3 (4 bars)"), (3.0000000011, "quotient 3 + 1.1e-9 is above 3 (5 bars)"), (3.000000005, "quotient 3 + 5e-9 is above 3 (5 bars)"), (2.9999999991, "quotient 3 - 9e-10"), (1.0000000009, "quotient 1 + 9e-10 counts as 1 (2 bars)"), (1.0000000011, "quotient 1 + 1.1e-9 (3 bars)")):
    c2.append(case(nm, (0.0, L, 1.0, 0.0, 0.0), bars_oracle(0, L, 1.0, 0.0, 0.0), 1e-12))
c3 += [case("spacing 0 is refused", (0.0, 1.0, 0.0, 0.0, 0.0), None), case("negative spacing is refused", (0.0, 1.0, -0.2, 0.0, 0.0), None), case("negative array length is refused", (0.0, -0.5, 0.2, 0.0, 0.0), None),
       case("nan spacing is refused", (0.0, 1.0, NAN, 0.0, 0.0), None), case("array length 0 gives one bar", (0.0, 0.0, 0.2, 0.0, 0.0), bars_oracle(0, 0.0, 0.2, 0.0, 0.0), 1e-12),
       case("a tiny negative length is refused", (0.0, -1e-12, 0.2, 0.0, 0.0), None)]
add_row("D8-REVIT-CENSUS-0171", "RebarMaxSpacing", "ComputeBarLayout with the maximum-spacing rule",
        "Rebar set with a maximum spacing (kernel ComputeBarLayout, MaximumSpacing): the fewest bars whose equal centre-to-centre spacing does not exceed the limit, i.e. count = ceil(array length / spacing - 1e-9) + 1 with the actual spacing array length / (count - 1) and span (count - 1) * spacing (nine length and spacing pairs, including 0.9 / 0.3 and 0.6 / 0.2); the 1e-9 absolute noise margin is exact on both sides (3 + 9e-10 gives 4 bars, 3 + 1.1e-9 gives 5); a length of 0 gives one bar; a spacing that is zero, negative or nan and a negative length are refused.",
        "the set-layout drop-down and its editing, bar sets on host elements, the drawing of the bars and the schedule of the bar set",
        [("c1", "nine length and spacing pairs give the closed-form count, spacing and span"), ("c2", "array lengths 3 + 9e-10, 3 + 1.1e-9, 3 + 5e-9, 3 - 9e-10, 1 + 9e-10 and 1 + 1.1e-9 give the exact-rational bar counts"),
         ("c3", "spacing 0, negative and nan, negative lengths are refused and length 0 gives one bar")],
        [("c1", "bars", c1), ("c2", "bars", c2), ("c3", "bars", c3)], "table of %d cases, counts from the exact rational quotient" % (len(c1) + len(c2) + len(c3)), "ABS 1e-12 on spacing and span (count cases exact)", "")

c1, c2, c3 = [], [], []
for L, dia, clr in ((3.0, 0.5, 0.5), (3.5, 0.5, 0.5), (0.9, 0.1, 0.2), (0.0, 0.5, 0.5), (1.0, 0.0, 0.4), (2.0, 0.016, 0.034), (0.4, 0.5, 0.5), (10.0, 0.032, 0.0)):
    c1.append(case("array length %g, bar diameter %g, clear gap %g" % (L, dia, clr), (1.0, L, 0.0, clr, dia), bars_oracle(1, L, 0.0, clr, dia), 1e-12))
for L, nm in ((2.9999999991, "quotient 3 - 9e-10 counts as 3 (4 bars)"), (2.9999999989, "quotient 3 - 1.1e-9 is below 3 (3 bars)"), (2.999999995, "quotient 3 - 5e-9 (3 bars)"), (3.0000000009, "quotient 3 + 9e-10 (4 bars)"), (0.9999999991, "quotient 1 - 9e-10 (2 bars)"), (0.9999999989, "quotient 1 - 1.1e-9 (1 bar)")):
    c2.append(case(nm, (1.0, L, 0.0, 0.5, 0.5), bars_oracle(1, L, 0.0, 0.5, 0.5), 1e-12))
c3 += [case("diameter plus gap of 0 is refused", (1.0, 1.0, 0.0, 0.0, 0.0), None), case("negative pitch is refused", (1.0, 1.0, 0.0, 0.1, -0.5), None), case("negative array length is refused", (1.0, -0.5, 0.0, 0.5, 0.5), None),
       case("nan clear gap is refused", (1.0, 1.0, 0.0, NAN, 0.5), None), case("nan diameter is refused", (1.0, 1.0, 0.0, 0.5, NAN), None), case("a negative gap that leaves a positive pitch is accepted", (1.0, 2.0, 0.0, -0.1, 0.5), bars_oracle(1, 2.0, 0.0, -0.1, 0.5), 1e-12),
       case("a tiny negative length is refused", (1.0, -1e-12, 0.0, 0.5, 0.5), None)]
add_row("D8-REVIT-CENSUS-0173", "RebarMinClear", "ComputeBarLayout with the minimum-clear-spacing rule",
        "Rebar set with a minimum clear gap (kernel ComputeBarLayout, MinimumClearSpacing): the most bars that keep at least the gap between bar surfaces, i.e. count = floor(array length / (bar diameter + gap) + 1e-9) + 1 with the actual centre spacing array length / (count - 1) (eight diameter and gap combinations); the 1e-9 absolute noise margin is exact on both sides (3 - 9e-10 gives 4 bars, 3 - 1.1e-9 gives 3); a pitch (diameter plus gap) that is zero, negative or nan and a negative length are refused.",
        "the set-layout drop-down and its editing, bar sets on host elements, the drawing and schedule of the bar set",
        [("c1", "eight length, diameter and gap combinations give the closed-form count, spacing and span"), ("c2", "array lengths 3 - 9e-10, 3 - 1.1e-9, 3 - 5e-9, 3 + 9e-10, 1 - 9e-10 and 1 - 1.1e-9 give the exact-rational bar counts"),
         ("c3", "pitch 0, negative or nan, negative length are refused, and a negative gap leaving a positive pitch is accepted")],
        [("c1", "bars", c1), ("c2", "bars", c2), ("c3", "bars", c3)], "table of %d cases, counts from the exact rational quotient" % (len(c1) + len(c2) + len(c3)), "ABS 1e-12 on spacing and span (count cases exact)", "")

# --------------------------- loads
LG = ("g", "G1", "permanent", "standard")
scen1, scen2, scen3 = [], [], []
ops = [LG]
for i, a in enumerate(sorted(ACTIONS)):
    ops.append(("c", "G1", "A%d" % i, a, "imposed", "long"))
scen1.append(load_scenario("every listed action class is accepted", ops))
ops = [LG]
for i, d in enumerate(sorted(DURATIONS)):
    ops.append(("c", "G1", "D%d" % i, "variable", "wind", d))
scen1.append(load_scenario("every listed duration class is accepted", ops))
ops = [LG, ("c", "G1", "X1", "Permanent", "imposed", "long"), ("c", "G1", "X2", "seismic ", "imposed", "long"), ("c", "G1", "X3", "dead", "imposed", "long"), ("c", "G1", "X4", "", "imposed", "long"),
       ("c", "G1", "X5", "variable", "imposed", "Long"), ("c", "G1", "X6", "variable", "imposed", "eternal"), ("c", "G1", "X7", "variable", "imposed", ""), ("c", "G1", "ok", "variable", "imposed", "short")]
scen2.append(load_scenario("action and duration names are exact, case-sensitive and from the lists", ops))
ops = [LG, ("c", "G1", "", "variable", "imposed", "long"), ("c", "G1", "dup", "variable", "imposed", "long"), ("c", "G1", "dup", "permanent", "snow", "short"), ("c", "NoSuchGroup", "z", "variable", "imposed", "long"),
       ("g", "G2", "variable", "exclusive"), ("c", "G2", "dup", "variable", "wind", "short"), ("c", "G2", "other", "variable", "wind", "short")]
scen2.append(load_scenario("empty names, a name used twice (also across groups) and an unknown group are refused", ops))
ops = [("g", "A", "permanent", "standard"), ("g", "B", "variable", "exclusive"), ("g", "C", "accidental", "together"), ("g", "A", "variable", "standard"), ("g", "", "variable", "standard"),
       ("g", "D", "seismic", "standard"), ("g", "E", "Permanent", "standard"), ("g", "F", "variable", "alone"), ("g", "G", "variable", "Standard"), ("g", "H", "variable", ""), ("g", "I", "", "standard")]
scen3.append(load_scenario("group types and relations from the lists, a repeated or empty group name refused", ops))
add_row("D8-REVIT-CENSUS-2164", "LoadCaseRules", "LoadManager::AddGroup and AddCase",
        "Load cases in load groups (kernel LoadManager, action classes of the load standards): a case goes into an existing group, needs a name that is not empty and not used by any case in any group, an action class from {permanent, variable, accidental, seismic} and a duration class from {permanent, long, medium, short, instantaneous}, matched exactly and case-sensitively; a group needs a unique non-empty name, a type from {permanent, variable, accidental} and a relation from {standard, exclusive, together}; refused requests change nothing.",
        "the load case dialogs, the analytical solver's handling of the cases, natures and the editing of cases in the project browser",
        [("c1", "all four action classes and all five duration classes are accepted"), ("c2", "wrong-case, trailing-space, unknown and empty action and duration names are refused, and the count of stored cases is only the accepted ones; empty and repeated case names (also across groups) and an unknown group are refused"),
         ("c3", "group types and relations outside the lists, empty and repeated group names are refused and leave the group count at the accepted ones")],
        [("c1", "loads", scen1), ("c2", "loads", scen2), ("c3", "loads", scen3)], "%d scenarios of ordered operations; expectations from a state machine written from the stated rules" % (len(scen1) + len(scen2) + len(scen3)), "exact (accepted or refused, counts)", "")

scen1, scen2, scen3 = [], [], []
ops = [LG]
for i, n in enumerate(("selfweight", "imposed", "snow", "wind", "thermal", "other")):
    ops.append(("c", "G1", "N%d" % i, "variable", n, "medium"))
scen1.append(load_scenario("each of the six listed load natures is accepted", ops))
ops = [LG, ("c", "G1", "w", "variable", "Wind", "medium"), ("c", "G1", "live", "variable", "live", "medium"), ("c", "G1", "dead", "variable", "dead", "medium"), ("c", "G1", "e", "variable", "", "medium"),
       ("c", "G1", "sl", "variable", "snow load", "medium"), ("c", "G1", "sp", "variable", " snow", "medium"), ("c", "G1", "seis", "variable", "seismic", "medium"), ("c", "G1", "ok", "variable", "snow", "medium")]
scen2.append(load_scenario("names outside the list, wrong case and padded names are refused", ops))
ops = [LG, ("g", "G2", "variable", "together"), ("c", "G1", "a", "permanent", "selfweight", "permanent"), ("c", "G2", "b", "variable", "imposed", "medium"), ("c", "G2", "c", "variable", "bogus", "medium"), ("c", "G1", "d", "accidental", "thermal", "instantaneous")]
scen3.append(load_scenario("natures are accepted in any group and a refused nature leaves the stored cases as they were", ops))
add_row("D8-REVIT-CENSUS-2166", "LoadNatureRules", "LoadManager::AddCase load-type check",
        "Nature of a load case (kernel LoadManager, the load type of AddCase): the six natures selfweight, imposed, snow, wind, thermal and other are accepted, in any load group; any other text (a different case such as Wind, live, dead, an empty text, snow load, a padded text, seismic) is refused and the case is not stored.",
        "the nature drop-down in the dialogs, nature-dependent analysis, the standard's partial factors per nature and the project browser",
        [("c1", "each of the six natures is accepted"), ("c2", "Wind, live, dead, empty, snow load, ' snow' and seismic are refused and only the valid case is stored"), ("c3", "natures are accepted in two groups of different type, and a bogus nature in the second group is refused with the stored count unchanged")],
        [("c1", "loads", scen1), ("c2", "loads", scen2), ("c3", "loads", scen3)], "%d scenarios of ordered operations" % (len(scen1) + len(scen2) + len(scen3)), "exact (accepted or refused, counts)", "")

base_ops = [LG, ("c", "G1", "dead", "permanent", "selfweight", "permanent"), ("c", "G1", "live", "variable", "imposed", "medium"), ("c", "G1", "wind", "variable", "wind", "short"), ("g", "G2", "accidental", "standard"), ("c", "G2", "fire", "accidental", "other", "instantaneous")]
scen1, scen2, scen3 = [], [], []
scen1.append(load_scenario("two combinations with factors, a zero and a negative factor and a case of another group", base_ops + [("k", "ULS1", ["dead", "live"], [1.35, 1.5]), ("k", "ULS2", ["dead", "wind", "fire"], [1.0, 0.0, -0.5]), ("k", "SLS", ["dead"], [1.0])]))
scen1.append(load_scenario("a combination of one case with a large and a tiny factor", base_ops + [("k", "big", ["live"], [1e300]), ("k", "tiny", ["wind"], [1e-300])]))
scen2.append(load_scenario("empty name, no factors, a repeated name, an unknown case and a repeated case in one combination are refused",
                           base_ops + [("k", "", ["dead"], [1.0]), ("k", "none", [], []), ("k", "ok", ["dead", "live"], [1.0, 1.0]), ("k", "ok", ["wind"], [1.0]), ("k", "unknown", ["dead", "nothing"], [1.0, 1.0]), ("k", "twice", ["dead", "dead"], [1.0, 1.0])]))
scen2.append(load_scenario("non-finite factors are refused", base_ops + [("k", "nanf", ["dead"], [NAN]), ("k", "inff", ["dead"], [INF]), ("k", "minf", ["dead", "live"], [1.0, -INF]), ("k", "fine", ["dead", "live"], [1.0, 1.5])]))
scen3.append(load_scenario("a refused combination leaves earlier combinations and their factors as they were",
                           base_ops + [("k", "first", ["dead", "live"], [1.2, 1.6]), ("k", "first", ["wind"], [9.0]), ("k", "second", ["wind", "ghost"], [5.0, 6.0]), ("k", "third", ["fire"], [2.5])]))
scen3.append(load_scenario("combination names are case-sensitive and a case may appear in several combinations", base_ops + [("k", "ULS", ["dead"], [1.0]), ("k", "uls", ["dead"], [2.0]), ("k", "ULS ", ["dead"], [3.0])]))
add_row("D8-REVIT-CENSUS-2165", "LoadCombinationRules", "LoadManager::AddCombination",
        "Load combinations (kernel LoadManager): a combination is a unique non-empty name with a non-empty list of existing load cases (from any group), each once, with a finite factor each (zero, negative and very large or small factors are fine); the combinations are kept in order with their factors; a combination with an empty name, no factors, a name already used (case-sensitive), an unknown case, a repeated case or a non-finite factor is refused and changes nothing.",
        "combination dialogs, the standard's generated combination sets and their usage and state, the analysis of combinations and the XML exchange format",
        [("c1", "valid combinations of one to three cases with factors 1.35, 1.5, 1, 0, -0.5, 1e300 and 1e-300 are accepted and stored in order"),
         ("c2", "an empty name, no factors, a repeated name, an unknown case, a repeated case, nan, infinite and minus-infinite factors are refused"),
         ("c3", "after refused requests the earlier combinations and factors are unchanged; combination names that differ in case or padding are different")],
        [("c1", "loads", scen1), ("c2", "loads", scen2), ("c3", "loads", scen3)], "%d scenarios of ordered operations" % (len(scen1) + len(scen2) + len(scen3)), "exact (accepted or refused, counts and the stored factors)", "")

# ------------------------------------------------------------------ order of rows and sanity pass
ORDER = ["0870", "0871", "0877", "0878", "0879", "0880", "0885", "0886", "0887", "0888", "0890", "0892", "0868", "0869", "0929", "0928", "0925", "0926", "0881", "0950", "0951",
         "0133", "0134", "0135", "0136", "0171", "0173", "2164", "2166", "2165"]
ROWS.sort(key=lambda r: ORDER.index(r["id"][-4:]))
assert len(ROWS) == 30 and len({r["id"] for r in ROWS}) == 30, len(ROWS)
# sentences that go with the checks of the support header: refusals empty a result list / carry an error message
for r in ROWS:
    k = r["key"]
    if k in ("RotateCopy", "ArrayNumber", "ArrayMoveToSecond", "ArrayMoveToLast", "ArrayAngle", "ScalePoints", "ScaleNumeric", "OffsetNumeric", "OffsetCopy", "PolygonInscribed", "PolygonCircumscribed"):
        r["statement"] = r["statement"] + " A refused request leaves the result list empty even when it held points before."
        cid, text = r["clauses"][-1] if k not in ("PolygonInscribed", "PolygonCircumscribed") else r["clauses"][2]
        r["clauses"] = [(c, (t + "; every refusal leaves a pre-filled result list empty") if c == cid else t) for c, t in r["clauses"]]
    if k.startswith("Grid"):
        r["statement"] = r["statement"] + " Every refusal carries a non-empty error message."
        r["clauses"] = [(c, (t + "; every refusal carries an error message") if c == "c3" or (k == "GridFixedNumber" and c == "c2") else t) for c, t in r["clauses"]]
for r in ROWS:
    assert [c[0] for c in r["clauses"]] == [g[0] for g in r["groups"]], r["id"]
    for cid, kind, cases in r["groups"]:
        assert cases, (r["id"], cid)

# oracle self-checks that do not call the code under test
_p = (3.0, 1.0)
for _a, _b in (((0.0, 2.0), (4.0, 2.0)), ((1.5, -0.5), (2.0, 0.5))):
    _m = mirror(_p, _a, _b)
    _mm = mirror(_m, _a, _b)
    assert abs(_mm[0] - _p[0]) < 1e-12 and abs(_mm[1] - _p[1]) < 1e-12  # reflection twice is the identity
assert math.isclose(math.hypot(*[a - b for a, b in zip(rotate((5.0, 1.0), (1.0, 1.0), 37.0), (1.0, 1.0))]), math.hypot(4.0, 0.0))
_pg = poly_out((0.0, 0.0), 2.0, 6, 0.0)
assert all(abs(math.hypot(*v) - 2.0 / math.cos(math.pi / 6)) < 1e-12 for v in _pg)  # tangent-crossing corners at r / cos(pi/n)
_pg = poly_in((0.0, 0.0), 2.0, 6, 0.0)
assert abs(_pg[1][0] - 1.0) < 1e-12 and abs(_pg[1][1] - math.sqrt(3)) < 1e-12
assert corner((0.0, 0.0), (4.0, 0.0), (2.0, -3.0), (2.0, 5.0)) == [2.0, 0.0, 0.5, 0.375]
assert snap_len(2.5, 1.0) == [3.0] and snap_len(-2.5, 1.0) == [-3.0] and snap_ang(-5.0, 10.0) == [350.0]
assert bars_oracle(0, 1.0, 0.3, 0, 0)[0] == 5.0 and bars_oracle(1, 3.0, 0, 0.5, 0.5)[0] == 4.0
assert grid_oracle(10.0, 0.0, 3, 3.0, 0, 0.0, 0.0)[0] == 3.0 and grid_oracle(0.6, 0.0, 3, 0.2, 0, 0.0, 0.0)[0] == 2.0
assert abs(arc_chord((0.0, 0.0), (6.0, 0.0), 5.0, 1)[2] - 2 * math.degrees(math.asin(0.6))) < 1e-9

# ------------------------------------------------------------------ emit
KIND_CALL = {
    "mirror": "CheckMirror", "rotate": "CheckRotate", "rotateset": "CheckRotateSet", "linear": "CheckLinearArray", "linearcount": "CheckLinearCount", "radial": "CheckRadialArray", "radialcount": "CheckRadialCount",
    "scale": "CheckScale", "offset": "CheckOffset", "arccentre": "CheckArcCentre", "arcchord": "CheckArcChord", "corner": "CheckCorner", "grid": "CheckGrid", "gridcount": "CheckGridCount",
    "bars": "CheckBars", "loads": "CheckLoads", "polyin": "CheckPolygon", "polyout": "CheckPolygon", "polyincount": "CheckPolygonCount", "polyoutcount": "CheckPolygonCount",
    "snaplen": "CheckSnap", "snapang": "CheckSnap",
}
EXTRA_ARG = {"polyin": ", false", "polyout": ", true", "polyincount": ", false", "polyoutcount": ", true", "snaplen": ", false", "snapang": ", true"}


def table_name(row, cid, sub=""):
    return "k_%s_%s%s" % (row["key"].lower(), cid, sub)


def emit():
    data = ["// GENERATED by tools/xo/family_harness/gen_census3.py - do not edit; regenerate with the script.",
            "// Expected values come from the independent Python oracle in that script (complex numbers, Fraction arithmetic, closed forms).",
            "#pragma once", "", "#include <limits>", "#include <vector>", "", '#include "../fam_revit_census_bim_support.h"', "", "namespace %s {" % NS, ""]
    tests = ["// GENERATED by tools/xo/family_harness/gen_census3.py - do not edit; regenerate with the script.",
             "// One registered test per Register row; each runs only its own row's cases from data/fam_revit_census_bim_data.h through fam_revit_census_bim_support.h.",
             '#include "data/fam_revit_census_bim_data.h"', '#include "fam_revit_census_bim_support.h"', '#include "test_registry.h"', ""]
    rows_out = []
    for r in ROWS:
        calls = []
        for cid, kind, cases in r["groups"]:
            if kind == "gridmix":
                # value cases carry a tolerance above 0; count cases (wanting {lines, panels} or a refusal) carry tolerance 0
                vals = [c for c in cases if c[3] != 0.0]
                cnts = [c for c in cases if c[3] == 0.0]
                parts = [(vals, "grid", ""), (cnts, "gridcount", "_n")]
            else:
                parts = [(cases, kind, "")]
            for cs, kd, sub in parts:
                if not cs:
                    continue
                nm = table_name(r, cid, sub)
                if kd == "loads":
                    lines = ["inline const std::vector<LoadScenario> %s = {" % nm]
                    for sc in cs:
                        ops = ", ".join("{%d, {%s}, %s, %s}" % (k, ", ".join(cstr(x) for x in s), vlist(f), "true" if w else "false") for k, s, f, w in sc["ops"])
                        lines.append("    {%s, {%s}, {%s}, %s}," % (cstr(sc["label"]), ops, ", ".join(str(x) for x in sc["counts"]), vlist(sc["factors"])))
                    lines.append("};")
                else:
                    lines = ["inline const std::vector<Case> %s = {" % nm]
                    for (lb, inp, want, tol) in cs:
                        lines.append("    {%s, %s, %s, %s}," % (cstr(lb), vlist(inp), vlist(want), num(tol)))
                    lines.append("};")
                data += lines + [""]
                calls.append((cid, KIND_CALL[kd], nm, EXTRA_ARG.get(kd, "")))
        data_end = None
        tname = "FamRevitCensusBim" + r["key"]
        body = ["D8_EXTRA_TEST(%s) {" % tname]
        for cid, fn, nm, extra in calls:
            body.append("  // clause: %s %s" % (r["id"], cid))
            body.append("  %s::%s(\"%s\", \"%s\", %s::%s%s);" % (NS, fn, r["id"], cid, NS, nm, extra))
        body.append("}")
        tests += body + [""]
        split_id = "D8-REVIT-SPLITB-%d" % (4901 + ORDER.index(r["id"][-4:]))
        notes = ("P2 census3 2026-12-24: census row rewritten into a measurable clause set and pinned by a table-driven family test (tests/extra/fam_revit_census_bim_tests.cpp, data from "
                 "tools/xo/family_harness/gen_census3.py) of the kernel function(s) %s; statement narrowed to what the table pins; the part not pinned lives in %s; "
                 "comparison with the reference application's own results is not claimed." % (r["op"], split_id))
        rows_out.append({"id": r["id"], "test": "extra::" + tname, "statement": r["statement"], "corpus": r["corpus"], "tolerance": {"class": "ABS", "threshold": r["tol"]}, "notes": notes,
                         "clauses": [{"id": c, "text": t} for c, t in r["clauses"]], "split_id": split_id, "op": r["op"], "rest": r["rest"]})
    data += ["}  // namespace %s" % NS, ""]
    return "\n".join(data), "\n".join(tests), json.dumps(rows_out, indent=1, sort_keys=True) + "\n"


def main():
    d, t, rj = emit()
    outs = [(OUT_DATA, d), (OUT_TESTS, t), (OUT_ROWS, rj)]
    if "--check" in sys.argv:
        bad = [p for p, s in outs if not os.path.exists(p) or open(p, encoding="utf-8").read() != s]
        if bad:
            print("DIFFERS: " + ", ".join(bad))
            sys.exit(1)
        print("outputs identical")
        return
    for p, s in outs:
        os.makedirs(os.path.dirname(p), exist_ok=True)
        with open(p, "w", encoding="utf-8", newline="\n") as f:
            f.write(s)
    ncases = sum(len(g[2]) for r in ROWS for g in r["groups"])
    print("rows %d, tables %d cases" % (len(ROWS), ncases))


main()
