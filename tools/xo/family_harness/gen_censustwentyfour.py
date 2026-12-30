#!/usr/bin/env python3
"""Oracle generator of the census24 family (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censustwentyfour_data.h, dino8-kernel/tests/extra/fam_censustwentyfour_tests.cpp and
tools/xo/family_harness/censustwentyfour_rows.json. `--check` fails when a committed output differs.

Oracles (all outside the C++ under test): IEEE 754 / ISO C special-value rules written out by hand for the operators, python math/cmath for the trig
functions, series expansions for sinc near 0, python min/max/sorted/sets/itertools for the list rows, exact Fraction arithmetic for the weighted mean
and the domain cells, the law of cosines checked against the law of sines and the angle sum for triangles, and unit quaternions for the rotation.
"""
import cmath
import json
import math
import os
import sys
from fractions import Fraction

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
INF = float("inf")
NAN = float("nan")


def d(v):
    if v != v:
        return "std::numeric_limits<double>::quiet_NaN()"
    if v in (INF, -INF):
        return ("-" if v < 0 else "") + "std::numeric_limits<double>::infinity()"
    return repr(float(v))


def q(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


def items(xs):
    return "{" + ", ".join(q(x) for x in xs) + "}"


def dbls(xs):
    return "{" + ", ".join(d(x) for x in xs) + "}"


def b(x):
    return "true" if x else "false"


def v3(p):
    return "{" + ", ".join(d(x) for x in p) + "}"


OUT = {}
REL = -1e-12  # negative tolerance = relative
ABS = 1e-12


def fdiv(x, y):
    if y == 0:
        if x == 0 or x != x:
            return NAN
        return math.copysign(INF, x) * math.copysign(1.0, y)
    return x / y


def fpow(x, y):
    # ISO C Annex F special values, written out; ordinary values by math.pow
    if y == 0:
        return 1.0
    if x == 1:
        return 1.0
    if x != x or y != y:
        return NAN
    if x == 0 and y < 0:
        return INF
    if x < 0 and not float(y).is_integer() and abs(y) != INF:
        return NAN
    return math.pow(x, y)


def bro(a, bb, f):
    n = max(len(a), len(bb))
    return [f(a[min(i, len(a) - 1)], bb[min(i, len(bb) - 1)]) for i in range(n)]


def binrows(op, f, groups):
    out = []
    for lab, cl, a, bb in groups:
        if not a or not bb:
            out.append((lab, cl, a, bb, True, [], REL))
        else:
            out.append((lab, cl, a, bb, False, bro(a, bb, f), REL))
    return out


COMMON = [
    ("equal lengths", "c1", [5.0, 2.5, -4.0], [1.0, 0.5, 8.0]),
    ("one pair", "c1", [7.0], [3.0]),
    ("first longer, the second repeats its last number", "c2", [10.0, 20.0, 30.0, 40.0], [1.0, 2.0]),
    ("second longer, the first repeats its last number", "c2", [2.0], [1.0, 2.0, 4.0]),
    ("both single numbers broadcast over a list", "c2", [6.0, 3.0], [2.0]),
    ("an empty first list", "c4", [], [1.0]),
    ("an empty second list", "c4", [1.0], []),
    ("both lists empty", "c4", [], []),
]


def emit_bin(name, f, c3):
    rows = binrows(name, f, COMMON + c3)
    OUT[name] = ("BinCase", [f'{{{q(l)}, {q(c)}, {dbls(a)}, {dbls(bb)}, {b(r)}, {dbls(w)}, {d(t)}}}' for l, c, a, bb, r, w, t in rows])


emit_bin("k_sub", lambda x, y: x - y, [
    ("infinity minus infinity is NaN", "c3", [INF], [INF]), ("infinity minus a finite number", "c3", [INF, -INF], [5.0]),
    ("NaN stays NaN", "c3", [NAN, 1.0], [1.0, NAN]), ("zero minus zero is positive zero", "c3", [0.0], [0.0]),
    ("negative zero minus positive zero is negative zero", "c3", [-0.0], [0.0]), ("a tiny difference of close numbers", "c3", [1.0000000000001], [1.0])])
emit_bin("k_mul", lambda x, y: x * y, [
    ("zero times infinity is NaN", "c3", [0.0], [INF]), ("infinity times a negative number", "c3", [INF], [-2.0]),
    ("negative zero times a positive number", "c3", [-0.0], [5.0]), ("NaN stays NaN", "c3", [NAN], [2.0]),
    ("overflow to infinity", "c3", [1e200], [1e200]), ("underflow to zero", "c3", [1e-200], [1e-200])])
emit_bin("k_div", fdiv, [
    ("a positive number over zero is plus infinity", "c3", [1.0], [0.0]), ("a positive number over negative zero is minus infinity", "c3", [1.0], [-0.0]),
    ("a negative number over zero", "c3", [-3.0], [0.0]), ("zero over zero is NaN", "c3", [0.0], [0.0]), ("infinity over infinity is NaN", "c3", [INF], [INF]),
    ("a finite number over infinity is zero", "c3", [5.0], [INF]), ("not an integer quotient", "c3", [1.0], [3.0])])
emit_bin("k_pow", fpow, [
    ("zero to the power zero is one", "c3", [0.0], [0.0]), ("zero to a negative power is infinity", "c3", [0.0], [-1.0]),
    ("a negative base with a fractional exponent is NaN", "c3", [-8.0], [1.0 / 3.0]), ("a negative base with an odd exponent", "c3", [-2.0], [3.0]),
    ("a negative base with an even exponent", "c3", [-2.0], [2.0]), ("one to a NaN power is one", "c3", [1.0], [NAN]), ("NaN to the power zero is one", "c3", [NAN], [0.0]),
    ("a square root", "c3", [2.0], [0.5]), ("a large result", "c3", [10.0], [300.0])])

# negative
neg = []
for lab, cl, a in [("three numbers", "c1", [1.0, -2.5, 3e10]), ("one number", "c1", [4.0]), ("zero becomes negative zero", "c2", [0.0]), ("negative zero becomes positive zero", "c2", [-0.0]),
                   ("infinities swap", "c2", [INF, -INF]), ("NaN stays NaN", "c2", [NAN]), ("an empty list gives an empty list", "c3", [])]:
    neg.append((lab, cl, a, [], False, [-x for x in a], REL))
OUT["k_neg"] = ("BinCase", [f'{{{q(l)}, {q(c)}, {dbls(a)}, {dbls(bb)}, {b(r)}, {dbls(w)}, {d(t)}}}' for l, c, a, bb, r, w, t in neg])

# majority
maj = []
for i in range(8):
    a, bb, c = bool(i & 1), bool(i & 2), bool(i & 4)
    want = sum([a, bb, c]) >= 2
    maj.append((f"truth table row {a:d}{bb:d}{c:d}", "c1" if want else "c2", a, bb, c, want))
OUT["k_maj"] = ("MajCase", [f'{{{q(l)}, {q(c)}, {b(x)}, {b(y)}, {b(z)}, {b(w)}}}' for l, c, x, y, z, w in maj])


# unary helpers
def un(rows):
    return ("UnCase", [f'{{{q(l)}, {q(c)}, {d(x)}, {b(r)}, {d(w)}, {d(t)}}}' for l, c, x, r, w, t in rows])


def sinc_o(x):
    if abs(x) < 1e-4:
        return 1 - x * x / 6 + x ** 4 / 120  # Taylor series, error below 1e-20 here
    return math.sin(x) / x


OUT["k_sinc"] = un(
    [(l, "c1", x, False, sinc_o(x), ABS) for l, x in [("x = 1", 1.0), ("x = 2.5", 2.5), ("x = minus 3", -3.0), ("x = 10", 10.0), ("x = pi", math.pi), ("x = 100", 100.0)]] +
    [("x = 0", "c2", 0.0, False, 1.0, ABS), ("x = negative zero", "c2", -0.0, False, 1.0, ABS), ("x = 1e-8", "c2", 1e-8, False, sinc_o(1e-8), ABS), ("x = minus 1e-3", "c2", -1e-3, False, math.sin(1e-3) / 1e-3, ABS),
     ("x = 1e-5 (value below one by 1.67e-11)", "c2", 1e-5, False, sinc_o(1e-5), 1e-14)] +
    [(l, "c3", x, True, 0.0, ABS) for l, x in [("NaN", NAN), ("infinity", INF), ("minus infinity", -INF)]])
nxt = math.nextafter(1.0, 2.0) if hasattr(math, "nextafter") else 1.0000000000000002
OUT["k_acos"] = un(
    [(l, "c1", x, False, math.acos(x), ABS) for l, x in [("0.5", 0.5), ("minus 0.25", -0.25), ("0.999", 0.999), ("minus 0.8", -0.8)]] +
    [(l, "c2", x, False, math.acos(x), ABS) for l, x in [("zero gives pi/2", 0.0), ("one gives 0", 1.0), ("minus one gives pi", -1.0)]] +
    [(l, "c3", x, True, 0.0, ABS) for l, x in [("just above one", nxt), ("just below minus one", -nxt), ("two", 2.0), ("NaN", NAN), ("infinity", INF), ("minus 1.0000000001", -1.0000000001)]])
OUT["k_atan"] = un(
    [(l, "c1", x, False, math.atan(x), ABS) for l, x in [("0.5", 0.5), ("minus 2", -2.0), ("1 gives pi/4", 1.0), ("0", 0.0), ("100", 100.0)]] +
    [("plus infinity gives pi/2", "c2", INF, False, math.pi / 2, ABS), ("minus infinity gives minus pi/2", "c2", -INF, False, -math.pi / 2, ABS), ("1e300", "c2", 1e300, False, math.atan(1e300), ABS)] +
    [("NaN", "c3", NAN, True, 0.0, ABS)])
OUT["k_sec"] = un(
    [(l, "c1", x, False, 1.0 / math.cos(x), REL) for l, x in [("0 gives 1", 0.0), ("1", 1.0), ("2", 2.0), ("minus 1", -1.0), ("pi/3 gives 2", math.pi / 3), ("pi gives minus 1", math.pi), ("100", 100.0)]] +
    [("pi/2 as a double is a huge value, not a refusal", "c2", math.pi / 2, False, 1.0 / math.cos(math.pi / 2), -1e-9), ("near pi/2 from below", "c2", 1.5707, False, 1.0 / math.cos(1.5707), REL)] +
    [(l, "c3", x, True, 0.0, ABS) for l, x in [("NaN", NAN), ("infinity", INF), ("minus infinity", -INF)]])
OUT["k_cot"] = un(
    [(l, "c1", x, False, math.cos(x) / math.sin(x), REL) for l, x in [("1", 1.0), ("2", 2.0), ("minus 1", -1.0), ("pi/4 gives 1", math.pi / 4), ("pi/2 gives about 0", math.pi / 2), ("0.1", 0.1)]] +
    [("pi as a double is a huge value, not a refusal", "c2", math.pi, False, math.cos(math.pi) / math.sin(math.pi), -1e-9), ("a tiny angle 1e-8", "c2", 1e-8, False, 1e8, -1e-6)] +
    [("zero has a zero sine and is refused", "c3", 0.0, True, 0.0, ABS), ("negative zero is refused", "c3", -0.0, True, 0.0, ABS)] +
    [(l, "c3", x, True, 0.0, ABS) for l, x in [("NaN", NAN), ("infinity", INF)]])
OUT["k_cube"] = un(
    [(l, "c1", x, False, x * x * x, REL) for l, x in [("2", 2.0), ("minus 3", -3.0), ("0.1", 0.1), ("0", 0.0), ("1e100", 1e100), ("minus 1.5", -1.5)]] +
    [("largest accepted size 5e102", "c2", 5e102, False, 1.25e308, -1e-9), ("minus 5e102", "c2", -5e102, False, -1.25e308, -1e-9), ("a cube that underflows to zero is accepted", "c2", 1e-110, False, 0.0, ABS),
     ("6e102 overflows", "c2", 6e102, True, 0.0, ABS), ("minus 6e102 overflows", "c2", -6e102, True, 0.0, ABS), ("infinity", "c2", INF, True, 0.0, ABS), ("minus infinity", "c2", -INF, True, 0.0, ABS)] +
    [("NaN", "c3", NAN, True, 0.0, ABS)])

# clamp
clamp = []
for lab, cl, x, lo, hi in [("inside the range", "c1", 5.0, 0.0, 10.0), ("negative range", "c1", -3.0, -5.0, -1.0), ("x equal to the low end", "c1", 0.0, 0.0, 10.0), ("x equal to the high end", "c1", 10.0, 0.0, 10.0),
                           ("below the range", "c2", -4.0, 0.0, 10.0), ("above the range", "c2", 12.5, 0.0, 10.0), ("far below", "c2", -INF, 0.0, 10.0), ("far above", "c2", INF, 0.0, 10.0),
                           ("a one-point range", "c2", 7.0, 3.0, 3.0), ("reversed range, inside", "c3", 5.0, 10.0, 0.0), ("reversed range, below", "c3", -1.0, 10.0, 0.0), ("reversed range, above", "c3", 11.0, 10.0, 0.0)]:
    a, bb = min(lo, hi), max(lo, hi)
    clamp.append((lab, cl, x, lo, hi, False, min(max(x, a), bb)))
for lab, cl, x, lo, hi, w in [("negative zero at the low end stays negative zero", "c1", -0.0, 0.0, 10.0, -0.0), ("positive zero above a negative-zero low end stays positive zero", "c1", 0.0, -0.0, 10.0, 0.0),
                              ("negative zero at the high end stays negative zero", "c1", -0.0, -10.0, 0.0, -0.0), ("positive zero below a negative-zero high end stays positive zero", "c1", 0.0, -10.0, -0.0, 0.0),
                              ("zero ends of opposite sign keep the roles they were given: above gives the high end +0", "c3", 5.0, -0.0, 0.0, 0.0),
                              ("zero ends of opposite sign keep the roles they were given: below gives the low end -0", "c3", -5.0, -0.0, 0.0, -0.0)]:
    clamp.append((lab, cl, x, lo, hi, False, w))
for lab, x, lo, hi in [("NaN value", NAN, 0.0, 1.0), ("NaN low end", 0.5, NAN, 1.0), ("NaN high end", 0.5, 0.0, NAN)]:
    clamp.append((lab, "c4", x, lo, hi, True, 0.0))
OUT["k_clamp"] = ("ClampCase", [f'{{{q(l)}, {q(c)}, {d(x)}, {d(lo)}, {d(hi)}, {b(r)}, {d(w)}}}' for l, c, x, lo, hi, r, w in clamp])

# extremes
ext = []
for lab, cl, v in [("unsorted numbers", "c1", [3.0, -1.0, 7.5, 2.0]), ("the lowest comes last", "c1", [5.0, 4.0, 3.0, -9.0]), ("the highest comes first", "c1", [9.0, 1.0, 2.0]),
                   ("a single number", "c2", [4.0]), ("all equal", "c2", [2.0, 2.0, 2.0]), ("all negative", "c2", [-3.0, -7.0, -5.0]), ("infinities", "c2", [1.0, INF, -INF])]:
    ext.append((lab, cl, v, False, min(v), max(v)))
for lab, v, lo, hi in [("zeros of both signs, positive first: the first of equal numbers is kept", [0.0, -0.0], 0.0, 0.0), ("zeros of both signs, negative first: the first of equal numbers is kept", [-0.0, 0.0], -0.0, -0.0),
                       ("a later equal number does not replace an earlier one", [-0.0, 3.0, 0.0, -1.0, -0.0], -1.0, 3.0), ("an equal low and high of negative zero", [-0.0, -0.0], -0.0, -0.0)]:
    ext.append((lab, "c2", v, False, lo, hi))
for lab, v in [("an empty list", []), ("a NaN in the middle", [1.0, NAN, 3.0]), ("a NaN first", [NAN, 1.0]), ("a NaN last", [1.0, NAN])]:
    ext.append((lab, "c3", v, True, 0.0, 0.0))
OUT["k_ext"] = ("ExtCase", [f'{{{q(l)}, {q(c)}, {dbls(v)}, {b(r)}, {d(lo)}, {d(hi)}}}' for l, c, v, r, lo, hi in ext])


# weighted average
def wav_o(v, w):
    return float(sum(Fraction(x) * Fraction(y) for x, y in zip(v, w)) / sum(Fraction(y) for y in w))


wav = []
for lab, cl, v, w in [("weights 1 and 3", "c1", [10.0, 20.0], [1.0, 3.0]), ("three values", "c1", [2.0, 4.0, 9.0], [0.5, 0.25, 0.25]), ("a single pair", "c1", [6.0], [2.5]),
                      ("unit weights give the plain mean", "c2", [1.0, 2.0, 6.0], [1.0, 1.0, 1.0]), ("scaling every weight changes nothing", "c2", [1.0, 2.0, 6.0], [100.0, 100.0, 100.0]),
                      ("a negative weight is allowed while the sum stays non-zero", "c2", [4.0, 10.0], [3.0, -1.0]), ("a zero weight ignores its value", "c2", [4.0, 1e9], [1.0, 0.0])]:
    wav.append((lab, cl, v, w, False, wav_o(v, w), -1e-12))
for lab, v, w in [("an empty pair", [], []), ("fewer weights than values", [1.0, 2.0], [1.0]), ("more weights than values", [1.0], [1.0, 2.0]), ("weights summing to exactly zero", [1.0, 2.0], [1.0, -1.0]),
                  ("all weights zero", [1.0, 2.0], [0.0, 0.0]), ("an overflowing result", [1e308, 1e308], [10.0, 10.0])]:
    wav.append((lab, "c3", v, w, True, 0.0, ABS))
OUT["k_wav"] = ("WavCase", [f'{{{q(l)}, {q(c)}, {dbls(v)}, {dbls(w)}, {b(r)}, {d(x)}, {d(t)}}}' for l, c, v, w, r, x, t in wav])

# complex argument
cx = []
for lab, cl, re, im in [("first quadrant", "c1", 3.0, 4.0), ("second quadrant", "c1", -3.0, 4.0), ("third quadrant", "c1", -3.0, -4.0), ("fourth quadrant", "c1", 3.0, -4.0),
                        ("positive real axis", "c2", 2.0, 0.0), ("positive imaginary axis", "c2", 0.0, 2.0), ("negative imaginary axis", "c2", 0.0, -2.0), ("negative real axis with positive zero imaginary part", "c2", -2.0, 0.0),
                        ("negative real axis with negative zero imaginary part", "c2", -2.0, -0.0), ("a small number", "c2", 1e-200, 1e-200), ("a large number", "c2", 1e200, -1e200)]:
    p = cmath.phase(complex(re, im))
    cx.append((lab, cl, re, im, False, p, abs(complex(re, im)), -1e-12))
for lab, re, im in [("the origin", 0.0, 0.0), ("negative zero origin", -0.0, -0.0), ("NaN real part", NAN, 1.0), ("NaN imaginary part", 1.0, NAN), ("infinite real part", INF, 1.0), ("infinite imaginary part", 1.0, -INF)]:
    cx.append((lab, "c3", re, im, True, 0.0, 0.0, ABS))
OUT["k_cplx"] = ("CplxCase", [f'{{{q(l)}, {q(c)}, {d(re)}, {d(im)}, {b(r)}, {d(a)}, {d(m)}, {d(t)}}}' for l, c, re, im, r, a, m, t in cx])


# triangle
def tri_o(a, bb, c):
    # exact rational cosines, angle = atan2(sine, cosine) with the sine from the exact 1 - cos^2
    def ang(x, y, z):
        cs = (Fraction(y) ** 2 + Fraction(z) ** 2 - Fraction(x) ** 2) / (2 * Fraction(y) * Fraction(z))
        return math.atan2(math.sqrt(float(1 - cs * cs)), float(cs))
    A, B, C = ang(a, bb, c), ang(bb, a, c), ang(c, a, bb)
    assert abs(A + B + C - math.pi) < 1e-12
    assert abs(math.sin(A) / a - math.sin(B) / bb) < 1e-9 and abs(math.sin(B) / bb - math.sin(C) / c) < 1e-9  # law of sines
    return A, B, C


# nearly flat triangles that pass the strict side test in doubles but whose double-precision cosine rounds past 1 or -1 (found by search over doubles)
LO_CASE = (7.437773128505346, 1.5774195277815148, 5.8603536007238315)
tr = []
for lab, cl, s in [("3-4-5 right triangle", "c1", (3.0, 4.0, 5.0)), ("equilateral", "c1", (2.0, 2.0, 2.0)), ("isosceles", "c1", (5.0, 5.0, 6.0)), ("scalene", "c1", (7.0, 9.0, 11.0)),
                   ("sides in another order give the angles in that order", "c2", (5.0, 3.0, 4.0)), ("longest side first", "c2", (11.0, 7.0, 9.0)), ("very thin but valid", "c2", (3.0, 4.0, 6.999999)),
                   ("a tiny triangle", "c2", (1e-6, 1e-6, 1e-6)), ("a huge triangle", "c2", (3e100, 4e100, 5e100)),
                   ("a nearly flat triangle whose double cosine rounds above 1", "c2", (0.2867131225756183, 5.665728162741339, 5.952441285316957)),
                   ("a nearly flat triangle whose double cosine rounds below minus 1", "c2", LO_CASE)]:
    A, B, C = tri_o(*s)
    tr.append((lab, cl, s[0], s[1], s[2], False, A, B, C, 1e-6 if 'rounds' in lab else 1e-9))
for lab, s in [("flat: the first side equals the sum of the others", (7.0, 3.0, 4.0)), ("flat: the second side equals the sum", (3.0, 7.0, 4.0)), ("flat: the third side equals the sum", (3.0, 4.0, 7.0)),
               ("a side longer than the sum", (1.0, 1.0, 5.0)), ("a zero side", (0.0, 1.0, 1.0)), ("a negative side", (-3.0, 4.0, 5.0)), ("a NaN side", (NAN, 4.0, 5.0)), ("a NaN second side", (3.0, NAN, 5.0)), ("a NaN third side", (3.0, 4.0, NAN)), ("an infinite first side", (INF, 4.0, 5.0)), ("an infinite third side", (3.0, 4.0, INF)), ("all sides infinite", (INF, INF, INF)),
               ("a negative second side", (3.0, -4.0, 5.0)), ("a negative third side", (3.0, 4.0, -5.0)), ("a zero second side", (1.0, 0.0, 1.0)), ("a zero third side", (1.0, 1.0, 0.0)), ("an infinite side", (3.0, INF, 5.0)),
               ("the second side too long", (1.0, 5.0, 1.0)), ("the first side too long", (5.0, 1.0, 1.0))]:
    tr.append((lab, "c3", s[0], s[1], s[2], True, 0.0, 0.0, 0.0, ABS))
OUT["k_tri"] = ("TriCase", [f'{{{q(l)}, {q(c)}, {d(a)}, {d(bb)}, {d(cc)}, {b(r)}, {d(x)}, {d(y)}, {d(z)}, {d(t)}}}' for l, c, a, bb, cc, r, x, y, z, t in tr])


# divide domain
def cells_o(u0, u1, v0, v1, nu, nv):
    U0, U1, V0, V1 = (Fraction(x) for x in (u0, u1, v0, v1))
    out = []
    for j in range(nv):
        for i in range(nu):
            out.append((float(U0 + (U1 - U0) * i / nu), float(U0 + (U1 - U0) * (i + 1) / nu), float(V0 + (V1 - V0) * j / nv), float(V0 + (V1 - V0) * (j + 1) / nv)))
    return out


def cell(c):
    return "{" + ", ".join(d(x) for x in c) + "}"


dom = []
for lab, cl, dm, nu, nv in [("two by three cells, u changes fastest", "c1", (0.0, 4.0, 10.0, 16.0), 2, 3), ("one cell is the whole domain", "c1", (1.0, 2.0, 3.0, 5.0), 1, 1),
                            ("a row of four", "c1", (0.0, 1.0, 0.0, 2.0), 4, 1), ("a column of three", "c1", (0.0, 1.0, 0.0, 3.0), 1, 3), ("negative start and uneven steps", "c2", (-1.0, 2.0, -5.0, 1.0), 3, 2),
                            ("a reversed u domain steps downwards", "c2", (4.0, 0.0, 0.0, 2.0), 2, 1), ("a reversed v domain steps downwards", "c2", (0.0, 3.0, 6.0, 0.0), 1, 2),
                            ("steps that are not exact binary fractions", "c2", (0.0, 1.0, 0.0, 1.0), 3, 3), ("a degenerate domain gives zero-width cells", "c2", (2.0, 2.0, 0.0, 1.0), 2, 1)]:
    cs = cells_o(*dm, nu, nv)
    dom.append((lab, cl, dm, nu, nv, False, len(cs), cs, -1e-12))
dom.append(("the cell count limit of a million is accepted", "c3", (0.0, 1.0, 0.0, 1.0), 1000, 1000, False, 1000000, [], -1e-12))
for lab, dm, nu, nv in [("one cell over the limit", (0.0, 1.0, 0.0, 1.0), 1001, 1000), ("one cell over the limit in one row", (0.0, 1.0, 0.0, 1.0), 1000001, 1), ("the product overflows an int", (0.0, 1.0, 0.0, 1.0), 100000, 100000), ("zero u steps", (0.0, 1.0, 0.0, 1.0), 0, 2), ("zero v steps", (0.0, 1.0, 0.0, 1.0), 2, 0),
                        ("negative u steps", (0.0, 1.0, 0.0, 1.0), -1, 2), ("negative v steps", (0.0, 1.0, 0.0, 1.0), 2, -3), ("a NaN end", (NAN, 1.0, 0.0, 1.0), 2, 2), ("an infinite u end", (0.0, INF, 0.0, 1.0), 2, 2),
                        ("an infinite v start", (0.0, 1.0, -INF, 1.0), 2, 2), ("an infinite v end", (0.0, 1.0, 0.0, INF), 2, 2), ("a NaN v end", (0.0, 1.0, 0.0, NAN), 2, 2), ("a NaN u end", (0.0, NAN, 0.0, 1.0), 2, 2)]:
    dom.append((lab, "c3", dm, nu, nv, True, 0, [], ABS))
OUT["k_dom"] = ("DomCase", [f'{{{q(l)}, {q(c)}, {cell(dm)}, {nu}, {nv}, {b(r)}, {n}L, {{{", ".join(cell(x) for x in cs)}}}, {d(t)}}}' for l, c, dm, nu, nv, r, n, cs, t in dom])

# find domain
fd = []
L1 = [(0.0, 1.0), (1.0, 3.0), (5.0, 6.0)]
for lab, cl, lst, x in [("inside the second", "c1", L1, 2.0), ("inside the third", "c1", L1, 5.5), ("inside the first", "c1", L1, 0.5), ("a single interval", "c1", [(2.0, 4.0)], 3.0),
                        ("the shared end belongs to the first interval", "c2", L1, 1.0), ("a low end counts", "c2", L1, 5.0), ("a high end counts", "c2", L1, 6.0), ("the very first end", "c2", L1, 0.0),
                        ("overlapping intervals give the first", "c2", [(0.0, 5.0), (2.0, 3.0)], 2.5), ("a reversed interval holds its numbers", "c3", [(10.0, 4.0)], 7.0), ("a reversed interval, low end", "c3", [(10.0, 4.0)], 4.0),
                        ("a reversed interval, high end", "c3", [(10.0, 4.0)], 10.0), ("a reversed interval after another", "c3", [(0.0, 1.0), (10.0, 4.0)], 9.0)]:
    idx = next(i for i, (a, bb) in enumerate(lst) if min(a, bb) <= x <= max(a, bb))
    fd.append((lab, cl, lst, x, False, idx))
for lab, lst, x in [("between the intervals", L1, 4.0), ("below all", L1, -0.001), ("above all", L1, 6.001), ("an empty list", [], 1.0), ("NaN", L1, NAN), ("just above a high end", [(0.0, 1.0)], 1.0000000000000002),
                    ("just below a low end", [(1.0, 2.0)], 0.9999999999999999), ("outside a reversed interval", [(10.0, 4.0)], 3.0), ("outside a reversed interval above", [(10.0, 4.0)], 11.0)]:
    fd.append((lab, "c4", lst, x, True, 0))
OUT["k_find"] = ("FindDomCase", [f'{{{q(l)}, {q(c)}, {{{", ".join("{" + d(a) + ", " + d(bb) + "}" for a, bb in lst)}}}, {d(x)}, {b(r)}, {w}}}' for l, c, lst, x, r, w in fd])

# set difference
def sd_o(a, bb):
    out = []
    for s in a:
        if s not in set(bb) and s not in out:
            out.append(s)
    return out


sd = []
for lab, cl, a, bb in [("some items removed", "c1", ["a", "b", "c", "d"], ["b", "d"]), ("nothing in common keeps everything", "c1", ["a", "b"], ["x", "y"]), ("everything removed", "c1", ["a", "b"], ["b", "a"]),
                       ("items only in the second list are not added", "c1", ["a", "b"], ["b", "z"]), ("repeats come out once", "c2", ["a", "b", "a", "c", "b"], ["x"]), ("order of first appearance", "c2", ["c", "a", "c", "b"], []),
                       ("a repeat in the first list that is removed by the second", "c2", ["a", "a", "b"], ["a"]), ("case counts", "c3", ["A", "a", "B"], ["a"]), ("an empty first list", "c3", [], ["a"]), ("an empty second list", "c3", ["a", "a"], []),
                       ("an empty text is an item", "c3", ["", "a", ""], ["a"]), ("the empty text removed", "c3", ["", "a"], [""]), ("repeats in the second list change nothing", "c3", ["a", "b"], ["b", "b", "b"])]:
    sd.append((lab, cl, a, bb, sd_o(a, bb), False))
OUT["k_sd"] = ("PairCase", [f'{{{q(l)}, {q(c)}, {items(a)}, {items(bb)}, {items(w)}, {b(f)}}}' for l, c, a, bb, w, f in sd])

dj = []
for lab, cl, a, bb in [("nothing shared", "c1", ["a", "b"], ["c", "d"]), ("one is longer", "c1", ["a"], ["b", "c", "d"]), ("one shared item in the middle", "c2", ["a", "b", "c"], ["x", "b"]),
                       ("the last items are shared", "c2", ["a", "b"], ["x", "y", "b"]), ("the first items are shared", "c2", ["a", "b"], ["a", "z"]), ("identical lists", "c2", ["a"], ["a"]),
                       ("case counts, so these do not meet", "c3", ["A"], ["a"]), ("an empty first list", "c3", [], ["a"]), ("an empty second list", "c3", ["a"], []), ("two empty lists", "c3", [], []),
                       ("an empty text shared", "c3", ["", "a"], ["b", ""]), ("an empty text only on one side", "c3", [""], ["a"])]:
    dj.append((lab, cl, a, bb, [], set(a).isdisjoint(set(bb))))
OUT["k_dj"] = ("PairCase", [f'{{{q(l)}, {q(c)}, {items(a)}, {items(bb)}, {items(w)}, {b(f)}}}' for l, c, a, bb, w, f in dj])

# find similar
sim = []
for lab, cl, lst, t in [("a clear nearest", "c1", [1.0, 5.0, 9.0], 6.0), ("the nearest is the first", "c1", [2.0, 10.0, 20.0], 1.0), ("the nearest is the last", "c1", [2.0, 10.0, 20.0], 25.0),
                        ("an exact member", "c1", [3.0, 7.0, 11.0], 7.0), ("negative numbers", "c1", [-8.0, -3.0, 4.0], -4.0), ("a single number", "c1", [5.0], -100.0),
                        ("a tie goes to the first (below first)", "c2", [4.0, 6.0], 5.0), ("a tie goes to the first (above first)", "c2", [6.0, 4.0], 5.0), ("a tie later in the list", "c2", [0.0, 4.0, 6.0, 9.0], 5.0),
                        ("equal members give the first", "c2", [3.0, 3.0, 3.0], 3.0), ("a later one is strictly closer", "c2", [3.0, 4.0, 4.9], 5.0), ("target beyond both ends", "c3", [1.0, 2.0], 1e9)]:
    idx = min(range(len(lst)), key=lambda i: abs(Fraction(lst[i]) - Fraction(t)))  # exact rational distances (no overflow); min keeps the first of equals
    sim.append((lab, cl, lst, t, False, idx, lst[idx]))
for lab, cl, lst, t in [("both distances overflow, the second member is nearer", "c3", [-1.7e308, -1e308], 1.7e308), ("both distances overflow, the first member is nearer", "c3", [-1e308, -1.7e308], 1.7e308),
                        ("both distances overflow and are equal, the first wins", "c3", [-1.7e308, -1.7e308], 1.7e308), ("only the first distance overflows", "c3", [-1.7e308, 1e308], 1.7e308),
                        ("only a later distance overflows", "c3", [1e308, -1.7e308], 1.7e308), ("both overflow, the nearest is the last of three", "c3", [-1.7e308, -1.5e308, -1.2e308], 1.7e308),
                        ("huge members and a huge target of the same sign", "c3", [1.5e308, 1.7e308], 1.6e308)]:
    idx = min(range(len(lst)), key=lambda i: abs(Fraction(lst[i]) - Fraction(t)))
    sim.append((lab, cl, lst, t, False, idx, lst[idx]))
for lab, lst, t in [("an empty list", [], 1.0), ("a NaN target", [1.0, 2.0], NAN), ("a NaN member", [1.0, NAN, 3.0], 2.0), ("a NaN member first", [NAN, 1.0], 1.0), ("a NaN member last", [1.0, NAN], 1.0),
                    ("an infinite target", [1.0, 2.0], INF), ("a minus infinite target", [1.0, 2.0], -INF), ("an infinite member with an infinite target", [5.0, INF], INF), ("opposite infinite members with an infinite target", [-INF, INF], INF),
                    ("an infinite member first", [INF, 1.0], 1.0), ("a minus infinite member last", [1.0, -INF], 1.0), ("an infinite member in the middle", [1.0, INF, 2.0], 1.5)]:
    sim.append((lab, "c4", lst, t, True, 0, 0.0))
OUT["k_sim"] = ("SimCase", [f'{{{q(l)}, {q(c)}, {dbls(lst)}, {d(t)}, {b(r)}, {i}, {d(v)}}}' for l, c, lst, t, r, i, v in sim])

# sort text
srt = []
for lab, cl, xs in [("plain lower-case words", "c1", ["pear", "apple", "fig", "banana"]), ("already sorted", "c1", ["a", "b", "c"]), ("reverse order", "c1", ["z", "y", "x"]),
                    ("upper case letters come before lower case", "c2", ["b", "B", "a", "A"]), ("digits come before letters", "c2", ["b", "2", "a", "10", "1"]), ("a shorter text before a longer one it starts", "c2", ["abc", "ab", "abcd", "a"]),
                    ("punctuation and space by byte value", "c2", ["a-b", "a b", "a_b", "a.b"]), ("accented letters sort after plain ones by byte value", "c2", ["\u00e9", "z", "e"]),
                    ("an empty list", "c3", []), ("one item", "c3", ["only"]), ("equal items stay as copies", "c3", ["b", "a", "b", "a"]), ("the empty text comes first", "c3", ["a", "", "b"])]:
    srt.append((lab, cl, xs, sorted(xs, key=lambda s: s.encode("utf-8"))))
OUT["k_sort"] = ("SortCase", [f'{{{q(l)}, {q(c)}, {items(xs)}, {items(w)}}}' for l, c, xs, w in srt])

# stream filter
ST = [["a", "b"], [], ["c"], ["d", "e", "f"]]
sf = []
for lab, cl, g in [("the first stream", "c1", 0), ("a middle stream", "c1", 2), ("the last stream", "c1", 3), ("an empty stream is a valid choice", "c1", 1)]:
    sf.append((lab, cl, ST, g, False, ST[g]))
for lab, g in [("a negative gate", -1), ("a gate equal to the stream count", 4), ("far past the end", 100), ("the most negative int", -2147483647 - 1)]:
    sf.append((lab, "c2", ST, g, True, []))
sf.append(("no streams", "c2", [], 0, True, []))
sf.append(("a single stream", "c1", [["q"]], 0, False, ["q"]))
sf.append(("the gate equal to a single stream's count", "c2", [["q"]], 1, True, []))
OUT["k_stream"] = ("StreamCase", [f'{{{q(l)}, {q(c)}, {{{", ".join(items(s) for s in sts)}}}, {g}, {b(r)}, {items(w)}}}' for l, c, sts, g, r, w in sf])


# rotation by unit quaternion
def unit(v):
    n = math.sqrt(sum(x * x for x in v))
    return [x / n for x in v]


def qmul(a, bq):
    w1, x1, y1, z1 = a
    w2, x2, y2, z2 = bq
    return (w1 * w2 - x1 * x2 - y1 * y2 - z1 * z2, w1 * x2 + x1 * w2 + y1 * z2 - z1 * y2, w1 * y2 - x1 * z2 + y1 * w2 + z1 * x2, w1 * z2 + x1 * y2 - y1 * x2 + z1 * w2)


def rot_o(p, c, f, t):
    f, t = unit(f), unit(t)
    cr = [f[1] * t[2] - f[2] * t[1], f[2] * t[0] - f[0] * t[2], f[0] * t[1] - f[1] * t[0]]
    dot = sum(x * y for x, y in zip(f, t))
    qq = (1 + dot, cr[0], cr[1], cr[2])  # half-angle quaternion of the shortest rotation f -> t
    n = math.sqrt(sum(x * x for x in qq))
    qq = tuple(x / n for x in qq)
    conj = (qq[0], -qq[1], -qq[2], -qq[3])
    r = (0.0, p[0] - c[0], p[1] - c[1], p[2] - c[2])
    res = qmul(qmul(qq, r), conj)
    return [c[0] + res[1], c[1] + res[2], c[2] + res[3]]


rot = []
O = (0.0, 0.0, 0.0)
for lab, cl, p, c, f, t in [("x axis onto y axis turns (1,0,0) into (0,1,0)", "c1", (1.0, 0.0, 0.0), O, (1.0, 0.0, 0.0), (0.0, 1.0, 0.0)), ("a point off the axes", "c1", (1.0, 2.0, 3.0), O, (0.0, 0.0, 1.0), (1.0, 0.0, 0.0)),
                            ("lengths of the directions do not matter", "c1", (1.0, 2.0, 3.0), O, (0.0, 0.0, 5.0), (0.25, 0.0, 0.0)), ("an oblique pair of directions", "c1", (2.0, -1.0, 0.5), O, (1.0, 1.0, 0.0), (0.0, 1.0, 1.0)),
                            ("a half turn is not asked: 170 degrees apart", "c1", (1.0, 0.0, 0.0), O, (1.0, 0.0, 0.0), (math.cos(math.radians(170)), math.sin(math.radians(170)), 0.0)),
                            ("a point on the axis stays", "c1", (1.0, 1.0, 0.0), O, (1.0, 0.0, 0.0), (0.0, 1.0, 0.0)),
                            ("about another centre", "c2", (3.0, 1.0, 1.0), (2.0, 1.0, 1.0), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0)), ("the centre itself stays", "c2", (2.0, -3.0, 4.0), (2.0, -3.0, 4.0), (1.0, 0.0, 0.0), (0.0, 0.0, 1.0)),
                            ("a general centre and directions", "c2", (5.0, 4.0, -2.0), (1.0, -2.0, 3.0), (2.0, 1.0, -1.0), (-1.0, 3.0, 2.0)),
                            ("equal directions leave the point", "c3", (1.0, 2.0, 3.0), (0.5, 0.5, 0.5), (1.0, 0.0, 0.0), (1.0, 0.0, 0.0)), ("parallel directions of different length", "c3", (1.0, 2.0, 3.0), O, (1.0, 0.0, 0.0), (7.0, 0.0, 0.0)),
                            ("a sine of 1e-13 counts as parallel", "c3", (1.0, 2.0, 3.0), O, (1.0, 0.0, 0.0), (1.0, 1e-13, 0.0)),
                            ("a sine of 1e-13 far from the centre counts as parallel", "c3", (0.0, 1e6, 5.0), O, (1.0, 0.0, 0.0), (1.0, 1e-13, 0.0)),
                            ("a sine of 5e-13 far from the centre counts as parallel", "c3", (0.0, 1e6, 5.0), O, (1.0, 0.0, 0.0), (1.0, 5e-13, 0.0)),
                            ("a sine of 2e-12 far from the centre is turned", "c3", (0.0, 1e6, 5.0), O, (1.0, 0.0, 0.0), (1.0, 2e-12, 0.0)),
                            ("a sine of 1e-11 far from the centre is turned", "c3", (0.0, 1e6, 5.0), O, (1.0, 0.0, 0.0), (1.0, 1e-11, 0.0)),
                            ("a sine of 1e-7 is turned", "c3", (1.0, 2.0, 3.0), O, (1.0, 0.0, 0.0), (1.0, 1e-7, 0.0)),
                            ("nearly against each other is turned (sine 1e-3)", "c3", (0.0, 1.0, 0.0), O, (1.0, 0.0, 0.0), (-1.0, 1e-3, 0.0))]:
    w = (list(p) if cl == "c3" and ("parallel" in lab or "equal" in lab or "counts as parallel" in lab) else rot_o(p, c, f, t))
    rot.append((lab, cl, p, c, f, t, False, w, 1e-9))
