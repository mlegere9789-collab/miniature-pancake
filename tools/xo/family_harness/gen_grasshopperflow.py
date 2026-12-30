#!/usr/bin/env python3
"""Generator of the grasshopperflow family (wave 29, lane ghflow): oracle tables, registered tests and Register edit data of 29 Grasshopper
component rows (Maths operators, trig and utility nodes, Sets list nodes, Vector Amplitude) modelled by the real Dino Flow graph engine.

Expected values come from this script only: Python's math module and integer arithmetic for the stated definitions (truncating division, roots,
trigonometry, angle conversion, truth tables), hand-written list models for the list nodes, and a second implementation of the longest-list
data-matching model written here. Nothing is read back from the C++ under test.

    python3 tools/xo/family_harness/gen_grasshopperflow.py

writes dino8-kernel/tests/extra/data/fam_grasshopperflow_data.h, dino8-kernel/tests/extra/fam_grasshopperflow_tests.cpp and
tools/xo/family_harness/grasshopperflow_rows.json. Python 3.9, standard library only."""
import json
import math
import os

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
INF, PI, NAN = float("inf"), math.pi, float("nan")
CASES = {}   # row key -> list of case dicts
ROWS = {}


# ------------------------------------------------------------------------------------------------ datum constructors (kind, x, y, z, text)
def N(x): return ("n", float(x), 0.0, 0.0, "")
def I(x): return ("i", float(x), 0.0, 0.0, "")
def B(x): return ("b", 1.0 if x else 0.0, 0.0, 0.0, "")
def T(s): return ("t", 0.0, 0.0, 0.0, s)
def P(x, y, z): return ("p", float(x), float(y), float(z), "")
def V(x, y, z): return ("v", float(x), float(y), float(z), "")
def L(items, path=(0,)): return [(tuple(path), list(items))]   # a tree with one branch


def case(key, label, group, node, ins, outs=None, tol=1e-12, refuse=False):
    CASES.setdefault(key, []).append(dict(label=label, group=group, node=node, tol=tol, refuse=refuse, ins=ins, outs=outs or {}))


def is_nan(x): return x != x


# ------------------------------------------------------------------------------------------------ longest-list matching model (second implementation)
def match_eval(fn, trees, nout):
    """Evaluates fn(args) -> tuple of nout output items, once per matched item, as the data-matching model of item inputs says: the branch paths are
    those of the inputs (an input holding one single value is broadcast and adds no path when another input has several branches); on each path
    the number of evaluations is the longest branch there (at least 1) and a shorter branch repeats its last item; an input without that path
    contributes its items flattened. Returns, for each output port, a list of (path, items) in order of first appearance of the path."""
    def filled(t): return [(p, it) for p, it in t if it]
    fb = [filled(t) for t in trees]
    most = max(len(b) for b in fb)
    paths = []
    for b in fb:
        if len(b) == 1 and len(b[0][1]) == 1 and most > 1:
            continue
        for p, _ in b:
            if p not in paths:
                paths.append(p)
    if not paths:
        paths = [(0,)]
    outs = [[] for _ in range(nout)]
    for path in paths:
        srcs = []
        for b in fb:
            hit = [it for p, it in b if p == path]
            srcs.append(hit[0] if hit else [x for _, it in b for x in it])
        longest = max([1] + [len(s) for s, b in zip(srcs, fb) if any(p == path for p, _ in b)])
        for k in range(longest):
            args = [s[min(k, len(s) - 1)] if s else None for s in srcs]
            res = fn(*args)
            for o in range(nout):
                outs[o].append((path, res[o]))
    out = []
    for o in range(nout):
        acc = []
        for path, v in outs[o]:
            for i, (p, items) in enumerate(acc):
                if p == path:
                    items.append(v)
                    break
            else:
                acc.append((path, [v]))
        out.append(acc)
    return out


def unary_rows(key, node, fn, vals, group=1, label=None, tol=1e-12, out_kind="n", in_kind="n"):
    xs = [N(v) if in_kind == "n" else I(v) for v in vals]
    ys = [(out_kind, fn(v), 0.0, 0.0, "") for v in vals]
    case(key, label or ("%s of %d values" % (node, len(vals))), group, node, {0: L(xs)}, {0: L(ys)}, tol)
    if node not in ("Golden Ratio",) and in_kind == "n":
        default_case(key, node, fn, 0.0, 2, tol)


def unary_tree_case(key, node, fn, vals_a, vals_b, group=3, tol=1e-12):
    ins = {0: [((0, 0), [N(v) for v in vals_a]), ((0, 1), [N(v) for v in vals_b])]}
    outs = {0: [((0, 0), [N(fn(v)) for v in vals_a]), ((0, 1), [N(fn(v)) for v in vals_b])]}
    case(key, "%s keeps the branch structure of a two-branch tree" % node, group, node, ins, outs, tol)


def default_case(key, node, fn, dflt=0.0, group=2, tol=1e-12, out_kind="n"):
    case(key, "%s with nothing wired uses the default input %r" % (node, dflt), group, node, {}, {0: L([(out_kind, fn(dflt), 0.0, 0.0, "")])}, tol)


def refuse(key, label, node, ins, group=2):
    case(key, label, group, node, ins, {}, refuse=True)


def cbrt(x):
    if x == 0:
        return 0.0
    r = math.copysign(abs(x) ** (1.0 / 3.0), x)
    for _ in range(3):
        r -= (r * r * r - x) / (3.0 * r * r)
    return r


def tdiv(a, b):
    q = abs(a) // abs(b)
    return -q if (a < 0) != (b < 0) else q


MESSAGES = {}


def row(key, rid, name, nodes, statement, rest, clauses, **kw):
    ROWS[key] = dict(id=rid, name=name, nodes=nodes, statement=statement, rest=rest, clauses=clauses, **kw)


# ================================================================================================ Maths operators
def gen_absolute():
    k = "M0014"
    unary_rows(k, "Absolute", abs, [-3.5, 0.0, 2.25, -7.0, 1e10, -1e-9, -123456.789, 0.5], label="numbers of both signs")
    case(k, "whole numbers fed in give numbers out", 1, "Absolute", {0: L([I(-4), I(9), N(-4)])}, {0: L([N(4), N(9), N(4)])})
    case(k, "infinities", 2, "Absolute", {0: L([N(-INF), N(INF)])}, {0: L([N(INF), N(INF)])})
    case(k, "the smallest steps around zero keep their size", 2, "Absolute", {0: L([N(-5e-324), N(5e-324), N(-1e-300)])}, {0: L([N(5e-324), N(5e-324), N(1e-300)])}, tol=0.0)
    unary_tree_case(k, "Absolute", abs, [-1.0, 2.0, -3.0], [-4.0])
    row(k, "D8-GH-MATHS-0014", "Absolute", ("Absolute",),
        "Absolute (Maths > Operators), modelled by the Dino Flow Absolute component: each number of its Value input gives its absolute value as a number, item by item (a whole number fed in comes out as a number, infinities stay infinite, a list gives a list and a tree keeps its branch paths).",
        "equality with the reference application's Absolute component for the same inputs, the behaviour on values that are not numbers, and the component's appearance, nickname and palette position",
        {1: "the value cases of the table give the absolute value of every input, number by number", 2: "the edge cases of the table (infinities, the smallest representable steps around zero) give the stated results, and with nothing wired the default input 0 gives 0",
         3: "a two-branch tree keeps its branch structure and each item is converted separately"})


