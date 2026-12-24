#!/usr/bin/env python3
"""Generator of the census7 family (lane census7): Rhino, SketchUp, Archicad and Revit census rows that the kernel answers with a small closed-form function.

    python3 tools/xo/family_harness/gen_census7.py            writes the three outputs
    python3 tools/xo/family_harness/gen_census7.py --check    fails when a committed output differs

Outputs: dino8-kernel/tests/extra/data/fam_censusseven_data.h (case tables), dino8-kernel/tests/extra/fam_censusseven_tests.cpp (one registered test per row)
and tools/xo/family_harness/census7_rows.json (narrowed statements, corpus, clauses and remainder text for the Register).

Every expected value is computed here, outside the C++, from closed forms: quaternion rotation (lines), exact decimal arithmetic (dimension text), complex
exponentials (polygons), exact rational arithmetic (arrays, linetype, plot scale), power iteration (best-fit line), and the ISO 216 sheet sizes.
Python 3.9, standard library only."""
import cmath
import json
import math
import os
import re
import sys
from decimal import Decimal, ROUND_HALF_EVEN
from fractions import Fraction

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
DATA = os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censusseven_data.h")
TESTS = os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censusseven_tests.cpp")
ROWS = os.path.join(ROOT, "tools", "xo", "family_harness", "census7_rows.json")
NAN = float("nan")
INF = float("inf")

# ---------------------------------------------------------------------------------------------------------------------------------
# literals
# ---------------------------------------------------------------------------------------------------------------------------------


def cd(v):
    if isinstance(v, bool):
        return "true" if v else "false"
    if isinstance(v, int):
        return str(v)
    if v != v:
        return "std::numeric_limits<double>::quiet_NaN()"
    if v == INF:
        return "std::numeric_limits<double>::infinity()"
    if v == -INF:
        return "-std::numeric_limits<double>::infinity()"
    r = repr(float(v))
    if r.startswith("-0.0") and r == "-0.0":
        return "-0.0"
    return r


def cs(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n") + '"'


def v3(p):
    return "{%s, %s, %s}" % (cd(p[0]), cd(p[1]), cd(p[2]))


def v2(p):
    return "{%s, %s}" % (cd(p[0]), cd(p[1]))


def vec_of(items, fmt):
    return "{" + ", ".join(fmt(i) for i in items) + "}"


# ---------------------------------------------------------------------------------------------------------------------------------
# oracles
# ---------------------------------------------------------------------------------------------------------------------------------


def unit(v):
    n = math.sqrt(sum(c * c for c in v))
    return [c / n for c in v]


def cross(a, b):
    return [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]]


def qrot(v, axis, ang):
    """v turned about the unit axis by ang radians (right-hand rule), by the Euler-Rodrigues quaternion form"""
    w = math.cos(ang / 2.0)
    u = [math.sin(ang / 2.0) * c for c in axis]
    uv = cross(u, v)
    uuv = cross(u, uv)
    return [v[i] + 2.0 * w * uv[i] + 2.0 * uuv[i] for i in range(3)]


def add(a, b):
    return [a[i] + b[i] for i in range(len(a))]


def scale(a, k):
    return [c * k for c in a]


def round_mult(v, m):
    """v rounded to the nearest multiple of m, a half going away from zero; exact rational arithmetic on the stored doubles, double product"""
    if m <= 0:
        return v
    q = Fraction(v) / Fraction(m)
    n = math.floor(q + Fraction(1, 2)) if q >= 0 else -math.floor(-q + Fraction(1, 2))
    qd = v / m
    nd = -math.floor(-qd + 0.5) if qd < 0 else math.floor(qd + 0.5)
    if n != nd:
        raise SystemExit("ambiguous rounding case v=%r m=%r: pick values away from a half" % (v, m))
    return float(n) * m


def num_text(v, dec, zin):
    exact = Decimal(v)
    tail = (abs(exact) * (Decimal(10) ** dec)) % 1
    if tail == Decimal("0.5"):
        raise SystemExit("exact decimal tie at %d decimals for %r: printf rounding of an exact half differs between libraries; pick another value" % (dec, v))
    d = Decimal(v).quantize(Decimal(1).scaleb(-dec), rounding=ROUND_HALF_EVEN)
    s = format(d, "f")
    if s.startswith("-") and set(s[1:]) <= set("0."):
        s = s[1:]
    if (zin & 8) and "." in s:
        s = s.rstrip("0")
        if s.endswith("."):
            s = s[:-1]
    if zin & 4:
        neg = s.startswith("-")
        body = s[1:] if neg else s
        if body.startswith("0."):
            body = body[1:]
        s = ("-" if neg else "") + body
    return s


STYLE0 = dict(dec=2, rnd=0.0, lfac=1.0, zin=0, prefix="", suffix="", alt=False, altd=2, altf=25.4, altrnd=0.0, altz=0, altprefix="", altsuffix="", below=False)


def dim_texts(st, measured):
    primary = st["prefix"] + num_text(round_mult(measured * st["lfac"], st["rnd"]), st["dec"], st["zin"]) + st["suffix"]
    if not st["alt"]:
        return primary, "", primary
    alt = st["altprefix"] + num_text(round_mult(measured * st["altf"], st["altrnd"]), st["altd"], st["altz"]) + st["altsuffix"]
    return primary, alt, primary + ("\n" if st["below"] else " ") + alt


def style_cpp(st):
    return "{%d, %s, %s, %d, %s, %s, %s, %d, %s, %s, %d, %s, %s, %s}" % (st["dec"], cd(st["rnd"]), cd(st["lfac"]), st["zin"], cs(st["prefix"]), cs(st["suffix"]), cd(st["alt"]), st["altd"], cd(st["altf"]),
                                                                          cd(st["altrnd"]), st["altz"], cs(st["altprefix"]), cs(st["altsuffix"]), cd(st["below"]))


# ---------------------------------------------------------------------------------------------------------------------------------
# tables
# ---------------------------------------------------------------------------------------------------------------------------------
TABLES = []   # (c++ type, name, [case literals])
ROWDEFS = []  # one dict per row
COUNTS = {}   # row id -> {clause: n}


def table(ctype, name, cases):
    TABLES.append((ctype, name, cases))


def tally(rid, clause):
    COUNTS.setdefault(rid, {})
    COUNTS[rid][clause] = COUNTS[rid].get(clause, 0) + 1


# ----- angled line ---------------------------------------------------------------------------------------------------------------
def angle_case(rid, label, clause, start, ref, ang, length, normal=(0.0, 0.0, 1.0), default_normal=False, refuse=False, tol=1e-13):
    tally(rid, clause)
    if refuse:
        end = (0.0, 0.0, 0.0)
    else:
        d = qrot(unit(ref), unit(normal), ang)
        end = add(start, scale(d, length))
    return "{%s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s}" % (cs(label), cs(clause), v3(start), v3(ref), cd(ang), cd(length), v3(normal), cd(default_normal), cd(refuse), v3(end), cd(tol))


def build_angle(rid):
    P = math.pi
    c = []
    A = lambda *a, **k: c.append(angle_case(rid, *a, **k))
    for deg in (0, 30, 45, 90, 135, 180, 270, -90, -30, 360, 450):
        A("turn %s degrees about z" % deg, "c1", (1.0, 2.0, 3.0), (2.0, 0.0, 0.0), deg * P / 180.0, 5.0)
    A("one and a half turns plus a quarter", "c1", (0.0, 0.0, 0.0), (0.0, 1.0, 0.0), 2.0 * P + 0.5, 1.0)
    A("start away from the origin, reference along y", "c1", (-4.0, 7.5, 2.0), (0.0, 3.0, 0.0), 1.0, 2.0)
    A("about x, reference along y, 90 degrees", "c2", (0.0, 0.0, 0.0), (0.0, 1.0, 0.0), P / 2.0, 1.0, normal=(1.0, 0.0, 0.0))
    A("about x, reference along z, 90 degrees", "c2", (0.0, 0.0, 0.0), (0.0, 0.0, 1.0), P / 2.0, 1.0, normal=(1.0, 0.0, 0.0))
    A("about y, reference along z, 60 degrees", "c2", (1.0, 1.0, 1.0), (0.0, 0.0, 2.0), P / 3.0, 3.0, normal=(0.0, 1.0, 0.0))
    A("about y, reference along x, -45 degrees", "c2", (0.0, 2.0, 0.0), (1.0, 0.0, 0.0), -P / 4.0, 2.0, normal=(0.0, 1.0, 0.0))
    A("about the diagonal, reference square to it, 60 degrees", "c2", (0.0, 0.0, 0.0), (1.0, -1.0, 0.0), P / 3.0, 2.0, normal=(1.0, 1.0, 1.0))
    A("about the diagonal, reference square to it, 200 degrees", "c2", (2.0, -1.0, 0.5), (1.0, 0.0, -1.0), 200.0 * P / 180.0, 1.5, normal=(1.0, 1.0, 1.0))
    A("about a tilted axis, 25 degrees", "c2", (0.0, 0.0, 0.0), (0.0, 3.0, -2.0), 25.0 * P / 180.0, 4.0, normal=(2.0, 3.0, 6.0))
    A("normal of length 7 gives the same as the unit normal", "c3", (1.0, 2.0, 3.0), (3.0, 4.0, 0.0), 0.7, 2.0, normal=(0.0, 0.0, 7.0))
    A("reference of length 5 is used as a direction", "c3", (1.0, 2.0, 3.0), (3.0, 4.0, 0.0), 0.7, 2.0)
    A("negative length runs backwards", "c3", (1.0, 2.0, 3.0), (1.0, 0.0, 0.0), 0.7, -2.5)
    A("length 0 gives a line of no length", "c3", (1.0, 2.0, 3.0), (1.0, 0.0, 0.0), 0.7, 0.0)
    A("length 100 scales the direction", "c3", (0.0, 0.0, 0.0), (1.0, 0.0, 0.0), 0.7, 100.0)
    A("reference part along the normal is kept (90 degrees)", "c4", (0.0, 0.0, 0.0), (1.0, 0.0, 1.0), P / 2.0, 1.0)
    A("reference part along the normal is kept (30 degrees, tilted)", "c4", (1.0, 1.0, 1.0), (2.0, 1.0, 3.0), P / 6.0, 3.0)
    A("reference along the normal does not turn", "c4", (0.0, 0.0, 0.0), (0.0, 0.0, 2.0), 1.1, 4.0)
    A("no normal given means the z axis (30 degrees)", "c5", (1.0, 2.0, 3.0), (1.0, 0.0, 0.0), P / 6.0, 2.0, default_normal=True)
    A("no normal given means the z axis (reference along y)", "c5", (0.0, 0.0, 0.0), (0.0, 1.0, 0.0), P / 2.0, 3.0, default_normal=True)
    A("zero reference refused", "c6", (0.0, 0.0, 0.0), (0.0, 0.0, 0.0), 0.5, 1.0, refuse=True)
    A("zero normal refused", "c6", (0.0, 0.0, 0.0), (1.0, 0.0, 0.0), 0.5, 1.0, normal=(0.0, 0.0, 0.0), refuse=True)
    A("angle not a number refused", "c6", (0.0, 0.0, 0.0), (1.0, 0.0, 0.0), NAN, 1.0, refuse=True)
    A("angle infinite refused", "c6", (0.0, 0.0, 0.0), (1.0, 0.0, 0.0), INF, 1.0, refuse=True)
    A("length not a number refused", "c6", (0.0, 0.0, 0.0), (1.0, 0.0, 0.0), 0.5, NAN, refuse=True)
    A("length infinite refused", "c6", (0.0, 0.0, 0.0), (1.0, 0.0, 0.0), 0.5, INF, refuse=True)
    table("AngleLineCase", "k_angle_line", c)


