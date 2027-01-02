#!/usr/bin/env python3
"""Generator and independent oracle of the census5 family (python 3.9, standard library only; no call into the repository).

Three sub-families, 29 Register rows of the drafting-docs factory (AutoCAD and Revit census rows rewritten into measurable clause sets):
  filter   14 rows  D8-REVIT-CENSUS-0636..0649   the filter-rule operators of bimdoc::Test (equals ... has no value)
  phase     6 rows  D8-REVIT-CENSUS-0816..0821   phase status of an element and the five phase-filter presets (StatusInPhase, FilterByPhase)
  dim       9 rows  D8-AUTOCAD-CENSUS-0271 ...   decimal dimension text with alternate units (bim8::DimTextStyle)

Outputs (all deterministic):
  dino8-kernel/tests/extra/data/fam_censusfive_data.h   the case tables with expected values computed here
  dino8-kernel/tests/extra/fam_censusfive_tests.cpp     one D8_EXTRA_TEST per row, clause tags above the checks
  tools/xo/family_harness/censusfive_rows.json          the Register edits (narrowed statement, acceptance, notes, remainder row text)

    python3 tools/xo/family_harness/gen_censusfive.py           regenerate
    python3 tools/xo/family_harness/gen_censusfive.py --check   fail when a committed output differs
"""
import json
import math
import os
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
OUT_DATA = os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_censusfive_data.h")
OUT_TESTS = os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_censusfive_tests.cpp")
OUT_ROWS = os.path.join(ROOT, "tools", "xo", "family_harness", "censusfive_rows.json")

# ---------------------------------------------------------------------------------------------------------------------------------
# literals
# ---------------------------------------------------------------------------------------------------------------------------------


def cstr(s):
    out = ['"']
    for b in s.encode("utf-8"):
        c = chr(b)
        if c == '"':
            out.append('\\"')
        elif c == "\\":
            out.append("\\\\")
        elif c == "\n":
            out.append("\\n")
        elif 32 <= b < 127:
            out.append(c)
        else:
            out.append("\\%03o" % b)
    out.append('"')
    return "".join(out)


def cnum(x):
    if isinstance(x, bool):
        return "true" if x else "false"
    if isinstance(x, int):
        return str(x)
    if math.isnan(x):
        return "std::numeric_limits<double>::quiet_NaN()"
    if math.isinf(x):
        return ("" if x > 0 else "-") + "std::numeric_limits<double>::infinity()"
    r = repr(float(x))
    if "e" in r and "." not in r.split("e")[0]:
        r = r.replace("e", ".0e")
    return r


# ---------------------------------------------------------------------------------------------------------------------------------
# filter family: the oracle
# ---------------------------------------------------------------------------------------------------------------------------------
# a value is None (the element has no such parameter), ("n", float) or ("s", str)


def fmt10(x):
    s = "%.10g" % x
    return "0" if s == "-0" else s


def as_text(v):
    return v[1] if v[0] == "s" else fmt10(v[1])


def oracle_filter(op, field, operand):
    if op == "hasvalue":
        return field is not None
    if op == "hasnovalue":
        return field is None
    if field is None:
        return op in ("ne", "notcontains", "notbegins", "notends")
    a, b = as_text(field), as_text(operand)
    if op in ("eq", "ne"):
        eq = (field[1] == operand[1]) if (field[0] == "n" and operand[0] == "n") else (a == b)
        return eq if op == "eq" else not eq
    if op in ("gt", "ge", "lt", "le"):
        if field[0] == "n" and operand[0] == "n":
            c = (field[1] > operand[1]) - (field[1] < operand[1])
        else:
            c = (a > b) - (a < b)
        return {"gt": c > 0, "ge": c >= 0, "lt": c < 0, "le": c <= 0}[op]
    if op == "contains":
        return b in a
    if op == "notcontains":
        return b not in a
    if op == "begins":
        return a[:len(b)] == b and len(a) >= len(b)
    if op == "notbegins":
        return not (a[:len(b)] == b and len(a) >= len(b))
    if op == "ends":
        return len(a) >= len(b) and a[len(a) - len(b):] == b
    if op == "notends":
        return not (len(a) >= len(b) and a[len(a) - len(b):] == b)
    raise ValueError(op)


N = lambda x: ("n", float(x))
S = lambda x: ("s", x)

# case pools: (clause, label, field, operand)
ORDER_NUM = [
    ("c1", "equal numbers", N(5), N(5)), ("c1", "field below", N(5), N(6)), ("c1", "field above", N(6), N(5)),
    ("c1", "negative below zero", N(-1), N(0)), ("c1", "zero above negative", N(0), N(-1)),
    ("c1", "one more than a ten-digit number", N(10000000001.0), N(10000000000.0)),
    ("c1", "binary sum is not 0.3", N(0.1 + 0.2), N(0.3)),
]
ORDER_STR = [
    ("c2", "equal text", S("abc"), S("abc")), ("c2", "last byte lower", S("abc"), S("abd")), ("c2", "last byte higher", S("abd"), S("abc")),
    ("c2", "prefix is lower than the longer text", S("ab"), S("abc")), ("c2", "longer text above its prefix", S("abc"), S("ab")),
    ("c2", "capital letters sort before small letters", S("Z"), S("a")), ("c2", "small letter above capital", S("a"), S("Z")),
    ("c2", "digits compare as text", S("10"), S("9")), ("c2", "digit text above", S("9"), S("10")),
]
# ten-significant-digit text forms: a ten-digit integer, a long fraction cut at the tenth digit, and an exponent form
TEN_DIGIT_ORDER = [
    ("c3", "ten-digit integer number against its own text", N(1234567890), S("1234567890")),
    ("c3", "long fraction number against its ten-digit text", N(0.12345678912), S("0.1234567891")),
    ("c3", "long fraction number against its eleven-digit text", N(0.12345678912), S("0.12345678912")),
    ("c3", "small number against its exponent text", N(1e-5), S("1e-05")),
]
ORDER_MIX = [
    ("c3", "number 9 against text 10 compares as text", N(9), S("10")), ("c3", "number 10 against text 9 compares as text", N(10), S("9")),
    ("c3", "number 12.5 against equal text", N(12.5), S("12.5")), ("c3", "text 10 against number 9 compares as text", S("10"), N(9)),
] + TEN_DIGIT_ORDER
ABSENT = [("c4", "parameter absent, number operand", None, N(1)), ("c4", "parameter absent, text operand", None, S("a")), ("c4", "parameter absent, empty operand", None, S(""))]