def gen_intdiv():
    for key, rid, nodes, nm in (("M0015", "D8-GH-MATHS-0015", ("Integer Division", "Modulus"), "Integer Division, Modulus"), ("M0115", "D8-GH-MATHS-0115", ("Modulus",), "Modulus")):
        pairs = [(7, 2), (-7, 2), (7, -2), (-7, -2), (6, 3), (0, 5), (1, 7), (-1, 7), (1000000007, 13), (-1000000007, 13), (5, 1), (-5, -1), (2147483647, 2), (9, 10)]
        for node in nodes:
            fn = (lambda a, b: tdiv(a, b)) if node == "Integer Division" else (lambda a, b: a - tdiv(a, b) * b)
            case(key, "%s of %d integer pairs (truncation toward zero, remainder takes the sign of A)" % (node, len(pairs)), 1, node,
                 {0: L([I(a) for a, _ in pairs]), 1: L([I(b) for _, b in pairs])}, {0: L([I(fn(a, b)) for a, b in pairs])})
            refuse(key, "%s by zero is refused" % node, node, {0: L([I(7)]), 1: L([I(0)])})
            refuse(key, "%s of zero by zero is refused" % node, node, {0: L([I(0)]), 1: L([I(0)])})
            for A, Bv, lab in (([7, -7, 9], [2], "a shorter B repeats its last item"), ([10], [3, 4, -3], "a shorter A repeats its last item")):
                res = match_eval(lambda a, b: (I(fn(int(a[1]), int(b[1]))),), [L([I(x) for x in A]), L([I(x) for x in Bv])], 1)
                case(key, "%s: %s" % (node, lab), 3, node, {0: L([I(x) for x in A]), 1: L([I(x) for x in Bv])}, {0: res[0]})
        for node in nodes:
            fn = (lambda a, b: tdiv(a, b)) if node == "Integer Division" else (lambda a, b: a - tdiv(a, b) * b)
            bb = -1 if node == "Integer Division" else 3
            case(key, "%s with A unwired takes A = 0" % node, 2, node, {1: L([I(bb)])}, {0: L([I(fn(0, bb))])})
            case(key, "%s with B unwired takes B = 1" % node, 2, node, {0: L([I(7)])}, {0: L([I(fn(7, 1))])})
        if key == "M0015":
            row(key, rid, nm, nodes,
                "Integer Division, Modulus (Maths > Operators), modelled by the Dino Flow Integer Division and Modulus components: for whole numbers A and B the quotient is A divided by B truncated toward zero and the remainder is A minus quotient times B (so it takes the sign of A, -7 mod 2 = -1), both as whole numbers; a divisor of 0 is flagged and gives no output; an unwired A is 0 and an unwired B is 1; lists are matched item by item with a shorter list repeating its last item.",
                "equality with the reference application's Integer Division and Modulus components, the behaviour on inputs that are not whole numbers, and the palette position and nickname",
                {1: "the value cases of the table give the truncated quotient and the remainder with the sign of A, for every sign combination", 2: "a divisor of 0 is refused with an error and no output (both components), and an unwired A is 0 and an unwired B is 1",
                 3: "lists of different lengths are matched item by item and the shorter list repeats its last item"})
        else:
            row(key, rid, nm, nodes,
                "Modulus (Maths > Operators), modelled by the Dino Flow Modulus component: for whole numbers A and B the result is A minus B times the quotient truncated toward zero, as a whole number, so it takes the sign of A (-7 mod 2 = -1, 7 mod -2 = 1); B = 0 is flagged and gives no output; an unwired A is 0 and an unwired B is 1; lists are matched item by item with a shorter list repeating its last item.",
                "equality with the reference application's Modulus component, the behaviour on inputs that are not whole numbers, and the palette position and nickname",
                {1: "the value cases of the table give the remainder with the sign of A, for every sign combination", 2: "a divisor of 0 is refused with an error and no output, and an unwired A is 0 and an unwired B is 1",
                 3: "lists of different lengths are matched item by item and the shorter list repeats its last item"})


def gen_roots():
    sq = [0.0, 1.0, 2.0, 4.0, 2.25, 1e-6, 1e10, 144.0, 0.5]
    cb = [-27.0, -8.0, 0.0, 1.0, 2.0, 27.0, 0.001, -0.125, 1e9, -3.0]
    for key, rid, nodes, nm in (("M0019", "D8-GH-MATHS-0019", ("Square Root", "Cube Root"), "Square Root, Cube Root"), ("M0116", "D8-GH-MATHS-0116", ("Cube Root",), "Cube Root")):
        for node in nodes:
            if node == "Square Root":
                unary_rows(key, node, math.sqrt, sq, label="Square Root of non-negative numbers")
                refuse(key, "the square root of -1 is refused", node, {0: L([N(-1)])})
                refuse(key, "the square root of a tiny negative number is refused", node, {0: L([N(-1e-300)])})
                case(key, "the square root of -0 is 0 and is not refused", 2, node, {0: L([N(-0.0)])}, {0: L([N(0.0)])})
                unary_tree_case(key, node, math.sqrt, [4.0, 9.0], [16.0, 0.25])
            else:
                unary_rows(key, node, cbrt, cb, label="Cube Root of numbers of both signs")
                case(key, "exact cubes give exact roots", 1, node, {0: L([N(125), N(-343), N(1000)])}, {0: L([N(5), N(-7), N(10)])}, tol=1e-13)
                unary_tree_case(key, node, cbrt, [8.0, -8.0], [1.0])
        if key == "M0019":
            row(key, rid, nm, nodes,
                "Square Root, Cube Root (Maths > Operators), modelled by the Dino Flow Square Root and Cube Root components: the square root of a number x >= 0 is the non-negative y with y*y = x, a negative input is flagged and gives no output; the cube root is the real y with y*y*y = x for any sign of x; lists give lists and trees keep their branch paths.",
                "equality with the reference application's root components, complex roots of negative numbers and the palette position and nickname",
                {1: "the value cases of the table give the stated roots", 2: "a negative input to the square root is refused with an error and no output (a negative zero is not refused), and with nothing wired the default input 0 gives 0 from both roots",
                 3: "a two-branch tree keeps its branch structure through both roots"})
        else:
            row(key, rid, nm, nodes,
                "Cube Root (Maths > Polynomials), modelled by the Dino Flow Cube Root component: the real number y with y*y*y = x for any sign of x (-27 gives -3), item by item; lists give lists and trees keep their branch paths.",
                "equality with the reference application's Cube Root component and the palette position and nickname",
                {1: "the value cases of the table give the real cube root of every input, negative inputs included", 2: "with nothing wired the default input 0 gives 0", 3: "a two-branch tree keeps its branch structure"})
    # the two cube-root rows have no group 2 cases of their own: Cube Root has no refusal


def gen_truncate():
    k = "M0117"
    unary_rows(k, "Truncate", lambda x: float(math.trunc(x)), [2.5, -2.5, 1.2, -1.2, 7.9999, -0.4, 3.0, 0.0, 0.9999999999, -1e15 - 0.5, 123456789.987], label="values with a fractional part")
    case(k, "an infinity stays infinite", 2, "Truncate", {0: L([N(INF), N(-INF)])}, {0: L([N(INF), N(-INF)])})
    unary_tree_case(k, "Truncate", lambda x: float(math.trunc(x)), [1.5, -1.5], [2.9])
    row(k, "D8-GH-MATHS-0117", "Truncate", ("Truncate",),
        "Truncate (Maths > Util), modelled by the Dino Flow Truncate component: each number gives its integer part, the fractional part dropped toward zero (2.5 gives 2, -2.5 gives -2, -0.4 gives 0), as a number; infinities stay; lists give lists and trees keep their branch paths.",
        "equality with the reference application's Truncate component, the neighbouring rounding components, and the palette position and nickname",
        {1: "the value cases of the table give the integer part of every input, toward zero", 2: "infinities are returned unchanged, and with nothing wired the default input 0 gives 0", 3: "a two-branch tree keeps its branch structure"})


GATES = {"Gate And": lambda a, b: a and b, "Gate Or": lambda a, b: a or b, "Gate Xor": lambda a, b: a != b, "Gate Nand": lambda a, b: not (a and b),
         "Gate Nor": lambda a, b: not (a or b), "Gate Xnor": lambda a, b: a == b}


