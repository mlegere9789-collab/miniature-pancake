#!/usr/bin/env python3
"""Independent model of the census103 family (geometry edit commands with undo).

Written from the command table in gen_censusonehundredthree.py and from public mathematics only: areas by a fan of triangles from the first node,
circle radius from chord and sagitta (r = (c/2)^2 + s^2) / (2 s) with exact fractions, edge shifts by a quarter-turn rotation of the edge direction,
zoom by exact fractions. It shares no code with the C++ it checks.
"""
import copy
from fractions import Fraction

LIMIT = 99999
MAX_NODES = 12
VIEW_W, VIEW_H = 1000, 600
NAME_CHARS = set("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")


def fan_area2(pts):
    """Twice the signed area as the sum of the triangles (p0, pi, pi+1)."""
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


def frac_text(fr):
    fr = Fraction(fr)
    return str(fr.numerator) if fr.denominator == 1 else "%d/%d" % (fr.numerator, fr.denominator)


def ok_coord(*vals):
    return all(-LIMIT <= v <= LIMIT for v in vals)


def new_state():
    return {"polys": [], "morphs": [], "meshes": [], "windows": [], "profiles": [], "origin": (0, 0), "cursor": (0, 0), "tracker": (0, 0),
            "np": 1, "nm": 1, "nh": 1, "nw": 1}


def dump_state(st):
    out = []
    for p in st["polys"]:
        out.append("poly %d v=%s b=%s area2=%d" % (p["id"], ";".join("%d,%d" % q for q in p["v"]), ",".join(str(b) for b in p["b"]), fan_area2(p["v"])))
    for m in st["morphs"]:
        out.append("morph %d v=%s z=%d,%d top=%d bottom=%d sides=%s vol2=%d" % (m["id"], ";".join("%d,%d" % q for q in m["v"]), m["z0"], m["z1"], m["top"], m["bottom"],
                                                                              ",".join(str(f) for f in m["sides"]), fan_area2(m["v"]) * (m["z1"] - m["z0"])))
    for h in st["meshes"]:
        out.append("mesh %d pts=%s zsum=%d" % (h["id"], ";".join("%d,%d,%d" % q for q in h["pts"]), sum(q[2] for q in h["pts"])))
    for w in st["windows"]:
        out.append("window %d wall=%d,%d,%d,%d at=%d,%d flipped=%d" % (w["id"], w["a"][0], w["a"][1], w["b"][0], w["b"][1], w["at"][0], w["at"][1], w["flipped"]))
    for p in st["profiles"]:
        out.append("profile %s v=%s b=%s area2=%d" % (p["name"], ";".join("%d,%d" % q for q in p["v"]), ",".join(str(b) for b in p["b"]), fan_area2(p["v"])))
    out.append("origin %d %d" % st["origin"])
    out.append("cursor %d %d" % st["cursor"])
    out.append("tracker %d %d" % st["tracker"])
    out.append("relative %d %d" % (st["cursor"][0] - st["tracker"][0], st["cursor"][1] - st["tracker"][1]))
    return "\n".join(out) + "\n"


def edge_dir(v, i):
    a, b = v[i], v[(i + 1) % len(v)]
    dx, dy = b[0] - a[0], b[1] - a[1]
    if (dx == 0) == (dy == 0):
        return None
    return dx, dy


def shift_edge(v, i, d):
    """Outward = the direction rotated a quarter turn clockwise. Returns (new nodes, None) or (None, reason)."""
    e = edge_dir(v, i)
    if e is None:
        return None, "edge is not horizontal or vertical"
    ux = (e[0] > 0) - (e[0] < 0)
    uy = (e[1] > 0) - (e[1] < 0)
    nx, ny = uy * d, -ux * d   # clockwise quarter turn of (ux, uy) is (uy, -ux)
    r = list(v)
    for k in (i, (i + 1) % len(v)):
        r[k] = (v[k][0] + nx, v[k][1] + ny)
        if not ok_coord(*r[k]):
            return None, "coordinate out of range"
    if fan_area2(r) <= 0:
        return None, "the polygon would lose its area"
    return r, None


