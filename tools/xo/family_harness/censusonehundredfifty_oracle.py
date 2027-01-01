#!/usr/bin/env python3
"""Independent model of the census150 family (modelling edit commands with undo).

Written from the command table in gen_censusonehundredfifty.py and from public mathematics only: polygon areas by a fan of triangles from the first node,
quarter turns by multiplication with the complex unit 1j, scaling with exact fractions, reflection by the formula p' = 2c - p. It shares no code with the C++.
"""
import copy
from fractions import Fraction

LIMIT = 99999
NAME_CHARS = set("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")
MAX_TRAYS = 8
MAX_LAYERS = 8


def fan_area2(pts):
    total = 0
    x0, y0 = pts[0]
    for i in range(1, len(pts) - 1):
        ax, ay = pts[i][0] - x0, pts[i][1] - y0
        bx, by = pts[i + 1][0] - x0, pts[i + 1][1] - y0
        total += ax * by - ay * bx
    return total


def to_int(tok):
    body = tok[1:] if tok.startswith("-") else tok
    if not body or len(body) > 9 or not all(c in "0123456789" for c in body):
        return None
    return int(tok)


def good_name(n):
    return 0 < len(n) <= 32 and all(c in NAME_CHARS for c in n)


def inr(*vals):
    return all(-LIMIT <= v <= LIMIT for v in vals)


def csv3(p):
    return "%d,%d,%d" % tuple(p)


def new_state():
    return {"ents": [], "layers": ["Layer0"], "trays": [], "axes": (0, 0, 0), "cursor": (0, 0, 0), "last_pp": 0, "next": 1}


def vol2(e):
    return abs(fan_area2(e["v"])) * (e["z1"] - e["z0"])


def dump_state(st):
    out = []
    for e in st["ents"]:
        z = "z=%d,%d" % (e["z0"], e["z1"]) if e["solid"] else "z=%d" % e["z0"]
        line = "%s %d layer=%s hidden=%d comp=%s %s v=%s origin=%s area2=%d" % (
            "solid" if e["solid"] else "face", e["id"], e["layer"], 1 if e["hidden"] else 0, e["comp"] or "-", z,
            ";".join("%d,%d" % q for q in e["v"]), csv3(e["org"]), fan_area2(e["v"]))
        if e["solid"]:
            line += " vol2=%d" % vol2(e)
        out.append(line)
    out.append("layers " + (",".join(st["layers"]) or "-"))
    out.append("trays " + (",".join(st["trays"]) or "-"))
    out.append("axes " + csv3(st["axes"]))
    out.append("cursor " + csv3(st["cursor"]))
    out.append("last_pp %d" % st["last_pp"])
    return "\n".join(out) + "\n"


def ent_ok(e):
    return all(inr(p[0], p[1]) for p in e["v"]) and inr(e["z0"], e["z1"], *e["org"])


