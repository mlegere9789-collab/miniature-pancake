#!/usr/bin/env python3
"""Generator of the census32 family: Dino 8 core nodes (list, math, text) of the model in dino8/kernel/corenode_library.h.

Writes dino8-kernel/tests/extra/data/fam_censusthirtytwo_data.h, dino8-kernel/tests/extra/fam_censusthirtytwo_tests.cpp and
tools/xo/family_harness/censusthirtytwo_rows.json. The spec table (names, typed inputs, outputs) and every expected value are written here
in Python from the plain definitions of each operation (sequence/set definitions, the C library maths, Python's own string and slice
operations); nothing calls the C++ under test. The node definitions are Dino 8's own; no claim is made about any other program.

    python3 tools/xo/family_harness/gen_censusthirtytwo.py [--check]
"""
import itertools
import json
import math
import os
import sys
from decimal import Decimal, ROUND_HALF_UP

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
P = "D8-REVIT-CENSUS-"
NAN, INF = float("nan"), float("inf")

# ---------------------------------------------------------------------------------------------------------------- spec table
# node: (ports [(name, type)], variadic, output type)
SPEC = {
    "List.Create": ([("item", "any")], True, "list"),
    "List.AddItemToEnd": ([("list", "list"), ("item", "any")], False, "list"),
    "List.AddItemToFront": ([("item", "any"), ("list", "list")], False, "list"),
    "List.AllIndicesOf": ([("list", "list"), ("item", "any")], False, "list"),
    "List.AllTrue": ([("list", "list")], False, "bool"),
    "List.AnyTrue": ([("list", "list")], False, "bool"),
    "List.Chop": ([("list", "list"), ("lengths", "list")], False, "list"),
    "List.Contains": ([("list", "list"), ("item", "any")], False, "bool"),
    "List.Count": ([("list", "list")], False, "int"),
    "List.DropItems": ([("list", "list"), ("amount", "int")], False, "list"),
    "List.Equals": ([("a", "any"), ("b", "any")], False, "bool"),
    "List.FirstItem": ([("list", "list")], False, "any"),
    "List.Flatten": ([("list", "list"), ("amount", "int")], False, "list"),
    "List.GetItemAtIndex": ([("list", "list"), ("index", "int")], False, "any"),
    "List.Insert": ([("list", "list"), ("item", "any"), ("index", "int")], False, "list"),
    "List.Join": ([("lists", "list")], False, "list"),
    "List.LastItem": ([("list", "list")], False, "any"),
    "List.MaximumItem": ([("list", "list")], False, "number"),
    "List.MinimumItem": ([("list", "list")], False, "number"),
    "List.RemoveItemAtIndex": ([("list", "list"), ("indices", "list")], False, "list"),
    "List.Reverse": ([("list", "list")], False, "list"),
    "List.SetDifference": ([("a", "list"), ("b", "list")], False, "list"),
    "List.SetIntersection": ([("a", "list"), ("b", "list")], False, "list"),
    "List.SetUnion": ([("a", "list"), ("b", "list")], False, "list"),
    "List.ShiftIndices": ([("list", "list"), ("amount", "int")], False, "list"),
    "List.Sort": ([("list", "list")], False, "list"),
    "List.UniqueItems": ([("list", "list")], False, "list"),
    "List.Slice": ([("list", "list"), ("start", "int"), ("end", "int"), ("step", "int")], False, "list"),
    "Math.Acos": ([("number", "number")], False, "number"),
    "Math.Asin": ([("number", "number")], False, "number"),
    "Math.Atan": ([("number", "number")], False, "number"),
    "Math.Atan2": ([("y", "number"), ("x", "number")], False, "number"),
    "Math.Average": ([("numbers", "list")], False, "number"),
    "Math.Ceiling": ([("number", "number")], False, "number"),
    "Math.Floor": ([("number", "number")], False, "number"),
    "Math.Exp": ([("number", "number")], False, "number"),
    "Math.Log": ([("number", "number")], False, "number"),
    "Math.Log10": ([("number", "number")], False, "number"),
    "Math.Round": ([("number", "number"), ("digits", "int")], False, "number"),
    "Math.Sign": ([("number", "number")], False, "number"),
    "Math.Clamp": ([("number", "number"), ("low", "number"), ("high", "number")], False, "number"),
    "Math.Pi": ([], False, "number"),
    "Math.E": ([], False, "number"),
    "Math.GoldenRatio": ([], False, "number"),
    "Math.Cosh": ([("number", "number")], False, "number"),
    "Math.Sinh": ([("number", "number")], False, "number"),
    "Math.Tanh": ([("number", "number")], False, "number"),
    "Math.Range": ([("start", "number"), ("end", "number"), ("step", "number")], False, "list"),
    "String.Concat": ([("text", "string")], True, "string"),
    "String.Contains": ([("text", "string"), ("part", "string")], False, "bool"),
    "String.EndsWith": ([("text", "string"), ("part", "string")], False, "bool"),
    "String.StartsWith": ([("text", "string"), ("part", "string")], False, "bool"),
    "String.Join": ([("separator", "string"), ("strings", "list")], False, "string"),
    "String.Length": ([("text", "string")], False, "int"),
    "String.Replace": ([("text", "string"), ("from", "string"), ("to", "string")], False, "string"),
    "String.Split": ([("text", "string"), ("separator", "string")], False, "list"),
}


def describe(node):
    ports, var, out = SPEC[node]
    return "%s(%s%s)->%s" % (node, ",".join("%s:%s" % p for p in ports), "..." if var else "", out)


# ---------------------------------------------------------------------------------------------------------------- value helpers
class Refuse(Exception):
    pass


def kind(x):
    if x is None:
        return "null"
    if isinstance(x, bool):
        return "bool"
    if isinstance(x, (int, float)):
        return "number"
    if isinstance(x, str):
        return "string"
    if isinstance(x, list):
        return "list"
    return "dictionary"


def same(a, b):
    """strict structural equality: kinds must match (so True is not 1), dictionaries compare as ordered pairs"""
    ka = kind(a)
    if ka != kind(b):
        return False
    if ka == "list":
        return len(a) == len(b) and all(same(x, y) for x, y in zip(a, b))
    if ka == "dictionary":
        return list(a.keys()) == list(b.keys()) and all(same(a[k], b[k]) for k in a)
    return a == b


def accepts(t, x):
    k = kind(x)
    if t == "any":
        return True
    if t == "number":
        return k == "number" and math.isfinite(x)
    if t == "int":
        return k == "number" and math.isfinite(x) and x == math.floor(x) and abs(x) <= 1e15
    return k == t


def uniq(xs):
    out = []
    for x in xs:
        if not any(same(x, y) for y in out):
            out.append(x)
    return out


def idx_of(xs, v):
    for i, x in enumerate(xs):
        if same(x, v):
            return i
    return -1


def R(msg):
    raise Refuse(msg)


