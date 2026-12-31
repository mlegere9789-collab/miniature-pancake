#!/usr/bin/env python3
"""Oracle generator of the census92 family (SketchUp dynamic-component formula functions and instance/outliner model rows).

Writes, from the spec tables below (names, arities, domains, closed forms and a separately written reference model of the instance tree
that uses exact fractions; nothing here calls the repository code):
    dino8-kernel/tests/extra/data/fam_censusninetytwo_data.h   the case tables
    dino8-kernel/tests/extra/fam_censusninetytwo_tests.cpp     one registered test per row, clause tags above each check
    tools/xo/family_harness/censusninetytwo_rows.json          Register edits (statement, acceptance, clauses, notes, remainder row)
    python3 tools/xo/family_harness/gen_censusninetytwo.py [--check]
"""
import json
import math
import os
import sys
from decimal import Decimal, getcontext
from fractions import Fraction

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
SPLIT0 = 5868

# ------------------------------------------------------------------------------------------------ formula functions
SQ3 = math.sqrt(3.0)
INF = float("inf")
NAN = float("nan")

# closed-form anchors (value, expected) the generator asserts before it trusts math.* for the table
assert abs(math.sin(math.radians(30.0)) - 0.5) < 1e-15
assert abs(math.cos(math.radians(60.0)) - 0.5) < 1e-15
assert abs(math.atan(SQ3) * 180.0 / math.pi - 60.0) < 1e-12
assert abs(math.log(math.e) - 1.0) < 1e-15


def deg(x):
    return x * 180.0 / math.pi


def rad(x):
    return x * math.pi / 180.0



# exact oracle of the trigonometric functions of an angle in degrees: 120 decimal digits, the angle (a double, taken exactly) reduced by 360 degrees
# and turned into radians with pi to 120 digits; the pinned value is that true value rounded to a double. The generator checks that the plain double
# formula stays within 1e-13 of it for every pinned case, so the 1e-12 tolerance of the rows is measured against the true value.
getcontext().prec = 120

def dpi():
    getcontext().prec += 2
    three = Decimal(3)
    lasts, t, s, n, na, d, da = 0, three, 3, 1, 0, 0, 24
    while s != lasts:
        lasts = s
        n, na = n + na, na + 8
        d, da = d + da, da + 32
        t = (t * n) / d
        s += t
    getcontext().prec -= 2
    return +s
PI = dpi()
def dsin(x):
    getcontext().prec += 2
    i, lasts, s, fact, num, sign = 1, 0, x, 1, x, 1
    while s != lasts:
        lasts = s
        i += 2
        fact *= i * (i - 1)
        num *= x * x
        sign *= -1
        s += num / fact * sign
    getcontext().prec -= 2
    return +s
def dcos(x):
    getcontext().prec += 2
    i, lasts, s, fact, num, sign = 0, 0, 1, 1, 1, 1
    while s != lasts:
        lasts = s
        i += 2
        fact *= i * (i - 1)
        num *= x * x
        sign *= -1
        s += num / fact * sign
    getcontext().prec -= 2
    return +s
def xrad(a):
    d = Decimal(a) % Decimal(360)
    return d * PI / 180


def _snap(v):
    return 0.0 if abs(v) < 1e-100 else v


def _within(exact, plain, what):
    assert abs(exact - plain) <= 1e-13 * abs(exact) + 1e-13, (what, exact, plain)
    return exact


def esin(a):
    return _within(_snap(float(dsin(xrad(a)))), math.sin(rad(a)), ("sin", a))


def ecos(a):
    return _within(_snap(float(dcos(xrad(a)))), math.cos(rad(a)), ("cos", a))


def etan(a):
    x = xrad(a)
    return _within(_snap(float(dsin(x) / dcos(x))), math.tan(rad(a)), ("tan", a))


def N(v):
    return ("n", v)


def T(s):
    return ("t", s)


FUNC = {}   # name -> dict(rows: id, test, one-line description, values, arity, types, domain)


def fnum(name):
    def deco(f):
        FUNC[name] = f
        return f
    return deco


def values(fn, pts, ok_result):
    return [{"args": [N(a) for a in p], "ok": True, "res": ok_result(*p)} for p in pts]


def refused(args):
    return {"args": args, "ok": False, "res": None}


F = {}


def add(name, row, test, what, vals, domain, nargs, text_ok=False):
    F[name] = {"row": row, "test": test, "what": what, "values": vals, "domain": domain, "nargs": nargs}


one = lambda f, pts: [{"args": [N(p)], "ok": True, "res": N(f(p))} for p in pts]

add("SIN", "D8-SKETCHUP-CENSUS-0448", "FamCensusNinetyTwoDcSin", "sine of an angle in degrees",
    one(esin, [0.0, 30.0, 90.0, -30.0, 45.0, 180.0, 270.0, 360.0, 720.0, 1.0, -90.0, 0.001]), [], 1)
add("COS", "D8-SKETCHUP-CENSUS-0441", "FamCensusNinetyTwoDcCos", "cosine of an angle in degrees",
    one(ecos, [0.0, 60.0, 90.0, -60.0, 45.0, 180.0, 270.0, 360.0, 1.0, -180.0, 120.0]), [], 1)
add("TAN", "D8-SKETCHUP-CENSUS-0449", "FamCensusNinetyTwoDcTan", "tangent of an angle in degrees, refused at odd multiples of 90",
    one(etan, [0.0, 45.0, 135.0, -45.0, 89.9, 90.1, 180.0, 60.0, -60.0, 360.0, 1.0, 260.0, 450.5, 80.0, -80.0, 100.0]),
    [[N(90.0)], [N(-90.0)], [N(270.0)], [N(450.0)], [N(3690.0)], [N(-270.0)]], 1)
add("ASIN", "D8-SKETCHUP-CENSUS-0438", "FamCensusNinetyTwoDcAsin", "inverse sine in degrees for arguments from -1 to 1",
    one(lambda a: deg(math.asin(a)), [-1.0, -0.5, 0.0, 0.5, 1.0, 0.25, -0.999999, 0.999999]),
    [[N(1.000001)], [N(-1.000001)], [N(2.0)], [N(-7.5)]], 1)
add("ACOS", "D8-SKETCHUP-CENSUS-0437", "FamCensusNinetyTwoDcAcos", "inverse cosine in degrees for arguments from -1 to 1",
    one(lambda a: deg(math.acos(a)), [-1.0, -0.5, 0.0, 0.5, 1.0, 0.25, -0.999999, 0.999999]),
    [[N(1.000001)], [N(-1.000001)], [N(2.0)], [N(-7.5)]], 1)
add("ATAN", "D8-SKETCHUP-CENSUS-0439", "FamCensusNinetyTwoDcAtan", "inverse tangent in degrees",
    one(lambda a: deg(math.atan(a)), [0.0, 1.0, -1.0, SQ3, 1e6, -1e6, 0.5, -SQ3, 1e-6]), [], 1)
add("ATAN2", "D8-SKETCHUP-CENSUS-0440", "FamCensusNinetyTwoDcAtanTwo", "two-argument inverse tangent in degrees, from -180 to 180 inclusive (-180 is reached for a negative x with a negative y so small that it underflows)",
    [{"args": [N(y), N(x)], "ok": True, "res": N(deg(math.atan2(y, x)))} for (y, x) in
     [(0.0, 1.0), (1.0, 0.0), (0.0, -1.0), (-1.0, 0.0), (1.0, 1.0), (-1.0, -1.0), (1.0, -1.0), (-1.0, 1.0), (0.0, -5.0), (3.0, 4.0), (-2.0, 0.5), (1e-9, 1.0)]],
    [[N(0.0), N(0.0)]], 2)
add("DEGREES", "D8-SKETCHUP-CENSUS-0442", "FamCensusNinetyTwoDcDegrees", "radians to degrees",
    one(deg, [math.pi, 0.0, math.pi / 2, -math.pi, 1.0, 2 * math.pi, 0.5, -3.0]), [], 1)
add("RADIANS", "D8-SKETCHUP-CENSUS-0446", "FamCensusNinetyTwoDcRadians", "degrees to radians",
    one(rad, [180.0, 90.0, -45.0, 0.0, 1.0, 360.0, 57.29577951308232, -720.0]), [], 1)
add("LOG", "D8-SKETCHUP-CENSUS-0443", "FamCensusNinetyTwoDcLog", "natural logarithm of a number above 0",
    one(math.log, [1.0, math.e, 10.0, 0.5, 1e-300, 100.0, 2.0, 1e300]),
    [[N(0.0)], [N(-1.0)], [N(-1e-300)], [N(-0.0)]], 1)
add("MAX", "D8-SKETCHUP-CENSUS-0444", "FamCensusNinetyTwoDcMax", "largest of one or more numbers",
    [{"args": [N(v) for v in p], "ok": True, "res": N(max(p))} for p in
     [(3.0,), (1.0, 2.0), (2.0, 1.0), (-1.0, -5.0, -3.0), (5.0, 5.0), (1.0, 9.0, 3.0, 7.0), (9.0, 1.0, 3.0, 7.0), (1.0, 3.0, 7.0, 9.0), (-0.5, -0.25), (0.0, -0.0, 1e-300)]],
    [], 0)
add("MIN", "D8-SKETCHUP-CENSUS-0445", "FamCensusNinetyTwoDcMin", "smallest of one or more numbers",
    [{"args": [N(v) for v in p], "ok": True, "res": N(min(p))} for p in
     [(3.0,), (1.0, 2.0), (2.0, 1.0), (-1.0, -5.0, -3.0), (5.0, 5.0), (1.0, 9.0, 3.0, 7.0), (9.0, 1.0, 3.0, 7.0), (7.0, 9.0, 3.0, 1.0), (-0.5, -0.25), (0.0, 1e-300)]],
    [], 0)
