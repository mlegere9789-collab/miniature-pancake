#!/usr/bin/env python3
"""Oracle generator for the SPLITGEO batch (kernel-geometry residual rows).

Every expected number in dino8-kernel/tests/extra/data/sq28_splitgeo_data.h is computed here, outside the C++ under test, from
closed-form maths or from textbook algorithms written out again in plain python (Cox-de Boor basis, global interpolation,
Moebius map, Pappus, sphere/torus/box closed forms).  python 3.9, standard library only.

    python3 tools/xo/family_harness/gen_splitgeo.py            # (re)writes the data header
    python3 tools/xo/family_harness/gen_splitgeo.py --check    # fails when the committed header differs
"""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.normpath(os.path.join(HERE, "..", "..", "..", "dino8-kernel", "tests", "extra", "data", "sq28_splitgeo_data.h"))


def fmt(x):
    return repr(float(x))


def vec(v):
    return "{{" + ", ".join(fmt(c) for c in v) + "}}"


def arr(vs):
    return "{" + ", ".join(vec(v) for v in vs) + "}"


def darr(xs):
    return "{" + ", ".join(fmt(x) for x in xs) + "}"


# ------------------------------------------------------------------------------------------------------------------------------
# 1. global curve interpolation (Piegl & Tiller A9.1, written out again here): chord-length and square-root (centripetal) spacing
# ------------------------------------------------------------------------------------------------------------------------------
def dist(a, b):
    return math.sqrt(sum((x - y) ** 2 for x, y in zip(a, b)))


def data_params(pts, mode):
    t = [0.0]
    for i in range(1, len(pts)):
        d = dist(pts[i], pts[i - 1])
        t.append(t[-1] + (math.sqrt(d) if mode == "centripetal" else d))
    return [x / t[-1] for x in t]


def averaged_knots(t, p):
    n = len(t) - 1
    u = [0.0] * (p + 1)
    for j in range(1, n - p + 1):
        u.append(sum(t[j:j + p]) / p)
    u += [1.0] * (p + 1)
    return u  # n + p + 2 entries


def find_span(n, p, x, u):
    if x >= u[n + 1]:
        return n
    lo, hi = p, n + 1
    mid = (lo + hi) // 2
    while x < u[mid] or x >= u[mid + 1]:
        if x < u[mid]:
            hi = mid
        else:
            lo = mid
        mid = (lo + hi) // 2
    return mid


def basis_funs(span, x, p, u):
    N = [0.0] * (p + 1)
    left = [0.0] * (p + 1)
    right = [0.0] * (p + 1)
    N[0] = 1.0
    for j in range(1, p + 1):
        left[j] = x - u[span + 1 - j]
        right[j] = u[span + j] - x
        saved = 0.0
        for r in range(j):
            temp = N[r] / (right[r + 1] + left[j - r])
            N[r] = saved + right[r + 1] * temp
            saved = left[j - r] * temp
        N[j] = saved
    return N


def solve(A, B):
    n = len(A)
    M = [row[:] + b[:] for row, b in zip(A, B)]
    for c in range(n):
        piv = max(range(c, n), key=lambda r: abs(M[r][c]))
        M[c], M[piv] = M[piv], M[c]
        for r in range(n):
            if r != c:
                f = M[r][c] / M[c][c]
                M[r] = [a - f * b for a, b in zip(M[r], M[c])]
    return [[x / M[i][i] for x in M[i][n:]] for i in range(n)]


def interpolate(pts, p, mode):
    n = len(pts) - 1
    t = data_params(pts, mode)
    u = averaged_knots(t, p)
    A = []
    for k in range(n + 1):
        span = find_span(n, p, t[k], u)
        N = basis_funs(span, t[k], p, u)
        row = [0.0] * (n + 1)
        for j in range(p + 1):
            row[span - p + j] = N[j]
        A.append(row)
    cps = solve(A, [list(q) for q in pts])
    return t, u, cps


def curve_point(cps, p, u, x):
    n = len(cps) - 1
    span = find_span(n, p, x, u)
    N = basis_funs(span, x, p, u)
    return [sum(N[j] * cps[span - p + j][d] for j in range(p + 1)) for d in range(3)]


