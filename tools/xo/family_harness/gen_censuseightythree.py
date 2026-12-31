#!/usr/bin/env python3
"""Oracle generator of the census83 family (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censuseightythree_data.h, dino8-kernel/tests/extra/fam_censuseightythree_tests.cpp and
tools/xo/family_harness/censuseightythree_rows.json. `--check` fails when a committed output differs.

The family: Grasshopper canvas commands (new, open, save, save as, cut, delete, select all, zoom extents, zoom selected, zoom region, named views,
recompute, wire add, wire remove, ungroup, explode cluster, value list edit items, script add input and output, remote-function input and output
definitions) and Rhino typed option objects (switch, integer, decimal, colour, option prompt, six presets of parameters), rewritten into measurable
clauses of two small typed models (dino8-kernel/include/dino8/kernel/canvas_doc_censuseightythree.h): the command exists; it accepts exactly the
declared forms with the stated effect; every other form is refused with a stated message and changes nothing; the saved text reloads to the same
document; undo and redo; closed-form effects (view fitting, cluster centroid, canonical number text). Equality with the reference programs is not
claimed: it stays in the open remainder rows.

Oracle (nothing here calls the C++): PDoc and POptions below are written from the convention text in this script's own words (a different
program structure from the header: dictionaries and regular expressions instead of the header's hand parsers), and every case table is the
output of running the scripted command lines through them. The closed-form view fits are checked against hand-derived values in selfcheck().
"""
import json
import math
import os
import re
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
NS = "fam_censuseightythree"
PTYPES = ["generic", "number", "integer", "text", "point", "curve", "boolean"]
ACCESS = ["item", "list", "tree"]
FORMATS = ["text", "compact"]
KINDS = ["node", "script", "hops", "vlist", "cluster"]
NAME_RE = re.compile(r"[a-z][a-z0-9_]{0,15}\Z")
NUM_RE = re.compile(r"[+-]?[0-9]+(\.[0-9]+)?([eE][+-]?[0-9]+)?\Z")


def words(s):
    return [t for t in re.split(r"[ \t\r]+", s) if t]


def num_ok(s):
    if len(s) > 24 or not NUM_RE.match(s):
        return None
    v = float(s)
    if not math.isfinite(v) or abs(v) > 1e9:
        return None
    return v


def ntext(v):
    if v == 0:
        v = 0.0
    return "%.10g" % v


def err(m):
    return "error: " + m


class PDoc:
    """Reference model of the document (spec in the header comment of the C++ file, restated here)."""

    def __init__(self):
        self.objs = []          # list of dict
        self.wires = []         # list of (a, b)
        self.views = {}         # name -> (cx, cy, s)
        self.view = (0.0, 0.0, 1.0)
        self.sel = []
        self.clip = []
        self.solution = 0
        self.name = "untitled"
        self.fmt = "text"
        self.undo = []
        self.redo = []

    # ---- helpers
    def snap(self):
        return (json.dumps(self.objs), list(self.wires), dict(self.views))

    def restore(self, s):
        self.objs = json.loads(s[0])
        self.wires = [tuple(w) for w in s[1]]
        self.views = dict(s[2])

    def journal(self):
        self.undo.append(self.snap())
        self.redo = []

    def get(self, n):
        for o in self.objs:
            if o["name"] == n:
                return o
        return None

    def taken(self, n):
        for o in self.objs:
            if o["name"] == n or any(i["name"] == n for i in o["inner"]):
                return True
        return False

    def prune(self):
        self.sel = [s for s in self.sel if self.get(s) is not None]

    # ---- commands
    def exec(self, line):
        w = words(line)
        if not w:
            return err("empty command")
        c, a = w[0], w[1:]
        n = len(a)
        wrong = err("wrong number of arguments")
        if c == "new":
            if n != 0:
                return wrong
            self.__init__()
            return "ok"
        if c == "saveas":
            if n != 2:
                return wrong
            if not NAME_RE.match(a[0]):
                return err("invalid name")
            if a[1] not in FORMATS:
                return err("unknown format")
            self.name, self.fmt = a[0], a[1]
            return "ok"
        if c in ("add", "script", "hops", "vlist"):
            if n != 3:
                return wrong
            if not NAME_RE.match(a[0]):
                return err("invalid name")
            if self.taken(a[0]):
                return err("name in use")
            x, y = num_ok(a[1]), num_ok(a[2])
            if x is None or y is None:
                return err("bad coordinate")
            self.journal()
            kind = "node" if c == "add" else c
            self.objs.append({"name": a[0], "kind": kind, "x": x, "y": y, "group": "", "run": 0, "in": [], "out": [], "items": [], "inner": []})
            return "ok"
        if c == "select":
            if n < 1:
                return wrong
            pick = []
            for s in a:
                if self.get(s) is None:
                    return err("no such object")
                if s not in pick:
                    pick.append(s)
            self.sel = pick
            return "ok"
        if c == "select-all":
            if n != 0:
                return wrong
            self.sel = [o["name"] for o in self.objs]
            return "ok"
        if c in ("delete", "cut"):
            if n != 0:
                return wrong
            if not self.sel:
                return err("nothing selected")
            self.journal()
            gone = [o for o in self.objs if o["name"] in self.sel]
            names = set(o["name"] for o in gone)
            self.objs = [o for o in self.objs if o["name"] not in names]
            self.wires = [w2 for w2 in self.wires if w2[0] not in names and w2[1] not in names]
            if c == "cut":
                self.clip = gone
            self.sel = []
            return "ok"
        if c == "paste":
            if n != 0:
                return wrong
            if not self.clip:
                return err("clipboard is empty")
            if any(self.taken(o["name"]) for o in self.clip):
                return err("name in use")
            self.journal()
            self.sel = []
            for o in self.clip:
                o2 = json.loads(json.dumps(o))
                o2["group"] = ""
                o2["run"] = 0
                self.sel.append(o2["name"])
                self.objs.append(o2)
            return "ok"
        if c == "wire":
            if n != 2:
                return wrong
            if self.get(a[0]) is None or self.get(a[1]) is None:
                return err("no such object")
            if a[0] == a[1]:
                return err("a wire needs two different objects")
            if (a[0], a[1]) in self.wires:
                return err("wire exists")
            self.journal()
            self.wires.append((a[0], a[1]))
            return "ok"
        if c == "unwire":
            if n != 2:
                return wrong
            if (a[0], a[1]) not in self.wires:
                return err("no such wire")
            self.journal()
            self.wires.remove((a[0], a[1]))
            return "ok"
        if c == "group":
            if n < 2:
                return wrong
            if not NAME_RE.match(a[0]):
                return err("invalid name")
            if any(o["group"] == a[0] for o in self.objs):
                return err("group exists")
            for i, m in enumerate(a[1:]):
                o = self.get(m)
                if o is None:
                    return err("no such object")
                if o["group"]:
                    return err("already grouped")
                if m in a[1:1 + i]:
                    return err("repeated member")
            self.journal()
            for m in a[1:]:
                self.get(m)["group"] = a[0]
            return "ok"
        if c == "ungroup":
            if n != 1:
                return wrong
            if not any(o["group"] == a[0] for o in self.objs):
                return err("no such group")
            self.journal()
            for o in self.objs:
                if o["group"] == a[0]:
                    o["group"] = ""
            return "ok"
        if c == "cluster":
            if n < 2:
                return wrong
            if not NAME_RE.match(a[0]):
                return err("invalid name")
            if self.taken(a[0]):
                return err("name in use")
            for i, m in enumerate(a[1:]):
                o = self.get(m)
                if o is None:
                    return err("no such object")
                if o["kind"] != "node":
                    return err("only plain nodes can be clustered")
                if o["group"]:
                    return err("already grouped")
                if m in a[1:1 + i]:
                    return err("repeated member")
            self.journal()
            members = a[1:]
            inner = [{"name": m, "x": self.get(m)["x"], "y": self.get(m)["y"]} for m in members]
            sx = 0.0
            sy = 0.0
            for i in inner:
                sx += i["x"]
                sy += i["y"]
            cl = {"name": a[0], "kind": "cluster", "x": sx / len(inner), "y": sy / len(inner), "group": "", "run": 0, "in": [], "out": [], "items": [], "inner": inner}
            at = min(i for i, o in enumerate(self.objs) if o["name"] in members)
            rest = [o for o in self.objs if o["name"] not in members]
            before = len([o for o in self.objs[:at] if o["name"] not in members])
            rest.insert(before, cl)
            self.objs = rest
            self.sel = []
            return "ok"
        if c == "explode":
            if n != 1:
                return wrong
            o = self.get(a[0])
            if o is None:
                return err("no such object")
            if o["kind"] != "cluster":
                return err("not a cluster")
            self.journal()
            out = []
            self.sel = []
            for e in self.objs:
                if e["name"] != a[0]:
                    out.append(e)
                    continue
                for i in e["inner"]:
                    out.append({"name": i["name"], "kind": "node", "x": i["x"], "y": i["y"], "group": "", "run": 0, "in": [], "out": [], "items": [], "inner": []})
                    self.sel.append(i["name"])
            self.objs = out
            return "ok"
        if c in ("script-input", "script-output", "hops-input", "hops-output"):
            script = c.startswith("script")
            side = "in" if c.endswith("input") else "out"
            if n < 2 or n > (3 if script else 4):
                return wrong
            o = self.get(a[0])
            if o is None:
                return err("no such object")
            if o["kind"] != ("script" if script else "hops"):
                return err("not a script component" if script else "not a hops component")
            if not NAME_RE.match(a[1]):
                return err("invalid parameter name")
            typ = a[2] if n > 2 else "generic"
            acc = a[3] if n > 3 else "item"
            if typ not in PTYPES:
                return err("unknown type")
            if acc not in ACCESS:
                return err("unknown access")
            if any(p["name"] == a[1] for p in o["in"] + o["out"]):
                return err("parameter name in use")
            if len(o[side]) >= 8:
                return err("too many parameters")
            self.journal()
            self.get(a[0])[side].append({"name": a[1], "type": typ, "access": acc})
            return "ok"
        if c in ("vlist-item", "vlist-edit"):
            edit = c == "vlist-edit"
            if n != (4 if edit else 3):
                return wrong
            o = self.get(a[0])
            if o is None:
                return err("no such object")
            if o["kind"] != "vlist":
                return err("not a value list")
            idx = None
            if edit:
                if not re.match(r"[0-9]{1,6}\Z", a[1]) or int(a[1]) >= len(o["items"]):
                    return err("no such item")
                idx = int(a[1])
            lab, val = a[-2], a[-1]
            if not NAME_RE.match(lab):
                return err("invalid label")
            v = num_ok(val)
            if v is None:
                return err("bad value")
            for i, it in enumerate(o["items"]):
                if i != idx and it["label"] == lab:
                    return err("label in use")
            if not edit and len(o["items"]) >= 12:
                return err("too many items")
            self.journal()
            if edit:
                self.get(a[0])["items"][idx] = {"label": lab, "value": ntext(v)}
            else:
                self.get(a[0])["items"].append({"label": lab, "value": ntext(v)})
            return "ok"
        if c in ("zoom-extents", "zoom-selected"):
            if n != 0:
                return wrong
            if c == "zoom-extents":
                pts = self.objs
                if not pts:
                    return err("nothing to fit")
            else:
                pts = [self.get(s) for s in self.sel]
                if not pts:
                    return err("nothing selected")
            xs = [p["x"] for p in pts]
            ys = [p["y"] for p in pts]
            self.view = fit(min(xs), max(xs), min(ys), max(ys))
            return "ok"
        if c == "zoom-region":
            if n != 4:
                return wrong
            v = [num_ok(t) for t in a]
            if any(t is None for t in v):
                return err("bad coordinate")
            dx, dy = abs(v[2] - v[0]), abs(v[3] - v[1])
            if dx == 0 or dy == 0:
                return err("empty region")
            self.view = ((v[0] + v[2]) / 2, (v[1] + v[3]) / 2, min(800 / dx, 600 / dy))
            return "ok"
        if c in ("view-save", "view-recall", "view-delete"):
            if n != 1:
                return wrong
            if not NAME_RE.match(a[0]):
                return err("invalid name")
            if c == "view-save":
                if a[0] not in self.views and len(self.views) >= 8:
                    return err("too many named views")
                self.journal()
                self.views[a[0]] = self.view
                return "ok"
            if a[0] not in self.views:
                return err("no such view")
            if c == "view-recall":
                self.view = self.views[a[0]]
                return "ok"
            self.journal()
            del self.views[a[0]]
            return "ok"
        if c == "recompute":
            if n != 0:
                return wrong
            self.solution += 1
            for o in self.objs:
                o["run"] = self.solution
            return "ok"
        if c in ("undo", "redo"):
            if n != 0:
                return wrong
            src, dst = (self.undo, self.redo) if c == "undo" else (self.redo, self.undo)
            if not src:
                return err("nothing to " + c)
            dst.append(self.snap())
            self.restore(src.pop())
            self.prune()
            return "ok"
        return err("unknown command")

    # ---- text forms
    def save(self):
        o = "doc %s %s %d\n" % (self.name, self.fmt, self.solution)
        o += "view %s %s %s\n" % tuple(ntext(t) for t in self.view)
        for k in sorted(self.views):
            o += "nview %s %s %s %s\n" % ((k,) + tuple(ntext(t) for t in self.views[k]))
        for b in self.objs:
            o += "obj %s %s %s %s %s %d\n" % (b["name"], b["kind"], ntext(b["x"]), ntext(b["y"]), b["group"] or "-", b["run"])
            for p in b["in"]:
                o += "in %s %s %s\n" % (p["name"], p["type"], p["access"])
            for p in b["out"]:
                o += "out %s %s %s\n" % (p["name"], p["type"], p["access"])
            for it in b["items"]:
                o += "item %s %s\n" % (it["label"], it["value"])
            for i in b["inner"]:
                o += "inner %s %s %s\n" % (i["name"], ntext(i["x"]), ntext(i["y"]))
        for w in self.wires:
            o += "wire %s %s\n" % w
        return o

    def dump(self):
        return self.save() + "selected " + ",".join(self.sel) + "\nclipboard" + "".join(" %s@%s,%s" % (o["name"], ntext(o["x"]), ntext(o["y"])) for o in self.clip) + "\n"

    def load(self, text):
        """returns (bad, new document or None)"""
        d = PDoc()
        bad = 0
        last = None
        for ln in text.split("\n"):
            w = words(ln)
            if not w:
                continue
            ok = False
            k = w[0]
            if k == "doc" and len(w) == 4:
                if NAME_RE.match(w[1]) and w[2] in FORMATS and re.match(r"[0-9]{1,6}\Z", w[3]):
                    d.name, d.fmt, d.solution = w[1], w[2], int(w[3])
                    ok = True
            elif k == "view" and len(w) == 4:
                v = [num_ok(t) for t in w[1:]]
                if all(t is not None for t in v):
                    d.view = tuple(v)
                    ok = True
            elif k == "nview" and len(w) == 5:
                v = [num_ok(t) for t in w[2:]]
                if NAME_RE.match(w[1]) and all(t is not None for t in v):
                    d.views[w[1]] = tuple(v)
                    ok = True
            elif k == "obj" and len(w) == 7:
                x, y = num_ok(w[3]), num_ok(w[4])
                if NAME_RE.match(w[1]) and w[2] in KINDS and x is not None and y is not None and (w[5] == "-" or NAME_RE.match(w[5])) \
                        and re.match(r"[0-9]{1,6}\Z", w[6]) and not d.taken(w[1]):
                    last = {"name": w[1], "kind": w[2], "x": x, "y": y, "group": "" if w[5] == "-" else w[5], "run": int(w[6]), "in": [], "out": [], "items": [], "inner": []}
                    d.objs.append(last)
                    ok = True
            elif k in ("in", "out") and len(w) == 4:
                if last is not None and NAME_RE.match(w[1]) and w[2] in PTYPES and w[3] in ACCESS:
                    last[k].append({"name": w[1], "type": w[2], "access": w[3]})
                    ok = True
            elif k == "item" and len(w) == 3:
                if last is not None and NAME_RE.match(w[1]) and num_ok(w[2]) is not None:
                    last["items"].append({"label": w[1], "value": w[2]})
                    ok = True
            elif k == "inner" and len(w) == 4:
                if last is not None and NAME_RE.match(w[1]) and num_ok(w[2]) is not None and num_ok(w[3]) is not None:
                    last["inner"].append({"name": w[1], "x": num_ok(w[2]), "y": num_ok(w[3])})
                    ok = True
            elif k == "wire" and len(w) == 3:
                if NAME_RE.match(w[1]) and NAME_RE.match(w[2]):
                    d.wires.append((w[1], w[2]))
                    ok = True
            if not ok:
                bad += 1
        return bad, (d if bad == 0 else None)


