#!/usr/bin/env python3
"""Oracle generator of the bimattribute batch.  Python 3.9, standard library only; no call into the repository.  Output (byte-identical on every run):
  dino8-kernel/tests/extra/data/fam_bimattribute_data.h    tables: inputs and expected values per row key
Independent oracles (each written here with a different method from the C++ under test):
  layers, attributes, pens, faces   small state machines over dicts, lists and collections.deque (maxlen 10 for the undo history)
  texture, dimension text           string tables and exact rational/Decimal arithmetic (fractions, decimal)
  skins, stacks, grid lines         plain sums, running elevations, integer arithmetic on k * spacing
  thermal                           R = sum d / lambda with ISO 6946 surface resistances 0.04 and 0.13 / 0.10 / 0.17
  stairs                            enumeration of riser counts and the three tests of the rule written out
  slab edge                         Pythagoras on the edge face (drop t, run t tan a)
  slab holes                        shoelace areas on Fractions, winding-number point test with exact cross products
  beam axis                         the nine points as a table of (-1,0,1) multipliers
  wall footprint, hosted wall       complex numbers (direction, left normal = 1j x direction)
  winder                            ray-edge intersections y = D tan(angle), equal goings by atan2 of equal cuts
  box stretch and skew              linear interpolation parameter along the box
  grid labels                       spreadsheet column bijection to an integer and back, zero-padded integer increment
  IFC GlobalId                      the 128-bit integer split by shifts into 2 + 21 x 6 bits
  OBJ units and axes                Decimal metre factors and 3x3 axis permutation matrices
"""
import argparse
import cmath
import collections
import math
import os
import sys
from fractions import Fraction

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
OUT = os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_bimattribute_data.h")
ROWS = collections.OrderedDict()


def num(x):
    x = float(x)
    if x == 0:
        return "0.0"
    r = repr(x)
    if "e" in r or "E" in r:
        return r.replace("e", "e")
    if "." not in r and "inf" not in r and "nan" not in r:
        r += ".0"
    return r