def gen_gates():
    def gate_cases(key, node):
        if node == "Gate Not":
            vals = [False, True, True, False, False]
            case(key, "Not of five booleans", 1, node, {0: L([B(v) for v in vals])}, {0: L([B(not v) for v in vals])})
            case(key, "Not of a single value", 2, node, {0: L([B(True)])}, {0: L([B(False)])})
            case(key, "Not with nothing wired: A defaults to false", 2, node, {}, {0: L([B(True)])})
            return
        f = GATES[node]
        case(key, "%s with nothing wired: both inputs default to false" % node, 2, node, {}, {0: L([B(f(False, False))])})
        case(key, "%s with only A wired true: B defaults to false" % node, 2, node, {0: L([B(True)])}, {0: L([B(f(True, False))])})
        case(key, "%s with only B wired true: A defaults to false" % node, 2, node, {1: L([B(True)])}, {0: L([B(f(False, True))])})
        A = [False, False, True, True]
        Bv = [False, True, False, True]
        case(key, "%s truth table" % node, 1, node, {0: L([B(x) for x in A]), 1: L([B(x) for x in Bv])}, {0: L([B(f(a, b)) for a, b in zip(A, Bv)])})
        A2, B2 = [True, True, False, False, True], [True]
        res = match_eval(lambda a, b: (B(f(a[1] != 0, b[1] != 0)),), [L([B(x) for x in A2]), L([B(x) for x in B2])], 1)
        case(key, "%s: a shorter B repeats its last item" % node, 2, node, {0: L([B(x) for x in A2]), 1: L([B(x) for x in B2])}, {0: res[0]})
        A3, B3 = [False], [True, False, True]
        res = match_eval(lambda a, b: (B(f(a[1] != 0, b[1] != 0)),), [L([B(x) for x in A3]), L([B(x) for x in B3])], 1)
        case(key, "%s: a shorter A repeats its last item" % node, 2, node, {0: L([B(x) for x in A3]), 1: L([B(x) for x in B3])}, {0: res[0]})
    ALL = ["Gate And", "Gate Or", "Gate Xor", "Gate Nand", "Gate Nor", "Gate Xnor", "Gate Not"]
    for node in ALL:
        gate_cases("M0028", node)
    row("M0028", "D8-GH-MATHS-0028", "Gate And, Gate Or, Gate Not, Gate Xor, Gate Nand, Gate Nor, Gate Xnor", tuple(ALL),
        "Gate And, Gate Or, Gate Not, Gate Xor, Gate Nand, Gate Nor, Gate Xnor (Maths > Operators), modelled by the seven Dino Flow gate components: on booleans A and B they give A and B, A or B, not A, A xor B, not (A and B), not (A or B) and A equals B, as booleans, item by item, a shorter list repeating its last item and an unwired input counting as false.",
        "equality with the reference application's gate components, the behaviour on inputs that are not booleans, and the palette position and nickname",
        {1: "the truth table of each of the seven gates over all combinations of A and B (Gate Not over both values of A)", 2: "lists of different lengths are matched item by item with the shorter list repeating its last item, and an unwired input is false"})
    for key, rid, node in (("M0123", "D8-GH-MATHS-0123", "Gate Or"), ("M0124", "D8-GH-MATHS-0124", "Gate Not"), ("M0125", "D8-GH-MATHS-0125", "Gate Xor"),
                           ("M0126", "D8-GH-MATHS-0126", "Gate Nand"), ("M0127", "D8-GH-MATHS-0127", "Gate Nor"), ("M0128", "D8-GH-MATHS-0128", "Gate Xnor")):
        gate_cases(key, node)
        word = {"Gate Or": "A or B", "Gate Not": "not A", "Gate Xor": "A xor B (exactly one of A and B)", "Gate Nand": "not (A and B)", "Gate Nor": "not (A or B)", "Gate Xnor": "A equals B"}[node]
        extra = "" if node == "Gate Not" else ", a shorter list repeating its last item"
        cl = {1: "the truth table over all combinations of its inputs gives the stated function"}
        cl[2] = "a single value works and an unwired A is false" if node == "Gate Not" else "lists of different lengths are matched item by item with the shorter list repeating its last item, and an unwired input is false"
        row(key, rid, node, (node,),
            "%s (Maths > Operators), modelled by the Dino Flow %s component: on booleans it gives %s, as a boolean, item by item%s, an unwired input counting as false." % (node, node, word, extra),
            "equality with the reference application's %s component, the behaviour on inputs that are not booleans, and the palette position and nickname" % node, cl)


def trig_rows(key, rid, nodes, nm, fns, vals_by_node, statement, rest, refusal=None):
    for node in nodes:
        fn = fns[node]
        unary_rows(key, node, fn, vals_by_node[node], label="%s of %d values" % (node, len(vals_by_node[node])))
        unary_tree_case(key, node, fn, vals_by_node[node][:2], vals_by_node[node][2:3], group=3)
    cl = {1: "the value cases of the table give the stated function of every input, for angles of both signs and beyond a full turn", 3: "a two-branch tree keeps its branch structure"}
    cl[2] = refusal or "with nothing wired the default input 0 is used and gives the stated result"
    return cl


def gen_trig():
    angles = [0.0, PI / 6, PI / 4, PI / 3, PI / 2, PI, -PI / 4, 1.0, 10.0, 100.0, -2.5, 2 * PI]
    tan_angles = [0.0, PI / 6, PI / 4, PI / 3, PI, -PI / 4, 1.0, 10.0, 100.0, -2.5, 2 * PI]
    fns = {"Sine": math.sin, "Cosine": math.cos, "Tangent": math.tan}
    vb = {"Sine": angles, "Cosine": angles, "Tangent": tan_angles}
    # known values written next to the library values: sin(pi/6) = 1/2, cos(pi/3) = 1/2, tan(pi/4) = 1
    for key, rid, nodes, nm in (("M0030", "D8-GH-MATHS-0030", ("Sine", "Cosine", "Tangent"), "Sine, Cosine, Tangent"), ("M0130", "D8-GH-MATHS-0130", ("Cosine",), "Cosine"), ("M0131", "D8-GH-MATHS-0131", ("Tangent",), "Tangent")):
        cl = trig_rows(key, rid, nodes, nm, fns, vb, None, None)
        for node, a, w in (("Sine", [PI / 6, PI / 2], [0.5, 1.0]), ("Cosine", [PI / 3, PI], [0.5, -1.0]), ("Tangent", [PI / 4, -PI / 4], [1.0, -1.0])):
            if node in nodes:
                case(key, "%s known values" % node, 1, node, {0: L([N(x) for x in a])}, {0: L([N(x) for x in w])}, tol=1e-15)
        if key == "M0030":
            statement = "Sine, Cosine, Tangent (Maths > Trig), modelled by the Dino Flow Sine, Cosine and Tangent components: each number is an angle in radians and gives sin, cos or tan of it as a number (sin(pi/6) = 1/2, cos(pi/3) = 1/2, tan(pi/4) = 1), item by item; lists give lists and trees keep their branch paths."
        elif key == "M0130":
            statement = "Cosine (Maths > Trig), modelled by the Dino Flow Cosine component: each number is an angle in radians and gives its cosine as a number (cos(pi/3) = 1/2, cos(pi) = -1), item by item; lists give lists and trees keep their branch paths."
        else:
            statement = "Tangent (Maths > Trig), modelled by the Dino Flow Tangent component: each number is an angle in radians and gives its tangent as a number (tan(pi/4) = 1), item by item, for angles that are not odd multiples of pi/2; lists give lists and trees keep their branch paths."
        row(key, rid, nm, nodes, statement, "equality with the reference application's trig components, angles given in degrees by a document setting, and the palette position and nickname", cl)


