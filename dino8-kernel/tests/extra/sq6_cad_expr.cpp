// SQ6 cad squad: the inline calculator (CAL) and the status-line macro language behind MODEMACRO (kernel header cad2d_expr.h). Expected values are worked out
// on paper (arithmetic, trigonometry of special angles, Rodrigues' rotation, the intersection of two lines in a plane, bitwise operations on small integers).
#include <cmath>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_expr.h"
#include "test_registry.h"

namespace {

namespace c2 = dino8::kernel::cad2d;

bool IsNum(const std::string& expr, double want, double tol = 1e-9, const c2::CalHost* host = nullptr) {
  const c2::CalResult r = c2::Calc(expr, host);
  return r.ok && !r.value.is_vec && std::fabs(r.value.n - want) <= tol;
}
bool IsVec(const std::string& expr, double x, double y, double z, double tol = 1e-9, const c2::CalHost* host = nullptr) {
  const c2::CalResult r = c2::Calc(expr, host);
  return r.ok && r.value.is_vec && std::fabs(r.value.v.x - x) <= tol && std::fabs(r.value.v.y - y) <= tol && std::fabs(r.value.v.z - z) <= tol;
}
bool Fails(const std::string& expr, const c2::CalHost* host = nullptr) { return !c2::Calc(expr, host).ok; }

// D8-AUTOCAD-SNAP-0031: "Provide an inline calculator for numeric and vector expressions with geometric functions such as dist, ang, ill, ilp, mee, nor, pld, plt,
// vec, rot, cur and rad, usable transparently inside other commands." (The transparent use inside other commands is not part of this test.)
// Arithmetic: 2 + 3 x 4 = 14; (2 + 3) x 4 = 20; 2^3^2 = 2^9 = 512 (right associative); -2^2 = -4; 10 / 4 = 2.5; sqrt 16 + 3^2 = 13; sin 30 = cos 60 = 1/2; tan 45 = 1;
// atan 1 = 45; asin 1 = 90; ln e^2 = 2; log 1000 = 3; 10^2 = 100; trunc -2.7 = -2; round 2.5 = 3, round -2.5 = -3.
// Vectors: [1,2,3] + [4,5,6] = [5,7,9]; 2 [1,2,3] = [2,4,6]; the product of two vectors is the dot product 4 + 10 + 18 = 32; x cross y = z; a polar [10<90] is [0,10].
// Geometry: dist [1,2,3] [4,6,3] = sqrt(9 + 16) = 5; the angle of the line to [1,1] is 45, to [-1,0] 180, to [0,-1] 270; the angle at the origin between the X and Y axes is 90, and
// between X and (1,1) is 45; the lines (0,0)-(4,4) and (0,4)-(4,0) cross at [2,2]; the line from (0,0,5) to (0,0,-5) meets the plane z = 2 at (0,0,2) and the line (0,0,0)-(4,4,4) at
// (2,2,2); the midpoint of [0,0,0] [2,4,6] is [1,2,3]; the normal of the X axis in the XY plane is [0,1,0]; the plane through the origin, X and Y has the normal [0,0,1], with the
// last two points swapped [0,0,-1]; 3 along (0,0,0)-(10,0,0) is [3,0,0], 2 along (1,1)-(1,5) is [1,3,0]; a quarter of the way is [2.5,0,0], 1.5 of the way [15,0,0]; the vector
// from [1,1,1] to [4,5,1] is [3,4,0] with unit [0.6,0.8,0]; rotating [1,0,0] by 90 about the origin gives [0,1,0], rotating [2,1] by 180 about [1,1] gives [0,1,0]; about the Z axis
// 90 gives [0,1,0]; about the Y axis [1,0,0] goes to [0,0,-1] (the right-hand rule: y cross x = -z).
D8_EXTRA_TEST(Sq6CadCalcExpressions) {
  d8test::Check(IsNum("2+3*4", 14) && IsNum("(2+3)*4", 20) && IsNum("2^3^2", 512) && IsNum("-2^2", -4) && IsNum("10/4", 2.5) && IsNum("sqrt(16)+sqr(3)", 13), "CAL: arithmetic, precedence and right-associative powers");
  d8test::Check(IsNum("sin(30)", 0.5) && IsNum("cos(60)", 0.5) && IsNum("tan(45)", 1) && IsNum("atan(1)", 45) && IsNum("asin(1)", 90) && IsNum("acos(0.5)", 60) && IsNum("r2d(d2r(90))", 90),
                "CAL: trigonometry in degrees");
  d8test::Check(IsNum("ln(exp(2))", 2) && IsNum("log(1000)", 3) && IsNum("exp10(2)", 100) && IsNum("abs(-5.5)", 5.5) && IsNum("trunc(-2.7)", -2) && IsNum("round(2.5)", 3) && IsNum("round(-2.5)", -3),
                "CAL: logarithms, exponentials, abs, trunc and round");
  d8test::Check(IsVec("[1,2,3]+[4,5,6]", 5, 7, 9) && IsVec("2*[1,2,3]", 2, 4, 6) && IsNum("[1,2,3]*[4,5,6]", 32) && IsVec("[1,0,0]^[0,1,0]", 0, 0, 1) && IsVec("[1,2]", 1, 2, 0) &&
                    IsVec("[10<90]", 0, 10, 0) && IsVec("-[1,2,3]", -1, -2, -3) && IsVec("[2,4,6]/2", 1, 2, 3),
                "CAL: vector sum, scalar product, dot and cross products, polar and 2D vectors");
  d8test::Check(IsNum("dist([1,2,3],[4,6,3])", 5) && IsNum("ang([0,0],[1,1])", 45) && IsNum("ang([0,0],[-1,0])", 180) && IsNum("ang([0,0],[0,-1])", 270) &&
                    IsNum("ang([0,0,0],[1,0,0],[0,1,0])", 90) && IsNum("ang([0,0,0],[1,0,0],[1,1,0])", 45),
                "CAL: dist and ang (to the X axis, and at an apex)");
  d8test::Check(IsVec("ill([0,0],[4,4],[0,4],[4,0])", 2, 2, 0) && IsVec("ilp([0,0,5],[0,0,-5],[0,0,2],[1,0,2],[0,1,2])", 0, 0, 2) && IsVec("ilp([0,0,0],[4,4,4],[0,0,2],[1,0,2],[0,1,2])", 2, 2, 2),
                "CAL: ill meets two lines, ilp a line and a plane");
  d8test::Check(IsVec("mee([0,0,0],[2,4,6])", 1, 2, 3) && IsVec("nor([1,0,0])", 0, 1, 0) && IsVec("nor([0,0,0],[1,0,0],[0,1,0])", 0, 0, 1) && IsVec("nor([0,0,0],[0,1,0],[1,0,0])", 0, 0, -1),
                "CAL: mee and nor");
  d8test::Check(IsVec("pld([0,0,0],[10,0,0],3)", 3, 0, 0) && IsVec("pld([1,1],[1,5],2)", 1, 3, 0) && IsVec("plt([0,0,0],[10,0,0],0.25)", 2.5, 0, 0) && IsVec("plt([0,0,0],[10,0,0],1.5)", 15, 0, 0) &&
                    IsVec("vec([1,1,1],[4,5,1])", 3, 4, 0) && IsVec("vec1([1,1,1],[4,5,1])", 0.6, 0.8, 0),
                "CAL: pld, plt, vec and vec1");
  d8test::Check(IsVec("rot([1,0,0],[0,0,0],90)", 0, 1, 0) && IsVec("rot([2,1],[1,1],180)", 0, 1, 0) && IsVec("rot([1,0,0],[0,0,0],[0,0,1],90)", 0, 1, 0) && IsVec("rot([1,0,0],[0,0,0],[0,1,0],90)", 0, 0, -1),
                "CAL: rot about a point and about an axis");
  d8test::Check(IsNum("dist(mee([0,0],[4,0]),[2,3])", 3) && IsNum("ang([0,0],plt([0,0],[1,1],5))", 45) && IsVec("vec1([0,0],[3,4])*10", 6, 8, 0) && IsNum("1+2*dist([0,0],[3,4])", 11),
                "CAL: functions nest and mix with arithmetic");
  // cur and rad ask the application: two picks come back in order.
  std::vector<c2::V3> picks = {{0, 0, 0}, {3, 4, 0}};
  size_t next = 0;
  c2::CalHost host;
  host.cur = [&](c2::V3& p) { if (next >= picks.size()) return false; p = picks[next++]; return true; };
  host.rad = [](double& r) { r = 2.5; return true; };
  d8test::Check(IsNum("dist(cur,cur)", 5, 1e-9, &host) && IsNum("rad*2", 5, 1e-9, &host) && IsNum("rad+rad", 5, 1e-9, &host), "CAL: cur takes two picked points and rad a picked radius");
  d8test::Check(Fails("cur", &host) && Fails("cur") && Fails("rad") && c2::Calc("rad", &host).ok, "CAL: cur with no point left, and cur or rad without an application, are errors");
  // Negative controls.
  d8test::Check(Fails("1+") && Fails("foo(1)") && Fails("dist([0,0])") && Fails("dist(1,2)") && Fails("1/0") && Fails("[1,2,3,4]") && Fails("[1,2]+3") && Fails("sqrt(-1)") && Fails("2 3") && Fails("(1+2") &&
                    Fails("asin(2)") && Fails("[1,2]/[1,2]") && Fails("sin([1,2])") && Fails("[1,2]^2"),
                "CAL: syntax errors, unknown functions, wrong argument counts and types, and domain errors are refused");
  d8test::Check(Fails("ill([0,0],[1,0],[0,1],[1,1])") && Fails("ill([0,0,0],[1,0,0],[0,1,1],[0,2,1])") && Fails("ilp([0,0,0],[1,0,0],[0,0,1],[1,0,1],[0,1,1])") && Fails("ilp([0,0,0],[0,0,1],[0,0,0],[1,0,0],[2,0,0])") &&
                    Fails("nor([0,0,0],[1,0,0],[2,0,0])") && Fails("pld([1,1],[1,1],2)") && Fails("rot([1,0,0],[1,1,1],[1,1,1],10)"),
                "CAL: parallel or skew lines, a line parallel to the plane, collinear plane points and coincident points are errors");
  // H7 hardening. Oracles worked out by hand, none taken from the calculator.
  // Subtraction is left associative: 10 - 4 - 3 = 3, 2 - 3 x 4 = -10, 5 - -2 = 7, [5,7,9] - [4,5,6] = [1,2,3]; a vector times a number: [1,2,3] x 2 = [2,4,6]; 100 / 10 / 5 = 2 (left to right);
  // ".5 + .25" = 0.75, 2^-1 = 1/2, +5 = 5. A power with no real value is refused: (-8)^0.5 (a negative base with a fractional exponent) and 0^-1 (1/0). Domain edges are inclusive where the function exists:
  // asin(-1) = -90, acos(1) = 0, acos(-1) = 180, sqrt(0) = 0, ln(1) = 0, log(1) = 0, but acos(2), acos(-2), asin(-2), ln(0), ln(-1), log(0) and log(-1) have no value. r2d(pi) = 180 and d2r(180) = pi
  // (one function undoes the other, so the round trip alone cannot tell which is which). Apex angles: the lines to (1,1,1) and (2,2,2) from the origin are 0 apart, to (1,1,1) and (-1,-1,-1) 180 apart,
  // to (1,0,0) and (-1,1,0) 135 apart (cos = -1 / sqrt2). One argument or the wrong count: sin(1,2), sin() and the one element vector [1] are refused.
  d8test::Check(IsNum("10-4-3", 3) && IsNum("2-3*4", -10) && IsNum("5--2", 7) && IsVec("[5,7,9]-[4,5,6]", 1, 2, 3) && IsVec("[1,2,3]*2", 2, 4, 6) && IsNum("100/10/5", 2) && IsNum(".5+.25", 0.75) && IsNum("2^-1", 0.5) && IsNum("+5", 5),
                "CAL: subtraction is left associative for numbers and vectors, a vector times a number, left to right division, a leading decimal point, a negative exponent and a unary plus");
  d8test::Check(Fails("(-8)^0.5") && Fails("0^-1") && IsNum("asin(-1)", -90) && IsNum("acos(1)", 0) && IsNum("acos(-1)", 180) && IsNum("sqrt(0)", 0) && IsNum("ln(1)", 0) && IsNum("log(1)", 0) && Fails("acos(2)") && Fails("acos(-2)") && Fails("asin(-2)") &&
                    Fails("ln(0)") && Fails("ln(-1)") && Fails("log(0)") && Fails("log(-1)") && IsNum("r2d(3.14159265358979323846)", 180) && IsNum("d2r(180)", 3.14159265358979323846) && Fails("sin(1,2)") && Fails("sin()") && Fails("[1]"),
                "CAL: powers with no real value, inclusive domain edges, r2d and d2r each on their own, and wrong argument counts are handled");
  d8test::Check(IsNum("ang([0,0,0],[1,1,1],[2,2,2])", 0) && IsNum("ang([0,0,0],[1,1,1],[-1,-1,-1])", 180) && IsNum("ang([0,0,0],[1,0,0],[-1,1,0])", 135), "CAL: the angle at an apex between parallel, opposite and obtuse directions");
  // Intersections where the two lines are not crossed at the same fraction: (0,0)-(1,0) with (3,-1)-(3,5) meet at (3,0) (3 along the first line, 1/6 along the second); (0,0)-(2,2) with (10,0)-(10,3) meet at (10,10);
  // the line (0,0,0)-(1,1,1) meets the plane x + y + z = 6 (through (6,0,0), (0,6,0), (0,0,6)) at (2,2,2). The normal of [3,4] is [-0.8,0.6,0] (turn a quarter counter-clockwise, length 5);
  // 10 along (0,0)-(3,4) is [6,8,0].
  d8test::Check(IsVec("ill([0,0],[1,0],[3,-1],[3,5])", 3, 0, 0) && IsVec("ill([0,0],[2,2],[10,0],[10,3])", 10, 10, 0) && IsVec("ilp([0,0,0],[1,1,1],[6,0,0],[0,6,0],[0,0,6])", 2, 2, 2) && IsVec("nor([3,4])", -0.8, 0.6, 0) && IsVec("pld([0,0],[3,4],10)", 6, 8, 0),
                "CAL: ill, ilp, nor and pld on inputs where the two parameters differ");
  // Rotations: about a point the height is kept ([1,0,5] about (0,0,2) by 90 is [0,1,5]); an axis of length 5 turns like a unit axis ([1,0,0] about (0,0)-(0,0,5) by 90 is [0,1,0]); a point with a component along the axis keeps it
  // ([1,1,1] about the Z axis by 90 is [-1,1,1]); by 120 degrees about the diagonal (1,1,1) the X axis goes to the Y axis ([1,0,0] -> [0,1,0]); an axis through (1,1,0) along Z turns [2,1,0] to [1,2,0].
  d8test::Check(IsVec("rot([1,0,5],[0,0,2],90)", 0, 1, 5) && IsVec("rot([1,0,0],[0,0,0],[0,0,5],90)", 0, 1, 0) && IsVec("rot([1,1,1],[0,0,0],[0,0,1],90)", -1, 1, 1) && IsVec("rot([1,0,0],[0,0,0],[1,1,1],120)", 0, 1, 0) &&
                    IsVec("rot([2,1,0],[1,1,0],[1,1,1],90)", 1, 2, 0),
                "CAL: rotation keeps the height, normalises the axis and keeps the axial part; 120 degrees about the diagonal permutes the axes");
  // Different answers for different inputs (a constant would fail one of them).
  d8test::Check(!IsNum("dist([0,0],[3,4])", 6) && !IsNum("ang([0,0],[1,1])", 90) && IsNum("dist([0,0],[6,8])", 10) && IsNum("ang([0,0],[0,1])", 90) && c2::FormatCalValue(c2::Calc("[1,2,3]+[4,5,6]").value) == "[5,7,9]" &&
                    c2::FormatCalValue(c2::Calc("1/4").value) == "0.25",
                "CAL: results differ with the inputs and print as numbers and [x,y,z]");
}

// D8-AUTOCAD-CMDLINE-0101: "display the MODEMACRO value in the user-defined leftmost status bar area, either as constant text or as DIESEL macro expressions of
// the form $(func,arg1,arg2,...) that re-evaluate to reflect current state." (The statement is narrowed to the text the status area shows; drawing it is a separate row.)
// Hand-evaluated: 2 + 3 = 5, 3 x 4 = 12, 10 - 4 = 6, 10 / 4 = 2.5, 1 + 2 + 3 = 6; comparisons give 1 or 0; if picks by a non-zero condition; "hello" has length 5, substr
// from 2 for 3 is "ell", from 2 is "ello"; fix 3.7 = 3, fix -3.7 = -3; 6 and 3 = 0b110 & 0b011 = 2, or = 7, xor = 5. A quoted comma is part of the string: "a,b" has length 3.
// The macro "Layer: $(getvar,CLAYER)  $(if,$(getvar,ORTHOMODE),ORTHO,free)" reads the state each time: WALLS and ORTHO, then (state changed) DOORS and free.
D8_EXTRA_TEST(Sq6CadModemacroDiesel) {
  std::map<std::string, std::string> vars = {{"CLAYER", "WALLS"}, {"ORTHOMODE", "1"}};
  c2::DieselHost host;
  host.getvar = [&](const std::string& n, std::string& v) { const auto it = vars.find(n); if (it == vars.end()) return false; v = it->second; return true; };
  auto ev = [&](const std::string& s) { return c2::DieselEval(s, host).text; };
  d8test::Check(ev("$(+,2,3)") == "5" && ev("$(*,3,4)") == "12" && ev("$(-,10,4)") == "6" && ev("$(/,10,4)") == "2.5" && ev("$(+,1,2,3)") == "6", "MODEMACRO: arithmetic functions + * - /");
  d8test::Check(ev("$(=,2,2)") == "1" && ev("$(=,2,3)") == "0" && ev("$(<,2,3)") == "1" && ev("$(>,2,3)") == "0" && ev("$(!=,2,3)") == "1" && ev("$(<=,3,3)") == "1" && ev("$(>=,2,3)") == "0",
                "MODEMACRO: comparisons give 1 or 0");
  d8test::Check(ev("$(if,$(=,1,1),yes,no)") == "yes" && ev("$(if,0,yes,no)") == "no" && ev("$(if,0,yes)").empty() && ev("$(eq,abc,abc)") == "1" && ev("$(eq,abc,abd)") == "0", "MODEMACRO: if and eq");
  d8test::Check(ev("$(strlen,hello)") == "5" && ev("$(substr,hello,2,3)") == "ell" && ev("$(substr,hello,2)") == "ello" && ev("$(upper,abc)") == "ABC" && ev("$(lower,ABC)") == "abc" && ev("$(substr,hello,9)").empty(),
                "MODEMACRO: strlen, substr, upper, lower");
  d8test::Check(ev("$(fix,3.7)") == "3" && ev("$(fix,-3.7)") == "-3" && ev("$(and,6,3)") == "2" && ev("$(or,6,3)") == "7" && ev("$(xor,6,3)") == "5" && ev("$(strlen,\"a,b\")") == "3" && ev("$(eval,$(+,1,1))") == "2",
                "MODEMACRO: fix, bitwise and/or/xor, a quoted comma, eval");
  d8test::Check(ev("$(+,1,$(*,2,3))") == "7" && ev("x$(+,1,1)y$(+,2,2)z") == "x2y4z" && ev("price $5") == "price $5", "MODEMACRO: calls nest and sit inside constant text; a lone $ is plain text");
  const std::string macro = "Layer: $(getvar,CLAYER)  $(if,$(getvar,ORTHOMODE),ORTHO,free)";
  d8test::Check(c2::ModemacroText(macro, host) == "Layer: WALLS  ORTHO", "MODEMACRO: the first evaluation shows layer WALLS and ORTHO");
  vars["CLAYER"] = "DOORS";
  vars["ORTHOMODE"] = "0";
  d8test::Check(c2::ModemacroText(macro, host) == "Layer: DOORS  free", "MODEMACRO: after the state changed the same macro shows DOORS and free");
  d8test::Check(c2::ModemacroText("Plan A-101", host) == "Plan A-101" && c2::ModemacroText("", host).empty() && c2::DieselEval("Plan A-101", host).ok, "MODEMACRO: constant text is shown unchanged");
  // H7 hardening. Oracles by hand: with equal operands = <= >= are 1 and < > != are 0 (3 against 3); with 4 against 3, > >= != are 1 and < <= = are 0. Zero times minus five is zero, printed "0" (never "-0");
  // 0 - 5 = -5; 0.5 + 0.25 = 0.75. A variable that holds macro text, MACRO = "$(+,1,1)", is returned as that text by getvar and only $(eval) turns it into the value 2.
  vars["MACRO"] = "$(+,1,1)";
  d8test::Check(ev("$(=,3,3)") == "1" && ev("$(<=,3,3)") == "1" && ev("$(>=,3,3)") == "1" && ev("$(<,3,3)") == "0" && ev("$(>,3,3)") == "0" && ev("$(!=,3,3)") == "0" &&
                    ev("$(>,4,3)") == "1" && ev("$(>=,4,3)") == "1" && ev("$(!=,4,3)") == "1" && ev("$(<,4,3)") == "0" && ev("$(<=,4,3)") == "0" && ev("$(=,4,3)") == "0",
                "MODEMACRO: each comparison on equal operands and on a larger left operand");
  d8test::Check(ev("$(*,0,-5)") == "0" && ev("$(-,0,5)") == "-5" && ev("$(+,0.5,0.25)") == "0.75" && ev("$(getvar,MACRO)") == "$(+,1,1)" && ev("$(eval,$(getvar,MACRO))") == "2",
                "MODEMACRO: zero is printed without a sign, decimals print as decimals, and eval evaluates the text it is given");
  // Negative controls: invalid macros give $? and are flagged, they never throw or show a stale value.
  d8test::Check(ev("$(foo,1)") == "$?" && !c2::DieselEval("$(foo,1)", host).ok && ev("$(+,1)") == "$?" && ev("$(+,a,2)") == "$?" && ev("$(/,1,0)") == "$?" && ev("$(+,1,2") == "$?" && !c2::DieselEval("$(+,1,2", host).ok &&
                    ev("$(getvar,NOSUCHVAR)") == "$?" && ev("$(substr,abc,0)") == "$?" && ev("$(if,x,a,b)") == "$?",
                "MODEMACRO: unknown functions, wrong argument counts, non-numbers, division by zero, an unclosed call and unknown variables give $?");
  d8test::Check(ev("$(+,2,3)") != "6" && ev("$(*,3,4)") != "7" && ev("$(substr,hello,2,3)") != "hel", "MODEMACRO: results are computed, not constant");
}

}  // namespace