def fit(x0, x1, y0, y1):
    w, h = x1 - x0, y1 - y0
    s = 1.0
    if w > 0 or h > 0:
        c = []
        if w > 0:
            c.append(800 / (w * 1.2))
        if h > 0:
            c.append(600 / (h * 1.2))
        s = min(c)
    return ((x0 + x1) / 2, (y0 + y1) / 2, s)


# ---------------------------------------------------------------------------------------------------------------------------------- options
OPT_NAME_RE = re.compile(r"[A-Z][A-Za-z0-9]{0,23}\Z")
PRESETS = {
    "meshing": ["number Density 0.5 0 1", "number MinimumEdgeLength 0.0001 0 1000000", "number MaximumAngle 20 0 180", "toggle RefineMesh on",
                "toggle SimplePlanes off", "integer GridAspectRatio 6 0 100"],
    "subd": ["integer Level 2 0 6", "toggle Smooth on", "toggle ShowControlNet off", "choice Style shaded shaded|wire|ghosted"],
    "application": ["integer AutosaveMinutes 20 1 1440", "integer UndoSteps 100 0 500", "choice Language en en|de|fr|es", "toggle ShowGrid on",
                    "colour BackgroundColour #808080"],
    "write3d": ["integer Version 8 2 8", "toggle SaveSmall off", "toggle SaveTextures on", "toggle SaveNotes on"],
    "read": ["choice ImportMode merge merge|replace|layers", "toggle UpdateLayers on", "toggle ReadViews on", "number UnitScale 1 0.000001 1000000"],
    "write": ["toggle SelectedOnly off", "toggle Compress on", "integer Precision 10 1 15", "choice Format text text|binary"],
}


def whole_ok(s):
    m = re.match(r"([+-]?)([0-9]{1,9})\Z", s)
    if not m:
        return None
    v = int(m.group(2))
    return -v if m.group(1) == "-" else v


class POptions:
    def __init__(self):
        self.opts = []   # dicts: name kind def value words lo hi
        self.picked = ""
        self.undo = []
        self.redo = []

    def canon(self, o, raw):
        k = o["kind"]
        if k == "toggle":
            w = raw.lower()
            if w in ("on", "true", "1"):
                return "on", None
            if w in ("off", "false", "0"):
                return "off", None
            return None, o["name"] + ": expected on or off"
        if k == "integer":
            v = whole_ok(raw)
            if v is None:
                return None, o["name"] + ": not a whole number"
            if v < o["lo"] or v > o["hi"]:
                return None, "%s: outside %s to %s" % (o["name"], ntext(o["lo"]), ntext(o["hi"]))
            return str(v), None
        if k == "number":
            v = num_ok(raw)
            if v is None:
                return None, o["name"] + ": not a number"
            if v < o["lo"] or v > o["hi"]:
                return None, "%s: outside %s to %s" % (o["name"], ntext(o["lo"]), ntext(o["hi"]))
            return ntext(v), None
        if k == "colour":
            h = raw[1:] if raw.startswith("#") else raw
            if not re.match(r"[0-9a-fA-F]{6}\Z", h):
                return None, o["name"] + ": expected six hexadecimal digits"
            return "#" + h.upper(), None
        if raw not in o["words"].split("|"):
            return None, o["name"] + ": not one of the listed words"
        return raw, None

    def vals(self):
        return [o["value"] for o in self.opts]

    def jr(self):
        self.undo.append(self.vals())
        self.redo = []

    def find(self, n):
        for o in self.opts:
            if o["name"] == n:
                return o
        return None

    def assign(self, n, raw):
        o = self.find(n)
        if o is None:
            return err("no such option")
        c, why = self.canon(o, raw)
        if c is None:
            return err(why)
        if c != o["value"]:
            self.jr()
            o["value"] = c
        return "ok"

    def exec(self, line):
        w = words(line)
        if not w:
            return err("empty command")
        c, a = w[0], w[1:]
        n = len(a)
        wrong = err("wrong number of arguments")
        if c in ("toggle", "integer", "number", "colour", "choice"):
            need = {"toggle": 2, "colour": 2, "integer": 4, "number": 4, "choice": 3}[c]
            if n != need:
                return wrong
            if not OPT_NAME_RE.match(a[0]):
                return err("invalid option name")
            if any(o["name"].lower() == a[0].lower() for o in self.opts):
                return err("option name in use")
            if len(self.opts) >= 12:
                return err("too many options")
            o = {"name": a[0], "kind": c, "words": "", "lo": 0.0, "hi": 0.0}
            if c in ("integer", "number"):
                if c == "integer":
                    lo, hi = whole_ok(a[2]), whole_ok(a[3])
                else:
                    lo, hi = num_ok(a[2]), num_ok(a[3])
                if lo is None or hi is None:
                    return err("bad limit")
                if lo > hi:
                    return err("empty range")
                o["lo"], o["hi"] = float(lo), float(hi)
            if c == "choice":
                ws = a[2].split("|")
                if len(ws) < 2 or len(ws) > 8:
                    return err("a list needs 2 to 8 words")
                if any(not NAME_RE.match(x) for x in ws):
                    return err("bad word in list")
                o["words"] = a[2]
            cv, why = self.canon(o, a[1])
            if cv is None:
                return err("bad default")
            o["def"] = o["value"] = cv
            self.opts.append(o)
            self.undo = []
            self.redo = []
            return "ok"
        if c == "set":
            if n != 2:
                return wrong
            return self.assign(a[0], a[1])
        if c == "pick":
            if n not in (1, 2):
                return wrong
            o = self.find(a[0])
            if o is None:
                return err("no such option")
            if n == 2:
                r = self.assign(a[0], a[1])
            elif o["kind"] == "toggle":
                r = self.assign(a[0], "off" if o["value"] == "on" else "on")
            else:
                return err(o["name"] + ": a value is required")
            if r == "ok":
                self.picked = o["name"]
            return r
        if c == "reset":
            if n != 0:
                return wrong
            if any(o["value"] != o["def"] for o in self.opts):
                self.jr()
                for o in self.opts:
                    o["value"] = o["def"]
            return "ok"
        if c == "preset":
            if n != 1:
                return wrong
            if a[0] not in PRESETS:
                return err("no such preset")
            if self.opts:
                return err("set is not empty")
            for l in PRESETS[a[0]]:
                self.exec(l)
            return "ok"
        if c in ("undo", "redo"):
            if n != 0:
                return wrong
            src, dst = (self.undo, self.redo) if c == "undo" else (self.redo, self.undo)
            if not src:
                return err("nothing to " + c)
            dst.append(self.vals())
            for o, v in zip(self.opts, src.pop()):
                o["value"] = v
            return "ok"
        return err("unknown command")

    def save(self):
        o = ""
        for p in self.opts:
            o += "%s %s %s" % (p["kind"], p["name"], p["def"])
            if p["kind"] in ("integer", "number"):
                o += " %s %s" % (ntext(p["lo"]), ntext(p["hi"]))
            if p["kind"] == "choice":
                o += " " + p["words"]
            o += "\n"
        for p in self.opts:
            if p["value"] != p["def"]:
                o += "set %s %s\n" % (p["name"], p["value"])
        return o

    def dump(self):
        return self.save() + "picked " + (self.picked or "-") + "\n"

    def load(self, text):
        d = POptions()
        bad = 0
        for ln in text.split("\n"):
            w = words(ln)
            if not w:
                continue
            if w[0] not in ("toggle", "integer", "number", "colour", "choice", "set") or d.exec(ln) != "ok":
                bad += 1
        d.undo = []
        d.redo = []
        return bad, (d if bad == 0 else None)


# ---------------------------------------------------------------------------------------------------------------------------------- scenarios
CASES = []   # dicts: row, tag, mode, lines, results, dump
LOADS = []   # dicts: row, mode, setup, text, bad, dump


def run_case(row, tag, lines, mode=0):
    m = PDoc() if mode == 0 else POptions()
    res = [m.exec(l) for l in lines]
    CASES.append({"row": row, "tag": tag, "mode": mode, "lines": lines, "results": res, "dump": m.dump()})
    return m


def run_load(row, setup, text, mode=0, after=()):
    m = PDoc() if mode == 0 else POptions()
    for l in setup:
        m.exec(l)
    bad, nd = m.load(text)
    if nd is not None:
        m = nd
    res = [m.exec(l) for l in after]
    LOADS.append({"row": row, "mode": mode, "setup": setup, "text": text, "bad": bad, "after": list(after), "after_results": res, "dump": m.dump()})