def build_vertical(rid):
    c = []

    def V(label, clause, start, length, up=(0.0, 0.0, 1.0), default_up=False, refuse=False, tol=1e-13):
        tally(rid, clause)
        end = (0.0, 0.0, 0.0) if refuse else add(start, scale(unit(up), length))
        c.append("{%s, %s, %s, %s, %s, %s, %s, %s, %s}" % (cs(label), cs(clause), v3(start), cd(length), v3(up), cd(default_up), cd(refuse), v3(end), cd(tol)))
    V("up given, length 5", "c1", (1.0, 2.0, 3.0), 5.0, default_up=True)
    V("no up given gives the z axis, negative length goes down", "c1", (1.0, 2.0, 3.0), -4.0, default_up=True)
    V("length 0 gives a line of no length", "c1", (1.0, 2.0, 3.0), 0.0, default_up=True)
    V("up along z with length 2.5", "c1", (0.0, 0.0, 0.0), 2.5)
    V("up of length 4 is a direction only", "c2", (0.0, 0.0, 1.0), 3.0, up=(0.0, 0.0, 4.0))
    V("up along x", "c2", (0.0, 1.0, 0.0), 2.0, up=(1.0, 0.0, 0.0))
    V("up along negative y", "c2", (0.0, 1.0, 0.0), 2.0, up=(0.0, -2.0, 0.0))
    V("up (1,2,2) has length 3", "c2", (1.0, 1.0, 1.0), 6.0, up=(1.0, 2.0, 2.0))
    V("up (2,3,6) has length 7, negative length", "c2", (0.5, 0.5, 0.5), -7.0, up=(2.0, 3.0, 6.0))
    V("zero up refused", "c3", (0.0, 0.0, 0.0), 1.0, up=(0.0, 0.0, 0.0), refuse=True)
    V("length not a number refused", "c3", (0.0, 0.0, 0.0), NAN, refuse=True)
    V("length infinite refused", "c3", (0.0, 0.0, 0.0), INF, refuse=True)
    V("length negative infinite refused", "c3", (0.0, 0.0, 0.0), -INF, refuse=True)
    table("VerticalLineCase", "k_vertical_line", c)


def build_midpoint(rid):
    c = []

    def M(label, clause, mid, end, tol=0.0):
        tally(rid, clause)
        frm = [2 * Fraction(mid[i]) - Fraction(end[i]) for i in range(3)]
        c.append("{%s, %s, %s, %s, %s, %s}" % (cs(label), cs(clause), v3(mid), v3(end), v3([float(x) for x in frm]), cd(tol)))
    M("middle at the origin", "c1", (0.0, 0.0, 0.0), (1.0, 2.0, 3.0))
    M("middle away from the origin", "c1", (4.0, -2.0, 1.0), (5.0, 0.0, 4.0))
    M("end below the middle", "c1", (0.0, 0.0, 10.0), (0.0, 0.0, 4.0))
    M("negative coordinates", "c1", (-3.0, -3.0, -3.0), (-5.0, -1.0, -9.0))
    M("non-binary decimals", "c1", (0.1, 0.2, 0.3), (0.7, -0.4, 0.9), tol=1e-15)
    M("middle equal to the end gives no length", "c2", (2.0, 3.0, 4.0), (2.0, 3.0, 4.0))
    M("one coordinate shared", "c2", (1.0, 5.0, 2.0), (1.0, 7.0, 2.0))
    M("large coordinates", "c3", (1e6, -1e6, 5e5), (1e6 + 3.0, -1e6 - 4.0, 5e5), tol=1e-9)
    table("MidpointLineCase", "k_midpoint_line", c)


# ----- best-fit line ---------------------------------------------------------------------------------------------------------------
def power_dir(pts):
    n = len(pts)
    m = [sum(p[i] for p in pts) / n for i in range(3)]
    cov = [[sum((p[i] - m[i]) * (p[j] - m[j]) for p in pts) for j in range(3)] for i in range(3)]
    if all(cov[i][j] == 0.0 for i in range(3) for j in range(3) if i != j):  # diagonal covariance: the longest axis is the answer
        k = max(range(3), key=lambda i: cov[i][i])
        return m, [1.0 if i == k else 0.0 for i in range(3)]
    v = [0.3, 0.5, 0.7]
    for _ in range(4000):
        w = [sum(cov[i][j] * v[j] for j in range(3)) for i in range(3)]
        nrm = math.sqrt(sum(c * c for c in w))
        v = [c / nrm for c in w]
    cv = [sum(cov[i][j] * v[j] for j in range(3)) for i in range(3)]
    lam = sum(cv[i] * v[i] for i in range(3))
    if max(abs(cv[i] - lam * v[i]) for i in range(3)) > 1e-12 * max(1.0, abs(lam)):
        raise SystemExit("power iteration did not converge: pick points with a clearer longest direction")
    return m, v


def build_bestfit(rid):
    c = []

    def B(label, clause, pts, ok=True, tol=1e-7):
        tally(rid, clause)
        if not ok:
            c.append("{%s, %s, %s, false, {0, 0, 0}, {0, 0, 0}, 0.0, %s}" % (cs(label), cs(clause), vec_of(pts, v3), cd(tol)))
            return
        m, d = power_dir(pts)
        ts = [sum((p[i] - m[i]) * d[i] for i in range(3)) for p in pts]
        a = [m[i] + min(ts) * d[i] for i in range(3)]
        b = [m[i] + max(ts) * d[i] for i in range(3)]
        sq = sum(sum((p[i] - m[i]) ** 2 for i in range(3)) - t * t for p, t in zip(pts, ts))
        rms = math.sqrt(max(0.0, sq) / len(pts))
        c.append("{%s, %s, %s, true, %s, %s, %s, %s}" % (cs(label), cs(clause), vec_of(pts, v3), v3(a), v3(b), cd(rms), cd(tol)))
    B("two points", "c1", [(0.0, 0.0, 0.0), (3.0, 4.0, 0.0)])
    B("collinear along x", "c1", [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (3.0, 0.0, 0.0), (2.0, 0.0, 0.0)])
    B("collinear along a space diagonal", "c1", [(1.0, 1.0, 1.0), (2.0, 2.0, 2.0), (4.0, 4.0, 4.0), (0.0, 0.0, 0.0)])
    B("collinear, points in no order", "c1", [(5.0, 1.0, 0.0), (1.0, 1.0, 0.0), (3.0, 1.0, 0.0), (-2.0, 1.0, 0.0)])
    B("four points scattered by 0.1 across x", "c2", [(-2.0, 0.1, 0.0), (-2.0, -0.1, 0.0), (2.0, 0.1, 0.0), (2.0, -0.1, 0.0)])
    B("scatter in y and z", "c2", [(-3.0, 0.5, 0.25), (-3.0, -0.5, -0.25), (3.0, 0.5, -0.25), (3.0, -0.5, 0.25), (0.0, 0.0, 0.0)])
    B("tilted line with perpendicular scatter", "c2", [(0.0, 0.0, 0.0), (1.0, 1.0, 0.0), (2.0, 2.0, 0.0), (3.0, 3.0, 0.0), (0.5, 0.0, 0.0), (2.5, 3.0, 0.0)])
    B("longest spread is along z", "c2", [(0.2, 0.0, -5.0), (-0.2, 0.0, -5.0), (0.2, 0.0, 5.0), (-0.2, 0.0, 5.0)])
    B("slightly longer than wide still gives a line", "c3", [(1.00000001, 1.0, 0.0), (-1.00000001, 1.0, 0.0), (1.00000001, -1.0, 0.0), (-1.00000001, -1.0, 0.0)])
    B("no points refused", "c4", [], ok=False)
    B("one point refused", "c4", [(1.0, 2.0, 3.0)], ok=False)
    B("two equal points refused", "c4", [(1.0, 2.0, 3.0), (1.0, 2.0, 3.0)], ok=False)
    B("coordinate not a number refused", "c4", [(0.0, 0.0, 0.0), (NAN, 1.0, 1.0), (2.0, 2.0, 2.0)], ok=False)
    B("coordinate infinite refused", "c4", [(0.0, 0.0, 0.0), (1.0, INF, 1.0), (2.0, 2.0, 2.0)], ok=False)
    B("corners of a square have no longest direction", "c5", [(1.0, 1.0, 0.0), (-1.0, 1.0, 0.0), (1.0, -1.0, 0.0), (-1.0, -1.0, 0.0)], ok=False)
    B("corners of a cube have no longest direction", "c5", [(x, y, z) for x in (-1.0, 1.0) for y in (-1.0, 1.0) for z in (-1.0, 1.0)], ok=False)
    B("four points on a circle have no longest direction", "c5", [(2.0, 0.0, 0.0), (0.0, 2.0, 0.0), (-2.0, 0.0, 0.0), (0.0, -2.0, 0.0)], ok=False)
    table("BestFitCase", "k_best_fit", c)


# ----- dimension text -------------------------------------------------------------------------------------------------------------
def dim_case(rid, label, clause, measured, **over):
    st = dict(STYLE0)
    st.update(over)
    p, a, f = dim_texts(st, measured)
    tally(rid, clause)
    return "{%s, %s, %s, %s, %s, %s, %s}" % (cs(label), cs(clause), style_cpp(st), cd(measured), cs(p), cs(a), cs(f))


def valid_case(rid, label, clause, field, value, valid):
    tally(rid, clause)
    st = dict(STYLE0)
    key_map = {"dimlfac": "lfac", "dimdec": "dec", "dimrnd": "rnd", "dimzin": "zin", "dimaltd": "altd", "dimaltf": "altf", "dimaltrnd": "altrnd", "dimaltz": "altz"}
    if valid and field in key_map:
        st[key_map[field]] = int(value) if key_map[field] in ("dec", "zin", "altd", "altz") else value
    text = dim_texts(st, 12.3456)[0]
    if valid and field == "dimlunit" and int(value) != 2:
        text = "*"
    return "{%s, %s, %s, %s, %s, %s}" % (cs(label), cs(clause), cs(field), cd(value), cd(valid), cs(text))


def build_dim_factor(rid):
    c = []
    cv = []
    D = lambda *a, **k: c.append(dim_case(rid, *a, **k))
    for m, f, d in ((10.0, 1.0, 2), (10.0, 2.0, 2), (10.0, 0.5, 2), (12.7, 25.4, 3), (1000.0, 0.001, 4), (3.14159, 1.0, 3), (7.5, -1.0, 1), (100.0, 0.3048, 4), (10.0, 2.54, 2), (0.0, 7.0, 2), (-3.0, 2.0, 1), (45.0, 1.0 / 3.0, 5)):
        D("measured %s times factor %s, %d decimals" % (m, f, d), "c1", m, lfac=f, dec=d)
    D("factor before rounding multiple (1.3 x 2 = 2.6 to 0.5 gives 2.5)", "c2", 1.3, lfac=2.0, rnd=0.5)
    D("factor before rounding multiple (7 x 0.25 to 1 gives 2)", "c2", 7.0, lfac=0.25, rnd=1.0)
    D("factor before rounding multiple (3.3 x 3 = 9.9 to 5 gives 10)", "c2", 3.3, lfac=3.0, rnd=5.0)
    D("negative result rounds the same way", "c2", -1.3, lfac=2.0, rnd=0.5)
    D("a half goes away from zero (2.5 to 1 gives 3)", "c2", 1.25, lfac=2.0, rnd=1.0)
    D("a negative half goes away from zero (-2.5 to 1 gives -3)", "c2", -1.25, lfac=2.0, rnd=1.0)
    D("alternate text takes the raw value, not the factor (factor 3)", "c3", 10.0, lfac=3.0, alt=True, altf=2.0)
    D("alternate text takes the raw value (negative factor)", "c3", 10.0, lfac=-1.0, alt=True, altf=25.4)
    D("alternate text takes the raw value, alternate below", "c3", 4.0, lfac=0.5, alt=True, altf=10.0, below=True)
    for label, field, value, valid in (("factor 0 refused", "dimlfac", 0.0, False), ("factor not a number refused", "dimlfac", NAN, False), ("factor infinite refused", "dimlfac", INF, False),
                                       ("factor negative infinite refused", "dimlfac", -INF, False), ("factor 2 taken", "dimlfac", 2.0, True), ("factor -2 taken", "dimlfac", -2.0, True),
                                       ("factor 0.001 taken", "dimlfac", 0.001, True), ("factor negative zero refused (it is zero)", "dimlfac", -0.0, False)):
        cv.append(valid_case(rid, label, "c4", field, value, valid))
    for field, vals_bad, vals_ok in (("dimdec", (-1.0, 9.0), (0.0, 8.0)), ("dimrnd", (-1.0, NAN, INF), (0.0, 0.5)), ("dimlunit", (0.0, 6.0), (1.0, 2.0, 5.0)), ("dimfrac", (-1.0, 3.0), (0.0, 1.0, 2.0)),
                                     ("dimaunit", (-1.0, 4.0), (0.0, 3.0)), ("dimadec", (-1.0, 9.0), (0.0, 8.0)), ("dimaltu", (0.0, 6.0), (1.0, 5.0))):
        for v in vals_bad:
            cv.append(valid_case(rid, "%s %s refused" % (field, v), "c5", field, v, False))
        for v in vals_ok:
            cv.append(valid_case(rid, "%s %s taken" % (field, v), "c5", field, v, True))
    table("DimTextCase", "k_dimfactor_cases", c)
    table("DimValidCase", "k_dimfactor_valid", cv)


