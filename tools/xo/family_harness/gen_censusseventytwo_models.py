"""Independent oracle models of the census72 family (python 3.9, standard library only): stories, level constraints, attribute records,
property options and schedule quantities. Written from the spec table in gen_censusseventytwo.py and from public maths; nothing here reads C++."""
import csv
import io
import math
import re
from xml.sax.saxutils import escape as xml_escape


def g10(v):
    v = 0.0 if v == 0 else v
    return "%.10g" % v


# ----------------------------------------------------------------------------------------------- names
BAD_NAME_CHARS = set("|=;,")


def clean_name(raw):
    """returns (name, None) or (None, token)"""
    t = raw.strip(" \t")
    if t == "":
        return None, "name must not be empty"
    if len(t.encode("latin-1", "replace")) > 63:
        return None, "longer than 63"
    for c in t:
        if ord(c) < 0x20 or ord(c) == 0x7F or c in BAD_NAME_CHARS:
            return None, "character that is not allowed"
    return t, None


# ----------------------------------------------------------------------------------------------- stories
class StoryModel:
    def __init__(self):
        self.st = [("Story 0", 0.0)]
        self.act = 0
        self.past = []
        self.fut = []

    @staticmethod
    def check(items):
        if not items:
            return "at least one story"
        if len(items) > 200:
            return "more than 200"
        out = []
        for name, e in items:
            n, tok = clean_name(name)
            if tok:
                return tok
            if not (math.isfinite(e) and abs(e) <= 100000.0):
                return "elevation of"
            out.append((n, 0.0 if e == 0 else e))
        out.sort(key=lambda s: s[1])  # python's sort is stable
        for i, (n, e) in enumerate(out):
            for j in range(i):
                if out[j][0].lower() == n.lower():
                    return "used twice"
            if i and out[i - 1][1] == e:
                return "share the elevation"
        return out

    def set(self, items):
        r = self.check(items)
        if isinstance(r, str):
            return False, r
        cur = self.st[self.act][0].lower()
        act = 0
        for i, (n, _) in enumerate(r):
            if n.lower() == cur:
                act = i
        if r == self.st:
            self.act = act
            return True, ""
        self.past.append((list(self.st), self.act))
        self.fut = []
        self.st, self.act = r, act
        return True, ""

    def nxt(self):
        if self.act + 1 >= len(self.st):
            return False, "already on the top story"
        self.act += 1
        return True, ""

    def prev(self):
        if self.act == 0:
            return False, "already on the lowest story"
        self.act -= 1
        return True, ""

    def select(self, name):
        want = name.strip(" \t").lower()
        for i, (n, _) in enumerate(self.st):
            if n.lower() == want:
                self.act = i
                return True, ""
        return False, "no story named"

    def undo(self):
        if not self.past:
            return False, ""
        self.fut.append((list(self.st), self.act))
        self.st, self.act = self.past.pop()
        return True, ""

    def redo(self):
        if not self.fut:
            return False, ""
        self.past.append((list(self.st), self.act))
        self.st, self.act = self.fut.pop()
        return True, ""

    def describe(self):
        out = ""
        for i, (n, e) in enumerate(self.st):
            h = self.st[i + 1][1] - e if i + 1 < len(self.st) else 0.0
            out += "%d|%s|%s|%s\n" % (i, n, g10(e), g10(h))
        return out + "active=%d\n" % self.act

    def state(self):
        return self.describe() + "undo=%d redo=%d\n" % (len(self.past), len(self.fut))

    def save(self):
        return "active=%s\n" % self.st[self.act][0] + "".join("story=%s|%s\n" % (n, g10(e)) for n, e in self.st)

    def load(self, text):
        bad = 0
        items = []
        want = ""
        for line in text.split("\n"):
            if line == "":
                continue
            if line.startswith("active="):
                want = line[7:]
                continue
            if not line.startswith("story=") or "|" not in line:
                bad += 1
                continue
            name, _, num = line[6:].partition("|")
            if not re.fullmatch(r"[+-]?(\d+\.?\d*|\.\d+)([eE][+-]?\d+)?|[+-]?(nan|inf)", num):
                bad += 1
                continue
            items.append((name, float(num)))
        self.past, self.fut = [], []
        r = self.check(items)
        if isinstance(r, str):
            self.st, self.act = [("Story 0", 0.0)], 0
            return bad + len(items)
        self.st, self.act = r, 0
        for i, (n, _) in enumerate(r):
            if n.lower() == want.lower():
                self.act = i
        return bad


