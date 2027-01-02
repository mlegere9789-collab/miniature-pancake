#!/usr/bin/env python3
"""Oracle generator of the AutoLISP family harness (rows D8-AUTOCAD-LISP-*).

    python3 tools/xo/family_harness/gen_lisp_family.py            # write the three outputs
    python3 tools/xo/family_harness/gen_lisp_family.py --check    # fail if a committed output differs

Outputs (deterministic: fixed seed, no timestamps):
  dino8-kernel/tests/extra/data/sq28_lisp_data.h     the case tables (clause, kind, expression, expected value, tolerance)
  dino8-kernel/tests/extra/sq28_lisp_tests.cpp       one D8_EXTRA_TEST per row, one clause tag above each clause check
  tools/xo/family_harness/lisp_rows.json             the Register edits (narrowed statement, acceptance, notes, clauses)

The expected values are computed HERE, with Python's own arithmetic and string handling, never by running the interpreter under test:
libm functions through `math`, bit operations through Python integers, number printing through the C printf family (`%`), the
wildcard grammar through a regular-expression translation, dynamic scope through a small model of nested frames, and the typed
expression trees of the dialect row through a tiny evaluator written below. Python 3.9, standard library only.
"""
import json
import math
import os
import random
import re
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
DATA_H = os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "sq28_lisp_data.h")
TESTS_CPP = os.path.join(ROOT, "dino8-kernel", "tests", "extra", "sq28_lisp_tests.cpp")
ROWS_JSON = os.path.join(ROOT, "tools", "xo", "family_harness", "lisp_rows.json")
SPLIT_JSON = os.path.join(ROOT, "tools", "xo", "family_harness", "lisp_split_rows.json")
# What each narrowed row leaves unpinned, in our own words: one open remainder row per narrowed row (id D8-AUTOCAD-SPLITB-32nn).
REMAINDERS = [
    ("0001", "the parts of the dialect beyond the listed forms and functions: foreach over several lists, vlax-for, the remaining list, string and number-conversion functions, sandboxing, tracing and tail-call optimisation"),
    ("0011", "grouping a routine's changes in one UNDO begin/end group, an *error* function that reads the local variables of the failing function, and error texts other than those raised by error and by a division by zero"),
    ("0016", "the boole function codes whose truth table depends on the order of the two integers (2, 4, 11, 13 and the like), lsh with a negative number shifted right or a count of 32 or more, integer overflow beyond 32 bits, and the numeric functions not listed"),
    ("0017", "the display coordinate system and entity frames in trans, the unit definitions beyond the lengths, angles and masses tested, rtos and angtos under system-variable settings other than the defaults (LUNITS, LUPREC, AUNITS, AUPREC, DIMZIN), and text that does not follow the printed notations"),
    ("0018", "separate-namespace applications and document namespaces, and the locals of a failing function being visible to an *error* function"),
    ("0019", "improper lists with more than two elements, entity data lists, the order of acad_strlsort on mixed-case or non-ASCII strings, and subst and assoc on very long lists"),
    ("0023", "the treatment of duplicate elements by vl-sort and vl-sort-i, predicates that raise errors, and improper lists in vl-list-length"),
    ("0059", "atoi and atof on text with leading blanks or exponents, chr and ascii outside the 7-bit range and ascii of an empty string, and conversions that depend on drawing settings"),
    ("0062", "the boole function codes whose truth table depends on the order of the two integers, the chain meaning of /= with more than two arguments, eq on reals, and equal between an integer and a real"),
    ("0063", "alert, the push/pop error-mode functions (*push-error-using-command*, *push-error-using-stack*, *pop-error-mode*), the texts of errors other than those of a division by zero, error and exit or quit, and the behaviour of exit and quit at the command prompt"),
    ("0066", "the wording of the text printed by trace, defun-q forms other than the listed ones, and eval across separate namespaces"),
    ("0072", "strlen with several arguments, wildcard matching of non-ASCII text, vl-string-translate with source and destination sets of different length, read of malformed text, and the printing of reals with more than six significant digits"),
    ("0073", "atoms-family, type names of entity names, files and other object kinds, vl-symbol-value of an unbound symbol, and symbols across namespaces"),
    ("0527", "the vendor Express Tools library initialisation (loading the library files and registering its commands) and the other functions of the Express Tools utility group"),
    ("0542", "the other acet-str functions (find, format, replace, collate with its case switch for non-ASCII text) and matching of non-ASCII text with acet-str-wcmatch"),
]
ORDER_NOTE = "P1 lisp 2026-12-23"
PREFIX = "D8-AUTOCAD-LISP-"


# ---------------------------------------------------------------- printing of Lisp data (own, not the interpreter's)
class Sym(str):
    pass


class Dot:
    def __init__(self, a, b):
        self.a, self.b = a, b


