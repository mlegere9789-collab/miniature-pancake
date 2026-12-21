// SQ16 drafting: the DIESEL evaluator with error markers embedded in its output (cad2d_expr.h, DieselEvalMarked). Every expected text is worked out on paper from
// the rule of the row: $? for a syntax error, $(name,??) for bad arguments, $(name)?? for an unknown function, $(++) for truncated oversize output.
#include <string>

#include "dino8/kernel/cad2d_expr.h"
#include "test_registry.h"

namespace {
namespace c2 = dino8::kernel::cad2d;

c2::DieselHost Host() {
  c2::DieselHost h;
  h.getvar = [](const std::string& n, std::string& v) {
    if (n == "USERI1") { v = "5"; return true; }
    if (n == "DWGNAME") { v = "plan.dwg"; return true; }
    return false;
  };
  return h;
}
// The markers, written so that no "?" "?)" or "?" "?" run is read as a trigraph.
std::string M(const std::string& name) { return "$(" + name + ",?" + "?)"; }
std::string U(const std::string& name) { return "$(" + name + ")?" + "?"; }
std::string Ev(const std::string& t, size_t max = 2048) { return c2::DieselEvalMarked(t, Host(), max).text; }
bool Ok(const std::string& t) { return c2::DieselEvalMarked(t, Host()).ok; }

// D8-AUTOCAD-CMDLINE-0106: "Dino 8's DIESEL evaluator must embed error markers in its output instead of failing: $? for syntax errors, $(func,??) for bad arguments, $(func)?? for unknown functions
// and $(++) for truncated oversize output."
// By hand. Unknown functions: "$(nosuchfn,1)" is "$(nosuchfn)??", "$(NoSuch)" "$(NoSuch)??" (the name as typed), "$(foo,1,2)" "$(foo)??". Bad arguments: "$(+,1)" (one operand) is "$(+,??)", "$(+,1,x)" the same,
// "$(/,1,0)" "$(/,??)", "$(getvar,NOSUCH)" "$(getvar,??)", "$(substr,abc,0)" "$(substr,??)", "$(if,x,a,b)" "$(if,??)", "$(upper)" "$(upper,??)", "$(eq,1)" "$(eq,??)". Syntax: "$(+,1" is "$?", "$()" is "$?",
// "A$(+,1,2)B$(+,1" is "A3B$?" (the text before the broken call is kept, the rest is dropped). The evaluation goes on after an error: "A$(foo,1)B$(+,1)C$(+,1,2)D" is "A" + U("foo") + "B" + M("+") + "C3D". Nested: "$(+,1,$(foo))" is
// "$(+,??)" (the inner call gives the text $(foo)?? which is no number) and "$(strlen,$(foo))" is 8, the length of "$(foo)??". Valid text is as it was and has no marker: "$(+,1,2)" is 3, "abc" is abc, "$(getvar,USERI1)" is 5.
// Oversize: with a limit of 20 characters a text of exactly 20 stays and one of 21 becomes the first 15 characters plus "$(++)" (20 characters); the limit applies to the evaluated text: "$(upper," + 30 letters + ")" gives 15 capital
// letters and "$(++)". With the default limit of 2048: 2048 characters stay and 2049 are cut to 2043 + "$(++)". The flag `ok` is false exactly when a marker is in the text.
D8_EXTRA_TEST(Sq16DieselErrorMarkersInOutput) {
  d8test::Check(Ev("$(nosuchfn,1)") == U("nosuchfn") && Ev("$(NoSuch)") == U("NoSuch") && Ev("$(foo,1,2)") == U("foo"), "unknown functions: the unknown-function marker with the name as typed");
  d8test::Check(Ev("$(+,1)") == M("+") && Ev("$(+,1,x)") == M("+") && Ev("$(/,1,0)") == M("/") && Ev("$(getvar,NOSUCH)") == M("getvar") && Ev("$(substr,abc,0)") == M("substr") &&
                    Ev("$(if,x,a,b)") == M("if") && Ev("$(upper)") == M("upper") && Ev("$(eq,1)") == M("eq"),
                "bad arguments: the bad-argument marker");
  d8test::Check(Ev("$(+,1") == "$?" && Ev("$()") == "$?" && Ev("A$(+,1,2)B$(+,1") == "A3B$?" && Ev("$(") == "$?", "syntax errors: $? and the rest of the text is dropped");
  d8test::Check(Ev("A$(foo,1)B$(+,1)C$(+,1,2)D") == "A" + U("foo") + "B" + M("+") + "C3D", "the evaluation goes on after an error");
  d8test::Check(Ev("$(+,1,$(foo))") == M("+") && Ev("$(strlen,$(foo))") == "8" && Ev("$(*,2,$(+,1,2))") == "6" && Ev("$(*,2,$(+,1))") == M("*"), "nested calls: the inner marker is text for the outer call");
  d8test::Check(Ev("$(+,1,2)") == "3" && Ev("abc") == "abc" && Ev("$(getvar,USERI1)") == "5" && Ev("$(if,1,yes,no)") == "yes" && Ev("x$(getvar,DWGNAME)y") == "xplan.dwgy" && Ev("") == "", "valid text is as it was");
  d8test::Check(!Ok("$(foo,1)") && !Ok("$(+,1)") && !Ok("$(+,1") && Ok("$(+,1,2)") && Ok("abc") && Ok(""), "ok is false exactly when a marker is in the text");
  const std::string t20(20, 'a'), t21(21, 'a');
  d8test::Check(Ev(t20, 20) == t20 && Ev(t21, 20) == std::string(15, 'a') + "$(++)" && Ev(t21, 20).size() == 20, "oversize with a limit of 20: 20 stay, 21 are cut to 15 and the marker");
  d8test::Check(Ev("$(upper," + std::string(30, 'a') + ")", 20) == std::string(15, 'A') + "$(++)", "the limit applies to the evaluated text");
  c2::DieselResult r20 = c2::DieselEvalMarked(t20, Host(), 20), r21 = c2::DieselEvalMarked(t21, Host(), 20);
  d8test::Check(r20.ok && !r21.ok, "a cut text is not ok, an exact fit is");
  const std::string a(2048, 'b'), b(2049, 'b');
  d8test::Check(Ev(a) == a && Ev(b) == std::string(2043, 'b') + "$(++)" && Ev(b).size() == 2048 && Ev(std::string(5000, 'c')).size() == 2048, "the default limit is 2048 characters");
  // Control: the plain evaluator still gives the bare $? for the same errors.
  d8test::Check(c2::DieselEval("$(foo,1)", Host()).text == "$?" && c2::DieselEval("$(+,1)", Host()).text == "$?" && c2::DieselEval("$(+,1,2)", Host()).text == "3", "the plain evaluator is unchanged");
}

}  // namespace