def strlit(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


def case(key, label, d=(), s=(), w=(), ws=()):
    ROWS.setdefault(key, []).append((label, list(d), list(s), list(w), list(ws)))


# ------------------------------------------------------------------------------------------------------------------ layers
def layers_run(script):
    order = ["Default"]
    st = {"Default": [True, False]}
    el = {}
    combos = {}
    undo = collections.deque(maxlen=10)
    redo = []
    out = []

    def snap():
        return {n: list(st[n]) for n in order}

    def restore(sn):
        for n in order:
            if n in sn:
                st[n] = list(sn[n])

    for line in script:
        p = line.split(" ")
        op = p[0]
        if op == "add":
            nm = "" if p[1] == "-" else p[1]
            if nm == "" or nm in st:
                out.append("no")
            else:
                order.append(nm)
                st[nm] = [True, False]
                out.append("ok")
        elif op == "del":
            n = p[1]
            if n == "Default" or n not in st:
                out.append("no")
            else:
                for e in el:
                    if el[e] == n:
                        el[e] = "Default"
                order.remove(n)
                del st[n]
                for c in combos.values():
                    c.pop(n, None)
                out.append("ok")
        elif op == "assign":
            e, l = p[1], p[2]
            if l == "-":
                l = "Default"
            if e == "-" or l not in st:
                out.append("no")
            else:
                el[e] = l
                out.append("ok")
        elif op in ("show", "lock"):
            n, v = p[1], p[2] == "1"
            if n not in st:
                out.append("no")
            else:
                st[n][0 if op == "show" else 1] = v
                out.append("ok")
        elif op == "status":
            if p[1] not in st:
                out.append("no")
            else:
                out.append(("S" if st[p[1]][0] else "H") + ("L" if st[p[1]][1] else "U"))
        elif op == "store":
            if p[1] == "-":
                out.append("no")
            else:
                combos[p[1]] = snap()
                out.append("ok")
        elif op == "apply":
            if p[1] not in combos:
                out.append("no")
            else:
                restore(combos[p[1]])
                out.append("ok")
        elif op == "quick":
            act = p[1]
            elems = [] if p[2] == "-" else p[2].split(",")
            undo.append(snap())
            redo.clear()
            sel = set(el[e] for e in elems if e in el)
            for n in order:
                ins = n in sel
                if act == "HideSelected" and ins:
                    st[n][0] = False
                elif act == "HideOthers" and not ins:
                    st[n][0] = False
                elif act == "LockSelected" and ins:
                    st[n][1] = True
                elif act == "LockOthers" and not ins:
                    st[n][1] = True
                elif act == "UnlockSelected" and ins:
                    st[n][1] = False
                elif act == "UnlockOthers" and not ins:
                    st[n][1] = False
                elif act == "ToggleAllShown":
                    st[n][0] = not st[n][0]
            out.append("done")
        elif op == "undo":
            if not undo:
                out.append("no")
            else:
                redo.append(snap())
                restore(undo.pop())
                out.append("ok")
        elif op == "redo":
            if not redo:
                out.append("no")
            else:
                undo.append(snap())
                restore(redo.pop())
                out.append("ok")
        elif op == "dump":
            a = ";".join("%s:%s%s" % (n, "S" if st[n][0] else "H", "L" if st[n][1] else "U") for n in order)
            b = ",".join("%s=%s" % (e, el[e]) for e in sorted(el))
            out.append(a + "|" + b)
        else:
            raise SystemExit("bad op " + line)
    return out


def layer_case(key, label, script):
    case(key, label, s=script, ws=layers_run(script))


def gen_layers():
    k = "layers_basic"
    layer_case(k, "add duplicates and empties", ["add A", "add A", "add B", "add Default", "dump"])
    layer_case(k, "empty layer name refused and the list unchanged", ["add -", "dump", "add A", "add -", "assign e1 A", "dump", "status -", "add -", "del A", "dump"])
    layer_case(k, "elements on exactly one layer, moving", ["add A", "add B", "assign e1 A", "assign e2 -", "assign e3 Z", "assign e1 B", "assign - A", "dump"])
    layer_case(k, "delete moves elements to the fallback", ["add A", "add B", "assign e1 A", "assign e2 A", "assign e3 B", "del A", "dump", "del A", "del Default", "del Z", "dump"])
    layer_case(k, "flags", ["add A", "show A 0", "lock A 1", "show Z 1", "lock Z 0", "show Default 0", "dump", "show A 1", "lock A 0", "dump"])
    layer_case(k, "delete the last layer after use", ["add A", "assign e A", "del A", "assign e A", "add A", "assign e A", "dump"])
    layer_case(k, "status of a layer", ["add A", "status A", "show A 0", "lock A 1", "status A", "status Default", "status Z", "lock Default 1", "status Default"])
    layer_case(k, "many layers keep creation order", ["add Z", "add A", "add M", "del A", "add A", "assign x M", "dump"])
    k = "layers_combo"
    layer_case(k, "store and apply", ["add A", "add B", "show A 0", "lock B 1", "store C1", "show A 1", "lock B 0", "dump", "apply C1", "dump"])
    layer_case(k, "later layers keep their state", ["add A", "show A 0", "store C", "add B", "show B 0", "show A 1", "apply C", "dump"])
    layer_case(k, "deleted layers are dropped from a combination", ["add A", "add B", "lock A 1", "lock B 1", "store C", "del A", "add A", "apply C", "dump"])
    layer_case(k, "overwrite and unknown and empty name", ["add A", "show A 0", "store C", "show A 1", "lock A 1", "store C", "show A 0", "lock A 0", "apply C", "dump", "apply D", "store -", "dump"])
    layer_case(k, "two combinations", ["add A", "add B", "show A 0", "store HideA", "show A 1", "show B 0", "store HideB", "apply HideA", "dump", "apply HideB", "dump"])
    layer_case(k, "the fallback layer is part of a combination", ["show Default 0", "store C", "show Default 1", "apply C", "dump"])
    k = "layers_quick"
    base = ["add A", "add B", "add C", "assign e1 A", "assign e2 A", "assign e3 B", "assign e4 C"]
    for act in ["HideSelected", "HideOthers", "LockSelected", "LockOthers", "UnlockSelected", "UnlockOthers", "ToggleAllShown"]:
        pre = [] if not act.startswith("Unlock") else ["lock A 1", "lock B 1", "lock C 1", "lock Default 1"]
        layer_case(k, act, base + pre + ["quick %s e1,e3" % act, "dump"])
    layer_case(k, "selection with an unknown element or none", base + ["quick HideSelected zz", "dump", "quick HideOthers -", "dump", "undo", "undo", "dump"])
    layer_case(k, "undo and redo", base + ["quick HideSelected e1", "quick LockOthers e1", "dump", "undo", "dump", "undo", "dump", "undo", "redo", "dump", "redo", "dump", "redo", "dump"])
    layer_case(k, "undo after redo goes back again", base + ["quick HideSelected e1", "quick LockOthers e1", "undo", "redo", "dump", "undo", "dump", "undo", "dump", "redo", "redo", "dump"])
    layer_case(k, "a new action clears the redo steps", base + ["quick HideSelected e1", "undo", "quick LockSelected e3", "redo", "dump", "undo", "dump"])
    # ten steps are kept, the eleventh drops the oldest
    twelve = ["quick ToggleAllShown -"] * 11
    layer_case(k, "history limited to ten", base + twelve + ["undo"] * 11 + ["dump"])
    layer_case(k, "exactly ten steps", base + ["quick HideSelected e1", "quick ToggleAllShown -"] + ["quick LockOthers e1"] * 8 + ["undo"] * 10 + ["undo", "dump"])
    layer_case(k, "undo restores layers that still exist only", base + ["quick HideOthers e1", "add D", "show D 0", "undo", "dump"])


# ------------------------------------------------------------------------------------------------------------------ attributes
def attrs_run(script):
    attrs = []  # dicts sorted by index
    uses = {}
    out = []

    def free():
        used = set(a["i"] for a in attrs)
        i = 1
        while i in used:
            i += 1
        return i

    def find(n):
        for a in attrs:
            if a["n"] == n:
                return a
        return None

    def add(n, kind, d, pref):
        if n == "" or find(n):
            return 0
        used = set(a["i"] for a in attrs)
        idx = pref if (pref > 0 and pref not in used) else free()
        attrs.append({"i": idx, "n": n, "k": kind, "d": d})
        attrs.sort(key=lambda a: a["i"])
        return idx

    def refs(n):
        return sum(1 for v in uses.values() if v == n)

    def cands(sel):
        return [a["n"] for a in attrs if a["n"] in sel and refs(a["n"]) == 0]

    def lst(s):
        return [] if s == "-" else s.split(",")

    for line in script:
        p = line.split(" ")
        op = p[0]
        if op == "add":
            out.append(str(add("" if p[1] == "-" else p[1], p[2], p[3], int(p[4]) if len(p) > 4 else 0)))
        elif op == "use":
            if p[1] == "-" or not find(p[2]):
                out.append("no")
            else:
                uses[p[1]] = p[2]
                out.append("ok")
        elif op == "refs":
            out.append(str(refs(p[1])))
        elif op == "cand":
            c = cands(lst(p[1]))
            out.append(",".join(c) if c else "-")
        elif op == "purge":
            c = [n for n in cands(lst(p[1])) if n not in lst(p[2])]
            for n in c:
                attrs[:] = [a for a in attrs if a["n"] != n]
            out.append(",".join(c) if c else "-")
        elif op == "replace":
            n, r = p[1], p[2]
            if not find(n) or (r != "-" and (r == n or not find(r))):
                out.append("no")
            else:
                ch = mi = 0
                for e in list(uses):
                    if uses[e] == n:
                        if r == "-":
                            mi += 1
                            del uses[e]
                        else:
                            ch += 1
                            uses[e] = r
                attrs[:] = [a for a in attrs if a["n"] != n]
                out.append("ok %d %d" % (ch, mi))
        elif op == "map":
            res = []
            for it in p[1].split(","):
                n, kind, d, ix = it.split(":")
                ix = int(ix)
                have = find(n)
                if have is None:
                    res.append(add(n, kind, d, ix))
                elif have["k"] == kind and have["d"] == d:
                    res.append(have["i"])
                else:
                    k = 2
                    while find("%s~%d" % (n, k)):
                        k += 1
                    res.append(add("%s~%d" % (n, k), kind, d, ix))
            out.append(",".join(str(x) for x in res))
        elif op == "dump":
            a = ";".join("%d:%s:%s:%s" % (x["i"], x["n"], x["k"], x["d"]) for x in attrs)
            b = ",".join("%s=%s" % (e, uses[e]) for e in sorted(uses))
            out.append(a + "|" + b)
        else:
            raise SystemExit("bad op " + line)
    return out


def attr_case(key, label, script):
    case(key, label, s=script, ws=attrs_run(script))


def gen_attrs():
    pre = ["add Red fill f1", "add Blue fill f2", "add Green line l1", "add Wood surface s1", "use e1 Red", "use e2 Red", "use e3 Wood"]
    k = "attr_purge"
    attr_case(k, "candidates are the unused attributes of the selection", pre + ["cand Red,Blue,Green,Wood", "cand Blue,Green", "cand Zed,Blue", "cand -", "dump"])
    attr_case(k, "index order whatever the selection order, each once", pre + ["cand Green,Blue,Green"])
    attr_case(k, "purge removes the candidates and nothing else", pre + ["purge Red,Blue,Green,Wood -", "dump"])
    attr_case(k, "unticked entries stay", pre + ["purge Blue,Green Blue", "dump", "purge Blue,Green -", "dump"])
    attr_case(k, "a used attribute is never purged and purge creates nothing", pre + ["purge Red,Wood -", "purge Zed -", "dump"])
    attr_case(k, "an attribute becomes purgeable when its last reference goes", pre + ["use e3 Red", "cand Wood", "purge Wood -", "dump"])
    attr_case(k, "free index reuse after a purge", pre + ["purge Blue -", "add Pink fill f3", "dump"])
    k = "attr_replace"
    attr_case(k, "replace moves every reference", pre + ["add Pink fill f3", "replace Red Pink", "dump", "refs Pink", "refs Red"])
    attr_case(k, "delete without a replacement counts the missing", pre + ["replace Red -", "dump"])
    attr_case(k, "an unused attribute is deleted without effect", pre + ["replace Blue -", "dump", "replace Green Red", "dump"])
    attr_case(k, "refusals leave everything unchanged", pre + ["replace Zed Red", "replace Red Red", "replace Red Zed", "dump"])
    attr_case(k, "use is refused for an empty element and an unknown attribute", pre + ["use - Red", "use e9 Zed", "use e9 Blue", "refs Blue", "dump"])
    attr_case(k, "replacement may be an attribute of another kind", pre + ["replace Wood Red", "dump"])
    k = "attr_map"
    attr_case(k, "unknown names keep their index when free", ["add A fill x 1", "add B fill y 3", "map C:fill:z:2,D:line:w:5", "dump"])
    attr_case(k, "an index in use gives the lowest free one", ["add A fill x 1", "add B fill y 2", "map C:fill:z:1,D:line:w:2,E:fill:q:0", "dump"])
    attr_case(k, "add refuses a used name and an empty name, takes a free preferred index", ["add A fill x", "add A fill y", "add - fill z", "add B fill y 1", "add C fill y 7", "add D fill y 7", "add E fill y -4", "dump"])
    attr_case(k, "same name and definition is reused", ["add A fill x 4", "map A:fill:x:9", "dump"])
    attr_case(k, "same name with another definition or kind is renamed", ["add A fill x 1", "map A:fill:y:2,A:line:x:3,A:fill:z:4", "dump"])
    attr_case(k, "renamed name already taken", ["add A fill x 1", "add A~2 fill q 2", "map A:fill:y:2", "dump"])
    attr_case(k, "two incoming with the same name in one paste", ["map A:fill:x:1,A:fill:x:2,A:fill:y:3", "dump"])
    attr_case(k, "empty paste", ["add A fill x 1", "dump"])


# ------------------------------------------------------------------------------------------------------------------ faces, pens
def faces_run(script):
    n = 0
    mat = general = ""
    over = {}
    own = {}
    pen = 0
    out = []

    def surf(f):
        if f < 0 or f >= n:
            return ""
        if f in over:
            return over[f]
        return general if mat == "" else mat

    for line in script:
        p = line.split(" ")
        op = p[0]
        if op == "init":
            n = max(0, int(p[1]))
            mat = "" if p[2] == "-" else p[2]
            general = p[3]
        elif op == "own":
            own = {}
            for it in p[1].split(","):
                k, v = it.split("=")
                own[k] = int(v, 16)
        elif op == "pen":
            pen = int(p[1], 16)
        elif op == "ov":
            f = int(p[1])
            ok = 0 <= f < n and p[2] != "-"
            if ok:
                over[f] = p[2]
            out.append("ok" if ok else "no")
        elif op == "all":
            if p[1] == "-":
                out.append("no")
            else:
                for f in range(n):
                    over[f] = p[1]
                out.append("ok")
        elif op == "rm":
            f = int(p[1])
            out.append("ok" if over.pop(f, None) is not None else "no")
        elif op == "rmall":
            over.clear()
        elif op == "mat":
            mat = "" if p[1] == "-" else p[1]
        elif op == "surf":
            s = surf(int(p[1]))
            out.append(s if s else "-")
        elif op == "colour":
            s = surf(int(p[1]))
            c = pen if (s == "" or s == general) else own.get(s, pen)
            out.append("%06x" % c)
        else:
            raise SystemExit("bad op " + line)
    return out


def face_case(key, label, script):
    case(key, label, s=script, ws=faces_run(script))


def gen_faces():
    k = "faces"
    face_case(k, "material surface and override", ["init 4 Brick Gen", "surf 0", "ov 1 Glass", "surf 1", "surf 2", "ov 4 Glass", "ov -1 Glass", "surf 4", "surf -1"])
    face_case(k, "removal restores the material surface", ["init 3 Brick Gen", "ov 0 Glass", "ov 1 Wood", "rm 0", "surf 0", "surf 1", "rm 0", "rm 2", "rmall", "surf 1"])
    face_case(k, "linking all faces to one override", ["init 3 Brick Gen", "all Glass", "surf 0", "surf 2", "ov 1 Wood", "surf 1", "surf 0", "rmall", "surf 2"])
    face_case(k, "a material without a surface falls back to the general surface", ["init 2 - Gen", "surf 0", "ov 1 Glass", "surf 1", "rm 1", "surf 1", "mat Brick", "surf 1", "mat -", "surf 0"])
    face_case(k, "an empty override name is refused", ["init 2 Brick Gen", "ov 0 -", "surf 0", "all -", "surf 1", "ov 0 Glass", "ov 0 -", "surf 0"])
    face_case(k, "linking touches faces 0 to n-1 only", ["init 3 Brick Gen", "all Glass", "rm 3", "rm 2", "surf 3", "rm 2", "surf 2"])
    face_case(k, "a negative face count is no face", ["init -3 Brick Gen", "ov 0 Glass", "surf 0", "all Glass", "surf 0"])
    face_case(k, "zero faces", ["init 0 Brick Gen", "surf 0", "ov 0 Glass", "all Glass", "surf 0"])
    face_case(k, "the general surface shows the pen colour, others their own", ["init 3 Brick Gen", "own Brick=aa0000,Glass=00bb00", "pen 112233", "colour 0", "ov 1 Glass", "colour 1", "ov 2 Gen", "colour 2", "ov 2 Unknown", "colour 2", "mat -", "colour 0"])
    face_case(k, "an own colour registered under the general surface name is not shown", ["init 2 Brick Gen", "own Brick=aa0000,Gen=ff00ff", "pen 112233", "colour 0", "ov 0 Gen", "colour 0", "ov 1 Brick", "colour 1", "mat -", "colour 0"])
    face_case(k, "pen colour changes with the element", ["init 1 - Gen", "pen 010203", "colour 0", "pen ffffff", "colour 0", "surf 5", "colour 5"])


PEN_DEFAULT = "Standard"


def pens_run(script):
    sets = {PEN_DEFAULT: [(0, 0, 0, 0.13)] * 255}
    order = [PEN_DEFAULT]
    asg = {"model": PEN_DEFAULT, "layout": PEN_DEFAULT}
    out = []
    for line in script:
        p = line.split(" ")
        op = p[0]
        if op == "setpen":
            s, pen = p[1], int(p[2])
            r, g, b, w = int(p[3]), int(p[4]), int(p[5]), float(p[6])
            ok = s in sets and 1 <= pen <= 255 and all(0 <= c <= 255 for c in (r, g, b)) and w >= 0
            if ok:
                l = list(sets[s])
                l[pen - 1] = (r, g, b, w)
                sets[s] = l
            out.append("ok" if ok else "no")
        elif op == "getpen":
            s, pen = p[1], int(p[2])
            if s in sets and 1 <= pen <= 255:
                r, g, b, w = sets[s][pen - 1]
                out.append("%d %d %d %.6g" % (r, g, b, w))
            else:
                out.append("no")
        elif op == "dup":
            if p[1] in sets and p[2] != "-" and p[2] not in sets:
                sets[p[2]] = list(sets[p[1]])
                order.append(p[2])
                out.append("ok")
            else:
                out.append("no")
        elif op == "rename":
            a, b = p[1], p[2]
            if a == PEN_DEFAULT or a not in sets or b == "-" or b in sets:
                out.append("no")
            else:
                sets[b] = sets.pop(a)
                order[order.index(a)] = b
                for t in asg:
                    if asg[t] == a:
                        asg[t] = b
                out.append("ok")
        elif op == "del":
            a = p[1]
            if a == PEN_DEFAULT or a not in sets or a in asg.values():
                out.append("no")
            else:
                del sets[a]
                order.remove(a)
                out.append("ok")
        elif op == "assign":
            if p[1] != "-" and p[2] in sets:
                asg[p[1]] = p[2]
                out.append("ok")
            else:
                out.append("no")
        elif op == "assigned":
            t = p[1]
            if t in asg:
                out.append(asg[t])
            elif t.startswith("drawing:"):
                out.append(asg["model"])
            else:
                out.append("-")
        elif op == "names":
            out.append(",".join(order))
        else:
            raise SystemExit("bad op " + line)
    return out


def gen_pens():
    k = "pens"
    s = ["getpen Standard 1", "getpen Standard 255", "getpen Standard 0", "getpen Standard 256", "getpen Nope 1", "names"]
    case(k, "255 numbered pens in the standard set", s=s, ws=pens_run(s))
    s = ["setpen Standard 1 255 0 0 0.35", "getpen Standard 1", "setpen Standard 255 1 2 3 0", "getpen Standard 255", "setpen Standard 0 1 1 1 1", "setpen Standard 256 1 1 1 1",
         "setpen Standard 5 256 0 0 1", "setpen Standard 5 0 -1 0 1", "setpen Standard 5 0 0 0 -0.1", "setpen Nope 5 0 0 0 1", "getpen Standard 5", "setpen Standard 5 255 255 255 0.0"]
    case(k, "set one pen: colour range, weight, pen range", s=s, ws=pens_run(s))
    s = ["setpen Standard 7 0 0 0 0", "getpen Standard 7", "setpen Standard 7 255 255 255 0", "getpen Standard 7", "setpen Standard 7 -1 0 0 1", "setpen Standard 7 0 -1 0 1", "setpen Standard 7 0 0 -1 1",
         "setpen Standard 7 256 0 0 1", "setpen Standard 7 0 256 0 1", "setpen Standard 7 0 0 256 1", "setpen Standard 7 0 255 0 1", "setpen Standard 7 0 0 255 1", "setpen Standard 7 255 0 0 1", "getpen Standard 7"]
    case(k, "colour components 0 and 255 pass, -1 and 256 fail, one at a time", s=s, ws=pens_run(s))
    s = ["setpen Standard 3 9 9 9 0.5", "dup Standard Mine", "setpen Mine 3 1 1 1 0.7", "getpen Standard 3", "getpen Mine 3", "dup Standard Mine", "dup Nope X", "dup Standard -", "names"]
    case(k, "duplicate a set: a copy, not a link; names unique", s=s, ws=pens_run(s))
    s = ["dup Standard A", "rename A C", "getpen A 1", "getpen C 1", "dup Standard A", "names", "rename C A", "rename A Standard", "names"]
    case(k, "rename leaves nothing under the old name", s=s, ws=pens_run(s))
    s = ["dup Standard A", "dup Standard B", "rename A C", "rename Standard D", "rename C B", "rename C -", "rename Z Y", "names", "assigned model", "assign model C", "rename C E", "assigned model", "names"]
    case(k, "rename: the standard set stays, names stay unique, assignments follow", s=s, ws=pens_run(s))
    s = ["dup Standard A", "dup Standard B", "assign layout B", "del A", "getpen A 1", "del B", "del Standard", "del Nope", "names", "assign layout Standard", "del B", "getpen B 1", "dup Standard B", "names"]
    case(k, "delete: not the standard set, not an assigned set", s=s, ws=pens_run(s))
    s = ["dup Standard A", "assign model A", "assign layout A", "assigned model", "assigned layout", "del Standard", "names", "getpen Standard 1", "dup Standard B", "assign model B", "del Standard", "names"]
    case(k, "the standard set is not deleted even when no view uses it", s=s, ws=pens_run(s))
    s = ["dup Standard A", "assigned model", "assigned layout", "assigned drawing:d1", "assign drawing:d1 A", "assigned drawing:d1", "assigned drawing:d2", "assign model A", "assigned drawing:d2", "assigned view", "assign view A", "assign x Nope", "assign - A", "assigned x"]
    case(k, "a different set for model views, layout and one drawing", s=s, ws=pens_run(s))


def gen_penw():
    k = "penweight"
    for pt in [0, 1, 0.25, 0.5, 2.83465, 72, 7.2, 100, 1e-3]:
        mm = float(Fraction(str(pt)) * Fraction(254, 720))
        case(k, "points %g to millimetres" % pt, d=[0, pt], w=[mm])
    for mm in [0, 0.13, 0.25, 0.35, 25.4, 1, 10, 0.18]:
        pt = float(Fraction(str(mm)) * Fraction(720, 254))
        case(k, "millimetres %g to points" % mm, d=[1, mm], w=[pt])
    for wt, t in [(0.35, 1), (0.35, 0), (0.0, 1), (0.0, 0), (-0.2, 1), (1e-9, 1), (1e-9, 0), (2.0, 1)]:
        shown = wt if (t == 1 and wt > 0) else 0.0
        case(k, "displayed weight %g true-to-weight %d" % (wt, t), d=[2, wt, t], w=[shown])


# ------------------------------------------------------------------------------------------------------------------ texture, format
TEX = {"col": "colour", "color": "colour", "colour": "colour", "dif": "diffusion", "diff": "diffusion", "diffuse": "diffusion", "diffusion": "diffusion", "bump": "bump", "nrm": "normal",
       "normal": "normal", "alpha": "alpha", "opacity": "alpha", "spec": "specular", "specular": "specular", "glow": "glow", "emission": "glow", "disp": "displacement",
       "displacement": "displacement"}


def stem_of(path):
    base = path
    for sep in "/\\":
        base = base.split(sep)[-1]
    if "." in base and not base.startswith("."):
        base = base.rsplit(".", 1)[0]
    return base


def channel_of(path):
    st = stem_of(path)
    cut = max(st.rfind("_"), st.rfind("-"))
    if cut < 0:
        return "colour"
    return TEX.get(st[cut + 1:].lower(), "colour")


def gen_texture():
    k = "texture"
    paths = ["brick.jpg", "brick_color.png", "brick_COLOUR.png", "brick_diffuse.tga", "brick-bump.png", "brick_Normal.PNG", "brick_nrm.png", "brick_alpha.png", "brick_opacity.png",
             "brick_spec.jpg", "brick_specular.jpg", "brick_glow.jpg", "brick_emission.jpg", "brick_disp.exr", "brick_displacement.exr", "brick_unknown.png", "brick_col", "a/b/brick_bump.png",
             "C:\\tex\\wall-nrm.png", "wall_diff.v2.png", "x.y_bump", "_bump.png", "-glow.png", "plain_name_with_parts.jpg", "tile_dif.JPG", "tile_diffusion", "tile_dis.png", ".hidden_bump",
             "dir.d/brick_alpha", "brick_alpha.", "brick_COL.PNG", "brick_ALPHA.png", "brick_Alpha.png", "brick_ZSPEC.png", "tile_DISP.png", "tile_Z", "tile_A"]
    for p in paths:
        case(k, p, s=[p], ws=[channel_of(p), stem_of(p)])
    for a, b in [("Brick.png", "brick.JPG"), ("a/brick.png", "brick.png"), ("brick_bump.png", "brick.png"), ("brick", "brick.tga"), ("brick.png", "bricks.png"), ("", ""), ("a.b.png", "a.b.jpg"), ("Zed.png", "zed.PNG"), ("A.png", "a.png"), ("AZaz", "azAZ"), ("B", "b"), ("Y.x", "y.z"), ("@", "`"), ("[", "{")]:
        case("texture_same", "%s ~ %s" % (a, b), s=[a, b], ws=["1" if stem_of(a).lower() == stem_of(b).lower() else "0"])


UNIT_PER_METRE = {"mm": Fraction(1000), "cm": Fraction(100), "m": Fraction(1), "in": Fraction(10000, 254), "ft": Fraction(10000, 3048)}


def fmt_len(metres, unit, dec):
    if unit not in UNIT_PER_METRE or dec < 0 or dec > 6:
        return ""
    v = Fraction(metres) * UNIT_PER_METRE[unit]
    scaled = abs(v) * (10 ** dec)
    r = int(scaled) + (1 if scaled - int(scaled) >= Fraction(1, 2) else 0)  # half away from zero
    sign = "-" if (v < 0 and r != 0) else ""
    digits = str(r).rjust(dec + 1, "0")
    body = digits[:len(digits) - dec] + ("." + digits[len(digits) - dec:] if dec else "")
    return "%s%s %s" % (sign, body, unit)


def gen_format():
    k = "format"
    cases = [(1.0, "m", 2), (1.0, "mm", 0), (0.5, "mm", 1), (0.125, "cm", 0), (-0.125, "cm", 0), (0.375, "cm", 0), (0.25, "cm", 1), (1.0, "in", 2), (1.0, "ft", 3), (0.3048, "ft", 4),
             (0.0254, "in", 0), (1234.5678, "mm", 2), (-0.0004, "mm", 0), (-0.0, "mm", 2), (0.0, "m", 3), (12.3456789, "m", 6), (12.3456789, "m", 7), (12.3456789, "m", -1), (1.0, "yd", 2),
             (2.5, "m", 0), (3.5, "m", 0), (-2.5, "m", 0), (0.75, "in", 1), (100.0, "cm", 2), (0.001, "mm", 3), (5.0, "ft", 0), (-1.5, "ft", 2), (0.0127, "in", 3), (7.0, "cm", 6)]
    for m, u, dd in cases:
        case(k, "%s %s %d" % (m, u, dd), d=[m, dd], s=[u], ws=[fmt_len(m, u, dd)])


# ------------------------------------------------------------------------------------------------------------------ skins, stacks
def gen_skins():
    k = "skins"
    sets = [
        ("three skins", 10.0, 0.0, [("Plaster", 0.015), ("Brick", 0.11), ("Insulation", 0.08), ("Brick", 0.11)]),
        ("openings deducted", 12.5, 2.5, [("Concrete", 0.2), ("Finish", 0.02)]),
        ("one skin, no openings", 7.0, 0.0, [("Timber", 0.045)]),
        ("openings equal to the gross area", 4.0, 4.0, [("A", 0.1), ("B", 0.2)]),
        ("zero gross area", 0.0, 0.0, [("A", 0.1)]),
        ("same material three times", 3.0, 1.0, [("X", 0.1), ("Y", 0.2), ("X", 0.3), ("Z", 0.4), ("Y", 0.5), ("X", 0.6)]),
        ("refusals: no skin", 5.0, 0.0, []),
        ("refusals: zero thickness", 5.0, 0.0, [("A", 0.1), ("B", 0.0)]),
        ("refusals: negative thickness", 5.0, 0.0, [("A", -0.1)]),
        ("refusals: openings larger than the wall by a hair", 5.0, 5.000001, [("A", 0.1)]),
        ("refusals: negative opening", 5.0, -1.0, [("A", 0.1)]),
        ("refusals: negative gross", -5.0, 0.0, [("A", 0.1)]),
        ("tiny thickness", 100.0, 10.0, [("Film", 1e-6), ("Core", 0.3)]),
    ]
    for label, gross, opening, skins in sets:
        ok = bool(skins) and gross >= 0 and opening >= 0 and opening <= gross and all(t > 0 for _, t in skins)
        w = [1.0 if ok else 0.0]
        if ok:
            net = gross - opening
            w.append(sum(t for _, t in skins))
            for _, t in skins:
                w += [gross * t, net * t]
            mats = []
            for m, _ in skins:
                if m not in mats:
                    mats.append(m)
            w.append(float(len(mats)))
            for m in mats:
                ts = [t for mm, t in skins if mm == m]
                w += [sum(ts), gross * sum(ts), net * sum(ts)]
        else:
            mats = []
        case(k, label, d=[gross, opening] + [t for _, t in skins], s=[m for m, _ in skins], w=w, ws=([m for m, _ in skins] + ["/"] + mats) if ok else [])


def gen_thermal():
    k = "thermal"
    NONE = -999.0
    sets = [
        ("two skins horizontal", 0, 0, NONE, [(0.1, 0.8, 1800, 840), (0.05, 0.04, 30, 1400)]),
        ("upward flow", 1, 0, NONE, [(0.2, 1.4, 2300, 1000)]),
        ("downward flow, report R", 2, 1, NONE, [(0.2, 1.4, 2300, 1000), (0.02, 0.5, 1200, 900)]),
        ("manual U replaces the calculation, mass and capacity stay", 0, 0, 0.35, [(0.1, 0.8, 1800, 840)]),
        ("manual U with report R", 0, 1, 0.5, [(0.1, 0.8, 1800, 840)]),
        ("manual U and no skins", 0, 0, 0.25, []),
        ("no skins no override", 0, 0, NONE, []),
        ("zero thickness", 0, 0, NONE, [(0.0, 0.8, 1, 1)]),
        ("zero conductivity", 0, 0, NONE, [(0.1, 0.0, 1, 1)]),
        ("negative density", 0, 0, NONE, [(0.1, 0.8, -1, 1)]),
        ("negative heat capacity", 0, 0, NONE, [(0.1, 0.8, 1, -1)]),
        ("zero density and capacity are allowed", 0, 0, NONE, [(0.1, 0.8, 0, 0)]),
        ("manual U zero", 0, 0, 0.0, [(0.1, 0.8, 1, 1)]),
        ("manual U negative", 0, 0, -0.5, [(0.1, 0.8, 1, 1)]),
        ("cavity wall of five skins", 0, 0, NONE, [(0.1, 0.77, 1700, 840), (0.05, 0.035, 20, 1450), (0.05, 0.025, 1.2, 1005), (0.1, 0.56, 1500, 840), (0.013, 0.21, 700, 1000)]),
    ]
    for label, flow, rep, ov, sk in sets:
        d = [flow, rep, ov]
        for t, lam, rho, c in sk:
            d += [t, lam, rho, c]
        ovr = ov != NONE
        ok = (not (ovr and not ov > 0)) and not (not sk and not ovr) and all(t > 0 and lam > 0 and r >= 0 and c >= 0 for t, lam, r, c in sk)
        if not ok:
            w = [0.0]
        else:
            rl = sum(t / lam for t, lam, r, c in sk)
            rse = 0.04
            rsi = {0: 0.13, 1: 0.10, 2: 0.17}[flow]
            if ovr:
                u = ov
                rt = 1.0 / u
            else:
                rt = rsi + rl + rse
                u = 1.0 / rt
            head = rt if rep else u
            cap = sum(r * c * t for t, lam, r, c in sk)
            mass = sum(r * t for t, lam, r, c in sk)
            w = [1.0, rl, rsi, rse, rt, u, head, cap, mass, 1.0 if ovr else 0.0]
        case(k, label, d=d, w=w)


def gen_stacks():
    k = "floor"
    sets = [
        ("floor of four layers with a deck", 3.0, [("Finish", 0.02, 0), ("Screed", 0.05, 0), ("Deck", 0.15, 1), ("Insulation", 0.1, 0)]),
        ("single layer", 0.0, [("Slab", 0.25, 0)]),
        ("no deck", -1.5, [("A", 0.1, 0), ("B", 0.2, 0)]),
        ("two decks refused", 0.0, [("A", 0.1, 1), ("B", 0.2, 1)]),
        ("no layer refused", 0.0, []),
        ("zero thickness refused", 0.0, [("A", 0.1, 0), ("B", 0.0, 0)]),
        ("negative thickness refused", 0.0, [("A", -0.1, 0)]),
        ("a deck first", 10.0, [("D", 0.12, 1), ("F", 0.03, 0)]),
        ("tiny layers", 1.0, [("A", 1e-4, 0)] * 5),
    ]
    for label, ref, ls in sets:
        stack_case(k, label, ref, ls, False)
    k = "ceiling"
    for label, ref, ls in [("ceiling of three layers", 2.7, [("Board", 0.0125, 0), ("Void", 0.2, 0), ("Slab", 0.25, 1)]), ("single layer", 3.0, [("Board", 0.02, 0)]),
                           ("two decks refused", 0.0, [("A", 0.1, 1), ("B", 0.2, 1)]), ("no layer refused", 0.0, []), ("zero thickness refused", 2.0, [("A", 0.0, 0)]),
                           ("negative reference", -0.3, [("A", 0.1, 0), ("B", 0.1, 1)])]:
        stack_case(k, label, ref, ls, True)
    for origin, spacing, extent in [(0.0, 0.6, 2.4), (1.0, 0.6, 2.5), (0.0, 0.5, 0.0), (0.0, 0.25, 1.0), (-1.0, 0.3, 1.0), (0.0, 0.0, 1.0), (0.0, -0.5, 1.0), (0.0, 0.5, -0.1), (2.0, 1.0, 3.0), (0.0, 0.1, 0.3)]:
        pos = []
        if spacing > 0 and extent >= 0:
            kk = 0
            while Fraction(kk) * Fraction(str(spacing)) <= Fraction(str(extent)) + Fraction(1, 10 ** 9):
                pos.append(origin + kk * spacing)
                kk += 1
        case("gridlines", "origin %g spacing %g extent %g" % (origin, spacing, extent), d=[origin, spacing, extent], w=[float(len(pos))] + pos)
    # extent 1e-10 beyond the last grid position still counts, 1e-8 beyond does not add one; and 1e-8 short of the next
    case("gridlines", "an offset of exactly the slack still counts", d=[0.0, 1e-9, 0.0], w=[2.0, 0.0, 1e-9])
    case("gridlines", "just short of the next position", d=[0.0, 1.0, 1.99999999], w=[2.0, 0.0, 1.0])
    case("gridlines", "just past the end within the slack", d=[0.0, 1.0, 1.9999999995], w=[3.0, 0.0, 1.0, 2.0])


def stack_case(key, label, ref, ls, lower):
    ok = bool(ls) and all(t > 0 for _, t, _ in ls) and sum(1 for _, _, dk in ls if dk) <= 1
    w = [1.0 if ok else 0.0]
    if ok:
        w.append(sum(t for _, t, _ in ls))
        w.append(float(next((i for i, (_, _, dk) in enumerate(ls) if dk), -1)))
        z = ref
        for _, t, _ in ls:
            if lower:
                lo, up = z, z + t
                z = up
            else:
                up, lo = z, z - t
                z = lo
            w += [up, lo]
    d = [ref]
    for _, t, dk in ls:
        d += [t, float(dk)]
    case(key, label, d=d, s=[n for n, _, _ in ls], w=w, ws=[n for n, _, _ in ls] if ok else [])


# ------------------------------------------------------------------------------------------------------------------ geometry rows
def gen_wallfp():
    k = "wallfp"
    for a, b, t, line in [((0, 0), (4, 0), 0.3, "O"), ((0, 0), (4, 0), 0.3, "C"), ((0, 0), (4, 0), 0.3, "I"), ((1, 1), (1, 6), 0.25, "O"), ((1, 1), (1, 6), 0.25, "C"), ((1, 1), (1, 6), 0.25, "I"),
                          ((0, 0), (3, 4), 0.5, "C"), ((0, 0), (3, 4), 0.5, "O"), ((0, 0), (3, 4), 0.5, "I"), ((5, 5), (0, 0), 0.2, "C"), ((0, 0), (0, 0), 0.2, "C"), ((0, 0), (1, 0), 0.0, "C"), ((0, 0), (1, 0), -0.1, "O"), ((0, 0), (0.8, 0), 0.2, "C"), ((0, 0), (1, 0), 0.2, "C"), ((0, 0), (0, 1.0), 0.2, "I"),
                          ((2, -3), (-4, 1.5), 0.4, "I")]:
        za, zb = complex(*a), complex(*b)
        ln = abs(zb - za)
        if ln == 0 or t <= 0:
            w = [0.0]
        else:
            dirv = (zb - za) / ln
            left = dirv * 1j
            lo = {"O": 0.0, "C": t / 2, "I": t}[line]
            ro = lo - t
            cs = [za + left * lo, zb + left * lo, zb + left * ro, za + left * ro]
            w = [1.0, ln, ln * t]
            for c in cs:
                w += [c.real, c.imag]
        case(k, "%s -> %s t=%g %s" % (a, b, t, line), d=[a[0], a[1], b[0], b[1], t, {"O": 0, "C": 1, "I": 2}[line]], w=w)


def gen_beam():
    k = "beam"
    table = {0: (-1, 1), 1: (0, 1), 2: (1, 1), 3: (-1, 0), 4: (0, 0), 5: (1, 0), 6: (-1, -1), 7: (0, -1), 8: (1, -1)}
    for w_, h_, ref, story, off in [(0.3, 0.5, i, 3.0, 0.0) for i in range(9)] + [(0.2, 0.6, 7, 0.0, -0.25), (0.4, 0.4, 0, 6.0, 0.1), (0.3, 0.5, 9, 0, 0), (0.3, 0.5, -1, 0, 0), (0.0, 0.5, 4, 0, 0), (0.3, 0.0, 4, 0, 0),
                                                                                    (0.3, -0.5, 4, 0, 0), (0.25, 0.75, 2, -3.0, 0.5), (0.1, 0.1, 8, 2.0, -0.05)]:
        if w_ <= 0 or h_ <= 0 or ref < 0 or ref > 8:
            wv = [0.0]
        else:
            ux, uz = table[ref]
            axis = story + off
            cz = axis - uz * h_ / 2
            wv = [1.0, axis, -ux * w_ / 2, cz, cz + h_ / 2, cz - h_ / 2]
        case(k, "w %g h %g ref %d story %g off %g" % (w_, h_, ref, story, off), d=[w_, h_, ref, story, off], w=wv)


def gen_slabedge():
    k = "slabedge"
    for t, ang, ln in [(0.2, 0, 5), (0.2, 30, 5), (0.2, -30, 5), (0.25, 45, 2.5), (0.3, 60, 0), (0.3, 89.0, 1), (0.3, 89.9995, 1), (0.3, -89.9995, 1), (0.3, 90.0, 1), (0.3, -90.0, 1), (0.0, 10, 1), (-0.1, 10, 1), (0.2, 10, -1), (0.35, 15, 12.5), (0.2, 88.0, 1)]:
        if t <= 0 or ln < 0 or abs(ang) >= 90:
            w = [0.0]
        else:
            off = t * math.tan(ang * math.pi / 180.0)  # same operation order as the code under test: tan is steep near 90 degrees, one rounding step matters
            width = math.sqrt(t * t + off * off)
            w = [1.0, off, width, ln * width]
        case(k, "t %g angle %g length %g" % (t, ang, ln), d=[t, ang, ln], w=w)


def poly_flat(p):
    r = []
    for x, y in p:
        r += [float(x), float(y)]
    return r


def sa(p):
    s = Fraction(0)
    n = len(p)
    for i in range(n):
        x0, y0 = Fraction(p[i][0]), Fraction(p[i][1])
        x1, y1 = Fraction(p[(i + 1) % n][0]), Fraction(p[(i + 1) % n][1])
        s += x0 * y1 - x1 * y0
    return abs(s) / 2


def per(p):
    return sum(math.hypot(p[(i + 1) % len(p)][0] - p[i][0], p[(i + 1) % len(p)][1] - p[i][1]) for i in range(len(p)))


def seg_dist2(a, b, q):
    """exact squared distance from the point q to the segment a-b"""
    ax, ay, bx, by, qx, qy = [Fraction(v) for v in (a[0], a[1], b[0], b[1], q[0], q[1])]
    dx, dy = bx - ax, by - ay
    l2 = dx * dx + dy * dy
    if l2 == 0:
        return (qx - ax) ** 2 + (qy - ay) ** 2
    t = ((qx - ax) * dx + (qy - ay) * dy) / l2
    t = min(max(t, Fraction(0)), Fraction(1))
    px, py = ax + t * dx, ay + t * dy
    return (qx - px) ** 2 + (qy - py) ** 2


def inside_or_on(poly, q):
    """true within 1e-9 of the boundary (exact distance), else a winding-number test with exact cross products"""
    n = len(poly)
    tol = Fraction(1e-9) ** 2
    for i in range(n):
        if seg_dist2(poly[i], poly[(i + 1) % n], q) <= tol:
            return True
    qx, qy = Fraction(q[0]), Fraction(q[1])
    wn = 0
    for i in range(n):
        ax, ay = Fraction(poly[i][0]), Fraction(poly[i][1])
        bx, by = Fraction(poly[(i + 1) % n][0]), Fraction(poly[(i + 1) % n][1])
        cr = (bx - ax) * (qy - ay) - (by - ay) * (qx - ax)
        if ay <= qy:
            if by > qy and cr > 0:
                wn += 1
        else:
            if by <= qy and cr < 0:
                wn -= 1
    return wn != 0


def gen_slabholes():
    k = "slabholes"
    sq = [(0, 0), (10, 0), (10, 8), (0, 8)]
    lshape = [(0, 0), (10, 0), (10, 4), (4, 4), (4, 10), (0, 10)]
    sets = [
        ("one hole", sq, [[(2, 2), (4, 2), (4, 3), (2, 3)]], 0.2),
        ("two holes and clockwise winding", sq, [[(2, 2), (2, 3), (4, 3), (4, 2)], [(6, 2), (8, 2), (8, 6), (6, 6)]], 0.25),
        ("no hole", sq, [], 0.2),
        ("hole touching the boundary at a vertex", sq, [[(0, 0), (2, 0), (2, 2), (0, 2)]], 0.3),
        ("hole vertex on an edge", sq, [[(5, 0), (6, 3), (4, 3)]], 0.3),
        ("hole vertex outside", sq, [[(9, 2), (11, 2), (11, 4)]], 0.3),
        ("hole vertex just outside", sq, [[(2, 2), (3, 2), (10.000001, 3)]], 0.3),
        ("hole equal to the outline", sq, [sq], 0.3),
        ("hole larger than the outline", sq, [[(-1, -1), (11, -1), (11, 9), (-1, 9)]], 0.3),
        ("concave outline, hole in the arm", lshape, [[(1, 5), (3, 5), (3, 9), (1, 9)]], 0.2),
        ("concave outline, hole vertex in the notch", lshape, [[(5, 5), (6, 5), (6, 6)]], 0.2),
        ("degenerate hole of zero area", sq, [[(1, 1), (2, 2), (3, 3)]], 0.2),
        ("hole with two vertices", sq, [[(1, 1), (2, 2)]], 0.2),
        ("outline with two vertices", [(0, 0), (1, 1)], [], 0.2),
        ("zero thickness", sq, [], 0.0),
        ("negative thickness", sq, [], -0.2),
        ("net area below one", [(0, 0), (2, 0), (2, 0.4), (0, 0.4)], [], 0.1),
        ("net area just below one with a hole", [(0, 0), (2, 0), (2, 0.6), (0, 0.6)], [[(0.5, 0.2), (1.0, 0.2), (1.0, 0.4)]], 0.1),
        ("net area of exactly one", [(0, 0), (1, 0), (1, 1), (0, 1)], [], 0.1),
        ("triangle outline", [(0, 0), (6, 0), (0, 6)], [[(1, 1), (2, 1), (1, 2)]], 0.15),
        ("hole vertex on the hypotenuse", [(0, 0), (6, 0), (0, 6)], [[(3, 3), (2, 1), (1, 2)]], 0.15),
        ("clockwise outline, hole vertex on the right edge", [(0, 0), (0, 8), (10, 8), (10, 0)], [[(10, 4), (6, 3), (6, 5)]], 0.3),
        ("clockwise outline, hole vertex on the left edge", [(0, 0), (0, 8), (10, 8), (10, 0)], [[(0, 4), (3, 3), (3, 5)]], 0.3),
        ("clockwise triangle, hole vertex on the hypotenuse", [(0, 0), (0, 6), (6, 0)], [[(3, 3), (2, 1), (1, 2)]], 0.15),
        ("clockwise triangle, hole vertex on a slanted edge near its start", [(0, 0), (0, 6), (6, 0)], [[(0.5, 5.5), (2, 1), (1, 2)]], 0.15),
        ("hole vertex on the top edge", sq, [[(5, 8), (6, 3), (4, 3)]], 0.3),
        ("hole vertex on the right edge", sq, [[(10, 4), (6, 3), (6, 5)]], 0.3),
        ("hole vertex on the extension of an edge, 1.2 edge lengths beyond", sq, [[(12, 0), (6, 3), (4, 3)]], 0.3),
        ("hole vertex on the extension of an edge, before its start", sq, [[(-2, 0), (6, 3), (4, 3)]], 0.3),
        ("hole vertex on the extension of an edge, 2.5 lengths beyond", sq, [[(25, 0), (6, 3), (4, 3)]], 0.3),
        ("hole vertex 1e-9 outside an edge is still on the boundary", sq, [[(5, -1e-9), (6, 3), (4, 3)]], 0.3),
        ("hole vertex 1.1e-9 outside an edge is outside", sq, [[(5, -1.1e-9), (6, 3), (4, 3)]], 0.3),
        ("hole vertex 2e-9 outside an edge is outside", sq, [[(5, -2e-9), (6, 3), (4, 3)]], 0.3),
        ("small outline, hole vertex on a short edge", [(0, 0), (0.8, 0), (0.8, 0.8), (0, 0.8)], [[(0.4, 0.8), (0.3, 0.3), (0.5, 0.3)]], 0.1),
        ("hole vertices level with outline vertices of the L outline", lshape, [[(1, 4), (3, 4), (2, 6)]], 0.2),
        ("hole vertex level with an outline vertex but outside", lshape, [[(12, 4), (2, 2), (3, 2)]], 0.2),
        ("hole vertex level with a top outline vertex, inside the arm", lshape, [[(1, 10), (2, 9), (3, 9)]], 0.2),
        ("hole vertex in the notch level with the corner", lshape, [[(6, 4.0001), (2, 2), (3, 2)]], 0.2),
        ("hole vertex just beyond the hypotenuse", [(0, 0), (6, 0), (0, 6)], [[(3.0001, 3), (2, 1), (1, 2)]], 0.15),
    ]
    for label, outline, holes, t in sets:
        ok = len(outline) >= 3 and t > 0
        w = [0.0]
        if ok:
            g = sa(outline)
            ok = g > 0
        if ok:
            hs = 0
            pr = 0.0
            for h in holes:
                if len(h) < 3:
                    ok = False
                    break
                a = sa(h)
                if a == 0:
                    ok = False
                    break
                if not all(inside_or_on(outline, v) for v in h):
                    ok = False
                    break
                hs += a
                pr += per(h)
            if ok and g - hs <= 0:
                ok = False
            if ok:
                w = [1.0, float(g), float(hs), float(g - hs), float((g - hs) * Fraction(str(t))), pr * t]
        d = [t, float(len(outline))] + poly_flat(outline) + [float(len(holes))]
        for h in holes:
            d += [float(len(h))] + poly_flat(h)
        case(k, label, d=d, w=w)


def gen_stairs():
    k = "stairrule"
    defaults = [0.19, 0.10, 0.25, 1.0, 0.60, 0.66]
    comf = [0.2, 0.1, 0.1, 1.0, 0.5, 0.75]
    beyond = []
    for e in (1.05e-9, 1.1e-9, 1.2e-9):  # just beyond the 1e-9 slack of each limit: every one is a violation
        beyond += [(0.19 + e, 0.25, 1.0, defaults), (0.10 - e, 0.40, 1.0, defaults), (0.17, 0.25 - e, 1.0, defaults), (0.17, 0.29, 1.0 - e, defaults),
                   (0.125, 0.25 - e, 1.0, comf), (0.125, 0.5 + e, 1.0, comf)]
    for riser, tread, width, rules in [(0.17, 0.29, 1.2, defaults), (0.19, 0.25, 1.0, defaults), (0.19 + 0.5e-9, 0.25, 1.0, defaults), (0.19 + 2e-9, 0.25, 1.0, defaults),
                                      (0.10 - 0.5e-9, 0.40, 1.0, defaults), (0.10 - 2e-9, 0.40, 1.0, defaults), (0.17, 0.25 - 0.5e-9, 1.0, defaults), (0.17, 0.25 - 2e-9, 1.0, defaults),
                                      (0.17, 0.29, 1.0 - 0.5e-9, defaults), (0.17, 0.29, 1.0 - 2e-9, defaults),
                                      (0.19 + 1e-9, 0.25, 1.0, defaults), (0.10 - 1e-9, 0.40, 1.0, defaults), (0.17, 0.25 - 1e-9, 1.0, defaults), (0.17, 0.29, 1.0 - 1e-9, defaults),
                                      (0.125, 0.5 - 1e-9 - 0.25, 1.0, [0.2, 0.1, 0.1, 1.0, 0.5, 0.75]), (0.125, 0.75 + 1e-9 - 0.25, 1.0, [0.2, 0.1, 0.1, 1.0, 0.5, 0.75]),
                                      (0.125, 0.5 - 2e-9 - 0.25, 1.0, [0.2, 0.1, 0.1, 1.0, 0.5, 0.75]), (0.125, 0.75 + 2e-9 - 0.25, 1.0, [0.2, 0.1, 0.1, 1.0, 0.5, 0.75]), (0.125, 0.25, 1.0, [0.2, 0.1, 0.1, 1.0, 0.5, 0.75]),
                                      (0.125, 0.5, 1.0, [0.2, 0.1, 0.1, 1.0, 0.5, 0.75]), (0.17, 0.26, 1.2, defaults), (0.17, 0.32, 1.2, defaults), (0.17, 0.33, 1.2, defaults),
                                      (0.17, 0.25, 1.2, defaults), (0.2, 0.2, 0.8, defaults), (0.15, 0.3, 1.1, [0.18, 0.12, 0.28, 0.9, 0.58, 0.62])] + beyond:
        mx, mn, mt, mw, bl, bh = rules
        ri = not (riser > mx + 1e-9) and not (riser < mn - 1e-9)
        ti = not (tread < mt - 1e-9)
        wi = not (width < mw - 1e-9)
        b = 2 * riser + tread
        bi = not (b < bl - 1e-9 or b > bh + 1e-9)
        nv = (0 if ri else 1) + (0 if ti else 1) + (0 if wi else 1) + (0 if bi else 1)
        # riser may break both limits at once? it cannot: counted once per limit crossed
        nv = (1 if riser > mx + 1e-9 else 0) + (1 if riser < mn - 1e-9 else 0) + (0 if ti else 1) + (0 if wi else 1) + (0 if bi else 1)
        case(k, "riser %.10g tread %.10g width %.10g" % (riser, tread, width), d=[0, riser, tread, width] + rules,
             w=[1.0 if (ri and ti and wi and bi) else 0.0, 1.0 if ri else 0.0, 1.0 if ti else 0.0, 1.0 if wi else 0.0, 1.0 if bi else 0.0, b, float(nv)])
    beyond_opts = []
    for e in (1.05e-9, 1.1e-9, 1.2e-9):
        beyond_opts += [(0.19 + e, 0, 0, defaults), (0.125, 0.25 - e, 0, comf), (0.125, 0.5 + e, 0, comf)]
    for total, pref, ref, rules in [(3.0, 0, 0, defaults), (2.8, 0, 0, defaults), (2.8, 0.28, 0, defaults), (2.8, 0.31, 0, defaults), (2.8, 0, 16, defaults), (2.8, 0, 14, defaults), (2.8, 0, 15, defaults),
                                   (0.0, 0, 0, defaults), (-1.0, 0, 0, defaults), (0.95, 0, 0, defaults), (0.19, 0, 0, defaults), (0.1, 0, 0, defaults), (0.2, 0, 1, defaults),
                                   (3.0, 0, 0, [0.20, 0.15, 0.22, 1.0, 0.60, 0.66]), (3.0, 0.2, 0, [0.20, 0.15, 0.22, 1.0, 0.60, 0.66]), (2.0, 0, 0, [0.19, 0.0, 0.25, 1.0, 0.6, 0.66]),
                                   (2.7, 0, 0, [0.19, 0.10, 0.25, 1.0, 0.60, 0.66]),
                                   (0.19 + 1e-9, 0, 0, defaults), (0.19 + 2e-9, 0, 0, defaults), (0.125, 0.5 - 1e-9 - 0.25, 0, [0.2, 0.1, 0.1, 1.0, 0.5, 0.75]), (0.125, 0.75 + 1e-9 - 0.25, 0, [0.2, 0.1, 0.1, 1.0, 0.5, 0.75]),
                                   (0.125, 0.25 - 1e-9, 0, [0.2, 0.1, 0.25, 1.0, 0.4, 0.75]), (0.125, 0.25 - 2e-9, 0, [0.2, 0.1, 0.25, 1.0, 0.4, 0.75]), (0.125, 0.25, 0, [0.2, 0.1, 0.1, 1.0, 0.5, 0.75]),
                                   (0.125, 0.5 - 2e-9 - 0.25, 0, [0.2, 0.1, 0.1, 1.0, 0.5, 0.75]), (0.125, 0.75 + 2e-9 - 0.25, 0, [0.2, 0.1, 0.1, 1.0, 0.5, 0.75]),
                                   (0.125, 0.0, 0, [0.2, 0.1, 0.0, 1.0, 0.2, 0.7]), (2.85, 0, 0, [0.19, 0.10, 0.30, 1.0, 0.60, 0.66]), (2.85, 0, 17, [0.19, 0.10, 0.30, 1.0, 0.60, 0.66]),
                                   (3.0, 0.27, 0, defaults), (3.0, 0.26, 0, defaults), (3.0, 0.2, 0, defaults), (2.0, 0.0, 12, defaults)] + beyond_opts:
        mx, mn, mt, mw, bl, bh = rules
        opts = []
        if total > 0 and mn > 0:
            centre = 0.5 * (bl + bh)
            nmax = int(math.floor(total / mn + 1e-9))
            for n in range(1, nmax + 1):
                r = total / n
                if r > mx + 1e-9 or r < mn - 1e-9:
                    continue

                def fits(t):
                    bb = 2 * r + t
                    return t >= mt - 1e-9 and bl - 1e-9 <= bb <= bh + 1e-9
                tr = max(centre - 2 * r, mt)
                if pref > 0 and fits(pref):
                    tr = pref
                if not fits(tr):
                    continue
                opts.append((n, r, tr, (n - 1) * tr))
        if ref > 0:
            opts.sort(key=lambda o: (abs(o[0] - ref), o[0]))
        else:
            opts.sort(key=lambda o: o[0])
        w = [float(len(opts))]
        for n, r, tr, run in opts:
            w += [float(n), r, tr, run]
        case(k, "rise %g tread %g ref %d rules %s" % (total, pref, ref, rules), d=[1, total, pref, ref] + rules, w=w)


def gen_winder():
    k = "winder"
    for turn, n, dist, eq in [(89.5, 3, 1.0, 0), (30.0, 3, 1.0, 0), (30.0, 3, 1.0, 1), (60.0, 4, 0.9, 0), (60.0, 4, 0.9, 1), (45.0, 1, 1.2, 0), (45.0, 1, 1.2, 1), (89.0, 5, 0.75, 1), (89.0, 5, 0.75, 0),
                              (10.0, 2, 2.0, 1), (0.5, 3, 1.0, 0), (0.5, 3, 1.0, 1), (1.0, 2, 1.0, 0), (90.0, 3, 1.0, 0), (0.0, 3, 1.0, 0), (-10.0, 3, 1.0, 0), (30.0, 0, 1.0, 0), (30.0, 3, 0.0, 0), (30.0, 3, -1.0, 1), (60.0, 6, 1.0, 1)]:
        if not (0 < turn < 90) or n < 1 or dist <= 0:
            w = [0.0]
        else:
            tt = math.radians(turn)
            ys = []
            angs = []
            for i in range(n + 1):
                if eq:
                    y = i * dist * math.tan(tt) / n
                    ang = math.atan2(y, dist)
                else:
                    ang = tt * i / n
                    y = dist * math.tan(ang)
                angs.append(math.degrees(ang))
                ys.append(y)
            angs[-1] = turn
            w = [1.0] + angs + [ys[i + 1] - ys[i] for i in range(n)]
        case(k, "turn %.10g steps %d distance %g equal goings %d" % (turn, n, dist, eq), d=[turn, n, dist, eq], w=w)


def gen_box():
    k = "box"
    box = (1.0, 2.0, 5.0, 4.0)  # 4 x 2
    sides = {"L": 0, "R": 1, "B": 2, "T": 3}
    for side in "LRBT":
        for delta in (1.0, -1.0):
            for centre in (0, 1):
                x0, y0, x1, y1 = box
                if side == "L":
                    x0 -= delta
                    if centre:
                        x1 += delta
                elif side == "R":
                    x1 += delta
                    if centre:
                        x0 -= delta
                elif side == "B":
                    y0 -= delta
                    if centre:
                        y1 += delta
                else:
                    y1 += delta
                    if centre:
                        y0 -= delta
                ok = x1 > x0 and y1 > y0
                case(k, "stretch %s %g centre %d" % (side, delta, centre), d=[0, box[0], box[1], box[2], box[3], sides[side], delta, centre], w=[1.0 if ok else 0.0, x0, y0, x1, y1] if ok else [0.0])
    for side, delta in [("R", -4.0), ("R", -3.999), ("T", -2.0), ("L", -2.0), ("L", -2.5), ("R", -2.0), ("B", 3.0)]:
        for centre in (0, 1):
            x0, y0, x1, y1 = box
            if side == "L":
                x0 -= delta
                x1 += delta if centre else 0
            elif side == "R":
                x1 += delta
                x0 -= delta if centre else 0
            elif side == "B":
                y0 -= delta
                y1 += delta if centre else 0
            else:
                y1 += delta
                y0 -= delta if centre else 0
            ok = x1 > x0 and y1 > y0
            case(k, "stretch limit %s %g centre %d" % (side, delta, centre), d=[0, box[0], box[1], box[2], box[3], sides[side], delta, centre], w=[1.0, x0, y0, x1, y1] if ok else [0.0])
    case(k, "stretch of an empty box", d=[0, 1, 1, 1, 3, 1, 1.0, 0], w=[0.0])
    case(k, "stretch of a box without height", d=[0, 1, 1, 5, 1, 1, 1.0, 0], w=[0.0])
    for side in "TB":
        for centre in (0, 1):
            case(k, "stretch %s of a box without height, grown, centre %d" % (side, centre), d=[0, 1, 1, 5, 1, sides[side], 1.0, centre], w=[0.0])
    for side in "LR":
        for centre in (0, 1):
            case(k, "stretch %s of a box without width, grown, centre %d" % (side, centre), d=[0, 1, 1, 1, 4, sides[side], 1.0, centre], w=[0.0])
    case(k, "stretch of a box with reversed height", d=[0, 1, 4, 5, 2, 3, 3.0, 0], w=[0.0])
    case(k, "stretch of a box with reversed width", d=[0, 5, 1, 2, 4, 0, 3.0, 0], w=[0.0])
    for side in "LRBT":
        for px, py in [(1.0, 2.0), (5.0, 4.0), (3.0, 3.0), (2.0, 2.5), (1.0, 4.0), (5.0, 2.0), (0.0, 0.0)]:
            delta = 0.8
            x0, y0, x1, y1 = box
            wd, ht = x1 - x0, y1 - y0
            if side == "T":
                nx, ny = px + delta * ((py - y0) / ht), py
            elif side == "B":
                nx, ny = px + delta * ((y1 - py) / ht), py
            elif side == "R":
                nx, ny = px, py + delta * ((px - x0) / wd)
            else:
                nx, ny = px, py + delta * ((x1 - px) / wd)
            case(k, "skew %s point (%g, %g)" % (side, px, py), d=[1, box[0], box[1], box[2], box[3], sides[side], delta, px, py], w=[1.0, nx, ny])
    case(k, "skew of an empty box", d=[1, 0, 0, 0, 1, 0, 1.0, 0, 0], w=[0.0])
    case(k, "skew of a box without height", d=[1, 0, 1, 4, 1, 0, 1.0, 0, 0], w=[0.0])


def gen_wallnet():
    k = "wallnet"
    sets = [
        ("two openings", 8.0, 3.0, [(1, 0, 2.2, 2.1), (4, 0.9, 6, 2.1)]),
        ("no opening", 5.0, 2.5, []),
        ("opening touching the wall edges", 4.0, 3.0, [(0, 0, 4, 3)]),
        ("openings touching each other", 6.0, 3.0, [(0, 0, 2, 3), (2, 0, 4, 3)]),
        ("overlapping openings refused", 6.0, 3.0, [(0, 0, 2, 3), (1.999, 0, 4, 3)]),
        ("opening beyond the end refused", 6.0, 3.0, [(5, 0, 6.001, 1)]),
        ("opening below the base refused", 6.0, 3.0, [(1, -0.001, 2, 1)]),
        ("opening above the top refused", 6.0, 3.0, [(1, 1, 2, 3.001)]),
        ("opening before the start refused", 6.0, 3.0, [(-0.001, 1, 2, 2)]),
        ("opening beyond the end by 1e-9 refused", 6.0, 3.0, [(5, 0, 6.0 + 1e-9, 1)]),
        ("opening below the base by 1e-9 refused", 6.0, 3.0, [(1, -1e-9, 2, 1)]),
        ("opening above the top by 1e-9 refused", 6.0, 3.0, [(1, 1, 2, 3.0 + 1e-9)]),
        ("opening before the start by 1e-9 refused", 6.0, 3.0, [(-1e-9, 1, 2, 2)]),
        ("zero width refused", 6.0, 3.0, [(1, 1, 1, 2)]),
        ("zero height refused", 6.0, 3.0, [(1, 1, 2, 1)]),
        ("reversed corners refused", 6.0, 3.0, [(2, 1, 1, 2)]),
        ("zero wall length refused", 0.0, 3.0, []),
        ("a small wall", 0.8, 0.5, [(0.1, 0.1, 0.3, 0.2)]),
        ("a wall one by one", 1.0, 1.0, []),
        ("touching in x, the later opening on the left", 6.0, 3.0, [(2, 0, 4, 3), (0, 0, 2, 3)]),
        ("touching in y, the later opening below", 6.0, 3.0, [(1, 1, 2, 2), (1, 0, 2, 1)]),
        ("touching in y, the later opening above", 6.0, 3.0, [(1, 0, 2, 1), (1, 1, 2, 2)]),
        ("overlap only in y, the later opening on the left", 6.0, 3.0, [(2, 0, 4, 2), (0, 1, 2, 3)]),
        ("zero wall height refused", 3.0, 0.0, []),
        ("an opening inside another refused", 6.0, 3.0, [(1, 1, 5, 2), (2, 1.2, 3, 1.8)]),
        ("overlap in y only is no overlap", 6.0, 3.0, [(1, 0, 2, 1), (1, 1, 2, 2)]),
        ("overlap in x only is no overlap", 6.0, 3.0, [(1, 0, 2, 1), (2, 0, 3, 1)]),
        ("overlap of corners only", 6.0, 3.0, [(1, 0, 2, 1), (1.5, 0.5, 2.5, 1.5)]),
    ]
    for label, ln, ht, ops in sets:
        ok = ln > 0 and ht > 0
        tot = 0.0
        for i, (x0, y0, x1, y1) in enumerate(ops):
            if not (x1 > x0 and y1 > y0) or x0 < 0 or y0 < 0 or x1 > ln or y1 > ht:
                ok = False
            for (a0, b0, a1, b1) in ops[:i]:
                if x0 < a1 and a0 < x1 and y0 < b1 and b0 < y1:
                    ok = False
            tot += (x1 - x0) * (y1 - y0)
        d = [ln, ht]
        for o in ops:
            d += [float(v) for v in o]
        case(k, label, d=d, w=[1.0, ln * ht, tot, ln * ht - tot] if ok else [0.0])


def gen_hosted():
    k = "hosted"
    host_sets = [((0, 0), (10, 0), 2.0, 6.0, 0.3), ((1, 1), (1, 9), 0.0, 8.0, 0.0), ((0, 0), (6, 8), 2.5, 7.5, 0.5), ((0, 0), (10, 0), 6.0, 2.0, 0.3), ((0, 0), (10, 0), 3.0, 3.0, 0.3),
                 ((0, 0), (10, 0), -0.1, 3.0, 0.3), ((0, 0), (10, 0), 1.0, 10.1, 0.3), ((0, 0), (10, 0), 1.0, 9.0, -0.001), ((0, 0), (0, 0), 0.0, 0.0, 0.1), ((0, 0), (0.5, 0), 0.1, 0.4, 0.2), ((0, 0), (10, 0), 2.0, 0.0, 0.3), ((0, 0), (10, 0), 10.0, 5.0, 0.3), ((0, 0), (10, 0), 0.0, -0.1, 0.3),
                 ((0, 0), (10, 0), 10.0, 10.0, 0.3), ((0, 0), (10, 0), 10.1, 5.0, 0.3), ((0, 0), (10, 0), 0.5, 0.2, 0.3), ((0, 0), (10, 0), 3.0, 0.5, 0.0), ((0, 0), (10, 0), 0.0, 10.0, 0.0)]
    for a, b, u0, u1, off in host_sets:
        za, zb = complex(*a), complex(*b)
        ln = abs(zb - za)
        ok = ln > 0 and off >= 0 and 0 <= u0 <= ln and 0 <= u1 <= ln and u0 != u1
        w = [0.0]
        if ok:
            dv = (zb - za) / ln
            p0 = za + (u0 + 1j * off) * dv
            p1 = za + (u1 + 1j * off) * dv
            w = [1.0, p0.real, p0.imag, p1.real, p1.imag]
        case(k, "host %s -> %s u %g..%g offset %g" % (a, b, u0, u1, off), d=[a[0], a[1], b[0], b[1], u0, u1, off, 0, 0, 0], w=w)
        if ok:
            # the same wall after the host is rotated by 37 degrees about the origin and moved by (5, -2): the hosted wall follows
            rot = cmath.exp(1j * math.radians(37.0))
            mv = complex(5, -2)
            ha, hb = za * rot + mv, zb * rot + mv
            q0, q1 = p0 * rot + mv, p1 * rot + mv
            case(k, "moved host %s -> %s u %g..%g offset %g" % (a, b, u0, u1, off), d=[ha.real, ha.imag, hb.real, hb.imag, u0, u1, off, 1, 0, 0], w=[1.0, q0.real, q0.imag, q1.real, q1.imag])


def next_label(last):
    if last == "":
        return "1"
    i = len(last)
    while i > 0 and last[i - 1].isdigit():
        i -= 1
    if i < len(last):
        digits = last[i:]
        return last[:i] + str(int(digits) + 1).zfill(len(digits))
    if last.isalpha() and last.isascii() and (last.isupper() or last.islower()):
        base = ord("A") if last.isupper() else ord("a")
        n = 0
        for ch in last:
            n = n * 26 + (ord(ch) - base + 1)
        n += 1
        out = ""
        while n > 0:
            n, r = divmod(n - 1, 26)
            out = chr(base + r) + out
        return out
    return ""


def gen_grid():
    k = "gridlabel"
    for last in ["", "1", "2", "9", "0", "10", "99", "999", "A", "B", "Y", "Z", "AA", "AZ", "ZZ", "ZZZ", "a", "z", "zz", "A-1", "A-9", "A-99", "G7", "01", "09", "007", "099", "AbC", "A B", "-", "A1B", "1A", "a1", "Z9", "Q-009", "AZZ", "_"]:
        nl = next_label(last)
        case(k, "after %r" % last, s=[last if last else "~"], ws=[nl if nl else "-"])


GUID_ALPHA = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz_$"


def guid_of(hexs):
    n = int(hexs, 16)
    return GUID_ALPHA[(n >> 126) & 3] + "".join(GUID_ALPHA[(n >> (120 - 6 * i)) & 63] for i in range(21))


def gen_guid():
    k = "guid"
    hexes = ["00000000000000000000000000000000", "ffffffffffffffffffffffffffffffff", "00000000000000000000000000000001", "80000000000000000000000000000000", "40000000000000000000000000000000",
             "c0000000000000000000000000000000", "0123456789abcdef0123456789abcdef", "fedcba9876543210fedcba9876543210", "550e8400e29b41d4a716446655440000", "6ba7b8109dad11d180b400c04fd430c8",
             "3f2504e04f8911d39a0c0305e82c3301", "000000000000000000000000000fffff", "ffffffffffffffffffffffffffc00000", "7fffffffffffffffffffffffffffffff"]
    for h in hexes:
        uu = "%s-%s-%s-%s-%s" % (h[0:8], h[8:12], h[12:16], h[16:20], h[20:32])
        case(k, "encode " + h, s=["E", uu], ws=[guid_of(h), h])
        case(k, "encode upper " + h, s=["E", uu.upper()], ws=[guid_of(h), h])
        case(k, "decode " + h, s=["D", guid_of(h)], ws=["ok", h])
    for bad in ["", "0000000000000000000000", "00000000000000000000000", "4000000000000000000000", "3$$$$$$$$$$$$$$$$$$$$$", "0000000000000000000000x", "000000000000000000000!", "00000000000000000000 0", "zzzzzzzzzzzzzzzzzzzzzz"]:
        ok = len(bad) == 22 and all(c in GUID_ALPHA for c in bad) and bad[0] in "0123"
        h = ""
        if ok:
            n = 0
            for c in bad:
                n = n * 64 + GUID_ALPHA.index(c)
            h = "%032x" % n if bad[0] in "0123" else ""
        case(k, "decode %r" % bad, s=["D", bad], ws=["ok", h] if ok else ["no", ""])
    for bad in ["550e8400-e29b-41d4-a716-44665544000", "550e8400e29b41d4a716446655440000", "550e8400-e29b-41d4-a716-4466554400000", "550e8400-e29b-41d4-a716-44665544000g", "550e8400_e29b-41d4-a716-446655440000", ""]:
        case(k, "uuid text %r" % bad, s=["E", bad], ws=["no", ""])
    case(k, "well-formed texts", s=["W", "3$$$$$$$$$$$$$$$$$$$$$"], ws=["yes", ""])
    case(k, "not well-formed: first character above 3", s=["W", "4000000000000000000000"], ws=["no", ""])


def gen_zone():
    k = "ifcclass"
    for zone in (1, 0):
        for cls in (1, 0):
            for sch in (0, 1, 2):
                spatial = cls == 1 and sch != 0
                name = "IfcSpatialZone" if spatial else ("IfcSpace" if zone else "IfcBuildingElementProxy")
                case(k, "zone %d classified %d schema %d" % (zone, cls, sch), d=[0, zone, cls, sch], ws=[name])
    table = {"IfcSpace": (1, 1, 1), "IfcWall": (1, 1, 1), "IfcSlab": (1, 1, 1), "IfcBuildingElementProxy": (1, 1, 1), "IfcSpatialZone": (0, 1, 1), "IfcBuildingElement": (1, 1, 0), "IfcBuiltElement": (0, 0, 1),
             "IfcFoo": (0, 0, 0), "ifcwall": (0, 0, 0), "": (0, 0, 0)}
    for ent, tup in table.items():
        for sch in (0, 1, 2):
            case(k, "entity %r in schema %d" % (ent, sch), d=[1, sch], s=[ent], ws=["yes" if tup[sch] else "no"])


def gen_obj():
    k = "obj"
    scale = {"mm": Fraction(1, 1000), "cm": Fraction(1, 100), "m": Fraction(1), "in": Fraction(254, 10000), "ft": Fraction(3048, 10000)}
    pts = [(1.0, 2.0, 3.0), (0.0, 0.0, 0.0), (-4.5, 7.25, -0.125), (1000.0, 2000.0, 3000.0), (12.0, 36.0, 144.0)]
    for unit in ["mm", "cm", "m", "in", "ft", "yd", ""]:
        for yup in (1, 0):
            for p in pts[:3] if unit in ("yd", "") else pts:
                if unit not in scale:
                    case(k, "import %s yup %d %s" % (unit, yup, p), d=[0, yup, p[0], p[1], p[2]], s=[unit], w=[0.0])
                    case(k, "export %s yup %d %s" % (unit, yup, p), d=[1, yup, p[0], p[1], p[2]], s=[unit], w=[0.0])
                    continue
                s = float(scale[unit])
                f = [Fraction(v) * scale[unit] for v in p]
                if yup:
                    m = [f[0], -f[2], f[1]]
                else:
                    m = f
                case(k, "import %s yup %d %s" % (unit, yup, p), d=[0, yup, p[0], p[1], p[2]], s=[unit], w=[1.0] + [float(v) for v in m])
                # export: model point p in metres to the file
                q = [Fraction(v) / scale[unit] for v in p]
                if yup:
                    o = [q[0], q[2], -q[1]]
                else:
                    o = q
                case(k, "export %s yup %d %s" % (unit, yup, p), d=[1, yup, p[0], p[1], p[2]], s=[unit], w=[1.0] + [float(v) for v in o])


def build():
    gen_layers()
    gen_attrs()
    gen_faces()
    gen_pens()
    gen_penw()
    gen_texture()
    gen_format()
    gen_skins()
    gen_thermal()
    gen_stacks()
    gen_wallfp()
    gen_beam()
    gen_slabedge()
    gen_slabholes()
    gen_stairs()
    gen_winder()
    gen_box()
    gen_wallnet()
    gen_hosted()
    gen_grid()
    gen_guid()
    gen_zone()
    gen_obj()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--check", action="store_true")
    a = ap.parse_args()
    build()
    lines = ["// GENERATED by tools/xo/family_harness/gen_bimattribute.py: do not edit.", "#pragma once", "", "#include <string>", "#include <vector>", "", "namespace fam_bimattribute {", "",
             "struct Case {", "  const char* label;", "  std::vector<double> d;", "  std::vector<std::string> s;", "  std::vector<double> w;", "  std::vector<std::string> ws;", "};", ""]
    for key, cs in ROWS.items():
        lines.append("inline const std::vector<Case>& Rows_%s() {" % key)
        lines.append("  static const std::vector<Case> v = {")
        for label, d, s, w, ws in cs:
            lines.append("      {%s, {%s}, {%s}, {%s}, {%s}}," % (strlit(label), ", ".join(num(x) for x in d), ", ".join(strlit(x) for x in s), ", ".join(num(x) for x in w), ", ".join(strlit(x) for x in ws)))
        lines.append("  };")
        lines.append("  return v;")
        lines.append("}")
        lines.append("")
    lines.append("}  // namespace fam_bimattribute")
    text = "\n".join(lines) + "\n"
    if a.check:
        cur = open(OUT, encoding="utf-8").read() if os.path.exists(OUT) else ""
        if cur != text:
            print("differs")
            sys.exit(1)
        print("same")
        return
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    open(OUT, "w", encoding="utf-8", newline="\n").write(text)
    print("rows %d keys, cases %d" % (len(ROWS), sum(len(v) for v in ROWS.values())))


if __name__ == "__main__":
    main()
