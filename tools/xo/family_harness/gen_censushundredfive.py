#!/usr/bin/env python3
"""Generator of the census105 family: SketchUp and LayOut command rows with a document-state effect (stacking, alignment, flipping, layer moves,
instance flips along their own axes, move and rotate with a copy mode, grip scaling with a uniform mode, push-pull and offset repeats, eraser variants,
section plane reversal, axes move, texture angle, edit context) on one small model board.

Writes dino8-kernel/tests/extra/data/fam_censushundredfive_data.h, fam_censushundredfive_tests.cpp and tools/xo/family_harness/censushundredfive_rows.json.
Every expected text comes only from censushundredfive_oracle.py (an independent exact-arithmetic model).

Command table (own words, written for this family): one command per line, words separated by single spaces. Whole numbers: optional '-', 1 to 9 digits.
Names (layers): 1 to 32 characters from letters, digits, '_' and '-'. Items get the next free number. A refused command answers "<command>: <reason>" and
changes nothing and records nothing. y grows upward: the top of a rectangle is its largest y.
  add_rect LAYER X0 Y0 X1 Y1 | add_group / add_component X0 Y0 Z0 X1 Y1 Z1 | add_face X0 Y0 X1 Y1 Z | add_edge X0 Y0 Z0 X1 Y1 Z1 | add_section NX NY NZ D
  layer_add NAME | layer_delete NAME | select ID... | select_toggle ID... | erase | undo | redo
  bring_to_front, bring_forward, send_backward, send_to_back (selected rectangles, per layer); align_left/right/top/bottom/hcenter/vcenter; flip_h, flip_v
  move_to_layer NAME | flip_group_red/green/blue, flip_component_red/green/blue (mirror about the item's own local axis through its box centre)
  copy_toggle, uniform_toggle | move DX DY DZ | rotate_z K PX PY (K quarter turns about the vertical line through PX PY) | scale_grip AXIS FACTOR
  pushpull ID DIST | pushpull_keep ID DIST | pushpull_repeat ID | offset ID DIST | offset_repeat ID | erase_hide ID | erase_soften ID
  section_reverse ID | section_side ID PX PY PZ | axes_move DX DY DZ | texture_rotate ID DEG | texture_move ID DX DY | texture_reset ID | edit_open ID | edit_close
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import censushundredfive_oracle as O  # noqa: E402

ROOT = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
FAM = "FamCensusHundredFive"
NS = "fam_censushundredfive"


def S(*parts):
    out = []
    for p in parts:
        out += p if isinstance(p, list) else [p]
    return out


R4 = ["add_rect Default 0 1 10 12", "add_rect Default 5 5 20 15", "add_rect Default -4 2 6 30", "add_rect Default 1 1 3 4"]
R2L = ["layer_add Top", "add_rect Default 0 1 10 12", "add_rect Top 5 5 20 15", "add_rect Default -4 2 6 30", "add_rect Top 1 1 3 4", "add_rect Default 7 7 8 8"]
INST = ["add_group 0 1 2 3 5 9", "add_component -2 -3 -4 4 2 3", "add_group 1 0 5 4 7 8", "add_component 0 0 0 3 5 7"]   # ids 1 group, 2 comp, 3 group, 4 comp
FACES = ["add_face 0 1 10 7 2", "add_face -3 -2 3 5 7", "add_face 2 3 9 4 -5"]
FILL = ["layer_add Fa1", "layer_add Fa2", "layer_add Fa3"]

C1 = "every scripted call that the declared grammar accepts succeeds, answers the model's message and leaves the board exactly as the independent model's text says (items in stacking order with kind, numbers, flags, matrix, layers, selection, axes, the two remembered distances, the two modes, the edit context)"
C2 = "every other scripted call (wrong argument count, number or name outside the declared form, missing item, wrong item kind, empty selection, refused effect) is refused with exactly the model's message, and the board text and the two undo depths stay as they were"
C3 = "after every call the undo and redo depths equal the model's, and for a call that is an undo step the text after one undo is the text from before the call (modes and context kept) and after one redo the text from after it; a call that is not an undo step leaves both depths as they were; a recorded call made after two undos clears the two pending redo entries"
CLAUSES = [{"id": "c1", "text": C1}, {"id": "c2", "text": C2}, {"id": "c3", "text": C3}]
ROWS = []


BAD_RECT = ["add_rect Nope 0 0 1 1", "add_rect Default 1 0 1 1", "add_rect Default 0 1 1 1", "add_rect Default 2 0 1 1", "add_rect Default 0 2 1 1", "add_rect Default 0 0 1", "add_rect Default 0 0 1 x", "add_rect Default 0 0 1 1 1",
            "add_rect bad! 0 0 1 1", "add_rect Default 0 0 1 999999999", "add_rect Default 0 0 1 1000000000", "add_rect Default -999999999 0 1 1", "add_rect Default -1000000000 0 1 1", "add_rect Default 0 0 1 -", "add_rect Default 0 0 1 --1",
            "add_rect Default +0 0 1 1", "add_rect Default 0 0 1 1.0", "add_rect Default 0 0 1 -0", "add_rect Default 0 -1 1 0", "add_rect Default 0 0 1 0"]
BAD_INST = ["add_group 0 0 0 1 1 1", "add_group 1 0 0 1 1 1", "add_group 0 1 0 1 1 1", "add_group 0 0 1 1 1 1", "add_group 2 0 0 1 1 1", "add_group 0 2 0 1 1 1", "add_group 0 0 2 1 1 1", "add_group 0 0 0 1 1", "add_group 0 0 0 1 1 1 1",
            "add_group 0 0 0 1 1 x", "add_group 0 0 0 1 x 1", "add_group 0 0 0 x 1 1", "add_group 0 0 x 1 1 1", "add_group 0 x 0 1 1 1", "add_group x 0 0 1 1 1", "add_component 1 0 0 1 1 1", "add_component 0 1 0 1 1 1", "add_component 0 0 1 1 1 1",
            "add_component 0 0 0 1 1 x", "add_component 0 0 0 1 1 1"]
BAD_FACE = ["add_face 0 0 1 1 0", "add_face 1 0 1 1 0", "add_face 0 1 1 1 0", "add_face 2 0 1 1 0", "add_face 0 2 1 1 0", "add_face 0 0 1 1", "add_face 0 0 1 1 x", "add_face 0 0 1 1 0 0", "add_face 0 0 1 1 1000000000", "add_face 0 0 1 1 -999999999",
            "add_face 0 0 1 x 0", "add_face 0 0 x 1 0", "add_face 0 x 1 1 0", "add_face x 0 1 1 0"]
BAD_EDGE = ["add_edge 0 0 0 0 0 1", "add_edge 0 0 0 0 1 0", "add_edge 0 0 0 1 0 0", "add_edge 1 0 0 0 0 0", "add_edge 0 1 0 0 0 0", "add_edge 0 0 1 0 0 0", "add_edge 0 0 0 0 0 0", "add_edge 5 5 5 5 5 5", "add_edge 0 0 0 0 0", "add_edge 0 0 0 0 0 1 1",
            "add_edge 0 0 0 0 0 x", "add_edge 0 0 0 0 x 0", "add_edge 0 0 0 x 0 0", "add_edge 0 0 x 0 0 0", "add_edge 0 x 0 0 0 0", "add_edge x 0 0 0 0 0"]
BAD_SEC = ["add_section 0 0 0 1", "add_section 1 0 0 1", "add_section 0 1 0 1", "add_section 0 0 1 1", "add_section 0 0 -1 -5", "add_section 0 0 0 0", "add_section 0 0 0", "add_section 0 0 0 1 1", "add_section 0 0 0 x", "add_section 0 0 x 1", "add_section 0 x 0 1", "add_section x 0 0 1"]
def corner_cases(prefix, dims, extra=""):
    """valid boxes in which one axis's low value is not below another axis's high value (every axis pair, both ways), so a wrong axis pairing in the order check is seen"""
    out = []
    for a in range(dims):
        for b in range(dims):
            if a == b:
                continue
            lo, hi = [0] * dims, [3] * dims
            lo[a], hi[a], hi[b] = 10, 20, 1
            out.append(prefix + " " + " ".join(str(x) for x in lo + hi) + extra)
    return out


VALID_RECT = corner_cases("add_rect Default", 2)
VALID_FACE = corner_cases("add_face", 2, " 4")
VALID_INST = corner_cases("add_group", 3)
MALFORMED = ["", " ", "select  1", "select 1 ", " select 1", "frobnicate", "Select 1", "undo 1", "redo 1", "undo", "redo", "erase_close", "edit_close "]
BAD_SELECT = ["select", "select 0", "select -1", "select 1000000000", "select x", "select 1 9", "select 9 1", "select 1.5", "select 1 x"]


def mid(setup, good):
    """a recorded call made with two redo entries pending while the undo cursor is above zero and below the journal length"""
    return S(setup, FILL, "undo", "undo", good)


def row(rid, test, cmd, feat, effect, rest, cases, extra_good=None):
    ROWS.append({"id": rid, "test": test, "cmd": cmd, "feat": feat, "effect": effect, "rest": rest, "cases": cases, "good": extra_good})


NAMES_BAD = ["Top\t", "Top\r", "Top\f", "Top\u00a0", "\u00a0Top", "Top\x00", "Top\x1f", "Top\x7f", "To p", "To/p", "To:p", "To@p", "To[p", "To`p", "To{p", "To^p", "To,p", "To.p", "T\u00f6p", "A" * 33]
NAMES_OK = ["a", "z", "A", "Z", "0", "9", "_", "-", "a_Z-09", "B" * 32]


def stack_cases(cmd):
    c = [S(R4, "select 1", cmd), S(R4, "select 2 3", cmd), S(R4, "select 4", cmd), S(R4, "select 1 2 3 4", cmd), S(R4, "select 1 4", cmd), S(R4, "select 2", cmd, cmd, cmd),
         S(R4, cmd), S(R4, INST[:1], "select 5", cmd), S(R4, "select 1 5", cmd), S(R4, "select 1", cmd + " 1"), S(R4, "select 2", cmd, "undo", "redo"),
         S(R2L, "select 1", cmd), S(R2L, "select 1 2", cmd), S(R2L, "select 3 5", cmd), S(R2L, "select 2 4", cmd), S(R2L, "select 1 2 3 4 5", cmd), S(R4, "select 9", cmd),
         S(R4, "select 2", cmd, "select 3", cmd, "select 1", cmd), S(R4, "select 3", cmd, "select 3", cmd), S(R4, BAD_RECT), S(R4, VALID_RECT, "select 5 6", cmd)]
    return c


def align_cases(cmd):
    A = ["add_rect Default 0 0 10 10", "add_rect Default 5 5 20 15", "add_rect Default -4 2 7 30", "add_rect Default 1 1 4 4"]
    ODD = ["add_rect Default 0 0 5 5", "add_rect Default 0 7 10 9", "add_rect Default 3 -4 8 -1"]
    SAME = ["add_rect Default 0 0 10 10", "add_rect Default 0 20 10 30", "add_rect Default 0 40 10 50"]
    return [S(A, "select 1 2", cmd), S(A, "select 1 2 3 4", cmd), S(A, "select 3 4", cmd), S(A, "select 1", cmd), S(A, cmd), S(A, "select 1 2 3", cmd, cmd), S(ODD, "select 1 2", cmd),
            S(ODD, "select 1 2 3", cmd), S(ODD, "select 2 3", cmd), S(SAME, "select 1 2 3", cmd), S(A, "select 1 2", cmd, "undo", "redo"), S(A, INST[:1], "select 1 5", cmd),
            S(A, "select 1 2", cmd + " 1"), S(R2L, "select 1 2 3", cmd), S(A, "select 2 4", cmd, "select 1 3", cmd), S(A, "layer_add Top", "layer_add Top", "layer_add " + "C" * 32, "layer_add " + "C" * 33, "layer_add", "layer_add a b", "layer_add Top2")]


def flip2d_cases(cmd):
    A = ["add_rect Default 0 0 10 10", "add_rect Default 5 5 20 15", "add_rect Default -4 2 7 30"]
    return [S(A, "select 1", cmd), S(A, "select 1 2", cmd), S(A, "select 1 2 3", cmd), S(A, "select 2", cmd, cmd), S(A, cmd), S(A, "select 1", cmd, "undo", "redo"), S(A, INST[:1], "select 4", cmd),
            S(A, "select 1 2", cmd + " x"), S(A, "select 1 2", "flip_h", "flip_v", "flip_h"), S(A, "select 3", cmd, "select 1", cmd), S(A, "add_rect Default 999999990 0 999999999 1", "select 4", cmd)]


def flip3_cases(cmd, kind):
    other = "component" if kind == "group" else "group"
    ids = [1, 3] if kind == "group" else [2, 4]
    oth = [2, 4] if kind == "group" else [1, 3]
    colour = cmd.split("_")[2]
    ax = {"red": "x", "green": "y", "blue": "z"}[colour]
    return [S(INST, "select %d" % ids[0], cmd), S(INST, "select %d %d" % tuple(ids), cmd), S(INST, "select %d" % oth[0], cmd), S(INST, "select %d %d" % (ids[0], oth[0]), cmd), S(INST, cmd),
            S(INST, "select %d" % ids[0], cmd, cmd), S(INST, "select %d" % ids[0], "rotate_z 1 0 0", cmd), S(INST, "select %d" % ids[1], "move 3 -4 5", "rotate_z 3 2 1", "scale_grip %s 2" % ax, cmd),
            S(INST, "select %d" % ids[0], cmd, "undo", "redo"), S(INST, "select %d" % ids[0], cmd + " 1"), S(INST, FACES[:1], "select 5", cmd), S(VALID_INST, "select 1 2 3 4 5 6", "flip_group_red", "flip_group_green", "flip_group_blue"),
            S("add_%s 0 0 0 1 1 1" % kind, "add_%s 0 0 0 999999998 1 1" % kind, "select 2", "scale_grip x 20", "select 1 2", cmd),
            S(INST, "select %d" % ids[1], "uniform_toggle", "scale_grip x 3/2", cmd, "rotate_z 2 5 5", cmd),
            S(INST, BAD_INST if kind == "group" else BAD_INST[::-1], "select 1", cmd), S("add_%s 0 0 0 999999998 1 1" % kind, "select 1", "scale_grip x 999", "scale_grip x 999", "scale_grip x 999", cmd),
            S(INST, "select %d" % ids[0], "edit_open %d" % ids[0], cmd, "edit_close")]


def instance_cases():
    return INST


row_defs = []

# ------------------------------------------------------------------------------------------------------------------------------ LayOut arrange
for n, cmd, feat, eff, rest in [
    (517, "bring_to_front", "Bring to Front", "moves every selected rectangle to the top of its own layer's stack, keeping the order among the selected, so that the order of the other rectangles of that layer is unchanged",
     "the reference program's own stacking across layers and page-level z order"),
    (518, "bring_forward", "Bring Forward", "swaps every selected rectangle that has an unselected rectangle directly above it on its layer with that neighbour, scanning from the top, so a selected block moves up one place at a time",
     "the reference program's definition of one place for entities of different kinds"),
    (519, "send_backward", "Send Backward", "swaps every selected rectangle that has an unselected rectangle directly below it on its layer with that neighbour, scanning from the bottom",
     "the reference program's definition of one place for entities of different kinds"),
    (520, "send_to_back", "Send to Back", "moves every selected rectangle to the bottom of its own layer's stack, keeping the order among the selected", "the reference program's own stacking across layers and page-level z order"),
]:
    row("D8-SKETCHUP-CENSUS-%04d" % n, "Layout" + "".join(p.capitalize() for p in cmd.split("_")), cmd, feat, eff + ", and is refused when nothing is selected, when the selection holds anything but rectangles, or when no rectangle would change place; one undo step", rest, stack_cases(cmd), "select 1 2")
for n, cmd, feat, eff in [
    (523, "align_left", "Align Left", "moves every selected rectangle sideways so that its left edge lies on the smallest left edge of the selection"),
    (524, "align_right", "Align Right", "moves every selected rectangle sideways so that its right edge lies on the largest right edge of the selection"),
    (525, "align_top", "Align Top", "moves every selected rectangle up or down so that its top edge lies on the largest top edge of the selection (y grows upward)"),
    (526, "align_bottom", "Align Bottom", "moves every selected rectangle up or down so that its bottom edge lies on the smallest bottom edge of the selection"),
    (527, "align_hcenter", "Align Horizontal Centers", "moves every selected rectangle sideways so that its centre lies on the vertical line through the centre of the selection's bounding box (half-unit results are exact)"),
    (528, "align_vcenter", "Align Vertical Centers", "moves every selected rectangle up or down so that its centre lies on the horizontal line through the centre of the selection's bounding box (half-unit results are exact)"),
]:
    row("D8-SKETCHUP-CENSUS-%04d" % n, "Layout" + "".join(p.capitalize() for p in cmd.split("_")), cmd, feat, eff + ", keeps every size, and is refused with fewer than two selected rectangles, a non-rectangle in the selection, or when nothing would move; one undo step",
        "alignment to the page, to a key object and the reference program's own handling of rotated entities", align_cases(cmd), "select 1 2")
for n, cmd, feat, eff in [(521, "flip_h", "Flip Horizontal", "mirrors the selected rectangles left to right inside the bounding box of the selection (x becomes the sum of the smallest left and largest right edge minus x) and toggles each one's horizontal-flip flag, so two flips restore the board"),
                          (522, "flip_v", "Flip Vertical", "mirrors the selected rectangles top to bottom inside the bounding box of the selection and toggles each one's vertical-flip flag, so two flips restore the board")]:
    row("D8-SKETCHUP-CENSUS-%04d" % n, "Layout" + "".join(p.capitalize() for p in cmd.split("_")), cmd, feat, eff + "; refused when nothing is selected or the selection holds a non-rectangle; one undo step",
        "how the reference program flips the pixels, text and line ends of each entity kind", flip2d_cases(cmd), "select 1")
row("D8-SKETCHUP-CENSUS-0531", "LayoutMoveToLayer", "move_to_layer", "Move to Layer",
    "moves every selected rectangle to the named layer and places the moved ones, in their old relative order, directly above the topmost rectangle left on that layer (at the end of the list when the layer has none), and is refused for a bad or unknown layer name, an empty or non-rectangle selection, or when every selected rectangle is already there; one undo step",
    "the reference program's layer lock, visibility and sharing rules", [S(R2L, "select 1", "move_to_layer Top"), S(R2L, "select 1 3", "move_to_layer Top"), S(R2L, "select 2 4", "move_to_layer Default"), S(R2L, "select 1 2 3 4 5", "move_to_layer Top"),
                                                                    S(R2L, "select 2", "move_to_layer Top"), S(R2L, "select 1", "move_to_layer Nope"), S(R2L, "move_to_layer Top"), S(R2L, INST[:1], "select 6", "move_to_layer Top"), S(R2L, "select 1", "move_to_layer"),
                                                                    S(R2L, "select 1", "move_to_layer Top Top"), S("layer_add Empty", R4, "select 2 3", "move_to_layer Empty"), S(R2L, "select 1", "move_to_layer Top", "undo", "redo"),
                                                                    S(R2L, "select 3", "layer_add Mid", "move_to_layer Mid", "move_to_layer Top"), S("layer_add Top", "add_rect Top 0 0 5 5", "add_rect Default 1 1 2 2", "add_rect Default 3 3 4 4", "select 3", "move_to_layer Top"), S("layer_add Top", "add_rect Default 0 0 5 5", "add_rect Top 1 1 2 2", "add_rect Default 3 3 4 4", "select 1 3", "move_to_layer Top")] +
    [S(R2L, "select 1", "move_to_layer " + b) for b in NAMES_BAD] + [S("layer_add " + b, R4, "select 1", "move_to_layer " + b) for b in NAMES_OK], "select 1")
row("D8-SKETCHUP-CENSUS-0599", "LayoutDeleteLayer", "layer_delete", "Delete Layer",
    "removes the named layer together with every rectangle on it, takes the removed rectangles out of the selection, and is refused for a bad or unknown name or when it is the only layer; one undo step (undo brings the layer, its rectangles and the selection back)",
    "the reference program's prompt to move entities to another layer and its handling of shared layers", [S(R2L, "layer_delete Top"), S(R2L, "select 2 4", "layer_delete Top"), S(R2L, "select 1 2", "layer_delete Top"), S(R2L, "layer_delete Default"), S("layer_delete Default"),
                                                                   S(R2L, "layer_delete Nope"), S(R2L, "layer_delete"), S(R2L, "layer_delete Top Top"), S(R2L, "layer_delete Top", "undo", "redo"), S(R2L, INST[:1], "select 6", "layer_delete Top"),
                                                                   S("layer_add L2", "layer_add L3", "add_rect L2 0 0 1 1", "layer_delete L2", "add_rect L3 0 0 1 1", "layer_delete L3")] +
    [S(R2L, "layer_delete " + b) for b in NAMES_BAD[:12]] + [S("layer_add " + b, "layer_delete " + b) for b in NAMES_OK[:4]] + [S("layer_add " + b) for b in NAMES_BAD] + [S("layer_add " + b, "layer_add " + b) for b in NAMES_OK], "layer_delete Top")
row("D8-SKETCHUP-CENSUS-0659", "ContextErase", "erase", "Erase (context menu)",
    "deletes every selected item of any kind, empties the selection, never reuses an item number, and is refused when nothing is selected; one undo step (undo brings the items and the selection back)",
    "the reference program's confirmation, locked-item and dependent-item rules", [S(R4, "select 1", "erase"), S(R4, "select 1 2 3 4", "erase"), S(R4, "select 2 3", "erase", "add_rect Default 0 0 1 1"), S(R4, "erase"), S(R4, INST, "select 2 5 6", "erase"), S(R4, "select 2", "erase", "undo", "redo"),
                                                                S(R4, "select 2", "erase 1"), S(R4, INST, FACES, "select 5 6 7 8 9 10", "erase"), S(R4, "select 1", "erase", "erase")], "select 1")

# ------------------------------------------------------------------------------------------------------------------------------ flips along instance axes
for n, kind, colour in [(123, "group", "red"), (124, "group", "green"), (125, "group", "blue"), (126, "component", "red"), (127, "component", "green"), (128, "component", "blue")]:
    cmd = "flip_%s_%s" % (kind, colour)
    ax = {"red": "x", "green": "y", "blue": "z"}[colour]
    row("D8-SKETCHUP-CENSUS-%04d" % n, "Flip%s%s" % (kind.capitalize(), colour.capitalize()), cmd, "Flip Along %s's %s" % (kind.capitalize(), colour.capitalize()),
        "mirrors every selected %s about its own local %s axis through the centre of its local box (the matrix column of that axis changes sign and the translation moves by twice the box centre times that column, so the world position of the box centre stays), and is refused when nothing is selected or the selection holds anything but %ss; one undo step, and two flips restore the matrix" % (kind, ax, kind),
        "the reference program's own axis definition for groups and components, nested instances and the context menu", flip3_cases(cmd, kind), "select %d" % (1 if kind == "group" else 2))

# ------------------------------------------------------------------------------------------------------------------------------ modifier keys and repeats
MOVE_CASES = [S(INST, "select 1", "move 3 -4 5"), S(INST, "select 1 2", "move 1 0 0"), S(INST, "select 1", "copy_toggle", "move 3 -4 5"), S(INST, "select 1 2", "copy_toggle", "move 0 0 7"), S(INST, "select 1", "copy_toggle", "copy_toggle", "move 1 1 1"),
              S(INST, "select 1", "rotate_z 1 0 0"), S(INST, "select 1", "rotate_z 2 4 -2"), S(INST, "select 1", "rotate_z -1 1 1"), S(INST, "select 1", "rotate_z 3 1 1"), S(INST, "select 1", "rotate_z 5 1 1"), S(INST, "select 1", "rotate_z 4 1 1"),
              S(INST, "select 1", "rotate_z 0 1 1"), S(INST, "select 1", "rotate_z -4 1 1"), S(INST, "select 1", "copy_toggle", "rotate_z 1 2 3"), S(INST, "select 1 2", "copy_toggle", "rotate_z 2 0 0", "move 1 2 3"),
              S(INST, "select 1", "move 0 0 0"), S(INST, "select 1", "copy_toggle", "move 0 0 0"), S(INST, "move 1 1 1"), S(INST, FACES[:1], "select 5", "move 1 1 1"), S(INST, "select 1", "move 1 1"), S(INST, "select 1", "move 1 1 x"),
              S(INST, "select 1", "copy_toggle", "move 3 -4 5", "undo", "redo"), S(INST, "select 1", "copy_toggle", "undo"), S(INST, "select 1", "copy_toggle", "copy_toggle", "undo"), S(INST, "select 1", "copy_toggle 1"),
              S(INST, "select 1", "move 999999999 0 0", "move 999999999 0 0"), S(INST, "select 1", "rotate_z 1 999999999 0"), S(INST, "select 1", "rotate_z x 0 0"), S(INST, "select 1", "rotate_z 1 0"),
              S(INST, "select 1", "move 1 2 3", "rotate_z 1 0 0", "scale_grip x 2", "copy_toggle", "move 5 5 5", "rotate_z 3 1 1"), S(INST, "select 1", "copy_toggle", "scale_grip x 2"), S(INST, "select 1", "move 5 0 0", "move 0 5 0", "move 0 0 5", "move 5 5 0", "move 0 5 5", "move 5 0 5"),
              S(INST, "select 1", ["move 999999999 0 0"] * 10, "move 10 0 0", "move 1 0 0", "move 0 1 0"), S(INST, "select 1", ["move -999999999 0 0"] * 10, "move -10 0 0", "move -1 0 0"),
              S(INST, "select 1", ["move 0 999999999 0"] * 10, "move 0 10 0", "move 0 1 0"), S(INST, "select 1", ["move 0 0 999999999"] * 10, "move 0 0 10", "move 0 0 1"),
              S(INST, "select 1", "copy_toggle", "select 2", "move 2 0 0", "rotate_z 1 0 0", "select 1", "move 1 0 0"), S(INST, "select 1", "copy_toggle", "move 999999999 0 0", "move 999999999 0 0", "move 999999999 0 0")] + \
             [S(INST, "select 1", "rotate_z %d 1 1" % k) for k in (-2, -3, -5, -6, -7, -8, 6, 7, 8, 999999999, -999999999)]
row("D8-SKETCHUP-CENSUS-0113", "CopyToggleMoveRotate", "copy_toggle", "Copy toggle (Ctrl)",
    "flips the copy mode (shown on the modes line, not an undo step); with the mode off, move and rotate_z change the selected groups and components in place (move adds the vector to the translation, rotate_z turns the matrix by whole quarter turns about the vertical line through the given point), with it on they leave the originals and add copies, with the next free numbers in ascending source order, that have the moved or rotated matrix and make the copies the selection; a zero move, a whole number of full turns, an empty or other-kind selection and a result beyond the number range are refused; one undo step",
    "the modifier key itself, the tool state of the reference program and the preview of the copy while the tool is active", MOVE_CASES, "select 1")
SCALE_CASES = [S(INST, "select 1", "scale_grip x 2"), S(INST, "select 1", "scale_grip y 3"), S(INST, "select 1", "scale_grip z 1/2"), S(INST, "select 1", "scale_grip x 3/2"), S(INST, "select 1 2", "scale_grip z 5/4"), S(INST, "select 2", "uniform_toggle", "scale_grip x 2"),
               S(INST, "select 1", "uniform_toggle", "scale_grip y 3/2"), S(INST, "select 1", "uniform_toggle", "uniform_toggle", "scale_grip y 3"), S(INST, "select 1", "scale_grip x 1"), S(INST, "select 1", "scale_grip x 1/1"), S(INST, "select 1", "uniform_toggle", "scale_grip x 1"),
               S(INST, "select 1", "scale_grip w 2"), S(INST, "select 1", "scale_grip X 2"), S(INST, "select 1", "scale_grip x 0"), S(INST, "select 1", "scale_grip x 999"), S(INST, "select 1", "scale_grip x 1000"), S(INST, "select 1", "scale_grip x -2"), S(INST, "select 1", "scale_grip x 3/3"),
               S(INST, "select 1", "scale_grip x 3/16"), S(INST, "select 1", "scale_grip x 3/0"), S(INST, "select 1", "scale_grip x 1/2/2"), S(INST, "select 1", "scale_grip x 1/"), S(INST, "select 1", "scale_grip x /2"), S(INST, "select 1", "scale_grip x 2.5"), S(INST, "select 1", "scale_grip x 1/8"),
               S(INST, "select 1", "scale_grip x 1/8", "scale_grip x 1/8", "scale_grip x 1/8"), S(INST, "select 1", "scale_grip x 999", "scale_grip x 999", "scale_grip x 999", "scale_grip x 999", "scale_grip x 999"), S(INST, "scale_grip x 2"), S(INST, FACES[:1], "select 5", "scale_grip x 2"),
               S(INST, "select 1", "scale_grip x"), S(INST, "select 1", "scale_grip x 2", "undo", "redo"), S(INST, "select 1", "uniform_toggle", "undo"), S(INST, "select 1", "uniform_toggle 1"), S(INST, "select 1", "uniform_toggle", "copy_toggle", "scale_grip z 2"),
               S(INST, "select 1", "scale_grip x 2", "rotate_z 1 0 0", "scale_grip x 2", "uniform_toggle", "scale_grip y 3/2"), S(INST, "select 1", "scale_grip x 0007"), S(INST, "select 1", "scale_grip x 007/0002")]
row("D8-SKETCHUP-CENSUS-0115", "UniformScaleToggle", "uniform_toggle", "Uniform scale (Shift)",
    "flips the uniform mode (shown on the modes line, not an undo step); scale_grip with an axis x, y or z and a factor n or n/d (n from 1 to 999, d one of 1, 2, 4, 8) scales every selected group or component about the centre of its local box, along that axis only when the mode is off and along all three axes when it is on, by multiplying the matrix columns and moving the translation so that the local box centre stays; a factor of one, a bad axis or factor, an empty or other-kind selection, and a result finer than 1/64 or beyond 1e12 are refused; one undo step",
    "the grip handles, the live preview and the mouse-driven scaling of the reference program", SCALE_CASES, "select 1")
PP = [S(FACES, "pushpull_keep 1 5"), S(FACES, "pushpull_keep 1 -5"), S(FACES, "pushpull_keep 2 3", "pushpull_keep 3 4"), S(FACES, "pushpull 1 5"), S(FACES, "pushpull 3 -2"), S(FACES, "select 1 2", "pushpull 1 5"), S(FACES, "select 1 2", "pushpull_keep 1 5"),
      S(FACES, "pushpull_keep 1 0"), S(FACES, "pushpull 1 0"), S(FACES, "pushpull_keep 9 5"), S(FACES, "pushpull_keep 0 5"), S(FACES, "pushpull_keep -1 5"), S(FACES, INST[:1], "pushpull_keep 4 5"), S(FACES, "pushpull_keep 1"), S(FACES, "pushpull_keep 1 5 6"),
      S(FACES, "pushpull_keep 1 x"), S(FACES, "pushpull_keep x 5"), S(FACES, "pushpull_keep 1 1.5"), S(FACES, "pushpull_keep 1 999999999"), S(FACES, "pushpull_keep 1 1000000000"), S(FACES, "pushpull_keep 1 5", "undo", "redo"), S(FACES, "pushpull 1 5", "undo", "redo"),
      S(FACES, "pushpull_keep 1 5", "pushpull_keep 1 7"), S(FACES, "pushpull_keep 1 5", "pushpull 1 7", "pushpull 1 7"), S(FACES, "pushpull 1 -7", "pushpull_keep 2 9"), S(FACES, "select 3", "pushpull_keep 3 4"), S(FACES, "select 3", "pushpull 3 4"), S(FACES, BAD_FACE), S(FACES, VALID_FACE, "offset 4 1", "offset 5 1", "offset 4 2", "offset 5 2", "offset 1 -2", "offset 2 -1", "offset 3 -1", "offset 3 -2", "offset 4 -1", "offset 5 -1", "pushpull_keep 4 3", "pushpull 5 -3"), S("add_face 0 0 2 9 3", "add_face 0 0 9 2 3", "add_face 0 0 3 9 3", "add_face 0 0 9 3 3", "offset 1 -1", "offset 2 -1", "offset 3 -1", "offset 4 -1", "offset 3 1", "offset 4 1")]
row("D8-SKETCHUP-CENSUS-0116", "PushPullNewFace", "pushpull_keep", "Push/Pull new face (Ctrl)",
    "pushpull_keep extrudes the face with the given non-zero distance into a new box item (base at the face elevation, height the distance, a negative distance goes down, volume = area times distance size) and leaves the original face where it was, whereas plain pushpull consumes the face and takes it out of the selection; the distance is remembered for the repeat command; a missing or non-face item, a zero distance or a malformed argument is refused; one undo step",
    "the interactive preview, the Ctrl key itself, faces that are not axis-aligned rectangles and the merging of coplanar faces in the reference program", PP, "pushpull_keep 1 5")
row("D8-SKETCHUP-CENSUS-0120", "PushPullRepeat", "pushpull_repeat", "Push/Pull double-click repeat",
    "pushpull_repeat extrudes the named face by the distance of the last pushpull or pushpull_keep (the remembered distance is part of the board and is restored by undo), consuming the face like plain pushpull, and is refused when no distance has been used yet, for a missing or non-face item; one undo step",
    "the double-click gesture and the reference program's own rule for what counts as the last extrusion",
    [S(FACES, "pushpull 1 5", "pushpull_repeat 2"), S(FACES, "pushpull_keep 1 -3", "pushpull_repeat 2", "pushpull_repeat 3"), S(FACES, "pushpull_repeat 1"), S(FACES, "pushpull 1 5", "undo", "pushpull_repeat 2"), S(FACES, "pushpull 1 5", "pushpull_repeat 9"),
     S(FACES, "pushpull 1 5", "pushpull_repeat 1"), S(FACES, INST[:1], "pushpull 1 5", "pushpull_repeat 4"), S(FACES, "pushpull 1 5", "pushpull_repeat"), S(FACES, "pushpull 1 5", "pushpull_repeat 2 3"), S(FACES, "pushpull 1 5", "pushpull_repeat x"),
     S(FACES, "pushpull 1 5", "pushpull_repeat 2", "undo", "redo"), S(FACES, "offset 1 2", "pushpull_repeat 2"), S(FACES, "pushpull 1 5", "offset 2 1", "pushpull_repeat 2"), S(FACES, "pushpull 1 5", "pushpull 2 -4", "pushpull_repeat 3"),
     S(FACES, "pushpull 1 5", "pushpull_repeat 0"), S(FACES, "pushpull 1 5", "pushpull_repeat -1")], "pushpull 1 5")
OFF = lambda cmd: None
row("D8-SKETCHUP-CENSUS-0121", "OffsetRepeat", "offset_repeat", "Offset double-click repeat",
    "offset adds, for the given non-zero distance, a new face on the same plane whose rectangle is the original grown by the distance on every side (a negative distance shrinks it, a result with no area is refused) and keeps the original; offset_repeat does the same to the named face with the remembered distance of the last offset (restored by undo) and is refused when none has been used, for a missing or non-face item; one undo step",
    "the double-click gesture, non-rectangular faces and the reference program's own offset of curves and holes",
    [S(FACES, "offset 1 2", "offset_repeat 2"), S(FACES, "offset 1 -4"), S(FACES, "offset 1 -5"), S(FACES, "offset 1 -6"), S(FACES, "offset 3 -1"), S(FACES, "offset 3 -2"), S(FACES, "offset 1 -4", "offset_repeat 2"), S(FACES, "offset 1 0"),
     S(FACES, "offset_repeat 1"), S(FACES, "offset 1 2", "undo", "offset_repeat 2"), S(FACES, "offset 1 2", "offset_repeat 9"), S(FACES, INST[:1], "offset 1 2", "offset_repeat 4"), S(FACES, "offset 1 2", "offset_repeat"), S(FACES, "offset 1 2", "offset_repeat 2 3"),
     S(FACES, "offset 1 2", "offset_repeat 2", "undo", "redo"), S(FACES, "pushpull 1 5", "offset_repeat 2"), S(FACES, "offset 1 2", "pushpull_repeat 2"), S(FACES, "offset 1"), S(FACES, "offset x 2"), S(FACES, "offset 1 x"), S(FACES, "offset 9 2"), S(FACES, INST[:1], "offset 4 2"),
     S(FACES, "offset 2 -3"), S(FACES, "offset 2 -2", "offset_repeat 1"), S(FACES, "offset 1 999999999"), S(FACES, "offset 1 -4", "offset_repeat 3")], "offset 1 2")

# ------------------------------------------------------------------------------------------------------------------------------ eraser, selection, section, axes, texture, context
EDGES = ["add_edge 0 0 0 5 0 0", "add_edge 1 1 1 1 4 1"]
row("D8-SKETCHUP-CENSUS-0106", "EraserHide", "erase_hide", "Hide with Eraser (Shift)",
    "sets the hidden flag of the named item of any kind and keeps it in the list (it is not deleted, numbers and selection are untouched), and is refused for a missing item, a malformed number, or an item that is already hidden; one undo step",
    "the modifier key itself, picking by cursor, and the reference program's own rule for what is hidden together with an item",
    [S(R4, "erase_hide 1"), S(R4, "erase_hide 1", "erase_hide 2"), S(R4, "erase_hide 1", "erase_hide 1"), S(R4, EDGES, INST[:1], FACES[:1], "erase_hide 5"), S(R4, EDGES, "erase_hide 5", "erase_hide 6"), S(R4, INST[:1], "erase_hide 5"), S(R4, FACES[:1], "erase_hide 5"),
     S(R4, "add_section 0 0 1 3", "erase_hide 5"), S(R4, "select 1 2", "erase_hide 1"), S(R4, "erase_hide 9"), S(R4, "erase_hide 0"), S(R4, "erase_hide -1"), S(R4, "erase_hide x"), S(R4, "erase_hide"), S(R4, "erase_hide 1 2"), S(R4, "erase_hide 1.5"),
     S(R4, "erase_hide 1", "undo", "redo"), S(R4, "erase_hide 1", "undo", "erase_hide 1"), S(R4, "erase_hide 1", "select 1", "erase"), S(R4, "erase_hide 4", "erase_hide 4")], "erase_hide 1")
row("D8-SKETCHUP-CENSUS-0107", "EraserSoften", "erase_soften", "Soften with Eraser (Ctrl)",
    "sets the soft flag of the named edge and leaves it in place (nothing is deleted or hidden), and is refused for a missing item, a malformed number, an item that is not an edge, or an edge that is already soft; one undo step",
    "the modifier key itself, smoothing of the adjoining faces and the reference program's own soften angle rule",
    [S(R4, EDGES, "erase_soften 5"), S(R4, EDGES, "erase_soften 5", "erase_soften 6"), S(R4, EDGES, "erase_soften 5", "erase_soften 5"), S(R4, EDGES, "erase_soften 1"), S(R4, EDGES, INST[:1], "erase_soften 7"), S(R4, EDGES, FACES[:1], "erase_soften 7"), S(R4, EDGES, "erase_soften 9"),
     S(R4, EDGES, "erase_soften 0"), S(R4, EDGES, "erase_soften -5"), S(R4, EDGES, "erase_soften x"), S(R4, EDGES, "erase_soften"), S(R4, EDGES, "erase_soften 5 6"), S(R4, EDGES, "erase_soften 5.0"), S(R4, EDGES, "erase_hide 5", "erase_soften 5"),
     S(R4, EDGES, "erase_soften 5", "erase_hide 5"), S(R4, EDGES, "erase_soften 5", "undo", "redo"), S(R4, EDGES, "erase_soften 5", "undo", "erase_soften 5"), S("add_edge 0 0 0 0 0 1", "add_edge 5 5 5 5 5 5", "add_edge 1 2 3 1 2 3", "erase_soften 1"), S(BAD_EDGE, "add_edge 0 0 0 1 0 0", "erase_soften 1"), S("add_edge 1 2 3 4 5 6", "add_edge -6 5 -4 3 -2 1", "erase_soften 2")], "erase_soften 5")
SEL3 = ["add_group 0 0 0 1 1 1", "add_component 1 1 1 2 2 2", "add_face 0 0 3 3 0", "add_rect Default 0 0 3 3"]
row("D8-SKETCHUP-CENSUS-0096", "SelectToggle", "select_toggle", "Toggle selection (Shift)",
    "flips the selection state of every distinct item number listed (a number named twice counts once) and keeps the selection in ascending order, refuses the whole call when a number is missing or malformed or the list is empty, and is not an undo step",
    "the click-based gesture and what the reference program does with items inside open groups", [S(SEL3, "select_toggle 1"), S(SEL3, "select_toggle 3 1 2"), S(SEL3, "select 2 3", "select_toggle 3 4"), S(SEL3, "select 1 2 3 4", "select_toggle 1 2 3 4"), S(SEL3, "select_toggle 2 2"),
     S(SEL3, "select_toggle 2 2 2"), S(SEL3, "select 4", "select_toggle 1", "select_toggle 4"), S(SEL3, "select 2", "select_toggle 9"), S(SEL3, "select 2", "select_toggle 1 9"), S(SEL3, "select_toggle"), S(SEL3, "select_toggle 0"), S(SEL3, "select_toggle -1"),
     S(SEL3, "select_toggle x"), S(SEL3, "select_toggle 1 x"), S(SEL3, "select_toggle 1.5"), S(SEL3, "select_toggle 1", "undo"), S(SEL3, "select_toggle 1", "select_toggle 1"), S(SEL3, "select 2", "select_toggle 4 3 1"), S(SEL3, "select_toggle 1000000000"),
     S(SEL3, "select 3", "erase", "select_toggle 3"), S(SEL3, "select 3 1", "select_toggle 3", "select_toggle 3", "select_toggle 1"), S(SEL3, "select 1", "select_toggle 2", "undo", "redo"), S(SEL3, BAD_SELECT, "select 4 3 3", "select 2"), S(MALFORMED), S(SEL3, "undo", "redo", "redo", "undo 1", "redo 1", "select_toggle  2", "select_toggle 2 ", "Select_toggle 2")], "select_toggle 1")
SEC = ["add_section 0 0 1 3", "add_section 1 -2 0 0"]
row("D8-SKETCHUP-CENSUS-0162", "SectionReverse", "section_reverse", "Reverse (section plane)",
    "flips the cut side of the named section plane (side +1 becomes -1 and back; the plane normal and offset stay), so that the query section_side ID PX PY PZ, which answers cut when side * (normal . point - offset) is positive, kept when negative and on when zero, answers the opposite for every point off the plane and the same for a point on it; refused for a missing item, a malformed number or an item that is not a section plane; one undo step",
    "the interactive cut display, fill and the reference program's own definition of which side is cut", [S(SEC, "section_side 1 0 0 5", "section_reverse 1", "section_side 1 0 0 5"), S(SEC, "section_side 1 0 0 3", "section_reverse 1", "section_side 1 0 0 3"), S(SEC, "section_side 1 9 9 2", "section_reverse 1", "section_side 1 9 9 2"),
     S(SEC, "section_reverse 1", "section_reverse 1", "section_side 1 0 0 5"), S(SEC, "section_reverse 2", "section_side 2 4 1 0", "section_side 2 2 -1 0", "section_side 2 -4 -1 0"), S(SEC, "section_side 2 2 1 7", "section_side 2 2 0 7", "section_side 2 3 0 0"),
     S(SEC, "section_reverse 1", "undo", "section_side 1 0 0 5", "redo", "section_side 1 0 0 5"), S(SEC, R4[:1], "section_reverse 3"), S(SEC, "section_reverse 9"), S(SEC, "section_reverse 0"), S(SEC, "section_reverse x"), S(SEC, "section_reverse"), S(SEC, "section_reverse 1 2"),
     S(SEC, "section_side 1 0 0"), S(SEC, "section_side 1 0 0 x"), S(SEC, "section_side 9 0 0 0"), S(SEC, R4[:1], "section_side 3 0 0 0"), S(SEC, "section_side 1 0 0 5", "undo"), S("add_section 0 0 0 1"), S(BAD_SEC, "add_section 0 0 1 3", "section_side 1 0 0 5"), S("add_section 1 2 3 4", "section_side 1 5 6 7", "section_side 1 4 0 0", "section_reverse 1", "section_side 1 5 6 7"), S("add_section 0 0 -2 4", "section_side 1 1 1 3", "section_side 1 1 1 1", "section_reverse 1", "section_side 1 1 1 3")], "section_reverse 1")
row("D8-SKETCHUP-CENSUS-0654", "AxesMove", "axes_move", "Move (axes)",
    "adds the typed whole-number vector to the position of the model axes, accumulating over calls, and is refused for a zero vector or a malformed vector; one undo step",
    "rotating the axes, the interactive placement and the reference program's own effect of moving axes on component axes",
    [S("axes_move 1 2 3"), S("axes_move 1 2 3", "axes_move -4 0 1"), S("axes_move 0 0 0"), S("axes_move 0 0 1"), S("axes_move 0 -1 0"), S("axes_move 1 2"), S("axes_move 1 2 3 4"), S("axes_move 1 2 x"), S("axes_move 1.5 2 3"), S("axes_move 999999999 0 0", "axes_move 999999999 0 0"),
     S("axes_move 1 2 3", "undo", "redo"), S("axes_move 1 2 3", "undo", "axes_move 3 2 1"), S("axes_move 1 2 3", "axes_move -1 -2 -3"), S("axes_move 1000000000 0 0"), S("axes_move -999999999 -999999999 -999999999"), S(R4, "axes_move 5 5 5")], "axes_move 1 2 3")
TEX = ["add_face 0 0 4 4 0", "add_face 1 1 2 2 3"]
row("D8-SKETCHUP-CENSUS-0656", "TextureRotate", "texture_rotate", "Rotate (texture)",
    "adds 90, 180 or 270 degrees to the texture angle of the named face modulo 360 (angles accumulate and wrap to 0), and is refused for any other angle, a missing item, a malformed number or an item that is not a face; one undo step",
    "the interactive texture handles, pin mode and the reference program's own rotation centre", [S(TEX, "texture_rotate 1 90"), S(TEX, "texture_rotate 1 180"), S(TEX, "texture_rotate 1 270"), S(TEX, "texture_rotate 1 90", "texture_rotate 1 90", "texture_rotate 1 90", "texture_rotate 1 90"),
     S(TEX, "texture_rotate 1 270", "texture_rotate 1 180"), S(TEX, "texture_rotate 1 90", "texture_rotate 2 270"), S(TEX, "texture_rotate 1 0"), S(TEX, "texture_rotate 1 45"), S(TEX, "texture_rotate 1 360"), S(TEX, "texture_rotate 1 -90"), S(TEX, "texture_rotate 1 91"), S(TEX, "texture_rotate 1 89"),
     S(TEX, "texture_rotate 1 269"), S(TEX, "texture_rotate 1 271"), S(TEX, "texture_rotate 1 179"), S(TEX, "texture_rotate 1 181"), S(TEX, "texture_rotate 9 90"), S(TEX, R4[:1], "texture_rotate 3 90"), S(TEX, "texture_rotate 1"), S(TEX, "texture_rotate 1 90 90"), S(TEX, "texture_rotate x 90"),
     S(TEX, "texture_rotate 1 x"), S(TEX, "texture_rotate 1 90", "undo", "redo"), S(TEX, "texture_rotate 1 90", "undo", "texture_rotate 1 180")], "texture_rotate 1 90")
row("D8-SKETCHUP-CENSUS-0138", "TextureResetPosition", "texture_reset", "Texture > Reset Position",
    "sets the texture angle and the texture offset (changed by texture_move ID DX DY) of the named face back to zero, and is refused when they already are zero, for a missing item, a malformed number or an item that is not a face; one undo step (undo brings the angle and offset back)",
    "the position of the texture image on the face and projected textures in the reference program", [S(TEX, "texture_rotate 1 90", "texture_reset 1"), S(TEX, "texture_move 1 3 -4", "texture_reset 1"), S(TEX, "texture_rotate 1 180", "texture_move 1 5 6", "texture_reset 1"), S(TEX, "texture_reset 1"),
     S(TEX, "texture_rotate 1 90", "texture_reset 2"), S(TEX, "texture_move 1 0 0", "texture_reset 1"), S(TEX, "texture_move 1 1 0", "texture_reset 1", "texture_reset 1"), S(TEX, "texture_move 1 0 1", "texture_reset 1"), S(TEX, "texture_reset 9"), S(TEX, R4[:1], "texture_reset 3"),
     S(TEX, "texture_reset x"), S(TEX, "texture_reset"), S(TEX, "texture_reset 1 2"), S(TEX, "texture_rotate 1 90", "texture_reset 1", "undo", "redo"), S(TEX, "texture_move 1 999999999 0", "texture_move 1 999999999 0", "texture_reset 1"), S(TEX, "texture_move 1 x 0"),
     S(TEX, "texture_move 1 1"), S(TEX, "texture_move 9 1 1"), S(TEX, R4[:1], "texture_move 3 1 1"), S(TEX, "texture_move 1 5 6", "texture_move 1 -5 -6"), S(TEX, "texture_move 1 1 2", "undo", "texture_reset 1"), S(TEX, ["texture_move 1 999999999 0"] * 10, "texture_move 1 10 0", "texture_move 1 1 0", "texture_move 1 0 1"), S(TEX, ["texture_move 1 0 999999999"] * 10, "texture_move 1 0 10", "texture_move 1 0 1", "texture_move 1 1 0"), S(TEX, ["texture_move 1 -999999999 0"] * 10, "texture_move 1 -10 0", "texture_move 1 -1 0")], "texture_rotate 1 90", )
row("D8-SKETCHUP-CENSUS-0029", "CloseGroupContext", "edit_close", "Close Group/Component",
    "leaves the innermost open group or component (edit_open ID opens one, nesting as deep as wanted, the context line lists the open ones outermost first), is refused when none is open, and a context entry whose item no longer exists is dropped; neither command is an undo step",
    "the interface's breadcrumbs, the dimming of the outside model and what the reference program shows while a group is open",
    [S(INST, "edit_open 1", "edit_close"), S(INST, "edit_open 1", "edit_open 2", "edit_close"), S(INST, "edit_open 1", "edit_open 2", "edit_close", "edit_close"), S(INST, "edit_open 1", "edit_open 2", "edit_close", "edit_close", "edit_close"), S(INST, "edit_close"), S("edit_close"),
     S(INST, "edit_open 1", "edit_open 1"), S(INST, "edit_open 1", "edit_open 3", "edit_open 2", "edit_close"), S(INST, FACES[:1], "edit_open 5"), S(INST, "edit_open 9"), S(INST, "edit_open 0"), S(INST, "edit_open x"), S(INST, "edit_open"), S(INST, "edit_open 1 2"),
     S(INST, "edit_open 1", "edit_close 1"), S(INST, "edit_open 1", "select 1", "erase", "edit_close"), S(INST, "edit_open 1", "edit_open 2", "select 1", "erase"), S(INST, "edit_open 1", "edit_close", "undo"), S(INST, "edit_open 1", "move 1 1 1", "select 1", "move 1 1 1", "edit_close"),
     S("add_group 0 0 0 1 1 1", "edit_open 1", "undo", "edit_close"), S(INST, "edit_open 1", "undo", "redo", "edit_close")], "edit_close")


# ------------------------------------------------------------------------------------------------------------------------------ build
def with_modes(text, other):
    """`text` with the modes and context lines replaced by those of `other` (undo does not touch them)"""
    keep = [ln for ln in other.split("\n") if ln.startswith("modes ") or ln.startswith("context ")]
    out = []
    for ln in text.split("\n"):
        if ln.startswith("modes ") or ln.startswith("context "):
            ln = keep.pop(0)
        out.append(ln)
    return "\n".join(out)


def run_case(lines):
    b = O.Board()
    steps = []
    pdump = b.dump()
    pu, pr = 0, 0
    for ln in lines:
        ok, msg = b.run(ln)
        now = b.dump()
        rec = ok and len(b.undo) == pu + 1 and len(b.redo) == 0 and ln.split(" ")[0] not in ("undo", "redo")
        steps.append({"cmd": ln, "ok": ok, "msg": msg, "dump": now, "prev": pdump, "uprev": with_modes(pdump, now), "u": len(b.undo), "r": len(b.redo), "pu": pu, "pr": pr, "rec": rec})
        pdump, pu, pr = now, len(b.undo), len(b.redo)
    return steps


def cstr(t):
    out = []
    for byte in t.encode("utf-8"):
        c = chr(byte)
        if c == "\\" or c == '"':
            out.append("\\" + c)
        elif c == "\n":
            out.append("\\n")
        elif 32 <= byte < 127:
            out.append(c)
        else:
            out.append("\\%03o" % byte)
    return '"' + "".join(out) + '"'


def cmdstr(t):
    return 'std::string(%s, %d)' % (cstr(t), len(t.encode("utf-8"))) if "\x00" in t else cstr(t)


def main():
    pool, pool_idx = [], {}

    def pid(t):
        if t not in pool_idx:
            pool_idx[t] = len(pool)
            pool.append(t)
        return pool_idx[t]
    rows_out, data, seen = [], [], set()
    stats = {}
    for r in ROWS:
        assert r["id"] not in seen
        seen.add(r["id"])
        cases = [list(c) for c in r["cases"]]
        # the case with two redo entries pending: the first case's setup, fillers, two undos, then the row's own call (and, when that call is no undo step, a recorded call)
        base = [c for c in cases if run_case(c)[-1]["ok"]][0]
        last = base[-1]
        if O.TABLE[last.split(" ")[0]][2] == 1:
            cases.append(mid(base[:-1], last))
        else:
            cases.append(mid(base, "layer_add Fa9"))
        out_cases = []
        nacc = nref = nrec = nmid = 0
        for lines in cases:
            st = run_case(lines)
            nref += len(st)
            nacc += sum(1 for s in st if s["ok"])
            nrec += sum(1 for s in st if s["rec"])
            out_cases.append("{" + ", ".join('{%s, %s, %s, %d, %d, %d, %d, %d, %d, %d, %s}' % (cmdstr(s["cmd"]), "true" if s["ok"] else "false", cstr(s["msg"]), pid(s["dump"]), pid(s["prev"]), pid(s["uprev"]), s["u"], s["r"], s["pu"], s["pr"], "true" if s["rec"] else "false") for s in st) + "}")
            # the mid-journal case: some step made with redo >= 2 pending and cursor above 0 must be a recorded accepted call that clears the redo list
            for i, s in enumerate(st):
                if i > 0 and st[i - 1]["r"] >= 2 and st[i - 1]["u"] >= 1 and s["rec"] and s["r"] == 0:
                    nmid += 1
        assert nmid >= 1, r["id"]
        assert any(s["ok"] for c in cases for s in run_case(c) if s["cmd"].split(" ")[0] == r["cmd"]) or r["cmd"] in ("copy_toggle", "uniform_toggle"), r["id"]
        assert any((not s["ok"]) for c in cases for s in run_case(c)), r["id"]
        stats[r["id"]] = (len(cases), nref, nacc, nrec, nmid)
        data.append((r, out_cases, len(cases), nref))
        feat = r["feat"]
        stmt = "Dino 8 keeps the %s feature as the command %s of its layout and modelling edit model: it %s; it takes only the declared arguments and refuses every other call with a message that starts with the command name, leaving the board and the undo list as they were." % (feat, r["cmd"], r["effect"])
        sid = "D8-SKETCHUP-SPLITB-%d" % (6550 + len(rows_out) + 1)
        rows_out.append({"id": r["id"], "test": "extra::" + FAM + r["test"], "program": "sketchup", "op": "the model command %s: %s" % (r["cmd"], r["effect"]),
                         "statement": stmt, "split_id": sid, "rest": r["rest"],
                         "corpus": "fam_censushundredfive_tests.cpp: %d scripted calls in %d cases of the model command %s (%d accepted, %d undo steps, %d with two redo entries pending; refused, undone, redone) replayed against the independent model's texts" % (nref, len(cases), r["cmd"], nacc, nrec, nmid),
                         "tolerance": {"class": "EXACT", "threshold": "board texts, messages and depths compared exactly"}, "clauses": CLAUSES,
                         "notes": "P2 census105 2026-12-31: test extra::%s%s in dino8-kernel/tests/extra/fam_censushundredfive_tests.cpp, tables from tools/xo/family_harness/gen_censushundredfive.py (oracle: censushundredfive_oracle.py, a Python model with exact rational arithmetic and a copied-state undo journal); clauses c1, c2, c3 all asserted; narrowed to the model command %s of the layout and modelling edit model, remainder in open row %s" % (FAM, r["test"], r["cmd"], sid)})
    h = ["// GENERATED by tools/xo/family_harness/gen_censushundredfive.py - do not edit; regenerate with the script.",
         "// Case tables of the census105 family. Every expected text comes from tools/xo/family_harness/censushundredfive_oracle.py.", "#pragma once", "",
         "#include <string>", "#include <vector>", "", '#include "../fam_censushundredfive_types.h"', "", "namespace fam_censushundredfive {", "",
         "inline const std::vector<const char*> k_texts = {"]
    h += ["    %s," % cstr(t) for t in pool]
    h += ["};", "", "inline const std::vector<DocRow> k_doc_rows = {"]
    for r, cases, _, _ in data:
        h.append("    {%s, {%s}}," % (cstr(r["id"]), ",\n      ".join(cases)))
    h += ["};", "", "}  // namespace fam_censushundredfive", ""]
    open(os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censushundredfive_data.h"), "w").write("\n".join(h))
    t = ["// GENERATED by tools/xo/family_harness/gen_censushundredfive.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each replays only its own row's scripted calls from data/fam_censushundredfive_data.h through fam_censushundredfive_support.h.",
         '#include "data/fam_censushundredfive_data.h"', '#include "fam_censushundredfive_support.h"', '#include "test_registry.h"', ""]
    for r, _, _, _ in data:
        t.append("D8_EXTRA_TEST(%s%s) {" % (FAM, r["test"]))
        for c in ("c1", "c2", "c3"):
            t.append("  // clause: %s %s" % (r["id"], c))
            t.append('  %s::CheckDoc("%s", %d);' % (NS, r["id"], int(c[1])))
        t.append("}")
        t.append("")
    open(os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censushundredfive_tests.cpp"), "w").write("\n".join(t))
    json.dump(rows_out, open(os.path.join(HERE, "censushundredfive_rows.json"), "w"), indent=1)
    print("rows %d, texts %d, calls %d" % (len(ROWS), len(pool), sum(d[3] for d in data)))
    for k, v in stats.items():
        print(k, v)


if __name__ == "__main__":
    main()
