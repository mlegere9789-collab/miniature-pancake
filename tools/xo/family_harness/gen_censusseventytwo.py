#!/usr/bin/env python3
"""Oracle generator of the census72 family: BIM and drafting document-model rows, second slice (stories, level constraints, attribute
records, property options, schedule quantities and their exchange). python 3.9, standard library only.

Writes dino8-kernel/tests/extra/data/fam_censusseventytwo_data.h, dino8-kernel/tests/extra/fam_censusseventytwo_tests.cpp and
tools/xo/family_harness/censusseventytwo_rows.json. `--check` fails when a committed output differs.

Oracle: gen_censusseventytwo_models.py (independent Python models written from the spec table in the row definitions below; the
exchange formats come from python's csv, html.escape and xml.sax.saxutils; nothing reads the C++ headers). The names, ranges, option
lists and defaults are definitions of this project, not values of any other program."""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gen_censusseventytwo_cases as C  # noqa: E402
import gen_censusseventytwo_models as M  # noqa: E402

ROOT = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
SPLIT0 = 3101
PREFIX = "FamCensusSeventyTwo"

REST = ("the reference application's own definition, panel, values and file format for this feature")

ATTR_C = {
    "c1": "a record created with no field named reads back with every field at its declared default, in the kind's field order, under its name and its one-based index, and the kind's list shows the names in index order",
    "c2": "every accepted spelling of every field (letter case, blanks, sign, leading zeros, both ends of the range) is stored in its canonical spelling and read back",
    "c3": "every refused text (just outside either bound, empty, malformed) is refused with a message that names the field, an unknown field, record or kind is refused, and nothing is added or changed",
    "c4": "a read with an index below 1 or above the count, or of an unknown kind, is refused with a message and nothing changes",
    "c5": "the store saved as text and loaded back reads the same, loading counts the lines it cannot apply and skips them, and both undo lists are emptied",
    "c6": "a field change is undone and redone, a change that keeps the value adds no entry, and a refused change adds none",
}
ATTR_CREATE_C = {
    "c1": "creating records gives the indices 1, 2, 3 in order, the kind's list shows them, and another kind keeps its own numbering",
    "c2": "a name is stored with blanks around it removed, may be 63 bytes but not 64, is refused when empty, blank or holding | = ; , or a control character, and is refused when another record of the kind has it in any letter case",
    "c3": "the fields given at creation are checked like a field change, an unknown field or a refused value refuses the whole creation and adds nothing",
    "c4": "a creation is undone and redone, a new creation after an undo discards the redo list, and an undo with nothing to undo reports false",
    "c5": "loading saved text counts the lines it cannot apply (broken line, refused field, unknown kind) and keeps the others",
}


def ar(kind, title, op, ex=None):
    cl = dict(ATTR_C)
    if kind == "composite":
        del cl["c6"]
        cl["c2"] = "a composite takes 1 to 24 skins, each naming an existing building material (letter case ignored) with a thickness above 0 up to 10 in any accepted spelling, and reads them back with the sum of the thicknesses"
    if kind == "composite":
        cl["c3"] = "a composite without skins, with more than 24, with an unknown material or a thickness just outside (0, 10] is refused with a message and nothing is added"
    return dict(kind=kind, title=title, op=op, clauses=cl, family="attr_kind")


ROWS = []


def add(rid, prog, suffix, title, op, clauses, family, rest=REST, **kw):
    ROWS.append(dict(id=rid, program=prog, suffix=suffix, title=title, op=op, clauses=clauses, family=family, rest=rest, **kw))


A = "D8-ARCHICAD-CENSUS-"
R = "D8-REVIT-CENSUS-"
NAV_C = lambda way, ends: {
    "c1": "from the lowest story the active story moves %s one story at a time through the stories in ascending elevation order" % way,
    "c2": "at %s the move is refused with a message and the active story, the table and both undo lists stay as they were" % ends,
    "c3": "a move is not an undoable change: it leaves the undo and redo depths alone, and undo and redo of a table change restore the active story of that moment",
    "c4": "choosing a story by name (letter case and blanks ignored, unknown name refused) sets where the move starts",
    "c5": "replacing the table keeps the active story on the same name (letter case ignored) and moves it to the lowest story when the name is gone",
}
add(A + "0024", "archicad", "GoToNextStory", "the Go to Next Story command",
    "the move of the active story to the next story up in the kernel StoryTable (GoNext, Select, Set)", NAV_C("up", "the top story or with a single story"), "story")