INTERP_CASES = [
    # name, degree, mode, points
    ("cubic_chord_planar", 3, "chord", [(0, 0, 0), (2, 1, 0), (3, 3, 0), (5, 3.5, 0), (6, 1, 0), (8, 0, 0), (9, 2, 0)]),
    ("cubic_centripetal_planar", 3, "centripetal", [(0, 0, 0), (2, 1, 0), (3, 3, 0), (5, 3.5, 0), (6, 1, 0), (8, 0, 0), (9, 2, 0)]),
    ("cubic_chord_uneven_space", 3, "chord", [(0, 0, 0), (0.2, 0.1, 0), (0.5, 0.0, 0.3), (5, 2, 1), (5.4, 2.2, 1.5), (9, -1, 2), (12, 0, 0)]),
    ("cubic_centripetal_uneven_space", 3, "centripetal", [(0, 0, 0), (0.2, 0.1, 0), (0.5, 0.0, 0.3), (5, 2, 1), (5.4, 2.2, 1.5), (9, -1, 2), (12, 0, 0)]),
    ("quadratic_chord", 2, "chord", [(0, 0, 0), (1, 2, 0), (4, 3, 1), (6, 0, 2), (7, -2, 0)]),
    ("quadratic_centripetal", 2, "centripetal", [(0, 0, 0), (1, 2, 0), (4, 3, 1), (6, 0, 2), (7, -2, 0)]),
    ("quartic_chord", 4, "chord", [(0, 0, 0), (1, 1, 0), (2, 3, 1), (4, 4, 1), (5, 2, 0), (7, 1, 2), (8, 3, 3)]),
    ("quintic_centripetal", 5, "centripetal", [(0, 0, 0), (1, 1, 0), (2, 3, 1), (4, 4, 1), (5, 2, 0), (7, 1, 2), (8, 3, 3), (9, 5, 1)]),
    ("linear_chord_is_polyline", 1, "chord", [(0, 0, 0), (3, 0, 0), (3, 4, 0), (6, 4, 0), (6, 4, 5)]),
    ("cubic_four_points_chord", 3, "chord", [(0, 0, 0), (1, 3, 0), (4, 3, 0), (5, 0, 2)]),
]


PIVOT_CASES = [
    # found by a deterministic search (random.Random(11)): sets whose collocation matrix makes the banded elimination swap rows
    ("pivot_quintic_chord_clustered", 5, "chord", [(5, 0.05, 1.17), (5.02, 1.82, 0.95), (5.52, 1.76, 0.19), (8.52, -2.15, 1.08), (8.53, 0.57, 0.79), (13.53, 0.92, 1.23), (13.55, 0.74, 1.66), (13.56, -2.64, 0.38), (13.58, 0.6, 1.56), (16.58, -0.36, 1.68)]),
    ("pivot_quartic_chord_clustered", 4, "chord", [(0.01, 0.97, 0.91), (3.01, -0.56, 1.1), (3.02, 1.25, 0.63), (3.04, 0.08, 0.06), (3.54, 1.6, 0.8), (6.54, -0.68, 1.92), (6.55, -1.72, 1.85), (6.56, -0.18, 1.96), (11.56, -0.48, 1.13)]),
    ("pivot_quartic_centripetal_clustered", 4, "centripetal", [(0.01, -1.13, 0.03), (5.01, 1.55, 0.24), (5.03, 1.24, 0.02), (10.03, 1.78, 0.36), (10.53, -1.87, 1.02), (10.55, -0.48, 0.77), (15.55, -0.48, 0.43), (18.55, 2.19, 1.95)]),
]


def emit_interp():
    out = []
    out.append("const InterpCase kInterpCases[] = {")
    for name, p, mode, pts in INTERP_CASES + PIVOT_CASES:
        if not name.startswith("pivot"):
            pts = [(x + 3.0, y - 2.0, z + 5.0) for (x, y, z) in pts]  # the first point is not the origin
        t, u, cps = interpolate(pts, p, mode)
        samples = [i / 40.0 for i in range(41)]
        sp = [curve_point(cps, p, u, s) for s in samples]
        out.append("  {\"%s\", %d, %s, %s,\n   %s,\n   %s,\n   %s,\n   %s,\n   %s}," % (
            name, p, "true" if mode == "centripetal" else "false", arr(pts), darr(t), darr(u), arr(cps), darr(samples), arr(sp)))
    out.append("};")
    return "\n".join(out)


# ------------------------------------------------------------------------------------------------------------------------------
# 2. copy along a path: equal-arc-length stations, rigid frame maps (tangent, up x tangent, ...)
# ------------------------------------------------------------------------------------------------------------------------------
def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def unit(a):
    n = math.sqrt(sum(x * x for x in a))
    return tuple(x / n for x in a)


def sub(a, b):
    return tuple(x - y for x, y in zip(a, b))


def add(a, b):
    return tuple(x + y for x, y in zip(a, b))


def mat_vec(M, v):
    return tuple(sum(M[r][c] * v[c] for c in range(3)) for r in range(3))


def frame(tangent, up=(0.0, 0.0, 1.0)):
    n = cross(up, tangent)
    if math.sqrt(sum(x * x for x in n)) < 1e-12:
        n = cross((0.0, 0.0, 1.0), tangent)
        if math.sqrt(sum(x * x for x in n)) < 1e-12:
            n = cross((0.0, 1.0, 0.0), tangent)
    n = unit(n)
    b = unit(cross(tangent, n))
    return tangent, n, b


def rotation_between(f0, fi):
    # the frame axes are rows of f; R = Fi F0^T maps the start frame onto this frame
    return [[sum(fi[k][r] * f0[k][c] for k in range(3)) for c in range(3)] for r in range(3)]


