// Tests of the parameter-formula engine of include/dino8/kernel/sq15_bim_formula.h for the Register rows D8-REVIT-PARAM-0013, D8-REVIT-CENSUS-1260,
// D8-REVIT-PARAM-0033, D8-REVIT-PARAM-0010, D8-REVIT-PARAM-0015, D8-ARCHICAD-PROPS-0031 and D8-ARCHICAD-PROPS-0030. Expected values are
// elementary mathematics (precedence, identities such as sin(pi/6) = 1/2, the decimal rounding of a number with few digits), the RFC 4180 CSV
// grammar and the graph definition of a cycle; every number below was worked out by hand (or with a separate python line) before the test was run.
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/sq15_bim_formula.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::sq15;
using Vars = std::map<std::string, Value>;

constexpr double kPi = 3.14159265358979323846;
bool Near(double a, double b, double tol = 1e-12) { return std::fabs(a - b) <= tol; }

// The number a formula gives, or NaN when it is refused.
double N(const std::string& e, const Vars& v = {}, const Tables* t = nullptr) {
  const EvalResult r = Evaluate(e, v, t);
  return r.ok && r.value.kind == Value::Kind::Number ? r.value.num : std::nan("");
}
bool Refused(const std::string& e, const Vars& v = {}, const Tables* t = nullptr) { return !Evaluate(e, v, t).ok; }
// 1 true, 0 false, -1 refused or not a boolean.
int B(const std::string& e, const Vars& v = {}) {
  const EvalResult r = Evaluate(e, v);
  return r.ok && r.value.kind == Value::Kind::Bool ? (r.value.flag ? 1 : 0) : -1;
}
Dim DimOf(const std::string& e, const Vars& v = {}) { return Evaluate(e, v).value.dim; }

// D8-REVIT-PARAM-0013: "Compute family parameters with arithmetic, trigonometric, rounding and conditional functions."
// Clauses: (1) precedence and associativity: 2+3*4 = 14, (2+3)*4 = 20, 10-4-3 = 3, 100/10/5 = 2, -2^2 = -4, 2^3^2 = 2^9 = 512, 2^-1 = 1/2, 7/2 = 3.5;
// (2) parameters are read by name; (3) division by zero and unknown names are refused; (4) sin(pi/6) = cos(pi/3) = 1/2, tan(pi/4) = 1, 30deg is pi/6 radian,
// asin(1/2) = pi/6, acos(1/2) = pi/3, atan(1) = pi/4, asin and acos outside -1..1 are refused; (5) exp(0) = 1, exp(1) = e, ln(e^2) = 2, log10(1000) = 3,
// sqrt(144) = 12, abs(-3.5) = 3.5, sqrt(-1) and ln(0) are refused; (6) round(2.5) = 3 and round(-2.5) = -3 (half away from zero), roundup(2.1) = 3,
// roundup(-2.1) = -3, rounddown(2.9) = 2, rounddown(-2.9) = -2, round(3.14159, 2) = 3.14, roundup(3.141, 2) = 3.15, rounddown(3.149, 2) = 3.14,
// round(1234, -2) = 1200; (7) if(3>2, 10, 20) = 10, if(3<2, 10, 20) = 20, only the chosen branch is evaluated (if(1=1, 5, 1/0) = 5), and, or, not combine
// comparisons; (8) a missing argument or too many arguments is refused.
D8_EXTRA_TEST(Sq15FormulaArithmeticTrigRoundingConditional) {
  d8test::Check(N("2+3*4") == 14.0 && N("(2+3)*4") == 20.0 && N("10-4-3") == 3.0 && N("100/10/5") == 2.0 && N("7/2") == 3.5, "formula: precedence and left associativity");
  d8test::Check(N("-2^2") == -4.0 && N("2^3^2") == 512.0 && N("2^-1") == 0.5 && N("-(3-5)") == 2.0 && N("+4") == 4.0 && N("2*-3") == -6.0, "formula: power binds tighter than minus, power is right associative");
  const Vars v = {{"width", Value::Num(6.0)}, {"n", Value::Num(4.0)}};
  d8test::Check(N("width/n+1", v) == 2.5 && N("width*width", v) == 36.0, "formula: parameters are read by name");
  d8test::Check(Refused("1/(2-2)") && Refused("width/0", v) && Refused("missing+1", v) && Refused("2+") && Refused("(1+2") && Refused("1 2") && Refused("3 $ 4"), "formula: division by zero, unknown names and malformed text are refused");
  d8test::Check(Near(N("sin(pi/6)"), 0.5, 1e-15) && Near(N("cos(pi/3)"), 0.5, 1e-15) && Near(N("tan(pi/4)"), 1.0, 1e-15) && Near(N("sin(30deg)"), 0.5, 1e-15) && Near(N("cos(0)"), 1.0, 0.0) && Near(N("sin(pi/2)"), 1.0, 0.0), "formula: sine, cosine and tangent at the standard angles");
  d8test::Check(Near(N("asin(0.5)"), 0.5235987755982988, 1e-14) && Near(N("acos(0.5)"), 1.0471975511965979, 1e-14) && Near(N("atan(1)"), kPi / 4, 1e-14) && Near(N("asin(1)"), kPi / 2, 1e-14) && Near(N("acos(-1)"), kPi, 1e-14), "formula: inverse trigonometric functions");
  d8test::Check(Refused("asin(2)") && Refused("acos(-1.5)") && Refused("sin(1m)") && DimOf("asin(0.5)") == Dim::Angle && DimOf("sin(30deg)") == Dim::Number, "formula: inverse functions outside -1..1 refused; a length is not an angle");
  d8test::Check(N("exp(0)") == 1.0 && Near(N("exp(1)"), 2.718281828459045, 1e-15) && Near(N("ln(exp(2))"), 2.0, 1e-15) && Near(N("log(1000)"), 3.0, 1e-12) && N("sqrt(144)") == 12.0 && N("abs(-3.5)") == 3.5 && N("abs(2)") == 2.0, "formula: exp, ln, log10, sqrt, abs");
  d8test::Check(Refused("sqrt(-1)") && Refused("ln(0)") && Refused("log(-1)") && Refused("exp(1000)"), "formula: domain errors are refused");
  d8test::Check(N("round(2.5)") == 3.0 && N("round(-2.5)") == -3.0 && N("round(2.4)") == 2.0 && N("roundup(2.1)") == 3.0 && N("roundup(-2.1)") == -3.0 && N("roundup(2)") == 2.0 && N("rounddown(2.9)") == 2.0 && N("rounddown(-2.9)") == -2.0, "formula: rounding to whole numbers, half and up away from zero, down towards zero");
  d8test::Check(Near(N("round(3.14159, 2)"), 3.14) && Near(N("roundup(3.141, 2)"), 3.15) && Near(N("rounddown(3.149, 2)"), 3.14) && N("round(1234, -2)") == 1200.0 && Near(N("round(-3.14159, 3)"), -3.142), "formula: rounding to decimals");
  d8test::Check(N("if(3>2, 10, 20)") == 10.0 && N("if(3<2, 10, 20)") == 20.0 && N("if(1=1, 5, 1/0)") == 5.0 && N("if(1=2, 1/0, 5)") == 5.0 && Refused("if(1, 2, 3)") && Refused("if(1<2, 5)"), "formula: if picks one branch and evaluates only that branch");
  d8test::Check(N("if(and(2>1, 3>2), 1, 0)") == 1.0 && N("if(and(2>1, 3<2), 1, 0)") == 0.0 && N("if(or(2<1, 3>2), 1, 0)") == 1.0 && N("if(or(2<1, 3<2), 1, 0)") == 0.0 && N("if(not(2<1), 1, 0)") == 1.0, "formula: and, or, not inside if");
  d8test::Check(B("1<2") == 1 && B("2<2") == 0 && B("2<=2") == 1 && B("3>=4") == 0 && B("4>=4") == 1 && B("3<>4") == 1 && B("3<>3") == 0 && B("3=3") == 1 && B("1<=2") == 1 && B("3<=2") == 0 && B("5>=4") == 1 && B("3>2") == 1 && B("2>3") == 0 && B("3=4") == 0, "formula: comparison operators");
  d8test::Check(B("\"abc\"=\"abc\"") == 1 && B("\"abc\"<>\"abd\"") == 1 && N("if(\"yes\"=\"yes\", 1, 2)") == 1.0 && N("if(\"yes\"=\"no\", 1, 2)") == 2.0 && Near(N("300mm/1m"), 0.3, 1e-15) && Near(N("2.5cm*4"), 0.1, 1e-15) && Near(N("1km/1m"), 1000.0, 1e-9), "formula: text equality in conditions, millimetre, centimetre and kilometre literals");
  d8test::Check(N("if(width>5, round(width/4), 0)", v) == 2.0 && N("if(width>7, round(width/4), 0)", v) == 0.0, "formula: nested rounding inside a conditional");
  d8test::Check(Refused("sin()") && Refused("sin(1, 2)") && Refused("nosuchfunction(1)") && Refused("round(1, 2, 3)"), "formula: wrong argument counts and unknown functions are refused");
  d8test::Check(Evaluate("1/(2-2)", {}).error == "division by zero" && Evaluate("missing+1", v).error == "unknown name: missing" && Evaluate("nosuchfunction(1)", {}).error == "unknown function: nosuchfunction" && Evaluate("1 2", {}).error == "unexpected token: number" && Evaluate("sqrt(-1)", {}).error == "square root of a negative number" && Evaluate("sin(1, 2)", {}).error == "wrong number of arguments for sin", "formula: a refusal says why");
  d8test::Check(Refused("\"a\" * 2") && Refused("2 * \"a\"") && Refused("\"a\" / 2") && Refused("2 / \"a\"") && Refused("\"a\" + 1") && Refused("1 - \"a\"") && Refused("-\"a\"") && Refused("\"a\" ^ 2") && Refused("2 ^ \"a\"") && Refused("1m * 1m2 * 1m") && Refused("1m + 1m2"), "formula: text and unmatched units in arithmetic are refused");
  d8test::Check(DimOf("2 * 3m") == Dim::Length && N("2 * 3m") == 6.0 && DimOf("3m * 2") == Dim::Length && DimOf("6m / 2") == Dim::Length && N("6m / 2") == 3.0 && DimOf("6m / 2m") == Dim::Number && DimOf("2m * 3m") == Dim::Area && DimOf("-3m") == Dim::Length && N("-3m") == -3.0, "formula: a plain number scales a length, length x length is an area");
}