add(A + "0025", "archicad", "GoToPreviousStory", "the Go to Previous Story command",
    "the move of the active story to the next story down in the kernel StoryTable (GoPrev, Select, Set)", NAV_C("down", "the lowest story or with a single story"), "story")
add(A + "0534", "archicad", "GetStories", "the API.GetStories call",
    "the story table read as lines index|name|elevation|height (kernel StoryTable Describe, Save, Load)",
    {"c1": "a new table holds one story named Story 0 at elevation 0 with height 0 and the first story active",
     "c2": "the stories are listed in ascending elevation with indices from 0, the height of a story is the distance to the next one and the top story has height 0",
     "c3": "the listing follows undo and redo of table changes, with the two depths",
     "c4": "the saved text is active=<name> then one story=<name>|<elevation> line per story, and loading a saved text gives the same table, the same active story and empty undo lists",
     "c5": "loading counts the lines it cannot apply (not a story or active line, no bar, a number that does not parse), a refused set of stories counts every story line and leaves the default table, the last active line wins and an unknown active name gives the lowest story"},
    "story")
add(A + "0535", "archicad", "SetStories", "the API.SetStories call",
    "the replacement of the whole story table, checked first (kernel StoryTable Set)",
    {"c1": "an accepted set is stored sorted by ascending elevation with names trimmed, minus zero stored as 0, and 200 stories accepted",
     "c2": "every refused set (empty, name empty, blank, with | = ; , or a control character, 64 bytes, used twice in any letter case, two stories at one elevation, elevation not finite or beyond 100000, more than 200 stories) is refused with a message and the table, the active story and the undo lists stay",
     "c3": "both sides of every bound are pinned: a 63 byte name, elevation exactly 100000 and exactly -100000 are accepted",
     "c4": "a change is undone and redone, a set equal to the table adds no entry, a change of letter case alone is a change, and a new set after an undo discards the redo list",
     "c5": "a table saved and loaded back keeps its stories and active story"},
    "story")
CALC_C = lambda c1, c2: {"c1": c1, "c2": c2,
                         "c3": "a refused request leaves the result value untouched and reports a message that names the cause"}
add(R + "0052", "revit", "BaseConstraint", "Base Constraint of a wall",
    "the elevation of a wall base kept on a story: the story's elevation plus the base offset (kernel OffsetElevation over StoryTable)",
    CALC_C("the base elevation is the elevation of the named story (letter case and blanks ignored) plus the offset, for stories above, at and below zero",
           "a name that is no story (empty, a prefix, a longer name, with an extra word) is refused with a message that names the missing story"), "calc", op_id="offset")
add(R + "0068", "revit", "HeightOffsetFromLevel", "Height Offset From Level",
    "the elevation of an element kept at a vertical offset from a story: elevation of the story plus the offset, offsets within 100000 either way (kernel OffsetElevation)",
    CALC_C("the elevation is the story's elevation plus the offset, for offsets of either sign, zero and fractions",
           "an offset beyond 100000 either way, not a number or infinite is refused, both 100000 and -100000 are accepted"), "calc", op_id="offset")
add(R + "0053", "revit", "TopConstraint", "Top Constraint of a wall",
    "the height of a wall between a base story and a top story with an offset at each end (kernel WallHeightBetween)",
    CALC_C("the height is the top story's elevation plus its offset minus the base story's elevation plus its offset",
           "a top that is not above the base (equal or lower, by any amount), an unknown story at either end or an offset beyond 100000 or not a number is refused"), "calc", op_id="wallh")