BOX = [(2.0, 1.0, 0.0), (3.0, 1.0, 0.0), (3.0, 2.0, 0.0), (2.0, 2.0, 0.0), (2.0, 1.0, 1.0), (3.0, 1.0, 1.0), (3.0, 2.0, 1.0), (2.0, 2.0, 1.0)]


def station_data(path_pos, path_tan, total, count, orient, up=(0.0, 0.0, 1.0)):
    stations = [total * k / (count - 1) for k in range(count)]
    o0 = path_pos(stations[0])
    f0 = frame(path_tan(stations[0]), up)
    copies = []
    frames = []
    for k, s in enumerate(stations):
        oi = path_pos(s)
        fk = frame(path_tan(s), up)
        frames += [oi, fk[0], fk[1], fk[2]]
        if k == 0:
            copies.append([tuple(v) for v in BOX])
        elif orient:
            fi = fk
            R = rotation_between(f0, fi)
            copies.append([add(oi, mat_vec(R, sub(v, o0))) for v in BOX])
        else:
            copies.append([add(v, sub(oi, o0)) for v in BOX])
    return stations, copies, frames


def polyline_fns(pts):
    seg = [dist(pts[i], pts[i + 1]) for i in range(len(pts) - 1)]
    cum = [0.0]
    for d in seg:
        cum.append(cum[-1] + d)

    def locate(s):
        for i in range(len(seg)):
            if s <= cum[i + 1] + 1e-15:
                return i, (s - cum[i]) / seg[i]
        return len(seg) - 1, 1.0

    def pos(s):
        i, f = locate(s)
        return tuple(pts[i][d] + f * (pts[i + 1][d] - pts[i][d]) for d in range(3))

    def tan(s):
        i, f = locate(s)
        return unit(sub(pts[i + 1], pts[i]))
    return pos, tan, cum[-1], cum


def arc_fns(r, a0, a1):
    total = r * (a1 - a0)

    def pos(s):
        a = a0 + s / r
        return (r * math.cos(a), r * math.sin(a), 0.0)

    def tan(s):
        a = a0 + s / r
        return (-math.sin(a), math.cos(a), 0.0)
    return pos, tan, total


UP = (0.0, 0.0, 1.0)


def emit_copyalong():
    cases = []
    poly_a = [(0, 0, 0), (7, 0, 0), (7, 5, 0), (7, 5, 6)]  # an L in the plane, then straight up: segments of length 7, 5, 6
    pos, tan, total, cum = polyline_fns(poly_a)
    cases.append(("polyline_oriented_6", 0, poly_a, 0.0, 0.0, 0.0, 6, True, total, cum, pos, tan, UP))
    cases.append(("polyline_translated_6", 0, poly_a, 0.0, 0.0, 0.0, 6, False, total, cum, pos, tan, UP))
    line3 = [(2, 1, 0), (8, 9, 0)]
    pos, tan, total, cum = polyline_fns(line3)
    cases.append(("line_oriented_5_is_translation", 0, line3, 0.0, 0.0, 0.0, 5, True, total, cum, pos, tan, UP))
    vert = [(0, 0, 0), (0, 0, 9)]
    pos, tan, total, cum = polyline_fns(vert)
    cases.append(("vertical_path_oriented_4", 0, vert, 0.0, 0.0, 0.0, 4, True, total, cum, pos, tan, UP))
    ybend = [(0, 0, 0), (0, 8, 0), (0, 8, 9)]  # first leg along y = the chosen up direction, second leg along z
    pos, tan, total, cum = polyline_fns(ybend)
    cases.append(("custom_up_along_y_then_z", 0, ybend, 0.0, 0.0, 0.0, 5, True, total, cum, pos, tan, (0.0, 1.0, 0.0)))
    sloped = [(0, 0, 0), (3, 0, 4)]  # default up (world z), tangent tilted off it: z cross tangent has length 0.6 and must be normalised
    pos, tan, total, cum = polyline_fns(sloped)
    cases.append(("sloped_path_default_up", 0, sloped, 0.0, 0.0, 0.0, 4, True, total, cum, pos, tan, UP))
    sloped2 = [(1, 2, 0), (1, 6, 3), (4, 6, 3)]
    pos, tan, total, cum = polyline_fns(sloped2)
    cases.append(("sloped_then_flat_default_up", 0, sloped2, 0.0, 0.0, 0.0, 5, True, total, cum, pos, tan, UP))
    slant = [(0, 0, 0), (0, 3, 4)]  # up chosen parallel to the slanted path: the fallback normal needs normalising
    pos, tan, total, cum = polyline_fns(slant)
    cases.append(("slanted_path_with_parallel_up", 0, slant, 0.0, 0.0, 0.0, 3, True, total, cum, pos, tan, (0.0, 0.6, 0.8)))
    for name, r, a0, a1, cnt, orient in [("arc_quarter_oriented_7", 5.0, 0.0, math.pi / 2, 7, True),
                                          ("arc_quarter_translated_7", 5.0, 0.0, math.pi / 2, 7, False),
                                          ("arc_three_quarter_oriented_4", 3.0, 0.0, 1.5 * math.pi, 4, True),
                                          ("arc_half_two_copies", 4.0, 0.0, math.pi, 2, True)]:
        pos, tan, total = arc_fns(r, a0, a1)
        cases.append((name, 1, [], r, a0, a1, cnt, orient, total, [], pos, tan, UP))
    out = ["const CopyAlongCase kCopyAlongCases[] = {"]
    for name, kind, pts, r, a0, a1, cnt, orient, total, cum, pos, tan, up in cases:
        stations, copies, frames = station_data(pos, tan, total, cnt, orient, up)
        if kind == 0:
            for s in stations[1:-1]:
                for c in cum[1:-1]:
                    assert abs(s - c) > 1e-3, (name, s, c)
        flat = [v for c in copies for v in c]
        out.append("  {\"%s\", %d, %s, %s, %s, %s, %d, %s, %s,\n   %s,\n   %s,\n   %s}," % (
            name, kind, arr(pts), fmt(r), fmt(a0), fmt(a1), cnt, "true" if orient else "false", fmt(total), arr(flat), vec(up), arr(frames)))
    out.append("};")
    return "\n".join(out)


