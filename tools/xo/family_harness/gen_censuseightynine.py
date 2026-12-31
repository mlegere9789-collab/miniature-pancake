#!/usr/bin/env python3
"""Generator of the census89 family: writes the data header, the registered tests and the rows JSON from the oracle in
censuseightynine_oracle.py. Run from the repository root:  python3 tools/xo/family_harness/gen_censuseightynine.py
Row table: ROWS below (id, program, item kind, item name, description in the row's words); the register text of each row is
rewritten into a measurable clause set that names this model only; equality with the reference programs stays in the open
remainder rows D8-<PROGRAM>-SPLITB-15nn."""
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import censuseightynine_oracle as O  # noqa: E402

ROOT = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
SPLIT_BASE = 1506
TEST_PREFIX = "extra::FamCensusEightyNine"

RAW = {i: s for i, s in json.load(open(os.path.join(HERE, "censuseightynine_raw.json")))}

IDS_REVIT_TABS = ["D8-REVIT-CENSUS-%04d" % n for n in range(2249, 2263)]
ROWS = []  # (id, program, kind, name)
for n, t in zip(range(2249, 2263), O.TABS):
    ROWS.append(("D8-REVIT-CENSUS-%04d" % n, "revit", "tab", t))
for n, nm in zip([2263, 2264, 2265, 2266, 2267, 2268, 2269, 2270, 2271, 2272, 2273, 2274, 2276, 2278, 2285, 2286, 2287, 2288],
                 [p[0] for p in O.REVIT_PANELS]):
    ROWS.append(("D8-REVIT-CENSUS-%04d" % n, "revit", "panel", nm))
for n, nm in zip([69, 70, 71, 72, 73, 74, 76, 77, 78, 79, 80, 81, 82, 83, 84, 85, 86, 87], [t[0] for t in O.TOOLBARS][:18]):
    ROWS.append(("D8-SKETCHUP-CENSUS-%04d" % n, "sketchup", "toolbar", nm))
ROWS.append(("D8-ARCHICAD-CENSUS-0042", "archicad", "palette", "Tool Box"))
ROWS.append(("D8-ARCHICAD-CENSUS-0230", "archicad", "toolbar", "Standard Row"))
for n, nm in zip([666, 667, 668, 669], [p[0] for p in O.PAGES]):
    ROWS.append(("D8-ARCHICAD-CENSUS-%04d" % n, "archicad", "panel", nm))
MIN_ROWS = [("D8-REVIT-CENSUS-0969", "cycle"), ("D8-REVIT-CENSUS-0970", "tabs"), ("D8-REVIT-CENSUS-0971", "panel_titles"),
            ("D8-REVIT-CENSUS-0972", "panel_buttons")]
assert len(ROWS) + len(MIN_ROWS) == 60

VIS, ADD, REM, MOV, MIN, CYC, RESET, UNDO, REDO, FILL, LOAD, ROUND = range(12)


def step(op, a="", b=0, c=0):
    return (op, a, b, c)


