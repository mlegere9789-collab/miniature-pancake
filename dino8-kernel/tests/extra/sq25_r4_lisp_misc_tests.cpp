// SQ25 r4 test-repair squad, small additions for rows of the AutoLISP-style runtime (dino8-app/src/script/Lisp.cpp, compiled into this binary): D8-AUTOCAD-SPLIT-9927 (vl-cmdf with no
// argument) and D8-AUTOCAD-SPLIT-9928 (command with no argument). The earlier tests check that a host that cannot cancel refuses the call with an error "not available"; these check that
// the error names the function that was called, which is what tells a script author which call failed.
#ifdef DINO8_TEST_HAS_APP_DRAFTING

#include "sq12_script_harness.h"

namespace {
using namespace sq12;
}

// Oracle: the usual diagnostic convention of the runtime: an error that refuses a call begins with the name of the function (compare "bad argument type: ... in close", "can't open file", "too
// few arguments to ..."). The host here has no request to cancel a command; (command) must say that command is not available and (vl-cmdf) that vl-cmdf is not; the one must not name the other.
D8_EXTRA_TEST(Sq25R4TheRefusalOfACancelNamesTheFunctionThatWasCalled) {
  Interp bare;
  const char* row = "SPLIT-9927/9928 refusal text";
  const Outcome c = Run(bare, "(command)");
  d8test::Check(c.threw && c.what.rfind("command ", 0) == 0 && c.what.find("not available") != std::string::npos && c.what.find("vl-cmdf") == std::string::npos, ("(command) names command: " + Show(c)).c_str());
  const Outcome v = Run(bare, "(vl-cmdf)");
  d8test::Check(v.threw && v.what.rfind("vl-cmdf ", 0) == 0 && v.what.find("not available") != std::string::npos, ("(vl-cmdf) names vl-cmdf: " + Show(v)).c_str());
  ExpectErrorThen(bare, row, "(command)", "(+ 2 2)", "4");
  ExpectErrorThen(bare, row, "(vl-cmdf)", "(+ 3 3)", "6");
  // with arguments and no command line the call is refused too, and the text names the function in the same way
  const Outcome ca = Run(bare, "(command \"_line\")");
  const Outcome va = Run(bare, "(vl-cmdf \"_line\")");
  d8test::Check(ca.threw && ca.what.rfind("command ", 0) == 0 && va.threw && va.what.rfind("vl-cmdf ", 0) == 0, ("with arguments: " + Show(ca) + " / " + Show(va)).c_str());
}

#endif  // DINO8_TEST_HAS_APP_DRAFTING