# ------------------------------------------------------------------------------------------------------------------------------
# 3. surface Moebius reparameterisation and merging: flat patches and a rational quarter cylinder, closed forms
# ------------------------------------------------------------------------------------------------------------------------------
def moebius(k, s):
    return k * s / (1.0 + (k - 1.0) * s)


CYL_R, CYL_U0, CYL_U1, CYL_V0, CYL_V1 = 2.0, 0.5, 2.5, -1.0, 4.0
W45 = math.sqrt(0.5)


def cyl_point(s, t):
    """quarter cylinder of radius 2 about the z axis, s along the arc (rational quadratic Bezier, weights 1, sqrt(1/2), 1), t along the axis"""
    r = CYL_R
    b0, b1, b2 = (1 - s) ** 2, 2 * s * (1 - s) * W45, s * s
    den = (1 - s) ** 2 + 2 * s * (1 - s) * W45 + s * s
    x = (b0 * r + b1 * r + b2 * 0.0) / den
    y = (b0 * 0.0 + b1 * r + b2 * r) / den
    return (x, y, CYL_V0 + (CYL_V1 - CYL_V0) * t)


def flat_point(kind, s, t):
    return (10.0 * s, 6.0 * t, 0.0)


def half_cyl_point(s, t):
    """half cylinder of radius 2 about z made of two quarter arcs (two spans), z from 0 to 5"""
    w = 2.0 * s
    idx = min(int(w), 1)
    loc = w - idx
    r = CYL_R
    quarters = [([(r, 0, 0), (r, r, 0), (0, r, 0)], [1, W45, 1]), ([(0, r, 0), (-r, r, 0), (-r, 0, 0)], [1, W45, 1])]
    ctrl, wt = quarters[idx]
    p = rational_bezier_point(ctrl, wt, loc)
    return (p[0], p[1], 5.0 * t)


REPARAM = [
    # name, surface kind (0 bilinear flat, 1 bicubic flat, 2 rational quarter cylinder), direction, shape factor
    ("flat_bilinear_u_k3", 0, 0, 3.0), ("flat_bilinear_v_k_quarter", 0, 1, 0.25), ("flat_bicubic_u_k7_5", 1, 0, 7.5),
    ("flat_bicubic_v_k2", 1, 1, 2.0), ("cylinder_u_k3", 2, 0, 3.0), ("cylinder_u_k0_4", 2, 0, 0.4), ("cylinder_v_k2_5", 2, 1, 2.5),
    ("flat_four_span_u_k3", 3, 0, 3.0), ("flat_four_span_u_k0_4", 3, 0, 0.4), ("half_cylinder_two_spans_u_k3", 4, 0, 3.0),
    ("half_cylinder_two_spans_u_k0_3", 4, 0, 0.3), ("flat_four_span_v_k2", 5, 1, 2.0),
]
SAMPLES_S = [0.0, 0.1, 0.25, 0.5, 0.75, 0.9, 1.0]
SAMPLES_T = [0.2, 0.8]


def emit_reparam():
    out = ["const ReparamCase kReparamCases[] = {"]
    for name, kind, d, k in REPARAM:
        pts = []
        for s in SAMPLES_S:
            for t in SAMPLES_T:
                ms = moebius(k, s)
                a, b = (ms, t) if d == 0 else (t, ms)
                pts.append(cyl_point(a, b) if kind == 2 else half_cyl_point(a, b) if kind == 4 else flat_point(kind, a, b))
        out.append("  {\"%s\", %d, %d, %s, %s,\n   %s}," % (name, kind, d, fmt(k), darr(SAMPLES_S), arr(pts)))
    out.append("};")
    return "\n".join(out)


