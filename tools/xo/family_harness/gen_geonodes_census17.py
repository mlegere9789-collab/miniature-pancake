#!/usr/bin/env python3
"""Generator of the geonodes census17 family: oracle tables, registered tests and Register edit data of 17 Blender geometry-node rows modelled by
dino8-kernel/src/geonodes_census17.cpp (scene time, edge paths, duplicate elements, attribute-name operations, named attributes, curve fields,
smooth shading, delimited-text import).

Expected values come from this script only: closed forms and independently written second implementations (a regular-expression wildcard, a
tokenising record parser cross-checked against the Python csv module, plain loops). Nothing is read back from the C++ under test.

    python3 tools/xo/family_harness/gen_geonodes_census17.py

writes dino8-kernel/tests/extra/data/fam_geonodescensusseventeen_data.h, dino8-kernel/tests/extra/fam_geonodescensusseventeen_tests.cpp and
tools/xo/family_harness/geonodes_census17_rows.json. Python 3.9, standard library only."""
import csv
import io
import json
import math
import os
import re

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
INF, NAN = float("inf"), float("nan")
CASES, ROWS = {}, {}
NS = "fam_geonodescensusseventeen"


def case(row, label, group, tol, want=None, refuse=False, p=(), a=(), b=(), c=(), d=()):
    CASES.setdefault(row, []).append(dict(label=label, group=group, tol=tol, want=list(want or []), refuse=refuse, p=list(p), a=list(a), b=list(b), c=list(c), d=list(d)))


def codes(s):
    # a NUL character is written as 256 (0 is the string separator of enc_strs)
    return [256.0 if ch == "\0" else float(ord(ch)) for ch in s]


def enc_strs(lst):
    out = []
    for s in lst:
        out += codes(s) + [0.0]
    return out


class Rng:
    def __init__(self, seed):
        self.s = seed

    def u(self):
        self.s = (self.s * 6364136223846793005 + 1442695040888963407) % (1 << 64)
        return (self.s >> 11) / float(1 << 53)

    def i(self, lo, hi):
        return lo + int(self.u() * (hi - lo + 1))


# ---------------------------------------------------------------------------------------------------------- 0143 scene time
def gen_g0143():
    r = "G0143"

    def add(label, frame, fps, base, group=1):
        rate = fps / base
        case(r, label, group, 1e-12, [frame, frame / rate], p=[frame, fps, base])
    add("frame 0 is second 0", 0.0, 24.0, 1.0)
    add("frame 24 at 24 fps is second 1", 24.0, 24.0, 1.0)
    add("frame 1 at 24 fps", 1.0, 24.0, 1.0)
    add("frame 100 at 25 fps is 4 seconds", 100.0, 25.0, 1.0)
    add("frame 30 at 30 fps with base 1.001 (rate 29.97)", 30.0, 30.0, 1.001)
    add("frame 300 at 60 fps with base 1.001", 300.0, 60.0, 1.001)
    add("negative frame -12 at 24 fps", -12.0, 24.0, 1.0)
    add("fractional frame 10.5 at 24 fps", 10.5, 24.0, 1.0)
    add("fractional frame 0.25 at 50 fps", 0.25, 50.0, 1.0)
    add("base other than 1: frame 48 at 48 fps, base 2 (rate 24)", 48.0, 48.0, 2.0)
    add("large frame 1000000 at 24 fps", 1000000.0, 24.0, 1.0)
    add("rate below 1: frame 5 at 0.5 fps", 5.0, 0.5, 1.0)
    add("tiny positive fps 1e-9 is accepted", 3.0, 1e-9, 1.0)
    add("tiny positive base 1e-9 is accepted", 3.0, 24.0, 1e-9)
    case(r, "fps 0 is refused", 2, 0.0, refuse=True, p=[1.0, 0.0, 1.0])
    case(r, "negative fps is refused", 2, 0.0, refuse=True, p=[1.0, -24.0, 1.0])
    case(r, "base 0 is refused", 2, 0.0, refuse=True, p=[1.0, 24.0, 0.0])
    case(r, "negative base is refused", 2, 0.0, refuse=True, p=[1.0, 24.0, -1.0])
    case(r, "not-a-number frame is refused", 2, 0.0, refuse=True, p=[NAN, 24.0, 1.0])
    case(r, "infinite frame is refused", 2, 0.0, refuse=True, p=[INF, 24.0, 1.0])
    case(r, "not-a-number fps is refused", 2, 0.0, refuse=True, p=[1.0, NAN, 1.0])
    case(r, "infinite fps is refused", 2, 0.0, refuse=True, p=[1.0, INF, 1.0])
    case(r, "not-a-number base is refused", 2, 0.0, refuse=True, p=[1.0, 24.0, NAN])
    case(r, "infinite base is refused", 2, 0.0, refuse=True, p=[1.0, 24.0, INF])
    ROWS[r] = dict(id="D8-BLENDER-GEONODE-0143", op="geonodes_census17::SceneTimeAt", name="Scene Time", test="FamGeoNodesCensus0143", tol="1e-12", kind="map",
                   statement="The Scene Time node, modelled by geonodes_census17::SceneTimeAt: for a frame number, a frame rate (frames per second) and a rate base, the node's seconds equal the frame divided by the rate fps / base, and its frame output is the frame given; a frame that is not a finite number, or a rate or base that is not a finite number above zero, is refused.",
                   rest="reading the frame and rate from a scene, the node's sub-frame handling in animation playback, and its wiring into a geometry node graph")


# ---------------------------------------------------------------------------------------------------------- 0048 edge paths
def paths_py(nxt, start):
    n = len(nxt)
    res = []
    for s in range(n):
        if not start[s]:
            continue
        p = [s]
        while True:
            w = nxt[p[-1]]
            if w == p[-1] or w < 0 or w >= n or w in p:
                break
            p.append(w)
        if len(p) > 1:
            res.append(p)
    return res


def flat_paths(ps):
    out = [float(len(ps))]
    for p in ps:
        out.append(float(len(p)))
        out += [float(x) for x in p]
    return out


