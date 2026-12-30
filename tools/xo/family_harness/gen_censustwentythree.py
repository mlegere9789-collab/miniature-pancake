#!/usr/bin/env python3
"""Generator of the censustwentythree family (residual SPLIT rows of the Revit and Rhino lanes with a derivable oracle: roof and floor sloped planes,
a concave foundation boundary offset, static-regain duct sizing, global curve interpolation and curve blends).

Writes dino8-kernel/tests/extra/data/fam_censustwentythree_data.h, dino8-kernel/tests/extra/fam_censustwentythree_tests.cpp and
tools/xo/family_harness/censustwentythree_rows.json. Expected values come from the independent oracles below (closed forms written from the geometry and
from the NURBS formulas; nothing calls the C++ under test). Standard library only. Run from the repository root:
    python3 tools/xo/family_harness/gen_censustwentythree.py
"""
import json
import math
import os
from fractions import Fraction

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
NS = "fam_censustwentythree"


def lit(v):
    return "%r" % float(v)


# ============================================================================================================================ oracles
# ---- sloped planes
def o_arrow(tx, ty, hx, hy, h0, slope, qx, qy):
    L = math.hypot(hx - tx, hy - ty)
    ux, uy = (hx - tx) / L, (hy - ty) / L
    a, b = slope * ux, slope * uy
    c = h0 - a * tx - b * ty
    zq = h0 + slope * ((qx - tx) * ux + (qy - ty) * uy)  # height read along the arrow: independent of a, b, c
    return [a, b, c, abs(slope), math.degrees(math.atan(abs(slope))), math.sqrt(1 + slope * slope), zq]


def poly_area(pts):
    s = 0.0
    for i in range(len(pts)):
        x1, y1 = pts[i]
        x2, y2 = pts[(i + 1) % len(pts)]
        s += x1 * y2 - x2 * y1
    return abs(s) / 2.0


def o_plane_through(p0, p1, p2):
    """plane z = a x + b y + c through three points (x, y, z) by the cross product of two edge vectors"""
    e = [p1[i] - p0[i] for i in range(3)]
    f = [p2[i] - p0[i] for i in range(3)]
    n = [e[1] * f[2] - e[2] * f[1], e[2] * f[0] - e[0] * f[2], e[0] * f[1] - e[1] * f[0]]
    a, b = -n[0] / n[2], -n[1] / n[2]
    return a, b, p0[2] - a * p0[0] - b * p0[1]


def o_vertices(tol, pts):
    """pts = [(x, y, h)]; None when refused"""
    if len(pts) < 3:
        return None
    ref = None
    for k in range(2, len(pts)):
        e = (pts[1][0] - pts[0][0], pts[1][1] - pts[0][1])
        f = (pts[k][0] - pts[0][0], pts[k][1] - pts[0][1])
        if abs(e[0] * f[1] - e[1] * f[0]) > 1e-12:
            ref = k
            break
    if ref is None:
        return None
    a, b, c = o_plane_through(pts[0], pts[1], pts[ref])
    for x, y, h in pts:
        if abs(a * x + b * y + c - h) > tol:
            return None
    return [a, b, c, a * pts[0][0] + b * pts[0][1] + c]


def o_axis(ax, ay, bx, by, z0, pitch, qx, qy):
    L = math.hypot(bx - ax, by - ay)
    if not L > 0 or not abs(pitch) < 90.0:
        return None
    nx, ny = -(by - ay) / L, (bx - ax) / L
    t = math.tan(math.radians(pitch))
    a, b = t * nx, t * ny
    c = z0 - a * ax - b * ay
    zq = z0 + t * ((qx - ax) * nx + (qy - ay) * ny)
    return [a, b, c, zq]


def o_edge(ax, ay, bx, by, h, ang, ix, iy, qx, qy):
    side = (bx - ax) * (iy - ay) - (by - ay) * (ix - ax)
    if side == 0:
        return None
    return o_axis(ax, ay, bx, by, h, ang, qx, qy) if side > 0 else o_axis(bx, by, ax, ay, h, ang, qx, qy)


# ---- polygon offset (per edge distance, mitre)
def o_offset(pts, d):
    n = len(pts)
    if n < 3 or len(d) != n:
        return None
    nrm = []
    for i in range(n):
        ux, uy = pts[(i + 1) % n][0] - pts[i][0], pts[(i + 1) % n][1] - pts[i][1]
        L = math.hypot(ux, uy)
        if L < 1e-12:
            return None
        nrm.append((-uy / L, ux / L))
    out = []
    for k in range(n):
        na, nb = nrm[(k - 1) % n], nrm[k]
        det = na[0] * nb[1] - na[1] * nb[0]
        if abs(det) < 1e-12:
            return None
        da, db = d[(k - 1) % n], d[k]
        # displacement of the vertex: n_a . delta = d_a and n_b . delta = d_b
        dx = (da * nb[1] - db * na[1]) / det
        dy = (db * na[0] - da * nb[0]) / det
        out += [pts[k][0] + dx, pts[k][1] + dy]
    return out


# ---- static regain
def o_regain(v1, rho, R, dp, q):
    if R <= 0 or R > 1 or rho <= 0:
        return [-1.0]
    v2sq = v1 * v1 - 2.0 * dp / (R * rho)
    if not v2sq > 0:
        return [-1.0]
    v2 = math.sqrt(v2sq)
    return [v2, dp, math.sqrt(4.0 * q / (math.pi * v2))]  # the regain between the two velocities is the friction loss it pays for


# ---- B-spline basis
def basis(U, p, i, u):
    if p == 0:
        if U[i] <= u < U[i + 1]:
            return 1.0
        return 1.0 if (u == U[-1] and U[i] < U[i + 1] == U[-1]) else 0.0
    s = 0.0
    if U[i + p] != U[i]:
        s += (u - U[i]) / (U[i + p] - U[i]) * basis(U, p - 1, i, u)
    if U[i + p + 1] != U[i + 1]:
        s += (U[i + p + 1] - u) / (U[i + p + 1] - U[i + 1]) * basis(U, p - 1, i + 1, u)
    return s


def dbasis(U, p, i, u):
    s = 0.0
    if U[i + p] != U[i]:
        s += p / (U[i + p] - U[i]) * basis(U, p - 1, i, u)
    if U[i + p + 1] != U[i + 1]:
        s -= p / (U[i + p + 1] - U[i + 1]) * basis(U, p - 1, i + 1, u)
    return s


def solve(A, B):
    n = len(A)
    M = [A[i][:] + B[i][:] for i in range(n)]
    for c in range(n):
        piv = max(range(c, n), key=lambda r: abs(M[r][c]))
        M[c], M[piv] = M[piv], M[c]
        for r in range(n):
            if r != c:
                f = M[r][c] / M[c][c]
                for j in range(c, len(M[r])):
                    M[r][j] -= f * M[c][j]
    return [[M[i][n + j] / M[i][i] for j in range(len(B[0]))] for i in range(n)]


def o_interp(p, style, pts, expl, mode, t0, t1):
    n = len(pts) - 1
    count = len(pts)
    extra = 2 if mode else 0
    if count < 2 or p < 1 or p > count - 1 + extra:
        return None
    if mode and p < 2:
        return None
    chords = [math.dist(pts[i], pts[i - 1]) for i in range(1, count)]
    if style == 3:
        t = list(expl)
        if any(t[i] <= t[i - 1] for i in range(1, count)):
            return None
    elif style == 2:
        t = [i / n for i in range(count)]
    else:
        if any(d <= 0 for d in chords):
            return None
        cum = [0.0]
        for d in chords:
            cum.append(cum[-1] + (math.sqrt(d) if style == 1 else d))
        t = [c / cum[-1] for c in cum]
        t[-1] = 1.0
    a, b = t[0], t[-1]
    cv = count + extra
    first = 0 if mode else 1
    knots = [a] * (p + 1)
    for i in range(cv - p - 1):
        s = first + i
        knots.append(sum(t[s:s + p]) / p)
    knots += [b] * (p + 1)
    rows, rhs = [], []
    for k in range(count):
        rows.append([basis(knots, p, i, t[k]) for i in range(cv)])
        rhs.append(list(pts[k]))
    if mode:
        scale = (sum(chords) / (b - a)) if mode == 1 else 1.0
        for u, vec in ((a, t0), (b, t1)):
            if mode == 1:
                L = math.sqrt(sum(x * x for x in vec))
                if not L > 0:
                    return None
                vec = [x * scale / L for x in vec]
            rows.append([dbasis(knots, p, i, u) for i in range(cv)])
            rhs.append(list(vec))
    cps = solve(rows, rhs)
    out = list(t) + knots[1:-1]
    for c in cps:
        out += c
    return out


# ---- Bezier polynomials by exact arithmetic
def poly_mul(a, b):
    r = [Fraction(0)] * (len(a) + len(b) - 1)
    for i, x in enumerate(a):
        for j, y in enumerate(b):
            r[i + j] += x * y
    return r


def bern_poly(d, i):
    """monomial coefficients of C(d,i) s^i (1-s)^(d-i)"""
    p = [Fraction(math.comb(d, i))]
    for _ in range(i):
        p = poly_mul(p, [Fraction(0), Fraction(1)])
    for _ in range(d - i):
        p = poly_mul(p, [Fraction(1), Fraction(-1)])
    return p