JOINS = [("cylinder_u_split_37", 0, 0.37), ("cylinder_u_split_half", 0, 0.5), ("cylinder_u_split_81", 0, 0.81),
         ("cylinder_v_split_37", 1, 0.37), ("cylinder_v_split_half", 1, 0.5), ("cylinder_v_split_81", 1, 0.81)]
GRID9 = [i / 8.0 for i in range(9)]


def emit_joins():
    out = ["const JoinCase kJoinCases[] = {"]
    for name, d, f in JOINS:
        pts = [cyl_point(s, t) for s in GRID9 for t in GRID9]
        out.append("  {\"%s\", %d, %s,\n   %s}," % (name, d, fmt(f), arr(pts)))
    out.append("};")
    return "\n".join(out)


# ------------------------------------------------------------------------------------------------------------------------------
# 4. surface rebuild: tensor-product least squares with pinned ends on 64 x 64 uniform samples, clamped uniform knots (textbook A9.7)
# ------------------------------------------------------------------------------------------------------------------------------
def clamped_uniform_full(count, degree, t0, t1):
    spans = count - degree
    return [t0] * (degree + 1) + [t0 + (t1 - t0) * j / spans for j in range(1, spans)] + [t1] * (degree + 1)


def surf_eval(grid, nu, nv, du, dv, u, v, dom_u, dom_v):
    ku = clamped_uniform_full(nu, du, dom_u[0], dom_u[1])
    kv = clamped_uniform_full(nv, dv, dom_v[0], dom_v[1])
    su = find_span(nu - 1, du, u, ku)
    sv = find_span(nv - 1, dv, v, kv)
    Nu = basis_funs(su, u, du, ku)
    Nv = basis_funs(sv, v, dv, kv)
    p = [0.0, 0.0, 0.0]
    for i in range(du + 1):
        for j in range(dv + 1):
            g = grid[(su - du + i) * nv + (sv - dv + j)]
            w = Nu[i] * Nv[j]
            for d in range(3):
                p[d] += w * g[d]
    return p


def fit_row(data, params, knots, p, count):
    n = count - 1
    m = len(data) - 1
    out = [list(data[0])] + [[0.0, 0.0, 0.0] for _ in range(n - 1)] + [list(data[-1])]
    if n - 1 <= 0:
        return out
    interior = n - 1
    A = [[0.0] * interior for _ in range(interior)]
    R = [[0.0, 0.0, 0.0] for _ in range(interior)]
    for k in range(1, m):
        t = params[k]
        span = find_span(n, p, t, knots)
        N = basis_funs(span, t, p, knots)
        basis = [0.0] * (n + 1)
        for j in range(p + 1):
            basis[span - p + j] = N[j]
        r = [data[k][d] - basis[0] * data[0][d] - basis[n] * data[-1][d] for d in range(3)]
        for i in range(1, n):
            for j in range(1, n):
                A[i - 1][j - 1] += basis[i] * basis[j]
            for d in range(3):
                R[i - 1][d] += basis[i] * r[d]
    sol = solve(A, R)
    for i in range(1, n):
        out[i] = sol[i - 1]
    return out


def rebuild(grid, nu, nv, du, dv, cu, cv, pu, pv, dom_u, dom_v, ns=64):
    up = [dom_u[0] + (dom_u[1] - dom_u[0]) * i / (ns - 1.0) for i in range(ns)]
    vp = [dom_v[0] + (dom_v[1] - dom_v[0]) * j / (ns - 1.0) for j in range(ns)]
    ku = clamped_uniform_full(cu, pu, dom_u[0], dom_u[1])
    kv = clamped_uniform_full(cv, pv, dom_v[0], dom_v[1])
    temp = []
    for j in range(ns):
        row = [surf_eval(grid, nu, nv, du, dv, up[i], vp[j], dom_u, dom_v) for i in range(ns)]
        temp.append(fit_row(row, up, ku, pu, cu))
    net = [[None] * cv for _ in range(cu)]
    for i in range(cu):
        col = [temp[j][i] for j in range(ns)]
        fitted = fit_row(col, vp, kv, pv, cv)
        for j in range(cv):
            net[i][j] = fitted[j]
    flat = [net[i][j] for i in range(cu) for j in range(cv)]
    # sampled deviation exactly as the row's statement describes it: twice the fit density, half-step offset, plus the boundary
    def dev_at(u, v):
        a = surf_eval(grid, nu, nv, du, dv, u, v, dom_u, dom_v)
        b = surf_eval(flat, cu, cv, pu, pv, u, v, dom_u, dom_v)
        return dist(a, b)
    worst = 0.0
    mu = mv = 2 * ns
    for i in range(mu):
        u = dom_u[0] + (dom_u[1] - dom_u[0]) * (i + 0.5) / mu
        for j in range(mv):
            v = dom_v[0] + (dom_v[1] - dom_v[0]) * (j + 0.5) / mv
            worst = max(worst, dev_at(u, v))
    for i in range(mu + 1):
        u = dom_u[0] + (dom_u[1] - dom_u[0]) * i / mu
        worst = max(worst, dev_at(u, dom_v[0]), dev_at(u, dom_v[1]))
    for j in range(mv + 1):
        v = dom_v[0] + (dom_v[1] - dom_v[0]) * j / mv
        worst = max(worst, dev_at(dom_u[0], v), dev_at(dom_u[1], v))
    return flat, ku, kv, worst


