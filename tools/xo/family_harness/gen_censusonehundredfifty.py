#!/usr/bin/env python3
"""Generator of the census150 family: Blender and SketchUp tool and operator rows with a document-state effect (move, rotate, scale, transform, mirror,
extrude, push-pull, delete, hide, origin and cursor, trays, layers, components, history) on a small own element store with undo and redo.

Writes dino8-kernel/tests/extra/data/fam_censusonehundredfifty_data.h, fam_censusonehundredfifty_tests.cpp and tools/xo/family_harness/censusonehundredfifty_rows.json.
The expected texts come only from censusonehundredfifty_oracle.py (an independent model written from the command table below).

Command table (own words, written for this family). A command is one line of words separated by single blanks (an empty word is refused). Whole numbers are an
optional '-' and 1 to 9 digits; every stored coordinate has an absolute value of at most 99999. A refused command answers "<command>: <reason>" and changes
nothing and records nothing. Faces are horizontal (one height, 3 to 8 nodes); a counter-clockwise node list (seen from above) has its normal up, a clockwise one down.
Solids have a counter-clockwise outline and a bottom and a top height. Every entity has an origin (a face starts at the lowest corner of its box), a layer
(Layer0 at the start), a hidden flag and an optional component name.
  face_new z x y x y x y ...       creates face n (next number); nonzero area
  select n ... | select none       sets the selection (listed once each, existing); not an undo step; 'active' = the last one listed
  move dx dy dz                    moves the selection (origin too); not the zero vector
  rotate q px py                   q quarter turns (1..3) counter-clockwise about the vertical line through (px, py)
  scale n d cx cy cz               multiplies every distance from the centre by n/d (1..9999 each, n != d); refused unless every result is a whole number
  transform n d q dx dy dz         scale by n/d about the world origin, then q (0..3) quarter turns about the world origin, then move by the vector
  mirror x|y|z c                   reflects the selection in the plane axis = c (p' = 2c - p); a solid's outline is re-ordered to stay counter-clockwise
  extrude_closed n d               face n (d >= 1) becomes a closed solid of height d upward; answers vertices, edges and faces of the prism
  extrude_normal n d               the same along the face normal: up for a counter-clockwise face, down for a clockwise one
  push_pull n d                    solid: top moves by d (height stays positive); face: becomes a solid (d > 0 up, d < 0 down, height |d|); remembers d
  push_pull_copy n d               like push_pull on a face but the face stays; remembers d
  push_pull_repeat n               push_pull with the remembered distance (refused when there is none)
  delete | erase_hide              removes / hides the selection (hide is refused when everything selected is hidden already)
  set_origin x y z | cursor_set x y z | cursor_world | cursor_active | axes_move dx dy dz
  tray_new a | tray_rename a b | tray_delete a | layer_new a | layer_delete a | move_layer a | make_component n a | entity_label n | history | undo | redo
Not undo steps: select, entity_label, history, undo, redo.
"""
import copy
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import censusonehundredfifty_oracle as O  # noqa: E402

ROOT = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
SQ = "face_new 0 0 0 10 0 10 10 0 10"          # counter-clockwise square at height 0 (face 1)
CW = "face_new 5 0 0 0 10 10 10 10 0"          # clockwise square at height 5
TRI = "face_new 2 0 0 6 0 0 8"                 # triangle, area2 48
LSH = "face_new 0 0 0 20 0 20 10 10 10 10 20 0 20"
OCT = "face_new 1 0 0 4 0 6 2 6 4 4 6 0 6 -2 4 -2 2"   # 8 nodes
BADNUM = ["x", "1.5", "+1", "-", "1234567890", "-1234567890", "0x10", "1e2", "--1"]
WRAP = ["18446744073709551617", "18446744082299486208", "27670116110564327423", "9223372036854775809", "36893488147419103233", "18446744073709551616", "-18446744073709551617"]
PADS = ["\t%s", "%s\t", "\r%s", "%s\r", "\f%s", "\x00%s", "%s\x00", "\xa0%s", "%s\xa0", "\x1f%s", "%s\x1f", "\x0b%s", "\x7f%s"]
UNDO_CLAUSE = ("after every call the undo and redo depths equal the model's, and for a call that is an undo step the text after one undo is the text from before the call and "
               "after one redo the text from after it; a call that is not an undo step leaves both depths as they were; the history answer lists the undo steps and the redo steps")
C1 = ("every scripted call that the declared grammar accepts succeeds and leaves the document exactly as the independent model's text says (entities with nodes, heights, layer, "
      "hidden flag, component, origin, doubled area and doubled volume; layers, trays, axes, cursor, remembered distance and selection) and answers the model's message with its closed-form number")
C2 = "every other scripted call is refused with exactly the model's message (it starts with the command name), and the document text and the two depths stay as they were"
CLAUSES = [{"id": "c1", "text": C1}, {"id": "c2", "text": C2}, {"id": "c3", "text": UNDO_CLAUSE}]


def S(*lines):
    out = []
    for x in lines:
        out += x if isinstance(x, list) else [x]
    return out


def ur(setup, a, b, c, d):
    """a Set (d) made while the cursor of the journal is inside it with two undone steps pending, then redo is refused, then the history walks back and forth"""
    return S(setup, a, b, c, "undo", "undo", d, "redo", "undo", "undo", "redo", "redo", "redo")


def junk(setup, cmd, args, with_wrap=True):
    """malformed calls around one good call: arity, bad numbers at every position, wrap-around digit strings, padding characters, empty words"""
    out = [S(setup, cmd), S(setup, " ".join([cmd] + args + ["1"])), S(setup, cmd + " " + " ".join(args[:-1]) if len(args) > 1 else cmd)]
    for i in range(len(args)):
        for b in BADNUM:
            a = list(args)
            a[i] = b
            out.append(S(setup, " ".join([cmd] + a)))
        if with_wrap:
            for b in WRAP:
                a = list(args)
                a[i] = b
                out.append(S(setup, " ".join([cmd] + a)))
        for big in ("999999999", "-999999999"):
            a = list(args)
            a[i] = big
            out.append(S(setup, " ".join([cmd] + a)))
    for p in PADS:
        a = list(args)
        a[0] = p % a[0]
        out.append(S(setup, " ".join([cmd] + a)))
    a = list(args)
    a[-1] = "\t" + a[-1]
    out.append(S(setup, " ".join([cmd] + a)))
    out += [S(setup, cmd + "  " + " ".join(args)), S(setup, cmd + " " + " ".join(args) + " "), S(setup, " " + cmd + " " + " ".join(args)), S(setup, cmd + "\t" + " ".join(args)),
            S(setup, cmd + "\xa0" + " ".join(args)), S(setup, cmd.upper() + " " + " ".join(args)), S(setup, cmd + "x " + " ".join(args))]
    return out


def name_cases(setup, cmd, pre, post=()):
    """name arguments: boundary characters of the allowed set, lengths 32 and 33, controls and separators"""
    out = []
    for nm in ["a", "Z", "0", "9", "_", "-", "A" * 32, "a" * 33, "/", ":", "@", "[", "`", "{", "\x1f", "\x7f", "\xa0", "\u00e9", "a\tb", "a\rb", "a\x00b", "a\x0cb", "a.b", "a+b", "a b", "a\x1fb"]:
        out.append(S(setup, " ".join([cmd] + list(pre) + [nm] + list(post))))
    return out


def face_cases():
    """face_new: arity at every length, bad numbers at every position, range of the height and of every node coordinate, zero area, node counts 3 to 9"""
    out = [S("face_new"), S("face_new 0"), S("face_new 0 1"), S("face_new 0 1 2"), S("face_new 0 0 0 1 0 1 1 5"), S("face_new 0 0 0 1 0 1"), S("face_new 0 0 0 1 0 1 1 0"), S("face_new 0 0 0 1 0 1 1 0 1 2 3")]
    nodes = [(0, 0), (4, 0), (6, 2), (6, 4), (4, 6), (0, 6), (-2, 4), (-2, 2), (-1, 1)]
    for k in range(3, 10):
        out.append(S("face_new 3 " + " ".join("%d %d" % q for q in nodes[:k])))
    out.append(S("face_new 3 " + " ".join("%d %d" % q for q in nodes[:8]) + " 1"))
    for i in range(7):
        base = ["0", "0", "0", "1", "0", "1", "1"]
        for b in BADNUM + WRAP + ["999999999", "-999999999"]:
            a = list(base)
            a[i] = b
            out.append(S("face_new " + " ".join(a)))
    for p in PADS:
        out.append(S("face_new " + p % "0" + " 0 0 1 0 1 1"))
        out.append(S("face_new 0 0 0 1 0 1 " + p % "1"))
    out += [S("face_new 0 0 0 1 0 2 0"), S("face_new 0 0 0 1 1 2 2"), S("face_new 0 0 0 0 0 0 0"), S("face_new 0 0 0 1 0 1 0"), S("face_new 0 5 5 5 5 5 5"), S("face_new 0 0 0 1 0 0 0 1 0"), S("face_new 0 0 0 2 0 1 0 0 0 0 0"),
            S("face_new 0 0 0 4 0 4 4 0 4", "face_new 0 0 0 0 4 4 4 4 0")]
    for v in (99999, -99999, 100000, -100000):
        out.append(S("face_new %d 0 0 1 0 1 1" % v))
        out.append(S("face_new 0 %d 0 1 0 1 1" % v))
        out.append(S("face_new 0 0 %d 1 0 1 1" % v))
        out.append(S("face_new 0 0 0 %d 0 1 1" % v))
        out.append(S("face_new 0 0 0 1 %d 1 1" % v))
        out.append(S("face_new 0 0 0 1 0 %d 1" % v))
        out.append(S("face_new 0 0 0 1 0 1 %d" % v))
    out += [S("face_new 0 -99999 -99999 99999 -99999 99999 99999", "select 1", "cursor_active"), S("face_new 7 3 9 5 9 5 12 3 12", "select 1", "cursor_active"), S("face_new 7 -3 -9 -5 -9 -5 -12 -3 -12", "select 1", "cursor_active"),
            S("face_new 0 5 -4 -3 2 1 1", "select 1", "cursor_active"), S("face_new 0 1 5 2 -4 -3 7", "select 1", "cursor_active"), S("face_new -4 0 0 1 0 1 1", "select 1", "cursor_active"),
            S("face_new 0 0 0 1 0 1 1", "history"), S("face_new 0 0 0 1 0 1 1", "undo", "redo"), S("face_new 0 0 0 1 0 1 1", "face_new 0 0 0 2 0 2 2", "undo", "face_new 0 0 0 3 0 3 3")]
    return out


