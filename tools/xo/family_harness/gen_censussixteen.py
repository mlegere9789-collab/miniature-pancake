#!/usr/bin/env python3
"""Generator of the censussixteen family (Revit and Archicad bim-arch census rows: stairs, railings, roofs, curtain grids, layered ceilings, low-ceiling zones).

Writes dino8-kernel/tests/extra/data/fam_censussixteen_data.h, dino8-kernel/tests/extra/fam_censussixteen_tests.cpp and tools/xo/family_harness/censussixteen_rows.json.
The expected values come from the independent oracles below (closed forms written from the geometry, nothing calls the C++ under test). Standard library only.
Run from the repository root:  python3 tools/xo/family_harness/gen_censussixteen.py
"""
import json
import math
import os

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
NS = "fam_censussixteen"
E = 1e-9


def lit(v):
    return "%r" % float(v)


# ----------------------------------------------------------------------------------------------------------------------------- oracles
def o_check(i):
    """stair rule flags: in = riser, tread, width, max_riser, min_riser, min_tread, min_width, blondel_min, blondel_max"""
    r, t, w, mx, mn, mt, mw, bmin, bmax = i
    ok_r = not (r > mx + E or r < mn - E)
    ok_t = t >= mt - E
    ok_w = w >= mw - E
    b = 2.0 * r + t
    ok_b = not (b < bmin - E or b > bmax + E)
    nviol = int(r > mx + E) + int(r < mn - E) + int(not ok_t) + int(not ok_w) + int(not ok_b)
    return [float(ok_r), float(ok_t), float(ok_w), float(ok_b), float(ok_r and ok_t and ok_w and ok_b), b, float(nviol)]


def o_options(i):
    """in = field(0 risers,1 riser,2 tread,3 run), rise, min_riser, max_riser, min_tread, bmin, bmax, preferred, reference"""
    f, rise, mn, mx, mt, bmin, bmax, pref, ref = i
    out = []
    if not (rise > 0) or not (mn > 0):
        return []
    centre = 0.5 * (bmin + bmax)
    for n in range(1, int(math.floor(rise / mn + E)) + 1):
        riser = rise / n
        if riser > mx + E or riser < mn - E:
            continue
        fits = lambda t: t >= mt - E and bmin - E <= 2.0 * riser + t <= bmax + E
        tread = max(centre - 2.0 * riser, mt)
        if pref > 0 and fits(pref):
            tread = pref
        if not fits(tread):
            continue
        out.append((n, riser, tread, (n - 1) * tread))
    out.sort(key=(lambda o: (abs(o[0] - ref), o[0])) if ref > 0 else (lambda o: o[0]))
    return [float(o[int(f)]) for o in out]


def o_sector(i):
    deg, n, rin, rout, rw = i
    if n <= 0:
        return [0.0] * 5
    th = deg * math.pi / 180.0 / n
    return [th, 0.5 * th * (rout * rout - rin * rin), rin * th, rw * th, rout * th]


def o_posts(i):
    L, m = i
    if L <= 0 or m <= 0:
        return []
    bays = max(1, int(math.ceil(L / m - 1e-9)))
    return [L * k / bays for k in range(bays + 1)]


def o_baluster(i):
    bay, bw, cl = i
    n = 0 if bay <= cl else int(math.ceil((bay - cl) / (bw + cl) - 1e-12))
    return [float(n), (bay - n * bw) / (n + 1)]


def o_plan(i):
    mp, bw, cl = i[0:3]
    pts = [(i[k], i[k + 1]) for k in range(3, len(i), 2)]
    posts, bal, bays, base = [], [], 0, 0.0
    for s in range(len(pts) - 1):
        ln = math.hypot(pts[s + 1][0] - pts[s][0], pts[s + 1][1] - pts[s][1])
        ps = o_posts([ln, mp])
        for k, p in enumerate(ps):
            if s > 0 and k == 0:
                continue
            posts.append(base + p)
        for k in range(len(ps) - 1):
            bay = ps[k + 1] - ps[k]
            n, gap = o_baluster([bay, bw, cl])
            for j in range(int(n)):
                bal.append(base + ps[k] + gap * (j + 1) + bw * (j + 0.5))
            bays += 1
        base += ln
    return [base, float(bays), float(len(posts))] + posts + bal


def profile(landing, z0, fl):
    s, z = 0.0, z0
    p = [(s, z)]
    for k, (n, ri, tr) in enumerate(fl):
        s += (n - 1) * tr
        z += n * ri
        p.append((s, z))
        if k + 1 < len(fl) and landing > 0:
            s += landing
            p.append((s, z))
    return p


def flights_of(a):
    return [(int(a[k]), a[k + 1], a[k + 2]) for k in range(0, len(a), 3)]


def o_profile(i):
    p = profile(i[0], i[1], flights_of(i[2:]))
    return [v for pt in p for v in pt]


def o_toprail(i):
    landing, z0, height, follow, s = i[0:5]
    if landing == -99.0:
        return [height]
    p = profile(landing, z0, flights_of(i[5:]))
    if not follow:
        return [p[0][1] + height]
    if s <= p[0][0]:
        return [p[0][1] + height]
    for k in range(len(p) - 1):
        if s <= p[k + 1][0] + 1e-12:
            ds = p[k + 1][0] - p[k][0]
            t = 0.0 if ds < 1e-12 else (s - p[k][0]) / ds
            return [p[k][1] + t * (p[k + 1][1] - p[k][1]) + height]
    return [p[-1][1] + height]


def o_roof(i):
    w, L, ov, sl = i[0:4]
    ed = [int(x) for x in i[4:8]]
    if w <= 0 or L <= 0 or ov < 0:
        return []
    plan = (w + 2 * ov) * (L + 2 * ov)
    area = plan * math.sqrt(1 + sl * sl)
    drop = sl * ov
    ns = sum(ed)
    if ns == 4:
        a, b = min(w, L), max(w, L)
        return [4.0, 1.0, sl * a / 2.0, b - a, drop, area, (sl * a / 2.0) * a * (3.0 * b - a) / 6.0]
    gx = ed[0] and ed[2] and not ed[1] and not ed[3]
    gy = ed[1] and ed[3] and not ed[0] and not ed[2]
    if gx or gy:
        span, along = (w, L) if gx else (L, w)
        h = sl * span / 2.0
        return [2.0, 3.0 if gx else 4.0, h, along + 2 * ov, drop, area, 0.5 * span * h * along]
    if ns == 3:
        ge = [k for k in range(4) if not ed[k]][0]
        ridge_x = ge in (1, 3)
        span, along = (w, L) if ridge_x else (L, w)
        if along < span / 2.0:
            return []
        h = sl * span / 2.0
        return [3.0, 2.0, h, along - span / 2.0 + ov, drop, area, 0.5 * span * h * along - span * span * h / 12.0]
    return []


def o_plane(i):
    ax, ay, bx, by, z, kind, p1, p2, left, qx, qy = i
    if kind == 0:
        rad = p1 * math.pi / 180.0
    elif kind == 1:
        rad = math.atan(p1 / 100.0)
    elif kind == 2:
        if not p2 > 0:
            return []
        rad = math.atan2(p1, p2)
    else:
        if not p2 > 0:
            return []
        rad = math.atan2(p1, p2)
    if not abs(rad) < 0.5 * math.pi - 1e-12:
        return []
    dx, dy = bx - ax, by - ay
    ln = math.hypot(dx, dy)
    if not ln > 0:
        return []
    t = math.tan(rad)
    ux, uy = (-dy / ln, dx / ln) if left else (dy / ln, -dx / ln)
    k = 1.0 / math.sqrt(1 + t * t)
    return [rad * 180.0 / math.pi, 100.0 * t, z + t * ((qx - ax) * ux + (qy - ay) * uy), -t * ux * k, -t * uy * k, k]


def area(poly):
    s = 0.0
    for a in range(len(poly)):
        b = (a + 1) % len(poly)
        s += poly[a][0] * poly[b][1] - poly[b][0] * poly[a][1]
    return abs(0.5 * s)


def clip(poly, a, b, c):
    """part of poly with a x + b y + c >= 0 (own implementation of the half plane cut)"""
    out = []
    for k in range(len(poly)):
        p, q = poly[k], poly[(k + 1) % len(poly)]
        fp, fq = a * p[0] + b * p[1] + c, a * q[0] + b * q[1] + c
        if fp >= 0:
            out.append(p)
        if (fp >= 0) != (fq >= 0):
            t = fp / (fp - fq)
            out.append((p[0] + t * (q[0] - p[0]), p[1] + t * (q[1] - p[1])))
    return out


def o_lowceil(i):
    h0, gx, gy, l1, p1, two, l2, p2 = i[0:8]
    poly = [(i[k], i[k + 1]) for k in range(8, len(i), 2)]
    if two and l2 > l1:
        l1, l2, p1, p2 = l2, l1, p2, p1
    full = area(poly)
    b1 = area(clip(poly, -gx, -gy, l1 - h0)) if len(clip(poly, -gx, -gy, l1 - h0)) >= 3 else 0.0
    b2 = 0.0
    if two:
        c2 = clip(poly, -gx, -gy, l2 - h0)
        b2 = area(c2) if len(c2) >= 3 else 0.0
    counted = full - p1 * (b1 - b2) - (p2 * b2 if two else 0.0)
    return [full, b1, b2, counted]


def snap(q):
    r = float(round(q)) if abs(q - math.floor(q) - 0.5) > 1e-12 else q
    return r if abs(q - r) <= 1e-9 * max(1.0, abs(q)) else q


def grid_out(L, h, bases, angle):
    lean = h * math.tan(angle * math.pi / 180.0)
    panels, prev = [], 0.0
    for p in bases:
        panels.append(p - prev)
        prev = p
    panels.append(L - prev)
    return [float(len(bases))] + list(bases) + [p + lean for p in bases] + panels


def o_grid(i):
    L, h, rule, v, just, off, ang = i
    if not L > 0 or not h >= 0 or not -90 < ang < 90:
        return []
    bases = []
    if rule == 2:
        if not (v >= 1 and v == math.floor(v)) or v > 1e6:
            return []
        n = int(v)
        bases = [L * k / n for k in range(1, n)]
    elif rule == 3:
        if not v > 0 or L / v > 1e6:
            return []
        n = int(math.ceil(snap(L / v)))
        bases = [L * k / n for k in range(1, n)]
    elif rule == 1:
        if not v > 0 or L / v > 1e6:
            return []
        ref = off if just == 0 else (L - off if just == 2 else L / 2.0 + off)
        for k in range(int(math.ceil(-ref / v)) - 1, int(math.floor((L - ref) / v)) + 2):
            p = ref + k * v
            if p > 1e-9 and p < L - 1e-9:
                bases.append(p)
    return grid_out(L, h, bases, ang)


def o_minspace(i):
    L, h, ms, ang = i
    if not ms > 0 or not L > 0 or not -90 < ang < 90:
        return []
    q = L / ms
    r = float(round(q))
    if abs(q - r) <= 1e-9 * max(q, 1.0):
        q = r
    n = max(1, int(math.floor(q)))
    return grid_out(L, h, [L * k / n for k in range(1, n)], ang)