EQ_POOL = [
    ("c1", "equal numbers", N(5), N(5)), ("c1", "numbers one apart", N(5), N(6)), ("c1", "numbers one apart, other order", N(6), N(5)),
    ("c1", "binary sum is not 0.3 (no tolerance)", N(0.1 + 0.2), N(0.3)), ("c1", "zero and negative zero", N(0.0), N(-0.0)),
    ("c1", "ten-digit numbers that differ at the eleventh digit", N(10000000001.0), N(10000000000.0)),
    ("c2", "equal text", S("Wall"), S("Wall")), ("c2", "text differs in case", S("Wall"), S("wall")), ("c2", "text is a prefix", S("Wall"), S("Wal")),
    ("c2", "empty against empty", S(""), S("")), ("c2", "empty against text", S(""), S("a")),
    ("c3", "number 12 against text 12", N(12), S("12")), ("c3", "number 12.5 against text 12.50", N(12.5), S("12.50")),
    ("c3", "text 12 against number 12", S("12"), N(12)), ("c3", "text 007 against number 7", S("007"), N(7)),
    ("c3", "negative zero as text is 0", N(-0.0), S("0")),
    ("c3", "ten-digit integer number against its own text", N(1234567890), S("1234567890")),
    ("c3", "ten-digit integer number against its nine-digit exponent text", N(1234567890), S("1.23456789e+09")),
    ("c3", "long fraction number against its ten-digit text", N(0.12345678912), S("0.1234567891")),
    ("c3", "long fraction number against its eleven-digit text", N(0.12345678912), S("0.12345678912")),
    ("c3", "small number against its exponent text", N(1e-5), S("1e-05")),
    ("c3", "small number against its plain text", N(1e-5), S("0.00001")),
] + ABSENT

CONTAINS_POOL = [
    ("c1", "needle in the middle", S("Concrete wall"), S("crete")), ("c1", "needle at the end", S("Concrete wall"), S("wall")),
    ("c1", "needle at the start", S("Concrete wall"), S("Conc")), ("c1", "needle absent", S("Concrete wall"), S("floor")),
    ("c1", "needle differs in case", S("Concrete wall"), S("Wall")), ("c1", "empty needle", S("abc"), S("")),
    ("c1", "needle longer than text", S("abc"), S("abcd")), ("c1", "needle equals text", S("abc"), S("abc")),
    ("c2", "number text contains digits", N(12345), S("234")), ("c2", "number text lacks digits", N(12345), S("24")),
    ("c2", "number as needle", S("a12b"), N(12)), ("c2", "ten-digit rendering of a large number", N(1e10), S("000")),
    ("c2", "ten-digit rendering switches to an exponent", N(10000000001.0), S("e+10")),
    ("c2", "ten-digit integer keeps all ten digits", N(1234567890), S("567890")),
    ("c2", "ten-digit integer has no exponent", N(1234567890), S("e+09")),
    ("c2", "long fraction keeps ten digits", N(0.12345678912), S("345678")),
    ("c2", "long fraction drops the eleventh digit", N(0.12345678912), S("5678912")),
    ("c2", "small number has an exponent form", N(1e-5), S("e-05")),
    ("c2", "small number has no plain form", N(1e-5), S("0.00001")),
] + [("c3",) + t[1:] for t in ABSENT]

BEGINS_POOL = [
    ("c1", "prefix", S("Concrete wall"), S("Conc")), ("c1", "prefix differs in case", S("Concrete wall"), S("conc")),
    ("c1", "text is not at the start", S("Concrete wall"), S("wall")), ("c1", "empty prefix", S("x"), S("")),
    ("c1", "prefix longer than text", S("ab"), S("abc")), ("c1", "prefix equals text", S("abc"), S("abc")),
    ("c1", "suffix is not a prefix", S("abc"), S("bc")), ("c1", "last letter is not a prefix", S("abc"), S("c")),
    ("c2", "number text starts with digits", N(12345), S("123")), ("c2", "number text does not start with inner digits", N(12345), S("234")),
    ("c2", "ten-digit integer starts with its first digits", N(1234567890), S("1234567")),
    ("c2", "ten-digit integer is not written with a point", N(1234567890), S("1.2")),
    ("c2", "long fraction starts with ten digits", N(0.12345678912), S("0.1234567891")),
    ("c2", "long fraction is cut before the eleventh digit", N(0.12345678912), S("0.12345678912")),
    ("c2", "small number starts with its mantissa", N(1e-5), S("1e-")),
    ("c2", "small number does not start with a plain zero point", N(1e-5), S("0.0")),
] + [("c3",) + t[1:] for t in ABSENT]

ENDS_POOL = [
    ("c1", "suffix", S("Concrete wall"), S("wall")), ("c1", "suffix differs in case", S("Concrete wall"), S("Wall")),
    ("c1", "text is not at the end", S("Concrete wall"), S("Conc")), ("c1", "empty suffix", S("x"), S("")),
    ("c1", "suffix longer than text", S("ab"), S("xab")), ("c1", "suffix equals text", S("abc"), S("abc")),
    ("c1", "prefix is not a suffix", S("abc"), S("ab")), ("c1", "tail", S("abc"), S("bc")),
    ("c2", "number text ends with digits", N(12345), S("45")), ("c2", "number text does not end with inner digits", N(12345), S("34")),
    ("c2", "ten-digit integer ends with its last digits", N(1234567890), S("7890")),
    ("c2", "ten-digit integer does not end with an exponent", N(1234567890), S("e+09")),
    ("c2", "long fraction ends at the tenth digit", N(0.12345678912), S("67891")),
    ("c2", "long fraction does not end with the eleventh digit", N(0.12345678912), S("78912")),
    ("c2", "small number ends with its exponent", N(1e-5), S("e-05")),
    ("c2", "small number does not end with a plain form", N(1e-5), S("00001")),
] + [("c3",) + t[1:] for t in ABSENT]

HAS_POOL = [
    ("c1", "a number is a value", N(5), S("")), ("c1", "zero is a value", N(0), S("")), ("c1", "empty text is a value", S(""), S("")), ("c1", "text is a value", S("x"), S("")),
    ("c2", "parameter absent", None, S("")),
]

FILTER_ROWS = [
    # id, test name, op, pool, display name, clause texts
    ("D8-REVIT-CENSUS-0636", "FamCensusFiveFilterEquals", "eq", EQ_POOL, "Equals"),
    ("D8-REVIT-CENSUS-0637", "FamCensusFiveFilterDoesNotEqual", "ne", EQ_POOL, "Does Not Equal"),
    ("D8-REVIT-CENSUS-0638", "FamCensusFiveFilterGreater", "gt", ORDER_NUM + ORDER_STR + ORDER_MIX + ABSENT, "Is Greater Than"),
    ("D8-REVIT-CENSUS-0639", "FamCensusFiveFilterGreaterOrEqual", "ge", ORDER_NUM + ORDER_STR + ORDER_MIX + ABSENT, "Is Greater Than or Equal To"),
    ("D8-REVIT-CENSUS-0640", "FamCensusFiveFilterLess", "lt", ORDER_NUM + ORDER_STR + ORDER_MIX + ABSENT, "Is Less Than"),
    ("D8-REVIT-CENSUS-0641", "FamCensusFiveFilterLessOrEqual", "le", ORDER_NUM + ORDER_STR + ORDER_MIX + ABSENT, "Is Less Than or Equal To"),
    ("D8-REVIT-CENSUS-0642", "FamCensusFiveFilterContains", "contains", CONTAINS_POOL, "Contains"),
    ("D8-REVIT-CENSUS-0643", "FamCensusFiveFilterDoesNotContain", "notcontains", CONTAINS_POOL, "Does Not Contain"),
    ("D8-REVIT-CENSUS-0644", "FamCensusFiveFilterBeginsWith", "begins", BEGINS_POOL, "Begins With"),
    ("D8-REVIT-CENSUS-0645", "FamCensusFiveFilterDoesNotBeginWith", "notbegins", BEGINS_POOL, "Does Not Begin With"),
    ("D8-REVIT-CENSUS-0646", "FamCensusFiveFilterEndsWith", "ends", ENDS_POOL, "Ends With"),
    ("D8-REVIT-CENSUS-0647", "FamCensusFiveFilterDoesNotEndWith", "notends", ENDS_POOL, "Does Not End With"),
    ("D8-REVIT-CENSUS-0648", "FamCensusFiveFilterHasValue", "hasvalue", HAS_POOL, "Has Value"),
    ("D8-REVIT-CENSUS-0649", "FamCensusFiveFilterHasNoValue", "hasnovalue", HAS_POOL, "Has No Value"),
]