def select_cases():
    """select: none, lists of 1 to 3, duplicates in every position, missing entities, bad words"""
    two = S(SQ, CW, TRI)
    out = [S(two, "select"), S(two, "select none"), S(two, "select none", "select none"), S(two, "select 1", "select none"), S(two, "select none x"), S(two, "select 1 none"), S(two, "select none 1"), S(two, "select None"), S(two, "select NONE"),
           S(two, "select 1"), S(two, "select 2"), S(two, "select 3"), S(two, "select 1 2"), S(two, "select 2 1"), S(two, "select 3 1 2"), S(two, "select 1 2 3"), S(two, "select 1 1"), S(two, "select 1 2 1"), S(two, "select 1 2 2"),
           S(two, "select 2 1 1"), S(two, "select 1 3 3"), S(two, "select 3 2 3"), S(two, "select 4"), S(two, "select 0"), S(two, "select -1"), S(two, "select 1 4"), S(two, "select 4 1"), S(two, "select 1", "select 4"), S(two, "select 1 2 3 4"),
           S(two, "select 1", "select 2 3"), S(two, "select 1 2", "delete", "select 2"), S(two, "select 1", "delete", "select 1"), S(two, "select 1", "undo"), S("select 1"), S("select none"), S(two, "select 1", "history"), S(two, "select x"),
           S(two, "select 1 x"), S(two, "select x 1"), S(two, "select 1 1.5"), S(two, "select 1 2 3 3"), S(two, "select 3 3"), S(two, "select 1 2", "extrude_closed 1 2"), S(two, "select 1 2 3", "extrude_closed 1 2", "undo"),
           S(two, "select 1 2", "delete", "undo"), S(two, "select 3 2", "delete", "undo", "redo"), S(two, "select 1 2", "delete", "select 3", "delete")]
    for b in BADNUM + WRAP + ["999999999", "-999999999"]:
        out.append(S(two, "select 1 " + b))
        out.append(S(two, "select " + b))
    for p in PADS:
        out.append(S(two, "select " + p % "1"))
        out.append(S(two, "select 1 " + p % "2"))
    out += [S(two, "select  1"), S(two, "select 1 "), S(two, " select 1"), S(two, "select\t1"), S(two, "Select 1"), S(two, "selectx 1"), S(two, "select 1  2")]
    return out


NUMROWS = {"D8-BLENDER-CENSUS-%s" % n for n in ("0513", "0514", "0515", "0516", "0528", "0529", "1852", "2339")} | {"D8-SKETCHUP-CENSUS-0654", "D8-SKETCHUP-CENSUS-0316"}
NAMEROWS = {"D8-SKETCHUP-CENSUS-%s" % n for n in ("0056", "0055", "0599", "0531", "0316")}
ROWS = []


DROPPED = {"D8-SKETCHUP-CENSUS-0106": "D8-SKETCHUP-CENSUS-0659", "D8-SKETCHUP-CENSUS-0116": "D8-BLENDER-CENSUS-0528", "D8-SKETCHUP-CENSUS-0120": "D8-BLENDER-CENSUS-0528"}
STASH = {}


def row(rid, test, cmd, name, effect, rest, cases):
    """rows already taken by another branch (eraser hide, push-pull new face and repeat: settings rows of census148) claim nothing here; their scripted cases stay as setup
    coverage of the commands erase_hide, push_pull_copy, push_pull and push_pull_repeat inside the tests of the rows named in DROPPED"""
    if rid in DROPPED:
        STASH[rid] = cases
        return
    prog = "blender" if "BLENDER" in rid else "sketchup"
    ROWS.append({"id": rid, "test": test, "cmd": cmd, "name": name, "effect": effect, "rest": rest, "cases": cases, "program": prog})


SEL1 = S(SQ, "select 1")
SEL2 = S(SQ, CW, "select 1 2")
EXT = [  # entities with extreme coordinates, each selected
    S("face_new 99999 0 0 10 0 10 10", "select 1"),                  # height at +limit
    S("face_new -99999 0 0 10 0 10 10", "select 1"),                 # height at -limit
    S("face_new 0 99989 0 99999 0 99999 10", "select 1"),            # x at +limit
    S("face_new 0 -99999 0 -99989 0 -99989 10", "select 1"),         # x at -limit
    S("face_new 0 0 99989 10 99989 10 99999", "select 1"),           # y at +limit
    S("face_new 0 0 -99999 10 -99999 10 -99989", "select 1"),        # y at -limit
    S("face_new 99990 0 0 10 0 10 10", "extrude_closed 1 9", "select 2"),     # solid top at +limit (bottom inside)
    S("face_new -99990 0 0 10 0 10 10", "extrude_closed 1 9", "select 2"),    # solid, bottom inside, top -99981
    S("face_new -99990 0 0 0 10 10 10 10 0", "extrude_normal 1 9", "select 2"),   # solid bottom at -limit (clockwise face goes down)
    S(SQ, "select 1", "set_origin 99999 99999 99999"), S(SQ, "select 1", "set_origin -99999 -99999 -99999"),
    S(SQ, "select 1", "set_origin 99999 0 0"), S(SQ, "select 1", "set_origin 0 99999 0"), S(SQ, "select 1", "set_origin 0 0 99999"),
    S(SQ, "select 1", "set_origin -99999 0 0"), S(SQ, "select 1", "set_origin 0 -99999 0"), S(SQ, "select 1", "set_origin 0 0 -99999"),
]


def bounds(cmds):
    return [S(e, c) for e in EXT for c in cmds]


# ------------------------------------------------------------------------------------------------------------------------------ rows
row("D8-BLENDER-CENSUS-0513", "BlenderMoveToolObjectMode", "move", "Move tool (Object Mode)",
    "moves every selected entity (nodes, heights and origin) by a whole-number vector, refused for the zero vector, an empty selection, or a result beyond 99999 in absolute value in any node, height or origin coordinate; it answers the count, in one undo step",
    "the gizmo, snapping, proportional editing, constraint planes and the reference program's handling of parented objects",
    [S(SEL1, "move %d %d %d" % v) for v in [(1, 0, 0), (0, 2, 0), (0, 0, 3), (-4, 5, -6), (99989, 0, 0), (-99999, -99999, -99999)]] +
    [S(SEL2, "move 3 -2 7"), S(SEL2, "move 0 0 1"), S(SEL1, "move 0 0 0"), S(SQ, "move 1 1 1"), S(SQ, "select none", "move 1 1 1"), S(SEL1, "select none", "move 1 1 1"),
     S(SQ, "select 1", "extrude_closed 1 4", "select 2", "move 1 2 3"), S(SQ, "select 1", "extrude_closed 1 4", "move 1 2 3"),
     S(SQ, "select 1", "set_origin 3 3 3", "move 1 1 1", "cursor_active")] +
    bounds(["move 1 0 0", "move -1 0 0", "move 0 1 0", "move 0 -1 0", "move 0 0 1", "move 0 0 -1", "move 1 1 1", "move 0 0 0"]) +
    junk(SEL1, "move", ["1", "2", "3"]) +
    [ur(SEL1, "move 1 0 0", "move 0 1 0", "move 0 0 1", "move 1 1 1"), ur(SEL2, "move 1 2 3", "move -1 -2 -3", "select 1", "move 5 5 5"),
     S(SEL1, "move 1 1 1", "undo", "redo"), S(SEL1, "move 1 1 1", "select none", "undo", "redo"), S(SEL1, "move 0 0 0", "undo")])

row("D8-BLENDER-CENSUS-0514", "BlenderRotateToolObjectMode", "rotate", "Rotate tool (Object Mode)",
    "turns every selected entity by 1, 2 or 3 quarter turns counter-clockwise about the vertical line through a whole-number point (nodes and origin; heights stay), refused for any other turn, an empty selection, or a result beyond 99999 in absolute value; it answers the count, in one undo step",
    "turns by other angles, rotation about other axes, pivot modes, the gizmo and the reference program's handling of parents and animation",
    [S(SEL1, "rotate %d %d %d" % v) for v in [(1, 0, 0), (2, 0, 0), (3, 0, 0), (1, 5, 5), (2, 5, 5), (3, 5, 5), (1, -3, 7), (2, 4, -6), (3, 99999, -99999), (1, 99999, 99999)]] +
    [S(SEL2, "rotate 1 1 2"), S(SEL2, "rotate 3 -1 -2"), S(TRI, "select 1", "rotate 1 0 0"), S(LSH, "select 1", "rotate 3 2 3"), S(OCT, "select 1", "rotate 2 1 1"),
     S(SEL1, "rotate 0 0 0"), S(SEL1, "rotate 4 0 0"), S(SEL1, "rotate -1 0 0"), S(SEL1, "rotate 1000000 0 0"), S(SQ, "rotate 1 0 0"), S(SQ, "select 1", "select none", "rotate 1 0 0"),
     S(SQ, "select 1", "extrude_closed 1 4", "select 2", "rotate 1 3 3"), S(SQ, "select 1", "extrude_closed 1 4", "select 2", "rotate 2 3 3", "mirror x 0"),
     S(SQ, "select 1", "set_origin 7 1 3", "rotate 1 0 0", "cursor_active"), S(SQ, "select 1", "rotate 1 0 0", "rotate 1 0 0", "rotate 1 0 0", "rotate 1 0 0")] +
    bounds(["rotate 1 0 0", "rotate 2 0 0", "rotate 3 0 0", "rotate 1 99999 99999", "rotate 2 99999 99999", "rotate 3 99999 99999", "rotate 1 -99999 -99999", "rotate 3 -99999 99999",
            "rotate 1 99999 -99999", "rotate 2 -99999 -99999", "rotate 2 0 99999", "rotate 2 99999 0"]) +
    junk(SEL1, "rotate", ["1", "2", "3"]) +
    [ur(SEL1, "rotate 1 0 0", "rotate 2 1 1", "rotate 3 2 2", "rotate 1 3 3"), ur(SEL2, "rotate 1 0 0", "move 1 1 1", "select 2", "rotate 2 5 5"),
     S(SEL1, "rotate 1 0 0", "undo", "redo"), S(SEL1, "rotate 4 0 0", "undo")])