// D8-REVIT-CENSUS-1260: "rounddown ... rounds down a number in formulas."
// rounddown(x) goes towards zero: 2.9 -> 2, 2 -> 2, 0.999999 -> 0, -2.9 -> -2, -0.4 -> 0 (zero, not minus one); with a decimals argument d the
// number is cut after d decimals: 1234.5678, 2 -> 1234.56; 1.15, 2 -> 1.15 (the decimal reading of the number, not 1.14 from binary noise); 0.29, 2 -> 0.29;
// 1234.5, -2 -> 1200; 0.6/0.2 is 3 so rounddown(0.6/0.2) = 3. It differs from round (2.5 -> 3) and roundup (2.1 -> 3). The unit of a dimensioned value is kept:
// rounddown(2.9m) is 2 m (a length); text, a missing argument, three arguments, a decimals value that is not an integer (1.5) or beyond 15 are refused.
D8_EXTRA_TEST(Sq15FormulaRounddownRoundsTowardsZero) {
  d8test::Check(N("rounddown(2.9)") == 2.0 && N("rounddown(2)") == 2.0 && N("rounddown(0.999999)") == 0.0 && N("rounddown(-2.9)") == -2.0 && N("rounddown(0)") == 0.0, "rounddown: whole numbers");
  d8test::Check(N("rounddown(-0.4)") == 0.0 && std::fabs(N("rounddown(-0.4)")) == 0.0, "rounddown: a small negative number gives zero");
  d8test::Check(N("rounddown(2.5)") == 2.0 && N("round(2.5)") == 3.0 && N("roundup(2.1)") == 3.0, "rounddown: differs from round and roundup");
  d8test::Check(Near(N("rounddown(1234.5678, 2)"), 1234.56, 1e-9) && Near(N("rounddown(1.15, 2)"), 1.15, 1e-15) && Near(N("rounddown(0.29, 2)"), 0.29, 1e-15) && N("rounddown(1234.5, -2)") == 1200.0 && Near(N("rounddown(-1234.5678, 2)"), -1234.56, 1e-9) && N("rounddown(2.9, 0)") == 2.0, "rounddown: decimals argument, decimal reading of the input");
  d8test::Check(N("rounddown(0.6/0.2)") == 3.0 && N("rounddown(x)", {{"x", Value::Num(7.99)}}) == 7.0, "rounddown: noise-level quotient is an integer; a parameter as the argument");
  const EvalResult m = Evaluate("rounddown(2.9m)", {});
  d8test::Check(m.ok && m.value.dim == Dim::Length && m.value.num == 2.0, "rounddown: the length unit is kept");
  d8test::Check(Refused("rounddown(\"abc\")") && Refused("rounddown()") && Refused("rounddown(1, 2, 3)") && Refused("rounddown(1.5, 1.5)") && Refused("rounddown(1.5, 16)") && Refused("rounddown(1.5, \"x\")"), "rounddown: text, wrong argument counts, decimals not an integer or beyond 15 are refused");
  d8test::Check(Evaluate("rounddown(\"abc\")", {}).error == "a number is required" && Evaluate("rounddown(\"abc)", {}).error == "unterminated text" && Evaluate("rounddown()", {}).error == "wrong number of arguments for rounddown" && Evaluate("rounddown(1.5, 1.5)", {}).error == "decimals must be an integer from -15 to 15" && Evaluate("rounddown(2.9", {}).error == "missing closing parenthesis in call to rounddown", "rounddown: a refusal says why");
  d8test::Check(N("rounddown(1+2.9)") == 3.0 && N("rounddown(3.9-1)") == 2.0 && N("rounddown(7.9) * 2") == 14.0 && N("rounddown(7.9) / 2") == 3.5 && B("rounddown(2.9)=2") == 1 && B("rounddown(2.9)<>2") == 0 && B("rounddown(2.9)<3") == 1 && B("rounddown(2.9)>=2") == 1 && N("if(rounddown(2.9)=2, 10, 20)") == 10.0 && N("rounddown(rounddown(2.9) + 0.99)") == 2.0, "rounddown: inside sums, products, quotients, comparisons and conditions");
  d8test::Check(Evaluate("rounddown(7.9) / \"a\"", {}).error == "a number is required" && Evaluate("rounddown(7.9) * \"a\"", {}).error == "a number is required" && N("rounddown(if(\"a\"=\"b\", 7.9, 2.9))") == 2.0 && N("rounddown(if(\"a\"=\"a\", 7.9, 2.9))") == 7.0, "rounddown: text operands are refused with a reason, text compares by content");
  d8test::Check(Refused("rounddown(7.9) * \"a\"") && Refused("rounddown(7.9) / \"a\"") && Refused("\"a\" * rounddown(7.9)") && DimOf("rounddown(7.9m) / 2") == Dim::Length && DimOf("2 * rounddown(7.9m)") == Dim::Length && Near(N("rounddown(2999mm)"), 2.0) && DimOf("rounddown(2999mm)") == Dim::Length && Near(N("rounddown(299cm)"), 2.0) && Near(N("rounddown(1.999km)"), 1999.0, 1e-9), "rounddown: units are read and kept, text is not a factor");
}