def o_stack(i):
    z0, shift = i[0:2]
    lay = [(i[k], int(i[k + 1])) for k in range(2, len(i), 2)]
    if sum(v for _, v in lay) != 1:
        return []
    z, bot, top = z0, [], []
    for t, v in lay:
        tt = t + (shift if v else 0.0)
        if tt < -1e-12:
            return []
        bot.append(z)
        z += tt
        top.append(z)
    return [z - z0] + bot + top


# ------------------------------------------------------------------------------------------------------------------------------ cases
class Case:
    def __init__(self, label, inp, want):
        self.label, self.inp, self.want = label, [float(x) for x in inp], [float(x) for x in want]
        self.tol = 1e-10 * max([1.0] + [abs(x) for x in self.want])
        self.tols = []  # optional tolerance per expected value (used where a value is a steep function of the input, so it cannot share the tolerance of the others)


ORACLE = {"check": o_check, "options": o_options, "sector": o_sector, "posts": o_posts, "baluster": o_baluster, "plan": o_plan, "profile": o_profile,
          "toprail": o_toprail, "roof": o_roof, "plane": o_plane, "lowceil": o_lowceil, "grid": o_grid, "minspace": o_minspace, "stack": o_stack,
          "gridcount": lambda i: (lambda r: [r[0]] if r else [])(o_grid(i)), "treads": lambda i: [float(max(0, int(i[0]) - 1))]}


def mk(kind, label, inp):
    return Case(label, inp, ORACLE[kind](list(float(x) for x in inp)))


def mk_tols(kind, label, inp, tols):
    c = mk(kind, label, inp)
    c.tols = [float(x) for x in tols]
    return c


DEF_RULES = [0.19, 0.10, 0.25, 1.0, 0.60, 0.66]  # max_riser, min_riser, min_tread, min_width, bmin, bmax (kernel defaults)


def chk(label, r, t, w, mx=0.19, mn=0.10, mt=0.25, mw=1.0, bmin=0.60, bmax=0.66):
    return mk("check", label, [r, t, w, mx, mn, mt, mw, bmin, bmax])


def _edge(sign):
    r = 0.15
    for bm in (0.60, 0.62, 0.58, 0.65, 0.66, 0.7, 0.55, 0.61, 0.63, 0.64):
        target = (bm - E) if sign < 0 else (bm + E)
        t = target - 2 * r
        if 2.0 * r + t == target:
            return r, t, bm
    return 0.15, 0.3, 0.6


def _ulp_search(riser, target):
    t = target - 2 * riser
    for k in range(0, 8):
        for sgn in (-1, 1):
            x = t
            for _ in range(k):
                x = math.nextafter(x, math.inf if sgn > 0 else -math.inf)
            if 2.0 * riser + x == target:
                return x
    raise SystemExit("no exact edge")


def edge_lo(label):
    r, t, bm = _edge(-1)
    return chk(label, r, t, 1.0, bmin=bm, bmax=bm + 0.2)


def edge_hi(label):
    r, t, bm = _edge(+1)
    return chk(label, r, t, 1.0, bmin=bm - 0.2, bmax=bm)


def opt(field, label, rise, mn=0.10, mx=0.19, mt=0.25, bmin=0.60, bmax=0.66, pref=0.0, ref=0):
    return mk("options", label, [field, rise, mn, mx, mt, bmin, bmax, pref, ref])


def rise_over_max(n, d, mx=0.19):
    """total rise whose riser for n risers is d above the maximum riser"""
    return n * (mx + d)


def rise_under_min(n, d, mn=0.10):
    """total rise whose quotient by the minimum riser is n - d (the riser for n risers is d times mn under the minimum)"""
    return (n - d) * mn


def steep(label, under, rel):
    """a pitch `under` radians below vertical: tan, the percent and the elevation are steep functions of the pitch (one rounding step of the angle moves them by about 2e-16 / under),
    so those three values get a relative tolerance `rel` (well under 0.1 percent) and the degrees and the three normal components keep the absolute tolerance 1e-10"""
    c = mk("plane", label, [0, 0, 5, 0, 3.0, 0, 90.0 - under * 180.0 / math.pi, 0, 1, 1.0, 1.0])
    assert c.want, label
    c.tols = [1e-10 * 90.0, rel * abs(c.want[1]), rel * abs(c.want[2]), 1e-10, 1e-10, 1e-10]
    return c


ROWS = []


def row(rid, test, name, op, statement, rest, clauses):
    ROWS.append(dict(id=rid, test=test, name=name, op=op, statement=statement, rest=rest, clauses=clauses))


def cl(cid, text, kind, cases):
    return dict(id=cid, text=text, kind=kind, cases=cases)


# ---- stairs
row("D8-REVIT-CENSUS-0080", "MinimumTreadDepth", "Minimum Tread Depth", "CheckStair",
    "Minimum tread depth of a stair type (kernel CheckStair): a tread passes the tread rule when its depth is at least the type's minimum tread, a depth short of it by 1e-9 or less still passing and one short by 1.2e-9 or more failing, and the verdict on the tread is reported on its own, whatever the riser, run width or step-formula verdicts are.",
    "tread limits that depend on the stair kind, the message text for a short tread and the interface that edits the minimum",
    [cl("c1", "a tread at, above and just below the default minimum 0.25: exactly 0.25, 0.26, 0.25 less 5e-10 (inside the 1e-9 slack), 0.25 less 2e-9 (outside), 0.2, 0.249, 0.5 (every verdict from the independent rule)", "check",
        [chk("tread equal to the minimum", 0.19, 0.25, 1.0), chk("tread above the minimum", 0.17, 0.26, 1.0), chk("tread 5e-10 under the minimum", 0.19, 0.25 - 5e-10, 1.0),
         chk("tread 2e-9 under the minimum", 0.19, 0.25 - 2e-9, 1.0), chk("tread 0.2", 0.19, 0.2, 1.0), chk("tread 0.249", 0.19, 0.249, 1.0), chk("tread 0.5", 0.12, 0.5, 1.0), chk("tread exactly on the slack edge", 0.19, 0.25 - 1e-9, 1.0),
         chk("tread 1.2e-9 under the minimum", 0.19, 0.25 - 1.2e-9, 1.0), chk("tread 1.5e-9 under the minimum", 0.19, 0.25 - 1.5e-9, 1.0)]),
     cl("c2", "a different minimum tread (0.3 and 0.2) moves the pass line with it: 0.29 fails and 0.3 passes under 0.3, 0.2 passes under 0.2, 0.19 fails", "check",
        [chk("min 0.3 tread 0.29", 0.15, 0.29, 1.0, mt=0.30), chk("min 0.3 tread 0.3", 0.15, 0.30, 1.0, mt=0.30), chk("min 0.2 tread 0.2", 0.2, 0.2, 1.0, mt=0.20),
         chk("min 0.2 tread 0.19", 0.2, 0.19, 1.0, mt=0.20), chk("min 0.3 tread 0.31", 0.15, 0.31, 1.0, mt=0.30)]),
     cl("c3", "the tread verdict is independent of the other rules: a tread that passes beside a too high riser, a too narrow run and a step formula out of range, and a tread that fails beside otherwise passing values", "check",
        [chk("good tread, riser too high", 0.25, 0.30, 1.0), chk("good tread, run too narrow", 0.17, 0.28, 0.8), chk("good tread, formula out of range", 0.12, 0.28, 1.0),
         chk("short tread, rest passing", 0.17, 0.20, 1.2), chk("short tread, rest failing", 0.25, 0.20, 0.5)]),
     cl("c4", "the step formula edges (the verdict is not claimed for this row but must not move the tread verdict): 2 * riser + tread exactly on the lower and upper slack edge of the band", "check",
        [edge_lo("formula lower slack edge"), edge_hi("formula upper slack edge"),
         chk("formula 1.2e-9 under the band", 0.15, 0.30 - 1.2e-9, 1.0), chk("formula 1.5e-9 under the band", 0.15, 0.30 - 1.5e-9, 1.0),
         chk("formula 1.2e-9 over the band", 0.15, 0.36 + 1.2e-9, 1.0), chk("formula 1.5e-9 over the band", 0.15, 0.36 + 1.5e-9, 1.0),
         chk("formula 5e-10 under the band", 0.15, 0.30 - 5e-10, 1.0), chk("formula 5e-10 over the band", 0.15, 0.36 + 5e-10, 1.0)])])
row("D8-ARCHICAD-CENSUS-0132", "StairWidth", "Stair Width", "CheckStair",
    "Stair width of a flight (kernel CheckStair): a run passes the width rule when its width is at least the type's minimum width, a width short of it by 1e-9 or less still passing and one short by 1.2e-9 or more failing, and the verdict on the width is reported on its own, whatever the other rule verdicts are.",
    "the width of landings, the clear width reduced by handrails, and the interface that edits the width",
    [cl("c1", "widths around the default minimum 1.0: 1.0, 1.2, 1.0 less 5e-10 (inside the slack), 1.0 less 2e-9 (outside), 0.9, 0.99", "check",
        [chk("width equal to the minimum", 0.17, 0.28, 1.0), chk("width above", 0.17, 0.28, 1.2), chk("width 5e-10 under", 0.17, 0.28, 1.0 - 5e-10), chk("width 2e-9 under", 0.17, 0.28, 1.0 - 2e-9),
         chk("width 0.9", 0.17, 0.28, 0.9), chk("width 0.99", 0.17, 0.28, 0.99), chk("width exactly on the slack edge", 0.17, 0.28, 1.0 - 1e-9),
         chk("width 1.2e-9 under", 0.17, 0.28, 1.0 - 1.2e-9), chk("width 1.5e-9 under", 0.17, 0.28, 1.0 - 1.5e-9)]),
     cl("c2", "another minimum width (0.8 and 1.2) moves the pass line: 0.79 fails and 0.8 passes under 0.8, 1.19 fails and 1.2 passes under 1.2", "check",
        [chk("min 0.8 width 0.79", 0.17, 0.28, 0.79, mw=0.8), chk("min 0.8 width 0.8", 0.17, 0.28, 0.8, mw=0.8), chk("min 1.2 width 1.19", 0.17, 0.28, 1.19, mw=1.2), chk("min 1.2 width 1.2", 0.17, 0.28, 1.2, mw=1.2)]),
     cl("c3", "the width verdict is independent of the other rules: a good width beside a too high riser, a short tread and a step formula out of range; a narrow width beside passing values", "check",
        [chk("good width, riser too high", 0.25, 0.30, 1.1), chk("good width, short tread", 0.17, 0.2, 1.1), chk("good width, formula off", 0.12, 0.28, 1.1), chk("narrow width, rest passing", 0.17, 0.28, 0.7)])])
