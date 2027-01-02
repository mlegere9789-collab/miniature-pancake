"""Case lists of the formula-function family (lane formulas): which expressions each row pins. The expected values are not written here;
formula_oracle.py computes them. A case is (expression, variables) with variables in the oracle's 'name=kind:value;...' form."""

X5 = "x=n:5"
XM5 = "x=n:-5"


def E(*exprs):
    return [(e, "") for e in exprs]


def EV(vars_, *exprs):
    return [(e, vars_) for e in exprs]


# ---------------------------------------------------------------------------------------------------------------------------------
IF = [
    ("c1", "if(c, a, b) gives a when the condition c is true and b when it is false, for number, length, area, text and boolean results (a branch of another kind or dimension than the other one is allowed), also nested, with a comparison or and/not as the condition, and with the name written in any letter case",
     E("if(true, 1, 2)", "if(false, 1, 2)", "if(3 > 2, 10, 20)", "if(3 < 2, 10, 20)", "if(true, 2m, 3m)", "if(false, 2m, 3m)",
       "if(true, 2m, 4m2)", "if(false, 2m, 4m2)", "if(true, \"yes\", \"no\")", "if(false, \"yes\", \"no\")", "if(true, false, true)", "if(false, false, true)",
       "if(true, 90deg, 1)", "if(false, 90deg, 1)", "if(true, 3m3, 0)", "IF(true, 1, 2)", "If(false, 1, 2)", "iF(1 < 2, 7, 8)",
       "if(true, if(true, 1, 2), 3)", "if(true, if(false, 1, 2), 3)", "if(false, 1, if(true, 2, 3))", "if(false, 1, if(false, 2, 3))",
       "if(and(true, 2 > 1), 1, 0)", "if(and(true, 2 < 1), 1, 0)", "if(not(2 < 1), 1, 0)", "if(not(2 > 1), 1, 0)",
       "if(true, 1, 2) + 10", "2 * if(false, 1, 2)", "if(true, 1, 2) * 3m", "if(1 < 2, 1, 2) = 1", "if(true, if(true, 1, 2), 3) + if(false, 5, 6)")
     + EV(X5, "if(x > 0, x, -x)", "if(x < 0, -x, x)", "if(x = 5, 100, 200)")
     + EV(XM5, "if(x > 0, x, -x)", "if(x < 0, -x, x)", "if(x = 5, 100, 200)")
     + EV("w=L:2;t=t:abc;b=b:1", "if(w > 1m, w, 1m)", "if(w < 1m, w, 1m)", "if(t = \"abc\", 1, 2)", "if(b, 11, 12)", "if(b = true, 11, 12)")),
    ("c2", "only the chosen branch is evaluated: an error (division by zero, an unknown name, a square root of a negative number, an unknown unit-free name, a text sum) in the other branch does not matter, and an error in the chosen branch is an error of the whole formula",
     E("if(true, 1, 1 / 0)", "if(false, 1 / 0, 2)", "if(true, 1, nothere)", "if(false, nothere, 2)", "if(true, 5, sqrt(-1))", "if(false, sqrt(-1), 7)",
       "if(true, 1, \"a\" + 1)", "if(false, \"a\" + 1, 3)", "if(true, 1, log(0))", "if(false, 1, 1 / 0)", "if(true, 1 / 0, 1)", "if(false, 2, nothere)", "if(true, nothere, 2)",
       "if(false, 1, sqrt(-1))", "if(true, if(false, 1 / 0, 4), 1 / 0)")),
    ("c3", "the condition must be a boolean: a number (also 0 and 1), a text, a length, an undefined value or a failing expression is refused; the six comparisons < <= > >= = <> give booleans (both sides of the equal and unequal boundaries), compare numbers of one dimension (units are converted first), compare texts and booleans with = and <> only, and refuse other mixes",
     E("if(1, 2, 3)", "if(0, 2, 3)", "if(\"a\", 1, 2)", "if(2m, 1, 2)", "if(1 / 0, 1, 2)", "if(nothere, 1, 2)", "if(\"true\", 1, 2)",
       "if(2 < 3, 1, 0)", "if(3 < 3, 1, 0)", "if(4 < 3, 1, 0)", "if(2 <= 3, 1, 0)", "if(3 <= 3, 1, 0)", "if(4 <= 3, 1, 0)",
       "if(4 > 3, 1, 0)", "if(3 > 3, 1, 0)", "if(2 > 3, 1, 0)", "if(4 >= 3, 1, 0)", "if(3 >= 3, 1, 0)", "if(2 >= 3, 1, 0)",
       "if(3 = 3, 1, 0)", "if(3 = 4, 1, 0)", "if(3 <> 3, 1, 0)", "if(3 <> 4, 1, 0)", "if(-1 < 0, 1, 0)", "if(-2 >= -2, 1, 0)",
       "if(1000mm = 1m, 1, 0)", "if(100cm = 1m, 1, 0)", "if(1km = 1000m, 1, 0)", "if(1m < 1km, 1, 0)", "if(2m2 > 1m2, 1, 0)", "if(2m3 >= 3m3, 1, 0)", "if(1deg < 1rad, 1, 0)",
       "if(\"a\" = \"a\", 1, 0)", "if(\"a\" = \"b\", 1, 0)", "if(\"a\" <> \"b\", 1, 0)", "if(\"a\" <> \"a\", 1, 0)", "if(\"\" = \"\", 1, 0)", "if(\"A\" = \"a\", 1, 0)",
       "if(\"a\"\"b\" = \"a\"\"b\", 1, 0)", "if(\"a\"\"b\" = \"ab\", 1, 0)", "if(\"a\"\"b\" = \"a\"\"c\", 1, 0)", "if(\"a\"\"b\" <> \"a\"\"c\", 1, 0)", "\"a\"\"\"", "\"a\"\"", "\"\"\"", "\"\"\"\"", "\"x\"",
       "if(true = true, 1, 0)", "if(true = false, 1, 0)", "if(true <> false, 1, 0)", "if(false <> false, 1, 0)",
       "if(false = true, 1, 0)", "if(false <> true, 1, 0)", "if(false = false, 1, 0)", "if(true <> true, 1, 0)",
       "if(4 = 3, 1, 0)", "if(4 <> 3, 1, 0)", "if(3 = 2, 1, 0)", "if(3 <> 2, 1, 0)", "if(-3 <> -4, 1, 0)", "if(-3 = -4, 1, 0)", "if(-4 <> -3, 1, 0)", "if(0 <> 0, 1, 0)", "if(0 = 0, 1, 0)", "if(5 <> 5, 1, 0)",
       "if(2m <> 1m, 1, 0)", "if(2m = 1m, 1, 0)", "if(1m <> 2m, 1, 0)", "if(1m = 2m, 1, 0)", "if(3m2 <> 2m2, 1, 0)", "if(2deg <> 1deg, 1, 0)",
       "if(5 > 4, 1, 0)", "if(5 >= 4, 1, 0)", "if(5 <= 4, 1, 0)", "if(5 < 4, 1, 0)", "if(1m > 2m, 1, 0)", "if(2m < 1m, 1, 0)", "if(2m >= 1m, 1, 0)", "if(2m <= 1m, 1, 0)",
       "if(\"b\" = \"a\", 1, 0)", "if(\"b\" <> \"a\", 1, 0)", "if(\"ab\" = \"a\", 1, 0)", "if(\"a\" = \"ab\", 1, 0)", "if(\"ab\" <> \"a\", 1, 0)", "if(\"a\" <> \"ab\", 1, 0)",
       "if(\"a\" < \"b\", 1, 0)", "if(\"a\" >= \"a\", 1, 0)", "if(true < false, 1, 0)", "if(true > false, 1, 0)",
       "if(1m < 2, 1, 0)", "if(1m = 1, 1, 0)", "if(1m2 = 1m, 1, 0)", "if(1 = \"1\", 1, 0)", "if(1 = true, 1, 0)", "if(\"a\" = true, 1, 0)", "if(90deg = 1, 1, 0)", "if(1 < 2 < 3, 1, 0)",
       "if(\"abc, 1, 2)", "if(true, \"abc, 2)", "if(true, 1, \"x)", "if(1 + 1 = 2, 1, 0)", "if(2 * 3 > 5, 1, 0)", "if(2 + 3 * 4 = 14, 1, 0)", "if(-3 < -2, 1, 0)")
     + EV("u=u", "if(u, 1, 2)", "if(u = 1, 1, 2)", "if(1 = u, 1, 2)", "if(u = u, 1, 2)")
     + EV("t=t:abc", "if(t = \"abc\", 1, 0)", "if(t <> \"abc\", 1, 0)", "if(t, 1, 0)")),
    ("c4", "exactly three arguments are accepted (none, one, two or four are refused), and a missing closing bracket, a missing separator or an extra separator is refused",
     E("if()", "if(true)", "if(true, 1)", "if(true, 1, 2, 3)", "if(true, 1, 2", "if(true 1, 2)", "if(true, 1, )", "if(, 1, 2)", "if(true, 1, 2))", "if true, 1, 2", "if(true,, 1, 2)")),
]