# ----------------------------------------------------------------------------------------------- level constraints
LEVELS = [("Ground", 0.0), ("First", 3.0), ("Second", 6.5), ("Roof", 10.0), ("Basement", -3.0)]


def lv(name):
    for n, e in LEVELS:
        if n.lower() == name.strip(" \t").lower():
            return e
    return None


def fin(v, b):
    return math.isfinite(v) and abs(v) <= b


def c_offset(level, off):
    e = lv(level)
    if e is None:
        return False, "no story named", ""
    if not fin(off, 100000.0):
        return False, "not a number within 100000", ""
    return True, "", g10(e + off)


def c_wallh(base, bo, top, to):
    ok, tok, b = c_offset(base, bo)
    if not ok:
        return False, tok, ""
    ok, tok, u = c_offset(top, to)
    if not ok:
        return False, tok, ""
    h = (lv(top) + to) - (lv(base) + bo)
    if not h > 0:
        return False, "the top is not above the base", ""
    return True, "", g10(h)


def c_wallu(base, bo, h):
    ok, tok, b = c_offset(base, bo)
    if not ok:
        return False, tok, ""
    if not (math.isfinite(h) and 0 < h <= 100000.0):
        return False, "unconnected height must be above 0", ""
    return True, "", g10(lv(base) + bo + h)


def c_sill(level, sill, wh, wallh):
    e = lv(level)
    if e is None:
        return False, "no story named", ""
    if not (math.isfinite(sill) and sill >= 0):
        return False, "sill height must be 0 or more", ""
    if not (math.isfinite(wh) and wh > 0 and math.isfinite(wallh)):
        return False, "window height must be above 0", ""
    if sill + wh > wallh:
        return False, "does not fit under the wall top", ""
    return True, "", g10(e + sill)


def c_paste(frm, elev, targets):
    f = lv(frm)
    if f is None:
        return False, "no story named", ""
    if not math.isfinite(elev):
        return False, "elevation is not a number", ""
    if not targets:
        return False, "no target level", ""
    seen = []
    res = []
    for t in targets:
        e = lv(t)
        if e is None:
            return False, "no story named", ""
        if t.strip(" \t").lower() in seen:
            return False, "chosen twice", ""
        seen.append(t.strip(" \t").lower())
        res.append(g10(e + (elev - f)))
    return True, "", ",".join(res)


def c_plan(level, cut):
    e = lv(level)
    if e is None:
        return False, "no story named", ""
    if not (math.isfinite(cut) and cut >= 0):
        return False, "cut height must be 0 or more", ""
    order = sorted(LEVELS, key=lambda x: x[1])
    idx = [n.lower() for n, _ in order].index(level.strip(" \t").lower())
    if idx + 1 < len(order) and not cut < order[idx + 1][1] - order[idx][1]:
        return False, "not below the next story", ""
    return True, "", g10(e + cut)


def c_space(area, lower, lo, upper, uo):
    ok, tok, h = c_wallh(lower, lo, upper, uo)
    if not ok:
        return False, tok, ""
    if not (math.isfinite(area) and area > 0):
        return False, "area must be above 0", ""
    return True, "", g10(area * float(h_exact(lower, lo, upper, uo)))


def h_exact(lower, lo, upper, uo):
    return (lv(upper) + uo) - (lv(lower) + lo)


