#!/usr/bin/env python3
"""Oracle generator of the census86 family: plot, layout and viewport models (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censuseightysix_data.h, dino8-kernel/tests/extra/fam_censuseightysix_tests.cpp and
tools/xo/family_harness/censuseightysix_rows.json. `--check` fails when a committed output differs.

Oracle: three small Python models written from the spec tables below (the names, kinds, ranges, word lists, name rule and scale grammar are
Dino 8's own definitions taken from the meaning of each row text, not values of any other program): regular-expression grammars for whole and
decimal numbers, the ten significant digit canonical real text, a name rule, case-blind uniqueness, a snapshot journal for undo and redo, and
the closed forms sheet = centre + (model - viewed) * scale and opacity = 1 - transparency / 100. Expected values are recorded as scenario steps;
nothing reads a C++ table.
"""
import copy
import json
import math
import os
import random
import re
import subprocess
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
BASE_REF = "origin/claude/pdf-audit-i2bvwm"
SPLIT0 = 0  # set below from the free block

# ------------------------------------------------------------------------------------------------------------------ spec tables
# (property, kind, default, params): kind i whole (lo, hi), t text (max_len), c words
LINEWEIGHTS = ["-3", "-2", "-1", "0", "5", "9", "13", "15", "18", "20", "25", "30", "35", "40", "50", "53", "60", "70", "80", "90", "100", "106", "120", "140", "158", "200", "211"]
PROPS = {
    "color": ("i", "7", (1, 255)),
    "linetype": ("t", "Continuous", (64,)),
    "lineweight": ("c", "-3", LINEWEIGHTS),
    "transparency": ("i", "0", (0, 90)),
}
PROP_ORDER = ["color", "linetype", "lineweight", "transparency"]
FORBIDDEN = '<>/\\":;?*|,=`'


def lc(s):
    return "".join(chr(ord(c) + 32) if "A" <= c <= "Z" else c for c in s)


def strip_blanks(s):
    return s.strip(" \t")


def g10(v):
    if v == 0:
        return "0"
    return "%.10g" % v


def bkey(s):
    return s.encode("utf-8")


def canon_whole(t, lo, hi):
    t = strip_blanks(t)
    if not re.fullmatch(r"[+-]?[0-9]+", t):
        return None
    v = int(t)
    return str(v) if lo <= v <= hi else None


def canon_real(t, lo, hi, excl):
    t = strip_blanks(t)
    if not re.fullmatch(r"[+-]?([0-9]+\.?[0-9]*|\.[0-9]+)([eE][+-]?[0-9]+)?", t):
        return None
    v = float(t)
    if math.isinf(v) or math.isnan(v):
        return None
    if v < lo or (excl and v == lo) or v > hi:
        return None
    return g10(v)


def canon_text(t, mx, empty):
    t = strip_blanks(t)
    if any(ord(c) < 0x20 or ord(c) == 0x7F for c in t):
        return None
    if not t and not empty:
        return None
    if len(t.encode("utf-8")) > mx:
        return None
    return t


def canon_prop(prop, text):
    kind, _, par = PROPS[prop]
    if kind == "i":
        return canon_whole(text, par[0], par[1])
    if kind == "t":
        return canon_text(text, par[0], False)
    w = lc(strip_blanks(text))
    return w if w in par else None


def err_whole(t, key):
    """the message of a refused whole number text (range failure or not a number)"""
    return key + (": outside the allowed range" if re.fullmatch(r"[+-]?[0-9]+", strip_blanks(t)) else ": expected a whole number")


def err_real(t, key):
    t = strip_blanks(t)
    if not re.fullmatch(r"[+-]?([0-9]+\.?[0-9]*|\.[0-9]+)([eE][+-]?[0-9]+)?", t):
        return key + ": expected a decimal number"
    if math.isinf(float(t)):
        return key + ": expected a finite number"
    return key + ": outside the allowed range"


def err_text(t, mx, key):
    t = strip_blanks(t)
    if any(ord(c) < 0x20 or ord(c) == 0x7F for c in t):
        return key + ": control characters are not allowed"
    if not t:
        return key + ": must not be empty"
    return key + ": too long"


def err_prop(prop, text):
    key = "layer." + prop
    kind, _, par = PROPS[prop]
    if kind == "i":
        return err_whole(text, key)
    if kind == "t":
        return err_text(text, par[0], key)
    return key + ": not one of the declared words"


NAME_MSG = {"empty": "the name must not be empty", "long": "the name is longer than 255 bytes", "control": "the name must not hold control characters", "forbidden": "the name must not hold any of"}


def canon_name(raw):
    """(canonical, None) or (None, reason)"""
    t = strip_blanks(raw)
    if not t:
        return None, "empty"
    if len(t.encode("utf-8")) > 255:
        return None, "long"
    for c in t:
        if ord(c) < 0x20 or ord(c) == 0x7F:
            return None, "control"
        if c in FORBIDDEN:
            return None, "forbidden"
    return t, None


# ------------------------------------------------------------------------------------------------------------------ model 1: layer overrides
class VL:
    def __init__(self):
        self.reset()

    def reset(self):
        self.st = {"layers": {"0": {p: PROPS[p][1] for p in PROP_ORDER}}, "vps": set(), "ov": {}}
        self.undo, self.redo = [], []

    def commit(self, n):
        if n == self.st:
            return
        self.undo.append(self.st)
        self.redo = []
        self.st = n

    def find_layer(self, name):
        for k in self.st["layers"]:
            if lc(k) == lc(name):
                return k
        return None

    @staticmethod
    def vpid(text):
        c = canon_whole(text, 0, 9999)
        return None if c is None else int(c)

    def locate(self, vp, layer, prop):
        if prop not in PROPS:
            return "layer." + prop + ": no such property", None
        tag = "layer." + prop
        v = self.vpid(vp)
        if v is None:
            return tag + ": bad viewport number", None
        if v != 0 and v not in self.st["vps"]:
            return tag + ": viewport %d does not exist" % v, None
        ln = self.find_layer(strip_blanks(layer))
        if ln is None:
            return tag + ": layer " + strip_blanks(layer) + " does not exist", None
        return None, (v, ln)

    def add_layer(self, name):
        c, why = canon_name(name)
        if c is None:
            return ("ERR", "layer: " + NAME_MSG[why])
        if self.find_layer(c) is not None:
            return ("ERR", "layer: the name " + c + " is already used")
        n = copy.deepcopy(self.st)
        n["layers"][c] = {p: PROPS[p][1] for p in PROP_ORDER}
        self.commit(n)
        return ("OK", None)

    def add_vp(self, text):
        c = canon_whole(text, 1, 9999)
        if c is None:
            return ("ERR", err_whole(text, "viewport"))
        v = int(c)
        if v in self.st["vps"]:
            return ("ERR", "viewport: number %d is already used" % v)
        n = copy.deepcopy(self.st)
        n["vps"].add(v)
        self.commit(n)
        return ("OK", None)

    def rm_vp(self, text):
        c = canon_whole(text, 1, 9999)
        if c is None:
            return ("ERR", err_whole(text, "viewport"))
        v = int(c)
        if v not in self.st["vps"]:
            return ("ERR", "viewport: number %d does not exist" % v)
        n = copy.deepcopy(self.st)
        n["vps"].discard(v)
        n["ov"] = {k: x for k, x in n["ov"].items() if k[0] != v}
        self.commit(n)
        return ("OK", None)

    def set(self, vp, layer, prop, text):
        err, loc = self.locate(vp, layer, prop)
        if err:
            return ("ERR", err)
        c = canon_prop(prop, text)
        if c is None:
            return ("ERR", err_prop(prop, text))
        n = copy.deepcopy(self.st)
        v, ln = loc
        if v == 0:
            n["layers"][ln][prop] = c
        else:
            n["ov"].setdefault((v, ln), {})[prop] = c
        self.commit(n)
        return ("OK", None)

    def clear(self, vp, layer, prop):
        err, loc = self.locate(vp, layer, prop)
        if err:
            return ("ERR", err)
        v, ln = loc
        if v == 0:
            return ("ERR", "layer." + prop + ": the layer's own value cannot be cleared")
        if prop not in self.st["ov"].get((v, ln), {}):
            return ("ERR", "layer." + prop + ": there is no override to clear")
        n = copy.deepcopy(self.st)
        del n["ov"][(v, ln)][prop]
        if not n["ov"][(v, ln)]:
            del n["ov"][(v, ln)]
        self.commit(n)
        return ("OK", None)

    def get(self, vp, layer, prop):
        err, loc = self.locate(vp, layer, prop)
        if err:
            return ("ERR", err)
        v, ln = loc
        if v != 0 and prop in self.st["ov"].get((v, ln), {}):
            return ("OK", self.st["ov"][(v, ln)][prop])
        return ("OK", self.st["layers"][ln][prop])

    def has(self, vp, layer, prop):
        err, loc = self.locate(vp, layer, prop)
        if err:
            return ("ERR", err)
        v, ln = loc
        return ("OK", "true" if v != 0 and prop in self.st["ov"].get((v, ln), {}) else "false")

    def opacity(self, vp, layer):
        r = self.get(vp, layer, "transparency")
        if r[0] == "ERR":
            return r
        return ("OK", g10(1.0 - float(r[1]) / 100.0))

    def layers(self):
        return ("OK", ",".join(sorted(self.st["layers"], key=bkey)))

    def vps(self):
        return ("OK", ",".join(str(v) for v in sorted(self.st["vps"])))

    def save(self):
        out = ""
        for name in sorted(self.st["layers"], key=bkey):
            out += "L\t" + name + "".join("\t" + self.st["layers"][name][p] for p in PROP_ORDER) + "\n"
        for v in sorted(self.st["vps"]):
            out += "V\t%d\n" % v
        for k in sorted(self.st["ov"], key=lambda k: (k[0], bkey(k[1]))):
            for p in sorted(self.st["ov"][k], key=bkey):
                out += "O\t%d\t%s\t%s\t%s\n" % (k[0], k[1], p, self.st["ov"][k][p])
        return ("OK", out)

    def load(self, text):
        self.reset()
        bad = 0
        listed = set()
        for line in split_lines(text):
            f = line.split("\t")
            ok = False
            if f[0] == "L" and len(f) == 2 + len(PROP_ORDER):
                c, _ = canon_name(f[1])
                ok = c is not None and c == f[1] and lc(c) not in listed
                vals = {}
                for i, p in enumerate(PROP_ORDER):
                    if not ok:
                        break
                    cv = canon_prop(p, f[2 + i])
                    ok = cv is not None and cv == f[2 + i]
                    vals[p] = cv
                if ok:
                    self.st["layers"][c] = vals
                    listed.add(lc(c))
            elif f[0] == "V" and len(f) == 2:
                c = canon_whole(f[1], 1, 9999)
                v = None if c is None else int(c)
                ok = v is not None and str(v) == f[1] and v not in self.st["vps"]
                if ok:
                    self.st["vps"].add(v)
            elif f[0] == "O" and len(f) == 5:
                c = canon_whole(f[1], 1, 9999)
                v = None if c is None else int(c)
                ln = self.find_layer(f[2])
                ok = f[3] in PROPS and v is not None and v in self.st["vps"] and ln == f[2]
                if ok:
                    cv = canon_prop(f[3], f[4])
                    ok = cv is not None and cv == f[4]
                    if ok:
                        self.st["ov"].setdefault((v, ln), {})[f[3]] = cv
            if not ok:
                bad += 1
        self.undo, self.redo = [], []
        return ("OK", str(bad))

    def reload(self):
        return self.load(self.save()[1])

    def do_undo(self):
        if not self.undo:
            return ("NO", None)
        self.redo.append(self.st)
        self.st = self.undo.pop()
        return ("OK", None)

    def do_redo(self):
        if not self.redo:
            return ("NO", None)
        self.undo.append(self.st)
        self.st = self.redo.pop()
        return ("OK", None)

    def depth(self):
        return ("OK", "%d,%d" % (len(self.undo), len(self.redo)))


def split_lines(text):
    out = []
    pos = 0
    while pos < len(text):
        nl = text.find("\n", pos)
        if nl < 0:
            nl = len(text)
        ln = text[pos:nl]
        if ln.endswith("\r"):
            ln = ln[:-1]
        out.append(ln)
        pos = nl + 1
    return out


