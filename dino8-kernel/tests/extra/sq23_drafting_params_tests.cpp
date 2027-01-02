// SQ23 drafting: formulas in parameters (cad2d_sq23_params.h). Row D8-AUTOCAD-CONSTR-0060: "formulas as expressions in dimensional constraint parameters and in user
// variables (functions such as square root, parentheses, operator precedence, PI, references to other parameters), all visible in the Parameters Manager".
// Oracle: arithmetic. The usual precedence of school mathematics (a power before a product before a sum; the unary minus after the power: -2^2 = -4; 2^3^2 = 2^9 = 512;
// 10 - 4 - 3 = 3 and 100 / 10 / 5 = 2 from left to right), and the worked example Length 10, Width 4, Area = Length * Width = 40, Radius = sqrt(Area / PI) = sqrt(12.7324)
// = 3.56825; Width 9 gives Area 90 and Radius sqrt(28.6479) = 5.35237. All values below are worked out by hand in the comments.
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_sq23_params.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::cad2d::sq23;

bool Near(double a, double b, double t = 1e-12) { return std::fabs(a - b) <= t; }
// The value of a formula without parameters, or NaN when it is refused.
double F(const std::string& f) {
  const EvalResult r = EvaluateFormula(f, {});
  return r.ok ? r.value : std::nan("");
}
bool Refused(const std::string& f) { return !EvaluateFormula(f, {}).ok; }

