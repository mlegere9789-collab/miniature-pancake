#!/usr/bin/env python3
"""Independent model of the census152 draft session commands, written from the command table in gen_censusonehundredfiftytwo.py (not from the C++ header).

State is kept as plain dictionaries and lists; an undo step stores a deep copy. The model answers every line with (ok, message) and can print the session text.
"""
import copy

LIMIT = 99999
NAMES = ["line", "rect", "circle", "ellipse"]


def whole(t):
    """a whole number: optional '-' then 1 to 9 ASCII digits; None otherwise"""
    body = t[1:] if t[:1] == "-" else t
    if not body or len(body) > 9 or not all(c in "0123456789" for c in body):
        return None
    return int(t)


def gcd(a, b):
    while b:
        a, b = b, a % b
    return a


def ok_name(n):
    return 1 <= len(n) <= 32 and all(c.isascii() and (c.isalnum() or c in "_-") for c in n)


def ok_cell(n):
    return 1 <= len(n) <= 16 and all(c.isascii() and (c.isalnum() or c in "_-.") for c in n)


def idlist(v):
    return ",".join(str(x) for x in v) if v else "-"


def ztext(z):
    return str(z[0]) if z[1] == 1 else "%d/%d" % z


class Model:
    def __init__(self):
        self.doc = {"els": [], "groups": [], "saved": [], "types": ["Default"], "cols": ["Mark", "Count"], "hid": [False, False], "rows": [], "nel": 1, "ngrp": 1}
        self.sel, self.prev, self.tids, self.tmode = [], [], [], 0
        self.clip = []
        self.zoom, self.back, self.fwd = (1, 1), [], []
        self.undo, self.redo = [], []

    # ---- helpers
    def el(self, i):
        for e in self.doc["els"]:
            if e["id"] == i:
                return e
        return None

    def live(self, v):
        return [i for i in v if self.el(i) is not None]

    def visible(self):
        t = self.live(self.tids)
        out = []
        for e in self.doc["els"]:
            if e["hidden"]:
                continue
            if self.tmode == 1 and e["id"] in t:
                continue
            if self.tmode == 2 and e["id"] not in t:
                continue
            out.append(e["id"])
        return out

    def setsel(self, now):
        self.prev = self.live(self.sel)
        self.sel = list(now)

    def step(self, mutate):
        """run mutate(): one undo step"""
        before = copy.deepcopy(self.doc)
        mutate()
        self.undo.append(before)
        self.redo = []

    def newel(self, kind, a, b, c, d):
        i = self.doc["nel"]
        self.doc["nel"] += 1
        self.doc["els"].append({"id": i, "kind": kind, "p": [a, b, c, d], "hidden": False, "group": 0})
        return i

    @staticmethod
    def no(cmd, why):
        return (False, "%s: %s" % (cmd, why))

    @staticmethod
    def yes(cmd, text):
        return (True, "%s: %s" % (cmd, text))

    # ---- the dump
    def dump(self):
        o = []
        for e in self.doc["els"]:
            o.append("element %d %s %d %d %d %d hidden=%d group=%d" % ((e["id"], NAMES[e["kind"]]) + tuple(e["p"]) + (1 if e["hidden"] else 0, e["group"])))
        for g in self.doc["groups"]:
            o.append("group %d %s %s" % (g["id"], g["kind"], idlist(g["members"])))
        for s in self.doc["saved"]:
            o.append("saved %s %s" % (s[0], idlist(s[1])))
        o.append("types " + ",".join(self.doc["types"]))
        o.append("columns %s hidden=%s" % (",".join(self.doc["cols"]), "".join("1" if h else "0" for h in self.doc["hid"])))
        for r in self.doc["rows"]:
            o.append("row " + "|".join(r))
        o.append("selection " + idlist(self.live(self.sel)))
        o.append("previous " + idlist(self.live(self.prev)))
        o.append("temporary %s %s" % (["none", "hide", "isolate"][self.tmode], idlist(self.live(self.tids))))
        o.append("visible %d" % len(self.visible()))
        o.append("clipboard %d" % len(self.clip))
        o.append("view %s back=%d forward=%d" % (ztext(self.zoom), len(self.back), len(self.fwd)))
        return "\n".join(o) + "\n"

    # ---- the commands
    def run(self, line):
        w = line.split(" ")
        cmd = w[0]
        if cmd == "":
            return self.no("(empty)", "empty command")
        if any(t == "" for t in w):
            return self.no(cmd, "empty word")
        a = w[1:]
        fn = getattr(self, "c_" + cmd, None)
        if fn is None or cmd in ("run", "step"):
            return self.no(cmd, "unknown command")
        return fn(cmd, a)

    def nums(self, cmd, a, n, usage):
        if len(a) != n:
            return None, self.no(cmd, "expects " + usage)
        v = [whole(t) for t in a]
        if any(x is None for x in v):
            return None, self.no(cmd, "the arguments must be whole numbers of at most 9 digits")
        return v, None

    def c_undo(self, cmd, a):
        if a:
            return self.no(cmd, "takes no arguments")
        if not self.undo:
            return self.no(cmd, "nothing to undo")
        self.redo.append(copy.deepcopy(self.doc))
        self.doc = self.undo.pop()
        return self.yes(cmd, "step %d undone" % (len(self.undo) + 1))

    c_u = c_undo

    def c_redo(self, cmd, a):
        if a:
            return self.no(cmd, "takes no arguments")
        if not self.redo:
            return self.no(cmd, "nothing to redo")
        self.undo.append(copy.deepcopy(self.doc))
        self.doc = self.redo.pop()
        return self.yes(cmd, "step %d redone" % len(self.undo))

    def c_line(self, cmd, a):
        v, bad = self.nums(cmd, a, 4, "x1 y1 x2 y2")
        if bad:
            return bad
        if any(abs(x) > LIMIT for x in v):
            return self.no(cmd, "coordinate out of range")
        dx, dy = v[2] - v[0], v[3] - v[1]
        if dx == 0 and dy == 0:
            return self.no(cmd, "the end points coincide")
        box = []
        self.step(lambda: box.append(self.newel(0, *v)))
        return self.yes(cmd, "element %d length2 %d" % (box[0], dx * dx + dy * dy))

    def c_rect(self, cmd, a):
        v, bad = self.nums(cmd, a, 4, "x1 y1 x2 y2")
        if bad:
            return bad
        if any(abs(x) > LIMIT for x in v):
            return self.no(cmd, "coordinate out of range")
        dx, dy = abs(v[2] - v[0]), abs(v[3] - v[1])
        if dx == 0 or dy == 0:
            return self.no(cmd, "the corners must differ in both coordinates")
        box = []
        self.step(lambda: box.append(self.newel(1, *v)))
        return self.yes(cmd, "element %d area %d perimeter %d" % (box[0], dx * dy, 2 * (dx + dy)))

    def c_circle(self, cmd, a):
        v, bad = self.nums(cmd, a, 3, "x y r")
        if bad:
            return bad
        if any(abs(x) > LIMIT for x in v):
            return self.no(cmd, "coordinate out of range")
        if v[2] <= 0:
            return self.no(cmd, "the radius must be positive")
        box = []
        self.step(lambda: box.append(self.newel(2, v[0], v[1], v[2], 0)))
        return self.yes(cmd, "element %d area_pi %d" % (box[0], v[2] * v[2]))

    def c_ellipse(self, cmd, a):
        v, bad = self.nums(cmd, a, 4, "x y a b")
        if bad:
            return bad
        if any(abs(x) > LIMIT for x in v):
            return self.no(cmd, "coordinate out of range")
        if v[2] <= 0 or v[3] <= 0:
            return self.no(cmd, "both semi-axes must be positive")
        box = []
        self.step(lambda: box.append(self.newel(3, *v)))
        return self.yes(cmd, "element %d area_pi %d major %d" % (box[0], v[2] * v[3], max(v[2], v[3])))

    def c_select(self, cmd, a):
        if not a:
            return self.no(cmd, "expects element numbers or none")
        ids = []
        if a != ["none"]:
            v = [whole(t) for t in a]
            if any(x is None for x in v):
                return self.no(cmd, "the arguments must be whole numbers of at most 9 digits")
            for x in v:
                if x < 1 or self.el(x) is None:
                    return self.no(cmd, "element %d does not exist" % x)
            ids = sorted(set(v))
        self.setsel(ids)
        return self.yes(cmd, "%d elements selected" % len(ids))

    def c_select_prev(self, cmd, a):
        if a:
            return self.no(cmd, "takes no arguments")
        p = self.live(self.prev)
        if not p:
            return self.no(cmd, "no earlier selection")
        self.setsel(p)
        return self.yes(cmd, "%d elements selected" % len(p))

    def c_savesel(self, cmd, a):
        if len(a) != 1:
            return self.no(cmd, "expects a name")
        if not ok_name(a[0]):
            return self.no(cmd, "the name must be 1 to 32 letters, digits, underscore or minus")
        now = self.live(self.sel)
        if not now:
            return self.no(cmd, "nothing is selected")
        known = [s for s in self.doc["saved"] if s[0] == a[0]]
        if not known and len(self.doc["saved"]) >= 8:
            return self.no(cmd, "at most 8 saved selections")

        def do():
            if known:
                for s in self.doc["saved"]:
                    if s[0] == a[0]:
                        s[1] = list(now)
            else:
                self.doc["saved"].append([a[0], list(now)])
        self.step(do)
        return self.yes(cmd, "%s holds %d elements" % (a[0], len(now)))

    def c_loadsel(self, cmd, a):
        if len(a) != 1:
            return self.no(cmd, "expects a name")
        if not ok_name(a[0]):
            return self.no(cmd, "the name must be 1 to 32 letters, digits, underscore or minus")
        known = [s for s in self.doc["saved"] if s[0] == a[0]]
        if not known:
            return self.no(cmd, "no saved selection " + a[0])
        now = self.live(known[0][1])
        if not now:
            return self.no(cmd, "the saved selection has no elements left")
        self.setsel(now)
        return self.yes(cmd, "%d elements selected" % len(now))

    def group(self, cmd, a, kind):
        if len(a) < 2:
            return self.no(cmd, "expects at least two element numbers")
        v = [whole(t) for t in a]
        if any(x is None for x in v):
            return self.no(cmd, "the arguments must be whole numbers of at most 9 digits")
        seen = []
        for x in v:
            e = self.el(x) if x >= 1 else None
            if e is None:
                return self.no(cmd, "element %d does not exist" % x)
            if x in seen:
                return self.no(cmd, "element %d is listed twice" % x)
            if e["group"] != 0:
                return self.no(cmd, "element %d already belongs to a group" % x)
            seen.append(x)
        ids = sorted(seen)
        box = []

        def do():
            g = self.doc["ngrp"]
            self.doc["ngrp"] += 1
            for i in ids:
                self.el(i)["group"] = g
            self.doc["groups"].append({"id": g, "kind": kind, "members": ids})
            box.append(g)
        self.step(do)
        return self.yes(cmd, "group %d of %d elements" % (box[0], len(ids)))

    def c_model_group(self, cmd, a):
        return self.group(cmd, a, "model")

    def c_detail_group(self, cmd, a):
        return self.group(cmd, a, "detail")

    def c_ungroup(self, cmd, a):
        v, bad = self.nums(cmd, a, 1, "a group number")
        if bad:
            return bad
        gs = [g for g in self.doc["groups"] if g["id"] == v[0]]
        if not gs:
            return self.no(cmd, "group %d does not exist" % v[0])
        g = gs[0]

        def do():
            for i in g["members"]:
                self.el(i)["group"] = 0
            self.doc["groups"] = [x for x in self.doc["groups"] if x["id"] != v[0]]
        n = len(g["members"])
        self.step(do)
        return self.yes(cmd, "group %d released %d elements" % (v[0], n))

    def c_hide(self, cmd, a):
        if a:
            return self.no(cmd, "takes no arguments")
        now = self.live(self.sel)
        if not now:
            return self.no(cmd, "nothing is selected")
        for i in now:
            if self.el(i)["hidden"]:
                return self.no(cmd, "element %d is already hidden" % i)

        def do():
            for i in now:
                self.el(i)["hidden"] = True
        self.step(do)
        return self.yes(cmd, "%d elements hidden" % len(now))

    def c_temp_hide(self, cmd, a):
        return self.temp(cmd, a, 1, "%d elements hidden for now")

    def c_temp_isolate(self, cmd, a):
        return self.temp(cmd, a, 2, "%d elements isolated for now")

    def temp(self, cmd, a, mode, fmt):
        if a:
            return self.no(cmd, "takes no arguments")
        now = self.live(self.sel)
        if not now:
            return self.no(cmd, "nothing is selected")
        self.tmode, self.tids = mode, now
        return self.yes(cmd, fmt % len(now))

    def c_temp_reset(self, cmd, a):
        if a:
            return self.no(cmd, "takes no arguments")
        if self.tmode == 0:
            return self.no(cmd, "no temporary hide or isolate is active")
        self.tmode, self.tids = 0, []
        return self.yes(cmd, "the temporary state is cleared")

    def c_temp_apply(self, cmd, a):
        if a:
            return self.no(cmd, "takes no arguments")
        if self.tmode == 0:
            return self.no(cmd, "no temporary hide or isolate is active")
        t = self.live(self.tids)
        mode = self.tmode
        box = []

        def do():
            n = 0
            for e in self.doc["els"]:
                hit = (mode == 1 and e["id"] in t) or (mode == 2 and e["id"] not in t)
                if hit and not e["hidden"]:
                    e["hidden"] = True
                    n += 1
            box.append(n)
        self.step(do)
        self.tmode, self.tids = 0, []
        return self.yes(cmd, "%d elements hidden" % box[0])

    def c_cut(self, cmd, a):
        if a:
            return self.no(cmd, "takes no arguments")
        now = self.live(self.sel)
        if not now:
            return self.no(cmd, "nothing is selected")
        for i in now:
            if self.el(i)["group"] != 0:
                return self.no(cmd, "element %d belongs to a group" % i)
        self.setsel([])

        def do():
            self.clip = [copy.deepcopy(e) for e in self.doc["els"] if e["id"] in now]
            self.doc["els"] = [e for e in self.doc["els"] if e["id"] not in now]
        self.step(do)
        return self.yes(cmd, "%d elements moved to the clipboard" % len(now))

    def c_paste(self, cmd, a):
        v, bad = self.nums(cmd, a, 2, "dx dy")
        if bad:
            return bad
        if abs(v[0]) > LIMIT or abs(v[1]) > LIMIT:
            return self.no(cmd, "offset out of range")
        if not self.clip:
            return self.no(cmd, "the clipboard is empty")
        moved = []
        for e in self.clip:
            p = list(e["p"])
            p[0] += v[0]
            p[1] += v[1]
            if e["kind"] <= 1:
                p[2] += v[0]
                p[3] += v[1]
            if any(abs(p[k]) > LIMIT for k in range(4 if e["kind"] <= 1 else 2)):
                return self.no(cmd, "coordinate out of range")
            moved.append((e["kind"], p))
        ids = []

        def do():
            for k, p in moved:
                ids.append(self.newel(k, *p))
        self.step(do)
        self.setsel(ids)
        return self.yes(cmd, "%d elements from %d" % (len(ids), ids[0]))

    def types(self, cmd, a, dup):
        if len(a) != 2:
            return self.no(cmd, "expects the old and the new name")
        if not (ok_name(a[0]) and ok_name(a[1])):
            return self.no(cmd, "a name must be 1 to 32 letters, digits, underscore or minus")
        ts = self.doc["types"]
        if a[0] not in ts:
            return self.no(cmd, "type %s does not exist" % a[0])
        at = ts.index(a[0])
        clash = any(i != at and t.lower() == a[1].lower() for i, t in enumerate(ts))
        if dup:
            if any(t.lower() == a[1].lower() for t in ts):
                return self.no(cmd, "a type with that name exists")
            if len(ts) >= 10:
                return self.no(cmd, "at most 10 types")
            self.step(lambda: ts.append(a[1]))
            return self.yes(cmd, "%s from %s" % (a[1], a[0]))
        if at == 0:
            return self.no(cmd, "the Default type cannot be renamed")
        if a[0] == a[1]:
            return self.no(cmd, "the name is unchanged")
        if clash:
            return self.no(cmd, "a type with that name exists")
        self.step(lambda: ts.__setitem__(at, a[1]))
        return self.yes(cmd, "%s is now %s" % (a[0], a[1]))

    def c_type_dup(self, cmd, a):
        return self.types(cmd, a, True)

    def c_type_rename(self, cmd, a):
        return self.types(cmd, a, False)

    def c_sched_row(self, cmd, a):
        if a:
            return self.no(cmd, "takes no arguments")
        if len(self.doc["rows"]) >= 20:
            return self.no(cmd, "at most 20 rows")
        self.step(lambda: self.doc["rows"].append([""] * len(self.doc["cols"])))
        return self.yes(cmd, "row %d" % len(self.doc["rows"]))

    def c_sched_col(self, cmd, a):
        if len(a) != 1:
            return self.no(cmd, "expects a name")
        if not ok_name(a[0]):
            return self.no(cmd, "the name must be 1 to 32 letters, digits, underscore or minus")
        if any(c.lower() == a[0].lower() for c in self.doc["cols"]):
            return self.no(cmd, "a column with that name exists")
        if len(self.doc["cols"]) >= 8:
            return self.no(cmd, "at most 8 columns")

        def do():
            self.doc["cols"].append(a[0])
            self.doc["hid"].append(False)
            for r in self.doc["rows"]:
                r.append("")
        self.step(do)
        return self.yes(cmd, "column %d %s" % (len(self.doc["cols"]), a[0]))

    def c_sched_del_col(self, cmd, a):
        v, bad = self.nums(cmd, a, 1, "a column number")
        if bad:
            return bad
        n = len(self.doc["cols"])
        if v[0] < 1 or v[0] > n:
            return self.no(cmd, "no column %d" % v[0])
        if n == 1:
            return self.no(cmd, "the last column cannot be deleted")
        i = v[0] - 1
        name = self.doc["cols"][i]

        def do():
            del self.doc["cols"][i]
            del self.doc["hid"][i]
            for r in self.doc["rows"]:
                del r[i]
        self.step(do)
        return self.yes(cmd, "column %d %s removed" % (v[0], name))

    def c_sched_hide(self, cmd, a):
        v, bad = self.nums(cmd, a, 1, "a column number")
        if bad:
            return bad
        n = len(self.doc["cols"])
        if v[0] < 1 or v[0] > n:
            return self.no(cmd, "no column %d" % v[0])
        i = v[0] - 1
        if self.doc["hid"][i]:
            return self.no(cmd, "column %d is already hidden" % v[0])
        if sum(1 for h in self.doc["hid"] if not h) == 1:
            return self.no(cmd, "a column must stay visible")
        self.step(lambda: self.doc["hid"].__setitem__(i, True))
        return self.yes(cmd, "column %d hidden" % v[0])

    def c_sched_unhide(self, cmd, a):
        if a:
            return self.no(cmd, "takes no arguments")
        k = sum(1 for h in self.doc["hid"] if h)
        if k == 0:
            return self.no(cmd, "no column is hidden")
        self.step(lambda: self.doc["hid"].__setitem__(slice(None), [False] * len(self.doc["hid"])))
        return self.yes(cmd, "%d columns shown" % k)

    def cell(self, cmd, a, setting):
        if len(a) != (3 if setting else 2):
            return self.no(cmd, "expects row column text" if setting else "expects row column")
        r, c = whole(a[0]), whole(a[1])
        if r is None or c is None:
            return self.no(cmd, "the row and column must be whole numbers of at most 9 digits")
        if r < 1 or r > len(self.doc["rows"]):
            return self.no(cmd, "no row %d" % r)
        if c < 1 or c > len(self.doc["cols"]):
            return self.no(cmd, "no column %d" % c)
        if setting and not ok_cell(a[2]):
            return self.no(cmd, "the text must be 1 to 16 letters, digits, dot, underscore or minus")
        if not setting and self.doc["rows"][r - 1][c - 1] == "":
            return self.no(cmd, "the cell is already empty")
        self.step(lambda: self.doc["rows"][r - 1].__setitem__(c - 1, a[2] if setting else ""))
        return self.yes(cmd, "row %d column %d" % (r, c))

    def c_sched_set(self, cmd, a):
        return self.cell(cmd, a, True)

    def c_sched_clear(self, cmd, a):
        return self.cell(cmd, a, False)

    def c_zoom_out(self, cmd, a):
        if a:
            return self.no(cmd, "takes no arguments")
        n, d = self.zoom[0], self.zoom[1] * 2
        g = gcd(n, d)
        n, d = n // g, d // g
        if n * 1024 < d:
            return self.no(cmd, "the zoom cannot go below 1/1024")
        return self.setzoom(cmd, (n, d))

    def setzoom(self, cmd, z):
        self.back.append(self.zoom)
        self.fwd = []
        self.zoom = z
        return self.yes(cmd, "zoom " + ztext(z))

    def c_zoom_fit(self, cmd, a):
        if a:
            return self.no(cmd, "takes no arguments")
        vis = self.visible()
        if not vis:
            return self.no(cmd, "nothing is visible")
        xs, ys = [], []
        for i in vis:
            e = self.el(i)
            p = e["p"]
            if e["kind"] <= 1:
                xs += [p[0], p[2]]
                ys += [p[1], p[3]]
            else:
                rx = p[2]
                ry = p[2] if e["kind"] == 2 else p[3]
                xs += [p[0] - rx, p[0] + rx]
                ys += [p[1] - ry, p[1] + ry]
        w, h = max(xs) - min(xs), max(ys) - min(ys)
        if w == 0 or h == 0:
            return self.no(cmd, "the visible extent has no area")
        n, d = (1000, w) if 1000 * h <= 600 * w else (600, h)
        g = gcd(n, d)
        return self.setzoom(cmd, (n // g, d // g))

    def c_zoom_prev(self, cmd, a):
        if a:
            return self.no(cmd, "takes no arguments")
        if not self.back:
            return self.no(cmd, "no earlier zoom")
        self.fwd.append(self.zoom)
        self.zoom = self.back.pop()
        return self.yes(cmd, "zoom " + ztext(self.zoom))

    def c_zoom_next(self, cmd, a):
        if a:
            return self.no(cmd, "takes no arguments")
        if not self.fwd:
            return self.no(cmd, "no later zoom")
        self.back.append(self.zoom)
        self.zoom = self.fwd.pop()
        return self.yes(cmd, "zoom " + ztext(self.zoom))