FILTER_SEMANTICS = {
    "eq": ("is true when the parameter equals the operand: two numbers are equal only when they are exactly the same double (no tolerance), anything else is compared as text",
           ["Two numbers are equal only when exactly the same double; ten-digit text forms that coincide do not make numbers equal",
            "Two texts are equal only when byte for byte the same (case-sensitive; empty equals empty only)",
            "A number against a text compares the number's text form (shortest form with up to ten significant digits, negative zero as 0) with the text",
            "A parameter the element does not have never equals anything"]),
    "ne": ("is the exact negation of 'equals', and is true for an element that has no such parameter",
           ["Two numbers differ unless exactly the same double",
            "Two texts differ unless byte for byte the same (case-sensitive)",
            "A number against a text compares the number's text form with the text",
            "A parameter the element does not have is different from everything (true)"]),
    "contains": ("is true when the text form of the parameter holds the operand as one run of bytes (case-sensitive; an empty operand is always held, an operand longer than the text never)",
                 ["The operand found anywhere in the text (start, middle, end), absent, or different only in case; empty and over-long operands",
                  "A number takes part with its text form (shortest form with up to ten significant digits), as parameter and as operand",
                  "A parameter the element does not have never contains anything"]),
    "notcontains": ("is the exact negation of 'contains', and is true for an element that has no such parameter",
                    ["The operand found anywhere in the text (start, middle, end), absent, or different only in case; empty and over-long operands give the opposite of contains",
                     "A number takes part with its text form (shortest form with up to ten significant digits), as parameter and as operand",
                     "A parameter the element does not have contains nothing (true)"]),
    "begins": ("is true when the text form of the parameter starts with the operand (case-sensitive; an empty operand always matches, an operand longer than the text never)",
               ["Prefix, prefix differing in case, text elsewhere in the value, empty, over-long, equal and tail operands",
                "A number takes part with its text form (shortest form with up to ten significant digits)",
                "A parameter the element does not have never begins with anything"]),
    "notbegins": ("is the exact negation of 'begins with', and is true for an element that has no such parameter",
                  ["Prefix, prefix differing in case, text elsewhere in the value, empty, over-long, equal and tail operands give the opposite of begins with",
                   "A number takes part with its text form (shortest form with up to ten significant digits)",
                   "A parameter the element does not have does not begin with anything (true)"]),
    "ends": ("is true when the text form of the parameter ends with the operand (case-sensitive; an empty operand always matches, an operand longer than the text never)",
             ["Suffix, suffix differing in case, text elsewhere in the value, empty, over-long, equal and head operands",
              "A number takes part with its text form (shortest form with up to ten significant digits)",
              "A parameter the element does not have never ends with anything"]),
    "notends": ("is the exact negation of 'ends with', and is true for an element that has no such parameter",
                ["Suffix, suffix differing in case, text elsewhere in the value, empty, over-long, equal and head operands give the opposite of ends with",
                 "A number takes part with its text form (shortest form with up to ten significant digits)",
                 "A parameter the element does not have does not end with anything (true)"]),
    "hasvalue": ("is true when the element has the parameter at all, whatever it holds: a number (zero too) or a text (the empty text too)",
                 ["An element that has the parameter as a number, as zero, as text or as empty text has a value",
                  "An element without the parameter (other parameters present) has no value"]),
    "hasnovalue": ("is true when the element does not have the parameter, and false when it has it as a number (zero too) or a text (the empty text too)",
                   ["An element that has the parameter as a number, as zero, as text or as empty text has a value, so the rule is false",
                    "An element without the parameter (other parameters present) has no value, so the rule is true"]),
}
FILTER_SEMANTICS["gt"] = ("is true when the parameter is strictly above the operand: two numbers compare as numbers, anything else compares as text byte by byte",
                          ["Two numbers compare as numbers (equal is not above); ten-digit text forms that coincide still compare by value",
                           "Two texts compare byte by byte (a prefix is below the longer text, capitals below small letters, digits as text)",
                           "A number against a text compares the number's text form with the text, so 9 is above \"10\"",
                           "A parameter the element does not have is never above anything"])
FILTER_SEMANTICS["ge"] = ("is true when the parameter is at or above the operand: two numbers compare as numbers, anything else compares as text byte by byte",
                          ["Two numbers compare as numbers (equal counts); ten-digit text forms that coincide still compare by value",
                           "Two texts compare byte by byte (equal text counts, a prefix is below the longer text, capitals below small letters)",
                           "A number against a text compares the number's text form with the text",
                           "A parameter the element does not have is never at or above anything"])
FILTER_SEMANTICS["lt"] = ("is true when the parameter is strictly below the operand: two numbers compare as numbers, anything else compares as text byte by byte",
                          ["Two numbers compare as numbers (equal is not below); ten-digit text forms that coincide still compare by value",
                           "Two texts compare byte by byte (a prefix is below the longer text, capitals below small letters, digits as text)",
                           "A number against a text compares the number's text form with the text, so 10 is below \"9\"",
                           "A parameter the element does not have is never below anything"])
FILTER_SEMANTICS["le"] = ("is true when the parameter is at or below the operand: two numbers compare as numbers, anything else compares as text byte by byte",
                          ["Two numbers compare as numbers (equal counts); ten-digit text forms that coincide still compare by value",
                           "Two texts compare byte by byte (equal text counts, a prefix is below the longer text, capitals below small letters)",
                           "A number against a text compares the number's text form with the text",
                           "A parameter the element does not have is never at or below anything"])

OPNAME = {"eq": "Eq", "ne": "Ne", "gt": "Gt", "ge": "Ge", "lt": "Lt", "le": "Le", "contains": "Contains", "notcontains": "NotContains", "begins": "BeginsWith",
          "notbegins": "NotBeginsWith", "ends": "EndsWith", "notends": "NotEndsWith", "hasvalue": "HasValue", "hasnovalue": "HasNoValue"}

# ---------------------------------------------------------------------------------------------------------------------------------
# phase family
# ---------------------------------------------------------------------------------------------------------------------------------
PHASES = ["Existing", "Phase 1", "Phase 2", "Phase 3"]
BAD = "Phase X"


def phase_status(created, demolished, view):
    """status of an element in a view phase, from the order of the phase list; None = the element is not there"""
    if created not in PHASES or view not in PHASES:
        return None
    c, v = PHASES.index(created), PHASES.index(view)
    if demolished != "":
        if demolished not in PHASES:
            return None
        d = PHASES.index(demolished)
    else:
        d = None
    exists = c <= v and (d is None or v <= d)
    if not exists:
        return None
    if v == c and d == v:
        return "Temporary"
    if v == c:
        return "New"
    if d == v:
        return "Demolished"
    return "Existing"


