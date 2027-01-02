// SQ11 script squad: helpers on top of the SQ8 AutoLISP harness (sq8_script_harness.h): a point checker, a scripted-input host and a
// system-variable host. Expected values are always written in the tests from the language definition and mathematics, never from a
// run of the interpreter.
#pragma once

#include "sq8_script_harness.h"

#include <deque>
#include <map>
#include <string>
#include <vector>

namespace sq11 {

using namespace sq8;

// A list of exactly want.size() numbers, each within tol; when real_xy is set the first two must be reals (not integers).
inline void ExpectPoint(Interp& in, const char* row, const std::string& expr, const std::vector<double>& want, double tol, bool real_xy = true) {
  const Outcome o = Run(in, expr);
  bool ok = !o.threw && o.v.t == Value::T::List && o.v.l && o.v.l->size() == want.size();
  std::string w = "(";
  for (double x : want) w += std::to_string(x) + " ";
  w += ")";
  if (ok) {
    for (size_t k = 0; k < want.size(); ++k) {
      const Value& e = (*o.v.l)[k];
      const bool num = e.t == Value::T::Int || e.t == Value::T::Real;
      const double d = e.t == Value::T::Int ? static_cast<double>(e.i) : e.r;
      if (!num || std::fabs(d - want[k]) > tol) ok = false;
      if (real_xy && k < 2 && e.t != Value::T::Real) ok = false;
    }
  }
  Report(ok, row, expr, w + " +-" + std::to_string(tol), Show(o));
}

// A host whose typed input comes from a queue (the get* functions read it) and which records the prompts it was asked with.
struct ScriptedInput {
  std::deque<std::string> queue;
  std::vector<std::string> prompts;
  std::vector<char> kinds;
  void Attach(Interp& in) {
    in.host.next_input = [this](const std::string& prompt, char kind) -> std::optional<std::string> {
      prompts.push_back(prompt);
      kinds.push_back(kind);
      if (queue.empty()) return std::nullopt;
      std::string s = queue.front();
      queue.pop_front();
      return s;
    };
  }
};

// A host with a small table of integer-valued system variables (getvar / setvar).
struct SysVars {
  std::map<std::string, long long> vars;
  void Attach(Interp& in) {
    in.host.getvar = [this](const std::string& name, dino8::lisp::DxfItem& out) {
      auto it = vars.find(name);
      if (it == vars.end()) return false;
      out.k = dino8::lisp::DxfItem::K::Int;
      out.i = it->second;
      return true;
    };
    in.host.setvar = [this](const std::string& name, const dino8::lisp::DxfItem& v) -> std::string {
      if (v.k != dino8::lisp::DxfItem::K::Int) return "an integer is needed";
      vars[name] = v.i;
      return "";
    };
  }
};

}  // namespace sq11
