#!/usr/bin/env python3
"""Independent model of the census105 command table (written from the table in gen_censushundredfive.py, not from the C++ header).

Exact rational arithmetic (fractions.Fraction); items are dicts; every command is a pure function of the previous state, so a refusal can never change
anything. Number text uses Python's own repr of the float value. Python 3.9 compatible, standard library only.
"""
import copy
import re
from fractions import Fraction as Fr

NAME = re.compile(r"[A-Za-z0-9_-]{1,32}\Z")
INT = re.compile(r"-?[0-9]{1,9}\Z")
KINDS_FLIP = {"red": 0, "green": 1, "blue": 2}

# command -> (min args, max args or None, recorded)
TABLE = {
    "add_rect": (5, 5, 1), "add_group": (6, 6, 1), "add_component": (6, 6, 1), "add_face": (5, 5, 1), "add_edge": (6, 6, 1), "add_section": (4, 4, 1),
    "layer_add": (1, 1, 1), "layer_delete": (1, 1, 1), "select": (1, None, 0), "select_toggle": (1, None, 0),
    "bring_to_front": (0, 0, 1), "bring_forward": (0, 0, 1), "send_backward": (0, 0, 1), "send_to_back": (0, 0, 1), "flip_h": (0, 0, 1), "flip_v": (0, 0, 1),
    "align_left": (0, 0, 1), "align_right": (0, 0, 1), "align_top": (0, 0, 1), "align_bottom": (0, 0, 1), "align_hcenter": (0, 0, 1), "align_vcenter": (0, 0, 1),
    "move_to_layer": (1, 1, 1), "erase": (0, 0, 1),
    "flip_group_red": (0, 0, 1), "flip_group_green": (0, 0, 1), "flip_group_blue": (0, 0, 1),
    "flip_component_red": (0, 0, 1), "flip_component_green": (0, 0, 1), "flip_component_blue": (0, 0, 1),
    "copy_toggle": (0, 0, 0), "uniform_toggle": (0, 0, 0), "move": (3, 3, 1), "rotate_z": (3, 3, 1), "scale_grip": (2, 2, 1),
    "pushpull": (2, 2, 1), "pushpull_keep": (2, 2, 1), "pushpull_repeat": (1, 1, 1), "offset": (2, 2, 1), "offset_repeat": (1, 1, 1),
    "erase_hide": (1, 1, 1), "erase_soften": (1, 1, 1), "section_reverse": (1, 1, 1), "section_side": (4, 4, 0),
    "axes_move": (3, 3, 1), "texture_rotate": (2, 2, 1), "texture_move": (3, 3, 1), "texture_reset": (1, 1, 1),
    "edit_open": (1, 1, 0), "edit_close": (0, 0, 0),
}


class Refused(Exception):
    pass


def num(v):
    """text of an exact value that is a multiple of 1/64"""
    f = float(v)
    assert Fr(f) == Fr(v), v
    if f == int(f):
        return str(int(f))
    return repr(f)


def fine(v):
    return abs(v) <= 10 ** 12 and (v * 64).denominator == 1