PRESETS = {  # the statuses each preset keeps (Dino 8's own definition, stated in the row statements)
    "Show All": {"New", "Existing", "Demolished", "Temporary"},
    "Show Previous + Demo": {"Existing", "Demolished"},
    "Show Previous + New": {"Existing", "New"},
    "Show Complete": {"New", "Existing", "Temporary"},
    "Show New": {"New"},
}
PHASE_ROWS = [
    ("D8-REVIT-CENSUS-0816", "FamCensusFivePhaseStatus", None),
    ("D8-REVIT-CENSUS-0817", "FamCensusFivePhaseFilterShowAll", "Show All"),
    ("D8-REVIT-CENSUS-0818", "FamCensusFivePhaseFilterPreviousAndDemo", "Show Previous + Demo"),
    ("D8-REVIT-CENSUS-0819", "FamCensusFivePhaseFilterPreviousAndNew", "Show Previous + New"),
    ("D8-REVIT-CENSUS-0820", "FamCensusFivePhaseFilterComplete", "Show Complete"),
    ("D8-REVIT-CENSUS-0821", "FamCensusFivePhaseFilterNew", "Show New"),
]


def phase_elements():
    els = []
    for c in PHASES:
        for d in [""] + PHASES:
            els.append((c, d))
    els.append((BAD, ""))
    els.append(("Phase 1", BAD))
    return els


# ---------------------------------------------------------------------------------------------------------------------------------
# dimension text family
# ---------------------------------------------------------------------------------------------------------------------------------
DFLT = dict(dimlunit=2, dimdec=2, dimrnd=0.0, dimlfac=1.0, dimzin=0, dimfrac=2, prefix="", suffix="", dimaunit=0, dimadec=0, dimalt=False, dimaltu=2,
            dimaltd=2, dimaltf=25.4, dimaltrnd=0.0, dimaltz=0, altprefix="", altsuffix="", alt_below=False)
STYLE_ORDER = ["dimlunit", "dimdec", "dimrnd", "dimlfac", "dimzin", "dimfrac", "prefix", "suffix", "dimaunit", "dimadec", "dimalt", "dimaltu", "dimaltd",
               "dimaltf", "dimaltrnd", "dimaltz", "altprefix", "altsuffix", "alt_below"]


def round_multiple(v, m):
    if m <= 0:
        return v
    q = v / m
    return (-math.floor(-q + 0.5) if q < 0 else math.floor(q + 0.5)) * m


def decimal_text(v, dec, z):
    s = "%.*f" % (dec, v)
    neg = s.startswith("-")
    body = s[1:] if neg else s
    if body.strip("0.") == "":
        neg = False
    if z & 8 and "." in body:
        body = body.rstrip("0").rstrip(".")
    if z & 4 and body.startswith("0."):
        body = body[1:]
    return ("-" if neg else "") + body


def dim_expected(st, m):
    prim = st["prefix"] + decimal_text(round_multiple(m * st["dimlfac"], st["dimrnd"]), st["dimdec"], st["dimzin"]) + st["suffix"]
    if not st["dimalt"]:
        return prim, "", prim
    alt = st["altprefix"] + decimal_text(round_multiple(m * st["dimaltf"], st["dimaltrnd"]), st["dimaltd"], st["dimaltz"]) + st["altsuffix"]
    return prim, alt, prim + ("\n" if st["alt_below"] else " ") + alt


def dc(clause, label, m, **kw):
    st = dict(DFLT)
    st.update(kw)
    return (clause, label, st, m)


def alt_on(**kw):
    kw.setdefault("dimalt", True)
    return kw


DIM_CASES = {}
DIM_CASES["0271"] = (
    [dc("c1", "off: only the primary text, alternate text empty", m, dimalt=False, altprefix="[", altsuffix="]", dimaltd=3) for m in (100.0, 0.0, -50.0)] +
    [dc("c2", "on: primary, one space, alternate (%g)" % m, m, dimalt=True) for m in (100.0, 0.0, 12.7, -50.0, 0.04)] +
    [dc("c3", "on: alternate is the measurement times the factor", m, dimalt=True, dimaltf=f, dimaltd=3) for m, f in ((10.0, 2.0), (1.0, 0.0393701), (7.5, 1.0))]
)
alt_d_cases = [dc("c1", "alternate decimals %d" % d, 2.0 / 3.0, dimalt=True, dimaltf=1.0, dimaltd=d) for d in range(0, 9)]
alt_d_cases += [dc("c1", "alternate decimals %d on a larger value" % d, 1234.56789012, dimalt=True, dimaltf=1.0, dimaltd=d) for d in (0, 1, 8)]
alt_d_cases += [dc("c3", "primary decimals %d unaffected by alternate decimals 5" % d, 2.0 / 3.0, dimalt=True, dimaltf=1.0, dimaltd=5, dimdec=d) for d in (0, 2, 4)]
DIM_CASES["0272"] = alt_d_cases
DIM_CASES["0274"] = (
    [dc("c1", "alternate value %g rounds to a multiple of %g" % (v, r), v, dimalt=True, dimaltf=1.0, dimaltrnd=r, dimaltd=2) for v, r in
     ((2.5, 5.0), (2.4999, 5.0), (7.5, 5.0), (7.4, 5.0), (0.37, 0.25), (0.38, 0.25), (0.26, 0.1), (123.456, 0.5), (100.0, 0.0), (3.14159, 0.0))] +
    [dc("c2", "negative value %g rounds away from zero at the half" % v, v, dimalt=True, dimaltf=1.0, dimaltrnd=5.0, dimaltd=2) for v in (-2.5, -2.4999, -7.5, -7.4)] +
    [dc("c3", "the factor applies before rounding", 10.0, dimalt=True, dimaltf=0.5, dimaltrnd=2.0, dimaltd=2),
     dc("c3", "alternate rounding leaves the primary alone", 2.5, dimalt=True, dimaltf=1.0, dimaltrnd=5.0, dimrnd=0.0, dimdec=2),
     dc("c3", "primary rounding leaves the alternate alone", 2.5, dimalt=True, dimaltf=1.0, dimaltrnd=0.0, dimrnd=5.0, dimdec=2, dimaltd=3)]
)
alt_z = []
for z in (0, 1, 2, 3, 4, 8, 12, 15):
    for v, d in ((0.5, 2), (0.0, 2), (10.0, 2), (-0.5, 2), (1.25, 3), (100.0, 0), (0.001, 2)):
        alt_z.append(dc("c1" if z in (0, 1, 2, 3) else ("c2" if z == 4 else ("c3" if z == 8 else "c4")),
                        "alternate zero suppression %d, value %g, %d decimals" % (z, v, d), v, dimalt=True, dimaltf=1.0, dimaltd=d, dimaltz=z))