# ---------------------------------------------------------------------------------------------------------------------------------
AND = [
    ("c1", "and(a, b, ...) is true exactly when every argument is true: the four combinations of two arguments, one argument alone, and three or four arguments with a single false one in each position",
     E("and(true, true)", "and(true, false)", "and(false, true)", "and(false, false)", "and(true)", "and(false)",
       "and(true, true, true)", "and(false, true, true)", "and(true, false, true)", "and(true, true, false)", "and(false, false, false)",
       "and(true, true, true, true)", "and(true, true, true, false)", "and(false, true, true, true)", "and(true, true, true, true, true, true)", "and(true, true, true, true, true, false)",
       "AND(true, true)", "And(true, false)", "aNd(false, false)")),
    ("c2", "the arguments can be comparisons, nested boolean calls and boolean variables, and the result is a boolean that conditions and not() accept",
     E("and(1 < 2, 3 > 2)", "and(1 < 2, 3 < 2)", "and(1 > 2, 3 > 2)", "and(2 = 2, \"a\" = \"a\")", "and(2 = 2, \"a\" = \"b\")", "and(1m < 2m, 100cm = 1m)",
       "and(and(true, true), true)", "and(and(true, false), true)", "and(true, and(true, and(true, true)))", "and(true, and(true, and(true, false)))",
       "not(and(true, false))", "not(and(true, true))", "if(and(true, true), 1, 0)", "if(and(true, false), 1, 0)", "and(true, true) = true", "and(true, false) = false")
     + EV("a=b:1;c=b:0", "and(a, a)", "and(a, c)", "and(c, a)", "and(c, c)", "and(a, a, a)", "and(a, a, c)")),
    ("c3", "every argument is evaluated and must be a boolean: a false argument does not hide a later argument that is a number, a text, undefined or a failing expression, and no argument at all is refused",
     E("and()", "and(1, 2)", "and(true, 1)", "and(1, true)", "and(0)", "and(\"a\")", "and(true, \"true\")", "and(false, 1)", "and(false, \"a\")", "and(false, 1 / 0)", "and(true, 1 / 0)",
       "and(false, nothere)", "and(false, 2m)", "and(true, true, 1)", "and(false, false, 1)", "and(1 < 2, 5)", "and(2m, true)")
     + EV("u=u", "and(false, u)", "and(true, u)", "and(u)", "and(u, false)")),
    ("c4", "its sibling or(a, b, ...) is true exactly when at least one argument is true, with the same argument rules: one or more booleans, all evaluated, comparisons and nested calls allowed, and numbers, texts, undefined values and failing expressions refused even after a true argument",
     E("or(true, true)", "or(true, false)", "or(false, true)", "or(false, false)", "or(true)", "or(false)", "or(false, false, false)", "or(true, false, false)", "or(false, true, false)", "or(false, false, true)", "or(false, false, false, false, false, true)", "or(false, false, false, false, false, false)",
       "OR(false, true)", "Or(false, false)", "or(1 < 2, 3 < 2)", "or(1 > 2, 3 < 2)", "or(and(true, false), not(false))", "or(and(true, false), and(false, true))", "if(or(false, true), 1, 0)", "if(or(false, false), 1, 0)", "not(or(false, false))", "or(true, true) = true",
       "or()", "or(1, 2)", "or(true, 1)", "or(1, true)", "or(\"a\")", "or(true, 1 / 0)", "or(false, 1 / 0)", "or(true, nothere)", "or(true, 2m)", "or(true, true, 1)")
     + EV("u=u", "or(true, u)", "or(false, u)", "or(u)")),
]

NOT = [
    ("c1", "not(b) turns true into false and false into true, also for comparisons and nested calls, and the name is not case sensitive",
     E("not(true)", "not(false)", "not(not(true))", "not(not(false))", "not(not(not(true)))", "not(1 < 2)", "not(2 < 1)", "not(3 = 3)", "not(3 <> 3)",
       "not(\"a\" = \"b\")", "not(\"a\" = \"a\")", "NOT(true)", "Not(false)", "nOt(1 > 2)", "not(true) = false", "not(false) = true", "not(1m = 1m)", "not(1m = 2m)")
     + EV("a=b:1;c=b:0", "not(a)", "not(c)", "not(not(a))")),
    ("c2", "not() composes with and() and if()",
     E("and(not(false), not(false))", "and(not(false), not(true))", "and(not(true), not(true))", "if(not(true), 1, 2)", "if(not(false), 1, 2)",
       "not(and(not(true), true))", "not(and(not(false), true))", "if(not(1 > 2), 10, 20)")),
    ("c3", "exactly one boolean argument is accepted: none, two, a number (also 0), a text, a length, an undefined value and a failing expression are refused",
     E("not()", "not(true, false)", "not(true, true)", "not(1)", "not(0)", "not(\"a\")", "not(\"false\")", "not(2m)", "not(1 / 0)", "not(nothere)", "not(1 +)", "not true", "not(")
     + EV("u=u", "not(u)")
     + EV("n=n:0", "not(n)")),
]

# ---------------------------------------------------------------------------------------------------------------------------------
_BAD_ROUND = lambda f: E(f + "()", f + "(1, 2, 3)", f + "(\"a\")", f + "(true)", f + "(1 / 0)", f + "(nothere)", f + "(1, \"a\")", f + "(1, true)", f + "(1, 2m)",
                         f + "(1, 1.5)", f + "(1, 0.5)", f + "(1, -2.5)", f + "(1, 16)", f + "(1, -16)", f + "(1, 100)", f + "(1, 90deg)", f + "(1,)", f + "(,1)")

# Expressions whose result is pinned exactly (tolerance 0) although the function is transcendental: whole powers of ten under log.
EXACT_EXPRESSIONS = set()


def _exact(*exprs):
    EXACT_EXPRESSIONS.update(exprs)
    return list(exprs)


def _dec(mant, d):
    """the decimal text of mant / 10^d (mant an integer-valued string such as '12345678.1'), plain notation"""
    from decimal import Decimal
    return format(Decimal(mant) / (Decimal(10) ** d), "f")


def _digit_cases(f, frac):
    """f(x, d) for d = 7..15 with x = 12345678.<frac> / 10^d (so the product is a real fraction below 1e8) and both signs"""
    out = []
    for d in range(7, 16):
        x = _dec("12345678." + frac, d)
        out += ["%s(%s, %d)" % (f, x, d), "%s(-%s, %d)" % (f, x, d)]
    return out


