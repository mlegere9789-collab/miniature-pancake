#!/usr/bin/env python3
"""Oracle generator of the meshobj family: ordered stacks with an active item, material slots, hair-curve sets and polygon-soup edits
(kernel functions in dino8-kernel/src/meshobj_sq32.cpp, plus HideElements/RevealElements of src/objops_sq29.cpp).

Every expected value is computed here, in pure Python, by a separate formulation of each operation (the stack keeps the active item
by identity and uses list pop/insert; material slots track each face by the id of its slot; curves are lists of point lists with
adjacency sets and linear interpolation by the formula a(1-t)+bt; soups use sets of unordered pairs and renumbering dictionaries)
and never by calling the C++ under test.  Outputs (byte-identical on every run):
  dino8-kernel/tests/extra/data/fam_meshobj_data.h   tables
  dino8-kernel/tests/extra/fam_meshobj_tests.cpp     one D8_EXTRA_TEST per Register row
  tools/xo/family_harness/meshobj_rows.json          Register edits (statement, acceptance, notes, clauses)
`--check` fails if a committed output differs.  python3.9, standard library only."""
import itertools, json, math, os, sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
OUT_DATA = os.path.join(ROOT, "dino8-kernel/tests/extra/data/fam_meshobj_data.h")
OUT_TESTS = os.path.join(ROOT, "dino8-kernel/tests/extra/fam_meshobj_tests.cpp")
OUT_ROWS = os.path.join(ROOT, "tools/xo/family_harness/meshobj_rows.json")
NS = "fam_meshobj"

# ------------------------------------------------------------------ C++ literals
def dl(x):
    if isinstance(x, float) and math.isnan(x): return "std::numeric_limits<double>::quiet_NaN()"
    if isinstance(x, float) and math.isinf(x): return ("-" if x < 0 else "") + "std::numeric_limits<double>::infinity()"
    r = repr(float(x))
    return r if ("." in r or "e" in r or "n" in r) else r + ".0"
def il(v): return "{" + ",".join(str(int(x)) for x in v) + "}"
def dls(v): return "{" + ",".join(dl(x) for x in v) + "}"
def fl(v): return "{" + ",".join(il(f) for f in v) + "}"

CASES = {}
def case(row, label, op, grp, a=(), b=(), c=(), d=(), e=(), faces=(), n0=0, n1=0, n2=0, x=0.0, expi=(), expd=(), tol=0.0, throws=0):
    CASES.setdefault(row, []).append(dict(label=label, op=op, grp=grp, a=list(a), b=list(b), c=list(c), d=list(d), e=list(e),
        faces=[list(q) for q in faces], n0=n0, n1=n1, n2=n2, x=x, expi=list(expi), expd=list(expd), tol=tol, throws=throws))

def emit_case(k):
    return ('{"%s",%d,%d,%s,%s,%s,%s,%s,%s,%d,%d,%d,%s,%s,%s,%s,%d}' % (k["label"], k["op"], k["grp"], il(k["a"]), il(k["b"]), il(k["c"]),
            dls(k["d"]), dls(k["e"]), fl(k["faces"]), k["n0"], k["n1"], k["n2"], dl(k["x"]), il(k["expi"]), dls(k["expd"]), dl(k["tol"]), k["throws"]))

# ------------------------------------------------------------------ oracle: stacks (the active item is kept by identity)
def st_out(ids, act): return [ids.index(act) if act is not None else -1] + list(ids)
def st_in(ids, n0): return list(ids), (ids[n0] if n0 >= 0 else None)
def o_add(ids, act, x):
    assert x not in ids
    return ids + [x], x
def o_remove(ids, act, index):
    new = list(ids); item = new.pop(index)
    if act == item: act = new[min(index, len(new) - 1)] if new else None
    return new, act
def o_move(ids, act, index, step):
    j = index + step
    if j < 0 or j >= len(ids): return list(ids), act
    new = list(ids); new[index], new[j] = ids[j], ids[index]
    return new, act
def o_moveto(ids, act, index, target):
    new = list(ids); item = new.pop(index); new.insert(target, item)
    return new, act

STACKS = [([], -1), ([7], -1), ([7], 0), ([7, 3], -1), ([7, 3], 0), ([7, 3], 1), ([7, 3, 9], 0), ([7, 3, 9], 1), ([7, 3, 9], 2), ([7, 3, 9], -1),
          ([7, 3, 9, 5], 0), ([7, 3, 9, 5], 1), ([7, 3, 9, 5], 2), ([7, 3, 9, 5], 3)]
def lab(ids, n0): return "stack %s active %d" % ("-".join(str(i) for i in ids) or "empty", n0)

def stack_row(rid, op, grp_main, build, refusals):
    for ids, n0 in STACKS:
        for kw in build(ids, n0):
            ni, act = st_in(ids, n0)
            res = kw["oracle"](ni, act)
            case(rid, "%s %s" % (lab(ids, n0), kw["tag"]), op, kw.get("grp", grp_main), a=ids, n0=n0, n1=kw.get("n1", 0), n2=kw.get("n2", 0), expi=st_out(*res))
    for tag, ids, n0, n1, n2 in refusals:
        case(rid, tag, op, 9, a=ids, n0=n0, n1=n1, n2=n2, throws=1)

BAD_STACKS = [("refused: active index past the end", [7, 3], 2), ("refused: active index below -1", [7, 3], -2), ("refused: repeated id", [7, 7], 0),
              ("refused: empty stack with an active index", [], 0)]

# ------------------------------------------------------------------ oracle: material slots (each face is tracked by the id of its slot)
SLOT_STATES = [([], -1, [0, 0]), ([4], 0, [0, 0, 0]), ([4, 8], 1, [0, 1, 1, 0]), ([4, 8], 0, [1, 1, 1]), ([4, 8, 6], 2, [0, 1, 2, 2, 1, 0]), ([4, 8, 6], 0, [2, 2, 0]),
               ([4, 8, 6, 2], 1, [3, 0, 1, 2, 3, 3]), ([4, 8, 6, 2], -1, [0, 1, 2, 3])]
def slot_out(ids, act, faces): return [ids.index(act) if act is not None else -1, len(ids)] + list(ids) + list(faces)
def slot_faces_ids(ids, faces): return [ids[f] if ids else None for f in faces]
def slot_ids_to_faces(new_ids, face_ids, fallback=None):
    return [new_ids.index(i) if i is not None and i in new_ids else 0 for i in face_ids]
def slot_remove(ids, act, faces, k):
    fid = slot_faces_ids(ids, faces); removed = ids[k]
    new, act2 = o_remove(ids, act, k)
    before = ids[k - 1] if k > 0 else (new[0] if new else None)
    fid = [before if i == removed else i for i in fid]
    return new, act2, slot_ids_to_faces(new, fid)
def slot_move(ids, act, faces, k, step):
    fid = slot_faces_ids(ids, faces)
    new, act2 = o_move(ids, act, k, step)
    return new, act2, slot_ids_to_faces(new, fid)

# ------------------------------------------------------------------ oracle: curves
class Cv:
    def __init__(s, pts, tilt, cyc, sel): s.pts, s.tilt, s.cyc, s.sel = list(pts), list(tilt), cyc, sel
def cv_parse(counts, cyc, sel, pos, tilt):
    out, p = [], 0
    for i, n in enumerate(counts):
        pts = [tuple(pos[3 * (p + k):3 * (p + k) + 3]) for k in range(n)]
        out.append(Cv(pts, tilt[p:p + n], cyc[i], sel[i])); p += n
    return out
def cv_flat(cs):
    ints = [len(cs)] + [len(c.pts) for c in cs] + [c.cyc for c in cs] + [c.sel for c in cs]
    ds = [v for c in cs for p in c.pts for v in p] + [t for c in cs for t in c.tilt]
    return ints, ds
def cv_toggle(cs): return [Cv(c.pts, c.tilt, (1 - c.cyc) if (c.sel and len(c.pts) >= 3) else c.cyc, c.sel) for c in cs]
def cv_delete(cs): return [Cv(c.pts, c.tilt, c.cyc, 0) for c in cs if not c.sel]
def cv_dup(cs): return [Cv(c.pts, c.tilt, c.cyc, 0) for c in cs] + [Cv(c.pts, c.tilt, c.cyc, 1) for c in cs if c.sel]
def cv_rev(cs): return [Cv(c.pts[::-1], c.tilt[::-1], c.cyc, c.sel) if c.sel else c for c in cs]
def cv_clear_tilt(cs): return [Cv(c.pts, [0.0] * len(c.pts), c.cyc, c.sel) if c.sel else c for c in cs]
def cv_sep(cs): return [Cv(c.pts, c.tilt, c.cyc, 1) for c in cs if c.sel], [Cv(c.pts, c.tilt, c.cyc, 0) for c in cs if not c.sel]
def cv_sub(cs, cuts):
    out = []
    for c in cs:
        if not c.sel: out.append(c); continue
        m = len(c.pts); pts, tl = [], []
        for i in range(m if c.cyc else m - 1):
            j = (i + 1) % m
            pts.append(c.pts[i]); tl.append(c.tilt[i])
            for k in range(1, cuts + 1):
                t = k / (cuts + 1.0)
                pts.append(tuple(c.pts[i][q] * (1 - t) + c.pts[j][q] * t for q in range(3))); tl.append(c.tilt[i] * (1 - t) + c.tilt[j] * t)
        if not c.cyc: pts.append(c.pts[-1]); tl.append(c.tilt[-1])
        out.append(Cv(pts, tl, c.cyc, c.sel))
    return out