# ------------------------------------------------------------------------------------------------------------------ model 2: layouts
class LY:
    def __init__(self):
        self.reset()

    def reset(self):
        self.st = (["Model"], 0)
        self.undo, self.redo = [], []

    def commit(self, n):
        if n == self.st:
            return
        self.undo.append(self.st)
        self.redo = []
        self.st = n

    def index(self, name):
        k = lc(strip_blanks(name))
        for i, n in enumerate(self.st[0]):
            if lc(n) == k:
                return i
        return -1

    def name_free(self, name, own):
        """(canonical, None) or (None, message)"""
        c, why = canon_name(name)
        if c is None:
            return None, "layout: " + NAME_MSG[why]
        if lc(c) == "model":
            return None, "layout: the name Model is kept for the first layout"
        for n in self.st[0]:
            if lc(n) == lc(c) and n != own:
                return None, "layout: the name " + c + " is already used"
        return c, None

    def add(self, name):
        c, err = self.name_free(name, "")
        if c is None:
            return ("ERR", err)
        self.commit((self.st[0] + [c], self.st[1]))
        return ("OK", None)

    def rename(self, name, to):
        at = self.index(name)
        if at < 0:
            return ("ERR", "layout: " + strip_blanks(name) + " does not exist")
        if at == 0:
            return ("ERR", "layout: Model cannot be renamed")
        c, err = self.name_free(to, self.st[0][at])
        if c is None:
            return ("ERR", err)
        names = list(self.st[0])
        names[at] = c
        self.commit((names, self.st[1]))
        return ("OK", None)

    def remove(self, name):
        at = self.index(name)
        if at < 0:
            return ("ERR", "layout: " + strip_blanks(name) + " does not exist")
        if at == 0:
            return ("ERR", "layout: Model cannot be removed")
        names = list(self.st[0])
        del names[at]
        cur = self.st[1]
        if cur == at:
            cur = 0
        elif cur > at:
            cur -= 1
        self.commit((names, cur))
        return ("OK", None)

    def move(self, name, pos):
        at = self.index(name)
        if at < 0:
            return ("ERR", "layout: " + strip_blanks(name) + " does not exist")
        if at == 0:
            return ("ERR", "layout: Model cannot be moved")
        n = len(self.st[0])
        p = canon_whole(pos, 1, n - 1)
        if p is None:
            return ("ERR", err_whole(pos, "layout.position"))
        names = list(self.st[0])
        curname = names[self.st[1]]
        moved = names.pop(at)
        names.insert(int(p), moved)
        self.commit((names, names.index(curname)))
        return ("OK", None)

    def current(self, name):
        if name == "":
            return ("OK", self.st[0][self.st[1]])
        at = self.index(name)
        if at < 0:
            return ("ERR", "layout.current_tab: " + strip_blanks(name) + " does not exist")
        self.commit((self.st[0], at))
        return ("OK", None)

    def names(self):
        return ("OK", ",".join(self.st[0]))

    def count(self):
        return ("OK", str(len(self.st[0])))

    def save(self):
        return ("OK", "".join("layout=%s\n" % n for n in self.st[0]) + "current=%s\n" % self.st[0][self.st[1]])

    def load(self, text):
        self.reset()
        bad = 0
        seen_model = False
        for raw in split_lines(text):
            line = strip_blanks(raw)
            if not line or line[0] == "#":
                continue
            eq = line.find("=")
            key = "" if eq < 0 else strip_blanks(line[:eq])
            val = "" if eq < 0 else line[eq + 1:]
            ok = False
            if key == "layout":
                if not seen_model and lc(strip_blanks(val)) == "model":
                    seen_model = True
                    ok = True
                elif seen_model:
                    ok = self.add(val)[0] == "OK"
            elif key == "current":
                ok = self.current(val)[0] == "OK" and val != ""
                if val == "":
                    ok = False
            if not ok:
                bad += 1
        self.undo, self.redo = [], []
        return ("OK", str(bad))

    def reload(self):
        return self.load(self.save()[1])

    def do_undo(self):
        if not self.undo:
            return ("NO", None)
        self.redo.append(self.st)
        self.st = self.undo.pop()
        return ("OK", None)

    def do_redo(self):
        if not self.redo:
            return ("NO", None)
        self.undo.append(self.st)
        self.st = self.redo.pop()
        return ("OK", None)

    def depth(self):
        return ("OK", "%d,%d" % (len(self.undo), len(self.redo)))


# ------------------------------------------------------------------------------------------------------------------ model 3: viewports on the sheet
def canon_scale(raw):
    """(canonical, factor) or None"""
    t = strip_blanks(raw)
    if ":" in t:
        a_txt, b_txt = t.split(":", 1)
        a, b = canon_real(a_txt, 0, 1000000, True), canon_real(b_txt, 0, 1000000, True)
    else:
        a, b = canon_real(t, 0, 1000000, True), "1"
    if a is None or b is None:
        return None
    return a + ":" + b, float(a) / float(b)


def err_scale(raw):
    t = strip_blanks(raw)
    if ":" not in t:
        return err_real(t, "viewport.scale")
    a_txt, b_txt = t.split(":", 1)
    if canon_real(a_txt, 0, 1000000, True) is None:
        return err_real(a_txt, "viewport.scale")
    return err_real(b_txt, "viewport.scale")


class PV:
    def __init__(self):
        self.reset()

    def reset(self):
        self.st = ([], 0)  # items (dict), next id
        self.undo, self.redo = [], []

    def commit(self, n):
        if n == self.st:
            return
        self.undo.append(self.st)
        self.redo = []
        self.st = n

    def idx(self, text):
        """(index, None) or (-1, message)"""
        c = canon_whole(text, 1, 1000000)
        if c is None:
            return -1, err_whole(text, "viewport")
        for i, it in enumerate(self.st[0]):
            if it["id"] == int(c):
                return i, None
        return -1, "viewport: number %s does not exist" % c

    def add(self, cx, cy, w, h):
        a = canon_real(cx, -1000000, 1000000, False)
        b = canon_real(cy, -1000000, 1000000, False)
        c = canon_real(w, 0, 1000000, True)
        d = canon_real(h, 0, 1000000, True)
        for val, t, key in ((a, cx, "viewport.center"), (b, cy, "viewport.center"), (c, w, "viewport.size"), (d, h, "viewport.size")):
            if val is None:
                return ("ERR", err_real(t, key))
        nid = self.st[1] + 1
        it = {"id": nid, "cx": a, "cy": b, "w": c, "h": d, "scale": "1:1", "mx": "0", "my": "0", "locked": False}
        self.commit((self.st[0] + [it], nid))
        return ("OK", str(nid))

    def remove(self, t):
        i, e = self.idx(t)
        if i < 0:
            return ("ERR", e)
        items = list(self.st[0])
        del items[i]
        self.commit((items, self.st[1]))
        return ("OK", None)

    def set_scale(self, t, text):
        i, e = self.idx(t)
        if i < 0:
            return ("ERR", e)
        if self.st[0][i]["locked"]:
            return ("ERR", "viewport.scale: the viewport is locked")
        cs = canon_scale(text)
        if cs is None:
            return ("ERR", err_scale(text))
        items = copy.deepcopy(self.st[0])
        items[i]["scale"] = cs[0]
        self.commit((items, self.st[1]))
        return ("OK", None)

    def set_view(self, t, x, y):
        i, e = self.idx(t)
        if i < 0:
            return ("ERR", e)
        if self.st[0][i]["locked"]:
            return ("ERR", "viewport.view: the viewport is locked")
        a = canon_real(x, -1000000, 1000000, False)
        b = canon_real(y, -1000000, 1000000, False)
        if a is None:
            return ("ERR", err_real(x, "viewport.view"))
        if b is None:
            return ("ERR", err_real(y, "viewport.view"))
        items = copy.deepcopy(self.st[0])
        items[i]["mx"], items[i]["my"] = a, b
        self.commit((items, self.st[1]))
        return ("OK", None)

    def lock(self, t, flag):
        i, e = self.idx(t)
        if i < 0:
            return ("ERR", e)
        items = copy.deepcopy(self.st[0])
        items[i]["locked"] = flag == "1"
        self.commit((items, self.st[1]))
        return ("OK", None)

    def tosheet(self, t, x, y):
        i, e = self.idx(t)
        if i < 0:
            return ("ERR", e)
        it = self.st[0][i]
        k = canon_scale(it["scale"])[1]
        px = float(it["cx"]) + (float(x) - float(it["mx"])) * k
        py = float(it["cy"]) + (float(y) - float(it["my"])) * k
        return ("OK", g10(px) + "," + g10(py))

    def contains(self, t, x, y):
        i, e = self.idx(t)
        if i < 0:
            return ("ERR", e)
        it = self.st[0][i]
        hw, hh = float(it["w"]) / 2, float(it["h"]) / 2
        cx, cy = float(it["cx"]), float(it["cy"])
        ins = cx - hw <= float(x) <= cx + hw and cy - hh <= float(y) <= cy + hh
        return ("OK", "true" if ins else "false")

    def ids(self):
        return ("OK", ",".join(str(it["id"]) for it in self.st[0]))

    def info(self, t):
        i, e = self.idx(t)
        if i < 0:
            return ("ERR", e)
        it = self.st[0][i]
        return ("OK", ",".join([it["cx"], it["cy"], it["w"], it["h"], it["scale"], it["mx"], it["my"], "1" if it["locked"] else "0"]))

    def save(self):
        out = "next\t%d\n" % self.st[1]
        for it in self.st[0]:
            out += "P\t%d\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n" % (it["id"], it["cx"], it["cy"], it["w"], it["h"], it["scale"], it["mx"], it["my"], "1" if it["locked"] else "0")
        return ("OK", out)

    def load(self, text):
        self.reset()
        bad = 0
        items, nxt = [], 0
        for line in split_lines(text):
            f = line.split("\t")
            ok = False
            if f[0] == "next" and len(f) == 2:
                c = canon_whole(f[1], 0, 1000000)
                ok = c is not None and c == f[1]
                if ok:
                    nxt = int(c)
            elif f[0] == "P" and len(f) == 10:
                idc = canon_whole(f[1], 1, 1000000)
                a = canon_real(f[2], -1000000, 1000000, False)
                b = canon_real(f[3], -1000000, 1000000, False)
                c = canon_real(f[4], 0, 1000000, True)
                d = canon_real(f[5], 0, 1000000, True)
                cs = canon_scale(f[6])
                e = canon_real(f[7], -1000000, 1000000, False)
                g = canon_real(f[8], -1000000, 1000000, False)
                ok = None not in (idc, a, b, c, d, cs, e, g) and f[9] in ("0", "1")
                if ok:
                    ok = all(it["id"] != int(idc) for it in items) and int(idc) <= nxt
                if ok:
                    items.append({"id": int(idc), "cx": a, "cy": b, "w": c, "h": d, "scale": cs[0], "mx": e, "my": g, "locked": f[9] == "1"})
            if not ok:
                bad += 1
        self.st = (items, nxt)
        self.undo, self.redo = [], []
        return ("OK", str(bad))

    def reload(self):
        return self.load(self.save()[1])

    def do_undo(self):
        if not self.undo:
            return ("NO", None)
        self.redo.append(self.st)
        self.st = self.undo.pop()
        return ("OK", None)

    def do_redo(self):
        if not self.redo:
            return ("NO", None)
        self.undo.append(self.st)
        self.st = self.redo.pop()
        return ("OK", None)

    def depth(self):
        return ("OK", "%d,%d" % (len(self.undo), len(self.redo)))


# ------------------------------------------------------------------------------------------------------------------ scenario recorder
DISPATCH = {
    "vl.addlayer": ("vl", "add_layer"), "vl.addvp": ("vl", "add_vp"), "vl.rmvp": ("vl", "rm_vp"), "vl.set": ("vl", "set"), "vl.clear": ("vl", "clear"),
    "vl.get": ("vl", "get"), "vl.has": ("vl", "has"), "vl.opacity": ("vl", "opacity"), "vl.layers": ("vl", "layers"), "vl.vps": ("vl", "vps"),
    "vl.save": ("vl", "save"), "vl.load": ("vl", "load"), "vl.reload": ("vl", "reload"), "vl.undo": ("vl", "do_undo"), "vl.redo": ("vl", "do_redo"), "vl.depth": ("vl", "depth"),
    "ly.add": ("ly", "add"), "ly.rename": ("ly", "rename"), "ly.remove": ("ly", "remove"), "ly.move": ("ly", "move"), "ly.current": ("ly", "current"),
    "ly.names": ("ly", "names"), "ly.count": ("ly", "count"), "ly.save": ("ly", "save"), "ly.load": ("ly", "load"), "ly.reload": ("ly", "reload"),
    "ly.undo": ("ly", "do_undo"), "ly.redo": ("ly", "do_redo"), "ly.depth": ("ly", "depth"),
    "pv.add": ("pv", "add"), "pv.remove": ("pv", "remove"), "pv.scale": ("pv", "set_scale"), "pv.view": ("pv", "set_view"), "pv.lock": ("pv", "lock"),
    "pv.tosheet": ("pv", "tosheet"), "pv.contains": ("pv", "contains"), "pv.ids": ("pv", "ids"), "pv.info": ("pv", "info"), "pv.save": ("pv", "save"),
    "pv.load": ("pv", "load"), "pv.reload": ("pv", "reload"), "pv.undo": ("pv", "do_undo"), "pv.redo": ("pv", "do_redo"), "pv.depth": ("pv", "depth"),
}
NARGS = {"vl.set": 4, "vl.clear": 3, "vl.get": 3, "vl.has": 3, "vl.opacity": 2, "ly.rename": 2, "ly.move": 2, "pv.add": 4, "pv.scale": 2, "pv.view": 3, "pv.lock": 2,
         "pv.tosheet": 3, "pv.contains": 3}