D8_EXTRA_TEST(Sq23FormulaOperatorsFunctionsAndPrecedence) {
  // Sums and products: 2 + 3 * 4 = 14; (2 + 3) * 4 = 20; 10 - 4 - 3 = 3 (not 9); 100 / 10 / 5 = 2 (not 50); 2 * 3 + 4 * 5 = 26.
  d8test::Check(Near(F("2+3*4"), 14) && Near(F("(2+3)*4"), 20) && Near(F("10-4-3"), 3) && Near(F("100/10/5"), 2) && Near(F("2*3+4*5"), 26), "precedence of + - * / and left to right");
  // Powers: 2^10 = 1024; 2^3^2 = 512 (right to left, not 64); -2^2 = -4; (-2)^2 = 4; 2^-1 = 0.5; 3 * 2^2 = 12; 2^2*3 = 12.
  d8test::Check(Near(F("2^10"), 1024) && Near(F("2^3^2"), 512) && Near(F("-2^2"), -4) && Near(F("(-2)^2"), 4) && Near(F("2^-1"), 0.5) && Near(F("3*2^2"), 12) && Near(F("2^2*3"), 12), "powers: 2^3^2 = 512, -2^2 = -4, (-2)^2 = 4, 2^-1 = 0.5");
  // Unary signs: 3 * -2 = -6; 5 - -2 = 7; +4 = 4; - -4 = 4.
  d8test::Check(Near(F("3*-2"), -6) && Near(F("5--2"), 7) && Near(F("+4"), 4) && Near(F("--4"), 4) && Near(F("5 - - 2"), 7), "unary minus and plus");
  // Numbers: 1.5 + .5 = 2; 2e3 = 2000; 1.5e-2 = 0.015; spaces anywhere.
  d8test::Check(Near(F("1.5+.5"), 2) && Near(F("2e3"), 2000) && Near(F("1.5e-2"), 0.015) && Near(F("  7 *  ( 1 + 1 ) "), 14), "decimals, exponents and spaces");
  // PI in any case: 2 PI 3 = 18.84955592153876; PI/PI = 1.
  d8test::Check(Near(F("2*PI*3"), 18.84955592153876) && Near(F("pi/Pi"), 1) && Near(F("PI"), 3.141592653589793, 1e-15), "PI in any case is 3.14159...");
  // Functions: sqrt(16) = 4; sqrt(2) * 3 = 4.2426...; abs(-9) = 9; sqrt(abs(-9)) = 3; floor(2.7) = 2; ceil(2.1) = 3; round(2.5) = 3 and round(2.4) = 2; min(2,5) = 2; max(2,5) = 5; pow(2,10) = 1024.
  d8test::Check(Near(F("sqrt(16)"), 4) && Near(F("SQRT(2)*3"), 4.242640687119286) && Near(F("abs(-9)"), 9) && Near(F("sqrt(abs(-9))"), 3), "sqrt and abs, in any case and nested");
  d8test::Check(Near(F("floor(2.7)"), 2) && Near(F("ceil(2.1)"), 3) && Near(F("round(2.4)"), 2) && Near(F("round(2.6)"), 3) && Near(F("floor(-2.1)"), -3) && Near(F("ceil(-2.9)"), -2), "floor, ceil and round");
  d8test::Check(Near(F("min(2,5)"), 2) && Near(F("max(2,5)"), 5) && Near(F("min(5,2)"), 2) && Near(F("max(-1,-3)"), -1) && Near(F("pow(2,10)"), 1024) && Near(F("pow(9,0.5)"), 3) && Near(F("max(1+1, 2*3)"), 6), "min, max and pow with two values");
  // Brackets: ((2+3)*(4-1))^2 = 225.
  d8test::Check(Near(F("((2+3)*(4-1))^2"), 225), "nested brackets");
  // Refusals: division by zero, a negative square root, an unknown name, an unknown function, a function without brackets, bad syntax, empty.
  d8test::Check(Refused("1/0") && Refused("5/(2-2)") && Refused("sqrt(-1)") && Refused("0^-1") && Refused("(-8)^0.5"), "division by 0, sqrt of a negative, 0^-1 and (-8)^0.5 are refused");
  d8test::Check(Refused("foo+1") && Refused("sin(1)") && Refused("sqrt") && Refused("sqrt 4") && Refused("min(1)") && Refused("pow(2)"), "an unknown name or function, sqrt without brackets and min(1) are refused");
  d8test::Check(Refused("6/") && Refused("6*") && Refused("6/*2") && Refused("6/ ") && Refused("2^") && Refused("-") && Refused("2*(3+)"), "a missing divisor, factor, exponent or operand is refused");
  d8test::Check(Refused("") && Refused("   ") && Refused("2+") && Refused("(2") && Refused("2)") && Refused("2 3") && Refused("*3") && Refused("2**3") && Refused("2+*3") && Refused("1,2") && Refused("3 $ 4"), "empty text, a missing operand, a bracket missing, two numbers in a row, a stray operator are refused");
  d8test::Check(Refused("1e999") && Refused("10^400"), "a result that is not a finite number is refused");
  // References: with a table of values, names in any case.
  std::map<std::string, double> v{{"length", 10}, {"width", 4}};
  std::set<std::string> used;
  const EvalResult r = EvaluateFormula("Length*WIDTH + 1", v, &used);
  d8test::Check(r.ok && Near(r.value, 41) && used == std::set<std::string>({"length", "width"}), "names are read in any case: 10 * 4 + 1 = 41, using length and width");
  d8test::Check(!EvaluateFormula("length*depth", v).ok, "a name that is not in the table is refused");
}

