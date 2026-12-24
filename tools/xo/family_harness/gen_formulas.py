#!/usr/bin/env python3
"""Generator of the formula-function family (lane formulas): data tables with expected values from the independent oracles
(formula_oracle.py for the formula language, formulas_units.py for the unit display), the registered tests, and formulas_rows.json (the Register edits).

    python3 tools/xo/family_harness/gen_formulas.py            # writes the three outputs
    python3 tools/xo/family_harness/gen_formulas.py --check    # fails when a committed output differs

Outputs: dino8-kernel/tests/extra/data/fam_formula_functions_data.h, dino8-kernel/tests/extra/fam_formula_functions_tests.cpp, tools/xo/family_harness/formulas_rows.json.
Python 3.9, standard library only.
"""
import json
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
ROOT = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
import formula_oracle as fo  # noqa: E402
import formulas_cases as fc  # noqa: E402
import formulas_units as fu  # noqa: E402

TOL_TRANSCENDENTAL = 1e-12
FUNCS = ("sin", "cos", "tan", "asin", "acos", "atan", "exp", "ln", "log", "pow", "power", "^")


def cesc(s):
    """C string literal body of a str (characters below 256 are bytes)"""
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
        elif ch == "\r":
            out.append("\\r")
        elif 32 <= o < 127:
            out.append(ch)
        else:
            out.append("\\%03o" % o)
    return "".join(out)


def dbl(x):
    if math.isinf(x):
        return "std::numeric_limits<double>::infinity()" if x > 0 else "-std::numeric_limits<double>::infinity()"
    if x == 0.0:
        return "-0.0" if math.copysign(1.0, x) < 0 else "0.0"
    return repr(float(x))


def case_tol(expr):
    if expr in fc.EXACT_EXPRESSIONS:
        return 0.0
    low = expr.lower()
    if any(f in low for f in FUNCS):
        return TOL_TRANSCENDENTAL
    if any(f in low for f in ("round(", "roundup(", "rounddown(")) and ", -" in low:
        return TOL_TRANSCENDENTAL
    return 0.0


def formula_case_line(expr, vars_spec):
    v = fo.evaluate(expr, vars_spec)
    tol = case_tol(expr)
    kind = v[0]
    if kind == "e":
        return '{"%s", "%s", \'e\', 0, 0.0, false, "", 0.0}' % (cesc(expr), cesc(vars_spec))
    if kind == "n":
        return '{"%s", "%s", \'n\', %d, %s, false, "", %s}' % (cesc(expr), cesc(vars_spec), fo.DIMNAME[v[2]], dbl(v[1]), dbl(tol))
    if kind == "b":
        return '{"%s", "%s", \'b\', 0, 0.0, %s, "", 0.0}' % (cesc(expr), cesc(vars_spec), "true" if v[1] else "false")
    if kind == "t":
        return '{"%s", "%s", \'t\', 0, 0.0, false, "%s", 0.0}' % (cesc(expr), cesc(vars_spec), cesc(v[1]))
    raise SystemExit("undefined result for " + expr)


def unit_case_line(c):
    return '{"%s", %d, %d, "%s", %d, %s, %s, %s, %s, %s, "%s", %s, "%s", %s, %s}' % (
        cesc(c["label"]), c["op"], fu.QINDEX[c["q"]], cesc(c["unit"]), c["dec"], dbl(c["rnd"]), "true" if c["sym"] else "false", "true" if c["sup"] else "false",
        "true" if c["plus"] else "false", dbl(c["si"]), cesc(c["text"]), "true" if c["want_ok"] else "false", cesc(c["want_text"]), dbl(c["want_si"]), dbl(1e-12 if c["op"] == 2 else 0.0))