def gen_g0048():
    r = "G0048"

    def add(label, nxt, start, group=1):
        case(r, label, group, 0.0, flat_paths(paths_py(nxt, start)), a=nxt, b=start)
    add("one chain 0 to 1 to 2 to 3, ending on itself", [1, 2, 3, 3], [1, 0, 0, 0])
    add("the same chain with every vertex a start: the paths are suffixes", [1, 2, 3, 3], [1, 1, 1, 1])
    add("two separate chains", [1, 1, 3, 3, 5, 5], [1, 0, 0, 0, 1, 0])
    add("a start on the middle of a chain only", [1, 2, 3, 3], [0, 1, 0, 0])
    add("a branch: two starts join one trunk", [2, 2, 3, 3], [1, 1, 0, 0])
    add("a cycle stops before repeating a vertex", [1, 2, 0], [1, 0, 0])
    add("a cycle entered from a tail", [1, 2, 3, 1], [1, 0, 0, 0])
    add("a vertex pointing to itself makes no curve", [0, 1, 2], [1, 1, 1])
    add("a next index below zero ends the path", [1, -1, 2], [1, 0, 0])
    add("a next index past the last vertex ends the path", [1, 2, 7], [1, 0, 0])
    add("a next index equal to the vertex count ends the path", [1, 2, 3], [1, 0, 0])
    add("a long path against the index order", [3, 0, 1, 3], [0, 0, 1, 0])
    add("no starts", [1, 2, 3, 3], [0, 0, 0, 0])
    add("a two-vertex swap", [1, 0], [1, 1])
    add("a single vertex", [0], [1])
    add("eight vertices with a pseudo-random successor", [3, 5, 1, 6, 0, 7, 2, 7], [1, 0, 1, 0, 1, 0, 1, 1])
    rng = Rng(1701)
    for k in range(6):
        n = 9 + 3 * k
        nxt = [rng.i(-1, n) for _ in range(n)]
        start = [rng.i(0, 1) for _ in range(n)]
        add("pseudo-random successors over %d vertices (%d)" % (n, k), nxt, start)
    add("no vertices", [], [], group=2)
    case(r, "one start flag too few is refused", 2, 0.0, refuse=True, a=[1, 2, 2], b=[1, 0])
    case(r, "one start flag too many is refused", 2, 0.0, refuse=True, a=[1, 2, 2], b=[1, 0, 0, 0])
    case(r, "starts for no vertices are refused", 2, 0.0, refuse=True, a=[], b=[1])
    ROWS[r] = dict(id="D8-BLENDER-GEONODE-0048", op="geonodes_census17::EdgePathsToCurves", name="Edge Paths to Curves", test="FamGeoNodesCensus0048", tol="exact", kind="map",
                   statement="The Edge Paths to Curves node, modelled by geonodes_census17::EdgePathsToCurves: given for each vertex the number of the vertex that follows it and a start flag, every flagged vertex in ascending order begins a path that moves from a vertex v to its follower and stops at v when the follower is v itself, lies outside the vertex numbers, or is already on the path; a path of one vertex makes no curve, and a start list of another length than the follower list is refused.",
                   rest="the mesh edges that the follower field is read from, the curve geometry, point order and attribute propagation of the resulting curves, and the way the reference application treats paths of one vertex")


# ---------------------------------------------------------------------------------------------------------- 0047 duplicate elements
def gen_g0047():
    r = "G0047"

    def dup_py(sel, amt):
        src, cp = [], []
        for i, (s, a) in enumerate(zip(sel, amt)):
            if s:
                for k in range(max(a, 0)):
                    src.append(i)
                    cp.append(k)
        return src, cp

    def add(label, sel, amt, group=1, summary=False):
        src, cp = dup_py(sel, amt)
        if summary:
            want = [float(len(src)), float(src[0]), float(src[-1]), float(cp[-1])]
        else:
            want = [float(len(src))] + [float(x) for x in src] + [float(x) for x in cp]
        case(r, label, group, 0.0, want, p=[1.0 if summary else 0.0], a=sel, b=amt)
    add("three points, two copies each", [1, 1, 1], [2, 2, 2])
    add("amounts 3, 0, 1", [1, 1, 1], [3, 0, 1])
    add("an unselected point leaves no copy", [1, 0, 1], [2, 5, 1])
    add("nothing selected", [0, 0, 0], [4, 4, 4])
    add("one copy each is the selected points in order", [1, 0, 1, 1], [1, 1, 1, 1])
    add("negative amounts count as zero", [1, 1, 1], [-3, 2, -1])
    add("a single point with five copies", [1], [5])
    add("copy numbers restart for every source", [1, 1], [3, 2])
    add("unselected points between selected ones keep source numbers", [0, 1, 0, 1], [9, 2, 9, 3])
    rng = Rng(4704)
    for k in range(5):
        n = 5 + 2 * k
        add("pseudo-random selection and amounts over %d points (%d)" % (n, k), [rng.i(0, 1) for _ in range(n)], [rng.i(-2, 4) for _ in range(n)])
    add("no elements", [], [], group=2)
    add("the limit of one million copies in one source is accepted", [1], [1000000], group=2, summary=True)
    add("one million copies from two sources", [1, 1], [400000, 600000], group=2, summary=True)
    add("an amount above the limit on an unselected element does not count", [0, 1], [5000000, 2], group=2)
    case(r, "a negative amount does not reduce the total: refused", 2, 0.0, refuse=True, p=[0.0], a=[1, 1, 1], b=[-5, 1000000, 1])
    add("a negative amount beside a total of exactly the limit is accepted", [1, 1, 1], [-5, 999999, 1], group=2, summary=True)
    case(r, "more than one million copies is refused", 2, 0.0, refuse=True, p=[0.0], a=[1], b=[1000001])
    case(r, "two sources that together pass the limit are refused", 2, 0.0, refuse=True, p=[0.0], a=[1, 1], b=[500000, 500001])
    case(r, "an amount list shorter than the selection is refused", 2, 0.0, refuse=True, p=[0.0], a=[1, 1], b=[1])
    case(r, "an amount list longer than the selection is refused", 2, 0.0, refuse=True, p=[0.0], a=[1], b=[1, 1])
    ROWS[r] = dict(id="D8-BLENDER-GEONODE-0047", op="geonodes_census17::DuplicateElements", name="Duplicate Elements", test="FamGeoNodesCensus0047", tol="exact", kind="map",
                   statement="The Duplicate Elements node on points, modelled by geonodes_census17::DuplicateElements: given a selection flag and an amount for each element, every selected element is copied amount times (a negative amount counts as zero), the copies of one element side by side and the elements in order, each copy carrying the number of its source and its own copy number 0, 1, 2 ...; unselected elements leave no copy, a selection and amount list of different lengths is refused, and this implementation refuses a result of more than one million elements.",
                   rest="the face, edge, curve, instance and mesh-corner domains, the attributes carried by each copy, the reference application's handling of unselected elements, and its limits on the output size")


