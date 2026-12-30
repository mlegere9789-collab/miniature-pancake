#!/usr/bin/env python3
"""Generator of the census10 family (lane census10): Revit census rows about maths, vector and point components that the Dino Flow engine answers with a small node.

    python3 tools/xo/family_harness/gen_censusten.py            writes the three outputs
    python3 tools/xo/family_harness/gen_censusten.py --check    fails when a committed output differs

Outputs: dino8-kernel/tests/extra/data/fam_censusten_data.h (case tables), dino8-kernel/tests/extra/fam_censusten_tests.cpp (one registered test per row)
and tools/xo/family_harness/censusten_rows.json (narrowed statements, corpus, clauses and remainder text for the Register).

Every expected value is computed here, outside the C++, with Python's math module, exact integer arithmetic (cross product, dot product, factorial) or the
plain closed form of the operation. Python 3.9, standard library only."""
import json
import math
import os
import sys
from fractions import Fraction

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
DATA = os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censusten_data.h")
TESTS = os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censusten_tests.cpp")
ROWS = os.path.join(ROOT, "tools", "xo", "family_harness", "censusten_rows.json")
PI = math.pi


def cd(v):
    if isinstance(v, bool):
        return "true" if v else "false"
    if isinstance(v, int):
        return str(float(v)) if False else repr(float(v))
    if float(v) == float("inf"):
        return "HUGE_VAL"
    return repr(float(v))