# ---------------------------------------------------------------------------------------------------------------------------------
# spot checks of the oracle against hand-derived values (closed form), so a wrong oracle is found here and not in the C++
def spot_checks():
    def n(e, v=""):
        r = fo.evaluate(e, v)
        assert r[0] == "n", (e, r)
        return r[1]
    assert n("2 ^ 3 ^ 2") == 512.0 and n("-2 ^ 2") == -4.0 and n("2 ^ -2 ^ 2") == 2.0 ** -4
    assert n("round(2.5)") == 3.0 and n("round(-2.5)") == -3.0 and n("round(1234.5678, -2)") == 1200.0 and n("roundup(3.14, 2)") == 3.14 and n("roundup(3.14159, 2)") == 3.15
    assert n("roundup(0.1 + 0.2, 1)") == 0.3 and n("roundup(1.000000002)") == 2.0 and n("roundup(1.0000000005)") == 1.0
    assert abs(n("sin(30deg)") - 0.5) < 1e-15 and abs(n("atan(1) * 4") - math.pi) < 1e-15 and n("sqrt(16)") == 4.0
    assert fo.evaluate("3m ^ 2")[2] == fo.L2 and fo.evaluate("asin(0.5)")[2] == fo.ANG and fo.evaluate("2m * 3m2")[2] == fo.L3
    assert fo.evaluate("3m ^ 4") == ("e",) and fo.evaluate("log(0)") == ("e",) and fo.evaluate("if(true, 1, 1 / 0)") == ("n", 1.0, fo.N0)
    assert abs(n("log(1000)") - 3.0) < 1e-15 and abs(n("ln(2.718281828459045)") - 1.0) < 1e-15
    assert fu.fmt("Length", "ft", 0.3048, 6) == "1.000000 ft" and fu.fmt("Volume", "gal", 231 * 0.0254 ** 3, 4) == "1.0000 gal"
    assert fu.fmt("Slope", "ratio", 0.02) == "1:50.00" and fu.fmt("Slope", "ratio", 0.0) == "level" and fu.fmt("Currency", "usd", 1234.5) == "$1234.50"
    # exact rational cross-check of plain length/area/volume/angle displays (no rounding increment)
    from fractions import Fraction
    for q, units in (("Length", fu.LENGTH_UNITS), ("Area", fu.AREA_UNITS), ("Volume", fu.VOLUME_UNITS)):
        for u in units:
            for si in (1.0, 2.5, 0.0123, 1234.5678):
                r, d = fu.fmt_exact(q, u, Fraction(si), 3)
                text = fu.fmt(q, u, si, 3, symbol=False)
                got = Fraction(text)
                assert abs(got - Fraction(r, 10 ** d)) <= Fraction(1, 10 ** d), (q, u, si, text, r)


# ---------------------------------------------------------------------------------------------------------------------------------
def tolerance_of(exact_only):
    if exact_only:
        return {"class": "EXACT", "threshold": "booleans, texts, comparisons and rounding results exact (rounding to a negative number of decimals within relative 1e-12)"}
    return {"class": "TOLERANCE", "threshold": "relative 1e-12 plus absolute 1e-14 on numbers from transcendental functions and powers; every other result exact"}


