#!/usr/bin/env python3
"""Generator of the census152 family: AutoCAD and Revit command rows with a document-state effect on a small own draft session (drawn elements, groups, saved
selections, element types, a schedule table, temporary hide state, clipboard and zoom history), with undo and redo.

Writes dino8-kernel/tests/extra/data/fam_censusonehundredfiftytwo_data.h, fam_censusonehundredfiftytwo_tests.cpp and tools/xo/family_harness/censusonehundredfiftytwo_rows.json.
The expected texts come only from censusonehundredfiftytwo_oracle.py (an independent model written from the command table below).

Command table (own words, written for this family). A command is one line of words separated by single blanks (an empty word is refused; command names are lower case).
Whole numbers are an optional '-' and 1 to 9 digits; coordinates and radii have an absolute value of at most 99999. A refused command answers "<command>: <reason>" and
changes nothing and records nothing. Elements are numbered 1, 2, ... in the order made (a number is never reused, also not after undo).
  line x1 y1 x2 y2            end points differ; answers the squared length dx*dx + dy*dy
  rect x1 y1 x2 y2            opposite corners differ in both coordinates; answers area |dx||dy| and perimeter 2(|dx|+|dy|)
  circle x y r                r > 0; answers the area in units of pi (r*r)
  ellipse x y a b             semi-axes a, b > 0; answers the area in units of pi (a*b) and the longer semi-axis
  model_group n n ... / detail_group n n ...   2 or more distinct existing elements that belong to no group; makes group g (next number) of that kind
  ungroup g                   releases the members of group g and removes it
  select n n ... / select none / select_prev   selection (not an undo step); select_prev swaps in the selection held before the latest change of selection
  hide                        hides the selected elements (none may be hidden already)
  temp_hide / temp_isolate    temporary state (not an undo step): the selection is hidden for now / everything else is hidden for now
  temp_reset / temp_apply     clears the temporary state / makes it permanent (the elements it hides get the hidden mark; an undo step)
  savesel name / loadsel name stores the selection under a name (an undo step; at most 8 names) / selects the stored elements that still exist
  cut / paste dx dy           moves the selection (no element of a group) to the clipboard / makes copies of the clipboard moved by (dx, dy), selects them
  type_dup old new / type_rename old new   types start as Default; names 1 to 32 of letters, digits, _ and -, unique ignoring letter case, at most 10 types
  sched_row / sched_col name / sched_del_col i / sched_hide i / sched_unhide / sched_set r c text / sched_clear r c   the schedule table (columns start as Mark, Count)
  zoom_fit / zoom_out / zoom_prev / zoom_next   zoom = min(1000/width, 600/height) of the visible extent / half the zoom (not below 1/1024) / back / forward in the history
  undo / u / redo             undo steps are whole-document copies; selections, temporary state, clipboard and zoom are not part of an undo step
"""
import copy
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import censusonehundredfiftytwo_oracle as O  # noqa: E402

ROOT = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
E4 = ["line 0 0 3 4", "rect 0 0 10 20", "circle 5 5 3", "ellipse 1 1 4 2"]
BADNUM = ["x", "1.5", "+1", "-", "1234567890", "-1234567890", "0x10", "1e2", "--1"]
WRAP = ["18446744073709551617", "18446744073709551616", "18446744073709551620", "9223372036854775809", "36893488147419103233"]
PADS = ["\t%s", "%s\t", "\r%s", "%s\r", "\f%s", "\x00%s", "%s\x00", "\xa0%s", "%s\xa0", "\x1f%s", "%s\x1f", "\x0b%s", "\x7f%s"]
UNDO_CLAUSE = ("after every call the undo and redo depths equal the model's, and for a call that is an undo step the text after one undo is the text from before the call and "
               "after one redo the text from after it; a call that is not an undo step leaves both depths as they were")
C1 = ("every scripted call that the declared grammar accepts succeeds, answers the model's message with its closed-form number, and leaves the session exactly as the independent "
      "model's text says (elements with kind, numbers, hidden mark and group, groups, saved selections, types, schedule columns and cells, selection, previous selection, temporary "
      "state, visible count, clipboard size and zoom)")
C2 = "every other scripted call is refused with exactly the model's message (it starts with the command name), and the session text and the two depths stay as they were"
CLAUSES = [{"id": "c1", "text": C1}, {"id": "c2", "text": C2}, {"id": "c3", "text": UNDO_CLAUSE}]


def S(*lines):
    out = []
    for x in lines:
        out += x if isinstance(x, list) else [x]
    return out


def ur(setup, a, b, c, d):
    """a Set (d) made while the cursor of the journal is inside it with two undone steps pending, then redo is refused, then the history walks back and forth"""
    return S(setup, a, b, c, "undo", "undo", d, "redo", "undo", "undo", "redo", "redo", "redo")


def junk(setup, cmd, args, numeric=None):
    """malformed calls around one good call: arity, bad numbers at every numeric position, wrap-around digit strings, padding characters, empty words"""
    numeric = list(range(len(args))) if numeric is None else numeric
    out = [S(setup, cmd), S(setup, " ".join([cmd] + args + ["1"])), S(setup, cmd + " " + " ".join(args[:-1]) if len(args) > 1 else cmd)]
    for i in numeric:
        for b in BADNUM[:6] + WRAP + ["-999999999"]:
            a = list(args)
            a[i] = b
            out.append(S(setup, " ".join([cmd] + a)))
        a = list(args)
        a[i] = "999999999"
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


def junkname(setup, cmd, args, at):
    """bad words in the name argument at position 'at' (ignored by numeric checks): padding, characters outside the set, 33 characters, 32 characters"""
    out = []
    for bad in ["a b", "", "a.b", "a/b", "é", "x" * 33, "a\tb", "a\x00b", "a\x1fb", "a\xa0", "\tname", "name\r", "a\fb", "a+b", "a:b", "a=b"]:
        a = list(args)
        a[at] = bad
        out.append(S(setup, " ".join([cmd] + a)))
    a = list(args)
    a[at] = "y" * 32
    out.append(S(setup, " ".join([cmd] + a)))
    return out


def coords(cmd, n, pre=()):
    """the boundary cases of n coordinates: each at 99999 and -99999 (accepted) and 100000 and -100000 (refused), others small and distinct"""
    base = [1, 2, 3, 4, 5, 6][:n]
    out = []
    for i in range(n):
        for v, _ in ((99999, 1), (-99999, 1), (100000, 0), (-100000, 0)):
            a = list(base)
            a[i] = v
            out.append(S(list(pre), "%s %s" % (cmd, " ".join(str(x) for x in a))))
    return out


ROWS = []


def row(rid, test, cmd, name, effect, rest, cases, prog="revit"):
    ROWS.append({"id": rid, "test": test, "cmd": cmd, "name": name, "effect": effect, "rest": rest, "cases": cases, "prog": prog})


LOCK = "select 1 2"
G12 = ["model_group 1 2"]

# ------------------------------------------------------------------------------------------------------------------------------ drawing
row("D8-REVIT-CENSUS-0935", "RevitLine", "line", "Line (Modify tab)", "makes a straight line element from two end points of whole-number coordinates (at most 99999 in absolute value) that differ, refused for coinciding end points or a coordinate out of range, and answers the squared length dx*dx + dy*dy, in one undo step",
    "the sketch mode, snapping, constraints and the reference application's line styles",
    [S("line %d %d %d %d" % c) for c in [(0, 0, 3, 4), (0, 0, 0, 5), (0, 0, 5, 0), (3, 4, 0, 0), (-3, -4, 3, 4), (-99999, -99999, 99999, 99999), (99999, 99999, -99999, -99999), (1, 1, 1, 2), (1, 1, 2, 1), (0, 0, 1, 1), (-5, 7, -5, -7)]] +
    [S("line 1 1 1 1"), S("line 0 0 0 0"), S("line -7 3 -7 3")] + coords("line", 4) + [S(E4, "line 7 7 8 8"), S("line 0 0 3 4", "line 0 0 6 8")] + junk("line 0 0 1 1", "line", ["1", "2", "3", "4"]) +
    [ur("line 0 0 1 1", "line 1 1 2 2", "line 2 2 3 3", "line 3 3 4 4", "line 4 4 5 5"), ur(E4, "line 0 0 9 9", "line 9 9 0 0", "line 8 8 0 0", "line 5 5 6 6"), S("line 0 0 3 4", "undo", "redo"), S("line 0 0 0 0", "undo")])

row("D8-REVIT-CENSUS-0924", "RevitRectangle", "rect", "Rectangle (Modify tab)", "makes a rectangle element from two opposite corners of whole-number coordinates that differ in both coordinates (at most 99999 in absolute value), refused otherwise, and answers the area |dx||dy| and the perimeter 2(|dx|+|dy|), in one undo step",
    "sketch mode, the inscribed and rounded variants, constraints and the reference application's lock handles",
    [S("rect %d %d %d %d" % c) for c in [(0, 0, 10, 20), (10, 20, 0, 0), (0, 20, 10, 0), (-5, -5, 5, 5), (1, 1, 2, 2), (-99999, -99999, 99999, 99999), (99999, -99999, -99999, 99999), (3, 4, 3, 9), (3, 4, 9, 4), (3, 4, 3, 4)]] +
    [S("rect 0 0 0 5"), S("rect 0 0 5 0")] + coords("rect", 4) + [S(E4, "rect 1 1 2 3"), S("rect 0 0 10 20", "rect 5 5 6 6")] + junk("rect 0 0 1 1", "rect", ["1", "2", "3", "5"]) +
    [ur("rect 0 0 1 1", "rect 1 1 2 2", "rect 2 2 3 3", "rect 3 3 4 4", "rect 4 4 5 6"), ur(E4, "rect 0 0 9 9", "rect 9 9 0 0", "rect 8 8 0 0", "rect 5 5 6 7"), S("rect 0 0 3 4", "undo", "redo"), S("rect 1 1 1 5", "undo")])

