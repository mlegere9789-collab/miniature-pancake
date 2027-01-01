#!/usr/bin/env python3
"""Independent model of the census107 family (line-layer drawing document with undo).

Written from the command table in this file only (own words, own rules, no vendor values). It shares no code with the C++ it checks.

Document: up to 4 objects; an object has a name, up to 8 layers (bottom first, 1-based numbers), up to 6 modifiers and 8 material slots (each hidden or not,
locked or not). A layer has a name, hidden and locked flags, a list of masking layer names and up to 8 frames (sorted by frame number 0..9999); a frame has
up to 8 strokes; a stroke has 1 to 16 points (whole numbers, |v| <= 99999), a cyclic flag, a material slot 0..7, a selected flag, an RGB colour (0..255 each)
and a weight 0..1000. The document also has a cursor (three whole numbers) and a current frame (not part of undo).

Command line: words separated by single blanks; the line may contain only the bytes 0x20..0x7e; a whole number is an optional '-' followed by
1 to 9 digits with no leading zero ('-0' and '00' are refused); a name is 1 to 16 characters of A-Z a-z 0-9 _ -. A refused command answers
'<command>: <reason>', changes nothing and records nothing. An accepted command that changes the document is one undo step unless marked U below.
"""
import copy
import re

LIM = 99999
MAXO, MAXL, MAXF, MAXS, MAXP, MAXM, MAXMASK = 4, 8, 8, 8, 16, 6, 7
NAMECH = set("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")


def whole(tok):
    body = tok[1:] if tok.startswith("-") else tok
    if not body or len(body) > 9 or any(c not in "0123456789" for c in body):
        return None
    if body[0] == "0" and (len(body) > 1 or tok.startswith("-")):
        return None
    return int(tok)


def good_name(t):
    return 1 <= len(t) <= 16 and all(c in NAMECH for c in t)


# ---------------------------------------------------------------------------------------------------------------------------- command table
# name: (argument kinds, unrecorded?)   kinds: ("i", lo, hi) | ("e", words) | ("n",)
# mod_add and stroke_new take a variable number of arguments and are checked by hand.
I9 = ("i", -LIM, LIM)
CMDS = {
    "obj_add": ([("n",)], False),
    "obj_select": ([("i", 1, 4)], False),
    "cursor_set": ([I9, I9, I9], False),
    "frame_goto": ([("i", 0, 9999)], True),
    "layer_add": ([("n",)], False),
    "layer_remove": ([("i", 1, 8)], False),
    "layer_duplicate": ([("i", 1, 8)], False),
    "layer_move": ([("i", 1, 8), ("e", ["up", "down"])], False),
    "layer_active": ([("i", 1, 8)], True),
    "layer_isolate": ([("i", 1, 8)], False),
    "layer_lock_all": ([("e", ["lock", "unlock"])], False),
    "hide": ([], False),
    "reveal": ([], False),
    "layer_merge": ([("i", 1, 8)], False),
    "layer_mask_add": ([("i", 1, 8), ("i", 1, 8)], False),
    "layer_mask_remove": ([("i", 1, 8), ("i", 1, 8)], False),
    "layer_duplicate_object": ([("i", 1, 4)], False),
    "blank_frame_add": ([], False),
    "frame_delete": ([], False),
    "frame_duplicate": ([("e", ["active", "all"])], False),
    "frame_clean_duplicate": ([], False),
    "frame_clean_loose": ([("i", 1, 16)], False),
    "select_all": ([("e", ["select", "deselect", "invert", "toggle"])], False),
    "delete": ([], False),
    "duplicate": ([], False),
    "duplicate_move": ([I9, I9, I9], False),
    "mirror": ([("e", ["x", "y", "z"]), ("e", ["origin", "cursor"])], False),
    "stroke_flip": ([], False),
    "stroke_cyclical_set": ([("e", ["open", "close", "toggle"])], False),
    "stroke_join": ([], False),
    "stroke_separate": ([], False),
    "move_to_layer": ([("i", 1, 8)], False),
    "snap_to_grid": ([("i", 1, 1000)], False),
    "snap_to_cursor": ([], False),
    "snap_cursor_to_selected": ([], False),
    "stroke_arrange": ([("e", ["top", "bottom", "up", "down"])], False),
    "stroke_merge_by_distance": ([("i", 0, 1000)], False),
    "stroke_simplify_fixed": ([("i", 1, 8)], False),
    "stroke_subdivide": ([("i", 1, 4)], False),
    "stroke_smooth": ([], False),
    "material_set": ([("i", 0, 7)], False),
    "material_lock_all": ([], False),
    "material_unlock_all": ([], False),
    "material_lock_unused": ([], False),
    "material_hide": ([("i", 0, 7)], False),
    "material_reveal": ([], False),
    "material_isolate": ([("i", 0, 7)], False),
    "material_select": ([("i", 0, 7)], False),
    "vertex_color_set": ([("i", 0, 255), ("i", 0, 255), ("i", 0, 255)], False),
    "vertex_color_invert": ([], False),
    "vertex_group_assign": ([("i", 0, 1000)], False),
    "vertex_group_invert": ([], False),
    "mod_add": (None, False),
    "mod_remove": ([("i", 1, 6)], False),
    "mod_copy": ([("i", 1, 6)], False),
    "mod_up": ([("i", 1, 6)], False),
    "mod_down": ([("i", 1, 6)], False),
    "mod_apply": ([("i", 1, 6)], False),
    "stroke_new": (None, False),
    "undo": ([], None),
    "redo": ([], None),
}