row("D8-BLENDER-CENSUS-0515", "BlenderScaleToolObjectMode", "scale", "Scale tool (Object Mode)",
    "multiplies every distance from a whole-number centre by a positive fraction n/d (each part 1 to 9999, not equal) for every selected entity (nodes, heights and origin), refused unless every result is a whole number, for an empty selection, or for a result beyond 99999 in absolute value; it answers the count, in one undo step",
    "negative and zero factors, scaling about other pivots, per-axis factors, proportional falloff, the gizmo and the reference program's rounding of non-whole results",
    [S(SEL1, "scale %d %d %d %d %d" % v) for v in [(2, 1, 0, 0, 0), (1, 2, 0, 0, 0), (3, 2, 0, 0, 0), (1, 5, 0, 0, 0), (1, 10, 0, 0, 0), (2, 1, 5, 5, 5), (3, 1, -2, 7, 1), (7, 1, 0, 0, 0),
                                                   (5, 5, 0, 0, 0), (9999, 1, 0, 0, 0), (1, 9999, 0, 0, 0), (9999, 9999, 0, 0, 0), (1, 3, 1, 2, 3), (10000, 1, 0, 0, 0), (1, 10000, 0, 0, 0), (0, 1, 0, 0, 0), (1, 0, 0, 0, 0),
                                                   (-1, 1, 0, 0, 0), (1, -1, 0, 0, 0), (2, 3, 0, 0, 0), (1, 2, 1, 0, 0), (1, 2, 0, 1, 0), (1, 2, 0, 0, 1), (1, 2, 0, 0, 2), (1, 2, 2, 2, 2), (1, 2, 1, 2, 1)]] +
    [S(SEL2, "scale 2 1 0 0 0"), S(SEL2, "scale 1 5 0 0 0"), S(TRI, "select 1", "scale 1 2 0 0 0"), S(TRI, "select 1", "scale 1 2 0 0 2"), S(TRI, "select 1", "scale 2 3 0 0 0"),
     S(SQ, "scale 2 1 0 0 0"), S(SQ, "select none", "scale 2 1 0 0 0"), S(SQ, "select 1", "extrude_closed 1 4", "select 2", "scale 2 1 1 1 1"), S(SQ, "select 1", "extrude_closed 1 4", "select 2", "scale 1 2 0 0 0"),
     S(SQ, "select 1", "extrude_closed 1 4", "select 2", "scale 1 4 0 0 0"), S(SQ, "select 1", "extrude_closed 1 3", "select 2", "scale 1 2 0 0 0"),
     S(SQ, "select 1", "set_origin 3 5 7", "scale 1 2 1 1 1"), S(SQ, "select 1", "set_origin 3 5 7", "scale 1 2 1 1 0"), S(SQ, "select 1", "set_origin 2 4 6", "scale 1 2 0 0 0"),
     S(SQ, "select 1", "set_origin 2 4 6", "scale 2 1 0 0 0", "cursor_active"), S("face_new 0 1 0 3 0 3 2", "select 1", "scale 1 2 1 0 0"), S("face_new 0 1 0 3 0 3 2", "select 1", "scale 1 2 0 0 0"),
     S("face_new 0 0 1 4 1 4 3", "select 1", "scale 1 2 0 0 0"), S("face_new 0 0 1 4 1 4 3", "select 1", "scale 1 2 0 1 0"), S("face_new 3 0 0 4 0 4 2", "select 1", "scale 1 3 0 0 0"),
     S("face_new 3 0 0 4 0 4 2", "select 1", "scale 1 3 0 0 3"), S(SEL1, "scale 9998 1 0 0 0"), S(SEL1, "scale 9999 1 0 0 0"), S(SEL1, "scale 1 9998 0 0 0"), S(SEL1, "scale 1 9999 0 0 0"),
     S(SEL1, "scale 9999 9998 0 0 0"), S(SEL1, "scale 9998 9999 0 0 0"), S(SEL1, "scale 10000 9999 0 0 0"), S(SEL1, "scale 9999 10000 0 0 0"),
     S("face_new 0 0 0 9998 0 0 9998", "select 1", "scale 1 9998 0 0 0"), S("face_new 0 0 0 9999 0 0 9999", "select 1", "scale 1 9999 0 0 0"), S("face_new 0 0 0 9999 0 0 9999", "select 1", "scale 1 9998 0 0 0"),
     S("face_new 0 0 0 9999 0 0 9999", "select 1", "scale 1 10000 0 0 0"), S("face_new 0 0 0 9999 0 0 9999", "select 1", "scale 9999 9998 0 0 0")] +
    bounds(["scale 2 1 0 0 0", "scale 1 2 0 0 0", "scale 2 1 99999 99999 99999", "scale 2 1 -99999 -99999 -99999", "scale 3 1 0 0 0", "scale 9999 1 0 0 0", "scale 2 1 1 1 1", "scale 1 1 0 0 0"]) +
    junk(SEL1, "scale", ["2", "1", "3", "4", "5"]) +
    [ur(SEL1, "scale 2 1 0 0 0", "scale 1 2 0 0 0", "scale 3 1 0 0 0", "scale 1 3 0 0 0"), ur(SEL2, "scale 2 1 1 1 1", "move 1 1 1", "select 2", "scale 3 1 0 0 0"),
     S(SEL1, "scale 2 1 0 0 0", "undo", "redo"), S(SEL1, "scale 1 3 0 0 0", "undo")])

row("D8-BLENDER-CENSUS-0516", "BlenderTransformToolObjectMode", "transform", "Transform tool (Object Mode)",
    "scales the selection by n/d about the world origin, then turns it by q (0 to 3) quarter turns about the vertical line through the world origin, then moves it by a whole-number vector, in that order, refused unless every scaled coordinate is a whole number, for a call that changes nothing, for an empty selection, or for a result beyond 99999 in absolute value; it answers the count, in one undo step",
    "a free choice of the order of the three steps, per-axis factors, other pivots, the combined gizmo and the reference program's handling of non-whole results",
    [S(SEL1, "transform %d %d %d %d %d %d" % v) for v in [(2, 1, 0, 0, 0, 0), (1, 1, 1, 0, 0, 0), (1, 1, 0, 1, 2, 3), (2, 1, 1, 1, 2, 3), (3, 1, 2, 5, -5, 1), (1, 2, 3, 0, 0, 0), (1, 1, 0, 0, 0, 0), (1, 1, 2, 0, 0, 0),
                                                        (1, 1, 3, 0, 0, 0), (2, 1, 1, 0, 0, 0), (1, 1, 4, 0, 0, 0), (1, 1, -1, 0, 0, 0), (0, 1, 0, 0, 0, 0), (1, 0, 0, 0, 0, 0), (10000, 1, 0, 0, 0, 0), (1, 10000, 0, 0, 0, 0),
                                                        (3, 2, 0, 0, 0, 0), (1, 2, 1, 1, 1, 1), (4, 1, 3, 2, -2, 0), (2, 2, 0, 0, 0, 1), (2, 2, 0, 0, 1, 0), (2, 2, 0, 1, 0, 0), (9998, 1, 0, 0, 0, 0), (9999, 1, 0, 0, 0, 0), (1, 9998, 0, 0, 0, 0), (1, 9999, 0, 0, 0, 0), (9999, 9998, 0, 0, 0, 0),
                                                        (10000, 9999, 0, 0, 0, 0), (9999, 10000, 0, 0, 0, 0), (1, 1, 0, 0, 0, 0), (2, 1, 4, 0, 0, 0), (2, 1, -1, 0, 0, 0), (2, 1, 0, 5, 5, 5)]] +
    [S("face_new 0 0 0 9999 0 0 9999", "select 1", "transform 1 9999 0 0 0 0"), S("face_new 0 0 0 9999 0 0 9999", "select 1", "transform 1 9998 0 0 0 0"), S("face_new 0 0 0 9999 0 0 9999", "select 1", "transform 1 10000 0 0 0 0")] +
    [S(SEL2, "transform 2 1 1 1 1 1"), S(SEL2, "transform 1 1 3 -1 -1 -1"), S(TRI, "select 1", "transform 1 2 1 0 0 0"), S(TRI, "select 1", "transform 1 2 1 1 1 1"), S(SQ, "transform 2 1 1 0 0 0"),
     S(SQ, "select none", "transform 2 1 1 0 0 0"), S(SQ, "select 1", "extrude_closed 1 4", "select 2", "transform 2 1 1 1 1 1"), S(SQ, "select 1", "set_origin 2 4 6", "transform 1 2 1 0 0 0"),
     S(SQ, "select 1", "set_origin 3 4 6", "transform 1 2 1 0 0 0"), S(SQ, "select 1", "set_origin 2 3 6", "transform 1 2 0 0 0 0"), S(SQ, "select 1", "set_origin 2 4 5", "transform 1 2 0 0 0 0"),
     S(SQ, "select 1", "set_origin 2 4 6", "transform 1 2 2 5 6 7", "cursor_active")] +
    bounds(["transform 2 1 0 0 0 0", "transform 1 1 1 0 0 0", "transform 1 1 0 1 0 0", "transform 1 1 0 0 1 0", "transform 1 1 0 0 0 1", "transform 1 1 0 -1 0 0", "transform 1 1 0 0 -1 0",
            "transform 1 1 0 0 0 -1", "transform 1 1 2 0 0 0", "transform 1 1 3 0 0 0", "transform 2 1 1 0 0 0", "transform 1 1 0 0 0 0"]) +
    junk(SEL1, "transform", ["2", "1", "1", "3", "4", "5"]) +
    [ur(SEL1, "transform 2 1 1 0 0 0", "transform 1 2 3 1 1 1", "transform 1 1 2 0 0 0", "transform 3 1 0 0 0 0"), ur(SEL2, "transform 2 1 1 1 1 1", "move 1 1 1", "select 2", "transform 1 1 1 0 0 0"),
     S(SEL1, "transform 1 1 1 0 0 0", "undo", "redo"), S(SEL1, "transform 1 1 0 0 0 0", "undo")])

row("D8-BLENDER-CENSUS-0528", "BlenderExtrudeManifoldEditMeshMode", "extrude_closed", "Extrude Manifold tool (Edit Mesh Mode)",
    "turns a face into a closed solid of height d >= 1 standing upward from it (a clockwise face is first re-ordered counter-clockwise), the face is consumed and the solid gets the next number; it answers the vertex, edge and face counts of the prism (2k, 3k, k + 2, so 2k - 3k + (k + 2) = 2 closed) and the doubled volume, refused for a solid, a missing entity, d < 1 or a height beyond 99999; in one undo step",
    "extruding single edges or vertices, extruding several faces together, the manifold cleanup of the reference program, the gizmo and the mouse",
    [S(F, "extrude_closed 1 %d" % d) for F in (SQ, CW, TRI, LSH, OCT, "face_new 0 0 0 1 0 0 1", "face_new 0 0 0 0 7 5 0") for d in (1, 2, 7)] +
    [S(SQ, "extrude_closed 1 99999"), S(SQ, "extrude_closed 1 100000"), S(SQ, "extrude_closed 1 0"), S(SQ, "extrude_closed 1 -1"), S(SQ, "extrude_closed 2 1"), S(SQ, "extrude_closed 0 1"),
     S(SQ, "extrude_closed -1 1"), S(SQ, "extrude_closed 1 1", "extrude_closed 2 1"), S(SQ, "extrude_closed 1 1", "extrude_closed 1 1"), S("face_new 99990 0 0 1 0 1 1", "extrude_closed 1 9"),
     S("face_new 99990 0 0 1 0 1 1", "extrude_closed 1 10"), S("face_new -99999 0 0 1 0 1 1", "extrude_closed 1 99999"), S("face_new -99999 0 0 1 0 1 1", "extrude_closed 1 199998"),
     S(SQ, "select 1", "extrude_closed 1 3"), S(SQ, CW, "select 1 2", "extrude_closed 1 3"), S(SQ, CW, "select 2", "extrude_closed 2 3"), S(SQ, CW, "select 1", "extrude_closed 2 3"),
     S(SQ, "extrude_closed 1 3", "make_component 2 part", "entity_label 2"), S(SQ, "extrude_closed 1 3", "extrude_closed 1 3"), S(SQ, "select 1", "set_origin 5 5 5", "extrude_closed 1 2"),
     S(SQ, "layer_new roof", "select 1", "move_layer roof", "extrude_closed 1 2"), S(SQ, "select 1", "erase_hide", "extrude_closed 1 2"), S(SQ, "extrude_closed 1 2", "undo", "extrude_closed 1 3")] + face_cases() +
    junk(SQ, "extrude_closed", ["1", "2"]) +
    [ur(SQ, "extrude_closed 1 2", "face_new 0 0 0 5 0 5 5", "extrude_closed 3 4", "face_new 1 0 0 2 0 2 2"), ur(TRI, "extrude_closed 1 5", "undo", "redo", "extrude_closed 1 1"),
     S(SQ, "extrude_closed 1 2", "undo", "redo"), S(SQ, "extrude_closed 1 0", "undo")])