row("D8-REVIT-CENSUS-0927", "RevitCircle", "circle", "Circle (Modify tab)", "makes a circle element from a centre and a positive radius of whole numbers (at most 99999 in absolute value), refused otherwise, and answers the area in units of pi (the radius squared), in one undo step",
    "sketch mode, snapping, the reference application's tangent and three-point variants and the numeric value of the area",
    [S("circle %d %d %d" % c) for c in [(0, 0, 1), (0, 0, 5), (-4, 6, 99999), (99999, 99999, 7), (-99999, -99999, 7), (1, 2, 3), (0, 0, 316)]] +
    [S("circle 0 0 0"), S("circle 0 0 -1"), S("circle 0 0 -99999"), S("circle 0 0 100000")] + coords("circle", 3) + [S(E4, "circle 9 9 9"), S("circle 0 0 1", "circle 0 0 1")] + junk("circle 0 0 1", "circle", ["1", "2", "3"]) +
    [ur("circle 0 0 1", "circle 1 1 1", "circle 2 2 2", "circle 3 3 3", "circle 4 4 4"), ur(E4, "circle 0 0 9", "circle 9 9 1", "circle 8 8 2", "circle 5 5 6"), S("circle 0 0 3", "undo", "redo"), S("circle 0 0 0", "undo")])

row("D8-REVIT-CENSUS-0933", "RevitEllipse", "ellipse", "Ellipse (Modify tab)", "makes an ellipse element from a centre and two positive whole semi-axes (at most 99999 in absolute value), refused otherwise, and answers the area in units of pi (the product of the semi-axes) and the longer semi-axis, in one undo step",
    "sketch mode, rotation of the axes, snapping and the numeric value of the area",
    [S("ellipse %d %d %d %d" % c) for c in [(0, 0, 4, 2), (0, 0, 2, 4), (0, 0, 3, 3), (-5, 5, 99999, 1), (5, -5, 1, 99999), (99999, 99999, 5, 7), (1, 1, 1, 1), (-99999, -99999, 99999, 99999)]] +
    [S("ellipse 0 0 0 5"), S("ellipse 0 0 5 0"), S("ellipse 0 0 -1 5"), S("ellipse 0 0 5 -1"), S("ellipse 0 0 100000 5"), S("ellipse 0 0 5 100000")] + coords("ellipse", 4) +
    [S(E4, "ellipse 9 9 2 3"), S("ellipse 0 0 2 3", "ellipse 0 0 3 2")] + junk("ellipse 0 0 1 1", "ellipse", ["1", "2", "3", "4"]) +
    [ur("ellipse 0 0 1 1", "ellipse 1 1 1 2", "ellipse 2 2 3 2", "ellipse 3 3 3 3", "ellipse 4 4 4 5"), ur(E4, "ellipse 0 0 9 1", "ellipse 9 9 1 9", "ellipse 8 8 2 2", "ellipse 5 5 6 7"), S("ellipse 0 0 3 4", "undo", "redo"), S("ellipse 0 0 0 4", "undo")])

# ------------------------------------------------------------------------------------------------------------------------------ groups
GROUP_BAD = [S(E4, "%s %s" % ("GROUPCMD", a)) for a in ("1", "", "1 1", "1 2 1", "1 9", "9 1", "0 1", "1 0", "-1 2", "1 -2", "1 2 5", "1 2 3 4 5", "2147483649 1", "1 2147483649")]


def group_cases(cmd, other):
    cases = [S(E4, cmd + " 1 2"), S(E4, cmd + " 2 1"), S(E4, cmd + " 1 2 3 4"), S(E4, cmd + " 4 2 3"), S(E4, cmd + " 3 4", cmd + " 1 2"), S(E4, cmd + " 1 2", cmd + " 3 4", cmd + " 1 3"),
             S(E4, cmd + " 1 2", other + " 2 3"), S(E4, cmd + " 1 2", other + " 3 4", "ungroup 1", cmd + " 1 2"), S(E4, cmd + " 1 2", "undo", cmd + " 3 4"), S(E4, cmd + " 1 2", cmd + " 3 4", "undo", "undo", "redo"),
             S(E4, cmd + " 1 2", "select 1", "hide"), S(E4, cmd + " 1 2", "select 1 2 3", "cut"), S(E4, "select 1", "cut", cmd + " 2 3"), S(E4, "select 1", "cut", cmd + " 1 2"), S(E4, "select 1", "cut", "undo", cmd + " 1 2")]
    for g in GROUP_BAD:
        cases.append([l.replace("GROUPCMD", cmd) for l in g])
    return cases + junk(E4, cmd, ["1", "2"])


row("D8-REVIT-CENSUS-0014", "RevitModelGroup", "model_group", "Model Group", "makes a model group (the next group number) of two or more listed elements that exist, are listed once and belong to no group, marks each member with the group, and answers the group number and the member count, in one undo step; it refuses a single element, a missing element, a repeated element and an element that already belongs to a group",
    "the reusable group type, placing copies of a group, group editing and the reference application's attached detail groups",
    group_cases("model_group", "detail_group") + [ur(E4, "model_group 1 2", "detail_group 3 4", "ungroup 1", "ungroup 2")])

row("D8-REVIT-CENSUS-0395", "RevitDetailGroup", "detail_group", "Detail Group", "makes a detail group (the next group number) of two or more listed elements that exist, are listed once and belong to no group, marks each member with the group, and answers the group number and the member count, in one undo step; it refuses a single element, a missing element, a repeated element and an element that already belongs to a group",
    "the reusable group type, view-specific placement of detail groups, attaching them to model groups and the reference application's group editing",
    group_cases("detail_group", "model_group") + [ur(E4, "detail_group 1 2", "model_group 3 4", "ungroup 2", "ungroup 1")])

row("D8-REVIT-CENSUS-0032", "RevitUngroup", "ungroup", "Ungroup", "releases the members of group g (each member loses its group mark) and removes the group (the number is not reused), answers the group number and the member count, in one undo step; it refuses a group that does not exist",
    "converting a group into separate model elements with their own type copies, nested groups and the reference application's warnings",
    [S(E4, G12, "ungroup 1"), S(E4, G12, "model_group 3 4", "ungroup 2"), S(E4, G12, "model_group 3 4", "ungroup 1", "model_group 1 3"), S(E4, "model_group 1 2 3 4", "ungroup 1"), S(E4, G12, "ungroup 1", "ungroup 1"),
     S(E4, G12, "ungroup 2"), S(E4, G12, "ungroup 0"), S(E4, G12, "ungroup -1"), S(E4, "ungroup 1"), S(E4, G12, "ungroup 1", "undo"), S(E4, G12, "ungroup 1", "undo", "ungroup 1"), S(E4, G12, "ungroup 1", "undo", "redo"),
     S(E4, G12, "ungroup 1", "detail_group 2 3", "ungroup 2", "ungroup 1"), S(E4, G12, "select 1", "cut", "ungroup 1", "select 1", "cut")] + junk(S(E4, G12), "ungroup", ["1"]) +
    [ur(S(E4), "model_group 1 2", "model_group 3 4", "ungroup 1", "ungroup 2"), ur(E4, "model_group 1 2", "detail_group 3 4", "ungroup 2", "ungroup 1"), S(E4, G12, "ungroup 3", "undo")])

# ------------------------------------------------------------------------------------------------------------------------------ hide
row("D8-REVIT-CENSUS-0788", "RevitHideElements", "hide", "Hide Elements", "gives every selected element the hidden mark (refused when nothing is selected or any selected element is hidden already), answers the count, and the visible count drops by it, in one undo step",
    "per-view hiding, categories, the reference application's display of hidden elements and its element selection rules",
    [S(E4, LOCK, "hide"), S(E4, "select 1 2 3 4", "hide"), S(E4, "select 3", "hide"), S(E4, "select 1", "hide", "select 1", "hide"), S(E4, "select 1", "hide", "select 1 2", "hide"), S(E4, "select 1", "hide", "select 2", "hide", "select 1 2", "hide"),
     S(E4, "hide"), S(E4, "select none", "hide"), S("hide"), S(E4, LOCK, "hide", "undo"), S(E4, LOCK, "hide", "undo", "redo"), S(E4, LOCK, "hide", "select 3", "hide", "undo", "undo", "undo"), S(E4, LOCK, "hide", "zoom_fit"),
     S(E4, LOCK, "temp_hide", "hide"), S(E4, LOCK, "temp_isolate", "hide", "select 3", "hide"), S(E4, "select 1", "cut", "hide"), S(E4, "select 1", "cut", "undo", "hide"), S(E4, LOCK, "hide", "select_prev", "hide"),
     S(E4, LOCK, "hide x"), S(E4, LOCK, "hide 1"), S(E4, LOCK, " hide"), S(E4, LOCK, "hide "), S(E4, LOCK, "HIDE"), S(E4, LOCK, "hide\t"), S(E4, LOCK, "hide\xa0"), S(E4, LOCK, "hide\x00")] +
    [ur(E4, "select 1 2", "hide", "select 3", "hide"), ur(E4, "hide", "hide", "hide", "hide")])