for lab, p, c, f, t in [("a zero first direction", (1.0, 0.0, 0.0), O, (0.0, 0.0, 0.0), (1.0, 0.0, 0.0)), ("a zero second direction", (1.0, 0.0, 0.0), O, (1.0, 0.0, 0.0), (0.0, 0.0, 0.0)),
                        ("opposite directions", (1.0, 2.0, 3.0), O, (1.0, 0.0, 0.0), (-2.0, 0.0, 0.0)), ("opposite directions along a diagonal", (1.0, 2.0, 3.0), O, (1.0, 1.0, 1.0), (-1.0, -1.0, -1.0)),
                        ("a NaN in the point", (NAN, 0.0, 0.0), O, (1.0, 0.0, 0.0), (0.0, 1.0, 0.0)), ("an infinite centre", (1.0, 0.0, 0.0), (INF, 0.0, 0.0), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0)),
                        ("an infinite direction", (1.0, 0.0, 0.0), O, (INF, 0.0, 0.0), (0.0, 1.0, 0.0)), ("a NaN second direction", (1.0, 0.0, 0.0), O, (1.0, 0.0, 0.0), (0.0, NAN, 0.0)),
                        ("a NaN in the point's last place", (1.0, 0.0, NAN), O, (1.0, 0.0, 0.0), (0.0, 1.0, 0.0)), ("a NaN in the centre's last place", (1.0, 0.0, 0.0), (0.0, 0.0, NAN), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0)),
                        ("a NaN in the first direction's last place", (1.0, 0.0, 0.0), O, (1.0, 0.0, NAN), (0.0, 1.0, 0.0)), ("an infinite second direction's last place", (1.0, 0.0, 0.0), O, (1.0, 0.0, 0.0), (0.0, 1.0, INF))]:
    rot.append((lab, "c4", p, c, f, t, True, (0.0, 0.0, 0.0), ABS))
