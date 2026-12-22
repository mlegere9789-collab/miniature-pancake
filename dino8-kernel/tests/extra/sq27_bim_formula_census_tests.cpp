// SQ27 bim: tests of the parameter-formula engine (include/dino8/kernel/sq15_bim_formula.h) for the Register rows D8-REVIT-CENSUS-1268 (cosine in formulas),
// D8-REVIT-CENSUS-1273 (the power operator) and D8-REVIT-CENSUS-1274 (size_lookup on a table). Expected values come from the definition of the functions (published
// values of cosine, the laws of exponents, elementary dimension analysis) and from the text of the CSV table itself; none is read from the code under test.
#include <cmath>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/sq15_bim_formula.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::sq15;
using Vars = std::map<std::string, Value>;

bool Near(double a, double b, double tol = 1e-12) { return std::fabs(a - b) <= tol; }
double N(const std::string& e, const Vars& v = {}, const Tables* t = nullptr) {
  const EvalResult r = Evaluate(e, v, t);
  return r.ok && r.value.kind == Value::Kind::Number ? r.value.num : std::nan("");
}
bool Refused(const std::string& e, const Vars& v = {}, const Tables* t = nullptr) { return !Evaluate(e, v, t).ok; }
Dim DimOf(const std::string& e, const Vars& v = {}) { return Evaluate(e, v).value.dim; }
const double kPi = 3.14159265358979323846;

// D8-REVIT-CENSUS-1268: "Dino 8 provides Formula Functions: cos, i.e. cosine in formulas." (statement made exact: cos(x) of a plain number in radians or of an angle, a Number)
// Clauses: (1) cos of a number is read in radians; (2) an angle written with a unit suffix or held in an angle parameter is converted first (60deg = pi/3); (3) the result is a
// plain Number; (4) names are not case sensitive; (5) the argument may be any expression or a parameter; (6) a length, an area or a text argument and a wrong argument count are refused.
// Values (standard table of cosines): cos 0 = 1, cos(pi/3) = 1/2, cos(pi/2) = 0, cos pi = -1, cos 2 pi = 1, cos 1 = 0.5403023058681398, cos 2 = -0.4161468365471424,
// cos 3 = -0.9899924966004454, cos(pi/4) = sqrt(1/2), cos(pi/6) = sqrt(3)/2; even function: cos(-x) = cos x; cos^2 + sin^2 = 1.
D8_EXTRA_TEST(Sq27FormulaCosine) {
  d8test::Check(Near(N("cos(0)"), 1.0, 0.0) && Near(N("cos(pi/3)"), 0.5, 1e-15) && Near(N("cos(pi/2)"), 0.0, 1e-15) && Near(N("cos(pi)"), -1.0, 1e-15) && Near(N("cos(2*pi)"), 1.0, 1e-15), "cos of 0, pi/3, pi/2, pi and 2 pi is 1, 1/2, 0, -1 and 1");
  d8test::Check(Near(N("cos(1)"), 0.5403023058681398) && Near(N("cos(2)"), -0.4161468365471424) && Near(N("cos(3)"), -0.9899924966004454) && Near(N("cos(0.5)"), 0.8775825618903728) && Near(N("cos(pi/4)"), std::sqrt(0.5), 1e-15) && Near(N("cos(pi/6)"), std::sqrt(3.0) / 2.0, 1e-15),
                "cos of plain numbers is in radians: cos 1 = 0.54030, cos 2 = -0.41615, cos 3 = -0.98999, cos 0.5 = 0.87758, cos(pi/4) = 0.70711, cos(pi/6) = 0.86603");
  d8test::Check(Near(N("cos(60deg)"), 0.5, 1e-15) && Near(N("cos(90deg)"), 0.0, 1e-15) && Near(N("cos(180deg)"), -1.0, 1e-15) && Near(N("cos(1rad)"), 0.5403023058681398) && Near(N("cos(45deg)"), std::sqrt(0.5), 1e-15) && Near(N("cos(-60deg)"), 0.5, 1e-15) && Near(N("cos(360deg)"), 1.0, 1e-15),
                "an angle with a unit: cos(60deg) = 1/2, cos(90deg) = 0, cos(180deg) = -1, cos(1rad) = 0.5403, cos(45deg) = 0.7071, cos(360deg) = 1");
  const Vars v = {{"a", Value::Num(kPi / 3.0, Dim::Angle)}, {"x", Value::Num(2.0)}, {"w", Value::Num(1.5, Dim::Length)}};
  d8test::Check(Near(N("cos(a)", v), 0.5, 1e-15) && Near(N("cos(x)", v), -0.4161468365471424) && Near(N("cos(x*x/4)", v), 0.5403023058681398) && Near(N("cos(a)*cos(a)+sin(a)*sin(a)", v), 1.0, 1e-15) && Near(N("2*cos(a)+1", v), 2.0, 1e-15),
                "cos of an angle parameter, of a number parameter and of an expression; cos^2 + sin^2 = 1; cos inside a larger formula");
  d8test::Check(Near(N("cos(-1)"), N("cos(1)"), 0.0) && Near(N("cos(-2.5)"), N("cos(2.5)"), 0.0) && Near(N("cos(1+2*pi)"), N("cos(1)"), 1e-12) && Near(N("COS(1)"), N("cos(1)"), 0.0) && Near(N("Cos(2)"), -0.4161468365471424), "cos is even, 2 pi periodic, and its name is not case sensitive");
  d8test::Check(DimOf("cos(60deg)") == Dim::Number && DimOf("cos(1)") == Dim::Number && DimOf("cos(a)", v) == Dim::Number && N("cos(0) + 1") == 2.0, "the result of cos is a plain Number");
  d8test::Check(Refused("cos(2m)") && Refused("cos(w)", v) && Refused("cos(4m2)") && Refused("cos(\"1\")") && Refused("cos()") && Refused("cos(1, 2)") && Refused("cos(1") && Refused("cos") && Refused("cos(true)") && Refused("cos(missing)"),
                "cos is refused for a length, an area, a text or a boolean, for no or two arguments, an unclosed bracket, a bare name and an unknown parameter");
}