def flat(xs, depth):
    out = []
    for x in xs:
        if isinstance(x, list) and depth != 0:
            out.extend(flat(x, depth - 1))
        else:
            out.append(x)
    return out


def numbers(xs):
    for i, x in enumerate(xs):
        if kind(x) != "number" or not math.isfinite(x):
            R("item %d is not a number" % i)
    return xs


def bools(xs):
    for i, x in enumerate(xs):
        if kind(x) != "bool":
            R("item %d is not a bool" % i)
    return xs


def deg(f):
    return f * 180.0 / math.pi


def finite_or_refuse(f):
    try:
        v = f()
    except OverflowError:
        v = INF
    if not math.isfinite(v):
        R("the result is not finite")
    return v


def rnd(x, d):
    if d < 0 or d > 15:
        R("digits must be from 0 to 15")
    return float(Decimal(x).quantize(Decimal(1).scaleb(-d), rounding=ROUND_HALF_UP))


def slc(xs, a, b, st):
    if st < 1:
        R("the step must be at least 1")
    return xs[a:b:st]


def chop(xs, lens):
    if not lens:
        R("lengths must not be empty")
    for l in lens:
        if kind(l) != "number" or l != math.floor(l) or abs(l) > 1e15 or l < 1:
            R("every length must be a whole number of at least 1")
    out, pos, w = [], 0, 0
    while pos < len(xs):
        n = int(lens[w % len(lens)])
        out.append(xs[pos:pos + n])
        pos += n
        w += 1
    return out


def srt(xs):
    if not xs:
        return []
    ks = {kind(x) for x in xs}
    if len(ks) != 1 or ks.pop() not in ("number", "string") or any(isinstance(x, float) and not math.isfinite(x) for x in xs):
        R("the items must all be numbers or all be strings")
    return sorted(xs, key=(lambda x: x.encode("utf-8")) if isinstance(xs[0], str) else (lambda x: x))


def rng(a, b, s):
    if s == 0:
        R("the step must not be zero")
    q = math.floor((b - a) / s)
    if q < 0:
        return []
    if q >= 100000:
        R("more than 100000 numbers were asked for")
    return [a + i * s for i in range(q + 1)]


def ext(xs, fn):
    if not xs:
        R("the list is empty")
    return fn(numbers(xs))


def getidx(xs, i):
    if i < -len(xs) or i >= len(xs):
        R("the index is out of range")
    return xs[i]


def ins(xs, item, i):
    if i < 0 or i > len(xs):
        R("the index is out of range")
    return xs[:i] + [item] + xs[i:]


def rmidx(xs, ids):
    for i in ids:
        if kind(i) != "number" or i != math.floor(i) or i < 0 or i >= len(xs):
            R("an index is not a whole number inside the list")
    gone = {int(i) for i in ids}
    return [x for k, x in enumerate(xs) if k not in gone]


def shift(xs, k):
    if not xs:
        return []
    k = int(k) % len(xs)
    return xs[len(xs) - k:] + xs[:len(xs) - k] if k else list(xs)


def drop(xs, k):
    k = int(k)
    return xs[k:] if k >= 0 else xs[:max(len(xs) + k, 0)]


def first(xs):
    if not xs:
        R("the list is empty")
    return xs[0]


def last(xs):
    if not xs:
        R("the list is empty")
    return xs[-1]


def join_lists(xs):
    out = []
    for i, x in enumerate(xs):
        if not isinstance(x, list):
            R("item %d is not a list" % i)
        out.extend(x)
    return out


def sjoin(sep, xs):
    for i, x in enumerate(xs):
        if not isinstance(x, str):
            R("item %d is not a string" % i)
    return sep.join(xs)


def sreplace(t, a, b):
    if a == "":
        R("the text to replace must not be empty")
    return t.replace(a, b)


def ssplit(t, s):
    if s == "":
        R("the separator must not be empty")
    return t.split(s)


def acos_(x):
    if abs(x) > 1:
        R("the input must be from -1 to 1")
    return deg(math.acos(x))


def asin_(x):
    if abs(x) > 1:
        R("the input must be from -1 to 1")
    return deg(math.asin(x))


def logchk(f, x):
    if not x > 0:
        R("the input must be greater than 0")
    return f(x)


def clamp(x, lo, hi):
    if lo > hi:
        R("low must not exceed high")
    return min(max(x, lo), hi)


def average(xs):
    if not xs:
        R("the list is empty")
    numbers(xs)
    s = 0.0
    for x in xs:
        s += x
    return s / len(xs)


ORACLE = {
    "List.Create": lambda *a: list(a),
    "List.AddItemToEnd": lambda l, i: l + [i],
    "List.AddItemToFront": lambda i, l: [i] + l,
    "List.AllIndicesOf": lambda l, i: [k for k, x in enumerate(l) if same(x, i)],
    "List.AllTrue": lambda l: all(bools(l)),
    "List.AnyTrue": lambda l: any(bools(l)),
    "List.Chop": chop,
    "List.Contains": lambda l, i: idx_of(l, i) >= 0,
    "List.Count": lambda l: len(l),
    "List.DropItems": drop,
    "List.Equals": same,
    "List.FirstItem": first,
    "List.Flatten": lambda l, d: flat(l, d) if d >= -1 else R("amount must be -1 or more"),
    "List.GetItemAtIndex": getidx,
    "List.Insert": ins,
    "List.Join": join_lists,
    "List.LastItem": last,
    "List.MaximumItem": lambda l: ext(l, max),
    "List.MinimumItem": lambda l: ext(l, min),
    "List.RemoveItemAtIndex": rmidx,
    "List.Reverse": lambda l: l[::-1],
    "List.SetDifference": lambda a, b: [x for x in uniq(a) if idx_of(b, x) < 0],
    "List.SetIntersection": lambda a, b: [x for x in uniq(a) if idx_of(b, x) >= 0],
    "List.SetUnion": lambda a, b: uniq(a + b),
    "List.ShiftIndices": shift,
    "List.Sort": srt,
    "List.UniqueItems": uniq,
    "List.Slice": slc,
    "Math.Acos": acos_,
    "Math.Asin": asin_,
    "Math.Atan": lambda x: deg(math.atan(x)),
    "Math.Atan2": lambda y, x: deg(math.atan2(y, x)),
    "Math.Average": average,
    "Math.Ceiling": lambda x: float(math.ceil(x)),
    "Math.Floor": lambda x: float(math.floor(x)),
    "Math.Exp": lambda x: finite_or_refuse(lambda: math.exp(x)),
    "Math.Log": lambda x: logchk(math.log, x),
    "Math.Log10": lambda x: logchk(math.log10, x),
    "Math.Round": rnd,
    "Math.Sign": lambda x: float((x > 0) - (x < 0)),
    "Math.Clamp": clamp,
    "Math.Pi": lambda: math.pi,
    "Math.E": lambda: math.e,
    "Math.GoldenRatio": lambda: (1 + math.sqrt(5)) / 2,
    "Math.Cosh": lambda x: finite_or_refuse(lambda: math.cosh(x)),
    "Math.Sinh": lambda x: finite_or_refuse(lambda: math.sinh(x)),
    "Math.Tanh": lambda x: math.tanh(x),
    "Math.Range": rng,
    "String.Concat": lambda *a: "".join(a),
    "String.Contains": lambda t, p: p in t,
    "String.EndsWith": lambda t, p: t.endswith(p),
    "String.StartsWith": lambda t, p: t.startswith(p),
    "String.Join": sjoin,
    "String.Length": lambda t: len(t.encode("utf-8")),
    "String.Replace": sreplace,
    "String.Split": ssplit,
}


