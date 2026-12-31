#pragma once

// A small typed settings model for application, document, layer, print, input, gesture and panel options (the "census78 model"): a table of
// named settings, each with a kind, a range or a list of allowed words and a default; a store that accepts only declared values and refuses
// every other with a message that names the setting; a text save and load that round-trips; an undo and redo history; the list of visible
// items of a group of on/off flags (property tabs, option pages, parameter menu items); and a set of closed-form effects of the options
// (layer filter, sublayer depth, typed points, constraints, box picks, wheel zoom, key nudge). The reading and checking of values follows the model
// of option_settings_census63.h, which this header does not include: the table, the store and the effects are its own.
//
// Conventions of the model (all chosen here, none taken from another program).
//  * Kinds: Bool (the words on and off), Int (an optional minus sign and 1 to 9 digits), Real (a finite decimal number made of digits, sign,
//    point and exponent only), Choice (one of the words listed in `choices`, case sensitive).
//  * The stored form is canonical: integers without leading zeros, reals with 15 significant digits (%.15g, minus zero as 0), no spaces.
//  * Range: lo and hi are inclusive unless lo_excl or hi_excl is set. Choices ignore lo and hi.
//  * Save writes one `key=value` line per setting in table order. Load starts from the defaults, accepts blank lines, refuses a line without
//    `=`, an unknown key and an invalid value, and then leaves its target unchanged.

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace dino8::kernel::optionsettings78 {

enum class Kind { Bool, Int, Real, Choice };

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
    {"layer.filter.match", Kind::Choice, 0, 0, false, false, "contains|prefix|exact", "contains"},
    {"layer.sublayer.max-depth", Kind::Int, 1, 32, false, false, "", "8"},
    {"layer.detail.color-override", Kind::Bool, 0, 0, false, false, "", "off"},
    {"layer.detail.linetype-override", Kind::Bool, 0, 0, false, false, "", "off"},
    {"layer.detail.print-width", Kind::Real, 0, 100, false, false, "", "0"},
    {"layer.detail.print-color-override", Kind::Bool, 0, 0, false, false, "", "off"},
    {"layer.new.visible", Kind::Bool, 0, 0, false, false, "", "on"},
    {"layer.current.index", Kind::Int, 0, 9999, false, false, "", "0"},
    {"print.output-type", Kind::Choice, 0, 0, false, false, "vector|raster", "vector"},
    {"print.output-color", Kind::Choice, 0, 0, false, false, "display|print|black-white", "display"},
    {"print.area", Kind::Choice, 0, 0, false, false, "extents|window|view", "extents"},
    {"input.record-history", Kind::Bool, 0, 0, false, false, "", "on"},
    {"input.space-is-enter", Kind::Bool, 0, 0, false, false, "", "on"},
    {"input.right-click-is-enter", Kind::Bool, 0, 0, false, false, "", "on"},
    {"input.hyphen-prefix", Kind::Bool, 0, 0, false, false, "", "on"},
    {"input.underscore-prefix", Kind::Bool, 0, 0, false, false, "", "on"},
    {"input.prompt-options", Kind::Bool, 0, 0, false, false, "", "on"},
    {"input.autocomplete", Kind::Bool, 0, 0, false, false, "", "on"},
    {"input.preselect", Kind::Bool, 0, 0, false, false, "", "on"},
    {"input.absolute-coords", Kind::Bool, 0, 0, false, false, "", "on"},
    {"input.relative-coords", Kind::Bool, 0, 0, false, false, "", "on"},
    {"input.distance-constraint", Kind::Bool, 0, 0, false, false, "", "on"},
    {"input.direction-constraint", Kind::Bool, 0, 0, false, false, "", "on"},
    {"gesture.shift-ortho", Kind::Bool, 0, 0, false, false, "", "on"},
    {"gesture.ctrl-elevator", Kind::Bool, 0, 0, false, false, "", "on"},
    {"gesture.alt-copy", Kind::Bool, 0, 0, false, false, "", "on"},
    {"gesture.ctrl-shift-subobject", Kind::Bool, 0, 0, false, false, "", "on"},
    {"gesture.shift-click-add", Kind::Bool, 0, 0, false, false, "", "on"},
    {"gesture.ctrl-click-remove", Kind::Bool, 0, 0, false, false, "", "on"},
    {"gesture.window-select", Kind::Bool, 0, 0, false, false, "", "on"},
    {"gesture.crossing-select", Kind::Bool, 0, 0, false, false, "", "on"},
    {"mouse.right-drag-rotate", Kind::Bool, 0, 0, false, false, "", "on"},
    {"mouse.shift-right-drag-pan", Kind::Bool, 0, 0, false, false, "", "on"},
    {"mouse.ctrl-right-drag-zoom", Kind::Bool, 0, 0, false, false, "", "on"},
    {"mouse.wheel-zoom-step", Kind::Real, 1, 10, true, false, "", "1.2"},
    {"keys.nudge-step", Kind::Real, 0, 1000, true, false, "", "1"},
    {"propertytab.display.visible", Kind::Bool, 0, 0, false, false, "", "on"},
    {"propertytab.material.visible", Kind::Bool, 0, 0, false, false, "", "on"},
    {"propertytab.decals.visible", Kind::Bool, 0, 0, false, false, "", "on"},
    {"propertytab.texture-mapping.visible", Kind::Bool, 0, 0, false, false, "", "on"},
    {"propertytab.details.visible", Kind::Bool, 0, 0, false, false, "", "on"},
    {"propertytab.page-layout.visible", Kind::Bool, 0, 0, false, false, "", "on"},
    {"optionpage.intellipoint.visible", Kind::Bool, 0, 0, false, false, "", "on"},
    {"optionpage.tablet.visible", Kind::Bool, 0, 0, false, false, "", "on"},
    {"optionpage.touch.visible", Kind::Bool, 0, 0, false, false, "", "on"},
    {"optionpage.annotation-style.visible", Kind::Bool, 0, 0, false, false, "", "on"},
    {"optionpage.rendering.visible", Kind::Bool, 0, 0, false, false, "", "on"},
    {"parammenu.set-one-point.visible", Kind::Bool, 0, 0, false, false, "", "on"},
    {"parammenu.set-multiple-points.visible", Kind::Bool, 0, 0, false, false, "", "on"},
    {"parammenu.manage-collection.visible", Kind::Bool, 0, 0, false, false, "", "on"},
    {"parammenu.clear-values.visible", Kind::Bool, 0, 0, false, false, "", "on"},
    {"parammenu.extract-parameter.visible", Kind::Bool, 0, 0, false, false, "", "on"},
    {"prefpage.developer.visible", Kind::Bool, 0, 0, false, false, "", "on"},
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

}  // namespace detail

