#!/usr/bin/env python3
"""Oracle generator of the objops family: selection, hide and pick arithmetic on flag lists (kernel functions in
dino8-kernel/src/objops_sq29.cpp).

Every expected value is computed here, in pure Python, by a separate formulation of each operation (neighbour sets, ranks of the selected
elements, a winding-number test for the lasso, Floyd-Warshall with a shortest-path count for the path pick, a reference
implementation of the published splitmix64 recurrence for the random pick) and never by calling the C++ under test.
Outputs (byte-identical on every run):
  dino8-kernel/tests/extra/data/fam_objops_data.h   tables
  dino8-kernel/tests/extra/fam_objops_tests.cpp     one D8_EXTRA_TEST per Register row
  tools/xo/family_harness/objops_rows.json          Register edits (statement, acceptance, notes, clauses)
`--check` fails if a committed output differs.  python3.9, standard library only."""
import itertools, json, math, os, sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
OUT_DATA = os.path.join(ROOT, "dino8-kernel/tests/extra/data/fam_objops_data.h")
OUT_TESTS = os.path.join(ROOT, "dino8-kernel/tests/extra/fam_objops_tests.cpp")
OUT_ROWS = os.path.join(ROOT, "tools/xo/family_harness/objops_rows.json")
M64 = (1 << 64) - 1

# ------------------------------------------------------------------ C++ literals
def dl(x):
    if isinstance(x, float) and math.isnan(x):
        return "std::numeric_limits<double>::quiet_NaN()"
    if isinstance(x, float) and math.isinf(x):
        return ("-" if x < 0 else "") + "std::numeric_limits<double>::infinity()"
    r = repr(float(x))
    return r if ("." in r or "e" in r or "n" in r) else r + ".0"

def il(v): return "{" + ",".join(str(int(x)) for x in v) + "}"
def dls(v): return "{" + ",".join(dl(x) for x in v) + "}"
def sls(v): return "{" + ",".join('"%s"' % s for s in v) + "}"
def fl(v): return "{" + ",".join(il(f) for f in v) + "}"
def flat(pairs): return [x for p in pairs for x in p]
def B(v): return [1 if x else 0 for x in v]

# ------------------------------------------------------------------ case builder
CASES = {}
def case(row, label, op, grp, a=(), b=(), c=(), d=(), e=(), f=(), g=(), s=(), faces=(), seed=0, x=0.0, y=0.0, z=0.0, w=0.0, exp=(), throws=0):
    CASES.setdefault(row, []).append(dict(label=label, op=op, grp=grp, a=list(a), b=list(b), c=list(c), d=list(d), e=list(e), f=list(f), g=list(g),
                                          s=list(s), faces=[list(q) for q in faces], seed=seed, x=x, y=y, z=z, w=w, exp=list(exp), throws=throws))

def emit_case(k):
    return ('{"%s",%d,%d,%s,%s,%s,%s,%s,%s,%s,%s,%s,%dULL,%s,%s,%s,%s,%s,%d}' %
            (k["label"], k["op"], k["grp"], il(k["a"]), il(k["b"]), il(k["c"]), dls(k["d"]), dls(k["e"]), dls(k["f"]), dls(k["g"]), sls(k["s"]),
             fl(k["faces"]), k["seed"], dl(k["x"]), dl(k["y"]), dl(k["z"]), dl(k["w"]), il(k["exp"]), k["throws"]))

# ------------------------------------------------------------------ oracles
def o_select_all(sel, mode):
    if mode == 0:  # toggle
        return [0 if any(sel) else 1] * len(sel)
    if mode == 1: return [1] * len(sel)
    if mode == 2: return [0] * len(sel)
    return [1 - s for s in sel]

def nbrs(n, edges):
    N = [set() for _ in range(n)]
    for a, b in edges:
        N[a].add(b); N[b].add(a)
    return N

def o_more(n, edges, sel):
    N = nbrs(n, edges)
    return [1 if (sel[i] or any(sel[j] for j in N[i])) else 0 for i in range(n)]

def o_less(n, edges, sel):
    N = nbrs(n, edges)
    return [1 if (sel[i] and all(sel[j] for j in N[i])) else 0 for i in range(n)]

def splitmix_stream(seed, n):
    out, s = [], seed & M64
    for _ in range(n):
        s = (s + 0x9E3779B97F4A7C15) & M64
        z = s
        z = ((z ^ (z >> 30)) * 0xBF58476D1CE4E5B9) & M64
        z = ((z ^ (z >> 27)) * 0x94D049BB133111EB) & M64
        z ^= z >> 31
        out.append((z >> 11) / float(1 << 53))
    return out

def o_random(sel, ratio, seed, deselect):
    us = splitmix_stream(seed, len(sel))
    out = list(sel)
    for i, u in enumerate(us):
        if u < ratio:
            out[i] = 0 if deselect else 1
    return out

def o_similar(vals, sel, cmp, thr):
    chosen = [vals[i] for i in range(len(vals)) if sel[i]]
    out = list(sel)
    if not chosen:
        return out
    for i, v in enumerate(vals):
        if cmp == 0:
            ok = any(abs(v - c) <= thr for c in chosen)
        elif cmp == 1:
            ok = v >= min(chosen)
        else:
            ok = v <= max(chosen)
        if ok: out[i] = 1
    return out

SUF = {".L": ".R", ".R": ".L", ".l": ".r", ".r": ".l", "_L": "_R", "_R": "_L", "_l": "_r", "_r": "_l"}
def o_partners(names):
    out = []
    for n in names:
        p = -1
        if len(n) >= 2 and n[-2:] in SUF:
            want = n[:-2] + SUF[n[-2:]]
            for j, m in enumerate(names):
                if m == want:
                    p = j; break
        out.append(p)
    return out

def o_mirror(partners, sel, extend):
    out = list(sel) if extend else [0] * len(sel)
    for i, s in enumerate(sel):
        if s and partners[i] >= 0:
            out[partners[i]] = 1
    return out

def o_hide(hidden, sel, unsel):
    h = [1 if (hidden[i] or (sel[i] == (0 if unsel else 1))) else 0 for i in range(len(sel))]
    return h + [0 if h[i] else sel[i] for i in range(len(sel))]

def o_reveal(hidden, sel, select):
    return [0] * len(sel) + [1 if (sel[i] or (select and hidden[i])) else 0 for i in range(len(sel))]

def chain_points(c):
    return list(range(c[0], c[0] + c[1]))

def o_chain_nb(total, chains, sel, nxt):
    out = list(sel)
    for c in chains:
        pts = chain_points(c)
        for p, idx in enumerate(pts):
            if not sel[idx]: continue
            q = p + (1 if nxt else -1)
            if 0 <= q < len(pts): out[pts[q]] = 1
            elif c[2]: out[pts[q % len(pts)]] = 1
    return out

def o_toggle_ends(total, chains, sel, last):
    out = list(sel)
    for c in chains:
        pts = chain_points(c)
        i = pts[-1] if last else pts[0]
        out[i] = 1 - out[i]
    return out

def o_checker(sel, skip, nth, off):
    chosen = [i for i, s in enumerate(sel) if s]
    out = [0] * len(sel)
    for r, i in enumerate(chosen):
        if (r + off) % (skip + nth) < nth: out[i] = 1
    return out

def o_hier(parents, sel, kids, ext):
    n = len(parents)
    found = set()
    if kids:
        for j in range(n):
            if parents[j] >= 0 and sel[parents[j]]: found.add(j)
    else:
        for i in range(n):
            if sel[i] and parents[i] >= 0: found.add(parents[i])
    if not found: return list(sel)
    return [1 if (i in found or (ext and sel[i])) else 0 for i in range(n)]

def comb(sel, hit, mode):
    if mode == 0: return list(hit)
    if mode == 1: return [1 if (a or h) else 0 for a, h in zip(sel, hit)]
    return [1 if (a and not h) else 0 for a, h in zip(sel, hit)]

def o_box(xs, ys, sel, x0, y0, x1, y1, mode):
    hit = [1 if (min(x0, x1) <= x <= max(x0, x1) and min(y0, y1) <= y <= max(y0, y1)) else 0 for x, y in zip(xs, ys)]
    return comb(sel, hit, mode)

def o_circle(xs, ys, sel, cx, cy, r, mode):
    hit = [1 if math.hypot(x - cx, y - cy) <= r else 0 for x, y in zip(xs, ys)]
    return comb(sel, hit, mode)

def winding(px, py, poly):  # winding number of the closed polygon around (px, py), not on its boundary
    wn, m = 0, len(poly)
    for i in range(m):
        (ax, ay), (bx, by) = poly[i], poly[(i + 1) % m]
        side = (bx - ax) * (py - ay) - (px - ax) * (by - ay)
        if ay <= py < by and side > 0: wn += 1
        elif by <= py < ay and side < 0: wn -= 1
    return wn

def o_lasso(xs, ys, sel, px, py, mode):
    poly = list(zip(px, py))
    hit = [1 if winding(x, y, poly) % 2 != 0 else 0 for x, y in zip(xs, ys)]
    return comb(sel, hit, mode)

def o_winding(u, v, faces, ccw):
    out = []
    for f in faces:
        s = 0.0
        for k in range(1, len(f) - 1):  # triangle fan from the first corner
            ax, ay = u[f[k]] - u[f[0]], v[f[k]] - v[f[0]]
            bx, by = u[f[k + 1]] - u[f[0]], v[f[k + 1]] - v[f[0]]
            s += ax * by - ay * bx
        out.append(1 if ((s > 0) if ccw else (s < 0)) else 0)
    return out

def o_tile(u, v, tu, tv):
    return [1 if (math.floor(a) == tu and math.floor(b) == tv) else 0 for a, b in zip(u, v)]

def o_split(ids, u, v, eps):
    groups = {}
    for k, i in enumerate(ids): groups.setdefault(i, []).append(k)
    out = [0] * len(ids)
    for ks in groups.values():
        for k in ks:
            if any(abs(u[k] - u[j]) > eps or abs(v[k] - v[j]) > eps for j in ks): out[k] = 1
    return out

def o_path(n, edges, costs, a, b):
    INF = float("inf")
    D = [[INF] * n for _ in range(n)]
    cnt = [[0] * n for _ in range(n)]
    for i in range(n): D[i][i] = 0.0; cnt[i][i] = 1
    for (p, q), c in zip(edges, costs):
        if c < D[p][q]:
            D[p][q] = D[q][p] = c
            cnt[p][q] = cnt[q][p] = 1
        elif c == D[p][q]:
            cnt[p][q] += 1; cnt[q][p] += 1
    for k in range(n):
        for i in range(n):
            for j in range(n):
                if D[i][k] + D[k][j] < D[i][j]: D[i][j] = D[i][k] + D[k][j]
    if D[a][b] == INF: return []
    # walk from a: the next vertex is a neighbour w with cost(a,w) + D[w][b] == D[a][b]; the case must have exactly one such path
    path = [a]
    while path[-1] != b:
        u = path[-1]
        nxt = [w for (p, q), c in zip(edges, costs) for (x, w) in ((p, q), (q, p)) if x == u and w not in path and c + D[w][b] == D[u][b]]
        assert len(nxt) == 1, "path not unique"
        path.append(nxt[0])
    return path

# ------------------------------------------------------------------ row specs
ROWS = []
def row(id, op, test, statement, clauses, corpus, rest, tol_threshold, split_id, ref_note):
    ROWS.append(dict(id=id, op=op, test=test, statement=statement, clauses=clauses, corpus=corpus, rest=rest, split_id=split_id,
                     tolerance={"class": "EXACT", "threshold": tol_threshold}, ref=ref_note))

def subsets(n): return [list(t) for t in itertools.product([0, 1], repeat=n)]
def fmt(sel): return "".join(str(s) for s in sel)