ROUND = [
    ("c1", "round(x) rounds to the nearest whole number and a tie goes away from zero, for positive and negative numbers, zero and values just below and above a tie",
     E("round(0.5)", "round(1.5)", "round(2.5)", "round(3.5)", "round(-0.5)", "round(-1.5)", "round(-2.5)", "round(-3.5)", "round(2.4)", "round(2.6)", "round(-2.4)", "round(-2.6)", "round(0)", "round(7)", "round(-7)",
       "round(0.4999)", "round(0.5001)", "round(-0.4999)", "round(-0.5001)", "round(2.4999999)", "round(2.5000001)", "round(1000000.5)", "round(-1000000.5)", "round(123456789.4)", "round(1e15)", "ROUND(2.5)", "Round(-2.5)",
       "round(1 + 1.5)", "round(sqrt(2) * 10)", "round(10 / 4)", "round(-10 / 4)", "round(5 / 2) + 1")),
    ("c2", "round(x, d) rounds to d decimals (a tie goes away from zero), also with negative d to tens, hundreds and thousands, with d between -15 and 15 accepted and d equal to 0 the same as leaving it out",
     E("round(3.14159, 2)", "round(3.14159, 4)", "round(3.14159, 0)", "round(3.14159, 1)", "round(3.14159, 3)", "round(3.14159, 5)", "round(-3.14159, 2)", "round(0.125, 2)", "round(-0.125, 2)", "round(0.375, 2)", "round(-0.375, 2)",
       "round(0.0625, 3)", "round(0.0625, 2)", "round(2.5, 0)", "round(-2.5, 0)", "round(1234.5678, 1)", "round(1234.5678, 2)", "round(1234.5678, 3)", "round(1234.5678, -1)", "round(1234.5678, -2)", "round(1234.5678, -3)", "round(1234.5678, -4)",
       "round(1250, -2)", "round(-1250, -2)", "round(1249.99, -2)", "round(1251, -2)", "round(15, -1)", "round(-15, -1)", "round(14.99, -1)", "round(5, -1)", "round(4, -1)", "round(0.1234, 15)", "round(123456, -15)", "round(600000000000000, -15)",
       "round(2.5, 1 + 1)", "round(7.777, 3 - 1)", "round(7.777, 0 * 5)", "round(99.5, -2)", "round(-99.5, -2)", "round(149.9, -2)", "round(150, -2)", "round(0.00049, 3)", "round(0.0005, 3)", "round(-0.0005, 3)")
     + EV("x=n:2.718281828;d=n:3", "round(x, d)", "round(x, d - 1)", "round(x, -d)")
     + E(*(_digit_cases("round", "1") + _digit_cases("round", "6")))
     + E("round(1.23456789012345, 7)", "round(1.23456789012345, 8)", "round(1.23456789012345, 9)", "round(1.23456789012345, 10)", "round(1.23456789012345, 11)", "round(1.23456789012345, 12)",
         "round(-1.23456789012345, 9)", "round(-1.23456789012345, 12)", "round(1.23456789876543, 7)", "round(1.23456789876543, 8)", "round(1.23456789876543, 9)", "round(1.23456789876543, 10)",
         "round(1.23456789876543, 11)", "round(1.23456789876543, 12)", "round(1.23456789876543, 13)", "round(1.23456789876543, 14)", "round(1.23456789876543, 15)", "round(-1.23456789876543, 7)",
         "round(-1.23456789876543, 8)", "round(-1.23456789876543, 14)", "round(-1.23456789876543, 15)", "round(0.1234567890123456, 15)", "round(-0.1234567890123456, 15)", "round(0.1234567890123456, 14)",
         "round(0.1234567890123456, 12)", "round(0.1234567890123456, 7)", "round(0.1234567890123456, 8)", "round(0.00000012345678, 14)", "round(0.00000012345678, 15)", "round(0.00000012345678, 13)",
         "round(2.5, 7)", "round(2.5, 15)", "round(-2.5, 15)")),
    ("c3", "the result keeps the dimension of the argument (a length, an area, a volume or an angle), converted to metres, square metres, cubic metres or radians before rounding",
     E("round(2.567m, 1)", "round(2.567m)", "round(2567mm)", "round(2567mm, 1)", "round(2567mm, 2)", "round(12.5m2)", "round(12.4m2)", "round(2.5m3)", "round(1.5rad)", "round(-1.5rad)", "round(0.45rad, 1)", "round(180cm)", "round(180cm, 1)", "round(-2.567m, 1)",
       "round(2.5m) * 2m", "round(2.4m) + 1m", "round(1.5km)", "round(-0.4m)")),
    ("c4", "one or two arguments are accepted; the number of decimals must be a plain whole number from -15 to 15 (a fraction, a length, an angle, a text, a boolean and 16 or more in size are refused), the first argument must be a number, and a failing argument is refused",
     _BAD_ROUND("round") + E("round(1, 15)", "round(1, -15)", "round(1e15 + 0.5, 15)")[:2]),
]

ROUNDUP = [
    ("c1", "roundup(x) rounds away from zero to a whole number: a positive number with any fractional part goes up, a negative one goes down, a whole number stays, and zero stays zero",
     E("roundup(2.1)", "roundup(2.9)", "roundup(2.0)", "roundup(2)", "roundup(0.0001)", "roundup(0.9999)", "roundup(0)", "roundup(-2.1)", "roundup(-2.9)", "roundup(-2.0)", "roundup(-0.0001)", "roundup(-0.9999)", "roundup(1.5)", "roundup(-1.5)",
       "roundup(123456.1)", "roundup(-123456.1)", "ROUNDUP(2.1)", "RoundUp(-2.1)", "roundup(10 / 4)", "roundup(-10 / 4)", "roundup(1 + 0.5)", "roundup(sqrt(2))", "roundup(sqrt(16))", "roundup(0.3 * 10)")),
    ("c2", "roundup(x, d) rounds away from zero at d decimals, with negative d to tens, hundreds and thousands: 3.14159 at 2 decimals is 3.15, minus 3.14159 is minus 3.15, 1234.1 at -2 is 1300",
     E("roundup(3.14159, 2)", "roundup(-3.14159, 2)", "roundup(3.14159, 4)", "roundup(3.14159, 0)", "roundup(3.14159, 1)", "roundup(3.14159, 3)", "roundup(3.14159, 5)", "roundup(2.675, 2)", "roundup(-2.675, 2)", "roundup(0.001, 2)", "roundup(-0.001, 2)",
       "roundup(1234.1, -2)", "roundup(-1234.1, -2)", "roundup(1200, -2)", "roundup(1201, -2)", "roundup(1234.1, -1)", "roundup(1234.1, -3)", "roundup(1234.1, -4)", "roundup(0.5, -1)", "roundup(-0.5, -1)", "roundup(5.5, 0)", "roundup(14, -1)", "roundup(0.1234, 15)",
       "roundup(2.5, 1 + 1)", "roundup(7.771, 3 - 1)", "roundup(0.12345, 4)")
     + E(*(_digit_cases("roundup", "1") + _digit_cases("roundup", "9") + _digit_cases("roundup", "02")))
     + E("roundup(1.23456789012345, 7)", "roundup(1.23456789012345, 8)", "roundup(1.23456789012345, 9)", "roundup(1.23456789012345, 12)", "roundup(-1.23456789012345, 12)",
         "roundup(0.123456789012345, 15)", "roundup(0.1234567890123456, 15)", "roundup(0.1234567890123456, 14)", "roundup(0.1234567890123456, 13)", "roundup(0.00000012345678, 14)",
         "roundup(0.00000012345678, 15)", "roundup(0.00000012345678, 13)", "roundup(-0.00000012345678, 15)", "roundup(0.0000000234567, 15)", "roundup(2.5, 7)", "roundup(2.5, 15)", "roundup(0.1, 15)", "roundup(-0.1, 15)")),
    ("c3", "a product that lies within 1e-9 (relative to its size, at least absolute 1e-9) of a whole number counts as that whole number, so floating-point noise never adds a step (0.1 + 0.2 at one decimal is 0.3, 3.14 at 2 decimals is 3.14), while a distance of 2e-9 or more is a real fraction",
     E("roundup(0.1 + 0.2, 1)", "roundup(0.7 + 0.1, 1)", "roundup(3.14, 2)", "roundup(1.1, 1)", "roundup(1.15, 2)", "roundup(0.3, 1)", "roundup(-0.1 - 0.2, 1)", "roundup(2.3 * 3, 1)",
       "roundup(1.0000000005)", "roundup(1.000000002)", "roundup(-1.0000000005)", "roundup(-1.000000002)", "roundup(0.9999999995)", "roundup(0.999999998)",
       "roundup(1000000.0005)", "roundup(1000000.002)", "roundup(-1000000.0005)", "roundup(-1000000.002)", "roundup(1000000000.5)", "roundup(100000000000.5)", "roundup(0.0000000005)", "roundup(0.000000001)", "roundup(-0.000000001)", "roundup(0.000000002)", "roundup(-0.0000000005)", "roundup(-0.000000002)",
       "roundup(1.0000000005, 0)", "roundup(1.000000002, 0)", "roundup(1.000000002, 1)", "roundup(1.00000002, 1)", "roundup(1.00000000005, 1)", "roundup(1.0000000002, 1)", "roundup(1.00000000002, 2)", "roundup(1.00000000007, 2)",
       "roundup(1.0000000011)", "roundup(-1.0000000011)", "roundup(0.0000000011)", "roundup(-0.0000000011)", "roundup(1.0000000015)", "roundup(1.0000000019)", "roundup(1000000.0011)", "roundup(-1000000.0011)", "roundup(1000000.0015)",
       "roundup(1.0000000011, 0)", "roundup(1.000000011, 1)")),
    ("c4", "the result keeps the dimension of the argument (length, area, volume, angle), rounded in the base unit",
     E("roundup(2.1m)", "roundup(-2.1m)", "roundup(2100mm)", "roundup(2100mm, 1)", "roundup(2.1234m, 2)", "roundup(0.1m2)", "roundup(-0.1m2)", "roundup(2.1m3)", "roundup(0.5rad)", "roundup(1.2rad, 1)", "roundup(1.2rad)", "roundup(2.1m) * 2m", "roundup(2.1m) + 1m", "roundup(2.1m) + 1")),
    ("c5", "one or two arguments are accepted; the number of decimals must be a plain whole number from -15 to 15; non-numbers and failing arguments are refused",
     _BAD_ROUND("roundup")),
]