row("D8-ARCHICAD-CENSUS-0130", "StairRiserHeight", "Stair Riser Height", "ProposeStairOptions and CheckStair",
    "Riser height of a stair (kernel ProposeStairOptions, CheckStair): for a positive total rise the riser of an option with n risers is the total rise divided by n and only counts whose riser lies in the type's range (the limits inclusive within 1e-9) are offered; a riser is checked against the same range, a value over the maximum or under the minimum by more than 1e-9 failing on its own.",
    "the riser height of a stair that is not a whole number of equal risers, the first and last riser corrections and the interface that edits the height",
    [cl("c1", "riser heights of the offered options are rise / n: rises 2.8, 3.0, 2.4 and 1.0 with the default range, in the order of the option list (fewest risers first)", "options",
        [opt(1, "rise 2.8", 2.8), opt(1, "rise 3.0", 3.0), opt(1, "rise 2.4", 2.4), opt(1, "rise 1.0", 1.0), opt(1, "rise 1.75 wide range", 1.75, mn=0.15, mx=0.2)]),
     cl("c2", "range edges: a rise that needs exactly the maximum riser (n * 0.19), one 5e-10 over the maximum for that count (inside the slack), 2e-9 over (outside, that count dropped), and the minimum edge n * 0.1 and 2e-9 under it", "options",
        [opt(1, "rise 1.9 maximum edge", 1.9), opt(1, "rise 1.9 plus 5e-10", 1.9 + 5e-10), opt(1, "rise 1.9 plus 2e-9", 1.9 + 2e-9), opt(1, "rise 0.19 one riser", 0.19), opt(1, "rise 0.19 plus 2e-9", 0.19 + 2e-9),
         opt(1, "rise 0.5", 0.5), opt(1, "rise 0.1 minimum edge", 0.1), opt(1, "rise 0.1 minus 2e-9", 0.1 - 2e-9), opt(1, "rise 0.05 under minimum", 0.05),
         opt(1, "riser exactly on the lower slack edge", 2.0 - 1e-9, mn=2.0, mx=3.0, mt=0.0, bmin=0.0, bmax=10.0), opt(1, "riser exactly on the upper slack edge", 0.19 + 1e-9),
         opt(1, "10 risers, riser 5e-10 over the maximum", rise_over_max(10, 5e-10)), opt(1, "10 risers, riser 1.2e-9 over the maximum", rise_over_max(10, 1.2e-9)),
         opt(1, "10 risers, riser 1.5e-9 over the maximum", rise_over_max(10, 1.5e-9)), opt(1, "10 risers, riser 2e-9 over the maximum", rise_over_max(10, 2e-9)),
         opt(1, "20 risers, rise 5e-10 minimum risers short of 20", rise_under_min(20, 5e-10)), opt(1, "20 risers, rise 1.2e-9 minimum risers short of 20", rise_under_min(20, 1.2e-9)),
         opt(1, "20 risers, rise 1.5e-9 minimum risers short of 20", rise_under_min(20, 1.5e-9)), opt(1, "20 risers, rise 5e-9 minimum risers short of 20", rise_under_min(20, 5e-9))]),
     cl("c3", "a total rise that is not positive offers nothing", "options",
        [opt(1, "rise 0", 0.0), opt(1, "rise negative", -2.0)]),
     cl("c4", "the riser check: 0.19 and 0.10 pass, 0.19 plus 5e-10 and 0.10 less 5e-10 pass, 0.19 plus 2e-9 and 0.10 less 2e-9 fail, 0.25 and 0.05 fail, the verdict independent of the tread and width", "check",
        [chk("riser at maximum", 0.19, 0.28, 1.0, bmin=0.0, bmax=2.0), chk("riser at minimum", 0.10, 0.45, 1.0), chk("riser max plus 5e-10", 0.19 + 5e-10, 0.28, 1.0), chk("riser min minus 5e-10", 0.10 - 5e-10, 0.45, 1.0),
         chk("riser max plus 2e-9", 0.19 + 2e-9, 0.28, 1.0), chk("riser min minus 2e-9", 0.10 - 2e-9, 0.45, 1.0), chk("riser 0.25", 0.25, 0.28, 1.0), chk("riser 0.05", 0.05, 0.28, 1.0),
         chk("riser exactly on the upper slack edge", 0.19 + 1e-9, 0.28, 1.0), chk("riser exactly on the lower slack edge", 0.10 - 1e-9, 0.45, 1.0),
         chk("riser max plus 1.2e-9", 0.19 + 1.2e-9, 0.28, 1.0), chk("riser max plus 1.5e-9", 0.19 + 1.5e-9, 0.28, 1.0),
         chk("riser min minus 1.2e-9", 0.10 - 1.2e-9, 0.45, 1.0), chk("riser min minus 1.5e-9", 0.10 - 1.5e-9, 0.45, 1.0),
         chk("riser with other maximum 0.2", 0.2, 0.28, 1.0, mx=0.20), chk("riser with other minimum 0.12", 0.11, 0.38, 1.0, mn=0.12)])])
row("D8-ARCHICAD-CENSUS-0129", "StairNumberOfRisers", "Stair Number of Risers", "ProposeStairOptions",
    "Number of risers of a stair (kernel ProposeStairOptions): for a positive total rise the offered riser counts are exactly those n whose equal riser rise / n lies in the type's range (inclusive within 1e-9) and whose tread then fits the minimum tread and the step formula; the list runs from the fewest risers up unless a reference count is given, when it runs by distance from that count, the smaller count first among equals.",
    "choosing a count from the list, a count that varies along the flight and the interface that edits the number",
    [cl("c1", "riser counts for rises 2.8, 3.0, 2.4, 1.0 and 5.0 under the default range", "options",
        [opt(0, "rise 2.8", 2.8), opt(0, "rise 3.0", 3.0), opt(0, "rise 2.4", 2.4), opt(0, "rise 1.0", 1.0), opt(0, "rise 5.0", 5.0)]),
     cl("c2", "the range limits inclusive: rise 1.9 (10 risers at exactly 0.19), 1.9 plus 5e-10 and 2e-9, rise 0.1 and 0.1 less 2e-9 (one riser at the minimum)", "options",
        [opt(0, "rise 1.9", 1.9), opt(0, "rise 1.9 plus 5e-10", 1.9 + 5e-10), opt(0, "rise 1.9 plus 2e-9", 1.9 + 2e-9), opt(0, "rise 0.1", 0.1), opt(0, "rise 0.1 minus 2e-9", 0.1 - 2e-9), opt(0, "rise 0.19", 0.19),
         opt(0, "10 risers, riser 5e-10 over the maximum", rise_over_max(10, 5e-10)), opt(0, "10 risers, riser 8e-10 over the maximum", rise_over_max(10, 8e-10)), opt(0, "20 risers, rise 8e-10 minimum risers short of 20", rise_under_min(20, 8e-10)), opt(0, "10 risers, riser 1.2e-9 over the maximum", rise_over_max(10, 1.2e-9)),
         opt(0, "10 risers, riser 1.5e-9 over the maximum", rise_over_max(10, 1.5e-9)), opt(0, "10 risers, riser 2e-9 over the maximum", rise_over_max(10, 2e-9)),
         opt(0, "20 risers, rise 5e-10 minimum risers short of 20", rise_under_min(20, 5e-10)), opt(0, "20 risers, rise 1.2e-9 minimum risers short of 20", rise_under_min(20, 1.2e-9)),
         opt(0, "20 risers, rise 1.5e-9 minimum risers short of 20", rise_under_min(20, 1.5e-9)), opt(0, "20 risers, rise 5e-9 minimum risers short of 20", rise_under_min(20, 5e-9))]),
     cl("c3", "a reference count orders the list by distance from it, ties to the smaller count: reference 15, 17, 1 and 40 for rise 2.8, and a negative or zero reference leaves the plain order", "options",
        [opt(0, "reference 15", 2.8, ref=15), opt(0, "reference 17", 2.8, ref=17), opt(0, "reference 1", 2.8, ref=1), opt(0, "reference 40", 2.8, ref=40), opt(0, "reference 0", 2.8, ref=0),
         opt(0, "reference -3", 2.8, ref=-3), opt(0, "reference 16 on a rise 3.0", 3.0, ref=16)]),
     cl("c4", "a count whose tread cannot fit is dropped: a large minimum tread 0.35 drops the high counts (0.35 tread needs a riser of at most 0.155 to keep the formula) and a minimum tread 0.45 leaves none", "options",
        [opt(0, "minimum tread 0.35", 2.8, mt=0.35), opt(0, "minimum tread 0.45", 2.8, mt=0.45), opt(0, "minimum tread 0.30", 2.8, mt=0.30), opt(0, "narrow formula band", 2.8, bmin=0.62, bmax=0.63),
         opt(0, "minimum tread 5e-10 over the band for 16 risers", 2.8, mt=0.31 + 5e-10), opt(0, "minimum tread 1.2e-9 over the band for 16 risers", 2.8, mt=0.31 + 1.2e-9),
         opt(0, "minimum tread 1.5e-9 over the band for 16 risers", 2.8, mt=0.31 + 1.5e-9), opt(0, "minimum tread 2e-9 over the band for 16 risers", 2.8, mt=0.31 + 2e-9)]),
     cl("c5", "a rise that is not positive offers no count; other limits (range 0.15 to 0.2, minimum 0.12) change the list", "options",
        [opt(0, "rise 0", 0.0), opt(0, "rise negative", -1.0), opt(0, "range 0.15 to 0.2", 2.8, mn=0.15, mx=0.2), opt(0, "range 0.12 to 0.17", 2.8, mn=0.12, mx=0.17)])])