# ---- select all (object scene, curve points)
def add_select_all(rid, kind, n):
    c = ["toggle", "select", "deselect", "invert"]
    pats = [[0] * n, [1] * n, [1, 0] * (n // 2) + [1] * (n % 2), [0] * (n - 1) + [1], [1] + [0] * (n - 1)]
    for m in range(4):
        for p in pats:
            case(rid, "%s %s from %s" % (kind, c[m], fmt(p)), 0, m + 1, a=p, b=[m], exp=o_select_all(p, m))
        case(rid, "%s %s of an empty list" % (kind, c[m]), 0, m + 1, a=[], b=[m], exp=[])
SELALL_CL = [{"id": "c%d" % (i + 1), "text": t} for i, t in enumerate([
    "Toggle selects every element when none is selected and clears every element when any is selected, leaving an empty list empty",
    "Select sets every flag and leaves an empty list empty",
    "Deselect clears every flag and leaves an empty list empty",
    "Invert flips every flag and leaves an empty list empty"])]
SELALL_ST = ("(De)select All on a list of %s (kernel SelectAllElements): Toggle selects everything when nothing is selected and clears everything when anything is selected, Select sets every flag, "
             "Deselect clears every flag and Invert flips every flag; an empty list stays empty in every mode.")

# ---- more / less
def graph_cases(rid, fnname, fn, kind, n, edges, extra_graphs=()):
    graphs = [(kind, n, edges)] + list(extra_graphs)
    for gi, (gk, gn, ge) in enumerate(graphs):
        for sel in subsets(gn):
            case(rid, "%s %s sel %s" % (gk, fnname, fmt(sel)), 1 if fnname == "more" else 2, 1, a=sel, b=flat(ge), c=[gn], exp=fn(gn, ge, sel))
    n0, e0 = graphs[0][1], graphs[0][2]
    case(rid, "flag list one short", 1, 2, a=[0] * (n0 - 1), b=flat(e0), c=[n0], throws=1)
    case(rid, "flag list one long", 1, 2, a=[0] * (n0 + 1), b=flat(e0), c=[n0], throws=1)
    case(rid, "edge endpoint equal to the count", 1, 2, a=[0] * n0, b=flat(e0) + [0, n0], c=[n0], throws=1)
    case(rid, "negative edge endpoint", 1, 2, a=[0] * n0, b=flat(e0) + [-1, 0], c=[n0], throws=1)
    case(rid, "first endpoint equal to the count", 1, 2, a=[0] * n0, b=flat(e0) + [n0, 0], c=[n0], throws=1)
    case(rid, "second endpoint negative", 1, 2, a=[0] * n0, b=flat(e0) + [0, -1], c=[n0], throws=1)
    case(rid, "second endpoint negative on the last element", 1, 2, a=[0] * n0, b=flat(e0) + [n0 - 1, -1], c=[n0], throws=1)
    case(rid, "edge from an element to itself", 1, 2, a=[0] * n0, b=flat(e0) + [1, 1], c=[n0], throws=1)
    case(rid, "negative count", 1, 2, a=[], b=[], c=[-1], throws=1)
    case(rid, "no elements is accepted", 1, 1, a=[], b=[], c=[0], exp=[])

def fix_ops(rid, op):  # more = op 1, less = op 2 (the builder above used the function name to choose)
    for k in CASES[rid]: k["op"] = op

TREE = (7, [(0, 1), (0, 2), (1, 3), (1, 4), (2, 5), (5, 6)])      # objects: parent - child pairs
CHAIN5 = (5, [(0, 1), (1, 2), (2, 3), (3, 4)])
CYCLE5 = (5, [(0, 1), (1, 2), (2, 3), (3, 4), (4, 0)])
BONES = (6, [(0, 1), (1, 2), (1, 3), (3, 4), (2, 5)])
SPLINES = (6, [(0, 1), (1, 2), (3, 4), (4, 5), (5, 3)])            # an open spline of 3 points and a cyclic one of 3

# OBJECT-0164
add_select_all("D8-BLENDER-OBJECT-0164", "objects", 6)
row("D8-BLENDER-OBJECT-0164", "SelectAllElements", "extra::FamObjOpsObjectSelectAll", SELALL_ST % "scene objects", SELALL_CL,
    "%d table cases on scene lists of 6 objects (none, all, alternating, only the last, only the first selected) and the empty list, in all four modes",
    "the reference operator's action names and defaults, its scoping to visible and selectable objects, the active object, the selection history and the viewport result", "flag lists exact", 4501,
    "SelectAllElements")
# CURVE-0025
add_select_all("D8-BLENDER-CURVE-0025", "control points", 7)
row("D8-BLENDER-CURVE-0025", "SelectAllElements", "extra::FamObjOpsCurveSelectAll", SELALL_ST % "curve control points", SELALL_CL,
    "%d table cases on lists of 7 control points (none, all, alternating, only the last, only the first selected) and the empty list, in all four modes",
    "the reference operator's scoping to the selected splines, to visible and unhidden points and to bezier handles, and the viewport result", "flag lists exact", 4502, "SelectAllElements")

# OBJECT-0172 more, OBJECT-0169 less on the parent-child graph of a scene hierarchy (+ a forest)
FOREST = (6, [(0, 1), (2, 3), (3, 4)])
graph_cases("D8-BLENDER-OBJECT-0172", "more", o_more, "hierarchy", *TREE, extra_graphs=[("forest", *FOREST)]); fix_ops("D8-BLENDER-OBJECT-0172", 1)
graph_cases("D8-BLENDER-OBJECT-0169", "less", o_less, "hierarchy", *TREE, extra_graphs=[("forest", *FOREST)]); fix_ops("D8-BLENDER-OBJECT-0169", 2)
# CURVE-0029 / CURVE-0026 on spline points
graph_cases("D8-BLENDER-CURVE-0029", "more", o_more, "open chain", *CHAIN5, extra_graphs=[("cyclic chain", *CYCLE5), ("two splines", *SPLINES)]); fix_ops("D8-BLENDER-CURVE-0029", 1)
graph_cases("D8-BLENDER-CURVE-0026", "less", o_less, "open chain", *CHAIN5, extra_graphs=[("cyclic chain", *CYCLE5), ("two splines", *SPLINES)]); fix_ops("D8-BLENDER-CURVE-0026", 2)

MORE_CL = [{"id": "c1", "text": "an element is selected afterwards exactly when it was selected or shares an edge with a selected element (every subset of the small graphs)"},
           {"id": "c2", "text": "a flag list that is too short or too long, an edge endpoint outside the elements (below 0 or at the count, as the first or as the second endpoint), an edge from an element to itself and a negative count are refused with an invalid-argument error"}]
LESS_CL = [{"id": "c1", "text": "an element stays selected exactly when it was selected and every element it shares an edge with is selected too, an element without an edge staying selected (every subset of the small graphs)"},
           MORE_CL[1]]
def more_row(rid, kind, rest, split, graphs):
    row(rid, "SelectMoreElements", "extra::FamObjOps%sSelectMore" % kind,
        "Select More on %s (kernel SelectMoreElements): an element is selected afterwards exactly when it was selected or shares an edge with a selected element; a flag list of the wrong size, an edge endpoint outside the elements and an edge from an element to itself are refused with an invalid-argument error." % graphs,
        MORE_CL, "%d table cases: every subset of " + graphs.split(" (")[0] + " plus the empty graph and {R} refusals", rest, "flag lists exact", split, "SelectMoreElements")
def less_row(rid, kind, rest, split, graphs):
    row(rid, "SelectLessElements", "extra::FamObjOps%sSelectLess" % kind,
        "Select Less on %s (kernel SelectLessElements): an element stays selected exactly when it was selected and every element it shares an edge with is selected too (an element with no edge stays selected); a flag list of the wrong size, an edge endpoint outside the elements and an edge from an element to itself are refused with an invalid-argument error." % graphs,
        LESS_CL, "%d table cases: every subset of " + graphs.split(" (")[0] + " plus the empty graph and {R} refusals", rest, "flag lists exact", split, "SelectLessElements")
more_row("D8-BLENDER-OBJECT-0172", "Object", "the reference operator's own notion of neighbour for objects (parent and child links, which objects take part), the active object and the viewport result", 4503, "the parent-child links of a scene hierarchy (a tree of 7 objects and a forest of 6)")
less_row("D8-BLENDER-OBJECT-0169", "Object", "the reference operator's own notion of neighbour for objects (parent and child links, which objects take part), the active object and the viewport result", 4504, "the parent-child links of a scene hierarchy (a tree of 7 objects and a forest of 6)")
more_row("D8-BLENDER-CURVE-0029", "Curve", "the reference operator's handling of bezier handles, of surfaces (control point grids) and of hidden points, and the viewport result", 4505, "the control points of splines (an open chain of 5, a cyclic chain of 5 and an open plus a cyclic spline of 3 points each)")
less_row("D8-BLENDER-CURVE-0026", "Curve", "the reference operator's handling of bezier handles, of surfaces (control point grids) and of hidden points, and the viewport result", 4506, "the control points of splines (an open chain of 5, a cyclic chain of 5 and an open plus a cyclic spline of 3 points each)")

# OBJECT-0174 / CURVE-0033 select random
def add_random(rid, kind, n, seeds):
    for seed in seeds:
        us = splitmix_stream(seed, n)
        for ratio in (0.0, 0.25, 0.5, 0.75, 1.0):
            for des in (0, 1):
                sel = [1 if (i % 3 == 0) else 0 for i in range(n)]
                if des: sel = [1] * n
                case(rid, "%s seed %d ratio %s %s" % (kind, seed % 1000003, ratio, "deselect" if des else "select"), 3, 1, a=sel, c=[des], seed=seed, x=ratio, exp=o_random(sel, ratio, seed, des))
    # ratio exactly at a drawn number: u < ratio is false at u itself, true just above it
    seed = seeds[0]; us = splitmix_stream(seed, n)
    for i in (0, n - 1, n // 2):
        u = us[i]
        for rr, nm in ((u, "equal to"), (math.nextafter(u, 2.0), "just above")):
            sel = [0] * n
            case(rid, "ratio %s the number of element %d" % (nm, i), 3, 2, a=sel, c=[0], seed=seed, x=rr, exp=o_random(sel, rr, seed, 0))
    # a larger ratio picks a superset
    prev = None
    for ratio in (0.1, 0.3, 0.6, 0.9):
        got = o_random([0] * n, ratio, seeds[1], 0)
        if prev is not None: assert all(p <= q for p, q in zip(prev, got))
        prev = got
        case(rid, "nested ratio %s" % ratio, 3, 3, a=[0] * n, c=[0], seed=seeds[1], x=ratio, exp=got)
    for nm, rr in (("below 0", -1e-9), ("above 1", 1.0000000000000002), ("not a number", float("nan")), ("infinite", float("inf"))):
        case(rid, "ratio %s" % nm, 3, 4, a=[0] * n, c=[0], seed=seeds[0], x=rr, throws=1)
RAND_CL = [{"id": "c1", "text": "each element i is picked when the i-th splitmix64 number of the seed (top 53 bits over 2^53) is below the ratio; picked elements are added to the old selection, or removed from it with deselect (ratios 0, 0.25, 0.5, 0.75 and 1, two seeds)"},
           {"id": "c2", "text": "a ratio exactly equal to an element's number does not pick it and the next representable ratio does"},
           {"id": "c3", "text": "a larger ratio with the same seed picks a superset of what a smaller one picks"},
           {"id": "c4", "text": "a ratio below 0, above 1, not a number or infinite is refused with an invalid-argument error"}]
def rand_row(rid, kind, rest, split, what):
    row(rid, "SelectRandomElements", "extra::FamObjOps%sSelectRandom" % kind,
        "Select Random with a fixed pattern on %s (kernel SelectRandomElements): element i is picked when the i-th number of the splitmix64 stream of the seed (top 53 bits divided by 2^53) is below the ratio, and the picked elements are added to the selection or, with deselect, removed from it; ratio 0 picks nothing, ratio 1 everything, a larger ratio picks a superset, and a ratio outside [0, 1] is refused with an invalid-argument error." % what,
        RAND_CL, "%d table cases on " + what.split(" (")[1][:-1] + " with splitmix64 numbers from tools/xo/family_harness/gen_objops.py", rest, "flag lists exact", split, "SelectRandomElements")
add_random("D8-BLENDER-OBJECT-0174", "objects", 12, [0x1234ABCD, 0xDEADBEEFCAFEF00D, 7])
rand_row("D8-BLENDER-OBJECT-0174", "Object", "the reference operator's random generator and seed meaning (equality of the picked set with the reference application's), its percentage control, its per-seed repeatability across versions and the viewport result", 4507, "scene objects (lists of 12 flags)")
add_random("D8-BLENDER-CURVE-0033", "points", 9, [0, 0xFFFFFFFFFFFFFFFF, 42])
rand_row("D8-BLENDER-CURVE-0033", "Curve", "the reference operator's random generator and seed meaning (equality of the picked set with the reference application's), its ratio and offset controls, and the viewport result", 4508, "curve control points (lists of 9 flags)")

# select similar: OBJECT-0170 (data id, equal), CURVE-0035 (radius), ARMATURE-0043 (bone length)
def add_similar(rid, kind, vals, with_cmp):
    n = len(vals)
    for sel in ([0] * n, [1] + [0] * (n - 1), [0] * (n - 1) + [1], [1, 0, 1] + [0] * (n - 3), [1] * n, [0, 1] + [0] * (n - 2)):
        for thr in (0.0, 0.5):
            case(rid, "%s equal thr %s sel %s" % (kind, thr, fmt(sel)), 4, 1, a=sel, d=vals, b=[0], x=thr, exp=o_similar(vals, sel, 0, thr))
    # the threshold is inclusive: values 0.5 apart are similar at 0.5, not at 0.25
    v2 = [1.0, 1.5, 2.25, 3.0, 1.0]
    for thr, g in ((0.5, 2), (0.25, 2), (0.4999999999, 2)):
        sel = [1, 0, 0, 0, 0]
        case(rid, "threshold edge %s" % thr, 4, g, a=sel, d=v2, b=[0], x=thr, exp=o_similar(v2, sel, 0, thr))
    if with_cmp:
        for cmp in (1, 2):
            for sel in ([0, 1, 0] + [0] * (n - 3), [1, 0, 1] + [0] * (n - 3), [0] * n, [0] * (n - 1) + [1]):
                case(rid, "%s %s sel %s" % (kind, ("greater", "less")[cmp - 1], fmt(sel)), 4, 3, a=sel, d=vals, b=[cmp], x=0.0, exp=o_similar(vals, sel, cmp, 0.0))
    # a selection that holds several DISTINCT values: unselected elements near only the first, only the last, only the smallest or only the largest
    # selected value (and in between them) tell "some selected value" from the front, the back, the minimum, the maximum or every selected value
    DV = [3.0, 1.0, 5.0, 2.0, 3.25, 1.25, 5.25, 2.25, 10.0, 1.5, 1.0, 0.5, 4.5, 5.0, 5.5, 2.5, 0.75, 0.0, 6.0]
    dn = len(DV)
    for sname, chosen in (("0123", (0, 1, 2, 3)), ("23", (2, 3)), ("03", (0, 3)), ("12", (1, 2)), ("1", (1,)), ("123", (1, 2, 3))):
        dsel = [1 if i in chosen else 0 for i in range(dn)]
        for thr in (0.0, 0.5):
            case(rid, "%s distinct selected values %s thr %s" % (kind, sname, thr), 4, 1, a=dsel, d=DV, b=[0], x=thr, exp=o_similar(DV, dsel, 0, thr))
        if with_cmp:
            for cmp in (1, 2):
                case(rid, "%s distinct selected values %s %s" % (kind, sname, ("greater", "less")[cmp - 1]), 4, 3, a=dsel, d=DV, b=[cmp], x=0.0, exp=o_similar(DV, dsel, cmp, 0.0))
    case(rid, "value list one short", 4, 4, a=[0] * n, d=vals[:-1], b=[0], x=0.0, throws=1)
    case(rid, "value list one long", 4, 4, a=[0] * n, d=vals + [1.0], b=[0], x=0.0, throws=1)
    case(rid, "value not a number", 4, 4, a=[0] * n, d=vals[:-1] + [float("nan")], b=[0], x=0.0, throws=1)
    case(rid, "value infinite", 4, 4, a=[0] * n, d=[float("inf")] + vals[1:], b=[0], x=0.0, throws=1)
    case(rid, "negative threshold", 4, 4, a=[0] * n, d=vals, b=[0], x=-0.25, throws=1)
    case(rid, "threshold not a number", 4, 4, a=[0] * n, d=vals, b=[0], x=float("nan"), throws=1)
    case(rid, "threshold infinite", 4, 4, a=[0] * n, d=vals, b=[0], x=float("inf"), throws=1)
SIM_CL3 = [{"id": "c1", "text": "Equal adds every element whose value is within the threshold of the value of some selected element (also when the selected elements hold several distinct values and an unselected element is near only the first, the last, the smallest or the largest of them), the old selection stays, and nothing is added when nothing is selected"},
           {"id": "c2", "text": "the threshold is inclusive (values 0.5 apart are similar at threshold 0.5, not at 0.25)"},
           {"id": "c3", "text": "Greater adds the elements not below the smallest selected value and Less those not above the largest selected value (selections of several distinct values, with unselected values equal to, inside and beyond the extremes)"},
           {"id": "c4", "text": "a value list that is shorter or longer than the flag list, a non-finite value and a negative or non-finite threshold are refused with an invalid-argument error"}]
SIM_CL2 = [SIM_CL3[0], SIM_CL3[1], SIM_CL3[3]]
add_similar("D8-BLENDER-OBJECT-0170", "objects (data id)", [1.0, 2.0, 1.0, 3.0, 2.0, 1.0], False)
for k in CASES["D8-BLENDER-OBJECT-0170"]:
    if k["grp"] == 4: k["grp"] = 3
row("D8-BLENDER-OBJECT-0170", "SelectSimilarElements", "extra::FamObjOpsObjectSelectLinked",
    "Select Linked by shared data on scene objects (kernel SelectSimilarElements with Equal and a numeric data id): every object whose id is within the threshold (inclusive) of the id of some selected object joins the selection, the old selection stays and nothing is added when nothing is selected; a list of the wrong size, a non-finite id and a negative or non-finite threshold are refused with an invalid-argument error.",
    SIM_CL2[:2] + [{"id": "c3", "text": SIM_CL3[3]["text"]}], "%d table cases on lists of 6 data ids with selections of none, one, two, all and thresholds 0 and 0.5, the inclusive-threshold edge, six selections of distinct values over a list of 19 and {R} refusals",
    "the reference operator's choice of what is shared (mesh data, material, collection, library), the active object and the viewport result", "flag lists exact", 4509, "SelectSimilarElements")
CURV = [0.5, 1.0, 0.5, 2.0, 1.0, 0.25, 2.0]
add_similar("D8-BLENDER-CURVE-0035", "points (radius)", CURV, True)
row("D8-BLENDER-CURVE-0035", "SelectSimilarElements", "extra::FamObjOpsCurveSelectSimilar",
    "Select Similar on curve control points compared by one numeric value such as the radius (kernel SelectSimilarElements): with Equal a point joins the selection when its value is within the threshold (inclusive) of that of some selected point, with Greater when it is not below the smallest selected value, with Less when it is not above the largest; the old selection stays, nothing is added when nothing is selected, and a list of the wrong size, a non-finite value and a negative or non-finite threshold are refused with an invalid-argument error.",
    SIM_CL3, "%d table cases on lists of 7 radii (equal with thresholds 0 and 0.5, greater, less, the threshold edge), six selections of distinct values over a list of 19 in equal, greater and less, and {R} refusals",
    "the reference operator's choice among its criteria (type, radius, weight, direction) and its own threshold semantics, and the viewport result", "flag lists exact", 4510, "SelectSimilarElements")
BONEL = [1.0, 2.0, 2.0, 0.5, 3.0, 1.0]
add_similar("D8-BLENDER-ARMATURE-0043", "bones (length)", BONEL, False)
for k in CASES["D8-BLENDER-ARMATURE-0043"]:
    if k["grp"] == 4: k["grp"] = 3
row("D8-BLENDER-ARMATURE-0043", "SelectSimilarElements", "extra::FamObjOpsArmatureSelectSimilar",
    "Select Similar on bones compared by length (kernel SelectSimilarElements with Equal): a bone joins the selection when its length is within the threshold (inclusive) of that of some selected bone, the old selection stays and nothing is added when nothing is selected; a list of the wrong size, a non-finite length and a negative or non-finite threshold are refused with an invalid-argument error.",
    SIM_CL2[:2] + [{"id": "c3", "text": SIM_CL3[3]["text"]}], "%d table cases on lists of 6 bone lengths with selections of none, one, two, all and thresholds 0 and 0.5, the inclusive-threshold edge, six selections of distinct values over a list of 19 and {R} refusals",
    "the reference operator's other criteria (children, layers, groups, shape, prefix, roll), its own threshold semantics and the viewport result", "flag lists exact", 4511, "SelectSimilarElements")

# mirror: OBJECT-0171, ARMATURE-0041
NAMES_A = ["spine", "arm.L", "arm.R", "leg_l", "leg_r", "hand.l", "hand.r", "eye_L", "eye_R", "head"]
NAMES_B = ["root", "foot.L", "foot_R", "x.R", "x.R", "k.l", "K.r", "L", ".L", ".R", "a.L2", "b.r"]
def add_mirror(rid, kind, lists):
    for nm, names in lists:
        case(rid, "%s partners of %s" % (kind, nm), 6, 1, s=names, exp=o_partners(names))
        p = o_partners(names)
        n = len(names)
        sels = [[0] * n, [1] * n] + [[1 if i == k else 0 for i in range(n)] for k in range(n)] + [[1 if i % 2 == 0 else 0 for i in range(n)]]
        for sel in sels:
            for ext in (0, 1):
                case(rid, "%s mirror %s of %s" % (kind, "extend" if ext else "replace", fmt(sel)), 5, 2, a=sel, b=p, c=[ext], exp=o_mirror(p, sel, ext))
    case(rid, "partner list one short", 5, 3, a=[0, 0, 0], b=[1, 0], c=[0], throws=1)
    case(rid, "partner list one long", 5, 3, a=[0, 0], b=[1, 0, 0], c=[0], throws=1)
    case(rid, "partner equal to the count", 5, 3, a=[0, 0], b=[1, 2], c=[0], throws=1)
    case(rid, "partner below -1", 5, 3, a=[0, 0], b=[-2, 0], c=[0], throws=1)
    case(rid, "partner -1 and 0 accepted", 5, 2, a=[1, 0], b=[-1, 0], c=[0], exp=[0, 0])
MIR_CL = [{"id": "c1", "text": "a name ending in .L .R .l .r _L _R _l or _r has the partner of the first element named with the opposite suffix; a name without a suffix, with no such element, or too short has partner -1 (duplicates give the first, a name that is only a suffix works, a capital against a small letter does not pair)"},
          {"id": "c2", "text": "Select Mirror selects the partners of the selected elements, ignoring partner -1, and keeps the old selection only with extend"},
          {"id": "c3", "text": "a partner list of the wrong size and a partner at the count or below -1 are refused with an invalid-argument error"}]
def mirror_row(rid, kind, what, rest, split):
    row(rid, "MirrorPartners", "extra::FamObjOps%sSelectMirror" % kind,
        "Select Mirror on %s paired by name (kernel MirrorPartners and SelectMirrorElements): a name ending in .L .R .l .r _L _R _l or _r pairs with the first element whose name has the opposite suffix and is otherwise equal; the selection becomes the partners of the selected elements (partner -1 ignored), keeping the old selection only with extend; a partner list of the wrong size or outside the elements is refused with an invalid-argument error." % what,
        MIR_CL, "%d table cases on five name lists of " + what + " (partners, every single selection, none, all, every other, replace and extend) and {R} refusals with one accepted partner case", rest, "partner and flag lists exact", split, "MirrorPartners")
NAMES_C = ["a.L", "a.R", "a.R", "b_l", "b_r", "c"]
NAMES_D = ["x.R", "x.L", "_l", "_r"]
NAMES_E = ["m.R", "m.R", "m.L", "n_l", "n_l", "n_r"]
add_mirror("D8-BLENDER-OBJECT-0171", "objects", [("scene A", NAMES_A), ("scene B", NAMES_B), ("scene C", NAMES_C), ("scene D", NAMES_D), ("scene E", NAMES_E)])
mirror_row("D8-BLENDER-OBJECT-0171", "Object", "scene objects", "the reference operator's pairing by position across the mirror plane and by its own naming flip rules, the active object and the viewport result", 4512)
add_mirror("D8-BLENDER-ARMATURE-0041", "bones", [("rig A", NAMES_A), ("rig B", NAMES_B), ("rig C", NAMES_C), ("rig D", NAMES_D), ("rig E", NAMES_E)])
mirror_row("D8-BLENDER-ARMATURE-0041", "Armature", "bones", "the reference operator's pairing by position in the armature's local mirror axis and by its own naming flip rules, its handling of active bones and the viewport result", 4513)

# hide / reveal: OBJECT-0065 hide, OBJECT-0064 show hidden, CURVE-0013 hide, CURVE-0024 reveal
def add_hide(rid, kind, n):
    pats = [([0] * n, [0] * n), ([0] * n, [1] * n), ([0] * n, [1, 0] * (n // 2) + [1] * (n % 2)), ([1, 0] * (n // 2) + [0] * (n % 2), [0, 0] * (n // 2) + [1] * (n % 2)), ([1] * n, [0] * n)]
    for hid, sel in pats:
        for un in (0, 1):
            case(rid, "%s hide %s hidden %s selected %s" % (kind, "unselected" if un else "selected", fmt(hid), fmt(sel)), 7, 1, a=hid, b=sel, c=[un], exp=o_hide(hid, sel, un))
    case(rid, "an element both hidden and selected", 7, 2, a=[0, 1], b=[0, 1], c=[0], throws=1)
    case(rid, "hidden list one short", 7, 2, a=[0], b=[0, 0], c=[0], throws=1)
    case(rid, "hidden list one long", 7, 2, a=[0, 0], b=[0], c=[0], throws=1)
    case(rid, "hidden list one long (unselected variant)", 7, 2, a=[0, 0, 0], b=[0, 0], c=[1], throws=1)
def add_reveal(rid, kind, n):
    pats = [([0] * n, [0] * n), ([1] * n, [0] * n), ([1, 0] * (n // 2) + [1] * (n % 2), [0, 1] * (n // 2) + [0] * (n % 2)), ([0] * n, [1] * n), ([0, 1, 1] + [0] * (n - 3), [1, 0, 0] + [0] * (n - 3))]
    for hid, sel in pats:
        for s in (0, 1):
            case(rid, "%s reveal %s hidden %s selected %s" % (kind, "and select" if s else "keep selection", fmt(hid), fmt(sel)), 8, 1, a=hid, b=sel, c=[s], exp=o_reveal(hid, sel, s))
    case(rid, "an element both hidden and selected", 8, 2, a=[1, 0], b=[1, 0], c=[1], throws=1)
    case(rid, "selected list one long", 8, 2, a=[0, 0], b=[0, 0, 0], c=[0], throws=1)
    case(rid, "selected list one short", 8, 2, a=[0, 0, 0], b=[0, 0], c=[0], throws=1)
    case(rid, "hidden list one long (select variant)", 8, 2, a=[0, 0], b=[0], c=[1], throws=1)
HIDE_CL = [{"id": "c1", "text": "Hide Selected hides the selected elements and Hide Unselected the unselected ones, elements hidden before stay hidden, and every hidden element is deselected afterwards (both lists compared)"},
           {"id": "c2", "text": "an element that is both hidden and selected and a hidden list that is shorter or longer than the selected list are refused with an invalid-argument error"}]
REV_CL = [{"id": "c1", "text": "Reveal clears every hidden flag; with select the elements that were hidden become selected, otherwise the selection is unchanged (both lists compared)"},
          HIDE_CL[1]]
def hide_row(rid, kind, what, rest, split):
    row(rid, "HideElements", "extra::FamObjOps%sHide" % kind,
        "Hide on %s (kernel HideElements): Hide Selected hides the selected elements, Hide Unselected hides the others, elements hidden before stay hidden and every hidden element ends deselected; an element both hidden and selected, or lists of different sizes, are refused with an invalid-argument error." % what,
        HIDE_CL, "%d table cases on " + what.split(" (")[1][:-1] + " (hidden and selected patterns in both variants) and {R} refusals", rest, "flag lists exact", split, "HideElements")
def reveal_row(rid, kind, what, rest, split):
    row(rid, "RevealElements", "extra::FamObjOps%sReveal" % kind,
        "Reveal Hidden on %s (kernel RevealElements): nothing is hidden afterwards, and with select the elements that were hidden are selected while without it the selection is unchanged; an element both hidden and selected, or lists of different sizes, are refused with an invalid-argument error." % what,
        REV_CL, "%d table cases on " + what.split(" (")[1][:-1] + " (hidden and selected patterns with and without select) and {R} refusals", rest, "flag lists exact", split, "RevealElements")
add_hide("D8-BLENDER-OBJECT-0065", "objects", 6)
hide_row("D8-BLENDER-OBJECT-0065", "Object", "scene objects (lists of 6 flags)", "the reference operator's viewport hide flag as opposed to the render and selectability flags, collections, and the viewport result", 4514)
add_reveal("D8-BLENDER-OBJECT-0064", "objects", 6)
reveal_row("D8-BLENDER-OBJECT-0064", "Object", "scene objects (lists of 6 flags)", "the reference operator's handling of objects in hidden collections and of the select option, and the viewport result", 4515)
add_hide("D8-BLENDER-CURVE-0013", "points", 7)
hide_row("D8-BLENDER-CURVE-0013", "Curve", "curve control points (lists of 7 flags)", "the reference operator's hiding of bezier handles together with their points and of whole splines, and the viewport result", 4516)
add_reveal("D8-BLENDER-CURVE-0024", "points", 7)
reveal_row("D8-BLENDER-CURVE-0024", "Curve", "curve control points (lists of 7 flags)", "the reference operator's handling of bezier handles and of whole splines, and the viewport result", 4517)

# chains: CURVE-0030 next, 0032 previous, 0002 first, 0003 last
CH_A = (8, [(0, 4, 0), (4, 4, 1)])
CH_B = (7, [(0, 1, 1), (1, 3, 0), (4, 1, 0), (5, 2, 1)])
def add_chain_nb(rid, nxt):
    for tn, (total, chains) in (("A", CH_A), ("B", CH_B)):
        sels = [[0] * total, [1] * total] + [[1 if i == k else 0 for i in range(total)] for k in range(total)] + [[1 if i % 3 == 0 else 0 for i in range(total)]]
        for sel in sels:
            case(rid, "chains %s %s of %s" % (tn, "next" if nxt else "previous", fmt(sel)), 9, 1, a=sel, b=flat(chains), c=[total, nxt], exp=o_chain_nb(total, chains, sel, nxt))
    add_chain_refusals(rid, 9, [nxt], 2)
def add_chain_ends(rid, last):
    for tn, (total, chains) in (("A", CH_A), ("B", CH_B)):
        sels = [[0] * total, [1] * total] + [[1 if i == k else 0 for i in range(total)] for k in range(total)] + [[1 if i % 3 == 0 else 0 for i in range(total)]]
        for sel in sels:
            case(rid, "chains %s toggle %s of %s" % (tn, "last" if last else "first", fmt(sel)), 10, 1, a=sel, b=flat(chains), c=[total, last], exp=o_toggle_ends(total, chains, sel, last))
    add_chain_refusals(rid, 10, [last], 2)
def add_chain_refusals(rid, op, tail, g):
    ok = [0, 3, 0, 4, 2, 0]
    case(rid, "flag list one short", op, g, a=[0] * 7, b=ok, c=[8] + tail, throws=1)
    case(rid, "flag list one long", op, g, a=[0] * 9, b=ok, c=[8] + tail, throws=1)
    case(rid, "chain start at the largest int", op, g, a=[0] * 8, b=[2147483647, 1, 0], c=[8] + tail, throws=1)
    case(rid, "chain count the largest int", op, g, a=[0] * 8, b=[0, 2147483647, 0], c=[8] + tail, throws=1)
    case(rid, "chain start 1 and count the largest int", op, g, a=[0] * 8, b=[1, 2147483647, 0], c=[8] + tail, throws=1)
    case(rid, "chain start and count the largest int", op, g, a=[0] * 8, b=[2147483647, 2147483647, 0], c=[8] + tail, throws=1)
    case(rid, "chain starting at the point count", op, g, a=[0] * 8, b=[8, 1, 0], c=[8] + tail, throws=1)
    case(rid, "chain of count 0", op, g, a=[0] * 8, b=[0, 0, 0], c=[8] + tail, throws=1)
    case(rid, "chain of negative count", op, g, a=[0] * 8, b=[0, -1, 0], c=[8] + tail, throws=1)
    case(rid, "chain starting below 0", op, g, a=[0] * 8, b=[-1, 2, 0], c=[8] + tail, throws=1)
    case(rid, "chain ending one past the points", op, g, a=[0] * 8, b=[5, 4, 0], c=[8] + tail, throws=1)
    case(rid, "two chains that overlap", op, g, a=[0] * 8, b=[0, 3, 0, 2, 3, 1], c=[8] + tail, throws=1)
    case(rid, "chain ending exactly at the points is accepted", op, 1, a=[0] * 8, b=[4, 4, 0], c=[8] + tail, exp=(o_chain_nb if op == 9 else o_toggle_ends)(8, [(4, 4, 0)], [0] * 8, tail[0]))
    case(rid, "negative total", op, g, a=[], b=[], c=[-1] + tail, throws=1)
    case(rid, "no points and no chains is accepted", op, 1, a=[], b=[], c=[0] + tail, exp=[])
NB_CL = [{"id": "c1", "text": "the successor (Next) or predecessor (Previous) of every selected point joins the selection, wrapping from the last point to the first only in a cyclic chain, never beyond the ends of an open chain or into another chain, and the old selection stays (all single points, none, all, every third on two layouts including chains of one point)"},
         {"id": "c2", "text": "a flag list that is too short or too long, a chain of count below 1, a chain starting below 0 or at the point count, ending beyond the points (also with a start or count of the largest int, which must not overflow), two overlapping chains and a negative total are refused with an invalid-argument error"}]
END_CL = [{"id": "c1", "text": "the first (or last) point of every chain has its flag flipped and every other flag is unchanged, a chain of one point flipping once (all single points, none, all, every third on two layouts)"},
          NB_CL[1]]
add_chain_nb("D8-BLENDER-CURVE-0030", 1)
row("D8-BLENDER-CURVE-0030", "SelectChainNeighbours", "extra::FamObjOpsCurveSelectNext",
    "Select Next on curve control points grouped in chains (kernel SelectChainNeighbours): the successor of every selected point joins the selection, the last point of a cyclic chain wrapping to the first and an open chain stopping at its end, the old selection stays; a flag list of the wrong size and invalid chains are refused with an invalid-argument error.",
    NB_CL, "%d table cases on two layouts (an open and a cyclic chain of 4; one cyclic and one open chain of one point, an open chain of 3 and a cyclic chain of 2) with every single point, none, all and every third selected, and {R} refusals and the accepted boundary cases",
    "the reference operator's handling of bezier handles, of surfaces and of hidden points, and the viewport result", "flag lists exact", 4518, "SelectChainNeighbours")
add_chain_nb("D8-BLENDER-CURVE-0032", 0)
row("D8-BLENDER-CURVE-0032", "SelectChainNeighbours", "extra::FamObjOpsCurveSelectPrevious",
    "Select Previous on curve control points grouped in chains (kernel SelectChainNeighbours): the predecessor of every selected point joins the selection, the first point of a cyclic chain wrapping to the last and an open chain stopping at its start, the old selection stays; a flag list of the wrong size and invalid chains are refused with an invalid-argument error.",
    NB_CL, "%d table cases on two layouts (an open and a cyclic chain of 4; one cyclic and one open chain of one point, an open chain of 3 and a cyclic chain of 2) with every single point, none, all and every third selected, and {R} refusals and the accepted boundary cases",
    "the reference operator's handling of bezier handles, of surfaces and of hidden points, and the viewport result", "flag lists exact", 4519, "SelectChainNeighbours")
add_chain_ends("D8-BLENDER-CURVE-0002", 0)
row("D8-BLENDER-CURVE-0002", "ToggleChainEnds", "extra::FamObjOpsCurveToggleFirst",
    "(De)select First on curve control points grouped in chains (kernel ToggleChainEnds): the first point of every chain has its selection flipped and nothing else changes; a flag list of the wrong size and invalid chains are refused with an invalid-argument error.",
    END_CL, "%d table cases on two layouts (an open and a cyclic chain of 4; one cyclic and one open chain of one point, an open chain of 3 and a cyclic chain of 2) with every single point, none, all and every third selected, and {R} refusals and the accepted boundary cases",
    "the reference operator's handling of bezier handles, of surfaces and of the active spline, and the viewport result", "flag lists exact", 4520, "ToggleChainEnds")
add_chain_ends("D8-BLENDER-CURVE-0003", 1)
row("D8-BLENDER-CURVE-0003", "ToggleChainEnds", "extra::FamObjOpsCurveToggleLast",
    "(De)select Last on curve control points grouped in chains (kernel ToggleChainEnds): the last point of every chain has its selection flipped and nothing else changes; a flag list of the wrong size and invalid chains are refused with an invalid-argument error.",
    END_CL, "%d table cases on two layouts (an open and a cyclic chain of 4; one cyclic and one open chain of one point, an open chain of 3 and a cyclic chain of 2) with every single point, none, all and every third selected, and {R} refusals and the accepted boundary cases",
    "the reference operator's handling of bezier handles, of surfaces and of the active spline, and the viewport result", "flag lists exact", 4521, "ToggleChainEnds")

# checker deselect: CURVE-0031
rid = "D8-BLENDER-CURVE-0031"
for sel in ([1] * 10, [1, 1, 0, 1, 1, 1, 0, 0, 1, 1, 1, 1], [0] * 6, [0, 1, 0, 0, 1, 0, 1]):
    for skip, nth, off in ((1, 1, 0), (1, 1, 1), (2, 1, 0), (1, 2, 0), (2, 3, 0), (2, 3, 4), (2, 3, 5), (2, 3, 7), (1, 1, -1), (2, 3, -2), (3, 2, -7), (1, 3, 12)):
        case(rid, "checker %s skip %d nth %d offset %d" % (fmt(sel), skip, nth, off), 11, 1, a=sel, b=[skip, nth, off], exp=o_checker(sel, skip, nth, off))
case(rid, "skip 0", 11, 2, a=[1, 1], b=[0, 1, 0], throws=1)
case(rid, "nth 0", 11, 2, a=[1, 1], b=[1, 0, 0], throws=1)
case(rid, "negative skip", 11, 2, a=[1, 1], b=[-1, 1, 0], throws=1)
case(rid, "negative nth", 11, 2, a=[1, 1], b=[1, -1, 0], throws=1)
case(rid, "skip 1 and nth 1 accepted", 11, 1, a=[1, 1, 1], b=[1, 1, 0], exp=o_checker([1, 1, 1], 1, 1, 0))
row(rid, "CheckerDeselectElements", "extra::FamObjOpsCurveCheckerDeselect",
    "Checker Deselect on curve control points (kernel CheckerDeselectElements): counting the selected points in index order from rank 0, the point of rank r stays selected when ((r + offset) mod (skip + nth)) is below nth and is deselected otherwise, with the remainder taken as non-negative (negative and large offsets included); unselected points stay unselected; skip or nth below 1 is refused with an invalid-argument error.",
    [{"id": "c1", "text": "the selected points of rank r keep their selection exactly when ((r + offset) mod (skip + nth)) < nth, for several skip, nth and offset values including negative and large offsets and selections with gaps; unselected points stay unselected"},
     {"id": "c2", "text": "skip or nth below 1 is refused with an invalid-argument error and 1 and 1 is accepted"}],
    "%d table cases: four selections with twelve skip, nth and offset triples each, and {R} refusals and the accepted boundary cases", "the reference operator's own meaning of its skip, selected and offset controls, the order in which it walks the points and the viewport result", "flag lists exact", 4522, "CheckerDeselectElements")

# hierarchy: ARMATURE-0037
rid = "D8-BLENDER-ARMATURE-0037"
for pn, par in (("rig", [-1, 0, 1, 1, 3, -1, 5]), ("chain", [-1, 0, 1, 2, 3]), ("star", [-1, 0, 0, 0, 0, 0]), ("reversed", [3, 0, 0, -1, 2])):
    n = len(par)
    sels = [[0] * n, [1] * n] + [[1 if i == k else 0 for i in range(n)] for k in range(n)] + [[1 if i in (1, n - 1) else 0 for i in range(n)]]
    for sel in sels:
        for kids in (0, 1):
            for ext in (0, 1):
                case(rid, "%s %s %s of %s" % (pn, "children" if kids else "parents", "extend" if ext else "replace", fmt(sel)), 12, 1, a=sel, b=par, c=[kids, ext], exp=o_hier(par, sel, kids, ext))
case(rid, "size mismatch", 12, 2, a=[0, 0], b=[-1], c=[0, 0], throws=1)
case(rid, "flag list shorter than the parent list", 12, 2, a=[0], b=[-1, 0], c=[0, 0], throws=1)
case(rid, "flag list shorter than the parent list, children", 12, 2, a=[0, 0], b=[-1, 0, 1], c=[1, 1], throws=1)
case(rid, "parent equal to the count", 12, 2, a=[0, 0], b=[-1, 2], c=[0, 0], throws=1)
case(rid, "parent below -1", 12, 2, a=[0, 0], b=[-2, 0], c=[0, 0], throws=1)
case(rid, "element its own parent", 12, 2, a=[0, 0], b=[-1, 1], c=[0, 0], throws=1)
case(rid, "cycle of two", 12, 2, a=[0, 0, 0], b=[-1, 2, 1], c=[0, 0], throws=1)
case(rid, "cycle of three on a rooted tail", 12, 2, a=[0, 0, 0, 0], b=[1, 2, 0, 0], c=[1, 0], throws=1)
row(rid, "SelectHierarchyElements", "extra::FamObjOpsArmatureSelectHierarchy",
    "Select Hierarchy on bones with a parent list (kernel SelectHierarchyElements): towards the parents the selection becomes the parents of the selected bones, towards the children the bones whose parent is selected, adding to the old selection only with extend, and the selection stays as it was when nothing is found; a list of the wrong size, a parent outside the bones, a bone that is its own parent and a cycle are refused with an invalid-argument error.",
    [{"id": "c1", "text": "towards the parents or the children the found bones replace the selection or, with extend, join it; when nothing is found the selection stays as it was (every single bone, none, all and one more pattern on a rig, a chain and a star, in both directions and both extend settings)"},
     {"id": "c2", "text": "a flag list that is shorter or longer than the parent list, a parent at the count or below -1, a bone that is its own parent and a parent cycle (also one that does not contain bone 0) are refused with an invalid-argument error"}],
    "%d table cases on four bone hierarchies (a rig with two roots, a chain of 5, a star of 6 and one whose first bone has a parent) in both directions and both extend settings, and {R} refusals", "the reference operator's active bone, its handling of connected bones and of hidden bones, and the viewport result", "flag lists exact", 4523, "SelectHierarchyElements")

# UV point picks: box 0031, circle 0033, lasso 0035
GRID = [(float(i) / 2.0, float(j) / 2.0) for i in range(-2, 5) for j in range(-1, 4)]
def pt_size_refusals(rid, op, **kw):  # every size relation of x, y and the flag list, in both directions
    case(rid, "x longer than y", op, 2, a=[0, 0], d=[0.0, 1.0], e=[0.0], throws=1, **kw)
    case(rid, "x shorter than y", op, 2, a=[0], d=[0.0], e=[0.0, 1.0], throws=1, **kw)
    case(rid, "x shorter than y, flags as long as y", op, 2, a=[0, 0], d=[0.0], e=[0.0, 1.0], throws=1, **kw)
    case(rid, "flags shorter than the points", op, 2, a=[0], d=[0.0, 1.0], e=[0.0, 1.0], throws=1, **kw)
    case(rid, "flags longer than the points", op, 2, a=[0, 0, 0], d=[0.0, 1.0], e=[0.0, 1.0], throws=1, **kw)
    case(rid, "one point and two flags", op, 2, a=[0, 0], d=[0.0], e=[0.0], throws=1, **kw)

def add_box(rid):
    xs, ys = [p[0] for p in GRID], [p[1] for p in GRID]
    n = len(xs)
    sel0 = [1 if (i % 4 == 0) else 0 for i in range(n)]
    for (x0, y0, x1, y1) in ((0.0, 0.0, 1.0, 1.0), (1.0, 1.0, 0.0, 0.0), (1.0, 0.0, 0.0, 1.0), (0.25, 0.25, 0.75, 0.75), (-1.0, -0.5, 2.0, 1.5), (0.5, 0.5, 0.5, 0.5), (5.0, 5.0, 6.0, 6.0)):
        for mode in (0, 1, 2):
            case(rid, "box %s,%s to %s,%s mode %d" % (x0, y0, x1, y1, mode), 13, 1, a=sel0, d=xs, e=ys, b=[mode], x=x0, y=y0, z=x1, w=y1, exp=o_box(xs, ys, sel0, x0, y0, x1, y1, mode))
    case(rid, "corner not a number", 13, 2, a=[0], d=[0.0], e=[0.0], b=[0], x=float("nan"), y=0.0, z=1.0, w=1.0, throws=1)
    case(rid, "second corner infinite", 13, 2, a=[0], d=[0.0], e=[0.0], b=[0], x=0.0, y=0.0, z=float("inf"), w=1.0, throws=1)
    case(rid, "y corner not a number", 13, 2, a=[0], d=[0.0], e=[0.0], b=[0], x=0.0, y=float("nan"), z=1.0, w=1.0, throws=1)
    case(rid, "last corner not a number", 13, 2, a=[0], d=[0.0], e=[0.0], b=[0], x=0.0, y=0.0, z=1.0, w=float("nan"), throws=1)
    case(rid, "x and y differ in size", 13, 2, a=[0, 0], d=[0.0, 1.0], e=[0.0], b=[0], x=0.0, y=0.0, z=1.0, w=1.0, throws=1)
    case(rid, "flag list differs in size", 13, 2, a=[0], d=[0.0, 1.0], e=[0.0, 1.0], b=[0], x=0.0, y=0.0, z=1.0, w=1.0, throws=1)
    case(rid, "point not a number", 13, 2, a=[0], d=[float("nan")], e=[0.0], b=[0], x=0.0, y=0.0, z=1.0, w=1.0, throws=1)
    case(rid, "point y not a number", 13, 2, a=[0], d=[0.0], e=[float("nan")], b=[0], x=0.0, y=0.0, z=1.0, w=1.0, throws=1)
    case(rid, "point x infinite", 13, 2, a=[0], d=[float("inf")], e=[0.0], b=[0], x=0.0, y=0.0, z=1.0, w=1.0, throws=1)
    pt_size_refusals(rid, 13, b=[0], x=0.0, y=0.0, z=1.0, w=1.0)
def add_circle(rid):
    pts = [(3.0, 4.0), (0.0, 0.0), (5.0, 0.0), (0.0, -5.0), (3.0, 4.000000001), (3.0, 3.999999999), (-3.0, -4.0), (5.0, 0.000001), (4.0, 3.0), (2.5, 2.5), (10.0, 10.0)]
    xs, ys = [p[0] for p in pts], [p[1] for p in pts]
    n = len(xs)
    sel0 = [1 if (i % 3 == 1) else 0 for i in range(n)]
    for (cx, cy, r) in ((0.0, 0.0, 5.0), (0.0, 0.0, 0.0), (3.0, 4.0, 0.0), (0.0, 0.0, 4.999999999), (0.0, 0.0, 5.000000001), (1.0, 1.0, 2.5), (0.0, 0.0, 100.0)):
        for mode in (0, 1, 2):
            case(rid, "circle %s,%s r %s mode %d" % (cx, cy, r, mode), 14, 1, a=sel0, d=xs, e=ys, b=[mode], x=cx, y=cy, z=r, exp=o_circle(xs, ys, sel0, cx, cy, r, mode))
    case(rid, "negative radius", 14, 2, a=[0], d=[0.0], e=[0.0], b=[0], x=0.0, y=0.0, z=-1.0, throws=1)
    case(rid, "radius not a number", 14, 2, a=[0], d=[0.0], e=[0.0], b=[0], x=0.0, y=0.0, z=float("nan"), throws=1)
    case(rid, "centre x not a number", 14, 2, a=[0], d=[0.0], e=[0.0], b=[0], x=float("nan"), y=0.0, z=1.0, throws=1)
    case(rid, "centre y infinite", 14, 2, a=[0], d=[0.0], e=[0.0], b=[0], x=0.0, y=float("inf"), z=1.0, throws=1)
    case(rid, "radius infinite", 14, 2, a=[0], d=[0.0], e=[0.0], b=[0], x=0.0, y=0.0, z=float("inf"), throws=1)
    case(rid, "x and y differ in size", 14, 2, a=[0, 0], d=[0.0, 1.0], e=[0.0], b=[0], x=0.0, y=0.0, z=1.0, throws=1)
    case(rid, "flag list differs in size", 14, 2, a=[0], d=[0.0, 1.0], e=[0.0, 1.0], b=[0], x=0.0, y=0.0, z=1.0, throws=1)
    case(rid, "point y infinite", 14, 2, a=[0], d=[0.0], e=[float("inf")], b=[0], x=0.0, y=0.0, z=1.0, throws=1)
    case(rid, "point x not a number", 14, 2, a=[0], d=[float("nan")], e=[0.0], b=[0], x=0.0, y=0.0, z=1.0, throws=1)
    pt_size_refusals(rid, 14, b=[0], x=0.0, y=0.0, z=1.0)
def add_lasso(rid):
    shapes = {"triangle": ([0.0, 4.0, 0.0], [0.0, 0.0, 4.0]),
              "L shape": ([0.0, 4.0, 4.0, 2.0, 2.0, 0.0], [0.0, 0.0, 2.0, 2.0, 4.0, 4.0]),
              "bow tie": ([0.0, 4.0, 0.0, 4.0], [0.0, 0.0, 4.0, 4.0]),
              "diamond": ([2.0, 4.0, 2.0, 0.0], [0.0, 2.0, 4.0, 2.0])}
    def on_edge(px_, py_, poly):
        m_ = len(poly)
        for i_ in range(m_):
            (ax, ay), (bx, by) = poly[i_], poly[(i_ + 1) % m_]
            if (bx - ax) * (py_ - ay) - (px_ - ax) * (by - ay) == 0 and min(ax, bx) <= px_ <= max(ax, bx) and min(ay, by) <= py_ <= max(ay, by):
                return True
        return False
    for nm, (px, py) in shapes.items():
        poly = list(zip(px, py))
        probes = [(i / 2.0, j / 2.0) for i in range(-1, 10) for j in range(-1, 10)]
        m = len(poly)
        for i in range(m):  # a probe 1e-9 to each side of every edge midpoint
            (ax, ay), (bx, by) = poly[i], poly[(i + 1) % m]
            mx, my = (ax + bx) / 2.0, (ay + by) / 2.0
            length = math.hypot(bx - ax, by - ay)
            nx, ny = -(by - ay) / length, (bx - ax) / length
            probes += [(mx + 1e-9 * nx, my + 1e-9 * ny), (mx - 1e-9 * nx, my - 1e-9 * ny)]
        probes = [q for q in probes if not on_edge(q[0], q[1], poly)]
        xs, ys = [q[0] for q in probes], [q[1] for q in probes]
        sel0 = [1 if (i % 3 == 0) else 0 for i in range(len(xs))]
        for mode in (0, 1, 2):
            case(rid, "lasso %s mode %d" % (nm, mode), 15, 1, a=sel0, d=xs, e=ys, f=px, g=py, b=[mode], exp=o_lasso(xs, ys, sel0, px, py, mode))
    # the ray from a probe passes exactly through polygon vertices
    px, py = [0.0, 2.0, 4.0, 2.0], [2.0, 0.0, 2.0, 4.0]
    pr = [(1.0, 2.0), (3.0, 2.0), (2.0, 1.0), (2.0, 3.0), (5.0, 2.0), (-1.0, 2.0), (2.0, 4.5), (2.0, -0.5)]
    xs2, ys2 = [p[0] for p in pr], [p[1] for p in pr]
    for mode in (0, 1, 2):
        case(rid, "lasso with probes level with vertices mode %d" % mode, 15, 1, a=[0, 1] * 4, d=xs2, e=ys2, f=px, g=py, b=[mode], exp=o_lasso(xs2, ys2, [0, 1] * 4, px, py, mode))
    case(rid, "polygon of two points", 15, 2, a=[0], d=[0.0], e=[0.0], f=[0.0, 1.0], g=[0.0, 1.0], b=[0], throws=1)
    case(rid, "polygon x and y differ in size", 15, 2, a=[0], d=[0.0], e=[0.0], f=[0.0, 1.0, 2.0], g=[0.0, 1.0], b=[0], throws=1)
    case(rid, "polygon point not a number", 15, 2, a=[0], d=[0.0], e=[0.0], f=[0.0, 1.0, float("nan")], g=[0.0, 1.0, 2.0], b=[0], throws=1)
    case(rid, "polygon y not a number", 15, 2, a=[0], d=[0.0], e=[0.0], f=[0.0, 1.0, 2.0], g=[0.0, 1.0, float("nan")], b=[0], throws=1)
    case(rid, "probe not a number", 15, 2, a=[0], d=[float("nan")], e=[0.0], f=[0.0, 1.0, 2.0], g=[0.0, 1.0, 0.0], b=[0], throws=1)
    case(rid, "probe y not a number", 15, 2, a=[0], d=[0.0], e=[float("nan")], f=[0.0, 1.0, 2.0], g=[0.0, 1.0, 0.0], b=[0], throws=1)
    case(rid, "probe x and y differ in size", 15, 2, a=[0], d=[0.0], e=[0.0, 1.0], f=[0.0, 1.0, 2.0], g=[0.0, 1.0, 0.0], b=[0], throws=1)
    case(rid, "probe flag list differs", 15, 2, a=[0, 0], d=[0.0], e=[0.0], f=[0.0, 1.0, 2.0], g=[0.0, 1.0, 0.0], b=[0], throws=1)
    pt_size_refusals(rid, 15, f=[0.0, 1.0, 2.0], g=[0.0, 1.0, 0.0], b=[0])
    case(rid, "polygon x shorter than polygon y", 15, 2, a=[0], d=[0.0], e=[0.0], f=[0.0, 1.0, 2.0], g=[0.0, 1.0, 0.0, 1.0], b=[0], throws=1)
    case(rid, "polygon x longer than polygon y, both of three or more", 15, 2, a=[0], d=[0.0], e=[0.0], f=[0.0, 1.0, 2.0, 3.0], g=[0.0, 1.0, 0.0], b=[0], throws=1)
PICK_REST = "the reference operator's own handling of selection mode (vertex, edge, face), of sticky selection, of pixel versus UV units and of hidden faces, and the viewport result"
add_box("D8-BLENDER-UV-0031")
row("D8-BLENDER-UV-0031", "BoxSelectPoints", "extra::FamObjOpsUvBoxSelect",
    "Box Select on UV points (kernel BoxSelectPoints): a point is hit when it lies inside or on the boundary of the rectangle given by two opposite corners in any order, and the hits replace the selection (Set), join it (Add) or are removed from it (Subtract); a non-finite coordinate or a size mismatch is refused with an invalid-argument error.",
    [{"id": "c1", "text": "points inside or on the boundary of the rectangle are hit (corners given in either order, a zero-size box, a box missing every point) and combine with the old selection by Set, Add and Subtract"},
     {"id": "c2", "text": "a non-finite corner or point coordinate and lists of different sizes (x longer or shorter than y, the flags longer or shorter than the points) are refused with an invalid-argument error"}],
    "%d table cases: a 7 by 5 grid of points on half-unit steps against seven boxes in the three modes, and {R} refusals", PICK_REST, "flag lists exact", 4524, "BoxSelectPoints")
add_circle("D8-BLENDER-UV-0033")
row("D8-BLENDER-UV-0033", "CircleSelectPoints", "extra::FamObjOpsUvCircleSelect",
    "Circle Select on UV points (kernel CircleSelectPoints): a point is hit when its distance to the centre is at most the radius, the boundary included (a 3-4-5 point at radius 5, a point 1e-9 outside it not), and the hits replace the selection (Set), join it (Add) or are removed from it (Subtract); a negative or non-finite radius, a non-finite centre or a size mismatch is refused with an invalid-argument error.",
    [{"id": "c1", "text": "points at distance at most the radius are hit, including the boundary exactly and excluding a point 1e-9 beyond it, radius 0 hitting only the centre, and the hits combine with the old selection by Set, Add and Subtract"},
     {"id": "c2", "text": "a negative or non-finite radius, a non-finite centre and lists of different sizes (x longer or shorter than y, the flags longer or shorter than the points) are refused with an invalid-argument error"}],
    "%d table cases: 11 points around the 3-4-5 triangle against seven circles in the three modes, and {R} refusals", PICK_REST, "flag lists exact", 4525, "CircleSelectPoints")
add_lasso("D8-BLENDER-UV-0035")
row("D8-BLENDER-UV-0035", "LassoSelectPoints", "extra::FamObjOpsUvLassoSelect",
    "Lasso Select on UV points (kernel LassoSelectPoints): a point not on the polygon's boundary is hit when it is inside the closed polygon by the even-odd rule (concave polygons and a self-crossing bow tie included, probes level with polygon vertices included), and the hits replace the selection (Set), join it (Add) or are removed from it (Subtract); a polygon of fewer than three points, a size mismatch or a non-finite coordinate is refused with an invalid-argument error.",
    [{"id": "c1", "text": "points off the boundary are hit exactly when a winding-number test finds them inside the polygon (triangle, L shape, bow tie, diamond, probes level with vertices and 1e-9 off an edge) and combine with the old selection by Set, Add and Subtract"},
     {"id": "c2", "text": "a polygon of two points, polygon or point lists of different sizes (x longer or shorter than y, the flags longer or shorter than the points, polygon x longer or shorter than polygon y) and a non-finite coordinate are refused with an invalid-argument error"}],
    "%d table cases: for each of four polygons a grid of probes on half-unit steps plus probes 1e-9 either side of every edge midpoint (off-boundary only) in the three modes, eight probes level with the vertices of a diamond in the three modes, and {R} refusals", PICK_REST + "; points on the polygon boundary", "flag lists exact", 4526, "LassoSelectPoints")

# UV winding 0032, tile 0046, split 0045
rid = "D8-BLENDER-UV-0032"
U = [0.0, 1.0, 1.0, 0.0, 2.0, 3.0, 2.5, 0.0, 1.0, 2.0, 0.25, 0.5]
V = [0.0, 0.0, 1.0, 1.0, 0.0, 0.0, 1.0, 2.0, 2.0, 2.0, 0.5, 0.25]
FACES = [[0, 1, 2], [0, 2, 1], [0, 1, 2, 3], [3, 2, 1, 0], [4, 5, 6], [0, 1, 4], [7, 8, 9], [0, 10, 11], [0, 1, 2, 3, 4, 5, 6, 9, 8, 7], [0, 3, 8, 7], [1, 0, 3, 2]]
for ccw in (1, 0):
    case(rid, "faces %s" % ("counter-clockwise" if ccw else "clockwise"), 16, 1, d=U, e=V, faces=FACES, c=[ccw], exp=o_winding(U, V, FACES, ccw))
case(rid, "an L shaped face with a notch", 16, 1, d=[0.0, 2.0, 2.0, 1.0, 1.0, 0.0], e=[0.0, 0.0, 1.0, 1.0, 2.0, 2.0], faces=[[0, 1, 2, 3, 4, 5], [5, 4, 3, 2, 1, 0]], c=[1], exp=o_winding([0.0, 2.0, 2.0, 1.0, 1.0, 0.0], [0.0, 0.0, 1.0, 1.0, 2.0, 2.0], [[0, 1, 2, 3, 4, 5], [5, 4, 3, 2, 1, 0]], 1))
case(rid, "no faces", 16, 1, d=U, e=V, faces=[], c=[1], exp=[])
case(rid, "face of two corners", 16, 2, d=U, e=V, faces=[[0, 1]], c=[1], throws=1)
case(rid, "face index equal to the point count", 16, 2, d=[0.0, 1.0, 1.0], e=[0.0, 0.0, 1.0], faces=[[0, 1, 3]], c=[1], throws=1)
case(rid, "negative face index", 16, 2, d=[0.0, 1.0, 1.0], e=[0.0, 0.0, 1.0], faces=[[0, 1, -1]], c=[1], throws=1)
case(rid, "first corner out of range", 16, 2, d=[0.0, 1.0, 1.0], e=[0.0, 0.0, 1.0], faces=[[5, 1, 2]], c=[1], throws=1)
case(rid, "first corner equal to the point count", 16, 2, d=[0.0, 1.0, 1.0], e=[0.0, 0.0, 1.0], faces=[[3, 1, 2]], c=[1], throws=1)
case(rid, "last corner equal to the point count", 16, 2, d=[0.0, 1.0, 1.0], e=[0.0, 0.0, 1.0], faces=[[0, 1, 3]], c=[1], throws=1)
case(rid, "u and v differ in size", 16, 2, d=[0.0, 1.0, 1.0], e=[0.0, 0.0], faces=[[0, 1, 2]], c=[1], throws=1)
case(rid, "u shorter than v", 16, 2, d=[0.0, 1.0], e=[0.0, 0.0, 1.0], faces=[[0, 1, 1]], c=[1], throws=1)
case(rid, "u shorter than v by one more", 16, 2, d=[0.0, 1.0, 1.0], e=[0.0, 0.0, 1.0, 1.0], faces=[[0, 1, 2]], c=[0], throws=1)
# slivers of tiny area: the sign decides, not a threshold (twice the area is 1e-12)
SLU = [0.0, 1e-6, 1e-6, 0.0, -1e-6]
SLV = [0.0, 0.0, 1e-6, 1e-6, 1e-6]
SLF = [[0, 1, 2], [0, 2, 1], [0, 2, 3], [0, 3, 2], [0, 1, 4], [0, 4, 1]]
for ccw in (1, 0):
    case(rid, "sliver faces of area about 1e-12 %s" % ("counter-clockwise" if ccw else "clockwise"), 16, 1, d=SLU, e=SLV, faces=SLF, c=[ccw], exp=o_winding(SLU, SLV, SLF, ccw))
case(rid, "coordinate not a number", 16, 2, d=[0.0, 1.0, float("nan")], e=[0.0, 0.0, 1.0], faces=[[0, 1, 2]], c=[1], throws=1)
case(rid, "v infinite", 16, 2, d=[0.0, 1.0, 1.0], e=[0.0, 0.0, float("inf")], faces=[[0, 1, 2]], c=[1], throws=1)
row(rid, "SelectFacesByWinding", "extra::FamObjOpsUvSelectByWinding",
    "Select by Winding on UV faces (kernel SelectFacesByWinding): a face is selected when the signed area of its UV polygon is positive (counter-clockwise) or, in the other setting, negative (clockwise); a face of zero area is selected in neither setting; a face of fewer than three corners, an index out of range and non-finite or mismatched coordinates are refused with an invalid-argument error.",
    [{"id": "c1", "text": "each face is selected exactly when its signed UV area is positive (counter-clockwise setting) or negative (clockwise setting), triangles, quads, a face with a notch and a ten-corner face included, a zero-area face is selected in neither, and slivers of twice-area 1e-12 are selected by their sign alone"},
     {"id": "c2", "text": "a face of two corners, an index at the point count or below 0, u longer or shorter than v and a non-finite coordinate are refused with an invalid-argument error"}],
    "%d table cases: eleven faces over twelve UV points in both settings, a notched face, an empty face list, six slivers of twice-area 1e-12 in both settings, and {R} refusals", "the reference operator's sync-selection and face-versus-island scoping, its treatment of pinned or hidden faces and the viewport result", "flag lists exact", 4527, "SelectFacesByWinding")

rid = "D8-BLENDER-UV-0046"
TU = [0.0, 0.5, 0.999999, 1.0, 1.5, 2.0, -0.0000001, -0.5, -1.0, 9.999, 10.0, 0.25]
TV = [0.0, 0.5, 0.999999, 1.0, 1.5, 0.0, 0.5, -0.5, -1.0, 0.5, 0.0, 10.25]
for tu, tv in ((0, 0), (1, 0), (-1, 0), (0, 1), (-1, -1), (1, 1), (9, 0), (10, 0), (2, 0), (0, 10), (5, 5)):
    case(rid, "tile %d,%d" % (tu, tv), 17, 1, d=TU, e=TV, b=[tu, tv], exp=o_tile(TU, TV, tu, tv))
case(rid, "no points", 17, 1, d=[], e=[], b=[0, 0], exp=[])
# points just either side of an integer edge, in u and (swapped) in v
EU = [1 - 1e-9, 1 - 1e-12, -1e-12, 1 + 1e-12, 2 - 1e-12, -1 + 1e-12, -1 - 1e-12, 1 + 1e-9, -1e-9, 3 - 1e-9]
EV = list(reversed(EU))
for tu, tv in ((0, 0), (1, 0), (-1, 0), (0, 1), (0, -1), (1, 1), (-1, -1), (2, 0), (0, 2), (-2, 0), (0, -2), (2, 2), (-2, -2)):
    case(rid, "edge tile %d,%d" % (tu, tv), 17, 1, d=EU, e=EV, b=[tu, tv], exp=o_tile(EU, EV, tu, tv))
    case(rid, "edge tile %d,%d (u and v swapped)" % (tu, tv), 17, 1, d=EV, e=EU, b=[tu, tv], exp=o_tile(EV, EU, tu, tv))
case(rid, "u not a number", 17, 2, d=[float("nan")], e=[0.0], b=[0, 0], throws=1)
case(rid, "v infinite", 17, 2, d=[0.0], e=[float("-inf")], b=[0, 0], throws=1)
case(rid, "u infinite", 17, 2, d=[float("inf")], e=[0.0], b=[0, 0], throws=1)
case(rid, "v not a number", 17, 2, d=[0.0], e=[float("nan")], b=[0, 0], throws=1)
case(rid, "u and v differ in size", 17, 2, d=[0.0, 0.5], e=[0.0], b=[0, 0], throws=1)
case(rid, "u shorter than v", 17, 2, d=[0.0], e=[0.0, 0.5], b=[0, 0], throws=1)
row(rid, "SelectTilePoints", "extra::FamObjOpsUvSelectTile",
    "Select Tile on UV points (kernel SelectTilePoints): a point is in tile (tile_u, tile_v) when floor(u) is tile_u and floor(v) is tile_v, so a point on a tile's lower or left edge belongs to that tile and negative coordinates fall in negative tiles; a non-finite coordinate or a size mismatch is refused with an invalid-argument error.",
    [{"id": "c1", "text": "a point is selected exactly when floor(u) and floor(v) equal the tile numbers, boundaries 0.999999 and 1.0, points 1e-9 and 1e-12 below or above an integer edge, negative values just below 0 and exact negative integers, tiles up to 10 and the empty list included"},
     {"id": "c2", "text": "a non-finite u or v and u longer or shorter than v are refused with an invalid-argument error"}],
    "%d table cases: twelve UV points against eleven tiles, ten points within 1e-9 of integer edges against 13 tiles in u and in v, an empty list and {R} refusals", "the reference application's numbering scheme of UDIM tiles, the active tile of the editor, sync-selection modes and the viewport result", "flag lists exact", 4528, "SelectTilePoints")

rid = "D8-BLENDER-UV-0045"
SV = [0, 0, 1, 1, 1, 2, 2, 3, 3, 3, 3]
SU = [0.0, 0.0, 1.0, 1.0, 1.5, 0.5, 0.5, 0.0, 0.25, 0.0, 0.0]
SVV = [0.0, 0.0, 0.0, 0.0, 0.0, 0.5, 0.5, 1.0, 1.0, 1.25, 1.0]
for eps in (0.0, 1e-6, 0.25, 0.5, 1.0):
    case(rid, "split corners eps %s" % eps, 18, 1, a=SV, d=SU, e=SVV, x=eps, exp=o_split(SV, SU, SVV, eps))
# eps edge: u differs by exactly 0.25 -> not split at 0.25, split at 0.2499999
for eps in (0.25, 0.2499999, 0.2500001):
    case(rid, "u difference edge eps %s" % eps, 18, 1, a=[0, 0], d=[0.0, 0.25], e=[1.0, 1.0], x=eps, exp=o_split([0, 0], [0.0, 0.25], [1.0, 1.0], eps))
    case(rid, "v difference edge eps %s" % eps, 18, 1, a=[0, 0], d=[1.0, 1.0], e=[0.0, 0.25], x=eps, exp=o_split([0, 0], [1.0, 1.0], [0.0, 0.25], eps))
case(rid, "no corners", 18, 1, a=[], d=[], e=[], x=0.0, exp=[])
case(rid, "u and ids differ in size", 18, 2, a=[0, 1], d=[0.0], e=[0.0, 0.0], x=0.0, throws=1)
case(rid, "v and ids differ in size", 18, 2, a=[0, 1], d=[0.0, 0.0], e=[0.0], x=0.0, throws=1)
case(rid, "ids shorter than u", 18, 2, a=[0], d=[0.0, 0.0], e=[0.0], x=0.0, throws=1)
case(rid, "ids shorter than v", 18, 2, a=[0], d=[0.0], e=[0.0, 0.0], x=0.0, throws=1)
case(rid, "ids shorter than u and v", 18, 2, a=[0], d=[0.0, 0.0], e=[0.0, 0.0], x=0.0, throws=1)
case(rid, "ids longer than u and v", 18, 2, a=[0, 1], d=[0.0], e=[0.0], x=0.0, throws=1)
case(rid, "ids as long as u, v one longer", 18, 2, a=[0, 1], d=[0.0, 0.0], e=[0.0, 0.0, 0.0], x=0.0, throws=1)
case(rid, "ids as long as v, u one longer", 18, 2, a=[0, 1], d=[0.0, 0.0, 0.0], e=[0.0, 0.0], x=0.0, throws=1)
case(rid, "negative vertex id", 18, 2, a=[0, -1], d=[0.0, 0.0], e=[0.0, 0.0], x=0.0, throws=1)
case(rid, "negative eps", 18, 2, a=[0], d=[0.0], e=[0.0], x=-0.5, throws=1)
case(rid, "eps not a number", 18, 2, a=[0], d=[0.0], e=[0.0], x=float("nan"), throws=1)
case(rid, "u not a number", 18, 2, a=[0], d=[float("nan")], e=[0.0], x=0.0, throws=1)
case(rid, "v not a number", 18, 2, a=[0], d=[0.0], e=[float("inf")], x=0.0, throws=1)
case(rid, "eps infinite", 18, 2, a=[0], d=[0.0], e=[0.0], x=float("inf"), throws=1)
row(rid, "SelectSplitCorners", "extra::FamObjOpsUvSelectSplit",
    "Select Split on UV face corners (kernel SelectSplitCorners): a corner is selected when another corner of the same mesh vertex differs from it by more than eps in u or in v (a difference of exactly eps is not a split); a vertex with one corner or with identical corners selects nothing; a size mismatch, a negative vertex id, a non-finite coordinate and a negative or non-finite eps are refused with an invalid-argument error.",
    [{"id": "c1", "text": "a corner is selected exactly when a corner of the same vertex differs by more than eps in u or in v (eps 0 to 1 on 11 corners of 4 vertices; differences of exactly eps are not splits, differences just beyond are)"},
     {"id": "c2", "text": "vertex ids shorter or longer than u or than v, a negative vertex id, a non-finite coordinate and a negative or non-finite eps are refused with an invalid-argument error"}],
    "%d table cases: 11 corners of 4 vertices at five eps values, the eps edge in u and in v, an empty list and {R} refusals", "the reference operator's use of the mesh edges and seams rather than corner positions, its scoping to the selection, and the viewport result", "flag lists exact", 4529, "SelectSplitCorners")

# shortest path: MESH-0146 on a wireframe cube and a weighted graph
rid = "D8-BLENDER-MESH-0146"
CUBE = [(0, 1), (1, 3), (3, 2), (2, 0), (4, 5), (5, 7), (7, 6), (6, 4), (0, 4), (1, 5), (2, 6), (3, 7)]
CUBE_COST = [1.0 + k / 8.0 for k in range(12)]
for a_, b_ in ((0, 7), (0, 1), (2, 5), (0, 0), (6, 1), (3, 4), (7, 0), (5, 2), (1, 6), (4, 3)):
    try:
        exp = o_path(8, CUBE, CUBE_COST, a_, b_)
    except AssertionError:
        continue
    case(rid, "cube %d to %d" % (a_, b_), 19, 1, b=flat(CUBE), d=CUBE_COST, c=[8, a_, b_], exp=exp)
WE = [(0, 1), (1, 2), (0, 2), (2, 3), (3, 4), (1, 4), (4, 5), (5, 6), (3, 6)]
WC = [1.0, 1.0, 3.0, 2.0, 1.0, 5.0, 1.0, 0.5, 4.0]
for a_, b_ in ((0, 2), (0, 4), (0, 6), (6, 0), (2, 6), (1, 3), (5, 5), (4, 2)):
    case(rid, "weighted %d to %d" % (a_, b_), 19, 1, b=flat(WE), d=WC, c=[8, a_, b_], exp=o_path(8, WE, WC, a_, b_))
ZE = [(0, 1), (1, 2), (0, 2)]
for a_, b_, cost in ((0, 2, [0.0, 1.0, 5.0]), (2, 0, [0.0, 1.0, 5.0]), (0, 2, [1e-17, 1e-17, 3e-17]), (2, 0, [1e-17, 1e-17, 3e-17])):
    case(rid, "zero or tiny costs %s from %d to %d" % (cost, a_, b_), 19, 1, b=flat(ZE), d=cost, c=[3, a_, b_], exp=o_path(3, ZE, cost, a_, b_))
# near ties: two routes whose totals differ by 0.05 percent, the cheaper one found second (and first), so a few tenths of a percent of error in a cost flips the answer
NT = [(0, 1), (1, 3), (0, 2), (2, 3)]
for nm, cst in (("cheaper route found second", [300.0, 700.5, 450.0, 550.0]), ("cheaper route found first", [300.0, 700.0, 450.0, 550.5])):
    for a_, b_ in ((0, 3), (3, 0)):
        case(rid, "near tie, %s, %d to %d" % (nm, a_, b_), 19, 1, b=flat(NT), d=cst, c=[4, a_, b_], exp=o_path(4, NT, cst, a_, b_))
NT2 = [(0, 1), (1, 4), (0, 2), (2, 4), (0, 3), (3, 4)]
for a_, b_ in ((0, 4), (4, 0)):
    cst = [250.0, 750.5, 400.0, 600.25, 500.0, 500.0]  # 1000.5 / 1000.25 / 1000.0: three routes within 0.05 percent
    case(rid, "near tie, three routes, %d to %d" % (a_, b_), 19, 1, b=flat(NT2), d=cst, c=[5, a_, b_], exp=o_path(5, NT2, cst, a_, b_))
case(rid, "no elements", 19, 3, b=[], d=[], c=[0, 0, 0], throws=1)
case(rid, "first endpoint of an edge negative", 19, 3, b=[-1, 1], d=[1.0], c=[2, 0, 1], throws=1)
case(rid, "first endpoint of an edge equal to the count", 19, 3, b=[2, 0], d=[1.0], c=[2, 0, 1], throws=1)
case(rid, "second endpoint of an edge negative", 19, 3, b=[0, -1], d=[1.0], c=[2, 0, 1], throws=1)
case(rid, "first endpoint at the count and second negative", 19, 3, b=[2, -1], d=[1.0], c=[2, 0, 1], throws=1)
case(rid, "first endpoint negative and second at the count", 19, 3, b=[-1, 2], d=[1.0], c=[2, 0, 1], throws=1)
case(rid, "first endpoint far beyond the count", 19, 3, b=[7, 0], d=[1.0], c=[2, 0, 1], throws=1)
case(rid, "second endpoint far beyond the count", 19, 3, b=[0, 7], d=[1.0], c=[2, 0, 1], throws=1)
case(rid, "two islands, no path", 19, 2, b=[0, 1, 2, 3], d=[1.0, 1.0], c=[4, 0, 3], exp=[])
case(rid, "isolated element to itself", 19, 2, b=[0, 1], d=[1.0], c=[3, 2, 2], exp=[2])
case(rid, "no edges, two elements", 19, 2, b=[], d=[], c=[2, 0, 1], exp=[])
case(rid, "cost count one short", 19, 3, b=[0, 1, 1, 2], d=[1.0], c=[3, 0, 2], throws=1)
case(rid, "cost count one long", 19, 3, b=[0, 1], d=[1.0, 1.0], c=[3, 0, 1], throws=1)
case(rid, "negative cost", 19, 3, b=[0, 1], d=[-1.0], c=[2, 0, 1], throws=1)
case(rid, "cost not a number", 19, 3, b=[0, 1], d=[float("nan")], c=[2, 0, 1], throws=1)
case(rid, "cost infinite", 19, 3, b=[0, 1], d=[float("inf")], c=[2, 0, 1], throws=1)
case(rid, "start equal to the count", 19, 3, b=[0, 1], d=[1.0], c=[2, 2, 0], throws=1)
case(rid, "negative start", 19, 3, b=[0, 1], d=[1.0], c=[2, -1, 0], throws=1)
case(rid, "end equal to the count", 19, 3, b=[0, 1], d=[1.0], c=[2, 0, 2], throws=1)
case(rid, "negative end", 19, 3, b=[0, 1], d=[1.0], c=[2, 0, -1], throws=1)
case(rid, "edge endpoint out of range", 19, 3, b=[0, 2], d=[1.0], c=[2, 0, 1], throws=1)
case(rid, "edge from an element to itself", 19, 3, b=[1, 1], d=[1.0], c=[2, 0, 1], throws=1)
case(rid, "negative count", 19, 3, b=[], d=[], c=[-1, 0, 0], throws=1)
row(rid, "ShortestPathElements", "extra::FamObjOpsMeshShortestPath",
    "Pick Shortest Path on a mesh edge graph (kernel ShortestPathElements): the vertices of a cheapest path between two vertices over edges with non-negative costs, in order from the first to the second, an empty list when there is no path and the single vertex when the ends coincide; a cost count that differs from the edge count, a negative or non-finite cost and a vertex or edge endpoint out of range are refused with an invalid-argument error. Only cases whose cheapest path is unique are claimed.",
    [{"id": "c1", "text": "the returned vertex list equals the unique cheapest path found by an all-pairs search (a wireframe cube with 12 distinct edge costs, an 8-vertex graph with a cheaper long way round and near ties whose routes differ by 0.05 percent of their cost), including equal ends"},
     {"id": "c2", "text": "an unreachable end gives an empty list and a lone element is its own path"},
     {"id": "c3", "text": "a cost count that differs from the edge count (fewer or more), a negative or non-finite cost, an endpoint or edge vertex out of range (either end of an edge, below 0 or at or beyond the count), a self edge and a negative count are refused with an invalid-argument error"}],
    "%d table cases: unique shortest paths on a wireframe cube and on a weighted graph, three unreachable or trivial cases, four zero-cost and tiny-cost cases, six near-tie cases and {R} refusals", "the reference operator's tie-breaking between equal paths, its edge-length metric versus topological steps, face and seam options, and the viewport result", "vertex lists exact", 4530, "ShortestPathElements")

# ------------------------------------------------------------------ emit
def main():
    ids = [r["id"] for r in ROWS]
    assert len(ids) == len(set(ids)) == 30, len(ids)
    # sanity: every clause has a case; every refusal clause has throwing cases
    out_rows = []
    data = ["// GENERATED by tools/xo/family_harness/gen_objops.py - do not edit; regenerate with the script.",
            "// Expected values come from the Python oracle (a separate formulation of each operation), not from the C++ under test.",
            "#pragma once", "#include <limits>", '#include "../fam_objops_types.h"', "", "namespace famob {", ""]
    tests = ["// GENERATED by tools/xo/family_harness/gen_objops.py - do not edit; regenerate with the script.",
             "// One registered test per Register row; each runs only its own row's cases from data/fam_objops_data.h through fam_objops_support.h.",
             '#include "data/fam_objops_data.h"', '#include "fam_objops_support.h"', '#include "test_registry.h"', ""]
    for r in ROWS:
        cs = CASES[r["id"]]
        nclause = len(r["clauses"])
        groups = sorted(set(k["grp"] for k in cs if not k["throws"]))
        throws = [k for k in cs if k["throws"]]
        has_ref = any("refused" in c["text"] for c in r["clauses"])
        want = list(range(1, nclause + (0 if has_ref else 1)))
        assert has_ref == bool(throws), (r["id"], has_ref, len(throws))
        assert set(groups) == set(range(1, nclause + (0 if has_ref else 1))) or (set(groups) | {0}) , r["id"]
        gneed = nclause - (1 if has_ref else 0)
        assert groups == list(range(1, gneed + 1)), (r["id"], groups, gneed)
        # refusal-group labels in the case builder were free numbers: normalise the throwing cases' group to 0
        for k in cs:
            if k["throws"]: k["grp"] = 0
        var = "k" + r["id"].split("-")[-1] + "_" + r["id"].split("-")[2].lower()
        data.append("static const std::vector<famob::Case> %s = {" % var)
        for k in cs: data.append("    " + emit_case(k) + ",")
        data.append("};")
        data.append("")
        body = ["D8_EXTRA_TEST(%s) {" % r["test"].split("::")[1], "  const std::vector<famob::Case>& cases = famob::%s;" % var]
        for gi in range(1, gneed + 1):
            body.append("  // clause: %s c%d" % (r["id"], gi))
            body.append('  famob::CheckGroup("%s", cases, %d);' % (r["id"], gi))
        if has_ref:
            body.append("  // clause: %s c%d" % (r["id"], nclause))
            body.append('  famob::CheckRefusals("%s", cases);' % r["id"])
        body.append("}")
        body.append("")
        tests += body
        n = len(cs)
        corpus = ((r["corpus"].replace("{R}", str(len(throws)))) % n if "%d" in r["corpus"] else r["corpus"].replace("{R}", str(len(throws)))) + ", expected values from tools/xo/family_harness/gen_objops.py"
        scope = r["id"].split("-")[2]
        statement = r["statement"]
        notes = ("P2 objops 2026-12-24: table-driven family test (tests/extra/fam_objops_tests.cpp, data from tools/xo/family_harness/gen_objops.py) of the kernel function %s "
                 "(new code in src/objops_sq29.cpp); statement narrowed to the model the table pins; the reference operator's own definition and the part not pinned live in D8-BLENDER-SPLITB-%d; "
                 "the operations take their lists by const reference and return new ones, so that the input is unchanged is an API guarantee that this test does not check; "
                 "comparison with Blender's own output data is not claimed." % (r["ref"], r["split_id"]))
        out_rows.append({"id": r["id"], "op": r["ref"], "test": r["test"], "statement": statement, "clauses": r["clauses"], "corpus": corpus,
                         "tolerance": r["tolerance"], "notes": notes, "rest": r["rest"], "split_id": "D8-BLENDER-SPLITB-%d" % r["split_id"]})
    data += ["}  // namespace famob", ""]
    texts = {OUT_DATA: "\n".join(data), OUT_TESTS: "\n".join(tests), OUT_ROWS: json.dumps(out_rows, indent=1, sort_keys=True) + "\n"}
    if "--check" in sys.argv:
        bad = [p for p, t in texts.items() if not os.path.exists(p) or open(p, encoding="utf-8").read() != t]
        if bad:
            print("DIFFERS: %s" % bad); sys.exit(1)
        print("objops outputs identical"); return
    os.makedirs(os.path.dirname(OUT_DATA), exist_ok=True)
    for p, t in texts.items():
        with open(p, "w", encoding="utf-8", newline="\n") as f: f.write(t)
    print("rows %d, cases %d" % (len(ROWS), sum(len(v) for v in CASES.values())))

if __name__ == "__main__":
    main()