add(R + "0056", "revit", "UnconnectedHeight", "Unconnected Height of a wall",
    "the top elevation of a wall with its base on a story and a height of its own above 0 and at most 100000 (kernel WallTopUnconnected)",
    CALC_C("the top elevation is the base elevation (story plus offset) plus the height",
           "a height of 0 or below, above 100000, not a number or infinite, an unknown story or a bad offset is refused"), "calc", op_id="wallu")
add(R + "0076", "revit", "SillHeight", "Sill Height of a window",
    "the elevation of a window sill: the story's elevation plus a sill height of 0 or more, the window having to fit under the wall top (kernel SillElevation)",
    CALC_C("the sill elevation is the story's elevation plus the sill height, with the window height from 0 up to the room under the wall top accepted",
           "a negative sill, a window that does not fit by a hair, a window height of 0 or below, an unknown story or a value that is not a number is refused"), "calc", op_id="sill")
add(R + "0858", "revit", "PasteAlignedSelectedLevels", "Paste Aligned: Selected Levels",
    "the elevations of copies pasted onto chosen stories at the same height above the story as the original (kernel PasteAligned)",
    CALC_C("the copy on a story is at that story's elevation plus the original's elevation minus the elevation of its own story, in the order the stories are named",
           "no target, an unknown source or target story, a story named twice (letter case and blanks ignored) or an elevation that is not a number is refused"), "calc", op_id="paste")
add(R + "0784", "revit", "AssociatedLevel", "Associated Level of a plan view",
    "the cut plane of the plan view of a story: its elevation plus a cut height of 0 or more that stays below the next story (kernel PlanCutElevation)",
    CALC_C("the cut plane is the story's elevation plus the cut height, the top story having no upper limit",
           "a cut height at or above the distance to the next story, below 0, not a number, or an unknown story is refused"), "calc", op_id="plan")
add(R + "0300", "revit", "LowerLimit", "Lower Limit of a space",
    "the volume of a space between a lower story and an upper story, each with an offset: floor area times the height between them (kernel SpaceVolume)",
    CALC_C("the volume is the area times the upper elevation (story plus offset) minus the lower elevation",
           "an area of 0 or below or not a number, an upper level not above the lower one, an unknown story or an offset that is not a number is refused"), "calc", op_id="space")

ROWS.append(dict(id=A + "0520", program="archicad", suffix="GetAttributesByType", title="the API.GetAttributesByType call",
                 op="the list of the records of one attribute kind in index order (kernel AttributeStore List)", family="attr_list", rest=REST,
                 clauses={"c1": "the list of a kind holds one line index|name per record in creation order, indices from 1, for each of the nine kinds",
                          "c2": "an unknown kind (empty, other spelling, other letter case, with blanks) is refused with a message, a known kind with no record lists nothing",
                          "c3": "kinds keep separate lists, and a loaded text and an emptying load change what is listed"}))
for num, kind, title in [("0521", "layer", "the API.GetLayerAttributes call"), ("0522", "building_material", "the API.GetBuildingMaterialAttributes call"),
                         ("0523", "composite", "the API.GetCompositeAttributes call"), ("0524", "fill", "the API.GetFillAttributes call"),
                         ("0525", "line", "the API.GetLineAttributes call"), ("0526", "surface", "the API.GetSurfaceAttributes call"),
                         ("0527", "profile", "the API.GetProfileAttributes call"), ("0528", "pen_table", "the API.GetPenTableAttributes call"),
                         ("0529", "zone_category", "the API.GetZoneCategoryAttributes call")]:
    desc = {"layer": "name, visible, locked, group 0 to 99",
            "building_material": "name, priority 0 to 9999, density above 0 up to 30000, category one of four words",
            "composite": "name and 1 to 24 skins naming building materials, thickness above 0 up to 10, total thickness the sum",
            "fill": "name, type one of four words, angle 0 to 360, spacing above 0 up to 1000",
            "line": "name, type one of four words, period above 0 up to 1000, weight above 0 up to 100",
            "surface": "name, colour six hex digits, roughness 0 to 1, transparency 0 to 1",
            "profile": "name, width and depth above 0 up to 100000, rotation -180 to 180, area width times depth",
            "pen_table": "name, pen count 1 to 255, background colour, unit mm or pt, shift -50 to 50",
            "zone_category": "name, colour, code of 1 to 16 characters, minimum area 0 to 1000000, note of at most 32 characters that may be empty"}[kind]
    d = ar(kind, title, "the attribute records of kind %s (%s) read by index from the kernel AttributeStore" % (kind, desc))
    ROWS.append(dict(id=A + num, program="archicad", suffix="Get" + "".join(w.capitalize() for w in kind.split("_")) + "Attributes", title=title, op=d["op"], clauses=d["clauses"],
                     family="attr_kind", rest=REST, kind=kind))