def src_grid(name):
    if name == "lossy_7x7_to_5x6":
        return 7, 7, 3, 3, [(float(i), float(j), math.sin(0.8 * i) * math.cos(0.5 * j)) for i in range(7) for j in range(7)], (5, 6, 3, 2)
    if name == "exact_cubic_4x4_to_6x5":
        return 4, 4, 3, 3, [(i * 1.5, j * 0.5, (i / 3.0) ** 3 - 2 * (i / 3.0) * (j / 3.0) + (j / 3.0) ** 2) for i in range(4) for j in range(4)], (6, 5, 3, 3)
    if name == "lossy_5x4_deg23_to_3x3_quadratic":
        return 5, 4, 2, 3, [(i * 2.0, j * 1.0, math.cos(1.1 * i) + 0.3 * j * j - 0.4 * i * j) for i in range(5) for j in range(4)], (3, 3, 2, 2)
    if name == "lossy_6x6_to_4x4_cubic":
        return 6, 6, 3, 3, [(i * 1.0, j * 1.0, 0.5 * math.sin(1.3 * i) + 0.5 * math.cos(1.7 * j) + 0.1 * i * j) for i in range(6) for j in range(6)], (4, 4, 3, 3)
    if name == "lossy_6x6_to_2x2_bilinear":
        return 6, 6, 3, 3, [(i * 1.0, j * 1.0, 0.5 * math.sin(1.3 * i) + 0.5 * math.cos(1.7 * j) + 0.1 * i * j) for i in range(6) for j in range(6)], (2, 2, 1, 1)
    raise KeyError(name)


REBUILD_NAMES = ["lossy_7x7_to_5x6", "exact_cubic_4x4_to_6x5", "lossy_5x4_deg23_to_3x3_quadratic", "lossy_6x6_to_4x4_cubic", "lossy_6x6_to_2x2_bilinear"]


def emit_rebuild():
    out = ["const RebuildCase kRebuildCases[] = {"]
    for name in REBUILD_NAMES:
        nu, nv, du, dv, grid, (cu, cv, pu, pv) = src_grid(name)
        dom_u = (1.5, 1.5 + 0.75 * (nu - du))  # the source domain is moved and scaled, so no knot of it is 0 or an integer
        dom_v = (-2.0, -2.0 + 1.25 * (nv - dv))
        net, ku, kv, dev = rebuild(grid, nu, nv, du, dv, cu, cv, pu, pv, dom_u, dom_v)
        out.append("  {\"%s\", %d, %d, %d, %d, %s, %s, %s, %s, %s,\n   %d, %d, %d, %d,\n   %s,\n   %s,\n   %s, %s}," % (
            name, nu, nv, du, dv, fmt(dom_u[0]), fmt(dom_u[1]), fmt(dom_v[0]), fmt(dom_v[1]), arr(grid), cu, cv, pu, pv, arr(net), fmt(dev), darr(ku), darr(kv)))
    out.append("};")
    return "\n".join(out)


# ------------------------------------------------------------------------------------------------------------------------------
# 5. splitting curves at two parameters: closed-form lengths (quadrature written out here)
# ------------------------------------------------------------------------------------------------------------------------------
GL5_X = [0.0, -0.5384693101056831, 0.5384693101056831, -0.9061798459386640, 0.9061798459386640]
GL5_W = [0.5688888888888889, 0.4786286704993665, 0.4786286704993665, 0.2369268850561891, 0.2369268850561891]


def rational_bezier_point(ctrl, w, t):
    n = len(ctrl) - 1
    num = [0.0, 0.0, 0.0]
    den = 0.0
    for i, (c, wi) in enumerate(zip(ctrl, w)):
        b = math.comb(n, i) * t ** i * (1 - t) ** (n - i) * wi
        den += b
        for d in range(3):
            num[d] += b * c[d]
    return [x / den for x in num]


def poly_point(ctrl, idx):
    """degree 1 curve with index parameter idx in [0, n-1]"""
    i = min(int(math.floor(idx)), len(ctrl) - 2)
    f = idx - i
    return [ctrl[i][d] + f * (ctrl[i + 1][d] - ctrl[i][d]) for d in range(3)]