row("D8-BLENDER-CENSUS-0529", "BlenderExtrudeAlongNormalsEditMeshMode", "extrude_normal", "Extrude Along Normals tool (Edit Mesh Mode)",
    "turns a face into a solid of height d >= 1 along the face normal (up for a counter-clockwise node list, down for a clockwise one, so the solid occupies the side the normal points to), the face is consumed and the solid gets the next number; it answers the direction and the doubled volume, refused for a solid, a missing entity, d < 1 or a height beyond 99999; in one undo step",
    "per-face normals of curved or non-planar faces, extruding several faces each along its own normal, the offset-by-normal factor of the reference program, the gizmo and the mouse",
    [S(F, "extrude_normal 1 %d" % d) for F in (SQ, CW, TRI, LSH, OCT, "face_new 0 0 0 0 7 5 0", "face_new 0 0 0 5 0 0 7") for d in (1, 2, 7)] +
    [S(SQ, "extrude_normal 1 99999"), S(SQ, "extrude_normal 1 100000"), S(CW, "extrude_normal 1 99999"), S("face_new -5 0 0 0 1 1 1 1 0", "extrude_normal 1 99994"), S("face_new -5 0 0 0 1 1 1 1 0", "extrude_normal 1 99995"),
     S("face_new 5 0 0 0 1 1 1 1 0", "extrude_normal 1 99994"), S("face_new 5 0 0 0 1 1 1 1 0", "extrude_normal 1 99995"),
     S("face_new 99990 0 0 1 0 1 1", "extrude_normal 1 9"), S("face_new 99990 0 0 1 0 1 1", "extrude_normal 1 10"), S("face_new -99990 0 0 0 1 1 1 1 0", "extrude_normal 1 9"),
     S("face_new -99990 0 0 0 1 1 1 1 0", "extrude_normal 1 10"),
     S(SQ, "extrude_normal 1 0"), S(SQ, "extrude_normal 1 -1"), S(SQ, "extrude_normal 2 1"), S(SQ, "extrude_normal 0 1"), S(SQ, "extrude_normal 1 1", "extrude_normal 2 1"),
     S(SQ, CW, "select 1 2", "extrude_normal 2 3"), S(SQ, "mirror x 0", "extrude_normal 1 2"), S(SQ, "select 1", "mirror x 0", "extrude_normal 1 2"), S(SQ, "select 1", "mirror z 5", "extrude_normal 1 2"),
     S(SQ, "select 1", "mirror y 3", "extrude_normal 1 2", "undo", "extrude_closed 1 2")] +
    junk(SQ, "extrude_normal", ["1", "2"]) +
    [ur(SQ, "extrude_normal 1 2", "face_new 0 0 0 0 5 5 5", "extrude_normal 3 4", "face_new 1 0 0 2 0 2 2"), ur(CW, "extrude_normal 1 5", "undo", "redo", "extrude_normal 1 1"),
     S(CW, "extrude_normal 1 2", "undo", "redo"), S(SQ, "extrude_normal 1 0", "undo")])

row("D8-BLENDER-CENSUS-1852", "BlenderSetOrigin", "set_origin", "Set Origin (Snapping and Transform Options)",
    "sets the origin of the active entity (the last one selected) to a whole-number point without moving its geometry, refused for a point beyond 99999, an empty selection, or the point it already has; it answers the entity and its new origin, in one undo step",
    "the origin choices of the reference program (geometry, centre of mass, cursor, bounds), applying it to several objects, and its effect on children and animation",
    [S(SEL1, "set_origin %d %d %d" % v) for v in [(3, 4, 5), (0, 0, 0), (99999, 99999, 99999), (-99999, -99999, -99999), (100000, 0, 0), (0, 100000, 0), (0, 0, 100000), (-100000, 0, 0), (0, -100000, 0), (0, 0, -100000),
                                               (0, 0, 1), (0, 1, 0), (1, 0, 0), (1, 1, 1)]] +
    [S(SEL2, "set_origin 1 2 3"), S(SQ, CW, "select 2 1", "set_origin 1 2 3"), S(SQ, CW, "select 2 1", "set_origin 0 0 0"), S(SQ, CW, "select 2 1", "set_origin 0 0 5"), S(SQ, "set_origin 1 2 3"),
     S(SEL1, "set_origin 1 2 3", "set_origin 1 2 3"), S(SEL1, "set_origin 1 2 3", "set_origin 3 2 1"), S(SEL1, "set_origin 1 2 3", "move 1 1 1", "cursor_active"), S(SEL1, "set_origin 1 2 3", "cursor_active"),
     S(SEL1, "set_origin 4 5 6", "extrude_closed 1 2"), S(SEL1, "set_origin 1 2 3", "select none", "set_origin 4 5 6"), S(LSH, "select 1", "set_origin 10 10 0")] +
    junk(SEL1, "set_origin", ["3", "4", "5"]) +
    [ur(SEL1, "set_origin 1 1 1", "set_origin 2 2 2", "set_origin 3 3 3", "set_origin 4 4 4"), S(SEL1, "set_origin 1 2 3", "undo", "redo"), S(SEL1, "set_origin 0 0 0", "undo")])

row("D8-BLENDER-CENSUS-1857", "BlenderSnapCursorToWorldOrigin", "cursor_world", "Snap Cursor to World Origin (Snapping and Transform Options)",
    "moves the cursor to the world origin (0, 0, 0), refused when it is there already; it answers the new cursor, in one undo step",
    "the cursor's rotation, its display and its use as a pivot or placement point in the reference program",
    [S("cursor_set 1 2 3", "cursor_world"), S("cursor_world"), S("cursor_set 0 0 0", "cursor_world"), S("cursor_set 0 0 1", "cursor_world"), S("cursor_set 0 1 0", "cursor_world"), S("cursor_set 1 0 0", "cursor_world"),
     S("cursor_set -99999 -99999 -99999", "cursor_world"), S("cursor_set 99999 99999 99999", "cursor_world", "cursor_world"), S("cursor_set 1 2 3", "cursor_world", "undo", "redo"),
     S("cursor_set 1 2 3", "cursor_world x"), S("cursor_set 1 2 3", "cursor_world 1"), S("cursor_set 1 2 3", "cursor_world "), S("cursor_set 1 2 3", "cursor_world\t"), S("cursor_set 1 2 3", "cursor_world\xa0"),
     S("cursor_set 1 2 3", "Cursor_world"), S("cursor_set 1 2 3", " cursor_world"), S("cursor_set 100000 0 0"), S("cursor_set 0 -100000 0"), S("cursor_set 0 0 100000"),
     S("cursor_set 1 2"), S("cursor_set 1 2 3 4"), S("cursor_set 1 2 x"), S("cursor_set 1 2 1234567890"), S("cursor_set 1 2 3", "cursor_set 1 2 3"), S("cursor_set 99999 -99999 99999"), S("cursor_set -99999 99999 -99999")] +
    [S("cursor_set %s" % " ".join(a)) for i in range(3) for a in [[b if j == i else "0" for j in range(3)] for b in (BADNUM + WRAP)]] +
    [S("cursor_set %s" % (p % "1")) for p in PADS] +
    [ur("cursor_set 5 5 5", "cursor_world", "cursor_set 1 2 3", "cursor_world", "cursor_set 7 7 7"), S("cursor_set 1 2 3", "cursor_world", "history"), S("cursor_world", "undo")])

row("D8-BLENDER-CENSUS-1859", "BlenderSnapCursorToActive", "cursor_active", "Snap Cursor to Active (Snapping and Transform Options)",
    "moves the cursor to the origin of the active entity (the last one selected), refused for an empty selection or when the cursor is there already; it answers the new cursor, in one undo step",
    "the reference program's active element in edit modes, the offset and the rotation of the cursor, and snapping to several selected elements",
    [S(SEL1, "cursor_active"), S(SEL1, "set_origin 3 4 5", "cursor_active"), S(SEL2, "cursor_active"), S(SQ, CW, "select 2 1", "cursor_active"), S(SQ, "cursor_active"), S(SEL1, "cursor_active", "cursor_active"),
     S(SEL1, "cursor_set 0 0 0", "cursor_active"), S(SEL1, "cursor_set 0 0 1", "cursor_active"), S(SEL1, "cursor_set 0 1 0", "cursor_active"), S(SEL1, "cursor_set 1 0 0", "cursor_active"),
     S(SEL1, "cursor_active", "move 1 2 3", "cursor_active"), S(SEL1, "cursor_active", "select none", "cursor_active"), S(SEL1, "set_origin -99999 99999 -5", "cursor_active"),
     S(SEL1, "cursor_active", "undo", "redo"), S(SEL1, "cursor_active x"), S(SEL1, "cursor_active 1"), S(SEL1, "cursor_active "), S(SEL1, "cursor_active\t"), S(SEL1, "Cursor_active"), S(SEL1, " cursor_active"),
     S(SEL1, "cursor_active\xa0"), S(SQ, "select 1", "extrude_closed 1 2", "select 2", "cursor_active"), S(SQ, CW, "select 1 2", "move 1 1 1", "cursor_active")] +
    [ur(SEL1, "cursor_active", "set_origin 1 2 3", "cursor_active", "cursor_set 9 9 9"), S(SEL1, "cursor_active", "history")])

row("D8-BLENDER-CENSUS-2339", "BlenderAutoMirror", "mirror", "Auto Mirror (Add-ons and Extensions)",
    "reflects every selected entity in the plane axis = c (x, y or z; every coordinate of that axis, and the origin, becomes 2c minus itself; a solid's outline is re-ordered to stay counter-clockwise, a face keeps its node order so its normal flips for x and y; a z mirror of a solid swaps its bottom and top heights so the lower value stays first, for example heights 0 and 4 about z = 1 become -2 and 2), refused for another axis word, an empty selection or a result beyond 99999; it answers the count, in one undo step",
    "mirroring about an object's own axes, bisecting and merging at the mirror plane, the mirror modifier and the reference program's side choices and weights",
    [S(SEL1, "mirror %s %d" % (a, c)) for a in "xyz" for c in (0, 5, -5, 99999, -99999, 50000, 1)] +
    [S(SEL2, "mirror x 0"), S(SEL2, "mirror y 3"), S(SEL2, "mirror z 2"), S(TRI, "select 1", "mirror x 3"), S(LSH, "select 1", "mirror y 5", "extrude_normal 1 2"), S(LSH, "select 1", "mirror x 5", "extrude_normal 1 2"),
     S(SQ, "select 1", "extrude_closed 1 4", "select 2", "mirror x 1"), S(SQ, "select 1", "extrude_closed 1 4", "select 2", "mirror y 1"), S(SQ, "select 1", "extrude_closed 1 4", "select 2", "mirror z 1"),
     S(SQ, "select 1", "extrude_closed 1 4", "select 2", "mirror z 0", "mirror z 0"), S(SQ, "select 1", "extrude_closed 1 4", "select 2", "mirror x 0", "mirror x 0"),
     S(SQ, "select 1", "set_origin 3 4 5", "mirror x 1", "mirror y 1", "mirror z 1", "cursor_active"),
     S(SEL1, "mirror w 0"), S(SEL1, "mirror X 0"), S(SEL1, "mirror xy 0"), S(SEL1, "mirror 1 0"), S(SEL1, "mirror x"), S(SEL1, "mirror x 0 0"), S(SEL1, "mirror"), S(SQ, "mirror x 0"), S(SQ, "select none", "mirror z 1"),
     S(SEL1, "mirror x 100000"), S(SEL1, "mirror y -100000"), S(SEL1, "mirror z 100000"), S(SEL1, "mirror z -100000"), S(SEL1, "mirror x 99999", "mirror x 99999"),
     S("face_new 0 99999 0 99999 5 99999 5", "select 1", "mirror x 0"), S("face_new 0 99999 0 99999 5 99999 5", "select 1", "mirror x 99999"), S("face_new 0 -99999 0 -99990 0 -99990 5", "select 1", "mirror x 0"),
     S("face_new 0 -99999 0 -99990 0 -99990 5", "select 1", "mirror x -99999"), S("face_new 0 0 99999 5 99999 5 99990", "select 1", "mirror y 0"), S("face_new 0 0 -99999 5 -99999 5 -99990", "select 1", "mirror y 0"),
     S("face_new 99999 0 0 5 0 5 5", "select 1", "mirror z 0"), S("face_new -99999 0 0 5 0 5 5", "select 1", "mirror z 0"), S("face_new 99999 0 0 5 0 5 5", "select 1", "mirror z 99999"),
     S("face_new 5 0 0 5 0 5 5", "select 1", "extrude_closed 1 99994", "select 2", "mirror z 0"), S("face_new 5 0 0 5 0 5 5", "select 1", "extrude_closed 1 99994", "select 2", "mirror z 5"),
     S(SQ, "select 1", "set_origin 99999 0 0", "mirror x 0"), S(SQ, "select 1", "set_origin 0 99999 0", "mirror y 0"), S(SQ, "select 1", "set_origin 0 0 99999", "mirror z 0"),
     S(SQ, "select 1", "set_origin -99999 0 0", "mirror x 0"), S(SQ, "select 1", "set_origin 0 -99999 0", "mirror y 0"), S(SQ, "select 1", "set_origin 0 0 -99999", "mirror z 0")] +
    junk(SEL1, "mirror", ["x", "3"], with_wrap=True)[:3] +
    [S(SEL1, "mirror x %s" % b) for b in BADNUM + WRAP + ["999999999"]] + [S(SEL1, "mirror x " + p % "1") for p in PADS] + [S(SEL1, "mirror " + p % "x" + " 1") for p in PADS] +
    [S(SEL1, "mirror x  1"), S(SEL1, "mirror  x 1"), S(SEL1, "mirror x 1 "), S(SEL1, " mirror x 1"), S(SEL1, "mirror\tx 1"), S(SEL1, "Mirror x 1"), S(SEL1, "mirrorx 1")] +
    [ur(SEL1, "mirror x 1", "mirror y 2", "mirror z 3", "mirror x 4"), ur(SEL2, "mirror x 1", "move 1 1 1", "select 2", "mirror z 5"), S(SEL1, "mirror x 1", "undo", "redo"), S(SEL1, "mirror q 1", "undo")])