row("D8-REVIT-CENSUS-0794", "RevitTemporaryHideIsolate", "temp_hide", "Temporary Hide/Isolate", "(temp_hide and temp_isolate) sets a temporary state from the selection (refused when nothing is selected): temp_hide hides the selected elements for now, temp_isolate hides everything else for now, and the later call replaces the earlier state; the visible count follows, the stored elements stay as they are and neither call is an undo step",
    "the application's temporary view modes, its categories and its reset of them on closing a view",
    [S(E4, LOCK, "temp_hide"), S(E4, LOCK, "temp_isolate"), S(E4, "select 1 2 3 4", "temp_hide"), S(E4, "select 1 2 3 4", "temp_isolate"), S(E4, "select 3", "temp_isolate", "select 4", "temp_hide"),
     S(E4, LOCK, "temp_hide", "select 3", "temp_isolate"), S(E4, LOCK, "temp_isolate", "select 3", "temp_isolate"), S(E4, "select 1", "hide", "select 2", "temp_hide"), S(E4, "select 1", "hide", "select 2 3", "temp_isolate"),
     S(E4, "temp_hide"), S(E4, "temp_isolate"), S("temp_hide"), S("temp_isolate"), S(E4, "select none", "temp_hide"), S(E4, "select none", "temp_isolate"), S(E4, LOCK, "temp_hide", "undo"), S(E4, LOCK, "temp_isolate", "undo"),
     S(E4, LOCK, "temp_hide", "select 1", "cut"), S(E4, LOCK, "temp_isolate", "select 1", "cut", "undo"), S(E4, LOCK, "temp_hide", "zoom_fit"), S(E4, LOCK, "temp_isolate", "zoom_fit"),
     S(E4, LOCK, "temp_hide x"), S(E4, LOCK, "temp_isolate 1"), S(E4, LOCK, " temp_hide"), S(E4, LOCK, "temp_hide "), S(E4, LOCK, "TEMP_ISOLATE"), S(E4, LOCK, "temp_hide\t"), S(E4, LOCK, "temp_isolate\xa0"), S(E4, LOCK, "temp_hide\x00")] +
    [ur(E4, "rect 0 0 3 3", "circle 0 0 1", "line 0 0 1 1", "temp_hide"), ur(E4 + [LOCK], "rect 0 0 3 3", "circle 0 0 1", "line 0 0 1 1", "temp_isolate"), ur(E4 + [LOCK], "temp_hide", "rect 0 0 3 3", "hide", "temp_isolate")])

row("D8-REVIT-CENSUS-0795", "RevitResetTemporaryHideIsolate", "temp_reset", "Reset Temporary Hide/Isolate", "clears the temporary hide or isolate state (refused when none is active) so that the visible count is again the count of elements without the hidden mark, and is not an undo step",
    "the application's own restoring of view graphics and its view-level overrides",
    [S(E4, LOCK, "temp_hide", "temp_reset"), S(E4, LOCK, "temp_isolate", "temp_reset"), S(E4, LOCK, "temp_isolate", "temp_reset", "temp_reset"), S(E4, "temp_reset"), S("temp_reset"), S(E4, LOCK, "temp_hide", "temp_reset", "temp_hide", "temp_reset"),
     S(E4, LOCK, "hide", "select 3", "temp_isolate", "temp_reset"), S(E4, LOCK, "temp_hide", "temp_apply", "temp_reset"), S(E4, LOCK, "temp_hide", "temp_reset", "undo"), S(E4, LOCK, "temp_hide", "select 1", "cut", "temp_reset"),
     S(E4, LOCK, "temp_hide", "temp_reset x"), S(E4, LOCK, "temp_hide", " temp_reset"), S(E4, LOCK, "temp_hide", "temp_reset "), S(E4, LOCK, "temp_hide", "TEMP_RESET"), S(E4, LOCK, "temp_hide", "temp_reset\t"), S(E4, LOCK, "temp_hide", "temp_reset\xa0"),
     S(E4, LOCK, "temp_hide", "temp_reset\x00"), S(E4, LOCK, "temp_hide", "temp_reset 1")] +
    [ur(E4 + [LOCK], "temp_hide", "rect 0 0 3 3", "circle 0 0 1", "temp_reset"), ur(E4 + [LOCK, "temp_isolate"], "rect 0 0 3 3", "circle 0 0 1", "line 0 0 1 1", "temp_reset")])

row("D8-REVIT-CENSUS-0796", "RevitApplyHideIsolate", "temp_apply", "Apply Hide/Isolate to View", "makes the temporary state permanent (refused when none is active): the elements it hides that are not hidden already get the hidden mark, the temporary state is cleared, the count of newly hidden elements is answered, in one undo step",
    "applying to categories and to several views, and the application's own dialogs",
    [S(E4, LOCK, "temp_hide", "temp_apply"), S(E4, LOCK, "temp_isolate", "temp_apply"), S(E4, "select 1", "hide", "select 1 2", "temp_hide", "temp_apply"), S(E4, "select 1", "hide", "select 1 2", "temp_isolate", "temp_apply"),
     S(E4, "select 1 2 3 4", "temp_isolate", "temp_apply"), S(E4, "select 1 2 3 4", "temp_hide", "temp_apply"), S(E4, LOCK, "temp_hide", "select 1", "cut", "undo", "temp_apply"), S(E4, LOCK, "temp_isolate", "select 1", "cut", "temp_apply"),
     S(E4, "temp_apply"), S("temp_apply"), S(E4, LOCK, "temp_hide", "temp_reset", "temp_apply"), S(E4, LOCK, "temp_hide", "temp_apply", "temp_apply"), S(E4, LOCK, "temp_hide", "temp_apply", "undo"), S(E4, LOCK, "temp_hide", "temp_apply", "undo", "redo"),
     S(E4, LOCK, "temp_hide", "temp_apply", "select 3 4", "temp_isolate", "temp_apply"), S(E4, LOCK, "temp_isolate", "temp_apply", "zoom_fit"),
     S(E4, LOCK, "temp_hide", "temp_apply x"), S(E4, LOCK, "temp_hide", " temp_apply"), S(E4, LOCK, "temp_hide", "temp_apply "), S(E4, LOCK, "temp_hide", "TEMP_APPLY"), S(E4, LOCK, "temp_hide", "temp_apply\t"), S(E4, LOCK, "temp_hide", "temp_apply\xa0"),
     S(E4, LOCK, "temp_hide", "temp_apply\x00"), S(E4, LOCK, "temp_hide", "temp_apply 1")] +
    [ur(E4 + [LOCK], "temp_hide", "temp_apply", "select 3 4", "temp_isolate"), ur(E4 + [LOCK, "temp_hide"], "temp_apply", "rect 0 0 3 3", "circle 0 0 1", "select 3 4"),
     S(E4, LOCK, "temp_hide", "temp_apply", "rect 0 0 3 3", "circle 0 0 1", "undo", "undo", "undo", "temp_reset", "redo", "redo", "redo"), S(E4, "select 3 4", "temp_isolate", "temp_apply", "undo", "undo", "redo", "temp_apply")])

# ------------------------------------------------------------------------------------------------------------------------------ selections
NAMES_OK = ["a", "Name_1", "x-y", "A" * 32, "0", "9", "z", "Z", "A", "_", "-", "0az9AZ"]
row("D8-REVIT-CENSUS-0652", "RevitSaveSelection", "savesel", "Save Selection", "stores the live selected elements (refused when none) under a name of 1 to 32 letters, digits, underscore or minus (case matters), replacing a stored selection of the same name, at most 8 names, answers the name and the count, in one undo step",
    "the application's own selection-set manager, filters and per-project storage",
    [S(E4, LOCK, "savesel " + n) for n in NAMES_OK] + [S(E4, LOCK, "savesel a", "select 3 4", "savesel a"), S(E4, LOCK, "savesel a", "savesel A"), S(E4, LOCK, "savesel a", "select 3", "savesel b", "select 4", "savesel c"),
     S(E4, "savesel a"), S(E4, "select none", "savesel a"), S("savesel a"), S(E4, LOCK, "savesel a", "undo"), S(E4, LOCK, "savesel a", "undo", "redo"), S(E4, LOCK, "savesel a", "select 1", "cut", "undo", "savesel b"),
     S(E4, LOCK, "select 1", "cut", "savesel a"), S(E4, "select 1", "cut", "select 2", "savesel a", "select 3", "savesel b", "undo", "undo"),
     S(E4, LOCK, *["savesel n%d" % i for i in range(1, 9)]), S(E4, LOCK, *(["savesel n%d" % i for i in range(1, 9)] + ["savesel n9"])), S(E4, LOCK, *(["savesel n%d" % i for i in range(1, 9)] + ["savesel n3"])),
     S(E4, LOCK, *(["savesel n%d" % i for i in range(1, 9)] + ["undo", "savesel n9", "savesel n9"]))] +
    junkname(S(E4, LOCK), "savesel", ["a"], 0) + [S(E4, LOCK, "savesel"), S(E4, LOCK, "savesel a b"), S(E4, LOCK, " savesel a"), S(E4, LOCK, "savesel a "), S(E4, LOCK, "SAVESEL a"), S(E4, LOCK, "savesel\ta"), S(E4, LOCK, "savesel\xa0a"), S(E4, LOCK, "savesel  a")] +
    [ur(E4 + [LOCK], "savesel a", "select 3", "savesel b", "savesel c"), ur(E4 + [LOCK], "savesel a", "savesel b", "savesel c", "savesel d"), ur(E4 + [LOCK, "savesel a"], "select 3", "savesel a", "select 4", "savesel a")])