// A ladder of diamonds: s0 = 1, l_k = s_(k-1) + 1, r_k = s_(k-1) + 2, s_k = l_k + r_k (listed dependants first), so s_k = 2 s_(k-1) + 3 and s_k = 4 x 2^k - 3.
std::vector<ParamDef> Ladder(int levels) {
  ParamDef first;
  first.name = "s0";
  first.value = Value::Num(1);
  std::vector<ParamDef> out = {first};
  for (int k = 1; k <= levels; ++k) {
    const std::string p = "s" + std::to_string(k - 1), q = "s" + std::to_string(k);
    ParamDef l, r, sq;
    l.name = "l" + std::to_string(k);
    l.is_formula = true;
    l.formula = p + " + 1";
    r.name = "r" + std::to_string(k);
    r.is_formula = true;
    r.formula = p + " + 2";
    sq.name = q;
    sq.is_formula = true;
    sq.formula = l.name + " + " + r.name;
    out.push_back(sq);
    out.push_back(r);
    out.push_back(l);
  }
  return out;
}

// D8-REVIT-PARAM-0033: "Detect circular references in parameter formulas."
// Graph: a = b + 1, b = c * 2, c = a - 1 (a three-cycle); g = g + 1 and h = h * 2 (self-references); x = y + w, y = x, w = x (a three-member group entered twice at x); f = a * 2 and k = f + 1 read the cycle (directly
// and through f); d = 5, e = d + 1 = 6 and t = contains("a", "a") (the text "a" is not a reference to the parameter a) are fine. The reported groups are
// {a,b,c}, {g}, {h}, {w,x,y} sorted (g is listed first and h last: a self-reference at either end of the list is found). A diamond p = 1, q = p + 1, r = p + 2, s = q + r = 5 has no cycle, whatever the order of the definitions.
D8_EXTRA_TEST(Sq15FormulaCircularReferencesDetected) {
  auto F = [](const char* n, const char* f) { ParamDef d; d.name = n; d.is_formula = true; d.formula = f; return d; };
  auto C = [](const char* n, double x) { ParamDef d; d.name = n; d.value = Value::Num(x); return d; };
  const std::vector<ParamDef> defs = {F("g", "g + 1"), F("x", "y + w"), F("y", "x"), F("w", "x"), F("a", "b + 1"), F("b", "c * 2"), F("c", "a - 1"), F("f", "a * 2"), F("k", "f + 1"),
                                      C("d", 5), F("e", "d + 1"), F("t", "contains(\"a\", \"a\")"), F("h", "h * 2")};
  const ParamResult r = ResolveParameters(defs);
  d8test::Check(r.cycles.size() == 4 && r.cycles[0] == std::vector<std::string>({"a", "b", "c"}) && r.cycles[1] == std::vector<std::string>({"g"}) && r.cycles[2] == std::vector<std::string>({"h"}) && r.cycles[3] == std::vector<std::string>({"w", "x", "y"}), "circular: the four groups are reported, sorted");
  d8test::Check(!r.results.at("a").ok && r.results.at("a").error == "circular reference" && !r.results.at("b").ok && !r.results.at("c").ok && r.results.at("g").error == "circular reference" && r.results.at("x").error == "circular reference" && r.results.at("y").error == "circular reference" && r.results.at("w").error == "circular reference", "circular: every member of a cycle is an error");
  d8test::Check(r.results.at("f").error == "depends on a circular reference" && r.results.at("k").error == "depends on a circular reference", "circular: parameters reading a cycle, directly or not, are marked");
  d8test::Check(r.results.at("d").ok && r.results.at("d").value.num == 5.0 && r.results.at("e").ok && r.results.at("e").value.num == 6.0 && r.results.at("t").ok && r.results.at("t").value.flag, "circular: unrelated parameters still evaluate, text is not a reference");
  const std::vector<ParamDef> diamond = {F("s", "q + r"), F("r", "p + 2"), F("q", "p + 1"), C("p", 1)};
  const ParamResult dr = ResolveParameters(diamond);
  d8test::Check(dr.cycles.empty() && dr.results.at("s").ok && dr.results.at("s").value.num == 5.0 && dr.results.at("q").value.num == 2.0 && dr.results.at("r").value.num == 3.0, "circular: a diamond is not a cycle and evaluates whatever the definition order");
  const std::vector<ParamDef> bad = {F("m", "n + 1"), F("n", "1 +")};
  const ParamResult br = ResolveParameters(bad);
  d8test::Check(br.cycles.empty() && !br.results.at("n").ok && br.results.at("m").error == "dependency failed: n" && br.results.at("n").error == "unexpected end of formula", "circular: a malformed formula is an ordinary error, not a cycle");
  // A ladder of 40 diamonds (s_k = 4 x 2^k - 3, s_40 = 4398046511101): each parameter is evaluated once, so the work is linear and not 2^40.
  const ParamResult lr = ResolveParameters(Ladder(40));
  d8test::Check(lr.cycles.empty() && lr.results.at("s40").ok && lr.results.at("s40").value.num == 4398046511101.0 && lr.results.at("s1").value.num == 5.0 && lr.results.at("s2").value.num == 13.0 && lr.results.at("s10").value.num == 4.0 * 1024 - 3, "circular: a ladder of 40 diamonds resolves, each parameter once");
}