def new_obj(name):
    return {"name": name, "layers": [], "act": 0, "mods": [], "hide": [0] * 8, "lock": [0] * 8}


def new_state():
    return {"objs": [], "act": 0, "cur": (0, 0, 0)}


def mk_stroke(mat, pts):
    return {"pts": list(pts), "cyc": 0, "mat": mat, "sel": 0, "col": (0, 0, 0), "wgt": 1000}


def fdiv(a, b):
    return a // b   # Python floor division; b > 0 everywhere it is used


def uniq(base, taken):
    if base not in taken:
        return base
    k = 1
    while "%s.%03d" % (base, k) in taken:
        k += 1
    return "%s.%03d" % (base, k)


# ---------------------------------------------------------------------------------------------------------------------------- dump
def stroke_line(s):
    return "stroke %d pts=%s cyc=%d col=%d,%d,%d wgt=%d sel=%d" % (
        s["mat"], ";".join("%d,%d,%d" % p for p in s["pts"]), s["cyc"], s["col"][0], s["col"][1], s["col"][2], s["wgt"], s["sel"])


def dump_state(st, frame):
    out = ["sketch 1 objects=%d active=%d cursor=%d,%d,%d" % (len(st["objs"]), st["act"], st["cur"][0], st["cur"][1], st["cur"][2])]
    for i, o in enumerate(st["objs"], 1):
        out.append("object %d name=%s layer=%d hide=%s lock=%s" % (i, o["name"], o["act"], "".join(map(str, o["hide"])), "".join(map(str, o["lock"]))))
        for j, m in enumerate(o["mods"], 1):
            out.append("modifier %d %s %s %s" % (j, m[0], m[1], " ".join(str(v) for v in m[2])))
        for j, l in enumerate(o["layers"], 1):
            out.append("layer %d name=%s hide=%d lock=%d masks=%s" % (j, l["name"], l["hide"], l["lock"], ",".join(l["masks"]) if l["masks"] else "-"))
            for f in l["frames"]:
                out.append("frame %d" % f["f"])
                for s in f["strokes"]:
                    out.append(stroke_line(s))
    out.append("now %d" % frame)
    return "\n".join(out) + "\n"


class Refuse(Exception):
    pass


def R(msg):
    raise Refuse(msg)