row("D8-REVIT-CENSUS-0653", "RevitLoadSelection", "loadsel", "Load Selection", "selects the elements of a stored selection that still exist (refused for an unknown name or when none is left), the previous selection becomes the one held before, answers the count, and is not an undo step",
    "the application's own selection-set manager and its editing of sets",
    [S(E4, LOCK, "savesel a", "select 3", "loadsel a"), S(E4, LOCK, "savesel a", "select none", "loadsel a"), S(E4, LOCK, "savesel a", "select 3", "loadsel a", "select_prev"), S(E4, LOCK, "savesel a", "select 3", "savesel b", "loadsel a", "loadsel b", "loadsel a"),
     S(E4, LOCK, "savesel a", "cut", "loadsel a"), S(E4, LOCK, "savesel a", "cut", "undo", "loadsel a"), S(E4, "select 1 2 3", "savesel a", "select 1", "cut", "loadsel a"), S(E4, "select 1 2 3", "savesel a", "select 1", "cut", "undo", "loadsel a"),
     S(E4, LOCK, "loadsel a"), S(E4, LOCK, "savesel a", "loadsel b"), S(E4, LOCK, "savesel a", "loadsel A"), S(E4, LOCK, "savesel a", "undo", "loadsel a"), S(E4, LOCK, "savesel a", "undo", "redo", "select 4", "loadsel a"),
     S(E4, LOCK, "savesel a", "select 3", "loadsel a", "hide"), S(E4, LOCK, "savesel a", "select 3", "loadsel a", "undo", "undo", "redo")] +
    junkname(S(E4, LOCK, "savesel a"), "loadsel", ["a"], 0) + [S(E4, LOCK, "savesel a", "loadsel"), S(E4, LOCK, "savesel a", "loadsel a b"), S(E4, LOCK, "savesel a", " loadsel a"), S(E4, LOCK, "savesel a", "loadsel a "),
     S(E4, LOCK, "savesel a", "LOADSEL a"), S(E4, LOCK, "savesel a", "loadsel\ta"), S(E4, LOCK, "savesel a", "loadsel\xa0a"), S(E4, LOCK, "savesel a", "loadsel  a")] +
    [ur(E4 + [LOCK, "savesel a"], "select 3", "rect 0 0 3 3", "circle 0 0 1", "loadsel a"), ur(E4 + [LOCK, "savesel a"], "rect 0 0 3 3", "circle 0 0 1", "line 0 0 1 1", "loadsel a")])

row("D8-REVIT-CENSUS-0839", "RevitSelectPrevious", "select_prev", "Select Previous", "reselects the selection that was held before the latest change of the selection (refused when none of its elements exists), the selection held until then becomes the previous one, answers the count, and is not an undo step",
    "the application's own pick history and its handling of deleted elements",
    [S(E4, LOCK, "select 3", "select_prev"), S(E4, LOCK, "select 3", "select_prev", "select_prev"), S(E4, LOCK, "select 3", "select_prev", "select_prev", "select_prev"), S(E4, LOCK, "select 3 4", "select 1", "select_prev", "select_prev"),
     S(E4, LOCK, "select none", "select_prev"), S(E4, LOCK, "select none", "select_prev", "select_prev"), S(E4, "select_prev"), S("select_prev"), S(E4, LOCK), S(E4, LOCK, "select 1 2"), S(E4, LOCK, "select 3", "cut", "select_prev"),
     S(E4, "select 1", "select 2", "cut", "select_prev"), S(E4, "select 1", "select 2", "cut", "undo", "select_prev"), S(E4, "select 1", "select 2", "cut", "paste 1 1", "select_prev"), S(E4, "select 1 2", "select 3", "select 1 2", "select_prev"),
     S(E4, LOCK, "select 3", "savesel a", "loadsel a", "select_prev"), S(E4, LOCK, "select 3", "select_prev", "undo"), S(E4, LOCK, "select 3", "select_prev", "undo", "redo"),
     S(E4, LOCK, "select 3", "select_prev x"), S(E4, LOCK, "select 3", " select_prev"), S(E4, LOCK, "select 3", "select_prev "), S(E4, LOCK, "select 3", "SELECT_PREV"), S(E4, LOCK, "select 3", "select_prev\t"),
     S(E4, LOCK, "select 3", "select_prev\xa0"), S(E4, LOCK, "select 3", "select_prev\x00"), S(E4, LOCK, "select 3", "select_prev 1"),
     S(E4, "select 0"), S(E4, "select 5"), S(E4, "select -1"), S(E4, "select 1 5"), S(E4, "select 2147483649"), S(E4, "select 1.5"), S(E4, "select"), S(E4, "select none 1"), S(E4, "select 1 1 2 2"), S(E4, "select 2 1", "select_prev")] +
    junk(E4, "select", ["1", "2"]) + [ur(E4 + [LOCK], "select 3", "rect 0 0 3 3", "circle 0 0 1", "select_prev"), ur(E4 + [LOCK, "select 3"], "rect 0 0 3 3", "circle 0 0 1", "line 0 0 1 1", "select_prev")])

# ------------------------------------------------------------------------------------------------------------------------------ clipboard
row("D8-REVIT-CENSUS-0856", "RevitCutToClipboard", "cut", "Cut to Clipboard", "removes the selected elements (none of them in a group) from the document and keeps copies in the clipboard (replacing its earlier contents), empties the selection, answers the count, in one undo step (an undo brings the elements back with their numbers; the clipboard is not part of the step)",
    "the clipboard formats shared with other applications, the application's own paste modes and its handling of hosted elements",
    [S(E4, LOCK, "cut"), S(E4, "select 1 2 3 4", "cut"), S(E4, "select 4", "cut"), S(E4, "select 1", "cut", "select 2", "cut"), S(E4, "select 1", "hide", "select 1 2", "temp_hide"), S(E4, "select 1", "hide", "select 1", "cut"),
     S(E4, G12, "select 1", "cut"), S(E4, G12, "select 3 1", "cut"), S(E4, G12, "select 3 4", "cut"), S(E4, "cut"), S(E4, "select none", "cut"), S("cut"), S(E4, LOCK, "cut", "cut"), S(E4, LOCK, "cut", "undo"), S(E4, LOCK, "cut", "undo", "redo"),
     S(E4, LOCK, "cut", "undo", "select 1", "cut"), S(E4, LOCK, "cut", "line 1 1 2 2"), S(E4, LOCK, "cut", "undo", "line 1 1 2 2"), S(E4, LOCK, "temp_hide", "cut"), S(E4, LOCK, "temp_isolate", "cut", "zoom_fit"),
     S(E4, LOCK, "cut x"), S(E4, LOCK, "cut 1"), S(E4, LOCK, " cut"), S(E4, LOCK, "cut "), S(E4, LOCK, "CUT"), S(E4, LOCK, "cut\t"), S(E4, LOCK, "cut\xa0"), S(E4, LOCK, "cut\x00")] +
    [ur(E4, "select 1", "cut", "select 2", "cut"), ur(E4 + ["select 1 2 3 4"], "cut", "undo", "select 1", "cut"), ur(E4, "select 1", "cut", "line 0 0 1 1", "select 2")])

row("D8-REVIT-CENSUS-0857", "RevitPaste", "paste", "Paste (Modify tab)", "makes copies of the clipboard elements moved by a whole-number offset (dx, dy, each at most 99999 in absolute value; every moved coordinate must stay within 99999), gives them the next numbers, selects them, answers the count and the first number, in one undo step; it refuses an empty clipboard",
    "the application's paste modes (aligned, to a level, to selected views), paste of hosted elements and the clipboard shared with other applications",
    [S(E4, LOCK, "cut", "paste 0 0"), S(E4, LOCK, "cut", "paste 5 -5"), S(E4, "select 1 2 3 4", "cut", "paste 1 1"), S(E4, "select 1 2 3 4", "cut", "paste 1 1", "paste 2 2"), S(E4, "select 3", "cut", "paste 99989 0"), S(E4, "select 3", "cut", "paste 99990 0"),
     S(E4, "select 3", "cut", "paste 0 99989"), S(E4, "select 3", "cut", "paste 0 99990"), S(E4, "select 3", "cut", "paste -99999 -99999"), S(E4, "select 3", "cut", "paste -99993 0"), S(E4, "select 3", "cut", "paste -99994 0"),
     S(E4, "select 3", "cut", "paste 100000 0"), S(E4, "select 3", "cut", "paste 0 100000"), S(E4, "select 3", "cut", "paste -100000 0"), S(E4, "select 3", "cut", "paste 0 -100000"),
     S(E4, "select 1", "cut", "paste 99996 0"), S(E4, "select 1", "cut", "paste 99997 0"), S(E4, "select 1", "cut", "paste 0 99995"), S(E4, "select 1", "cut", "paste 0 99996"),
     S(E4, "select 2", "cut", "paste 99989 0"), S(E4, "select 2", "cut", "paste 99990 0"), S(E4, "select 2", "cut", "paste 0 99979"), S(E4, "select 2", "cut", "paste 0 99980"), S(E4, "select 4", "cut", "paste 99998 0"), S(E4, "select 4", "cut", "paste 99999 0"),
     S(E4, "select 4", "cut", "paste 0 99998"), S(E4, "select 4", "cut", "paste 0 99999"), S(E4, "select 1 2", "cut", "paste 99989 0"), S(E4, "select 1 2", "cut", "paste 0 99979"), S(E4, "select 1 2", "cut", "paste 0 99980"),
     S(E4, "select 2", "cut", "paste -99999 0"), S(E4, "select 2", "cut", "paste 0 -99999"), S(E4, "select 2", "cut", "paste -100000 0"), S(E4, "select 2", "cut", "paste 0 -100000"),
     S(E4, "select 1", "cut", "paste -1 0"), S(E4, "select 1", "cut", "paste -99999 -99999", "paste 0 1"),
     S("circle 99999 0 5", "select 1", "cut", "paste 0 1"), S("circle 0 99999 5", "select 1", "cut", "paste 1 0"), S("circle -99999 0 5", "select 1", "cut", "paste 0 -1"), S("circle 0 -99999 5", "select 1", "cut", "paste -1 0"),
     S("ellipse 99999 0 5 6", "select 1", "cut", "paste 0 1"), S("ellipse 0 99999 5 6", "select 1", "cut", "paste 1 0"), S("ellipse -99999 0 5 6", "select 1", "cut", "paste 0 -1"), S("ellipse 0 -99999 5 6", "select 1", "cut", "paste -1 0"),
     S("circle 0 0 99999", "select 1", "cut", "paste 1 1"), S("circle 0 0 99999", "select 1", "cut", "paste -1 -1"), S("ellipse 0 0 99999 5", "select 1", "cut", "paste 1 1"), S("ellipse 0 0 5 99999", "select 1", "cut", "paste 1 1"), S("ellipse 0 0 99999 99999", "select 1", "cut", "paste -1 -1"),
     S("circle 99999 0 5", "select 1", "cut", "paste 1 0"), S("circle 0 99999 5", "select 1", "cut", "paste 0 1"), S("rect 99999 0 0 0", "select 1", "cut", "paste 0 1"), S("rect 0 99999 0 0", "select 1", "cut", "paste 1 0"), S("line 0 0 99999 5", "select 1", "cut", "paste 0 1"), S("line 0 0 5 99999", "select 1", "cut", "paste 1 0"),
     S(E4, "paste 1 1"), S("paste 1 1"), S(E4, LOCK, "cut", "undo", "paste 1 1"), S(E4, LOCK, "cut", "paste 1 1", "undo"), S(E4, LOCK, "cut", "paste 1 1", "undo", "redo"), S(E4, LOCK, "cut", "paste 1 1", "select_prev"),
     S(E4, LOCK, "cut", "paste 1 1", "temp_isolate", "zoom_fit"), S(E4, LOCK, "cut", "paste 1 1", "hide"), S(E4, LOCK, "cut", "paste 1 1", "cut", "paste 0 0")] +
    junk(S(E4, LOCK, "cut"), "paste", ["1", "2"]) + [ur(E4 + [LOCK, "cut"], "paste 1 1", "paste 2 2", "paste 3 3", "paste 4 4"), ur(E4 + [LOCK, "cut"], "paste 1 1", "select 3", "rect 0 0 9 9", "paste 0 0"),
     S(E4, "select 1", "cut", "paste 0 0", "paste 99999 0", "undo", "redo")])

