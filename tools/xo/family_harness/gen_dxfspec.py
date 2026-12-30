#!/usr/bin/env python3
"""Oracle and table generator of the dxfspec family (python 3.9, standard library only).

Writes dino8-kernel/tests/extra/data/fam_dxfspec_data.h, dino8-kernel/tests/extra/fam_dxfspec_tests.cpp and
tools/xo/family_harness/dxfspec_rows.json. Expected values come from the independent Python models below (written from the public DXF
group layouts, the Julian day number and posix path arithmetic), never from the C++ under test. `--check` fails if a committed output differs.
"""
import json
import math
import os
import posixpath
import re
import sys
from datetime import datetime

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
DATA = os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_dxfspec_data.h")
TESTS = os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_dxfspec_tests.cpp")
ROWS = os.path.join(ROOT, "tools", "xo", "family_harness", "dxfspec_rows.json")

NUM_EXACT = 1e-300  # any positive tolerance below one unit in the last place makes the comparison numeric and exact
CASES = {}   # row key -> list of (label, group, tol, in, want, refuse)


def add(key, label, group, ins, want=None, refuse=False, tol=0.0):
    CASES.setdefault(key, []).append((label, group, tol, list(ins), list(want or []), refuse))


def g(code, value):
    return "%s=%s" % (code, value)


# ------------------------------------------------------------------------------------------------------------------ OBJECTS model
# Each type: ordered items. ('M', text) marker, ('F', code, kind) one group, ('R', code, kind) 0 or more, ('T', [(code, kind)..]) tuples 0 or more,
# ('X',) free groups 1..369 without 5, 100, 102, 105. Kinds: flag, handle, text, any, int16, int32, dbl, clone, chunk.
def is_int(s, lo, hi):
    return re.fullmatch(r"[+-]?\d+", s) is not None and lo <= int(s) <= hi


def val_ok(kind, v):
    if "\n" in v or "\r" in v:
        return False
    if kind == "flag":
        return v in ("0", "1")
    if kind == "handle":
        return re.fullmatch(r"[0-9A-Fa-f]{1,16}", v) is not None and int(v, 16) != 0
    if kind == "text":
        return v != ""
    if kind == "any":
        return True
    if kind == "int16":
        return is_int(v, -32768, 32767)
    if kind == "int32":
        return is_int(v, -2147483648, 2147483647)
    if kind == "int64":
        return is_int(v, -9223372036854775808, 9223372036854775807)
    if kind == "dbl":
        return re.fullmatch(r"[+-]?(\d+\.?\d*|\.\d+)([eE][+-]?\d+)?", v) is not None and math.isfinite(float(v))
    if kind == "clone":
        return is_int(v, 0, 5)
    if kind == "chunk":
        return len(v) % 2 == 0 and re.fullmatch(r"[0-9A-Fa-f]*", v) is not None
    raise ValueError(kind)


FREE_BAD = (5, 100, 102, 105)


def free_kind(code):
    if code in (330,) or 320 <= code <= 369:
        return "handle"
    if 10 <= code <= 59 or 110 <= code <= 149 or 210 <= code <= 239 or 460 <= code <= 469:
        return "dbl"
    if 60 <= code <= 79 or 170 <= code <= 179 or 270 <= code <= 289:
        return "int16"
    if 90 <= code <= 99:
        return "int32"
    if 160 <= code <= 169:
        return "int64"
    if 290 <= code <= 299:
        return "flag"
    if 310 <= code <= 319:
        return "chunk"
    return "any"


SPEC = {
    "GROUP": [("M", "AcDbGroup"), ("F", 300, "any"), ("F", 70, "flag"), ("F", 71, "flag"), ("R", 340, "handle")],
    "IDBUFFER": [("M", "AcDbIdBuffer"), ("R", 330, "handle")],
    "IMAGEDEF": [("M", "AcDbRasterImageDef"), ("F", 90, "int32"), ("F", 1, "text"), ("F", 10, "dbl"), ("F", 20, "dbl"), ("F", 11, "dbl"), ("F", 21, "dbl")],
    "IMAGEDEF_REACTOR": [("M", "AcDbRasterImageDefReactor"), ("F", 90, "int32"), ("F", 330, "handle")],
    "LAYER_FILTER": [("M", "AcDbFilter"), ("M", "AcDbLayerFilter"), ("R", 8, "text")],
    "LAYER_INDEX": [("M", "AcDbIndex"), ("F", 40, "dbl"), ("M", "AcDbLayerIndex"), ("T", [(8, "text"), (360, "handle"), (90, "int32")])],
    "LIGHTLIST": [("M", "AcDbLightList"), ("F", 90, "int32"), ("F", 90, "int32"), ("T", [(5, "handle"), (1, "text")])],
    "RASTERVARIABLES": [("M", "AcDbRasterVariables"), ("F", 90, "int32"), ("F", 70, "int16"), ("F", 71, "flag"), ("F", 72, "int16")],
    "SECTIONMANAGER": [("M", "AcDbSectionManager"), ("F", 70, "flag"), ("F", 90, "int32"), ("R", 330, "handle")],
    "SORTENTSTABLE": [("M", "AcDbSortentsTable"), ("F", 330, "handle"), ("T", [(331, "handle"), (5, "handle")])],
    "PDFDEFINITION": [("M", "AcDbUnderlayDefinition"), ("F", 1, "text"), ("F", 2, "any")],
    "DGNDEFINITION": [("M", "AcDbUnderlayDefinition"), ("F", 1, "text"), ("F", 2, "any")],
    "DWFDEFINITION": [("M", "AcDbUnderlayDefinition"), ("F", 1, "text"), ("F", 2, "any")],
    "VBA_PROJECT": [("M", "AcDbVbaProject"), ("F", 90, "int32"), ("R", 310, "chunk")],
    "WIPEOUTVARIABLES": [("M", "AcDbWipeoutVariables"), ("F", 90, "int32"), ("F", 70, "flag")],
    "XRECORD": [("M", "AcDbXrecord"), ("F", 280, "clone"), ("X",)],
}
COUNTED = {"LIGHTLIST": (1, 5, "n"), "SECTIONMANAGER": (1, 330, "n"), "VBA_PROJECT": (0, 310, "bytes")}