def cs(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


def vec(v):
    return "{%s, %s, %s}" % (cd(v[0]), cd(v[1]), cd(v[2]))


# ---------------------------------------------------------------------------------------------------------------------------------
# scalar one-, two- and three-input nodes: ScalarCase {label, clause, nin, in[3], int_mask, want, tol, refuse}
# ---------------------------------------------------------------------------------------------------------------------------------
TABLES = {}   # name -> (c++ type, [c++ initialisers], counts per clause)
COUNTS = {}


def put(table, ctype, clause, init):
    TABLES.setdefault(table, (ctype, []))[1].append(init)
    COUNTS.setdefault(table, {}).setdefault(clause, 0)
    COUNTS[table][clause] += 1


def scalar(table, clause, label, ins, want, tol=1e-12, refuse=False, int_mask=0, nothing=False):
    ins3 = list(ins) + [0.0] * (3 - len(ins))
    put(table, "ScalarCase", clause, "{%s, %s, %d, {%s, %s, %s}, %d, %s, %s, %s}" % (cs(label), cs(clause), -1 if nothing else len(ins), cd(ins3[0]), cd(ins3[1]), cd(ins3[2]), int_mask, cd(0.0 if refuse else want), cd(tol), "true" if refuse else "false"))


def reltol(x, rel=1e-13, floor=1e-13):
    return max(abs(x) * rel, floor)


def build_abs(t):
    for lab, c, x in [("negative integer", "c1", -3.0), ("negative fraction", "c1", -0.5), ("tiny negative", "c1", -1e-300), ("positive stays", "c2", 7.25), ("large positive", "c2", 1e300), ("large negative", "c1", -1e300), ("zero", "c3", 0.0)]:
        scalar(t, c, lab, [x], abs(x), 0.0)
    scalar(t, "c4", "an input holding no value is read as 0", [], 0.0, 0.0, nothing=True)


def build_trig(t, fn, name):
    angles = [("zero", "c1", 0.0), ("30 degrees", "c1", PI / 6), ("45 degrees", "c1", PI / 4), ("60 degrees", "c1", PI / 3), ("120 degrees", "c1", 2 * PI / 3), ("135 degrees", "c1", 3 * PI / 4),
              ("negative 30 degrees", "c2", -PI / 6), ("negative 60 degrees", "c2", -PI / 3), ("one and a quarter turns", "c2", 2 * PI + PI / 4), ("minus one and a half turns", "c2", -3 * PI),
              ("the number 90 is read as 90 radians", "c3", 90.0), ("the number 1 is read as one radian", "c3", 1.0), ("the number 30 is read as 30 radians", "c3", 30.0)]
    if fn is math.tan:
        angles = [a for a in angles if a[0] not in ("120 degrees", "135 degrees")] + [("120 degrees", "c1", 2 * PI / 3), ("135 degrees", "c1", 3 * PI / 4)]
    for lab, c, x in angles:
        scalar(t, c, lab, [x], fn(x), 1e-12)
    if fn is math.sin:
        scalar(t, "c1", "90 degrees", [PI / 2], 1.0, 1e-12)
        scalar(t, "c1", "180 degrees", [PI], 0.0, 1e-12)
        scalar(t, "c1", "270 degrees", [3 * PI / 2], -1.0, 1e-12)
    if fn is math.cos:
        scalar(t, "c1", "90 degrees", [PI / 2], 0.0, 1e-12)
        scalar(t, "c1", "180 degrees", [PI], -1.0, 1e-12)
        scalar(t, "c1", "270 degrees", [3 * PI / 2], 0.0, 1e-12)
    if fn is math.tan:
        scalar(t, "c1", "180 degrees", [PI], 0.0, 1e-12)
        scalar(t, "c1", "225 degrees", [5 * PI / 4], 1.0, 1e-12)


def build_sqrt(t):
    for lab, c, x in [("zero", "c1", 0.0), ("one", "c1", 1.0), ("four", "c1", 4.0), ("a quarter", "c1", 0.25), ("two", "c2", 2.0), ("three", "c2", 3.0), ("one millionth", "c2", 1e-6), ("a large square", "c3", 1e12), ("a large non-square", "c3", 123456789.0)]:
        scalar(t, c, lab, [x], math.sqrt(x), reltol(math.sqrt(x)))


def build_radians(t):
    for lab, c, x in [("zero", "c1", 0.0), ("180 degrees is pi", "c1", 180.0), ("90 degrees", "c1", 90.0), ("one degree", "c1", 1.0), ("360 degrees", "c1", 360.0), ("negative 45 degrees", "c2", -45.0), ("720 degrees (two turns are not reduced)", "c2", 720.0), ("37.5 degrees", "c3", 37.5)]:
        scalar(t, c, lab, [x], x * PI / 180.0, 1e-13)


def build_max(t, pick, name):
    pairs = [("a below b", "c1", 1.0, 2.0), ("a above b", "c1", 2.0, 1.0), ("both negative", "c2", -1.0, -2.0), ("both negative, other order", "c2", -2.0, -1.0), ("equal", "c3", 3.0, 3.0), ("zero and a negative", "c3", 0.0, -0.5),
             ("large and tiny", "c4", 1e9, 1e-9), ("tiny and large", "c4", 1e-9, 1e9), ("a negative and a positive", "c4", -7.5, 4.25)]
    for lab, c, a, b in pairs:
        scalar(t, c, lab, [a, b], pick(a, b), 0.0)


def build_mod(t):
    for lab, c, a, b in [("7 by 3", "c1", 7, 3), ("an exact multiple", "c1", 6, 3), ("smaller dividend", "c1", 2, 5), ("a large dividend", "c1", 1000003, 1000), ("a large operand pair", "c1", 1000000007, 97),
                         ("negative dividend", "c2", -7, 3), ("negative multiple of the divisor", "c2", -6, 3), ("negative dividend smaller than the divisor", "c2", -2, 5), ("negative divisor", "c3", 7, -3), ("both negative", "c3", -7, -3)]:
        scalar(t, c, lab, [float(a), float(b)], math.fmod(a, b), 0.0, int_mask=3)
    for lab, c, a, b in [("zero divisor", "c4", 7, 0), ("zero by zero", "c4", 0, 0), ("negative dividend by zero", "c4", -5, 0)]:
        scalar(t, c, lab, [float(a), float(b)], 0.0, 0.0, refuse=True, int_mask=3)


def build_pow(t):
    for lab, c, a, b in [("2 to the 10", "c1", 2.0, 10.0), ("3 squared", "c1", 3.0, 2.0), ("5 cubed", "c1", 5.0, 3.0), ("negative exponent", "c2", 2.0, -2.0), ("square root as power", "c2", 9.0, 0.5), ("exponent zero", "c3", 5.0, 0.0),
                         ("zero base", "c3", 0.0, 3.0), ("negative base, odd exponent", "c4", -2.0, 3.0), ("negative base, even exponent", "c4", -2.0, 4.0), ("fractional base and exponent", "c5", 1.5, 2.5), ("base below one", "c5", 0.5, 3.0)]:
        w = math.pow(a, b)
        scalar(t, c, lab, [a, b], w, reltol(w))


def build_factorial(t):
    for n in range(0, 11):
        scalar(t, "c1", "%d factorial" % n, [float(n)], float(math.factorial(n)), 0.0, int_mask=1)
    for n in (12, 15, 20):
        scalar(t, "c2", "%d factorial" % n, [float(n)], float(math.factorial(n)), 0.0, int_mask=1)
    for n in (21, 25, 50, 100, 170):
        w = float(math.factorial(n))
        scalar(t, "c3", "%d factorial" % n, [float(n)], w, w * 1e-13, int_mask=1)
    for n in (-1, -5, 171, 1000):
        scalar(t, "c4", "%d is refused" % n, [float(n)], 0.0, 0.0, refuse=True, int_mask=1)


SERIES = []
SUMS = []
CONTEXT_CLAUSES = {("D8-REVIT-CENSUS-1437", "c5"): 1, ("D8-REVIT-CENSUS-1472", "c8"): 1, ("D8-REVIT-CENSUS-1472", "c9"): 1, ("D8-REVIT-CENSUS-1675", "c7"): 1}
COUNTSPEC = []
VECS = []
PTS = []
SPLITS = []


def build_series():
    for lab, c, a, s, n in [("five from zero", "c1", 0.0, 1.0, 5), ("negative step", "c1", 10.0, -2.5, 4), ("zero step", "c2", 3.0, 0.0, 3), ("one item", "c2", 2.0, 4.0, 1), ("start and step both fractions", "c3", -1.5, 0.25, 6),
                            ("count zero", "c4", 5.0, 1.0, 0), ("count negative", "c4", 5.0, 1.0, -3), ("tenth steps without drift (compared exactly)", "c5", 0.0, 0.1, 10), ("large start small step", "c5", 1e6, 0.001, 5)]:
        want = [a + s * i for i in range(max(n, 0))]
        tol = 0.0 if lab.startswith("tenth steps") else 1e-9
        put("k_series", "SeriesCase", c, "{%s, %s, %s, %s, %d, false, %d, {%s}, %s}" % (cs(lab), cs(c), cd(a), cd(s), n, len(want), ", ".join(cd(x) for x in want), cd(tol)))
    for lab, a, s, n in [("exactly 100000 items", 0.0, 1.0, 100000), ("one more than the limit", 0.0, 1.0, 100001), ("a million asked", 2.0, 0.5, 1000000)]:
        cnt = min(n, 100000)
        put("k_series", "SeriesCase", "c6", "{%s, %s, %s, %s, %d, true, %d, {%s, %s}, 1e-6}" % (cs(lab), cs("c6"), cd(a), cd(s), n, cnt, cd(a), cd(a + s * (cnt - 1))))


def build_counts():
    for lab, kind, cnt in [("a count of 1e300 is limited to 100000 items", 0, 1e300), ("a count of 3e9 is limited to 100000 items", 0, 3e9), ("a count of 2.6 is rounded to 3", 0, 2.6),
                           ("a count of 2.4 is rounded to 2", 0, 2.4), ("a count of -1e300 gives nothing", 0, -1e300), ("a count of 100000.4 is rounded to 100000", 0, 100000.4), ("a count holding no value is 0", 1, 0.0), ("an infinite count is read as 0", 0, float("inf"))]:
        if kind == 1:
            want = 0
        elif cnt == float("inf"):
            want = 0
        elif cnt >= 100000.0:
            want = 100000
        elif cnt <= 0:
            want = 0
        else:
            want = int(math.floor(cnt + 0.5))
        put("k_count", "CountCase", "c7", "{%s, %s, %d, %s, %d}" % (cs(lab), cs("c7"), kind, cd(cnt), want))
        COUNTS["k_series"]["c7"] = COUNTS["k_series"].get("c7", 0) + 1
    del COUNTS["k_count"]


def build_sum():
    for lab, c, items in [("one two three", "c1", [1.0, 2.0, 3.0]), ("a single item", "c1", [5.0]), ("negatives cancel", "c2", [4.0, -9.0, 2.5, -2.5]), ("fractions", "c2", [0.5, 0.25, 0.125, 0.0625]),
                          ("order of the partial sums", "c3", [10.0, -3.0, 1.0, 100.0]), ("ten tenths", "c4", [0.1] * 10)]:
        part = []
        acc = 0.0
        for x in items:
            acc += x
            part.append(acc)
        put("k_sum", "SumCase", c, "{%s, %s, {%s}, %s, {%s}, 1e-9}" % (cs(lab), cs(c), ", ".join(cd(x) for x in items), cd(acc), ", ".join(cd(x) for x in part)))


def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def dot(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def vcase(table, clause, label, a, b, unit=-1, wantv=None, wants=None, refuse=False, tol=1e-12, nin=2):
    put(table, "VecCase", clause, "{%s, %s, %d, %s, %s, %d, %s, %s, %s, %s, %s, %s}" % (
        cs(label), cs(clause), nin, vec(a), vec(b), unit, "true" if wantv is not None else "false", vec(wantv or (0, 0, 0)),
        "true" if wants is not None else "false", cd(wants if wants is not None else 0.0), ("true" if refuse else "false"), cd(tol)))


def build_cross(t):
    cases = [("x cross y", "c1", (1, 0, 0), (0, 1, 0)), ("y cross x", "c1", (0, 1, 0), (1, 0, 0)), ("y cross z", "c1", (0, 1, 0), (0, 0, 1)), ("z cross x", "c1", (0, 0, 1), (1, 0, 0)),
             ("general integers", "c2", (1, 2, 3), (4, 5, 6)), ("general with negatives", "c2", (-2, 0.5, 4), (3, -1, 2.5)), ("parallel vectors", "c3", (1, 2, 3), (2, 4, 6)), ("antiparallel vectors", "c3", (1, 0, 0), (-3, 0, 0)),
             ("a zero vector", "c3", (0, 0, 0), (1, 2, 3))]
    for lab, c, a, b in cases:
        cr = cross(a, b)
        vcase(t, c, lab, a, b, -1, cr, math.sqrt(dot(cr, cr)))
    for lab, c, a, b in [("unitize explicitly off", "c4", (0, 3, 0), (0, 0, 2)), ("unitize off, general", "c4", (1, 2, 3), (4, 5, 6))]:
        cr = cross(a, b)
        vcase(t, c, lab, a, b, 0, cr, math.sqrt(dot(cr, cr)))
    for lab, c, a, b in [("unitize on, scaled axes", "c5", (0, 3, 0), (0, 0, 2)), ("unitize on, general", "c5", (1, 2, 3), (4, 5, 6)), ("unitize on, reversed order", "c5", (4, 5, 6), (1, 2, 3))]:
        cr = cross(a, b)
        ln = math.sqrt(dot(cr, cr))
        vcase(t, c, lab, a, b, 1, tuple(x / ln for x in cr), ln)
    for lab, c, a, b in [("unitize on, a tiny result of length 1e-10 is unitized", "c5", (1e-5, 0, 0), (0, 1e-5, 0)), ("unitize on, a result of length 5e-12 is unitized", "c5", (5e-6, 0, 0), (0, 1e-6, 0)),
                         ("unitize on, a result of length 1.5e-12 is unitized", "c5", (1.5e-6, 0, 0), (0, 1e-6, 0)), ("unitize on, a result of length 1.01e-12 is unitized", "c5", (1.01e-6, 0, 0), (0, 1e-6, 0))]:
        cr = cross(a, b)
        ln = math.sqrt(dot(cr, cr))
        vcase(t, c, lab, a, b, 1, tuple(x / ln for x in cr), ln, tol=1e-20)
    for lab, c, a, b in [("unitize on, parallel stays zero with length zero", "c6", (1, 2, 3), (2, 4, 6))]:
        vcase(t, c, lab, a, b, 1, (0, 0, 0), 0.0)
    for lab, c, a, b in [("unitize on, result of length exactly 1e-12 stays as it is", "c6", (1e-6, 0, 0), (0, 1e-6, 0)), ("unitize on, result of length 9e-13 stays as it is", "c6", (9e-7, 0, 0), (0, 1e-6, 0))]:
        cr = cross(a, b)
        vcase(t, c, lab, a, b, 1, cr, math.sqrt(dot(cr, cr)), tol=1e-20)


def build_dot(t):
    for lab, c, a, b in [("integers", "c1", (1, 2, 3), (4, 5, 6)), ("fractions", "c1", (0.5, -1.5, 2.0), (4.0, 2.0, 0.25)), ("perpendicular axes", "c2", (1, 0, 0), (0, 1, 0)), ("perpendicular general", "c2", (1, 2, 2), (2, -2, 1)),
                         ("opposite directions", "c3", (1, 1, 1), (-1, -1, -1)), ("each component weighs", "c4", (1, 0, 0), (7, 11, 13)), ("y component", "c4", (0, 1, 0), (7, 11, 13)), ("z component", "c4", (0, 0, 1), (7, 11, 13)),
                         ("order does not matter", "c5", (4, 5, 6), (1, 2, 3))]:
        vcase(t, c, lab, a, b, -1, None, float(dot(a, b)))


def build_unit(t):
    for lab, c, a in [("3 4 0", "c1", (3, 4, 0)), ("negative z axis scaled", "c1", (0, 0, -5)), ("space diagonal", "c1", (1, 1, 1)), ("mixed signs", "c1", (-2, 3, -6)), ("already a unit vector", "c2", (0, 1, 0)),
                      ("very small but not zero", "c3", (1e-6, 0, 0)), ("small, 1.1e-12 long", "c3", (0, 1.1e-12, 0)), ("small, 1.01e-12 long (just above the limit)", "c3", (0, 1.01e-12, 0)), ("large", "c3", (1e8, -1e8, 2e8))]:
        ln = math.sqrt(dot(a, a))
        vcase(t, c, lab, a, (0, 0, 0), -1, tuple(x / ln for x in a), None, nin=1)
    for lab, c, a in [("the zero vector", "c4", (0, 0, 0)), ("exactly 1e-12 long", "c4", (1e-12, 0, 0)), ("exactly 1e-12 long, on the z axis, negative", "c4", (0, 0, -1e-12)), ("shorter than 1e-12 (9e-13)", "c4", (9e-13, 0, 0)), ("shorter than 1e-12, along a diagonal", "c4", (4e-13, 4e-13, 4e-13))]:
        vcase(t, c, lab, a, (0, 0, 0), -1, None, None, refuse=True, nin=1)


def build_reverse(t):
    for lab, c, a in [("positive components", "c1", (1, 2, 3)), ("mixed signs", "c1", (-4, 0.5, 7)), ("zero stays zero", "c2", (0, 0, 0)), ("one axis", "c2", (0, 0, 1)), ("reversing twice (input is already reversed)", "c3", (-1, -2, -3))]:
        vcase(t, c, lab, a, (0, 0, 0), -1, tuple(-x for x in a), None, nin=1)
    vcase(t, "c4", "nothing connected: the default input is the z axis", (0, 0, 0), (0, 0, 0), -1, (0, 0, -1), None, nin=0)
    vcase(t, "c5", "an input holding no value is the z axis", (0, 0, 0), (0, 0, 0), -1, (0, 0, -1), None, nin=-1)


def build_add(t):
    for lab, c, a, b in [("integers", "c1", (1, 2, 3), (10, 20, 30)), ("mixed signs", "c1", (1, -2, 3), (-4, 5, -6)), ("opposites give zero", "c2", (2, 3, 4), (-2, -3, -4)), ("only x", "c3", (1, 0, 0), (2, 0, 0)),
                         ("only y", "c3", (0, 1, 0), (0, 5, 0)), ("only z", "c3", (0, 0, 1), (0, 0, 7)), ("fractions", "c4", (0.25, 0.5, 0.125), (0.5, 0.25, 0.375))]:
        vcase(t, c, lab, a, b, -1, tuple(x + y for x, y in zip(a, b)), None)


def build_point(t):
    for lab, c, p, n in [("x y z", "c1", (1, 2, 3), 3), ("negative and fractional", "c1", (-4.5, 0.25, 1e3), 3), ("distinct axes", "c2", (7, 11, 13), 3), ("only x given", "c3", (5, 0, 0), 1), ("x and y given", "c3", (5, 6, 0), 2),
                         ("all zero", "c3", (0, 0, 0), 3), ("nothing given", "c3", (0, 0, 0), 0)]:
        put(t, "PointCase", c, "{%s, %s, %d, %s, %s}" % (cs(lab), cs(c), n, vec(p), vec(p)))


def build_split(t):
    for lab, c, p in [("1 2 3", "c1", (1, 2, 3)), ("negative and fractional", "c1", (-4.5, 0.25, 1e3)), ("distinct components", "c2", (7, 11, 13)), ("zero component among others", "c2", (0, 5, -9)), ("large and small", "c3", (1e9, -1e-9, 3.5))]:
        put(t, "SplitCase", c, "{%s, %s, %s, false}" % (cs(lab), cs(c), vec(p)))
    put(t, "SplitCase", "c4", "{%s, %s, %s, true}" % (cs("an input holding no value gives the origin"), cs("c4"), vec((0, 0, 0))))


# ---------------------------------------------------------------------------------------------------------------------------------
# row definitions
# ---------------------------------------------------------------------------------------------------------------------------------
ROWDEFS = []
REMAINDER_TAIL = ("and, for the whole feature, the reference application's own definition of it, equality of its results with the reference application's for the same input, the clear message it "
                  "gives for invalid input, and one undo step restoring the original")


def row(rid, split, test, node, op, table, checker, args, statement, clauses, rest, oracle, tol_text):
    rest = rest + "; the value read from an input of the wrong kind (a text, a curve or a list) or from a boolean input, the fallback values of the shared input accessors of the Flow engine"
    ROWDEFS.append(dict(id=rid, split_id=split, test=test, node=node, op=op, table=table, checker=checker, args=args, statement=statement, clauses=clauses, rest=rest, oracle=oracle, tol_text=tol_text))


def define():
    n = [6000]

    def nid():
        n[0] += 1
        return "D8-REVIT-SPLITB-%d" % n[0]
    T = "k_"
    build_abs("k_abs"); build_trig("k_sin", math.sin, "sin"); build_trig("k_cos", math.cos, "cos"); build_trig("k_tan", math.tan, "tan"); build_sqrt("k_sqrt"); build_radians("k_rad")
    build_max("k_max", max, "max"); build_max("k_min", min, "min"); build_mod("k_mod"); build_pow("k_pow"); build_factorial("k_fact")
    build_series(); build_counts(); build_sum(); build_cross("k_cross"); build_dot("k_dot"); build_unit("k_unit"); build_reverse("k_rev"); build_add("k_vadd"); build_point("k_pt"); build_split("k_split")

    def S(rid, test, node, op, table, args, statement, clauses, rest, oracle, tol_text, checker="CheckScalar"):
        row(rid, nid(), test, node, op, table, checker, args, statement, clauses, rest, oracle, tol_text)
    tol_abs = "numbers within the tolerance column of each case (0 to 1e-12 absolute, or 1e-13 relative, stated per case); refusals equal exactly"

    S("D8-REVIT-CENSUS-1437", "FamCensusTenAbs", "Absolute", "Absolute", "k_abs", ["Absolute", 1, 0],
      "Dino 8's Absolute component (the Flow engine) gives the absolute value of a number: a negative number gives its positive counterpart exactly (-3, -0.5, -1e-300, -1e300), a positive number and zero give themselves, and an input holding no value is read as 0; the engine call that hands a result on puts it on the output port it names, after the results already there, with the ports in between empty.",
      {"c1": "negative inputs give the same magnitude with the sign dropped (integers, fractions, 1e-300 and 1e300)", "c2": "positive inputs are returned unchanged", "c3": "zero gives zero", "c4": "an input holding no value is read as 0 and gives 0", "c5": "the engine's single-result output call puts each result on the port it names in call order with its branch path, creates the ports before it empty and does not mark the port as a list"},
      "behaviour for the text, list and missing inputs, the matching of lists of values item by item, the node description and palette entry", "the closed form |x|", tol_abs)
    for rid, test, nodename, fnname, tab in [("D8-REVIT-CENSUS-1460", "FamCensusTenSine", "Sine", "sine", "k_sin"), ("D8-REVIT-CENSUS-1444", "FamCensusTenCosine", "Cosine", "cosine", "k_cos"), ("D8-REVIT-CENSUS-1463", "FamCensusTenTangent", "Tangent", "tangent", "k_tan")]:
        if tab == "k_tan":
            angs = "the angles 0, 30, 45, 60, 120, 135, 180 and 225 degrees"
            angs2 = "0, 30, 45, 60, 120, 135, 180 and 225"
        else:
            angs = "the angles 0, 30, 45, 60, 90, 120, 135, 180 and 270 degrees"
            angs2 = "0, 30, 45, 60, 90, 120, 135, 180 and 270"
        extra = {"k_sin": "its values are in [-1, 1]", "k_cos": "its values are in [-1, 1]", "k_tan": "the angles where it is undefined (odd multiples of 90 degrees) are not claimed"}[tab]
        S(rid, test, nodename, nodename, tab, [nodename, 1, 0],
          "Dino 8's %s component (the Flow engine) gives the %s of an angle given in radians: %s, negative angles, angles beyond one turn, and plain numbers read as radians (the number 90 is 90 radians, not a right angle); %s." % (nodename, fnname, angs, extra),
          {"c1": "the %s of %s degrees, given in radians" % (fnname, angs2), "c2": "negative angles and angles beyond one turn", "c3": "the input is in radians: 1, 30 and 90 are read as radians"},
          "angles where the function is undefined or not finite, values near them, the unit setting of the document, lists of angles item by item, the node description", "Python math.%s on the stated double input" % nodename.lower()[:3], "numbers within 1e-12 absolute of the Python value (a 0.1 percent error in any term is far outside)")
    S("D8-REVIT-CENSUS-1461", "FamCensusTenSqrt", "Sqrt", "Sqrt", "k_sqrt", ["Sqrt", 1, 0],
      "Dino 8's Sqrt component (the Flow engine) gives the square root of a number that is zero or positive: 0, 1, 4 and a quarter give 0, 1, 2 and a half, non-squares such as 2, 3 and 123456789 give the rounded root, and 1e-6 and 1e12 give 1e-3 and 1e6.",
      {"c1": "perfect squares (0, 1, 4, 0.25) give exact roots", "c2": "2, 3 and one millionth give the rounded square root", "c3": "a large square (1e12) and a large non-square"},
      "negative inputs (the node's own result for them is not pinned), the sign of a zero result for an input of negative zero, lists item by item, the node description", "Python math.sqrt", "numbers within 1e-13 relative of the Python value")
    S("D8-REVIT-CENSUS-1445", "FamCensusTenRadians", "Radians", "Radians", "k_rad", ["Radians", 1, 0],
      "Dino 8's Radians component (the Flow engine) converts degrees to radians by multiplying by pi over 180: 180 gives pi, 90 gives pi over 2, 0 gives 0, 1 gives 0.017453..., negative angles keep their sign and 720 degrees gives four pi (angles are not reduced to one turn).",
      {"c1": "0, 90, 180, 360 and 1 degree", "c2": "negative angles and 720 degrees (no reduction)", "c3": "a fractional angle (37.5)"},
      "lists item by item, the reverse conversion node, the node description", "the closed form degrees x pi / 180", "numbers within 1e-13 of the closed form")
    S("D8-REVIT-CENSUS-1451", "FamCensusTenMax", "Maximum", "Maximum", "k_max", ["Maximum", 2, 0],
      "Dino 8's Maximum component (the Flow engine) gives the larger of two numbers: for either order of the two, for two negatives, for equal numbers, for zero against a negative and for numbers a factor of 1e18 apart.",
      {"c1": "a below b and a above b give b and a", "c2": "two negative numbers", "c3": "equal numbers and zero against a negative", "c4": "very different magnitudes and mixed signs"},
      "lists item by item, more than two inputs, not-a-number inputs, the node description", "Python max", "exact equality")
    S("D8-REVIT-CENSUS-1452", "FamCensusTenMin", "Minimum", "Minimum", "k_min", ["Minimum", 2, 0],
      "Dino 8's Minimum component (the Flow engine) gives the smaller of two numbers: for either order of the two, for two negatives, for equal numbers, for zero against a negative and for numbers a factor of 1e18 apart.",
      {"c1": "a below b and a above b give a and b", "c2": "two negative numbers", "c3": "equal numbers and zero against a negative", "c4": "very different magnitudes and mixed signs"},
      "lists item by item, more than two inputs, not-a-number inputs, the node description", "Python min", "exact equality")
    S("D8-REVIT-CENSUS-1453", "FamCensusTenModulus", "Modulus", "Modulus", "k_mod", ["Modulus"],
      "Dino 8's Modulus component (the Flow engine) gives the remainder of the integer division of whole numbers A by B as a whole number that takes the sign of A and is smaller in size than B (7 mod 3 is 1, -7 mod 3 is -1, 7 mod -3 is 1, -7 mod -3 is -1, 6 mod 3 is 0, 2 mod 5 is 2), and refuses a zero divisor with an error and no result.",
      {"c1": "positive whole numbers: exact multiples, a dividend smaller than the divisor and large operands", "c2": "a negative dividend keeps its sign", "c3": "a negative divisor does not change the result", "c4": "a zero divisor (also with a zero or negative dividend) is refused with an error and no result"},
      "operands that are not whole numbers (the component rounds them), operands beyond the int range, the floored (always non-negative) modulo of other programs, lists item by item, the node description", "exact integer remainder (Python math.fmod on integers)", "exact equality of the whole-number result; refusals have an error message and no output")
    S("D8-REVIT-CENSUS-1454", "FamCensusTenPower", "Power", "Power", "k_pow", ["Power", 2, 0],
      "Dino 8's Power component (the Flow engine) raises A to the power B for the cases where the real result exists: integer powers, negative exponents, the exponent one half, exponent 0 (gives 1), base 0, negative bases with integer exponents (sign by parity) and fractional bases and exponents.",
      {"c1": "positive integer powers (2^10, 3^2, 5^3)", "c2": "a negative exponent and the exponent one half", "c3": "exponent 0 and a zero base", "c4": "a negative base with an odd and an even integer exponent", "c5": "fractional base and exponent"},
      "a negative base with a fractional exponent, 0 to a negative power, overflow, lists item by item, the node description", "Python math.pow", "numbers within 1e-13 relative of the Python value")
    S("D8-REVIT-CENSUS-1447", "FamCensusTenFactorial", "Factorial", "Factorial", "k_fact", ["Factorial", 1, 1],
      "Dino 8's Factorial component (the Flow engine) gives n factorial for a whole number n from 0 to 170 (0 and 1 give 1, n up to 20 are exact, larger values agree with the exact integer to 1e-13 relative) and refuses a negative number and a number above 170, whose factorial does not fit a double.",
      {"c1": "0 to 10 factorial exactly", "c2": "12, 15 and 20 factorial exactly", "c3": "21, 25, 50, 100 and 170 factorial to 1e-13 relative", "c4": "-1, -5, 171 and 1000 are refused with an error and no result"},
      "the warning text above 20 factorial, the default input value, non-integer inputs, lists item by item, the node description", "exact integer factorial (Python math.factorial)", "exact up to 20 factorial, 1e-13 relative above; refusals have an error message and no output")
    S("D8-REVIT-CENSUS-1472", "FamCensusTenSeries", "Series", "Series", "k_series", ["Series"],
      "Dino 8's Series component (the Flow engine) gives Count numbers Start + Step x i for i from 0: any sign and fraction of Start and Step, a zero step (repeats Start), a count of 1, and no numbers for a count of 0 or below; each item is worked out from its index so that tenth steps do not drift; at most 100000 numbers come out, whatever count is asked (also a count as large as 1e300 or 3e9); a count with a fraction is rounded to the nearest whole number (2.6 gives 3 numbers), a very negative count, an infinite count and a count holding no value give none; the engine call that hands on a list puts its items in order on the port it names, marks the port as a list output and leaves the ports in between empty and unmarked, and the whole-number input read rounds half away from zero, limits to the int range and reads an infinite, not-a-number or missing value as 0.",
      {"c1": "five items from 0 step 1 and a negative step", "c2": "a zero step and a single item", "c3": "fractional start and step", "c4": "count 0 and count -3 give an empty list", "c5": "ten tenths (0 + 0.1 x i, i = 0 to 9) equal the Python values exactly, so no error builds up from adding the step repeatedly; a large start with a tiny step agrees with Start + Step x i to 1e-9", "c6": "counts of 100000, 100001 and a million give 100000 numbers, the first being Start and the last Start + Step x 99999", "c7": "a count given as 1e300, 3e9 or 100000.4 gives 100000 numbers, 2.6 and 2.4 round to 3 and 2, -1e300, an infinite count and a count holding no value give none", "c8": "the engine's list output call puts the items in order with their branch path on the port it names, marks that port as a list output and leaves the ports in between empty and unmarked", "c9": "the whole-number input read: 2.5, -2.5 and 2.4 give 3, -3 and 2, 1e300 and 3e9 are limited to the int range, an infinite, not-a-number, text or missing input gives the fallback, a whole number is itself"},
      "the default values, lists of starts or steps matched item by item, the node description", "the closed form Start + Step x i in Python floats", "numbers within 1e-9 of the closed form, except the ten-tenths case which is exactly equal (counts and emptiness exact)", checker="CheckSeries")
    S("D8-REVIT-CENSUS-1462", "FamCensusTenMassAddition", "Mass Addition", "Mass Addition", "k_sum", ["Mass Addition"],
      "Dino 8's Mass Addition component (the Flow engine) gives the sum of a list of numbers and, as a second output, the running sums after each item in order: [1, 2, 3] gives 6 and 1, 3, 6; negative items subtract and a single item gives itself.",
      {"c1": "the sum and running sums of short integer lists and a single item", "c2": "negative items and fractions", "c3": "the running sums follow the order of the list", "c4": "ten tenths agrees with sequential addition to 1e-9"},
      "an empty list, nested lists and trees, non-number items, the node description", "sequential addition of the items in Python floats", "numbers within 1e-9 (the count of running sums exact)", checker="CheckSum")
    S("D8-REVIT-CENSUS-1675", "FamCensusTenCross", "Cross Product", "Cross Product", "k_cross", ["Cross Product"],
      "Dino 8's Cross Product component (the Flow engine) gives the vector cross product A x B by the right-hand rule and, as a second output, its length: x cross y is z, y cross x is -z, parallel vectors and a zero vector give the zero vector with length 0, and with the Unitize input on the result has length 1 while the length output still reports the length before unitizing; unitizing leaves a result no longer than 1e-12 (a zero result included) as it is; the engine call that reads a boolean input gives true and false as set and the fallback (false unless given) for an input holding no value.",
      {"c1": "the unit axes in both orders", "c2": "general integer and fractional vectors (and the length output)", "c3": "parallel, antiparallel and zero vectors", "c4": "with Unitize off the result is the plain cross product", "c5": "with Unitize on the result has length 1 (also for results as short as 1e-10, 5e-12, 1.5e-12 and 1.01e-12, all above 1e-12) and the length output is the length before unitizing", "c6": "Unitize on with parallel vectors stays zero, and a result no longer than 1e-12 (exactly 1e-12, 9e-13) stays as it is", "c7": "the boolean input read: true and false read as given whatever the fallback, an input holding no value or a missing input reads as the fallback (false unless given)"},
      "the warning text for parallel vectors, a Unitize input that is not a boolean, whether the Unitize port is marked optional, planes and other kinds as inputs, lists item by item, the node description", "exact arithmetic cross product (a2 b3 - a3 b2, ...)", "numbers within 1e-12 of the closed form", checker="CheckVec")
    S("D8-REVIT-CENSUS-1676", "FamCensusTenDot", "Dot Product", "Dot Product", "k_dot", ["Dot Product"],
      "Dino 8's Dot Product component (the Flow engine) gives the dot product of two vectors, the sum of the products of matching components: (1, 2, 3) . (4, 5, 6) is 32, perpendicular vectors give 0, opposite vectors give a negative number, and every component of both vectors counts.",
      {"c1": "integer and fractional vectors", "c2": "perpendicular vectors give 0", "c3": "opposite directions give a negative result", "c4": "each of the three components contributes (axis vector against 7, 11, 13)", "c5": "the order of the two vectors does not matter"},
      "the unit angle interpretation, points and values of other kinds (text, curve) as inputs, lists item by item, the node description", "exact arithmetic a1 b1 + a2 b2 + a3 b3", "numbers within 1e-12 of the closed form", checker="CheckVec")
    S("D8-REVIT-CENSUS-1673", "FamCensusTenUnitVector", "Unit Vector", "Unit Vector", "k_unit", ["Unit Vector"],
      "Dino 8's Unit Vector component (the Flow engine) gives the vector scaled to length 1 with the same direction ((3, 4, 0) gives (0.6, 0.8, 0), (0, 0, -5) gives (0, 0, -1), a vector of length 1e-6 and one of length 1e8 are scaled too) and refuses a vector no longer than 1e-12 (the zero vector, one exactly 1e-12 long, 9e-13 long and 4e-13 along a diagonal) with an error and no result; 1.1e-12 and 1.01e-12 are long enough.",
      {"c1": "(3, 4, 0), (0, 0, -5), the space diagonal and a mixed-sign vector give the unit vector", "c2": "a unit vector stays itself", "c3": "very small (1e-6, 1.1e-12, 1.01e-12) and large vectors are scaled", "c4": "the zero vector and vectors no longer than 1e-12 (exactly 1e-12 included) are refused with an error and no result"},
      "lists item by item, points and values of other kinds (text, curve) as inputs, the node description", "closed form v / |v| in Python floats", "numbers within 1e-12 of the closed form; refusals have an error message and no output", checker="CheckVec")
    S("D8-REVIT-CENSUS-1678", "FamCensusTenVectorReverse", "Vector Reverse", "Vector Reverse", "k_rev", ["Vector Reverse"],
      "Dino 8's Vector Reverse component (the Flow engine) gives the opposite vector with every component's sign changed: (1, 2, 3) gives (-1, -2, -3), mixed signs flip each, the zero vector stays zero; with nothing connected, or an input holding no value, the input is (0, 0, 1) and the result (0, 0, -1).",
      {"c1": "positive and mixed-sign vectors", "c2": "the zero vector and a single axis", "c3": "a vector that is already negative becomes positive", "c4": "with nothing connected the input is the vector (0, 0, 1), so the result is (0, 0, -1)", "c5": "an input holding no value is read as the vector (0, 0, 1), so the result is (0, 0, -1)"},
      "lists item by item, points and values of other kinds (text, curve) as inputs, the node description", "negation of each component", "exact equality", checker="CheckVec")
    S("D8-REVIT-CENSUS-1671", "FamCensusTenVectorAdd", "Vector Addition", "Vector Addition", "k_vadd", ["Vector Addition"],
      "Dino 8's Vector Addition component (the Flow engine) gives the sum of two vectors component by component: integer and mixed-sign vectors, opposite vectors giving zero, vectors along a single axis and fractions.",
      {"c1": "integer and mixed-sign vectors", "c2": "opposite vectors give the zero vector", "c3": "each axis separately", "c4": "fractional components"},
      "lists item by item, more than two vectors, points and values of other kinds (text, curve) as inputs, the node description", "component-wise addition", "numbers within 1e-12 of the closed form", checker="CheckVec")
    S("D8-REVIT-CENSUS-1543", "FamCensusTenConstructPoint", "Construct Point", "Construct Point", "k_pt", ["Construct Point"],
      "Dino 8's Construct Point component (the Flow engine) creates the point (x, y, z) from three numbers, exactly; a coordinate that is not given is 0.",
      {"c1": "(1, 2, 3) and a point with a negative, a fractional and a large coordinate", "c2": "each coordinate lands in its own axis (7, 11, 13)", "c3": "coordinates that are not given are 0 (only x, x and y)"},
      "lists of coordinates matched item by item, points as inputs, the node description", "the identity of the coordinates", "exact equality", checker="CheckPoint")
    for rid, test, axis, idx in [("D8-REVIT-CENSUS-1548", "FamCensusTenPointX", "X", 0), ("D8-REVIT-CENSUS-1549", "FamCensusTenPointY", "Y", 1), ("D8-REVIT-CENSUS-1550", "FamCensusTenPointZ", "Z", 2)]:
        S(rid, test, "Deconstruct Point", "Deconstruct Point (output %s)" % axis, "k_split", ["Deconstruct Point", idx],
          "Dino 8's Deconstruct Point component (the Flow engine) gives the %s coordinate of a point, exactly, as its %s output (points with distinct components, a zero component, negative, fractional and large values); an input holding no value reads as the origin, so every output is 0." % (axis.lower(), axis),
          {"c1": "ordinary and negative, fractional, large coordinates", "c2": "distinct components (7, 11, 13) and a zero component land in the right output", "c3": "values 1e9, -1e-9 and 3.5 are returned exactly", "c4": "an input holding no value reads as the origin and gives 0"},
          "the other two outputs, lists of points, the node description", "the identity of the coordinate", "exact equality", checker="CheckSplit")
define_done = False


def emit():
    types = ["ScalarCase", "SeriesCase", "CountCase", "SumCase", "VecCase", "PointCase", "SplitCase"]
    out = ["// GENERATED by tools/xo/family_harness/gen_censusten.py - do not edit; regenerate with the script.",
           "// Case tables of the census10 family. Every expected value comes from the Python oracle named in the generator (math module, exact integer arithmetic).",
           "#pragma once", "", "#include <cmath>", "#include <vector>", "", '#include "../fam_censusten_types.h"', "", "namespace fam_censusten {", ""]
    ctypes = {"CountCase": "CountCase", "ScalarCase": "ScalarCase", "SeriesCase": "SeriesCase", "SumCase": "SumCase", "VecCase": "VecCase", "PointCase": "PointCase", "SplitCase": "SplitCase"}
    for name, (ct, inits) in TABLES.items():
        out.append("inline const std::vector<%s> %s = {" % (ct, name))
        for i in inits:
            out.append("    " + i + ",")
        out.append("};")
        out.append("")
    out.append("}  // namespace fam_censusten")
    data = "\n".join(out) + "\n"
    t = ["// GENERATED by tools/xo/family_harness/gen_censusten.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_censusten_data.h through fam_censusten_support.h.",
         "#ifdef DINO8_TEST_HAS_FLOW_ENGINE", '#include "data/fam_censusten_data.h"', '#include "fam_censusten_support.h"', '#include "test_registry.h"', ""]
    for r in ROWDEFS:
        t.append("D8_EXTRA_TEST(%s) {" % r["test"])
        for cid in r["clauses"]:
            t.append("  // clause: %s %s" % (r["id"], cid))
            args = r["args"] if r["checker"] == "CheckSplit" else r["args"][:1]
            if (r["id"], cid) in CONTEXT_CLAUSES:
                t.append('  fam_censusten::CheckContext("%s", "%s");' % (r["id"], cid))
                continue
            if cid == "c7" and r["checker"] == "CheckSeries":
                a = ", ".join(['"%s"' % x if isinstance(x, str) else str(x) for x in args])
                t.append('  fam_censusten::CheckCount("%s", %s, fam_censusten::k_count, "c7");' % (r["id"], a))
                continue
            a = ", ".join(['"%s"' % x if isinstance(x, str) else str(x) for x in args])
            t.append('  fam_censusten::%s("%s", %s, fam_censusten::%s, "%s");' % (r["checker"], r["id"], a, r["table"], cid))
        t.append("}")
        t.append("")
    t.append("#endif  // DINO8_TEST_HAS_FLOW_ENGINE")
    return data, "\n".join(t) + "\n"


def check_clauses():
    for (rid, cid), n in CONTEXT_CLAUSES.items():
        for r in ROWDEFS:
            if r["id"] == rid:
                COUNTS.setdefault(r["table"], {})[cid] = n
    for r in ROWDEFS:
        for cid in r["clauses"]:
            if COUNTS.get(r["table"], {}).get(cid, 0) == 0:
                raise SystemExit("row %s clause %s has no case in %s" % (r["id"], cid, r["table"]))
        extra = set(COUNTS[r["table"]]) - set(r["clauses"])
        if extra:
            raise SystemExit("row %s table %s has cases of unknown clauses %s" % (r["id"], r["table"], extra))


def rows_json():
    res = []
    for r in ROWDEFS:
        counts = COUNTS[r["table"]]
        total = sum(counts.values())
        res.append({"id": r["id"], "split_id": r["split_id"], "test": "extra::" + r["test"], "program": "revit", "op": "the Flow component %s" % r["op"],
                    "statement": r["statement"],
                    "corpus": "fam_censusten_tests.cpp with data/fam_censusten_data.h (gen_censusten.py): %d cases in %d clause groups (%s) from %s" % (total, len(counts), ", ".join("%s %d" % (k, counts[k]) for k in sorted(counts)), r["oracle"]),
                    "tolerance": {"class": "TOLERANCE", "threshold": r["tol_text"]},
                    "clauses": [{"id": k, "text": v} for k, v in r["clauses"].items()], "rest": r["rest"],
                    "notes": "P2 census10 2026-12-30: test extra::%s in dino8-kernel/tests/extra/fam_censusten_tests.cpp, tables from tools/xo/family_harness/gen_censusten.py (oracle: %s); clauses %s all asserted; narrowed to the Dino Flow component %s, remainder in open row %s" % (r["test"], r["oracle"], ", ".join(r["clauses"]), r["op"], r["split_id"])})
    return res


def main():
    define()
    check_clauses()
    data, tests = emit()
    rows = json.dumps(rows_json(), indent=1, ensure_ascii=False) + "\n"
    outs = [(DATA, data), (TESTS, tests), (ROWS, rows)]
    if "--check" in sys.argv:
        bad = [p for p, c in outs if not os.path.exists(p) or open(p, encoding="utf-8").read() != c]
        if bad:
            raise SystemExit("outputs differ: %s" % bad)
        print("ok")
        return
    for p, c in outs:
        with open(p, "w", encoding="utf-8", newline="\n") as f:
            f.write(c)
    print("rows %d, cases %d" % (len(ROWDEFS), sum(len(v[1]) for v in TABLES.values())))


if __name__ == "__main__":
    main()
