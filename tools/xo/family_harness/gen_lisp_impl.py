#!/usr/bin/env python3
"""Oracle generator of the AutoLISP implement-and-test lane (rows D8-AUTOCAD-LISP-*, second family).

    python3 tools/xo/family_harness/gen_lisp_impl.py            # write the three outputs
    python3 tools/xo/family_harness/gen_lisp_impl.py --check    # fail if a committed output differs

Outputs (deterministic: fixed seed, no timestamps):
  dino8-kernel/tests/extra/data/sq28b_lispimpl_data.h    the case tables (clause, kind, expression, expected value, tolerance)
  dino8-kernel/tests/extra/sq28b_lispimpl_tests.cpp      one D8_EXTRA_TEST per row, one clause tag above each clause check
  tools/xo/family_harness/lispimpl_rows.json             the Register edits (narrowed statement, acceptance, notes, clauses)
  tools/xo/family_harness/lispimpl_split_rows.json       the open remainder rows

Expected values are computed HERE, with Python's own arithmetic, string, regular-expression and printf-style formatting, never by running the
interpreter under test: angle and length notations are written by the small printers below (floor-based rounding, no call into the repository),
unit factors come from the exact definitions of the units (inch = 0.0254 m, pound = 0.45359237 kg, US gallon = 231 cubic inches, ...), the search
of acet-str-find is Python's str.find / re.search, and so on. Python 3.9, standard library only.
"""
import json
import math
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gen_lisp_family as G  # noqa: E402  (the Rows/Builder classes and the number printers of the first family; only helpers are used)

ROOT = G.ROOT
DATA_H = os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "sq28b_lispimpl_data.h")
TESTS_CPP = os.path.join(ROOT, "dino8-kernel", "tests", "extra", "sq28b_lispimpl_tests.cpp")
ROWS_JSON = os.path.join(HERE, "lispimpl_rows.json")
SPLIT_JSON = os.path.join(HERE, "lispimpl_split_rows.json")
PREFIX = G.PREFIX
SPLIT_BASE = 3801
NOTE = "P2 lispimpl 2026-12-23"

def lisp_str(text):
    """Lisp source of a string: a tab is written as the escape \\t, a stray byte (surrogate escape) as the octal escape of that byte."""
    out = G.lisp_str("".join("\u0001" if 0xDC80 <= ord(c) <= 0xDCFF else c for c in text)).replace("\t", "\\t")
    stray = [("\\%03o" % (ord(c) - 0xDC00)) for c in text if 0xDC80 <= ord(c) <= 0xDCFF]
    for esc in stray:
        out = out.replace("\u0001", esc, 1)
    return out
real_text = G.real_text
dec = G.dec
sci = G.sci

# What each narrowed row leaves unpinned, in our own words: one open remainder row per narrowed row (id D8-AUTOCAD-SPLITB-38nn).
REMAINDERS = [
    ("0112", "angle text with an exponent, with spaces inside a number or with a suffix of another notation, a bearing with the minutes or seconds marks left out, angtof under system-variable settings other than AUNITS, and the cases where the vendor accepts text that this table treats as malformed"),
    ("0113", "angtos precisions of 1 and 3 and above 6 for degrees-minutes-seconds, radians written to more than 8 digits, surveyor's bearings that round to a full quadrant, non-finite angles, and the drawing-setting variables other than AUNITS, AUPREC and UNITMODE"),
    ("0152", "text with a space or a sign inside a number, text with an exponent other than in the scientific notation, text with a fraction whose denominator is not a whole number, distof under LUNITS settings other than the five tested values, and non-ASCII text"),
    ("0141", "the unit-definition file and every unit of it beyond the lengths, masses, times, areas, volumes, temperatures and angles tested, units named in upper case or with the prefixes sq and cu, compound units that mix a temperature with another unit, temperatures with powers (celsius^2 and the like), and point lists with a non-numeric member"),
    ("0539", "which value of the third argument ignores case and which matches it, a regular-expression search of text whose result depends on the case treatment, an empty pattern, patterns of the regular-expression dialect beyond the tested subset, a search of non-ASCII text for letters of another case, and the position returned for a match that starts inside a combined character"),
    ("0540", "placeholders above %9, %0, a percent sign that is not followed by a digit, a placeholder without an argument, arguments that are lists or symbols, and the formatting of reals when LUNITS or LUPREC are out of range"),
    ("0510", "acet-str-wcmatch (pinned by D8-AUTOCAD-LISP-0542), the third argument of acet-str-find, the case switch of acet-str-collate and acet-str-equal for non-ASCII text, regular-expression dialects beyond the tested subset in acet-str-find and acet-str-replace, empty patterns and counts above the number of matches, and the summary table of the vendor library"),
    ("0560", "the linking and optimisation of built-in functions in compiled code, the debugging information kept for compiled lambdas, function applied to a list that is not a lambda expression, a symbol that names a function the program defined, a lambda written with a parameter list that is not a list of symbols, the limit on the depth of calls and the type name of a function"),
    ("0085", "the effect of the pop on the stack of error modes (the earlier handler being put back), a pop without a push, and the visibility of local variables to the *error* function"),
    ("0086", "the effect of the declaration on the variables an *error* function can read, the overriding of the declaration by a later *push-error-using-stack*, and a pop without a push"),
    ("0087", "the visibility of the local variables of the failing function to the *error* function, the overriding of an earlier *push-error-using-command*, and the default mode when neither push function is called"),
    ("0227", "the search order of the file extensions (.vlx, .fas, .lsp), the library search path and the / and \\ separators, the secure-load restrictions, the value or function returned by the onfailure argument when evaluating the file fails (the runtime's own choice is pinned by its test but is not claimed to match the vendor), the skipping of a byte order mark and the step budget that stops endless loops (pinned by the test as the runtime's own choices, not claimed), and files that are not plain text"),
]


def c_str(s):
    """C++ string literal; non-ASCII characters become the octal escapes of their UTF-8 bytes."""
    out = []
    for ch in s:
        if ch == "\\":
            out.append("\\\\")
        elif ch == '"':
            out.append('\\"')
        elif ch == "\n":
            out.append("\\n")
        elif ord(ch) < 32:
            raise ValueError("control character in case: %r" % s)
        elif 0xDC80 <= ord(ch) <= 0xDCFF:
            out.append("\\%03o" % (ord(ch) - 0xDC00))   # a stray byte (not UTF-8) written as that single byte
        elif ord(ch) > 126:
            out.extend("\\%03o" % bte for bte in ch.encode("utf-8"))
        else:
            out.append(ch)
    return '"' + "".join(out) + '"'


def split_rows(order):
    out = []
    for k, rid in enumerate(order):
        text = dict(REMAINDERS)[rid]
        parent = PREFIX + rid
        out.append({"parent": parent, "id": "D8-AUTOCAD-SPLITB-%d" % (SPLIT_BASE + k),
                    "statement": "Everything in the statement of %s that its test does not cover: %s." % (parent, text)})
    return out


def sid(rid):
    return "D8-AUTOCAD-SPLITB-%d" % (SPLIT_BASE + [r for r, _ in REMAINDERS].index(rid))


# ---------------------------------------------------------------- extra case kinds of this family (G sets a system variable, F makes a file)
class B2(G.Builder):
    def G(self, name, value):
        self.add("G", name, str(value))

    def F(self, name, content):
        self.add("F", name, content)

    def H(self, on):
        self.add("H", "(the host's system-variable reader)", "1" if on else "0")


def row(R, rid, test, statement, corpus, tol_class, tol_text, clauses, notes):
    b = R.row(rid, test, statement, corpus, tol_class, tol_text, clauses, notes)
    return B2(b.r)


def margin(value, scale):
    """True when value*scale is not within 1e-5 of a rounding boundary (so printf and the interpreter agree on the last digit)."""
    f = value * scale
    return abs((f - math.floor(f)) - 0.5) > 1e-5


# ---------------------------------------------------------------- angle printers (own, work from degrees)
DMS_UNIT = {0: 1.0, 2: 60.0, 4: 3600.0, 5: 36000.0, 6: 360000.0}


def ang_text(deg, mode, p, compact=False):
    d = deg % 360.0
    if mode == 0:
        t = dec(d, p)
        return dec(0.0, p) if float(t) >= 360.0 else t
    if mode == 1:
        t = G.dms_text(d, p)
        return G.dms_text(0.0, p) if t.startswith("360d") else t
    if mode == 2:
        g = d * 400.0 / 360.0
        t = dec(g, p)
        return (dec(0.0, p) if float(t) >= 400.0 else t) + "g"
    if mode == 3:
        return dec(math.radians(d), p) + "r"
    cardinal = {0.0: "E", 90.0: "N", 180.0: "W", 270.0: "S"}
    if d in cardinal:
        return cardinal[d]
    if d < 90:
        q, th, side = "N", 90 - d, "E"
    elif d < 180:
        q, th, side = "N", d - 90, "W"
    elif d < 270:
        q, th, side = "S", 270 - d, "W"
    else:
        q, th, side = "S", d - 270, "E"
    inner = G.dms_text(th, p)
    return ("%s%s%s" if compact else "%s %s %s") % (q, inner, side)


def ang_ok(deg, mode, p):
    """no rounding knife edge: the printed value is safe from the half-unit boundary of its precision."""
    d = deg % 360.0
    if mode == 0:
        return margin(d, 10 ** p)
    if mode == 1:
        return margin(d, DMS_UNIT[p])
    if mode == 2:
        return margin(d * 400.0 / 360.0, 10 ** p)
    if mode == 3:
        return margin(math.radians(d), 10 ** p)
    if d in (0.0, 90.0, 180.0, 270.0):
        return True
    th = 90 - d if d < 90 else d - 90 if d < 180 else 270 - d if d < 270 else d - 270
    return margin(th, DMS_UNIT[p])


def parse_ang_text(text, mode):
    """degrees of a printed angle (the inverse of ang_text, written independently: split on the d ' \" marks)."""
    if mode == 0:
        return float(text)
    if mode == 2:
        return float(text[:-1]) * 360.0 / 400.0
    if mode == 3:
        return math.degrees(float(text[:-1]))
    if mode == 1:
        return dms_deg(text)
    t = text.replace(" ", "").upper()
    base = {"E": 0.0, "N": 90.0, "W": 180.0, "S": 270.0}
    if t in base:
        return base[t]
    q, side, inner = t[0], t[-1], t[1:-1]
    th = dms_deg(inner)
    if q == "N":
        return 90 - th if side == "E" else 90 + th
    return 270 + th if side == "E" else 270 - th


def dms_deg(text):
    m = re.fullmatch(r"([0-9.]+)(?:d(?:([0-9.]+)'(?:([0-9.]+)\")?)?)?", text, re.I)
    d = float(m.group(1))
    mi = float(m.group(2)) if m.group(2) else 0.0
    s = float(m.group(3)) if m.group(3) else 0.0
    return d + mi / 60.0 + s / 3600.0


def length_inches(text):
    """inches of a length written in engineering, architectural or fractional notation (own parser, no call into the repository)."""
    t = text.strip()
    sign = 1.0
    if t[:1] in ("+", "-"):
        sign = -1.0 if t[0] == "-" else 1.0
        t = t[1:].strip()
    feet = 0.0
    if "'" in t:
        f, t = t.split("'", 1)
        feet = float(f)
        t = t.strip()
        if t.startswith("-"):
            t = t[1:].strip()
    t = t.rstrip('"').strip()
    inch = 0.0
    for part in t.split():
        if "/" in part:
            n, d = part.split("/")
            inch += int(n) / int(d)
        else:
            inch += float(part)
    return sign * (12 * feet + inch)


def r12(x, scale=1.0):
    return 1e-12 * max(1.0, abs(x)) * scale


DEGS = [0.0, 12.5, 30.0, 45.0, 75.3, 90.0, 120.75, 135.0, 180.0, 200.2, 250.6, 270.0, 315.45, 359.4]


# ================================================================ rows
def build():
    R = G.Rows()
    build_conversions(R)
    build_acet(R)
    build_small(R)
    return R