def poly_deriv(p, k):
    for _ in range(k):
        p = [i * p[i] for i in range(1, len(p))] or [Fraction(0)]
    return p


def poly_eval(p, s):
    return sum(c * s ** i for i, c in enumerate(p))


def bezier_deriv(cps, k, s):
    """k-th derivative of the Bezier curve with control points cps at the (Fraction) parameter s, per coordinate"""
    g = len(cps) - 1
    out = []
    for coord in range(3):
        tot = Fraction(0)
        for i, c in enumerate(cps):
            tot += Fraction(c[coord]) * poly_eval(poly_deriv(bern_poly(g, i), k), s)
        out.append(tot)
    return out


def o_blend(cont, rev0, rev1, h0, s0, h1, s1):
    c0 = [tuple(Fraction(x) for x in p) for p in h0]
    c1 = [tuple(Fraction(x) for x in p) for p in h1]
    s0, s1 = Fraction(s0), Fraction(s1)
    P0 = bezier_deriv(c0, 0, s0)
    P1 = bezier_deriv(c1, 0, s1)
    if math.dist([float(x) for x in P0], [float(x) for x in P1]) <= 1e-9 * max(1.0, math.sqrt(sum(float(x) ** 2 for x in P0))):
        return []
    d = 2 * cont + 1
    D0 = [bezier_deriv(c0, k, s0) for k in range(cont + 1)]
    D1 = [bezier_deriv(c1, k, s1) for k in range(cont + 1)]
    for k in range(1, cont + 1):
        if rev0 and k % 2 == 1:
            D0[k] = [-x for x in D0[k]]
        if rev1 and k % 2 == 1:
            D1[k] = [-x for x in D1[k]]
    rows, rhs = [], []
    for k in range(cont + 1):
        for end, D in ((0, D0), (1, D1)):
            rows.append([poly_eval(poly_deriv(bern_poly(d, i), k), Fraction(end)) for i in range(d + 1)])
            rhs.append(D[k])
    # exact solve over the rationals
    n = d + 1
    M = [rows[i][:] + rhs[i][:] for i in range(n)]
    for c in range(n):
        piv = next(r for r in range(c, n) if M[r][c] != 0)
        M[c], M[piv] = M[piv], M[c]
        pv = M[c][c]
        M[c] = [x / pv for x in M[c]]
        for r in range(n):
            if r != c and M[r][c] != 0:
                f = M[r][c]
                M[r] = [M[r][j] - f * M[c][j] for j in range(n + 3)]
    out = []
    for i in range(n):
        out += [float(M[i][n + j]) for j in range(3)]
    return out


# ============================================================================================================================ tables
def flat(*parts):
    r = []
    for p in parts:
        if isinstance(p, (list, tuple)):
            r += flat(*p)
        else:
            r.append(float(p))
    return r


class Row:
    def __init__(self, rid, test, op, statement, rest, split_id, clause_kind, notes_op):
        self.id, self.test, self.op, self.statement, self.rest, self.split_id = rid, test, op, statement, rest, split_id
        self.kind = clause_kind
        self.notes_op = notes_op
        self.clauses = []  # (cid, text, runner, cases)

    def add(self, text, runner, cases):
        self.clauses.append(("c%d" % (len(self.clauses) + 1), text, runner, cases))


rows = []

# -------------------------------------------------------------------------------------------------------------- D8-REVIT-SPLIT-0028
r28 = Row("D8-REVIT-SPLIT-0028", "extra::FamCensusTwentyThreeRoofSlopeArrowBySlope", "SlopeFromArrowSlope and SlopeFromArrow (sq17)",
          "Roof slope arrow given by a slope value (kernel sq17::SlopeFromArrowSlope, with the head-height form sq17::SlopeFromArrow and PolygonSurfaceArea): an arrow from a tail to a head "
          "in plan with the roof height at the tail and a slope (rise over run along the arrow, negative falling, zero flat) defines the plane z = a x + b y + c whose height at any plan point is the "
          "tail height plus the slope times the distance of that point's projection along the arrow, whatever the arrow's direction (along an axis or oblique) and length; its steepest gradient is the "
          "absolute slope, its angle the arctangent of it in degrees and its surface-to-plan area factor the square root of one plus the square of the slope; giving the head height instead "
          "of the slope gives the same plane when the slope equals the height difference over the arrow length; the surface area of a footprint polygon on it is the plan area times that factor; "
          "an arrow of zero length is refused by both forms",
          "that the arrow lies within the footprint, picking and drawing the arrow, the roof element made from the plane, and the reference application's own results",
          "D8-REVIT-SPLITB-8401", None, "SlopeFromArrowSlope, SlopeFromArrow, PolygonSurfaceArea")
arrows = [
    ("along +y, slope 0.5", (0, 0, 0, 6), 3.0, 0.5, (5, 2)),
    ("along +x, slope 0.2", (1, 1, 11, 1), 2.5, 0.2, (4, -3)),
    ("along -x, rising to the left, slope 0.25", (10, 0, 0, 0), 1.0, 0.25, (2, 7)),
    ("along -y, slope 0.1", (3, 8, 3, 2), 4.0, 0.1, (-1, 5)),
    ("oblique 3-4-5 arrow, slope 0.3", (1, 1, 4, 5), 2.0, 0.3, (6, -2)),
    ("oblique arrow along (-1, 1), slope 0.05", (5, 5, 2, 8), 3.2, 0.05, (0, 0)),
    ("falling, slope -0.04", (0, 0, 12, 5), 3.0, -0.04, (7, 3)),
    ("flat, slope 0", (2, 2, 9, 6), 3.0, 0.0, (4, 4)),
    ("steep, slope 2", (0, 0, 0, 1), 0.0, 2.0, (3, 3)),
    ("short arrow, slope 0.75", (1.5, 2.5, 1.5, 2.6), 6.0, 0.75, (0, 10)),
]
r28.add("height, plane coefficients, gradient, angle and area factor from a slope on arrows along both axes in both senses and oblique, for rising, falling, flat and steep slopes",
        "RunArrowSlope", [(lab + ", query " + str(q), flat(a, h0, s, q), o_arrow(a[0], a[1], a[2], a[3], h0, s, q[0], q[1]), 1e-9) for lab, a, h0, s, q in arrows])
heads = [(lab, a, h0, h0 + s * math.hypot(a[2] - a[0], a[3] - a[1]), q) for lab, a, h0, s, q in arrows]
r28.add("the head-height form gives the plane of the same slope: head height equal to the tail height plus slope times arrow length (ten arrows)",
        "RunArrowHeights", [(lab + " by heights", flat(a, h0, h1, q), o_arrow(a[0], a[1], a[2], a[3], h0, (h1 - h0) / math.hypot(a[2] - a[0], a[3] - a[1]), q[0], q[1]), 1e-9) for lab, a, h0, h1, q in heads])
polys = [("8 x 6 rectangle shifted to (3, 2)", [(3, 2), (11, 2), (11, 8), (3, 8)]), ("scalene quadrilateral away from the origin", [(2, 1), (9, 3), (7, 9), (1, 6)]), ("triangle away from the origin", [(2, 3), (8, 3), (2, 7)]),
         ("pentagon away from the origin", [(1, 1), (6, 0), (8, 4), (4, 8), (0, 5)]), ("hexagon away from the origin", [(3, 2), (7, 2), (9, 5), (7, 8), (3, 8), (1, 5)]), ("8 x 6 rectangle", [(0, 0), (8, 0), (8, 6), (0, 6)]), ("L shape of area 12", [(0, 0), (4, 0), (4, 2), (2, 2), (2, 4), (0, 4)]),
         ("triangle 6 x 4", [(0, 0), (6, 0), (0, 4)]), ("clockwise rectangle", [(0, 0), (0, 5), (7, 5), (7, 0)])]
ar = []
for lab, p in polys:
    for sl in (0.5, -0.3, 0.0, 1.0):
        area = poly_area(p)
        ar.append(("%s, slope %g" % (lab, sl), flat((0, 0, 0, 6), 3.0, sl, len(p), p), [area, area * math.sqrt(1 + sl * sl)], 1e-9))
r28.add("the surface area of a footprint polygon on the plane is the plan area times sqrt(1 + slope^2): rectangle, L shape, triangle and a clockwise listing at four slopes", "RunSurfaceArea", ar)
r28.add("an arrow of zero length is refused by the slope form",
        "RunArrowSlope", [("zero-length arrow at (2, 2)", flat(2, 2, 2, 2, 3.0, 0.1, 0, 0), [], 0.0), ("zero-length arrow at the origin", flat(0, 0, 0, 0, 0.0, 0.5, 1, 1), [], 0.0)])
r28.add("the head-height form refuses a zero-length arrow as well, and accepts an arrow 1e-3 long (heights 3 and 3.001)",
        "RunArrowHeights", [("zero-length arrow, heights 3 and 4", flat(2, 2, 2, 2, 3.0, 4.0, 0, 0), [], 0.0),
                            ("arrow 1e-3 long, heights 3 and 3.001", flat(0, 0, 0, 0.001, 3.0, 3.001, 2, 5), o_arrow(0, 0, 0, 0.001, 3.0, 1.0, 2, 5), 1e-9)])
rows.append(r28)

