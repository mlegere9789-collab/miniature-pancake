// SQ8 script squad: a small table-driven harness over the AutoLISP-style interpreter (dino8-app/src/script/Lisp.cpp, compiled into the
// kernel test binary under DINO8_TEST_HAS_APP_DRAFTING). Each Expect* call evaluates one expression in a fresh-or-shared interpreter and
// compares with a value written in the test from the language definition and mathematics (never from a run of the interpreter).
#pragma once

#include "script/Lisp.h"
#include "test_registry.h"

#include <cmath>
#include <string>
#include <vector>

namespace sq8 {

using dino8::lisp::Interp;
using dino8::lisp::LispError;
using dino8::lisp::Value;

struct Outcome {
  bool threw = false;
  std::string what;
  Value v;
};

inline Outcome Run(Interp& in, const std::string& expr) {
  Outcome o;
  try {
    o.v = in.EvalText(expr);
  } catch (const LispError& e) {
    o.threw = true;
    o.what = e.what();
  }
  return o;
}

inline void Report(bool ok, const std::string& row, const std::string& expr, const std::string& want, const std::string& got) {
  const std::string label = row + ": " + expr + " -> " + want + (ok ? "" : "   [got " + got + "]");
  d8test::Check(ok, label.c_str());
}

inline std::string Show(const Outcome& o) { return o.threw ? "error: " + o.what : Interp::Format(o.v, true) + " (type " + std::to_string(static_cast<int>(o.v.t)) + ")"; }

// An integer value (not a real).
inline void ExpectInt(Interp& in, const char* row, const std::string& expr, long long want) {
  const Outcome o = Run(in, expr);
  Report(!o.threw && o.v.t == Value::T::Int && o.v.i == want, row, expr, "integer " + std::to_string(want), Show(o));
}
// A real value (not an integer) within tol of want.
inline void ExpectReal(Interp& in, const char* row, const std::string& expr, double want, double tol) {
  const Outcome o = Run(in, expr);
  Report(!o.threw && o.v.t == Value::T::Real && std::fabs(o.v.r - want) <= tol, row, expr, "real " + std::to_string(want) + " +-" + std::to_string(tol), Show(o));
}
// A string with exactly these bytes.
inline void ExpectStr(Interp& in, const char* row, const std::string& expr, const std::string& want) {
  const Outcome o = Run(in, expr);
  Report(!o.threw && o.v.t == Value::T::Str && o.v.s == want, row, expr, "string \"" + want + "\"", Show(o));
}
inline void ExpectNil(Interp& in, const char* row, const std::string& expr) {
  const Outcome o = Run(in, expr);
  Report(!o.threw && o.v.t == Value::T::Nil, row, expr, "nil", Show(o));
}
inline void ExpectT(Interp& in, const char* row, const std::string& expr) {
  const Outcome o = Run(in, expr);
  Report(!o.threw && o.v.t == Value::T::True, row, expr, "T", Show(o));
}
// The value as the command line prints it (prin1 form): lists, symbols, mixed values.
inline void ExpectPrinted(Interp& in, const char* row, const std::string& expr, const std::string& want) {
  const Outcome o = Run(in, expr);
  Report(!o.threw && Interp::Format(o.v, true) == want, row, expr, want, Show(o));
}
// The expression is refused with an error.
inline void ExpectError(Interp& in, const char* row, const std::string& expr) {
  const Outcome o = Run(in, expr);
  Report(o.threw, row, expr, "an error", Show(o));
}

}  // namespace sq8