B3 = ["add a 0 0", "add b 10 0", "add c 10 20"]
B5 = ["add a 0 0", "add b 10 0", "add c 10 20", "add d -5 5", "add e 3 3"]


def rich_setup():
    return ["add a 0 0", "add b 10 0", "add c 10 20", "add d -5 5", "add e 3 3", "script s1 1 1", "script-input s1 x number", "script-input s1 y point list",
            "script-output s1 r curve", "hops h1 2 2", "hops-input h1 p text tree", "hops-output h1 q", "vlist v1 4 4", "vlist-item v1 first 1.5",
            "vlist-item v1 second -2", "cluster cl a b", "group g c d", "wire c d", "wire d e", "zoom-extents", "view-save home", "zoom-region 0 0 100 100",
            "view-save wide", "recompute", "saveas mine compact"]


def row_new():
    r = "D8-GH-CENSUS-0052"
    run_case(r, "effect", B3 + ["select a b", "wire a b", "recompute", "saveas mine compact", "view-save v1", "zoom-extents", "cut"] + ["new"])
    run_case(r, "effect", rich_setup() + ["new", "undo", "redo", "add a 1 1", "undo", "redo"])
    run_case(r, "effect", B3 + ["select a c", "new"])
    run_case(r, "effect", B3 + ["select a c", "saveas keep compact", "new", "select-all", "paste"])
    run_case(r, "effect", ["new", "add n1 1.5e3 -2", "add n2 +3 0", "add n3 -0 0.25", "add n4 1E2 1e-3", "add n5 0.000001 1000000000", "add n_6 999999999.5 -1000000000"])
    run_case(r, "reject", B3 + ["new now", "new  x y"])
    bad_names = ["", "Ab", "1a", "a-b", "a b", "_a", "abcdefghijklmnopq", "a.b", "a:b"]
    run_case(r, "reject", B3 + ["add %s 1 1" % n for n in bad_names if n and " " not in n] + ["add", "add x", "add x 1", "add x 1 2 3", "add a 5 5", "add c 1 1", "frobnicate", "", "   "])
    run_case(r, "effect", ["add abcdefghijklmnop 1 1", "add a1_b2 2 2", "add z 3 3", "add zz9_ 4 4", "add n24 0." + "0" * 21 + "1 1", "add n25 0." + "0" * 22 + "1 1"])
    bad_nums = ["1.", ".5", "1e", "1e+", "abc", "1e10", "1000000001", "-1000000001", "nan", "inf", "-inf", "1,5", "1 2", "0x10", "--1", "+-1", "1.2.3", "1e5.5",
                "123456789012345678901234", "0.00000000000000000000001", "1e1000", "1ee5", "e5", "+", "-", "+.5"]
    run_case(r, "reject", B3 + ["add q%d %s 0" % (i, t) if " " not in t else "add q%d 0 0" % i for i, t in enumerate(bad_nums) if " " not in t] + ["add y 0 %s" % bad_nums[0], "add y 0 %s" % bad_nums[4]])
    run_case(r, "effect", B3 + ["add u1 000123 007", "add u2 1000000000 -1000000000", "add u3 1.0000000000000000001 5", "add u4 12345678901234567890123 1", "add u5 +1e+2 -1E-2",
                                "add u6 0.1234567890123 123456.7890123", "add u7 -0.0 -0e5"])
    run_case(r, "undo", ["add a 1 1", "add b 2 2", "undo", "undo", "undo", "redo", "redo", "redo", "add c 3 3", "undo", "add d 4 4", "redo", "undo", "undo", "redo"])


def row_open():
    r = "D8-GH-CENSUS-0053"
    m = PDoc()
    for l in rich_setup():
        m.exec(l)
    good = m.save()
    run_case(r, "effect", rich_setup() + ["select-all", "cut", "paste"])
    run_load(r, [], good)
    run_load(r, [], "obj a node 1 1 - 0\nobj b node 2 2 - 0", 0, ["group g a b", "group h a", "ungroup g", "cluster k a b"])
    run_load(r, [], "obj a node 1 1 - 0\nobj b node 2 2 - 0\nx", 0, ["wire a b"])
    run_load(r, [], "x", 0, ["add a 1 1"])
    run_load(r, ["add o 1 1", "add p 2 2"], "obj a node 1 1 - 0\n", 0, ["undo", "redo"])
    run_load(r, ["add o 1 1", "add p 2 2", "undo"], "obj a node 1 1 - 0\n", 0, ["redo", "undo"])
    run_load(r, ["add o 1 1", "add p 2 2", "undo"], "obj a node 1 1 - 0\nobj b node 2 2 - 0\nx\n", 0, ["redo", "undo"])
    run_load(r, [], "wire a b\n")
    run_load(r, [], "wire a b\nwire b a\nwire a b\nobj a node 1 1 - 0\nwire a a\n")
    run_load(r, ["add old 5 5", "select old", "cut", "add z 9 9", "select z", "wire z z"], good)
    run_load(r, ["add old 5 5", "select old", "cut", "paste", "undo"], "doc w1 compact 4\nview 1.5 -2 3e-05\n")
    run_load(r, [], "\n  \n" + good.replace("\n", "\n\n") + "   \n")
    run_load(r, [], good.replace("\n", "\r\n"))
    run_load(r, ["add a 1 1"], good + "bogus line\n")
    run_load(r, ["add a 1 1"], good + "bogus\nwire x\nobj q node 1 1 -\n")
    run_load(r, ["add a 1 1"], "doc untitled text 0\nin x generic item\n")
    run_load(r, ["add a 1 1"], "doc untitled text 0\nitem lab 5\n")
    run_load(r, ["add a 1 1"], "doc untitled text 0\ninner x 1 1\n")
    run_load(r, ["add a 1 1"], "doc untitled text 0\nout x generic item\n")
    run_load(r, ["add a 1 1"], "doc Bad text 0\n")
    run_load(r, ["add a 1 1"], "doc untitled xml 0\n")
    run_load(r, ["add a 1 1"], "doc untitled text|compact 0\n")
    run_load(r, ["add a 1 1"], "obj a node|script 1 1 - 0\nobj b script 1 1 - 0\nin x generic|number item\nin y generic item|list\n")
    run_load(r, ["add a 1 1"], "doc untitled text -1\n")
    run_load(r, ["add a 1 1"], "doc untitled text 1234567\n")
    run_load(r, ["add a 1 1"], "doc untitled text\n")
    run_load(r, ["add a 1 1"], "doc untitled text 0 9\n")
    run_load(r, ["add a 1 1"], "view 1 2\nview 1 2 3 4\nview x 2 3\nview 1 y 3\nview 1 2 z\n")
    run_load(r, ["add a 1 1"], "nview home 1 2 3\nnview Home 1 2 3\nnview home 1 2\nnview home x 2 3\nnview home 1 y 3\nnview home 1 2 z\n")
    run_load(r, ["add a 1 1"], "obj a node 1 1 - 0\nobj a node 2 2 - 0\n")
    run_load(r, ["add a 1 1"], "obj a node 1 1 - 0\ninner a 1 1\nobj b node 1 1 - 0\ninner b 1 1\ninner c 1 1\nobj c node 1 1 - 0\n")
    run_load(r, ["add a 1 1"], "obj a frob 1 1 - 0\nobj b node 1 1 G 0\nobj c node x 1 - 0\nobj d node 1 y - 0\nobj e node 1 1 - -1\nobj f node 1 1 - 1234567\nobj g node 1 1 -\nobj H node 1 1 - 0\n")
    run_load(r, ["add a 1 1"], "obj a script 1 1 - 0\nin x generic item\nin X generic item\nin y bogus item\nin z generic bogus\nin w generic\nout q curve list\nout q2 bogus list\n")
    run_load(r, ["add a 1 1"], "obj a vlist 1 1 - 0\nitem one 1\nitem One 1\nitem two x\nitem three\n")
    run_load(r, ["add a 1 1"], "obj a cluster 1 1 - 0\ninner x 1 2\ninner X 1 2\ninner y a 2\ninner z 1 b\ninner w 1\n")
    run_load(r, ["add a 1 1"], "wire a b\nwire A b\nwire a B\nwire a\nwire a b c\n")
    run_load(r, ["add a 1 1"], "obj a node 1e9 -1e9 - 0\nobj b node 1000000001 0 - 0\n")
    run_load(r, ["add a 1 1"], "\t doc \t tabbed \t compact \t 2 \t\n")
    run_load(r, ["add a 1 1", "select a", "cut"], "")
    run_load(r, ["add a 1 1", "select a", "cut"], "obj k node 1 1 - 0\n")


def row_save():
    r = "D8-GH-CENSUS-0055"
    run_case(r, "effect", rich_setup())
    run_case(r, "effect", [])
    run_case(r, "effect", B5 + ["view-save zz", "view-save aa", "view-save mm", "zoom-region -3.5 2 7.25 9", "wire e a", "wire a e", "recompute", "recompute", "add late 1 1"])
    run_case(r, "effect", ["script s 1e-5 123456789.123456", "script-input s a", "script-input s b number list", "script-input s c integer tree", "script-output s o text",
                           "vlist v 0 0", "vlist-item v lab 1e2", "vlist-item v lab2 0.30000000000000004", "hops h 3 3", "hops-input h hi boolean item",
                           "hops-output h ho point list", "select s v", "cut", "paste"])
    run_case(r, "undo", rich_setup() + ["undo", "undo", "undo", "redo"])


def row_saveas():
    r = "D8-GH-CENSUS-0056"
    run_case(r, "effect", ["saveas mine compact", "saveas other text", "saveas a_1 compact", "saveas abcdefghijklmnop text"])
    run_case(r, "reject", ["saveas mine compact", "saveas", "saveas x", "saveas x text y", "saveas Mine text", "saveas 1x text", "saveas abcdefghijklmnopq text",
                           "saveas ok1 xml", "saveas ok1 Text", "saveas ok1 compact2", "saveas Bad xml", "saveas x-y text"])
    run_case(r, "effect", B3 + ["saveas mine compact", "add d 1 1", "undo", "undo", "redo", "new", "saveas again text"])


def row_cut():
    r = "D8-GH-CENSUS-0063"
    run_case(r, "effect", B5 + ["wire a b", "wire b c", "wire c d", "wire d e", "wire a e", "select a c", "cut"])
    run_case(r, "effect", B5 + ["select e a", "cut", "paste", "select b", "cut"])
    run_case(r, "effect", B5 + ["group g a b", "recompute", "recompute", "select a b", "cut", "paste"])
    run_case(r, "effect", B3 + ["select a", "cut", "add a 1 1", "paste", "select b", "cut", "paste"])
    run_case(r, "effect", B3 + ["select a", "cut", "paste", "undo", "redo", "undo", "undo"])
    run_case(r, "effect", B5 + ["select a", "cut", "select b c", "paste"])
    run_case(r, "reject", B3 + ["cut", "cut now", "paste", "paste x", "select a", "cut", "paste", "paste"])
    run_case(r, "undo", B5 + ["wire a b", "select a b", "cut", "undo", "redo", "undo", "paste", "undo", "redo", "paste", "undo", "undo"])
    run_case(r, "effect", ["script s 0 0", "script-input s i number", "vlist v 1 1", "vlist-item v one 1", "select s v", "cut", "paste"])


def row_delete():
    r = "D8-GH-CENSUS-0064"
    run_case(r, "effect", B5 + ["wire a b", "wire b c", "wire c d", "wire d e", "wire a e", "select b d", "delete"])
    run_case(r, "effect", B5 + ["select a", "cut", "select e", "delete", "paste"])
    run_case(r, "effect", B3 + ["select a b c", "delete", "add a 2 2", "select-all", "delete"])
    run_case(r, "reject", B3 + ["delete", "delete x", "select a", "delete", "delete"])
    run_case(r, "reject", B3 + ["undo now", "redo now", "undo 1", "select a", "delete", "undo", "redo 2"])
    run_case(r, "undo", B3 + ["wire a b", "select a", "delete", "undo", "redo", "undo", "undo", "redo", "redo", "undo"])
    run_case(r, "undo", ["add a 0 0", "add b 1 1", "select a b", "undo", "undo", "redo", "undo", "undo", "undo", "redo"])
    run_case(r, "undo", B3 + ["select a c", "undo", "undo", "undo", "redo", "redo", "redo"])