add("TRUNC", "D8-SKETCHUP-CENSUS-0450", "FamCensusNinetyTwoDcTrunc", "the whole part of a number, cut towards zero",
    one(math.trunc, [2.7, -2.7, 0.9, -0.9, 5.0, -5.0, 123456.999, -123456.999, 0.0, 1e15 + 0.5]), [], 1)


def right_cases():
    pts = [("abcdef", 3), ("abc", 0), ("abc", 3), ("abc", 10), ("", 2), ("a", 1), ("hello world", 5), ("hello world", 1), ("ab", 1), ("abc", 4), ("", 1), ("", 0), ("abc", 2), ("ab", 3), ("ab", 2)]
    return [{"args": [T(s), N(float(n))], "ok": True, "res": T(s[len(s) - n:] if n < len(s) else s)} for s, n in pts]


add("RIGHT", "D8-SKETCHUP-CENSUS-0447", "FamCensusNinetyTwoDcRight", "the last characters of ASCII text",
    right_cases(), [[T("abc"), N(-1.0)], [T("abc"), N(1.5)], [T("abc"), N(INF)], [T("caf\xc3\xa9"), N(2.0)], [T("abc"), N(0.5)], [T("a\x80"), N(1.0)], [T("\x7f\x80"), N(1.0)]], 2)

EDGE = {"SIN": [1e4, -1e4], "COS": [1e4, -36000.0], "TAN": [1e4, -89.9], "ASIN": [], "ACOS": [], "ATAN": [1e300, -1e300],
        "ATAN2": [(1e300, 1e-300), (-1e-300, -1e300)], "DEGREES": [1e300, -1e300], "RADIANS": [1e300, -1e300], "LOG": [1e-308, 1.7e308],
        "MAX": [(1e308, -1e308), (1.7e308,), (-1.7e308, -1.6e308)], "MIN": [(1e308, -1e308), (-1.7e308,), (1.7e308, 1.6e308)],
        "TRUNC": [1e300, -1e300, 4503599627370497.5, -0.5], "RIGHT": []}
EVAL = {"SIN": lambda a: esin(a[0]), "COS": lambda a: ecos(a[0]), "TAN": lambda a: etan(a[0]), "ASIN": lambda a: deg(math.asin(a[0])),
        "ACOS": lambda a: deg(math.acos(a[0])), "ATAN": lambda a: deg(math.atan(a[0])), "ATAN2": lambda a: deg(math.atan2(a[0], a[1])), "DEGREES": lambda a: deg(a[0]),
        "RADIANS": lambda a: rad(a[0]), "LOG": lambda a: math.log(a[0]), "MAX": lambda a: max(a), "MIN": lambda a: min(a), "TRUNC": lambda a: float(math.trunc(a[0]))}
RIGHT_EDGE = [("x" * 40 + "tail", 4.0), ("x" * 40 + "tail", 44.0), ("x" * 40 + "tail", 1e9), ("abc", 2.0)]


def edge_cases(name):
    if name == "RIGHT":
        return [{"args": [T(s), N(n)], "ok": True, "res": T(s[len(s) - int(n):] if int(n) < len(s) else s)} for s, n in RIGHT_EDGE]
    out = []
    for e in EDGE[name]:
        args = e if isinstance(e, tuple) else (e,)
        out.append({"args": [N(v) for v in args], "ok": True, "res": N(EVAL[name](args))})
    return out


ORDER = ["ACOS", "ASIN", "ATAN", "ATAN2", "COS", "DEGREES", "LOG", "MAX", "MIN", "RADIANS", "RIGHT", "SIN", "TAN", "TRUNC"]
assert sorted(F) == ORDER


def arity_cases(name):
    n = F[name]["nargs"]
    out = []
    if n == 0:
        out.append([])
    elif n == 1:
        out.append([])
        out.append([N(1.0), N(1.0)])
    else:
        out.append([N(1.0)] if name != "RIGHT" else [T("abc")])
        out.append([N(1.0), N(1.0), N(1.0)] if name != "RIGHT" else [T("abc"), N(1.0), N(1.0)])
        out.append([])
    return out


def type_cases(name):
    n = F[name]["nargs"]
    if name == "RIGHT":
        return [[N(1.0), N(1.0)], [T("abc"), T("1")], [T("abc"), N(NAN)]]
    if n == 0:
        return [[T("1")], [N(1.0), T("2")], [N(1.0), N(NAN)], [N(INF), N(1.0)], [N(1.0), N(-INF)]]
    if n == 1:
        return [[T("1")], [N(NAN)], [N(INF)], [N(-INF)]]
    return [[T("1"), N(1.0)], [N(1.0), T("1")], [N(NAN), N(1.0)], [N(1.0), N(INF)]]


def spell_cases(name):
    # the same call under three spellings of the name: a value case and the name in lower, mixed and upper case
    v = F[name]["values"][1 if len(F[name]["values"]) > 1 else 0]
    low = name.lower()
    mixed = name[0] + name[1:].lower()
    return [(low, v), (mixed, v), (name, v)]


# ------------------------------------------------------------------------------------------------ reference model (exact fractions)


def parse_real(t):
    if not t or len(t) > 20:
        return None
    if any(c not in "0123456789-+.eE" for c in t):
        return None
    try:
        v = float(t)
    except ValueError:
        return None
    if math.isinf(v) or math.isnan(v) or abs(v) > 1e9:
        return None
    return Fraction(t) if all(c in "0123456789-+." for c in t) else Fraction(v)


def parse_id(t):
    if not t or len(t) > 6 or any(c not in "0123456789" for c in t):
        return None
    return int(t)


def good_name(n):
    return 0 < len(n) <= 32 and all(c.isalnum() and c.isascii() or c in "_-" for c in n)


def fmt(v):
    f = float(v)
    if abs(f) < 5e-10:
        return "0"
    return "%.9g" % f