def build_conversions(R):
    # ------------------------------------------------------------ 0113 angtos
    b = row(R, "0113", "FamLispImplRow0113",
            "The AutoLISP runtime writes an angle given in radians as text with angtos: in decimal degrees, degrees-minutes-seconds (precisions 0, 2, 4, 5 and 6), grads with the suffix g, radians with the suffix r and surveyor's bearings (N 45d E, with the four cardinal letters at multiples of a quarter turn and within 1e-9 degree of one), at a precision of 0 to 8 digits; the mode and the precision default to the system variables AUNITS and AUPREC; a negative angle or one above a full turn is written as the equal angle from 0 up to a full turn, and one that rounds up to a full turn is written as 0; UNITMODE 1 closes the spaces of a surveyor's bearing.",
            "Content: 14 angles in five notations at several precisions, negative and over-turn angles, angles that round up to a full turn, defaults from AUNITS, AUPREC and UNITMODE, and refused modes, precisions and arguments, each text written by a Python printer working from degrees (floor-based rounding)",
            "EXACT", "text exact; the angle in radians is the Python value of math.radians of the degrees named in the case",
            [("c1", "decimal degrees, grads and radians are written with the stated precision and their suffixes"),
             ("c2", "degrees-minutes-seconds is written with minutes at precision 2 and seconds at 4, 5 and 6, whole degrees at 0"),
             ("c3", "surveyor's bearings name the quadrant and the angle from north or south, with single letters at the four cardinal directions and within 1e-9 degree of them (not at 5e-9 degree)"),
             ("c4", "negative angles and angles above a full turn are written as the equal angle from 0 up to a full turn"),
             ("c5", "an angle that rounds up to a full turn is written as 0 in degrees, degrees-minutes-seconds and grads"),
             ("c6", "mode and precision default to AUNITS and AUPREC and an explicit value overrides them"),
             ("c7", "UNITMODE 1 closes the spaces of a surveyor's bearing and UNITMODE 0 keeps them"),
             ("c8", "modes outside 0 to 4, precisions outside 0 to 8, and non-numeric or missing arguments are refused")],
            NOTE + ": table-driven family test (tests/extra/sq28b_lispimpl_tests.cpp, data from tools/xo/family_harness/gen_lisp_impl.py); statement narrowed to the notations, precisions and defaults the table pins. The unpinned remainder is open as %s." % sid("0113"))
    rad = lambda d: real_text(math.radians(d))
    b.at("c1")
    for deg in DEGS:
        for mode, ps in ((0, (0, 2, 4)), (2, (0, 3)), (3, (2, 4))):
            for p in ps:
                if ang_ok(deg, mode, p):
                    b.S("(angtos %s %d %d)" % (rad(deg), mode, p), ang_text(deg, mode, p))
    b.S("(angtos 0.0 0 8)", dec(0.0, 8))
    b.S("(angtos 0.5 0 8)", dec(math.degrees(0.5) % 360.0, 8))
    b.at("c2")
    for deg in DEGS + [10.123456, 200.987654]:
        for p in (0, 2, 4, 5, 6):
            if ang_ok(deg, 1, p):
                b.S("(angtos %s 1 %d)" % (rad(deg), p), ang_text(deg, 1, p))
    b.at("c3")
    for deg in DEGS + [10.123456, 200.987654, 300.5]:
        for p in (0, 2, 4):
            if ang_ok(deg, 4, p):
                b.S("(angtos %s 4 %d)" % (rad(deg), p), ang_text(deg, 4, p))
    for deg in (0.0, 90.0, 180.0, 270.0):
        b.S("(angtos %s 4 4)" % rad(deg), ang_text(deg, 4, 4))
    for deg in (0.5, 89.5, 90.5, 179.5, 180.5, 269.5, 270.5, 359.5):
        for p in (0, 2, 4):
            if ang_ok(deg, 4, p):
                b.S("(angtos %s 4 %d)" % (rad(deg), p), ang_text(deg, 4, p))
    # an angle within 1e-9 degree of a quarter turn is that direction (floating-point noise); 5e-9 degree away it is not
    for base in (0.0, 90.0, 180.0, 270.0, 360.0):
        for off in (-5e-10, 5e-10):
            if 0.0 <= base + off <= 360.0 or base in (0.0, 360.0):
                b.S("(angtos %s 4 4)" % rad(base + off), {0.0: "E", 360.0: "E", 90.0: "N", 180.0: "W", 270.0: "S"}[base])
    for base, off in ((90.0, 5e-9), (90.0, -5e-9), (180.0, 5e-9), (180.0, -5e-9), (270.0, 5e-9), (270.0, -5e-9), (0.0, 5e-9), (360.0, -5e-9)):
        b.S("(angtos %s 4 4)" % rad(base + off), ang_text(base + off, 4, 4))
    for a_exact, d_exact in ((1.7453292519943295e-11, 1e-9), (6.283185307162133, 360.0 - 1e-9)):
        assert (a_exact * 180.0) / math.pi == d_exact   # the angle whose degree value is exactly 1e-9 (resp. 360 - 1e-9): not within less than 1e-9 of the direction
        b.S("(angtos %s 4 4)" % real_text(a_exact), ang_text(d_exact, 4, 4))
    b.at("c4")
    for deg in (-30.0, -90.0, -180.0, -270.0, -359.0, -400.0, 400.0, 450.0, 720.5, 1080.25):
        for mode, p in ((0, 2), (1, 2), (2, 2), (4, 0)):
            if ang_ok(deg, mode, p):
                b.S("(angtos %s %d %d)" % (rad(deg), mode, p), ang_text(deg, mode, p))
    b.S("(angtos %s 0 3)" % real_text(2 * math.pi), dec(0.0, 3))
    b.S("(angtos %s 0 3)" % real_text(-2 * math.pi), dec(0.0, 3))
    b.S("(angtos %s 3 3)" % real_text(-math.pi / 2), dec(1.5 * math.pi, 3) + "r")
    b.at("c5")
    for deg, mode, p in ((359.996, 0, 2), (359.9996, 0, 3), (359.9999, 0, 0), (359.9999, 1, 0), (359.9999, 1, 2), (359.99999, 1, 4), (359.9997, 2, 3), (359.9999, 2, 0), (-0.001, 0, 1), (-0.0001, 1, 2)):
        b.S("(angtos %s %d %d)" % (rad(deg), mode, p), ang_text(deg, mode, p))
    for a, p in ((6.28318, 4), (6.2831, 4), (6.28318, 3)):
        b.S("(angtos %s 3 %d)" % (real_text(a), p), dec(a, p) + "r")
    b.at("c6")
    # no system variable set: AUNITS 0 and AUPREC 0
    for deg in (30.0, 75.3, 250.6):
        b.S("(angtos %s)" % rad(deg), ang_text(deg, 0, 0))
        b.S("(angtos %s 1)" % rad(deg), ang_text(deg, 1, 0))
        b.S("(angtos %s 0)" % rad(deg), ang_text(deg, 0, 0))
        b.S("(angtos %s nil 2)" % rad(deg), ang_text(deg, 0, 2))
        b.S("(angtos %s 2 nil)" % rad(deg), ang_text(deg, 2, 0))
    for au, ap in ((0, 3), (1, 2), (2, 1), (3, 5), (4, 0), (4, 4)):
        b.G("AUNITS", au)
        b.G("AUPREC", ap)
        for deg in (30.0, 120.75, 250.6):
            if (au != 1 or ap in DMS_UNIT) and ang_ok(deg, au, ap):
                b.S("(angtos %s)" % rad(deg), ang_text(deg, au, ap))
    b.G("AUNITS", 0)
    b.G("AUPREC", 3)
    b.S("(angtos %s)" % rad(75.3), ang_text(75.3, 0, 3))
    b.S("(angtos %s 2)" % rad(75.3), ang_text(75.3, 2, 3))
    b.S("(angtos %s 0 1)" % rad(75.3), ang_text(75.3, 0, 1))
    b.S("(angtos %s 1 2)" % rad(75.3), ang_text(75.3, 1, 2))
    b.G("AUNITS", 2)
    b.G("AUPREC", 1)
    b.S("(angtos %s)" % rad(75.3), ang_text(75.3, 2, 1))
    b.S("(angtos %s 0)" % rad(75.3), ang_text(75.3, 0, 1))
    b.G("AUNITS", 4)
    b.G("AUPREC", 2)
    b.S("(angtos %s nil 4)" % rad(75.3), ang_text(75.3, 4, 4))
    b.S("(angtos %s 0 nil)" % rad(75.3), ang_text(75.3, 0, 2))
    b.G("AUNITS", 0)
    b.G("AUPREC", 0)
    b.at("c7")
    for deg in (30.0, 100.5, 200.25, 300.75):
        for p in (0, 2, 4):
            if ang_ok(deg, 4, p):
                b.G("UNITMODE", 0)
                b.S("(angtos %s 4 %d)" % (rad(deg), p), ang_text(deg, 4, p))
                b.G("UNITMODE", 1)
                b.S("(angtos %s 4 %d)" % (rad(deg), p), ang_text(deg, 4, p, True))
    b.G("UNITMODE", 1)
    for deg in (0.0, 90.0, 180.0, 270.0):
        b.S("(angtos %s 4 2)" % rad(deg), ang_text(deg, 4, 2))
    b.S("(angtos %s 0 2)" % rad(75.3), ang_text(75.3, 0, 2))
    b.G("UNITMODE", 0)
    b.at("c8")
    for e in ["(angtos 1.0 5)", "(angtos 1.0 -1)", "(angtos 1.0 0 -1)", "(angtos 1.0 0 9)", "(angtos \"1\")", "(angtos 'a)", "(angtos 1.0 \"0\")", "(angtos 1.0 0 \"2\")", "(angtos 1.0 1.0)", "(angtos 1.0 0 2.0)", "(angtos 1.0 3.5 2)", "(angtos)", "(angtos 1.0 0 2 3)"]:
        b.E(e)

    # ------------------------------------------------------------ 0112 angtof
    b = row(R, "0112", "FamLispImplRow0112",
            "The AutoLISP runtime reads angle text with angtof in the notation named by its mode (0 decimal degrees, 1 degrees-minutes-seconds, 2 grads with the suffix g, 3 radians with the suffix r, 4 surveyor's bearings, written with capital or small letters) and gives the angle in radians, reading a leading + or - sign and bringing an angle below 0 or above a full turn into the range 0 up to a full turn, gives nil for text that is not an angle of that notation (including a surveyor's bearing whose angle has a minus sign), takes the mode from AUNITS when none is given, and reads the text in the forms angtos writes.",
            "Content: angle text in all five notations (plain and with each form of suffix and mark), malformed text of each notation, the defaults from AUNITS, and printed angle text of each notation at several precisions, expected values from Python's own parsing of the digits (float and splitting on the d ' \" marks)",
            "TOLERANCE", "real results within 1e-9 relative; nil and refusals exact",
            [("c1", "decimal degrees text is read as the number it spells, and grads and radians text with and without its suffix"),
             ("c2", "degrees-minutes-seconds text is read with degrees, minutes and seconds, with decimal seconds, and with fewer marks"),
             ("c3", "surveyor's bearings are read in each quadrant, at the cardinal letters, with and without spaces"),
             ("c4", "text that is not an angle of the mode gives nil, a bearing with a negative angle or an angle above 90 degrees included"),
             ("c5", "text in the forms angtos writes, in each notation and at several precisions, is read as the angle that text names"),
             ("c6", "the mode defaults to AUNITS and an explicit mode overrides it"),
             ("c7", "modes outside 0 to 4, modes that are not whole numbers, and non-string or missing arguments are refused"),
             ("c8", "a leading sign is read and an angle below 0 or above a full turn is brought into the range 0 up to a full turn")],
            NOTE + ": table-driven family test (tests/extra/sq28b_lispimpl_tests.cpp, data from tools/xo/family_harness/gen_lisp_impl.py); statement narrowed to the notations listed. The unpinned remainder is open as %s." % sid("0112"))
    tol = lambda x: 1e-9 * max(1.0, abs(x))
    b.at("c1")
    for text in ("0", "30", "45.5", "90.25", "180", "359.99", "12.345"):
        b.R("(angtof %s 0)" % lisp_str(text), math.radians(float(text)), tol(1))
    for text in ("0", "100", "50.5", "399.9", "12.5"):
        for suf in ("", "g"):
            b.R("(angtof %s 2)" % lisp_str(text + suf), math.radians(float(text) * 360.0 / 400.0), tol(1))
    for text in ("0", "1", "3.1416", "6.2831", "0.5"):
        for suf in ("", "r"):
            b.R("(angtof %s 3)" % lisp_str(text + suf), float(text), tol(1))
    for text in (" 30.5", "30.5 ", "  30.5  ", "\t30.5\n"):
        b.R("(angtof %s 0)" % lisp_str(text), math.radians(30.5), tol(1))
    b.R("(angtof \" 30d15' \" 1)", math.radians(30.25), tol(1))
    b.R("(angtof \"  N 45d E  \" 4)", math.radians(45.0), tol(1))
    b.at("c2")
    for text in ("30d", "30d15'", "30d15'30\"", "0d0'1\"", "89d59'59\"", "120d30'45.5\"", "359d59'59.99\"", "7d5'", "100d"):
        b.R("(angtof %s 1)" % lisp_str(text), math.radians(dms_deg(text)), tol(1))
    b.R("(angtof \"45\" 1)", math.radians(45.0), tol(1))
    b.R("(angtof \"12.5\" 1)", math.radians(12.5), tol(1))
    b.at("c3")
    for text in ("N 45d E", "N 30d15' E", "N 10d20'30\" W", "S 45d W", "S 80d0'30\" W", "S 5d E", "S 60d30' E", "N 89d59'59\" E", "N 1d W", "N 90d E", "N 90d W", "S 90d W", "S 90d E", "N 0d E", "S 0d W"):
        b.R("(angtof %s 4)" % lisp_str(text), math.radians(parse_ang_text(text, 4) % 360.0), tol(1))
    for text in ("N45dE", "S30d15'W", "N10d20'30\"W", "S5dE", "n 45d e", "s 10d30' w", "N 5 E", "s5w"):
        b.R("(angtof %s 4)" % lisp_str(text), math.radians(parse_ang_text(text, 4) % 360.0), tol(1))
    for text, deg in (("E", 0.0), ("N", 90.0), ("W", 180.0), ("S", 270.0)):
        b.R("(angtof %s 4)" % lisp_str(text), math.radians(deg), tol(1))
    b.at("c4")
    for mode, bads in ((0, ["", " ", "abc", "1.2.3", "12x", "d", "--5", "-", "+", ".", "0x10", "inf", "nan"]), (2, ["", "g", "abc", "1.2.3", "0x10", "inf"]), (3, ["", "r", "abc", "1.2.3", "0x10", "nan"]),
                       (1, ["", "abc", "30dd", "d15'", "30d15''", "30x15'", "1.2.3d", "30d'", "30d15'\"", "30d15'30x", "30d15'30\"x", "30d15'30\"\"", "-", "d", "30d15x", "30d15d"]),
                       (4, ["", "N", "NE", "N 45d", "45d E", "N 45d X", "X 45d E", "N 100d E", "S 91d W", "N abc E", "N E",
                            "N -5d E", "S -5d W", "N -0.5d E", "S -30d15' W", "N -90d W", "N-5dE", "n -1d e"])):
        for t in bads:
            if mode == 4 and t in ("N", "E", "S", "W"):
                continue
            b.N("(angtof %s %d)" % (lisp_str(t), mode))
    b.at("c5")
    for deg in DEGS:
        for mode, ps in ((0, (2, 4)), (2, (2, 3)), (3, (3, 5)), (1, (0, 2, 4, 5)), (4, (0, 2, 4))):
            for p in ps:
                if ang_ok(deg, mode, p) and not (mode == 3 and deg == 0.0):
                    text = ang_text(deg, mode, p)
                    want = parse_ang_text(text, mode) % 360.0
                    b.R("(angtof %s %d)" % (lisp_str(text), mode), math.radians(want), tol(1))
    b.R("(angtof \"0.000r\" 3)", 0.0, 1e-9)
    b.at("c6")
    b.N("(angtof \"30d30'\")")
    b.R("(angtof \"30.5\")", math.radians(30.5), tol(1))
    b.R("(angtof \"30.5\" nil)", math.radians(30.5), tol(1))
    b.R("(angtof \"30d30'\" 1)", math.radians(30.5), tol(1))
    for au, text in ((0, "30.5"), (1, "30d30'"), (2, "33.5g"), (3, "0.5r"), (4, "N 45d E"), (4, "S 10d W")):
        b.G("AUNITS", au)
        b.R("(angtof %s)" % lisp_str(text), math.radians(parse_ang_text(text, au) % 360.0) if au != 3 else 0.5, tol(1))
    b.G("AUNITS", 1)
    b.R("(angtof \"45.5\" 0)", math.radians(45.5), tol(1))
    b.N("(angtof \"N 45d E\" 0)")
    b.G("AUNITS", 4)
    b.R("(angtof \"45.5\" 0)", math.radians(45.5), tol(1))
    b.G("AUNITS", 0)
    b.N("(angtof \"N 45d E\")")
    b.at("c8")
    for text, deg in (("-30", -30.0), ("+30", 30.0), ("370", 370.0), ("720.5", 720.5), ("-370", -370.0), ("-0.5", -0.5), ("360", 360.0), ("+45.25", 45.25)):
        b.R("(angtof %s 0)" % lisp_str(text), math.radians(deg % 360.0), tol(1))
    for text, deg in (("-30d15'", -30.25), ("+30d", 30.0), ("370d", 370.0), ("-45", -45.0), ("400d30'", 400.5)):
        b.R("(angtof %s 1)" % lisp_str(text), math.radians(deg % 360.0), tol(1))
    for text, g in (("-50g", -50.0), ("450g", 450.0), ("+25", 25.0)):
        b.R("(angtof %s 2)" % lisp_str(text), math.radians((g * 0.9) % 360.0), tol(1))
    for text, r in (("-1r", -1.0), ("45", 45.0), ("7r", 7.0), ("+2", 2.0), ("-7", -7.0)):
        b.R("(angtof %s 3)" % lisp_str(text), r % (2 * math.pi), tol(1))
    b.at("c7")
    for e in ["(angtof \"1\" 1.0)", "(angtof \"1\" 0.0)", "(angtof \"1\" 5)", "(angtof \"1\" -1)", "(angtof 1.0 0)", "(angtof 'a)", "(angtof \"1\" \"0\")", "(angtof)", "(angtof \"1\" 0 0)"]:
        b.E(e)

    # ------------------------------------------------------------ 0152 distof
    b = row(R, "0152", "FamLispImplRow0152",
            "The AutoLISP runtime reads length text with distof in the notation named by its mode (1 scientific, 2 decimal, 3 engineering, 4 architectural, 5 fractional; modes 3 and 4 read each other's text) and gives the length (in inches for the notations with feet and inches), reading text with spaces around it, a leading + or - sign and any number of digits in a fraction, gives nil for text that is not a length of that notation, takes the mode from LUNITS when none is given, and reads the text in the forms rtos writes.",
            "Content: length text in the five notations (scientific and decimal read with Python's float, the feet-and-inches and fractional texts split on the marks ' - \" and /), malformed text, the LUNITS default, and printed length text of each notation at several precisions",
            "TOLERANCE", "real results within 1e-9 relative; nil and refusals exact",
            [("c1", "scientific and decimal text is read as the number it spells"),
             ("c2", "engineering and architectural text is read as feet and inches, with fractions of an inch, and the two modes read each other's text"),
             ("c3", "fractional text is read as a whole number and a fraction"),
             ("c4", "text that is not a length of the mode gives nil"),
             ("c5", "text in the forms rtos writes, in each notation and at several precisions, is read as the length that text names"),
             ("c6", "the mode defaults to LUNITS and an explicit mode overrides it"),
             ("c7", "modes outside 1 to 5 and non-string or missing arguments are refused")],
            NOTE + ": table-driven family test (tests/extra/sq28b_lispimpl_tests.cpp, data from tools/xo/family_harness/gen_lisp_impl.py); statement narrowed to the notations listed and to unsigned feet-and-inch and fraction text. The unpinned remainder is open as %s." % sid("0152"))
    tl = lambda x: 1e-9 * max(1.0, abs(x))
    b.at("c1")
    b.R("(distof \"12.5\")", 12.5, tl(12.5))
    b.N("(distof \"5'-3\\\"\")")
    b.H(False)
    b.R("(distof \"12.5\")", 12.5, tl(12.5))
    b.N("(distof \"5'-3\\\"\")")
    b.R("(distof \"-3.25\")", -3.25, tl(3.25))
    b.H(True)
    for text in (" 12.5", "12.5 ", "  12.5  ", "\t12.5"):
        for mode in (1, 2):
            b.R("(distof %s %d)" % (lisp_str(text), mode), 12.5, tl(12.5))
    for text in ("1.2346E+04", "5.0000E-01", "3.1E+00", "-2.5E+03", "1E3", "7", "1.5e2", "0"):
        b.R("(distof %s 1)" % lisp_str(text), float(text), tl(float(text)))
    for text in ("12.5", "0.0625", "1000", "-3.25", "7", "0", "123456.789", "-0.5"):
        b.R("(distof %s 2)" % lisp_str(text), float(text), tl(float(text)))
    b.at("c2")
    for text in ("5'", "5'3\"", "5' 3\"", "+5'-3\"", "+7", "+3 1/2", " 5'-3.50\" ", "5'-3.50\"  ", "\t5'-3 1/2\"", "5'-3\"", "0'", "12'-0\""):
        for mode in (3, 4):
            b.R("(distof %s %d)" % (lisp_str(text), mode), length_inches(text), tl(60))
    for text in ("5'-3.50\"", "0'-0.25\"", "12'-0.00\"", "100'-11.75\"", "-2'-6.00\"", "5'-3 1/2\"", "0'-7 3/16\"", "1'-0\"", "10'-1 1/4\"", "-3'-4 7/8\"", "3.5", "27", "6 1/2", "1/4", "-5.5"):
        for mode in (3, 4):
            b.R("(distof %s %d)" % (lisp_str(text), mode), length_inches(text), tl(length_inches(text)))
    b.at("c3")
    for text in ("3", "3 1/2", "1/4", "12 7/8", "0 1/8", "100", "-2 1/2", "2.75", "-0.5", "15/16", "+3 1/2", " 3 1/2 ", "3  1/2", "+1/4"):
        v = length_inches(text)
        b.R("(distof %s 5)" % lisp_str(text), v, tl(v))
    b.R("(distof \"1 1/123456789012345678\" 5)", 1.0 + 1.0 / 123456789012345678.0, 1e-9)
    b.R("(distof \"123456789012345678901234567890 1/2\" 5)", 123456789012345678901234567890.0 + 0.5, 1e-9 * 1.2e29)
    b.R("(distof \"1234567890123456/2\" 5)", 1234567890123456 / 2.0, 1e-9 * 6.2e14)
    b.at("c4")
    for mode, bads in ((1, ["", "abc", "1.2.3", "12x", "--5", "1/2", "inf", "nan", "0x10", "Infinity", "-", "+", ".", "   "]),
                       (2, ["", "abc", "1.2.3", "12x", "1/2", "5'-3\"", "1 1/2", "inf", "nan", "0x10", "-", "+", ".", "   "]),
                       (3, ["", "abc", "5'-x\"", "5'-3 1/\"", "5' 3 1/0\"", "1.2.3", "3 x/2", "'-3\"", "x'-3\"", "--5'-3\"", "-", "+", "-5'-3\"x", "\"", "-\""]),
                       (4, ["", "abc", "5'-x\"", "1.2.3", "3 x/2", "'-3\"", "x'-3\"", "--5'-3\"", "-", "+", "\"", "-\""]),
                       (5, ["", "abc", "1.2.3", "1 x/2", "1/0", "1 1/", "x 1/2", "1'-2\"", "-", "+", "1/2/3", "1 1/2/3", "/2", "1/"])):
        for t in bads:
            b.N("(distof %s %d)" % (lisp_str(t), mode))
    b.at("c5")
    for v in (12345.678, 0.5, 3.14159, 1234.5, 0.0625, 7.0, 250.75, 98765.4321):
        for mode, ps in ((1, (0, 2, 4)), (2, (0, 2, 4))):
            for p in ps:
                t = G.rtos_model(v, mode, p)
                b.R("(distof %s %d)" % (lisp_str(t), mode), float(t), tl(float(t)))
    for v, ps in ((5.5, (2,)), (12.5, (2,)), (30.25, (2,)), (47.75, (2,)), (100.1275, (2,)), (11.9, (2,)), (150.3, (2,))):
        for p in ps:
            t = G.rtos_model(v, 3, p)
            b.R("(distof %s 3)" % lisp_str(t), length_inches(t), tl(v))
    for v, p in ((5.7, 1), (5.9, 2), (11.99, 2), (23.9, 3), (12.3, 2), (2.62, 3), (0.3, 2), (30.25, 3), (100.5, 4)):
        t = G.rtos_model(v, 4, p)
        b.R("(distof %s 4)" % lisp_str(t), length_inches(t), tl(v))
        t = G.rtos_model(v, 5, p)
        b.R("(distof %s 5)" % lisp_str(t), length_inches(t), tl(v))
    b.at("c6")
    for lu, text in ((1, "1.5E+02"), (2, "12.5"), (3, "2'-3.50\""), (4, "2'-3 1/2\""), (5, "3 1/2")):
        b.G("LUNITS", lu)
        v = float(text) if lu <= 2 else length_inches(text)
        b.R("(distof %s)" % lisp_str(text), v, tl(v))
    b.G("LUNITS", 4)
    b.R("(distof \"12.5\" nil)", length_inches("12.5"), tl(12.5))
    b.R("(distof \"12.5\" 2)", 12.5, tl(12.5))
    b.N("(distof \"12.5x\" 1)")
    b.G("LUNITS", 1)
    b.R("(distof \"2'-3 1/2\\\"\" 4)", length_inches("2'-3 1/2\""), tl(27.5))
    b.G("LUNITS", 2)
    b.R("(distof \"12.5\")", 12.5, tl(12.5))
    b.N("(distof \"3 1/2\")")
    b.at("c7")
    for e in ["(distof \"1\" 0)", "(distof \"1\" 6)", "(distof \"1\" -1)", "(distof 1.0 2)", "(distof 'a)", "(distof \"1\" \"2\")", "(distof)", "(distof \"1\" 2 3)"]:
        b.E(e)

    # ------------------------------------------------------------ 0141 cvunit
    b = row(R, "0141", "FamLispImplRow0141",
            "The AutoLISP runtime converts with cvunit a number, or a two- or three-number point list, from one unit to another for the lengths, masses, times, areas, volumes, temperatures and angles named in the table (by the exact definitions of the units: inch = 0.0254 m, pound = 0.45359237 kg, US gallon = 231 cubic inches, degree = pi/180 rad, and so on), including compound units written with ^ (powers from -6 to 6), * and /, and gives nil for a unit it does not know and for units of different kinds.",
            "Content: conversions over lengths, masses, times, areas, volumes, temperatures, angles and compound units (with values down to 1e-9, tolerance 1e-9 relative), point lists of two and three numbers, unknown units (bar-joined names among them), units of different kinds (every pair of kinds and each kind against its own powers) and refused arguments; factors from the exact definitions, computed in Python",
            "TOLERANCE", "real results within 1e-9 relative",
            [("c1", "lengths convert by the exact definitions of the inch, foot, yard, mile and the metric units"),
             ("c2", "masses and times convert by the exact definitions of the pound, ounce, minute, hour, day and week"),
             ("c3", "areas and volumes convert by the exact definitions of the acre, hectare, litre and the US gallon, quart and pint"),
             ("c4", "temperatures convert between celsius, fahrenheit and kelvin with their offsets"),
             ("c5", "angles convert between radians, degrees, grads, circles, arcminutes and arcseconds"),
             ("c6", "compound units written with ^, * and / and point lists of two and three numbers convert member by member"),
             ("c7", "unknown units (a name that holds a bar included) and units of different kinds (mass, time, temperature and angle against each other, and each kind against its own powers) give nil, and non-numeric and wrong-count arguments are refused")],
            NOTE + ": table-driven family test (tests/extra/sq28b_lispimpl_tests.cpp, data from tools/xo/family_harness/gen_lisp_impl.py); statement narrowed to the units listed, not to the unit-definition file of the vendor. The unpinned remainder is open as %s." % sid("0141"))
    inch = 0.0254
    foot = 12 * inch
    pound = 0.45359237
    gallon = 231 * inch ** 3
    length = {"meter": 1.0, "kilometer": 1000.0, "centimeter": 0.01, "millimeter": 0.001, "micron": 1e-6, "inch": inch, "foot": foot, "yard": 3 * foot, "mile": 5280 * foot}
    mass = {"kilogram": 1.0, "gram": 0.001, "milligram": 1e-6, "pound": pound, "ounce": pound / 16}
    tim = {"second": 1.0, "minute": 60.0, "hour": 3600.0, "day": 86400.0, "week": 604800.0}
    area = {"acre": 43560 * foot ** 2, "hectare": 1e4, "foot^2": foot ** 2, "inch^2": inch ** 2, "meter^2": 1.0}
    vol = {"liter": 1e-3, "gallon": gallon, "quart": gallon / 4, "pint": gallon / 8, "inch^3": inch ** 3, "meter^3": 1.0, "foot^3": foot ** 3}
    ang = {"radian": 1.0, "degree": math.pi / 180, "grad": math.pi / 200, "circle": 2 * math.pi, "arcminute": math.pi / 10800, "arcsecond": math.pi / 648000}

    def conv(c, table, pairs):
        for v, u1, u2 in pairs:
            want = v * table[u1] / table[u2]
            b.R("(cvunit %s %s %s)" % (repr(v), lisp_str(u1), lisp_str(u2)), want, 1e-9 * abs(want) if want else 1e-12)   # 1e-9 relative
    b.at("c1")
    conv(b, length, [(1.0, "inch", "millimeter"), (12.0, "inch", "foot"), (1.0, "foot", "meter"), (3.0, "foot", "yard"), (1.0, "mile", "foot"), (1.0, "mile", "kilometer"), (2.5, "yard", "meter"),
                     (100.0, "centimeter", "inch"), (1.0, "kilometer", "mile"), (5.0, "micron", "millimeter"), (1.0, "meter", "inch"), (36.0, "inch", "yard"), (7.25, "millimeter", "inch"), (0.0, "foot", "inch")])
    b.R("(cvunit 3 \"foot\" \"inch\")", 36.0, 1e-9 * 36)
    # small magnitudes: the tolerance is relative, so a stray offset of 1 in the conversion (lost to rounding at 1e-9) is seen
    conv(b, length, [(1e-9, "meter", "meter"), (1e-9, "meter", "kilometer"), (1e-9, "inch", "foot"), (1e-9, "kilometer", "meter"), (2.5e-9, "foot", "millimeter")])
    b.at("c2")
    conv(b, mass, [(1.0, "pound", "kilogram"), (16.0, "ounce", "pound"), (1.0, "kilogram", "pound"), (500.0, "gram", "ounce"), (2.5, "pound", "gram"), (1000.0, "milligram", "gram"), (10.0, "ounce", "milligram")])
    conv(b, tim, [(1.0, "hour", "minute"), (2.0, "day", "hour"), (1.0, "week", "day"), (90.0, "second", "minute"), (1.5, "hour", "second"), (1.0, "day", "second")])
    conv(b, mass, [(1e-9, "kilogram", "kilogram"), (1e-9, "pound", "gram")])
    conv(b, tim, [(1e-9, "second", "second"), (1e-9, "hour", "minute")])
    b.at("c3")
    conv(b, area, [(1.0, "acre", "foot^2"), (1.0, "hectare", "acre"), (1.0, "foot^2", "inch^2"), (1.0, "meter^2", "foot^2"), (2.0, "acre", "meter^2")])
    conv(b, vol, [(1.0, "gallon", "inch^3"), (1.0, "gallon", "liter"), (1.0, "gallon", "quart"), (1.0, "gallon", "pint"), (3.0, "quart", "pint"), (1.0, "foot^3", "gallon"), (1.0, "meter^3", "liter"), (10.0, "liter", "gallon")])
    b.at("c4")
    c2k = lambda c: c + 273.15
    f2k = lambda f: (f - 32.0) * 5.0 / 9.0 + 273.15
    k2c = lambda k: k - 273.15
    k2f = lambda k: (k - 273.15) * 9.0 / 5.0 + 32.0
    for v in (0.0, 100.0, -40.0, 37.0, 25.5):
        b.R("(cvunit %s \"celsius\" \"kelvin\")" % repr(v), c2k(v), 1e-9 * 400)
        b.R("(cvunit %s \"celsius\" \"fahrenheit\")" % repr(v), k2f(c2k(v)), 1e-9 * 400)
        b.R("(cvunit %s \"fahrenheit\" \"celsius\")" % repr(v), k2c(f2k(v)), 1e-9 * 400)
        b.R("(cvunit %s \"kelvin\" \"celsius\")" % repr(v), k2c(v), 1e-9 * 400)
    b.R("(cvunit 212.0 \"fahrenheit\" \"kelvin\")", f2k(212.0), 1e-9 * 400)
    b.R("(cvunit 300.0 \"kelvin\" \"fahrenheit\")", k2f(300.0), 1e-9 * 400)
    b.R("(cvunit 1e-9 \"kelvin\" \"kelvin\")", 1e-9, 1e-9 * 1e-9)
    b.R("(cvunit 1e-9 \"kelvin\" \"rankin\")", 1e-9 * 9.0 / 5.0, 1e-9 * 1.8e-9)
    b.at("c5")
    conv(b, ang, [(1e-9, "radian", "radian"), (1e-9, "degree", "radian"), (1e-9, "circle", "grad"), (180.0, "degree", "radian"), (1.0, "radian", "degree"), (90.0, "degree", "grad"), (100.0, "grad", "degree"), (1.0, "circle", "degree"), (1.0, "degree", "arcminute"),
                  (1.0, "arcminute", "arcsecond"), (45.0, "degree", "circle"), (3.0, "radian", "grad"), (3600.0, "arcsecond", "degree")])
    b.at("c6")
    b.R("(cvunit 2.0 \"inch^2\" \"millimeter^2\")", 2.0 * (inch / 0.001) ** 2, 1e-9 * 2.0 * (inch / 0.001) ** 2)
    b.R("(cvunit 1.0 \"foot*foot\" \"inch*inch\")", 144.0, 1e-9 * 144)
    b.R("(cvunit 3.0 \"mile/hour\" \"foot/second\")", 3.0 * 5280 / 3600.0, 1e-9 * 5)
    b.R("(cvunit 60.0 \"mile/hour\" \"kilometer/hour\")", 60.0 * 5280 * foot / 1000.0, 1e-9 * 100)
    b.R("(cvunit 1.0 \"meter^3\" \"centimeter^3\")", 1e6, 1e-9 * 1e6)
    b.R("(cvunit 1.0 \"foot^3\" \"inch^3\")", 1728.0, 1e-9 * 1728)
    b.R("(cvunit 1.0 \"inch*inch*inch\" \"millimeter^3\")", (inch / 0.001) ** 3, 1e-9 * (inch / 0.001) ** 3)
    b.R("(cvunit 10.0 \"kilogram*meter/second^2\" \"pound*foot/second^2\")", 10.0 / pound / foot, 1e-9 * 100)
    b.R("(cvunit 1.0 \"foot*foot\" \"inch^2\")", 144.0, 1e-9 * 144)
    b.R("(cvunit 1.0 \"meter^6\" \"centimeter^6\")", 1e12, 1e-9 * 1e12)
    b.R("(cvunit 1.0 \"meter^-6\" \"centimeter^-6\")", 1e-12, 1e-9 * 1e-12)
    b.R("(cvunit 1.0 \"meter^-1\" \"centimeter^-1\")", 0.01, 1e-9 * 0.01)
    b.R("(cvunit 1.0 \"meter^1\" \"centimeter\")", 100.0, 1e-9 * 100)
    b.V("(cvunit (list 1.0 2.0) \"inch\" \"millimeter\")", [25.4, 50.8], 1e-9 * 80)
    b.V("(cvunit (list 1.0 2.0 3.0) \"inch\" \"millimeter\")", [25.4, 50.8, 76.2], 1e-9 * 80)
    b.V("(cvunit '(12 24 36) \"inch\" \"foot\")", [1.0, 2.0, 3.0], 1e-9 * 4)
    b.V("(cvunit (list 90.0 180.0) \"degree\" \"radian\")", [math.pi / 2, math.pi], 1e-9 * 4)
    b.R("(cvunit 1e-9 \"meter^2\" \"kilometer^2\")", 1e-15, 1e-9 * 1e-15)
    b.R("(cvunit 1e-9 \"meter/second\" \"kilometer/second\")", 1e-12, 1e-9 * 1e-12)
    b.at("c7")
    for e in ["(cvunit 1.0 \"meter^7\" \"meter^7\")", "(cvunit 1.0 \"meter^-7\" \"meter^-7\")", "(cvunit 1.0 \"meter^\" \"meter\")", "(cvunit 1.0 \"meter^\" \"foot^\")", "(cvunit 1.0 \"meter^x\" \"meter\")", "(cvunit 1.0 \"meter^2x\" \"meter\")",
              "(cvunit 1.0 \"foo\" \"bar\")", "(cvunit 5.0 \"meter/nosuch\" \"foot/nosuch2\")", "(cvunit 1.0 \"meter/nosuch\" \"meter\")", "(cvunit 1.0 \"nosuch*meter\" \"meter\")", "(cvunit 1.0 \"meter\" \"meter/nosuch\")",
              "(cvunit 1.0 \"inch\" \"kilogram\")", "(cvunit 1.0 \"kilogram\" \"inch\")", "(cvunit 1.0 \"inch\" \"second\")", "(cvunit 1.0 \"celsius\" \"inch\")", "(cvunit 1.0 \"inch\" \"inch^2\")",
              "(cvunit 1.0 \"furlongish\" \"inch\")", "(cvunit 1.0 \"inch\" \"nosuchunit\")", "(cvunit 1.0 \"\" \"inch\")", "(cvunit 1.0 \"\" \"\")", "(cvunit 1.0 \" \" \" \")", "(cvunit 1.0 \"inch\" \"\")", "(cvunit 1.0 \"inch\" \" \")", "(cvunit (list 1.0 2.0) \"inch\" \"kilogram\")", "(cvunit 1.0 \"inch\" \"inch^x\")",
              # units of different kinds that share the length exponent (and so are not told apart by it): mass, time, temperature and angle against each other
              "(cvunit 1.0 \"kilogram\" \"second\")", "(cvunit 1.0 \"second\" \"kilogram\")", "(cvunit 1.0 \"kilogram\" \"radian\")", "(cvunit 1.0 \"radian\" \"kilogram\")",
              "(cvunit 1.0 \"second\" \"kelvin\")", "(cvunit 1.0 \"kelvin\" \"second\")", "(cvunit 1.0 \"radian\" \"kelvin\")", "(cvunit 1.0 \"kelvin\" \"radian\")",
              "(cvunit 1.0 \"celsius\" \"radian\")", "(cvunit 1.0 \"radian\" \"celsius\")", "(cvunit 1.0 \"degree\" \"second\")", "(cvunit 1.0 \"second\" \"degree\")",
              "(cvunit 1.0 \"pound\" \"hour\")", "(cvunit 1.0 \"fahrenheit\" \"pound\")", "(cvunit 1.0 \"grad\" \"fahrenheit\")", "(cvunit 1.0 \"day\" \"circle\")",
              # the same kind against its own power: the exponent of each kind alone differs
              "(cvunit 1.0 \"second\" \"second^2\")", "(cvunit 1.0 \"second^2\" \"second\")", "(cvunit 1.0 \"kilogram\" \"kilogram^2\")", "(cvunit 1.0 \"pound^2\" \"kilogram\")",
              "(cvunit 1.0 \"degree\" \"degree^2\")", "(cvunit 1.0 \"radian^2\" \"radian\")", "(cvunit 1.0 \"kelvin\" \"kelvin^2\")", "(cvunit 1.0 \"celsius^2\" \"kelvin\")",
              "(cvunit 1.0 \"meter\" \"meter^3\")", "(cvunit 1.0 \"second\" \"second^-1\")", "(cvunit 1.0 \"kilogram\" \"kilogram^-1\")", "(cvunit 1.0 \"degree\" \"degree^-1\")", "(cvunit 1.0 \"kelvin\" \"kelvin^-1\")",
              # a name that holds a bar is not a unit, though the bar-joined list of names of a unit contains it
              "(cvunit 1.0 \"meter|meters\" \"m\")", "(cvunit 1.0 \"inch|inches\" \"cm\")", "(cvunit 1.0 \"m\" \"meter|meters\")", "(cvunit 1.0 \"meter|meters\" \"meter|meters\")",
              "(cvunit 1.0 \"|meter\" \"m\")", "(cvunit 1.0 \"meter|\" \"m\")", "(cvunit 1.0 \"|\" \"m\")", "(cvunit 1.0 \"m\" \"|\")", "(cvunit 1.0 \"meter|meters/second\" \"m/s\")", "(cvunit 1.0 \"foot*meter|meters\" \"m^2\")"]:
        b.N(e)
    for e in ["(cvunit \"1\" \"inch\" \"foot\")", "(cvunit 'a \"inch\" \"foot\")", "(cvunit 1.0 'inch \"foot\")", "(cvunit 1.0 \"inch\" 5)", "(cvunit 1.0 \"inch\")", "(cvunit 1.0 \"inch\" \"foot\" \"x\")",
              "(cvunit (list 1.0) \"inch\" \"foot\")", "(cvunit (list 1.0 2.0 3.0 4.0) \"inch\" \"foot\")", "(cvunit (list \"a\" 2.0) \"inch\" \"foot\")"]:
        b.E(e)