for num, kind, title in [("0530", "layer", "the API.CreateLayerAttributes call"), ("0531", "building_material", "the API.CreateBuildingMaterialAttributes call"),
                         ("0532", "composite", "the API.CreateCompositeAttributes call"), ("0533", "surface", "the API.CreateSurfaceAttributes call")]:
    cl = dict(ATTR_CREATE_C)
    if kind == "composite":
        cl["c3"] = "a composite without skins, with more than 24, with an unknown material or a thickness just outside (0, 10] is refused with a message and adds nothing; 24 skins are accepted"
    ROWS.append(dict(id=A + num, program="archicad", suffix="Create" + "".join(w.capitalize() for w in kind.split("_")) + "Attributes", title=title,
                     op="the creation of a record of kind %s in the kernel AttributeStore (Create, Undo, Redo, Save, Load)" % kind, clauses=cl, family="attr_create", rest=REST, kind=kind))
ROWS.append(dict(id=A + "0579", program="archicad", suffix="AttributeGet", title="ACAPI_Attribute_Get",
                 op="the read of an attribute record by kind and index across the nine kinds (kernel AttributeStore Describe)", family="attr_generic", mode="get", rest=REST,
                 clauses={"c1": "each of the nine kinds reads back a record created in it, by index, with its fields, and counts and lists agree",
                          "c2": "a kind that does not exist, in any other spelling, or an index that is not there is refused with a message, and a refused creation adds nothing",
                          "c3": "reads and counts follow undo and redo across kinds"}))
ROWS.append(dict(id=A + "0580", program="archicad", suffix="AttributeCreate", title="ACAPI_Attribute_Create",
                 op="the creation of an attribute record of any of the nine kinds, returning its one-based index (kernel AttributeStore Create)", family="attr_generic", mode="create", rest=REST,
                 clauses={"c1": "each of the nine kinds creates records numbered 1 and 2 that read back, and the lists and counts agree",
                          "c2": "an unknown or differently spelled kind and a name already used in the kind are refused with a message and add nothing",
                          "c3": "creations in different kinds are undone and redone in the reverse order of creation"}))
PROP_C = {"c1": "", "c2": "", "c3": ""}
ROWS.append(dict(id=A + "0232", program="archicad", suffix="SingleChoiceProperty", title="the Single Choice Property type",
                 op="a property with an option list from which exactly one option is picked per element (kernel PropertyStore Define, SetValue, GetValue)", family="prop", rest=REST,
                 clauses={"c1": "a pick is accepted in any letter case with blanks around it and stored with the option's own spelling, and each element keeps its own value",
                          "c2": "an empty pick, an option that is not in the list (a prefix, a longer word, two options joined by a comma), an element name that is not clean or an unknown property is refused with a message and the stored value stays",
                          "c3": "several single properties on one element are independent, and a value of another property is not accepted"}))
ROWS.append(dict(id=A + "0233", program="archicad", suffix="MultipleChoiceProperty", title="the Multiple Choice Property type",
                 op="a property with an option list from which any set of options is picked per element, stored in the order of the list (kernel PropertyStore SetValue)", family="prop", rest=REST,
                 clauses={"c1": "picks separated by commas (blanks and letter case ignored) are stored in the order of the option list, an empty pick clears the value",
                          "c2": "an option twice (in any letter case), an unknown option, an empty item between or after commas or text that is not an option list is refused with a message and the value stays",
                          "c3": "a single-choice and a multiple-choice property on one element keep separate values and the single one refuses a list"}))
