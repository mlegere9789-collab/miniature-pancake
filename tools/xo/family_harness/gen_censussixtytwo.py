#!/usr/bin/env python3
"""Oracle generator of the census62 family: Blender-style scene operators with document-state effect (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_censussixtytwo_data.h, dino8-kernel/tests/extra/fam_censussixtytwo_tests.cpp and
tools/xo/family_harness/censussixtytwo_rows.json. `--check` fails when a committed output differs.

Oracle: the spec tables below (operator names, object kinds, default names, which modifier types go with which object kinds are Dino 8's own, typed
here from the Register row texts) and the small Python model PyScene of this file: a scene is a plain dict, every operator is a function that
returns the next dict or a refusal, the undo and redo lists are lists of dict copies, and the save text is built and parsed with regular
expressions. Nothing reads the C++ tables or the C++ model; the expected save text of every step of every scenario is computed here.
"""
import copy
import json
import os
import re
import subprocess
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
BASE_REF = "origin/claude/pdf-audit-i2bvwm"
SPLIT0 = 1230
ROOT_NAME = "Scene Collection"

CREATE = [  # op, kind, base name
    ("object.armature_add", "armature", "Armature"), ("object.camera_add", "camera", "Camera"),
    ("object.curves_empty_hair_add", "curves", "Curves"), ("object.curves_random_add", "curves", "Curves"),
    ("object.empty_add", "empty", "Empty"), ("object.grease_pencil_add", "grease_pencil", "Grease Pencil"),
    ("object.light_add", "light", "Light"), ("object.lightprobe_add", "light_probe", "Light Probe"),
    ("object.metaball_add", "metaball", "Metaball"), ("object.pointcloud_random_add", "point_cloud", "Point Cloud"),
    ("object.speaker_add", "speaker", "Speaker"), ("object.text_add", "text", "Text"), ("object.volume_add", "volume", "Volume"),
    ("object.lattice_add", "lattice", "Lattice"), ("mesh.primitive_cube_add", "mesh", "Mesh"),
    ("curve.primitive_bezier_curve_add", "curve", "Curve"), ("surface.primitive_nurbs_surface_add", "surface", "Surface"),
]
GP = ["grease_pencil"]
MODS = [  # id, label, kinds
    ("bevel", "Bevel", ["mesh", "curve", "surface", "text"]), ("collision", "Collision", ["mesh"]),
    ("corrective_smooth", "Corrective Smooth", ["mesh"]), ("data_transfer", "Data Transfer", ["mesh"]),
    ("dynamic_paint", "Dynamic Paint", ["mesh"]), ("explode", "Explode", ["mesh"]), ("fluid", "Fluid", ["mesh"]),
    ("instance", "Instance", GP), ("gp_color", "Grease Pencil Color", GP), ("gp_dash", "Grease Pencil Dash", GP),
    ("gp_envelope", "Grease Pencil Envelope", GP), ("gp_lattice", "Grease Pencil Lattice", GP), ("length", "Length", GP),
    ("line_art", "Line Art", GP), ("gp_mirror", "Grease Pencil Mirror", GP), ("multiply", "Multiply", GP),
    ("gp_noise", "Grease Pencil Noise", GP), ("gp_offset", "Grease Pencil Offset", GP), ("gp_opacity", "Grease Pencil Opacity", GP),
    ("outline", "Outline", GP), ("simplify", "Simplify", ["mesh", "grease_pencil"]), ("gp_texture", "Grease Pencil Texture", GP),
    ("gp_thickness", "Grease Pencil Thickness", GP), ("gp_time", "Grease Pencil Time", GP), ("gp_tint", "Grease Pencil Tint", GP),
    ("weight_angle", "Weight Modifier Angle", GP), ("weight_proximity", "Weight Modifier Proximity", GP),
    ("laplacian_deform", "Laplacian Deform", ["mesh"]), ("cache", "Cache", ["mesh", "curves"]), ("mesh_deform", "MeshDeform", ["mesh"]),
    ("mesh_to_volume", "Mesh to Volume", ["mesh"]), ("nodes", "Nodes", ["mesh", "curve", "curves", "point_cloud", "volume", "grease_pencil"]),
    ("ocean", "Ocean", ["mesh"]), ("particle_instance", "ParticleInstance", ["mesh"]), ("particle_system", "ParticleSystem", ["mesh"]),
    ("soft_body", "Soft Body", ["mesh", "curve", "lattice"]), ("surface_deform", "SurfaceDeform", ["mesh"]), ("surface", "Surface", ["mesh"]),
    ("volume_displace", "Volume Displace", ["volume"]), ("volume_to_mesh", "Volume to Mesh", ["volume"]),
]
EDIT_KINDS = ["mesh", "curve", "surface", "lattice", "metaball", "text", "armature", "curves", "grease_pencil"]
ALL_KINDS = []
for _o, _k, _b in CREATE:
    if _k not in ALL_KINDS:
        ALL_KINDS.append(_k)
CREATE_OF_KIND = {}
for _o, _k, _b in CREATE:
    CREATE_OF_KIND.setdefault(_k, (_o, _b))
MODS_BY_ID = {m[0]: m for m in MODS}
BASE_OF_OP = {c[0]: c for c in CREATE}

# register rows: (row id suffix, class, parameter)
CREATE_ROWS = [("OBJECT-0006", "object.armature_add"), ("OBJECT-0010", "object.camera_add"), ("OBJECT-0028", "object.curves_empty_hair_add"),
               ("OBJECT-0029", "object.curves_random_add"), ("OBJECT-0043", "object.empty_add"), ("OBJECT-0055", "object.grease_pencil_add"),
               ("OBJECT-0082", "object.light_add"), ("OBJECT-0090", "object.lightprobe_add"), ("OBJECT-0113", "object.metaball_add"),
               ("OBJECT-0153", "object.pointcloud_random_add"), ("OBJECT-0204", "object.speaker_add"), ("OBJECT-0207", "object.text_add"),
               ("OBJECT-0247", "object.volume_add")]
MOD_ROWS = [("MODIFIER-0003", "bevel"), ("MODIFIER-0008", "collision"), ("MODIFIER-0009", "corrective_smooth"), ("MODIFIER-0011", "data_transfer"),
            ("MODIFIER-0014", "dynamic_paint"), ("MODIFIER-0016", "explode"), ("MODIFIER-0017", "fluid"), ("MODIFIER-0019", "instance"),
            ("MODIFIER-0021", "gp_color"), ("MODIFIER-0022", "gp_dash"), ("MODIFIER-0023", "gp_envelope"), ("MODIFIER-0025", "gp_lattice"),
            ("MODIFIER-0026", "length"), ("MODIFIER-0027", "line_art"), ("MODIFIER-0028", "gp_mirror"), ("MODIFIER-0029", "multiply"),
            ("MODIFIER-0030", "gp_noise"), ("MODIFIER-0031", "gp_offset"), ("MODIFIER-0032", "gp_opacity"), ("MODIFIER-0033", "outline"),
            ("MODIFIER-0035", "simplify"), ("MODIFIER-0038", "gp_texture"), ("MODIFIER-0039", "gp_thickness"), ("MODIFIER-0040", "gp_time"),
            ("MODIFIER-0041", "gp_tint"), ("MODIFIER-0042", "weight_angle"), ("MODIFIER-0043", "weight_proximity"), ("MODIFIER-0045", "laplacian_deform"),
            ("MODIFIER-0049", "cache"), ("MODIFIER-0050", "mesh_deform"), ("MODIFIER-0052", "mesh_to_volume"), ("MODIFIER-0055", "nodes"),
            ("MODIFIER-0057", "ocean"), ("MODIFIER-0058", "particle_instance"), ("MODIFIER-0059", "particle_system"), ("MODIFIER-0066", "soft_body"),
            ("MODIFIER-0069", "surface_deform"), ("MODIFIER-0070", "surface"), ("MODIFIER-0077", "volume_displace"), ("MODIFIER-0078", "volume_to_mesh")]
OTHER_ROWS = [("OBJECT-0033", "object.delete"), ("COLLECTI-0001", "collection.create"), ("COLLECTI-0013", "collection.objects_add_active"),
              ("COLLECTI-0014", "collection.objects_remove"), ("COLLECTI-0015", "collection.objects_remove_active"),
              ("COLLECTI-0016", "collection.objects_remove_all")]


def q(s):
    out = ['"']
    for b in s.encode("utf-8"):
        ch = chr(b)
        if ch == "\\":
            out.append("\\\\")
        elif ch == '"':
            out.append('\\"')
        elif ch == "\n":
            out.append("\\n")
        elif ch == "\r":
            out.append("\\r")
        elif b < 0x20 or b >= 0x7F:
            out.append("\\%03o" % b)
        else:
            out.append(ch)
    out.append('"')
    return "".join(out)


# ------------------------------------------------------------------------------------------------------------------ the model
def uniq(base, taken):
    if base not in taken:
        return base
    n = 1
    while "%s.%03d" % (base, n) in taken:
        n += 1
    return "%s.%03d" % (base, n)


