#!/usr/bin/env python3
"""Generator of the census37 family (drafting, interface and export settings of the 2D drafting registry): writes
dino8-kernel/tests/extra/data/fam_censusthirtyseven_data.h, fam_censusthirtyseven_tests.cpp and tools/xo/family_harness/censusthirtyseven_rows.json.

The oracle is independent of the C++: the setting table below is typed again here from the row texts (name, kind, default values, bounds, rule, read-only and
drawing-saved flags), and the expected outcome of every input is computed by a separate Python model of the registry rules (whole-number and real parsing
by regular expression, bounds, the three text rules written out below, the "%.17g" text form of numbers, the drawing text and its reload). The C++ test
reads only the case data this script writes; the implementation's own table is in cad2d_sysvars.h and is not read here.
Run from the repository root: python3 tools/xo/family_harness/gen_censusthirtyseven.py"""
import json
import math
import os
import re

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
OK, UNKNOWN, READONLY, BADTYPE, OUTOFRANGE = 0, 1, 2, 3, 4
INT, REAL, TEXT = 0, 1, 2
VIA_TEXT, VIA_NUMBER, VIA_INTERNAL = 0, 1, 2

# name: (row number, kind, default imperial, default metric, low, high, low_excluded, rule, read_only, saved, meaning of the setting in plain words)
S = {}


def add(num, name, kind, di, lo=None, hi=None, excl=False, rule=None, ro=False, saved=False, dm=None, meaning=""):
    S[name] = dict(num=num, name=name, kind=kind, di=di, dm=di if dm is None else dm, lo=lo, hi=hi, excl=excl, rule=rule, ro=ro, saved=saved, meaning=meaning)