ROWS.append(dict(id=A + "0581", program="archicad", suffix="GetPropertyDefinition", title="ACAPI_Property_GetPropertyDefinition",
                 op="the definition of a property read as name|single or multiple|options (kernel PropertyStore Define, Describe)", family="prop", rest=REST,
                 clauses={"c1": "a defined property reads back with its trimmed name, its kind and its options in the order given, found by name in any letter case and with blanks around",
                          "c2": "a name used already (any letter case), an empty or unclean name, no options, more than 64, an option twice, an empty or unclean option or one of 64 bytes is refused with a message, while 64 options and 63 bytes are accepted",
                          "c3": "a property that is not defined, or a name that is a prefix or an extension of a defined one, is refused with a message"}))
ROWS.append(dict(id=A + "0582", program="archicad", suffix="GetPropertyValue", title="ACAPI_Property_GetPropertyValue",
                 op="the value of a property on an element, empty until set (kernel PropertyStore GetValue)", family="prop", rest=REST,
                 clauses={"c1": "a property never set on an element reads as empty text, a set value reads back in the option's spelling, and the element name is matched with blanks removed and in letter case",
                          "c2": "an empty, blank or unclean element name, one of 64 bytes, and an unknown property are refused with a message, while 63 bytes are accepted"}))
SCH_C = lambda what, det: {"c1": "the schedule lists %s in ascending id order with %s, and one total row" % (what, det),
                           "c2": "an element that breaks a rule (see the refusal cases: empty or unclean id, an id used twice in any letter case, a size of 0 or below or beyond 1000000 or not a number) is refused with a message and no table results",
                           "c3": "both sides of every limit are pinned: values exactly at the limit are accepted and values just beyond it refused",
                           "c4": "an empty element list gives the header and a total row of zeros"}
ROWS.append(dict(id=A + "0692", program="archicad", suffix="WallSchedule", title="the Wall Schedule",
                 op="the walls schedule: length, height, thickness, gross face area, area of openings, net area and volume per wall, with totals (kernel WallSchedule)", family="sched", rest=REST,
                 clauses=SCH_C("walls", "gross area length times height, net area gross minus openings, volume net times thickness")))
c = SCH_C("door and window entries", "area count times width times height")
c["c2"] = "an element that breaks a rule (unknown type, a count outside 1 to 999, a size of 0 or below or beyond 1000000 or not a number, an empty or unclean id, an id used twice) is refused with a message"
c["c3"] = "counts 1 and 999 are accepted and 0, 1000 and negative counts are refused"
c["c1"] = "the schedule lists openings in ascending id order with type in lower case, count and area (count times width times height), and one total row for doors and one for windows with the sums of count and area"
c["c4"] = "an empty list gives the header and two total rows of zeros"
ROWS.append(dict(id=A + "0691", program="archicad", suffix="DoorAndWindowSchedule", title="the Door and Window Schedule",
                 op="the openings schedule: area and totals by door and window (kernel OpeningSchedule)", family="sched", rest=REST, clauses=c))
ROWS.append(dict(id=A + "0693", program="archicad", suffix="ZoneSchedule", title="the Zone Schedule",
                 op="the zones schedule: area and perimeter of each simple polygon and volume area times height, with totals (kernel PolygonSchedule, PolygonMeasures)", family="sched", rest=REST,
                 clauses=SCH_C("zones given as polygons", "area from the cross products of the vertices (either orientation), perimeter the sum of the edges and volume area times height")))
ROWS.append(dict(id=A + "0696", program="archicad", suffix="SlabSchedule", title="the Slab Schedule",
                 op="the slabs schedule: area and perimeter of each simple polygon and volume area times thickness, with totals (kernel PolygonSchedule)", family="sched", rest=REST,
                 clauses=SCH_C("slabs given as polygons", "area, perimeter and volume area times thickness")))
ROWS.append(dict(id=A + "0694", program="archicad", suffix="ColumnSchedule", title="the Column Schedule",
                 op="the columns schedule: section area of rectangular and round columns and volume section times height, with a total (kernel ColumnSchedule)", family="sched", rest=REST,
                 clauses=SCH_C("columns", "section area width times depth, or pi times diameter squared over 4 for round, and volume section times height")))