def run(node, args):
    """the oracle of a node: type and arity checks from the spec table, then the closed form. Raises Refuse(message without the node prefix)."""
    ports, var, _ = SPEC[node]
    if not var and len(args) != len(ports):
        raise Refuse("expects %d inputs, got %d" % (len(ports), len(args)))
    for i, a in enumerate(args):
        name, t = ports[0] if var else ports[i]
        if not accepts(t, a):
            raise Refuse("input '%s' expects %s" % (name, t))
    return ORACLE[node](*args)


# ---------------------------------------------------------------------------------------------------------------- lacing
def tuples(mode, lens):
    if any(n == 0 for n in lens):
        return []
    if mode == "cross":
        return [list(t) for t in itertools.product(*[range(n) for n in lens])]
    if mode == "shortest":
        n = min(lens)
    elif mode == "longest":
        n = max(lens)
    else:  # auto: length-1 lists repeat their one item, the others pair as shortest
        rest = [x for x in lens if x != 1]
        n = min(rest) if rest else 1
    return [[min(i, m - 1) for m in lens] for i in range(n)]


def nest(vals, dims):
    if len(dims) <= 1:
        return vals
    step = len(vals) // dims[0]
    return [nest(vals[i * step:(i + 1) * step], dims[1:]) for i in range(dims[0])]


def laced(node, args, mode):
    ports, var, _ = SPEC[node]
    if not var and len(args) != len(ports):
        return run(node, args)
    pos = [i for i, a in enumerate(args) if isinstance(a, list) and (ports[0] if var else ports[i])[1] not in ("list", "any")]
    if not pos:
        return run(node, args)
    lens = [len(args[i]) for i in pos]
    outs = []
    for t in tuples(mode, lens):
        call = list(args)
        for j, i in enumerate(pos):
            call[i] = args[i][t[j]]
        outs.append(run(node, call))
    if mode != "cross":
        return outs
    if not outs:
        return []
    return nest(outs, lens)


MODES = {"auto": 0, "shortest": 1, "longest": 2, "cross": 3}


# ---------------------------------------------------------------------------------------------------------------- case tables
CASES = []  # dict(key, clause, label, kind, node, args, expect, tol, mode)


def jd(v):
    return json.dumps(v, ensure_ascii=True, allow_nan=True)


def tol_for(v):
    if isinstance(v, float):
        return 1e-12 * abs(v)
    return 0.0


def add_ok(key, node, args, clause="c2", label=None, mode=-1, tol=None, bits=False):
    v = laced(node, args, [m for m, i in MODES.items() if i == mode][0]) if mode >= 0 else run(node, args)
    t = tol if tol is not None else (tol_for(v) if not isinstance(v, (list, dict)) else 1e-12)
    CASES.append(dict(key=key, clause=clause, label=label or ("%s %s" % (node, jd(args)))[:70], kind="okbits" if bits else "ok", node=node, args=jd(args), expect=jd(v), tol=t, mode=mode))


def add_err(key, node, args, clause, label=None, mode=-1):
    try:
        if mode >= 0:
            laced(node, args, [m for m, i in MODES.items() if i == mode][0])
        else:
            run(node, args)
    except Refuse as e:
        CASES.append(dict(key=key, clause=clause, label=label or ("%s refuses %s" % (node, jd(args)))[:70], kind="err", node=node, args=jd(args), expect="%s: %s" % (node, e.args[0]), tol=0.0, mode=mode))
        return
    raise SystemExit("oracle accepted a case meant to be refused: %s %s" % (node, args))


def add_len(key, node, args, clause, label):
    v = run(node, args)
    CASES.append(dict(key=key, clause=clause, label=label, kind="len", node=node, args=jd(args), expect=jd(len(v)), tol=0.0, mode=-1))


def wrong_value(t):
    return {"bool": 1, "number": "x", "int": "x", "string": 5, "list": 5, "dictionary": 5}[t]


def standard(key, node, sample, clause_domain="c4"):
    """c1 declared ports; c3 wrong-typed inputs and a wrong input count, built from the spec table and one valid sample argument list"""
    CASES.append(dict(key=key, clause="c1", label="declared ports of " + node, kind="describe", node=node, args="[]", expect=describe(node), tol=0.0, mode=-1))
    ports, var, _ = SPEC[node]
    for i, (name, t) in enumerate(ports):
        if t == "any":
            continue
        bad = list(sample)
        bad[i] = wrong_value(t)
        add_err(key, node, bad, "c3", "%s input %s is not %s" % (node, name, t))
        if t == "int":
            bad = list(sample)
            bad[i] = 1000000000000002.0
            add_err(key, node, bad, "c3", "%s input %s is above 1e15" % (node, name))
            bad = list(sample)
            bad[i] = 1.5
            add_err(key, node, bad, "c3", "%s input %s has a fraction" % (node, name))
        if t in ("number", "int"):
            for odd in (NAN, INF, -INF):
                bad = list(sample)
                bad[i] = odd
                add_err(key, node, bad, "c3", "%s input %s is %s" % (node, name, jd(odd)))
    if not var:
        add_err(key, node, list(sample) + [0], "c3", node + " with one input too many")
        if ports:
            add_err(key, node, list(sample)[:-1], "c3", node + " with one input too few")


NODES = []  # (row suffix, node, definition, domain text or None, rest)


def node(sfx, name, sample, definition, oks, domain=None, errs=(), rest=None):
    key = name
    standard(key, name, sample)
    for a in oks:
        add_ok(key, name, a)
    for a in errs:
        add_err(key, name, a, "c4")
    NODES.append((sfx, name, definition, domain, rest))


# ---- list nodes
node("1379", "List.Create", [1, 2], "gives a list of its inputs in order, any number of them (also none), each input kept as one item whatever its type",
     [[], [1], [1, "a", True, None, [2], {"k": 1}], [[1, 2], [3]], [None, None]])
node("1380", "List.AddItemToEnd", [[1], 2], "gives the list with the item appended as one new last item (a list item stays one item)",
     [[[1, 2], 3], [[], "x"], [[1], [2, 3]], [[1], None], [[[1]], [[1]]]])
node("1381", "List.AddItemToFront", [1, [2]], "gives the list with the item put in front as one new first item (a list item stays one item)",
     [[3, [1, 2]], [None, []], [[9], [1]], ["a", ["b"]]])