# ----------------------------------------------------------------------------------------------- attributes
# (key, kind, default, params) kind: b switch, c choice(words), i whole(lo,hi), r real(lo,hi,lo_excl), k colour, t text(max,allow_empty)
KINDS = [
    ("layer", [("visible", "b", "true", None), ("locked", "b", "false", None), ("group", "i", "0", (0, 99))]),
    ("building_material", [("priority", "i", "500", (0, 9999)), ("density", "r", "1800", (0.0, 30000.0, True)),
                           ("category", "c", "other", ["structural", "finish", "insulation", "other"])]),
    ("composite", []),
    ("fill", [("type", "c", "solid", ["solid", "vector", "symbol", "image"]), ("angle", "r", "0", (0.0, 360.0, False)),
              ("spacing", "r", "1", (0.0, 1000.0, True))]),
    ("line", [("type", "c", "solid", ["solid", "dashed", "dotted", "symbol"]), ("period", "r", "1", (0.0, 1000.0, True)),
              ("weight", "r", "0.25", (0.0, 100.0, True))]),
    ("surface", [("colour", "k", "#D2D2D2", None), ("roughness", "r", "0.5", (0.0, 1.0, False)),
                 ("transparency", "r", "0", (0.0, 1.0, False))]),
    ("profile", [("width", "r", "1", (0.0, 100000.0, True)), ("depth", "r", "1", (0.0, 100000.0, True)), ("rotation", "r", "0", (-180.0, 180.0, False))]),
    ("pen_table", [("pen_count", "i", "16", (1, 255)), ("background", "k", "#FFFFFF", None), ("unit", "c", "mm", ["mm", "pt"]), ("shift", "i", "0", (-50, 50))]),
    ("zone_category", [("colour", "k", "#C8C8C8", None), ("code", "t", "Z", (16, False)), ("min_area", "r", "0", (0.0, 1000000.0, False)), ("note", "t", "", (32, True))]),
]
KIND = dict(KINDS)
REAL_RE = re.compile(r"[+-]?(\d+\.?\d*|\.\d+)([eE][+-]?\d+)?")


def canon(key, kind, params, raw):
    """returns (True, text) or (False, token)"""
    t = raw.strip(" \t")
    if kind == "b":
        w = t.lower()
        if w in ("true", "1", "on"):
            return True, "true"
        if w in ("false", "0", "off"):
            return True, "false"
        return False, key + ": "
    if kind == "c":
        w = t.lower()
        return (True, w) if w in params else (False, key + ": ")
    if kind == "i":
        if not re.fullmatch(r"[+-]?\d+", t):
            return False, key + ": "
        v = int(t)
        if v < params[0] or v > params[1]:
            return False, key + ": "
        return True, str(v)
    if kind == "r":
        if not REAL_RE.fullmatch(t):
            return False, key + ": "
        v = float(t)
        if not math.isfinite(v):
            return False, key + ": "
        lo, hi, ex = params
        if v < lo or (ex and v == lo) or v > hi:
            return False, key + ": "
        return True, g10(v)
    if kind == "k":
        h = t[1:] if t.startswith("#") else t
        if not re.fullmatch(r"[0-9A-Fa-f]{6}", h):
            return False, key + ": "
        return True, "#" + h.upper()
    mx, allow = params
    if any(ord(c) < 0x20 or ord(c) == 0x7F for c in t):
        return False, key + ": "
    if t == "" and not allow:
        return False, key + ": "
    if len(t) > mx:
        return False, key + ": "
    return True, t