ROWS.append(dict(id=A + "0695", program="archicad", suffix="BeamSchedule", title="the Beam Schedule",
                 op="the beams schedule: length between the end points, section and volume length times width times depth, with totals (kernel BeamSchedule)", family="sched", rest=REST,
                 clauses=SCH_C("beams", "length the Euclidean distance between the end points and volume length times width times depth")))
EXP_C = lambda fmt, what: {"c1": "a schedule is written as %s with a header, one entry per row and the total rows after them" % what,
                           "c2": "text that needs it is escaped or quoted (the characters & < > double quote and apostrophe; comma, quote and line break for comma-separated text)" if fmt != "csv" else "fields with a comma, a quote or a line break are quoted with the quote doubled, the others are plain",
                           "c3": "a table with no total rows, no data rows, no rows at all or empty cells is written without the missing parts and without error"}
ROWS.append(dict(id=A + "0249", program="archicad", suffix="ScheduleExportCsv", title="Schedule Export CSV",
                 op="the comma-separated text form of a schedule table, records ending in CR LF (kernel ToCsv)", family="export", fmt="csv", rest=REST,
                 clauses=dict(EXP_C("csv", "comma-separated records ending in CR LF"), c4="non-ascii text passes through byte for byte")))
ROWS.append(dict(id=A + "0250", program="archicad", suffix="ScheduleExportXml", title="Schedule Export XML",
                 op="the XML form of a schedule table with one row element per data and total row and one cell element per column (kernel ToXml)", family="export", fmt="xml", rest=REST,
                 clauses=dict(EXP_C("xml", "a schedule element with the name, one row element of kind data or total per row and one cell element per column"),
                              c4="non-ascii text passes through byte for byte and a row longer than the header writes only the columns the header names")))
ROWS.append(dict(id=A + "0251", program="archicad", suffix="ScheduleExportHtml", title="Schedule Export HTML",
                 op="the HTML form of a schedule table (thead, tbody, tfoot) (kernel ToHtml)", family="export", fmt="html", rest=REST,
                 clauses=dict(EXP_C("html", "a table with a header row, a body and a footer holding the total rows"), c4="non-ascii text passes through byte for byte")))
ROWS.append(dict(id=A + "0343", program="archicad", suffix="OpenSpreadsheetData", title="Open Spreadsheet Data",
                 op="the reading of comma-separated schedule text into a table (kernel ImportCsv)", family="import", rest=REST,
                 clauses={"c1": "text written by the exporter, and plain text with LF or CR LF ends, reads back with the first record as header and the others as rows",
                          "c2": "quoted fields hold commas, doubled quotes and line breaks, and a quote inside an unquoted field is kept as text",
                          "c3": "a missing final line end, blank lines, empty fields, a trailing comma and spaces around fields are read as the text says",
                          "c4": "empty text, a record with another number of fields than the header, an unclosed quote and text after a closing quote are refused with a message"}))


def lit(s):
    out = []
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
        elif ch == "\t":
            out.append("\\t")
        elif 0x20 <= b < 0x7F and ch != "?":
            out.append(ch)
        else:
            out.append("\\%03o" % b)
    return '"' + "".join(out) + '"'


def vec(items):
    return "{" + ", ".join(lit(x) for x in items) + "}"


def build_cases():
    C.story_rows(None)
    C.calc_rows()
    for r in ROWS:
        f = r["family"]
        if f == "attr_kind":
            C.attr_kind_cases(r["id"], r["kind"], tuple(r["clauses"].keys()))
        elif f == "attr_create":
            C.attr_create_cases(r["id"], r["kind"])
        elif f == "attr_generic":
            C.attr_generic_cases(r["id"], r["mode"])
        elif f == "attr_list":
            C.attr_list_cases(r["id"])
    C.prop_rows()
    C.sched_rows()
    C.export_rows()
    C.import_rows()


def case_rows(r):
    """the cases that belong to a row, by family"""
    out = []
    for key in C.CASES:
        out += [(key, c) for c in C.CASES[key] if c["row"] == r["id"]]
    return out