# ---------------------------------------------------------------------------------------------------------- 0195 remove named attribute
def wild_py(pattern, name):
    if pattern == "":
        return False
    rx = ".*".join(re.escape(x) for x in pattern.split("*"))
    return re.fullmatch(rx, name, re.S) is not None


def gen_g0195():
    r = "G0195"

    def add(label, names, pat, group=1):
        kept = [n for n in names if not wild_py(pat, n)]
        case(r, label, group, 0.0, enc_strs(kept), a=enc_strs(names), b=codes(pat))
    base = ["position", "radius", "uv_map", "uv_seam", "weight_a", "weight_b", "id"]
    add("an exact name", base, "radius")
    add("an exact name that is absent", base, "normal")
    add("a prefix with a star", base, "uv*")
    add("a suffix with a star", base, "*_b")
    add("a star in the middle", base, "w*_a")
    add("only a star removes every name", base, "*")
    add("two stars in a row act as one", base, "u**p")
    add("stars at both ends around a fragment", base, "*eigh*")
    add("a pattern longer than any name", base, "position_extra")
    add("a pattern with a star that needs back-tracking", ["aXbYbZc", "abc", "ab", "acb"], "a*b*c")
    add("star matches the empty run", ["ab", "a", "b"], "a*b")
    add("a name is not removed when only a prefix matches", ["abc", "abcd"], "abc")
    add("the empty pattern removes nothing", base, "")
    add("the order of the kept names is unchanged", ["c1", "a", "c2", "b", "c3"], "c?")
    add("a question mark is an ordinary character", ["c?", "c1"], "c?")
    add("matching is case sensitive", ["Radius", "radius"], "radius")
    add("a dot is an ordinary character", ["a.b", "axb"], "a.b")
    add("a bracket is an ordinary character", ["a[1]", "a1"], "a[1]")
    add("duplicate names are all removed", ["x", "y", "x"], "x")
    add("a trailing star after a fragment matches the fragment alone", ["a", "ab", "b"], "a*")
    add("several trailing stars after a fragment", ["a", "ab", "b"], "a**")
    add("a fragment must not match inside the text it already used (aab against aa*ab)", ["aab", "aaab", "aaxab"], "aa*ab")
    add("a later fragment must follow the star (aba against ab*ba)", ["aba", "abba", "abxba"], "ab*ba")
    add("a leading star needs the fragment at the end", ["ab", "ba", "aab", "bab"], "*a")
    add("a star only pattern on no names", [], "*", group=2)
    add("a pattern on no names", [], "a", group=2)
    add("a star matches a name that holds a NUL character", ["\0", "a\0b", "ab"], "*")
    add("a fragment pattern against names holding NUL characters", ["a\0b", "a\0", "\0b", "ab"], "a*b")
    add("a pattern holding a NUL character is an ordinary character", ["a\0b", "a\0", "ab"], "a\0*")
    add("a name that is only a NUL character against a literal pattern", ["\0", "a"], "\0")
    add("the empty pattern removes no name, also an empty one", ["", "a", ""], "")
    add("a star removes an empty name", ["", "a"], "*")
    add("a non-empty pattern keeps an empty name", ["", "a"], "a")
    add("a long name against stars", ["a" * 40 + "b"], "*a*b")
    add("a long name that almost matches", ["a" * 40], "a*b")
    ROWS[r] = dict(id="D8-BLENDER-GEONODE-0195", op="geonodes_census17::RemoveNamedAttributes", name="Remove Named Attribute", test="FamGeoNodesCensus0195", tol="exact", kind="map",
                   statement="The Remove Named Attribute node's name matching, modelled by geonodes_census17::RemoveNamedAttributes: from a list of attribute names, those that match the pattern are dropped and the others stay in their order, where '*' in the pattern stands for any run of characters (also none) and every other character, including '?', '.' and brackets, stands for itself with capital and small letters distinct; an empty pattern drops nothing.",
                   rest="attributes that cannot be removed (built-in ones), the node's pattern-mode switch, removal on each geometry component, and the propagation of the removal through a geometry node graph")


# ---------------------------------------------------------------------------------------------------------- 0196 rename attribute
def gen_g0196():
    r = "G0196"

    def ren_py(names, a, b):
        out = list(names)
        if a == "" or b == "" or a == b or a not in names or b in names:
            return out
        out[names.index(a)] = b
        return out

    def add(label, names, a, b, group=1):
        case(r, label, group, 0.0, enc_strs(ren_py(names, a, b)), a=enc_strs(names), b=codes(a), c=codes(b))
    base = ["position", "weight", "id"]
    add("a name is replaced in place", base, "weight", "mass")
    add("the first name", base, "position", "p")
    add("the last name", base, "id", "key")
    add("an absent source changes nothing", base, "nothing", "mass")
    add("a target that is taken changes nothing", base, "weight", "id")
    add("the same name twice changes nothing", base, "weight", "weight")
    add("an empty source changes nothing", base, "", "mass")
    add("an empty target changes nothing", base, "weight", "")
    add("both empty change nothing", base, "", "")
    add("a prefix of a taken name is a different name", base, "weight", "i")
    add("a longer name than the taken one is free", base, "weight", "ids")
    add("case differs so the target is free", base, "weight", "Weight")
    add("a swap is refused one way: renaming a to b when b exists", ["a", "b"], "a", "b")
    add("with duplicate source names the first is renamed", ["x", "y", "x"], "x", "z")
    add("an empty source changes nothing even when an empty name is in the list", ["a", "", "b"], "", "c")
    add("an empty target changes nothing even when an empty name is in the list", ["a", "", "b"], "a", "")
    add("no names", [], "a", "b", group=2)
    add("one name renamed", ["a"], "a", "b", group=2)
    add("one name renamed to itself", ["a"], "a", "a", group=2)
    ROWS[r] = dict(id="D8-BLENDER-GEONODE-0196", op="geonodes_census17::RenameAttribute", name="Rename Attribute", test="FamGeoNodesCensus0196", tol="exact", kind="map",
                   statement="The Rename Attribute node's naming rule, modelled by geonodes_census17::RenameAttribute: in a list of attribute names the first name equal to the source takes the target name in its place, and nothing changes when the source is absent, when the target already names another attribute, when both names are equal, or when either is empty; names are compared exactly, capital and small letters distinct.",
                   rest="renaming attributes of real geometry (values, domain and type kept), built-in attributes that cannot be renamed, each geometry component, and the node's wiring")


