#!/usr/bin/env python3
"""Generator of the censusthirtynine family (Rhino procedural-texture census rows and Grasshopper graph-mapper census rows).

Writes dino8-kernel/tests/extra/data/fam_censusthirtynine_data.h, dino8-kernel/tests/extra/fam_censusthirtynine_tests.cpp and tools/xo/family_harness/censusthirtynine_rows.json.
The expected values come from the independent oracles below (closed forms, the published improved-noise algorithm of K. Perlin 2002, the public MurmurHash3 finaliser, the
quadratic formula for the conic); nothing calls the C++ under test. Standard library only.  Run from the repository root:  python3 tools/xo/family_harness/gen_censusthirtynine.py
"""
import json
import math
import os

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
NS = "fam_censusthirtynine"
TAU = 2.0 * math.pi
M32 = 0xFFFFFFFF


def lit(v):
    if isinstance(v, float) and math.isnan(v):
        return "NAN"
    if isinstance(v, float) and math.isinf(v):
        return "INFINITY" if v > 0 else "-INFINITY"
    return "%r" % float(v)


# ------------------------------------------------------------------------------------------------------------- oracles
PERM = [151, 160, 137, 91, 90, 15, 131, 13, 201, 95, 96, 53, 194, 233, 7, 225, 140, 36, 103, 30, 69, 142, 8, 99, 37, 240, 21, 10, 23, 190, 6, 148,
        247, 120, 234, 75, 0, 26, 197, 62, 94, 252, 219, 203, 117, 35, 11, 32, 57, 177, 33, 88, 237, 149, 56, 87, 174, 20, 125, 136, 171, 168, 68, 175,
        74, 165, 71, 134, 139, 48, 27, 166, 77, 146, 158, 231, 83, 111, 229, 122, 60, 211, 133, 230, 220, 105, 92, 41, 55, 46, 245, 40, 244, 102, 143, 54,
        65, 25, 63, 161, 1, 216, 80, 73, 209, 76, 132, 187, 208, 89, 18, 169, 200, 196, 135, 130, 116, 188, 159, 86, 164, 100, 109, 198, 173, 186, 3, 64,
        52, 217, 226, 250, 124, 123, 5, 202, 38, 147, 118, 126, 255, 82, 85, 212, 207, 206, 59, 227, 47, 16, 58, 17, 182, 189, 28, 42, 223, 183, 170, 213,
        119, 248, 152, 2, 44, 154, 163, 70, 221, 153, 101, 155, 167, 43, 172, 9, 129, 22, 39, 253, 19, 98, 108, 110, 79, 113, 224, 232, 178, 185, 112, 104,
        218, 246, 97, 228, 251, 34, 242, 193, 238, 210, 144, 12, 191, 179, 162, 241, 81, 51, 145, 235, 249, 14, 239, 107, 49, 192, 214, 31, 181, 199, 106, 157,
        184, 84, 204, 176, 115, 121, 50, 45, 127, 4, 150, 254, 138, 236, 205, 93, 222, 114, 67, 29, 24, 72, 243, 141, 128, 195, 78, 66, 215, 61, 156, 180]
P2 = PERM + PERM


def fade(t):
    return t * t * t * (t * (t * 6 - 15) + 10)


def lerp(t, a, b):
    return a + t * (b - a)


def grad(h, x, y, z):
    h &= 15
    u = x if h < 8 else y
    v = y if h < 4 else (x if h in (12, 14) else z)
    return (u if (h & 1) == 0 else -u) + (v if (h & 2) == 0 else -v)


def noise(x, y, z):
    X, Y, Z = int(math.floor(x)) & 255, int(math.floor(y)) & 255, int(math.floor(z)) & 255
    x -= math.floor(x)
    y -= math.floor(y)
    z -= math.floor(z)
    u, v, w = fade(x), fade(y), fade(z)
    A = P2[X] + Y
    AA = P2[A] + Z
    AB = P2[A + 1] + Z
    B = P2[X + 1] + Y
    BA = P2[B] + Z
    BB = P2[B + 1] + Z
    return lerp(w, lerp(v, lerp(u, grad(P2[AA], x, y, z), grad(P2[BA], x - 1, y, z)), lerp(u, grad(P2[AB], x, y - 1, z), grad(P2[BB], x - 1, y - 1, z))),
                lerp(v, lerp(u, grad(P2[AA + 1], x, y, z - 1), grad(P2[BA + 1], x - 1, y, z - 1)), lerp(u, grad(P2[AB + 1], x, y - 1, z - 1), grad(P2[BB + 1], x - 1, y - 1, z - 1))))


def fmix(h):
    h &= M32
    h ^= h >> 16
    h = (h * 0x85ebca6b) & M32
    h ^= h >> 13
    h = (h * 0xc2b2ae35) & M32
    h ^= h >> 16
    return h


def cell(ix, iy, iz, seed):
    h = seed & M32
    for c in (ix, iy, iz):
        h = fmix(h ^ (c & M32))
    return h / 4294967296.0


def octs(n):
    return min(max(int(n), 1), 16)


def o_add(i):
    s = [i[0] + i[3], i[1] + i[4], i[2] + i[5]]
    return [min(v, 1.0) for v in s] if i[6] else s


def o_expose(i):
    f = 1.0 if math.isnan(i[3]) else 2.0 ** i[3]
    return [i[0] * f, i[1] * f, i[2] * f]


def o_cell(i):
    return [cell(int(i[0]), int(i[1]), int(i[2]), int(i[3]))]


def clampcell(k):
    return max(-(1 << 62), min(1 << 62, k))


def cof(v, sc):
    c = v * sc
    return clampcell(math.floor(c)) if math.isfinite(c) else 0


def o_cellof(i):
    return [float(cof(i[0], i[1]))]


def o_noisetex(i):
    x, y, z, sc, seed = i
    return [cell(cof(x, sc), cof(y, sc), cof(z, sc), int(seed))]


BASE, SPECK = (0.2, 0.2, 0.2), (0.9, 0.8, 0.7)


def o_granite(i):
    x, y, z, sc, dens, seed = i
    v = cell(math.floor(x * sc), math.floor(y * sc), math.floor(z * sc), int(seed))
    return list(SPECK if v < dens else BASE)


def fbm(x, y, z, n, lac, gain):
    s = 0.0
    for k in range(octs(n)):
        s += gain ** k * noise(x * lac ** k, y * lac ** k, z * lac ** k)
    return s


def o_fbm(i):
    return [fbm(*i)]


def o_turb(i):
    x, y, z, n = i
    return [sum(abs(noise(x * 2 ** k, y * 2 ** k, z * 2 ** k)) / 2 ** k for k in range(octs(n)))]


def o_pmarble(i):
    x, y, z, f, st, n = i
    return [0.5 + 0.5 * math.sin(TAU * (f * x + st * fbm(x, y, z, n, 2.0, 0.5)))]


def o_waves(i):
    u, v, cu, cv, f, ph = i
    return [0.5 + 0.5 * math.sin(TAU * f * math.sqrt((u - cu) ** 2 + (v - cv) ** 2) + ph)]


def o_warp(i):
    u, v, a, f, ph = i
    return [u + a * math.sin(TAU * f * v + ph), v + a * math.sin(TAU * f * u + ph)]


def o_wood(i):
    x, y, z, ring, st = i
    r = ring * math.sqrt(x * x + z * z) + st * noise(x, y, z)
    return [r - math.floor(r)]


def o_grad(i):
    mode, u, v = int(i[0]), i[1], i[2]
    t = [u, v, 0.5 * (u + v), 2.0 * math.sqrt((u - 0.5) ** 2 + (v - 0.5) ** 2)][mode]
    t = min(max(t, 0.0), 1.0)
    return [i[3 + k] + (i[6 + k] - i[3 + k]) * t for k in range(3)] + [t]


def o_grid(i):
    u, v, cu, cv, lw = i
    w = min(max(lw, 0.0), 1.0) / 2.0
    fu, fv = u * max(cu, 1), v * max(cv, 1)
    du, dv = fu - math.floor(fu), fv - math.floor(fv)
    return [1.0 if (du <= w or du >= 1 - w or dv <= w or dv >= 1 - w) else 0.0]


def o_mask(i):
    r, g, b, m, th, inv = i
    above = (m >= th)
    ok = (not above) if inv else above
    return [r, g, b] if ok else [0.0, 0.0, 0.0]


def o_perturb(i):
    u, v, a, f = i
    return [u + a * noise(f * u, f * v, 0.37), v + a * noise(f * u, f * v, 0.81)]


def o_project(i):
    m, x, y, z = int(i[0]), i[1], i[2], i[3]
    if m == 0:
        return [x, y]
    if m == 1:
        return [x, z]
    if m == 2:
        return [y, z]
    if m == 3:
        return [math.atan2(y, x) / TAU + 0.5, z]
    r = math.sqrt(x * x + y * y + z * z)
    if r == 0:
        return [0.5, 0.5]
    return [math.atan2(y, x) / TAU + 0.5, 0.5 + math.asin(z / r) / math.pi]


def o_resample(i):
    u, v, su, sv, ou, ov, wrap = i
    a, b = su * u + ou, sv * v + ov
    if wrap:
        return [a - math.floor(a), b - math.floor(b)]
    return [min(max(a, 0.0), 1.0), min(max(b, 0.0), 1.0)]


BITMAP = [(1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.0, 0.0, 1.0), (1.0, 1.0, 0.0), (0.0, 1.0, 1.0), (1.0, 0.0, 1.0)]  # 3 wide, 2 high, row 0 first


def o_bitmap(i):
    u, v, wrap, variant = i[0], i[1], int(i[2]), int(i[3])
    if variant == 5:
        return [1.0, 1.0, 1.0]
    if variant != 0:
        return [0.0, 0.0, 0.0]
    w, h = 3, 2

    def pick(t, n):
        k = clampcell(math.floor(t * n)) if math.isfinite(t * n) else 0
        return k % n if wrap else min(max(k, 0), n - 1)
    return list(BITMAP[pick(v, h) * w + pick(u, w)])


KINDS = ["Bezier", "Conic", "Gaussian", "Linear", "Parabola", "Perlin", "Power", "Sinc", "Sine", "Sine Summation", "Square Root"]
NPAR = {"Bezier": 4, "Conic": 3, "Gaussian": 3, "Linear": 2, "Parabola": 3, "Perlin": 2, "Power": 1, "Sinc": 3, "Sine": 4, "Square Root": 0}