class Scn:
    """records steps; the oracle models of this scenario start fresh like the C++ World"""

    def __init__(self, row, clause, label):
        self.row, self.clause, self.label = row, clause, label
        self.m = {"vl": VL(), "ly": LY(), "pv": PV()}
        self.steps = []

    def do(self, op, *args):
        model, meth = DISPATCH[op]
        r = getattr(self.m[model], meth)(*args)
        if r[0] == "OK":
            want = "OK" if r[1] is None else "OK=" + r[1]
        elif r[0] == "NO":
            want = "NO"
        else:
            want = "ERR=" + r[1]
        a = list(args) + [""] * (5 - len(args))
        self.steps.append((op, a[0], a[1], a[2], a[3], want))
        return r

    def raw(self, op, *args, want):
        a = list(args) + [""] * (5 - len(args))
        self.steps.append((op, a[0], a[1], a[2], a[3], want))


def cq(s):
    out = ['"']
    for b in s.encode("utf-8"):
        ch = chr(b)
        if ch == "\\":
            out.append("\\\\")
        elif ch == '"':
            out.append('\\"')
        elif ch == "\n":
            out.append("\\n")
        elif ch == "\t":
            out.append("\\t")
        elif ch == "\r":
            out.append("\\r")
        elif b < 0x20 or b >= 0x7F:
            out.append("\\%03o" % b)
        else:
            out.append(ch)
    out.append('"')
    return "".join(out)


# ------------------------------------------------------------------------------------------------------------------ the rows
# id, test name, kind, data
ROWS = [
    ("D8-AUTOCAD-CENSUS-1190", "FamCensusEightySixLayerViewportColor", "vlayer", "color"),
    ("D8-AUTOCAD-CENSUS-1191", "FamCensusEightySixLayerViewportLinetype", "vlayer", "linetype"),
    ("D8-AUTOCAD-CENSUS-1192", "FamCensusEightySixLayerViewportLineweight", "vlayer", "lineweight"),
    ("D8-AUTOCAD-CENSUS-1193", "FamCensusEightySixLayerViewportTransparency", "vlayer", "transparency"),
    ("D8-AUTOCAD-CENSUS-0725", "FamCensusEightySixLayoutCollection", "layouts", None),
    ("D8-AUTOCAD-CENSUS-0726", "FamCensusEightySixLayoutName", "layoutname", None),
    ("D8-AUTOCAD-CENSUS-0842", "FamCensusEightySixAddPaperViewport", "pvadd", None),
    ("D8-AUTOCAD-CENSUS-0795", "FamCensusEightySixPaperViewport", "pvobj", None),
    ("D8-AUTOCAD-CENSUS-1291", "FamCensusEightySixViewportScaleSupport", "pvscale", None),
    ("D8-AUTOCAD-CENSUS-1292", "FamCensusEightySixViewportLock", "pvlock", None),
]