def row_selectall():
    r = "D8-GH-CENSUS-0065"
    run_case(r, "effect", ["select-all"])
    run_case(r, "effect", B5 + ["select-all", "select c", "select-all"])
    run_case(r, "effect", B5 + ["select d b d b", "select e", "select a b c d e", "select c b"])
    run_case(r, "reject", B3 + ["select b", "select-all x", "select", "select zz", "select a zz", "select zz a", "select A", "select-all 1"])
    run_case(r, "effect", ["script s 0 0", "hops h 1 1", "vlist v 2 2", "add n 3 3", "add m 4 4", "cluster c n m", "select-all", "select c s"])


def row_zoomext():
    r = "D8-GH-CENSUS-0066"
    run_case(r, "effect", ["add a 50 50", "add b -20 -10", "add c 120 90", "zoom-extents"])
    run_case(r, "effect", ["add a 120 90", "add b 50 50", "add c -20 -10", "zoom-extents"])
    run_case(r, "effect", ["add a 3 4", "zoom-extents"])
    run_case(r, "effect", ["add a 0 0", "add b 100 0", "zoom-extents"])
    run_case(r, "effect", ["add a 0 0", "add b 0 100", "zoom-extents"])
    run_case(r, "effect", ["add a 0 0", "add b 100 50", "zoom-extents"])
    run_case(r, "effect", ["add a 0 0", "add b 50 100", "zoom-extents"])
    run_case(r, "effect", ["add a -30.5 20", "add b 12 -7", "add c 0.5 3", "zoom-extents"])
    run_case(r, "effect", ["add a 10 10", "add b 20 10", "add c 15 10", "select a", "zoom-extents", "zoom-extents"])
    run_case(r, "effect", ["add a 1e-3 2e-3", "add b 2e-3 5e-3", "zoom-extents"])
    run_case(r, "effect", ["add a 0 0", "add b 0.5 0", "zoom-extents"])
    run_case(r, "effect", ["add a 0 0", "add b 0 0.5", "zoom-extents"])
    run_case(r, "effect", ["add a 0 0", "add b 1 0", "zoom-extents"])
    run_case(r, "effect", ["add a 0 0", "add b 0 1", "zoom-extents"])
    run_case(r, "effect", ["add a 0 0", "add b 0.5 0.25", "zoom-extents"])
    run_case(r, "effect", ["add a -1000000000 -1000000000", "add b 1000000000 1000000000", "zoom-extents"])
    run_case(r, "effect", ["add a 0 0", "add b 1 0", "select b", "zoom-extents", "delete", "zoom-extents"])
    run_case(r, "effect", ["add a 0 0", "add b 10 6", "add c 5 3", "cluster k a b", "zoom-extents"])
    run_case(r, "reject", ["zoom-extents", "add a 1 1", "zoom-extents now", "zoom-extents 1 2", "new", "zoom-extents"])


def row_zoomsel():
    r = "D8-GH-CENSUS-0067"
    run_case(r, "effect", B5 + ["select a", "zoom-selected"])
    run_case(r, "effect", B5 + ["select a b", "zoom-selected"])
    run_case(r, "effect", B5 + ["select b c", "zoom-selected"])
    run_case(r, "effect", B5 + ["select a c d", "zoom-selected", "select e", "zoom-selected"])
    run_case(r, "effect", ["add a 0 0", "add b 100 0", "add c 0 100", "select a b", "zoom-selected", "select a c", "zoom-selected"])
    run_case(r, "effect", ["add a 0 0", "add b 100 50", "add c 1000 1000", "select a b", "zoom-selected"])
    run_case(r, "effect", ["add a 0 0", "add b 50 100", "add c 1000 1000", "select b a", "zoom-selected"])
    run_case(r, "reject", B3 + ["zoom-selected", "select a", "zoom-selected now", "delete", "zoom-selected", "select-all", "zoom-selected x"])


def row_zoomreg():
    r = "D8-GH-CENSUS-0068"
    run_case(r, "effect", ["zoom-region 0 0 800 600", "zoom-region 0 0 400 600", "zoom-region 0 0 800 300", "zoom-region 10 20 20 50", "zoom-region 20 50 10 20"])
    run_case(r, "effect", ["zoom-region -5.5 3 4.5 -9", "zoom-region 1e2 1e2 3E2 4e2", "zoom-region +1 +1 -1 -1", "zoom-region 0 0 0.001 0.001", "zoom-region 0 0 1000000000 1000000000"])
    run_case(r, "effect", ["zoom-region 0 0 100 100", "zoom-region 0 0 100 100", "zoom-region 0 0 1 100", "zoom-region 0 0 100 1"])
    run_case(r, "reject", ["zoom-region", "zoom-region 1 2 3", "zoom-region 1 2 3 4 5", "zoom-region 0 0 0 5", "zoom-region 0 0 5 0", "zoom-region 3 3 3 3", "zoom-region a 0 5 5",
                           "zoom-region 0 b 5 5", "zoom-region 0 0 c 5", "zoom-region 0 0 5 d", "zoom-region 1. 0 5 5", "zoom-region 0 0 1e10 5", "zoom-region -1000000001 0 5 5",
                           "zoom-region 0 0 5 1000000001", "zoom-region 0 0 .5 5", "zoom-region 0 0 5 nan", "zoom-region 2 2 2.0 5"])
    run_case(r, "effect", ["add a 1 1", "add b 3 3", "select a", "zoom-region 0 0 10 10", "zoom-extents", "zoom-region 0 0 10 10", "zoom-selected"])


def row_views():
    r = "D8-GH-CENSUS-0069"
    run_case(r, "effect", ["zoom-region 0 0 100 100", "view-save one", "zoom-region 0 0 10 10", "view-save two", "view-recall one", "view-recall two", "view-recall one"])
    run_case(r, "effect", ["zoom-region 0 0 100 100", "view-save one", "zoom-region 0 0 10 10", "view-save one", "view-recall one"])
    run_case(r, "effect", ["zoom-region 0 0 100 100", "view-save one", "view-save two", "view-delete one", "view-recall two", "view-delete two"])
    names = ["v%d" % i for i in range(9)]
    run_case(r, "effect", ["zoom-region 0 0 %d %d" % (10 + i, 10 + i) for i in range(1)] + ["view-save %s" % n for n in names[:8]] + ["view-save v3", "view-save v9", "view-delete v0", "view-save v9", "view-save v8"])
    run_case(r, "reject", ["view-save", "view-save a b", "view-recall", "view-recall x", "view-delete", "view-delete x", "view-save Bad", "view-recall Bad", "view-delete Bad",
                           "view-save 1a", "view-recall a b", "view-delete a b", "view-save abcdefghijklmnopq", "view-save abcdefghijklmnop"])
    run_case(r, "undo", ["zoom-region 0 0 100 100", "view-save one", "zoom-region 0 0 10 10", "view-save two", "view-delete one", "undo", "undo", "view-recall one", "redo", "redo", "undo", "undo", "undo", "view-recall one"])
    run_case(r, "effect", B3 + ["zoom-extents", "view-save home", "add far 500 500", "zoom-extents", "view-save far", "view-recall home", "select a", "view-recall far"])


def row_recompute():
    r = "D8-GH-CENSUS-0079"
    run_case(r, "effect", B3 + ["recompute"])
    run_case(r, "effect", B3 + ["recompute", "recompute", "add late 1 1", "recompute", "add later 2 2"])
    run_case(r, "effect", ["recompute", "recompute", "recompute", "add a 0 0"])
    run_case(r, "effect", B3 + ["recompute", "select a", "cut", "recompute", "paste", "recompute", "new", "recompute"])
    run_case(r, "reject", B3 + ["recompute now", "recompute 1", "recompute"])
    run_case(r, "effect", B3 + ["group g a b", "cluster k a b", "recompute"] if False else B3 + ["cluster k a b", "recompute", "explode k", "recompute"])


def row_wireadd():
    r = "D8-GH-CENSUS-0085"
    run_case(r, "effect", B5 + ["wire a b", "wire c b", "wire d b", "wire b a", "wire e a"])
    run_case(r, "effect", B5 + ["wire e d", "wire a b", "wire b c", "wire a c", "wire c a"])
    run_case(r, "reject", B3 + ["wire", "wire a", "wire a b c", "wire a a", "wire a zz", "wire zz a", "wire zz zz", "wire a b", "wire a b", "wire b a", "wire b b"])
    run_case(r, "undo", B3 + ["wire a b", "wire b c", "undo", "undo", "undo", "redo", "wire a c", "redo", "undo", "undo", "redo"])
    run_case(r, "effect", B3 + ["cluster k a b", "wire k c", "wire c k", "wire a c"])


def row_wirerem():
    r = "D8-GH-CENSUS-0086"
    run_case(r, "effect", B5 + ["wire a b", "wire c b", "wire d b", "wire b a", "unwire c b"])
    run_case(r, "effect", B5 + ["wire a b", "wire b c", "wire c d", "unwire a b", "unwire c d", "unwire b c"])
    run_case(r, "effect", B5 + ["wire a b", "wire b a", "unwire b a", "wire b a"])
    run_case(r, "reject", B3 + ["unwire", "unwire a", "unwire a b c", "unwire a b", "wire a b", "unwire b a", "unwire zz a", "unwire a b", "unwire a b"])
    run_case(r, "undo", B3 + ["wire a b", "wire b c", "unwire a b", "undo", "undo", "redo", "redo", "undo", "undo", "undo"])


def row_ungroup():
    r = "D8-GH-CENSUS-0087"
    run_case(r, "effect", B5 + ["group g1 a b", "group g2 c d", "ungroup g1"])
    run_case(r, "effect", B5 + ["group g1 a b c", "ungroup g1", "group g1 e a", "group g_2 b"])
    run_case(r, "effect", B5 + ["group abcdefghijklmnop e", "group a1_ d", "ungroup abcdefghijklmnop", "ungroup a1_"])
    run_case(r, "effect", B3 + ["group a a b", "ungroup a", "group b b"])
    run_case(r, "reject", B3 + ["group", "group g", "group g zz", "group Bad a", "group 1a a", "group abcdefghijklmnopq a", "group g a a", "group g a", "group g b", "group h a",
                                "group h b b", "group h b zz", "group h zz b", "ungroup", "ungroup zz", "ungroup g x", "ungroup Bad", "ungroup g", "ungroup g"])
    run_case(r, "undo", B3 + ["group g a b", "ungroup g", "undo", "undo", "redo", "redo", "undo", "undo", "undo", "redo"])
    run_case(r, "effect", B3 + ["group g a b", "select a", "cut", "paste", "group g a"])


def row_explode():
    r = "D8-GH-CENSUS-0113"
    run_case(r, "effect", B5 + ["cluster k a b", "explode k"])
    run_case(r, "effect", ["add a 0 0", "add b 3 4", "add c 7 -9", "cluster k a b c"])
    run_case(r, "effect", ["add a 0 1", "add b 3 4", "add c 7 -9", "add d 2 10", "cluster k a b c d"])
    run_case(r, "effect", ["add a 0 0", "add b 3 4", "add c 7 -9", "cluster k c a", "select k", "undo"])
    run_case(r, "effect", B5 + ["cluster k c a e", "explode k"])
    run_case(r, "effect", B5 + ["cluster k b d", "select k", "explode k", "cluster q d b", "explode q"])
    run_case(r, "effect", ["add a 0 0", "add b 3 4", "add c 7 -9", "add d 1.5 2.5", "cluster k a b c", "cluster m d", "explode m", "explode k"])
    run_case(r, "effect", ["add p -1000000000 5", "add q 1000000000 -5", "cluster k p q", "explode k"])
    run_case(r, "effect", B5 + ["wire a e", "cluster k a b", "wire k c", "explode k"])
    run_case(r, "reject", B5 + ["script s 0 0", "group g c d", "cluster", "cluster k", "cluster Bad a", "cluster k zz", "cluster k a zz", "cluster k s a", "cluster k c a", "cluster k a a",
                                "cluster a b e", "cluster abcdefghijklmnopq a b", "cluster k a b", "cluster k e", "cluster e1 a", "cluster b e", "add a 9 9", "add b 9 9",
                                "explode", "explode zz", "explode e", "explode k x", "explode a", "explode s"])
    run_case(r, "effect", B5 + ["select c e", "cluster k a b"])
    run_case(r, "effect", B5 + ["cluster k a b", "select c e", "explode k"])
    run_case(r, "undo", B5 + ["cluster k a b", "explode k", "undo", "undo", "redo", "redo", "undo", "undo", "undo", "undo", "redo"])
    run_case(r, "effect", B5 + ["cluster k a b", "add x 1 2", "recompute", "explode k", "recompute"])