def emit():
    build_cases()
    # rows that map the calc operation: the calc cases were built with the row ids directly; check each row has cases for each clause
    for r in ROWS:
        seen = {}
        for key, c in case_rows(r):
            if key == "table":
                continue
            seen.setdefault(c["clause"], 0)
            seen[c["clause"]] += 1
        if r["family"] == "export":
            for key, c in case_rows(r):
                seen.setdefault(c["clause"], 0)
                seen[c["clause"]] += 1
        missing = set(r["clauses"]) - set(seen)
        extra = set(seen) - set(r["clauses"])
        if missing or extra:
            sys.exit("%s: clauses without cases %s, cases without clause %s" % (r["id"], sorted(missing), sorted(extra)))
    d = ["// GENERATED by tools/xo/family_harness/gen_censusseventytwo.py - do not edit; regenerate with the script.",
         "// Expected values come from the Python models in gen_censusseventytwo_models.py; nothing here is computed by the code under test.",
         "#pragma once", "", '#include "../fam_censusseventytwo_types.h"', "", "namespace fam_censusseventytwo {", ""]

    def steps(ss):
        return "{" + ", ".join("{'%s', %s, %s, %s, %s}" % (s["cmd"], vec(s["a"]), "true" if s["ok"] else "false", lit(s["out"]), lit(s["msg"])) for s in ss) + "}"
    d.append("inline const std::vector<ScriptCase>& Stories() {\n  static const std::vector<ScriptCase> v = {")
    for c in C.CASES["story"]:
        d.append("      {%s, %s, %s, %s}," % (lit(c["row"]), lit(c["clause"]), lit(c["label"]), steps(c["steps"])))
    d.append("  };\n  return v;\n}\n")
    d.append("inline const std::vector<ScriptCase>& Attributes() {\n  static const std::vector<ScriptCase> v = {")
    for c in C.CASES["attr"]:
        d.append("      {%s, %s, %s, %s}," % (lit(c["row"]), lit(c["clause"]), lit(c["label"]), steps(c["steps"])))
    d.append("  };\n  return v;\n}\n")
    d.append("inline const std::vector<ScriptCase>& Properties() {\n  static const std::vector<ScriptCase> v = {")
    for c in C.CASES["prop"]:
        d.append("      {%s, %s, %s, %s}," % (lit(c["row"]), lit(c["clause"]), lit(c["label"]), steps(c["steps"])))
    d.append("  };\n  return v;\n}\n")
    d.append("inline const std::vector<CalcCase>& Calcs() {\n  static const std::vector<CalcCase> v = {")
    for c in C.CASES["calc"]:
        d.append("      {%s, %s, %s, %s, %s, %s, %s, %s}," % (lit(c["row"]), lit(c["clause"]), lit(c["label"]), lit(c["op"]), vec(c["args"]), "true" if c["ok"] else "false", lit(c["out"]), lit(c["msg"])))
    d.append("  };\n  return v;\n}\n")
    d.append("inline const std::vector<SchedCase>& Schedules() {\n  static const std::vector<SchedCase> v = {")
    for c in C.CASES["sched"]:
        els = "{" + ", ".join(vec(e) for e in c["els"]) + "}"
        d.append("      {%s, %s, %s, %s, %s, %s, %s, %s}," % (lit(c["row"]), lit(c["clause"]), lit(c["label"]), lit(c["kind"]), els, "true" if c["ok"] else "false", lit(c["out"]), lit(c["msg"])))
    d.append("  };\n  return v;\n}\n")
    d.append("inline const std::vector<TableCase>& Tables() {\n  static const std::vector<TableCase> v = {")
    for c in C.CASES["table"]:
        rows = lambda rs: "{" + ", ".join(vec(x) for x in rs) + "}"
        fmt = [r for r in ROWS if r["id"] == c["row"]][0]["fmt"]
        d.append("      {%s, %s, %s, %s, %s, %s, %s, %s, %s}," % (lit(c["row"]), lit(c["clause"]), lit(c["label"]), lit(fmt), lit(c["name"]), vec(c["head"]), rows(c["rows"]), rows(c["totals"]),
                                                               lit(c[fmt])))
    d.append("  };\n  return v;\n}\n")
    d.append("inline const std::vector<ImportCase>& Imports() {\n  static const std::vector<ImportCase> v = {")
    for c in C.CASES["imp"]:
        d.append("      {%s, %s, %s, %s, %s, %s, %s}," % (lit(c["row"]), lit(c["clause"]), lit(c["label"]), lit(c["text"]), "true" if c["ok"] else "false", lit(c["out"]), lit(c["msg"])))
    d.append("  };\n  return v;\n}\n\n}  // namespace fam_censusseventytwo\n")
    data = "\n".join(d)

    t = ["// GENERATED by tools/xo/family_harness/gen_censusseventytwo.py - do not edit; regenerate with the script.",
         "// One registered test per Register row; each runs only its own row's cases from data/fam_censusseventytwo_data.h through fam_censusseventytwo_support.h.",
         '#include "data/fam_censusseventytwo_data.h"', '#include "fam_censusseventytwo_support.h"', '#include "test_registry.h"', ""]
    for r in ROWS:
        t.append("D8_EXTRA_TEST(%s%s) {" % (PREFIX, r["suffix"]))
        for cid in sorted(r["clauses"]):
            t.append("  // clause: %s %s" % (r["id"], cid))
            t.append('  fam_censusseventytwo::RunClause("%s", "%s");' % (r["id"], cid))
        t.append("}\n")
    return data, "\n".join(t)