add(196, "3DDWFPREC", INT, 1, 1, 4, meaning="precision level of three-dimensional published output")
add(207, "ATTDIA", INT, 1, 0, 1, saved=True, meaning="whether attribute values are asked for in a dialog (1) or on the command line (0)")
add(233, "CENTERLTSCALE", REAL, 1.0, 0, None, excl=True, saved=True, meaning="linetype scale of centre lines")
add(253, "COORDS", INT, 1, 0, 2, meaning="style of the coordinate readout on the status bar")
add(269, "DIASTAT", INT, 1, 0, 1, ro=True, meaning="how the last dialog was closed (0 cancelled, 1 confirmed), reported by the application")
add(279, "DIMANNO", INT, 0, 0, 1, ro=True, saved=True, meaning="whether the current dimension style is annotative, reported by the application")
add(300, "DIMLTEX1", TEXT, "BYBLOCK", rule="ltype", saved=True, meaning="linetype of the first extension line")
add(301, "DIMLTEX2", TEXT, "BYBLOCK", rule="ltype", saved=True, meaning="linetype of the second extension line")
add(302, "DIMLTYPE", TEXT, "BYBLOCK", rule="ltype", saved=True, meaning="linetype of the dimension line")
add(345, "EXPORTMODELSPACE", INT, 0, 0, 2, meaning="which part of model space is exported to document formats")
add(368, "GFCLR1", TEXT, "0,0,255", rule="color", saved=True, meaning="first gradient colour as red,green,blue")
add(369, "GFCLR2", TEXT, "255,255,255", rule="color", saved=True, meaning="second gradient colour as red,green,blue")
add(370, "GFCLRLUM", REAL, 0.5, 0, 1, saved=True, meaning="tint or shade value of a one-colour gradient, from 0 to 1")
add(371, "GFCLRSTATE", INT, 0, 0, 1, saved=True, meaning="whether a gradient has one colour (0) or two (1)")
add(372, "GFSHIFT", INT, 0, 0, 1, saved=True, meaning="whether a gradient is centred (0) or shifted (1)")
add(392, "HPBOUNDRETAIN", INT, 0, 0, 1, saved=True, meaning="whether the boundary objects of a new hatch are kept")
add(393, "HPDOUBLE", INT, 0, 0, 1, saved=True, meaning="whether a user-defined hatch pattern is doubled")
add(395, "HPISLANDDETECTIONMODE", INT, 1, 0, 2, saved=True, meaning="how islands inside a hatch boundary are treated")
add(397, "HPORIGINMODE", INT, 0, 0, 4, saved=True, meaning="how the origin of a new hatch is chosen")
add(399, "HPSPACE", REAL, 1.0, 0, None, excl=True, saved=True, dm=25.0, meaning="spacing of the lines of a user-defined hatch")
add(414, "LAYERDLGMODE", INT, 1, 0, 1, meaning="whether the layer manager opens as a dialog (0) or a palette (1)")
add(423, "LOCKUI", INT, 0, 0, 15, meaning="which interface parts (as a bit code of 4 bits) are locked in place")
add(435, "LTGAPSELECTION", INT, 0, 0, 1, saved=True, meaning="whether the gaps of a dashed linetype can be picked")
add(442, "MIRRHATCH", INT, 1, 0, 1, saved=True, meaning="whether mirroring an object also reflects its hatch pattern")
add(446, "MTEXTTOOLBAR", INT, 2, 0, 2, meaning="display mode of the text formatting toolbar")
add(464, "OBSCUREDLTYPE", TEXT, "HIDDEN", rule="ltype", saved=True, meaning="linetype of obscured lines")
add(468, "OPMSTATE", INT, 0, 0, 1, ro=True, meaning="whether the properties palette is open, reported by the application")
add(469, "OSNAPHATCH", INT, 0, 0, 1, meaning="whether object snap also works on hatch objects")
add(472, "PALETTEOPAQUE", INT, 0, 0, 1, meaning="whether palettes can be made translucent")
add(476, "PDFSHX", INT, 0, 0, 1, meaning="whether stroked text is stored as comments in a PDF export")
add(481, "PLOTLEGACY", INT, 0, 0, 1, meaning="whether the older plot dialog is used")
add(483, "PLQUIET", INT, 0, 0, 1, meaning="whether plot dialogs are suppressed in scripts")
add(488, "POPUPS", INT, 1, 0, 1, ro=True, meaning="whether the display driver supports dialogs, reported by the application")
add(492, "PROPOBJLIMIT", INT, 25000, 0, 32767, meaning="the most objects the properties palette will show")
add(510, "RIBBONCONTEXTSELECT", INT, 0, 0, 2, meaning="how contextual ribbon tabs appear on selection")
add(511, "RIBBONDOCKEDHEIGHT", INT, 0, 0, 4000, meaning="height of the horizontally docked ribbon in pixels")
add(512, "RIBBONSELECTMODE", INT, 0, 0, 1, meaning="whether the ribbon stays on its tab after a selection")
add(513, "RIBBONSTATE", INT, 0, 0, 1, ro=True, meaning="whether the ribbon is open, reported by the application")
add(531, "SHOWPAGESETUPFORNEWLAYOUTS", INT, 0, 0, 1, saved=True, meaning="whether the page setup dialog opens for a new layout")
add(543, "SPLINETYPE", INT, 1, 0, 1, saved=True, meaning="kind of curve a polyline edit makes from a spline fit (0 quadratic, 1 cubic)")
add(552, "STEPSIZE", REAL, 1.0, 0, None, excl=True, dm=25.0, meaning="step length in walk mode")
add(553, "STEPSPERSEC", REAL, 2.0, 0, 30, excl=True, meaning="steps per second in walk mode, above 0 and up to 30")
add(557, "TBCUSTOMIZE", INT, 1, 0, 1, meaning="whether toolbars can be rearranged by dragging")
add(569, "TPSTATE", INT, 0, 0, 1, ro=True, meaning="whether the tool palettes window is open, reported by the application")
add(610, "VSINTERSECTIONLTYPE", TEXT, "CONTINUOUS", rule="ltype", saved=True, meaning="linetype of intersection edges of a flattened view")
add(619, "VSOBSCUREDLTYPE", TEXT, "HIDDEN", rule="ltype", saved=True, meaning="linetype of obscured edges of a flattened view")
add(635, "WSAUTOSAVE", INT, 0, 0, 1, meaning="whether workspace changes are saved automatically")
add(636, "WSCURRENT", TEXT, "Drafting", rule="wsname", meaning="name of the current workspace")


# Rows withdrawn from this batch (another branch already claims them); their remainder ids are not reused, the other rows keep their numbers.
DROPPED = (207, 279, 392, 393, 399, 446, 472, 511, 636)
ORIGINAL_ORDER = [sp["num"] for sp in S.values()]
for _n in [k for k, v in S.items() if v["num"] in DROPPED]:
    del S[_n]