row("D8-ARCHICAD-CENSUS-0131", "StairTreadDepth", "Stair Tread Depth", "ProposeStairOptions",
    "Tread depth of a stair (kernel ProposeStairOptions): the tread offered for an option is the centre of the step-formula band less twice the riser, never below the minimum tread; a preferred tread replaces it when that preferred depth meets the minimum tread and the band, and is ignored (the formula tread kept) when it does not; an option whose tread misses the band is dropped.",
    "a tread that varies along the flight, winders, nosing and the interface that edits the depth",
    [cl("c1", "formula treads for rises 2.8, 2.4 and 3.0 (centre of the 0.60 to 0.66 band less twice the riser)", "options", [opt(2, "rise 2.8", 2.8), opt(2, "rise 2.4", 2.4), opt(2, "rise 3.0", 3.0), opt(2, "rise 1.6 other band", 1.6, bmin=0.62, bmax=0.64)]),
     cl("c2", "the minimum tread floors the formula tread: minimum 0.3 and 0.33 and 0.35 on rise 2.8", "options", [opt(2, "minimum 0.3", 2.8, mt=0.3), opt(2, "minimum 0.33", 2.8, mt=0.33), opt(2, "minimum 0.35", 2.8, mt=0.35)]),
     cl("c3", "a preferred tread that fits replaces the formula tread: 0.27 and 0.29 and 0.25 (the minimum) for rise 2.8", "options", [opt(2, "preferred 0.27", 2.8, pref=0.27), opt(2, "preferred 0.29", 2.8, pref=0.29), opt(2, "preferred 0.25", 2.8, pref=0.25)]),
     cl("c4", "a preferred tread that does not fit is ignored: 0.2 under the minimum, 0.40 over the band for the small risers, 0.249 just under the minimum, and 0.25 less 5e-10 inside the slack", "options",
        [opt(2, "preferred 0.2", 2.8, pref=0.2), opt(2, "preferred 0.40", 2.8, pref=0.4), opt(2, "preferred 0.249", 2.8, pref=0.249), opt(2, "preferred slack", 2.8, pref=0.25 - 5e-10)]),
     cl("c5", "a preferred tread that sits on a band edge: the lower edge with 2 * riser + tread = 0.60 and the upper edge 0.66 within the slack, and the band edge plus 2e-9 refused for that count", "options",
        [opt(2, "preferred band edge low", 2.8, pref=0.60 - 2 * (2.8 / 16)), opt(2, "preferred band edge high", 2.8, pref=0.66 - 2 * (2.8 / 16)), opt(2, "preferred above band edge", 2.8, pref=0.66 - 2 * (2.8 / 16) + 2e-9),
         opt(2, "preferred below band edge", 2.8, pref=0.60 - 2 * (2.8 / 16) - 2e-9),
         opt(2, "preferred exactly on the lower slack edge of the band", 2.8, pref=_ulp_search(2.8 / 16, 0.60 - 1e-9)),
         opt(2, "preferred exactly on the upper slack edge of the band", 2.8, pref=_ulp_search(2.8 / 16, 0.66 + 1e-9)),
         opt(2, "preferred exactly on the lower slack edge of the minimum tread", 2.8, pref=0.25 - 1e-9),
         opt(2, "preferred zero with a zero minimum tread", 0.31, mn=0.1, mx=0.4, mt=0.0, pref=0.0),
          opt(2, "preferred 1.2e-9 under the minimum tread", 2.8, pref=0.25 - 1.2e-9), opt(2, "preferred 1.5e-9 under the minimum tread", 2.8, pref=0.25 - 1.5e-9),
          opt(2, "preferred 1.2e-9 over the band", 2.8, pref=0.66 - 2 * (2.8 / 16) + 1.2e-9), opt(2, "preferred 1.5e-9 over the band", 2.8, pref=0.66 - 2 * (2.8 / 16) + 1.5e-9),
          opt(2, "preferred 1.2e-9 under the band", 2.8, pref=0.60 - 2 * (2.8 / 16) - 1.2e-9), opt(2, "preferred 1.5e-9 under the band", 2.8, pref=0.60 - 2 * (2.8 / 16) - 1.5e-9),
          opt(2, "preferred 5e-10 over the band", 2.8, pref=0.66 - 2 * (2.8 / 16) + 5e-10), opt(2, "preferred 5e-10 under the band", 2.8, pref=0.60 - 2 * (2.8 / 16) - 5e-10),
          opt(2, "minimum tread 5e-10 over the band for 16 risers", 2.8, mt=0.31 + 5e-10), opt(2, "minimum tread 1.2e-9 over the band for 16 risers", 2.8, mt=0.31 + 1.2e-9),
          opt(2, "minimum tread 1.5e-9 over the band for 16 risers", 2.8, mt=0.31 + 1.5e-9)])])
row("D8-REVIT-CENSUS-0083", "StraightRun", "Straight Run", "ProposeStairOptions and StraightRunTreads",
    "Straight stair run (kernel ProposeStairOptions, StraightRunTreads): a straight run of n risers has n - 1 treads (the upper floor acts as the last tread), so its horizontal length is (n - 1) times the tread depth and its rise n times the riser; a run of 0 or 1 risers has no tread.",
    "the plan outline of the run, its width and the sketch tool that places it",
    [cl("c1", "tread count of a run of n risers: 0, 1, 2, 10 and 17 risers (0 and negative give none)", "treads", [mk("treads", "%d risers" % n, [n]) for n in (-2, 0, 1, 2, 10, 17)]),
     cl("c2", "horizontal run lengths (n - 1) * tread of the offered options for rises 2.8, 2.4 and 3.0", "options", [opt(3, "rise 2.8", 2.8), opt(3, "rise 2.4", 2.4), opt(3, "rise 3.0", 3.0),
         opt(3, "10 risers, riser 5e-10 over the maximum", rise_over_max(10, 5e-10)), opt(3, "10 risers, riser 8e-10 over the maximum", rise_over_max(10, 8e-10)), opt(3, "20 risers, rise 8e-10 minimum risers short of 20", rise_under_min(20, 8e-10)), opt(3, "10 risers, riser 1.2e-9 over the maximum", rise_over_max(10, 1.2e-9)),
         opt(3, "20 risers, rise 5e-10 minimum risers short of 20", rise_under_min(20, 5e-10)), opt(3, "20 risers, rise 1.2e-9 minimum risers short of 20", rise_under_min(20, 1.2e-9))]),
     cl("c3", "the run follows a preferred tread: 0.27 on rise 2.8 and 0.30 on rise 2.4", "options", [opt(3, "rise 2.8 preferred 0.27", 2.8, pref=0.27), opt(3, "rise 2.4 preferred 0.30", 2.4, pref=0.30)])])
# ---- spiral and winder
SECT = [lambda a, n: mk("sector", "%g degrees, %d treads" % (a, n), [a, n, 0.1, 1.0, 0.55])]
row("D8-REVIT-CENSUS-0084", "FullStepSpiral", "Full-Step Spiral", "SectorTreadGeometry",
    "Full-step spiral stair run (kernel SectorTreadGeometry): n treads share the whole sweep angle (360 degrees for a full turn), each tread being a sector of angle sweep / n between the inner and outer radius; its area is half the angle times the difference of the squared radii and its depth at a radius is the radius times the angle.",
    "the riser count that closes the turn, the headroom check, the centre post and the sketch tool that draws the spiral",
    [cl("c1", "a full turn: 12, 14, 16 and 18 treads between radii 0.1 and 1.0 with the walking line at 0.55", "sector", [mk("sector", "%d treads full turn" % n, [360.0, n, 0.1, 1.0, 0.55]) for n in (12, 14, 16, 18)]),
     cl("c2", "other sweeps and radii: 270 degrees with 10 treads, 540 degrees with 24, a radius pair 0.0 to 0.9 and 0.2 to 1.5", "sector",
        [mk("sector", "270 degrees", [270.0, 10, 0.1, 1.0, 0.55]), mk("sector", "540 degrees", [540.0, 24, 0.1, 1.0, 0.55]), mk("sector", "radii 0 to 0.9", [360.0, 13, 0.0, 0.9, 0.45]), mk("sector", "radii 0.2 to 1.5", [360.0, 15, 0.2, 1.5, 0.85])]),
     cl("c3", "no treads gives all zero values (0 and negative treads)", "sector", [mk("sector", "0 treads", [360.0, 0, 0.1, 1.0, 0.55]), mk("sector", "negative treads", [360.0, -3, 0.1, 1.0, 0.55])])])
row("D8-REVIT-CENSUS-0111", "LShapeWinderRun", "L-Shape Winder Run", "SectorTreadGeometry",
    "L-shape winder turn (kernel SectorTreadGeometry, which divides the sweep angle it is given and does not itself know that an L-shape turn is a quarter turn): for the sweep of 90 degrees that a caller passes for a quarter turn, n winders each have an angle of 90 degrees over n, an area of half that angle times the difference of the squared radii and a depth at a radius of the radius times the angle.",
    "the fact that an L-shape turn is a quarter turn (the caller supplies the angle; the kernel does not encode it), the straight flights each side of the turn, the radius that a winder takes at the corner post and the sketch tool that draws the run",
    [cl("c1", "three, four, five and six winders on a quarter turn between radii 0.0 and 1.0 (walking line 0.5), and between 0.05 and 1.2", "sector",
        [mk("sector", "%d winders" % n, [90.0, n, 0.0, 1.0, 0.5]) for n in (3, 4, 5, 6)] + [mk("sector", "%d winders large radius" % n, [90.0, n, 0.05, 1.2, 0.6]) for n in (3, 4)]),
     cl("c2", "one winder takes the whole quarter turn and no winder gives zero values", "sector", [mk("sector", "one winder", [90.0, 1, 0.0, 1.0, 0.5]), mk("sector", "no winder", [90.0, 0, 0.0, 1.0, 0.5])])])
row("D8-REVIT-CENSUS-0112", "UShapeWinderRun", "U-Shape Winder Run", "SectorTreadGeometry",
    "U-shape winder turn (kernel SectorTreadGeometry, which divides the sweep angle it is given and does not itself know that a U-shape turn is a half turn): for the sweep of 180 degrees that a caller passes for a half turn, n winders each have an angle of 180 degrees over n, an area of half that angle times the difference of the squared radii and a depth at a radius of the radius times the angle.",
    "the fact that a U-shape turn is a half turn (the caller supplies the angle; the kernel does not encode it), the straight flights each side of the turn, the landing that can replace winders and the sketch tool that draws the run",
    [cl("c1", "six, seven, eight and nine winders on a half turn between radii 0.0 and 1.0 (walking line 0.5), and between 0.1 and 0.9", "sector",
        [mk("sector", "%d winders" % n, [180.0, n, 0.0, 1.0, 0.5]) for n in (6, 7, 8, 9)] + [mk("sector", "%d winders narrow" % n, [180.0, n, 0.1, 0.9, 0.5]) for n in (6, 8)]),
     cl("c2", "no winder gives zero values and a negative count gives zero values", "sector", [mk("sector", "no winder", [180.0, 0, 0.0, 1.0, 0.5]), mk("sector", "negative winders", [180.0, -2, 0.0, 1.0, 0.5])])])
# ---- railings
row("D8-ARCHICAD-CENSUS-0136", "RailingInnerPost", "Railing Inner Post", "PostStations",
    "Inner posts of a railing segment (kernel PostStations): a segment of length L with a largest post spacing s has a post at each end and equal bays, the number of bays being the smallest whole number that keeps every bay within s (a quotient within 1e-9 of a whole number counting as that number, at least one bay); a length or spacing that is not positive gives no post.",
    "post size, the corner and end posts, posts that are moved by hand and the interface that sets the spacing",
    [cl("c1", "stations for lengths 1.0, 2.5, 3.0, 4.2 and 10.0 with spacing 1.0 and 1.2", "posts", [mk("posts", "length %g spacing %g" % (L, s), [L, s]) for L in (1.0, 2.5, 3.0, 4.2, 10.0) for s in (1.0, 1.2)]),
     cl("c2", "bay count edges: a length exactly a multiple of the spacing, the spacing larger than the length (one bay), the length 5e-10 over a multiple (still that many bays) and 2e-9 over (one more bay)", "posts",
        [mk("posts", "exact multiple", [3.0, 1.0]), mk("posts", "spacing above length", [0.5, 1.0]), mk("posts", "length plus 5e-10", [3.0 + 5e-10, 1.0]), mk("posts", "length plus 2e-9", [3.0 + 2e-9, 1.0]), mk("posts", "length plus 1.2e-9", [3.0 + 1.2e-9, 1.0]), mk("posts", "length plus 1.5e-9", [3.0 + 1.5e-9, 1.0]),
         mk("posts", "length plus 9e-10", [3.0 + 9e-10, 1.0]),
         mk("posts", "length plus 1e-6", [3.0 + 1e-6, 1.0]), mk("posts", "length 1.2 spacing 0.4", [1.2, 0.4]), mk("posts", "length far below the spacing", [1e-12, 1.0])]),
     cl("c3", "no length or no spacing gives no post (zero and negative values)", "posts", [mk("posts", "length 0", [0.0, 1.0]), mk("posts", "length negative", [-1.0, 1.0]), mk("posts", "spacing 0", [3.0, 0.0]), mk("posts", "spacing negative", [3.0, -1.0])])])