# ---------------------------------------------------------------------------------------------------------------------------------
ABS = [
    ("c1", "abs(x) is the distance from zero of a plain number: positive stays, negative changes sign, zero stays zero (also minus zero), for small, large and fractional values",
     E("abs(5)", "abs(-5)", "abs(0)", "abs(-0)", "abs(0.25)", "abs(-0.25)", "abs(1e-300)", "abs(-1e-300)", "abs(1e300)", "abs(-1e300)", "abs(-2.5)", "abs(12345.6789)", "abs(-12345.6789)", "abs(+3)", "abs(--3)", "abs(-(-3))", "abs(-(3))", "ABS(-1)", "Abs(-2)", "aBs(-3)")
     + EV(X5, "abs(x)", "abs(-x)", "abs(x - 7)", "abs(x * -2)", "abs(2 - x)")),
    ("c2", "the result keeps the dimension of the argument: a length, an area, a volume and an angle stay what they are, the value in base units (mm to m, deg to rad)",
     E("abs(-3m)", "abs(3m)", "abs(-2m2)", "abs(-1m3)", "abs(-90deg)", "abs(90deg)", "abs(-1rad)", "abs(-5mm)", "abs(-250cm)", "abs(-1.5km)", "abs(0m)", "abs(3m - 5m)", "abs(5m - 3m)", "abs(1m2 - 3m2)", "abs(-180deg)",
       "abs(-3m) * 2m", "abs(-3m) + 1m", "abs(-3m2) / 3m", "abs(-6m) / 3m", "abs(-6m) / 2")),
    ("c3", "abs() composes with other functions and arithmetic",
     E("abs(abs(-3))", "abs(-3) * 2", "abs(-3) + abs(4)", "abs(2 - 5) * abs(-2)", "abs(sqrt(16) - 5)", "abs(round(-2.6))", "round(abs(-2.6))", "if(abs(-3) = 3, 1, 0)", "if(abs(-3) < 3, 1, 0)", "abs(-pi)", "abs(2 - pi)", "abs(sin(-1))", "abs(exp(-1))", "abs(1 - 2 - 3)", "abs(-2 ^ 2)", "abs(-2) ^ 2")),
    ("c4", "exactly one numeric argument is accepted: none, two, a text, a boolean, an undefined value and a failing expression are refused",
     E("abs()", "abs(1, 2)", "abs(-1, -2)", "abs(\"a\")", "abs(\"-3\")", "abs(true)", "abs(false)", "abs(1 / 0)", "abs(nothere)", "abs(1 +)", "abs(-3m, 2)", "abs(2 < 3)")
     + EV("u=u", "abs(u)")),
]

PI = [
    ("c1", "pi is the constant 3.14159265358979323846 (the double nearest to it), a plain number, and its name is not case sensitive",
     E("pi", "PI", "Pi", "pI", "-pi", "+pi", "(pi)", "((pi))", "pi + 0", "pi * 1", "pi / 1", "pi - 0", "pi = pi", "pi <> pi", "pi < pi", "pi <= pi", "pi >= pi")),
    ("c2", "pi works in arithmetic and as a value for other functions: 2 * pi, pi / 2, pi squared, a circle's area and circumference from a radius of 2 m (pi * r ^ 2 is an area, 2 * pi * r is a length), sin and cos at multiples of pi, comparisons with 3 and 3.15, and rounding of pi",
     E("2 * pi", "pi * 2", "pi / 2", "pi / 4", "pi * pi", "pi ^ 2", "pi + 1", "1 - pi", "pi * 3m", "3m * pi", "pi / pi", "2 * pi / 360 * 180", "sin(pi / 2)", "cos(pi)", "cos(2 * pi)", "sin(pi / 6)", "cos(pi / 3)", "tan(pi / 4)", "sin(pi)", "cos(pi / 2)",
       "round(pi, 2)", "round(pi, 4)", "round(pi)", "roundup(pi, 3)", "roundup(pi, 2)", "rounddown(pi, 3)", "abs(-pi)", "sqrt(pi)", "ln(pi)", "log(pi)", "exp(pi)", "atan(1) * 4", "acos(-1)", "asin(1) * 2", "pi > 3", "pi < 3.15", "pi = 3.14", "pi = 3.14159265358979",
       "if(pi > 3, 1, 0)", "if(pi < 3, 1, 0)", "pi * 180 / pi", "180 / pi", "pi / 180")
     + EV("r=L:2", "pi * r ^ 2", "pi * r * r", "2 * pi * r", "pi * r", "pi * r ^ 2 / r", "pi * r ^ 3")
     + EV("r=L:0.5", "pi * r ^ 2", "2 * pi * r")),
    ("c3", "pi is a constant and not a function and not a unit or a part of a longer name: pi(), a number directly followed by pi, two numbers side by side, pim and pi_2 (other names) are refused",
     E("pi()", "pi(1)", "3pi", "2 pi", "pi 2", "pi pi", "pim", "pi_2", "pis", "pi2", "p i", "pi +", "pi * ", "pi m", "2.5pi")),
]