# -------------------------------------------------------------------------------------------------------------- D8-REVIT-SPLIT-0005
r05 = Row("D8-REVIT-SPLIT-0005", "extra::FamCensusTwentyThreeFloorSlopePlanes", "SlopeFromVertexHeights, SlopeFromAxisPitch, SlopeFromEdgeAngle (sq17)",
          "Floor sloped planes over a boundary sketch (kernel sq17::SlopeFromVertexHeights, SlopeFromAxisPitch and SlopeFromEdgeAngle): heights given at the vertices of a boundary give the plane through "
          "them (found here by the cross product of two edge vectors from the first three vertices that are not collinear in plan) and every vertex height reads back, a vertex more than the "
          "stated tolerance off the plane refusing the whole plane (a deviation just inside the tolerance accepted), fewer than three vertices or all vertices collinear in plan refused; a plane "
          "through an axis line at a given height rising by the tangent of a pitch per unit of perpendicular distance, on the left of the axis direction, falling for a negative pitch and refused "
          "for a pitch of 90 degrees or more or an axis of zero length; and the same plane taken from a boundary edge with the interior on either side of the edge, refused when the interior point lies on the edge line",
          "applying the plane to a floor element and its sketch, per-edge Defines Slope flags, shape-edited sub-elements and the reference application's own results",
          "D8-REVIT-SPLITB-8402", None, "SlopeFromVertexHeights, SlopeFromAxisPitch, SlopeFromEdgeAngle")
sq = [(0, 0), (6, 0), (6, 4), (0, 4)]


def vcase(lab, tol, pts, drop=0):
    n = len(pts)
    return (lab, flat(tol, n, drop, pts), ([] if drop else (o_vertices(tol, pts) or [])), 1e-9)


plane = lambda a, b, c, x, y: a * x + b * y + c
v1 = [(x, y, plane(0.05, -0.02, 3.0, x, y)) for x, y in sq]
v2 = [(x, y, plane(0.0, 0.1, 0.0, x, y)) for x, y in [(0, 0), (10, 0), (10, 5), (3, 5), (0, 2)]]
v3 = [(0, 0, 1.0), (4, 0, 1.0), (4, 3, 2.5), (0, 3, 2.5)]
v4 = [(0, 0, 2.0), (3, 1, 2.3), (1, 4, 1.5)]
v5 = [(0, 0, 0.0), (1, 0, 0.5), (2, 0, 1.0), (0, 2, 1.0)]  # vertex 2 collinear with 0 and 1: the third non-collinear is vertex 3
v6 = [(-4, 2, plane(0.3, -0.2, 2.0, -4, 2)), (3, -1, plane(0.3, -0.2, 2.0, 3, -1)), (5, 6, plane(0.3, -0.2, 2.0, 5, 6)), (-2, 7, plane(0.3, -0.2, 2.0, -2, 7))]
v7 = [(x + 3, y + 2, plane(-0.04, 0.07, 1.5, x + 3, y + 2)) for x, y in [(0, 0), (5, 1), (6, 5), (1, 4)]]
r05.add("the plane through the heights at the vertices of a boundary, with every vertex height read back from it (rectangle, five-vertex polygon, tilted in one direction, a triangle, a plane with a collinear third vertex, vertices in all quadrants)",
        "RunVertexHeights", [vcase(*t) for t in [("rectangle on a two-way plane", 1e-6, v1), ("five-vertex polygon rising along y", 1e-6, v2), ("rectangle rising along y only", 1e-6, v3),
                                                 ("triangle", 1e-6, v4), ("third vertex collinear with the first two", 1e-6, v5), ("vertices in all quadrants", 1e-6, v6), ("shifted quadrilateral", 1e-6, v7)]])
bad_in = [(x, y, h + (0.0009 if i == 2 else 0.0)) for i, (x, y, h) in enumerate(v1)]
bad_out = [(x, y, h + (0.0011 if i == 2 else 0.0)) for i, (x, y, h) in enumerate(v1)]
bad_neg = [(x, y, h - (0.0011 if i == 3 else 0.0)) for i, (x, y, h) in enumerate(v1)]
fifth = [(0, 0, 0.0), (1, 0, 0.0), (0, 1, 0.0), (1, 1, 0.01)]
r05.add("a vertex off the plane by 0.0009 passes a tolerance of 0.001 and one off by 0.0011 (above or below) refuses the plane; the fourth vertex is checked as well as the first three",
        "RunVertexHeights", [vcase("0.0009 off, tolerance 0.001", 0.001, bad_in), vcase("0.0011 off, tolerance 0.001", 0.001, bad_out), vcase("0.0011 below, tolerance 0.001", 0.001, bad_neg),
                             vcase("fourth vertex 0.01 off, tolerance 0.001", 0.001, fifth), vcase("fourth vertex 0.01 off, tolerance 0.02", 0.02, fifth),
                             vcase("fourth vertex exactly 1 off, tolerance 1 (accepted)", 1.0, [(0, 0, 0.0), (1, 0, 0.0), (0, 1, 0.0), (1, 1, 1.0)]),
                             vcase("fourth vertex exactly 1 off, tolerance 0.999 (refused)", 0.999, [(0, 0, 0.0), (1, 0, 0.0), (0, 1, 0.0), (1, 1, 1.0)])])
r05.add("fewer than three vertices or vertices all collinear in plan are refused; a bend of 2e-12 (determinant above 1e-12) is accepted and 5e-13 refused",
        "RunVertexHeights", [vcase("two vertices", 1e-6, [(0, 0, 0.0), (1, 1, 1.0)]), vcase("three collinear vertices", 1e-6, [(0, 0, 0.0), (1, 1, 1.0), (2, 2, 2.0)]),
                             vcase("four collinear vertices", 1e-6, [(0, 0, 0.0), (1, 0, 1.0), (2, 0, 2.0), (3, 0, 3.0)]), vcase("bend 5e-13", 1e-6, [(0, 0, 0.0), (1, 0, 0.0), (2, 5e-13, 0.0)]),
                             vcase("bend 2e-12", 1e-6, [(0, 0, 0.0), (1, 0, 0.0), (2, 2e-12, 0.0)]),
                             vcase("determinant exactly 1e-12 refused", 1e-6, [(0, 0, 0.0), (1, 0, 0.0), (0, 1e-12, 0.0)]),
                             vcase("one height short for four vertices", 1e-6, v1, 1), vcase("two heights short for four vertices", 1e-6, v1, 2)])
ax = [("axis along +x at 3.0, pitch 5", (0, 0, 10, 0), 3.0, 5.0, (4, 6)), ("axis along +x, falling pitch -5", (0, 0, 10, 0), 3.0, -5.0, (4, 6)),
      ("axis along +y, pitch 10", (2, 0, 2, 8), 0.0, 10.0, (-3, 4)), ("axis along -x, pitch 15", (8, 3, 1, 3), 2.0, 15.0, (5, 9)),
      ("oblique axis, pitch 30", (0, 0, 3, 4), 1.0, 30.0, (5, 0)), ("axis away from the origin, pitch 1", (7, -2, 9, 5), 0.5, 1.0, (0, 0)),
      ("flat, pitch 0", (0, 0, 4, 4), 2.0, 0.0, (3, 1)), ("steep, pitch 89.9", (0, 0, 1, 0), 0.0, 89.9, (0, 1))]
r05.add("axis pitch plane: height on the axis, rise per perpendicular distance tan(pitch) on the left of the axis, for axes along both directions of both axes and oblique, rising, falling, flat and steep",
        "RunAxisPitch", [(lab + ", query " + str(q), flat(a, z, p, q), o_axis(a[0], a[1], a[2], a[3], z, p, q[0], q[1]), 1e-9) for lab, a, z, p, q in ax])
r05.add("axis pitch refusals: a pitch of 90, -90 or more, and an axis of zero length (89.9 is accepted in the previous clause)",
        "RunAxisPitch", [("pitch 90", flat(0, 0, 4, 0, 1.0, 90.0, 1, 1), [], 0.0), ("pitch -90", flat(0, 0, 4, 0, 1.0, -90.0, 1, 1), [], 0.0), ("pitch 120", flat(0, 0, 4, 0, 1.0, 120.0, 1, 1), [], 0.0),
                         ("zero-length axis", flat(3, 3, 3, 3, 1.0, 5.0, 1, 1), [], 0.0)])
ed = [("interior left of a to b", (0, 0, 10, 0), 3.0, 5.0, (4, 3), (5, 8)), ("interior right of a to b", (0, 0, 10, 0), 3.0, 5.0, (4, -3), (5, -8)),
      ("edge along +y, interior to the right", (6, 0, 6, 8), 2.0, 10.0, (2, 4), (0, 4)), ("edge along +y, interior to the left", (0, 0, 0, 8), 2.0, 10.0, (4, 4), (4, 4)),
      ("oblique edge, interior above", (0, 0, 8, 6), 1.0, 20.0, (0, 5), (2, 9)), ("oblique edge, interior below", (0, 0, 8, 6), 1.0, 20.0, (8, 0), (6, -3)),
      ("falling away from the edge, -8", (1, 1, 7, 1), 4.0, -8.0, (3, 5), (3, 5)),
      ("interior 0.05 left of a slanted edge", (3, 2, 9, 5), 1.5, 12.0, (5, 3.15), (8, 9)), ("interior 0.05 right of a slanted edge", (3, 2, 9, 5), 1.5, 12.0, (5, 2.95), (8, 9)),
      ("interior 0.04 left of a short edge", (2, 3, 2.5, 3), 1.0, 7.0, (2.2, 3.04), (4, 6)), ("interior 0.04 right of a short edge", (2, 3, 2.5, 3), 1.0, 7.0, (2.2, 2.96), (4, 0)),
      ("edge listed backwards, interior 0.5 left of a to b", (9, 5, 3, 2), 1.5, 12.0, (5, 2.3), (8, 9)), ("edge from a point with both coordinates negative", (-5, -4, -1, -2), 0.5, 3.0, (-3, -2.5), (0, 0))]