class Ref:
    def __init__(self):
        self.nodes = []
        self.context = []
        self.undo = []
        self.redo = []

    def snap(self):
        return [dict(n, m=list(n["m"]), pts=[list(p) for p in n["pts"]]) for n in self.nodes]

    def get(self, i):
        for n in self.nodes:
            if n["id"] == i:
                return n
        return None

    def children(self, i):
        return [n for n in self.nodes if n["parent"] == i]

    def dump(self):
        out = []
        for n in self.nodes:
            pts = "-" if not n["pts"] else ";".join(",".join(fmt(c) for c in p) for p in n["pts"])
            out.append("node %d %s %s parent=%d expanded=%d hidden=%d locked=%d glued=%d m=%s pts=%s" % (
                n["id"], n["kind"], n["name"], n["parent"], n["expanded"], n["hidden"], n["locked"], n["glued"], ",".join(fmt(c) for c in n["m"]), pts))
        out.append("context " + ("-" if not self.context else ",".join(str(c) for c in self.context)))
        return "\n".join(out) + "\n"

    def run(self, line):
        w = line.split()
        if not w:
            return False, "empty command"
        before = self.snap()
        ok, msg = self.dispatch(w)
        if ok and w[0] in ("add", "point", "linear", "place", "flip_group", "flip_component", "change_axes", "glue", "unglue", "toggle_hidden", "toggle_locked"):
            self.undo.append(before)
            self.redo = []
        return ok, msg

    def target(self, w, count):
        if len(w) != count:
            return None, (False, w[0] + ": wrong number of arguments")
        i = parse_id(w[1])
        if i is None:
            return None, (False, w[0] + ": bad id " + w[1])
        n = self.get(i)
        if n is None:
            return None, (False, w[0] + ": no node " + w[1])
        return n, None

    def dispatch(self, w):
        c = w[0]
        done = (True, c + ": done")
        if c == "add":
            if len(w) != 4:
                return False, "add: needs a kind, a name and a parent"
            if w[1] not in ("group", "component", "edge", "face"):
                return False, "add: unknown kind " + w[1]
            if not good_name(w[2]):
                return False, "add: bad name " + w[2]
            p = parse_id(w[3])
            if p is None:
                return False, "add: bad parent " + w[3]
            if p != 0:
                pn = self.get(p)
                if pn is None:
                    return False, "add: no node " + w[3]
                if pn["kind"] not in ("group", "component"):
                    return False, "add: parent " + w[3] + " cannot hold children"
            self.nodes.append({"id": (self.nodes[-1]["id"] + 1) if self.nodes else 1, "kind": w[1], "name": w[2], "parent": p, "expanded": 1, "hidden": 0,
                               "locked": 0, "glued": 0, "m": [Fraction(v) for v in (1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0)], "pts": []})
            return done
        if c in ("point", "linear", "place", "change_axes"):
            count = {"point": 5, "linear": 11, "place": 5, "change_axes": 5}[c]
            n, bad = self.target(w, count)
            if bad:
                return bad
            if n["kind"] not in ("group", "component"):
                return False, c + ": node " + w[1] + " is not a group or component"
            vals = []
            for t in w[2:]:
                v = parse_real(t)
                if v is None:
                    return False, c + ": bad number " + t
                vals.append(v)
            if c == "point":
                n["pts"].append(vals)
            elif c == "linear":
                n["m"][0:9] = vals
            elif c == "place":
                n["m"][9:12] = vals
            else:
                if n["locked"]:
                    return False, "change_axes: node " + w[1] + " is locked"
                a = n["m"][0:9]
                # inverse of the 3x3 matrix with columns a[0:3], a[3:6], a[6:9] by Gauss-Jordan elimination on fractions
                M = [[a[0], a[3], a[6], Fraction(1), Fraction(0), Fraction(0)], [a[1], a[4], a[7], Fraction(0), Fraction(1), Fraction(0)],
                     [a[2], a[5], a[8], Fraction(0), Fraction(0), Fraction(1)]]
                det = (a[0] * (a[4] * a[8] - a[7] * a[5]) - a[3] * (a[1] * a[8] - a[7] * a[2]) + a[6] * (a[1] * a[5] - a[4] * a[2]))
                if abs(det) < Fraction(1e-9):
                    return False, "change_axes: the axes of node " + w[1] + " are flat"
                for col in range(3):
                    piv = next(r for r in range(col, 3) if M[r][col] != 0)
                    M[col], M[piv] = M[piv], M[col]
                    pv = M[col][col]
                    M[col] = [x / pv for x in M[col]]
                    for r in range(3):
                        if r != col:
                            f = M[r][col]
                            M[r] = [x - f * y for x, y in zip(M[r], M[col])]
                inv = [row[3:] for row in M]
                d = [n["m"][9 + i] - vals[i] for i in range(3)]
                s = [sum(inv[i][j] * d[j] for j in range(3)) for i in range(3)]
                for p in n["pts"]:
                    for i in range(3):
                        p[i] = p[i] + s[i]
                n["m"][9:12] = vals
            return done
        if c in ("flip_group", "flip_component"):
            kind = c.split("_")[1]
            n, bad = self.target(w, 3)
            if bad:
                return bad
            if n["kind"] != kind:
                return False, c + ": node " + w[1] + " is not a " + kind
            axis = {"red": 0, "green": 1, "blue": 2}.get(w[2])
            if axis is None:
                return False, c + ": unknown axis " + w[2]
            if n["locked"]:
                return False, c + ": node " + w[1] + " is locked"
            for i in range(3):
                n["m"][3 * axis + i] = -n["m"][3 * axis + i]
            return done
        if c in ("glue", "unglue"):
            n, bad = self.target(w, 2)
            if bad:
                return bad
            if n["kind"] != "component":
                return False, c + ": node " + w[1] + " is not a component"
            want = c == "glue"
            if bool(n["glued"]) == want:
                return False, c + ": node " + w[1] + (" is already glued" if want else " is not glued")
            n["glued"] = 1 if want else 0
            return done
        if c in ("toggle_hidden", "toggle_locked"):
            n, bad = self.target(w, 2)
            if bad:
                return bad
            key = "hidden" if c == "toggle_hidden" else "locked"
            n[key] = 1 - n[key]
            return done
        if c == "edit_component":
            n, bad = self.target(w, 2)
            if bad:
                return bad
            if n["kind"] != "component":
                return False, c + ": node " + w[1] + " is not a component"
            if n["locked"]:
                return False, c + ": node " + w[1] + " is locked"
            if n["parent"] != (self.context[-1] if self.context else 0):
                return False, c + ": node " + w[1] + " is not directly inside the current edit context"
            self.context.append(n["id"])
            return done
        if c == "close":
            if len(w) != 1:
                return False, "close: takes no arguments"
            if not self.context:
                return False, "close: no group or component is open"
            self.context.pop()
            return done
        if c in ("collapse_all", "expand_all"):
            if len(w) != 1:
                return False, c + ": takes no arguments"
            for n in self.nodes:
                if self.children(n["id"]):
                    n["expanded"] = 1 if c == "expand_all" else 0
            return done
        if c == "rows":
            if len(w) != 1:
                return False, "rows: takes no arguments"
            out = []

            def walk(p, d):
                for n in self.children(p):
                    out.append("%d:%d" % (n["id"], d))
                    if n["expanded"]:
                        walk(n["id"], d + 1)
            walk(0, 0)
            return True, "rows: " + (",".join(out) if out else "-")
        if c == "filter":
            if len(w) != 2:
                return False, "filter: needs one search text"
            key = w[1].lower()
            keep = set()
            for n in self.nodes:
                if key in n["name"].lower():
                    i = n["id"]
                    while i != 0:
                        keep.add(i)
                        i = self.get(i)["parent"]
            out = []

            def walk2(p, d):
                for n in self.children(p):
                    if n["id"] in keep:
                        out.append("%d:%d" % (n["id"], d))
                        walk2(n["id"], d + 1)
            walk2(0, 0)
            return True, "filter: " + (",".join(out) if out else "-")
        if c in ("undo", "redo"):
            if len(w) != 1:
                return False, c + ": takes no arguments"
            src, dst = (self.undo, self.redo) if c == "undo" else (self.redo, self.undo)
            if not src:
                return False, c + (": nothing to undo" if c == "undo" else ": nothing to redo")
            dst.append(self.snap())
            self.nodes = src.pop()
            return done
        return False, "unknown command " + c


def load_text(text):
    """independent reading of the model text; None when any line is malformed"""
    nodes = []
    ctx = []
    for ln in text.split("\n"):
        w = ln.split()
        if not w:
            continue
        if w[0] == "context" and len(w) == 2:
            if w[1] != "-":
                for t in w[1].split(","):
                    i = parse_id(t)
                    if i is None:
                        return None
                    ctx.append(i)
            continue
        if w[0] != "node" or len(w) != 11:
            return None
        i = parse_id(w[1])
        if i is None:
            return None
        keys = ["parent=", "expanded=", "hidden=", "locked=", "glued="]
        vals = []
        for k, t in zip(keys, w[4:9]):
            if not t.startswith(k):
                return None
            vals.append(t[len(k):])
        par = parse_id(vals[0])
        if par is None or any(v not in ("0", "1") for v in vals[1:]):
            return None
        if not w[9].startswith("m=") or not w[10].startswith("pts="):
            return None
        m = [parse_real(t) for t in w[9][2:].split(",")]
        if len(m) != 12 or any(v is None for v in m):
            return None
        pts = []
        if w[10][4:] != "-":
            for q in w[10][4:].split(";"):
                c = [parse_real(t) for t in q.split(",")]
                if len(c) != 3 or any(v is None for v in c):
                    return None
                pts.append(c)
        if i == 0 or (nodes and i <= nodes[-1]["id"]):
            return None
        if par != 0 and par not in [q["id"] for q in nodes]:
            return None
        nodes.append({"id": i, "kind": w[2], "name": w[3], "parent": par, "expanded": int(vals[1]), "hidden": int(vals[2]), "locked": int(vals[3]),
                      "glued": int(vals[4]), "m": m, "pts": pts})
    r = Ref()
    r.nodes = nodes
    r.context = ctx
    return r


def script(cmds):
    """runs commands on a fresh reference model; returns the steps with every observable fact"""
    r = Ref()
    steps = []
    for line in cmds:
        ok, msg = r.run(line)
        steps.append({"cmd": line, "ok": ok, "msg": msg, "dump": r.dump(), "undo": len(r.undo), "redo": len(r.redo)})
    return steps


BASE = ["add group Wall 0", "add component Door 1", "add component Handle 2", "add edge Edge1 3", "add group Frame 0", "add component Window 5",
        "add face Pane 6"]
# a model whose edit targets sit directly inside each other: 1 Alpha (top level), 2 Beta and 4 Delta inside Alpha, 3 Gamma inside Beta, 5 Eps (top level),
# 6 an edge and 7 a group inside Gamma
CH = ["add component Alpha 0", "add component Beta 1", "add component Gamma 2", "add component Delta 1", "add component Eps 0", "add edge Rim 3", "add group Grp 3"]
G = ["add group Gr 0", "linear 1 1 2 3 4 5 6 7 8 10", "place 1 5 6 7", "point 1 1 1 1", "point 1 -2 0 4"]
C = ["add component Co 0", "linear 1 1 2 3 4 5 6 7 8 10", "place 1 5 6 7", "point 1 1 1 1", "point 1 -2 0 4"]


def flip_row(kind, axis):
    me = "flip_" + kind
    other = "flip_component" if kind == "group" else "flip_group"
    pre = G if kind == "group" else C
    other_pre = C if kind == "group" else G
    eff = [("flip_once", pre + ["%s 1 %s" % (me, axis)]),
           ("flip_twice_is_identity", pre + ["%s 1 %s" % (me, axis), "%s 1 %s" % (me, axis)]),
           ("flip_with_other_axes_kept", pre + ["%s 1 red" % me, "%s 1 green" % me, "%s 1 blue" % me, "%s 1 %s" % (me, axis)]),
           ("flip_inside_a_parent", ["add group Outer 0"] + ["add %s Inner 1" % kind] + ["linear 2 1 2 3 4 5 6 7 8 10", "place 2 5 6 7", "point 2 1 1 1", "%s 2 %s" % (me, axis)]),
           ("unlocked_again_works", pre + ["toggle_locked 1", "toggle_locked 1", "%s 1 %s" % (me, axis)])]
    ref = [("wrong_kind", other_pre + ["%s 1 %s" % (me, axis)]),
           ("unknown_axis", pre + ["%s 1 yellow" % me]),
           ("capital_axis_unknown", pre + ["%s 1 Red" % me]),
           ("missing_node", pre + ["%s 2 %s" % (me, axis)]),
           ("bad_id", pre + ["%s x %s" % (me, axis)]),
           ("too_few_words", pre + ["%s 1" % me]),
           ("too_many_words", pre + ["%s 1 %s red" % (me, axis)]),
           ("locked_node", pre + ["toggle_locked 1", "%s 1 %s" % (me, axis)]),
           ("edge_is_neither", ["add edge E 0", "%s 1 %s" % (me, axis)])]
    und = [("undo_redo", pre + ["%s 1 %s" % (me, axis), "undo", "redo", "undo", "undo", "redo"])]
    return eff, ref, und