class Model:
    def __init__(self):
        self.st = new_state()
        self.saved = new_state()
        self.sel = 0
        self.view = (0, 0, Fraction(1))
        self.hist = []
        self.undo = []
        self.redo = []

    # ------------------------------------------------------------------------------------------------------------------------------ helpers
    def dump(self):
        sel = "-" if self.sel == 0 else str(self.sel)
        return dump_state(self.st) + "selection %s\nview %d %d %s hist=%d\n" % (sel, self.view[0], self.view[1], frac_text(self.view[2]), len(self.hist))

    def poly(self, n):
        return next((p for p in self.st["polys"] if p["id"] == n), None)

    def morph(self, n):
        return next((m for m in self.st["morphs"] if m["id"] == n), None)

    def record(self):
        self.undo.append(copy.deepcopy(self.st))
        self.redo = []

    def keep_sel(self):
        if self.sel and self.poly(self.sel) is None:
            self.sel = 0

    # ------------------------------------------------------------------------------------------------------------------------------ run
    def run(self, line):
        """Returns (accepted, message)."""
        words = line.split(" ")
        cmd = words[0]
        if cmd == "":
            return False, "(empty): empty command"
        if any(w == "" for w in words):
            return False, cmd + ": empty word"
        args = words[1:]
        ok, text = self.dispatch(cmd, args)
        return ok, cmd + ": " + text

    def dispatch(self, cmd, a):
        table = {"poly_new": self.poly_new, "mesh_new": self.mesh_new, "window_new": self.window_new, "window_flip": self.window_flip,
                 "local_origin": self.origin_cmd, "point": self.origin_cmd, "profile_create": self.profile_create, "mesh_delete_points": self.mesh_delete,
                 "delete_node": self.poly_edit, "move_node": self.poly_edit, "move_edge": self.poly_edit, "chamfer": self.poly_edit, "curve_edge": self.poly_edit,
                 "morph_new": self.morph_edit, "divide_edge": self.morph_edit, "split_morph": self.morph_edit,
                 "pull_face": self.face_cmd, "offset_face": self.face_cmd, "flip_face": self.face_cmd}
        if cmd in ("undo", "redo"):
            if a:
                return False, "takes no arguments"
            src, dst = (self.undo, self.redo) if cmd == "undo" else (self.redo, self.undo)
            if not src:
                return False, "nothing to " + cmd
            dst.append(copy.deepcopy(self.st))
            self.st = src.pop()
            self.keep_sel()
            return True, "done"
        if cmd == "select":
            if len(a) != 1:
                return False, "needs one polygon number or none"
            if a[0] == "none":
                self.sel = 0
                return True, "none"
            n = to_int(a[0])
            if n is None:
                return False, "bad number"
            if self.poly(n) is None:
                return False, "no such polygon"
            self.sel = n
            return True, str(n)
        if cmd in ("save", "revert", "tracker_reset", "fit_window", "fit_selection", "previous_zoom"):
            if a:
                return False, "takes no arguments"
            return getattr(self, "c_" + cmd)()
        if cmd in table:
            return table[cmd](cmd, a)
        return False, "unknown command"

    # ------------------------------------------------------------------------------------------------------------------------------ no-argument commands
    def c_save(self):
        self.saved = copy.deepcopy(self.st)
        return True, "saved"

    def c_revert(self):
        if dump_state(self.st) == dump_state(self.saved):
            return False, "nothing changed since the last save"
        self.record()
        self.st = copy.deepcopy(self.saved)
        self.keep_sel()
        return True, "restored"

    def c_tracker_reset(self):
        if self.st["tracker"] == self.st["cursor"]:
            return False, "the tracker origin is already at the point"
        self.record()
        self.st["tracker"] = self.st["cursor"]
        return True, "%d %d" % self.st["tracker"]

    def view_text(self):
        return "centre2 %d %d zoom %s" % (self.view[0], self.view[1], frac_text(self.view[2]))

    def c_previous_zoom(self):
        if not self.hist:
            return False, "no earlier view"
        self.view = self.hist.pop()
        return True, self.view_text()

    def fit(self, pts, empty_msg):
        if not pts:
            return False, empty_msg
        xs = [p[0] for p in pts]
        ys = [p[1] for p in pts]
        width, height = max(xs) - min(xs), max(ys) - min(ys)
        zoom = min(Fraction(VIEW_W, width), Fraction(VIEW_H, height))
        self.hist.append(self.view)
        self.view = (min(xs) + max(xs), min(ys) + max(ys), zoom)
        return True, self.view_text()

    def c_fit_window(self):
        return self.fit([q for p in self.st["polys"] for q in p["v"]], "nothing to fit")

    def c_fit_selection(self):
        return self.fit([q for p in self.st["polys"] if p["id"] == self.sel for q in p["v"]], "nothing selected")

    # ------------------------------------------------------------------------------------------------------------------------------ creation
    def poly_new(self, cmd, a):
        if len(a) % 2 or len(a) < 6 or len(a) > 2 * MAX_NODES:
            return False, "needs 3 to 12 nodes as pairs of numbers"
        nums = [to_int(t) for t in a]
        if None in nums:
            return False, "bad number"
        if not ok_coord(*nums):
            return False, "coordinate out of range"
        pts = [(nums[i], nums[i + 1]) for i in range(0, len(nums), 2)]
        ar = fan_area2(pts)
        if ar == 0:
            return False, "the polygon has no area"
        if ar < 0:
            pts.reverse()
        self.record()
        pid = self.st["np"]
        self.st["np"] += 1
        self.st["polys"].append({"id": pid, "v": pts, "b": [0] * len(pts)})
        return True, "polygon %d area2 %d" % (pid, abs(ar))

    def mesh_new(self, cmd, a):
        if len(a) % 3 or len(a) < 9 or len(a) > 3 * MAX_NODES:
            return False, "needs 3 to 12 points as triples of numbers"
        nums = [to_int(t) for t in a]
        if None in nums:
            return False, "bad number"
        if not ok_coord(*nums):
            return False, "coordinate out of range"
        self.record()
        mid = self.st["nh"]
        self.st["nh"] += 1
        self.st["meshes"].append({"id": mid, "pts": [tuple(nums[i:i + 3]) for i in range(0, len(nums), 3)]})
        return True, "mesh %d points %d" % (mid, len(nums) // 3)

    def window_new(self, cmd, a):
        if len(a) != 6:
            return False, "needs six numbers"
        n = [to_int(t) for t in a]
        if None in n:
            return False, "bad number"
        if not ok_coord(*n):
            return False, "coordinate out of range"
        horizontal = n[1] == n[3]
        vertical = n[0] == n[2]
        if horizontal == vertical:
            return False, "the wall must be horizontal or vertical"
        lo, hi = (min(n[0], n[2]), max(n[0], n[2])) if horizontal else (min(n[1], n[3]), max(n[1], n[3]))
        along = n[4] if horizontal else n[5]
        if not lo <= along <= hi:
            return False, "the window is outside the wall"
        self.record()
        wid = self.st["nw"]
        self.st["nw"] += 1
        self.st["windows"].append({"id": wid, "a": (n[0], n[1]), "b": (n[2], n[3]), "at": (n[4], n[5]), "flipped": 0})
        return True, "window %d" % wid

    def window_flip(self, cmd, a):
        if len(a) != 1:
            return False, "needs one window number"
        n = to_int(a[0])
        if n is None:
            return False, "bad number"
        w = next((x for x in self.st["windows"] if x["id"] == n), None)
        if w is None:
            return False, "no such window"
        if w["a"][1] == w["b"][1]:
            at = (w["at"][0], 2 * w["a"][1] - w["at"][1])
        else:
            at = (2 * w["a"][0] - w["at"][0], w["at"][1])
        if not ok_coord(*at):
            return False, "coordinate out of range"
        self.record()
        w = next(x for x in self.st["windows"] if x["id"] == n)
        w["at"] = at
        w["flipped"] = 1 - w["flipped"]
        return True, "at %d %d flipped %d" % (at[0], at[1], w["flipped"])

    def origin_cmd(self, cmd, a):
        if len(a) != 2:
            return False, "needs two numbers"
        n = [to_int(t) for t in a]
        if None in n:
            return False, "bad number"
        if not ok_coord(*n):
            return False, "coordinate out of range"
        if cmd == "local_origin":
            if self.st["origin"] == (n[0], n[1]):
                return False, "the origin is already there"
            self.record()
            self.st["origin"] = (n[0], n[1])
            return True, "%d %d" % (n[0], n[1])
        r = (self.st["origin"][0] + n[0], self.st["origin"][1] + n[1])
        if not ok_coord(*r):
            return False, "coordinate out of range"
        self.record()
        self.st["cursor"] = r
        return True, "%d %d" % r

    def profile_create(self, cmd, a):
        if len(a) != 1:
            return False, "needs one name"
        if self.sel == 0:
            return False, "nothing selected"
        name = a[0]
        if not (1 <= len(name) <= 32 and all(c in NAME_CHARS for c in name)):
            return False, "bad name"
        if any(p["name"].lower() == name.lower() for p in self.st["profiles"]):
            return False, "name already used"
        src = self.poly(self.sel)
        self.record()
        self.st["profiles"].append({"name": name, "v": list(src["v"]), "b": list(src["b"])})
        return True, "%s area2 %d" % (name, fan_area2(src["v"]))

    def mesh_delete(self, cmd, a):
        if len(a) < 2:
            return False, "needs a mesh number and point numbers"
        n = [to_int(t) for t in a]
        if None in n:
            return False, "bad number"
        h = next((x for x in self.st["meshes"] if x["id"] == n[0]), None)
        if h is None:
            return False, "no such mesh"
        count = len(h["pts"])
        if any(not 1 <= i <= count for i in n[1:]):
            return False, "no such point"
        drop = set(n[1:])
        kept = [q for i, q in enumerate(h["pts"], 1) if i not in drop]
        if len(kept) < 3:
            return False, "a mesh keeps at least 3 points"
        self.record()
        h["pts"] = kept
        return True, "%d points left, zsum %d" % (len(kept), sum(q[2] for q in kept))

    # ------------------------------------------------------------------------------------------------------------------------------ polygon edits
    def poly_edit(self, cmd, a):
        want = {"delete_node": 2, "move_node": 4}.get(cmd, 3)
        if len(a) != want:
            return False, "needs %d numbers" % want
        n = [to_int(t) for t in a]
        if None in n:
            return False, "bad number"
        p = self.poly(n[0])
        if p is None:
            return False, "no such polygon"
        cnt = len(p["v"])
        if not 1 <= n[1] <= cnt:
            return False, "no such node" if cmd in ("delete_node", "move_node", "chamfer") else "no such edge"
        k = n[1] - 1
        v, b = list(p["v"]), list(p["b"])
        info = None
        if cmd == "delete_node":
            if cnt == 3:
                return False, "a polygon keeps at least 3 nodes"
            before = (k - 1) % cnt
            nb = [0 if u == before else b[u] for u in range(cnt) if u != k]
            v, b = [q for u, q in enumerate(v) if u != k], nb
        elif cmd == "move_node":
            if n[2] == 0 and n[3] == 0:
                return False, "no movement"
            v[k] = (v[k][0] + n[2], v[k][1] + n[3])
            if not ok_coord(*v[k]):
                return False, "coordinate out of range"
        elif cmd == "move_edge":
            if n[2] == 0:
                return False, "no movement"
            v, why = shift_edge(v, k, n[2])
            if why:
                return False, why
        elif cmd == "chamfer":
            prev, nxt = (k - 1) % cnt, (k + 1) % cnt
            if b[prev] != 0 or b[k] != 0:
                return False, "an edge at the node is curved"
            ux, uy = p["v"][prev][0] - p["v"][k][0], p["v"][prev][1] - p["v"][k][1]
            wx, wy = p["v"][nxt][0] - p["v"][k][0], p["v"][nxt][1] - p["v"][k][1]
            horiz_vert = (uy == 0 and ux != 0 and wx == 0 and wy != 0)
            vert_horiz = (ux == 0 and uy != 0 and wy == 0 and wx != 0)
            if not (horiz_vert or vert_horiz):
                return False, "the node is not a right-angle corner"
            if n[2] < 1:
                return False, "the distance must be positive"
            if n[2] >= abs(ux + uy) or n[2] >= abs(wx + wy):
                return False, "the distance reaches the next node"
            if cnt + 1 > MAX_NODES:
                return False, "too many nodes"
            sg = lambda t: (t > 0) - (t < 0)  # noqa: E731
            q1 = (p["v"][k][0] + sg(ux) * n[2], p["v"][k][1] + sg(uy) * n[2])
            q2 = (p["v"][k][0] + sg(wx) * n[2], p["v"][k][1] + sg(wy) * n[2])
            v = v[:k] + [q1, q2] + v[k + 1:]
            b = b[:k] + [0] + b[k:]
        else:   # curve_edge
            e = edge_dir(p["v"], k)
            if e is None:
                return False, "edge is not horizontal or vertical"
            chord = abs(e[0] + e[1])
            if 2 * abs(n[2]) > chord:
                return False, "the bulge is more than a half circle"
            if n[2] == b[k]:
                return False, "the edge already has this bulge"
            b[k] = n[2]
            if n[2] == 0:
                info = "straight"
            else:
                radius = (Fraction(chord, 2) ** 2 + n[2] ** 2) / (2 * abs(n[2]))
                info = "radius " + frac_text(radius)
        if fan_area2(v) <= 0:
            return False, "the polygon would lose its area"
        self.record()
        p["v"], p["b"] = v, b
        return True, info if info else "area2 %d" % fan_area2(v)

    # ------------------------------------------------------------------------------------------------------------------------------ morph edits
    def morph_edit(self, cmd, a):
        want = 2 if cmd == "split_morph" else 3
        if len(a) != want:
            return False, "needs %d numbers" % want
        n = [to_int(t) for t in a]
        if None in n:
            return False, "bad number"
        if cmd == "morph_new":
            p = self.poly(n[0])
            if p is None:
                return False, "no such polygon"
            if not ok_coord(n[1], n[2]):
                return False, "coordinate out of range"
            if n[1] >= n[2]:
                return False, "the bottom must be below the top"
            self.record()
            mid = self.st["nm"]
            self.st["nm"] += 1
            self.st["morphs"].append({"id": mid, "v": list(p["v"]), "z0": n[1], "z1": n[2], "top": 0, "bottom": 0, "sides": [0] * len(p["v"])})
            return True, "morph %d volume2 %d" % (mid, fan_area2(p["v"]) * (n[2] - n[1]))
        m = self.morph(n[0])
        if m is None:
            return False, "no such morph"
        if cmd == "split_morph":
            if not m["z0"] < n[1] < m["z1"]:
                return False, "the cut is not inside the morph"
            self.record()
            m = self.morph(n[0])
            upper = copy.deepcopy(m)
            upper["id"] = self.st["nm"]
            self.st["nm"] += 1
            upper["z0"] = n[1]
            m["z1"] = n[1]
            self.st["morphs"].append(upper)
            ar = fan_area2(m["v"])
            return True, "morphs %d %d volume2 %d %d" % (m["id"], upper["id"], ar * (m["z1"] - m["z0"]), ar * (upper["z1"] - upper["z0"]))
        # divide_edge
        if not 1 <= n[1] <= len(m["v"]):
            return False, "no such edge"
        k = n[1] - 1
        e = edge_dir(m["v"], k)
        if e is None:
            return False, "edge is not horizontal or vertical"
        length = abs(e[0] + e[1])
        if not 1 <= n[2] < length:
            return False, "the point is not inside the edge"
        if len(m["v"]) + 1 > MAX_NODES:
            return False, "too many nodes"
        sx, sy = (e[0] > 0) - (e[0] < 0), (e[1] > 0) - (e[1] < 0)
        self.record()
        m = self.morph(n[0])
        m["v"].insert(k + 1, (m["v"][k][0] + sx * n[2], m["v"][k][1] + sy * n[2]))
        m["sides"].insert(k, m["sides"][k])
        return True, "nodes %d" % len(m["v"])

    def face_cmd(self, cmd, a):
        want = 2 if cmd == "flip_face" else 3
        if len(a) != want:
            return False, "needs %d words" % want
        mid = to_int(a[0])
        d = to_int(a[2]) if want == 3 else 0
        if mid is None or d is None:
            return False, "bad number"
        m = self.morph(mid)
        if m is None:
            return False, "no such morph"
        face = None
        if a[1] in ("top", "bottom"):
            face = a[1]
        elif len(a[1]) >= 2 and a[1][0] == "s":
            s = to_int(a[1][1:])
            if s is not None and 1 <= s <= len(m["v"]):
                face = s - 1
        if face is None:
            return False, "no such face"
        new = copy.deepcopy(m)
        if cmd == "flip_face":
            if face == "top":
                new["top"] ^= 1
            elif face == "bottom":
                new["bottom"] ^= 1
            else:
                new["sides"][face] ^= 1
            flag = new["top"] if face == "top" else new["bottom"] if face == "bottom" else new["sides"][face]
            self.record()
            m.update(new)
            return True, "%s reversed %d" % (a[1], flag)
        if cmd == "pull_face" and d < 1:
            return False, "the distance must be positive"
        if cmd == "offset_face" and d == 0:
            return False, "no movement"
        if face == "top":
            new["z1"] += d
        elif face == "bottom":
            new["z0"] -= d
        else:
            nv, why = shift_edge(new["v"], face, d)
            if why:
                return False, why
            new["v"] = nv
        if not ok_coord(new["z0"], new["z1"]):
            return False, "coordinate out of range"
        if new["z0"] >= new["z1"]:
            return False, "the morph would lose its height"
        self.record()
        m.update(new)
        return True, "volume2 %d" % (fan_area2(new["v"]) * (new["z1"] - new["z0"]))