// D8-REVIT-CENSUS-1273: "Dino 8 provides Formula Functions: x^y, i.e. power operator in formulas." (statement made exact: the ^ operator and pow)
// Clauses: (1) x^y is x to the power y for numbers; (2) ^ is right associative and binds tighter than a unary minus on its left (-2^2 = -4, 2^3^2 = 512) and than * and /;
// (3) a negative exponent gives the reciprocal; a fractional exponent a root; (4) a length to the power 2 is an area, to the power 3 a volume, to the power 1 itself; a number to any power is a number;
// (5) no real result is refused: a negative base with a fractional exponent, zero to a negative power; a length to a fractional or length power is refused; (6) pow(x, n) and power(x, n) are the same as x^n.
// Values: 2^10 = 1024, 2^0.5 = 1.4142135623730951, 2^-2 = 1/4, 9^0.5 = 3, 27^(1/3) = 3, (-2)^3 = -8, (-2)^2 = 4, 10^-3 = 0.001, 1.5^2 = 2.25, 5^0 = 1.
D8_EXTRA_TEST(Sq27FormulaPowerOperator) {
  d8test::Check(Near(N("2^10"), 1024.0, 0.0) && Near(N("2^0.5"), 1.4142135623730951, 1e-15) && Near(N("2^-2"), 0.25, 0.0) && Near(N("9^0.5"), 3.0, 1e-15) && Near(N("27^(1/3)"), 3.0, 1e-14) && Near(N("(-2)^3"), -8.0, 0.0) && Near(N("(-2)^2"), 4.0, 0.0) && Near(N("10^-3"), 0.001, 1e-18) &&
                    Near(N("1.5^2"), 2.25, 0.0) && Near(N("5^0"), 1.0, 0.0) && Near(N("0^3"), 0.0, 0.0) && Near(N("1^100"), 1.0, 0.0) && Near(N("(-1)^7"), -1.0, 0.0) && Near(N("(-1)^8"), 1.0, 0.0),
                "x^y on numbers: 2^10 = 1024, 2^0.5, 2^-2 = 0.25, 9^0.5 = 3, 27^(1/3) = 3, (-2)^3 = -8, (-2)^2 = 4, 10^-3, 1.5^2 = 2.25, 5^0 = 1, 0^3 = 0, powers of -1");
  d8test::Check(Near(N("2^3^2"), 512.0, 0.0) && Near(N("-2^2"), -4.0, 0.0) && Near(N("2*3^2"), 18.0, 0.0) && Near(N("12/2^2"), 3.0, 0.0) && Near(N("2^2*3"), 12.0, 0.0) && Near(N("(2^3)^2"), 64.0, 0.0) && Near(N("2^(3^2)"), 512.0, 0.0) && Near(N("1+2^2"), 5.0, 0.0) && Near(N("-3^2+10"), 1.0, 0.0) && Near(N("2^-1^2"), 0.5, 0.0),
                "precedence: 2^3^2 = 512 (right associative), -2^2 = -4, 2*3^2 = 18, 12/2^2 = 3, (2^3)^2 = 64, 2^2*3 = 12, 1+2^2 = 5, 2^-1^2 = 1/2");
  const Vars v = {{"w", Value::Num(3.0, Dim::Length)}, {"a", Value::Num(4.0, Dim::Area)}, {"n", Value::Num(2.0)}, {"x", Value::Num(9.0)}};
  d8test::Check(Near(N("w^2", v), 9.0, 1e-12) && DimOf("w^2", v) == Dim::Area && Near(N("w^3", v), 27.0, 1e-12) && DimOf("w^3", v) == Dim::Volume && Near(N("w^1", v), 3.0, 0.0) && DimOf("w^1", v) == Dim::Length && DimOf("a^1", v) == Dim::Area && Near(N("x^n", v), 81.0, 0.0) && DimOf("x^n", v) == Dim::Number &&
                    DimOf("n^0.5", v) == Dim::Number && Near(N("2m^2"), 4.0, 0.0) && DimOf("2m^2") == Dim::Area && DimOf("(2m)^2") == Dim::Area && Near(N("(2m)^3"), 8.0, 0.0) && DimOf("(2m)^3") == Dim::Volume,
                "dimensions: a length squared is an area, cubed a volume, to the power 1 unchanged; a number to any power stays a number; (2m)^2 is 4 m2 and (2m)^3 is 8 m3");
  d8test::Check(Refused("(-8)^(1/3)") && Refused("(-2)^0.5") && Refused("0^-1") && Refused("w^0.5", v) && Refused("w^w", v) && Refused("w^n^2", v) && Refused("a^2", v) && Refused("w^-1", v) && Refused("2^") && Refused("^2") && Refused("2^^2") && Refused("2^\"a\"") && Refused("true^2"),
                "refused: a negative base with a fractional exponent, zero to a negative power, a length to a fractional, negative or length power, an area squared, missing operands, a text or boolean");
  d8test::Check(Near(N("pow(2, 10)"), 1024.0, 0.0) && Near(N("power(2, 0.5)"), 1.4142135623730951, 1e-15) && Near(N("pow(w, 2)", v), 9.0, 1e-12) && DimOf("pow(w, 2)", v) == Dim::Area && Near(N("POW(3, 3)"), 27.0, 1e-13) && Near(N("pow(2, 3)"), N("2^3"), 0.0) && Near(N("power(10, -3)"), 0.001, 1e-18) && Refused("pow(2)") && Refused("pow(2, 3, 4)") && Refused("pow(2, 1m)"),
                "pow(x, n) and power(x, n) agree with x^n, keep the dimension rules and the name is not case sensitive; one or three arguments and a length exponent are refused");
}