// D8-REVIT-PARAM-0010: "Compute a global parameter from other globals with a formula."
// g_w = 6 m, g_h = 3 m, g_t = 2.5 m, area = g_w * g_h = 18 m2 (an area), vol = area * g_t = 45 m3 (a volume), ratio = g_w / g_h = 2 (a plain number), defined with
// the dependants first. Editing g_w to 8 m and resolving again gives area 24, vol 60, ratio 8/3. A formula that adds a length to an area, or reads a global that
// does not exist, is an error of that global only.
D8_EXTRA_TEST(Sq15FormulaGlobalParametersFromGlobals) {
  auto F = [](const char* n, const char* f) { ParamDef d; d.name = n; d.is_formula = true; d.formula = f; return d; };
  auto L = [](const char* n, double x) { ParamDef d; d.name = n; d.value = Value::Num(x, Dim::Length); return d; };
  std::vector<ParamDef> defs = {F("vol", "area * g_t"), F("ratio", "g_w / g_h"), F("area", "g_w * g_h"), L("g_w", 6.0), L("g_h", 3.0), L("g_t", 2.5)};
  ParamResult r = ResolveParameters(defs);
  d8test::Check(r.cycles.empty() && r.results.at("area").ok && Near(r.results.at("area").value.num, 18.0) && r.results.at("area").value.dim == Dim::Area, "globals: width x height is an area of 18");
  d8test::Check(Near(r.results.at("vol").value.num, 45.0) && r.results.at("vol").value.dim == Dim::Volume && Near(r.results.at("ratio").value.num, 2.0) && r.results.at("ratio").value.dim == Dim::Number, "globals: a global of a global (45 m3), a ratio of two lengths is a plain number");
  defs[3] = L("g_w", 8.0);
  r = ResolveParameters(defs);
  d8test::Check(Near(r.results.at("area").value.num, 24.0) && Near(r.results.at("vol").value.num, 60.0) && Near(r.results.at("ratio").value.num, 8.0 / 3.0, 1e-15), "globals: changing one global updates the dependants");
  defs.push_back(F("bad", "g_w + area"));
  defs.push_back(F("lost", "g_w * nothing"));
  defs.push_back(F("vol2", "g_t * area"));
  defs.push_back(F("up", "area / g_t"));
  defs.push_back(F("diff", "g_w - g_h"));
  ParamDef label;
  label.name = "label";
  label.value = Value::Txt("x");
  defs.push_back(label);
  defs.push_back(F("textmul", "g_w * label"));
  defs.push_back(F("textdiv", "g_w / label"));
  defs.push_back(F("textmul2", "label * g_w"));
  r = ResolveParameters(defs);
  d8test::Check(!r.results.at("bad").ok && !r.results.at("lost").ok && r.results.at("lost").error == "unknown name: nothing" && r.results.at("area").ok && r.results.at("bad").error == "cannot add or subtract different dimensions", "globals: a length plus an area and an unknown global are errors of their own parameter only");
  d8test::Check(r.results.at("vol2").ok && Near(r.results.at("vol2").value.num, 60.0) && r.results.at("vol2").value.dim == Dim::Volume && r.results.at("up").ok && Near(r.results.at("up").value.num, 24.0 / 2.5) && r.results.at("up").value.dim == Dim::Length && Near(r.results.at("diff").value.num, 5.0) && r.results.at("diff").value.dim == Dim::Length, "globals: length x area and area / length, a difference of two lengths");
  defs.push_back(F("vl", "vol / g_t"));
  defs.push_back(F("va", "vol / area"));
  defs.push_back(F("aa", "area * area"));
  defs.push_back(F("lv", "g_w * vol"));
  defs.push_back(F("textdiv2", "label / g_w"));
  r = ResolveParameters(defs);
  d8test::Check(r.results.at("vl").ok && Near(r.results.at("vl").value.num, 60.0 / 2.5) && r.results.at("vl").value.dim == Dim::Area && r.results.at("va").ok && Near(r.results.at("va").value.num, 2.5) && r.results.at("va").value.dim == Dim::Length && !r.results.at("aa").ok && !r.results.at("lv").ok && r.results.at("aa").error == "these dimensions cannot be multiplied" && r.results.at("textdiv2").error == "a number is required", "globals: volume / length is an area, volume / area a length, area x area has no dimension, text is not a dividend");
  const ParamResult lad = ResolveParameters(Ladder(40));
  d8test::Check(lad.results.at("s40").ok && lad.results.at("s40").value.num == 4398046511101.0, "globals: a chain of 40 diamonds of globals resolves without repeating work");
  d8test::Check(r.results.at("textmul").error == "a number is required" && r.results.at("textdiv").error == "a number is required" && r.results.at("textmul2").error == "a number is required" && r.results.at("label").ok && r.results.at("label").value.text == "x", "globals: a text global is not a factor");
}

