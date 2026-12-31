#!/usr/bin/env python3
"""Independent oracle for the census31 batch: Blender editor operator rows (sequencer, grease pencil, clip, mask) rewritten into a Dino 8 operator model.

Writes dino8-kernel/tests/extra/data/fam_censusthirtyone_data.h, dino8-kernel/tests/extra/fam_censusthirtyone_tests.cpp and
tools/xo/family_harness/censusthirtyone_rows.json.  Nothing here calls the repository.  The spec table SPEC below is Dino 8's own definition of each operator
(names, scopes, ranges, enums and defaults are chosen here from the row text, none is a vendor value).  The oracle `run` is a separate Python implementation of
that spec on plain dicts; the expected documents are text written by `save` (the same text format, written independently).  Python 3.9, standard library only.

    python3 tools/xo/family_harness/gen_censusthirtyone.py          # regenerate
    python3 tools/xo/family_harness/gen_censusthirtyone.py --check  # fail when a committed output differs
"""
import copy
import json
import os
import random
import re
import sys
import zlib
from fractions import Fraction as F

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
NS = "fam_censusthirtyone"
HEADER = "dino8-editor-document 1"

# ------------------------------------------------------------------------------------------------------------------------------ spec table
# id of the Register row -> (dino operator, kind, collection, parameters).  Kinds: flag, selall, more, less, ends, alt, share, bykind, box, circle, lasso, remove,
# add, dup, move, reverse, field, range, snap, swap.
SPEC = [
    ("D8-BLENDER-SEQUENCE-0026", "strips.lock", "flag", "strips", dict(flag="lock", val=1, scope="selected")),
    ("D8-BLENDER-SEQUENCE-0109", "strips.unlock", "flag", "strips", dict(flag="lock", val=0, scope="selected")),
    ("D8-BLENDER-SEQUENCE-0033", "strips.mute", "flag", "strips", dict(flag="mute", val=1, scope="selected")),
    ("D8-BLENDER-GREASEPE-0034", "layers.hide", "flag", "layers", dict(flag="hid", val=1, scope="selected")),
    ("D8-BLENDER-GREASEPE-0043", "layers.reveal", "flag", "layers", dict(flag="hid", val=0, scope="all")),
    ("D8-BLENDER-GREASEPE-0036", "layers.lock_all", "flag", "layers", dict(flag="lock", val=1, scope="all")),
    ("D8-BLENDER-GREASEPE-0035", "layers.isolate", "flag", "layers", dict(flag="hid", val=1, scope="unselected")),
    ("D8-BLENDER-GREASEPE-0045", "materials.hide", "flag", "materials", dict(flag="hid", val=1, scope="selected")),
    ("D8-BLENDER-GREASEPE-0050", "materials.reveal", "flag", "materials", dict(flag="hid", val=0, scope="all")),
    ("D8-BLENDER-GREASEPE-0048", "materials.lock_unselected", "flag", "materials", dict(flag="lock", val=1, scope="unselected")),
    ("D8-BLENDER-CLIP-0034", "tracks.hide", "flag", "tracks", dict(flag="hid", val=1, scope="selected")),
    ("D8-BLENDER-MASK-0013", "splines.hide", "flag", "splines", dict(flag="hid", val=1, scope="selected")),
    ("D8-BLENDER-MASK-0012", "splines.reveal", "flag", "splines", dict(flag="hid", val=0, scope="all")),
    ("D8-BLENDER-SEQUENCE-0060", "strips.select_all", "selall", "strips", {}),
    ("D8-BLENDER-GREASEPE-0071", "strokes.select_all", "selall", "strokes", {}),
    ("D8-BLENDER-CLIP-0050", "tracks.select_all", "selall", "tracks", {}),
    ("D8-BLENDER-MASK-0026", "points.select_all", "selall", "points", {}),
    ("D8-BLENDER-SEQUENCE-0071", "strips.select_more", "more", "strips", {}),
    ("D8-BLENDER-SEQUENCE-0068", "strips.select_less", "less", "strips", {}),
    ("D8-BLENDER-GREASEPE-0078", "strokes.select_more", "more", "strokes", {}),
    ("D8-BLENDER-GREASEPE-0076", "strokes.select_less", "less", "strokes", {}),
    ("D8-BLENDER-MASK-0033", "points.select_more", "more", "points", {}),
    ("D8-BLENDER-MASK-0030", "points.select_less", "less", "points", {}),
    ("D8-BLENDER-SEQUENCE-0069", "strips.select_linked", "share", "strips", dict(field="group", anchor="selected")),
    ("D8-BLENDER-SEQUENCE-0064", "strips.select_grouped", "share", "strips", dict(field="group", anchor="active")),
    ("D8-BLENDER-CLIP-0053", "tracks.select_grouped", "share", "tracks", dict(field="group", anchor="active")),
    ("D8-BLENDER-SEQUENCE-0062", "strips.select_by_type", "bykind", "strips", {}),
    ("D8-BLENDER-GREASEPE-0073", "strokes.select_by_type", "bykind", "strokes", {}),
    ("D8-BLENDER-GREASEPE-0080", "strokes.select_similar", "share", "strokes", dict(field="kind", anchor="selected")),
    ("D8-BLENDER-GREASEPE-0074", "strokes.select_ends", "ends", "strokes", {}),
    ("D8-BLENDER-GREASEPE-0072", "strokes.select_alternate", "alt", "strokes", {}),
    ("D8-BLENDER-SEQUENCE-0061", "strips.select_box", "box", "strips", {}),
    ("D8-BLENDER-CLIP-0051", "tracks.select_box", "box", "tracks", {}),
    ("D8-BLENDER-MASK-0027", "points.select_box", "box", "points", {}),
    ("D8-BLENDER-CLIP-0052", "tracks.select_circle", "circle", "tracks", {}),
    ("D8-BLENDER-MASK-0028", "points.select_circle", "circle", "points", {}),
    ("D8-BLENDER-CLIP-0054", "tracks.select_lasso", "lasso", "tracks", {}),
    ("D8-BLENDER-MASK-0029", "points.select_lasso", "lasso", "points", {}),
    ("D8-BLENDER-SEQUENCE-0012", "strips.delete", "remove", "strips", dict(scope="selected")),
    ("D8-BLENDER-GREASEPE-0042", "layers.remove_active", "remove", "layers", dict(scope="active")),
    ("D8-BLENDER-CLIP-0019", "tracks.delete", "remove", "tracks", dict(scope="selected")),
    ("D8-BLENDER-CLIP-0017", "markers.delete", "remove", "markers", dict(scope="selected")),
    ("D8-BLENDER-MASK-0007", "points.delete", "remove", "points", dict(scope="selected")),
    ("D8-BLENDER-SEQUENCE-0057", "strips.add_scene", "add", "strips", dict(base="Scene", kind=1, a=1, b=100)),
    ("D8-BLENDER-SEQUENCE-0031", "strips.add_movie", "add", "strips", dict(base="Movie", kind=2, a=1, b=250)),
    ("D8-BLENDER-GREASEPE-0028", "layers.add", "add", "layers", dict(base="Layer", kind=0, a=0, b=1)),
    ("D8-BLENDER-MASK-0015", "mask_layers.add", "add", "mask_layers", dict(base="MaskLayer", kind=0, a=0, b=1)),
    ("D8-BLENDER-GPENCIL-0003", "annotations.add", "add", "annotations", dict(base="Note", kind=3, a=0, b=0)),
    ("D8-BLENDER-SEQUENCE-0014", "strips.duplicate", "dup", "strips", {}),
    ("D8-BLENDER-MASK-0008", "splines.duplicate", "dup", "splines", {}),
    ("D8-BLENDER-GREASEPE-0029", "layers.duplicate", "dup", "layers", {}),
    ("D8-BLENDER-GREASEPE-0041", "layers.move", "move", "layers", {}),
    ("D8-BLENDER-MASK-0014", "mask_layers.move", "move", "mask_layers", {}),
    ("D8-BLENDER-MASK-0040", "splines.switch_direction", "reverse", "splines", {}),
    ("D8-BLENDER-SEQUENCE-0080", "strips.set_color_tag", "field", "strips", dict(field="tag", lo=0, hi=9, names=None)),
    ("D8-BLENDER-GREASEPE-0086", "strokes.set_curve_type", "field", "strokes", dict(field="kind", lo=0, hi=3, names=["CATMULL", "POLY", "BEZIER", "NURBS"])),
    ("D8-BLENDER-GREASEPE-0092", "strokes.set_opacity", "field", "strokes", dict(field="a", lo=0.0, hi=1.0, names=None)),
    ("D8-BLENDER-SEQUENCE-0074", "strips.set_range_to_strips", "range", "strips", {}),
    ("D8-BLENDER-SEQUENCE-0076", "strips.snap", "snap", "strips", {}),
    ("D8-BLENDER-SEQUENCE-0093", "strips.swap", "swap", "strips", {}),
]