# ---------------------------------------------------------------- acet-str helpers
def py_find(pat, s, matchcase=False, regex=False):
    flags = 0 if matchcase else re.I
    if regex:
        m = re.search(pat, s, flags)
        return None if m is None else m.start() + 1
    i = (s if matchcase else s.lower()).find(pat if matchcase else pat.lower())
    return None if i < 0 else i + 1


def fmt_real(x, lunits, luprec):
    if lunits >= 3 and x < 0:
        t = G.rtos_model(-x, lunits, luprec)   # the notations with feet, inches and fractions are written for the magnitude, with the sign in front
        return t if length_inches(t) == 0 else "-" + t   # a value that rounds to zero has no sign
    return G.rtos_model(x, lunits, luprec)


def py_format(fmt, args, lunits=2, luprec=4):
    def one(m):
        a = args[int(m.group(1)) - 1]
        if isinstance(a, bool):
            raise ValueError
        if isinstance(a, int):
            return str(a)
        if isinstance(a, float):
            return fmt_real(a, lunits, luprec)
        return a
    return re.sub(r"%([1-9])", one, fmt)


def src_arg(a):
    if isinstance(a, float):
        return repr(a)
    if isinstance(a, int):
        return str(a)
    return lisp_str(a)


def py_replace(pat, rep, s, icase=False, regex=False, count=0):
    flags = re.I if icase else 0
    if regex:
        def expand(m):
            return re.sub(r"\$([1-9&])", lambda g: m.group(0) if g.group(1) == "&" else (m.group(int(g.group(1))) or ""), rep)
        return re.sub(pat, expand, s, count=count, flags=flags)
    return re.sub(re.escape(pat), lambda m: rep, s, count=count, flags=flags)