def row_vlist():
    r = "D8-GH-CENSUS-0112"
    run_case(r, "effect", ["vlist v 0 0", "vlist-item v one 1", "vlist-item v two 2.50", "vlist-item v three 1e2", "vlist-edit v 1 two 3", "vlist-edit v 0 uno -0",
                           "vlist-edit v 2 three 3", "vlist-edit v 2 tres 1E-3"])
    run_case(r, "effect", ["vlist v 0 0", "vlist-item v a 0.30000000000000004", "vlist-item v b 123456789012", "vlist-item v c +5", "vlist-item v d 1000000000", "vlist-item v e -1000000000"])
    run_case(r, "effect", ["vlist v 0 0", "vlist w 1 1", "vlist-item v one 1", "vlist-item w one 2", "vlist-edit w 0 one 3", "vlist-edit v 0 two 4"])
    run_case(r, "effect", ["vlist v 0 0"] + ["vlist-item v i%d %d" % (i, i) for i in range(12)] + ["vlist-item v i12 12", "vlist-edit v 11 last 99", "vlist-edit v 0 first 0"])
    run_case(r, "reject", ["vlist v 0 0", "vlist-item v one 1", "vlist-item v two 2", "vlist-edit v 0 one 1", "vlist-edit v 0 two 1", "vlist-edit v 1 one 1", "vlist-edit v 2 x 1",
                           "vlist-edit v 99 x 1", "vlist-edit v 000001 two 1", "vlist-edit v 0000001 two 1", "vlist-edit v -1 x 1", "vlist-edit v a x 1", "vlist-edit v 1.5 x 1", "vlist-edit v 0 Bad 1", "vlist-edit v 0 x one", "vlist-edit v 0 x",
                           "vlist-edit v 0", "vlist-edit v", "vlist-edit", "vlist-edit v 0 x 1 2", "vlist-edit zz 0 x 1", "vlist-item", "vlist-item v", "vlist-item v x", "vlist-item v x 1 2",
                           "vlist-item zz x 1", "vlist-item v one 5", "vlist-item v Bad 1", "vlist-item v 1x 1", "vlist-item v x 1e10", "vlist-item v x abc", "vlist-edit v 0000001 x 1",
                           "vlist-edit v 1234567 x 1", "vlist-edit v 0 x 1e10"])
    run_case(r, "reject", ["add n 0 0", "script s 0 0", "hops h 0 0", "vlist-item n x 1", "vlist-item s x 1", "vlist-item h x 1", "vlist-edit n 0 x 1", "vlist-edit s 0 x 1", "vlist-edit h 0 x 1"])
    run_case(r, "undo", ["vlist v 0 0", "vlist-item v one 1", "vlist-item v two 2", "vlist-edit v 0 uno 5", "undo", "undo", "redo", "redo", "undo", "undo", "undo", "undo", "redo"])


def param_rows(script, side):
    kind = "script" if script else "hops"
    cmd = "%s-%s" % (kind, "input" if side == "in" else "output")
    other = "%s-%s" % (kind, "output" if side == "in" else "input")
    rid = {("script", "in"): "D8-GH-CENSUS-0127", ("script", "out"): "D8-GH-CENSUS-0128", ("hops", "in"): "D8-GH-CENSUS-0125", ("hops", "out"): "D8-GH-CENSUS-0126"}[(kind, side)]
    mk = "%s c1 4 4" % kind
    run_case(rid, "effect", [mk, "%s c1 first" % cmd, "%s c1 second number" % cmd, "%s c1 third curve" % cmd] + (["%s c1 fourth text list" % cmd, "%s c1 fifth point tree" % cmd] if not script else [])
             + ["%s c1 sixth boolean" % cmd, "%s c1 seventh integer" % cmd, "%s c1 eighth generic" % cmd])
    run_case(rid, "effect", [mk, "%s c1 a1" % cmd, "%s c1 b2 generic" % cmd, "%s c1 c3 number" % cmd, "%s c1 d4 integer" % cmd, "%s c1 e5 text" % cmd, "%s c1 f6 point" % cmd,
                             "%s c1 g7 curve" % cmd, "%s c1 h8 boolean" % cmd])
    if not script:
        run_case(rid, "effect", [mk, "%s c1 a number item" % cmd, "%s c1 b number list" % cmd, "%s c1 c number tree" % cmd, "%s c1 d" % cmd])
    run_case(rid, "effect", [mk, "%s c1 a" % cmd, "%s c1 abcdefghijklmnop" % cmd, "%s c1 x_9" % cmd, "%s c1 b" % other, "%s c1 c" % other])
    nine = [mk] + ["%s c1 p%d" % (cmd, i) for i in range(9)] + ["%s c1 q" % other]
    run_case(rid, "reject", nine)
    run_case(rid, "reject", [mk, "%s c1 a" % cmd, "%s c1 a" % cmd, "%s c1 a" % other, "%s c1 b" % other, "%s c1 b" % cmd, "%s c1 A" % cmd, "%s c1 A" % other, "%s c1" % cmd, "%s" % cmd,
                             "%s c1 Bad" % cmd, "%s c1 1x" % cmd, "%s c1 a-b" % cmd, "%s c1 abcdefghijklmnopq" % cmd, "%s zz x" % cmd, "%s c1 x bogus" % cmd, "%s c1 x Number" % cmd, "%s c1 x number|integer" % cmd, "%s c1 x |number" % cmd,
                             "%s c1 x number extra" % cmd] + (["%s c1 x number item extra" % cmd, "%s c1 x number bogus" % cmd, "%s c1 x number Item" % cmd, "%s c1 x number item|list" % cmd, "%s c1 x number list" % cmd] if not script else ["%s c1 x number item" % cmd]) + ["add n 0 0", "%s n x" % cmd,
                                                                                                                                                       ("hops h 1 1" if script else "script s 1 1"), "%s %s x" % (cmd, "h" if script else "s")])
    run_case(rid, "undo", [mk, "%s c1 a" % cmd, "%s c1 b number" % cmd, "undo", "undo", "undo", "redo", "redo", "redo", "undo", "%s c1 z" % cmd, "redo"])


def row_options():
    """Rhino rows: modes 1."""
    r = "D8-RHINO-CENSUS-0297"
    run_case(r, "effect", ["toggle A on", "toggle B off", "toggle Cc true", "toggle Dd false", "toggle Ee 1", "toggle Ff 0", "toggle Gg ON", "toggle Hh OFF", "toggle Ii True", "toggle Jj FALSE"], 1)
    run_case(r, "effect", ["toggle A off", "set A on", "set A off", "set A true", "set A false", "set A 1", "set A 0", "set A ON", "set A Off", "set A TRUE", "set A 0", "set A 1"], 1)
    run_case(r, "reject", ["toggle A off", "set A yes", "set A 2", "set A ", "set A onn", "set A o", "set A -1", "set A 01", "set A on,off", "toggle B maybe", "toggle C", "toggle C on on",
                           "set A", "set A on off", "set Zz on", "toggle D 2", "toggle E ''"], 1)
    run_case(r, "effect", ["toggle A off", "pick A", "pick A", "pick A off", "pick A on", "pick A TRUE"], 1)
    run_case(r, "reject", ["toggle A off", "pick", "pick Zz", "pick A yes", "pick A on off", "pick Zz on"], 1)
    run_case(r, "undo", ["toggle A off", "toggle B on", "set A on", "set B on", "set B off", "pick A", "undo", "undo", "undo", "redo", "redo", "undo", "set A on", "redo", "undo", "undo", "undo", "undo", "undo", "redo"], 1)
    r = "D8-RHINO-CENSUS-0299"
    run_case(r, "effect", ["integer N 5 0 10", "integer M -3 -10 -1", "integer P 0 0 0", "integer Q +7 +1 +9", "integer R 007 0 100", "integer S 123456789 0 999999999"], 1)
    run_case(r, "effect", ["integer N 5 0 10", "set N 0", "set N 10", "set N 7", "set N +3", "set N 007", "set N -0", "set N 000000010", "set N 00", "set N 1"], 1)
    run_case(r, "effect", ["integer N 0 -10 10", "set N -10", "set N -1", "set N -0", "set N 10", "set N -000000010", "set N +0"], 1)
    run_case(r, "effect", ["integer N 0 0 999999999", "set N 999999999", "set N 0999999999", "set N 000000000", "set N 123456789"], 1)
    run_case(r, "reject", ["integer N 5 0 10", "set N 11", "set N -1", "set N 1.5", "set N 1e1", "set N abc", "set N ", "set N 1234567890", "set N 0000000005", "set N +", "set N -", "set N 5x", "set N 1 2",
                           "set N 0x5", "set N 10000000000000", "set N 999999999999", "set N 5.", "set N .5", "set N --5"], 1)
    run_case(r, "reject", ["integer A 1 0", "integer A 1 0 5 6", "integer A x 0 5", "integer A 1 x 5", "integer A 1 0 y", "integer A 1 5 0", "integer A 11 0 10", "integer A -1 0 10",
                           "integer A 1 0 10", "integer A 1.5 0 10", "integer A 1 0.5 10", "integer A 1 0 1e1", "integer B 1 1234567890 2000000000", "integer B 1 0 1234567890", "integer B 2000000000 0 10"], 1)
    run_case(r, "reject", ["integer N 5 0 10", "pick N", "pick N 11", "pick N x"], 1)
    run_case(r, "effect", ["integer N 5 0 10", "pick N 7", "pick N 7", "pick N 3"], 1)
    run_case(r, "undo", ["integer N 5 0 10", "set N 6", "set N 6", "set N 7", "undo", "undo", "undo", "redo", "redo", "redo", "undo", "set N 9", "redo", "undo", "undo"], 1)
    r = "D8-RHINO-CENSUS-0298"
    run_case(r, "effect", ["number X 0.5 0 1", "number Y -2.5 -5 5", "number Z 0 0 0", "number W 1e3 1e2 1e4", "number V +0.25 +0 +1", "number U 0.000001 0 1000000", "number T 1000000000 -1000000000 1000000000"], 1)
    run_case(r, "effect", ["number X 0.5 0 1", "set X 0", "set X 1", "set X 0.25", "set X 1.0", "set X 0.1234567890123", "set X 1e-3", "set X 5E-1", "set X +.5" if False else "set X +0.5", "set X -0", "set X 000.5", "set X 0.30000000000000004"], 1)
    run_case(r, "effect", ["number X 0 -1e9 1e9", "set X 123456789.123456", "set X -123456789.987654", "set X 1e9", "set X -1e9", "set X 12345678901.0" if False else "set X 999999999.9999", "set X 0.00000012345678912"], 1)
    run_case(r, "reject", ["number X 0.5 0 1", "set X 1.0000001", "set X -0.0000001", "set X 2", "set X abc", "set X ", "set X 1.", "set X .5", "set X 1e", "set X nan", "set X inf", "set X 1,5",
                           "set X 1e10", "set X 0x1", "set X 1 2", "set X --1", "set X 1.2.3", "set X 1000000001", "set X 123456789012345678901234"], 1)
    run_case(r, "reject", ["number A 0.5 0", "number A 0.5 0 1 2", "number A x 0 1", "number A 0.5 x 1", "number A 0.5 0 y", "number A 0.5 1 0", "number A 2 0 1", "number A -0.1 0 1", "number A 0.5 0 1e10",
                           "number A 0.5 -1e10 1", "number A 1. 0 1", "number A 0.5 .1 1", "number A 0.5 0 1."], 1)
    run_case(r, "reject", ["number X 0.5 0 1", "pick X", "pick X 2", "pick X y"], 1)
    run_case(r, "effect", ["number X 0.5 0 1", "pick X 0.75", "pick X 0.75", "pick X 0.25"], 1)
    run_case(r, "undo", ["number X 0.5 0 1", "set X 0.6", "set X 0.6", "set X 0.7", "undo", "undo", "undo", "redo", "redo", "redo", "undo", "set X 0.9", "redo", "undo", "undo"], 1)
    r = "D8-RHINO-CENSUS-0300"
    run_case(r, "effect", ["colour A #808080", "colour B ff00aa", "colour Cc #FFFFFF", "colour Dd 000000", "colour Ee #aBcDeF", "colour Ff 123456", "colour Gg #abcdef"], 1)
    run_case(r, "effect", ["colour A #808080", "set A #000000", "set A ffffff", "set A #0a1B2c", "set A 0A1b2C", "set A #FfFfFf", "set A abcdef", "set A ABCDEF", "set A 012345", "set A 6789ab", "set A #6789AB"], 1)
    run_case(r, "reject", ["colour A #808080", "set A", "set A #80808", "set A #8080801", "set A 80808", "set A 8080801", "set A #gggggg", "set A ##808080", "set A #80 808", "set A 80808g", "set A g80808",
                           "set A #", "set A ", "set A 0x8080", "set A #80808G", "set A red", "set A #FFFFF@", "set A /00000", "set A :00000", "set A `00000", "set A @00000", "set A 00000g", "set A 00000G"], 1)
    run_case(r, "reject", ["colour A", "colour A #808080 x", "colour A #80808", "colour A zzzzzz", "colour A ##808080", "colour A "], 1)
    run_case(r, "reject", ["colour A #808080", "pick A", "pick A #12345", "pick A red"], 1)
    run_case(r, "effect", ["colour A #808080", "pick A #112233", "pick A 112233", "pick A #445566"], 1)
    run_case(r, "undo", ["colour A #808080", "set A #111111", "set A 111111", "set A #222222", "undo", "undo", "undo", "redo", "redo", "redo", "undo", "set A #333333", "redo", "undo", "undo"], 1)
    r = "D8-RHINO-CENSUS-0295"
    run_case(r, "effect", ["toggle Flag on", "integer Count 3 1 9", "number Scale 1.5 0 10", "colour Tint #336699", "choice Mode fast fast|slow|exact"], 1)
    run_case(r, "effect", ["toggle Flag on", "integer Count 3 1 9", "number Scale 1.5 0 10", "colour Tint #336699", "choice Mode fast fast|slow|exact",
                           "set Mode slow", "set Count 5", "pick Flag", "pick Scale 4", "pick Mode exact", "pick Count 8", "pick Tint ff0000", "reset", "undo", "redo", "undo"], 1)
    run_case(r, "effect", ["toggle A on", "toggle B off", "set A off", "pick B", "pick A", "set B off", "reset", "reset", "set B off", "undo", "undo", "undo", "undo", "redo", "redo", "redo", "redo", "redo"], 1)
    run_case(r, "effect", ["choice M a1 a1|b2", "set M b2", "set M a1", "set M b2", "choice N x1 x1|x2|x3|x4|x5|x6|x7|x8", "set N x8", "set N x1"], 1)
    run_case(r, "reject", ["choice M a1 a1|b2", "set M c3", "set M A1", "set M a1|b2", "set M ", "set M a", "set M a1b2", "set M b2|", "choice N a1", "choice N a1 a1", "choice N a1 a1|", "choice N a1 |a1",
                           "choice N x1 x1|x2|x3|x4|x5|x6|x7|x8|x9", "choice N x1 x1|X2", "choice N x1 x1|2x", "choice N x1 x1||x2", "choice N zz x1|x2", "choice N X1 x1|x2", "choice N x1 x1|x2 x3",
                           "choice N", "choice N x1", "choice", "pick M", "pick M c3"], 1)
    names = ["Opt%d" % i for i in range(13)]
    run_case(r, "reject", ["toggle %s on" % n for n in names] + ["integer Opt13 1 0 2", "set Opt12 off", "reset"], 1)
    run_case(r, "reject", ["toggle Az on", "toggle AZ on", "toggle az on", "toggle Zz on", "toggle zZ on"], 1)
    run_case(r, "effect", ["toggle A on", "reset", "undo", "toggle B on", "set A off", "reset", "reset", "undo", "undo"], 1)
    run_case(r, "effect", ["toggle A on", "set A off", "toggle B on", "undo", "redo", "set B off", "undo"], 1)
    run_case(r, "effect", ["toggle A on", "set A off", "undo", "toggle B on", "redo", "undo"], 1)
    run_case(r, "reject", ["toggle Density on", "toggle DENSITY on", "toggle density on", "toggle Dens1ty on", "number DeNsItY 0 0 1", "toggle 1A on", "toggle A_B on", "toggle A-B on", "toggle A.B on",
                           "toggle Abcdefghijklmnopqrstuvwx on", "toggle Abcdefghijklmnopqrstuvwxy on", "toggle Z on", "toggle Z2 on", "toggle A on", "toggle a on", "frobnicate", "", "set", "set A", "pick A B C", "reset now",
                           "undo now", "redo now", "preset", "preset meshing extra", "integer"], 1)
    run_case(r, "effect", ["toggle A on", "toggle B on", "integer N 1 0 9", "set A off", "set B off", "set N 9", "pick N 2", "pick A", "pick Zz", "pick B", "reset", "undo", "redo", "undo", "undo", "undo", "undo", "undo", "undo", "undo"], 1)
    run_case(r, "undo", ["toggle A on", "toggle B on", "undo", "redo", "set A off", "undo", "undo", "redo", "redo", "redo", "reset", "undo"], 1)
    for pname, rid in (("meshing", "D8-RHINO-CENSUS-0196"), ("subd", "D8-RHINO-CENSUS-0208"), ("application", "D8-RHINO-CENSUS-0163"), ("write3d", "D8-RHINO-CENSUS-0320"),
                       ("read", "D8-RHINO-CENSUS-0321"), ("write", "D8-RHINO-CENSUS-0322")):
        preset_cases(pname, rid)