def gen_inverse():
    key, rid = "M0031", "D8-GH-MATHS-0031"
    vals = {"Arcsin": [-1.0, -0.5, 0.0, 0.5, 1.0, 0.3, -0.999], "Arccos": [-1.0, -0.5, 0.0, 0.5, 1.0, 0.3, 0.999], "Arctan": [-1000.0, -1.0, 0.0, 1.0, 2.5, 1e6, -0.1]}
    fns = {"Arcsin": math.asin, "Arccos": math.acos, "Arctan": math.atan}
    for node in ("Arcsin", "Arccos", "Arctan"):
        unary_rows(key, node, fns[node], vals[node], label="%s of %d values" % (node, len(vals[node])))
        unary_tree_case(key, node, fns[node], vals[node][:2], vals[node][2:3])
    case(key, "known values: asin(1/2) = pi/6, acos(1/2) = pi/3, atan(1) = pi/4", 1, "Arcsin", {0: L([N(0.5)])}, {0: L([N(PI / 6)])}, tol=1e-15)
    case(key, "known value acos(1/2)", 1, "Arccos", {0: L([N(0.5)])}, {0: L([N(PI / 3)])}, tol=1e-15)
    case(key, "known value atan(1)", 1, "Arctan", {0: L([N(1.0)])}, {0: L([N(PI / 4)])}, tol=1e-15)
    for node in ("Arcsin", "Arccos"):
        for v in (1.0000000001, -1.0000000001, 1.5, -3.0):
            refuse(key, "%s of %r is outside [-1, 1] and is refused" % (node, v), node, {0: L([N(v)])})
    row(key, rid, "Arcsin, Arccos, Arctan", ("Arcsin", "Arccos", "Arctan"),
        "Arcsin, Arccos, Arctan (Maths > Trig), modelled by the Dino Flow Arcsin, Arccos and Arctan components: arcsine and arccosine of x in [-1, 1] give the angle in radians in [-pi/2, pi/2] and [0, pi], arctangent of any x gives an angle in (-pi/2, pi/2); an x outside [-1, 1] given to Arcsin or Arccos is flagged and gives no output; lists give lists and trees keep their branch paths.",
        "equality with the reference application's inverse trig components, complex results outside [-1, 1] and the palette position and nickname",
        {1: "the value cases of the table give the stated angles, including the end points -1 and 1", 2: "a value just outside [-1, 1] and values far outside are refused by Arcsin and Arccos, and with nothing wired the default input 0 gives the stated angle", 3: "a two-branch tree keeps its branch structure"})


def gen_angles():
    degs = [0.0, 30.0, 180.0, 360.0, -90.0, 57.29577951308232, 1.0, 720.5]
    rads = [0.0, PI / 6, PI, 2 * PI, -PI / 2, 1.0, -2.5, 12.0]
    for key, rid, nodes, nm in (("M0035", "D8-GH-MATHS-0035", ("Degrees", "Radians"), "Degrees, Radians"), ("M0137", "D8-GH-MATHS-0137", ("Radians",), "Radians")):
        for node in nodes:
            if node == "Degrees":
                unary_rows(key, node, lambda x: x * 180.0 / PI, rads, label="Degrees of radian values")
                case(key, "known values: pi radians is 180 degrees, pi/2 is 90", 1, node, {0: L([N(PI), N(PI / 2)])}, {0: L([N(180.0), N(90.0)])}, tol=1e-12)
                unary_tree_case(key, node, lambda x: x * 180.0 / PI, [PI], [PI / 2, 1.0])
            else:
                unary_rows(key, node, lambda x: x * PI / 180.0, degs, label="Radians of degree values")
                case(key, "known values: 180 degrees is pi radians, 90 is pi/2", 1, node, {0: L([N(180.0), N(90.0)])}, {0: L([N(PI), N(PI / 2)])}, tol=1e-15)
                unary_tree_case(key, node, lambda x: x * PI / 180.0, [180.0], [90.0, 45.0])
        if key == "M0035":
            row(key, rid, nm, nodes,
                "Degrees, Radians (Maths > Trig), modelled by the Dino Flow Degrees and Radians components: Degrees turns an angle in radians into degrees (multiply by 180/pi) and Radians turns degrees into radians (multiply by pi/180), as numbers, item by item; lists give lists and trees keep their branch paths.",
                "equality with the reference application's angle conversion components, document angle settings and the palette position and nickname",
                {1: "the value cases of the table convert every input with the stated factor, known values pi radians = 180 degrees included", 2: "with nothing wired the default input 0 gives 0", 3: "a two-branch tree keeps its branch structure"})
        else:
            row(key, rid, nm, nodes,
                "Radians (Maths > Trig), modelled by the Dino Flow Radians component: an angle in degrees becomes radians by multiplying by pi/180 (180 gives pi, 90 gives pi/2), as a number, item by item; lists give lists and trees keep their branch paths.",
                "equality with the reference application's Radians component, document angle settings and the palette position and nickname",
                {1: "the value cases of the table convert every input with the stated factor, known values 180 degrees = pi radians included", 2: "with nothing wired the default input 0 gives 0", 3: "a two-branch tree keeps its branch structure"})


def gen_golden():
    k = "M0039"
    phi = (1.0 + math.sqrt(5.0)) / 2.0
    unary_rows(k, "Golden Ratio", lambda f: f * phi, [1.0, 2.0, 0.0, -1.0, 0.5, 10.0, 1e-3], label="multiples of the golden ratio")
    case(k, "the factor 1 gives the published digits 1.6180339887498948482", 1, "Golden Ratio", {0: L([N(1.0)])}, {0: L([N(1.6180339887498948482)])}, tol=1e-15)
    case(k, "the default factor (nothing wired) gives the golden ratio itself", 2, "Golden Ratio", {}, {0: L([N(phi)])}, tol=1e-15)
    unary_tree_case(k, "Golden Ratio", lambda f: f * phi, [1.0, 3.0], [0.5])
    row(k, "D8-GH-MATHS-0039", "Golden Ratio", ("Golden Ratio",),
        "Golden Ratio (Maths > Trig), modelled by the Dino Flow Golden Ratio component: the result is Factor times (1 + sqrt 5) / 2 = 1.6180339887..., with Factor 1 when nothing is wired, as a number, item by item; lists give lists and trees keep their branch paths.",
        "equality with the reference application's Golden Ratio constant component (which also offers powers), and the palette position and nickname",
        {1: "the value cases of the table give factor times the golden ratio, whose first digits are the published 1.6180339887498948482", 2: "with nothing wired the factor is 1", 3: "a two-branch tree keeps its branch structure"})