def item_script(kind, name, buttons):
    key = kind + "." + name
    s = [step(VIS, "FALSE"), step(VIS, " false "), step(VIS, "maybe"), step(VIS, ""), step(VIS, "yes"), step(VIS, "2"),
         step(VIS, "\tOn "), step(VIS, "0"), step(VIS, "1"), step(VIS, "off"), step(VIS, "true"),
         step(UNDO), step(UNDO), step(REDO), step(UNDO), step(UNDO), step(UNDO), step(UNDO), step(UNDO), step(REDO), step(REDO),
         step(MIN, "Tabs"), step(MIN, "bogus"), step(CYC), step(UNDO), step(UNDO), step(UNDO), step(REDO)]
    if kind == "tab":
        s += [step(ADD, "x", -1), step(REM, "x"), step(MOV, "", 0, 0), step(ADD, "", 0), step(VIS, "off"), step(UNDO), step(REDO)]
        s += [step(LOAD, key + ".buttons=a\n"), step(LOAD, key + ".buttons=\n" + key + ".visible= Off\n"),
              step(LOAD, "\n  \n" + key + ".visible=maybe\nbogus line\n" + key + ".colour=red\n=x\n" + key + ".buttons=a,\n"),
              step(RESET), step(UNDO), step(REDO), step(ROUND)]
    else:
        n = len(buttons)
        first, last = buttons[0], buttons[-1]
        q32 = "q" * 32
        s += [step(ADD, "zz_new", -1), step(ADD, "zz_new", -1), step(ADD, "", -1), step(ADD, "a,b", -1), step(ADD, "a=b", -1),
              step(ADD, " pad", -1), step(ADD, "pad ", -1), step(ADD, "\tpad", -1), step(ADD, "pad\t", -1),
              step(ADD, "a\nb", -1), step(ADD, "a\rb", -1), step(ADD, "a\r\nb", -1), step(ADD, "\n", -1), step(ADD, "a\n", -1), step(ADD, "\rb", -1), step(ADD, "q" * 33, -1), step(ADD, q32, 0),
              step(ADD, "zz_p", n + 3), step(ADD, "zz_p", -2), step(ADD, "zz_p", n + 2), step(ADD, "zz_p", n + 1),
              step(ADD, "zz_r", 1), step(UNDO), step(UNDO), step(REDO), step(REM, q32), step(UNDO), step(REDO), step(UNDO),
              step(REM, first), step(REM, "absent"), step(REM, first), step(REM, last),
              step(MOV, "", 0, 3), step(MOV, "", -1, 0), step(MOV, "", 0, n + 5), step(MOV, "", 2, 2), step(MOV, "", 1, 0),
              step(MOV, "", 0, 100), step(MOV, "", 100, 0),
              step(UNDO), step(UNDO), step(REDO), step(RESET), step(RESET), step(UNDO), step(REDO), step(UNDO),
              step(FILL), step(ADD, "overflow", -1), step(ADD, "f1", -1), step(REM, "f40"), step(ADD, "again", 40),
              step(ADD, "again2", 41), step(MOV, "", 39, 0), step(MOV, "", 0, 39), step(MOV, "", 40, 0), step(MOV, "", 0, 40),
              step(RESET), step(UNDO),
              step(LOAD, key + ".buttons=x,y,z\n" + key + ".visible=off\n"),
              step(LOAD, key + ".buttons=a,a\n"), step(LOAD, key + ".buttons=a,,b\n"), step(LOAD, key + ".buttons=,a\n"),
              step(LOAD, key + ".buttons=" + ",".join("b%d" % i for i in range(40)) + "\n"),
              step(LOAD, key + ".buttons=" + ",".join("b%d" % i for i in range(41)) + "\n"),
              step(LOAD, key + ".buttons=" + q32 + "\n"), step(LOAD, key + ".buttons=" + "q" * 33 + "\n"),
              step(LOAD, "ribbon.minimize=PANEL_TITLES\n" + key + ".visible=ON\n"), step(LOAD, "ribbon.minimize=zzz\n"),
              step(LOAD, "bogus\n" + key + ".colour=red\n" + "tab.NoSuch.visible=true\n" + "." + key + ".visible=true\n"
                   + key + ".visible\n" + key + ".visible=maybe\n"),
              step(ADD, "zz_new", -1), step(UNDO), step(UNDO), step(ROUND)]
    return s


def min_script(which):
    s = [step(VIS, "off"), step(ADD, "x", -1), step(REM, "x"), step(MOV, "", 0, 1)]
    if which == "cycle":
        s += [step(CYC)] * 5 + [step(UNDO)] * 3 + [step(REDO), step(UNDO), step(UNDO), step(UNDO), step(UNDO), step(UNDO), step(UNDO), step(REDO)]
        s += [step(MIN, "tabs"), step(CYC), step(CYC), step(CYC), step(CYC)]
        s += [step(LOAD, "ribbon.minimize=panel_buttons\n"), step(CYC), step(CYC), step(ROUND)]
    else:
        word = which
        s += [step(MIN, word), step(MIN, "  " + word.upper() + "\t"), step(MIN, word.capitalize()), step(MIN, word + "x"), step(MIN, ""),
              step(MIN, "tab"), step(MIN, "panel titles"), step(MIN, "1"), step(MIN, "full"), step(UNDO), step(UNDO), step(REDO),
              step(MIN, "panel_buttons"), step(MIN, word), step(UNDO), step(UNDO), step(UNDO), step(UNDO), step(REDO),
              step(LOAD, "ribbon.minimize=" + word + "\n"), step(LOAD, "ribbon.minimize=Tabs \n"), step(LOAD, "ribbon.minimize=nothing\n"),
              step(LOAD, "ribbon.minimize\n"), step(ROUND)]
    return s