def cv_circle(n, r):
    return [Cv([(r * math.cos(2 * math.pi * k / n), r * math.sin(2 * math.pi * k / n), 0.0) for k in range(n)], [0.0] * n, 1, 1)]
def neighbours(m, cyc, k):
    nb = set()
    if k > 0: nb.add(k - 1)
    if k < m - 1: nb.add(k + 1)
    if cyc and m >= 3: nb.add((k - 1) % m); nb.add((k + 1) % m)
    return nb
def pt_more(counts, cyc, flags):
    out, p = [], 0
    for i, m in enumerate(counts):
        f = flags[p:p + m]
        out += [1 if (f[k] or any(f[q] for q in neighbours(m, cyc[i], k))) else 0 for k in range(m)]; p += m
    return out
def pt_less(counts, cyc, flags):
    out, p = [], 0
    for i, m in enumerate(counts):
        f = flags[p:p + m]
        out += [1 if (f[k] and all(f[q] for q in neighbours(m, cyc[i], k))) else 0 for k in range(m)]; p += m
    return out
def pt_ends(counts, cyc, flags, first, last):
    out, p = [], 0
    for i, m in enumerate(counts):
        f = flags[p:p + m]
        out += [1 if (f[k] or (not cyc[i] and (k < first or k >= m - last))) else 0 for k in range(m)]; p += m
    return out

CURVE_SETS = {  # name: (counts, cyclic, selected, positions, tilts)
    "one open curve": ([4], [0], [1], [0, 0, 0, 1, 0, 0, 2, 1, 0, 3, 1, 1], [0.0, 0.5, 1.0, 1.5]),
    "one closed curve": ([3], [1], [1], [0, 0, 0, 2, 0, 0, 0, 2, 4], [0.1, 0.2, 0.3]),
    "mixed selection": ([2, 3, 4], [0, 1, 0], [1, 0, 1], [0, 0, 0, 1, 1, 1, 5, 0, 0, 6, 0, 0, 6, 1, 0, 9, 9, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0], [0.0, 1.0, 0.25, 0.5, 0.75, -1.0, -2.0, -3.0, -4.0]),
    "nothing selected": ([2, 3], [0, 1], [0, 0], [0, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 1, 1, 1], [0.5, 0.5, 0.5, 0.5, 0.5]),
    "all selected": ([2, 2, 3], [0, 0, 0], [1, 1, 1], [0, 0, 0, 1, 0, 0, 0, 1, 0, 1, 1, 0, 0, 0, 1, 1, 0, 1, 1, 1, 1], [1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0]),
    "single point curves": ([1, 1, 2], [0, 0, 0], [1, 0, 1], [3, 3, 3, 4, 4, 4, 0, 0, 0, 2, 0, 0], [0.7, 0.8, 0.9, 1.0]),
    "short closed 3": ([3, 2], [1, 0], [1, 1], [0, 0, 0, 3, 0, 0, 0, 3, 0, 5, 5, 5, 6, 6, 6], [0.0, 0.3, 0.6, 0.9, 1.2]),
    "no curves": ([], [], [], [], []),
}
def cv_case(row, grp, name, op, fn, n1=0, tol=1e-12):
    counts, cyc, sel, pos, tilt = CURVE_SETS[name]
    cs = fn(cv_parse(counts, cyc, sel, pos, tilt))
    ints, ds = cv_flat(cs)
    case(row, name, op, grp, a=counts, b=cyc, c=sel, d=pos, e=tilt, n1=n1, expi=ints, expd=ds, tol=tol)
def cv_refusals(row, op, n1=0):
    bad = [("refused: flag count differs from curve count", [2], [0, 0], [1], [0] * 6, [0.0] * 2),
           ("refused: point count differs from the counts", [3], [0], [1], [0] * 6, [0.0] * 3),
           ("refused: tilt count differs from the counts", [2], [0], [1], [0] * 6, [0.0] * 3),
           ("refused: curve without a point", [0], [0], [1], [], []),
           ("refused: cyclic curve with 2 points", [2], [1], [1], [0] * 6, [0.0] * 2),
           ("refused: selected flag count differs", [2, 2], [0, 0], [1], [0] * 12, [0.0] * 4)]
    for tag, counts, cyc, sel, pos, tilt in bad:
        case(row, tag, op, 9, a=counts, b=cyc, c=sel, d=pos, e=tilt, n1=n1, throws=1)

# ------------------------------------------------------------------ oracle: soups
def grid_soup(nx, ny):
    v = [(float(i), float(j), 0.0) for j in range(ny + 1) for i in range(nx + 1)]
    f = []
    for j in range(ny):
        for i in range(nx):
            a = j * (nx + 1) + i
            f.append([a, a + 1, a + nx + 2, a + nx + 1])
    return v, f
def cube_soup():
    v = [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (1.0, 1.0, 0.0), (0.0, 1.0, 0.0), (0.0, 0.0, 1.0), (1.0, 0.0, 1.0), (1.0, 1.0, 1.0), (0.0, 1.0, 1.0)]
    return v, [[0, 3, 2, 1], [4, 5, 6, 7], [0, 1, 5, 4], [1, 2, 6, 5], [2, 3, 7, 6], [3, 0, 4, 7]]
def mixed_soup():  # a triangle, a pentagon sharing an edge with it, and a loose vertex 8
    v = [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (0.5, 1.0, 0.0), (1.5, 1.0, 0.0), (2.0, 0.5, 0.0), (1.5, -0.5, 0.0), (7.0, 7.0, 7.0), (8.0, 8.0, 8.0), (9.0, 9.0, 9.0)]
    return v, [[0, 1, 2], [1, 5, 4, 3, 2]]
SOUPS = {"2x2 quad grid": grid_soup(2, 2), "cube": cube_soup(), "triangle and pentagon with loose vertices": mixed_soup(), "single quad": grid_soup(1, 1)}
def s_edges(f):
    es = set()
    for face in f:
        for k in range(len(face)):
            es.add(tuple(sorted((face[k], face[(k + 1) % len(face)]))))
    return sorted(es)
def soup_flat(v, f):
    ints = [len(v), len(f)]
    for face in f: ints += [len(face)] + list(face)
    return ints, [c for p in v for c in p]
def flat3(v): return [c for p in v for c in p]
def s_delete(v, f, kind, items):
    if kind == 0:
        gone = set(items); keep = [i for i in range(len(v)) if i not in gone]; new = {o: n for n, o in enumerate(keep)}
        return [v[i] for i in keep], [[new[c] for c in face] for face in f if not (set(face) & gone)]
    if kind == 1:
        doomed = {tuple(sorted(items[i:i + 2])) for i in range(0, len(items), 2)}
        return list(v), [face for face in f if not any(tuple(sorted((face[k], face[(k + 1) % len(face)]))) in doomed for k in range(len(face)))]
    gone = set(items)
    return list(v), [face for i, face in enumerate(f) if i not in gone]
def s_flush(v, f, frm, to, flags):
    es = s_edges(f)
    def corners_of_edge(i): return set(es[i])
    def edges_of_face(fi): return {tuple(sorted((f[fi][k], f[fi][(k + 1) % len(f[fi])]))) for k in range(len(f[fi]))}
    if frm == to: return list(flags)
    if frm == 0 and to == 1: return [1 if all(flags[c] for c in e) else 0 for e in es]
    if frm == 0 and to == 2: return [1 if all(flags[c] for c in face) else 0 for face in f]
    if frm == 1 and to == 0: return [1 if any(flags[i] and c in es[i] for i in range(len(es))) else 0 for c in range(len(v))]
    if frm == 1 and to == 2: return [1 if all(flags[es.index(e)] for e in edges_of_face(fi)) else 0 for fi in range(len(f))]
    if frm == 2 and to == 0: return [1 if any(flags[fi] and c in f[fi] for fi in range(len(f))) else 0 for c in range(len(v))]
    return [1 if any(flags[fi] and es[i] in edges_of_face(fi) for fi in range(len(f))) else 0 for i in range(len(es))]