FORMULA_ROWS = [
    dict(id="D8-REVIT-CENSUS-1255", key="If", src=fc.IF, op="the conditional function if",
         stmt="Formulas provide if(c, a, b): it gives a when the boolean c is true and b when it is false, for results of any kind or dimension and also nested; only the chosen branch is evaluated, so an error in the other branch is ignored while an error in the chosen one fails the formula; a condition that is not a boolean is refused; the comparisons < <= > >= = <> that form conditions compare numbers of one dimension (units converted first) and texts or booleans for equality only; any argument count other than three and malformed brackets are refused.",
         rest="text-valued results with the reference application's rules for text in numeric formulas, the match of units and types in the two branches, the formula dialog, and equality of results with the reference application for the same family file"),
    dict(id="D8-REVIT-CENSUS-1256", key="And", src=fc.AND, op="the boolean function and",
         stmt="Formulas provide and(a, b, ...) and its sibling or(a, b, ...): and is true exactly when every argument is true and or when at least one is true, with one or more arguments; every argument is evaluated and must be a boolean, so a number, a text, a length, an undefined value or a failing expression is refused even after a deciding argument, and an empty argument list is refused; arguments can be comparisons, boolean variables or nested calls and the names are not case sensitive.",
         rest="short-circuit behaviour of the reference application, mixing of booleans with Yes/No parameters, the formula dialog, and equality of results with the reference application for the same family file"),
    dict(id="D8-REVIT-CENSUS-1257", key="Not", src=fc.NOT, op="the boolean function not",
         stmt="Formulas provide not(b): it turns true into false and false into true, also for comparisons and nested calls, and composes with and and if; exactly one boolean argument is accepted and a number (also 0 or 1), a text, a length, an undefined value, a failing expression, no argument or two arguments is refused.",
         rest="the reference application's treatment of Yes/No parameters in not(), the formula dialog, and equality of results with the reference application for the same family file"),
    dict(id="D8-REVIT-CENSUS-1258", key="Round", src=fc.ROUND, op="the function round", exact=True,
         stmt="Formulas provide round(x) and round(x, d): rounding to the nearest whole number or to d decimals with a tie going away from zero (2.5 gives 3, -2.5 gives -3), d from -15 to 15 where a negative d rounds to tens, hundreds and so on, the result keeping the dimension of x (a length, area, volume or angle in base units); a fractional d, a d with a dimension, a d beyond 15, a text, a boolean, a failing argument and an argument count other than one or two are refused.",
         rest="rounding of values that sit on a binary tie (such as 1.005 at two decimals), the reference application's handling of units while rounding, the formula dialog, and equality of results with the reference application for the same family file"),
    dict(id="D8-REVIT-CENSUS-1259", key="Roundup", src=fc.ROUNDUP, op="the function roundup", exact=True,
         stmt="Formulas provide roundup(x) and roundup(x, d): rounding away from zero (2.1 gives 3, -2.1 gives -3, a whole number stays) to a whole number or d decimals with d from -15 to 15, negative d going to tens and hundreds; a product within 1e-9 of a whole number (relative to its size, at least 1e-9 absolute, the bound included) counts as that whole number so floating-point noise adds no step (0.1 + 0.2 at one decimal gives 0.3) while 2e-9 away is a real fraction; the result keeps the dimension of x; a bad decimals value, a non-number, a failing argument and a wrong argument count are refused.",
         rest="the reference application's own noise handling for roundup, rounding of values that sit on a binary tie, the formula dialog, and equality of results with the reference application for the same family file"),
    dict(id="D8-REVIT-CENSUS-1262", key="Abs", src=fc.ABS, op="the function abs", exact=True,
         stmt="Formulas provide abs(x), the distance of x from zero: positive stays, negative changes sign, zero (also minus zero) gives zero, a length, area, volume or angle keeps its dimension in base units, and it composes with arithmetic and other functions; exactly one numeric argument is accepted and a text, a boolean, an undefined value, a failing expression, no argument or two arguments is refused.",
         rest="the reference application's handling of abs for Yes/No and text parameters, the formula dialog, and equality of results with the reference application for the same family file"),
    dict(id="D8-REVIT-CENSUS-1263", key="Pi", src=fc.PI, op="the constant pi",
         stmt="Formulas provide the constant pi, 3.14159265358979323846 as a plain number whose name is not case sensitive, usable in arithmetic and as an argument (2 * pi, pi / 2, a circle's area pi * r ^ 2 is an area and 2 * pi * r a length for a length r, sin and cos at multiples of pi, rounding of pi); pi is a constant and not a function, a unit or a part of a longer name, so pi(), 3pi, 2 pi, pi 2 and pim are refused.",
         rest="more digits than a double holds, the reference application's own spelling of the constant, the formula dialog, and equality of results with the reference application for the same family file"),
    dict(id="D8-REVIT-CENSUS-1265", key="Log", src=fc.LOG, op="the function log (base ten)",
         stmt="Formulas provide log(x), the base-ten logarithm of a positive plain number: powers of ten give whole numbers exactly (10^-3 to 10^6 and 1e15, also below 1), other values agree with the closed form to a relative 1e-12, and it composes with arithmetic and other functions (the logarithm of a product, power, root, exp and ln); zero, negative numbers and minus zero are refused, as are a length, area, volume, angle, text, boolean, undefined value, a failing argument, no argument and two arguments; the result is a plain number.",
         rest="a logarithm to a chosen base, the reference application's results for the same family file, and the formula dialog"),
    dict(id="D8-REVIT-CENSUS-1266", key="Ln", src=fc.LN, op="the function ln (natural logarithm)",
         stmt="Formulas provide ln(x), the natural logarithm of a positive plain number: ln(1) is 0, e gives 1, other values agree with the closed form to a relative 1e-12, and it composes with exp, arithmetic and other functions (the logarithm of a product, power and ratio); zero, negative numbers and minus zero are refused, as are a length, area, volume, angle, text, boolean, undefined value, a failing argument, no argument and two arguments; the result is a plain number.",
         rest="a logarithm to a chosen base, the reference application's results for the same family file, and the formula dialog"),
    dict(id="D8-REVIT-CENSUS-1267", key="Sin", src=fc.SIN, op="the function sin", trig="sine",
         stmt="Formulas provide sin(x): the sine of a plain number in radians or of an angle (degrees converted first, turns beyond a circle and negatives included), a plain number agreeing with the closed form to a relative 1e-12 (plus 1e-14 absolute near zero), combining with other values (scaling a length, sums, the identity sin^2 + cos^2 = 1, double angles, the angle results of asin, acos and atan); a length, area, volume, text, boolean, undefined value, a failing argument, no argument and two arguments are refused; the result is a plain number.",
         rest="very large arguments where the C library may differ in the last digit, the reference application's results for the same family file, and the formula dialog"),
    dict(id="D8-REVIT-CENSUS-1268", key="Cos", src=fc.COS, op="the function cos", trig="cosine",
         stmt="Formulas provide cos(x): the cosine of a plain number in radians or of an angle (degrees converted first, turns beyond a circle and negatives included), a plain number agreeing with the closed form to a relative 1e-12 (plus 1e-14 absolute near zero), combining with other values (scaling a length, sums, the identity sin^2 + cos^2 = 1, double angles, the angle results of asin, acos and atan); a length, area, volume, text, boolean, undefined value, a failing argument, no argument and two arguments are refused; the result is a plain number.",
         rest="very large arguments where the C library may differ in the last digit, the reference application's results for the same family file, and the formula dialog"),
    dict(id="D8-REVIT-CENSUS-1269", key="Tan", src=fc.TAN, op="the function tan", trig="tangent",
         stmt="Formulas provide tan(x): the tangent of a plain number in radians or of an angle (degrees converted first, turns beyond a circle and negatives included), a plain number agreeing with the closed form to a relative 1e-12 (plus 1e-14 absolute near zero), combining with other values (scaling a length, sums, tan = sin / cos, the angle results of asin, acos and atan); a length, area, volume, text, boolean, undefined value, a failing argument, no argument and two arguments are refused; the result is a plain number.",
         rest="arguments at or very near an odd multiple of 90 degrees where the value is huge, very large arguments, the reference application's results for the same family file, and the formula dialog"),
    dict(id="D8-REVIT-CENSUS-1270", key="Asin", src=fc.ASIN, op="the function asin",
         stmt="Formulas provide asin(x): the arc sine of a plain number from -1 to 1 (both ends accepted, just outside refused) as an angle in radians that adds to angles, scales by plain numbers, divides by angles to a plain number and compares with angles but cannot be added to a plain number or a length; an angle, length, area, volume, text, boolean, undefined value, a failing argument, no argument and two arguments are refused.",
         rest="a result shown in degrees, the reference application's results for the same family file, and the formula dialog"),
    dict(id="D8-REVIT-CENSUS-1271", key="Acos", src=fc.ACOS, op="the function acos",
         stmt="Formulas provide acos(x): the arc cosine of a plain number from -1 to 1 (both ends accepted, just outside refused) as an angle in radians from 0 to pi that adds to angles, scales by plain numbers, divides by angles to a plain number and compares with angles but cannot be added to a plain number or a length; an angle, length, area, volume, text, boolean, undefined value, a failing argument, no argument and two arguments are refused.",
         rest="a result shown in degrees, the reference application's results for the same family file, and the formula dialog"),
    dict(id="D8-REVIT-CENSUS-1272", key="Atan", src=fc.ATAN, op="the function atan",
         stmt="Formulas provide atan(x): the arc tangent of any plain number (also huge ones, which approach pi/2) as an angle in radians between -pi/2 and pi/2 that adds to angles, scales by plain numbers, divides by angles to a plain number and compares with angles but cannot be added to a plain number or a length; an angle, length, area, volume, text, boolean, undefined value, a failing argument, no argument and two arguments are refused.",
         rest="a two-argument arc tangent, a result shown in degrees, the reference application's results for the same family file, and the formula dialog"),
    dict(id="D8-REVIT-CENSUS-1273", key="Power", src=fc.POWER, op="the power operator and its operator and unit syntax",
         stmt="Formulas provide x^y and the equal functions pow(x, y) and power(x, y): numbers to a whole, negative or fractional power with 0^0 = 1; the operator binds tighter than unary minus on its left and than * / + - (-2^2 is -4, 2*3^2 is 18), is right associative (2^3^2 is 512) and a minus sign after it belongs to the exponent; a length to the power 1, 2 or 3 is a length, area or volume and any other power of a dimensioned base, a dimensioned exponent, a non-number, a negative base with a fractional exponent, zero to a negative power and an overflow are refused; numbers are read with a decimal point and an exponent and a unit (mm, cm, m, km, m2, m3, deg, rad) that is converted to base units, and + - * / are unit-aware (length times length is an area, area over length is a length, unlike dimensions in a sum or a division by zero are refused).",
         rest="powers of dimensioned values the engine does not model (negative or fractional exponents of a length), units other than the eight above (feet, inches), the reference application's own operator spelling and precedence, the formula dialog, and equality of results with the reference application for the same family file"),
]