def run(script, key):
    """expected record for every step, from the oracle model"""
    m = O.Model()
    out = []
    for op, a, b, c in script:
        ok, msg, num = True, "", 0
        if op == VIS:
            ok, msg = m.set_visible(key, a)
        elif op == ADD:
            ok, msg = m.add(key, a, b)
        elif op == REM:
            ok, msg = m.remove(key, a)
        elif op == MOV:
            ok, msg = m.move(key, b, c)
        elif op == MIN:
            ok, msg = m.set_min(a)
        elif op == CYC:
            ok, msg = m.cycle()
        elif op == RESET:
            ok, msg = m.reset()
        elif op == UNDO:
            ok = m.do_undo()
        elif op == REDO:
            ok = m.do_redo()
        elif op == FILL:
            while len(m.items[key]["buttons"]) < O.MAX_BUTTONS:
                num += 1
                r = m.add(key, "f%d" % num, -1)
                assert r[0]
        elif op == LOAD:
            num = m.load(a)
        elif op == ROUND:
            s = m.save()
            m.set_visible(key, "false")
            num = m.load(s)
        out.append((op, a, b, c, ok, msg, len(m.undo), len(m.redo), num, m.item_lines(key)))
    return out


def cs(s):
    out = []
    for ch in s:
        o = ord(ch)
        if ch == "\\":
            out.append("\\\\")
        elif ch == '"':
            out.append('\\"')
        elif ch == "\n":
            out.append("\\n")
        elif ch == "\t":
            out.append("\\t")
        elif 32 <= o < 127 and ch != "?":
            out.append(ch)
        else:
            assert o < 128
            out.append("\\%03o" % o)
    return '"' + "".join(out) + '"'


DESCR_OVERRIDE = {"D8-REVIT-CENSUS-2261": "ribbon tab for actions on documents kept in a cloud store"}


def descr(rid):
    if rid in DESCR_OVERRIDE:
        return DESCR_OVERRIDE[rid]
    s = RAW[rid]
    m = re.search(r"i\.e\. (.*?)\.?$", s) or re.search(r"that does this: (.*?)\.?$", s) or re.search(r": (.*?)\.?$", s)
    return m.group(1) if m else ""


decls = O.declared()
index_of = {(d["kind"], d["name"]): i for i, d in enumerate(decls)}
KIND_CODE = {"tab": 0, "panel": 1, "toolbar": 2, "palette": 3}

SW = "a typed switch that accepts true, false, 1, 0, on and off in any letter case with blanks around it and refuses every other text with a message that names the item, leaving it as it was"
ITEM_CLAUSES = {
    "c1": "the item is in the declared layout of {n} items, found by its kind and name at its declared place{kids}{btn}",
    "c2": "it is hidden or shown with " + SW + "; a switch to the value it already has changes nothing",
    "c3": "{buttons_clause}",
    "c4": "every change that alters the layout is one undo step and one redo step, a change that alters nothing is not journaled, and a new change clears the redo steps",
    "c5": "the layout saves as one key=value line per field and loads back to the same state, counting the lines it cannot apply (unknown keys, bad values, repeated or over-long button lists) while the valid lines are applied",
    "c6": "reset restores the declared layout, including the shown state and button lists, as one undo step",
}
BTN_CLAUSE = "buttons are added at a position from -1 (the end) to the current count, removed by name and moved between positions 0 to count-1; a name of 1 to 32 characters without commas, equal signs, line breaks or outer blanks is accepted, a repeated name, a bad name, an unknown button, a position outside the range and a 41st button are refused with a message, both sides of each limit pinned"
TAB_CLAUSE = "a tab holds panels, not buttons: adding, removing or moving a button of a tab is refused with a message naming the tab, and a load line that gives a tab buttons is not applied"

rows_out = []
test_blocks = []
data_scripts = []
k_rows = []
row_no = 0


def declared_text(d):
    return d