// D8-REVIT-PARAM-0015 (CSV text and file, key columns, fallback; the family categories and the instance-parameter intent are split off): "Lookup tables keep type data in
// external CSV files that a size-lookup function reads by key columns with a fallback value."
// RFC 4180: the first line names the columns; a field in double quotes may hold a comma, a doubled quote is one quote, lines end with LF or CRLF, the last line may lack a
// line end. Table pipes: Size,Series,Weight with rows 15,A,0.5 / 20,A,0.75 / 20,"B, heavy",0.9 / 25,"say ""hi""",1.25. Looking up Weight by Size 20 gives 0.75 (the first row), by Size
// 20 and Series "B, heavy" gives 0.9, by 25 gives 1.25; Size 30 is not found and the fallback -1 is returned; 20.0000000001 matches (1e-9 relative), 20.001 does not; a
// key of the wrong type does not match; unknown column or table, four keys on three columns, a row with the wrong field count and an unterminated quote are refused.
D8_EXTRA_TEST(Sq15FormulaCsvLookupByKeyColumnsWithFallback) {
  const std::string csv = "Size,Series,Weight\n15,A,0.5\r\n20,A,0.75\n20,\"B, heavy\",0.9\n25,\"say \"\"hi\"\"\",1.25";
  LookupTable t;
  std::string err;
  d8test::Check(LookupTable::ParseCsv(csv, t, err) && t.columns.size() == 3 && t.columns[0] == "Size" && t.columns[1] == "Series" && t.columns[2] == "Weight" && t.rows.size() == 4 && t.rows[3][2] == "1.25" && t.rows[0][0] == "15", "csv: header and four rows, the last cell of the text included");
  LookupTable again = t;
  d8test::Check(LookupTable::ParseCsv("p,q\n1,2\n", again, err) && again.columns.size() == 2 && again.rows.size() == 1 && again.rows[0][1] == "2", "csv: parsing into a used table replaces its content");
  d8test::Check(t.rows[2][1] == "B, heavy" && t.rows[3][1] == "say \"hi\"" && t.rows[1][2] == "0.75", "csv: quoted comma, doubled quote, CRLF line end");
  Tables tables;
  tables["pipes"] = t;
  d8test::Check(N("size_lookup(\"pipes\", \"Weight\", -1, 20)", {}, &tables) == 0.75 && N("size_lookup(\"pipes\", \"Weight\", -1, 15)", {}, &tables) == 0.5 && N("size_lookup(\"pipes\", \"Weight\", -1, 25)", {}, &tables) == 1.25, "lookup: by one key column, the first matching row");
  d8test::Check(N("size_lookup(\"pipes\", \"Weight\", -1, 20, \"B, heavy\")", {}, &tables) == 0.9 && N("size_lookup(\"pipes\", \"Weight\", -1, 20, \"A\")", {}, &tables) == 0.75 && N("size_lookup(\"pipes\", \"Weight\", -1, 15, \"B, heavy\")", {}, &tables) == -1.0, "lookup: by two key columns");
  d8test::Check(N("size_lookup(\"pipes\", \"Weight\", -1, 30)", {}, &tables) == -1.0 && N("size_lookup(\"pipes\", \"Weight\", 99.5, 30)", {}, &tables) == 99.5 && N("size_lookup(\"pipes\", \"Weight\", -1, 20.0000000001)", {}, &tables) == 0.75 && N("size_lookup(\"pipes\", \"Weight\", -1, 20.001)", {}, &tables) == -1.0, "lookup: fallback when no row matches, key tolerance 1e-9");
  d8test::Check(N("size_lookup(\"pipes\", \"Weight\", -1, \"20\")", {}, &tables) == 0.75 && N("size_lookup(\"pipes\", \"Weight\", -1, \"20.0\")", {}, &tables) == -1.0 && N("size_lookup(\"pipes\", \"Weight\", -1, 20.0)", {}, &tables) == 0.75 && N("size_lookup(\"pipes\", \"Weight\", -1, 20, 7)", {}, &tables) == -1.0, "lookup: a text key matches the cell text exactly (\"20.0\" is not \"20\"), a number key matches numerically, a number never matches a text cell");
  d8test::Check(N("size_lookup(\"pipes\", \"Weight\", -1, 20.00001)", {}, &tables) == -1.0 && N("size_lookup(\"pipes\", \"Size\", -1, 20)", {}, &tables) == 20.0 && t.Lookup({Value::Num(15), Value::Txt("A"), Value::Num(0.5)}, "Weight").found && Evaluate("size_lookup(\"pipes\", \"Weight\", -1, 20)", {}, nullptr).error == "unknown table: pipes" && Evaluate("size_lookup(\"other\", \"Weight\", -1, 20)", {}, &tables).error == "unknown table: other" && Refused("size_lookup(\"pipes\", 5, -1, 20)", {}, &tables) && Refused("size_lookup(5, \"Weight\", -1, 20)", {}, &tables), "lookup: keys within 1e-9 relative only, the key column can be read back, as many keys as columns, messages, names must be texts");
  LookupTable blank2;
  d8test::Check(LookupTable::ParseCsv("k,v\n,empty\n0,zero\n1,\n", blank2, err) && !blank2.Lookup({Value::Num(0)}, "v").value.text.empty() && blank2.Lookup({Value::Num(0)}, "v").value.text == "zero" && blank2.Lookup({Value::Num(1)}, "v").value.kind == Value::Kind::Text && blank2.Lookup({Value::Num(1)}, "v").value.text.empty(), "lookup: an empty cell is text, never the number 0");
  d8test::Check(N("size_lookup(\"pipes\", \"Weight\", -1, 20, \"b, HEAVY\")", {}, &tables) == -1.0 && !t.Lookup({}, "Weight").ok && t.Lookup({Value::Num(20)}, "Weight").found && !t.Lookup({Value::Bool(true)}, "Weight").found, "lookup: text keys are case sensitive, an empty key list is refused, a boolean key matches nothing");
  const LookupTable::Hit h = t.Lookup({Value::Num(25), Value::Txt("say \"hi\"")}, "Series");
  d8test::Check(h.ok && h.found && h.value.kind == Value::Kind::Text && h.value.text == "say \"hi\"", "lookup: a text cell comes back as text");
  d8test::Check(Refused("size_lookup(\"pipes\", \"Nope\", -1, 20)", {}, &tables) && Refused("size_lookup(\"other\", \"Weight\", -1, 20)", {}, &tables) && Refused("size_lookup(\"pipes\", \"Weight\", -1, 20)") && Refused("size_lookup(\"pipes\", \"Weight\", -1, 1, 2, 3, 4)", {}, &tables) && Refused("size_lookup(\"pipes\", \"Weight\", -1)", {}, &tables), "lookup: unknown column, unknown table, no tables, too many or no keys");
  LookupTable bad;
  d8test::Check(!LookupTable::ParseCsv("a,b\n1,2,3\n", bad, err) && !LookupTable::ParseCsv("a,b\n\"1,2\n", bad, err) && !LookupTable::ParseCsv("", bad, err), "csv: a row of the wrong width, an unterminated quote and an empty text are refused");
  LookupTable blank;
  d8test::Check(LookupTable::ParseCsv("a,b\n\n1,2\n\n", blank, err) && blank.rows.size() == 1 && blank.rows[0][1] == "2", "csv: blank lines are skipped");
  const std::filesystem::path p = std::filesystem::temp_directory_path() / "sq15_lookup_pipes.csv";
  {
    std::ofstream o(p, std::ios::binary);
    o << csv;
  }
  LookupTable f;
  d8test::Check(LookupTable::LoadFile(p.string(), f, err) && f.rows.size() == 4 && f.Lookup({Value::Num(20), Value::Txt("B, heavy")}, "Weight").value.num == 0.9, "csv: the table can be read from a file");
  std::filesystem::remove(p);
  d8test::Check(!LookupTable::LoadFile((p.string() + ".missing"), f, err) && !err.empty(), "csv: a file that does not exist is refused with a message");
}