def eff_dump_cases():
    pass


ROWS = []   # row specs for the outline model


def orow(rid, test, title, eff, ref, und, rest_extra=""):
    ROWS.append({"id": rid, "test": test, "title": title, "eff": eff, "ref": ref, "und": und, "rest_extra": rest_extra})


for kind, ids in (("group", ("0123", "0124", "0125")), ("component", ("0126", "0127", "0128"))):
    for (axis, color), rid in zip((("red", "x"), ("green", "y"), ("blue", "z")), ids):
        e, r_, u = flip_row(kind, axis)
        orow("D8-SKETCHUP-CENSUS-" + rid, "FamCensusNinetyTwoFlip%s%s" % (kind.capitalize(), axis.capitalize()),
             "flip_%s along %s" % (kind, axis), e, r_, u)

orow("D8-SKETCHUP-CENSUS-0132", "FamCensusNinetyTwoEditComponent", "edit_component",
     [("enter_one", BASE + ["edit_component 2"]),
      ("enter_two_levels", BASE + ["edit_component 2", "edit_component 3"]),
      ("enter_top_level_component_in_context_none", ["add component A 0", "add component B 0", "edit_component 2"]),
      ("enter_close_enter_other", ["add component A 0", "add component B 0", "edit_component 1", "close", "edit_component 2"]),
      ("entering_changes_no_model", BASE + ["edit_component 2", "rows"]),
      ("depth_two_enter_child_of_the_inner", CH + ["edit_component 1", "edit_component 2", "edit_component 3"]),
      ("depth_two_enter_other_child_of_the_outer_after_close", CH + ["edit_component 1", "edit_component 2", "close", "edit_component 4"]),
      ("depth_one_enter_either_child", CH + ["edit_component 1", "edit_component 4", "close", "edit_component 2"]),
      ("top_level_after_closing_all", CH + ["edit_component 1", "edit_component 2", "close", "close", "edit_component 5"])],
     [("not_a_component_group", BASE + ["edit_component 1"]),
      ("not_a_component_edge", BASE + ["edit_component 4"]),
      ("not_directly_inside_context", BASE + ["edit_component 3"]),
      ("sibling_of_open_context", ["add component A 0", "add component B 0", "edit_component 1", "edit_component 2"]),
      ("locked", BASE + ["toggle_locked 2", "edit_component 2"]),
      ("missing", BASE + ["edit_component 99"]),
      ("bad_id", BASE + ["edit_component z"]),
      ("no_argument", BASE + ["edit_component"]),
      ("two_arguments", BASE + ["edit_component 2 3"]),
      ("depth_two_refuse_child_of_the_outer", CH + ["edit_component 1", "edit_component 2", "edit_component 4"]),
      ("depth_two_refuse_top_level", CH + ["edit_component 1", "edit_component 2", "edit_component 5"]),
      ("depth_two_refuse_the_open_inner_again", CH + ["edit_component 1", "edit_component 2", "edit_component 2"]),
      ("depth_two_refuse_the_open_outer_again", CH + ["edit_component 1", "edit_component 2", "edit_component 1"]),
      ("depth_two_refuse_edge_and_group_of_the_inner", CH + ["edit_component 1", "edit_component 2", "edit_component 3", "edit_component 6"]),
      ("depth_two_locked_child_of_the_inner", CH + ["toggle_locked 3", "edit_component 1", "edit_component 2", "edit_component 3"]),
      ("depth_one_refuse_grandchild", CH + ["edit_component 1", "edit_component 3"])],
     [("not_recorded_so_undo_keeps_context", ["add component A 0", "add component B 0", "edit_component 1", "undo", "redo", "close", "undo"]),
      ("depth_two_context_kept_over_undo_and_redo", CH + ["edit_component 1", "edit_component 2", "undo", "redo", "close"])])

orow("D8-SKETCHUP-CENSUS-0029", "FamCensusNinetyTwoCloseContext", "close",
     [("close_the_only_level", CH + ["edit_component 1", "close"]),
      ("close_one_of_two_levels", CH + ["edit_component 1", "edit_component 2", "close"]),
      ("close_one_of_three_levels", CH + ["edit_component 1", "edit_component 2", "edit_component 3", "close"]),
      ("close_both_of_two_levels", CH + ["edit_component 1", "edit_component 2", "close", "close"]),
      ("close_three_levels_one_call_each", CH + ["edit_component 1", "edit_component 2", "edit_component 3", "close", "close", "close"]),
      ("close_then_enter_the_same_again", CH + ["edit_component 1", "edit_component 2", "close", "edit_component 2"]),
      ("close_inner_then_enter_the_sibling", CH + ["edit_component 1", "edit_component 2", "close", "edit_component 4"]),
      ("close_two_of_three_then_enter_a_sibling", CH + ["edit_component 1", "edit_component 2", "edit_component 3", "close", "close", "edit_component 4"]),
      ("close_one_of_three_then_enter_the_child_again", CH + ["edit_component 1", "edit_component 2", "edit_component 3", "close", "edit_component 3"]),
      ("close_all_then_enter_another_top_level", CH + ["edit_component 1", "close", "edit_component 5"]),
      ("close_keeps_the_undo_depth", CH + ["toggle_hidden 5", "edit_component 1", "edit_component 2", "close", "close"]),
      ("close_leaves_the_flags", CH + ["toggle_hidden 2", "toggle_locked 5", "collapse_all", "edit_component 1", "edit_component 2", "close", "close"])],
     [("nothing_open", CH + ["close"]),
      ("already_closed", CH + ["edit_component 1", "close", "close"]),
      ("all_levels_closed_then_one_more", CH + ["edit_component 1", "edit_component 2", "close", "close", "close"]),
      ("with_argument_one_level_open", CH + ["edit_component 1", "close 1"]),
      ("with_argument_two_levels_open", CH + ["edit_component 1", "edit_component 2", "close 1"]),
      ("with_two_arguments", CH + ["edit_component 1", "close 1 2"]),
      ("empty_model", ["close"])],
     [("close_is_not_a_model_change", CH + ["edit_component 1", "edit_component 2", "close", "undo", "redo"]),
      ("close_keeps_both_lists", CH + ["toggle_hidden 5", "undo", "edit_component 1", "close", "redo"])])

L0 = ["add component Co 0", "linear 1 2 0 0 0 -3 0 0 0 1", "place 1 10 20 30", "point 1 1 1 1", "point 1 4 0 -2"]
orow("D8-SKETCHUP-CENSUS-0133", "FamCensusNinetyTwoChangeAxes", "change_axes",
     [("shift_origin_scaled_and_mirrored_axes", L0 + ["change_axes 1 12 17 33"]),
      ("shift_to_same_place_changes_nothing", L0 + ["change_axes 1 10 20 30"]),
      ("shift_back_and_forth", L0 + ["change_axes 1 12 17 33", "change_axes 1 10 20 30"]),
      ("identity_axes", ["add group Gr 0", "place 1 1 2 3", "point 1 5 5 5", "change_axes 1 0 0 0"]),
      ("skew_axes", ["add component Co 0", "linear 1 1 1 0 0 1 1 1 0 1", "point 1 1 2 3", "change_axes 1 1 1 1"]),
      ("axes_at_the_limit", ["add component Co 0", "linear 1 1 0 0 0 1 0 0 0 1e-9", "change_axes 1 4 5 6"]),
      ("axes_at_the_limit_mirrored", ["add component Co 0", "linear 1 1 0 0 0 1 0 0 0 -1e-9", "change_axes 1 4 5 6"]),
      ("axes_above_the_limit", ["add component Co 0", "linear 1 1 0 0 0 1 0 0 0 1e-8", "change_axes 1 4 5 6"]),
      ("group_too", ["add group Gr 0", "linear 1 0 1 0 -1 0 0 0 0 2", "point 1 1 0 0", "change_axes 1 3 -3 0.5"])],
     [("flat_axes", ["add component Co 0", "linear 1 1 0 0 2 0 0 0 0 1", "point 1 1 1 1", "change_axes 1 4 5 6"]),
      ("axes_just_below_the_limit", ["add component Co 0", "linear 1 1 0 0 0 1 0 0 0 9e-10", "change_axes 1 4 5 6"]),
      ("axes_just_below_the_limit_mirrored", ["add component Co 0", "linear 1 1 0 0 0 1 0 0 0 -9e-10", "change_axes 1 4 5 6"]),
      ("not_an_instance", ["add edge E 0", "change_axes 1 0 0 0"]),
      ("locked", L0 + ["toggle_locked 1", "change_axes 1 12 17 33"]),
      ("bad_number", L0 + ["change_axes 1 12 abc 33"]),
      ("number_too_large", L0 + ["change_axes 1 12 2e9 33"]),
      ("missing_node", L0 + ["change_axes 2 1 2 3"]),
      ("too_few_numbers", L0 + ["change_axes 1 12 17"]),
      ("too_many_numbers", L0 + ["change_axes 1 12 17 33 4"])],
     [("undo_redo", L0 + ["change_axes 1 12 17 33", "undo", "redo", "undo", "undo", "redo"])])

