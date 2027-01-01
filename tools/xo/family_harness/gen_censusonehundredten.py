#!/usr/bin/env python3
"""Oracle generator of the census110 family (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censusonehundredten_data.h, dino8-kernel/tests/extra/fam_censusonehundredten_tests.cpp and
tools/xo/family_harness/censusonehundredten_rows.json. `--check` fails when a committed output differs.

Oracles (all outside the C++ under test): exact Fraction arithmetic for the tolerance comparison, the colour rounding and the blend; datetime for the calendar
and the seconds; cmath for the complex numbers; itertools.product, list slicing and index arithmetic for the list and tree rows; str.strip for the trim; range()
for the character series; colorsys for the hue, saturation and value; Fraction for the repeated smoothing passes.
The spec table SPEC below holds, in my own words, the name, the types, the ranges and the defaults of every component as Dino 8 defines them.
"""
import cmath
import colorsys
import datetime
import itertools
import json
import math
import os
import random
import sys
from fractions import Fraction

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
NS = "fam_censusonehundredten"
INF = float("inf")
NAN = float("nan")


def d(v):
    return repr(float(v))


def q(s):
    """C++ string literal of a python str read as bytes (latin-1); printable ASCII stays, everything else is an octal escape"""
    out = []
    for ch in s.encode("latin-1"):
        c = chr(ch)
        if ch in (34, 92, 63) or ch < 32 or ch > 126:
            out.append("\\%03o" % ch)
        else:
            out.append(c)
    lit = '"' + "".join(out) + '"'
    return "std::string(%s, %d)" % (lit, len(s)) if "\x00" in s else lit


def lst(xs):
    return "{" + ", ".join(q(x) for x in xs) + "}"


def nums(xs):
    return lst(d(x) for x in xs)


def ints(xs):
    return lst(str(x) for x in xs)


def b(x):
    return "true" if x else "false"


def bol(xs):
    return lst("1" if x else "0" for x in xs)


OUT = {}


def case(table, label, clause, ins=(), in2=(), in3=(), refuse=False, want=(), want2=(), tol=0.0):
    OUT.setdefault(table, ("Case", []))[1].append(
        "{%s, %s, %s, %s, %s, %s, %s, %s, %s}" % (q(label), q(clause), ins if isinstance(ins, str) else lst(ins), in2 if isinstance(in2, str) else lst(in2),
                                                   in3 if isinstance(in3, str) else lst(in3), b(refuse), want if isinstance(want, str) else lst(want),
                                                   want2 if isinstance(want2, str) else lst(want2), d(tol)))


# ------------------------------------------------------------------ 0121 Smaller Than (double difference oracle)
def smaller_oracle(a, bb, tol):
    diff = bb - a  # python floats are IEEE doubles: the claim is about the rounded double difference
    return diff > tol, diff >= -tol


def t01(x):
    return "1" if x else "0"


for lab, a, bb, tol, cl in [
    ("plain less", 1.0, 2.0, 0.0, "c1"), ("plain greater", 2.0, 1.0, 0.0, "c1"), ("equal", 1.0, 1.0, 0.0, "c1"), ("zero and negative zero", -0.0, 0.0, 0.0, "c1"),
    ("difference equals tolerance", 0.0, 1.0, 1.0, "c1"), ("difference above tolerance", 0.0, 1.0, 0.5, "c1"), ("difference half equals tolerance", 0.0, 0.5, 0.5, "c1"),
    ("difference below tolerance", 0.0, 0.25, 0.5, "c1"), ("negative difference equals minus tolerance", 1.0, 0.5, 0.5, "c1"),
    ("negative difference beyond minus tolerance", 1.0, 0.25, 0.5, "c1"), ("negative difference inside tolerance", 1.0, 0.75, 0.5, "c1"),
    ("large equal numbers", 1e300, 1e300, 0.0, "c1"), ("one ulp above the tolerance edge", 0.0, 1.0000000000000002, 1.0, "c1"), ("one ulp below the tolerance edge", 0.0, 0.9999999999999999, 1.0, "c1"),
    ("one ulp beyond minus tolerance", 1.0, -0.0000000000000002 + 0.0, 1.0, "c1"),
    ("default-like zero tolerance greater", 5.0, 4.0, 0.0, "c2"), ("default-like zero tolerance less", -3.0, -2.0, 0.0, "c2"),
    ("tiny positive difference", 1.0, 1.0000000000000002, 0.0, "c2"), ("tiny negative difference", 1.0, 0.9999999999999999, 0.0, "c2"), ("negative zero tolerance", 1.0, 2.0, -0.0, "c2"),
    ("infinite tolerance is refused", 1.0, 2.0, INF, "c3"),
    ("rounded double difference equals the tolerance", -1e-17, 1.0, 1.0, "c1"), ("rounded double difference equals minus the tolerance", 1.0, -1e-17, -0.0 + 1.0, "c1"),
]:
    if cl != "c3":
        s, e = smaller_oracle(a, bb, tol)
        case("k_smaller", lab, cl, [d(a), d(bb), d(tol)], want=[t01(s), t01(e)])
    else:
        case("k_smaller", lab, cl, [d(a), d(bb), d(tol)], refuse=True)
for lab, a, bb, tol in [("a not a number", NAN, 1.0, 0.0), ("b not a number", 1.0, NAN, 0.0), ("tolerance not a number", 1.0, 2.0, NAN), ("a infinite", INF, 1.0, 0.0),
                        ("a minus infinite", -INF, 1.0, 0.0), ("b infinite", 1.0, INF, 0.0), ("b minus infinite", 1.0, -INF, 0.0), ("negative tolerance", 1.0, 2.0, -0.5),
                        ("tiny negative tolerance", 1.0, 2.0, -1e-300), ("tolerance minus infinite", 1.0, 2.0, -INF)]:
    case("k_smaller", lab, "c3", [d(a), d(bb), d(tol)], refuse=True)

# ------------------------------------------------------------------ 0149 Combine Date and Time (datetime oracle)
EPOCH = datetime.datetime(1970, 1, 1)


def dt_oracle(y, mo, dd, h, mi, s):
    t = datetime.datetime(y, mo, dd, h, mi, s)
    sec = int((t - EPOCH).total_seconds())
    return [str(sec), "%04d-%02d-%02dT%02d:%02d:%02d" % (y, mo, dd, h, mi, s)]


def dt_case(lab, cl, y, mo, dd, h, mi, s):
    case("k_datetime", lab, cl, [str(x) for x in (y, mo, dd, h, mi, s)], want=dt_oracle(y, mo, dd, h, mi, s))


def dt_refuse(lab, cl, *a):
    try:
        datetime.datetime(*a)
        raise SystemExit("oracle accepts a date the table refuses: %s" % (a,))
    except ValueError:
        pass
    case("k_datetime", lab, cl, [str(x) for x in a], refuse=True)


dt_case("epoch", "c1", 1970, 1, 1, 0, 0, 0)
dt_case("one second before the epoch", "c1", 1969, 12, 31, 23, 59, 59)
dt_case("turn of the century", "c1", 2000, 1, 1, 0, 0, 0)
dt_case("first day of the calendar", "c1", 1, 1, 1, 0, 0, 0)
dt_case("last second of the calendar", "c1", 9999, 12, 31, 23, 59, 59)
dt_case("time of day adds up", "c1", 2024, 5, 17, 13, 24, 35)
dt_case("small year is zero padded", "c1", 5, 3, 7, 1, 2, 3)
for y in (2023, 2024, 1900, 2000):
    for mo in range(1, 13):
        last = (datetime.date(y + (mo == 12), mo % 12 + 1, 1) - datetime.timedelta(days=1)).day
        dt_case("last day of %04d-%02d" % (y, mo), "c2", y, mo, last, 23, 59, 59)
        dt_case("first day of %04d-%02d" % (y, mo), "c2", y, mo, 1, 0, 0, 0)
rng = random.Random(110)
for i in range(40):
    y = rng.choice([rng.randint(1, 9999), rng.randint(1900, 2100)])
    mo = rng.randint(1, 12)
    last = (datetime.date(y + (mo == 12), mo % 12 + 1, 1) - datetime.timedelta(days=1)).day if y < 9999 or mo < 12 else 31
    dt_case("random date %d" % i, "c2", y, mo, rng.randint(1, last), rng.randint(0, 23), rng.randint(0, 59), rng.randint(0, 59))
for y in (1600, 2000, 2400, 2024, 1996, 4, 400, 8):
    dt_case("leap day %d" % y, "c3", y, 2, 29, 12, 0, 0)
    dt_case("day after the leap day %d" % y, "c3", y, 3, 1, 0, 0, 0)
