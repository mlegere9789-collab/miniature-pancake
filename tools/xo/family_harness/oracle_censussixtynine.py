"""Independent oracle of the census69 family (python 3.9, standard library only).

A separately written model of the collaboration and project-session behaviour, built from the spec table in gen_censussixtynine.py and
nothing else: dictionaries and lists, regular expressions for the text grammars, math for the closed forms. It never reads C++.
run(cmds) executes a list of command strings (fields separated by |) on fresh models and returns [(cmd, ok, text)].
"""
import math
import re

SEP = set("|;,:=")


def clean_name(raw):
    t = raw.strip(" \t")
    if not (1 <= len(t.encode("utf-8", "surrogateescape")) <= 64):
        return None
    for ch in t.encode("utf-8", "surrogateescape"):
        if ch < 0x20 or ch == 0x7F or chr(ch) in SEP:
            return None
    return t


def clean_path(raw):
    t = raw.strip(" \t")
    if not (1 <= len(t.encode("utf-8", "surrogateescape")) <= 200):
        return None
    for ch in t.encode("utf-8", "surrogateescape"):
        if ch < 0x20 or ch == 0x7F or ch == ord("|"):
            return None
    return t


def whole(s):
    return int(s) if re.fullmatch(r"[0-9]{1,9}", s) else None


def real(s):
    if len(s) > 20 or not re.fullmatch(r"-?[0-9]+(\.[0-9]+)?", s):
        return None
    return float(s)


def num(v):
    s = "%.6f" % v
    s = s.rstrip("0")
    if s.endswith("."):
        s = s[:-1]
    return "0" if s == "-0" else s


def hexcol(s):
    m = re.fullmatch(r"#([0-9a-fA-F]{6})", s)
    return "#" + m.group(1).lower() if m else None


def low(s):
    return "".join(chr(ord(c) + 32) if "A" <= c <= "Z" else c for c in s)


class Fail(Exception):
    pass


def bad(msg):
    raise Fail(msg)


PALETTE = ["#2a6f97", "#c8553d", "#5a9a3c", "#8e5ea2", "#d4a017", "#3aa6a0"]