glued = ["add component Door 0", "glue 1"]
orow("D8-SKETCHUP-CENSUS-0426", "FamCensusNinetyTwoUnglue", "unglue",
     [("glue_then_unglue", ["add component Door 0", "glue 1", "unglue 1"]),
      ("two_components_one_unglued", ["add component A 0", "add component B 0", "glue 1", "glue 2", "unglue 1"]),
      ("unglue_keeps_the_placement", ["add component A 0", "place 1 3 4 5", "glue 1", "unglue 1"]),
      ("glue_again_after_unglue", glued + ["unglue 1", "glue 1"])],
     [("not_glued", ["add component Door 0", "unglue 1"]),
      ("already_unglued", glued + ["unglue 1", "unglue 1"]),
      ("a_group_cannot_be_glued", ["add group G 0", "unglue 1"]),
      ("missing", glued + ["unglue 2"]),
      ("bad_id", glued + ["unglue q"]),
      ("no_argument", glued + ["unglue"]),
      ("extra_argument", glued + ["unglue 1 1"]),
      ("glue_twice", glued + ["glue 1"])],
     [("undo_redo", glued + ["unglue 1", "undo", "redo", "undo", "undo", "redo"])])

orow("D8-SKETCHUP-CENSUS-0421", "FamCensusNinetyTwoOutlinerCollapseAll", "collapse_all",
     [("collapse_whole_tree", BASE + ["rows", "collapse_all", "rows"]),
      ("collapse_twice", BASE + ["collapse_all", "collapse_all", "rows"]),
      ("leaves_keep_their_flag", BASE + ["collapse_all"]),
      ("new_child_under_collapsed_stays_hidden", BASE + ["collapse_all", "add component Hinge 3", "rows"]),
      ("empty_model", ["collapse_all", "rows"]),
      ("flat_model_all_leaves", ["add edge A 0", "add edge B 0", "collapse_all", "rows"])],
     [("with_argument", BASE + ["collapse_all 1"])],
     [("view_command_adds_no_undo_entry", BASE + ["collapse_all", "undo", "redo"])])

orow("D8-SKETCHUP-CENSUS-0422", "FamCensusNinetyTwoOutlinerExpandAll", "expand_all",
     [("expand_after_collapse", BASE + ["collapse_all", "expand_all", "rows"]),
      ("expand_twice", BASE + ["collapse_all", "expand_all", "expand_all", "rows"]),
      ("expand_when_already_open", BASE + ["expand_all", "rows"]),
      ("expand_opens_nested_levels", ["add group A 0", "add group B 1", "add group C 2", "add edge D 3", "collapse_all", "expand_all", "rows"]),
      ("empty_model", ["expand_all", "rows"])],
     [("with_argument", BASE + ["expand_all now"])],
     [("view_command_adds_no_undo_entry", BASE + ["collapse_all", "expand_all", "undo", "redo"])])

orow("D8-SKETCHUP-CENSUS-0420", "FamCensusNinetyTwoOutlinerFilter", "filter",
     [("matches_with_ancestors", BASE + ["filter Handle"]),
      ("case_insensitive", BASE + ["filter hANDle", "filter DOOR"]),
      ("substring_matches_several", BASE + ["filter a"]),
      ("no_match", BASE + ["filter zzz"]),
      ("ignores_fold", BASE + ["collapse_all", "filter pane"]),
      ("every_name_matches_empty_tree", ["filter x"]),
      ("sibling_branches_are_dropped", BASE + ["filter window"]),
      ("underscore_and_digit", ["add group Wall_2 0", "add edge Edge-3 1", "filter _2", "filter -3", "filter 3"]),
      ("while_one_component_is_open", CH + ["edit_component 1", "filter gamma", "filter Alpha", "filter zzz", "rows", "close"]),
      ("while_two_components_are_open", CH + ["edit_component 1", "edit_component 2", "filter rim", "filter delta", "filter BETA", "filter zzz", "close", "filter rim", "close"]),
      ("while_nodes_are_folded_and_hidden", CH + ["toggle_hidden 3", "toggle_hidden 6", "toggle_locked 5", "collapse_all", "filter rim", "filter gamma", "rows", "filter eps", "filter zzz"]),
      ("open_folded_hidden_and_locked_together", CH + ["toggle_hidden 2", "toggle_locked 3", "collapse_all", "edit_component 1", "edit_component 2", "filter grp", "filter a", "rows", "close", "close", "rows"]),
      ("between_unfold_and_fold", CH + ["collapse_all", "filter rim", "expand_all", "filter rim", "collapse_all", "filter beta", "rows"]),
      ("after_an_undo_the_redo_list_is_kept", CH + ["toggle_hidden 5", "undo", "filter eps", "filter zzz", "redo", "filter eps"])],
     [("no_text", BASE + ["filter"]),
      ("two_texts", BASE + ["filter a b"]),
      ("no_text_while_a_component_is_open", CH + ["edit_component 1", "filter"]),
      ("two_texts_while_two_components_are_open", CH + ["toggle_hidden 3", "collapse_all", "edit_component 1", "edit_component 2", "filter a b"])],
     [("view_command_adds_no_undo_entry", BASE + ["filter Door", "undo"]),
      ("filter_while_open_adds_no_undo_entry", CH + ["edit_component 1", "filter Beta", "undo", "redo"])])

orow("D8-SKETCHUP-CENSUS-0423", "FamCensusNinetyTwoOutlinerVisibility", "toggle_hidden",
     [("hide_one", BASE + ["toggle_hidden 2"]),
      ("hide_and_show", BASE + ["toggle_hidden 2", "toggle_hidden 2"]),
      ("hide_two_independently", BASE + ["toggle_hidden 2", "toggle_hidden 5"]),
      ("hidden_node_stays_in_rows", BASE + ["toggle_hidden 1", "rows"]),
      ("hidden_edge", BASE + ["toggle_hidden 4"])],
     [("missing", BASE + ["toggle_hidden 99"]),
      ("bad_id", BASE + ["toggle_hidden a"]),
      ("no_argument", BASE + ["toggle_hidden"]),
      ("two_arguments", BASE + ["toggle_hidden 1 2"])],
     [("undo_redo", BASE + ["toggle_hidden 2", "undo", "redo", "undo", "undo", "redo"])])

orow("D8-SKETCHUP-CENSUS-0424", "FamCensusNinetyTwoOutlinerLock", "toggle_locked",
     [("lock_one", BASE + ["toggle_locked 2"]),
      ("lock_and_unlock", BASE + ["toggle_locked 2", "toggle_locked 2"]),
      ("lock_two_independently", BASE + ["toggle_locked 2", "toggle_locked 5"]),
      ("locked_node_stays_in_rows", BASE + ["toggle_locked 1", "rows"]),
      ("lock_does_not_change_hidden", BASE + ["toggle_hidden 2", "toggle_locked 2"])],
     [("missing", BASE + ["toggle_locked 99"]),
      ("bad_id", BASE + ["toggle_locked a"]),
      ("no_argument", BASE + ["toggle_locked"]),
      ("two_arguments", BASE + ["toggle_locked 1 2"]),
      ("locked_blocks_flip", BASE + ["toggle_locked 1", "flip_group 1 red"]),
      ("locked_blocks_edit", BASE + ["toggle_locked 2", "edit_component 2"]),
      ("locked_blocks_change_axes", BASE + ["toggle_locked 1", "change_axes 1 1 1 1"])],
     [("undo_redo", BASE + ["toggle_locked 2", "undo", "redo", "undo", "undo", "redo"])])