// D8-ARCHICAD-PROPS-0031: "Provide statistical and math functions such as SUM, AVG, MIN, MAX, ABS, ROUND, ROUNDUP, ROUNDDOWN, MROUND, MROUNDUP, MROUNDDOWN, POWER,
// SQRT and MOD, requiring identical data types and compatible units across arguments."
// Numbers: SUM(1,2,3.5) = 6.5, AVG(2,4,9) = 5, MIN(3,-1,2) = -1, MAX(3,-1,2) = 3, ABS(-7) = 7, ROUND(2.567,2) = 2.57, ROUNDUP(2.561,2) = 2.57, ROUNDDOWN(2.569,2) = 2.56,
// MROUND(7,5) = 5 and MROUND(7.5,5) = 10 (half up), MROUND(-7.5,5) = -10, MROUNDUP(6,5) = 10, MROUNDDOWN(9.9,5) = 5, MROUNDUP(0.3,0.1) = 0.3 and MROUNDDOWN(0.6,0.2) = 0.6 (noise
// is not a step), POWER(2,10) = 1024, SQRT(2) = 1.41421356237, MOD(7,3) = 1, MOD(-7,3) = 2 (sign of the divisor), MOD(7.5,2) = 1.5. Units: 1 m and 500 mm are compatible
// (SUM = 1.5 m, AVG(2m2, 4m2) = 3 m2, MAX(10cm, 1m) = 1 m); a length with a plain number, with an area, with text, or a missing argument is refused; MROUND(1.27m, 5cm) = 1.25 m;
// MROUND(1.27m, 2) and MOD(7m, 2) are refused; MOD(7m, 2m) = 1 m; POWER(3m, 2) = 9 m2; SQRT(16m2) = 4 m; SQRT of a length is refused; MOD by 0 and MROUND by 0 are refused.
D8_EXTRA_TEST(Sq15FormulaStatisticalAndMathFunctionsNeedMatchingUnits) {
  d8test::Check(N("SUM(1,2,3.5)") == 6.5 && N("sum(4)") == 4.0 && N("AVG(2,4,9)") == 5.0 && N("MIN(3,-1,2)") == -1.0 && N("MAX(3,-1,2)") == 3.0 && N("MIN(5)") == 5.0 && N("ABS(-7)") == 7.0, "props: SUM, AVG, MIN, MAX, ABS on numbers");
  d8test::Check(Near(N("ROUND(2.567,2)"), 2.57) && Near(N("ROUNDUP(2.561,2)"), 2.57) && Near(N("ROUNDDOWN(2.569,2)"), 2.56) && N("ROUND(2.5)") == 3.0 && N("ROUNDUP(-2.1)") == -3.0 && N("ROUNDDOWN(-2.9)") == -2.0, "props: ROUND, ROUNDUP, ROUNDDOWN");
  d8test::Check(N("MROUND(7,5)") == 5.0 && N("MROUND(7.5,5)") == 10.0 && N("MROUND(-7.5,5)") == -10.0 && N("MROUND(-7,5)") == -5.0 && N("MROUNDUP(6,5)") == 10.0 && N("MROUNDUP(-6,5)") == -10.0 && N("MROUNDDOWN(9.9,5)") == 5.0 && N("MROUNDDOWN(-9.9,5)") == -5.0 && N("MROUNDUP(10,5)") == 10.0, "props: MROUND, MROUNDUP, MROUNDDOWN");
  d8test::Check(Near(N("MROUNDUP(0.3,0.1)"), 0.3) && Near(N("MROUNDDOWN(0.6,0.2)"), 0.6) && Near(N("MROUND(0.7,0.1)"), 0.7), "props: a quotient that is an integer up to noise is a whole step");
  d8test::Check(N("POWER(2,10)") == 1024.0 && Near(N("SQRT(2)"), 1.4142135623730951, 1e-15) && N("MOD(7,3)") == 1.0 && N("MOD(-7,3)") == 2.0 && N("MOD(7.5,2)") == 1.5 && N("MOD(6,3)") == 0.0 && N("MOD(0.6,0.2)") == 0.0, "props: POWER, SQRT, MOD");
  const EvalResult s = Evaluate("SUM(1m, 500mm)", {});
  d8test::Check(s.ok && s.value.dim == Dim::Length && Near(s.value.num, 1.5), "props: 1 m + 500 mm is a length of 1.5 m");
  const EvalResult a = Evaluate("AVG(2m2, 4m2)", {});
  d8test::Check(a.ok && a.value.dim == Dim::Area && Near(a.value.num, 3.0) && Near(N("MAX(10cm, 1m)"), 1.0) && Near(N("MIN(10cm, 1m)"), 0.1), "props: AVG of areas, MIN and MAX over mixed length units");
  d8test::Check(Refused("SUM(1m, 2)") && Refused("SUM(1m, 1m2)") && Refused("SUM(1m, \"a\")") && Refused("AVG(1m2, 1m3)") && Refused("MIN(2, 1m)") && Refused("MAX(1m)+1") && Refused("SUM()"), "props: a length with a number, an area, text; no argument: refused");
  const EvalResult m = Evaluate("MROUND(1.27m, 5cm)", {});
  d8test::Check(m.ok && m.value.dim == Dim::Length && Near(m.value.num, 1.25) && Refused("MROUND(1.27m, 2)") && Refused("MOD(7m, 2)") && Refused("MROUNDUP(1m, 1m2)") && Refused("MROUNDDOWN(1, 1m)"), "props: MROUND of lengths; value and multiple need the same unit kind");
  const EvalResult md = Evaluate("MOD(7m, 2m)", {});
  d8test::Check(md.ok && md.value.dim == Dim::Length && Near(md.value.num, 1.0), "props: MOD of lengths is a length");
  const EvalResult pw = Evaluate("POWER(3m, 2)", {});
  const EvalResult sq = Evaluate("SQRT(16m2)", {});
  d8test::Check(pw.ok && pw.value.dim == Dim::Area && Near(pw.value.num, 9.0) && sq.ok && sq.value.dim == Dim::Length && Near(sq.value.num, 4.0) && Refused("SQRT(16m)") && Refused("SQRT(-4)") && Refused("POWER(2m, 2m)") && Refused("POWER(2m, 4)"), "props: POWER and SQRT carry the unit kind; unsupported mixes refused");
  d8test::Check(Refused("MOD(5,0)") && Refused("MROUND(5,0)") && Refused("MROUND(5,-2)") && Refused("ABS()") && Refused("MOD(1)") && Refused("SQRT(1,2)"), "props: zero or negative multiples, missing and extra arguments refused");
  d8test::Check(Evaluate("SUM(1m, 2)", {}).error == "arguments of sum need the same dimension" && Evaluate("AVG(1m2, 1m3)", {}).error == "arguments of avg need the same dimension" && Evaluate("MIN(2, 1m)", {}).error == "arguments of min need the same dimension" && Evaluate("MAX(1m, 1m2)", {}).error == "arguments of max need the same dimension" && Evaluate("SUM(1m, \"a\")", {}).error == "a number is required" && Evaluate("MROUND(1.27m, 2)", {}).error == "value and multiple need the same dimension" && Evaluate("MOD(7m, 2)", {}).error == "value and divisor need the same dimension" && Evaluate("MOD(5,0)", {}).error == "modulo by zero" && Evaluate("MROUND(5,0)", {}).error == "the multiple must be positive" && Evaluate("SQRT(16m)", {}).error == "square root needs a number or an area" && Evaluate("POWER(2m, 2m)", {}).error == "the exponent must be a plain number" && Evaluate("POWER(2m, 4)", {}).error == "this power of a dimensioned value has no dimension" && Evaluate("SQRT(-4)", {}).error == "square root of a negative number" && Evaluate("POWER(-8, 0.5)", {}).error == "power is not a finite number", "props: a refusal says which rule was broken");
  d8test::Check(N("SUM(1e2, 1)") == 101.0 && N("SUM(.5, .5)") == 1.0 && Near(N("POWER(2, 0.5)"), 1.4142135623730951, 1e-15) && N("POWER(0, 0)") == 1.0 && Near(N("POWER(10, -2)"), 0.01, 1e-17) && N("POWER(-2, 3)") == -8.0 && N("POWER(-2, 2)") == 4.0, "props: numbers with exponents and leading dots, POWER with fractional and negative exponents");
  d8test::Check(Near(N("ROUND(-2.567, 2)"), -2.57) && N("ROUND(1234, -2)") == 1200.0 && N("ROUNDUP(1234, -2)") == 1300.0 && N("ROUNDDOWN(1299, -2)") == 1200.0 && N("ROUNDUP(-1234, -2)") == -1300.0 && N("ROUNDDOWN(-1299, -2)") == -1200.0 && N("ROUND(2.5)") == 3.0 && N("ROUND(-0.5)") == -1.0 && N("ROUND(0.4999)") == 0.0, "props: rounding to hundreds, negative numbers, half away from zero");
  const EvalResult av = Evaluate("AVG(1m, 2m, 3m)", {});
  const EvalResult mn = Evaluate("MIN(3m2, 2m2)", {});
  const EvalResult mx = Evaluate("MAX(1m3, 4m3, 2m3)", {});
  const EvalResult ab = Evaluate("ABS(-5m)", {});
  const EvalResult rr = Evaluate("ROUND(2.567m, 2)", {});
  d8test::Check(av.ok && av.value.dim == Dim::Length && Near(av.value.num, 2.0) && mn.ok && mn.value.dim == Dim::Area && Near(mn.value.num, 2.0) && mx.ok && mx.value.dim == Dim::Volume && Near(mx.value.num, 4.0) && ab.ok && ab.value.dim == Dim::Length && Near(ab.value.num, 5.0) && rr.ok && rr.value.dim == Dim::Length && Near(rr.value.num, 2.57), "props: AVG, MIN, MAX, ABS and ROUND keep the unit kind of their arguments");
  const EvalResult ang = Evaluate("SUM(1rad, 2rad)", {});
  const EvalResult deg = Evaluate("SUM(90deg, 90deg)", {});
  d8test::Check(ang.ok && ang.value.dim == Dim::Angle && Near(ang.value.num, 3.0) && deg.ok && deg.value.dim == Dim::Angle && Near(deg.value.num, 3.14159265358979323846, 1e-15) && Refused("SUM(1rad, 1)") && Refused("MAX(1deg, 1m)"), "props: SUM of angles in radians and degrees, angles do not mix with numbers or lengths");
  d8test::Check(Evaluate("POWER(\"a\", 2)", {}).error == "a number is required" && Evaluate("POWER(2, \"a\")", {}).error == "a number is required" && Evaluate("ROUND(2.567, \"x\")", {}).error == "a number is required" && Evaluate("ROUNDUP(2.567, \"x\")", {}).error == "a number is required" && Evaluate("MROUND(5, \"a\")", {}).error == "a number is required" && Evaluate("MROUND(\"a\", 5)", {}).error == "a number is required" && Evaluate("MROUNDUP(5, \"a\")", {}).error == "a number is required" && Evaluate("MOD(5, \"a\")", {}).error == "a number is required" && Evaluate("MOD(\"a\", 5)", {}).error == "a number is required", "props: text arguments of POWER, ROUND, MROUND and MOD are refused");
  d8test::Check(N("ROUND(2.5, 15)") == 2.5 && N("ROUND(2.5, -15)") == 0.0 && Refused("ROUND(2.5, 16)") && Refused("ROUND(2.5, -16)") && Refused("ROUND(2.5, 1.5)") && Refused("ROUND(2.5, 1m)"), "props: ROUND accepts 15 decimals either way, not 16, not a fraction, not a length");
  const EvalResult cube = Evaluate("POWER(2m, 3)", {});
  const EvalResult same = Evaluate("POWER(2m, 1)", {});
  d8test::Check(cube.ok && cube.value.dim == Dim::Volume && Near(cube.value.num, 8.0) && same.ok && same.value.dim == Dim::Length && Near(same.value.num, 2.0) && Refused("POWER(2m2, 2)") && Refused("POWER(2m, 0.5)") && Near(N("POWER(4, 0.5)"), 2.0), "props: a length to the power 3 is a volume, to the power 1 a length, other powers of units are refused");
  d8test::Check(Refused("12kg") && Refused("1 m") && N("SUM(2e1, 5)") == 25.0 && Refused("SUM(1km, 1)") && Near(N("SUM(1km, 500m)"), 1500.0), "props: an unknown unit is refused and a number needs the unit directly after it");
}