def build_dim_prefix(rid, rows):
    """rows: list of (label, clause, measured, overrides)"""
    c = []
    for label, clause, measured, over in rows:
        c.append(dim_case(rid, label, clause, measured, **over))
    return c


def build_dim_zero(rid):
    c = []
    cv = []
    D = lambda *a, **k: c.append(dim_case(rid, *a, **k))
    for m, d in ((0.5, 2), (-0.5, 2), (0.05, 2), (1.5, 2), (0.0, 2), (0.999, 2), (0.3, 1), (-0.007, 3), (0.4, 0)):
        D("leading zero left out, value %s at %d decimals" % (m, d), "c1", m, zin=4, dec=d)
    for m, d in ((1.5, 3), (2.0, 2), (0.0, 2), (10.0, 2), (100.0, 0), (0.125, 4), (-3.5, 3), (0.1, 8), (7.0, 0), (1.0000001, 3)):
        D("trailing zeros left out, value %s at %d decimals" % (m, d), "c2", m, zin=8, dec=d)
    for m, d in ((0.5, 2), (0.0, 2), (0.25, 3), (-0.5, 1), (2.0, 2), (0.07, 1)):
        D("both left out, value %s at %d decimals" % (m, d), "c3", m, zin=12, dec=d)
    for z in (1, 2, 3):
        D("low bits %d do not change decimal text" % z, "c4", 0.5, zin=z, dec=2)
    D("bits 1 and 4 together only apply bit 4", "c4", 0.5, zin=5, dec=2)
    D("bits 2, 4 and 8 all apply as 12 does", "c4", 0.5, zin=14, dec=3)
    D("all four bits as 12 does", "c4", 0.0, zin=15, dec=2)
    D("a value that rounds to zero loses its sign", "c5", -0.001, zin=0, dec=2)
    D("a value that rounds to zero loses its sign (both suppressions)", "c5", -0.001, zin=12, dec=2)
    D("negative zero", "c5", -0.0, zin=0, dec=2)
    for label, field, value, valid in (("zin -1 refused", "dimzin", -1.0, False), ("zin 16 refused", "dimzin", 16.0, False), ("zin 15 taken", "dimzin", 15.0, True),
                                       ("zin 0 taken", "dimzin", 0.0, True), ("zin 8 taken", "dimzin", 8.0, True)):
        cv.append(valid_case(rid, label, "c6", field, value, valid))
    table("DimTextCase", "k_dimzero_cases", c)
    table("DimValidCase", "k_dimzero_valid", cv)


def build_dim_alt(rid):
    c = []
    cv = []
    D = lambda *a, **k: c.append(dim_case(rid, *a, **k))
    for m, f, d in ((10.0, 25.4, 2), (1.0, 0.0393701, 4), (3.7, 1.0, 0), (100.0, 0.001, 3), (-5.0, 25.4, 1), (0.0, 25.4, 2), (12.0, 0.3048, 3)):
        D("alternate of %s with factor %s at %d decimals, after the primary" % (m, f, d), "c1", m, alt=True, altf=f, altd=d)
    for m, f in ((10.0, 25.4), (2.0, 2.0), (-1.5, 4.0)):
        D("alternate below the primary, %s x %s" % (m, f), "c2", m, alt=True, altf=f, below=True)
    D("alternate off gives the primary only", "c3", 10.0, alt=False)
    D("alternate off with an alternate style set", "c3", 10.0, alt=False, altf=3.0, altprefix="[", altsuffix="]", below=True)
    D("alternate takes the raw value (factor 2 on the primary)", "c4", 10.0, lfac=2.0, alt=True, altf=3.0)
    D("alternate rounding multiple 5 on 25.4 gives 25", "c5", 10.0, alt=True, altf=2.54, altrnd=5.0, altd=1)
    D("alternate rounding multiple 0.5 on 12.7 gives 12.5", "c5", 5.0, alt=True, altf=2.54, altrnd=0.5, altd=2)
    D("alternate rounding does not touch the primary", "c5", 10.0, alt=True, altf=2.54, altrnd=5.0, altd=2)
    D("alternate affixes and suppression", "c6", 2.0, alt=True, altf=25.4, altprefix="[", altsuffix="]", altz=8, altd=3)
    D("alternate leading zero left out", "c6", 0.5, alt=True, altf=1.0, altz=4, altd=2)
    D("alternate trailing zeros do not follow the primary suppression", "c6", 2.0, alt=True, altf=1.0, altz=0, zin=8, altd=2)
    D("primary affixes stay out of the alternate", "c6", 2.0, alt=True, altf=1.0, prefix="P", suffix="!", altd=1)
    for label, field, value, valid in (("alternate factor 0 refused", "dimaltf", 0.0, False), ("alternate factor negative refused", "dimaltf", -1.0, False),
                                       ("alternate factor not a number refused", "dimaltf", NAN, False), ("alternate factor infinite refused", "dimaltf", INF, False),
                                       ("alternate factor 25.4 taken", "dimaltf", 25.4, True), ("alternate decimals 9 refused", "dimaltd", 9.0, False),
                                       ("alternate decimals -1 refused", "dimaltd", -1.0, False), ("alternate decimals 8 taken", "dimaltd", 8.0, True),
                                       ("alternate decimals 0 taken", "dimaltd", 0.0, True), ("alternate suppression 16 refused", "dimaltz", 16.0, False),
                                       ("alternate suppression 15 taken", "dimaltz", 15.0, True), ("alternate rounding negative refused", "dimaltrnd", -1.0, False),
                                       ("alternate rounding 0 taken", "dimaltrnd", 0.0, True)):
        cv.append(valid_case(rid, label, "c7", field, value, valid))
    table("DimTextCase", "k_dimalt_cases", c)
    table("DimValidCase", "k_dimalt_valid", cv)


# ----- polygons --------------------------------------------------------------------------------------------------------------------
def poly_corners(circ, centre, r, n, rot):
    if circ:
        big = r / math.cos(math.pi / n)
        start = rot - 180.0 / n
    else:
        big = r
        start = rot
    out = []
    for k in range(n):
        z = complex(centre[0], centre[1]) + cmath.rect(big, math.radians(start + 360.0 * k / n))
        out.append((z.real, z.imag))
    return out


def poly_case(rid, label, clause, circ, centre, r, n, rot, ok=True, only=None, tol=1e-12):
    tally(rid, clause)
    if not ok:
        return "{%s, %s, %s, {%s, %s}, %s, %d, %s, false, 0, {}, {}, %s}" % (cs(label), cs(clause), cd(circ), cd(centre[0]), cd(centre[1]), cd(r), n, cd(rot), cd(tol))
    cor = poly_corners(circ, centre, r, n, rot)
    idx = []
    pts = cor
    if only is not None:
        idx = [i if i >= 0 else n + i for i in only]
        pts = [cor[i] for i in idx]
    return "{%s, %s, %s, {%s, %s}, %s, %d, %s, true, %d, %s, %s, %s}" % (cs(label), cs(clause), cd(circ), cd(centre[0]), cd(centre[1]), cd(r), n, cd(rot), n, vec_of(idx, str), vec_of(pts, v2), cd(tol))


def build_poly_centre(rid):
    c = []
    P = lambda *a, **k: c.append(poly_case(rid, *a, **k))
    for n in (3, 4, 5, 6, 8):
        P("%d corners on a circle of radius 2 about the origin" % n, "c1", False, (0.0, 0.0), 2.0, n, 0.0)
    P("centre away from the origin, radius 2.5", "c1", False, (3.0, -2.0), 2.5, 5, 0.0)
    P("radius 10 about (-1.5, 4)", "c1", False, (-1.5, 4.0), 10.0, 7, 0.0)
    P("tiny radius", "c1", False, (1.0, 1.0), 1e-3, 6, 0.0)
    for rot in (90.0, 37.5, -45.0, 720.0, 180.0):
        P("first corner at %s degrees" % rot, "c2", False, (1.0, 2.0), 3.0, 5, rot)
    P("rotation of 360 gives the same as 0", "c2", False, (0.0, 0.0), 1.0, 4, 360.0)
    P("radius 0 refused", "c3", False, (0.0, 0.0), 0.0, 5, 0.0, ok=False)
    P("negative radius refused", "c3", False, (0.0, 0.0), -1.0, 5, 0.0, ok=False)
    P("radius not a number refused", "c3", False, (0.0, 0.0), NAN, 5, 0.0, ok=False)
    P("radius infinite refused", "c3", False, (0.0, 0.0), INF, 5, 0.0, ok=False)
    P("rotation not a number refused", "c3", False, (0.0, 0.0), 1.0, 5, NAN, ok=False)
    P("rotation infinite refused", "c3", False, (0.0, 0.0), 1.0, 5, INF, ok=False)
    table("PolygonCase", "k_poly_centre", c)


def build_poly_sides(rid):
    c = []
    P = lambda *a, **k: c.append(poly_case(rid, *a, **k))
    for n in (3, 4, 5, 7, 12, 100):
        P("%d sides: count and corners" % n, "c1", False, (0.0, 0.0), 1.0, n, 0.0, only=[0, 1, 2, -1])
    P("360 / n between neighbouring corners (n = 9)", "c1", False, (2.0, 2.0), 4.0, 9, 10.0)
    P("3 sides is the least", "c2", False, (0.0, 0.0), 1.0, 3, 0.0)
    P("2 sides refused", "c2", False, (0.0, 0.0), 1.0, 2, 0.0, ok=False)
    P("1 side refused", "c2", False, (0.0, 0.0), 1.0, 1, 0.0, ok=False)
    P("0 sides refused", "c2", False, (0.0, 0.0), 1.0, 0, 0.0, ok=False)
    P("negative sides refused", "c2", False, (0.0, 0.0), 1.0, -4, 0.0, ok=False)
    P("10000 sides is the most", "c3", False, (0.0, 0.0), 1.0, 10000, 0.0, only=[0, 1, 2500, 5000, 9999])
    P("10001 sides refused", "c3", False, (0.0, 0.0), 1.0, 10001, 0.0, ok=False)
    P("100000 sides refused", "c3", False, (0.0, 0.0), 1.0, 100000, 0.0, ok=False)
    table("PolygonCase", "k_poly_sides", c)