def bez_x(t, a, b):
    s = 1 - t
    return 3 * s * s * t * a + 3 * s * t * t * b + t ** 3


def o_mapper(i):
    kind, x, p = KINDS[int(i[0])], i[1], list(i[2:])
    if not all(math.isfinite(v) for v in [x] + p):
        return []
    if kind == "Sine Summation":
        if not p or len(p) % 3:
            return []
    elif len(p) != NPAR[kind]:
        return []
    if kind == "Linear":
        return [p[0] * x + p[1]]
    if kind == "Parabola":
        return [p[0] * (x - p[1]) ** 2 + p[2]]
    if kind == "Power":
        return [max(x, 0.0) ** p[0]]
    if kind == "Square Root":
        return [math.sqrt(max(x, 0.0))]
    if kind == "Sine":
        return [p[3] + p[0] * math.sin(TAU * p[1] * x + p[2])]
    if kind == "Sine Summation":
        return [sum(p[k] * math.sin(TAU * p[k + 1] * x + p[k + 2]) for k in range(0, len(p), 3))]
    if kind == "Sinc":
        u = math.pi * p[1] * (x - p[2])
        return [p[0] if u == 0 else p[0] * math.sin(u) / u]
    if kind == "Gaussian":
        if not p[2] > 0:
            return []
        return [p[0] * math.exp(-((x - p[1]) ** 2) / (2 * p[2] ** 2))]
    if kind == "Perlin":
        return [0.5 + 0.5 * noise(p[0] * x + p[1], 0.5, 0.5)]
    xc = min(max(x, 0.0), 1.0)
    if kind == "Bezier":
        if not (0 <= p[0] <= 1 and 0 <= p[2] <= 1):
            return []
        lo, hi = 0.0, 1.0
        for _ in range(200):
            mid = (lo + hi) / 2
            if bez_x(mid, p[0], p[2]) < xc:
                lo = mid
            else:
                hi = mid
        t = (lo + hi) / 2
        return [bez_x(t, p[1], p[3])]
    cx, cy, w = p  # conic: solve the quadratic x D(t) = N(t) in closed form
    if not (0 <= cx <= 1) or not w > 0:
        return []
    a = xc * (2 - 2 * w) - (1 - 2 * w * cx)
    b = xc * (2 * w - 2) - 2 * w * cx
    c = xc
    if abs(a) < 1e-14:
        t = -c / b
    else:
        disc = max(b * b - 4 * a * c, 0.0)
        cands = [(-b + math.sqrt(disc)) / (2 * a), (-b - math.sqrt(disc)) / (2 * a)]
        t = [r for r in cands if -1e-12 <= r <= 1 + 1e-12][0]
    t = min(max(t, 0.0), 1.0)
    D = 1 + (2 * w - 2) * t + (2 - 2 * w) * t * t
    return [(2 * w * cy * t + (1 - 2 * w * cy) * t * t) / D]


ORACLE = {"add": o_add, "expose": o_expose, "cell": o_cell, "cellof": o_cellof, "noisetex": o_noisetex, "granite": o_granite, "fbm": o_fbm, "turb": o_turb, "pmarble": o_pmarble, "waves": o_waves,
          "warp": o_warp, "wood": o_wood, "grad": o_grad, "grid": o_grid, "mask": o_mask, "perturb": o_perturb, "project": o_project, "resample": o_resample, "bitmap": o_bitmap,
          "mapper": o_mapper}

# ------------------------------------------------------------------------------------------------------------- cases


class Case:
    def __init__(self, kind, label, inp, tol):
        self.kind, self.label, self.inp, self.tol = kind, label, list(inp), tol
        self.want = ORACLE[kind](self.inp)


class Parse:
    def __init__(self, label, text, index):
        self.kind, self.label, self.text, self.index = "parse", label, text, index


def mk(kind, label, inp, tol=1e-10):
    return Case(kind, label, inp, tol)


ROWS = []


def row(rid, test, op, statement, rest, clauses):
    ROWS.append({"id": rid, "test": test, "op": op, "statement": statement, "rest": rest, "clauses": clauses})


def cl(cid, text, kind, cases):
    return {"id": cid, "text": text, "kind": kind, "cases": cases}


# a deterministic scatter of points (a linear congruential generator, not the language's random module, so the table never depends on the Python version)
_state = [39]


def rnd(lo, hi):
    _state[0] = (_state[0] * 1103515245 + 12345) & 0x7FFFFFFF
    return lo + (hi - lo) * (_state[0] / float(0x7FFFFFFF))


def pts(n, lo, hi, dims=3):
    return [[round(rnd(lo, hi), 4) for _ in range(dims)] for _ in range(n)]


# ---- add and exposure
row("D8-RHINO-CENSUS-0501", "ProceduralAdd", "AddColours",
    "Add procedural texture (kernel AddColours): the colour of the texture is the sum of its two input colours channel by channel, optionally limited to at most 1 per channel; a sum below 1, including a negative one, is never changed by the limit.",
    "the texture editor panel, the preview, texture inputs that are images or other textures, and gamma handling of the inputs",
    [cl("c1", "the plain sum of two colours (0.1 0.2 0.3 and 0.4 0.5 0.6), of a colour with black and with a negative colour", "add",
        [mk("add", "two colours", [0.1, 0.2, 0.3, 0.4, 0.5, 0.6, 0]), mk("add", "with black", [0.3, 0.6, 0.9, 0, 0, 0, 0]), mk("add", "with a negative colour", [0.5, 0.5, 0.5, -0.8, -0.1, 0.2, 0]),
         mk("add", "sums above 1 stay without the limit", [0.9, 0.8, 0.7, 0.6, 0.5, 0.4, 0])]),
     cl("c2", "the limit: sums above 1 become 1 per channel, a sum of exactly 1 stays, a sum just below 1 and a negative sum are unchanged", "add",
        [mk("add", "all above", [0.9, 0.8, 0.7, 0.6, 0.5, 0.4, 1]), mk("add", "exactly one", [0.5, 0.25, 0.75, 0.5, 0.75, 0.25, 1]), mk("add", "just below one", [0.5, 0.5, 0.5, 0.4999, 0.4999, 0.4999, 1]),
         mk("add", "negative sum", [-0.5, -0.5, -0.5, -0.1, 0.1, 0.2, 1]), mk("add", "one channel above", [0.6, 0.1, 0.1, 0.6, 0.1, 0.1, 1])])])
row("D8-RHINO-CENSUS-0504", "ProceduralExposure", "ExposeColour",
    "Exposure procedural texture (kernel ExposeColour): the colour of the input texture is multiplied per channel by 2 to the power of the exposure in stops, so +1 stop doubles and -1 stop halves it; stops that are not a number count as 0.",
    "the texture editor panel, the preview, the range of the exposure control, tone mapping and what the exposure does to texture alpha",
    [cl("c1", "stops 0, 1, -1, 2, -3 and 0.5 on the colour 0.2 0.4 0.8", "expose",
        [mk("expose", "stops %g" % s, [0.2, 0.4, 0.8, s]) for s in (0.0, 1.0, -1.0, 2.0, -3.0, 0.5)]),
     cl("c2", "black stays black, a colour above 1 is not clipped, and stops that are not a number leave the colour as it is", "expose",
        [mk("expose", "black at +4 stops", [0, 0, 0, 4.0]), mk("expose", "above one at +1", [1.5, 2.0, 0.25, 1.0]), mk("expose", "not a number", [0.2, 0.4, 0.8, float("nan")]),
         mk("expose", "fractional minus", [1.0, 1.0, 1.0, -0.25])])])
# ---- cell noise, granite
row("D8-RHINO-CENSUS-0512", "ProceduralNoise", "CellNoise, NoiseTexture",
    "Noise procedural texture (kernel CellNoise, NoiseTexture): white noise that is constant on each cell of the grid floor(scale p) and takes one value in 0 up to (not including) 1 per cell, given by chaining the public MurmurHash3 finaliser over the seed and the three cell numbers (taken modulo 2^32); the same cell and seed always give the same value; a cell number beyond plus or minus 2^62 (a very large point or scale) saturates at that limit and a point or product that is not finite is cell 0.",
    "the texture editor panel, colour output and ramps, filtering and anti-aliasing of the noise, three dimensional versus surface mapping and the resemblance to the reference application's pattern",
    [cl("c1", "the value of fixed cells (0 0 0, 1 0 0, 0 1 0, 0 0 1, 5 -7 12, a large cell 123456789) with seeds 0, 1 and 4000000000, equal to the hash chain", "cell",
        [mk("cell", "cell %d %d %d seed %d" % c, list(c), 1e-14) for c in ((0, 0, 0, 0), (1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 1, 0), (5, -7, 12, 0), (0, 0, 0, 1), (5, -7, 12, 1), (123456789, 42, -9, 4000000000), (-1, -1, -1, 4000000000))]),
     cl("c2", "negative cell numbers are taken modulo 2^32: cell -1 gives the same value as cell 4294967295, and cell 2^32 + 3 the value of cell 3", "cell",
        [mk("cell", "minus one", [-1, 2, 3, 7], 1e-14), mk("cell", "2^32 minus one", [4294967295, 2, 3, 7], 1e-14), mk("cell", "2^32 plus 3", [4294967299, 0, 0, 5], 1e-14), mk("cell", "3", [3, 0, 0, 5], 1e-14)]),
     cl("c3", "the texture is constant over a cell and changes between cells: points inside cell 2 1 0 at scale 4, the cell border and the cell next to it", "noisetex",
        [mk("noisetex", "inside, low corner", [0.5, 0.25, 0.0, 4, 3], 1e-14), mk("noisetex", "inside, high corner", [0.7499, 0.4999, 0.2499, 4, 3], 1e-14), mk("noisetex", "next cell in x", [0.75, 0.25, 0.0, 4, 3], 1e-14),
         mk("noisetex", "next cell in y", [0.5, 0.5, 0.0, 4, 3], 1e-14), mk("noisetex", "next cell in z", [0.5, 0.25, 0.25, 4, 3], 1e-14), mk("noisetex", "negative point", [-0.1, -0.6, -0.3, 2, 3], 1e-14),
         mk("noisetex", "scale 1", [2.5, 1.5, 0.5, 1, 9], 1e-14), mk("noisetex", "not finite point reads cell 0", [float("nan"), 0.5, 0.5, 1, 9], 1e-14),
         mk("noisetex", "huge point saturates", [1e30, -1e30, 1e19, 1, 9], 1e-14), mk("noisetex", "huge scale saturates", [3.0, -3.0, 0.5, 1e300, 9], 1e-14), mk("noisetex", "just below the limit", [4611686018427387392.0, -4611686018427387392.0, 0.0, 1, 9], 1e-14),
         mk("noisetex", "between 2^62 and 2^63", [6e18, -6e18, 5e18, 1, 9], 1e-14), mk("noisetex", "at the limit", [4611686018427387904.0, -4611686018427387904.0, 0.0, 1, 9], 1e-14), mk("noisetex", "product overflows to infinity", [1e300, 1e300, 1e300, 1e300, 9], 1e-14)]),
     cl("c4", "the cell number of a point (floor of the point times the scale) is exact below the limit, saturates at plus and minus 2^62 on both sides of the limit and is 0 when the point or the product is not finite", "cellof",
        [mk("cellof", "ordinary %s" % t, [v, sc], 0.0) for t, v, sc in (("up", 3.7, 2.0), ("down", -3.7, 2.0), ("zero", 0.5, 1.0), ("minus zero side", -0.5, 1.0))] +
        [mk("cellof", "limit case %s" % t, [v, 1.0], 0.0) for t, v in (("huge", 1e30), ("huge negative", -1e30), ("exactly 2^62", 4611686018427387904.0), ("exactly minus 2^62", -4611686018427387904.0),
                                                                         ("just below", 4611686018427387392.0), ("just above minus", -4611686018427387392.0), ("between 2^62 and 2^63", 6e18), ("negative between", -6e18))] +
        [mk("cellof", "not finite %s" % t, [v, sc], 0.0) for t, v, sc in (("nan", float("nan"), 1.0), ("infinity", float("inf"), 1.0), ("minus infinity", -float("inf"), 1.0), ("product overflows", 1e300, 1e300), ("zero times infinity", 0.0, float("inf")))])])