for y in (1900, 2100, 2023, 1800, 100, 1, 9999):
    dt_refuse("no leap day %d" % y, "c3", y, 2, 29, 0, 0, 0)
    dt_case("last day of February %d" % y, "c3", y, 2, 28, 0, 0, 0)
for lab, a in [("month 0", (2020, 0, 1, 0, 0, 0)), ("month 13", (2020, 13, 1, 0, 0, 0)), ("month negative", (2020, -1, 1, 0, 0, 0)), ("day 0", (2020, 1, 0, 0, 0, 0)),
               ("day 32", (2020, 1, 32, 0, 0, 0)), ("April 31", (2020, 4, 31, 0, 0, 0)), ("June 31", (2020, 6, 31, 0, 0, 0)),
               ("September 31", (2020, 9, 31, 0, 0, 0)), ("November 31", (2020, 11, 31, 0, 0, 0)), ("February 30", (2020, 2, 30, 0, 0, 0)), ("day negative", (2020, 1, -1, 0, 0, 0)),
               ]:
    try:
        datetime.datetime(*a)
        raise SystemExit("accepted " + lab)
    except ValueError:
        case("k_datetime", lab, "c4", [str(x) for x in a], refuse=True)
for lab, a in [("year 0", (0, 1, 1, 0, 0, 0)), ("year 10000", (10000, 1, 1, 0, 0, 0)), ("year negative", (-1, 1, 1, 0, 0, 0))]:
    case("k_datetime", lab, "c4", [str(x) for x in a], refuse=True)
for lab, a in [("hour 24", (2020, 1, 1, 24, 0, 0)), ("hour negative", (2020, 1, 1, -1, 0, 0)), ("minute 60", (2020, 1, 1, 0, 60, 0)), ("minute negative", (2020, 1, 1, 0, -1, 0)),
               ("second 60", (2020, 1, 1, 0, 0, 60)), ("second negative", (2020, 1, 1, 0, 0, -1))]:
    case("k_datetime", lab, "c5", [str(x) for x in a], refuse=True)
dt_case("23:59:59 is the last time of day", "c5", 2020, 1, 1, 23, 59, 59)
dt_case("00:59:00", "c5", 2020, 1, 1, 0, 59, 0)
dt_case("00:00:59", "c5", 2020, 1, 1, 0, 0, 59)
dt_case("01:00:00", "c5", 2020, 1, 1, 1, 0, 0)
dt_case("00:01:00", "c5", 2020, 1, 1, 0, 1, 0)
dt_case("00:00:01", "c5", 2020, 1, 1, 0, 0, 1)

# ------------------------------------------------------------------ 0155 Smooth Numbers (exact Fraction passes)
def smooth_oracle(v, s, it):
    cur = [Fraction(x) for x in v]
    s = Fraction(s)
    for _ in range(it):
        nxt = list(cur)
        for i in range(1, len(cur) - 1):
            nxt[i] = cur[i] + s * ((cur[i - 1] + cur[i + 1]) / 2 - cur[i])
        cur = nxt
    return [float(x) for x in cur]


def smooth_case(lab, cl, v, s, it, tol=1e-12):
    case("k_smooth", lab, cl, [d(s), str(it)], [d(x) for x in v], want=[d(x) for x in smooth_oracle(v, s, it)], tol=tol)


smooth_case("spike one pass half strength", "c1", [0, 0, 8, 0, 0], 0.5, 1)
smooth_case("spike one pass full strength", "c1", [0, 0, 8, 0, 0], 1.0, 1)
smooth_case("ramp stays a ramp", "c1", [0, 1, 2, 3, 4], 0.75, 3)
smooth_case("quarter strength", "c1", [1, 5, 2, 8, 3, 7], 0.25, 1)
smooth_case("three numbers", "c1", [2, 10, 4], 0.5, 1)
smooth_case("zero strength changes nothing", "c2", [1, 5, 2, 8, 3], 0.0, 4)
smooth_case("zero iterations change nothing", "c2", [1, 5, 2, 8, 3], 0.5, 0)
smooth_case("constant list", "c2", [3, 3, 3, 3], 0.5, 5)
smooth_case("empty list", "c2", [], 0.5, 2)
smooth_case("one number", "c2", [4], 0.5, 2)
smooth_case("two numbers", "c2", [4, 9], 0.5, 2)
smooth_case("many passes flatten toward a line", "c3", [0, 9, 0, 9, 0, 9, 0], 0.5, 12)
smooth_case("passes use the previous pass, not the updated numbers", "c3", [0, 0, 8, 0, 0, 0], 1.0, 2)
smooth_case("negative numbers", "c3", [-4, 2, -6, 8], 0.5, 2)
smooth_case("large iteration count", "c3", [1, 2, 3, 10, 3, 2, 1], 0.5, 200)
for lab, s, it, v in [("strength below 0", -0.25, 1, [1, 2, 3]), ("strength above 1", 1.25, 1, [1, 2, 3]), ("strength not a number", NAN, 1, [1, 2, 3]), ("strength infinite", INF, 1, [1, 2, 3]),
                      ("negative iterations", 0.5, -1, [1, 2, 3]), ("a number not finite", 0.5, 1, [1, NAN, 3]), ("an infinite number", 0.5, 1, [1, 2, INF]),
                      ("an infinite end number", 0.5, 1, [-INF, 2, 3]), ("strength just above 1", 1.0000000000000002, 1, [1, 2, 3])]:
    case("k_smooth", lab, "c4", [d(s), str(it)], [d(x) for x in v], refuse=True)
smooth_case("strength exactly 1 is accepted", "c4", [1, 2, 6], 1.0, 1)
smooth_case("strength exactly 0 is accepted", "c4", [1, 2, 6], 0.0, 1)

# ------------------------------------------------------------------ 0160 Create Complex (cmath oracle)
def complex_case(lab, cl, mode, x, y, tol=None):
    if tol is None:
        tol = -1e-12 if max(abs(x), abs(y)) >= 1e100 else 1e-12  # huge inputs: relative tolerance, hypot may differ in the last bits between libm implementations
    if mode == "P":
        z = complex(x, y + 0.0)
        want = [d(abs(z)), d(cmath.phase(z))]
    else:
        z = cmath.rect(x, y)
        want = [d(z.real), d(z.imag)]
    case("k_complex", lab, cl, [mode, d(x), d(y)], want=want, tol=tol)


for lab, x, y in [("three four five", 3.0, 4.0), ("negative real", -3.0, 4.0), ("negative both", -3.0, -4.0), ("negative imaginary", 3.0, -4.0), ("positive real axis", 2.5, 0.0),
                  ("negative real axis", -2.5, 0.0), ("negative real axis with negative zero", -2.5, -0.0), ("positive imaginary axis", 0.0, 7.0), ("negative imaginary axis", 0.0, -7.0),
                  ("zero", 0.0, 0.0), ("tiny", 1e-200, 1e-200), ("huge", 1e200, -1e200), ("one one", 1.0, 1.0), ("minus one minus one", -1.0, -1.0), ("half turn", -1.0, 1e-16)]:
    complex_case(lab, "c1", "P", x, y)
for lab, m, a in [("unit at zero", 1.0, 0.0), ("unit at quarter turn", 1.0, math.pi / 2), ("unit at half turn", 1.0, math.pi), ("modulus 5 at 0.9272952180016122", 5.0, 0.9272952180016122),
                  ("negative angle", 2.0, -1.0), ("angle beyond a full turn", 2.0, 7.0), ("large negative angle", 3.0, -10.5), ("modulus zero", 0.0, 1.0), ("tiny modulus", 1e-300, 2.0),
                  ("modulus 10 at 30 degrees", 10.0, math.pi / 6), ("modulus 10 at 60 degrees", 10.0, math.pi / 3), ("three quarter turn", 4.0, 3 * math.pi / 2)]:
    complex_case(lab, "c2", "R", m, a)
for lab, x, y in [("round trip 1", 3.0, 4.0), ("round trip 2", -1.5, 2.25), ("round trip 3", -7.0, -0.5)]:
    z = complex(x, y)
    case("k_complex", lab + " (polar of the oracle, back to rectangular)", "c3", ["R", d(abs(z)), d(cmath.phase(z))], want=[d(x), d(y)], tol=1e-12)