class Work:
    def __init__(self):
        self.mode = 0
        self.path = ""
        self.rev = 1
        self.worksets = []
        self.active = 0
        self.gray = False
        self.el = {}      # id -> [workset, owner, value, rev]
        self.reqs = []    # (element, who)
        self.hist = []    # (rev, user, comment, changes)
        self.snaps = {}
        self.users = []   # [name, base, pending dict]
        self.open = set()
        self.last = set()
        self.has_last = False
        self.sync_comment = ""
        self.sync_rel = False
        self.save_min = 30
        self.sync_min = 60
        self.display = "off"
        self.cols = {"free": "#bdbdbd", "mine": "#2e9d4f", "others": "#d1453b"}

    def need(self):
        if self.mode == 0:
            bad("collaboration is off")

    def reset(self, mode, path):
        self.mode, self.path, self.rev = mode, path, 1
        self.worksets, self.active = ["Workset1"], 0
        self.el, self.reqs, self.hist, self.users = {}, [], [], []
        self.snaps = {1: {}}
        self.open, self.last, self.has_last = set(), set(), False

    def values(self):
        return {k: v[2] for k, v in self.el.items()}

    def wsi(self, n):
        for i, w in enumerate(self.worksets):
            if low(w) == low(n):
                return i
        return -1

    def user(self, u):
        for x in self.users:
            if x[0] == u:
                return x
        return None

    def need_user(self, u):
        x = self.user(u)
        if x is None:
            bad("user '%s' has no local copy" % u)
        return x

    def need_el(self, i):
        if i not in self.el:
            bad("element %d is unknown" % i)
        return self.el[i]

    def enable(self, mode, path):
        if self.mode != 0:
            bad("collaboration is already on")
        if mode not in ("cloud", "network"):
            bad("mode must be cloud or network, got '%s'" % mode)
        p = clean_path(path)
        if p is None:
            bad("path is not valid")
        cloudish = p.startswith("cloud:")
        if mode == "cloud" and not cloudish:
            bad("a cloud path starts with cloud:")
        if mode == "network" and cloudish:
            bad("a network path does not start with cloud:")
        self.reset(1 if mode == "cloud" else 2, p)
        return "on"

    def saveascentral(self, path):
        p = clean_path(path)
        if p is None:
            bad("path is not valid")
        if self.mode != 0 and p == self.path:
            bad("path is already the central path")
        mode = 2 if self.mode == 0 else self.mode
        keep, ws, act = self.el, self.worksets, self.active
        self.reset(mode, p)
        if ws:
            self.worksets, self.active = ws, act
        self.el = keep
        for e in self.el.values():
            e[1], e[3] = "", 1
        self.hist.append((1, "", "saved as central", 0))
        self.snaps[1] = self.values()
        return "central"

    def central(self):
        return "off" if self.mode == 0 else ("cloud" if self.mode == 1 else "network") + "|" + self.path

    def workset(self, raw):
        self.need()
        n = clean_name(raw)
        if n is None:
            bad("workset name is not valid")
        if self.wsi(n) >= 0:
            bad("workset '%s' exists" % n)
        self.worksets.append(n)
        return n

    def setactive(self, raw):
        self.need()
        i = self.wsi(raw.strip(" \t"))
        if i < 0:
            bad("workset '%s' is unknown" % raw)
        self.active = i
        return self.worksets[i]

    def addelem(self, i, ws):
        self.need()
        if i <= 0:
            bad("element number must be above zero")
        if i in self.el:
            bad("element %d exists" % i)
        w = (self.worksets[self.active] if self.worksets else "") if ws == "-" else ws.strip(" \t")
        if self.wsi(w) < 0:
            bad("workset '%s' is unknown" % w)
        self.el[i] = [w, "", 0, self.rev]
        return w

    def grayed(self, i):
        act = self.worksets[self.active] if self.worksets else ""
        return self.gray and i in self.el and self.el[i][0] != act

    def local(self, raw):
        self.need()
        u = clean_name(raw)
        if u is None:
            bad("user name is not valid")
        if self.user(u):
            bad("user '%s' has a local copy" % u)
        self.users.append([u, self.rev, {}])
        return str(self.rev)

    def editable(self, u, i):
        self.need()
        x = self.need_user(u)
        e = self.need_el(i)
        if e[1] != "" and e[1] != u:
            bad("element %d is owned by %s" % (i, e[1]))
        if e[3] > x[1]:
            bad("element %d changed in the central model, synchronise first" % i)
        e[1] = u
        return u

    def edit(self, u, i, v):
        self.need()
        x = self.need_user(u)
        e = self.need_el(i)
        if e[1] != u:
            bad("element %d is not editable by %s" % (i, u))
        x[2][i] = v
        return str(v)

    def lvalue(self, u, i):
        x = self.need_user(u)
        e = self.need_el(i)
        return str(x[2].get(i, e[2]))

    def relinquish(self, u, i):
        self.need()
        x = self.need_user(u)
        e = self.need_el(i)
        if e[1] != u:
            bad("element %d is not owned by %s" % (i, u))
        if i in x[2]:
            bad("element %d has changes to synchronise first" % i)
        e[1] = ""
        return "released"

    def relall(self, u):
        self.need()
        x = self.need_user(u)
        n = 0
        for i, e in self.el.items():
            if e[1] == u and i not in x[2]:
                e[1] = ""
                n += 1
        return str(n)

    def request(self, u, i):
        self.need()
        self.need_user(u)
        e = self.need_el(i)
        if e[1] == "":
            bad("element %d is not owned, make it editable instead" % i)
        if e[1] == u:
            bad("element %d is already yours" % i)
        if (i, u) in self.reqs:
            bad("request already placed")
        self.reqs.append((i, u))
        return e[1]

    def requests(self, owner):
        return ",".join("%d:%s" % (i, w) for (i, w) in self.reqs if i in self.el and self.el[i][1] == owner)

    def find_req(self, owner, i, who):
        e = self.need_el(i)
        if e[1] != owner:
            bad("element %d is not owned by %s" % (i, owner))
        if (i, who) not in self.reqs:
            bad("no such request")

    def grant(self, owner, i, who):
        self.need()
        self.find_req(owner, i, who)
        x = self.user(owner)
        if x and i in x[2]:
            bad("element %d has changes to synchronise first" % i)
        self.el[i][1] = who
        self.reqs.remove((i, who))
        return who

    def deny(self, owner, i, who):
        self.need()
        self.find_req(owner, i, who)
        self.reqs.remove((i, who))
        return "denied"

    @staticmethod
    def comment_ok(c):
        return len(c) <= 200 and not any(ord(ch) < 0x20 or ord(ch) == 0x7F or ch in "|;:" for ch in c)

    def sync(self, u, comment, rel):
        self.need()
        x = self.need_user(u)
        if not self.comment_ok(comment):
            bad("comment is not valid")
        ch = len(x[2])
        if ch:
            self.rev += 1
            for i, v in x[2].items():
                self.el[i][2], self.el[i][3] = v, self.rev
            self.hist.append((self.rev, u, comment, ch))
            self.snaps[self.rev] = self.values()
            x[2] = {}
        if rel:
            for e in self.el.values():
                if e[1] == u:
                    e[1] = ""
        x[1] = self.rev
        return "%d/%d" % (self.rev, ch)

    def syncwith(self, u, comment, rel):
        r = self.sync(u, comment, rel)
        self.sync_comment, self.sync_rel = comment, rel
        return r

    def syncnow(self, u):
        return self.sync(u, self.sync_comment, self.sync_rel)

    def syncsettings(self, comment, rel):
        self.need()
        if not self.comment_ok(comment):
            bad("comment is not valid")
        self.sync_comment, self.sync_rel = comment, rel
        return "set"

    def history(self):
        return ";".join("%d:%s:%d:%s" % (r, u, c, cm) for (r, u, cm, c) in self.hist)

    def restore(self, rev):
        self.need()
        if rev >= self.rev or rev not in self.snaps:
            bad("backup %d is not available" % rev)
        snap = self.snaps[rev]
        for i, e in self.el.items():
            e[2] = snap.get(i, 0)
            e[3] = self.rev + 1
        self.rev += 1
        self.hist.append((self.rev, "", "restored %d" % rev, 0))
        self.snaps[self.rev] = self.values()
        return str(self.rev)

    def detach(self, u, how):
        self.need()
        x = self.need_user(u)
        if how not in ("preserve", "discard"):
            bad("detach option must be preserve or discard")
        n = Work()
        n.worksets = list(self.worksets) if how == "preserve" else ["Workset1"]
        n.active = self.active if how == "preserve" else 0
        for i, e in self.el.items():
            n.el[i] = [e[0] if how == "preserve" else "Workset1", "", x[2].get(i, e[2]), 1]
        return n

    def describe(self):
        return ",".join(self.worksets) + "|" + ",".join("%d=%s/%d" % (i, self.el[i][0], self.el[i][2]) for i in sorted(self.el))

    def openset(self, option, arg):
        self.need()
        if option == "specify":
            nxt = set()
            for part in arg.split(","):
                nm = part.strip(" \t")
                if self.wsi(nm) < 0:
                    bad("workset '%s' is unknown" % nm)
                nxt.add(nm)
        elif option == "last":
            if not self.has_last:
                bad("no previous session")
            nxt = set(self.last)
        elif option == "editable":
            nxt = set(self.worksets)
        elif option == "closed":
            nxt = set()
        elif option == "newlocal":
            self.local(arg)
            nxt = set(self.worksets)
        else:
            bad("open option '%s' is unknown" % option)
        self.open = nxt
        return self.openlist()

    def openlist(self):
        return ",".join(w for w in self.worksets if w in self.open)

    def closefile(self):
        self.last, self.has_last, self.open = set(self.open), True, set()
        return "closed"

    def savereminder(self, m):
        if m not in (0, 15, 30, 60, 120):
            bad("save reminder must be 0, 15, 30, 60 or 120 minutes")
        self.save_min = m
        return str(m)

    def syncreminder(self, m):
        if m not in (0, 30, 60, 120, 240):
            bad("synchronise reminder must be 0, 30, 60, 120 or 240 minutes")
        self.sync_min = m
        return str(m)

    def setdisplay(self, mode):
        if mode not in ("off", "owners", "checkout", "worksets"):
            bad("display mode must be off, owners, checkout or worksets")
        self.display = mode
        return mode

    def colour(self, slot, hx):
        if slot not in ("free", "mine", "others"):
            bad("colour slot must be free, mine or others")
        c = hexcol(hx)
        if c is None:
            bad("colour must be # and six hex digits")
        self.cols[slot] = c
        return c

    def ecolour(self, i, viewer):
        e = self.need_el(i)
        if self.display == "off":
            return "none"
        if self.display == "owners":
            names = [x[0] for x in self.users]
            if e[1] == "" or e[1] not in names:
                return self.cols["free"]
            return PALETTE[names.index(e[1]) % 6]
        if self.display == "checkout":
            if self.user(viewer) is None:
                bad("user '%s' has no local copy" % viewer)
            if e[1] == "":
                return self.cols["free"]
            return self.cols["mine"] if e[1] == viewer else self.cols["others"]
        return PALETTE[self.wsi(e[0]) % 6]