# ---------------------------------------------------------------------------------------------------------------------------------
LOG = [
    ("c1", "log(x) is the base-ten logarithm of a positive plain number: whole powers of ten give whole numbers (also below 1), and 2, 3, 5, 0.5, 1234.5678 and 1e300 and 1e-300 give their closed-form logarithm",
     E("log(1)", "log(10)", "log(100)", "log(1000)", "log(10000)", "log(1000000)", "log(0.1)", "log(0.01)", "log(0.001)", "log(1e300)", "log(1e-300)", "log(2)", "log(3)", "log(5)", "log(0.5)", "log(7)", "log(1234.5678)", "log(99999)", "log(20)", "log(0.2)",
       "LOG(100)", "Log(1000)", "log(1e15)", "log(1e-15)", "log(9)", "log(11)", "log(1.0001)", "log(0.9999)", "log(5e-324)")
     + E(*_exact("log(0.001)", "log(0.01)", "log(0.1)", "log(1)", "log(10)", "log(100)", "log(1000)", "log(10000)", "log(100000)", "log(1000000)", "log(10000000)", "log(1e15)", "log(1e-15)", "log(1e3)", "log(1e6)", "log(1e-3)", "log(1e-2)", "log(1e-1)", "log(1e2)", "log(1e9)", "log(1e12)"))),
    ("c2", "log composes with arithmetic and other functions: logarithm of a product is the sum of logarithms, of a power is the multiple of a logarithm, of a root is half, log of exp and ln, and a logarithm inside a sum, a scaling or a rounding",
     E("log(2 * 8)", "log(2) + log(8)", "log(2 ^ 10)", "10 * log(2)", "log(sqrt(10))", "log(exp(1))", "log(exp(2))", "log(pi)", "log(100) + log(10)", "log(100) * log(1000)", "log(100) / 2", "2 * log(5)", "log(abs(-100))", "log(10 ^ 5)", "log(10 ^ -5)", "log(25) / log(5)",
       "log(100) * 3m", "round(log(2), 4)", "roundup(log(2), 2)", "log(1000) - 3", "log(8) / log(2)", "log(4 + 6)", "log(1 + 1)")),
    ("c3", "a number that is not positive (zero, negative, minus zero) is refused, while the smallest and tiny positive numbers are accepted",
     E("log(0)", "log(-0)", "log(-1)", "log(-10)", "log(-1e-300)", "log(-1e300)", "log(0 * 5)", "log(1 - 1)", "log(1 - 2)", "log(2 - 3)", "log(0.0)", "log(1e-320)", "log(1e-300)", "log(0.0001)", "log(-0.0001)")),
    ("c4", "the argument must be a plain number: a length, an area, a volume, an angle, a text, a boolean, an undefined value, a missing or an extra argument are refused; the result is a plain number",
     E("log(2m)", "log(4m2)", "log(1m3)", "log(90deg)", "log(1rad)", "log(\"10\")", "log(true)", "log()", "log(10, 10)", "log(10, 2)", "log(1 / 0)", "log(nothere)", "log(10 +)", "log 10", "log(10",
       "log(100) + 1m", "log(100) * 2m", "log(10m / 1m)", "log(100) + 1", "log(100) < 3")
     + EV("u=u", "log(u)")
     + EV("w=L:10", "log(w)", "log(w / 1m)")),
]

LN = [
    ("c1", "ln(x) is the natural logarithm of a positive plain number, the inverse of exp: ln(1) is 0, e gives 1, e squared gives 2, and 2, 10, 0.5, 100, 1e300 and 1e-300 give their closed-form logarithm",
     E("ln(1)", "ln(2.718281828459045)", "ln(7.38905609893065)", "ln(2)", "ln(3)", "ln(10)", "ln(0.5)", "ln(100)", "ln(1000)", "ln(0.1)", "ln(1e300)", "ln(1e-300)", "ln(5)", "ln(1234.5678)", "ln(0.25)", "ln(1.5)", "ln(1.0001)", "ln(0.9999)", "ln(1e10)", "ln(1e-10)",
       "LN(2)", "Ln(10)", "lN(0.5)", "ln(5e-324)", "ln(1e-320)")),
    ("c2", "ln composes with other functions: exp and ln cancel, the logarithm of a product is the sum, of a power the multiple, a ratio of logarithms is a change of base, and results can be scaled, summed or rounded",
     E("ln(exp(3))", "ln(exp(-2))", "exp(ln(7))", "ln(2 * 8)", "ln(2) + ln(8)", "ln(2 ^ 10)", "10 * ln(2)", "ln(sqrt(10))", "ln(10) / ln(2)", "ln(100) / ln(10)", "ln(pi)", "ln(abs(-2))", "ln(1 + 1)", "ln(3) - ln(2)", "ln(3 / 2)", "ln(2) * 2m", "round(ln(2), 4)", "roundup(ln(2), 2)",
       "if(ln(1) = 0, 1, 0)", "ln(1) + ln(1)", "2 * ln(5)", "ln(25)")),
    ("c3", "a number that is not positive (zero, negative, minus zero) is refused, the smallest positive numbers are accepted",
     E("ln(0)", "ln(-0)", "ln(-1)", "ln(-2.5)", "ln(-1e-300)", "ln(-1e300)", "ln(0 * 3)", "ln(1 - 1)", "ln(1 - 2)", "ln(0.0)", "ln(1e-300)", "ln(0.0001)", "ln(-0.0001)")),
    ("c4", "the argument must be a plain number: a length, an area, a volume, an angle, a text, a boolean, an undefined value, a missing or an extra argument are refused; the result is a plain number",
     E("ln(2m)", "ln(4m2)", "ln(1m3)", "ln(90deg)", "ln(1rad)", "ln(\"2\")", "ln(true)", "ln()", "ln(2, 3)", "ln(1 / 0)", "ln(nothere)", "ln(2 +)", "ln 2", "ln(2", "ln(2) + 1m", "ln(2) * 2m", "ln(2) + 1", "ln(2) < 1")
     + EV("u=u", "ln(u)")
     + EV("w=L:2", "ln(w)", "ln(w / 1m)")),
]

# ---------------------------------------------------------------------------------------------------------------------------------
def trig_rows(f):
    """cases for sin/cos/tan; the argument forms are the same, the values come from the oracle"""
    plain = ["0", "0.5", "1", "-1", "2", "3", "-0.5", "0.1", "pi / 6", "pi / 4", "pi / 3", "pi / 2" if f != "tan" else "pi / 8", "pi", "3 * pi / 2" if f != "tan" else "5 * pi / 4", "2 * pi", "-pi / 6", "-pi / 4", "-pi / 3", "100", "-100", "1e-5", "10", "1e6", "7", "-7"]
    angles = ["0deg", "30deg", "45deg", "60deg", "90deg" if f != "tan" else "80deg", "120deg", "135deg", "180deg", "270deg" if f != "tan" else "225deg", "360deg", "390deg", "-30deg", "-45deg", "-90deg" if f != "tan" else "-80deg", "1rad", "0.5rad", "-1rad", "1deg", "720deg", "10deg", "89deg" if f == "tan" else "-135deg"]
    return plain, angles