for rid, prog, kind, name in ROWS:
    d = decls[index_of[(kind, name)]]
    key = kind + "." + name
    kids = O.children(name) if kind in ("tab", "palette") else []
    script = run(item_script(kind, name, d["buttons"]), key)
    row_no += 1
    parent_txt = ""
    if d["parent"]:
        parent_txt = ", under the parent %s" % ("tab " if any(x["kind"] == "tab" and x["name"] == d["parent"] for x in decls) else "palette ") + '"%s"' % d["parent"]
    kids_txt = ", holding the panels " + ", ".join(kids) if kids else ""
    btn_txt = ", with the buttons " + ", ".join(d["buttons"]) if d["buttons"] else ""
    clauses = [
        ("c1", "the %s \"%s\" is in the declared layout of %d items at its declared place%s%s%s, found by kind and name; an unknown name is not found" % (kind, name, len(decls), parent_txt, kids_txt, btn_txt)),
        ("c2", "it is hidden or shown with " + SW + "; a switch to the value it already has changes nothing"),
        ("c3", TAB_CLAUSE if kind == "tab" else BTN_CLAUSE),
        ("c4", ITEM_CLAUSES["c4"]),
        ("c5", ITEM_CLAUSES["c5"]),
        ("c6", ITEM_CLAUSES["c6"]),
    ]
    nm = "".join(w.capitalize() for w in re.findall(r"[A-Za-z0-9]+", name))
    tname = "FamCensusEightyNine%s%s" % (kind.capitalize(), nm)
    thing = {"tab": "ribbon tab", "panel": "panel", "toolbar": "toolbar", "palette": "palette"}[kind]
    statement = ("Dino 8 keeps the %s %s (%s) as the %s \"%s\" of its workspace layout model (workspace_layout_censuseightynine.h)%s%s%s: it is hidden and shown "
                 "with a typed switch, %s, every change that alters the layout is one undo step, and the layout saves and loads as key=value lines; the layout is this model's own "
                 "choice pinned by the tests and no statement about any other program." %
                 (name, thing, descr(rid), kind, name, parent_txt, kids_txt, btn_txt,
                  "buttons can be added, removed and moved within declared limits" if kind != "tab" else "and a tab holds panels, not buttons"))
    rows_out.append({"id": rid, "program": prog, "test": TEST_PREFIX + "_" + tname if False else "extra::" + tname, "item": [kind, name],
                     "statement": statement, "clauses": [{"id": c, "text": t} for c, t in clauses], "base": descr(rid),
                     "op": "the workspace layout model of workspace_layout_censuseightynine.h",
                     "rest": "the reference program's own definition of this %s, its look and place in the interface, the commands it runs and equality of its content with the reference program's" % thing})
    data_scripts.append((row_no, script, kind, name, kids))
    tests = "D8_EXTRA_TEST(%s) {\n  using namespace fam_censuseightynine;\n" % tname
    for c, _ in clauses:
        tests += "  // clause: %s %s\n" % (rid, c)
    tests += "  CheckRow(\"%s\", k_decls, k_default_save, k_row_%d);\n}\n" % (rid, row_no)
    test_blocks.append(tests)
    k_rows.append((row_no, index_of[(kind, name)], kids))

MIN_CLAUSES = {
    "cycle": [("c1", "the ribbon minimize state has four values, full, tabs, panel_titles and panel_buttons, and starts at full"),
              ("c2", "one cycle step moves to the next value in that order and from panel_buttons back to full, and is one undo step"),
              ("c3", "undo and redo walk the cycle steps back and forth; the state saves as the line ribbon.minimize and loads back, a bad word on a load line is counted and the state stays full")],
    "tabs": None, "panel_titles": None, "panel_buttons": None,
}
for rid, which in MIN_ROWS:
    script = run(min_script(which), "")
    row_no += 1
    if which == "cycle":
        clauses = MIN_CLAUSES["cycle"]
        what = "cycles the ribbon among the four minimize states in order"
        thing = "ribbon minimize cycle"
    else:
        clauses = [("c1", "the minimize state \"%s\" is one of the four states full, tabs, panel_titles and panel_buttons" % which),
                   ("c2", "it is set from its word in any letter case with blanks around and every other text (other words, empty text, digits, a word with a letter added) is refused with a message that names ribbon.minimize and the accepted words, leaving the state as it was; setting the state it already has changes nothing"),
                   ("c3", "each change of state is one undo step and one redo step, and the state saves as the line ribbon.minimize and loads back, counting the lines it cannot apply")]
        what = "sets the ribbon minimize state %s from its word" % which
        thing = "ribbon minimize state"
    fdesc = descr(rid)
    statement = ("Dino 8 keeps the minimize function%s as the ribbon minimize state of its workspace layout model (workspace_layout_censuseightynine.h): %s; "
                 "undo and redo walk its changes and it saves and loads as the line ribbon.minimize; the model's own choice pinned by the tests and no statement about any other program." % ((" (%s)" % fdesc) if fdesc else "", what))
    tname = "FamCensusEightyNineMinimize%s" % "".join(w.capitalize() for w in which.split("_"))
    rows_out.append({"id": rid, "program": "revit", "test": "extra::" + tname, "item": ["minimize", which], "statement": statement,
                     "clauses": [{"id": c, "text": t} for c, t in clauses], "base": descr(rid),
                     "op": "the workspace layout model of workspace_layout_censuseightynine.h",
                     "rest": "the reference program's own look of this ribbon state, the keys and clicks that reach it and equality of what it shows with the reference program's"})
    data_scripts.append((row_no, script, "minimize", which, []))
    tests = "D8_EXTRA_TEST(%s) {\n  using namespace fam_censuseightynine;\n" % tname
    for c, _ in clauses:
        tests += "  // clause: %s %s\n" % (rid, c)
    tests += "  CheckRow(\"%s\", k_decls, k_default_save, k_row_%d);\n}\n" % (rid, row_no)
    test_blocks.append(tests)
    k_rows.append((row_no, -1, []))