// D8-ARCHICAD-PROPS-0030: "Provide the logical functions IF, IFS, AND, OR, NOT, XOR and ISUNDEFINED with comparison operators, plus CONTAINS as a text-search test."
// IF(2>1,"yes","no") = yes; IFS(5>9,"a",5>3,"b",true,"c") = b (the first true condition); IFS with no true condition is undefined; an odd argument count or a
// non-boolean condition is refused; AND(true,true,false) = false, AND(true,true) = true, OR(false,false,true) = true, OR(false,false) = false, NOT(true) = false, XOR(true,true)
// = false, XOR(true,false) = true, XOR(true,true,true) = true (an odd number of trues); ISUNDEFINED(x) is true for an undefined parameter and false for 0 or empty text;
// comparisons < <= > >= = <> on numbers, = <> on texts ("abc"="abc", "abc"<>"abd") and a text compared with < is refused; CONTAINS("kitchen wall","wall") = true, CONTAINS("kitchen wall","Wall")
// = false (case sensitive), CONTAINS("abc","") = true, CONTAINS(1,"a") is refused.
D8_EXTRA_TEST(Sq15FormulaLogicalFunctionsComparisonsAndContains) {
  Vars v;
  v["u"] = Value::Undef();
  v["zero"] = Value::Num(0.0);
  v["empty"] = Value::Txt("");
  v["name"] = Value::Txt("kitchen wall");
  const EvalResult y = Evaluate("IF(2>1,\"yes\",\"no\")", v);
  const EvalResult n = Evaluate("IF(2<1,\"yes\",\"no\")", v);
  d8test::Check(y.ok && y.value.text == "yes" && n.ok && n.value.text == "no" && Refused("IF(1,2,3)", v) && Refused("IF(u,2,3)", v) && Refused("IF(true,2)", v), "logic: IF selects by a boolean");
  const EvalResult i1 = Evaluate("IFS(5>9,\"a\",5>3,\"b\",true,\"c\")", v);
  const EvalResult i2 = Evaluate("IFS(5>9,\"a\",5>7,\"b\")", v);
  const EvalResult i3 = Evaluate("IFS(5>9,\"a\",true,\"c\")", v);
  const EvalResult i4 = Evaluate("IFS(false,1/0,true,7)", v);
  d8test::Check(i1.ok && i1.value.text == "b" && i2.ok && i2.value.kind == Value::Kind::Undefined && i3.ok && i3.value.text == "c" && i4.ok && i4.value.num == 7.0, "logic: IFS returns the first true condition's value, undefined when none; later conditions are not evaluated");
  d8test::Check(Refused("IFS(true,1,false)", v) && Refused("IFS()", v) && Refused("IFS(1,2)", v), "logic: IFS with an odd argument count or a non-boolean condition is refused");
  d8test::Check(B("AND(true,true,false)") == 0 && B("AND(true,true)") == 1 && B("AND(false)") == 0 && B("AND(true)") == 1 && B("OR(false,false,true)") == 1 && B("OR(false,false)") == 0 && B("OR(true)") == 1 && B("NOT(true)") == 0 && B("NOT(false)") == 1, "logic: AND, OR, NOT");
  d8test::Check(B("XOR(true,true)") == 0 && B("XOR(true,false)") == 1 && B("XOR(false,false)") == 0 && B("XOR(true,true,true)") == 1 && B("XOR(true,true,false)") == 0 && B("XOR(true)") == -1 && B("AND()") == -1 && B("AND(1,true)") == -1 && B("NOT(1)") == -1, "logic: XOR is true for an odd number of trues; bad arguments refused");
  d8test::Check(B("ISUNDEFINED(u)", v) == 1 && B("ISUNDEFINED(zero)", v) == 0 && B("ISUNDEFINED(empty)", v) == 0 && B("ISUNDEFINED(IFS(false,1))", v) == 1 && B("ISUNDEFINED(1)", v) == 0 && B("ISUNDEFINED(nope)", v) == -1, "logic: ISUNDEFINED");
  d8test::Check(B("1<2") == 1 && B("2<1") == 0 && B("2<=2") == 1 && B("3<=2") == 0 && B("3>2") == 1 && B("2>3") == 0 && B("2>=2") == 1 && B("1>=2") == 0 && B("2=2") == 1 && B("2=3") == 0 && B("2<>3") == 1 && B("2<>2") == 0, "logic: numeric comparisons");
  d8test::Check(B("\"abc\"=\"abc\"") == 1 && B("\"abc\"=\"abd\"") == 0 && B("\"abc\"<>\"abd\"") == 1 && B("\"abc\"<>\"abc\"") == 0 && B("true=true") == 1 && B("true<>false") == 1 && B("\"abc\"<\"abd\"") == -1 && B("1=\"1\"") == -1 && B("1m<2") == -1 && B("1m<2m") == 1, "logic: text and boolean comparisons, mixed kinds refused");
  d8test::Check(B("CONTAINS(name,\"wall\")", v) == 1 && B("CONTAINS(name,\"Wall\")", v) == 0 && B("CONTAINS(name,\"floor\")", v) == 0 && B("CONTAINS(\"abc\",\"\")") == 1 && B("CONTAINS(\"abc\",\"abc\")") == 1 && B("CONTAINS(\"abc\",\"abcd\")") == 0 && B("CONTAINS(1,\"a\")") == -1 && B("CONTAINS(name)", v) == -1, "logic: CONTAINS is a case sensitive search");
  d8test::Check(Evaluate("IF(1,2,3)", v).error == "a boolean is required" && Evaluate("IF(u,2,3)", v).error == "undefined value" && Evaluate("IFS(true,1,false)", v).error == "ifs needs condition and value pairs" && Evaluate("XOR(true)", v).error == "wrong number of arguments for xor" && Evaluate("CONTAINS(1,\"a\")", v).error == "contains needs two texts" && Evaluate("\"a\"<\"b\"", v).error == "only = and <> compare texts and booleans" && Evaluate("1=\"1\"", v).error == "cannot compare values of different types" && Evaluate("u=1", v).error == "undefined value" && Evaluate("NOT(1)", v).error == "a boolean is required" && Evaluate("AND()", v).error == "wrong number of arguments for and", "logic: a refusal says which rule was broken");
  d8test::Check(Evaluate("CONTAINS(name)", v).error == "wrong number of arguments for contains" && Evaluate("CONTAINS(name, \"a\", \"b\")", v).error == "wrong number of arguments for contains" && Evaluate("ISUNDEFINED()", v).error == "wrong number of arguments for isundefined", "logic: CONTAINS and ISUNDEFINED need their exact argument counts");
  d8test::Check(B("NOT(true,false)") == -1 && B("NOT()") == -1 && Evaluate("NOT(true,false)", v).error == "wrong number of arguments for not" && B("XOR(true,false,true,true)") == 1 && B("XOR(false,false,false)") == 0 && B("OR()") == -1 && B("ISUNDEFINED()") == -1 && B("ISUNDEFINED(1,2)") == -1 && B("CONTAINS(\"a\",\"a\",\"a\")") == -1, "logic: wrong argument counts of NOT, XOR, OR, ISUNDEFINED and CONTAINS are refused");
  d8test::Check(B("NOT(AND(true,false))") == 1 && B("OR(AND(true,false),NOT(false))") == 1 && B("XOR(OR(true,false),AND(true,true))") == 0 && B("IF(CONTAINS(name,\"kitchen\"),true,false)", v) == 1 && B("IF(1<2,2>3,2<3)") == 0 && B("AND(1<2,2<3,3<4)") == 1 && B("AND(1<2,2<3,3>4)") == 0 && B("OR(1>2,2>3,3<4)") == 1 && B("AND(\"a\"=\"a\",true)") == 1 && B("true=false") == 0 && B("false<>false") == 0, "logic: functions nest and combine with comparisons");
  const EvalResult nest = Evaluate("IFS(1>2,\"a\",IF(2>1,\"b\",\"c\")=\"b\",\"nested\",true,\"z\")", v);
  d8test::Check(nest.ok && nest.value.kind == Value::Kind::Text && nest.value.text == "nested" && Evaluate("IF(true,IFS(false,1),2)", v).value.kind == Value::Kind::Undefined && Evaluate("IF(false,IFS(false,1),2)", v).value.num == 2.0, "logic: IFS and IF inside each other, an undefined value passes through IF");
  d8test::Check(Refused("\"unterminated") && B("\"a\"\"b\"=\"a\"\"b\"") == 1 && Evaluate("\"a\"\"b\"", v).value.text == "a\"b", "logic: text literals with a doubled quote, an unterminated text is refused");
}

}  // namespace