# ------------------------------------------------------------------ rows
ROWS = []
def row(id, op, test, statement, clauses, corpus, rest, split_id, ref, tol_text=None, ref_fn=None):
    ROWS.append(dict(id=id, op=op, test=test, statement=statement, clauses=[dict(id="c%d" % (i + 1), text=t) for i, t in enumerate(clauses)], corpus=corpus,
                     rest=rest, split_id=split_id, ref=ref, tol_text=tol_text))
EXACT = "integer lists, ids and flags compare exactly"
STACK_NOTE = "the reference application's own definition of the operator (naming of new items, which item it activates, its undo step, non-geometry side effects) and equality with its output"
SPLIT_NEXT = [7001]
def nid():
    v = SPLIT_NEXT[0]; SPLIT_NEXT[0] += 1; return v

SLOT_IDS = ([7], [7, 3])
# ---- stack rows (modifier stack of an object; the same kernel model)
rid = "D8-BLENDER-OBJECT-0116"
stack_row(rid, 0, 1, lambda ids, n0: [dict(tag="add 11", n1=11, oracle=lambda i, a: o_add(i, a, 11))], [(t + " (add)", i, n, 11, 0) for t, i, n in BAD_STACKS] + [("refused: id already present", [7, 3], 0, 3, 0), ("refused: id already present when it is the only item", [7], -1, 7, 0)])
row(rid, "StackAdd", "extra::FamMeshObjModifierAdd",
    "Add Modifier on an object's modifier stack, read as a stack of distinct item ids with an active index (kernel meshobj::StackAdd): the new item is appended at the end of the stack and becomes the active one, every earlier item keeps its place, an id that is already on the stack and an invalid stack (active index outside the list or below -1, a repeated id, an empty stack with an active index) are refused with an invalid-argument error.",
    ["for every table stack (empty and up to four items, every active index) the result is the old list followed by the new id with the new item active", "an id already present and each kind of invalid stack are refused with an invalid-argument error"],
    "%d table cases over 14 stacks plus %d refusals, expected values from tools/xo/family_harness/gen_meshobj.py", STACK_NOTE, nid(), "StackAdd")

rid = "D8-BLENDER-OBJECT-0126"
stack_row(rid, 1, 1, lambda ids, n0: [dict(tag="remove %d" % i, n1=i, oracle=(lambda ii: lambda s, a: o_remove(s, a, ii))(i)) for i in range(len(ids))],
          [(t + " (remove)", i, n, 0, 0) for t, i, n in BAD_STACKS] + [("refused: index -1", [7, 3], 0, -1, 0), ("refused: index equals the size", [7, 3], 0, 2, 0), ("refused: removing from an empty stack", [], -1, 0, 0)])
row(rid, "StackRemove", "extra::FamMeshObjModifierRemove",
    "Remove Modifier from an object's modifier stack, read as a stack of distinct item ids with an active index (kernel meshobj::StackRemove): the item at the given index is taken out and the others keep their order; an active item that is not removed stays active (its index follows it), and when the active item itself is removed the item that moved into its place becomes active, the last item when it was last, and no item when none is left; an index outside the list and an invalid stack are refused with an invalid-argument error.",
    ["for every table stack, every index and every active index the remaining ids and the active item equal the independently computed ones", "an index below 0 or at the size, removal from an empty stack and each kind of invalid stack are refused with an invalid-argument error"],
    "%d table cases over 14 stacks plus %d refusals, expected values from tools/xo/family_harness/gen_meshobj.py", STACK_NOTE, nid(), "StackRemove")

for rid, name, step, test, stmt_dir in (("D8-BLENDER-OBJECT-0125", "StackMove", -1, "extra::FamMeshObjModifierMoveUp", "above"), ("D8-BLENDER-OBJECT-0123", "StackMove", 1, "extra::FamMeshObjModifierMoveDown", "below")):
    stack_row(rid, 2, 1, (lambda st: lambda ids, n0: [dict(tag="move %d" % i, n1=i, n2=st, oracle=(lambda ii, ss: lambda s, a: o_move(s, a, ii, ss))(i, st)) for i in range(len(ids))])(step),
              [(t + " (move)", i, n, 0, step) for t, i, n in BAD_STACKS] + [("refused: index -1", [7, 3], 0, -1, step), ("refused: index equals the size", [7, 3], 0, 2, step), ("refused: step 0", [7, 3], 0, 0, 0), ("refused: step 2", [7, 3, 9], 0, 0, 2), ("refused: step -2", [7, 3, 9], 0, 2, -2)])
    row(rid, name, test,
        "Move %s on an object's modifier stack, read as a stack of distinct item ids with an active index (kernel meshobj::StackMove with step %d): the item at the given index swaps places with its neighbour %s it and the rest keep their order, the active item stays the same item (its index follows), at the %s end of the stack nothing changes, and an index outside the list, a step other than -1 or 1 and an invalid stack are refused with an invalid-argument error." % (("Up" if step < 0 else "Down"), step, stmt_dir, ("top" if step < 0 else "bottom")),
        ["for every table stack, every index and every active index the new order and the active item equal the independently computed ones, the end positions included", "an index outside the list, a step other than -1 or 1 and each kind of invalid stack are refused with an invalid-argument error"],
        "%d table cases over 14 stacks plus %d refusals, expected values from tools/xo/family_harness/gen_meshobj.py", STACK_NOTE, nid(), "StackMove")

rid = "D8-BLENDER-OBJECT-0124"
stack_row(rid, 3, 1, lambda ids, n0: [dict(tag="move %d to %d" % (i, t), n1=i, n2=t, oracle=(lambda ii, tt: lambda s, a: o_moveto(s, a, ii, tt))(i, t)) for i in range(len(ids)) for t in range(len(ids))],
          [(t + " (move to index)", i, n, 0, 0) for t, i, n in BAD_STACKS] + [("refused: index -1", [7, 3], 0, -1, 0), ("refused: index equals the size", [7, 3], 0, 2, 0), ("refused: target -1", [7, 3], 0, 0, -1), ("refused: target equals the size", [7, 3], 0, 0, 2)])
row(rid, "StackMoveToIndex", "extra::FamMeshObjModifierMoveToIndex",
    "Move to Index on an object's modifier stack, read as a stack of distinct item ids with an active index (kernel meshobj::StackMoveToIndex): the item at the given index is taken out and put back so that it stands at the target index, the others keep their relative order, the active item stays the same item, and an index or a target outside the list and an invalid stack are refused with an invalid-argument error.",
    ["for every table stack, every index, every target and every active index the new order and the active item equal the independently computed ones (including index equal to target)", "an index or target outside the list and each kind of invalid stack are refused with an invalid-argument error"],
    "%d table cases over 14 stacks plus %d refusals, expected values from tools/xo/family_harness/gen_meshobj.py", STACK_NOTE, nid(), "StackMoveToIndex")

rid = "D8-BLENDER-OBJECT-0128"
stack_row(rid, 4, 1, lambda ids, n0: [dict(tag="clear", oracle=lambda s, a: ([], None))], [(t + " (clear)", i, n, 0, 0) for t, i, n in BAD_STACKS])
row(rid, "StackClear", "extra::FamMeshObjModifiersClear",
    "Clear Object Modifiers, read on a stack of distinct item ids with an active index (kernel meshobj::StackClear): every item is removed and no item is active, whatever the stack held; an invalid stack is refused with an invalid-argument error.",
    ["for every table stack the result is the empty stack with active index -1", "each kind of invalid stack is refused with an invalid-argument error"],
    "%d table cases over 14 stacks plus %d refusals, expected values from tools/xo/family_harness/gen_meshobj.py", STACK_NOTE, nid(), "StackClear")

rid = "D8-BLENDER-OBJECT-0127"
stack_row(rid, 5, 1, lambda ids, n0: [dict(tag="activate %d" % i, n1=i, oracle=(lambda ii: lambda s, a: (s, s[ii]))(i)) for i in range(len(ids))],
          [(t + " (set active)", i, n, 0, 0) for t, i, n in BAD_STACKS] + [("refused: index -1", [7, 3], 0, -1, 0), ("refused: index equals the size", [7, 3], 0, 2, 0), ("refused: empty stack", [], -1, 0, 0)])
row(rid, "StackSetActive", "extra::FamMeshObjModifierSetActive",
    "Set Active Modifier, read on a stack of distinct item ids with an active index (kernel meshobj::StackSetActive): the item at the given index becomes the active one and the order is unchanged; an index outside the list and an invalid stack are refused with an invalid-argument error.",
    ["for every table stack, every index and every previous active index the order is unchanged and the active index equals the given index", "an index outside the list, an empty stack and each kind of invalid stack are refused with an invalid-argument error"],
    "%d table cases over 14 stacks plus %d refusals, expected values from tools/xo/family_harness/gen_meshobj.py", STACK_NOTE, nid(), "StackSetActive")

