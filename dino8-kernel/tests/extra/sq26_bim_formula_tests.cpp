// SQ26 bim: the exp and sqrt functions of the parameter-formula engine (include/dino8/kernel/sq15_bim_formula.h, src/sq15_bim_formula.cpp):
// D8-REVIT-CENSUS-1264 (exp) and D8-REVIT-CENSUS-1261 (sqrt). Oracles are elementary mathematics worked by hand: e^0 = 1, e^1 = 2.718281828459045,
// e^-1 = 0.36787944117144233, e^2 = 7.38905609893065, e^3 = 20.085536923187668, e^0.5 = 1.6487212707001282, e^709 = 8.218407461554972e307 (the largest
// argument below the double overflow near 709.78), exp(ln 5) = 5; sqrt(144) = 12, sqrt(2) = 1.4142135623730951, sqrt(0.25) = 0.5, sqrt of 25 m2 = 5 m, sqrt(1e300) = 1e150.
#include <cmath>
#include <map>
#include <string>

#include "dino8/kernel/sq15_bim_formula.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::sq15;
using Vars = std::map<std::string, Value>;

bool Near(double a, double b, double rel = 1e-14) { return std::fabs(a - b) <= rel * std::fabs(b); }
// true when the formula gives a number of dimension `d` equal to `want` (relative tolerance, exact zero allowed)
bool Is(const std::string& f, double want, Dim d = Dim::Number, double rel = 1e-14, const Vars& v = {}) {
  const EvalResult r = Evaluate(f, v);
  if (!r.ok || r.value.kind != Value::Kind::Number || r.value.dim != d) return false;
  return want == 0.0 ? r.value.num == 0.0 : Near(r.value.num, want, rel);
}
bool Refused(const std::string& f, const Vars& v = {}) { return !Evaluate(f, v).ok; }
}  // namespace

// D8-REVIT-CENSUS-1264: "exp(x), the exponential e^x of a plain number, in formulas; an argument with a dimension, a missing or non-numeric argument and a result
// that overflows are refused; the result is a plain number."
D8_EXTRA_TEST(Sq26FormulaExpExponential) {
  d8test::Check(Is("exp(0)", 1.0) && Is("exp(1)", 2.718281828459045) && Is("exp(-1)", 0.36787944117144233) && Is("exp(2)", 7.38905609893065) && Is("exp(0.5)", 1.6487212707001282), "exp: e^0 = 1, e^1, e^-1, e^2 and e^0.5");
  d8test::Check(Is("exp(ln(5))", 5.0, Dim::Number, 1e-14) && Is("ln(exp(3))", 3.0, Dim::Number, 1e-14), "exp: exp(ln 5) = 5 and ln(exp 3) = 3");
  Vars v;
  v["x"] = Value::Num(3.0);
  d8test::Check(Is("exp(x)", 20.085536923187668, Dim::Number, 1e-14, v) && Is("EXP(x)", 20.085536923187668, Dim::Number, 1e-14, v) && Is("Exp(1)", 2.718281828459045), "exp: a variable argument, and the name is not case sensitive");
  d8test::Check(Is("exp(1) + 1", 3.718281828459045) && Is("2 * exp(1)", 5.43656365691809) && Is("exp(1 + 1)", 7.38905609893065) && Is("exp(2 * 0.5)", 2.718281828459045), "exp: it works inside an expression and an argument expression is evaluated first");
  d8test::Check(Is("exp(709)", 8.218407461554972e307, Dim::Number, 1e-13) && Is("exp(-1000)", 0.0), "exp: e^709 is finite, e^-1000 underflows to 0");
  d8test::Check(Refused("exp(710)") && Refused("exp(1000)"), "exp refused: an overflowing result (710, 1000)");
  d8test::Check(Refused("exp(2m)") && Refused("exp(4m2)") && Refused("exp(1m3)") && Refused("exp(90deg)"), "exp refused: an argument with a length, area, volume or angle");
  d8test::Check(Refused("exp()") && Refused("exp(1, 2)") && Refused("exp(\"a\")") && Refused("exp(true)") && Refused("exp(y)", v) && Refused("exp(isundefined(1))"), "exp refused: no argument, two arguments, a text, a boolean, an unknown name");
  d8test::Check(Evaluate("exp()", {}).error == "wrong number of arguments for exp" && Evaluate("exp(2m)", {}).error == "a plain number is required" && Evaluate("exp(710)", {}).error == "result is not a finite number", "exp: each refusal says why");
  d8test::Check(Refused("exp(1) + 1m") && Is("exp(0) * 3m", 3.0, Dim::Length), "exp: the result is a plain number (it cannot be added to a length, but it scales one)");
  Vars u;
  u["x"] = Value::Undef();
  d8test::Check(Refused("exp(x)", u), "exp refused: an undefined value");
}