r05.add("edge angle plane: the plane through the edge at its height rising at the angle toward the interior point's side, whichever way the edge is listed",
        "RunEdgeAngle", [(lab + ", query " + str(q), flat(e, h, ang, i, q), o_edge(e[0], e[1], e[2], e[3], h, ang, i[0], i[1], q[0], q[1]), 1e-9) for lab, e, h, ang, i, q in ed])
r05.add("an interior point on the edge line is refused (also when the point lies beyond the edge's ends), a zero-length edge is refused, a 90 degree angle is refused",
        "RunEdgeAngle", [("interior point on the edge", flat(0, 0, 10, 0, 3.0, 5.0, 4, 0, 1, 1), [], 0.0), ("interior point on the extension of the edge", flat(0, 0, 10, 0, 3.0, 5.0, 20, 0, 1, 1), [], 0.0),
                         ("zero-length edge", flat(2, 2, 2, 2, 3.0, 5.0, 4, 0, 1, 1), [], 0.0), ("angle 90", flat(0, 0, 10, 0, 3.0, 90.0, 4, 3, 1, 1), [], 0.0)])
rows.append(r05)

# -------------------------------------------------------------------------------------------------------------- D8-REVIT-SPLIT-0064
r64 = Row("D8-REVIT-SPLIT-0064", "extra::FamCensusTwentyThreeFoundationBoundaryOffset", "OffsetPolygonInward (bim4)",
          "Foundation slab boundary offset by mitre on non-rectangular boundaries (kernel bim4::OffsetPolygonInward): each edge of a counter-clockwise polygon moves inward by its own distance (outward for a "
          "negative one) and neighbouring offset lines meet at a mitre vertex, including at a concave (reflex) corner and on boundaries of three or more than four edges; the offset triangle "
          "is similar to the original with the inradius reduced by the distance; a uniform distance leaves parallel edges the distance apart; distances differing per edge give the intersection of the individually "
          "offset lines; a boundary with fewer than three vertices, a distance list of another length, an edge shorter than 1e-12 or two neighbouring edges that are parallel (turn sine under 1e-12) is refused",
          "concave corners resolved by trimming instead of a mitre, boundaries that offset into themselves, arcs, the instance property that holds the offset and the reference application's own results",
          "D8-REVIT-SPLITB-8403", None, "OffsetPolygonInward")


def ocase(lab, pts, d, tol=1e-9, dcount=None):
    n = len(pts)
    dd = list(d)
    exp = o_offset(pts, dd) or []
    return (lab, flat(n, pts, len(dd), dd), exp, tol)


Lsh = [(0, 0), (4, 0), (4, 2), (2, 2), (2, 4), (0, 4)]
Tsh = [(0, 0), (6, 0), (6, 2), (4, 2), (4, 6), (2, 6), (2, 2), (0, 2)]
tri = [(0, 0), (4, 0), (0, 3)]
hexag = [(math.cos(k * math.pi / 3) * 3, math.sin(k * math.pi / 3) * 3) for k in range(6)]
pent = [(0, 0), (6, 0), (7, 3), (3, 6), (-1, 3)]
r64.add("L-shaped boundary (one reflex corner) offset inward and outward by 0.25 and 0.5 and by a different distance on each edge",
        "RunOffset", [ocase("L shape inward 0.25", Lsh, [0.25] * 6), ocase("L shape outward 0.25", Lsh, [-0.25] * 6), ocase("L shape inward 0.5", Lsh, [0.5] * 6),
                      ocase("L shape, distances 0.1 .. 0.6", Lsh, [0.1, 0.2, 0.3, 0.4, 0.5, 0.6]), ocase("L shape, one edge outward", Lsh, [0.2, 0.2, -0.3, 0.2, 0.2, 0.2]),
                      ocase("L shape, distance 0 gives the boundary back", Lsh, [0.0] * 6)])
r64.add("T-shaped boundary (two reflex corners) and a pentagon offset uniformly and per edge",
        "RunOffset", [ocase("T shape inward 0.2", Tsh, [0.2] * 8), ocase("T shape outward 0.2", Tsh, [-0.2] * 8), ocase("T shape, alternating 0.1 and 0.3", Tsh, [0.1, 0.3] * 4),
                      ocase("pentagon inward 0.5", pent, [0.5] * 5), ocase("pentagon, per edge", pent, [0.1, 0.2, 0.3, 0.4, 0.5]), ocase("hexagon inward 0.4", hexag, [0.4] * 6)])
r64.add("the 3-4-5 triangle offset inward by d is similar to it with inradius 1 - d: vertex values for d = 0.25, 0.5 and an outward -0.5; and a rectangle offset uniformly stays a rectangle of the reduced size",
        "RunOffset", [ocase("triangle inward 0.25", tri, [0.25] * 3), ocase("triangle inward 0.5", tri, [0.5] * 3), ocase("triangle outward 0.5", tri, [-0.5] * 3),
                      ocase("rectangle 10 x 8 inward 1.5", [(0, 0), (10, 0), (10, 8), (0, 8)], [1.5] * 4), ocase("rectangle 10 x 8, distances 1, 2, 3, 4", [(0, 0), (10, 0), (10, 8), (0, 8)], [1.0, 2.0, 3.0, 4.0])])
r64.add("refusals: two vertices, a distance list shorter or longer than the vertex list, an edge of length 5e-13 (and 5e-12 accepted), neighbouring edges parallel (collinear vertex, a bend of 5e-13 refused and 2e-12 accepted)",
        "RunOffset", [("two vertices", flat(2, [(0, 0), (1, 0)], 2, [0.1, 0.1]), [], 0.0), ("distance list too short", flat(4, [(0, 0), (4, 0), (4, 3), (0, 3)], 3, [0.1, 0.1, 0.1]), [], 0.0),
                      ("distance list too long", flat(3, [(0, 0), (4, 0), (0, 3)], 4, [0.1, 0.1, 0.1, 0.1]), [], 0.0), ("no distances", flat(3, [(0, 0), (4, 0), (0, 3)], 0), [], 0.0),
                      ("repeated vertex, edge 0", flat(4, [(0, 0), (4, 0), (4, 0), (0, 3)], 4, [0.1] * 4), [], 0.0),
                      ocase("edge 5e-12 long, distance 0", [(0, 0), (5e-12, 0), (5e-12, 1), (0, 1)], [0.0] * 4, 1e-11),
                      ("edge 5e-13 long", flat(4, [(0, 0), (5e-13, 0), (5e-13, 1), (0, 1)], 4, [0.0] * 4), [], 0.0),
                      ("collinear vertex on an edge", flat(5, [(0, 0), (2, 0), (4, 0), (4, 3), (0, 3)], 5, [0.1] * 5), [], 0.0),
                      ("bend 5e-13", flat(4, [(0, 0), (1, 0), (2, 5e-13), (0, 3)], 4, [0.0] * 4), [], 0.0),
                      ocase("edge exactly 1e-12 long, distance 0", [(0, 0), (1e-12, 0), (1e-12, 1), (0, 1)], [0.0] * 4, 1e-11),
                      ocase("bend exactly 1e-12 (determinant 1e-12) accepted, distance 0", [(0, 0), (1, 0), (2, 1e-12), (0, 3)], [0.0] * 4, 1e-9),
                      ocase("bend 2e-12, distance 0", [(0, 0), (1, 0), (2, 2e-12), (0, 3)], [0.0] * 4, 1e-9)])
rows.append(r64)

# -------------------------------------------------------------------------------------------------------------- D8-REVIT-SPLIT-0066
r66 = Row("D8-REVIT-SPLIT-0066", "extra::FamCensusTwentyThreeStaticRegainSizing", "StaticRegainDownstreamVelocity, StaticRegain and DiameterForVelocity (bim3, bim4)",
          "Static-regain duct sizing (kernel bim4::StaticRegainDownstreamVelocity, StaticRegain and bim3::DiameterForVelocity): after a branch a duct section is sized so that the static pressure regained "
          "by the velocity drop, R times half the air density times the difference of the squared velocities, pays for the friction loss of the next section, so the downstream velocity is "
          "sqrt(V1^2 - 2 dp / (R rho)) and the regain equals the loss; the round duct for a given flow at that velocity has diameter sqrt(4 Q / (pi V2)); no loss keeps the velocity; a loss "
          "that the regain cannot pay (velocity squared not positive, including exactly zero), a regain factor of zero or below or above one (one itself accepted) and a density of zero or below give no velocity (reported as -1)",
          "choosing the next larger stock size, the fixed-size constraint lock, equal-friction and velocity methods, tables of regain factors, and the reference application's own sizing results",
          "D8-REVIT-SPLITB-8404", None, "StaticRegainDownstreamVelocity, StaticRegain, DiameterForVelocity")