row("D8-REVIT-CENSUS-0092", "BalusterPlacement", "Baluster Placement", "BalustersPerBay, BalusterGap and PlanRailing",
    "Baluster placement in a railing (kernel BalustersPerBay, BalusterGap, PlanRailing): between two posts a bay apart the fewest balusters of a given width are placed so that no clear gap exceeds the largest allowed gap (none when the bay itself is within it), the balusters being evenly spaced with equal gaps (bay less n widths, over n + 1); on a path with several segments each segment is split into bays by the largest post spacing and every bay is filled the same way, the baluster centres running along the path.",
    "baluster profiles and patterns that repeat in groups, the rule at the ends of a path and the interface that edits the pattern",
    [cl("c1", "baluster count and gap for bays 0.5, 0.9, 1.0, 1.2 and 1.5 with a baluster 0.04 wide and a largest gap 0.1", "baluster", [mk("baluster", "bay %g" % b, [b, 0.04, 0.1]) for b in (0.5, 0.9, 1.0, 1.2, 1.5, 2.0)]),
     cl("c2", "gap edges: a bay equal to the largest gap needs none, a bay slightly over it needs one, and the bay at which a count adds a baluster (n widths plus (n + 1) gaps)", "baluster",
        [mk("baluster", "bay equal to gap", [0.1, 0.04, 0.1]), mk("baluster", "bay just over gap", [0.1 + 1e-6, 0.04, 0.1]), mk("baluster", "bay with one baluster at limit", [0.24, 0.04, 0.1]),
         mk("baluster", "bay with one baluster over limit", [0.24 + 1e-6, 0.04, 0.1]), mk("baluster", "bay 7e-11 over the one baluster limit", [0.24 + 7e-11, 0.04, 0.1]), mk("baluster", "bay with two balusters at limit", [0.38, 0.04, 0.1]), mk("baluster", "wide baluster", [1.0, 0.2, 0.1])]),
     cl("c3", "a railing on a path: one straight segment, a path with a corner and a three segment path give the length, the bay count, the post and the baluster centres", "plan",
        [mk("plan", "straight 4 m", [1.2, 0.04, 0.1, 0, 0, 4, 0]), mk("plan", "corner", [1.2, 0.04, 0.1, 0, 0, 3, 0, 3, 2]), mk("plan", "three segments", [1.0, 0.05, 0.11, 0, 0, 2, 0, 2, 1.5, 4, 1.5]),
         mk("plan", "single short segment", [1.0, 0.04, 0.1, 0, 0, 0.5, 0]), mk("plan", "diagonal", [1.5, 0.04, 0.12, 0, 0, 3, 4])])])
row("D8-ARCHICAD-CENSUS-0138", "RailingAlongStair", "Railing Along Stair", "StairNosingProfile",
    "Railing along a stair (kernel StairNosingProfile): the line a railing follows beside a stair is the side view of the nosings, starting at the given elevation; each flight of n risers adds a horizontal length of (n - 1) treads and a rise of n risers and consecutive flights are joined by a level landing of the given length (none when the length is zero or negative).",
    "the rail around the turns of the plan, the rail ends and the railing generated from the profile",
    [cl("c1", "one flight of 16 risers of 0.175 with tread 0.28, from elevation 0 and from 3.0", "profile", [mk("profile", "one flight from 0", [0.0, 0.0, 16, 0.175, 0.28]), mk("profile", "one flight from 3", [0.0, 3.0, 16, 0.175, 0.28])]),
     cl("c2", "two and three flights joined by landings of 1.0, 0.0 and a negative length", "profile",
        [mk("profile", "two flights landing 1", [1.0, 0.0, 9, 0.18, 0.27, 9, 0.18, 0.27]), mk("profile", "two flights no landing", [0.0, 0.0, 9, 0.18, 0.27, 9, 0.18, 0.27]),
         mk("profile", "two flights negative landing", [-1.0, 0.0, 9, 0.18, 0.27, 9, 0.18, 0.27]), mk("profile", "three flights unequal", [1.2, 0.5, 8, 0.17, 0.3, 6, 0.19, 0.25, 10, 0.16, 0.29])]),
     cl("c3", "no flight gives the single start point", "profile", [mk("profile", "no flight", [1.0, 0.7])])])
row("D8-ARCHICAD-CENSUS-0137", "RailingHeight", "Railing Height", "TopRailElevation",
    "Railing height along a stair (kernel TopRailElevation over StairNosingProfile): the top rail lies the railing height above the nosing line when it follows its host (linear between the profile points, before the first point the first elevation, after the last point the last) and the railing height above the start elevation when it does not follow it.",
    "the rail heights at landings and top rails of different heights along one railing, handrail extensions and the interface that sets the height",
    [cl("c1", "following the host: stations on the first flight, at the end of the first flight, on the landing, on the second flight and beyond the end, with a height 0.9", "toprail",
        [mk("toprail", "s=%g" % s, [1.0, 0.0, 0.9, 1, s, 9, 0.18, 0.27, 9, 0.18, 0.27]) for s in (-1.0, 0.0, 0.54, 2.16, 2.5, 3.16, 4.0, 5.32, 9.0)]),
     cl("c2", "not following the host: the height above the start elevation at every station (starting from 0 and from 2.0), heights 0.9 and 1.1", "toprail",
        [mk("toprail", "level s=%g h=%g" % (s, h), [1.0, z0, h, 0, s, 9, 0.18, 0.27, 9, 0.18, 0.27]) for s, h, z0 in ((0.0, 0.9, 0.0), (2.5, 0.9, 0.0), (5.0, 1.1, 2.0))]),
     cl("c3", "an empty profile gives the height alone, and heights 0.8 and 1.0 on one flight", "toprail",
        [mk("toprail", "no flight", [1.0, 0.5, 0.9, 1, 1.0]), mk("toprail", "height 0.8", [0.0, 0.0, 0.8, 1, 1.4, 11, 0.17, 0.28]), mk("toprail", "height 1.0", [0.0, 0.0, 1.0, 1, 1.4, 11, 0.17, 0.28]),
         mk("toprail", "station 9e-10 past the landing end", [1.0, 0.0, 0.9, 1, profile(1.0, 0.0, [(9, 0.18, 0.27), (9, 0.18, 0.27)])[2][0] + 9e-10, 9, 0.18, 0.27, 9, 0.18, 0.27]),
         mk("toprail", "very short first flight", [1.0, 0.0, 0.9, 1, 5e-11, 2, 0.18, 1e-10, 9, 0.18, 0.27]), mk("toprail", "empty profile, following", [-99.0, 0.5, 0.9, 1, 1.0]), mk("toprail", "empty profile, level", [-99.0, 0.5, 0.9, 0, 1.0]),
         mk("toprail", "one riser first flight, station 5e-13", [0.0, 0.0, 0.9, 1, 5e-13, 1, 0.18, 0.27, 9, 0.18, 0.27])])])
# ---- roof
row("D8-REVIT-CENSUS-0064", "RoofOverhang", "Overhang", "AnalyseRoof",
    "Roof overhang (kernel AnalyseRoof): a roof over a rectangular footprint extends its planes outward by the overhang on every edge, so the edge drops by slope times overhang below the eave line, the surface area is the plan area of the footprint enlarged by the overhang on every side times sqrt(1 + slope squared), a gable ridge is longer by twice the overhang, a half hip ridge by one overhang and a hip ridge is unchanged; the enclosed volume does not depend on the overhang; a negative overhang is refused.",
    "overhang measured to a wall face or a fascia, soffit and gutter geometry and the interface that edits the distance",
    [cl("c1", "the eave drop and surface area for overhangs 0, 0.3, 0.6 and 1.0 on a hipped roof 6 by 8 with slope 0.5", "roof", [mk("roof", "hip overhang %g" % o, [6, 8, o, 0.5, 1, 1, 1, 1]) for o in (0, 0.3, 0.6, 1.0)]),
     cl("c2", "gable roofs (ridge along x, ridge along y): the ridge length grows by twice the overhang, the volume does not change", "roof",
        [mk("roof", "gable x overhang %g" % o, [6, 8, o, 0.4, 1, 0, 1, 0]) for o in (0, 0.5, 1.0)] + [mk("roof", "gable y overhang %g" % o, [6, 8, o, 0.4, 0, 1, 0, 1]) for o in (0, 0.5)]),
     cl("c3", "half hip roofs (three sloped edges, each of the four gable edges): the ridge length grows by one overhang", "roof",
        [mk("roof", "half hip gable edge %d" % g, [6, 8, 0.4, 0.6] + [0 if k == g else 1 for k in range(4)]) for g in range(4)] + [mk("roof", "half hip too short", [8, 3, 0.4, 0.6, 1, 0, 1, 1]), mk("roof", "half hip along equals half span", [8, 4, 0.4, 0.6, 1, 0, 1, 1])]),
     cl("c4", "refusals: a negative overhang, a footprint with no width or length, and a pattern of sloped edges that is no roof (two adjacent edges, one edge, none)", "roof",
        [mk("roof", "width one", [1, 8, 0.3, 0.5, 1, 1, 1, 1]), mk("roof", "length one", [6, 1, 0.3, 0.5, 1, 1, 1, 1]), mk("roof", "small gable", [0.5, 0.5, 0.0, 0.5, 1, 0, 1, 0]), mk("roof", "negative overhang", [6, 8, -0.1, 0.5, 1, 1, 1, 1]), mk("roof", "zero width", [0, 8, 0.3, 0.5, 1, 1, 1, 1]), mk("roof", "zero length", [6, 0, 0.3, 0.5, 1, 1, 1, 1]),
         mk("roof", "two adjacent edges", [6, 8, 0.3, 0.5, 1, 1, 0, 0]), mk("roof", "one edge", [6, 8, 0.3, 0.5, 1, 0, 0, 0]), mk("roof", "no edge", [6, 8, 0.3, 0.5, 0, 0, 0, 0])]),
     cl("c5", "a flat roof (slope 0) drops nothing and has the plan area, and a steeper slope scales the drop (0.1 percent steps in the slope change the drop by that step)", "roof",
        [mk("roof", "slope 0", [6, 8, 0.5, 0.0, 1, 1, 1, 1]), mk("roof", "slope 1", [6, 8, 0.5, 1.0, 1, 1, 1, 1]), mk("roof", "slope 0.5", [6, 8, 0.5, 0.5, 1, 1, 1, 1]), mk("roof", "slope 0.5005", [6, 8, 0.5, 0.5005, 1, 1, 1, 1])])])