class Model:
    def __init__(self):
        self.st = new_state()
        self.sel = []
        self.undo = []   # (state before, label)
        self.redo = []

    def dump(self):
        return dump_state(self.st) + "selection " + (",".join(str(i) for i in self.sel) or "-") + "\n"

    def find(self, i):
        for e in self.st["ents"]:
            if e["id"] == i:
                return e
        return None

    def record(self, label):
        self.undo.append((copy.deepcopy(self.st), label))
        self.redo = []

    def prune(self):
        self.sel = [i for i in self.sel if self.find(i)]

    def run(self, line):
        w = line.split(" ")
        cmd = w[0]
        if cmd == "":
            return False, "(empty): empty command"
        if any(t == "" for t in w):
            return False, cmd + ": empty word"
        a = w[1:]
        f = getattr(self, "c_" + cmd, None) if cmd.replace("_", "").isalpha() and cmd.islower() or "_" in cmd else None
        if f is None or cmd.startswith("_"):
            return False, cmd + ": unknown command"
        ok, text = f(cmd, a)
        return ok, cmd + ": " + text

    # ---------------------------------------------------------------- helpers
    def nums(self, a):
        out = []
        for t in a:
            v = to_int(t)
            if v is None:
                return None
            out.append(v)
        return out

    def c_face_new(self, cmd, a):
        if len(a) < 7 or len(a) > 17 or len(a) % 2 == 0:
            return False, "needs a height and 3 to 8 nodes"
        n = self.nums(a)
        if n is None:
            return False, "bad number"
        if not inr(*n):
            return False, "coordinate out of range"
        pts = [(n[i], n[i + 1]) for i in range(1, len(n), 2)]
        if fan_area2(pts) == 0:
            return False, "the face has no area"
        e = {"id": self.st["next"], "solid": False, "v": pts, "z0": n[0], "z1": n[0], "layer": "Layer0", "hidden": False, "comp": "",
             "org": (min(p[0] for p in pts), min(p[1] for p in pts), n[0])}
        self.record(cmd)
        self.st["next"] += 1
        self.st["ents"].append(e)
        return True, "face %d area2 %d" % (e["id"], fan_area2(pts))

    def c_select(self, cmd, a):
        if not a:
            return False, "needs entity numbers or none"
        if a == ["none"]:
            self.sel = []
            return True, "0"
        n = self.nums(a)
        if n is None:
            return False, "bad number"
        for i, v in enumerate(n):
            if not self.find(v):
                return False, "no such entity"
            if v in n[:i]:
                return False, "entity listed twice"
        self.sel = list(n)
        return True, str(len(n))

    def xform(self, cmd, a, want):
        if len(a) != want:
            return None, False, "needs %d words" % want
        return True, None, None

    def c_move(self, cmd, a):
        if len(a) != 3:
            return False, "needs 3 words"
        n = self.nums(a)
        if n is None:
            return False, "bad number"
        if not self.sel:
            return False, "nothing is selected"
        if n == [0, 0, 0]:
            return False, "no movement"
        return self.apply(cmd, Fraction(1), 0, (0, 0), (0, 0, 0), tuple(n), "changed")

    def c_rotate(self, cmd, a):
        if len(a) != 3:
            return False, "needs 3 words"
        n = self.nums(a)
        if n is None:
            return False, "bad number"
        if not self.sel:
            return False, "nothing is selected"
        if n[0] not in (1, 2, 3):
            return False, "the turn must be 1, 2 or 3 quarter turns"
        return self.apply(cmd, Fraction(1), n[0], (n[1], n[2]), (0, 0, 0), (0, 0, 0), "changed")

    def c_scale(self, cmd, a):
        if len(a) != 5:
            return False, "needs 5 words"
        n = self.nums(a)
        if n is None:
            return False, "bad number"
        if not self.sel:
            return False, "nothing is selected"
        if not (1 <= n[0] <= 9999 and 1 <= n[1] <= 9999):
            return False, "the factor parts must be 1 to 9999"
        if n[0] == n[1]:
            return False, "no change of size"
        return self.apply(cmd, Fraction(n[0], n[1]), 0, (0, 0), tuple(n[2:5]), (0, 0, 0), "changed")

    def c_transform(self, cmd, a):
        if len(a) != 6:
            return False, "needs 6 words"
        n = self.nums(a)
        if n is None:
            return False, "bad number"
        if not self.sel:
            return False, "nothing is selected"
        if not (1 <= n[0] <= 9999 and 1 <= n[1] <= 9999):
            return False, "the factor parts must be 1 to 9999"
        if not 0 <= n[2] <= 3:
            return False, "the turn must be 0 to 3 quarter turns"
        if n[0] == n[1] and n[2] == 0 and n[3:] == [0, 0, 0]:
            return False, "no change"
        return self.apply(cmd, Fraction(n[0], n[1]), n[2], (0, 0), (0, 0, 0), tuple(n[3:6]), "changed")

    def apply(self, cmd, k, q, pivot, centre, shift, word):
        new = copy.deepcopy(self.st)
        for i in self.sel:
            e = [x for x in new["ents"] if x["id"] == i][0]
            pts = []
            for (x, y) in e["v"] + [(e["org"][0], e["org"][1])]:
                sx = centre[0] + (x - centre[0]) * k
                sy = centre[1] + (y - centre[1]) * k
                if sx.denominator != 1 or sy.denominator != 1:
                    return False, "a coordinate would not stay a whole number"
                z = complex(int(sx) - pivot[0], int(sy) - pivot[1]) * (1j ** q)
                pts.append((int(round(z.real)) + pivot[0] + shift[0], int(round(z.imag)) + pivot[1] + shift[1]))
            zs = []
            for zv in (e["z0"], e["z1"], e["org"][2]):
                s = centre[2] + (zv - centre[2]) * k
                if s.denominator != 1:
                    return False, "a coordinate would not stay a whole number"
                zs.append(int(s) + shift[2])
            e["v"] = pts[:-1]
            e["org"] = (pts[-1][0], pts[-1][1], zs[2])
            e["z0"], e["z1"] = zs[0], zs[1]
        for i in self.sel:
            e = [x for x in new["ents"] if x["id"] == i][0]
            if not ent_ok(e):
                return False, "coordinate out of range"
        self.record(cmd)
        self.st = new
        return True, "%d %s" % (len(self.sel), word)

    def c_mirror(self, cmd, a):
        if len(a) != 2:
            return False, "needs 2 words"
        if a[0] not in ("x", "y", "z"):
            return False, "the axis must be x, y or z"
        c = to_int(a[1])
        if c is None:
            return False, "bad number"
        if not self.sel:
            return False, "nothing is selected"
        if not inr(c):
            return False, "coordinate out of range"
        new = copy.deepcopy(self.st)
        ax = "xyz".index(a[0])
        for i in self.sel:
            e = [x for x in new["ents"] if x["id"] == i][0]
            if ax < 2:
                e["v"] = [((2 * c - p[0], p[1]) if ax == 0 else (p[0], 2 * c - p[1])) for p in e["v"]]
                if e["solid"]:
                    e["v"].reverse()
            else:
                e["z0"], e["z1"] = 2 * c - e["z1"], 2 * c - e["z0"]
            o = list(e["org"])
            o[ax] = 2 * c - o[ax]
            e["org"] = tuple(o)
        for i in self.sel:
            e = [x for x in new["ents"] if x["id"] == i][0]
            if not ent_ok(e):
                return False, "coordinate out of range"
        self.record(cmd)
        self.st = new
        return True, "%d mirrored" % len(self.sel)

    # ---------------------------------------------------------------- extrusions
    def extrude(self, cmd, a):
        want = 1 if cmd == "push_pull_repeat" else 2
        if len(a) != want:
            return False, "needs %d numbers" % want
        n = self.nums(a)
        if n is None:
            return False, "bad number"
        e = self.find(n[0])
        if not e:
            return False, "no such entity"
        if cmd == "push_pull_repeat":
            if self.st["last_pp"] == 0:
                return False, "no earlier distance"
            d = self.st["last_pp"]
        else:
            d = n[1]
        if cmd in ("extrude_closed", "extrude_normal"):
            if e["solid"]:
                return False, "the entity is not a face"
            if d < 1:
                return False, "the distance must be positive"
        else:
            if d == 0:
                return False, "no movement"
            if cmd == "push_pull_copy" and e["solid"]:
                return False, "the entity is not a face"
        if not inr(d):
            return False, "coordinate out of range"
        new = copy.deepcopy(self.st)
        t = [x for x in new["ents"] if x["id"] == e["id"]][0]
        if cmd.startswith("push_pull") and t["solid"]:
            t["z1"] += d
            if not inr(t["z1"]):
                return False, "coordinate out of range"
            if t["z1"] <= t["z0"]:
                return False, "the solid would lose its height"
            new["last_pp"] = d
            text = "solid %d volume2 %d" % (t["id"], vol2(t))
        else:
            s = copy.deepcopy(t)
            s["solid"] = True
            area = fan_area2(s["v"])
            if cmd == "extrude_closed":
                up = True
            elif cmd == "extrude_normal":
                up = area > 0
            else:
                up = d > 0
            ln = d if cmd in ("extrude_closed", "extrude_normal") else abs(d)
            if area < 0:
                s["v"].reverse()
            if up:
                s["z1"] = s["z0"] + ln
            else:
                s["z0"] = s["z1"] - ln
            if not inr(s["z0"], s["z1"]):
                return False, "coordinate out of range"
            s["id"] = new["next"]
            new["next"] += 1
            if cmd != "push_pull_copy":
                new["ents"] = [x for x in new["ents"] if x["id"] != e["id"]]
            new["ents"].append(s)
            if cmd.startswith("push_pull"):
                new["last_pp"] = d
            k = len(s["v"])
            if cmd == "extrude_closed":
                text = "solid %d vertices %d edges %d faces %d volume2 %d" % (s["id"], 2 * k, 3 * k, k + 2, vol2(s))
            elif cmd == "extrude_normal":
                text = "solid %d %s volume2 %d" % (s["id"], "up" if up else "down", vol2(s))
            else:
                text = "solid %d%s volume2 %d" % (s["id"], " face kept" if cmd == "push_pull_copy" else "", vol2(s))
        self.record(cmd)
        self.st = new
        self.prune()
        return True, text

    c_extrude_closed = extrude
    c_extrude_normal = extrude
    c_push_pull = extrude
    c_push_pull_copy = extrude
    c_push_pull_repeat = extrude

    def c_delete(self, cmd, a):
        if a:
            return False, "takes no words"
        if not self.sel:
            return False, "nothing is selected"
        new = copy.deepcopy(self.st)
        cnt = len(self.sel)
        new["ents"] = [e for e in new["ents"] if e["id"] not in self.sel]
        self.record(cmd)
        self.st = new
        self.prune()
        return True, "%d deleted" % cnt

    def c_erase_hide(self, cmd, a):
        if a:
            return False, "takes no words"
        if not self.sel:
            return False, "nothing is selected"
        new = copy.deepcopy(self.st)
        cnt = 0
        for e in new["ents"]:
            if e["id"] in self.sel and not e["hidden"]:
                e["hidden"] = True
                cnt += 1
        if cnt == 0:
            return False, "everything selected is hidden already"
        self.record(cmd)
        self.st = new
        return True, "%d hidden" % cnt

    # ---------------------------------------------------------------- points
    def points(self, cmd, a, want):
        if len(a) != want:
            return False, "needs %d numbers" % want
        return None

    def c_axes_move(self, cmd, a):
        if len(a) != 3:
            return False, "needs 3 numbers"
        n = self.nums(a)
        if n is None:
            return False, "bad number"
        if n == [0, 0, 0]:
            return False, "no movement"
        ax = tuple(self.st["axes"][i] + n[i] for i in range(3))
        if not inr(*ax):
            return False, "coordinate out of range"
        self.record(cmd)
        self.st["axes"] = ax
        return True, "axes " + csv3(ax)

    def c_cursor_set(self, cmd, a):
        if len(a) != 3:
            return False, "needs 3 numbers"
        n = self.nums(a)
        if n is None:
            return False, "bad number"
        if not inr(*n):
            return False, "coordinate out of range"
        return self.put_cursor(cmd, tuple(n))

    def c_cursor_world(self, cmd, a):
        if a:
            return False, "needs 0 numbers"
        return self.put_cursor(cmd, (0, 0, 0))

    def c_cursor_active(self, cmd, a):
        if a:
            return False, "needs 0 numbers"
        if not self.sel:
            return False, "nothing is selected"
        return self.put_cursor(cmd, tuple(self.find(self.sel[-1])["org"]))

    def put_cursor(self, cmd, t):
        if self.st["cursor"] == t:
            return False, "the cursor is there already"
        self.record(cmd)
        self.st["cursor"] = t
        return True, "cursor " + csv3(t)

    def c_set_origin(self, cmd, a):
        if len(a) != 3:
            return False, "needs 3 numbers"
        n = self.nums(a)
        if n is None:
            return False, "bad number"
        if not inr(*n):
            return False, "coordinate out of range"
        if not self.sel:
            return False, "nothing is selected"
        e = self.find(self.sel[-1])
        if tuple(e["org"]) == tuple(n):
            return False, "the origin is there already"
        self.record(cmd)
        e = self.find(self.sel[-1])
        e["org"] = tuple(n)
        return True, "entity %d origin %s" % (e["id"], csv3(n))

    # ---------------------------------------------------------------- trays, layers, components
    def c_tray_new(self, cmd, a):
        if len(a) != 1:
            return False, "needs 1 names"
        if not good_name(a[0]):
            return False, "bad name"
        if a[0] in self.st["trays"]:
            return False, "a tray of that name exists"
        if len(self.st["trays"]) >= MAX_TRAYS:
            return False, "too many trays"
        self.record(cmd)
        self.st["trays"].append(a[0])
        return True, "%d trays" % len(self.st["trays"])

    def c_tray_rename(self, cmd, a):
        if len(a) != 2:
            return False, "needs 2 names"
        if not all(good_name(t) for t in a):
            return False, "bad name"
        if a[0] not in self.st["trays"]:
            return False, "no such tray"
        if a[1] in self.st["trays"]:
            return False, "a tray of that name exists"
        self.record(cmd)
        self.st["trays"][self.st["trays"].index(a[0])] = a[1]
        return True, "%d trays" % len(self.st["trays"])

    def c_tray_delete(self, cmd, a):
        if len(a) != 1:
            return False, "needs 1 names"
        if not good_name(a[0]):
            return False, "bad name"
        if a[0] not in self.st["trays"]:
            return False, "no such tray"
        self.record(cmd)
        self.st["trays"].remove(a[0])
        return True, "%d trays" % len(self.st["trays"])

    def c_layer_new(self, cmd, a):
        if len(a) != 1:
            return False, "needs 1 name"
        if not good_name(a[0]):
            return False, "bad name"
        if a[0] in self.st["layers"]:
            return False, "a layer of that name exists"
        if len(self.st["layers"]) >= MAX_LAYERS:
            return False, "too many layers"
        self.record(cmd)
        self.st["layers"].append(a[0])
        return True, "%d layers" % len(self.st["layers"])

    def c_layer_delete(self, cmd, a):
        if len(a) != 1:
            return False, "needs 1 name"
        if not good_name(a[0]):
            return False, "bad name"
        if a[0] == "Layer0":
            return False, "the base layer stays"
        if a[0] not in self.st["layers"]:
            return False, "no such layer"
        self.record(cmd)
        self.st["layers"].remove(a[0])
        moved = 0
        for e in self.st["ents"]:
            if e["layer"] == a[0]:
                e["layer"] = "Layer0"
                moved += 1
        return True, "%d entities moved to Layer0" % moved

    def c_move_layer(self, cmd, a):
        if len(a) != 1:
            return False, "needs 1 name"
        if not good_name(a[0]):
            return False, "bad name"
        if not self.sel:
            return False, "nothing is selected"
        if a[0] not in self.st["layers"]:
            return False, "no such layer"
        todo = [e for e in self.st["ents"] if e["id"] in self.sel and e["layer"] != a[0]]
        if not todo:
            return False, "everything selected is on that layer already"
        self.record(cmd)
        for e in self.st["ents"]:
            if e["id"] in self.sel and e["layer"] != a[0]:
                e["layer"] = a[0]
        return True, "%d moved" % len(todo)

    def c_make_component(self, cmd, a):
        if len(a) != 2:
            return False, "needs 2 words"
        i = to_int(a[0])
        if i is None:
            return False, "bad number"
        e = self.find(i)
        if not e:
            return False, "no such entity"
        if not good_name(a[1]):
            return False, "bad name"
        if e["comp"]:
            return False, "the entity is a component already"
        self.record(cmd)
        self.find(i)["comp"] = a[1]
        return True, "entity %d is %s" % (i, a[1])

    def c_entity_label(self, cmd, a):
        if len(a) != 1:
            return False, "needs 1 words"
        i = to_int(a[0])
        if i is None:
            return False, "bad number"
        e = self.find(i)
        if not e:
            return False, "no such entity"
        if not e["comp"]:
            return True, "solid" if e["solid"] else "face"
        return True, "solid component" if e["solid"] else "component"

    def c_history(self, cmd, a):
        if a:
            return False, "takes no words"
        u = [l for _, l in self.undo]
        r = [l for _, l in reversed(self.redo)]
        return True, "undo %s redo %s" % (",".join(u) or "-", ",".join(r) or "-")

    def c_undo(self, cmd, a):
        return self.walk(cmd, a, self.undo, self.redo, "nothing to undo", "reverted ")

    def c_redo(self, cmd, a):
        return self.walk(cmd, a, self.redo, self.undo, "nothing to redo", "repeated ")

    def walk(self, cmd, a, frm, to, empty, word):
        if a:
            return False, "takes no words"
        if not frm:
            return False, empty
        before, label = frm.pop()
        to.append((copy.deepcopy(self.st), label))
        self.st = before
        self.prune()
        return True, word + label