def gen_minmax():
    pairs = [(1, 2), (5, -3), (-4, -9), (0, 0), (2.5, 2.5), (-1e10, 1e-10), (7, 7.0000001), (3, -0.0)]
    for key, rid, node, fn, word in (("M0082", "D8-GH-MATHS-0082", "Maximum", max, "larger"), ("M0083", "D8-GH-MATHS-0083", "Minimum", min, "smaller")):
        case(key, "%s of %d pairs" % (node, len(pairs)), 1, node, {0: L([N(a) for a, _ in pairs]), 1: L([N(b) for _, b in pairs])}, {0: L([N(fn(a, b)) for a, b in pairs])})
        p5 = -5 if node == "Maximum" else 5
        case(key, "%s with A unwired: A defaults to 0" % node, 2, node, {1: L([N(p5)])}, {0: L([N(fn(0, p5))])})
        case(key, "%s with B unwired: B defaults to 0" % node, 2, node, {0: L([N(p5)])}, {0: L([N(fn(p5, 0))])})
        case(key, "infinities", 2, node, {0: L([N(INF), N(-INF), N(5)]), 1: L([N(5), N(5), N(-INF)])}, {0: L([N(fn(INF, 5)), N(fn(-INF, 5)), N(fn(5, -INF))])})
        case(key, "a not-a-number never wins against a number, in either input", 2, node, {0: L([N(NAN), N(3), N(NAN)]), 1: L([N(3), N(NAN), N(NAN)])}, {0: L([N(3), N(3), N(NAN)])})
        for A, Bv, lab in (([1, 9, 3, 7, 5], [4, 6], "a shorter B repeats its last item"), ([6], [1, 9, 3], "a shorter A repeats its last item")):
            res = match_eval(lambda a, b: (N(fn(a[1], b[1])),), [L([N(x) for x in A]), L([N(x) for x in Bv])], 1)
            case(key, "%s: %s" % (node, lab), 3, node, {0: L([N(x) for x in A]), 1: L([N(x) for x in Bv])}, {0: res[0]})
        ta = [((0, 0), [N(1), N(5), N(3)]), ((0, 1), [N(9)])]
        tb = [((0, 0), [N(2)]), ((0, 1), [N(4), N(10)])]
        res = match_eval(lambda a, b: (N(fn(a[1], b[1])),), [ta, tb], 1)
        case(key, "%s: two branches are matched path by path, each with last-item repeat" % node, 3, node, {0: ta, 1: tb}, {0: res[0]})
        tc = [((0, 0), [N(1), N(9)]), ((0, 1), [N(7)])]
        res = match_eval(lambda a, b: (N(fn(a[1], b[1])),), [L([N(6)]), tc], 1)
        case(key, "%s: a single value is applied to every branch of the other input" % node, 3, node, {0: L([N(6)]), 1: tc}, {0: res[0]})
        res = match_eval(lambda a, b: (N(fn(a[1], b[1])),), [tc, L([N(6)])], 1)
        case(key, "%s: a single value in B is applied to every branch of A" % node, 3, node, {0: tc, 1: L([N(6)])}, {0: res[0]})
        td = [((1,), [N(2), N(8)]), ((0,), [N(5)])]
        res = match_eval(lambda a, b: (N(fn(a[1], b[1])),), [td, td], 1)
        case(key, "%s: branches keep the order of their first appearance" % node, 3, node, {0: td, 1: td}, {0: res[0]})
        te = [((0, 0), [N(1), N(2)])]
        tf = [((0, 1), [N(5), N(0)])]
        res = match_eval(lambda a, b: (N(fn(a[1], b[1])),), [te, tf], 1)
        case(key, "%s: an input without the path contributes its flattened items" % node, 3, node, {0: te, 1: tf}, {0: res[0]})
        row(key, rid, node, (node,),
            "%s (Maths > Util), modelled by the Dino Flow %s component: the %s of numbers A and B, as a number, item by item; a not-a-number never wins against a number (both not-a-number gives not-a-number); an unwired input is 0; lists of different lengths are matched with the shorter repeating its last item, and trees are matched branch by branch by path with a single value applied to every branch." % (node, node, word),
            "equality with the reference application's %s component (which also takes a list of numbers), and the palette position and nickname" % node,
            {1: "the value cases of the table give the stated %s of every pair" % word, 2: "infinities and not-a-number inputs give the stated results, and an unwired input is 0", 3: "list and tree matching: a shorter list repeats its last item, branches are matched by path, a single value applies to every branch, branch order follows first appearance"})


# ================================================================================================ Sets (lists)
TXT = [T("a"), N(2.5), P(1, 2, 3), T("d"), I(5), V(0, 1, 0)]


def resolve(i, n, wrap):
    if n == 0:
        return -1
    if wrap:
        return i % n
    return i if 0 <= i < n else -1


def gen_cull_index():
    k = "S0008"
    lst = [N(10), N(20), N(30), N(40), N(50), N(60)]

    def add(label, lst, idx, wrap, group):
        n = len(lst)
        drop = set(resolve(i, n, wrap) for i in idx)
        drop.discard(-1)
        want = [x for i, x in enumerate(lst) if i not in drop]
        ins = {0: L(lst), 1: L([I(i) for i in idx]), 2: L([B(wrap)])}
        case(k, label, group, "Cull Index", ins, {0: L(want) if want else []})
    add("two indices inside the list", lst, [1, 3], False, 1)
    add("the first and last items", lst, [0, 5], False, 1)
    add("indices in any order", lst, [4, 0, 2], False, 1)
    add("mixed kinds of item are carried through", TXT, [1, 4], False, 1)
    add("a repeated index removes one item", lst, [2, 2], False, 1)
    add("no indices removes nothing", lst, [], False, 1)
    add("every index removes everything", lst, [0, 1, 2, 3, 4, 5], False, 1)
    add("indices below 0 and past the end are ignored without wrap", lst, [-1, 6, 100, -7, 2], False, 2)
    add("index -1 and index 6 wrap to the last and first item", lst, [-1, 6], True, 2)
    add("a large index wraps modulo the length", lst, [100, -100], True, 2)
    add("index 5 (last) and index 6 (one past) with wrap off", lst, [6], False, 2)
    case(k, "with Wrap unwired it is off: out-of-range indices are ignored", 2, "Cull Index", {0: L(lst), 1: L([I(-1), I(6), I(2)])}, {0: L([x for i, x in enumerate(lst) if i != 2])})
    case(k, "an index that is not a finite number is skipped and the others still apply", 2, "Cull Index", {0: L(lst), 1: L([N(NAN), T("x"), I(1), N(INF), I(3), N(-INF), I(5)]), 2: L([B(False)])},
         {0: L([x for i, x in enumerate(lst) if i not in (1, 3, 5)])})
    case(k, "a bad index in the middle does not stop the later indices, with wrap on", 2, "Cull Index", {0: L(lst), 1: L([I(0), N(NAN), I(7)]), 2: L([B(True)])},
         {0: L([x for i, x in enumerate(lst) if i not in (0, 1)])})
    add("an empty list stays empty with wrap on", [], [0, 1], True, 2)
    add("a single-item list with wrap on", [N(7)], [3], True, 2)
    add("a single-item list with wrap off and index 0", [N(7)], [0], False, 2)
    row(k, "D8-GH-SETS-0008", "Cull Index", ("Cull Index",),
        "Cull Index (Sets > List), modelled by the Dino Flow Cull Index component: the items at the listed indices are removed and the others keep their order and kind; with Wrap off an index below 0 or at least the list length is ignored, with Wrap on it wraps modulo the length (-1 is the last item); Wrap is off when unwired; an index that is not a finite number is skipped; a repeated index removes the item once. Indices larger in size than two thousand million are outside this statement.",
        "equality with the reference application's Cull Index component, tree-aware culling per branch, and the palette position and nickname",
        {1: "indices inside the list remove exactly those items, whatever their order or repetition, and items of any kind are carried through", 2: "with Wrap off (the unwired default) indices outside the list are ignored, with Wrap on they wrap modulo the length (including empty and one-item lists), and an index that is not a finite number is skipped"})


def gen_dispatch():
    k = "S0011"

    def add(label, lst, pat, group):
        a = [x for i, x in enumerate(lst) if (pat[i % len(pat)] if pat else True)]
        b = [x for i, x in enumerate(lst) if not (pat[i % len(pat)] if pat else True)]
        case(k, label, group, "Dispatch", {0: L(lst), 1: L([B(p) for p in pat])}, {0: L(a) if a else [], 1: L(b) if b else []})
    lst = [N(i * 10) for i in range(1, 8)]
    add("a pattern as long as the list", lst, [True, False, False, True, True, False, True], 1)
    add("a short pattern repeats along the list", lst, [True, False], 1)
    add("a one-entry true pattern sends everything to A", lst, [True], 1)
    add("a one-entry false pattern sends everything to B", lst, [False], 1)
    add("mixed kinds of item are carried through", TXT, [False, True, True], 1)
    add("a pattern longer than the list uses its first entries", [N(1), N(2)], [False, True, True, False, True], 2)
    add("an empty pattern sends everything to List A", lst, [], 2)
    add("an empty list gives two empty lists", [], [True, False], 2)
    row(k, "D8-GH-SETS-0011", "Dispatch", ("Dispatch",),
        "Dispatch (Sets > List), modelled by the Dino Flow Dispatch component: item i of the list goes to List A when entry i modulo the pattern length of the Pattern is true and to List B otherwise, each list keeping the input order and the item kinds; an empty Pattern sends everything to List A.",
        "equality with the reference application's Dispatch component, tree-aware dispatch per branch, and the palette position and nickname",
        {1: "the value cases of the table split the list by the repeating pattern into the stated A and B lists", 2: "a pattern longer than the list, an empty pattern and an empty list give the stated results"})