row("D8-ARCHICAD-CENSUS-0096", "PitchedRoof", "Pitched Roof", "PitchFromDegrees, PitchFromPercent, PitchFromRiseRun, PitchFromElevation and RoofPlaneFromPitch",
    "Pitched roof plane (kernel PitchFromDegrees, PitchFromPercent, PitchFromRiseRun, PitchFromElevation, RoofPlaneFromPitch, RoofPlaneElevationAt, RoofPlaneNormal): a plane through an eave line at a given elevation and a pitch given as degrees, percent, rise over run or two elevations, rising on the left or the right of the eave direction; its elevation at a point is the eave elevation plus tan(pitch) times the plan distance from the eave line towards the rising side, its upward normal is (-tan * ux, -tan * uy, 1) over sqrt(1 + tan squared), the pitch is reported in degrees and percent, and a vertical pitch, a zero run or coincident eave points are refused.",
    "the plane edit tools, hips and valleys between planes, the trimming of planes to the outline and the polygon method itself",
    [cl("c1", "pitch in degrees (0, 15, 30, 45, -20 and 60) on an eave along the x axis, rising to the left, with the elevation at a point 3 m in from the eave and the normal", "plane",
        [mk("plane", "%g degrees" % d, [0, 0, 5, 0, 3.0, 0, d, 0, 1, 1.0, 3.0]) for d in (0, 15, 30, 45, -20, 60)]),
     cl("c2", "pitch in percent (0, 25, 100 and -50) and as rise over run (1 over 2, 3 over 4, -1 over 4) with the same eave", "plane",
        [mk("plane", "%g percent" % p, [0, 0, 5, 0, 3.0, 1, p, 0, 1, 2.0, 2.5]) for p in (0, 25, 100, -50)] + [mk("plane", "rise %g run %g" % r, [0, 0, 5, 0, 3.0, 2, r[0], r[1], 1, 2.0, 2.5]) for r in ((1, 2), (3, 4), (-1, 4))]),
     cl("c3", "pitch from two elevations: the eave height and a clicked height 1.2 higher at 2.4 m, one lower, and rising to the right of a slanted eave", "plane",
        [mk("plane", "clicked 1.2 higher", [0, 0, 5, 0, 3.0, 3, 1.2, 2.4, 1, 1.0, 1.0]), mk("plane", "clicked lower", [0, 0, 5, 0, 3.0, 3, -0.6, 2.4, 1, 1.0, 1.0]),
         mk("plane", "right of a slanted eave", [1, 1, 4, 5, 2.5, 0, 35, 0, 0, 3.0, 2.0]), mk("plane", "left of a slanted eave", [1, 1, 4, 5, 2.5, 0, 35, 0, 1, 3.0, 2.0]), mk("plane", "reversed eave rising left", [5, 0, 0, 0, 3.0, 0, 30, 0, 1, 2.0, -2.0]),
         mk("plane", "rise 0.25 run 0.5", [0, 0, 5, 0, 3.0, 2, 0.25, 0.5, 1, 1.0, 1.0]), steep("pitch 5e-10 under vertical", 5e-10, 1e-5),
         steep("pitch 5e-12 under vertical", 5e-12, 5e-4), mk("plane", "eave half a metre long", [0, 0, 0.5, 0, 3.0, 0, 30, 0, 1, 1.0, 1.0]), mk("plane", "eave one metre long", [0, 0, 1, 0, 3.0, 0, 30, 0, 1, 0.5, 0.5])]),
     cl("c4", "refusals: a pitch of 90 degrees, one of 89.9 degrees accepted, a run of 0 or less, and coincident eave points", "plane",
        [mk("plane", "90 degrees", [0, 0, 5, 0, 3.0, 0, 90, 0, 1, 1, 1]), mk("plane", "89.9 degrees", [0, 0, 5, 0, 3.0, 0, 89.9, 0, 1, 1, 1]), mk("plane", "zero run", [0, 0, 5, 0, 3.0, 2, 1, 0, 1, 1, 1]),
         mk("plane", "negative run", [0, 0, 5, 0, 3.0, 2, 1, -1, 1, 1, 1]), mk("plane", "coincident eave", [2, 2, 2, 2, 3.0, 0, 30, 0, 1, 1, 1]), mk("plane", "elevation distance zero", [0, 0, 5, 0, 3.0, 3, 1, 0, 1, 1, 1]), mk("plane", "rise 0 run 0", [0, 0, 5, 0, 3.0, 2, 0, 0, 1, 1, 1])])])
# ---- zone
row("D8-ARCHICAD-CENSUS-0123", "ZoneReducedArea", "Zone Reduced Area", "ZoneAreaUnderLowCeilings",
    "Zone reduced area (kernel ZoneAreaUnderLowCeilings): for a zone polygon under a sloping ceiling h = h0 + gx x + gy y, the area where the ceiling is lower than a first limit counts with the fraction 1 - p1 of its value and, with a second lower limit, the area under that lower limit with 1 - p2 (the two limits taken in descending order whatever the order given); the counted area is the full area less p1 times the area between the limits less p2 times the area under the lower limit.",
    "reduction rules per country, the choice between the manual and the reduced area, openings, the area of wall thickness and the interface that sets the limits",
    [cl("c1", "a 4 by 5 rectangle under a ceiling rising along x from 1.0 at the first edge by 0.5 per metre, with one limit 1.5 and a reduction of 0.5, then 1.0 and 0.0, 2.0 and 1.0, 0.9 (none low) and 10 (all low)", "lowceil",
        [mk("lowceil", "limit %g pct %g" % (l, p), [1.0, 0.5, 0.0, l, p, 0, 0, 0, 0, 0, 4, 0, 4, 5, 0, 5]) for l, p in ((1.5, 0.5), (1.0, 0.0), (2.0, 1.0), (0.9, 0.5), (10.0, 0.5))]),
     cl("c2", "two limits (1.5 with 0.5 and 1.2 with 1.0), the limits given in the opposite order, and a lower limit equal to the upper", "lowceil",
        [mk("lowceil", "two limits", [1.0, 0.5, 0.0, 1.5, 0.5, 1, 1.2, 1.0, 0, 0, 4, 0, 4, 5, 0, 5]), mk("lowceil", "limits swapped", [1.0, 0.5, 0.0, 1.2, 1.0, 1, 1.5, 0.5, 0, 0, 4, 0, 4, 5, 0, 5]),
         mk("lowceil", "equal limits", [1.0, 0.5, 0.0, 1.5, 0.5, 1, 1.5, 0.8, 0, 0, 4, 0, 4, 5, 0, 5])]),
     cl("c3", "a ceiling that falls in both directions over a triangle and a pentagon, and a flat ceiling below and above the limit", "lowceil",
        [mk("lowceil", "triangle two slopes", [2.0, -0.1, 0.2, 1.5, 0.5, 1, 1.0, 1.0, 0, 0, 6, 0, 0, 5]), mk("lowceil", "pentagon", [0.8, 0.3, 0.1, 1.5, 0.5, 1, 1.0, 1.0, 0, 0, 5, 0, 6, 3, 3, 6, 0, 4]),
         mk("lowceil", "flat low", [1.0, 0.0, 0.0, 1.5, 0.25, 0, 0, 0, 0, 0, 3, 0, 3, 3, 0, 3]), mk("lowceil", "flat high", [2.0, 0.0, 0.0, 1.5, 0.25, 0, 0, 0, 0, 0, 3, 0, 3, 3, 0, 3]),
         mk("lowceil", "rectangle away from the origin", [1.0, 0.5, 0.0, 1.5, 0.5, 0, 0, 0, 1, 2, 5, 2, 5, 7, 1, 7]), mk("lowceil", "triangle away from the origin", [1.0, 0.2, 0.1, 1.5, 0.5, 1, 1.2, 1.0, 2, 1, 6, 1, 3, 5]),
         mk("lowceil", "clockwise polygon", [1.0, 0.5, 0.0, 1.5, 0.5, 0, 0, 0, 0, 0, 0, 5, 4, 5, 4, 0])])])