row("D8-RHINO-CENSUS-0506", "ProceduralGranite", "GraniteColour",
    "Granite procedural texture (kernel GraniteColour): speckles by cell noise: a point takes the speck colour where the noise of its cell floor(scale p) is below the density and the base colour elsewhere, so a density of 0 gives no speck and a density of 1 every cell.",
    "the texture editor panel, speck size distribution, colour variation inside a speck, the resemblance to real granite and the reference application's pattern",
    [cl("c1", "a scatter of 24 points at scale 3 with density 0.5 and seed 11, where the speck cells and the base cells both occur", "granite",
        [mk("granite", "point %d" % k, [p[0], p[1], p[2], 3, 0.5, 11], 1e-14) for k, p in enumerate(pts(24, -4, 4))]),
     cl("c2", "density 0 gives the base colour and density 1 and above the speck colour everywhere on 6 points; density just above and just below the value of one cell", "granite",
        [mk("granite", "density 0 point %d" % k, [p[0], p[1], p[2], 3, 0.0, 11], 1e-14) for k, p in enumerate(pts(6, -4, 4))] +
        [mk("granite", "density 1 point %d" % k, [p[0], p[1], p[2], 3, 1.0, 11], 1e-14) for k, p in enumerate(pts(6, -4, 4))] +
        [mk("granite", "density just above cell value", [0.5, 0.5, 0.5, 1, cell(0, 0, 0, 11) + 1e-9, 11], 1e-14), mk("granite", "density equal to cell value", [0.5, 0.5, 0.5, 1, cell(0, 0, 0, 11), 11], 1e-14),
         mk("granite", "density just below cell value", [0.5, 0.5, 0.5, 1, cell(0, 0, 0, 11) - 1e-9, 11], 1e-14)])])
# ---- fbm, turbulence, perlin marble
row("D8-RHINO-CENSUS-0505", "ProceduralFbm", "FbmValue",
    "Fbm procedural texture (kernel FbmValue): fractal noise as the sum over k = 0 .. n - 1 of gain^k times the improved Perlin noise (SIGGRAPH 2002) at lacunarity^k times the point, with the octave count n limited to 1 .. 16 (a count below 1 counts as 1, above 16 as 16).",
    "the texture editor panel, colour output, anti-aliasing and filtering, the exact appearance of the reference application's fbm and its parameter ranges",
    [cl("c1", "one octave equals the improved noise: 12 scattered points with 1 octave", "fbm", [mk("fbm", "1 octave point %d" % k, p + [1, 2.0, 0.5], 1e-12) for k, p in enumerate(pts(12, -9, 9))]),
     cl("c2", "four octaves with lacunarity 2 and gain 0.5, three octaves with lacunarity 3 and gain 0.7, over 12 scattered points", "fbm",
        [mk("fbm", "4 octaves point %d" % k, p + [4, 2.0, 0.5], 1e-12) for k, p in enumerate(pts(8, -9, 9))] + [mk("fbm", "3 octaves lac 3 point %d" % k, p + [3, 3.0, 0.7], 1e-12) for k, p in enumerate(pts(6, -9, 9))]),
     cl("c3", "the octave limit: 0 and -3 octaves count as 1, 16 and 40 octaves give the 16-octave sum, 15 gives a smaller sum", "fbm",
        [mk("fbm", "0 octaves", [1.3, 2.7, 0.4, 0, 2.0, 0.5], 1e-12), mk("fbm", "minus 3 octaves", [1.3, 2.7, 0.4, -3, 2.0, 0.5], 1e-12), mk("fbm", "1 octave", [1.3, 2.7, 0.4, 1, 2.0, 0.5], 1e-12),
         mk("fbm", "16 octaves", [1.3, 2.7, 0.4, 16, 1.1, 0.9], 1e-12), mk("fbm", "40 octaves", [1.3, 2.7, 0.4, 40, 1.1, 0.9], 1e-12), mk("fbm", "15 octaves", [1.3, 2.7, 0.4, 15, 1.1, 0.9], 1e-12),
         mk("fbm", "17 octaves", [1.3, 2.7, 0.4, 17, 1.1, 0.9], 1e-12)])])
row("D8-RHINO-CENSUS-0519", "ProceduralTurbulence", "TurbulenceValue",
    "Turbulence procedural texture (kernel TurbulenceValue): the sum over k = 0 .. n - 1 of the absolute improved Perlin noise at 2^k times the point, divided by 2^k, with the octave count limited to 1 .. 16; the value is never negative.",
    "the texture editor panel, colour output, filtering and the exact appearance and parameter ranges of the reference application's turbulence",
    [cl("c1", "one, two, four and eight octaves over 6 scattered points each", "turb", [mk("turb", "%d octaves point %d" % (n, k), p + [n], 1e-12) for n in (1, 2, 4, 8) for k, p in enumerate(pts(6, -9, 9))]),
     cl("c2", "the octave limit: 0 and -2 count as 1, 16 and 30 give the 16-octave sum", "turb",
        [mk("turb", "0 octaves", [0.7, 1.9, 2.2, 0], 1e-12), mk("turb", "minus 2 octaves", [0.7, 1.9, 2.2, -2], 1e-12), mk("turb", "1 octave", [0.7, 1.9, 2.2, 1], 1e-12), mk("turb", "16 octaves", [0.7, 1.9, 2.2, 16], 1e-12),
         mk("turb", "30 octaves", [0.7, 1.9, 2.2, 30], 1e-12), mk("turb", "17 octaves", [0.7, 1.9, 2.2, 17], 1e-12)])])
row("D8-RHINO-CENSUS-0513", "ProceduralPerlinMarble", "PerlinMarbleValue",
    "Perlin Marble procedural texture (kernel PerlinMarbleValue): the value 1/2 + 1/2 sin(2 pi (frequency x + strength F)) with F the fractal improved noise at the point (lacunarity 2, gain 1/2, the given octave count limited to 1 .. 16); with strength 0 the veins are straight bands across x and the value lies in 0 .. 1.",
    "the texture editor panel, vein and stone colours, anti-aliasing and the exact appearance of the reference application's marble",
    [cl("c1", "strength 0 gives straight bands: x = 0 gives 1/2, x = 0.25/f gives 1, x = 0.75/f gives 0 for frequency 2, whatever y and z are", "pmarble",
        [mk("pmarble", "x 0", [0.0, 3.3, 1.7, 2, 0, 4]), mk("pmarble", "x quarter period", [0.125, 3.3, 1.7, 2, 0, 4]), mk("pmarble", "x three quarter period", [0.375, -2.1, 5.5, 2, 0, 4]), mk("pmarble", "x 0.1", [0.1, 0.0, 0.0, 2, 0, 1])]),
     cl("c2", "strength 0.5 and 2 over 10 scattered points with 4 octaves, and strength 1 with 1 and 8 octaves", "pmarble",
        [mk("pmarble", "strength 0.5 point %d" % k, p + [1.5, 0.5, 4], 1e-12) for k, p in enumerate(pts(5, -6, 6))] + [mk("pmarble", "strength 2 point %d" % k, p + [1.5, 2.0, 4], 1e-12) for k, p in enumerate(pts(5, -6, 6))] +
        [mk("pmarble", "1 octave", [1.7, 0.9, 2.3, 1.0, 1.0, 1], 1e-12), mk("pmarble", "8 octaves", [1.7, 0.9, 2.3, 1.0, 1.0, 8], 1e-12), mk("pmarble", "0 octaves counts as 1", [1.7, 0.9, 2.3, 1.0, 1.0, 0], 1e-12)])])