node("1382", "List.AllIndicesOf", [[1], 1], "gives the ascending indices of every item equal to the given item, by structural equality of kind and content (1 is not true, \"1\" is not 1, [1] equals [1]); an empty list when none",
     [[[1, 2, 1, 3, 1], 1], [[1, 2], 5], [[], 1], [[[1], [1], 2], [1]], [[1, True, "1"], 1], [[None, 1, None], None], [[1.0, 1], 1], [[True, 1], True]])
node("1383", "List.AllTrue", [[True]], "is true when every item is the boolean true, and true for an empty list; an item that is not a boolean is refused naming its index",
     [[[True, True]], [[True, False]], [[]], [[False]], [[False, True]], [[True]]], "an item that is not a boolean",
     [[[True, 1]], [[None]], [[True, True, "x"]]])
node("1384", "List.AnyTrue", [[True]], "is true when at least one item is the boolean true, and false for an empty list; an item that is not a boolean is refused naming its index",
     [[[False, True]], [[False, False]], [[]], [[True]], [[True, False]], [[False]]], "an item that is not a boolean",
     [[[False, "x"]], [[0]], [[True, 1]]])
node("1385", "List.Chop", [[1], [1]], "cuts the list into consecutive sublists, taking the lengths in turn and starting again from the first length when they run out; the last sublist may be shorter; an empty list gives an empty list",
     [[[1, 2, 3, 4, 5], [2]], [[1, 2, 3, 4, 5, 6], [1, 2]], [[], [2]], [[1, 2], [5]], [[1, 2, 3], [1, 1, 1, 1]], [[1, 2, 3, 4, 5, 6], [1, 2, 3]], [[1, 2, 3], [1]], [[1, 2, 3, 4], [3, 1]]],
     "a length list that is empty, or holds a length that is not a whole number of at least 1", [[[1, 2], []], [[1, 2], [0]], [[1, 2], [-1]], [[1, 2], [1.5]], [[1, 2], ["a"]], [[1, 2], [1, 0]]])
node("1388", "List.Contains", [[1], 1], "is true when some item equals the given item by structural equality",
     [[[1, 2, 3], 2], [[1, 2, 3], 4], [[], 1], [[[1, 2]], [1, 2]], [[1], True], [["a"], "a"], [[None], None], [[1, 2], None], [[["a"]], "a"]])
node("1389", "List.Count", [[1]], "gives the number of items of the list at its top level", [[[]], [[1, 2, 3]], [[[1, 2], [3]]], [[None]]])
node("1391", "List.DropItems", [[1], 1], "removes the first amount items, or the last |amount| items when amount is negative; an amount larger than the list leaves an empty list",
     [[[1, 2, 3, 4], 2], [[1, 2, 3, 4], 0], [[1, 2, 3, 4], 4], [[1, 2, 3, 4], 10], [[1, 2, 3, 4], -1], [[1, 2, 3, 4], -4], [[1, 2, 3, 4], -9], [[], 3], [[], -3], [[1], 1], [[1], -1]])
node("1393", "List.Equals", [1, 1], "is true when the two inputs, of any kind, are structurally equal: same kind, same content, lists and dictionaries item by item in order (dictionary key order counts), numbers exactly",
     [[1, 1], [1, 2], [1, True], [[1, [2]], [1, [2]]], [[1, 2], [2, 1]], [{"a": 1, "b": 2}, {"a": 1, "b": 2}], [{"a": 1, "b": 2}, {"b": 2, "a": 1}], [{"a": 1}, {"a": 2}], [{"a": 1}, {"b": 1}],
      ["a", "a"], ["a", "A"], [None, None], [None, 0], [[], []], [[], None], ["1", 1], [0.30000000000000004, 0.3], [[1, 2], [1, 2, 3]], [True, True], [True, False], [[1], 1]])
node("1395", "List.FirstItem", [[1]], "gives the first item of the list; an empty list is refused", [[[5, 6]], [[[1], 2]], [[None]], [["a"]]], "an empty list", [[[]]])
node("1403", "List.LastItem", [[1]], "gives the last item of the list; an empty list is refused", [[[5, 6]], [[1, [2]]], [[None]], [["a"]]], "an empty list", [[[]]])
DEEP = [1, [2, [3, [4]]]]
node("1396", "List.Flatten", [[1], 1], "removes nesting: amount levels of lists are replaced by their items, amount -1 removes all levels, 0 changes nothing; empty lists inside vanish",
     [[DEEP, -1], [DEEP, 0], [DEEP, 1], [DEEP, 2], [DEEP, 9], [[], -1], [[[], [1]], -1], [[[[]]], -1], [[[[]]], 1], [[1, 2], 1]], "an amount below -1", [[DEEP, -2]])
node("1397", "List.GetItemAtIndex", [[1], 0], "gives the item at the index, counting from 0, or from the end when the index is negative (-1 is the last item); an index outside the list is refused",
     [[[10, 20, 30], 0], [[10, 20, 30], 2], [[10, 20, 30], -1], [[10, 20, 30], -3], [[[1], 2], 0]], "an index at or past the length, or before minus the length",
     [[[10, 20, 30], 3], [[10, 20, 30], -4], [[], 0], [[], -1]])
node("1400", "List.Insert", [[1], 1, 0], "gives the list with the item inserted so that it ends up at the index (0 puts it first, the length puts it last); a list item stays one item",
     [[[1, 2], 9, 0], [[1, 2], 9, 1], [[1, 2], 9, 2], [[], "x", 0], [[1], [7], 0]], "an index below 0 or above the length", [[[1, 2], 9, 3], [[1, 2], 9, -1], [[], 9, 1]])
node("1402", "List.Join", [[[1]]], "concatenates the lists held in the input list into one list, one level only",
     [[[[1], [2, 3], []]], [[]], [[[[1]], [2]]], [[[1, 2]]], [[[], []]]], "an item that is not a list", [[[[1], 2]], [[None]], [[[1], [2], "x"]]])
node("1405", "List.MaximumItem", [[1]], "gives the largest of a list of numbers; an empty list or an item that is not a number is refused",
     [[[3, 9, 2]], [[-5, -2]], [[4]], [[1.5, 1.25]], [[2, 2]], [[9, 3, 2]], [[2, 3, 9]], [[1e300, 1e299]]], "an empty list, an item that is not a finite number", [[[]], [[1, "a"]], [[True]], [[1, [2]]], [[1, NAN]], [[INF]]])
node("1406", "List.MinimumItem", [[1]], "gives the smallest of a list of numbers; an empty list or an item that is not a number is refused",
     [[[3, 9, 2]], [[-5, -2]], [[4]], [[1.5, 1.25]], [[2, 2]], [[2, 3, 9]], [[9, 3, 2]], [[-1e300, -1e299]]], "an empty list, an item that is not a finite number", [[[]], [[1, "a"]], [[True]], [[1, [2]]], [[1, NAN]], [[-INF]]])