# ------------------------------------------------------------------------------------------------------------------------------ types
row("D8-REVIT-CENSUS-0850", "RevitDuplicateType", "type_dup", "Duplicate Type", "adds a new type name to the end of the type list (the list starts with Default) from an existing type (matched exactly), refused for a name of the wrong form (1 to 32 letters, digits, underscore or minus), a name that equals a listed type ignoring letter case, an unknown old type or when 10 types exist, answers the new name and the old, in one undo step",
    "the parameters and properties copied between types, type catalogues and the application's own naming dialog",
    [S("type_dup Default A"), S("type_dup Default A", "type_dup A B"), S("type_dup Default A", "type_dup Default B", "type_dup B C"), S("type_dup Default default"), S("type_dup Default DEFAULT"), S("type_dup Default a", "type_dup Default A"), S("type_dup Default Z", "type_dup Default z"), S("type_dup Default z", "type_dup Default Z"), S("type_dup Default zz9", "type_dup Default ZZ9"), S("type_dup Default 9", "type_dup Default 0a"), S("type_dup Default _-", "type_dup Default a_9Z"),
     S("type_dup Default A", "type_dup a B"), S("type_dup Default A", "type_dup Default A"), S("type_dup Default A", "type_dup B C"), S("type_dup default A"), S("type_dup Default " + "z" * 32), S("type_dup Default " + "z" * 33),
     S(*["type_dup Default t%d" % i for i in range(1, 10)]), S(*["type_dup Default t%d" % i for i in range(1, 11)]), S(*(["type_dup Default t%d" % i for i in range(1, 10)] + ["type_dup Default t1", "undo", "type_dup Default t10"])),
     S("type_dup Default A", "undo"), S("type_dup Default A", "undo", "type_dup Default A"), S("type_dup Default A", "undo", "redo"), S("type_rename Default A"), S("type_dup Default A", "type_rename A B", "type_dup A A2", "type_dup B B2")] +
    junkname("type_dup Default A", "type_dup", ["Default", "Q"], 1) + junkname("type_dup Default A", "type_dup", ["Default", "Q"], 0)[:4] +
    [S("type_dup Default"), S("type_dup"), S("type_dup Default A B"), S(" type_dup Default A"), S("type_dup Default A "), S("TYPE_DUP Default A"), S("type_dup\tDefault A"), S("type_dup\xa0Default A"), S("type_dup  Default A"),
     ur("type_dup Default A", "type_dup A B", "type_dup B C", "type_dup C D", "type_dup D E"), ur("type_dup Default A", "type_dup Default B", "type_dup Default C", "type_dup Default D", "type_dup Default A")])

row("D8-REVIT-CENSUS-0851", "RevitRenameType", "type_rename", "Rename Type", "changes the name of a listed type other than Default in place (matched exactly), refused for a name of the wrong form (1 to 32 letters, digits, underscore or minus), the same name, a name that equals another listed type ignoring letter case, an unknown type or the Default type; a change of letter case alone is allowed; answers the old and new name, in one undo step",
    "the types of families in the application, updating the elements and schedules that use a type and the application's own confirmations",
    [S("type_dup Default A", "type_rename A B"), S("type_dup Default A", "type_rename A a"), S("type_dup Default Z", "type_dup Default y", "type_rename y z"), S("type_dup Default z", "type_dup Default y", "type_rename y Z"), S("type_dup Default y", "type_rename y 9"), S("type_dup Default y", "type_rename y z"), S("type_dup Default y", "type_rename y Z"), S("type_dup Default y", "type_rename y a_-0"), S("type_dup Default A", "type_rename A A"), S("type_dup Default A", "type_dup Default B", "type_rename A b"), S("type_dup Default A", "type_dup Default B", "type_rename A B"),
     S("type_dup Default A", "type_dup Default B", "type_rename A C", "type_rename B A", "type_rename C B"), S("type_dup Default A", "type_rename A DEFAULT"), S("type_dup Default A", "type_rename A default"), S("type_dup Default A", "type_rename Default A"),
     S("type_rename Default A"), S("type_dup Default A", "type_rename B C"), S("type_dup Default A", "type_rename a B"), S("type_dup Default A", "type_rename A " + "r" * 32), S("type_dup Default A", "type_rename A " + "r" * 33),
     S("type_dup Default A", "type_rename A B", "undo"), S("type_dup Default A", "type_rename A B", "undo", "redo"), S("type_dup Default A", "type_rename A B", "undo", "type_rename A C"), S("type_dup Default A", "type_rename A B", "type_rename B A", "type_rename A B")] +
    junkname("type_dup Default A", "type_rename", ["A", "Q"], 1) + junkname("type_dup Default A", "type_rename", ["A", "Q"], 0)[:4] +
    [S("type_dup Default A", "type_rename A"), S("type_dup Default A", "type_rename"), S("type_dup Default A", "type_rename A B C"), S("type_dup Default A", " type_rename A B"), S("type_dup Default A", "type_rename A B "), S("type_dup Default A", "TYPE_RENAME A B"),
     S("type_dup Default A", "type_rename\tA B"), S("type_dup Default A", "type_rename\xa0A B"), S("type_dup Default A", "type_rename  A B"),
     ur("type_dup Default A", "type_rename A B", "type_rename B C", "type_rename C D", "type_rename D E"), ur("type_dup Default A", "type_dup Default B", "type_rename A C", "type_rename B D", "type_rename C B")])

# ------------------------------------------------------------------------------------------------------------------------------ schedule
SCH = ["sched_row", "sched_row"]
SCHF = S(SCH, "sched_set 1 1 A1", "sched_set 1 2 B1", "sched_set 2 1 A2", "sched_set 2 2 B2")
row("D8-REVIT-CENSUS-1337", "RevitScheduleInsertDataRow", "sched_row", "Schedule: Insert Data Row", "appends an empty row of empty cells (one per column) to the schedule table (refused when 20 rows exist), answers the new row number, in one undo step",
    "key schedules, parameters behind the rows and the application's own row numbering",
    [S("sched_row"), S(SCH), S(SCH, "sched_col C", "sched_row"), S(SCHF, "sched_row"), S(SCHF, "sched_del_col 1", "sched_row"), S(*(["sched_row"] * 20)), S(*(["sched_row"] * 21)), S(*(["sched_row"] * 20 + ["undo", "sched_row"])),
     S(*(["sched_row"] * 20 + ["sched_row", "undo", "undo", "sched_row"])), S("sched_row", "undo"), S("sched_row", "undo", "redo"), S("sched_row", "sched_hide 1", "sched_row"),
     S("sched_row x"), S("sched_row 1"), S(" sched_row"), S("sched_row "), S("SCHED_ROW"), S("sched_row\t"), S("sched_row\xa0"), S("sched_row\x00"), S("sched_row  ")] +
    [ur("sched_row", "sched_row", "sched_row", "sched_row", "sched_row"), ur(SCHF, "sched_col C", "sched_row", "sched_row", "sched_row"), S(*(["sched_row"] * 20 + ["undo", "undo", "sched_row", "redo", "sched_row"]))])

row("D8-REVIT-CENSUS-1338", "RevitScheduleInsertColumn", "sched_col", "Schedule: Insert Column", "appends a column with the given name (1 to 32 letters, digits, underscore or minus, unique ignoring letter case, at most 8 columns) to the schedule table with an empty cell in every row, answers the column number and name, in one undo step",
    "field lists, calculated columns, formatting and the application's own field picker",
    [S("sched_col C"), S("sched_col C", "sched_col D"), S(SCHF, "sched_col C"), S(SCHF, "sched_col C", "sched_set 1 3 X", "sched_col D"), S("sched_col mark"), S("sched_col MARK"), S("sched_col Count"), S("sched_col count"), S("sched_col C", "sched_col c"), S("sched_col Z", "sched_col z"), S("sched_col z", "sched_col Z"), S("sched_col 9", "sched_col 0a_-"), S("sched_col a", "sched_col A"),
     S(*["sched_col c%d" % i for i in range(1, 7)]), S(*["sched_col c%d" % i for i in range(1, 8)]), S(*(["sched_col c%d" % i for i in range(1, 7)] + ["undo", "sched_col z", "sched_col y"])), S("sched_col " + "n" * 32), S("sched_col " + "n" * 33),
     S("sched_col C", "undo"), S("sched_col C", "undo", "redo"), S("sched_col C", "undo", "sched_col C"), S("sched_hide 1", "sched_col C"), S("sched_del_col 1", "sched_col Mark")] +
    junkname("sched_row", "sched_col", ["C"], 0) + [S("sched_col"), S("sched_col C D"), S(" sched_col C"), S("sched_col C "), S("SCHED_COL C"), S("sched_col\tC"), S("sched_col\xa0C"), S("sched_col  C"),
     ur(SCHF, "sched_col C", "sched_col D", "sched_col E", "sched_col F"), ur("sched_col C", "sched_col D", "sched_col E", "sched_col F", "sched_col C")])