ONE = ["add group Gr 0"]
LN = "n" * 32
LONGNAME = "n" * 33
COMMON_EFF = [
    ("name_of_32_characters_and_symbols", ["add group %s 0" % LN, "add group a_b-c9 0", "add edge Zz 1", "add face aA 2"]),
    ("filter_letter_boundaries", ["add group Zz 0", "add group aA 0", "add group mM 0", "filter z", "filter Z", "filter a", "filter A", "filter m", "filter M", "filter zZ"]),
    ("real_spellings", ONE + ["place 1 1e2 1E2 +5", "place 1 .5 5. -0.25", "point 1 00000000000000000001 -1000000000 1000000000"]),
    ("real_printing", ONE + ["point 1 5e-10 4e-10 -4e-10", "point 1 1e-8 -5e-10 0.000000001234", "point 1 123456789.123 -0.000001 987654321.5"]),
    ("id_with_leading_zero", ONE + ["toggle_hidden 01", "toggle_locked 001"]),
    ("general_axes_change", ["add component Co 0", "linear 1 2 1 3 1 4 2 3 1 5", "place 1 1 2 3", "point 1 1 0 0", "point 1 0 1 0", "point 1 0 0 1", "point 1 2 -1 3",
                             "change_axes 1 -4 7 2"]),
    ("general_axes_change_negative_entries", ["add group Gr 0", "linear 1 -2 1 3 1 -4 1 3 2 5", "place 1 -1 5 -3", "point 1 3 1 -2", "point 1 -1 -1 -1", "change_axes 1 0.5 -2 4"]),
    ("tree_with_folding", ["add group A 0", "add group B 1", "add edge C 2", "add group D 0", "collapse_all", "rows", "expand_all", "rows", "filter c"]),
]
BADNUM = ["1e400", "1-2", "1e", "--5", "1e10", "1000000001", "-1000000001", "000000000000000000001", "nan", "inf", "+", ".", "e5", "1.5.5", "abc", "1e+"]
COMMON_REF = [
    ("add_no_arguments", ["add group"]),
    ("add_too_many_arguments", ["add group A 0 1"]),
    ("add_unknown_kind", ["add wall A 0"]),
    ("add_name_of_33_characters", ["add group %s 0" % LONGNAME]),
    ("add_name_with_dot", ["add group a.b 0"]),
    ("add_name_with_non_ascii_letter", ["add group a\xc3\xa9 0"]),
    ("add_bad_parent_text", ["add group A x"]),
    ("add_parent_missing", ["add group A 5"]),
    ("add_parent_is_an_edge", ["add edge E 0", "add group G 1"]),
    ("add_parent_is_a_face", ["add face F 0", "add group G 1"]),
    ("point_missing_node", ONE + ["point 9 1 1 1"]),
    ("point_bad_id", ONE + ["point x 1 1 1"]),
    ("point_id_ends_in_slash", ONE + ["point 1/ 1 1 1"]),
    ("point_id_ends_in_colon", ONE + ["point 1: 1 1 1"]),
    ("point_id_of_seven_digits", ONE + ["point 1000000 1 1 1"]),
    ("point_id_of_six_digits_missing", ONE + ["point 999999 1 1 1"]),
    ("point_id_zero", ONE + ["point 0 1 1 1"]),
    ("point_id_negative", ONE + ["point -1 1 1 1"]),
    ("point_too_few_numbers", ONE + ["point 1 1 1"]),
    ("point_on_an_edge", ["add edge E 0", "point 1 7 8 9"]),
    ("linear_on_an_edge", ["add edge E 0", "linear 1 2 0 0 0 1 0 0 0 1"]),
    ("linear_too_few_numbers", ONE + ["linear 1 1 0 0 0 1 0 0 0"]),
    ("linear_too_many_numbers", ONE + ["linear 1 1 0 0 0 1 0 0 0 1 1"]),
    ("linear_last_number_bad", ONE + ["linear 1 1 0 0 0 1 0 0 0 q9"]),
    ("linear_first_number_bad", ONE + ["linear 1 q1 0 0 0 1 0 0 0 1"]),
    ("linear_middle_number_bad", ONE + ["linear 1 1 0 0 0 q5 0 0 0 1"]),
    ("point_first_number_bad", ONE + ["point 1 q1 2 3"]),
    ("point_second_number_bad", ONE + ["point 1 1 q2 3"]),
    ("point_third_number_bad", ONE + ["point 1 1 2 q3"]),
    ("place_first_number_bad", ONE + ["place 1 q1 2 3"]),
    ("place_third_number_bad", ONE + ["place 1 1 2 q3"]),
    ("change_axes_first_number_bad", ONE + ["change_axes 1 q1 2 3"]),
    ("change_axes_third_number_bad", ONE + ["change_axes 1 1 2 q3"]),
    ("linear_missing_node", ONE + ["linear 4 1 0 0 0 1 0 0 0 1"]),
    ("place_on_a_face", ["add face F 0", "place 1 7 8 9"]),
    ("place_bad_number", ONE + ["place 1 1 2 z"]),
    ("place_missing_node", ONE + ["place 3 1 2 3"]),
    ("unknown_command", ONE + ["frobnicate 1"]),
    ("empty_command", ONE + [""]),
    ("blank_command", ONE + ["   "]),
    ("rows_with_argument", ONE + ["rows 1"]),
    ("undo_on_a_new_model", ["undo"]),
    ("redo_on_a_new_model", ["redo"]),
    ("redo_after_new_change", ONE + ["toggle_hidden 1", "undo", "toggle_locked 1", "redo"]),
    ("undo_with_argument", ONE + ["toggle_hidden 1", "undo 1"]),
    ("redo_with_argument", ONE + ["toggle_hidden 1", "undo", "redo 1"]),
    ("filter_without_text", ONE + ["filter"]),
] + [("place_number_%s" % i, ONE + ["place 1 %s 0 0" % t]) for i, t in enumerate(BADNUM)]

GOOD_SRC = [BASE + ["edit_component 2", "edit_component 3", "toggle_hidden 2", "point 1 1 2 3", "point 1 -1 -2 -3", "collapse_all"],
            ["add component A 0", "add component B 0", "edit_component 2", "linear 2 1 2 3 4 5 6 7 8 10"], ["add group G 0"]]


def good_loads():
    out = []
    for cmds in GOOD_SRC:
        r = Ref()
        for c in cmds:
            r.run(c)
        d = r.dump()
        lines = d.rstrip("\n").split("\n")
        ctx = [l for l in lines if l.startswith("context")][0]
        nodes = [l for l in lines if not l.startswith("context")]
        variants = [d, ctx + "\n" + "\n".join(nodes) + "\n", "\n\n".join(nodes) + "\n\n" + ctx, "\n".join(nodes) + "\n" + ctx]
        for t in variants:
            ref = load_text(t)
            assert ref is not None and ref.dump() == d, t
            out.append((t, d))
    out.append(("", "context -\n"))
    return out


BAD_LOADS = ["node 1 group Wall parent=0", "garbage line here", "node x group Wall parent=0 expanded=1 hidden=0 locked=0 glued=0 m=1,0,0,0,1,0,0,0,1,0,0,0 pts=-\ncontext -\n",
             "node 1 group Wall parent=0 expanded=1 hidden=0 locked=0 glued=0 m=1,0,0 pts=-\ncontext -\n",
             "node 1 group Wall parent=0 expanded=1 hidden=0 locked=0 glued=0 m=1,0,0,0,1,0,0,0,1,0,0,q pts=-\ncontext -\n",
             "node 1 group Wall parent=0 expanded=1 hidden=0 locked=0 glued=0 m=1,0,0,0,1,0,0,0,1,0,0,0 pts=1,2\ncontext -\n",
             "node 1 group Wall parent=0 expanded=1 hidden=0 locked=0 glued=0 m=1,0,0,0,1,0,0,0,1,0,0,0 pts=-\ncontext a\n",
             "x", "foo -", "context 1 2", "context 1,x", "context 1,\n",
             "node 1 group Wall parent=x expanded=1 hidden=0 locked=0 glued=0 m=1,0,0,0,1,0,0,0,1,0,0,0 pts=-\n",
             "node 1 group Wall par=0 expanded=1 hidden=0 locked=0 glued=0 m=1,0,0,0,1,0,0,0,1,0,0,0 pts=-\n",
             "node 1 group Wall parent=0 expanded=2 hidden=0 locked=0 glued=0 m=1,0,0,0,1,0,0,0,1,0,0,0 pts=-\n",
             "node 1 group Wall parent=0 expanded=1 hidden=x locked=0 glued=0 m=1,0,0,0,1,0,0,0,1,0,0,0 pts=-\n",
             "node 1 group Wall parent=0 expanded=1 hidden=0 locked=-1 glued=0 m=1,0,0,0,1,0,0,0,1,0,0,0 pts=-\n",
             "node 1 group Wall parent=0 expanded=1 hidden=0 locked=0 glued=00 m=1,0,0,0,1,0,0,0,1,0,0,0 pts=-\n",
             "node 1 group Wall parent=0 expanded=1 hidden=0 locked=0 glued=0 m=1,0,0,0,1,0,0,0,1,0,0,0,1 pts=-\n",
             "node 1 group Wall parent=0 expanded=1 hidden=0 locked=0 glued=0 mm=1,0,0,0,1,0,0,0,1,0,0,0 pts=-\n",
             "node 1 group Wall parent=0 expanded=1 hidden=0 locked=0 glued=0 m=1,0,0,0,1,0,0,0,1,0,0,0 pt=-\n",
             "node 1 group Wall parent=0 expanded=1 hidden=0 locked=0 glued=0 m=1,0,0,0,1,0,0,0,1,0,0,0 pts=1,2,x\n",
             "node 1 group Wall parent=0 expanded=1 hidden=0 locked=0 glued=0 m=1,0,0,0,1,0,0,0,1,0,0,0 pts=1,2,3;4,5\n",
             "node 1 group Wall parent=0 expanded=1 hidden=0 locked=0 glued=0 m=1,0,0,0,1,0,0,0,1,0,0,0 pts=1,2,3;\n",
             "node 1 group Wall parent=0 expanded=1 hidden=0 locked=0 glued=0 m=1,0,0,0,1,0,0,0,1,0,0,0 pts=1,2,3,4\n",
             "node 1 group Wall parent=0 expanded=1 hidden=0 locked=0 glued=0 m=1,0,0,0,1,0,0,0,1,0,0,0 pts=-\nnode 2 group A parent=0 expanded=1 hidden=0 locked=0 glued=0 m=1,0,0,0,1,0,0,0,1,0,0,1e10 pts=-\n",
             "node 1 group Wall parent=0 expanded=1 hidden=0 locked=0 glued=0 m=1,0,0,0,1,0,0,0,1,0,0,0 pts=-\ncontext 1\nnode 2 bad\n",
             "node 1 group A1 parent=5 expanded=1 hidden=0 locked=0 glued=0 m=1,0,0,0,1,0,0,0,1,0,0,0 pts=-\n",
             "node 1 group A1 parent=1 expanded=1 hidden=0 locked=0 glued=0 m=1,0,0,0,1,0,0,0,1,0,0,0 pts=-\n",
             "node 1 group A1 parent=0 expanded=1 hidden=0 locked=0 glued=0 m=1,0,0,0,1,0,0,0,1,0,0,0 pts=-\nnode 2 group A2 parent=2 expanded=1 hidden=0 locked=0 glued=0 m=1,0,0,0,1,0,0,0,1,0,0,0 pts=-\n",
             "node 1 group A1 parent=2 expanded=1 hidden=0 locked=0 glued=0 m=1,0,0,0,1,0,0,0,1,0,0,0 pts=-\nnode 2 group A2 parent=0 expanded=1 hidden=0 locked=0 glued=0 m=1,0,0,0,1,0,0,0,1,0,0,0 pts=-\n",
             "node 1 group A1 parent=0 expanded=1 hidden=0 locked=0 glued=0 m=1,0,0,0,1,0,0,0,1,0,0,0 pts=-\nnode 1 group A1 parent=0 expanded=1 hidden=0 locked=0 glued=0 m=1,0,0,0,1,0,0,0,1,0,0,0 pts=-\n",
             "node 2 group A2 parent=0 expanded=1 hidden=0 locked=0 glued=0 m=1,0,0,0,1,0,0,0,1,0,0,0 pts=-\nnode 1 group A1 parent=0 expanded=1 hidden=0 locked=0 glued=0 m=1,0,0,0,1,0,0,0,1,0,0,0 pts=-\n",
             "node 0 group A0 parent=0 expanded=1 hidden=0 locked=0 glued=0 m=1,0,0,0,1,0,0,0,1,0,0,0 pts=-\n",
             "node 1 group A1 parent=0 expanded=1 hidden=0 locked=0 glued=0 m=1,0,0,0,1,0,0,0,1,0,0,0 pts=-\nnode 2 group A2 parent=3 expanded=1 hidden=0 locked=0 glued=0 m=1,0,0,0,1,0,0,0,1,0,0,0 pts=-\n",
             "node 1 group A1 parent=0 expanded=1 hidden=0 locked=0 glued=0 m=1,0,0,0,1,0,0,0,1,0,0,0 pts=-\nnode 2 group A2 parent=1 expanded=1 hidden=0 locked=0 glued=0 m=1,0,0,0,1,0,0,0,1,0,0,0 pts=-\nnode 3 group A3 parent=4 expanded=1 hidden=0 locked=0 glued=0 m=1,0,0,0,1,0,0,0,1,0,0,0 pts=-\n",
             "node 2 group A2 parent=0 expanded=1 hidden=0 locked=0 glued=0 m=1,0,0,0,1,0,0,0,1,0,0,0 pts=-\nnode 2 group A2 parent=0 expanded=1 hidden=0 locked=0 glued=0 m=1,0,0,0,1,0,0,0,1,0,0,0 pts=-\n"]
