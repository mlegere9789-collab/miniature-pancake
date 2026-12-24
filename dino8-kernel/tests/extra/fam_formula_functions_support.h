// Shared checks of the formula-functions family (lane formulas): CheckFormulas runs a table of expressions through the parameter-formula engine
// (sq15::Evaluate) and CheckUnits runs a table of unit-display cases through the building-model unit settings (bim8). Expected values are in
// data/fam_formula_functions_data.h (independent Python oracles in tools/xo/family_harness/formula_oracle.py and formulas_units.py); nothing here
// computes an expectation from the code under test. A case with kind 'e' expects the engine to refuse the expression.
#pragma once

#include <cmath>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/bim8_units.h"
#include "dino8/kernel/sq15_bim_formula.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_formula_functions {

namespace sq = dino8::kernel::sq15;
namespace bu = dino8::kernel::bim8;

struct FCase {
  const char* expr;
  const char* vars;  // "name=kind:value;..." kind n number, L length, A area, V volume, R angle, t text, b boolean (1/0); "name=u" is undefined
  char kind;         // n number, b boolean, t text, e refused
  int dim;           // 0 plain, 1 length, 2 area, 3 volume, 4 angle (the order of sq15::Dim)
  double num;
  bool flag;
  const char* text;
  double tol;  // 0: exact; otherwise relative to the expected value, plus 1e-14 absolute
};

struct UCase {
  const char* label;
  int op;  // 0 FormatValue, 1 Set then Show, 2 Set then Parse, 3 default Show
  int q;   // bu::Quantity index: Length, Area, Volume, Angle, Slope, Currency
  const char* unit;
  int decimals;
  double rounding;
  bool symbol;
  bool suppress;
  bool plus;
  double si;
  const char* text_in;
  bool want_ok;
  const char* want_text;
  double want_si;
  double tol;
};

inline std::map<std::string, sq::Value> ParseVars(const std::string& spec) {
  std::map<std::string, sq::Value> out;
  std::size_t pos = 0;
  while (pos < spec.size()) {
    std::size_t end = spec.find(';', pos);
    if (end == std::string::npos) end = spec.size();
    const std::string item = spec.substr(pos, end - pos);
    pos = end + 1;
    const std::size_t eq = item.find('=');
    const std::string name = item.substr(0, eq);
    const std::string rest = item.substr(eq + 1);
    if (rest == "u") {
      out[name] = sq::Value::Undef();
      continue;
    }
    const char kind = rest[0];
    const std::string val = rest.substr(2);
    if (kind == 't') out[name] = sq::Value::Txt(val);
    else if (kind == 'b') out[name] = sq::Value::Bool(val == "1");
    else {
      sq::Dim d = sq::Dim::Number;
      if (kind == 'L') d = sq::Dim::Length;
      else if (kind == 'A') d = sq::Dim::Area;
      else if (kind == 'V') d = sq::Dim::Volume;
      else if (kind == 'R') d = sq::Dim::Angle;
      out[name] = sq::Value::Num(std::strtod(val.c_str(), nullptr), d);
    }
  }
  return out;
}

inline sq::Dim DimOf(int d) {
  switch (d) {
    case 1: return sq::Dim::Length;
    case 2: return sq::Dim::Area;
    case 3: return sq::Dim::Volume;
    case 4: return sq::Dim::Angle;
    default: return sq::Dim::Number;
  }
}

inline bool WithinTolerance(double got, double want, double tol) {
  if (tol == 0.0) return got == want;
  return std::fabs(got - want) <= tol * std::fabs(want) + 1e-14;
}

// the expression with control characters made visible, so that a check name stays on one line
inline std::string Printable(const char* text) {
  std::string out;
  for (const char* p = text; *p; ++p) out += (*p == '\n' ? '~' : *p == '\t' ? '^' : *p);
  return out;
}

inline void CheckFormulas(const char* row, const char* clause, const std::vector<FCase>& cases) {
  for (const FCase& c : cases) {
    const sq::EvalResult r = sq::Evaluate(c.expr, ParseVars(c.vars));
    const std::string shown = Printable(c.expr);
    const std::string what = std::string(clause) + " " + c.vars;
    if (c.kind == 'e') {
      d8test::Check(!r.ok, famh::Where(row, shown.c_str(), (what + " is refused").c_str()).c_str());
      continue;
    }
    if (!r.ok) {
      d8test::Check(false, famh::Where(row, shown.c_str(), (what + " is accepted (error: " + r.error + ")").c_str()).c_str());
      continue;
    }
    if (c.kind == 'n') {
      d8test::Check(r.value.kind == sq::Value::Kind::Number && r.value.dim == DimOf(c.dim), famh::Where(row, shown.c_str(), (what + " is a number of the expected dimension").c_str()).c_str());
      d8test::Check(r.value.kind == sq::Value::Kind::Number && WithinTolerance(r.value.num, c.num, c.tol), famh::Where(row, shown.c_str(), (what + " has the expected value").c_str()).c_str());
    } else if (c.kind == 'b') {
      d8test::Check(r.value.kind == sq::Value::Kind::Bool && r.value.flag == c.flag, famh::Where(row, shown.c_str(), (what + " is the expected boolean").c_str()).c_str());
    } else {
      d8test::Check(r.value.kind == sq::Value::Kind::Text && r.value.text == c.text, famh::Where(row, shown.c_str(), (what + " is the expected text").c_str()).c_str());
    }
  }
}

inline bu::Format MakeFormat(const UCase& c) {
  bu::Format f;
  f.unit = c.unit;
  f.decimals = c.decimals;
  f.rounding = c.rounding;
  f.symbol = c.symbol;
  f.suppress_zeros = c.suppress;
  f.show_plus = c.plus;
  return f;
}

inline void CheckUnits(const char* row, const char* clause, const std::vector<UCase>& cases) {
  for (const UCase& c : cases) {
    const bu::Quantity q = static_cast<bu::Quantity>(c.q);
    const std::string what = std::string(clause) + " op " + std::to_string(c.op);
    const std::string want = c.want_text;
    if (c.op == 0) {
      d8test::Check(bu::FormatValue(q, c.si, MakeFormat(c)) == want, famh::Where(row, c.label, (what + " text").c_str()).c_str());
    } else if (c.op == 1) {
      bu::UnitSettings s;
      const bool ok = s.Set(q, MakeFormat(c));
      d8test::Check(ok == c.want_ok, famh::Where(row, c.label, (what + " acceptance").c_str()).c_str());
      d8test::Check(s.Show(q, c.si) == want, famh::Where(row, c.label, (what + " shows the format in force").c_str()).c_str());
    } else if (c.op == 2) {
      bu::UnitSettings s;
      d8test::Check(s.Set(q, MakeFormat(c)), famh::Where(row, c.label, (what + " setting accepted").c_str()).c_str());
      double si = -12345.0;
      const bool ok = s.Parse(q, c.text_in, si);
      d8test::Check(ok == c.want_ok, famh::Where(row, c.label, (what + " reading accepted or refused").c_str()).c_str());
      if (c.want_ok) d8test::Check(ok && std::fabs(si - c.want_si) <= c.tol * std::fabs(c.want_si) + 1e-15, famh::Where(row, c.label, (what + " value").c_str()).c_str());
    } else {
      const bu::UnitSettings s;
      d8test::Check(s.Show(q, c.si) == want, famh::Where(row, c.label, (what + " default text").c_str()).c_str());
    }
  }
}

}  // namespace fam_formula_functions