OUT["k_rot"] = ("RotCase", [f'{{{q(l)}, {q(cl)}, {v3(p)}, {v3(c)}, {v3(f)}, {v3(t)}, {b(r)}, {v3(w)}, {d(tol)}}}' for l, cl, p, c, f, t, r, w, tol in rot])

# ---------------------------------------------------------------- rows
NS = "fam_censustwentyfour"
SW = "the component's own port names and its behaviour on trees and on data of other kinds, and its handling of operands of the reference application's own number type"
ROWS = [
    dict(id="D8-GH-MATHS-0110", test="FamCensusTwentyFourSubtraction", op="Subtract", table="k_sub", fn="CheckBinary", arg="0", groups=["c1", "c2", "c3", "c4"], split="D8-GH-SPLITB-8501",
         statement="Dino 8 provides Subtraction (Maths > Operators) on lists of numbers: the result has one number per place of the longer list, each the difference a - b of the numbers at that place, the shorter list repeating its last number; values follow IEEE double arithmetic (infinity minus infinity and NaN give NaN, zero signs as IEEE says); an empty list on either side is refused and leaves the result untouched.",
         rest="subtraction of trees and of other kinds of data (points, vectors, text), the reference application's own wording of its longest-list rule for trees, and its diagnostics on the component", corpus="eight shared list cases (equal lengths, either list longer, single numbers, three empty-list refusals) and six IEEE special-value cases",
         tol="relative 1e-12 (NaN, infinities and zero signs exact)"),
    dict(id="D8-GH-MATHS-0111", test="FamCensusTwentyFourMultiplication", op="Multiply", table="k_mul", fn="CheckBinary", arg="1", groups=["c1", "c2", "c3", "c4"], split="D8-GH-SPLITB-8502",
         statement="Dino 8 provides Multiplication (Maths > Operators) on lists of numbers: the result has one number per place of the longer list, each the product of the numbers at that place, the shorter list repeating its last number; values follow IEEE double arithmetic (zero times infinity is NaN, overflow gives infinity, underflow gives zero, zero signs as IEEE says); an empty list on either side is refused and leaves the result untouched.",
         rest="multiplication of trees and of other kinds of data (vectors by numbers, matrices, complex numbers), and the component's diagnostics", corpus="eight shared list cases and six IEEE special-value cases",
         tol="relative 1e-12 (NaN, infinities and zero signs exact)"),
    dict(id="D8-GH-MATHS-0112", test="FamCensusTwentyFourDivision", op="Divide", table="k_div", fn="CheckBinary", arg="2", groups=["c1", "c2", "c3", "c4"], split="D8-GH-SPLITB-8503",
         statement="Dino 8 provides Division (Maths > Operators) on lists of numbers: the result has one number per place of the longer list, each the quotient a / b of the numbers at that place, the shorter list repeating its last number; division by zero is not an error: it gives plus or minus infinity by the signs of the operands and 0/0 gives NaN, infinity over infinity is NaN, a finite number over infinity is zero; an empty list on either side is refused and leaves the result untouched.",
         rest="integer division, remainder, division of trees and of other kinds of data, and the node diagnostic raised on division by zero", corpus="eight shared list cases and seven IEEE special-value cases",
         tol="relative 1e-12 (NaN, infinities and zero signs exact)"),
    dict(id="D8-GH-MATHS-0113", test="FamCensusTwentyFourNegative", op="Negative", table="k_neg", fn="CheckNegative", arg="", groups=["c1", "c2", "c3"], split="D8-GH-SPLITB-8504",
         statement="Dino 8 provides Negative (Maths > Operators) on a list of numbers: every number changes sign, so zero becomes negative zero and the reverse, infinities swap and NaN stays NaN; an empty list gives an empty list.",
         rest="negation of trees and of other kinds of data (vectors, text), and the component's diagnostics", corpus="seven lists (ordinary numbers, a single number, both zeros, infinities, NaN, empty)",
         tol="relative 1e-12 (NaN, infinities and zero signs exact)"),
    dict(id="D8-GH-MATHS-0114", test="FamCensusTwentyFourPower", op="Power", table="k_pow", fn="CheckBinary", arg="3", groups=["c1", "c2", "c3", "c4"], split="D8-GH-SPLITB-8505",
         statement="Dino 8 provides Power (Maths > Operators) on lists of numbers: the result has one number per place of the longer list, each a raised to the power b at that place, the shorter list repeating its last number; special values follow the ISO C pow rules (0 to the power 0 is 1, 0 to a negative power is infinity, a negative base with a fractional exponent is NaN, 1 to a NaN power is 1, NaN to the power 0 is 1); an empty list on either side is refused and leaves the result untouched.",
         rest="powers of trees and of other kinds of data (complex numbers, vectors), the reference application's own handling of out-of-range results, and the component's diagnostics", corpus="eight shared list cases and nine special and ordinary power cases",
         tol="relative 1e-12 (NaN and infinities exact)"),
    dict(id="D8-GH-MATHS-0129", test="FamCensusTwentyFourGateMajority", op="Majority3", table="k_maj", fn="CheckMajority", arg="", groups=["c1", "c2"], split="D8-GH-SPLITB-8506",
         statement="Dino 8 provides Gate Majority (Maths > Operators) for three truth values: the result is true exactly when at least two of the three are true; all eight combinations are pinned.",
         rest="gates with other numbers of inputs, trees of truth values, and the component's own port names", corpus="the full truth table of eight rows (four true, four false)",
         tol="exact truth value"),
    dict(id="D8-GH-MATHS-0132", test="FamCensusTwentyFourSinc", op="Sinc", table="k_sinc", fn="CheckUnary", arg="0", groups=["c1", "c2", "c3"], split="D8-GH-SPLITB-8507",
         statement="Dino 8 provides Sinc (Maths > Trig) as sin(x)/x with the value 1 at x = 0 (either zero), x in radians; NaN and infinite inputs are refused and leave the result untouched. Expected values come from math.sin and, below 1e-4, from the series 1 - x^2/6 + x^4/120.",
         rest="the normalised form sin(pi x)/(pi x), lists and trees of inputs, angle units other than radians, and the component's own port names", corpus="six values away from zero, five values at and near zero (down to 1e-8) and three refusals",
         tol="absolute 1e-12 (1e-14 at 1e-5)"),
    dict(id="D8-GH-MATHS-0133", test="FamCensusTwentyFourArcCosine", op="ArcCosine", table="k_acos", fn="CheckUnary", arg="1", groups=["c1", "c2", "c3"], split="D8-GH-SPLITB-8508",
         statement="Dino 8 provides ArcCosine (Maths > Trig): the angle in radians in 0..pi whose cosine is x for x in -1..1 (1 gives 0, 0 gives pi/2, -1 gives pi); an x just outside the range (the next double above 1, below -1, or 1.0000000001 in size), NaN or infinity is refused and leaves the result untouched.",
         rest="angle units other than radians, complex results outside -1..1, lists and trees of inputs, and the component's own port names", corpus="four interior values, three special values and six refusals including both sides of the limit",
         tol="absolute 1e-12"),
    dict(id="D8-GH-MATHS-0134", test="FamCensusTwentyFourArcTangent", op="ArcTangent", table="k_atan", fn="CheckUnary", arg="2", groups=["c1", "c2", "c3"], split="D8-GH-SPLITB-8509",
         statement="Dino 8 provides ArcTangent (Maths > Trig) with one argument: the angle in radians in -pi/2..pi/2 whose tangent is x, with the limits plus and minus pi/2 for infinite x; NaN is refused and leaves the result untouched.",
         rest="the two-argument form atan2(y, x), angle units other than radians, lists and trees of inputs, and the component's own port names", corpus="five ordinary values, three limit values and the NaN refusal",
         tol="absolute 1e-12"),
    dict(id="D8-GH-MATHS-0135", test="FamCensusTwentyFourSecant", op="Secant", table="k_sec", fn="CheckUnary", arg="3", groups=["c1", "c2", "c3"], split="D8-GH-SPLITB-8510",
         statement="Dino 8 provides Secant (Maths > Trig) as 1/cos(x) with x in radians; no x is refused for a zero cosine (the double nearest pi/2 gives a value near 1.633e16); NaN and infinite inputs are refused and leave the result untouched.",
         rest="angle units other than radians, a diagnostic for results near the poles, lists and trees of inputs, and the component's own port names", corpus="seven ordinary values, two values near the pole and three refusals",
         tol="relative 1e-12 (1e-9 at the pole value)"),
    dict(id="D8-GH-MATHS-0136", test="FamCensusTwentyFourCoTangent", op="CoTangent", table="k_cot", fn="CheckUnary", arg="4", groups=["c1", "c2", "c3"], split="D8-GH-SPLITB-8511",
         statement="Dino 8 provides CoTangent (Maths > Trig) as cos(x)/sin(x) with x in radians; x = 0 (either zero, whose sine is zero) is refused, the double nearest pi gives about -8.2e15 and is accepted; NaN and infinite inputs are refused and leave the result untouched.",
         rest="angle units other than radians, a tolerance around the poles, lists and trees of inputs, and the component's own port names", corpus="six ordinary values, two near-pole values and five refusals",
         tol="relative 1e-12 (1e-9 and 1e-6 at the near-pole values)"),
    dict(id="D8-GH-MATHS-0144", test="FamCensusTwentyFourCube", op="Cube", table="k_cube", fn="CheckUnary", arg="5", groups=["c1", "c2", "c3"], split="D8-GH-SPLITB-8512",
         statement="Dino 8 provides Cube (Maths > Polynomials) as x*x*x in double arithmetic; a cube that underflows to zero is accepted, a cube that overflows to infinity (x beyond about 5.6e102 in size, pinned between 5e102 accepted and 6e102 refused) and a NaN input are refused and leave the result untouched.",
         rest="the exact position of the overflow limit between 5e102 and 6e102, cubes of other kinds of data, lists and trees of inputs, and the component's own port names", corpus="six ordinary values, seven values around the overflow limit and the NaN refusal",
         tol="relative 1e-12 (1e-9 at the largest values)"),
    dict(id="D8-GH-MATHS-0150", test="FamCensusTwentyFourTriangleTrigonometry", op="TriangleAngles", table="k_tri", fn="CheckTriangle", arg="", groups=["c1", "c2", "c3"], split="D8-GH-SPLITB-8513",
         statement="Dino 8 provides Triangle Trigonometry (Maths > Trig) for three side lengths a, b, c: the three angles in radians opposite those sides by the law of cosines (they sum to pi and obey the law of sines); sides that are not finite and above zero, or where one side is not shorter than the sum of the other two (flat triangles included), are refused and leave the results untouched.",
         rest="the other input combinations of the component (angle-side-angle, side-angle-side, two angles and a side), the output of the area and perimeter, and the component's own port names", corpus="nine triangles (right, equilateral, isosceles, scalene, reordered, thin, tiny, huge) and ten refusals including the flat case on each side",
         tol="absolute 1e-9 on each angle"),
    dict(id="D8-GH-MATHS-0140", test="FamCensusTwentyFourDivideDomain2", op="DivideDomain2", table="k_dom", fn="CheckDivideDomain", arg="", groups=["c1", "c2", "c3"], split="D8-GH-SPLITB-8514",
         statement="Dino 8 provides Divide Domain2 (Maths > Domain): a rectangle given by a u range and a v range is cut into nu by nv equal cells, listed with u changing fastest and v slowest, each cell holding its own u and v range (reversed ranges step downwards, a zero-width range gives zero-width cells); counts below 1, non-finite ends and more than a million cells are refused and leave the result untouched.",
         rest="the order in which the reference application lists the cells and whether its output is a tree, the cell limit of the reference application, and the component's own port names", corpus="nine divisions with exact rational cell edges, the one-million-cell limit accepted, and twelve refusals",
         tol="relative 1e-12"),
    dict(id="D8-GH-MATHS-0141", test="FamCensusTwentyFourFindDomain", op="FindDomain", table="k_find", fn="CheckFindDomain", arg="", groups=["c1", "c2", "c3", "c4"], split="D8-GH-SPLITB-8515",
         statement="Dino 8 provides Find Domain (Maths > Domain): for a list of intervals and a number it returns the index (from 0) of the first interval that contains the number, interval ends included, whichever end is larger (a reversed interval holds the same numbers); a NaN, an empty list or a number in no interval is refused and leaves the index untouched.",
         rest="the reference application's own result for a number in no interval (an index of -1 or a null), two-dimensional domains, and the component's own port names", corpus="thirteen searches (inside, ends, overlap, reversed intervals) and nine refusals including numbers one step outside an end",
         tol="exact index"),
    dict(id="D8-GH-MATHS-0156", test="FamCensusTwentyFourClamp", op="Clamp", table="k_clamp", fn="CheckClamp", arg="", groups=["c1", "c2", "c3", "c4"], split="D8-GH-SPLITB-8516",
         statement="Dino 8 provides Clamp (Maths > Util): a number is limited to the closed range between two given ends (the ends may come in either order); a number inside, or equal to an end, is unchanged (including the sign of a zero: -0 stays -0 and +0 stays +0; equal ends keep the roles they were given, so a number clamped to the pair -0, +0 comes out as the end it passed), infinities clamp to the ends; NaN in any argument is refused and leaves the result untouched.",
         rest="clamping to a domain object, trees of inputs, and the component's own port names", corpus="eighteen clampings (inside, at the ends, zeros of both signs at and as the ends, outside, a one-point range, reversed ends) and three NaN refusals",
         tol="exact value"),
    dict(id="D8-GH-MATHS-0157", test="FamCensusTwentyFourExtremes", op="Extremes", table="k_ext", fn="CheckExtremes", arg="", groups=["c1", "c2", "c3"], split="D8-GH-SPLITB-8517",
         statement="Dino 8 provides Extremes (Maths > Util): the lowest and the highest number of a list (of equal numbers, such as +0 and -0, the first one in the list is returned); a list with a NaN in any place, or an empty list, is refused and leaves both results untouched.",
         rest="extremes of a tree per branch, extremes of the domain objects, the indices of the extremes, and the component's own port names", corpus="eleven lists (unsorted, the lowest last, the highest first, single, equal, negative, infinite, zeros of both signs) and four refusals",
         tol="exact values"),
    dict(id="D8-GH-MATHS-0159", test="FamCensusTwentyFourWeightedAverage", op="WeightedAverage", table="k_wav", fn="CheckWeighted", arg="", groups=["c1", "c2", "c3"], split="D8-GH-SPLITB-8518",
         statement="Dino 8 provides Weighted Average (Maths > Util): the sum of value times weight over the sum of the weights (negative and zero weights allowed); lists of different length, empty lists, a weight sum of exactly zero, and a result that is not finite are refused and leave the result untouched.",
         rest="weights given as a tree or a shorter list repeated, the average of vectors and points, and the component's own port names", corpus="seven means by exact rational arithmetic and six refusals",
         tol="relative 1e-12"),
    dict(id="D8-GH-MATHS-0161", test="FamCensusTwentyFourComplexArgument", op="ComplexArgument", table="k_cplx", fn="CheckComplex", arg="", groups=["c1", "c2", "c3"], split="D8-GH-SPLITB-8519",
         statement="Dino 8 provides Complex Argument (Maths > Util) for a number re + i im given by its two parts: the angle in radians from the positive real axis in (-pi, pi] (the negative real axis gives plus pi for a positive-zero imaginary part and minus pi for a negative-zero one), and the modulus; the origin and non-finite parts are refused and leave both results untouched.",
         rest="complex numbers given as the reference application's own complex value, trees of inputs, and the component's own port names", corpus="four quadrants, seven axis and extreme-size cases, and six refusals; the oracle is cmath.phase and abs",
         tol="relative 1e-12 on both outputs"),
    dict(id="D8-GH-SETS-0098", test="FamCensusTwentyFourSetDifference", op="SetDifference", table="k_sd", fn="CheckPair", arg="0", groups=["c1", "c2", "c3"], split="D8-GH-SPLITB-8520",
         statement="Dino 8 provides Set Difference (Sets > Sets) on lists of text items: the items of the first list that are not in the second, each listed once, in the order of their first appearance in the first list; text compares by content with case counting, an empty text is an item, and an empty list on either side is allowed.",
         rest="sets of numbers and other kinds of data, the second output of the component (the reverse difference), the exact meaning of the (S) variant, and the component's own port names", corpus="thirteen list pairs; the oracle is python membership with first-appearance order",
         tol="exact list equality"),
    dict(id="D8-GH-SETS-0100", test="FamCensusTwentyFourDisjoint", op="Disjoint", table="k_dj", fn="CheckPair", arg="1", groups=["c1", "c2", "c3"], split="D8-GH-SPLITB-8521",
         statement="Dino 8 provides Disjoint (Sets > Sets) on lists of text items: true when the two lists have no item in common and false when they share at least one (text compares by content with case counting; an empty list is disjoint from every list, an empty text counts as an item).",
         rest="sets of numbers and other kinds of data, and the component's own port names and outputs", corpus="twelve list pairs; the oracle is python set.isdisjoint",
         tol="exact truth value"),
    dict(id="D8-GH-SETS-0104", test="FamCensusTwentyFourFindSimilarMember", op="FindSimilar", table="k_sim", fn="CheckSimilar", arg="", groups=["c1", "c2", "c3", "c4"], split="D8-GH-SPLITB-8522",
         statement="Dino 8 provides Find Similar Member (Sets > Sets) on a list of numbers and a target number: the index (from 0) and value of the member with the smallest distance to the target, the first of equally near members winning; an empty list, a NaN or infinite target, or a NaN or infinite member is refused and leaves both results untouched; distances beyond the double range (huge members of opposite signs) are compared without overflow.",
         rest="the reference application's second closest member, its output for lists of points or text, and the result for infinite numbers (here refused, not pinned to any reference behaviour), and the component's own port names", corpus="seven nearest cases, five tie cases, seven huge-value cases and twelve refusals; the oracle is python min over the distance",
         tol="exact index and value"),
    dict(id="D8-GH-SETS-0108", test="FamCensusTwentyFourSortText", op="SortText", table="k_sort", fn="CheckSort", arg="", groups=["c1", "c2", "c3"], split="D8-GH-SPLITB-8523",
         statement="Dino 8 provides Sort Text (Sets > Text) with ordinal ascending order: texts compare byte by byte (as UTF-8), so upper case letters sort before lower case, digits before letters, a prefix before its extensions and the empty text first; an empty list sorts to an empty list.",
         rest="culture-aware comparison (accents, case folding, numbers inside text), sorting of keys together with values, descending order, and the component's own port names", corpus="twelve lists; the oracle is python sorted over the UTF-8 bytes",
         tol="exact list equality"),
    dict(id="D8-GH-SETS-0110", test="FamCensusTwentyFourStreamFilter", op="StreamFilter", table="k_stream", fn="CheckStream", arg="", groups=["c1", "c2"], split="D8-GH-SPLITB-8524",
         statement="Dino 8 provides Stream Filter (Sets > Tree): of several input lists the one numbered by the gate (from 0) is passed on whole (an empty list is a valid choice); a gate that is negative or not below the number of lists is refused and leaves the result untouched.",
         rest="routing of trees by branch, wrapping or clamping of the gate, boolean gates, and the component's own port names", corpus="five selections and six refusals",
         tol="exact lists"),
    dict(id="D8-GH-XFORM-0033", test="FamCensusTwentyFourRotateDirection", op="RotateDirection", table="k_rot", fn="CheckRotate", arg="", groups=["c1", "c2", "c3", "c4"], split="D8-GH-SPLITB-8525",
         statement="Dino 8 provides Rotate Direction (Transform > Euclidean) on a point: the point is turned about the centre by the shortest rotation that carries the first direction onto the second (axis along the cross product of the two directions, direction lengths do not matter, the centre and points on the axis stay); parallel directions (cross product of the unit directions below 1e-12, pinned between a sine of 5e-13, treated as parallel, and 2e-12, turned) leave the point as it is; opposite directions, zero or non-finite arguments are refused and leave the point untouched.",
         rest="rotating whole geometry objects, the exact position of the parallel limit between 5e-13 and 2e-12, the choice of axis for opposite directions, and the component's own port names", corpus="six rotations about the origin, three about other centres, eight parallel or nearly parallel cases, and twelve refusals; the oracle is a unit-quaternion rotation",
         tol="absolute 1e-9"),
]
CLAUSES = {
    "D8-GH-MATHS-0110": {"c1": "element-wise difference of equal lists", "c2": "the shorter list repeats its last number", "c3": "IEEE special values", "c4": "empty lists refused"},
    "D8-GH-MATHS-0111": {"c1": "element-wise product of equal lists", "c2": "the shorter list repeats its last number", "c3": "IEEE special values", "c4": "empty lists refused"},
    "D8-GH-MATHS-0112": {"c1": "element-wise quotient of equal lists", "c2": "the shorter list repeats its last number", "c3": "division by zero and infinities", "c4": "empty lists refused"},
    "D8-GH-MATHS-0113": {"c1": "every number changes sign", "c2": "zero signs, infinities and NaN", "c3": "empty list"},
    "D8-GH-MATHS-0114": {"c1": "element-wise power of equal lists", "c2": "the shorter list repeats its last number", "c3": "special values of pow", "c4": "empty lists refused"},
    "D8-GH-MATHS-0129": {"c1": "true when at least two inputs are true", "c2": "false otherwise"},
    "D8-GH-MATHS-0132": {"c1": "sin(x)/x away from zero", "c2": "value 1 at zero and the series near zero", "c3": "non-finite refused"},
    "D8-GH-MATHS-0133": {"c1": "interior values", "c2": "the end values", "c3": "outside -1..1 refused"},
    "D8-GH-MATHS-0134": {"c1": "ordinary values", "c2": "infinite limits and huge values", "c3": "NaN refused"},
    "D8-GH-MATHS-0135": {"c1": "1/cos(x) values", "c2": "values at the pole stay finite", "c3": "non-finite refused"},
    "D8-GH-MATHS-0136": {"c1": "cos(x)/sin(x) values", "c2": "near-pole values stay finite", "c3": "zero sine and non-finite refused"},
    "D8-GH-MATHS-0144": {"c1": "x*x*x values", "c2": "the overflow limit and underflow", "c3": "NaN refused"},
    "D8-GH-MATHS-0150": {"c1": "the angles of typical triangles", "c2": "angles follow the side order, extreme sizes", "c3": "flat, impossible and invalid sides refused"},
    "D8-GH-MATHS-0140": {"c1": "cell ranges and the u-fastest order", "c2": "reversed, uneven and degenerate domains", "c3": "the cell limit and refusals"},
    "D8-GH-MATHS-0141": {"c1": "the first containing interval", "c2": "ends included and overlap", "c3": "reversed intervals", "c4": "no interval, NaN and empty list refused"},
    "D8-GH-MATHS-0156": {"c1": "inside the range and at its ends", "c2": "clamped to an end", "c3": "ends given in either order", "c4": "NaN refused"},
    "D8-GH-MATHS-0157": {"c1": "lowest and highest of a list", "c2": "single, equal, negative and infinite", "c3": "empty list and NaN refused"},
    "D8-GH-MATHS-0159": {"c1": "sum of value times weight over sum of weights", "c2": "scaling, negative and zero weights", "c3": "mismatches, zero sum, overflow refused"},
    "D8-GH-MATHS-0161": {"c1": "angle of the four quadrants", "c2": "axes, signed zero, extreme sizes and the modulus", "c3": "origin and non-finite parts refused"},
    "D8-GH-SETS-0098": {"c1": "items of the first list not in the second", "c2": "each item once, first-appearance order", "c3": "case, empty lists and empty text"},
    "D8-GH-SETS-0100": {"c1": "true when nothing is shared", "c2": "false when an item is shared", "c3": "case, empty lists and empty text"},
    "D8-GH-SETS-0104": {"c1": "the nearest member", "c2": "ties go to the first", "c3": "target beyond the ends", "c4": "empty list and NaN refused"},
    "D8-GH-SETS-0108": {"c1": "ascending order of plain words", "c2": "ordinal byte order", "c3": "empty, single, repeated and empty text"},
    "D8-GH-SETS-0110": {"c1": "the numbered list is passed on whole", "c2": "a gate out of range is refused"},
    "D8-GH-XFORM-0033": {"c1": "rotation about the origin carrying one direction onto the other", "c2": "rotation about another centre", "c3": "parallel directions leave the point", "c4": "zero, opposite and non-finite refused"},
}