def trig(f, which):
    plain, angles = trig_rows(f)
    other = {"sin": "cos", "cos": "sin", "tan": "tan"}[f]
    return [
        ("c1", "%s(x) of a plain number is the %s of x radians, a plain number: values at 0, 0.5, 1, negative arguments, multiples of pi, large arguments (100, 1e6) and tiny arguments agree with the closed-form value to a relative 1e-12" % (f, {"sin": "sine", "cos": "cosine", "tan": "tangent"}[f]),
         E(*[f + "(" + p + ")" for p in plain] + [f.upper() + "(1)", f.capitalize() + "(2)"])),
        ("c2", "%s accepts an angle: degrees are converted to radians first (30deg, 45deg, 60deg, 90deg, 180deg, 360deg and turns beyond a full circle, negatives) and an angle in radians is used as it is" % f,
         E(*[f + "(" + a + ")" for a in angles])),
        ("c3", "the result is a plain number and %s combines with other values: scaled by a length, in a sum, in a comparison, squared and in the identities (sin^2 + cos^2 = 1, tan = sin / cos, double angle, odd and even symmetry), and with the angle results of asin, acos and atan" % f,
         E(f + "(1) * 2m", f + "(1) + 1", f + "(1) + 1m", f + "(1) < 5", f + "(0.7) ^ 2", "sin(1) ^ 2 + cos(1) ^ 2", "sin(2.5) ^ 2 + cos(2.5) ^ 2", "sin(30deg) ^ 2 + cos(30deg) ^ 2", "sin(1) / cos(1) - tan(1)", "2 * sin(30deg) * cos(30deg) - sin(60deg)", "cos(1) ^ 2 - sin(1) ^ 2 - cos(2)",
           f + "(-0.8) + " + f + "(0.8)", f + "(-0.8) - " + f + "(0.8)", f + "(asin(0.5))", f + "(acos(0.5))", f + "(atan(1))", f + "(asin(0.3) + 10deg)", f + "(30deg + 60deg)", f + "(30deg * 2)", f + "(180deg / 3)", f + "(1 + 2)", f + "(2 * 0.3)", f + "(pi - 1)", f + "(pi / 2 - 1)",
           "round(" + f + "(0.5), 4)", "roundup(" + f + "(0.5), 2)", "abs(" + f + "(-0.5))", "if(" + f + "(1) < 5, 1, 0)", "sqrt(1 - sin(0.4) ^ 2) - cos(0.4)")
         + EV("a=R:0.75", f + "(a)", f + "(a * 2)", f + "(-a)")
         + EV("a=n:0.75", f + "(a)", f + "(a * 2)")),
        ("c4", "exactly one argument that is a plain number or an angle is accepted: a length, an area, a volume, a text, a boolean, an undefined value, no argument, two arguments, a failing expression and a missing bracket are refused",
         E(f + "(2m)", f + "(4m2)", f + "(1m3)", f + "(\"1\")", f + "(true)", f + "()", f + "(1, 2)", f + "(30deg, 1)", f + "(1 / 0)", f + "(nothere)", f + "(1 +)", f + " 1", f + "(1", f + "(2m / 1)")
         + EV("u=u", f + "(u)")
         + EV("w=L:1", f + "(w)", f + "(w / 1m)")),
    ]


SIN = trig("sin", 0)
COS = trig("cos", 0)
TAN = trig("tan", 0)


ASIN = [
    ("c1", "asin(x) is the arc sine of a plain number from -1 to 1 and its value is an angle in radians: 0, +-0.5, +-1 (the ends are accepted), 0.1, 0.9, 0.7071... and other values agree with the closed form to a relative 1e-12",
     E("asin(0)", "asin(0.5)", "asin(-0.5)", "asin(1)", "asin(-1)", "asin(0.1)", "asin(-0.1)", "asin(0.9)", "asin(-0.9)", "asin(0.25)", "asin(0.7071067811865476)", "asin(0.8660254037844386)", "asin(0.3)", "asin(0.99)", "asin(-0.99)", "asin(0.001)", "asin(1e-9)", "asin(-0)", "ASIN(0.5)", "Asin(0.5)", "asin(1 / 2)", "asin(sqrt(2) / 2)", "asin(sin(0.3))", "asin(-sin(0.3))")),
    ("c2", "the result is an Angle (not a plain number): it adds to angles, scales by plain numbers, divides by angles to a plain number and compares with angles, and cannot be added to a plain number or a length",
     E("asin(0.5) + 30deg", "asin(0.5) - 30deg", "asin(0.5) * 2", "2 * asin(0.5)", "asin(0.5) / 2", "asin(1) / asin(0.5)", "asin(0.5) + asin(0.5)", "asin(0.5) < 31deg", "asin(0.5) > 29deg", "asin(0.5) > 31deg", "asin(0.5) < 29deg", "if(asin(1) > 1rad, 1, 0)", "if(asin(1) > 2rad, 1, 0)",
       "sin(asin(0.3))", "cos(asin(0.6))", "tan(asin(0.6))", "sin(asin(0.5) * 2)", "round(asin(0.5), 4)", "abs(asin(-0.5))", "asin(0.5) + 1", "asin(0.5) + 1m", "asin(0.5) * 1m", "asin(0.5) * asin(0.5)", "1 / asin(0.5)", "asin(0.5) = 1", "asin(0.5) < 1")),
    ("c3", "an argument outside -1 to 1 is refused (just outside on both sides, and far outside), while -1 and 1 are accepted",
     E("asin(1.0000001)", "asin(-1.0000001)", "asin(1.000000000000001)", "asin(-1.000000000000001)", "asin(2)", "asin(-2)", "asin(100)", "asin(1e300)", "asin(-1e300)", "asin(1.5)", "asin(-1.5)", "asin(1 + 1e-9)", "asin(1)", "asin(-1)", "asin(0.9999999)", "asin(-0.9999999)", "asin(1 + 1)", "asin(10 / 5)")),
    ("c4", "the argument must be a plain number: an angle, a length, an area, a volume, a text, a boolean, an undefined value, no argument or two arguments are refused",
     E("asin(30deg)", "asin(1rad)", "asin(0.5m)", "asin(1m2)", "asin(1m3)", "asin(\"0.5\")", "asin(true)", "asin()", "asin(0.5, 0.5)", "asin(1 / 0)", "asin(nothere)", "asin(0.5 +)", "asin 0.5", "asin(0.5") + EV("u=u", "asin(u)") + EV("w=L:0.5", "asin(w)", "asin(w / 1m)")),
]

ACOS = [
    ("c1", "acos(x) is the arc cosine of a plain number from -1 to 1 and its value is an angle in radians from 0 to pi: 1 gives 0, 0 gives pi/2, -1 gives pi, +-0.5, 0.1, 0.9, 0.7071... and other values agree with the closed form to a relative 1e-12",
     E("acos(1)", "acos(0)", "acos(-1)", "acos(0.5)", "acos(-0.5)", "acos(0.1)", "acos(-0.1)", "acos(0.9)", "acos(-0.9)", "acos(0.25)", "acos(0.7071067811865476)", "acos(0.8660254037844386)", "acos(0.3)", "acos(0.99)", "acos(-0.99)", "acos(0.001)", "acos(-0.001)", "acos(1e-9)", "acos(-0)", "ACOS(0.5)", "Acos(0.5)", "acos(1 / 2)", "acos(sqrt(2) / 2)", "acos(cos(0.3))", "acos(-cos(0.3))")),
    ("c2", "the result is an Angle (not a plain number): it adds to angles, scales by plain numbers, divides by angles to a plain number and compares with angles, and cannot be added to a plain number or a length",
     E("acos(0.5) + 30deg", "acos(0.5) - 60deg", "acos(0.5) * 2", "2 * acos(0.5)", "acos(0.5) / 2", "acos(0) / acos(0.5)", "acos(0.5) + acos(0.5)", "acos(0.5) < 61deg", "acos(0.5) > 59deg", "acos(0.5) > 61deg", "acos(0.5) < 59deg", "if(acos(0) > 1rad, 1, 0)", "if(acos(0) > 2rad, 1, 0)",
       "cos(acos(0.3))", "sin(acos(0.6))", "tan(acos(0.6))", "cos(acos(0.5) * 2)", "round(acos(0.5), 4)", "abs(acos(-0.5))", "acos(0.5) + 1", "acos(0.5) + 1m", "acos(0.5) * 1m", "acos(0.5) * acos(0.5)", "1 / acos(0.5)", "acos(0.5) = 1", "acos(0.5) < 1", "asin(0.5) + acos(0.5)", "acos(0.5) + asin(0.5) - 90deg")),
    ("c3", "an argument outside -1 to 1 is refused (just outside on both sides, and far outside), while -1 and 1 are accepted",
     E("acos(1.0000001)", "acos(-1.0000001)", "acos(1.000000000000001)", "acos(-1.000000000000001)", "acos(2)", "acos(-2)", "acos(100)", "acos(1e300)", "acos(-1e300)", "acos(1.5)", "acos(-1.5)", "acos(1 + 1e-9)", "acos(1)", "acos(-1)", "acos(0.9999999)", "acos(-0.9999999)", "acos(1 + 1)", "acos(10 / 5)")),
    ("c4", "the argument must be a plain number: an angle, a length, an area, a volume, a text, a boolean, an undefined value, no argument or two arguments are refused",
     E("acos(60deg)", "acos(1rad)", "acos(0.5m)", "acos(1m2)", "acos(1m3)", "acos(\"0.5\")", "acos(true)", "acos()", "acos(0.5, 0.5)", "acos(1 / 0)", "acos(nothere)", "acos(0.5 +)", "acos 0.5", "acos(0.5") + EV("u=u", "acos(u)") + EV("w=L:0.5", "acos(w)", "acos(w / 1m)")),
]

