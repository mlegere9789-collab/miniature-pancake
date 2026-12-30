#!/usr/bin/env python3
"""Independent oracle for the census20 node-editor batch (Blender operator rows on node-editor document state, with undo).

Writes dino8-kernel/tests/extra/data/fam_nodeeditorstate_data.h and tools/xo/family_harness/nodeeditor_census20_rows.json.
Nothing here calls the repository. The oracle is a small functional state machine (an immutable state per step plus a history list) written from the
clause list in ROWS below; it uses sets, tuples and slicing where the C++ uses in-place edits, so the two share no code or shape.
Python 3.9, standard library only.

    python3 tools/xo/family_harness/gen_nodeeditor_census20.py          # regenerate
    python3 tools/xo/family_harness/gen_nodeeditor_census20.py --check  # fail when the committed files differ
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
OUT = os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_nodeeditorstate_data.h")
OUT_ROWS = os.path.join(HERE, "nodeeditor_census20_rows.json")
OUT_TESTS = os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_nodeeditorstate_tests.cpp")

MAX_ITEMS = 8
ZONE_GAP = 300.0

# ----------------------------------------------------------------------------------------------------------- oracle
FLAGS = ("muted", "collapsed", "preview", "options", "hidesock")


def new_node(nid, typ, x, y):
    return dict(id=nid, type=typ, x=x, y=y, sel=False, muted=False, collapsed=False, preview=True, options=True, hidesock=False,
                partner=0, items=(), act_item=-1, serial=1)


def upd(state, nid, **kw):
    nodes = tuple(dict(n, **kw) if n["id"] == nid else n for n in state["nodes"])
    return dict(state, nodes=nodes)


def deselect_all(nodes):
    return tuple(dict(n, sel=False) for n in nodes)


class Oracle:
    def __init__(self):
        self.s = dict(nodes=(), links=(), active=0, next_id=1)
        self.hist = []
        self.out = []

    def step(self, new):
        if new != self.s:
            self.hist.append(self.s)
        self.s = new

    def find(self, nid):
        for n in self.s["nodes"]:
            if n["id"] == nid:
                return n
        return None

    # operators -----------------------------------------------------------------------------------------------
    def add_node(self, typ, x, y):
        if typ <= 0:
            raise ValueError("type")
        nid = self.s["next_id"]
        node = dict(new_node(nid, typ, x, y), sel=True)
        self.step(dict(self.s, nodes=deselect_all(self.s["nodes"]) + (node,), active=nid, next_id=nid + 1))
        return nid

    def add_zone(self, kind, x, y):
        if kind not in (1, 2, 3, 4):
            raise ValueError("kind")
        a = self.s["next_id"]
        b = a + 1
        na = dict(new_node(a, 100 * kind + 1, x, y), sel=True, partner=b)
        nb = dict(new_node(b, 100 * kind + 2, x + ZONE_GAP, y), sel=True, partner=a)
        self.step(dict(self.s, nodes=deselect_all(self.s["nodes"]) + (na, nb), active=a, next_id=b + 1))
        return a

    def add_link(self, a, sa, b, sb):
        if a == b or self.find(a) is None or self.find(b) is None:
            return 0
        link = (a, sa, b, sb)
        if link in self.s["links"]:
            return 0
        self.step(dict(self.s, links=self.s["links"] + (link,)))
        return 1

    def delete(self):
        gone = {n["id"] for n in self.s["nodes"] if n["sel"]}
        if not gone:
            return 0
        keep = tuple(dict(n, partner=0 if n["partner"] in gone else n["partner"]) for n in self.s["nodes"] if n["id"] not in gone)
        links = tuple(l for l in self.s["links"] if l[0] not in gone and l[2] not in gone)
        self.step(dict(self.s, nodes=keep, links=links, active=0 if self.s["active"] in gone else self.s["active"]))
        return 1

    def duplicate(self, dx, dy):
        srcs = [n for n in self.s["nodes"] if n["sel"]]
        if not srcs:
            return 0
        base = self.s["next_id"]
        mapping = {n["id"]: base + i for i, n in enumerate(srcs)}
        copies = tuple(dict(n, id=mapping[n["id"]], x=n["x"] + dx, y=n["y"] + dy, sel=True, partner=mapping.get(n["partner"], 0)) for n in srcs)
        clinks = tuple((mapping[l[0]], l[1], mapping[l[2]], l[3]) for l in self.s["links"] if l[0] in mapping and l[2] in mapping)
        act = mapping.get(self.s["active"], base + len(srcs) - 1)
        self.step(dict(self.s, nodes=deselect_all(self.s["nodes"]) + copies, links=self.s["links"] + clinks, active=act,
                       next_id=base + len(srcs)))
        return len(srcs)

    def toggle(self, flag):
        if flag not in range(5):
            raise ValueError("flag")
        name = FLAGS[flag]
        if not any(n["sel"] for n in self.s["nodes"]):
            return 0
        self.step(dict(self.s, nodes=tuple(dict(n, **{name: not n[name]}) if n["sel"] else n for n in self.s["nodes"])))
        return 1

    def select(self, nid, mode):
        if mode not in (0, 1, 2):
            raise ValueError("mode")
        if nid == 0:
            if mode != 0:
                return 0
            self.step(dict(self.s, nodes=deselect_all(self.s["nodes"])))
            return 1
        hit = self.find(nid)
        if hit is None:
            return 0
        if mode == 0:
            nodes = tuple(dict(n, sel=(n["id"] == nid)) for n in self.s["nodes"])
            now = True
        elif mode == 1:
            nodes = tuple(dict(n, sel=True) if n["id"] == nid else n for n in self.s["nodes"])
            now = True
        else:
            nodes = tuple(dict(n, sel=not n["sel"]) if n["id"] == nid else n for n in self.s["nodes"])
            now = not hit["sel"]
        self.step(dict(self.s, nodes=nodes, active=nid if now else self.s["active"]))
        return 1

    def select_all(self, action):
        if action not in range(4):
            raise ValueError("action")
        anysel = any(n["sel"] for n in self.s["nodes"])
        if action == 0:
            nodes = tuple(dict(n, sel=True) for n in self.s["nodes"])
        elif action == 1:
            nodes = deselect_all(self.s["nodes"])
        elif action == 2:
            nodes = tuple(dict(n, sel=not n["sel"]) for n in self.s["nodes"])
        else:
            nodes = tuple(dict(n, sel=not anysel) for n in self.s["nodes"])
        changed = nodes != self.s["nodes"]
        self.step(dict(self.s, nodes=nodes))
        return 1 if changed else 0

    def item_target(self, nid, kind):
        n = self.find(nid)
        return n if n is not None and n["type"] == kind else None

    def add_item(self, nid, kind):
        n = self.item_target(nid, kind)
        if n is None or len(n["items"]) >= MAX_ITEMS:
            return 0
        pos = n["act_item"] + 1
        items = n["items"][:pos] + (n["serial"],) + n["items"][pos:]
        self.step(upd(self.s, nid, items=items, act_item=pos, serial=n["serial"] + 1))
        return 1

    def move_item(self, nid, kind, idx, step):
        if step not in (-1, 1):
            raise ValueError("step")
        n = self.item_target(nid, kind)
        if n is None:
            return 0
        cnt = len(n["items"])
        to = idx + step
        if not (0 <= idx < cnt and 0 <= to < cnt):
            return 0
        lst = list(n["items"])
        lst[idx], lst[to] = lst[to], lst[idx]
        a = n["act_item"]
        a = to if a == idx else (idx if a == to else a)
        self.step(upd(self.s, nid, items=tuple(lst), act_item=a))
        return 1

    def remove_item(self, nid, kind, idx):
        n = self.item_target(nid, kind)
        if n is None or not (0 <= idx < len(n["items"])):
            return 0
        items = n["items"][:idx] + n["items"][idx + 1:]
        a = n["act_item"]
        if a > idx:
            a -= 1
        elif a == idx:
            a = min(idx, len(items) - 1)
        self.step(upd(self.s, nid, items=items, act_item=a))
        return 1

    def undo(self):
        if not self.hist:
            return 0
        self.s = self.hist.pop()
        return 1

    def snapshot(self):
        s = self.s
        v = [s["active"], s["next_id"], len(s["nodes"])]
        for n in s["nodes"]:
            v += [n["id"], n["type"], n["x"], n["y"]] + [int(n[k]) for k in ("sel", "muted", "collapsed", "preview", "options", "hidesock")]
            v += [n["partner"], len(n["items"]), n["act_item"], n["serial"]] + list(n["items"])
        v.append(len(s["links"]))
        for l in s["links"]:
            v += list(l)
        return [float(x) for x in v]


# opcode -> (name, argument count)
OPS = {1: ("add_node", 3), 2: ("add_zone", 3), 3: ("add_link", 4), 4: ("delete", 0), 5: ("duplicate", 2), 6: ("toggle", 1), 7: ("select", 2),
       8: ("select_all", 1), 9: ("add_item", 2), 10: ("move_item", 4), 11: ("remove_item", 3), 12: ("undo", 0), 13: ("snapshot", 0),
       14: ("undo_depth", 0)}


def run(ops):
    """Runs a script (list of [opcode, args...]); returns the flattened result, or None when an operator refuses its arguments."""
    o = Oracle()
    out = []
    try:
        for op in ops:
            code, args = op[0], op[1:]
            name = OPS[code][0]
            assert len(args) == OPS[code][1], op
            if name == "snapshot":
                out += o.snapshot()
            elif name == "undo_depth":
                out.append(float(len(o.hist)))
            else:
                out.append(float(getattr(o, name)(*args)))
    except ValueError:
        return None
    return out


# script builders ------------------------------------------------------------------------------------------------
def ADD(t, x, y): return [1, t, x, y]
def ZONE(k, x, y): return [2, k, x, y]
def LINK(a, sa, b, sb): return [3, a, sa, b, sb]
DEL = [4]
def DUP(dx, dy): return [5, dx, dy]
def TOG(f): return [6, f]
def SEL(i, m): return [7, i, m]
def SALL(a): return [8, a]
def AITEM(n, k): return [9, n, k]
def MITEM(n, k, i, s): return [10, n, k, i, s]
def RITEM(n, k, i): return [11, n, k, i]
UNDO = [12]
SNAP = [13]
DEPTH = [14]


def flat(ops):
    out = []
    for op in ops:
        out += [float(x) for x in op]
    return out


# ---------------------------------------------------------------------------------------------------------- the rows
# Each row: id, test name, builder key, parameters. The Register statement is narrowed in make_rows() below.
ROWS = []


def row(rid, op, label, **kw):
    ROWS.append(dict(id="D8-BLENDER-NODE-%04d" % rid, op=op, label=label, **kw))


# add node: type code is the row's own
row(4, "add", "Add Color", type=11)
row(5, "add", "Add Empty Group", type=12)
row(7, "add", "Add Node Group", type=13)
row(14, "add", "Add Node", type=14)
row(17, "add", "Add Reroute", type=15)
# zones
row(2, "zone", "Add Closure Zone", kind=1)
row(16, "zone", "Add Repeat Zone", kind=2)
row(6, "zone", "Add For Each Geometry Element Zone", kind=3)
row(20, "zone", "Add Zone", kind=4)
# item lists: kind is the node type code that owns the list
for base, kind, name in ((26, 21, "bake"), (29, 22, "capture attribute"), (35, 23, "closure input"), (48, 24, "combine list")):
    row(base, "item_add", "Add Item (%s list)" % name, kind=kind)
    row(base + 1, "item_move", "Move Item (%s list)" % name, kind=kind)
    row(base + 2, "item_remove", "Remove Item (%s list)" % name, kind=kind)
row(57, "delete", "Delete")
row(66, "duplicate", "Duplicate")
row(133, "flag", "Toggle Node Mute", flag=0)
row(110, "flag", "Collapse", flag=1)
row(144, "flag", "Toggle Node Preview", flag=2)
row(142, "flag", "Toggle Node Options", flag=3)
row(109, "flag", "Toggle Hidden Node Sockets", flag=4)
row(157, "select", "Select")
row(158, "selectall", "(De)select All")


def undo_pair(prefix, setup, op):
    """effect case ops: setup, snapshot, op, snapshot; undo case ops: setup, snapshot, op, undo, snapshot, depth."""
    return setup + [SNAP] + op + [SNAP], setup + [SNAP] + op + [UNDO, SNAP, DEPTH]


def cases_for(r):
    c1, c2, c3 = [], [], []   # (label, ops)
    op = r["op"]
    if op == "add":
        t = r["type"]
        bases = {"empty": [], "one": [ADD(t + 50, 1.0, 2.0)], "two_sel": [ADD(t + 50, 0.0, 0.0), ADD(t + 51, 5.0, 5.0), SEL(1, 1)]}
        for name, setup in bases.items():
            for pos in ((0.0, 0.0), (-12.5, 340.25)):
                e, u = undo_pair(name, setup, [ADD(t, pos[0], pos[1])])
                c1.append(("%s at %g,%g" % (name, pos[0], pos[1]), e))
                c2.append(("undo %s at %g,%g" % (name, pos[0], pos[1]), u))
        c1.append(("three adds in a row", [ADD(t, 1.0, 1.0), ADD(t, 2.0, 2.0), ADD(t + 1, 3.0, 3.0), SNAP]))
        c2.append(("undo twice after three adds", [ADD(t, 1.0, 1.0), ADD(t, 2.0, 2.0), ADD(t, 3.0, 3.0), UNDO, UNDO, SNAP, DEPTH]))
        c2.append(("undo then add reuses the id", [ADD(t, 1.0, 1.0), ADD(t, 2.0, 2.0), UNDO, ADD(t + 2, 9.0, 9.0), SNAP]))
        c2.append(("undo on a fresh editor", [UNDO, SNAP, DEPTH]))
        c3.append(("type 0 refused", [ADD(0, 1.0, 1.0)]))
        c3.append(("negative type refused", [ADD(-3, 1.0, 1.0)]))
        c3.append(("type 1 accepted", [ADD(1, 0.0, 0.0), SNAP]))
        c3.append(("refused after a valid add", [ADD(t, 1.0, 1.0), ADD(0, 2.0, 2.0)]))
    elif op == "zone":
        k = r["kind"]
        for name, setup in (("empty", []), ("with a node", [ADD(7, 3.0, 4.0)]), ("with a zone", [ZONE(1 + k % 4, 0.0, 0.0)])):
            for pos in ((0.0, 0.0), (10.5, -20.25)):
                e, u = undo_pair(name, setup, [ZONE(k, pos[0], pos[1])])
                c1.append(("%s at %g,%g" % (name, pos[0], pos[1]), e))
                c2.append(("undo %s at %g,%g" % (name, pos[0], pos[1]), u))
        c1.append(("two zones then a node", [ZONE(k, 0.0, 0.0), ZONE(k, 0.0, 100.0), ADD(9, 1.0, 1.0), SNAP]))
        c2.append(("undo restores the id counter", [ZONE(k, 0.0, 0.0), UNDO, ZONE(k, 5.0, 5.0), SNAP]))
        for bad in (0, 5, -1):
            c3.append(("kind %d refused" % bad, [ZONE(bad, 0.0, 0.0)]))
        c3.append(("kind 1 and 4 accepted", [ZONE(1, 0.0, 0.0), ZONE(4, 1.0, 1.0), SNAP]))
    elif op in ("item_add", "item_move", "item_remove"):
        k = r["kind"]
        n1 = [ADD(k, 0.0, 0.0)]
        fill = lambda cnt: n1 + [AITEM(1, k) for _ in range(cnt)]
        if op == "item_add":
            for cnt in (0, 1, 3):
                e, u = undo_pair("", fill(cnt), [AITEM(1, k)])
                c1.append(("add to a list of %d" % cnt, e))
                c2.append(("undo add to a list of %d" % cnt, u))
            c1.append(("add after the active item", fill(3) + [MITEM(1, k, 2, -1), AITEM(1, k), SNAP]))
            c1.append(("add after a removal", fill(3) + [RITEM(1, k, 0), AITEM(1, k), AITEM(1, k), SNAP]))
            c1.append(("add to the second node of the kind", fill(1) + [ADD(k, 4.0, 4.0), AITEM(2, k), AITEM(2, k), SNAP]))
            c2.append(("undo twice", fill(2) + [UNDO, UNDO, SNAP, DEPTH]))
            c3.append(("list of 7 accepts one more", fill(7) + [AITEM(1, k), SNAP]))
            c3.append(("full list refuses", fill(8) + [AITEM(1, k), SNAP, DEPTH]))
            c3.append(("full list after a removal accepts", fill(8) + [RITEM(1, k, 3), AITEM(1, k), SNAP]))
            c3.append(("wrong node kind refused", n1 + [AITEM(1, k + 1), SNAP, DEPTH]))
            c3.append(("unknown node refused", [AITEM(5, k), SNAP, DEPTH]))
            c3.append(("node of another type in the document", [ADD(k + 9, 0.0, 0.0), AITEM(1, k), SNAP, DEPTH]))
        elif op == "item_move":
            for idx, step in ((0, 1), (2, -1), (1, 1), (1, -1)):
                e, u = undo_pair("", fill(3), [MITEM(1, k, idx, step)])
                c1.append(("move %d by %d in a list of 3" % (idx, step), e))
                c2.append(("undo move %d by %d" % (idx, step), u))
            c1.append(("active item follows its move", fill(4) + [MITEM(1, k, 3, -1), MITEM(1, k, 2, -1), SNAP]))
            c1.append(("active item swapped by another move", fill(4) + [MITEM(1, k, 2, 1), SNAP]))
            c1.append(("move beside the active item", fill(4) + [MITEM(1, k, 1, 1), SNAP]))
            c1.append(("move away from the active item", fill(4) + [MITEM(1, k, 0, 1), SNAP]))
            c3.append(("first item cannot move up", fill(3) + [MITEM(1, k, 0, -1), SNAP, DEPTH]))
            c3.append(("last item cannot move down", fill(3) + [MITEM(1, k, 2, 1), SNAP, DEPTH]))
            c3.append(("index past the end", fill(3) + [MITEM(1, k, 3, -1), SNAP, DEPTH]))
            c3.append(("negative index", fill(3) + [MITEM(1, k, -1, 1), SNAP, DEPTH]))
            c3.append(("wrong node kind", fill(3) + [MITEM(1, k + 1, 0, 1), SNAP, DEPTH]))
            c3.append(("step 0 refused", fill(3) + [MITEM(1, k, 0, 0)]))
            c3.append(("step 2 refused", fill(3) + [MITEM(1, k, 0, 2)]))
        else:
            for cnt, idx in ((1, 0), (3, 0), (3, 1), (3, 2)):
                e, u = undo_pair("", fill(cnt), [RITEM(1, k, idx)])
                c1.append(("remove %d from a list of %d" % (idx, cnt), e))
                c2.append(("undo remove %d from a list of %d" % (idx, cnt), u))
            c1.append(("remove before the active item", fill(4) + [MITEM(1, k, 3, -1), RITEM(1, k, 0), SNAP]))
            c1.append(("remove after the active item", fill(4) + [MITEM(1, k, 3, -1), RITEM(1, k, 3), SNAP]))
            c1.append(("remove the active item in the middle", fill(4) + [MITEM(1, k, 3, -1), RITEM(1, k, 2), SNAP]))
            c1.append(("other node's list untouched", fill(2) + [ADD(k, 5.0, 5.0), AITEM(2, k), RITEM(1, k, 0), SNAP]))
            c3.append(("index past the end", fill(3) + [RITEM(1, k, 3), SNAP, DEPTH]))
            c3.append(("negative index", fill(3) + [RITEM(1, k, -1), SNAP, DEPTH]))
            c3.append(("empty list", n1 + [RITEM(1, k, 0), SNAP, DEPTH]))
            c3.append(("wrong node kind", fill(3) + [RITEM(1, k + 1, 0), SNAP, DEPTH]))
            c3.append(("unknown node", [RITEM(3, k, 0), SNAP, DEPTH]))
    elif op == "delete":
        graph = [ADD(10, 0.0, 0.0), ADD(11, 1.0, 1.0), ADD(12, 2.0, 2.0), ADD(13, 3.0, 3.0), LINK(1, 0, 2, 0), LINK(2, 1, 3, 0), LINK(3, 0, 4, 2), LINK(1, 0, 4, 1)]
        for name, setup, ops in (
                ("the active node", graph, [DEL]),
                ("two selected nodes", graph + [SEL(2, 1)], [DEL]),
                ("one unselected active", graph + [SEL(2, 0), SEL(4, 1), SEL(4, 2)], [DEL]),
                ("all nodes", graph + [SALL(0)], [DEL]),
                ("a zone half", [ZONE(2, 0.0, 0.0), ADD(9, 5.0, 5.0), SEL(1, 0)], [DEL]),
                ("the whole zone", [ZONE(2, 0.0, 0.0), ADD(9, 5.0, 5.0), SEL(1, 0), SEL(2, 1)], [DEL])):
            e, u = undo_pair("", setup, ops)
            c1.append(("delete " + name, e))
            c2.append(("undo delete " + name, u))
        c1.append(("ids are not reused", graph + [DEL, ADD(14, 0.0, 0.0), SNAP]))
        c1.append(("link to a removed node is gone", graph + [SEL(3, 0), DEL, SNAP]))
        c2.append(("undo twice after two deletes", graph + [DEL, SEL(1, 0), DEL, UNDO, UNDO, SNAP, DEPTH]))
        c3.append(("nothing selected", graph + [SALL(1), DEL, SNAP, DEPTH]))
        c3.append(("empty editor", [DEL, SNAP, DEPTH]))
        c3.append(("link setup: self link refused", graph + [LINK(2, 0, 2, 0), SNAP, DEPTH]))
        c3.append(("link setup: unknown end refused", graph + [LINK(2, 0, 9, 0), LINK(9, 0, 2, 0), SNAP, DEPTH]))
        c3.append(("link setup: repeated link refused", graph + [LINK(1, 0, 2, 0), SNAP, DEPTH]))
        c3.append(("link setup: same nodes other socket accepted", graph + [LINK(1, 5, 2, 0), SNAP, DEPTH]))
        c2.append(("link setup: undo of a link", graph + [UNDO, SNAP, DEPTH]))
    elif op == "duplicate":
        graph = [ADD(10, 0.0, 0.0), ADD(11, 1.0, 1.0), ADD(12, 2.0, 2.0), LINK(1, 0, 2, 0), LINK(2, 1, 3, 0), LINK(1, 3, 3, 1)]
        for name, setup, ops in (
                ("one node", graph, [DUP(10.0, -5.0)]),
                ("two linked nodes", graph + [SEL(2, 1)], [DUP(0.0, 0.0)]),
                ("a node with a link to an unselected node", graph + [SEL(3, 0), SEL(1, 1)], [DUP(1.5, 2.5)]),
                ("all nodes", graph + [SALL(0)], [DUP(100.0, 0.0)]),
                ("active node not selected", graph + [SEL(2, 0), SEL(1, 1), SEL(3, 1), SEL(2, 2)], [DUP(1.0, 1.0)]),
                ("a whole zone", [ZONE(3, 0.0, 0.0)], [DUP(0.0, 50.0)]),
                ("half a zone", [ZONE(3, 0.0, 0.0), SEL(2, 0)], [DUP(0.0, 50.0)])):
            e, u = undo_pair("", setup, ops)
            c1.append(("duplicate " + name, e))
            c2.append(("undo duplicate " + name, u))
        c1.append(("flags and items are copied", [ADD(31, 1.0, 2.0), TOG(0), TOG(1), TOG(2), TOG(3), TOG(4), AITEM(1, 31), AITEM(1, 31), MITEM(1, 31, 1, -1), DUP(4.0, 4.0), SNAP]))
        c1.append(("active node deselected, two copies, last copy active", graph + [SEL(1, 0), SEL(2, 1), SEL(3, 1), SEL(3, 2), DUP(2.0, -3.0), SNAP]))
        c1.append(("no active node, two copies, last copy active", graph + [SEL(3, 0), DEL, SALL(0), DUP(0.5, 0.5), SNAP]))
        c1.append(("duplicate twice", graph + [SEL(1, 0), DUP(1.0, 1.0), DUP(1.0, 1.0), SNAP]))
        c2.append(("undo twice after two duplicates", graph + [DUP(1.0, 1.0), DUP(1.0, 1.0), UNDO, UNDO, SNAP, DEPTH]))
        c3.append(("nothing selected", graph + [SALL(1), DUP(1.0, 1.0), SNAP, DEPTH]))
    elif op == "flag":
        f = r["flag"]
        graph = [ADD(10, 0.0, 0.0), ADD(11, 1.0, 1.0), ADD(12, 2.0, 2.0)]
        other = (f + 1) % 5
        for name, setup in (("only the last node selected", graph), ("two selected", graph + [SEL(1, 1)]), ("all selected", graph + [SALL(0)]),
                            ("a node with another flag set", graph + [TOG(other), SEL(3, 0), SEL(1, 2)])):
            e, u = undo_pair("", setup, [TOG(f)])
            c1.append(("toggle with " + name, e))
            c2.append(("undo toggle with " + name, u))
        c1.append(("toggle twice returns", graph + [SALL(0), TOG(f), TOG(f), SNAP]))
        c1.append(("toggle on a changed selection", graph + [TOG(f), SEL(1, 0), TOG(f), SNAP]))
        c2.append(("undo twice after two toggles", graph + [SALL(0), TOG(f), SEL(2, 0), TOG(f), UNDO, UNDO, SNAP, DEPTH]))
        c3.append(("nothing selected", graph + [SALL(1), TOG(f), SNAP, DEPTH]))
        c3.append(("empty editor", [TOG(f), SNAP, DEPTH]))
        c3.append(("flag 5 refused", graph + [TOG(5)]))
        c3.append(("flag 5 refused on an empty editor", [TOG(5)]))
        c3.append(("flag -1 refused", graph + [TOG(-1)]))
        c3.append(("flag -1 refused with nothing selected", graph + [SALL(1), TOG(-1)]))
        c3.append(("flag -1 refused on an empty editor", [TOG(-1)]))
    elif op == "select":
        graph = [ADD(10, 0.0, 0.0), ADD(11, 1.0, 1.0), ADD(12, 2.0, 2.0)]
        for mode in (0, 1, 2):
            for tid in (1, 3):
                e, u = undo_pair("", graph + [SEL(2, 1)], [SEL(tid, mode)])
                c1.append(("select %d mode %d" % (tid, mode), e))
                c2.append(("undo select %d mode %d" % (tid, mode), u))
        c1.append(("toggle off the active node", graph + [SEL(3, 2), SNAP]))
        c1.append(("toggle off a node that is not active", graph + [SEL(2, 1), SEL(3, 2), SNAP]))
        c1.append(("replace by id 0 deselects all", graph + [SALL(0), SEL(0, 0), SNAP]))
        c2.append(("undo replace by id 0", graph + [SALL(0), SEL(0, 0), UNDO, SNAP, DEPTH]))
        c1.append(("extend keeps the others", graph + [SEL(1, 0), SEL(2, 1), SEL(3, 1), SNAP]))
        c3.append(("unknown id", graph + [SEL(9, 0), SNAP, DEPTH]))
        c3.append(("id 0 with extend", graph + [SEL(0, 1), SNAP, DEPTH]))
        c3.append(("id 0 with toggle", graph + [SEL(0, 2), SNAP, DEPTH]))
        c3.append(("selecting the only selected node again", graph + [SEL(3, 0), SNAP, DEPTH]))
        c3.append(("replace by id 0 with nothing selected", graph + [SALL(1), SEL(0, 0), SNAP, DEPTH]))
        c3.append(("mode 3 refused", graph + [SEL(1, 3)]))
        c3.append(("mode -1 refused", graph + [SEL(1, -1)]))
        c3.append(("no data changes", graph + [LINK(1, 0, 2, 0), TOG(0), SEL(1, 0), SNAP]))
    elif op == "selectall":
        graph = [ADD(10, 0.0, 0.0), ADD(11, 1.0, 1.0), ADD(12, 2.0, 2.0)]
        for a in (0, 1, 2, 3):
            for name, pre in (("none selected", [SALL(1)]), ("one selected", [SEL(2, 0)]), ("all selected", [SALL(0)])):
                e, u = undo_pair("", graph + pre, [SALL(a)])
                c1.append(("action %d with %s" % (a, name), e))
                c2.append(("undo action %d with %s" % (a, name), u))
        c1.append(("toggle twice", graph + [SALL(3), SALL(3), SNAP]))
        c1.append(("invert twice", graph + [SEL(2, 0), SALL(2), SALL(2), SNAP]))
        c3.append(("select all when all are selected", graph + [SALL(0), SALL(0), SNAP, DEPTH]))
        c3.append(("deselect all when none is selected", graph + [SALL(1), SALL(1), SNAP, DEPTH]))
        c3.append(("empty editor", [SALL(0), SALL(3), SNAP, DEPTH]))
        c3.append(("action 4 refused", graph + [SALL(4)]))
        c3.append(("action 4 refused on an empty editor", [SALL(4)]))
        c3.append(("action -1 refused", graph + [SALL(-1)]))
        c3.append(("action -1 refused on an empty editor", [SALL(-1)]))
    else:
        raise SystemExit("unknown op " + op)
    return [(1, c1), (2, c2), (3, c3)]


def build():
    rows = []
    for r in ROWS:
        cases = []
        for group, cs in cases_for(r):
            for label, ops in cs:
                want = run(ops)
                refuse = want is None
                cases.append(dict(label=label, group=group, ops=flat(ops), want=[] if refuse else want, refuse=refuse))
        rows.append(dict(r, cases=cases))
    return rows


# ------------------------------------------------------------------------------------------------ Register text per row
SRC = "dino8-kernel/src/nodeeditor_census20.cpp"
FLAG_WORDS = {0: "mute", 1: "collapse", 2: "preview", 3: "options display", 4: "hidden-socket display"}
OPFUNC = {"add": ["AddNode"], "zone": ["AddZone"], "item_add": ["AddItem"], "item_move": ["MoveItem"], "item_remove": ["RemoveItem"],
          "delete": ["DeleteSelected", "AddLink"], "duplicate": ["DuplicateSelected"], "flag": ["ToggleFlag"], "select": ["Select"], "selectall": ["SelectAll"]}
C1 = {"add": "the node is created with the next unused id, the given position and the row's type code, is the only selected node and the active node, and every other node is deselected and otherwise unchanged",
      "zone": "an input node and an output node of the row's zone kind are created with consecutive ids, the output 300 to the right of the input at the same height, each the partner of the other, both selected and the input active, every other node deselected and otherwise unchanged",
      "item_add": "a new item (serial numbers count up from 1 per node) is placed directly after the active item, or first in an empty list, and becomes the active item; the other items and the other nodes are unchanged",
      "item_move": "the item at the given index swaps places with its neighbour in the given direction, the active item stays the same item, and nothing else changes",
      "item_remove": "the item at the given index is gone, the items after it keep their order, the active item stays the same item or, when the active one was removed, becomes the item now at that index (the last one when it was last), and no other node changes",
      "delete": "every selected node is gone together with every link that touches one, a zone partner left behind loses its partner link, the active node is cleared only when it was removed, ids are not reused, and unselected nodes and the links between them are unchanged",
      "duplicate": "every selected node is copied with the next ids in order, the same values and items, moved by the given offset, the links between two selected nodes are copied between their copies, the sources are deselected, the copies selected, the copy of the active node is active (the last copy when the active node was not copied), a zone partner outside the selection is not carried over",
      "flag": "the %s flag of every selected node flips and nothing else of any node changes",
      "select": "the three modes (replace, extend, toggle) change which nodes are selected as stated, the node becomes active when it ends selected, id 0 with replace deselects everything, and no node value other than selection changes",
      "selectall": "the four actions (select, deselect, invert, toggle) set the selection of every node as stated and change nothing else"}
C2 = {"add": "one undo restores the previous document exactly, id counter included, so the next node gets the id the undone one had; undo on an untouched editor does nothing",
      "item_add": "one undo restores the previous document exactly, serial counter included",
      "item_move": "one undo restores the previous document exactly, active item included",
      "item_remove": "one undo restores the previous document exactly, active item included"}
C3 = {"add": "a type code of zero or less is refused with std::invalid_argument and a valid code of 1 is accepted",
      "zone": "a zone kind outside 1 to 4 is refused with std::invalid_argument and kinds 1 and 4 are accepted",
      "item_add": "a node of another type, an unknown node and a full list (8 items) leave the document unchanged and store no undo step, while a list of 7 accepts one more and a full list accepts one after a removal",
      "item_move": "a move off either end, an index out of range, a node of another type and a step other than -1 or 1 (refused with std::invalid_argument) leave the document unchanged and store no undo step",
      "item_remove": "an index out of range, an empty list, a node of another type and an unknown node leave the document unchanged and store no undo step",
      "delete": "with nothing selected or an empty editor nothing happens and no undo step is stored; the link set-up used by the table refuses a self link, an unknown end and a repeated link and accepts another socket pair",
      "duplicate": "with nothing selected nothing happens and no undo step is stored",
      "flag": "with nothing selected or an empty editor nothing happens and no undo step is stored, and a flag code outside 0 to 4 is refused with std::invalid_argument",
      "select": "an unknown id, id 0 with extend or toggle, re-selecting the only selected node, and replace by id 0 with nothing selected change nothing (no undo step except where the selection really changed), and a mode outside 0 to 2 is refused with std::invalid_argument",
      "selectall": "an action that changes nothing stores no undo step, and an action outside 0 to 3 is refused with std::invalid_argument"}
UNDO_TXT = "one undo restores the previous document exactly (the selection, the flags and the active node included)"
REST = {"add": "the reference application's own default values of the new node (its sockets, size, name and label), where it places the node for a pointer position, and equality of the saved document with its own",
        "zone": "the reference application's own definition of a zone (how the two nodes are paired, their sockets and default item lists, size and placement) and equality with its output",
        "item_add": "the reference application's own definition of the item list of this node type (the default item name and socket type, where the new item goes, the limit on the number of items, and what the node's sockets become)",
        "item_move": "the reference application's own definition of moving an item of this node type (direction conventions, the effect on sockets and links, and the operator's own invocation arguments)",
        "item_remove": "the reference application's own definition of removing an item of this node type (which item is removed when none is named, the effect on sockets and links)",
        "delete": "the reference application's own handling of links across the deleted nodes (reconnecting through, frames, group interfaces), its report text and its own selection rules after the delete",
        "duplicate": "the reference application's own duplicate options (keeping input links, the move that follows, frames and group handling) and the names it gives the copies",
        "flag": "the reference application's own rules for this toggle (the choice between per-node and all-selected behaviour, its effect on dependent results and the UI) and saving and reloading of the state",
        "select": "the reference application's own pick rules (the pick position test, tweak and drag behaviour, modifiers, the active node rules of its own) and the box, circle and lasso variants",
        "selectall": "the reference application's own set of actions, and its own rule for the active node after the action"}


def describe(r):
    op = r["op"]
    name = r["label"]
    if op == "add":
        return ("The node-editor operator '%s', modelled by the own implementation nodeeditor_census20::EditorSession::AddNode with this row's type code %d: %s; %s; a type code of zero or less is refused. "
                "The values the reference application gives such a node are not claimed here." % (name, r["type"], C1[op], C2[op]))
    if op == "zone":
        return ("The node-editor operator '%s', modelled by nodeeditor_census20::EditorSession::AddZone with zone kind %d (node type codes %d and %d): %s; %s; a zone kind outside 1 to 4 is refused. "
                "The reference application's own zone definition is not claimed here." % (name, r["kind"], 100 * r["kind"] + 1, 100 * r["kind"] + 2, C1[op], UNDO_TXT))
    if op.startswith("item"):
        return ("The node-editor operator '%s' on the ordered item list of a node whose type code is %d, modelled by nodeeditor_census20::EditorSession::%s: %s; the operator applies only to a node of that type code, a list holds at most %d items; %s. "
                "The reference application's own item definition is not claimed here." % (name, r["kind"], {"item_add": "AddItem", "item_move": "MoveItem", "item_remove": "RemoveItem"}[op], C1[op], MAX_ITEMS, C2[op]))
    if op == "flag":
        return ("The node-editor operator '%s', modelled by nodeeditor_census20::EditorSession::ToggleFlag with the %s flag: %s; %s; with nothing selected nothing happens. "
                "The reference application's own effect of the state on results is not claimed here." % (name, FLAG_WORDS[r["flag"]], C1[op] % FLAG_WORDS[r["flag"]], UNDO_TXT))
    return ("The node-editor operator '%s', modelled by nodeeditor_census20::EditorSession::%s: %s; %s. The reference application's own definition of the operator is not claimed here."
            % (name, OPFUNC[op][0], C1[op], UNDO_TXT))


def clauses(r):
    op = r["op"]
    c2 = C2.get(op, UNDO_TXT)
    return [{"id": "c1", "text": "effect cases of the table: " + (C1[op] % FLAG_WORDS[r["flag"]] if op == "flag" else C1[op])},
            {"id": "c2", "text": "undo cases of the table: " + c2},
            {"id": "c3", "text": "refusal and no-change cases of the table: " + C3[op]}]


def corpus(r):
    parts = []
    for g, word in ((1, "effect"), (2, "undo"), (3, "refusal and no-change")):
        labels = [c["label"] for c in r["cases"] if c["group"] == g]
        parts.append("%d %s cases (%s)" % (len(labels), word, "; ".join(labels)))
    return ("Cases generated by tools/xo/family_harness/gen_nodeeditor_census20.py in pure Python (a second, functional implementation of the stated model; "
            "each case is a script of operator calls whose results and full document dumps are compared number by number): " + "; ".join(parts))


def cnum(x):
    if float(x) == int(x) and abs(x) < 1e15:
        return "%d.0" % int(x)
    return repr(float(x))


def render(rows):
    L = ["// GENERATED by tools/xo/family_harness/gen_nodeeditor_census20.py - do not edit; regenerate with the script.",
         "// One table per Register row: each case is a script of operator calls (opcode then arguments) and the result of the independent oracle.",
         "#pragma once", "", '#include "../fam_nodeeditorstate_types.h"', "", "namespace fam_nodeeditorstate {", ""]
    for r in rows:
        L.append("inline const std::vector<Case> kRow%04d = {" % int(r["id"][-4:]))
        for c in r["cases"]:
            L.append('    {"%s", %d, %s, {%s}, {%s}},' % (c["label"], c["group"], "true" if c["refuse"] else "false",
                                                           ", ".join(cnum(v) for v in c["ops"]), ", ".join(cnum(v) for v in c["want"])))
        L.append("};")
        L.append("")
    L.append("}  // namespace fam_nodeeditorstate")
    return "\n".join(L) + "\n"


def render_tests(rows):
    L = ["// GENERATED by tools/xo/family_harness/gen_nodeeditor_census20.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases (data/fam_nodeeditorstate_data.h) through fam_nodeeditorstate_support.h.",
         '#include "data/fam_nodeeditorstate_data.h"', '#include "fam_nodeeditorstate_support.h"', '#include "test_registry.h"', ""]
    for r in rows:
        n = "%04d" % int(r["id"][-4:])
        L.append("D8_EXTRA_TEST(FamNodeEditorStateRow%s) {" % n)
        for g in (1, 2, 3):
            L.append("  // clause: %s c%d" % (r["id"], g))
            L.append('  fam_nodeeditorstate::CheckGroup("%s", fam_nodeeditorstate::kRow%s, %d);' % (r["id"], n, g))
        L.append("}")
        L.append("")
    return "\n".join(L)


def main():
    rows = build()
    text = render(rows)
    tests = render_tests(rows)
    summary = [dict(id=r["id"], op=r["op"], label=r["label"], kind=r.get("kind"), type=r.get("type"), flag=r.get("flag"),
                    test="extra::FamNodeEditorStateRow%04d" % int(r["id"][-4:]), src=SRC, funcs=OPFUNC[r["op"]],
                    statement=describe(r), clauses=clauses(r), corpus=corpus(r),
                    tolerance={"class": "EXACT", "threshold": "every number of every result and document dump equals the oracle's (tolerance 0)"},
                    rest=REST[r["op"]], cases={g: sum(1 for c in r["cases"] if c["group"] == g) for g in (1, 2, 3)}) for r in rows]
    js = json.dumps(summary, indent=1) + "\n"
    if "--check" in sys.argv:
        ok = open(OUT_TESTS, encoding="utf-8").read() == tests and open(OUT, encoding="utf-8").read() == text and open(OUT_ROWS, encoding="utf-8").read() == js
        print("up to date" if ok else "DIFFERS")
        sys.exit(0 if ok else 1)
    open(OUT, "w", encoding="utf-8", newline="\n").write(text)
    open(OUT_ROWS, "w", encoding="utf-8", newline="\n").write(js)
    open(OUT_TESTS, "w", encoding="utf-8", newline="\n").write(tests)
    print("rows", len(rows), "cases", sum(len(r["cases"]) for r in rows))


if __name__ == "__main__":
    main()