D8_EXTRA_TEST(Sq23ParametersReferToEachOtherAndUpdate) {
  ParamTable t;
  std::string err;
  // The worked example: dimensional Length 10 and Width 4, user variable Area = Length * Width, dimensional Radius = sqrt(Area / PI).
  d8test::Check(t.Set("Length", "10", ParamKind::Dimensional) && t.Set("Width", "4", ParamKind::Dimensional) && t.Set("Area", "Length*Width", ParamKind::User) && t.Set("Radius", "sqrt(Area/PI)", ParamKind::Dimensional),
                "four parameters are set");
  double x = 0;
  d8test::Check(t.Value("Area", x) && Near(x, 40) && t.Value("Radius", x) && Near(x, 3.5682482323055424), "Area = 40, Radius = sqrt(40 / PI) = 3.56825");
  // Changing Width to 9 updates Area to 90 and Radius to sqrt(90 / PI) = 5.35237.
  d8test::Check(t.Set("Width", "9") && t.Value("Area", x) && Near(x, 90) && t.Value("Radius", x) && Near(x, 5.352372348458314), "Width 9: Area 90, Radius 5.35237");
  // A formula in a constraint parameter that refers to a user variable and the other way round: Width = Area / Length would be a loop, d1 = Length / 2 is not.
  d8test::Check(t.Set("d1", "Length/2", ParamKind::Dimensional) && t.Value("d1", x) && Near(x, 5), "d1 = Length / 2 = 5");
  d8test::Check(t.Set("Length", "20") && t.Value("d1", x) && Near(x, 10) && t.Value("Area", x) && Near(x, 180) && t.Value("Radius", x) && Near(x, std::sqrt(180 / 3.141592653589793), 1e-12), "Length 20 updates d1 = 10, Area = 180 and the Radius through both");
  // Names are not case sensitive: a formula written with LENGTH finds length; setting 'WIDTH' changes the same parameter.
  d8test::Check(!t.Value("Nothing", x) && !t.Has("Nothing") && !t.Has("") && !t.Value("", x), "a parameter that does not exist has no value");
  d8test::Check(t.Has("LENGTH") && t.Has("area") && t.Set("WIDTH", "1") && t.Size() == 5 && t.Value("area", x) && Near(x, 20), "names in any case are the same parameters: Width 1 gives Area 20");
  // The manager lists every parameter in creation order with its formula as written, its value and its kind.
  const std::vector<ParamRow> rows = t.Rows();
  d8test::Check(rows.size() == 5 && rows[0].name == "Length" && rows[0].formula == "20" && rows[0].kind == ParamKind::Dimensional && Near(rows[0].value, 20), "row 0: Length = 20 (dimensional)");
  d8test::Check(rows[1].name == "Width" && rows[1].formula == "1" && rows[1].kind == ParamKind::Dimensional, "row 1: Width, the formula as last written, still dimensional (the name was written in capitals the second time)");
  d8test::Check(rows[2].name == "Area" && rows[2].formula == "Length*Width" && rows[2].kind == ParamKind::User && Near(rows[2].value, 20), "row 2: Area = Length*Width (user), 20");
  d8test::Check(rows[3].name == "Radius" && rows[3].formula == "sqrt(Area/PI)" && rows[3].kind == ParamKind::Dimensional && Near(rows[3].value, std::sqrt(20 / 3.141592653589793), 1e-12), "row 3: Radius = sqrt(Area/PI)");
  d8test::Check(rows[4].name == "d1" && rows[4].formula == "Length/2" && Near(rows[4].value, 10), "row 4: d1 = Length/2, 10");
  // Refusals change nothing: a loop, an unknown name, a division by zero in a dependent, a syntax error, a bad name.
  const std::vector<ParamRow> before = t.Rows();
  auto same = [&]() {
    const std::vector<ParamRow> now = t.Rows();
    if (now.size() != before.size()) return false;
    for (size_t i = 0; i < now.size(); ++i)
      if (now[i].name != before[i].name || now[i].formula != before[i].formula || now[i].value != before[i].value || now[i].kind != before[i].kind) return false;
    return true;
  };
  d8test::Check(!t.Set("Length", "Radius*2", ParamKind::User, &err) && !err.empty() && same(), "Length = Radius*2 would be a loop through Area and Radius: refused, nothing changed");
  d8test::Check(!t.Set("Area", "Area+1") && same(), "a parameter that uses itself is refused");
  d8test::Check(!t.Set("Depth", "Height*2") && same() && !t.Has("Depth"), "an unknown name in the formula is refused and the parameter is not created");
  d8test::Check(t.Set("Ratio", "10/Width") && t.Value("Ratio", x) && Near(x, 10), "Ratio = 10 / Width = 10");
  d8test::Check(!t.Set("Width", "0") && t.Value("Width", x) && Near(x, 1) && t.Value("Ratio", x) && Near(x, 10), "Width = 0 would divide Ratio by zero: refused, Width stays 1 and Ratio 10");
  d8test::Check(!t.Set("Width", "2+") && !t.Set("Width", "") && t.Value("Width", x) && Near(x, 1), "a formula with a syntax error or an empty one is refused");
  d8test::Check(!t.Set("", "1") && !t.Set("1a", "1") && !t.Set("a b", "1") && !t.Set("PI", "3") && !t.Set("pi", "3") && !t.Set("sqrt", "3") && !t.Set("Max", "3") && !t.Set("a-b", "1") && !t.Has("sqrt"), "an empty name, one that starts with a digit, with a space or a minus, PI and function names are refused");
  d8test::Check(t.Set("_x1", "2") && t.Set("x_2", "_x1^2") && t.Value("x_2", x) && Near(x, 4), "underscores and digits are fine in names: _x1 = 2, x_2 = _x1^2 = 4");
  // A chain written in the other order than it is evaluated: C refers to B which refers to A; A changed last.
  ParamTable c;
  d8test::Check(c.Set("A", "1") && c.Set("B", "A+1") && c.Set("C", "B*10") && c.Set("A", "5") && c.Value("C", x) && Near(x, 60), "A 5: B = 6, C = 60");
  // The same parameter set to a formula that refers to one defined later is refused (it does not exist yet).
  ParamTable d;
  d8test::Check(!d.Set("P", "Q+1") && d.Size() == 0, "a name that is not defined yet cannot be used");
  // Removal: a parameter another one uses stays; after the user is removed it can go.
  ParamTable e;
  e.Set("W", "3");
  e.Set("H", "W*2");
  d8test::Check(!e.Remove("W") && e.Has("W") && !e.Remove("nothing") && e.Remove("H") && e.Remove("w") && e.Size() == 0, "W is used by H and stays; H goes, then W");
  // A formula changed to one that no longer needs another parameter frees it.
  ParamTable f;
  f.Set("W", "3");
  f.Set("H", "W*2");
  f.Set("H", "7");
  d8test::Check(f.Remove("W") && f.Value("H", x) && Near(x, 7), "H = 7 no longer uses W: W can be removed");
  // A parameter keeps its kind when changed, whatever kind is passed the second time.
  ParamTable k;
  k.Set("a", "1", ParamKind::Dimensional);
  k.Set("a", "2", ParamKind::User);
  d8test::Check(k.Rows()[0].kind == ParamKind::Dimensional && Near(k.Rows()[0].value, 2), "a changed parameter keeps its kind");
  // Dependents of a changed parameter that depend on it twice, and a diamond: D = B + C, B = A * 2, C = A * 3: A = 1 gives 5, A = 2 gives 10.
  ParamTable g;
  g.Set("A", "1");
  g.Set("B", "A*2");
  g.Set("C", "A*3");
  g.Set("D", "B+C");
  d8test::Check(g.Value("D", x) && Near(x, 5) && g.Set("A", "2") && g.Value("D", x) && Near(x, 10), "a diamond of references: A = 1 gives D = 5, A = 2 gives D = 10");
  // A formula whose arithmetic fails only for some inputs: R = sqrt(A - 1): A = 5 gives 2; A = 0 is refused.
  ParamTable h;
  h.Set("A", "5");
  h.Set("R", "sqrt(A-1)");
  d8test::Check(h.Value("R", x) && Near(x, 2) && !h.Set("A", "0") && h.Value("A", x) && Near(x, 5) && h.Value("R", x) && Near(x, 2), "sqrt of a negative in a dependent refuses the change of A");
}

}  // namespace
