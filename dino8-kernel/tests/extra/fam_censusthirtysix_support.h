// Support for the censusthirtysix family: table-driven scripts for the AutoLISP-style list functions, the DIESEL expression functions and the
// object model reached with the vla- functions (application, document, model space and the drawing objects). Every expected value comes from the
// generated data header (computed by tools/xo/family_harness/gen_censusthirtysix.py from closed-form mathematics and the plain definitions written
// in the generator); nothing here computes an expected value from the code under test. The entity store below is a test fixture standing in for
// the host: it keeps the groups the interpreter hands it and gives the next whole number as the entity name.
#pragma once

#ifdef DINO8_TEST_HAS_APP_DRAFTING

#include "script/Lisp.h"
#include "dino8/kernel/cad2d_expr.h"
#include "test_registry.h"

#include <cmath>
#include <cstdlib>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace fam_censusthirtysix {

using dino8::lisp::DxfItem;
using dino8::lisp::Interp;
using dino8::lisp::LispError;
using dino8::lisp::Value;

// One step of a script. kind: x run (must not fail), i whole number, r real (tol), s string, n nil, t T, p printed form, e error mentioning text,
// L list of numbers (text = the numbers separated by blanks), b T/nil from the flag, u run the expression then expect `flag` redraw requests at the host,
// d diesel text (text = expected result, flag = all calls fine), h the same with a host that has no variable lookup, M the same with the marked evaluator.
struct Step {
  char kind;
  const char* expr;
  const char* text;
  double num;
  double tol;
  long long flag;
};
struct Group {
  const char* name;
  const Step* steps;
  size_t count;
};

struct Store {
  std::map<long long, std::vector<DxfItem>> ents;
  std::vector<long long> order;
  long long next = 100;
  long long updates = 0;
};

inline std::string HexName(long long id) {
  char b[32];
  std::snprintf(b, sizeof b, "%llX", static_cast<unsigned long long>(id));
  return b;
}

inline void Attach(Interp& in, Store& st) {
  in.host.ent_make = [&st](const std::vector<DxfItem>& items) -> std::string {
    // a host gives every new object its own name and handle: groups naming either are refused (the fixture's contract)
    for (const DxfItem& d : items)
      if (d.code == -1 || d.code == 5) return "the entity name and handle are assigned by the host";
    const long long id = st.next++;
    std::vector<DxfItem> g;
    DxfItem nm;
    nm.code = -1;
    nm.k = DxfItem::K::Int;
    nm.i = id;
    g.push_back(nm);
    g.insert(g.end(), items.begin(), items.end());
    DxfItem h;
    h.code = 5;
    h.k = DxfItem::K::Str;
    h.s = HexName(id);
    g.push_back(h);
    st.ents[id] = g;
    st.order.push_back(id);
    return "";
  };
  in.host.last_entity = [&st]() -> std::optional<long long> {
    if (st.order.empty()) return std::nullopt;
    return st.order.back();
  };
  in.host.all_entities = [&st]() { return st.order; };
  in.host.ent_get = [&st](long long id, std::vector<DxfItem>& out) {
    auto it = st.ents.find(id);
    if (it == st.ents.end()) return false;
    out = it->second;
    return true;
  };
  in.host.ent_mod = [&st](long long id, const std::vector<DxfItem>& items) -> std::string {
    auto it = st.ents.find(id);
    if (it == st.ents.end()) return "no such entity";
    it->second = items;
    return "";
  };
  in.host.ent_del = [&st](long long id) {
    auto it = st.ents.find(id);
    if (it == st.ents.end()) return false;
    st.ents.erase(it);
    for (size_t k = 0; k < st.order.size(); ++k)
      if (st.order[k] == id) { st.order.erase(st.order.begin() + static_cast<long>(k)); break; }
    return true;
  };
  in.host.ent_upd = [&st](long long id) {
    ++st.updates;
    return st.ents.count(id) > 0;
  };
}

inline bool Near(double got, double want, double tol) { return std::fabs(got - want) <= tol * std::fmax(1.0, std::fabs(want)); }