# ---- waves and warper
row("D8-RHINO-CENSUS-0520", "ProceduralWaves", "WavesValue",
    "Waves procedural texture (kernel WavesValue): ripples around a centre (cu, cv): the value is 1/2 + 1/2 sin(2 pi frequency d + phase) with d the distance of the point from the centre, so it is 1/2 plus a sine of the distance and lies in 0 .. 1.",
    "the texture editor panel, wave types other than circular ripples, colour output, the size of the preview and the appearance of the reference application's waves",
    [cl("c1", "at the centre the value is 1/2 sin of the phase only: phase 0, 0.5 pi and 1 at centre (0.5, 0.5)", "waves",
        [mk("waves", "phase %g" % ph, [0.5, 0.5, 0.5, 0.5, 3.0, ph], 1e-12) for ph in (0.0, math.pi / 2, 1.0)]),
     cl("c2", "points at distance 0.1, 0.25, 0.3 and 0.45 from the centre in different directions with frequency 2.5 and 4 and phases 0 and 0.7", "waves",
        [mk("waves", "d %g f %g phase %g" % (d, f, ph), [0.3 + d * math.cos(1.1), 0.6 + d * math.sin(1.1), 0.3, 0.6, f, ph], 1e-12) for d in (0.1, 0.25, 0.3, 0.45) for f, ph in ((2.5, 0.0), (4.0, 0.7))] +
        [mk("waves", "off-centre centre, below zero coordinates", [-0.2, -0.4, 0.1, 0.3, 1.7, 0.2], 1e-12), mk("waves", "frequency 0", [0.9, 0.2, 0.1, 0.3, 0.0, 0.4], 1e-12)])])
row("D8-RHINO-CENSUS-0521", "ProceduralWaveWarper", "WaveWarp",
    "Wave Warper procedural texture (kernel WaveWarp): a texture point is moved sideways by a sine of its other coordinate: u' = u + amplitude sin(2 pi frequency v + phase), v' = v + amplitude sin(2 pi frequency u + phase); amplitude 0 leaves the point as it is.",
    "the texture editor panel, warping of a connected texture's pixels, filtering at the borders and the appearance of the reference application's warper",
    [cl("c1", "amplitude 0 returns the point; amplitude 0.05 with frequency 3 and phases 0, 0.5 and 2 on four points", "warp",
        [mk("warp", "amplitude 0", [0.3, 0.8, 0.0, 3.0, 0.5], 1e-12)] + [mk("warp", "phase %g point %d" % (ph, k), [p[0], p[1], 0.05, 3.0, ph], 1e-12) for ph in (0.0, 0.5, 2.0) for k, p in enumerate(pts(4, -1, 2, 2))]),
     cl("c2", "negative amplitude and frequency, and u and v that differ so that the two coordinates must use each other", "warp",
        [mk("warp", "negative amplitude", [0.2, 0.7, -0.1, 2.0, 0.3], 1e-12), mk("warp", "negative frequency", [0.2, 0.7, 0.1, -2.0, 0.3], 1e-12), mk("warp", "u 0 v 0.25 frequency 1", [0.0, 0.25, 0.2, 1.0, 0.0], 1e-12),
         mk("warp", "u 0.25 v 0 frequency 1", [0.25, 0.0, 0.2, 1.0, 0.0], 1e-12)])])
# ---- wood
row("D8-RHINO-CENSUS-0522", "ProceduralWood", "WoodValue",
    "Wood procedural texture (kernel WoodValue): growth rings around the y axis: r = ring scale times the distance of (x, z) from the axis plus strength times the improved noise at the point, and the value is the fractional part r - floor(r), 0 up to (not including) 1; with strength 0 the rings are cylinders, the value is the same along y and a ring step of 1/ring scale in distance repeats the value.",
    "the texture editor panel, ring and grain colours, ring irregularity controls other than strength and the appearance of the reference application's wood",
    [cl("c1", "strength 0: the value depends only on the distance from the axis, at (0.3, any, 0.4) with ring scale 2 and at five other points", "wood",
        [mk("wood", "distance 0.5 y 0", [0.3, 0.0, 0.4, 2.0, 0.0], 1e-12), mk("wood", "distance 0.5 y 9", [0.3, 9.0, 0.4, 2.0, 0.0], 1e-12), mk("wood", "distance 0.5 mirrored", [-0.4, 3.0, -0.3, 2.0, 0.0], 1e-12),
         mk("wood", "distance 1.35", [1.35, 0.0, 0.0, 2.0, 0.0], 1e-12), mk("wood", "distance 1.85 ring step later", [0.0, 0.0, 1.85, 2.0, 0.0], 1e-12), mk("wood", "on the axis", [0.0, 5.0, 0.0, 2.0, 0.0], 1e-12)]),
     cl("c2", "strength 0.4 and 1.5 over 8 scattered points with ring scale 3.7", "wood",
        [mk("wood", "strength 0.4 point %d" % k, [p[0], p[1], p[2], 3.7, 0.4], 1e-12) for k, p in enumerate(pts(4, -3, 3))] + [mk("wood", "strength 1.5 point %d" % k, [p[0], p[1], p[2], 3.7, 1.5], 1e-12) for k, p in enumerate(pts(4, -3, 3))] +
        [mk("wood", "negative strength", [0.8, 0.3, 1.1, 2.3, -0.6], 1e-12)])])
# ---- gradient
row("D8-RHINO-CENSUS-0507", "ProceduralGradient", "GradientColour, ParseGradientMode",
    "Gradient procedural texture (kernel GradientColour, GradientPosition, ParseGradientMode): a colour ramp between two colours whose position t is u (mode u), v (mode v), (u + v) / 2 (mode diagonal) or twice the distance from (1/2, 1/2) (mode radial), limited to 0 .. 1, the colour being a + (b - a) t per channel; the mode is read from its name and exactly the four names u, v, diagonal and radial are accepted, any other text being refused with a message that names it.",
    "the texture editor panel, ramps with more than two colour stops, interpolation in other colour spaces, the appearance of the reference application's gradient and undo of mode changes",
    [cl("c1", "the four modes at three points between red-brown (0.8 0.2 0.1) and blue (0.1 0.3 0.9), including a point outside the unit square that is limited", "grad",
        [mk("grad", "mode %d point %g %g" % (m, u, v), [m, u, v, 0.8, 0.2, 0.1, 0.1, 0.3, 0.9], 1e-12) for m in range(4) for u, v in ((0.25, 0.75), (0.6, 0.1), (1.4, -0.3))]),
     cl("c2", "the ends of the ramp: radial at the centre gives the first colour, at the corner (0 0) distance 0.7071 gives the second colour (limited), diagonal at (1 1) the second, u at 0 the first", "grad",
        [mk("grad", "radial centre", [3, 0.5, 0.5, 0.8, 0.2, 0.1, 0.1, 0.3, 0.9], 1e-12), mk("grad", "radial corner", [3, 0.0, 0.0, 0.8, 0.2, 0.1, 0.1, 0.3, 0.9], 1e-12), mk("grad", "radial half way", [3, 0.75, 0.5, 0.8, 0.2, 0.1, 0.1, 0.3, 0.9], 1e-12),
         mk("grad", "diagonal far corner", [2, 1.0, 1.0, 0.8, 0.2, 0.1, 0.1, 0.3, 0.9], 1e-12), mk("grad", "u at 0", [0, 0.0, 0.7, 0.8, 0.2, 0.1, 0.1, 0.3, 0.9], 1e-12), mk("grad", "v at 1", [1, 0.2, 1.0, 0.8, 0.2, 0.1, 0.1, 0.3, 0.9], 1e-12)]),
     cl("c3", "the four mode names are accepted and the mode that was read has the name that was typed; near misses are refused (capital letter, trailing space, abbreviation, empty, longer text)", "gradparse",
        [Parse("u", "u", 0), Parse("v", "v", 1), Parse("diagonal", "diagonal", 2), Parse("radial", "radial", 3), Parse("capital U", "U", -1), Parse("capital Radial", "Radial", -1), Parse("trailing space", "radial ", -1),
         Parse("abbreviation", "diag", -1), Parse("empty", "", -1), Parse("longer text", "diagonal2", -1), Parse("a different word", "linear", -1)])])
# ---- grid
row("D8-RHINO-CENSUS-0508", "ProceduralGrid", "GridValue",
    "Grid procedural texture (kernel GridValue): a line grid of cells_u by cells_v cells over the unit square (a count below 1 counts as 1), lines centred on the cell borders with the width given as a fraction of a cell limited to 0 .. 1; the value is 1 on a line (a point exactly half a width from a border is on the line) and 0 elsewhere, repeating with period 1 also for negative coordinates.",
    "the texture editor panel, line and background colours, line widths that differ per direction, anti-aliased lines and the appearance of the reference application's grid",
    [cl("c1", "4 by 4 cells with line width 0.5: on a border (u = 0.5), half a width after a border (exactly on the line, u = 0.5625) and just beyond (not on the line, u = 0.56251), likewise half a width before the next border", "grid",
        [mk("grid", "on a u border", [0.5, 0.4, 4, 4, 0.5], 0), mk("grid", "exactly half a width after", [0.5625, 0.4, 4, 4, 0.5], 0), mk("grid", "just beyond", [0.56251, 0.4, 4, 4, 0.5], 0),
         mk("grid", "exactly half a width before the next border", [0.6875, 0.4, 4, 4, 0.5], 0), mk("grid", "just before that", [0.68749, 0.4, 4, 4, 0.5], 0), mk("grid", "on a v border only", [0.4, 0.5, 4, 4, 0.5], 0),
         mk("grid", "inside a cell", [0.4, 0.4, 4, 4, 0.5], 0),
         mk("grid", "exactly half a width before the next v border", [0.4, 0.6875, 4, 4, 0.5], 0), mk("grid", "just before that in v", [0.4, 0.68749, 4, 4, 0.5], 0), mk("grid", "half a width after a v border", [0.4, 0.5625, 4, 4, 0.5], 0),
         mk("grid", "just beyond that in v", [0.4, 0.56251, 4, 4, 0.5], 0), mk("grid", "u and v both off the lines", [0.6, 0.6, 4, 4, 0.5], 0)]),
     cl("c2", "different counts per direction (2 by 5 cells), a count below 1 counted as 1, negative coordinates and a period of 1", "grid",
        [mk("grid", "2 by 5 on a v line", [0.3, 0.2, 2, 5, 0.1], 0), mk("grid", "2 by 5 on a u line", [0.5, 0.3, 2, 5, 0.1], 0), mk("grid", "2 by 5 inside", [0.3, 0.3, 2, 5, 0.1], 0), mk("grid", "count 0 counts as 1", [0.5, 0.5, 0, 0, 0.1], 0),
         mk("grid", "count 0 border at 1", [1.0, 0.5, 0, 0, 0.1], 0), mk("grid", "count -2 counts as 1", [0.3, 0.5, -2, 4, 0.1], 0), mk("grid", "negative coordinate on a line", [-0.5, 0.4, 4, 4, 0.5], 0), mk("grid", "period one in u", [1.5625, 0.4, 4, 4, 0.5], 0),
         mk("grid", "negative inside a cell", [-0.4, -0.4, 4, 4, 0.01], 0)]),
     cl("c3", "line width 0 leaves only the points exactly on a border, width 1 and above makes the whole square a line, a negative width counts as 0", "grid",
        [mk("grid", "width 0 on a border", [0.5, 0.4, 4, 4, 0.0], 0), mk("grid", "width 0 inside", [0.4, 0.4, 4, 4, 0.0], 0), mk("grid", "width 1 inside", [0.4, 0.4, 4, 4, 1.0], 0), mk("grid", "width 3 inside", [0.4, 0.4, 4, 4, 3.0], 0),
         mk("grid", "width -1 inside", [0.4, 0.4, 4, 4, -1.0], 0), mk("grid", "width 0.9 almost all", [0.4, 0.4, 4, 4, 0.9], 0)])])
