// SQ22 r3 test repair for the script rows on QC hold (see parity/qc/w22_r3_gate): extra assertions with independent oracles.
//
// D8-AUTOCAD-LISP-0136 (command) and D8-AUTOCAD-LISP-0314 (vl-cmdf): "a command line that refuses the input is an error" and "a bad argument starts nothing". The earlier tests
// only asked that SOME error is raised. These ask for the reason: an error that is raised because the command line refused the pieces names the COMMAND (the first piece) and not
// one of its answers, a first argument that is not a command name is shown as written (a list holding a string keeps the quotes of the string), and a bad argument is named with
// the function it was given to and the value (a symbol is printed in upper case, as AutoLISP prints it).
// Worked by hand: (command "._line" "0,0") with a command line that refuses -> "command failed: ._line" (the first piece, not "0,0"); (command '("a")) -> the argument is a list, not a name:
// "command failed: (\"a\")"; (command "x" 'center) -> "bad argument type in command: CENTER"; the same for vl-cmdf.
#ifdef DINO8_TEST_HAS_APP_DRAFTING

#include "sq12_script_harness.h"

namespace {
using namespace sq12;
}

D8_EXTRA_TEST(Sq22R3CommandAndVlCmdfNameTheCommandAndTheBadArgumentInTheirErrors) {
  Interp in;
  const char* row = "LISP-0136/0314 messages";
  std::vector<std::vector<std::string>> calls;
  bool accept = true;
  in.host.command = [&](const std::vector<std::string>& parts) {
    calls.push_back(parts);
    return accept;
  };
  for (const char* fn : {"command", "vl-cmdf"}) {
    const std::string f = fn;
    accept = false;
    ExpectErrorHas(in, row, "(" + f + " \"._line\" \"0,0\")", "command failed: ._line");
    ExpectErrorHas(in, row, "(" + f + " \"regen\")", "command failed: regen");
    accept = true;
    calls.clear();
    ExpectErrorHas(in, row, "(" + f + " '(\"a\"))", "command failed: (\"a\")");
    ExpectErrorHas(in, row, "(" + f + " 5 \"x\")", "command failed: 5");
    ExpectErrorHas(in, row, "(" + f + " \"x\" 'center)", "bad argument type in " + f + ": CENTER");
    ExpectErrorHas(in, row, "(" + f + " \"x\" '(1 2 3 4))", "invalid point list in " + f);
    ExpectErrorHas(in, row, "(" + f + " \"x\" '(\"a\" 1))", "bad argument type: point coordinates in " + f);
    Report(calls.empty(), row, f + " bad arguments", "the command line was never called", std::to_string(calls.size()));
  }
}

#endif  // DINO8_TEST_HAS_APP_DRAFTING