def build_poly_fit(rid):
    c = []
    P = lambda *a, **k: c.append(poly_case(rid, *a, **k))
    for n in (3, 4, 5, 6, 8):
        P("corners on the circle, %d sides" % n, "c1", False, (0.0, 0.0), 2.0, n, 0.0)
        P("sides on the circle, %d sides" % n, "c2", True, (0.0, 0.0), 2.0, n, 0.0)
    P("sides on the circle, centre away from the origin", "c2", True, (3.0, -2.0), 1.5, 7, 0.0)
    P("sides on the circle, a square of radius 1 has corners at distance sqrt 2", "c2", True, (0.0, 0.0), 1.0, 4, 0.0)
    P("first side touches the circle at the rotation angle (30)", "c3", True, (1.0, 1.0), 2.0, 6, 30.0)
    P("first side touches the circle at the rotation angle (-100)", "c3", True, (0.0, 0.0), 1.0, 5, -100.0)
    P("first side touches at 90 degrees, triangle", "c3", True, (0.0, 0.0), 1.0, 3, 90.0)
    P("corners on the circle with a rotation", "c1", False, (0.0, 0.0), 2.0, 5, 40.0)
    P("circumscribed: radius 0 refused", "c4", True, (0.0, 0.0), 0.0, 5, 0.0, ok=False)
    P("circumscribed: negative radius refused", "c4", True, (0.0, 0.0), -1.0, 5, 0.0, ok=False)
    P("circumscribed: 2 sides refused", "c4", True, (0.0, 0.0), 1.0, 2, 0.0, ok=False)
    P("circumscribed: 10001 sides refused", "c4", True, (0.0, 0.0), 1.0, 10001, 0.0, ok=False)
    P("circumscribed: 10000 sides accepted", "c4", True, (0.0, 0.0), 1.0, 10000, 0.0, only=[0, 5000, -1])
    P("circumscribed: rotation not a number refused", "c4", True, (0.0, 0.0), 1.0, 5, NAN, ok=False)
    P("circumscribed: radius infinite refused", "c4", True, (0.0, 0.0), INF, 5, 0.0, ok=False)
    P("inscribed: 2 sides refused", "c4", False, (0.0, 0.0), 1.0, 2, 0.0, ok=False)
    table("PolygonCase", "k_poly_fit", c)


# ----- arrays ----------------------------------------------------------------------------------------------------------------------
def array_case(rid, label, clause, frm, to, count, last, ok=True, only=None, tol=1e-12):
    tally(rid, clause)
    if not ok:
        return "{%s, %s, %s, %s, %d, %s, false, 0, {}, {}, %s}" % (cs(label), cs(clause), v2(frm), v2(to), count, cd(last), cd(tol))
    div = (count - 1) if last else 1
    pts = [(float(Fraction(frm[0]) + Fraction(k) * (Fraction(to[0]) - Fraction(frm[0])) / div), float(Fraction(frm[1]) + Fraction(k) * (Fraction(to[1]) - Fraction(frm[1])) / div)) for k in range(count)]
    idx = []
    if only is not None:
        idx = [i if i >= 0 else count + i for i in only]
        pts = [pts[i] for i in idx]
    return "{%s, %s, %s, %s, %d, %s, true, %d, %s, %s, %s}" % (cs(label), cs(clause), v2(frm), v2(to), count, cd(last), count, vec_of(idx, str), vec_of(pts, v2), cd(tol))


def build_array_multiplier(rid):
    c = []
    A = lambda lab, cl, frm, to, n, **k: c.append(array_case(rid, lab, cl, frm, to, n + 1, False, **k))  # n copies: n + 1 positions
    for n in (1, 2, 3, 5, 10):
        A("%d copies of a move (4, 2)" % n, "c1", (0.0, 0.0), (4.0, 2.0), n)
    A("negative move components, start away from the origin", "c1", (10.0, -3.0), (7.0, -4.5), 4)
    A("a move along y only", "c1", (0.0, 1.0), (0.0, 3.0), 3)
    A("0 copies refused", "c2", (0.0, 0.0), (1.0, 0.0), 0, ok=False)
    A("1 copy accepted", "c2", (0.0, 0.0), (1.0, 0.0), 1)
    A("9999 copies accepted", "c2", (0.0, 0.0), (1.0, 0.5), 9999, only=[0, 1, 5000, 9999, 10000 - 1 - 0])
    A("10000 copies refused", "c2", (0.0, 0.0), (1.0, 0.5), 10000, ok=False)
    A("move of 2e-9 accepted", "c3", (0.0, 0.0), (2e-9, 0.0), 2)
    A("move of exactly 1e-9 refused", "c3", (0.0, 0.0), (1e-9, 0.0), 2, ok=False)
    A("move of 0 refused", "c3", (1.0, 1.0), (1.0, 1.0), 2, ok=False)
    A("move not a number refused", "c3", (0.0, 0.0), (NAN, 0.0), 2, ok=False)
    A("move infinite refused", "c3", (0.0, 0.0), (0.0, INF), 2, ok=False)
    A("start not a number refused", "c3", (NAN, 0.0), (1.0, 0.0), 2, ok=False)
    table("ArrayCase", "k_array_multiplier", c)


def build_array_divide(rid):
    c = []
    A = lambda lab, cl, frm, to, n, **k: c.append(array_case(rid, lab, cl, frm, to, n + 1, True, **k))  # n equal parts: n + 1 positions
    for n in (1, 2, 3, 4, 5, 7):
        A("a move of (6, -3) divided into %d parts" % n, "c1", (0.0, 0.0), (6.0, -3.0), n)
    A("start away from the origin", "c1", (2.0, 5.0), (12.0, 15.0), 5)
    A("the last position is the end of the move (division by 3 of 0.3)", "c2", (0.0, 0.0), (0.3, 0.1), 3)
    A("the last position is the end of the move (division by 7)", "c2", (1.0, 1.0), (2.0, 4.0), 7)
    A("0 parts refused", "c3", (0.0, 0.0), (1.0, 0.0), 0, ok=False)
    A("9999 parts accepted", "c3", (0.0, 0.0), (1.0, 0.5), 9999, only=[0, 1, 5000, 9999])
    A("10000 parts refused", "c3", (0.0, 0.0), (1.0, 0.5), 10000, ok=False)
    A("move of 0 refused", "c4", (3.0, 3.0), (3.0, 3.0), 2, ok=False)
    A("move of exactly 1e-9 refused", "c4", (0.0, 0.0), (0.0, 1e-9), 2, ok=False)
    A("move of 2e-9 accepted", "c4", (0.0, 0.0), (0.0, 2e-9), 2)
    A("move not a number refused", "c4", (0.0, 0.0), (NAN, NAN), 2, ok=False)
    table("ArrayCase", "k_array_divide", c)


# ----- slope angle and lens ----------------------------------------------------------------------------------------------------
def build_slope(rid):
    c = []

    def S(label, clause, rise, run, tol=1e-12):
        tally(rid, clause)
        c.append("{%s, %s, %s, %s, %s, %s}" % (cs(label), cs(clause), cd(rise), cd(run), cd(math.degrees(math.atan2(rise, run))), cd(tol)))
    for rise, run in ((8.0, 12.0), (12.0, 12.0), (3.0, 4.0), (5.0, 12.0), (1.0, 2.0), (1.0, 4.0), (4.0, 3.0), (7.0, 1.0)):
        S("rise %s over run %s" % (rise, run), "c1", rise, run)
    S("rise 0 gives 0 degrees", "c2", 0.0, 12.0)
    S("negative rise gives a negative angle", "c2", -8.0, 12.0)
    S("negative rise, steep", "c2", -12.0, 5.0)
    S("decimal ratio 2.5 over 10", "c2", 2.5, 10.0)
    S("very flat 1 over a million", "c3", 1.0, 1e6)
    S("very steep 1000 over 1", "c3", 1000.0, 1.0)
    S("1 over 1e-3", "c3", 1.0, 1e-3)
    table("SlopeAngleCase", "k_slope", c)


def build_lens(rid):
    c = []

    def L(label, clause, sensor, focal, w, h, fit, tol=1e-13):
        tally(rid, clause)
        if fit == 1 or (fit == 0 and w >= h):
            ew, eh = sensor, sensor * h / w
        else:
            ew, eh = sensor * w / h, sensor
        c.append("{%s, %s, %s, %s, %d, %d, %d, %s, %s, %s}" % (cs(label), cs(clause), cd(sensor), cd(focal), w, h, fit, cd(2.0 * math.atan(ew / (2.0 * focal))), cd(2.0 * math.atan(eh / (2.0 * focal))), cd(tol)))
    for focal in (18.0, 24.0, 35.0, 50.0, 85.0, 200.0):
        L("horizontal fit, 36 mm sensor, %s mm lens, 1920 by 1080" % focal, "c1", 36.0, focal, 1920, 1080, 1)
    L("horizontal fit, 24 mm sensor, portrait picture", "c1", 24.0, 40.0, 1000, 1500, 1)
    L("vertical fit, 36 mm sensor, 50 mm lens, 1920 by 1080", "c2", 36.0, 50.0, 1920, 1080, 2)
    L("vertical fit, portrait picture", "c2", 24.0, 35.0, 1000, 1500, 2)
    L("vertical fit, square picture", "c2", 36.0, 50.0, 800, 800, 2)
    L("automatic fit takes the width when the picture is wider than tall", "c3", 36.0, 50.0, 1920, 1080, 0)
    L("automatic fit takes the height when the picture is taller than wide", "c3", 36.0, 50.0, 1080, 1920, 0)
    L("automatic fit takes the width when width equals height", "c3", 36.0, 50.0, 1000, 1000, 0)
    L("automatic fit, width one pixel more than the height", "c3", 36.0, 85.0, 1001, 1000, 0)
    L("automatic fit, height one pixel more than the width", "c3", 36.0, 85.0, 1000, 1001, 0)
    L("both angles equal for a square picture", "c4", 36.0, 24.0, 500, 500, 1)
    table("ViewAngleCase", "k_lens", c)


# ----- linetype -------------------------------------------------------------------------------------------------------------------
def lt_pieces(pattern, length, sc):
    pat = [Fraction(p) for p in pattern]
    s = Fraction(sc)
    L = Fraction(length)
    period = sum(abs(p) for p in pat) * s
    d0 = pat[0] * s
    if L < d0 + period:
        return [(0.0, float(L), False)]
    n = math.floor((L - d0) / period)
    pieces = []

    def dash(a, b):
        if pieces and not pieces[-1][2] and pieces[-1][1] == a:
            pieces[-1] = (pieces[-1][0], b, False)
        else:
            pieces.append((a, b, False))
    pos = Fraction(0)
    for _ in range(n):
        for e in pat:
            ln = abs(e) * s
            if e > 0:
                dash(pos, pos + ln)
            elif e == 0:
                pieces.append((pos, pos, True))
            pos += ln
    dash(L - d0, L)
    return [(float(a), float(b), d) for a, b, d in pieces]