def build_acet(R):
    # ------------------------------------------------------------ 0539 acet-str-find
    b = row(R, "0539", "FamLispImplRow0539",
            "The AutoLISP runtime provides acet-str-find (pattern string [matchcase [regex]]), which gives the 1-based character position of the first place where the pattern occurs in the string and nil when it does not occur; with no third argument the ASCII letters match without regard to case, and the third argument T gives a different result from nil for text that differs only in case (which of the two selects which treatment is not pinned); a non-nil regex (the fourth argument) reads the pattern as a regular expression of the tested subset (. * + ^ $, character classes, groups with a back-reference) and gives the position where the first match starts, for texts whose result does not depend on the case treatment; non-string arguments, the wrong number of arguments and an unbalanced regular expression are refused.",
            "Content: literal searches (first of several occurrences, start and end of the string, absent text, the default case treatment, a third argument T against nil, text with non-ASCII characters counted as characters), regular-expression searches over the tested subset whose result does not depend on the case treatment, and refused arguments; positions from Python's str.find and re.search",
            "EXACT", "integer positions and nil exact",
            [("c1", "a literal pattern gives the 1-based position of its first occurrence, or nil"),
             ("c2", "letters match without regard to case when the third argument is absent, and the third argument T and nil give different results for text that differs only in case"),
             ("c3", "positions count characters, not bytes, in text with non-ASCII characters, and a different character is never taken for the pattern"),
             ("c4", "a regular expression of the tested subset gives the start of its first match, with the third argument nil and T, for texts whose result does not depend on the case treatment"),
             ("c5", "non-string arguments, too few or too many arguments, and an unbalanced regular expression are refused")],
            NOTE + ": table-driven family test (tests/extra/sq28b_lispimpl_tests.cpp, data from tools/xo/family_harness/gen_lisp_impl.py); statement narrowed to the literal and regular-expression searches listed, with the optional arguments in the order matchcase, regex, and to the default case treatment (the direction of the third argument is left to the remainder row). The unpinned remainder is open as %s." % sid("0539"))
    def F(pat, s, mc=None, rx=None):
        args = [lisp_str(pat), lisp_str(s)]
        if mc is not None or rx is not None:
            args.append("nil" if not mc else "T")
        if rx is not None:
            args.append("T" if rx else "nil")
        want = py_find(pat, s, bool(mc), bool(rx))
        e = "(acet-str-find %s)" % " ".join(args)
        if want is None:
            b.N(e)
        else:
            b.I(e, want)
    b.at("c1")
    for pat, s in (("a", "banana"), ("an", "banana"), ("na", "banana"), ("b", "banana"), ("ana", "banana"), ("banana", "banana"), ("nana", "banana"), ("x", "banana"), ("bananas", "banana"), ("ba", "ab ba ab"),
                   ("wall", "the wall of the wall"), ("the", "the wall of the wall"), ("l", "wall"), ("ll", "wall"), ("a", "a"), ("ab", "a"), (" ", "a b"), ("-", "x-y-z"), ("z", "x-y-z"), ("0", "100 200")):
        F(pat, s)
    for pat, s in (("a", "banana"), ("x", "banana"), ("wall", "the wall of the wall")):
        F(pat, s, False)
        F(pat, s, True)
    b.at("c2")
    for pat, s in (("WALL", "the wall"), ("wall", "THE WALL"), ("Wall", "the wall"), ("aN", "BaNaNa"), ("AN", "banana"), ("NAN", "banana"), ("b", "BANANA"), ("X", "xyz"), ("xyz", "XYZ"), ("Layer", "LAYER-1"), ("-1", "LAYER-1")):
        F(pat, s)
        differ = py_find(pat, s, True) != py_find(pat, s, False)
        b.B("(equal (acet-str-find %s %s nil) (acet-str-find %s %s T))" % (lisp_str(pat), lisp_str(s), lisp_str(pat), lisp_str(s)), not differ)
    b.at("c3")
    for pat, s in (("b", "\u00e9b"), ("b", "\u00e9\u00e9\u00e9b"), ("\u00e9", "ab\u00e9"), ("\u00e9b", "a\u00e9b\u00e9b"), ("z", "\u00e9\u00e9"), ("\u00fc", "gr\u00fc\u00dfe"), ("e", "caf\u00e9 e"),
                   ("b", "\u20acb"), ("b", "\u20ac\u20acb"), ("b", "\U0001d11eb"), ("b", "\U0001d11e\U0001d11eb"), ("x", "\u00e9\u20ac\U0001d11ex"), ("\u20ac", "a\u20ac"), ("\U0001d11e", "ab\U0001d11e"),
                   ("b", "\udcffb"), ("b", "\udc80\udc80b"), ("b", "\udcc3b"), ("b", "a\udce2\udc82b"), ("b", "\u00e9\udcc3b"), ("b", "a\udcc3(b"), ("b", "a\udcf0\udc9d\udc84b"), ("(", "\udcc3("),
                   ("i", "\u00e9"), ("\u00e8", "\u00e9"), ("\u01a9", "\u00e9"), ("\u20ac", "\u30ac"), ("\U0001d11e", "a\U0001d11f"), ("\u00e9", "i")):
        e = "(acet-str-find %s %s)" % (lisp_str(pat), lisp_str(s))
        want = s.find(pat) + 1
        b.add("I", e, str(want)) if want else b.N(e)
    b.at("c4")
    seen4 = set()
    for pat, s, mc in (("a.c", "xxabcxx", False), ("a.c", "xxacxx", False), ("a*b", "ccaab", False), ("a*", "baa", False), ("a+", "baa", False), ("a+", "bbb", False), ("^a", "abc", False), ("^b", "abc", False),
                       ("c$", "abc", False), ("b$", "abc", False), ("[0-9]+", "ab123c45", False), ("[a-c]+", "xxabcab", False), ("[^a-c]", "abcxyz", False), ("(ab)\\1", "xabab", False), ("(ab)\\1", "xabba", False),
                       ("(a+)b\\1", "xaabaa", False), ("(.)\\1", "abccd", False), ("(.)\\1", "abcd", False), ("x.*z", "axyyzz", False), ("^$", "", False), ("a|b", "xxb", False), ("(a|b)c", "abxbc", False),
                       ("A.C", "xxabcxx", False), ("A.C", "xxabcxx", True), ("^A", "abc", False), ("^A", "abc", True), ("[A-C]+", "xxabc", False), ("[A-C]+", "xxabc", True), ("(AB)\\1", "xabab", False), ("(AB)\\1", "xabab", True),
                       ("(AB)\\1", "xabAB", False), ("(AB)\\1", "xabAB", True), ("\\d+", "ab12", False), ("[a-z]+\\d", "..abc5", False), ("b+c", "abbbc", False), ("o+", "foo boo", False)):
        if py_find(pat, s, True, True) != py_find(pat, s, False, True) or (pat, s) in seen4:
            continue   # the result depends on the case treatment (not pinned), or the case is already there
        seen4.add((pat, s))
        F(pat, s, False, True)
        F(pat, s, True, True)
    b.at("c5")
    for e in ["(acet-str-find 1 \"a\")", "(acet-str-find \"a\" 1)", "(acet-str-find 'a \"a\")", "(acet-str-find \"a\")", "(acet-str-find)", "(acet-str-find \"a\" \"a\" nil nil nil)", "(acet-str-find \"(\" \"a(\" nil T)", "(acet-str-find \"[a\" \"a\" nil T)", "(acet-str-find \"a)\" \"a\" nil T)"]:
        b.E(e)

    # ------------------------------------------------------------ 0540 acet-str-format
    b = row(R, "0540", "FamLispImplRow0540",
            "The AutoLISP runtime provides acet-str-format (format arg ...), which gives the format with each placeholder %1 to %9 replaced by the argument of that number (the first argument after the format is 1; a placeholder may repeat and may come in any order): an integer is written in decimal, a real as rtos writes it under the current LUNITS and LUPREC, a string as it is; text without a placeholder is returned unchanged; a format that is not a string and a call with no argument at all are refused.",
            "Content: formats with strings and integers in several orders and repeats, formats with reals under the default LUNITS 2 / LUPREC 4 and under scientific, engineering, architectural and fractional settings, text that is returned unchanged, and refused arguments; texts built by Python's re.sub and the printf-style rtos printer",
            "EXACT", "text exact",
            [("c1", "%1 to %9 are replaced by the string and integer arguments of that number, in any order and with repeats"),
             ("c2", "text without a placeholder (and without a percent sign) is returned unchanged, and the text around a placeholder is kept"),
             ("c3", "a real is written as rtos writes it under the default LUNITS and LUPREC"),
             ("c4", "a real follows LUNITS and LUPREC when they are set"),
             ("c5", "a format that is not a string and a call with no argument are refused")],
            NOTE + ": table-driven family test (tests/extra/sq28b_lispimpl_tests.cpp, data from tools/xo/family_harness/gen_lisp_impl.py); statement narrowed to the single-digit placeholders and the argument kinds listed. The unpinned remainder is open as %s." % sid("0540"))
    def FM(fmt, args, lu=2, lp=4):
        b.S("(acet-str-format %s)" % " ".join([lisp_str(fmt)] + [src_arg(a) for a in args]), py_format(fmt, args, lu, lp))
    b.at("c1")
    for fmt, args in (("%1", ["abc"]), ("%1", [42]), ("%1 has %2 characters", ["abc", 3]), ("%2 %1", ["a", "b"]), ("%1%1", ["xy"]), ("%1-%2-%3", ["a", "b", "c"]), ("<%1> <%2>", ["", "x"]),
                      ("%3%2%1", ["a", 2, "c"]), ("%1 and %1 and %2", ["p", "q"]), ("Layer %1 of %2", [3, 12]), ("%1.%2", [1, 25]), ("(%1)", ["wall"]), ("%1 %2 %3 %4 %5 %6 %7 %8 %9", [1, 2, 3, 4, 5, 6, 7, 8, 9]),
                      ("%9", ["a", "b", "c", "d", "e", "f", "g", "h", "i"]), ("%1", [-17]), ("%1", [0]), ("%1 %2", [123456, "z"]), ("n=%1;", [7]), ("%1,%1,%1", ["\u00e9"]), ("%2%1", ["x", "y"]), ("[%1]", ["a b"])):
        FM(fmt, args)
    b.at("c2")
    for fmt in ("no placeholders here", "", "plain", "a b c", "x=y; z", "point1", "a1b2", "x9"):
        b.S("(acet-str-format %s)" % lisp_str(fmt), fmt)
    for fmt, args in (("prefix %1 suffix", ["mid"]), ("  %1  ", ["sp"]), ("a%1b%2c", ["1", "2"])):
        FM(fmt, args)
    b.at("c3")
    b.H(False)
    FM("%1", [2.5])
    FM("%1 %2", [1.25, 3])
    b.H(True)
    for x in (3.14159, 2.5, 0.0, -7.125, 1234.56789, 0.00005, 100.0, 12.34565):
        if margin(abs(x), 10 ** 4):
            FM("%1", [x])
    FM("%1 by %2", [1.5, 2.25])
    FM("w=%1 n=%2 s=%3", [10.0, 4, "ok"])
    b.at("c4")
    for lu, lp, xs in ((1, 2, (3.14159, 1234.5, 0.5)), (1, 0, (3.14159, 98765.4321)), (2, 0, (3.6, 12.4)), (2, 2, (3.14159, 2.5)), (2, 6, (0.5, 1.0 / 3)), (3, 2, (30.25, 5.5)), (4, 2, (30.25, 5.5, 47.75)), (5, 2, (1.3, 7.6, 30.25))):
        b.G("LUNITS", lu)
        b.G("LUPREC", lp)
        for x in xs:
            if margin(x, 10 ** lp) or lu >= 4:
                FM("%1", [x], lu, lp)
    for lu, lp, xs in ((3, 1, (30.27, 5.37, 47.81, -30.27, 0.45, -0.001)), (3, 3, (30.2713, -5.3719)), (3, 0, (30.27, 150.8)), (4, 3, (-5.5, 30.25, 0.75, -0.0001, 150.3)), (5, 3, (-1.3, -7.625, 7.0, 3.0, 0.6, -0.0001)), (2, 2, (-7.131, -0.004))):
        b.G("LUNITS", lu)
        b.G("LUPREC", lp)
        for x in xs:
            if lu < 4 and not margin(abs(x) if lu == 2 else abs(x) % 12, 10 ** lp):
                continue
            FM("%1", [x], lu, lp)
    b.G("LUNITS", 2)
    b.G("LUPREC", 4)
    b.at("c5")
    for e in ["(acet-str-format)", "(acet-str-format 5)", "(acet-str-format 5 \"a\")", "(acet-str-format 'a)", "(acet-str-format nil)", "(acet-str-format '(1 2))"]:
        b.E(e)

    # ------------------------------------------------------------ 0510 the group
    b = row(R, "0510", "FamLispImplRow0510",
            "The AutoLISP runtime provides the Express Tools string functions acet-str-collate, acet-str-equal, acet-str-find, acet-str-format and acet-str-replace (acet-str-wcmatch is pinned by its own row) with these switches: collate and equal ignore the case of ASCII letters unless a third argument is non-nil; find ignores the case of ASCII letters when it has no third argument and takes a regular expression when its fourth is non-nil (for texts whose result does not depend on the case treatment); replace ignores it when its fourth argument is non-nil and takes a regular expression (with $1 to $9 and $& in the replacement) when its fifth is non-nil, and limits the number of replacements with its sixth (nil or 0 is no limit, a negative number is refused); format fills %1 to %9.",
            "Content: collations and equalities of ASCII pairs with both case settings, searches, formats, replacements (literal and regular-expression, both case settings, with a count), expected values from Python's string order, re.search and re.sub",
            "EXACT", "text, integers, T and nil exact",
            [("c1", "acet-str-collate gives -1, 0 or 1 by character order, folding ASCII case unless the third argument is non-nil"),
             ("c2", "acet-str-equal gives T or nil, folding ASCII case unless the third argument is non-nil"),
             ("c3", "acet-str-find gives the 1-based position, ignoring the case of ASCII letters when it has no third argument, and with the regex switch for texts whose result does not depend on the case treatment"),
             ("c4", "acet-str-format fills the placeholders %1 to %9"),
             ("c5", "acet-str-replace replaces literal and regular-expression matches with the case switch, the $ references and the count"),
             ("c6", "each of the five functions refuses arguments that are not strings, too few and too many arguments, and a negative replacement count")],
            NOTE + ": table-driven family test (tests/extra/sq28b_lispimpl_tests.cpp, data from tools/xo/family_harness/gen_lisp_impl.py); statement narrowed to ASCII text and to the switches named, as this interpreter defines them (the case switch is match-case for collate and equal and ignore-case for replace; the third argument of find is left to the remainder row). The unpinned remainder is open as %s." % sid("0510"))
    cmp3 = lambda x, y: (x > y) - (x < y)
    pairs = [("a", "b"), ("b", "a"), ("a", "a"), ("A", "a"), ("a", "B"), ("B", "a"), ("abc", "abd"), ("abd", "abc"), ("ab", "abc"), ("abc", "ab"), ("", ""), ("", "a"), ("Z", "a"), ("z", "A"), ("Wall", "WALL"), ("wall", "walk"), ("1", "a"), ("A1", "a2"), (" ", "_"), ("-", "+")]
    b.at("c1")
    for x, y in pairs:
        b.I("(acet-str-collate %s %s)" % (lisp_str(x), lisp_str(y)), cmp3(x.lower(), y.lower()))
        b.I("(acet-str-collate %s %s T)" % (lisp_str(x), lisp_str(y)), cmp3(x, y))
    b.I("(acet-str-collate \"a\" \"B\" nil)", cmp3("a", "b"))
    b.I("(acet-str-collate \"a\" \"B\" 1)", cmp3("a", "B"))
    b.at("c2")
    for x, y in pairs:
        b.B("(acet-str-equal %s %s)" % (lisp_str(x), lisp_str(y)), x.lower() == y.lower())
        b.B("(acet-str-equal %s %s T)" % (lisp_str(x), lisp_str(y)), x == y)
    b.B("(acet-str-equal \"A\" \"a\" nil)", True)
    b.B("(acet-str-equal \"A\" \"a\" 1)", False)
    b.at("c3")
    for pat, s in (("an", "BANANA"), ("AN", "banana"), ("na", "banana"), ("x", "banana"), ("Nan", "baNANa"), ("ANA", "banana")):
        want = py_find(pat, s, False, False)
        (b.N if want is None else (lambda e: b.I(e, want)))("(acet-str-find %s %s)" % (lisp_str(pat), lisp_str(s)))
    for pat, s, rx in (("a+n", "baan", True), ("^b", "banana", True), ("a$", "banana", True), ("(an)\\1", "banana", True), ("[0-9]+", "a12", True), ("z+", "abc", True), ("a.n", "xxan", True), ("a.n", "xxabn", True)):
        assert py_find(pat, s, True, rx) == py_find(pat, s, False, rx)   # the result does not depend on the case treatment
        want = py_find(pat, s, True, rx)
        for mc in ("nil", "T"):
            (b.N if want is None else (lambda e: b.I(e, want)))("(acet-str-find %s %s %s T)" % (lisp_str(pat), lisp_str(s), mc))
    b.at("c4")
    for fmt, args in (("%1 %2", ["a", 1]), ("%2%1", ["x", "y"]), ("%1 and %1", ["p"]), ("no placeholder", []), ("%1", [2.5]), ("w=%1 d=%2", [1.25, 9]), ("%3 %2 %1", [1, 2, 3]), ("[%1]", ["s"]), ("%1;%2;%3", ["a", "b", "c"]), ("%9", list("abcdefghi")), ("%1", [-4]), ("%1%2%1", ["a", "b"])):
        b.S("(acet-str-format %s)" % " ".join([lisp_str(fmt)] + [src_arg(a) for a in args]), py_format(fmt, args))
    b.at("c5")
    for pat, rep, s, ic, rx, cnt in (("a", "X", "banana", False, False, 0), ("an", "-", "banana", False, False, 0), ("A", "X", "banana", False, False, 0), ("A", "X", "banana", True, False, 0), ("an", "[an]", "banana", True, False, 0),
                                      ("a", "X", "banana", False, False, 2), ("a", "X", "banana", False, False, 1), ("a", "X", "banana", False, False, 9), ("na", "", "banana", False, False, 0), ("zz", "Q", "banana", False, False, 0),
                                      ("wall", "WALL", "wall Wall wall", False, False, 0), ("wall", "WALL", "wall Wall wall", True, False, 0), ("aa", "b", "aaaa", False, False, 0), ("a", "aa", "aaa", False, False, 0),
                                      ("a+", "X", "baaab aa", False, True, 0), ("a+", "X", "baaab aa", False, True, 1), ("A+", "X", "baaab aa", False, True, 0), ("A+", "X", "baaab aa", True, True, 0),
                                      ("(a)(b)", "$2$1", "abab", False, True, 0), ("(a)(b)", "$2$1", "abab", False, True, 1), ("[0-9]+", "#", "a12b345", False, True, 0), ("[0-9]+", "<$&>", "a12b345", False, True, 0),
                                      ("(\\w+)@(\\w+)", "$2 at $1", "joe@site", False, True, 0), ("^a", "X", "aaa", False, True, 0), ("a$", "X", "aaa", False, True, 0), ("(.)\\1", "<$1>", "aabbcd", False, True, 0)):
        args = [lisp_str(pat), lisp_str(rep), lisp_str(s)]
        if ic or rx or cnt:
            args.append("T" if ic else "nil")
            if rx or cnt:
                args.append("T" if rx else "nil")
                if cnt:
                    args.append(str(cnt))
        want = py_replace(pat, rep, s, ic, rx, cnt)
        b.S("(acet-str-replace %s)" % " ".join(args), want)
    b.S("(acet-str-replace \"a\" \"X\" \"banana\" nil nil 0)", "bXnXnX")
    b.S("(acet-str-replace \"a\" \"X\" \"banana\" nil nil nil)", "bXnXnX")
    b.S("(acet-str-replace \"a\" \"X\" \"banana\" nil nil 3)", "bXnXnX")
    b.at("c6")
    for e in ["(acet-str-collate 1 \"a\")", "(acet-str-collate \"a\" 1)", "(acet-str-equal \"a\" 1)", "(acet-str-equal 1 \"a\")", "(acet-str-equal \"a\")", "(acet-str-collate \"a\" \"b\" T T)", "(acet-str-find 'a \"a\")", "(acet-str-format 1)",
              "(acet-str-replace 1 \"a\" \"a\")", "(acet-str-replace \"a\" 1 \"a\")", "(acet-str-replace \"a\" \"a\" 1)", "(acet-str-replace \"a\" \"b\" \"c\" nil nil -1)", "(acet-str-collate \"a\")", "(acet-str-equal \"a\" \"a\" nil nil)", "(acet-str-replace \"a\" \"b\")", "(acet-str-replace \"a\" \"b\" \"c\" nil nil 1 1)"]:
        b.E(e)


