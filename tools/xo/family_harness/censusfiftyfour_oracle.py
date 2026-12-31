#!/usr/bin/env python3
"""Independent model of the census54 document commands (written from the command table in gen_censusfiftyfour.py, not from the C++).
State is plain dicts and lists; every command is a function of (state, words) that returns a refusal reason or None."""
import copy
import math
import re

KINDS = ["edge", "face", "group", "component", "column", "slab", "zone", "mesh", "polyline", "object"]
NAME_RE = re.compile(r"^[A-Za-z0-9_-]{1,32}$")
INT_RE = re.compile(r"^-?[0-9]{1,9}$")
RECORDED = {"create_" + k for k in KINDS} | {
    "delete", "clear", "delete_ids", "move_ids", "cut", "paste", "paste_in_place", "hide", "unhide_selected", "unhide_all", "lock",
    "unlock_selected", "unlock_all", "group", "ungroup", "tag_create", "tag_assign", "tag_delete", "tag_purge_unused", "scene_add",
    "scene_delete", "scene_remove", "scene_move_up", "scene_move_down", "story_add", "story_insert", "story_delete", "page_add",
    "page_delete", "page_duplicate", "page_item_add"}


def new_state():
    return {"ents": [], "sel": [], "tags": ["Untagged"], "scenes": [], "scur": -1, "stories": [["Ground", 3000]], "sact": 0,
            "pages": [["Page1", 0]], "pcur": 0, "nid": 1, "ngrp": 1, "pcnt": 1}


def is_int(t):
    return INT_RE.match(t) is not None


def pos_ids(words):
    out = []
    for t in words:
        if not is_int(t) or int(t) < 1:
            return None
        if int(t) not in out:
            out.append(int(t))
    return out