rg = []
for v1, rho, R, dp, q, lab in [(10, 1.2, 0.75, 15, 0.4, "10 m/s, R 0.75, 15 Pa"), (8, 1.2, 0.5, 4, 0.25, "8 m/s, R 0.5, 4 Pa"), (12, 1.18, 0.9, 20, 0.6, "12 m/s, R 0.9, 20 Pa"),
                               (6, 1.2, 1.0, 5, 0.1, "6 m/s, R 1"), (15, 1.1, 0.3, 30, 1.5, "15 m/s, R 0.3"), (9, 1.25, 0.6, 0.5, 0.2, "9 m/s, 0.5 Pa"), (7.5, 1.2, 0.8, 10, 0.05, "7.5 m/s, R 0.8, 10 Pa"),
                               (10, 1.2, 0.75, 0.0, 0.3, "no friction loss")]:
    rg.append((lab, flat(v1, rho, R, dp, q), o_regain(v1, rho, R, dp, q), 1e-9))
r66.add("downstream velocity, the regain between the velocities (equal to the friction loss paid) and the round duct diameter for the flow, eight combinations including R = 1 and a loss of zero", "RunRegain", rg)
r66.add("losses the regain cannot pay: 50 Pa at R 0.75 (negative velocity squared), a loss that makes the velocity squared exactly zero (refused: V 4, density 2, R 0.5, 8 Pa) against 7.5 Pa (velocity 1, accepted) and 44.9 Pa at R 0.75 (accepted)",
        "RunRegain", [("50 Pa", flat(10, 1.2, 0.75, 50, 0.4), o_regain(10, 1.2, 0.75, 50, 0.4), 1e-9), ("exactly 45 Pa", flat(10, 1.2, 0.75, 45, 0.4), o_regain(10, 1.2, 0.75, 45, 0.4), 1e-9),
                      ("44.9 Pa", flat(10, 1.2, 0.75, 44.9, 0.4), o_regain(10, 1.2, 0.75, 44.9, 0.4), 1e-9),
                      ("velocity squared exactly 0 (V 4, rho 2, R 0.5, 8 Pa)", flat(4, 2.0, 0.5, 8.0, 0.4), o_regain(4, 2.0, 0.5, 8.0, 0.4), 1e-9), ("velocity squared exactly 1", flat(4, 2.0, 0.5, 7.5, 0.4), o_regain(4, 2.0, 0.5, 7.5, 0.4), 1e-9), ("100 Pa", flat(10, 1.2, 0.75, 100, 0.4), o_regain(10, 1.2, 0.75, 100, 0.4), 1e-9)])
r66.add("regain factor and density limits: R = 0, 1.0000001 and -0.5 and a density of 0 and -1 give no velocity; R = 1 and R = 1e-6 are accepted",
        "RunRegain", [(t[0], flat(10, t[1], t[2], t[3] if len(t) > 3 else 5.0, 0.4), o_regain(10, t[1], t[2], t[3] if len(t) > 3 else 5.0, 0.4), 1e-9) for t in [("R 0", 1.2, 0.0), ("R 1.0000001", 1.2, 1.0000001), ("R -0.5", 1.2, -0.5), ("density 0", 0.0, 0.75), ("density 0 with a negative loss", 0.0, 0.75, -5.0), ("density 1 accepted", 1.0, 0.75),
                                                                                                                  ("density -1", -1.0, 0.75), ("R 1", 1.2, 1.0), ("R 1e-6, 5 Pa", 1.2, 1e-6)]])
rows.append(r66)

# -------------------------------------------------------------------------------------------------------------- D8-RHINO-SPLIT-0004
r04 = Row("D8-RHINO-SPLIT-0004", "extra::FamCensusTwentyThreeCurveInterpolation", "InterpolateCurve",
          "Global curve interpolation through points with the three automatic parameter styles, explicit parameters and end derivatives (kernel InterpolateCurve): the data parameters are the cumulative chord length "
          "(chord), its square root (centripetal) or k/n (uniform), each normalised to 0..1, or the explicit increasing list given; the knot vector is clamped with interior knots the averages of "
          "p consecutive data parameters, and the control points solve the collocation system of the B-spline basis, for degrees 1 to the point count minus one on three-dimensional data; with end "
          "tangents (degree 2 or more) there are two more control points and knots are averaged from the first window, the tangent being the derivative at the end in the curve's own parameter when it "
          "is a derivative and, when only a direction, scaled to the total chord length over the domain length; the call is refused for fewer than 2 points, a degree below 1 or above the point count minus 1 "
          "plus the number of tangents, coincident neighbouring points in the chord and centripetal styles, non-increasing explicit parameters, a tangent with degree 1, and a zero direction",
          "closed and periodic curves, a tangent at one end only, the Rhino-equivalent degree and knots within a document tolerance, picking locations and the reference application's own results",
          "D8-RHINO-SPLITB-8401", None, "InterpolateCurve")
P1 = [(0, 0, 0), (1, 2, 0), (3, 1, 1), (4, 4, 0), (6, 3, 2)]
P2 = [(0, 0, 0), (2, 1, 0.5), (3, 3, 1), (5, 3.5, 0.5), (6, 1, 2), (8, 0, 1), (9, 2, 0)]
P3 = [(0, 0, 0), (1, 1, 0), (2, 0, 0)]
P4 = [(0, 0, 0), (3, 4, 12)]
P5 = [(0, 0, 0), (0.1, 0, 0), (5, 1, 0), (5.2, 3, 1), (9, 3, 2), (9.1, 7, 2)]


def icase(lab, p, style, pts, expl=(), mode=0, t0=(), t1=(), tol=1e-8):
    exp = o_interp(p, style, pts, list(expl), mode, list(t0), list(t1)) or []
    return (lab, flat(p, style, len(pts), pts, list(expl), mode, list(t0), list(t1)), exp, tol)


r04.add("chord-length parameters: degrees 1, 2, 3 and 4 through five points, degrees 3, 5 and 6 through seven, degree 2 through three, degree 1 through two",
        "RunInterpolation", [icase("deg 1, 5 points", 1, 0, P1), icase("deg 2, 5 points", 2, 0, P1), icase("deg 3, 5 points", 3, 0, P1), icase("deg 4, 5 points", 4, 0, P1),
                             icase("deg 3, 7 points", 3, 0, P2), icase("deg 5, 7 points", 5, 0, P2), icase("deg 6, 7 points", 6, 0, P2), icase("deg 2, 3 points", 2, 0, P3),
                             icase("deg 1, 2 points", 1, 0, P4), icase("deg 3, unevenly spaced points", 3, 0, P5), icase("deg 2, unevenly spaced points", 2, 0, P5)])
r04.add("centripetal parameters (square root of the chord) differ from chord length on uneven spacing: degrees 2, 3 and 4 on the uneven set and 3 on the others",
        "RunInterpolation", [icase("deg 3 uneven", 3, 1, P5), icase("deg 2 uneven", 2, 1, P5), icase("deg 4 uneven", 4, 1, P5), icase("deg 3, 5 points", 3, 1, P1), icase("deg 3, 7 points", 3, 1, P2),
                             icase("deg 1, 5 points", 1, 1, P1), icase("deg 2, 3 points", 2, 1, P3)])
r04.add("uniform parameters k/n: degrees 1 to 4 on five points, degree 3 on the uneven set",
        "RunInterpolation", [icase("deg 1", 1, 2, P1), icase("deg 2", 2, 2, P1), icase("deg 3", 3, 2, P1), icase("deg 4", 4, 2, P1), icase("deg 3 uneven", 3, 2, P5), icase("deg 5 uneven", 5, 2, P5)])
r04.add("explicit parameters give the data parameters and a domain other than 0..1: degrees 1, 2, 3, 4 on five points with parameters 2, 3, 5, 6.5, 10 and degree 3 on seven with 0.5 step",
        "RunInterpolation", [icase("deg 1 explicit", 1, 3, P1, [2, 3, 5, 6.5, 10]), icase("deg 2 explicit", 2, 3, P1, [2, 3, 5, 6.5, 10]), icase("deg 3 explicit", 3, 3, P1, [2, 3, 5, 6.5, 10]),
                             icase("deg 4 explicit", 4, 3, P1, [2, 3, 5, 6.5, 10]), icase("deg 3, 7 points explicit", 3, 3, P2, [0.5 * i - 1 for i in range(7)]), icase("deg 2, negative start", 2, 3, P3, [-4, -3.5, 1])])
r04.add("end tangents given as derivatives in the curve's own parameter (mode 2): degrees 2, 3, 4 and 5 on five points, chord and explicit parameters, a zero derivative",
        "RunInterpolation", [icase("deg 3 chord", 3, 0, P1, (), 2, (1, 1, 0), (0, -1, 1)), icase("deg 2 chord", 2, 0, P1, (), 2, (2, 0, 0), (0, 3, -1)), icase("deg 4 chord", 4, 0, P1, (), 2, (1, 1, 0), (0, -1, 1)),
                             icase("deg 5 chord (point count + 1)", 5, 0, P1, (), 2, (1, 0, 1), (-1, 0, 0)), icase("deg 3 explicit", 3, 3, P1, [2, 3, 5, 6.5, 10], 2, (1, 1, 0), (0, -1, 1)),
                             icase("deg 3 uniform", 3, 2, P1, (), 2, (3, 1, 0), (1, -2, 1)), icase("deg 3 zero derivatives", 3, 0, P1, (), 2, (0, 0, 0), (0, 0, 0)),
                             icase("deg 3, 7 points", 3, 0, P2, (), 2, (1, 0, 0), (1, 0, 0))])
