#!/usr/bin/env python3
"""Generator of the UI settings family (census44): writes the data table (expected transcripts from oracle_uisettings.py), the
registered tests and the row file. Run from the repository root:  python3 tools/xo/family_harness/gen_uisettings.py"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import oracle_uisettings as oracle  # noqa: E402
import uisettings_cases as cases_mod  # noqa: E402

ROOT = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
M = "In the kernel's own user-interface settings model (uisettings): "
UNDO = "; one undo step restores the previous state and redo reapplies it"
NOCHANGE = " are refused with a message and change nothing"
# key: (Register number, test name, kernel function(s), statement body, what the narrowed claim leaves out)
ROWS = [
    ("set_bool", 136, "SetBool", "SetBool", "setting a declared boolean property stores the value and marks the property as set; an undeclared name, a property of another type and a bad or repeated declaration" + NOCHANGE + UNDO,
     "context path lookup, the report line, the enum and expression variants of the operator and the redraw of dependent panels"),
    ("set_int", 140, "SetInt", "SetInt", "setting a declared integer property accepts exactly the values of its declared inclusive range (both bounds in, one beyond either bound out); an undeclared name, a property of another type, an out-of-range value and an inconsistent declaration" + NOCHANGE + UNDO,
     "context path lookup, soft limits of the reference application, the report line and dependent redraws"),
    ("set_float", 138, "SetFloat", "SetFloat", "setting a declared float property accepts exactly the finite values of its declared inclusive range; not-a-number, infinities, values just outside either bound, an undeclared name, a property of another type and an inconsistent declaration" + NOCHANGE + UNDO,
     "context path lookup, soft limits and unit display of the reference application, and the report line"),
    ("set_string", 141, "SetString", "SetString", "setting a declared string property accepts any text up to its declared length (empty included); longer text, an undeclared name, a property of another type and a declaration whose default is too long" + NOCHANGE + UNDO,
     "context path lookup, text encoding rules of the reference application and the report line"),
    ("set_enum", 137, "SetEnum", "SetEnum", "setting a declared enum property accepts exactly its declared item names (case sensitive); an undeclared item, an item of another enum, an undeclared property, a property of another type and a bad declaration" + NOCHANGE + UNDO,
     "context path lookup, item descriptions and icons, and the report line"),
    ("toggle", 143, "Toggle", "Toggle", "toggling a declared boolean property flips it and marks it as set; an undeclared name or a property of another type" + NOCHANGE + UNDO,
     "context path lookup and the report line"),
    ("cycle_int", 130, "CycleInt", "CycleInt", "cycling a declared integer property moves it one step up or down within its range, wrapping to the other end when wrapping is requested and otherwise refusing at the end with a message; an undeclared name and a property of another type are refused too" + UNDO,
     "step sizes other than one, context path lookup and the report line"),
    ("cycle_enum", 129, "CycleEnum", "CycleEnum", "cycling a declared enum property moves it one item forward or backward through its declared items, wrapping when requested and otherwise refusing at either end with a message; an undeclared name and a property of another type are refused too" + UNDO,
     "context path lookup, item skipping rules of the reference application and the report line"),
    ("scale_int", 135, "ScaleInt", "ScaleInt", "scaling a declared integer property multiplies it by a finite factor, rounds half away from zero and clamps the result to the declared range (any declared range up to the full long long range, the product being formed in double precision, so values and products that double precision holds exactly are pinned); a non-finite factor, an undeclared name and a property of another type" + NOCHANGE + UNDO,
     "context path lookup, the reference application's own rounding and limit rules for this operator, the exact rounding of stored values or products beyond 2 to the power 53 that double precision cannot hold, and the report line"),
    ("scale_float", 134, "ScaleFloat", "ScaleFloat", "scaling a declared float property multiplies it by a finite factor and clamps the result to the declared range; a non-finite factor, an undeclared name and a property of another type" + NOCHANGE + UNDO,
     "context path lookup, unit handling and the report line"),
    ("reset", 64, "ResetToDefault", "ResetToDefault", "resetting a declared property of any type writes its declared default and leaves the set flag as it was; an undeclared name is refused with a message and nothing changes" + UNDO,
     "button hover targeting, array element resets and library-override behaviour"),
    ("unset", 87, "Unset", "Unset", "unsetting a declared property writes its declared default and clears the set flag; an undeclared name is refused with a message and nothing changes" + UNDO,
     "button hover targeting, library-override and driver interaction"),
    ("op_defaults", 162, "OperatorDefaults", "OperatorDefaults", "resetting by prefix writes the default of every declared property whose name starts with the prefix and a dot, clears their set flags and reports how many were reset; an empty prefix and a prefix that matches nothing" + NOCHANGE + UNDO,
     "the property sets of real operators, the last-used operator memory and the redo panel"),
    ("key_add", 157, "KeyitemAdd", "KeyitemAdd, ValidKey, CanonMods, CheckKeySpec, DefineKeymap, DefineFactoryItem", "adding a keymap item stores an operator name, a key from the declared key list and a modifier set (any arrangement of ctrl, shift and alt, kept in canonical order), gives it the next id and lists it; an unknown keymap, a key outside the list, a repeated or unknown modifier and a bad operator name" + NOCHANGE + UNDO,
     "the reference application's key list, mouse and tablet events, key-press kinds, properties of the bound operator and the keymap editor interface"),
    ("key_remove", 158, "KeyitemRemove", "KeyitemRemove", "removing a keymap item deletes a user item and hides a factory item (it can be restored), leaving every other id unchanged; an unknown keymap, an unknown or already removed id and the id of another keymap" + NOCHANGE + UNDO,
     "the keymap editor interface and preferences persistence"),
    ("key_restore", 159, "KeyitemRestore", "KeyitemRestore, KeyitemEdit", "restoring a factory keymap item brings back its factory operator, key and modifiers and unhides it if it was removed; a user item, an unknown id or keymap" + NOCHANGE + UNDO,
     "the reference application's notion of factory items versus add-on items, and the keymap editor interface"),
    ("map_restore", 160, "KeymapRestore", "KeymapRestore", "restoring a keymap deletes its user items and returns every factory item to its factory definition and visibility, leaving other keymaps alone; an unknown keymap is refused with a message and nothing changes" + UNDO,
     "the reference application's preset handling and the keymap editor interface"),
    ("conflicts", 156, "Conflicts", "Conflicts", "checking a keymap lists, in ascending id order, every visible item that shares its key and modifier set with another visible item of the same keymap, or reports none; an unknown keymap is refused with a message",
     "conflicts across different keymaps or editors and the reference application's own conflict rules"),
    ("export", 152, "ExportKeymaps", "ExportKeymaps", "exporting writes one header line per keymap and one line per visible item (operator, key, modifiers) in list order as a plain text document" + UNDO,
     "the reference application's keyconfig file format, preset naming and the file dialog"),
    ("import", 153, "ImportKeymaps", "ImportKeymaps, SplitSpaces", "importing a text in the export format replaces the visible items of every keymap it names (each keymap is cleared once) by the listed items as new user items, so that export, import and export again gives the same text; an unknown keymap, an item before any keymap, a missing line end, an empty line, a line of the wrong shape and a bad key, modifier or operator name are refused with the line number and nothing changes" + UNDO,
     "the reference application's keyconfig file format, script-based key configurations and the file dialog"),
    ("ws_dup", 232, "WorkspaceDuplicate", "WorkspaceDuplicate, DefineWorkspace, FindWorkspace", "duplicating a workspace tab inserts a copy right after it (keeping its pin flag) named with the base name and the lowest unused three-digit suffix, keeps the active tab the same tab and returns the new name; an unknown tab and a name that would be too long" + NOCHANGE + UNDO,
     "the contents of a workspace (layouts, screens, mode and tool settings) and the reference application's naming rule"),
    ("ws_delete", 231, "WorkspaceDelete", "WorkspaceDelete", "deleting a workspace tab removes it; when the active tab goes the tab now at the same position becomes active (the last tab if it was last), otherwise the active tab stays the same tab; deleting the last remaining tab and an unknown tab" + NOCHANGE + UNDO,
     "what the reference application does with the screens and scenes the workspace used and with workspaces of linked files"),
    ("ws_front", 234, "WorkspaceToFront", "WorkspaceToFront", "moving a workspace tab to the front puts it first and keeps the order of the others and the active tab; an unknown tab is refused with a message and nothing changes" + UNDO,
     "the tab bar interface and drag reordering"),
    ("ws_back", 233, "WorkspaceToBack", "WorkspaceToBack", "moving a workspace tab to the back puts it last and keeps the order of the others and the active tab; an unknown tab is refused with a message and nothing changes" + UNDO,
     "the tab bar interface and drag reordering"),
    ("ws_cycle", 57, "WorkspaceCycle", "WorkspaceCycle, Step", "cycling the active workspace tab moves one tab forward or backward and wraps around at both ends; with no tabs it is refused with a message" + UNDO,
     "the reference application's mode switching on workspace change and the tab bar interface"),
    ("screen_set", 50, "ScreenSet", "ScreenSet", "setting the screen activates the named workspace tab (case sensitive) without changing the order or pin flags; an unknown name is refused with a message and nothing changes" + UNDO,
     "screen layout contents, window assignment and mode switching"),
    ("pin_toggle", 235, "ScenePinToggle", "ScenePinToggle", "toggling the scene pin of a workspace tab flips only that tab's pin flag; an unknown tab is refused with a message and nothing changes" + UNDO,
     "which scene a pinned workspace shows and the window interface"),
    ("status_set", 236, "StatusTextSet", "StatusTextSet", "setting the status text stores any text up to 120 characters (empty clears it); longer text is refused with a message and nothing changes" + UNDO,
     "the status bar interface, report levels and translation of status text"),
    ("toggle_pin", 63, "TogglePin", "TogglePin", "toggling the pin of the properties editor flips the pinned flag and keeps the current context and filter; with no contexts defined it is refused with a message" + UNDO,
     "which data block the pinned editor shows and the editor interface"),
    ("ctx_cycle", 53, "SpaceContextCycle", "SpaceContextCycle", "cycling the properties context moves to the next or previous declared context and wraps at both ends; when the editor is pinned or has no contexts it is refused with a message and nothing changes" + UNDO,
     "the reference application's context availability rules for the active object and the editor interface"),
    ("ctx_change", 165, "ContextChange", "ContextChange, DefineContexts", "changing the properties context to a named declared context selects it; an unknown context, a pinned editor and a bad context list" + NOCHANGE + UNDO,
     "the reference application's context availability rules and the editor interface"),
    ("filter_start", 62, "StartFilter", "StartFilter", "starting a property filter stores a non-empty text up to 64 characters as the filter; empty or longer text is refused with a message and nothing changes" + UNDO,
     "the search field interface, matching of properties against the filter and highlighting"),
    ("filter_clear", 58, "ClearFilter", "ClearFilter", "clearing the property filter empties the filter and keeps the context; when there is no filter it is refused with a message and nothing changes" + UNDO,
     "the search field interface and the restoring of collapsed panels"),
]
CLAUSES = {1: ("c1", "every main case of the table gives exactly the transcript of the independent oracle"),
           2: ("c2", "the boundary and edge cases of the table (bounds on both sides, ties, repeats, empty and single-element inputs) give the oracle transcript"),
           3: ("c3", "every refused case gives the oracle's message and leaves the state unchanged (checked by later reads and the history depth)"),
           4: ("c4", "undo and redo restore and reapply the state exactly, with the oracle's history depths")}


def cpp_str(s):
    return json.dumps(s, ensure_ascii=True)


def main():
    allc = cases_mod.all_cases()
    data = ["// GENERATED by tools/xo/family_harness/gen_uisettings.py - do not edit; regenerate with the script.",
            "// Expected transcripts come from the Python oracle (tools/xo/family_harness/oracle_uisettings.py), not from the C++ under test.",
            "#pragma once", '#include "../fam_uisettingsmodel_types.h"', "", "namespace fam_uisettingsmodel {", ""]
    tests = ["// GENERATED by tools/xo/family_harness/gen_uisettings.py - do not edit; regenerate with the script.",
             "// One registered test per Register row; each runs only its own row's cases from data/fam_uisettingsmodel_data.h.",
             '#include "data/fam_uisettingsmodel_data.h"', '#include "fam_uisettingsmodel_support.h"', '#include "test_registry.h"', ""]
    rows = []
    for n, (key, num, fn, funcs, body, rest) in enumerate(ROWS):
        cs = allc[key]
        rid = "D8-BLENDER-CENSUS-%04d" % num
        var = "k%04d_%s" % (num, fn)
        data.append("static const std::vector<Case> %s = {" % var)
        count = {1: 0, 2: 0, 3: 0, 4: 0}
        for g, lab, lines in cs:
            exp = oracle.transcript(lines)
            data.append("    {%s, %d, %s,\n     %s}," % (cpp_str(lab), g, cpp_str("\n".join(lines)), cpp_str("\n".join(exp))))
            count[g] += 1
        data.append("};\n")
        tname = "FamUisettingsmodel" + ("ToggleBoolean" if fn == "Toggle" else fn)
        tests.append("D8_EXTRA_TEST(%s) {" % tname)
        tests.append("  const std::vector<fam_uisettingsmodel::Case>& cases = fam_uisettingsmodel::%s;" % var)
        for g in (1, 2, 3, 4):
            if count[g]:
                tests.append("  // clause: %s %s" % (rid, CLAUSES[g][0]))
                tests.append('  fam_uisettingsmodel::CheckGroup("%s", cases, %d, "%s");' % (rid, g, CLAUSES[g][1][:60].replace('"', "'")))
        tests.append("}\n")
        stmt = M + body
        total = sum(count.values())
        rows.append({
            "id": rid, "key": key, "op": fn, "funcs": funcs, "test": "extra::" + tname, "statement": stmt, "split_id": "D8-BLENDER-SPLITB-%d" % (9801 + n),
            "rest": rest, "counts": count,
            "corpus": "%d scripted cases (%d main, %d edge, %d refusal, %d undo and redo) run against the kernel model, expected transcripts from tools/xo/family_harness/oracle_uisettings.py" % (total, count[1], count[2], count[3], count[4]),
            "tolerance": {"class": "EXACT", "threshold": "every transcript line is compared as exact text; floats are printed with 12 significant digits"},
            "clauses": [{"id": CLAUSES[g][0], "text": CLAUSES[g][1]} for g in (1, 2, 3, 4) if count[g]],
            "notes": "P2 census44 2026-12-30: table-driven family test (tests/extra/fam_uisettingsmodel_tests.cpp, data from tools/xo/family_harness/gen_uisettings.py and oracle_uisettings.py) of the kernel function(s) %s in dino8-kernel/src/uisettings_sq44.cpp; statement narrowed to the model's own closed rules, equality with the reference application stays in %s." % (funcs, "D8-BLENDER-SPLITB-%d" % (9801 + n)),
        })
    data.append("}  // namespace fam_uisettingsmodel")
    out = os.path.join(ROOT, "dino8-kernel", "tests", "extra")
    open(os.path.join(out, "data", "fam_uisettingsmodel_data.h"), "w", newline="\n").write("\n".join(data) + "\n")
    open(os.path.join(out, "fam_uisettingsmodel_tests.cpp"), "w", newline="\n").write("\n".join(tests) + "\n")
    json.dump(rows, open(os.path.join(HERE, "uisettings_rows.json"), "w"), indent=1)
    print("rows %d cases %d" % (len(rows), sum(sum(r["counts"].values()) for r in rows)))


main()