class Doc:
    def __init__(self):
        self.s = new_state()
        self.clip = []
        self.undo = []
        self.redo = []

    def dump(self):
        s = self.s
        o = []
        for e in s["ents"]:
            o.append("entity %d %s %s %d %d %d hidden=%d locked=%d group=%d" % (e["id"], e["kind"], e["tag"], e["x"], e["y"], e["z"], e["h"], e["l"], e["g"]))
        o.append("selection " + (",".join(str(i) for i in s["sel"]) or "-"))
        o.append("clipboard %d" % len(self.clip))
        o.append("tags " + ",".join(s["tags"]))
        o.append("scenes " + (",".join(s["scenes"]) or "-") + " current=%d" % s["scur"])
        el = 0
        st = []
        for n, h in s["stories"]:
            st.append("%s:%d:%d" % (n, h, el))
            el += h
        o.append("stories " + ",".join(st) + " active=%d" % s["sact"])
        o.append("pages " + ",".join("%s:%d" % (n, c) for n, c in s["pages"]) + " current=%d" % s["pcur"])
        return "\n".join(o) + "\n"

    # -- running
    def run(self, line):
        parts = line.split(";")
        if len(parts) == 1:
            return self._one(parts[0], True)
        saved = (copy.deepcopy(self.s), copy.deepcopy(self.clip))
        rec = False
        for i, p in enumerate(parts):
            w = p.split()
            if w and w[0] in ("undo", "redo"):
                self.s, self.clip = saved
                return False, "group: step %d is %s" % (i + 1, w[0])
            if w and w[0] in RECORDED:
                rec = True
            ok, msg = self._one(p, False)
            if not ok:
                self.s, self.clip = saved
                return False, "group: step %d: %s" % (i + 1, msg)
        if rec:
            self.undo.append(saved[0])
            self.redo = []
        return True, "group: %d steps" % len(parts)

    def _one(self, text, record):
        w = text.split()
        if not w:
            return False, "empty command"
        before = (copy.deepcopy(self.s), copy.deepcopy(self.clip))
        why = self._dispatch(w)
        if why is not None:
            self.s, self.clip = before
            if why.startswith("!"):
                return False, why[1:]
            return False, "%s: %s" % (w[0], why)
        if record and w[0] in RECORDED:
            self.undo.append(before[0])
            self.redo = []
        return True, "%s: done" % w[0]

    def _dispatch(self, w):
        c = w[0]
        if c.startswith("create_") and c[7:] in KINDS:
            return self.create(w, c[7:])
        table = {"delete": self.delete, "clear": self.delete, "delete_ids": self.delete_ids, "move_ids": self.move_ids,
                 "select_all": lambda w: self.select_all(w, False), "select_all_unlocked": lambda w: self.select_all(w, True),
                 "select_none": self.select_none, "change_selection": self.change_selection, "element_select": self.element_select,
                 "select_same_tag": self.select_same_tag, "copy": self.copy, "cut": self.cut,
                 "paste": lambda w: self.paste(w, False), "paste_in_place": lambda w: self.paste(w, True),
                 "hide": lambda w: self.flag(w, "h", True, "hide"), "unhide_selected": lambda w: self.flag(w, "h", False, "unhide_selected"),
                 "unhide_all": lambda w: self.flag_all(w, "h", "unhide_all"), "lock": lambda w: self.flag(w, "l", True, "lock"),
                 "unlock_selected": lambda w: self.flag(w, "l", False, "unlock_selected"), "unlock_all": lambda w: self.flag_all(w, "l", "unlock_all"),
                 "group": self.group, "ungroup": self.ungroup, "tag_create": self.tag_create, "tag_assign": self.tag_assign,
                 "tag_delete": self.tag_delete, "tag_purge_unused": self.tag_purge, "scene_add": self.scene_add,
                 "scene_delete": self.scene_delete, "scene_remove": self.scene_remove, "scene_move_up": lambda w: self.scene_move(w, -1),
                 "scene_move_down": lambda w: self.scene_move(w, 1), "scene_prev": lambda w: self.scene_step(w, -1),
                 "scene_next": lambda w: self.scene_step(w, 1), "story_add": self.story_add, "story_insert": self.story_insert,
                 "story_delete": self.story_delete, "story_switch": self.story_switch, "page_add": self.page_add,
                 "page_delete": self.page_delete, "page_duplicate": self.page_duplicate, "page_item_add": self.page_item_add,
                 "page_next": lambda w: self.page_step(w, 1), "page_prev": lambda w: self.page_step(w, -1),
                 "undo": lambda w: self.undo_redo(w, True), "redo": lambda w: self.undo_redo(w, False)}
        if c in table:
            return table[c](w)
        return "!unknown command " + c

    # -- helpers
    def ent(self, i):
        for e in self.s["ents"]:
            if e["id"] == i:
                return e
        return None

    def selected(self):
        return [e for e in self.s["ents"] if e["id"] in self.s["sel"]]

    def tag_index(self, n):
        for i, t in enumerate(self.s["tags"]):
            if t.lower() == n.lower():
                return i
        return -1

    def check_ids(self, ids):
        for i in ids:
            if self.ent(i) is None:
                return "unknown id %d" % i
        return None

    # -- entities
    def create(self, w, kind):
        n = len(w) - 1
        if n < 3 or n % 3:
            return "needs one or more x y z triples"
        for t in w[1:]:
            if not is_int(t):
                return "bad number " + t
        v = [int(t) for t in w[1:]]
        for k in range(0, n, 3):
            self.s["ents"].append({"id": self.s["nid"], "kind": kind, "tag": "Untagged", "x": v[k], "y": v[k + 1], "z": v[k + 2], "h": 0, "l": 0, "g": 0})
            self.s["nid"] += 1
        return None

    def delete(self, w):
        if len(w) != 1:
            return "takes no arguments"
        if not self.s["sel"]:
            return "nothing selected"
        gone = [e["id"] for e in self.selected() if not e["l"]]
        if not gone:
            return "every selected item is locked"
        self.s["ents"] = [e for e in self.s["ents"] if e["id"] not in gone]
        self.s["sel"] = [i for i in self.s["sel"] if i not in gone]
        return None

    def delete_ids(self, w):
        ids = pos_ids(w[1:]) if len(w) > 1 else None
        if ids is None:
            return "needs one or more ids"
        bad = self.check_ids(ids)
        if bad:
            return bad
        self.s["ents"] = [e for e in self.s["ents"] if e["id"] not in ids]
        self.s["sel"] = [i for i in self.s["sel"] if i not in ids]
        return None

    def move_ids(self, w):
        ids = pos_ids(w[4:]) if len(w) >= 5 and all(is_int(t) for t in w[1:4]) else None
        if ids is None:
            return "needs dx dy dz and ids"
        for i in ids:
            e = self.ent(i)
            if e is None:
                return "unknown id %d" % i
            if e["l"]:
                return "id %d is locked" % i
        d = [int(t) for t in w[1:4]]
        for i in ids:
            e = self.ent(i)
            e["x"] += d[0]
            e["y"] += d[1]
            e["z"] += d[2]
        return None

    # -- selection
    def select_all(self, w, unlocked):
        if len(w) != 1:
            return "takes no arguments"
        self.s["sel"] = [e["id"] for e in self.s["ents"] if not e["h"] and not (unlocked and e["l"])]
        return None

    def select_none(self, w):
        if len(w) != 1:
            return "takes no arguments"
        self.s["sel"] = []
        return None

    def change_selection(self, w):
        ids = pos_ids(w[2:]) if len(w) >= 3 and w[1] in ("add", "remove") else None
        if not ids:
            return "needs add or remove and ids"
        bad = self.check_ids(ids)
        if bad:
            return bad
        cur = set(self.s["sel"])
        cur = cur | set(ids) if w[1] == "add" else cur - set(ids)
        self.s["sel"] = sorted(cur)
        return None

    def element_select(self, w):
        ids = pos_ids(w[1:]) if len(w) > 1 else None
        if not ids:
            return "needs one or more ids"
        bad = self.check_ids(ids)
        if bad:
            return bad
        self.s["sel"] = sorted(ids)
        return None

    def select_same_tag(self, w):
        if len(w) != 1:
            return "takes no arguments"
        if not self.s["sel"]:
            return "nothing selected"
        tags = {e["tag"] for e in self.selected()}
        extra = [e["id"] for e in self.s["ents"] if not e["h"] and e["tag"] in tags]
        self.s["sel"] = sorted(set(self.s["sel"]) | set(extra))
        return None

    # -- clipboard
    def copy(self, w):
        if len(w) != 1:
            return "takes no arguments"
        if not self.s["sel"]:
            return "nothing selected"
        self.clip = copy.deepcopy(self.selected())
        return None

    def cut(self, w):
        if len(w) != 1:
            return "takes no arguments"
        if not self.s["sel"]:
            return "nothing selected"
        for e in self.selected():
            if e["l"]:
                return "id %d is locked" % e["id"]
        self.clip = copy.deepcopy(self.selected())
        self.s["ents"] = [e for e in self.s["ents"] if e["id"] not in self.s["sel"]]
        self.s["sel"] = []
        return None

    def paste(self, w, in_place):
        if in_place:
            if len(w) != 1:
                return "takes no arguments"
            d = [0, 0, 0]
        else:
            if len(w) != 4 or not all(is_int(t) for t in w[1:]):
                return "needs dx dy dz"
            d = [int(t) for t in w[1:]]
        if not self.clip:
            return "clipboard is empty"
        new = []
        for src in self.clip:
            e = copy.deepcopy(src)
            e["id"] = self.s["nid"]
            self.s["nid"] += 1
            e["x"] += d[0]
            e["y"] += d[1]
            e["z"] += d[2]
            e["h"] = 0
            e["l"] = 0
            e["g"] = 0
            ti = self.tag_index(e["tag"])
            e["tag"] = self.s["tags"][ti] if ti >= 0 else "Untagged"
            self.s["ents"].append(e)
            new.append(e["id"])
        self.s["sel"] = new
        return None

    # -- flags
    def flag(self, w, key, on, name):
        if len(w) != 1:
            return "takes no arguments"
        if not self.s["sel"]:
            return "nothing selected"
        n = 0
        for e in self.selected():
            if e[key] != int(on):
                n += 1
            e[key] = int(on)
        if n == 0:
            return "nothing to change" if on else "none of the selected items is set"
        return None

    def flag_all(self, w, key, name):
        if len(w) != 1:
            return "takes no arguments"
        n = sum(1 for e in self.s["ents"] if e[key])
        if n == 0:
            return "no item is set"
        for e in self.s["ents"]:
            e[key] = 0
        return None

    def group(self, w):
        if len(w) != 1:
            return "takes no arguments"
        sel = self.selected()
        if len(sel) < 2:
            return "needs at least two selected items"
        for e in sel:
            if e["l"]:
                return "id %d is locked" % e["id"]
            if e["g"]:
                return "id %d is already grouped" % e["id"]
        g = self.s["ngrp"]
        self.s["ngrp"] += 1
        for e in sel:
            e["g"] = g
        return None

    def ungroup(self, w):
        if len(w) != 1:
            return "takes no arguments"
        gs = {e["g"] for e in self.selected() if e["g"]}
        if not gs:
            return "no selected item is grouped"
        for e in self.s["ents"]:
            if e["g"] in gs:
                e["g"] = 0
        return None

    # -- tags
    def tag_create(self, w):
        if len(w) != 2 or not NAME_RE.match(w[1]):
            return "needs one name of 1 to 32 letters, digits, _ or -"
        if self.tag_index(w[1]) >= 0:
            return "tag %s exists" % w[1]
        self.s["tags"].append(w[1])
        return None

    def tag_assign(self, w):
        if len(w) != 2:
            return "needs one tag name"
        i = self.tag_index(w[1])
        if i < 0:
            return "unknown tag " + w[1]
        if not self.s["sel"]:
            return "nothing selected"
        for e in self.selected():
            e["tag"] = self.s["tags"][i]
        return None

    def tag_delete(self, w):
        if len(w) < 2:
            return "needs one or more tag names"
        gone = set()
        for n in w[1:]:
            i = self.tag_index(n)
            if i < 0:
                return "unknown tag " + n
            if i == 0:
                return "the tag Untagged cannot be deleted"
            gone.add(self.s["tags"][i])
        self.s["tags"] = [t for t in self.s["tags"] if t not in gone]
        for e in self.s["ents"]:
            if e["tag"] in gone:
                e["tag"] = "Untagged"
        return None

    def tag_purge(self, w):
        if len(w) != 1:
            return "takes no arguments"
        used = {e["tag"] for e in self.s["ents"]}
        keep = [t for i, t in enumerate(self.s["tags"]) if i == 0 or t in used]
        if len(keep) == len(self.s["tags"]):
            return "no unused tag"
        self.s["tags"] = keep
        return None

    # -- scenes
    def scene_index(self, n):
        for i, t in enumerate(self.s["scenes"]):
            if t.lower() == n.lower():
                return i
        return -1

    def scene_add(self, w):
        if len(w) != 2 or not NAME_RE.match(w[1]):
            return "needs one name of 1 to 32 letters, digits, _ or -"
        if self.scene_index(w[1]) >= 0:
            return "scene %s exists" % w[1]
        self.s["scenes"].append(w[1])
        self.s["scur"] = len(self.s["scenes"]) - 1
        return None

    def scene_drop(self, at):
        del self.s["scenes"][at]
        n = len(self.s["scenes"])
        cur = self.s["scur"]
        if n == 0:
            cur = -1
        elif at < cur:
            cur -= 1
        elif at == cur and cur >= n:
            cur = n - 1
        self.s["scur"] = cur

    def scene_delete(self, w):
        if len(w) != 1:
            return "takes no arguments"
        if self.s["scur"] < 0:
            return "there is no scene"
        self.scene_drop(self.s["scur"])
        return None

    def scene_remove(self, w):
        if len(w) != 2:
            return "needs one scene name"
        at = self.scene_index(w[1])
        if at < 0:
            return "unknown scene " + w[1]
        self.scene_drop(at)
        return None

    def scene_move(self, w, d):
        if len(w) != 2:
            return "needs one scene name"
        at = self.scene_index(w[1])
        if at < 0:
            return "unknown scene " + w[1]
        to = at + d
        if to < 0 or to >= len(self.s["scenes"]):
            return "scene is already first" if d < 0 else "scene is already last"
        sc = self.s["scenes"]
        sc[at], sc[to] = sc[to], sc[at]
        if self.s["scur"] == at:
            self.s["scur"] = to
        elif self.s["scur"] == to:
            self.s["scur"] = at
        return None

    def scene_step(self, w, d):
        if len(w) != 1:
            return "takes no arguments"
        to = self.s["scur"] + d
        if self.s["scur"] < 0 or to < 0 or to >= len(self.s["scenes"]):
            return "no scene in that direction"
        self.s["scur"] = to
        return None

    # -- stories
    def story_index(self, n):
        for i, (t, _) in enumerate(self.s["stories"]):
            if t.lower() == n.lower():
                return i
        return -1

    def story_add(self, w):
        if len(w) != 4 or w[1] not in ("above", "below") or not NAME_RE.match(w[2]) or not is_int(w[3]) or not 1 <= int(w[3]) <= 100000:
            return "needs above or below, a name and a height from 1 to 100000"
        if self.story_index(w[2]) >= 0:
            return "story %s exists" % w[2]
        if w[1] == "above":
            self.s["stories"].append([w[2], int(w[3])])
            self.s["sact"] = len(self.s["stories"]) - 1
        else:
            self.s["stories"].insert(0, [w[2], int(w[3])])
            self.s["sact"] = 0
        return None

    def story_insert(self, w):
        if len(w) != 4 or not is_int(w[1]) or not NAME_RE.match(w[2]) or not is_int(w[3]) or not 1 <= int(w[3]) <= 100000:
            return "needs an index, a name and a height from 1 to 100000"
        at = int(w[1])
        if at < 0 or at > len(self.s["stories"]):
            return "index out of range"
        if self.story_index(w[2]) >= 0:
            return "story %s exists" % w[2]
        self.s["stories"].insert(at, [w[2], int(w[3])])
        self.s["sact"] = at
        return None

    def story_delete(self, w):
        if len(w) != 2 or not is_int(w[1]):
            return "needs an index"
        at = int(w[1])
        if at < 0 or at >= len(self.s["stories"]):
            return "index out of range"
        if len(self.s["stories"]) == 1:
            return "the last story cannot be deleted"
        del self.s["stories"][at]
        if at < self.s["sact"]:
            self.s["sact"] -= 1
        elif self.s["sact"] >= len(self.s["stories"]):
            self.s["sact"] = len(self.s["stories"]) - 1
        return None

    def story_switch(self, w):
        if len(w) != 2 or not is_int(w[1]):
            return "needs an index"
        at = int(w[1])
        if at < 0 or at >= len(self.s["stories"]):
            return "index out of range"
        self.s["sact"] = at
        return None

    # -- pages
    def page_add(self, w):
        if len(w) != 1:
            return "takes no arguments"
        self.s["pcnt"] += 1
        self.s["pages"].append(["Page%d" % self.s["pcnt"], 0])
        self.s["pcur"] = len(self.s["pages"]) - 1
        return None

    def page_delete(self, w):
        if len(w) != 1:
            return "takes no arguments"
        if len(self.s["pages"]) == 1:
            return "the last page cannot be deleted"
        del self.s["pages"][self.s["pcur"]]
        if self.s["pcur"] >= len(self.s["pages"]):
            self.s["pcur"] = len(self.s["pages"]) - 1
        return None

    def page_duplicate(self, w):
        if len(w) != 1:
            return "takes no arguments"
        n, c = self.s["pages"][self.s["pcur"]]
        self.s["pages"].insert(self.s["pcur"] + 1, [n + "_copy", c])
        self.s["pcur"] += 1
        return None

    def page_item_add(self, w):
        if len(w) != 1:
            return "takes no arguments"
        self.s["pages"][self.s["pcur"]][1] += 1
        return None

    def page_step(self, w, d):
        if len(w) != 1:
            return "takes no arguments"
        to = self.s["pcur"] + d
        if to < 0 or to >= len(self.s["pages"]):
            return "already on the last page" if d > 0 else "already on the first page"
        self.s["pcur"] = to
        return None

    def undo_redo(self, w, is_undo):
        if len(w) != 1:
            return "takes no arguments"
        src, dst = (self.undo, self.redo) if is_undo else (self.redo, self.undo)
        if not src:
            return "nothing to undo" if is_undo else "nothing to redo"
        dst.append(copy.deepcopy(self.s))
        self.s = src.pop()
        return None