# ---------------------------------------------------------------- oracle
def rule_ltype(s):
    if not re.fullmatch(r"[A-Za-z0-9_$\-]{1,31}", s):
        return None
    return s.upper()


def rule_color(s):
    parts = s.split(",")
    if len(parts) != 3:
        return None
    nums = []
    for p in parts:
        m = re.fullmatch(r"[ \t]*([0-9]+)[ \t]*", p)
        if not m or int(m.group(1)) > 255:
            return None
        nums.append(int(m.group(1)))
    return "%d,%d,%d" % tuple(nums)


def rule_ws(s):
    if not (1 <= len(s) <= 63) or s[0] == " " or s[-1] == " ":
        return None
    if any(ord(c) < 32 or ord(c) > 126 or c in ",;" for c in s):
        return None
    return s


RULES = {"ltype": rule_ltype, "color": rule_color, "wsname": rule_ws}
WS = " \t\n\r\f\v"


def g17(v):
    return "%.17g" % v


def put(sp, text):
    """returns (result, canonical stored text)"""
    t = text.strip(WS)
    if sp["kind"] == TEXT:
        c = RULES[sp["rule"]](text)
        return (OUTOFRANGE, None) if c is None else (OK, c)
    if sp["kind"] == INT:
        if not re.fullmatch(r"[+-]?[0-9]+", t):
            return BADTYPE, None
        v = float(int(t))
    else:
        if not re.fullmatch(r"[+-]?([0-9]+\.?[0-9]*|\.[0-9]+)([eE][+-]?[0-9]+)?", t):
            return BADTYPE, None
        v = float(t)
        if not math.isfinite(v):
            return BADTYPE, None
    if sp["lo"] is not None and not (v > sp["lo"] if sp["excl"] else v >= sp["lo"]):
        return OUTOFRANGE, None
    if sp["hi"] is not None and not v <= sp["hi"]:
        return OUTOFRANGE, None
    return OK, g17(v)


def default_text(sp, metric):
    d = sp["dm"] if metric else sp["di"]
    return d if sp["kind"] == TEXT else g17(float(d))


def apply_set(sp, current, via, text):
    """outcome of one setting attempt on a store whose value now is `current`: (result, value after)"""
    if via == VIA_NUMBER:
        if sp["kind"] == TEXT:
            return BADTYPE, current
        if sp["ro"]:
            return READONLY, current
        return_text = g17(float(text))  # the C++ passes the number through "%.17g"
        res, c = put(sp, return_text)
        return (OK, c) if res == OK else (res, current)
    if via == VIA_TEXT and sp["ro"]:
        return READONLY, current
    res, c = put(sp, text)
    return (OK, c) if res == OK else (res, current)