row("D8-REVIT-CENSUS-1339", "RevitScheduleDeleteColumn", "sched_del_col", "Schedule: Delete Column", "removes column i (counted from 1) and its cells from the schedule table (refused for a column that does not exist or when it is the only column), answers the column number and name, in one undo step",
    "fields, totals and sorting that depend on a column in the application and its own confirmations",
    [S(SCHF, "sched_del_col 1"), S(SCHF, "sched_del_col 2"), S(SCHF, "sched_col C", "sched_set 1 3 X", "sched_del_col 2"), S(SCHF, "sched_col C", "sched_del_col 1", "sched_del_col 1"), S(SCHF, "sched_del_col 1", "sched_del_col 1"),
     S(SCHF, "sched_del_col 0"), S(SCHF, "sched_del_col 3"), S(SCHF, "sched_del_col -1"), S(SCHF, "sched_del_col 2147483649"), S(SCHF, "sched_hide 1", "sched_del_col 1"), S(SCHF, "sched_hide 2", "sched_del_col 1"), S("sched_del_col 2"),
     S(SCHF, "sched_del_col 1", "undo"), S(SCHF, "sched_del_col 1", "undo", "redo"), S(SCHF, "sched_del_col 1", "undo", "sched_del_col 2"), S(SCHF, "sched_col C", "sched_hide 2", "sched_del_col 2", "sched_unhide")] +
    junk(SCHF, "sched_del_col", ["1"]) + [ur(SCHF + ["sched_col C", "sched_col D"], "sched_del_col 1", "sched_del_col 1", "sched_del_col 1", "sched_del_col 1"), ur(SCHF + ["sched_col C"], "sched_del_col 2", "sched_col X", "sched_del_col 1", "sched_del_col 1")])

row("D8-REVIT-CENSUS-1343", "RevitScheduleClearCell", "sched_clear", "Schedule: Clear Cell", "empties the text of the cell at a row and column (counted from 1) of the schedule table (refused for a row or column that does not exist or a cell that is empty already), answers the row and column, in one undo step",
    "formula-driven cells, read-only cells and the application's own editing of parameter values",
    [S(SCHF, "sched_clear 1 1"), S(SCHF, "sched_clear 2 2"), S(SCHF, "sched_clear 1 2"), S(SCHF, "sched_clear 2 1"), S(SCHF, "sched_clear 1 1", "sched_clear 1 1"), S(SCHF, "sched_clear 1 1", "sched_set 1 1 Z", "sched_clear 1 1"),
     S(SCH, "sched_clear 1 1"), S(SCHF, "sched_clear 3 1"), S(SCHF, "sched_clear 1 3"), S(SCHF, "sched_clear 0 1"), S(SCHF, "sched_clear 1 0"), S(SCHF, "sched_clear -1 1"), S(SCHF, "sched_clear 1 -1"), S("sched_clear 1 1"),
     S(SCHF, "sched_clear 2147483649 1"), S(SCHF, "sched_clear 1 2147483649"), S(SCHF, "sched_clear 1 1", "undo"), S(SCHF, "sched_clear 1 1", "undo", "redo"), S(SCHF, "sched_clear 1 1", "undo", "sched_clear 1 1"),
     S(SCHF, "sched_col C", "sched_set 2 3 QQ", "sched_clear 2 3"), S(SCHF, "sched_hide 1", "sched_clear 1 1"), S(SCHF, "sched_set 1 1 " + "t" * 16, "sched_clear 1 1"), S(SCHF, "sched_set 1 1 " + "t" * 17), S(SCHF, "sched_set 1 1 a.b_c-d"), S(SCHF, "sched_set 1 1 0"), S(SCHF, "sched_set 1 1 9"), S(SCHF, "sched_set 1 1 a"), S(SCHF, "sched_set 1 1 z"), S(SCHF, "sched_set 1 1 A"), S(SCHF, "sched_set 1 1 Z"), S(SCHF, "sched_set 1 1 _"), S(SCHF, "sched_set 1 1 -"), S(SCHF, "sched_set 1 1 ."), S(SCHF, "sched_set 1 1 a/b"),
     S(SCHF, "sched_set 1 1"), S(SCHF, "sched_set 1 1 a b"), S(SCHF, "sched_set 3 1 a"), S(SCHF, "sched_set 1 3 a"), S(SCHF, "sched_set 0 1 a"), S(SCHF, "sched_set 1 0 a"), S(SCHF, "sched_set x 1 a"), S(SCHF, "sched_set 1 x a"), S(SCHF, "sched_set 1 1 a\x00"), S(SCHF, "sched_set 1 1 é")] +
    junk(SCHF, "sched_clear", ["1", "2"]) + junk(SCHF, "sched_set", ["1", "2", "Q"], numeric=[0, 1]) + [ur(SCHF, "sched_clear 1 1", "sched_clear 1 2", "sched_clear 2 1", "sched_clear 2 2"), ur(SCHF, "sched_clear 1 1", "sched_set 1 1 Q", "sched_clear 1 1", "sched_clear 2 2")])

row("D8-REVIT-CENSUS-1341", "RevitScheduleUnhideAllColumns", "sched_unhide", "Schedule: Unhide All Columns", "clears the hidden mark of every column of the schedule table (refused when no column is hidden), answers the number of columns shown, in one undo step; sched_hide i gives a column the mark (refused for a missing column, a column already hidden, or when it would leave no visible column)",
    "the formatting of hidden fields and the application's own field dialog",
    [S(SCHF, "sched_hide 1", "sched_unhide"), S(SCHF, "sched_hide 2", "sched_unhide"), S(SCHF, "sched_col C", "sched_col D", "sched_hide 1", "sched_hide 3", "sched_unhide"), S(SCHF, "sched_col C", "sched_hide 1", "sched_hide 2", "sched_unhide"),
     S(SCHF, "sched_hide 1", "sched_hide 2"), S(SCHF, "sched_hide 1", "sched_hide 1"), S(SCHF, "sched_hide 3"), S(SCHF, "sched_hide 0"), S(SCHF, "sched_hide -1"), S(SCHF, "sched_unhide"), S("sched_unhide"), S(SCHF, "sched_hide 1", "sched_unhide", "sched_unhide"),
     S(SCHF, "sched_hide 1", "sched_unhide", "undo"), S(SCHF, "sched_hide 1", "sched_unhide", "undo", "redo"), S(SCHF, "sched_hide 1", "undo", "sched_unhide"), S(SCHF, "sched_hide 1", "sched_col C", "sched_unhide"),
     S(SCHF, "sched_col C", "sched_hide 2", "sched_del_col 2", "sched_unhide"), S(SCHF, "sched_col C", "sched_hide 3", "sched_hide 2", "sched_hide 1"), S(SCHF, "sched_hide 2147483649"), S(SCHF, "sched_hide x"), S(SCHF, "sched_hide"), S(SCHF, "sched_hide 1 2"),
     S(SCHF, "sched_hide 1", "sched_unhide x"), S(SCHF, "sched_hide 1", " sched_unhide"), S(SCHF, "sched_hide 1", "sched_unhide "), S(SCHF, "sched_hide 1", "SCHED_UNHIDE"), S(SCHF, "sched_hide 1", "sched_unhide\t"), S(SCHF, "sched_hide 1", "sched_unhide\xa0"), S(SCHF, "sched_hide 1", "sched_unhide\x00")] +
    junk(SCHF + ["sched_col C"], "sched_hide", ["1"]) + [ur(SCHF + ["sched_col C", "sched_col D"], "sched_hide 1", "sched_hide 2", "sched_hide 3", "sched_unhide"), ur(SCHF + ["sched_col C"], "sched_hide 1", "sched_unhide", "sched_hide 2", "sched_hide 3")])

# ------------------------------------------------------------------------------------------------------------------------------ zoom
FIT = S(E4)
row("D8-REVIT-CENSUS-0754", "RevitZoomOut2x", "zoom_out", "Zoom Out (2x)", "halves the zoom factor (the view starts at 1; the factor stays a reduced fraction), refused when the result would be below 1/1024, answers the new factor, remembers the old one in the zoom history (and empties the forward part), and is not an undo step",
    "the centre of the view, the animation of the zoom and the reference application's own zoom limits",
    [S("zoom_out"), S("zoom_out", "zoom_out"), S(*["zoom_out"] * 10), S(*["zoom_out"] * 11), S(*["zoom_out"] * 10 + ["zoom_prev", "zoom_out"]), S(FIT, "zoom_fit", "zoom_out"), S(FIT, "zoom_fit", "zoom_out", "zoom_out"),
     S("rect 0 0 3 7", "zoom_fit", "zoom_out"), S("rect 0 0 6 12", "zoom_fit", "zoom_out", "zoom_out", "zoom_out"), S("rect 0 0 6000 12", "zoom_fit", "zoom_out"), S("rect 0 0 6000 12", "zoom_fit", "zoom_out", "zoom_out", "zoom_out", "zoom_out", "zoom_out"),
     S("rect 0 0 2000 1200", "zoom_fit", "zoom_out"), S("rect 0 0 2048 1", "zoom_fit", "zoom_out", "zoom_out"), S("rect 0 0 1000000 2", "zoom_fit"), S("rect 0 0 99999 99999", "zoom_fit", "zoom_out", "zoom_out", "zoom_out", "zoom_out", "zoom_out", "zoom_out"),
     S("zoom_out", "zoom_prev", "zoom_next", "zoom_out"), S("zoom_out", "zoom_prev", "zoom_out", "zoom_next"), S("zoom_out", "undo"), S("line 0 0 1 1", "zoom_out", "undo", "zoom_out"),
     S("zoom_out x"), S("zoom_out 1"), S(" zoom_out"), S("zoom_out "), S("ZOOM_OUT"), S("zoom_out\t"), S("zoom_out\xa0"), S("zoom_out\x00"), S("zoom_out  ")] +
    [ur("line 0 0 1 1", "rect 0 0 3 3", "circle 0 0 1", "line 0 0 2 2", "zoom_out"), ur("line 0 0 1 1", "zoom_out", "rect 0 0 3 3", "circle 0 0 1", "zoom_out")])