def call(r, g):
    fn, tab, row = r["fn"], r["table"], r["id"]
    if fn in ("CheckBinary", "CheckUnary", "CheckPair"):
        return f'{NS}::{fn}("{row}", {r["arg"]}, {NS}::{tab}, "{g}");'
    return f'{NS}::{fn}("{row}", {NS}::{tab}, "{g}");'


def build():
    data = ["// GENERATED by tools/xo/family_harness/gen_censustwentyfour.py - do not edit; regenerate with the script.",
            "// Case tables of the census24 family. Every expected value comes from the Python oracles named in the generator.",
            "#pragma once", "", "#include <limits>", "#include <vector>", "", '#include "../fam_censustwentyfour_types.h"', "", f"namespace {NS} {{", ""]
    for tab, (ty, lines) in OUT.items():
        data.append(f"inline const std::vector<{ty}> {tab} = {{")
        data += ["    " + ln + "," for ln in lines]
        data += ["};", ""]
    data.append(f"}}  // namespace {NS}")
    tests = ["// GENERATED by tools/xo/family_harness/gen_censustwentyfour.py - do not edit; regenerate with the script.",
             "// One registered test per Register row; each runs only its own row's cases from data/fam_censustwentyfour_data.h through fam_censustwentyfour_support.h.",
             '#include "data/fam_censustwentyfour_data.h"', '#include "fam_censustwentyfour_support.h"', '#include "test_registry.h"', ""]
    for r in ROWS:
        tests.append(f"D8_EXTRA_TEST({r['test']}) {{")
        for g in r["groups"]:
            tests.append(f"  // clause: {r['id']} {g}")
            tests.append("  " + call(r, g))
        tests += ["}", ""]
    rows = []
    for r in ROWS:
        cl = CLAUSES[r["id"]]
        names = "; ".join(f"{g}: {cl[g]}" for g in r["groups"])
        rows.append({"id": r["id"], "test": "extra::" + r["test"], "op": r["op"], "split_id": r["split"], "program": "grasshopper", "statement": r["statement"],
                     "corpus": r["corpus"], "tolerance": {"class": "EXACT" if r["tol"].startswith("exact") else "ABSOLUTE", "threshold": r["tol"]},
                     "rest": r["rest"], "clauses": [{"id": g, "text": cl[g]} for g in r["groups"]],
                     "notes": f"P2 census24 2026-12-30: narrowed to the clauses {names}; independent Python oracle in tools/xo/family_harness/gen_censustwentyfour.py; remainder row {r['split']}."})
    return {"dino8-kernel/tests/extra/data/fam_censustwentyfour_data.h": "\n".join(data) + "\n",
            "dino8-kernel/tests/extra/fam_censustwentyfour_tests.cpp": "\n".join(tests),
            "tools/xo/family_harness/censustwentyfour_rows.json": json.dumps(rows, indent=1, ensure_ascii=False, sort_keys=True) + "\n"}


def main():
    outs = build()
    bad = 0
    for rel, text in outs.items():
        path = os.path.join(ROOT, rel)
        if "--check" in sys.argv:
            if not os.path.exists(path) or open(path, encoding="utf-8").read() != text:
                print("DIFFERS:", rel)
                bad = 1
        else:
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, "w", encoding="utf-8", newline="\n") as f:
                f.write(text)
    print("check failed" if bad else "ok", {t: len(OUT[t][1]) for t in OUT})
    return bad


sys.exit(main())