def poly_area(pts):
    s = 0.0
    for k in range(len(pts)):
        x1, y1 = pts[k]
        x2, y2 = pts[(k + 1) % len(pts)]
        s += x1 * y2 - x2 * y1
    return abs(s) / 2


FUNCS = ("housing", "office", "retail", "civic", "industry")


def parse_points(text):
    out = []
    for part in text.split(";"):
        bits = part.split(" ", 1)
        if len(bits) != 2:
            return None
        x, y = real(bits[0]), real(bits[1])
        if x is None or y is None:
            return None
        out.append((x, y))
    return out


class Edit:
    def __init__(self):
        self.props = [{"name": "Proposal 1", "el": [], "dem": []}]
        self.base = []
        self.nid = 1
        self.cur = 0
        self.sel = []
        self.clip = []
        self.undo = []
        self.redo = []
        self.scale = 1.0

    def snap(self):
        import copy
        return copy.deepcopy((self.props, self.base, self.nid))

    def push(self):
        self.undo.append(self.snap())
        self.redo = []

    def restore(self, st):
        import copy
        self.props, self.base, self.nid = copy.deepcopy(st)
        self.cur = min(self.cur, len(self.props) - 1)
        have = {e["id"] for e in self.props[self.cur]["el"]}
        self.sel = [i for i in self.sel if i in have]

    def elems(self):
        return self.props[self.cur]["el"]

    def find(self, i):
        for e in self.elems():
            if e["id"] == i:
                return e
        return None

    def box(self, name, sx, sy, sw, sd, sf):
        n = clean_name(name)
        if n is None:
            bad("name is not valid")
        x, y, w, d = real(sx), real(sy), real(sw), real(sd)
        if None in (x, y, w, d):
            bad("position and size must be decimal numbers")
        if not (w > 0) or not (d > 0):
            bad("width and depth must be above zero")
        f = whole(sf)
        if f is None or f < 1 or f > 200:
            bad("floors must be a whole number from 1 to 200")
        return {"id": 0, "name": n, "func": "housing", "floors": f, "poly": [(x, y), (x + w, y), (x + w, y + d), (x, y + d)]}

    def addbox(self, *a):
        e = self.box(*a)
        self.push()
        e["id"] = self.nid
        self.nid += 1
        self.elems().append(e)
        return str(e["id"])

    def addbase(self, *a):
        e = self.box(*a)
        self.push()
        e["id"] = self.nid
        self.nid += 1
        self.base.append(e)
        return str(e["id"])

    def proposal(self, raw):
        n = clean_name(raw)
        if n is None:
            bad("proposal name is not valid")
        if any(low(p["name"]) == low(n) for p in self.props):
            bad("proposal '%s' exists" % n)
        self.push()
        self.props.append({"name": n, "el": [], "dem": []})
        return str(len(self.props))

    def use(self, n):
        if n < 1 or n > len(self.props):
            bad("proposal %d does not exist" % n)
        self.cur = n - 1
        self.sel = []
        return self.props[self.cur]["name"]

    def select(self, i):
        if self.find(i) is None:
            bad("element %d is not in the proposal" % i)
        self.sel = [i]
        return self.selected()

    def toggle(self, i):
        if self.find(i) is None:
            bad("element %d is not in the proposal" % i)
        if i in self.sel:
            self.sel.remove(i)
        else:
            self.sel.append(i)
        return self.selected()

    def selected(self):
        return ",".join(str(i) for i in self.sel)

    def setattr(self, attr, value):
        if not self.sel:
            bad("nothing is selected")
        if attr == "name":
            v = clean_name(value)
            if v is None:
                bad("name is not valid")
        elif attr == "function":
            if value not in FUNCS:
                bad("function must be housing, office, retail, civic or industry")
            v = value
        elif attr == "floors":
            v = whole(value)
            if v is None or v < 1 or v > 200:
                bad("floors must be a whole number from 1 to 200")
        else:
            bad("attribute '%s' is unknown" % attr)
        self.push()
        key = {"name": "name", "function": "func", "floors": "floors"}[attr]
        for i in self.sel:
            self.find(i)[key] = v
        return str(len(self.sel))

    def translate(self, dx, dy):
        self.push()
        for i in self.sel:
            e = self.find(i)
            e["poly"] = [(x + dx, y + dy) for (x, y) in e["poly"]]
        return str(len(self.sel))

    def move(self, a, b):
        if not self.sel:
            bad("nothing is selected")
        dx, dy = real(a), real(b)
        if dx is None or dy is None:
            bad("distances must be decimal numbers")
        return self.translate(dx, dy)

    def movesnap(self, a, b, g):
        if not self.sel:
            bad("nothing is selected")
        dx, dy, gr = real(a), real(b), real(g)
        if None in (dx, dy, gr):
            bad("distances and grid must be decimal numbers")
        if gr <= 0:
            bad("grid must be above zero")
        return self.translate(math.floor(dx / gr + 0.5) * gr, math.floor(dy / gr + 0.5) * gr)

    def rotate(self, a):
        if not self.sel:
            bad("nothing is selected")
        ang = real(a)
        if ang is None:
            bad("angle must be a decimal number")
        pts = [p for i in self.sel for p in self.find(i)["poly"]]
        cx = sum(p[0] for p in pts) / len(pts)
        cy = sum(p[1] for p in pts) / len(pts)
        c, s = math.cos(math.radians(ang)), math.sin(math.radians(ang))
        self.push()
        for i in self.sel:
            e = self.find(i)
            e["poly"] = [(cx + (x - cx) * c - (y - cy) * s, cy + (x - cx) * s + (y - cy) * c) for (x, y) in e["poly"]]
        return str(len(self.sel))

    def movev(self, i, k, sx, sy):
        e = self.find(i)
        if e is None:
            bad("element %d is not in the proposal" % i)
        if k < 0 or k >= len(e["poly"]):
            bad("vertex %d does not exist" % k)
        x, y = real(sx), real(sy)
        if x is None or y is None:
            bad("coordinates must be decimal numbers")
        self.push()
        e["poly"][k] = (x, y)
        return num(x) + " " + num(y)

    def copy(self):
        if not self.sel:
            bad("nothing is selected")
        import copy as cp
        self.clip = [cp.deepcopy(e) for e in self.elems() if e["id"] in self.sel]
        return str(len(self.clip))

    def paste(self, n):
        if not self.clip:
            bad("nothing was copied")
        if n < 1 or n > len(self.props):
            bad("proposal %d does not exist" % n)
        import copy as cp
        self.push()
        ids = []
        for e in self.clip:
            ne = cp.deepcopy(e)
            ne["id"] = self.nid
            self.nid += 1
            ids.append(ne["id"])
            self.props[n - 1]["el"].append(ne)
        if n - 1 == self.cur:
            self.sel = ids
        return ",".join(str(i) for i in ids)

    def delete(self):
        if not self.sel:
            bad("nothing is selected")
        self.push()
        n = len(self.sel)
        self.props[self.cur]["el"] = [e for e in self.elems() if e["id"] not in self.sel]
        self.sel = []
        return str(n)

    def demolish(self, i):
        if i not in [b["id"] for b in self.base]:
            bad("item %d is not in the base scene" % i)
        if i in self.props[self.cur]["dem"]:
            bad("item %d is already removed here" % i)
        self.push()
        self.props[self.cur]["dem"].append(i)
        return "removed"

    def visible(self):
        dem = self.props[self.cur]["dem"]
        return ",".join(str(i) for i in [b["id"] for b in self.base if b["id"] not in dem] + [e["id"] for e in self.elems()])

    def total(self):
        dem = self.props[self.cur]["dem"]
        es = [b for b in self.base if b["id"] not in dem] + self.elems()
        return "%d|%s" % (len(es), num(sum(poly_area(e["poly"]) * e["floors"] for e in es)))

    def get(self, i, attr):
        cand = [b for b in self.base if b["id"] == i] + [e for e in self.elems() if e["id"] == i]
        if not cand:
            bad("element %d is not in the scene" % i)
        e = cand[-1]
        if attr == "name":
            return e["name"]
        if attr == "function":
            return e["func"]
        if attr == "floors":
            return str(e["floors"])
        if attr == "area":
            return num(poly_area(e["poly"]))
        if attr == "gross":
            return num(poly_area(e["poly"]) * e["floors"])
        if attr == "poly":
            return ";".join(num(x) + " " + num(y) for (x, y) in e["poly"])
        bad("attribute '%s' is unknown" % attr)

    def do_undo(self):
        if not self.undo:
            bad("nothing to undo")
        self.redo.append(self.snap())
        self.restore(self.undo.pop())
        return "ok"

    def do_redo(self):
        if not self.redo:
            bad("nothing to redo")
        self.undo.append(self.snap())
        self.restore(self.redo.pop())
        return "ok"

    def depth(self):
        return "%d|%d" % (len(self.undo), len(self.redo))