# ------------------------------------------------------------------------------------------------------------------------------ documents
FLAGS = ("sel", "hid", "lock", "mute")


def fmt(v):
    return "%.10g" % v


def item(i, name=None, **kw):
    d = dict(id=i, name=name or "N%d" % i, sel=0, hid=0, lock=0, mute=0, group=0, kind=0, tag=0, x=0, y=0, a=0, b=0)
    d.update(kw)
    return d


def collection(items, active=0, nxt=None):
    mx = max([it["id"] for it in items] + [0])
    return {"active": active, "next": nxt if nxt else mx + 1, "items": items}


def exactnum(v):
    """full precision text (shortest text that reads back as the same double); used for table inputs that carry more than 10 significant digits"""
    return repr(v) if isinstance(v, float) else str(v)


def save(doc, exact=False):
    """the saved text of a document; numbers print with 10 significant digits, or, with exact, in full precision (a document text to be loaded, not a saved one)"""
    nf = exactnum if exact else fmt
    out = [HEADER]
    for k in sorted(doc["settings"]):
        out.append("setting %s=%s" % (k, doc["settings"][k]))
    for cname in sorted(doc["cols"]):
        c = doc["cols"][cname]
        out.append("collection %s active=%d next=%d" % (cname, c["active"], c["next"]))
        for it in c["items"]:
            out.append("item id=%d name=%s sel=%d hid=%d lock=%d mute=%d group=%d kind=%d tag=%d x=%s y=%s a=%s b=%s" % (
                it["id"], it["name"], it["sel"], it["hid"], it["lock"], it["mute"], it["group"], it["kind"], it["tag"], nf(it["x"]), nf(it["y"]), nf(it["a"]), nf(it["b"])))
    return "\n".join(out) + "\n"


def mkdoc(coll, items, active=0, nxt=None, settings=None):
    """the document under test: the operator's collection plus an unrelated one that must never change"""
    other = [item(1, "Other1", sel=1, hid=1, group=2, kind=3, tag=4, x=1.5, y=-2, a=0.123456789051, b=1.2345678956e-7), item(2, "Other2", lock=1, mute=1, x=7, y=1234567.8912345)]
    cols = {coll: collection(items, active, nxt), "zz_other": collection(other, 2)}
    st = {"keep": "7"}
    if settings:
        st.update(settings)
    return {"settings": st, "cols": cols}


def noisy(rng, n, prefix, sel, **extra):
    """n items with random flags, groups, kinds and positions; sel is the list of selection flags"""
    items = []
    for i in range(n):
        it = item(i + 1, "%s%d" % (prefix, i + 1), sel=sel[i], hid=rng.randint(0, 1), lock=rng.randint(0, 1), mute=rng.randint(0, 1), group=rng.randint(0, 3), kind=rng.randint(0, 4),
                  tag=rng.randint(0, 9), x=rng.randint(-3, 6), y=rng.randint(-3, 6), a=rng.randint(0, 20), b=rng.randint(1, 9))
        it.update(extra)
        items.append(it)
    return items


# ------------------------------------------------------------------------------------------------------------------------------ the oracle
def unique(items, base):
    names = set(it["name"] for it in items)
    if base not in names:
        return base
    n = 1
    while "%s.%03d" % (base, n) in names:
        n += 1
    return "%s.%03d" % (base, n)


# a whole decimal text: an optional sign and decimal digits only (no spaces, no digit separators, no other bases)
INT_RE = re.compile(r"[+-]?[0-9]+\Z")
# a decimal number text: optional sign, digits with an optional point (at least one digit), optional decimal exponent
NUM_RE = re.compile(r"[+-]?([0-9]+\.?[0-9]*|\.[0-9]+)([eE][+-]?[0-9]+)?\Z")


def is_int(s):
    if not s or not INT_RE.match(s):
        return None
    v = int(s, 10)
    return v if -1000000 <= v <= 1000000 else None


def is_num(s):
    if not s or not NUM_RE.match(s):
        return None
    v = float(s)
    return v if abs(v) != float("inf") else None


def pnpoly(pts, x, y):
    """even-odd crossing test (the published PNPOLY rule), exact in rationals"""
    px, py = F(x), F(y)
    inside = False
    j = len(pts) - 1
    for i in range(len(pts)):
        xi, yi = F(pts[i][0]), F(pts[i][1])
        xj, yj = F(pts[j][0]), F(pts[j][1])
        if (yi > py) != (yj > py) and px < (xj - xi) * (py - yi) / (yj - yi) + xi:
            inside = not inside
        j = i
    return inside


def region(c, args, test):
    mode = args.get("mode", "SET")
    if mode not in ("SET", "EXTEND", "SUBTRACT"):
        return "unknown mode"
    for it in c["items"]:
        h = test(it)
        it["sel"] = int(h) if mode == "SET" else int(bool(it["sel"]) or h) if mode == "EXTEND" else int(bool(it["sel"]) and not h)
    return None