# ---------------------------------------------------------------------------- transformation stack (4x4 homogeneous matrices)
def mat_mul(a, b):
    return [[sum(a[i][k] * b[k][j] for k in range(4)) for j in range(4)] for i in range(4)]


def ident():
    return [[1.0 if i == j else 0.0 for j in range(4)] for i in range(4)]


def rodrigues(axis, deg):
    """rotation matrix about the unit vector `axis` by deg degrees (right-hand rule), Rodrigues' formula"""
    th = math.radians(deg)
    x, y, z = axis
    k = [[0, -z, y], [z, 0, -x], [-y, x, 0]]
    k2 = [[sum(k[i][m] * k[m][j] for m in range(3)) for j in range(3)] for i in range(3)]
    m = ident()
    for i in range(3):
        for j in range(3):
            m[i][j] = (1.0 if i == j else 0.0) + math.sin(th) * k[i][j] + (1 - math.cos(th)) * k2[i][j]
    return m


NUM_RE = re.compile(r"^[0-9.eE+-]+$")


def parse_num(t):
    if not NUM_RE.match(t):
        return None
    try:
        v = float(t)
    except ValueError:
        return None
    return v if math.isfinite(v) else None


class Stack:
    def __init__(self):
        self.mats = []

    def run(self, line):
        w = line.split()
        if not w:
            return False, "empty command"
        c = w[0]
        a = []
        for t in w[1:]:
            v = parse_num(t)
            if v is None:
                return False, "%s: bad number %s" % (c, t)
            a.append(v)
        if c == "ntr":
            return (True, str(len(self.mats))) if not a else (False, "ntr: takes no arguments")
        if c == "del":
            if len(a) != 1 or a[0] != math.floor(a[0]):
                return False, "del: needs one whole number"
            if a[0] < 1 or a[0] > len(self.mats):
                return False, "del: more than the active steps"
            del self.mats[len(self.mats) - int(a[0]):]
            return True, "del: done"
        m = ident()
        need = {"addx": 1, "addy": 1, "addz": 1, "add2": 2, "mulx": 1, "muly": 1, "mulz": 1, "mul2": 2, "rotx": 1, "roty": 1, "rotz": 1, "rot2": 1, "xform": 12}
        if c not in need:
            return False, "unknown command " + c
        if len(a) != need[c]:
            return False, "%s: needs %d number%s" % (c, need[c], "" if need[c] == 1 else "s")
        if c.startswith("add"):
            if c == "add2":
                m[0][3], m[1][3] = a
            else:
                m["xyz".index(c[3])][3] = a[0]
        elif c.startswith("mul"):
            if any(v == 0 for v in a):
                return False, "%s: factor is zero" % c
            if c == "mul2":
                m[0][0], m[1][1] = a
            else:
                i = "xyz".index(c[3])
                m[i][i] = a[0]
        elif c.startswith("rot"):
            axis = {"x": (1, 0, 0), "y": (0, 1, 0), "z": (0, 0, 1), "2": (0, 0, 1)}[c[3]]
            m = rodrigues(axis, a[0])
        else:
            for i in range(3):
                for j in range(4):
                    m[i][j] = a[i * 4 + j]
        if len(self.mats) >= 64:
            return False, "%s: too many active steps" % c
        self.mats.append(mat_mul(self.mats[-1], m) if self.mats else m)
        return True, "%s: done" % c

    def apply(self, p):
        if not self.mats:
            return list(p)
        m = self.mats[-1]
        return [sum(m[i][k] * p[k] for k in range(3)) + m[i][3] for i in range(3)]
