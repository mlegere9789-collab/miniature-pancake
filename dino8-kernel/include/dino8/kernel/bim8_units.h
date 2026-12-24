// Project, working, dimension and calculation units of a building model (header only, namespace dino8::kernel::bim8).
// Written from the international unit definitions (inch = 0.0254 m, foot = 0.3048 m, yard = 0.9144 m, US gallon = 231 cubic inches) and
// from plain decimal formatting; nothing here is taken from a vendor binary or help text.
//
// Every value is held in SI (metres, square metres, cubic metres, radians, slope as rise over run), so switching the display unit never
// changes the model. A Format picks the unit, the number of decimals, an optional rounding increment (in the display unit) and whether the
// unit symbol is shown. A UnitSettings holds one Format per quantity; a ProjectUnits holds three independent settings (working,
// dimension and calculation units) and DisciplineUnits one UnitSettings per discipline.
#pragma once

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace dino8 {
namespace kernel {
namespace bim8 {

enum class Quantity { Length, Area, Volume, Angle, Slope, Currency, Number, Layout };

struct UnitDef {
  const char* id;
  Quantity q;
  double to_si;  // display value x to_si = SI value (not used for Slope)
  const char* symbol;
  bool prefix;  // symbol goes before the number (currency)
  bool spaced;  // a space between number and symbol
};

inline const std::vector<UnitDef>& UnitTable() {
  static const std::vector<UnitDef> t = {
      {"mm", Quantity::Length, 0.001, "mm", false, true},
      {"cm", Quantity::Length, 0.01, "cm", false, true},
      {"m", Quantity::Length, 1.0, "m", false, true},
      {"km", Quantity::Length, 1000.0, "km", false, true},
      {"in", Quantity::Length, 0.0254, "in", false, true},
      {"ft", Quantity::Length, 0.3048, "ft", false, true},
      {"yd", Quantity::Length, 0.9144, "yd", false, true},
      {"mm2", Quantity::Area, 1e-6, "mm2", false, true},
      {"cm2", Quantity::Area, 1e-4, "cm2", false, true},
      {"m2", Quantity::Area, 1.0, "m2", false, true},
      {"ha", Quantity::Area, 1e4, "ha", false, true},
      {"in2", Quantity::Area, 0.0254 * 0.0254, "in2", false, true},
      {"ft2", Quantity::Area, 0.3048 * 0.3048, "ft2", false, true},
      {"yd2", Quantity::Area, 0.9144 * 0.9144, "yd2", false, true},
      {"cm3", Quantity::Volume, 1e-6, "cm3", false, true},
      {"L", Quantity::Volume, 1e-3, "L", false, true},
      {"m3", Quantity::Volume, 1.0, "m3", false, true},
      {"in3", Quantity::Volume, 0.0254 * 0.0254 * 0.0254, "in3", false, true},
      {"ft3", Quantity::Volume, 0.3048 * 0.3048 * 0.3048, "ft3", false, true},
      {"yd3", Quantity::Volume, 0.9144 * 0.9144 * 0.9144, "yd3", false, true},
      {"gal", Quantity::Volume, 231.0 * 0.0254 * 0.0254 * 0.0254, "gal", false, true},
      {"deg", Quantity::Angle, 3.14159265358979323846 / 180.0, "\xC2\xB0", false, false},
      {"rad", Quantity::Angle, 1.0, "rad", false, true},
      {"grad", Quantity::Angle, 3.14159265358979323846 / 200.0, "gon", false, true},
      {"percent", Quantity::Slope, 0.0, "%", false, false},
      {"degrees", Quantity::Slope, 0.0, "\xC2\xB0", false, false},
      {"ratio", Quantity::Slope, 0.0, "", false, false},   // 1:N, the symbol is part of the number text
      {"rise12", Quantity::Slope, 0.0, "", false, false},  // inches of rise per 12 inches of run, written "x:12"
      {"usd", Quantity::Currency, 1.0, "$", true, false},
      {"eur", Quantity::Currency, 1.0, "\xE2\x82\xAC", true, false},
      {"gbp", Quantity::Currency, 1.0, "\xC2\xA3", true, false},
      {"none", Quantity::Number, 1.0, "", false, false},
      {"lmm", Quantity::Layout, 0.001, "mm", false, true},
      {"lcm", Quantity::Layout, 0.01, "cm", false, true},
      {"lin", Quantity::Layout, 0.0254, "in", false, true},
  };
  return t;
}

inline const UnitDef* FindUnit(const std::string& id) {
  for (const UnitDef& u : UnitTable())
    if (id == u.id) return &u;
  return nullptr;
}

struct Format {
  std::string unit;
  int decimals = 2;          // 0 to 8
  double rounding = 0.0;     // increment in the display unit; 0 = none
  bool symbol = true;        // show the unit symbol
  bool suppress_zeros = false;  // drop trailing zeros of the decimals and a bare decimal point: 12.50 -> 12.5, 12.00 -> 12
  bool show_plus = false;       // write a + before a positive value (a value that shows as zero has no sign)
};

// A Format is acceptable for a quantity when its unit belongs to that quantity, the decimals are 0 to 8 and the rounding is not negative.
inline bool FormatValid(Quantity q, const Format& f) {
  const UnitDef* u = FindUnit(f.unit);
  return u && u->q == q && f.decimals >= 0 && f.decimals <= 8 && f.rounding >= 0.0 && std::isfinite(f.rounding);
}

namespace detail {
inline std::string Fixed(double v, int decimals) {
  char b[96];
  std::snprintf(b, sizeof b, "%.*f", decimals, v);
  std::string s = b;
  const bool all_zero = s.find_first_not_of("-0.") == std::string::npos;  // "-0.00" is shown as "0.00"
  if (all_zero && !s.empty() && s[0] == '-') s.erase(0, 1);
  return s;
}
inline double RoundHalfAway(double v) { return v < 0 ? -std::floor(-v + 0.5) : std::floor(v + 0.5); }
}  // namespace detail

// The number shown for an SI value in the format's unit, after the rounding increment (not yet cut to the decimals).
inline double DisplayValue(Quantity q, double si, const Format& f) {
  const UnitDef* u = FindUnit(f.unit);
  double v = si;
  if (q == Quantity::Slope) {
    if (f.unit == "percent") v = si * 100.0;
    else if (f.unit == "degrees") v = std::atan(si) * 180.0 / 3.14159265358979323846;
    else if (f.unit == "ratio") v = si == 0.0 ? 0.0 : 1.0 / si;
    else if (f.unit == "rise12") v = si * 12.0;
  } else if (u) {
    v = si / u->to_si;
  }
  if (f.rounding > 0.0) v = detail::RoundHalfAway(v / f.rounding) * f.rounding;
  return v;
}

// The text of an SI value: number, then (when asked) the symbol; currency symbols come first. A slope as a ratio reads "1:50", as rise per
// twelve "3:12". A zero slope has no ratio and reads "level".
inline std::string FormatValue(Quantity q, double si, const Format& f) {
  const UnitDef* u = FindUnit(f.unit);
  if (!u || u->q != q) return std::string();
  if (q == Quantity::Slope && f.unit == "ratio" && si == 0.0) return "level";
  const double v = DisplayValue(q, si, f);
  std::string n = detail::Fixed(v, f.decimals);
  const bool plus = f.show_plus && v > 0.0 && n.find_first_not_of("0.") != std::string::npos;
  if (f.suppress_zeros && n.find('.') != std::string::npos) {
    while (n.back() == '0') n.pop_back();
    if (n.back() == '.') n.pop_back();
  }
  const std::string sign = plus ? "+" : "";
  if (q == Quantity::Slope && f.unit == "ratio") return sign + "1:" + n;
  if (q == Quantity::Slope && f.unit == "rise12") return sign + n + ":12";
  if (!f.symbol || std::string(u->symbol).empty()) return sign + n;
  if (u->prefix) return sign + std::string(u->symbol) + n;
  return sign + n + (u->spaced ? " " : "") + u->symbol;
}

inline Format DefaultFormat(Quantity q) {
  Format f;
  switch (q) {
    case Quantity::Length: f.unit = "m"; f.decimals = 2; break;
    case Quantity::Area: f.unit = "m2"; f.decimals = 2; break;
    case Quantity::Volume: f.unit = "m3"; f.decimals = 2; break;
    case Quantity::Angle: f.unit = "deg"; f.decimals = 2; break;
    case Quantity::Slope: f.unit = "percent"; f.decimals = 2; break;
    case Quantity::Currency: f.unit = "usd"; f.decimals = 2; break;
    case Quantity::Number: f.unit = "none"; f.decimals = 2; break;
    case Quantity::Layout: f.unit = "lmm"; f.decimals = 0; break;
  }
  return f;
}

// One Format per quantity.
class UnitSettings {
 public:
  UnitSettings() {
    for (Quantity q : All()) fmt_[q] = DefaultFormat(q);
  }
  static const std::vector<Quantity>& All() {
    static const std::vector<Quantity> a = {Quantity::Length, Quantity::Area, Quantity::Volume, Quantity::Angle, Quantity::Slope, Quantity::Currency, Quantity::Number, Quantity::Layout};
    return a;
  }
  // A refused Format (wrong unit for the quantity, decimals outside 0..8, negative rounding) changes nothing.
  bool Set(Quantity q, const Format& f) {
    if (!FormatValid(q, f)) return false;
    fmt_[q] = f;
    return true;
  }
  const Format& Get(Quantity q) const { return fmt_.at(q); }
  std::string Show(Quantity q, double si) const { return FormatValue(q, si, fmt_.at(q)); }

  // Input text in these units: a number with an optional unit id of the same quantity ("2.5", "2.5 ft", "120cm"). Without a unit id the
  // number is in the quantity's unit of this setting. Returns false for text that is not a number, an unknown unit or a unit of another
  // quantity. Slope and currency input is not read (false).
  bool Parse(Quantity q, const std::string& text, double& si) const {
    if (q == Quantity::Slope || q == Quantity::Currency) return false;
    if (text.find_first_of("xX") != std::string::npos) return false;  // no hexadecimal numbers
    const char* s = text.c_str();
    while (*s == ' ') ++s;
    char* end = nullptr;
    const double v = std::strtod(s, &end);
    if (end == s || !std::isfinite(v)) return false;
    std::string rest = end;
    while (!rest.empty() && rest.front() == ' ') rest.erase(0, 1);
    while (!rest.empty() && rest.back() == ' ') rest.pop_back();
    const UnitDef* u = rest.empty() ? FindUnit(fmt_.at(q).unit) : FindUnit(rest);
    if (!u) return false;
    // Length and layout input take the units of either quantity (a sheet length may be typed in a model unit).
    const bool lengthlike = (q == Quantity::Length || q == Quantity::Layout) && (u->q == Quantity::Length || u->q == Quantity::Layout);
    if (u->q != q && !lengthlike) return false;
    si = v * u->to_si;
    return true;
  }

 private:
  std::map<Quantity, Format> fmt_;
};

// Working units (dialogs and input), dimension units and calculation units are three separate settings.
struct ProjectUnits {
  UnitSettings working;
  UnitSettings dimension;
  UnitSettings calculation;
};

// Display units per discipline ("Common", "Structural", "HVAC", ...).
class DisciplineUnits {
 public:
  bool Set(const std::string& discipline, Quantity q, const Format& f) {
    if (discipline.empty()) return false;
    return by_disc_[discipline].Set(q, f);
  }
  // Shows an SI value with the discipline's format; a discipline never set shows with the defaults.
  std::string Show(const std::string& discipline, Quantity q, double si) const {
    auto it = by_disc_.find(discipline);
    if (it == by_disc_.end()) return FormatValue(q, si, DefaultFormat(q));
    return it->second.Show(q, si);
  }

 private:
  std::map<std::string, UnitSettings> by_disc_;
};

// ---------------------------------------------------------------------------------------------------------------------------------
// Expression helpers: a unit-typed value to text in the calculation units, and text to a number.
// ---------------------------------------------------------------------------------------------------------------------------------
// The number of the value in the calculation unit of its quantity with the calculation decimals and rounding, without a symbol.
inline std::string StrCalcUnit(const UnitSettings& calc, Quantity q, double si) {
  Format f = calc.Get(q);
  f.symbol = false;
  return FormatValue(q, si, f);
}

// A whole string that is a decimal number (surrounding blanks allowed). Anything else is not a number.
inline bool StrToNum(const std::string& text, double& out) {
  if (text.find_first_not_of("0123456789+-.eE ") != std::string::npos) return false;  // decimal digits only: no hex, inf or nan
  const char* s = text.c_str();
  while (*s == ' ') ++s;
  char* end = nullptr;
  const double v = std::strtod(s, &end);
  if (end == s || !std::isfinite(v)) return false;
  while (*end == ' ') ++end;
  if (*end != '\0') return false;
  out = v;
  return true;
}

}  // namespace bim8
}  // namespace kernel
}  // namespace dino8
