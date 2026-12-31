#pragma once

// A small typed settings model for the options of modelling commands, display, materials and files (the "census56 model"): a table of
// named settings, each with a kind, a range or a list of allowed words and a default; a store that accepts only declared values and refuses
// every other with a message that names the setting; a text save and load that round-trips; an undo and redo history; and four closed-form
// effects of material settings written from published shading maths.
//
// Conventions of the model (all chosen here, none taken from another program).
//  * Kinds: Bool (the words on and off), Int (an optional minus sign and 1 to 9 digits), Real (a finite decimal number made of digits, sign,
//    point and exponent only), Choice (one of the words listed in `choices`, case sensitive), Color (r,g,b, three integers 0 to 255),
//    Point3 (three reals inside the range, written x,y,z).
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

namespace dino8::kernel::optionsettings56 {

enum class Kind { Bool, Int, Real, Choice, Color, Point3 };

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
    {"mouse.middle-toolbar", Kind::Bool, 0, 0, false, false, "", "off"},
    {"smarttrack.ortho", Kind::Bool, 0, 0, false, false, "", "on"},
    {"smarttrack.cplane-axes", Kind::Bool, 0, 0, false, false, "", "off"},
    {"texture.mipmaps", Kind::Bool, 0, 0, false, false, "", "on"},
    {"texture.anisotropy", Kind::Int, 1, 16, false, false, "", "4"},
    {"display.gpu-tessellation", Kind::Bool, 0, 0, false, false, "", "on"},
    {"texture.compress", Kind::Bool, 0, 0, false, false, "", "off"},
    {"file.lock", Kind::Bool, 0, 0, false, false, "", "on"},
    {"file.reload-links", Kind::Bool, 0, 0, false, false, "", "off"},
    {"view.world-axes", Kind::Bool, 0, 0, false, false, "", "on"},
    {"mesh.jagged-seams", Kind::Bool, 0, 0, false, false, "", "off"},
    {"mesh.simple-planes", Kind::Bool, 0, 0, false, false, "", "off"},
    {"dim.arrowhead-type", Kind::Choice, 0, 0, false, false, "solid-triangle|dot|tick|short-triangle|open-arrow|rectangle|long-triangle|long-open-arrow", "solid-triangle"},
    {"select.filter-others", Kind::Bool, 0, 0, false, false, "", "off"},
    {"snap.strack", Kind::Bool, 0, 0, false, false, "", "off"},
    {"snap.tangent-from", Kind::Bool, 0, 0, false, false, "", "off"},
    {"snap.perp-from", Kind::Bool, 0, 0, false, false, "", "off"},
    {"display.ambient-occlusion", Kind::Bool, 0, 0, false, false, "", "off"},
    {"display.silhouettes", Kind::Bool, 0, 0, false, false, "", "on"},
    {"view.camera-rotation", Kind::Real, 0, 360, false, true, "", "0"},
    {"loft.align-curves", Kind::Bool, 0, 0, false, false, "", "off"},
    {"loft.rebuild-points", Kind::Int, 2, 1000, false, false, "", "10"},
    {"loft.refit-tolerance", Kind::Real, 0, 1000, true, false, "", "0.01"},
    {"loft.simplify", Kind::Bool, 0, 0, false, false, "", "off"},
    {"sweep2.maintain-height", Kind::Bool, 0, 0, false, false, "", "off"},
    {"sweep2.preserve-first", Kind::Bool, 0, 0, false, false, "", "off"},
    {"extrude.both-sides", Kind::Bool, 0, 0, false, false, "", "off"},
    {"extrude.solid", Kind::Bool, 0, 0, false, false, "", "on"},
    {"extrude.cap", Kind::Bool, 0, 0, false, false, "", "on"},
    {"extrude.delete-input", Kind::Bool, 0, 0, false, false, "", "off"},
    {"extrude.to-boundary", Kind::Bool, 0, 0, false, false, "", "off"},
    {"extrude.direction", Kind::Point3, -1000000000, 1000000000, false, false, "", "0,0,1"},
    {"material.base-color", Kind::Color, 0, 255, false, false, "", "204,204,204"},
    {"material.metallic", Kind::Real, 0, 1, false, false, "", "0"},
    {"material.roughness", Kind::Real, 0, 1, false, false, "", "0.5"},
    {"material.opacity", Kind::Real, 0, 1, false, false, "", "1"},
    {"material.ior", Kind::Real, 1, 10, false, false, "", "1.5"},
    {"material.emission", Kind::Real, 0, 1000, false, false, "", "0"},
    {"material.bump-depth", Kind::Real, -10, 10, false, false, "", "1"},
    {"sweep1.style", Kind::Choice, 0, 0, false, false, "freeform|roadlike|align-surface", "freeform"},
    {"match.continuity", Kind::Choice, 0, 0, false, false, "position|tangency|curvature", "position"},
    {"material.type", Kind::Choice, 0, 0, false, false, "physically-based|custom|plaster|paint|plastic|metal|glass|gem|picture", "physically-based"},
    {"light.type", Kind::Choice, 0, 0, false, false, "point|spot|sun|rect", "point"},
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

// ---- closed-form effects of material settings -----------------------------------------------------------------------------------------------

inline constexpr double kPi = 3.14159265358979323846;

// Reflectance at normal incidence of a metal-rough surface blend: the dielectric value 0.04 for metallic 0, the base color value for metallic 1,
// the straight mix between them in between (the usual metallic-roughness convention of published real-time shading).
inline double SpecularF0(double metallic, double base_channel) { return 0.04 * (1.0 - metallic) + base_channel * metallic; }

// The microfacet width used by that convention is the roughness squared.
inline double RoughnessAlpha(double roughness) { return roughness * roughness; }

// A surface of opacity o drawn over a background: o times the surface value plus (1 - o) times the background value.
inline double CompositeOver(double opacity, double surface, double background) { return opacity * surface + (1.0 - opacity) * background; }

// Snell's law for light arriving from air (index 1): the angle in degrees inside a medium of the given index, for an angle of incidence in degrees.
inline double RefractedAngle(double index, double incident_degrees) {
  return std::asin(std::sin(incident_degrees * kPi / 180.0) / index) * 180.0 / kPi;
}

}  // namespace dino8::kernel::optionsettings56
