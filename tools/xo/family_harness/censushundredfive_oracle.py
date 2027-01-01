#!/usr/bin/env python3
"""Independent model of the census105 command table (written from the table in gen_censushundredfive.py, not from the C++ header).

Exact rational arithmetic (fractions.Fraction); items are dicts; a refusal can never change anything because every command works on a copy that is kept
only when the command is accepted. Number text uses Python's own repr of the float value. Python 3.9 compatible, standard library only.
"""
import copy
import re
from fractions import Fraction as Fr

INT = re.compile(r"-?[0-9]{1,9}\Z")
AXIS = {"red": 0, "green": 1, "blue": 2}

# command -> (min args, max args or None, recorded)
TABLE = {
    "add_group": (6, 6, 1), "add_component": (6, 6, 1), "add_face": (5, 5, 1), "select": (1, None, 0),
    "flip_group_red": (0, 0, 1), "flip_group_green": (0, 0, 1), "flip_group_blue": (0, 0, 1),
    "flip_component_red": (0, 0, 1), "flip_component_green": (0, 0, 1), "flip_component_blue": (0, 0, 1),
    "move": (3, 3, 1), "rotate_z": (3, 3, 1),
    "pushpull": (2, 2, 1), "pushpull_keep": (2, 2, 1), "pushpull_repeat": (1, 1, 1), "offset": (2, 2, 1), "offset_repeat": (1, 1, 1),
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
    return abs(v) <= 10 ** 10 and (v * 64).denominator == 1


class Board:
    def __init__(self):
        self.d = {"items": [], "sel": [], "next": 1, "pp": None, "off": None}
        self.undo, self.redo = [], []

    def dump(self):
        out = ["items %d" % len(self.d["items"])]
        for it in self.d["items"]:
            k, b = it["kind"], it["box"]
            parts = ["%d" % it["id"], k]
            if k in ("group", "component"):
                parts += ["box"] + [num(x) for x in b] + ["m"] + [num(x) for row in it["m"] for x in row]
            elif k == "face":
                parts += [num(b[0]), num(b[1]), num(b[3]), num(b[4]), "z", num(b[2])]
            else:
                parts += ["box"] + [num(x) for x in b] + ["vol", num((b[3] - b[0]) * (b[4] - b[1]) * (b[5] - b[2]))]
            out.append(" ".join(parts))
        out.append(("selection " + " ".join(str(i) for i in self.d["sel"])) if self.d["sel"] else "selection")
        out.append("last pushpull %s offset %s" % ("none" if self.d["pp"] is None else self.d["pp"], "none" if self.d["off"] is None else self.d["off"]))
        return "\n".join(out) + "\n"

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
            return True, cmd + ": done"
        if cmd not in TABLE:
            return False, cmd + ": unknown command"
        lo, hi, rec = TABLE[cmd]
        if len(args) < lo or (hi is not None and len(args) > hi):
            return False, "%s: expects %s%d arguments" % (cmd, "at least " if hi is None else "", lo)
        before = copy.deepcopy(self.d)
        try:
            self.exec(cmd, args)
        except Refused as e:
            self.d = before
            return False, "%s: %s" % (cmd, e)
        if rec:
            self.undo.append(before)
            self.redo = []
        return True, cmd + ": done"

    def ints(self, args, first, count):
        vals = []
        for k in range(count):
            if not INT.match(args[first + k]):
                raise Refused("argument %d is not a whole number of at most 9 digits" % (first + k + 1))
            vals.append(Fr(int(args[first + k])))
        return vals

    def item(self, ident, kind=None):
        for it in self.d["items"]:
            if it["id"] == ident:
                if kind and it["kind"] != kind:
                    raise Refused("item %d is not a %s" % (ident, kind))
                return it
        raise Refused("no item with number %d" % ident)

    def new(self, kind, **kw):
        it = {"id": self.d["next"], "kind": kind}
        it.update(kw)
        self.d["next"] += 1
        self.d["items"].append(it)
        return it

    def exec(self, cmd, a):
        d = self.d
        if cmd in ("add_group", "add_component"):
            v = self.ints(a, 0, 6)
            if not all(v[i] < v[i + 3] for i in range(3)):
                raise Refused("the corner values must satisfy first < second on every axis")
            self.new(cmd[4:], box=v, m=[[Fr(int(i == j)) for j in range(3)] + [Fr(0)] for i in range(3)])
        elif cmd == "add_face":
            v = self.ints(a, 0, 5)
            if not (v[0] < v[2] and v[1] < v[3]):
                raise Refused("the corner values must satisfy first < second on every axis")
            self.new("face", box=[v[0], v[1], v[4], v[2], v[3], Fr(0)])
        elif cmd == "select":
            ids = []
            for k in range(len(a)):
                (x,) = self.ints(a, k, 1)
                self.item(int(x))
                ids.append(int(x))
            d["sel"] = sorted(set(ids))
        elif cmd in ("move", "rotate_z") or cmd.startswith("flip_"):
            flip = cmd.startswith("flip_")
            if not flip:
                v = self.ints(a, 0, 3)
            if not d["sel"]:
                raise Refused("nothing is selected")
            its = [self.item(i) for i in d["sel"]]
            for it in its:
                if flip and it["kind"] != cmd.split("_")[1]:
                    raise Refused("the selection holds an item that is not a " + cmd.split("_")[1])
                if not flip and it["kind"] not in ("group", "component"):
                    raise Refused("the selection holds an item that is not a group or a component")
            for it in its:
                m = it["m"]
                if cmd == "move":
                    if v == [0, 0, 0]:
                        raise Refused("nothing would change")
                    for r in range(3):
                        m[r][3] += v[r]
                elif cmd == "rotate_z":
                    q = int(v[0]) % 4
                    if q == 0:
                        raise Refused("nothing would change")
                    for c in range(4):
                        x, y = m[0][c], m[1][c]
                        if c == 3:
                            x, y = x - v[1], y - v[2]
                        for _ in range(q):
                            x, y = -y, x
                        if c == 3:
                            x, y = x + v[1], y + v[2]
                        m[0][c], m[1][c] = x, y
                else:
                    ax = AXIS[cmd.split("_")[2]]
                    c = (it["box"][ax] + it["box"][ax + 3]) / 2
                    for r in range(3):
                        m[r][3] += 2 * c * m[r][ax]
                        m[r][ax] = -m[r][ax]
                if not all(fine(x) for row in m for x in row):
                    raise Refused("the result is out of range")
        else:
            rep = cmd.endswith("_repeat")
            push = cmd.startswith("p")
            v = self.ints(a, 0, 1 if rep else 2)
            f = self.item(int(v[0]), "face")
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
                    ids = {i["id"] for i in d["items"]}
                    d["sel"] = [i for i in d["sel"] if i in ids]
                d["pp"] = int(dist)
            else:
                if b[0] - dist >= b[3] + dist or b[1] - dist >= b[4] + dist:
                    raise Refused("the offset face would have no area")
                self.new("face", box=[b[0] - dist, b[1] - dist, b[2], b[3] + dist, b[4] + dist, Fr(0)])
                d["off"] = int(dist)
