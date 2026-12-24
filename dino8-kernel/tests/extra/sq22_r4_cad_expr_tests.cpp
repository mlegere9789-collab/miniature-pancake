// SQ22 r4 repair tests for the kernel header cad2d_expr.h (rows D8-AUTOCAD-SNAP-0031 inline calculator, D8-AUTOCAD-CMDLINE-0101 MODEMACRO). Every expected value is
// derived on paper in the comment above its test; none is read back from the code under test.
#include <cmath>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_expr.h"
#include "test_registry.h"

namespace {

namespace c2 = dino8::kernel::cad2d;

bool NumIs(const std::string& expr, double want, double tol = 1e-9) {
  const c2::CalResult r = c2::Calc(expr);
  return r.ok && !r.value.is_vec && std::fabs(r.value.n - want) <= tol;
}
bool VecIs(const std::string& expr, double x, double y, double z, double tol = 1e-9) {
  const c2::CalResult r = c2::Calc(expr);
  return r.ok && r.value.is_vec && std::fabs(r.value.v.x - x) <= tol && std::fabs(r.value.v.y - y) <= tol && std::fabs(r.value.v.z - z) <= tol;
}

}  // namespace

// D8-AUTOCAD-SNAP-0031. Hand values: blanks around an expression do not matter (1 + 2 = 3 with two blanks after and before); a polar element written with blanks
// "[10 <90]" is (10 cos 90, 10 sin 90) = (0, 10, 0) and "[ 3 , 4 ]" is (3, 4, 0); a distance and an angle take points, so a number in either place is refused (dist [1,2,3] 5,
// dist 5 [1,2,3], ang [0,0] [1,1] 5); a result of zero is printed without a sign ("-0" evaluates to minus zero, printed 0; the vector [-0,1] prints [0,1,0]).
D8_EXTRA_TEST(Sq22R4CadCalcBlanksPointArgumentsAndNegativeZero) {
  d8test::Check(NumIs("1+2  ", 3) && NumIs("  1+2", 3) && NumIs("  1 + 2  ", 3), "CAL: blanks around an expression are ignored");
  d8test::Check(VecIs("[10 <90]", 0, 10, 0) && VecIs("[ 3 , 4 ]", 3, 4, 0) && VecIs("[ 10 < 90 ]", 0, 10, 0), "CAL: blanks inside a vector or a polar element are ignored");
  d8test::Check(!c2::Calc("dist([1,2,3],5)").ok && !c2::Calc("dist(5,[1,2,3])").ok && !c2::Calc("ang([0,0],[1,1],5)").ok && !c2::Calc("dist([1,2,3])").ok,
                "CAL: dist and ang refuse a number where a point is wanted and a wrong argument count");
  d8test::Check(c2::Calc("dist([1,2,3],[4,6,3])").ok && NumIs("dist([1,2,3],[4,6,3])", 5), "CAL: dist of two points still works (5)");
  d8test::Check(c2::FormatCalValue(c2::Calc("-0").value) == "0" && c2::FormatCalValue(c2::Calc("[-0,1]").value) == "[0,1,0]" && c2::FormatCalValue(c2::Calc("[1,-0,-0]").value) == "[1,0,0]",
                "CAL: minus zero prints as 0 in a number and in every element of a vector");
  d8test::Check(!c2::Calc("1+").ok && !c2::Calc("1 2").ok && !c2::Calc("(1+2").ok && !c2::Calc("[1,2,3,4]").ok && !c2::Calc("[1]").ok && !c2::Calc("[[1,2],3]").ok && !c2::Calc("[1,[2,3]]").ok &&
                    !c2::Calc("[1<[2,3]]").ok,
                "CAL: incomplete, trailing, unbalanced and mixed vector expressions are refused");
}

// D8-AUTOCAD-CMDLINE-0101. Hand values: arguments padded with blanks count as the number inside them ($(+, 5 , 3 ) = 8), a function name padded with blanks is the name
// ($( + ,2,3) = 5), a blank argument is no number ($(+, ,3) is $?); a variable name padded with blanks is looked up by the name ($(getvar, CLAYER ) = WALLS); a comma inside
// parentheses or inside quotes belongs to the argument (strlen of (a,b) is 5, of "a)b" is 3); substr counts from 1: from 5 of hello is o, from 6 nothing, from 2 for 100 is ello,
// for 0 nothing; 1 / 3 = 0.3333333333 (ten significant digits); 1000000 x 100000000 = 1e14 prints in full; and and bitwise of 6.9 and 3 truncates 6.9 to 6: 2; without a host that
// knows variables getvar gives $?.
D8_EXTRA_TEST(Sq22R4CadDieselPaddedArgumentsNestingAndSubstrEdges) {
  std::map<std::string, std::string> vars = {{"CLAYER", "WALLS"}};
  c2::DieselHost host;
  host.getvar = [&](const std::string& n, std::string& v) { const auto it = vars.find(n); if (it == vars.end()) return false; v = it->second; return true; };
  auto ev = [&](const std::string& s) { return c2::DieselEval(s, host).text; };
  d8test::Check(ev("$(+, 5 , 3 )") == "8" && ev("$( + ,2,3)") == "5" && ev("$(+,\t5,3)") == "8", "MODEMACRO: blanks around arguments and the function name are ignored");
  d8test::Check(ev("$(+, ,3)") == "$?" && ev("$(+,,3)") == "$?", "MODEMACRO: a blank or empty argument is no number");
  d8test::Check(ev("$(getvar, CLAYER )") == "WALLS" && ev("$(getvar,CLAYER,x)") == "$?", "MODEMACRO: a variable name padded with blanks is found; an extra argument is refused");
  c2::DieselHost none;
  d8test::Check(c2::DieselEval("$(getvar,CLAYER)", none).text == "$?" && !c2::DieselEval("$(getvar,CLAYER)", none).ok, "MODEMACRO: a host that knows no variables gives $?");
  d8test::Check(ev("$(strlen,(a,b))") == "5" && ev("$(strlen,\"a)b\")") == "3" && ev("$(strlen,\"a,b\")") == "3", "MODEMACRO: a comma inside parentheses or quotes belongs to the argument");
  d8test::Check(ev("$(substr,hello,5)") == "o" && ev("$(substr,hello,6)").empty() && ev("$(substr,hello,2,100)") == "ello" && ev("$(substr,hello,2,0)").empty() && ev("$(substr,hello,1,5)") == "hello" &&
                    ev("$(substr,hello,-1)") == "$?" && ev("$(substr,hello,2,-1)") == "$?",
                "MODEMACRO: substr edges: the last character, one past the end, a long length, a zero length, whole text, a negative start or length");
  d8test::Check(ev("$(/,1,3)") == "0.3333333333" && ev("$(*,1000000,100000000)") == "100000000000000" && ev("$(and,6.9,3)") == "2" && ev("$(<,0.5,0.25)") == "0" && ev("$(>,0.5,0.25)") == "1",
                "MODEMACRO: ten significant digits, large whole numbers in full, truncation in bitwise functions, decimal comparisons");
  d8test::Check(ev("$(fix,abc)") == "$?" && ev("$(fix,1,2)") == "$?" && ev("$(eq,a)") == "$?" && ev("$(if,1)") == "$?" && ev("$(if,1,a,b,c)") == "$?" && ev("$(if,2,yes,no)") == "yes" && ev("$(if,-1,yes,no)") == "yes",
                "MODEMACRO: wrong argument counts and non-numbers give $?; any non-zero condition is true");
}