# split ids and notes
for i, r in enumerate(rows_out):
    r["split_id"] = "D8-%s-SPLITB-%04d" % (r["program"].upper(), SPLIT_BASE + i)
    r["corpus"] = "fam_censuseightynine_tests.cpp with data/fam_censuseightynine_data.h (gen_censuseightynine.py): one scripted run of the layout model per row, expectations from the Python oracle censuseightynine_oracle.py"
    r["tolerance"] = {"class": "EXACT", "threshold": "kinds, names, parents, button lists, messages, undo and redo depths, counts and saved texts compared exactly"}
    r["notes"] = ("P2 census89 2026-12-31: test %s in dino8-kernel/tests/extra/fam_censuseightynine_tests.cpp, scripts and expectations from tools/xo/family_harness/gen_censuseightynine.py "
                  "(independent Python oracle censuseightynine_oracle.py with its own spec table); the claim is the workspace layout model of workspace_layout_censuseightynine.h only, "
                  "equality with the reference program is the open remainder row %s." % (r["test"], r["split_id"]))

# data header
H = ["// GENERATED by tools/xo/family_harness/gen_censuseightynine.py - do not edit; regenerate with the script.",
     "// Expected values come from tools/xo/family_harness/censuseightynine_oracle.py (an independent Python model with its own spec table).",
     "#pragma once", "", "#include <string>", "#include <vector>", "", '#include "../fam_censuseightynine_types.h"', "", "namespace fam_censuseightynine {", ""]
H.append("inline const std::vector<ItemDecl> k_decls = {")
for d in decls:
    H.append("    {%d, %s, %s, {%s}}," % (KIND_CODE[d["kind"]], cs(d["name"]), cs(d["parent"]), ", ".join(cs(b) for b in d["buttons"])))
H.append("};")
H.append("inline const std::string k_default_save = %s;" % cs(O.Model().save()))
H.append("")
for no, script, kind, name, kids in data_scripts:
    H.append("inline const std::vector<Step> k_script_%d = {" % no)
    for op, a, b, c, ok, msg, u, r, num, lines in script:
        H.append("    {%d, %s, %d, %d, %s, %s, %d, %d, %d, %s}," % (op, cs(a), b, c, "true" if ok else "false", cs(msg), u, r, num, cs(lines)))
    H.append("};")
for no, item, kids in k_rows:
    H.append("inline const RowDecl k_row_%d = {%d, {%s}, &k_script_%d};" % (no, item, ", ".join(cs(k) for k in kids), no))
H += ["", "}  // namespace fam_censuseightynine", ""]
open(os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censuseightynine_data.h"), "w", newline="\n").write("\n".join(H))

T = ["// GENERATED by tools/xo/family_harness/gen_censuseightynine.py - do not edit; regenerate with the script.",
     "// One registered test per Register row; each runs the row's declared-layout check and its script from data/fam_censuseightynine_data.h.",
     '#include "data/fam_censuseightynine_data.h"', '#include "fam_censuseightynine_support.h"', '#include "test_registry.h"', ""]
open(os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censuseightynine_tests.cpp"), "w", newline="\n").write("\n".join(T) + "\n" + "\n".join(test_blocks))
json.dump(rows_out, open(os.path.join(HERE, "censuseightynine_rows.json"), "w"), indent=1)
print("rows", len(rows_out), "steps", sum(len(s[1]) for s in data_scripts))