def curve_len(pt, a, b, pieces=400):
    total = 0.0
    h = (b - a) / pieces
    # sub-interval boundaries are placed on integers too, so a polyline corner never falls inside a Gauss panel
    cuts = sorted(set([a, b] + [float(i) for i in range(int(math.ceil(a)), int(math.floor(b)) + 1) if a < i < b]))
    for lo, hi in zip(cuts, cuts[1:]):
        m = max(1, int(round(pieces * (hi - lo) / (b - a))))
        hh = (hi - lo) / m
        for q in range(m):
            c = lo + (q + 0.5) * hh
            for x, w in zip(GL5_X, GL5_W):
                t = c + 0.5 * hh * x
                e = 1e-6
                p0, p1 = pt(max(lo, t - e)), pt(min(hi, t + e))
                tt = min(hi, t + e) - max(lo, t - e)
                total += 0.5 * hh * w * dist(p0, p1) / tt
    return total


SPLIT_CASES = [
    # name, kind (0 rational Bezier, 1 polyline with index parameter), control points, weights, fraction a, fraction b
    ("line", 0, [(1, 2, 3), (7, 10, 3)], [1, 1], 0.3, 0.8),
    ("cubic_bezier", 0, [(0, 0, 0), (2, 5, 0), (6, 5, 3), (8, 0, 1)], [1, 1, 1, 1], 0.25, 0.7),
    ("quartic_bezier", 0, [(0, 0, 0), (1, 4, 1), (3, -2, 2), (5, 3, 0), (6, 0, 0)], [1, 1, 1, 1, 1], 0.4, 0.9),
    ("rational_conic", 0, [(0, 0, 0), (2, 3, 0), (4, 0, 0)], [1, 2, 1], 0.2, 0.55),
    ("polyline_cut_inside_segments", 1, [(0, 0, 0), (4, 0, 0), (4, 3, 0), (10, 3, 0)], [], 0.2, 0.9),
    ("polyline_cut_across_corners", 1, [(0, 0, 0), (4, 0, 0), (4, 3, 0), (10, 3, 0), (10, 3, 8)], [], 0.3, 0.8),
]


def emit_splits():
    out = ["const SplitCase kSplitCases[] = {"]
    for name, kind, ctrl, w, fa, fb in SPLIT_CASES:
        if kind == 0:
            pt = lambda t, ctrl=ctrl, w=w: rational_bezier_point(ctrl, w, t)
            lo, hi = 0.0, 1.0
        else:
            pt = lambda t, ctrl=ctrl: poly_point(ctrl, t)
            lo, hi = 0.0, float(len(ctrl) - 1)
        a = lo + fa * (hi - lo)
        b = lo + fb * (hi - lo)
        L = [curve_len(pt, lo, a), curve_len(pt, a, b), curve_len(pt, b, hi)]
        qs = [0.0, 0.25, 0.5, 0.75, 1.0]
        bounds = [(lo, a), (a, b), (b, hi)]
        piece_pts = [pt(x0 + q * (x1 - x0)) for (x0, x1) in bounds for q in qs]
        out.append("  {\"%s\", %d, %s, %s, %s, %s,\n   %s, %s,\n   %s}," % (
            name, kind, arr(ctrl), darr(w), fmt(fa), fmt(fb), darr(L), darr(qs), arr(piece_pts)))
    out.append("};")
    return "\n".join(out)


# ------------------------------------------------------------------------------------------------------------------------------
# 6. volumes (and areas of the cap-free surfaces) of the basic solids: closed forms
# ------------------------------------------------------------------------------------------------------------------------------
PI = math.pi
SOLIDS = [
    # name, kind, params (centre / base 3 numbers, axis 3 numbers, then up to three sizes), volume, area (or -1 when not claimed)
    ("sphere_r2", 0, (0, 0, 0), (0, 0, 1), (2.0, 0, 0), 4.0 / 3 * PI * 8, 4 * PI * 4),
    ("sphere_welded_r1_5_off_origin", 1, (1, -2, 3), (0, 0, 1), (1.5, 0, 0), 4.0 / 3 * PI * 1.5 ** 3, 4 * PI * 1.5 ** 2),
    ("sphere_tiny_r0_25", 0, (0, 0, 0), (0, 0, 1), (0.25, 0, 0), 4.0 / 3 * PI * 0.25 ** 3, 4 * PI * 0.25 ** 2),
    ("torus_R5_r1", 2, (0, 0, 0), (0, 0, 1), (5.0, 1.0, 0), 2 * PI * PI * 5.0 * 1.0 ** 2, 4 * PI * PI * 5.0 * 1.0),
    ("torus_welded_R3_r0_5_tilted", 3, (2, 1, -1), (1, 2, 2), (3.0, 0.5, 0), 2 * PI * PI * 3.0 * 0.25, 4 * PI * PI * 3.0 * 0.5),
    ("cylinder_welded_r2_h5", 4, (0, 0, 0), (0, 0, 1), (2.0, 5.0, 0), PI * 4 * 5, -1),
    ("cylinder_welded_tilted_r1_h7", 4, (1, 2, 3), (1, 2, 2), (1.0, 7.0, 0), PI * 1 * 7, -1),
    ("cone_frustum_welded_3_to_1_h4", 5, (0, 0, 0), (0, 0, 1), (3.0, 1.0, 4.0), PI * 4.0 / 3 * (9 + 3 + 1), -1),
    ("cone_frustum_welded_1_to_2_h3_tilted", 5, (-1, 0, 2), (2, -1, 1), (1.0, 2.0, 3.0), PI * 3.0 / 3 * (1 + 2 + 4), -1),
    ("box_2x3x4", 6, (0, 0, 0), (0, 0, 1), (2.0, 3.0, 4.0), 24.0, 2 * (6 + 8 + 12)),
    ("box_welded_offset", 7, (-1, 2, 0.5), (0, 0, 1), (1.5, 2.5, 0.25), 1.5 * 2.5 * 0.25, 2 * (1.5 * 2.5 + 1.5 * 0.25 + 2.5 * 0.25)),
]