# ---- material slot rows
def slot_case(rid, op, ids, n0, faces, n1, n2, label, grp, oracle):
    ni, act = st_in(ids, n0)
    ids2, act2, faces2 = oracle(ni, act, faces)
    case(rid, label, op, grp, a=ids, b=faces, n0=n0, n1=n1, n2=n2, expi=slot_out(ids2, act2, faces2))
def slot_bad(rid, op, n1=0, n2=0):
    for t, ids, n0 in BAD_STACKS:
        case(rid, t + " (slots)", op, 9, a=ids, b=[0] * 2 if ids else [0], n0=n0, n1=n1, n2=n2, throws=1)
    case(rid, "refused: a face uses slot 2 of 2", op, 9, a=[4, 8], b=[0, 2], n0=0, n1=n1, n2=n2, throws=1)
    case(rid, "refused: a face uses slot -1", op, 9, a=[4, 8], b=[0, -1], n0=0, n1=n1, n2=n2, throws=1)
    case(rid, "refused: a face uses slot 1 with no slot", op, 9, a=[], b=[1], n0=-1, n1=n1, n2=n2, throws=1)

rid = "D8-BLENDER-OBJECT-0103"
for ids, n0, faces in SLOT_STATES:
    slot_case(rid, 6, ids, n0, faces, 11, 0, "slots %s active %d add 11" % ("-".join(map(str, ids)) or "none", n0), 1, lambda i, a, f: (lambda r: (r[0], r[1], f))(o_add(i, a, 11)))
slot_bad(rid, 6, n1=11); case(rid, "refused: slot id already present", 6, 9, a=[4, 8], b=[0, 1], n0=0, n1=8, throws=1)
row(rid, "SlotAdd", "extra::FamMeshObjMaterialSlotAdd",
    "Add Material Slot, read on a list of distinct slot ids with an active slot and a slot index per face (kernel meshobj::SlotAdd): the new slot is appended at the end and becomes active, the slots already there and every face's slot index are unchanged; a slot id already present, a face that uses a slot that does not exist (an index below 0 or past the last slot, any nonzero index when there is no slot) and an invalid slot list are refused with an invalid-argument error.",
    ["for every table state the slot list gains the new id at the end with that slot active and the face indices are unchanged", "a repeated slot id, a face on a missing slot and each kind of invalid slot list are refused with an invalid-argument error"],
    "%d table cases over 8 slot states plus %d refusals, expected values from tools/xo/family_harness/gen_meshobj.py", "the reference application's own definition of the operator (the empty slot it creates, the object types it applies to, its undo step) and equality with its output", nid(), "SlotAdd")

rid = "D8-BLENDER-OBJECT-0108"
for ids, n0, faces in SLOT_STATES:
    for k in range(len(ids)):
        slot_case(rid, 7, ids, n0, faces, k, 0, "slots %s active %d faces %s remove %d" % ("-".join(map(str, ids)), n0, "".join(map(str, faces)), k), 1, (lambda kk: lambda i, a, f: slot_remove(i, a, f, kk))(k))
slot_bad(rid, 7, n1=0); case(rid, "refused: index -1", 7, 9, a=[4, 8], b=[0, 1], n0=0, n1=-1, throws=1); case(rid, "refused: index equals the size", 7, 9, a=[4, 8], b=[0, 1], n0=0, n1=2, throws=1)
case(rid, "refused: nothing to remove", 7, 9, a=[], b=[0], n0=-1, n1=0, throws=1)
row(rid, "SlotRemove", "extra::FamMeshObjMaterialSlotRemove",
    "Remove Material Slot, read on a list of distinct slot ids with an active slot and a slot index per face (kernel meshobj::SlotRemove): the slot at the given index is taken out; a face on a later slot moves down by one index, a face on the removed slot goes to the slot just before it (to slot 0 when the removed slot was the first), faces on earlier slots are unchanged, the active slot follows the stack rule of a removed item, and an index outside the list, a face on a missing slot and an invalid slot list are refused with an invalid-argument error.",
    ["for every table state and every index the slot list, the active slot and the face indices equal the independently computed ones (faces tracked by the id of their slot)", "an index outside the list, nothing to remove, a face on a missing slot and each kind of invalid slot list are refused with an invalid-argument error"],
    "%d table cases over 8 slot states plus %d refusals, expected values from tools/xo/family_harness/gen_meshobj.py", "the reference application's own definition of the operator (which slot the faces of the removed slot take, per-object-type behaviour, its undo step) and equality with its output", nid(), "SlotRemove")

rid = "D8-BLENDER-OBJECT-0107"
for ids, n0, faces in SLOT_STATES:
    for k in range(len(ids)):
        for st in (-1, 1):
            slot_case(rid, 8, ids, n0, faces, k, st, "slots %s active %d faces %s move %d by %d" % ("-".join(map(str, ids)), n0, "".join(map(str, faces)), k, st), 1, (lambda kk, ss: lambda i, a, f: slot_move(i, a, f, kk, ss))(k, st))
slot_bad(rid, 8, n1=0, n2=1); case(rid, "refused: step 0", 8, 9, a=[4, 8], b=[0, 1], n0=0, n1=0, n2=0, throws=1); case(rid, "refused: step 2", 8, 9, a=[4, 8, 6], b=[0, 1], n0=0, n1=0, n2=2, throws=1)
case(rid, "refused: index -1", 8, 9, a=[4, 8], b=[0, 1], n0=0, n1=-1, n2=1, throws=1); case(rid, "refused: index equals the size", 8, 9, a=[4, 8], b=[0, 1], n0=0, n1=2, n2=1, throws=1)
row(rid, "SlotMove", "extra::FamMeshObjMaterialSlotMove",
    "Move Material Slot, read on a list of distinct slot ids with an active slot and a slot index per face (kernel meshobj::SlotMove): the slot at the given index swaps places with its neighbour (step -1 up, 1 down), the faces keep using the same slot (their indices are swapped for the two slots), the active slot stays the same slot, at an end of the list nothing changes, and an index outside the list, a step other than -1 or 1, a face on a missing slot and an invalid slot list are refused with an invalid-argument error.",
    ["for every table state, every index and both steps the slot order, the active slot and the face indices equal the independently computed ones (faces tracked by the id of their slot), the end positions included", "an index outside the list, a step other than -1 or 1, a face on a missing slot and each kind of invalid slot list are refused with an invalid-argument error"],
    "%d table cases over 8 slot states plus %d refusals, expected values from tools/xo/family_harness/gen_meshobj.py", "the reference application's own definition of the operator (direction names, per-object-type behaviour, its undo step) and equality with its output", nid(), "SlotMove")

rid = "D8-BLENDER-OBJECT-0109"
for ids, n0, faces in SLOT_STATES:
    slot_case(rid, 9, ids, n0, faces, 0, 0, "slots %s active %d faces %s remove all" % ("-".join(map(str, ids)) or "none", n0, "".join(map(str, faces))), 1, lambda i, a, f: ([], None, [0] * len(f)))
slot_bad(rid, 9)
row(rid, "SlotRemoveAll", "extra::FamMeshObjMaterialSlotsRemoveAll",
    "Remove All Material Slots, read on a list of distinct slot ids with an active slot and a slot index per face (kernel meshobj::SlotRemoveAll): no slot is left, no slot is active and every face has index 0, whatever the state was; a face on a missing slot and an invalid slot list are refused with an invalid-argument error.",
    ["for every table state the result has no slot, active index -1 and all face indices 0", "a face on a missing slot and each kind of invalid slot list are refused with an invalid-argument error"],
    "%d table cases over 8 slot states plus %d refusals, expected values from tools/xo/family_harness/gen_meshobj.py", "the reference application's own definition of the operator and equality with its output", nid(), "SlotRemoveAll")

# ---- curve rows
CR_REST = "the reference application's own definition of the operator on hair curves (its selection domain, attributes, surface binding and undo step) and equality with its output"
def curve_row(rid, op, ref, test, stmt, clauses, fn, names, extra=None, n1=0, nref=6, nsets=None):
    for nm in names: cv_case(rid, 1, nm, op, fn, n1=n1)
    if extra: extra()
    cv_refusals(rid, op, n1=n1)
    row(rid, ref, test, stmt, clauses, "%d table cases over " + str(len(names) if nsets is None else nsets) + " curve sets plus %d refusals, expected values from tools/xo/family_harness/gen_meshobj.py", CR_REST, nid(), ref)