def dimension(text):
    t, k = text, 1.0
    if len(t) > 2 and t.endswith("cm"):
        t, k = t[:-2], 0.01
    elif len(t) > 2 and t.endswith("mm"):
        t, k = t[:-2], 0.001
    elif len(t) > 1 and t.endswith("m"):
        t = t[:-1]
    v = real(t)
    if v is None:
        bad("'%s' is not a length" % text)
    if not v > 0:
        bad("a length must be above zero")
    return num(v * k)


def polar(sx, sy, sl, sa):
    x, y, l, a = real(sx), real(sy), real(sl), real(sa)
    if None in (x, y, l, a):
        bad("values must be decimal numbers")
    if l < 0:
        bad("length must not be negative")
    return num(x + l * math.cos(math.radians(a))) + " " + num(y + l * math.sin(math.radians(a)))


TEMPLATES = ("blank", "residential", "mixed_use", "campus")
WINDOW = 30 * 24 * 3600


def pref(s, ch):
    if len(s) >= 2 and s[0] == ch:
        v = whole(s[1:])
        if v is not None and v > 0:
            return v
    return None


def tparse(s):
    return int(s) if re.fullmatch(r"[0-9]{1,12}", s) else None


class Proj:
    def __init__(self):
        self.hubs = []
        self.projects = {}   # id -> (hub, name, tmpl)
        self.pn = 0
        self.sites = {}      # id -> dict
        self.sn = 0
        self.recent = []
        self.cur_site = 0
        self.sheets = {}
        self.sets = {}
        self.issues = []
        self.nodes = {}
        self.iso = 0

    def addhub(self, raw):
        n = clean_name(raw)
        if n is None:
            bad("hub name is not valid")
        if any(low(h) == low(n) for h in self.hubs):
            bad("hub '%s' exists" % n)
        self.hubs.append(n)
        return n

    def touch(self, i):
        if i in self.recent:
            self.recent.remove(i)
        self.recent.insert(0, i)
        del self.recent[5:]

    def createproject(self, hub, raw, tmpl):
        if hub not in self.hubs:
            bad("hub '%s' is unknown" % hub)
        n = clean_name(raw)
        if n is None:
            bad("project name is not valid")
        if tmpl != "-" and tmpl not in TEMPLATES:
            bad("template '%s' is unknown" % tmpl)
        if any(h == hub and low(nm) == low(n) for (h, nm, _t) in self.projects.values()):
            bad("project '%s' exists in the hub" % n)
        self.pn += 1
        self.projects[self.pn] = (hub, n, "" if tmpl == "-" else tmpl)
        self.touch(self.pn)
        return "p%d" % self.pn

    def openproject(self, ref):
        i = pref(ref, "p")
        if i is None or i not in self.projects:
            bad("project '%s' is unknown" % ref)
        self.touch(i)
        return ref

    def recent_text(self):
        return ",".join("p%d" % i for i in self.recent)

    def current(self):
        n = 0
        if self.recent:
            n = sum(1 for s in self.sites.values() if s["project"] == self.recent[0] and not s["del"])
        return ("p%d" % self.recent[0] if self.recent else "none") + "|" + ("s%d" % self.cur_site if self.cur_site else "none") + "|" + str(n)

    def pinfo(self, ref):
        i = pref(ref, "p")
        if i is None or i not in self.projects:
            return "unknown"
        h, n, t = self.projects[i]
        return "%s/%s/%s" % (h, n, t or "none")

    def newsite(self, pid, raw, rawloc, st):
        n, loc, t = clean_name(raw), clean_name(rawloc), tparse(st)
        if n is None:
            bad("site name is not valid")
        if loc is None:
            bad("site location is not valid")
        if t is None:
            bad("time must be a whole number of seconds")
        if any(s["project"] == pid and not s["del"] and low(s["name"]) == low(n) for s in self.sites.values()):
            bad("site '%s' exists in the project" % n)
        self.sn += 1
        self.sites[self.sn] = {"project": pid, "name": n, "loc": loc, "edit": t, "del": False, "dat": 0, "props": []}
        return "s%d" % self.sn

    def addsite(self, pr, raw, loc, st):
        i = pref(pr, "p")
        if i is None or i not in self.projects:
            bad("project '%s' is unknown" % pr)
        return self.newsite(i, raw, loc, st)

    def quicksite(self, raw, loc, st):
        if not self.recent:
            bad("no project has been opened")
        return self.newsite(self.recent[0], raw, loc, st)

    def listsites(self, pr):
        i = pref(pr, "p")
        if i is None:
            return ""
        rows = [(sid, s) for sid, s in self.sites.items() if s["project"] == i and not s["del"]]
        rows.sort(key=lambda r: (-r[1]["edit"], r[1]["name"].encode()))
        return ";".join("s%d:%s:%s:%d" % (sid, s["name"], s["loc"], s["edit"]) for sid, s in rows)

    def live(self, ref):
        i = pref(ref, "s")
        if i is None or i not in self.sites or self.sites[i]["del"]:
            bad("site '%s' is unknown" % ref)
        return i, self.sites[i]

    def opensite(self, ref):
        i, s = self.live(ref)
        self.cur_site = i
        self.touch(s["project"])
        return ref

    def editsite(self, ref, st):
        i, s = self.live(ref)
        t = tparse(st)
        if t is None:
            bad("time must be a whole number of seconds")
        if t < s["edit"]:
            bad("time is before the last edit")
        s["edit"] = t
        return str(t)

    def siteproposal(self, ref, raw):
        i, s = self.live(ref)
        n = clean_name(raw)
        if n is None:
            bad("proposal name is not valid")
        if any(low(p) == low(n) for p in s["props"]):
            bad("proposal '%s' exists" % n)
        s["props"].append(n)
        return str(len(s["props"]))

    def siteproposals(self, ref):
        i = pref(ref, "s")
        if i is None or i not in self.sites or self.sites[i]["del"]:
            bad("site '%s' is unknown" % ref)
        return ",".join(self.sites[i]["props"])

    def deletesite(self, ref, confirm, st):
        i, s = self.live(ref)
        if confirm != "yes":
            bad("deleting a site needs confirmation")
        t = tparse(st)
        if t is None:
            bad("time must be a whole number of seconds")
        if t < s["edit"]:
            bad("time is before the last edit")
        s["del"], s["dat"] = True, t
        if self.cur_site == i:
            self.cur_site = 0
        return "deleted"

    def bin(self, st):
        t = tparse(st)
        if t is None:
            return ""
        rows = sorted(((s["dat"], i) for i, s in self.sites.items() if s["del"] and t - s["dat"] <= WINDOW))
        return ",".join("s%d" % i for (_d, i) in rows)

    def recover(self, ref, st):
        i = pref(ref, "s")
        if i is None or i not in self.sites or not self.sites[i]["del"]:
            bad("site '%s' is not in the bin" % ref)
        s = self.sites[i]
        t = tparse(st)
        if t is None:
            bad("time must be a whole number of seconds")
        if t < s["dat"]:
            bad("time is before the deletion")
        if t - s["dat"] > WINDOW:
            bad("the recovery period has passed")
        if any((not o["del"]) and o["project"] == s["project"] and low(o["name"]) == low(s["name"]) for o in self.sites.values()):
            bad("a site named '%s' exists" % s["name"])
        s["del"] = False
        return ref

    def publish(self, num_, title):
        a, b = clean_name(num_), clean_name(title)
        if a is None or b is None:
            bad("sheet number and title must be valid names")
        self.sheets.setdefault(a, []).append(b)
        return str(len(self.sheets[a]))

    def sheets_text(self):
        return ";".join("%s:%s:v%d" % (k, self.sheets[k][-1], len(self.sheets[k])) for k in sorted(self.sheets))

    def sheetver(self, num_, sn):
        if num_ not in self.sheets:
            bad("sheet '%s' is unknown" % num_)
        n = whole(sn)
        if n is None or n < 1 or n > len(self.sheets[num_]):
            bad("version %s does not exist" % sn)
        return self.sheets[num_][n - 1]

    def issueset(self, raw):
        n = clean_name(raw)
        if n is None:
            bad("set name is not valid")
        if n in self.sets:
            bad("set '%s' exists" % n)
        if not self.sheets:
            bad("there are no sheets to issue")
        self.sets[n] = ",".join("%s:v%d" % (k, len(self.sheets[k])) for k in sorted(self.sheets))
        return self.sets[n]

    def setcontents(self, n):
        if n not in self.sets:
            bad("set '%s' is unknown" % n)
        return self.sets[n]

    def issue(self, rawtitle, kind, a, b, c):
        t = clean_name(rawtitle)
        if t is None:
            bad("issue title is not valid")
        if kind == "element":
            n = whole(a)
            if n is None or n < 1:
                bad("element number must be above zero")
            where = "element:%d" % n
        elif kind == "view":
            v = clean_name(a)
            if v is None:
                bad("view name is not valid")
            where = "view:" + v
        elif kind == "pinsheet":
            if a not in self.sheets:
                bad("sheet '%s' is unknown" % a)
            x, y = real(b), real(c)
            if x is None or y is None:
                bad("position must be decimal numbers")
            where = "sheet:%s:%s:%s" % (a, num(x), num(y))
        elif kind == "pinmodel":
            x, y, z = real(a), real(b), real(c)
            if None in (x, y, z):
                bad("position must be decimal numbers")
            where = "model:%s:%s:%s" % (num(x), num(y), num(z))
        else:
            bad("issue kind '%s' is unknown" % kind)
        self.issues.append({"title": t, "where": where, "atts": [], "log": ["created"]})
        return "i%d" % len(self.issues)

    def iss(self, ref):
        i = pref(ref, "i")
        if i is None or i > len(self.issues):
            bad("issue '%s' is unknown" % ref)
        return self.issues[i - 1]

    def attach(self, ref, raw, ssize):
        it = self.iss(ref)
        n = clean_name(raw)
        if n is None:
            bad("attachment name is not valid")
        z = whole(ssize)
        if z is None or z < 1 or z > 52428800:
            bad("size must be 1 to 52428800 bytes")
        it["atts"].append("%s:%d" % (n, z))
        it["log"].append("attach:" + n)
        return str(len(it["atts"]))

    def node(self, i, parent, raw):
        if i < 1:
            bad("node number must be above zero")
        if i in self.nodes:
            bad("node %d exists" % i)
        if parent != 0 and parent not in self.nodes:
            bad("parent %d is unknown" % parent)
        n = clean_name(raw)
        if n is None:
            bad("node name is not valid")
        self.nodes[i] = parent
        return str(i)

    def walk(self, node, depth, plain, out):
        if node != 0:
            out.append(str(node) if plain else "%d:%d" % (node, depth))
        for k in sorted(self.nodes):
            if self.nodes[k] == node:
                self.walk(k, depth + 1, plain, out)

    def tree(self):
        out = []
        self.walk(0, 0, False, out)
        return ",".join(out)

    def isolate(self, i):
        if i not in self.nodes:
            bad("node %d is unknown" % i)
        self.iso = i
        return self.shown()

    def shown(self):
        out = []
        self.walk(self.iso, 0, True, out)
        return ",".join(out)