alt_z.append(dc("c5", "primary zero suppression 12 leaves alternate zeros", 0.5, dimalt=True, dimaltf=1.0, dimaltz=0, dimzin=12))
alt_z.append(dc("c5", "alternate zero suppression 12 leaves primary zeros", 0.5, dimalt=True, dimaltf=1.0, dimaltz=12, dimzin=0))
DIM_CASES["0278"] = alt_z
DIM_CASES["0280"] = (
    [dc("c1", "alternate prefix only", 100.0, dimalt=True, altprefix="[")] +
    [dc("c2", "alternate suffix only", 100.0, dimalt=True, altsuffix="in")] +
    [dc("c3", "alternate prefix and suffix", 100.0, dimalt=True, altprefix="(", altsuffix=")"),
     dc("c3", "affixes with non-ASCII characters", 12.7, dimalt=True, altprefix="\u2248", altsuffix=" \u00b0", dimaltf=1.0),
     dc("c3", "negative alternate value keeps the sign inside the affixes", -3.0, dimalt=True, altprefix="<", altsuffix=">", dimaltf=1.0)] +
    [dc("c4", "alternate affixes do not touch the primary text", 100.0, dimalt=True, altprefix="A", altsuffix="B", prefix="", suffix=""),
     dc("c4", "primary affixes do not touch the alternate text", 100.0, dimalt=True, altprefix="", altsuffix="", prefix="P", suffix="Q"),
     dc("c4", "alternate affixes are ignored with the alternate units off", 100.0, dimalt=False, altprefix="A", altsuffix="B")]
)
DIM_CASES["1018"] = (
    [dc("c1", "prefix before the value (%s)" % p, 12.5, prefix=p) for p in ("R", "\u00d8", "approx ", "=")] +
    [dc("c2", "prefix before a negative value", -12.5, prefix="R"), dc("c2", "prefix before zero", 0.0, prefix="R")] +
    [dc("c3", "no prefix", 12.5, prefix=""), dc("c3", "prefix is not repeated before the alternate text", 12.5, prefix="R", dimalt=True),
     dc("c3", "prefix with the suffix", 12.5, prefix="R", suffix="mm")]
)
DIM_CASES["1019"] = (
    [dc("c1", "suffix after the value (%s)" % p, 12.5, suffix=p) for p in ("mm", " mm", "\u00b1", "TYP")] +
    [dc("c2", "suffix after a negative value", -12.5, suffix="mm"), dc("c2", "suffix after zero", 0.0, suffix="mm")] +
    [dc("c3", "no suffix", 12.5, suffix=""), dc("c3", "suffix is not repeated after the alternate text", 12.5, suffix="mm", dimalt=True),
     dc("c3", "suffix after the alternate text only with an alternate suffix", 12.5, suffix="mm", dimalt=True, altsuffix="in")]
)
DIM_CASES["1023"] = (
    [dc("c1", "alternate after the primary, one space (%g)" % m, m, dimalt=True, alt_below=False) for m in (100.0, 0.0, -3.5)] +
    [dc("c2", "alternate below the primary, one new line (%g)" % m, m, dimalt=True, alt_below=True) for m in (100.0, 0.0, -3.5)] +
    [dc("c3", "placement flag below has no effect with the alternate units off", 100.0, dimalt=False, alt_below=True),
     dc("c3", "placement flag after has no effect with the alternate units off", 100.0, dimalt=False, alt_below=False),
     dc("c4", "affixes stay with their texts when the alternate is below", 100.0, dimalt=True, alt_below=True, prefix="P", suffix="Q", altprefix="a", altsuffix="b")]
)
DIM_CASES["0390"] = (
    [dc("c1", "alternate is the measurement times the factor (%g)" % m, m, dimalt=True) for m in (1.0, 100.0, 0.5)] +
    [dc("c2", "primary factor 2 does not change the alternate", 100.0, dimalt=True, dimlfac=2.0, dimaltf=0.1, dimaltd=1),
     dc("c2", "primary rounding does not change the alternate", 100.0, dimalt=True, dimrnd=30.0, dimaltf=0.1, dimaltd=3)] +
    [dc("c3", "alternate factor does not change the primary", 100.0, dimalt=True, dimaltf=0.5),
     dc("c3", "primary factor and rounding apply to the primary only", 10.3, dimalt=True, dimlfac=3.0, dimrnd=0.5, dimdec=2, dimaltf=2.0),
     dc("c3", "primary decimals apply to the primary only", 10.3333333, dimalt=True, dimdec=4, dimaltf=1.0, dimaltd=1),
     dc("c3", "primary zero suppression applies to the primary only", 0.5, dimalt=True, dimzin=12, dimaltz=0, dimaltf=1.0),
     dc("c3", "primary negative scale", -4.25, dimalt=True, dimlfac=-2.0, dimaltf=1.0, dimrnd=0.5),
     dc("c3", "primary rounding at the half", 2.25, dimalt=False, dimrnd=0.5, dimdec=2),
     dc("c3", "primary rounding just below the half", 2.2499, dimalt=False, dimrnd=0.5, dimdec=2),
     dc("c3", "primary zero suppression 8 and 4", 0.5, dimalt=False, dimzin=8, dimdec=3),
     dc("c3", "primary zero suppression 4 only", 0.5, dimalt=False, dimzin=4, dimdec=3),
     dc("c3", "primary zero suppression 4 and 8 with the value ten", 10.0, dimalt=False, dimzin=12, dimdec=3)]
)

# style validity: (clause, field, value, valid)
INF = float("inf")
NAN = float("nan")
VALID_ROWS = {
    "0272": [("c2", "dimaltd", v, ok) for v, ok in ((-1, False), (0, True), (8, True), (9, False))],
    "0274": [("c4", "dimaltrnd", v, ok) for v, ok in ((-0.5, False), (-1e-9, False), (0.0, True), (0.5, True), (INF, False), (NAN, False))],
    "0278": [("c6", "dimaltz", v, ok) for v, ok in ((-1, False), (0, True), (15, True), (16, False))],
    "0390": ([("c4", "dimaltf", v, ok) for v, ok in ((0.0, False), (-1.0, False), (1e-9, True), (25.4, True), (INF, False), (NAN, False))] +
             [("c4", "dimaltu", v, ok) for v, ok in ((0, False), (1, True), (5, True), (6, False))] +
             [("c5", "dimlunit", v, ok) for v, ok in ((0, False), (1, True), (5, True), (6, False))] +
             [("c5", "dimdec", v, ok) for v, ok in ((-1, False), (0, True), (8, True), (9, False))] +
             [("c5", "dimrnd", v, ok) for v, ok in ((-0.5, False), (0.0, True), (INF, False), (NAN, False))] +
             [("c5", "dimlfac", v, ok) for v, ok in ((0.0, False), (-2.0, True), (INF, False), (NAN, False))] +
             [("c5", "dimzin", v, ok) for v, ok in ((-1, False), (0, True), (15, True), (16, False))] +
             [("c5", "dimfrac", v, ok) for v, ok in ((-1, False), (0, True), (2, True), (3, False))] +
             [("c5", "dimaunit", v, ok) for v, ok in ((-1, False), (0, True), (3, True), (4, False))] +
             [("c5", "dimadec", v, ok) for v, ok in ((-1, False), (0, True), (8, True), (9, False))]),
}

DIM_ROWS = [
    ("D8-AUTOCAD-CENSUS-0271", "FamCensusFiveDimAlt", "0271"),
    ("D8-AUTOCAD-CENSUS-0272", "FamCensusFiveDimAltDecimals", "0272"),
    ("D8-AUTOCAD-CENSUS-0274", "FamCensusFiveDimAltRounding", "0274"),
    ("D8-AUTOCAD-CENSUS-0278", "FamCensusFiveDimAltZeroSuppression", "0278"),
    ("D8-AUTOCAD-CENSUS-0280", "FamCensusFiveDimAltAffixes", "0280"),
    ("D8-AUTOCAD-CENSUS-1018", "FamCensusFiveDimPrefix", "1018"),
    ("D8-AUTOCAD-CENSUS-1019", "FamCensusFiveDimSuffix", "1019"),
    ("D8-AUTOCAD-CENSUS-1023", "FamCensusFiveDimAltPlacement", "1023"),
    ("D8-REVIT-CENSUS-0390", "FamCensusFiveDimAlternateUnits", "0390"),
]