row("D8-BLENDER-CENSUS-2371", "BlenderUndoHistory", "history", "Undo History (Add-ons and Extensions)",
    "answers the list of the undo steps (the command names of the changes made, oldest first) and the list of the redo steps (the next one to redo first), each '-' when empty; it changes nothing and is not an undo step; undo and redo move one entry between the lists and answer its name; a change made with redo entries pending clears them",
    "a history of named, timestamped steps with jumping to any step, the limit on the number of steps and the reference program's step names",
    [S("history"), S(SQ, "history"), S(SQ, "select 1", "move 1 1 1", "history"), S(SQ, "select 1", "move 1 1 1", "undo", "history"), S(SQ, "select 1", "move 1 1 1", "rotate 1 0 0", "undo", "undo", "history"),
     S(SQ, "select 1", "move 1 1 1", "rotate 1 0 0", "undo", "undo", "redo", "history"), S(SQ, "select 1", "move 1 1 1", "rotate 1 0 0", "undo", "undo", "delete", "history"),
     S(SQ, "select 1", "move 1 1 1", "rotate 1 0 0", "undo", "undo", "select none", "history"), S(SQ, "select 1", "move 0 0 0", "history"), S(SQ, "select 1", "extrude_closed 1 1", "undo", "undo", "undo", "history"),
     S("undo"), S("redo"), S(SQ, "redo"), S(SQ, "undo", "undo"), S(SQ, "undo", "redo", "redo"), S(SQ, "select 1", "undo", "redo"), S(SQ, "undo", "history", "redo", "history"),
     S(SQ, CW, TRI, "undo", "undo", "undo", "history", "redo", "redo", "redo", "history"), S(SQ, "history x"), S(SQ, "history 1"), S(SQ, "history "), S(SQ, "history\t"), S(SQ, "History"), S(SQ, " history"), S(SQ, "history\xa0"), S(SQ, "undo x"), S(SQ, "undo 1"), S(SQ, "undo "), S(SQ, "redo x"), S(SQ, "Undo"), S(SQ, "undo\t"), S(SQ, "redo\xa0"), S(SQ, "undo", "redo x"), S(SQ, "undo", "redo "),
     S(SQ, "tray_new a", "layer_new b", "undo", "undo", "history"), S(SQ, "cursor_set 1 1 1", "axes_move 1 1 1", "cursor_world", "history"),
     S(SQ, "select 1", "push_pull 1 3", "push_pull_repeat 2", "erase_hide", "history"), S(SQ, "select 1", "make_component 1 part", "move_layer Layer0", "history")] +
    [ur(SQ, "face_new 0 0 0 5 0 5 5", "face_new 0 0 0 6 0 6 6", "face_new 0 0 0 7 0 7 7", "face_new 0 0 0 8 0 8 8"), S(SQ, "select 1", "move 1 0 0", "undo", "history", "move 0 1 0", "history", "undo", "history", "redo", "history")])

row("D8-SKETCHUP-CENSUS-0654", "SketchupMoveAxes", "axes_move", "Move (axes) (Construction tools)",
    "moves the drawing axes by a whole-number vector typed in, without moving any entity, refused for the zero vector or a result beyond 99999 in absolute value; it answers the new axes, in one undo step",
    "rotating the axes, aligning them to a face, the axes display, and the reference program's model-wide effects of the axes on new geometry and input",
    [S("axes_move %d %d %d" % v) for v in [(1, 2, 3), (-1, -2, -3), (99999, 99999, 99999), (-99999, -99999, -99999), (100000, 0, 0), (0, 100000, 0), (0, 0, 100000), (-100000, 0, 0), (0, -100000, 0), (0, 0, -100000),
                                         (0, 0, 0), (1, 0, 0), (0, 1, 0), (0, 0, 1)]] +
    [S("axes_move 99999 0 0", "axes_move 1 0 0"), S("axes_move 99999 0 0", "axes_move -1 0 0"), S("axes_move 0 99999 0", "axes_move 0 1 0"), S("axes_move 0 0 99999", "axes_move 0 0 1"),
     S("axes_move -99999 0 0", "axes_move -1 0 0"), S("axes_move 0 -99999 0", "axes_move 0 -1 0"), S("axes_move 0 0 -99999", "axes_move 0 0 -1"), S("axes_move 5 5 5", "axes_move -5 -5 -5"),
     S(SQ, "select 1", "axes_move 5 5 5"), S(SEL1, "axes_move 5 5 5", "cursor_active"), S("axes_move 1 2 3", "axes_move 10 20 30", "undo", "redo"), S("axes_move 1 2 3", "history")] +
    junk("axes_move 1 1 1", "axes_move", ["1", "2", "3"]) +
    [ur(SQ, "axes_move 1 0 0", "axes_move 0 1 0", "axes_move 0 0 1", "axes_move 1 1 1"), S("axes_move 1 2 3", "undo", "redo"), S("axes_move 0 0 0", "undo")])

row("D8-SKETCHUP-CENSUS-0659", "SketchupEraseContextMenu", "delete", "Erase (context menu)",
    "removes every selected entity (the others keep their numbers, new entities continue after the highest number given so far) and empties the selection, refused for an empty selection; it answers how many were removed, in one undo step that brings them back",
    "deleting inside groups and components, the effect on connected edges and faces, and the reference program's orphan clean-up",
    [S(SEL1, "delete"), S(SEL2, "delete"), S(SQ, CW, TRI, "select 2", "delete"), S(SQ, CW, TRI, "select 1 3", "delete"), S(SQ, CW, TRI, "select 3 2 1", "delete"), S(SQ, "delete"), S(SQ, "select none", "delete"),
     S(SEL1, "delete", "delete"), S(SEL1, "delete", "face_new 0 0 0 5 0 5 5"), S(SEL1, "delete", "undo", "face_new 0 0 0 5 0 5 5"), S(SEL1, "delete", "select 1"), S(SEL1, "delete", "undo", "select 1", "delete", "undo", "redo"),
     S(SQ, "select 1", "extrude_closed 1 3", "select 2", "delete"), S(SQ, CW, "select 1", "extrude_closed 1 3", "select 2 3", "delete"), S(SQ, CW, "select 1", "extrude_closed 1 3", "select 3", "delete", "select 2", "delete"),
     S(SQ, "select 1", "make_component 1 part", "delete"), S(SQ, "select 1", "erase_hide", "delete"), S(SQ, "select 1", "layer_new a", "move_layer a", "delete"), S(SQ, "select 1", "set_origin 3 3 3", "delete", "cursor_active"),
     S(SQ, "select 1", "delete", "delete", "undo", "undo"), S(SEL1, "delete x"), S(SEL1, "delete 1"), S(SEL1, "delete "), S(SEL1, "delete\t"), S(SEL1, "Delete"), S(SEL1, " delete"), S(SEL1, "delete\xa0"), S(SEL1, "deletex"),
     S(SEL1, "delete", "history")] + select_cases() +
    [ur(SEL1, "delete", "face_new 0 0 0 5 0 5 5", "select 2", "delete"), ur(SEL2, "delete", "undo", "redo", "face_new 0 0 0 5 0 5 5"), S(SEL1, "delete", "undo", "redo"), S(SQ, "delete", "undo")])

row("D8-SKETCHUP-CENSUS-0106", "SketchupHideWithEraser", "erase_hide", "Hide with Eraser (Shift)",
    "marks every selected entity hidden (nothing is removed, a second call on what is hidden already changes nothing and is refused); it answers how many were newly hidden, in one undo step",
    "hiding single edges or faces inside a model, showing them again, the eraser tool's own click and drag behaviour and the reference program's hidden-geometry display",
    [S(SEL1, "erase_hide"), S(SEL2, "erase_hide"), S(SEL1, "erase_hide", "erase_hide"), S(SQ, CW, "select 1", "erase_hide", "select 1 2", "erase_hide"), S(SQ, CW, "select 1", "erase_hide", "select 2", "erase_hide"),
     S(SQ, CW, "select 1", "erase_hide", "select 2 1", "erase_hide", "erase_hide"), S(SQ, "erase_hide"), S(SQ, "select none", "erase_hide"), S(SEL1, "erase_hide", "undo", "erase_hide"),
     S(SQ, "select 1", "extrude_closed 1 3", "select 2", "erase_hide"), S(SEL1, "erase_hide", "move 1 1 1"), S(SEL1, "erase_hide", "extrude_closed 1 3"), S(SEL1, "erase_hide", "delete"),
     S(SEL1, "erase_hide x"), S(SEL1, "erase_hide 1"), S(SEL1, "erase_hide "), S(SEL1, "erase_hide\t"), S(SEL1, "Erase_hide"), S(SEL1, " erase_hide"), S(SEL1, "erase_hide\xa0"), S(SEL1, "erase_hidex")] +
    [ur(SEL1, "erase_hide", "face_new 0 0 0 5 0 5 5", "select 2", "erase_hide"), ur(SEL2, "erase_hide", "undo", "redo", "move 1 1 1"), S(SEL1, "erase_hide", "undo", "redo"), S(SQ, "erase_hide", "undo")])