row("D8-REVIT-CENSUS-0755", "RevitZoomToFit", "zoom_fit", "Zoom to Fit", "sets the zoom factor to min(1000 / width, 600 / height) of the extent of the visible elements (the extent of a circle or ellipse is its bounding box), as a reduced fraction; refused when nothing is visible or the extent has no width or no height; answers the factor, remembers the old factor in the zoom history (and empties the forward part), and is not an undo step",
    "the margins, the centre of the view, animated zoom and the application's own fit rules",
    [S("rect 0 0 100 100", "zoom_fit"), S("rect 0 0 2000 100", "zoom_fit"), S("rect 0 0 100 2000", "zoom_fit"), S("rect 0 0 1000 600", "zoom_fit"), S("rect 0 0 1001 600", "zoom_fit"), S("rect 0 0 1000 601", "zoom_fit"), S("rect 0 0 1000 599", "zoom_fit"), S("rect 0 0 999 600", "zoom_fit"),
     S("rect 0 0 3 7", "zoom_fit"), S("rect -5 -5 5 5", "zoom_fit"), S("rect -99999 -99999 99999 99999", "zoom_fit"), S("rect 0 0 1 1", "zoom_fit"), S("rect 0 0 6 7", "zoom_fit"), S("rect 0 0 5 6", "zoom_fit"), S("rect 0 0 7 3", "zoom_fit"),
     S("circle 0 0 10", "zoom_fit"), S("circle 50 -50 3", "zoom_fit"), S("ellipse 0 0 10 2", "zoom_fit"), S("ellipse 0 0 2 10", "zoom_fit"), S("ellipse 0 0 2 1", "zoom_fit"), S("ellipse -5 3 7 9", "zoom_fit"), S("line 0 0 100 50", "zoom_fit"), S("line 0 0 0 50", "zoom_fit"), S("line 0 0 50 0", "zoom_fit"),
     S("line 0 0 100 0", "line 0 0 0 100", "zoom_fit"), S(E4, "zoom_fit"), S(E4, "select 1", "hide", "zoom_fit"), S(E4, "select 2", "hide", "zoom_fit"), S(E4, "select 1 2 3 4", "hide", "zoom_fit"), S(E4, "select 2", "temp_isolate", "zoom_fit"),
     S(E4, "select 1", "temp_isolate", "zoom_fit"), S(E4, "select 2", "temp_hide", "zoom_fit"), S(E4, "select 1 2 3", "temp_hide", "zoom_fit"), S(E4, "select 1 2 3 4", "temp_hide", "zoom_fit"), S(E4, "select 1 2 3 4", "cut", "zoom_fit"), S(E4, "select 2", "cut", "zoom_fit"),
     S(E4, "select 2", "cut", "undo", "zoom_fit"), S(E4, "select 1 2 3 4", "cut", "paste 100 100", "zoom_fit"), S(E4, "zoom_fit", "zoom_fit"), S(E4, "zoom_fit", "zoom_out", "zoom_fit", "zoom_prev", "zoom_prev", "zoom_next"),
     S("zoom_fit"), S("rect 0 0 5 5", "select 1", "hide", "zoom_fit"), S(E4, "zoom_fit", "undo", "zoom_fit"),
     S(E4, "zoom_fit x"), S(E4, "zoom_fit 1"), S(E4, " zoom_fit"), S(E4, "zoom_fit "), S(E4, "ZOOM_FIT"), S(E4, "zoom_fit\t"), S(E4, "zoom_fit\xa0"), S(E4, "zoom_fit\x00"), S(E4, "zoom_fit  ")] +
    [ur("line 0 0 1 1", "rect 0 0 3 3", "circle 0 0 1", "line 0 0 2 2", "zoom_fit"), ur("rect 0 0 2 2", "zoom_fit", "circle 0 0 1", "line 0 0 3 3", "zoom_fit")])

row("D8-REVIT-CENSUS-0758", "RevitPreviousPanZoom", "zoom_prev", "Previous Pan/Zoom", "steps back in the zoom history (refused when it is empty): the current zoom factor moves to the forward part and the last remembered factor is restored, answers it, and is not an undo step",
    "the pan part of the history, the history length limit and the application's own view states",
    [S("zoom_out", "zoom_prev"), S("zoom_out", "zoom_out", "zoom_prev"), S("zoom_out", "zoom_out", "zoom_prev", "zoom_prev"), S("zoom_out", "zoom_out", "zoom_prev", "zoom_prev", "zoom_prev"), S("zoom_prev"), S(E4, "zoom_fit", "zoom_out", "zoom_prev", "zoom_prev"),
     S(E4, "zoom_fit", "zoom_out", "zoom_prev", "zoom_fit"), S(E4, "zoom_fit", "zoom_out", "zoom_prev", "zoom_out", "zoom_prev", "zoom_next"), S("zoom_out", "zoom_prev", "zoom_prev"), S("zoom_out", "zoom_prev", "zoom_next", "zoom_prev"),
     S("zoom_out", "line 0 0 1 1", "zoom_prev", "undo", "zoom_prev"), S("zoom_out", "zoom_prev", "undo"), S("zoom_out", "zoom_prev", "redo"),
     S("zoom_out", "zoom_prev x"), S("zoom_out", "zoom_prev 1"), S("zoom_out", " zoom_prev"), S("zoom_out", "zoom_prev "), S("zoom_out", "ZOOM_PREV"), S("zoom_out", "zoom_prev\t"), S("zoom_out", "zoom_prev\xa0"), S("zoom_out", "zoom_prev\x00"), S("zoom_out", "zoom_prev  ")] +
    [ur("line 0 0 1 1", "zoom_out", "rect 0 0 3 3", "circle 0 0 1", "zoom_prev"), ur("zoom_out", "line 0 0 1 1", "circle 0 0 1", "rect 0 0 3 3", "zoom_prev")])

row("D8-REVIT-CENSUS-0759", "RevitNextPanZoom", "zoom_next", "Next Pan/Zoom", "steps forward in the zoom history (refused when the forward part is empty): the current zoom factor moves back and the forward factor is restored, answers it; any new zoom (fit or out) empties the forward part; not an undo step",
    "the pan part of the history, the history length limit and the application's own view states",
    [S("zoom_out", "zoom_prev", "zoom_next"), S("zoom_out", "zoom_out", "zoom_prev", "zoom_prev", "zoom_next"), S("zoom_out", "zoom_out", "zoom_prev", "zoom_prev", "zoom_next", "zoom_next"), S("zoom_out", "zoom_out", "zoom_prev", "zoom_prev", "zoom_next", "zoom_next", "zoom_next"),
     S("zoom_next"), S("zoom_out", "zoom_next"), S("zoom_out", "zoom_prev", "zoom_out", "zoom_next"), S(E4, "zoom_fit", "zoom_prev", "zoom_fit", "zoom_next"), S(E4, "zoom_fit", "zoom_prev", "zoom_next", "zoom_next"),
     S("zoom_out", "zoom_prev", "zoom_next", "zoom_prev", "zoom_next"), S("zoom_out", "zoom_prev", "line 0 0 1 1", "zoom_next", "undo", "zoom_next"),
     S("zoom_out", "zoom_prev", "zoom_next x"), S("zoom_out", "zoom_prev", "zoom_next 1"), S("zoom_out", "zoom_prev", " zoom_next"), S("zoom_out", "zoom_prev", "zoom_next "), S("zoom_out", "zoom_prev", "ZOOM_NEXT"),
     S("zoom_out", "zoom_prev", "zoom_next\t"), S("zoom_out", "zoom_prev", "zoom_next\xa0"), S("zoom_out", "zoom_prev", "zoom_next\x00"), S("zoom_out", "zoom_prev", "zoom_next  ")] +
    [ur("line 0 0 1 1", "zoom_out", "zoom_prev", "rect 0 0 3 3", "zoom_next"), ur(S("zoom_out", "zoom_prev"), "line 0 0 1 1", "circle 0 0 1", "rect 0 0 3 3", "zoom_next")])