ATAN = [
    ("c1", "atan(x) is the arc tangent of a plain number and its value is an angle in radians between -pi/2 and pi/2: 0, +-1 (pi/4), the square root of 3 (pi/3), 0.5, 2, 10 and +-1e300 (close to +-pi/2) agree with the closed form to a relative 1e-12",
     E("atan(0)", "atan(1)", "atan(-1)", "atan(sqrt(3))", "atan(-sqrt(3))", "atan(0.5)", "atan(-0.5)", "atan(2)", "atan(-2)", "atan(10)", "atan(-10)", "atan(100)", "atan(1e300)", "atan(-1e300)", "atan(1e-9)", "atan(0.001)", "atan(0.25)", "atan(3)", "atan(1000000)", "atan(-1000000)", "atan(-0)", "ATAN(1)", "Atan(1)", "atan(1 / 3)", "atan(tan(0.5))", "atan(-tan(0.5))", "atan(5)", "atan(0.1)")),
    ("c2", "atan has no restricted range (large and small arguments are accepted, including the ones that asin and acos refuse); the result is an Angle: it adds to angles, scales by plain numbers, divides by angles to a plain number, compares with angles and cannot be added to a plain number or a length",
     E("atan(1) * 4", "atan(1) + 45deg", "atan(1) - 45deg", "atan(1) * 2", "2 * atan(1)", "atan(1) / 2", "atan(1) / atan(1)", "atan(1) < 46deg", "atan(1) > 44deg", "atan(1) > 46deg", "atan(1) < 44deg", "if(atan(1000) > 1.5rad, 1, 0)", "if(atan(1000) > 1.6rad, 1, 0)",
       "tan(atan(2))", "sin(atan(1))", "cos(atan(1))", "tan(atan(1) * 2)", "round(atan(1), 4)", "abs(atan(-1))", "atan(1) + 1", "atan(1) + 1m", "atan(1) * 1m", "atan(1) * atan(1)", "1 / atan(1)", "atan(1) = 1", "atan(1) < 1", "atan(50) + atan(0.02)", "atan(2) + atan(3)")),
    ("c3", "the argument must be a plain number: an angle, a length, an area, a volume, a text, a boolean, an undefined value, no argument or two arguments are refused",
     E("atan(45deg)", "atan(1rad)", "atan(1m)", "atan(1m2)", "atan(1m3)", "atan(\"1\")", "atan(true)", "atan()", "atan(1, 1)", "atan(1 / 0)", "atan(nothere)", "atan(1 +)", "atan 1", "atan(1") + EV("u=u", "atan(u)") + EV("w=L:1", "atan(w)", "atan(w / 1m)")),
]