def run(kind, coll, p, doc, args):
    """returns (message or None, new document); the document is returned unchanged for a refusal"""
    d = copy.deepcopy(doc)
    c = d["cols"].setdefault(coll, {"active": 0, "next": 1, "items": []})
    its = c["items"]
    sel = [it for it in its if it["sel"]]
    msg = None
    if kind == "flag":
        sc = p["scope"]
        tgt = [it for it in its if (sc == "all" or (sc == "selected" and it["sel"]) or (sc == "unselected" and not it["sel"]))]
        if not tgt:
            return "no item in scope", doc
        for it in tgt:
            it[p["flag"]] = p["val"]
    elif kind == "selall":
        act = args.get("action", "TOGGLE")
        if act not in ("SELECT", "DESELECT", "INVERT", "TOGGLE"):
            return "unknown action", doc
        anysel = len(sel) > 0
        for it in its:
            it["sel"] = {"SELECT": 1, "DESELECT": 0, "INVERT": 1 - it["sel"], "TOGGLE": 0 if anysel else 1}[act]
    elif kind in ("more", "less"):
        old = [it["sel"] for it in its]
        n = len(old)
        for i, it in enumerate(its):
            left = old[i - 1] if i > 0 else 0
            right = old[i + 1] if i + 1 < n else 0
            it["sel"] = int(old[i] or left or right) if kind == "more" else int(old[i] and left and right)
    elif kind == "ends":
        if not its:
            return "no items", doc
        for i, it in enumerate(its):
            it["sel"] = int(i == 0 or i == len(its) - 1)
    elif kind == "alt":
        if not sel:
            return "nothing selected", doc
        for k, it in enumerate(sel):
            it["sel"] = int(k % 2 == 0)
    elif kind == "share":
        anchors = sel if p["anchor"] == "selected" else [it for it in its if c["active"] and it["id"] == c["active"]]
        if not anchors:
            return ("nothing selected" if p["anchor"] == "selected" else "no active item"), doc
        vals = set(a[p["field"]] for a in anchors)
        for it in its:
            if it[p["field"]] in vals:
                it["sel"] = 1
    elif kind == "bykind":
        k = is_int(args.get("kind", ""))
        if k is None or k < 0:
            return "argument kind must be a whole number from 0", doc
        for it in its:
            it["sel"] = int(it["kind"] == k)
    elif kind in ("box", "circle"):
        keys = ["x0", "y0", "x1", "y1"] if kind == "box" else ["cx", "cy", "r"]
        vals = []
        for kk in keys:
            v = is_num(args.get(kk))
            if v is None:
                return "argument %s must be a finite number" % kk, doc
            vals.append(v)
        if kind == "box":
            xlo, xhi, ylo, yhi = min(vals[0], vals[2]), max(vals[0], vals[2]), min(vals[1], vals[3]), max(vals[1], vals[3])
            msg = region(c, args, lambda it: xlo <= it["x"] <= xhi and ylo <= it["y"] <= yhi)
        else:
            if not vals[2] > 0:
                return "radius must be above zero", doc
            msg = region(c, args, lambda it: (F(it["x"]) - F(vals[0])) ** 2 + (F(it["y"]) - F(vals[1])) ** 2 <= F(vals[2]) ** 2)
    elif kind == "lasso":
        if "points" not in args:
            return "argument points is missing", doc
        pts = []
        for part in args["points"].split(";"):
            xy = part.split(",")
            if len(xy) != 2 or is_num(xy[0]) is None or is_num(xy[1]) is None:
                return "a lasso point must be x,y", doc
            pts.append((is_num(xy[0]), is_num(xy[1])))
        if len(pts) < 3:
            return "a lasso needs at least three points", doc
        msg = region(c, args, lambda it: pnpoly(pts, it["x"], it["y"]))
    elif kind == "remove":
        sc = p["scope"]
        gone = [it for it in its if (it["sel"] if sc == "selected" else (c["active"] != 0 and it["id"] == c["active"]))]
        if not gone:
            return "no item in scope", doc
        c["items"] = [it for it in its if it not in gone]
        if c["active"] and c["active"] not in [it["id"] for it in c["items"]]:
            c["active"] = 0
    elif kind == "add":
        name = p["base"]
        if "name" in args:
            if not args["name"] or any(ch in args["name"] for ch in " =\n\t"):
                return "a name must not be empty or hold a space or an equals sign", doc
            name = args["name"]
        k = p["kind"]
        if "kind" in args:
            k = is_int(args["kind"])
            if k is None or not 0 <= k <= 15:
                return "kind must be a whole number from 0 to 15", doc
        new = item(c["next"], unique(its, name), sel=1, kind=k, a=p["a"], b=p["b"])
        for it in its:
            it["sel"] = 0
        c["next"] += 1
        c["active"] = new["id"]
        its.append(new)
    elif kind == "dup":
        if not sel:
            return "nothing selected", doc
        for it in its:
            it["sel"] = 0
        for src in sel:
            cp = dict(src)
            cp["id"] = c["next"]
            c["next"] += 1
            cp["name"] = unique(its, src["name"])
            cp["sel"] = 1
            its.append(cp)
            c["active"] = cp["id"]
    elif kind == "move":
        dr = args.get("direction", "UP")
        if dr not in ("UP", "DOWN"):
            return "direction must be UP or DOWN", doc
        pos = [i for i, it in enumerate(its) if c["active"] and it["id"] == c["active"]]
        if not pos:
            return "no active item", doc
        i = pos[0]
        j = i - 1 if dr == "UP" else i + 1
        if j < 0 or j >= len(its):
            return "already at the end of the list", doc
        its[i], its[j] = its[j], its[i]
    elif kind == "reverse":
        if len(sel) < 2:
            return "select at least two items", doc
        slots = [i for i, it in enumerate(its) if it["sel"]]
        chosen = [its[i] for i in slots]
        for i, it in zip(slots, reversed(chosen)):
            its[i] = it
    elif kind == "field":
        v = args.get("value")
        if v is None:
            return "argument value is missing", doc
        if p["names"]:
            if v not in p["names"]:
                return "value is not one of " + "|".join(p["names"]), doc
            val = p["names"].index(v)
        elif p["field"] in ("a", "b"):
            val = is_num(v)
            if val is None or not p["lo"] <= val <= p["hi"]:
                return "value must be a number from %s to %s" % (fmt(p["lo"]), fmt(p["hi"])), doc
        else:
            val = is_int(v)
            if val is None or not p["lo"] <= val <= p["hi"]:
                return "value must be a whole number from %s to %s" % (fmt(p["lo"]), fmt(p["hi"])), doc
        if not sel:
            return "nothing selected", doc
        for it in sel:
            it[p["field"]] = val
    elif kind == "range":
        if not sel:
            return "nothing selected", doc
        d["settings"]["range_start"] = fmt(min(it["a"] for it in sel))
        d["settings"]["range_end"] = fmt(max(it["a"] + it["b"] for it in sel))
    elif kind == "snap":
        v = is_num(args.get("to"))
        if v is None:
            return "argument to must be a finite number", doc
        if not sel:
            return "nothing selected", doc
        for it in sel:
            it["a"] = v
    elif kind == "swap":
        if len(sel) != 2:
            return "select exactly two items", doc
        sel[0]["a"], sel[1]["a"] = sel[1]["a"], sel[0]["a"]
    if msg:
        return msg, doc
    return None, d


# ------------------------------------------------------------------------------------------------------------------------------ case builders
def sels(*rows):
    return [list(r) for r in rows]