r04.add("end tangents given as directions (mode 1): the vector's length is ignored and the derivative is the direction times total chord length over the domain length (chord, centripetal, uniform and explicit)",
        "RunInterpolation", [icase("deg 3 chord, unit", 3, 0, P1, (), 1, (1, 0, 0), (0, 1, 0)), icase("deg 3 chord, length 5", 3, 0, P1, (), 1, (5, 0, 0), (0, 5, 0)), icase("deg 3 chord, length 0.2", 3, 0, P1, (), 1, (0.2, 0, 0), (0, 0.2, 0)),
                             icase("deg 3 centripetal", 3, 1, P5, (), 1, (1, 1, 0), (0, 1, 1)), icase("deg 3 uniform", 3, 2, P1, (), 1, (1, 2, 3), (-1, 0, 2)),
                             icase("deg 3 explicit", 3, 3, P1, [2, 3, 5, 6.5, 10], 1, (1, 1, 0), (0, -1, 1)), icase("deg 2 chord", 2, 0, P2, (), 1, (0, 1, 0), (1, 0, 0)), icase("deg 4 chord", 4, 0, P2, (), 1, (0, 1, 0), (1, 0, 0))])
def helix(m):
    return [(0.5 * i + 0.3 * math.sin(0.7 * i), 2.0 * math.sin(0.45 * i) + 0.1 * i, 0.8 * math.cos(0.3 * i) + 0.05 * i * i % 3) for i in range(m)]


H24, H30 = helix(24), helix(30)
BIG = [("deg 3, 24 points chord", 3, 0, H24), ("deg 5, 24 points chord", 5, 0, H24), ("deg 4, 30 points centripetal", 4, 1, H30), ("deg 2, 30 points uniform", 2, 2, H30), ("deg 6, 30 points chord", 6, 0, H30)]
r04.add("longer data sets (24 and 30 points) so every band of the collocation system is exercised: degrees 2 to 6, three styles, with end derivatives and end directions",
        "RunInterpolation", [icase(*t) for t in BIG] + [icase("deg 3, 24 points, derivatives", 3, 0, H24, (), 2, (1, 0.5, 0), (1, -0.4, 0.2)), icase("deg 5, 30 points, directions", 5, 0, H30, (), 1, (0, 1, 0), (1, 0, 1)),
                                                      icase("deg 3, 30 points explicit", 3, 3, H30, [1.5 * i * i / 30 + i for i in range(30)])])
big4000 = [(0.01 * i, math.sin(0.01 * i), 0.0) for i in range(4000)]
big4001 = [(0.01 * i, math.sin(0.01 * i), 0.0) for i in range(4001)]
refused = [
    ("one point", flat(3, 0, 1, [(0, 0, 0)], 0), [], 0.0), ("degree 0", flat(0, 0, 5, P1, 0), [], 0.0), ("degree 5 through 5 points", flat(5, 0, 5, P1, 0), [], 0.0), ("degree 4 through 3 points", flat(4, 0, 3, P3, 0), [], 0.0),
    ("degree 7 with both tangents through 5 points", flat(7, 0, 5, P1, 2, (1, 0, 0), (0, 1, 0)), [], 0.0), ("tangents with degree 1", flat(1, 0, 5, P1, 2, (1, 0, 0), (0, 1, 0)), [], 0.0),
    ("zero start direction", flat(3, 0, 5, P1, 1, (0, 0, 0), (0, 1, 0)), [], 0.0), ("zero end direction", flat(3, 0, 5, P1, 1, (1, 0, 0), (0, 0, 0)), [], 0.0),
    ("coincident neighbours, chord", flat(3, 0, 5, [(0, 0, 0), (1, 1, 0), (1, 1, 0), (3, 1, 1), (4, 4, 0)], 0), [], 0.0),
    ("coincident neighbours, centripetal", flat(3, 1, 5, [(0, 0, 0), (1, 1, 0), (1, 1, 0), (3, 1, 1), (4, 4, 0)], 0), [], 0.0),
    ("explicit parameters not increasing", flat(3, 3, 5, P1, [0, 1, 1, 2, 3], 0), [], 0.0), ("explicit parameters decreasing", flat(3, 3, 5, P1, [0, 2, 1, 3, 4], 0), [], 0.0),
    icase("degree 6 with both tangents through 5 points is accepted", 6, 0, P1, (), 2, (1, 0, 0), (0, 1, 0)),
    ("4001 points", flat(1, 2, 4001, big4001, 0), [], 0.0),
    ("4000 points, degree 1, uniform", flat(1, 2, 4000, big4000, 0), flat([i / 3999.0 for i in range(4000)], [0.0] + [i / 3999.0 for i in range(1, 3999)] + [1.0], big4000), 1e-9),
]
r04.add("refusals: one point, degree 0, degree above the point count minus 1 (and degree 6 accepted when both tangents add two), tangents with degree 1, zero direction at either end, coincident neighbours under chord and centripetal, explicit parameters equal or decreasing",
        "RunInterpolation", refused)
rows.append(r04)

# -------------------------------------------------------------------------------------------------------------- D8-RHINO-SPLIT-0002
r02 = Row("D8-RHINO-SPLIT-0002", "extra::FamCensusTwentyThreeBlendCurves", "BlendCurves",
          "Blend curves between lines and Bezier curves of other degrees, at interior parameters and with every flag combination (kernel NurbsCurve::BlendCurves): the blend is the Bezier curve of degree 2g + 3 "
          "(g the continuity 1 to 4) from the point of the first curve at its parameter to the point of the second at its parameter whose derivatives of order 1 to g at the start equal the first "
          "curve's own derivatives there and at the end equal the second curve's, an odd-order derivative negated when that curve's reverse flag is set; the host curves are lines (two control points) "
          "and Bezier curves of degree 2 to 5, taken at their ends and at interior parameters; the call fails when the two points coincide, and throws an invalid-argument error for a continuity "
          "outside 1 to 4 or a parameter outside the curve's domain",
          "arcs and other rational curves, closed and periodic hosts, hosts whose domain is not 0..1, the bulge handles of the command and the reference application's own results",
          "D8-RHINO-SPLITB-8402", None, "BlendCurves")
L1 = [(0, 0, 0), (4, 0, 0)]
L2 = [(7, 3, 0), (11, 5, 1)]
L3 = [(6, 2, 1), (6, 8, 3)]
Q1 = [(0, 0, 0), (2, 3, 0), (4, 0, 1)]
Q2 = [(9, 1, 2), (11, 4, 0), (14, 3, 1)]
C3 = [(0, 0, 0), (1, 2, 0), (3, 2, 1), (4, 0, 2)]
C3b = [(8, 1, 1), (9, 3, 0), (11, 3, 2), (12, 1, 1)]
C4 = [(0, 0, 0), (1, 1, 0), (2, -1, 1), (3, 1, 0), (4, 0, 1)]
C5 = [(7, 0, 0), (8, 2, 1), (9, -1, 0), (10, 2, 2), (11, 1, 1), (12, 3, 0)]


def bcase(lab, cont, r0, r1, h0, s0, h1, s1, tol=1e-8):
    exp = o_blend(cont, r0, r1, h0, s0, h1, s1)
    return (lab, flat(cont, int(r0), int(r1), len(h0) - 1, s0, h0, len(h1) - 1, s1, h1), exp, tol)


r02.add("two lines, continuity 1 to 4, from the end of the first (parameter 1) to the start of the second (parameter 0), with the sense flags clear; the blend of degree 3, 5, 7 and 9",
        "RunBlend", [bcase("G%d line to line" % g, g, 0, 0, L1, 1.0, L2, 0.0) for g in (1, 2, 3, 4)])
r02.add("lines and quadratic Bezier curves at their ends: line to quadratic, quadratic to line and quadratic to quadratic at continuity 1, 2 and 3",
        "RunBlend", [bcase("G1 line to quadratic", 1, 0, 0, L1, 1.0, Q2, 0.0), bcase("G2 line to quadratic", 2, 0, 0, L1, 1.0, Q2, 0.0), bcase("G3 line to quadratic", 3, 0, 0, L1, 1.0, Q2, 0.0),
                     bcase("G1 quadratic to line", 1, 0, 0, Q1, 1.0, L2, 0.0), bcase("G2 quadratic to line", 2, 0, 0, Q1, 1.0, L2, 0.0), bcase("G3 quadratic to line", 3, 0, 0, Q1, 1.0, L2, 0.0),
                     bcase("G1 quadratic to quadratic", 1, 0, 0, Q1, 1.0, Q2, 0.0), bcase("G2 quadratic to quadratic", 2, 0, 0, Q1, 1.0, Q2, 0.0), bcase("G3 quadratic to quadratic", 3, 0, 0, Q1, 1.0, Q2, 0.0)])