def build_small(R):
    # ------------------------------------------------------------ 0560 function
    b = row(R, "0560", "FamLispImplRow0560",
            "The AutoLISP runtime provides function with one argument: given a symbol it gives the symbol, unevaluated, as quote does, and apply, mapcar and vl-sort call it when it names a built-in function; given a lambda expression it gives a function, which is an atom and not a list, that apply, mapcar, vl-sort, vl-remove-if and vl-remove-if-not call with their arguments and whose parameters and local variables follow the rules of lambda; no argument or more than one is refused.",
            "Content: symbols passed through function (compared and called through apply, mapcar and vl-sort) and lambda expressions called through apply, mapcar, vl-sort and vl-remove-if, expected values from Python's own arithmetic and sorting",
            "EXACT", "printed text of lists, integers and T exact",
            [("c1", "function applied to a symbol gives the symbol itself, which apply, mapcar and vl-sort call as a function when it names a built-in function"),
             ("c2", "function applied to a lambda expression gives a function (an atom, not a list) that apply, mapcar, vl-sort, vl-remove-if and vl-remove-if-not call"),
             ("c3", "the parameters and the local variables of such a function are local to each call, a missing argument is nil and an extra argument is refused"),
             ("c4", "function with no argument or with two arguments is refused")],
            NOTE + ": table-driven family test (tests/extra/sq28b_lispimpl_tests.cpp, data from tools/xo/family_harness/gen_lisp_impl.py); statement narrowed to symbols and lambda expressions, not to compilation. The unpinned remainder is open as %s." % sid("0560"))
    b.at("c1")
    b.T("(eq (function foo) 'foo)")
    b.T("(eq (function car) 'car)")
    b.T("(equal (function +) '+)")
    b.I("(apply (function +) '(1 2 3))", 6)
    b.I("(apply (function max) '(4 9 2))", max(4, 9, 2))
    b.P("(mapcar (function 1+) '(1 2 3))", [2, 3, 4])
    b.P("(mapcar (function abs) '(-1 2 -3))", [1, 2, 3])
    b.P("(vl-sort '(3 1 2) (function <))", [1, 2, 3])
    b.P("(vl-sort '(3 1 2) (function >))", [3, 2, 1])
    b.P("(function nil)", None)
    b.E("(apply \"+\" '(1 2))")
    b.E("(mapcar \"1+\" '(1 2))")
    b.E("(apply 5 '(1 2))")
    b.at("c2")
    b.B("(atom (function (lambda (x) x)))", True)
    b.B("(listp (function (lambda (x) x)))", False)
    b.B("(atom (function (lambda () nil)))", True)
    b.B("(atom (quote (lambda (x) x)))", False)
    b.I("(apply (function (lambda (a b) (- a b))) '(10 4))", 6)
    b.P("(mapcar (function (lambda (x) (* x x))) '(1 2 3 4))", [x * x for x in (1, 2, 3, 4)])
    b.P("(mapcar (function (lambda (x y) (+ x (* 10 y)))) '(1 2 3) '(4 5 6))", [x + 10 * y for x, y in zip((1, 2, 3), (4, 5, 6))])
    b.P("(vl-sort '(3 1 2) (function (lambda (a b) (> a b))))", [3, 2, 1])
    b.P("(vl-sort '(\"pear\" \"fig\" \"apple\") (function (lambda (a b) (< (strlen a) (strlen b)))))", sorted(["pear", "fig", "apple"], key=len))
    for seq in ([5, 3, 9, 1, 7, 2, 8, 4, 6], [9, 8, 7, 6, 5, 4, 3, 2, 1, 0], [4, 4, 1, 3, 3, 2, 2, 5, 1, 0, 6], [1, 2, 3, 4, 5, 6, 7]):
        b.P("(vl-sort '(%s) (function (lambda (a b) (< a b))))" % " ".join(map(str, seq)), sorted(seq))
        b.P("(vl-sort '(%s) (function (lambda (a b) (> a b))))" % " ".join(map(str, seq)), sorted(seq, reverse=True))
    words = ["kiwi", "fig", "plum", "apple", "pear", "lime", "date", "cherry", "yam"]
    b.P("(vl-sort '(%s) (function (lambda (a b) (< (strlen a) (strlen b)))))" % " ".join('"%s"' % w for w in words), sorted(words, key=len))
    b.P("(vl-remove-if (function (lambda (x) (> x 2))) '(1 2 3 4))", [1, 2])
    b.P("(vl-remove-if-not (function (lambda (x) (> x 2))) '(1 2 3 4))", [3, 4])
    b.P("(mapcar (function (lambda (s) (strcat s \"!\"))) '(\"a\" \"b\"))", ["a!", "b!"])
    b.I("(apply (function (lambda () 7)) nil)", 7)
    b.P("(mapcar (function (lambda (x) (if (> x 1) \"big\" \"small\"))) '(1 2))", ["small", "big"])
    b.I("(apply (function (lambda (x) (apply (function (lambda (y) (* y 2))) (list x)))) '(21))", 42)
    b.at("c3")
    b.X("(setq x 100 y 200)")
    b.I("(apply (function (lambda (x) (+ x 1))) '(5))", 6)
    b.I("x", 100)
    b.I("(apply (function (lambda (a / x) (setq x (* a 2)) x)) '(8))", 16)
    b.E("(apply (function (lambda (a / x) x)) '(8 9))")
    b.E("(apply (function (lambda (a) a)) '(1 2))")
    b.E("(apply (function (lambda () 1)) '(1))")
    b.P("(apply (function (lambda (a b) (list a b))) '(1))", [1, None])
    b.P("(apply (function (lambda (a b c) (list a b c))) '(1 2))", [1, 2, None])
    b.I("(apply (function (lambda (a / x) (if x 1 0))) '(8))", 0)
    b.I("(apply (function (lambda (qq) qq)) '(5))", 5)
    b.B("(boundp 'qq)", False)
    b.I("x", 100)
    b.I("y", 200)
    b.at("c4")
    for e in ["(function)", "(function car cdr)", "(function 'a 'b)"]:
        b.E(e)

    # ------------------------------------------------------------ 0085 / 0086 / 0087
    for rid, name, other, text in (("0085", "*pop-error-mode*", ("*push-error-using-command*", "*push-error-using-stack*"), "the declaration that the *error* function uses the stack of the failing function can be cancelled"),
                                   ("0086", "*push-error-using-command*", ("*push-error-using-stack*", "*pop-error-mode*"), "a declaration that the *error* function uses command"),
                                   ("0087", "*push-error-using-stack*", ("*push-error-using-command*", "*pop-error-mode*"), "a declaration that the *error* function uses the stack")):
        b = row(R, rid, "FamLispImplRow" + rid,
                "The AutoLISP runtime provides %s, which takes no arguments and returns T each time it is called, alone and in any order with %s and %s, leaves variables and functions defined by the program unchanged, and refuses an argument." % (name, other[0], other[1]),
                "Content: calls of the function alone, calls interleaved with the other two error-mode functions, checks that variables and functions are unchanged, and refused argument lists; expected values are the documented return value T and nil for refusals",
                "EXACT", "T and printed text exact",
                [("c1", "the function returns T on every call and returns the symbol T, not another true value"),
                 ("c2", "in any order with the other two error-mode functions it still returns T"),
                 ("c3", "variables, functions and the *error* function of the program are the same after the calls"),
                 ("c4", "an argument, of any kind, is refused")],
                NOTE + ": table-driven family test (tests/extra/sq28b_lispimpl_tests.cpp, data from tools/xo/family_harness/gen_lisp_impl.py); statement narrowed to the return value, the order independence, the unchanged program state and the refusal of arguments. The unpinned remainder is open as %s." % sid(rid))
        call = "(%s)" % name
        b.at("c1")
        for _ in range(3):
            b.T(call)
        b.P(call, True)
        b.P("(list %s %s)" % (call, call), [True, True])
        b.B("(eq %s T)" % call, True)
        b.at("c2")
        o1, o2 = other
        for seq in ((o1, name), (o2, name), (o1, o2, name), (name, o1, name), (name, name, o2), (o2, o1, name, o1)):
            b.P("(list %s)" % " ".join("(%s)" % s for s in seq), [True] * len(seq))
        b.at("c3")
        b.X("(setq keep 41 *error* nil)")
        b.X("(defun keepf (x) (+ x 1))")
        b.T(call)
        b.I("keep", 41)
        b.I("(keepf 1)", 2)
        b.N("*error*")
        b.at("c4")
        for arg in ("1", "nil", "T", "\"a\""):
            b.E("(%s %s)" % (name, arg))

    # ------------------------------------------------------------ 0227 load
    b = row(R, "0227", "FamLispImplRow0227",
            "The AutoLISP runtime provides (load filename [onfailure]) for plain-text files: a name is looked up as written, and when the last component of the name has no dot the name with .lsp added is tried next (a name whose last component has a dot, a leading dot included, is never extended); it evaluates the expressions of the file in order in the running session (functions and variables defined there stay defined) and returns the value of the last one; for a file that cannot be found it returns the onfailure value when one is given (nil included) and raises an error when it is not; a file name that is not a string is refused.",
            "Content: 20 files written into a table (among them names with a dot in a directory, with a backslash separator, with a leading dot, and the pairs pair and pair.lsp with different contents in two places), loaded by exact name and without the extension, with their definitions used afterwards, a missing file with and without onfailure, a file whose evaluation fails with and without onfailure, also inside a function and with a user *error* function defined (the runtime's own choice, outside the claim), a file that starts with a byte order mark and a long loop loaded four times (own choices, outside the claim), and refused arguments; expected values from the text of the files",
            "EXACT", "integers, strings, nil and printed text exact",
            [("c1", "a file loaded by its exact name is evaluated in order and its last value is returned"),
             ("c1b", "a file named exactly is loaded as it is, also when its name has no extension, and it is preferred to the same name with .lsp added when both files exist (with different contents)"),
             ("c2", "a name whose last component has no dot is tried with .lsp added, also in a directory whose name has a dot (with / or \\ as separator), while a name whose last component has a dot, a leading dot included, is looked up as written and not extended"),
             ("c3", "functions and variables defined by the loaded file stay defined in the session"),
             ("c4", "a missing file gives the onfailure value when given (nil included) and an error otherwise"),
             ("c4b", "runtime's own choice, pinned but outside the claim (open as the remainder row): a found file whose evaluation raises an error gives the onfailure value when one is given and the error otherwise; with a user *error* function defined the same holds inside a function, and at the top level that function takes the error"),
             ("c5", "a file name that is not a string and the wrong number of arguments are refused"),
             ("c6", "runtime's own choices, pinned but outside the claim (open as the remainder row): a byte order mark at the start of a file is skipped, and the step budget that stops endless loops restarts with every top-level evaluation (a load of a long loop, run again and again, does not run out of it)")],
            NOTE + ": table-driven family test (tests/extra/sq28b_lispimpl_tests.cpp, data from tools/xo/family_harness/gen_lisp_impl.py); statement narrowed to .lsp files named exactly or without the extension, with the host's file reader supplied by the test. The unpinned remainder is open as %s." % sid("0227"))
    b.at("c1")
    b.F("lib1.lsp", "(defun sq (x) (* x x))\n(setq loaded-flag 7)\n42")
    b.F("lib2.lsp", "(setq a 3)\n(setq b (* a 5))\n(strcat \"v\" (itoa b))")
    b.F("empty.lsp", "")
    b.F("tools.lsp", "(defun twice (n) (* 2 n))\n(setq tools-ready T)")
    b.F("plain", "(+ 40 2)")
    b.F("dir.v2/lib.lsp", "(setq dirv 5)\n(* dirv 3)")
    b.F("dir.v2\\lib2.lsp", "(setq dirw 6)\n(* dirw 3)")
    b.F("v1.lib.lsp", "(setq v1lib 9)")
    b.F(".cfg.lsp", "(setq cfgv 4)")
    b.F("dir.v2/.cfg.lsp", "(setq cfgv 4)")
    b.F("dir.v2\\.cfg.lsp", "(setq cfgv 4)")
    b.F(".rc", "(+ 1 2)")
    b.F("pair", "(+ 100 1)")
    b.F("pair.lsp", "(+ 200 2)")
    b.F("dir.v2/pair", "(+ 300 3)")
    b.F("dir.v2/pair.lsp", "(+ 400 4)")
    b.I("(load \"lib1.lsp\")", 42)
    b.S("(load \"lib2.lsp\")", "v15")
    b.N("(load \"empty.lsp\")")
    b.at("c2")
    b.I("(load \"lib1\")", 42)
    b.S("(load \"lib2\")", "v15")
    b.T("(load \"tools\")")
    b.I("(load \"dir.v2/lib\")", 15)
    b.I("(load \"dir.v2\\\\lib2\")", 18)
    b.S("(load \"v1.lib\" \"none\")", "none")
    b.E("(load \"v1.lib\")")
    b.N("(boundp 'v1lib)")
    b.S("(load \".cfg\" \"none\")", "none")
    b.E("(load \".cfg\")")
    b.S("(load \"dir.v2/.cfg\" \"none\")", "none")
    b.S("(load \"dir.v2\\\\.cfg\" \"none\")", "none")
    b.N("(boundp 'cfgv)")
    b.at("c3")
    b.I("(sq 9)", 81)
    b.I("loaded-flag", 7)
    b.I("b", 15)
    b.I("(twice 21)", 42)
    b.T("tools-ready")
    b.at("c1b")
    b.I("(load \".rc\")", 3)
    b.I("(load \"plain\")", 42)
    b.I("(load \"plain\" \"gone\")", 42)
    b.I("(load \"pair\")", 101)
    b.I("(load \"pair\" \"gone\")", 101)
    b.I("(load \"pair.lsp\")", 202)
    b.I("(load \"dir.v2/pair\")", 303)
    b.I("(load \"dir.v2/pair.lsp\")", 404)
    b.at("c4")
    b.S("(load \"missing.lsp\" \"gone\")", "gone")
    b.S("(load \"missing\" \"gone\")", "gone")
    b.I("(load \"nothere\" 5)", 5)
    b.N("(load \"missing.lsp\" nil)")
    b.P("(load \"missing\" '(1 2))", [1, 2])
    b.E("(load \"missing.lsp\")")
    b.E("(load \"missing\")")
    b.I("(load \"lib1.lsp\" \"gone\")", 42)
    b.at("c4b")
    b.F("bad.lsp", "(setq badran 1)\n(error \"boom\")\n77")
    b.S("(load \"bad.lsp\" \"failed\")", "failed")
    b.S("(load \"bad\" \"failed\")", "failed")
    b.N("(load \"bad.lsp\" nil)")
    b.E("(load \"bad.lsp\")")
    b.E("(load \"bad\")")
    # with a user *error* function defined: inside a function the error still reaches the onfailure value, at the top level the function takes it (own choice of the runtime)
    b.I("(progn (defun loadin (f) (load f \"failed\")) 5)", 5)
    b.I("(progn (defun *error* (msg) 99) 6)", 6)
    b.S("(loadin \"bad.lsp\")", "failed")
    b.N("(load \"bad.lsp\" \"failed\")")
    b.N("(load \"bad.lsp\")")
    b.N("(setq *error* nil)")
    b.S("(loadin \"bad.lsp\")", "failed")
    b.E("(load \"bad.lsp\")")
    b.at("c5")
    for e in ["(load 5)", "(load 'lib1)", "(load nil)", "(load)", "(load \"lib1.lsp\" 1 2)"]:
        b.E(e)
    b.at("c6")
    b.F("bom1.lsp", "\ufeff42")
    b.F("bom2.lsp", "\ufeff(setq bomv 7)\n(+ bomv 35)")
    b.F("spin.lsp", "(setq spin-i 0)\n(while (< spin-i 120000) (setq spin-i (1+ spin-i)))\nspin-i")
    b.I("(load \"bom1.lsp\")", 42)
    b.I("(load \"bom2\")", 42)
    b.I("bomv", 7)
    for _ in range(4):
        b.I("(load \"spin.lsp\")", 120000)