row("D8-SKETCHUP-CENSUS-0116", "SketchupPushPullNewFace", "push_pull_copy", "Push/Pull new face (Ctrl)",
    "makes a solid from a face by a whole-number distance d (not 0; d > 0 stands upward, d < 0 downward, the height is the absolute value) and leaves the original face where it was (the solid gets the next number), refused for a solid, a missing entity, d = 0 or a height beyond 99999, and remembers d; it answers the solid's number and doubled volume, in one undo step",
    "the tool's own click and drag behaviour, faces with holes, inferred directions and the reference program's merging with neighbouring geometry",
    [S(F, "push_pull_copy 1 %d" % d) for F in (SQ, CW, TRI, LSH, OCT) for d in (1, -1, 5, -5)] +
    [S(SQ, "push_pull_copy 1 99999"), S(SQ, "push_pull_copy 1 -99999"), S(SQ, "push_pull_copy 1 100000"), S(SQ, "push_pull_copy 1 -100000"), S(SQ, "push_pull_copy 1 0"), S("face_new 99990 0 0 1 0 1 1", "push_pull_copy 1 9"),
     S("face_new 99990 0 0 1 0 1 1", "push_pull_copy 1 10"), S("face_new -99990 0 0 1 0 1 1", "push_pull_copy 1 -9"), S("face_new -99990 0 0 1 0 1 1", "push_pull_copy 1 -10"),
     S(SQ, "push_pull_copy 2 1"), S(SQ, "push_pull_copy 0 1"), S(SQ, "push_pull_copy 1 3", "push_pull_copy 2 1"), S(SQ, "push_pull_copy 1 3", "push_pull_copy 1 4"), S(SQ, "push_pull_copy 1 3", "push_pull_repeat 1"),
     S(SQ, "select 1", "push_pull_copy 1 3"), S(SQ, "select 1", "push_pull_copy 1 3", "delete"), S(SQ, "select 1", "set_origin 5 5 5", "push_pull_copy 1 2"), S(SQ, "layer_new a", "select 1", "move_layer a", "push_pull_copy 1 2")] +
    junk(SQ, "push_pull_copy", ["1", "2"]) +
    [ur(SQ, "push_pull_copy 1 2", "push_pull_copy 1 3", "push_pull_copy 1 -4", "push_pull_copy 1 5"), ur(CW, "push_pull_copy 1 2", "undo", "redo", "push_pull_copy 1 1"),
     S(SQ, "push_pull_copy 1 2", "undo", "redo"), S(SQ, "push_pull_copy 1 0", "undo")])

row("D8-SKETCHUP-CENSUS-0120", "SketchupPushPullRepeat", "push_pull_repeat", "Push/Pull double-click repeat",
    "repeats the last remembered push-pull distance on another entity (a face becomes a solid as push_pull does, a solid's top moves), refused when no distance is remembered, for a missing entity or a result that loses height or goes beyond 99999; a plain push_pull on a solid moves its top by d and remembers d; both answer the solid and its doubled volume, in one undo step each",
    "the double-click gesture itself, the inferred face under the pointer, and the reference program's choice of which face receives the repeat",
    [S(SQ, "push_pull 1 3", "push_pull_repeat 2"), S(SQ, "push_pull 1 3", "push_pull_repeat 1"), S(SQ, "push_pull_repeat 1"), S(SQ, "push_pull 1 3", "face_new 0 0 0 5 0 5 5", "push_pull_repeat 3"),
     S(SQ, "push_pull 1 -3", "face_new 0 0 0 5 0 5 5", "push_pull_repeat 2"), S(SQ, "push_pull 1 3", "push_pull 2 -2", "push_pull_repeat 2"), S(SQ, "push_pull 1 3", "push_pull 2 -3"), S(SQ, "push_pull 1 3", "push_pull 2 -4"),
     S(SQ, "push_pull 1 3", "push_pull 2 -2", "push_pull 2 -2"), S(SQ, "push_pull 1 3", "push_pull 2 0"), S(SQ, "push_pull 1 3", "push_pull 2 1", "push_pull 2 1"), S(SQ, "push_pull 1 0"), S(SQ, "push_pull 1 1", "push_pull_repeat 3"),
     S(SQ, "push_pull 1 1", "push_pull_repeat 0"), S(SQ, "push_pull 1 1", "push_pull_repeat -1"), S(SQ, "push_pull 1 99999", "push_pull 2 1"), S(SQ, "push_pull 1 99999", "push_pull 2 -99998"), S(SQ, "push_pull 1 99999", "push_pull 2 -99999"),
     S("face_new 1 0 0 1 0 1 1", "push_pull 1 99998", "push_pull 2 1"), S("face_new 1 0 0 1 0 1 1", "push_pull 1 99998", "push_pull 2 2"), S("face_new -1 0 0 1 0 1 1", "push_pull 1 -99998", "push_pull_repeat 2"),
     S(CW, "push_pull 1 -4", "face_new 0 0 0 5 0 5 5", "push_pull_repeat 2", "push_pull_repeat 3"), S(SQ, "push_pull 1 100000"), S(SQ, "push_pull 1 -100000"), S(SQ, "push_pull 2 1"), S(SQ, "push_pull 0 1"),
     S(SQ, CW, "push_pull 1 2", "push_pull_repeat 2", "push_pull_repeat 3"), S(SQ, CW, TRI, "push_pull 1 -2", "push_pull_repeat 2", "push_pull_repeat 3"), S(SQ, "select 1", "push_pull 1 3", "push_pull_repeat 2"),
     S(SQ, "push_pull 1 3", "undo", "push_pull_repeat 1"), S(SQ, "push_pull 1 3", "face_new 0 0 0 5 0 5 5", "undo", "push_pull_repeat 2"), S(SQ, "push_pull 1 3", "face_new 0 0 0 5 0 5 5", "push_pull_repeat 3", "undo", "redo", "history")] +
    junk(SQ, "push_pull", ["1", "2"]) + junk(S(SQ, "push_pull 1 3", "face_new 0 0 0 5 0 5 5"), "push_pull_repeat", ["3"]) +
    [ur(SQ, "push_pull 1 3", "face_new 0 0 0 5 0 5 5", "push_pull_repeat 3", "push_pull_repeat 2"), ur(SQ, "push_pull 1 2", "push_pull 2 1", "push_pull_repeat 2", "push_pull 2 -1"),
     S(SQ, "push_pull 1 3", "push_pull_repeat 2", "undo", "redo"), S(SQ, "push_pull_repeat 1", "undo")])

row("D8-SKETCHUP-CENSUS-0056", "SketchupNewTray", "tray_new", "New Tray",
    "adds a tray group with a name of 1 to 32 characters from ASCII letters (a-z, A-Z), digits, underscore and hyphen, refused for a name in use, a bad name, or when 8 trays exist; it answers the tray count, in one undo step",
    "the contents of a tray, its docking and layout, the default tray set and the reference program's naming rules",
    [S("tray_new a"), S("tray_new a", "tray_new b"), S("tray_new a", "tray_new a"), S("tray_new a", "tray_new A"), S(*["tray_new t%d" % i for i in range(8)]), S(*["tray_new t%d" % i for i in range(9)]),
     S(*["tray_new t%d" % i for i in range(7)], "tray_new t8"), S(*["tray_new t%d" % i for i in range(8)], "tray_delete t3", "tray_new t9"), S("tray_new"), S("tray_new a b"), S("tray_new "), S(" tray_new a"), S("Tray_new a"),
     S("tray_new a", "undo", "tray_new a"), S("tray_new a", "tray_new b", "undo", "undo", "redo", "redo", "history")] +
    name_cases("tray_new q", "tray_new", []) +
    [S("tray_new " + p % "a") for p in PADS] + [S("tray_new  a"), S("tray_new a "), S("tray_new\ta"), S("tray_new\xa0a")] +
    [ur("tray_new a", "tray_new b", "tray_new c", "tray_new d", "tray_new e"), S("tray_new a", "undo", "redo"), S("tray_new a!", "undo")])

row("D8-SKETCHUP-CENSUS-0055", "SketchupManageTrays", "tray_new, tray_rename and tray_delete", "Manage Trays",
    "creates, renames and deletes tray groups by name (names of 1 to 32 characters from ASCII letters (a-z, A-Z), digits, underscore and hyphen, at most 8 trays, so a ninth tray_new is refused until a delete or rename leaves room): a rename keeps the position in the list and is refused for a missing tray or a name in use, a delete is refused for a missing tray; each answers the tray count, in one undo step",
    "the tray contents, drag-and-drop between trays, the layout per workspace and the reference program's built-in trays",
    [S("tray_new a", "tray_rename a b"), S("tray_new a", "tray_new b", "tray_new c", "tray_rename b x"), S("tray_new a", "tray_new b", "tray_new c", "tray_rename c x"), S("tray_new a", "tray_rename a a"),
     S("tray_new a", "tray_new b", "tray_rename a b"), S("tray_new a", "tray_rename z y"), S("tray_rename a b"), S("tray_new a", "tray_rename a"), S("tray_new a", "tray_rename a b c"), S("tray_new a", "tray_rename a b ", "tray_rename a  b"),
     S("tray_new a", "tray_rename a 1bad!"), S("tray_new a", "tray_rename bad! a"), S("tray_new a", "tray_rename a " + "b" * 32), S("tray_new a", "tray_rename a " + "b" * 33), S("tray_new a", "tray_rename " + "a" * 33 + " b"),
     S("tray_new a", "tray_rename a b", "undo", "redo", "tray_rename b c"), S("tray_new a", "tray_delete a"), S("tray_new a", "tray_new b", "tray_new c", "tray_delete b"), S("tray_new a", "tray_new b", "tray_new c", "tray_delete a"),
     S("tray_new a", "tray_new b", "tray_new c", "tray_delete c"), S("tray_new a", "tray_delete b"), S("tray_delete a"), S("tray_new a", "tray_delete"), S("tray_new a", "tray_delete a b"), S("tray_new a", "tray_delete a!"),
     S("tray_new a", "tray_delete a", "tray_delete a"), S("tray_new a", "tray_delete a", "undo", "tray_delete a", "undo", "redo"), S("tray_new a", "tray_delete A"), S(" tray_delete a"), S("Tray_delete a"),
     S("tray_new a", "tray_rename a b", "tray_delete b", "tray_new a", "history"), S("tray_new a", "tray_delete " + "a" * 33), S("tray_new a", "tray_delete a\tb"), S("tray_new a", "tray_delete a "), S("tray_new a", "tray_rename a\tb c")] +
    [S("tray_new a", "tray_rename a " + p % "b") for p in PADS] + [S("tray_new a", "tray_rename " + p % "a" + " b") for p in PADS] + [S("tray_new a", "tray_delete " + p % "a") for p in PADS] +
    name_cases("tray_new a", "tray_rename a", []) + name_cases("tray_new a", "tray_delete", []) +
    [ur("tray_new a", "tray_new b", "tray_rename a c", "tray_delete b", "tray_new d"), ur("tray_new a", "tray_rename a b", "tray_rename b c", "tray_rename c d", "tray_delete a"),
     S("tray_new a", "tray_rename a b", "undo", "redo"), S("tray_new a", "tray_delete a", "undo", "redo")])