class AttrModel:
    def __init__(self):
        self.d = {k: [] for k, _ in KINDS}
        self.past = []
        self.fut = []

    def snap(self):
        return {k: [dict(r, f=list(r["f"]), s=list(r["s"])) for r in v] for k, v in self.d.items()}

    def find(self, kind, name):
        for r in self.d[kind]:
            if r["name"].lower() == name.strip(" \t").lower():
                return r
        return None

    def build(self, kind, name, fields, skins):
        if kind not in KIND:
            return None, "unknown kind"
        n, tok = clean_name(name)
        if tok:
            return None, tok
        if self.find(kind, n):
            return None, "already used"
        specs = KIND[kind]
        for k, _ in fields:
            if k not in [s[0] for s in specs]:
                return None, "has no field"
        rec = {"name": n, "f": [], "s": []}
        for key, kd, df, par in specs:
            val = df
            for k, v in fields:
                if k == key:
                    ok, val = canon(key, kd, par, v)
                    if not ok:
                        return None, val
            rec["f"].append((key, val))
        if kind != "composite":
            if skins:
                return None, "only a composite has skins"
            return rec, ""
        if not skins or len(skins) > 24:
            return None, "1 to 24 skins"
        for m, th in skins:
            mr = self.find("building_material", m)
            if not mr:
                return None, "skin material"
            ok, val = canon("thickness", "r", (0.0, 10.0, True), th)
            if not ok:
                return None, val
            rec["s"].append((mr["name"], val))
        return rec, ""

    def create(self, kind, name, fields, skins):
        rec, tok = self.build(kind, name, fields, skins)
        if rec is None:
            return False, tok, ""
        self.past.append(self.snap())
        self.fut = []
        rec["i"] = len(self.d[kind]) + 1
        self.d[kind].append(rec)
        return True, "", str(rec["i"])

    def setfield(self, kind, name, field, text):
        if kind not in KIND:
            return False, "unknown kind"
        rec = self.find(kind, name)
        if not rec:
            return False, "no %s named" % kind
        spec = [s for s in KIND[kind] if s[0] == field]
        if not spec:
            return False, "has no field"
        ok, val = canon(field, spec[0][1], spec[0][3], text)
        if not ok:
            return False, val
        idx = [k for k, _ in rec["f"]].index(field)
        if rec["f"][idx][1] == val:
            return True, ""
        self.past.append(self.snap())
        self.fut = []
        rec["f"][idx] = (field, val)
        return True, ""

    def undo(self):
        if not self.past:
            return False
        self.fut.append(self.snap())
        self.d = self.past.pop()
        return True

    def redo(self):
        if not self.fut:
            return False
        self.past.append(self.snap())
        self.d = self.fut.pop()
        return True

    def depth(self):
        return "undo=%d redo=%d" % (len(self.past), len(self.fut))

    def describe(self, kind, idx):
        if kind not in KIND:
            return False, "unknown kind", ""
        if idx < 1 or idx > len(self.d[kind]):
            return False, "with index", ""
        r = self.d[kind][idx - 1]
        out = "kind=%s\nindex=%d\nname=%s\n" % (kind, r["i"], r["name"])
        for k, v in r["f"]:
            out += "%s=%s\n" % (k, v)
        if kind == "profile":
            out += "area=%s\n" % g10(float(r["f"][0][1]) * float(r["f"][1][1]))
        if kind == "composite":
            tot = 0.0
            for m, th in r["s"]:
                out += "skin=%s|%s\n" % (m, th)
                tot += float(th)
            out += "total_thickness=%s\n" % g10(tot)
        return True, "", out

    def listing(self, kind):
        if kind not in KIND:
            return False, "unknown kind", ""
        return True, "", "".join("%d|%s\n" % (r["i"], r["name"]) for r in self.d[kind])

    def save(self):
        out = ""
        for k, _ in KINDS:
            for r in self.d[k]:
                out += "%s|%s|%s|%s\n" % (k, r["name"], ";".join("%s=%s" % f for f in r["f"]), ";".join("%s=%s" % s for s in r["s"]))
        return out

    def load(self, text):
        self.d = {k: [] for k, _ in KINDS}
        self.past, self.fut = [], []
        bad = 0
        for line in text.split("\n"):
            if line == "":
                continue
            p = line.split("|")
            if len(p) != 4:
                bad += 1
                continue
            fields = [tuple(x.split("=", 1)) for x in p[2].split(";") if "=" in x]
            skins = [tuple(x.split("=", 1)) for x in p[3].split(";") if "=" in x]
            rec, tok = self.build(p[0], p[1], fields, skins)
            if rec is None:
                bad += 1
                continue
            rec["i"] = len(self.d[p[0]]) + 1
            self.d[p[0]].append(rec)
        return bad


# ----------------------------------------------------------------------------------------------- properties
class PropModel:
    def __init__(self):
        self.defs = []
        self.vals = {}

    def find(self, name):
        for d in self.defs:
            if d["name"].lower() == name.strip(" \t").lower():
                return d
        return None

    def define(self, name, multi, opts):
        n, tok = clean_name(name)
        if tok:
            return False, tok
        if self.find(n):
            return False, "already defined"
        if not opts or len(opts) > 64:
            return False, "needs 1 to 64 options"
        co = []
        for o in opts:
            c, tok = clean_name(o)
            if tok:
                return False, tok
            if c.lower() in [x.lower() for x in co]:
                return False, "listed twice"
            co.append(c)
        self.defs.append({"name": n, "multi": multi, "opts": co})
        return True, ""

    def describe(self, name):
        d = self.find(name)
        if not d:
            return False, "no property named", ""
        return True, "", "%s|%s|%s" % (d["name"], "multiple" if d["multi"] else "single", ",".join(d["opts"]))

    def setv(self, el, prop, text):
        e, tok = clean_name(el)
        if tok:
            return False, tok
        d = self.find(prop)
        if not d:
            return False, "no property named"
        body = text.strip(" \t")
        items = [] if (d["multi"] and body == "") else ([x.strip(" \t") for x in body.split(",")] if d["multi"] else [body])
        chosen = set()
        low = [o.lower() for o in d["opts"]]
        for it in items:
            if it.lower() not in low:
                return False, "has no option"
            i = low.index(it.lower())
            if i in chosen:
                return False, "chosen twice"
            chosen.add(i)
        self.vals[(e, d["name"])] = ",".join(d["opts"][i] for i in sorted(chosen))
        return True, ""

    def getv(self, el, prop):
        e, tok = clean_name(el)
        if tok:
            return False, tok, ""
        d = self.find(prop)
        if not d:
            return False, "no property named", ""
        return True, "", self.vals.get((e, d["name"]), "")


