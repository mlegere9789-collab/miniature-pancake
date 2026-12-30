#!/usr/bin/env python3
"""Oracle generator of the census14 family (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censusfourteen_data.h, dino8-kernel/tests/extra/fam_censusfourteen_tests.cpp and
tools/xo/family_harness/censusfourteen_rows.json. `--check` fails when a committed output differs.

Oracles (all outside the C++ under test): list slicing and means for the blur, itertools.groupby for repeated neighbours, collections.Counter for
the majority, python sets for the subset test, tuple comparison for path masks, exact Fraction arithmetic for the time split, and a rotation
construction (angles by atan2, circle centre from the normals at the tangent points) for the fillet.
"""
import itertools
import json
import math
import os
import sys
from collections import Counter
from fractions import Fraction

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))


def d(v):
    return repr(float(v))


def q(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


def items(xs):
    return "{" + ", ".join(q(x) for x in xs) + "}"


def ints(xs):
    return "{" + ", ".join(str(x) for x in xs) + "}"


def dbls(xs):
    return "{" + ", ".join(d(x) for x in xs) + "}"


def b(x):
    return "true" if x else "false"


def mat(m):
    return "{" + ", ".join(dbls(r) for r in m) + "}"


OUT = {}

# ---------------------------------------------------------------- 0001 swap rows
M3 = [[1.0, 2.0], [3.0, 4.0], [5.0, 6.0]]


def swap_oracle(m, i, j):
    idx = list(range(len(m)))
    idx[i], idx[j] = j, i
    return [list(m[k]) for k in idx]


swap = []
for lab, m, i, j, cl in [
    ("first and last of three", M3, 0, 2, "c1"), ("order of the indices does not matter", M3, 2, 0, "c1"), ("adjacent rows", M3, 1, 2, "c1"),
    ("a row of one number each", [[7.0], [8.0]], 0, 1, "c1"), ("rows of different length move whole", [[1.0, 2.0, 3.0], [9.0], [4.0, 5.0]], 0, 1, "c1"),
    ("the same row twice", M3, 1, 1, "c2"), ("a one row matrix with the row twice", [[4.0, 5.0]], 0, 0, "c2"),
]:
    swap.append((lab, cl, m, i, j, False, swap_oracle(m, i, j)))
for lab, m, i, j in [("negative first index", M3, -1, 1), ("negative second index", M3, 1, -1), ("first index equal to the row count", M3, 3, 0),
                     ("second index equal to the row count", M3, 0, 3), ("an empty matrix", [], 0, 0), ("far out of range", M3, 100, 2)]:
    swap.append((lab, "c3", m, i, j, True, [list(r) for r in m]))
OUT["k_swap"] = ("MatCase", [f'{{{q(l)}, {q(c)}, {mat(m)}, {i}, {j}, {b(r)}, {mat(w)}}}' for l, c, m, i, j, r, w in swap])

# ---------------------------------------------------------------- 0005 blur numbers
def blur_oracle(v, r):
    out = []
    for i in range(len(v)):
        w = v[max(0, i - r): i + r + 1]
        out.append(math.fsum(w) / len(w))
    return out


blur = []
for lab, v, r, cl in [
    ("radius 1 in the interior", [0.0, 3.0, 6.0, 9.0, 12.0], 1, "c1"), ("radius 1 uneven numbers", [1.0, 5.0, -2.0, 8.0, 4.0, 0.5], 1, "c1"),
    ("radius 2", [10.0, 0.0, 10.0, 0.0, 10.0, 0.0, 10.0], 2, "c1"),
    ("the ends use only the places that exist", [4.0, 8.0, 12.0], 1, "c2"), ("a single number stays", [5.5], 1, "c2"), ("two numbers", [2.0, 6.0], 1, "c2"),
    ("radius 0 changes nothing", [1.0, -2.0, 3.5], 0, "c3"), ("a radius beyond the list gives the overall mean everywhere", [1.0, 2.0, 6.0], 5, "c3"),
    ("the largest int radius gives the overall mean everywhere", [1.0, 2.0, 6.0], 2147483647, "c3"), ("the largest int radius on a single number", [5.5], 2147483647, "c3"),
    ("an empty list gives an empty list", [], 2, "c3"), ("a constant list stays constant", [3.0, 3.0, 3.0, 3.0], 1, "c3"),
]:
    blur.append((lab, cl, v, r, False, blur_oracle(v, r), 1e-12))
for lab, v, r in [("negative radius", [1.0, 2.0], -1), ("negative radius on an empty list", [], -3), ("the most negative int radius", [1.0, 2.0], -2147483647 - 1)]:
    blur.append((lab, "c4", v, r, True, [], 1e-12))
OUT["k_blur"] = ("BlurCase", [f'{{{q(l)}, {q(c)}, {dbls(v)}, {r}, {b(rf)}, {dbls(w)}, {d(t)}}}' for l, c, v, r, rf, w, t in blur])

# ---------------------------------------------------------------- 0007 delete consecutive
def del_oracle(xs, closed):
    out = [k for k, _ in itertools.groupby(xs)]
    if closed and len(out) > 1 and out[0] == out[-1]:
        out = out[:-1]
    return out


dele = []
for lab, xs, closed, cl in [
    ("runs shrink to one item", ["a", "a", "b", "b", "b", "c"], False, "c1"), ("a long run at the end", ["x", "y", "y", "y", "y"], False, "c1"),
    ("no repeats changes nothing", ["a", "b", "c"], False, "c1"),
    ("a repeat that is not next to its twin stays", ["a", "b", "a", "a", "b"], False, "c2"), ("alternating items stay", ["p", "q", "p", "q"], False, "c2"),
    ("text compares by content, case counts", ["A", "a", "a", "A", "A"], False, "c5"), ("an empty text is an item", ["", "", "z", ""], False, "c5"),
    ("closed: a last item equal to the first goes", ["a", "b", "a"], True, "c3"), ("closed: runs and wrap together", ["a", "a", "b", "b", "a", "a"], True, "c3"),
    ("closed: no wrap repeat, nothing extra goes", ["a", "b", "c"], True, "c3"), ("closed: all equal leaves one", ["k", "k", "k"], True, "c3"),
    ("open: first and last equal stay both", ["a", "b", "a"], False, "c3"),
    ("an empty list", [], False, "c4"), ("one item", ["only"], False, "c4"), ("one item closed", ["only"], True, "c4"), ("all equal open leaves one", ["k", "k", "k"], False, "c4"),
    ("two equal items closed leave one", ["m", "m"], True, "c4"), ("an empty list closed", [], True, "c4"),
]:
    dele.append((lab, cl, xs, closed, del_oracle(xs, closed)))
OUT["k_del"] = ("DelCase", [f'{{{q(l)}, {q(c)}, {items(x)}, {b(cz)}, {items(w)}}}' for l, c, x, cz, w in dele])

# ---------------------------------------------------------------- 0008 replace members
def repl_oracle(xs, idx, rp):
    out = list(xs)
    for i, r in zip(idx, rp):
        out[i] = r
    return out


repl = []
for lab, xs, idx, rp, cl in [
    ("one place", ["a", "b", "c"], [1], ["X"], "c1"), ("several places", ["a", "b", "c", "d"], [0, 3], ["P", "Q"], "c1"),
    ("places out of order", ["a", "b", "c", "d"], [2, 0], ["P", "Q"], "c1"), ("the last place", ["a", "b"], [1], ["z"], "c1"),
    ("a place named twice ends with the later item", ["a", "b", "c"], [1, 1], ["X", "Y"], "c2"), ("same item put back", ["a", "b"], [0, 1], ["a", "b"], "c2"),
    ("nothing to replace", ["a", "b"], [], [], "c4"), ("nothing to replace in an empty list", [], [], [], "c4"),
]:
    repl.append((lab, cl, xs, idx, rp, False, repl_oracle(xs, idx, rp)))
for lab, xs, idx, rp in [("fewer items than places", ["a", "b", "c"], [0, 1], ["X"]), ("more items than places", ["a", "b", "c"], [0], ["X", "Y"]),
                         ("a negative place", ["a", "b", "c"], [-1], ["X"]), ("a place equal to the length", ["a", "b", "c"], [3], ["X"]),
                         ("a late bad place leaves the earlier good ones unapplied", ["a", "b", "c"], [0, 9], ["X", "Y"]),
                         ("a place in an empty list", [], [0], ["X"])]:
    repl.append((lab, "c3", xs, idx, rp, True, list(xs)))
OUT["k_repl"] = ("ReplCase", [f'{{{q(l)}, {q(c)}, {items(x)}, {ints(i)}, {items(r)}, {b(rf)}, {items(w)}}}' for l, c, x, i, r, rf, w in repl])

# ---------------------------------------------------------------- 0009 set majority
def maj_oracle(xs):
    cnt = Counter(xs)
    top = max(cnt.values())
    return [x for x in xs if cnt[x] == top][0]


maj = []
for lab, xs, cl in [
    ("a clear winner", ["a", "b", "a", "c", "a"], "c1"), ("the winner is not the first item", ["x", "y", "y", "z", "y", "x"], "c1"),
    ("a winner of two out of three", ["p", "q", "q"], "c1"),
    ("a tie goes to the item that appears first", ["b", "a", "a", "b"], "c2"), ("a three way tie", ["m", "n", "o"], "c2"),
    ("a tie where the later item reached its count first", ["a", "b", "b", "a"], "c2"),
    ("case counts", ["A", "a", "a", "A", "a"], "c4"), ("one item", ["solo"], "c4"), ("an empty text can win", ["", "", "x"], "c4"),
]:
    maj.append((lab, cl, xs, False, maj_oracle(xs)))
maj.append(("an empty list has no majority", "c3", [], True, ""))
OUT["k_maj"] = ("MajCase", [f'{{{q(l)}, {q(c)}, {items(x)}, {b(r)}, {q(w)}}}' for l, c, x, r, w in maj])

# ---------------------------------------------------------------- 0010 sub set
sub = []
for lab, a, bb, cl in [
    ("inside", ["a", "b"], ["a", "b", "c"], "c1"), ("equal sets", ["a", "b"], ["b", "a"], "c1"), ("a single item", ["c"], ["a", "b", "c"], "c1"),
    ("an empty set is inside any set", [], ["a"], "c2"), ("an empty set is inside an empty set", [], [], "c2"),
    ("repeats and order do not matter", ["b", "b", "a"], ["a", "b", "b", "b"], "c2"), ("repeats only in the bigger set", ["a"], ["a", "a"], "c2"),
    ("one item missing", ["a", "z"], ["a", "b", "c"], "c3"), ("a bigger set is not inside a smaller one", ["a", "b", "c"], ["a", "b"], "c3"),
    ("a non empty set is not inside an empty set", ["a"], [], "c3"), ("case counts", ["A"], ["a"], "c3"), ("the missing item is the first one", ["z", "a"], ["a"], "c3"),
]:
    sub.append((lab, cl, a, bb, set(a) <= set(bb)))
OUT["k_sub"] = ("SubCase", [f'{{{q(l)}, {q(c)}, {items(a)}, {items(bb)}, {b(w)}}}' for l, c, a, bb, w in sub])

# ---------------------------------------------------------------- 0013 stream gate
gate = []
for lab, data, g, n, cl in [
    ("gate 0 of 2", ["a", "b"], 0, 2, "c1"), ("gate 1 of 2", ["a", "b"], 1, 2, "c1"), ("gate 2 of 4", ["x", "y", "z"], 2, 4, "c1"), ("the last output", ["q"], 3, 4, "c1"),
    ("a single output", ["k", "l"], 0, 1, "c1"), ("empty data goes nowhere", [], 1, 3, "c2"), ("repeats are kept", ["a", "a", "b"], 0, 2, "c2"),
]:
    want = [list(data) if i == g else [] for i in range(n)]
    gate.append((lab, cl, data, g, n, False, want))
for lab, data, g, n in [("a negative gate", ["a"], -1, 2), ("the gate equals the output count", ["a"], 2, 2), ("no outputs", ["a"], 0, 0), ("negative output count", ["a"], 0, -1),
                        ("a huge gate", ["a"], 1000, 3)]:
    gate.append((lab, "c3", data, g, n, True, []))
OUT["k_gate"] = ("GateCase", [f'{{{q(l)}, {q(c)}, {items(dt)}, {g}, {n}, {b(r)}, {{{", ".join(items(w) for w in ws)}}}}}' for l, c, dt, g, n, r, ws in gate])

# ---------------------------------------------------------------- 0011 split tree
def split_oracle(tree, mask):
    def match(p):
        return len(p) == len(mask) and all(m == -1 or m == x for m, x in zip(mask, p))
    return [i for i, (p, _) in enumerate(tree) if match(p)], [i for i, (p, _) in enumerate(tree) if not match(p)]


T1 = [([0], ["a"]), ([1], ["b", "c"]), ([2], []), ([0, 0], ["d"]), ([0, 1], ["e"]), ([1, 1], ["f", "g"])]
T2 = [([0, 0], ["a"]), ([0, 1], ["b"]), ([1, 0], ["c"]), ([1, 1], ["d"]), ([2, 1], ["e"]), ([0, 0, 0], ["f"])]
split = []
for lab, tree, mask, cl in [
    ("an exact one level path", T1, [1], "c1"), ("an exact two level path", T1, [0, 1], "c1"), ("a path that nothing has", T1, [7], "c1"), ("a branch with no items still matches", T1, [2], "c1"),
    ("any number at the first place", T2, [-1, 1], "c2"), ("any number at the last place", T2, [1, -1], "c2"), ("any number at every place", T2, [-1, -1], "c2"),
    ("any number at the first of one", T1, [-1], "c2"),
    ("a longer path does not match a shorter mask", T2, [0, 0], "c3"), ("a shorter path does not match a longer mask", T1, [0, 0, 0], "c3"),
    ("the empty mask matches only the empty path", T1 + [([], ["root"])], [], "c3"),
    ("order of the input is kept in both outputs", T2, [-1, 0], "c4"), ("an empty tree", [], [-1], "c5"), ("every branch in exactly one output", T2, [2, -1], "c4"),
]:
    mi, ri = split_oracle(tree, mask)
    split.append((lab, cl, tree, mask, mi, ri))


def tree_lit(t):
    return "{" + ", ".join(f"{{{ints(p)}, {items(i)}}}" for p, i in t) + "}"


OUT["k_split"] = ("SplitCase", [f'{{{q(l)}, {q(c)}, {tree_lit(t)}, {ints(m)}, {ints(mi)}, {ints(ri)}}}' for l, c, t, m, mi, ri in split])

# ---------------------------------------------------------------- 0004 smooth time
def time_oracle(h, m, s):
    t = Fraction(h) * 3600 + Fraction(m) * 60 + Fraction(s)
    days, rem = divmod(t, 86400)
    hh, rem = divmod(rem, 3600)
    mm, ss = divmod(rem, 60)
    return int(days), int(hh), int(mm), float(ss)


tm = []
for lab, h, m, s, cl in [
    ("whole parts in range", 13.0, 45.0, 30.0, "c1"), ("midnight", 0.0, 0.0, 0.0, "c1"), ("the last second of a day", 23.0, 59.0, 59.0, "c1"),
    ("fractional hours", 1.5, 0.0, 0.0, "c2"), ("fractional minutes", 0.0, 90.25, 0.0, "c2"), ("fractional seconds", 0.0, 0.0, 3661.5, "c2"), ("all three fractional", 0.25, 0.5, 0.25, "c2"),
    ("seconds carry into minutes", 0.0, 0.0, 75.0, "c3"), ("minutes carry into hours", 0.0, 125.0, 0.0, "c3"), ("hours carry into days", 49.0, 0.0, 0.0, "c3"),
    ("the carry reaches a full day exactly", 23.0, 59.0, 60.0, "c3"), ("all carry together", 47.0, 119.0, 3601.0, "c3"),
    ("the supported total exactly", 0.0, 0.0, 1e12, "c4"), ("a total just inside the limit", 0.0, 0.0, 999999999999.5, "c4"),
    ("a negative part cancelled by a positive one", 2.0, -30.0, 0.0, "c4"), ("a total of exactly zero from negative parts", 1.0, -60.0, 0.0, "c4"),
]:
    dd, hh, mm, ss = time_oracle(h, m, s)
    tm.append((lab, cl, h, m, s, False, dd, hh, mm, ss, 1e-9))
for lab, h, m, s in [("a negative total", -1.0, 0.0, 0.0), ("negative total from mixed parts", 1.0, -61.0, 0.0), ("not a number", float("nan"), 0.0, 0.0), ("beyond the supported total", 1e9, 0.0, 0.0), ("just beyond the supported total", 0.0, 0.0, 1000000000001.0), ("well beyond the supported total in seconds", 0.0, 0.0, 1.5e12)]:
    tm.append((lab, "c5", h, m, s, True, 0, 0, 0, 0.0, 1e-9))
def dn(x):
    return "std::numeric_limits<double>::quiet_NaN()" if x != x else d(x)
OUT["k_time"] = ("TimeCase", [f'{{{q(l)}, {q(c)}, {dn(h)}, {dn(m)}, {dn(s)}, {b(r)}, {dd}L, {hh}, {mm}, {d(ss)}, {d(t)}}}' for l, c, h, m, s, r, dd, hh, mm, ss, t in tm])

# ---------------------------------------------------------------- 0018 fillet distance
def fillet_oracle(a, bp, c, dist):
    ua = (a[0] - bp[0], a[1] - bp[1])
    uc = (c[0] - bp[0], c[1] - bp[1])
    ang_a = math.atan2(ua[1], ua[0])
    ang_c = math.atan2(uc[1], uc[0])
    theta = abs((ang_c - ang_a + math.pi) % (2 * math.pi) - math.pi)  # angle between the edges
    r = dist * math.tan(theta / 2)
    t1 = (bp[0] + dist * math.cos(ang_a), bp[1] + dist * math.sin(ang_a))
    t2 = (bp[0] + dist * math.cos(ang_c), bp[1] + dist * math.sin(ang_c))
    side = 1.0 if (ua[0] * uc[1] - ua[1] * uc[0]) > 0 else -1.0
    n = (-math.sin(ang_a) * side, math.cos(ang_a) * side)  # normal of the first edge towards the second
    centre = (t1[0] + r * n[0], t1[1] + r * n[1])
    return t1, t2, centre, r


def fillet_oracle_exact(a, bp, c, dist):
    """50 digit decimal arithmetic: unit vectors, then the circle through the tangent points from the normal at the first one"""
    from decimal import Decimal as D, getcontext
    getcontext().prec = 60
    ux, uy, vx, vy = D(a[0]) - D(bp[0]), D(a[1]) - D(bp[1]), D(c[0]) - D(bp[0]), D(c[1]) - D(bp[1])
    lu, lv = (ux * ux + uy * uy).sqrt(), (vx * vx + vy * vy).sqrt()
    ux, uy, vx, vy = ux / lu, uy / lu, vx / lv, vy / lv
    cross = ux * vy - uy * vx
    dot = ux * vx + uy * vy
    dd = D(dist)
    r = dd * (D(1) - dot) / abs(cross) if dot < 0 else dd * abs(cross) / (D(1) + dot)
    side = D(1) if cross > 0 else D(-1)
    t1 = (D(bp[0]) + dd * ux, D(bp[1]) + dd * uy)
    t2 = (D(bp[0]) + dd * vx, D(bp[1]) + dd * vy)
    cc = (t1[0] - side * r * uy, t1[1] + side * r * ux)
    return tuple(float(x) for x in t1), tuple(float(x) for x in t2), tuple(float(x) for x in cc), float(r)


fil = []
for lab, a, bp, c, dist, cls in [
    ("a right angle", (10.0, 0.0), (0.0, 0.0), (0.0, 10.0), 2.0, ("c1", "c2")), ("a right angle turning the other way", (10.0, 0.0), (0.0, 0.0), (0.0, -10.0), 3.0, ("c1", "c2")),
    ("a sixty degree corner", (8.0, 0.0), (0.0, 0.0), (4.0, 4.0 * math.sqrt(3.0)), 2.0, ("c1", "c2")), ("a one hundred and twenty degree corner", (8.0, 0.0), (0.0, 0.0), (-4.0, 4.0 * math.sqrt(3.0)), 2.5, ("c1", "c2")),
    ("unequal edge lengths", (20.0, 0.0), (0.0, 0.0), (0.0, 5.0), 4.0, ("c1", "c2")), ("an offset corner with slanted edges", (7.0, 3.0), (2.0, 1.0), (4.0, 9.0), 1.5, ("c1", "c2")),
    ("a very sharp corner", (10.0, 0.0), (0.0, 0.0), (10.0, 1.0), 1.0, ("c1", "c2")), ("a very open corner", (10.0, 0.0), (0.0, 0.0), (-10.0, 1.0), 1.0, ("c1", "c2")),
    ("the distance equals the shorter edge", (6.0, 0.0), (0.0, 0.0), (0.0, 10.0), 6.0, ("c1", "c2")),
    ("the distance equals the shorter edge, which is the second", (10.0, 0.0), (0.0, 0.0), (0.0, 6.0), 6.0, ("c1", "c2")),
]:
    t1, t2, cc, r = fillet_oracle(a, bp, c, dist)
    for cl in cls:
        fil.append((lab, cl, a, bp, c, dist, False, t1, t2, cc, r, 1e-10))
for lab, a, bp, c, dist in [("almost straight, still accepted", (10.0, 0.0), (0.0, 0.0), (-10.0, 5e-6), 1.0), ("almost straight the other way, still accepted", (10.0, 0.0), (0.0, 0.0), (-10.0, -5e-6), 1.0)]:
    t1, t2, cc, r = fillet_oracle_exact(a, bp, c, dist)
    for cl in ("c1", "c2"):
        fil.append((lab, cl, a, bp, c, dist, False, t1, t2, cc, r, 1e-6 if cl == "c2" else 1e-10))
for lab, a, bp, c, dist in [("tiny edges are still edges", (1e-10, 0.0), (0.0, 0.0), (0.0, 1e-10), 5e-11), ("a tiny second edge", (5.0, 0.0), (0.0, 0.0), (0.0, 1e-10), 1e-10)]:
    t1, t2, cc, r = fillet_oracle_exact(a, bp, c, dist)
    for cl in ("c1", "c2"):
        fil.append((lab, cl, a, bp, c, dist, False, t1, t2, cc, r, 1e-15))
for lab, a, bp, c, dist in [("an extremely sharp corner, compared by relative error 1e-12", (10.0, 0.0), (0.0, 0.0), (10.0, 1e-6), 1.0)]:
    t1, t2, cc, r = fillet_oracle_exact(a, bp, c, dist)
    for cl in ("c1", "c2"):
        fil.append((lab, cl, a, bp, c, dist, False, t1, t2, cc, r, -1e-12))
Z = (0.0, 0.0)
for lab, a, bp, c, dist in [("a first edge shorter than the length limit", (1e-13, 0.0), (0.0, 0.0), (0.0, 5.0), 1e-13), ("a second edge shorter than the length limit", (5.0, 0.0), (0.0, 0.0), (0.0, 1e-13), 1e-13),
                            ("almost straight, closer than the limit", (10.0, 0.0), (0.0, 0.0), (-10.0, 5e-9), 1.0),("distance above the shorter edge", (6.0, 0.0), (0.0, 0.0), (0.0, 10.0), 6.001), ("distance zero", (6.0, 0.0), (0.0, 0.0), (0.0, 10.0), 0.0),
                            ("negative distance", (6.0, 0.0), (0.0, 0.0), (0.0, 10.0), -1.0), ("the edges on one line, opposite ways", (6.0, 0.0), (0.0, 0.0), (-6.0, 0.0), 1.0),
                            ("the edges on one line, same way", (6.0, 0.0), (0.0, 0.0), (3.0, 0.0), 1.0), ("a zero length first edge", (0.0, 0.0), (0.0, 0.0), (0.0, 5.0), 1.0),
                            ("a zero length second edge", (5.0, 0.0), (0.0, 0.0), (0.0, 0.0), 1.0), ("distance above the shorter edge, other edge", (10.0, 0.0), (0.0, 0.0), (0.0, 4.0), 4.5)]:
    fil.append((lab, "c3", a, bp, c, dist, True, Z, Z, Z, 0.0, 1e-10))
def pt(p):
    return "{" + d(p[0]) + ", " + d(p[1]) + "}"
OUT["k_fil"] = ("FilletCase", [f'{{{q(l)}, {q(c)}, {pt(a)}, {pt(bp)}, {pt(cc)}, {d(dist)}, {b(r)}, {pt(t1)}, {pt(t2)}, {pt(ce)}, {d(rad)}, {d(t)}}}' for l, c, a, bp, cc, dist, r, t1, t2, ce, rad, t in fil])

# ---------------------------------------------------------------- rows
NS = "fam_censusfourteen"
ROWS = [
    dict(id="D8-GH-CENSUS-0001", test="FamCensusFourteenSwapRows", op="SwapRows", table="k_swap", fn="CheckSwap", groups=["c1", "c2", "c3"], split="D8-GH-SPLITB-7401",
         statement="Dino 8 provides Swap Rows (Maths > Matrix): given a matrix as a list of rows and two row numbers counted from 0, it returns the matrix with those two whole rows exchanged (rows of different length move whole, the same number twice changes nothing), and refuses, leaving the matrix as it was, when either number is negative or not below the row count.",
         rest="the component's own port names and its behaviour on matrices held in the reference application's own matrix type", corpus="seven swap cases (ends, order of indices, adjacent, one column, ragged rows, same row twice) and six refusals (negative, at the row count, empty matrix, far out of range)",
         tol="exact equality of the matrix"),
    dict(id="D8-GH-CENSUS-0004", test="FamCensusFourteenSmoothTime", op="SmoothTime", table="k_time", fn="CheckTime", groups=["c1", "c2", "c3", "c4", "c5"], split="D8-GH-SPLITB-7402",
         statement="Dino 8 provides Construct Smooth Time (Maths > Time): from hours, minutes and seconds, each of which may be fractional or larger than its usual range, it forms the total number of seconds and returns whole days, an hour below 24, a minute below 60 and seconds below 60 with their fraction; it refuses a negative total (a negative part may be cancelled by a positive one), a value that is not a number, and a total above 1e12 seconds.",
         rest="the component's own port names, its output as a time value of the reference application, and calendar dates", corpus="sixteen splits (whole, fractional, carrying and cancelled parts) and six refusals; expected values by exact rational arithmetic",
         tol="seconds within 1e-9, whole fields exact"),
    dict(id="D8-GH-CENSUS-0005", test="FamCensusFourteenBlurNumbers", op="BlurNumbers", table="k_blur", fn="CheckBlur", groups=["c1", "c2", "c3", "c4"], split="D8-GH-SPLITB-7403",
         statement="Dino 8 provides Blur Numbers (Maths > Util): each number of a list is replaced by the plain mean of the numbers from radius places before to radius places after it, using only the places that exist near the two ends; radius 0 changes nothing, a radius beyond the list (up to the largest int) gives the overall mean everywhere, an empty list gives an empty list, and a negative radius is refused leaving the result untouched.",
         rest="the component's own parameters (strength, iterations, wrapping of a closed list) and the weighting it uses, which this window mean does not claim to equal", corpus="twelve blur cases (interior, ends, radius 0, huge radius up to the largest int, empty, single, constant) and three refusals; means by explicit window slices",
         tol="within 1e-12 of the mean"),
    dict(id="D8-GH-CENSUS-0007", test="FamCensusFourteenDeleteConsecutive", op="DeleteConsecutive", table="k_del", fn="CheckDelete", groups=["c1", "c2", "c3", "c4", "c5"], split="D8-GH-SPLITB-7404",
         statement="Dino 8 provides Delete Consecutive (Sets > Sets): every item equal to the item just before it is removed, so runs shrink to one item while equal items that are not neighbours stay; text compares by content with case counting; with the closed option the list is a ring and a last item equal to the first is removed too (the first stays); an empty list, one item and all-equal lists behave as the cases show.",
         rest="items of other kinds (numbers, points, curves) and their equality tolerance, the component's own port names", corpus="eighteen lists of text items, open and closed, with an itertools grouping oracle",
         tol="exact list equality"),
    dict(id="D8-GH-CENSUS-0008", test="FamCensusFourteenReplaceMembers", op="ReplaceMembers", table="k_repl", fn="CheckReplace", groups=["c1", "c2", "c3", "c4"], split="D8-GH-SPLITB-7405",
         statement="Dino 8 provides Replace Members (Sets > Sets): given a list, a list of places counted from 0 and an equally long list of new items, it puts each new item at its place in order, so a place named twice ends with the later item; unequal lengths or any place that is negative or not below the list length are refused and leave the whole list as it was; no places leaves the list as it is.",
         rest="wrapping of out-of-range places, replacement by value rather than place, the component's own port names", corpus="eight replacements and six refusals over text items",
         tol="exact list equality"),
    dict(id="D8-GH-CENSUS-0009", test="FamCensusFourteenSetMajority", op="SetMajority", table="k_maj", fn="CheckMajority", groups=["c1", "c2", "c3", "c4"], split="D8-GH-SPLITB-7406",
         statement="Dino 8 provides Set Majority (Sets > Sets): returns the text item that occurs most often in a list; when several items share the highest count the one that appears first in the list wins; text compares by content with case counting; an empty list has no answer and leaves the result untouched.",
         rest="items of other kinds and the component's own handling of ties and of several outputs", corpus="nine lists (clear winner, ties, case, single item, empty text) and the empty list; counts by collections.Counter",
         tol="exact text equality"),
    dict(id="D8-GH-CENSUS-0010", test="FamCensusFourteenSubSet", op="IsSubSet", table="k_sub", fn="CheckSubSet", groups=["c1", "c2", "c3"], split="D8-GH-SPLITB-7407",
         statement="Dino 8 provides Sub Set (Sets > Sets): answers true when every text item of the first list is also an item of the second (order and repeats do not matter, an empty first list is always inside, case counts) and false otherwise.",
         rest="items of other kinds, the component's own port names and its output for the reverse (superset) relation", corpus="twelve list pairs; python set inclusion as the oracle",
         tol="exact truth value"),
    dict(id="D8-GH-CENSUS-0011", test="FamCensusFourteenSplitTree", op="SplitTree", table="k_split", fn="CheckSplit", groups=["c1", "c2", "c3", "c4", "c5"], split="D8-GH-SPLITB-7408",
         statement="Dino 8 provides Split Tree (Sets > Tree): a tree is a list of branches, each a path of whole numbers with its items; a mask is a list of whole numbers where -1 stands for any number; a branch matches when its path has the mask's length and agrees at every place that is not -1; matching and other branches come out as two trees in input order, every branch in exactly one of them, and the empty mask matches only the empty path.",
         rest="the mask text syntax of the reference application (ranges, lists, negation), renumbering of paths, and the component's own port names", corpus="fourteen mask cases over three non-empty trees (the third is the first plus a root path) and an empty tree",
         tol="exact branches in exact order"),
    dict(id="D8-GH-CENSUS-0013", test="FamCensusFourteenStreamGate", op="StreamGate", table="k_gate", fn="CheckGate", groups=["c1", "c2", "c3"], split="D8-GH-SPLITB-7409",
         statement="Dino 8 provides Stream Gate (Sets > Tree): the whole input list goes to the output list numbered by the gate (counted from 0) among the given number of outputs and every other output is empty; empty data gives all outputs empty; a gate that is negative or not below the output count, or fewer than one output, is refused leaving the result untouched.",
         rest="routing of trees by branch, wrapping of the gate, the component's own port names", corpus="seven routings and five refusals",
         tol="exact lists"),
    dict(id="D8-GH-CENSUS-0018", test="FamCensusFourteenFilletDistance", op="FilletByDistance", table="k_fil", fn="CheckFillet", groups=["c1", "c2", "c3"], split="D8-GH-SPLITB-7410",
         statement="Dino 8 provides Fillet Distance (Curve > Util): for a corner at b between the straight edges b-a and b-c and a distance d, it returns the arc that touches both edges at distance d from b: tangent points b + d along each edge, radius d*tan(theta/2) with theta the angle between the edges, and the centre on the bisector at distance d/cos(theta/2) from b; it refuses d not above 0, d above the shorter edge, a zero length edge, and edges on one line. In this implementation an edge shorter than 1e-12 counts as zero length (pinned: 1e-13 refused, 1e-10 accepted) and edges whose angle has a sine below 1e-9 count as on one line (pinned: sine 5e-10 refused, 5e-7 accepted); the exact position of each limit between the pinned values is not claimed.",
         rest="the exact position of the two limits (edge length 1e-12, sine of the corner 1e-9) between the pinned values, fillets of whole polylines or curves, closed corners, trimming of the curve, and the component's own port names", corpus="fifteen accepted corners (right angle both ways, 60 and 120 degrees, unequal, offset, sharp, very sharp with a relative tolerance, open, almost straight both ways, tiny edges, distance equal to the shorter edge either way) pinned for tangent points and for radius and centre, and eleven refusals; the oracle builds the circle from the normals at the tangent points",
         tol="within 1e-10 (relative 1e-12 for the extremely sharp corner)"),
]
CLAUSES = {
    "D8-GH-CENSUS-0001": {"c1": "the two rows are exchanged whole", "c2": "the same row twice changes nothing", "c3": "an index out of range is refused and the matrix is unchanged"},
    "D8-GH-CENSUS-0004": {"c1": "whole parts in range", "c2": "fractional parts", "c3": "carries into minutes, hours and days", "c4": "a negative part cancelled by positive ones", "c5": "refusals"},
    "D8-GH-CENSUS-0005": {"c1": "mean over the window in the interior", "c2": "ends use only existing places", "c3": "radius 0, huge radius, empty and constant lists", "c4": "negative radius refused"},
    "D8-GH-CENSUS-0007": {"c1": "runs shrink to one item", "c2": "equal non-neighbours stay", "c3": "closed ring wrap", "c4": "empty, single and all-equal lists", "c5": "text equality by content, case counts"},
    "D8-GH-CENSUS-0008": {"c1": "items placed at their places", "c2": "a place named twice ends with the later item", "c3": "refusals leave the list untouched", "c4": "no places"},
    "D8-GH-CENSUS-0009": {"c1": "the most frequent item", "c2": "ties go to the first appearing", "c3": "empty list refused", "c4": "case, single item, empty text"},
    "D8-GH-CENSUS-0010": {"c1": "inside and equal", "c2": "empty, repeats and order", "c3": "not inside"},
    "D8-GH-CENSUS-0011": {"c1": "exact paths", "c2": "-1 matches any number", "c3": "length must agree, empty mask", "c4": "input order and partition", "c5": "empty tree"},
    "D8-GH-CENSUS-0013": {"c1": "whole input to the gated output", "c2": "empty data and repeats", "c3": "refusals"},
    "D8-GH-CENSUS-0018": {"c1": "tangent points", "c2": "radius and centre", "c3": "refusals"},
}

def call(r, g):
    fn, tab, row = r["fn"], r["table"], r["id"]
    extra = ""
    if fn == "CheckFillet":
        extra = ", 0" if g == "c1" else ", 1" if g == "c2" else ", 2"
    return f'{NS}::{fn}("{row}", {NS}::{tab}, "{g}"{extra});'


def build():
    data = ["// GENERATED by tools/xo/family_harness/gen_censusfourteen.py - do not edit; regenerate with the script.",
            "// Case tables of the census14 family. Every expected value comes from the Python oracles named in the generator.",
            "#pragma once", "", "#include <limits>", "#include <vector>", "", '#include "../fam_censusfourteen_types.h"', "", f"namespace {NS} {{", ""]
    for tab, (ty, lines) in OUT.items():
        data.append(f"inline const std::vector<{ty}> {tab} = {{")
        data += ["    " + ln + "," for ln in lines]
        data += ["};", ""]
    data.append(f"}}  // namespace {NS}")
    tests = ["// GENERATED by tools/xo/family_harness/gen_censusfourteen.py - do not edit; regenerate with the script.",
             "// One registered test per Register row; each runs only its own row's cases from data/fam_censusfourteen_data.h through fam_censusfourteen_support.h.",
             '#include "data/fam_censusfourteen_data.h"', '#include "fam_censusfourteen_support.h"', '#include "test_registry.h"', ""]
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
                     "notes": f"P2 census14 2026-12-30: narrowed to the clauses {names}; independent Python oracle in tools/xo/family_harness/gen_censusfourteen.py; remainder row {r['split']}."})
    return {"dino8-kernel/tests/extra/data/fam_censusfourteen_data.h": "\n".join(data) + "\n",
            "dino8-kernel/tests/extra/fam_censusfourteen_tests.cpp": "\n".join(tests),
            "tools/xo/family_harness/censusfourteen_rows.json": json.dumps(rows, indent=1, ensure_ascii=False, sort_keys=True) + "\n"}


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
            with open(path, "w", encoding="utf-8", newline="\n") as f:
                f.write(text)
    print("check failed" if bad else "ok", {k: sum(len(v[1]) for v in [OUT[t]]) for k, t in [(t, t) for t in OUT]})
    return bad


sys.exit(main())
