// SQ22 r4 second repair test for cad2d_expr.h (rows D8-AUTOCAD-SNAP-0031 and D8-AUTOCAD-CMDLINE-0101): signs after blanks, and the report of an unknown function. By hand: 2 * -3 = -6;
// 2 - -3 = 5; 4 / - 2 = -2; 2 ^ -1 = 1/2; - - 2 = 2; 2 * + 3 = 6; a sign after leading blanks keeps its meaning (" -2" = -2).
#include <cmath>
#include <string>

#include "dino8/kernel/cad2d_expr.h"
#include "test_registry.h"

namespace c2 = dino8::kernel::cad2d;

namespace {
bool Is(const std::string& e, double want) {
  const c2::CalResult r = c2::Calc(e);
  return r.ok && !r.value.is_vec && std::fabs(r.value.n - want) < 1e-12;
}
}  // namespace

D8_EXTRA_TEST(Sq22R4CadCalcSignsAfterBlanksAndUnknownFunctionReport) {
  d8test::Check(Is("2 * -3", -6) && Is("2 - -3", 5) && Is("4 / - 2", -2) && Is("2 ^ -1", 0.5) && Is("- - 2", 2) && Is("2 * + 3", 6) && Is(" -2", -2) && Is("   +2", 2),
                "CAL: a sign after blanks, after an operator and after another sign is a sign");
  const c2::CalResult r = c2::Calc("foo(1)");
  d8test::Check(!r.ok && r.error.find("foo") != std::string::npos, "CAL: an unknown function is refused and the report names it");
}

// D8-AUTOCAD-CMDLINE-0101: a quoted argument loses its quotes, also when nothing is inside them: the text "" is no characters, so strlen of "" is 0 (not 2) and strlen of "a" is 1.
D8_EXTRA_TEST(Sq22R4CadDieselEmptyQuotedArgumentIsNoCharacters) {
  c2::DieselHost host;
  auto ev = [&](const std::string& s) { return c2::DieselEval(s, host).text; };
  d8test::Check(ev("$(strlen,\"\")") == "0" && ev("$(strlen,\"a\")") == "1", "MODEMACRO: the quotes of a quoted argument are not part of its text, an empty pair gives length 0");
}

// D8-AUTOCAD-CMDLINE-0101, error markers (DieselEvalMarked): a call with a wrong argument count shows the name of ITS OWN function, also after a nested call inside it was evaluated:
// $(strlen,$(+,1,2),3) evaluates the inner call to 3 first, then strlen has two arguments instead of one, so the text is $(strlen,??); an unknown function inside the argument list of
// another is marked with its own name: $(if,1,$(nosuch,1)) is $(nosuch)??; a call without any name stays $?.
D8_EXTRA_TEST(Sq22R4CadDieselMarkersNameTheFunctionThatFailed) {
  c2::DieselHost host;
  auto ev = [&](const std::string& s) { return c2::DieselEvalMarked(s, host).text; };
  d8test::Check(ev("$(strlen,$(+,1,2),3)") == "$(strlen,?" "?)", "marked: a wrong argument count after a nested call names the outer function");
  d8test::Check(ev("$(strlen,a,b)") == "$(strlen,?" "?)" && ev("$(nosuch,1)") == "$(nosuch)?" "?", "marked: a wrong count and an unknown function name themselves");
  d8test::Check(ev("$(if,1,$(nosuch,1))") == "$(nosuch)?" "?" && ev("$(,1,2)") == "$?", "marked: an unknown function in an argument is named; a call without a name is $?");
}