# ---------------------------------------------------------------------------------------------------------- 0137 named attribute / 0254 store named attribute
def table_args(names, cols):
    flat = [float(x) for col in cols for x in col]
    return enc_strs(names), flat, [float(len(col)) for col in cols]


def gen_g0137():
    r = "G0137"

    def add(label, names, cols, name, n, fb, group=1):
        a, b, d = table_args(names, cols)
        if name in names:
            want = [1.0] + [float(x) for x in cols[names.index(name)]]
        else:
            want = [0.0] + [float(fb)] * n
        case(r, label, group, 0.0, want, p=[float(n), float(fb)], a=a, b=b, c=codes(name), d=d)
    t = (["density", "heat"], [[1.0, 2.0, 3.0], [0.5, 0.25, -4.0]])
    add("the first column", *t, "density", 3, 0.0)
    add("the second column", *t, "heat", 3, 0.0)
    add("an absent name gives the fallback 0 and exists false", *t, "mass", 3, 0.0)
    add("an absent name gives the given fallback", *t, "mass", 3, 7.5)
    add("a name that is a prefix of a stored name is absent", *t, "dens", 3, 2.0)
    add("capital letters differ", *t, "Density", 3, 2.0)
    add("an empty name is absent", *t, "", 3, 2.0)
    add("a table of one name and one element", ["a"], [[9.0]], "a", 1, 0.0)
    add("an absent name on one element", ["a"], [[9.0]], "b", 1, -3.0)
    add("an empty table", [], [], "a", 4, 1.5)
    add("no elements and an absent name", ["a"], [[]], "b", 0, 1.5, group=2)
    add("no elements and a present name", ["a"], [[]], "a", 0, 1.5, group=2)
    case(r, "a column shorter than the element count is refused", 2, 0.0, refuse=True, p=[3.0, 0.0], a=enc_strs(["a"]), b=[1.0, 2.0], c=codes("a"), d=[2.0])
    case(r, "a column longer than the element count is refused", 2, 0.0, refuse=True, p=[2.0, 0.0], a=enc_strs(["a"]), b=[1.0, 2.0, 3.0], c=codes("b"), d=[3.0])
    case(r, "a missing column for a name is refused", 2, 0.0, refuse=True, p=[1.0, 0.0], a=enc_strs(["a", "b"]), b=[1.0], c=codes("a"), d=[1.0])
    case(r, "a column without a name is refused", 2, 0.0, refuse=True, p=[1.0, 0.0], a=enc_strs(["a"]), b=[1.0, 2.0], c=codes("a"), d=[1.0, 1.0])
    ROWS[r] = dict(id="D8-BLENDER-GEONODE-0137", op="geonodes_census17::NamedAttributeField", name="Named Attribute", test="FamGeoNodesCensus0137", tol="exact", kind="map",
                   statement="The Named Attribute node's lookup, modelled by geonodes_census17::NamedAttributeField: for a table of named columns with one value per element, the node gives the column of the requested name and exists true when the table has it (names compared exactly), otherwise the fallback value for every element and exists false; a column that does not have one value per element, or columns and names that do not pair up, are refused.",
                   rest="the node's data-type conversion (float, integer, vector, colour, boolean), the domain of the attribute, the node as a field over a whole geometry, and the Attribute Statistic style outputs")


def gen_g0254():
    r = "G0254"

    def add(label, names, cols, name, sel, val, group=1):
        a, b, d = table_args(names, cols)
        n = len(sel)
        old = cols[names.index(name)] if name in names else [0.0] * n
        want = [float(val[i]) if sel[i] else float(old[i]) for i in range(n)]
        case(r, label, group, 0.0, want, p=[float(n)] + [float(x) for x in sel] + [float(x) for x in val], a=a, b=b, c=codes(name), d=d)
    t = (["density", "heat"], [[1.0, 2.0, 3.0], [0.5, 0.25, -4.0]])
    add("every element selected replaces the column", *t, "density", [1, 1, 1], [9.0, 8.0, 7.0])
    add("a middle element selected", *t, "heat", [0, 1, 0], [9.0, 8.0, 7.0])
    add("nothing selected keeps the column", *t, "density", [0, 0, 0], [9.0, 8.0, 7.0])
    add("a new name starts at 0 and takes the selected values", *t, "mass", [1, 0, 1], [4.0, 5.0, 6.0])
    add("a new name with nothing selected is all zeros", *t, "mass", [0, 0, 0], [4.0, 5.0, 6.0])
    add("a new name on an empty table", [], [], "mass", [0, 1], [4.0, 5.0])
    add("the first and last elements", *t, "density", [1, 0, 1], [-1.0, 0.0, 0.5])
    add("a prefix of a stored name is a new name", *t, "dens", [1, 1, 0], [4.0, 5.0, 6.0])
    add("capital letters give a new name", *t, "Heat", [0, 1, 0], [4.0, 5.0, 6.0])
    add("a single element", ["a"], [[9.0]], "a", [1], [2.0])
    add("no elements", [], [], "a", [], [], group=2)
    case(r, "an empty name is refused", 2, 0.0, refuse=True, p=[1.0, 1.0, 5.0], a=[], b=[], c=[], d=[])
    case(r, "a value list shorter than the selection is refused", 2, 0.0, refuse=True, p=[2.0, 1.0, 1.0, 5.0], a=[], b=[], c=codes("a"), d=[])
    case(r, "a value list longer than the selection is refused", 2, 0.0, refuse=True, p=[1.0, 1.0, 5.0, 6.0], a=[], b=[], c=codes("a"), d=[])
    case(r, "another column of the wrong length is refused although the stored name is new", 2, 0.0, refuse=True, p=[2.0, 1.0, 0.0, 5.0, 6.0], a=enc_strs(["b"]), b=[1.0], c=codes("a"), d=[1.0])
    case(r, "a stored column that does not match the selection length is refused", 2, 0.0, refuse=True, p=[2.0, 1.0, 0.0, 5.0, 6.0], a=enc_strs(["a"]), b=[1.0], c=codes("a"), d=[1.0])
    ROWS[r] = dict(id="D8-BLENDER-GEONODE-0254", op="geonodes_census17::StoreNamedAttribute", name="Store Named Attribute", test="FamGeoNodesCensus0254", tol="exact", kind="map",
                   statement="The Store Named Attribute node's write rule, modelled by geonodes_census17::StoreNamedAttribute: for a table of named columns, a name, a selection flag per element and a value per element, the column of that name afterwards holds the value in every selected element and the stored value in every other element (0 where the name is new); an empty name, a value list of another length than the selection, or a stored column that does not have one value per element is refused.",
                   rest="the data type and domain of the stored attribute, converting values between types, geometry components other than a plain element table, and the node's wiring")