def case_list(kind, coll, p, rng):
    """list of (label, args, document) for one operator"""
    out = []

    def add(label, args, items, active=0, nxt=None, settings=None, exact=False):
        out.append((label, args, mkdoc(coll, items, active, nxt, settings), exact))

    if kind == "flag":
        add("mixed selection and mixed flags", {}, noisy(rng, 5, "F", [1, 0, 1, 0, 0]))
        add("only the last item selected", {}, noisy(rng, 4, "F", [0, 0, 0, 1]))
        add("everything selected", {}, noisy(rng, 3, "F", [1, 1, 1]))
        add("nothing selected", {}, noisy(rng, 3, "F", [0, 0, 0]))
        add("everything selected and every flag already set", {}, [item(i, "F%d" % i, sel=1, hid=1, lock=1, mute=1) for i in (1, 2)])
        add("everything unselected and every flag clear", {}, [item(i, "F%d" % i, sel=0) for i in (1, 2, 3)])
        add("empty collection", {}, [])
        add("one selected item among unselected ones", {}, noisy(rng, 6, "F", [0, 0, 1, 0, 0, 0]), active=3)
    elif kind == "selall":
        for act in ("SELECT", "DESELECT", "INVERT", "TOGGLE", None):
            args = {"action": act} if act else {}
            add("mixed selection, action %s" % (act or "default"), args, noisy(rng, 5, "S", [1, 0, 0, 1, 0]))
            add("nothing selected, action %s" % (act or "default"), args, noisy(rng, 3, "S", [0, 0, 0]))
        add("everything selected, action TOGGLE", {"action": "TOGGLE"}, noisy(rng, 3, "S", [1, 1, 1]))
        add("empty collection, action SELECT", {"action": "SELECT"}, [])
        add("lower case action", {"action": "select"}, noisy(rng, 2, "S", [0, 1]))
        add("empty action", {"action": ""}, noisy(rng, 2, "S", [0, 1]))
    elif kind in ("more", "less"):
        for pat in ((0, 1, 0, 0, 0), (1, 0, 0, 0, 1), (1, 1, 1, 1, 1), (0, 0, 0, 0, 0), (0, 1, 1, 0, 1, 1, 1), (1, 1, 0, 1, 0, 0, 1), (1,), (0,), (1, 1), (0, 1, 1, 1, 0)):
            add("pattern %s" % "".join(map(str, pat)), {}, noisy(rng, len(pat), "M", list(pat)))
        add("empty collection", {}, [])
    elif kind == "ends":
        for pat in ((0, 1, 0, 1, 1), (1, 1, 1), (0, 0, 0, 0), (1,), (0, 1), (0, 0, 0, 0, 0, 1, 0)):
            add("pattern %s" % "".join(map(str, pat)), {}, noisy(rng, len(pat), "E", list(pat)))
        add("empty collection", {}, [])
    elif kind == "alt":
        for pat in ((1, 1, 1, 1, 1), (0, 1, 1, 0, 1, 1, 0, 1), (1, 0, 0, 0, 0), (0, 0, 0, 1), (1, 1)):
            add("pattern %s" % "".join(map(str, pat)), {}, noisy(rng, len(pat), "A", list(pat)))
        add("nothing selected", {}, noisy(rng, 3, "A", [0, 0, 0]))
        add("empty collection", {}, [])
    elif kind == "share":
        fld = p["field"]
        other = "kind" if fld == "group" else "group"
        base = [item(1, "H1", **{fld: 1, other: 7}), item(2, "H2", **{fld: 2, other: 7}), item(3, "H3", **{fld: 1, other: 8}), item(4, "H4", **{fld: 3, other: 8}), item(5, "H5", **{fld: 2, other: 9}), item(6, "H6", **{fld: 0, other: 9})]
        if p["anchor"] == "selected":
            for sl, label in (([0, 1, 0, 0, 0, 0], "one selected"), ([1, 0, 0, 0, 0, 1], "two selected, one value 0"), ([0, 0, 0, 1, 0, 0], "the only one with its value"), ([1, 1, 1, 1, 1, 1], "all selected"), ([0, 0, 0, 0, 0, 0], "nothing selected")):
                its = copy.deepcopy(base)
                for it, s in zip(its, sl):
                    it["sel"] = s
                add(label, {}, its, active=1)
            add("empty collection", {}, [])
        else:
            for act, sl, label in ((1, [0, 0, 0, 0, 0, 0], "active item 1"), (2, [0, 0, 0, 0, 0, 0], "active item 2"), (4, [0, 0, 0, 0, 0, 0], "active item 4 alone"), (6, [0, 0, 0, 0, 0, 0], "active item 6 with value 0"),
                                   (3, [0, 1, 0, 0, 0, 0], "an earlier selection is kept"), (0, [0, 1, 0, 0, 0, 0], "no active item")):
                its = copy.deepcopy(base)
                for it, s in zip(its, sl):
                    it["sel"] = s
                add(label, {}, its, active=act)
    elif kind == "bykind":
        base = noisy(rng, 6, "K", [1, 0, 0, 1, 0, 0])
        for i, kd in enumerate((0, 1, 2, 2, 5, 1)):
            base[i]["kind"] = kd
        for k in ("0", "1", "2", "5", "9", "+2"):
            add("kind %s" % k, {"kind": k}, copy.deepcopy(base))
        for bad in ("-1", "x", "2.5", "", "1e1", " 1", "1_0", "0x1"):
            add("bad kind %r" % bad, {"kind": bad}, copy.deepcopy(base))
        add("kind missing", {}, copy.deepcopy(base))
        add("empty collection", {"kind": "1"}, [])
    elif kind == "box":
        pos = [(1, 3), (0.5, 3), (4, 3), (4.5, 3), (2, 2), (2, 1.5), (2, 5), (2, 5.5), (2.5, 3.5),
               (4.0001, 3), (0.9999, 3), (2, 5.0001), (2, 1.9999), (3.9999, 3), (1.0001, 3), (2, 4.9999), (2, 2.0001)]
        mk = lambda sl: [item(i + 1, "B%d" % (i + 1), sel=sl[i], x=pos[i][0], y=pos[i][1]) for i in range(len(pos))]
        s0 = [0] * len(pos)
        s1 = [1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 1, 1, 1, 0, 0, 1, 0]
        add("edges inside and outside, mode default", {"x0": "1", "y0": "2", "x1": "4", "y1": "5"}, mk(s0))
        add("corners given in the opposite order", {"x0": "4", "y0": "5", "x1": "1", "y1": "2"}, mk(s0))
        add("mixed corner order", {"x0": "4", "y0": "2", "x1": "1", "y1": "5"}, mk(s1))
        add("vertical corners reversed", {"x0": "1", "y0": "5", "x1": "4", "y1": "2"}, mk(s1))
        for m in ("SET", "EXTEND", "SUBTRACT"):
            add("mode %s over a mixed selection" % m, {"x0": "1", "y0": "2", "x1": "4", "y1": "5", "mode": m}, mk(s1))
        add("degenerate box on one point", {"x0": "2", "y0": "2", "x1": "2", "y1": "2"}, [item(1, "B1", x=2, y=2, sel=0), item(2, "B2", x=2, y=2.5, sel=1)])
        add("negative coordinates", {"x0": "-3", "y0": "-3", "x1": "-1", "y1": "-0.5"}, [item(1, "B1", x=-3, y=-3), item(2, "B2", x=-1, y=-0.5), item(3, "B3", x=-0.5, y=-1), item(4, "B4", x=-2, y=-2)])
        add("thin box", {"x0": "1", "y0": "2", "x1": "4", "y1": "2"}, mk(s0))
        add("empty collection", {"x0": "0", "y0": "0", "x1": "1", "y1": "1"}, [])
        for key in ("x0", "y0", "x1", "y1"):
            a = {"x0": "1", "y0": "2", "x1": "4", "y1": "5"}
            del a[key]
            add("missing %s" % key, a, mk(s0))
        add("not a number", {"x0": "a", "y0": "2", "x1": "4", "y1": "5"}, mk(s0))
        add("a number with a digit separator", {"x0": "1_0", "y0": "2", "x1": "4", "y1": "5"}, mk(s0))
        add("a number with a plus sign", {"x0": "+1", "y0": "2", "x1": "+4.0", "y1": "5"}, mk(s0))
        add("a number with a leading space", {"x0": " 1", "y0": "2", "x1": "4", "y1": "5"}, mk(s0))
        add("a number with a trailing space", {"x0": "1 ", "y0": "2", "x1": "4", "y1": "5"}, mk(s0))
        add("infinite corner", {"x0": "1", "y0": "2", "x1": "inf", "y1": "5"}, mk(s0))
        add("not-a-number corner", {"x0": "1", "y0": "2", "x1": "4", "y1": "nan"}, mk(s0))
        for um in ("ADD", "", "extend", "subtract", "SET "):
            add("unknown mode %r" % um, {"x0": "1", "y0": "2", "x1": "4", "y1": "5", "mode": um}, mk(s1))
    elif kind == "circle":
        pos = [(4, 6), (4, 6.5), (1, 7), (1, 7.5), (-4, 2), (-4.5, 2), (1, 2), (6, 3), (3, 4),
               (4.003, 6.004), (6.005, 2), (-4.005, 2), (1, 7.005), (1, -3.005), (3.997, 5.996), (5.995, 2), (-3.995, 2), (1, 6.995), (1, -2.995),
               (6.002, 2), (-4.002, 2), (1, 7.002), (1, -3.002)]  # the last four lie 0.04 percent of the radius outside the circle of radius 5
        mk = lambda sl: [item(i + 1, "C%d" % (i + 1), sel=sl[i], x=pos[i][0], y=pos[i][1]) for i in range(len(pos))]
        s0 = [0] * len(pos)
        s1 = [1, 0, 0, 1, 0, 1, 0, 0, 1, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0]
        base = {"cx": "1", "cy": "2", "r": "5"}
        add("boundary points in and out, mode default", base, mk(s0))
        for m in ("SET", "EXTEND", "SUBTRACT"):
            b = dict(base)
            b["mode"] = m
            add("mode %s over a mixed selection" % m, b, mk(s1))
        add("small radius", {"cx": "1", "cy": "2", "r": "0.5"}, mk(s0))
        add("tiny positive radius", {"cx": "1", "cy": "2", "r": "1e-12"}, mk(s1))
        add("tiny positive radius, only the centre item and a near neighbour", {"cx": "1", "cy": "2", "r": "1e-12"}, [item(1, "C1", x=1, y=2), item(2, "C2", x=1.000000001, y=2), item(3, "C3", x=1, y=2.000000001, sel=1)])
        add("empty collection", base, [])
        for r in ("0", "-1", "-0.5", "nan", "inf", "x", "1_0", "5_"):
            add("radius %s" % r, {"cx": "1", "cy": "2", "r": r}, mk(s0))
        for key in ("cx", "cy", "r"):
            a = dict(base)
            del a[key]
            add("missing %s" % key, a, mk(s0))
        for um in ("ADD", "", "extend", "subtract", "SET "):
            b = dict(base)
            b["mode"] = um
            add("unknown mode %r" % um, b, mk(s1))
    elif kind == "lasso":
        sq = "0,0;4,0;4,4;0,4"
        pos = [(2, 2), (5, 2), (-1, 2), (2, 5), (2, -1), (0, 2), (4, 2), (2, 0), (2, 4), (0, 0), (4, 4)]
        mk = lambda sl: [item(i + 1, "L%d" % (i + 1), sel=sl[i], x=pos[i][0], y=pos[i][1]) for i in range(len(pos))]
        s0 = [0] * 11
        s1 = [0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1]
        add("square, inside, outside and on the edges", {"points": sq}, mk(s0))
        add("square in reverse order", {"points": "0,4;4,4;4,0;0,0"}, mk(s0))
        for m in ("SET", "EXTEND", "SUBTRACT"):
            add("square, mode %s over a mixed selection" % m, {"points": sq, "mode": m}, mk(s1))
        lp = [(1, 5), (4, 4), (4, 1), (3, 3), (1, 1), (5, 1), (2.5, 2.5), (1, 3), (5, 5)]
        mkl = lambda: [item(i + 1, "L%d" % (i + 1), x=lp[i][0], y=lp[i][1]) for i in range(len(lp))]
        add("L shape", {"points": "0,0;6,0;6,2;2,2;2,6;0,6"}, mkl())
        add("triangle", {"points": "0,0;8,0;4,8"}, [item(1, "L1", x=4, y=3), item(2, "L2", x=1, y=6), item(3, "L3", x=7, y=1), item(4, "L4", x=4, y=7), item(5, "L5", x=2, y=2), item(6, "L6", x=6.5, y=3)])
        add("bow tie", {"points": "0,0;4,4;4,0;0,4"}, [item(1, "L1", x=2, y=1), item(2, "L2", x=2, y=3), item(3, "L3", x=1, y=2), item(4, "L4", x=3, y=2), item(5, "L5", x=0.5, y=1), item(6, "L6", x=3.5, y=3)])
        add("negative coordinates", {"points": "-4,-4;-1,-4;-1,-1;-4,-1"}, [item(1, "L1", x=-2.5, y=-2.5), item(2, "L2", x=-0.5, y=-2.5), item(3, "L3", x=-2.5, y=-5), item(4, "L4", x=-1, y=-2), item(5, "L5", x=-4, y=-2)])
        add("empty collection", {"points": sq}, [])
        for bad, lab in (("0,0;4,0", "two points"), ("0,0;4,0;4", "a point with one number"), ("0,0;4,0;4,4,4", "a point with three numbers"), ("0,0;4,0;a,4", "a bad number"), ("0,0;4,0;4,inf", "an infinite number"), ("0,0;4,0;;4,4", "an empty point"), ("", "empty text")):
            add("refused: " + lab, {"points": bad}, mk(s0))
        add("points missing", {}, mk(s0))
        for um in ("ADD", "", "extend", "subtract", "SET "):
            add("unknown mode %r" % um, {"points": sq, "mode": um}, mk(s1))
    elif kind == "remove":
        base = lambda sl: noisy(rng, len(sl), "R", list(sl))
        if p["scope"] == "selected":
            add("one of five selected, the active item kept", {}, base([0, 1, 0, 0, 0]), active=4)
            add("the active item selected", {}, base([0, 0, 1, 0, 1]), active=3)
            add("everything selected", {}, base([1, 1, 1]), active=2)
            add("first and last selected, next id kept", {}, base([1, 0, 0, 1]), active=2, nxt=9)
            add("nothing selected", {}, base([0, 0, 0]), active=1)
            add("single item selected", {}, base([1]), active=1)
            add("selected item with no active item", {}, base([0, 1]), active=0)
        else:
            add("the active item in the middle", {}, base([1, 0, 0, 1, 0]), active=3)
            add("the active item first", {}, base([0, 0, 0]), active=1)
            add("the active item last, next id kept", {}, base([1, 1, 0, 0]), active=4, nxt=11)
            add("the only item", {}, base([0]), active=1)
            add("no active item", {}, base([1, 1]), active=0)
            add("empty collection", {}, [])
    elif kind == "add":
        add("into an empty collection", {}, [])
        add("after existing items, selection moves to the new item", {}, noisy(rng, 3, "Q", [1, 0, 1]), active=1)
        add("the base name is taken", {}, [item(1, p["base"], sel=1)], active=1)
        add("the base name and the first suffix are taken", {}, [item(1, p["base"]), item(2, p["base"] + ".001")], active=2)
        add("a gap in the suffixes", {}, [item(1, p["base"]), item(2, p["base"] + ".002")], active=1)
        add("ids are never reused", {}, noisy(rng, 2, "Q", [0, 0]), active=1, nxt=7)
        add("name argument", {"name": "Custom"}, noisy(rng, 2, "Q", [1, 0]), active=1)
        add("name argument already taken", {"name": "Custom"}, [item(1, "Custom"), item(2, "Custom.001"), item(3, "Custom.002")])
        for kd in ("0", "7", "15"):
            add("kind argument %s" % kd, {"kind": kd}, noisy(rng, 1, "Q", [0]))
        add("name and kind arguments", {"name": "Both", "kind": "4"}, noisy(rng, 2, "Q", [0, 1]))
        for bad in ("16", "-1", "x", "1.5", ""):
            add("bad kind %r" % bad, {"kind": bad}, noisy(rng, 1, "Q", [0]))
        for bad in ("", "a b", "a=b", "tab\tname", "line\nbreak", "\n"):
            add("bad name %r" % bad, {"name": bad}, noisy(rng, 1, "Q", [0]))
    elif kind == "dup":
        add("one selected", {}, noisy(rng, 4, "D", [0, 1, 0, 0]), active=1)
        add("two selected, copy names follow", {}, noisy(rng, 4, "D", [1, 0, 0, 1]), active=4)
        add("a copy of a copy", {}, [item(1, "Tw", sel=1, group=2, kind=5, tag=3, x=1.5, y=2.5, a=4, b=5, hid=1, lock=1, mute=1), item(2, "Tw.001"), item(3, "Tw.002", sel=1)], active=1, nxt=8)
        add("all selected", {}, noisy(rng, 3, "D", [1, 1, 1]), active=2)
        add("nothing selected", {}, noisy(rng, 3, "D", [0, 0, 0]), active=1)
        add("empty collection", {}, [])
        add("same name twice", {}, [item(1, "Same", sel=1), item(2, "Same", sel=1)])
    elif kind == "move":
        base = lambda: noisy(rng, 4, "V", [0, 1, 0, 1])
        for dr in (None, "UP", "DOWN"):
            args = {"direction": dr} if dr else {}
            add("active in the middle, direction %s" % (dr or "default"), args, base(), active=2)
        add("active first, UP", {"direction": "UP"}, base(), active=1)
        add("active first, DOWN", {"direction": "DOWN"}, base(), active=1)
        add("active last, DOWN", {"direction": "DOWN"}, base(), active=4)
        add("active last, UP", {"direction": "UP"}, base(), active=4)
        add("no active item", {}, base(), active=0)
        add("one item", {"direction": "DOWN"}, noisy(rng, 1, "V", [1]), active=1)
        add("two items, DOWN", {"direction": "DOWN"}, noisy(rng, 2, "V", [0, 0]), active=1)
        for bad in ("up", "LEFT", ""):
            add("bad direction %r" % bad, {"direction": bad}, base(), active=2)
        add("empty collection", {}, [])
    elif kind == "reverse":
        add("two adjacent selected", {}, noisy(rng, 4, "W", [0, 1, 1, 0]))
        add("three selected with gaps", {}, noisy(rng, 7, "W", [1, 0, 1, 1, 0, 0, 0]))
        add("four selected", {}, noisy(rng, 5, "W", [1, 1, 1, 1, 0]))
        add("all selected", {}, noisy(rng, 4, "W", [1, 1, 1, 1]), active=2)
        add("first and last selected", {}, noisy(rng, 5, "W", [1, 0, 0, 0, 1]))
        add("one selected", {}, noisy(rng, 3, "W", [0, 1, 0]))
        add("nothing selected", {}, noisy(rng, 3, "W", [0, 0, 0]))
        add("empty collection", {}, [])
    elif kind == "field":
        f = p["field"]
        base = lambda: noisy(rng, 5, "X", [1, 0, 1, 0, 0])
        if p["names"]:
            vals = list(p["names"]) + ["poly", "", "CATMULL|POLY", "2", " POLY"]
        elif f in ("a", "b"):
            vals = ["0", "1", "0.5", "0.25", "1.5", "-0.25", "1.0000001", "-0.0000001", "nan", "inf", "x", "", "2", "1_0", "0.123456789012", "0.12345678905678", "-0.1234567890123", "1234567890.1", "12345678901", "123456789012", "1234567890123", "-1.234567890123e+15", "1.2345678901e-9", "4.56789012345e-5"]
        else:
            vals = ["0", "9", "5", "10", "-1", "x", "2.5", "", "1e1", "05"]
        for v in vals:
            add("value %r" % v, {"value": v}, base())
        add("value missing", {}, base())
        add("nothing selected", {"value": vals[0]}, noisy(rng, 3, "X", [0, 0, 0]))
        add("empty collection", {"value": vals[0]}, [])
        add("all selected", {"value": vals[1]}, noisy(rng, 3, "X", [1, 1, 1]))
        if not p["names"] and f in ("a", "b"):
            add("long numbers in the saved document, rounded to ten digits when saved", {"value": "0.5"}, base(), exact=True)
        if not p["names"] and f not in ("a", "b"):
            for v in ("+5", "1_0"):
                add("value %r" % v, {"value": v}, base())
    elif kind == "range":
        add("two selected", {}, [item(1, "G1", a=10, b=5, sel=1), item(2, "G2", a=3, b=4), item(3, "G3", a=20, b=2, sel=1)])
        add("a later strip starts earlier and another ends later", {}, [item(1, "G1", a=10, b=5, sel=1), item(2, "G2", a=3, b=4, sel=1), item(3, "G3", a=2, b=40), item(4, "G4", a=6, b=30, sel=1)])
        add("longer first strip", {}, [item(1, "G1", a=2, b=30, sel=1), item(2, "G2", a=5, b=1, sel=1), item(3, "G3", a=-4, b=1)])
        add("negative start", {}, [item(1, "G1", a=-5, b=2, sel=1), item(2, "G2", a=-1, b=0.5, sel=1)])
        add("one selected, old settings replaced", {}, [item(1, "G1", a=7, b=3, sel=1)], settings={"range_start": "1", "range_end": "2", "extra": "z"})
        add("later strip ends earlier", {}, [item(1, "G1", a=1, b=100, sel=1), item(2, "G2", a=50, b=10, sel=1)])
        add("equal starts", {}, [item(1, "G1", a=4, b=2, sel=1), item(2, "G2", a=4, b=8, sel=1), item(3, "G3", a=4, b=1, sel=1)])
        add("start with more than ten digits", {}, [item(1, "G1", a=0.123456789012, b=0.5, sel=1), item(2, "G2", a=3, b=4, sel=1)], exact=True)
        add("end with more than ten digits", {}, [item(1, "G1", a=100000.12345678, b=0.00123456789012, sel=1), item(2, "G2", a=3.5, b=4, sel=1)], exact=True)
        add("start and end with fourteen digits", {}, [item(1, "G1", a=0.12345678905678, b=1.00000000123456, sel=1)], exact=True)
        add("start with eleven digits, end with twelve", {}, [item(1, "G1", a=12345678901, b=0.123456789012, sel=1)], exact=True)
        add("start with thirteen digits, end in exponent form", {}, [item(1, "G1", a=1234567890123, b=1.234567890123e-9, sel=1)], exact=True)
        add("start in large exponent form, end with eleven digits", {}, [item(1, "G1", a=-1.2345678901e+15, b=0.12345678901, sel=1)], exact=True)
        add("nothing selected", {}, [item(1, "G1", a=7, b=3)])
        add("empty collection", {}, [])
    elif kind == "snap":
        base = lambda: noisy(rng, 4, "P", [0, 1, 1, 0])
        for v in ("12", "0", "-3.5", "0.125", "1e3", "+5", ".5", "5."):
            add("to %s" % v, {"to": v}, base())
        for v in ("0.12345678905678", "-123456789.0123456", "1.23456789012345e-7", "12345678901", "-123456789012", "1234567890123", "1.234567890123e+20", "-9.87654321012e-12", "0.00001234567890123"):
            add("to %s, more than ten significant digits, the saved text rounds to ten" % v, {"to": v}, base())
        add("long numbers in the saved document, rounded to ten digits when saved", {"to": "7"}, base(), exact=True)
        for bad in ("", "x", "nan", "inf", "-inf", " 5", "5 ", "1_0", "5_", "1e", "--5", "+-5", "1 2"):
            add("bad value %r" % bad, {"to": bad}, base())
        add("to missing", {}, base())
        add("nothing selected", {"to": "5"}, noisy(rng, 2, "P", [0, 0]))
        add("empty collection", {"to": "5"}, [])
    elif kind == "swap":
        add("two selected", {}, [item(1, "Z1", a=3, b=1, sel=1, x=5), item(2, "Z2", a=9, b=2), item(3, "Z3", a=11, b=6, sel=1, x=6)])
        add("two adjacent selected", {}, noisy(rng, 4, "Z", [0, 1, 1, 0]))
        add("equal values", {}, [item(1, "Z1", a=4, sel=1), item(2, "Z2", a=4, sel=1)])
        add("one selected", {}, noisy(rng, 3, "Z", [0, 1, 0]))
        add("three selected", {}, noisy(rng, 3, "Z", [1, 1, 1]))
        add("nothing selected", {}, noisy(rng, 3, "Z", [0, 0, 0]))
        add("empty collection", {}, [])
    else:
        raise SystemExit("unknown kind " + kind)
    return out