# ---------------------------------------------------------------------------------------------------------------------------------
POWER = [
    ("c1", "x^y of plain numbers is x to the power y: whole, negative and fractional exponents, a negative base with a whole exponent, zero and one as base, and 0^0 = 1; 2^1023 is still finite",
     E("2 ^ 3", "2 ^ 0", "2 ^ -1", "2 ^ 0.5", "9 ^ 0.5", "10 ^ 2", "10 ^ -3", "0 ^ 0", "0 ^ 2", "0 ^ 0.5", "(-2) ^ 3", "(-2) ^ 2", "(-1) ^ 7", "(-1) ^ 8", "1 ^ 1000000", "5 ^ 1", "1.5 ^ 2", "2 ^ 10", "2 ^ -10", "3 ^ 4", "7 ^ 3", "0.5 ^ 2", "0.1 ^ 3", "100 ^ 0.5", "8 ^ 0.3333333333333333", "2 ^ 100", "2 ^ 1023", "10 ^ 308", "2 ^ 0.25", "27 ^ 0.5", "1e5 ^ 2", "(1 + 1) ^ (1 + 2)", "(0 - 2) ^ 3")),
    ("c2", "the operator binds tighter than a minus sign on its left and than * / + - : -2^2 = -4, 2*3^2 = 18, 2+3^2 = 11, 12/2^2 = 3; it is right associative (2^3^2 = 512, 2^2^3 = 256), a minus sign in the exponent belongs to the exponent (2^-2 = 0.25, 2^-2^2 = 2^-4), and brackets change the order",
     E("-2 ^ 2", "(-2) ^ 2", "- 2 ^ 2", "-2 ^ 3", "2 ^ 3 ^ 2", "(2 ^ 3) ^ 2", "2 ^ (3 ^ 2)", "2 ^ 2 ^ 3", "2 ^ 2 ^ 2 ^ 2", "2 * 3 ^ 2", "3 ^ 2 * 2", "2 + 3 ^ 2", "3 ^ 2 + 2", "12 / 2 ^ 2", "2 ^ 2 / 4", "3 ^ 2 - 1", "1 - 3 ^ 2", "2 ^ -2", "2 ^ -2 ^ 2", "-2 ^ -2", "2 ^ +2", "2 ^ - - 2", "--2 ^ 2", "2 ^ 3 ^ 0", "2 ^ 0 ^ 3", "-3 ^ 2 + 1", "2 ^ (1 + 1)", "2 ^ 1 + 1", "(2 + 1) ^ 2", "2 + 1 ^ 2", "2 * 3 ^ 2 * 2", "1 + 2 * 3 ^ 2 - 4 / 2",
       "2 ^ 3 = 8", "2 ^ 3 < 9", "2 ^ 3 > 9", "2 ^ 3 + 2 ^ 2", "2 ^ 3 * 2 ^ 2", "4 ^ 0.5 ^ 2", "-(2 ^ 2)", "-(-2) ^ 2")),
    ("c3", "a length to the power 1, 2 or 3 is a length, an area or a volume (units mm, cm, m, km, m2, m3, deg and rad are converted to base units first), an area or volume to the power 1 stays, an angle to the power 1 stays, and a plain number to any power is a plain number; variables with dimensions work too",
     E("3m ^ 2", "(3m) ^ 2", "2m ^ 3", "5m ^ 1", "4m2 ^ 1", "2m3 ^ 1", "90deg ^ 1", "1rad ^ 1", "2mm ^ 2", "1cm ^ 3", "1km ^ 2", "300mm ^ 2", "250cm ^ 3", "0.5km ^ 1", "-3m ^ 2", "(-3m) ^ 2", "(-2m) ^ 3", "3m ^ 2 + 1m2", "3m ^ 2 / 3m", "2m ^ 3 / 2m2", "(1 + 2) * 2m ^ 2", "2m ^ 2 * 3", "3 ^ 2 * 1m", "1m ^ 1 + 1m", "2 ^ (6m / 3m)", "3m ^ (1 + 1)", "3m ^ (6 / 3)", "5m ^ (3 - 2)")
     + EV("w=L:3", "w ^ 2", "w ^ 3", "w ^ 1", "w * w", "w * w * w")
     + EV("w=L:3;n=n:2", "w ^ n", "n ^ n")
     + EV("a=A:9", "a ^ 1")),
    ("c4", "a dimensioned base with an exponent other than 1, 2 or 3 (0, 4, negative, fractional), an area or volume squared, an angle squared and an exponent that has a dimension are refused; a number to a dimensioned exponent too",
     E("3m ^ 0", "3m ^ 4", "3m ^ -1", "3m ^ 0.5", "3m ^ 1.5", "3m ^ 2.5", "3m ^ 5", "3m ^ 10", "4m2 ^ 2", "4m2 ^ 0.5", "4m2 ^ 3", "4m2 ^ 0", "2m3 ^ 2", "2m3 ^ 0.5", "90deg ^ 2", "90deg ^ 0", "1rad ^ 3", "2 ^ 3m", "2 ^ 4m2", "2 ^ 90deg", "2 ^ 1rad", "2m ^ 2m", "2m ^ 1m", "3m ^ (1 + 1.0000001)", "3m ^ (2 - 0.0000001)", "3m ^ (0.9999999)", "3m ^ (1.0000001)", "3m ^ (3.0000001)", "3m ^ (2.9999999)")),
    ("c5", "operands must be numbers; a result that is not a finite number is refused: a text, a boolean or an undefined value on either side, a negative base with a fractional exponent, zero to a negative power, an overflow (10^309, 2^1024, 1e200^2) and a division by zero in an operand",
     E("\"a\" ^ 2", "2 ^ \"a\"", "true ^ 2", "2 ^ true", "(-8) ^ 0.5", "(-8) ^ (1 / 3)", "(-2) ^ 0.5", "(-1) ^ 0.5", "(-1) ^ 1.5", "0 ^ -1", "0 ^ -0.5", "0 ^ -2", "10 ^ 309", "10 ^ 400", "2 ^ 1024", "1e200 ^ 2", "(-2) ^ 1025", "1e308 ^ 2", "1e-200 ^ -2", "2 ^ (1 / 0)", "(1 / 0) ^ 2", "2 ^", "^ 2", "2 ^ ^ 2", "2 ^^ 2", "2 ^ ()", "(2) ^ nothere", "nothere ^ 2")
     + EV("u=u", "u ^ 2", "2 ^ u")),
    ("c6", "pow(x, y) and power(x, y) (any letter case) are the same operation as x^y with exactly two arguments, with the same dimension and refusal rules",
     E("pow(2, 3)", "power(2, 3)", "POW(2, 0.5)", "Power(9, 0.5)", "pow(3m, 2)", "power(2m, 3)", "pow(5m, 1)", "pow(2, -1)", "pow(0, 0)", "pow(-2, 3)", "pow(2, 3) * 2m", "pow(1 + 1, 1 + 2)", "pow(2, pow(2, 2))", "power(power(2, 2), 2)", "pow(10, 308)",
       "pow(2)", "pow(2, 3, 4)", "pow()", "power(2)", "power(1, 2, 3)", "pow(3m, 0)", "power(3m, 4)", "pow(2, 3m)", "power(-8, 0.5)", "pow(0, -1)", "pow(10, 309)", "pow(\"a\", 2)", "pow(true, 2)", "power(4m2, 2)", "pow(2 3)", "pow(2,", "pow 2, 3")
     + EV("u=u", "pow(u, 2)", "power(2, u)")),
    ("c7", "numbers are read with a decimal point (.5 and 5. included), a decimal exponent (1e3, 1E-3, 1e+3), and a unit directly after the number (mm, cm, m, km, m2, m3, deg, rad) that is converted to base units; an unknown unit, a space before the unit and a stray character are refused",
     E(".5 ^ 2", "5. ^ 2", "1e3 ^ 1", "1E3", "1e+3", "1e-3", "2.5e2", "1.5E+1", "1e3mm", "2e2cm", "1e-3km", "5.m", ".5m ^ 2", "300mm", "30cm", "0.003km", "3m", "3m2", "3m3", "180deg", "1rad", "1e0", "0e5", "007 ^ 2", "2.50 ^ 2", "1e1 ^ 2", "  1 +\t2\n",
       "2e", "2e+", "2e-x", "5ft", "5in", "5xyz", "5 m", "5 mm", "1.5.2", "1..5", "3 $ 2", "3 # 2", "3 ! 2", "3 % 2", "3 & 2", "3 ; 2", "3 : 2", "[3]", "{3}", "3 | 2", "3 ~ 2", "@3", "3 @ 2", "'3'", "3 \\ 2", "1,5", "1_000", "5M", "5MM", "5Deg", "5 deg", "5degrees", "5m4", "5m1", "0x10", "1e", "1e5e5", ".5", "1 + .5", "2 * .5", "(.5)", ".5 + .5", ".5.5", "5.5.", ".", "1 + .", "1 + 5.", "5.e1", "5.5e1")),
    ("c8", "arithmetic is unit-aware: + and - need one dimension, a plain number scales any dimension, length times length is an area, length times area is a volume, area over length is a length, volume over length is an area, volume over area is a length, equal dimensions divide to a plain number, products beyond a volume, quotients that would leave a negative power, an angle times a length and a division by zero are refused, and brackets, unary signs and spaces do not change the result",
     E("1m + 2m", "1m - 2m", "1m - 1m", "100cm + 1m", "1km - 500m", "1m2 + 2m2", "1m3 - 2m3", "90deg + 90deg", "90deg - 45deg", "3 + 4", "3 - 4", "3m * 2m", "3m * 2m2", "2m2 * 3m", "2m * 2m * 2m", "3 * 2m", "2m * 3", "3 * 2m2", "3 * 2m3", "3 * 90deg", "90deg * 3", "6m2 / 2m", "6m3 / 2m2", "8m3 / 2m", "6m / 2m", "6m2 / 3m2", "9m3 / 3m3", "180deg / 90deg", "6m / 2", "6m2 / 2", "180deg / 2", "6 / 2", "1m * 1mm", "2.5cm * 4cm", "5m * 0", "0 * 5m",
       "-3m", "+3m", "-(3m)", "-(-3m)", "-2m ^ 2", "1m + 2m * 3", "(1m + 2m) * 3", "1m * 2 + 3m", "6m / 2 / 3", "6m / (2 * 3)", "2 * 3m * 4", "(2m + 1m) * (1m + 1m)", "2m*3m", "  2m  *  3m  ", "(((1m)))",
       "1m + 2", "2 + 1m", "1m - 2", "1m + 1m2", "1m2 + 1m3", "90deg + 1", "90deg + 1m", "1m - 1deg", "1m2 - 1m", "2m * 2m * 2m * 2m", "2m2 * 2m2", "2m2 * 2m2", "2m3 * 2m", "2m3 * 2m3", "90deg * 90deg", "90deg * 1m", "1m * 90deg", "90deg * 1m2", "1m / 2m2", "1m / 2m3", "1m2 / 2m3", "1m / 90deg", "90deg / 1m", "1m2 / 90deg", "1 / 1m", "1 / 1m2", "1m3 / 1m3 * 2m", "6m / 0", "6 / 0", "6 / 0m", "6m / 0m", "0 / 0", "1m / (2m - 2m)", "6m3 / 2m2 / 3m", "1 +", "1 + + 2", "* 3", "3 * * 3", "1 2", "(1 + 2", "1 + 2)", "()", "(", ")", "", "   ", "+", "1 +* 2", "1m +", "2m *",
       "\"a\" * 2", "2 * \"a\"", "\"a\" / 2", "2 / \"a\"", "\"a\" + 1", "1 + \"a\"", "\"a\" - 1", "1 - \"a\"", "-\"a\"", "+\"a\"", "true * 2", "2 * true", "true + 1", "1 + true", "true / 1", "1 / true", "-true", "-(1 < 2)",
       "3 = 3 = 3", "1 < 2 + 3", "1 + 2 < 4", "2 * 3 = 6", "2m * 3 = 6m", "6 = 2 * 3", "1m + 1m = 2m", "1m + 2 = 3m")
     + EV("u=u", "u * 2", "2 * u", "u + 1", "1 + u", "u - 1", "1 - u", "u / 1", "1 / u", "-u", "+u", "u ^ 2", "2 ^ u")
     + EV("w=L:2;a=A:6", "a / w", "w * w", "a + w * w", "a / w / w", "w * a", "a * a", "a - w * 3m", "w + a")),
]
