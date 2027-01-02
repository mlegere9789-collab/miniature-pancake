#pragma once

// A small typed settings model for command options and document settings (the "census43 model"): a table of named settings, each with a kind,
// a range or a list of allowed words and a default; a store that accepts only declared values and refuses every other with a message that names
// the setting; a text save and load that round-trips; an undo and redo history; and a few closed-form effects of settings.
//
// Conventions of the model (all chosen here, none taken from another program).
//  * Kinds: Bool (the words on and off), Int (an optional minus sign and 1 to 9 digits), Real (a finite decimal number made of digits, sign,
//    point and exponent only), Choice (one of the words listed in `choices`, case sensitive), Color (r,g,b, three integers 0 to 255),
//    Text (1 to 64 bytes, each a printable ASCII byte), IntPair (two integers inside the range, written a,b), RealList (an even number from
//    2 to 16 of reals inside the range), Point3 (three reals inside the range).
//  * The stored form is canonical: integers without leading zeros, reals with 15 significant digits (%.15g, minus zero as 0), no spaces.
//  * Range: lo and hi are inclusive unless lo_excl or hi_excl is set. Colors ignore lo and hi.
//  * Save writes one `key=value` line per setting in table order. Load starts from the defaults, accepts blank lines, refuses a line without
//    `=`, an unknown key and an invalid value, and then leaves its target unchanged.

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace dino8::kernel::optionsettings43 {

enum class Kind { Bool, Int, Real, Choice, Color, Text, IntPair, RealList, Point3 };

struct Spec {
  const char* key;
  Kind kind;
  double lo;
  double hi;
  bool lo_excl;
  bool hi_excl;
  const char* choices;
  const char* def;
};

inline const Spec kSpecs[] = {
    {"app.language", Kind::Choice, 0, 0, false, false, "en|de|fr|es|it|pt|ja|zh|ko|ru", "en"},
    {"view.background", Kind::Color, 0, 255, false, false, "", "255,255,255"},
    {"select.color", Kind::Color, 0, 255, false, false, "", "255,255,0"},
    {"view.crosshair.color", Kind::Color, 0, 255, false, false, "", "255,0,0"},
    {"mouse.doubleclick", Kind::Choice, 0, 0, false, false, "properties|edit|select-similar|none", "properties"},
    {"smarttrack.tangent-perp", Kind::Bool, 0, 0, false, false, "", "on"},
    {"view.autopan", Kind::Bool, 0, 0, false, false, "", "off"},
    {"file.save-small", Kind::Bool, 0, 0, false, false, "", "off"},
    {"tolerance.relative", Kind::Real, 0, 1, true, false, "", "0.0001"},
    {"distance.display", Kind::Choice, 0, 0, false, false, "decimal|fractional|feet-inches", "decimal"},
    {"distance.precision", Kind::Int, 0, 8, false, false, "", "3"},
    {"site.north", Kind::Real, 0, 360, false, true, "", "0"},
    {"site.latitude", Kind::Real, -90, 90, false, false, "", "0"},
    {"site.longitude", Kind::Real, -180, 180, false, false, "", "0"},
    {"site.elevation", Kind::Real, -12000, 9000, false, false, "", "0"},
    {"grid.minor", Kind::Int, 1, 100, false, false, "", "5"},
    {"grid.axes", Kind::Bool, 0, 0, false, false, "", "on"},
    {"mesh.min-edge", Kind::Real, 0, 1000, false, false, "", "0.0001"},
    {"dim.text-height", Kind::Real, 0, 1000, true, false, "", "1"},
    {"dim.arrow-size", Kind::Real, 0, 1000, true, false, "", "1"},
    {"dim.ext-extension", Kind::Real, 0, 1000, false, false, "", "0.125"},
    {"dim.ext-offset", Kind::Real, 0, 1000, false, false, "", "0.0625"},
    {"dim.baseline-spacing", Kind::Real, 0, 1000, true, false, "", "3"},
    {"dim.text-align", Kind::Choice, 0, 0, false, false, "above-line|in-line|horizontal", "above-line"},
    {"dim.tolerance", Kind::Choice, 0, 0, false, false, "none|symmetric|deviation|limits", "none"},
    {"dim.mask", Kind::Bool, 0, 0, false, false, "", "off"},
    {"dim.font", Kind::Text, 0, 0, false, false, "", "Sans"},
    {"dim.text-color", Kind::Color, 0, 255, false, false, "", "0,0,0"},
    {"dim.mask-offset", Kind::Real, 0, 1000, false, false, "", "0.25"},
    {"hatch.rotation", Kind::Real, 0, 360, false, true, "", "0"},
    {"linetype.segments", Kind::RealList, 0, 1000000, true, false, "", "4,2"},
    {"render.resolution", Kind::IntPair, 1, 16384, false, false, "", "1920,1080"},
    {"render.exposure", Kind::Real, -10, 10, false, false, "", "0"},
    {"render.gamma", Kind::Real, 0, 10, true, false, "", "2.2"},
    {"display.backface", Kind::Choice, 0, 0, false, false, "show|hide|wireframe|tinted", "show"},
    {"camera.location", Kind::Point3, -1000000000, 1000000000, false, false, "", "0,0,10"},
    {"camera.target", Kind::Point3, -1000000000, 1000000000, false, false, "", "0,0,0"},
    {"offset.corner", Kind::Choice, 0, 0, false, false, "sharp|round|smooth|chamfer", "sharp"},
    {"extrude.taper", Kind::Real, -90, 90, true, true, "", "0"},
    {"loft.style", Kind::Choice, 0, 0, false, false, "normal|loose|tight|straight|developable|uniform", "normal"},
    {"hatch.pattern", Kind::Choice, 0, 0, false, false, "solid|hatch1|hatch2|hatch3|dash|grid|grid60|plus|squares", "solid"},
    {"dim.arrowhead", Kind::Choice, 0, 0, false, false,
     "solid-triangle|dot|tick|short-triangle|open-arrow|rectangle|long-triangle|long-open-arrow", "solid-triangle"},
};
inline constexpr std::size_t kSpecCount = sizeof(kSpecs) / sizeof(kSpecs[0]);

namespace detail {

inline std::vector<std::string> Split(const std::string& s, char sep) {
  std::vector<std::string> out;
  std::string cur;
  for (char c : s) {
    if (c == sep) {
      out.push_back(cur);
      cur.clear();
    } else {
      cur += c;
    }
  }
  out.push_back(cur);
  return out;
}

inline bool ParseInt(const std::string& s, long& v) {
  const std::size_t start = (!s.empty() && s[0] == '-') ? 1 : 0;
  if (s.size() - start < 1 || s.size() - start > 9) return false;
  long acc = 0;
  for (std::size_t i = start; i < s.size(); ++i) {
    if (s[i] < '0' || s[i] > '9') return false;
    acc = acc * 10 + (s[i] - '0');
  }
  v = (start == 1) ? -acc : acc;
  return true;
}

inline bool ParseReal(const std::string& s, double& v) {
  if (s.empty()) return false;
  for (char c : s) {
    if (std::string("+-0123456789.eE").find(c) == std::string::npos) return false;
  }
  char* end = nullptr;
  const double x = std::strtod(s.c_str(), &end);
  if (end != s.c_str() + s.size()) return false;
  if (!std::isfinite(x)) return false;
  v = x;
  return true;
}

inline bool InRange(double v, const Spec& sp) {
  const bool above = sp.lo_excl ? v > sp.lo : v >= sp.lo;
  const bool below = sp.hi_excl ? v < sp.hi : v <= sp.hi;
  return above && below;
}

inline std::string RealText(double v) {
  if (v == 0) v = 0.0;
  char b[64];
  std::snprintf(b, sizeof b, "%.15g", v);
  return b;
}

inline bool IntInRange(const std::string& s, long lo, long hi, std::string& canon) {
  long v = 0;
  if (!ParseInt(s, v)) return false;
  if (v < lo || v > hi) return false;
  canon = std::to_string(v);
  return true;
}

inline bool Joined(const std::vector<std::string>& parts, const Spec& sp, std::string& canon) {
  canon.clear();
  for (std::size_t i = 0; i < parts.size(); ++i) {
    double v = 0;
    if (!ParseReal(parts[i], v) || !InRange(v, sp)) return false;
    if (i > 0) canon += ",";
    canon += RealText(v);
  }
  return true;
}

}  // namespace detail

// Checks `text` against the spec. On success returns true and sets `canon`; on failure returns false and sets `message`.
inline bool Validate(const Spec& sp, const std::string& text, std::string& canon, std::string& message) {
  bool ok = false;
  const std::vector<std::string> parts = detail::Split(text, ',');
  switch (sp.kind) {
    case Kind::Bool:
      ok = text == "on" || text == "off";
      if (ok) canon = text;
      break;
    case Kind::Int:
      ok = detail::IntInRange(text, static_cast<long>(sp.lo), static_cast<long>(sp.hi), canon);
      break;
    case Kind::Real: {
      double v = 0;
      ok = detail::ParseReal(text, v) && detail::InRange(v, sp);
      if (ok) canon = detail::RealText(v);
      break;
    }
    case Kind::Choice:
      for (const std::string& w : detail::Split(sp.choices, '|')) {
        if (w == text) ok = true;
      }
      if (ok) canon = text;
      break;
    case Kind::Color: {
      std::string a, b, c;
      ok = parts.size() == 3 && detail::IntInRange(parts[0], 0, 255, a) && detail::IntInRange(parts[1], 0, 255, b) &&
           detail::IntInRange(parts[2], 0, 255, c);
      if (ok) canon = a + "," + b + "," + c;
      break;
    }
    case Kind::Text:
      ok = !text.empty() && text.size() <= 64;
      for (char c : text) {
        if (c < 0x20 || c > 0x7e) ok = false;
      }
      if (ok) canon = text;
      break;
    case Kind::IntPair: {
      std::string a, b;
      ok = parts.size() == 2 && detail::IntInRange(parts[0], static_cast<long>(sp.lo), static_cast<long>(sp.hi), a) &&
           detail::IntInRange(parts[1], static_cast<long>(sp.lo), static_cast<long>(sp.hi), b);
      if (ok) canon = a + "," + b;
      break;
    }
    case Kind::RealList:
      ok = parts.size() >= 2 && parts.size() <= 16 && parts.size() % 2 == 0 && detail::Joined(parts, sp, canon);
      break;
    case Kind::Point3:
      ok = parts.size() == 3 && detail::Joined(parts, sp, canon);
      break;
  }
  if (!ok) message = std::string(sp.key) + ": the value '" + text + "' is not valid";
  return ok;
}

struct Result {
  bool ok;
  std::string message;
};

class Settings {
 public:
  Settings() {
    for (std::size_t i = 0; i < kSpecCount; ++i) values_.push_back(kSpecs[i].def);
  }

  static int IndexOf(const std::string& key) {
    for (std::size_t i = 0; i < kSpecCount; ++i) {
      if (key == kSpecs[i].key) return static_cast<int>(i);
    }
    return -1;
  }

  std::string Get(const std::string& key) const {
    const int i = IndexOf(key);
    return i < 0 ? std::string() : values_[static_cast<std::size_t>(i)];
  }

  Result Set(const std::string& key, const std::string& text) {
    const int i = IndexOf(key);
    if (i < 0) return {false, "unknown setting '" + key + "'"};
    std::string canon, message;
    if (!Validate(kSpecs[i], text, canon, message)) return {false, message};
    std::string& slot = values_[static_cast<std::size_t>(i)];
    if (canon != slot) {
      undo_.push_back({i, slot});
      redo_.clear();
      slot = canon;
    }
    return {true, ""};
  }

  bool Undo() { return Step(undo_, redo_); }
  bool Redo() { return Step(redo_, undo_); }
  std::size_t UndoDepth() const { return undo_.size(); }
  std::size_t RedoDepth() const { return redo_.size(); }

  std::string Save() const {
    std::string out;
    for (std::size_t i = 0; i < kSpecCount; ++i) out += std::string(kSpecs[i].key) + "=" + values_[i] + "\n";
    return out;
  }

  static Result Load(const std::string& text, Settings& target) {
    Settings fresh;
    int line_no = 0;
    for (const std::string& line : detail::Split(text, '\n')) {
      ++line_no;
      if (line.empty()) continue;
      const std::size_t eq = line.find('=');
      if (eq == std::string::npos) return {false, "line " + std::to_string(line_no) + ": no '=' in the line"};
      const Result r = fresh.Set(line.substr(0, eq), line.substr(eq + 1));
      if (!r.ok) return {false, "line " + std::to_string(line_no) + ": " + r.message};
    }
    fresh.undo_.clear();
    fresh.redo_.clear();
    target = fresh;
    return {true, ""};
  }

 private:
  struct Entry {
    int index;
    std::string value;
  };

  bool Step(std::vector<Entry>& from, std::vector<Entry>& to) {
    if (from.empty()) return false;
    const Entry e = from.back();
    from.pop_back();
    std::string& slot = values_[static_cast<std::size_t>(e.index)];
    to.push_back({e.index, slot});
    slot = e.value;
    return true;
  }

  std::vector<std::string> values_;
  std::vector<Entry> undo_;
  std::vector<Entry> redo_;
};

// ---- closed-form effects of settings -------------------------------------------------------------------------------------------------------

inline constexpr double kPi = 3.14159265358979323846;

// distance.display: the length in inches written as decimal (precision decimals), fractional (nearest 1/2^precision inch, fraction reduced)
// or feet-inches (feet, a hyphen, the whole and fractional inches); in those two modes half a step rounds away from zero, decimal follows printf.
// "" for an unknown mode or a precision outside 0 to 8.
inline std::string FormatDistance(double inches, const std::string& mode, int precision) {
  if (precision < 0 || precision > 8) return "";
  char b[64];
  if (mode == "decimal") {
    std::snprintf(b, sizeof b, "%.*f", precision, inches);
    return b;
  }
  if (mode != "fractional" && mode != "feet-inches") return "";
  const long denom = 1L << precision;
  const long units = static_cast<long>(std::floor(std::fabs(inches) * static_cast<double>(denom) + 0.5));
  const std::string sign = (inches < 0 && units > 0) ? "-" : "";
  long whole = units / denom;
  const long rem = units % denom;
  long n = rem;
  long d = denom;
  while (n > 0 && n % 2 == 0) {
    n /= 2;
    d /= 2;
  }
  const std::string frac = std::to_string(n) + "/" + std::to_string(d);
  if (mode == "fractional") {
    if (rem == 0) return sign + std::to_string(whole);
    if (whole == 0) return sign + frac;
    return sign + std::to_string(whole) + " " + frac;
  }
  const long feet = whole / 12;
  whole = whole % 12;
  return sign + std::to_string(feet) + "'-" + std::to_string(whole) + (rem == 0 ? "" : " " + frac) + "\"";
}

inline double AbsoluteTolerance(double relative, double object_size) { return relative * object_size; }
inline long GridLineCount(long major_cells, long minor_per_major) { return major_cells * minor_per_major + 1; }
inline bool IsMajorLine(long index, long minor_per_major) { return index % minor_per_major == 0; }
inline double ExposureScale(double stops) { return std::pow(2.0, stops); }
inline double GammaEncode(double linear, double gamma) { return std::pow(linear, 1.0 / gamma); }
inline double TaperOffset(double height, double degrees) { return height * std::tan(degrees * kPi / 180.0); }
inline double AngleX(double degrees) { return std::cos(degrees * kPi / 180.0); }
inline double AngleY(double degrees) { return std::sin(degrees * kPi / 180.0); }
inline double CompassX(double degrees) { return std::sin(degrees * kPi / 180.0); }
inline double CompassY(double degrees) { return std::cos(degrees * kPi / 180.0); }
inline long PixelCount(long width, long height) { return width * height; }

// The numbers of a canonical comma list (RealList, Point3, IntPair, Color).
inline std::vector<double> Numbers(const std::string& canon) {
  std::vector<double> out;
  for (const std::string& p : detail::Split(canon, ',')) out.push_back(std::strtod(p.c_str(), nullptr));
  return out;
}

inline double PatternLength(const std::string& canon_list) {
  double sum = 0;
  for (double v : Numbers(canon_list)) sum += v;
  return sum;
}

inline double PointDistance(const std::string& a, const std::string& b) {
  const std::vector<double> p = Numbers(a);
  const std::vector<double> q = Numbers(b);
  return std::sqrt((p[0] - q[0]) * (p[0] - q[0]) + (p[1] - q[1]) * (p[1] - q[1]) + (p[2] - q[2]) * (p[2] - q[2]));
}

}  // namespace dino8::kernel::optionsettings43