def build_linetype(rid):
    c = []

    def T(label, clause, pattern, length, sc=1.0, ok=True, tol=1e-12):
        tally(rid, clause)
        if not ok:
            c.append("{%s, %s, %s, %s, %s, false, {}, %s}" % (cs(label), cs(clause), vec_of(pattern, cd), cd(length), cd(sc), cd(tol)))
            return
        ps = lt_pieces(pattern, length, sc)
        c.append("{%s, %s, %s, %s, %s, true, %s, %s}" % (cs(label), cs(clause), vec_of(pattern, cd), cd(length), cd(sc), vec_of(ps, lambda p: "{%s, %s, %s}" % (cd(p[0]), cd(p[1]), cd(p[2]))), cd(tol)))
    T("dash 1, space 1 along 7", "c1", [1.0, -1.0], 7.0)
    T("dash 0.5, space 0.25 along 3", "c1", [0.5, -0.25], 3.0)
    T("dash 2, space 1 along 10", "c1", [2.0, -1.0], 10.0)
    T("length of exactly one repeat and the closing dash", "c1", [1.0, -1.0], 3.0)
    T("length of exactly two repeats and the closing dash", "c1", [1.0, -1.0], 5.0)
    T("leftover widens the last space", "c2", [1.0, -1.0], 6.5)
    T("leftover widens the last space (almost another repeat)", "c2", [1.0, -1.0], 6.875)
    T("two dashes and two spaces in a repeat", "c2", [1.0, -0.5, 0.5, -0.5], 9.0)
    T("a line shorter than a repeat and the closing dash is one dash", "c3", [1.0, -1.0], 2.5)
    T("very short line", "c3", [1.0, -1.0], 0.25)
    T("line a little under one repeat and the closing dash", "c3", [2.0, -1.0], 4.75)
    T("a dot in the pattern", "c4", [1.0, -0.5, 0.0, -0.5], 7.0)
    T("a dot only after the dash", "c4", [0.5, 0.0, -0.5], 4.0)
    T("pattern ending in a dash joins the next repeat's first dash", "c5", [1.0, -1.0, 1.0], 9.0)
    T("pattern ending in a dash, closing dash joins the last one", "c5", [1.0, -1.0, 1.0, -1.0, 1.0], 12.0)
    T("scale 2 doubles every length", "c6", [1.0, -1.0], 14.0, 2.0)
    T("scale 0.5 halves every length", "c6", [1.0, -1.0], 3.5, 0.5)
    T("scale 0.25 with a dot", "c6", [2.0, -1.0, 0.0, -1.0], 5.0, 0.25)
    T("empty pattern refused", "c7", [], 5.0, ok=False)
    T("pattern starting with a space refused", "c7", [-1.0, 1.0], 5.0, ok=False)
    T("pattern starting with a dot refused", "c7", [0.0, -1.0], 5.0, ok=False)
    T("pattern without a space refused", "c7", [1.0, 1.0], 5.0, ok=False)
    T("pattern with a single dash refused", "c7", [1.0], 5.0, ok=False)
    T("pattern with a value not a number refused", "c7", [1.0, NAN], 5.0, ok=False)
    T("pattern with an infinite value refused", "c7", [1.0, -INF], 5.0, ok=False)
    T("length 0 refused", "c8", [1.0, -1.0], 0.0, ok=False)
    T("negative length refused", "c8", [1.0, -1.0], -3.0, ok=False)
    T("length not a number refused", "c8", [1.0, -1.0], NAN, ok=False)
    T("length infinite refused", "c8", [1.0, -1.0], INF, ok=False)
    T("scale 0 refused", "c8", [1.0, -1.0], 5.0, 0.0, ok=False)
    T("negative scale refused", "c8", [1.0, -1.0], 5.0, -1.0, ok=False)
    T("scale not a number refused", "c8", [1.0, -1.0], 5.0, NAN, ok=False)
    T("scale infinite refused", "c8", [1.0, -1.0], 5.0, INF, ok=False)
    table("LinetypeCase", "k_linetype", c)


# ----- plot scale and sheets ------------------------------------------------------------------------------------------------------
def build_plotscale(rid):
    c = []

    def S(label, clause, text, ok=True, tol=1e-12):
        tally(rid, clause)
        if ok == "fit":
            c.append("{%s, %s, %s, true, 0.0, %s}" % (cs(label), cs(clause), cs(text), cd(tol)))
            return
        if not ok:
            c.append("{%s, %s, %s, false, 0.0, %s}" % (cs(label), cs(clause), cs(text), cd(tol)))
            return
        p, d = text.strip().split(":")
        c.append("{%s, %s, %s, true, %s, %s}" % (cs(label), cs(clause), cs(text), cd(float(Fraction(d.strip()) / Fraction(p.strip()))), cd(tol)))
    for t in ("1:50", "1:100", "1:20", "1:1", "2:1", "1:0.5", "5:1", "1:1000", "3:4"):
        S("scale %s" % t, "c1", t)
    S("spaces around the text and the colon", "c2", "  1 : 20  ")
    S("a tab and a newline around the text", "c2", "\t1:200\n")
    S("exponent notation 1:1e2", "c2", "1:1e2")
    S("decimal paper side 0.5:1", "c2", "0.5:1")
    S("fit is a keyword, no factor", "c3", "FIT", ok="fit")
    S("fit in lower case", "c3", "fit", ok="fit")
    S("fit with spaces", "c3", " Fit ", ok="fit")
    for t, lab in (("0:1", "paper side 0"), ("1:0", "drawing side 0"), ("-1:50", "negative paper side"), ("1:-50", "negative drawing side"), ("50", "no colon"), ("", "empty text"), ("1:", "empty drawing side"),
                   (":50", "empty paper side"), ("a:b", "words"), ("1:2:3", "two colons"), ("1:50x", "trailing letters"), ("1:inf", "infinite drawing side"), ("1:nan", "not a number")):
        S("%s refused" % lab, "c4", t, ok=False)
    table("PlotScaleCase", "k_plotscale", c)


ISO = {"A0": (841, 1189), "A1": (594, 841), "A2": (420, 594), "A3": (297, 420), "A4": (210, 297), "LETTER": (float(Decimal("8.5") * Decimal("25.4")), float(Decimal("11") * Decimal("25.4")))}


def sheet_case(rid, label, clause, paper, scale, landscape, ok=True, tol=1e-9):
    tally(rid, clause)
    if not ok:
        return "{%s, %s, %s, %s, %s, false, 0, 0, 0, 0, %s}" % (cs(label), cs(clause), cs(paper), cs(scale), cd(landscape), cd(tol))
    w, h = ISO[paper.strip().upper()]
    if landscape:
        w, h = h, w
    p, d = scale.split(":")
    f = Fraction(d) / Fraction(p)
    return "{%s, %s, %s, %s, %s, true, %s, %s, %s, %s, %s}" % (cs(label), cs(clause), cs(paper), cs(scale), cd(landscape), cd(float(w)), cd(float(h)), cd(float(Fraction(w) * f)), cd(float(Fraction(h) * f)), cd(tol))


def build_sheets(rid):
    c = []
    H = lambda *a, **k: c.append(sheet_case(rid, *a, **k))
    H("A4 portrait at 1:50", "c1", "A4", "1:50", False)
    H("A3 portrait at 1:100", "c1", "A3", "1:100", False)
    H("A1 portrait at 1:20", "c1", "A1", "1:20", False)
    H("A0 portrait at 2:1", "c1", "A0", "2:1", False)
    H("letter portrait at 1:10", "c1", "Letter", "1:10", False)
    H("A2 landscape at 1:25 (sides swapped, extent follows)", "c1", "A2", "1:25", True)
    H("A4 at 1:1 covers the sheet itself", "c2", "A4", "1:1", False)
    H("A2 at 1:25 covers 25 times the sheet", "c2", "A2", "1:25", False)
    H("A3 at 5:1 covers a fifth of the sheet", "c2", "A3", "5:1", False)
    H("A4 at 1:0.5 covers half of the sheet", "c2", "A4", "1:0.5", False)
    H("A4 at 3:4 covers four thirds of the sheet", "c2", "A4", "3:4", False)
    H("an unknown paper name refused", "c3", "A44", "1:50", False, ok=False)
    H("an empty paper name refused", "c3", "", "1:50", False, ok=False)
    H("a bad scale refused (drawing side 0)", "c3", "A4", "1:0", False, ok=False)
    H("a scale text without a colon refused", "c3", "A4", "50", True, ok=False)
    table("SheetCase", "k_sheets", c)


def build_papers(rid):
    c = []
    o = []

    def N(label, clause, name, ok=True):
        tally(rid, clause)
        if not ok:
            c.append("{%s, %s, %s, false, 0, 0}" % (cs(label), cs(clause), cs(name)))
            return
        w, h = ISO[name.strip().upper()]
        c.append("{%s, %s, %s, true, %s, %s}" % (cs(label), cs(clause), cs(name), cd(float(w)), cd(float(h))))
    for n in ("A0", "A1", "A2", "A3", "A4", "LETTER"):
        N("%s in millimetres, portrait" % n, "c1", n)
    for n in ("a0", "a3", "Letter", "letter", "A2"):
        N("name %s in other letter case" % n, "c2", n)
    N("name with spaces around it", "c2", "  A4 ")
    N("name with a tab and a newline around it", "c2", "\tA1\n")
    for n, lab in (("A44", "a name that continues past a known one"), ("A", "an incomplete name"), ("", "an empty name"), ("PAPER", "a made-up name"), ("A 4", "a space inside"), ("4A", "digits first")):
        N("%s refused" % lab, "c3", n, ok=False)
    for name in ("A0", "A1", "A2", "A3", "A4", "LETTER"):
        o.append(sheet_case(rid, "%s portrait at 1:1 is the sheet" % name, "c4", name, "1:1", False))
        o.append(sheet_case(rid, "%s landscape at 1:1 has the two sides swapped" % name, "c4", name, "1:1", True))
    o.append(sheet_case(rid, "orientation swaps the covered extent too (A3 at 1:20)", "c5", "A3", "1:20", True))
    o.append(sheet_case(rid, "orientation swaps the covered extent too (letter at 1:5)", "c5", "Letter", "1:5", True))
    o.append(sheet_case(rid, "same paper, portrait, at 1:20 for comparison", "c5", "A3", "1:20", False))
    table("PaperSizeCase", "k_papers", c)
    table("SheetCase", "k_sheets_orient", o)


# ---------------------------------------------------------------------------------------------------------------------------------
# rows
# ---------------------------------------------------------------------------------------------------------------------------------
REMAINDER_TAIL = ("and, for the whole feature, the reference application's own definition of it, equality of its results with the reference application's for the same input, the clear message it "
                  "gives for invalid input, and one undo step restoring the original")


def row(**kw):
    ROWDEFS.append(kw)