inline std::string Shown(bool threw, const std::string& what, const Value& v) {
  return threw ? "error: " + what : Interp::Format(v, true) + " (type " + std::to_string(static_cast<int>(v.t)) + ")";
}

inline void Verdict(bool ok, const std::string& row, const std::string& group, size_t index, const Step& s, const std::string& got) {
  if (ok) { d8test::Check(true, "ok"); return; }
  const std::string label = row + " " + group + "#" + std::to_string(index) + ": " + s.expr + " -> expected kind " + std::string(1, s.kind) + " '" + (s.text ? s.text : "") +
                            "' " + std::to_string(s.num) + "   [got " + got + "]";
  d8test::Check(false, label.c_str());
}

inline std::vector<double> Numbers(const std::string& text) {
  std::vector<double> r;
  std::istringstream in(text);
  std::string w;
  while (in >> w) r.push_back(std::strtod(w.c_str(), nullptr));
  return r;
}

inline void RunDiesel(const std::string& row, const Group& g, size_t index, const Step& s) {
  dino8::kernel::cad2d::DieselHost host;
  if (s.kind != 'h') {
    host.getvar = [](const std::string& n, std::string& v) {
      if (n == "FORMULA") { v = "$(*,6,7)"; return true; }
      if (n == "WORD") { v = "ab,cd"; return true; }
      if (n == "QUOTE") { v = "\""; return true; }
      return false;
    };
  }
  const dino8::kernel::cad2d::DieselResult r = s.kind == 'M' ? dino8::kernel::cad2d::DieselEvalMarked(s.expr, host) : dino8::kernel::cad2d::DieselEval(s.expr, host);
  const bool ok = r.text == s.text && r.ok == (s.flag != 0);
  Verdict(ok, row, g.name, index, s, "\"" + r.text + "\" ok=" + std::to_string(r.ok));
}

// Runs every step of one group in a fresh interpreter with a fresh entity store.
inline void RunGroup(const std::string& row, const Group& g) {
  Interp in;
  Store st;
  if (std::string(g.name).find("nohost") == std::string::npos) Attach(in, st);
  for (size_t index = 0; index < g.count; ++index) {
    const Step& s = g.steps[index];
    if (s.kind == 'd' || s.kind == 'h' || s.kind == 'M') { RunDiesel(row, g, index, s); continue; }
    bool threw = false;
    std::string what;
    Value v;
    try {
      v = in.EvalText(s.expr);
    } catch (const LispError& e) {
      threw = true;
      what = e.what();
    }
    bool ok = false;
    switch (s.kind) {
      case 'x': ok = !threw; break;
      case 'u': ok = !threw && st.updates == s.flag; break;
      case 'i': ok = !threw && v.t == Value::T::Int && v.i == s.flag; break;
      case 'r': ok = !threw && v.t == Value::T::Real && Near(v.r, s.num, s.tol); break;
      case 's': ok = !threw && v.t == Value::T::Str && v.s == s.text; break;
      case 'n': ok = !threw && v.t == Value::T::Nil; break;
      case 't': ok = !threw && v.t == Value::T::True; break;
      case 'b': ok = !threw && (s.flag ? v.t == Value::T::True : v.t == Value::T::Nil); break;
      case 'p': ok = !threw && Interp::Format(v, true) == s.text; break;
      case 'e': ok = threw && std::string(what).find(s.text) != std::string::npos; break;
      case 'L': {
        const std::vector<double> want = Numbers(s.text);
        ok = !threw && v.t == Value::T::List && v.l && v.l->size() == want.size();
        for (size_t k = 0; ok && k < want.size(); ++k) {
          const Value& e = (*v.l)[k];
          const bool num = e.t == Value::T::Int || e.t == Value::T::Real;
          const double d = e.t == Value::T::Int ? static_cast<double>(e.i) : e.r;
          ok = num && Near(d, want[k], s.tol);
        }
        break;
      }
      default: ok = false;
    }
    Verdict(ok, row, g.name, index, s, Shown(threw, what, v));
  }
}

}  // namespace fam_censusthirtysix

#endif  // DINO8_TEST_HAS_APP_DRAFTING