# ---- mask
row("D8-RHINO-CENSUS-0510", "ProceduralMask", "MaskColour",
    "Mask procedural texture (kernel MaskColour): the input texture colour is kept where the mask value is at or above the threshold (with the invert option, where it is below) and black elsewhere; a mask value that is not a number is never at or above the threshold.",
    "the texture editor panel, soft mask edges, image masks and alpha channels, and the appearance of the reference application's mask",
    [cl("c1", "mask above, equal to and below the threshold 0.5, without invert", "mask",
        [mk("mask", "above", [0.2, 0.4, 0.6, 0.9, 0.5, 0], 0), mk("mask", "equal", [0.2, 0.4, 0.6, 0.5, 0.5, 0], 0), mk("mask", "just below", [0.2, 0.4, 0.6, 0.4999, 0.5, 0], 0), mk("mask", "far below", [0.2, 0.4, 0.6, -3.0, 0.5, 0], 0)]),
     cl("c2", "the invert option swaps the two cases, including the equal case and a mask that is not a number", "mask",
        [mk("mask", "above inverted", [0.2, 0.4, 0.6, 0.9, 0.5, 1], 0), mk("mask", "equal inverted", [0.2, 0.4, 0.6, 0.5, 0.5, 1], 0), mk("mask", "below inverted", [0.2, 0.4, 0.6, 0.1, 0.5, 1], 0),
         mk("mask", "not a number", [0.2, 0.4, 0.6, float("nan"), 0.5, 0], 0), mk("mask", "not a number inverted", [0.2, 0.4, 0.6, float("nan"), 0.5, 1], 0), mk("mask", "negative threshold", [0.2, 0.4, 0.6, -0.2, -0.5, 0], 0)])])
# ---- perturb
row("D8-RHINO-CENSUS-0514", "ProceduralPerturbing", "PerturbUv",
    "Perturbing procedural texture (kernel PerturbUv): a texture point is moved by improved Perlin noise, u' = u + amplitude N(f u, f v, 0.37) and v' = v + amplitude N(f u, f v, 0.81) with f the frequency; amplitude 0 leaves the point as it is.",
    "the texture editor panel, perturbing a connected texture's pixels, filtering at the borders and the appearance of the reference application's perturbing texture",
    [cl("c1", "amplitude 0 returns the point; amplitudes 0.1 and -0.2 with frequency 3.3 over 8 scattered points", "perturb",
        [mk("perturb", "amplitude 0", [0.3, 0.8, 0.0, 3.3], 1e-12)] + [mk("perturb", "amplitude 0.1 point %d" % k, p + [0.1, 3.3], 1e-12) for k, p in enumerate(pts(5, -4, 4, 2))] +
        [mk("perturb", "amplitude -0.2 point %d" % k, p + [-0.2, 3.3], 1e-12) for k, p in enumerate(pts(3, -4, 4, 2))]),
     cl("c2", "the two coordinates use different noise slices; frequency 0 reads the noise at the origin of each slice, and frequency 7.9", "perturb",
        [mk("perturb", "frequency 0", [0.4, 0.9, 0.3, 0.0], 1e-12), mk("perturb", "frequency 7.9", [0.45, 0.15, 0.3, 7.9], 1e-12), mk("perturb", "frequency 1", [0.45, 0.15, 0.3, 1.0], 1e-12)])])
# ---- projection
row("D8-RHINO-CENSUS-0515", "ProceduralProjectionChanger", "ProjectPoint, ParseProjection",
    "Projection Changer procedural texture (kernel ProjectPoint, ParseProjection): the texture coordinates of a 3D point under a chosen mapping: planar xy gives (x, y), planar xz (x, z), planar yz (y, z), cylindrical (atan2(y, x) / 2 pi + 1/2, z) and spherical (atan2(y, x) / 2 pi + 1/2, 1/2 + asin(z / r) / pi) with (1/2, 1/2) at the origin; the mapping is read from its name and exactly the five names are accepted, any other text being refused with a message that names it.",
    "the texture editor panel, box and other projection types, the orientation of the mapping frame, seam handling and the appearance of the reference application's projection changer",
    [cl("c1", "the three planar projections of the point (0.3, -0.7, 1.9) and of (-2, 5, 0.25)", "project",
        [mk("project", "mode %d point %d" % (m, k), [m] + list(p), 1e-12) for m in range(3) for k, p in enumerate(((0.3, -0.7, 1.9), (-2.0, 5.0, 0.25)))]),
     cl("c2", "cylindrical at the four axis directions and at two further points, with a negative z", "project",
        [mk("project", "cylinder %s" % (p,), [3] + list(p), 1e-12) for p in ((1, 0, 0.5), (0, 1, 0.5), (-1, 0, 0.5), (0, -1, -0.5), (1.5, -2.5, 2.0), (-0.3, -0.2, -4.0))]),
     cl("c3", "spherical at the poles, the equator and three further points, and the origin gives the centre of the unit square", "project",
        [mk("project", "sphere %s" % (p,), [4] + list(p), 1e-12) for p in ((0, 0, 2), (0, 0, -3), (1, 0, 0), (0, 2, 0), (-1, 0, 0), (1, 1, 1), (-2, 1, -0.5), (0.3, -0.4, 0.2), (0, 0, 0))]),
     cl("c4", "the five mapping names are accepted and the mapping that was read has the name that was typed; near misses are refused (capital, wrong separator, missing axis, empty, a longer name)", "projparse",
        [Parse("planar xy", "planar xy", 0), Parse("planar xz", "planar xz", 1), Parse("planar yz", "planar yz", 2), Parse("cylindrical", "cylindrical", 3), Parse("spherical", "spherical", 4), Parse("capital", "Planar XY", -1),
         Parse("dash", "planar-xy", -1), Parse("no axis", "planar", -1), Parse("empty", "", -1), Parse("cylinder", "cylinder", -1), Parse("longer", "spherical ", -1)])])
# ---- resample
row("D8-RHINO-CENSUS-0516", "ProceduralResample", "ResampleUv",
    "Resample procedural texture (kernel ResampleUv): texture coordinates are rescaled, u' = scale_u u + offset_u and v' = scale_v v + offset_v, then either wrapped to 0 up to (not including) 1 by dropping the whole part (also below zero) or limited to 0 .. 1.",
    "the texture editor panel, filtering of the resampled image, the choice of the resample resolution and the appearance of the reference application's resample texture",
    [cl("c1", "scales 2 and 0.5 with offsets 0.1 and -0.2 in wrap mode over 6 scattered points, and a scale of 1 with no offset on points inside the unit square", "resample",
        [mk("resample", "wrap point %d" % k, p + [2.0, 0.5, 0.1, -0.2, 1], 1e-12) for k, p in enumerate(pts(6, -3, 3, 2))] + [mk("resample", "identity", [0.3, 0.8, 1.0, 1.0, 0.0, 0.0, 1], 1e-12)]),
     cl("c2", "wrap at the integers: a result of exactly 1 becomes 0, of exactly -1 becomes 0, of -0.25 becomes 0.75, of 2.75 becomes 0.75", "resample",
        [mk("resample", "exactly one", [0.5, 0.5, 2.0, 2.0, 0.0, 0.0, 1], 1e-12), mk("resample", "exactly minus one", [-0.5, -0.5, 2.0, 2.0, 0.0, 0.0, 1], 1e-12), mk("resample", "minus a quarter", [-0.25, 0.1, 1.0, 1.0, 0.0, 0.0, 1], 1e-12),
         mk("resample", "two and three quarters", [0.1, 2.75, 1.0, 1.0, 0.0, 0.0, 1], 1e-12)]),
     cl("c3", "limit mode: values below 0 become 0, above 1 become 1, inside stay, and exactly 0 and 1 stay", "resample",
        [mk("resample", "below zero", [-0.25, -2.0, 1.0, 1.0, 0.0, 0.0, 0], 1e-12), mk("resample", "above one", [1.25, 7.0, 1.0, 1.0, 0.0, 0.0, 0], 1e-12), mk("resample", "inside", [0.25, 0.75, 1.0, 1.0, 0.0, 0.0, 0], 1e-12),
         mk("resample", "exactly zero and one", [0.0, 1.0, 1.0, 1.0, 0.0, 0.0, 0], 1e-12), mk("resample", "scaled into the limit", [0.6, 0.3, 2.0, 5.0, 0.1, 0.0, 0], 1e-12)])])