def fresh():
    return {"objs": [], "cols": [], "act": "", "acol": ROOT_NAME, "mode": "object"}


def obj_line(o):
    return "%s|%s|%d|%s|%s" % (o["name"], o["kind"], 1 if o["sel"] else 0, ";".join(o["cols"]),
                              ";".join("%s:%s:%d" % (m["type"], m["name"], 1 if m["on"] else 0) for m in o["mods"]))


def save_text(st):
    lines = ["scene 1", "mode " + st["mode"], "active_object " + (st["act"] or "-"), "active_collection " + st["acol"]]
    lines += ["collection " + c for c in st["cols"]]
    lines += ["object " + obj_line(o) for o in st["objs"]]
    return "\n".join(lines) + "\n"


def find(st, name):
    for o in st["objs"]:
        if o["name"] == name:
            return o
    return None


def good_name(n):
    return bool(n) and n == n.strip(" ") and not re.search(r"[\x00-\x1f|;:]", n)


def known_col(st, c):
    return c == ROOT_NAME or c in st["cols"]


def any_sel(st):
    return any(o["sel"] for o in st["objs"])


def apply_op(st, op, args):
    """returns (state or None, message). A refusal returns (None, message)."""
    def refuse(why):
        return None, "%s: %s" % (op, why)
    st = copy.deepcopy(st)
    if op in BASE_OF_OP:
        if args:
            return refuse("expected 0 arguments")
        if st["mode"] != "object":
            return refuse("needs object mode")
        _, kind, base = BASE_OF_OP[op]
        name = uniq(base, [o["name"] for o in st["objs"]])
        for o in st["objs"]:
            o["sel"] = False
        st["objs"].append({"name": name, "kind": kind, "sel": True, "cols": [st["acol"]], "mods": []})
        st["act"] = name
        return st, ""
    if op == "object.delete":
        if args:
            return refuse("expected 0 arguments")
        if st["mode"] != "object":
            return refuse("needs object mode")
        if not any_sel(st):
            return refuse("nothing is selected")
        st["objs"] = [o for o in st["objs"] if not o["sel"]]
        if st["act"] and find(st, st["act"]) is None:
            st["act"] = ""
        return st, ""
    if op == "object.select_all":
        if len(args) != 1:
            return refuse("expected 1 argument")
        if st["mode"] != "object":
            return refuse("needs object mode")
        if args[0] not in ("select", "deselect", "invert", "toggle"):
            return refuse("the action must be select, deselect, invert or toggle")
        anyone = any_sel(st)
        for o in st["objs"]:
            o["sel"] = {"select": True, "deselect": False, "invert": not o["sel"], "toggle": not anyone}[args[0]]
        return st, ""
    if op == "object.select_set":
        if len(args) != 2:
            return refuse("expected 2 arguments")
        if st["mode"] != "object":
            return refuse("needs object mode")
        o = find(st, args[0])
        if o is None:
            return refuse("no object named " + args[0])
        if args[1] not in ("0", "1"):
            return refuse("the state must be 0 or 1")
        o["sel"] = args[1] == "1"
        return st, ""
    if op == "object.active_set":
        if len(args) != 1:
            return refuse("expected 1 argument")
        if st["mode"] != "object":
            return refuse("needs object mode")
        if find(st, args[0]) is None:
            return refuse("no object named " + args[0])
        st["act"] = args[0]
        return st, ""
    if op == "object.mode_set":
        if len(args) != 1:
            return refuse("expected 1 argument")
        if args[0] not in ("object", "edit"):
            return refuse("the mode must be object or edit")
        if args[0] == "edit":
            o = find(st, st["act"])
            if o is None:
                return refuse("no active object")
            if o["kind"] not in EDIT_KINDS:
                return refuse("the active object has no edit mode")
        st["mode"] = args[0]
        return st, ""
    if op == "collection.create":
        if args:
            return refuse("expected 0 arguments")
        name = uniq("Collection", st["cols"] + [ROOT_NAME])
        st["cols"].append(name)
        st["acol"] = name
        return st, ""
    if op == "collection.set_active":
        if len(args) != 1:
            return refuse("expected 1 argument")
        if not known_col(st, args[0]):
            return refuse("no collection named " + args[0])
        st["acol"] = args[0]
        return st, ""
    if op == "collection.objects_add_active":
        if args:
            return refuse("expected 0 arguments")
        act = find(st, st["act"])
        if act is None:
            return refuse("no active object")
        if not any_sel(st):
            return refuse("nothing is selected")
        target = list(act["cols"])
        for o in st["objs"]:
            if o["sel"]:
                o["cols"] += [c for c in target if c not in o["cols"]]
        return st, ""
    if op == "collection.objects_remove":
        if len(args) != 1:
            return refuse("expected 1 argument")
        act = find(st, st["act"])
        if act is None:
            return refuse("no active object")
        if not known_col(st, args[0]):
            return refuse("no collection named " + args[0])
        if args[0] not in act["cols"]:
            return refuse("the active object is not in " + args[0])
        act["cols"].remove(args[0])
        return st, ""
    if op == "collection.objects_remove_active":
        if args:
            return refuse("expected 0 arguments")
        if not any_sel(st):
            return refuse("nothing is selected")
        for o in st["objs"]:
            if o["sel"] and st["acol"] in o["cols"]:
                o["cols"].remove(st["acol"])
        return st, ""
    if op == "collection.objects_remove_all":
        if args:
            return refuse("expected 0 arguments")
        if not any_sel(st):
            return refuse("nothing is selected")
        for o in st["objs"]:
            if o["sel"]:
                o["cols"] = []
        return st, ""
    if op in ("object.modifier_add", "object.modifier_move", "object.modifier_set_enabled", "object.modifier_remove"):
        want = 1 if op in ("object.modifier_add", "object.modifier_remove") else 2
        if len(args) != want:
            return refuse("expected %d argument(s)" % want)
        if st["mode"] != "object":
            return refuse("needs object mode")
        o = find(st, st["act"])
        if o is None:
            return refuse("no active object")
        if op == "object.modifier_add":
            if args[0] not in MODS_BY_ID:
                return refuse("no modifier type " + args[0])
            mid, label, kinds = MODS_BY_ID[args[0]]
            if o["kind"] not in kinds:
                return refuse("%s cannot be added to a %s object" % (label, o["kind"]))
            o["mods"].append({"type": mid, "name": uniq(label, [m["name"] for m in o["mods"]]), "on": True})
            return st, ""
        names = [m["name"] for m in o["mods"]]
        if args[0] not in names:
            return refuse("no modifier named " + args[0])
        i = len(names) - 1 - names[::-1].index(args[0])
        if op == "object.modifier_remove":
            del o["mods"][i]
        elif op == "object.modifier_set_enabled":
            if args[1] not in ("0", "1"):
                return refuse("the state must be 0 or 1")
            o["mods"][i]["on"] = args[1] == "1"
        else:
            if not re.fullmatch(r"[0-9]{1,6}", args[1]):
                return refuse("the index must be a whole number")
            to = int(args[1])
            if to >= len(names):
                return refuse("the index is outside the stack")
            m = o["mods"].pop(i)
            o["mods"].insert(to, m)
        return st, ""
    return refuse("no such operator")


def parse_text(text):
    """-> (state, bad line count)"""
    st = fresh()
    bad = 0
    act_obj, act_col, have_mode = "-", ROOT_NAME, False
    kinds = set(ALL_KINDS)
    for line in text.split("\n"):
        line = line[:-1] if line.endswith("\r") else line
        if line == "" or line[0] == "#":
            continue
        m = re.match(r"([^ ]*)(?: (.*))?$", line, re.S)
        tag, rest = m.group(1), (m.group(2) if m.group(2) is not None else "")
        if tag == "scene":
            bad += 0 if rest == "1" else 1
        elif tag == "mode":
            if rest in ("object", "edit") and not have_mode:
                st["mode"], have_mode = rest, True
            else:
                bad += 1
        elif tag == "active_object":
            act_obj = rest
        elif tag == "active_collection":
            act_col = rest
        elif tag == "collection":
            if good_name(rest) and not known_col(st, rest):
                st["cols"].append(rest)
            else:
                bad += 1
        elif tag == "object":
            f = rest.split("|")
            ok = len(f) == 5 and good_name(f[0]) and find(st, f[0]) is None and f[2] in ("0", "1") and f[1] in kinds
            o = {"name": f[0], "kind": f[1] if len(f) > 1 else "", "sel": len(f) > 2 and f[2] == "1", "cols": [], "mods": []}
            if ok:
                o["cols"] = f[3].split(";") if f[3] else []
                ok = all(known_col(st, c) for c in o["cols"])
            if ok and f[4]:
                for ms in f[4].split(";"):
                    p = ms.split(":")
                    if len(p) != 3 or p[0] not in MODS_BY_ID or not good_name(p[1]) or p[2] not in ("0", "1"):
                        ok = False
                        break
                    o["mods"].append({"type": p[0], "name": p[1], "on": p[2] == "1"})
            if ok:
                st["objs"].append(o)
            else:
                bad += 1
        else:
            bad += 1
    if act_obj != "-":
        if find(st, act_obj) is not None:
            st["act"] = act_obj
        else:
            bad += 1
    if known_col(st, act_col):
        st["acol"] = act_col
    else:
        bad += 1
    return st, bad