for lab, mode, x, y in [("real not a number", "P", NAN, 1.0), ("imaginary not a number", "P", 1.0, NAN), ("real infinite", "P", INF, 1.0), ("imaginary minus infinite", "P", 1.0, -INF),
                        ("modulus negative", "R", -1.0, 0.5), ("modulus not a number", "R", NAN, 0.5), ("modulus infinite", "R", INF, 0.5), ("argument not a number", "R", 1.0, NAN),
                        ("argument infinite", "R", 1.0, INF), ("argument minus infinite", "R", 1.0, -INF), ("tiny negative modulus", "R", -1e-300, 0.5)]:
    case("k_complex", lab, "c4", [mode, d(x), d(y)], refuse=True)

# ------------------------------------------------------------------ 0094 Cross Reference (itertools.product)
def cross_case(lab, cl, a, bb):
    pr = list(itertools.product(a, bb))
    case("k_cross", lab, cl, a, bb, want=[x for x, _ in pr], want2=[y for _, y in pr])


cross_case("two by three", "c1", ["a", "b"], ["x", "y", "z"])
cross_case("three by two", "c1", ["a", "b", "c"], ["x", "y"])
cross_case("one by one", "c1", ["a"], ["x"])
cross_case("one by four", "c1", ["a"], ["w", "x", "y", "z"])
cross_case("four by one", "c1", ["w", "x", "y", "z"], ["a"])
cross_case("empty first", "c2", [], ["x", "y"])
cross_case("empty second", "c2", ["a", "b"], [])
cross_case("both empty", "c2", [], [])
cross_case("repeated items are kept", "c3", ["a", "a"], ["x", "x", "y"])
cross_case("empty texts and case", "c3", ["", "A", "a"], ["", "B"])
cross_case("same list twice", "c3", ["1", "2", "3"], ["1", "2", "3"])

# ------------------------------------------------------------------ 0095 Combine Data (index arithmetic)
def combine_oracle(a, bb, m):
    n = max(len(a), len(bb))
    return [a[i % len(a)] if m[i % len(m)] else bb[i % len(bb)] for i in range(n)]


def combine_case(lab, cl, a, bb, m):
    case("k_combine", lab, cl, a, bb, bol(m), want=combine_oracle(a, bb, m))


combine_case("all from the first", "c1", ["a", "b", "c"], ["x", "y", "z"], [True])
combine_case("all from the second", "c1", ["a", "b", "c"], ["x", "y", "z"], [False])
combine_case("alternating mask", "c1", ["a", "b", "c", "d"], ["w", "x", "y", "z"], [True, False])
combine_case("mask of three over six places", "c1", list("abcdef"), list("uvwxyz"), [True, True, False])
combine_case("mask as long as the lists", "c1", ["a", "b", "c"], ["x", "y", "z"], [False, True, False])
combine_case("first list longer", "c2", list("abcde"), ["x", "y"], [True, False])
combine_case("second list longer", "c2", ["a", "b"], list("vwxyz"), [False, True, True])
combine_case("first list longer, mask picks second", "c2", list("abcde"), ["x", "y"], [False])
combine_case("single items", "c2", ["a"], ["x"], [True, False, True])
combine_case("mask longer than the lists", "c3", ["a", "b"], ["x", "y"], [False, False, True, True, True])
combine_case("mask longer than the result", "c3", ["a", "b"], ["x", "y"], [True, False, True, False, True, True])
case("k_combine", "empty first list", "c4", [], ["x"], bol([True]), refuse=True)
case("k_combine", "empty second list", "c4", ["a"], [], bol([True]), refuse=True)
case("k_combine", "empty mask", "c4", ["a"], ["x"], [], refuse=True)
case("k_combine", "everything empty", "c4", [], [], [], refuse=True)

# ------------------------------------------------------------------ 0096 Sequence (exact running sums)
def series_oracle(start, steps, count):
    acc = Fraction(start)
    out = []
    for i in range(count):
        out.append(float(acc))
        acc += Fraction(steps[i % len(steps)])
    return out


def series_case(lab, cl, start, steps, count, tol=1e-12):
    case("k_series", lab, cl, [d(start), str(count)], [d(s) for s in steps], want=[d(x) for x in series_oracle(start, steps, count)], tol=tol)


series_case("single step", "c1", 0.0, [1.0], 6)
series_case("single step from ten", "c1", 10.0, [2.5], 5)
series_case("negative step", "c1", 3.0, [-0.5], 5)
series_case("zero step", "c1", 7.0, [0.0], 4)
series_case("two steps repeat", "c2", 0.0, [1.0, 2.0], 7)
series_case("three steps repeat", "c2", 1.0, [1.0, -1.0, 5.0], 8)
series_case("steps longer than the count", "c2", 0.0, [1.0, 10.0, 100.0, 1000.0], 3)
series_case("steps exactly used once", "c2", 0.0, [1.0, 10.0, 100.0], 4)
series_case("count zero gives an empty list", "c3", 5.0, [1.0], 0)
series_case("count one gives the start", "c3", 5.0, [1.0, 2.0], 1)
series_case("count two uses the first step only", "c3", 5.0, [1.0, 2.0], 2)
series_case("a long series stays exact", "c3", 0.0, [0.25], 1000, 1e-9)
series_case("tiny steps", "c3", 1.0, [1e-9, 2e-9], 6, 1e-15)
for lab, s, st, c in [("negative count", 0.0, [1.0], -1), ("no steps", 0.0, [], 3), ("no steps and count zero", 0.0, [], 0), ("start not a number", NAN, [1.0], 3), ("start infinite", INF, [1.0], 3),
                      ("step not a number", 0.0, [1.0, NAN], 3), ("step infinite", 0.0, [INF], 3), ("step minus infinite in second place", 0.0, [1.0, -INF], 3)]:
    case("k_series", lab, "c4", [d(s), str(c)], [d(x) for x in st], refuse=True)

# ------------------------------------------------------------------ 0097 Char Sequence (range oracle)
def chars_oracle(a, z, step):
    lo, hi = ord(a), ord(z)
    return [chr(c) for c in (range(lo, hi + 1, step) if lo <= hi else range(lo, hi - 1, -step))]


def chars_case(lab, cl, a, z, step):
    case("k_chars", lab, cl, [a, z, str(step)], want=chars_oracle(a, z, step))


chars_case("a to e", "c1", "a", "e", 1)
chars_case("e to a", "c1", "e", "a", 1)
chars_case("digits", "c1", "0", "9", 1)
chars_case("capital letters", "c1", "A", "Z", 1)
chars_case("one character", "c1", "q", "q", 1)
chars_case("two neighbours", "c1", "b", "c", 1)
chars_case("step two lands on the end", "c2", "a", "i", 2)
chars_case("step two stops before the end", "c2", "a", "h", 2)
chars_case("step two downward stops before the end", "c2", "h", "a", 2)
chars_case("step larger than the range gives only the first", "c2", "a", "c", 5)
chars_case("step equal to the range", "c2", "a", "d", 3)
chars_case("step 3 downward lands on the end", "c2", "j", "a", 3)
chars_case("lowest printable to highest printable", "c3", " ", "~", 1)
chars_case("highest printable to lowest printable", "c3", "~", " ", 1)
chars_case("step 10 over the whole printable range", "c3", " ", "~", 10)
chars_case("symbols across the digit boundary", "c3", "/", ":", 1)
for lab, a, z, s in [("first empty", "", "a", 1), ("last empty", "a", "", 1), ("first two characters", "ab", "c", 1), ("last two characters", "a", "bc", 1), ("step zero", "a", "c", 0),
                     ("step negative", "a", "c", -1), ("control character below the range", "\x1f", "a", 1), ("control character as last", "a", "\x1f", 1), ("delete character", "a", "\x7f", 1),
                     ("delete character first", "\x7f", "a", 1), ("byte 0x80", "a", "\x80", 1), ("byte 0xA0 first", "\xa0", "a", 1), ("tab character", "\t", "a", 1), ("NUL character", "\x00", "a", 1),
                     ("byte 0xFF last", "a", "\xff", 1)]:
    case("k_chars", lab, "c4", [a, z, str(s)], refuse=True)

# ------------------------------------------------------------------ 0105 Key/Value Search (list.index oracle)
def lookup_case(lab, cl, keys, vals, key):
    if len(keys) != len(vals):
        case("k_lookup", lab, cl, keys, vals, [key], want=["2", ""])
    elif key in keys:
        case("k_lookup", lab, cl, keys, vals, [key], want=["0", vals[keys.index(key)]])
    else:
        case("k_lookup", lab, cl, keys, vals, [key], want=["1", ""])