node("1410", "List.RemoveItemAtIndex", [[1], [0]], "gives the list without the items at the listed indices (repeats are harmless, order is kept)",
     [[["a", "b", "c", "d"], [1, 3]], [[1, 2, 3], []], [[1, 2, 3], [0, 0]], [[1, 2, 3], [2, 1, 0]], [[1, 2], [1]], [[1, 2], [0]]], "an index that is not a whole number from 0 to length - 1",
     [[[1, 2], [2]], [[1, 2], [-1]], [[1, 2], [1.5]], [[1, 2], ["a"]], [[], [0]]])
node("1414", "List.Reverse", [[1]], "gives the items in reverse order", [[[1, 2, 3]], [[]], [[1]], [[[1, 2], 3]], [["a", "b"]]])
node("1416", "List.SetDifference", [[1], [1]], "gives the distinct items of the first list, in order of first appearance, that do not occur in the second (structural equality)",
     [[[1, 2, 3, 2, 4], [2]], [[1, 1], []], [[], [1]], [[[1], [2]], [[2]]], [[1, "1"], [1]], [[1, 2], [1, 2]], [[3, 1, 3], [5]]])
node("1417", "List.SetIntersection", [[1], [1]], "gives the distinct items of the first list, in order of first appearance, that also occur in the second (structural equality)",
     [[[1, 2, 3, 2], [2, 3, 3, 9]], [[1], [2]], [[2, 2], [2]], [[], [1]], [[[1]], [[1]]], [[3, 1, 2], [1, 2, 3]], [[1, "1"], ["1"]]])
node("1418", "List.SetUnion", [[1], [1]], "gives the distinct items of the first list followed by the distinct items of the second that are not yet there, in order of first appearance",
     [[[1, 2], [2, 3]], [[1, 1], [1]], [[], []], [[3, 1], [2, 1]], [[[1]], [[1], [2]]], [[1], [True, 1]]])
node("1419", "List.ShiftIndices", [[1], 1], "moves every item amount places toward the end, wrapping around (negative amounts move toward the start); an empty list stays empty",
     [[[1, 2, 3, 4], 1], [[1, 2, 3, 4], -1], [[1, 2, 3, 4], 4], [[1, 2, 3, 4], 5], [[1, 2, 3, 4], -5], [[1, 2, 3, 4], 0], [[], 3], [[1], 7], [[1, 2, 3, 4], 2], [[1, 2, 3, 4], -2]])
node("1420", "List.Sort", [[1]], "gives the items in ascending order: numbers by value, strings by their UTF-8 bytes (capitals before lower case), equal items keeping their order (checked with 0.0 and -0.0, which compare equal but have different signs); mixed kinds are refused",
     [[[3, 1, 2]], [[2, -1, 2, 0.5]], [["b", "a", "B"]], [["b", "ab", "a", ""]], [[]], [[1]], [["é", "z"]]], "items that are not all numbers or all strings",
     [[[1, "a"]], [[True, False]], [[[1]]], [[None]], [[1, NAN]], [[INF]], [["a", 1]]])
node("1427", "List.UniqueItems", [[1]], "gives the items without repeats (structural equality), each kept at its first appearance",
     [[[1, 2, 1, 3, 2]], [[]], [[[1], [1], [2]]], [[1, "1", True, 1]], [[None, None]], [[1]], [[{"a": 1}, {"a": 1}]]])
LST = list(range(10))
node("1429", "List.Slice", [[1], 0, 1, 1], "gives the items from start up to but not including end, taking every step-th one; a negative start or end counts from the end and both are clamped to the list; start at or past end gives an empty list",
     [[LST, 2, 5, 1], [LST, 0, 10, 3], [LST, -3, 10, 1], [LST, 0, -2, 1], [LST, 5, 2, 1], [LST, -20, 3, 1], [LST, 2, 100, 4], [LST, 0, 10, 1], [[], 0, 1, 1], [LST, 3, 3, 1], [LST, 9, 10, 5], [LST, 0, 0, 1], [LST, 0, -10, 1], [LST, 0, -11, 1], [LST, -10, 3, 1], [LST, -11, 3, 1], [LST, -1, 10, 1], [LST, 0, -1, 1], [LST, -1, -1, 1], [LST, -2, -1, 1], [LST, 8, -1, 1], [LST, -1, 100, 2]],
     "a step below 1", [[LST, 0, 1, 0], [LST, 0, 1, -1]])

add_ok("List.DropItems", "List.DropItems", [[1, 2, 3], 1e15], "c2", "amount 1e15 is a whole number")
add_ok("List.DropItems", "List.DropItems", [[1, 2, 3], -1e15], "c2", "amount -1e15 is a whole number")