def gen_cull_pattern():
    k = "S0009"

    def add(label, lst, pat, group):
        want = [x for i, x in enumerate(lst) if (pat[i % len(pat)] if pat else True)]
        case(k, label, group, "Cull Pattern", {0: L(lst), 1: L([B(p) for p in pat])}, {0: L(want) if want else []})
    lst = [N(i * 10) for i in range(1, 8)]
    add("a pattern as long as the list", lst, [True, False, False, True, True, False, True], 1)
    add("a short pattern repeats along the list", lst, [True, False, False], 1)
    add("a one-entry true pattern keeps everything", lst, [True], 1)
    add("a one-entry false pattern removes everything", lst, [False], 1)
    add("mixed kinds of item are carried through", TXT, [True, False], 1)
    add("a pattern longer than the list uses its first entries", [N(1), N(2)], [False, True, True, False, True], 2)
    add("an empty pattern leaves the list unchanged", lst, [], 2)
    add("an empty list stays empty", [], [True], 2)
    row(k, "D8-GH-SETS-0009", "Cull Pattern", ("Cull Pattern",),
        "Cull Pattern (Sets > List), modelled by the Dino Flow Cull Pattern component: the Pattern of booleans repeats along the list and an item is kept when its entry is true and removed when it is false (this component keeps on true), the kept items retaining order and kind; an empty Pattern leaves the list unchanged.",
        "which of true and false removes an item in the reference application's Cull Pattern component, tree-aware culling per branch, and the palette position and nickname",
        {1: "the value cases of the table keep exactly the items whose repeating pattern entry is true", 2: "a pattern longer than the list, an empty pattern and an empty list give the stated results"})


def gen_replace():
    k = "S0013"
    base = [N(10), N(20), N(30), N(40), N(50)]

    def model(lst, items, idx, wrap):
        out = list(lst)
        for j, i in enumerate(idx):
            r = resolve(i, len(out), wrap)
            if r >= 0 and items:
                out[r] = items[min(j, len(items) - 1)]
        return out

    def add(label, lst, items, idx, wrap, group):
        case(k, label, group, "Replace Items", {0: L(lst), 1: L(items), 2: L([I(i) for i in idx]), 3: L([B(wrap)])}, {0: L(model(lst, items, idx, wrap)) if lst else []})
    add("one item replaced", base, [T("x")], [2], False, 1)
    add("each index takes the item of the same position", base, [T("a"), T("b"), T("c")], [4, 0, 2], False, 1)
    add("fewer items than indices repeat the last item", base, [T("a"), T("b")], [0, 1, 3, 4], False, 1)
    add("more items than indices ignore the extra items", base, [T("a"), T("b"), T("c")], [1], False, 1)
    add("a repeated index keeps the later item", base, [T("a"), T("b")], [2, 2], False, 1)
    add("mixed kinds of item", TXT, [P(9, 9, 9), N(0.5)], [0, 3], False, 1)
    add("indices outside the list are ignored without wrap", base, [T("a"), T("b"), T("c"), T("d")], [-1, 5, 1, 99], False, 2)
    add("index -1 wraps to the last item and 5 to the first", base, [T("a"), T("b")], [-1, 5], True, 2)
    add("a large index wraps modulo the length", base, [T("a")], [12, -12], True, 2)
    case(k, "with Wrap unwired it is off", 2, "Replace Items", {0: L(base), 1: L([T("a"), T("b")]), 2: L([I(-1), I(1)])}, {0: L([base[0], T("b"), base[2], base[3], base[4]])})
    case(k, "an index that is not a finite number is skipped but still counts for the item order", 2, "Replace Items",
         {0: L(base), 1: L([T("a"), T("b"), T("c"), T("d")]), 2: L([N(NAN), N(INF), I(1), N(-INF), I(3)]), 3: L([B(False)])}, {0: L([base[0], T("c"), base[2], T("d"), base[4]])})
    case(k, "a bad index in the middle does not stop the later indices, with wrap on", 2, "Replace Items",
         {0: L(base), 1: L([T("a"), T("b"), T("c")]), 2: L([I(0), N(NAN), I(6)]), 3: L([B(True)])}, {0: L([T("a"), T("c"), base[2], base[3], base[4]])})
    add("no items changes nothing", base, [], [0, 1], False, 2)
    add("no indices changes nothing", base, [T("a")], [], False, 2)
    add("an empty list stays empty", [], [T("a")], [0], True, 2)
    row(k, "D8-GH-SETS-0013", "Replace Items", ("Replace Items",),
        "Replace Items (Sets > List), modelled by the Dino Flow Replace Items component: the k-th Indices entry names the position that takes the k-th Item (a shorter Item list repeats its last item, extra items are unused); a repeated index keeps the later item; with Wrap off (the unwired default) an index outside the list is skipped (its item is still counted), with Wrap on it wraps modulo the length; an index that is not a finite number is skipped and counted likewise; no items or no indices leaves the list unchanged. Indices larger in size than two thousand million are outside this statement.",
        "equality with the reference application's Replace Items component, tree-aware replacement per branch, and the palette position and nickname",
        {1: "the value cases of the table replace exactly the named positions by the matching items (last item repeated for short Item lists)", 2: "out-of-range, wrapping and non-finite indices, the unwired Wrap, empty item or index lists and an empty list give the stated results"})