def preset_cases(pname, rid):
    lines = PRESETS[pname]
    run_case(rid, "effect", ["preset " + pname], 1)
    run_case(rid, "reject", ["preset " + pname, "preset " + pname, "preset nosuch", "preset", "preset Meshing", "toggle Extra on", "undo", "redo"], 1)
    run_case(rid, "reject", ["toggle Extra on", "preset " + pname], 1)
    acc, rej, flips = [], [], []
    ext, lastacc = [], []
    for l in lines:
        w = l.split()
        k, n = w[0], w[1]
        if k in ("integer", "number"):
            lo, hi = w[3], w[4]
            lov, hiv = float(lo), float(hi)
            acc += ["set %s %s" % (n, lo), "set %s %s" % (n, hi)]
            below = "%.15g" % (lov - max(abs(lov), 1e-3) * 1e-6) if k == "number" else str(int(lov) - 1)
            above = "%.15g" % (hiv + max(abs(hiv), 1e-3) * 1e-6) if k == "number" else str(int(hiv) + 1)
            rej += ["set %s %s" % (n, below), "set %s %s" % (n, above), "set %s abc" % n, "pick %s" % n, "pick %s abc" % n]
            if k == "integer":
                rej += ["set %s 1.5" % n, "set %s +" % n, "set %s -" % n, "set %s 0000000005" % n, "set %s -+5" % n, "set %s 1e1" % n]
            mid = ntext((lov + hiv) / 2) if k == "number" else str((int(lov) + int(hiv)) // 2)
            acc.append("set %s %s" % (n, mid))
            ext.append("pick %s %s" % (n, lo))
            if k == "integer":
                ext += ["set %s %09d" % (n, int(mid)), "set %s +%d" % (n, int(lo)), "set %s +%09d" % (n, int(mid))]
        elif k == "toggle":
            acc += ["pick " + n, "pick " + n, "set %s on" % n, "set %s off" % n]
            rej += ["set %s maybe" % n]
            ext += ["set %s TRUE" % n, "set %s 0" % n, "set %s 1" % n, "set %s false" % n, "set %s ON" % n, "set %s Off" % n, "set %s FALSE" % n, "pick %s on" % n, "pick %s off" % n]
        elif k == "choice":
            for x in w[3].split("|"):
                acc.append("set %s %s" % (n, x))
            rej += ["set %s %s" % (n, w[3].split("|")[0].upper()), "set %s nosuchword" % n, "set %s %s" % (n, "|".join(w[3].split("|")[:2])), "set %s %s" % (n, w[3]), "pick %s" % n, "pick %s nosuchword" % n]
            ext.append("pick %s %s" % (n, w[3].split("|")[-1]))
        elif k == "colour":
            acc += ["set %s #00ff7f" % n, "set %s 123abc" % n]
            rej += ["set %s #12345" % n, "set %s #12345g" % n, "pick %s" % n]
            ext.append("pick %s #A1b2C3" % n)
        lastacc = [a for a in acc + ext if a.split()[1] == n]
    rej += ["", "set", "set NoSuch", "set NoSuch 1", "set %s 1 2" % lines[0].split()[1], "pick", "pick NoSuch", "pick NoSuch 1", "pick %s 1 2" % lines[0].split()[1], "reset now", "undo now", "redo now",
            "frobnicate", "preset", "preset %s extra" % pname]
    run_case(rid, "effect", ["preset " + pname] + acc + ext, 1)
    run_case(rid, "reject", ["preset " + pname] + rej, 1)
    run_case(rid, "undo", ["preset " + pname] + acc[:4] + ["undo", "undo", "redo", "reset", "undo", "undo", "undo", "undo", "undo", "redo", "redo"] + acc[4:6] + ["reset", "reset", "undo", "redo"], 1)
    run_case(rid, "undo", ["preset " + pname] + lastacc + ["undo", "undo", "redo", "undo", "undo", "undo", "redo", "reset", "undo", "redo"], 1)
    run_case(rid, "undo", ["preset " + pname, acc[0], acc[1], "undo", acc[2], "redo", "undo", "undo", "redo", "redo", "redo"], 1)
    run_case(rid, "undo", ["preset " + pname, acc[0], acc[1], "reset", "undo"], 1)
    run_case(rid, "effect", ["preset " + pname, "reset"] + acc[:3] + ["reset", "reset", "undo"], 1)
    run_case(rid, "effect", ["preset " + pname] + acc + ["pick %s" % lines[-1].split()[1]], 1)
    run_case(rid, "effect", ["preset " + pname] + ["pick " + l.split()[1] for l in lines if l.split()[0] == "toggle"], 1)
    o = POptions()
    for l in ["preset " + pname] + acc[:3] + lastacc:
        o.exec(l)
    good = o.save()
    run_load(rid, [], good, 1)
    run_load(rid, ["toggle Old on", "set Old off"], good, 1, ["undo", "redo"])
    run_load(rid, ["toggle Old on"], "\n  \n" + good.replace("\n", "\n\n") + "   \n", 1, ["undo"])
    run_load(rid, ["toggle Old on", "set Old off"], good + "set Zz 1\n", 1, ["undo"])
    run_load(rid, ["toggle Old on"], good + "frob\n" + good, 1)
    run_load(rid, ["toggle Old on"], "", 1)
    run_load(rid, ["toggle Old on"], good.rstrip("\n"), 1)
    run_load(rid, ["toggle Old on"], good + "frob", 1)
    run_load(rid, ["toggle Old on"], good + "x", 1)
    run_load(rid, ["toggle Old on", "set Old off"], "undo\nredo\nreset\npick A\npreset meshing\n", 1)
    run_load(rid, ["toggle Old on", "set Old off"], "toggle A on\npick A\n", 1)
    run_load(rid, ["toggle Old on"], good + "reset\n", 1)


def option_loads():
    r = "D8-RHINO-CENSUS-0295"
    o = POptions()
    for l in ["preset application", "set AutosaveMinutes 5", "set Language de", "pick ShowGrid", "set BackgroundColour #FFEE00"]:
        o.exec(l)
    good = o.save()
    run_load(r, [], good, 1)
    run_load(r, ["toggle Old on", "set Old off", "pick Old"], good, 1)
    run_load(r, ["toggle Old on"], good + "frob\n", 1)
    run_load(r, ["toggle Old on", "set Old off"], good + "set Zz 1\n", 1)
    run_load(r, ["toggle Old on"], good + "set ShowGrid maybe\n", 1)
    run_load(r, ["toggle Old on"], "undo\nredo\nreset\npick A\npreset meshing\n", 1)
    run_load(r, ["toggle Old on"], "\n\ntoggle A on\n\n  \nset A off\n", 1)
    run_load(r, ["toggle Old on"], "toggle A on\ntoggle A off\ninteger N 1 5 0\nnumber M x 0 1\nchoice C a1 a1\ncolour K zz\n", 1)
    run_load(r, ["toggle Old on"], "", 1)
    run_load(r, ["toggle Old on"], "toggle A on\nx", 1, ["undo"])
    run_load(r, ["toggle Old on"], "toggle A on\nset A off", 1, ["undo", "redo"])
    run_load(r, ["toggle Old on"], "toggle A on\nset A off\nset A on\n", 1, ["undo"])
    run_load(r, ["toggle Old on", "set Old off", "pick Old"], "toggle A on\nset A off\n", 1, ["redo", "reset", "undo"])
    run_load(r, ["toggle Old on", "set Old off"], "toggle Q on\npick Q\n", 1)


# Rows withdrawn after review: D8-GH-CENSUS-0056 is held by branch w0-p2-census82 (a different statement), and D8-RHINO-CENSUS-0295, 0297, 0298, 0299, 0300, 0320, 0321, 0322 by
# branch w0-p2-census88; their cases are not part of this family any more (the functions row_saveas, row_options and option_loads stay in the file as history and are not called).
WITHDRAWN = ["D8-GH-CENSUS-0056", "D8-RHINO-CENSUS-0295", "D8-RHINO-CENSUS-0297", "D8-RHINO-CENSUS-0298", "D8-RHINO-CENSUS-0299", "D8-RHINO-CENSUS-0300",
             "D8-RHINO-CENSUS-0320", "D8-RHINO-CENSUS-0321", "D8-RHINO-CENSUS-0322"]
SPLIT_BASE = ["D8-GH-CENSUS-0052", "D8-GH-CENSUS-0053", "D8-GH-CENSUS-0055", "D8-GH-CENSUS-0056", "D8-GH-CENSUS-0063", "D8-GH-CENSUS-0064", "D8-GH-CENSUS-0065", "D8-GH-CENSUS-0066",
              "D8-GH-CENSUS-0067", "D8-GH-CENSUS-0068", "D8-GH-CENSUS-0069", "D8-GH-CENSUS-0079", "D8-GH-CENSUS-0085", "D8-GH-CENSUS-0086", "D8-GH-CENSUS-0087", "D8-GH-CENSUS-0112",
              "D8-GH-CENSUS-0113", "D8-GH-CENSUS-0125", "D8-GH-CENSUS-0126", "D8-GH-CENSUS-0127", "D8-GH-CENSUS-0128", "D8-RHINO-CENSUS-0163", "D8-RHINO-CENSUS-0196", "D8-RHINO-CENSUS-0208",
              "D8-RHINO-CENSUS-0295", "D8-RHINO-CENSUS-0297", "D8-RHINO-CENSUS-0298", "D8-RHINO-CENSUS-0299", "D8-RHINO-CENSUS-0300", "D8-RHINO-CENSUS-0320", "D8-RHINO-CENSUS-0321",
              "D8-RHINO-CENSUS-0322"]


def build():
    row_new(); row_open(); row_save(); row_cut(); row_delete(); row_selectall(); row_zoomext(); row_zoomsel(); row_zoomreg(); row_views(); row_recompute()
    row_wireadd(); row_wirerem(); row_ungroup(); row_explode(); row_vlist()
    for script in (True, False):
        for side in ("in", "out"):
            param_rows(script, side)
    for pname, rid in (("meshing", "D8-RHINO-CENSUS-0196"), ("subd", "D8-RHINO-CENSUS-0208"), ("application", "D8-RHINO-CENSUS-0163")):
        preset_cases(pname, rid)


# ---------------------------------------------------------------------------------------------------------------------------------- rows
DOC_COMMANDS = {
    "D8-GH-CENSUS-0052": ("New Document", "open a blank definition", "new", ["new", "add", "script", "hops", "vlist", "saveas"], "FileNew"),
    "D8-GH-CENSUS-0053": ("Open Document", "open a saved definition", "open", ["new"], "FileOpen"),
    "D8-GH-CENSUS-0055": ("Save Document", "save the current definition", "save", ["add", "script", "hops", "vlist", "cluster", "group", "wire", "view-save", "saveas"], "FileSave"),
    "D8-GH-CENSUS-0056": ("Save Document As", "save under a new name or format", "saveas", ["saveas"], "FileSaveAs"),
    "D8-GH-CENSUS-0063": ("Cut", "remove selection to clipboard", "cut", ["cut", "paste", "select"], "EditCut"),
    "D8-GH-CENSUS-0064": ("Delete", "delete selected objects", "delete", ["delete", "select", "undo", "redo"], "EditDelete"),
    "D8-GH-CENSUS-0065": ("Select All", "select every object on the canvas", "select-all", ["select-all", "select"], "EditSelectAll"),
    "D8-GH-CENSUS-0066": ("Zoom Extents", "fit all objects in the window", "zoom-extents", ["zoom-extents"], "ViewZoomExtents"),
    "D8-GH-CENSUS-0067": ("Zoom Selected", "fit the selection in the window", "zoom-selected", ["zoom-selected"], "ViewZoomSelected"),
    "D8-GH-CENSUS-0068": ("Zoom Region", "zoom to a dragged rectangle", "zoom-region", ["zoom-region"], "ViewZoomRegion"),
    "D8-GH-CENSUS-0069": ("Named Views", "save and recall canvas views", "view-save", ["view-save", "view-recall", "view-delete"], "ViewNamedViews"),
    "D8-GH-CENSUS-0079": ("Recompute", "force the whole solution to expire and recompute", "recompute", ["recompute"], "SolutionRecompute"),
    "D8-GH-CENSUS-0085": ("Wire Add", "shift-drag to attach extra wires", "wire", ["wire"], "WireAdd"),
    "D8-GH-CENSUS-0086": ("Wire Remove", "control-drag to detach a wire", "unwire", ["unwire", "wire"], "WireRemove"),
    "D8-GH-CENSUS-0087": ("Ungroup", "dissolve a group", "ungroup", ["group", "ungroup"], "Ungroup"),
    "D8-GH-CENSUS-0112": ("Value List Edit Items", "edit names and values", "vlist-edit", ["vlist", "vlist-item", "vlist-edit"], "ValueListEditItems"),
    "D8-GH-CENSUS-0113": ("Explode Cluster", "unpack cluster contents back to the canvas", "explode", ["cluster", "explode"], "ExplodeCluster"),
    "D8-GH-CENSUS-0125": ("Hops Input Definition", "define Hops function inputs", "hops-input", ["hops", "hops-input"], "HopsInput"),
    "D8-GH-CENSUS-0126": ("Hops Output Definition", "define Hops function outputs", "hops-output", ["hops", "hops-output"], "HopsOutput"),
    "D8-GH-CENSUS-0127": ("Script Add Input", "add an input parameter to a script component", "script-input", ["script", "script-input"], "ScriptAddInput"),
    "D8-GH-CENSUS-0128": ("Script Add Output", "add an output parameter to a script component", "script-output", ["script", "script-output"], "ScriptAddOutput"),
}
OPT_ROWS = {
    "D8-RHINO-CENSUS-0295": ("GetOption", "class that prompts for options", ["toggle", "integer", "number", "colour", "choice", "set", "pick", "reset", "undo", "redo"], "GetOption"),
    "D8-RHINO-CENSUS-0297": ("OptionToggle", "toggle option", ["toggle", "set", "pick"], "OptionToggle"),
    "D8-RHINO-CENSUS-0298": ("OptionDouble", "numeric option", ["number", "set", "pick"], "OptionDouble"),
    "D8-RHINO-CENSUS-0299": ("OptionInteger", "integer option", ["integer", "set", "pick"], "OptionInteger"),
    "D8-RHINO-CENSUS-0300": ("OptionColor", "colour option", ["colour", "set", "pick"], "OptionColor"),
    "D8-RHINO-CENSUS-0196": ("MeshingParameters", "parameters controlling mesh generation", ["preset", "set", "pick", "reset"], "MeshingParameters"),
    "D8-RHINO-CENSUS-0208": ("SubDDisplayParameters", "display settings for SubD", ["preset", "set", "pick", "reset"], "SubDDisplayParameters"),
    "D8-RHINO-CENSUS-0163": ("Rhino.ApplicationSettings", "namespace for application settings", ["preset", "set", "pick", "reset"], "ApplicationSettings"),
    "D8-RHINO-CENSUS-0320": ("File3dmWriteOptions", "options for writing 3dm", ["preset", "set", "pick", "reset"], "File3dmWriteOptions"),
    "D8-RHINO-CENSUS-0321": ("FileReadOptions", "options for reading files", ["preset", "set", "pick", "reset"], "FileReadOptions"),
    "D8-RHINO-CENSUS-0322": ("FileWriteOptions", "options for writing files", ["preset", "set", "pick", "reset"], "FileWriteOptions"),
}
EFFECT_TEXT = {
    "D8-GH-CENSUS-0052": "new empties the document: no objects, wires, groups, saved views, selection or clipboard, name untitled, format text, solution counter 0 and no undo history, and objects are created with a unique name of a lower-case letter and up to 15 lower-case letters, digits or underscores and two decimal coordinates (sign, digits, point with digits, exponent; at most 24 characters; absolute value at most 1e9)",
    "D8-GH-CENSUS-0053": "a saved document text is read back to the same document (objects of every kind with their parameters, items and members, wires, groups, named views, view, solution counter, name and format), replacing the previous content, selection, clipboard and undo history, and a text with any bad line (unknown line kind, wrong field count, invalid name, kind, number, format or counter, parameter or item or member line before any object, repeated object name, an object line whose name is already a member name, a wire line without two valid names; a wire line is not checked against the objects, because the document may keep a wire whose end was removed by a cluster or explode command) is refused as a whole with the count of its bad lines and leaves the document unchanged",
    "D8-GH-CENSUS-0055": "the document is written as lines in a fixed order (doc, view, named views in name order, each object with its parameter, item and member lines, then the wires) with numbers in the %.10g form, and the written text reads back to the same text",
    "D8-GH-CENSUS-0056": "saveas takes a valid name and one of the formats text or compact, sets both, refuses any other name or format with a message and changes nothing, and is not part of the undo history",
    "D8-GH-CENSUS-0063": "cut moves the selected objects to the clipboard in document order, removes every wire that touches them and clears the selection, paste puts the clipboard objects back at the end of the document with their positions, no group and a zero run mark and selects them, and both are refused with a message when nothing is selected, the clipboard is empty or a pasted name is in use",
    "D8-GH-CENSUS-0064": "delete removes the selected objects and every wire that touches them, clears the selection and leaves the clipboard alone, and is refused with a message when nothing is selected",
    "D8-GH-CENSUS-0065": "select-all selects every object in document order (an empty selection on an empty document), and select replaces the selection by the listed existing names, once each in first-mention order, and refuses an unknown name with a message and keeps the old selection",
    "D8-GH-CENSUS-0066": "zoom-extents centres the view on the middle of the bounding box of all objects with scale = the smaller of 800/(1.2 w) and 600/(1.2 h) over the box sides that are above zero (scale 1 when the box is a point), and is refused on an empty document",
    "D8-GH-CENSUS-0067": "zoom-selected fits the view to the selected objects with the same closed form as zoom-extents, and is refused with a message when nothing is selected",
    "D8-GH-CENSUS-0068": "zoom-region centres the view on the middle of two corners with scale = the smaller of 800/dx and 600/dy for the absolute differences dx and dy of the corners, in either corner order, and refuses a region with a zero side, a wrong count of words or a number outside the number form",
    "D8-GH-CENSUS-0069": "view-save keeps the current view under a valid name (replacing a view of that name, at most 8 names), view-recall sets the view to it, view-delete forgets it, unknown names and a ninth name are refused with a message, and saving and deleting (not recalling) are undoable",
    "D8-GH-CENSUS-0079": "recompute adds 1 to the solution counter and gives every object that counter as its run mark, objects created later start at run mark 0, and it takes no argument",
    "D8-GH-CENSUS-0085": "wire joins two different existing objects in the order given, any number of wires may end at one object, both directions between two objects are separate wires, and a repeated wire, a wire from an object to itself and an unknown object are refused with a message",
    "D8-GH-CENSUS-0086": "unwire removes exactly the named wire (a to b is not b to a), keeps the order of the others, and refuses a wire that does not exist with a message",
    "D8-GH-CENSUS-0087": "group gives every listed object the group name (each object is in at most one group, the names are checked before anything changes), ungroup clears the group name of its members and keeps the objects, and unknown or repeated or reused names are refused with a message",
    "D8-GH-CENSUS-0112": "vlist-item appends an item (unique label, number value written in the %.10g form, at most 12 items) and vlist-edit replaces the label and value of the item at a whole-number position (a label may stay the same, not take another item's label), refusing a bad position, label, value or object kind with a message",
    "D8-GH-CENSUS-0113": "cluster replaces the listed plain nodes by one cluster object at the place of the first of them in the document, positioned at the mean of their coordinates and remembering them in the order listed, explode puts them back at their own positions in that order in place of the cluster and selects them, and non-nodes, grouped, repeated, unknown or name-clashing members and non-clusters are refused with a message",
}


def param_text(kind, side):
    return ("%s-%s adds a parameter (valid name unique over both sides of the component, a type of generic, number, integer, text, point, curve or boolean, "
            "default generic%s; at most 8 on each side) to a %s component, in order, and refuses an unknown component, another component kind, a bad name, a repeated name, an unknown type%s, "
            "a ninth parameter on the side or a wrong number of words with a message" % (kind, "input" if side == "in" else "output",
                                                                                         ", and an access of item, list or tree, default item" if kind == "hops" else "",
                                                                                         kind, " or access" if kind == "hops" else ""))


def opt_text(rid):
    if rid == "D8-RHINO-CENSUS-0297":
        return "a switch option is defined with a name and a default of on or off (also true, false, 1, 0 in any letter case), set accepts the same words and stores on or off, pick without a value flips it and with a value sets it, and any other word is refused with a message that starts with the option name"
    if rid == "D8-RHINO-CENSUS-0298":
        return "a decimal option is defined with a name, a default and inclusive limits (number form, limits in order, default inside), set accepts a number inside the limits and stores it in the %.10g form, pick needs a value, and a number outside the limits or a text that is not a number is refused with a message that starts with the option name"
    if rid == "D8-RHINO-CENSUS-0299":
        return "a whole-number option is defined with a name, a default and inclusive limits, set accepts an optional sign and 1 to 9 digits inside the limits and stores the canonical number, pick needs a value, and a larger digit count, a fraction, any other text or a value outside the limits is refused with a message that starts with the option name"
    if rid == "D8-RHINO-CENSUS-0300":
        return "a colour option is defined with a name and a default of six hexadecimal digits with an optional leading #, set accepts the same form and stores # followed by six upper-case digits, pick needs a value, and any other text is refused with a message that starts with the option name"
    if rid == "D8-RHINO-CENSUS-0295":
        return "an option set holds up to 12 options in declaration order with unique names (a capital letter then up to 23 letters and digits, compared without letter case), of the kinds switch, whole number, decimal number, colour and word of a list of 2 to 8 words, set and pick change one value with the rules of its kind, pick records the last option picked, reset puts every default back in one undo step, undo and redo walk the value changes, and a definition or value that breaks the rules is refused with a message and changes nothing"
    pn = {"D8-RHINO-CENSUS-0196": "meshing", "D8-RHINO-CENSUS-0208": "subd", "D8-RHINO-CENSUS-0163": "application", "D8-RHINO-CENSUS-0320": "write3d",
          "D8-RHINO-CENSUS-0321": "read", "D8-RHINO-CENSUS-0322": "write"}[rid]
    names = ", ".join(l.split()[1] for l in PRESETS[pn])
    return "the preset %s fills an empty option set with the options %s, each with its own kind, default and limits (the table in the generator), whose values accept the declared range edges and words and refuse the values just outside them and wrong shapes with a message that starts with the option name, with pick, reset, undo and redo as for any option" % (pn, names)


def doc_clauses(rid, has_undo, has_reject):
    cl = [("c1", "the command words of the row are in the model's command list"),
          ("c2", "the accepted forms give exactly the expected state text (and, for documents, selection and clipboard), numbers in the %.10g form, from the independent oracle")]
    if has_reject:
        cl.append(("c3", "every refused form gets the stated message and leaves the whole state unchanged (for load texts: the count of bad lines and an unchanged state)"))
    cl.append(("c4", "the saved text of every scripted state reloads to the same text and the reloaded model has no undo or redo history"))
    if has_undo:
        cl.append(("c5", "undo and redo walk the changes of the row's commands, a new change clears redo, and the selection keeps only objects that still exist"))
    return cl


REMAINDER = ("the reference application's own definition of this feature, equality of its results with the reference application's for the same input, its dialogs and hotkeys, "
             "its exact wording of messages, and its own limits on name length, parameter count and view count")


def build_rows():
    rows = []
    for rid in sorted(set(c["row"] for c in CASES) | set(l["row"] for l in LOADS)):
        assert rid not in WITHDRAWN
        gh = rid.startswith("D8-GH")
        if gh:
            name, what, cmd, cmds, tname = DOC_COMMANDS[rid]
        else:
            name, what, cmds, tname = OPT_ROWS[rid]
            cmd = ""
        cases = [c for c in CASES if c["row"] == rid]
        tags = set(c["tag"] for c in cases)
        loads = [l for l in LOADS if l["row"] == rid]
        if gh:
            kind = {"D8-GH-CENSUS-0125": ("hops", "in"), "D8-GH-CENSUS-0126": ("hops", "out"), "D8-GH-CENSUS-0127": ("script", "in"), "D8-GH-CENSUS-0128": ("script", "out")}.get(rid)
            eff = param_text(*kind) if kind else EFFECT_TEXT[rid]
            lead = "Dino 8 provides %s (%s) as the canvas document command %s of its document model: " % (name, "canvas command", cmd)
        else:
            eff = opt_text(rid)
            lead = "Dino 8 provides the %s item (%s) as a typed option object of its option model: " % (name, what)
        stmt = lead + eff + "; the text grammar, messages and limits are this model's own choice, pinned by the tests, and no statement about any other program."
        clauses = doc_clauses(rid, "undo" in tags, "reject" in tags or bool(loads))
        rows.append({"id": rid, "program": "grasshopper" if gh else "rhino", "name": name, "what": what, "tname": tname, "cmds": cmds, "mode": 0 if gh else 1,
                     "statement": stmt, "clauses": clauses, "split_id": "D8-%s-SPLITB-%d" % ("GH" if gh else "RHINO", 3710 + SPLIT_BASE.index(rid)), "has_load": bool(loads),
                     "has_undo": "undo" in tags, "has_reject": "reject" in tags, "ncases": len(cases), "nloads": len(loads)})
    return rows


def cstr(s):
    out = ['"']
    for ch in s:
        if ch == "\\":
            out.append("\\\\")
        elif ch == '"':
            out.append('\\"')
        elif ch == "\n":
            out.append("\\n")
        elif ch == "\r":
            out.append("\\r")
        elif ch == "\t":
            out.append("\\t")
        else:
            out.append(ch)
    out.append('"')
    return "".join(out)


def emit_data():
    L = ["// GENERATED by tools/xo/family_harness/gen_censuseightythree.py - do not edit; regenerate with the script.",
         "// Case tables of the census83 family: scripted command lines and the results and document text the Python oracle (PDoc, POptions) gives for them.",
         "#pragma once", "", '#include "../fam_censuseightythree_types.h"', "", "namespace %s {" % NS, "", "inline const std::vector<Case> k_cases = {"]
    for c in CASES:
        L.append("    {%s, %s, %d, {%s}," % (cstr(c["row"]), cstr(c["tag"]), c["mode"], ", ".join(cstr(x) for x in c["lines"])))
        L.append("     {%s}," % ", ".join(cstr(x) for x in c["results"]))
        L.append("     %s}," % cstr(c["dump"]))
    L += ["};", "", "inline const std::vector<LoadCase> k_loads = {"]
    for l in LOADS:
        L.append("    {%s, %d, {%s}, %s, %d, {%s}, {%s}, %s}," % (cstr(l["row"]), l["mode"], ", ".join(cstr(x) for x in l["setup"]), cstr(l["text"]), l["bad"],
                                                         ", ".join(cstr(x) for x in l["after"]), ", ".join(cstr(x) for x in l["after_results"]), cstr(l["dump"])))
    L += ["};", "", "}  // namespace %s" % NS, ""]
    return "\n".join(L)


def emit_tests(rows):
    L = ["// GENERATED by tools/xo/family_harness/gen_censuseightythree.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_censuseightythree_data.h through fam_censuseightythree_support.h.",
         '#include "data/fam_censuseightythree_data.h"', '#include "fam_censuseightythree_support.h"', '#include "test_registry.h"', ""]
    for r in rows:
        R = cstr(r["id"])
        cmds = "{" + ", ".join(cstr(x) for x in r["cmds"]) + "}"
        L.append("D8_EXTRA_TEST(FamCensusEightyThree%s) {" % r["tname"])
        L.append("  // clause: %s c1" % r["id"])
        L.append("  fam_censuseightythree::CheckCommands(%s, %d, %s);" % (R, r["mode"], cmds))
        L.append("  // clause: %s c2" % r["id"])
        L.append('  fam_censuseightythree::CheckCases(%s, "effect", fam_censuseightythree::k_cases);' % R)
        if r["has_reject"] or r["has_load"]:
            L.append("  // clause: %s c3" % r["id"])
        if r["has_reject"]:
            L.append('  fam_censuseightythree::CheckCases(%s, "reject", fam_censuseightythree::k_cases);' % R)
        if r["has_load"]:
            L.append("  fam_censuseightythree::CheckLoads(%s, fam_censuseightythree::k_loads);" % R)
        L.append("  // clause: %s c4" % r["id"])
        L.append("  fam_censuseightythree::CheckRoundTrip(%s, fam_censuseightythree::k_cases);" % R)
        if r["has_undo"]:
            L.append("  // clause: %s c5" % r["id"])
            L.append('  fam_censuseightythree::CheckCases(%s, "undo", fam_censuseightythree::k_cases);' % R)
        L += ["}", ""]
    return "\n".join(L)


def emit_rows(rows):
    out = []
    for r in rows:
        corpus = ("fam_censuseightythree_tests.cpp with data/fam_censuseightythree_data.h (gen_censuseightythree.py): %d scripted command-line cases (accepted forms with the expected document or option text, "
                  "refused forms with the expected messages and unchanged state, undo and redo scripts)%s, each also saved and reloaded" % (r["ncases"], ", %d load texts with their bad-line counts" % r["nloads"] if r["nloads"] else ""))
        tol = {"class": "TOLERANCE", "threshold": "result words, messages, saved and dumped texts, counts equal exactly; numbers are compared as the %.10g text of the oracle's value"}
        notes = ("P2 census83 2026-12-31: test extra::FamCensusEightyThree%s in dino8-kernel/tests/extra/fam_censuseightythree_tests.cpp, tables from tools/xo/family_harness/gen_censuseightythree.py "
                 "(an independent Python model written from the convention text: dictionaries and regular expressions, its own view-fit arithmetic); the claim is the typed model of canvas_doc_censuseightythree.h only, "
                 "equality with the reference application is the open remainder row %s." % (r["tname"], r["split_id"]))
        out.append({"id": r["id"], "base_name": r["name"], "base_what": r["what"], "split_id": r["split_id"], "test": "extra::FamCensusEightyThree" + r["tname"], "program": r["program"],
                    "op": "the typed model of canvas_doc_censuseightythree.h", "statement": r["statement"], "corpus": corpus, "tolerance": tol,
                    "clauses": [{"id": c, "text": t} for c, t in r["clauses"]], "rest": REMAINDER, "notes": notes})
    return json.dumps(out, indent=1, ensure_ascii=False) + "\n"


def selfcheck():
    """hand-derived values the oracle must reproduce (not produced by the model code above)"""
    d = PDoc()
    for l in ["add a 0 0", "add b 100 50", "zoom-extents"]:
        d.exec(l)
    assert d.view == (50.0, 25.0, 800 / 120.0), d.view            # width limits: 800/120 = 6.666..., height would allow 600/60 = 10
    d.exec("zoom-region 0 0 400 600")
    assert d.view == (200.0, 300.0, 1.0), d.view                   # min(800/400, 600/600) = 1
    d.exec("cluster k a b")
    assert d.get("k")["x"] == 50.0 and d.get("k")["y"] == 25.0
    assert ntext(0.1 + 0.2) == "0.3" and ntext(-0.0) == "0" and ntext(1e9) == "1000000000" and ntext(1e-5) == "1e-05"
    assert whole_ok("-000000007") == -7 and whole_ok("1234567890") is None
    assert num_ok("1e9") == 1e9 and num_ok("1000000001") is None and num_ok(".5") is None and num_ok("5.") is None


def main():
    selfcheck()
    build()
    rows = build_rows()
    outputs = {
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censuseightythree_data.h"): emit_data(),
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censuseightythree_tests.cpp"): emit_tests(rows),
        os.path.join(ROOT, "tools", "xo", "family_harness", "censuseightythree_rows.json"): emit_rows(rows),
    }
    check = "--check" in sys.argv
    bad = False
    for path, text in outputs.items():
        if check:
            if not os.path.exists(path) or open(path, encoding="utf-8").read() != text:
                print("DIFFERS: " + path)
                bad = True
        else:
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, "w", encoding="utf-8", newline="\n") as f:
                f.write(text)
    if check:
        sys.exit(1 if bad else 0)
    print("rows %d, cases %d, loads %d" % (len(rows), len(CASES), len(LOADS)))


if __name__ == "__main__":
    main()