# stability pinned with signed zeros: 0.0 and -0.0 are equal as numbers, so only their order shows whether equal items kept their place;
# 40 items so that an unstable library sort (which switches from insertion sort above 16 items) is exercised
ZS = [0.0 if (i * 7 + i // 3) % 3 else -0.0 for i in range(40)]
ZS[5], ZS[17], ZS[30] = 2.0, -1.0, 1.0
add_ok("List.Sort", "List.Sort", [ZS], "c2", "40 items with +0 and -0 keep their order", bits=True)
add_ok("List.Sort", "List.Sort", [[0.0, -0.0, 0.0, -0.0, 0.0]], "c2", "five zeros of both signs keep their order", bits=True)
add_ok("List.Sort", "List.Sort", [[-0.0, 0.0, -1.0, 0.0, -0.0]], "c2", "zeros of both signs after a smaller item keep their order", bits=True)

# ---- math nodes
node("1438", "Math.Acos", [0.5], "gives the angle in degrees, from 0 to 180, whose cosine is the input, which must be from -1 to 1",
     [[1], [-1], [0], [0.5], [-0.5], [0.8], [0.9999999], [-0.9999999]], "an input outside -1 to 1", [[1.0000001], [-1.0000001], [2]])
node("1439", "Math.Asin", [0.5], "gives the angle in degrees, from -90 to 90, whose sine is the input, which must be from -1 to 1",
     [[1], [-1], [0], [0.5], [-0.5], [0.8], [0.9999999], [-0.9999999]], "an input outside -1 to 1", [[1.0000001], [-1.0000001], [-2]])
node("1440", "Math.Atan", [1], "gives the angle in degrees, from -90 to 90 inclusive, whose tangent is the input (in double arithmetic the ends themselves are reached for inputs of about 1e16 and more)",
     [[0], [1], [-1], [1e10], [-1e10], [1.7320508075688772], [0.001], [-3.5], [1e15], [-1e15], [1e16], [-1e16], [1e300], [-1e300]])
node("1441", "Math.Atan2", [1, 1], "gives the direction in degrees, from -180 to 180, of the point (x, y) seen from the origin, measured from the positive x axis (0 for a point on it, 180 for the negative axis, 0 for the origin)",
     [[1, 1], [1, -1], [-1, -1], [-1, 1], [0, 1], [0, -1], [1, 0], [-1, 0], [0, 0], [0, -0.0], [3, 4], [-4, -3]])
node("1442", "Math.Average", [[1]], "gives the sum of the numbers divided by their count; an empty list or an item that is not a number is refused",
     [[[1, 2, 3, 4]], [[5]], [[-1, 1]], [[0.1, 0.2, 0.3]], [[10, 20]], [[-2.5, -3.5]]], "an empty list, an item that is not a number", [[[]], [[1, "a"]], [[True]], [[None, 1]], [[1, INF]]])
node("1443", "Math.Ceiling", [1.5], "gives the smallest whole number not below the input", [[1.2], [-1.2], [3], [-0.5], [2.0000001], [0.0], [-2.9999999], [123456.5]])
node("1448", "Math.Floor", [1.5], "gives the largest whole number not above the input", [[1.8], [-1.2], [-3], [0.9999999], [0.0], [-0.0000001], [2.5], [-2.5]])
node("1446", "Math.Exp", [1], "gives e raised to the input; a result too large to be a finite number is refused",
     [[0], [1], [-1], [2.5], [700], [-700], [0.5], [709]], "a result that is not finite", [[710], [1000]])
node("1449", "Math.Log", [1], "gives the natural logarithm of the input, which must be greater than 0",
     [[1], [2.718281828459045], [10], [0.5], [1e-300], [1e300], [2]], "an input of 0 or less", [[0], [-1], [-1e-300]])
node("1450", "Math.Log10", [1], "gives the base ten logarithm of the input, which must be greater than 0",
     [[1], [1000], [0.001], [2], [1e-300], [1e300], [50]], "an input of 0 or less", [[0], [-5], [-1e-300]])
node("1458", "Math.Round", [1.5, 0], "rounds to the given number of decimal digits (0 to 15), halves going away from zero, judged on the exact value of the input (so 2.675, which is a little below the half, goes to 2.67) as long as the input times ten to the digits stays below 9e15",
     [[2.675, 2], [-2.675, 2], [1.115, 2], [0.15, 1], [-0.15, 1], [1.005, 2], [0.285, 2], [0.125, 2], [1.25, 1], [-1.25, 1], [2.5, 0], [-2.5, 0], [2.4, 0], [0.125, 2], [-0.125, 2], [3.14159, 3], [1234.5678, 1], [1234.5678, 0], [0.5, 0], [-0.5, 0], [1.5, 15], [0.4999, 0], [1.25, 1], [1.35, 1], [-1.25, 1], [7, 3], [0.0625, 3]],
     "a digits input below 0 or above 15", [[1.5, -1], [1.5, 16], [1.5, 100]],
     rest="inputs whose magnitude times ten to the digits reaches 9e15, where the scaled product is no longer exact in double arithmetic; ")
node("1459", "Math.Sign", [1], "gives 1 for a positive input, -1 for a negative one and 0 for zero", [[5], [-0.001], [0], [-0.0], [1e-300], [-1e300]])
node("1464", "Math.Clamp", [1, 0, 2], "gives the input limited to the range from low to high: low below it, high above it, the input itself in between; low must not exceed high",
     [[5, 0, 10], [-5, 0, 10], [15, 0, 10], [0, 0, 10], [10, 0, 10], [3, 3, 3], [4, 3, 3], [2, 3, 3], [-1.5, -2, -1], [-3, -2, -1], [0, -2, -1]], "low above high", [[1, 5, 4], [1, 0.0001, 0], [5, 4, 3]])
node("1465", "Math.Pi", [], "gives the constant pi, the ratio of the circumference of a circle to its diameter", [[]])
node("1466", "Math.E", [], "gives Euler's number, the base of the natural logarithm", [[]])
node("1467", "Math.GoldenRatio", [], "gives the golden ratio (1 + sqrt 5) / 2", [[]])
node("1468", "Math.Cosh", [1], "gives the hyperbolic cosine of the input; a result too large to be a finite number is refused",
     [[0], [1], [-2], [710], [0.5], [-710]], "a result that is not finite", [[711], [-711], [1000]])
node("1469", "Math.Sinh", [1], "gives the hyperbolic sine of the input; a result too large to be a finite number is refused",
     [[0], [1], [-1], [710], [-710], [0.5]], "a result that is not finite", [[711], [-711], [1000]])
node("1470", "Math.Tanh", [1], "gives the hyperbolic tangent of the input, always between -1 and 1", [[0], [1], [-1], [20], [-20], [1000], [-1000], [0.5]])
node("1471", "Math.Range", [0, 1, 1], "gives the numbers start, start + step, start + 2 step, ... as long as they do not pass end (below end for a positive step, above for a negative one), each worked out as start + i x step; an empty list when the step points away from end; at most 100000 numbers; a zero step is refused",
     [[0, 5, 1], [0, 5, 2], [5, 0, -1], [5, 0, 1], [0, 5, -1], [2, 2, 1], [0, 1, 0.25], [1, -1, -0.5], [0, 10, 3], [-3, 3, 2], [0, 0.99, 1], [10, 0, -5]],
     "a zero step, or more than 100000 numbers", [[0, 1, 0], [0, 100000, 1], [0, 1, 1e-6]])
add_len("Math.Range", "Math.Range", [0, 99999, 1], "c4", "exactly 100000 numbers are allowed")

# ---- text nodes
node("1506", "String.Concat", ["a"], "gives the inputs joined end to end in order, any number of strings (none gives the empty string)",
     [[], ["a"], ["a", "b", "c"], ["", ""], ["x", ""], ["é", "z"], ["a b", " c"]])
node("1507", "String.Contains", ["a", "a"], "is true when the part occurs anywhere in the text (the empty part always does); case matters",
     [["hello", "ell"], ["hello", ""], ["", ""], ["", "a"], ["hello", "helloo"], ["Hello", "hello"], ["abc", "c"], ["abc", "a"], ["abc", "abc"]])
node("1508", "String.EndsWith", ["a", "a"], "is true when the text ends with the part (the empty part always matches); case matters",
     [["hello", "llo"], ["hello", ""], ["hello", "hello"], ["hello", "xhello"], ["hello", "hell"], ["", ""], ["a", "ab"], ["hello", "LLO"], ["hello", "o"]])
node("1513", "String.StartsWith", ["a", "a"], "is true when the text starts with the part (the empty part always matches); case matters",
     [["hello", "he"], ["hello", ""], ["hello", "hello"], ["he", "hello"], ["hello", "ello"], ["", ""], ["hello", "hellp"], ["hello", "HE"], ["hello", "h"]])
node("1509", "String.Join", [",", ["a"]], "gives the strings of the list joined with the separator between neighbours; an item that is not a string is refused naming its index",
     [[",", ["a", "b", "c"]], [",", []], [",", ["a"]], ["", ["a", "b"]], [", ", ["x", "", "y"]], ["--", ["a", "b"]]], "an item that is not a string", [[",", ["a", 1]], [",", [1]], [",", [None, "a"]]])
node("1510", "String.Length", ["a"], "gives the number of bytes of the text as UTF-8 (so \"é\" has 2)", [[""], ["abc"], ["a b"], ["héllo"], ["日本"], ["\n\t"]])
node("1511", "String.Replace", ["a", "a", "b"], "replaces every non-overlapping occurrence of the from text, scanning left to right and not re-scanning the replacement; an empty from text is refused",
     [["hello world", "o", "0"], ["aaa", "aa", "b"], ["abc", "x", "y"], ["abc", "b", ""], ["", "a", "b"], ["abab", "ab", "ba"], ["aXbX", "X", "XX"], ["aaaa", "aa", "a"], ["abc", "abc", "z"]],
     "an empty from text", [["abc", "", "x"], ["", "", ""]])
node("1512", "String.Split", ["a", "a"], "cuts the text at every non-overlapping occurrence of the separator, scanning left to right, keeping empty pieces; a text without the separator gives one piece; an empty separator is refused",
     [["a,b,c", ","], ["a,,b", ","], ["", ","], [",a,", ","], ["abc", ","], ["a--b--c", "--"], ["aaa", "aa"], [",", ","]], "an empty separator", [["a", ""], ["", ""]])

# ---- lacing rows
LACING = [("1431", "auto", "Lacing: Auto", "Auto", "list inputs of length 1 repeat their one item; the other lists pair up item by item up to the shortest of them"),
          ("1432", "shortest", "Lacing: Shortest", "Shortest", "the lists pair up item by item up to the shortest list"),
          ("1433", "longest", "Lacing: Longest", "Longest", "the lists pair up item by item up to the longest list, a shorter list repeating its last item"),
          ("1434", "cross", "Lacing: Cross Product", "CrossProduct", "every item of every list is combined with every item of the others, the first list changing slowest, and the results nest once per laced list")]
LENS = [[3, 3], [2, 5], [5, 2], [1, 4], [4, 1], [4, 1, 3], [1, 1], [3], [0, 3], [3, 0], [2, 3, 2], [1, 1, 3], [1, 3, 1, 2], [2, 2, 2, 2], [1], [6, 4]]
for sfx, mode, key, camel, defn in LACING:
    CASES.append(dict(key=key, clause="c1", label="mode name", kind="describe", node="Math.Atan2", args="[]", expect=describe("Math.Atan2"), tol=0.0, mode=-1))
    for lens in LENS:
        CASES.append(dict(key=key, clause="c2", label="index tuples for lengths %s" % lens, kind="tuples", node=mode, args=jd(lens), expect=jd(tuples(mode, lens)), tol=0.0, mode=MODES[mode]))
    ATAN = [[[0, 1, 1, -1], [1, 1, -1, -1]], [[0, 1], [1, 1, -1]], [[1], [1, -1, 0]], [[1, -1, 0], [1]], [[0, 1, 0], 1], [1, [1, -1]], [[], [1, 2]], [[1, 2], []], [[1, 1, 0], [-1, 1, 0]]]
    for a in ATAN:
        add_ok(key, "Math.Atan2", a, "c3", "atan2 laced %s" % jd(a), mode=MODES[mode], tol=1e-12)
    CAT = [[["a", "b"], ["1", "2", "3"]], [["a", "b"], "-"], ["-", ["a", "b"]], [["a"], ["1", "2"], ["x", "y", "z"]], [["a", "b"], ["1"], ["x", "y"]], [["a", "b", "c"], ["1", "2"], ["x", "y", "z", "w"]], [["a", "b"], ["1", "2"], ["x", "y"]]]
    for a in CAT:
        add_ok(key, "String.Concat", a, "c3", "concat laced %s" % jd(a), mode=MODES[mode])
    add_ok(key, "List.Count", [[1, 2, 3]], "c4", "a list input is not laced", mode=MODES[mode])
    add_ok(key, "String.Concat", [], "c4", "no input is not laced", mode=MODES[mode])
    add_ok(key, "List.Contains", [[[1, 2], [3]], [1, 2]], "c4", "an any input given a list is not laced (Contains)", mode=MODES[mode])
    add_ok(key, "List.Contains", [[[1, 2], [3]], [4, 5]], "c4", "an any input given a list is not laced (Contains, no match)", mode=MODES[mode])
    add_ok(key, "List.AddItemToEnd", [[1], [2, 3]], "c4", "an any input given a list stays one item (AddItemToEnd)", mode=MODES[mode])
    add_ok(key, "List.Equals", [[1, 2], [1, 2]], "c4", "two any inputs given lists are compared as lists (Equals)", mode=MODES[mode])
    add_ok(key, "List.Equals", [[1, 2], [1, 3]], "c4", "two any inputs given different lists (Equals)", mode=MODES[mode])
    add_err(key, "Math.Atan2", [[1, "x"], [1, 2]], "c5", "an item of the wrong type refuses the call", mode=MODES[mode])
    add_err(key, "Math.Atan2", [[1, 2], "q"], "c5", "a wrong scalar refuses the call", mode=MODES[mode])
    CASES.append(dict(key=key, clause="c5", label="an unknown node is refused laced", kind="err", node="No.Such", args="[[1, 2]]", expect="No.Such: no such node", tol=0.0, mode=MODES[mode]))
    CASES.append(dict(key=key, clause="c5", label="an unknown node is refused", kind="err", node="No.Such", args="[[1, 2]]", expect="No.Such: no such node", tol=0.0, mode=-1))
    add_err(key, "Math.Atan2", [[1, 2]], "c5", "a laced call with one input too few", mode=MODES[mode])
    add_err(key, "Math.Atan2", [[1, 2], [3, 4], [5]], "c5", "a laced call with one input too many", mode=MODES[mode])
LAC_DEFS = {k: (s, c, d) for s, m, k, c, d in LACING}

# ---------------------------------------------------------------------------------------------------------------- emit
def camel(name):
    return "".join(p[:1].upper() + p[1:] for p in name.replace(".", " ").replace(":", " ").split())


def cpp_str(s):
    # raw string literal with a delimiter that cannot occur in the text
    return 'R"D8(%s)D8"' % s


def row_table():
    rows = []
    for sfx, name, defn, dom, rest in NODES:
        cl = sorted({c["clause"] for c in CASES if c["key"] == name})
        ports, var, out = SPEC[name]
        ct = {"c1": "the node exists in the node table with the declared inputs and output: " + describe(name),
              "c2": "closed form: it " + defn,
              "c3": "an input of another type than declared is refused with the message \"%s: input '<name>' expects <type>\" (for a number input also NaN and the infinities, for a whole-number input also a fraction)%s" % (name, "" if var else ", and a wrong count of inputs with \"%s: expects <n> inputs, got <m>\"" % name),
              "c4": "refused with the message \"%s: ...\" and no result: %s; the values on each side of the limit are pinned" % (name, dom)}
        rows.append(dict(id=P + sfx, key=name, node=name, test="FamCensusThirtyTwo" + camel(name), statement_core=defn, clauses=[(c, ct[c]) for c in cl], rest=rest, kind="node"))
    for sfx, mode, key, cm, defn in LACING:
        ct = {"c1": "the mode is applied to a node over lists, here Math.Atan2(y:number,x:number)->number",
              "c2": "index tuples for lists of different lengths (including 1, 0 and three or four lists): " + defn + "; an empty list gives no tuples",
              "c3": "applied to Math.Atan2 and String.Concat with list inputs, scalars repeating: the results equal the node applied tuple by tuple (nested once per laced list for the cross product)",
              "c4": "an input whose declared type is a list or any is not laced, and a call with nothing to lace is just the node call",
              "c5": "an item of the wrong type inside a laced list, a wrong count of inputs or an unknown node refuses the whole call with the node's own message"}
        rows.append(dict(id=P + sfx, key=key, node=key, test="FamCensusThirtyTwoLacing" + cm, statement_core=defn, clauses=[(c, ct[c]) for c in sorted({c["clause"] for c in CASES if c["key"] == key})], rest=None, kind="lacing", mode=mode))
    return rows


def emit():
    rows = row_table()
    D = []
    D.append("// GENERATED by tools/xo/family_harness/gen_censusthirtytwo.py - do not edit; regenerate with the script.")
    D.append("// Case tables of the census32 family (Dino 8 core nodes). Every expected value comes from the Python oracle of the generator.")
    D.append("#pragma once")
    D.append("")
    D.append('#include "../fam_censusthirtytwo_types.h"')
    D.append("")
    D.append("namespace fam_censusthirtytwo {")
    D.append("inline const Case k_cases[] = {")
    for c in CASES:
        lab = c["label"].replace("\\", "/").replace('"', "'").replace("\n", " ")
        lab = "".join(ch if 32 <= ord(ch) < 127 else "?" for ch in lab)
        D.append('    {"%s", "%s", "%s", "%s", "%s", %s, %s, %s, %d},' % (c["key"], c["clause"], lab, c["kind"], c["node"], cpp_str(c["args"]), cpp_str(c["expect"]), repr(float(c["tol"])), c["mode"]))
    D.append("};")
    D.append("inline const int k_case_count = %d;" % len(CASES))
    D.append("}  // namespace fam_censusthirtytwo")
    T = []
    T.append("// GENERATED by tools/xo/family_harness/gen_censusthirtytwo.py - do not edit; regenerate with the script.")
    T.append("// One registered test per Register row; each runs only the cases of its own node from data/fam_censusthirtytwo_data.h through fam_censusthirtytwo_support.h.")
    T.append('#include "data/fam_censusthirtytwo_data.h"')
    T.append('#include "fam_censusthirtytwo_support.h"')
    T.append('#include "test_registry.h"')
    T.append("")
    for r in rows:
        T.append("D8_EXTRA_TEST(%s) {" % r["test"])
        for c, _ in r["clauses"]:
            T.append("  // clause: %s %s" % (r["id"], c))
            T.append('  fam_censusthirtytwo::CheckClause("%s", "%s", "%s", fam_censusthirtytwo::k_cases, fam_censusthirtytwo::k_case_count);' % (r["id"], r["key"], c))
        T.append("}")
        T.append("")
    return "\n".join(D) + "\n", "\n".join(T), rows


def rows_json(rows, cases):
    out = []
    for r in rows:
        mine = [c for c in cases if c["key"] == r["key"]]
        groups = {}
        for c in mine:
            groups[c["clause"]] = groups.get(c["clause"], 0) + 1
        gtxt = ", ".join("%s %d" % (k, groups[k]) for k in sorted(groups))
        if r["kind"] == "node":
            op = "the core node " + r["node"] + " of the Dino 8 value model"
            stmt = "Dino 8 provides the core node %s in its own value model (null, bool, number, string, list, dictionary): declared as %s; it %s; it accepts only the declared input types and refuses the rest with a message naming the input." % (r["node"], describe(r["node"]), r["statement_core"])
            rest = (r["rest"] or "") + "equality of the results with the vendor program's node of the same name, its own port names and defaults, behaviour on nested lists and replication of its inputs, its handling of the cases refused here, and the node in the graph editor with its undo"
            oracle = "Python's own list, string and math library and the plain set and sequence definitions"
        else:
            op = "the Dino 8 lacing mode " + r["mode"]
            stmt = "Dino 8 provides the node lacing mode %s for its core nodes: %s; applied to a node, an input whose declared type is not list or any and that is given a list is laced and the others repeat." % (r["mode"], r["statement_core"])
            rest = "the vendor program's own lacing result for ragged and nested lists and for nodes with list inputs, its Auto rule, the lacing setting stored on a node in a saved graph and its menu entry, and equality with the vendor program"
            oracle = "itertools.product and index arithmetic in Python"
        out.append({
            "id": r["id"], "split_id": None, "test": "extra::" + r["test"], "program": "revit", "op": op, "statement": stmt,
            "corpus": "fam_censusthirtytwo_tests.cpp with data/fam_censusthirtytwo_data.h (gen_censusthirtytwo.py): %d cases in %d clause groups (%s)" % (len(mine), len(groups), gtxt),
            "tolerance": {"class": "TOLERANCE", "threshold": "numbers within 1e-12 relative of the closed form (1e-12 absolute inside lists), every other value, message and list exactly equal"},
            "clauses": [{"id": c, "text": t} for c, t in r["clauses"]],
            "rest": rest,
            "notes": "P2 census32 2026-12-30: test extra::%s in dino8-kernel/tests/extra/fam_censusthirtytwo_tests.cpp, tables from tools/xo/family_harness/gen_censusthirtytwo.py (oracle: %s); clauses %s all asserted; narrowed to %s, no claim of equality with the vendor program, remainder in an open SPLITB row" % (
                r["test"], oracle, ", ".join(c for c, _ in r["clauses"]), op),
        })
    for i, o in enumerate(out):
        o["split_id"] = "D8-REVIT-SPLITB-%d" % (8601 + i)
        o["notes"] = o["notes"].replace("an open SPLITB row", "open row " + o["split_id"])
    return out


def main():
    data, tests, rows = emit()
    outs = {
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censusthirtytwo_data.h"): data,
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censusthirtytwo_tests.cpp"): tests,
        os.path.join(ROOT, "tools", "xo", "family_harness", "censusthirtytwo_rows.json"): json.dumps(rows_json(rows, CASES), indent=1, ensure_ascii=False) + "\n",
    }
    bad = 0
    for p, txt in outs.items():
        if "--check" in sys.argv:
            if not os.path.exists(p) or open(p, encoding="utf-8").read() != txt:
                print("DIFFERS:", p)
                bad = 1
        else:
            os.makedirs(os.path.dirname(p), exist_ok=True)
            open(p, "w", encoding="utf-8", newline="\n").write(txt)
            print("wrote", os.path.relpath(p, ROOT))
    print("rows %d, cases %d" % (len(rows), len(CASES)))
    sys.exit(bad)


if __name__ == "__main__":
    main()