# ---------------------------------------------------------------------------------------------------------- curve fields
def gen_field(r, rid, name, op, test, default, is_int, present_note, rest, vals_a, vals_b):
    def add(label, present, stored, count, group=1):
        want = [float(x) for x in stored] if present else [float(default)] * count
        case(r, label, group, 0.0, want, p=[1.0 if present else 0.0, float(count)], a=stored)
    add("%s present: the stored values come back" % present_note, True, vals_a, len(vals_a))
    add("a second stored list", True, vals_b, len(vals_b))
    add("absent: the default %s for every element" % default, False, [], 4)
    add("absent on one element", False, [], 1)
    add("present on one element", True, vals_a[:1], 1)
    add("present values equal to the default stay as stored", True, [default, default, default], 3)
    add("absent on no elements", False, [], 0, group=2)
    add("present on no elements", True, [], 0, group=2)
    case(r, "stored values fewer than the count are refused", 2, 0.0, refuse=True, p=[1.0, 4.0], a=vals_a[:2])
    case(r, "stored values more than the count are refused", 2, 0.0, refuse=True, p=[1.0, 1.0], a=vals_a)
    case(r, "an absent attribute does not look at stored values (a refusal needs a present flag)", 2, 0.0, [float(default)] * 2, p=[0.0, 2.0], a=vals_a)
    ROWS[r] = dict(id=rid, op=op, name=name, test=test, tol="exact", kind="map", statement="", rest=rest)


def gen_g0117():
    gen_field("G0117", "D8-BLENDER-GEONODE-0117", "Curve Tilt", "geonodes_census17::CurveTiltField", "FamGeoNodesCensus0117", 0.0, False, "present", "", [0.5, -1.25, 3.0], [2.0, 0.0])
    ROWS["G0117"]["statement"] = "The Curve Tilt node's read rule, modelled by geonodes_census17::CurveTiltField: for the tilt of each curve point the node gives the stored values when the tilt attribute exists, and 0 for every point when it does not; stored values that do not number one per point are refused."
    ROWS["G0117"]["rest"] = "tilt measured in the reference application's angle unit on real curve geometry, the node as a field on splines, and the node's wiring"


def gen_g0180():
    gen_field("G0180", "D8-BLENDER-GEONODE-0180", "NURBS Weight", "geonodes_census17::NurbsWeightField", "FamGeoNodesCensus0180", 1.0, False, "present", "", [0.5, 2.0, 3.25], [4.0, 1.0])
    ROWS["G0180"]["statement"] = "The NURBS Weight node's read rule, modelled by geonodes_census17::NurbsWeightField: for the weight of each control point the node gives the stored values when the weight attribute exists, and 1 for every point when it does not; stored values that do not number one per point are refused."
    ROWS["G0180"]["rest"] = "weights on real NURBS curve geometry, the effect of a weight on the curve shape, and the node's wiring"


def gen_g0179():
    gen_field("G0179", "D8-BLENDER-GEONODE-0179", "NURBS Order", "geonodes_census17::NurbsOrderField", "FamGeoNodesCensus0179", 4, True, "present", "", [2, 3, 6], [5, 4])
    ROWS["G0179"]["statement"] = "The NURBS Order node's read rule, modelled by geonodes_census17::NurbsOrderField: for the order of each spline the node gives the stored values when the order attribute exists, and 4 for every spline when it does not; stored values that do not number one per spline are refused."
    ROWS["G0179"]["rest"] = "orders on real NURBS curve geometry, the limits on an order, and the node's wiring"


def gen_g0147():
    gen_field("G0147", "D8-BLENDER-GEONODE-0147", "Spline Resolution", "geonodes_census17::SplineResolutionField", "FamGeoNodesCensus0147", 12, True, "present", "", [1, 5, 32], [64, 12])
    ROWS["G0147"]["statement"] = "The Spline Resolution node's read rule, modelled by geonodes_census17::SplineResolutionField: for the resolution of each spline the node gives the stored values when the resolution attribute exists, and 12 for every spline when it does not; stored values that do not number one per spline are refused."
    ROWS["G0147"]["rest"] = "resolution on real curve geometry, the evaluated point counts it produces, and the node's wiring"


def gen_setfield(r, rid, name, op, test, default, stmt, rest):
    def add(label, present, stored, sel, val, group=1):
        n = len(sel)
        base = [float(x) for x in stored] if present else [float(default)] * n
        want = [float(val[i]) if sel[i] else base[i] for i in range(n)]
        case(r, label, group, 0.0, want, p=[1.0 if present else 0.0], a=stored, b=sel, c=val)
    add("every point selected takes the values", True, [1.0, 2.0, 3.0], [1, 1, 1], [7.0, 8.0, 9.0])
    add("a middle point selected", True, [1.0, 2.0, 3.0], [0, 1, 0], [7.0, 8.0, 9.0])
    add("nothing selected keeps the stored values", True, [1.0, 2.0, 3.0], [0, 0, 0], [7.0, 8.0, 9.0])
    add("absent and nothing selected gives the default", False, [], [0, 0, 0], [7.0, 8.0, 9.0])
    add("absent: the selected points take values and the others the default", False, [], [1, 0, 1], [7.0, 8.0, 9.0])
    add("the first and last point", True, [1.0, 2.0, 3.0, 4.0], [1, 0, 0, 1], [-5.0, 0.0, 0.0, 6.5])
    add("a selected value equal to the default", False, [], [0, 1], [float(default), float(default)])
    add("one point", True, [3.0], [1], [-2.0])
    add("no points, present", True, [], [], [], group=2)
    add("no points, absent", False, [], [], [], group=2)
    case(r, "values fewer than the points are refused", 2, 0.0, refuse=True, p=[1.0], a=[1.0, 2.0], b=[1, 1], c=[5.0])
    case(r, "values more than the points are refused", 2, 0.0, refuse=True, p=[1.0], a=[1.0, 2.0], b=[1, 1], c=[5.0, 6.0, 7.0])
    case(r, "stored values not one per point are refused", 2, 0.0, refuse=True, p=[1.0], a=[1.0], b=[1, 1], c=[5.0, 6.0])
    ROWS[r] = dict(id=rid, op=op, name=name, test=test, tol="exact", kind="map", statement=stmt, rest=rest)