ALLN = ["one open curve", "one closed curve", "mixed selection", "nothing selected", "all selected", "single point curves", "short closed 3", "no curves"]
INCONS = "an inconsistent curve set (flag counts, point counts, a curve without points, a cyclic curve with fewer than 3 points) is refused with an invalid-argument error"
curve_row("D8-BLENDER-CURVES-0007", 10, "CurvesToggleCyclic", "extra::FamMeshObjCurvesCyclicToggle",
    "Toggle Cyclic on a hair-curve set held as point counts, cyclic flags, selection flags, positions and tilts (kernel meshobj::CurvesToggleCyclic): the cyclic flag of every selected curve with at least 3 points is flipped, selected curves with fewer than 3 points, unselected curves, positions, tilts and the selection stay as they were, and " + INCONS + ".",
    ["every table set returns the independently computed flags with positions, tilts, counts and selection unchanged, the 2-point and 3-point boundary and the unselected curves included", INCONS],
    cv_toggle, ALLN)
curve_row("D8-BLENDER-CURVES-0008", 11, "CurvesDelete", "extra::FamMeshObjCurvesDelete",
    "Delete on a hair-curve set held as point counts, cyclic flags, selection flags, positions and tilts (kernel meshobj::CurvesDelete): every selected curve is removed with all its points, the other curves keep their order, flags, positions and tilts, nothing is selected afterwards, and " + INCONS + ".",
    ["every table set returns the independently computed remaining curves (selection cleared), including the empty result and the unchanged result of nothing selected", INCONS],
    cv_delete, ALLN)
curve_row("D8-BLENDER-CURVES-0010", 12, "CurvesDuplicate", "extra::FamMeshObjCurvesDuplicate",
    "Duplicate on a hair-curve set held as point counts, cyclic flags, selection flags, positions and tilts (kernel meshobj::CurvesDuplicate): a copy of every selected curve (same points, tilts and cyclic flag) is appended after all existing curves in their original order, the copies are selected and the originals are not, unselected curves are unchanged, and " + INCONS + ".",
    ["every table set returns the originals (deselected) followed by the selected copies, including the unchanged result of nothing selected", INCONS],
    cv_dup, ALLN)
curve_row("D8-BLENDER-CURVES-0030", 13, "CurvesReverse", "extra::FamMeshObjCurvesSwitchDirection",
    "Switch Direction on a hair-curve set held as point counts, cyclic flags, selection flags, positions and tilts (kernel meshobj::CurvesReverse): the points and tilts of every selected curve are listed in reverse order, unselected curves, counts, cyclic flags and the selection stay as they were, and " + INCONS + ".",
    ["every table set returns the independently computed reversed point and tilt lists for the selected curves only", INCONS],
    cv_rev, ALLN)
curve_row("D8-BLENDER-CURVES-0031", 15, "CurvesClearTilt", "extra::FamMeshObjCurvesClearTilt",
    "Clear Tilt on a hair-curve set held as point counts, cyclic flags, selection flags, positions and tilts (kernel meshobj::CurvesClearTilt): the tilt of every point of every selected curve becomes 0, unselected curves, positions, counts and flags stay as they were, and " + INCONS + ".",
    ["every table set returns tilt 0 on the points of selected curves and the original tilt elsewhere", INCONS],
    cv_clear_tilt, ALLN)
curve_row("D8-BLENDER-CURVES-0024", 16, "CurvesSeparate", "extra::FamMeshObjCurvesSeparate",
    "Separate on a hair-curve set held as point counts, cyclic flags, selection flags, positions and tilts (kernel meshobj::CurvesSeparate): the selected curves go to a first set (still selected) and the others to a second set (not selected), each in the original order with its points, tilts and flags unchanged, and " + INCONS + ".",
    ["every table set returns the independently computed pair of sets, including an empty first set (nothing selected) and an empty second set (all selected)", INCONS],
    lambda cs: None, [], nsets=len(ALLN))
# separate needs its own expected values (two sets concatenated): rebuild the cases of the row
CASES["D8-BLENDER-CURVES-0024"] = []
for nm in ALLN:
    counts, cyc, sel, pos, tilt = CURVE_SETS[nm]
    p1, p2 = cv_sep(cv_parse(counts, cyc, sel, pos, tilt)); i1, d1 = cv_flat(p1); i2, d2 = cv_flat(p2)
    case("D8-BLENDER-CURVES-0024", nm, 16, 1, a=counts, b=cyc, c=sel, d=pos, e=tilt, expi=i1 + i2, expd=d1 + d2, tol=1e-12)
cv_refusals("D8-BLENDER-CURVES-0024", 16)

def sub_extra():
    for cuts in (1, 2, 3, 5, 64):
        for nm in ("one open curve", "mixed selection", "short closed 3"):
            counts, cyc, sel, pos, tilt = CURVE_SETS[nm]
            cs = cv_sub(cv_parse(counts, cyc, sel, pos, tilt), cuts); ints, ds = cv_flat(cs)
            case("D8-BLENDER-CURVES-0028", "%s cuts %d" % (nm, cuts), 14, 2, a=counts, b=cyc, c=sel, d=pos, e=tilt, n1=cuts, expi=ints, expd=ds, tol=1e-12)
    for cuts in (0, -1, 65):
        case("D8-BLENDER-CURVES-0028", "refused: cuts %d" % cuts, 14, 9, a=[2], b=[0], c=[1], d=[0, 0, 0, 1, 1, 1], e=[0.0, 1.0], n1=cuts, throws=1)
rid = "D8-BLENDER-CURVES-0028"
for nm in ALLN:
    counts, cyc, sel, pos, tilt = CURVE_SETS[nm]
    cs = cv_sub(cv_parse(counts, cyc, sel, pos, tilt), 1); ints, ds = cv_flat(cs)
    case(rid, nm + " cuts 1", 14, 1, a=counts, b=cyc, c=sel, d=pos, e=tilt, n1=1, expi=ints, expd=ds, tol=1e-12)
sub_extra()
cv_refusals(rid, 14, n1=1)
row(rid, "CurvesSubdivide", "extra::FamMeshObjCurvesSubdivide",
    "Subdivide on a hair-curve set held as point counts, cyclic flags, selection flags, positions and tilts (kernel meshobj::CurvesSubdivide): every selected curve gets `cuts` (1 to 64) new points on each of its segments, at the fractions k/(cuts+1) of the segment with positions and tilts interpolated linearly, the closing segment of a cyclic curve included, so a curve of m points becomes m + cuts*(m-1) points (open) or m*(1+cuts) (cyclic); unselected curves, flags and selection are unchanged; cuts outside 1 to 64 are refused with an invalid-argument error, and " + INCONS + ".",
    ["with one cut every table set returns the independently computed points and tilts (midpoints), selected and unselected curves, open, closed and single-point curves", "with 2, 3, 5 and 64 cuts the interpolation fractions, new counts and tilts equal the independently computed ones", "cuts of 0, -1 and 65, and an inconsistent curve set are refused with an invalid-argument error"],
    "%d table cases over curve sets and cut counts plus %d refusals, expected values from tools/xo/family_harness/gen_meshobj.py", CR_REST, nid(), "CurvesSubdivide")

rid = "D8-BLENDER-CURVES-0002"
for n, r in ((3, 1.0), (4, 2.0), (5, 0.5), (8, 3.25), (12, 1.0), (64, 0.001)):
    ints, ds = cv_flat(cv_circle(n, r))
    case(rid, "circle %d points radius %g" % (n, r), 17, 1, n1=n, x=r, expi=ints, expd=ds, tol=1e-12)
for n, r in ((2, 1.0), (0, 1.0), (-4, 1.0), (4, 0.0), (4, -1.0), (4, float("nan")), (4, float("inf"))):
    case(rid, "refused: %d points radius %s" % (n, r), 17, 9, n1=n, x=r, throws=1)
row(rid, "CurvesAddCircle", "extra::FamMeshObjCurvesAddCircle",
    "Add Circle as a hair-curve primitive (kernel meshobj::CurvesAddCircle): one cyclic, selected curve of n >= 3 points at the angles 2 pi k / n on the circle of the given positive finite radius about the origin in the plane z = 0, with all tilts 0; fewer than 3 points and a radius that is not positive and finite are refused with an invalid-argument error.",
    ["every table circle returns n points on the circle at the closed-form angles (within 1e-12), one cyclic selected curve, tilts 0", "2 or fewer points, radius 0, negative, NaN or infinite are refused with an invalid-argument error"],
    "%d table cases (6 circles) and %d refusals, expected values from tools/xo/family_harness/gen_meshobj.py", "the reference application's own definition of the primitive (its default size, point count, orientation, curve type and the placement of the new object) and equality with its output", nid(), "CurvesAddCircle")