r02.add("quartic and quintic Bezier hosts against cubic and line hosts at continuity 1 to 4",
        "RunBlend", [bcase("G%d quartic to quintic" % g, g, 0, 0, C4, 1.0, C5, 0.0) for g in (1, 2, 3, 4)] + [bcase("G%d cubic to quintic" % g, g, 0, 0, C3, 1.0, C5, 0.0) for g in (2, 4)] +
                    [bcase("G%d quintic to cubic" % g, g, 0, 0, C5, 1.0, C3b, 0.0) for g in (3, 4)] + [bcase("G4 line to quartic", 4, 0, 0, L1, 1.0, C4[:], 0.0)])
r02.add("the sense flags: reverse on the first, on the second and on both change only the odd-order derivatives (lines, a cubic pair and a quartic against a quintic at continuity 1 to 4)",
        "RunBlend", [bcase("G%d cubic pair, reverse first" % g, g, 1, 0, C3, 1.0, C3b, 0.0) for g in (1, 2, 3)] + [bcase("G%d cubic pair, reverse second" % g, g, 0, 1, C3, 1.0, C3b, 0.0) for g in (1, 2, 3)] +
                    [bcase("G%d cubic pair, reverse both" % g, g, 1, 1, C3, 1.0, C3b, 0.0) for g in (1, 2, 4)] + [bcase("G4 quartic to quintic, reverse both", 4, 1, 1, C4, 1.0, C5, 0.0),
                     bcase("G1 line to line, reverse first", 1, 1, 0, L1, 0.0, L2, 0.0), bcase("G2 line to line, reverse second", 2, 0, 1, L1, 1.0, L3, 1.0)])
r02.add("interior parameters of a host: a cubic at 0.4 and 0.75, a quartic at 0.5, a quintic at 0.3 and 0.9, against another host at its end, continuity 1 to 4",
        "RunBlend", [bcase("G%d cubic at 0.4 to cubic at 0" % g, g, 0, 0, C3, 0.4, C3b, 0.0) for g in (1, 2, 3)] + [bcase("G3 cubic at 0.75 to quintic at 0.3", 3, 0, 0, C3, 0.75, C5, 0.3),
                     bcase("G2 quartic at 0.5 to line at 0.5", 2, 0, 0, C4, 0.5, L2, 0.5), bcase("G4 quintic at 0.9 to cubic at 0.2", 4, 0, 0, C5, 0.9, C3b, 0.2), bcase("G2 cubic at 0 to cubic at 1", 2, 0, 0, C3, 0.0, C3b, 1.0),
                     bcase("G1 line at 0.25 to line at 0.75", 1, 0, 0, L1, 0.25, L2, 0.75)])
r02.add("refusals: coincident end points fail without throwing (any continuity, a coincidence of 1e-10 on points of scale 10); continuity 0 and 5 throw; a parameter outside [0, 1] on either host throws",
        "RunBlend", [("coincident end points", flat(2, 0, 0, 1, 1.0, [(0, 0, 0), (4, 0, 0)], 1, 0.0, [(4, 0, 0), (8, 3, 1)]), [], 0.0),
                     ("end points 1e-10 apart at scale 10", flat(1, 0, 0, 1, 1.0, [(0, 0, 0), (10, 0, 0)], 1, 0.0, [(10, 1e-10, 0), (14, 3, 1)]), [], 0.0),
                     ("end points 1e-6 apart is accepted", flat(1, 0, 0, 1, 1.0, [(0, 0, 0), (10, 0, 0)], 1, 0.0, [(10, 1e-6, 0), (14, 3, 1)]), o_blend(1, 0, 0, [(0, 0, 0), (10, 0, 0)], 1.0, [(10, 1e-6, 0), (14, 3, 1)], 0.0), 1e-8),
                     ("scale 100 on x, gap 0.99999e-7 refused", flat(1, 0, 0, 1, 1.0, [(0, 0, 0), (100, 0, 0)], 1, 0.0, [(100, 0.99999e-7, 0), (104, 3, 1)]), [], 0.0),
                     ("scale 100 on x, gap 1.000025e-7 accepted", flat(1, 0, 0, 1, 1.0, [(0, 0, 0), (100, 0, 0)], 1, 0.0, [(100, 1.000025e-7, 0), (104, 3, 1)]), o_blend(1, 0, 0, [(0, 0, 0), (100, 0, 0)], 1.0, [(100, 1.000025e-7, 0), (104, 3, 1)], 0.0), 1e-8),
                     ("scale 100 on y, gap 0.99999e-7 refused", flat(1, 0, 0, 1, 1.0, [(0, 0, 0), (0, 100, 0)], 1, 0.0, [(0.99999e-7, 100, 0), (3, 104, 1)]), [], 0.0),
                     ("scale 100 on y, gap 1.000025e-7 accepted", flat(1, 0, 0, 1, 1.0, [(0, 0, 0), (0, 100, 0)], 1, 0.0, [(1.000025e-7, 100, 0), (3, 104, 1)]), o_blend(1, 0, 0, [(0, 0, 0), (0, 100, 0)], 1.0, [(1.000025e-7, 100, 0), (3, 104, 1)], 0.0), 1e-8),
                     ("scale 100 on z, gap 0.99999e-7 refused", flat(1, 0, 0, 1, 1.0, [(0, 0, 0), (0, 0, 100)], 1, 0.0, [(0.99999e-7, 0, 100), (3, 1, 104)]), [], 0.0),
                     ("scale 100 on z, gap 1.000025e-7 accepted", flat(1, 0, 0, 1, 1.0, [(0, 0, 0), (0, 0, 100)], 1, 0.0, [(1.000025e-7, 0, 100), (3, 1, 104)]), o_blend(1, 0, 0, [(0, 0, 0), (0, 0, 100)], 1.0, [(1.000025e-7, 0, 100), (3, 1, 104)], 0.0), 1e-8),
                     ("scale 0.5, gap 1.5e-9 accepted", flat(1, 0, 0, 1, 1.0, [(0, 0, 0), (0.5, 0, 0)], 1, 0.0, [(0.5, 1.5e-9, 0), (3, 1, 1)]), o_blend(1, 0, 0, [(0, 0, 0), (0.5, 0, 0)], 1.0, [(0.5, 1.5e-9, 0), (3, 1, 1)], 0.0), 1e-8),
                     ("scale 0.5, gap 0.9e-9 refused", flat(1, 0, 0, 1, 1.0, [(0, 0, 0), (0.5, 0, 0)], 1, 0.0, [(0.5, 0.9e-9, 0), (3, 1, 1)]), [], 0.0),
                     ("continuity 0", flat(0, 0, 0, 1, 1.0, L1, 1, 0.0, L2), [-1.0], 0.0), ("continuity 5", flat(5, 0, 0, 1, 1.0, L1, 1, 0.0, L2), [-1.0], 0.0),
                     ("first parameter 1.01", flat(1, 0, 0, 1, 1.01, L1, 1, 0.0, L2), [-1.0], 0.0), ("first parameter -0.01", flat(1, 0, 0, 1, -0.01, L1, 1, 0.0, L2), [-1.0], 0.0),
                     ("second parameter 1.01", flat(1, 0, 0, 1, 1.0, L1, 1, 1.01, L2), [-1.0], 0.0), ("second parameter -0.01", flat(1, 0, 0, 1, 1.0, L1, 1, -0.01, L2), [-1.0], 0.0)])
rows.append(r02)

# -------------------------------------------------------------------------------------------------------------- D8-REVIT-SPLIT-0014
def o_rail(maxpost, bw, clear, path):
    """railing along a polyline: stations of posts and balusters by trial over the bay and baluster counts"""
    posts, bal, base, bays = [], [], 0.0, 0
    for i in range(len(path) - 1):
        L = math.hypot(path[i + 1][0] - path[i][0], path[i + 1][1] - path[i][1])
        if L <= 0 or maxpost <= 0:
            base += L
            continue
        b = 1
        while b < L / maxpost - 1e-9:
            b += 1
        st = [L * j / b for j in range(b + 1)]
        for k, x in enumerate(st):
            if i > 0 and k == 0:
                continue
            posts.append(base + x)
        for k in range(b):
            bay = st[k + 1] - st[k]
            n = 0
            while bay > clear and n < (bay - clear) / (bw + clear) - 1e-12:
                n += 1
            gap = (bay - n * bw) / (n + 1)
            for j in range(n):
                bal.append(base + st[k] + gap * (j + 1) + bw * (j + 0.5))
            bays += 1
        base += L
    return [base, bays, len(posts)] + posts + [len(bal)] + bal


def o_toprail(profile, s, h, follow):
    if not profile:
        return h
    if not follow or s <= profile[0][0]:
        return profile[0][1] + h
    for i in range(len(profile) - 1):
        if s <= profile[i + 1][0]:
            t = (s - profile[i][0]) / (profile[i + 1][0] - profile[i][0])
            return profile[i][1] + t * (profile[i + 1][1] - profile[i][1]) + h
    return profile[-1][1] + h


