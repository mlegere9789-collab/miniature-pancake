#!/usr/bin/env python3
"""Generator of the census54 family: SketchUp and Archicad command rows with a document-state effect, plus the transformation script rows.

Writes dino8-kernel/tests/extra/data/fam_censusfiftyfour_data.h, fam_censusfiftyfour_tests.cpp and tools/xo/family_harness/censusfiftyfour_rows.json.
The expected texts come only from censusfiftyfour_oracle.py (an independent model written from the command table below).

Command table (written for this family, own words): every command is one line of blank-separated words. Whole numbers have at most 9 digits.
Names are 1 to 32 characters from letters, digits, '_' and '-'. A refused command answers "<command>: <reason>" and changes nothing.
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import censusfiftyfour_oracle as O  # noqa: E402

ROOT = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
E8 = ["create_column 0 0 0 10 0 0 -5 5 5", "create_slab 100 200 300", "create_zone -3 4 9", "create_mesh 7 7 7", "create_polyline 1 1 1", "create_object 2 3 4"]
TAGGED = E8 + ["tag_create Walls", "tag_create Floors", "element_select 1 2", "tag_assign Walls", "element_select 4", "tag_assign Floors"]
SC3 = ["scene_add A", "scene_add B", "scene_add C"]
SC4 = SC3 + ["scene_add D"]
SC5 = SC4 + ["scene_add E"]
ST3 = ["story_add above Roof 2800", "story_add below Cellar 2400", "story_insert 1 Mezz 1500"]   # Cellar, Mezz, Ground, Roof
UNDO_CLAUSE = "after every call the undo and redo depths equal the model's, and for a call that is an undo step the text after one undo is the text from before the call and after one redo the text from after it; a call that is not an undo step leaves both depths as they were"
C1 = "every scripted call that the declared grammar accepts succeeds and leaves the document exactly as the independent model's text says (entities with kind, tag, position, hidden, locked and group, selection, clipboard count, tags, scenes, stories with their elevations, pages)"
C2 = "every other scripted call is refused with exactly the model's message (it starts with the command name), and the document text and the two depths stay as they were"
CLAUSES = [{"id": "c1", "text": C1}, {"id": "c2", "text": C2}, {"id": "c3", "text": UNDO_CLAUSE}]


def S(*lines):
    out = []
    for x in lines:
        out += x if isinstance(x, list) else [x]
    return out


def create_cases(c):
    return [S(c + " 1 2 3"), S(c + " 0 0 0 10 -20 30 999999999 -999999999 0"), S(E8, c + " 4 5 6"), S(c + " -1 -2 -3", "undo", c + " 7 8 9"),
            S(c), S(c + " 1 2"), S(c + " 1 2 3 4"), S(c + " 1 2 x"), S(c + " 1.5 2 3"), S(c + " 1234567890 0 0"), S(c + " -1234567890 0 0"),
            S(c + " - 0 0"), S(c + " 1 2 3", "undo", "undo"), S(c + " 1 2 3", c + " 4 5 6", "undo", c + " 7 8 9", "redo"), S(c + " 1 2 3 4 5 6 7 8"),
            S(c + " 1 2 3", "undo", "redo", "redo"), S("create_wall 1 2 3"), S("create_ 1 2 3"), S("create_edgex 1 2 3"), S("create_edge 1 1 1", "create_face 2 2 2", "create_group 3 3 3", "create_component 4 4 4", "create_slab 5 5 5", "create_mesh 6 6 6", "create_polyline 7 7 7", "create_object 8 8 8", "create_zone 9 9 9", "create_column 1 1 1"), S("create_edge 1 1 1", "create_face 2 2 2", "create_group 3 3 3", "create_component 4 4 4", c + " 5 5 5")]


def delete_cases(c):
    return [S(E8, "element_select 1 3", c), S(E8, c), S(E8, "element_select 2", "lock", "element_select 2 3", c), S(E8, "element_select 2", "lock", c),
            S(E8, "select_all", c), S(E8, "element_select 1 2", "hide", "select_all", c), S(E8, "element_select 1", c, "undo", "redo"),
            S(E8, "element_select 1", c + " 1"), S(E8, "element_select 1 2 3 4 5 6 7 8", c, "create_column 9 9 9"), S(c), S(E8, "element_select 4", c, c),
            S(E8, "element_select 1", c, "undo", "undo", "redo", "redo")]


def flags_cases(c, setup_flag):
    return []


ROWS = []


def row(rid, test, cmd, desc, effect, rest, cases, kind="doc"):
    ROWS.append({"id": rid, "test": test, "cmd": cmd, "desc": desc, "effect": effect, "rest": rest, "cases": cases, "kind": kind})


# ------------------------------------------------------------------------------------------------------------------------------ Archicad
for n, k, nm in [(542, "column", "Columns"), (543, "slab", "Slabs"), (544, "zone", "Zones"), (545, "mesh", "Meshes")]:
    row("D8-ARCHICAD-CENSUS-%04d" % n, "ArchicadCreate" + nm, "create_" + k, "API.Create%s (JSON API) that creates %s elements" % (nm, k),
        "adds, for every x y z triple of whole numbers (9 digits at most), one new %s element with the next free number, the tag Untagged, not hidden, not locked and in no group, in the order given, leaving the selection as it was, in one undo step" % k,
        "the argument and result shapes of the real programming interface, element attributes beyond position, and geometry", create_cases("create_" + k))
row("D8-ARCHICAD-CENSUS-0016", "ArchicadClear", "clear", "Clear (Edit) that deletes the selected elements",
    "removes every selected element that is not locked (locked ones stay and stay selected), leaves the selection holding only the kept ones, and is refused when nothing is selected or every selected element is locked, in one undo step",
    "confirmation prompts, dependent elements and what the reference program removes with an element", delete_cases("clear"))
row("D8-ARCHICAD-CENSUS-0548", "ArchicadDeleteElements", "delete_ids", "API.DeleteElements (JSON API) that deletes elements by identifier",
    "removes the elements whose numbers are listed (a number named twice counts once; locked elements too), takes them out of the selection, and refuses the whole call when a number is missing or not a positive whole number, in one undo step",
    "the interface's request and response format and its error codes",
    [S(E8, "delete_ids 1"), S(E8, "delete_ids 8 2 5"), S(E8, "delete_ids 3 3"), S(E8, "element_select 1 2 3", "delete_ids 2 7"), S(E8, "element_select 3", "lock", "delete_ids 3"),
     S(E8, "delete_ids 9"), S(E8, "delete_ids 1 9"), S(E8, "delete_ids"), S(E8, "delete_ids 0"), S(E8, "delete_ids -1"), S(E8, "delete_ids x"), S(E8, "delete_ids 1", "undo", "redo"),
     S(E8, "delete_ids 1", "create_column 1 1 1"), S(E8, "delete_ids 1 2 3 4 5 6 7 8"), S(E8, "delete_ids 1.5")])
row("D8-ARCHICAD-CENSUS-0549", "ArchicadMoveElements", "move_ids", "API.MoveElements (JSON API) that moves elements by a vector",
    "adds the whole-number vector dx dy dz to the position of every listed element once (a number named twice counts once), and refuses the whole call when a number is missing or an element is locked or the vector or list is malformed, in one undo step",
    "rotation, copies, dependent elements and the reference program's own result format",
    [S(E8, "move_ids 1 2 3 1"), S(E8, "move_ids -5 0 7 2 4 6"), S(E8, "move_ids 0 0 0 1"), S(E8, "move_ids 1 1 1 9"), S(E8, "element_select 2", "lock", "move_ids 1 1 1 1 2"),
     S(E8, "move_ids 1 1 1"), S(E8, "move_ids 1 1 x 1"), S(E8, "move_ids 1 1 1 0"), S(E8, "move_ids 1 1"), S(E8, "move_ids 999999999 0 0 1", "move_ids 999999999 0 0 1"),
     S(E8, "move_ids 1 2 3 1 1"), S(E8, "move_ids 1 2 3 1", "undo", "redo"), S(E8, "move_ids 1.5 0 0 1"), S(E8, "move_ids 1 2 3 4 5")])
row("D8-ARCHICAD-CENSUS-0017", "ArchicadSelectAll", "select_all", "Select All (Edit) that selects all elements in the active view",
    "makes the selection exactly the elements that are not hidden (locked ones included), in ascending number order, and is not an undo step",
    "views, floors, filters and element types of the reference program's active view",
    [S(E8, "select_all"), S(E8, "element_select 1 2", "hide", "select_all"), S("select_all"), S(E8, "select_all", "select_none"), S(E8, "select_all x"),
     S(E8, "select_all", "undo"), S("create_edge 1 1 1", "select_all", "undo"), S(E8, "element_select 3", "lock", "select_all"), S(E8, "element_select 1 2 3 4 5 6 7 8", "hide", "select_all")])
row("D8-ARCHICAD-CENSUS-0550", "ArchicadChangeSelection", "change_selection", "API.ChangeSelectionOfElements (JSON API) that adds or removes elements from the selection",
    "with the word add or remove and a list of element numbers, adds them to or removes them from the selection (removing one that is not selected is fine, a number named twice counts once), keeps it in ascending order, refuses the whole call when a number is missing or the word is neither, and is not an undo step",
    "the interface's request format and response", [S(E8, "change_selection add 1 3"), S(E8, "change_selection add 1 3", "change_selection add 2 3"), S(E8, "element_select 1 2 3", "change_selection remove 2 8"),
     S(E8, "element_select 1 2 3", "change_selection remove 2 4"), S(E8, "change_selection add 9"), S(E8, "change_selection add"), S(E8, "change_selection toggle 1"), S(E8, "change_selection add 0"),
     S(E8, "change_selection add 2 2"), S(E8, "change_selection add 5 1 3"), S(E8, "change_selection remove 1"), S(E8, "element_select 1", "change_selection add 1 9"),
     S(E8, "change_selection", "undo"), S(E8, "change_selection add 1", "undo")])
row("D8-ARCHICAD-CENSUS-0574", "ArchicadElementSelect", "element_select", "ACAPI_Element_Select (Add-On API) that changes the selection",
    "makes the selection exactly the listed element numbers (ascending, a number named twice counts once), refuses the whole call when a number is missing or malformed or the list is empty, and is not an undo step",
    "the add-on programming interface's calling convention and notification of observers", [S(E8, "element_select 3"), S(E8, "element_select 5 2 2"), S(E8, "element_select 1", "element_select 2"), S(E8, "element_select 9"),
     S(E8, "element_select"), S(E8, "element_select 0"), S(E8, "element_select 1 9"), S(E8, "element_select 8 7 6 5 4 3 2 1"), S(E8, "element_select 1", "undo"), S(E8, "element_select 1.5"), S(E8, "element_select 1", "element_select 9")])
row("D8-ARCHICAD-CENSUS-0019", "ArchicadUngroup", "ungroup", "Ungroup (Edit > Grouping) that dissolves a group into its elements",
    "clears the group number of every member of every group that has a selected element, leaving the selection, and is refused when nothing selected is grouped, in one undo step",
    "nested groups, group suspension and the reference program's group editing",
    [S(E8, "element_select 1 2 3", "group", "element_select 1", "ungroup"), S(E8, "element_select 1 2", "group", "element_select 3 4", "group", "element_select 1 3", "ungroup"),
     S(E8, "element_select 1 2", "group", "element_select 3 4", "group", "element_select 1", "ungroup"), S(E8, "ungroup"), S(E8, "element_select 1", "ungroup"), S(E8, "element_select 1 2 3", "group", "element_select 4", "ungroup"),
     S(E8, "element_select 1 2 3", "group", "ungroup x"), S(E8, "element_select 1 2", "group", "ungroup", "undo", "redo"), S(E8, "element_select 1 2", "group", "ungroup", "element_select 2 3", "group")])
row("D8-ARCHICAD-CENSUS-0577", "ArchicadElementTool", "lock", "ACAPI_Element_Tool (Add-On API) that applies tool operations such as group or lock",
    "offers two tool operations on the selection: lock sets the locked flag of every selected element (refused when nothing is selected or all are already locked) and group gives two or more selected unlocked ungrouped elements one new group number (counting up from 1, refused otherwise), each in one undo step",
    "the other tool operations of the interface and its calling convention",
    [S(E8, "element_select 1 2", "lock"), S(E8, "lock"), S(E8, "element_select 1", "lock", "lock"), S(E8, "element_select 1", "lock", "element_select 1 2", "lock"), S(E8, "element_select 1", "lock", "undo", "redo"), S(E8, "element_select 1", "lock x"),
     S(E8, "element_select 1 2", "group"), S(E8, "element_select 1 2", "group", "element_select 3 4", "group"), S(E8, "group"), S(E8, "element_select 1", "group"), S(E8, "element_select 1 2", "lock", "group"),
     S(E8, "element_select 1 2", "group", "element_select 2 3", "group"), S(E8, "element_select 1 2", "group", "ungroup", "group"), S(E8, "element_select 1 2", "group", "undo", "redo"), S(E8, "element_select 1 2", "group x")])
row("D8-ARCHICAD-CENSUS-0584", "ArchicadUndoableCommand", "semicolon-group line", "ACAPI_CallUndoableCommand (Add-On API) that wraps changes as one undo step",
    "runs several commands written on one line, separated by semicolons, as one all-or-nothing group: all succeed and make one undo step (none when none of them is an undo step), or the first refusal undoes the earlier ones, restores the clipboard and answers a message naming the step; undo and redo are not allowed inside a group",
    "the interface's callback form and the names the reference program shows in its history", [
     S("create_column 1 1 1 ; create_slab 2 2 2"), S("create_column 1 1 1 ; create_slab 2 2 2", "undo"), S("create_column 1 1 1 ; create_slab 2 2 2", "undo", "redo"), S(E8, "element_select 1", "create_column 1 1 1 ; delete_ids 99"),
     S(E8, "element_select 1", "copy ; delete_ids 99"), S(E8, "select_all ; select_none"), S(E8, "select_all ; select_none", "undo"), S(E8, "create_column 1 1 1 ; undo"), S(E8, "create_column 1 1 1 ; redo"),
     S(E8, "create_column 1 1 1 ;"), S(E8, "; create_column 1 1 1"), S(E8, "element_select 1 2", "create_column 5 5 5 ; delete ; tag_create A"), S(E8, "element_select 1", "copy ; create_slab 1 1 1 ; paste_in_place"),
     S(E8, "create_column 1 1 1 ; bogus"), S(E8, "create_column 1 1 1 ; create_column 2 2 2 ; create_column 3 3 3", "undo"), S(E8, "element_select 1 2 ; group ; lock", "undo", "redo"), S(E8, "page_add", "create_column 1 1 1 ; create_column 1 1")])
for n, nm, cmd, eff, rest, cs in [
    (21, "CreateStory", "story_add", "with above or below, a name and a height from 1 to 100000 adds a story on top of the others or under them (the new story becomes the active one), refuses a name used before (letter case ignored), a malformed name, a height outside the range and any other word, in one undo step; every story's elevation is the sum of the heights of the stories below it",
     "story levels shown in the reference program's dialogs, offsets and linked elements",
     [S("story_add above Roof 2800"), S("story_add below Cellar 2400"), S(ST3), S("story_add above Roof 100000"), S("story_add above Roof 1"), S("story_add above Roof 0"), S("story_add above Roof 100001"),
      S("story_add above Ground 10"), S("story_add above ground 10"), S("story_add above R_1-b 10"), S("story_add above A,B 10"), S("story_add sideways Roof 10"), S("story_add above Roof"), S("story_add above Roof x"),
      S("story_add above Roof 2800", "undo", "redo"), S("story_add above " + "n" * 32 + " 10"), S("story_add above " + "n" * 33 + " 10"), S("story_add below Cellar 2400", "story_add above Roof 2800", "story_add below Pit 900")]),
    (23, "InsertStory", "story_insert", "with an index from 0 to the number of stories, a name and a height from 1 to 100000 inserts a story at that index (stories from there on move up, the new story becomes the active one) and is refused for an index outside that range, a used name or a bad height, in one undo step",
     "inserted stories' effect on elements and views in the reference program",
     [S("story_insert 0 B 2500"), S("story_insert 1 Top 2500"), S(ST3, "story_insert 1 X 700"), S(ST3, "story_insert 4 Y 800"), S(ST3, "story_insert 5 Z 800"), S("story_insert -1 Q 800"), S("story_insert x Q 800"),
      S("story_insert 0 Ground 800"), S("story_insert 0 Q 0"), S("story_insert 0 a!b 100"), S("story_insert 0 a,b 100"), S("story_insert 0 ground 100"), S(ST3, "story_insert 3 Roof 100"), S("story_insert 0 " + "n" * 33 + " 100"), S("story_insert 0 Q"), S("story_insert 0 Q 100000", "undo", "redo"), S("story_insert 0 Q 1"), S("story_insert 1 Q 1"), S("story_insert 0 Q 100001"), S("story_insert 1 Q 100001"), S(ST3, "story_insert 0 First 600", "story_insert 5 Last 600")]),
    (22, "DeleteStory", "story_delete", "with a story index removes that story (the heights above it come down; the active story follows its story, or the nearest one when it was the removed one) and is refused for the last remaining story or an index outside the list, in one undo step",
     "elements living on a deleted story in the reference program",
     [S("story_delete 0"), S(ST3, "story_delete 0"), S(ST3, "story_delete 3"), S(ST3, "story_delete 1"), S(ST3, "story_switch 3", "story_delete 1"), S(ST3, "story_switch 1", "story_delete 1"), S(ST3, "story_switch 3", "story_delete 3"),
      S(ST3, "story_switch 2", "story_delete 3"), S(ST3, "story_delete 4"), S(ST3, "story_delete -1"), S(ST3, "story_delete x"), S(ST3, "story_delete"), S(ST3, "story_delete 0", "undo", "redo"), S(ST3, "story_switch 0", "story_delete 0")]),
    (20, "GoToStory", "story_switch", "with a story index makes that story the active one, refuses an index outside the list, and is not an undo step",
     "views, windows and the reference program's story navigation", [S(ST3, "story_switch 0"), S(ST3, "story_switch 3"), S(ST3, "story_switch 4"), S(ST3, "story_switch -1"), S(ST3, "story_switch x"), S(ST3, "story_switch"),
      S(ST3, "story_switch 0", "undo"), S(ST3, "story_switch 1", "story_switch 2"), S(ST3, "story_switch 1 2"), S("story_switch 0")]),
]:
    row("D8-ARCHICAD-CENSUS-%04d" % n, "Archicad" + nm, cmd, nm, eff, rest, cs)

# ------------------------------------------------------------------------------------------------------------------------------ SketchUp
row("D8-SKETCHUP-CENSUS-0649", "SketchupDelete", "delete", "Delete (command, SketchUp > Edit menu) that does this: remove the selected entities",
    "removes every selected entity that is not locked (locked ones stay and stay selected), leaves the selection holding only the kept ones, and is refused when nothing is selected or every selected entity is locked, in one undo step",
    "confirmation prompts, hidden children and what the reference program removes with an entity", delete_cases("delete"))
row("D8-SKETCHUP-CENSUS-0023", "SketchupSelectNone", "select_none", "Select None (command, SketchUp > Edit menu) that does this: clear the selection",
    "empties the selection (also when it is already empty) without touching any entity, and is not an undo step",
    "the reference program's selection highlight and inference state",
    [S(E8, "select_all", "select_none"), S(E8, "select_none"), S("select_none"), S(E8, "select_none x"), S(E8, "element_select 1 2", "select_none", "undo"), S(E8, "element_select 1", "delete", "select_none"),
     S(E8, "element_select 1 2", "lock", "select_none", "element_select 2")])
row("D8-SKETCHUP-CENSUS-0515", "SketchupSelectAllUnlocked", "select_all_unlocked", "Select All (LayOut) (command, LayOut > Edit menu) that does this: select every unlocked entity on visible layers",
    "makes the selection exactly the entities that are neither hidden nor locked, in ascending number order, and is not an undo step",
    "layers, pages and the reference program's visible layer rules",
    [S(E8, "select_all_unlocked"), S(E8, "element_select 2 4", "lock", "select_all_unlocked"), S(E8, "element_select 1 2", "hide", "select_all_unlocked"), S(E8, "element_select 1 2", "hide", "element_select 3", "lock", "select_all_unlocked"),
     S("select_all_unlocked"), S(E8, "select_all_unlocked x"), S(E8, "select_all_unlocked", "undo"), S(E8, "element_select 1 2 3 4 5 6 7 8", "lock", "select_all_unlocked")])
row("D8-SKETCHUP-CENSUS-0101", "SketchupSelectSameTag", "select_same_tag", "Select All on Same Tag (command, SketchUp > Select tool) that does this: context menu selection by tag",
    "adds to the selection every entity that is not hidden and whose tag is the tag of some selected entity (the selected ones stay selected, even hidden or locked ones), and is refused when nothing is selected, and is not an undo step",
    "the reference program's tag folders, visibility by tag and the context menu itself",
    [S(TAGGED, "element_select 1", "select_same_tag"), S(TAGGED, "element_select 1 4", "select_same_tag"), S(TAGGED, "element_select 5", "select_same_tag"), S(TAGGED, "element_select 2", "hide", "element_select 1", "select_same_tag"),
     S(TAGGED, "element_select 2", "hide", "select_same_tag"), S(TAGGED, "select_same_tag"), S(TAGGED, "element_select 1", "select_same_tag x"), S(TAGGED, "element_select 1", "select_same_tag", "undo"),
     S(TAGGED, "element_select 3", "select_same_tag"), S(TAGGED, "element_select 1", "tag_assign floors", "select_same_tag"), S("select_same_tag")])
row("D8-SKETCHUP-CENSUS-0648", "SketchupCopy", "copy", "Copy (command, SketchUp > Edit menu) that does this: copy the selection to the clipboard",
    "replaces the clipboard by copies of the selected entities (locked and hidden ones too; the count is what the document text shows) without changing the document, and is refused when nothing is selected, and is not an undo step",
    "the system clipboard, other applications and the clipboard's content formats",
    [S(E8, "element_select 1 2", "copy"), S(E8, "copy"), S(E8, "element_select 1", "copy", "element_select 2 3 4", "copy"), S(E8, "element_select 1 2", "lock", "copy"), S(E8, "element_select 1", "copy", "copy"),
     S(E8, "element_select 1", "copy x"), S(E8, "element_select 1 2", "copy", "undo"), S(E8, "element_select 1 2", "copy", "delete", "copy"), S(E8, "select_all", "copy", "select_none", "copy"), S("copy")])
row("D8-SKETCHUP-CENSUS-0020", "SketchupCut", "cut", "Cut (command, SketchUp > Edit menu) that does this: move the selection to the clipboard",
    "puts copies of the selected entities on the clipboard and removes them, selection emptied, in one undo step, and is refused when nothing is selected or one selected entity is locked",
    "the system clipboard and what the reference program does with locked entities inside groups",
    [S(E8, "element_select 1 4", "cut"), S(E8, "cut"), S(E8, "element_select 1 2", "lock", "cut"), S(E8, "element_select 1 2", "lock", "element_select 2 3", "cut"), S(E8, "element_select 1", "cut", "undo", "redo"), S(E8, "element_select 1", "cut", "paste_in_place"),
     S(E8, "element_select 1", "cut x"), S(E8, "element_select 1", "hide", "cut"), S(E8, "select_all", "cut"), S(E8, "element_select 1", "copy", "element_select 2", "cut", "paste_in_place")])
paste_cases = lambda c, a: [S(E8, "element_select 1 4", "copy", c + a("5 5 5")), S(c + a("1 1 1")), S(E8, "element_select 1", "copy", c + (" 1 2" if a("") else " 1")), S(E8, "element_select 1", "copy", c + a("1 2 x")),
     S(E8, "element_select 1", "copy", c + a("1 0 0"), c + a("1 0 0")), S(E8, "tag_create A", "element_select 1", "tag_assign A", "copy", "tag_delete A", c + a("0 0 0")),
     S(E8, "tag_create A", "element_select 1", "tag_assign A", "copy", c + a("0 0 0")), S(E8, "element_select 1 2", "group", "lock", "copy", c + a("0 0 0")), S(E8, "element_select 1", "hide", "copy", c + a("-3 -2 -1")),
     S(E8, "element_select 1", "copy", c + a("1 1 1"), "undo", "redo"), S(E8, "element_select 1 2", "copy", c + a("2 2 2"), "delete"), S(E8, "element_select 1", "copy", c + a("1234567890 0 0")),
     S(E8, "element_select 3", "copy", c + a("999999999 0 0"), c + a("999999999 0 0"))]
row("D8-SKETCHUP-CENSUS-0021", "SketchupPaste", "paste", "Paste (command, SketchUp > Edit menu) that does this: place the clipboard contents at the cursor",
    "adds a copy of every clipboard entity with the offset dx dy dz added to its position, a new number, its tag if the document still has it (else Untagged), not hidden, not locked and in no group; the copies become the selection; refused for an empty clipboard or a bad offset; one undo step",
    "cursor placement, inference and the reference program's paste preview", paste_cases("paste", lambda x: " " + x))
row("D8-SKETCHUP-CENSUS-0022", "SketchupPasteInPlace", "paste_in_place", "Paste In Place (command, SketchUp > Edit menu) that does this: paste at the same coordinates as the original",
    "adds a copy of every clipboard entity at its original position, with a new number, its tag if the document still has it (else Untagged), not hidden, not locked and in no group; the copies become the selection; refused for an empty clipboard or any argument; one undo step",
    "the reference program's placement of pasted groups and components inside other contexts",
    [S(E8, "element_select 1 4", "copy", "paste_in_place"), S("paste_in_place"), S(E8, "element_select 1", "copy", "paste_in_place 1"), S(E8, "element_select 1", "copy", "paste_in_place", "paste_in_place"),
     S(E8, "tag_create A", "element_select 1", "tag_assign A", "copy", "tag_delete A", "paste_in_place"), S(E8, "tag_create A", "element_select 1", "tag_assign A", "copy", "paste_in_place"),
     S(E8, "element_select 1 2", "group", "lock", "copy", "paste_in_place"), S(E8, "element_select 1", "hide", "copy", "paste_in_place"), S(E8, "element_select 1", "copy", "paste_in_place", "undo", "redo"),
     S(E8, "element_select 1 2", "copy", "delete", "paste_in_place"), S(E8, "element_select 1", "cut", "paste_in_place", "paste_in_place")])
row("D8-SKETCHUP-CENSUS-0024", "SketchupUnhideSelected", "unhide_selected", "Unhide Selected (command, SketchUp > Edit menu) that does this: reveal hidden items that are selected",
    "clears the hidden flag of the selected entities that have it, leaving the selection, and is refused when nothing is selected or no selected entity is hidden, in one undo step; the companion command hide sets the flag on the selection (refused when nothing is selected or all are hidden already)",
    "the reference program's hidden geometry display and soft or smooth edges",
    [S(E8, "element_select 1 2", "hide", "unhide_selected"), S(E8, "element_select 1 2 3", "hide", "element_select 2", "unhide_selected"), S(E8, "element_select 1 2", "hide", "element_select 3 2", "unhide_selected"), S(E8, "unhide_selected"), S(E8, "element_select 1", "unhide_selected"),
     S(E8, "element_select 1", "unhide_selected x"), S(E8, "element_select 1 2", "hide", "unhide_selected", "undo", "redo"), S(E8, "hide"), S(E8, "element_select 1", "hide", "hide"), S(E8, "element_select 1", "hide", "element_select 1 2", "hide"),
     S(E8, "element_select 1", "hide x"), S(E8, "element_select 1 2", "hide", "undo", "redo")])
row("D8-SKETCHUP-CENSUS-0026", "SketchupUnhideAll", "unhide_all", "Unhide All (command, SketchUp > Edit menu) that does this: reveal every hidden item in context",
    "clears the hidden flag of every entity, refuses when none is hidden, leaves the selection, in one undo step",
    "hidden items inside other contexts and the reference program's unhide of geometry and guides",
    [S(E8, "element_select 1 2", "hide", "unhide_all"), S(E8, "unhide_all"), S(E8, "element_select 1 2 3 4 5 6 7 8", "hide", "unhide_all"), S(E8, "element_select 1", "hide", "unhide_all x"), S(E8, "element_select 1", "hide", "unhide_all", "unhide_all"),
     S(E8, "element_select 1 2", "hide", "unhide_all", "undo", "redo"), S(E8, "element_select 1", "hide", "element_select 5", "hide", "select_all", "unhide_all", "select_all")])
row("D8-SKETCHUP-CENSUS-0027", "SketchupUnlockSelected", "unlock_selected", "Unlock Selected (command, SketchUp > Edit menu) that does this: release the lock on selected items",
    "clears the locked flag of the selected entities that have it, leaving the selection, and is refused when nothing is selected or no selected entity is locked, in one undo step",
    "locked groups inside other contexts and the reference program's lock appearance",
    [S(E8, "element_select 1 2", "lock", "unlock_selected"), S(E8, "element_select 1 2", "lock", "element_select 2 3", "unlock_selected"), S(E8, "unlock_selected"), S(E8, "element_select 1", "unlock_selected"), S(E8, "element_select 1", "lock", "unlock_selected x"),
     S(E8, "element_select 1 2", "lock", "unlock_selected", "undo", "redo"), S(E8, "element_select 1 2", "lock", "element_select 3", "unlock_selected")])
row("D8-SKETCHUP-CENSUS-0028", "SketchupUnlockAll", "unlock_all", "Unlock All (command, SketchUp > Edit menu) that does this: release every lock in context",
    "clears the locked flag of every entity, refuses when none is locked, leaves the selection, in one undo step",
    "locks inside other contexts in the reference program", [S(E8, "element_select 1 2", "lock", "unlock_all"), S(E8, "unlock_all"), S(E8, "element_select 1 2 3 4 5 6 7 8", "lock", "unlock_all"), S(E8, "element_select 1", "lock", "unlock_all x"), S(E8, "element_select 1", "lock", "unlock_all", "unlock_all"),
     S(E8, "element_select 1 2", "lock", "unlock_all", "undo", "redo")])
row("D8-SKETCHUP-CENSUS-0410", "SketchupAddTag", "tag_create", "Add Tag (command, SketchUp > Tags panel) that does this: create a new tag",
    "appends a tag with the given name (1 to 32 letters, digits, '_' or '-', kept in the spelling given) to the tag list, refuses a name already in the list (letter case ignored, Untagged included), a malformed name and a wrong number of words, in one undo step",
    "tag colour, visibility, folders and the reference program's naming rules",
    [S("tag_create Walls"), S("tag_create Walls", "tag_create Floors"), S("tag_create Walls", "tag_create walls"), S("tag_create untagged"), S("tag_create " + "a" * 32), S("tag_create " + "a" * 33), S("tag_create a_b-c9"), S("tag_create a b"), S("tag_create a!"),
     S("tag_create"), S("tag_create A,B"), S("tag_create Walls", "undo", "redo"), S("tag_create Walls", "undo", "tag_create Floors", "redo"), S("tag_create Zz", "tag_create zZ")])
row("D8-SKETCHUP-CENSUS-0414", "SketchupDeleteTag", "tag_delete", "Tags Delete Tag (command, SketchUp > Tags panel) that does this: delete the selected tags",
    "removes the named tags (letter case ignored) from the tag list and moves every entity that carried one to Untagged; the whole call is refused when a name is unknown or is Untagged or none is given; the companion command tag_assign gives the selected entities a tag (refused for an unknown tag or an empty selection); one undo step each",
    "which tags are 'selected' in the reference program's panel and its prompt about contents",
    [S(TAGGED, "tag_delete Walls"), S(TAGGED, "tag_delete walls FLOORS"), S(TAGGED, "tag_delete Walls nope"), S(TAGGED, "tag_delete Untagged"), S(TAGGED, "tag_delete"), S(TAGGED, "tag_delete Walls", "undo", "redo"), S(TAGGED, "tag_delete Walls walls"),
     S(TAGGED, "tag_assign Nope"), S(TAGGED, "select_none", "tag_assign Walls"), S(TAGGED, "element_select 5 6", "tag_assign floors"), S(TAGGED, "element_select 5", "tag_assign"), S(TAGGED, "element_select 5", "tag_assign Walls Floors"),
     S(TAGGED, "element_select 5", "tag_assign Walls", "undo", "redo"), S(TAGGED, "element_select 1", "tag_assign Untagged")])
row("D8-SKETCHUP-CENSUS-0413", "SketchupPurgeUnusedTags", "tag_purge_unused", "Tags Purge Unused (command, SketchUp > Tags panel) that does this: delete tags not used",
    "removes every tag (Untagged never) that no entity carries, keeping the order of the others, refuses when there is none to remove or an argument is given, in one undo step",
    "the reference program's unused-tag purge of tags used only inside nested definitions",
    [S(TAGGED, "tag_create Spare", "tag_purge_unused"), S(TAGGED, "tag_purge_unused"), S("tag_purge_unused"), S("tag_create A", "tag_create B", "tag_create C", "tag_purge_unused"), S(E8, "tag_create A", "tag_create B", "element_select 1", "tag_assign B", "tag_purge_unused"),
     S(E8, "tag_create A", "element_select 1", "tag_assign A", "delete_ids 1", "tag_purge_unused"), S("tag_create A", "tag_purge_unused x"), S("tag_create A", "tag_purge_unused", "undo", "redo"),
     S(E8, "tag_create A", "element_select 1", "tag_assign A", "tag_create B", "tag_create C", "element_select 2", "tag_assign C", "tag_purge_unused")])
row("D8-SKETCHUP-CENSUS-0037", "SketchupDeleteScene", "scene_delete", "Delete Scene (command, SketchUp > View menu) that does this: remove the current scene",
    "removes the current scene from the ordered scene list, after which the current one is the scene that took its place (the last one when the removed scene was last, none when the list is empty), refuses when there is no scene or an argument, in one undo step",
    "scene thumbnails, saved camera and style properties and tabs of the reference program",
    [S(SC3, "scene_delete"), S(SC3, "scene_prev", "scene_delete"), S(SC3, "scene_prev", "scene_prev", "scene_delete"), S("scene_add A", "scene_delete"), S("scene_delete"), S(SC3, "scene_delete x"),
     S(SC3, "scene_delete", "scene_delete", "scene_delete", "scene_delete"), S(SC3, "scene_prev", "scene_delete", "undo", "redo"), S(SC3, "scene_delete", "scene_add D"), S("scene_add"), S("scene_add a b"), S("scene_add a!"), S("scene_add A", "scene_add A"), S(SC3, "scene_add a"), S(SC3, "scene_add c"), S("scene_add " + "s" * 32), S("scene_add " + "s" * 33), S("scene_add A-b_9")])
row("D8-SKETCHUP-CENSUS-0394", "SketchupRemoveScene", "scene_remove", "Remove Scene (command, SketchUp > Scenes panel) that does this: delete a scene in the panel",
    "removes the scene with the given name (letter case ignored), keeping the current scene on the same scene, or on the scene that takes the removed place when it was the current one (none when the list becomes empty), refuses an unknown name or a wrong number of words, in one undo step",
    "the panel itself, the scene thumbnails and animation order of the reference program",
    [S(SC3, "scene_remove A"), S(SC3, "scene_remove B"), S(SC3, "scene_remove C"), S(SC3, "scene_remove b"), S(SC3, "scene_prev", "scene_remove A"), S(SC3, "scene_prev", "scene_remove C"), S(SC3, "scene_prev", "scene_remove B"),
     S(SC3, "scene_remove D"), S(SC3, "scene_remove"), S(SC3, "scene_remove A B"), S("scene_add A", "scene_remove A"), S(SC3, "scene_remove A", "undo", "redo"), S(SC3, "scene_prev", "scene_prev", "scene_remove B"),
     S(SC4, "scene_prev", "scene_remove C"), S(SC4, "scene_prev", "scene_remove B"), S(SC4, "scene_prev", "scene_prev", "scene_remove B"), S(SC4, "scene_prev", "scene_prev", "scene_remove C"), S(SC4, "scene_prev", "scene_prev", "scene_prev", "scene_remove A"),
     S(SC4, "scene_remove A"), S(SC4, "scene_remove D"), S(SC4, "scene_remove B"), S(SC5, "scene_prev", "scene_prev", "scene_remove C"), S(SC5, "scene_prev", "scene_prev", "scene_prev", "scene_remove C"), S(SC5, "scene_prev", "scene_remove D"),
     S("scene_add A", "scene_add B", "scene_remove A"), S("scene_add A", "scene_add B", "scene_remove B"), S("scene_add A", "scene_add B", "scene_prev", "scene_remove A"), S("scene_add A", "scene_add B", "scene_prev", "scene_remove B"),
     S(SC3, "scene_remove A", "scene_remove C"), S(SC4, "scene_prev", "scene_prev", "scene_remove A", "scene_remove D"), S(SC4, "scene_prev", "scene_remove C", "undo", "redo")])
row("D8-SKETCHUP-CENSUS-0395", "SketchupMoveSceneUp", "scene_move_up", "Move Scene Up (command, SketchUp > Scenes panel) that does this: reorder scene earlier",
    "swaps the named scene (letter case ignored) with the one before it, the current scene staying on the same scene, refuses the first scene, an unknown name or a wrong number of words, in one undo step",
    "the panel's drag handling and the animation effect of the order in the reference program",
    [S(SC3, "scene_move_up B"), S(SC3, "scene_move_up C"), S(SC3, "scene_move_up A"), S(SC3, "scene_prev", "scene_move_up B"), S(SC3, "scene_prev", "scene_move_up C"), S(SC3, "scene_prev", "scene_prev", "scene_move_up B"),
     S(SC3, "scene_move_up b"), S(SC3, "scene_move_up D"), S(SC3, "scene_move_up"), S(SC3, "scene_move_up B C"), S(SC3, "scene_move_up C", "scene_move_up C"), S(SC3, "scene_move_up B", "undo", "redo"), S("scene_move_up A")])
row("D8-SKETCHUP-CENSUS-0396", "SketchupMoveSceneDown", "scene_move_down", "Move Scene Down (command, SketchUp > Scenes panel) that does this: reorder scene later",
    "swaps the named scene (letter case ignored) with the one after it, the current scene staying on the same scene, refuses the last scene, an unknown name or a wrong number of words, in one undo step",
    "the panel's drag handling and the animation effect of the order in the reference program",
    [S(SC3, "scene_move_down A"), S(SC3, "scene_move_down B"), S(SC3, "scene_move_down C"), S(SC3, "scene_prev", "scene_move_down B"), S(SC3, "scene_prev", "scene_move_down A"), S(SC3, "scene_prev", "scene_prev", "scene_move_down B"),
     S(SC3, "scene_move_down a"), S(SC3, "scene_move_down D"), S(SC3, "scene_move_down"), S(SC3, "scene_move_down A B"), S(SC3, "scene_move_down A", "scene_move_down A"), S(SC3, "scene_move_down A", "undo", "redo"), S("scene_move_down A")])
for n, nm, cmd, d, eff, cs in [
    (38, "PreviousScene", "scene_prev", -1, "moves the current scene one place towards the start of the scene list, refuses when there is no scene or the current one is the first or an argument is given, and is not an undo step",
     [S(SC3, "scene_prev"), S(SC3, "scene_prev", "scene_prev"), S(SC3, "scene_prev", "scene_prev", "scene_prev"), S("scene_prev"), S("scene_add A", "scene_prev"), S(SC3, "scene_prev x"), S(SC3, "scene_prev", "undo"), S(SC3, "scene_prev", "scene_delete", "scene_prev")]),
    (39, "NextScene", "scene_next", 1, "moves the current scene one place towards the end of the scene list, refuses when there is no scene or the current one is the last or an argument is given, and is not an undo step",
     [S(SC3, "scene_next"), S(SC3, "scene_prev", "scene_next"), S(SC3, "scene_prev", "scene_prev", "scene_next", "scene_next"), S("scene_next"), S("scene_add A", "scene_next"), S(SC3, "scene_prev", "scene_next x"), S(SC3, "scene_prev", "scene_next", "undo"),
      S(SC3, "scene_prev", "scene_prev", "scene_next", "scene_delete", "scene_next")]),
]:
    row("D8-SKETCHUP-CENSUS-%04d" % n, "Sketchup" + nm, cmd, nm, eff, "camera transition, animation playback and the reference program's wrap-around setting", cs)
row("D8-SKETCHUP-CENSUS-0537", "SketchupAddPage", "page_add", "Add Page (command, LayOut > Page menu) that does this: append a new page",
    "appends an empty page named Page followed by a running count (the count of pages ever added plus the first page, so a name is never reused), makes it the current page, refuses an argument, in one undo step",
    "paper size, template, margins and page content of the reference program",
    [S("page_add"), S("page_add", "page_add"), S("page_add", "page_delete", "page_add"), S("page_add x"), S("page_add", "undo", "page_add"), S("page_add", "undo", "redo"), S("page_add", "page_prev", "page_add"), S("page_item_add", "page_add", "page_item_add", "page_item_add")])
row("D8-SKETCHUP-CENSUS-0538", "SketchupDeletePage", "page_delete", "Delete Page (command, LayOut > Page menu) that does this: remove the current page",
    "removes the current page (the one that takes its place becomes current, the last when it was last), refuses to remove the last remaining page or an argument, in one undo step",
    "the reference program's confirmation, shared layers and page content removal",
    [S("page_delete"), S("page_add", "page_delete"), S("page_add", "page_add", "page_prev", "page_delete"), S("page_add", "page_add", "page_prev", "page_prev", "page_delete"), S("page_add", "page_delete x"), S("page_add", "page_delete", "undo", "redo"),
     S("page_add", "page_add", "page_delete", "page_delete", "page_delete"), S("page_add", "page_item_add", "page_delete")])
row("D8-SKETCHUP-CENSUS-0539", "SketchupDuplicatePage", "page_duplicate", "Duplicate Page (command, LayOut > Page menu) that does this: copy the current page and its contents",
    "inserts after the current page a copy with the same item count and the name of the current page followed by _copy, makes the copy current, refuses an argument, in one undo step; the companion command page_item_add adds one item to the current page",
    "page content objects, links and the reference program's naming of copies",
    [S("page_duplicate"), S("page_item_add", "page_item_add", "page_duplicate"), S("page_add", "page_prev", "page_item_add", "page_duplicate"), S("page_duplicate", "page_duplicate"), S("page_duplicate x"), S("page_duplicate", "undo", "redo"),
     S("page_item_add x"), S("page_item_add", "undo", "redo"), S("page_add", "page_item_add", "page_prev", "page_duplicate", "page_item_add")])
for n, nm, cmd, eff, cs in [
    (540, "NextPage", "page_next", "makes the page after the current one current, refuses on the last page or an argument, and is not an undo step",
     [S("page_next"), S("page_add", "page_prev", "page_next"), S("page_add", "page_add", "page_prev", "page_prev", "page_next", "page_next"), S("page_add", "page_prev", "page_next x"), S("page_add", "page_prev", "page_next", "undo"), S("page_add", "page_add", "page_next")]),
    (541, "PreviousPage", "page_prev", "makes the page before the current one current, refuses on the first page or an argument, and is not an undo step",
     [S("page_prev"), S("page_add", "page_prev"), S("page_add", "page_add", "page_prev", "page_prev"), S("page_add", "page_add", "page_prev", "page_prev", "page_prev"), S("page_add", "page_prev x"), S("page_add", "page_prev", "undo")]),
]:
    row("D8-SKETCHUP-CENSUS-%04d" % n, "Sketchup" + nm, cmd, nm, eff, "the reference program's page navigation and view update", cs)
row("D8-SKETCHUP-CENSUS-0513", "SketchupUndo", "undo", "Undo (LayOut) (command, LayOut > Edit menu) that does this: reverse the last operation",
    "takes the document back to the state before the newest recorded step (entities, selection, tags, scenes, stories and pages as they were; the clipboard is kept), the step moves to the redo list, and it is refused when nothing is recorded or an argument is given; selection, clipboard and navigation commands are never recorded; a group of commands is one step",
    "the reference program's history labels, memory limit and per-document history",
    [S("undo"), S("create_column 1 1 1", "undo"), S("create_column 1 1 1", "create_slab 2 2 2", "undo"), S("create_column 1 1 1", "create_slab 2 2 2", "undo", "undo"), S("create_column 1 1 1", "undo", "undo"),
     S(E8, "element_select 1", "delete", "undo"), S(E8, "element_select 1", "copy", "delete", "undo"), S(E8, "element_select 1", "undo"), S("create_column 1 1 1", "undo x"), S("create_column 1 1 1 ; create_slab 2 2 2", "undo"),
     S(E8, "undo", "undo", "undo", "undo"), S("scene_add A", "page_add", "story_add above R 1000", "undo", "undo", "undo"), S("create_column 1 1 1", "select_all", "scene_prev", "undo"), S("create_column 1 1 1", "undo", "create_slab 1 1 1", "undo")])
row("D8-SKETCHUP-CENSUS-0514", "SketchupRedo", "redo", "Redo (LayOut) (command, LayOut > Edit menu) that does this: reapply an undone operation",
    "puts back the newest undone step (the document returns to the state after it) and moves it to the undo list, refuses when nothing was undone or an argument is given; a new recorded command empties the redo list",
    "the reference program's redo after saving and its history limit",
    [S("redo"), S("create_column 1 1 1", "undo", "redo"), S("create_column 1 1 1", "create_slab 2 2 2", "undo", "undo", "redo"), S("create_column 1 1 1", "create_slab 2 2 2", "undo", "undo", "redo", "redo"), S("create_column 1 1 1", "undo", "redo", "redo"),
     S("create_column 1 1 1", "undo", "create_slab 2 2 2", "redo"), S("create_column 1 1 1", "undo", "select_all", "redo"), S("create_column 1 1 1", "undo", "redo x"), S("create_column 1 1 1 ; create_slab 2 2 2", "undo", "redo"),
     S("create_column 1 1 1", "undo", "scene_add A", "redo"), S(E8, "element_select 1", "delete", "undo", "redo", "undo", "redo")])

# ------------------------------------------------------------------------------------------------------------------------------ transformation script rows
PROBES = [[0.0, 0.0, 0.0], [1.0, 2.0, 3.0], [-4.5, 0.25, 7.0]]


def gdl_cases(cmd, good, bad):
    cs = [[cmd + " " + g] for g in good] + [[cmd + " " + b] for b in bad]
    return cs


MIX = [["addx 1", "rotz 90"], ["rotz 90", "addx 1"], ["mulx 2", "addy 3"], ["addy 3", "mulx 2"], ["rotx 30", "roty 45", "rotz 60"], ["addz 5", "mul2 2 3", "rot2 90"]]
ANG = ["0", "90", "-90", "30", "180", "360", "725", "45.5", "1e2"]
GDL = [
    ("D8-ARCHICAD-CENSUS-0400", "GdlAddX", "addx", "ADDX (GDL Transformations) that translates along X", "pushes a step that adds the given number to the x coordinate of a point",
     [[ "addx 5"], ["addx -2.5"], ["addx 0"], ["addx 1e3"], ["addx 1", "addx 2"], ["addx"], ["addx 1 2"], ["addx abc"], ["addx 1e999"], ["addx nan"], ["addx 0x10"]] + MIX[:2]),
    ("D8-ARCHICAD-CENSUS-0401", "GdlAddY", "addy", "ADDY (GDL Transformations) that translates along Y", "pushes a step that adds the given number to the y coordinate of a point",
     [["addy 5"], ["addy -2.5"], ["addy 1", "addy 2"], ["addy"], ["addy 1 2"], ["addy abc"]] + MIX[2:4]),
    ("D8-ARCHICAD-CENSUS-0402", "GdlAddZ", "addz", "ADDZ (GDL Transformations) that translates along Z", "pushes a step that adds the given number to the z coordinate of a point",
     [["addz 5"], ["addz -2.5"], ["addz 1", "addz 2"], ["addz"], ["addz 1 2"], ["addz abc"]] + MIX[5:6]),
    ("D8-ARCHICAD-CENSUS-0403", "GdlAdd2", "add2", "ADD2 (GDL Transformations) that translates in 2D", "pushes a step that adds the two given numbers to x and y of a point and leaves z",
     [["add2 5 -3"], ["add2 0 0"], ["add2 1 2", "add2 3 4"], ["add2 1"], ["add2 1 2 3"], ["add2"], ["add2 1 b"], ["add2 1.5 2.5", "rotz 90"], ["rotz 90", "add2 1.5 2.5"]]),
    ("D8-ARCHICAD-CENSUS-0404", "GdlMulX", "mulx", "MULX (GDL Transformations) that scales along X", "pushes a step that multiplies the x coordinate of a point by the given non-zero number",
     [["mulx 2"], ["mulx -1"], ["mulx 0.5"], ["mulx 2", "mulx 3"], ["mulx 0"], ["mulx"], ["mulx 1 2"], ["mulx q"], ["mulx 0.0"], ["mulx -0"]] + MIX[2:4]),
    ("D8-ARCHICAD-CENSUS-0405", "GdlMulY", "muly", "MULY (GDL Transformations) that scales along Y", "pushes a step that multiplies the y coordinate of a point by the given non-zero number",
     [["muly 2"], ["muly -1"], ["muly 0.5", "muly 4"], ["muly 0"], ["muly"], ["muly 1 2"], ["muly q"], ["muly 3", "addy 1"], ["addy 1", "muly 3"]]),
    ("D8-ARCHICAD-CENSUS-0406", "GdlMulZ", "mulz", "MULZ (GDL Transformations) that scales along Z", "pushes a step that multiplies the z coordinate of a point by the given non-zero number",
     [["mulz 2"], ["mulz -1"], ["mulz 0.5", "mulz 4"], ["mulz 0"], ["mulz"], ["mulz 1 2"], ["mulz q"], ["mulz 3", "addz 1"], ["addz 1", "mulz 3"]]),
    ("D8-ARCHICAD-CENSUS-0407", "GdlMul2", "mul2", "MUL2 (GDL Transformations) that scales in 2D", "pushes a step that multiplies x and y of a point by the two given non-zero numbers and leaves z",
     [["mul2 2 3"], ["mul2 -1 1"], ["mul2 2 0"], ["mul2 0 2"], ["mul2 2"], ["mul2 1 2 3"], ["mul2"], ["mul2 x 2"], ["mul2 2 3", "mul2 0.5 0.25"], ["add2 1 1", "mul2 2 3"], ["mul2 2 3", "add2 1 1"]]),
    ("D8-ARCHICAD-CENSUS-0408", "GdlRotX", "rotx", "ROTX (GDL Transformations) that rotates about X axis", "pushes a step that turns a point about the x axis by the given angle in degrees, counter-clockwise looking against the axis (y towards z)",
     [["rotx " + a] for a in ANG] + [["rotx"], ["rotx 1 2"], ["rotx z"], ["rotx 30", "rotx 60"], ["rotx 30", "roty 45", "rotz 60"], ["addz 5", "rotx 90"], ["rotx 90", "addz 5"]]),
    ("D8-ARCHICAD-CENSUS-0409", "GdlRotY", "roty", "ROTY (GDL Transformations) that rotates about Y axis", "pushes a step that turns a point about the y axis by the given angle in degrees, counter-clockwise looking against the axis (z towards x)",
     [["roty " + a] for a in ANG] + [["roty"], ["roty 1 2"], ["roty z"], ["roty 30", "roty 60"], ["addx 5", "roty 90"], ["roty 90", "addx 5"]]),
    ("D8-ARCHICAD-CENSUS-0410", "GdlRotZ", "rotz", "ROTZ (GDL Transformations) that rotates about Z axis", "pushes a step that turns a point about the z axis by the given angle in degrees, counter-clockwise looking against the axis (x towards y)",
     [["rotz " + a] for a in ANG] + [["rotz"], ["rotz 1 2"], ["rotz z"], ["rotz 30", "rotz 60"]] + MIX[:2]),
    ("D8-ARCHICAD-CENSUS-0411", "GdlRot2", "rot2", "ROT2 (GDL Transformations) that rotates in 2D", "pushes a step that turns x and y of a point about the origin by the given angle in degrees, counter-clockwise, leaving z",
     [["rot2 " + a] for a in ANG] + [["rot2"], ["rot2 1 2"], ["rot2 z"], ["rot2 30", "rot2 60"], ["add2 1 0", "rot2 90"], ["rot2 90", "add2 1 0"]]),
    ("D8-ARCHICAD-CENSUS-0412", "GdlXform", "xform", "XFORM (GDL Transformations) that applies a full transformation matrix", "pushes a step given by twelve numbers m11 m12 m13 t1 m21 m22 m23 t2 m31 m32 m33 t3 (row by row, the last of each row is the translation) that takes a point p to M p + t",
     [["xform 1 0 0 0 0 1 0 0 0 0 1 0"], ["xform 2 0 0 1 0 3 0 2 0 0 4 3"], ["xform 1 2 3 4 5 6 7 8 9 10 11 12"], ["xform 0 -1 0 0 1 0 0 0 0 0 1 0"], ["xform 1 0 0 0 0 1 0 0 0 0 0 0"],
      ["xform 1 2 3"], ["xform 1 0 0 0 0 1 0 0 0 0 1 0 0"], ["xform"], ["xform 1 0 0 0 0 1 0 0 0 0 1 x"], ["xform 1 1 0 0 0 1 0 0 0 0 1 0", "addx 1"], ["addx 1", "xform 1 1 0 0 0 1 0 0 0 0 1 0"]]),
    ("D8-ARCHICAD-CENSUS-0413", "GdlNtr", "ntr", "NTR (GDL Transformations) that returns the number of active transformations", "answers the number of active steps as decimal text (0 when none), counting every accepted push and not the refused ones, and drops the newest n steps with del n (refused for a count of zero, a fraction or more than are active); at most 64 steps can be active",
     [["ntr"], [""], ["   "], ["addx 1", ""], ["addx 1", "ntr"], ["addx 1", "rotz 5", "mul2 2 2", "ntr"], ["addx 1", "mulx 0", "ntr"], ["addx 1", "addx abc", "ntr"], ["ntr 1"], ["addx 1", "addy 1", "addz 1", "del 2", "ntr"], ["addx 1", "del 1", "ntr"], ["del 1"], ["addx 1", "del 0"],
      ["addx 1", "del 2"], ["addx 1", "del 1.5"], ["addx 1", "del"], ["addx 1", "del 1 1"], ["addx 1", "del x"], ["addx 1", "del 1", "del 1"], ["addx 1", "addy 2", "del 1", "addz 3", "ntr"]] + [["addx 1"] * 64 + ["ntr"], ["addx 1"] * 65 + ["ntr"], ["addx 1"] * 64 + ["del 1", "addy 1", "ntr"]]),
]
# One pair of unlike steps per command that does not commute with its partner, listed in both orders, so that swapping the two operands of the
# composition changes the answer (checked here with the independent oracle, not assumed).
PAIR_OWN = {"addx": "addx 2", "addy": "addy 3", "addz": "addz 4", "add2": "add2 1 2", "mulx": "mulx 2", "muly": "muly 3", "mulz": "mulz 2", "mul2": "mul2 2 3",
            "rotx": "rotx 30", "roty": "roty 45", "rotz": "rotz 60", "rot2": "rot2 30", "xform": "xform 1 1 0 0 0 1 0 0 0 0 1 0"}
PAIR_PARTNER = {"addx": "rotz 90", "addy": "rotz 90", "addz": "rotx 90", "add2": "rotz 90", "mulx": "rotz 90", "muly": "rotz 90", "mulz": "rotx 90", "mul2": "rot2 90",
                "rotx": "roty 45", "roty": "rotz 60", "rotz": "rotx 30", "rot2": "mulx 2", "xform": "addy 1"}


# The accepted line of every command that shares one branch of the interpreter with this command, so that the branch's own word test is pinned too.
_ADD, _MUL, _ROT = ["addx 2", "addy 3", "addz 4"], ["mulx 2", "muly 3", "mulz 2"], ["rotx 30", "roty 45", "rotz 60", "rot2 30"]
SIBLINGS = {"addx": _ADD, "addy": _ADD, "addz": _ADD, "mulx": _MUL, "muly": _MUL, "mulz": _MUL, "rotx": _ROT, "roty": _ROT, "rotz": _ROT, "rot2": _ROT}


def unlike_pairs(cmd):
    if cmd == "ntr":
        return [p + ["ntr"] for p in unlike_pairs("addx")]
    if cmd not in PAIR_OWN:
        return []
    a, b = PAIR_OWN[cmd], PAIR_PARTNER[cmd]
    s1, s2 = O.Stack(), O.Stack()
    for ln in (a, b):
        assert s1.run(ln)[0]
    for ln in (b, a):
        assert s2.run(ln)[0]
    assert max(abs(s1.mats[-1][i][j] - s2.mats[-1][i][j]) for i in range(4) for j in range(4)) > 0.1, (a, b)
    return [[a, b], [b, a]]


# Words of the number grammar every command shares: accepted words use every character of the grammar (digits 0 and 9 included, both exponent letters, both signs,
# the point), refused words are ones that the C library's number reader alone would take (hexadecimal, infinities, not a number), ones it reads only in part, and
# the neighbours of the accepted character ranges. A third, general composition: two steps of full 3 by 4 matrices after the command's own step, so that every
# term of the composition of matrices (each row, column and the translation part) reaches the result.
NARGS = {"addx": 1, "addy": 1, "addz": 1, "add2": 2, "mulx": 1, "muly": 1, "mulz": 1, "mul2": 2, "rotx": 1, "roty": 1, "rotz": 1, "rot2": 1, "xform": 12}
GOOD_WORDS = ["1E+02", "-9.5e-0", "+0.9", "90"]
BAD_WORDS = ["0x10", "0x1p3", "nan", "inf", "-infinity", "1e999", "-1e999", "1e", "e", "--1", "+-1", "1.2.3", "1/2", "1:2", "1d5", "1f", "12ab", "1e+"]
G1, G2 = "xform 1 2 3 4 5 6 7 8 9 10 11 12", "xform 2 -1 0.5 3 1 4 -2 5 0.5 1 3 -4"


def number_battery(cmd):
    c = "addx" if cmd == "ntr" else cmd
    n = NARGS[c]
    out = [[c + " " + " ".join([w] * n)] for w in GOOD_WORDS]
    out += [[c + " " + " ".join([w] + ["1"] * (n - 1))] for w in BAD_WORDS]
    out.append([PAIR_OWN[c], G1, G2])
    return out


for rid, test, cmd, desc, eff, cs in GDL:
    cs = cs + unlike_pairs(cmd) + [[x] for x in SIBLINGS.get(cmd, [])] + number_battery(cmd)
    row(rid, test, cmd, desc, eff + "; each push multiplies the active transformation on the right by the new step (the newest step acts on a point first); the script is refused with a message starting with the command name for a wrong number of words, a word that is not a finite decimal number (an exponent such as 1e2 is allowed)" + (", or a zero factor" if cmd in ("mulx", "muly", "mulz", "mul2") else ""),
        "the reference language's own script semantics, matrix storage order, angle conventions and what a transformation does to library part shapes", cs, kind="gdl")


# ------------------------------------------------------------------------------------------------------------------------------ build
def with_clipboard(text, other):
    """`text` with its clipboard line replaced by the clipboard line of `other`"""
    clip = [ln for ln in other.split("\n") if ln.startswith("clipboard ")][0]
    return "\n".join(clip if ln.startswith("clipboard ") else ln for ln in text.split("\n"))


def run_doc_case(lines):
    d = O.Doc()
    steps = []
    pdump = d.dump()
    pu, pr = 0, 0
    for ln in lines:
        ok, msg = d.run(ln)
        now = d.dump()
        # undo keeps the clipboard: the text expected after one undo is the text from before with the clipboard line of the text after
        uprev = with_clipboard(pdump, now)
        steps.append({"cmd": ln, "ok": ok, "msg": msg, "dump": now, "prev": pdump, "uprev": uprev, "u": len(d.undo), "r": len(d.redo), "pu": pu, "pr": pr, "rec": ok and (len(d.undo) == pu + 1 and len(d.redo) == 0 and ln.split(";")[0].split()[0] not in ("undo", "redo") and len(d.undo) > pu)})
        pdump, pu, pr = d.dump(), len(d.undo), len(d.redo)
    return steps


def run_gdl_case(lines):
    s = O.Stack()
    steps = []
    for ln in lines:
        ok, msg = s.run(ln)
        steps.append({"cmd": ln, "ok": ok, "msg": msg, "n": len(s.mats)})
    return steps, [s.apply(p) for p in PROBES]


def cstr(t):
    return '"' + t.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n") + '"'


def num(v):
    return repr(float(v)) if v == v else "0.0"


def main():
    pool, pool_idx = [], {}

    def pid(t):
        if t not in pool_idx:
            pool_idx[t] = len(pool)
            pool.append(t)
        return pool_idx[t]
    init = pid(O.Doc().dump())
    rows_out = []
    data = []
    seen = set()
    for r in ROWS:
        assert r["id"] not in seen
        seen.add(r["id"])
        cases = []
        for lines in r["cases"]:
            if r["kind"] == "doc":
                st = run_doc_case(lines)
                cases.append("{" + ", ".join('{%s, %s, %s, %d, %d, %d, %d, %d, %d, %d, %s}' % (cstr(s["cmd"]), "true" if s["ok"] else "false", cstr(s["msg"]), pid(s["dump"]), pid(s["prev"]), pid(s["uprev"]), s["u"], s["r"], s["pu"], s["pr"], "true" if s["rec"] else "false") for s in st) + "}")
            else:
                st, pts = run_gdl_case(lines)
                cases.append("{{" + ", ".join('{%s, %s, %s, %d}' % (cstr(s["cmd"]), "true" if s["ok"] else "false", cstr(s["msg"]), s["n"]) for s in st) + "}, {" +
                             ", ".join("{%s, %s, %s}" % tuple(num(v) for v in p) for p in pts) + "}}")
        data.append((r, cases))
        kinds = r["kind"]
        nref = sum(len(c) for c in r["cases"])
        clauses = CLAUSES if kinds == "doc" else [
            {"id": "c1", "text": "every accepted line is answered ok and the point images of three probe points after the script equal the independent model's within 1e-9 relative (a 0.1 percent error in any term is far outside)"},
            {"id": "c2", "text": "every refused line is answered with exactly the model's message (it starts with the command name) and the number of active steps stays as it was"},
            {"id": "c3", "text": "after every line the number of active steps (Count) equals the model's, and the newest step acts on a point first (both orders of two unlike steps are listed)"}]
        feat = r["desc"].split(" that ")[0]
        what = "document model" if kinds == "doc" else "transformation script"
        stmt = "Dino 8 keeps the %s feature as the command %s of its %s: it %s; it takes only the declared arguments and refuses every other call with a message that starts with the command name%s." % (
            feat, r["cmd"], what, r["effect"], ", leaving the document and the undo list as they were" if kinds == "doc" else ", leaving the step stack as it was")
        rows_out.append({"id": r["id"], "test": "extra::FamCensusFiftyFour" + r["test"], "program": r["id"].split("-")[1].lower(), "op": "the model command %s: %s" % (r["cmd"], r["effect"]),
                         "statement": stmt, "split_id": "D8-%s-SPLITB-%d" % (r["id"].split("-")[1], 7901 + len(rows_out)), "rest": r["rest"],
                         "corpus": "fam_censusfiftyfour_tests.cpp: %d scripted calls of the model command %s (accepted, refused, undone, redone) replayed against the independent model's texts" % (nref, r["cmd"]) if kinds == "doc" else
                         "fam_censusfiftyfour_tests.cpp: %d scripted lines of the transformation script command %s with three probe points each, replayed against the independent model" % (nref, r["cmd"]),
                         "tolerance": {"class": "EXACT", "threshold": "document texts, refusal messages and depths compared exactly" if kinds == "doc" else "messages and step counts exactly; probe points within 1e-9 relative (and absolute 1e-9 near zero)"},
                         "clauses": clauses,
                         "notes": "P2 census54 2026-12-31: test extra::FamCensusFiftyFour%s in dino8-kernel/tests/extra/fam_censusfiftyfour_tests.cpp, tables from tools/xo/family_harness/gen_censusfiftyfour.py (oracle: censusfiftyfour_oracle.py, %s); clauses c1, c2, c3 all asserted; narrowed to %s, remainder in open row %s" % (
                             r["test"], "a Python model of the document commands with a copied-state undo journal" if kinds == "doc" else "a Python model with 4x4 homogeneous matrices and Rodrigues rotations", "the model command %s of the %s" % (r["cmd"], "document model" if kinds == "doc" else "transformation script"),
                             "D8-%s-SPLITB-%d" % (r["id"].split("-")[1], 7900 + len(rows_out) + 1))})
    # data header
    h = ["// GENERATED by tools/xo/family_harness/gen_censusfiftyfour.py - do not edit; regenerate with the script.",
         "// Case tables of the census54 family. Every expected text comes from tools/xo/family_harness/censusfiftyfour_oracle.py.", "#pragma once", "",
         "#include <vector>", "", '#include "../fam_censusfiftyfour_types.h"', "", "namespace fam_censusfiftyfour {", "",
         "inline const std::vector<const char*> k_texts = {"]
    h += ["    %s," % cstr(t) for t in pool]
    h += ["};", "", "inline constexpr int k_initial_text = %d;" % init, "", "inline const std::vector<DocRow> k_doc_rows = {"]
    for r, cases in data:
        if r["kind"] == "doc":
            h.append("    {%s, {%s}}," % (cstr(r["id"]), ",\n      ".join(cases)))
    h += ["};", "", "inline const std::vector<GdlRow> k_gdl_rows = {"]
    for r, cases in data:
        if r["kind"] == "gdl":
            h.append("    {%s, {%s}}," % (cstr(r["id"]), ",\n      ".join(cases)))
    h += ["};", "", "}  // namespace fam_censusfiftyfour", ""]
    open(os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censusfiftyfour_data.h"), "w").write("\n".join(h))
    # tests
    t = ["// GENERATED by tools/xo/family_harness/gen_censusfiftyfour.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each replays only its own row's scripted calls from data/fam_censusfiftyfour_data.h through fam_censusfiftyfour_support.h.",
         '#include "data/fam_censusfiftyfour_data.h"', '#include "fam_censusfiftyfour_support.h"', '#include "test_registry.h"', ""]
    for r, _ in data:
        fn = "CheckDoc" if r["kind"] == "doc" else "CheckGdl"
        t.append("D8_EXTRA_TEST(FamCensusFiftyFour%s) {" % r["test"])
        for c in ("c1", "c2", "c3"):
            t.append("  // clause: %s %s" % (r["id"], c))
            t.append('  fam_censusfiftyfour::%s("%s", %d);' % (fn, r["id"], int(c[1])))
        t.append("}")
        t.append("")
    open(os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censusfiftyfour_tests.cpp"), "w").write("\n".join(t))
    json.dump(rows_out, open(os.path.join(HERE, "censusfiftyfour_rows.json"), "w"), indent=1)
    print("rows %d, texts %d, doc cases %d, gdl cases %d" % (len(ROWS), len(pool), sum(len(r["cases"]) for r in ROWS if r["kind"] == "doc"), sum(len(r["cases"]) for r in ROWS if r["kind"] == "gdl")))


if __name__ == "__main__":
    main()