UNIT_ROWS = [
    dict(id="D8-REVIT-CENSUS-1015", key="UnitsLength", unit_key="Length",
         stmt="Length unit settings: a base-unit length (metres) is shown in mm, cm, m, km, in, ft or yd (inch 0.0254 m, foot 0.3048 m, yard 0.9144 m) with 0 to 8 decimals, the unit symbol after one space or none, an optional rounding increment (nearest multiple, tie away from zero), optional zero suppression and optional plus sign, a value that shows as zero without a minus sign; a format with a unit of another quantity, decimals outside 0 to 8 or a negative or non-finite rounding is refused and changes nothing; typed text is read as a number with an optional length unit id (or a sheet-length id lmm, lcm, lin meaning mm, cm, in), and unknown ids, ids of other quantities, hexadecimal numbers and non-finite numbers are refused.",
         rest="the per-discipline and per-project scoping of the settings, feet-and-inch and fractional-inch display styles, the digit grouping and decimal symbol, the settings dialog, and equality with the reference application's displayed text"),
    dict(id="D8-REVIT-CENSUS-1016", key="UnitsArea", unit_key="Area",
         stmt="Area unit settings: a base-unit area (square metres) is shown in mm2, cm2, m2, ha, in2, ft2 or yd2 (square of the length definitions, hectare 10000 m2) with 0 to 8 decimals, the symbol after one space or none, an optional rounding increment, zero suppression and plus sign, no minus sign on a value that shows as zero; a format with a unit of another quantity or bad decimals or rounding is refused and changes nothing; typed text is read as a number with an optional area unit id and unknown ids, ids of other quantities, hexadecimal and non-finite numbers are refused.",
         rest="the per-discipline and per-project scoping of the settings, acre and other units, the digit grouping and decimal symbol, the settings dialog, and equality with the reference application's displayed text"),
    dict(id="D8-REVIT-CENSUS-1017", key="UnitsVolume", unit_key="Volume",
         stmt="Volume unit settings: a base-unit volume (cubic metres) is shown in cm3, L, m3, in3, ft3, yd3 or gal (cube of the length definitions, litre 1e-3 m3, US gallon 231 cubic inches) with 0 to 8 decimals, the symbol after one space or none, an optional rounding increment, zero suppression and plus sign, no minus sign on a value that shows as zero; a format with a unit of another quantity or bad decimals or rounding is refused and changes nothing; typed text is read as a number with an optional volume unit id and unknown ids, ids of other quantities, hexadecimal and non-finite numbers are refused.",
         rest="the per-discipline and per-project scoping of the settings, other volume units, the digit grouping and decimal symbol, the settings dialog, and equality with the reference application's displayed text"),
    dict(id="D8-REVIT-CENSUS-1018", key="UnitsAngle", unit_key="Angle",
         stmt="Angle unit settings: a base-unit angle (radians) is shown in degrees (pi/180 rad), radians or gradians (pi/200 rad) with 0 to 8 decimals, the degree sign without a space and the other symbols (rad, gon) after one space or none, an optional rounding increment, zero suppression and plus sign, no minus sign on a value that shows as zero; a format with a unit of another quantity or bad decimals or rounding is refused and changes nothing (degrees with 2 decimals is the default); typed text is read as a number with an optional angle unit id and unknown ids, ids of other quantities, hexadecimal and non-finite numbers are refused.",
         rest="degrees-minutes-seconds display, the per-discipline and per-project scoping of the settings, the digit grouping and decimal symbol, the settings dialog, and equality with the reference application's displayed text"),
    dict(id="D8-REVIT-CENSUS-1019", key="UnitsSlope", unit_key="Slope",
         stmt="Slope unit settings: a slope held as rise over run is shown as a percentage (100 times it), in degrees (the arctangent in degrees), as a ratio 1:N (a flat slope reads level) or as rise per twelve (12 times it, followed by :12), with 0 to 8 decimals, the percent and degree symbols after the number without a space or none, an optional rounding increment, zero suppression and plus sign, no minus sign on a value that shows as zero; a format with a unit of another quantity or bad decimals or rounding is refused and changes nothing (percent with 2 decimals is the default); typed slope text is not read.",
         rest="reading typed slope text, negative ratios, the per-discipline and per-project scoping of the settings, the settings dialog, and equality with the reference application's displayed text"),
    dict(id="D8-REVIT-CENSUS-1020", key="UnitsCurrency", unit_key="Currency",
         stmt="Currency unit settings: an amount is shown in usd, eur or gbp with the symbol ($, euro sign, pound sign) directly before the number, 0 to 8 decimals, no symbol when symbol display is off, an optional rounding increment, zero suppression and plus sign (before the symbol), no minus sign on an amount that shows as zero; a format with a unit of another quantity or bad decimals or rounding is refused and changes nothing (usd with 2 decimals is the default); typed currency text is not read and no conversion between currencies is made.",
         rest="reading typed currency text, negative amounts, other currencies, digit grouping and decimal symbol, exchange rates, the settings dialog, and equality with the reference application's displayed text"),
]