# ---- bitmap
row("D8-RHINO-CENSUS-0517", "ProceduralSimpleBitmap", "SampleBitmap",
    "Simple Bitmap procedural texture (kernel SampleBitmap): a bitmap of width by height texels (row 0 at v = 0, column 0 at u = 0) is read at (u, v) with the nearest texel, column floor(u width) and row floor(v height), either wrapped modulo the size (also below zero) or limited to the first and last texel; an empty bitmap, or one whose texel count differs from width times height, reads black; a coordinate that is not finite reads index 0 and a very large one saturates its index at plus or minus 2^62 before the wrapping or limiting.",
    "decoding image files, mip-mapped or bilinear filtering, colour management of the bitmap, flipping conventions of image files and the appearance of the reference application's bitmap texture",
    [cl("c1", "the centres of the six texels of a 3 by 2 bitmap, and the lower edges of texels (u = 1/3 starts column 1, v = 1/2 starts row 1)", "bitmap",
        [mk("bitmap", "texel %d %d" % (i, j), [(i + 0.5) / 3.0, (j + 0.5) / 2.0, 0, 0], 0) for j in range(2) for i in range(3)] + [mk("bitmap", "lower edge column 1", [1.0 / 3.0 + 1e-9, 0.1, 0, 0], 0), mk("bitmap", "just under column 1", [1.0 / 3.0 - 1e-9, 0.1, 0, 0], 0),
         mk("bitmap", "lower edge row 1", [0.1, 0.5, 0, 0], 0), mk("bitmap", "just under row 1", [0.1, 0.4999, 0, 0], 0)]),
     cl("c2", "limit mode takes the first texel below 0 and the last above 1, wrap mode repeats with period 1 also for negative coordinates and takes u = 1 as column 0", "bitmap",
        [mk("bitmap", "limit below", [-0.7, -0.2, 0, 0], 0), mk("bitmap", "limit above", [1.7, 4.2, 0, 0], 0), mk("bitmap", "limit at one", [1.0, 1.0, 0, 0], 0), mk("bitmap", "wrap at one", [1.0, 1.0, 1, 0], 0),
         mk("bitmap", "wrap period", [1.5, 1.75, 1, 0], 0), mk("bitmap", "wrap negative", [-0.1, -0.25, 1, 0], 0), mk("bitmap", "wrap far negative", [-3.5, -2.25, 1, 0], 0), mk("bitmap", "not finite reads index 0", [float("nan"), float("nan"), 1, 0], 0),
         mk("bitmap", "huge wrapped saturates", [1e30, -1e30, 1, 0], 0), mk("bitmap", "huge wrapped other sign", [-1e30, 1e19, 1, 0], 0), mk("bitmap", "between 2^62 and 2^63 wrapped", [2e18, -2.5e18, 1, 0], 0), mk("bitmap", "huge limited", [1e30, -1e30, 0, 0], 0), mk("bitmap", "huge limited other sign", [-1e30, 1e30, 0, 0], 0)]),
     cl("c3", "an empty bitmap, ones with five or with seven texels instead of six, and ones with a width or a height of 0 read black", "bitmap", [mk("bitmap", "empty", [0.5, 0.5, 0, 1], 0), mk("bitmap", "texel count mismatch", [0.5, 0.5, 0, 2], 0), mk("bitmap", "texel count mismatch wrapped", [0.1, 0.1, 1, 2], 0), mk("bitmap", "too many texels", [0.1, 0.1, 0, 6], 0), mk("bitmap", "too many texels wrapped", [0.9, 0.9, 1, 6], 0),
                                    mk("bitmap", "width 0", [0.5, 0.5, 0, 3], 0), mk("bitmap", "width 0 wrapped", [0.5, 0.5, 1, 3], 0), mk("bitmap", "height 0", [0.5, 0.5, 0, 4], 0), mk("bitmap", "height 0 wrapped", [0.5, 0.5, 1, 4], 0)]),
     cl("c4", "a bitmap of one texel is valid and is read everywhere, wrapped or limited", "bitmap", [mk("bitmap", "one texel limited", [0.7, 0.2, 0, 5], 0), mk("bitmap", "one texel wrapped far", [-4.3, 9.9, 1, 5], 0)])])

# ---- graph mappers
GH = "D8-GH-CENSUS-"


def mp(label, kind, x, params, tol=1e-10):
    return mk("mapper", label, [KINDS.index(kind), x] + list(params), tol)


XS = (0.0, 0.1, 0.25, 0.5, 0.8, 1.0)
PARSE_KIND = [Parse(k, k, i) for i, k in enumerate(KINDS)]
PARSE_BAD = [Parse("lower case", "bezier", -1), Parse("no space", "SineSummation", -1), Parse("trailing space", "Sine ", -1), Parse("sinc spelled sin", "Sin", -1), Parse("empty", "", -1), Parse("other name", "Spline", -1),
             Parse("upper case", "GAUSSIAN", -1), Parse("two names", "Linear Power", -1)]


def parse_clause():
    return cl("cP", "the eleven type names are accepted and the type that was read has the name that was typed; near misses (lower case, joined words, trailing space, empty, other names) are refused with a message that names the text", "mapparse", PARSE_KIND + PARSE_BAD)


row(GH + "0243", "GraphMapperBezier", "EvalMapper (Bezier)",
    "Graph Mapper type Bezier (kernel EvalMapper, ParseMapperKind): y at x is read from the cubic Bezier curve from (0, 0) through the control points (x1, y1) and (x2, y2) to (1, 1) with x limited to 0 .. 1, the curve parameter found by 60 halvings (precision about 1e-17, pinned here to 1e-10 on y); control points whose x lies outside 0 .. 1 and a wrong count of numbers are refused with a message; the type name is read exactly (case and spaces count).",
    "the interactive control point dragging on the canvas, domain mapping of the graph input and output ranges, snapping, saving of the graph and the appearance of the reference application's mapper",
    [cl("c1", "the straight curve (control points on the diagonal 1/3, 1/3 and 2/3, 2/3) gives y = x, and an S-curve and an ease-in curve at six x values each", "mapper",
        [mp("diagonal x %g" % x, "Bezier", x, (1 / 3.0, 1 / 3.0, 2 / 3.0, 2 / 3.0)) for x in XS] + [mp("S-curve x %g" % x, "Bezier", x, (0.5, 0.0, 0.5, 1.0)) for x in XS] + [mp("ease-in x %g" % x, "Bezier", x, (0.8, 0.1, 0.9, 0.4)) for x in XS]),
     cl("c2", "x outside 0 .. 1 is limited, the curve may leave 0 .. 1 in y, control x of exactly 0 and 1 are accepted", "mapper",
        [mp("x below 0", "Bezier", -0.5, (0.3, 0.2, 0.7, 0.9)), mp("x above 1", "Bezier", 1.5, (0.3, 0.2, 0.7, 0.9)), mp("overshoot", "Bezier", 0.5, (0.2, 1.8, 0.8, -0.8)), mp("control x 0 and 1", "Bezier", 0.3, (0.0, 0.5, 1.0, 0.5)),
         mp("control x both 0", "Bezier", 0.3, (0.0, 0.5, 0.0, 0.5)),
         mp("control x 1 and 0", "Bezier", 0.3, (1.0, 0.2, 0.0, 0.8)), mp("control x both 1", "Bezier", 0.3, (1.0, 0.5, 1.0, 0.5))]),
     cl("c3", "refusals: a control x below 0 or above 1, and 3 or 5 numbers instead of 4 (with a message)", "mapperrefuse",
        [mp("x1 below 0", "Bezier", 0.5, (-0.1, 0.2, 0.7, 0.9)), mp("x1 above 1", "Bezier", 0.5, (1.1, 0.2, 0.7, 0.9)), mp("x2 below 0", "Bezier", 0.5, (0.1, 0.2, -0.7, 0.9)), mp("x2 above 1", "Bezier", 0.5, (0.1, 0.2, 1.0001, 0.9)),
         mp("three numbers", "Bezier", 0.5, (0.1, 0.2, 0.7)), mp("five numbers", "Bezier", 0.5, (0.1, 0.2, 0.7, 0.9, 1.0)), mp("x not finite", "Bezier", float("inf"), (0.1, 0.2, 0.7, 0.9))]),
     parse_clause()])
row(GH + "0244", "GraphMapperConic", "EvalMapper (Conic)",
    "Graph Mapper type Conic (kernel EvalMapper, ParseMapperKind): y at x is read from the rational quadratic (conic section) curve from (0, 0) with the control point (cx, cy) and weight w to (1, 1), x limited to 0 .. 1, solved in closed form by the oracle and by 60 halvings of the parameter in the kernel (precision about 1e-17, pinned here to 1e-10 on y); a control x outside 0 .. 1, a weight that is not above 0 and a wrong count of numbers are refused with a message.",
    "the interactive control dragging on the canvas, domain mapping of the graph ranges, saving of the graph and the appearance of the reference application's mapper",
    [cl("c1", "weight 1 (a parabola arc), 3 (flatter towards the control point) and 0.4 with the control point (0.3, 0.8) at six x values each", "mapper",
        [mp("w 1 x %g" % x, "Conic", x, (0.3, 0.8, 1.0)) for x in XS] + [mp("w 3 x %g" % x, "Conic", x, (0.3, 0.8, 3.0)) for x in XS] + [mp("w 0.4 x %g" % x, "Conic", x, (0.3, 0.8, 0.4)) for x in XS]),
     cl("c2", "a control point on the diagonal with weight 1 gives y = x; x outside 0 .. 1 is limited; control x of exactly 0 and 1 are accepted; the control point of a line (0.5, 0.5) at weight 2", "mapper",
        [mp("diagonal x %g" % x, "Conic", x, (0.5, 0.5, 1.0)) for x in (0.2, 0.7)] + [mp("x below 0", "Conic", -1.0, (0.3, 0.8, 2.0)), mp("x above 1", "Conic", 2.0, (0.3, 0.8, 2.0)), mp("control x 0", "Conic", 0.4, (0.0, 0.8, 1.5)),
         mp("control x 1", "Conic", 0.4, (1.0, 0.2, 1.5)), mp("diagonal weight 2", "Conic", 0.35, (0.5, 0.5, 2.0))]),
     cl("c3", "refusals: control x below 0 and above 1, weight 0 and negative, two and four numbers", "mapperrefuse",
        [mp("cx below 0", "Conic", 0.5, (-0.1, 0.5, 1.0)), mp("cx above 1", "Conic", 0.5, (1.1, 0.5, 1.0)), mp("weight 0", "Conic", 0.5, (0.5, 0.5, 0.0)), mp("weight negative", "Conic", 0.5, (0.5, 0.5, -1.0)),
         mp("two numbers", "Conic", 0.5, (0.5, 0.5)), mp("four numbers", "Conic", 0.5, (0.5, 0.5, 1.0, 2.0))]),
     parse_clause()])