# ----------------------------------------------------------------------------------------------- schedules
def dim(v):
    return math.isfinite(v) and 0 < v <= 1000000.0


def order_ids(ids):
    clean = []
    for i in ids:
        c, tok = clean_name(i)
        if tok:
            return None, tok
        if c.lower() in [x.lower() for x in clean]:
            return None, "used twice"
        clean.append(c)
    return sorted(range(len(clean)), key=lambda k: clean[k]), clean


def dump(name, head, rows, totals):
    return name + "\n" + "H|" + "|".join(head) + "\n" + "".join("R|" + "|".join(r) + "\n" for r in rows) + "".join("T|" + "|".join(r) + "\n" for r in totals)


def s_wall(els):
    order, clean = order_ids([e[0] for e in els])
    if order is None:
        return False, clean, ""
    rows = []
    sl = sg = so = sn = sv = 0.0
    for k in order:
        _, L, H, T, ops = els[k]
        if not (dim(L) and dim(H) and dim(T)):
            return False, "needs a length, height and thickness", ""
        gross = L * H
        op = 0.0
        for a in ops:
            if not (math.isfinite(a) and a >= 0):
                return False, "opening area", ""
            op += a
        if op > gross:
            return False, "larger than its face", ""
        net = gross - op
        vol = net * T
        rows.append([clean[k]] + [g10(x) for x in (L, H, T, gross, op, net, vol)])
        sl += L; sg += gross; so += op; sn += net; sv += vol
    return True, "", dump("Wall Schedule", ["id", "length", "height", "thickness", "gross_area", "opening_area", "net_area", "volume"], rows,
                          [["TOTAL", g10(sl), "", "", g10(sg), g10(so), g10(sn), g10(sv)]])


def s_open(els):
    order, clean = order_ids([e[0] for e in els])
    if order is None:
        return False, clean, ""
    rows = []
    cnt = {"door": 0.0, "window": 0.0}
    area = {"door": 0.0, "window": 0.0}
    for k in order:
        _, ty, w, h, n = els[k]
        ty = ty.strip(" \t").lower()
        if ty not in cnt:
            return False, "neither door nor window", ""
        if not (dim(w) and dim(h)):
            return False, "needs a width and height", ""
        if n < 1 or n > 999:
            return False, "from 1 to 999", ""
        a = float(n) * w * h
        rows.append([clean[k], ty, g10(w), g10(h), str(n), g10(a)])
        cnt[ty] += n
        area[ty] += a
    return True, "", dump("Door and Window Schedule", ["id", "type", "width", "height", "count", "area"], rows,
                          [["TOTAL", t, "", "", g10(cnt[t]), g10(area[t])] for t in ("door", "window")])


def poly_measures(pts):
    if len(pts) < 3 or len(pts) > 200:
        return None, "3 to 200 vertices"
    for x, y in pts:
        if not (fin(x, 1000000.0) and fin(y, 1000000.0)):
            return None, "vertex is not a number"
    x0, y0 = pts[0]
    tw = 0.0
    for i in range(1, len(pts) - 1):  # fan of triangles from the first vertex
        tw += (pts[i][0] - x0) * (pts[i + 1][1] - y0) - (pts[i + 1][0] - x0) * (pts[i][1] - y0)
    if tw == 0:
        return None, "no area"
    per = sum(math.sqrt((pts[(i + 1) % len(pts)][0] - pts[i][0]) ** 2 + (pts[(i + 1) % len(pts)][1] - pts[i][1]) ** 2) for i in range(len(pts)))
    return (abs(tw) / 2, per), ""


def s_poly(els, slab):
    order, clean = order_ids([e[0] for e in els])
    if order is None:
        return False, clean, ""
    rows = []
    sa = sp = sv = 0.0
    for k in order:
        _, pts, d = els[k]
        m, tok = poly_measures(pts)
        if m is None:
            return False, tok, ""
        if not dim(d):
            return False, "thickness above 0" if slab else "height above 0", ""
        a, p = m
        v = a * d
        rows.append([clean[k], g10(a), g10(p), g10(d), g10(v)])
        sa += a; sp += p; sv += v
    return True, "", dump("Slab Schedule" if slab else "Zone Schedule", ["id", "area", "perimeter", "thickness" if slab else "height", "volume"], rows,
                          [["TOTAL", g10(sa), g10(sp), "", g10(sv)]])