def gen_g0226():
    gen_setfield("G0226", "D8-BLENDER-GEONODE-0226", "Set Curve Tilt", "geonodes_census17::SetCurveTilt", "FamGeoNodesCensus0226", 0.0,
                 "The Set Curve Tilt node, modelled by geonodes_census17::SetCurveTilt: for a selection flag and a value per curve point, selected points take their value in the tilt attribute and the others keep their stored tilt, which is 0 where the attribute does not exist yet; a value list or stored list that does not number one per point is refused.",
                 "tilt units and the effect on curve normals, the node as a field over curve geometry, and the node's wiring")


def gen_g0240():
    gen_setfield("G0240", "D8-BLENDER-GEONODE-0240", "Set NURBS Weight", "geonodes_census17::SetNurbsWeight", "FamGeoNodesCensus0240", 1.0,
                 "The Set NURBS Weight node, modelled by geonodes_census17::SetNurbsWeight: for a selection flag and a value per control point, selected points take their value in the weight attribute and the others keep their stored weight, which is 1 where the attribute does not exist yet; a value list or stored list that does not number one per point is refused.",
                 "limits on weight values, the effect of weights on curve shape, the node as a field over curve geometry, and the node's wiring")


# ---------------------------------------------------------------------------------------------------------- smooth shading
def gen_smooth(r, rid, name, test, count_a, count_b, domain):
    def add(label, present, sharp, count, group=1):
        want = [1.0 - (1.0 if x else 0.0) for x in sharp] if present else [1.0] * count
        case(r, label, group, 0.0, want, p=[1.0 if present else 0.0, float(count)], a=[float(x) for x in sharp])  # flags are passed raw (not normalised)
    add("absent: every %s is smooth" % domain, False, [], count_a)
    add("present, nothing sharp", True, [0] * count_b, count_b)
    add("present, everything sharp", True, [1] * count_b, count_b)
    add("present, a mix", True, ([1, 0, 0, 1, 0, 1] * 3)[:count_b], count_b)
    add("a non-zero flag other than 1 counts as sharp", True, [2, 0, 5], 3)
    add("a negative flag counts as sharp", True, [-1, 0, 3, 127], 4)
    add("present on one element", True, [1], 1)
    add("absent on one element", False, [], 1)
    add("absent on no elements", False, [], 0, group=2)
    add("present on no elements", True, [], 0, group=2)
    case(r, "flags fewer than the count are refused", 2, 0.0, refuse=True, p=[1.0, 3.0], a=[0.0, 1.0])
    case(r, "flags more than the count are refused", 2, 0.0, refuse=True, p=[1.0, 1.0], a=[0.0, 1.0])
    ROWS[r] = dict(id=rid, op="geonodes_census17::SmoothField", name=name, test=test, tol="exact", kind="map",
                   statement="The %s node's read rule, modelled by geonodes_census17::SmoothField: an element is smooth exactly when its stored sharp flag is 0 (any other flag value counts as sharp), and every element is smooth when the sharp attribute does not exist; flags that do not number one per element are refused." % name,
                   rest="the %s domain of real mesh geometry, the shading it produces in the renderer, and the node's wiring" % domain)


def gen_g0144():
    gen_smooth("G0144", "D8-BLENDER-GEONODE-0144", "Is Face Smooth", "FamGeoNodesCensus0144", 6, 6, "face")


def gen_g0118():
    gen_smooth("G0118", "D8-BLENDER-GEONODE-0118", "Is Edge Smooth", "FamGeoNodesCensus0118", 12, 12, "edge")


def gen_g0243():
    r = "G0243"

    def add(label, present, sharp, sel, smooth, group=1):
        n = len(sel)
        base = [1 if x else 0 for x in sharp] if present else [0] * n
        want = [(0.0 if smooth[i] else 1.0) if sel[i] else float(base[i]) for i in range(n)]
        case(r, label, group, 0.0, want, p=[1.0 if present else 0.0], a=[float(x) for x in sharp], b=[float(x) for x in sel], c=[float(x) for x in smooth])
    add("selected elements set smooth clear their flag", True, [1, 1, 1], [1, 1, 1], [1, 1, 1])
    add("selected elements set not smooth gain a flag", True, [0, 0, 0], [1, 1, 1], [0, 0, 0])
    add("a mix of smooth values on every element", True, [0, 1, 0, 1], [1, 1, 1, 1], [1, 1, 0, 0])
    add("unselected elements keep their flag", True, [1, 0, 1, 0], [0, 1, 0, 1], [1, 0, 1, 0])
    add("nothing selected keeps every flag", True, [1, 0, 1], [0, 0, 0], [1, 1, 1])
    add("absent flags start at 0 (smooth) and a selected not-smooth gains one", False, [], [0, 1, 0], [0, 0, 0])
    add("absent flags and nothing selected stay 0", False, [], [0, 0], [0, 0])
    add("a stored flag other than 1 is reported as 1 for unselected elements", True, [3, 0], [0, 0], [1, 1])
    add("a smooth value other than 1 counts as smooth", True, [1, 1], [1, 1], [4, 0])
    add("a smooth value of minus one or two counts as smooth", True, [0, 0, 0], [1, 1, 1], [-1, 2, 0])
    add("stored flags 2, -1 and 0 are reported as 1, 1 and 0 for unselected elements", True, [2, -1, 0], [0, 0, 0], [1, 1, 1])
    add("stored flags of other values keep a selected element's new value only", True, [5, -1, 3], [1, 0, 1], [3, 1, 0])
    add("a selection on one element", True, [0], [1], [0])
    add("no elements", True, [], [], [], group=2)
    case(r, "smooth values fewer than the selection are refused", 2, 0.0, refuse=True, p=[1.0], a=[0.0, 0.0], b=[1.0, 1.0], c=[1.0])
    case(r, "smooth values more than the selection are refused", 2, 0.0, refuse=True, p=[1.0], a=[0.0], b=[1.0], c=[1.0, 1.0])
    case(r, "stored flags not one per element are refused", 2, 0.0, refuse=True, p=[1.0], a=[0.0], b=[1.0, 1.0], c=[1.0, 1.0])
    ROWS[r] = dict(id="D8-BLENDER-GEONODE-0243", op="geonodes_census17::SetShadeSmooth", name="Set Shade Smooth", test="FamGeoNodesCensus0243", tol="exact", kind="map",
                   statement="The Set Shade Smooth node, modelled by geonodes_census17::SetShadeSmooth: for a selection flag and a smooth value per element, a selected element ends sharp exactly when its smooth value is 0, and an unselected element keeps its sharp flag (normalised to 0 or 1), which is 0 where the attribute does not exist yet; a smooth list or stored flags that do not number one per element are refused.",
                   rest="the face and edge domains of real mesh geometry (this model is one flag list), the node's edge-and-face combined option, the renderer's shading, and the node's wiring")