row(GH + "0245", "GraphMapperGaussian", "EvalMapper (Gaussian)",
    "Graph Mapper type Gaussian (kernel EvalMapper, ParseMapperKind): y = height exp(-(x - centre)^2 / (2 sigma^2)); a sigma that is not above 0 and a wrong count of numbers are refused with a message.",
    "the interactive control on the canvas, domain mapping of the graph ranges, saving of the graph and the appearance of the reference application's mapper",
    [cl("c1", "height 1 at centre 0.5 with sigma 0.2 at six x values, height 2.5 at centre 0.3 with sigma 0.1 and 0.7, and height -1", "mapper",
        [mp("h1 x %g" % x, "Gaussian", x, (1.0, 0.5, 0.2)) for x in XS] + [mp("h2.5 sigma 0.1 x %g" % x, "Gaussian", x, (2.5, 0.3, 0.1)) for x in (0.1, 0.3, 0.45)] + [mp("sigma 0.7 x %g" % x, "Gaussian", x, (2.5, 0.3, 0.7)) for x in (0.0, 1.0)] +
        [mp("negative height", "Gaussian", 0.6, (-1.0, 0.5, 0.2))]),
     cl("c2", "the peak at the centre equals the height, and the value one sigma away is height times exp(-1/2)", "mapper",
        [mp("at centre", "Gaussian", 0.25, (3.0, 0.25, 0.4)), mp("one sigma away", "Gaussian", 0.65, (3.0, 0.25, 0.4)), mp("far away", "Gaussian", 9.0, (3.0, 0.25, 0.4))]),
     cl("c3", "refusals: sigma 0 and negative, two and four numbers", "mapperrefuse",
        [mp("sigma 0", "Gaussian", 0.5, (1.0, 0.5, 0.0)), mp("sigma negative", "Gaussian", 0.5, (1.0, 0.5, -0.2)), mp("two numbers", "Gaussian", 0.5, (1.0, 0.5)), mp("four numbers", "Gaussian", 0.5, (1.0, 0.5, 0.2, 1.0)),
         mp("number not finite", "Gaussian", 0.5, (float("inf"), 0.5, 0.2))]),
     parse_clause()])
row(GH + "0246", "GraphMapperLinear", "EvalMapper (Linear)",
    "Graph Mapper type Linear (kernel EvalMapper, ParseMapperKind): y = slope x + offset with no limit of the range; a wrong count of numbers is refused with a message.",
    "the interactive control on the canvas, domain mapping of the graph ranges, saving of the graph and the appearance of the reference application's mapper",
    [cl("c1", "slope 1 offset 0 gives y = x; slopes 2, -0.5 and 0 with offsets 0.25, 1 and 0.7 at six x values", "mapper",
        [mp("identity x %g" % x, "Linear", x, (1.0, 0.0)) for x in XS] + [mp("2x+0.25 x %g" % x, "Linear", x, (2.0, 0.25)) for x in XS] + [mp("-0.5x+1 x %g" % x, "Linear", x, (-0.5, 1.0)) for x in (0.0, 1.0, 3.0)] + [mp("flat x %g" % x, "Linear", x, (0.0, 0.7)) for x in (0.2, 5.0)]),
     cl("c2", "x outside 0 .. 1 is not limited: -2 and 4.5", "mapper", [mp("x -2", "Linear", -2.0, (1.5, 0.5)), mp("x 4.5", "Linear", 4.5, (1.5, 0.5))]),
     cl("c3", "refusals: one and three numbers", "mapperrefuse", [mp("one number", "Linear", 0.5, (1.0,)), mp("three numbers", "Linear", 0.5, (1.0, 0.0, 2.0)), mp("no numbers", "Linear", 0.5, ()), mp("x not finite", "Linear", float("nan"), (1.0, 0.0))]),
     parse_clause()])
row(GH + "0247", "GraphMapperParabola", "EvalMapper (Parabola)",
    "Graph Mapper type Parabola (kernel EvalMapper, ParseMapperKind): y = a (x - centre)^2 + d with no limit of the range; a wrong count of numbers is refused with a message.",
    "the interactive control on the canvas, domain mapping of the graph ranges, saving of the graph and the appearance of the reference application's mapper",
    [cl("c1", "a = 1, centre 0, d 0 gives x squared; a = -4, centre 0.5, d 1 (an arch) and a = 2, centre 0.3, d -0.5 at six x values", "mapper",
        [mp("x squared x %g" % x, "Parabola", x, (1.0, 0.0, 0.0)) for x in XS] + [mp("arch x %g" % x, "Parabola", x, (-4.0, 0.5, 1.0)) for x in XS] + [mp("a 2 x %g" % x, "Parabola", x, (2.0, 0.3, -0.5)) for x in (0.0, 0.3, 1.0)]),
     cl("c2", "a = 0 gives the constant d; x outside 0 .. 1 is not limited", "mapper", [mp("a 0", "Parabola", 0.7, (0.0, 0.5, 0.3)), mp("x -2", "Parabola", -2.0, (1.0, 0.5, 0.3)), mp("x 3", "Parabola", 3.0, (1.0, 0.5, 0.3))]),
     cl("c3", "refusals: two and four numbers", "mapperrefuse", [mp("two numbers", "Parabola", 0.5, (1.0, 0.0)), mp("four numbers", "Parabola", 0.5, (1.0, 0.0, 0.0, 1.0))]),
     parse_clause()])
row(GH + "0248", "GraphMapperPerlin", "EvalMapper (Perlin)",
    "Graph Mapper type Perlin (kernel EvalMapper, ParseMapperKind): y = 1/2 + 1/2 N(frequency x + shift, 1/2, 1/2) with N the improved Perlin noise (SIGGRAPH 2002), so y lies in 0 .. 1; a wrong count of numbers is refused with a message.",
    "the interactive control on the canvas, seeds of the reference application's own noise, domain mapping of the graph ranges and the appearance of the reference application's mapper",
    [cl("c1", "frequency 3 shift 0, frequency 7.3 shift 1.9 and frequency 1 shift 0.4 over 12 x values from -2 to 4", "mapper",
        [mp("f3 x %g" % x, "Perlin", x, (3.0, 0.0), 1e-12) for x in (-2.0, -0.7, 0.13, 0.5, 0.91, 1.77)] + [mp("f7.3 s1.9 x %g" % x, "Perlin", x, (7.3, 1.9), 1e-12) for x in (-1.3, 0.21, 0.77, 2.5, 3.9)] +
        [mp("f1 s0.4 x %g" % x, "Perlin", x, (1.0, 0.4), 1e-12) for x in (0.1, 0.6)]),
     cl("c2", "frequency 0 gives the constant noise at the shift, and an integer argument gives exactly 1/2 (the noise is 0 at lattice points)", "mapper",
        [mp("frequency 0", "Perlin", 0.9, (0.0, 0.37), 1e-12), mp("integer argument", "Perlin", 2.0, (1.0, 1.0), 1e-12), mp("integer argument at frequency 2", "Perlin", 3.0, (2.0, -5.0), 1e-12)]),
     cl("c3", "refusals: one and three numbers", "mapperrefuse", [mp("one number", "Perlin", 0.5, (3.0,)), mp("three numbers", "Perlin", 0.5, (3.0, 0.0, 1.0))]),
     parse_clause()])
row(GH + "0249", "GraphMapperPower", "EvalMapper (Power)",
    "Graph Mapper type Power (kernel EvalMapper, ParseMapperKind): y = max(x, 0) raised to the exponent, so a negative x is read as 0; a wrong count of numbers is refused with a message.",
    "the interactive control on the canvas, domain mapping of the graph ranges, saving of the graph and the appearance of the reference application's mapper",
    [cl("c1", "exponents 2, 0.5, 3.3 and 1 at six x values", "mapper",
        [mp("p%g x %g" % (e, x), "Power", x, (e,)) for e in (2.0, 0.5, 3.3, 1.0) for x in XS]),
     cl("c2", "a negative x reads as 0 (0 for a positive exponent, 1 for exponent 0), exponent 0 gives 1, a negative exponent, and x above 1", "mapper",
        [mp("negative x", "Power", -0.5, (2.0,)), mp("negative x exponent 0", "Power", -0.5, (0.0,)), mp("exponent 0", "Power", 0.4, (0.0,)), mp("negative exponent", "Power", 0.5, (-2.0,)), mp("x above 1", "Power", 3.0, (2.0,))]),
     cl("c3", "refusals: no numbers and two numbers", "mapperrefuse", [mp("no numbers", "Power", 0.5, ()), mp("two numbers", "Power", 0.5, (2.0, 1.0))]),
     parse_clause()])
row(GH + "0250", "GraphMapperSinc", "EvalMapper (Sinc)",
    "Graph Mapper type Sinc (kernel EvalMapper, ParseMapperKind): y = amplitude sin(u) / u with u = pi frequency (x - centre), equal to the amplitude at u = 0; a wrong count of numbers is refused with a message.",
    "the interactive control on the canvas, domain mapping of the graph ranges, saving of the graph and the appearance of the reference application's mapper",
    [cl("c1", "amplitude 1, frequency 4, centre 0.5 at six x values; amplitude 2.5, frequency 1.7, centre 0.2 at four x values", "mapper",
        [mp("a1 f4 x %g" % x, "Sinc", x, (1.0, 4.0, 0.5)) for x in XS] + [mp("a2.5 f1.7 x %g" % x, "Sinc", x, (2.5, 1.7, 0.2)) for x in (0.0, 0.4, 0.75, 1.0)]),
     cl("c2", "at the centre the value is the amplitude; zeros of the sine at u = pi: x = centre + 1/frequency give 0; frequency 0 gives the amplitude everywhere; a negative amplitude", "mapper",
        [mp("at centre", "Sinc", 0.5, (1.8, 4.0, 0.5)), mp("first zero", "Sinc", 0.75, (1.8, 4.0, 0.5), 1e-10), mp("frequency 0", "Sinc", 0.9, (1.8, 0.0, 0.5)), mp("negative amplitude", "Sinc", 0.3, (-1.5, 3.0, 0.5)), mp("left of centre", "Sinc", 0.1, (1.0, 2.0, 0.6))]),
     cl("c3", "refusals: two and four numbers", "mapperrefuse", [mp("two numbers", "Sinc", 0.5, (1.0, 4.0)), mp("four numbers", "Sinc", 0.5, (1.0, 4.0, 0.5, 1.0))]),
     parse_clause()])