lookup_case("first key", "c1", ["a", "b", "c"], ["1", "2", "3"], "a")
lookup_case("middle key", "c1", ["a", "b", "c"], ["1", "2", "3"], "b")
lookup_case("last key", "c1", ["a", "b", "c"], ["1", "2", "3"], "c")
lookup_case("only key", "c1", ["k"], ["v"], "k")
lookup_case("value may be empty text", "c1", ["a", "b"], ["", "2"], "a")
lookup_case("duplicate keys give the first", "c2", ["a", "b", "a"], ["1", "2", "3"], "a")
lookup_case("duplicate keys give the first, last pair ignored", "c2", ["x", "x", "x"], ["p", "q", "r"], "x")
lookup_case("case counts", "c2", ["a", "b"], ["1", "2"], "A")
lookup_case("prefix is not a match", "c2", ["ab", "b"], ["1", "2"], "a")
lookup_case("longer text is not a match", "c2", ["a", "b"], ["1", "2"], "ab")
lookup_case("empty key present", "c2", ["", "b"], ["e", "2"], "")
lookup_case("no such key", "c3", ["a", "b"], ["1", "2"], "z")
lookup_case("empty lists", "c3", [], [], "a")
lookup_case("empty key absent", "c3", ["a"], ["1"], "")
lookup_case("more keys than values", "c4", ["a", "b", "c"], ["1", "2"], "a")
lookup_case("more values than keys", "c4", ["a", "b"], ["1", "2", "3"], "a")
lookup_case("empty keys, one value", "c4", [], ["1"], "a")
lookup_case("one key, empty values", "c4", ["a"], [], "a")

# ------------------------------------------------------------------ 0107 Text Trim (str.strip oracle)
WS = " \t\n\v\f\r"


def trim_oracle(t, mode):
    return t.strip(WS) if mode == 0 else t.lstrip(WS) if mode == 1 else t.rstrip(WS)


def trim_case(lab, cl, t, mode):
    case("k_trim", lab, cl, [t, str(mode)], want=[trim_oracle(t, mode)])


for mode, cl in ((0, "c1"), (1, "c2"), (2, "c3")):
    trim_case("padded both sides, mode %d" % mode, cl, "  \t hello world \r\n ", mode)
    trim_case("nothing to trim, mode %d" % mode, cl, "abc", mode)
    trim_case("only whitespace, mode %d" % mode, cl, " \t\n\v\f\r ", mode)
    trim_case("empty, mode %d" % mode, cl, "", mode)
    trim_case("inner whitespace stays, mode %d" % mode, cl, " a  b\tc ", mode)
    trim_case("one space left, mode %d" % mode, cl, " a", mode)
    trim_case("one space right, mode %d" % mode, cl, "a ", mode)
    trim_case("single character, mode %d" % mode, cl, "x", mode)
    for ch, nm in ((" ", "space"), ("\t", "tab"), ("\n", "line feed"), ("\v", "vertical tab"), ("\f", "form feed"), ("\r", "carriage return")):
        trim_case("%s on both sides, mode %d" % (nm, mode), cl, ch + "x" + ch, mode)
    for ch, nm in (("\xa0", "byte 0xA0"), ("\x00", "NUL"), ("\x1f", "unit separator"), ("\x1c", "file separator"), ("\x0e", "shift out"), ("\x7f", "delete"), ("\x85", "byte 0x85"), ("\xe2", "byte 0xE2")):
        trim_case("%s is not trimmed, mode %d" % (nm, mode), cl, ch + "x" + ch, mode)
    trim_case("whitespace next to a NUL, mode %d" % mode, cl, " \x00 a \x00 ", mode)
for mode in (-1, 3, 100, -2147483648):
    case("k_trim", "mode %d" % mode, "c4", ["  a  ", str(mode)], refuse=True)

# ------------------------------------------------------------------ tree helpers
def bx(path, items):
    return "B(%s, {%s})" % (ints(path).replace('"', ""), ", ".join("N()" if x is None else "I(%s)" % q(x) for x in items))


def tree(t):
    return "{" + ", ".join(bx(p, it) for p, it in t) + "}"


def tcase(table, lab, cl, source, guide=(), f1=False, f2=False, refuse=False, want=()):
    OUT.setdefault(table, ("TreeCase", []))[1].append("{%s, %s, %s, %s, %s, %s, %s, %s}" % (q(lab), q(cl), tree(source), tree(guide), b(f1), b(f2), b(refuse), tree(want)))


def clean_oracle(t, rn, re_):
    out = []
    for p, it in t:
        its = [x for x in it if x is not None] if rn else list(it)
        if not its and re_:
            continue
        out.append((p, its))
    return out


def clean_case(lab, cl, t, rn, re_):
    tcase("k_clean", lab, cl, t, f1=rn, f2=re_, want=clean_oracle(t, rn, re_))


T1 = [([0], ["a", None, "b"]), ([1], [None, None]), ([2], []), ([3], ["c"])]
clean_case("nulls removed, empty branches kept", "c1", T1, True, False)
clean_case("nulls kept, empty branches removed", "c2", T1, False, True)
clean_case("both removed", "c3", T1, True, True)
clean_case("neither removed", "c4", T1, False, False)
clean_case("null-only branch disappears only when both are on", "c3", [([0, 1], [None]), ([0, 2], ["x"])], True, True)
clean_case("null-only branch stays empty when only nulls go", "c1", [([0, 1], [None]), ([0, 2], ["x"])], True, False)
clean_case("a null-only branch is not empty before the nulls go", "c2", [([0, 1], [None]), ([0, 2], ["x"])], False, True)
clean_case("empty tree", "c4", [], True, True)
clean_case("paths and order are kept", "c5", [([5, 2], ["z", None]), ([1], ["y"]), ([], [None, "w"]), ([1, 0, 0], [])], True, True)
clean_case("empty text is not null", "c5", [([0], ["", None, ""])], True, True)
clean_case("empty text branch stays", "c5", [([0], [""]), ([1], [None])], True, True)
clean_case("all clean already", "c5", [([0], ["a"]), ([1], ["b", "c"])], True, True)
clean_case("everything goes", "c5", [([0], [None]), ([1], [])], True, True)

# ------------------------------------------------------------------ 0113 Match Tree (branch counting oracle)
def match_oracle(src, guide):
    if len(src) == 1:
        return [(g[0], list(src[0][1])) for g in guide]
    if len(src) == len(guide):
        return [(g[0], list(s[1])) for s, g in zip(src, guide)]
    return None


def match_case(lab, cl, src, guide):
    w = match_oracle(src, guide)
    if w is None:
        tcase("k_match", lab, cl, src, guide, refuse=True)
    else:
        tcase("k_match", lab, cl, src, guide, want=w)


G3 = [([0, 0], []), ([0, 1], []), ([0, 2], [])]
match_case("one source branch copied to every guide path", "c1", [([7], ["a", "b"])], G3)
match_case("one source branch, one guide path", "c1", [([7], ["a", "b"])], [([4, 4], [])])
match_case("one source branch, empty guide", "c1", [([7], ["a"])], [])
match_case("same number of branches take the guide paths in order", "c2", [([0], ["a"]), ([1], ["b", "c"]), ([2], [])], G3)
match_case("two and two", "c2", [([9], ["a"]), ([8], [None])], [([1], ["g"]), ([0], ["h"])])
match_case("guide items are ignored", "c2", [([0], ["a"]), ([1], ["b"])], [([5], ["x", "y"]), ([6], ["z"])])
match_case("empty source and empty guide", "c3", [], [])
match_case("empty source, guide with paths", "c4", [], G3)
match_case("two source branches, three guide paths", "c4", [([0], ["a"]), ([1], ["b"])], G3)
match_case("three source branches, two guide paths", "c4", [([0], ["a"]), ([1], ["b"]), ([2], ["c"])], [([0], []), ([1], [])])
match_case("two source branches, empty guide", "c4", [([0], ["a"]), ([1], ["b"])], [])
match_case("null items travel with the branch", "c2", [([0], [None, "a"]), ([1], [])], [([3], []), ([4], [])])

# ------------------------------------------------------------------ 0114 Relative Items (modular index oracle)
def rel_oracle(lst_, off, wrap):
    n = len(lst_)
    out = []
    for i in range(n):
        j = i + off
        if wrap:
            out.append("S" + lst_[j % n])
        else:
            out.append("S" + lst_[j] if 0 <= j < n else "N")
    return out


def rel_case(lab, cl, lst_, off, wrap):
    case("k_relative", lab, cl, lst_, [str(off), "1" if wrap else "0"], want=rel_oracle(lst_, off, wrap))


