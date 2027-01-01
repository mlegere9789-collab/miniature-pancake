#!/usr/bin/env python3
"""Generator of the census107 family: Blender operator rows with a document-state effect (add, delete, duplicate, join, separate, mirror, move, apply, ...)
on a small own line-layer drawing document with undo, redo, save and load.

Writes dino8-kernel/tests/extra/data/fam_censusonehundredseven_data.h, fam_censusonehundredseven_tests.cpp and
tools/xo/family_harness/censusonehundredseven_rows.json. Every expected text, message and depth comes only from censusonehundredseven_oracle.py
(the command table and the rules are written in that file, in the spec's own words).

Each row gets: its hand-written scripts (accepted calls with closed-form numbers and semantic refusals), a guard battery (no object, no layer, hidden layer,
locked layer, no frame, nothing selected, locked material), an argument battery built from the command's argument kinds (near-miss numbers, every proper
prefix of each word, upper case, first and last character altered, padding, wrong counts, near-miss command names), a pending-redo script (an accepted call
made with two redo steps pending, then redo refused), load scripts (save text replayed, bad texts of mixed kinds refused, load from a pending-redo
state) and a byte loop (all 256 byte values after and before the command name).
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
sys.path.insert(0, HERE)
import censusonehundredseven_oracle as O  # noqa: E402

# ------------------------------------------------------------------------------------------------------------------------------ setups
OBJ = ["obj_add A"]
LAY = OBJ + ["layer_add L1"]
FRM = LAY + ["frame_goto 3", "blank_frame_add"]
S1 = "stroke_new 0 0 0 0 10 0 0 10 10 0"
S2 = "stroke_new 1 5 5 5 -7 -3 1"
S3 = "stroke_new 2 -13 27 -5 4 -9 8 17 22 -31 0 0 0"
S4 = "stroke_new 0 1 1 1 2 2 2 3 3 3 4 4 4 5 5 5"
ST = FRM + [S1, S2, S3, S4]
ALL = ST + ["select_all select"]
M0 = ST + ["material_select 0"]
M1 = ST + ["material_select 1"]
M2 = ST + ["material_select 2"]
LAYS3 = OBJ + ["layer_add A1", "layer_add A2", "layer_add A3"]
ML = ST + ["layer_add L2", "blank_frame_add", "stroke_new 3 1 2 3 4 5 6"]
MLS = ML + ["layer_active 1", "select_all select"]
MODS2 = OBJ + ["mod_add offset 1 2 3", "mod_add scale 50"]
MODS3 = OBJ + ["mod_add offset 1 2 3", "mod_add scale 50", "mod_add offset -4 5 -6"]


def pts(n, base=1):
    return " ".join("%d %d %d" % (base + i, base - i, 2 * i) for i in range(n))


def S(text):
    return [x for x in text.split(";") if x]


# (id, command, Blender operator title, source op, what it does (own words), remainder, good state, example call, guard flags, extra cases)
# guard flags: O no object, Y no active layer, H hidden layer, L locked layer, F no frame here, S nothing selected, M locked material
ROWS = []
# rows whose tests stay in the family corpus (the command is gated code) but which are not credited: another branch owns the register row
WITHDRAWN = {"D8-BLENDER-CENSUS-2533"}


def row(rid, cmd, title, op, rest, gs, ex, flags, *extra):
    ROWS.append(dict(id=rid, cmd=cmd, title=title, op=op, rest=rest, gs=gs, ex=ex, flags=flags, extra=[(a, S(b)) for a, b in extra]))


row("D8-BLENDER-CENSUS-2564", "obj_add", "Gpencil Add", "adds an object with no layers, named by the one argument (1 to 16 of A-Z a-z 0-9 _ -, not used by another object), at most 4 objects, and makes it the active object; it answers its number",
    "the reference application's placement, rotation and default layers of a new drawing object", [], "obj_add A", "",
    ([], "obj_add A;obj_add B;obj_add A;obj_add C;obj_add D;obj_add E;obj_select 2;obj_add z-9_"),
    ([], "obj_add 0123456789abcdef;obj_add 0123456789abcdefg;obj_add a_b-C;obj_add a.b;obj_add ;obj_add a b;obj_add a+b"),
    ([], "obj_add AZaz09_-;obj_add 0;obj_add Z;obj_add z;obj_add 9"))
row("D8-BLENDER-CENSUS-2565", "mod_add", "Gpencil Modifier Add", "adds a modifier at the end of the active object's stack (at most 6): offset with three whole numbers or scale with one percentage 1 to 1000, named by its type with .001 style suffixes to stay unique; it answers its place",
    "the reference application's modifier types, their properties and evaluation", OBJ, "mod_add offset 1 -2 3", "O",
    (OBJ, "mod_add offset 1 -2 3;mod_add scale 150;mod_add offset 0 0 0;mod_add scale 1;mod_add scale 1000;mod_add scale 0;mod_add scale 1001;mod_add offset 99999 -99999 5;mod_add offset 100000 0 0;mod_add offset -100000 0 0;mod_add twist 1;mod_add offset 1 2;mod_add scale;mod_add;mod_add scale 2 3;mod_add offset 1 2 3 4;mod_add Offset 1 2 3;mod_add offset 1 2 x"),
    (OBJ, "mod_add scale 1;mod_add scale 2;mod_add scale 3;mod_add offset 4 4 4;mod_add scale 5;mod_add offset 6 6 6;mod_add scale 7"))
row("D8-BLENDER-CENSUS-2570", "mod_remove", "Gpencil Modifier Remove", "removes modifier i of the active object's stack (1 to 6), refused when there is none; the later ones move up by one",
    "the reference application's modifier panel and the effect on the evaluated drawing", MODS3, "mod_remove 2", "O",
    (MODS3, "mod_remove 1;mod_remove 1;mod_remove 1;mod_remove 1;mod_remove 6;mod_remove 7;mod_remove 0"),
    (MODS3, "mod_remove 3;mod_remove 3;mod_remove 2;mod_remove 1"))
row("D8-BLENDER-CENSUS-2567", "mod_copy", "Gpencil Modifier Copy", "copies modifier i of the stack directly after it with a unique name (at most 6 modifiers, refused when there is no modifier i)",
    "the reference application's copy of modifier settings to other objects", MODS2, "mod_copy 2", "O",
    (MODS2, "mod_copy 1;mod_copy 1;mod_copy 2;mod_copy 5;mod_copy 6;mod_copy 1;mod_copy 7"),
    (OBJ + ["mod_add scale 9"], "mod_copy 1;mod_copy 1;mod_copy 2;mod_copy 1"))
row("D8-BLENDER-CENSUS-2569", "mod_up", "Gpencil Modifier Move Up", "swaps modifier i of the stack with the one before it (refused for the first one and for a number with no modifier)",
    "the reference application's ordering of modifier evaluation on the drawing", MODS3, "mod_up 2", "O",
    (MODS3, "mod_up 1;mod_up 3;mod_up 3;mod_up 2;mod_up 2;mod_up 4;mod_up 0"))
row("D8-BLENDER-CENSUS-2568", "mod_down", "Gpencil Modifier Move Down", "swaps modifier i of the stack with the one after it (refused for the last one and for a number with no modifier)",
    "the reference application's ordering of modifier evaluation on the drawing", MODS3, "mod_down 2", "O",
    (MODS3, "mod_down 3;mod_down 1;mod_down 1;mod_down 2;mod_down 2;mod_down 4;mod_down 0"))
row("D8-BLENDER-CENSUS-2566", "mod_apply", "Gpencil Modifier Apply", "applies modifier i to every point of every stroke of the active object (offset adds its three numbers, scale multiplies by the percentage and rounds down) and removes it; refused when a result leaves 99999; it answers the number of points",
    "the reference application's evaluation of modifiers, its per-layer and per-frame options and its apply flags", ST + ["mod_add offset 10 -10 1000", "mod_add scale 150", "mod_add scale 33"], "mod_apply 1", "O",
    (ST + ["mod_add offset 10 -10 1000", "mod_add scale 150", "mod_add scale 33"], "mod_apply 2;mod_apply 1;mod_apply 1;mod_apply 1;mod_apply 1"),
    (ST + ["stroke_new 0 20000 -20000 0", "mod_add scale 1000", "mod_add offset 79999 0 0", "mod_add offset 1 0 0"], "mod_apply 1;mod_apply 2;mod_apply 3;mod_apply 4;mod_remove 1;mod_apply 1;mod_apply 1"),
    (ML + ["mod_add scale 200", "hide"], "mod_apply 1"),
    (ST + ["stroke_new 3 -10 -20 -30 10 20 30", "mod_add scale 50", "mod_add scale 100", "mod_add scale 1"], "mod_apply 1;mod_apply 1;mod_apply 1"))
row("D8-BLENDER-CENSUS-2467", "layer_add", "Layer Add", "adds a layer with the given name (1 to 16 of A-Z a-z 0-9 _ -, unused in the object, at most 8 layers) directly above the active layer and makes it active; it answers its number",
    "the reference application's layer defaults (opacity, blend, tint) and its viewport behaviour", OBJ, "layer_add L1", "O",
    (OBJ, "layer_add L1;layer_add L2;layer_active 1;layer_add L3;layer_add L1;layer_add L4;layer_add L5;layer_add L6;layer_add L7;layer_add L8;layer_add L9;layer_add L3"),
    (LAY, "layer_add L1;layer_add l1;layer_add L-1;layer_add L_1"))
row("D8-BLENDER-CENSUS-2476", "layer_remove", "Layer Remove", "removes layer i (1 to 8, refused when there is none), drops its name from every layer's mask list and moves the active layer by a closed rule (the layer before it when the active one is removed, otherwise the same layer)",
    "the reference application's removal of the strokes' animation data and its confirmation", LAYS3, "layer_remove 3", "O",
    (LAYS3, "layer_remove 3;layer_remove 1;layer_remove 1;layer_remove 1"),
    (LAYS3, "layer_active 2;layer_remove 1;layer_remove 2;layer_remove 5;layer_remove 0;layer_remove 9"),
    (LAYS3 + ["layer_mask_add 1 2", "layer_mask_add 1 3", "layer_mask_add 3 2", "layer_active 2"], "layer_remove 2;layer_remove 3;layer_remove 1"))
row("D8-BLENDER-CENSUS-2468", "layer_duplicate", "Layer Duplicate", "duplicates layer i with all frames, strokes and masks directly above it under a unique name (the old name plus .001 style suffix) and makes the copy active; at most 8 layers",
    "the reference application's copy of layer settings other than names, frames and strokes", ML, "layer_duplicate 1", "O",
    (ML, "layer_duplicate 1;layer_duplicate 1;layer_duplicate 2;layer_duplicate 9;layer_duplicate 1;layer_duplicate 1;layer_duplicate 1;layer_duplicate 1;layer_duplicate 1"),
    (ML + ["layer_mask_add 1 2"], "layer_duplicate 1;layer_duplicate 3"))
row("D8-BLENDER-CENSUS-2475", "layer_move", "Layer Move", "swaps layer i with its upper or lower neighbour (up or down), refused at the top or bottom; the active layer stays the same layer",
    "the reference application's drag ordering in the layer list", LAYS3, "layer_move 3 down", "O",
    (LAYS3, "layer_move 3 up;layer_move 1 down;layer_move 2 up;layer_move 3 down;layer_active 1;layer_move 1 up;layer_move 2 up;layer_move 9 up;layer_move 2 sideways"))
row("D8-BLENDER-CENSUS-2466", "layer_active", "Layer Active", "makes layer i the active layer (refused when there is none); it is not an undo step",
    "the reference application's selection of layers from the layer list", LAYS3, "layer_active 1", "O",
    (LAYS3, "layer_active 1;layer_active 3;layer_active 4;layer_active 0;undo;layer_active 2;redo;undo;redo"))
row("D8-BLENDER-CENSUS-2470", "layer_isolate", "Layer Isolate", "hides every layer except layer i and shows it; a second call while exactly that layer is the visible one shows all layers again",
    "the reference application's isolate of layers in its editors", LAYS3, "layer_isolate 2", "O",
    (LAYS3, "layer_isolate 2;layer_isolate 2;layer_isolate 1;hide;layer_isolate 1;reveal;layer_isolate 9"),
    (LAY, "layer_isolate 1;layer_isolate 1"),
    (LAYS3 + ["layer_active 1", "hide", "layer_active 2", "hide", "layer_active 3", "hide"], "layer_isolate 2;layer_isolate 2;layer_isolate 1"),
    (LAYS3 + ["layer_active 2", "hide"], "layer_isolate 2;layer_isolate 2;reveal;layer_isolate 2"))
row("D8-BLENDER-CENSUS-2471", "layer_lock_all", "Layer Lock All", "locks or unlocks every layer of the active object (lock or unlock), refused when it has no layers; it answers how many layers it set",
    "the reference application's per-layer lock flag in its list and its protection of strokes", LAYS3, "layer_lock_all lock", "O",
    (LAYS3, "layer_lock_all lock;layer_lock_all unlock;layer_lock_all unlock;layer_lock_all toggle"),
    (OBJ, "layer_lock_all lock"))
row("D8-BLENDER-CENSUS-2461", "hide", "Hide", "hides the active layer (refused when there is none or it is hidden already)",
    "the reference application's hide options for strokes and its viewport redraw", LAYS3, "hide", "OY",
    (LAYS3, "hide;hide;layer_active 2;hide;reveal;reveal;hide"))
row("D8-BLENDER-CENSUS-2499", "reveal", "Reveal", "shows every hidden layer of the active object (refused when none is hidden); it answers how many",
    "the reference application's reveal options for layers and strokes and its selection of what it shows", LAYS3 + ["hide", "layer_active 1", "hide"], "reveal", "O",
    (LAYS3 + ["hide", "layer_active 1", "hide"], "reveal;reveal"),
    (LAYS3, "reveal"))
row("D8-BLENDER-CENSUS-2474", "layer_merge", "Layer Merge", "merges layer i into the layer below it (frames of equal number join with the upper strokes after the lower ones, other frames are added in order, at most 8 frames and 8 strokes a frame), removes layer i from the masks and makes the lower layer active; refused for layer 1 and for a locked layer",
    "the reference application's merge of opacity, tint and blend into the result", ML, "layer_merge 2", "O",
    (ML + ["frame_goto 5", "blank_frame_add", "stroke_new 3 9 9 9", "frame_goto 3"], "layer_merge 2;layer_merge 1"),
    (ML + ["layer_lock_all lock"], "layer_merge 2"),
    (ML + ["stroke_new 3 1 1 1", "stroke_new 3 1 1 2", "stroke_new 3 1 1 3", "stroke_new 3 1 1 4"], "layer_merge 2"),
    (LAYS3 + ["layer_mask_add 1 3", "layer_mask_add 2 3", "layer_mask_add 3 1"], "layer_merge 3;layer_merge 2"))
row("D8-BLENDER-CENSUS-2472", "layer_mask_add", "Layer Mask Add", "adds layer j to the mask list of layer i (refused for i equal to j, for a layer that is missing and for one already in the list)",
    "the reference application's evaluation of masks when it draws", LAYS3, "layer_mask_add 1 2", "O",
    (LAYS3, "layer_mask_add 1 2;layer_mask_add 1 2;layer_mask_add 1 1;layer_mask_add 1 3;layer_mask_add 3 1;layer_mask_add 4 1;layer_mask_add 1 4;layer_mask_add 1 9"))
row("D8-BLENDER-CENSUS-2473", "layer_mask_remove", "Layer Mask Remove", "removes layer j from the mask list of layer i (refused when it is not in the list or a layer is missing)",
    "the reference application's mask invert and evaluation flags", LAYS3 + ["layer_mask_add 1 2", "layer_mask_add 1 3"], "layer_mask_remove 1 2", "O",
    (LAYS3 + ["layer_mask_add 1 2", "layer_mask_add 1 3"], "layer_mask_remove 1 2;layer_mask_remove 1 2;layer_mask_remove 1 3;layer_mask_remove 2 1;layer_mask_remove 9 1;layer_mask_remove 1 9"))
row("D8-BLENDER-CENSUS-2469", "layer_duplicate_object", "Layer Duplicate Object", "copies the active layer to the end of another object's layers (1 to 4, not the active one, at most 8 layers there) under a name unique in that object and makes the copy that object's active layer",
    "the reference application's choice of target by a menu and its copy of materials", ML + ["obj_add B", "layer_add L1", "obj_select 1"], "layer_duplicate_object 2", "OY",
    (ML + ["obj_add B", "layer_add L1", "obj_select 1", "layer_active 1"], "layer_duplicate_object 2;layer_duplicate_object 2;layer_duplicate_object 1;layer_duplicate_object 3;layer_duplicate_object 4"),
    (ML + ["obj_add B"] + ["layer_add X%d" % i for i in range(8)] + ["obj_select 1"], "layer_duplicate_object 2"))
row("D8-BLENDER-CENSUS-2441", "blank_frame_add", "Blank Frame Add", "adds an empty frame at the current frame number to the active layer (frames stay ordered, at most 8 a layer, refused when that frame exists or the layer is hidden or locked)",
    "the reference application's frame insertion options (all layers, duplicate, shift of keys)", LAY + ["frame_goto 3"], "blank_frame_add", "OYHL",
    (LAY, "frame_goto 3;blank_frame_add;blank_frame_add;frame_goto 0;blank_frame_add;frame_goto 9999;blank_frame_add;frame_goto 500;blank_frame_add;frame_goto 7;blank_frame_add;frame_goto 8;blank_frame_add;frame_goto 9;blank_frame_add;frame_goto 10;blank_frame_add;frame_goto 11;blank_frame_add"))
row("D8-BLENDER-CENSUS-2438", "frame_delete", "Active Frame Delete", "deletes the active layer's frame at the current frame number with its strokes (refused when there is none or the layer is hidden or locked)",
    "the reference application's deletion across layers and its effect on animation keys", FRM, "frame_delete", "OYHLF",
    (ST, "frame_delete;frame_delete;frame_goto 0;frame_delete;frame_goto 3;blank_frame_add;frame_delete"))
row("D8-BLENDER-CENSUS-2459", "frame_duplicate", "Frame Duplicate", "copies the frame at the current number to the next frame number for the active layer or for every visible unlocked layer that has one (active or all), refused when a target exists, past 9999, or over 8 frames",
    "the reference application's duplicate of keys and its choice of next key", ST, "frame_duplicate active", "OYHLF",
    (ST, "frame_duplicate active;frame_duplicate active;frame_goto 4;frame_duplicate active;frame_duplicate all;frame_goto 3;frame_duplicate all"),
    (ML, "frame_duplicate all;frame_goto 3;frame_duplicate all"),
    (ML + ["hide"], "frame_duplicate all"),
    (ST + ["layer_lock_all lock", "layer_add L2", "blank_frame_add"], "frame_duplicate all;frame_goto 3;frame_duplicate all"),
    (ST + ["frame_goto 9999", "blank_frame_add"], "frame_duplicate active"),
    (OBJ, "frame_duplicate all"),
    (LAY, "frame_duplicate all"),
    (LAY + ["frame_goto %d" % k for k in (1,)] + ["blank_frame_add"] + sum([["frame_goto %d" % k, "blank_frame_add"] for k in (3, 5, 7, 9, 11, 13, 15)], []) + ["frame_goto 1"], "frame_duplicate active;frame_duplicate all"))
row("D8-BLENDER-CENSUS-2456", "frame_clean_duplicate", "Frame Clean Duplicate", "removes from the active layer every frame whose strokes equal those of the frame before it (points, cyclic flag, material, colour and weight; selection is ignored), refused when there is none",
    "the reference application's tolerance and its choice of what to keep", ST + ["frame_duplicate active", "frame_goto 4", "frame_duplicate active", "frame_goto 3"], "frame_clean_duplicate", "OYHL",
    (ST + ["frame_duplicate active", "frame_goto 4", "frame_duplicate active", "frame_goto 3"], "frame_clean_duplicate;frame_clean_duplicate"),
    (ST + ["frame_duplicate active", "frame_goto 4", "frame_duplicate active", "frame_goto 5", "select_all select", "mirror x origin", "frame_goto 3"], "frame_clean_duplicate"),
    (ST, "frame_clean_duplicate"),
    (ST + ["frame_duplicate active", "frame_goto 4", "select_all select", "frame_goto 3"], "frame_clean_duplicate"))
row("D8-BLENDER-CENSUS-2458", "frame_clean_loose", "Frame Clean Loose", "removes from every frame of the active layer the strokes with at most k points (k 1 to 16), refused when none; it answers how many",
    "the reference application's definition of loose points and its threshold unit", ST, "frame_clean_loose 2", "OYHL",
    (ST, "frame_clean_loose 1;frame_clean_loose 2;frame_clean_loose 2;frame_clean_loose 16;frame_clean_loose 17;frame_clean_loose 0;frame_clean_loose 4"),
    (ST + ["frame_duplicate active", "frame_goto 4"], "frame_clean_loose 3"))
row("D8-BLENDER-CENSUS-2503", "select_all", "Select All", "selects, deselects, inverts or toggles the strokes of the current frame of the active layer; strokes of a hidden material are never selected by select or invert; it answers how many are selected afterwards (toggle deselects when any is selected)",
    "the reference application's point and segment selection modes and its viewport highlight", ST, "select_all select", "OYHF",
    (ST, "select_all select;select_all invert;select_all toggle;select_all toggle;select_all invert;select_all deselect;select_all deselect"),
    (ST + ["material_hide 1"], "select_all select;select_all invert;select_all toggle;select_all toggle;select_all invert"),
    (FRM, "select_all select"))
row("D8-BLENDER-CENSUS-2446", "delete", "Delete", "deletes the selected strokes of the current frame of the active layer (refused when none is selected or a selected stroke uses a locked material); it answers how many",
    "the reference application's point level deletion and its dissolve options", M0, "delete", "OYHLFSM",
    (ALL, "delete"), (M0, "delete;select_all select;delete"), (M2 + ["material_lock_all"], "delete"))
row("D8-BLENDER-CENSUS-2449", "duplicate", "Duplicate", "appends copies of the selected strokes to the current frame (at most 8 strokes), selects the copies and deselects the originals; it answers how many",
    "the reference application's duplicate of points and its interactive move", M0, "duplicate", "OYHLFSM",
    (M0, "duplicate;duplicate;duplicate;undo;duplicate"), (ALL, "duplicate;duplicate"))
row("D8-BLENDER-CENSUS-2450", "duplicate_move", "Duplicate Move", "duplicates the selected strokes as duplicate does and moves the copies by the vector dx dy dz (not all zero, every coordinate staying within 99999)",
    "the reference application's interactive transform, snapping and constraint options", M0, "duplicate_move 5 -5 0", "OYHLFSM",
    (M0, "duplicate_move 5 -5 0;duplicate_move 0 0 0;duplicate_move 99999 0 0;duplicate_move 0 0 -99999;duplicate_move 1 0 0;duplicate_move 100000 0 0"),
    (ST + ["stroke_new 3 99990 0 0", "material_select 3"], "duplicate_move 9 0 0;duplicate_move 1 0 0;duplicate_move 0 0 -99999;duplicate_move 10 0 0;select_all deselect;duplicate_move 1 1 1"))
row("D8-BLENDER-CENSUS-2487", "mirror", "Mirror", "reflects every point of the selected strokes across the plane of the axis x, y or z through the origin or the cursor (v becomes 2c minus v, refused when a result leaves 99999)",
    "the reference application's pivot points, orientations and proportional options", ALL, "mirror x origin", "OYHLFSM",
    (ALL, "mirror x origin;mirror y origin;mirror z origin;mirror x origin;cursor_set 3 -4 5;mirror x cursor;mirror y cursor;mirror z cursor"),
    (M0 + ["cursor_set 99999 0 0"], "mirror x cursor;mirror y origin"),
    (ST + ["stroke_new 3 99999 -99999 0", "material_select 3"], "mirror x origin;mirror y origin;mirror x cursor;mirror z cursor"))
row("D8-BLENDER-CENSUS-2530", "stroke_flip", "Stroke Flip", "reverses the order of the points of every selected stroke",
    "the reference application's flip of direction used by its fills and brushes", ALL, "stroke_flip", "OYHLFSM",
    (M2, "stroke_flip;stroke_flip"), (ALL, "stroke_flip"), (ALL, "select_all deselect;stroke_flip"))
row("D8-BLENDER-CENSUS-2527", "stroke_cyclical_set", "Stroke Cyclical Set", "opens, closes or toggles the cyclic flag of the selected strokes; closing needs 3 points, a call that changes nothing is refused; it answers how many changed",
    "the reference application's geometry of a closed stroke and its fill", M0, "stroke_cyclical_set close", "OYHLFSM",
    (M0, "stroke_cyclical_set close;stroke_cyclical_set close;stroke_cyclical_set toggle;stroke_cyclical_set toggle;stroke_cyclical_set open;stroke_cyclical_set open"),
    (ALL, "stroke_cyclical_set close;stroke_cyclical_set toggle;stroke_cyclical_set open"),
    (M1, "stroke_cyclical_set open;stroke_cyclical_set toggle;stroke_cyclical_set close"))
row("D8-BLENDER-CENSUS-2531", "stroke_join", "Stroke Join", "joins the selected strokes (at least 2, at most 16 points together) into the first selected one in frame order, open, keeping its material, colour and weight",
    "the reference application's join of end points, fitting and its options for combine and connect", M0, "stroke_join", "OYHLFSM",
    (ALL, "stroke_join"), (M2, "stroke_join"),
    (ST + ["stroke_new 3 1 1 1 2 2 2", "select_all select"], "stroke_join"),
    (ST + ["stroke_new 3 1 1 1 2 2 2 3 3 3", "select_all select"], "stroke_join"))
row("D8-BLENDER-CENSUS-2539", "stroke_separate", "Stroke Separate", "moves the selected strokes to a new layer with a unique name directly above the active layer (same frame number, at most 8 layers) and makes it active; it answers how many",
    "the reference application's separate modes (selected, by layer, by material) and its object level result", M0, "stroke_separate", "OYHLFSM",
    (M0, "stroke_separate;layer_active 1;stroke_separate;stroke_separate"),
    (MLS, "stroke_separate"),
    (ST + ["select_all select"] + ["layer_add X%d" % i for i in range(7)] + ["layer_active 1"], "stroke_separate"))
row("D8-BLENDER-CENSUS-2488", "move_to_layer", "Move To Layer", "moves the selected strokes to the same frame number of layer j (created when missing, at most 8 frames and 8 strokes there), refused for the active layer itself; the strokes stay selected",
    "the reference application's choice of layer by a menu and its keeping of frame data", MLS, "move_to_layer 2", "OYHLFSM",
    (MLS, "move_to_layer 2;move_to_layer 1;move_to_layer 3;move_to_layer 2"),
    (ST + ["layer_add L2", "layer_active 1", "select_all select"], "move_to_layer 2"),
    (MLS + ["stroke_new 3 0 0 0", "stroke_new 3 0 0 1", "stroke_new 3 0 0 2"], "move_to_layer 2"),
    (ML + sum((["frame_goto %d" % k, "blank_frame_add"] for k in (1, 2, 4, 5, 6, 7, 8)), []) + ["frame_goto 3", "layer_active 1", "select_all select"], "move_to_layer 2;move_to_layer 2"))
row("D8-BLENDER-CENSUS-2521", "snap_to_grid", "Snap To Grid", "moves every coordinate of the selected strokes to the nearest multiple of g (1 to 1000), a tie going up, refused when a result leaves 99999",
    "the reference application's grid size, units and its snap of the cursor", ALL, "snap_to_grid 10", "OYHLFSM",
    (ALL, "snap_to_grid 10;snap_to_grid 10;snap_to_grid 7;snap_to_grid 1;snap_to_grid 1000;snap_to_grid 1001;snap_to_grid 0"),
    (ST + ["stroke_new 3 99995 -99995 4", "material_select 3"], "snap_to_grid 10;snap_to_grid 5;snap_to_grid 2"),
    (ST + ["stroke_new 3 -15 15 25 -5 5 -25 -35 -45 -1 14 15 16", "material_select 3"], "snap_to_grid 10;snap_to_grid 10;undo;snap_to_grid 30;snap_to_grid 4"))
row("D8-BLENDER-CENSUS-2520", "snap_to_cursor", "Snap To Cursor", "moves every point of the selected strokes onto the cursor",
    "the reference application's offset option and its handling of the cursor location", M0 + ["cursor_set 7 -8 9"], "snap_to_cursor", "OYHLFSM",
    (ALL + ["cursor_set -1 2 -3"], "snap_to_cursor;select_all invert;select_all select;snap_to_cursor"))
row("D8-BLENDER-CENSUS-2519", "snap_cursor_to_selected", "Snap Cursor To Selected", "sets the cursor to the mean of all points of the selected strokes, each coordinate rounded down; it is an undo step",
    "the reference application's pivot choice (median, bounding box) and selection of points", M2, "snap_cursor_to_selected", "OYHLFS",
    (M2, "snap_cursor_to_selected;snap_cursor_to_selected"), (ALL, "snap_cursor_to_selected;undo;redo"), (M0, "snap_cursor_to_selected"),
    (M2 + ["material_lock_all"], "snap_cursor_to_selected"),
    (ST + ["stroke_new 3 -2 -2 -2 -4 -4 -4", "material_select 3"], "snap_cursor_to_selected"))
row("D8-BLENDER-CENSUS-2523", "stroke_arrange", "Stroke Arrange", "moves the selected strokes of the current frame to the top or bottom of the stack or one step up or down (order of the others kept), refused when the order would not change",
    "the reference application's draw order and its effect on fills", M1, "stroke_arrange top", "OYHLFS",
    (M1, "stroke_arrange top;stroke_arrange top;stroke_arrange bottom;stroke_arrange up;stroke_arrange up;stroke_arrange up;stroke_arrange up;stroke_arrange down;stroke_arrange sideways"),
    (M0, "stroke_arrange up;stroke_arrange down;stroke_arrange bottom;stroke_arrange top;stroke_arrange up"),
    (ALL, "stroke_arrange top;stroke_arrange up;stroke_arrange down;stroke_arrange bottom"))
row("D8-BLENDER-CENSUS-2533", "stroke_merge_by_distance", "Stroke Merge By Distance", "keeps the first point of each selected stroke and then each point whose squared distance to the last kept point exceeds d squared (d 0 to 1000), refused when no point is removed; it answers how many were removed",
    "the reference application's merge of end points across strokes and its unit of distance", ST + ["stroke_new 3 0 0 0 3 4 0 6 8 0 6 8 0", "stroke_new 3 1 1 1 1 1 1 2 2 2", "material_select 3"], "stroke_merge_by_distance 5", "OYHLFSM",
    (ST + ["stroke_new 3 0 0 0 3 4 0 6 8 0 6 8 0", "stroke_new 3 1 1 1 1 1 1 2 2 2", "material_select 3"], "stroke_merge_by_distance 4;stroke_merge_by_distance 5;stroke_merge_by_distance 0;stroke_merge_by_distance 1001;stroke_merge_by_distance 1000"),
    (ST + ["stroke_new 3 0 0 0 3 4 0 6 8 0", "material_select 3"], "stroke_merge_by_distance 4;stroke_merge_by_distance 5"))
row("D8-BLENDER-CENSUS-2541", "stroke_simplify_fixed", "Stroke Simplify Fixed", "keeps of each selected stroke the points whose index is a multiple of n+1 and the last point (n 1 to 8), refused when no point is removed; it answers how many were removed",
    "the reference application's iterative simplify and its error limit", ALL, "stroke_simplify_fixed 1", "OYHLFSM",
    (ALL, "stroke_simplify_fixed 1;stroke_simplify_fixed 1;stroke_simplify_fixed 2;stroke_simplify_fixed 8;stroke_simplify_fixed 9"),
    (M1, "stroke_simplify_fixed 1"))
row("D8-BLENDER-CENSUS-2544", "stroke_subdivide", "Stroke Subdivide", "inserts n points (1 to 4) between every pair of neighbours of each selected stroke (also the closing pair of a cyclic one), on the line at t over n+1 with each coordinate rounded down, refused over 16 points or when nothing is added",
    "the reference application's smoothing and pressure interpolation of new points", M1, "stroke_subdivide 1", "OYHLFSM",
    (M1, "stroke_subdivide 1;stroke_subdivide 3;stroke_subdivide 4;stroke_subdivide 1"),
    (ALL, "stroke_subdivide 1"),
    (M0, "stroke_cyclical_set close;stroke_subdivide 1;stroke_subdivide 2"),
    (ST + ["stroke_new 3 0 0 0", "material_select 3"], "stroke_subdivide 1"),
    (ST + ["stroke_new 3 0 0 0 -4 -8 -12", "material_select 3"], "stroke_subdivide 1;stroke_subdivide 1;undo;stroke_subdivide 3"))
row("D8-BLENDER-CENSUS-2542", "stroke_smooth", "Stroke Smooth", "replaces each interior point (every point of a cyclic stroke) of the selected strokes by the rounded down weighted mean (previous + 2 * point + next) / 4, refused when nothing changes; it answers how many strokes changed",
    "the reference application's smoothing factor, repeats and options for thickness and pressure", ALL, "stroke_smooth", "OYHLFSM",
    (ALL, "stroke_smooth;stroke_smooth;stroke_smooth"),
    (ST + ["stroke_new 3 0 0 0 100 100 100 0 0 0 -100 -100 -100", "material_select 3", "stroke_cyclical_set close"], "stroke_smooth;stroke_smooth"),
    (M1, "stroke_smooth"),
    (ST + ["stroke_new 3 0 0 0 4 4 4 8 8 8", "material_select 3"], "stroke_smooth"),
    (ST + ["stroke_new 3 -4 -4 -4 -8 -4 -4 -4 -4 -4", "material_select 3"], "stroke_smooth;stroke_smooth"))
row("D8-BLENDER-CENSUS-2485", "material_set", "Material Set", "sets the material slot of the selected strokes (0 to 7), refused when the target slot is locked (a selected stroke that sits on a locked slot is still moved)",
    "the reference application's material assignment from its slots and palettes", M0, "material_set 3", "OYHLFSM",
    (M0, "material_set 3;material_set 7;material_set 0;material_set 8;material_set 1"),
    (M0 + ["material_lock_unused"], "material_set 3;material_set 2"),
    (M0 + ["obj_add B", "layer_add LB", "blank_frame_add", "stroke_new 0 0 0 0", "material_lock_unused", "obj_select 1", "layer_duplicate_object 2", "obj_select 2", "select_all select"], "material_set 0;material_set 3;material_set 1"))
row("D8-BLENDER-CENSUS-2481", "material_lock_all", "Material Lock All", "locks all 8 material slots of the active object, refused when all are locked already; the commands delete and stroke_flip refuse strokes of a locked material",
    "the reference application's lock flags in its material list and its viewport effect, and whether any other editing command (material_set, the stroke moves and transforms) refuses strokes of a locked material", ST, "material_lock_all", "O",
    (ST, "material_lock_all;material_lock_all;material_unlock_all;material_unlock_all;material_lock_unused;material_lock_all"),
    (ALL, "material_lock_all;delete;stroke_flip;material_unlock_all;stroke_flip"))
row("D8-BLENDER-CENSUS-2486", "material_unlock_all", "Material Unlock All", "unlocks all 8 material slots of the active object, refused when none is locked",
    "the reference application's lock flags in its material list and its viewport effect", ST + ["material_lock_all"], "material_unlock_all", "O",
    (ST + ["material_lock_all"], "material_unlock_all;material_unlock_all;material_lock_unused;material_unlock_all"),
    (ALL + ["material_lock_all"], "stroke_flip;material_unlock_all;stroke_flip"))
row("D8-BLENDER-CENSUS-2482", "material_lock_unused", "Material Lock Unused", "locks every material slot that no stroke of the active object uses and leaves the others as they are, refused when none changes; it answers how many it locked",
    "the reference application's detection of used slots in linked data", ST, "material_lock_unused", "O",
    (ST, "material_lock_unused;material_lock_unused;material_unlock_all;material_set 3"),
    (OBJ, "material_lock_unused;material_lock_unused"),
    (ST + ["material_lock_all", "material_unlock_all", "material_lock_unused"], "material_lock_unused"))
row("D8-BLENDER-CENSUS-2479", "material_hide", "Material Hide", "hides material slot m (0 to 7) and deselects the strokes that use it, refused when it is hidden already; select all and invert skip hidden slots",
    "the reference application's hide for strokes on other layers and its viewport display", ALL, "material_hide 1", "O",
    (ALL, "material_hide 1;material_hide 1;material_hide 0;material_reveal;select_all select"))
row("D8-BLENDER-CENSUS-2483", "material_reveal", "Material Reveal", "shows every hidden material slot of the active object, refused when none is hidden; it answers how many",
    "the reference application's reveal of strokes and its selection after it", ST + ["material_hide 1", "material_hide 2"], "material_reveal", "O",
    (ST + ["material_hide 1", "material_hide 2"], "material_reveal;material_reveal"),
    (ALL + ["material_hide 0"], "material_reveal;select_all select"))
row("D8-BLENDER-CENSUS-2480", "material_isolate", "Material Isolate", "hides every material slot except m and shows it (deselecting the strokes of hidden slots); a second call while exactly that slot is visible shows all slots again",
    "the reference application's isolate in its viewport and list", ALL, "material_isolate 1", "O",
    (ALL, "material_isolate 1;material_isolate 1;material_isolate 0;material_isolate 7;material_isolate 8"),
    (ALL + ["material_hide %d" % k for k in range(8)], "material_isolate 1;material_isolate 1;material_isolate 0"))
row("D8-BLENDER-CENSUS-2484", "material_select", "Material Select", "adds to the selection every stroke of the current frame of the active layer that uses material slot m (0 to 7), refused when the slot is hidden or no stroke uses it; it answers how many it found",
    "the reference application's selection by material across frames and layers", ST, "material_select 0", "OYHF",
    (ST, "material_select 0;material_select 1;material_select 5;material_select 2;material_hide 2;material_select 2;material_select 8"))
row("D8-BLENDER-CENSUS-2553", "vertex_color_set", "Vertex Color Set", "sets the RGB colour (three whole numbers 0 to 255) of the selected strokes",
    "the reference application's colour space, alpha and per point colour", M0, "vertex_color_set 255 0 128", "OYHLFSM",
    (ALL, "vertex_color_set 0 0 0;vertex_color_set 255 255 255;vertex_color_set 256 0 0;vertex_color_set -1 0 0;vertex_color_set 1 2 3"))
row("D8-BLENDER-CENSUS-2551", "vertex_color_invert", "Vertex Color Invert", "replaces each colour channel c of the selected strokes by 255 minus c",
    "the reference application's colour space, alpha and per point colour", M0 + ["vertex_color_set 10 200 255"], "vertex_color_invert", "OYHLFSM",
    (M0 + ["vertex_color_set 10 200 255"], "vertex_color_invert;vertex_color_invert;vertex_color_set 0 0 0;vertex_color_invert"))
row("D8-BLENDER-CENSUS-2554", "vertex_group_assign", "Vertex Group Assign", "sets the weight (0 to 1000) of the selected strokes",
    "the reference application's named groups and per point weights", M0, "vertex_group_assign 250", "OYHLFSM",
    (ALL, "vertex_group_assign 250;vertex_group_assign 0;vertex_group_assign 1000;vertex_group_assign 1001;vertex_group_assign -1"))
row("D8-BLENDER-CENSUS-2556", "vertex_group_invert", "Vertex Group Invert", "replaces the weight w of the selected strokes by 1000 minus w",
    "the reference application's named groups, per point weights and subset options", M0 + ["vertex_group_assign 250"], "vertex_group_invert", "OYHLFSM",
    (M0 + ["vertex_group_assign 250"], "vertex_group_invert;vertex_group_invert;vertex_group_assign 0;vertex_group_invert;vertex_group_assign 1000;vertex_group_invert"))


# ------------------------------------------------------------------------------------------------------------------------------ second round of scripts
# aimed at limits, exact-division cases, negative rounding, the second of two masks, locks that differ between two layers, and every field of the frame comparison
FIVE = ST + ["stroke_new 3 5 5 5 6 6 6", "frame_duplicate active", "frame_goto 4", "material_select 3"]
STRK16 = "stroke_new 0 %s" % pts(16)
STRK17 = "stroke_new 0 %s" % pts(17)
LAYS = lambda n: OBJ + ["layer_add Q%d" % i for i in range(n)]
EXTRA2 = {
    "obj_add": [([], "obj_add A;obj_add B;obj_select 2;obj_select 1;obj_select 3;obj_select 5;obj_select 0;obj_select 4;obj_select 2;obj_select 1")],
    "blank_frame_add": [
        (FRM, "stroke_new 7 1 2 3;stroke_new 8 1 2 3;stroke_new -1 1 2 3;stroke_new 0 99999 -99999 99999;stroke_new 0 100000 0 0;stroke_new 0 0 -100000 0;stroke_new 0 0 0 100000;stroke_new 0;stroke_new 0 1;stroke_new 0 1 2;stroke_new 0 1 2 3 4;stroke_new 0 1 2 3 4 5 6 7"),
        (FRM, ";".join([STRK16] + ["stroke_new 1 1 1 1"] * 7 + ["stroke_new 1 1 1 1", STRK17])),
        (FRM + ["material_lock_all"], "stroke_new 0 1 2 3;stroke_new 7 1 2 3"),
        (LAY + ["hide"], "stroke_new 0 1 2 3"), (LAY + ["layer_lock_all lock"], "stroke_new 0 1 2 3"), (LAY, "stroke_new 0 1 2 3"), (OBJ, "stroke_new 0 1 2 3"), ([], "stroke_new 0 1 2 3")],
    "layer_remove": [(LAYS3, "layer_active 1;layer_remove 1;layer_remove 1;layer_remove 1"), (LAYS3, "layer_active 2;layer_remove 2;layer_remove 2;layer_remove 1")],
    "layer_isolate": [(LAYS3, "layer_active 2;hide;layer_isolate 1;layer_isolate 1;layer_isolate 3"),
                      (LAYS3, "layer_active 1;hide;layer_isolate 2;reveal;layer_active 3;hide;layer_isolate 2;layer_isolate 2"),
                      (LAYS3, "layer_active 3;hide;layer_active 2;hide;layer_isolate 1;layer_isolate 1;layer_isolate 2")],
    "layer_merge": [
        (ML + ["layer_lock_all lock", "layer_add L3"], "layer_merge 3"),
        (ML + ["layer_lock_all lock", "layer_active 1", "layer_add X"], "layer_merge 2;layer_merge 3"),
        (ML + ["stroke_new 3 1 1 1", "stroke_new 3 1 1 2", "stroke_new 3 1 1 3"], "layer_merge 2"),
        (LAY + sum([["frame_goto %d" % f, "blank_frame_add"] for f in (1, 2, 4, 5, 6, 7, 3)], []) + ["layer_add L2", "frame_goto 9", "blank_frame_add"], "layer_merge 2"),
        (LAY + sum([["frame_goto %d" % f, "blank_frame_add"] for f in (1, 2, 4, 5, 6, 7, 3)], []) + ["layer_add L2", "frame_goto 9", "blank_frame_add", "frame_goto 10", "blank_frame_add"], "layer_merge 2"),
        (LAY + ["frame_goto 3", "blank_frame_add", "frame_goto 7", "blank_frame_add", "layer_add L2", "frame_goto 1", "blank_frame_add", "frame_goto 5", "blank_frame_add", "frame_goto 9", "blank_frame_add", "frame_goto 3", "blank_frame_add"], "layer_merge 2"),
        (ML + ["layer_add L3", "blank_frame_add", "layer_add L4", "blank_frame_add"], "layer_merge 3;layer_merge 2;layer_merge 2;layer_merge 1"),
        (ML + ["layer_add L3", "blank_frame_add", "layer_active 1"], "layer_merge 3;layer_merge 2")],
    "layer_mask_remove": [(LAYS3 + ["layer_mask_add 1 2", "layer_mask_add 1 3"], "layer_mask_remove 1 3;layer_mask_remove 1 2;layer_mask_remove 1 3")],
    "frame_duplicate": [(ST + ["frame_goto 9998", "blank_frame_add"], "frame_duplicate active;frame_goto 9999;frame_duplicate active;frame_duplicate all")],
    "frame_clean_duplicate": [(FIVE + [m, "frame_goto 3"], "frame_clean_duplicate") for m in ("stroke_flip", "stroke_cyclical_set close", "material_set 4", "vertex_color_set 1 2 3", "vertex_group_assign 5", "delete", "mirror x origin", "snap_to_cursor")],
    "snap_to_grid": [(ST + ["stroke_new 3 99998 -99998 99999", "material_select 3"], "snap_to_grid 3;snap_to_grid 7"), (ST + ["stroke_new 3 99999 0 0", "material_select 3"], "snap_to_grid 7;snap_to_grid 3"),
                     (ST + ["stroke_new 3 -99998 0 0", "material_select 3"], "snap_to_grid 3;snap_to_grid 7"), (ST + ["stroke_new 3 0 -99999 0", "material_select 3"], "snap_to_grid 7"), (ST + ["stroke_new 3 0 0 99999", "material_select 3"], "snap_to_grid 7"),
                     (ST + ["stroke_new 3 0 0 0 -7 -8 -9", "material_select 3"], "snap_to_grid 2;snap_to_grid 6")],
    "mirror": [(ALL + ["cursor_set 3 -4 5"], "mirror x origin;mirror y origin;mirror z origin"),
               (ST + ["stroke_new 3 1 2 3", "material_select 3", "cursor_set 50000 50000 50000"], "mirror x cursor;mirror y cursor;mirror z cursor"),
               (ST + ["stroke_new 3 0 0 0", "material_select 3", "cursor_set 50000 -50000 50000"], "mirror x cursor;mirror y cursor;mirror z cursor"),
               (ST + ["stroke_new 3 -1 -1 -1", "material_select 3", "cursor_set -50000 -50000 -50000"], "mirror x cursor;mirror y cursor;mirror z cursor"),
               (ST + ["stroke_new 3 0 0 0", "material_select 3", "cursor_set -50000 0 0"], "mirror x cursor")],
    "duplicate_move": [(ST + ["stroke_new 3 0 99990 0", "material_select 3"], "duplicate_move 0 10 0;duplicate_move 0 9 0"), (ST + ["stroke_new 3 0 0 99990", "material_select 3"], "duplicate_move 0 0 10;duplicate_move 0 0 9"),
                       (ST + ["stroke_new 3 -99990 0 0", "material_select 3"], "duplicate_move -10 0 0;duplicate_move -9 0 0"), (ST + ["stroke_new 3 0 -99990 0", "material_select 3"], "duplicate_move 0 -10 0;duplicate_move 0 -9 0"),
                       (ST + ["stroke_new 3 0 0 -99990", "material_select 3"], "duplicate_move 0 0 -10;duplicate_move 0 0 -9")],
    "stroke_join": [(M0 + ["stroke_cyclical_set close"], "stroke_join")],
    "move_to_layer": [(ST + ["layer_add L2"] + sum([["frame_goto %d" % f, "blank_frame_add"] for f in range(10, 18)], []) + ["frame_goto 3", "layer_active 1", "select_all select"], "move_to_layer 2"),
                      (ST + ["layer_add L2"] + sum([["frame_goto %d" % f, "blank_frame_add"] for f in range(10, 17)], []) + ["frame_goto 3", "layer_active 1", "select_all select"], "move_to_layer 2"),
                      (ML + ["stroke_new 3 0 0 1", "stroke_new 3 0 0 2", "stroke_new 3 0 0 3", "layer_active 1", "select_all select"], "move_to_layer 2")],
    "stroke_subdivide": [(M2, "stroke_subdivide 4;undo;stroke_subdivide 1"), (M2 + ["stroke_cyclical_set close"], "stroke_subdivide 3;stroke_subdivide 4"),
                         (ST + ["stroke_new 3 0 0 0 10 0 0 10 10 0", "material_select 3", "stroke_cyclical_set close", "stroke_merge_by_distance 10"], "stroke_subdivide 1;stroke_smooth")],
    "stroke_smooth": [(ST + ["stroke_new 3 0 0 0 8 0 0 0 8 0", "material_select 3"], "stroke_smooth;stroke_cyclical_set close;stroke_smooth"),
                      (ST + ["stroke_new 3 0 0 0 10 0 0 10 10 0", "material_select 3", "stroke_cyclical_set close", "stroke_merge_by_distance 10"], "stroke_smooth")],
    "stroke_merge_by_distance": [(ST + ["stroke_new 3 0 0 0 0 0 5 0 0 9 -10 -10 -10 -13 -14 -10 -13 -14 -10", "material_select 3"], "stroke_merge_by_distance 4;stroke_merge_by_distance 5"),
                                 (ST + ["stroke_new 3 10 10 10 13 14 10 10 10 10 -3 -4 -5 -6 -8 -5", "material_select 3"], "stroke_merge_by_distance 4;stroke_merge_by_distance 5;stroke_merge_by_distance 0")],
    "stroke_arrange": [(M1 + ["material_lock_all"], "stroke_arrange top")],
    "material_lock_unused": [(OBJ, "material_lock_unused;material_lock_all;material_unlock_all")],
    "material_unlock_all": [(OBJ, "material_lock_unused;material_unlock_all;material_unlock_all")],
    "material_isolate": [(ALL, "material_hide 1;material_hide 2;material_hide 3;material_hide 4;material_hide 5;material_hide 6;material_isolate 0;material_isolate 0"),
                         (ALL, "material_hide 1;material_hide 2;material_hide 3;material_hide 4;material_hide 5;material_hide 6;material_isolate 7;material_isolate 7")],
    "mod_apply": [(ST + ["mod_add scale 100", "mod_add scale 100", "stroke_new 3 20000 -20000 19999"], "mod_apply 1;mod_apply 1")],
}

# third round: survivors of the first full gate run
FIVES = FRM + [S1, S2, S3, S4, "stroke_new 3 1 1 1"]
EXTRA2["frame_delete"] = [(ST + ["frame_goto 5", "blank_frame_add", "frame_goto 9", "blank_frame_add", "frame_goto 5"], "frame_delete;frame_goto 9;frame_delete;frame_goto 3;frame_delete")]
EXTRA2["snap_cursor_to_selected"] = EXTRA2.get("snap_cursor_to_selected", []) + [(ST + ["stroke_new 3 0 0 0 1 1 1", "material_select 3"], "snap_cursor_to_selected")]
EXTRA2["layer_merge"] += [(FIVES + ["layer_add L2", "blank_frame_add"] + ["stroke_new 3 2 2 2"] * 4, "layer_merge 2"),
                          (FRM + ["layer_add L2", "blank_frame_add", "stroke_new 3 2 2 2", "layer_active 1"] + ["stroke_new 3 2 2 2"] * 4, "layer_merge 2")]
EXTRA2["move_to_layer"] += [(FIVES + ["layer_add L2", "blank_frame_add"] + ["stroke_new 3 2 2 2"] * 4 + ["layer_active 1", "select_all select"], "move_to_layer 2"),
                            (FRM + ["stroke_new 3 1 1 %d" % i for i in range(8)] + ["layer_add L2", "layer_active 1", "select_all select"], "move_to_layer 2")]
EXTRA2["snap_to_grid"] += [(ST + ["stroke_new 3 99999 0 0", "material_select 3"], "snap_to_grid 2;snap_to_grid 1")]
EXTRA2["frame_clean_duplicate"] += [(FRM + ["stroke_new 5 1 2 3 4 5 6", "stroke_new 1 7 8 9", "frame_duplicate active", "frame_goto 4", "material_select 5", m, "frame_goto 3"], "frame_clean_duplicate")
                                    for m in ("stroke_flip", "stroke_cyclical_set close", "material_set 4", "vertex_color_set 1 2 3", "vertex_group_assign 5", "delete", "mirror x origin")]
EXTRA2["stroke_arrange"] += [(M0, "stroke_arrange down;stroke_arrange down"), (M0, "stroke_arrange up;stroke_arrange up;stroke_arrange up")]
EXTRA2["stroke_subdivide"] += [(ST + ["stroke_new 3 0 0 0 1 0 0 1 1 0", "material_select 3", "stroke_cyclical_set close", "stroke_merge_by_distance 1000"], "stroke_subdivide 1;stroke_smooth;stroke_cyclical_set open")]
EXTRA2["material_isolate"] += [(ALL, "material_isolate 1;material_reveal;material_isolate 1;material_isolate 1;material_reveal")]
EXTRA2["mod_apply"] += [(ST + ["stroke_new 3 99999 -99999 99999", "mod_add scale 100"], "mod_apply 1"), (ST + ["stroke_new 3 1 1 20000", "mod_add scale 1000"], "mod_apply 1"),
                        (ST + ["stroke_new 3 -10010 0 0", "mod_add scale 999", "mod_add scale 998"], "mod_apply 1;mod_apply 1")]

ESSENTIAL_INDEX = ("i", 1)


def sweep_cases(r):
    """one script for every value of every 1-based index argument, from 1 up to its upper limit, in the good state of the row"""
    spec = O.CMDS[r["cmd"]][0]
    words = r["ex"].split(" ")
    out = []
    if spec is None:
        return out
    for k, kind in enumerate(spec):
        if kind[0] == "i" and kind[1] == 1:
            for v in range(1, kind[2] + 1):
                w = list(words)
                w[k + 1] = str(v)
                line = " ".join(w)
                if line != r["ex"]:
                    out.append((r["gs"], line))
    return out


FLAGMSG = {"O": "no active object", "Y": "no active layer", "H": "layer is hidden", "L": "layer is locked", "F": "no frame here", "S": "nothing selected", "M": "material is locked"}
GUARD = {"O": ([], None), "Y": (OBJ, None), "H": (LAY + ["hide"], None), "L": (LAY + ["layer_lock_all lock"], None), "F": (LAY, None), "S": (ST, None),
         "M": (ALL + ["material_lock_all"], None)}

# ------------------------------------------------------------------------------------------------------------------------------ scripts
def step_dict(kind, data):
    return {"kind": kind, "data": data}


def cmd(line):
    return step_dict(0, line.encode("latin-1") if isinstance(line, str) else line)


def battery(ex, cmdname):
    """refused variants of the example call built from the argument kinds"""
    words = ex.split(" ")
    out = []
    spec = O.CMDS[cmdname][0]
    args = words[1:]
    out += [cmdname[:-1], cmdname.upper(), cmdname + "x", cmdname[:-1] + "_", "x" + cmdname, cmdname.replace("_", "-") if "_" in cmdname else cmdname + "_"]
    out += [" " + ex, ex + " ", "  ".join(words), cmdname + "  " + " ".join(args)]
    alt = lambda c: chr(ord(c) + 1) if c not in "z9" else chr(ord(c) - 1)
    out += [alt(cmdname[0]) + cmdname[1:], cmdname[:-1] + alt(cmdname[-1])]
    if args:
        out.append(cmdname)
        out.append(" ".join(words[:-1]))
    out.append(ex + " 1")
    for k, a in enumerate(args):
        def rep(v, k=k):
            w = list(words)
            w[k + 1] = v
            return " ".join(w)
        num = None
        try:
            num = int(a)
        except ValueError:
            pass
        if num is not None and str(num) == a:
            kindspec = spec[k] if spec is not None and k < len(spec) else None
            cand = [a + "x", "0" + a.lstrip("-") if num >= 0 else "-0" + a[1:], "-0", "+" + a.lstrip("-"), a + ".0", "0x" + a.lstrip("-"), "1e1", "1234567890", "-1234567890", "9" * 9 + "9", "-", "123456789", "-123456789", "+", "--1", "1-", "٣".encode("latin-1", "replace").decode("latin-1")]
            if kindspec is not None and kindspec[0] == "i":
                cand += [str(kindspec[1] - 1), str(kindspec[2] + 1)]
            elif cmdname == "mod_add":
                cand += ["100000", "-100000"] if words[1] == "offset" else ["0", "1001", "-1"]
            out += [rep(c) for c in cand]
        elif num is None and spec is not None and k < len(spec) and spec[k][0] == "n":
            out += [rep("a.b"), rep("0123456789abcdefg"), rep("a+b"), rep("a,b"), rep(a + "?"), rep("\u00e9".encode("latin-1").decode("latin-1"))]
        elif num is None:
            for n in range(1, len(a)):
                if a[:n] not in ("offset", "scale"):
                    out.append(rep(a[:n]))
            good = spec[k][1] if spec is not None and k < len(spec) and spec[k][0] == "e" else ["offset", "scale"] if cmdname == "mod_add" else []
            out += [rep(v) for v in (a.upper(), a + "x", alt(a[0]) + a[1:], a[:-1] + alt(a[-1]), a + "s", "_" + a) if v not in good]
    seen, res = set(), []
    for x in out:
        if x != ex and x not in seen:
            seen.add(x)
            res.append(x)
    return res


BYTEMSG = {0: "bad", 1: "empty", 2: "word", 3: "unknown"}


def byte_tables(cmdname):
    m = O.Model()
    suf, pre = [], []
    for b in range(256):
        for lst, line, want in ((suf, cmdname.encode() + bytes([b]), None), (pre, bytes([b]) + cmdname.encode(), None)):
            ok, msg = m.run(line)
            assert not ok
            if msg == "(line): bad character":
                code = 0
            elif msg == "(line): empty command":
                code = 1
            elif msg == cmdname + ": empty word":
                code = 2
            else:
                assert msg == line.decode("latin-1") + ": unknown command", (line, msg)
                code = 3
            lst.append(code)
    return suf, pre


def mutate_texts(t):
    """bad variants of a saved text (all must be refused by the oracle)"""
    lines = t.split("\n")
    out = []
    i = t.index(" pts=") if " pts=" in t else t.index(" hide=")
    out.append(("field", t[:i + 1] + t[i + 1:].replace("pts=", "pt=", 1) if " pts=" in t else t.replace(" hide=", " hid=", 1)))
    n = int(t.split("objects=")[1].split(" ")[0])
    out.append(("count", t.replace("objects=%d" % n, "objects=%d" % (n + 1), 1)))
    out.append(("garbage", "\n".join([lines[0], "zzz 1"] + lines[1:])))
    out.append(("range", "\n".join(["sketch 1 objects=%d active=%s cursor=100000,0,0" % (n, lines[0].split("active=")[1].split(" ")[0])] + lines[1:])))
    out.append(("newline", t[:-1]))
    out.append(("order", "\n".join([lines[0], lines[-2]] + lines[1:-2] + [""])))
    out.append(("combo", "\n".join([lines[0], "zzz 1", "object 9 name=q"] + lines[1:])))
    return out


# ------------------------------------------------------------------------------------------------------------------------------ build cases
texts = []
text_ix = {}


def tix(t):
    if t not in text_ix:
        text_ix[t] = len(texts)
        texts.append(t)
    return text_ix[t]


def run_script(script):
    """script: list of step dicts. Returns the list of recorded steps."""
    m = O.Model()
    rec = []
    for s in script:
        before = m.dump()
        pu, pr = len(m.undo), len(m.redo)
        if s["kind"] == 0:
            ok, msg = m.run(s["data"])
            name = s["data"].split(b" ")[0].decode("latin-1")
            recorded = ok and name not in ("undo", "redo", "frame_goto", "layer_active")
        else:
            ok, msg = m.load(s["data"].decode("latin-1"))
            recorded = False
        after = m.dump()
        rec.append(dict(data=s["data"], kind=s["kind"], ok=ok, msg=msg, dump=tix(after), prev=tix(before), undo=len(m.undo), redo=len(m.redo), pu=pu, pr=pr, rec=recorded))
        if recorded:
            assert len(m.undo) == pu + 1 and not m.redo
    return rec, m


def case(setup, calls):
    return [cmd(x) for x in setup] + [cmd(x) for x in calls]


def build_row(r):
    cn = r["cmd"]
    cases = []
    names = []
    # accepted and semantic-refusal scripts
    for setup, calls in r["extra"] + [(a_, S(b_)) for a_, b_ in EXTRA2.get(cn, [])]:
        cases.append(case(setup, calls))
        names.append("scripted")
    for setup, line in sweep_cases(r):
        cases.append(case(setup, [line]))
        names.append("sweep")
    # the example call in the good state, and its undo and redo
    cases.append(case(r["gs"], [r["ex"], "undo", "redo", "undo", "undo", "redo", "redo", "redo"]))
    names.append("example")
    # guard battery
    for f in r["flags"]:
        setup, _ = GUARD[f]
        cases.append(case(setup, [r["ex"]]))
        names.append("guard " + f)
    # argument battery (all refused) in the good state, then the example accepted
    cases.append(case(r["gs"], battery(r["ex"], cn) + [r["ex"]]))
    names.append("battery")
    # pending redo: two redo steps pending, an accepted call clears them
    cases.append(case(r["gs"], ["cursor_set 9 8 7", "cursor_set 6 5 4", "undo", "undo", r["ex"], "redo", "undo", "redo", "undo"]))
    names.append("pending")
    # load scripts
    base = cases[-1]
    pre, m = run_script(case(r["gs"], [r["ex"]]))
    final = m.dump()
    k = ord(r["id"][-1]) % 4
    kinds = mutate_texts(final)
    bad = [kinds[(k + j) % len(kinds)] for j in range(3)] + [kinds[6]]
    s1 = case(r["gs"], [r["ex"]]) + [step_dict(1, final.encode()), cmd("undo")]
    cases.append(s1)
    names.append("load")
    s2 = case(r["gs"], ["cursor_set 9 8 7", "cursor_set 6 5 4", "undo", "undo"]) + [step_dict(1, b[1].encode()) for b in bad] + [cmd("redo"), step_dict(1, final.encode()), cmd("redo"), cmd("undo")]
    cases.append(s2)
    names.append("load pending")
    return cases, names, bad


# ------------------------------------------------------------------------------------------------------------------------------ load corpus
import re

RICH = ["obj_add A", "obj_add B", "obj_select 1", "mod_add offset 1 -2 3", "mod_add scale 150", "layer_add L1", "layer_add L2", "layer_add L3", "layer_mask_add 3 1",
        "layer_mask_add 3 2", "frame_goto 3", "blank_frame_add", S1, S2, S3, S4, "material_select 0", "stroke_cyclical_set close", "vertex_color_set 10 200 255",
        "vertex_group_assign 333", "material_lock_unused", "material_hide 5", "layer_active 1", "frame_goto 0", "blank_frame_add", "frame_goto 9999", "blank_frame_add",
        "stroke_new 0 -99999 99999 0", "frame_goto 5", "hide", "layer_lock_all lock", "obj_select 2", "layer_add M", "obj_select 1", "cursor_set -99999 5 99999", "frame_goto 7"]
PT16 = " ".join("%d %d %d" % (7 * i - 50, 99999 - 13 * i, -i) for i in range(16))
FULL = (["obj_add A"] + ["mod_add %s" % ("offset %d %d %d" % (i, -i, 2 * i) if i % 2 else "scale %d" % (100 + i)) for i in range(6)] + ["layer_add N%d" % i for i in range(1, 9)] +
        ["layer_mask_add 8 %d" % i for i in range(1, 8)] + ["layer_active 1"] + sum([["frame_goto %d" % f, "blank_frame_add"] for f in range(1, 9)], []) +
        ["frame_goto 1"] + ["stroke_new %d %s" % (i, PT16) for i in range(8)] + ["obj_add B", "obj_add C", "obj_add D", "obj_select 1"])


def text_of(script):
    rr, m = run_script(case([], script))
    bad = [x for x in rr if not x["ok"]]
    assert not bad, bad[:2]
    return m.dump()


def line_offsets(t):
    out, o = [], 0
    for ln in t.split("\n")[:-1]:
        out.append((o, len(ln) + 1))
        o += len(ln) + 1
    return out


def load_edits(t, numeric, words):
    """list of (off, len, repl) edits of the text t"""
    ed = []
    lo = line_offsets(t)
    for i, (o, L) in enumerate(lo):
        line = t[o:o + L - 1]
        ed.append((o, L, ""))
        ed.append((o, 0, line + "\n"))
        ed.append((o, 0, "\n"))
        if i + 1 < len(lo):
            o2, L2 = lo[i + 1]
            ed.append((o, L + L2, t[o2:o2 + L2] + t[o:o + L]))
        ed.append((o + (L - 1) // 2, L - 1 - (L - 1) // 2, ""))
        ed.append((o, len(t) - o, ""))
        ed.append((o + L - 1, 0, " x"))
        ed.append((o, 0, " "))
        ed.append((o + L - 1, 0, " "))
        ed.append((o + L - 1, 0, "\r"))
        sp = line.find(" ")
        if sp >= 0:
            ed.append((o + sp, 1, "\t"))
            ed.append((o + sp, 1, "  "))
            ed.append((o + sp, 1, "\xa0"))
        ed.append((o + L - 1, 0, "\0"))
    ed.append((len(t) - 1, 1, ""))
    ed.append((len(t), 0, "\n"))
    ed.append((0, len(t), ""))
    ed.append((0, len(t), "\n"))
    if numeric:
        for mt in re.finditer(r"-?[0-9]+", t):
            v = mt.group(0)
            n = int(v)
            for rep in ("-0", "00", "0" + v.lstrip("-"), "+" + v.lstrip("-"), v + ".0", "", "-", "1234567890", "123456789", "-123456789", str(n + 1), str(n - 1), "x", "99999", "100000", "-99999", "-100000", "255", "256", "1000", "1001", "9999", "10000", "8", "9", "2", "-1", "0", "1", "3", "7"):
                if rep != v:
                    ed.append((mt.start(), len(v), rep))
    if words:
        for mt in re.finditer(r"[A-Za-z_][A-Za-z_.]*", t):
            w = mt.group(0)
            fl = chr(ord(w[0]) + 1) if w[0] not in "zZ_" else "a"
            for rep in (w[:-1], w.upper(), w + "x", "", fl + w[1:], w + ".", w.replace(".", "_")):
                if rep != w:
                    ed.append((mt.start(), len(w), rep))
    seen, res = set(), []
    for e in ed:
        if e not in seen:
            seen.add(e)
            res.append(e)
    return res


def explicit_edits(t):
    """edits aimed at the limits and name rules of the loader: names of 48 and 49 characters, repeated names, one entry past every limit, a 17th point"""
    ed = []
    lo = line_offsets(t)
    lines = [(o, t[o:o + L - 1]) for o, L in lo]
    names = {"object": [], "modifier": [], "layer": [], "mask": []}
    spots = []   # (kind, start, length of the name text)
    for o, ln in lines:
        w = ln.split(" ")
        if w[0] == "object":
            st = o + ln.index("name=") + 5
            spots.append(("object", st, len(w[2]) - 5))
        elif w[0] == "modifier":
            st = o + len(w[0]) + 1 + len(w[1]) + 1
            spots.append(("modifier", st, len(w[2])))
        elif w[0] == "layer":
            st = o + ln.index("name=") + 5
            spots.append(("layer", st, len(w[2]) - 5))
            mk = ln[ln.index("masks=") + 6:]
            if mk != "-":
                base = o + ln.index("masks=") + 6
                pos = 0
                for part in mk.split(","):
                    spots.append(("mask", base + pos, len(part)))
                    pos += len(part) + 1
    for o, ln in lines:
        if ln.startswith("object "):
            for key in ("hide=", "lock="):
                at = o + ln.index(key) + 5
                for rep in ("00000002", "0000000x", "0000000", "000000000", "11111111", "2" * 8):
                    ed.append((at, 8, rep))
    for kind, st, ln in spots:
        names[kind].append(t[st:st + ln])
        for rep in ("a" * 48, "a" * 49, "Z" * 48, "AZaz09_-.", "a b"[:1] + "+", "z" * 47):
            ed.append((st, ln, rep))
        for other in names[kind][:-1][:3] + names[kind][:1]:
            ed.append((st, ln, other))
    for kind in ("object", "modifier", "layer"):
        allnames = names[kind]
        for kind2, st, ln in spots:
            if kind2 == kind:
                for other in allnames[:4]:
                    ed.append((st, ln, other))
    for o, ln in lines:
        w = ln.split(" ")
        end = o + len(ln)
        if w[0] in ("object", "modifier", "layer", "frame", "stroke", "now", "sketch"):
            ed.append((end - len(w[-1]) - 1, len(w[-1]) + 1, ""))
            ed.append((end, 0, " x"))
            if len(w) > 2:
                ed.append((o + len(w[0]) + 1, len(w[1]) + 1, ""))
        if w[0] == "stroke":
            ed.append((o + ln.index(" cyc="), 0, ";1,1,1"))
            ed.append((o + ln.index(" cyc="), 0, ";1,1"))
            ed.append((o + ln.index(" cyc="), 0, ";1,1,1,1"))
            ed.append((o + ln.index("pts=") + 4, 0, "1,1,1;"))
    def after(prefix_word, index, text):
        last = None
        for o, ln in lines:
            if ln.startswith(prefix_word):
                last = (o, ln)
        if last is not None:
            ed.append((last[0] + len(last[1]) + 1, 0, text))
    after("object ", 0, "object 99 name=E layer=0 hide=00000000 lock=00000000\n")
    after("object ", 0, "object 5 name=E layer=0 hide=00000000 lock=00000000\n")
    after("modifier ", 0, "modifier 7 zz scale 5\n")
    after("modifier ", 0, "modifier 3 zz scale 5\n")
    after("layer ", 0, "layer 9 name=ZZ hide=0 lock=0 masks=-\n")
    after("layer ", 0, "layer 4 name=ZZ hide=0 lock=0 masks=-\n")
    after("frame ", 0, "frame 9\n")
    after("frame ", 0, "frame 10000\n")
    after("stroke ", 0, "stroke 0 pts=1,1,1 cyc=0 col=0,0,0 wgt=0 sel=0\n")
    for o, ln in lines:
        if ln.startswith("layer "):
            mk = ln[ln.index("masks=") + 6:]
            ed.append((o + ln.index("masks=") + 6, len(mk), ",".join("m%d" % i for i in range(8))))
            ed.append((o + ln.index("masks=") + 6, len(mk), ",".join("m%d" % i for i in range(7))))
            ed.append((o + ln.index("masks=") + 6, len(mk), "a,a"))
            ed.append((o + ln.index("masks=") + 6, len(mk), "a,"))
            ed.append((o + ln.index("masks=") + 6, len(mk), ",a"))
            ed.append((o + ln.index("masks=") + 6, len(mk), "-,a"))
            ed.append((o + ln.index("masks=") + 6, len(mk), "a" * 48))
            ed.append((o + ln.index("masks=") + 6, len(mk), "a" * 49))
    return ed


def build_load_corpus():
    bases = [text_of(RICH), text_of(FULL)]
    edits = []
    for bi, t in enumerate(bases):
        for off, ln, rep in load_edits(t, bi == 0, bi == 0) + explicit_edits(t):
            new = t[:off] + rep + t[off + ln:]
            ok, msg, st, fr = O.load_text(new)
            d = -1
            if ok:
                m = O.Model()
                m.load(new)
                d = tix(m.dump())
            edits.append((bi, off, ln, rep, ok, msg, d))
    uniq_e, seen = [], set()
    for e in edits:
        k = (e[0], e[1], e[2], e[3])
        if k not in seen:
            seen.add(k)
            uniq_e.append(e)
    edits = uniq_e
    open(os.path.join(HERE, "censusonehundredseven_load_edits.txt"), "w").write("%d\n" % len(edits))
    return bases, edits


def camel(c):
    return "".join(p.capitalize() for p in c.split("_"))


def cstr(b):
    out = []
    for ch in b:
        if ch == 0x22:
            out.append('\\"')
        elif ch == 0x5c:
            out.append("\\\\")
        elif ch == 0x0a:
            out.append("\\n")
        elif 0x20 <= ch <= 0x7e and ch != 0x3f:
            out.append(chr(ch))
        else:
            out.append("\\%03o" % ch)
    return '"' + "".join(out) + '"'


def main():
    out_rows = []
    blob = []   # (row id, cases)
    bytes_tab = []
    counts = {}
    for n, r in enumerate(ROWS):
        cases, names, bad = build_row(r)
        recs = []
        msgs = set()
        acc = 0
        for c in cases:
            rr, _ = run_script(c)
            recs.append(rr)
            for s in rr:
                if s["kind"] == 0 and s["data"].split(b" ")[0].decode("latin-1") == r["cmd"]:
                    msgs.add(s["msg"] if not s["ok"] else "ok")
                    acc += 1 if s["ok"] else 0
        # sanity: the example is accepted in its good state and guard cases give the guard messages
        rr, _ = run_script(case(r["gs"], [r["ex"]]))
        assert rr[-1]["ok"], (r["id"], rr[-1]["msg"])
        for f in r["flags"]:
            setup, _ = GUARD[f]
            rr, _ = run_script(case(setup, [r["ex"]]))
            assert not rr[-1]["ok"] and FLAGMSG[f] in rr[-1]["msg"], (r["id"], f, rr[-1]["msg"])
        # battery lines all refused
        bat = battery(r["ex"], r["cmd"])
        m = O.Model()
        for x in r["gs"]:
            m.run(x.encode())
        for x in bat:
            ok, msg = m.run(x.encode("latin-1"))
            assert not ok, (r["id"], x, msg)
        refused = set(s["msg"].split(": ", 1)[1] if ": " in s["msg"] else s["msg"] for c in recs for s in c if s["kind"] == 0 and not s["ok"])
        nsteps = sum(len(c) for c in recs)
        counts[r["id"]] = (len(cases), nsteps, acc, len(msgs))
        blob.append((r, recs))
        suf, pre = byte_tables(r["cmd"])
        bytes_tab.append((r["id"], r["cmd"], suf, pre))
        tname = "FamCensusOneHundredSevenBlender" + camel(r["cmd"])
        split_id = "D8-BLENDER-SPLITB-%04d" % (1820 + n)
        stmt = ("Dino 8 keeps the %s operator of its line-layer drawing document as the command %s: it %s; it takes only the declared arguments and refuses every other call "
                "that has a well-formed command name (no padding, no empty word) with a message that starts with the command name, leaving the document and the undo list as they were; "
                "the saved text of the document loads back to the same text." % (r["title"], r["cmd"], r["op"]))
        if r["cmd"] in ("layer_active",):
            stmt = stmt.replace("; it takes only", "; it takes only", 1)
        if r["id"] in WITHDRAWN:
            continue
        out_rows.append({
            "id": r["id"], "test": "extra::" + tname, "program": "blender",
            "op": "the model command %s: %s" % (r["cmd"], r["op"]),
            "statement": stmt, "split_id": split_id, "rest": r["rest"],
            "corpus": "fam_censusonehundredseven_tests.cpp: %d scripted calls of the model command %s and its setup in %d scripts (accepted, refused, guarded, near-miss arguments, undone, redone, saved and loaded) and a byte loop, replayed against the independent model's texts" % (nsteps, r["cmd"], len(cases)),
            "tolerance": {"class": "EXACT", "threshold": "document texts, refusal messages and depths compared exactly"},
            "clauses": [
                {"id": "c1", "text": "every scripted call of the command and its setup that the declared grammar accepts succeeds, leaves the document exactly as the independent model's text says (objects, modifiers, layers, frames, strokes with points, flags, material, colour and weight, cursor, current frame) and answers the model's message with its closed-form number"},
                {"id": "c2", "text": "every scripted call that is refused (guards, argument near misses, padding, bad bytes, unknown names, limits) is refused with exactly the model's message and the document text and both depths stay as they were"},
                {"id": "c3", "text": "after every call the undo and redo depths equal the model's; for a call that is an undo step one undo restores the text from before it and one redo the text from after it, with an edit made while redo steps are pending clearing them; a call that is not an undo step leaves both depths as they were"},
                {"id": "c4", "text": "loading the saved text of the document gives the same text and empty undo and redo lists, also from a state with redo steps pending, and a text with a bad line (field, count, stray line, range, missing newline, order) is refused with the model's line message leaving document and lists as they were"},
                {"id": "c5", "text": "with each of the 256 byte values put after or before the command name the model's refusal is given (bad character, empty word or empty command, unknown command)"},
            ],
            "notes": "P2 census107 2027-01-01: test extra::%s in dino8-kernel/tests/extra/fam_censusonehundredseven_tests.cpp, tables from tools/xo/family_harness/gen_censusonehundredseven.py (oracle: censusonehundredseven_oracle.py, a Python model of the drawing document with a copied-state undo journal, floor division and closed-form transforms); clauses c1 to c5 asserted; narrowed to the model command %s, remainder in open row %s" % (tname, r["cmd"], split_id)})
    lbases, ledits = build_load_corpus()
    # ---- data header
    hd = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredseven.py - do not edit; regenerate with the script.",
          "// Case tables of the census107 family. Every expected text, message and depth comes from tools/xo/family_harness/censusonehundredseven_oracle.py.",
          "#pragma once", "", "#include <vector>", "", '#include "../fam_censusonehundredseven_types.h"', "", "namespace fam_censusonehundredseven {", "",
          "inline const std::vector<const char*> k_texts = {"]
    for t in texts:
        hd.append("    " + cstr(t.encode("latin-1")) + ",")
    hd += ["};", "", "inline const std::vector<DocRow> k_doc_rows = {"]
    for r, recs in blob:
        hd.append('    {"%s", {' % r["id"])
        for c in recs:
            hd.append("        {")
            for s in c:
                d = s["data"]
                hd.append("            {%s, %d, %d, %s, %s, %d, %d, %d, %d, %d, %d, %s}," % (cstr(d), len(d), s["kind"], "true" if s["ok"] else "false", cstr(s["msg"].encode()), s["dump"], s["prev"],
                                                                                           s["undo"], s["redo"], s["pu"], s["pr"], "true" if s["rec"] else "false"))
            hd.append("        },")
        hd.append("    }},")
    hd += ["};", "", "inline const std::vector<int> k_load_bases = {%s};" % ",".join(str(tix(b)) for b in lbases), "", "inline const std::vector<LoadEdit> k_load_edits = {"]
    for bi, off, ln, rep, ok, msg, d in ledits:
        hd.append("    {%d, %d, %d, %s, %d, %s, %s, %d}," % (bi, off, ln, cstr(rep.encode("latin-1")), len(rep), "true" if ok else "false", cstr(msg.encode()), d))
    hd += ["};", "", "inline const std::vector<ByteRow> k_byte_rows = {"]
    for rid, c, suf, pre in bytes_tab:
        hd.append('    {"%s", "%s", {%s}, {%s}},' % (rid, c, ",".join(map(str, suf)), ",".join(map(str, pre))))
    hd += ["};", "", "}  // namespace fam_censusonehundredseven", ""]
    open(os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censusonehundredseven_data.h"), "w", newline="\n").write("\n".join(hd))
    # ---- tests file
    tc = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredseven.py - do not edit; regenerate with the script.",
          "// The standard library index checks are switched on for this file, so an out-of-range index in the code under test aborts the test.",
          "#ifndef _GLIBCXX_ASSERTIONS", "#define _GLIBCXX_ASSERTIONS 1", "#endif",
          "// One registered test per Register row; each replays only its own row's scripted calls from data/fam_censusonehundredseven_data.h through fam_censusonehundredseven_support.h.",
          '#include "data/fam_censusonehundredseven_data.h"', '#include "fam_censusonehundredseven_support.h"', '#include "test_registry.h"', ""]
    for r in ROWS:
        tname = "FamCensusOneHundredSevenBlender" + camel(r["cmd"])
        tc.append("D8_EXTRA_TEST(%s) {" % tname)
        for c in (1, 2, 3, 4):
            tc.append("  // clause: %s c%d" % (r["id"], c))
            tc.append('  fam_censusonehundredseven::CheckDoc("%s", %d);' % (r["id"], c))
        tc.append("  // clause: %s c5" % r["id"])
        tc.append('  fam_censusonehundredseven::CheckBytes("%s");' % r["id"])
        tc.append("}")
        tc.append("")
    open(os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censusonehundredseven_tests.cpp"), "w", newline="\n").write("\n".join(tc))
    tc.append("D8_EXTRA_TEST(FamCensusOneHundredSevenLoadCorpus) {")
    for r in ROWS:
        tc.append("  // clause: %s c4" % r["id"])
    tc.append("  fam_censusonehundredseven::CheckLoadCorpus();")
    tc.append("}")
    tc.append("")
    open(os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censusonehundredseven_tests.cpp"), "w", newline="\n").write("\n".join(tc))
    json.dump(out_rows, open(os.path.join(HERE, "censusonehundredseven_rows.json"), "w"), indent=1)
    tot = sum(v[1] for v in counts.values())
    print("rows %d, steps %d, texts %d" % (len(ROWS), tot, len(texts)))
    for k, v in counts.items():
        print(k, v)


if __name__ == "__main__":
    main()