def build_all():
    rows = {}
    # Rhino lines
    build_angle("D8-RHINO-CENSUS-0428")
    build_vertical("D8-RHINO-CENSUS-0427")
    build_midpoint("D8-RHINO-CENSUS-0431")
    build_bestfit("D8-REVIT-CENSUS-1556")
    build_dim_factor("D8-RHINO-CENSUS-0059")
    # prefix and suffix rows
    rid = "D8-RHINO-CENSUS-0060"
    rr = [("no prefix and no suffix", "c1", 12.5, {}), ("prefix only", "c1", 12.5, dict(prefix="R=")), ("suffix only", "c1", 12.5, dict(suffix=" mm")), ("prefix and suffix", "c1", 12.5, dict(prefix="~", suffix=" mm")),
          ("prefix of two spaces", "c1", 7.0, dict(prefix="  ")), ("a long suffix", "c1", 0.5, dict(suffix=" metres, approximately")),
          ("prefix stands before the minus sign", "c2", -5.0, dict(prefix="~")), ("prefix and suffix with a negative value", "c2", -0.25, dict(prefix="<", suffix=">")),
          ("a value that rounds to zero has no sign, affixes stay", "c2", -0.001, dict(prefix="[", suffix="]")),
          ("digits and a point in the prefix are not suppressed", "c3", 3.0, dict(prefix="A.00", zin=8)), ("trailing zeros of the suffix stay", "c3", 3.0, dict(suffix=" 10.00", zin=8)),
          ("leading zero suppression ignores the prefix", "c3", 0.5, dict(prefix="0.5 ", zin=4)),
          ("affixes with a percent sign and a backslash", "c4", 4.0, dict(prefix="%%", suffix="\\n")),
          ("affixes around rounding", "c4", 1.26, dict(prefix="d", suffix="m", rnd=0.5)),
          ("primary affixes stay out of the alternate text", "c5", 10.0, dict(prefix="P:", suffix="!", alt=True, altf=25.4)),
          ("alternate has its own affixes", "c5", 10.0, dict(prefix="P:", suffix="!", alt=True, altf=25.4, altprefix="A:", altsuffix="?")),
          ("alternate below, primary affixes stay out of it", "c5", 2.0, dict(prefix="<", suffix=">", alt=True, altf=1.0, below=True))]
    table("DimTextCase", "k_dimaffix_rhino", build_dim_prefix(rid, rr))
    rid = "D8-ARCHICAD-CENSUS-0164"
    rr = [("no text before or after", "c1", 3250.0, {}), ("text before", "c1", 3250.0, dict(prefix="dia ")), ("text after", "c1", 3250.0, dict(suffix=" m")), ("text before and after", "c1", 3250.0, dict(prefix="L=", suffix=" mm", dec=0)),
          ("text before and after, 3 decimals", "c1", 0.9144, dict(prefix="[", suffix="]", dec=3)),
          ("same digits with and without text (value 1234.5678)", "c2", 1234.5678, {}), ("same digits with and without text (value 1234.5678, text added)", "c2", 1234.5678, dict(prefix="x", suffix="y")),
          ("same digits (0.05 at 1 decimal)", "c2", 0.05, dict(dec=1)), ("same digits (0.05 at 1 decimal, text added)", "c2", 0.05, dict(dec=1, prefix="a", suffix="b")),
          ("negative value: text before comes before the minus sign", "c3", -12.0, dict(prefix="R", suffix="m")), ("negative value, text after only", "c3", -12.0, dict(suffix="m")),
          ("text before with digits and a point and trailing-zero suppression", "c4", 5.0, dict(prefix="v1.0 ", zin=8)), ("text after with digits and trailing-zero suppression", "c4", 5.0, dict(suffix=" 2.50", zin=8)),
          ("text before and leading-zero suppression", "c4", 0.5, dict(prefix="0.5=", zin=4)), ("rounding multiple and text", "c4", 1237.0, dict(prefix="~", suffix=" mm", rnd=5.0, dec=0)),
          ("measured zero", "c5", 0.0, dict(prefix="<", suffix=">")), ("measured zero with suppression of both", "c5", 0.0, dict(prefix="<", suffix=">", zin=12)),
          ("alternate text carries its own text only", "c6", 1.0, dict(prefix="P", suffix="Q", alt=True, altf=25.4, altprefix="(", altsuffix=" in)"))]
    table("DimTextCase", "k_dimaffix_archicad", build_dim_prefix(rid, rr))
    build_dim_zero("D8-RHINO-CENSUS-0062")
    build_dim_alt("D8-RHINO-CENSUS-0064")
    build_poly_centre("D8-RHINO-CENSUS-0440")
    build_poly_sides("D8-RHINO-CENSUS-0441")
    build_poly_fit("D8-SKETCHUP-CENSUS-0110")
    build_array_multiplier("D8-SKETCHUP-CENSUS-0118")
    build_array_divide("D8-SKETCHUP-CENSUS-0119")
    build_slope("D8-SKETCHUP-CENSUS-0165")
    build_lens("D8-SKETCHUP-CENSUS-0166")
    build_linetype("D8-RHINO-CENSUS-0072")
    build_plotscale("D8-RHINO-CENSUS-0580")
    build_sheets("D8-ARCHICAD-CENSUS-0641")
    build_papers("D8-ARCHICAD-CENSUS-0645")



META = {}


def meta(rid, test, groups, program, split, op, oracle, statement, clauses, rest, tol_class="TOLERANCE", tol_text=""):
    META[rid] = dict(id=rid, test=test, groups=groups, program=program, split_id=split, op=op, oracle=oracle, statement=statement, clauses=clauses, rest=rest, tol_class=tol_class, tol_text=tol_text)