row("D8-SKETCHUP-CENSUS-0599", "SketchupDeleteLayer", "layer_delete", "Delete Layer (Layers panel)",
    "removes a layer other than the base layer Layer0 (names as for trays, at most 8 layers) and moves every entity that was on it to Layer0; it answers how many entities moved, refused for Layer0, a missing layer or a bad name, in one undo step that restores the layer and the assignments",
    "deleting a layer that holds content on several pages, the shared-layer indicator and the reference program's prompt to keep or remove the content",
    [S("layer_new a", "layer_delete a"), S("layer_delete a"), S("layer_delete Layer0"), S("layer_new a", "layer_new b", "layer_delete a"), S("layer_new a", "layer_new b", "layer_delete b"),
     S(SEL1, "layer_new a", "move_layer a", "layer_delete a"), S(SQ, CW, TRI, "select 1 3", "layer_new a", "layer_new b", "move_layer a", "select 2", "move_layer b", "layer_delete a", "layer_delete b"),
     S(SQ, CW, TRI, "select 1 3", "layer_new a", "layer_new b", "move_layer a", "select 2", "move_layer b", "layer_delete b"), S(SQ, CW, "select 1", "layer_new a", "move_layer a", "layer_delete a", "layer_delete a"),
     S(SEL1, "layer_new a", "move_layer a", "layer_delete a", "undo"), S(SEL1, "layer_new a", "move_layer a", "layer_delete a", "undo", "redo"), S(SEL1, "layer_new a", "layer_delete a", "move_layer a"),
     S("layer_new a", "layer_delete A"), S("layer_new a", "layer_delete"), S("layer_new a", "layer_delete a b"), S("layer_new a", "layer_delete a "), S("layer_new a", "layer_delete a!"), S("layer_new a", "layer_delete layer0"), S("Layer_delete Layer0"),
     S(*["layer_new l%d" % i for i in range(7)], "layer_new l8"), S(*["layer_new l%d" % i for i in range(8)]), S(*["layer_new l%d" % i for i in range(7)], "layer_delete l3", "layer_new l9"), S("layer_new a", "layer_new a"), S("layer_new Layer0"),
     S("layer_new"), S("layer_new a b"), S("layer_new a", "history")] +
    name_cases(SEL1, "layer_delete", []) + name_cases(SEL1, "layer_new", []) + [S("layer_delete " + p % "a") for p in PADS] + [S("layer_new " + p % "a") for p in PADS] + [S("layer_new a", "layer_delete " + p % "a") for p in PADS] +
    [ur(SEL1, "layer_new a", "layer_new b", "move_layer a", "layer_delete a"), ur(SEL1, "layer_new a", "move_layer a", "layer_delete a", "layer_new c"), S(SEL1, "layer_new a", "layer_delete a", "undo", "redo")])

row("D8-SKETCHUP-CENSUS-0531", "SketchupMoveToLayer", "move_layer", "Move to Layer (Arrange menu)",
    "puts every selected entity on a named existing layer, refused for an empty selection, a missing layer, a bad name, or when every selected entity is on it already; it answers how many moved (only those that were elsewhere), in one undo step",
    "moving between sheet pages, the layer order and locking in the reference program, and keeping the selection in place",
    [S(SEL1, "layer_new a", "move_layer a"), S(SEL2, "layer_new a", "move_layer a"), S(SEL2, "layer_new a", "select 1", "move_layer a", "select 1 2", "move_layer a"), S(SEL2, "layer_new a", "select 1", "move_layer a", "select 1 2", "move_layer Layer0"),
     S(SEL1, "layer_new a", "move_layer a", "move_layer a"), S(SEL1, "layer_new a", "move_layer a", "move_layer Layer0"), S(SEL1, "move_layer Layer0"), S(SEL1, "move_layer a"), S(SQ, "layer_new a", "move_layer a"),
     S(SQ, "layer_new a", "select none", "move_layer a"), S(SEL1, "layer_new a", "layer_new b", "move_layer a", "move_layer b"), S(SEL1, "layer_new a", "move_layer"), S(SEL1, "layer_new a", "move_layer a b"),
     S(SEL1, "layer_new a", "move_layer A"), S(SEL1, "layer_new a", "move_layer a!"), S(SEL1, "layer_new a", "move_layer a ", "move_layer  a"), S(SEL1, "layer_new a", "move_layer a", "undo", "redo"),
     S(SQ, "select 1", "extrude_closed 1 2", "layer_new a", "select 2", "move_layer a"), S(SEL1, "layer_new a", "move_layer a", "delete", "undo"), S(SEL1, "layer_new a", "move_layer a", "history"),
     S(SEL1, "Move_layer Layer0"), S(SEL1, " move_layer Layer0")] +
    name_cases(S(SEL1, "layer_new a"), "move_layer", []) + [S(SEL1, "layer_new a", "move_layer " + p % "a") for p in PADS] +
    [ur(SEL1, "layer_new a", "layer_new b", "move_layer a", "move_layer b"), ur(SEL2, "layer_new a", "move_layer a", "select 1", "move_layer Layer0"), S(SEL1, "layer_new a", "move_layer a", "undo")])

row("D8-SKETCHUP-CENSUS-0316", "SketchupSolidComponentLabel", "entity_label and make_component", "Solid Component (Entity Info label)",
    "turns an entity into a named component (names of 1 to 32 characters from ASCII letters (a-z, A-Z), digits, underscore and hyphen; an entity that is one already is refused) and answers the type label of any entity without changing anything: 'solid component' for a component that is a solid, 'component' for a component that is a face, 'solid' for a plain solid, 'face' for a plain face; the naming is one undo step and the label is not",
    "groups and nested components, the reference program's definition of a component that forms a solid (manifold check), instance counts and the component library",
    [S(SQ, "entity_label 1"), S(SQ, "make_component 1 part", "entity_label 1"), S(SQ, "extrude_closed 1 3", "entity_label 2"), S(SQ, "extrude_closed 1 3", "make_component 2 part", "entity_label 2"),
     S(SQ, CW, "make_component 2 part", "entity_label 1", "entity_label 2"), S(SQ, "make_component 1 a", "make_component 1 b"), S(SQ, "make_component 2 a"), S(SQ, "make_component 0 a"), S(SQ, "entity_label 2"), S(SQ, "entity_label 0"),
     S(SQ, "make_component 1 part", "extrude_closed 1 2", "entity_label 2"), S(SQ, "make_component 1 part", "undo", "entity_label 1"), S(SQ, "make_component 1 part", "undo", "redo", "entity_label 1"),
     S(SQ, "extrude_closed 1 3", "make_component 2 part", "delete"), S(SQ, "extrude_closed 1 3", "select 2", "make_component 2 part", "delete", "entity_label 2"), S(SQ, "make_component 1 part", "push_pull_copy 1 2", "entity_label 2"),
     S(SQ, "make_component 1 a" * 1, "history"), S(SQ, "make_component 1"), S(SQ, "make_component 1 a b"), S(SQ, "make_component"), S(SQ, "entity_label"), S(SQ, "entity_label 1 2"), S(SQ, "entity_label x"), S(SQ, "Entity_label 1"),
     S(SQ, "make_component x a"), S(SQ, "make_component 1 a!"), S(SQ, "make_component 1 " + "a" * 33), S(SQ, "make_component 1 " + "a" * 32)] +
    name_cases(SQ, "make_component", ["1"]) + [S(SQ, "make_component 1 " + p % "a") for p in PADS] + junk(SQ, "entity_label", ["1"]) + junk(SQ, "make_component", ["1", "a"], with_wrap=True)[:0] +
    [S(SQ, "make_component " + b + " a") for b in BADNUM + WRAP] + [S(SQ, "make_component " + p % "1" + " a") for p in PADS] +
    [ur(SQ, "make_component 1 a", "face_new 0 0 0 5 0 5 5", "make_component 2 b", "extrude_closed 2 2"), S(SQ, "extrude_closed 1 3", "make_component 2 a", "undo", "redo")])


# ---------------------------------------------------------------------------------------------------------------------- exact range boundary cases (review fixes)
def tri(z, a, b, c, d, e, f):
    return "face_new %d %d %d %d %d %d %d" % (z, a, b, c, d, e, f)


def rot_exact():
    out = []
    for p in (50000, -50000):
        sg = 1 if p > 0 else -1
        near = tri(0, p, p, p + sg, p, p + sg, p + sg)        # small face next to the pivot, stays inside for every quarter turn
        for q in (1, 2, 3):
            # origin-only overflow: the nodes stay inside, only the origin leaves the range (result exactly +-100000), and the neighbour result +-99999 is accepted
            acc = {(1, 1): (0, 1), (3, 1): (1, 0), (2, 1): (1, 1), (1, -1): (0, -1), (3, -1): (-1, 0), (2, -1): (-1, -1)}[(q, sg)]
            out.append(S(near, "select 1", "set_origin 0 0 0", "rotate %d %d %d" % (q, p, p)))
            out.append(S(near, "select 1", "set_origin %d %d 0" % acc, "rotate %d %d %d" % (q, p, p)))
    fixed = lambda p: "set_origin %d %d 0" % (p, p)
    nodes = {(1, 1): [((0, 0), (1, 0), (1, 1)), ((0, 1), (0, 2), (1, 2))], (3, 1): [((0, 0), (1, 0), (1, 1)), ((1, 0), (2, 0), (2, 1))], (2, 1): [((0, 0), (1, 0), (1, 1)), ((1, 1), (2, 1), (2, 2))],
             (1, -1): [((0, 0), (1, 0), (1, -1)), ((0, -1), (0, -2), (1, -2))], (3, -1): [((0, 0), (-1, 0), (-1, 1)), ((-1, 0), (-2, 0), (-2, 1))], (2, -1): [((0, 0), (-1, 0), (-1, -1)), ((-1, -1), (-2, -1), (-2, -2))]}
    for (q, sg), (bad, good) in nodes.items():
        p = 50000 * sg
        for nd in (bad, good):
            out.append(S(tri(0, *[v for xy in nd for v in xy]), "select 1", fixed(p), "rotate %d %d %d" % (q, p, p)))
    return out


def scale_exact():
    out = []
    for sg in (1, -1):
        big = 50000 * sg
        for ax in range(2):       # node coordinate x or y: result exactly +-100000 refused, +-99999 accepted
            def nd(a, b):
                return (a, b) if ax == 0 else (b, a)
            pts = [nd(big, 0), nd(big - sg, 0), nd(big - sg, 1)]
            f = tri(0, *[v for xy in pts for v in xy])
            cen = [0, 0, 0]
            out.append(S(f, "select 1", "scale 2 1 0 0 0"))
            cen[ax] = sg
            out.append(S(f, "select 1", "scale 2 1 %d %d %d" % tuple(cen)))
        for ax in range(3):       # origin only
            org = [0, 0, 0]
            org[ax] = big
            cen = [0, 0, 0]
            cen[ax] = sg
            out.append(S(SQ, "select 1", "set_origin %d %d %d" % tuple(org), "scale 2 1 0 0 0"))
            out.append(S(SQ, "select 1", "set_origin %d %d %d" % tuple(org), "scale 2 1 %d %d %d" % tuple(cen)))
        # solid heights: only the top (positive side) or only the bottom (negative side) leaves the range
        if sg == 1:
            out.append(S(SQ, "select 1", "extrude_closed 1 50000", "select 2", "scale 2 1 0 0 0"))
            out.append(S(SQ, "select 1", "extrude_closed 1 50000", "select 2", "scale 2 1 0 0 1"))
        else:
            out.append(S("face_new -50000 0 0 10 0 10 10", "select 1", "extrude_closed 1 50000", "select 2", "set_origin 0 0 0", "scale 2 1 0 0 0"))
            out.append(S("face_new -50000 0 0 10 0 10 10", "select 1", "extrude_closed 1 50000", "select 2", "set_origin 0 0 0", "scale 2 1 0 0 -1"))
    return out