def gen_insert():
    k = "S0014"
    base = [N(10), N(20), N(30), N(40)]

    def model(lst, items, idx, wrap):
        n = len(lst)
        at = [[] for _ in range(n + 1)]
        for j, i in enumerate(idx):
            if wrap:
                p = i % (n + 1)
            else:
                p = min(max(i, 0), n)
            if items:
                at[p].append(items[min(j, len(items) - 1)])
        out = []
        for p in range(n + 1):
            out.extend(at[p])
            if p < n:
                out.append(lst[p])
        return out

    def add(label, lst, items, idx, wrap, group):
        want = model(lst, items, idx, wrap)
        case(k, label, group, "Insert Items", {0: L(lst), 1: L(items), 2: L([I(i) for i in idx]), 3: L([B(wrap)])}, {0: L(want) if want else []})
    add("one item inserted in front of position 2", base, [T("x")], [2], False, 1)
    add("index 0 inserts at the front", base, [T("x")], [0], False, 1)
    add("index equal to the length appends", base, [T("x")], [4], False, 1)
    add("two items at different positions", base, [T("a"), T("b")], [1, 3], False, 1)
    add("items sharing an index keep their order", base, [T("a"), T("b"), T("c")], [2, 2, 2], False, 1)
    add("fewer items than indices repeat the last item", base, [T("a"), T("b")], [0, 2, 4], False, 1)
    add("mixed kinds of item", TXT, [P(1, 1, 1), N(0.5)], [1, 6], False, 1)
    add("indices below 0 clamp to the front and above the length to the end", base, [T("a"), T("b"), T("c")], [-5, 99, 4], False, 2)
    add("with wrap, index 5 (length + 1) is the front and -1 is the end", base, [T("a"), T("b")], [5, -1], True, 2)
    add("with wrap, a large index wraps modulo length + 1", base, [T("a"), T("b")], [13, -13], True, 2)
    add("an empty list gets the items at its only position", [], [T("a"), T("b")], [3, 0], False, 2)
    add("an empty list with wrap on", [], [T("a")], [7], True, 2)
    case(k, "with Wrap unwired it is off: a negative index clamps to the front", 2, "Insert Items", {0: L(base), 1: L([T("a")]), 2: L([I(-1)])}, {0: L([T("a")] + base)})
    case(k, "an index that is not a finite number is skipped but still counts for the item order", 2, "Insert Items",
         {0: L(base), 1: L([T("a"), T("b"), T("c"), T("d")]), 2: L([N(NAN), N(INF), I(1), N(-INF), I(3)]), 3: L([B(False)])}, {0: L([base[0], T("c"), base[1], base[2], T("d"), base[3]])})
    case(k, "a bad index in the middle does not stop the later indices, with wrap on", 2, "Insert Items",
         {0: L(base), 1: L([T("a"), T("b"), T("c")]), 2: L([I(0), N(NAN), I(2)]), 3: L([B(True)])}, {0: L([T("a"), base[0], base[1], T("c"), base[2], base[3]])})
    add("no items inserts nothing", base, [], [0, 1], False, 2)
    add("no indices inserts nothing", base, [T("a")], [], False, 2)
    row(k, "D8-GH-SETS-0014", "Insert Items", ("Insert Items",),
        "Insert Items (Sets > List), modelled by the Dino Flow Insert Items component: the k-th Item goes directly in front of the original item at the k-th index (an index equal to the length appends; a shorter Item list repeats its last item; items sharing an index keep their order); with Wrap off (the unwired default) an index is limited to 0 .. length, with Wrap on it wraps modulo length + 1; an index that is not a finite number is skipped and counted; no items or no indices leaves the list unchanged. Indices larger in size than two thousand million are outside this statement.",
        "equality with the reference application's Insert Items component, tree-aware insertion per branch, and the palette position and nickname",
        {1: "the value cases of the table insert every item in front of the stated original item, in the stated order", 2: "limited, wrapping and non-finite indices, the unwired Wrap, the empty list and empty item or index lists give the stated results"})


def gen_sort():
    k = "S0006"

    def add(label, keys, vals, group, valkinds=None):
        order = sorted(range(len(keys)), key=lambda i: keys[i])   # Python's sort is stable
        sk = [N(keys[i]) for i in order]
        sv = [vals[i] for i in order if vals is not None and i < len(vals)]
        ins = {0: L([N(x) for x in keys])}
        if vals is not None:
            ins[1] = L(vals)
        case(k, label, group, "Sort List", ins, {0: L(sk) if sk else [], 1: L(sv) if sv else []})
    add("keys in any order carry their values", [3, 1, 2], [T("c"), T("a"), T("b")], 1)
    add("negative and fractional keys", [0.5, -2, 10, -0.25, 7], [N(1), N(2), N(3), N(4), N(5)], 1)
    add("equal keys keep their input order (stable)", [2, 1, 2, 1], [T("a"), T("b"), T("c"), T("d")], 1)
    add("mixed kinds of value travel with their keys", [9, 3, 6], [P(1, 2, 3), V(0, 0, 1), T("t")], 1)
    add("already sorted keys stay", [1, 2, 3], [T("a"), T("b"), T("c")], 1)
    add("reverse sorted keys", [5, 4, 3, 2, 1], [N(1), N(2), N(3), N(4), N(5)], 1)
    add("without values only the keys are sorted", [3, 1, 2], None, 2)
    add("fewer values than keys: a key beyond the values gives no value", [3, 1, 2], [T("a"), T("b")], 2)
    add("more values than keys: the extra values are ignored", [2, 1], [T("a"), T("b"), T("c")], 2)
    add("one key", [4], [T("a")], 2)
    add("keys that differ by 1e-12 are ordered", [1.000000000001, 1.0], [T("a"), T("b")], 2)
    case(k, "a not-a-number key is refused", 2, "Sort List", {0: L([N(1), N(NAN), N(2)]), 1: L([T("a"), T("b"), T("c")])}, {}, refuse=True)
    case(k, "infinite keys are ordered at the ends", 2, "Sort List", {0: L([N(INF), N(0), N(-INF)]), 1: L([T("a"), T("b"), T("c")])}, {0: L([N(-INF), N(0), N(INF)]), 1: L([T("c"), T("b"), T("a")])})
    row(k, "D8-GH-SETS-0006", "Sort List", ("Sort List",),
        "Sort List (Sets > List), modelled by the Dino Flow Sort List component: the Keys come out ordered from smallest to largest, equal keys keeping their input order, and Sorted Values holds the value that sat at each key's position, items of any kind (a Values list shorter than Keys gives a shorter list, extra values are ignored, no Values gives none); a key that is not a number is flagged and gives no output.",
        "equality with the reference application's Sort List component, sorting of text or point keys, tree-aware sorting per branch, and the palette position and nickname",
        {1: "the value cases of the table give the keys in ascending order, ties stable, with the values carried along", 2: "missing, short and long Values lists, one key, nearly equal keys, infinities and a not-a-number key (refused) give the stated results"})


def gen_amplitude():
    k = "V0005"

    def add(label, v, a, group):
        ln = math.sqrt(v[0] ** 2 + v[1] ** 2 + v[2] ** 2)
        want = tuple(c * a / ln for c in v)
        case(k, label, group, "Amplitude", {0: L([V(*v)]), 1: L([N(a)])}, {0: L([V(*want)])}, tol=1e-12)
    add("a 3-4-5 vector scaled to length 10", (3, 4, 0), 10, 1)
    add("a vector along z scaled by a negative length reverses", (0, 0, 2), -3, 1)
    add("an oblique vector scaled to length 1", (1, 2, 2), 1, 1)
    add("the diagonal scaled to length sqrt 3 is (1,1,1)", (1, 1, 1), math.sqrt(3), 1)
    add("a small vector keeps its direction", (1e-11, 0, 0), 5, 1)
    add("a large vector scaled down", (1e8, -2e8, 2e8), 0.5, 1)
    case(k, "a zero amplitude gives the zero vector", 1, "Amplitude", {0: L([V(1, 2, 2)]), 1: L([N(0)])}, {0: L([V(0, 0, 0)])})
    vs = [(3, 4, 0), (0, 0, 2)]
    ams = [5, 1, 2]
    res = match_eval(lambda v, a: (V(*[c * a[1] / math.sqrt(v[1] ** 2 + v[2] ** 2 + v[3] ** 2) for c in v[1:4]]),), [L([V(*v) for v in vs]), L([N(a) for a in ams])], 1)
    case(k, "lists are matched with a shorter list repeating its last item", 1, "Amplitude", {0: L([V(*v) for v in vs]), 1: L([N(a) for a in ams])}, {0: res[0]})
    case(k, "with Amplitude unwired the length is 1", 2, "Amplitude", {0: L([V(3, 4, 0)])}, {0: L([V(0.6, 0.8, 0.0)])})
    case(k, "with Vector unwired the vector is (0, 0, 1)", 2, "Amplitude", {1: L([N(2.5)])}, {0: L([V(0, 0, 2.5)])})
    case(k, "with nothing wired the result is the unit vector (0, 0, 1)", 2, "Amplitude", {}, {0: L([V(0, 0, 1)])})
    add("a vector of length 2e-12 is accepted", (2e-12, 0, 0), 1, 2)
    refuse(k, "a vector of length exactly 1e-12 is treated as zero and refused", "Amplitude", {0: L([V(1e-12, 0, 0)]), 1: L([N(1)])})
    refuse(k, "a vector of length 5e-13 is treated as zero and refused", "Amplitude", {0: L([V(5e-13, 0, 0)]), 1: L([N(1)])})
    refuse(k, "the zero vector is refused", "Amplitude", {0: L([V(0, 0, 0)]), 1: L([N(1)])})
    row(k, "D8-GH-VECTOR-0005", "Amplitude", ("Amplitude",),
        "Amplitude (Vector > Vector), modelled by the Dino Flow Amplitude component: the result points the way the input vector points and has length Amplitude (a negative amplitude reverses it, 0 gives the zero vector), as a vector, item by item with a shorter list repeating its last item; a vector no longer than 1e-12 has no direction and is flagged with no output; an unwired Vector is (0, 0, 1) and an unwired Amplitude is 1.",
        "equality with the reference application's Amplitude component, the exact length below which a vector counts as zero there, and the palette position and nickname",
        {1: "the value cases of the table give the vector in the input direction with the stated length, signs and lists included", 2: "a vector of length 2e-12 is scaled while one of exactly 1e-12, one of 5e-13 and the zero vector are refused with an error and no output, and the unwired defaults are (0, 0, 1) and 1"})


