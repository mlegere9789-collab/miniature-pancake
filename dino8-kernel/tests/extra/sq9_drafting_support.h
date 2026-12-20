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


// Behaviour of the registry that every variable shares: names, types, number syntax, and how the drawing text is read back.
inline void ExpectRegistryBasics() {
  {
    sv::Store s(false);
    d8test::Check(s.SetText("NOSUCHVAR", "1") == sv::Res::Unknown && s.SetNumber("NOSUCHVAR", 1) == sv::Res::Unknown && s.SetPoint("NOSUCHVAR", 1, 2) == sv::Res::Unknown &&
                      s.SetInternal("NOSUCHVAR", "1") == sv::Res::Unknown && sv::Find("NOSUCHVAR") == nullptr,
                  "an unknown variable name is refused by every setter");
    double d = 5, x = 5, y = 5;
    std::string t = "keep";
    d8test::Check(!s.GetNumber("NOSUCHVAR", d) && !s.GetText("NOSUCHVAR", t) && !s.GetPoint("NOSUCHVAR", x, y) && d == 5 && t == "keep" && x == 5,
                  "an unknown variable name cannot be read, outputs untouched");
    d8test::Check(!s.GetNumber("HPNAME", d) && !s.GetNumber("HPORIGIN", d) && !s.GetText("HPSCALE", t) && !s.GetText("HPORIGIN", t) && !s.GetPoint("HPSCALE", x, y) && !s.GetPoint("HPNAME", x, y) &&
                      d == 5 && t == "keep" && x == 5 && y == 5,
                  "reading a variable as the wrong type fails and leaves the outputs alone");
    d8test::Check(s.GetNumber("HPSCALE", d) && d == 1 && s.GetNumber("hpassoc", d) && d == 1 && s.GetText("HpName", t) && t == "ANSI31" && s.GetPoint("hporigin", x, y) && x == 0 && y == 0,
                  "names are not case sensitive");
    d8test::Check(s.Num("NOSUCHVAR") == 0 && s.Num("HPNAME") == 0 && s.Num("HPORIGIN") == 0 && s.Str("NOSUCHVAR").empty() && s.Str("HPSCALE").empty(), "reading a missing variable, or a variable of another type, gives 0 or an empty text");
    d8test::Check(s.SetPoint("HPSCALE", 1, 2) == sv::Res::BadType && s.Num("HPSCALE") == 1 && s.SetPoint("HPNAME", 1, 2) == sv::Res::BadType && s.Str("HPNAME") == "ANSI31",
                  "a point cannot be stored in a number or a text variable");
    d8test::Check(s.SetPoint("HPORIGIN", 3, 4) == sv::Res::Ok && s.GetPoint("HPORIGIN", x, y) && x == 3 && y == 4, "a point is stored in a point variable");
    d8test::Check(s.SetText("HPANG", "  45  ") == sv::Res::Ok && s.Num("HPANG") == 45 && s.SetText("HPANG", "\t-1e1\n") == sv::Res::Ok && s.Num("HPANG") == -10 && s.SetText("HPASSOC", " 0 ") == sv::Res::Ok && s.Num("HPASSOC") == 0,
                  "blanks around a number are ignored; 1e1 notation is a real");
    d8test::Check(s.SetText("HPANG", "nan") == sv::Res::BadType && s.SetText("HPANG", "inf") == sv::Res::BadType && s.SetText("HPANG", "-inf") == sv::Res::BadType && s.SetText("HPANG", "1e999") == sv::Res::BadType &&
                      s.Num("HPANG") == -10,
                  "nan, inf and an overflowing number are refused as reals");
    d8test::Check(s.SetText("HPASSOC", "1e0") == sv::Res::BadType && s.SetText("HPASSOC", "0x1") == sv::Res::BadType && s.SetText("HPASSOC", "1 2") == sv::Res::BadType && s.SetText("HPASSOC", "+1") == sv::Res::Ok && s.Num("HPASSOC") == 1,
                  "an integer variable takes digits with an optional sign only");
    d8test::Check(s.SetText("HPORIGIN", "nan,1") == sv::Res::BadType && s.SetText("HPORIGIN", "1,inf") == sv::Res::BadType && s.GetPoint("HPORIGIN", x, y) && x == 3 && y == 4, "a point with a nan or inf part is refused");
  }
  {  // what is written into the drawing comes back exactly
    sv::Store a(false), b(false);
    a.SetNumber("FILLETRAD", 1.0 / 3.0);
    a.SetNumber("PDSIZE", -0.1);
    a.SetPoint("HPORIGIN", 0.1, 1e-7);
    a.SetText("CLAYER", "A layer, with = signs and 100%");
    a.SetNumber("USERR1", 123456789.123456789);
    b.LoadDrawing(a.SaveDrawing());
    double x = 0, y = 0;
    d8test::Check(b.Num("FILLETRAD") == 1.0 / 3.0 && b.Num("PDSIZE") == -0.1 && b.GetPoint("HPORIGIN", x, y) && x == 0.1 && y == 1e-7 && b.Str("CLAYER") == "A layer, with = signs and 100%" &&
                      b.Num("USERR1") == 123456789.123456789,
                  "reals, points and text come back from the drawing text exactly");
  }
  {  // how many lines of a drawing text are applied
    sv::Store s(false);
    s.SetText("HPSCALE", "5");
    const std::string text =
        "HPCOLOR=3\n"
        "HPLAYER=WALLS\n"
        "this line has no equals sign\n"
        "PDMODE=5\n"
        "HPSCALE=2\n"
        "NOSUCHVAR=1\n"
        "GRIDMODE@2=0\n"
        "GRIDMODE#2=0\n"
        "GRIDMODE=0\n"
        "LIMMAX@1=1,1\n"
        "LIMMAX#1=7,8\n"
        "GRIDMODE@x=0\n"
        "DWGNAME=x.dwg\n"
        "USERI1=12\n";
    d8test::Check(s.LoadDrawing(text) == 5, "of 14 lines exactly five apply: HPCOLOR, HPLAYER, GRIDMODE@2, LIMMAX#1 and USERI1");
    d8test::Check(s.CurrentViewport() == 1 && s.CurrentSpace() == 0, "loading the drawing text leaves the current viewport and space as they were");
    double x = 0, y = 0;
    d8test::Check(s.Str("HPCOLOR") == "3" && s.Str("HPLAYER") == "WALLS" && s.Num("PDMODE") == 0 && s.Num("HPSCALE") == 5 && s.Num("USERI1") == 12, "valid lines applied; PDMODE=5 refused; HPSCALE is not a drawing variable and is untouched");
    s.SetCurrentViewport(2);
    d8test::Check(s.Num("GRIDMODE") == 0, "GRIDMODE@2=0 applied to viewport 2");
    s.SetCurrentViewport(1);
    d8test::Check(s.Num("GRIDMODE") == 1, "a GRIDMODE line without a viewport is not accepted for a viewport variable");
    s.SetCurrentSpace(1);
    d8test::Check(s.GetPoint("LIMMAX", x, y) && x == 7 && y == 8, "LIMMAX#1 applied to space 1");
    s.SetCurrentSpace(0);
    d8test::Check(s.GetPoint("LIMMAX", x, y) && x == 12 && y == 9, "LIMMAX@1 (wrong scope) is not accepted for a space variable");
    d8test::Check(s.CurrentViewport() == 1 && s.CurrentSpace() == 0, "loading does not change the current viewport or space");
    d8test::Check(s.Str("DWGNAME") == "Drawing1.dwg", "a read-only variable line is not applied");
  }
}

}  // namespace sq9
