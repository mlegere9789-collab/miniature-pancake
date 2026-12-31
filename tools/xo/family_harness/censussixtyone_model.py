"""Independent Python model of the census61 element document (oracle). Written from the spec table in gen_censussixtyone.py only:
every rule below is stated from the row clauses, not from the C++ header. Rotation uses quaternions, mirror uses a reflection matrix,
frames use matrices, measures use textbook formulas (a regular polygon is measured from its corner points, a circle through three
points by the sine rule)."""
import copy
import math
import re

LIM = 1e9
TINY = 1e-9

# kind -> (argument spec, measure dimension). roles: P point, Q point list (min count), R real, L positive length, N whole (lo, hi), T text, E level
KINDS = {
    "level": ("R:elevation", 0),
    "level_named": ("R:elevation T:name", 0),
    "grid_line": ("P:a P:b", 1),
    "grid_plan": ("P:a P:b", 1),
    "wall_height": ("P:a P:b L:height", 2),
    "wall_levels": ("P:a P:b E:base E:top", 2),
    "floor_outline": ("Q:outline:3 L:thickness", 2),
    "model_curve": ("P:a P:b", 1),
    "beam": ("P:a P:b", 1),
    "brace": ("P:a P:b", 1),
    "column": ("P:a P:b", 1),
    "cuboid": ("P:origin L:lx L:ly L:lz", 3),
    "cuboid_corners": ("P:a P:b", 3),
    "cylinder": ("P:base L:radius L:height", 3),
    "sphere": ("P:centre L:radius", 3),
    "circle": ("P:centre L:radius", 1),
    "circle_three": ("P:a P:b P:c", 1),
    "arc_sweep": ("P:centre L:radius R:start R:sweep", 1),
    "polygon_regular": ("P:centre L:radius N:count:3:1000", 2),
    "rectangle": ("P:a P:b", 2),
    "polycurve": ("Q:points:2", 1),
    "line": ("P:a P:b", 1),
    "point": ("P:at", 0),
    "vector_xyz": ("R:x R:y R:z", 0),
    "vector_two": ("P:a P:b", 1),
    "bbox": ("P:a P:b", 3),
    "uv": ("R:u R:v", 0),
    "color_argb": ("N:a:0:255 N:r:0:255 N:g:0:255 N:b:0:255", 0),
}

REAL = re.compile(r"^[+-]?(\d+\.?\d*|\.\d+)([eE][+-]?\d+)?$")
WHOLE = re.compile(r"^[+-]?\d{1,9}$")


class Refuse(Exception):
    pass


def real(t):
    if not REAL.match(t):
        raise Refuse("real")
    v = float(t)
    if math.isinf(v) or abs(v) > LIM:
        raise Refuse("real")
    return v


def whole(t):
    if not WHOLE.match(t) or len(t) > 9:
        raise Refuse("whole")
    return int(t)


def point(t):
    parts = t.split(",")
    if len(parts) != 3:
        raise Refuse("point")
    return tuple(real(x) for x in parts)


def within(p):
    return all(abs(c) <= LIM for c in p)


def sub(a, b):
    return tuple(x - y for x, y in zip(a, b))


def add(a, b):
    return tuple(x + y for x, y in zip(a, b))


def mul(a, f):
    return tuple(x * f for x in a)


def dot(a, b):
    return sum(x * y for x, y in zip(a, b))


def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def norm(a):
    return math.sqrt(dot(a, a))


def hyp(a, b):
    return math.hypot(b[0] - a[0], b[1] - a[1])


def quat_rotate(p, o, axis, deg):
    """rotate p about the line through o with direction axis by deg degrees, via the unit quaternion q = (cos h, sin h * u)"""
    n = norm(axis)
    u = mul(axis, 1.0 / n)
    h = math.radians(deg) / 2.0
    w, v = math.cos(h), mul(u, math.sin(h))
    r = sub(p, o)
    t = mul(cross(v, r), 2.0)
    out = add(add(r, mul(t, w)), cross(v, t))
    return add(o, out)