r14 = Row("D8-REVIT-SPLIT-0014", "extra::FamCensusTwentyThreeRampRailing", "PlanRailing and TopRailElevation (bim3)",
          "Railing on a ramp host (kernel bim3::PlanRailing and TopRailElevation, with the host given as its profile of horizontal distance against elevation): along a ramp's sloped run the railing length is the true "
          "length of the run, posts stand at both ends and at every vertex with equal bays no longer than the maximum post spacing (the fewest bays that satisfy it), each bay holds the fewest "
          "balusters of the given width that leave every clear gap within the limit, evenly spaced between the posts; the top rail of a railing that follows its host is the profile elevation at the station "
          "(linear between profile vertices, the first elevation before the start and the last one beyond the end) plus the rail height, and with the follow flag off it is the starting elevation plus the "
          "height, so a host profile with another slope gives the new elevations at the same stations; an empty or single-vertex path has no posts",
          "railings created on an existing ramp element, their automatic update when the ramp is edited in a model, ramp landings as separate elements, profile-based rail geometry and the reference application's own results",
          "D8-REVIT-SPLITB-8405", None, "PlanRailing, TopRailElevation")
ramp = [(0, 0), (12, 1)]
ramp2 = [(0, 0), (9.6, 0.8), (11.1, 0.8), (20.7, 1.6)]
steep = [(0, 0.5), (3, 2.0)]
rc = lambda lab, mp, bw, cl, path: (lab, flat(mp, bw, cl, len(path), path), o_rail(mp, bw, cl, path), 1e-9)
r14.add("one ramp run: the length is the true hypotenuse, equal bays no longer than the spacing and balusters in each bay (spacings 1.2, 1.5, 2 and 5, widths 0.02 and 0.04, clear limits 0.1 and 0.11)",
        "RunRailingPath", [rc("run 12 by 1, spacing 1.5", 1.5, 0.02, 0.1, [(0, 0), (12, 1)]), rc("run 12 by 1, spacing 1.2, width 0.04", 1.2, 0.04, 0.11, [(0, 0), (12, 1)]),
                           rc("run 3 by 1.5, spacing 2", 2.0, 0.02, 0.1, [(0.5, 0.5), (3.5, 2.0)]), rc("short run 0.9, spacing 5", 5.0, 0.02, 0.1, [(0, 0), (0.9, 0.1)]),
                           rc("run 10.5 by 0.7, spacing 1.5 (bays exactly 7)", 1.5, 0.03, 0.12, [(0, 0), (10.5, 0)]), rc("bay narrower than the clear limit", 5.0, 0.02, 0.5, [(0, 0), (0.45, 0)]),
                           rc("bay exactly at the clear limit", 5.0, 0.02, 0.5, [(0, 0), (0.5, 0)])])
r14.add("a ramp with a level landing (three runs, a post at each vertex shared by the neighbouring runs)",
        "RunRailingPath", [rc("ramp, landing, ramp", 1.5, 0.02, 0.1, ramp2), rc("two inclined runs of different slope", 1.2, 0.03, 0.1, [(0, 0), (6, 0.5), (11, 1.5)]), rc("ramp then landing, spacing 2.5", 2.5, 0.025, 0.12, [(0, 0), (8, 0.7), (10, 0.7)])])
r14.add("nothing to plan: an empty path or one vertex has length 0 and no posts; a spacing of 0 or below gives no posts (the length is still the path length); a zero-length segment adds none",
        "RunRailingPath", [rc("empty path", 1.5, 0.02, 0.1, []), rc("one vertex", 1.5, 0.02, 0.1, [(2, 3)]), rc("spacing 0", 0.0, 0.02, 0.1, [(0, 0), (4, 0)]), rc("spacing -1", -1.0, 0.02, 0.1, [(0, 0), (4, 0)]),
                           rc("zero-length second segment", 1.5, 0.02, 0.1, [(0, 0), (3, 0), (3, 0)])])
tp = []
for prof, nm in ((ramp, "ramp 1:12"), (ramp2, "ramp, landing, ramp"), (steep, "steep ramp starting at 0.5")):
    for s in (-1.0, 0.0, 0.5, prof[1][0], prof[-1][0] / 2 + 0.1, prof[-1][0], prof[-1][0] + 2.0):
        tp.append(("%s, station %g, height 1.0" % (nm, s), flat(1.0, 1, s, len(prof), prof), [o_toprail(prof, s, 1.0, True)], 1e-9))
r14.add("top rail following the host: stations before the start, at the start, inside runs, at vertices, in the middle of the profile and beyond its end (three profiles, rail height 1.0)", "RunTopRail", tp)
tl = [("level rail on " + nm + ", station %g" % s, flat(0.9, 0, s, len(prof), prof), [o_toprail(prof, s, 0.9, False)], 1e-9) for prof, nm in ((ramp, "ramp 1:12"), (steep, "steep ramp")) for s in (0.0, 1.5, 3.0)]
r14.add("a railing that does not follow its host stays at the starting elevation plus the height at every station", "RunTopRail", tl)
hc = []
for sl in (0.05, 0.0833333333, 0.125, -0.04):
    prof = [(0, 0.2), (10, 0.2 + 10 * sl)]
    for s in (2.5, 7.0):
        hc.append(("host slope %g, station %g" % (sl, s), flat(1.05, 1, s, 2, prof), [0.2 + s * sl + 1.05], 1e-9))
r14.add("editing the host's slope moves the rail with it: heights at the same stations for slopes 0.05, 1/12, 0.125 and a falling -0.04", "RunTopRail", hc)
r14.add("an empty host profile gives the rail height alone", "RunTopRail", [("empty profile", flat(1.1, 1, 3.0, 0), [1.1], 1e-12), ("empty profile, level", flat(1.1, 0, 3.0, 0), [1.1], 1e-12)])
rows.append(r14)


# ============================================================================================================================ emit
def ccase(c):
    lab, inp, want, tol = c
    return '    {"%s", {%s}, {%s}, %s},\n' % (lab.replace("\\", "\\\\").replace('"', '\\"'), ", ".join(lit(x) for x in inp), ", ".join(lit(x) for x in want), lit(tol))


def varname(r, cid):
    return "k_%s_%s" % (r.id.lower().replace("d8-", "").replace("-", "_"), cid)


def main():
    data = ["// GENERATED by tools/xo/family_harness/gen_censustwentythree.py - do not edit; regenerate with the script.\n",
            "// Expected values come from the independent Python oracles in that script (closed forms and the NURBS formulas, the standard maths module); nothing is taken from the code under test.\n",
            "#pragma once\n\n#include \"../fam_censustwentythree_support.h\"\n\nnamespace %s {\n\n" % NS]
    tests = ["// GENERATED by tools/xo/family_harness/gen_censustwentythree.py - do not edit; regenerate with the script.\n",
             "// One registered test per Register row; each runs only its own row's clauses from data/fam_censustwentythree_data.h through fam_censustwentythree_support.h.\n",
             "#include \"data/fam_censustwentythree_data.h\"\n#include \"fam_censustwentythree_support.h\"\n#include \"test_registry.h\"\n\n"]
    out_rows = []
    for r in rows:
        tname = r.test.split("::")[1]
        tests.append("D8_EXTRA_TEST(%s) {\n" % tname)
        ncases = 0
        clauses = []
        for cid, text, runner, cases in r.clauses:
            for c in cases:
                if c[2] == [] and not any(True for _ in [0]):
                    pass
            data.append("inline const std::vector<Case> %s = {\n" % varname(r, cid) + "".join(ccase(c) for c in cases) + "};\n\n")
            tests.append("  // clause: %s %s\n  %s::%s(\"%s\", \"%s\", %s::%s);\n" % (r.id, cid, NS, runner, r.id, cid, NS, varname(r, cid)))
            ncases += len(cases)
            clauses.append({"id": cid, "text": text})
        tests.append("}\n\n")
        out_rows.append({"id": r.id, "test": r.test, "op": r.notes_op, "statement": r.statement, "rest": r.rest, "clauses": clauses, "cases": ncases,
                         "corpus": "tables of %d cases in tools/xo/family_harness/gen_censustwentythree.py (independent oracle), grouped into %d clauses" % (ncases, len(clauses)),
                         "tolerance": {"class": "ABS", "threshold": "ABS 1e-8 on coordinates and knots (1e-9 on closed forms, 1e-11 on the near-degenerate offsets); counts, flags and refusals exact"},
                         "split_id": r.split_id,
                         "notes": "P2 census23 2026-12-30: residual SPLIT row rewritten into a measurable clause set and pinned by a table-driven family test (tests/extra/fam_censustwentythree_tests.cpp, data from tools/xo/family_harness/gen_censustwentythree.py) of the kernel function(s) %s; statement narrowed to what the table pins, the rest lives in open row %s." % (r.notes_op, r.split_id)})
    data.append("}  // namespace %s\n" % NS)
    with open(os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censustwentythree_data.h"), "w", newline="\n") as f:
        f.write("".join(data))
    with open(os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censustwentythree_tests.cpp"), "w", newline="\n") as f:
        f.write("".join(tests))
    with open(os.path.join(ROOT, "tools", "xo", "family_harness", "censustwentythree_rows.json"), "w", newline="\n") as f:
        json.dump(out_rows, f, indent=1)
        f.write("\n")
    print("rows %d, clauses %d, cases %d" % (len(rows), sum(len(r.clauses) for r in rows), sum(len(c[3]) for r in rows for c in r.clauses)))


if __name__ == "__main__":
    main()
