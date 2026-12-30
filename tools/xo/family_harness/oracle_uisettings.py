#!/usr/bin/env python3
"""Independent oracle of the UI settings family (census44): a second implementation of the spec table below, written with
plain dicts and lists (not a port of the C++), that turns a case script into the expected transcript.

SPEC (own words, defined for Dino 8; nothing here is a vendor value).
Script: one command per line, tokens split on single spaces; in a token  \\n = line feed,  \\_ = space,  \\\\ = backslash;
the token  ~  means the empty string.  Setup commands print nothing when they succeed.  Every other command prints one line:
"ok" or "ok <detail>" or "err <message>"; any text output is escaped the same way.
History: each successful state-changing command records one undo step and empties the redo list; refused commands change nothing.
Setup commands are not undoable and empty both lists.  Float text is printf %.12g.
"""
import math
import re
from fractions import Fraction


def esc(s):
    return s.replace("\\", "\\\\").replace("\n", "\\n")


def unesc(tok):
    if tok == "~":
        return ""
    out, i = [], 0
    while i < len(tok):
        if tok[i] == "\\" and i + 1 < len(tok):
            out.append({"n": "\n", "_": " ", "\\": "\\"}[tok[i + 1]])
            i += 2
        else:
            out.append(tok[i])
            i += 1
    return "".join(out)


KEYS = set(list("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789") + ["SPACE", "TAB", "RET", "ESC"] + ["F%d" % n for n in range(1, 13)])
NAME_RE = re.compile(r"^[A-Za-z0-9_.]+$")
KIND_WORD = {"bool": "boolean", "int": "integer", "float": "float", "string": "string", "enum": "enum"}


def canon_mods(m):
    if m == "-":
        return "-"
    if not m or len(set(m)) != len(m) or any(c not in "csa" for c in m):
        return None
    return "".join(c for c in "csa" if c in m)


def round_half_away(x):  # x: Fraction
    n = math.floor(abs(x) + Fraction(1, 2))
    return -n if x < 0 else n


def fmt(v):
    return "%.12g" % v