def tolerance():
    return {"class": "EXACT", "threshold": "every expected text and number compared exactly; reals are printed with %.10g by both sides (ten significant digits); both sides of each bound are offered"}


def rows_json():
    out = []
    for i, r in enumerate(ROWS):
        prog = r["program"].upper()
        split = "D8-%s-SPLITB-%d" % (prog, SPLIT0 + i)
        stmt = "Dino 8 models %s as %s: %s." % (r["title"], r["op"], "; ".join("%s" % r["clauses"][c] for c in sorted(r["clauses"])))
        n_cases = sum(1 for k, c in case_rows(r))
        notes = ("P2 census72 2026-12-31: test extra::%s%s in dino8-kernel/tests/extra/fam_censusseventytwo_tests.cpp, tables from tools/xo/family_harness/gen_censusseventytwo.py "
                 "(oracle: independent Python models in gen_censusseventytwo_models.py, exchange formats from python csv, html and xml.sax.saxutils); clauses %s all asserted; narrowed to %s, remainder in open row %s"
                 % (PREFIX, r["suffix"], ", ".join(sorted(r["clauses"])), r["op"], split))
        out.append({"id": r["id"], "split_id": split, "test": "extra::%s%s" % (PREFIX, r["suffix"]), "program": r["program"], "op": r["op"], "statement": stmt,
                    "corpus": "fam_censusseventytwo_tests.cpp: %d cases of the %s family offered to the kernel and compared with the oracle's table" % (n_cases, r["family"]),
                    "tolerance": tolerance(), "clauses": [{"id": c, "text": r["clauses"][c]} for c in sorted(r["clauses"])], "rest": r["rest"], "notes": notes})
    return out


def main():
    data, tests = emit()
    outs = {
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censusseventytwo_data.h"): data,
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censusseventytwo_tests.cpp"): tests,
        os.path.join(HERE, "censusseventytwo_rows.json"): json.dumps(rows_json(), indent=1, ensure_ascii=False) + "\n",
    }
    if "--check" in sys.argv:
        bad = [p for p, s in outs.items() if not os.path.exists(p) or open(p, encoding="utf-8").read() != s]
        if bad:
            sys.exit("out of date: %s" % bad)
        print("up to date")
        return
    for p, s in outs.items():
        with open(p, "w", encoding="utf-8", newline="\n") as f:
            f.write(s)
    print("rows %d; cases %s" % (len(ROWS), {k: len(v) for k, v in C.CASES.items()}))


if __name__ == "__main__":
    main()