# ---------------------------------------------------------------- inputs
def ints_for(sp):
    lo, hi = sp["lo"], sp["hi"]
    good = [str(lo), str(hi), str((lo + hi) // 2), " %d " % hi, "\t%d" % lo]
    bad_range = [str(lo - 1), str(hi + 1), str(hi * 10 + 7), "-1000000"] if lo != -1000000 else [str(lo - 1)]
    bad_type = ["abc", "", "1.5", "0x1", "1,2", "--1", "9a"]
    return good, bad_range, bad_type


def reals_for(sp):
    lo, hi, excl = sp["lo"], sp["hi"], sp["excl"]
    good, bad_range = [], []
    if excl:
        good += ["0.001", "1e-9", ".5"]
        bad_range += ["0", "-0.001", "-1e-9"]
    else:
        good += [repr(float(lo)), "0.001" if lo == 0 else repr(lo + 0.001)]
        bad_range += [repr(lo - 0.001)]
    if hi is not None:
        good += [repr(float(hi)), repr(hi * 0.999)]
        bad_range += [repr(hi * 1.001), repr(hi + 1.0)]
    else:
        good += ["24.5", "1e6", " 7 "]
    bad_type = ["abc", "", "nan", "inf", "-inf", "1e999", "1.2.3", "1,5"]
    return good, bad_range, bad_type


TEXT_INPUTS = {
    "ltype": (["DASHED", "dashdot", "ACAD_ISO02W100", "a", "A" * 31, "x$-_9", "BYLAYER", "z", "Z", "az", "AZ09", "a-z"], ["", "A" * 32, "DASH ED", "DA.SH", "DASH,ED", "dash\u00e9", "line;1", "-" * 40, "@", "[", "`", "{", "/", ":", "A@", "a{", "A[", "0/", "9:", "\x7f", "!"]),
    "color": (["10,20,30", "0,0,0", "255,255,255", " 1 , 2,3\t", "007,08,9", "255,0,128", "1 ,2,3", "1,2 ,3", "1,2,3 ", " 1,2,3", "1,\t2\t,3", "9,9,9\t"], ["10,20", "10,20,30,40", "256,0,0", "0,300,0", "0,0,1000", "-1,0,0", "+1,2,3", "1,,3", ",,", "", "red", "1, ,3", " ,1,2", "1,2, ", ",1,2", "1,2,", "1.5,2,3", "99999999999999999999,0,0"]),
    "wsname": (["Modeling", "A", "My workspace 2", "x" * 63, "a-b_c.d", "~", "a~", "!x", " "[:0] + "a b"], ["", "x" * 64, " lead", "trail ", "a,b", "a;b", "tab\there", "caf\u00e9", "~~~~ \x7f"]),
}


def make_cases(sp):
    """list of (group, via, input text, result, value after) for c2 (accepted) and c3 (refused); the first set is the seed that makes the value non-default"""
    cases = []
    if sp["kind"] == TEXT:
        good, bad = TEXT_INPUTS[sp["rule"]]
        bad_range, bad_type = bad, []
    elif sp["kind"] == INT:
        good, bad_range, bad_type = ints_for(sp)
    else:
        good, bad_range, bad_type = reals_for(sp)
    return good, bad_range, bad_type


def pick_seed(sp):
    if sp["kind"] == TEXT:
        return {"ltype": "ISO_DASH" if sp["di"] != "ISO_DASH" else "DOTTED", "color": "12,34,56", "wsname": "Review"}[sp["rule"]]
    if sp["kind"] == INT:
        v = sp["lo"] if sp["di"] != sp["lo"] else sp["hi"]
        return str(v)
    for v in ("17.25", "0.75"):
        if put(sp, v)[0] == OK and float(v) != sp["di"]:
            return v
    raise ValueError


def build_cases(sp):
    seed = pick_seed(sp)
    seed_res, seed_after = put(sp, seed)
    assert seed_res == OK
    good, bad_range, bad_type = make_cases(sp)
    out2, out3 = [], []
    if sp["ro"]:
        # read-only: text and number setting refused, the application's own update takes the same values as an ordinary setting would
        cur = seed_after
        for txt in good[:3]:
            out2.append((VIA_TEXT, txt, READONLY, cur))
        out2.append((VIA_NUMBER, good[0], READONLY, cur))
        for txt in good:
            res, aft = apply_set(sp, cur, VIA_INTERNAL, txt)
            out2.append((VIA_INTERNAL, txt, res, aft))
        for txt in bad_range + bad_type:
            res, aft = apply_set(sp, cur, VIA_INTERNAL, txt)
            out3.append((VIA_INTERNAL, txt, res, aft))
        return seed, seed_after, out2, out3
    for txt in good:
        res, aft = apply_set(sp, seed_after, VIA_TEXT, txt)
        out2.append((VIA_TEXT, txt, res, aft))
    if sp["kind"] != TEXT:
        for txt in [g for g in good if g.strip() == g][:4]:
            res, aft = apply_set(sp, seed_after, VIA_NUMBER, txt)
            out2.append((VIA_NUMBER, txt, res, aft))
        for txt in bad_range[:2]:
            res, aft = apply_set(sp, seed_after, VIA_NUMBER, txt)
            out3.append((VIA_NUMBER, txt, res, aft))
        if sp["kind"] == INT:
            res, aft = apply_set(sp, seed_after, VIA_NUMBER, "1.5")
            out3.append((VIA_NUMBER, "1.5", res, aft))
    else:
        res, aft = apply_set(sp, seed_after, VIA_NUMBER, "0")
        out3.append((VIA_NUMBER, "0", res, aft))
    for txt in bad_range + bad_type:
        res, aft = apply_set(sp, seed_after, VIA_TEXT, txt)
        out3.append((VIA_TEXT, txt, res, aft))
    return seed, seed_after, out2, out3


def persist(sp, seed_after):
    """c4 expectations: drawing text line, value after reload into a fresh store, value of a store holding the seed after loading an empty text"""
    d = default_text(sp, False)
    shown = d if sp["ro"] else seed_after  # a read-only setting shows what the application stored (set below through the application's own update)
    shown = seed_after
    line = ("%s=%s" % (sp["name"], shown)) if sp["saved"] else ""
    if sp["ro"]:
        fresh = d
    else:
        fresh = seed_after if sp["saved"] else d
    kept = d if sp["saved"] else seed_after
    return line, fresh, kept


# ---------------------------------------------------------------- emission
def cs(s):
    return json.dumps(s, ensure_ascii=True).replace("\\u007f", "\\x7f")


def clause_texts(sp):
    ro = sp["ro"]
    txt = sp["kind"] == TEXT
    c = [("c1", "the setting exists with the declared type and the imperial and metric defaults, and an unknown name next to it is reported as unknown"),
         ("c2", "the application's own update takes every declared value and the text and number setting is refused as read-only" if ro else ("every value of the rule is accepted by text and read back in its canonical form" if txt else "every declared value, at and just inside each bound, is accepted by text and by number and read back in its canonical form")),
         ("c3", "text that breaks the rule is refused as out of range and a number setting of the text setting as the wrong type, the value staying as it was" if txt else "values outside the declared range are refused as out of range and text that is not a value of the type as of the wrong type, the value staying as it was"),
         ("c4", "the drawing text %s and a reload gives the %s" % ("holds the value" if sp["saved"] else "does not hold the setting", "stored value back (the application's own value is not restored by a reload)" if sp["ro"] else ("stored value back, and a reload without it restores the default" if sp["saved"] else "setting as it was, a reload leaves it alone")))]
    return [{"id": i, "text": t} for i, t in c]


def kind_word(sp):
    if sp["kind"] == TEXT:
        return {"ltype": "a linetype name (1 to 31 letters, digits, underscore, dollar sign or hyphen, stored in upper case)", "color": "a true colour of three whole numbers 0 to 255 stored as red,green,blue", "wsname": "a workspace name (1 to 63 printable characters without comma, semicolon or an outer blank)"}[sp["rule"]]
    if sp["kind"] == INT:
        return "a whole number from %d to %d" % (sp["lo"], sp["hi"])
    if sp["excl"] and sp["hi"] is None:
        return "a real number above 0"
    if sp["excl"]:
        return "a real number above 0 and at most %g" % sp["hi"]
    return "a real number from %g to %g" % (sp["lo"], sp["hi"])


def statement(sp):
    d = default_text(sp, False)
    dm = default_text(sp, True)
    defs = ("default %s" % (d if sp["kind"] == TEXT else ("%g" % float(d)))) if d == dm else ("default %s in imperial and %s in metric drawings" % (d if sp["kind"] == TEXT else "%g" % float(d), dm if sp["kind"] == TEXT else "%g" % float(dm)))
    sv = "In the kernel's system-variable registry (cad2d_sysvars.h) the %s setting (%s) exists as %s with %s; " % (sp["name"], sp["meaning"], kind_word(sp), defs)
    if sp["ro"]:
        sv += "the user cannot set it (a text or number setting is refused as read-only) while the application's own update takes the declared values; "
    else:
        if sp["kind"] == TEXT:
            sv += "setting it by text accepts exactly that rule and refuses text that breaks it as out of range, a number setting of it is refused as the wrong type, and a refusal leaves the value as it was; "
        else:
            sv += "setting it accepts exactly that domain (by text or by number) and refuses a value out of range or not of the type with a distinct error, leaving the value as it was; "
    if sp["saved"]:
        sv += "it is written to the drawing text%s and a reload restores it (a reload of text without it restores the default)" % (" as the application stored it" if sp["ro"] else "")
    else:
        sv += "it belongs to the session, so it is not written to the drawing text and a reload leaves it alone"
    return sv


REST = "the reference application's own definition and effect of the setting (what the interface does with it), the exact set of values it takes, undo and redo of a change, and equality of its behaviour with the reference application's"


def camel(name):
    return name[0] + name[1:].lower() if not name[0].isdigit() else "N" + name


def build():
    out = ["// GENERATED by tools/xo/family_harness/gen_censusthirtyseven.py - do not edit; regenerate with the script.",
           "// Case tables of the census37 family. Every expected outcome comes from the Python oracle of the generator, which has its own copy of the setting table.",
           "#pragma once", "", '#include "../fam_censusthirtyseven_types.h"', "", "namespace fam_censusthirtyseven {", "", "inline const std::vector<VarSpec>& Specs() {", "  static const std::vector<VarSpec> specs = {"]
    rows = []
    for name, sp in S.items():
        seed, seed_after, c2, c3 = build_cases(sp)
        line, fresh, kept = persist(sp, seed_after)
        rid = "D8-AUTOCAD-CENSUS-%04d" % sp["num"]
        cases = [("c2", v, t, r, a) for (v, t, r, a) in c2] + [("c3", v, t, r, a) for (v, t, r, a) in c3]
        cs_ = ", ".join("{%s, %d, %s, %d, %s}" % (cs(g), v, cs(t), r, cs(a)) for (g, v, t, r, a) in cases)
        out.append("      {%s, %s, %d, %d, %d, %s, %s, %s, %s, %s, %s, %s, {%s}}," % (cs(rid), cs(name), sp["kind"], 1 if sp["ro"] else 0, 1 if sp["saved"] else 0, cs(default_text(sp, False)), cs(default_text(sp, True)), cs(seed), cs(seed_after), cs(line), cs(fresh), cs(kept), cs_))
        rows.append((rid, sp, len(c2), len(c3)))
    out += ["  };", "  return specs;", "}", "", "}  // namespace fam_censusthirtyseven", ""]
    return "\n".join(out), rows


def main():
    data, rows = build()
    tests = ["// GENERATED by tools/xo/family_harness/gen_censusthirtyseven.py - do not edit; regenerate with the script.",
             "// One registered test per Register row; each runs only its own row's cases from data/fam_censusthirtyseven_data.h through fam_censusthirtyseven_support.h.",
             '#include "data/fam_censusthirtyseven_data.h"', '#include "fam_censusthirtyseven_support.h"', '#include "test_registry.h"', ""]
    rows_json = []
    for _, (rid, sp, n2, n3) in enumerate(rows):
        i = ORIGINAL_ORDER.index(sp["num"])
        tname = "FamCensusThirtySeven" + camel(sp["name"])
        tests.append("D8_EXTRA_TEST(%s) {" % tname)
        for g, fn in (("c1", "CheckDefaults"), ("c2", "CheckAccepted"), ("c3", "CheckRefused"), ("c4", "CheckPersistence")):
            tests.append("  // clause: %s %s" % (rid, g))
            tests.append('  fam_censusthirtyseven::%s("%s");' % (fn, rid))
        tests.append("}\n")
        sid = "D8-AUTOCAD-SPLITB-%d" % (9101 + i)
        rows_json.append({"id": rid, "split_id": sid, "test": "extra::" + tname, "program": "autocad", "setting": sp["name"], "op": "the registry setting %s" % sp["name"],
                          "statement": statement(sp), "corpus": "fam_censusthirtyseven_tests.cpp with data/fam_censusthirtyseven_data.h (gen_censusthirtyseven.py): %d accepted-value cases, %d refused-value cases, defaults in both unit systems and the drawing-text round trip of %s; expected values from a Python oracle with its own copy of the setting table" % (n2, n3, sp["name"]),
                          "tolerance": {"class": "EXACT", "threshold": "result codes, canonical value text, drawing-text lines and defaults equal exactly"},
                          "clauses": clause_texts(sp), "rest": REST,
                          "notes": "P2 census37 2026-12-30: narrowed to the registry setting %s of cad2d_sysvars.h; the reference application's own behaviour stays in %s." % (sp["name"], sid)})
    open(os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censusthirtyseven_data.h"), "w").write(data)
    open(os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censusthirtyseven_tests.cpp"), "w").write("\n".join(tests))
    json.dump(rows_json, open(os.path.join(ROOT, "tools", "xo", "family_harness", "censusthirtyseven_rows.json"), "w"), indent=1)
    print("rows", len(rows_json))


main()