# ---------------------------------------------------------------------------------------------------------- 0105 import csv
def csv_py(text, delim):
    """Independent tokeniser: a regular expression for one field (quoted or bare) and one for the separator after it."""
    qf = re.compile(r'"((?:[^"]|"")*)"')
    records, rec, pos, n = [], [], 0, len(text)
    started = False
    while pos < n:
        if not rec:
            while pos < n and (text[pos] == "\n" or text.startswith("\r\n", pos)):
                pos += 2 if text.startswith("\r\n", pos) else 1
            if pos >= n:
                break
        m = qf.match(text, pos)
        if m and (m.end() == n or text[m.end()] in (delim, "\n") or text.startswith("\r\n", m.end())):
            rec.append(m.group(1).replace('""', '"'))
            pos = m.end()
        else:
            if text[pos] == '"':
                raise ValueError("bad quote")
            q = pos
            while q < n and text[q] != delim and text[q] != "\n" and not text.startswith("\r\n", q):
                if text[q] == '"':
                    raise ValueError("quote in bare field")
                q += 1
            rec.append(text[pos:q])
            pos = q
        started = True
        if pos >= n:
            break
        if text[pos] == delim:
            pos += 1
            if pos >= n:
                rec.append("")
            continue
        pos += 2 if text.startswith("\r\n", pos) else 1
        records.append(rec)
        rec, started = [], False
        while pos < n and (text[pos] == "\n" or text.startswith("\r\n", pos)):
            pos += 2 if text.startswith("\r\n", pos) else 1
    if rec:
        records.append(rec)
    return records


def csv_expected(text, delim):
    recs = csv_py(text, delim)
    if "\r" not in text.replace("\r\n", "") and "\x00" not in text:
        ref = [row for row in csv.reader(io.StringIO(text, newline=""), delimiter=delim, strict=True) if row]
        assert ref == recs, (text, ref, recs)
    if not recs:
        return [0.0, 0.0]
    for row in recs[1:]:
        if len(row) != len(recs[0]):
            raise ValueError("ragged")
    out = [float(len(recs[0])), float(len(recs) - 1)]
    for row in recs:
        out += enc_strs(row)
    return out


def gen_g0105():
    r = "G0105"

    def add(label, text, delim=",", group=1):
        case(r, label, group, 0.0, csv_expected(text, delim), p=[float(ord(delim))], a=codes(text))
    add("a header and one row", "a,b,c\n1,2,3\n")
    add("no final line break", "a,b,c\n1,2,3")
    add("carriage return and line feed", "a,b\r\n1,2\r\n3,4\r\n")
    add("a header only", "a,b,c\n")
    add("a header only without a line break", "x,y")
    add("a single column", "a\n1\n2\n3\n")
    add("empty fields in the middle and at the ends", "a,b,c\n,2,\n1,,3\n,,\n")
    add("a trailing delimiter makes an empty last field", "a,b,\n1,2,\n")
    add("a quoted field holds the delimiter", 'name,note\nx,"a,b"\n')
    add("a doubled quote is one quote", 'name,note\nx,"say ""hi"""\n')
    add("a quoted field holds a line break", 'name,note\nx,"line one\nline two"\n')
    add("a quoted field holds a CR LF pair", 'name,note\r\nx,"one\r\ntwo"\r\n')
    add("a quoted empty field", 'a,b\n"",x\n')
    add("a quoted header", '"a b","c,d"\n1,2\n')
    add("a quoted field that is only a quote", 'a\n""""\n')
    add("spaces are kept", " a , b \n 1 , 2 \n")
    add("a semicolon delimiter", "a;b;c\n1;2;3\n", ";")
    add("a semicolon delimiter leaves commas inside fields", "a;b\n1,5;2,5\n", ";")
    add("a tab delimiter", "a\tb\n1\t2\n", "\t")
    add("a pipe delimiter", "a|b\n1|2\n", "|")
    add("blank lines are skipped", "a,b\n\n1,2\n\n\n3,4\n\n")
    add("leading blank lines are skipped", "\n\na,b\n1,2\n")
    add("a leading blank line with CR LF is skipped", "\r\na,b\r\n1,2\r\n")
    add("a blank line with CR LF is skipped", "a,b\r\n\r\n1,2\r\n")
    add("a quoted field before a line break", 'a,b\n"x",y\n"p","q"\n')
    add("a quoted last field with no line break", 'a,b\nx,"y"')
    add("empty text gives an empty table", "", group=2)
    add("only line breaks give an empty table", "\n\r\n\n", group=2)
    add("a single empty-quoted field", '""\n', group=2)
    add("a single delimiter is two empty fields", ",\n,\n", group=2)
    for bad, label in [("a,b\n1\n", "a record shorter than the header"), ("a,b\n1,2,3\n", "a record longer than the header"),
                       ('a,b\n"x,y\n', "a quote left open"), ('a,b\nx"y,z\n', "a quote inside a bare field"),
                       ('a,b\nx"y",z\n', "a quote inside a bare field that later closes"), ('a\nx"y"\n', "a quote pair inside the only bare field"),
                       ('a,b\n1,x"y"\n', "a quote pair inside a bare last field after a delimiter"), ('a,b\nx"y"\n', "a quote pair inside a bare field of a short record"),
                       ('a,b\n"x"y,z\n', "text after a closing quote"), ('a,b\n"x" ,z\n', "a space after a closing quote"),
                       ('a,b\n1,"2"3\n', "text after the closing quote of the last field"), ('"a\n', "a quote left open in the header"),
                       ('a,b\nx,y"\n', "a quote at the end of a bare field")]:
        try:
            csv_expected(bad, ",")
            raise AssertionError("oracle accepted " + label)
        except ValueError:
            pass
        case(r, "refused: " + label, 2, 0.0, refuse=True, p=[44.0], a=codes(bad))
    for delim in (34.0, 10.0, 13.0):
        case(r, "a delimiter of code %d is refused" % int(delim), 2, 0.0, refuse=True, p=[delim], a=codes("a,b\n1,2\n"))
    ROWS[r] = dict(id="D8-BLENDER-GEONODE-0105", op="geonodes_census17::ImportCsv", name="Import CSV", test="FamGeoNodesCensus0105", tol="exact", kind="map",
                   statement="The Import CSV node's text reading, modelled by geonodes_census17::ImportCsv: delimiter-separated text is split into records at line breaks (LF or CR LF) outside quotes, empty lines are skipped, the first record gives the column names and each later record gives one row of text fields; a field starting with a quote runs to the next quote that is not doubled and may hold the delimiter and line breaks (a doubled quote is one quote), and a quote inside a bare field, text after a closing quote, a quote left open, a row with another field count than the header, or a delimiter that is a quote or a line break is refused; empty text gives an empty table.",
                   rest="the node's file reading, the choice of delimiter from the node's settings, the conversion of columns to numbers, booleans and strings, the character encoding, and the node's wiring")


