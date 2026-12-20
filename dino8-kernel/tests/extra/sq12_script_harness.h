// SQ12 script squad: helpers on top of the SQ11 harness (sq11_script_harness.h). Expected values are written in the tests from the language
// definition and mathematics, never from a run of the interpreter.
#pragma once

#include "sq11_script_harness.h"

namespace sq12 {

using namespace sq11;

// One expression with the exact result "T" or "nil" (the only two truth values the runtime prints).
inline void ExpectTruth(Interp& in, const char* row, const std::string& expr, bool want) {
  if (want) ExpectT(in, row, expr); else ExpectNil(in, row, expr);
}

// The expression is refused with an error whose text contains `part` (the reason, not merely the fact of a refusal).
inline void ExpectErrorHas(Interp& in, const char* row, const std::string& expr, const std::string& part) {
  const Outcome o = Run(in, expr);
  Report(o.threw && o.what.find(part) != std::string::npos, row, expr, "an error mentioning \"" + part + "\"", Show(o));
}

// The interpreter must stay usable after a refused call: evaluates `probe` (written to give `want` when printed) after the refusal.
inline void ExpectErrorThen(Interp& in, const char* row, const std::string& bad, const std::string& probe, const std::string& want) {
  ExpectError(in, row, bad);
  ExpectPrinted(in, row, probe, want);
}

}  // namespace sq12