# ---- curtain
row("D8-REVIT-CENSUS-0131", "GridLineAllSegments", "Place Grid Line: All Segments", "CurtainGridLines",
    "Curtain grid at a fixed distance (kernel CurtainGridLines, rule fixed distance): grid lines are placed across the whole length at the pattern reference plus whole multiples of the distance, the reference being the start plus the offset (beginning justification), the end less the offset (end) or the middle plus the offset (centre); only lines strictly inside the length are kept, each leans from base to top by height times tan of the angle, and the panels are the widths between the ends and the lines; a length, distance or angle outside range is refused, as is a layout of more than a million segments (exactly a million is accepted; that limit is a limit of this kernel, not a fact of any specification).",
    "grid lines placed on picked segments only, the all-except-picked variants, the effect on mullions and the interface that places a line",
    [cl("c1", "beginning justification: distance 1.0 on length 4.5, distance 1.5 on 4.5 (a line exactly one distance from the far end is not kept), offset 0.3 and 1.2", "grid",
        [mk("grid", "distance 1 length 4.5", [4.5, 3.0, 1, 1.0, 0, 0.0, 0.0]), mk("grid", "distance 1.5 length 4.5", [4.5, 3.0, 1, 1.5, 0, 0.0, 0.0]), mk("grid", "offset 0.3", [4.5, 3.0, 1, 1.0, 0, 0.3, 0.0]),
         mk("grid", "offset 1.2 over the distance", [4.5, 3.0, 1, 1.0, 0, 1.2, 0.0]),
         mk("grid", "negative offset -3 from the beginning, length 10 distance 2", [10.0, 3.0, 1, 2.0, 0, -3.0, 0.0]), mk("grid", "negative offset -0.5 from the beginning, length 4.5", [4.5, 3.0, 1, 1.0, 0, -0.5, 0.0]), mk("grid", "distance over length", [4.5, 3.0, 1, 5.0, 0, 0.0, 0.0])]),
     cl("c2", "end and centre justification: distance 1.0 with offsets 0 and 0.3 from the end, and from the middle of lengths 4.5 and 5.0", "grid",
        [mk("grid", "distance 0.5 beginning", [4.5, 3.0, 1, 0.5, 0, 0.0, 0.0]), mk("grid", "distance 0.5 centre", [4.5, 3.0, 1, 0.5, 1, 0.1, 0.0]), mk("grid", "distance 0.5 end", [4.5, 3.0, 1, 0.5, 2, 0.1, 0.0]),
         mk("grid", "negative offset -3 from the end, length 10 distance 2", [10.0, 3.0, 1, 2.0, 2, -3.0, 0.0]), mk("grid", "negative offset -3 from the middle, length 10 distance 2", [10.0, 3.0, 1, 2.0, 1, -3.0, 0.0]),
         mk("grid", "end offset 0", [4.5, 3.0, 1, 1.0, 2, 0.0, 0.0]), mk("grid", "end offset 0.3", [4.5, 3.0, 1, 1.0, 2, 0.3, 0.0]), mk("grid", "centre offset 0 length 4.5", [4.5, 3.0, 1, 1.0, 1, 0.0, 0.0]),
         mk("grid", "centre offset 0 length 5", [5.0, 3.0, 1, 1.0, 1, 0.0, 0.0]), mk("grid", "centre offset 0.25", [5.0, 3.0, 1, 1.0, 1, 0.25, 0.0])]),
     cl("c3", "leaning lines: angle 10, -10 and 45 degrees with height 3, and a height of 0", "grid",
        [mk("grid", "angle 10", [4.5, 3.0, 1, 1.5, 0, 0.0, 10.0]), mk("grid", "angle -10", [4.5, 3.0, 1, 1.5, 0, 0.0, -10.0]), mk("grid", "angle 45", [4.5, 3.0, 1, 1.5, 0, 0.0, 45.0]), mk("grid", "height 0", [4.5, 0.0, 1, 1.5, 0, 0.0, 30.0])]),
     cl("c4", "the lines at the ends are dropped (a line within 1e-9 of an end) and refusals: length 0, negative height, distance 0, angle 90 and -90", "grid",
        [mk("grid", "line at 2e-9 from the end", [3.0 + 2e-9, 3.0, 1, 1.0, 0, 0.0, 0.0]), mk("grid", "line at 5e-10 from the end", [3.0 + 5e-10, 3.0, 1, 1.0, 0, 0.0, 0.0]), mk("grid", "line at 5e-10 before the end", [3.0 - 5e-10, 3.0, 1, 1.0, 0, 0.0, 0.0]),
         mk("grid", "offset exactly on the end tolerance", [3.0, 3.0, 1, 1.0, 0, 1e-9, 0.0]), mk("grid", "offset 1.2e-9 (kept)", [3.0, 3.0, 1, 1.0, 0, 1.2e-9, 0.0]), mk("grid", "offset 1.5e-9 (kept)", [3.0, 3.0, 1, 1.0, 0, 1.5e-9, 0.0]), mk("grid", "offset 9e-10 (dropped)", [3.0, 3.0, 1, 1.0, 0, 9e-10, 0.0]),
          mk("grid", "line at 1.2e-9 from the end (kept)", [3.0 + 1.2e-9, 3.0, 1, 1.0, 0, 0.0, 0.0]), mk("grid", "line at 1.5e-9 from the end (kept)", [3.0 + 1.5e-9, 3.0, 1, 1.0, 0, 0.0, 0.0]), mk("grid", "line at 9e-10 from the end (dropped)", [3.0 + 9e-10, 3.0, 1, 1.0, 0, 0.0, 0.0]), mk("grid", "line exactly on the far end tolerance", [2.0 + 1e-9, 3.0, 1, 1.0, 0, 0.0, 0.0]),
         mk("grid", "length 0", [0.0, 3.0, 1, 1.0, 0, 0.0, 0.0]), mk("grid", "negative height", [4.5, -1.0, 1, 1.0, 0, 0.0, 0.0]), mk("grid", "distance 0", [4.5, 3.0, 1, 0.0, 0, 0.0, 0.0]), mk("grid", "distance negative", [4.5, 3.0, 1, -1.0, 0, 0.0, 0.0]),
         mk("grid", "angle 90", [4.5, 3.0, 1, 1.0, 0, 0.0, 90.0]), mk("grid", "angle -90", [4.5, 3.0, 1, 1.0, 0, 0.0, -90.0])]),
     cl("c5", "a large length and distance: length 1e4 with distance 1e3", "grid",
        [mk("grid", "length 1e4 distance 1e3", [1e4, 3.0, 1, 1e3, 0, 0.0, 0.0])]),
     cl("c6", "the limit of a million segments (only the number of interior lines is compared)", "gridcount",
        [mk("gridcount", "exactly a million segments", [1e6, 0.0, 1, 1.0, 0, 0.0, 0.0]), mk("gridcount", "a million segments and one more length", [1e6 + 1.0, 0.0, 1, 1.0, 0, 0.0, 0.0]),
         mk("gridcount", "one and a half million segments", [1.5e6, 0.0, 1, 1.0, 0, 0.0, 0.0])])])
row("D8-ARCHICAD-CENSUS-0142", "DivisionFrame", "Division Frame", "CurtainGridLines",
    "Division frames of a curtain wall (kernel CurtainGridLines, rule largest spacing and rule number of panels): the interior frames are at the grid lines, a largest panel width m dividing a length L into the fewest equal panels no wider than m (a quotient within 1e-9 of a whole number counting as that number) and a panel count n into n equal panels, so n - 1 interior frames, none for one panel; a leaning grid shifts each frame top by height times tan of the angle; a spacing or count out of range is refused, as is a layout of more than a million panels (exactly a million is accepted; that limit is a limit of this kernel, not a fact of any specification).",
    "frames at the outer edge, custom frames, frame profiles and the interface that defines the scheme",
    [cl("c1", "largest spacing 1.2 on lengths 1.0, 1.2, 3.0, 3.6 and 6.1", "grid", [mk("grid", "length %g spacing 1.2" % L, [L, 3.0, 3, 1.2, 0, 0.0, 0.0]) for L in (1.0, 1.2, 3.0, 3.6, 6.1)]),
     cl("c2", "the quotient snap: 0.6 over 0.2 style quotients (length 0.6 spacing 0.2, 1.8 over 0.6, 3.3 over 1.1) and one clearly above a whole number", "grid",
        [mk("grid", "2.1 over 0.7 (a quotient just above 3)", [2.1, 3.0, 3, 0.7, 0, 0.0, 0.0]), mk("grid", "3.0000005 over 1.0", [3.0000005, 3.0, 3, 1.0, 0, 0.0, 0.0]), mk("grid", "1.0000000015 over 1.0", [1.0000000015, 3.0, 3, 1.0, 0, 0.0, 0.0]),
         mk("grid", "0.6 over 0.2", [0.6, 3.0, 3, 0.2, 0, 0.0, 0.0]), mk("grid", "1.8 over 0.6", [1.8, 3.0, 3, 0.6, 0, 0.0, 0.0]), mk("grid", "3.3 over 1.1", [3.3, 3.0, 3, 1.1, 0, 0.0, 0.0]), mk("grid", "3.00001 over 1.0", [3.00001, 3.0, 3, 1.0, 0, 0.0, 0.0])]),
     cl("c3", "a number of panels: 1, 2, 3 and 8 on length 5.0, and a leaning grid of 4 panels at 20 degrees", "grid",
        [mk("grid", "%d panels" % n, [5.0, 3.0, 2, n, 0, 0.0, 0.0]) for n in (1, 2, 3, 8)] + [mk("grid", "4 panels at 20 degrees", [5.0, 3.0, 2, 4, 0, 0.0, 20.0])]),
     cl("c4", "refusals: a spacing of 0 and a negative spacing, a panel count of 0, 2.5 and negative", "grid",
        [mk("grid", "spacing 0", [5.0, 3.0, 3, 0.0, 0, 0.0, 0.0]), mk("grid", "spacing negative", [5.0, 3.0, 3, -1.0, 0, 0.0, 0.0]), mk("grid", "count 0", [5.0, 3.0, 2, 0.0, 0, 0.0, 0.0]),
         mk("grid", "count 2.5", [5.0, 3.0, 2, 2.5, 0, 0.0, 0.0]), mk("grid", "count negative", [5.0, 3.0, 2, -2.0, 0, 0.0, 0.0])]),
     cl("c5", "large values: a length 1e4 with largest spacing 1e3, a length 1000.0000005 with spacing 1.0 (within the snap tolerance of 1000 panels)", "grid",
        [mk("grid", "length 1e4 spacing 1e3", [1e4, 3.0, 3, 1e3, 0, 0.0, 0.0]), mk("grid", "length 1000.0000005 spacing 1", [1000.0000005, 3.0, 3, 1.0, 0, 0.0, 0.0])]),
     cl("c6", "the kernel's own limit of a million panels (only the number of interior lines is compared): a million panels from a spacing or from a count is accepted, more are refused", "gridcount",
        [mk("gridcount", "a million panels by spacing", [1e6, 0.0, 3, 1.0, 0, 0.0, 0.0]), mk("gridcount", "one and a half million panels by spacing", [1.5e6, 0.0, 3, 1.0, 0, 0.0, 0.0]),
         mk("gridcount", "a million panels and a half by spacing (quotient 1000000.5)", [1000000.5, 0.0, 3, 1.0, 0, 0.0, 0.0]), mk("gridcount", "a million and one panels by spacing", [1000001.0, 0.0, 3, 1.0, 0, 0.0, 0.0]),
         mk("gridcount", "a million panels by count", [5.0, 0.0, 2, 1e6, 0, 0.0, 0.0]), mk("gridcount", "a million and one panels by count", [5.0, 0.0, 2, 1000001.0, 0, 0.0, 0.0]),
         mk("gridcount", "one and a half million panels by count", [5.0, 0.0, 2, 1.5e6, 0, 0.0, 0.0])])])
row("D8-ARCHICAD-CENSUS-0139", "MullionSpacing", "Mullion", "CurtainGridMinSpacing",
    "Mullion layout of a curtain wall (kernel CurtainGridMinSpacing): the vertical frames divide the length into as many equal panels as fit with each panel at least the minimum spacing wide (never fewer than one panel; a quotient within 1e-9 of a whole number counting as that number), so the interior frames are at length times k over the count; a lean angle shifts the top of every frame by height times tan of the angle; a spacing that is not positive, a length that is not positive or an angle outside minus 90 to 90 is refused.",
    "the mullion profile, join conditions at corners, mullion type and the interface that sets the spacing",
    [cl("c1", "minimum spacing 1.0 on lengths 0.5, 1.0, 2.9, 3.0, 4.7 and 10.0", "minspace", [mk("minspace", "length %g" % L, [L, 3.0, 1.0, 0.0]) for L in (0.5, 1.0, 2.9, 3.0, 4.7, 10.0)]),
     cl("c2", "the snap of a quotient near a whole number: 0.9 over 0.3, 2.1 over 0.7, 3 minus 5e-10 over 1 and 3 minus 5e-8 over 1", "minspace",
        [mk("minspace", "0.9 over 0.3", [0.9, 3.0, 0.3, 0.0]), mk("minspace", "2.1 over 0.7", [2.1, 3.0, 0.7, 0.0]), mk("minspace", "3 minus 5e-10", [3.0 - 5e-10, 3.0, 1.0, 0.0]), mk("minspace", "3 minus 1.5e-9", [3.0 - 1.5e-9, 3.0, 1.0, 0.0]), mk("minspace", "3 minus 5e-8", [3.0 - 5e-8, 3.0, 1.0, 0.0])]),
     cl("c3", "leaning frames: 15 and -15 degrees on 3 m height", "minspace", [mk("minspace", "15 degrees", [4.0, 3.0, 1.0, 15.0]), mk("minspace", "-15 degrees", [4.0, 3.0, 1.0, -15.0])]),
     cl("c4", "refusals: spacing 0 and negative, length 0 and negative, angle 90 and -90", "minspace",
        [mk("minspace", "spacing 0", [4.0, 3.0, 0.0, 0.0]), mk("minspace", "spacing negative", [4.0, 3.0, -1.0, 0.0]), mk("minspace", "length 0", [0.0, 3.0, 1.0, 0.0]), mk("minspace", "length negative", [-4.0, 3.0, 1.0, 0.0]),
         mk("minspace", "angle 90", [4.0, 3.0, 1.0, 90.0]), mk("minspace", "angle -90", [4.0, 3.0, 1.0, -90.0])])])