# ---------------------------------------------------------------------------------------------------------------------------------
HEADER = """// GENERATED by tools/xo/family_harness/gen_formulas.py - do not edit; regenerate with the script.
// Expected values come from the independent Python oracles in tools/xo/family_harness/formula_oracle.py and formulas_units.py (own evaluator and
// own formatter written from the language and unit definitions; nothing here is computed by the code under test).
#pragma once

#include <limits>
#include <vector>

#include "../fam_formula_functions_support.h"

namespace fam_formula_functions {

"""


def build():
    spot_checks()
    data = [HEADER]
    tests = ["// GENERATED by tools/xo/family_harness/gen_formulas.py - do not edit; regenerate with the script.\n"
             "// One registered test per Register row; each runs only its own row's cases from data/fam_formula_functions_data.h through fam_formula_functions_support.h.\n"
             "#include \"data/fam_formula_functions_data.h\"\n#include \"fam_formula_functions_support.h\"\n#include \"test_registry.h\"\n"]
    rows = []
    total = 0
    unit_cases = fu.build_unit_rows()
    for r in FORMULA_ROWS + UNIT_ROWS:
        is_unit = "unit_key" in r
        clauses = r["src"] if not is_unit else unit_cases[r["unit_key"]]
        test = "FamFormulaFunctions" + r["key"]
        tests.append("\nD8_EXTRA_TEST(%s) {\n" % test)
        n_cases = 0
        clause_list = []
        for cid, text, cases in clauses:
            var = "k_%s_%s" % (r["key"].lower(), cid)
            ctype = "UCase" if is_unit else "FCase"
            data.append("inline const std::vector<%s> %s = {\n" % (ctype, var))
            for c in cases:
                data.append("    " + (unit_case_line(c) if is_unit else formula_case_line(c[0], c[1])) + ",\n")
            data.append("};\n\n")
            tests.append("  // clause: %s %s\n  fam_formula_functions::%s(\"%s\", \"%s\", fam_formula_functions::%s);\n" % (r["id"], cid, "CheckUnits" if is_unit else "CheckFormulas", r["id"], cid, var))
            n_cases += len(cases)
            clause_list.append({"id": cid, "text": text})
        tests.append("}\n")
        total += n_cases
        if is_unit:
            tol = {"class": "TOLERANCE", "threshold": "formatted text exact; a parsed value within relative 1e-12"}
            op = "the unit display and reading of %s values (bim8_units.h)" % r["unit_key"].lower()
            corpus = "table of %d cases: display of base-unit values per unit, symbols and decimals, rounding increments, zero suppression and plus sign, accepted and refused formats, typed text" % n_cases
        else:
            tol = tolerance_of(r.get("exact", False) or r["key"] in ("If", "And", "Not"))
            op = r["op"]
            corpus = "table of %d formula cases (expression, variables, expected kind, dimension and value from the independent Python evaluator), including the refusals" % n_cases
        rows.append({"id": r["id"], "statement": r["stmt"], "test": "extra::" + test, "corpus": corpus, "tolerance": tol, "clauses": clause_list, "op": op, "rest": r["rest"], "cases": n_cases,
                     "notes": "P2 formulas 2026-12-24: census row rewritten into a measurable clause set and pinned by a table-driven family test (tests/extra/fam_formula_functions_tests.cpp, data from tools/xo/family_harness/gen_formulas.py with the independent oracles formula_oracle.py and formulas_units.py) of %s; statement narrowed to what the table pins; the part not pinned lives in the SPLITB remainder row; comparison with the reference application's own results is not claimed." % op})
    data.append("}  // namespace fam_formula_functions\n")
    return "".join(data), "".join(tests), rows, total


def main():
    data, tests, rows, total = build()
    for i, r in enumerate(rows):
        r["split_id"] = "D8-REVIT-SPLITB-%d" % (5201 + i)
        r["notes"] = r["notes"].replace("the SPLITB remainder row", r["split_id"])
    outs = {
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "data", "fam_formula_functions_data.h"): data,
        os.path.join(ROOT, "dino8-kernel", "tests", "extra", "fam_formula_functions_tests.cpp"): tests,
        os.path.join(HERE, "formulas_rows.json"): json.dumps(rows, indent=1, sort_keys=True) + "\n",
    }
    if "--check" in sys.argv:
        bad = [p for p, t in outs.items() if not os.path.exists(p) or open(p, encoding="utf-8", newline="").read() != t]
        if bad:
            print("DIFFERS: %s" % bad)
            sys.exit(1)
        print("generated files are current")
        return
    for p, t in outs.items():
        os.makedirs(os.path.dirname(p), exist_ok=True)
        with open(p, "w", encoding="utf-8", newline="") as f:
            f.write(t)
    print("rows %d, cases %d" % (len(rows), total))


if __name__ == "__main__":
    main()