def obj_body(t, fields):
    """Model: the groups after the owner for the item list `fields` = [(code, value)], or None when the input must be refused."""
    out, at = [], 0
    for item in SPEC[t]:
        if item[0] == "M":
            out.append((100, item[1]))
        elif item[0] == "F":
            if at >= len(fields) or fields[at][0] != item[1] or not val_ok(item[2], fields[at][1]):
                return None
            out.append(fields[at])
            at += 1
        elif item[0] == "R":
            while at < len(fields) and fields[at][0] == item[1]:
                if not val_ok(item[2], fields[at][1]):
                    return None
                out.append(fields[at])
                at += 1
        elif item[0] == "T":
            cols = item[1]
            while at < len(fields) and fields[at][0] == cols[0][0]:
                if at + len(cols) > len(fields):
                    return None
                for i, (c, k) in enumerate(cols):
                    f = fields[at + i]
                    if f[0] != c or not val_ok(k, f[1]):
                        return None
                    out.append(f)
                at += len(cols)
        else:
            while at < len(fields) and 1 <= fields[at][0] <= 369 and fields[at][0] not in FREE_BAD:
                if not val_ok(free_kind(fields[at][0]), fields[at][1]):
                    return None
                out.append(fields[at])
                at += 1
    if at != len(fields):
        return None
    if t in COUNTED:
        idx, code, mode = COUNTED[t]
        declared = int(fields[idx][1])
        if declared < 0:
            return None
        got = sum(1 if mode == "n" else len(f[1]) // 2 for f in fields if f[0] == code)
        if got != declared:
            return None
    return out


def obj_record(t, handle, owner, reactors, fields):
    if not (val_ok("handle", handle) and val_ok("handle", owner) and all(val_ok("handle", r) for r in reactors)):
        return None
    body = obj_body(t, fields)
    if body is None:
        return None
    rec = [(0, t), (5, handle)]
    if reactors:
        rec += [(102, "{ACAD_REACTORS")] + [(330, r) for r in reactors] + [(102, "}")]
    rec += [(330, owner)] + body
    return rec


def lines(rec):
    return [g(c, v) for c, v in rec]


def obj_case(key, label, t, handle, owner, reactors, fields, literal=None):
    """A valid case: a build case and a parse case. `literal` is the record written out by hand from the layout (cross-checks the model)."""
    rec = obj_record(t, handle, owner, reactors, fields)
    assert rec is not None, (key, label)
    if literal is not None:
        assert lines(rec) == literal, (key, label, lines(rec), literal)
    ins = ["build", t, handle, owner, ",".join(reactors)] + [g(c, v) for c, v in fields]
    add(key, label + " (build)", 1, ins, lines(rec))
    add(key, label + " (parse)", 1, ["parse"] + lines(rec), [t, handle, owner, ",".join(reactors)] + [g(c, v) for c, v in fields])


def obj_refuse_build(key, label, t, handle, owner, reactors, fields):
    assert obj_record(t, handle, owner, reactors, fields) is None, (key, label)
    add(key, label + " (build)", 2, ["build", t, handle, owner, ",".join(reactors)] + [g(c, v) for c, v in fields], refuse=True)


def obj_refuse_parse(key, label, rec):
    add(key, label + " (parse)", 2, ["parse"] + [g(c, v) for c, v in rec], refuse=True)


def own_index(rec):
    return [i for i, (c, v) in enumerate(rec) if c == 330 and rec[i - 1][0] != 330 and rec[i - 1] != (102, "{ACAD_REACTORS")][0]


def refusals(key, t, handle, owner, reactors, fields, extra=()):
    """Automatic refusal cases made from one valid base case (build and parse sides)."""
    base = obj_record(t, handle, owner, reactors, fields)
    spec_kinds = {}
    for item in SPEC[t]:
        if item[0] in ("F", "R"):
            spec_kinds.setdefault(item[1], item[2])
        elif item[0] == "T":
            for c, k in item[1]:
                spec_kinds.setdefault(c, k)
    seen = set()
    for i, (c, v) in enumerate(fields):
        k = spec_kinds.get(c, free_kind(c) if t == "XRECORD" else "any")
        bad = {"flag": ["2", "-1", ""], "handle": ["0", "XY", ""], "text": ["", "a\nb", "a\rb"], "int16": ["32768", "x", " 5", "5 ", ""], "int32": ["2147483648", "x", " 5", "5 ", "99999999999999999999"],
               "dbl": ["x", "1e999", "", " 1", "1 ", "0x10", "0x1p3", "0X1", "-0x1.8"], "int64": ["9223372036854775808", "x", " 5"], "clone": ["6", "-1"], "chunk": ["ABC", "GG"], "any": ["a\nb", "a\rb"]}[k]
        if t == "XRECORD" and 290 <= c <= 299:
            bad = ["2", "-1", ""]
        if t == "XRECORD" and 160 <= c <= 169:
            bad = ["9223372036854775808", "x", " 5"]
        if t in COUNTED and c == (90 if t != "LIGHTLIST" else 90) and k == "int32":
            bad = ["-1", "x"]
        for b in bad:
            sig = (c, k, b, i if (c, k, b) in seen else -1)
            nf = list(fields)
            nf[i] = (c, b)
            if obj_body(t, nf) is None:
                obj_refuse_build(key, "%s: group %d value '%s' refused" % (t, c, b.encode("unicode_escape").decode()), t, handle, owner, reactors, nf)
            seen.add((c, k, b))
    # drop each distinct group once
    dropped = set()
    for i, (c, v) in enumerate(fields):
        if (c, ) in dropped:
            continue
        nf = fields[:i] + fields[i + 1:]
        if obj_body(t, nf) is None:
            obj_refuse_build(key, "%s: group %d missing" % (t, c), t, handle, owner, reactors, nf)
            dropped.add((c, ))
    obj_refuse_build(key, "%s: a stray trailing group 999 is refused" % t, t, handle, owner, reactors, fields + [(999, "x")])
    obj_refuse_build(key, "%s: a bad object handle is refused" % t, t, "0", owner, reactors, fields)
    obj_refuse_build(key, "%s: a bad owner handle is refused" % t, t, handle, "G", reactors, fields)
    if reactors:
        obj_refuse_build(key, "%s: a bad reactor handle is refused" % t, t, handle, owner, ["0"], fields)
    # parse side: wrong markers, missing marker, a stray group, bad head
    rec = list(base)
    for i, (c, v) in enumerate(rec):
        if c == 100:
            r2 = list(rec)
            r2[i] = (100, v + "X")
            obj_refuse_parse(key, "%s: marker %s misspelt" % (t, v), r2)
            r3 = rec[:i] + rec[i + 1:]
            obj_refuse_parse(key, "%s: marker %s missing" % (t, v), r3)
    obj_refuse_parse(key, "%s: a stray trailing group 999 is refused" % t, rec + [(999, "x")])
    if t in COUNTED:
        ci = [i for i, (c, v) in enumerate(rec) if c == fields[COUNTED[t][0]][0]]
        pos = ci[1] if t == "LIGHTLIST" else ci[0]
        for delta in (1, -1):
            r2 = list(rec)
            r2[pos] = (rec[pos][0], str(int(rec[pos][1]) + delta))
            obj_refuse_parse(key, "%s: count off by %+d" % (t, delta), r2)
    obj_refuse_parse(key, "%s: handle group missing" % t, [rec[0]] + rec[2:])
    obj_refuse_parse(key, "%s: only the type and the handle" % t, rec[:2])
    obj_refuse_parse(key, "%s: only the type, the handle and the owner" % t, [rec[0], rec[1], (330, rec[own_index(rec)][1])])
    obj_refuse_parse(key, "%s: no group at all" % t, [])
    obj_refuse_parse(key, "%s: only the type" % t, rec[:1])
    if reactors:
        obj_refuse_parse(key, "%s: the record ends inside the reactor block" % t, rec[:4])
        obj_refuse_parse(key, "%s: the reactor block is closed by another text" % t, [x if x != (102, "}") else (102, "}X") for x in rec])
        obj_refuse_parse(key, "%s: the reactor block is closed by another code" % t, [x if x != (102, "}") else (1000, "}") for x in rec])
    obj_refuse_parse(key, "%s: first group is not a type" % t, [(1, rec[0][1])] + rec[1:])
    r2 = list(rec)
    r2[1] = (5, "0")
    obj_refuse_parse(key, "%s: handle 0 is refused" % t, r2)
    r2 = list(rec)
    r2[0] = (0, t + "X")
    obj_refuse_parse(key, "%s: unknown type name" % t, r2)
    own = [i for i, (c, v) in enumerate(rec) if c == 330 and rec[i - 1][0] != 330 and rec[i - 1] != (102, "{ACAD_REACTORS")][0]
    obj_refuse_parse(key, "%s: owner group missing" % t, rec[:own] + rec[own + 1:])
    r2 = list(rec)
    r2[own] = (330, "0")
    obj_refuse_parse(key, "%s: owner handle 0 is refused" % t, r2)
    if reactors:
        r2 = [x for x in rec if x != (102, "}")]
        obj_refuse_parse(key, "%s: reactor block not closed" % t, r2)
        r2 = list(rec)
        r2[3] = (330, "0")
        obj_refuse_parse(key, "%s: bad reactor handle" % t, r2)
    for c, v in extra:
        pass


def pf_fields(c, v):
    return (c, v)


# ---------------------------------------------------------------------------------------------------------------------- object rows
def build_objects():
    # GROUP -------------------------------------------------------------------------------------------------------------------
    k = "dwg0191"
    obj_case(k, "three members", "GROUP", "1A", "D", [], [(300, "Frame parts"), (70, "0"), (71, "1"), (340, "2B"), (340, "2C"), (340, "2D")],
             ["0=GROUP", "5=1A", "330=D", "100=AcDbGroup", "300=Frame parts", "70=0", "71=1", "340=2B", "340=2C", "340=2D"])
    obj_case(k, "no members, unnamed and not selectable", "GROUP", "ff", "D", [], [(300, ""), (70, "1"), (71, "0")],
             ["0=GROUP", "5=ff", "330=D", "100=AcDbGroup", "300=", "70=1", "71=0"])
    obj_case(k, "with a reactor block", "GROUP", "10", "1", ["20", "21"], [(300, "x"), (70, "0"), (71, "0"), (340, "5")])
    obj_case(k, "member order is kept", "GROUP", "10", "1", [], [(300, "d"), (70, "0"), (71, "1"), (340, "9"), (340, "3"), (340, "7"), (340, "3")])
    refusals(k, "GROUP", "1A", "D", ["20"], [(300, "Frame parts"), (70, "0"), (71, "1"), (340, "2B"), (340, "2C")])
    obj_refuse_build(k, "GROUP: unnamed and selectable swapped", "GROUP", "1A", "D", [], [(300, "d"), (71, "1"), (70, "0")])
    # IDBUFFER ----------------------------------------------------------------------------------------------------------------
    k = "dwg0192"
    obj_case(k, "two references", "IDBUFFER", "3F", "2", [], [(330, "A1"), (330, "B2")],
             ["0=IDBUFFER", "5=3F", "330=2", "100=AcDbIdBuffer", "330=A1", "330=B2"])
    obj_case(k, "empty list", "IDBUFFER", "3F", "2", [], [], ["0=IDBUFFER", "5=3F", "330=2", "100=AcDbIdBuffer"])
    obj_case(k, "five references with a reactor", "IDBUFFER", "3F", "2", ["9"], [(330, h) for h in ("1", "2", "3", "4", "5")])
    refusals(k, "IDBUFFER", "3F", "2", ["9"], [(330, "A1"), (330, "B2")])
    # IMAGEDEF ----------------------------------------------------------------------------------------------------------------
    k = "dwg0193"
    obj_case(k, "plan.png with two image reactors", "IMAGEDEF", "7A", "7B", ["7C", "7D"],
             [(90, "0"), (1, "plan.png"), (10, "1024"), (20, "768"), (11, "0.0025"), (21, "0.0025")],
             ["0=IMAGEDEF", "5=7A", "102={ACAD_REACTORS", "330=7C", "330=7D", "102=}", "330=7B", "100=AcDbRasterImageDef", "90=0", "1=plan.png", "10=1024", "20=768",
              "11=0.0025", "21=0.0025"])
    obj_case(k, "numbers whose first character is 9, 0 or a point", "IMAGEDEF", "7A", "7B", [], [(90, "9"), (1, "x"), (10, "9"), (20, "9.5"), (11, "0.9"), (21, ".9")])
    obj_case(k, "no reactor", "IMAGEDEF", "7A", "7B", [], [(90, "0"), (1, "C:/maps/a b.tif"), (10, "1"), (20, "1"), (11, "1"), (21, "1")])
    obj_case(k, "negative and exponent numbers", "IMAGEDEF", "7A", "7B", [], [(90, "2"), (1, "x"), (10, "1.5e3"), (20, "-2"), (11, ".5"), (21, "+3.")])
    refusals(k, "IMAGEDEF", "7A", "7B", ["7C"], [(90, "0"), (1, "plan.png"), (10, "1024"), (20, "768"), (11, "0.0025"), (21, "0.0025")])
    # IMAGEDEF_REACTOR --------------------------------------------------------------------------------------------------------
    k = "dwg0194"
    obj_case(k, "one image entity", "IMAGEDEF_REACTOR", "8A", "7A", [], [(90, "2"), (330, "9C")],
             ["0=IMAGEDEF_REACTOR", "5=8A", "330=7A", "100=AcDbRasterImageDefReactor", "90=2", "330=9C"])
    obj_case(k, "class version 0 and a reactor", "IMAGEDEF_REACTOR", "8A", "7A", ["1"], [(90, "0"), (330, "FFFFFFFFFFFFFFFF")])
    refusals(k, "IMAGEDEF_REACTOR", "8A", "7A", [], [(90, "2"), (330, "9C")])
    # LAYER_FILTER ------------------------------------------------------------------------------------------------------------
    k = "dwg0195"
    obj_case(k, "three layers", "LAYER_FILTER", "40", "3", [], [(8, "WALLS"), (8, "DOORS"), (8, "0")],
             ["0=LAYER_FILTER", "5=40", "330=3", "100=AcDbFilter", "100=AcDbLayerFilter", "8=WALLS", "8=DOORS", "8=0"])
    obj_case(k, "empty filter", "LAYER_FILTER", "40", "3", [], [], ["0=LAYER_FILTER", "5=40", "330=3", "100=AcDbFilter", "100=AcDbLayerFilter"])
    obj_case(k, "layer names with spaces and the same name twice", "LAYER_FILTER", "40", "3", ["4"], [(8, "A B"), (8, "A B")])
    refusals(k, "LAYER_FILTER", "40", "3", ["4"], [(8, "WALLS"), (8, "DOORS")])
    # LAYER_INDEX -------------------------------------------------------------------------------------------------------------
    k = "dwg0196"
    obj_case(k, "two layers", "LAYER_INDEX", "50", "3", [], [(40, "2460000.5"), (8, "WALLS"), (360, "51"), (90, "12"), (8, "DOORS"), (360, "52"), (90, "0")],
             ["0=LAYER_INDEX", "5=50", "330=3", "100=AcDbIndex", "40=2460000.5", "100=AcDbLayerIndex", "8=WALLS", "360=51", "90=12", "8=DOORS", "360=52", "90=0"])
    obj_case(k, "no layer entries", "LAYER_INDEX", "50", "3", [], [(40, "0")], ["0=LAYER_INDEX", "5=50", "330=3", "100=AcDbIndex", "40=0", "100=AcDbLayerIndex"])
    obj_case(k, "one layer, reactor, large count", "LAYER_INDEX", "50", "3", ["7"], [(40, "2.5e6"), (8, "L"), (360, "A"), (90, "2147483647")])
    refusals(k, "LAYER_INDEX", "50", "3", ["7"], [(40, "2460000.5"), (8, "WALLS"), (360, "51"), (90, "12"), (8, "DOORS"), (360, "52"), (90, "0")])
    obj_refuse_build(k, "LAYER_INDEX: an entry without its count", "LAYER_INDEX", "50", "3", [], [(40, "1"), (8, "A"), (360, "5")])
    obj_refuse_build(k, "LAYER_INDEX: an entry with its groups in another order", "LAYER_INDEX", "50", "3", [], [(40, "1"), (8, "A"), (90, "1"), (360, "5")])
    # LIGHTLIST ---------------------------------------------------------------------------------------------------------------
    k = "dwg0197"
    obj_case(k, "two lights", "LIGHTLIST", "60", "3", [], [(90, "0"), (90, "2"), (5, "611"), (1, "Sun"), (5, "6A2"), (1, "Lamp 2")],
             ["0=LIGHTLIST", "5=60", "330=3", "100=AcDbLightList", "90=0", "90=2", "5=611", "1=Sun", "5=6A2", "1=Lamp 2"])
    obj_case(k, "no light", "LIGHTLIST", "60", "3", [], [(90, "1"), (90, "0")], ["0=LIGHTLIST", "5=60", "330=3", "100=AcDbLightList", "90=1", "90=0"])
    obj_case(k, "one light with a reactor", "LIGHTLIST", "60", "3", ["9"], [(90, "0"), (90, "1"), (5, "FF"), (1, "x")])
    refusals(k, "LIGHTLIST", "60", "3", ["9"], [(90, "0"), (90, "2"), (5, "611"), (1, "Sun"), (5, "6A2"), (1, "Lamp 2")])
    obj_refuse_build(k, "LIGHTLIST: count 3 for two lights", "LIGHTLIST", "60", "3", [], [(90, "0"), (90, "3"), (5, "611"), (1, "Sun"), (5, "6A2"), (1, "L")])
    obj_refuse_build(k, "LIGHTLIST: count 1 for two lights", "LIGHTLIST", "60", "3", [], [(90, "0"), (90, "1"), (5, "611"), (1, "Sun"), (5, "6A2"), (1, "L")])
    obj_refuse_build(k, "LIGHTLIST: count 1 for no light", "LIGHTLIST", "60", "3", [], [(90, "0"), (90, "1")])
    # RASTERVARIABLES ---------------------------------------------------------------------------------------------------------
    k = "dwg0201"
    obj_case(k, "frame on, high quality, units 3", "RASTERVARIABLES", "70", "71", [], [(90, "0"), (70, "1"), (71, "1"), (72, "3")],
             ["0=RASTERVARIABLES", "5=70", "330=71", "100=AcDbRasterVariables", "90=0", "70=1", "71=1", "72=3"])
    obj_case(k, "frame off, draft quality, units 0", "RASTERVARIABLES", "70", "71", [], [(90, "0"), (70, "0"), (71, "0"), (72, "0")])
    obj_case(k, "extreme 16-bit values and a reactor", "RASTERVARIABLES", "70", "71", ["1"], [(90, "-5"), (70, "32767"), (71, "1"), (72, "-32768")])
    refusals(k, "RASTERVARIABLES", "70", "71", ["1"], [(90, "0"), (70, "1"), (71, "1"), (72, "3")])
    obj_refuse_build(k, "RASTERVARIABLES: frame beyond 16 bits", "RASTERVARIABLES", "70", "71", [], [(90, "0"), (70, "32768"), (71, "1"), (72, "3")])
    obj_refuse_build(k, "RASTERVARIABLES: frame below 16 bits", "RASTERVARIABLES", "70", "71", [], [(90, "0"), (70, "-32769"), (71, "1"), (72, "3")])
    obj_refuse_build(k, "RASTERVARIABLES: units beyond 16 bits", "RASTERVARIABLES", "70", "71", [], [(90, "0"), (70, "1"), (71, "1"), (72, "32768")])
    # SECTIONMANAGER ----------------------------------------------------------------------------------------------------------
    k = "dwg0209"
    obj_case(k, "two sections", "SECTIONMANAGER", "80", "3", [], [(70, "1"), (90, "2"), (330, "811"), (330, "8A2")],
             ["0=SECTIONMANAGER", "5=80", "330=3", "100=AcDbSectionManager", "70=1", "90=2", "330=811", "330=8A2"])
    obj_case(k, "no section", "SECTIONMANAGER", "80", "3", [], [(70, "0"), (90, "0")], ["0=SECTIONMANAGER", "5=80", "330=3", "100=AcDbSectionManager", "70=0", "90=0"])
    obj_case(k, "one section with a reactor", "SECTIONMANAGER", "80", "3", ["4"], [(70, "0"), (90, "1"), (330, "81")])
    refusals(k, "SECTIONMANAGER", "80", "3", ["4"], [(70, "1"), (90, "2"), (330, "811"), (330, "8A2")])
    obj_refuse_build(k, "SECTIONMANAGER: count 3 for two sections", "SECTIONMANAGER", "80", "3", [], [(70, "1"), (90, "3"), (330, "811"), (330, "8A2")])
    obj_refuse_build(k, "SECTIONMANAGER: count 1 for two sections", "SECTIONMANAGER", "80", "3", [], [(70, "1"), (90, "1"), (330, "811"), (330, "8A2")])
    obj_refuse_build(k, "SECTIONMANAGER: count 1 for none", "SECTIONMANAGER", "80", "3", [], [(70, "1"), (90, "1")])
    obj_refuse_build(k, "SECTIONMANAGER: negative count", "SECTIONMANAGER", "80", "3", [], [(70, "1"), (90, "-1")])
    # SORTENTSTABLE -----------------------------------------------------------------------------------------------------------
    k = "dwg0213"
    obj_case(k, "two entries in model space", "SORTENTSTABLE", "90", "3", [], [(330, "1F"), (331, "A1"), (5, "B1"), (331, "A2"), (5, "B0")],
             ["0=SORTENTSTABLE", "5=90", "330=3", "100=AcDbSortentsTable", "330=1F", "331=A1", "5=B1", "331=A2", "5=B0"])
    obj_case(k, "no entry", "SORTENTSTABLE", "90", "3", [], [(330, "1F")], ["0=SORTENTSTABLE", "5=90", "330=3", "100=AcDbSortentsTable", "330=1F"])
    obj_case(k, "paper space with a reactor, repeated entity", "SORTENTSTABLE", "90", "3", ["8"], [(330, "1E"), (331, "A1"), (5, "1"), (331, "A1"), (5, "2")])
    refusals(k, "SORTENTSTABLE", "90", "3", ["8"], [(330, "1F"), (331, "A1"), (5, "B1"), (331, "A2"), (5, "B0")])
    obj_refuse_build(k, "SORTENTSTABLE: an entity reference without its sort handle", "SORTENTSTABLE", "90", "3", [], [(330, "1F"), (331, "A1")])
    obj_refuse_build(k, "SORTENTSTABLE: sort handle before the entity", "SORTENTSTABLE", "90", "3", [], [(330, "1F"), (5, "B1"), (331, "A1")])
    # underlay definitions ----------------------------------------------------------------------------------------------------
    k = "dwg0218"
    for t, path, name in (("PDFDEFINITION", "C:/refs/site.pdf", "2"), ("DGNDEFINITION", "../plans/a.dgn", "Default"), ("DWFDEFINITION", "x.dwf", "Sheet 1")):
        obj_case(k, t + " with path and name", t, "A0", "3", [], [(1, path), (2, name)],
                 ["0=" + t, "5=A0", "330=3", "100=AcDbUnderlayDefinition", "1=" + path, "2=" + name])
    obj_case(k, "empty name is kept", "PDFDEFINITION", "A0", "3", ["5"], [(1, "p.pdf"), (2, "")])
    refusals(k, "PDFDEFINITION", "A0", "3", ["5"], [(1, "p.pdf"), (2, "1")])
    refusals(k, "DWFDEFINITION", "A0", "3", [], [(1, "p.dwf"), (2, "1")])
    # VBA_PROJECT -------------------------------------------------------------------------------------------------------------
    k = "dwg0219"
    obj_case(k, "two chunks of 4 and 2 bytes", "VBA_PROJECT", "B0", "3", [], [(90, "6"), (310, "DEADBEEF"), (310, "0a1B")],
             ["0=VBA_PROJECT", "5=B0", "330=3", "100=AcDbVbaProject", "90=6", "310=DEADBEEF", "310=0a1B"])
    obj_case(k, "empty project", "VBA_PROJECT", "B0", "3", [], [(90, "0")], ["0=VBA_PROJECT", "5=B0", "330=3", "100=AcDbVbaProject", "90=0"])
    obj_case(k, "one chunk and a reactor", "VBA_PROJECT", "B0", "3", ["1"], [(90, "1"), (310, "FF")])
    refusals(k, "VBA_PROJECT", "B0", "3", ["1"], [(90, "6"), (310, "DEADBEEF"), (310, "0a1B")])
    obj_refuse_build(k, "VBA_PROJECT: length 7 for 6 bytes", "VBA_PROJECT", "B0", "3", [], [(90, "7"), (310, "DEADBEEF"), (310, "0a1B")])
    obj_refuse_build(k, "VBA_PROJECT: length 5 for 6 bytes", "VBA_PROJECT", "B0", "3", [], [(90, "5"), (310, "DEADBEEF"), (310, "0a1B")])
    obj_refuse_build(k, "VBA_PROJECT: length 1 for no chunk", "VBA_PROJECT", "B0", "3", [], [(90, "1")])
    # WIPEOUTVARIABLES --------------------------------------------------------------------------------------------------------
    k = "dwg0221"
    obj_case(k, "frame shown", "WIPEOUTVARIABLES", "C0", "3", [], [(90, "0"), (70, "1")], ["0=WIPEOUTVARIABLES", "5=C0", "330=3", "100=AcDbWipeoutVariables", "90=0", "70=1"])
    obj_case(k, "frame hidden", "WIPEOUTVARIABLES", "C0", "3", [], [(90, "0"), (70, "0")])
    obj_case(k, "class version 7 and a reactor", "WIPEOUTVARIABLES", "C0", "3", ["2"], [(90, "7"), (70, "1")])
    refusals(k, "WIPEOUTVARIABLES", "C0", "3", ["2"], [(90, "0"), (70, "1")])
    obj_refuse_build(k, "WIPEOUTVARIABLES: version and frame swapped", "WIPEOUTVARIABLES", "C0", "3", [], [(70, "1"), (90, "0")])
    # XRECORD -----------------------------------------------------------------------------------------------------------------
    k = "dwg0222"
    obj_case(k, "mixed data in order", "XRECORD", "D0", "3", [], [(280, "1"), (1, "text"), (40, "1.5"), (70, "3"), (90, "100000"), (330, "1F"), (1, "again"), (290, "1")],
             ["0=XRECORD", "5=D0", "330=3", "100=AcDbXrecord", "280=1", "1=text", "40=1.5", "70=3", "90=100000", "330=1F", "1=again", "290=1"])
    obj_case(k, "no data", "XRECORD", "D0", "3", [], [(280, "0")], ["0=XRECORD", "5=D0", "330=3", "100=AcDbXrecord", "280=0"])
    obj_case(k, "lowest and highest data code, cloning flag 5", "XRECORD", "D0", "3", ["9"], [(280, "5"), (369, "A"), (1, ""), (369, "B")])
    obj_case(k, "data codes in descending order", "XRECORD", "D0", "3", [], [(280, "2")] + [(c, v) for c, v in ((300, "s"), (210, "0.5"), (170, "-7"), (62, "256"), (10, "0"), (4, "x"))])
    obj_case(k, "a long run of repeated groups", "XRECORD", "D0", "3", [], [(280, "3")] + [(1, "line %d" % i) for i in range(40)])
    obj_case(k, "16-bit boundaries", "XRECORD", "D0", "3", [], [(280, "4"), (70, "32767"), (70, "-32768"), (90, "2147483647"), (90, "-2147483648")])
    obj_case(k, "chunk data", "XRECORD", "D0", "3", [], [(280, "1"), (310, "00FF"), (310, "")])
    obj_case(k, "numbers with signs and the largest 64-bit values", "XRECORD", "D0", "3", [], [(280, "0"), (70, "+7"), (70, "9"), (70, "0"), (160, "9223372036854775807"), (160, "-9223372036854775808"), (290, "0"), (290, "1"), (319, "0A"), (320, "2A")])
    refusals(k, "XRECORD", "D0", "3", ["9"], [(280, "1"), (1, "text"), (40, "1.5"), (70, "3"), (90, "5"), (160, "7"), (290, "1"), (310, "00FF"), (319, "0A"), (320, "2A"), (330, "1F"), (369, "B")])
    for code in (10, 40, 110, 210, 460):
        for hv in ("0x10", "0x1p3", "0X1"):
            obj_refuse_build(k, "XRECORD: real group %d with the text %s is refused" % (code, hv), "XRECORD", "D0", "3", [], [(280, "1"), (code, hv)])
    obj_refuse_build(k, "XRECORD: 64-bit data past the largest value", "XRECORD", "D0", "3", [], [(280, "1"), (160, "9223372036854775808")])
    add(k, "XRECORD: 64-bit data at the lowest value, after an overflow", 2, ["build", "XRECORD", "D0", "3", "", "280=1", "160=-9223372036854775808"],
        ["0=XRECORD", "5=D0", "330=3", "100=AcDbXrecord", "280=1", "160=-9223372036854775808"])
    add(k, "XRECORD: 64-bit data at the largest value", 2, ["build", "XRECORD", "D0", "3", "", "280=1", "160=9223372036854775807"],
        ["0=XRECORD", "5=D0", "330=3", "100=AcDbXrecord", "280=1", "160=9223372036854775807"])
    for code in (5, 100, 102, 105):
        obj_refuse_build(k, "XRECORD: data group %d is refused" % code, "XRECORD", "D0", "3", [], [(280, "1"), (code, "1F" if code == 5 else "x")])
    obj_refuse_build(k, "XRECORD: data code 370 is out of range", "XRECORD", "D0", "3", [], [(280, "1"), (370, "1")])
    obj_refuse_build(k, "XRECORD: data code 0 is out of range", "XRECORD", "D0", "3", [], [(280, "1"), (0, "x")])
    obj_refuse_build(k, "XRECORD: int16 data past 32767", "XRECORD", "D0", "3", [], [(280, "1"), (70, "32768")])
    obj_refuse_build(k, "XRECORD: int16 data below -32768", "XRECORD", "D0", "3", [], [(280, "1"), (70, "-32769")])
    obj_refuse_build(k, "XRECORD: int32 data past 2147483647", "XRECORD", "D0", "3", [], [(280, "1"), (90, "2147483648")])
    obj_refuse_build(k, "XRECORD: int32 data below -2147483648", "XRECORD", "D0", "3", [], [(280, "1"), (90, "-2147483649")])
    obj_refuse_build(k, "XRECORD: cloning flag 6", "XRECORD", "D0", "3", [], [(280, "6")])
    obj_refuse_build(k, "XRECORD: cloning flag -1", "XRECORD", "D0", "3", [], [(280, "-1")])


# ------------------------------------------------------------------------------------------------------------------ CLASSES / HEADER
def cls_lines(c):
    return ["0=CLASS", "1=" + c[0], "2=" + c[1], "3=" + c[2], "90=" + str(c[3]), "91=" + str(c[4]), "280=" + str(c[5]), "281=" + str(c[6])]


def cls_ok(c):
    return c[0] != "" and c[1] != "" and 0 <= c[3] <= 2147483647 and 0 <= c[4] <= 2147483647 and c[5] in (0, 1) and c[6] in (0, 1)


def build_classes():
    ex = [("ACME_WIDGET", "AcmeWidget", "Acme Objects", 4095, 3, 0, 1), ("ACME_STYLE", "AcmeStyle", "Acme Objects", 0, 0, 1, 0),
          ("X", "Y", "", 2147483647, 2147483647, 1, 1)]
    flat = lambda c: [c[0], c[1], c[2], str(c[3]), str(c[4]), str(c[5]), str(c[6])]
    for key in ("dwg0106", "dwg0107"):
        for c in ex:
            add(key, "build %s" % c[0], 1, ["build"] + flat(c), cls_lines(c))
            add(key, "parse %s" % c[0], 1, ["parse"] + cls_lines(c), flat(c))
    key = "dwg0107"
    base = ex[0]
    for i, (what, val) in enumerate((("name", ""), ("C++ name", ""), ("proxy flags -1", "-1"), ("proxy flags 2147483648", "2147483648"), ("count -1", "-1"),
                                     ("count 2147483648", "2147483648"), ("was-proxy 2", "2"), ("is-entity 2", "2"), ("was-proxy -1", "-1"), ("is-entity -1", "-1"))):
        f = flat(base)
        idx = {"name": 0, "C++ name": 1, "proxy flags -1": 3, "proxy flags 2147483648": 3, "count -1": 4, "count 2147483648": 4, "was-proxy 2": 5, "is-entity 2": 6,
               "was-proxy -1": 5, "is-entity -1": 6}[what]
        f[idx] = val
        add(key, "build refuses %s" % what, 2, ["build"] + f, refuse=True)
    L = cls_lines(base)
    add(key, "parse: group 90 missing", 2, ["parse"] + L[:4] + L[5:], refuse=True)
    add(key, "parse: group 281 missing", 2, ["parse"] + L[:7], refuse=True)
    add(key, "parse: 90 and 91 swapped", 2, ["parse"] + L[:4] + [L[5], L[4]] + L[6:], refuse=True)
    add(key, "parse: 280 and 281 swapped", 2, ["parse"] + L[:6] + [L[7], L[6]], refuse=True)
    add(key, "parse: a stray trailing group", 2, ["parse"] + L + ["999=x"], refuse=True)
    add(key, "parse: first group is not code 0", 2, ["parse", "1=CLASS"] + L[1:], refuse=True)
    add(key, "parse: last group has another code", 2, ["parse"] + L[:7] + ["282=1"], refuse=True)
    add(key, "parse: seven groups", 2, ["parse"] + L[:7], refuse=True)
    add(key, "parse: nine groups", 2, ["parse"] + L + ["281=1"], refuse=True)
    add(key, "parse: other record type", 2, ["parse", "0=CLASSX"] + L[1:], refuse=True)
    add(key, "parse: empty record name", 2, ["parse", L[0], "1="] + L[2:], refuse=True)
    add(key, "parse: empty C++ name", 2, ["parse", L[0], L[1], "2="] + L[3:], refuse=True)
    add(key, "parse: flag 2", 2, ["parse"] + L[:6] + ["280=2", L[7]], refuse=True)
    add(key, "parse: is-entity 2", 2, ["parse"] + L[:7] + ["281=2"], refuse=True)
    add(key, "parse: proxy flags 'x'", 2, ["parse"] + L[:4] + ["90=x"] + L[5:], refuse=True)
    add(key, "parse: negative count", 2, ["parse"] + L[:5] + ["91=-1"] + L[6:], refuse=True)
    # sections
    key = "dwg0106"
    sec = lambda ver, cs: ["section_build", ver] + ["\t".join(flat(c)) for c in cs]
    allg = [l for c in ex for l in cls_lines(c)]
    for ver in ("AC1012", "AC1015", "AC1018", "AC1021", "AC1024", "AC1027", "AC1032"):
        add(key, "section build for " + ver, 1, sec(ver, ex), allg)
    add(key, "section build, no classes", 1, sec("AC1015", []), [])
    add(key, "section parse, three classes", 1, ["section_parse"] + allg, ["\t".join(flat(c)) for c in ex])
    add(key, "section parse, none", 1, ["section_parse"], [])
    add(key, "section round trip keeps the order", 1, ["section_parse"] + [l for c in reversed(ex) for l in cls_lines(c)], ["\t".join(flat(c)) for c in reversed(ex)])
    add(key, "release 12 has no CLASSES section", 2, sec("AC1009", ex), refuse=True)
    add(key, "an unknown release is refused", 2, sec("AC1013", ex), refuse=True)
    add(key, "a class declared twice is refused (build)", 2, sec("AC1015", [ex[0], ex[1], ex[0]]), refuse=True)
    add(key, "a class declared twice is refused (parse)", 2, ["section_parse"] + cls_lines(ex[0]) + cls_lines(ex[1]) + cls_lines(ex[0]), refuse=True)
    add(key, "two classes that differ only in case are two classes", 1, sec("AC1015", [("a", "A", "", 0, 0, 0, 0), ("A", "A", "", 0, 0, 0, 0)]),
        cls_lines(("a", "A", "", 0, 0, 0, 0)) + cls_lines(("A", "A", "", 0, 0, 0, 0)))
    add(key, "a bad class in a section is refused (build)", 2, sec("AC1015", [ex[0], ("", "Y", "", 0, 0, 0, 0)]), refuse=True)
    add(key, "a group before the first record is refused", 2, ["section_parse", "999=x"] + cls_lines(ex[0]), refuse=True)
    add(key, "a HEADER section is not the classes", 2, ["section_parse_as", "HEADER"] + cls_lines(ex[0]), refuse=True)
    add(key, "a section named CLASSES is parsed", 1, ["section_parse_as", "CLASSES"] + cls_lines(ex[0]), ["\t".join(flat(ex[0]))])
    add(key, "a bad class in a section is refused (parse)", 2, ["section_parse"] + cls_lines(ex[0]) + cls_lines(ex[1])[:5], refuse=True)


VARS = [("$ACADVER", [1], ["AC1015"]), ("$HANDSEED", [5], ["2A"]), ("$INSUNITS", [70], ["4"]), ("$MEASUREMENT", [70], ["1"]), ("$LTSCALE", [40], ["1.5"]),
        ("$DIMSTYLE", [2], ["Standard"]), ("$CLAYER", [8], ["WALLS"]), ("$EXTMIN", [10, 20, 30], ["-1.5", "0", "2"]), ("$EXTMAX", [10, 20, 30], ["100", "50.25", "10"]),
        ("$LIMMIN", [10, 20], ["0", "0"]), ("$LIMMAX", [10, 20], ["420", "297"]), ("$UCSORG", [10, 20, 30], ["1", "2", "3"]), ("$TDCREATE", [40], ["2460000.5"]),
        ("$TDUCREATE", [40], ["2460000.25"]), ("$TDUPDATE", [40], ["2460001.5"]), ("$TDUUPDATE", [40], ["2460001.25"]), ("$TDINDWG", [40], ["0.0416666667"]),
        ("$TDUSRTIMER", [40], ["0.5"]), ("$FINGERPRINTGUID", [2], ["{1A2B3C4D-5E6F-7081-92a3-B4C5D6E7F801}"]), ("$VERSIONGUID", [2], ["{00000000-0000-0000-0000-000000000000}"])]


def hdr_groups(name, codes, vals):
    return ["9=" + name] + ["%d=%s" % (c, v) for c, v in zip(codes, vals)]


def build_header():
    key = "dwg0104"
    allg = []
    for name, codes, vals in VARS:
        gl = hdr_groups(name, codes, vals)
        allg += gl
        add(key, "%s with its documented group codes (build)" % name, 1, ["build"] + gl, gl)
        add(key, "%s with its documented group codes (parse)" % name, 1, ["parse"] + gl, gl)
        bad = list(gl)
        c0, v0 = bad[1].split("=", 1)
        bad[1] = "%d=%s" % (int(c0) + 1, v0)
        add(key, "%s with a wrong group code is refused (build)" % name, 2, ["build"] + bad, refuse=True)
        add(key, "%s with a wrong group code is refused (parse)" % name, 2, ["parse"] + bad, refuse=True)
        if len(codes) > 1:
            add(key, "%s with one value group fewer is refused" % name, 2, ["build"] + gl[:-1], refuse=True)
        add(key, "%s with one value group more is refused" % name, 2, ["build"] + gl + ["999=x"], refuse=True)
        if len(codes) > 1:
            sw = list(gl)
            sw[1], sw[2] = gl[2], gl[1]
            add(key, "%s with its value groups swapped is refused" % name, 2, ["parse"] + sw, refuse=True)
    add(key, "the whole header in one section keeps the order (build)", 1, ["build"] + allg, allg)
    add(key, "the whole header in one section keeps the order (parse)", 1, ["parse"] + allg, allg)
    rev = []
    for name, codes, vals in reversed(VARS):
        rev += hdr_groups(name, codes, vals)
    add(key, "reverse order is kept", 1, ["build"] + rev, rev)
    add(key, "empty header", 1, ["build"], [])
    add(key, "empty header (parse)", 1, ["parse"], [])
    u = ["9=$MYVAR", "1=abc", "70=5", "40=2.5"]
    add(key, "unknown variable keeps its groups (build)", 1, ["build"] + u, u)
    add(key, "unknown variable keeps its groups (parse)", 1, ["parse"] + u, u)
    add(key, "a two-character name is a name", 1, ["build", "9=$A", "1=x"], ["9=$A", "1=x"])
    add(key, "a three-character name is a name", 1, ["build", "9=$AB", "1=x"], ["9=$AB", "1=x"])
    add(key, "unknown variable with a bad value for its code", 2, ["build", "9=$MYVAR", "70=abc"], refuse=True)
    add(key, "unknown variable with code 1072", 2, ["build", "9=$MYVAR", "1072=1"], refuse=True)
    add(key, "unknown variable with code 1071", 1, ["build", "9=$MYVAR", "1071=7"], ["9=$MYVAR", "1071=7"])
    add(key, "unknown variable with code 0", 2, ["build", "9=$MYVAR", "0=1"], refuse=True)
    add(key, "unknown variable with code 1", 1, ["build", "9=$MYVAR", "1=a"], ["9=$MYVAR", "1=a"])
    add(key, "unknown variable with a double value", 1, ["build", "9=$MYVAR", "40=-0.5e2"], ["9=$MYVAR", "40=-0.5e2"])
    add(key, "unknown variable with a non-finite double", 2, ["build", "9=$MYVAR", "40=1e999"], refuse=True)
    add(key, "a group 9 among the values is refused", 2, ["build_raw", "$MYVAR", "1=a", "9=b"], refuse=True)
    add(key, "the same groups without group 9 are accepted", 1, ["build_raw", "$MYVAR", "1=a", "1=b"], ["9=$MYVAR", "1=a", "1=b"])
    add(key, "a CLASSES section is not a header", 2, ["parse_as", "CLASSES", "9=$LTSCALE", "40=1"], refuse=True)
    add(key, "a section named HEADER is parsed", 1, ["parse_as", "HEADER", "9=$LTSCALE", "40=1"], ["9=$LTSCALE", "40=1"])
    add(key, "a variable without values", 2, ["build", "9=$LTSCALE"], refuse=True)
    add(key, "a variable without values (parse)", 2, ["parse", "9=$LTSCALE", "9=$INSUNITS", "70=1"], refuse=True)
    add(key, "a name without the dollar sign", 2, ["build", "9=LTSCALE", "40=1"], refuse=True)
    add(key, "a name that is only the dollar sign", 2, ["build", "9=$", "40=1"], refuse=True)
    add(key, "a variable twice (build)", 2, ["build", "9=$LTSCALE", "40=1", "9=$LTSCALE", "40=2"], refuse=True)
    add(key, "a variable twice (parse)", 2, ["parse", "9=$LTSCALE", "40=1", "9=$LTSCALE", "40=2"], refuse=True)
    add(key, "a value group before the first name", 2, ["parse", "40=1", "9=$LTSCALE", "40=1"], refuse=True)
    add(key, "unknown release in $ACADVER", 2, ["build", "9=$ACADVER", "1=AC1013"], refuse=True)
    for ver in ("AC1009", "AC1012", "AC1014", "AC1015", "AC1018", "AC1021", "AC1024", "AC1027", "AC1032"):
        add(key, "$ACADVER " + ver, 1, ["build", "9=$ACADVER", "1=" + ver], ["9=$ACADVER", "1=" + ver])
    add(key, "$HANDSEED 0 is refused", 2, ["build", "9=$HANDSEED", "5=0"], refuse=True)
    add(key, "$HANDSEED not hexadecimal is refused", 2, ["build", "9=$HANDSEED", "5=xyz"], refuse=True)
    add(key, "$HANDSEED of 16 digits", 1, ["build", "9=$HANDSEED", "5=FFFFFFFFFFFFFFFF"], ["9=$HANDSEED", "5=FFFFFFFFFFFFFFFF"])
    add(key, "$HANDSEED of 17 digits is refused", 2, ["build", "9=$HANDSEED", "5=10000000000000000"], refuse=True)
    add(key, "$INSUNITS beyond 16 bits", 2, ["build", "9=$INSUNITS", "70=32768"], refuse=True)
    add(key, "$INSUNITS not a number", 2, ["build", "9=$INSUNITS", "70=m"], refuse=True)
    add(key, "$LTSCALE not a number", 2, ["build", "9=$LTSCALE", "40=big"], refuse=True)
    add(key, "$EXTMIN with a non-finite coordinate", 2, ["build", "9=$EXTMIN", "10=1", "20=1e999", "30=0"], refuse=True)
    add(key, "$LIMMIN with three coordinates", 2, ["build", "9=$LIMMIN", "10=0", "20=0", "30=0"], refuse=True)
    add(key, "$EXTMIN with two coordinates", 2, ["build", "9=$EXTMIN", "10=0", "20=0"], refuse=True)
    for hv in ("0x10", "0x1p3", "0X1", "+0x1", "1p3"):
        add(key, "$LTSCALE with the text %s is refused" % hv, 2, ["build", "9=$LTSCALE", "40=" + hv], refuse=True)
        add(key, "$TDCREATE with the text %s is refused (parse)" % hv, 2, ["parse", "9=$TDCREATE", "40=" + hv], refuse=True)
        add(key, "$EXTMIN with the text %s in x is refused" % hv, 2, ["build", "9=$EXTMIN", "10=" + hv, "20=0", "30=0"], refuse=True)
        add(key, "unknown variable with the double text %s is refused" % hv, 2, ["build", "9=$MYVAR", "40=" + hv], refuse=True)
    add(key, "$EXTMIN with a leading blank in a number", 2, ["build", "9=$EXTMIN", "10= 1", "20=0", "30=0"], refuse=True)

    key = "dwg0104"
    ranges = [(0, 9, "string"), (10, 59, "double"), (60, 79, "int16"), (90, 99, "int32"), (100, 102, "string"), (105, 105, "string"), (110, 149, "double"), (160, 169, "int64"),
              (170, 179, "int16"), (210, 239, "double"), (270, 289, "int16"), (290, 299, "bool"), (300, 309, "string"), (310, 319, "chunk"), (320, 369, "string"), (370, 389, "int16"),
              (390, 399, "string"), (400, 409, "int16"), (410, 419, "string"), (420, 429, "int32"), (430, 439, "string"), (440, 459, "int32"), (460, 469, "double"), (470, 481, "string"),
              (999, 999, "string"), (1000, 1009, "string"), (1010, 1059, "double"), (1060, 1070, "int16"), (1071, 1071, "int32")]
    for code in range(-2, 1076):
        want = "undefined"
        for lo, hi, kind in ranges:
            if lo <= code <= hi:
                want = kind
        add(key, "value type of group code %d" % code, 1, ["kind", str(code)], [want])
    key = "dwg0029"
    G = "{1A2B3C4D-5E6F-7081-92a3-B4C5D6E7F801}"
    for name in ("$FINGERPRINTGUID", "$VERSIONGUID"):
        for lab, val in (("mixed case digits", G), ("all zero", "{00000000-0000-0000-0000-000000000000}"), ("all F", "{FFFFFFFF-FFFF-FFFF-FFFF-FFFFFFFFFFFF}")):
            add(key, "%s %s (build)" % (name, lab), 1, ["build", "9=" + name, "2=" + val], ["9=" + name, "2=" + val])
            add(key, "%s %s (parse)" % (name, lab), 1, ["parse", "9=" + name, "2=" + val], ["9=" + name, "2=" + val])
    # every position of the GUID text broken once
    for i in range(38):
        ch = G[i]
        if i in (0, 37):
            bad = G[:i] + ("(" if i == 0 else ")") + G[i + 1:]
        elif ch == "-":
            bad = G[:i] + "0" + G[i + 1:]
        else:
            bad = G[:i] + "G" + G[i + 1:]
        add(key, "GUID with position %d broken is refused" % i, 2, ["build", "9=$FINGERPRINTGUID", "2=" + bad], refuse=True)
    for lab, val in (("lower-case f and a", "{ffffffff-aaaa-ffff-aaaa-ffffffffaaaa}"), ("upper-case F and A", "{FFFFFFFF-AAAA-FFFF-AAAA-FFFFFFFFAAAA}"), ("digits 0 and 9", "{00000000-9999-0000-9999-000000009999}")):
        add(key, "GUID with " + lab, 1, ["build", "9=$VERSIONGUID", "2=" + val], ["9=$VERSIONGUID", "2=" + val])
    for lab, ch in (("g", "g"), ("G", "G"), ("slash (before 0)", "/"), ("colon (after 9)", ":"), ("at sign (before A)", "@"), ("backtick (before a)", "`"), ("left brace", "{")):
        add(key, "GUID with %s in a digit place is refused" % lab, 2, ["build", "9=$VERSIONGUID", "2={0000000" + ch + "-0000-0000-0000-000000000000}"], refuse=True)
    add(key, "GUID one character short", 2, ["build", "9=$VERSIONGUID", "2=" + G[:-2] + "}"], refuse=True)
    add(key, "GUID one character long", 2, ["build", "9=$VERSIONGUID", "2=" + G[:-1] + "0}"], refuse=True)
    add(key, "GUID without braces", 2, ["build", "9=$VERSIONGUID", "2=" + G[1:-1]], refuse=True)
    add(key, "GUID empty", 2, ["build", "9=$VERSIONGUID", "2="], refuse=True)
    add(key, "GUID malformed on parse", 2, ["parse", "9=$VERSIONGUID", "2=" + G[:-2] + "}"], refuse=True)
    # Julian dates
    def jd(y, mo, d, h, mi, s):
        return (datetime(y, mo, d) - datetime(1970, 1, 1)).days + 2440587.5 + (h * 3600 + mi * 60 + s) / 86400.0

    def fmt(x):
        return repr(float(x))
    for (y, mo, d, h, mi, s) in ((2000, 1, 1, 12, 0, 0), (1970, 1, 1, 0, 0, 0), (1858, 11, 17, 0, 0, 0), (1, 1, 1, 0, 0, 0), (9999, 12, 31, 23, 59, 59),
                                 (2024, 2, 29, 18, 30, 15), (1900, 3, 1, 0, 0, 0), (2000, 2, 29, 0, 0, 0), (2100, 3, 1, 6, 0, 0), (1999, 12, 31, 23, 59, 59.5),
                                 (2026, 12, 30, 0, 0, 0), (1582, 10, 15, 12, 0, 0), (1600, 2, 29, 0, 0, 0), (1700, 2, 28, 24 - 24, 0, 0)):
        add(key, "Julian date of %04d-%02d-%02d %02d:%02d:%g" % (y, mo, d, h, mi, s), 1, ["julian", str(y), str(mo), str(d), str(h), str(mi), repr(float(s))], [fmt(jd(y, mo, d, h, mi, s))], tol=NUM_EXACT)
    assert abs(jd(2000, 1, 1, 12, 0, 0) - 2451545.0) < 1e-9 and abs(jd(1858, 11, 17, 0, 0, 0) - 2400000.5) < 1e-9 and abs(jd(1, 1, 1, 0, 0, 0) - 1721425.5) < 1e-9
    for lab, a in (("year 0", (0, 1, 1, 0, 0, 0.0)), ("year 10000", (10000, 1, 1, 0, 0, 0.0)), ("month 0", (2000, 0, 1, 0, 0, 0.0)), ("month 13", (2000, 13, 1, 0, 0, 0.0)),
                   ("day 0", (2000, 1, 0, 0, 0, 0.0)), ("day 32", (2000, 1, 32, 0, 0, 0.0)), ("Feb 29 1900", (1900, 2, 29, 0, 0, 0.0)), ("Feb 29 2100", (2100, 2, 29, 0, 0, 0.0)),
                   ("Feb 30 2000", (2000, 2, 30, 0, 0, 0.0)), ("Apr 31", (2001, 4, 31, 0, 0, 0.0)), ("Dec 32", (2000, 12, 32, 0, 0, 0.0)), ("Nov 31", (2000, 11, 31, 0, 0, 0.0)), ("Jan 32", (2000, 1, 32, 0, 0, 0.0)), ("hour 24", (2000, 1, 1, 24, 0, 0.0)), ("hour -1", (2000, 1, 1, -1, 0, 0.0)),
                   ("minute 60", (2000, 1, 1, 0, 60, 0.0)), ("minute -1", (2000, 1, 1, 0, -1, 0.0)), ("second 60", (2000, 1, 1, 0, 0, 60.0)), ("second -0.5", (2000, 1, 1, 0, 0, -0.5)),
                   ("second nan", (2000, 1, 1, 0, 0, float("nan")))):
        add(key, "Julian date refuses " + lab, 2, ["julian"] + [str(a[0]), str(a[1]), str(a[2]), str(a[3]), str(a[4]), "nan" if a[5] != a[5] else repr(a[5])], refuse=True)
    seed = 12345
    for i in range(260):
        seed = (seed * 1103515245 + 12345) % 2147483648
        y = 1 + (seed >> 8) % 9999
        seed = (seed * 1103515245 + 12345) % 2147483648
        mo = 1 + (seed >> 8) % 12
        seed = (seed * 1103515245 + 12345) % 2147483648
        dmax = [31, 29 if (y % 4 == 0 and (y % 100 != 0 or y % 400 == 0)) else 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31][mo - 1]
        d = 1 + (seed >> 8) % dmax
        seed = (seed * 1103515245 + 12345) % 2147483648
        sod = (seed >> 4) % 86400
        h, mi, sc = sod // 3600, sod % 3600 // 60, sod % 60
        x = jd(y, mo, d, h, mi, sc)
        add(key, "pseudo-random date %d: %04d-%02d-%02d %02d:%02d:%02d" % (i, y, mo, d, h, mi, sc), 1, ["julian", str(y), str(mo), str(d), str(h), str(mi), repr(float(sc))], [fmt(x)], tol=NUM_EXACT)
        add(key, "pseudo-random date %d back to the calendar" % i, 1, ["calendar", repr(float(x))], [str(y), str(mo), str(d), str(h), str(mi), str(sc)])
    for y in (4, 100, 400, 1600, 1700, 1800, 1900, 2000, 2024, 2100, 9996):
        for mo, d in ((1, 1), (1, 31), (2, 28), (2, 29), (3, 1), (12, 31)):
            leap = y % 4 == 0 and (y % 100 != 0 or y % 400 == 0)
            if mo == 2 and d == 29 and not leap:
                continue
            x = jd(y, mo, d, 12, 0, 0)
            add(key, "boundary date %04d-%02d-%02d" % (y, mo, d), 1, ["julian", str(y), str(mo), str(d), "12", "0", "0.0"], [fmt(x)], tol=NUM_EXACT)
            add(key, "boundary date %04d-%02d-%02d back to the calendar" % (y, mo, d), 1, ["calendar", repr(float(x))], [str(y), str(mo), str(d), "12", "0", "0"])
    add(key, "Julian date accepts second 59.999", 1, ["julian", "2000", "1", "1", "0", "0", "59.999"], [fmt(jd(2000, 1, 1, 0, 0, 59.999))], tol=NUM_EXACT)
    add(key, "Julian date late in the day (a 0.1% error in the seconds term moves the result)", 1, ["julian", "2024", "6", "15", "23", "59", "59.75"], [fmt(jd(2024, 6, 15, 23, 59, 59.75))], tol=NUM_EXACT)
    add(key, "Julian date accepts Feb 29 2000", 1, ["julian", "2000", "2", "29", "0", "0", "0"], [fmt(jd(2000, 2, 29, 0, 0, 0))], tol=NUM_EXACT)
    add(key, "Julian date accepts Dec 31 and 31 days in Jan", 1, ["julian", "2001", "1", "31", "23", "59", "0"], [fmt(jd(2001, 1, 31, 23, 59, 0))], tol=NUM_EXACT)
    add(key, "Julian date accepts Apr 30", 1, ["julian", "2001", "4", "30", "0", "0", "0"], [fmt(jd(2001, 4, 30, 0, 0, 0))], tol=NUM_EXACT)
    add(key, "Julian date accepts Nov 30", 1, ["julian", "2001", "11", "30", "0", "0", "0"], [fmt(jd(2001, 11, 30, 0, 0, 0))], tol=NUM_EXACT)
    add(key, "Julian date accepts Dec 31", 1, ["julian", "2001", "12", "31", "0", "0", "0"], [fmt(jd(2001, 12, 31, 0, 0, 0))], tol=NUM_EXACT)
    # calendar of a Julian date (whole seconds, nearest; exact ties are not representable and are not pinned)
    def cal(x):
        # exact rational arithmetic on the double's exact value (no floating-point steps shared with the code under test)
        from fractions import Fraction
        from datetime import timedelta
        t = Fraction(x) - Fraction(4881175, 2)
        days = math.floor(t)
        sec = math.floor((t - days) * 86400 + Fraction(1, 2))
        if sec >= 86400:
            sec -= 86400
            days += 1
        d = datetime(1970, 1, 1) + timedelta(days=int(days))
        return [str(d.year), str(d.month), str(d.day), str(sec // 3600), str(sec % 3600 // 60), str(sec % 60)]
    for lab, x in (("J2000 noon", 2451545.0), ("MJD epoch", 2400000.5), ("0.4 s after noon rounds down", 2451545.0 + 0.4 / 86400), ("0.6 s after noon rounds up", 2451545.0 + 0.6 / 86400),
                   ("23:59:59.6 rolls into the next day", jd(2023, 12, 31, 23, 59, 59.6)), ("23:59:59.4 stays", jd(2023, 12, 31, 23, 59, 59.4)),
                   ("leap day", jd(2024, 2, 29, 6, 7, 8)), ("year 1", 1721425.5), ("last second of 9999", jd(9999, 12, 31, 23, 59, 59)),
                   ("0.49 s after noon rounds down", 2451545.0 + 0.49 / 86400), ("0.51 s after noon rounds up", 2451545.0 + 0.51 / 86400),
                   ("23:59:59.49 stays", jd(2023, 12, 31, 23, 59, 59.49)), ("23:59:59.51 rolls into the next day", jd(2023, 12, 31, 23, 59, 59.51)),
                   ("1969", jd(1969, 7, 20, 20, 17, 40)), ("negative days since 1970 with rollover", jd(1969, 12, 31, 23, 59, 59.7))):
        add(key, "calendar of Julian date: " + lab, 1, ["calendar", repr(float(x))], cal(x))
    for lab, x in (("before year 1", "1721424.0"), ("after year 9999", "5373484.5"), ("not finite", "inf"), ("not a number", "nan")):
        add(key, "calendar of Julian date refuses " + lab, 2, ["calendar", x], refuse=True)
    for lab, s in (("one day", 86400.0), ("one hour", 3600.0), ("zero", 0.0), ("90 minutes", 5400.0), ("one second", 1.0), ("two days and a half", 216000.0), ("negative hour", -3600.0)):
        add(key, "elapsed time as a day fraction: " + lab, 1, ["days", repr(s)], [repr(s / 86400.0)], tol=NUM_EXACT)


# ----------------------------------------------------------------------------------------------------------------------- XREF model
def norm_path(p):
    if p == "":
        return None
    s = p.replace("\\", "/")
    root, rest = "", s
    if len(s) >= 2 and s[1] == ":" and s[0].isalpha():
        if len(s) < 3 or s[2] != "/":
            return None
        root, rest = s[0].upper() + ":/", s[3:]
    elif s.startswith("/"):
        root, rest = "/", s[1:]
    segs = []
    for part in rest.split("/"):
        if part in ("", "."):
            continue
        if part == "..":
            if segs and segs[-1] != "..":
                segs.pop()
            elif root:
                return None
            else:
                segs.append("..")
        else:
            segs.append(part)
    out = root + "/".join(segs)
    return out if out else "."


def split_abs(p):
    n = norm_path(p)
    if n is None:
        return None
    m = re.match(r"^([A-Z]:/|/)(.*)$", n)
    if not m:
        return None
    return m.group(1), [x for x in m.group(2).split("/") if x]


def saved_path(host, target, kind):
    h, t = split_abs(host), split_abs(target)
    if h is None or t is None or not t[1]:
        return None
    if kind == "full":
        return t[0] + "/".join(t[1]) if True else None
    if kind == "nopath":
        return t[1][-1]
    if h[0] != t[0]:
        return None
    rel = posixpath.relpath("/" + "/".join(t[1]), "/" + "/".join(h[1]))
    return rel if rel.startswith("..") else "./" + rel


def resolve(host, saved, proj, sup, startin, existing):
    h = split_abs(host)
    s = norm_path(saved)
    if h is None or s is None:
        return None
    name = s.split("/")[-1]
    if name in ("..", "."):
        return None
    cands = []
    if "/" in s:
        c0 = s if re.match(r"^([A-Z]:/|/)", s) else norm_path(host + "/" + saved)
        if c0 is None:
            return None
        cands.append(c0)
    for d in [host] + proj + sup + ([startin] if startin else []):
        n = norm_path(d + "/" + name)
        if n is None:
            return None
        cands.append(n)
    have = set(norm_path(e) for e in existing)
    for c in cands:
        if c in have:
            return c
    return ""


def build_paths():
    # normalise: used by the row 0089-free rows through saved/resolve; pinned inside XREF-0003
    key = "xref0003"
    for raw in ("C:\\Projects\\a\\..\\b\\x.dwg", "c:/x", "C:/", "c:\\", "/a/./b//c/", "/", "//", "../a/b", "a/../..", "a/..", "./", ".", "a", "a/b/../../c", "../../x", "/a/b/../../c", "C:/a/..",
                "x:/y/./z", "Z:/Z", "a\\b\\c", "..", "./..", "/a/..", "/./a", "A/B", "c:/a/b/../c", "1:/a", ":/a", "ab:/c"):
        want = norm_path(raw)
        assert want is not None, raw
        add(key, "normalise %s" % raw, 1, ["normalize", raw], [want])
    for raw in ("", "/..", "C:/..", "C:", "C:x", "/a/../..", "C:/a/../..", "C:\\..\\x"):
        assert norm_path(raw) is None, raw
        add(key, "normalise refuses '%s'" % raw, 2, ["normalize", raw], refuse=True)
    for host, target in (("/proj/a", "/proj/a/x.dwg"), ("/proj/a", "/proj/a/sub/dir/x.dwg"), ("/proj/a/b/c", "/proj/a/x.dwg"), ("/proj/a/b", "/proj/z/x.dwg"),
                         ("/proj/a", "/other/x.dwg"), ("/proj/a", "/proj/ab/x.dwg"), ("/proj/ab", "/proj/a/x.dwg"), ("/a", "/x.dwg"), ("/", "/x.dwg"), ("/", "/q/x.dwg"),
                         ("C:\\Work\\Plans", "C:\\Work\\Plans\\Sub\\f.dwg"), ("C:\\Work\\Plans", "C:\\Work\\Lib\\f.dwg"), ("c:/w/p", "C:/w/p/../q/f.dwg"), ("/p/q", "/p/q/./r/../x.dwg")):
        for kind in ("full", "relative", "nopath"):
            want = saved_path(host, target, kind)
            add(key, "%s of %s from %s" % (kind, target, host), 1, ["saved", host, target, kind], [want])
    for host, target, kind in (("C:/w", "D:/w/x.dwg", "relative"), ("/w", "C:/w/x.dwg", "relative"), ("C:/w", "/w/x.dwg", "relative"), ("w", "/w/x.dwg", "full"),
                               ("/w", "x.dwg", "full"), ("/w", "/", "full"), ("/w", "/w/..", "nopath"), ("/..", "/w/x.dwg", "full"), ("/w", "C:x.dwg", "full")):
        assert saved_path(host, target, kind) is None, (host, target, kind)
        add(key, "%s of %s from %s is refused" % (kind, target, host), 2, ["saved", host, target, kind], refuse=True)
    add(key, "a different drive still gives the full path", 1, ["saved", "C:/w", "D:/w/x.dwg", "full"], ["D:/w/x.dwg"])
    add(key, "a different drive still gives the file name", 1, ["saved", "C:/w", "D:/w/x.dwg", "nopath"], ["x.dwg"])
    # resolution without a start-in folder
    host, proj, sup = "/work/job", ["/work/proj1", "/work/proj2"], ["/lib/support", "/lib/more"]
    scenarios = [
        ("only in the host folder", "x.dwg", ["/work/job/x.dwg"]),
        ("host folder wins over a project folder", "x.dwg", ["/work/proj1/x.dwg", "/work/job/x.dwg"]),
        ("first project folder wins over the second", "x.dwg", ["/work/proj2/x.dwg", "/work/proj1/x.dwg"]),
        ("second project folder", "x.dwg", ["/work/proj2/x.dwg", "/lib/support/x.dwg"]),
        ("project folder wins over support", "x.dwg", ["/lib/support/x.dwg", "/work/proj2/x.dwg"]),
        ("first support folder wins", "x.dwg", ["/lib/more/x.dwg", "/lib/support/x.dwg"]),
        ("second support folder", "x.dwg", ["/lib/more/x.dwg"]),
        ("nowhere", "x.dwg", ["/lib/other/x.dwg", "/work/job/y.dwg"]),
        ("saved relative path found beside the host", "sub/x.dwg", ["/work/job/sub/x.dwg", "/work/job/x.dwg"]),
        ("saved relative path missing, file name found in a project folder", "sub/x.dwg", ["/work/proj1/x.dwg"]),
        ("saved path with a parent step", "../ref/x.dwg", ["/work/ref/x.dwg", "/work/job/x.dwg"]),
        ("saved absolute path wins over the host folder", "/data/x.dwg", ["/work/job/x.dwg", "/data/x.dwg"]),
        ("saved absolute path missing falls back to the host folder", "/data/x.dwg", ["/work/job/x.dwg"]),
        ("backslashes in the saved path", "sub\\x.dwg", ["/work/job/sub/x.dwg"]),
    ]
    for lab, saved, ex in scenarios:
        want = resolve(host, saved, proj, sup, "", ex)
        add(key, "resolve: " + lab, 1, ["resolve", host, saved, ";".join(proj), ";".join(sup), ""] + ex, [want if want else "NOTFOUND"])
    add(key, "resolve: no project or support folders", 1, ["resolve", host, "x.dwg", "", "", "", "/work/job/x.dwg"], ["/work/job/x.dwg"])
    add(key, "resolve: a name with a different case is another file", 1, ["resolve", host, "X.DWG", ";".join(proj), ";".join(sup), "", "/work/job/x.dwg"], ["NOTFOUND"])
    add(key, "resolve: an existing file given with unnormalised text", 1, ["resolve", host, "x.dwg", "", "", "", "/work/./job/../job/x.dwg"], ["/work/job/x.dwg"])
    for lab, h, s in (("relative host folder", "job", "x.dwg"), ("saved path above the root", "/job", "../../x.dwg"), ("saved path empty", "/job", ""), ("saved path ends with ..", "/job", "a/.."),
                      ("host folder above the root", "/..", "x.dwg")):
        assert resolve(h, s, [], [], "", ["/job/x.dwg"]) is None, lab
        add(key, "resolve refuses " + lab, 2, ["resolve", h, s, "", "", "", "/job/x.dwg"], refuse=True)
    assert resolve(host, "x.dwg", ["/.."], [], "", ["/work/job/y.dwg"]) is None
    add(key, "resolve refuses a project folder above the root", 2, ["resolve", host, "x.dwg", "/..", "", "", "/work/job/y.dwg"], refuse=True)
    # start-in and Not Found (rows 0079)
    key = "xref0079"
    sc = [
        ("start-in folder is last", "u.pdf", ["/start/u.pdf"]),
        ("support folder wins over start-in", "u.pdf", ["/start/u.pdf", "/lib/more/u.pdf"]),
        ("project folder wins over start-in", "u.pdf", ["/start/u.pdf", "/work/proj2/u.pdf"]),
        ("host folder wins over start-in", "u.pdf", ["/start/u.pdf", "/work/job/u.pdf"]),
        ("saved path wins over everything", "/files/u.pdf", ["/start/u.pdf", "/work/job/u.pdf", "/files/u.pdf"]),
        ("saved relative path wins over the host file name", "d/u.pdf", ["/work/job/u.pdf", "/work/job/d/u.pdf"]),
        ("Not Found", "u.pdf", ["/work/job/v.pdf", "/start/w.pdf"]),
        ("Not Found with nothing existing", "u.pdf", []),
        ("found with the first project folder when others also hold it", "u.pdf", ["/work/proj2/u.pdf", "/work/proj1/u.pdf", "/lib/support/u.pdf"]),
    ]
    for lab, saved, ex in sc:
        want = resolve(host, saved, proj, sup, "/start", ex)
        add(key, "underlay: " + lab, 1, ["resolve", host, saved, ";".join(proj), ";".join(sup), "/start"] + ex, [want if want else "NOTFOUND"])
    add(key, "underlay: start-in left empty is skipped", 1, ["resolve", host, "u.pdf", "", "", ""] + ["/u.pdf"], ["NOTFOUND"])
    add(key, "underlay: only the start-in folder", 1, ["resolve", host, "u.pdf", "", "", "/start", "/start/u.pdf"], ["/start/u.pdf"])
    add(key, "underlay: root folder as start-in", 1, ["resolve", host, "u.pdf", "", "", "/", "/u.pdf"], ["/u.pdf"])
    add(key, "underlay: a drive path as saved path", 1, ["resolve", "C:/w", "d:\\p\\u.pdf", "", "", "", "D:/p/u.pdf"], ["D:/p/u.pdf"])
    assert resolve(host, "u.pdf", [], [], "/..", ["/start/u.pdf"]) is None
    add(key, "underlay: a bad start-in folder is refused", 2, ["resolve", host, "u.pdf", "", "", "/..", "/start/u.pdf"], refuse=True)


def lower_set(xs):
    return set(x.lower() for x in xs)


def bind(mode, existing, deps):
    taken = lower_set(existing)
    out = []
    for d in deps:
        if d.count("|") != 1 or d.startswith("|") or d.endswith("|"):
            return None
        x, n = d.split("|")
        if mode == "insert":
            out.append(n)
            continue
        i = 0
        while True:
            c = "%s$%d$%s" % (x, i, n)
            if c.lower() not in taken:
                taken.add(c.lower())
                out.append(c)
                break
            i += 1
    return out


def build_names():
    for key, lab in (("xref0018", "bind"), ("xref0059", "bind"), ("xref0029", "bind")):
        pass
    key = "xref0018"
    for lab, ex, deps in (("no clash", [], ["STAIR|STEEL"]), ("one clash", ["STAIR$0$STEEL"], ["STAIR|STEEL"]), ("two clashes", ["STAIR$0$STEEL", "STAIR$1$STEEL"], ["STAIR|STEEL"]),
                          ("a gap is not reused", ["STAIR$1$STEEL"], ["STAIR|STEEL"]), ("case is ignored", ["stair$0$steel"], ["STAIR|STEEL"]),
                          ("other xref, same name", ["STAIR$0$STEEL"], ["ROOF|STEEL"]), ("a local name equal to the bar name does not clash", ["STEEL"], ["STAIR|STEEL"]),
                          ("two names, one table", ["A$0$X"], ["A|X", "A|Y", "B|X"]), ("the same dependent name twice", [], ["A|X", "A|X", "A|X"]),
                          ("an earlier result is taken", [], ["A|X", "A|X"]), ("empty list", ["A$0$X"], [])):
        add(key, "Bind: " + lab, 1, ["bind", "bind", ";".join(ex)] + deps, bind("bind", ex, deps))
    for lab, ex, deps in (("case is ignored for Z and A", ["xr$0$z", "xr$1$a"], ["XR|Z", "XR|A"]), ("case is ignored for the last letters", ["xr$0$z"], ["XR|z"]), ("the other way round", ["XR$0$Z"], ["xr|z"])):
        add(key, "Bind: " + lab, 1, ["bind", "bind", ";".join(ex)] + deps, bind("bind", ex, deps))
    for lab, ex, deps in (("name free", [], ["STAIR|STEEL"]), ("name taken locally merges", ["STEEL"], ["STAIR|STEEL"]), ("several", ["Y"], ["A|X", "B|Y", "C|X"])):
        add(key, "Insert: " + lab, 1, ["bind", "insert", ";".join(ex)] + deps, bind("insert", ex, deps))
    for lab, deps in (("no bar", ["PLAIN"]), ("two bars", ["A|B|C"]), ("leading bar", ["|X"]), ("trailing bar", ["X|"]), ("empty name", [""]), ("only a bar", ["|"]), ("two adjacent bars", ["A||C"]), ("two adjacent bars at the end", ["A||"]),
                      ("a bad name after good ones", ["A|X", "B"])):
        add(key, "a non-dependent name is refused (%s)" % lab, 2, ["bind", "bind", ""] + deps, refuse=True)
        add(key, "Insert refuses a non-dependent name too (%s)" % lab, 2, ["bind", "insert", ""] + deps, refuse=True)
    key = "xref0059"
    for tbl, ex, deps in (("layers", ["0", "WALL", "XR$0$WALL"], ["XR|WALL", "XR|DOOR", "XR|0"]), ("linetypes", ["CONTINUOUS", "DASHED"], ["XR|DASHED", "XR|CENTER"]),
                          ("text styles", ["STANDARD", "xr$0$standard"], ["XR|STANDARD"]), ("blocks", ["B1", "XR$0$B1", "XR$1$B1", "XR$2$B1"], ["XR|B1", "YR|B1"]),
                          ("dimension styles", [], ["XR|ISO-25", "XR|ISO-25"]), ("layers of two references", ["WALL"], ["XR|WALL", "YR|WALL", "XR|DOOR"])):
        add(key, "bind chosen %s" % tbl, 1, ["bind", "bind", ";".join(ex)] + deps, bind("bind", ex, deps))
    for lab, deps in (("no bar", ["PLAIN"]), ("two bars", ["XR|A|B"]), ("a bad name after good ones", ["XR|A", "B"])):
        add(key, "bind refuses a non-dependent name (%s)" % lab, 2, ["bind", "bind", "XR$0$A"] + deps, refuse=True)
    add(key, "bind of nothing gives nothing", 2, ["bind", "bind", "XR$0$A"], [])
    add(key, "bind: numbering restarts for a table with no clash", 1, ["bind", "bind", "XR$0$WALL"] + ["XR|DOOR"], ["XR$0$DOOR"])
    key = "xref0029"
    for lab, ex, deps in (("a level from a DGN underlay", [], ["underlay1|LEVEL 1"]), ("n increments on a clash", ["underlay1$0$LEVEL 1"], ["underlay1|LEVEL 1"]),
                          ("n increments past several clashes", ["underlay1$0$LEVEL 1", "underlay1$1$LEVEL 1", "underlay1$2$LEVEL 1"], ["underlay1|LEVEL 1"]),
                          ("two levels and a repeated one", [], ["u|L1", "u|L2", "u|L1"]), ("case-insensitive clash", ["U$0$L1"], ["u|l1"])):
        add(key, "DGN bind: " + lab, 1, ["bind", "bind", ";".join(ex)] + deps, bind("bind", ex, deps))
    add(key, "DGN bind refuses a name without the bar", 2, ["bind", "bind", ""] + ["LEVEL 1"], refuse=True)
    key = "xref0070"
    for x, n in (("STAIR", "STEEL"), ("A", "B"), ("xref 1", "layer 2")):
        add(key, "make %s|%s" % (x, n), 1, ["make", x, n], ["%s|%s" % (x, n)])
        add(key, "split %s|%s" % (x, n), 1, ["split", "%s|%s" % (x, n)], [x, n])
    for lab, x, n in (("empty xref", "", "N"), ("empty name", "X", ""), ("bar in xref", "A|B", "N"), ("bar in name", "X", "A|B")):
        add(key, "make refuses " + lab, 2, ["make", x, n], refuse=True)
    for lab, f in (("no bar", "PLAIN"), ("two bars", "A|B|C"), ("leading bar", "|N"), ("trailing bar", "X|"), ("empty", ""), ("only a bar", "|"), ("two adjacent bars", "A||C"), ("two adjacent bars at the end", "A||")):
        add(key, "split refuses " + lab, 2, ["split", f], refuse=True)
    add(key, "split keeps $ characters", 1, ["split", "X$0$|N$1"], ["X$0$", "N$1"])
    add(key, "split keeps case and blanks", 1, ["split", "My Ref|Wall Layer"], ["My Ref", "Wall Layer"])


def tree(edges, root):
    """Independent model with an explicit stack; edges = [(host, ref, overlay)]."""
    out, dropped = [], []
    stack = [(root, 0, [root], iter([e for e in edges if e[0] == root]))]
    while stack:
        node, depth, chain, it = stack[-1]
        try:
            e = next(it)
        except StopIteration:
            stack.pop()
            continue
        if depth >= 1 and e[2]:
            continue
        if e[1] in chain:
            dropped.append(e[0] + ">" + e[1])
            continue
        out.append((depth + 1, e[1], e[2]))
        stack.append((e[1], depth + 1, chain + [e[1]], iter([x for x in edges if x[0] == e[1]])))
    return out, dropped


def tree_in(root, edges):
    return ["tree", root] + ["%s\t%s\t%s" % (h, r, "o" if o else "a") for h, r, o in edges]


def tree_out(root, edges):
    out, dropped = tree(edges, root)
    return ["%d\t%s\t%s" % (d, n, "o" if o else "a") for d, n, o in out] + ["D\t" + x for x in dropped]


def reach(edges, a, b):
    seen, todo = {a}, [a]
    while todo:
        c = todo.pop()
        for h, r, o in edges:
            if h == c and r not in seen:
                seen.add(r)
                todo.append(r)
    return b in seen


def build_tree():
    A, O = False, True
    key = "xref0016"
    cases = [
        ("one attached reference", "H", [("H", "A", A)]),
        ("one overlaid reference", "H", [("H", "A", O)]),
        ("attached references nest", "H", [("H", "A", A), ("A", "B", A), ("B", "C", A)]),
        ("an overlay below an attached reference is ignored", "H", [("H", "A", A), ("A", "B", O), ("A", "C", A)]),
        ("an overlay below an overlay is ignored", "H", [("H", "A", O), ("A", "B", O), ("A", "C", A)]),
        ("an overlay of the root is kept and its attached children nest", "H", [("H", "A", O), ("A", "B", A), ("B", "C", A)]),
        ("order follows the edge order", "H", [("H", "B", A), ("H", "A", O), ("B", "D", A), ("A", "E", A), ("B", "C", A)]),
        ("the same drawing reached twice is listed twice", "H", [("H", "A", A), ("H", "B", A), ("A", "S", A), ("B", "S", A)]),
        ("edges of unrelated drawings are not followed", "H", [("X", "Y", A), ("H", "A", A)]),
        ("a root with no references", "H", [("X", "Y", A)]),
        ("overlay beside attach of the same name at the root", "H", [("H", "A", O), ("H", "A", A)]),
        ("deep chain with an overlay at the end", "H", [("H", "A", A), ("A", "B", A), ("B", "C", A), ("C", "D", O), ("C", "E", A)]),
        ("host used as the root of a nested drawing", "A", [("H", "A", A), ("A", "B", O), ("B", "C", A)]),
    ]
    for lab, root, edges in cases:
        add(key, lab, 2 if lab in ("a root with no references", "edges of unrelated drawings are not followed", "overlay beside attach of the same name at the root") else 1,
            tree_in(root, edges), tree_out(root, edges))
    add(key, "no edges at all", 2, tree_in("H", []), [])
    for lab, root, edges in (("without a list of dropped edges", "H", [("H", "A", A), ("A", "B", A), ("A", "C", O)]), ("a loop without a list of dropped edges", "H", [("H", "A", A), ("A", "H", A), ("A", "B", A)])):
        add(key, "tree " + lab, 2, ["treeuses", root] + ["%s\t%s\t%s" % (h, r, "o" if o else "a") for h, r, o in edges], [x for x in tree_out(root, edges) if not x.startswith("D\t")])
    key = "xref0017"
    cases = [
        ("a two-drawing loop", "H", [("H", "A", A), ("A", "H", A)]),
        ("a loop one level down", "H", [("H", "A", A), ("A", "B", A), ("B", "A", A)]),
        ("a self reference", "H", [("H", "H", A)]),
        ("a self reference below the root", "H", [("H", "A", A), ("A", "A", A)]),
        ("a long loop", "H", [("H", "A", A), ("A", "B", A), ("B", "C", A), ("C", "A", A), ("C", "H", A)]),
        ("two loops through the same drawing", "H", [("H", "A", A), ("A", "B", A), ("B", "A", A), ("A", "C", A), ("C", "A", A)]),
        ("a loop closed by an overlay of the root is dropped", "H", [("H", "A", A), ("A", "H", A), ("H", "B", O), ("B", "H", O)]),
        ("a diamond is not a loop", "H", [("H", "A", A), ("H", "B", A), ("A", "S", A), ("B", "S", A)]),
        ("a loop through the root's overlay", "H", [("H", "A", O), ("A", "H", A)]),
    ]
    for lab, root, edges in cases:
        add(key, "load: " + lab, 2 if lab in ("a self reference", "a diamond is not a loop") else 1, tree_in(root, edges), tree_out(root, edges))
    closes = [
        ("H", "H", []), ("H", "A", []), ("H", "A", [("A", "H", A)]), ("H", "A", [("A", "B", A), ("B", "H", A)]), ("H", "A", [("A", "B", A), ("B", "C", A)]),
        ("H", "A", [("A", "B", O), ("B", "H", A)]), ("H", "A", [("B", "H", A)]), ("H", "A", [("A", "B", A), ("B", "A", A)]), ("H", "A", [("A", "B", A), ("A", "C", A), ("C", "D", A), ("D", "H", O)]),
        ("A", "B", [("B", "C", A), ("C", "A", A)]), ("H", "A", [("H", "A", A)]),
    ]
    for host, ref, edges in closes:
        want = "true" if (host == ref or reach(edges, ref, host)) else "false"
        add(key, "attaching %s to %s with %d existing edges: %s" % (ref, host, len(edges), want), 2 if want == "false" else 1,
            ["closes", host, ref] + ["%s\t%s\t%s" % (h, r, "o" if o else "a") for h, r, o in edges], [want])


def adjust_model(kind, sel, cur, req):
    """kind in raster/bitonal/pdf/dgn/dwf; cur and req are 4-lists (brightness, contrast, fade, mono), -1 = not given."""
    if sel < 1 or kind == "bitonal":
        return None
    ras = kind == "raster"
    for v in req[:3]:
        if not -1 <= v <= 100:
            return None
    if not -1 <= req[3] <= 1:
        return None
    if ras and req[3] != -1:
        return None
    if not ras and req[0] != -1:
        return None
    if sel == 1:
        if not (0 <= cur[1] <= 100 and 0 <= cur[2] <= 100):
            return None
        if ras and not 0 <= cur[0] <= 100:
            return None
        if not ras and cur[3] not in (0, 1):
            return None
        pick = lambda i: req[i] if req[i] >= 0 else cur[i]
        return [pick(0), pick(1), pick(2), -1] if ras else [-1, pick(1), pick(2), pick(3)]
    if ras:
        return [req[0] if req[0] >= 0 else 50, req[1] if req[1] >= 0 else 50, req[2] if req[2] >= 0 else 0, -1]
    if req[2] < 0 or req[3] < 0:
        return None
    return [-1, req[1] if req[1] >= 0 else 75, req[2], req[3]]


def csv4(v):
    return ",".join(str(x) for x in v)


def build_adjust():
    N = -1
    def case(key, kind, sel, cur, req, lab):
        want = adjust_model(kind, sel, cur, req)
        ins = ["adjust", kind, str(sel), csv4(cur), csv4(req)]
        if want is None:
            add(key, lab, 2, ins, refuse=True)
        else:
            add(key, lab, 1, ins, [csv4(want)])
    # 0041: raster brightness, contrast, fade
    key = "xref0041"
    cur = [30, 60, 10, N]
    case(key, "raster", 1, cur, [N, N, N, N], "a single image keeps its current values")
    case(key, "raster", 1, cur, [70, N, N, N], "a single image: only brightness given")
    case(key, "raster", 1, cur, [N, 20, N, N], "a single image: only contrast given")
    case(key, "raster", 1, cur, [N, N, 90, N], "a single image: only fade given")
    case(key, "raster", 1, cur, [0, 0, 0, N], "a single image: all zero")
    case(key, "raster", 1, cur, [100, 100, 100, N], "a single image: all 100")
    case(key, "raster", 2, cur, [N, N, N, N], "two images default to 50, 50, 0")
    case(key, "raster", 5, cur, [80, N, N, N], "several images: brightness given, others default")
    case(key, "raster", 3, cur, [N, 5, N, N], "several images: contrast given")
    case(key, "raster", 3, cur, [N, N, 100, N], "several images: fade given")
    case(key, "raster", 2, cur, [0, 0, 0, N], "several images: zeros are values, not omitted")
    case(key, "raster", 1, cur, [101, N, N, N], "brightness 101 is refused")
    case(key, "raster", 1, cur, [-2, N, N, N], "brightness -2 is refused")
    case(key, "raster", 1, cur, [N, 101, N, N], "contrast 101 is refused")
    case(key, "raster", 1, cur, [N, N, 101, N], "fade 101 is refused")
    case(key, "raster", 2, cur, [N, N, 101, N], "fade 101 is refused for several images")
    case(key, "raster", 2, cur, [101, N, N, N], "brightness 101 is refused for several images")
    case(key, "raster", 2, cur, [N, 101, N, N], "contrast 101 is refused for several images")
    case(key, "raster", 1, cur, [N, N, N, 1], "a monochrome value does not apply to an image")
    case(key, "raster", 1, [101, 60, 10, N], [N, N, N, N], "a current brightness of 101 is refused")
    case(key, "raster", 1, [30, 101, 10, N], [N, N, N, N], "a current contrast of 101 is refused")
    case(key, "raster", 1, [30, 60, 101, N], [N, N, N, N], "a current fade of 101 is refused")
    case(key, "raster", 1, [-1, 60, 10, N], [N, N, N, N], "a current brightness that is not set is refused")
    case(key, "raster", 1, [0, 0, 0, N], [N, N, N, N], "current values of 0 are values")
    case(key, "raster", 1, [100, 100, 100, N], [N, N, N, N], "current values of 100 are values")
    case(key, "raster", 0, cur, [N, N, N, N], "no selected object")
    case(key, "bitonal", 1, cur, [N, N, N, N], "a bitonal image cannot be adjusted")
    case(key, "bitonal", 2, cur, [50, 50, 0, N], "a bitonal image cannot be adjusted (several)")
    for ch, bg, fd in ((200, 40, 0), (200, 40, 100), (200, 40, 25), (0, 255, 50), (255, 0, 50), (128, 128, 77), (10, 250, 1)):
        want = ch + (bg - ch) * fd / 100.0
        add(key, "fade %d toward background %d by %d" % (ch, bg, fd), 1, ["fade", str(ch), str(bg), str(fd)], [repr(want)], tol=1e-12)
    for ch, fd in ((0, 100), (0, 50), (200, 30), (255, 80), (17.5, 40)):
        want = ch + (255 - ch) * fd / 100.0
        add(key, "plotted fade of %s by %d goes toward white" % (ch, fd), 1, ["plotfade", str(ch), str(fd)], [repr(float(want))], tol=1e-12)
    for lab, a in (("fade -1", ("fade", "10", "10", "-1")), ("fade 101", ("fade", "10", "10", "101")), ("channel -1", ("fade", "-1", "10", "50")), ("channel 256", ("fade", "256", "10", "50")),
                   ("background -1", ("fade", "10", "-1", "50")), ("background 256", ("fade", "10", "256", "50")), ("plotted fade 101", ("plotfade", "10", "101")),
                   ("plotted fade -1", ("plotfade", "10", "-1")), ("plotted channel 256", ("plotfade", "256", "10"))):
        add(key, "fade refuses " + lab, 2, list(a), refuse=True)
    # 0046: PDF
    key = "xref0046"
    cur = [N, 40, 25, 1]
    case(key, "pdf", 1, cur, [N, N, N, N], "a single PDF underlay keeps its values")
    case(key, "pdf", 1, cur, [N, 80, N, N], "a single underlay: contrast given")
    case(key, "pdf", 1, cur, [N, N, 0, N], "a single underlay: fade 0 given")
    case(key, "pdf", 1, cur, [N, N, N, 0], "a single underlay: monochrome off given")
    case(key, "pdf", 1, [N, 40, 25, 0], [N, N, N, 1], "a single underlay: monochrome on given")
    case(key, "pdf", 1, cur, [N, 100, 100, 1], "a single underlay: upper bounds")
    case(key, "pdf", 1, cur, [N, 0, 0, 0], "a single underlay: lower bounds")
    case(key, "pdf", 2, cur, [N, N, 30, 1], "several underlays: contrast defaults to 75")
    case(key, "pdf", 3, cur, [N, 10, 30, 0], "several underlays: everything given")
    case(key, "pdf", 2, cur, [N, 0, 0, 0], "several underlays: contrast 0 is a value")
    case(key, "pdf", 2, cur, [N, N, N, 1], "several underlays need a fade")
    case(key, "pdf", 2, cur, [N, N, 30, N], "several underlays need the monochrome switch")
    case(key, "pdf", 1, cur, [N, 101, N, N], "contrast 101 is refused")
    case(key, "pdf", 1, cur, [N, N, 101, N], "fade 101 is refused")
    case(key, "pdf", 1, cur, [N, -2, N, N], "contrast -2 is refused")
    case(key, "pdf", 1, cur, [N, N, -2, N], "fade -2 is refused")
    case(key, "pdf", 1, cur, [N, N, N, 2], "monochrome 2 is refused")
    case(key, "pdf", 1, cur, [N, N, N, -2], "monochrome -2 is refused")
    case(key, "pdf", 1, cur, [50, N, N, N], "brightness does not apply to an underlay")
    case(key, "pdf", 1, [N, 101, 25, 1], [N, N, N, N], "a current contrast of 101 is refused")
    case(key, "pdf", 1, [N, 40, 101, 1], [N, N, N, N], "a current fade of 101 is refused")
    case(key, "pdf", 1, [N, 40, 25, 2], [N, N, N, N], "a current monochrome of 2 is refused")
    case(key, "pdf", 1, [N, 40, 25, N], [N, N, N, N], "a current monochrome that is not set is refused")
    case(key, "pdf", 1, [N, -1, 25, 1], [N, N, N, N], "a current contrast that is not set is refused")
    case(key, "pdf", 1, [N, 40, -1, 1], [N, N, N, N], "a current fade that is not set is refused")
    case(key, "pdf", 1, [N, 0, 0, 0], [N, N, N, N], "current values of 0 are values")
    case(key, "pdf", 1, [N, 100, 100, 1], [N, N, N, N], "current values of 100 are values")
    case(key, "pdf", 2, cur, [N, N, 0, 0], "several underlays: fade 0 and monochrome 0 are values")
    case(key, "pdf", 0, cur, [N, N, N, N], "no selected object")
    # 0020: all kinds
    key = "xref0020"
    for kind in ("raster", "pdf", "dgn", "dwf"):
        cur = [30, 60, 10, N] if kind == "raster" else [N, 40, 25, 1]
        for v in (0, 1, 99, 100):
            req = [v, v, v, N] if kind == "raster" else [N, v, v, 1 if v else 0]
            case(key, kind, 1, cur, req, "%s: every adjustable value %d accepted" % (kind, v))
        for v in (101, -2):
            case(key, kind, 1, cur, [N, v, N, N], "%s: contrast %d refused" % (kind, v))
            case(key, kind, 1, cur, [N, N, v, N], "%s: fade %d refused" % (kind, v))
    for v in (101, -2):
        case(key, "raster", 1, [30, 60, 10, N], [v, N, N, N], "raster: brightness %d refused" % v)
    for kind in ("dgn", "dwf"):
        case(key, kind, 1, [N, 40, 25, 0], [N, N, N, N], "%s: current values kept" % kind)
        case(key, kind, 1, [N, 40, 25, 0], [N, N, N, 1], "%s: monochrome switched on" % kind)
        case(key, kind, 1, [N, 40, 25, 1], [N, N, N, 0], "%s: monochrome switched off" % kind)
        case(key, kind, 1, [N, 40, 25, 0], [20, N, N, N], "%s: brightness does not apply" % kind)
        case(key, kind, 1, [N, 40, 25, 0], [N, N, N, 2], "%s: monochrome 2 refused" % kind)
        case(key, kind, 2, [N, 40, 25, 0], [N, N, 10, 1], "%s: several, contrast defaults to 75" % kind)
    case(key, "raster", 1, [30, 60, 10, N], [N, N, N, 0], "raster: monochrome 0 does not apply")
    case(key, "bitonal", 1, [30, 60, 10, N], [N, N, N, N], "bitonal: nothing to adjust")
    case(key, "raster", 2, [30, 60, 10, N], [N, N, 0, N], "raster several: fade 0 is a value")
    # XDWGFADECTL (0019)
    key = "xref0019"
    for s in (0, 1, 50, 89, 90, -1, -50, -89, -90):
        en = s > 0
        add(key, "setting %d" % s, 1, ["dim", str(s)], ["true" if en else "false", str(abs(s)), repr(s / 100.0 if en else 0.0)], tol=1e-12)
    for s in (91, 100, -91, -100, 1000):
        add(key, "setting %d is refused" % s, 2, ["dim", str(s)], refuse=True)
    for en, amt in ((True, 30), (False, 30), (False, 0), (True, 90), (False, 90), (True, 1)):
        add(key, "setting of %s dimming at %d" % ("enabled" if en else "disabled", amt), 1, ["dimset", "1" if en else "0", str(amt)], [str(amt if en else -amt)])


# ------------------------------------------------------------------------------------------------------------------------- rows
SRC_OBJ = "dxf::BuildObjectRecord / ParseObjectRecord"
ROWS_DEF = []


def row(rid, key, name, op, statement, corpus_extra, rest, clauses=None, tolerance=None, kind="exact"):
    ROWS_DEF.append(dict(rid=rid, key=key, name=name, op=op, statement=statement, corpus_extra=corpus_extra, rest=rest, tolerance=tolerance))


def define_rows():
    O = "dxf::BuildObjectRecord and dxf::ParseObjectRecord"
    objrest = "the object inside a whole file (its place in the OBJECTS ownership order and the dictionary that lists it), group codes that the reference application writes beyond the ones pinned here, and equality with files written by the reference application"
    def objrow(num, typ, fields_text, extra=""):
        row("D8-AUTOCAD-DWGFID-%s" % num, "dwg%s" % num, "FamDxfSpecDwg%s" % num, O,
            "The %s object record, modelled by %s: a record is its type name, its handle (5), an optional reactor block (102 {ACAD_REACTORS, one 330 per reactor, 102 }), the owner handle (330), then the subclass marker(s) and %s, in this order; building a record from the fields and parsing a record back both give exactly that layout (handles are hexadecimal text, non-zero, at most 16 digits, and are kept as written), and a record with a wrong or missing marker, a missing, repeated-out-of-order or extra group, a bad handle or a value that does not fit its group code is refused.%s" % (typ, O, fields_text, extra),
            "table cases in both directions (build the record from the fields, parse the record to the fields) and refusal cases generated by tools/xo/family_harness/gen_dxfspec.py in pure Python from the group layout written out by hand; every refusal case changes one thing in a valid case",
            objrest)
    objrow("0191", "GROUP", "the description (300, any text, may be empty), the unnamed flag (70, 0 or 1), the selectable flag (71, 0 or 1) and then the member handles (340, any number, order and repeats kept)")
    objrow("0192", "IDBUFFER", "the references (330, any number of handles, order kept)")
    objrow("0193", "IMAGEDEF", "the class version (90), the file name (1, not empty), the pixel size (10, 20) and the default size of one pixel (11, 21) as real numbers; the image reactors are the reactor handles of the reactor block")
    objrow("0194", "IMAGEDEF_REACTOR", "the class version (90) and the handle of the image entity (330)")
    objrow("0195", "LAYER_FILTER", "the layer names (8, any number, not empty, order and repeats kept); the record has the two markers AcDbFilter and AcDbLayerFilter")
    objrow("0196", "LAYER_INDEX", "the time stamp (40, real), the marker AcDbLayerIndex and then any number of entries of the groups layer name (8, not empty), buffer handle (360) and object count (90), in that order per entry")
    objrow("0197", "LIGHTLIST", "the version (90), the light count (90, which must equal the number of lights that follow) and the lights as pairs of handle (5) and name (1, not empty)")
    objrow("0201", "RASTERVARIABLES", "the class version (90), the frame setting (70, a 16-bit integer), the quality flag (71, 0 or 1) and the units setting (72, a 16-bit integer)")
    objrow("0209", "SECTIONMANAGER", "the full-update flag (70, 0 or 1), the section count (90, which must equal the number of section references that follow) and the section references (330)")
    objrow("0213", "SORTENTSTABLE", "the owner block handle (330) and then any number of pairs of entity reference (331) and sort handle (5), order kept")
    objrow("0218", "PDFDEFINITION, DGNDEFINITION and DWFDEFINITION", "the underlay path (1, not empty) and the underlay name (2, any text, may be empty); the three type names share this layout")
    objrow("0219", "VBA_PROJECT", "the data length (90, which must equal the number of bytes in the chunks that follow) and the data chunks (310, hexadecimal text of whole bytes, order kept)")
    objrow("0221", "WIPEOUTVARIABLES", "the class version (90) and the display-frame flag (70, 0 or 1)")
    objrow("0222", "XRECORD", "the duplicate-record cloning flag (280, a whole number from 0 to 5) and then any number of data groups with codes 1 to 369 (except 5, 100, 102 and 105) in the order given, each value fitting the value type of its code (handles for 320 to 369)")
    cl = "dxf::BuildClassRecord, ParseClassRecord, BuildClassesSection and ParseClassesSection"
    row("D8-AUTOCAD-DWGFID-0106", "dwg0106", "FamDxfSpecDwg0106", cl,
        "The CLASSES section, modelled by %s: the section is the CLASS records in the order given for a release that has the section (AC1012 and later; AC1009 has none and an unknown release code is refused), each record holding all seven groups; building the section and parsing it back give the same classes, an empty class list gives an empty section, a class name declared twice (compared exactly, so names that differ in case are different) is refused, a group before the first record is refused and an invalid class record inside a section is refused." % cl,
        "table cases generated by tools/xo/family_harness/gen_dxfspec.py in pure Python: three classes for each of the seven release codes, parse and round trip with the order kept, an empty section, release 12 and an unknown release code refused, repeated names refused on both directions, a case-different pair accepted, a stray group and a damaged record refused",
        "that the classes used by the instances in the blocks, entities and objects are declared in the section, the standard default class set a writer registers, and the proxy flag bit meanings")
    row("D8-AUTOCAD-DWGFID-0107", "dwg0107", "FamDxfSpecDwg0107", cl,
        "A CLASS record, modelled by %s: the eight groups in the order 0 CLASS, 1 record name, 2 C++ class name, 3 application name, 90 proxy flags, 91 instance count, 280 was-a-proxy flag, 281 is-an-entity flag; the record name and C++ name are not empty, 90 and 91 are whole numbers from 0 to 2147483647, 280 and 281 are 0 or 1; building and parsing give exactly that layout, and a record with a group missing, repeated, out of order or added, another type name or a value outside these ranges is refused." % cl,
        "table cases generated by tools/xo/family_harness/gen_dxfspec.py in pure Python: three classes in both directions (lowest and highest numbers, an empty application name) and refusal cases that each change one group of a valid record",
        "the meaning of each proxy flag bit, the instance counts agreeing with the file's content and the default class values of the reference application")
    hdr = "dxf::BuildHeaderSection, ParseHeaderSection and HeaderVariableCodes"
    row("D8-AUTOCAD-DWGFID-0104", "dwg0104", "FamDxfSpecDwg0104", hdr,
        "The HEADER section, modelled by %s: each variable is a group 9 holding its name (starting with $) followed by its value groups, in the order given and without repeats; twenty named variables ($ACADVER, $HANDSEED, $INSUNITS, $MEASUREMENT, $LTSCALE, $DIMSTYLE, $CLAYER, $EXTMIN, $EXTMAX, $LIMMIN, $LIMMAX, $UCSORG, $TDCREATE, $TDUCREATE, $TDUPDATE, $TDUUPDATE, $TDINDWG, $TDUSRTIMER, $FINGERPRINTGUID, $VERSIONGUID) have exactly the group codes the table lists (and $ACADVER holds a known release code, $HANDSEED a non-zero hexadecimal handle), any other variable keeps its groups when each value fits the type of its code; building and parsing both give the same groups and a variable with a wrong code, a wrong count of groups, no value, a name without $, a repeat or a value that does not fit is refused; the value type of every group code from -2 to 1075 (dxf::KindOfGroupCode) is the public table of ranges (strings, reals, 16-, 32- and 64-bit integers, flags, binary chunks, undefined elsewhere)." % hdr,
        "table cases generated by tools/xo/family_harness/gen_dxfspec.py in pure Python: each of the twenty variables valid, with its first code shifted, with a group more, with a group less and with its groups swapped; the whole header in order and reversed; unknown variables; every release code; handle seeds of 16 and 17 digits; numeric boundaries; the value type of each of the 1078 group codes from -2 to 1075",
        "which variables a writer saves for a given drawing (only the ones persisted), the legacy per-viewport variables and their override by *ACTIVE viewport entries, the other 200 or so header variables and their ranges, and the value semantics of each variable")
    row("D8-AUTOCAD-DWGFID-0029", "dwg0029", "FamDxfSpecDwg0029", "dxf::BuildHeaderSection, ParseHeaderSection, JulianDateOf, CalendarOfJulianDate and DaysOfSeconds",
        "Header GUIDs and times, modelled by dxf::BuildHeaderSection, ParseHeaderSection, JulianDateOf, CalendarOfJulianDate and DaysOfSeconds: $FINGERPRINTGUID and $VERSIONGUID are kept exactly as written when they have the form of braces around 8-4-4-4-12 hexadecimal digits (any case) and are refused when any one of the 38 characters is wrong; the Julian date of a calendar time (proleptic Gregorian, UTC, with the leap-year rule; this model accepts the years 1 to 9999 and seconds from 0 up to but excluding 60 as its own domain, not as a statement about the file format) is the day count from the Unix epoch plus 2440587.5 plus the seconds of the day over 86400, its inverse gives the calendar time to the nearest whole second (a value 0.49 s past a whole second rounds down, 0.51 s up, rolling over midnight; exact half seconds cannot be written as a double day count and are not pinned), and an elapsed time in seconds is that number over 86400 days.",
        "table cases generated by tools/xo/family_harness/gen_dxfspec.py in pure Python (python datetime for the day counts, known anchors: J2000 noon is 2451545.0, the modified-Julian epoch 1858-11-17 is 2400000.5, year 1 is 1721425.5): both GUID variables in three spellings, every character position of a GUID broken in turn, 14 calendar times, 17 invalid calendar times, 15 inverse cases around rounding and midnight (rounding either side of a half second, expected values by exact rational arithmetic), elapsed times",
        "the exact half-second tie of the inverse, leap seconds, years outside 1 to 9999, the time zone (local versus UTC) variants of the time variables, the other time variables such as $TDUPDATE semantics, elapsed-time accumulation while editing, and equality with the values the reference application writes")
    px = "dxf::SavedPathFor and dxf::ResolveReference"
    row("D8-AUTOCAD-XREF-0003", "xref0003", "FamDxfSpecXref0003", px,
        "Saved paths of external references, modelled by %s: the full path is the normalised absolute path of the referenced file (separators read as /, drive letter in upper case, . and .. resolved), the no-path form is the file name, and the relative form is ./ or ../ steps from the host folder (the longest common run of folders is dropped, each remaining host folder gives one ../) followed by the remaining folders and the file name, refused when the two roots (drive letters or /) differ or a path is relative or goes above its root; a reference is found by trying, in this order, the saved path (only when it has a folder part, a relative one counted from the host folder), the file name in the host folder, in each project folder in order and in each support folder in order, and the first that exists wins; file names are compared case-sensitively and nothing found gives not found." % px,
        "table cases generated by tools/xo/family_harness/gen_dxfspec.py in pure Python (posix relpath as the oracle of the relative form): 14 host and target pairs in all three forms, 9 refused combinations, 18 search scenarios covering each place of the order, and refused inputs",
        "reading the real file system, the PROJECTNAME search path of the reference application and its registry settings, editing the saved path in a palette and persisting the choice, and network or UNC paths")
    row("D8-AUTOCAD-XREF-0079", "xref0079", "FamDxfSpecXref0079", "dxf::ResolveReference",
        "Finding the file of an underlay path, modelled by dxf::ResolveReference: the candidates are, in order, the saved path (when it has a folder part), the file name in the host folder, in each project folder, in each support folder and in the start-in folder (skipped when empty); the first existing candidate is the found-at path and when none exists the underlay is reported as not found; an invalid folder is refused.",
        "table cases generated by tools/xo/family_harness/gen_dxfspec.py in pure Python: each place of the order winning over the later ones, saved absolute and relative paths, not found with and without existing files, an empty and a root start-in folder, a drive-letter saved path, a bad start-in folder",
        "changing the path in the External References palette, the Saved Path column and its persistence, reloading after the change, and the file types of underlays (DWF, DWFx, PDF, DGN)")
    row("D8-AUTOCAD-XREF-0016", "xref0016", "FamDxfSpecXref0016", "dxf::LoadReferenceTree",
        "Nesting of external references, modelled by dxf::LoadReferenceTree: loading a root lists, depth first and in the order of the edges, every reference of the root (attached or overlaid) and below each of those only the attached references, so overlays below the root are ignored and attached references nest to any depth; a drawing reached by two routes is listed once per route.",
        "table cases generated by tools/xo/family_harness/gen_dxfspec.py in pure Python with an independent explicit-stack traversal: 13 reference graphs including overlays at every level, edge order, repeated routes and unrelated edges",
        "reading the references out of real drawing files, the display of nested references, and the bind and detach of nested references")
    row("D8-AUTOCAD-XREF-0017", "xref0017", "FamDxfSpecXref0017", "dxf::WouldCloseChain and dxf::LoadReferenceTree",
        "Circular references, modelled by dxf::WouldCloseChain and dxf::LoadReferenceTree: adding the edge host to ref closes a chain when ref is host or host can be reached from ref following the existing edges of either type; loading a root never follows an edge that returns to a drawing already on the chain from the root and reports it as host>ref, in traversal order, while the rest of the tree is still listed.",
        "table cases generated by tools/xo/family_harness/gen_dxfspec.py in pure Python (a reachability search and an independent traversal): 9 load graphs with loops of different length, self references and diamonds that are not loops, and 11 attach checks",
        "the warning and cancel dialog when attaching, the error message wording when loading, and how overlays that return to the host are treated by the reference application")
    nm = "dxf::BindSymbols"
    row("D8-AUTOCAD-XREF-0018", "xref0018", "FamDxfSpecXref0018", nm,
        "Binding the names of an external reference, modelled by dxf::BindSymbols: Bind turns 'xref|name' into 'xref$n$name' with the smallest n from 0 that is not a name already in the table (ASCII case ignored) or an earlier result of the same call; Insert turns it into 'name', merging with a local name of the same spelling; a name that does not have exactly one bar with text on both sides is refused.",
        "table cases generated by tools/xo/family_harness/gen_dxfspec.py in pure Python: 11 Bind cases (no clash, one, two, a gap that is not reused, case-insensitive, several names and a repeated one), 3 Insert cases and 14 refusals",
        "detaching a reference and removing its instances, the bind of the geometry and symbols themselves, and merging definitions on Insert")
    row("D8-AUTOCAD-XREF-0059", "xref0059", "FamDxfSpecXref0059", nm,
        "Binding chosen dependent names of one symbol table (layers, linetypes, text styles, blocks, dimension styles), modelled by dxf::BindSymbols called with the names already in that table: each 'xref|name' becomes 'xref$n$name' with the smallest n from 0 that clashes with no existing name (ASCII case ignored) and no earlier result.",
        "table cases generated by tools/xo/family_harness/gen_dxfspec.py in pure Python: layer, linetype, text style, block and dimension style tables, two references with the same layer names, and numbering that starts again at 0 in a table without a clash",
        "pulling in the symbols that a bound object refers to, the dialog and the command prompts, and the restoration of the bound objects' properties")
    row("D8-AUTOCAD-XREF-0029", "xref0029", "FamDxfSpecXref0029", nm,
        "Binding named objects of a DGN underlay, modelled by dxf::BindSymbols: the vertical bar of each dependent name is replaced by $n$ with n the smallest number from 0 that clashes with no existing name (ASCII case ignored) or earlier result, so n increments on every clash; a name without a bar is refused.",
        "table cases generated by tools/xo/family_harness/gen_dxfspec.py in pure Python: free name, one to three clashes, a repeated level and case-insensitive clashes",
        "turning the underlay into a block, the levels the underlay brings in, and the command prompts")
    row("D8-AUTOCAD-XREF-0070", "xref0070", "FamDxfSpecXref0070", "dxf::MakeDependentName and dxf::SplitDependentName",
        "Names that depend on an external reference, modelled by dxf::MakeDependentName and dxf::SplitDependentName: the dependent name is the reference name, a vertical bar and the object name (both not empty and without a bar), and splitting returns the two parts at the single bar, keeping case, blanks and $ characters; a text with no bar, several bars or an empty part is refused.",
        "table cases generated by tools/xo/family_harness/gen_dxfspec.py in pure Python: three name pairs made and split, four refused make inputs, six refused split inputs, and spellings with $ and blanks",
        "reading the names from the source file on each reload instead of saving them, the display of the prefixed names, and permitting their bind")
    ad = "dxf::AdjustMedia and dxf::FadeBlend"
    row("D8-AUTOCAD-XREF-0041", "xref0041", "FamDxfSpecXref0041", ad,
        "Adjusting raster images, modelled by dxf::AdjustMedia, FadeBlend and FadeBlendPlotted: brightness, contrast and fade are whole numbers 0 to 100; for one selected image a value that is not given keeps the current one and for several images the defaults are 50, 50 and 0; a bitonal image cannot be adjusted and a value outside 0 to 100, a monochrome value or no selected image is refused; faded colour channels move toward the background by fade percent (channel + (background - channel) * fade / 100) and plotting fades toward white.",
        "table cases generated by tools/xo/family_harness/gen_dxfspec.py in pure Python: single and several images with each value given or omitted, both sides of every bound, bitonal images, and 7 background and 5 plotted fade values with 9 refused fade inputs",
        "the command prompts, the Properties palette values, applying the values to the drawing display, and rounding of the faded colour to display pixels")
    row("D8-AUTOCAD-XREF-0046", "xref0046", "FamDxfSpecXref0046", "dxf::AdjustMedia",
        "Adjusting PDF underlays, modelled by dxf::AdjustMedia: contrast and fade are whole numbers 0 to 100 and monochrome is 0 or 1; for one selected underlay a value not given keeps the current one; for several underlays contrast not given is 75 while fade and monochrome must be given; brightness does not apply to an underlay; a value out of range, a current value out of range or not set, or no selected underlay is refused.",
        "table cases generated by tools/xo/family_harness/gen_dxfspec.py in pure Python: single and several underlays with each value given or omitted, both sides of every bound, and refused current values",
        "the command prompt, the Properties palette values and applying the values to the underlay display")
    row("D8-AUTOCAD-XREF-0020", "xref0020", "FamDxfSpecXref0020", "dxf::AdjustMedia",
        "Value ranges of image and underlay adjustment, modelled by dxf::AdjustMedia: raster images take brightness, contrast and fade, PDF, DGN and DWF underlays take contrast, fade and monochrome (0 or 1), all whole numbers from 0 to 100, and a value outside 0 to 100, a value that does not apply to the kind, or a monochrome value other than 0 or 1 is refused.",
        "table cases generated by tools/xo/family_harness/gen_dxfspec.py in pure Python: the four adjustable kinds with values 0, 1, 99 and 100 accepted, 101 and -2 refused for each field, and the not-applicable fields",
        "the commands and dialogs, the Properties palette, and how each underlay type draws the adjusted values")
    row("D8-AUTOCAD-XREF-0019", "xref0019", "FamDxfSpecXref0019", "dxf::DimFromSetting and dxf::SettingFromDim",
        "Dimming of reference drawings, modelled by dxf::DimFromSetting and dxf::SettingFromDim: the setting is a whole number from -90 to 90; a positive value is on with that percentage (fraction = value / 100), zero is off, a negative value is off but keeps its magnitude, and the inverse gives the setting back (the amount when on, minus the amount when off); a setting outside -90 to 90 is refused.",
        "table cases generated by tools/xo/family_harness/gen_dxfspec.py in pure Python: nine settings across both signs and both bounds, five refused settings and six inverse cases",
        "how the dimming is drawn on reference objects, the separate fade control of underlays, and persisting the setting")


def row_cases_key(r):
    return r["key"]


# --------------------------------------------------------------------------------------------------------------------------- emit
def cs(s):
    out = []
    for ch in s:
        o = ord(ch)
        if ch == "\\":
            out.append("\\\\")
        elif ch == '"':
            out.append('\\"')
        elif ch == "\t":
            out.append("\\t")
        elif ch == "\n":
            out.append("\\n")
        elif ch == "\r":
            out.append("\\r")
        elif o < 32 or o > 126:
            raise ValueError("non-ascii or control character in a case string: %r" % s)
        else:
            out.append(ch)
    return '"' + "".join(out) + '"'


def add_section_names():
    for k in ("dwg0106", "dwg0107"):
        CASES[k] = [(l, g_, t_, i_, (["name=CLASSES"] + w_) if (i_[0] == "section_build" and not r_) else w_, r_) for (l, g_, t_, i_, w_, r_) in CASES[k]]
    for k in ("dwg0104", "dwg0029"):
        CASES[k] = [(l, g_, t_, i_, (["name=HEADER"] + w_) if (i_[0] == "build" and not r_) else w_, r_) for (l, g_, t_, i_, w_, r_) in CASES[k]]


def emit():
    build_objects()
    build_classes()
    build_header()
    build_paths()
    build_names()
    build_tree()
    build_adjust()
    add_section_names()
    define_rows()
    data = ["// GENERATED by tools/xo/family_harness/gen_dxfspec.py - do not edit; regenerate with the script.",
            "// Expected values come from the Python models in the generator (written from the public group layouts, the Julian day number and posix path arithmetic), not from the C++ under test.",
            "#pragma once", '#include "../fam_dxfspec_types.h"', "", "namespace fam_dxfspec {", ""]
    tests = ["// GENERATED by tools/xo/family_harness/gen_dxfspec.py - do not edit; regenerate with the script.",
             "// One registered test per Register row; each runs only its own row's cases from data/fam_dxfspec_data.h through fam_dxfspec_support.h.",
             '#include "data/fam_dxfspec_data.h"', '#include "fam_dxfspec_support.h"', '#include "test_registry.h"', ""]
    rows_json = []
    for r in ROWS_DEF:
        cases = CASES[r["key"]]
        v = sum(1 for c in cases if not c[5])
        rf = sum(1 for c in cases if c[5])
        data.append("static const std::vector<Case> k%sc = {" % r["key"])
        for lab, grp, tol, ins, want, refuse in cases:
            data.append("    {%s, %d, %s, {%s}, {%s}, %s}," % (cs(lab), grp, repr(float(tol)), ", ".join(cs(x) for x in ins), ", ".join(cs(x) for x in want), "true" if refuse else "false"))
        data.append("};")
        data.append("")
        rid = r["rid"]
        runner = "RunObjects" if r["key"].startswith("dwg") else "RunXref"
        if r["key"] in ("dwg0106", "dwg0107"):
            runner = "RunClasses"
        if r["key"] in ("dwg0104", "dwg0029"):
            runner = "RunHeader"
        tests += ["D8_EXTRA_TEST(%s) {" % r["name"], "  const std::vector<fam_dxfspec::Case>& cases = fam_dxfspec::k%sc;" % r["key"],
                  "  // clause: %s c1" % rid, '  fam_dxfspec::CheckGroup("%s", cases, fam_dxfspec::%s, 1);' % (rid, runner),
                  "  // clause: %s c2" % rid, '  fam_dxfspec::CheckGroup("%s", cases, fam_dxfspec::%s, 2);' % (rid, runner), "}", ""]
        tolr = {"class": "EXACT", "threshold": "every compared text equal"} if not any(c[2] for c in cases) else \
            {"class": "ABSOLUTE", "threshold": "texts equal; numbers equal as doubles (Julian dates, day fractions) or within 1e-12 of max(1, |expected|) (adjustment ranges), as stated per case in the table"}
        rows_json.append({"id": rid, "test": "extra::" + r["name"], "op": r["op"], "name": r["name"], "statement": r["statement"],
                          "corpus": "%d value cases and %d refusal cases; %s" % (v, rf, r["corpus_extra"]), "tolerance": tolr, "rest": r["rest"],
                          "clauses": [{"id": "c1", "text": "the value cases of the table give exactly the result of the stated model (texts equal, numbers within the stated tolerance)"},
                                      {"id": "c2", "text": "the edge cases of the table (empty inputs, unrelated or repeated parts, boundary values on both sides) give the stated result, and each refusal case (a single change to a valid input, wrong order, missing or extra parts, a value out of range) is refused with std::invalid_argument and no result"}]})
    data.append("}  // namespace fam_dxfspec")
    return "\n".join(data) + "\n", "\n".join(tests) + "\n", json.dumps(rows_json, indent=1, ensure_ascii=False) + "\n"


def main():
    d, t, r = emit()
    outs = ((DATA, d), (TESTS, t), (ROWS, r))
    if "--check" in sys.argv:
        bad = [p for p, c in outs if not os.path.exists(p) or open(p, encoding="utf-8").read() != c]
        if bad:
            print("differs:", bad)
            sys.exit(1)
        print("ok")
        return
    for p, c in outs:
        with open(p, "w", encoding="utf-8", newline="\n") as f:
            f.write(c)
    n = sum(len(v) for v in CASES.values())
    print("rows %d, cases %d" % (len(ROWS_DEF), n))


if __name__ == "__main__":
    main()