def define_rows():
    meta("D8-RHINO-CENSUS-0428", "FamCensusSevenLineAngled", [("CheckAngleLineGroup", "k_angle_line")], "rhino", "D8-RHINO-SPLITB-5401", "LineFromAngle", "the Euler-Rodrigues quaternion rotation",
         "The kernel gives the end of a line that leaves a start point at an angle from a reference direction (kernel LineFromAngle): the reference vector, of any non-zero length, is turned about a plane normal, of any "
         "non-zero length, by the angle in radians, counter-clockwise looking against the normal (right-hand rule), keeping any part of the reference that lies along the normal, and the line runs from the start by the stated "
         "length along the turned direction (a negative length runs backwards and 0 gives a line of no length); with no normal given the world z axis is used; a zero reference or normal, and an angle or length that is not a "
         "finite number, are refused with an exception.",
         {"c1": "about the world z axis the end equals the start plus the length times the unit reference turned by the angle (closed form by quaternion rotation), for turns of 0, 30, 45, 90, 135, 180, 270, 360 and 450 degrees, negative turns and more than one turn",
          "c2": "about x, y, the space diagonal and a tilted axis the end equals the quaternion rotation of the unit reference",
          "c3": "a reference or normal of any length gives the line of its unit vector; the length scales the line, a negative length runs backwards and 0 gives no length",
          "c4": "a reference that is not square to the normal keeps its part along the normal, and a reference along the normal does not turn",
          "c5": "with no normal given the world z axis is used",
          "c6": "a zero reference, a zero normal, and an angle or length that is not a number or infinite are refused with an exception"},
         "picking the reference line or its two points on screen, the live preview, typing the angle and the length at the prompt, the choice of construction plane and the angle sign convention of the reference application's plane")
    meta("D8-RHINO-CENSUS-0427", "FamCensusSevenLineVertical", [("CheckVerticalLineGroup", "k_vertical_line")], "rhino", "D8-RHINO-SPLITB-5402", "LineVertical", "the unit vector scaled by the length (exact rational and closed-form arithmetic)",
         "The kernel gives the end of a line that stands square to the construction plane (kernel LineVertical): it runs from the start by the stated length along the unit direction of the plane's up vector, which is the world "
         "z axis when none is given; a negative length goes the other way and 0 gives no length; a zero up vector and a length that is not a finite number are refused with an exception.",
         {"c1": "with no up vector the line runs along the world z axis by the length, upwards for a positive length, downwards for a negative one and not at all for 0",
          "c2": "any non-zero up vector, of any length, is used as a direction only (x, negative y, (0,0,4), (1,2,2), (2,3,6))",
          "c3": "a zero up vector, and a length that is not a number or infinite, are refused with an exception"},
         "choosing the construction plane or the view plane, picking the start point and the length on screen, and the live preview")
    meta("D8-RHINO-CENSUS-0431", "FamCensusSevenLineBothSides", [("CheckMidpointLineGroup", "k_midpoint_line")], "rhino", "D8-RHINO-SPLITB-5403", "LineFromMidpoint", "exact rational arithmetic on the stored numbers",
         "The kernel gives a line that extends equally on both sides of a middle point (kernel LineFromMidpoint): it ends at the stated end point and starts at that point's mirror image through the middle point, so the middle "
         "point is halfway along it and the line is twice as long as the distance from the middle point to the end point; a middle point equal to the end point gives a line of no length.",
         {"c1": "the first end equals twice the middle minus the end point, in each coordinate, for ordinary, negative and non-binary decimal values",
          "c2": "a middle point equal to the end point, or sharing coordinates with it, gives the first end the same value as the closed form",
          "c3": "large coordinates (a million) give the same mirror image to 1e-9"},
         "picking the middle point and the end point on screen, the live preview of both halves and switching the option on during a line command")
    meta("D8-REVIT-CENSUS-1556", "FamCensusSevenBestFitLine", [("CheckBestFitGroup", "k_best_fit")], "revit", "D8-REVIT-SPLITB-5417", "BestFitLine", "power iteration on the covariance matrix (no eigen solver shared with the code under test)",
         "The kernel gives the best-fit line through points (kernel BestFitLine): the line passes through the mean of the points along the direction of their greatest spread (the principal axis of the covariance), runs from the "
         "smallest to the largest projection of a point on that direction (the two ends given in either order) and reports the root mean square distance of the points from it; no line is given for fewer than 2 points, a "
         "coordinate that is not finite, points that are all equal, and points whose two greatest spreads are equal.",
         {"c1": "collinear points (along x, along a space diagonal, in any order) give a line from the first to the last of them with distance 0",
          "c2": "scattered points give the principal axis through the mean, ends at the extreme projections and the root mean square perpendicular distance",
          "c3": "a rectangle only slightly longer than wide still gives a line along its length",
          "c4": "no points, one point, two equal points, and a coordinate that is not a number or infinite give no line",
          "c5": "points with two equal greatest spreads (corners of a square, corners of a cube, four points on a circle) give no line"},
         "the node's input as a list of geometry points and its output as a line object, which of the two ends comes first, and the node's message for invalid input")
    meta("D8-RHINO-CENSUS-0059", "FamCensusSevenDimLengthFactor", [("CheckDimTextGroup", "k_dimfactor_cases"), ("CheckDimValidGroup", "k_dimfactor_valid")], "rhino", "D8-RHINO-SPLITB-5404", "LinearText and SetDimStyle", "exact decimal arithmetic on the stored numbers",
         "The kernel writes the length text of a decimal dimension from the measured length times the length factor (kernel LinearText): the product is rounded to the nearest multiple of the rounding step when there is one (a half "
         "goes away from zero) and then written with the chosen number of decimals; the factor is any finite number other than zero (a negative one is allowed); a style with a zero or not-finite factor is refused and the "
         "previous style stays, as it does for a decimals, rounding step, unit code, fraction mode, angle unit or angle decimals outside its range; the alternate-unit text uses the raw measured length, not the factor.",
         {"c1": "the text is the measured length times the factor with the chosen decimals, for factors of 1, 2, 0.5, 25.4, 0.001, -1, 0.3048, 2.54 and 1/3",
          "c2": "the factor is applied before the rounding step, and a half goes away from zero in both signs",
          "c3": "the alternate text takes the raw measured length, whatever the factor",
          "c4": "a zero, not-a-number or infinite factor is refused and the earlier style stays, while 2, -2 and 0.001 are taken",
          "c5": "every other field of a style is range-checked the same way (decimals 0 to 8, rounding step not negative and finite, unit code 1 to 5, fraction mode 0 to 2, angle unit 0 to 3, angle decimals 0 to 8, alternate unit code 1 to 5): a value outside is refused and the earlier style stays, and the limits themselves are taken"},
         "the settings page entry, the factor for angular dimensions and for feet-and-inches or fraction units, a per-dimension override of the factor and the factor's use with the annotation scale", tol_class="EXACT", tol_text="text equal exactly; style change accepted or refused as the table says")
    meta("D8-RHINO-CENSUS-0060", "FamCensusSevenDimPrefixSuffix", [("CheckDimTextGroup", "k_dimaffix_rhino")], "rhino", "D8-RHINO-SPLITB-5405", "LinearText", "exact decimal arithmetic on the stored numbers",
         "The kernel writes the text of a decimal dimension as the prefix, then the number, then the suffix (kernel LinearText): the prefix stands before the minus sign of a negative value, an empty one adds nothing, the characters "
         "of the prefix and suffix are copied unchanged (digits, points, percent signs, backslashes and spaces too) and never take part in the rounding or zero suppression of the number, and the alternate-unit text does not carry "
         "the prefix and suffix.",
         {"c1": "the text is prefix, number, suffix, for none, either or both, with spaces and longer text",
          "c2": "a negative value gives the prefix before the minus sign, and a value that rounds to zero has no sign",
          "c3": "digits and points in the prefix or suffix are not touched by trailing-zero or leading-zero suppression",
          "c4": "a percent sign and a backslash in the affixes are copied unchanged, and the rounding step does not change them",
          "c5": "the alternate text does not take the primary prefix and suffix, and has its own"},
         "the settings page entry and its length limit, a code inside the text that stands for the measured value, the font and colour of the affixes, and affixes on angular, radial and diameter dimensions", tol_class="EXACT", tol_text="text equal exactly")
    meta("D8-ARCHICAD-CENSUS-0164", "FamCensusSevenDimTextAroundValue", [("CheckDimTextGroup", "k_dimaffix_archicad")], "archicad", "D8-ARCHICAD-SPLITB-5418", "LinearText", "exact decimal arithmetic on the stored numbers",
         "The kernel writes the text of a decimal dimension with text before and after the measured value (kernel LinearText): the text before stands before the minus sign of a negative value, the text after follows the last digit, an "
         "empty one adds nothing, both are copied unchanged and never take part in the rounding or zero suppression of the number, the number's digits are the same with and without them, and the alternate-unit text carries only "
         "its own text.",
         {"c1": "the text is the text before, the number, then the text after, for none, either or both, at several decimal counts",
          "c2": "the digits of the number are the same with and without the added text",
          "c3": "a negative value gives the text before ahead of the minus sign",
          "c4": "digits and points in the added text are not touched by trailing-zero or leading-zero suppression, and a rounding step acts on the number only",
          "c5": "a measured value of zero keeps the added text with and without suppression",
          "c6": "the alternate text carries its own text only"},
         "the dimension tool's text override that replaces the measured value altogether, symbols such as diameter or radius that the tool can add by itself, editing the text of one dimension, and added text on angular and elevation dimensions", tol_class="EXACT", tol_text="text equal exactly")
    meta("D8-RHINO-CENSUS-0062", "FamCensusSevenDimZeroSuppression", [("CheckDimTextGroup", "k_dimzero_cases"), ("CheckDimValidGroup", "k_dimzero_valid")], "rhino", "D8-RHINO-SPLITB-5406", "LinearText and SetDimStyle", "exact decimal arithmetic on the stored numbers",
         "The kernel suppresses zeros in the number of a decimal dimension from a four-bit setting (kernel LinearText): the bit of value 4 leaves out the zero before the decimal point of a number below 1 in size, the bit of value 8 leaves out "
         "the zeros at the end of the decimals (and the point when none are left), both together do both, the bits of value 1 and 2 have no effect on decimal text, a value that rounds to zero is written without a minus sign, and a setting "
         "outside 0 to 15 is refused and the previous style stays.",
         {"c1": "bit 4 gives .5, -.5, .05 and .00 for 0.5, -0.5, 0.05 and 0, and leaves 1.5 alone",
          "c2": "bit 8 gives 1.5, 2, 0, 10, 100 and .125-style texts without trailing zeros, never cutting zeros of the whole part",
          "c3": "both bits together give .5, 0, .25 and 2",
          "c4": "the bits 1 and 2 change nothing, and 5, 14 and 15 act as their bit 4 and bit 8 parts",
          "c5": "a negative value that rounds to zero, and negative zero, are written without a sign",
          "c6": "settings -1 and 16 are refused and 0, 8 and 15 are taken"},
         "the settings page's separate switches, the suppression for feet-and-inches and fraction units, and for angular and tolerance text", tol_class="EXACT", tol_text="text equal exactly; style change accepted or refused as the table says")
    meta("D8-RHINO-CENSUS-0064", "FamCensusSevenDimAlternateUnits", [("CheckDimTextGroup", "k_dimalt_cases"), ("CheckDimValidGroup", "k_dimalt_valid")], "rhino", "D8-RHINO-SPLITB-5407", "AlternateText, DimensionText and SetDimStyle", "exact decimal arithmetic on the stored numbers",
         "The kernel writes the alternate text of a decimal dimension (kernel AlternateText and DimensionText): with alternate units on it is the raw measured length times the alternate factor, rounded to the alternate rounding step when there "
         "is one, written with the alternate decimals and zero suppression between the alternate prefix and suffix, and the whole text is the primary text followed by one space and the alternate text (or by a line break and the alternate text "
         "when the alternate goes below); with alternate units off the whole text is the primary text alone; an alternate factor that is zero, negative or not finite, alternate decimals outside 0 to 8, an alternate suppression outside 0 to 15 "
         "or a negative alternate rounding step is refused and the previous style stays.",
         {"c1": "the alternate text is the raw length times the alternate factor with the alternate decimals, after the primary text and one space",
          "c2": "with the alternate below, a line break separates it from the primary text",
          "c3": "with alternate units off the whole text is the primary text, whatever the alternate style says",
          "c4": "the alternate value does not use the primary length factor",
          "c5": "the alternate rounding step acts on the alternate value only",
          "c6": "alternate prefix, suffix and zero suppression act on the alternate text only, and the primary affixes stay out of it",
          "c7": "a zero, negative, infinite or not-a-number alternate factor, decimals outside 0 to 8, a suppression outside 0 to 15 and a negative rounding step are refused, and the limits themselves are taken"},
         "the choice of the second unit system and its format (feet and inches, fractions), the settings page, decorations such as brackets round the alternate text, and the alternate text of angular and tolerance text", tol_class="EXACT", tol_text="text equal exactly; style change accepted or refused as the table says")
    meta("D8-RHINO-CENSUS-0440", "FamCensusSevenPolygonCentreRadius", [("CheckPolygonGroup", "k_poly_centre")], "rhino", "D8-RHINO-SPLITB-5408", "PolygonInscribed", "complex exponentials (centre + r e^(i angle))",
         "The kernel gives the corners of a regular polygon by centre and radius (kernel PolygonInscribed): the corners lie on the circle of that radius about the centre, the first at the stated rotation in degrees from the x axis and "
         "the others following counter-clockwise at equal steps of 360 / n degrees; a radius that is zero, negative or not finite and a rotation that is not finite are refused and leave the corner list empty.",
         {"c1": "corner positions for 3 to 8 sides about the origin and about other centres, with radius 1e-3 to 10",
          "c2": "the first corner follows the rotation (90, 37.5, -45, 180, 720 degrees), and 360 gives the same as 0",
          "c3": "a radius of 0, a negative radius, a radius or rotation that is not a number or infinite are refused and leave the list empty"},
         "the polygon as a closed curve object, picking the centre and the radius or the first corner on screen, the inscribed or circumscribed choice, the edge option and the construction plane")
    meta("D8-RHINO-CENSUS-0441", "FamCensusSevenPolygonSides", [("CheckPolygonGroup", "k_poly_sides")], "rhino", "D8-RHINO-SPLITB-5409", "PolygonInscribed", "complex exponentials (centre + r e^(i angle))",
         "The kernel gives a regular polygon with the stated number of sides (kernel PolygonInscribed): from 3 to 10000 sides, one corner per side, at equal steps of 360 / sides degrees; fewer than 3 or more than 10000 sides are refused "
         "and leave the corner list empty.",
         {"c1": "the corner count equals the number of sides for 3, 4, 5, 7, 12, 100 and 9 sides, with the first corners and the last corner at their closed-form positions",
          "c2": "3 sides is accepted, and 2, 1, 0 and negative numbers are refused",
          "c3": "10000 sides is accepted (corners 0, 1, 2500, 5000 and 9999 checked), and 10001 and 100000 are refused"},
         "entering the number of sides at the prompt and its default and memory between uses, changing the count during drawing, and the mesh and surface forms of a polygon")
    meta("D8-SKETCHUP-CENSUS-0110", "FamCensusSevenPolygonInscribedOrCircumscribed", [("CheckPolygonGroup", "k_poly_fit")], "sketchup", "D8-SKETCHUP-SPLITB-5412", "PolygonInscribed and PolygonCircumscribed", "complex exponentials (centre + R e^(i angle)), R = r / cos(180 / n)",
         "The kernel gives the corners of a regular polygon either on or around a circle (kernel PolygonInscribed and PolygonCircumscribed): for the inscribed one the corners lie on the circle; for the circumscribed one every side touches "
         "it, so the corners lie at the radius divided by the cosine of 180 / n degrees, the first side touching the circle in the direction of the stated rotation and the first corner half a step (180 / n degrees) before it, "
         "counter-clockwise; both give no corners for fewer than 3 or more than 10000 sides, for a radius that is zero, negative or not finite, and for a rotation that is not finite.",
         {"c1": "inscribed corners for 3, 4, 5, 6 and 8 sides lie on the circle",
          "c2": "circumscribed corners for 3, 4, 5, 6, 7 and 8 sides lie at radius / cos(180 / n), centred as asked",
          "c3": "the first side of a circumscribed polygon touches the circle in the direction of the rotation (30, -100 and 90 degrees)",
          "c4": "both forms refuse fewer than 3 sides, more than 10000, a radius of 0, negative or infinite and a rotation that is not a number, and the circumscribed one accepts exactly 10000"},
         "the key that toggles the form during drawing, the live preview and the typed radius, the polygon's face and inference points, and the tool's sides entry")
    meta("D8-SKETCHUP-CENSUS-0118", "FamCensusSevenMoveMultiplier", [("CheckArrayGroup", "k_array_multiplier")], "sketchup", "D8-SKETCHUP-SPLITB-5413", "LinearArray", "exact rational arithmetic on the stored numbers",
         "The kernel places the original and N copies of a move (kernel LinearArray with N + 1 items, the second item at the move): typing N x after a move gives the positions from + k (to - from) for k = 0 to N, the original first and each "
         "copy one more whole move along; N from 1 to 9999 is accepted; N = 0, N above 9999, a move of 1e-9 or less in length and a move or start that is not finite are refused and leave the position list empty.",
         {"c1": "the N + 1 positions equal from + k times the move, for N = 1, 2, 3, 5 and 10, negative components and a move along y",
          "c2": "N = 0 is refused, 1 and 9999 are accepted (positions 0, 1, 5000 and the last checked) and 10000 is refused",
          "c3": "a move of 2e-9 is accepted, of exactly 1e-9 or 0 is refused, and a not-a-number or infinite move or start is refused"},
         "the typed text itself (the x notation, other separators, units in the text, a negative or decimal count), the copy mode and its toggle, the copies as model objects with their own placement, and the preview")
    meta("D8-SKETCHUP-CENSUS-0119", "FamCensusSevenMoveDivide", [("CheckArrayGroup", "k_array_divide")], "sketchup", "D8-SKETCHUP-SPLITB-5414", "LinearArray", "exact rational arithmetic on the stored numbers",
         "The kernel places copies that divide a move into N equal parts (kernel LinearArray with N + 1 items, the last item at the move): typing / N after a move gives the positions from + (k / N) (to - from) for k = 0 to N, so the last "
         "position is the end of the move; N from 1 to 9999 is accepted; N = 0, N above 9999, a move of 1e-9 or less in length and a move that is not finite are refused and leave the position list empty.",
         {"c1": "the N + 1 positions equal from + (k / N) times the move for N = 1, 2, 3, 4, 5 and 7, and for a start away from the origin",
          "c2": "the last position equals the end of the move to 1e-12 (divisions of 0.3 and of 7)",
          "c3": "N = 0 is refused, 9999 is accepted (positions 0, 1, 5000 and 9999 checked) and 10000 is refused",
          "c4": "a move of 2e-9 is accepted, of exactly 1e-9 or 0 is refused, and a not-a-number move is refused"},
         "the typed text itself (the / notation, other separators, units, a negative or decimal count), the copy mode, the copies as model objects with their own placement, and the preview")
    meta("D8-SKETCHUP-CENSUS-0165", "FamCensusSevenRotateBySlope", [("CheckSlopeAngleGroup", "k_slope")], "sketchup", "D8-SKETCHUP-SPLITB-5415", "SlopeFromRiseRun and SlopeToDegrees", "atan2 of the rise and the run in Python's math module",
         "The kernel gives the turn angle for a typed slope rise:run in degrees (kernel SlopeFromRiseRun and SlopeToDegrees): the angle is the arc tangent of rise / run for a positive run, positive for a positive rise, 0 for a rise of 0 and negative "
         "for a negative rise.",
         {"c1": "angles for 8:12, 12:12 (45), 3:4, 5:12, 1:2, 1:4, 4:3 and 7:1",
          "c2": "a rise of 0 gives 0, negative rises give the negative of the angle, and 2.5:10 gives the angle of 1:4",
          "c3": "a very flat ratio (1 : a million) and very steep ones (1000:1, 1 : 1e-3) give their angles to 1e-12 degrees"},
         "reading the typed text rise:run (separators, spaces, units, a run of zero or less, text that is not a number), turning the selection by the angle about the picked pivot, and the protractor display")
    meta("D8-SKETCHUP-CENSUS-0166", "FamCensusSevenLensViewAngle", [("CheckViewAngleGroup", "k_lens")], "sketchup", "D8-SKETCHUP-SPLITB-5416", "FieldOfViewForFit", "2 atan(side / (2 f)) in Python's math module",
         "The kernel gives the view angles of a lens of a stated focal length (kernel FieldOfViewForFit): the angle across the side of the picture that the sensor size is laid along is 2 x arc tangent (sensor / (2 x focal length)) in radians, "
         "the angle across the other side uses the sensor size times the ratio of the pixel counts; the side is the width for the horizontal fit, the height for the vertical fit, and for the automatic fit the width when the picture is at "
         "least as wide as tall and the height otherwise.",
         {"c1": "horizontal fit for 18, 24, 35, 50, 85 and 200 mm lenses on a 36 mm sensor, and on a portrait picture",
          "c2": "vertical fit puts the sensor size along the height (landscape, portrait and square pictures)",
          "c3": "automatic fit takes the width for a wider, equal or one-pixel-wider picture and the height for a taller or one-pixel-taller one",
          "c4": "a square picture gives two equal angles"},
         "the sensor size that the camera's lens entry assumes, entry in the field-of-view box and its text reading, the opposite entry (angle to millimetres), clamping of the entered value and the camera update")
    meta("D8-RHINO-CENSUS-0072", "FamCensusSevenLinetypeSegments", [("CheckLinetypeGroup", "k_linetype")], "rhino", "D8-RHINO-SPLITB-5410", "LayoutLinetype", "exact rational arithmetic and the layout rule written out in the generator",
         "The kernel lays a linetype pattern of dashes, spaces and dots along a straight line of a given length (kernel LayoutLinetype): a positive number is a dash and a negative one a space of that length, 0 is a dot, the first number "
         "must be a dash and at least one space must be present, and a scale multiplies every length; the pattern is repeated whole as often as a whole repeat and a closing dash both fit, the closing dash sits flush at the end of the "
         "line, any leftover widens the last space, a dash that touches the next dash is one dash, and a line too short for one repeat and the closing dash is a single dash; an empty pattern, a pattern starting with a space or a dot, "
         "a pattern without a space, a value that is not finite, and a length or scale that is zero, negative or not finite are refused (no layout, no pieces).",
         {"c1": "whole repeats and the closing dash for [1,-1] along 7, 3 and 5, [0.5,-0.25] along 3 and [2,-1] along 10",
          "c2": "a leftover widens the last space (6.5 and 6.875 on [1,-1], and a four-element pattern along 9)",
          "c3": "a line too short for a repeat and the closing dash is one dash (2.5, 0.25 and 4.75)",
          "c4": "dots stay as pieces of no length at their place in the repeat",
          "c5": "a pattern ending in a dash joins the next repeat's first dash, and the closing dash joins the last one when they touch",
          "c6": "a scale of 2, 0.5 and 0.25 multiplies every length",
          "c7": "an empty pattern, a first element that is a space or a dot, no space, one element only, and a value that is not a number or infinite are refused",
          "c8": "a length or scale of 0, negative, not a number or infinite is refused"},
         "the settings page's segment editor, laying the pattern along polylines, arcs and curves, the document and per-object linetype scales, the printed widths, and the on-screen display")
    meta("D8-RHINO-CENSUS-0580", "FamCensusSevenPrintScaleText", [("CheckPlotScaleGroup", "k_plotscale")], "rhino", "D8-RHINO-SPLITB-5411", "ParsePlotScale", "exact rational arithmetic (drawing / paper)",
         "The kernel reads a print scale typed as paper:drawing (kernel ParsePlotScale): the factor is drawing units per paper unit, drawing / paper, for two positive numbers (decimal and exponent notation, with spaces, tabs and line "
         "breaks around the text or the numbers ignored); FIT is a keyword in any letter case that gives no factor; text without a colon, with more than one colon, with an empty side, with a side that is not a number, or with a side that "
         "is zero, negative or infinite is refused and leaves the result untouched.",
         {"c1": "factors for 1:50, 1:100, 1:20, 1:1, 2:1, 1:0.5, 5:1, 1:1000 and 3:4",
          "c2": "spaces around the text and the colon, a tab and a newline, 1:1e2 and 0.5:1 are read",
          "c3": "FIT in upper, lower and mixed case with spaces is read and gives the factor 0",
          "c4": "thirteen malformed texts (zero or negative sides, no colon, empty, empty sides, words, two colons, trailing letters, inf, nan) are refused and leave the result untouched"},
         "the scale list and the custom scale dialog, remembered scales, the scale of a window or a named view, the scale shown in the print dialog, and its relation to the document's unit system")
    meta("D8-ARCHICAD-CENSUS-0641", "FamCensusSevenPrintScaleSheet", [("CheckSheetGroup", "k_sheets")], "archicad", "D8-ARCHICAD-SPLITB-5419", "SheetOf", "exact rational arithmetic on ISO 216 sheet sizes",
         "The kernel gives the extent of the drawing that a sheet covers at a print scale (kernel SheetOf): for a named paper size the sheet is the paper size in millimetres and the covered extent is each side times drawing / paper of the "
         "scale paper:drawing, so 1:50 covers 50 times the sides of the sheet and 5:1 a fifth of them; a landscape sheet has its two sides swapped first; an unknown paper name or a scale that is not a positive paper:drawing pair is refused.",
         {"c1": "covered extents for A4, A3, A1, A0, letter and a landscape A2 at several scales",
          "c2": "1:1 covers the sheet, 1:25 covers 25 times its sides, 5:1 a fifth, 1:0.5 half and 3:4 four thirds",
          "c3": "an unknown or empty paper name, a drawing side of 0 and a scale without a colon are refused"},
         "the scale list and where the scale is chosen, scale to fit the drawing, the print origin and margins, printing a selected area, and the pen and colour choices of the print")
    meta("D8-ARCHICAD-CENSUS-0645", "FamCensusSevenPaperSizeOrientation", [("CheckPaperSizeGroup", "k_papers"), ("CheckSheetGroup", "k_sheets_orient")], "archicad", "D8-ARCHICAD-SPLITB-5420", "PaperSizeMm and SheetOf", "the ISO 216 sheet sizes (A0 to A4) and 8.5 x 11 inch letter at 25.4 mm per inch",
         "The kernel gives the sheet size of a named paper size and orientation (kernel PaperSizeMm and SheetOf): A0, A1, A2, A3 and A4 are 841 x 1189, 594 x 841, 420 x 594, 297 x 420 and 210 x 297 millimetres and letter is 215.9 x 279.4 "
         "millimetres in portrait (width by height), the name being read in any letter case with spaces, tabs and line breaks around it; landscape swaps the two sides, and the covered extent follows; a name that the table does not hold "
         "(such as A44, A or PAPER) is refused.",
         {"c1": "the six names give their portrait sizes in millimetres",
          "c2": "other letter case (a0, a3, Letter, letter, A2) and spaces, a tab and a newline around the name are read",
          "c3": "names A44, A, empty, PAPER, 'A 4' and 4A are refused",
          "c4": "a landscape sheet at 1:1 has the two sides swapped for each of the six sizes, and a portrait one does not",
          "c5": "the covered extent of a landscape sheet is swapped as well (A3 at 1:20, letter at 1:5)"},
         "other sizes (A5 and smaller, the B series, tabloid and user-defined sizes), the size and orientation options of each output in the publisher, the rotation of the content, and the margins")