row(GH + "0251", "GraphMapperSine", "EvalMapper (Sine)",
    "Graph Mapper type Sine (kernel EvalMapper, ParseMapperKind): y = offset + amplitude sin(2 pi frequency x + phase); a wrong count of numbers is refused with a message.",
    "the interactive control on the canvas, domain mapping of the graph ranges, saving of the graph and the appearance of the reference application's mapper",
    [cl("c1", "amplitude 0.5, frequency 1, phase 0, offset 0.5 at six x values; amplitude 2, frequency 3.5, phase 0.8, offset -0.3 at six x values", "mapper",
        [mp("unit sine x %g" % x, "Sine", x, (0.5, 1.0, 0.0, 0.5)) for x in XS] + [mp("fast sine x %g" % x, "Sine", x, (2.0, 3.5, 0.8, -0.3)) for x in XS]),
     cl("c2", "each of the four numbers matters: change of phase, of offset, of amplitude sign and of frequency at one x", "mapper",
        [mp("base", "Sine", 0.3, (1.0, 2.0, 0.5, 0.1)), mp("phase 1.5", "Sine", 0.3, (1.0, 2.0, 1.5, 0.1)), mp("offset 0.6", "Sine", 0.3, (1.0, 2.0, 0.5, 0.6)), mp("amplitude -1", "Sine", 0.3, (-1.0, 2.0, 0.5, 0.1)), mp("frequency 3", "Sine", 0.3, (1.0, 3.0, 0.5, 0.1))]),
     cl("c3", "refusals: three and five numbers", "mapperrefuse", [mp("three numbers", "Sine", 0.5, (1.0, 1.0, 0.0)), mp("five numbers", "Sine", 0.5, (1.0, 1.0, 0.0, 0.0, 0.0))]),
     parse_clause()])
row(GH + "0252", "GraphMapperSineSummation", "EvalMapper (Sine Summation)",
    "Graph Mapper type Sine Summation (kernel EvalMapper, ParseMapperKind): y is the sum over the waves of amplitude sin(2 pi frequency x + phase), each wave given by three numbers; a count of numbers that is not a positive multiple of 3 is refused with a message.",
    "the interactive control on the canvas, domain mapping of the graph ranges, saving of the graph and the appearance of the reference application's mapper",
    [cl("c1", "one wave equals the plain sine without offset; two waves (1, 1, 0 and 0.5, 3, 0.4) and three waves (1, 1, 0, 0.5, 3, 0.4 and -0.8, 5.5, 1.2) at six x values", "mapper",
        [mp("one wave x %g" % x, "Sine Summation", x, (1.2, 2.0, 0.3)) for x in (0.0, 0.3, 0.8)] + [mp("two waves x %g" % x, "Sine Summation", x, (1.0, 1.0, 0.0, 0.5, 3.0, 0.4)) for x in XS] +
        [mp("three waves x %g" % x, "Sine Summation", x, (1.0, 1.0, 0.0, 0.5, 3.0, 0.4, -0.8, 5.5, 1.2)) for x in XS]),
     cl("c2", "the order of the three numbers per wave is amplitude, frequency, phase: a wave with amplitude 2, frequency 1 and phase 0.25 differs from the same numbers in another order", "mapper",
        [mp("amplitude 2 frequency 1 phase 0.25", "Sine Summation", 0.3, (2.0, 1.0, 0.25)), mp("amplitude 1 frequency 2 phase 0.25", "Sine Summation", 0.3, (1.0, 2.0, 0.25)), mp("amplitude 0.25 frequency 1 phase 2", "Sine Summation", 0.3, (0.25, 1.0, 2.0))]),
     cl("c3", "refusals: no numbers, one, two, four and five numbers", "mapperrefuse",
        [mp("no numbers", "Sine Summation", 0.5, ()), mp("one number", "Sine Summation", 0.5, (1.0,)), mp("two numbers", "Sine Summation", 0.5, (1.0, 2.0)), mp("four numbers", "Sine Summation", 0.5, (1.0, 2.0, 0.0, 1.0)),
         mp("five numbers", "Sine Summation", 0.5, (1.0, 2.0, 0.0, 1.0, 2.0))]),
     parse_clause()])
row(GH + "0253", "GraphMapperSquareRoot", "EvalMapper (Square Root)",
    "Graph Mapper type Square Root (kernel EvalMapper, ParseMapperKind): y = sqrt(max(x, 0)), so a negative x is read as 0; any given number is refused with a message (the type takes none).",
    "the interactive control on the canvas, domain mapping of the graph ranges, saving of the graph and the appearance of the reference application's mapper",
    [cl("c1", "six x values from 0 to 1, x above 1 and a larger x", "mapper", [mp("x %g" % x, "Square Root", x, ()) for x in XS] + [mp("x 4", "Square Root", 4.0, ()), mp("x 2.25", "Square Root", 2.25, ())]),
     cl("c2", "negative x reads as 0", "mapper", [mp("x -0.25", "Square Root", -0.25, ()), mp("x -9", "Square Root", -9.0, ())]),
     cl("c3", "refusals: one number given, two numbers given", "mapperrefuse", [mp("one number", "Square Root", 0.5, (1.0,)), mp("two numbers", "Square Root", 0.5, (1.0, 2.0))]),
     parse_clause()])

# ---- fix up: refusal clauses use the oracle's empty answer
for r in ROWS:
    for c in r["clauses"]:
        if c["kind"] == "mapperrefuse":
            for cs in c["cases"]:
                assert cs.want == [], (r["id"], cs.label)
        if c["kind"] == "mapper":
            for cs in c["cases"]:
                assert cs.want != [], (r["id"], cs.label)

# ------------------------------------------------------------------------------------------------------------- emit
RHINO_SPLIT = [9301]
WITHDRAWN = {}


def kname(kind):
    return "Run" + kind[0].upper() + kind[1:]


def emit():
    ROWS[:] = [r for r in ROWS if r["id"] not in WITHDRAWN]
    data = ["// GENERATED by tools/xo/family_harness/gen_censusthirtynine.py - do not edit; regenerate with the script.",
            "// Expected values come from the independent Python oracles in that script (closed forms, the published improved noise and hash, the quadratic formula); nothing is taken from the code under test.",
            "#pragma once", "", '#include "../fam_censusthirtynine_support.h"', "", "namespace %s {" % NS, ""]
    tests = ["// GENERATED by tools/xo/family_harness/gen_censusthirtynine.py - do not edit; regenerate with the script.",
             "// One registered test per Register row; each runs only its own row's clauses from data/fam_censusthirtynine_data.h through fam_censusthirtynine_support.h.",
             '#include "data/fam_censusthirtynine_data.h"', '#include "fam_censusthirtynine_support.h"', '#include "test_registry.h"', ""]
    rows_out = []
    for r in ROWS:
        code = r["id"].split("-")
        short = code[1].lower() + code[3]
        clauses_out, body, ncases = [], [], 0
        for c in r["clauses"]:
            var = "k_%s_%s" % (short, c["id"])
            if c["kind"] in ("gradparse", "projparse", "mapparse"):
                data.append("inline const std::vector<ParseCase> %s = {" % var)
                for cs in c["cases"]:
                    data.append('    {"%s", "%s", %d},' % (cs.label, cs.text, cs.index))
            else:
                data.append("inline const std::vector<Case> %s = {" % var)
                for cs in c["cases"]:
                    data.append('    {"%s", {%s}, {%s}, %s},' % (cs.label, ", ".join(lit(x) for x in cs.inp), ", ".join(lit(x) for x in cs.want), lit(cs.tol)))
            data.append("};")
            data.append("")
            ncases += len(c["cases"])
            body.append("  // clause: %s %s" % (r["id"], c["id"]))
            body.append('  %s::%s("%s", "%s", %s::%s);' % (NS, kname(c["kind"]), r["id"], c["id"], NS, var))
            clauses_out.append({"id": c["id"], "text": c["text"]})
        tests.append("D8_EXTRA_TEST(FamCensusThirtyNine%s) {" % r["test"])
        tests += body
        tests.append("}")
        tests.append("")
        rows_out.append({"id": r["id"], "test": "extra::FamCensusThirtyNine" + r["test"], "op": r["op"], "statement": r["statement"], "rest": r["rest"], "clauses": clauses_out, "cases": ncases,
                         "corpus": "tables of %d cases in tools/xo/family_harness/gen_censusthirtynine.py (independent Python oracle), grouped into %d clauses" % (ncases, len(clauses_out)),
                         "tolerance": {"class": "ABS", "threshold": "ABS per case as listed in the table (1e-10 for closed forms, 1e-12 for noise sums, 1e-14 for hashed values; exact for flags, texels and refusals)"},
                         "split_id": None, "notes": None})
    data.append("}  // namespace %s" % NS)
    open(os.path.join(ROOT, "dino8-kernel/tests/extra/data/fam_censusthirtynine_data.h"), "w").write("\n".join(data) + "\n")
    open(os.path.join(ROOT, "dino8-kernel/tests/extra/fam_censusthirtynine_tests.cpp"), "w").write("\n".join(tests) + "\n")
    n_rh, n_gh = 9301, 9301
    for ro in rows_out:
        if "-RHINO-" in ro["id"]:
            ro["split_id"] = "D8-RHINO-SPLITB-%d" % n_rh
            n_rh += 1
        else:
            ro["split_id"] = "D8-GH-SPLITB-%d" % n_gh
            n_gh += 1
        ro["notes"] = ("P2 census39 2026-12-30: census row rewritten into a measurable clause set and pinned by a table-driven family test (tests/extra/fam_censusthirtynine_tests.cpp, data from "
                       "tools/xo/family_harness/gen_censusthirtynine.py) of the kernel function(s) %s; statement narrowed to what the table pins; the part not pinned lives in %s; comparison with the "
                       "reference application's own results is not claimed." % (ro["op"], ro["split_id"]))
    json.dump(rows_out, open(os.path.join(ROOT, "tools/xo/family_harness/censusthirtynine_rows.json"), "w"), indent=1)
    print("rows %d cases %d" % (len(rows_out), sum(r["cases"] for r in rows_out)))


if __name__ == "__main__":
    emit()