row("D8-ARCHICAD-CENSUS-0140", "TransomSpacing", "Transom", "CurtainGridLines",
    "Transoms of a curtain wall (kernel CurtainGridLines applied along the wall height): the horizontal frames divide the height into equal bands by a number of panels or by a largest band height, at the heights height times k over the count, the fewest equal bands no taller than the largest being used (a quotient within 1e-9 of a whole number counting as that number); the bands are reported from the base up.",
    "transom profiles, offsets from the top, joins with mullions and the interface that sets the transoms",
    [cl("c1", "a wall 3.6 high divided into 2, 3 and 4 bands", "grid", [mk("grid", "%d bands" % n, [3.6, 0.0, 2, n, 0, 0.0, 0.0]) for n in (2, 3, 4)]),
     cl("c2", "a largest band 1.0 on heights 2.0, 2.5, 3.0 and 3.7, and 0.9 over 0.3 style quotients", "grid", [mk("grid", "height %g band 1.0" % h, [h, 0.0, 3, 1.0, 0, 0.0, 0.0]) for h in (2.0, 2.5, 3.0, 3.7)] + [mk("grid", "0.9 high band 0.3", [0.9, 0.0, 3, 0.3, 0, 0.0, 0.0])]),
     cl("c4", "the snap of the quotient to a whole number is pinned on both sides: 2.1 over 0.7 (a quotient of 3.0000000000000004) gives 3 bands, a quotient 2e-9 above a whole number (3.000000002 over 1.0, inside 1e-9 times the quotient) gives 3 bands, 4e-9 above (outside) and 3.000001 over 1.0 give 4, and the tolerance grows with the quotient (1000.0000005 over 1.0 gives 1000, 1000.000002 over 1.0 gives 1001; only the number of frames is compared there)", "grid",
        [mk("grid", "2.1 high band 0.7", [2.1, 0.0, 3, 0.7, 0, 0.0, 0.0]), mk("grid", "3.000000002 high band 1.0", [3.000000002, 0.0, 3, 1.0, 0, 0.0, 0.0]),
         mk("grid", "3.000000004 high band 1.0", [3.000000004, 0.0, 3, 1.0, 0, 0.0, 0.0]), mk("grid", "3.000001 high band 1.0", [3.000001, 0.0, 3, 1.0, 0, 0.0, 0.0]),
         mk("grid", "0.6 high band 0.2", [0.6, 0.0, 3, 0.2, 0, 0.0, 0.0]), mk("grid", "1.0000000015 high band 1.0", [1.0000000015, 0.0, 3, 1.0, 0, 0.0, 0.0])]),
     cl("c5", "the snap tolerance scales with the quotient", "gridcount",
        [mk("gridcount", "1000.0000005 high band 1.0", [1000.0000005, 0.0, 3, 1.0, 0, 0.0, 0.0]), mk("gridcount", "1000.000002 high band 1.0", [1000.000002, 0.0, 3, 1.0, 0, 0.0, 0.0])]),
     cl("c3", "a band wider than the wall leaves one band and no frame; a band of 0 is refused", "grid", [mk("grid", "band above height", [2.0, 0.0, 3, 5.0, 0, 0.0, 0.0]), mk("grid", "band 0", [2.0, 0.0, 3, 0.0, 0, 0.0, 0.0])])])
# ---- layers
row("D8-REVIT-CENSUS-0073", "CompoundCeiling", "Compound Ceiling", "StackAtPoint",
    "Compound ceiling build-up (kernel StackAtPoint): the layers of a ceiling are listed from the underside up, each starting at the top of the one below it from the base elevation; exactly one layer is flagged as variable and its thickness changes by the shift of the top surface while the layers above it move with it and the others keep their thickness; the total is the sum of the thicknesses; a build-up with no or several variable layers, or a variable layer that would get negative thickness (more than 1e-12 below zero), is refused.",
    "layer functions and materials, the pattern of the ceiling, the grid and the interface that edits the layers",
    [cl("c1", "three layers 0.0125, 0.05 and 0.02 with the middle one variable: zero shift and shifts 0.01, -0.02 and 0.2, from the base elevations 2.4 and 0", "stack",
        [mk("stack", "zero shift", [2.4, 0.0, 0.0125, 0, 0.05, 1, 0.02, 0]), mk("stack", "shift 0.01", [2.4, 0.01, 0.0125, 0, 0.05, 1, 0.02, 0]), mk("stack", "shift -0.02", [2.4, -0.02, 0.0125, 0, 0.05, 1, 0.02, 0]),
         mk("stack", "shift 0.2", [0.0, 0.2, 0.0125, 0, 0.05, 1, 0.02, 0]), mk("stack", "first layer variable", [2.4, 0.03, 0.0125, 1, 0.05, 0, 0.02, 0]), mk("stack", "last layer variable", [2.4, 0.03, 0.0125, 0, 0.05, 0, 0.02, 1])]),
     cl("c2", "the variable layer reaching zero thickness exactly, 5e-13 below and 5e-12 below (refused)", "stack",
        [mk("stack", "exactly zero", [2.4, -0.05, 0.0125, 0, 0.05, 1, 0.02, 0]), mk("stack", "5e-13 below zero", [2.4, -0.05 - 5e-13, 0.0125, 0, 0.05, 1, 0.02, 0]), mk("stack", "5e-12 below zero", [2.4, -0.05 - 5e-12, 0.0125, 0, 0.05, 1, 0.02, 0]),
         mk("stack", "well below zero", [2.4, -0.1, 0.0125, 0, 0.05, 1, 0.02, 0])]),
     cl("c3", "no variable layer, two variable layers and an empty build-up are refused; a single layer that is variable is accepted", "stack",
        [mk("stack", "no variable layer", [2.4, 0.01, 0.0125, 0, 0.05, 0]), mk("stack", "two variable layers", [2.4, 0.01, 0.0125, 1, 0.05, 1]), mk("stack", "empty", [2.4, 0.01]), mk("stack", "single variable layer", [2.4, 0.01, 0.1, 1])])])


# ------------------------------------------------------------------------------------------------------------------------------ emit
SLUG = {"check": "Stair", "options": "Stair", "sector": "Sector", "posts": "Posts", "baluster": "Baluster", "plan": "Plan", "profile": "Profile", "toprail": "TopRail", "roof": "Roof",
        "plane": "Plane", "lowceil": "LowCeiling", "grid": "Grid", "minspace": "MinSpace",  "stack": "Stack", "treads": "Treads"}


def kname(kind):
    return "Run" + kind[0].upper() + kind[1:]


WITHDRAWN = {"D8-ARCHICAD-CENSUS-0139": "CurtainGridMinSpacing gate group 66.7 percent raw (10 of 30 survivors, all equivalent or single-double edges): below the 90 percent policy, row withdrawn"}


def emit():
    ROWS[:] = [r for r in ROWS if r["id"] not in WITHDRAWN]
    data = ["// GENERATED by tools/xo/family_harness/gen_censussixteen.py - do not edit; regenerate with the script.",
            "// Expected values come from the independent Python oracles in that script (closed forms, the standard maths module); nothing is taken from the code under test.",
            "#pragma once", "", '#include "../fam_censussixteen_support.h"', "", "namespace %s {" % NS, ""]
    tests = ["// GENERATED by tools/xo/family_harness/gen_censussixteen.py - do not edit; regenerate with the script.",
             "// One registered test per Register row; each runs only its own row's clauses from data/fam_censussixteen_data.h through fam_censussixteen_support.h.",
             '#include "data/fam_censussixteen_data.h"', '#include "fam_censussixteen_support.h"', '#include "test_registry.h"', ""]
    rows_out = []
    for r in ROWS:
        code = r["id"].split("-")
        short = code[1].lower() + code[3]
        clauses_out = []
        body = []
        ncases = 0
        for c in r["clauses"]:
            var = "k_%s_%s" % (short, c["id"])
            data.append("inline const std::vector<Case> %s = {" % var)
            for cs in c["cases"]:
                data.append('    {"%s", {%s}, {%s}, %s%s},' % (cs.label, ", ".join(lit(x) for x in cs.inp), ", ".join(lit(x) for x in cs.want), lit(cs.tol),
                                                  (", {%s}" % ", ".join(lit(x) for x in cs.tols)) if cs.tols else ", {}"))
            data.append("};")
            data.append("")
            ncases += len(c["cases"])
            body.append("  // clause: %s %s" % (r["id"], c["id"]))
            body.append('  %s::%s("%s", "%s", %s::%s);' % (NS, kname(c["kind"]), r["id"], c["id"], NS, var))
            clauses_out.append({"id": c["id"], "text": c["text"]})
        tests.append("D8_EXTRA_TEST(FamCensusSixteen%s) {" % r["test"])
        tests += body
        tests.append("}")
        tests.append("")
        rows_out.append({"id": r["id"], "test": "extra::FamCensusSixteen" + r["test"], "op": r["op"], "statement": r["statement"], "rest": r["rest"], "clauses": clauses_out, "cases": ncases,
                         "corpus": "tables of %d cases in tools/xo/family_harness/gen_censussixteen.py (independent closed-form oracle), grouped into %d clauses" % (ncases, len(clauses_out)),
                         "tolerance": {"class": "ABS", "threshold": "ABS 1e-10 times the larger of 1 and the largest expected value of the case; counts, flags and refusals exact"},
                         "split_id": None, "notes": None})
    data.append("}  // namespace %s" % NS)
    open(os.path.join(ROOT, "dino8-kernel/tests/extra/data/fam_censussixteen_data.h"), "w").write("\n".join(data) + "\n")
    open(os.path.join(ROOT, "dino8-kernel/tests/extra/fam_censussixteen_tests.cpp"), "w").write("\n".join(tests) + "\n")
    # split ids and notes
    for k, ro in enumerate(rows_out):
        prog = "REVIT" if "REVIT" in ro["id"] else "ARCHICAD"
        ro["split_id"] = "D8-%s-SPLITB-%d" % (prog, 7601 + k)
        ro["notes"] = ("P2 census16 2026-12-30: census row rewritten into a measurable clause set and pinned by a table-driven family test (tests/extra/fam_censussixteen_tests.cpp, data from "
                       "tools/xo/family_harness/gen_censussixteen.py) of the kernel function(s) %s; statement narrowed to what the table pins; the part not pinned lives in %s; comparison with the "
                       "reference application's own results is not claimed." % (ro["op"], ro["split_id"]))
    json.dump(rows_out, open(os.path.join(ROOT, "tools/xo/family_harness/censussixteen_rows.json"), "w"), indent=1)
    print("rows %d cases %d" % (len(rows_out), sum(r["cases"] for r in rows_out)))


if __name__ == "__main__":
    emit()