# ------------------------------------------------------------------------------------------------------------------------------ self checks
def selfcheck():
    sq = [(0, 0), (4, 0), (4, 4), (0, 4)]
    # hand-derived results of the half-open rule: lower and left edges count as inside, upper and right edges as outside
    for (x, y), want in {(2, 2): True, (0, 2): True, (4, 2): False, (2, 0): True, (2, 4): False, (0, 0): True, (4, 4): False, (5, 2): False, (-1, 2): False}.items():
        assert pnpoly(sq, x, y) == want, (x, y)
    assert pnpoly([(0, 0), (6, 0), (6, 2), (2, 2), (2, 6), (0, 6)], 4, 4) is False
    assert pnpoly([(0, 0), (6, 0), (6, 2), (2, 2), (2, 6), (0, 6)], 1, 5) is True
    assert unique([item(1, "A"), item(2, "A.001")], "A") == "A.002"
    assert fmt(-0.0) == "-0" and fmt(0.125) == "0.125" and fmt(1e3) == "1000"


# ------------------------------------------------------------------------------------------------------------------------------ rows
def esc(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"').replace("\t", "\\t").replace("\n", "\\n") + '"'


def raw(s):
    return 'R"DOC(' + s + ')DOC"'


SCOPE_TEXT = {"selected": "every selected item", "unselected": "every item that is not selected", "all": "every item", "active": "the active item"}
FLAG_TEXT = {"hid": ("hidden", "hidden flag"), "lock": ("locked", "locked flag"), "mute": ("muted", "muted flag")}

KIND_TEXT = {
    "flag": lambda p: "sets the %s to %s on %s of the collection, leaves every other flag and field and every other collection and setting as they were, and refuses with the message 'no item in scope' when there is nothing in scope" % (FLAG_TEXT[p["flag"]][1], "on" if p["val"] else "off", SCOPE_TEXT[p["scope"]]),
    "selall": lambda p: "applies the argument action (SELECT, DESELECT, INVERT, TOGGLE; TOGGLE when it is left out, where TOGGLE selects everything when nothing is selected and clears the selection otherwise) to every item and refuses any other action with the message 'unknown action'",
    "more": lambda p: "selects every item that is selected or has a selected neighbour in the list order (the ends have one neighbour), and changes nothing else",
    "less": lambda p: "keeps an item selected only when both its neighbours in the list order are selected (a missing neighbour counts as not selected), and changes nothing else",
    "ends": lambda p: "leaves exactly the first and the last item of the list selected and refuses an empty list with the message 'no items'",
    "alt": lambda p: "keeps the first, third, fifth ... of the selected items selected and deselects the second, fourth ... and refuses with the message 'nothing selected' when nothing is selected",
    "share": lambda p: ("selects, in addition to the current selection, every item whose %s equals the %s of a selected item and refuses with the message 'nothing selected' when nothing is selected" % (p["field"], p["field"])) if p["anchor"] == "selected"
    else ("selects, in addition to the current selection, every item whose %s equals the %s of the active item and refuses with the message 'no active item' when there is none" % (p["field"], p["field"])),
    "bykind": lambda p: "selects exactly the items whose kind number equals the argument kind (a whole number, 0 or more) and refuses anything else with the message 'argument kind must be a whole number from 0'",
    "box": lambda p: "selects the items whose position lies inside the rectangle given by the corners x0 y0 x1 y1 (any order, edges included) under the mode SET (replace), EXTEND (add) or SUBTRACT (remove), refusing a missing or non-finite number and an unknown mode",
    "circle": lambda p: "selects the items whose position lies within the radius r of the centre cx cy (the circle line included) under the mode SET, EXTEND or SUBTRACT, refusing a missing or non-finite number, a radius of 0 or less and an unknown mode",
    "lasso": lambda p: "selects the items inside the outline given by the points text 'x,y;x,y;...' by the published even-odd crossing rule (PNPOLY: points on the lower and left edges count as inside, on the upper and right edges as outside) under the mode SET, EXTEND or SUBTRACT, refusing fewer than three points, a malformed point and an unknown mode",
    "remove": lambda p: "removes %s from the collection, keeps the order and ids of the others, clears the active item when it was removed, and refuses with the message 'no item in scope' when nothing is in scope" % SCOPE_TEXT[p["scope"]],
    "add": lambda p: "appends one item named %s (%s.001, %s.002 ... when the name is taken: the smallest unused suffix) with kind %d, a = %s and b = %s, an id from the collection's next-id counter, makes it the only selected item and the active item, and takes the optional arguments name (no space or equals sign) and kind (0 to 15)" % (p["base"], p["base"], p["base"], p["kind"], fmt(p["a"]), fmt(p["b"])),
    "dup": lambda p: "appends a copy of every selected item (same values, a fresh id each and a name made unique by the numeric suffix rule), deselects the originals, selects the copies and makes the last copy active, and refuses with the message 'nothing selected' when nothing is selected",
    "move": lambda p: "swaps the active item with its neighbour above (direction UP, the default) or below (DOWN) and refuses an unknown direction, no active item and an item already at that end of the list",
    "reverse": lambda p: "reverses the order of the selected items among the positions they occupy, leaving the unselected items where they are, and refuses with the message 'select at least two items' when fewer than two are selected",
    "field": lambda p: ("sets the %s of every selected item to the index of the argument value in the list %s and refuses any other value" % (p["field"], "|".join(p["names"]))) if p["names"] else
    ("sets the %s of every selected item to the argument value, %s from %s to %s, and refuses a value outside that range or not of that kind" % (p["field"], "a number" if p["field"] in ("a", "b") else "a whole number", fmt(p["lo"]), fmt(p["hi"]))),
    "range": lambda p: "stores the start (smallest a) and the end (largest a + b) of the selected items in the document settings range_start and range_end and refuses with the message 'nothing selected' when nothing is selected",
    "snap": lambda p: "sets the field a of every selected item to the argument to (a finite number) and refuses a missing or non-finite value and an empty selection",
    "swap": lambda p: "exchanges the field a of the two selected items, leaving all their other fields in place, and refuses any other number of selected items with the message 'select exactly two items'",
}

REST_TEXT = {
    "flag": "which items the reference program's operator touches, the effect of the flag in its renderer and interface, and equality of its results",
    "selall": "the reference program's own action names and key bindings, and its selection display",
    "more": "the reference program's idea of neighbours (by time, by overlap, by position) and equality of its results",
    "less": "the reference program's idea of neighbours (by time, by overlap, by position) and equality of its results",
    "ends": "the reference program's definition of ends for strokes and points (per stroke, per curve) and equality of its results",
    "alt": "the reference program's checker-style rules and equality of its results",
    "share": "the reference program's own definition of linked, grouped and similar and equality of its results",
    "bykind": "the reference program's list of types and equality of its results",
    "box": "the interactive gesture, the reference program's own hit rules for pictures, curves and handles, and equality of its results",
    "circle": "the interactive gesture, the reference program's own hit rules for pictures, curves and handles, and equality of its results",
    "lasso": "the interactive gesture, the reference program's own hit rules for pictures, curves and handles, and equality of its results",
    "remove": "dependent data (references to the removed item, orphan clean-up) and equality of the reference program's results",
    "add": "the item's real content (media, scene, curve data), the values the reference program gives it and its placement in time",
    "dup": "the move that follows in the interactive version, linked copies and equality of the reference program's results",
    "move": "the reference program's list, its stacking rules and equality of its results",
    "reverse": "the reference program's definition of direction for curves and points and equality of its results",
    "field": "the reference program's own list of values, what the setting does to rendering and equality of its results",
    "range": "the frame range of the scene proper and equality of the reference program's results",
    "snap": "the reference program's snapping rules for handles and the current frame and equality of its results",
    "swap": "swapping of strip contents, channels and equality of the reference program's results",
}


def edits(text):
    """(mode, label, find, repl, message): textual edits of a saved document that holds at least one item.  Mode r: Load refuses the edited text with the message;
    e: Load accepts it and Save gives the edited text back; o: Load accepts it and Save gives the original text; w: Load accepts it and Save gives the text with the found text replaced by the message.  An empty find appends repl."""
    lines = text.split("\n")
    li = next(i for i, ln in enumerate(lines) if ln.startswith("item "))
    L = lines[li]
    H = next(ln for ln in lines if ln.startswith("collection "))
    hi = lines.index(H)
    ids = []
    for ln in lines[hi + 1:]:
        if ln.startswith("collection "):
            break
        ids.append(int(ln.split(" ")[1][3:]))
    maxid = max(ids)
    hname, hact, hnext = H.split(" ")[1], H.split(" ")[2], H.split(" ")[3]
    tok = dict(t.split("=", 1) for t in L.split(" ")[1:])
    out = []

    def r(label, find, repl, msg):
        assert find == "" or find in text, (label, find)
        out.append(("r", label, find, repl, msg))
    r("wrong header version", HEADER, "dino8-editor-document 2", "not an editor document")
    r("header with a trailing space", HEADER + "\n", HEADER + " \n", "not an editor document")
    r("empty text", text, "", "not an editor document")
    r("collection line removed", H + "\n", "", "item before any collection")
    r("item line repeated", L + "\n", L + "\n" + L + "\n", "repeated item id")
    for fl in ("sel", "hid", "lock", "mute"):
        r("flag %s is 2" % fl, " %s=%s " % (fl, tok[fl]), " %s=2 " % fl, "bad item flag")
        r("flag %s is empty" % fl, " %s=%s " % (fl, tok[fl]), " %s= " % fl, "bad item flag")
    r("flag sel has two digits", " sel=%s " % tok["sel"], " sel=%s0 " % tok["sel"], "bad item flag")
    r("active names no item", hact, "active=99", "active id names no item")
    r("next equals the largest id", hnext, "next=%d" % maxid, "next id is not above every id")
    r("next is 0", hnext, "next=0", "bad collection header")
    r("next is empty", hnext, "next=", "bad collection header")
    r("next is above the whole number limit", hnext, "next=1000001", "bad collection header")
    r("active is -1", hact, "active=-1", "bad collection header")
    r("active is not a number", hact, "active=x", "bad collection header")
    r("active is empty", hact, "active=", "bad collection header")
    r("active is above the whole number limit", hact, "active=1000001", "bad collection header")
    if maxid < 1000000:
        out.append(("e", "next at the whole number limit", hnext, "next=1000000", ""))
    r("unknown line appended", "", "bogus\n", "unknown line")
    r("a blank line appended", "", "\n", "unknown line")
    r("item with the last field missing", " b=%s" % tok["b"], "", "unknown line")
    r("item with an extra word", L, L + " extra", "unknown line")
    r("item word misspelt", "\n" + L, "\nitemx" + L[4:], "unknown line")
    for key in ("id", "name", "sel", "hid", "lock", "mute", "group", "kind", "tag", "x", "y", "a", "b"):
        r("item field %s renamed" % key, " %s=" % key, " z%s=" % key, "bad item field")
    for key, bad in (("id", "0"), ("id", "-3"), ("id", "1000001"), ("id", "abc"), ("group", "x"), ("group", "1000001"), ("group", "-1000001"), ("kind", "2.5"), ("kind", "1000001"), ("tag", "x"), ("tag", "-1000001"),
                     ("x", "abc"), ("x", "inf"), ("x", "nan"), ("x", "1e999"), ("x", "5x"), ("y", "abc"), ("y", "inf"), ("a", "abc"), ("a", "nan"), ("b", "abc"), ("b", "1e999"), ("name", ""), ("x", "1_0"), ("b", "5_"), ("group", "1_0"), ("kind", "0x10")):
        r("item %s = %r" % (key, bad), " %s=%s" % (key, tok[key]), " %s=%s" % (key, bad), "bad item value")
    r("item name with an equals sign", " name=%s " % tok["name"], " name=a=b ", "bad item value")
    # an accepted number with more than ten significant digits is saved back rounded to ten (mode w: the expected text replaces the found text)
    for key, long_ in (("x", "0.12345678905678"), ("y", "-123456789.0123456"), ("a", "1.23456789012345e-7"), ("b", "12345.678901234"), ("x", "1234567.8912345"), ("a", "0.100000000049")):
        end = "\n" if key == "b" else " "
        out.append(("w", "item %s = %s, saved with ten significant digits" % (key, long_), " %s=%s%s" % (key, tok[key], end), " %s=%s%s" % (key, long_, end), " %s=%s%s" % (key, fmt(float(long_)), end)))
    out.append(("w", "item tag = +5, a plus sign is accepted and not saved back", " tag=%s " % tok["tag"], " tag=+5 ", " tag=5 "))
    for key, good in (("group", "1000000"), ("group", "-1000000"), ("kind", "1000000"), ("tag", "-1000000")):
        out.append(("e", "item %s = %s" % (key, good), " %s=%s" % (key, tok[key]), " %s=%s" % (key, good), ""))
    r("collection line repeated", H + "\n", H + "\n" + H + "\n", "bad collection name")
    r("collection line with an extra word", H, H + " extra", "unknown line")
    r("collection active keyword misspelt", hact, "actv=" + hact.split("=", 1)[1], "unknown line")
    r("collection next keyword misspelt", hnext, "nxt=" + hnext.split("=", 1)[1], "unknown line")
    r("collection words swapped", " %s %s" % (hact, hnext), " %s %s" % (hnext, hact), "unknown line")
    r("collection line with a double space", "collection " + hname, "collection  " + hname, "unknown line")
    r("collection name with an equals sign", "collection " + hname, "collection a=b", "bad collection name")
    r("setting with no name", HEADER + "\n", HEADER + "\nsetting =x\n", "bad setting line")
    r("setting with no equals sign", HEADER + "\n", HEADER + "\nsetting nokey\n", "bad setting line")
    r("setting with a space in the value", HEADER + "\n", HEADER + "\nsetting a=b c\n", "unknown line")
    out.append(("e", "setting with an empty value", HEADER + "\n", HEADER + "\nsetting k=\n", ""))
    out.append(("e", "setting value holding an equals sign", HEADER + "\n", HEADER + "\nsetting a=b=c\n", ""))
    last = [ln for ln in lines if ln][-1]
    out.append(("o", "no newline at the end", last + "\n", last, ""))
    return out


class Row:
    pass


def build():
    selfcheck()
    rows = []
    for idx, (rid, op, kind, coll, p) in enumerate(SPEC):
        rng = random.Random(zlib.crc32(op.encode()))
        r = Row()
        r.id, r.op, r.kind, r.coll, r.p = rid, op, kind, coll, p
        r.short = op.replace(".", "_")
        eff, ref = [], []
        cl = case_list(kind, coll, p, rng)
        for label, args, doc, exact in cl:
            msg, new = run(kind, coll, p, doc, args)
            case = (label, op, args, save(doc), save(new), msg or "", save(doc, True) if exact else "")
            (ref if msg else eff).append(case)
            assert not exact or case[3] != case[6], (op, label)
        # refused calls on a document that has no such collection: the refusal must not leave an empty collection behind
        gone, seen = 0, set()
        for label, args, doc, exact in cl:
            nodoc = mkdoc(coll, [])
            del nodoc["cols"][coll]
            msg, new = run(kind, coll, p, nodoc, args)
            if msg and (msg not in seen or gone == 0) and gone < 2:
                seen.add(msg)
                gone += 1
                ref.append(("absent collection: " + label, op, args, save(nodoc), save(new), msg, ""))
            assert new is nodoc or not msg
        assert eff, op
        r.eff, r.ref = eff, ref
        changing = [e for e in eff if e[3] != e[4]]
        assert changing, op
        r.undo = changing[:2]
        r.base = max((e[4] for e in eff), key=lambda t: t.count("\nitem "))
        r.edits = edits(r.base)
        rows.append(r)
    return rows


def lit_args(args):
    return "{" + ", ".join('{%s, %s}' % (esc(k), esc(v)) for k, v in sorted(args.items())) + "}"


def lit_cases(name, cases):
    out = ["inline const std::vector<Case> %s = {" % name]
    for label, op, args, indoc, want, msg, rawin in cases:
        out.append("    {%s, %s, %s,\n     %s,\n     %s,\n     %s%s}," % (esc(label), esc(op), lit_args(args), raw(indoc), raw(want) if not msg else '""', esc(msg), ",\n     " + (raw(rawin) if rawin else "nullptr")))
    out.append("};")
    out.append("")
    return out


def emit(rows):
    data = ["// GENERATED by tools/xo/family_harness/gen_censusthirtyone.py - do not edit; regenerate with the script.",
            "// Expected documents are written by the independent Python oracle in that script; nothing is taken from the code under test.",
            "#pragma once", "", '#include "../fam_censusthirtyone_support.h"', "", "namespace %s {" % NS, ""]
    tests = ["// GENERATED by tools/xo/family_harness/gen_censusthirtyone.py - do not edit; regenerate with the script.",
             "// One registered test per Register row; each runs only its own row's clauses from data/fam_censusthirtyone_data.h through fam_censusthirtyone_support.h.",
             '#include "data/fam_censusthirtyone_data.h"', '#include "fam_censusthirtyone_support.h"', '#include "test_registry.h"', ""]
    rows_out = []
    for k, r in enumerate(rows):
        code = r.id.split("-")
        key = (code[2][:3] + code[3]).lower()
        words = "".join(w.capitalize() for w in r.op.replace(".", "_").split("_"))
        r.test = "FamCensusThirtyOne" + words
        clauses = []
        body = []
        data += lit_cases("k_%s_c2" % key, r.eff)
        clauses.append(("c1", "the operator id %s is in the operator table exactly once and acts on the collection '%s' (an unknown id is refused with the message 'unknown operator <id>' and changes nothing)" % (r.op, r.coll),
                        "RunRegistered", '"%s", "%s"' % (r.op, r.coll)))
        clauses.append(("c2", "%d table cases: %s" % (len(r.eff), "; ".join(sorted(set(e[0] for e in r.eff)))[:600]), "RunEffect", "k_%s_c2" % key))
        if r.ref:
            data += lit_cases("k_%s_c3" % key, r.ref)
            clauses.append(("c3", "%d refused calls (%s): the exact message, the document unchanged and no undo step recorded" % (len(r.ref), "; ".join(sorted(set(e[0] for e in r.ref)))[:600]), "RunRefused", "k_%s_c3" % key))
        data += lit_cases("k_%s_c4" % key, r.undo)
        clauses.append(("c4" if r.ref else "c3", "one undo step restores the document byte for byte, a second undo is refused, one redo step re-applies the result, and a new operator after an undo clears the redo step", "RunUndoRedo", "k_%s_c4" % key))
        cid = "c5" if r.ref else "c4"
        data.append("inline const RoundTrip k_%s_c5 = {%s,\n    %s,\n    {" % (key, esc("saved document"), raw(r.base)))
        for mode, label, find, repl, msg in r.edits:
            data.append("     {'%s', %s, %s, %s, %s}," % (mode, esc(label), esc(find), esc(repl), esc(msg)))
        data.append("    }};")
        data.append("")
        clauses.append((cid, "a saved document loads and saves back identically, and %d textual edits of it (%s) are accepted or refused as the table says: a refusal gives the exact message and leaves the target document alone, an accepted edit saves back as the edited text" % (len(r.edits), "; ".join(e[1] for e in r.edits)[:700]), "RunRoundTrip", "k_%s_c5" % key))
        tests.append("D8_EXTRA_TEST(%s) {" % r.test)
        for cl_id, text, fn, arg in clauses:
            tests.append("  // clause: %s %s" % (r.id, cl_id))
            tests.append('  %s::%s("%s", "%s", %s%s);' % (NS, fn, r.id, cl_id, "" if fn == "RunRegistered" else NS + "::", arg))
        tests.append("}")
        tests.append("")
        ncase = len(r.eff) + len(r.ref) + len(r.undo) + len(r.edits) + 1
        rows_out.append({"id": r.id, "test": "extra::" + r.test, "op": r.op, "kind": r.kind,
                         "statement": "Dino 8 editor operator '%s' (kernel dino8::kernel::editoroperators, collection '%s'): %s; one successful call is exactly one undo step and one redo step; the resulting document saves to Dino 8's editor text format and loads back identically; no claim is made that the result equals the reference application's." % (r.op, r.coll, KIND_TEXT[r.kind](r.p)),
                         "rest": REST_TEXT[r.kind] + "; and number texts that only the C library parser accepts (hexadecimal and word spellings), which the tables do not exercise",
                         "clauses": [{"id": c[0], "text": c[1]} for c in clauses], "cases": ncase,
                         "corpus": "tables of %d cases in tools/xo/family_harness/gen_censusthirtyone.py (independent Python oracle on plain dicts), grouped into %d clauses" % (ncase, len(clauses)),
                         "tolerance": {"class": "BEHAVIOURAL", "threshold": "documents compared byte for byte (numbers print with 10 significant digits); messages compared exactly"},
                         "split_id": "D8-BLENDER-SPLITB-%d" % (8501 + k),
                         "notes": ("P2 census31 2026-12-30: census row rewritten into a measurable clause set and pinned by a table-driven family test (tests/extra/fam_censusthirtyone_tests.cpp, data from tools/xo/family_harness/gen_censusthirtyone.py) "
                                   "of the kernel operator model dino8/kernel/editor_operators.h; statement narrowed to what the table pins; the part not pinned lives in D8-BLENDER-SPLITB-%d; equality with the reference application is not claimed." % (8501 + k))})
    data.append("}  // namespace %s" % NS)
    return "\n".join(data) + "\n", "\n".join(tests) + "\n", json.dumps(rows_out, indent=1)


def main():
    rows = build()
    d, t, j = emit(rows)
    outs = {os.path.join(ROOT, "dino8-kernel/tests/extra/data/fam_censusthirtyone_data.h"): d,
            os.path.join(ROOT, "dino8-kernel/tests/extra/fam_censusthirtyone_tests.cpp"): t,
            os.path.join(ROOT, "tools/xo/family_harness/censusthirtyone_rows.json"): j}
    if "--check" in sys.argv:
        bad = [p for p, s in outs.items() if not os.path.exists(p) or open(p).read() != s]
        if bad:
            print("differs: " + ", ".join(bad))
            sys.exit(1)
        print("ok")
        return
    for p, s in outs.items():
        open(p, "w").write(s)
    print("rows %d cases %d" % (len(rows), sum(len(r.eff) + len(r.ref) for r in rows)))


if __name__ == "__main__":
    main()