# ---------------------------------------------------------------------------------------------------------------------------- the model
class Model:
    def __init__(self):
        self.st = new_state()
        self.frame = 0
        self.undo = []
        self.redo = []

    def dump(self):
        return dump_state(self.st, self.frame)

    # -- accessors
    def obj(self):
        if self.st["act"] == 0:
            R("no active object")
        return self.st["objs"][self.st["act"] - 1]

    def lay(self, o):
        if o["act"] == 0:
            R("no active layer")
        return o["layers"][o["act"] - 1]

    def edit_layer(self, o, need_unlocked=True):
        l = self.lay(o)
        if l["hide"]:
            R("layer is hidden")
        if need_unlocked and l["lock"]:
            R("layer is locked")
        return l

    def cur_frame(self, l):
        for f in l["frames"]:
            if f["f"] == self.frame:
                return f
        R("no frame here")

    def stroke_ctx(self, need_sel=True, lockmat=True):
        o = self.obj()
        l = self.edit_layer(o)
        f = self.cur_frame(l)
        sel = [s for s in f["strokes"] if s["sel"]]
        if need_sel:
            if not sel:
                R("nothing selected")
            if lockmat and any(o["lock"][s["mat"]] for s in sel):
                R("material is locked")
        return o, l, f, sel

    # -- run
    def run(self, data):
        """data: bytes. Returns (accepted, message)."""
        if any(b < 0x20 or b > 0x7e for b in data):
            return False, "(line): bad character"
        line = data.decode("ascii")
        if line == "":
            return False, "(line): empty command"
        words = line.split(" ")
        cmd = words[0]
        if cmd == "":
            return False, "(line): empty command"
        if any(w == "" for w in words):
            return False, cmd + ": empty word"
        args = words[1:]
        if cmd not in CMDS:
            return False, cmd + ": unknown command"
        try:
            vals = self.parse(cmd, args)
            before = copy.deepcopy(self.st)
            if cmd in ("undo", "redo"):
                text = self.undo_redo(cmd)
                return True, cmd + ": " + text
            text = getattr(self, "c_" + cmd)(*vals)
            if not CMDS[cmd][1]:
                self.undo.append(before)
                self.redo = []
            return True, cmd + ": " + text
        except Refuse as e:
            return False, cmd + ": " + str(e)

    def parse(self, cmd, args):
        spec = CMDS[cmd][0]
        if cmd == "mod_add":
            if not args or args[0] not in ("offset", "scale"):
                R("argument 1 is not a modifier type")
            want = 4 if args[0] == "offset" else 2
            if len(args) != want:
                R("expects %d arguments" % want)
            out = [args[0]]
            for k, a in enumerate(args[1:], 2):
                v = whole(a)
                if v is None:
                    R("argument %d is not a whole number" % k)
                lo, hi = (-LIM, LIM) if args[0] == "offset" else (1, 1000)
                if not lo <= v <= hi:
                    R("argument %d is out of range" % k)
                out.append(v)
            return out
        if cmd == "stroke_new":
            if len(args) < 4 or (len(args) - 1) % 3 != 0:
                R("expects a material and 1 to 16 points of three numbers")
            if (len(args) - 1) // 3 > MAXP:
                R("expects a material and 1 to 16 points of three numbers")
            out = []
            for k, a in enumerate(args, 1):
                v = whole(a)
                if v is None:
                    R("argument %d is not a whole number" % k)
                lo, hi = (0, 7) if k == 1 else (-LIM, LIM)
                if not lo <= v <= hi:
                    R("argument %d is out of range" % k)
                out.append(v)
            return out
        if len(args) != len(spec):
            R("expects %d arguments" % len(spec))
        out = []
        for k, (a, kind) in enumerate(zip(args, spec), 1):
            if kind[0] == "i":
                v = whole(a)
                if v is None:
                    R("argument %d is not a whole number" % k)
                if not kind[1] <= v <= kind[2]:
                    R("argument %d is out of range" % k)
                out.append(v)
            elif kind[0] == "e":
                if a not in kind[1]:
                    R("argument %d is not one of %s" % (k, "|".join(kind[1])))
                out.append(a)
            else:
                if not good_name(a):
                    R("argument %d is not a name" % k)
                out.append(a)
        return out

    def undo_redo(self, cmd):
        if cmd == "undo":
            if not self.undo:
                R("nothing to undo")
            self.redo.append(self.st)
            self.st = self.undo.pop()
            return "undone"
        if not self.redo:
            R("nothing to redo")
        self.undo.append(self.st)
        self.st = self.redo.pop()
        return "redone"

    # ------------------------------------------------------------------------------------------------------------------ objects, cursor, frame
    def c_obj_add(self, name):
        if len(self.st["objs"]) >= MAXO:
            R("at most 4 objects")
        if any(o["name"] == name for o in self.st["objs"]):
            R("name in use")
        self.st["objs"].append(new_obj(name))
        self.st["act"] = len(self.st["objs"])
        return "object %d added" % self.st["act"]

    def c_obj_select(self, k):
        if k > len(self.st["objs"]):
            R("no such object")
        self.st["act"] = k
        return "object %d active" % k

    def c_cursor_set(self, x, y, z):
        self.st["cur"] = (x, y, z)
        return "cursor %d,%d,%d" % (x, y, z)

    def c_frame_goto(self, f):
        self.frame = f
        return "frame %d" % f

    # ------------------------------------------------------------------------------------------------------------------ layers
    def need_layer(self, o, i):
        if i > len(o["layers"]):
            R("no such layer")

    def c_layer_add(self, name):
        o = self.obj()
        if len(o["layers"]) >= MAXL:
            R("at most 8 layers")
        if any(l["name"] == name for l in o["layers"]):
            R("name in use")
        pos = o["act"]
        o["layers"].insert(pos, {"name": name, "hide": 0, "lock": 0, "masks": [], "frames": []})
        o["act"] = pos + 1
        return "layer %d added" % o["act"]

    def c_layer_remove(self, i):
        o = self.obj()
        self.need_layer(o, i)
        gone = o["layers"].pop(i - 1)["name"]
        for l in o["layers"]:
            l["masks"] = [m for m in l["masks"] if m != gone]
        n = len(o["layers"])
        if n == 0:
            o["act"] = 0
        elif i == o["act"]:
            o["act"] = max(1, i - 1)
        elif i < o["act"]:
            o["act"] -= 1
        return "layer %d removed" % i

    def c_layer_duplicate(self, i):
        o = self.obj()
        self.need_layer(o, i)
        if len(o["layers"]) >= MAXL:
            R("at most 8 layers")
        c = copy.deepcopy(o["layers"][i - 1])
        c["name"] = uniq(c["name"], [l["name"] for l in o["layers"]])
        o["layers"].insert(i, c)
        o["act"] = i + 1
        return "layer %d duplicated as %d" % (i, i + 1)

    def c_layer_move(self, i, d):
        o = self.obj()
        self.need_layer(o, i)
        n = len(o["layers"])
        if d == "up" and i == n:
            R("already at the top")
        if d == "down" and i == 1:
            R("already at the bottom")
        j = i + 1 if d == "up" else i - 1
        L = o["layers"]
        L[i - 1], L[j - 1] = L[j - 1], L[i - 1]
        if o["act"] == i:
            o["act"] = j
        elif o["act"] == j:
            o["act"] = i
        return "layer %d moved %s" % (i, d)

    def c_layer_active(self, i):
        o = self.obj()
        self.need_layer(o, i)
        o["act"] = i
        return "layer %d active" % i

    def c_layer_isolate(self, i):
        o = self.obj()
        self.need_layer(o, i)
        others_hidden = all(l["hide"] for k, l in enumerate(o["layers"], 1) if k != i)
        if others_hidden and not o["layers"][i - 1]["hide"]:
            for l in o["layers"]:
                l["hide"] = 0
            return "layers shown"
        for k, l in enumerate(o["layers"], 1):
            l["hide"] = 0 if k == i else 1
        return "layer %d isolated" % i

    def c_layer_lock_all(self, w):
        o = self.obj()
        if not o["layers"]:
            R("no layers")
        v = 1 if w == "lock" else 0
        for l in o["layers"]:
            l["lock"] = v
        return "%d layers %sed" % (len(o["layers"]), w)

    def c_hide(self):
        o = self.obj()
        l = self.lay(o)
        if l["hide"]:
            R("already hidden")
        l["hide"] = 1
        return "layer %d hidden" % o["act"]

    def c_reveal(self):
        o = self.obj()
        n = sum(l["hide"] for l in o["layers"])
        if n == 0:
            R("nothing hidden")
        for l in o["layers"]:
            l["hide"] = 0
        return "%d layers shown" % n

    def c_layer_merge(self, i):
        o = self.obj()
        self.need_layer(o, i)
        if i == 1:
            R("nothing below")
        up, lo = o["layers"][i - 1], o["layers"][i - 2]
        if up["lock"] or lo["lock"]:
            R("layer is locked")
        lf = {f["f"]: f for f in lo["frames"]}
        for f in up["frames"]:
            n = len(f["strokes"]) + (len(lf[f["f"]]["strokes"]) if f["f"] in lf else 0)
            if n > MAXS:
                R("at most 8 strokes")
            if f["f"] not in lf and len(lf) + 1 > MAXF:
                R("at most 8 frames")
            if f["f"] not in lf:
                lf[f["f"]] = None
        for f in up["frames"]:
            hit = next((g for g in lo["frames"] if g["f"] == f["f"]), None)
            if hit is not None:
                hit["strokes"] += f["strokes"]
            else:
                lo["frames"].append(f)
                lo["frames"].sort(key=lambda g: g["f"])
        gone = up["name"]
        del o["layers"][i - 1]
        for l in o["layers"]:
            l["masks"] = [m for m in l["masks"] if m != gone]
        o["act"] = i - 1
        return "layer %d merged into %d" % (i, i - 1)

    def c_layer_mask_add(self, i, j):
        o = self.obj()
        self.need_layer(o, i)
        self.need_layer(o, j)
        if i == j:
            R("a layer cannot mask itself")
        name = o["layers"][j - 1]["name"]
        if name in o["layers"][i - 1]["masks"]:
            R("already masked")
        o["layers"][i - 1]["masks"].append(name)
        return "layer %d masked by %d" % (i, j)

    def c_layer_mask_remove(self, i, j):
        o = self.obj()
        self.need_layer(o, i)
        self.need_layer(o, j)
        name = o["layers"][j - 1]["name"]
        if name not in o["layers"][i - 1]["masks"]:
            R("not masked")
        o["layers"][i - 1]["masks"].remove(name)
        return "layer %d unmasked by %d" % (i, j)

    def c_layer_duplicate_object(self, k):
        o = self.obj()
        l = self.lay(o)
        if k > len(self.st["objs"]):
            R("no such object")
        if k == self.st["act"]:
            R("same object")
        t = self.st["objs"][k - 1]
        if len(t["layers"]) >= MAXL:
            R("at most 8 layers")
        c = copy.deepcopy(l)
        c["name"] = uniq(c["name"], [x["name"] for x in t["layers"]])
        t["layers"].append(c)
        t["act"] = len(t["layers"])
        return "layer %d copied to object %d" % (o["act"], k)

    # ------------------------------------------------------------------------------------------------------------------ frames
    def c_blank_frame_add(self):
        o = self.obj()
        l = self.edit_layer(o)
        if any(f["f"] == self.frame for f in l["frames"]):
            R("frame exists")
        if len(l["frames"]) >= MAXF:
            R("at most 8 frames")
        l["frames"].append({"f": self.frame, "strokes": []})
        l["frames"].sort(key=lambda g: g["f"])
        return "frame %d added" % self.frame

    def c_frame_delete(self):
        o = self.obj()
        l = self.edit_layer(o)
        f = self.cur_frame(l)
        l["frames"].remove(f)
        return "frame %d deleted" % self.frame

    def c_frame_duplicate(self, mode):
        o = self.obj()
        if mode == "active":
            l = self.edit_layer(o)
            self.cur_frame(l)
            targets = [l]
        else:
            targets = [l for l in o["layers"] if not l["lock"] and not l["hide"] and any(f["f"] == self.frame for f in l["frames"])]
            if not targets:
                if not o["layers"]:
                    R("no active layer")
                R("no frame here")
        if self.frame + 1 > 9999:
            R("frame out of range")
        for l in targets:
            if any(f["f"] == self.frame + 1 for f in l["frames"]):
                R("target frame exists")
            if len(l["frames"]) >= MAXF:
                R("at most 8 frames")
        for l in targets:
            src = next(f for f in l["frames"] if f["f"] == self.frame)
            l["frames"].append({"f": self.frame + 1, "strokes": copy.deepcopy(src["strokes"])})
            l["frames"].sort(key=lambda g: g["f"])
        return "%d frames duplicated" % len(targets)

    def c_frame_clean_duplicate(self):
        o = self.obj()
        l = self.edit_layer(o)

        def key(f):
            return [(s["pts"], s["cyc"], s["mat"], s["col"], s["wgt"]) for s in f["strokes"]]
        keep, gone = [], 0
        for k, f in enumerate(l["frames"]):
            if k > 0 and key(f) == key(l["frames"][k - 1]):
                gone += 1
            else:
                keep.append(f)
        if gone == 0:
            R("no duplicates")
        l["frames"] = keep
        return "%d frames removed" % gone

    def c_frame_clean_loose(self, k):
        o = self.obj()
        l = self.edit_layer(o)
        gone = 0
        for f in l["frames"]:
            keep = [s for s in f["strokes"] if len(s["pts"]) > k]
            gone += len(f["strokes"]) - len(keep)
            f["strokes"] = keep
        if gone == 0:
            R("no loose strokes")
        return "%d strokes removed" % gone

    # ------------------------------------------------------------------------------------------------------------------ strokes
    def c_stroke_new(self, m, *c):
        o = self.obj()
        l = self.edit_layer(o)
        f = self.cur_frame(l)
        if o["lock"][m]:
            R("material is locked")
        if len(f["strokes"]) >= MAXS:
            R("at most 8 strokes")
        f["strokes"].append(mk_stroke(m, [tuple(c[k:k + 3]) for k in range(0, len(c), 3)]))
        return "stroke %d added" % len(f["strokes"])

    def c_select_all(self, a):
        o = self.obj()
        l = self.lay(o)
        if l["hide"]:
            R("layer is hidden")
        f = self.cur_frame(l)
        if not f["strokes"]:
            R("no strokes")
        ok = lambda s: not o["hide"][s["mat"]]
        if a == "toggle":
            a = "deselect" if any(s["sel"] for s in f["strokes"]) else "select"
        for s in f["strokes"]:
            if a == "select" and ok(s):
                s["sel"] = 1
            elif a == "deselect":
                s["sel"] = 0
            elif a == "invert" and ok(s):
                s["sel"] = 1 - s["sel"]
        return "%d strokes selected" % sum(s["sel"] for s in f["strokes"])

    def c_delete(self):
        o, l, f, sel = self.stroke_ctx()
        f["strokes"] = [s for s in f["strokes"] if not s["sel"]]
        return "%d strokes deleted" % len(sel)

    def c_duplicate(self):
        o, l, f, sel = self.stroke_ctx()
        if len(f["strokes"]) + len(sel) > MAXS:
            R("at most 8 strokes")
        copies = copy.deepcopy(sel)
        for s in f["strokes"]:
            s["sel"] = 0
        f["strokes"] += copies
        return "%d strokes duplicated" % len(sel)

    def c_duplicate_move(self, dx, dy, dz):
        o, l, f, sel = self.stroke_ctx()
        if (dx, dy, dz) == (0, 0, 0):
            R("zero move")
        if len(f["strokes"]) + len(sel) > MAXS:
            R("at most 8 strokes")
        copies = copy.deepcopy(sel)
        for s in copies:
            s["pts"] = [(p[0] + dx, p[1] + dy, p[2] + dz) for p in s["pts"]]
            if any(abs(v) > LIM for p in s["pts"] for v in p):
                R("coordinate out of range")
        for s in f["strokes"]:
            s["sel"] = 0
        f["strokes"] += copies
        return "%d strokes duplicated" % len(sel)

    def c_mirror(self, axis, pivot):
        o, l, f, sel = self.stroke_ctx()
        k = "xyz".index(axis)
        c = 0 if pivot == "origin" else self.st["cur"][k]
        new = []
        for s in sel:
            pts = []
            for p in s["pts"]:
                q = list(p)
                q[k] = 2 * c - p[k]
                if abs(q[k]) > LIM:
                    R("coordinate out of range")
                pts.append(tuple(q))
            new.append(pts)
        for s, pts in zip(sel, new):
            s["pts"] = pts
        return "%d strokes mirrored in %s" % (len(sel), axis)

    def c_stroke_flip(self):
        o, l, f, sel = self.stroke_ctx()
        for s in sel:
            s["pts"] = s["pts"][::-1]
        return "%d strokes flipped" % len(sel)

    def c_stroke_cyclical_set(self, mode):
        o, l, f, sel = self.stroke_ctx()
        want = []
        for s in sel:
            w = {"open": 0, "close": 1, "toggle": 1 - s["cyc"]}[mode]
            if w == 1 and s["cyc"] == 0 and len(s["pts"]) < 3:
                R("a stroke has fewer than 3 points")
            want.append(w)
        n = sum(1 for s, w in zip(sel, want) if s["cyc"] != w)
        if n == 0:
            R("no change")
        for s, w in zip(sel, want):
            s["cyc"] = w
        return "%d strokes changed" % n

    def c_stroke_join(self):
        o, l, f, sel = self.stroke_ctx()
        if len(sel) < 2:
            R("two strokes needed")
        tot = sum(len(s["pts"]) for s in sel)
        if tot > MAXP:
            R("too many points")
        first = sel[0]
        first["pts"] = [p for s in sel for p in s["pts"]]
        first["cyc"] = 0
        f["strokes"] = [s for s in f["strokes"] if not s["sel"] or s is first]
        return "%d strokes joined" % len(sel)

    def c_stroke_separate(self):
        o, l, f, sel = self.stroke_ctx()
        if len(o["layers"]) >= MAXL:
            R("at most 8 layers")
        name = uniq(l["name"], [x["name"] for x in o["layers"]])
        f["strokes"] = [s for s in f["strokes"] if not s["sel"]]
        pos = o["act"]
        o["layers"].insert(pos, {"name": name, "hide": 0, "lock": 0, "masks": [], "frames": [{"f": self.frame, "strokes": sel}]})
        o["act"] = pos + 1
        return "%d strokes separated to layer %d" % (len(sel), o["act"])

    def c_move_to_layer(self, j):
        o, l, f, sel = self.stroke_ctx()
        self.need_layer(o, j)
        if j == o["act"]:
            R("same layer")
        t = o["layers"][j - 1]
        tf = next((g for g in t["frames"] if g["f"] == self.frame), None)
        if tf is None:
            if len(t["frames"]) >= MAXF:
                R("at most 8 frames")
        if len(sel) + (len(tf["strokes"]) if tf else 0) > MAXS:
            R("at most 8 strokes")
        if tf is None:
            tf = {"f": self.frame, "strokes": []}
            t["frames"].append(tf)
            t["frames"].sort(key=lambda g: g["f"])
        f["strokes"] = [s for s in f["strokes"] if not s["sel"]]
        tf["strokes"] += sel
        return "%d strokes moved to layer %d" % (len(sel), j)

    def c_snap_to_grid(self, g):
        o, l, f, sel = self.stroke_ctx()
        new = []
        for s in sel:
            pts = [tuple((2 * v + g) // (2 * g) * g for v in p) for p in s["pts"]]
            if any(abs(v) > LIM for p in pts for v in p):
                R("coordinate out of range")
            new.append(pts)
        for s, pts in zip(sel, new):
            s["pts"] = pts
        return "%d strokes snapped" % len(sel)

    def c_snap_to_cursor(self):
        o, l, f, sel = self.stroke_ctx()
        for s in sel:
            s["pts"] = [self.st["cur"]] * len(s["pts"])
        return "%d strokes snapped" % len(sel)

    def c_snap_cursor_to_selected(self):
        o, l, f, sel = self.stroke_ctx(lockmat=False)
        pts = [p for s in sel for p in s["pts"]]
        n = len(pts)
        self.st["cur"] = tuple(sum(p[k] for p in pts) // n for k in range(3))
        return "cursor %d,%d,%d" % self.st["cur"]

    def c_stroke_arrange(self, d):
        o, l, f, sel = self.stroke_ctx(lockmat=False)
        S = f["strokes"]
        old = list(S)
        if d == "top":
            S[:] = [s for s in old if not s["sel"]] + [s for s in old if s["sel"]]
        elif d == "bottom":
            S[:] = [s for s in old if s["sel"]] + [s for s in old if not s["sel"]]
        elif d == "up":
            for k in range(len(S) - 2, -1, -1):
                if S[k]["sel"] and not S[k + 1]["sel"]:
                    S[k], S[k + 1] = S[k + 1], S[k]
        else:
            for k in range(1, len(S)):
                if S[k]["sel"] and not S[k - 1]["sel"]:
                    S[k], S[k - 1] = S[k - 1], S[k]
        if all(a is b for a, b in zip(old, S)):
            R("already there")
        return "%d strokes moved %s" % (len(sel), d)

    def c_stroke_merge_by_distance(self, d):
        o, l, f, sel = self.stroke_ctx()
        gone = 0
        out = []
        for s in sel:
            kept = [s["pts"][0]]
            for p in s["pts"][1:]:
                q = kept[-1]
                if sum((p[k] - q[k]) ** 2 for k in range(3)) > d * d:
                    kept.append(p)
            gone += len(s["pts"]) - len(kept)
            out.append(kept)
        if gone == 0:
            R("no points merged")
        for s, kept in zip(sel, out):
            s["pts"] = kept
        return "%d points merged" % gone

    def c_stroke_simplify_fixed(self, n):
        o, l, f, sel = self.stroke_ctx()
        gone = 0
        out = []
        for s in sel:
            p = s["pts"]
            kept = [q for k, q in enumerate(p) if k % (n + 1) == 0 or k == len(p) - 1]
            gone += len(p) - len(kept)
            out.append(kept)
        if gone == 0:
            R("no points removed")
        for s, kept in zip(sel, out):
            s["pts"] = kept
        return "%d points removed" % gone

    def c_stroke_subdivide(self, n):
        o, l, f, sel = self.stroke_ctx()
        out = []
        added = 0
        for s in sel:
            p = s["pts"]
            segs = len(p) if s["cyc"] and len(p) >= 2 else len(p) - 1
            if len(p) + segs * n > MAXP:
                R("too many points")
            q = []
            for k in range(len(p)):
                q.append(p[k])
                if k < segs:
                    a, b = p[k], p[(k + 1) % len(p)]
                    for t in range(1, n + 1):
                        q.append(tuple(a[c] + ((b[c] - a[c]) * t) // (n + 1) for c in range(3)))
            added += len(q) - len(p)
            out.append(q)
        if added == 0:
            R("no segments")
        for s, q in zip(sel, out):
            s["pts"] = q
        return "%d points added" % added

    def c_stroke_smooth(self):
        o, l, f, sel = self.stroke_ctx()
        changed = 0
        out = []
        for s in sel:
            p = s["pts"]
            n = len(p)
            if n < 3:
                out.append(p)
                continue
            q = list(p)
            rng = range(n) if s["cyc"] else range(1, n - 1)
            for k in rng:
                a, b, c = p[(k - 1) % n], p[k], p[(k + 1) % n]
                q[k] = tuple((a[i] + 2 * b[i] + c[i]) // 4 for i in range(3))
            if q != p:
                changed += 1
            out.append(q)
        if changed == 0:
            R("no change")
        for s, q in zip(sel, out):
            s["pts"] = q
        return "%d strokes smoothed" % changed

    def c_material_set(self, m):
        o, l, f, sel = self.stroke_ctx(lockmat=False)
        if o["lock"][m]:
            R("material is locked")
        for s in sel:
            s["mat"] = m
        return "%d strokes set to material %d" % (len(sel), m)

    def c_vertex_color_set(self, r, g, b):
        o, l, f, sel = self.stroke_ctx()
        for s in sel:
            s["col"] = (r, g, b)
        return "%d strokes coloured" % len(sel)

    def c_vertex_color_invert(self):
        o, l, f, sel = self.stroke_ctx()
        for s in sel:
            s["col"] = tuple(255 - c for c in s["col"])
        return "%d strokes inverted" % len(sel)

    def c_vertex_group_assign(self, w):
        o, l, f, sel = self.stroke_ctx()
        for s in sel:
            s["wgt"] = w
        return "%d strokes weighted" % len(sel)

    def c_vertex_group_invert(self):
        o, l, f, sel = self.stroke_ctx()
        for s in sel:
            s["wgt"] = 1000 - s["wgt"]
        return "%d strokes inverted" % len(sel)

    # ------------------------------------------------------------------------------------------------------------------ materials
    def all_strokes(self, o):
        return [s for l in o["layers"] for f in l["frames"] for s in f["strokes"]]

    def c_material_lock_all(self):
        o = self.obj()
        if all(o["lock"]):
            R("no change")
        o["lock"] = [1] * 8
        return "8 materials locked"

    def c_material_unlock_all(self):
        o = self.obj()
        if not any(o["lock"]):
            R("no change")
        o["lock"] = [0] * 8
        return "8 materials unlocked"

    def c_material_lock_unused(self):
        o = self.obj()
        used = set(s["mat"] for s in self.all_strokes(o))
        n = 0
        for m in range(8):
            if m not in used and not o["lock"][m]:
                o["lock"][m] = 1
                n += 1
        if n == 0:
            R("no change")
        return "%d materials locked" % n

    def hide_mat_strokes(self, o):
        for s in self.all_strokes(o):
            if o["hide"][s["mat"]]:
                s["sel"] = 0

    def c_material_hide(self, m):
        o = self.obj()
        if o["hide"][m]:
            R("already hidden")
        o["hide"][m] = 1
        self.hide_mat_strokes(o)
        return "material %d hidden" % m

    def c_material_reveal(self):
        o = self.obj()
        n = sum(o["hide"])
        if n == 0:
            R("nothing hidden")
        o["hide"] = [0] * 8
        return "%d materials shown" % n

    def c_material_isolate(self, m):
        o = self.obj()
        others = all(o["hide"][k] for k in range(8) if k != m)
        if others and not o["hide"][m]:
            o["hide"] = [0] * 8
            return "materials shown"
        o["hide"] = [0 if k == m else 1 for k in range(8)]
        self.hide_mat_strokes(o)
        return "material %d isolated" % m

    def c_material_select(self, m):
        o = self.obj()
        l = self.lay(o)
        if l["hide"]:
            R("layer is hidden")
        f = self.cur_frame(l)
        if o["hide"][m]:
            R("material is hidden")
        hit = [s for s in f["strokes"] if s["mat"] == m]
        if not hit:
            R("no strokes use it")
        for s in hit:
            s["sel"] = 1
        return "%d strokes selected" % len(hit)

    # ------------------------------------------------------------------------------------------------------------------ modifiers
    def c_mod_add(self, typ, *p):
        o = self.obj()
        if len(o["mods"]) >= MAXM:
            R("at most 6 modifiers")
        o["mods"].append((uniq(typ, [m[0] for m in o["mods"]]), typ, tuple(p)))
        return "modifier %d added" % len(o["mods"])

    def need_mod(self, o, i):
        if i > len(o["mods"]):
            R("no such modifier")

    def c_mod_remove(self, i):
        o = self.obj()
        self.need_mod(o, i)
        del o["mods"][i - 1]
        return "modifier %d removed" % i

    def c_mod_copy(self, i):
        o = self.obj()
        self.need_mod(o, i)
        if len(o["mods"]) >= MAXM:
            R("at most 6 modifiers")
        m = o["mods"][i - 1]
        o["mods"].insert(i, (uniq(m[1], [x[0] for x in o["mods"]]), m[1], m[2]))
        return "modifier %d copied" % i

    def c_mod_up(self, i):
        o = self.obj()
        self.need_mod(o, i)
        if i == 1:
            R("already first")
        o["mods"][i - 2], o["mods"][i - 1] = o["mods"][i - 1], o["mods"][i - 2]
        return "modifier %d moved up" % i

    def c_mod_down(self, i):
        o = self.obj()
        self.need_mod(o, i)
        if i == len(o["mods"]):
            R("already last")
        o["mods"][i], o["mods"][i - 1] = o["mods"][i - 1], o["mods"][i]
        return "modifier %d moved down" % i

    def c_mod_apply(self, i):
        o = self.obj()
        self.need_mod(o, i)
        _, typ, p = o["mods"][i - 1]
        strokes = self.all_strokes(o)
        new = []
        for s in strokes:
            if typ == "offset":
                pts = [(q[0] + p[0], q[1] + p[1], q[2] + p[2]) for q in s["pts"]]
            else:
                pts = [tuple((v * p[0]) // 100 for v in q) for q in s["pts"]]
            if any(abs(v) > LIM for q in pts for v in q):
                R("coordinate out of range")
            new.append(pts)
        for s, pts in zip(strokes, new):
            s["pts"] = pts
        del o["mods"][i - 1]
        return "modifier %d applied to %d points" % (i, sum(len(s["pts"]) for s in strokes))


# ---------------------------------------------------------------------------------------------------------------------------- load
# The dump text is also the save format. load(text) parses it with regular expressions; a text with any bad line is refused as a whole with
# 'load: line N: bad line' (N counts from 1; an unterminated last line is line N; a missing trailer is the line after the last) or, for the counts of
# the header, 'load: line 1: count mismatch'. The document is replaced only on success, and then both undo lists are empty.
NM = r"[A-Za-z0-9_.\-]{1,48}"
NUM = r"(?:0|-?[1-9][0-9]{0,8})"
RE_HEAD = re.compile(r"^sketch 1 objects=(%s) active=(%s) cursor=(%s),(%s),(%s)$" % ((NUM,) * 5))
RE_OBJ = re.compile(r"^object (%s) name=(%s) layer=(%s) hide=([01]{8}) lock=([01]{8})$" % (NUM, NM, NUM))
RE_MOD = re.compile(r"^modifier (%s) (%s) (offset|scale) (%s)$" % (NUM, NM, NUM + r"(?: " + NUM + r"){0,2}"))
RE_LAY = re.compile(r"^layer (%s) name=(%s) hide=([01]) lock=([01]) masks=(-|%s(?:,%s)*)$" % (NUM, NM, NM, NM))
RE_FRM = re.compile(r"^frame (%s)$" % NUM)
RE_STR = re.compile(r"^stroke (%s) pts=(%s,%s,%s(?:;%s,%s,%s)*) cyc=([01]) col=(%s),(%s),(%s) wgt=(%s) sel=([01])$" % ((NUM,) + (NUM,) * 6 + (NUM,) * 3 + (NUM,)))
RE_NOW = re.compile(r"^now (%s)$" % NUM)


def load_text(text):
    """Returns (ok, message, state, frame)."""
    parts = text.split("\n")
    bad = lambda n: (False, "load: line %d: bad line" % n, None, None)
    if parts[-1] != "":
        return bad(len(parts))
    lines = parts[:-1]
    if not lines:
        return bad(1)
    m = RE_HEAD.match(lines[0])
    if not m:
        return bad(1)
    nobj, act = int(m.group(1)), int(m.group(2))
    cur = tuple(int(m.group(k)) for k in (3, 4, 5))
    if any(abs(v) > LIM for v in cur):
        return bad(1)
    st = {"objs": [], "act": act, "cur": cur}
    frame = None
    o = l = f = None
    oline = 0

    def close_obj():
        return o is None or o["act"] <= len(o["layers"])
    for n, ln in enumerate(lines[1:], 2):
        if frame is not None:
            return bad(n)
        if RE_NOW.match(ln):
            v = int(RE_NOW.match(ln).group(1))
            if not 0 <= v <= 9999:
                return bad(n)
            if not close_obj():
                return bad(oline)
            frame = v
            continue
        m = RE_OBJ.match(ln)
        if m:
            if not close_obj():
                return bad(oline)
            if int(m.group(1)) != len(st["objs"]) + 1 or len(st["objs"]) >= MAXO or any(x["name"] == m.group(2) for x in st["objs"]):
                return bad(n)
            o = new_obj(m.group(2))
            o["act"] = int(m.group(3))
            if o["act"] < 0:
                return bad(n)
            o["hide"] = [int(c) for c in m.group(4)]
            o["lock"] = [int(c) for c in m.group(5)]
            st["objs"].append(o)
            l = f = None
            oline = n
            continue
        if o is None:
            return bad(n)
        m = RE_MOD.match(ln)
        if m:
            vals = [int(v) for v in m.group(4).split(" ")]
            need, lo, hi = (3, -LIM, LIM) if m.group(3) == "offset" else (1, 1, 1000)
            if l is not None or int(m.group(1)) != len(o["mods"]) + 1 or len(o["mods"]) >= MAXM or len(vals) != need or any(not lo <= v <= hi for v in vals) \
               or any(x[0] == m.group(2) for x in o["mods"]):
                return bad(n)
            o["mods"].append((m.group(2), m.group(3), tuple(vals)))
            continue
        m = RE_LAY.match(ln)
        if m:
            masks = [] if m.group(5) == "-" else m.group(5).split(",")
            if int(m.group(1)) != len(o["layers"]) + 1 or len(o["layers"]) >= MAXL or any(x["name"] == m.group(2) for x in o["layers"]) or len(set(masks)) != len(masks) \
               or len(masks) > MAXMASK:
                return bad(n)
            l = {"name": m.group(2), "hide": int(m.group(3)), "lock": int(m.group(4)), "masks": masks, "frames": []}
            o["layers"].append(l)
            f = None
            continue
        if l is None:
            return bad(n)
        m = RE_FRM.match(ln)
        if m:
            v = int(m.group(1))
            if not 0 <= v <= 9999 or len(l["frames"]) >= MAXF or (l["frames"] and l["frames"][-1]["f"] >= v):
                return bad(n)
            f = {"f": v, "strokes": []}
            l["frames"].append(f)
            continue
        m = RE_STR.match(ln)
        if m and f is not None and len(f["strokes"]) < MAXS:
            pts = [tuple(int(v) for v in q.split(",")) for q in m.group(2).split(";")]
            col = tuple(int(m.group(k)) for k in (4, 5, 6))
            mat, wgt = int(m.group(1)), int(m.group(7))
            if len(pts) > MAXP or any(abs(v) > LIM for q in pts for v in q) or not 0 <= mat <= 7 or any(not 0 <= c <= 255 for c in col) or not 0 <= wgt <= 1000:
                return bad(n)
            f["strokes"].append({"pts": pts, "cyc": int(m.group(3)), "mat": mat, "sel": int(m.group(8)), "col": col, "wgt": wgt})
            continue
        return bad(n)
    if frame is None:
        return bad(len(parts))
    if nobj != len(st["objs"]) or act > nobj or act < 0:
        return False, "load: line 1: count mismatch", None, None
    return True, "load: ok", st, frame


def model_load(self, text):
    ok, msg, st, frame = load_text(text)
    if ok:
        self.st, self.frame, self.undo, self.redo = st, frame, [], []
    return ok, msg


Model.load = model_load