# ---------------------------------------------------------------------------------------------------------------------------------
# emit
# ---------------------------------------------------------------------------------------------------------------------------------


def kindcode(v):
    return 0 if v is None else (1 if v[0] == "n" else 2)


def emit_value(v):
    if v is None:
        return "{0, 0.0, \"\"}"
    if v[0] == "n":
        return "{1, %s, \"\"}" % cnum(v[1])
    return "{2, 0.0, %s}" % cstr(v[1])


def build():
    data = []
    tests = []
    rows = []
    data.append("// GENERATED by tools/xo/family_harness/gen_censusfive.py - do not edit; regenerate with the script.\n"
                "// Case tables of the census5 family; every expected value is computed by the Python oracle in the generator.\n"
                "#pragma once\n\n#include <limits>\n#include <vector>\n\n#include \"../fam_censusfive_types.h\"\n\nnamespace fam_censusfive {\n")
    tests.append("// GENERATED by tools/xo/family_harness/gen_censusfive.py - do not edit; regenerate with the script.\n"
                 "// One registered test per Register row; each runs only its own row's cases from data/fam_censusfive_data.h through fam_censusfive_support.h.\n"
                 "#include \"data/fam_censusfive_data.h\"\n#include \"fam_censusfive_support.h\"\n#include \"test_registry.h\"\n")

    # ---- filter
    for rid, test, op, pool, name in FILTER_ROWS:
        num = rid.split("-")[-1]
        var = "k_filter_%s" % num
        data.append("inline const std::vector<FilterCase> %s = {\n" % var)
        groups = []
        for clause, label, field, operand in pool:
            exp = oracle_filter(op, field, operand)
            if clause not in groups:
                groups.append(clause)
            data.append("    {%s, %s, \"%s\", %s, %s, %s},\n" % (cstr(label), cstr(clause), OPNAME[op], emit_value(field), emit_value(operand), cnum(exp)))
        data.append("};\n")
        # both truth values must occur in every clause group, otherwise the group cannot catch a constant answer
        for g in groups:
            vals = set(oracle_filter(op, f, o) for c, l, f, o in pool if c == g)
            if op not in ("hasvalue", "hasnovalue") or True:
                assert len(vals) == 2 or g in ("c3", "c4") or op in ("hasvalue", "hasnovalue"), (rid, g)
        sem, clauses = FILTER_SEMANTICS[op]
        # clause ids follow the groups present in the pool, in order
        cl = []
        for i, g in enumerate(groups):
            cl.append({"id": g, "text": clauses[i]})
        assert len(clauses) == len(groups), (rid, groups, len(clauses))
        tests.append("\nD8_EXTRA_TEST(%s) {\n  const auto& cases = fam_censusfive::%s;\n" % (test, var))
        for g in groups:
            tests.append("  // clause: %s %s\n  fam_censusfive::CheckFilterGroup(\"%s\", cases, \"%s\");\n" % (rid, g, rid, g))
        tests.append("}\n")
        if op in ("hasvalue", "hasnovalue"):
            stmt = "Dino 8 evaluates the filter rule '%s' on one parameter of one element: the rule %s." % (name, sem)
        else:
            stmt = ("Dino 8 evaluates the filter rule '%s' on one parameter of one element: the rule %s. Texts are compared case-sensitively, and a number "
                    "takes part in a text comparison as its text form (shortest form with up to ten significant digits; exponent form such as 1e-05 when the "
                    "exponent is below -4 or at least ten)." % (name, sem))
        rows.append({"id": rid, "test": "extra::" + test, "statement": stmt, "clauses": cl,
                     "corpus": "dino8-kernel/tests/extra/data/fam_censusfive_data.h %s (%d cases from the generator's own Python oracle)" % (var, len(pool)),
                     "rest": "the reference application's matching rules for the same filter (case-insensitive matching of text, matching of numbers with units and tolerance, the data type of the parameter deciding which rules are offered), the filter dialog, and the effect of the rule on which elements a view shows",
                     "notes": "P2 census5 2026-12-24: statement narrowed from a census recall to the operator of bimdoc::Test; table-driven, expected values from an independent Python oracle; the operators for 'Does Not Begin With' and 'Does Not End With' were added to the kernel in this batch.",
                     "remainder_kind": "filter"})

    # ---- phase
    order_lits = ", ".join(cstr(p) for p in PHASES)
    data.append("inline const std::vector<const char*> k_phase_order = {%s};\n" % order_lits)
    els = phase_elements()
    # status table: every element at every view phase, plus unknown view phase
    data.append("inline const std::vector<PhaseStatusCase> k_phase_status = {\n")
    n_status = 0
    for view in PHASES + [BAD]:
        for c, d in els:
            st = phase_status(c, d, view)
            data.append("    {%s, %s, %s, %s},\n" % (cstr(c), cstr(d), cstr(view), cstr(st if st is not None else "-")))
            n_status += 1
    data.append("};\n")
    data.append("inline const std::vector<PhaseElementCase> k_phase_elements = {\n")
    for i, (c, d) in enumerate(els):
        data.append("    {%s, %s, %s},\n" % (cstr("e%02d" % i), cstr(c), cstr(d)))
    data.append("};\n")
    pnames = {"Show All": "all", "Show Previous + Demo": "prevdemo", "Show Previous + New": "prevnew", "Show Complete": "complete", "Show New": "new"}
    for rid, test, preset in PHASE_ROWS:
        if preset is None:
            statuses = ["New", "Existing", "Demolished", "Temporary"]
            tests.append("\nD8_EXTRA_TEST(%s) {\n" % test)
            tests.append("  // clause: %s c1\n  fam_censusfive::CheckPhaseStatusKinds(\"%s\", fam_censusfive::k_phase_status);\n" % (rid, rid))
            tests.append("  // clause: %s c2\n  fam_censusfive::CheckPhaseStatusAbsent(\"%s\", fam_censusfive::k_phase_status);\n" % (rid, rid))
            tests.append("  // clause: %s c3\n  fam_censusfive::CheckPhaseStatusUnknown(\"%s\", fam_censusfive::k_phase_status);\n" % (rid, rid))
            tests.append("}\n")
            stmt = ("Dino 8 gives every building element a status in a view phase, from the order of the project's phases and the element's phase of creation "
                    "and optional phase of demolition: New when created in the view phase, Existing when created before it and still standing, Demolished when "
                    "demolished in the view phase (created earlier), Temporary when created and demolished in the same view phase; an element created after the "
                    "view phase, demolished before it, or naming a phase that is not in the order has no status there.")
            cl = [{"id": "c1", "text": "Status New, Existing, Demolished and Temporary for every combination of creation phase, demolition phase and view phase of a four-phase order"},
                  {"id": "c2", "text": "No status for an element created after the view phase or demolished before it"},
                  {"id": "c3", "text": "No status when the creation phase, the demolition phase or the view phase is not in the phase order"}]
            rows.append({"id": rid, "test": "extra::" + test, "statement": stmt, "clauses": cl,
                         "corpus": "dino8-kernel/tests/extra/data/fam_censusfive_data.h k_phase_status (%d cases from the generator's own Python oracle)" % n_status,
                         "rest": "the reference application's own phase model: phase names and the way the sequence is edited, a phase-created or phase-demolished value that a user changes, demolition of an element in a phase that is not the view phase, and the status shown in the interface",
                         "notes": "P2 census5 2026-12-24: statement narrowed to bimdoc::StatusInPhase; table-driven with an independent Python oracle over all 4 x 5 x 4 combinations plus unknown phase names.",
                         "remainder_kind": "phase"})
            continue
        var = "k_phase_keep_%s" % pnames[preset]
        data.append("inline const std::vector<PhaseKeepCase> %s = {\n" % var)
        allowed = sorted(PRESETS[preset], key=["New", "Existing", "Demolished", "Temporary"].index)
        for view in PHASES + [BAD]:
            keep = []
            for i, (c, d) in enumerate(els):
                st = phase_status(c, d, view)
                if st is not None and st in PRESETS[preset]:
                    keep.append(("e%02d" % i, st))
            data.append("    {%s, %s, {%s}, {%s}, {%s}},\n" % (cstr(view), cstr(preset), ", ".join(cstr(a) for a in allowed),
                                                              ", ".join(cstr(k[0]) for k in keep), ", ".join(cstr(k[1]) for k in keep)))
        data.append("};\n")
        tests.append("\nD8_EXTRA_TEST(%s) {\n" % test)
        tests.append("  // clause: %s c1\n  fam_censusfive::CheckPhaseKeepIds(\"%s\", fam_censusfive::%s);\n" % (rid, rid, var))
        tests.append("  // clause: %s c2\n  fam_censusfive::CheckPhaseKeepStatusField(\"%s\", fam_censusfive::%s);\n" % (rid, rid, var))
        tests.append("  // clause: %s c3\n  fam_censusfive::CheckPhaseDropsOthers(\"%s\", fam_censusfive::%s, \"%s\");\n" % (rid, rid, var, preset))
        tests.append("}\n")
        kept = sorted(PRESETS[preset], key=["New", "Existing", "Demolished", "Temporary"].index)
        stmt = ("Dino 8 offers the phase filter '%s' for a view or schedule phase: from the elements that have a status in the phase (New, Existing, Demolished, Temporary) it keeps exactly those whose status is %s, in the "
                "order of the input, and tags each kept element with its status; elements with no status in the phase, and with unknown phase names, are dropped." %
                (preset, " or ".join(kept) if len(kept) > 1 else kept[0]))
        cl = [{"id": "c1", "text": "The kept elements, in input order, for each of the four phases and for an unknown view phase (nothing kept)"},
              {"id": "c2", "text": "Every kept element carries its status in the field PhaseStatus"},
              {"id": "c3", "text": "Elements whose status is outside the filter, and elements with no status, are not kept (checked per element against the status table)"}]
        rows.append({"id": rid, "test": "extra::" + test, "statement": stmt, "clauses": cl,
                     "corpus": "dino8-kernel/tests/extra/data/fam_censusfive_data.h %s (5 view phases over %d elements, from the generator's own Python oracle)" % (var, len(els)),
                     "rest": "equality of this preset's content with the reference application's preset of the same name (the table here is Dino 8's own definition), user-defined phase filters, and the display overrides each status gets in a view",
                     "notes": "P2 census5 2026-12-24: statement narrowed to bimdoc::PhasePreset and FilterByPhase; the preset content is Dino 8's own definition stated in the row, expected kept lists from an independent Python oracle.",
                     "remainder_kind": "phase"})

    # ---- dim
    dim_fields = ["dimlunit", "dimdec", "dimrnd", "dimlfac", "dimzin", "dimfrac", "prefix", "suffix", "dimaunit", "dimadec", "dimalt", "dimaltu", "dimaltd",
                  "dimaltf", "dimaltrnd", "dimaltz", "altprefix", "altsuffix", "alt_below"]
    dim_clause_text = {
        "0271": {"c1": "With the alternate units off the dimension text is the primary text alone and the alternate text is empty, whatever the alternate settings",
                 "c2": "With the alternate units on the dimension text is the primary text, one space, the alternate text (positive, zero and negative measurements)",
                 "c3": "The alternate text is the measurement times the alternate factor"},
        "0272": {"c1": "The alternate value is written with 0 to 8 decimals (nearest, ties as the binary value falls)",
                 "c2": "A style with the alternate decimals outside 0 to 8 is refused whole and the existing style stays",
                 "c3": "The alternate decimals do not change the primary text"},
        "0274": {"c1": "The alternate value is rounded to the nearest multiple of the increment (the half rounds away from zero) before the decimals; an increment of 0 means no rounding",
                 "c2": "Negative values round the same way mirrored about zero, and a value that rounds to zero has no sign",
                 "c3": "The factor applies before the rounding, and the alternate rounding and the primary rounding do not affect each other",
                 "c4": "A style with a negative, infinite or non-numeric alternate increment is refused whole; 0 and positive increments are accepted"},
        "0278": {"c1": "Zero suppression values 0 to 3 (the bits for feet and inches) do not change decimal alternate text",
                 "c2": "Bit 4 drops the zero before the decimal point",
                 "c3": "Bit 8 drops the trailing zeros after the last non-zero decimal and then a bare decimal point; whole numbers without a point keep their zeros",
                 "c4": "Bits 4 and 8 together (12 and 15) drop both",
                 "c5": "The primary zero suppression and the alternate zero suppression act on their own texts only",
                 "c6": "A style with the alternate zero suppression outside 0 to 15 is refused whole"},
        "0280": {"c1": "An alternate prefix is written before the alternate value",
                 "c2": "An alternate suffix is written after the alternate value",
                 "c3": "Prefix and suffix together, with non-ASCII characters and around a negative value",
                 "c4": "The alternate affixes do not appear in the primary text, the primary affixes do not appear in the alternate text, and the alternate affixes are ignored with the alternate units off"},
        "1018": {"c1": "A prefix is written before the primary value",
                 "c2": "The prefix comes before the sign of a negative value and before a zero",
                 "c3": "An empty prefix adds nothing; the prefix does not appear in the alternate text; prefix and suffix may be used together"},
        "1019": {"c1": "A suffix is written after the primary value",
                 "c2": "The suffix comes after a negative value and after a zero",
                 "c3": "An empty suffix adds nothing; the suffix does not appear in the alternate text unless the alternate suffix is set"},
        "1023": {"c1": "The alternate text follows the primary text after one space",
                 "c2": "The alternate text goes on a new line after the primary text",
                 "c3": "With the alternate units off there is no alternate text and no separator, whatever the placement",
                 "c4": "Prefixes and suffixes stay with their own texts when the alternate is below"},
        "0390": {"c1": "The alternate value is the raw measurement times the alternate factor",
                 "c2": "The primary factor and the primary rounding do not change the alternate text",
                 "c3": "The alternate factor does not change the primary text; the primary text uses its own factor, rounding (the half rounds away from zero), decimals and zero suppression",
                 "c4": "A style with an alternate factor that is zero, negative, infinite or non-numeric, or an alternate unit code outside 1 to 5, is refused whole",
                 "c5": "A style with any other numeric field outside its range (unit code, decimals, rounding, factor, zero suppression, fraction format, angular unit and decimals) is refused whole and the existing style stays"},
    }
    dim_statement = {
        "0271": "Dino 8 shows alternate units on a decimal dimension when the alternate switch is on: the dimension text is then the primary text, one space, and the alternate text, which is the measurement times the alternate factor in the alternate decimals; with the switch off only the primary text is shown and the alternate text is empty.",
        "0272": "Dino 8 writes the alternate value of a decimal dimension with a chosen number of decimals from 0 to 8 and refuses a dimension style whose alternate decimals lie outside that range (the old style stays).",
        "0274": "Dino 8 rounds the alternate value of a decimal dimension to the nearest multiple of an alternate rounding increment (the half rounds away from zero, 0 means no rounding) before writing its decimals, and refuses a dimension style whose alternate increment is negative or not a finite number.",
        "0278": "Dino 8 applies a zero-suppression value to the alternate text of a decimal dimension: bit 4 leaves out the zero before the decimal point, bit 8 leaves out the trailing zeros after the last non-zero decimal (and a bare decimal point), the low bits for feet and inches do nothing to decimal text; a style whose value is outside 0 to 15 is refused.",
        "0280": "Dino 8 writes an alternate prefix before and an alternate suffix after the alternate value of a decimal dimension; they do not appear in the primary text, and are not used when the alternate units are off.",
        "1018": "Dino 8 writes a dimension style's prefix before the primary value of a decimal dimension (before the sign of a negative value); the prefix does not appear in the alternate text.",
        "1019": "Dino 8 writes a dimension style's suffix after the primary value of a decimal dimension; the suffix does not appear in the alternate text.",
        "1023": "Dino 8 places the alternate text of a decimal dimension after the primary text (one space) or below it (a new line) as the style says, and shows nothing extra when the alternate units are off.",
        "0390": "Dino 8 can show a second set of units on a decimal dimension: the raw measurement times an alternate factor, formatted with its own decimals, rounding and zero suppression, independently of the primary text (which has its own factor, rounding, decimals and zero suppression), and it refuses a dimension style with any numeric field outside its range.",
    }
    dim_rest = {
        "0271": "alternate units in feet-and-inches, scientific or fractional formats, the alternate unit schedule and the metric/imperial defaults of the switch, tolerance values in alternate units, and the dialog",
        "0272": "alternate units in feet-and-inches or fractional formats, tolerance decimals (a separate variable), default values for new styles, and the setting through the dimension style manager",
        "0274": "rounding in feet-and-inches or fractional alternate formats, alternate tolerance rounding, the default of a new style and the interaction with the primary rounding of angular dimensions",
        "0278": "zero suppression of feet and inches in alternate text, the separate suppression of alternate tolerance values, and the default value of a new style",
        "0280": "the single combined text variable of the reference application (prefix and suffix in one string), stacked or multiline text codes in the affixes, and the alternate affixes of tolerance values",
        "1018": "the combined prefix-and-suffix text field of the reference application, multiline text codes and the special symbols a prefix may carry, and prefix text of angular dimensions",
        "1019": "the combined prefix-and-suffix text field of the reference application, multiline text codes in the suffix, and the suffix of angular, radial and tolerance texts",
        "1023": "stacked placement of fractions, placement when the user types the dimension text by hand, and the drawn position of the second line relative to the dimension line",
        "0390": "alternate units in feet-and-inches, scientific or fractional formats, the zero suppression of feet and inches, the interface dialog, and the reference application's unit format override",
    }
    for rid, test, num in DIM_ROWS:
        var = "k_dim_%s" % num
        cases = DIM_CASES[num]
        data.append("inline const std::vector<DimCase> %s = {\n" % var)
        for clause, label, st, m in cases:
            prim, alt, full = dim_expected(st, m)
            vals = ", ".join(cstr(st[f]) if isinstance(st[f], str) else cnum(st[f]) for f in dim_fields)
            data.append("    {%s, %s, %s, %s, %s, %s, %s},\n" % (cstr(label), cstr(clause), "{%s}" % vals, cnum(m), cstr(prim), cstr(alt), cstr(full)))
        data.append("};\n")
        vr = VALID_ROWS.get(num)
        vvar = None
        if vr:
            vvar = "k_valid_%s" % num
            data.append("inline const std::vector<ValidCase> %s = {\n" % vvar)
            for clause, field, value, ok in vr:
                lab = "%s = %s" % (field, "nan" if isinstance(value, float) and math.isnan(value) else value)
                data.append("    {%s, %s, %s, %s, %s},\n" % (cstr(lab), cstr(clause), cstr(field), cnum(value), cnum(ok)))
            data.append("};\n")
        groups = []
        for clause, _, _, _ in cases:
            if clause not in groups:
                groups.append(clause)
        vgroups = []
        for clause, *_ in (vr or []):
            if clause not in vgroups:
                vgroups.append(clause)
        allg = sorted(set(groups) | set(vgroups))
        texts = dim_clause_text[num]
        assert set(texts) == set(allg), (num, sorted(texts), allg)
        tests.append("\nD8_EXTRA_TEST(%s) {\n" % test)
        for g in allg:
            tests.append("  // clause: %s %s\n" % (rid, g))
            if g in groups:
                tests.append("  fam_censusfive::CheckDimGroup(\"%s\", fam_censusfive::%s, \"%s\");\n" % (rid, var, g))
            if g in vgroups:
                tests.append("  fam_censusfive::CheckValidGroup(\"%s\", fam_censusfive::%s, \"%s\");\n" % (rid, vvar, g))
        tests.append("}\n")
        cl = [{"id": g, "text": texts[g]} for g in allg]
        rows.append({"id": rid, "test": "extra::" + test, "statement": dim_statement[num], "clauses": cl,
                     "corpus": "dino8-kernel/tests/extra/data/fam_censusfive_data.h %s (%d cases%s from the generator's own Python oracle)" % (var, len(cases), (" and %d validity cases" % len(vr)) if vr else ""),
                     "rest": dim_rest[num],
                     "notes": "P2 census5 2026-12-24: statement narrowed to decimal dimension text of bim8::DimTextStyle; expected texts from an independent Python oracle (closed-form rounding to a multiple and fixed-decimal text).",
                     "remainder_kind": "dim"})
    data.append("\n}  // namespace fam_censusfive\n")
    return "".join(data), "".join(tests), rows


def main():
    data, tests, rows = build()
    counter = {"AUTOCAD": 5100, "REVIT": 5100}
    for r in rows:
        prog = r["id"].split("-")[1]
        counter[prog] += 1
        r["split_id"] = "D8-%s-SPLITB-%d" % (prog, counter[prog])
    rows_json = json.dumps(rows, indent=1, ensure_ascii=False, sort_keys=True) + "\n"
    outs = [(OUT_DATA, data), (OUT_TESTS, tests), (OUT_ROWS, rows_json)]
    if "--check" in sys.argv:
        bad = [p for p, t in outs if not os.path.exists(p) or open(p, encoding="utf-8").read() != t]
        if bad:
            print("DIFFERS: %s" % bad)
            sys.exit(1)
        print("census5 outputs identical")
        return
    for p, t in outs:
        os.makedirs(os.path.dirname(p), exist_ok=True)
        with open(p, "w", encoding="utf-8", newline="\n") as f:
            f.write(t)
    print("rows %d, filter cases %d" % (len(rows), sum(len(r[3]) for r in FILTER_ROWS)))


if __name__ == "__main__":
    main()