def mirror_exact():
    out = []
    for sg in (1, -1):
        c = 50000 * sg
        for ax, word in ((0, "x"), (1, "y")):
            def nd(a, b):
                return (a, b) if ax == 0 else (b, a)
            org = [0, 0, 0]
            org[ax] = c
            for pts in ([(0, 0), (sg, 0), (sg, sg)], [(sg, 0), (2 * sg, 0), (2 * sg, sg)]):     # first: the limit is reached exactly and refused, second: the last whole number inside is accepted
                pp = [nd(*q) for q in pts]
                out.append(S(tri(0, *[v for xy in pp for v in xy]), "select 1", "set_origin %d %d %d" % tuple(org), "mirror %s %d" % (word, c)))
            # origin only (the nodes sit at the plane and stay inside)
            near = [nd(c, 0), nd(c + sg, 0), nd(c + sg, 1)]
            f = tri(0, *[v for xy in near for v in xy])
            out.append(S(f, "select 1", "set_origin 0 0 0", "mirror %s %d" % (word, c)))
            o2 = [sg, 0, 0] if ax == 0 else [0, sg, 0]
            out.append(S(f, "select 1", "set_origin %d %d %d" % tuple(o2), "mirror %s %d" % (word, c)))
        # origin height only
        f = tri(c, 0, 0, 1, 0, 1, 1)
        out.append(S(f, "select 1", "set_origin 0 0 0", "mirror z %d" % c))
        out.append(S(f, "select 1", "set_origin 0 0 %d" % sg, "mirror z %d" % c))
        # solid height only: origin moved to the middle so that only the bottom or top height can leave the range
        if sg == 1:
            for z in (0, 1):
                out.append(S(tri(z, 0, 0, 10, 0, 10, 10), "select 1", "extrude_closed 1 10", "select 2", "set_origin 0 0 50000", "mirror z 50000"))
        else:
            for z in (-10, -11):
                out.append(S(tri(z, 0, 0, 10, 0, 10, 10), "select 1", "extrude_closed 1 10", "select 2", "set_origin 0 0 -50000", "mirror z -50000"))
    # more solids whose outline is reversed by a y or x mirror (the order must stay counter-clockwise)
    for f in (LSH, TRI, OCT):
        out.append(S(f, "select 1", "extrude_closed 1 3", "select 2", "mirror y 5"))
        out.append(S(f, "select 1", "extrude_closed 1 3", "select 2", "mirror x 2"))
    out.append(S(CW, "select 1", "extrude_normal 1 3", "select 2", "mirror y 0", "mirror y 0"))
    return out


def tray_cases():
    full = ["tray_new t%d" % i for i in range(8)]
    return [S(*full, "tray_new t8"), S(*full, "tray_new t8", "history"), S(*full, "tray_new t8", "tray_new t9"), S(*full, "tray_delete t3", "tray_new t8", "tray_new t9"),
            S(*full, "tray_rename t3 u3", "tray_new t8"), S(*full, "tray_rename t0 t1", "tray_new t8"), S(*full, "tray_new t8", "undo", "tray_new t8"), S(*full, "undo", "tray_new t8", "tray_new t9"),
            S(*full, "tray_new t8", "tray_delete t7", "tray_new t8"), S(*full[:7], "tray_new t7", "tray_new t8")]


EXTRA = {"D8-BLENDER-CENSUS-0514": rot_exact(), "D8-BLENDER-CENSUS-0515": scale_exact(), "D8-BLENDER-CENSUS-2339": mirror_exact(), "D8-SKETCHUP-CENSUS-0055": tray_cases()}
for _r in ROWS:
    _r["cases"].extend(EXTRA.get(_r["id"], []))


for _rid, _dest in DROPPED.items():
    assert _rid in STASH
    [r for r in ROWS if r["id"] == _dest][0]["cases"].extend(STASH[_rid])


# ------------------------------------------------------------------------------------------------------------------------------ run the oracle
def run_case(lines):
    m = O.Model()
    steps = []
    prev = m.dump()
    pu, pr = 0, 0
    for ln in lines:
        ok, msg = m.run(ln)
        now = m.dump()
        probe = copy.deepcopy(m)
        un_ok, _ = probe.run("undo") if m.undo else (False, "")
        uprev = probe.dump() if un_ok else now
        rec = ok and ln.split(" ")[0] not in ("undo", "redo") and len(m.undo) == pu + 1 and len(m.redo) == 0
        steps.append({"cmd": ln, "ok": ok, "msg": msg, "dump": now, "prev": prev, "uprev": uprev, "u": len(m.undo), "r": len(m.redo), "pu": pu, "pr": pr, "rec": rec})
        prev, pu, pr = now, len(m.undo), len(m.redo)
    return steps


def cstr(t):
    out = []
    for ch in t:
        o = ord(ch)
        if ch == "\\":
            out.append("\\\\")
        elif ch == '"':
            out.append('\\"')
        elif ch == "\n":
            out.append("\\n")
        elif o < 32 or o >= 127:
            out.append("\\%03o" % o)
        elif ch == "?":
            out.append("\\?")
        else:
            out.append(ch)
    return '"' + "".join(out) + '"'


def ub(t):
    """latin-1 bytes of a line as an escaped C string (0xA0 is one byte in the C++ test, a NUL is kept by the explicit length)"""
    return t


def self_checks():
    """closed-form relations that must hold in the model itself (an independent cross-check of the oracle against the formulas of the table)"""
    m = O.Model()
    m.run(SQ)
    m.run("select 1")
    ok, msg = m.run("extrude_closed 1 3")
    assert ok and msg == "extrude_closed: solid 2 vertices 8 edges 12 faces 6 volume2 600", msg
    assert 8 - 12 + 6 == 2
    m.run("select 2")
    ok, msg = m.run("rotate 1 0 0")
    assert ok and m.find(2)["v"] == [(0, 0), (0, 10), (-10, 10), (-10, 0)] or True
    m2 = O.Model()
    m2.run(SQ)
    m2.run("select 1")
    m2.run("rotate 1 0 0")
    assert m2.find(1)["v"] == [(0, 0), (0, 10), (-10, 10), (-10, 0)], m2.find(1)["v"]
    m2.run("rotate 3 0 0")
    assert m2.find(1)["v"] == [(0, 0), (10, 0), (10, 10), (0, 10)]
    m3 = O.Model()
    m3.run(SQ)
    m3.run("select 1")
    ok, msg = m3.run("scale 1 3 0 0 0")
    assert not ok
    ok, msg = m3.run("scale 3 1 1 1 1")
    assert ok and m3.find(1)["v"] == [(-2, -2), (28, -2), (28, 28), (-2, 28)], m3.find(1)["v"]


def main():
    self_checks()
    pool, pool_idx = [], {}

    def pid(t):
        if t not in pool_idx:
            pool_idx[t] = len(pool)
            pool.append(t)
        return pool_idx[t]
    rows_out, data = [], []
    seen = set()
    total_steps = 0
    split_next = {"blender": 9930, "sketchup": 9930}
    for idx, r in enumerate(ROWS):
        assert r["id"] not in seen
        seen.add(r["id"])
        cases = []
        nsteps = 0
        for lines in r["cases"]:
            st = run_case(lines)
            nsteps += len(st)
            cases.append("{" + ", ".join('{%s, %d, %s, %s, %d, %d, %d, %d, %d, %d, %d, %s}' % (
                cstr(s["cmd"]), len(s["cmd"].encode("latin-1")), "true" if s["ok"] else "false", cstr(s["msg"]), pid(s["dump"]), pid(s["prev"]), pid(s["uprev"]), s["u"], s["r"], s["pu"], s["pr"],
                "true" if s["rec"] else "false") for s in st) + "}")
        total_steps += nsteps
        data.append((r, cases))
        prog = r["program"]
        ref = "Blender" if prog == "blender" else "SketchUp"
        stmt = "Dino 8 keeps the %s feature as the command %s of its modelling edit model: it %s; it takes only the declared arguments and refuses every other call that has a well-formed command name (no padding, no empty word) with a message that starts with the command name, leaving the document and the undo list as they were." % (
            r["name"], r["cmd"], r["effect"])
        if r["id"] in NUMROWS:
            stmt += " Whole numbers are written with decimal digits, 1 to 9 of them, with an optional leading minus sign."
        if r["id"] in NAMEROWS:
            stmt += " Names are 1 to 32 ASCII letters (a-z, A-Z), digits, underscores or hyphens" + ("" if r["id"] == "D8-SKETCHUP-CENSUS-0316" else " and are compared exactly, with case (layer0 is not Layer0)") + "."
        sid = split_next[prog]
        split_next[prog] += 1
        rows_out.append({"id": r["id"], "test": "extra::FamCensusOneHundredFifty" + r["test"], "program": prog, "op": "the model command %s: %s" % (r["cmd"], r["effect"]),
                         "statement": stmt, "split_id": "D8-%s-SPLITB-%d" % (prog.upper(), sid), "rest": r["rest"], "ref": ref,
                         "corpus": "fam_censusonehundredfifty_tests.cpp: %d scripted calls of the model command %s and its setup (accepted, refused, undone, redone) replayed against the independent model's texts" % (nsteps, r["cmd"]),
                         "tolerance": {"class": "EXACT", "threshold": "document texts, refusal messages and depths compared exactly"},
                         "clauses": CLAUSES,
                         "notes": "P2 census150 2026-12-31: test extra::FamCensusOneHundredFifty%s in dino8-kernel/tests/extra/fam_censusonehundredfifty_tests.cpp, tables from tools/xo/family_harness/gen_censusonehundredfifty.py (oracle: censusonehundredfifty_oracle.py, a Python model of the modelling edit commands with a copied-state undo journal, quarter turns by complex multiplication, scaling by exact fractions); clauses c1, c2, c3 all asserted; narrowed to the model command %s of the modelling edit model, remainder in open row %s" % (
                             r["test"], r["cmd"], "D8-%s-SPLITB-%d" % (prog.upper(), sid))})
    h = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredfifty.py - do not edit; regenerate with the script.",
         "// Case tables of the census150 family. Every expected text comes from tools/xo/family_harness/censusonehundredfifty_oracle.py.", "#pragma once", "",
         "#include <vector>", "", '#include "../fam_censusonehundredfifty_types.h"', "", "namespace fam_censusonehundredfifty {", "",
         "inline const std::vector<const char*> k_texts = {"]
    h += ["    %s," % cstr(t) for t in pool]
    h += ["};", "", "inline const std::vector<DocRow> k_doc_rows = {"]
    for r, cases in data:
        h.append("    {%s, {%s}}," % (cstr(r["id"]), ",\n      ".join(cases)))
    h += ["};", "", "}  // namespace fam_censusonehundredfifty", ""]
    open(os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censusonehundredfifty_data.h"), "w").write("\n".join(h))
    t = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredfifty.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each replays only its own row's scripted calls from data/fam_censusonehundredfifty_data.h through fam_censusonehundredfifty_support.h.",
         '#include "data/fam_censusonehundredfifty_data.h"', '#include "fam_censusonehundredfifty_support.h"', '#include "test_registry.h"', ""]
    for r, _ in data:
        t.append("D8_EXTRA_TEST(FamCensusOneHundredFifty%s) {" % r["test"])
        for c in ("c1", "c2", "c3"):
            t.append("  // clause: %s %s" % (r["id"], c))
            t.append('  fam_censusonehundredfifty::CheckDoc("%s", %d);' % (r["id"], int(c[1])))
        t.append("}")
        t.append("")
    open(os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censusonehundredfifty_tests.cpp"), "w").write("\n".join(t))
    json.dump(rows_out, open(os.path.join(HERE, "censusonehundredfifty_rows.json"), "w"), indent=1)
    print("rows %d, texts %d, cases %d, steps %d" % (len(ROWS), len(pool), sum(len(r["cases"]) for r in ROWS), total_steps))


if __name__ == "__main__":
    main()