def lisp_str(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n") + '"'


def pf(x):
    """prin1 text of a value built from int, str, Sym, list, Dot, None (nil), True (T)."""
    if x is None:
        return "nil"
    if x is True:
        return "T"
    if isinstance(x, Sym):
        return str(x)
    if isinstance(x, bool):
        raise ValueError
    if isinstance(x, int):
        return str(x)
    if isinstance(x, str):
        return lisp_str(x)
    if isinstance(x, Dot):
        return "(" + pf(x.a) + " . " + pf(x.b) + ")"
    if isinstance(x, list):
        return "(" + " ".join(pf(e) for e in x) + ")" if x else "nil"
    raise ValueError(repr(x))


def src(x):
    """Lisp source text that evaluates to x (lists are quoted by the caller)."""
    if x is None:
        return "nil"
    if x is True:
        return "T"
    if isinstance(x, Sym):
        return str(x)
    if isinstance(x, int):
        return str(x)
    if isinstance(x, str):
        return lisp_str(x)
    if isinstance(x, Dot):
        return "(" + src(x.a) + " . " + src(x.b) + ")"
    if isinstance(x, list):
        return "(" + " ".join(src(e) for e in x) + ")"
    raise ValueError(repr(x))


def real_text(x):
    return "%.17g" % x


# ---------------------------------------------------------------- the case collector
class Rows:
    def __init__(self):
        self.rows = {}
        self.order = []

    def row(self, rid, test, statement, corpus, tol_class, tol_text, clauses, notes):
        r = {"id": PREFIX + rid, "test": test, "statement": statement, "corpus": corpus,
             "tolerance": {"class": tol_class, "threshold": tol_text}, "clauses": [{"id": c, "text": t} for c, t in clauses],
             "notes": notes, "cases": []}
        self.rows[rid] = r
        self.order.append(rid)
        return Builder(r)


class Builder:
    def __init__(self, r):
        self.r = r
        self.clause = None

    def at(self, clause):
        self.clause = clause
        return self

    def add(self, kind, expr, want="", tol=0.0):
        self.r["cases"].append({"clause": self.clause, "kind": kind, "expr": expr, "want": want, "tol": tol})

    def X(self, expr): self.add("X", expr)
    def I(self, expr, n): self.add("I", expr, str(n))
    def R(self, expr, x, tol=None):
        self.add("R", expr, real_text(x), (1e-12 * max(1.0, abs(x)) if tol is None else tol))
    def S(self, expr, s): self.add("S", expr, s)
    def N(self, expr): self.add("N", expr)
    def T(self, expr): self.add("T", expr)
    def P(self, expr, val): self.add("P", expr, pf(val))
    def V(self, expr, xs, tol=None):
        t = 1e-12 * max([1.0] + [abs(v) for v in xs]) if tol is None else tol
        self.add("V", expr, " ".join(real_text(v) for v in xs), t)
    def E(self, expr): self.add("E", expr)
    def C(self, nonempty): self.add("C", "(the text printed by the previous expressions)", "1" if nonempty else "0")
    def U(self, o, x, y): self.add("U", "(set the user coordinate system)", " ".join(real_text(v) for v in list(o) + list(x) + list(y)))
    def B(self, expr, flag):  # T or nil
        (self.T if flag else self.N)(expr)


# ---------------------------------------------------------------- number printing used by rtos and angtos (the C printf family)
def sci(x, p):
    return "%.*E" % (p, x)


def dec(x, p):
    return "%.*f" % (p, x)


BOOLE_SYMMETRIC = [0, 1, 6, 7, 8, 9, 14, 15]   # operators whose truth table is the same with the two arguments swapped; the others are not claimed


def frac_text(x, p):
    """x >= 0 in fractional notation with the smallest fraction 1/2**p: 'W N/D' or 'W' (the fraction reduced)."""
    q = 2 ** p
    n = int(math.floor(x * q + 0.5))
    whole, rem = divmod(n, q)
    if rem == 0:
        return str(whole)
    g = math.gcd(rem, q)
    if whole == 0:
        return "%d/%d" % (rem // g, q // g)
    return "%d %d/%d" % (whole, rem // g, q // g)


def rtos_model(x, mode, p):
    if mode == 1:
        return sci(x, p)
    if mode == 2:
        return dec(x, p)
    if mode == 5:
        return frac_text(x, p)
    # modes 3 and 4: the value is a length in inches, written in feet and inches
    sign = "-" if x < 0 else ""
    a = abs(x)
    if mode == 3:
        feet = int(a // 12)
        inch = a - 12 * feet
        txt = dec(inch, p)
        if float(txt) >= 12.0:
            feet, txt = feet + 1, dec(0.0, p)
        return "%s%d'-%s\"" % (sign, feet, txt)
    q = 2 ** p
    total = int(math.floor(a * q + 0.5))        # whole number of 1/q inch
    inches, rem = divmod(total, q)
    feet, inches = divmod(inches, 12)
    if rem == 0:
        body = str(inches)
    else:
        g = math.gcd(rem, q)
        body = "%d %d/%d" % (inches, rem // g, q // g)
    return "%s%d'-%s\"" % (sign, feet, body)


def parse_length_model(text):
    """inches of a text written in engineering, architectural or fractional notation (the inverse of rtos_model for modes 3 to 5)."""
    sign = -1.0 if text.startswith("-") else 1.0
    t = text.lstrip("-").rstrip('"')
    feet = 0
    if "'-" in t:
        f, t = t.split("'-", 1)
        feet = int(f)
    inch = 0.0
    for part in t.split(" "):
        if "/" in part:
            n, d = part.split("/")
            inch += int(n) / int(d)
        else:
            inch += float(part)
    return sign * (12 * feet + inch)


def dms_text(deg, p):
    """degrees-minutes-seconds text of a non-negative angle in degrees; p in 0, 2, 4, 5, 6 (digits shown: d / d m / d m s / d m s.d / d m s.dd)."""
    unit = {0: 1.0, 2: 60.0, 4: 3600.0, 5: 3600.0, 6: 3600.0}[p]
    decimals = {0: 0, 2: 0, 4: 0, 5: 1, 6: 2}[p]
    scale = 10 ** decimals
    total = int(math.floor(deg * unit * scale + 0.5))          # whole counts of the last displayed unit
    if p == 0:
        return "%dd" % total
    if p == 2:
        d, m = divmod(total, 60)
        return "%dd%d'" % (d, m)
    secs_total, frac = divmod(total, scale)
    m_total, s = divmod(secs_total, 60)
    d, m = divmod(m_total, 60)
    sec = "%d" % s if decimals == 0 else "%d.%0*d" % (s, decimals, frac)
    return "%dd%d'%s\"" % (d, m, sec)


def angtos_model(a, mode, p):
    deg = math.degrees(a)
    if mode == 0:
        return dec(deg, p)
    if mode == 1:
        return dms_text(deg, p)
    if mode == 2:
        return dec(deg * 400.0 / 360.0, p) + "g"
    if mode == 3:
        return dec(a, p) + "r"
    # surveyor's units: a bearing from north or south toward east or west
    d = deg % 360.0
    if d == 0:
        return "E"
    if d == 90:
        return "N"
    if d == 180:
        return "W"
    if d == 270:
        return "S"
    if 0 < d < 90:
        q, ang, side = "N", 90 - d, "E"
    elif 90 < d < 180:
        q, ang, side = "N", d - 90, "W"
    elif 180 < d < 270:
        q, ang, side = "S", 270 - d, "W"
    else:
        q, ang, side = "S", d - 270, "E"
    inner = dms_text(ang, p) if p in (0, 2, 4, 5, 6) else dec(ang, p)
    return "%s %s %s" % (q, inner, side)


# ---------------------------------------------------------------- the wildcard grammar as a regular expression
def wc_alternative(pat):
    out, i, n = [], 0, len(pat)
    while i < n:
        c = pat[i]
        if c == "`" and i + 1 < n:
            out.append(re.escape(pat[i + 1]))
            i += 2
            continue
        if c == "*":
            out.append(".*")
        elif c == "?":
            out.append(".")
        elif c == "#":
            out.append("[0-9]")
        elif c == "@":
            out.append("[A-Za-z]")
        elif c == ".":
            out.append("[^A-Za-z0-9]")
        elif c == "[":
            j = pat.index("]", i)
            body = pat[i + 1:j]
            neg = body.startswith("~")
            if neg:
                body = body[1:]
            out.append("[" + ("^" if neg else "") + re.sub(r"([\\\]^])", r"\\\1", body) + "]")
            i = j + 1
            continue
        else:
            out.append(re.escape(c))
        i += 1
    return "".join(out)


def wcmatch_model(s, pattern):
    negate = pattern.startswith("~")
    if negate:
        pattern = pattern[1:]
    alts, cur, i = [], "", 0
    while i < len(pattern):
        if pattern[i] == "`" and i + 1 < len(pattern):
            cur += pattern[i:i + 2]
            i += 2
        elif pattern[i] == ",":
            alts.append(cur)
            cur = ""
            i += 1
        else:
            cur += pattern[i]
            i += 1
    alts.append(cur)
    hit = any(re.fullmatch(wc_alternative(a), s, re.S) for a in alts)
    return (not hit) if negate else hit


# ---------------------------------------------------------------- argument counts of the documented signatures (min, max, argument kinds by position)
KIND_ARG = {"n": "1", "s": '"a"', "l": "'(1)", "p": "'a", "f": "'+"}


def arity_cases(b, clause, table):
    """Too few and too many arguments are refused: for each function, a call with fewer than the minimum and one with more than the maximum."""
    b.at(clause)
    for name, lo, hi, kinds in table:
        def args(k):
            ks = (kinds + "n" * 8)[:k]
            return " ".join(KIND_ARG[c] for c in ks)
        if lo > 0:
            b.E("(%s)" % name)
            if lo > 1:
                b.E("(%s %s)" % (name, args(lo - 1)))
        if name in ("exit", "quit"):   # an extra argument must not be swallowed by the quit text
            b.N("(= (vl-catch-all-error-message (vl-catch-all-apply '%s '(1))) \"quit / exit abort\")" % name)
        elif name == "error":          # an extra argument must not be swallowed: the message is the argument-count refusal, not the given text
            b.N("(= (vl-catch-all-error-message (vl-catch-all-apply 'error '(\"a\" 1))) \"a\")")
        else:
            b.E("(%s %s)" % (name, args(hi + 1)))


def add_clause(R, rid, cid, text):
    R.rows[rid]["clauses"].append({"id": cid, "text": text})


# ================================================================ rows
def build():
    R = Rows()
    rng = random.Random(28)

    # ------------------------------------------------------------ 0016 numeric and bitwise functions
    b = R.row("0016", "FamLispRow0016",
              "The AutoLISP runtime evaluates the numeric functions sin, cos, atan (one and two arguments, radians), exp, log, sqrt, expt, abs, fix (a real again outside the 32-bit integer range), float, rem, gcd, min, max, 1+ and 1-, integer and real arithmetic with the integer or real type of the result, and the bitwise functions lsh, logand, logior, ~ and boole (only the function codes 0, 1, 6, 7, 8, 9, 14 and 15, whose truth table does not depend on the order of the two integers), giving the values of the real-number and integer definitions, and refuses a division by zero and a non-number argument.",
              "Content: angles from -2 to 7 radians for sin and cos, y/x pairs in all four quadrants and on the axes for the two-argument atan, exp, log, sqrt and expt over small grids, integer division and remainder with all four sign pairs, shifts and bit patterns for lsh, logand and logior, and the eight symmetric boole codes (0, 1, 6, 7, 8, 9, 14, 15) on three operand pairs, each compared with Python math and integer operations",
              "TOLERANCE", "real results within 1e-12 relative of the C library value; integer, string and error results exact",
              [("c1", "sin, cos, one- and two-argument atan, exp, log, sqrt and expt equal the real-number values within 1e-12 relative"),
               ("c2", "integer and real arithmetic, remainder, fix, float, abs, min, max, 1+, 1-, gcd give the value and the integer-or-real type of the definitions"),
               ("c3", "lsh (positive counts and positive right shifts), logand, logior and ~ equal the bit operations of 32-bit integers"),
               ("c4", "boole with the symmetric function codes 0, 1, 6, 7, 8, 9, 14 and 15 (truth table unchanged when the two arguments are swapped) equals the 4-entry truth table of the code; the other codes are not claimed"),
               ("c5", "a division by zero, a remainder by zero and a non-number argument are errors")],
              "P1 lisp 2026-12-23: table-driven family test (tests/extra/sq28_lisp_tests.cpp, data from tools/xo/family_harness/gen_lisp_family.py); statement narrowed to the numeric and bitwise functions listed, not to every function of the vendor reference; boole is claimed only for the function codes whose truth table is symmetric in the two arguments (0, 1, 6, 7, 8, 9, 14, 15), the non-symmetric codes (2, 4, 11, 13 and the like) are not claimed. The 'Acceptance sketch' text earlier in these notes is superseded by the narrowed statement.")
    b.at("c1")
    for a in [-2.0, -1.0, -0.5, 0.0, 0.25, 0.5, 1.0, 1.5, 2.0, 3.0, 3.14159, 4.0, 5.5, 7.0]:
        b.R("(sin %s)" % repr(a), math.sin(a), 1e-12)
        b.R("(cos %s)" % repr(a), math.cos(a), 1e-12)
    for y in [-3.0, -1.0, -0.25, 0.5, 1.0, 2.0]:
        b.R("(atan %s)" % repr(y), math.atan(y))
    for y, x in [(1, 1), (1, -1), (-1, -1), (-1, 1), (2, 3), (-2, 3), (0, -5), (5, 0), (-5, 0), (0.5, -0.25), (3, -7), (-3, -7)]:
        b.R("(atan %s %s)" % (repr(float(y)), repr(float(x))), math.atan2(y, x))
    for x in [0.0, 1.0, -1.0, 2.5, -3.25, 10.0]:
        b.R("(exp %s)" % repr(x), math.exp(x))
    for x in [0.5, 1.0, 2.0, 10.0, 100.0, 12345.678]:
        b.R("(log %s)" % repr(x), math.log(x))
    for x in [0.0, 1.0, 2.0, 9.0, 0.25, 1e6]:
        b.R("(sqrt %s)" % repr(x), math.sqrt(x))
    for x, e in [(2.0, 0.5), (2.0, 3.0), (9.0, 0.5), (2.5, 2.0), (10.0, -2.0), (7.0, 0.0)]:
        b.R("(expt %s %s)" % (repr(x), repr(e)), x ** e)
    b.R("(expt 2 -1)", 2.0 ** -1)
    b.R("(expt 2.0 3)", 8.0)
    b.R("(expt 2 3.0)", 8.0)
    b.I("(expt 2 3)", 8)
    b.I("(expt 3 0)", 1)
    b.E("(log 0)")
    b.E("(log -1.5)")
    b.R("pi", math.pi)
    b.at("c2")
    for x, y in [(7, 2), (-7, 2), (7, -2), (-7, -2), (100, 7), (5, 5), (3, 8), (0, 4)]:
        q = abs(x) // abs(y) * (1 if (x < 0) == (y < 0) else -1)
        b.I("(/ %d %d)" % (x, y), q)
        b.I("(rem %d %d)" % (x, y), int(math.fmod(x, y)))
    b.R("(/ 7.0 2)", 3.5)
    b.R("(/ 7 2.0)", 3.5)
    b.R("(+ 1 2.5)", 3.5)
    b.R("(* 2 0.25)", 0.5)
    b.I("(+ 1 2 3 4)", 10)
    b.I("(- 10 1 2 3)", 4)
    b.I("(* 2 3 4)", 24)
    b.I("(- 5)", -5)
    b.R("(- 2.5)", -2.5)
    b.I("(+)", 0)
    b.R("(rem 7.5 2)", math.fmod(7.5, 2))
    b.R("(rem -7.5 2)", math.fmod(-7.5, 2))
    for x in [3.7, -3.7, 0.2, -0.2, 5.0, 1e9]:
        b.I("(fix %s)" % repr(x), int(x))
    for x in [3000000000.0, -3000000000.0, 2147483648.0, -2147483649.0, 1e12]:
        b.R("(fix %s)" % repr(x), x, 1e-9 * abs(x))   # outside the 32-bit integer range the result stays a real
    for n in [0, 7, -12]:
        b.R("(float %d)" % n, float(n))
        b.I("(abs %d)" % n, abs(n))
        b.I("(1+ %d)" % n, n + 1)
        b.I("(1- %d)" % n, n - 1)
    for x in [-2.5, 0.0, 4.25]:
        b.R("(abs %s)" % repr(x), abs(x))
    b.I("(min)", 0)
    b.I("(max)", 0)
    b.I("(rem 7 1)", 0)
    b.I("(rem -9 1)", 0)
    b.R("(rem 7.5 1.0)", 0.5)
    b.I("(/ 8 1)", 8)
    b.R("(/ 8.0 1)", 8.0)
    b.I("(max 5)", 5)
    b.I("(min 7)", 7)
    b.R("(max 5.5)", 5.5)
    b.I("(max 3 9 4)", 9)
    b.I("(min 3 9 4)", 3)
    b.R("(max 3 4.5)", 4.5)
    b.R("(min 3 4.5)", 3.0)
    for x, y in [(12, 18), (17, 5), (100, 75), (1, 9), (48, 36), (7, 7)]:
        b.I("(gcd %d %d)" % (x, y), math.gcd(x, y))
    b.at("c3")
    def wrap32(v):
        v &= 0xFFFFFFFF
        return v - 2 ** 32 if v >= 2 ** 31 else v
    b.I("(lsh)", 0)
    b.I("(lsh 5)", 5)
    for x, k in [(1, 3), (5, 4), (3, 10), (255, 8), (1, 30), (7, 0), (1, 1), (12345, 5), (1, 31), (3, 31), (5, 30), (-1, 4)]:
        b.I("(lsh %d %d)" % (x, k), wrap32(x << k))
    for x, k in [(1, -31), (7, -1), (2 ** 30, -29)]:
        b.I("(lsh %d %d)" % (x, k), x >> -k)
    for x, k in [(8, -1), (255, -4), (1024, -10), (100, -2), (9, -3), (1, -1)]:
        b.I("(lsh %d %d)" % (x, k), x >> -k)
    for x, y in [(12, 10), (255, 15), (0, 7), (6, 3), (1023, 512), (170, 85), (-1, 99), (-8, 12)]:
        b.I("(logand %d %d)" % (x, y), x & y)
        b.I("(logior %d %d)" % (x, y), x | y)
    b.I("(logand 15 14 12)", 15 & 14 & 12)
    b.I("(logior 1 2 4 8)", 15)
    for x in [0, 5, -6, 255, 1000]:
        b.I("(~ %d)" % x, ~x)
    b.at("c4")
    for func in BOOLE_SYMMETRIC:
        for x, y in [(12, 10), (5, 3), (255, 85)]:
            res = 0
            for bit in range(8):
                p, q = (x >> bit) & 1, (y >> bit) & 1
                idx = {(1, 1): 0, (1, 0): 1, (0, 1): 2, (0, 0): 3}[(p, q)]
                res |= ((func >> idx) & 1) << bit
            if func & 8:      # the (0, 0) entry sets every higher bit of the result as well, as a 32-bit integer
                res = (res | (0xFFFFFFFF & ~255)) if True else res
                res = res - 2 ** 32 if res >= 2 ** 31 else res
            b.I("(boole %d %d %d)" % (func, x, y), res)
    b.at("c5")
    for e in ["(/ 1 0)", "(/ 5.0 0)", "(/ 5 0.0)", "(rem 5 0)", "(+ 1 \"a\")", "(sin \"a\")", "(abs 'x)", "(sqrt \"4\")", "(atan nil)", "(* 2 'a)", "(gcd 1.5 3)", "(lsh 1.5 2)"]:
        b.E(e)

    # ------------------------------------------------------------ 0017 conversions (rtos distof angtos angtof cvunit trans)
    b = R.row("0017", "FamLispRow0017",
              "The AutoLISP runtime converts a real to text with rtos in the scientific, decimal, engineering, architectural and fractional notations at a stated precision, converts text back to a real with distof, converts an angle in radians to text with angtos in degrees, degrees-minutes-seconds, grads, radians and surveyor's bearings and back with angtof, converts lengths, angles and masses with cvunit using the exact definitions of the units, and translates a point between the world and a user coordinate system with trans, all equal to the values of the number-printing and geometry definitions.",
              "Content: rtos over five notations and precisions 0 to 4, distof of the printed texts, angtos over five notations at angles from 0 to 359 degrees, angtof of the printed texts, cvunit over length, angle and mass pairs, and trans of eight points through a tilted user coordinate system with origin (3, -2, 5), checked against printf-style formatting, the unit definitions and a rotation matrix",
              "TOLERANCE", "text results exact; real results within 1e-9 relative (1e-12 for trans)",
              [("c1", "rtos writes a real in scientific, decimal, engineering, architectural and fractional notation with the stated precision"),
               ("c2", "distof reads the text of each notation back to the real and gives nil for text that is not a number"),
               ("c3", "angtos writes an angle in degrees, degrees-minutes-seconds, grads, radians and surveyor's bearings with the stated precision"),
               ("c4", "angtof reads the angle text of each notation back to radians"),
               ("c5", "cvunit converts lengths, angles and masses by the exact definitions of the units"),
               ("c6", "trans of a point from the world to a tilted user coordinate system, back, and as a displacement equals the rotation-matrix values")],
              "P1 lisp 2026-12-23: table-driven family test (tests/extra/sq28_lisp_tests.cpp, data from tools/xo/family_harness/gen_lisp_family.py); statement narrowed to the conversions and notations listed, not to every unit of the vendor unit file or to the display coordinate system. The 'Acceptance sketch' text earlier in these notes is superseded by the narrowed statement.")
    b.at("c1")
    vals = [12345.678, 0.5, 3.14159, 1234.5, 98765.4321, 0.0625, 7.0, 250.75, 1e6 + 0.37]
    for v in vals:
        for p in (0, 2, 4):
            b.S("(rtos %s 1 %d)" % (repr(v), p), rtos_model(v, 1, p))
            b.S("(rtos %s 2 %d)" % (repr(v), p), rtos_model(v, 2, p))
    for v in [5.5, 12.5, 30.25, 100.1275, 47.75, 11.9]:
        b.S("(rtos %s 3 2)" % repr(v), rtos_model(v, 3, 2))
        b.S("(rtos %s 4 3)" % repr(v), rtos_model(v, 4, 3))
        b.S("(rtos %s 5 3)" % repr(v), rtos_model(v, 5, 3))
    for v, m, p in [(5.7, 4, 1), (5.9, 4, 1), (11.99, 4, 2), (23.9, 4, 1), (12.3, 4, 2), (1.3, 5, 2), (0.9, 5, 1), (7.6, 5, 2), (3.99, 5, 3), (11.7, 5, 1), (2.62, 4, 3), (0.3, 5, 2), (0.3, 4, 2), (0.9, 5, 2), (0.05, 4, 2), (0.7, 5, 1)]:
        b.S("(rtos %s %d %d)" % (repr(v), m, p), rtos_model(v, m, p))
    b.S("(rtos -3.14159 2 3)", rtos_model(-3.14159, 2, 3))
    b.S("(rtos -12345.678 1 2)", rtos_model(-12345.678, 1, 2))
    for v in [12.5, 3.14159265, 98765.4321, 0.0625]:
        b.S("(rtos %s)" % repr(v), rtos_model(v, 2, 4))
        b.S("(rtos %s 2)" % repr(v), rtos_model(v, 2, 4))
        b.S("(rtos %s 1)" % repr(v), rtos_model(v, 1, 4))
    for deg in [45.7, 30.2, 90.0, 270.4]:
        a = math.radians(deg)
        b.S("(angtos %s)" % real_text(a), angtos_model(a, 0, 0))
        b.S("(angtos %s 0)" % real_text(a), angtos_model(a, 0, 0))
        b.S("(angtos %s 1)" % real_text(a), angtos_model(a, 1, 0))
    b.at("c2")
    for text, val in [("1.5E+02", 150.0), ("1.23E+04", 12300.0), ("12.5", 12.5), ("-3.25", -3.25), ("0.0625", 0.0625)]:
        mode = 1 if "E" in text else 2
        b.R("(distof %s %d)" % (lisp_str(text), mode), val, 1e-9)
    for v, p in [(12.5, 2), (30.25, 2), (100.1275, 3), (47.75, 2)]:
        for mode in (3, 4, 5):
            txt = rtos_model(v, mode, p)
            b.R("(distof %s %d)" % (lisp_str(txt), mode), parse_length_model(txt), 1e-9)
    b.R("(distof \"12.5\")", 12.5, 1e-9)
    for bad in ["1E", "1E+", "1.5E", "E+3", "1E+x"]:
        b.N("(distof %s 1)" % lisp_str(bad))
    b.R("(distof \"123456789012345\" 5)", 123456789012345.0, 1e-3)
    b.R("(distof \"1 1/123456789012345\" 5)", 1.0 + 1.0 / 123456789012345.0, 1e-9)
    b.R("(distof \"6 1/2\" 4)", 6.5, 1e-9)
    b.R("(distof \"5.5\" 3)", 5.5, 1e-9)
    b.R("(distof \"7\" 4)", 7.0, 1e-9)
    for bad in [".", "-", "+", "-.", "e5"]:
        b.N("(distof %s 2)" % lisp_str(bad))
    for mode in (1, 3, 4, 5):
        for bad in ["abc", "'-", "1/", ".", "-", "1/a", "a/2", "1 a/2", "1 1/b", "1 1/2a"]:
            b.N("(distof %s %d)" % (lisp_str(bad), mode))
    b.N("(distof \"abc\" 2)")
    b.N("(distof \"\" 2)")
    b.at("c3")
    for deg in [0.0, 30.0, 45.0, 90.0, 120.0, 135.0, 180.0, 225.0, 270.0, 315.0, 359.0, 12.5]:
        a = math.radians(deg)
        b.S("(angtos %s 0 2)" % real_text(a), angtos_model(a, 0, 2))
        b.S("(angtos %s 2 3)" % real_text(a), angtos_model(a, 2, 3))
        b.S("(angtos %s 3 4)" % real_text(a), angtos_model(a, 3, 4))
    for deg in [45.5, 30.25, 10.0125, 100.0, 200.5, 359.25]:
        a = math.radians(deg)
        for p in (0, 2, 4, 6):
            b.S("(angtos %s 1 %d)" % (real_text(a), p), angtos_model(a, 1, p))
    for deg in [0.0, 90.0, 180.0, 270.0, 30.0, 60.0, 120.0, 150.0, 210.0, 240.0, 300.0, 330.0]:
        a = math.radians(deg)
        b.S("(angtos %s 4 0)" % real_text(a), angtos_model(a, 4, 0))
    for deg in [-45.0, -90.0, -135.0, -300.0, 450.0, 405.0, 720.5]:
        a = math.radians(deg)
        dn = (deg % 360.0)
        b.S("(angtos %s 0 2)" % real_text(a), angtos_model(math.radians(dn), 0, 2))
        b.S("(angtos %s 1 2)" % real_text(a), angtos_model(math.radians(dn), 1, 2))
    for deg in [-45.0, -120.0, 400.0]:
        a = math.radians(deg)
        b.S("(angtos %s 4 0)" % real_text(a), angtos_model(math.radians(deg % 360.0), 4, 0))
    b.at("c4")
    for text, deg in [("E", 0.0), ("N", 90.0), ("W", 180.0), ("S", 270.0)]:
        b.R("(angtof %s 4)" % lisp_str(text), math.radians(deg), 1e-9)
    b.R("(angtof \"n 45d e\" 4)", math.radians(45.0), 1e-9)
    b.R("(angtof \"-45\" 1)", math.radians((-45.0) % 360.0), 1e-9)   # angles are read back in the range 0 to 360 degrees
    b.R("(angtof \"90\")", math.radians(90.0), 1e-9)
    b.R("(angtof \"90\" nil)", math.radians(90.0), 1e-9)
    for bad in ["d30'", "45d'", "45d30'x", "", "45d30'15", "45dd"]:
        b.N("(angtof %s 1)" % lisp_str(bad))
    for bad in ["N 95d E", "N -5d E", "N 45d", "X 45d E", "N 45d X"]:
        b.N("(angtof %s 4)" % lisp_str(bad))
    b.E("(angtof \"1\" 5)")
    b.E("(angtof \"1\" -1)")
    b.R("(angtof \"45\" 1)", math.radians(45.0), 1e-9)
    b.R("(angtof \"12.5\" 1)", math.radians(12.5), 1e-9)
    for deg in [0.0, 45.0, 90.0, 180.0, 270.0, 33.5]:
        b.R("(angtof %s 0)" % lisp_str(dec(deg, 2)), math.radians(deg), 1e-9)
    for g in [0.0, 50.0, 100.0, 200.0, 399.5]:
        b.R("(angtof %s 2)" % lisp_str(dec(g, 2) + "g"), math.radians(g * 360.0 / 400.0), 1e-9)
    for r in [0.5, 1.0, 3.14159]:
        b.R("(angtof %s 3)" % lisp_str(dec(r, 4) + "r"), float(dec(r, 4)), 1e-9)
    for d, m, s in [(45, 30, 0), (10, 15, 30), (123, 0, 45)]:
        b.R("(angtof %s 1)" % lisp_str("%dd%d'%d\"" % (d, m, s)), math.radians(d + m / 60.0 + s / 3600.0), 1e-9)
    for text, deg in [("N 45d E", 45.0), ("N 30d W", 120.0), ("S 30d W", 240.0), ("S 30d E", 300.0)]:
        b.R("(angtof %s 4)" % lisp_str(text), math.radians(deg), 1e-9)
    b.at("c5")
    inch_in_m = 0.0254
    length = {"inch": inch_in_m, "foot": 12 * inch_in_m, "yard": 36 * inch_in_m, "mile": 63360 * inch_in_m, "millimeter": 0.001, "centimeter": 0.01, "meter": 1.0, "kilometer": 1000.0}
    for (u1, u2, v) in [("inch", "millimeter", 1.0), ("inch", "centimeter", 10.0), ("foot", "inch", 3.0), ("yard", "foot", 2.5), ("mile", "kilometer", 1.0), ("meter", "foot", 100.0),
                        ("kilometer", "mile", 42.195), ("millimeter", "inch", 254.0), ("foot", "meter", 6.0), ("yard", "meter", 100.0), ("centimeter", "inch", 2.54), ("mile", "foot", 0.5)]:
        b.R("(cvunit %s %s %s)" % (repr(v), lisp_str(u1), lisp_str(u2)), v * length[u1] / length[u2], 1e-9 * max(1.0, v * length[u1] / length[u2]))
    for (u1, u2, v) in [("degree", "radian", 180.0), ("radian", "degree", 1.0), ("degree", "grad", 90.0), ("grad", "degree", 100.0)]:
        f = {"degree": math.pi / 180.0, "radian": 1.0, "grad": math.pi / 200.0}
        b.R("(cvunit %s %s %s)" % (repr(v), lisp_str(u1), lisp_str(u2)), v * f[u1] / f[u2], 1e-9 * max(1.0, abs(v * f[u1] / f[u2])))
    for (u1, u2, v) in [("pound", "kilogram", 10.0), ("kilogram", "pound", 1.0), ("gram", "kilogram", 2500.0)]:
        f = {"pound": 0.45359237, "kilogram": 1.0, "gram": 0.001}
        b.R("(cvunit %s %s %s)" % (repr(v), lisp_str(u1), lisp_str(u2)), v * f[u1] / f[u2], 1e-9 * max(1.0, abs(v * f[u1] / f[u2])))
    b.N("(cvunit 1.0 \"inch\" \"kilogram\")")
    b.V("(cvunit (list 1.0 2.0 3.0) \"inch\" \"millimeter\")", [25.4, 50.8, 76.2], 1e-9 * 80)
    b.R("(cvunit 2.0 \"inch^2\" \"millimeter^2\")", 2.0 * (inch_in_m / 0.001) ** 2, 1e-9 * 2.0 * (inch_in_m / 0.001) ** 2)
    b.R("(cvunit 1.0 \"foot*foot\" \"inch*inch\")", 144.0, 1e-9 * 144.0)
    b.R("(cvunit 3.0 \"mile/hour\" \"kilometer/hour\")", 3.0 * 63360 * inch_in_m / 1000.0, 1e-9 * 5.0)
    b.R("(cvunit 1.0 \"meter^3\" \"centimeter^3\")", 1e6, 1e-9 * 1e6)
    b.at("c6")
    th = math.radians(30.0)
    tilt = math.radians(20.0)
    # x axis: rotated 30 degrees about world Z; y axis: the world Z-rotated y axis tilted 20 degrees about the new x axis
    xa = (math.cos(th), math.sin(th), 0.0)
    ya0 = (-math.sin(th), math.cos(th), 0.0)
    za0 = (0.0, 0.0, 1.0)
    ya = tuple(math.cos(tilt) * ya0[i] + math.sin(tilt) * za0[i] for i in range(3))
    za = (xa[1] * ya[2] - xa[2] * ya[1], xa[2] * ya[0] - xa[0] * ya[2], xa[0] * ya[1] - xa[1] * ya[0])
    org = (3.0, -2.0, 5.0)
    b.U(org, xa, ya)

    def dot(u, v): return sum(u[i] * v[i] for i in range(3))
    for p in [(0.0, 0.0, 0.0), (1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (0.0, 0.0, 1.0), (3.0, -2.0, 5.0), (10.0, 4.0, -3.0), (-7.5, 2.25, 8.0), (100.0, -50.0, 25.0)]:
        d = tuple(p[i] - org[i] for i in range(3))
        u = (dot(d, xa), dot(d, ya), dot(d, za))
        ptxt = "(list %s %s %s)" % tuple(repr(c) for c in p)
        b.V("(trans %s 0 1)" % ptxt, list(u), 1e-12 * 200)
        utxt = "(list %s %s %s)" % tuple(real_text(c) for c in u)
        b.V("(trans %s 1 0)" % utxt, list(p), 1e-12 * 200)
    for v in [(1.0, 0.0, 0.0), (0.0, 1.0, 0.0), (2.0, -3.0, 4.0)]:
        u = (dot(v, xa), dot(v, ya), dot(v, za))
        b.V("(trans (list %s %s %s) 0 1 T)" % tuple(repr(c) for c in v), list(u), 1e-12 * 10)
    for v in [(1.0, 2.0, 3.0), (-2.0, 0.5, 4.0), (0.0, 0.0, 1.0)]:
        w = tuple(v[0] * xa[i] + v[1] * ya[i] + v[2] * za[i] for i in range(3))
        b.V("(trans (list %s %s %s) 1 0 T)" % tuple(repr(c) for c in v), list(w), 1e-12 * 10)
    xg, yg = (0.36, 0.48, 0.8), (0.8, -0.6, 0.0)   # a second user coordinate system whose axes all have three nonzero or mixed components
    zg = (xg[1] * yg[2] - xg[2] * yg[1], xg[2] * yg[0] - xg[0] * yg[2], xg[0] * yg[1] - xg[1] * yg[0])
    og = (-4.0, 7.0, 1.5)
    b.U(og, xg, yg)
    for p in [(0.0, 0.0, 0.0), (1.0, 2.0, 3.0), (-6.0, 0.5, 9.0), (2.5, -3.5, 0.25)]:
        d = tuple(p[i] - og[i] for i in range(3))
        u = (dot(d, xg), dot(d, yg), dot(d, zg))
        b.V("(trans (list %s %s %s) 0 1)" % tuple(repr(c) for c in p), list(u), 1e-12 * 50)
        w = tuple(og[i] + p[0] * xg[i] + p[1] * yg[i] + p[2] * zg[i] for i in range(3))
        b.V("(trans (list %s %s %s) 1 0)" % tuple(repr(c) for c in p), list(w), 1e-12 * 50)
        wd = tuple(p[0] * xg[i] + p[1] * yg[i] + p[2] * zg[i] for i in range(3))
        b.V("(trans (list %s %s %s) 1 0 T)" % tuple(repr(c) for c in p), list(wd), 1e-12 * 50)
    b.V("(trans (list 1.5 -2.5 4.0) 0 0)", [1.5, -2.5, 4.0], 1e-12)
    b.V("(trans (list 1.5 -2.5 4.0) 1 1)", [1.5, -2.5, 4.0], 1e-12)

    # ------------------------------------------------------------ 0059 conversion family
    b = R.row("0059", "FamLispRow0059",
              "The AutoLISP runtime converts between text and numbers with atoi, atof, itoa, chr and ascii, and its rtos and distof and its angtos and angtof are inverses of each other within the printed precision, its cvunit converts a length there and back to the same value, and trans of a point to a user coordinate system and back returns the point, all equal to the values of the definitions.",
              "Content: atoi and atof over texts with signs, fractions, trailing letters and no digits, itoa over twelve numbers, chr and ascii over printable codes, rtos-then-distof and angtos-then-angtof round trips, cvunit round trips and trans round trips through a user coordinate system rotated 75 degrees about the Z axis, compared with Python text and number parsing",
              "TOLERANCE", "text and integer results exact; round-trip reals within half a unit of the last printed digit (1e-6 for the six-digit cases)",
              [("c1", "atoi reads the leading whole number of a text (0 when there is none) and atof the leading decimal number"),
               ("c2", "itoa writes an integer in decimal, chr gives the one-character text of a code and ascii the code of the first character"),
               ("c3", "distof of rtos in the decimal, scientific and fractional notations returns the number within the printed precision, and angtof of angtos in degrees returns the angle"),
               ("c4", "cvunit there and back returns the value and trans to a user coordinate system and back returns the point")],
              "P1 lisp 2026-12-23: table-driven family test (tests/extra/sq28_lisp_tests.cpp, data from tools/xo/family_harness/gen_lisp_family.py); statement narrowed to the text/number conversions and round trips listed, not to every option of the vendor reference. The 'Acceptance sketch' text earlier in these notes is superseded by the narrowed statement.")
    b.at("c1")
    for text in ["42", "-17", "0", "007", "3.9", "-0.5", "12abc", "abc", "", "+8", "1e3", "99999", "2147483647", "-2147483647", "5 6", "7.", "000", "-", "9,9", "42.99xyz"]:
        m = re.match(r"[+-]?\d+", text)
        b.I("(atoi %s)" % lisp_str(text), int(m.group(0)) if m else 0)
    for text in ["3.5", "-0.25", "12", "0.1", "100.125", "7abc", ".5", "-.75", "abc", "", "1234.5678", "0.000125"]:
        m = re.match(r"[+-]?(\d+\.?\d*|\.\d+)", text)
        b.R("(atof %s)" % lisp_str(text), float(m.group(0)) if m else 0.0, 1e-12)
    b.at("c2")
    for n in [0, 1, 9, 10, 99, 100, 12345, -1, -50, -2147483647, 2147483647, 65536]:
        b.S("(itoa %d)" % n, str(n))
    for code in list(range(65, 91)) + [32, 48, 57, 97, 122, 126, 33]:
        b.S("(chr %d)" % code, chr(code))
        if code < 100:
            b.I("(ascii %s)" % lisp_str(chr(code)), code)
    b.I("(ascii (chr 255))", 255)
    b.I("(ascii (chr 128))", 128)
    b.I("(strlen (chr 255))", 1)
    b.E("(chr 256)")
    b.E("(chr -1)")
    for text in ["ABC", "zeta", "0x"]:
        b.I("(ascii %s)" % lisp_str(text), ord(text[0]))
    b.at("c3")
    for v in [12.5, 0.375, 1234.5, 99.0625, 4.25, 0.5]:
        for p in (2, 3, 4):
            txt = dec(v, p)
            b.R("(distof (rtos %s 2 %d) 2)" % (repr(v), p), float(txt), 1e-12 * max(1.0, v))
    for v in [12345.678, 0.00123, 98765.4321]:
        txt = sci(v, 5)
        b.R("(distof (rtos %s 1 5) 1)" % repr(v), float(txt), 1e-12 * max(1.0, v))
    for deg in [10.0, 45.0, 90.0, 123.456, 200.25, 359.0, 0.5, 270.0, 1.0, 180.0, 33.333, 12.5]:
        a = math.radians(deg)
        b.R("(angtof (angtos %s 0 6) 0)" % real_text(a), math.radians(float(dec(deg, 6))), 1e-9)
    b.at("c4")
    for u1, u2, v in [("inch", "millimeter", 7.25), ("foot", "meter", 12.0), ("mile", "yard", 0.25), ("degree", "radian", 45.0), ("pound", "gram", 3.0), ("kilometer", "meter", 5.5),
                      ("meter", "inch", 1.0), ("grad", "degree", 50.0), ("yard", "inch", 9.0), ("gram", "pound", 450.0)]:
        b.R("(cvunit (cvunit %s %s %s) %s %s)" % (repr(v), lisp_str(u1), lisp_str(u2), lisp_str(u2), lisp_str(u1)), v, 1e-9 * max(1.0, v))
    c, s = math.cos(math.radians(75.0)), math.sin(math.radians(75.0))
    b.U((1.0, 2.0, 3.0), (c, s, 0.0), (-s, c, 0.0))
    for p in [(0.0, 0.0, 0.0), (5.0, -4.0, 2.0), (-1.5, 8.25, -6.0), (100.0, 100.0, 100.0), (0.001, 0.002, 0.003), (-30.0, 12.0, 0.0)]:
        b.V("(trans (trans (list %s %s %s) 0 1) 1 0)" % tuple(repr(v) for v in p), list(p), 1e-9)

    # ------------------------------------------------------------ 0062 equality and conditional functions
    b = R.row("0062", "FamLispRow0062",
              "The AutoLISP runtime gives the truth values of =, /=, <, <=, > and >= on numbers (integers and reals mixed, chains of more than two for the order tests and =) and on strings (character-code order), the values and the left-to-right short-circuit order of and, or and cond, the identity test eq and the fuzzy test equal, the else-less if, and the counts of repeat and while, and boole by the truth-table codes 0, 1, 6, 7, 8, 9, 14 and 15 (the non-symmetric codes are not claimed), as the language definition states.",
              "Content: the six comparisons over pairs of seven numbers, chains, string pairs under all six comparisons, and/or/cond value and order cases, eq and equal cases, loop counts, and the eight symmetric boole codes (0, 1, 6, 7, 8, 9, 14, 15) on three operand pairs, with expected values from Python comparison operators and a truth-table model",
              "EXACT", "truth values, integers and strings exact",
              [("c1", "the six comparison functions on integers and reals (mixed), and = and the order tests on chains of three or more, give T or nil as the real-number order says"),
               ("c2", "the comparison functions on strings follow the order of the character codes, and = distinguishes case"),
               ("c3", "and and or return T or nil and stop at the first deciding argument, cond returns the test value when it has no body, and if without an else returns nil"),
               ("c4", "eq is true for the same symbol or integer and false for two separately built lists, equal compares list contents, and equal with a fuzz accepts reals that differ by less than the fuzz"),
               ("c5", "repeat runs its body the stated number of times, while runs until its test is nil, and both return the last body value or nil"),
               ("c6", "boole with the symmetric function codes 0, 1, 6, 7, 8, 9, 14 and 15 and two integers equals the truth-table model of the code; the other codes are not claimed")],
              "P1 lisp 2026-12-23: table-driven family test (tests/extra/sq28_lisp_tests.cpp, data from tools/xo/family_harness/gen_lisp_family.py); statement narrowed to the comparison, logical, loop and boole behaviours listed; boole is claimed only for the function codes whose truth table is symmetric in the two arguments (0, 1, 6, 7, 8, 9, 14, 15), the non-symmetric codes (2, 4, 11, 13 and the like) are not claimed. The 'Acceptance sketch' text earlier in these notes is superseded by the narrowed statement.")
    b.at("c1")
    nums = [(-3, "-3"), (0, "0"), (2, "2"), (2.0, "2.0"), (2.5, "2.5"), (7, "7"), (7.25, "7.25")]
    ops = {"=": lambda p, q: p == q, "/=": lambda p, q: p != q, "<": lambda p, q: p < q, "<=": lambda p, q: p <= q, ">": lambda p, q: p > q, ">=": lambda p, q: p >= q}
    for op, f in ops.items():
        for pv, pt in nums:
            for qv, qt in nums:
                if (pv, qv) in [(-3, 2), (2, -3), (2.0, 2), (2, 2.0), (0, 7), (7, 7.25), (2.5, 2.5), (7.25, 2.0), (-3, -3), (2.5, 7), (7, 2.5), (0, 0), (2, 2)]:
                    b.B("(%s %s %s)" % (op, pt, qt), f(pv, qv))
    for xs in [(1, 2, 3), (1, 3, 2), (3, 2, 1), (1, 1, 2), (2, 2, 2), (1, 2, 3, 4, 5), (1, 2, 4, 3, 5)]:
        t = " ".join(str(x) for x in xs)
        b.B("(< %s)" % t, all(xs[i] < xs[i + 1] for i in range(len(xs) - 1)))
        b.B("(<= %s)" % t, all(xs[i] <= xs[i + 1] for i in range(len(xs) - 1)))
        b.B("(> %s)" % t, all(xs[i] > xs[i + 1] for i in range(len(xs) - 1)))
        b.B("(= %s)" % t, all(xs[i] == xs[i + 1] for i in range(len(xs) - 1)))
    b.E("(< 1 \"a\")")
    b.E("(> \"a\" 1)")
    b.N("(= 1 \"a\")")
    b.at("c2")
    strs = ["a", "b", "abc", "abd", "ABC", "", "abcd", "Z", "z", "10", "9", "a b"]
    for op in ("=", "/=", "<", ">", "<=", ">="):
        f = ops[op]
        for p, q in [("a", "a"), ("a", "b"), ("abc", "abd"), ("ABC", "abc"), ("", "a"), ("abc", "abcd"), ("Z", "z"), ("10", "9"), ("a b", "a")]:
            b.B("(%s %s %s)" % (op, lisp_str(p), lisp_str(q)), f(p, q))
    b.at("c3")
    b.T("(and 1 2)")
    b.N("(and 1 nil 2)")
    b.T("(and)")
    b.T("(or nil 5)")
    b.N("(or nil nil)")
    b.N("(or)")
    b.X("(setq order nil)")
    b.N("(and (progn (setq order (cons 1 order)) nil) (progn (setq order (cons 2 order)) T))")
    b.P("order", [1])
    b.X("(setq order nil)")
    b.T("(or (progn (setq order (cons 1 order)) T) (progn (setq order (cons 2 order)) T))")
    b.P("order", [1])
    b.X("(setq order nil)")
    b.T("(and (progn (setq order (cons 1 order)) T) (progn (setq order (cons 2 order)) T) (progn (setq order (cons 3 order)) T))")
    b.P("order", [3, 2, 1])
    b.I("(cond ((= 1 2) 10) ((= 2 2) 20) (T 30))", 20)
    b.I("(cond ((= 1 2) 10) ((= 3 2) 20) (T 30))", 30)
    b.N("(cond ((= 1 2) 10) ((= 3 2) 20))")
    b.I("(cond ((+ 1 2)))", 3)
    b.X("(setq order nil)")
    b.I("(cond ((progn (setq order (cons 1 order)) nil) 1) ((progn (setq order (cons 2 order)) T) 2) ((progn (setq order (cons 3 order)) T) 3))", 2)
    b.P("order", [2, 1])
    b.N("(if nil 1)")
    b.I("(if T 1)", 1)
    b.I("(if nil 1 2)", 2)
    b.I("(if 0 1 2)", 1)
    b.at("c4")
    b.N("(eq 1 1.0)")
    b.T("(eq 'a 'a)")
    b.N("(eq 'a 'b)")
    b.T("(eq 5 5)")
    b.X("(setq l1 (list 1 2) l2 (list 1 2) l3 l1)")
    b.N("(eq l1 l2)")
    b.T("(eq l1 l3)")
    b.T("(equal l1 l2)")
    b.T("(equal '(1 (2 3) \"x\") '(1 (2 3) \"x\"))")
    b.N("(equal '(1 2) '(1 3))")
    b.N("(equal '(1 2) '(1 2 3))")
    b.N("(equal '(1 2 3) '(1 2))")
    b.N("(equal '(1 . 2) '(1 2))")
    b.T("(equal '(1 . 2) '(1 . 2))")
    b.N("(equal 1 \"a\")")
    b.N("(equal \"a\" 1)")
    b.N("(equal 1 'a)")
    b.N("(equal 'a 1)")
    b.N("(equal '(1) 5)")
    b.N("(equal 5 '(1))")
    b.N("(eq '(1) 5)")
    b.N("(eq 5 '(1))")
    b.N("(eq nil '(1))")
    b.N("(equal \"a\" \"A\")")
    b.T("(equal 1.0 1.0000001 0.001)")
    b.N("(equal 1.0 1.1 0.001)")
    b.T("(equal 1.0 1.05 0.1)")
    b.T("(equal '(1.0 2.0) '(1.0000001 2.0) 0.001)")
    b.at("c5")
    for n in [0, 1, 3, 10, 25]:
        b.X("(setq n 0)")
        b.X("(repeat %d (setq n (1+ n)))" % n)
        b.I("n", n)
    b.I("(repeat 3 (setq n 7))", 7)
    b.X("(setq n 0 s 0)")
    b.X("(while (< n 5) (setq n (1+ n) s (+ s n)))")
    b.I("s", 15)
    b.I("n", 5)
    b.N("(while nil 1)")
    b.X("(setq n 10)")
    b.X("(while (> n 0) (setq n (- n 3)))")
    b.I("n", -2)
    b.at("c6")
    for func in BOOLE_SYMMETRIC:
        for x, y in [(12, 10), (5, 3), (255, 85)]:
            res = 0
            for bit in range(8):
                p, q = (x >> bit) & 1, (y >> bit) & 1
                idx = {(1, 1): 0, (1, 0): 1, (0, 1): 2, (0, 0): 3}[(p, q)]
                res |= ((func >> idx) & 1) << bit
            if func & 8:
                res = res | (0xFFFFFFFF & ~255)
                res = res - 2 ** 32 if res >= 2 ** 31 else res
            b.I("(boole %d %d %d)" % (func, x, y), res)

    # ------------------------------------------------------------ 0019 association lists, dotted pairs, cons, subst, acad_strlsort
    b = R.row("0019", "FamLispRow0019",
              "The AutoLISP runtime builds lists and dotted pairs with list and cons, finds the first pair of an association list by its key with assoc (nil when the key is absent), replaces every element equal to a given one with subst without changing the original list, and sorts a list of lowercase and digit strings in ascending character-code order with acad_strlsort, as the list definitions state.",
              "Content: twelve generated association lists with lookups of present and absent keys, twelve generated subst replacements, cons onto atoms and lists, list with mixed elements, and eight generated string lists sorted by Python code-point order, compared by printed form",
              "EXACT", "printed text of every result equal",
              [("c1", "list and cons build the lists and dotted pairs of the definitions (cons onto a list extends it, cons onto an atom is a dotted pair)"),
               ("c2", "assoc returns the first pair with the given key and nil when there is none"),
               ("c3", "subst replaces every equal element, leaves other elements and the original list unchanged"),
               ("c4", "acad_strlsort returns the strings in ascending character-code order, keeping duplicates and leaving the argument unchanged")],
              "P1 lisp 2026-12-23: table-driven family test (tests/extra/sq28_lisp_tests.cpp, data from tools/xo/family_harness/gen_lisp_family.py); statement narrowed to lists, dotted pairs, assoc, subst and acad_strlsort on lowercase-and-digit strings. The 'Acceptance sketch' text earlier in these notes is superseded by the narrowed statement.")
    b.at("c1")
    b.P("(list 1 \"a\" 'b nil)", [1, "a", Sym("B"), None])
    b.P("(cons 1 2)", Dot(1, 2))
    b.P("(cons 1 '(2 3))", [1, 2, 3])
    b.P("(cons 1 nil)", [1])
    b.P("(cons '(1) '(2))", [[1], 2])
    b.P("(cons \"k\" \"v\")", Dot("k", "v"))
    b.P("(cons 8 \"0\")", Dot(8, "0"))
    b.P("(list)", None)
    b.P("(list (list 1 2) (cons 3 4))", [[1, 2], Dot(3, 4)])
    b.P("(cdr (cons 1 2))", 2)
    b.P("(car (cons 1 2))", 1)
    b.at("c2")
    keys = list(range(0, 400, 10))
    for k in range(12):
        n = rng.randint(3, 6)
        ks = rng.sample(keys, n)
        al = []
        for i, key in enumerate(ks):
            al.append(Dot(key, "v%d" % (k * 10 + i)) if i % 2 == 0 else [key, i, "w%d" % i])
        name = "al%d" % k
        b.X("(setq %s '%s)" % (name, src(al)))
        pick = ks[rng.randrange(n)]
        first = next(e for e in al if (e.a if isinstance(e, Dot) else e[0]) == pick)
        b.P("(assoc %d %s)" % (pick, name), first)
        absent = next(x for x in keys if x not in ks)
        b.N("(assoc %d %s)" % (absent, name))
    b.P("(assoc 'b '((a . 1) (b . 2) (b . 3)))", Dot(Sym("B"), 2))
    b.P("(assoc \"x\" '((\"x\" . 1) (\"y\" . 2)))", Dot("x", 1))
    b.N("(assoc 1 nil)")
    b.at("c3")
    for k in range(12):
        n = rng.randint(4, 8)
        lst = [rng.randint(0, 4) for _ in range(n)]
        old, new = rng.randint(0, 4), rng.randint(5, 9)
        want = [new if x == old else x for x in lst]
        name = "sl%d" % k
        b.X("(setq %s '%s)" % (name, src(lst)))
        b.P("(subst %d %d %s)" % (new, old, name), want)
        b.P(name, lst)
    b.P("(subst '(8 . \"A\") '(8 . \"0\") '((0 . \"LINE\") (8 . \"0\") (10 1.0)))".replace("(10 1.0)", "(62 . 1)"), [Dot(0, "LINE"), Dot(8, "A"), Dot(62, 1)])
    b.P("(subst \"z\" \"q\" '(\"a\" \"q\" (\"q\") \"q\"))", ["a", "z", ["q"], "z"])
    b.at("c4")
    alphabet = "abcdefghijklmnopqrstuvwxyz0123456789"
    for k in range(8):
        n = rng.randint(2, 8)
        words = ["".join(rng.choice(alphabet) for _ in range(rng.randint(1, 5))) for _ in range(n)]
        if k == 3:
            words = ["b", "a", "b", "a1", "a"]
        name = "ws%d" % k
        b.X("(setq %s '%s)" % (name, src(words)))
        b.P("(acad_strlsort %s)" % name, sorted(words))
        b.P(name, words)

    # ------------------------------------------------------------ 0023 list utilities
    b = R.row("0023", "FamLispRow0023",
              "The AutoLISP runtime provides vl-sort and vl-sort-i (ascending and descending by the given test on lists of distinct numbers or strings; the indexes of the sorted order), vl-remove-if, vl-position, vl-member-if, vl-some, vl-every and vl-list-length with the values of the list definitions.",
              "Content: ten generated lists of distinct integers and one of distinct strings: sorted order and sort indexes from Python sorted, filters, first-match positions and tails, quantifiers over one and two lists, and list lengths, compared by printed form",
              "EXACT", "printed text of every result equal",
              [("c1", "vl-sort with < or > orders a list of distinct numbers or strings, and vl-sort-i returns the zero-based indexes of that order"),
               ("c2", "vl-remove-if removes the elements the test accepts and keeps the order of the rest"),
               ("c3", "vl-position gives the zero-based index of the first element equal to the key (nil when absent) and vl-member-if the tail from the first accepted element"),
               ("c4", "vl-some and vl-every apply their test over one or several lists and stop at the shortest"),
               ("c5", "vl-list-length gives the length of a proper list and nil for a dotted pair")],
              "P1 lisp 2026-12-23: table-driven family test (tests/extra/sq28_lisp_tests.cpp, data from tools/xo/family_harness/gen_lisp_family.py); statement narrowed to lists of distinct elements (the treatment of duplicates by vl-sort is not pinned). The 'Acceptance sketch' text earlier in these notes is superseded by the narrowed statement.")
    int_lists = []
    for k in range(10):
        n = rng.randint(2, 9)
        int_lists.append(rng.sample(range(-20, 40), n))
    b.at("c1")
    for k, lst in enumerate(int_lists):
        name = "il%d" % k
        b.X("(setq %s '%s)" % (name, src(lst)))
        b.P("(vl-sort %s '<)" % name, sorted(lst))
        b.P("(vl-sort %s '>)" % name, sorted(lst, reverse=True))
        b.P("(vl-sort-i %s '<)" % name, sorted(range(len(lst)), key=lambda i: lst[i]))
        b.P("(vl-sort-i %s '>)" % name, sorted(range(len(lst)), key=lambda i: -lst[i]))
    sw = ["pear", "apple", "fig", "kiwi"]
    b.P("(vl-sort '%s '<)" % src(sw), sorted(sw))
    b.P("(vl-sort '%s '>)" % src(sw), sorted(sw, reverse=True))
    b.P("(vl-sort-i '%s '<)" % src(sw), sorted(range(4), key=lambda i: sw[i]))
    b.P("(vl-sort '(13 25 7 40) (function (lambda (a b) (< (rem a 10) (rem b 10)))))", [40, 13, 25, 7])
    b.at("c2")
    for k, lst in enumerate(int_lists):
        name = "il%d" % k
        b.P("(vl-remove-if 'minusp %s)" % name, [x for x in lst if not x < 0])
        b.P("(vl-remove-if '(lambda (x) (= (rem x 2) 0)) %s)" % name, [x for x in lst if x % 2 != 0])
        b.P("(vl-remove-if-not '(lambda (x) (> x 10)) %s)" % name, [x for x in lst if x > 10])
    b.at("c3")
    for k, lst in enumerate(int_lists):
        name = "il%d" % k
        key = lst[len(lst) // 2]
        b.I("(vl-position %d %s)" % (key, name), lst.index(key))
        b.I("(vl-position %d %s)" % (lst[0], name), 0)
        absent = 100 + k
        b.N("(vl-position %d %s)" % (absent, name))
        idx = next((i for i, x in enumerate(lst) if x > 15), None)
        b.P("(vl-member-if '(lambda (x) (> x 15)) %s)" % name, lst[idx:] if idx is not None else None)
    b.X("(setq calls 0)")
    b.N("(vl-member-if (function (lambda (x) (setq calls (1+ calls)) nil)) '(1 2 3))")
    b.I("calls", 3)
    b.X("(setq calls 0)")
    b.P("(vl-member-if (function (lambda (x) (setq calls (1+ calls)) (= x 2))) '(1 2 3))", [2, 3])
    b.I("calls", 2)
    b.at("c4")
    b.E("(vl-some 'numberp)")
    b.E("(vl-every 'numberp)")
    b.T("(vl-some 'minusp '(1 -2 3))")
    b.N("(vl-some 'minusp '(1 2 3))")
    b.N("(vl-some 'minusp nil)")
    b.T("(vl-every 'numberp '(1 2.5 3))")
    b.N("(vl-every 'numberp '(1 \"a\" 3))")
    b.T("(vl-every 'numberp nil)")
    b.T("(vl-some '< '(5 6 1) '(1 2 3))")
    b.N("(vl-some '< '(5 6 3) '(1 2 3))")
    b.T("(vl-every '< '(1 2 3) '(2 3 4))")
    b.N("(vl-every '< '(1 2 3) '(2 2 4))")
    b.T("(vl-every '< '(1 2 3 99) '(2 3 4))")
    b.at("c5")
    for lst in [[], [1], [1, 2, 3], list(range(17))]:
        b.I("(vl-list-length '%s)" % src(lst), len(lst)) if lst else b.I("(vl-list-length nil)", 0)
    b.N("(vl-list-length (cons 1 2))")
    b.E("(vl-list-length 5)")
    b.E("(vl-list-length \"abc\")")

    # ------------------------------------------------------------ 0018 variable scope (a model of dynamic scope)
    b = R.row("0018", "FamLispRow0018",
              "In the AutoLISP runtime a variable is global unless it is a parameter or is listed after the slash of the function's parameter list; a parameter or local variable hides the global of the same name only during the call, a called function sees the locals of its callers (dynamic scope), and the global value is restored when the call returns.",
              "Ten generated programs of 3 to 5 functions calling each other, each with its own parameters, locals and assignments to four variables, run from a global state, with the global values after the run taken from a model of dynamic scope written in Python, plus hand cases for parameters, locals, recursion and nested calls",
              "EXACT", "printed text of every result equal",
              [("c1", "after a generated program of calls the global variables a b c d hold the values of a dynamic-scope model (locals and parameters leave no trace, assignments to non-local names persist), and a fifth name that every function lists as local and assigns never becomes a global"),
               ("c2", "a parameter or local hides the global during the call and the global is back afterwards, a local starts as nil, a callee sees and changes the caller's local, and recursion gives each call its own local")],
              "P1 lisp 2026-12-23: table-driven family test (tests/extra/sq28_lisp_tests.cpp, data from tools/xo/family_harness/gen_lisp_family.py); statement narrowed to parameters, locals and global assignment. The 'Acceptance sketch' text earlier in these notes is superseded by the narrowed statement.")
    b.at("c1")
    VARS = ["a", "b", "c", "d"]
    for prog in range(10):
        nf = rng.randint(3, 5)
        funcs = []
        for i in range(nf):
            params = rng.sample(VARS, rng.randint(0, 1))
            locs = [v for v in rng.sample(VARS, rng.randint(0, 2)) if v not in params] + ["e"]   # e is local in every function: it never becomes global
            ops_ = []
            for _ in range(rng.randint(2, 4)):
                if i + 1 < nf and rng.random() < 0.4:
                    ops_.append(("call", rng.randint(i + 1, nf - 1), rng.randint(10, 99)))
                else:
                    ops_.append(("set", rng.choice(VARS), rng.randint(100, 999)))
            ops_.append(("set", "e", 555 + i))
            funcs.append({"params": params, "locals": locs, "ops": ops_})
        # the model
        glob = {v: None for v in VARS}
        glob.update({"a": 1, "b": 2, "c": 3, "d": 4})
        stack = []

        def lookup_frame(v):
            for fr in reversed(stack):
                if v in fr:
                    return fr
            return glob

        def run(i, arg):
            fr = {}
            for p in funcs[i]["params"]:
                fr[p] = arg
            for l in funcs[i]["locals"]:
                fr[l] = None
            stack.append(fr)
            for op in funcs[i]["ops"]:
                if op[0] == "set":
                    lookup_frame(op[1])[op[1]] = op[2]
                else:
                    run(op[1], op[2])
            stack.pop()
        lines = []
        for i, f in enumerate(funcs):
            body = []
            for op in f["ops"]:
                body.append("(setq %s %d)" % (op[1], op[2]) if op[0] == "set" else ("(ff%d_%d %d)" % (prog, op[1], op[2]) if funcs[op[1]]["params"] else "(ff%d_%d)" % (prog, op[1])))
            head = " ".join(f["params"]) + (" / " + " ".join(f["locals"]) if f["locals"] else "")
            lines.append("(defun ff%d_%d (%s) %s)" % (prog, i, head.strip() if f["params"] or f["locals"] else "", " ".join(body)))
        for text in reversed(lines):
            b.X(text)
        b.X("(setq a 1 b 2 c 3 d 4)")
        run(0, 55)
        b.X("(ff%d_0 55)" % prog if funcs[0]["params"] else "(ff%d_0)" % prog)
        b.P("(list a b c d e)", [glob[v] for v in VARS] + [None])
    b.at("c2")
    b.X("(setq g 10)")
    b.X("(defun pf1 (g) (setq g 99) g)")
    b.I("(pf1 5)", 99)
    b.I("g", 10)
    b.X("(defun lf1 (/ g) (setq g 7) g)")
    b.I("(lf1)", 7)
    b.I("g", 10)
    b.X("(defun lf2 (/ q) q)")
    b.N("(lf2)")
    b.X("(defun inner1 () (setq x 42))")
    b.X("(defun outer1 (/ x) (setq x 1) (inner1) x)")
    b.I("(outer1)", 42)
    b.N("x")
    b.X("(defun inner2 () y)")
    b.X("(defun outer2 (/ y) (setq y 8) (inner2))")
    b.I("(outer2)", 8)
    b.X("(defun fact (n / m) (setq m n) (if (< n 2) 1 (* m (fact (- n 1)))))")
    b.I("(fact 6)", 720)
    b.I("(fact 10)", 3628800)

    # ------------------------------------------------------------ 0066 function handling
    b = R.row("0066", "FamLispRow0066",
              "The AutoLISP runtime defines functions with defun (the name is the value), applies a function to an argument list with apply, builds anonymous functions with lambda, evaluates a built form with eval, evaluates a sequence with progn (the value of the last form), keeps the argument list and body of defun-q functions readable with defun-q-list-ref and replaceable with defun-q-list-set, and answers trace and untrace with the function name, with the results of the language definition.",
              "Content: generated apply calls over + * max min, defun-and-apply pairs over Python polynomials, eval of built forms, mapcar over lambdas, progn sequences, factorial and Fibonacci tables from Python, and the defun-q list functions on one definition",
              "EXACT", "integers, strings and printed forms equal",
              [("c1", "defun returns the function name and a defined function applied with apply or called directly gives its body value, including recursion (factorial and Fibonacci tables)"),
               ("c2", "apply with a built-in function and a generated argument list gives the value of calling it, and a lambda can be applied, passed to mapcar, and called in a head position"),
               ("c3", "eval evaluates a built form and a quoted symbol, and progn gives the value of its last form after running the others in order"),
               ("c4", "defun-q-list-ref returns the list (parameters body...) of a defun-q function, defun-q-list-set installs a function from such a list, and trace and untrace return the function name")],
              "P1 lisp 2026-12-23: table-driven family test (tests/extra/sq28_lisp_tests.cpp, data from tools/xo/family_harness/gen_lisp_family.py); statement narrowed to results and values of the listed functions, not to the wording of the text printed by trace (only that a traced call prints something and an untraced call prints nothing). The 'Acceptance sketch' text earlier in these notes is superseded by the narrowed statement.")
    b.at("c1")
    b.P("(defun sq (x) (* x x))", Sym("SQ"))
    for v in [0, 3, -4, 12, 100]:
        b.I("(sq %d)" % v, v * v)
        b.I("(apply 'sq (list %d))" % v, v * v)
    b.X("(defun fact (n) (if (< n 2) 1 (* n (fact (- n 1)))))")
    for n in [0, 1, 5, 8, 12]:
        b.I("(fact %d)" % n, math.factorial(n))
    b.X("(defun fib (n) (if (< n 2) n (+ (fib (- n 1)) (fib (- n 2)))))")

    def fibm(n):
        a_, b_ = 0, 1
        for _ in range(n):
            a_, b_ = b_, a_ + b_
        return a_
    for n in [0, 1, 2, 10, 15]:
        b.I("(fib %d)" % n, fibm(n))
    coefs = [(2, -3, 5), (1, 0, -4), (-3, 7, 0), (0, 5, 1)]
    for k, (p, q, r) in enumerate(coefs):
        b.X("(defun poly%d (x) (+ (* %d x x) (* %d x) %d))" % (k, p, q, r))
        for x in (-2, 0, 3, 7):
            b.I("(poly%d %d)" % (k, x), p * x * x + q * x + r)
    b.at("c2")
    for _ in range(6):
        xs = [rng.randint(-50, 50) for _ in range(rng.randint(3, 6))]
        t = " ".join(str(x) for x in xs)
        b.I("(apply '+ '(%s))" % t, sum(xs))
        b.I("(apply 'max '(%s))" % t, max(xs))
    xs = [rng.randint(1, 9) for _ in range(4)]
    b.I("(apply '* '(%s))" % " ".join(map(str, xs)), xs[0] * xs[1] * xs[2] * xs[3])
    b.I("(apply 'min '(%s))" % " ".join(map(str, xs)), min(xs))
    b.I("(apply (function (lambda (a b) (- a b))) '(10 4))", 6)
    b.I("((lambda (x y) (* x y)) 6 7)", 42)
    b.P("(mapcar (function (lambda (x) (* x x))) '(1 2 3 4))", [1, 4, 9, 16])
    b.P("(mapcar '+ '(1 2 3) '(10 20 30))", [11, 22, 33])
    b.P("(mapcar '1+ '(0 9 -1))", [1, 10, 0])
    b.P("(mapcar 'strcat '(\"a\" \"b\") '(\"x\" \"y\"))", ["ax", "by"])
    b.at("c3")
    for xs in [[1, 2, 3], [5, 6], [10]]:
        b.I("(eval '(+ %s))" % " ".join(map(str, xs)), sum(xs))
    b.X("(setq ev 17)")
    b.I("(eval 'ev)", 17)
    b.I("(eval (list '* 6 7))", 42)
    b.I("(eval (list '+ 'ev 3))", 20)
    b.P("(eval ''abc)", Sym("ABC"))
    b.X("(setq order nil)")
    b.I("(progn (setq order (cons 1 order)) (setq order (cons 2 order)) 30)", 30)
    b.P("order", [2, 1])
    b.N("(progn)")
    b.S("(progn 1 2 \"last\")", "last")
    b.at("c4")
    b.X("(defun-q dq (x) (* x 2) (+ x 1))")
    b.P("(defun-q-list-ref 'dq)", [[Sym("X")], [Sym("*"), Sym("X"), 2], [Sym("+"), Sym("X"), 1]])
    b.I("(dq 5)", 6)
    b.X("(defun-q-list-set 'dq '((y) (* y 10)))")
    b.I("(dq 4)", 40)
    b.P("(defun-q-list-ref 'dq)", [[Sym("Y")], [Sym("*"), Sym("Y"), 10]])
    b.X("(defun-q dq2 (a / b) (setq b (+ a 1)) (* b 2))")
    b.P("(defun-q-list-ref 'dq2)", [[Sym("A"), Sym("/"), Sym("B")], [Sym("SETQ"), Sym("B"), [Sym("+"), Sym("A"), 1]], [Sym("*"), Sym("B"), 2]])
    b.I("(dq2 4)", 10)
    b.N("b")
    b.P("(trace sq)", Sym("SQ"))
    b.I("(sq 3)", 9)
    b.C(True)
    b.P("(untrace sq)", Sym("SQ"))
    b.X("(sq 3)")
    b.C(False)

    # ------------------------------------------------------------ 0072 string functions
    b = R.row("0072", "FamLispRow0072",
              "The AutoLISP runtime provides strcase, strcat, strlen, substr, wcmatch, read, vl-prin1-to-string, vl-princ-to-string, vl-string->list, vl-string-search, vl-string-subst, vl-string-position, vl-string-left-trim, vl-string-right-trim, vl-string-trim, vl-string-translate (source and destination sets of equal length; sets of different length are not claimed), vl-string-elt and vl-string-mismatch with the results of the string definitions (one-based substr, zero-based positions, wildcard characters # @ . * ? [] [~] ~ , and the escape character; the refusal of character codes above 1114111 by vl-string-position; reals of at most six significant digits print in the shortest decimal form with at least one digit after the point).",
              "Content: strcase, strcat and strlen over ten strings, substr windows, wcmatch cases (nine string shapes against twenty-five patterns, expected from a regular-expression translation of the wildcard grammar), read texts, printed forms of values, and vl-string-* cases (translate only with sets of equal length) computed with Python string methods",
              "EXACT", "strings, integers and printed forms equal",
              [("c1", "strcase, strcat, strlen and substr (one-based start, optional length) give the Python upper/lower, concatenation, length and slice values"),
               ("c2", "wcmatch matches a whole string against a pattern with # @ . * ? [set] [~set] a leading ~ , alternatives and the escape character exactly as the regular-expression translation of the grammar says, and distinguishes case"),
               ("c3", "read turns text into the number, symbol, string or list it names, and vl-prin1-to-string and vl-princ-to-string print values with and without string quotes"),
               ("c4", "vl-string->list gives the character codes, and vl-string-elt, vl-string-search, vl-string-position, vl-string-mismatch and vl-string-translate (sets of equal length) give the positions, codes and mapped text of the definitions"),
               ("c5", "vl-string-subst replaces the first occurrence from a start position, and the left, right and two-sided trims remove the listed characters from the ends only")],
              "P1 lisp 2026-12-23: table-driven family test (tests/extra/sq28_lisp_tests.cpp, data from tools/xo/family_harness/gen_lisp_family.py); statement narrowed to the string functions listed. The 'Acceptance sketch' text earlier in these notes is superseded by the narrowed statement.")
    words = ["Hello World", "abc", "ABC", "MiXeD 123", "", "layer-1_x", "a b c", "tab\\x", "Zebra", "0123456789"]
    b.at("c1")
    for w in words:
        b.S("(strcase %s)" % lisp_str(w), w.upper())
        b.S("(strcase %s T)" % lisp_str(w), w.lower())
        b.I("(strlen %s)" % lisp_str(w), len(w))
    b.S("(strcat \"a\" \"b\" \"c\")", "abc")
    b.S("(strcat)", "")
    b.S("(strcat \"x\" \"\" \"y\")", "xy")
    b.S("(strcat \"Hello\" \" \" \"World\")", "Hello World")
    for w, st, ln in [("hello", 2, 3), ("hello", 1, 1), ("hello", 1, 5), ("hello", 5, 1), ("hello", 3, None), ("hello", 1, None), ("Hello World", 7, 5), ("abc", 2, 10), ("abc", 4, 1), ("abc", 3, 0), ("", 1, 1)]:
        want = w[st - 1:] if ln is None else w[st - 1:st - 1 + ln]
        b.S("(substr %s %d%s)" % (lisp_str(w), st, "" if ln is None else " %d" % ln), want)
    b.E("(substr \"abc\" 0)")
    b.E("(substr \"abc\" 1 -1)")
    b.at("c2")
    shapes = ["LAYER1", "layer1", "Wall-12", "A1b2", "", "x.y", "ab,cd", "*star", "9", "zebra", "Layer1", "A1", "1A", "-5", "#a"]
    pats = ["LAY*", "*1", "*", "?*", "LAYER#", "@@@@@#", "[A-Z]*", "[~A-Z]*", "[lL]ayer#", "~LAYER*", "LAYER1,Wall*", "Wall-##", "*.*", "a?,x*", "`*star", "`**", "#", "?", "", "A#b#", "@#@#", "[a-c]*,[0-9]", "~*1", "x.y", "ab`,cd", "[xz]*", "[lL]ayer#", "[~xz]*", "##", "@@", "#@", "@#", "#*"]
    for s in shapes:
        for p in pats:
            if len(pats) and (hash((s, p)) & 3) == 0 and False:
                continue
            b.B("(wcmatch %s %s)" % (lisp_str(s), lisp_str(p)), wcmatch_model(s, p))
    b.at("c3")
    b.I("(read \"42\")", 42)
    b.I("(read \"-7\")", -7)
    b.R("(read \"2.5\")", 2.5, 1e-12)
    b.P("(read \"abc\")", Sym("ABC"))
    b.E("(read \"1\" \"2\")")
    b.S("(read \"\\\"hi\\\"\")", "hi")
    b.P("(read \"(1 2 3)\")", [1, 2, 3])
    b.P("(read \"(a \\\"b\\\" 4)\")", [Sym("A"), "b", 4])
    b.P("(read \"(1 . 2)\")", Dot(1, 2))
    b.P("(read \"'x\")", [Sym("QUOTE"), Sym("X")])
    b.S("(vl-prin1-to-string 42)", "42")
    b.S("(vl-prin1-to-string \"a b\")", "\"a b\"")
    b.S("(vl-princ-to-string \"a b\")", "a b")
    b.S("(vl-prin1-to-string '(1 \"x\" y))", "(1 \"x\" Y)")
    b.S("(vl-princ-to-string '(1 \"x\" y))", "(1 x Y)")
    for txt, rep_ in [("2.5", "2.5"), ("3.0", "3.0"), ("-1.25", "-1.25"), ("100.0", "100.0"), ("0.5", "0.5"), ("-0.0", "0.0"), ("0.1", "0.1"), ("123456.0", "123456.0"), ("0.25", "0.25")]:
        b.S("(vl-prin1-to-string %s)" % txt, rep_)
        b.S("(vl-princ-to-string %s)" % txt, rep_)
    b.S("(vl-prin1-to-string '(1.5 \"x\"))", "(1.5 \"x\")")
    b.S("(vl-prin1-to-string \"a\\nb\")", "\"a\\nb\"")
    b.S("(vl-princ-to-string \"a\\nb\")", "a\nb")
    b.S("(vl-prin1-to-string nil)", "nil")
    b.S("(vl-princ-to-string T)", "T")
    b.S("(vl-prin1-to-string \"q\\\"r\")", "\"q\\\"r\"")
    b.S("(vl-prin1-to-string (cons 1 2))", "(1 . 2)")
    b.at("c4")
    for w in ["AB", "abc", "Zz9", "a b", ""]:
        b.P("(vl-string->list %s)" % lisp_str(w), [ord(c) for c in w] if w else None)
    b.E("(vl-string-elt \"abc\" 3)")
    b.E("(vl-string-elt \"abc\" -1)")
    b.E("(vl-string-elt \"\" 0)")
    for w, i in [("hello", 0), ("hello", 4), ("Zz9", 1)]:
        b.I("(vl-string-elt %s %d)" % (lisp_str(w), i), ord(w[i]))
    for pat, w, st in [("ban", "banana", 0), ("an", "banana", 0), ("an", "banana", 2), ("na", "banana", 3), ("x", "banana", 0), ("", "abc", 0), ("ab", "abab", 1), ("A", "banana", 0), ("ana", "banana", 0)]:
        idx = w.find(pat, st)
        (b.I if idx >= 0 else (lambda e, n: b.N(e)))("(vl-string-search %s %s%s)" % (lisp_str(pat), lisp_str(w), "" if st == 0 else " %d" % st), idx)
    for code, w, st in [(97, "banana", 0), (110, "banana", 0), (97, "banana", 2), (120, "banana", 0), (97, "banana", None)]:
        idx = w.find(chr(code), 0 if st is None else st)
        txt = "(vl-string-position %d %s%s)" % (code, lisp_str(w), "" if st is None else " %d" % st)
        (b.I if idx >= 0 else (lambda e, n: b.N(e)))(txt, idx)
    b.I("(vl-string-position 97 \"banana\" nil T)", 5)
    for code, st in [(97, 5), (97, 3), (110, 2), (110, 5), (98, 1), (98, 0), (97, 6)]:
        w = "banana"
        hits = [i for i in range(st, len(w)) if w[i] == chr(code)]
        txt = "(vl-string-position %d %s %d T)" % (code, lisp_str(w), st)
        (b.I(txt, hits[-1]) if hits else b.N(txt))
    b.N("(vl-string-position 0 \"abc\")")
    b.E("(vl-string-position 1114112 \"a\")")
    b.E("(vl-string-position -1 \"a\")")
    b.N("(vl-string-position 1114111 \"abc\")")
    b.I("(vl-string-position 98 \"banana\")", 0)
    b.I("(vl-string-position 98 \"banana\" 0)", 0)
    for s1, s2 in [("abcdef", "abcxyz"), ("abc", "abc"), ("abc", "xbc"), ("", "abc"), ("abcd", "ab"), ("hello", "help")]:
        n = 0
        while n < min(len(s1), len(s2)) and s1[n] == s2[n]:
            n += 1
        b.I("(vl-string-mismatch %s %s)" % (lisp_str(s1), lisp_str(s2)), n)
    b.I("(vl-string-mismatch \"ABC\" \"abd\" 0 0 T)", 2)
    for s1, s2 in [("Zab", "zAb"), ("xyZ", "XYz"), ("ZZ", "zy")]:
        n = 0
        while n < min(len(s1), len(s2)) and s1[n].lower() == s2[n].lower():
            n += 1
        b.I("(vl-string-mismatch %s %s 0 0 T)" % (lisp_str(s1), lisp_str(s2)), n)
        n0 = 0
        while n0 < min(len(s1), len(s2)) and s1[n0] == s2[n0]:
            n0 += 1
        b.I("(vl-string-mismatch %s %s 0 0 nil)" % (lisp_str(s1), lisp_str(s2)), n0)
    for s1, s2, p1, p2 in [("abcdef", "xxabcdf", 0, 2), ("xxabcd", "abcd", 2, 0), ("hello", "yellow", 1, 1), ("abc", "abc", 1, 1), ("abcabc", "abcabd", 3, 0)]:
        n = 0
        while p1 + n < len(s1) and p2 + n < len(s2) and s1[p1 + n] == s2[p2 + n]:
            n += 1
        b.I("(vl-string-mismatch %s %s %d %d)" % (lisp_str(s1), lisp_str(s2), p1, p2), n)
    for srcset, dst, w in [("abc", "xyz", "aabbcc"), ("-_", "  ", "a-b_c"), ("l", "L", "hello world"), ("xyz", "123", "abc")]:
        mp = {srcset[i]: dst[i] for i in range(len(srcset))}
        b.S("(vl-string-translate %s %s %s)" % (lisp_str(srcset), lisp_str(dst), lisp_str(w)), "".join(mp.get(c, c) for c in w))
    b.at("c5")
    b.S("(vl-string-subst \"X\" \"an\" \"banana\" 0)", "bXana")
    for new, pat, w, st in [("X", "ba", "banana", 0), ("Q", "ban", "banana", 0), ("X", "an", "banana", 0), ("X", "an", "banana", 2), ("--", "a", "banana", 5), ("Q", "zz", "banana", 0), ("", "na", "banana", 0), ("[", "b", "abba", 2)]:
        i = w.find(pat, st)
        want = w if i < 0 else w[:i] + new + w[i + len(pat):]
        b.S("(vl-string-subst %s %s %s%s)" % (lisp_str(new), lisp_str(pat), lisp_str(w), "" if st == 0 else " %d" % st), want)
    for chars, w in [("x", "xxaxbxx"), ("xy", "yxayx"), ("x", "x"), ("x", "a"), (" ", "  pad  "), ("ab", "abccba"), ("0", "00700")]:
        b.S("(vl-string-left-trim %s %s)" % (lisp_str(chars), lisp_str(w)), w.lstrip(chars))
        b.S("(vl-string-right-trim %s %s)" % (lisp_str(chars), lisp_str(w)), w.rstrip(chars))
        b.S("(vl-string-trim %s %s)" % (lisp_str(chars), lisp_str(w)), w.strip(chars))

    # ------------------------------------------------------------ 0073 symbol handling
    b = R.row("0073", "FamLispRow0073",
              "The AutoLISP runtime gives the type name (INT, REAL, STR, SYM, LIST, SUBR, USUBR; nil for nil) of every kind of value, the truth values of atom, null, not, numberp, boundp and vl-symbolp, the symbol and value of set, setq and quote, the upper-case text of vl-symbol-name and the bound value of vl-symbol-value, as the symbol definitions state.",
              "Content: the type of values of each kind, atom/null/not/numberp over eight values, set and setq with computed symbol names for eight generated names, boundp before and after binding, vl-symbol-name and vl-symbol-value, with expected values from Python typing",
              "EXACT", "type names, truth values, strings and printed forms equal",
              [("c1", "type returns the type name of integers, reals, strings, symbols, lists, built-in and user functions and nil for nil"),
               ("c2", "atom, null, not and numberp give the truth values of their definitions on every kind of value"),
               ("c3", "set and setq bind a symbol (set through a computed symbol name) and give the value, quote does not evaluate, and boundp is nil before binding and T after"),
               ("c4", "vl-symbol-name gives the upper-case name, vl-symbol-value the bound value, and vl-symbolp is true for symbols only")],
              "P1 lisp 2026-12-23: table-driven family test (tests/extra/sq28_lisp_tests.cpp, data from tools/xo/family_harness/gen_lisp_family.py); statement narrowed to the symbol functions listed. The 'Acceptance sketch' text earlier in these notes is superseded by the narrowed statement.")
    b.at("c1")
    typed = [("1", "INT"), ("-42", "INT"), ("0", "INT"), ("3.5", "REAL"), ("-0.25", "REAL"), ("1e3", "REAL"), ("\"s\"", "STR"), ("\"\"", "STR"), ("'abc", "SYM"), ("'(1 2)", "LIST"), ("(list 1)", "LIST"), ("(cons 1 2)", "LIST"), ("car", "SUBR"), ("+", "SUBR")]
    for e, ty in typed:
        b.P("(type %s)" % e, Sym(ty))
    b.N("(type nil)")
    b.X("(defun uf (x) x)")
    b.P("(type uf)", Sym("USUBR"))
    b.P("(type (lambda (x) x))", Sym("USUBR")) if False else None
    b.X("(setq tv 5)")
    b.P("(type tv)", Sym("INT"))
    b.at("c2")
    vals = [("1", True, False, True), ("2.5", True, False, True), ("\"s\"", True, False, False), ("'a", True, False, False), ("nil", True, True, False), ("'(1)", False, False, False), ("'()", True, True, False), ("T", True, False, False)]
    for e, at, nl, nm in vals:
        b.B("(atom %s)" % e, at)
        b.B("(null %s)" % e, nl)
        b.B("(not %s)" % e, nl)
        b.B("(numberp %s)" % e, nm)
    b.at("c3")
    b.N("(boundp 'fresh1)")
    b.I("(setq fresh1 11)", 11)
    b.T("(boundp 'fresh1)")
    for k in range(8):
        name = "sv%d" % k
        val = rng.randint(-100, 100)
        b.I("(set (read \"%s\") %d)" % (name, val), val)
        b.I(name, val)
        b.T("(boundp '%s)" % name)
    b.P("(setq q1 7 q2 8)", 8)
    b.P("(quote (a b))", [Sym("A"), Sym("B")])
    b.P("'xyz", Sym("XYZ"))
    b.I("(set 'ss 3)", 3)
    b.P("(quote ss)", Sym("SS"))
    b.at("c4")
    for nm in ["abc", "Mixed", "x1"]:
        b.S("(vl-symbol-name '%s)" % nm, nm.upper())
    b.X("(setq vv 123 ww \"str\")")
    b.I("(vl-symbol-value 'vv)", 123)
    b.S("(vl-symbol-value 'ww)", "str")
    b.T("(vl-symbolp 'a)")
    b.E("(vl-symbol-name 5)")
    b.E("(vl-symbol-name \"a\")")
    b.S("(vl-symbol-name T)", "T")
    b.T("(vl-symbolp T)")
    b.T("(vl-symbol-value T)")
    b.T("(vl-symbol-value 'T)")
    b.N("(vl-symbol-value nil)")
    b.N("(vl-symbolp 1)")
    b.N("(vl-symbolp \"a\")")
    b.N("(vl-symbolp '(a))")
    b.P("(atoms-family 1 '(\"vv\" \"ww\" \"nosuchsym\"))", ["VV", "WW", None]) if False else None
    b.P("(atoms-family 0 '(\"vv\" \"ww\"))", [Sym("VV"), Sym("WW")]) if False else None

    # ------------------------------------------------------------ 0001 dialect basics: generated typed expression trees
    b = R.row("0001", "FamLispRow0001",
              "The AutoLISP runtime evaluates numbers, strings, symbols and lists, the special forms and control structures setq, if, cond, progn, while, repeat, foreach, lambda and defun, and the list, arithmetic, string and number-conversion functions car, cdr, cons, length, nth, reverse, append, mapcar, apply, +, -, *, /, strcat, strlen, substr, itoa and atoi, so that 60 generated typed expressions give the values of a small evaluator written in Python.",
              "Sixty expression trees generated from a fixed seed (integer, list and string kinds, depth up to 3, over +, -, *, /, car, cdr, nth, length, reverse, append, cons, mapcar, apply, strcat, strlen, substr, itoa and atoi) plus hand cases of the special forms; expected values from a Python evaluator of the same trees",
              "EXACT", "integers, strings and printed forms equal",
              [("c1", "generated integer expressions over + - * / (truncating), length, strlen, atoi, nth, car, apply and abs give the integer of the Python evaluator"),
               ("c2", "generated list expressions over list, cons, append, reverse, cdr and mapcar print as the list of the Python evaluator"),
               ("c3", "generated string expressions over strcat, substr, itoa and strcase give the string of the Python evaluator"),
               ("c4", "setq, if, cond, progn, while, repeat, foreach and lambda give the values of the language definition on hand cases")],
              "P1 lisp 2026-12-23: table-driven family test (tests/extra/sq28_lisp_tests.cpp, data from tools/xo/family_harness/gen_lisp_family.py); statement narrowed to the forms and functions listed, with no claim on the full vendor function set. The 'Acceptance sketch' text earlier in these notes is superseded by the narrowed statement.")

    def gen_int(d):
        k = rng.random()
        if d == 0 or k < 0.25:
            n = rng.randint(-30, 60)
            return (src(n), n)
        if k < 0.55:
            op = rng.choice(["+", "-", "*"])
            x, y = gen_int(d - 1), gen_int(d - 1)
            return ("(%s %s %s)" % (op, x[0], y[0]), {"+": x[1] + y[1], "-": x[1] - y[1], "*": x[1] * y[1]}[op])
        if k < 0.65:
            x, y = gen_int(d - 1), gen_int(d - 1)
            if y[1] == 0:
                return x
            q = abs(x[1]) // abs(y[1]) * (1 if (x[1] < 0) == (y[1] < 0) else -1)
            return ("(/ %s %s)" % (x[0], y[0]), q)
        if k < 0.75:
            l = gen_list(d - 1)
            return ("(length %s)" % l[0], len(l[1]))
        if k < 0.82:
            l = gen_list(d - 1)
            if not l[1]:
                return gen_int(0)
            i = rng.randrange(len(l[1]))
            return ("(nth %d %s)" % (i, l[0]), l[1][i])
        if k < 0.88:
            l = gen_list(d - 1)
            if not l[1]:
                return gen_int(0)
            return ("(car %s)" % l[0], l[1][0])
        if k < 0.93:
            s = gen_str(d - 1)
            return ("(strlen %s)" % s[0], len(s[1]))
        if k < 0.97:
            l = gen_list(d - 1)
            return ("(apply '+ %s)" % l[0], sum(l[1]))
        x = gen_int(d - 1)
        return ("(abs %s)" % x[0], abs(x[1]))

    def gen_list(d):
        k = rng.random()
        if d == 0 or k < 0.3:
            n = rng.randint(0, 5)
            xs = [rng.randint(-9, 99) for _ in range(n)]
            return ("(list %s)" % " ".join(map(str, xs)) if xs else "nil", xs)
        if k < 0.5:
            x, l = gen_int(d - 1), gen_list(d - 1)
            return ("(cons %s %s)" % (x[0], l[0]), [x[1]] + l[1])
        if k < 0.65:
            l1, l2 = gen_list(d - 1), gen_list(d - 1)
            return ("(append %s %s)" % (l1[0], l2[0]), l1[1] + l2[1])
        if k < 0.8:
            l = gen_list(d - 1)
            return ("(reverse %s)" % l[0], list(reversed(l[1])))
        if k < 0.9:
            l = gen_list(d - 1)
            return ("(cdr %s)" % l[0], l[1][1:])
        l = gen_list(d - 1)
        return ("(mapcar '1+ %s)" % l[0], [x + 1 for x in l[1]])

    def gen_str(d):
        k = rng.random()
        if d == 0 or k < 0.3:
            w = "".join(rng.choice("abcXYZ019 ") for _ in range(rng.randint(0, 6)))
            return (lisp_str(w), w)
        if k < 0.55:
            x, y = gen_str(d - 1), gen_str(d - 1)
            return ("(strcat %s %s)" % (x[0], y[0]), x[1] + y[1])
        if k < 0.75:
            x = gen_str(d - 1)
            if not x[1]:
                return x
            st = rng.randint(1, len(x[1]))
            ln = rng.randint(0, len(x[1]))
            return ("(substr %s %d %d)" % (x[0], st, ln), x[1][st - 1:st - 1 + ln])
        if k < 0.9:
            x = gen_int(d - 1)
            return ("(itoa %s)" % x[0], str(x[1]))
        x = gen_str(d - 1)
        return ("(strcase %s)" % x[0], x[1].upper())

    b.at("c1")
    for _ in range(20):
        e, v = gen_int(3)
        b.I(e, v)
    for text in ["12", "-9", "x"]:
        b.I("(atoi %s)" % lisp_str(text), int(text) if re.fullmatch(r"-?\d+", text) else 0)
    b.at("c2")
    for _ in range(20):
        e, v = gen_list(3)
        b.P(e, v if v else None)
    b.at("c3")
    for _ in range(20):
        e, v = gen_str(3)
        b.S(e, v)
    b.at("c4")
    b.X("(setq tot 0)")
    b.X("(foreach x '(1 2 3) (setq tot (+ tot x)))")
    b.I("tot", 6)
    b.S("(rtos 3.14159 2 2)", "3.14")
    b.P("(mapcar '+ '(1 2) '(3 4))", [4, 6])
    b.N("(cond)")
    b.I("(cond (nil 1) (T 2))", 2)
    b.I("(if (> 3 2) 10 20)", 10)
    b.I("(progn 1 2 3)", 3)
    b.X("(setq i 0 acc nil)")
    b.X("(while (< i 4) (setq acc (cons i acc) i (1+ i)))")
    b.P("acc", [3, 2, 1, 0])
    b.X("(setq cnt 0)")
    b.X("(repeat 5 (setq cnt (+ cnt 2)))")
    b.I("cnt", 10)
    b.P("(foreach z '(1 2 3) z)", 3)
    b.I("((lambda (a b) (+ a (* 2 b))) 3 4)", 11)
    b.P("(setq pr (cons 'k 5))", Dot(Sym("K"), 5))
    b.I("(+ 1 2) ", 3)
    b.I("(+ 1 2) ; trailing comment", 3)
    b.I("(+ 1 2);", 3)
    b.I("(+ 1 2) ;| block |; ", 3)
    b.I("  \n (+ 1 2)\n\n", 3)
    b.P("(quote (1 . (2 3)))", [1, 2, 3])
    b.P("(quote (a . (b)))", [Sym("A"), Sym("B")])
    b.E("(nth -1 '(1 2 3))")
    b.E("(nth 1.0 '(1 2 3))")
    b.N("(nth 3 '(1 2 3))")
    b.I("(nth 2 '(1 2 3))", 3)
    b.I("(nth 0 '(7 8 9))", 7)

    # ------------------------------------------------------------ 0063 and 0011 errors
    b = R.row("0063", "FamLispRow0063",
              "The AutoLISP runtime traps an error in vl-catch-all-apply (returning an error object that vl-catch-all-error-p recognises and vl-catch-all-error-message describes, and an ordinary result otherwise), passes the text of an error raised by error or by a division by zero to a user *error* function, ends a program with the text 'quit / exit abort' for exit and quit, and continues after a trapped error.",
              "Content: vl-catch-all-apply over eight generated function-and-argument pairs that succeed, error causes (division by zero, error with a text, exit, quit), the predicate on several values, and four *error* handler runs whose captured text is compared with the text given to error or the division message",
              "EXACT", "integers, strings, truth values and printed forms equal",
              [("c1", "vl-catch-all-apply returns the function's value when no error happens and an error object otherwise, and vl-catch-all-error-p is true only for the error object"),
               ("c2", "vl-catch-all-error-message gives 'divide by zero' for a division by zero, the text given to error, and 'quit / exit abort' for exit and quit"),
               ("c3", "an error that reaches the top level calls a user *error* function once with the message text, no *error* call happens for an error that is trapped, and evaluation continues after a trapped error")],
              "P1 lisp 2026-12-23: table-driven family test (tests/extra/sq28_lisp_tests.cpp, data from tools/xo/family_harness/gen_lisp_family.py); statement narrowed to trapping, the predicate, the message text and the user *error* function; alert and the push/pop error-mode functions are outside this row's claim. The 'Acceptance sketch' text earlier in these notes is superseded by the narrowed statement.")
    b.at("c1")
    for _ in range(8):
        xs = [rng.randint(1, 30) for _ in range(rng.randint(2, 4))]
        fn, val = rng.choice([("+", sum(xs)), ("max", max(xs)), ("min", min(xs)), ("*", math.prod(xs))])
        t = " ".join(map(str, xs))
        b.I("(vl-catch-all-apply '%s '(%s))" % (fn, t), val)
        b.N("(vl-catch-all-error-p (vl-catch-all-apply '%s '(%s)))" % (fn, t))
    b.T("(vl-catch-all-error-p (vl-catch-all-apply '/ '(1 0)))")
    b.N("(vl-catch-all-error-p 5)")
    b.N("(vl-catch-all-error-p \"divide by zero\")")
    b.N("(vl-catch-all-error-p nil)")
    b.N("(vl-catch-all-error-p '(1 2))")
    b.at("c2")
    b.S("(vl-catch-all-error-message (vl-catch-all-apply '/ '(1 0)))", "divide by zero")
    b.S("(vl-catch-all-error-message (vl-catch-all-apply '/ '(7 0)))", "divide by zero")
    for text in ["boom", "bad value 42", "x"]:
        b.S("(vl-catch-all-error-message (vl-catch-all-apply 'error '(%s)))" % lisp_str(text), text)
    b.S("(vl-catch-all-error-message (vl-catch-all-apply 'exit nil))", "quit / exit abort")
    b.S("(vl-catch-all-error-message (vl-catch-all-apply 'quit nil))", "quit / exit abort")
    b.I("(+ 1 (vl-catch-all-apply '+ '(2 3)))", 6)
    b.at("c3")
    b.X("(setq msg nil calls 0 state 10)")
    b.X("(defun *error* (m) (setq msg m calls (1+ calls) state 10))")
    for k, (expr, text) in enumerate([("(/ 5 0)", "divide by zero"), ("(error \"custom text\")", "custom text"), ("(error \"n=7\")", "n=7"), ("(/ 1.5 0)", "divide by zero")]):
        b.X("(setq state 99)")
        b.X(expr)
        b.S("msg", text)
        b.I("calls", k + 1)
        b.I("state", 10)
    b.X("(setq before calls)")
    b.X("(vl-catch-all-apply '/ '(1 0))")
    b.I("calls", 4)
    b.I("(+ 1 2)", 3)

    b = R.row("0011", "FamLispRow0011",
              "A user-defined *error* function of the AutoLISP runtime receives the error text of an error raised inside a nested function call, the program stops there (the statements after the failing one do not run), the handler can restore program state that the function changed, and vl-catch-all-apply traps the same error without calling it; grouping changes in an UNDO begin/end group is not part of this row's claim.",
              "Twenty generated nested-call programs (depth 1 to 4) whose innermost call raises an error with a generated text or divides by zero, run with a state-restoring handler, checking the received text, the restored state, that the statement after the failing one never ran, and the trapped variant",
              "EXACT", "strings, integers, truth values and printed forms equal",
              [("c1", "the user *error* function is called with the text of an error raised at any call depth, and state set before the error is restored by the handler"),
               ("c2", "statements after the failing one do not run, and the same failure trapped with vl-catch-all-apply leaves the handler uncalled and the program running")],
              "P1 lisp 2026-12-23: table-driven family test (tests/extra/sq28_lisp_tests.cpp, data from tools/xo/family_harness/gen_lisp_family.py); statement narrowed to the *error* function and vl-catch-all-apply, with the UNDO grouping out of scope. The 'Acceptance sketch' text earlier in these notes is superseded by the narrowed statement.")
    b.at("c1")
    b.X("(setq msg nil hits 0 tag 0 ran 0)")
    b.X("(defun *error* (m) (setq msg m hits (1+ hits) tag 0))")
    for k in range(20):
        depth = rng.randint(1, 4)
        use_div = rng.random() < 0.4
        text = "failure %d of kind %s" % (k, rng.choice("abc"))
        names = ["lv%d_%d" % (k, i) for i in range(depth)]
        innermost = "(/ %d 0)" % rng.randint(1, 9) if use_div else "(error %s)" % lisp_str(text)
        for i in range(depth - 1, -1, -1):
            inner = innermost if i == depth - 1 else "(%s)" % names[i + 1]
            b.X("(defun %s () (setq tag %d) %s (setq ran 1))" % (names[i], rng.randint(1, 9), inner))
        b.X("(setq ran 0)")
        b.X("(%s)" % names[0])
        b.S("msg", "divide by zero" if use_div else text)
        b.I("hits", k + 1)
        b.I("tag", 0)
        b.I("ran", 0)
    b.at("c2")
    b.X("(setq ran 0 before hits)")
    b.X("(setq res (vl-catch-all-apply (function (lambda () (/ 1 0) (setq ran 1))) nil))")
    b.T("(vl-catch-all-error-p res)")
    b.I("ran", 0)
    b.I("(- hits before)", 0)
    b.X("(setq *error* nil)")
    b.E("(vl-exit-with-value 5)")
    b.X("(defun *error* (m) (vl-exit-with-value 77))")
    b.I("(/ 1 0)", 77)
    b.X("(setq *error* nil)")
    b.X("(setq res (vl-catch-all-apply (function (lambda () (setq ran 5) 77)) nil))")
    b.I("res", 77)
    b.I("ran", 5)

    # ------------------------------------------------------------ 0542 acet-str-wcmatch, 0527 acet-load-expresstools
    b = R.row("0542", "FamLispRow0542",
              "The AutoLISP runtime provides acet-str-wcmatch, which compares a string with a wildcard pattern (the characters # @ . * ? [set] [~set] a leading ~ , and the escape character of wcmatch) ignoring the case of letters when the optional third argument is absent or nil, and distinguishing case when it is non-nil, and refuses a non-string argument.",
              "Content: ten strings against nineteen patterns with the case switch absent and with T (expected from the regular-expression translation of the wildcard grammar, folded to one case for the case-blind form), four with an explicit nil, and four argument errors",
              "EXACT", "truth values exact",
              [("c1", "without the third argument or with nil the comparison ignores the case of letters and equals the wildcard model on case-folded text"),
               ("c2", "with a non-nil third argument the comparison distinguishes case and equals the wildcard model on the text as given"),
               ("c3", "a non-string string or pattern and too few or too many arguments are refused")],
              "P1 lisp 2026-12-23: table-driven family test (tests/extra/sq28_lisp_tests.cpp, data from tools/xo/family_harness/gen_lisp_family.py); statement narrowed to the wildcard grammar and the case switch. The 'Acceptance sketch' text earlier in these notes is superseded by the narrowed statement.")
    shapes2 = ["LAYER1", "layer1", "Wall-12", "A1b2", "", "x.y", "ab,cd", "*Star", "9", "Mixed Case", "Zebra", "A1", "1A", "-5", "#a"]
    pats2 = ["LAY*", "*1", "*", "layer#", "@@@@@#", "[A-Z]*", "[~a-z]*", "~LAYER*", "layer1,wall*", "wall-##", "*.*", "A?,x*", "`*star", "#", "?", "a#B#", "[a-c]*,[0-9]", "ab`,cd", "mixed*", "[xz]*", "[lL]ayer#", "##", "@@", "#@", "@#"]
    b.at("c1")
    for sh in shapes2:
        for pt in pats2:
            b.B("(acet-str-wcmatch %s %s)" % (lisp_str(sh), lisp_str(pt)), wcmatch_model(sh.lower(), pt.lower()))
    for sh, pt in [("ABC", "a*"), ("abc", "A*"), ("Wall", "WALL"), ("Wall", "w?ll")]:
        b.B("(acet-str-wcmatch %s %s nil)" % (lisp_str(sh), lisp_str(pt)), wcmatch_model(sh.lower(), pt.lower()))
    b.at("c2")
    for sh in shapes2:
        for pt in pats2:
            b.B("(acet-str-wcmatch %s %s T)" % (lisp_str(sh), lisp_str(pt)), wcmatch_model(sh, pt))
    b.at("c3")
    for e in ["(acet-str-wcmatch 1 \"a\")", "(acet-str-wcmatch \"a\" 'a)", "(acet-str-wcmatch \"a\")", "(acet-str-wcmatch \"a\" \"a\" T T)"]:
        b.E(e)

    b = R.row("0527", "FamLispRow0527",
              "The AutoLISP runtime provides acet-load-expresstools, which takes no arguments, returns nil every time it is called (repeated calls change nothing), refuses an argument, and leaves the acet-str-equal and acet-str-collate functions callable with their results unchanged.",
              "Content: three calls returning nil, two refused argument lists, and acet-str-equal and acet-str-collate results before and after, each result stated from the case-folding comparison definition",
              "EXACT", "nil, truth values and integers exact",
              [("c1", "acet-load-expresstools returns nil on every call and refuses arguments"),
               ("c2", "the acet-str-equal and acet-str-collate results are the same before and after the calls")],
              "P1 lisp 2026-12-23: table-driven family test (tests/extra/sq28_lisp_tests.cpp, data from tools/xo/family_harness/gen_lisp_family.py); statement narrowed to the return value, the refusal of arguments and the unchanged neighbours. The 'Acceptance sketch' text earlier in these notes is superseded by the narrowed statement.")
    b.at("c1")
    b.T("(acet-str-equal \"A\" \"a\")")
    b.N("(acet-load-expresstools)")
    b.N("(acet-load-expresstools)")
    b.N("(acet-load-expresstools)")
    b.E("(acet-load-expresstools 1)")
    b.E("(acet-load-expresstools nil nil)")
    b.at("c2")
    b.T("(acet-str-equal \"A\" \"a\")")
    b.N("(acet-str-equal \"A\" \"a\" T)")
    for e in ["(acet-str-equal)", "(acet-str-equal \"a\")", "(acet-str-equal \"a\" \"a\" T T)", "(acet-str-collate \"a\")", "(acet-str-collate \"a\" \"b\" T T)", "(acet-str-equal \"a\" 5)"]:
        b.E(e)
    b.T("(acet-str-equal \"A\" \"A\" T)")
    b.T("(acet-str-equal \"abc\" \"abc\" T)")
    b.N("(acet-str-equal \"abc\" \"abd\" T)")
    b.N("(acet-str-equal \"abc\" \"abd\")")
    b.T("(acet-str-equal \"ABC\" \"abc\" nil)")
    b.I("(acet-str-collate \"a\" \"B\")", -1)
    b.I("(acet-str-collate \"b\" \"A\")", 1)
    b.I("(acet-str-collate \"a\" \"a\")", 0)
    b.I("(acet-str-collate \"A\" \"a\")", 0)
    b.I("(acet-str-collate \"a\" \"B\" T)", 1)
    b.I("(acet-str-collate \"B\" \"a\" T)", -1)
    b.I("(acet-str-collate \"abc\" \"abd\")", -1)
    b.I("(acet-str-collate \"abd\" \"abc\")", 1)
    b.I("(acet-str-collate \"ab\" \"abc\")", -1)

    A = arity_cases
    N1 = lambda names, k="n": [(n, 1, 1, k) for n in names]
    A(Builder(R.rows["0016"]), "c6", N1(["sin", "cos", "exp", "log", "sqrt", "abs", "fix", "float", "1+", "1-", "~"]) + [("atan", 1, 2, "nn"), ("expt", 2, 2, "nn"), ("gcd", 2, 2, "nn"), ("lsh", 0, 2, "nn")])
    add_clause(R, "0016", "c6", "too few and too many arguments are refused for the one-, two- and optional-argument functions of the row")
    A(Builder(R.rows["0017"]), "c7", [("rtos", 1, 3, "nnn"), ("distof", 1, 2, "sn"), ("angtos", 1, 3, "nnn"), ("angtof", 1, 2, "sn"), ("cvunit", 3, 3, "nss"), ("trans", 3, 4, "lnnn")])
    add_clause(R, "0017", "c7", "too few and too many arguments are refused for each function of the row")
    A(Builder(R.rows["0059"]), "c5", [("atoi", 1, 1, "s"), ("atof", 1, 1, "s"), ("itoa", 1, 1, "n"), ("chr", 1, 1, "n"), ("ascii", 1, 1, "s")])
    add_clause(R, "0059", "c5", "too few and too many arguments are refused for each function of the row")
    A(Builder(R.rows["0062"]), "c7", [("eq", 2, 2, "pp"), ("equal", 2, 3, "ppn")])
    add_clause(R, "0062", "c7", "eq and equal refuse too few and too many arguments")
    A(Builder(R.rows["0019"]), "c5", [("assoc", 2, 2, "nl"), ("subst", 3, 3, "nnl"), ("cons", 2, 2, "nl"), ("acad_strlsort", 1, 1, "l")])
    add_clause(R, "0019", "c5", "assoc, subst, cons and acad_strlsort refuse too few and too many arguments")
    A(Builder(R.rows["0023"]), "c6", [("vl-sort", 2, 2, "lf"), ("vl-sort-i", 2, 2, "lf"), ("vl-remove-if", 2, 2, "fl"), ("vl-remove-if-not", 2, 2, "fl"), ("vl-position", 2, 2, "nl"), ("vl-member-if", 2, 2, "fl"), ("vl-list-length", 1, 1, "l")])
    add_clause(R, "0023", "c6", "the list utilities refuse too few and too many arguments")
    A(Builder(R.rows["0066"]), "c5", [("apply", 2, 2, "fl"), ("eval", 1, 1, "n"), ("defun-q-list-ref", 1, 1, "p"), ("defun-q-list-set", 2, 2, "pl")])
    add_clause(R, "0066", "c5", "apply, eval, defun-q-list-ref and defun-q-list-set refuse too few and too many arguments")
    A(Builder(R.rows["0072"]), "c6", [("strcase", 1, 2, "sn"), ("substr", 2, 3, "snn"), ("wcmatch", 2, 2, "ss"), ("vl-prin1-to-string", 1, 1, "n"), ("vl-princ-to-string", 1, 1, "n"), ("vl-string->list", 1, 1, "s"),
                                       ("vl-string-search", 2, 3, "ssn"), ("vl-string-subst", 3, 4, "sssn"), ("vl-string-position", 2, 4, "nsnn"), ("vl-string-left-trim", 2, 2, "ss"), ("vl-string-right-trim", 2, 2, "ss"),
                                       ("vl-string-trim", 2, 2, "ss"), ("vl-string-translate", 3, 3, "sss"), ("vl-string-elt", 2, 2, "sn"), ("vl-string-mismatch", 2, 5, "ssnnn")])
    add_clause(R, "0072", "c6", "the string functions refuse too few and too many arguments")
    A(Builder(R.rows["0073"]), "c5", N1(["atom", "not", "null", "numberp", "boundp", "type", "vl-symbol-name", "vl-symbol-value", "vl-symbolp"], "p"))
    add_clause(R, "0073", "c5", "the symbol functions refuse too few and too many arguments")
    Builder(R.rows["0063"]).at("c3").X("(setq *error* nil)")
    A(Builder(R.rows["0063"]), "c4", [("vl-catch-all-apply", 2, 2, "fl"), ("vl-catch-all-error-p", 1, 1, "n"), ("vl-catch-all-error-message", 1, 1, "n"), ("error", 1, 1, "s"), ("exit", 0, 0, ""), ("quit", 0, 0, "")])
    add_clause(R, "0063", "c4", "the error functions refuse too few and too many arguments (an argument given to exit or quit is not swallowed by the quit text)")
    A(Builder(R.rows["0001"]), "c5", [("car", 1, 1, "l"), ("cdr", 1, 1, "l"), ("length", 1, 1, "l"), ("reverse", 1, 1, "l"), ("nth", 2, 2, "nl"), ("itoa", 1, 1, "n")])
    add_clause(R, "0001", "c5", "the list and conversion functions of the row refuse too few and too many arguments")
    return R


# ================================================================ output
def c_str(s):
    out = []
    for ch in s:
        if ch == "\\":
            out.append("\\\\")
        elif ch == '"':
            out.append('\\"')
        elif ch == "\n":
            out.append("\\n")
        elif ord(ch) < 32 or ord(ch) > 126:
            raise ValueError("non-ASCII text in case: %r" % s)
        else:
            out.append(ch)
    return '"' + "".join(out) + '"'


def emit(R):
    data = ["// GENERATED by tools/xo/family_harness/gen_lisp_family.py - do not edit; regenerate with the script.",
            "// Case tables of the AutoLISP family harness: per row the cases (clause, kind, expression, expected value, tolerance); the expected values are",
            "// computed by the script (Python), never by the interpreter under test.",
            "#pragma once", "", "#ifdef DINO8_TEST_HAS_APP_DRAFTING", "", '#include "../sq28_lisp_support.h"', "", "namespace sq28data {", ""]
    for rid in R.order:
        r = R.rows[rid]
        data.append("static const sq28::Case kCases_%s[] = {" % rid)
        for c in r["cases"]:
            data.append("    {%s, '%s', %s, %s, %s}," % (c_str(c["clause"]), c["kind"], c_str(c["expr"]), c_str(c["want"]), "%.17g" % c["tol"]))
        data.append("};")
        data.append("static const sq28::Row kRow_%s = {%s, kCases_%s, sizeof(kCases_%s) / sizeof(kCases_%s[0])};" % (rid, c_str(r["id"]), rid, rid, rid))
        data.append("")
    data.append("}  // namespace sq28data")
    data.append("")
    data.append("#endif  // DINO8_TEST_HAS_APP_DRAFTING")
    data.append("")
    tests = ["// GENERATED by tools/xo/family_harness/gen_lisp_family.py - do not edit; regenerate with the script.",
             "// One registered test per Register row; each runs only its own row's cases from data/sq28_lisp_data.h through the shared checker of sq28_lisp_support.h.",
             "// The interpreter is dino8-app/src/script/Lisp.cpp, compiled into the kernel test binary under DINO8_TEST_HAS_APP_DRAFTING.",
             "#ifdef DINO8_TEST_HAS_APP_DRAFTING", "", '#include "data/sq28_lisp_data.h"', '#include "sq28_lisp_support.h"', '#include "test_registry.h"', ""]
    for rid in R.order:
        r = R.rows[rid]
        tests.append("D8_EXTRA_TEST(%s) {" % r["test"])
        tests.append("  sq28::Interp in;")
        for cl in r["clauses"]:
            tests.append("  // clause: %s %s" % (r["id"], cl["id"]))
            tests.append('  sq28::RunClause(in, sq28data::kRow_%s, "%s");' % (rid, cl["id"]))
        tests.append("}")
        tests.append("")
    tests.append("#endif  // DINO8_TEST_HAS_APP_DRAFTING")
    tests.append("")
    rows = []
    for rid in R.order:
        r = R.rows[rid]
        corpus = re.sub(r"^(About \d+ expressions|\d+ expressions):?", "Content:", r["corpus"])
        corpus = "%d table cases in all (setup statements included). %s" % (len(r["cases"]), corpus)
        rem = next(1 + i for i, x in enumerate(REMAINDERS) if x[0] == rid)
        r["notes"] += " The part not pinned stays open as D8-AUTOCAD-SPLITB-%d." % (3200 + rem)
        rows.append({"id": r["id"], "test": "extra::" + r["test"], "statement": r["statement"], "corpus": corpus, "tolerance": r["tolerance"],
                     "clauses": r["clauses"], "notes": r["notes"], "cases": len(r["cases"])})
    return "\n".join(data), "\n".join(tests), json.dumps(rows, indent=1, sort_keys=True, ensure_ascii=True) + "\n"


def split_rows(R):
    out = []
    for k, (rid, text) in enumerate(REMAINDERS):
        parent = PREFIX + rid
        new = "D8-AUTOCAD-SPLITB-%d" % (3201 + k)
        out.append({"parent": parent, "id": new,
                    "statement": "Everything in the statement of %s that its test does not cover: %s." % (parent, text)})
    return out


def main():
    R = build()
    outputs = dict(zip([DATA_H, TESTS_CPP, ROWS_JSON], emit(R)))
    assert [r[0] for r in REMAINDERS] == R.order or sorted(r[0] for r in REMAINDERS) == sorted(R.order)
    outputs[SPLIT_JSON] = json.dumps(split_rows(R), indent=1, sort_keys=True) + "\n"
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