class World:
    def __init__(self):
        self.decl = {}      # name -> dict(kind, lo, hi, items, maxlen)
        self.order = []
        self.default = {}
        self.cur = {"val": {}, "set": {}, "maps": [], "next": 1, "ws": [], "active": 0, "status": "",
                    "ctx": [], "ci": 0, "pin": False, "filter": ""}
        self.undo, self.redo = [], []

    # -- history
    def snap(self):
        import copy
        return copy.deepcopy(self.cur)

    def commit(self, new, detail=""):
        self.undo.append(self.cur)
        self.redo = []
        self.cur = new
        return ("ok", detail)

    def clear(self):
        self.undo, self.redo = [], []

    def new(self):
        return self.snap()

    # -- helpers
    def prop(self, name, kind):
        if name not in self.decl:
            return None, ("err", "unknown property: " + name)
        d = self.decl[name]
        if d["kind"] != kind:
            return None, ("err", "property %s is not %s" % (name, KIND_WORD[kind]))
        return d, None

    def text_of(self, name):
        d, v = self.decl[name], self.cur["val"][name]
        k = d["kind"]
        if k == "bool":
            return "true" if v else "false"
        if k == "int":
            return str(v)
        if k == "float":
            return fmt(v)
        if k == "string":
            return '"' + v + '"'
        return d["items"][v]

    def put(self, name, v, mark=True):
        n = self.new()
        n["val"][name] = v
        if mark:
            n["set"][name] = True
        return self.commit(n)

    def declare(self, name, d, default):
        if not NAME_RE.match(name):
            return ("err", "invalid declaration: " + name)
        if name in self.decl:
            return ("err", "already declared: " + name)
        self.decl[name] = d
        self.order.append(name)
        self.default[name] = default
        self.cur["val"][name] = default
        self.cur["set"][name] = False
        self.clear()
        return ("ok", "")

    def find_map(self, st, name):
        for m in st["maps"]:
            if m["name"] == name:
                return m
        return None

    def spec_check(self, op, key, mods):
        if not NAME_RE.match(op):
            return None, "invalid operator name: " + op
        if key not in KEYS:
            return None, "invalid key: " + key
        c = canon_mods(mods)
        if c is None:
            return None, "invalid modifiers: " + mods
        return c, None

    def ws_index(self, st, name):
        for i, w in enumerate(st["ws"]):
            if w["name"] == name:
                return i
        return -1

    # -- the commands
    def run(self, line):
        t = line.split(" ")
        c, a = t[0], [unesc(x) for x in t[1:]]
        f = getattr(self, "c_" + c, None)
        if f is None:
            raise ValueError("unknown command " + c)
        return f(*a)

    def c_decl_bool(self, n, d):
        return self.declare(n, {"kind": "bool"}, int(d))

    def c_decl_int(self, n, lo, hi, d):
        lo, hi, d = int(lo), int(hi), int(d)
        if lo > hi or not lo <= d <= hi:
            return ("err", "invalid declaration: " + n)
        return self.declare(n, {"kind": "int", "lo": lo, "hi": hi}, d)

    def c_decl_float(self, n, lo, hi, d):
        lo, hi, d = float(lo), float(hi), float(d)
        if not (lo <= hi and lo <= d <= hi):
            return ("err", "invalid declaration: " + n)
        return self.declare(n, {"kind": "float", "lo": lo, "hi": hi}, d)

    def c_decl_string(self, n, ml, d):
        ml = int(ml)
        if len(d) > ml:
            return ("err", "invalid declaration: " + n)
        return self.declare(n, {"kind": "string", "maxlen": ml}, d)

    def c_decl_enum(self, n, di, items):
        items, di = (items.split(",") if items else []), int(di)
        if di >= len(items) or len(set(items)) != len(items) or not all(NAME_RE.match(i) for i in items):
            return ("err", "invalid declaration: " + n)
        return self.declare(n, {"kind": "enum", "items": items, "lo": 0, "hi": len(items) - 1}, di)

    def c_set_bool(self, n, v):
        d, e = self.prop(n, "bool")
        return e or self.put(n, int(v))

    def c_set_int(self, n, v):
        d, e = self.prop(n, "int")
        if e:
            return e
        v = int(v)
        if not d["lo"] <= v <= d["hi"]:
            return ("err", "value out of range for " + n)
        return self.put(n, v)

    def c_set_float(self, n, v):
        d, e = self.prop(n, "float")
        if e:
            return e
        v = float(v)
        if math.isnan(v) or math.isinf(v):
            return ("err", "value is not finite")
        if not d["lo"] <= v <= d["hi"]:
            return ("err", "value out of range for " + n)
        return self.put(n, v)

    def c_set_string(self, n, v):
        d, e = self.prop(n, "string")
        if e:
            return e
        if len(v) > d["maxlen"]:
            return ("err", "text too long for " + n)
        return self.put(n, v)

    def c_set_enum(self, n, item):
        d, e = self.prop(n, "enum")
        if e:
            return e
        if item not in d["items"]:
            return ("err", "not a declared item of %s: %s" % (n, item))
        return self.put(n, d["items"].index(item))

    def c_toggle(self, n):
        d, e = self.prop(n, "bool")
        return e or self.put(n, 1 - self.cur["val"][n])

    def _cycle(self, n, kind, fwd, wrap):
        d, e = self.prop(n, kind)
        if e:
            return e
        v = self.cur["val"][n] + (1 if int(fwd) else -1)
        if v > d["hi"] or v < d["lo"]:
            if not int(wrap):
                return ("err", "at the end of the range: " + n)
            v = d["lo"] if int(fwd) else d["hi"]
        return self.put(n, v)

    def c_cycle_int(self, n, fwd, wrap):
        return self._cycle(n, "int", fwd, wrap)

    def c_cycle_enum(self, n, fwd, wrap):
        return self._cycle(n, "enum", fwd, wrap)

    def c_scale_int(self, n, f):
        d, e = self.prop(n, "int")
        if e:
            return e
        f = float(f)
        if math.isnan(f) or math.isinf(f):
            return ("err", "factor is not finite")
        r = round_half_away(Fraction(self.cur["val"][n]) * Fraction(f))
        return self.put(n, max(d["lo"], min(d["hi"], r)))

    def c_scale_float(self, n, f):
        d, e = self.prop(n, "float")
        if e:
            return e
        f = float(f)
        if math.isnan(f) or math.isinf(f):
            return ("err", "factor is not finite")
        return self.put(n, max(d["lo"], min(d["hi"], self.cur["val"][n] * f)))

    def c_reset(self, n):
        if n not in self.decl:
            return ("err", "unknown property: " + n)
        return self.put(n, self.default[n], mark=False)

    def c_unset(self, n):
        if n not in self.decl:
            return ("err", "unknown property: " + n)
        new = self.new()
        new["val"][n] = self.default[n]
        new["set"][n] = False
        return self.commit(new)

    def c_op_defaults(self, p):
        if p == "":
            return ("err", "empty prefix")
        hit = [n for n in self.order if n.startswith(p + ".")]
        if not hit:
            return ("err", "no properties under prefix: " + p)
        new = self.new()
        for n in hit:
            new["val"][n] = self.default[n]
            new["set"][n] = False
        return self.commit(new, str(len(hit)))

    def c_get(self, n):
        if n not in self.decl:
            return ("err", "unknown property: " + n)
        return ("ok", self.text_of(n))

    def c_isset(self, n):
        if n not in self.decl:
            return ("err", "unknown property: " + n)
        return ("ok", "true" if self.cur["set"][n] else "false")

    # keymaps
    def c_keymap(self, n):
        if not NAME_RE.match(n):
            return ("err", "invalid keymap name: " + n)
        if self.find_map(self.cur, n):
            return ("err", "already defined: " + n)
        self.cur["maps"].append({"name": n, "items": []})
        self.clear()
        return ("ok", "")

    def c_factory(self, m, op, key, mods):
        mp = self.find_map(self.cur, m)
        if not mp:
            return ("err", "unknown keymap: " + m)
        cm, e = self.spec_check(op, key, mods)
        if e:
            return ("err", e)
        i = self.cur["next"]
        self.cur["next"] += 1
        mp["items"].append({"id": i, "op": op, "key": key, "mods": cm, "fac": True, "gone": False, "f": (op, key, cm)})
        self.clear()
        return ("ok", str(i))

    def c_key_add(self, m, op, key, mods):
        if not self.find_map(self.cur, m):
            return ("err", "unknown keymap: " + m)
        cm, e = self.spec_check(op, key, mods)
        if e:
            return ("err", e)
        new = self.new()
        i = new["next"]
        new["next"] += 1
        self.find_map(new, m)["items"].append({"id": i, "op": op, "key": key, "mods": cm, "fac": False, "gone": False, "f": None})
        return self.commit(new, str(i))

    def _item(self, st, m, i):
        for it in self.find_map(st, m)["items"]:
            if it["id"] == i:
                return it
        return None

    def c_key_remove(self, m, i):
        i = int(i)
        if not self.find_map(self.cur, m):
            return ("err", "unknown keymap: " + m)
        new = self.new()
        it = self._item(new, m, i)
        if it is None or it["gone"]:
            return ("err", "no such item: %d" % i)
        if it["fac"]:
            it["gone"] = True
        else:
            mp = self.find_map(new, m)
            mp["items"] = [x for x in mp["items"] if x["id"] != i]
        return self.commit(new)

    def c_key_edit(self, m, i, key, mods):
        i = int(i)
        if not self.find_map(self.cur, m):
            return ("err", "unknown keymap: " + m)
        if key not in KEYS:
            return ("err", "invalid key: " + key)
        cm = canon_mods(mods)
        if cm is None:
            return ("err", "invalid modifiers: " + mods)
        new = self.new()
        it = self._item(new, m, i)
        if it is None or it["gone"]:
            return ("err", "no such item: %d" % i)
        it["key"], it["mods"] = key, cm
        return self.commit(new)

    def c_key_restore(self, m, i):
        i = int(i)
        if not self.find_map(self.cur, m):
            return ("err", "unknown keymap: " + m)
        new = self.new()
        it = self._item(new, m, i)
        if it is None:
            return ("err", "no such item: %d" % i)
        if not it["fac"]:
            return ("err", "not a factory item: %d" % i)
        it["op"], it["key"], it["mods"] = it["f"]
        it["gone"] = False
        return self.commit(new)

    def _restore_map(self, mp):
        mp["items"] = [x for x in mp["items"] if x["fac"]]
        for it in mp["items"]:
            it["op"], it["key"], it["mods"] = it["f"]
            it["gone"] = False

    def c_map_restore(self, m):
        if not self.find_map(self.cur, m):
            return ("err", "unknown keymap: " + m)
        new = self.new()
        self._restore_map(self.find_map(new, m))
        return self.commit(new)

    def c_conflicts(self, m):
        mp = self.find_map(self.cur, m)
        if not mp:
            return ("err", "unknown keymap: " + m)
        live = [x for x in mp["items"] if not x["gone"]]
        groups = {}
        for x in live:
            groups.setdefault((x["key"], x["mods"]), []).append(x["id"])
        ids = sorted(i for g in groups.values() if len(g) > 1 for i in g)
        return ("ok", ",".join(map(str, ids)) if ids else "none")

    def c_list(self, m):
        mp = self.find_map(self.cur, m)
        if not mp:
            return ("err", "unknown keymap: " + m)
        parts = ["%d:%s:%s:%s:%s" % (x["id"], x["op"], x["key"], x["mods"], "f" if x["fac"] else "u") for x in mp["items"] if not x["gone"]]
        return ("ok", " ".join(parts) if parts else "empty")

    def export_text(self):
        out = ""
        for mp in self.cur["maps"]:
            out += "map %s\n" % mp["name"]
            for x in mp["items"]:
                if not x["gone"]:
                    out += "item %s %s %s\n" % (x["op"], x["key"], x["mods"])
        return out

    def c_export(self):
        return ("ok", self.export_text())

    def c_import(self, text):
        parsed = []
        lines = text.split("\n")
        if lines and lines[-1] == "":
            lines.pop()
            ended = True
        else:
            ended = text == ""
        for n, ln in enumerate(lines, 1):
            w = "line %d: " % n
            if n == len(lines) and not ended:
                return ("err", w + "missing line end")
            if ln == "":
                return ("err", w + "empty line")
            p = ln.split(" ")
            if p[0] == "map" and len(p) == 2:
                if not self.find_map(self.cur, p[1]):
                    return ("err", w + "unknown keymap: " + p[1])
                parsed.append((p[1], []))
            elif p[0] == "item" and len(p) == 4:
                if not parsed:
                    return ("err", w + "item before any map")
                cm, e = self.spec_check(p[1], p[2], p[3])
                if e:
                    return ("err", w + e)
                parsed[-1][1].append((p[1], p[2], cm))
            else:
                return ("err", w + "bad line")
        new = self.new()
        seen = set()
        for name, items in parsed:
            mp = self.find_map(new, name)
            if name not in seen:
                seen.add(name)
                mp["items"] = [x for x in mp["items"] if x["fac"]]
                for x in mp["items"]:
                    x["gone"] = True
            for (op, key, cm) in items:
                mp["items"].append({"id": new["next"], "op": op, "key": key, "mods": cm, "fac": False, "gone": False, "f": None})
                new["next"] += 1
        return self.commit(new)

    # workspaces
    def c_workspace(self, n):
        if n == "":
            return ("err", "empty workspace name")
        if len(n) > 63:
            return ("err", "name too long")
        if self.ws_index(self.cur, n) >= 0:
            return ("err", "duplicate workspace: " + n)
        self.cur["ws"].append({"name": n, "pin": False})
        self.clear()
        return ("ok", "")

    def _ws(self, n):
        i = self.ws_index(self.cur, n)
        return (i, None) if i >= 0 else (-1, ("err", "unknown workspace: " + n))

    def c_ws_dup(self, n):
        i, e = self._ws(n)
        if e:
            return e
        base = n[:-4] if re.search(r"\.[0-9]{3}$", n) else n
        k = 1
        while self.ws_index(self.cur, "%s.%03d" % (base, k)) >= 0:
            k += 1
        fresh = "%s.%03d" % (base, k)
        if len(fresh) > 63:
            return ("err", "name too long")
        new = self.new()
        new["ws"].insert(i + 1, {"name": fresh, "pin": self.cur["ws"][i]["pin"]})
        if new["active"] > i:
            new["active"] += 1
        return self.commit(new, fresh)

    def c_ws_delete(self, n):
        i, e = self._ws(n)
        if e:
            return e
        if len(self.cur["ws"]) == 1:
            return ("err", "cannot delete the last workspace")
        new = self.new()
        del new["ws"][i]
        a = new["active"]
        if a > i:
            a -= 1
        new["active"] = min(a, len(new["ws"]) - 1)
        return self.commit(new)

    def _reorder(self, n, front):
        i, e = self._ws(n)
        if e:
            return e
        new = self.new()
        keep = new["ws"][new["active"]]["name"]
        w = new["ws"].pop(i)
        new["ws"].insert(0, w) if front else new["ws"].append(w)
        new["active"] = [x["name"] for x in new["ws"]].index(keep)
        return self.commit(new)

    def c_ws_front(self, n):
        return self._reorder(n, True)

    def c_ws_back(self, n):
        return self._reorder(n, False)

    def c_ws_cycle(self, fwd):
        if not self.cur["ws"]:
            return ("err", "no workspaces")
        new = self.new()
        k = len(new["ws"])
        new["active"] = (new["active"] + (1 if int(fwd) else -1)) % k
        return self.commit(new)

    def c_screen_set(self, n):
        i, e = self._ws(n)
        if e:
            return e
        new = self.new()
        new["active"] = i
        return self.commit(new)

    def c_pin_toggle(self, n):
        i, e = self._ws(n)
        if e:
            return e
        new = self.new()
        new["ws"][i]["pin"] = not new["ws"][i]["pin"]
        return self.commit(new)

    def c_status_set(self, tok):
        t = tok
        if len(t) > 120:
            return ("err", "status text too long")
        new = self.new()
        new["status"] = t
        return self.commit(new)

    def c_status_get(self):
        return ("ok", self.cur["status"])

    def c_ws_list(self):
        s = " ".join(w["name"] + ("*" if i == self.cur["active"] else "") + ("^" if w["pin"] else "") for i, w in enumerate(self.cur["ws"]))
        return ("ok", s if s else "none")

    # properties editor
    def c_contexts(self, names):
        names = names.split(",") if names else []
        if not names:
            return ("err", "no contexts")
        for i, n in enumerate(names):
            if not NAME_RE.match(n):
                return ("err", "invalid context name: " + n)
            if n in names[:i]:
                return ("err", "duplicate context: " + n)
        self.cur.update({"ctx": names, "ci": 0, "pin": False, "filter": ""})
        self.clear()
        return ("ok", "")

    def c_toggle_pin(self):
        if not self.cur["ctx"]:
            return ("err", "no contexts")
        new = self.new()
        new["pin"] = not new["pin"]
        return self.commit(new)

    def c_ctx_cycle(self, fwd):
        if not self.cur["ctx"]:
            return ("err", "no contexts")
        if self.cur["pin"]:
            return ("err", "properties context is pinned")
        new = self.new()
        new["ci"] = (new["ci"] + (1 if int(fwd) else -1)) % len(new["ctx"])
        return self.commit(new)

    def c_ctx_change(self, n):
        if n not in self.cur["ctx"]:
            return ("err", "unknown context: " + n)
        if self.cur["pin"]:
            return ("err", "properties context is pinned")
        new = self.new()
        new["ci"] = new["ctx"].index(n)
        return self.commit(new)

    def c_filter_start(self, tok):
        t = tok
        if t == "":
            return ("err", "empty filter")
        if len(t) > 64:
            return ("err", "filter too long")
        new = self.new()
        new["filter"] = t
        return self.commit(new)

    def c_filter_clear(self):
        if self.cur["filter"] == "":
            return ("err", "no filter to clear")
        new = self.new()
        new["filter"] = ""
        return self.commit(new)

    def c_editor(self):
        if not self.cur["ctx"]:
            return ("ok", "none")
        return ("ok", "ctx=%s pinned=%d filter=%s" % (self.cur["ctx"][self.cur["ci"]], int(self.cur["pin"]), self.cur["filter"]))

    # history
    def c_undo(self):
        if not self.undo:
            return ("err", "nothing to undo")
        self.redo.append(self.cur)
        self.cur = self.undo.pop()
        return ("ok", "")

    def c_redo(self):
        if not self.redo:
            return ("err", "nothing to redo")
        self.undo.append(self.cur)
        self.cur = self.redo.pop()
        return ("ok", "")

    def c_depth(self):
        return ("ok", "%d/%d" % (len(self.undo), len(self.redo)))


SILENT = ("decl_", "keymap", "workspace", "contexts")


def transcript(script):
    """Expected transcript of a script (list of lines)."""
    w = World()
    out = []
    for line in script:
        cmd = line.split(" ")[0]
        status, text = w.run(line)
        if status == "ok" and cmd.startswith(SILENT):
            continue
        out.append(("ok" + (" " + esc(text) if text != "" else "")) if status == "ok" else "err " + esc(text))
    return out
