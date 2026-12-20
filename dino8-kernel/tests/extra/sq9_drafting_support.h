// SQ9 drafting squad: small helpers shared by the sq9_drafting_*.cpp tests. They use only the public API of the registry
// (cad2d_sysvars.h); every expected number is written in the test that calls them, taken from the row statement.
#pragma once

#include <cmath>
#include <cstdio>
#include <limits>
#include <string>

#include "dino8/kernel/cad2d_sysvars.h"
#include "test_registry.h"

namespace sq9 {

namespace sv = dino8::kernel::cad2d::sv;

inline bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }
inline const double kNoLimit = std::numeric_limits<double>::quiet_NaN();

inline double N(const sv::Store& s, const char* name) { return s.Num(name); }

// The variable's default in an imperial and in a metric drawing.
inline void ExpectDefault(const char* name, double imperial, double metric) {
  const sv::Store si(false), sm(true);
  d8test::Check(Near(si.Num(name), imperial, 1e-12), (std::string(name) + ": imperial default " + std::to_string(imperial)).c_str());
  d8test::Check(Near(sm.Num(name), metric, 1e-12), (std::string(name) + ": metric default " + std::to_string(metric)).c_str());
}
inline void ExpectTextDefault(const char* name, const std::string& imperial, const std::string& metric) {
  const sv::Store si(false), sm(true);
  d8test::Check(si.Str(name) == imperial, (std::string(name) + ": imperial default text " + imperial).c_str());
  d8test::Check(sm.Str(name) == metric, (std::string(name) + ": metric default text " + metric).c_str());
}

// An inclusive range lo..hi (use kNoLimit for an open side): both end values are accepted and stored, a value `step` beyond either
// end is refused with OutOfRange and the stored value does not change.
inline void ExpectRange(const char* name, double lo, double hi, double step) {
  sv::Store s(false);
  const std::string n = name;
  if (!std::isnan(lo)) {
    d8test::Check(s.SetNumber(name, lo) == sv::Res::Ok && Near(s.Num(name), lo, 1e-12), (n + ": lower end " + std::to_string(lo) + " accepted").c_str());
  }
  if (!std::isnan(hi)) {
    d8test::Check(s.SetNumber(name, hi) == sv::Res::Ok && Near(s.Num(name), hi, 1e-12), (n + ": upper end " + std::to_string(hi) + " accepted").c_str());
  }
  if (!std::isnan(lo)) {
    const double before = s.Num(name);
    d8test::Check(s.SetNumber(name, lo - step) == sv::Res::OutOfRange && s.Num(name) == before,
                  (n + ": " + std::to_string(lo - step) + " below the range refused, value kept").c_str());
  }
  if (!std::isnan(hi)) {
    const double before = s.Num(name);
    d8test::Check(s.SetNumber(name, hi + step) == sv::Res::OutOfRange && s.Num(name) == before,
                  (n + ": " + std::to_string(hi + step) + " above the range refused, value kept").c_str());
  }
}

// Text that is not of the variable's type is refused with BadType and changes nothing.
inline void ExpectBadType(const char* name, const char* text) {
  sv::Store s(false);
  const std::string before = s.SaveDrawing();
  const double v = s.Num(name);
  d8test::Check(s.SetText(name, text) == sv::Res::BadType && s.Num(name) == v && s.SaveDrawing() == before,
                (std::string(name) + ": text '" + text + "' refused as not of the type").c_str());
}

// The value of a variable as text, whatever its type.
inline std::string Show(const sv::Store& s, const char* name) {
  const sv::Def* d = sv::Find(name);
  char b[96];
  if (d->type == sv::Type::Text) return s.Str(name);
  if (d->type == sv::Type::Point) {
    double x = 0, y = 0;
    s.GetPoint(name, x, y);
    std::snprintf(b, sizeof b, "%g,%g", x, y);
    return b;
  }
  std::snprintf(b, sizeof b, "%g", s.Num(name));
  return b;
}

// Whether the variable is written into the drawing: store A holds `value`, store B holds `other`; B loads the drawing text of A.
// 1 when B then holds `value` (a drawing-saved variable), 0 when B keeps `other` (a variable kept only for the session),
// -1 when a probe value was refused or the two probe values are the same.
inline int InDrawing(const char* name, const char* value, const char* other) {
  sv::Store a(false), b(false);
  if (a.SetText(name, value) != sv::Res::Ok || b.SetText(name, other) != sv::Res::Ok) return -1;
  const std::string va = Show(a, name), vb = Show(b, name);
  if (va == vb) return -1;  // the probe values must differ
  b.LoadDrawing(a.SaveDrawing());
  return Show(b, name) == va ? 1 : 0;
}

}  // namespace sq9