# point selection
PT_SETS = [("one open curve of 5", [5], [0]), ("one closed curve of 5", [5], [1]), ("closed 3 and open 4", [3, 4], [1, 0]), ("single points", [1, 1, 2], [0, 0, 0]), ("open 2 and open 6", [2, 6], [0, 0]), ("closed 4", [4], [1])]
def pt_flags_sets(n):
    out = [[0] * n, [1] * n, [1] + [0] * (n - 1), [0] * (n - 1) + [1], [1, 0] * (n // 2) + [1] * (n % 2), ([0] * (n // 2) + [1] * (n - n // 2))]
    if n > 2: out.append([0, 1] + [0] * (n - 2)); out.append([1] * (n - 1) + [0])
    return out
def pt_rows(rid, op, fn, ref, test, stmt, clauses, extra_params=None):
    for nm, counts, cyc in PT_SETS:
        n = sum(counts)
        for fs in pt_flags_sets(n):
            for (p1, p2) in (extra_params or [(0, 0)]):
                case(rid, "%s flags %s%s" % (nm, "".join(map(str, fs)), (" first %d last %d" % (p1, p2)) if extra_params else ""), op, 1, a=counts, b=cyc, c=fs, n1=p1, n2=p2, expi=fn(counts, cyc, fs, p1, p2))
    case(rid, "refused: flag count differs from the point count", op, 9, a=[3], b=[0], c=[1, 0], throws=1)
    case(rid, "refused: cyclic curve with 2 points", op, 9, a=[2], b=[1], c=[0, 0], throws=1)
    case(rid, "refused: curve without a point", op, 9, a=[0], b=[0], c=[], throws=1)
    row(rid, ref, test, stmt, clauses, "%d table cases over 6 curve layouts and up to 8 selection patterns each, plus %d refusals, expected values from tools/xo/family_harness/gen_meshobj.py", CR_REST, nid(), ref)
rid = "D8-BLENDER-CURVES-0018"
pt_rows(rid, 18, pt_ends, "PointsSelectEnds", "extra::FamMeshObjCurvesSelectEnds",
    "Select Ends on hair-curve points (kernel meshobj::PointsSelectEnds): the first `first` and the last `last` points of every curve that is not cyclic are added to the selection (counts above the curve's length are capped at it, 0 adds nothing), points already selected stay selected, cyclic curves have no ends and are unchanged; a negative count, a flag list that is not one per point and an inconsistent curve set are refused with an invalid-argument error.",
    ["every table layout, selection pattern and (first, last) pair returns the independently computed flags, with caps at the curve length and cyclic curves unchanged", "a flag list of the wrong length, a cyclic curve of 2 points and a curve without points are refused with an invalid-argument error"],
    extra_params=[(1, 1), (1, 0), (0, 1), (2, 1), (0, 0), (9, 0), (0, 9)])
case(rid, "refused: negative first", 18, 9, a=[3], b=[0], c=[0, 0, 0], n1=-1, n2=0, throws=1); case(rid, "refused: negative last", 18, 9, a=[3], b=[0], c=[0, 0, 0], n1=0, n2=-1, throws=1)
rid = "D8-BLENDER-CURVES-0022"
pt_rows(rid, 19, lambda counts, cyc, fs, p1, p2: pt_more(counts, cyc, fs), "PointsSelectMore", "extra::FamMeshObjCurvesSelectMore",
    "Select More on hair-curve points (kernel meshobj::PointsSelectMore): a point is selected afterwards when it or a neighbour along its curve was selected, the neighbours of a point of a cyclic curve wrap round and an open curve's end points have one neighbour, curves do not affect each other; a flag list that is not one per point and an inconsistent curve set are refused with an invalid-argument error.",
    ["every table layout and selection pattern returns the independently computed flags, with wrap-round on closed curves and no spill across curves", "a flag list of the wrong length, a cyclic curve of 2 points and a curve without points are refused with an invalid-argument error"])
rid = "D8-BLENDER-CURVES-0019"
pt_rows(rid, 20, lambda counts, cyc, fs, p1, p2: pt_less(counts, cyc, fs), "PointsSelectLess", "extra::FamMeshObjCurvesSelectLess",
    "Select Less on hair-curve points (kernel meshobj::PointsSelectLess): a point stays selected only when it was selected and every neighbour along its curve was selected too (wrap-round on closed curves, one neighbour at the ends of an open curve, a single point of a curve has no neighbour and stays), unselected points stay unselected; a flag list that is not one per point and an inconsistent curve set are refused with an invalid-argument error.",
    ["every table layout and selection pattern returns the independently computed flags, with wrap-round on closed curves and single-point curves staying selected", "a flag list of the wrong length, a cyclic curve of 2 points and a curve without points are refused with an invalid-argument error"])

# ---- soup rows
def soup_case(rid, nm, op, grp, v, f, **kw): case(rid, nm, op, grp, d=flat3(v), faces=f, **kw)
BADSOUPS = [("refused: face with 2 corners", [(0.0, 0.0, 0.0)] * 3, [[0, 1]]), ("refused: corner out of range", [(0.0, 0.0, 0.0)] * 3, [[0, 1, 3]]), ("refused: negative corner", [(0.0, 0.0, 0.0)] * 3, [[0, 1, -1]]), ("refused: repeated corner", [(0.0, 0.0, 0.0)] * 3, [[0, 1, 1]])]
SR_REST = "the reference application's own definition of the operator (its loose edges and vertices, selection after the call, per-element data, its undo step) and equality with its output"
rid = "D8-BLENDER-MESH-0020"
for nm, (v, f) in SOUPS.items():
    nv, nf = len(v), len(f); es = s_edges(f)
    picks = [[0], [nv - 1], [0, 1], [0, 0], list(range(nv)), []]
    for p in picks:
        nv2, f2 = s_delete(v, f, 0, p); ints, ds = soup_flat(nv2, f2)
        soup_case(rid, "%s delete vertices %s" % (nm, p), 21, 1, v, f, a=p, n1=0, expi=ints, expd=ds, tol=1e-12)
    for p in ([0], [nf - 1], [0, 0], list(range(nf)), []):
        v2, f2 = s_delete(v, f, 2, p); ints, ds = soup_flat(v2, f2)
        soup_case(rid, "%s delete faces %s" % (nm, p), 21, 3, v, f, a=p, n1=2, expi=ints, expd=ds, tol=1e-12)
    for p in ([es[0]], [es[-1]], [es[0], es[0]], [es[0], es[-1]], []):
        flatp = [x for e in p for x in e]
        v2, f2 = s_delete(v, f, 1, flatp); ints, ds = soup_flat(v2, f2)
        soup_case(rid, "%s delete edges %s" % (nm, p), 21, 2, v, f, a=flatp, n1=1, expi=ints, expd=ds, tol=1e-12)
    for e in es:
        v2, f2 = s_delete(v, f, 1, list(e)); ints, ds = soup_flat(v2, f2)
        soup_case(rid, "%s delete the single edge %s" % (nm, e), 21, 2, v, f, a=list(e), n1=1, expi=ints, expd=ds, tol=1e-12)
    flatp = [es[0][1], es[0][0]]
    v2, f2 = s_delete(v, f, 1, flatp); ints, ds = soup_flat(v2, f2)
    soup_case(rid, "%s delete edge given in reverse order" % nm, 21, 2, v, f, a=flatp, n1=1, expi=ints, expd=ds, tol=1e-12)
v, f = SOUPS["2x2 quad grid"]
for tag, kind, items in (("vertex -1", 0, [-1]), ("vertex past the end", 0, [9]), ("face -1", 2, [-1]), ("face past the end", 2, [4]), ("odd edge items", 1, [0, 1, 2]), ("edge that is not in the soup", 1, [0, 4]), ("edge with an unknown vertex", 1, [0, 20])):
    soup_case(rid, "refused: " + tag, 21, 9, v, f, a=items, n1=kind, throws=1)
for tag, bv, bf in BADSOUPS: soup_case(rid, tag + " (delete)", 21, 9, bv, bf, a=[0], n1=0, throws=1)
row(rid, "SoupDelete", "extra::FamMeshObjMeshDelete",
    "Delete in mesh edit mode, read on a polygon soup (vertex positions and faces of at least three distinct corners; kernel meshobj::SoupDelete): deleting vertices removes them and every face that uses one and renumbers the remaining vertices in order; deleting edges (pairs of an existing edge in either order) removes every face that has such an edge and keeps all vertices; deleting faces removes just those faces and keeps all vertices; repeats count once, other faces and positions are unchanged; a vertex or face id out of range, an odd number of edge items, an edge that is not in the soup and an invalid soup are refused with an invalid-argument error.",
    ["deleting vertices returns the independently computed surviving faces with renumbered corners and surviving positions on every table soup", "deleting edges (either vertex order, repeats) returns the independently computed surviving faces with all vertices kept", "deleting faces returns the independently computed face list with all vertices kept", "ids out of range, an odd edge list, a missing edge and an invalid soup are refused with an invalid-argument error"],
    "%d table cases over 4 soups (a quad grid, a cube, a triangle with a pentagon and loose vertices, one quad) plus %d refusals, expected values from tools/xo/family_harness/gen_meshobj.py", SR_REST, nid(), "SoupDelete")

rid = "D8-BLENDER-MESH-0050"
for nm, (v, f) in SOUPS.items():
    nv = len(v)
    for p in ([], [0], [nv - 1], [1, 0], [0, 0, 1], list(range(nv))):
        ids = sorted(set(p)); nvs = [nv + i for i in range(len(ids))]
        ints = [nv + len(ids), len(ids)] + nvs + [x for i, c in zip(ids, nvs) for x in (i, c)]
        ds = flat3(v) + flat3([v[i] for i in ids])
        soup_case(rid, "%s extrude vertices %s" % (nm, p), 22, 1, v, f, a=p, expi=ints, expd=ds, tol=1e-12)
v, f = SOUPS["single quad"]
for tag, items in (("vertex -1", [-1]), ("vertex past the end", [4])): soup_case(rid, "refused: " + tag, 22, 9, v, f, a=items, throws=1)
for tag, bv, bf in BADSOUPS: soup_case(rid, tag + " (extrude)", 22, 9, bv, bf, a=[0], throws=1)
row(rid, "SoupExtrudeVertices", "extra::FamMeshObjMeshExtrudeVertices",
    "Extrude Only Vertices, read on a polygon soup (kernel meshobj::SoupExtrudeVertices): every listed vertex (each once, in ascending order) gets a copy at the same position appended after the existing vertices and one new edge from the original to its copy, faces and existing positions are unchanged, the copies are reported by id; an empty list changes nothing; a vertex id out of range and an invalid soup are refused with an invalid-argument error.",
    ["on every table soup and vertex list the new vertex ids, new edges and positions equal the independently computed ones, repeats and order of the list not mattering", "a vertex id out of range and each kind of invalid soup are refused with an invalid-argument error"],
    "%d table cases over 4 soups and 6 vertex lists plus %d refusals, expected values from tools/xo/family_harness/gen_meshobj.py", "the reference application's own definition of the operator (its selection after the call, the move that follows, which elements it accepts) and equality with its output", nid(), "SoupExtrudeVertices")

rid = "D8-BLENDER-MESH-0132"
MODES = ["vertex", "edge", "face"]
for nm, (v, f) in SOUPS.items():
    es = s_edges(f); cnt = (len(v), len(es), len(f))
    ints = [x for e in es for x in e]
    case(rid, nm + " edge list", 25, 2, d=flat3(v), faces=f, expi=ints)
    for frm in range(3):
        for to in range(3):
            n = cnt[frm]
            pats = [[0] * n, [1] * n, [1] + [0] * (n - 1), [0] * (n - 1) + [1], [1, 1] + [0] * (n - 2) if n > 1 else [1], [(i // 2 + i) % 2 for i in range(n)], [(i * 3 + 1) % 2 for i in range(n)]]
            for fs in pats:
                case(rid, "%s %s to %s flags %s" % (nm, MODES[frm], MODES[to], "".join(map(str, fs))), 23, 1 if frm != to else 3, a=fs, d=flat3(v), faces=f, n1=frm, n2=to, expi=s_flush(v, f, frm, to, fs))
# vertex-selection patterns that select a whole face or edge (needed to see the "all corners" rule fire) on each soup
for nm, (v, f) in SOUPS.items():
    for fi, face in enumerate(f):
        fs = [1 if i in face else 0 for i in range(len(v))]
        case(rid, "%s vertex to face and edge with face %d's corners selected" % (nm, fi), 23, 1, a=fs, d=flat3(v), faces=f, n1=0, n2=2, expi=s_flush(v, f, 0, 2, fs))
        case(rid, "%s vertex to edge with face %d's corners selected" % (nm, fi), 23, 1, a=fs, d=flat3(v), faces=f, n1=0, n2=1, expi=s_flush(v, f, 0, 1, fs))
        es = s_edges(f); efs = [1 if (e[0] in face and e[1] in face and (e in {tuple(sorted((face[k], face[(k + 1) % len(face)]))) for k in range(len(face))})) else 0 for e in es]
        case(rid, "%s edge to face with face %d's edges selected" % (nm, fi), 23, 1, a=efs, d=flat3(v), faces=f, n1=1, n2=2, expi=s_flush(v, f, 1, 2, efs))
v, f = SOUPS["2x2 quad grid"]
case(rid, "refused: vertex flags one short", 23, 9, a=[0] * 8, d=flat3(v), faces=f, n1=0, n2=1, throws=1)
case(rid, "refused: edge flags one long", 23, 9, a=[0] * 13, d=flat3(v), faces=f, n1=1, n2=0, throws=1)
case(rid, "refused: face flags one short", 23, 9, a=[0] * 3, d=flat3(v), faces=f, n1=2, n2=0, throws=1)
case(rid, "refused: same-kind flags of the wrong length", 23, 9, a=[0] * 3, d=flat3(v), faces=f, n1=0, n2=0, throws=1)
for tag, bv, bf in BADSOUPS: case(rid, tag + " (flush)", 23, 9, a=[0, 0, 0], d=flat3(bv), faces=bf, n1=0, n2=1, throws=1)
for tag, bv, bf in BADSOUPS[:1]: case(rid, tag + " (edge list)", 25, 9, d=flat3(bv), faces=bf, throws=1)
row(rid, "SelectionFlush", "extra::FamMeshObjMeshSelectMode",
    "Select Mode in mesh edit mode, read as carrying a selection from one element kind to another on a polygon soup (kernel meshobj::SelectionFlush with the unordered corner pairs listed in ascending order by meshobj::EdgeList): to a larger element (vertex to edge, vertex to face, edge to face) it is selected only when all its corners or sides are selected, to a smaller element (edge to vertex, face to vertex, face to edge) it is selected when it belongs to a selected larger element, the same kind is unchanged; a flag list that does not match the element count and an invalid soup are refused with an invalid-argument error.",
    ["the edge list of every table soup is the sorted list of distinct unordered corner pairs", "every conversion between the three kinds on every table soup and selection pattern equals the independently computed flags, with the all-corners rule firing on whole faces and edges", "the same-kind conversion returns the flags unchanged", "a flag list of the wrong length and each kind of invalid soup are refused with an invalid-argument error"],
    "%d table cases over 4 soups, 9 kind pairs and several selection patterns plus %d refusals, expected values from tools/xo/family_harness/gen_meshobj.py", "the reference application's own definition of the mode switch (its flush rules for mixed selections, hidden elements, its undo step) and equality with its output", nid(), "SelectionFlush")

for rid, kind, nm_ref, test, word in (("D8-BLENDER-MESH-0075", 0, "seam", "extra::FamMeshObjMeshMarkSeam", "seam"), ("D8-BLENDER-MESH-0076", 1, "sharp", "extra::FamMeshObjMeshMarkSharp", "sharp")):
    pats = []
    for n in (1, 3, 4):
        for sel in itertools.product([0, 1], repeat=n):
            pats.append((n, list(sel)))
    for n, sel in pats:
        for clear in (0, 1):
            seam = [1, 0, 1, 0][:n]; sharp = [0, 1, 1, 0][:n]
            s2 = list(seam); h2 = list(sharp)
            tgt = s2 if kind == 0 else h2
            for i in range(n):
                if sel[i]: tgt[i] = 0 if clear else 1
            case(rid, "mark %s %s selection %s" % (word, "clear" if clear else "set", "".join(map(str, sel))), 24, 1, a=seam, b=sharp, c=sel, n1=kind, n2=clear, expi=s2 + h2)
    case(rid, "empty edge lists", 24, 1, a=[], b=[], c=[], n1=kind, n2=0, expi=[])
    case(rid, "refused: selection one short", 24, 9, a=[0, 0, 0], b=[0, 0, 0], c=[1, 1], n1=kind, n2=0, throws=1)
    case(rid, "refused: sharp list one short", 24, 9, a=[0, 0, 0], b=[0, 0], c=[1, 1, 1], n1=kind, n2=0, throws=1)
    case(rid, "refused: seam list one long", 24, 9, a=[0, 0, 0, 0], b=[0, 0, 0], c=[1, 1, 1], n1=kind, n2=1, throws=1)
    other = "sharp" if kind == 0 else "seam"
    row(rid, "MarkEdges", test,
        "%s in mesh edit mode (kernel meshobj::MarkEdges with kind %s): the %s flag of every selected edge is set (or cleared when the clear option is on), unselected edges and the %s flags are left as they were, an empty edge list stays empty; lists of different lengths are refused with an invalid-argument error." % ("Mark Seam" if kind == 0 else "Mark Sharp", word, word, other),
        ["for every table of seam and sharp flags, every selection pattern of up to 4 edges and both settings the flags equal the independently computed ones, the other kind untouched", "lists of different lengths are refused with an invalid-argument error"],
        "%d table cases (all selection patterns of 1, 3 and 4 edges, set and clear, plus an empty list) plus %d refusals, expected values from tools/xo/family_harness/gen_meshobj.py", "the reference application's own definition of the operator (the edge flag's use in unwrapping or shading, undo, the mesh data it is stored in) and equality with its output", nid(), "MarkEdges")

# ---- hide and reveal (existing kernel functions)
def hide_o(hid, sel, uns):
    chosen = [(not s) if uns else bool(s) for s in sel]
    nh = [1 if (h or c) else 0 for h, c in zip(hid, chosen)]
    return nh + [1 if (s and not x) else 0 for s, x in zip(sel, nh)]
def reveal_o(hid, sel, select): return [0] * len(hid) + [1 if (s or (select and h)) else 0 for h, s in zip(hid, sel)]
def hr_cases(rid, op, fn, flagname, ref, test, stmt, clauses):
    for n in (0, 1, 2, 3):
        for hid in itertools.product([0, 1], repeat=n):
            for sel in itertools.product([0, 1], repeat=n):
                if any(h and s for h, s in zip(hid, sel)): continue
                for opt in (0, 1):
                    case(rid, "hidden %s selected %s %s %d" % ("".join(map(str, hid)) or "none", "".join(map(str, sel)) or "none", flagname, opt), op, 1, a=list(hid), b=list(sel), n1=opt, expi=fn(list(hid), list(sel), opt))
    case(rid, "refused: element both hidden and selected", op, 9, a=[1, 0], b=[1, 0], n1=0, throws=1)
    case(rid, "refused: element both hidden and selected, option on", op, 9, a=[0, 1], b=[0, 1], n1=1, throws=1)
    case(rid, "refused: lists differ in length", op, 9, a=[0, 0, 0], b=[0, 0], n1=0, throws=1)
    row(rid, ref, test, stmt, clauses, "%d table cases (every hidden and selected pattern of up to 3 elements without a hidden-and-selected element, both option settings) plus %d refusals, expected values from tools/xo/family_harness/gen_meshobj.py", "the reference application's own definition of the operator on mesh elements (vertex, edge and face hiding rules and how it flushes between element kinds, its undo step) and equality with its output", nid(), ref)
hr_cases("D8-BLENDER-MESH-0063", 26, hide_o, "unselected", "HideElements", "extra::FamMeshObjMeshHide",
    "Hide in mesh edit mode, read on one flag per element (kernel HideElements of src/objops_sq29.cpp): the selected elements (or, with the unselected option, the unselected ones) become hidden in addition to those already hidden, and afterwards no hidden element is selected; an element that is both hidden and selected and lists of different lengths are refused with an invalid-argument error.",
    ["for every table state and both options the hidden and selected lists equal the independently computed ones", "an element that is hidden and selected and lists of different lengths are refused with an invalid-argument error"])
hr_cases("D8-BLENDER-MESH-0112", 27, reveal_o, "select", "RevealElements", "extra::FamMeshObjMeshReveal",
    "Reveal Hidden in mesh edit mode, read on one flag per element (kernel RevealElements of src/objops_sq29.cpp): nothing is hidden afterwards, the elements that were hidden become selected when the select option is on, otherwise the selection is unchanged and the previously selected elements stay selected; an element that is both hidden and selected and lists of different lengths are refused with an invalid-argument error.",
    ["for every table state and both options the hidden and selected lists equal the independently computed ones", "an element that is hidden and selected and lists of different lengths are refused with an invalid-argument error"])

# ------------------------------------------------------------------ output
def main():
    ids = [r["id"] for r in ROWS]
    assert len(ids) == len(set(ids)), "duplicate row"
    out_rows = []
    data = ["// GENERATED by tools/xo/family_harness/gen_meshobj.py - do not edit; regenerate with the script.",
            "// Expected values come from the Python oracle (a separate formulation of each operation), not from the C++ under test.",
            "#pragma once", "#include <limits>", '#include "../fam_meshobj_types.h"', "", "namespace %s {" % NS, ""]
    tests = ["// GENERATED by tools/xo/family_harness/gen_meshobj.py - do not edit; regenerate with the script.",
             "// One registered test per Register row; each runs only its own row's cases from data/fam_meshobj_data.h through fam_meshobj_support.h.",
             '#include "data/fam_meshobj_data.h"', '#include "fam_meshobj_support.h"', '#include "test_registry.h"', ""]
    for r in ROWS:
        cs = CASES[r["id"]]
        nclause = len(r["clauses"])
        throws = [k for k in cs if k["throws"]]
        for k in cs:
            if k["throws"]: k["grp"] = 0
        groups = sorted(set(k["grp"] for k in cs if not k["throws"]))
        has_ref = any("refused" in c["text"] for c in r["clauses"])
        assert has_ref == bool(throws), (r["id"], has_ref, len(throws))
        gneed = nclause - (1 if has_ref else 0)
        assert groups == list(range(1, gneed + 1)), (r["id"], groups, gneed)
        var = "k" + r["id"].split("-")[-1] + "_" + r["id"].split("-")[2].lower()
        data.append("static const std::vector<%s::Case> %s = {" % (NS, var))
        for k in cs: data.append("    " + emit_case(k) + ",")
        data += ["};", ""]
        body = ["D8_EXTRA_TEST(%s) {" % r["test"].split("::")[1], "  const std::vector<%s::Case>& cases = %s::%s;" % (NS, NS, var)]
        for gi in range(1, gneed + 1):
            body += ["  // clause: %s c%d" % (r["id"], gi), '  %s::CheckGroup("%s", cases, %d);' % (NS, r["id"], gi)]
        if has_ref:
            body += ["  // clause: %s c%d" % (r["id"], nclause), '  %s::CheckRefusals("%s", cases);' % (NS, r["id"])]
        body += ["}", ""]
        tests += body
        corpus_t = r["corpus"]
        n = len(cs)
        if corpus_t.count("%d") == 2: corpus = corpus_t % (n - len(throws), len(throws))
        else: raise SystemExit("corpus template needs two %d: " + r["id"])
        tol = {"class": "ABS", "threshold": EXACT + "; numbers within 1e-12 absolute (a 0.1 percent error in a coordinate or tilt is caught by the table values, which are of order 1)"} if any(k["expd"] for k in cs) else {"class": "EXACT", "threshold": EXACT}
        notes = ("P2 meshobj 2026-12-30: table-driven family test (tests/extra/fam_meshobj_tests.cpp, data from tools/xo/family_harness/gen_meshobj.py) of the kernel function %s "
                 "(%s); statement narrowed to the model the table pins; the reference application's own definition and the part not pinned live in D8-BLENDER-SPLITB-%d; "
                 "the operations take their arguments by const reference and return new values, so that the input is unchanged is an API guarantee that this test does not check; "
                 "comparison with the reference application's own output data is not claimed." % (r["ref"], "existing code in src/objops_sq29.cpp" if r["ref"] in ("HideElements", "RevealElements") else "new code in src/meshobj_sq32.cpp", r["split_id"]))
        out_rows.append({"id": r["id"], "op": r["ref"], "test": r["test"], "statement": r["statement"], "clauses": r["clauses"], "corpus": corpus,
                         "tolerance": tol, "notes": notes, "rest": r["rest"], "split_id": "D8-BLENDER-SPLITB-%d" % r["split_id"]})
    data += ["}  // namespace %s" % NS, ""]
    texts = {OUT_DATA: "\n".join(data), OUT_TESTS: "\n".join(tests), OUT_ROWS: json.dumps(out_rows, indent=1, sort_keys=True) + "\n"}
    if "--check" in sys.argv:
        bad = [p for p, t in texts.items() if not os.path.exists(p) or open(p, encoding="utf-8").read() != t]
        if bad:
            print("DIFFERS: %s" % bad); sys.exit(1)
        print("meshobj outputs identical"); return
    os.makedirs(os.path.dirname(OUT_DATA), exist_ok=True)
    for p, t in texts.items():
        with open(p, "w", encoding="utf-8", newline="\n") as f: f.write(t)
    print("rows %d, cases %d" % (len(ROWS), sum(len(v) for v in CASES.values())))

if __name__ == "__main__":
    main()