class Board:
    def __init__(self):
        self.d = {"items": [], "layers": ["Default"], "sel": [], "next": 1, "axes": [Fr(0)] * 3, "pp": None, "off": None}
        self.undo, self.redo = [], []
        self.copy = False
        self.uniform = False
        self.ctx = []

    # ----------------------------------------------------------------------------------------------------------- text of the state
    def dump(self):
        out = ["items %d" % len(self.d["items"])]
        for it in self.d["items"]:
            k = it["kind"]
            parts = ["%d" % it["id"], k]
            b = it.get("box")
            if k == "rect":
                parts += [it["layer"], num(b[0]), num(b[1]), num(b[3]), num(b[4]), "fh=%d" % it["fh"], "fv=%d" % it["fv"]]
            elif k in ("group", "component"):
                parts += ["box"] + [num(x) for x in b] + ["m"] + [num(x) for row in it["m"] for x in row]
            elif k == "face":
                parts += [num(b[0]), num(b[1]), num(b[3]), num(b[4]), "z", num(b[2]), "tex", str(it["tex"]), num(it["tx"]), num(it["ty"])]
            elif k == "solid":
                parts += ["box"] + [num(x) for x in b] + ["vol", num((b[3] - b[0]) * (b[4] - b[1]) * (b[5] - b[2]))]
            elif k == "edge":
                parts += [num(x) for x in b] + ["soft=%d" % it["soft"]]
            elif k == "section":
                parts += [num(x) for x in it["plane"]] + ["side", str(it["side"])]
            parts.append("hidden=%d" % it["hidden"])
            out.append(" ".join(parts))
        out.append("layers " + " ".join(self.d["layers"]))
        out.append(("selection " + " ".join(str(i) for i in self.d["sel"])).rstrip(" ") if self.d["sel"] else "selection")
        out.append("axes " + " ".join(num(x) for x in self.d["axes"]))
        out.append("last pushpull %s offset %s" % ("none" if self.d["pp"] is None else self.d["pp"], "none" if self.d["off"] is None else self.d["off"]))
        out.append("modes copy=%d uniform=%d" % (self.copy, self.uniform))
        out.append("context " + (" ".join(str(i) for i in self.ctx) if self.ctx else "root"))
        return "\n".join(out) + "\n"

    # ----------------------------------------------------------------------------------------------------------- running a line
    def run(self, line):
        words = line.split(" ")
        if any(w == "" for w in words):
            return False, "malformed line: words must be separated by single spaces"
        cmd, args = words[0], words[1:]
        if cmd in ("undo", "redo"):
            if args:
                return False, cmd + ": expects 0 arguments"
            src, dst = (self.undo, self.redo) if cmd == "undo" else (self.redo, self.undo)
            if not src:
                return False, "%s: nothing to %s" % (cmd, cmd)
            dst.append(copy.deepcopy(self.d))
            self.d = src.pop()
            self.drop_ctx()
            return True, cmd + ": done"
        if cmd not in TABLE:
            return False, cmd + ": unknown command"
        lo, hi, rec = TABLE[cmd]
        if len(args) < lo or (hi is not None and len(args) > hi):
            return False, "%s: expects %s%d arguments" % (cmd, "at least " if hi is None else "", lo)
        before = copy.deepcopy(self.d)
        try:
            msg = self.exec(cmd, args)
        except Refused as e:
            self.d = before
            return False, "%s: %s" % (cmd, e)
        if rec:
            self.undo.append(before)
            self.redo = []
        self.drop_ctx()
        return True, msg if msg else cmd + ": done"

    def drop_ctx(self):
        ids = {it["id"] for it in self.d["items"]}
        self.ctx = [i for i in self.ctx if i in ids]

    # ----------------------------------------------------------------------------------------------------------- helpers
    def ints(self, cmd, args, first, count):
        vals = []
        for k in range(count):
            if not INT.match(args[first + k]):
                raise Refused("argument %d is not a whole number of at most 9 digits" % (first + k + 1))
            vals.append(Fr(int(args[first + k])))
        return vals

    def name(self, args, k):
        if not NAME.match(args[k]):
            raise Refused("argument %d is not a name of 1 to 32 characters from letters, digits, '_' and '-'" % (k + 1))
        return args[k]

    def item(self, ident, kind=None, what=""):
        for it in self.d["items"]:
            if it["id"] == ident and ident >= 1:
                if kind and it["kind"] != kind:
                    raise Refused("item %d is not %s" % (ident, what))
                return it
        raise Refused("no item with number %d" % ident)

    def new(self, kind, **kw):
        it = {"id": self.d["next"], "kind": kind, "hidden": 0}
        it.update(kw)
        self.d["next"] += 1
        self.d["items"].append(it)
        return it

    def selected(self, kinds, what):
        if not self.d["sel"]:
            raise Refused("nothing is selected")
        its = [self.item(i) for i in self.d["sel"]]
        for it in its:
            if it["kind"] not in kinds:
                raise Refused("the selection holds an item that is not " + what)
        return its

    def prune(self):
        ids = {it["id"] for it in self.d["items"]}
        self.d["sel"] = [i for i in self.d["sel"] if i in ids]

    # ----------------------------------------------------------------------------------------------------------- commands
    def exec(self, cmd, a):
        d = self.d
        if cmd == "layer_add":
            n = self.name(a, 0)
            if n in d["layers"]:
                raise Refused("a layer named %s exists" % n)
            d["layers"].append(n)
        elif cmd == "add_rect":
            n = self.name(a, 0)
            v = self.ints(cmd, a, 1, 4)
            if n not in d["layers"]:
                raise Refused("no layer named " + n)
            if not (v[0] < v[2] and v[1] < v[3]):
                raise Refused("the corner values must satisfy first < second on every axis")
            self.new("rect", layer=n, box=[v[0], v[1], Fr(0), v[2], v[3], Fr(0)], fh=0, fv=0)
        elif cmd in ("add_group", "add_component"):
            v = self.ints(cmd, a, 0, 6)
            if not all(v[i] < v[i + 3] for i in range(3)):
                raise Refused("the corner values must satisfy first < second on every axis")
            self.new(cmd[4:], box=v, m=[[Fr(int(i == j)) for j in range(3)] + [Fr(0)] for i in range(3)])
        elif cmd == "add_face":
            v = self.ints(cmd, a, 0, 5)
            if not (v[0] < v[2] and v[1] < v[3]):
                raise Refused("the corner values must satisfy first < second on every axis")
            self.new("face", box=[v[0], v[1], v[4], v[2], v[3], Fr(0)], tex=0, tx=Fr(0), ty=Fr(0))
        elif cmd == "add_edge":
            v = self.ints(cmd, a, 0, 6)
            if v[:3] == v[3:]:
                raise Refused("the two points are the same")
            self.new("edge", box=v, soft=0)
        elif cmd == "add_section":
            v = self.ints(cmd, a, 0, 4)
            if v[:3] == [0, 0, 0]:
                raise Refused("the plane normal is the zero vector")
            self.new("section", plane=v, side=1)
        elif cmd in ("select", "select_toggle"):
            ids = []
            for k in range(len(a)):
                (x,) = self.ints(cmd, a, k, 1)
                self.item(int(x))
                ids.append(int(x))
            ids = sorted(set(ids))
            if cmd == "select":
                d["sel"] = ids
            else:
                d["sel"] = sorted(set(d["sel"]) ^ set(ids))
        elif cmd in ("bring_to_front", "bring_forward", "send_backward", "send_to_back"):
            self.selected(("rect",), "a rectangle")
            sel = set(d["sel"])
            old = [it["id"] for it in d["items"]]
            for layer in d["layers"]:
                slots = [i for i, it in enumerate(d["items"]) if it["kind"] == "rect" and it["layer"] == layer]
                seq = [d["items"][i] for i in slots]
                flags = [it["id"] in sel for it in seq]
                if cmd == "bring_to_front":
                    seq = [s for s, f in zip(seq, flags) if not f] + [s for s, f in zip(seq, flags) if f]
                elif cmd == "send_to_back":
                    seq = [s for s, f in zip(seq, flags) if f] + [s for s, f in zip(seq, flags) if not f]
                elif cmd == "bring_forward":
                    # repeat: any selected item directly below an unselected one swaps up, scanning from the top; one pass
                    for i in range(len(seq) - 1, 0, -1):
                        if seq[i - 1]["id"] in sel and seq[i]["id"] not in sel:
                            seq[i - 1], seq[i] = seq[i], seq[i - 1]
                else:
                    for i in range(1, len(seq)):
                        if seq[i]["id"] in sel and seq[i - 1]["id"] not in sel:
                            seq[i - 1], seq[i] = seq[i], seq[i - 1]
                for s, it in zip(slots, seq):
                    d["items"][s] = it
            if [it["id"] for it in d["items"]] == old:
                raise Refused("nothing would change")
        elif cmd.startswith("align_") or cmd in ("flip_h", "flip_v"):
            its = self.selected(("rect",), "a rectangle")
            flip = cmd.startswith("flip")
            if not flip and len(its) < 2:
                raise Refused("at least two items must be selected")
            horiz = cmd in ("flip_h", "align_left", "align_right", "align_hcenter")
            lo, hi = (0, 3) if horiz else (1, 4)
            mn, mx = min(i["box"][lo] for i in its), max(i["box"][hi] for i in its)
            moved = False
            for it in its:
                b = it["box"]
                if flip:
                    b[lo], b[hi] = mn + mx - b[hi], mn + mx - b[lo]
                    it["fh" if horiz else "fv"] ^= 1
                    moved = True
                    continue
                kind = cmd[6:]
                if kind in ("left", "bottom"):
                    s = mn - b[lo]
                elif kind in ("right", "top"):
                    s = mx - b[hi]
                else:
                    s = (mn + mx) / 2 - (b[lo] + b[hi]) / 2
                moved = moved or s != 0
                b[lo] += s
                b[hi] += s
            if not moved:
                raise Refused("nothing would change")
        elif cmd == "move_to_layer":
            n = self.name(a, 0)
            its = self.selected(("rect",), "a rectangle")
            if n not in d["layers"]:
                raise Refused("no layer named " + n)
            if all(i["layer"] == n for i in its):
                raise Refused("nothing would change")
            sel = set(d["sel"])
            rest = [i for i in d["items"] if i["id"] not in sel]
            moved = [dict(i, layer=n) for i in d["items"] if i["id"] in sel]
            pos = len(rest)
            for idx, it in enumerate(rest):
                if it["kind"] == "rect" and it["layer"] == n:
                    pos = idx + 1
            d["items"] = rest[:pos] + moved + rest[pos:]
        elif cmd == "layer_delete":
            n = self.name(a, 0)
            if n not in d["layers"]:
                raise Refused("no layer named " + n)
            if len(d["layers"]) == 1:
                raise Refused("the only layer cannot be deleted")
            d["layers"].remove(n)
            d["items"] = [i for i in d["items"] if not (i["kind"] == "rect" and i["layer"] == n)]
            self.prune()
        elif cmd == "erase":
            if not d["sel"]:
                raise Refused("nothing is selected")
            d["items"] = [i for i in d["items"] if i["id"] not in d["sel"]]
            d["sel"] = []
        elif cmd.startswith("flip_group_") or cmd.startswith("flip_component_"):
            kind, colour = cmd.split("_")[1], cmd.split("_")[2]
            ax = KINDS_FLIP[colour]
            its = self.selected((kind,), "a " + kind)
            for it in its:
                c = (it["box"][ax] + it["box"][ax + 3]) / 2
                for r in range(3):
                    it["m"][r][3] += 2 * c * it["m"][r][ax]
                    it["m"][r][ax] = -it["m"][r][ax]
                if not all(fine(x) for row in it["m"] for x in row):
                    raise Refused("the result is out of range")
        elif cmd == "copy_toggle":
            self.copy = not self.copy
        elif cmd == "uniform_toggle":
            self.uniform = not self.uniform
        elif cmd in ("move", "rotate_z", "scale_grip"):
            if cmd == "scale_grip":
                if a[0] not in ("x", "y", "z"):
                    raise Refused("argument 1 is not x, y or z")
                ax = "xyz".index(a[0])
                m = re.match(r"([0-9]{1,9})(?:/([0-9]{1,9}))?\Z", a[1])
                ok = bool(m) and 1 <= int(m.group(1)) <= 999 and (m.group(2) is None or int(m.group(2)) in (1, 2, 4, 8))
                if not ok:
                    raise Refused("argument 2 is not a factor n or n/d with n from 1 to 999 and d one of 1, 2, 4, 8")
                f = Fr(int(m.group(1)), int(m.group(2) or 1))
            else:
                v = self.ints(cmd, a, 0, 3)
            its = self.selected(("group", "component"), "a group or a component")
            outs = []
            for src in its:
                it = copy.deepcopy(src)
                if cmd == "move":
                    if v == [0, 0, 0]:
                        raise Refused("nothing would change")
                    for r in range(3):
                        it["m"][r][3] += v[r]
                elif cmd == "rotate_z":
                    q = int(v[0]) % 4
                    if q == 0:
                        raise Refused("nothing would change")
                    px, py = v[1], v[2]
                    for c in range(4):
                        x, y = it["m"][0][c], it["m"][1][c]
                        if c == 3:
                            x, y = x - px, y - py
                        for _ in range(q):
                            x, y = -y, x
                        if c == 3:
                            x, y = x + px, y + py
                        it["m"][0][c], it["m"][1][c] = x, y
                else:
                    if f == 1:
                        raise Refused("nothing would change")
                    for j in range(3):
                        if self.uniform or j == ax:
                            c = (it["box"][j] + it["box"][j + 3]) / 2
                            for r in range(3):
                                it["m"][r][3] += it["m"][r][j] * c * (1 - f)
                                it["m"][r][j] *= f
                if not all(fine(x) for row in it["m"] for x in row):
                    raise Refused("the result is out of range")
                outs.append(it)
            if self.copy and cmd != "scale_grip":
                d["sel"] = []
                for it in outs:
                    it["id"] = d["next"]
                    d["next"] += 1
                    d["items"].append(it)
                    d["sel"].append(it["id"])
            else:
                for it in outs:
                    for k, old in enumerate(d["items"]):
                        if old["id"] == it["id"]:
                            d["items"][k] = it
        elif cmd in ("pushpull", "pushpull_keep", "pushpull_repeat", "offset", "offset_repeat"):
            rep = cmd.endswith("_repeat")
            push = cmd.startswith("p")
            v = self.ints(cmd, a, 0, 1 if rep else 2)
            f = self.item(int(v[0]), "face", "a face")
            if rep:
                last = d["pp"] if push else d["off"]
                if last is None:
                    raise Refused("no distance has been used yet")
                dist = Fr(last)
            else:
                dist = v[1]
            if dist == 0:
                raise Refused("the distance is zero")
            b = f["box"]
            if push:
                z0, z1 = sorted([b[2], b[2] + dist])
                self.new("solid", box=[b[0], b[1], z0, b[3], b[4], z1])
                if cmd != "pushpull_keep":
                    d["items"] = [i for i in d["items"] if i["id"] != f["id"]]
                    self.prune()
                d["pp"] = int(dist)
            else:
                if b[0] - dist >= b[3] + dist or b[1] - dist >= b[4] + dist:
                    raise Refused("the offset face would have no area")
                self.new("face", box=[b[0] - dist, b[1] - dist, b[2], b[3] + dist, b[4] + dist, Fr(0)], tex=0, tx=Fr(0), ty=Fr(0))
                d["off"] = int(dist)
        elif cmd in ("texture_rotate", "texture_move", "texture_reset"):
            v = self.ints(cmd, a, 0, {"texture_reset": 1, "texture_rotate": 2, "texture_move": 3}[cmd])
            f = self.item(int(v[0]), "face", "a face")
            if cmd == "texture_rotate":
                if v[1] not in (90, 180, 270):
                    raise Refused("the angle must be 90, 180 or 270")
                f["tex"] = (f["tex"] + int(v[1])) % 360
            elif cmd == "texture_move":
                f["tx"] += v[1]
                f["ty"] += v[2]
                if not (fine(f["tx"]) and fine(f["ty"])):
                    raise Refused("the result is out of range")
            else:
                if f["tex"] == 0 and f["tx"] == 0 and f["ty"] == 0:
                    raise Refused("nothing would change")
                f["tex"], f["tx"], f["ty"] = 0, Fr(0), Fr(0)
        elif cmd in ("erase_hide", "erase_soften"):
            (x,) = self.ints(cmd, a, 0, 1)
            it = self.item(int(x), "edge" if cmd == "erase_soften" else None, "an edge")
            key = "soft" if cmd == "erase_soften" else "hidden"
            if it[key]:
                raise Refused("item %d is already %s" % (int(x), "soft" if key == "soft" else "hidden"))
            it[key] = 1
        elif cmd in ("section_reverse", "section_side"):
            v = self.ints(cmd, a, 0, 4 if cmd == "section_side" else 1)
            it = self.item(int(v[0]), "section", "a section plane")
            if cmd == "section_reverse":
                it["side"] = -it["side"]
            else:
                p = it["plane"]
                s = it["side"] * (p[0] * v[1] + p[1] * v[2] + p[2] * v[3] - p[3])
                return "%s: %s" % (cmd, "cut" if s > 0 else ("kept" if s < 0 else "on"))
        elif cmd == "axes_move":
            v = self.ints(cmd, a, 0, 3)
            if v == [0, 0, 0]:
                raise Refused("nothing would change")
            d["axes"] = [d["axes"][i] + v[i] for i in range(3)]
        elif cmd == "edit_open":
            (x,) = self.ints(cmd, a, 0, 1)
            ident = int(x)
            it = None
            for cand in d["items"]:
                if cand["id"] == ident and ident >= 1:
                    it = cand
            if it is None:
                raise Refused("no item with number %d" % ident)
            if it["kind"] not in ("group", "component"):
                raise Refused("item %d is not a group or a component" % ident)
            if ident in self.ctx:
                raise Refused("item %d is already open" % ident)
            self.ctx.append(ident)
        elif cmd == "edit_close":
            if not self.ctx:
                raise Refused("no group or component is open")
            self.ctx.pop()
        else:
            raise AssertionError(cmd)
        return None