for _t in BAD_LOADS:
    assert load_text(_t) is None, _t

# ------------------------------------------------------------------------------------------------ rows file and statements
DC_ROW_NOTE = "formula function"


def cstr(s):
    out = ""
    for c in s.encode("latin-1"):
        if c == 92:
            out += "\\\\"
        elif c == 34:
            out += '\\"'
        elif c == 10:
            out += "\\n"
        elif 32 <= c < 127:
            out += chr(c)
        else:
            out += "\\%03o" % c
    return '"' + out + '"'


def carg(a):
    t, v = a
    if t == "t":
        return "{'t', 0.0, %s}" % cstr(v)
    if isinstance(v, float) and math.isnan(v):
        return "{'a', 0.0, \"\"}"
    if v == INF:
        return "{'i', 0.0, \"\"}"
    if v == -INF:
        return "{'m', 0.0, \"\"}"
    return "{'n', %s, \"\"}" % repr(float(v))


def cfcase(name, args, ok, res, msg=""):
    r = "{'-', 0.0, \"\"}"
    if ok:
        r = carg(res)
    return "{%s, {%s}, %s, %s, %s}" % (cstr(name), ", ".join(carg(a) for a in args), "true" if ok else "false", r, cstr(msg))


def arity_msg(name):
    n = F[name]["nargs"]
    return "%s: needs %s" % (name, "at least one argument" if n == 0 else ("1 argument" if n == 1 else "%d arguments" % n))


def gen_data():
    o = ["// GENERATED by tools/xo/family_harness/gen_censusninetytwo.py - do not edit; regenerate with the script.",
         "// Case tables of the census92 family, computed by the Python oracle (closed forms, math.*, and a separate exact-fraction model of the instance tree).",
         "#pragma once", "", '#include "../fam_censusninetytwo_types.h"', "", "namespace fam_censusninetytwo {", ""]
    o.append("inline const std::vector<const char*> k_names = {%s};" % ", ".join(cstr(n) for n in ORDER))
    o.append("")
    o.append("inline const std::vector<FormulaRow> k_formula_rows = {")
    for name in ORDER:
        f = F[name]
        vals = ",\n      ".join(cfcase(name, c["args"], True, c["res"]) for c in f["values"])
        ar = ",\n      ".join(cfcase(name, a, False, None, arity_msg(name)) for a in arity_cases(name))
        ty = ",\n      ".join(cfcase(name, a, False, None) for a in type_cases(name))
        dom = ",\n      ".join(cfcase(name, a, False, None) for a in f["domain"])
        sp = ",\n      ".join(cfcase(nm, c["args"], True, c["res"]) for nm, c in spell_cases(name))
        ed = ",\n      ".join(cfcase(name, c["args"], True, c["res"]) for c in edge_cases(name))
        o.append("    {%s, %s,\n     {%s},\n     {%s},\n     {%s},\n     {%s},\n     {%s},\n     {%s}}," % (cstr(f["row"]), cstr(name), vals, ar, ty, dom or "", sp, ed))
    o.append("};")
    o.append("")
    o.append("// pairs: a name that is not declared and the same name in upper case (the start of the refusal message)")
    o.append("inline const std::vector<const char*> k_unknown_names = {%s};" % ", ".join("%s, %s" % (cstr(n), cstr(n.upper())) for n in ["SINH", "SQRT", "", "SIN ", "AT", "zz", "az", "Mx", "sin(x)"]))
    o.append("")
    o.append("inline const std::vector<OutlineRow> k_outline_rows = {")

    def steps_c(steps):
        out, prev = [], ""
        for s_ in steps:
            # the model text is written only when it differs from the text after the step before ("" stands for "unchanged")
            d = s_["dump"] if s_["dump"] != prev else ""
            prev = s_["dump"]
            out.append("{%s, %s, %s, %s, %d, %d}" % (cstr(s_["cmd"]), "true" if s_["ok"] else "false", cstr(s_["msg"]), cstr(d), s_["undo"], s_["redo"]))
        return ",\n        ".join(out)

    for r in ROWS:
        parts = []
        for key in ("eff", "ref", "und"):
            sc = []
            for label, cmds in r[key]:
                sc.append("{%s, {\n        %s}}" % (cstr(label), steps_c(script(cmds))))
            parts.append("{" + ",\n       ".join(sc) + "}")
        o.append("    {%s,\n     %s,\n     %s,\n     %s}," % (cstr(r["id"]), parts[0], parts[1], parts[2]))
    o.append("};")
    o.append("")
    for nm, lst in (("k_common_eff", COMMON_EFF), ("k_common_ref", COMMON_REF)):
        o.append("inline const std::vector<OScript> %s = {" % nm)
        for label, cmds in lst:
            o.append("    {%s, {\n        %s}}," % (cstr(label), steps_c(script(cmds))))
        o.append("};")
        o.append("")
    o.append("inline const std::vector<GoodLoad> k_good_loads = {%s};" % ",\n    ".join("{%s, %s}" % (cstr(t), cstr(d)) for t, d in good_loads()))
    o.append("")
    o.append("inline const std::vector<const char*> k_bad_loads = {%s};" % ", ".join(cstr(b) for b in BAD_LOADS))
    o.append("")
    o.append("}  // namespace fam_censusninetytwo")
    return "\n".join(o) + "\n"


FORMULA_CLAUSES = [
    ("c1", "the function is declared in the formula language (listed with the other declared functions in name order, found in any letter case) and gives the value of its definition for each table case, angles in degrees, within one part in 1e12 of the independent value"),
    ("c2", "the same call written in lower, mixed and upper case gives the same value, and a name that is not declared (such as SINH or a name with a blank) is refused with a message that starts with the name"),
    ("c3", "a call with the wrong number of arguments is refused with a message that starts with the function name"),
    ("c4", "an argument of the wrong type (text where a number is wanted, a number where text is wanted) or a number that is not finite is refused with a message that starts with the function name"),
    ("c5", "every argument outside the domain of the function is refused with a message that starts with the function name, and the arguments at the largest and smallest sizes the function accepts give their values"),
]
OUTLINE_CLAUSES = [
    ("c1", "each effect script, run on a fresh model, gives for every step the declared reply and the exact model text (all nodes, flags, placements, local points and the edit context) of the independent reference model"),
    ("c2", "each refusal script ends in a refused command whose message starts with the command name, and the model text, the undo list and the redo list are exactly as before that command"),
    ("c3", "undo restores the model text of before the recorded command, redo applies it again, view commands add no undo entry, and a refused undo or redo changes nothing"),
    ("c4", "the model text written after each step of the effect scripts loads into a fresh model that writes the same text back, and holds the same edit context"),
    ("c5", "text that is not a model text (a missing field, a bad number, a bad id, a point with two numbers) is refused by load and leaves the model it was offered to unchanged"),
]

STATEMENTS = {}


def formula_statement(name, what):
    return ("Dino 8 provides the formula function %s of its parametric-component formula language (%s): the function is declared by name in any letter case, gives the "
            "closed-form value for every accepted argument list with angles in degrees, and refuses a wrong argument count, a wrong argument type, a non-finite number or "
            "an argument outside its domain with a message that starts with the function name." % (name, what))