// D8-REVIT-CENSUS-1261: "sqrt(x), the square root in formulas: a plain number gives a plain number, an area gives a length; a negative argument, a length or volume or
// angle argument and a wrong argument count are refused."
D8_EXTRA_TEST(Sq26FormulaSqrtSquareRoot) {
  d8test::Check(Is("sqrt(144)", 12.0) && Is("sqrt(0)", 0.0) && Is("sqrt(1)", 1.0) && Is("sqrt(2)", 1.4142135623730951) && Is("sqrt(0.25)", 0.5) && Is("sqrt(16)", 4.0), "sqrt: 12, 0, 1, 1.41421356, 0.5, 4 of plain numbers");
  d8test::Check(Is("sqrt(25m2)", 5.0, Dim::Length) && Is("sqrt(0.0001m2)", 0.01, Dim::Length) && Is("sqrt(0m2)", 0.0, Dim::Length), "sqrt: an area gives a length (25 m2 -> 5 m, 1e-4 m2 -> 0.01 m, 0 -> 0 m)");
  d8test::Check(Is("sqrt(1e300)", 1e150) && Is("sqrt(1e-300)", 1e-150), "sqrt: very large and very small numbers");
  d8test::Check(Is("sqrt(sqrt(16))", 2.0) && Is("SQRT(9)", 3.0) && Is("Sqrt(9) + 1", 4.0) && Is("sqrt(9) * 2m", 6.0, Dim::Length), "sqrt: nesting, name case, and the result as a plain number in an expression");
  Vars v;
  v["w"] = Value::Num(3.0, Dim::Length);
  v["n"] = Value::Num(49.0);
  d8test::Check(Is("sqrt(w * w)", 3.0, Dim::Length, 1e-14, v) && Is("sqrt(n)", 7.0, Dim::Number, 1e-14, v) && Is("sqrt(n + 15)", 8.0, Dim::Number, 1e-14, v), "sqrt: Length x Length is an area whose root is the length again (3 m); variable and expression arguments");
  d8test::Check(Refused("sqrt(-1)") && Refused("sqrt(-0.0001)") && Refused("sqrt(-4m2)"), "sqrt refused: negative numbers and negative areas");
  d8test::Check(Refused("sqrt(4m)") && Refused("sqrt(8m3)") && Refused("sqrt(90deg)"), "sqrt refused: a length, a volume or an angle");
  d8test::Check(Refused("sqrt()") && Refused("sqrt(4, 9)") && Refused("sqrt(\"4\")") && Refused("sqrt(true)") && Refused("sqrt(zz)", v), "sqrt refused: no argument, two arguments, a text, a boolean, an unknown name");
  d8test::Check(Evaluate("sqrt(-1)", {}).error == "square root of a negative number" && Evaluate("sqrt(4m)", {}).error == "square root needs a number or an area" && Evaluate("sqrt()", {}).error == "wrong number of arguments for sqrt", "sqrt: each refusal says why");
  d8test::Check(Refused("sqrt(9) + 1m") && Refused("sqrt(9m2) + 1"), "sqrt: the dimension of the result is checked in sums (3 plus 1 m, 3 m plus 1)");
  Vars u;
  u["x"] = Value::Undef();
  d8test::Check(Refused("sqrt(x)", u), "sqrt refused: an undefined value");
}