# candidate offers per property: (accepted offers, refused offers)
OFFERS = {
    "color": (["1", "255", "7", " 128 ", "+9", "007", "-0" if False else "0255", "2", "254", "+255", "\t7\t"], ["0", "256", "-1", "", "abc", "1.5", "1e2", "0x10", "--1", "1 2", "99999999999999999999", "+", "-", " ", "٣", "256 "]),
    "linetype": (["Continuous", "Dashed", " Hidden ", "a" * 64, "Center 2", "é", "A.B_C-D", "x", "\tDash\t", " \t x \t "], ["", "   ", " ", "\t", "\t\t", "a" * 65, "tab\tinside", "line\nbreak", "ctl\001", "del\177", "é" * 33]),
    "lineweight": (["-3", "-2", "-1", "0", "5", "9", "13", "211", " 100 ", "25", "+5" if False else "158", "200"], ["1", "4", "6", "210", "212", "-4", "", "05", "abc", "5.0", "5 5", "2000", "+5", "--1", " "]),
    "transparency": (["0", "90", "45", " 10 ", "+5", "089", "1", "89", "\t5\t"], ["91", "-1", "100", "", "abc", "1.5", "1e1", "--1", "9 0", "999999999999999999999", "+", " ", "٣"]),
}
# wrap-around digit strings above the upper bound of each whole-number property (2^64 plus a bound, 2^63 + 1, 2^65 + 1); the model refuses every value above hi.
# OFFERS_PRE keeps the lists as they were, for the other property drawn in the random scripts, so the scripts of the other properties stay as they were.
OFFERS_PRE = {p_: (list(v[0]), list(v[1])) for p_, v in OFFERS.items()}
for _p in PROP_ORDER:
    if PROPS[_p][0] == "i":
        _lo, _hi = PROPS[_p][2]
        OFFERS[_p][1].extend(str(b) for b in (2 ** 64 + _lo, 2 ** 64 + (_lo + _hi) // 2, 2 ** 64 + _hi, 2 ** 63 + 1, 2 ** 65 + 1) if b > _hi)
NAMES_OK = ["A", "Layout1", "Sheet 1", " padded ", "x" * 255, "caf\u00e9", "a b c", "Plan-View_2", "(copy)", "a.b", "#1", "a'b", "a\u00e9b", " \tTabbed\t "]
NAMES_BAD = ["", "   ", " ", "\t", "\t\t", " \t ", "x" * 256, "\u00e9" * 128, "a\tb", "a\nb", "a\001", "a\177"] + ["a" + c + "b" for c in FORBIDDEN] + [c for c in FORBIDDEN]


def layer_for(s, vl_scn=None):
    pass


# ---- rows 1190-1193
def scen_vlayer(row, prop):
    out = []
    acc, rej = OFFERS[prop]
    default = PROPS[prop][1]
    other = [p for p in PROP_ORDER if p != prop][0]

    def fresh(clause, label):
        s = Scn(row, clause, label)
        return s

    # c1 defaults
    s = fresh("c1", "fresh layer zero and a viewport show the declared default")
    s.do("vl.get", "0", "0", prop)
    s.do("vl.layers")
    s.do("vl.vps")
    s.do("vl.depth")
    s.do("vl.addvp", "3")
    s.do("vl.get", "3", "0", prop)
    s.do("vl.get", "3", " 0 ", prop)
    s.do("vl.has", "3", "0", prop)
    s.do("vl.addlayer", "Walls")
    s.do("vl.get", "3", "walls", prop)
    s.do("vl.get", "0", "WALLS", prop)
    s.do("vl.save")
    s.do("vl.get", "0", "0", "nosuch")
    s.do("vl.get", "0", "0", prop + "x")
    s.do("vl.get", "0", "0", prop[:-1])
    s.do("vl.has", "0", "0", "nosuch")
    s.do("vl.has", "0", "0", prop + "x")
    s.do("vl.clear", "1", "0", "nosuch")
    out.append(s)
    # c2 accepted offers as overrides and as layer values
    for i, t in enumerate(acc):
        s = fresh("c2", "accepted offer %d" % i)
        s.do("vl.addlayer", "Walls")
        s.do("vl.addvp", "2")
        s.do("vl.addvp", "9999")
        r = s.do("vl.set", "2", "walls", prop, t)
        assert r[0] == "OK", (prop, t)
        s.do("vl.get", "2", "Walls", prop)
        s.do("vl.has", "2", "Walls", prop)
        s.do("vl.get", "9999", "Walls", prop)
        s.do("vl.get", "0", "Walls", prop)
        s.do("vl.get", "2", "0", prop)
        s.do("vl.get", "2", "Walls", other)
        s.do("vl.depth")
        s.do("vl.set", "0", "0", prop, t)
        s.do("vl.get", "0", "0", prop)
        s.do("vl.get", "9999", "0", prop)
        s.do("vl.get", "2", "0", prop)
        s.do("vl.get", "0", "Walls", prop)
        s.do("vl.save")
        if prop == "transparency":
            s.do("vl.opacity", "2", "Walls")
            s.do("vl.opacity", "0", "0")
        out.append(s)
    for i in range(3):
        s = fresh("c2", "override in viewport 1 with offer %d" % i)
        s.do("vl.addlayer", "Walls")
        s.do("vl.addvp", "1")
        s.do("vl.addvp", "2")
        s.do("vl.set", "1", "Walls", prop, acc[i])
        s.do("vl.has", "1", "Walls", prop)
        s.do("vl.has", "2", "Walls", prop)
        s.do("vl.has", "0", "Walls", prop)
        s.do("vl.get", "1", "Walls", prop)
        s.do("vl.get", "2", "Walls", prop)
        s.do("vl.clear", "1", "Walls", prop)
        s.do("vl.has", "1", "Walls", prop)
        s.do("vl.clear", "1", "Walls", prop)
        s.do("vl.clear", "0", "Walls", prop)
        out.append(s)
    # c3 refusals change nothing
    for pre in (False, True):
        for i, t in enumerate(rej):
            s = fresh("c3", "refused offer %d%s" % (i, " after a change" if pre else ""))
            s.do("vl.addlayer", "Walls")
            s.do("vl.addvp", "2")
            if pre:
                s.do("vl.set", "2", "Walls", prop, acc[1])
                s.do("vl.undo")
                s.do("vl.redo")
            before = s.do("vl.save")
            s.do("vl.depth")
            r = s.do("vl.set", "2", "Walls", prop, t)
            assert r[0] == "ERR", (prop, t)
            s.do("vl.set", "0", "Walls", prop, t)
            s.do("vl.get", "2", "Walls", prop)
            s.do("vl.save")
            s.do("vl.depth")
            out.append(s)
    s = fresh("c3", "unknown viewport, layer, property and bad viewport text")
    s.do("vl.addlayer", "Walls")
    s.do("vl.addvp", "2")
    for vp in ("5", "-1", "10000", "", "x", "1.5", "2x"):
        s.do("vl.set", vp, "Walls", prop, acc[0])
    s.do("vl.set", "2", "Nothing", prop, acc[0])
    s.do("vl.set", "2", "", prop, acc[0])
    s.do("vl.set", "2", "Walls", "nosuch", acc[0])
    s.do("vl.set", "2", "Walls", "", acc[0])
    s.do("vl.clear", "5", "Walls", prop)
    s.do("vl.clear", "2", "Nothing", prop)
    s.do("vl.has", "5", "Walls", prop)
    s.do("vl.get", "2", "Nothing", prop)
    s.do("vl.save")
    s.do("vl.depth")
    out.append(s)
    s = fresh("c3", "layer and viewport names and numbers")
    for nm in NAMES_OK[:6] + ["0", "WALLS"]:
        s.do("vl.addlayer", nm)
    for nm in NAMES_BAD[:14]:
        s.do("vl.addlayer", nm)
    s.do("vl.addlayer", "walls")
    s.do("vl.addlayer", "A")
    s.do("vl.layers")
    for t in ("0", "1", " 7 ", "+3", "9999", "10000", "-1", "", "a", "1.0", "0007"):
        s.do("vl.addvp", t)
    s.do("vl.addvp", "7")
    s.do("vl.vps")
    for t in ("7", "8", "0", "-1", "10000", "x"):
        s.do("vl.rmvp", t)
    s.do("vl.vps")
    s.do("vl.depth")
    out.append(s)
    # c4 clearing
    s = fresh("c4", "clear an override")
    s.do("vl.addlayer", "Walls")
    s.do("vl.addvp", "2")
    s.do("vl.addvp", "4")
    s.do("vl.set", "0", "Walls", prop, acc[2])
    s.do("vl.set", "2", "Walls", prop, acc[1])
    s.do("vl.set", "4", "Walls", prop, acc[3])
    s.do("vl.set", "2", "Walls", other, PROPS[other][1] if False else OFFERS[other][0][1])
    s.do("vl.get", "2", "Walls", prop)
    s.do("vl.get", "4", "Walls", prop)
    s.do("vl.get", "0", "Walls", prop)
    s.do("vl.has", "2", "Walls", prop)
    s.do("vl.has", "0", "Walls", prop)
    s.do("vl.clear", "2", "Walls", prop)
    s.do("vl.get", "2", "Walls", prop)
    s.do("vl.has", "2", "Walls", prop)
    s.do("vl.get", "4", "Walls", prop)
    s.do("vl.get", "2", "Walls", other)
    s.do("vl.clear", "2", "Walls", prop)
    s.do("vl.clear", "0", "Walls", prop)
    s.do("vl.clear", "3", "Walls", prop)
    s.do("vl.clear", "2", "Walls", "nosuch")
    s.do("vl.clear", "2", "Walls", other)
    s.do("vl.has", "2", "Walls", other)
    s.do("vl.save")
    s.do("vl.depth")
    out.append(s)
    s = fresh("c4", "an override follows its layer and its viewport only")
    s.do("vl.addlayer", "Walls")
    s.do("vl.addlayer", "Doors")
    s.do("vl.addvp", "1")
    s.do("vl.addvp", "2")
    s.do("vl.set", "1", "Walls", prop, acc[1])
    s.do("vl.get", "1", "Doors", prop)
    s.do("vl.get", "2", "Walls", prop)
    s.do("vl.get", "1", "Walls", prop)
    s.do("vl.set", "0", "Walls", prop, acc[2])
    s.do("vl.get", "1", "Walls", prop)
    s.do("vl.get", "2", "Walls", prop)
    s.do("vl.rmvp", "1")
    s.do("vl.get", "1", "Walls", prop)
    s.do("vl.addvp", "1")
    s.do("vl.get", "1", "Walls", prop)
    s.do("vl.has", "1", "Walls", prop)
    s.do("vl.save")
    out.append(s)
    # c5 save and reload
    s = fresh("c5", "save and reload keep every effective value")
    s.do("vl.addlayer", "Walls")
    s.do("vl.addlayer", "Doors and Windows")
    s.do("vl.addvp", "2")
    s.do("vl.addvp", "11")
    s.do("vl.set", "2", "Walls", prop, acc[1])
    s.do("vl.set", "11", "Doors and Windows", prop, acc[2])
    s.do("vl.set", "0", "0", prop, acc[3])
    s.do("vl.set", "2", "0", other, OFFERS[other][0][0])
    s.do("vl.save")
    s.do("vl.reload")
    s.do("vl.save")
    s.do("vl.depth")
    for vp in ("0", "2", "11"):
        for ly in ("0", "Walls", "Doors and Windows"):
            s.do("vl.get", vp, ly, prop)
            s.do("vl.has", vp, ly, prop)
    s.do("vl.layers")
    s.do("vl.vps")
    out.append(s)
    s = fresh("c5", "a fresh store reloads to itself")
    s.do("vl.reload")
    s.do("vl.save")
    out.append(s)
    # c6 load
    base = ["L\t0\t" + "\t".join(PROPS[p][1] for p in PROP_ORDER) + "\n"]
    good_l = "L\tWalls\t" + "\t".join(PROPS[p][1] for p in PROP_ORDER) + "\n"
    ov = lambda vp, ly, v: "O\t%s\t%s\t%s\t%s\n" % (vp, ly, prop, v)
    texts = [
        "", good_l, good_l + "V\t2\n" + ov("2", "Walls", acc[1]), "V\t2\n" + ov("2", "0", acc[1]), ov("2", "0", acc[1]), "V\t2\nV\t2\n",
        "V\t0\n", "V\t10000\n", "V\tx\n", "V\t02\n", "V\t2\textra\n", "junk\n", "L\tWalls\n", good_l + good_l, good_l.replace("Walls", "WALLS") + good_l,
        "L\t0\t" + "\t".join(PROPS[p][1] for p in PROP_ORDER) + "\n", "V\t2\n" + ov("2", "Nothing", acc[1]), "V\t2\n" + ov("3", "0", acc[1]), "V\t2\n" + ov("2", "0", rej[0]),
        "V\t2\n" + "O\t2\t0\tnosuch\t1\n", "V\t2\n" + "O\t2\t0\t%s\t%s\n" % (prop, " " + acc[1] + " " if acc[1] == acc[1].strip() else acc[1]),
        "V\t2\n" + ov("2", "0", acc[1]) + ov("2", "0", acc[2]), "V\t2\r\n" + ov("2", "0", acc[1]).replace("\n", "\r\n"), "\n\nV\t2\n\n",
        "V\t2\n" + ov("0", "0", acc[1]),
        "L\t%s\t%s\n" % ("x" * 256, "\t".join(PROPS[p][1] for p in PROP_ORDER)),
        "x", "V\t2\nx", "V\t2\n\nV\t3\n", "\n", "V\t2\nQ\t2\t0\t%s\t%s\n" % (prop, acc[1]), "V\t2\nO\t2\t0\t%s\n" % prop, "V\t2\nV\t3\nO\t3\t0\t%s\t%s\nV\t4\n" % (prop, acc[2]),
        "V\t9999\nV\t10000\n",
    ]
    vals0 = lambda v: "L\t0\t" + "\t".join((v if q == prop else PROPS[q][1]) for q in PROP_ORDER) + "\n"
    texts += [vals0(acc[3]), vals0(acc[3]) + vals0(acc[2]), vals0(rej[0]) + vals0(acc[3]), vals0(acc[3]) + good_l + "V\t2\n" + ov("2", "0", acc[1]),
              vals0(acc[2]) + "L\tWalls\t" + "\t".join(acc[3] if q == prop else PROPS[q][1] for q in PROP_ORDER) + "\n" + good_l.replace("Walls", "WALLS")]
    for i_, p_ in enumerate(PROP_ORDER):
        for variant in (" " + OFFERS[p_][0][1] + " ", OFFERS[p_][1][0]):
            vals = [PROPS[q][1] for q in PROP_ORDER]
            vals[i_] = variant
            texts.append("L\tWalls\t" + "\t".join(vals) + "\n")
    for i, t in enumerate(texts):
        s = fresh("c6", "load text %d" % i)
        s.do("vl.addlayer", "Old")
        s.do("vl.addvp", "5")
        s.do("vl.load", t)
        s.do("vl.save")
        s.do("vl.layers")
        s.do("vl.vps")
        s.do("vl.depth")
        out.append(s)
    # c7 undo and redo
    s = fresh("c7", "undo and redo walk the changes")
    s.do("vl.undo")
    s.do("vl.redo")
    s.do("vl.addlayer", "Walls")
    s.do("vl.addvp", "2")
    s.do("vl.set", "2", "Walls", prop, acc[1])
    s.do("vl.set", "2", "Walls", prop, acc[1])
    s.do("vl.set", "2", "Walls", prop, acc[2])
    s.do("vl.depth")
    s.do("vl.undo")
    s.do("vl.get", "2", "Walls", prop)
    s.do("vl.depth")
    s.do("vl.undo")
    s.do("vl.get", "2", "Walls", prop)
    s.do("vl.has", "2", "Walls", prop)
    s.do("vl.redo")
    s.do("vl.redo")
    s.do("vl.redo")
    s.do("vl.get", "2", "Walls", prop)
    s.do("vl.undo")
    s.do("vl.set", "2", "Walls", prop, acc[3])
    s.do("vl.depth")
    s.do("vl.redo")
    s.do("vl.get", "2", "Walls", prop)
    s.do("vl.clear", "2", "Walls", prop)
    s.do("vl.depth")
    s.do("vl.undo")
    s.do("vl.get", "2", "Walls", prop)
    s.do("vl.redo")
    s.do("vl.get", "2", "Walls", prop)
    for _ in range(6):
        s.do("vl.undo")
    s.do("vl.layers")
    s.do("vl.vps")
    s.do("vl.depth")
    for _ in range(6):
        s.do("vl.redo")
    s.do("vl.save")
    out.append(s)
    s = fresh("c7", "removing a viewport removes its overrides and undo brings them back")
    s.do("vl.addlayer", "Walls")
    s.do("vl.addvp", "2")
    s.do("vl.addvp", "3")
    s.do("vl.set", "2", "Walls", prop, acc[1])
    s.do("vl.set", "3", "Walls", prop, acc[2])
    s.do("vl.rmvp", "2")
    s.do("vl.vps")
    s.do("vl.get", "2", "Walls", prop)
    s.do("vl.save")
    s.do("vl.addvp", "2")
    s.do("vl.get", "2", "Walls", prop)
    s.do("vl.undo")
    s.do("vl.undo")
    s.do("vl.get", "2", "Walls", prop)
    s.do("vl.get", "3", "Walls", prop)
    s.do("vl.save")
    s.do("vl.redo")
    s.do("vl.redo")
    s.do("vl.save")
    s.do("vl.set", "0", "Walls", prop, acc[0])
    s.do("vl.undo")
    s.do("vl.get", "0", "Walls", prop)
    out.append(s)
    s = fresh("c7", "a reload clears the lists and a refused change keeps them")
    s.do("vl.addlayer", "Walls")
    s.do("vl.addvp", "2")
    s.do("vl.set", "2", "Walls", prop, acc[1])
    s.do("vl.undo")
    s.do("vl.depth")
    s.do("vl.set", "2", "Walls", prop, rej[0])
    s.do("vl.depth")
    s.do("vl.redo")
    s.do("vl.get", "2", "Walls", prop)
    s.do("vl.reload")
    s.do("vl.depth")
    s.do("vl.undo")
    s.do("vl.redo")
    out.append(s)
    # random scripts
    rnd = random.Random(8600 + PROP_ORDER.index(prop))
    for k in range(6):
        s = fresh("c7", "random script %d" % k)
        lnames = ["0", "Walls", "walls", "Doors"]
        vps = ["0", "1", "2", "3", "9999", "7"]
        for _ in range(70):
            r = rnd.random()
            if r < 0.10:
                s.do("vl.addlayer", rnd.choice(["Walls", "Doors", "X", "walls", "a,b", " Y "]))
            elif r < 0.20:
                s.do("vl.addvp", rnd.choice(vps))
            elif r < 0.25:
                s.do("vl.rmvp", rnd.choice(vps))
            elif r < 0.50:
                s.do("vl.set", rnd.choice(vps), rnd.choice(lnames), prop, rnd.choice(acc + rej))
            elif r < 0.58:
                s.do("vl.set", rnd.choice(vps), rnd.choice(lnames), other, rnd.choice(OFFERS_PRE[other][0] + OFFERS_PRE[other][1]))
            elif r < 0.66:
                s.do("vl.clear", rnd.choice(vps), rnd.choice(lnames), rnd.choice([prop, other, "zz"]))
            elif r < 0.78:
                s.do("vl.undo")
            elif r < 0.86:
                s.do("vl.redo")
            elif r < 0.90:
                s.do("vl.reload")
            else:
                s.do("vl.get", rnd.choice(vps), rnd.choice(lnames), rnd.choice([prop, other]))
            if rnd.random() < 0.3:
                s.do("vl.save")
                s.do("vl.depth")
        s.do("vl.save")
        out.append(s)
    if prop == "transparency":
        s = fresh("c8", "opacity is one minus transparency over 100")
        s.do("vl.addlayer", "Walls")
        s.do("vl.addvp", "2")
        for t in range(0, 91, 1):
            s.do("vl.set", "2", "Walls", "transparency", str(t))
            s.do("vl.opacity", "2", "Walls")
        s.do("vl.set", "0", "Walls", "transparency", "33")
        s.do("vl.opacity", "0", "Walls")
        s.do("vl.opacity", "3", "Walls")
        s.do("vl.addvp", "3")
        s.do("vl.opacity", "3", "Walls")
        s.do("vl.opacity", "2", "Nothing")
        out.append(s)
    return out


CL_VL = {
    "c1": "a layer starts with the declared default of the property, every viewport shows it, an unknown property name is refused, and the saved text lists the layer with its default",
    "c2": "every offered text that fits the declared kind and range is accepted (blanks, signs, leading zeros, letter case of words as declared) and stored in its canonical spelling as the override of one layer in one viewport; the layer's own value, the other viewports, the other layers and the other properties keep showing theirs; setting through viewport 0 changes the layer's own value",
    "c3": "every other text (just outside a bound, empty, malformed, too long), an unknown viewport, layer or property is refused with a message naming the property, and the values, the saved text and the undo list stay as they were",
    "c4": "clearing an override shows the layer's own value again in that viewport only; clearing where there is no override, clearing the layer's own value and clearing in an unknown viewport are refused; an override belongs to one layer and one viewport, and removing a viewport forgets its overrides",
    "c5": "the saved text written after a series of changes loads back to the same effective values, overrides, layers and viewports, with empty undo and redo lists",
    "c6": "loading counts the lines it cannot apply (unknown kind, wrong field count, refused value, unknown viewport or layer, duplicates, non-canonical text), starts from a fresh store with layer 0, and leaves the undo list empty",
    "c7": "undo restores the state before the last change and redo applies it again, both report false at the ends of the list, a change that keeps the value adds no entry, a new change after an undo discards the redo list, and random series of changes keep model and oracle equal",
    "c8": "the opacity of a layer in a viewport is one minus the effective transparency over 100, for every whole transparency from 0 to 90",
}


# ---- row 0725 layouts collection
def scen_layouts(row):
    out = []
    s = Scn(row, "a1", "a new list holds Model only")
    s.do("ly.names")
    s.do("ly.count")
    s.do("ly.current", "")
    s.do("ly.save")
    s.do("ly.depth")
    s.do("ly.remove", "Model")
    s.do("ly.rename", "Model", "Main")
    s.do("ly.move", "Model", "1")
    s.do("ly.undo")
    s.do("ly.redo")
    out.append(s)
    s = Scn(row, "a2", "layouts are appended in order and counted")
    for n in ["Layout1", "Layout2", "A", "Zeta", "b"]:
        s.do("ly.add", n)
        s.do("ly.names")
        s.do("ly.count")
    s.do("ly.depth")
    s.do("ly.save")
    out.append(s)
    s = Scn(row, "a3", "removing keeps the order of the others and moves the current layout to Model")
    for n in ["L1", "L2", "L3", "L4"]:
        s.do("ly.add", n)
    s.do("ly.current", "L3")
    s.do("ly.remove", "L1")
    s.do("ly.names")
    s.do("ly.current", "")
    s.do("ly.remove", "l3")
    s.do("ly.names")
    s.do("ly.current", "")
    s.do("ly.remove", "L3")
    s.do("ly.remove", "")
    s.do("ly.remove", "Model")
    s.do("ly.remove", "L4")
    s.do("ly.remove", "L2")
    s.do("ly.names")
    s.do("ly.count")
    s.do("ly.depth")
    out.append(s)
    s = Scn(row, "a3", "removing a layout before the current one keeps the same layout current")
    for n in ["L1", "L2", "L3"]:
        s.do("ly.add", n)
    s.do("ly.current", "L3")
    s.do("ly.remove", "L1")
    s.do("ly.current", "")
    s.do("ly.remove", "L2")
    s.do("ly.current", "")
    s.do("ly.names")
    out.append(s)
    s = Scn(row, "a4", "moving puts a layout at a place from 1 to the last")
    for n in ["L1", "L2", "L3", "L4"]:
        s.do("ly.add", n)
    s.do("ly.current", "L2")
    s.do("ly.move", "L4", "1")
    s.do("ly.names")
    s.do("ly.current", "")
    s.do("ly.move", "L1", "4")
    s.do("ly.names")
    s.do("ly.move", "L2", "2")
    s.do("ly.names")
    s.do("ly.move", "l2", "2")
    for p in ["0", "5", "-1", "", "x", "1.5", " 3 ", "+2", "04"]:
        s.do("ly.move", "L3", p)
        s.do("ly.names")
    s.do("ly.move", "Nothing", "1")
    s.do("ly.move", "Model", "1")
    s.do("ly.depth")
    s.do("ly.current", "")
    out.append(s)
    for at_ in range(1, 5):
        for to_ in range(1, 5):
            s = Scn(row, "a4", "move layout %d to place %d with each current layout" % (at_, to_))
            for cur_ in range(0, 5):
                s = Scn(row, "a4", "move layout %d to place %d with current layout %d" % (at_, to_, cur_))
                for n in ["L1", "L2", "L3", "L4"]:
                    s.do("ly.add", n)
                s.do("ly.current", ["Model", "L1", "L2", "L3", "L4"][cur_])
                s.do("ly.move", "L%d" % at_, str(to_))
                s.do("ly.names")
                s.do("ly.current", "")
                s.do("ly.undo")
                s.do("ly.current", "")
                out.append(s)
    s = Scn(row, "a4", "a list of one layout cannot move")
    s.do("ly.add", "L1")
    s.do("ly.move", "L1", "1")
    s.do("ly.move", "L1", "2")
    s.do("ly.move", "L1", "0")
    s.do("ly.names")
    out.append(s)
    s = Scn(row, "a5", "save and reload keep order and the current layout")
    for n in ["Plan", "Section A", "Detail 3"]:
        s.do("ly.add", n)
    s.do("ly.current", "section a")
    s.do("ly.move", "Detail 3", "1")
    s.do("ly.save")
    s.do("ly.reload")
    s.do("ly.names")
    s.do("ly.current", "")
    s.do("ly.save")
    s.do("ly.depth")
    out.append(s)
    loads = ["", "layout=Model\n", "layout=Model\nlayout=A\nlayout=B\ncurrent=B\n", "layout=model\nlayout=A\n", "layout=A\nlayout=Model\n", "layout=Model\nlayout=A\nlayout=a\n",
             "layout=Model\nlayout=A\ncurrent=Nope\n", "layout=Model\nlayout=A\ncurrent=a\n", "# c\n\nlayout=Model\n  layout = A  \n", "layout=Model\nfoo\nbar=1\n", "layout=Model\nlayout=\n",
             "layout=Model\nlayout=A=B\n", "layout=Model\r\nlayout=A\r\ncurrent=A\r\n", "current=\n", "layout=Model\nlayout=Model\n", "layout=Model\nlayout=A\ncurrent=A\ncurrent=Model\n",
             "layout=Model\nlayout=A\nlayout=B", "layout=Model\nlayout=B\nlayout=A\n"]
    for i, t in enumerate(loads):
        s = Scn(row, "a5", "load text %d" % i)
        s.do("ly.add", "Old")
        s.do("ly.load", t)
        s.do("ly.names")
        s.do("ly.current", "")
        s.do("ly.depth")
        out.append(s)
    s = Scn(row, "a5", "a load clears both lists")
    s.do("ly.add", "A")
    s.do("ly.add", "B")
    s.do("ly.undo")
    s.do("ly.depth")
    s.do("ly.load", "layout=Model\n")
    s.do("ly.depth")
    s.do("ly.redo")
    s.do("ly.undo")
    s.do("ly.add", "C")
    s.do("ly.undo")
    s.do("ly.load", "layout=Model\nlayout=Z\n")
    s.do("ly.depth")
    s.do("ly.redo")
    s.do("ly.names")
    out.append(s)
    s = Scn(row, "a6", "undo and redo walk the list")
    s.do("ly.undo")
    s.do("ly.redo")
    s.do("ly.add", "L1")
    s.do("ly.add", "L2")
    s.do("ly.add", "L3")
    s.do("ly.current", "L2")
    s.do("ly.current", "L2")
    s.do("ly.move", "L3", "1")
    s.do("ly.rename", "L1", "Plan")
    s.do("ly.remove", "L2")
    s.do("ly.depth")
    for _ in range(3):
        s.do("ly.undo")
        s.do("ly.names")
        s.do("ly.current", "")
    s.do("ly.redo")
    s.do("ly.names")
    s.do("ly.add", "Q")
    s.do("ly.redo")
    s.do("ly.depth")
    for _ in range(9):
        s.do("ly.undo")
    s.do("ly.names")
    s.do("ly.depth")
    for _ in range(9):
        s.do("ly.redo")
    s.do("ly.names")
    s.do("ly.current", "")
    out.append(s)
    rnd = random.Random(8610)
    pool = ["A", "B", "c", "C", "Model", " d ", "e,f", ""]
    for k in range(8):
        s = Scn(row, "a6", "random script %d" % k)
        for _ in range(80):
            r = rnd.random()
            if r < 0.22:
                s.do("ly.add", rnd.choice(pool))
            elif r < 0.32:
                s.do("ly.rename", rnd.choice(pool), rnd.choice(pool))
            elif r < 0.44:
                s.do("ly.remove", rnd.choice(pool))
            elif r < 0.56:
                s.do("ly.move", rnd.choice(pool), rnd.choice(["1", "2", "3", "4", "0"]))
            elif r < 0.66:
                s.do("ly.current", rnd.choice(pool))
            elif r < 0.78:
                s.do("ly.undo")
            elif r < 0.88:
                s.do("ly.redo")
            elif r < 0.92:
                s.do("ly.reload")
            else:
                s.do("ly.save")
            s.do("ly.names")
            s.do("ly.current", "")
            s.do("ly.depth")
        out.append(s)
    return out


CL_LY = {
    "a1": "a new list holds only the layout Model, which is current; Model cannot be removed, renamed or moved, and nothing is there to undo",
    "a2": "adding appends layouts in order, the count and the names follow, and every change adds one entry to the undo list",
    "a3": "removing takes the layout out and keeps the order of the others; removing the current layout makes Model current, removing another keeps the same layout current; an unknown name or Model is refused",
    "a4": "moving puts a layout at a place from 1 to the last one (Model stays first), the layouts between shift by one place and the current layout stays the same layout; a place outside that range, a text that is not a whole number, an unknown layout and Model are refused",
    "a5": "the saved text (one layout line per layout in order and the current layout) loads back to the same list and current layout with empty lists; loading counts the lines it cannot apply, applies what it can, and starts from the list holding Model only",
    "a6": "undo restores the list and current layout before the last change and redo applies it again, both report false at the ends, a change that keeps the state adds no entry, a new change after an undo discards the redo list, and random series of changes keep model and oracle equal",
}

CL_LN = {
    "b1": "a layout name is accepted when it holds 1 to 255 bytes after the blanks around it are removed, no control character and none of the characters < > / \\ \" : ; ? * | , = `, and is kept in that trimmed spelling",
    "b2": "a name that is empty, longer than 255 bytes, holds a control character or a listed character, is refused with a message naming the layout and the list stays as it was",
    "b3": "Model in any letter case and a name equal to another layout's name apart from letter case are refused when adding or renaming; renaming a layout to its own name in other letters is accepted; Model cannot be renamed",
    "b4": "a layout is made current by a name matched without regard to letter case and kept in the spelling of the list; an unknown name is refused with a message naming the current layout setting; renaming or moving the current layout keeps it current; removing it makes Model current",
    "b5": "undo and redo walk renames and current layout changes",
}


def scen_layoutname(row):
    out = []
    for i, n in enumerate(NAMES_OK):
        s = Scn(row, "b1", "accepted name %d" % i)
        r = s.do("ly.add", n)
        assert r[0] == "OK", n
        s.do("ly.names")
        s.do("ly.rename", n, "Q")
        s.do("ly.rename", "Q", n)
        s.do("ly.names")
        s.do("ly.depth")
        s.do("ly.save")
        out.append(s)
    s = Scn(row, "b1", "the length limit is 255 bytes")
    s.do("ly.add", "x" * 255)
    s.do("ly.add", " " + "y" * 255 + " ")
    s.do("ly.add", "\u00e9" * 127 + "z")
    s.do("ly.add", "\u00e9" * 127 + "zz")
    s.do("ly.count")
    out.append(s)
    for i, n in enumerate(NAMES_BAD):
        s = Scn(row, "b2", "refused name %d" % i)
        s.do("ly.add", "Keep")
        before = s.do("ly.save")
        r = s.do("ly.add", n)
        assert r[0] == "ERR", n
        s.do("ly.rename", "Keep", n)
        s.do("ly.save")
        s.do("ly.depth")
        out.append(s)
    s = Scn(row, "b3", "Model and duplicate names")
    for n in ["Model", "MODEL", " mOdEl ", "model"]:
        s.do("ly.add", n)
    s.do("ly.add", "Sheet")
    for n in ["sheet", "SHEET", " Sheet "]:
        s.do("ly.add", n)
    s.do("ly.add", "Other")
    s.do("ly.rename", "Other", "MODEL")
    s.do("ly.rename", "Other", "sheet")
    s.do("ly.rename", "Other", "OTHER")
    s.do("ly.rename", "Sheet", "SHEET")
    s.do("ly.rename", "Sheet", "other")
    s.do("ly.rename", "Model", "Main")
    s.do("ly.rename", "Nothing", "Main")
    s.do("ly.rename", "Other", "")
    s.do("ly.names")
    s.do("ly.depth")
    s.do("ly.rename", "other", "Sheet 2")
    s.do("ly.rename", "Sheet 2", "Sheet 2")
    s.do("ly.names")
    s.do("ly.depth")
    out.append(s)
    s = Scn(row, "b4", "the current layout")
    for n in ["Plan", "Section"]:
        s.do("ly.add", n)
    s.do("ly.current", "")
    s.do("ly.current", "section")
    s.do("ly.current", "")
    s.do("ly.current", " PLAN ")
    s.do("ly.current", "")
    s.do("ly.current", "Nothing")
    s.do("ly.current", "Plans")
    s.do("ly.current", "Pla")
    s.do("ly.current", "model")
    s.do("ly.current", "")
    s.do("ly.depth")
    s.do("ly.current", "Section")
    s.do("ly.rename", "Section", "Detail")
    s.do("ly.current", "")
    s.do("ly.move", "Detail", "1")
    s.do("ly.current", "")
    s.do("ly.names")
    s.do("ly.remove", "Detail")
    s.do("ly.current", "")
    s.do("ly.save")
    out.append(s)
    s = Scn(row, "b5", "undo and redo of renames and current changes")
    s.do("ly.add", "A")
    s.do("ly.add", "B")
    s.do("ly.rename", "A", "a2")
    s.do("ly.rename", "B", "b")
    s.do("ly.current", "a2")
    s.do("ly.rename", "a2", "A2")
    s.do("ly.depth")
    s.do("ly.undo")
    s.do("ly.names")
    s.do("ly.current", "")
    s.do("ly.undo")
    s.do("ly.current", "")
    s.do("ly.undo")
    s.do("ly.names")
    s.do("ly.redo")
    s.do("ly.redo")
    s.do("ly.names")
    s.do("ly.current", "")
    s.do("ly.rename", "a2", "zz")
    s.do("ly.redo")
    s.do("ly.depth")
    out.append(s)
    return out


# ---- rows on paper viewports
REAL_OK = ["0", "100", "-100", "1e3", "-1e6", "1e6", "0.5", " 7 ", "+3.25", ".5", "5.", "12.3456789012", "-0", "1e-5"]
SIZE_OK = ["1", "100", "1e6", "1000000", "0.001", " 50 ", "+2.5", ".5", "297", "12.3456789012", "1e-9"]
SIZE_BAD = ["0", "-1", "1000001", "1e6000", "1000000.0001", "", "abc", "1.2.3", "nan", "inf", "-inf", "1e", "--1", "1,5", "1 2", " ", "0.0", "-0", "1e-400"]
POS_BAD = ["1000001", "-1000001", "1e7", "-1e7", "", "abc", "nan", "inf", "1.2.3", " ", "1e"]

CL_PA = {
    "d1": "a viewport is added with a centre and size on the sheet (centre within plus or minus 1000000, width and height above 0 up to 1000000, each stored in ten significant digits), it gets the next number 1, 2, 3, shows the model origin at scale 1:1 and is not locked",
    "d2": "a size that is zero, negative, above 1000000 or not a decimal number, and a centre outside its range or not a decimal number, are refused with a message naming the viewport, and the count, the numbers and the saved text stay as they were",
    "d3": "numbers are not given again after a viewport is removed, and the count and the list of numbers follow adding and removing",
    "d4": "each add is one undo step: undo removes the viewport and redo brings it back under the same number, after undo a new add takes the number again, and the lists report false at the ends",
}
CL_PO = {
    "e1": "the sheet point of a model point is the viewport centre plus (model point minus the viewed model point) times the scale factor, for many scales, centres and points (this is public arithmetic of a scaled view)",
    "e2": "a sheet point is inside the viewport when it lies within half the width and half the height of the centre, edges included; points just outside are not",
    "e3": "a viewport number that is unknown, not a whole number or below 1 is refused with a message naming the viewport by every operation; removing a viewport forgets it and its number is not reused",
    "e4": "the viewed model point is set with two decimal numbers (each within plus or minus 1000000, in ten significant digits), shown at the centre, and refused with a message naming the view otherwise",
    "e5": "the saved text (next number and one line per viewport with all its fields) loads back to the same viewports and mapping, with empty lists; loading counts the lines it cannot apply",
}
CL_PS = {
    "f1": "a scale text is two decimal numbers A:B or one number A (meaning A:1), each above 0 up to 1000000 with blanks allowed around the parts, and is stored as the two numbers in ten significant digits joined by a colon",
    "f2": "a scale with a part that is zero, negative, above 1000000, missing, not a number, or more than two parts is refused with a message naming the scale and the scale stays as it was",
    "f3": "after a scale change the sheet point of a model point uses the factor A divided by B, and other viewports keep their scale",
    "f4": "a scale change is one undo step restored by undo and applied again by redo",
}
CL_PL = {
    "g1": "a viewport can be locked and unlocked, its lock state is stored per viewport and other viewports are not affected; locking a locked viewport keeps the state and adds no undo entry",
    "g2": "while a viewport is locked a scale change and a change of the viewed point are refused with a message saying it is locked, and scale, view and saved text stay as they were; after unlocking they are accepted",
    "g3": "the lock state is written to the saved text and comes back after loading",
    "g4": "locking and unlocking are undo steps, and a locked viewport can still be removed and mapped to the sheet",
}


def scen_pvadd(row):
    out = []
    for i, (cx, cy, w, h) in enumerate([("0", "0", "100", "50"), ("148.5", "105", "297", "210"), ("-1e6", "1e6", "1e6", "1e-9"), (" 1 ", " 2 ", " 3 ", " 4 "), ("0.5", "-0.5", ".5", "5."),
                                       ("12.3456789012", "-12.3456789012", "12.3456789012", "12.3456789012"), ("-0", "+0", "1", "1"), ("1e5", "-1e5", "1000000", "0.001")]):
        s = Scn(row, "d1", "added viewport %d" % i)
        r = s.do("pv.add", cx, cy, w, h)
        assert r[0] == "OK"
        s.do("pv.info", "1")
        s.do("pv.ids")
        s.do("pv.depth")
        s.do("pv.add", "1", "1", "1", "1")
        s.do("pv.info", "2")
        s.do("pv.ids")
        s.do("pv.save")
        out.append(s)
    for i, t in enumerate(SIZE_BAD):
        for where in range(2):
            s = Scn(row, "d2", "refused size %d in %s" % (i, "width" if where == 0 else "height"))
            s.do("pv.add", "0", "0", "10", "10")
            save = s.do("pv.save")
            s.do("pv.add", "0", "0", t if where == 0 else "10", "10" if where == 0 else t)
            s.do("pv.ids")
            s.do("pv.save")
            s.do("pv.depth")
            s.do("pv.add", "0", "0", "10", "10")
            s.do("pv.ids")
            out.append(s)
    for i, t in enumerate(POS_BAD):
        for where in range(2):
            s = Scn(row, "d2", "refused centre %d in %s" % (i, "x" if where == 0 else "y"))
            s.do("pv.add", t if where == 0 else "0", "0" if where == 0 else t, "10", "10")
            s.do("pv.ids")
            s.do("pv.save")
            s.do("pv.depth")
            out.append(s)
    s = Scn(row, "d2", "sizes just inside and just outside")
    for t in ["1e6", "999999.9999", "1000000.0000", "1000000.001", "1e-300", "0.0000000001", "1e400"]:
        s.do("pv.add", "0", "0", t, "1")
    s.do("pv.add", "1000000", "-1000000", "1", "1")
    s.do("pv.add", "1000000.0001", "0", "1", "1")
    s.do("pv.add", "0", "-1000000.0001", "1", "1")
    s.do("pv.ids")
    s.do("pv.save")
    out.append(s)
    s = Scn(row, "d3", "numbers are not reused")
    for _ in range(3):
        s.do("pv.add", "0", "0", "5", "5")
    s.do("pv.remove", "2")
    s.do("pv.ids")
    s.do("pv.add", "0", "0", "5", "5")
    s.do("pv.ids")
    s.do("pv.remove", "4")
    s.do("pv.add", "0", "0", "5", "5")
    s.do("pv.ids")
    s.do("pv.remove", "1")
    s.do("pv.remove", "3")
    s.do("pv.remove", "5")
    s.do("pv.ids")
    s.do("pv.add", "0", "0", "5", "5")
    s.do("pv.ids")
    s.do("pv.save")
    out.append(s)
    s = Scn(row, "d4", "undo and redo of adds")
    s.do("pv.undo")
    s.do("pv.redo")
    s.do("pv.add", "0", "0", "5", "5")
    s.do("pv.add", "10", "10", "5", "5")
    s.do("pv.depth")
    s.do("pv.undo")
    s.do("pv.ids")
    s.do("pv.depth")
    s.do("pv.redo")
    s.do("pv.ids")
    s.do("pv.info", "2")
    s.do("pv.undo")
    s.do("pv.add", "20", "20", "7", "7")
    s.do("pv.ids")
    s.do("pv.info", "2")
    s.do("pv.redo")
    s.do("pv.undo")
    s.do("pv.undo")
    s.do("pv.undo")
    s.do("pv.ids")
    s.do("pv.add", "1", "1", "1", "1")
    s.do("pv.ids")
    out.append(s)
    rnd = random.Random(8620)
    for k in range(5):
        s = Scn(row, "d4", "random script %d" % k)
        for _ in range(60):
            r = rnd.random()
            if r < 0.3:
                s.do("pv.add", rnd.choice(REAL_OK + POS_BAD[:3]), rnd.choice(REAL_OK), rnd.choice(SIZE_OK + SIZE_BAD[:3]), rnd.choice(SIZE_OK))
            elif r < 0.45:
                s.do("pv.remove", rnd.choice(["1", "2", "3", "4", "0", "x"]))
            elif r < 0.7:
                s.do("pv.undo")
            elif r < 0.85:
                s.do("pv.redo")
            elif r < 0.9:
                s.do("pv.reload")
            else:
                s.do("pv.save")
            s.do("pv.ids")
            s.do("pv.depth")
        out.append(s)
    return out


SCALES_OK = [("1:1", "1:1"), ("1:50", "1:50"), ("50:1", "50:1"), ("0.5", "0.5:1"), (" 2 : 1 ", "2:1"), ("1e-3:2", "0.001:2"), ("1:50.0", "1:50"), ("1000000:0.000001", "1e6:1e-6"),
            ("1:1000000", "1:1e6"), ("12.3456789012:1", "12.3456789:1"), ("+1:+2", "1:2"), (".5:.25", "0.5:0.25"), ("3", "3:1"), (" 25 ", "25:1"), ("1:3", "1:3"), ("7:3", "7:3")]
SCALES_BAD = ["0:1", "1:0", "0", "-1:2", "1:-2", "1:2:3", "", ":", "1:", ":1", "a:b", "1000001:1", "1:1000001", "1e7", "nan:1", "1:inf", "1 2", "1::2", "::", "1:2:", "0.0:1", "1e-400:1", " : "]


def scen_pvobj(row):
    out = []
    rnd = random.Random(8630)
    for i in range(14):
        s = Scn(row, "e1", "mapping %d" % i)
        cx, cy = rnd.choice(REAL_OK[:8]), rnd.choice(REAL_OK[:8])
        s.do("pv.add", cx, cy, "200", "100")
        sc = rnd.choice(SCALES_OK)[0]
        s.do("pv.scale", "1", sc)
        mx, my = rnd.choice(["0", "10", "-25.5", "1e3", "0.125"]), rnd.choice(["0", "7", "-3.75", "-1e2", "0.5"])
        s.do("pv.view", "1", mx, my)
        for _ in range(6):
            s.do("pv.tosheet", "1", rnd.choice(["0", "10", "-5", "123.456", "1e4", "-0.001", "2.5"]), rnd.choice(["0", "20", "-15", "78.9", "-1e3", "0.001", "4"]))
        out.append(s)
    s = Scn(row, "e1", "default mapping is the identity about the centre")
    s.do("pv.add", "100", "50", "40", "30")
    s.do("pv.tosheet", "1", "0", "0")
    s.do("pv.tosheet", "1", "1", "2")
    s.do("pv.tosheet", "1", "-3.5", "8")
    s.do("pv.scale", "1", "1:50")
    s.do("pv.tosheet", "1", "100", "200")
    s.do("pv.tosheet", "1", "-100", "-200")
    s.do("pv.scale", "1", "2:1")
    s.do("pv.tosheet", "1", "100", "200")
    s.do("pv.view", "1", "100", "200")
    s.do("pv.tosheet", "1", "100", "200")
    s.do("pv.tosheet", "1", "101", "202")
    s.do("pv.tosheet", "2", "0", "0")
    out.append(s)
    s = Scn(row, "e2", "containment with edges")
    s.do("pv.add", "100", "50", "40", "30")
    for x, y in [("100", "50"), ("80", "50"), ("120", "50"), ("100", "35"), ("100", "65"), ("80", "35"), ("120", "65"), ("79.999", "50"), ("120.001", "50"), ("100", "34.999"), ("100", "65.001"),
                 ("0", "0"), ("80", "65.001"), ("120.001", "35"), ("79.999", "35"), ("120", "34.999")]:
        s.do("pv.contains", "1", x, y)
    s.do("pv.contains", "2", "0", "0")
    s.do("pv.add", "-5", "-5", "10", "10")
    s.do("pv.contains", "2", "-5", "-5")
    s.do("pv.contains", "2", "0", "0")
    s.do("pv.contains", "2", "0.001", "0")
    s.do("pv.contains", "2", "-10", "-10")
    s.do("pv.contains", "2", "-10.001", "-10")
    out.append(s)
    s = Scn(row, "e3", "unknown numbers")
    s.do("pv.add", "0", "0", "10", "10")
    for t in ["0", "2", "-1", "x", "", "1.5", " 1 ", "+1", "01", "1000001", "1e0", "1000000", "999999"]:
        s.do("pv.remove", t)
        s.do("pv.scale", t, "1:2")
        s.do("pv.view", t, "0", "0")
        s.do("pv.lock", t, "1")
        s.do("pv.tosheet", t, "0", "0")
        s.do("pv.contains", t, "0", "0")
        s.do("pv.info", t)
    s.do("pv.ids")
    s.do("pv.save")
    s.do("pv.depth")
    s.do("pv.add", "0", "0", "10", "10")
    s.do("pv.remove", "1")
    s.do("pv.info", "1")
    s.do("pv.tosheet", "1", "0", "0")
    s.do("pv.contains", "1", "0", "0")
    s.do("pv.add", "0", "0", "10", "10")
    s.do("pv.ids")
    s.do("pv.remove", "2")
    s.do("pv.remove", "2")
    s.do("pv.ids")
    out.append(s)
    s = Scn(row, "e4", "viewed point")
    s.do("pv.add", "0", "0", "10", "10")
    for x, y in [("5", "6"), ("-1e6", "1e6"), (" 1 ", " 2 "), ("12.3456789012", "-12.3456789012"), ("-0", "0"), ("1000000", "-1000000")]:
        s.do("pv.view", "1", x, y)
        s.do("pv.info", "1")
        s.do("pv.tosheet", "1", "3", "4")
    save = s.do("pv.save")
    for x, y in [("1000001", "0"), ("0", "-1000001"), ("a", "0"), ("0", ""), ("1e7", "0"), ("nan", "0"), ("0", "inf"), ("1.2.3", "0")]:
        s.do("pv.view", "1", x, y)
        s.do("pv.save")
    s.do("pv.depth")
    s.do("pv.view", "1", "7", "bad")
    s.do("pv.info", "1")
    out.append(s)
    s = Scn(row, "e5", "save and reload")
    s.do("pv.add", "148.5", "105", "297", "210")
    s.do("pv.add", "-20", "30.25", "50", "40")
    s.do("pv.scale", "1", "1:50")
    s.do("pv.view", "1", "1234.5", "-678.9")
    s.do("pv.scale", "2", "2")
    s.do("pv.lock", "2", "1")
    s.do("pv.remove", "1")
    s.do("pv.add", "0", "0", "9", "9")
    s.do("pv.save")
    s.do("pv.reload")
    s.do("pv.save")
    s.do("pv.ids")
    s.do("pv.depth")
    s.do("pv.info", "2")
    s.do("pv.info", "3")
    s.do("pv.add", "0", "0", "9", "9")
    s.do("pv.ids")
    out.append(s)
    hdr = lambda n: "next\t%s\n" % n
    P = lambda *f: "P\t" + "\t".join(f) + "\n"
    good = P("1", "0", "0", "10", "10", "1:1", "0", "0", "0")
    loads = ["", hdr("0"), hdr("1") + good, good, hdr("2") + good + P("2", "5", "5", "20", "20", "1:50", "1", "2", "1"), hdr("1") + good + good, hdr("1") + P("2", "0", "0", "10", "10", "1:1", "0", "0", "0"),
             hdr("3") + P("2", "0", "0", "10", "10", "1:1", "0", "0", "0"), hdr("1") + P("1", "0", "0", "0", "10", "1:1", "0", "0", "0"), hdr("1") + P("1", "0", "0", "10", "10", "0:1", "0", "0", "0"),
             hdr("1") + P("1", "0", "0", "10", "10", "1:1", "0", "0", "2"), hdr("1") + P("0", "0", "0", "10", "10", "1:1", "0", "0", "0"), hdr("x"), hdr("1000001"), "junk\n",
             hdr("1") + "P\t1\t0\t0\t10\t10\n", hdr("1") + P("1", "2000000", "0", "10", "10", "1:1", "0", "0", "0"), hdr("1") + P("1", "0", "0", "10", "10", "7", "0", "0", "0"),
             hdr("1") + P("1", "0", "0", "10", "10", "1:1", "0", "1e7", "0"), hdr("5") + P("5", "1", "2", "3", "4", "2:3", "5", "6", "1"), hdr("1") + good.replace("\n", "\r\n"), "\n\n" + hdr("1") + "\n" + good + "\n",
             hdr("4") + P("1", "0", "0", "10", "10", "1:1", "0", "0", "0") + P("3", "1", "1", "5", "5", "1:1", "0", "0", "0"),
             hdr("1000000") + P("1000000", "-1000000", "1000000", "1000000", "1000000", "1:1", "-1000000", "1000000", "1"), hdr("1000001"), hdr("1000000") + P("1000001", "0", "0", "1", "1", "1:1", "0", "0", "0"),
             hdr("1") + P("1", "-1000001", "0", "1", "1", "1:1", "0", "0", "0"), hdr("1") + P("1", "0", "1000001", "1", "1", "1:1", "0", "0", "0"), hdr("1") + P("1", "0", "0", "1000001", "1", "1:1", "0", "0", "0"),
             hdr("1") + P("1", "0", "0", "1", "1000001", "1:1", "0", "0", "0"), hdr("1") + P("1", "0", "0", "1", "1", "1:1", "-1000001", "0", "0"), hdr("1") + P("1", "0", "0", "1", "1", "1:1", "0", "1000001", "0"),
             hdr("1") + P("1", "0", "0", "1", "1", "1:1", "1000000", "-1000000", "0"), hdr("1") + P("1", "1000000", "-1000000", "1", "1", "1:1", "0", "0", "0"), "P\t1\n", "x", hdr("1") + "x", hdr("1") + "\n" + good, "next\t1\t2\n",
             "Q\t1\t0\t0\t10\t10\t1:1\t0\t0\t0\n", hdr("1") + "P\t1\t0\t0\t10\t10\t1:1\t0\t0\t0\t1\n", hdr("01"), hdr(" 1 "), hdr("1") + P("01", "0", "0", "1", "1", "1:1", "0", "0", "0"),
             hdr("1") + P("1", "0", "0", "1", "1", "1:1", "0", "0", "1") + hdr("2")]
    for i, t in enumerate(loads):
        s = Scn(row, "e5", "load text %d" % i)
        s.do("pv.add", "0", "0", "1", "1")
        s.do("pv.load", t)
        s.do("pv.save")
        s.do("pv.ids")
        s.do("pv.depth")
        s.do("pv.add", "9", "9", "1", "1")
        s.do("pv.ids")
        out.append(s)
    return out


def scen_pvscale(row):
    out = []
    for i, (t, c) in enumerate(SCALES_OK):
        s = Scn(row, "f1", "accepted scale %d" % i)
        s.do("pv.add", "0", "0", "100", "100")
        r = s.do("pv.scale", "1", t)
        assert r[0] == "OK", t
        s.do("pv.info", "1")
        s.do("pv.save")
        s.do("pv.depth")
        out.append(s)
    for i, t in enumerate(SCALES_BAD):
        s = Scn(row, "f2", "refused scale %d" % i)
        s.do("pv.add", "0", "0", "100", "100")
        s.do("pv.scale", "1", "1:20")
        s.do("pv.save")
        s.do("pv.depth")
        r = s.do("pv.scale", "1", t)
        assert r[0] == "ERR", t
        s.do("pv.info", "1")
        s.do("pv.save")
        s.do("pv.depth")
        out.append(s)
    s = Scn(row, "f2", "scale bounds")
    s.do("pv.add", "0", "0", "100", "100")
    for t in ["1e6:1e6", "1000000:1", "1:1000000", "1000000.0000001:1", "1:1000000.0001", "0.0000000001:1", "1e-11:1", "1:1e-10"]:
        s.do("pv.scale", "1", t)
        s.do("pv.info", "1")
    out.append(s)
    s = Scn(row, "f3", "factor A over B")
    s.do("pv.add", "100", "100", "50", "50")
    s.do("pv.add", "0", "0", "50", "50")
    for t in ["1:50", "50:1", "2:3", "7", "0.25:8", "1000:1", "1:1000", "3:7"]:
        s.do("pv.scale", "1", t)
        for x, y in [("0", "0"), ("10", "-20"), ("1e3", "333.5"), ("-7.5", "0.125")]:
            s.do("pv.tosheet", "1", x, y)
        s.do("pv.tosheet", "2", "10", "-20")
    s.do("pv.view", "1", "50", "50")
    s.do("pv.scale", "1", "1:2")
    s.do("pv.tosheet", "1", "60", "70")
    s.do("pv.tosheet", "1", "50", "50")
    out.append(s)
    s = Scn(row, "f4", "undo and redo of scale changes")
    s.do("pv.add", "0", "0", "100", "100")
    s.do("pv.scale", "1", "1:10")
    s.do("pv.scale", "1", "1:10.0")
    s.do("pv.scale", "1", "1:20")
    s.do("pv.depth")
    s.do("pv.undo")
    s.do("pv.info", "1")
    s.do("pv.undo")
    s.do("pv.info", "1")
    s.do("pv.redo")
    s.do("pv.redo")
    s.do("pv.redo")
    s.do("pv.info", "1")
    s.do("pv.undo")
    s.do("pv.scale", "1", "5")
    s.do("pv.redo")
    s.do("pv.info", "1")
    s.do("pv.depth")
    s.do("pv.scale", "1", "bad")
    s.do("pv.depth")
    out.append(s)
    rnd = random.Random(8640)
    for k in range(4):
        s = Scn(row, "f4", "random script %d" % k)
        s.do("pv.add", "0", "0", "100", "100")
        s.do("pv.add", "5", "5", "10", "10")
        for _ in range(50):
            r = rnd.random()
            if r < 0.4:
                s.do("pv.scale", rnd.choice(["1", "2", "3"]), rnd.choice([x[0] for x in SCALES_OK] + SCALES_BAD[:5]))
            elif r < 0.6:
                s.do("pv.undo")
            elif r < 0.75:
                s.do("pv.redo")
            elif r < 0.8:
                s.do("pv.reload")
            else:
                s.do("pv.tosheet", rnd.choice(["1", "2"]), rnd.choice(["3", "-4.5", "100"]), rnd.choice(["0", "7.25"]))
            s.do("pv.info", "1")
            s.do("pv.info", "2")
            s.do("pv.depth")
        out.append(s)
    return out


def scen_pvlock(row):
    out = []
    s = Scn(row, "g1", "lock and unlock")
    s.do("pv.add", "0", "0", "100", "100")
    s.do("pv.add", "50", "50", "20", "20")
    s.do("pv.info", "1")
    s.do("pv.lock", "1", "1")
    s.do("pv.info", "1")
    s.do("pv.info", "2")
    s.do("pv.depth")
    s.do("pv.lock", "1", "1")
    s.do("pv.depth")
    s.do("pv.lock", "2", "1")
    s.do("pv.lock", "1", "0")
    s.do("pv.info", "1")
    s.do("pv.info", "2")
    s.do("pv.lock", "1", "0")
    s.do("pv.depth")
    s.do("pv.lock", "3", "1")
    s.do("pv.lock", "x", "0")
    out.append(s)
    s = Scn(row, "g2", "a locked viewport refuses scale and view changes")
    s.do("pv.add", "0", "0", "100", "100")
    s.do("pv.scale", "1", "1:50")
    s.do("pv.view", "1", "10", "20")
    s.do("pv.lock", "1", "1")
    save = s.do("pv.save")
    s.do("pv.depth")
    for t in ["1:10", "2", "bad", "0:1"]:
        s.do("pv.scale", "1", t)
    for x, y in [("1", "2"), ("bad", "2"), ("10", "20")]:
        s.do("pv.view", "1", x, y)
    s.do("pv.info", "1")
    s.do("pv.save")
    s.do("pv.depth")
    s.do("pv.tosheet", "1", "10", "20")
    s.do("pv.lock", "1", "0")
    s.do("pv.scale", "1", "1:10")
    s.do("pv.view", "1", "1", "2")
    s.do("pv.info", "1")
    s.do("pv.tosheet", "1", "3", "4")
    s.do("pv.depth")
    out.append(s)
    s = Scn(row, "g2", "locking one viewport leaves the other free")
    s.do("pv.add", "0", "0", "100", "100")
    s.do("pv.add", "0", "0", "100", "100")
    s.do("pv.lock", "1", "1")
    s.do("pv.scale", "2", "1:5")
    s.do("pv.view", "2", "5", "5")
    s.do("pv.scale", "1", "1:5")
    s.do("pv.info", "1")
    s.do("pv.info", "2")
    out.append(s)
    s = Scn(row, "g3", "the lock state is saved and loaded")
    s.do("pv.add", "0", "0", "100", "100")
    s.do("pv.add", "5", "5", "10", "10")
    s.do("pv.lock", "2", "1")
    s.do("pv.save")
    s.do("pv.reload")
    s.do("pv.info", "1")
    s.do("pv.info", "2")
    s.do("pv.scale", "2", "1:2")
    s.do("pv.scale", "1", "1:2")
    s.do("pv.save")
    s.do("pv.load", "next\t1\nP\t1\t0\t0\t10\t10\t1:1\t0\t0\t1\n")
    s.do("pv.info", "1")
    s.do("pv.scale", "1", "1:2")
    s.do("pv.load", "next\t1\nP\t1\t0\t0\t10\t10\t1:1\t0\t0\t0\n")
    s.do("pv.info", "1")
    s.do("pv.scale", "1", "1:2")
    s.do("pv.load", "next\t1\nP\t1\t0\t0\t10\t10\t1:1\t0\t0\t2\n")
    s.do("pv.ids")
    out.append(s)
    s = Scn(row, "g4", "undo and redo of the lock; a locked viewport can be removed and mapped")
    s.do("pv.add", "0", "0", "100", "100")
    s.do("pv.lock", "1", "1")
    s.do("pv.tosheet", "1", "5", "5")
    s.do("pv.contains", "1", "0", "0")
    s.do("pv.undo")
    s.do("pv.info", "1")
    s.do("pv.scale", "1", "1:9")
    s.do("pv.undo")
    s.do("pv.redo")
    s.do("pv.info", "1")
    s.do("pv.redo")
    s.do("pv.info", "1")
    s.do("pv.scale", "1", "1:3")
    s.do("pv.remove", "1")
    s.do("pv.ids")
    s.do("pv.undo")
    s.do("pv.info", "1")
    s.do("pv.scale", "1", "1:3")
    s.do("pv.depth")
    out.append(s)
    rnd = random.Random(8650)
    for k in range(4):
        s = Scn(row, "g4", "random script %d" % k)
        s.do("pv.add", "0", "0", "100", "100")
        s.do("pv.add", "5", "5", "10", "10")
        for _ in range(60):
            r = rnd.random()
            if r < 0.25:
                s.do("pv.lock", rnd.choice(["1", "2", "3"]), rnd.choice(["0", "1"]))
            elif r < 0.45:
                s.do("pv.scale", rnd.choice(["1", "2"]), rnd.choice(["1:2", "3", "4:5", "bad"]))
            elif r < 0.6:
                s.do("pv.view", rnd.choice(["1", "2"]), rnd.choice(["0", "7", "x"]), "1")
            elif r < 0.75:
                s.do("pv.undo")
            elif r < 0.88:
                s.do("pv.redo")
            elif r < 0.92:
                s.do("pv.reload")
            else:
                s.do("pv.remove", rnd.choice(["1", "2"]))
            s.do("pv.info", "1")
            s.do("pv.info", "2")
            s.do("pv.depth")
        out.append(s)
    return out


# ------------------------------------------------------------------------------------------------------------------ rows and statements
def load_register():
    out = {}
    text = subprocess.run(["git", "-C", ROOT, "show", BASE_REF + ":parity/register/autocad/CENSUS.jsonl"], stdout=subprocess.PIPE, universal_newlines=True, check=True).stdout
    for ln in text.split("\n"):
        if ln.strip():
            r = json.loads(ln)
            out[r["id"]] = r
    return out


SPLIT_BASE = 1060  # remainder ids D8-AUTOCAD-SPLITB-1060 ... (checked free on HEAD and every origin/w0-* branch)

ROWDEF = {
    "vlayer": {
        "op": "the per-viewport override of the {prop} of a layer: a layer holds {kind_text}, an override sets it for one layer in one layout viewport (viewport number 1 to 9999) and is read back as the effective value, clearing it shows the layer's own value again",
        "clauses": CL_VL,
    },
}

PROP_TEXT = {
    "color": "a colour index, a whole number from 1 to 255, default 7",
    "linetype": "a line type name, text of at most 64 bytes with blanks around it removed, no control characters, never empty, default \"Continuous\"",
    "lineweight": "a line weight, one of the 27 codes -3, -2, -1, 0, 5, 9, 13, 15, 18, 20, 25, 30, 35, 40, 50, 53, 60, 70, 80, 90, 100, 106, 120, 140, 158, 200, 211, default -3",
    "transparency": "a transparency, a whole number from 0 to 90, default 0, drawn with the opacity one minus the transparency over 100",
}
FEATURE_NAME = {"color": "Layer VP Color", "linetype": "Layer VP Linetype", "lineweight": "Layer VP Lineweight", "transparency": "Layer VP Transparency"}

GENERIC_TAIL = ": it takes only values so declared, refuses every other text with a message naming the property and leaves all state unchanged, writes its state to a saved text and restores it on reload, and undoes and redoes each change."


def row_info(rid, test, kind, data):
    if kind == "vlayer":
        prop = data
        st = "Dino 8 keeps the %s setting (override of a layer's %s in one layout viewport) as the per-viewport override of the layer property %s, %s%s" % (
            FEATURE_NAME[prop], prop, prop, PROP_TEXT[prop], ": a layer shows its own value and a viewport an override of it; the override takes only values so declared, refuses every other text, an unknown viewport, layer or property with a message naming the property and leaves all state unchanged, is cleared back to the layer's own value, is written to a saved text and restored on reload, and is undone and redone with each change.")
        clauses = dict(CL_VL)
        if prop != "transparency":
            del clauses["c8"]
        op = "the layer property %s as a per-viewport override (%s)" % (prop, PROP_TEXT[prop])
        rest = "what the override does to drawing and plotting in the application (colour, line type and line weight resolution by the reference application, its layer properties palette and plot pipeline), and the reference application's own values, ranges and file format"
        scn = scen_vlayer(rid, prop)
    elif kind == "layouts":
        st = "Dino 8 keeps the collection of layouts as an ordered list that always starts with the layout Model: layouts are added at the end, removed, moved to a place from 1 to the last, counted and read in order, one of them is current (Model after removing the current one), Model cannot be removed, renamed or moved; the list is written to a saved text with its current layout, restored on reload, and every change is one undo step that can be redone."
        clauses = CL_LY
        op = "the ordered list of layout names headed by Model with add, remove, move, count, current layout, saved text and undo"
        rest = "layouts as drawings of paper space objects, the layout tabs of the application, the automation object and its events, and the reference application's own limits and messages"
        scn = scen_layouts(rid)
    elif kind == "layoutname":
        st = "Dino 8 keeps one layout as a name and a current-layout flag: a name holds 1 to 255 bytes after blanks around it are removed, no control character and none of the characters < > / \\ \" : ; ? * | , = `, is unique apart from letter case, is never Model for a layout other than the first, can be changed by renaming (also to its own name in other letters), and a layout is made current by a name matched without regard to letter case; every refusal names the layout and leaves the list unchanged, and each change is one undo step that can be redone."
        clauses = CL_LN
        op = "one layout as a checked name and the current layout flag"
        rest = "the layout's page setup, plot settings and paper space contents, the automation object and its properties, and the reference application's own name rules"
        scn = scen_layoutname(rid)
    elif kind == "pvadd":
        st = "Dino 8 adds a viewport to a layout sheet from a centre and a size on the sheet (centre within plus or minus 1000000, width and height above 0 up to 1000000, decimal numbers kept in ten significant digits): the new viewport gets the next number 1, 2, 3 (numbers are not given again), shows the model origin at scale 1:1 and is unlocked; a size or centre outside those limits is refused with a message naming the viewport and leaves everything unchanged; each add is one undo step that can be redone."
        clauses = CL_PA
        op = "adding a rectangle viewport on a sheet from a centre and a size, with numbering and undo"
        rest = "the command prompts and options (polygonal and object viewports, fit, 2, 3 and 4 viewport layouts), the automation method and its return object, and the reference application's own defaults"
        scn = scen_pvadd(rid)
    elif kind == "pvobj":
        st = "Dino 8 keeps a paper space viewport as a rectangle on the sheet (centre and size), a scale and the model point shown at its centre: a model point appears on the sheet at the centre plus (model point minus viewed point) times the scale factor, a sheet point is inside it within half the width and height of the centre (edges included), the viewed point is set with two decimal numbers within plus or minus 1000000, a viewport is removed by its number, an unknown number is refused with a message naming the viewport, and the whole viewport set is written to a saved text and restored on reload."
        clauses = CL_PO
        op = "a viewport on a sheet with the closed-form map from model to sheet, containment, the viewed point, removal and the saved text"
        rest = "drawing the model through the viewport, clipping, frozen layers and display settings of the viewport, the automation object and its properties, and the reference application's own definition of view centre and scale"
        scn = scen_pvobj(rid)
    elif kind == "pvscale":
        st = "Dino 8 sets the scale of a paper space viewport from a scale text A:B or A (meaning A:1), each part a decimal number above 0 up to 1000000 with blanks allowed around the parts, stored as the two numbers in ten significant digits joined by a colon; the scale factor is A divided by B and moves sheet points of model points accordingly; every other text is refused with a message naming the scale and leaves the scale unchanged; each change is one undo step that can be redone."
        clauses = CL_PS
        op = "the scale text of a viewport on a sheet (A:B), its canonical form, the factor A/B and undo"
        rest = "the status bar drop-down and its list of standard scales, the custom scale list editor, annotation scales, and the reference application's own scale names"
        scn = scen_pvscale(rid)
    elif kind == "pvlock":
        st = "Dino 8 lets a paper space viewport be locked and unlocked one by one: while locked, a change of its scale or of its viewed point is refused with a message saying it is locked and the viewport stays as it was, after unlocking both are accepted; the lock state is written to a saved text and restored on reload, locking and unlocking are undo steps, and a locked viewport can still be removed and used to map model points to the sheet."
        clauses = CL_PL
        op = "the lock of a viewport on a sheet that freezes its scale and viewed point"
        rest = "the status bar toggle, the lock option of the viewport properties and commands, locking of annotation scale and display, and the reference application's own messages"
        scn = scen_pvlock(rid)
    else:
        raise ValueError(kind)
    return st, clauses, op, rest, scn


def tolerance():
    return {"class": "EXACT", "threshold": "every result and refusal of each scripted step compared exactly as text; decimal numbers are printed with %.10g (ten significant digits); closed-form map and opacity results are the oracle's doubles printed the same way; both sides of every range, length and scale bound are offered"}


# Row 1291 is credited by another branch (status.viewport_scale_denominator); it is withdrawn from this batch. Its scale scenarios stay as an
# uncredited support test (no clause tag, not in the Register diff) because the scale code is relied on by the lock and viewport rows.
WITHDRAWN = {"D8-AUTOCAD-CENSUS-1291": "census86-support-scale"}


def build():
    reg = load_register()
    rows = []
    for idx, (rid, test, kind, data) in enumerate(ROWS):
        if rid in WITHDRAWN:
            st, clauses, op, rest, scn = row_info(WITHDRAWN[rid], test, kind, data)
            rows.append({"id": WITHDRAWN[rid], "withdrawn": True, "test": test, "kind": kind, "op": op, "clauses": clauses, "scenarios": scn})
            continue
        st, clauses, op, rest, scn = row_info(rid, test, kind, data)
        split = "D8-AUTOCAD-SPLITB-%d" % (SPLIT_BASE + idx)
        cl_ids = sorted({s.clause for s in scn})
        assert cl_ids == sorted(clauses), (rid, cl_ids, sorted(clauses))
        rows.append({"id": rid, "suffix": rid, "test": test, "kind": kind, "op": op, "statement": st, "clauses": clauses, "rest": rest, "scenarios": scn, "split": split,
                     "orig": reg[rid]["statement"],
                     "corpus": "fam_censuseightysix_tests.cpp: %d scripted scenarios of %s (%d steps), expected results from the Python models of gen_censuseightysix.py" % (len(scn), op, sum(len(s.steps) for s in scn))})
    return rows


def emit(rows):
    D = ["// GENERATED by tools/xo/family_harness/gen_censuseightysix.py - do not edit; regenerate with the script.",
         "// Scenario tables of the census86 family. Every expected value comes from the Python models named in the generator.",
         "#pragma once", "", "#include <vector>", "", '#include "../fam_censuseightysix_types.h"', "", "namespace fam_censuseightysix {", "",
         "inline const std::vector<Scenario> k_scenarios = {"]
    for r in rows:
        for s in r["scenarios"]:
            D.append("    {%s, %s, %s, {" % (cq(r["id"]), cq(s.clause), cq(s.label)))
            for st in s.steps:
                D.append("        {%s, %s, %s, %s, %s, %s}," % tuple(cq(x) for x in st))
            D.append("    }},")
    D.append("};")
    D.append("")
    D.append("}  // namespace fam_censuseightysix")
    T = ["// GENERATED by tools/xo/family_harness/gen_censuseightysix.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs the scenarios of its own clauses from data/fam_censuseightysix_data.h through fam_censuseightysix_support.h.",
         '#include "data/fam_censuseightysix_data.h"', '#include "fam_censuseightysix_support.h"', '#include "test_registry.h"', ""]
    for r in rows:
        T.append("D8_EXTRA_TEST(%s) {" % r["test"])
        if r.get("withdrawn"):
            T.append("  // support test: the scale scenarios of a withdrawn row, not credited")
            for cl in sorted(r["clauses"]):
                T.append('  fam_censuseightysix::CheckClause("%s", "%s");' % (r["id"], cl))
            T.append("}")
            T.append("")
            continue
        for cl in sorted(r["clauses"]):
            T.append("  // clause: %s %s" % (r["id"], cl))
            T.append('  fam_censuseightysix::CheckClause("%s", "%s");' % (r["id"], cl))
        T.append("}")
        T.append("")
    return "\n".join(D), "\n".join(T)


def rows_json(rows):
    out = []
    for r in rows:
        if r.get("withdrawn"):
            continue
        notes = "P2 census86 2026-12-31: test extra::%s in dino8-kernel/tests/extra/fam_censuseightysix_tests.cpp, scenario tables from tools/xo/family_harness/gen_censuseightysix.py (oracle: Python models of the typed property grammars, the name rule, a snapshot journal and the closed forms sheet = centre + (model - viewed) * scale and opacity = 1 - transparency / 100); clauses %s all asserted; narrowed to %s, remainder in open row %s" % (
            r["test"], ", ".join(sorted(r["clauses"])), r["op"], r["split"])
        out.append({"id": r["id"], "split_id": r["split"], "test": "extra::" + r["test"], "program": "autocad", "op": r["op"], "statement": r["statement"], "corpus": r["corpus"],
                    "tolerance": tolerance(), "clauses": [{"id": c, "text": r["clauses"][c]} for c in sorted(r["clauses"])], "rest": r["rest"], "notes": notes})
    return out


def main():
    rows = build()
    data, tests = emit(rows)
    outs = {
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censuseightysix_data.h"): data + "\n",
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censuseightysix_tests.cpp"): tests + "\n",
        os.path.join(ROOT, "tools", "xo", "family_harness", "censuseightysix_rows.json"): json.dumps(rows_json(rows), indent=1, ensure_ascii=False) + "\n",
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
    print("rows", len(rows), "scenarios", sum(len(r["scenarios"]) for r in rows), "steps", sum(len(s.steps) for r in rows for s in r["scenarios"]))
    sys.exit(bad)


if __name__ == "__main__":
    main()