class PyScene:
    def __init__(self):
        self.cur, self.undo, self.redo = fresh(), [], []

    def run(self, op, args):
        nxt, msg = apply_op(self.cur, op, args)
        if nxt is None:
            return False, msg
        if nxt != self.cur:
            self.undo.append(self.cur)
            self.redo = []
            self.cur = nxt
        return True, ""

    def do_undo(self):
        if not self.undo:
            return False
        self.redo.append(self.cur)
        self.cur = self.undo.pop()
        return True

    def do_redo(self):
        if not self.redo:
            return False
        self.undo.append(self.cur)
        self.cur = self.redo.pop()
        return True

    def load(self, text):
        self.cur, bad = parse_text(text)
        self.undo, self.redo = [], []
        return bad


# ------------------------------------------------------------------------------------------------------------------ scenarios
def fnv(text):
    """FNV-1a 64 bit of the UTF-8 bytes, as 16 lower-case hexadecimal digits (the published algorithm: offset 14695981039346656037, prime 1099511628211)"""
    h = 14695981039346656037
    for b in text.encode("utf-8"):
        h = ((h ^ b) * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return "%016x" % h


WARN = []
CUR = [""]


class Sim:
    """records the steps of one scenario with the expected values taken from the PyScene model"""
    def __init__(self, name):
        self.name, self.steps, self.m = name, [], PyScene()

    def _rec(self, cmd, op, args, ok, msg, save, bad=0):
        self.steps.append((cmd, op, list(args), ok, msg, fnv(save), len(self.m.undo), len(self.m.redo), bad))

    def run(self, op, args=(), expect=None):
        ok, msg = self.m.run(op, list(args))
        if expect is not None:
            WARN.append((CUR[0], self.name, op, list(args), ok, msg)) if ok != expect else None
        self._rec("R", op, args, ok, msg, save_text(self.m.cur))
        return ok

    def undo(self, expect=None):
        ok = self.m.do_undo()
        if expect is not None:
            WARN.append((CUR[0], self.name, "undo")) if ok != expect else None
        self._rec("U", "", [], ok, "", save_text(self.m.cur))

    def redo(self, expect=None):
        ok = self.m.do_redo()
        if expect is not None:
            WARN.append((CUR[0], self.name, "redo")) if ok != expect else None
        self._rec("Y", "", [], ok, "", save_text(self.m.cur))

    def load(self, text, bad_expect=None):
        bad = self.m.load(text)
        if bad_expect is not None:
            WARN.append((CUR[0], self.name, "load", text[:60], bad, bad_expect)) if bad != bad_expect else None
        self._rec("L", text, [], True, "", save_text(self.m.cur), bad)

    def new(self):
        self.m = PyScene()
        self._rec("N", "", [], True, "", save_text(self.m.cur))

    def query(self, name):
        o = find(self.m.cur, name)
        self.steps.append(("Q", name, [], True, "", obj_line(o) if o else "", 0, 0, 0))

    def evaluated(self, name):
        o = find(self.m.cur, name)
        self.steps.append(("E", name, [], True, "", ",".join(m["name"] for m in o["mods"] if m["on"]) if o else "", 0, 0, 0))

    def text(self):
        return save_text(self.m.cur)


def other_create(op):
    return "object.camera_add" if op != "object.camera_add" else "object.empty_add"


def kind_ops(kind):
    return CREATE_OF_KIND[kind][0]


# ---- create rows
def create_clauses(op):
    _, kind, base = BASE_OF_OP[op]
    oth = other_create(op)
    cl = {}
    # c2: effect on the document
    a = Sim("effect")
    a.new()
    a.run(op, (), True)
    a.run(oth, (), True)
    a.run(op, (), True)
    a.run("object.select_all", ["deselect"], True)
    a.run(op, (), True)
    a.run("collection.create", (), True)
    a.run(op, (), True)
    a.run("collection.set_active", [ROOT_NAME], True)
    a.run(op, (), True)
    a.run("object.select_set", [base, "1"], True)
    a.run("object.active_set", [base], True)
    a.run(op, (), True)
    b = Sim("names")
    b.new()
    for _ in range(3):
        b.run(op, (), True)
    b.run("object.select_all", ["deselect"], True)
    b.run("object.select_set", [base + ".001", "1"], True)
    b.run("object.delete", (), True)
    b.run(op, (), True)
    b.run(op, (), True)
    b.run("object.select_all", ["deselect"], True)
    b.run("object.select_set", [base, "1"], True)
    b.run("object.delete", (), True)
    b.run(op, (), True)
    cl["c2"] = [a, b]
    # c3: refusals leave the document and both lists alone
    c = Sim("refused")
    c.new()
    c.run(op, ["x"], False)
    c.run(op, ["x", "y"], False)
    c.run("object.nosuch_add", (), False)
    c.run(op, (), True)
    c.run(op, ["x"], False)
    c.run("mesh.primitive_cube_add", (), True)
    c.run("object.mode_set", ["edit"], True)
    c.run(op, (), False)
    c.run(oth, (), False)
    c.undo(True)
    c.run(op, (), True)
    c.run("object.mode_set", ["object"], True)
    c.run("mesh.primitive_cube_add", (), True)
    c.run("object.mode_set", ["edit"], True)
    c.run(op, (), False)
    cl["c3"] = [c]
    # c4: undo and redo
    d = Sim("undo")
    d.new()
    d.undo(False)
    d.redo(False)
    d.run(op, (), True)
    d.run(oth, (), True)
    d.run(op, (), True)
    d.undo(True)
    d.undo(True)
    d.undo(True)
    d.undo(False)
    d.redo(True)
    d.redo(True)
    d.undo(True)
    d.run(op, (), True)
    d.redo(False)
    d.redo(False)
    d.undo(True)
    d.undo(True)
    d.undo(False)
    cl["c4"] = [d]
    # c5: save and reload
    dens = []
    e = Sim("reload")
    e.new()
    e.run(op, (), True)
    e.run(oth, (), True)
    e.run("collection.create", (), True)
    e.run(op, (), True)
    text = e.text()
    e.load(text, 0)
    e.run(op, (), True)
    e.undo(True)
    e.undo(False)
    e.redo(True)
    e.undo(True)
    e.load(text, 0)
    e.redo(False)
    f = Sim("gap")
    f.new()
    gap = "scene 1\nmode object\nactive_object -\nactive_collection %s\nobject %s|%s|0|%s|\nobject %s.002|%s|0|%s|\n" % (ROOT_NAME, base, kind, ROOT_NAME, base, kind, ROOT_NAME)
    f.load(gap, 0)
    f.run(op, (), True)
    f.run(op, (), True)
    f.run(op, (), True)
    for upto in (8, 9, 98, 99):
        dn = Sim("dense%d" % upto)
        dn.new()
        txt = "scene 1\nmode object\nactive_object -\nactive_collection %s\nobject %s|%s|0|%s|\n" % (ROOT_NAME, base, kind, ROOT_NAME)
        for i in range(1, upto + 1):
            txt += "object %s.%03d|%s|0|%s|\n" % (base, i, kind, ROOT_NAME)
        dn.load(txt, 0)
        dn.run(op, (), True)
        dn.run(op, (), True)
        dens.append(dn)
    g = Sim("badlines")
    g.new()
    lines = ["# comment", "", "scene 1\r", "object %s|%s|1|%s|\r" % (base, kind, ROOT_NAME), "object %s|%s|0|%s|" % (base, kind, ROOT_NAME),
             "object b|bogus|0|%s|" % ROOT_NAME, "object x|%s|0|Nowhere|" % kind, "object y|%s|2|%s|" % (kind, ROOT_NAME), "object z|%s|0|%s" % (kind, ROOT_NAME),
             "object w|%s|0|%s||" % (kind, ROOT_NAME), "object  lead|%s|0|%s|" % (kind, ROOT_NAME), "object a:b|%s|0|%s|" % (kind, ROOT_NAME),
             "object ok|%s|1|%s|" % (kind, ROOT_NAME), "object -|%s|0|%s|" % (kind, ROOT_NAME), "mode object", "mode edit", "scene 2", "what", "mode sideways", "active_object nobody", "active_object -", "active_collection Nowhere"]
    g.load("\n".join(lines) + "\n", 14)
    g.run("collection.objects_remove", [ROOT_NAME], False)
    g.run("object.select_set", ["-", "1"], True)
    g.run(op, (), True)
    g.undo(True)
    g.load("scene 1\nmode edit\nactive_object -\nactive_collection %s\nobject m|mesh|1|%s|\nactive_object m\n" % (ROOT_NAME, ROOT_NAME), 0)
    g.run(op, (), False)
    g.run("object.mode_set", ["object"], True)
    g.run(op, (), True)
    h = Sim("empty")
    h.new()
    h.run(op, (), True)
    h.load("", 0)
    h.run(op, (), True)
    h.undo(True)
    h.undo(False)
    cl["c5"] = [e, f, g, h] + dens
    return cl


# ---- modifier rows
def mod_clauses(mid):
    _, label, kinds = MODS_BY_ID[mid]
    k0 = kinds[0]
    mk0 = kind_ops(k0)
    others = [m for m in MODS if m[0] != mid and k0 in m[2]]
    oth = others[0]
    cl = {}
    sw = Sim("kinds")
    for k in ALL_KINDS:
        sw.new()
        ob = CREATE_OF_KIND[k][1]
        sw.run(kind_ops(k), (), True)
        sw.run("object.modifier_add", [mid], k in kinds)
        sw.query(ob)
        sw.evaluated(ob)
    cl["c2"] = [sw]
    nm = Sim("names")
    nm.new()
    ob = CREATE_OF_KIND[k0][1]
    nm.run(mk0, (), True)
    nm.run("object.modifier_add", [mid], True)
    nm.query(ob)
    nm.run("object.modifier_add", [mid], True)
    nm.run("object.modifier_add", [oth[0]], True)
    nm.run("object.modifier_add", [mid], True)
    nm.query(ob)
    nm.run("object.modifier_remove", [label + ".001"], True)
    nm.run("object.modifier_add", [mid], True)
    nm.query(ob)
    two = Sim("active only")
    two.new()
    two.run(mk0, (), True)
    two.run(mk0, (), True)
    two.run("object.modifier_add", [mid], True)
    two.run("object.active_set", [ob], True)
    two.run("object.modifier_add", [mid], True)
    two.run("object.select_all", ["deselect"], True)
    two.run("object.modifier_add", [mid], True)
    two.query(ob)
    two.query(ob + ".001")
    cl["c3"] = [nm, two]
    st = Sim("stack")
    st.new()
    st.run(mk0, (), True)
    st.run("object.modifier_add", [mid], True)
    st.run("object.modifier_add", [oth[0]], True)
    st.run("object.modifier_add", [mid], True)
    names = [label, oth[1], label + ".001"]
    st.evaluated(ob)
    st.run("object.modifier_move", [names[2], "0"], True)
    st.query(ob)
    st.run("object.modifier_move", [names[2], "2"], True)
    st.run("object.modifier_move", [names[2], "2"], True)
    st.run("object.modifier_move", [label, "1"], True)
    st.query(ob)
    st.run("object.modifier_set_enabled", [oth[1], "0"], True)
    st.evaluated(ob)
    st.run("object.modifier_set_enabled", [oth[1], "0"], True)
    st.run("object.modifier_set_enabled", [label, "0"], True)
    st.evaluated(ob)
    st.run("object.modifier_set_enabled", [oth[1], "1"], True)
    st.evaluated(ob)
    st.run("object.modifier_remove", [label], True)
    st.evaluated(ob)
    st.query(ob)
    st.run("object.modifier_remove", [label], False)
    st.run("object.modifier_remove", [label + ".001"], True)
    st.run("object.modifier_remove", [oth[1]], True)
    st.query(ob)
    st.run("object.modifier_add", [mid], True)
    st.run("object.modifier_add", [mid], True)
    st.run("object.modifier_move", [label + ".001", "000001"], True)
    st.query(ob)
    st.run("object.modifier_move", [label + ".001", "9"], False)
    st.run("object.modifier_move", [label + ".001", "0000001"], False)
    st.run("object.modifier_move", [label + ".001", "3"], False)
    st.run("object.modifier_move", [label + ".001", "2"], True)
    lg = Sim("long stack")
    lg.new()
    lg.run(mk0, (), True)
    txt = lg.text()
    mods = ";".join("%s:%s:1" % (mid, label if i == 0 else "%s.%03d" % (label, i)) for i in range(12))
    txt = txt.replace("%s|%s|1|%s|" % (ob, k0, ROOT_NAME), "%s|%s|1|%s|%s" % (ob, k0, ROOT_NAME, mods))
    lg.load(txt, 0)
    lg.query(ob)
    lg.run("object.modifier_move", [label, "11"], True)
    lg.query(ob)
    lg.run("object.modifier_move", [label + ".011", "10"], True)
    lg.query(ob)
    lg.run("object.modifier_move", [label + ".010", "011"], True)
    lg.run("object.modifier_move", [label + ".001", "12"], False)
    lg.run("object.modifier_move", [label + ".001", "10"], True)
    lg.query(ob)
    lg.run("object.modifier_set_enabled", [label + ".005", "0"], True)
    lg.evaluated(ob)
    cl["c4"] = [st, lg]
    ud = Sim("undo")
    ud.new()
    ud.run(mk0, (), True)
    ud.undo(True)
    ud.redo(True)
    ud.run("object.modifier_add", [mid], True)
    ud.run("object.modifier_add", [oth[0]], True)
    ud.run("object.modifier_move", [oth[1], "0"], True)
    ud.run("object.modifier_set_enabled", [label, "0"], True)
    ud.run("object.modifier_remove", [oth[1]], True)
    for _ in range(6):
        ud.undo(True)
    ud.undo(False)
    ud.redo(True)
    ud.redo(True)
    ud.redo(True)
    ud.undo(True)
    ud.run("object.modifier_add", [mid], True)
    ud.redo(False)
    ud.run("object.modifier_set_enabled", [label, "1"], True)
    ud.run("object.modifier_move", [label, "0"], True)
    cl["c5"] = [ud]
    rf = Sim("refused")
    rf.new()
    rf.run("object.modifier_add", [mid], False)
    rf.run("object.modifier_move", [label, "0"], False)
    rf.run(mk0, (), True)
    rf.run("object.modifier_add", [], False)
    rf.run("object.modifier_add", [mid, "x"], False)
    rf.run("object.modifier_add", ["nosuch"], False)
    rf.run("object.modifier_add", [mid.upper()], False if mid.upper() != mid else True)
    rf.run("object.modifier_add", [mid], True)
    rf.run("object.modifier_move", [label], False)
    rf.run("object.modifier_move", [label, "0", "1"], False)
    rf.run("object.modifier_move", ["nosuch", "0"], False)
    rf.run("object.modifier_move", [label, "1"], False)
    rf.run("object.modifier_move", [label, "-1"], False)
    rf.run("object.modifier_move", [label, "x"], False)
    rf.run("object.modifier_move", [label, "A"], False)
    rf.run("object.modifier_move", [label, ":"], False)
    rf.run("object.modifier_move", [label, "/"], False)
    rf.run("object.modifier_move", [label, "0x"], False)
    rf.run("object.modifier_move", [label, ""], False)
    rf.run("object.modifier_move", [label, "0000001"], False)
    rf.run("object.modifier_move", [label, "00"], True)
    rf.run("object.modifier_set_enabled", [label, "2"], False)
    rf.run("object.modifier_set_enabled", [label, "yes"], False)
    rf.run("object.modifier_set_enabled", [label], False)
    rf.run("object.modifier_set_enabled", ["nosuch", "1"], False)
    rf.run("object.modifier_remove", [], False)
    rf.run("object.modifier_remove", ["nosuch"], False)
    rf.run("object.modifier_remove", [label, "x"], False)
    rf.run("object.modifier_add", [mid], True)
    rf.run("object.mode_set", ["edit"], k0 in EDIT_KINDS)
    if k0 in EDIT_KINDS:
        rf.run("object.modifier_add", [mid], False)
        rf.run("object.modifier_move", [label, "0"], False)
        rf.run("object.modifier_set_enabled", [label, "0"], False)
        rf.run("object.modifier_remove", [label], False)
        rf.run("object.mode_set", ["object"], True)
    rf.run("object.select_all", ["deselect"], True)
    rf.run("object.modifier_add", [mid], True)
    rf.query(ob)
    le = Sim("edit by load")
    le.new()
    le.run(mk0, (), True)
    le.run("object.modifier_add", [mid], True)
    etext = le.text().replace("mode object\n", "mode edit\n", 1)
    assert etext != le.text()
    le.load(etext, 0)
    le.run("object.modifier_add", [mid], False)
    le.run("object.modifier_add", [oth[0]], False)
    le.run("object.modifier_move", [label, "0"], False)
    le.run("object.modifier_set_enabled", [label, "0"], False)
    le.run("object.modifier_remove", [label], False)
    le.query(ob)
    le.run("object.mode_set", ["object"], True)
    le.run("object.modifier_add", [mid], True)
    le.query(ob)
    cl["c6"] = [rf, le]
    sl = Sim("reload")
    sl.new()
    sl.run(mk0, (), True)
    sl.run("object.modifier_add", [mid], True)
    sl.run("object.modifier_add", [oth[0]], True)
    sl.run("object.modifier_add", [mid], True)
    sl.run("object.modifier_set_enabled", [oth[1], "0"], True)
    text = sl.text()
    sl.load(text, 0)
    sl.evaluated(ob)
    sl.run("object.modifier_add", [mid], True)
    sl.undo(True)
    sl.undo(False)
    bl = Sim("badmods")
    bl.new()
    prefix = "object %s|%s|1|%s|" % (ob, k0, ROOT_NAME)
    bl.load("%s%s:%s:1;%s:%s:0\n" % (prefix, mid, label, oth[0], oth[1]), 0)
    bl.evaluated(ob)
    bl.load("%s%s:%s:1\nobject b|%s|0|%s|%s:%s\nobject c|%s|0|%s|nosuch:%s:1\nobject d|%s|0|%s|%s:%s:2\nobject e|%s|0|%s|%s:%s:1:x\nobject f|%s|0|%s|%s::1\nobject g|%s|0|%s|%s:%s:1;%s:%s:0;\n" % (
        prefix, mid, label, k0, ROOT_NAME, mid, label, k0, ROOT_NAME, label, k0, ROOT_NAME, mid, label, k0, ROOT_NAME, mid, label, k0, ROOT_NAME, mid, k0, ROOT_NAME, mid, label, oth[0], oth[1]), 6)
    bl.query(ob)
    cl["c7"] = [sl, bl]
    return cl


# ---- other rows
def prelude(s):
    s.new()
    s.run("mesh.primitive_cube_add", (), True)
    s.run("object.camera_add", (), True)
    s.run("object.light_add", (), True)


def helper_scenarios():
    out = []
    a = Sim("helpers select")
    a.new()
    a.run("object.select_all", ["select"], False)
    a.run("mesh.primitive_cube_add", (), True)
    a.run("object.camera_add", (), True)
    a.run("object.light_add", (), True)
    a.run("object.select_all", [], False)
    a.run("object.select_all", ["select", "x"], False)
    a.run("object.select_all", ["all"], False)
    a.run("object.select_all", ["Select"], False)
    a.run("object.select_all", ["deselect"], True)
    a.run("object.select_all", ["deselect"], True)
    a.run("object.select_all", ["invert"], True)
    a.run("object.select_all", ["deselect"], True)
    a.run("object.select_all", ["toggle"], True)
    a.run("object.select_all", ["toggle"], True)
    a.run("object.select_set", ["Camera", "1"], True)
    a.run("object.select_all", ["invert"], True)
    a.run("object.select_all", ["toggle"], True)
    a.run("object.select_all", ["select"], True)
    a.run("object.select_all", ["select"], True)
    a.run("object.select_set", [], False)
    a.run("object.select_set", ["Mesh"], False)
    a.run("object.select_set", ["Mesh", "1", "x"], False)
    a.run("object.select_set", ["Nobody", "1"], False)
    a.run("object.select_set", ["Mesh", "2"], False)
    a.run("object.select_set", ["Mesh", ""], False)
    a.run("object.select_set", ["Mesh", "0"], True)
    a.run("object.select_set", ["Mesh", "0"], True)
    a.run("object.select_set", ["mesh", "1"], False)
    a.run("object.active_set", [], False)
    a.run("object.active_set", ["Mesh", "x"], False)
    a.run("object.active_set", ["Nobody"], False)
    a.run("object.active_set", ["Mesh"], True)
    a.run("object.active_set", ["Mesh"], True)
    a.run("object.active_set", ["Camera"], True)
    out.append(a)
    b = Sim("helpers mode")
    b.new()
    b.run("object.mode_set", ["edit"], False)
    b.run("object.mode_set", ["object"], True)
    b.run("object.camera_add", (), True)
    b.run("object.mode_set", ["edit"], False)
    b.run("object.mode_set", [], False)
    b.run("object.mode_set", ["object", "edit"], False)
    b.run("object.mode_set", ["pose"], False)
    b.run("object.mode_set", ["Edit"], False)
    b.run("object.mesh_nosuch", (), False)
    b.run("mesh.primitive_cube_add", (), True)
    b.run("object.mode_set", ["edit"], True)
    b.run("object.mode_set", ["edit"], True)
    b.run("object.select_all", ["deselect"], False)
    b.run("object.select_set", ["Mesh", "0"], False)
    b.run("object.active_set", ["Camera"], False)
    b.run("object.delete", (), False)
    b.run("object.mode_set", ["object"], True)
    b.run("object.active_set", ["Camera"], True)
    b.run("object.mode_set", ["edit"], False)
    for kind in ALL_KINDS:
        b.run(kind_ops(kind), (), True)
        b.run("object.mode_set", ["edit"], kind in EDIT_KINDS)
        b.run("object.mode_set", ["object"], True)
    out.append(b)
    return out


def delete_clauses():
    cl = {}
    a = Sim("effect")
    prelude(a)
    a.run("object.select_all", ["deselect"], True)
    a.run("object.select_set", ["Mesh", "1"], True)
    a.run("object.select_set", ["Camera", "1"], True)
    a.run("object.active_set", ["Camera"], True)
    a.run("object.delete", (), True)
    a.run("object.empty_add", (), True)
    a.run("object.select_all", ["select"], True)
    a.run("object.active_set", ["Light"], True)
    a.run("object.select_set", ["Light", "0"], True)
    a.run("object.delete", (), True)
    b = Sim("keeps active")
    prelude(b)
    b.run("object.select_all", ["deselect"], True)
    b.run("object.select_set", ["Mesh", "1"], True)
    b.run("object.delete", (), True)
    b.run("object.camera_add", (), True)
    b.run("object.select_all", ["select"], True)
    b.run("object.delete", (), True)
    b.run("object.empty_add", (), True)
    c = Sim("collections")
    c.new()
    c.run("mesh.primitive_cube_add", (), True)
    c.run("collection.create", (), True)
    c.run("object.camera_add", (), True)
    c.run("object.delete", (), True)
    c.run("object.light_add", (), True)
    c.run("collection.set_active", [ROOT_NAME], True)
    c.run("object.light_add", (), True)
    c.run("object.delete", (), True)
    cl["c2"] = [a, b, c]
    d = Sim("refused")
    d.new()
    d.run("object.delete", (), False)
    prelude(d)
    d.run("object.select_all", ["deselect"], True)
    d.run("object.delete", (), False)
    d.run("object.delete", ["x"], False)
    d.run("object.select_set", ["Mesh", "1"], True)
    d.run("object.delete", ["x"], False)
    d.run("object.active_set", ["Mesh"], True)
    d.run("object.mode_set", ["edit"], True)
    d.run("object.delete", (), False)
    d.run("object.mode_set", ["object"], True)
    d.run("object.delete", (), True)
    cl["c3"] = [d] + helper_scenarios()
    e = Sim("undo")
    prelude(e)
    e.run("object.select_all", ["select"], True)
    e.run("object.active_set", ["Camera"], True)
    e.run("object.delete", (), True)
    e.undo(True)
    e.redo(True)
    e.undo(True)
    e.run("object.select_all", ["deselect"], True)
    e.run("object.select_set", ["Light", "1"], True)
    e.run("object.delete", (), True)
    e.undo(True)
    e.undo(True)
    e.redo(False)
    e.undo(True)
    e.undo(True)
    e.undo(True)
    e.undo(True)
    e.undo(False)
    cl["c4"] = [e]
    f = Sim("reload")
    prelude(f)
    f.run("object.select_set", ["Mesh", "1"], True)
    f.run("object.delete", (), True)
    t = f.text()
    f.load(t, 0)
    f.run("object.delete", (), True)
    f.run("object.select_all", ["select"], True)
    f.run("object.delete", (), True)
    f.undo(True)
    f.undo(False)
    cl["c5"] = [f]
    return cl


def collcreate_clauses():
    cl = {}
    a = Sim("effect")
    a.new()
    for _ in range(3):
        a.run("collection.create", (), True)
    a.run("object.empty_add", (), True)
    a.run("collection.set_active", [ROOT_NAME], True)
    a.run("collection.create", (), True)
    a.run("object.empty_add", (), True)
    a.run("collection.set_active", ["Collection.001"], True)
    a.run("object.empty_add", (), True)
    a.run("collection.create", (), True)
    b = Sim("names")
    b.new()
    b.run("collection.create", (), True)
    b.run("collection.create", (), True)
    b.load("scene 1\nmode object\nactive_object -\nactive_collection Scene Collection\ncollection Collection\ncollection Collection.002\n", 0)
    b.run("collection.create", (), True)
    b.run("collection.create", (), True)
    b.load("scene 1\nmode object\nactive_object -\nactive_collection Scene Collection\ncollection Collection.001\n", 0)
    b.run("collection.create", (), True)
    b.run("collection.create", (), True)
    cl["c2"] = [a, b]
    c = Sim("refused")
    c.new()
    c.run("collection.create", ["x"], False)
    c.run("collection.create", (), True)
    c.run("collection.create", ["x", "y"], False)
    c.run("collection.set_active", ["Nowhere"], False)
    c.run("collection.set_active", [], False)
    c.run("collection.set_active", ["Collection", "x"], False)
    c.run("collection.set_active", ["collection"], False)
    c.run("collection.set_active", [ROOT_NAME], True)
    c.run("collection.set_active", [ROOT_NAME], True)
    c.run("mesh.primitive_cube_add", (), True)
    c.run("object.mode_set", ["edit"], True)
    c.run("collection.create", (), True)
    c.run("collection.set_active", ["Collection"], True)
    cl["c3"] = [c]
    d = Sim("undo")
    d.new()
    d.undo(False)
    d.run("collection.create", (), True)
    d.run("collection.create", (), True)
    d.undo(True)
    d.undo(True)
    d.undo(False)
    d.redo(True)
    d.redo(True)
    d.redo(False)
    d.undo(True)
    d.run("collection.create", (), True)
    d.redo(False)
    d.run("collection.set_active", ["Collection"], True)
    d.undo(True)
    cl["c4"] = [d]
    e = Sim("reload")
    e.new()
    e.run("collection.create", (), True)
    e.run("object.empty_add", (), True)
    e.run("collection.create", (), True)
    t = e.text()
    e.load(t, 0)
    e.run("collection.create", (), True)
    e.load("scene 1\ncollection Scene Collection\ncollection A\ncollection A\ncollection \ncollection a|b\ncollection x;y\ncollection  p\ncollection q \ncollection r:s\nactive_collection A\n", 8)
    e.load("scene 1\ncollection B\nactive_collection C\n", 1)
    e.run("collection.create", (), True)
    cl["c5"] = [e]
    return cl


def coll_setup(s):
    s.new()
    s.run("mesh.primitive_cube_add", (), True)
    s.run("collection.create", (), True)
    s.run("object.camera_add", (), True)
    s.run("collection.create", (), True)
    s.run("object.light_add", (), True)
    s.run("object.empty_add", (), True)


def addactive_clauses():
    cl = {}
    a = Sim("effect")
    coll_setup(a)
    a.run("object.select_all", ["deselect"], True)
    a.run("object.select_set", ["Mesh", "1"], True)
    a.run("object.active_set", ["Camera"], True)
    a.run("collection.objects_add_active", (), True)
    a.run("object.select_set", ["Light", "1"], True)
    a.run("object.select_set", ["Empty", "1"], True)
    a.run("object.active_set", ["Mesh"], True)
    a.run("collection.objects_add_active", (), True)
    a.run("object.select_all", ["select"], True)
    a.run("object.active_set", ["Empty"], True)
    a.run("collection.objects_add_active", (), True)
    a.run("object.active_set", ["Mesh"], True)
    a.run("collection.objects_add_active", (), True)
    b = Sim("repeat")
    coll_setup(b)
    b.run("object.select_all", ["deselect"], True)
    b.run("object.select_set", ["Mesh", "1"], True)
    b.run("object.active_set", ["Light"], True)
    b.run("collection.objects_add_active", (), True)
    b.run("collection.objects_add_active", (), True)
    b.run("object.select_all", ["deselect"], True)
    b.run("object.select_set", ["Light", "1"], True)
    b.run("collection.objects_add_active", (), True)
    cl["c2"] = [a, b]
    c = Sim("refused")
    c.new()
    c.run("collection.objects_add_active", (), False)
    coll_setup(c)
    c.run("collection.objects_add_active", ["x"], False)
    c.run("object.select_all", ["deselect"], True)
    c.run("collection.objects_add_active", (), False)
    c.run("object.delete", (), False)
    c.run("object.select_set", ["Mesh", "1"], True)
    c.run("object.delete", (), True)
    c.run("collection.objects_add_active", (), False)
    c.run("object.select_set", ["Camera", "1"], True)
    c.run("collection.objects_add_active", (), True)
    cl["c3"] = [c]
    d = Sim("undo")
    coll_setup(d)
    d.run("object.select_all", ["select"], True)
    d.run("object.active_set", ["Camera"], True)
    d.run("collection.objects_add_active", (), True)
    d.undo(True)
    d.redo(True)
    d.redo(False)
    d.undo(True)
    d.undo(True)
    d.run("collection.objects_add_active", (), True)
    d.redo(False)
    cl["c4"] = [d]
    e = Sim("reload")
    coll_setup(e)
    e.run("object.select_all", ["select"], True)
    e.run("object.active_set", ["Camera"], True)
    e.run("collection.objects_add_active", (), True)
    t = e.text()
    e.load(t, 0)
    e.run("object.active_set", ["Mesh"], True)
    e.run("collection.objects_add_active", (), True)
    e.undo(True)
    e.undo(True)
    e.undo(False)
    cl["c5"] = [e]
    return cl


def remove_clauses():
    cl = {}
    a = Sim("effect")
    coll_setup(a)
    a.run("object.select_all", ["select"], True)
    a.run("object.active_set", ["Camera"], True)
    a.run("collection.objects_add_active", (), True)
    a.run("object.active_set", ["Mesh"], True)
    a.run("collection.objects_remove", ["Collection"], True)
    a.run("collection.objects_remove", [ROOT_NAME], True)
    a.run("object.active_set", ["Light"], True)
    a.run("collection.objects_remove", ["Collection.001"], True)
    a.run("object.active_set", ["Empty"], True)
    a.run("collection.objects_remove", [ROOT_NAME], False)
    a.run("collection.objects_remove", ["Collection.001"], True)
    a.run("collection.objects_remove", ["Collection.001"], False)
    cl["c2"] = [a]
    c = Sim("refused")
    c.new()
    c.run("collection.objects_remove", [ROOT_NAME], False)
    coll_setup(c)
    c.run("collection.objects_remove", [], False)
    c.run("collection.objects_remove", [ROOT_NAME, "x"], False)
    c.run("collection.objects_remove", ["Nowhere"], False)
    c.run("collection.objects_remove", ["Collection"], False)
    c.run("collection.objects_remove", [ROOT_NAME], False)
    c.run("collection.objects_remove", ["Collection.001"], True)
    c.run("object.delete", (), True)
    c.run("collection.objects_remove", ["Collection.001"], False)
    c.run("object.mode_set", ["edit"], False)
    cl["c3"] = [c]
    d = Sim("undo")
    coll_setup(d)
    d.run("collection.objects_remove", ["Collection.001"], True)
    d.undo(True)
    d.redo(True)
    d.undo(True)
    d.undo(True)
    d.redo(True)
    d.redo(False)
    d.run("collection.objects_remove", ["Collection.001"], False)
    cl["c4"] = [d]
    e = Sim("reload")
    coll_setup(e)
    e.run("object.select_all", ["select"], True)
    e.run("collection.objects_add_active", (), True)
    e.run("collection.objects_remove", ["Collection.001"], True)
    t = e.text()
    e.load(t, 0)
    e.run("collection.objects_remove", ["Collection.001"], False)
    e.undo(False)
    cl["c5"] = [e]
    return cl


def removeactive_clauses():
    cl = {}
    a = Sim("effect")
    coll_setup(a)
    a.run("object.select_all", ["select"], True)
    a.run("collection.objects_remove_active", (), True)
    a.run("collection.objects_remove_active", (), True)
    a.run("collection.set_active", ["Collection"], True)
    a.run("object.select_all", ["deselect"], True)
    a.run("object.select_set", ["Mesh", "1"], True)
    a.run("object.select_set", ["Camera", "1"], True)
    a.run("collection.objects_remove_active", (), True)
    a.run("collection.set_active", ["Collection.001"], True)
    a.run("object.select_all", ["select"], True)
    a.run("collection.objects_remove_active", (), True)
    b = Sim("shared")
    coll_setup(b)
    b.run("object.select_all", ["select"], True)
    b.run("object.active_set", ["Light"], True)
    b.run("collection.objects_add_active", (), True)
    b.run("object.select_all", ["deselect"], True)
    b.run("object.select_set", ["Empty", "1"], True)
    b.run("object.select_set", ["Camera", "1"], True)
    b.run("collection.objects_remove_active", (), True)
    b.run("collection.set_active", ["Collection"], True)
    b.run("collection.objects_remove_active", (), True)
    cl["c2"] = [a, b]
    c = Sim("refused")
    c.new()
    c.run("collection.objects_remove_active", (), False)
    coll_setup(c)
    c.run("object.select_all", ["deselect"], True)
    c.run("collection.objects_remove_active", (), False)
    c.run("object.select_set", ["Mesh", "1"], True)
    c.run("collection.objects_remove_active", ["x"], False)
    c.run("collection.objects_remove_active", (), True)
    c.run("collection.objects_remove_active", (), True)
    cl["c3"] = [c]
    d = Sim("undo")
    coll_setup(d)
    d.run("object.select_all", ["select"], True)
    d.run("collection.objects_remove_active", (), True)
    d.undo(True)
    d.redo(True)
    d.redo(False)
    d.undo(True)
    d.undo(True)
    d.run("collection.objects_remove_active", (), True)
    d.redo(False)
    cl["c4"] = [d]
    e = Sim("reload")
    coll_setup(e)
    e.run("object.select_all", ["select"], True)
    e.run("collection.objects_remove_active", (), True)
    t = e.text()
    e.load(t, 0)
    e.run("collection.objects_remove_active", (), True)
    e.undo(True)
    e.undo(True)
    cl["c5"] = [e]
    return cl


def removeall_clauses():
    cl = {}
    a = Sim("effect")
    coll_setup(a)
    a.run("object.select_all", ["deselect"], True)
    a.run("object.select_set", ["Camera", "1"], True)
    a.run("collection.objects_remove_all", (), True)
    a.run("collection.objects_remove_all", (), True)
    a.run("object.select_set", ["Mesh", "1"], True)
    a.run("object.select_set", ["Empty", "1"], True)
    a.run("collection.objects_remove_all", (), True)
    a.run("object.select_all", ["invert"], True)
    a.run("collection.objects_remove_all", (), True)
    a.run("object.light_add", (), True)
    b = Sim("shared")
    coll_setup(b)
    b.run("object.select_all", ["select"], True)
    b.run("object.active_set", ["Camera"], True)
    b.run("collection.objects_add_active", (), True)
    b.run("object.select_all", ["deselect"], True)
    b.run("object.select_set", ["Light", "1"], True)
    b.run("collection.objects_remove_all", (), True)
    b.run("object.active_set", ["Light"], True)
    b.run("collection.objects_add_active", (), True)
    cl["c2"] = [a, b]
    c = Sim("refused")
    c.new()
    c.run("collection.objects_remove_all", (), False)
    coll_setup(c)
    c.run("object.select_all", ["deselect"], True)
    c.run("collection.objects_remove_all", (), False)
    c.run("object.select_set", ["Mesh", "1"], True)
    c.run("collection.objects_remove_all", ["x"], False)
    c.run("collection.objects_remove_all", (), True)
    cl["c3"] = [c]
    d = Sim("undo")
    coll_setup(d)
    d.run("object.select_all", ["select"], True)
    d.run("collection.objects_remove_all", (), True)
    d.undo(True)
    d.redo(True)
    d.redo(False)
    d.undo(True)
    d.undo(True)
    d.run("collection.objects_remove_all", (), True)
    d.redo(False)
    cl["c4"] = [d]
    e = Sim("reload")
    coll_setup(e)
    e.run("object.select_all", ["select"], True)
    e.run("collection.objects_remove_all", (), True)
    t = e.text()
    e.load(t, 0)
    e.run("object.select_all", ["select"], True)
    e.run("collection.objects_remove_all", (), True)
    e.undo(True)
    e.undo(True)
    cl["c5"] = [e]
    return cl


# ------------------------------------------------------------------------------------------------------------------ rows
def load_register():
    out = {}
    for dom in ("object", "modifiers", "collection"):
        text = subprocess.run(["git", "-C", ROOT, "show", BASE_REF + ":parity/register/blender/%s.jsonl" % dom], stdout=subprocess.PIPE, universal_newlines=True, check=True).stdout
        for ln in text.split("\n"):
            if ln.strip():
                r = json.loads(ln)
                out[r["id"]] = r
    return out


def camel(s):
    return "".join(w.capitalize() for w in re.split(r"[._]", s))


CL_TEXT_CREATE = {
    "c1": "the operator is in the operator table with the object kind and the first name it gives; the table of all creating operators, the modifier types and the edit-mode kinds are the declared ones",
    "c2": "one run appends one object of the kind with the first free name (name, name.001, name.002 ...) as the only selected object and the active object, in the active collection; every other object is left unselected and otherwise unchanged; a freed name is used again",
    "c3": "a run with an argument, in edit mode or under an unknown operator name is refused with a message that names the operator, and the document, undo list and redo list stay as they were",
    "c4": "each run is one undo step; undo restores the document exactly (selection, active object and names), redo applies it again, both report false at the ends, and a new run after an undo empties the redo list",
    "c5": "the saved text reloads to the same document with empty lists; loading counts the lines it cannot apply (unknown kind or collection, bad flag, duplicate name, wrong field count, bad mode or active name) and keeps the rest; a loaded gap in the numbering is filled first",
}
CL_TEXT_MOD = {
    "c1": "the modifier type is in the modifier table with its label and the exact set of object kinds that accept it; the table of creating operators and the edit-mode kinds are the declared ones",
    "c2": "on each of the sixteen object kinds the modifier is accepted exactly when the kind is in the type's set, and is then the only entry of the stack; otherwise the run is refused with a message naming the modifier and the kind and the object stays as it was",
    "c3": "a run appends the modifier to the stack of the active object only, named by its label or label.001, label.002 ... (first free name in that stack), enabled, and all other objects stay as they were",
    "c4": "moving a modifier to an index, disabling and enabling it by name, and removing it by name change the stack as stated, the evaluated stack lists the enabled modifiers in stack order, and the object itself is otherwise unchanged",
    "c5": "each accepted run is one undo step; undo and redo walk the stack back and forth exactly, both report false at the ends, a run that changes nothing adds no step, and a new run after an undo empties the redo list",
    "c6": "wrong argument counts, an unknown type or name, an index that is not a whole number or is outside the stack, a state other than 0 or 1, no active object and edit mode are refused with a message naming the operator, leaving the document and both lists as they were",
    "c7": "the saved text reloads to the same stack with empty lists, and loading counts the lines it cannot apply (unknown type, bad flag, wrong field count, empty name) while keeping the rest",
}
CL_TEXT_OTHER = {
    "c2": "the operator changes the document exactly as stated, for the selections, active object and collections of the scenarios, and leaves every other object, flag and collection as it was",
    "c3": "an argument, a missing precondition (nothing selected, no active object, unknown collection, edit mode) is refused with a message naming the operator, and the document, undo list and redo list stay as they were",
    "c4": "each effective run is one undo step; undo and redo restore the document exactly, both report false at the ends, a run that changes nothing adds no step, and a new run after an undo empties the redo list",
    "c5": "the saved text reloads to the same document with empty lists, loading counts the lines it cannot apply, and the operator works on the reloaded document",
}


def build_rows(reg):
    rows = []
    idx = 0
    for suffix, op in CREATE_ROWS:
        rid = "D8-BLENDER-" + suffix
        _, kind, base = BASE_OF_OP[op]
        CUR[0] = rid
        cl = create_clauses(op)
        clt = dict(CL_TEXT_CREATE)
        rows.append({"id": rid, "op": op, "cls": "create", "clauses": cl, "clause_text": clt, "test": "FamCensusSixtyTwo" + camel(op),
                     "statement": "Dino 8's scene document adds one object of kind %s with the operator %s: it takes no argument, is refused with a message naming the operator while the scene is in edit mode, appends the object named %s (then %s.001, %s.002 and so on, the first name not in use) to the active collection as the only selected object and the active object, leaves every other object unselected, is one undo step with redo, and survives save and reload." % (kind, op, base, base, base),
                     "rest": "the values the reference application gives the new object (its default name, placement, data block and options), its operator panel and redo options, viewport behaviour and the reference application's own file format",
                     "corpus": "fam_censussixtytwo_tests.cpp: %s run on fresh scenes, scenes with other objects, collections and a deleted name, refused in edit mode and with arguments, undone, redone, saved and reloaded" % op,
                     "table": ("create", op)})
    for suffix, mid in MOD_ROWS:
        rid = "D8-BLENDER-" + suffix
        _, label, kinds = MODS_BY_ID[mid]
        CUR[0] = rid
        cl = mod_clauses(mid)
        rows.append({"id": rid, "op": "object.modifier_add " + mid, "cls": "modifier", "clauses": cl, "clause_text": dict(CL_TEXT_MOD), "test": "FamCensusSixtyTwoModifier" + camel(mid),
                     "statement": "Dino 8's scene document adds the %s modifier (type %s) to the active object when the object is of kind %s: it is appended to the stack named %s (then %s.001, %s.002 and so on), can be moved to an index, disabled and enabled, and removed by name (the evaluated stack leaves out disabled ones), is refused on every other object kind or without an active object or in edit mode (also in edit mode reached by loading a saved text) with a message naming the operator (the wrong-kind message also names the modifier), is one undo step with redo, and survives save and reload." % (label, mid, ", ".join(kinds), label, label, label),
                     "rest": "what the modifier does to the geometry or data (its parameters and results), the reference application's own list of object kinds that accept it, its default names and panel, and its own file format",
                     "corpus": "fam_censussixtytwo_tests.cpp: %s added to objects of every kind, repeated, moved, disabled, removed, refused, undone and redone, saved and reloaded" % mid,
                     "table": ("modifier", mid)})
    builders = {"object.delete": delete_clauses, "collection.create": collcreate_clauses, "collection.objects_add_active": addactive_clauses,
                "collection.objects_remove": remove_clauses, "collection.objects_remove_active": removeactive_clauses, "collection.objects_remove_all": removeall_clauses}
    stat = {
        "object.delete": ("Dino 8's scene document deletes the selected objects with object.delete: it is refused with a message naming the operator when nothing is selected, in edit mode or with an argument; it removes exactly the selected objects, clears the active object when that one is removed (and keeps it otherwise), frees the names for reuse, is one undo step that brings back the objects with their selection and active state, and survives save and reload.",
                          "what happens to the data the objects used, their children, constraints and references, the reference application's confirmation and options, and its own file format"),
        "collection.create": ("Dino 8's scene document creates a collection with collection.create: it takes no argument, appends a collection named Collection (then Collection.001, Collection.002 and so on, the first name not in use) and makes it the active collection, so that objects made afterwards are linked into it; it is one undo step with redo, and survives save and reload.",
                              "where the reference application puts the new collection in its hierarchy, its colour tags and flags, the options of its operator, and its own file format"),
        "collection.objects_add_active": ("Dino 8's scene document links every selected object into all collections of the active object with collection.objects_add_active: it is refused when there is no active object or nothing is selected, keeps the collections an object already has, makes no undo step when nothing changes, and otherwise is one undo step with redo and survives save and reload.",
                                          "the reference application's own definition of the active object's collection set, its handling of the scene collection and linked data, and its own file format"),
        "collection.objects_remove": ("Dino 8's scene document unlinks the active object from a named collection with collection.objects_remove: it is refused without an active object, for an unknown collection name or when the object is not in that collection, leaves the object's other collections and every other object alone, is one undo step with redo, and survives save and reload.",
                                      "the reference application's chooser for the collection, its handling of the last collection of an object and of linked data, and its own file format"),
        "collection.objects_remove_active": ("Dino 8's scene document unlinks every selected object from the active collection with collection.objects_remove_active: it is refused when nothing is selected, leaves the objects' other collections and unselected objects alone, makes no undo step when no selected object was in it, and otherwise is one undo step with redo and survives save and reload.",
                                             "the reference application's treatment of child collections and instances, and its own file format"),
        "collection.objects_remove_all": ("Dino 8's scene document unlinks every selected object from all its collections with collection.objects_remove_all: it is refused when nothing is selected, leaves unselected objects alone, keeps the objects themselves in the document (with no collection), makes no undo step when the selected objects already have none, and otherwise is one undo step with redo and survives save and reload.",
                                          "the reference application's treatment of objects that belong to no collection (orphan data and deletion), and its own file format"),
    }
    for suffix, op in OTHER_ROWS:
        rid = "D8-BLENDER-" + suffix
        CUR[0] = rid
        cl = builders[op]()
        rows.append({"id": rid, "op": op, "cls": "other", "clauses": cl, "clause_text": dict(CL_TEXT_OTHER), "test": "FamCensusSixtyTwo" + camel(op),
                     "statement": stat[op][0], "rest": stat[op][1],
                     "corpus": "fam_censussixtytwo_tests.cpp: %s run on scenes with several objects, collections and selections, refused, undone, redone, saved and reloaded" % op,
                     "table": ("other", op)})
    for i, r in enumerate(rows):
        r["split"] = "D8-BLENDER-SPLITB-%04d" % (SPLIT0 + i)
        assert r["id"] in reg, r["id"]
    return rows


# ------------------------------------------------------------------------------------------------------------------ emit
def cs(b):
    return "true" if b else "false"


FS = "\037"
GS = "\036"


def emit(reg):
    rows = build_rows(reg)
    D = ["// GENERATED by tools/xo/family_harness/gen_censussixtytwo.py - do not edit; regenerate with the script.",
         "// Case tables of the census62 family. Every expected value comes from the Python model named in the generator.",
         "// k_steps holds one text per step: row, clause, scenario, cmd, op, arguments (joined by the control character 036), ok, message, saved-text hash or",
         "// query answer, undo depth, redo depth, bad lines; the fields are joined by the control character 037.",
         "#pragma once", "", "#include <cstddef>", "", '#include "../fam_censussixtytwo_types.h"', "", "namespace fam_censussixtytwo {", ""]
    D.append("inline const std::vector<DeclaredCreate> k_create = {")
    for o, k, b in CREATE:
        D.append("    {%s, %s, %s}," % (q(o), q(k), q(b)))
    D.append("};")
    D.append("inline const std::vector<DeclaredMod> k_mods = {")
    for m, l, ks in MODS:
        D.append("    {%s, %s, %s}," % (q(m), q(l), q(",".join(ks))))
    D.append("};")
    D.append("inline const char* const k_edit_kinds = %s;" % q(",".join(EDIT_KINDS)))
    D.append("")
    D.append("inline const char* const k_rows[] = {")
    for r in rows:
        D.append("    %s," % q(FS.join([r["id"], r["table"][0], r["table"][1]])))
    D.append("};")
    D.append("")
    D.append("inline const char* const k_steps[] = {")
    for r in rows:
        for cid in sorted(r["clauses"]):
            for sc in r["clauses"][cid]:
                for cmd, op, args, ok, msg, save, ud, rd, bad in sc.steps:
                    D.append("    %s," % q(FS.join([r["id"], cid, sc.name, cmd, op, GS.join(args), "1" if ok else "0", msg, save, str(ud), str(rd), str(bad)])))
    D.append("};")
    D.append("")
    D.append("}  // namespace fam_censussixtytwo")
    T = ["// GENERATED by tools/xo/family_harness/gen_censussixtytwo.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's scenarios from data/fam_censussixtytwo_data.h through fam_censussixtytwo_support.h.",
         '#include "data/fam_censussixtytwo_data.h"', '#include "fam_censussixtytwo_support.h"', '#include "test_registry.h"', ""]
    ns = "fam_censussixtytwo::"
    for r in rows:
        T.append("D8_EXTRA_TEST(%s) {" % r["test"])
        T.append("  // clause: %s c1" % r["id"])
        T.append('  %sCheckDeclared("%s");' % (ns, r["id"]))
        for cid in sorted(r["clauses"]):
            T.append("  // clause: %s %s" % (r["id"], cid))
            T.append('  %sCheckClause("%s", "%s");' % (ns, r["id"], cid))
        T.append("}")
        T.append("")
    return "\n".join(D), "\n".join(T), rows


TOL_HEAD = "the saved document text, the messages and the undo and redo depths compared exactly after every step of every scenario; "
TOL_OF = {
    "create": "both sides of these boundaries are exercised: object mode against edit mode, no argument against one argument, the first free name against a name already in use and a name freed again by a delete or an undo",
    "modifier": "both sides of every boundary (kind in or out of the set, index at the end of the stack and one past it, first free name) are exercised",
    "object.delete": "both sides of these boundaries are exercised: nothing selected against something selected, object mode against edit mode, no argument against one argument, the active object among the deleted ones against not among them",
    "collection.create": "both sides of these boundaries are exercised: no argument against one argument, the first free collection name against a name already in use",
    "collection.objects_add_active": "both sides of these boundaries are exercised: no active object against one, nothing selected against something selected, a target collection the object already has against one it lacks (no undo step against one step)",
    "collection.objects_remove": "both sides of these boundaries are exercised: no active object against one, a known collection against an unknown name, a collection the active object is in against one it is not in",
    "collection.objects_remove_active": "both sides of these boundaries are exercised: nothing selected against something selected, a selected object in the active collection against none in it (one undo step against none)",
    "collection.objects_remove_all": "both sides of these boundaries are exercised: nothing selected against something selected, a selected object with collections against one with none (one undo step against none)",
}


def tolerance(r):
    key = "modifier" if r["cls"] == "modifier" else ("create" if r["cls"] == "create" else r["op"])
    return {"class": "EXACT", "threshold": TOL_HEAD + TOL_OF[key]}


def rows_json(rows):
    out = []
    for r in rows:
        clauses = [{"id": "c1", "text": "the operator or modifier type is in the declared tables with its kind, base name or label and accepted object kinds"}]
        clauses += [{"id": c, "text": r["clause_text"][c]} for c in sorted(r["clauses"])]
        notes = "P2 census62 2026-12-31: test extra::%s in dino8-kernel/tests/extra/fam_censussixtytwo_tests.cpp, scenarios from tools/xo/family_harness/gen_censussixtytwo.py (oracle: a separate Python model of the scene document, its operators, undo journal and save text; Dino 8's own operator, kind and modifier tables); clauses %s all asserted; narrowed to the Dino 8 scene document model, remainder in open row %s" % (
            r["test"], ", ".join(c["id"] for c in clauses), r["split"])
        out.append({"id": r["id"], "split_id": r["split"], "test": "extra::" + r["test"], "program": "blender", "op": r["op"], "statement": r["statement"],
                    "corpus": r["corpus"], "tolerance": tolerance(r), "clauses": clauses, "rest": r["rest"], "notes": notes})
    return out


def main():
    reg = load_register()
    data, tests, rows = emit(reg)
    outs = {
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censussixtytwo_data.h"): data + "\n",
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censussixtytwo_tests.cpp"): tests + "\n",
        os.path.join(ROOT, "tools", "xo", "family_harness", "censussixtytwo_rows.json"): json.dumps(rows_json(rows), indent=1, ensure_ascii=False) + "\n",
    }
    bad = 0
    for p, txt in outs.items():
        if "--check" in sys.argv:
            if not os.path.exists(p) or open(p, encoding="utf-8").read() != txt:
                print("DIFFERS:", p)
                bad = 1
        else:
            os.makedirs(os.path.dirname(p), exist_ok=True)
            open(p, "w", encoding="utf-8", newline="\n").write(txt)
            print("wrote", os.path.relpath(p, ROOT), len(txt))
    print("rows", len(rows))
    for w in WARN:
        print("WARN", w)
    sys.exit(bad)


if __name__ == "__main__":
    main()