GENS = [gen_g0143, gen_g0048, gen_g0047, gen_g0195, gen_g0196, gen_g0137, gen_g0254, gen_g0117, gen_g0180, gen_g0179, gen_g0147, gen_g0226, gen_g0240,
        gen_g0144, gen_g0118, gen_g0243, gen_g0105]
CLAUSES = [{"id": "c1", "text": "the value cases of the table (closed-form and generated inputs of several shapes and sizes) give exactly the result of the stated model, every number of every case compared within the stated tolerance"},
           {"id": "c2", "text": "the edge cases of the table (empty inputs, out-of-range numbers, degenerate shapes, thresholds on both sides, identities) give the stated result, and each invalid input of the table is refused with std::invalid_argument and no result"}]


def fnum(x):
    x = float(x)
    if x != x:
        return "kNaN"
    if x == INF:
        return "kInf"
    if x == -INF:
        return "-kInf"
    if x == int(x) and abs(x) < 1e15:
        return "%d.0" % int(x)
    return repr(x)


def vec(v):
    return "{" + ",".join(fnum(x) for x in v) + "}"


def main():
    for g in GENS:
        g()
    out = ["// GENERATED by tools/xo/family_harness/gen_geonodes_census17.py - do not edit; regenerate with the script.",
           "// Expected values come from the Python oracle (closed forms and independently written second implementations), not from the C++ under test.",
           "#pragma once", '#include "../%s_types.h"' % NS, "", "namespace %s {" % NS, ""]
    for rid in sorted(CASES):
        out.append("static const std::vector<Case> k%sc = {" % rid)
        for c in CASES[rid]:
            out.append('    {"%s", %d, %s, %s, %s, %s, %s, %s, %s, %s},' % (c["label"].replace("\\", "\\\\").replace('"', '\\"'), c["group"], fnum(c["tol"]) if c["tol"] else "0.0", vec(c["p"]), vec(c["a"]),
                                                                          vec(c["b"]), vec(c["c"]), vec(c["d"]), vec(c["want"]), "true" if c["refuse"] else "false"))
        out.append("};")
        out.append("")
    out.append("}  // namespace %s" % NS)
    with open(os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", NS + "_data.h"), "w", encoding="utf-8") as f:
        f.write("\n".join(out) + "\n")
    t = ["// GENERATED by tools/xo/family_harness/gen_geonodes_census17.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/%s_data.h through %s_support.h." % (NS, NS),
         '#include "data/%s_data.h"' % NS, '#include "%s_support.h"' % NS, '#include "test_registry.h"', ""]
    rows = []
    for key in sorted(ROWS):
        row = ROWS[key]
        rid = row["id"]
        t.append("D8_EXTRA_TEST(%s) {" % row["test"])
        t.append("  const std::vector<%s::Case>& cases = %s::k%sc;" % (NS, NS, key))
        for cl in ("c1", "c2"):
            t.append("  // clause: %s %s" % (rid, cl))
            t.append('  %s::CheckGroup("%s", cases, %s::Run%s, %d);' % (NS, rid, NS, key, 1 if cl == "c1" else 2))
        t.append("}")
        t.append("")
        cs = CASES[key]
        n1 = sum(1 for c in cs if c["group"] == 1)
        nref = sum(1 for c in cs if c["refuse"])
        labels = "; ".join(c["label"] for c in cs)
        tol = row["tol"]
        rows.append(dict(id=rid, key=key, test="extra::" + row["test"], op=row["op"], name=row["name"], split_id=None, statement=row["statement"],
                         corpus="%d value cases and %d edge cases (%d of them invalid inputs that must be refused) generated by tools/xo/family_harness/gen_geonodes_census17.py in pure Python: %s" % (n1, len(cs) - n1, nref, labels),
                         tolerance=({"class": "EXACT", "threshold": "every compared number equal"} if tol == "exact" else {"class": "TOLERANCE", "threshold": "%s absolute on every compared number" % tol}),
                         rest=row["rest"], kind=row["kind"], clauses=CLAUSES, src="dino8-kernel/src/geonodes_census17.cpp"))
    with open(os.path.join(ROOT, "dino8-kernel", "tests", "extra", NS + "_tests.cpp"), "w", encoding="utf-8") as f:
        f.write("\n".join(t) + "\n")
    with open(os.path.join(HERE, "geonodes_census17_rows.json"), "w", encoding="utf-8") as f:
        json.dump(rows, f, indent=1, ensure_ascii=False)
    print("rows %d, cases %d" % (len(rows), sum(len(v) for v in CASES.values())))


if __name__ == "__main__":
    main()