def s_col(els):
    order, clean = order_ids([e[0] for e in els])
    if order is None:
        return False, clean, ""
    rows = []
    sv = 0.0
    for k in order:
        _, sh, a, b, h = els[k]
        sh = sh.strip(" \t").lower()
        if sh == "rect":
            if not (dim(a) and dim(b)):
                return False, "width and depth above 0", ""
            sec = a * b
        elif sh == "round":
            if not (dim(a) and b == 0):
                return False, "diameter above 0 and no second size", ""
            sec = math.pi * a * a / 4
        else:
            return False, "neither rect nor round", ""
        if not dim(h):
            return False, "height above 0", ""
        v = sec * h
        rows.append([clean[k], sh, g10(sec), g10(h), g10(v)])
        sv += v
    return True, "", dump("Column Schedule", ["id", "shape", "section_area", "height", "volume"], rows, [["TOTAL", "", "", "", g10(sv)]])


def s_beam(els):
    order, clean = order_ids([e[0] for e in els])
    if order is None:
        return False, clean, ""
    rows = []
    sl = sv = 0.0
    for k in order:
        _, p, w, d = els[k]
        if not all(fin(v, 1000000.0) for v in p):
            return False, "end point", ""
        if not (dim(w) and dim(d)):
            return False, "width and depth above 0", ""
        ln = math.sqrt((p[3] - p[0]) ** 2 + (p[4] - p[1]) ** 2 + (p[5] - p[2]) ** 2)
        if not ln > 0:
            return False, "has no length", ""
        v = ln * w * d
        rows.append([clean[k], g10(ln), g10(w), g10(d), g10(v)])
        sl += ln; sv += v
    return True, "", dump("Beam Schedule", ["id", "length", "width", "depth", "volume"], rows, [["TOTAL", g10(sl), "", "", g10(sv)]])


def to_csv(head, rows, totals):
    buf = io.StringIO()
    w = csv.writer(buf, lineterminator="\r\n")
    w.writerow(head)
    for r in rows + totals:
        w.writerow(r)
    return buf.getvalue()


def to_xml(name, head, rows, totals):
    e = lambda s: xml_escape(s, {'"': "&quot;", "'": "&apos;"})
    out = '<?xml version="1.0" encoding="UTF-8"?>\n<schedule name="%s">\n' % e(name)
    for kind, rs in (("data", rows), ("total", totals)):
        for r in rs:
            out += '  <row kind="%s">\n' % kind
            for h, c in zip(head, r):
                out += '    <cell column="%s">%s</cell>\n' % (e(h), e(c))
            out += "  </row>\n"
    return out + "</schedule>\n"


def to_html(name, head, rows, totals):
    import html
    e = lambda s: html.escape(s, quote=True)
    out = '<!DOCTYPE html>\n<html>\n<head><meta charset="utf-8"><title>%s</title></head>\n<body>\n<table>\n<thead><tr>' % e(name)
    out += "".join("<th>%s</th>" % e(h) for h in head) + "</tr></thead>\n<tbody>\n"
    for r in rows:
        out += "<tr>" + "".join("<td>%s</td>" % e(c) for c in r) + "</tr>\n"
    out += "</tbody>\n"
    if totals:
        out += "<tfoot>\n" + "".join("<tr>" + "".join("<td>%s</td>" % e(c) for c in r) + "</tr>\n" for r in totals) + "</tfoot>\n"
    return out + "</table>\n</body>\n</html>\n"


def import_csv(text):
    """returns (ok, token, dump): python's csv reader in strict mode, blank lines skipped, every record as long as the header"""
    try:
        recs = [r for r in csv.reader(io.StringIO(text, newline=""), strict=True) if r != []]
    except csv.Error:
        return False, "csv", ""
    if not recs:
        return False, "no header", ""
    for i, r in enumerate(recs[1:], start=2):
        if len(r) != len(recs[0]):
            return False, "record %d has %d fields, the header has %d" % (i, len(r), len(recs[0])), ""
    return True, "", dump("Imported", recs[0], recs[1:], [])