L5 = ["a", "b", "c", "d", "e"]
for off in (0, 1, 2, -1, -2, 4, -4):
    rel_case("offset %d wrapped" % off, "c1", L5, off, True)
for off in (0, 1, 2, -1, -2, 4, -4):
    rel_case("offset %d not wrapped" % off, "c2", L5, off, False)
for off in (5, 6, 11, -5, -6, -11, 10):
    rel_case("offset %d wraps whole turns" % off, "c3", L5, off, True)
for off in (5, 6, -5, -6, 100, -100):
    rel_case("offset %d not wrapped leaves only nulls" % off, "c3", L5, off, False)
for off in (9223372036854775807, -9223372036854775807 - 1, 4611686018427387904, -4611686018427387904):
    rel_case("huge offset %d wrapped" % off, "c4", L5, off, True)
    rel_case("huge offset %d not wrapped" % off, "c4", L5, off, False)
rel_case("empty list wrapped", "c5", [], 3, True)
rel_case("empty list not wrapped", "c5", [], 3, False)
rel_case("one item wrapped", "c5", ["a"], -7, True)
rel_case("one item not wrapped offset 0", "c5", ["a"], 0, False)
rel_case("one item not wrapped offset 1", "c5", ["a"], 1, False)
rel_case("one item not wrapped offset -1", "c5", ["a"], -1, False)
rel_case("two items offset 1 not wrapped", "c5", ["a", "b"], 1, False)
rel_case("two items offset -1 not wrapped", "c5", ["a", "b"], -1, False)
rel_case("two items offset 2 not wrapped", "c5", ["a", "b"], 2, False)
rel_case("two items offset -2 not wrapped", "c5", ["a", "b"], -2, False)