def emit_solids():
    out = ["const SolidCase kSolidCases[] = {"]
    for name, kind, c, ax, sz, vol, area in SOLIDS:
        out.append("  {\"%s\", %d, %s, %s, %s, %s, %s}," % (name, kind, vec(c), vec(ax), vec(sz), fmt(vol), fmt(area)))
    out.append("};")
    return "\n".join(out)


STRUCTS = """
struct ReparamCase {
  const char* name;
  int kind;  // 0 bilinear flat patch 10 x 6, 1 bicubic flat patch 10 x 6, 2 rational quarter cylinder (radius 2, axis z from -1 to 4)
  int direction;
  double k;
  std::vector<double> s;           // normalised parameters along `direction`
  std::vector<V3> points;          // expected points, s-major, two cross-direction samples (0.2, 0.8) each
};

struct JoinCase {
  const char* name;
  int direction;
  double fraction;
  std::vector<V3> points;  // 9 x 9 grid of normalised (s, t) of the cylinder, s-major
};

struct RebuildCase {
  const char* name;
  int nu, nv, du, dv;
  double u0, u1, v0, v1;  // the source domain
  std::vector<V3> grid;
  int cu, cv, pu, pv;
  std::vector<V3> net;  // expected control points, u-major
  double deviation;     // expected sampled deviation
  std::vector<double> knots_u, knots_v;  // full clamped uniform vectors
};

struct SplitCase {
  const char* name;
  int kind;  // 0 rational Bezier (weights listed), 1 degree 1 polyline (index parameter)
  std::vector<V3> ctrl;
  std::vector<double> w;
  double fa, fb;
  std::vector<double> lengths;  // head, middle, tail
  std::vector<double> q;
  std::vector<V3> piece_points;  // 3 pieces x 5 normalised positions
};

struct SolidCase {
  const char* name;
  int kind;  // 0 Sphere, 1 SphereWelded, 2 Torus, 3 TorusWelded, 4 CylinderWelded, 5 ConeWelded, 6 Box, 7 BoxWelded
  V3 origin, axis, size;
  double volume, area;  // area -1: not claimed
};
"""


SECTIONS = [lambda: STRUCTS, emit_reparam, emit_joins, emit_rebuild, emit_splits, emit_solids]


def build():
    parts = []
    parts.append("// GENERATED by tools/xo/family_harness/gen_splitgeo.py - do not edit; regenerate with the script.\n"
                 "// Every number here is computed outside the C++ under test (closed-form maths, textbook algorithms written out in python).\n"
                 "#pragma once\n\n#include <vector>\n\nnamespace sq28geo {\n\nstruct V3 { double v[3]; };\n")
    parts.append("struct InterpCase {\n  const char* name;\n  int degree;\n  bool centripetal;\n  std::vector<V3> points;\n  std::vector<double> data_params;\n"
                 "  std::vector<double> knots;  // full clamped vector, n + degree + 2 values\n  std::vector<V3> control_points;\n  std::vector<double> sample_t;\n  std::vector<V3> sample_points;\n};\n")
    parts.append(emit_interp())
    parts.append("\nstruct CopyAlongCase {\n  const char* name;\n  int kind;  // 0 polyline through `points`, 1 circular arc about the origin\n  std::vector<V3> points;\n  double radius, a0, a1;\n"
                 "  int count;\n  bool orient;\n  double total_length;\n  std::vector<V3> corners;  // count * 8 expected box corners, copy after copy\n  V3 up;\n  std::vector<V3> frames;  // per station: origin, tangent, normal, binormal\n};\n")
    parts.append(emit_copyalong())
    for fn in SECTIONS:
        parts.append(fn())
    parts.append("\n}  // namespace sq28geo\n")
    return "\n".join(parts)


def main():
    text = build()
    if "--check" in sys.argv:
        old = open(OUT).read() if os.path.exists(OUT) else ""
        if old != text:
            print("data header differs from the generator output")
            return 1
        print("data header is current")
        return 0
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    open(OUT, "w").write(text)
    print("wrote", OUT, len(text), "bytes")
    return 0


if __name__ == "__main__":
    sys.exit(main())