OUTLINE_STATEMENTS = {
    "flip": "Dino 8 provides %s along the %s axis of a %s in its instance model (command flip_%s <id> %s): the %s vector of the node's placement is negated, the origin and the other two axes stay, the local points stay, so the geometry is mirrored in the plane of the other two axes; a node of the other kind, an unknown axis, a locked node and a wrong argument list are refused with a message that starts with the command name and change nothing; the change is one undo step and the model text round trips.",
    "0132": "Dino 8 provides Edit Component as the command edit_component <id> of its instance model: it enters a component that is directly inside the current edit context (a top-level component when none is open); a group, an edge, a locked node, a node deeper in the tree and a bad argument list are refused with a message that starts with the command name and change nothing; entering is a view change that adds no undo step and the edit context is part of the saved model text.",
    "0029": "Dino 8 provides Close Group/Component as the command close of its instance model: it leaves the innermost open edit context (the context list loses its last entry, one level per call, the outer levels stay open and can be left by further calls), is refused with a message that starts with the command name when nothing is open or an argument is given, adds no undo step and leaves the model nodes and the undo and redo lists unchanged.",
    "0133": "Dino 8 provides Change Axes as the command change_axes <id> <x> <y> <z> of its instance model: it moves the origin of a group or component to the given point and shifts every local point by the inverse of the node's axes applied to the old minus new origin, so the points keep their place in the parent space; flat axes, an edge or face, a locked node, a bad or oversized number and a wrong argument list are refused with a message that starts with the command name and change nothing; one undo step.",
    "0426": "Dino 8 provides Unglue as the command unglue <id> of its instance model: it clears the glued flag of a glued component and keeps its placement; a component that is not glued, a group, a missing node and a bad argument list are refused with a message that starts with the command name and change nothing; one undo step.",
    "0421": "Dino 8 provides Outliner Collapse All as the command collapse_all of its instance model: every node that has children is folded, leaves keep their flag, and the rows view then lists only the top-level nodes; an argument is refused with a message that starts with the command name; it is a view change with no undo step and the folds are part of the saved model text.",
    "0422": "Dino 8 provides Outliner Expand All as the command expand_all of its instance model: every node that has children is opened and the rows view lists the whole tree depth-first with its depths; an argument is refused with a message that starts with the command name; it is a view change with no undo step and the opened flags are part of the saved model text.",
    "0420": "Dino 8 provides the Outliner filter as the command filter <text> of its instance model: it lists, depth-first with their depths, the nodes whose name contains the text in any letter case together with all their ancestors, whether folded, hidden or locked, and \"-\" when nothing matches; a missing or a second text is refused with a message that starts with the command name; it changes nothing (not the nodes and their flags, not the open edit contexts, not the undo and redo lists) and adds no undo step, also while one or two components are open.",
    "0423": "Dino 8 provides the Outliner visibility icon as the command toggle_hidden <id> of its instance model: it flips the hidden flag of that node only, the node stays in the rows view; a missing node, a bad id and a wrong argument list are refused with a message that starts with the command name and change nothing; one undo step.",
    "0424": "Dino 8 provides the Outliner lock icon as the command toggle_locked <id> of its instance model: it flips the locked flag of that node only, the node stays in the rows view, and while locked the node is refused by flip, change_axes and edit_component; a missing node, a bad id and a wrong argument list are refused with a message that starts with the command name and change nothing; one undo step.",
}
REST_TEXT = {
    "flip": "the reference application's own definition of this flip (its context menu, the mirror of its internal geometry, and equality of the result with it), the live preview and the interactive axis choice, and flipping several nodes at once",
    "0132": "what entering a component does in the application (dimming, selection, the nested editing display) and its own panel and double-click entry",
    "0029": "the exit by clicking outside the edit area, the escape key, and what the application shows after leaving",
    "0133": "the interactive axes tool with its placement and orientation steps, rotating or scaling the axes (only the origin moves here) and the reference application's own result for the same change",
    "0426": "the glue plane choice, detaching from a particular face of the host geometry and the reference application's context menu entry",
    "0421": "the buttons and keyboard of the application's outliner and its own animation of the fold",
    "0422": "the buttons and keyboard of the application's outliner and its own animation of the unfold",
    "0420": "the application's search field, its live update while typing, highlight of the matched text and its handling of non-ASCII names and wildcard characters",
    "0423": "hiding the children of a hidden node, the effect on the drawing and the reference application's own eye icon behaviour",
    "0424": "locked state of children, the reference application's padlock icon, selection and its handling of locked groups in tools other than those named here",
}


def build_rows():
    rows = []
    sid = SPLIT0
    for name in ORDER:
        f = F[name]
        r = {"id": f["row"], "split_id": "D8-SKETCHUP-SPLITB-%04d" % sid, "test": "extra::" + f["test"], "program": "sketchup",
             "op": "the formula function %s (%s)" % (name, f["what"]),
             "statement": formula_statement(name, f["what"]),
             "corpus": "fam_censusninetytwo_tests.cpp: %s called with the oracle's value cases, spellings, wrong argument counts, wrong types and out-of-domain arguments" % name,
             "tolerance": {"class": "ABSOLUTE_AND_RELATIVE", "threshold": "1e-12 absolute plus 1e-12 relative on every numeric result (a 0.1 percent error in any term is caught); text results and refusal prefixes compared exactly"},
             "clauses": [{"id": c, "text": t} for c, t in FORMULA_CLAUSES],
             "rest": "equality of the function with the reference application's own function of that name (its angle unit, rounding and error behaviour), its use in an attribute formula text, and how formulas are entered in its panel"}
        rows.append(r)
        sid += 1
    for o in ROWS:
        idn = o["id"][-4:]
        if idn in ("0123", "0124", "0125", "0126", "0127", "0128"):
            kind = "group" if idn in ("0123", "0124", "0125") else "component"
            axis = {"0123": "red", "0124": "green", "0125": "blue", "0126": "red", "0127": "green", "0128": "blue"}[idn]
            vec = {"red": "x", "green": "y", "blue": "z"}[axis]
            st = OUTLINE_STATEMENTS["flip"] % ("Flip Along %s's %s" % (kind.capitalize(), axis.capitalize()), axis, kind, kind, axis, vec)
            rest = REST_TEXT["flip"]
        else:
            st = OUTLINE_STATEMENTS[idn]
            rest = REST_TEXT[idn]
        r = {"id": o["id"], "split_id": "D8-SKETCHUP-SPLITB-%04d" % sid, "test": "extra::" + o["test"], "program": "sketchup",
             "op": "the instance-model command %s" % o["title"], "statement": st,
             "corpus": "fam_censusninetytwo_tests.cpp: %s run in effect, refusal and undo scripts on a model whose expected text comes from the oracle's exact-fraction reference model" % o["title"],
             "tolerance": {"class": "EXACT", "threshold": "replies and the whole model text compared byte for byte; reals are printed with nine significant digits and values below 5e-10 as 0"},
             "clauses": [{"id": c, "text": t} for c, t in OUTLINE_CLAUSES], "rest": rest}
        rows.append(r)
        sid += 1
    for r in rows:
        r["notes"] = ("P2 census92 2026-12-31: test %s in dino8-kernel/tests/extra/fam_censusninetytwo_tests.cpp, tables from tools/xo/family_harness/gen_censusninetytwo.py (oracle: %s); clauses %s all asserted; narrowed to %s, remainder in open row %s"
                      % (r["test"], "closed forms and math.* for the formula functions" if "formula function" in r["op"] else "a separate exact-fraction Python model of the instance tree",
                         ", ".join(c["id"] for c in r["clauses"]), r["op"], r["split_id"]))
    return rows


def gen_tests(rows):
    o = ["// GENERATED by tools/xo/family_harness/gen_censusninetytwo.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_censusninetytwo_data.h through fam_censusninetytwo_support.h.",
         '#include "data/fam_censusninetytwo_data.h"', '#include "fam_censusninetytwo_support.h"', '#include "test_registry.h"', ""]
    for r in rows:
        name = r["test"].split("::")[1]
        o.append("D8_EXTRA_TEST(%s) {" % name)
        if "formula function" in r["op"]:
            calls = ["CheckValues", "CheckSpelling", "CheckArity", "CheckTypes", "CheckDomain"]
            for (cid, _), call in zip(FORMULA_CLAUSES, calls):
                o.append("  // clause: %s %s" % (r["id"], cid))
                o.append('  fam_censusninetytwo::%s("%s");' % (call, r["id"]))
        else:
            calls = ["CheckEffects", "CheckRefusals", "CheckUndo", "CheckSaveReload", "CheckBadLoads"]
            for (cid, _), call in zip(OUTLINE_CLAUSES, calls):
                o.append("  // clause: %s %s" % (r["id"], cid))
                o.append('  fam_censusninetytwo::%s("%s");' % (call, r["id"]))
        o.append("}")
        o.append("")
    return "\n".join(o)


def main():
    rows = build_rows()
    outs = {
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censusninetytwo_data.h"): gen_data(),
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censusninetytwo_tests.cpp"): gen_tests(rows),
        os.path.join(ROOT, "tools", "xo", "family_harness", "censusninetytwo_rows.json"): json.dumps(rows, indent=1) + "\n",
    }
    bad = 0
    for path, text in outs.items():
        if "--check" in sys.argv:
            if not os.path.exists(path) or open(path, encoding="utf-8").read() != text:
                print("DIFFERS", path)
                bad += 1
        else:
            os.makedirs(os.path.dirname(path), exist_ok=True)
            open(path, "w", encoding="utf-8", newline="\n").write(text)
    print("rows %d, formula %d, outline %d" % (len(rows), len(F), len(ROWS)))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
