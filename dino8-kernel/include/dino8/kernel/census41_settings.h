// Typed settings model of Dino 8 (lane census41): a table of declared settings (kind, range or names, default), strict
// parsing of a setting value into its canonical text, a store with save / reload as a key=value text and undo / redo of
// accepted changes, and one closed-form helper (rounding to an increment). Header only, no dependency beyond the standard
// library.
#pragma once

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace dino8 {
namespace kernel {
namespace censusfortyone {

enum class Kind { Bool, Int, Real, Angle, Enum, Text };

struct Spec {
  const char* key;
  Kind kind;
  double lo;  // Int, Real, Angle: smallest accepted value; Text: largest length
  double hi;  // Int, Real, Angle: largest accepted value
  std::vector<std::string> names;  // Enum: the accepted names
  const char* def;  // the default, written in canonical form
};

inline const char* KindName(Kind k) {
  switch (k) {
    case Kind::Bool: return "bool";
    case Kind::Int: return "int";
    case Kind::Real: return "real";
    case Kind::Angle: return "angle";
    case Kind::Enum: return "enum";
    case Kind::Text: return "text";
  }
  return "";
}

inline std::string Num(double v) {
  char buf[64];
  std::snprintf(buf, sizeof buf, "%g", v);
  return buf;
}

// The declared settings, in the order of the settings text.
inline const std::vector<Spec>& Table() {
  static const std::vector<Spec> t = {
      // drafting system variables and dimension style settings
      {"AUTOCOMPLETEDELAY", Kind::Real, 0, 10, {}, "0.3"},
      {"CLIPROMPTUPDATELINES", Kind::Int, 1, 50, {}, "3"},
      {"CMDINPUTHISTORYMAX", Kind::Int, 0, 200, {}, "20"},
      {"DIMALTTD", Kind::Int, 0, 8, {}, "2"},
      {"DIMANNO", Kind::Bool, 0, 0, {}, "false"},
      {"DIMATFIT", Kind::Enum, 0, 0, {"text_and_arrows", "arrows_first", "text_first", "best_fit"}, "best_fit"},
      {"DIMAZIN", Kind::Enum, 0, 0, {"keep_all", "drop_leading", "drop_trailing", "drop_both"}, "keep_all"},
      {"DIMJOGANG", Kind::Real, 5, 90, {}, "45"},
      {"DIMSD1", Kind::Bool, 0, 0, {}, "false"},
      {"DIMSD2", Kind::Bool, 0, 0, {}, "false"},
      {"DIMSE1", Kind::Bool, 0, 0, {}, "false"},
      {"DIMSE2", Kind::Bool, 0, 0, {}, "false"},
      {"DIMTIX", Kind::Bool, 0, 0, {}, "false"},
      {"DIMTOLJ", Kind::Enum, 0, 0, {"bottom", "middle", "top"}, "middle"},
      {"DIMTSZ", Kind::Real, 0, 100, {}, "0"},
      {"DIMTVP", Kind::Real, -10, 10, {}, "0"},
      {"DIMTXTDIRECTION", Kind::Enum, 0, 0, {"left_to_right", "right_to_left"}, "left_to_right"},
      {"DIMBLK", Kind::Text, 31, 0, {}, "arrow"},
      {"DIMTXSTY", Kind::Text, 31, 0, {}, "standard"},
      {"HPBOUNDRETAIN", Kind::Bool, 0, 0, {}, "false"},
      {"HPSPACE", Kind::Real, 0.001, 1000, {}, "1"},
      {"HPISLANDDETECTION", Kind::Enum, 0, 0, {"normal", "outer", "ignore"}, "normal"},
      {"LISPINIT", Kind::Bool, 0, 0, {}, "true"},
      {"PALETTEOPAQUE", Kind::Int, 0, 100, {}, "100"},
      {"PLOTTRANSPARENCYOVERRIDE", Kind::Enum, 0, 0, {"object_value", "always_plot", "never_plot"}, "object_value"},
      {"RIBBONDOCKEDHEIGHT", Kind::Int, 100, 1000, {}, "200"},
      {"TOOLTIPTRANSPARENCY", Kind::Int, 0, 100, {}, "0"},
      {"TSPACEFAC", Kind::Real, 0.25, 4, {}, "1"},
      {"TSPACETYPE", Kind::Enum, 0, 0, {"at_least", "exactly"}, "at_least"},
      {"TSTACKALIGN", Kind::Enum, 0, 0, {"bottom", "centre", "top"}, "centre"},
      {"WSCURRENT", Kind::Text, 63, 0, {}, "drafting"},
      {"suppress_dimension_line_1", Kind::Bool, 0, 0, {}, "false"},
      {"round_off", Kind::Real, 0, 1000, {}, "0"},
      {"overall_scale", Kind::Real, 0.0001, 10000, {}, "1"},
      {"offset_from_dim_line", Kind::Real, 0, 100, {}, "0.625"},
      {"fraction_height_scale", Kind::Real, 0.1, 10, {}, "1"},
      // building tool parameters
      {"wall_structure", Kind::Enum, 0, 0, {"basic", "composite", "complex"}, "basic"},
      {"wall_height", Kind::Real, 0.01, 1000, {}, "3"},
      {"wall_thickness", Kind::Real, 0.001, 100, {}, "0.2"},
      {"reference_line_offset", Kind::Real, -100, 100, {}, "0"},
      {"column_cross_section", Kind::Enum, 0, 0, {"rectangular", "circular", "profile"}, "rectangular"},
      {"column_orientation", Kind::Angle, -1000000, 1000000, {}, "0"},
      {"slab_thickness", Kind::Real, 0.001, 100, {}, "0.25"},
      {"slab_edge_type", Kind::Enum, 0, 0, {"vertical", "perpendicular", "custom"}, "vertical"},
      {"roof_eaves_overhang", Kind::Real, 0, 100, {}, "0.5"},
      {"roof_structure", Kind::Enum, 0, 0, {"basic", "composite", "profile"}, "basic"},
      {"shell_thickness", Kind::Real, 0.001, 100, {}, "0.15"},
      {"shell_contour_edge_angle", Kind::Real, 0, 90, {}, "0"},
      // user interface preferences
      {"display_tooltips", Kind::Bool, 0, 0, {}, "true"},
      {"developer_extras", Kind::Bool, 0, 0, {}, "false"},
      {"translate_interface", Kind::Bool, 0, 0, {}, "true"},
      {"language", Kind::Enum, 0, 0, {"english", "french", "german", "spanish"}, "english"},
      {"temporary_windows", Kind::Enum, 0, 0, {"popup", "window"}, "popup"},
      {"header_menu_collapse", Kind::Enum, 0, 0, {"never", "always", "automatic"}, "never"},
      {"mini_axis_size", Kind::Int, 10, 64, {}, "25"},
      {"resolution_scale", Kind::Real, 0.25, 4, {}, "1"},
      {"viewport_gizmo_size", Kind::Int, 10, 200, {}, "75"},
      {"undo_steps", Kind::Int, 0, 256, {}, "32"},
      {"vertex_merge_distance", Kind::Real, 0, 1, {}, "0.0001"},
      {"drag_threshold", Kind::Int, 3, 1024, {}, "5"},
  };
  return t;
}

// One line that states the declaration of a setting.
inline std::string Describe(const Spec& s) {
  std::string d = std::string("kind=") + KindName(s.kind) + ";default=" + s.def;
  if (s.kind == Kind::Int || s.kind == Kind::Real || s.kind == Kind::Angle) d += ";lo=" + Num(s.lo) + ";hi=" + Num(s.hi);
  if (s.kind == Kind::Text) d += ";max=" + Num(s.lo);
  if (s.kind == Kind::Enum) {
    d += ";names=";
    for (std::size_t i = 0; i < s.names.size(); ++i) d += (i ? "|" : "") + s.names[i];
  }
  return d;
}

struct Outcome {
  bool ok;
  std::string text;  // the canonical value, or the message when not ok
};

namespace detail {

inline bool IsDigit(char c) { return c >= '0' && c <= '9'; }

// the decimal number text -?d{1,15}(.d{1,15})? and nothing else
inline bool PlainNumber(const std::string& t, bool allow_fraction) {
  std::size_t i = 0;
  if (i < t.size() && t[i] == '-') ++i;
  std::size_t ints = 0;
  while (i < t.size() && IsDigit(t[i])) { ++i; ++ints; }
  if (ints < 1 || ints > 15) return false;
  if (i == t.size()) return true;
  if (!allow_fraction || t[i] != '.') return false;
  ++i;
  std::size_t fr = 0;
  while (i < t.size() && IsDigit(t[i])) { ++i; ++fr; }
  return fr >= 1 && fr <= 15 && i == t.size();
}

// The plain decimal text (no exponent) with the fewest digits after the point (0 to 15) that reads back as exactly the same double; a value that
// was read from at most 15 digits after the point, or rounded to 9 places, always has one.
inline std::string ShortestText(double v) {
  char buf[400];
  for (int places = 0; places <= 15; ++places) {
    std::snprintf(buf, sizeof buf, "%.*f", places, v);
    if (std::strtod(buf, nullptr) == v) break;
  }
  return buf;
}

inline std::string Message(const Spec& s, const std::string& got) {
  const std::string k = std::string(s.key) + ": expected ";
  switch (s.kind) {
    case Kind::Bool: return k + "true, false, 1 or 0, got '" + got + "'";
    case Kind::Int: return k + "a whole number from " + Num(s.lo) + " to " + Num(s.hi) + ", got '" + got + "'";
    case Kind::Real:
    case Kind::Angle: return k + "a number from " + Num(s.lo) + " to " + Num(s.hi) + ", got '" + got + "'";
    case Kind::Enum: {
      std::string m = k + "one of: ";
      for (std::size_t i = 0; i < s.names.size(); ++i) m += (i ? ", " : "") + s.names[i];
      return m + "; got '" + got + "'";
    }
    case Kind::Text: return k + "1 to " + Num(s.lo) + " characters without control characters";
  }
  return k;
}

}  // namespace detail

// The canonical text of a value of a setting, or the message that refuses it.
inline Outcome Canonicalise(const Spec& s, const std::string& in) {
  switch (s.kind) {
    case Kind::Bool:
      if (in == "true" || in == "1") return {true, "true"};
      if (in == "false" || in == "0") return {true, "false"};
      break;
    case Kind::Int: {
      if (!detail::PlainNumber(in, false)) break;
      const long long v = std::strtoll(in.c_str(), nullptr, 10);
      if (v < s.lo || v > s.hi) break;
      return {true, std::to_string(v)};
    }
    case Kind::Real:
    case Kind::Angle: {
      if (!detail::PlainNumber(in, true)) break;
      double v = std::strtod(in.c_str(), nullptr);
      if (v < s.lo || v > s.hi) break;
      if (s.kind == Kind::Angle) {
        v = std::fmod(v, 360.0);
        if (v < 0) v += 360.0;
        v = std::round(v * 1e9) / 1e9;  // nine places, so that the text is short and loads back
        if (v >= 360.0) v = 0.0;
      }
      if (v == 0.0) v = 0.0;  // minus zero is written as 0
      return {true, detail::ShortestText(v)};
    }
    case Kind::Enum:
      for (const std::string& n : s.names)
        if (in == n) return {true, n};
      break;
    case Kind::Text: {
      bool good = !in.empty() && static_cast<double>(in.size()) <= s.lo;
      for (char c : in)
        if (static_cast<unsigned char>(c) < 0x20 || static_cast<unsigned char>(c) == 0x7f) good = false;
      if (good) return {true, in};
      return {false, detail::Message(s, in)};
    }
  }
  return {false, detail::Message(s, in)};
}

// The values of all settings with undo and redo of accepted changes.
class Store {
 public:
  Store() {
    for (const Spec& s : Table()) values_.push_back(s.def);
  }

  static int Find(const std::string& key) {
    const std::vector<Spec>& t = Table();
    for (std::size_t i = 0; i < t.size(); ++i)
      if (key == t[i].key) return static_cast<int>(i);
    return -1;
  }
  std::string Get(const std::string& key) const {
    const int i = Find(key);
    return i < 0 ? std::string() : values_[static_cast<std::size_t>(i)];
  }

  // Sets one value. A refused value leaves everything unchanged and fills `msg`. A value equal to the held one is accepted
  // and is not an undo step; every other accepted change is one step and drops the redo steps.
  bool Set(const std::string& key, const std::string& text, std::string* msg) {
    const int i = Find(key);
    if (i < 0) {
      if (msg) *msg = "unknown setting '" + key + "'";
      return false;
    }
    const Outcome o = Canonicalise(Table()[static_cast<std::size_t>(i)], text);
    if (!o.ok) {
      if (msg) *msg = o.text;
      return false;
    }
    std::string& cur = values_[static_cast<std::size_t>(i)];
    if (cur == o.text) return true;
    undo_.push_back({i, cur, o.text});
    redo_.clear();
    cur = o.text;
    return true;
  }
  bool Reset(const std::string& key) {
    const int i = Find(key);
    if (i < 0) return false;
    return Set(key, Table()[static_cast<std::size_t>(i)].def, nullptr);
  }
  bool Undo() {
    if (undo_.empty()) return false;
    const Step s = undo_.back();
    undo_.pop_back();
    values_[static_cast<std::size_t>(s.index)] = s.before;
    redo_.push_back(s);
    return true;
  }
  bool Redo() {
    if (redo_.empty()) return false;
    const Step s = redo_.back();
    redo_.pop_back();
    values_[static_cast<std::size_t>(s.index)] = s.after;
    undo_.push_back(s);
    return true;
  }

  // One line key=value per setting, in the order of the table.
  std::string Save() const {
    std::string out;
    const std::vector<Spec>& t = Table();
    for (std::size_t i = 0; i < t.size(); ++i) out += std::string(t[i].key) + "=" + values_[i] + "\n";
    return out;
  }

  // Replaces all values by those of the text (a setting that is not named gets its default) and drops the undo and redo
  // steps. A bad line (no =, unknown or repeated key, refused value) fails the whole load with the line number and leaves the
  // store unchanged.
  bool Load(const std::string& text, std::string* msg) {
    std::vector<std::string> next;
    std::vector<bool> seen(Table().size(), false);
    for (const Spec& s : Table()) next.push_back(s.def);
    std::size_t pos = 0;
    int line = 0;
    while (pos < text.size()) {
      std::size_t end = text.find('\n', pos);
      if (end == std::string::npos) end = text.size();
      const std::string ln = text.substr(pos, end - pos);
      pos = end + 1;
      ++line;
      const std::string at = "line " + std::to_string(line) + ": ";
      const std::size_t eq = ln.find('=');
      if (eq == std::string::npos) {
        if (msg) *msg = at + "expected key=value";
        return false;
      }
      const std::string key = ln.substr(0, eq);
      const int i = Find(key);
      if (i < 0) {
        if (msg) *msg = at + "unknown setting '" + key + "'";
        return false;
      }
      if (seen[static_cast<std::size_t>(i)]) {
        if (msg) *msg = at + "duplicate setting '" + key + "'";
        return false;
      }
      seen[static_cast<std::size_t>(i)] = true;
      const Outcome o = Canonicalise(Table()[static_cast<std::size_t>(i)], ln.substr(eq + 1));
      if (!o.ok) {
        if (msg) *msg = at + o.text;
        return false;
      }
      next[static_cast<std::size_t>(i)] = o.text;
    }
    values_ = next;
    undo_.clear();
    redo_.clear();
    return true;
  }

 private:
  struct Step {
    int index;
    std::string before;
    std::string after;
  };
  std::vector<std::string> values_;
  std::vector<Step> undo_;
  std::vector<Step> redo_;
};

// A value rounded to the nearest multiple of an increment (a half goes away from zero); an increment that is not above 0 leaves the value as it is.
inline double RoundToIncrement(double value, double increment) {
  if (!(increment > 0.0)) return value;
  return std::round(value / increment) * increment;
}

}  // namespace censusfortyone
}  // namespace kernel
}  // namespace dino8