class Rig:
    def __init__(self):
        self.w, self.e, self.p = Work(), Edit(), Proj()
        self.scale = 1.0


def need_whole(s):
    n = whole(s)
    if n is None:
        bad("number expected")
    return n


def execute(rig, cmd):
    a = [x.replace("\x1e", "|") for x in cmd.split("|")]
    op = a[0]

    def g(i):
        return a[i] if i < len(a) else ""

    w, e, p = rig.w, rig.e, rig.p
    if op == "enable":
        return w.enable(g(1), g(2))
    if op == "central":
        return w.central()
    if op == "saveascentral":
        return w.saveascentral(g(1))
    if op == "workset":
        return w.workset(g(1))
    if op == "active":
        return w.setactive(g(1))
    if op == "worksets":
        return ",".join(w.worksets)
    if op == "gray":
        w.gray = g(1) == "on"
        return "ok"
    if op == "addelem":
        return w.addelem(need_whole(g(1)), g(2))
    if op == "grayed":
        return "true" if w.grayed(need_whole(g(1))) else "false"
    if op == "elemws":
        return w.need_el(need_whole(g(1)))[0]
    if op == "local":
        return w.local(g(1))
    if op == "locals":
        return ",".join(x[0] for x in w.users)
    if op == "base":
        return str(w.need_user(g(1))[1])
    if op == "editable":
        return w.editable(g(1), need_whole(g(2)))
    if op == "owner":
        i = need_whole(g(1))
        return w.el[i][1] if i in w.el and w.el[i][1] else "none"
    if op == "owned":
        return ",".join(str(i) for i in sorted(w.el) if w.el[i][1] == g(1))
    if op == "edit":
        return w.edit(g(1), need_whole(g(2)), need_whole(g(3)))
    if op == "lvalue":
        return w.lvalue(g(1), need_whole(g(2)))
    if op == "value":
        return str(w.need_el(need_whole(g(1)))[2])
    if op == "relinquish":
        return w.relinquish(g(1), need_whole(g(2)))
    if op == "relall":
        return w.relall(g(1))
    if op == "request":
        return w.request(g(1), need_whole(g(2)))
    if op == "requests":
        return w.requests(g(1))
    if op == "grant":
        return w.grant(g(1), need_whole(g(2)), g(3))
    if op == "deny":
        return w.deny(g(1), need_whole(g(2)), g(3))
    if op == "syncsettings":
        return w.syncsettings(g(1), g(2) == "on")
    if op == "sync":
        return w.syncnow(g(1))
    if op == "syncwith":
        return w.syncwith(g(1), g(2), g(3) == "on")
    if op == "revision":
        return str(w.rev)
    if op == "history":
        return w.history()
    if op == "restore":
        return w.restore(need_whole(g(1)))
    if op == "detach":
        rig.w = w.detach(g(1), g(2))
        return "detached"
    if op == "describe":
        return w.describe()
    if op == "open":
        return w.openset(g(1), g(2))
    if op == "openlist":
        return w.openlist()
    if op == "closefile":
        return w.closefile()
    if op == "savereminder":
        return w.savereminder(need_whole(g(1)))
    if op == "syncreminder":
        return w.syncreminder(need_whole(g(1)))
    if op == "savedue":
        n = need_whole(g(1))
        return "true" if w.save_min > 0 and n >= w.save_min else "false"
    if op == "syncdue":
        n = need_whole(g(1))
        return "true" if w.sync_min > 0 and n >= w.sync_min else "false"
    if op == "display":
        return w.setdisplay(g(1))
    if op == "colour":
        return w.colour(g(1), g(2))
    if op == "ecolour":
        return w.ecolour(need_whole(g(1)), g(2))
    if op == "addbox":
        return e.addbox(g(1), g(2), g(3), g(4), g(5), g(6))
    if op == "addbase":
        return e.addbase(g(1), g(2), g(3), g(4), g(5), g(6))
    if op == "proposal":
        return e.proposal(g(1))
    if op == "use":
        return e.use(need_whole(g(1)))
    if op == "select":
        return e.select(need_whole(g(1)))
    if op == "toggle":
        return e.toggle(need_whole(g(1)))
    if op == "clearsel":
        e.sel = []
        return "ok"
    if op == "selected":
        return e.selected()
    if op == "set":
        return e.setattr(g(1), g(2))
    if op == "move":
        return e.move(g(1), g(2))
    if op == "movesnap":
        return e.movesnap(g(1), g(2), g(3))
    if op == "rotate":
        return e.rotate(g(1))
    if op == "movev":
        return e.movev(need_whole(g(1)), need_whole(g(2)), g(3), g(4))
    if op == "copy":
        return e.copy()
    if op == "paste":
        return e.paste(need_whole(g(1)))
    if op == "delete":
        return e.delete()
    if op == "demolish":
        return e.demolish(need_whole(g(1)))
    if op == "visible":
        return e.visible()
    if op == "total":
        return e.total()
    if op == "get":
        return e.get(need_whole(g(1)), g(2))
    if op == "undo":
        return e.do_undo()
    if op == "redo":
        return e.do_redo()
    if op == "depth":
        return e.depth()
    if op == "dim":
        return dimension(g(1))
    if op == "polar":
        return polar(g(1), g(2), g(3), g(4))
    if op == "calibrate":
        k, pp = real(g(1)), real(g(2))
        if k is None or pp is None:
            bad("values must be decimal numbers")
        if not k > 0 or not pp > 0:
            bad("both lengths must be above zero")
        rig.scale = k / pp
        return num(rig.scale)
    if op == "scale":
        return num(rig.scale)
    if op == "dist":
        v = [real(g(i)) for i in (1, 2, 3, 4)]
        if None in v:
            bad("values must be decimal numbers")
        return num(math.hypot(v[2] - v[0], v[3] - v[1]) * rig.scale)
    if op == "parea":
        pts = parse_points(g(1))
        if pts is None or len(pts) < 3:
            bad("an area needs at least three points as 'x y;x y;x y'")
        return num(poly_area(pts) * rig.scale * rig.scale)
    if op == "angle":
        pts = parse_points(g(1))
        if pts is None or len(pts) != 3:
            bad("an angle needs three points as 'x y;x y;x y'")
        (ax, ay), (bx, by), (cx, cy) = pts
        u, v = (ax - bx, ay - by), (cx - bx, cy - by)
        if u == (0, 0) or v == (0, 0):
            bad("an arm of the angle has no length")
        return num(math.degrees(abs(math.atan2(u[0] * v[1] - u[1] * v[0], u[0] * v[0] + u[1] * v[1]))))
    if op == "addhub":
        return p.addhub(g(1))
    if op == "createproject":
        return p.createproject(g(1), g(2), g(3))
    if op == "openproject":
        return p.openproject(g(1))
    if op == "recent":
        return p.recent_text()
    if op == "current":
        return p.current()
    if op == "pinfo":
        return p.pinfo(g(1))
    if op == "addsite":
        return p.addsite(g(1), g(2), g(3), g(4))
    if op == "quicksite":
        return p.quicksite(g(1), g(2), g(3))
    if op == "sites":
        return p.listsites(g(1))
    if op == "opensite":
        return p.opensite(g(1))
    if op == "editsite":
        return p.editsite(g(1), g(2))
    if op == "siteproposal":
        return p.siteproposal(g(1), g(2))
    if op == "siteproposals":
        return p.siteproposals(g(1))
    if op == "deletesite":
        return p.deletesite(g(1), g(2), g(3))
    if op == "bin":
        return p.bin(g(1))
    if op == "recover":
        return p.recover(g(1), g(2))
    if op == "publish":
        return p.publish(g(1), g(2))
    if op == "sheets":
        return p.sheets_text()
    if op == "sheetver":
        return p.sheetver(g(1), g(2))
    if op == "issueset":
        return p.issueset(g(1))
    if op == "setcontents":
        return p.setcontents(g(1))
    if op == "issue":
        return p.issue(g(1), g(2), g(3), g(4), g(5))
    if op == "reopen":
        return p.iss(g(1))["where"]
    if op == "attach":
        return p.attach(g(1), g(2), g(3))
    if op == "attachments":
        return ";".join(p.iss(g(1))["atts"])
    if op == "ilog":
        it = p.iss(g(1))
        return it["title"] + "|" + ",".join(it["log"])
    if op == "node":
        return p.node(need_whole(g(1)), need_whole(g(2)), g(3))
    if op == "tree":
        return p.tree()
    if op == "isolate":
        return p.isolate(need_whole(g(1)))
    if op == "unisolate":
        p.iso = 0
        return "ok"
    if op == "shown":
        return p.shown()
    bad("unknown command " + op)


def run(cmds):
    rig = Rig()
    out = []
    for c in cmds:
        try:
            out.append((c, True, execute(rig, c)))
        except Fail as f:
            out.append((c, False, str(f)))
    return out