// Checks `text` against the spec. On success returns true and sets `canon`; on failure returns false and sets `message`.
inline bool Validate(const Spec& sp, const std::string& text, std::string& canon, std::string& message) {
  bool ok = false;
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

// ---- effects --------------------------------------------------------------------------------------------------------------------------------

// The keys of the entries of one group (`group` followed by a point) whose value is the word on, in table order: the items a menu bar, a menu,
// a panel list or a toolbar list shows.
inline std::vector<std::string> VisibleKeys(const Settings& settings, const std::string& group) {
  std::vector<std::string> out;
  const std::string prefix = group + ".";
  for (std::size_t i = 0; i < kSpecCount; ++i) {
    const std::string key = kSpecs[i].key;
    if (key.compare(0, prefix.size(), prefix) == 0 && settings.Get(key) == "on") out.push_back(key);
  }
  return out;
}

// ---- closed-form effects of the options ---------------------------------------------------------------------------------------------------
// (all rules below are this model's own definitions; each one is a small formula pinned by tables from an independent oracle)

// A layer name against a typed filter text. Mode `contains`: the pattern occurs anywhere in the name; `prefix`: the name starts with the pattern;
// `exact`: the name equals the pattern; letter case is ignored (ASCII letters). An empty pattern matches every name; an unknown mode matches none.
inline bool LayerNameMatches(const std::string& mode, const std::string& name, const std::string& pattern) {
  std::string n = name, p = pattern;
  for (char& c : n) c = (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
  for (char& c : p) c = (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
  if (mode != "contains" && mode != "prefix" && mode != "exact") return false;
  if (p.empty()) return true;
  if (mode == "exact") return n == p;
  if (mode == "prefix") return n.compare(0, p.size(), p) == 0;
  return n.find(p) != std::string::npos;
}

// A child layer may be added under a parent of the given depth (a top-level layer has depth 1) when the child's depth stays within the limit.
inline bool CanAddSublayer(long parent_depth, long max_depth) { return parent_depth + 1 <= max_depth; }

struct Vec3 {
  double x, y, z;
};

// A typed point: with the relative switch on the three numbers are offsets from the last point, with it off they are the point itself.
inline Vec3 TypedPoint(bool relative, const Vec3& last, const Vec3& typed) {
  if (!relative) return typed;
  return {last.x + typed.x, last.y + typed.y, last.z + typed.z};
}

// Distance constraint: with the switch on the pointer point is replaced by the point at the typed distance from the last point along the direction to
// the pointer (a pointer on the last point gives the last point); with it off the pointer point is kept.
inline Vec3 DistancePoint(bool on, const Vec3& last, const Vec3& pointer, double distance) {
  if (!on) return pointer;
  const double dx = pointer.x - last.x, dy = pointer.y - last.y, dz = pointer.z - last.z;
  const double len = std::sqrt(dx * dx + dy * dy + dz * dz);
  if (len == 0) return last;
  const double f = distance / len;
  return {last.x + dx * f, last.y + dy * f, last.z + dz * f};
}

// Direction constraint: with the switch on the pointer point is projected onto the line through the last point along `direction` (a zero direction
// keeps the pointer point); with it off the pointer point is kept.
inline Vec3 DirectionPoint(bool on, const Vec3& last, const Vec3& direction, const Vec3& pointer) {
  if (!on) return pointer;
  const double len2 = direction.x * direction.x + direction.y * direction.y + direction.z * direction.z;
  if (len2 == 0) return pointer;
  const double t = ((pointer.x - last.x) * direction.x + (pointer.y - last.y) * direction.y + (pointer.z - last.z) * direction.z) / len2;
  return {last.x + direction.x * t, last.y + direction.y * t, last.z + direction.z * t};
}

// Orthogonal constraint in the plane: with the switch on only the larger of the two displacement components from the last point is kept (the x
// component when they are equal in size); with it off the pointer point is kept. Returns x in [0] and y in [1].
inline Vec3 OrthoPoint(bool on, double last_x, double last_y, double x, double y) {
  if (!on) return {x, y, 0};
  const double dx = x - last_x, dy = y - last_y;
  const double ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
  if (ax >= ay) return {x, last_y, 0};
  return {last_x, y, 0};
}

// Window and crossing picks of an object box (x0, y0, x1, y1 in any corner order) by a rectangle given the same way. A window picks an object whose
// box lies inside the rectangle, edges touching included; a crossing picks an object whose box shares at least one point with the rectangle. A switch
// that is off picks nothing.
struct Rect {
  double x0, y0, x1, y1;
};
inline Rect Ordered(const Rect& r) { return {r.x0 < r.x1 ? r.x0 : r.x1, r.y0 < r.y1 ? r.y0 : r.y1, r.x0 < r.x1 ? r.x1 : r.x0, r.y0 < r.y1 ? r.y1 : r.y0}; }
inline bool WindowPicks(bool on, const Rect& window, const Rect& object) {
  const Rect w = Ordered(window), o = Ordered(object);
  return on && o.x0 >= w.x0 && o.x1 <= w.x1 && o.y0 >= w.y0 && o.y1 <= w.y1;
}
inline bool CrossingPicks(bool on, const Rect& window, const Rect& object) {
  const Rect w = Ordered(window), o = Ordered(object);
  return on && o.x0 <= w.x1 && o.x1 >= w.x0 && o.y0 <= w.y1 && o.y1 >= w.y0;
}

// The view scale after a number of wheel notches (negative notches zoom the other way): step raised to the number of notches.
inline double WheelZoomScale(double step, double notches) { return std::pow(step, notches); }

// A coordinate after a number of arrow-key nudges (negative counts move the other way): the coordinate plus step times count.
inline double NudgedCoordinate(double coordinate, double step, double count) { return coordinate + step * count; }

}  // namespace dino8::kernel::optionsettings78