// D8-REVIT-CENSUS-1274: "Dino 8 provides Formula Functions: size_lookup, which reads values from a lookup table." (statement made exact: size_lookup(table, column, fallback, keys...))
// Clauses: (1) the table is CSV text, the first line holds the column names; rows are matched on the first columns, one key per column in order; (2) the first matching row
// answers with the value of the named result column (a number when the cell is a number, else text); (3) when no row matches the fallback is the result; (4) a number key
// matches numerically (within 1e-9 relative), a text key exactly; (5) an unknown table or result column, no keys, or more keys than columns is refused; (6) quoted CSV fields may contain commas.
// The table below is the whole oracle: size 100 -> width 100 height 50, size 150 -> 150 x 75, the two rows for size 200 give the first (200 x 100), and "A, big" is one text key.
D8_EXTRA_TEST(Sq27FormulaSizeLookup) {
  LookupTable t;
  std::string err;
  const bool parsed = LookupTable::ParseCsv("size,kind,width,height,note\n100,A,100,50,small\n150,A,150,75,\"mid, large\"\n200,A,200,100,first\n200,B,210,105,second\n250,\"A, big\",250,125,wide\n", t, err);
  d8test::Check(parsed && t.columns.size() == 5 && t.rows.size() == 5 && t.columns[2] == "width" && t.rows[1][4] == "mid, large" && t.rows[4][1] == "A, big", "the CSV text gives 5 columns and 5 rows; quoted fields keep their commas");
  Tables tables;
  tables["ducts"] = t;
  d8test::Check(Near(N("size_lookup(\"ducts\", \"width\", -1, 100)", {}, &tables), 100.0, 0.0) && Near(N("size_lookup(\"ducts\", \"height\", -1, 100)", {}, &tables), 50.0, 0.0) && Near(N("size_lookup(\"ducts\", \"height\", -1, 150)", {}, &tables), 75.0, 0.0) && Near(N("size_lookup(\"ducts\", \"width\", -1, 250)", {}, &tables), 250.0, 0.0),
                "one key: size 100 gives width 100 and height 50, size 150 gives height 75, size 250 gives width 250");
  d8test::Check(Near(N("size_lookup(\"ducts\", \"height\", -1, 200)", {}, &tables), 100.0, 0.0) && Near(N("size_lookup(\"ducts\", \"height\", -1, 200, \"A\")", {}, &tables), 100.0, 0.0) && Near(N("size_lookup(\"ducts\", \"height\", -1, 200, \"B\")", {}, &tables), 105.0, 0.0) && Near(N("size_lookup(\"ducts\", \"width\", -1, 200, \"B\")", {}, &tables), 210.0, 0.0) &&
                    Near(N("size_lookup(\"ducts\", \"height\", -1, 250, \"A, big\")", {}, &tables), 125.0, 0.0),
                "two keys: size 200 alone takes the first row (height 100), with kind B the second (height 105, width 210); the key \"A, big\" is one text");
  d8test::Check(Near(N("size_lookup(\"ducts\", \"height\", -1, 120)", {}, &tables), -1.0, 0.0) && Near(N("size_lookup(\"ducts\", \"height\", 7.5, 120)", {}, &tables), 7.5, 0.0) && Near(N("size_lookup(\"ducts\", \"height\", -1, 150, \"B\")", {}, &tables), -1.0, 0.0) && Near(N("size_lookup(\"ducts\", \"height\", 0, 99.99)", {}, &tables), 0.0, 0.0) &&
                    Near(N("size_lookup(\"ducts\", \"height\", -1, 150.0000000001)", {}, &tables), 75.0, 0.0) && Near(N("size_lookup(\"ducts\", \"height\", -1, 150.001)", {}, &tables), -1.0, 0.0),
                "no matching row gives the fallback (-1 or 7.5 or 0); a key within 1e-9 of 150 matches, one 1e-3 away does not");
  const EvalResult note = Evaluate("size_lookup(\"ducts\", \"note\", \"none\", 150)", {}, &tables), none = Evaluate("size_lookup(\"ducts\", \"note\", \"none\", 175)", {}, &tables);
  d8test::Check(note.ok && note.value.kind == Value::Kind::Text && note.value.text == "mid, large" && none.ok && none.value.kind == Value::Kind::Text && none.value.text == "none", "a text cell comes back as text (\"mid, large\"), a text fallback is returned when nothing matches");
  const Vars v = {{"s", Value::Num(100.0)}, {"k", Value::Txt("B")}};
  d8test::Check(Near(N("size_lookup(\"ducts\", \"height\", -1, s*2, k)", v, &tables), 105.0, 0.0) && Near(N("size_lookup(\"ducts\", \"height\", -1, s, \"A\") * 2", v, &tables), 100.0, 0.0),
                "the keys may be expressions and parameters: 2 s with kind k = B gives 105; the result takes part in arithmetic");
  d8test::Check(Refused("size_lookup(\"nope\", \"height\", -1, 100)", {}, &tables) && Refused("size_lookup(\"ducts\", \"nope\", -1, 100)", {}, &tables) && Refused("size_lookup(\"ducts\", \"height\", -1)", {}, &tables) && Refused("size_lookup(\"ducts\", \"height\", -1, 1, 2, 3, 4, 5, 6)", {}, &tables) && Refused("size_lookup(\"ducts\", \"height\", -1, 100)") && Refused("size_lookup(\"ducts\", \"height\")", {}, &tables),
                "refused: an unknown table, an unknown result column, no keys, more keys than the 5 columns, no tables at all, too few arguments");
  d8test::Check(Near(N("size_lookup(\"ducts\", \"height\", -1, 100, \"A\", 100, 50, \"small\")", {}, &tables), 50.0, 0.0) && Near(N("size_lookup(\"ducts\", \"height\", -1, 100, \"A\", 100, 51)", {}, &tables), -1.0, 0.0), "up to as many keys as columns: all five keys of row 1 find it, a wrong fourth key finds nothing");
  LookupTable bad;
  d8test::Check(!LookupTable::ParseCsv("", bad, err) || bad.rows.empty(), "an empty CSV text has no rows");
}

}  // namespace