# ================================================================ output
def emit(R):
    data = ["// GENERATED by tools/xo/family_harness/gen_lisp_impl.py - do not edit; regenerate with the script.",
            "// Case tables of the AutoLISP implement-and-test family: per row the cases (clause, kind, expression, expected value, tolerance); the expected values are",
            "// computed by the script (Python), never by the interpreter under test.",
            "#pragma once", "", "#ifdef DINO8_TEST_HAS_APP_DRAFTING", "", '#include "../sq28_lisp_support.h"', "", "namespace sq28bdata {", ""]
    for rid in R.order:
        r = R.rows[rid]
        data.append("static const sq28::Case kCases_%s[] = {" % rid)
        for c in r["cases"]:
            data.append("    {%s, '%s', %s, %s, %s}," % (c_str(c["clause"]), c["kind"], c_str(c["expr"]), c_str(c["want"]), "%.17g" % c["tol"]))
        data.append("};")
        data.append("static const sq28::Row kRow_%s = {%s, kCases_%s, sizeof(kCases_%s) / sizeof(kCases_%s[0])};" % (rid, c_str(r["id"]), rid, rid, rid))
        data.append("")
    data += ["}  // namespace sq28bdata", "", "#endif  // DINO8_TEST_HAS_APP_DRAFTING", ""]
    tests = ["// GENERATED by tools/xo/family_harness/gen_lisp_impl.py - do not edit; regenerate with the script.",
             "// One registered test per Register row; each runs only its own row's cases from data/sq28b_lispimpl_data.h through the checker of sq28b_lispimpl_support.h.",
             "// The interpreter is dino8-app/src/script/Lisp.cpp, compiled into the kernel test binary under DINO8_TEST_HAS_APP_DRAFTING.",
             "#ifdef DINO8_TEST_HAS_APP_DRAFTING", "", '#include "data/sq28b_lispimpl_data.h"', '#include "sq28b_lispimpl_support.h"', '#include "test_registry.h"', ""]
    for rid in R.order:
        r = R.rows[rid]
        tests.append("D8_EXTRA_TEST(%s) {" % r["test"])
        tests.append("  sq28::Interp in;")
        tests.append("  sq28b::Begin(in);")
        for cl in r["clauses"]:
            tests.append("  // clause: %s %s" % (r["id"], cl["id"]))
            tests.append('  sq28b::RunClause(in, sq28bdata::kRow_%s, "%s");' % (rid, cl["id"]))
        tests.append("}")
        tests.append("")
    tests += ["#endif  // DINO8_TEST_HAS_APP_DRAFTING", ""]
    rows = []
    for rid in R.order:
        r = R.rows[rid]
        corpus = "%d table cases in all (setup statements included). %s" % (len(r["cases"]), r["corpus"])
        r["notes"] += " The 'Acceptance sketch' text earlier in these notes is superseded by the narrowed statement."
        rows.append({"id": r["id"], "test": "extra::" + r["test"], "statement": r["statement"], "corpus": corpus, "tolerance": r["tolerance"],
                     "clauses": r["clauses"], "notes": r["notes"], "cases": len(r["cases"])})
    return "\n".join(data), "\n".join(tests), json.dumps(rows, indent=1, sort_keys=True, ensure_ascii=True) + "\n"


def main():
    R = build()
    outputs = dict(zip([DATA_H, TESTS_CPP, ROWS_JSON], emit(R)))
    assert sorted(r[0] for r in REMAINDERS) == sorted(R.order), (sorted(r[0] for r in REMAINDERS), sorted(R.order))
    order = [r for r, _ in REMAINDERS]
    outputs[SPLIT_JSON] = json.dumps(split_rows(order), indent=1, sort_keys=True) + "\n"
    if "--check" in sys.argv:
        bad = [p for p, t in outputs.items() if not os.path.exists(p) or open(p, encoding="utf-8", newline="").read() != t]
        if bad:
            print("DIFFERS: " + ", ".join(bad))
            return 1
        print("outputs identical")
        return 0
    for p, t in outputs.items():
        os.makedirs(os.path.dirname(p), exist_ok=True)
        with open(p, "w", encoding="utf-8", newline="") as f:
            f.write(t)
    print("rows %d, cases %d" % (len(R.order), sum(len(R.rows[k]["cases"]) for k in R.order)))
    for k in R.order:
        print(" ", PREFIX + k, len(R.rows[k]["cases"]))
    return 0


if __name__ == "__main__":
    sys.exit(main())