# ================================================================================================ output
def fnum(x):
    x = float(x)
    if x != x:
        return "kNaN"
    if x == INF:
        return "kInf"
    if x == -INF:
        return "-kInf"
    if x == 0.0 and math.copysign(1.0, x) < 0:
        return "-0.0"
    return repr(x)


def cstr(s):
    return '"%s"' % s.replace("\\", "\\\\").replace('"', '\\"')


def citem(it):
    return "{'%s', %s, %s, %s, %s}" % (it[0], fnum(it[1]), fnum(it[2]), fnum(it[3]), cstr(it[4]))


def cbranch(b):
    return "{{%s}, {%s}}" % (",".join(str(i) for i in b[0]), ",".join(citem(i) for i in b[1]))


def cports(d, ports):
    return "{" + ",".join("{%d, {%s}}" % (p, ",".join(cbranch(b) for b in d.get(p, []))) for p in ports) + "}"


NOUT = {"Dispatch": 2, "Sort List": 2}
NIN = {"Absolute": 1, "Square Root": 1, "Cube Root": 1, "Truncate": 1, "Integer Division": 2, "Modulus": 2, "Sine": 1, "Cosine": 1, "Tangent": 1, "Arcsin": 1, "Arccos": 1,
       "Arctan": 1, "Degrees": 1, "Radians": 1, "Golden Ratio": 1, "Maximum": 2, "Minimum": 2, "Gate And": 2, "Gate Or": 2, "Gate Xor": 2, "Gate Nand": 2, "Gate Nor": 2,
       "Gate Xnor": 2, "Gate Not": 1, "Cull Index": 3, "Dispatch": 2, "Replace Items": 4, "Insert Items": 4, "Sort List": 2, "Cull Pattern": 2, "Amplitude": 2}
NOHELP = {"Cull Pattern"}   # this component has no help text of its own
GENS = [gen_absolute, gen_intdiv, gen_roots, gen_truncate, gen_gates, gen_trig, gen_inverse, gen_angles, gen_golden, gen_minmax,
        gen_cull_index, gen_dispatch, gen_cull_pattern, gen_replace, gen_insert, gen_sort, gen_amplitude]


def main():
    for g in GENS:
        g()
    out = ["// GENERATED by tools/xo/family_harness/gen_grasshopperflow.py - do not edit; regenerate with the script.",
           "// Expected values come from the Python oracle (math module, integer arithmetic, list models and a second implementation of the data-matching model), not from the C++ under test.",
           "#pragma once", '#include "../fam_grasshopperflow_types.h"', "", "namespace fam_grasshopperflow {", ""]
    for key in sorted(CASES):
        out.append("static const std::vector<GhCase> k%sc = {" % key)
        for c in CASES[key]:
            ports_in = sorted(c["ins"])
            ports_out = list(range(NOUT.get(c["node"], 1)))
            outs = "{}" if c["refuse"] else cports(c["outs"], ports_out)
            out.append("    {%s, %d, %s, %s, %s, %s, %s, %d, %s}," % (cstr(c["label"]), c["group"], cstr(c["node"]), fnum(c["tol"]), "true" if c["refuse"] else "false", cports(c["ins"], ports_in), outs,
                                                                     NIN[c["node"]], "false" if c["node"] in NOHELP else "true"))
        out.append("};")
        out.append("")
    out.append("}  // namespace fam_grasshopperflow")
    with open(os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_grasshopperflow_data.h"), "w", encoding="utf-8") as f:
        f.write("\n".join(out) + "\n")
    t = ["// GENERATED by tools/xo/family_harness/gen_grasshopperflow.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_grasshopperflow_data.h through fam_grasshopperflow_support.h.",
         "#ifdef DINO8_TEST_HAS_FLOW_ENGINE", '#include "data/fam_grasshopperflow_data.h"', '#include "fam_grasshopperflow_support.h"', '#include "test_registry.h"', ""]
    rows = []
    for key in sorted(ROWS):
        r = ROWS[key]
        rid = r["id"]
        test = "FamGrasshopperFlow" + key
        if any("default input 0" in v for v in r["clauses"].values()) and "Golden" not in r["name"]:
            r["statement"] = r["statement"].replace(" lists give lists", " an unwired input is 0; lists give lists").replace(" item by item; lists give lists", " item by item; an unwired input is 0; lists give lists", 0)
        t.append("D8_EXTRA_TEST(%s) {" % test)
        t.append("  const std::vector<fam_grasshopperflow::GhCase>& cases = fam_grasshopperflow::k%sc;" % key)
        nodes = ", ".join(cstr(n) for n in r["nodes"])
        for g in sorted(r["clauses"]):
            t.append("  // clause: %s c%d" % (rid, g))
            t.append('  fam_grasshopperflow::CheckGroup("%s", cases, %d, {%s});' % (rid, g, nodes))
        t.append("}")
        t.append("")
        cs = [c for c in CASES[key] if c["node"] in r["nodes"]]
        assert len(cs) == len(CASES[key]), key
        for g in r["clauses"]:
            assert any(c["group"] == g for c in cs), (key, g)
        for c in cs:
            assert c["group"] in r["clauses"], (key, c["label"])
        for n in r["nodes"]:
            assert any(c["node"] == n for c in cs), (key, n)
        nref = sum(1 for c in cs if c["refuse"])
        corpus = "%d table cases (%d of them invalid inputs that must be refused) over the component(s) %s, generated in pure Python by tools/xo/family_harness/gen_grasshopperflow.py; groups: %s" % (
            len(cs), nref, ", ".join(r["nodes"]), "; ".join("c%d %s" % (g, r["clauses"][g]) for g in sorted(r["clauses"])))
        tols = sorted(set(c["tol"] for c in cs if not c["refuse"]))
        exact_only = all(c["tol"] == 0.0 for c in cs if not c["refuse"])
        rows.append(dict(id=rid, key=key, test="extra::" + test, name=r["name"], nodes=list(r["nodes"]), statement=r["statement"], corpus=corpus,
                         tolerance=({"class": "EXACT", "threshold": "every compared number equal"} if exact_only else {"class": "TOLERANCE", "threshold": "absolute 1e-12 (1e-15 on the known-value cases) on every compared number; kinds, branch paths, counts and texts exact"}),
                         rest=r["rest"], clauses=[{"id": "c%d" % g, "text": r["clauses"][g]} for g in sorted(r["clauses"])], ncases=len(cs)))
    t.append("#endif  // DINO8_TEST_HAS_FLOW_ENGINE")
    with open(os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_grasshopperflow_tests.cpp"), "w", encoding="utf-8") as f:
        f.write("\n".join(t) + "\n")
    with open(os.path.join(HERE, "grasshopperflow_rows.json"), "w", encoding="utf-8") as f:
        json.dump(rows, f, indent=1, ensure_ascii=False)
    print("rows %d, cases %d" % (len(rows), sum(len(v) for v in CASES.values())))


if __name__ == "__main__":
    main()