def check_clauses():
    for rid, m in META.items():
        used = set(COUNTS.get(rid, {}))
        if used != set(m["clauses"]):
            raise SystemExit("clause mismatch in %s: tables %s, declared %s" % (rid, sorted(used), sorted(m["clauses"])))


def emit():
    out = ["// GENERATED by tools/xo/family_harness/gen_census7.py - do not edit; regenerate with the script.", "// Case tables of the census7 family; every expected value is computed by the Python oracle in the generator.", "#pragma once", "",
           "#include <limits>", "#include <vector>", "", '#include "../fam_censusseven_types.h"', "", "namespace fam_censusseven {"]
    for ctype, name, cases in TABLES:
        out.append("inline const std::vector<%s> %s = {" % (ctype, name))
        for cse in cases:
            out.append("    " + cse + ",")
        out.append("};")
    out.append("}  // namespace fam_censusseven")
    data = "\n".join(out) + "\n"
    t = ["// GENERATED by tools/xo/family_harness/gen_census7.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_censusseven_data.h through fam_censusseven_support.h.",
         '#include "data/fam_censusseven_data.h"', '#include "fam_censusseven_support.h"', '#include "test_registry.h"', ""]
    for rid, m in META.items():
        t.append("D8_EXTRA_TEST(%s) {" % m["test"])
        for fn, tab in m["groups"]:
            present = set()
            for cse in table_cases(tab):
                present.add(re.match(r'^\{"(?:[^"\\]|\\.)*", "(c\d+)"', cse).group(1))
            for c in sorted(present, key=lambda x: int(x[1:])):
                t.append("  // clause: %s %s" % (rid, c))
                t.append("  fam_censusseven::%s(\"%s\", fam_censusseven::%s, \"%s\");" % (fn, rid, tab, c))
        t.append("}")
        t.append("")
    return data, "\n".join(t)


def table_cases(name):
    for ctype, n, cases in TABLES:
        if n == name:
            return cases
    raise KeyError(name)


def rows_json():
    out = []
    for rid, m in META.items():
        counts = COUNTS[rid]
        total = sum(counts.values())
        corpus = ("fam_censusseven_tests.cpp with data/fam_censusseven_data.h (gen_census7.py): %d cases in %d clause groups (%s) against %s"
                  % (total, len(counts), ", ".join("%s %d" % (c, counts[c]) for c in sorted(counts, key=lambda x: int(x[1:]))), m["oracle"]))
        tol = {"class": m["tol_class"], "threshold": m["tol_text"] or "numbers within the tolerance column of each case (1e-13 to 1e-7 absolute, stated per case); refusals and counts equal exactly"}
        out.append({"id": rid, "split_id": m["split_id"], "test": "extra::" + m["test"], "program": m["program"], "op": m["op"], "statement": m["statement"], "corpus": corpus, "tolerance": tol,
                    "clauses": [{"id": c, "text": m["clauses"][c]} for c in sorted(m["clauses"], key=lambda x: int(x[1:]))], "rest": m["rest"],
                    "notes": "P2 census7 2026-12-24: test extra::%s in dino8-kernel/tests/extra/fam_censusseven_tests.cpp, tables from tools/xo/family_harness/gen_census7.py (oracle: %s); clauses %s all asserted; narrowed to the kernel function %s, remainder in open row %s"
                    % (m["test"], m["oracle"], ", ".join(sorted(m["clauses"], key=lambda x: int(x[1:]))), m["op"], m["split_id"])})
    return out


def main():
    build_all()
    define_rows()
    check_clauses()
    data, tests = emit()
    rows = json.dumps(rows_json(), indent=1, ensure_ascii=False) + "\n"
    outs = [(DATA, data), (TESTS, tests), (ROWS, rows)]
    if "--check" in sys.argv:
        bad = [p for p, c in outs if not os.path.exists(p) or open(p, encoding="utf-8").read() != c]
        if bad:
            print("DIFFERS:", bad)
            sys.exit(1)
        print("generated outputs are identical")
        return
    for p, c in outs:
        with open(p, "w", encoding="utf-8", newline="\n") as f:
            f.write(c)
    print("tables %d, cases %d, rows %d" % (len(TABLES), sum(len(t[2]) for t in TABLES), len(META)))


if __name__ == "__main__":
    main()