def mirror_matrix(p, o, n):
    u = mul(n, 1.0 / norm(n))
    m = [[(1.0 if i == j else 0.0) - 2 * u[i] * u[j] for j in range(3)] for i in range(3)]
    r = sub(p, o)
    return add(o, tuple(sum(m[i][j] * r[j] for j in range(3)) for i in range(3)))


def wrap(a):
    """angle into (-180, 180]"""
    a = math.fmod(a, 360.0)
    if a > 180:
        a -= 360
    if a <= -180:
        a += 360
    return a


def constrain(d):
    a = [abs(c) for c in d]
    k = 0
    for i in (1, 2):
        if a[i] > a[k]:
            k = i
    r = [0.0, 0.0, 0.0]
    r[k] = d[k]
    return tuple(r)


class Model:
    def __init__(self):
        self.els = {}
        self.next_id = 1
        self.next_group = 1
        self.groups = {}
        self.tn = 0.0
        self.pn = 0.0
        self.base = (0.0, 0.0, 0.0)
        self.bpin = False
        self.undo = []
        self.redo = []
        self.clip = []

    # ---- history ----
    def snap(self):
        return copy.deepcopy((self.els, self.next_id, self.next_group, self.groups, self.tn, self.pn, self.base, self.bpin))

    def restore(self, s):
        (self.els, self.next_id, self.next_group, self.groups, self.tn, self.pn, self.base, self.bpin) = copy.deepcopy(s)

    def commit(self, before):
        if self.snap() == before:
            return
        self.undo.append(before)
        self.redo = []

    def do_undo(self):
        if not self.undo:
            raise Refuse("undo")
        self.redo.append(self.snap())
        self.restore(self.undo.pop())

    def do_redo(self):
        if not self.redo:
            raise Refuse("redo")
        self.undo.append(self.snap())
        self.restore(self.redo.pop())

    # ---- helpers ----
    def pick(self, ids, need_pts, no_pin):
        ids = sorted(set(ids))
        if not ids:
            raise Refuse("none")
        for i in ids:
            e = self.els.get(i)
            if e is None:
                raise Refuse("unknown")
            if need_pts and not e["pts"]:
                raise Refuse("nopos")
            if no_pin and e["pinned"]:
                raise Refuse("pinned")
        return ids

    def guard(self, p):
        if not within(p):
            raise Refuse("limit")
        return p

    def scale_lengths(self, e, f):
        if f == 1.0:
            return
        spec, dim = KINDS[e["kind"]]
        vi = 0
        for a in spec.split(" "):
            r = a[0]
            if r == "L":
                e["vals"][vi] *= f
            if r in "RLN":
                vi += 1
        e["m"] *= f ** dim

    def dup(self, i, fn, f=1.0):
        e = copy.deepcopy(self.els[i])
        e["pts"] = [self.guard(fn(p)) for p in e["pts"]]
        self.scale_lengths(e, f)
        e["id"] = self.next_id
        self.next_id += 1
        e["pinned"] = False
        e["group"] = 0
        self.els[e["id"]] = e
        return e["id"]

    def xform(self, ids, fn, f=1.0, cp=False):
        before = self.snap()
        sel = self.pick(ids, True, not cp)
        made = []
        for i in sel:
            if cp:
                made.append(self.dup(i, fn, f))
            else:
                e = self.els[i]
                e["pts"] = [self.guard(fn(p)) for p in e["pts"]]
                self.scale_lengths(e, f)
        self.commit(before)
        return made

    # ---- create ----
    def create(self, kind, args):
        if kind not in KINDS:
            raise Refuse("kind")
        spec = KINDS[kind][0].split(" ")
        if len(args) != len(spec):
            raise Refuse("count")
        e = {"id": 0, "kind": kind, "pts": [], "vals": [], "name": "", "refs": [], "pinned": False, "group": 0, "disp": (0.0, 0.0, 0.0), "m": 0.0}
        for a, t in zip(spec, args):
            f = a.split(":")
            r = f[0]
            if r == "P":
                e["pts"].append(point(t))
            elif r == "Q":
                parts = t.split(";")
                if len(parts) < int(f[2]):
                    raise Refuse("q")
                e["pts"].extend(point(x) for x in parts)
            elif r == "R":
                e["vals"].append(real(t))
            elif r == "L":
                v = real(t)
                if v <= 0:
                    raise Refuse("L")
                e["vals"].append(v)
            elif r == "N":
                w = whole(t)
                if w < int(f[2]) or w > int(f[3]):
                    raise Refuse("N")
                e["vals"].append(float(w))
            elif r == "T":
                if not t or len(t) > 40 or any(ord(c) < 32 or ord(c) == 127 for c in t):
                    raise Refuse("T")
                e["name"] = t
            else:
                try:
                    w = whole(t)
                except Refuse:
                    raise Refuse("E")
                lv = self.els.get(w)
                if w < 1 or lv is None or lv["kind"] not in ("level", "level_named"):
                    raise Refuse("E")
                e["refs"].append(w)
        self.measure(e)
        before = self.snap()
        e["id"] = self.next_id
        self.next_id += 1
        self.els[e["id"]] = e
        self.commit(before)
        return e["id"]

    def measure(self, e):
        k, p, v = e["kind"], e["pts"], e["vals"]
        if k in ("level", "level_named"):
            if k == "level_named" and any(x["kind"] == "level_named" and x["name"] == e["name"] for x in self.els.values()):
                raise Refuse("dup")
            e["m"] = v[0]
        elif k in ("grid_line", "model_curve", "line", "vector_two"):
            if norm(sub(p[1], p[0])) <= TINY:
                raise Refuse("same")
            e["m"] = norm(sub(p[1], p[0]))
        elif k in ("grid_plan", "beam"):
            if norm(sub(p[1], p[0])) <= TINY or abs(p[0][2] - p[1][2]) > TINY:
                raise Refuse("rule")
            e["m"] = norm(sub(p[1], p[0]))
        elif k == "brace":
            if abs(p[0][2] - p[1][2]) <= TINY or hyp(p[0], p[1]) <= TINY:
                raise Refuse("rule")
            e["m"] = norm(sub(p[1], p[0]))
        elif k == "column":
            if abs(p[0][2] - p[1][2]) <= TINY or hyp(p[0], p[1]) > TINY:
                raise Refuse("rule")
            e["m"] = norm(sub(p[1], p[0]))
        elif k == "wall_height":
            if norm(sub(p[1], p[0])) <= TINY or abs(p[0][2] - p[1][2]) > TINY:
                raise Refuse("rule")
            e["m"] = norm(sub(p[1], p[0])) * v[0]
        elif k == "wall_levels":
            if norm(sub(p[1], p[0])) <= TINY or abs(p[0][2] - p[1][2]) > TINY:
                raise Refuse("rule")
            zb, zt = self.els[e["refs"][0]]["vals"][0], self.els[e["refs"][1]]["vals"][0]
            if not zt > zb:
                raise Refuse("rule")
            e["m"] = norm(sub(p[1], p[0])) * (zt - zb)
        elif k == "floor_outline":
            if any(abs(q[2] - p[0][2]) > TINY for q in p):
                raise Refuse("rule")
            area = 0.0
            for i in range(len(p)):
                a, b = p[i], p[(i + 1) % len(p)]
                area += a[0] * b[1] - b[0] * a[1]
            area = abs(area) / 2
            if area < TINY:
                raise Refuse("rule")
            e["m"] = area
        elif k == "cuboid":
            e["m"] = v[0] * v[1] * v[2]
        elif k == "cuboid_corners":
            d = [abs(p[1][i] - p[0][i]) for i in range(3)]
            if min(d) <= TINY:
                raise Refuse("rule")
            e["m"] = d[0] * d[1] * d[2]
        elif k == "cylinder":
            e["m"] = math.pi * v[0] ** 2 * v[1]
        elif k == "sphere":
            e["m"] = 4.0 * math.pi * v[0] ** 3 / 3.0
        elif k == "circle":
            e["m"] = math.tau * v[0]
        elif k == "circle_three":
            ab, ac, bc = sub(p[1], p[0]), sub(p[2], p[0]), sub(p[2], p[1])
            if norm(cross(ab, ac)) <= TINY:
                raise Refuse("rule")
            cosa = dot(ab, ac) / (norm(ab) * norm(ac))
            sina = math.sqrt(1 - cosa * cosa)
            e["m"] = norm(bc) / (2 * sina)
        elif k == "arc_sweep":
            if v[2] == 0 or abs(v[2]) > 360 or abs(v[1]) > 360:
                raise Refuse("rule")
            e["m"] = v[0] * math.radians(abs(v[2]))
        elif k == "polygon_regular":
            r, n = v[0], int(v[1])
            cx, cy = p[0][0], p[0][1]
            corners = [(cx + r * math.cos(2 * math.pi * i / n), cy + r * math.sin(2 * math.pi * i / n)) for i in range(n)]
            s = 0.0
            for i in range(n):
                a, b = corners[i], corners[(i + 1) % n]
                s += a[0] * b[1] - b[0] * a[1]
            e["m"] = abs(s) / 2
        elif k == "rectangle":
            dx, dy = abs(p[1][0] - p[0][0]), abs(p[1][1] - p[0][1])
            if abs(p[0][2] - p[1][2]) > TINY or dx <= TINY or dy <= TINY:
                raise Refuse("rule")
            e["m"] = dx * dy
        elif k == "polycurve":
            t = 0.0
            for i in range(1, len(p)):
                if norm(sub(p[i], p[i - 1])) <= TINY:
                    raise Refuse("rule")
                t += norm(sub(p[i], p[i - 1]))
            e["m"] = t
        elif k == "point":
            e["m"] = 0.0
        elif k == "vector_xyz":
            e["m"] = math.sqrt(sum(c * c for c in v))
            if e["m"] <= TINY:
                raise Refuse("rule")
        elif k == "bbox":
            e["pts"] = [tuple(min(p[0][i], p[1][i]) for i in range(3)), tuple(max(p[0][i], p[1][i]) for i in range(3))]
            e["m"] = 1.0
            for i in range(3):
                e["m"] *= e["pts"][1][i] - e["pts"][0][i]
        elif k == "uv":
            e["m"] = math.hypot(v[0], v[1])
        elif k == "color_argb":
            e["m"] = float(int(v[0]) * 2 ** 24 + int(v[1]) * 2 ** 16 + int(v[2]) * 2 ** 8 + int(v[3]))

    # ---- edit commands ----
    def vec(self, v):
        if not within(v):
            raise Refuse("limit")

    def move(self, ids, d, con):
        self.vec(d)
        if con:
            d = constrain(d)
        return self.xform(ids, lambda p: add(p, d))

    def copy_(self, ids, d, count, con):
        if count < 1 or count > 100:
            raise Refuse("count")
        self.vec(d)
        if con:
            d = constrain(d)
        before = self.snap()
        sel = self.pick(ids, True, False)
        made = []
        for k in range(1, count + 1):
            dk = mul(d, k)
            for i in sel:
                made.append(self.dup(i, lambda p, dk=dk: add(p, dk)))
        self.commit(before)
        return made

    def rotate(self, ids, o, axis, deg, cp):
        self.vec(o)
        self.vec(axis)
        if not abs(deg) <= 360:
            raise Refuse("angle")
        if norm(axis) < TINY:
            raise Refuse("axis")
        return self.xform(ids, lambda p: quat_rotate(p, o, axis, deg), 1.0, cp)

    def mirror(self, ids, o, n, cp):
        self.vec(o)
        self.vec(n)
        if norm(n) < TINY:
            raise Refuse("normal")
        return self.xform(ids, lambda p: mirror_matrix(p, o, n), 1.0, cp)

    def scale(self, ids, o, f):
        self.vec(o)
        if not (f > 0 and f <= 1e6):
            raise Refuse("factor")
        return self.xform(ids, lambda p: add(o, mul(sub(p, o), f)), f)

    def scalepick(self, ids, o, r, t):
        for x in (o, r, t):
            self.vec(x)
        a, b = norm(sub(r, o)), norm(sub(t, o))
        if a < TINY or b < TINY:
            raise Refuse("pick")
        return self.scale(ids, o, b / a)

    def frame(self, ids, o1, x1, y1, o2, x2, y2):
        def basis(o, x, y):
            self.vec(o)
            lx, ly = norm(x), norm(y)
            if lx < TINY or ly < TINY or abs(dot(x, y)) > TINY * lx * ly:
                raise Refuse("frame")
            ux, uy = mul(x, 1 / lx), mul(y, 1 / ly)
            return [ux, uy, cross(ux, uy)]
        a, b = basis(o1, x1, y1), basis(o2, x2, y2)

        def fn(p):
            v = sub(p, o1)
            c = [dot(v, a[i]) for i in range(3)]
            return add(o2, tuple(sum(c[i] * b[i][j] for i in range(3)) for j in range(3)))
        return self.xform(ids, fn)

    def align(self, ids, axis, target):
        if axis not in (0, 1, 2):
            raise Refuse("axis")
        if not abs(target) <= LIM:
            raise Refuse("limit")
        before = self.snap()
        sel = self.pick(ids, True, True)
        for i in sel:
            e = self.els[i]
            lo = min(p[axis] for p in e["pts"])
            d = target - lo
            newp = []
            for p in e["pts"]:
                q = list(p)
                q[axis] += d
                newp.append(self.guard(tuple(q)))
            e["pts"] = newp
        self.commit(before)

    def offset_gen(self, i, cp, distfn):
        before = self.snap()
        self.pick([i], True, not cp)
        e = self.els[i]
        if len(e["pts"]) != 2:
            raise Refuse("straight")
        a, b = e["pts"]
        ln = hyp(a, b)
        if ln < TINY:
            raise Refuse("direction")
        d = distfn(a, b, ln)
        if abs(d) < TINY:
            raise Refuse("distance")
        off = (-(b[1] - a[1]) / ln * d, (b[0] - a[0]) / ln * d, 0.0)
        made = []
        if cp:
            made.append(self.dup(i, lambda p: add(p, off)))
        else:
            e["pts"] = [self.guard(add(p, off)) for p in e["pts"]]
        self.commit(before)
        return made

    def offset(self, i, dist, cp):
        if dist == 0 or not abs(dist) <= LIM:
            raise Refuse("distance")
        return self.offset_gen(i, cp, lambda a, b, ln: dist)

    def offsetpick(self, i, pk, cp):
        self.vec(pk)
        return self.offset_gen(i, cp, lambda a, b, ln: ((b[0] - a[0]) * (pk[1] - a[1]) - (b[1] - a[1]) * (pk[0] - a[0])) / ln)

    def array(self, ids, count, d, con, grp):
        if count < 2 or count > 1000:
            raise Refuse("count")
        self.vec(d)
        if con:
            d = constrain(d)
        before = self.snap()
        sel = self.pick(ids, True, False)
        if grp and any(self.els[i]["group"] != 0 for i in sel):
            raise Refuse("grouped")
        made = []
        for k in range(1, count):
            dk = mul(d, k)
            for i in sel:
                made.append(self.dup(i, lambda p, dk=dk: add(p, dk)))
        if grp:
            g = self.next_group
            self.next_group += 1
            self.groups[g] = "array-%d" % g
            for i in sel + made:
                self.els[i]["group"] = g
        self.commit(before)
        return made

    def prune(self):
        used = {e["group"] for e in self.els.values() if e["group"]}
        self.groups = {g: n for g, n in self.groups.items() if g in used}

    def delete(self, ids):
        before = self.snap()
        sel = self.pick(ids, False, True)
        for i, e in self.els.items():
            if i not in sel and any(r in sel for r in e["refs"]):
                raise Refuse("used")
        for i in sel:
            del self.els[i]
        self.prune()
        self.commit(before)

    def setpin(self, ids, on):
        before = self.snap()
        for i in self.pick(ids, False, False):
            self.els[i]["pinned"] = on
        self.commit(before)

    def group(self, ids, name):
        before = self.snap()
        sel = self.pick(ids, False, False)
        if len(sel) < 2 or not name or len(name) > 40 or any(ord(c) < 32 or ord(c) == 127 for c in name):
            raise Refuse("group")
        if name in self.groups.values() or any(self.els[i]["group"] for i in sel):
            raise Refuse("group")
        g = self.next_group
        self.next_group += 1
        self.groups[g] = name
        for i in sel:
            self.els[i]["group"] = g
        self.commit(before)

    def displace(self, ids, v):
        self.vec(v)
        before = self.snap()
        for i in self.pick(ids, True, False):
            self.els[i]["disp"] = v
        self.commit(before)

    def clipcopy(self, ids):
        sel = self.pick(ids, True, False)
        self.clip = [copy.deepcopy(self.els[i]) for i in sel]

    def paste(self, d):
        if not self.clip:
            raise Refuse("empty")
        before = self.snap()
        for c in self.clip:
            if any(r not in self.els for r in c["refs"]):
                raise Refuse("gone")
        made = []
        for c in self.clip:
            e = copy.deepcopy(c)
            e["pts"] = [self.guard(add(p, d)) for p in e["pts"]]
            e["id"] = self.next_id
            self.next_id += 1
            e["pinned"] = False
            e["group"] = 0
            self.els[e["id"]] = e
            made.append(e["id"])
        self.commit(before)
        return made

    def paste_same(self):
        return self.paste((0.0, 0.0, 0.0))

    def paste_pick(self, tgt):
        self.vec(tgt)
        if not self.clip:
            raise Refuse("empty")
        pts = [p for c in self.clip for p in c["pts"]]
        lo = tuple(min(p[i] for p in pts) for i in range(3))
        return self.paste(sub(tgt, lo))

    def truenorth(self, deg):
        if not abs(deg) <= 360:
            raise Refuse("angle")
        before = self.snap()
        self.tn = wrap(self.tn + deg)
        self.commit(before)

    def projnorth(self, deg):
        if not abs(deg) <= 360:
            raise Refuse("angle")
        before = self.snap()
        c, s = math.cos(math.radians(deg)), math.sin(math.radians(deg))
        bx, by = self.base[0], self.base[1]
        for e in self.els.values():
            np_ = []
            for p in e["pts"]:
                dx, dy = p[0] - bx, p[1] - by
                np_.append(self.guard((bx + dx * c - dy * s, by + dx * s + dy * c, p[2])))
            e["pts"] = np_
        self.pn = wrap(self.pn + deg)
        self.commit(before)

    def relocate(self, d):
        self.vec(d)
        if self.bpin:
            raise Refuse("pinned")
        before = self.snap()
        for e in self.els.values():
            e["pts"] = [self.guard(add(p, d)) for p in e["pts"]]
        self.base = self.guard(add(self.base, d))
        self.commit(before)

    def setbase(self, p):
        self.vec(p)
        if self.bpin:
            raise Refuse("pinned")
        before = self.snap()
        self.base = p
        self.commit(before)

    def pinbase(self, on):
        before = self.snap()
        self.bpin = on
        self.commit(before)

    def reload(self):
        self.undo = []
        self.redo = []

    # ---- state text compared by the C++ support ----
    def state_text(self):
        def fv(v):
            return repr(float(v))

        def tri(p):
            return ",".join(fv(c) for c in p)
        lines = ["P|%s|%s|%s|%d|%d|%d|%d|%d" % (fv(self.tn), fv(self.pn), tri(self.base), 1 if self.bpin else 0, len(self.undo), len(self.redo), self.next_id, self.next_group)]
        lines.append("C|%d" % len(self.clip))
        lines.append("G|" + ",".join("%d=%s" % (g, n) for g, n in sorted(self.groups.items())))
        for i in sorted(self.els):
            e = self.els[i]
            lines.append("E|%d|%s|%d|%d|%s|%s|%s|%s|%s|%s" % (i, e["kind"], 1 if e["pinned"] else 0, e["group"], tri(e["disp"]), fv(e["m"]),
                         ",".join(fv(v) for v in e["vals"]), ";".join(tri(p) for p in e["pts"]), ",".join(str(r) for r in e["refs"]), e["name"]))
        return "\n".join(lines) + "\n"