# ------------------------------------------------------------------ DISPLAY-0026 Colour RGB (f) (exact rounding oracle)
def frac_byte(x):
    p = x * 255.0  # python floats are IEEE doubles: the claim is about the rounded double product; the rounding of that product is exact
    return int((Fraction(p) + Fraction(1, 2)) // 1)


def frac_case(lab, cl, r, g, bb, a):
    case("k_fractions", lab, cl, [d(r), d(g), d(bb), d(a)], want=[str(frac_byte(x)) for x in (r, g, bb, a)])


frac_case("black, transparent", "c1", 0.0, 0.0, 0.0, 0.0)
frac_case("white, opaque", "c1", 1.0, 1.0, 1.0, 1.0)
frac_case("channels stay in their places", "c1", 1.0, 0.0, 0.0, 0.0)
frac_case("green only", "c1", 0.0, 1.0, 0.0, 0.0)
frac_case("blue only", "c1", 0.0, 0.0, 1.0, 0.0)
frac_case("alpha only", "c1", 0.0, 0.0, 0.0, 1.0)
frac_case("all different", "c1", 0.25, 0.5, 0.75, 0.125)
frac_case("halves round up", "c2", 0.5, 0.5, 0.5, 0.5)
frac_case("quarter and three quarters", "c2", 0.25, 0.75, 0.375, 0.625)
frac_case("just under a half byte", "c2", 0.001953125, 0.001953125, 0.001953125, 0.001953125)
frac_case("just over a half byte", "c2", 0.00196484375, 0.0019775390625, 0.001953125, 0.001953125)
half_point = 0.5 / 255.0
frac_case("double nearest to half a byte step (its double product is one half)", "c2", half_point, half_point, half_point, half_point)
frac_case("double just below the nearest to half a byte step", "c2", half_point - 2.0 ** -61, 0.0, 0.0, 0.0)
frac_case("tiny value rounds to zero", "c2", 1e-12, 1e-12, 1e-12, 1e-12)
frac_case("just below one", "c2", 0.9999999999999999, 0.998, 0.996, 0.994)
for k in range(0, 256, 3):
    frac_case("byte %d over 255 gives byte %d" % (k, k), "c3", k / 255.0, ((k + 1) % 256) / 255.0, ((k + 2) % 256) / 255.0, ((k + 3) % 256) / 255.0)
for k in range(252, 256):
    frac_case("byte %d over 255" % k, "c3", k / 255.0, k / 255.0, k / 255.0, k / 255.0)
for pos in range(4):
    for lab, v in (("negative", -0.1), ("tiny negative", -1e-300), ("above 1", 1.0000000000000002), ("not a number", NAN), ("infinite", INF), ("minus infinite", -INF)):
        vals = [0.5, 0.5, 0.5, 0.5]
        vals[pos] = v
        case("k_fractions", "%s in channel %d" % (lab, pos), "c4", [d(x) for x in vals], refuse=True)

# ------------------------------------------------------------------ DISPLAY-0029 Split AHSV (colorsys oracle)
def split_oracle(r, g, bb, a):
    h, s, v = colorsys.rgb_to_hsv(r / 255.0, g / 255.0, bb / 255.0)
    return [d(a / 255.0), d(h * 360.0), d(s), d(v)]


def split_case(lab, cl, r, g, bb, a):
    case("k_split", lab, cl, [str(r), str(g), str(bb), str(a)], want=split_oracle(r, g, bb, a), tol=1e-12)


for lab, c in [("red", (255, 0, 0)), ("green", (0, 255, 0)), ("blue", (0, 0, 255)), ("yellow", (255, 255, 0)), ("cyan", (0, 255, 255)), ("magenta", (255, 0, 255)),
               ("orange", (255, 128, 0)), ("spring green", (0, 255, 128)), ("violet", (128, 0, 255)), ("rose", (255, 0, 128))]:
    split_case(lab, "c1", *c, 255)
for lab, c in [("black", (0, 0, 0)), ("white", (255, 255, 255)), ("mid grey", (128, 128, 128)), ("dark grey", (10, 10, 10)), ("dim red", (64, 0, 0)), ("pale red", (255, 200, 200)),
               ("dim blue", (0, 0, 20)), ("pale green", (200, 255, 200))]:
    split_case(lab, "c2", *c, 255)
for a in (0, 1, 127, 128, 254, 255):
    split_case("alpha %d" % a, "c3", 30, 140, 200, a)
rng = random.Random(1100)
for i in range(60):
    split_case("random colour %d" % i, "c4", rng.randint(0, 255), rng.randint(0, 255), rng.randint(0, 255), rng.randint(0, 255))
for lab, c in [("red below green and blue, green first", (10, 200, 100)), ("red max, green below blue", (200, 10, 100)), ("green max, blue below red", (100, 200, 10)),
               ("green max, red below blue", (10, 200, 100)), ("blue max, red below green", (100, 10, 200)), ("blue max, green below red", (10, 100, 200)), ("two equal maxima red green", (200, 200, 50)),
               ("two equal maxima green blue", (50, 200, 200)), ("two equal maxima red blue", (200, 50, 200)), ("one step apart", (255, 254, 254)), ("one step apart blue", (254, 254, 255))]:
    split_case(lab, "c4", *c, 255)
for lab, a in [("red -1", (-1, 0, 0, 0)), ("red 256", (256, 0, 0, 0)), ("green -1", (0, -1, 0, 0)), ("green 256", (0, 256, 0, 0)), ("blue -1", (0, 0, -1, 0)), ("blue 256", (0, 0, 256, 0)),
               ("alpha -1", (0, 0, 0, -1)), ("alpha 256", (0, 0, 0, 256)), ("red huge", (1000000, 0, 0, 0)), ("alpha huge negative", (0, 0, 0, -1000000))]:
    case("k_split", lab, "c5", [str(x) for x in a], refuse=True)

# ------------------------------------------------------------------ VECTOR-0086 Blend Colours (exact rounding oracle)
def blend_oracle(c1, c2, t, free=True):
    out = []
    for a, bb in zip(c1, c2):
        exact = Fraction(a) + (Fraction(bb) - Fraction(a)) * Fraction(t)
        if not free:
            # general t: the code evaluates in double, so only values clear of a half byte are pinned
            frac = exact - (exact // 1)
            if abs(frac - Fraction(1, 2)) < Fraction(1, 10 ** 9):
                raise SystemExit("blend case too close to a half byte: %s %s %r" % (c1, c2, t))
        out.append(str(int((exact + Fraction(1, 2)) // 1)))
    return out


def blend_case(lab, cl, c1, c2, t, free=True):
    case("k_blend", lab, cl, [str(x) for x in c1], [str(x) for x in c2], [d(t)], want=blend_oracle(c1, c2, t, free))


BA = (10, 100, 200, 255)
BB = (110, 20, 0, 55)
blend_case("t zero gives the first colour", "c1", BA, BB, 0.0)
blend_case("t one gives the second colour", "c1", BA, BB, 1.0)
blend_case("t half", "c1", BA, BB, 0.5)
blend_case("t quarter", "c1", BA, BB, 0.25)
blend_case("t three quarters", "c1", BA, BB, 0.75)
blend_case("t one eighth", "c1", BA, BB, 0.125)
blend_case("channels are blended separately", "c1", (0, 0, 0, 0), (255, 128, 64, 32), 0.5)
blend_case("equal colours", "c2", BA, BA, 0.37109375)
blend_case("rising half rounds up", "c2", (0, 0, 0, 0), (1, 3, 5, 255), 0.5)
blend_case("falling half rounds up", "c2", (1, 3, 5, 255), (0, 0, 0, 0), 0.5)
blend_case("quarter rounding", "c2", (0, 0, 0, 0), (2, 6, 10, 30), 0.25)
blend_case("black to white half", "c2", (0, 0, 0, 0), (255, 255, 255, 255), 0.5)
blend_case("white to black half", "c2", (255, 255, 255, 255), (0, 0, 0, 0), 0.5)
blend_case("tiny t", "c2", BA, BB, 2.0 ** -20)
blend_case("t just below one", "c2", BA, BB, 1.0 - 2.0 ** -20)
for i in range(16):
    blend_case("t %d over 16" % i, "c3", (i * 16, 255 - i * 16, i * 7, 255), (255 - i * 13, i * 3, 200, i), i / 16.0)
for lab, t in [("t 0.1", 0.1), ("t 0.3", 0.3), ("t one third", 1.0 / 3.0), ("t 0.7", 0.7), ("t 0.9", 0.9), ("t 0.01", 0.01)]:
    blend_case(lab + " (not a multiple of 2^-20)", "c5", BA, BB, t, False)
blend_case("t 0.1 on grey ramp", "c5", (0, 20, 40, 254), (250, 200, 100, 0), 0.1, False)
for lab, c1, c2, t in [("t negative", BA, BB, -0.25), ("t tiny negative", BA, BB, -1e-300), ("t above one", BA, BB, 1.0000000000000002), ("t not a number", BA, BB, NAN),
                       ("t infinite", BA, BB, INF), ("t minus infinite", BA, BB, -INF),
                       ("first red 256", (256, 0, 0, 0), BB, 0.5), ("first green -1", (0, -1, 0, 0), BB, 0.5), ("first blue 256", (0, 0, 256, 0), BB, 0.5), ("first alpha -1", (0, 0, 0, -1), BB, 0.5),
                       ("second red -1", BA, (-1, 0, 0, 0), 0.5), ("second green 256", BA, (0, 256, 0, 0), 0.5), ("second blue -1", BA, (0, 0, -1, 0), 0.5), ("second alpha 256", BA, (0, 0, 0, 256), 0.5)]:
    case("k_blend", lab, "c4", [str(x) for x in c1], [str(x) for x in c2], [d(t)], refuse=True)

# ------------------------------------------------------------------ rows
def row(**kw):
    return kw


ROWS = [
    row(id="D8-GH-MATHS-0121", test="FamCensusOneHundredTenSmallerThan", op="SmallerThan", table="k_smaller", fn="CheckSmaller", groups=["c1", "c2", "c3"], split="D8-GH-SPLITB-SPLIT01",
        statement="Dino 8 provides Smaller Than (Maths > Operators): A, B and a Tolerance (0 or more, default 0) give Smaller, true when the difference B - A, computed in IEEE double arithmetic and so rounded to a double, is greater than Tolerance (strict), and Smaller Or Equal, true when that rounded difference is at least minus Tolerance (inclusive), so a tolerance of 0 gives the plain A < B and A <= B; a value that is not a finite number and a negative Tolerance are refused and leave both outputs as they were.",
        rest="comparison of the exact, unrounded difference of A and B (which can differ from the rounded double difference when the values are far apart in size), the component's own port names and default wiring, data matching over lists and trees, and the text of the message", corpus="seventeen boundary pairs at exact binary differences (on, one ulp either side of, and inside the tolerance), five plain pairs with tolerance 0, and eleven refusals",
        tol="exact truth values", tclass="EXACT"),
    row(id="D8-GH-MATHS-0149", test="FamCensusOneHundredTenDateTime", op="CombineDateTime", table="k_datetime", fn="CheckDateTime", groups=["c1", "c2", "c3", "c4", "c5"], split="D8-GH-SPLITB-SPLIT02",
        statement="Dino 8 provides Combine Date & Time (Maths > Time): a proleptic Gregorian date (year 1 to 9999, month, day) and a time of day (hour 0 to 23, minute 0 to 59, second 0 to 59), with no time zone, give the whole seconds since 1970-01-01T00:00:00 (negative before it) and the text YYYY-MM-DDThh:mm:ss with zero padding; a month or day that does not exist (February 29 only in years divisible by 4 except those divisible by 100 but not by 400), a year outside 1 to 9999 and a time part outside its range are refused and leave both outputs as they were.",
        rest="the component's own date and time value types, calendars other than Gregorian, time zones, leap seconds and fractional seconds, and the text of the message", corpus="seven anchor dates, ninety-six month edges of four years (first and last day of every month), forty random dates, thirty leap-year cases (sixteen in leap years, fourteen in common years), eleven non-existent days and months and three bad years, and twelve time-of-day edges (six refused)",
        tol="exact seconds and text", tclass="EXACT"),
    row(id="D8-GH-MATHS-0155", test="FamCensusOneHundredTenSmoothNumbers", op="SmoothNumbers", table="k_smooth", fn="CheckSmooth", groups=["c1", "c2", "c3", "c4"], split="D8-GH-SPLITB-SPLIT03",
        statement="Dino 8 provides Smooth Numbers (Maths > Util) as its own smoothing: with a strength s from 0 to 1 and a pass count n (0 or more), each pass keeps the first and last number and moves every other number a fraction s of the way toward the mean of its two neighbours of the previous pass; the list is smoothed n times, a list of fewer than three numbers is unchanged, and a strength outside 0 to 1 or not a number, a negative pass count and a number that is not finite are refused and leave the result as it was.",
        rest="the reference application's own smoothing rule (its numbers are not claimed to match), wrapping of closed lists, and the component's own port names", corpus="fifteen accepted lists (spike, ramp, constant, one, two and empty numbers, up to 200 passes) and the two strength limits 0 and 1, against exact rational arithmetic, and nine refusals",
        tol="within 1e-12", tclass="ABSOLUTE"),
    row(id="D8-GH-MATHS-0160", test="FamCensusOneHundredTenComplex", op="ComplexToPolar and ComplexFromPolar", table="k_complex", fn="CheckComplex", groups=["c1", "c2", "c3", "c4"], split="D8-GH-SPLITB-SPLIT04",
        statement="Dino 8 provides Create Complex (Maths > Util) in both directions: a real and an imaginary part give the modulus (the length of the vector) and the argument in radians in (-pi, pi] (the argument of 0 is 0, and a negative real with imaginary part 0 or -0 gives pi); a modulus (0 or more) and an argument in radians give the real and imaginary parts modulus cos and modulus sin; numbers that are not finite and a negative modulus are refused and leave the outputs as they were.",
        rest="the reference application's own complex number type and port names, printing of a complex number, and arithmetic on complex numbers", corpus="fifteen rectangular numbers including the axes, zero, tiny and huge values, twelve polar numbers including angles beyond a turn, three round trips, and eleven refusals, against cmath",
        tol="within 1e-12", tclass="ABSOLUTE"),
    row(id="D8-GH-SETS-0094", test="FamCensusOneHundredTenCrossReference", op="CrossReference", table="k_cross", fn="CheckCross", groups=["c1", "c2", "c3"], split="D8-GH-SPLITB-SPLIT05",
        statement="Dino 8 provides Cross Reference (Sets > List) for two lists A and B: it returns two lists of length |A| x |B| holding every pair, the first list with a[i] repeated |B| times for each i in order and the second with the whole of B repeated |A| times, so position i x |B| + j holds the pair (a[i], b[j]); if either list is empty both outputs are empty; repeated items are kept.",
        rest="cross reference of more than two lists, lists of trees, the alternative pairing modes of the reference application, and the component's own port names", corpus="eleven pairs of text lists (two by three, three by two, one by one, one by four, four by one, either empty, repeats, empty texts) against itertools.product",
        tol="exact lists", tclass="EXACT"),
    row(id="D8-GH-SETS-0095", test="FamCensusOneHundredTenCombineData", op="CombineData", table="k_combine", fn="CheckCombine", groups=["c1", "c2", "c3", "c4"], split="D8-GH-SPLITB-SPLIT06",
        statement="Dino 8 provides Combine Data (Sets > List) as its own pattern merge of lists A and B with a Boolean mask: the result has the length of the longer list and place i holds A[i mod |A|] when mask[i mod |mask|] is true, else B[i mod |B|], so shorter lists and a shorter mask repeat from their start; an empty A, an empty B or an empty mask is refused and leaves the result as it was.",
        rest="the reference application's own merge rule (its results are not claimed to match), more than two inputs, and the component's own port names", corpus="eleven merges (masks all true, all false, alternating, longer and shorter than the lists, lists of different length) and four refusals",
        tol="exact lists", tclass="EXACT"),
    row(id="D8-GH-SETS-0096", test="FamCensusOneHundredTenSteppedSeries", op="SteppedSeries", table="k_series", fn="CheckSeries", groups=["c1", "c2", "c3", "c4"], split="D8-GH-SPLITB-SPLIT07",
        statement="Dino 8 provides Sequence (Sets > Sequence) as its own stepped series: from a start number, a non-empty list of step numbers and a count (0 or more) it returns count numbers, the first the start and each next the previous plus the next step, the steps repeating in their order; count 0 gives an empty list, and a negative count, no steps and a start or step that is not finite are refused and leave the result as it was.",
        rest="the reference application's own sequence notation (text patterns, ranges and repeats), and the component's own port names", corpus="thirteen series (one, two and three steps, negative, zero and tiny steps, a thousand numbers) against exact rational sums, and eight refusals",
        tol="within 1e-12 (1e-15 for tiny steps, 1e-9 for a thousand numbers)", tclass="ABSOLUTE"),
    row(id="D8-GH-SETS-0097", test="FamCensusOneHundredTenCharSequence", op="CharSequence", table="k_chars", fn="CheckChars", groups=["c1", "c2", "c3", "c4"], split="D8-GH-SPLITB-SPLIT08",
        statement="Dino 8 provides Char Sequence (Sets > Sequence) as its own character series: from a first and a last character (each a single printable ASCII character, code 0x20 to 0x7e) and a step (1 or more) it returns the characters whose codes go from the first toward the last, upward or downward, in that many codes at a time, including the last when it is reached and never passing it; the same character twice gives that one character; a text that is not exactly one such character and a step below 1 are refused and leave the result as it was.",
        rest="characters outside ASCII, text ranges such as letters in several cases, cycling past the end, and the component's own port names", corpus="sixteen series (letters, digits, both directions, steps that land on and stop before the end, the whole printable range) against python range, and fifteen refusals including the bytes 0x1f, 0x7f, 0x80, 0xa0, 0xff, tab and NUL",
        tol="exact lists", tclass="EXACT"),
    row(id="D8-GH-SETS-0105", test="FamCensusOneHundredTenKeyValueSearch", op="KeyValueSearch", table="k_lookup", fn="CheckLookup", groups=["c1", "c2", "c3", "c4"], split="D8-GH-SPLITB-SPLIT09",
        statement="Dino 8 provides Key/Value Search (Sets > Sets) for a list of keys, an equally long list of values and a key text: it returns the value at the first place whose key equals the text exactly (case counts, a prefix does not match, the empty text is a key like any other); a key that is not there gives the answer not found with the result untouched, and lists of different length are refused with the result untouched.",
        rest="searching several keys at once, search by pattern, case-insensitive search and the component's own port names", corpus="eighteen lookups (first, middle, last, duplicate keys, case, prefixes, empty key, empty lists, four length mismatches)",
        tol="exact answers", tclass="EXACT"),
    row(id="D8-GH-SETS-0107", test="FamCensusOneHundredTenTextTrim", op="TextTrim", table="k_trim", fn="CheckTrim", groups=["c1", "c2", "c3", "c4"], split="D8-GH-SPLITB-SPLIT10",
        statement="Dino 8 provides Text Trim (Sets > Text) with a mode: 0 removes the characters space, tab, line feed, vertical tab, form feed and carriage return from both ends of a text, 1 from the start only and 2 from the end only; characters inside the text stay, a text of only such characters becomes empty, and every other byte (NUL, 0x1c, 0x1f, 0x7f, 0x85, 0xa0, 0xe2) is not trimmed; a mode other than 0, 1 or 2 is refused and leaves the result as it was.",
        rest="trimming of Unicode white space, trimming by a caller-given character set, the component's own port names and option wording", corpus="twenty-three trims per mode (each white-space character, inner spaces, empty, only white space, eight non-trimmed bytes, a NUL next to spaces) against python str.strip with the declared set, and four refused modes",
        tol="exact texts", tclass="EXACT"),
    row(id="D8-GH-SETS-0112", test="FamCensusOneHundredTenCleanTree", op="CleanTree", table="k_clean", fn="CheckClean", groups=["c1", "c2", "c3", "c4", "c5"], split="D8-GH-SPLITB-SPLIT11",
        statement="Dino 8 provides Clean Tree (Sets > Tree) on a tree of branches (a path of whole numbers and a list of items, each item text or null): with Remove Nulls on, every null item is dropped; then, with Remove Empty on, every branch that has no items is dropped; an empty text is not null; the branches and items that stay keep their paths and their order, and with both off the tree is unchanged.",
        rest="the reference application's own null and invalid item types, removal by a filtering pattern, and the component's own port names", corpus="thirteen trees (mixed nulls and empty branches under all four switch settings, paths with several indices, the empty tree, empty texts)",
        tol="exact trees", tclass="EXACT"),
    row(id="D8-GH-SETS-0113", test="FamCensusOneHundredTenMatchTree", op="MatchTree", table="k_match", fn="CheckMatch", groups=["c1", "c2", "c3", "c4"], split="D8-GH-SPLITB-SPLIT12",
        statement="Dino 8 provides Match Tree (Sets > Tree) as its own path matching of a source tree to a guide tree: a source of exactly one branch is copied under every guide path (no guide path gives an empty result); a source with as many branches as the guide takes the guide paths in order, each branch keeping its items; any other count of branches is refused and leaves the result as it was; the items of the guide are ignored.",
        rest="the reference application's own matching rules for unequal counts (it does not refuse them), path formats, and the component's own port names", corpus="eight accepted matches (one branch to three, one, or no paths; equal counts; guide items ignored; null items; both trees empty) and four refusals",
        tol="exact trees", tclass="EXACT"),
    row(id="D8-GH-SETS-0114", test="FamCensusOneHundredTenRelativeItems", op="RelativeItems", table="k_relative", fn="CheckRelative", groups=["c1", "c2", "c3", "c4", "c5"], split="D8-GH-SPLITB-SPLIT13",
        statement="Dino 8 provides Relative Items (Sets > Tree) as its own neighbour lookup: for a list and a whole-number offset it returns a list of the same length whose place i is the item at place i + offset; with Wrap on the list is a ring (any offset, positive or negative, including whole turns and the extreme 64-bit values), with Wrap off a place outside the list gives a null item; an empty list gives an empty list.",
        rest="several offsets at once, the results as branches of a tree, offsets given as a tree, and the component's own port names", corpus="seven small offsets wrapped and seven not wrapped, thirteen offsets of whole turns or beyond the list, eight huge 64-bit cases, and ten short-list cases against python index arithmetic",
        tol="exact items", tclass="EXACT"),
    row(id="D8-GH-DISPLAY-0026", test="FamCensusOneHundredTenColourFractions", op="ColourFromFractions", table="k_fractions", fn="CheckFractions", groups=["c1", "c2", "c3", "c4"], split="D8-GH-SPLITB-SPLIT14",
        statement="Dino 8 provides Colour RGB (f) (Display > Colour) as colour from fractions: red, green, blue and alpha, each a number from 0 to 1, give whole bytes 0 to 255 equal to the channel times 255, that product taken as a double, rounded to the nearest whole number with halves rounding up (0.5 gives 128, k/255 gives k; the double nearest to 0.5/255 has the double product 0.5 and gives 1), in the order red, green, blue, alpha; a channel below 0, above 1 or not finite is refused and leaves the output as it was.",
        rest="rounding of the exact real product (which differs from the rounded double product for channels within one unit of the last place of a half byte), the reference application's colour type and colour management, premultiplied alpha, values above 1 for high-range colour, and the component's own port names", corpus="fifteen hand-picked channel sets (edges, halves, quarters, tiny and near-one values, and the doubles at and just below 0.5/255), ninety sets of the bytes k/255 (k in steps of three plus the last four), and twenty-four refusals (each bad value in each channel) against exact rounding of the double product",
        tol="exact bytes", tclass="EXACT"),
    row(id="D8-GH-DISPLAY-0029", test="FamCensusOneHundredTenSplitColour", op="SplitAhsv", table="k_split", fn="CheckSplitColour", groups=["c1", "c2", "c3", "c4", "c5"], split="D8-GH-SPLITB-SPLIT15",
        statement="Dino 8 provides Split AHSV (Display > Colour) on bytes red, green, blue and alpha (0 to 255): alpha is the byte over 255, value is the largest of red, green and blue over 255, saturation is (largest - smallest) over largest (0 for black), and hue is the angle in degrees in [0, 360) of the colour on the standard hexagon (red 0, yellow 60, green 120, cyan 180, blue 240, magenta 300), 0 for greys; a byte below 0 or above 255 is refused and leaves the outputs as they were.",
        rest="colour spaces other than the standard hexagon, conversion back from hue, saturation and value, colour management, and the component's own port names", corpus="ten hue angles, eight greys and dim or pale colours, six alpha values, seventy-one random and tie-order colours, and ten refusals, against python colorsys",
        tol="within 1e-12", tclass="ABSOLUTE"),
    row(id="D8-GH-VECTOR-0086", test="FamCensusOneHundredTenBlendColours", op="BlendColours", table="k_blend", fn="CheckBlend", groups=["c1", "c2", "c3", "c4", "c5"], split="D8-GH-SPLITB-SPLIT16",
        statement="Dino 8 provides Blend Colours (Vector > Colour) on two colours of bytes red, green, blue and alpha and a blend t from 0 to 1: each channel is c1 + (c2 - c1) t, evaluated in double arithmetic, rounded to the nearest byte with halves rounding up, so t = 0 gives the first colour and t = 1 the second; this is pinned for every t that is a multiple of 2^-20 and, for other t such as 0.1, only where the exact value is not within 1e-9 of a half byte; a channel outside 0 to 255 and a t below 0, above 1 or not finite are refused and leave the output as it was.",
        rest="the result for a general t whose exact channel value lies within 1e-9 of a half byte (the double evaluation can round either way there), blending of more than two colours along a list, gamma-correct blending, blending in other colour spaces, and the component's own port names", corpus="fifteen blends at dyadic t (including the halves, both directions), sixteen blends at t = i/16, seven blends at t not a multiple of 2^-20 (0.1, 0.3, a third, 0.7, 0.9, 0.01 and a second colour pair at 0.1) away from half bytes, and fourteen refusals, against exact rational arithmetic",
        tol="exact bytes", tclass="EXACT"),
]
CLAUSES = {
    "D8-GH-MATHS-0121": {"c1": "strict and inclusive edges of the tolerance, both directions", "c2": "tolerance 0 is the plain comparison", "c3": "refusals leave the outputs alone"},
    "D8-GH-MATHS-0149": {"c1": "seconds and text of anchor dates", "c2": "month edges and random dates", "c3": "leap-year rule", "c4": "months, days and years that do not exist are refused", "c5": "time-of-day range"},
    "D8-GH-MATHS-0155": {"c1": "interior numbers move toward the neighbour mean, ends stay", "c2": "zero strength, zero passes and short lists change nothing", "c3": "repeated passes use the previous pass", "c4": "refusals and the strength limits 0 and 1"},
    "D8-GH-MATHS-0160": {"c1": "modulus and argument", "c2": "real and imaginary parts from modulus and argument", "c3": "round trip", "c4": "refusals"},
    "D8-GH-SETS-0094": {"c1": "every pair in order", "c2": "an empty list gives empty outputs", "c3": "repeated and empty texts"},
    "D8-GH-SETS-0095": {"c1": "mask picks the list", "c2": "lists of different length", "c3": "mask repeats", "c4": "empty input refused"},
    "D8-GH-SETS-0096": {"c1": "single step", "c2": "steps repeat in order", "c3": "counts 0, 1 and many", "c4": "refusals"},
    "D8-GH-SETS-0097": {"c1": "either direction, inclusive", "c2": "steps", "c3": "printable range limits", "c4": "refusals"},
    "D8-GH-SETS-0105": {"c1": "the value at the key", "c2": "first duplicate, exact text match", "c3": "not found leaves the result", "c4": "different lengths refused"},
    "D8-GH-SETS-0107": {"c1": "both ends", "c2": "start only", "c3": "end only", "c4": "other modes refused"},
    "D8-GH-SETS-0112": {"c1": "remove nulls only", "c2": "remove empty branches only", "c3": "both", "c4": "neither and the empty tree", "c5": "paths and order kept, empty text is not null"},
    "D8-GH-SETS-0113": {"c1": "one source branch copied to every path", "c2": "equal counts take the guide paths", "c3": "empty trees", "c4": "other counts refused"},
    "D8-GH-SETS-0114": {"c1": "small offsets wrapped", "c2": "small offsets not wrapped", "c3": "whole turns and beyond", "c4": "extreme offsets", "c5": "short lists"},
    "D8-GH-DISPLAY-0026": {"c1": "channel order and edges", "c2": "rounding, halves up", "c3": "k/255 gives k", "c4": "refusals"},
    "D8-GH-DISPLAY-0029": {"c1": "hue of the six corners and between", "c2": "greys and dim or pale colours", "c3": "alpha", "c4": "random and tie-order colours", "c5": "refusals"},
    "D8-GH-VECTOR-0086": {"c1": "blend at dyadic t", "c2": "rounding and equal colours", "c3": "t over sixteen", "c4": "refusals", "c5": "general t (not a multiple of 2^-20) away from half bytes"},
}
PROGRAM = {"D8-GH-": "grasshopper"}


def build(split_base):
    for i, r in enumerate(ROWS):
        r["split_id"] = "D8-GH-SPLITB-%04d" % (split_base + i)
    data = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredten.py - do not edit; regenerate with the script.",
            "// Case tables of the census110 family. Every expected value comes from the Python oracles named in the generator.",
            "#pragma once", "", "#include <vector>", "", '#include "../fam_censusonehundredten_types.h"', "", "namespace %s {" % NS, ""]
    for tab, (ty, lines) in OUT.items():
        data.append("inline const std::vector<%s> %s = {" % (ty, tab))
        data += ["    " + ln + "," for ln in lines]
        data += ["};", ""]
    data.append("}  // namespace %s" % NS)
    tests = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredten.py - do not edit; regenerate with the script.",
             "// One registered test per Register row; each runs only its own row's cases from data/fam_censusonehundredten_data.h through fam_censusonehundredten_support.h.",
             '#include "data/fam_censusonehundredten_data.h"', '#include "fam_censusonehundredten_support.h"', '#include "test_registry.h"', ""]
    for r in ROWS:
        tests.append("D8_EXTRA_TEST(%s) {" % r["test"])
        for g in r["groups"]:
            tests.append("  // clause: %s %s" % (r["id"], g))
            tests.append('  %s::%s("%s", %s::%s, "%s");' % (NS, r["fn"], r["id"], NS, r["table"], g))
        tests += ["}", ""]
    rows = []
    for r in ROWS:
        cl = CLAUSES[r["id"]]
        names = "; ".join("%s: %s" % (g, cl[g]) for g in r["groups"])
        rows.append({"id": r["id"], "test": "extra::" + r["test"], "op": r["op"], "split_id": r["split_id"], "program": "grasshopper", "statement": r["statement"],
                     "corpus": r["corpus"], "tolerance": {"class": r["tclass"], "threshold": r["tol"]},
                     "rest": r["rest"], "clauses": [{"id": g, "text": cl[g]} for g in r["groups"]],
                     "notes": "P2 census110 2026-12-31: narrowed to the clauses %s; independent Python oracle in tools/xo/family_harness/gen_censusonehundredten.py; remainder row %s." % (names, r["split_id"])})
    return {"dino8-kernel/tests/extra/data/fam_censusonehundredten_data.h": "\n".join(data) + "\n",
            "dino8-kernel/tests/extra/fam_censusonehundredten_tests.cpp": "\n".join(tests),
            "tools/xo/family_harness/censusonehundredten_rows.json": json.dumps(rows, indent=1, ensure_ascii=False, sort_keys=True) + "\n"}


SPLIT_BASE = 1070


def main():
    outs = build(SPLIT_BASE)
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
    print("check failed" if bad else "ok", {t: len(v[1]) for t, v in OUT.items()})
    return bad


sys.exit(main())