# ------------------------------------------------------------------------------------------------------------------------------ U
row("D8-AUTOCAD-CENSUS-0005", "AutocadUndoU", "u", "U", "undoes the latest undo step (the whole-document copy before it comes back, the step moves to the redo list) and answers the step number, refused when there is nothing to undo; the command redo applies it again and is refused when nothing is undone; selections, temporary state, clipboard and zoom are not part of a step",
    "undo marks, the application's own UNDO options (Back, Control, Auto), grouping of commands into one step and the reference application's prompt",
    [S("u"), S("line 0 0 1 1", "u"), S("line 0 0 1 1", "u", "u"), S("line 0 0 1 1", "rect 0 0 3 3", "u"), S("line 0 0 1 1", "rect 0 0 3 3", "u", "u"), S("line 0 0 1 1", "rect 0 0 3 3", "circle 0 0 1", "u", "u", "u", "u"),
     S("line 0 0 1 1", "u", "redo"), S("line 0 0 1 1", "u", "redo", "redo"), S("line 0 0 1 1", "rect 0 0 3 3", "u", "u", "redo", "redo"), S("line 0 0 1 1", "u", "rect 0 0 3 3", "redo"), S("line 0 0 1 1", "u", "rect 0 0 3 3", "u", "u", "redo", "redo"),
     S("redo"), S("line 0 0 1 1", "redo"), S(E4, "select 1 2", "cut", "u", "paste 1 1", "u", "u"), S(E4, "select 1 2", "hide", "u", "select_prev"), S(E4, "model_group 1 2", "u", "model_group 1 2", "ungroup 1", "u", "u", "redo"),
     S("line 0 0 1 1", "zoom_out", "u", "zoom_prev"), S("line 0 0 1 1", "select 1", "temp_hide", "u", "temp_reset"), S(E4, "select 1", "savesel a", "u", "loadsel a"), S("type_dup Default A", "sched_row", "sched_col C", "u", "u", "u", "u"),
     S("line 0 0 1 1", "u 1"), S("line 0 0 1 1", "u x"), S("line 0 0 1 1", " u"), S("line 0 0 1 1", "u "), S("line 0 0 1 1", "U"), S("line 0 0 1 1", "u\t"), S("line 0 0 1 1", "u\xa0"), S("line 0 0 1 1", "u\x00"), S("line 0 0 1 1", "u  "),
     S("line 0 0 1 1", "undo", "u"), S("line 0 0 1 1", "rect 0 0 2 2", "undo", "u", "redo", "redo"), S("line 0 0 1 1", "undo 1"), S("line 0 0 1 1", "redo 1"), S("line 0 0 1 1", "undo", "redo 1")] +
    [ur("line 0 0 1 1", "rect 0 0 3 3", "circle 0 0 1", "line 0 0 2 2", "u"), S("line 0 0 1 1", "rect 0 0 3 3", "circle 0 0 1", "u", "u", "redo", "line 0 0 5 5", "redo", "u", "u", "u", "redo", "redo", "redo"), ur("line 0 0 1 1", "rect 0 0 3 3", "circle 0 0 1", "line 0 0 2 2", "ellipse 0 0 3 4")],
    prog="autocad")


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
        rec = ok and ln.split(" ")[0] not in ("undo", "redo", "u") and len(m.undo) == pu + 1 and len(m.redo) == 0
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
            if o < 256:
                out.append("\\%03o" % o)
            else:
                out.append("".join("\\%03o" % b for b in ch.encode("utf-8")))
        elif ch == "?":
            out.append("\\?")
        else:
            out.append(ch)
    return '"' + "".join(out) + '"'


def self_checks():
    """closed-form relations that must hold in the model itself (an independent cross-check of the oracle against the formulas of the table)"""
    m = O.Model()
    assert m.run("line 1 2 4 6") == (True, "line: element 1 length2 25")
    assert m.run("rect 0 0 -3 4") == (True, "rect: element 2 area 12 perimeter 14")
    assert m.run("circle 0 0 7") == (True, "circle: element 3 area_pi 49")
    assert m.run("ellipse 0 0 3 8") == (True, "ellipse: element 4 area_pi 24 major 8")
    assert m.run("zoom_fit") == (True, "zoom_fit: zoom 75/2"), m.run("zoom_fit")


# ghost selections: the selection still lists elements that an undo removed; the commands act on the live elements only
L1 = "line 0 0 1 1"
L2 = "line 2 2 3 3"
GHOST = {
    "D8-REVIT-CENSUS-0652": [S(L1, "select 1", "undo", "savesel a"), S(L1, L2, "select 1 2", "undo", "savesel a"), S(L1, L2, "select 1 2", "undo", "savesel a", "undo", "redo", "redo"),
                             S(L1, "select 1", "undo", "redo", "savesel a"), S(L1, "select 1", "undo", "select none", "redo", "savesel a")],
    "D8-REVIT-CENSUS-0788": [S(L1, "select 1", "undo", "hide"), S(L1, L2, "select 1 2", "undo", "hide"), S(L1, L2, "select 1 2", "undo", "hide", "undo", "redo"),
                             S(L1, "select 1", "undo", "redo", "hide"), S(L1, "select 1", "undo", "select none", "redo", "hide")],
    "D8-REVIT-CENSUS-0856": [S(L1, "select 1", "undo", "cut"), S(L1, L2, "select 1 2", "undo", "cut"), S(L1, L2, "select 1 2", "undo", "cut", "undo", "redo", "paste 1 1"),
                             S(L1, "select 1", "undo", "redo", "cut"), S(L1, "select 1", "undo", "select none", "redo", "cut")],
    "D8-REVIT-CENSUS-0839": [S(L1, "select 1", "undo", "select none", "redo", "select_prev"), S(L1, L2, "select 1 2", "undo", "select none", "select_prev"),
                             S(L1, L2, "select 1 2", "undo", "select 2", "select_prev"), S(L1, L2, "select 1 2", "undo", "select none", "redo", "select_prev")],
    "D8-REVIT-CENSUS-0653": [S(L1, L2, "select 1 2", "savesel a", "undo", "select none", "loadsel a", "select_prev"), S(L1, "select 1", "undo", "select none", "redo", "loadsel a")],
}
for _r in ROWS:
    _r["cases"] = _r["cases"] + GHOST.get(_r["id"], [])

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
    sid = 3550
    for idx, r in enumerate(ROWS):
        assert r["id"] not in seen
        seen.add(r["id"])
        cases = []
        nsteps = 0
        for lines in r["cases"]:
            enc = list(lines)
            st = run_case(lines)
            nsteps += len(st)
            cases.append("{" + ", ".join('{%s, %d, %s, %s, %d, %d, %d, %d, %d, %d, %d, %d, %s}' % (
                cstr(e), len(e), "true" if s["ok"] else "false", cstr(s["msg"]), len(s["msg"]), pid(s["dump"]), pid(s["prev"]), pid(s["uprev"]), s["u"], s["r"], s["pu"], s["pr"],
                "true" if s["rec"] else "false") for s, e in zip(st, enc)) + "}")
        total_steps += nsteps
        data.append((r, cases))
        stmt = "Dino 8 keeps the %s feature as the command %s of its draft session model: it %s; it takes only the declared arguments and refuses every other call that has a well-formed command name (no padding, no empty word) with a message that starts with the command name, leaving the document and the undo list as they were." % (
            r["name"], r["cmd"], r["effect"])
        split = "D8-%s-SPLITB-%d" % (r["prog"].upper(), sid + idx)
        rows_out.append({"id": r["id"], "test": "extra::FamCensusOneHundredFiftyTwo" + r["test"], "program": r["prog"], "op": "the model command %s: %s" % (r["cmd"], r["effect"]),
                         "statement": stmt, "split_id": split, "rest": r["rest"],
                         "corpus": "fam_censusonehundredfiftytwo_tests.cpp: %d scripted calls of the model command %s and its setup (accepted, refused, undone, redone) replayed against the independent model's texts" % (nsteps, r["cmd"]),
                         "tolerance": {"class": "EXACT", "threshold": "session texts, answer and refusal messages and undo and redo depths compared exactly"},
                         "clauses": CLAUSES,
                         "notes": "P2 census152 2027-01-01: test extra::FamCensusOneHundredFiftyTwo%s in dino8-kernel/tests/extra/fam_censusonehundredfiftytwo_tests.cpp, tables from tools/xo/family_harness/gen_censusonehundredfiftytwo.py (oracle: censusonehundredfiftytwo_oracle.py, a Python model of the draft session commands with a copied-state undo journal, closed-form areas, lengths and zoom fractions); clauses c1, c2, c3 all asserted; narrowed to the model command %s of the draft session model, remainder in open row %s" % (
                             r["test"], r["cmd"], split)})
    h = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredfiftytwo.py - do not edit; regenerate with the script.",
         "// Case tables of the census152 family. Every expected text comes from tools/xo/family_harness/censusonehundredfiftytwo_oracle.py.", "#pragma once", "",
         "#include <vector>", "", '#include "../fam_censusonehundredfiftytwo_types.h"', "", "namespace fam_censusonehundredfiftytwo {", "",
         "inline const std::vector<const char*> k_texts = {"]
    h += ["    %s," % cstr(t) for t in pool]
    h += ["};", "", "inline const std::vector<DocRow> k_doc_rows = {"]
    for r, cases in data:
        h.append("    {%s, {%s}}," % (cstr(r["id"]), ",\n      ".join(cases)))
    h += ["};", "", "}  // namespace fam_censusonehundredfiftytwo", ""]
    open(os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censusonehundredfiftytwo_data.h"), "w").write("\n".join(h))
    t = ["// GENERATED by tools/xo/family_harness/gen_censusonehundredfiftytwo.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each replays only its own row's scripted calls from data/fam_censusonehundredfiftytwo_data.h through fam_censusonehundredfiftytwo_support.h.",
         '#include "data/fam_censusonehundredfiftytwo_data.h"', '#include "fam_censusonehundredfiftytwo_support.h"', '#include "test_registry.h"', ""]
    for r, _ in data:
        t.append("D8_EXTRA_TEST(FamCensusOneHundredFiftyTwo%s) {" % r["test"])
        for c in ("c1", "c2", "c3"):
            t.append("  // clause: %s %s" % (r["id"], c))
            t.append('  fam_censusonehundredfiftytwo::CheckDoc("%s", %d);' % (r["id"], int(c[1])))
        t.append("}")
        t.append("")
    open(os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censusonehundredfiftytwo_tests.cpp"), "w").write("\n".join(t))
    json.dump(rows_out, open(os.path.join(HERE, "censusonehundredfiftytwo_rows.json"), "w"), indent=1)
    print("rows %d, texts %d, cases %d, steps %d" % (len(ROWS), len(pool), sum(len(r["cases"]) for r in ROWS), total_steps))


if __name__ == "__main__":
    main()
