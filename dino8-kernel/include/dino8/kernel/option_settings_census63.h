#pragma once

// A small typed settings model for the options of modelling commands, display, materials and files (the "census63 model"): a table of
// named settings, each with a kind, a range or a list of allowed words and a default; a store that accepts only declared values and refuses
// every other with a message that names the setting; a text save and load that round-trips; an undo and redo history; the list of visible
// items of a group of on/off flags (menus, submenus, panels, toolbars); and three closed-form effects of command options.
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

namespace dino8::kernel::optionsettings63 {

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
    {"line.curve-tangent.reverse", Kind::Bool, 0, 0, false, false, "", "off"},
    {"line.four-points.infinite", Kind::Bool, 0, 0, false, false, "", "off"},
    {"line.surface-normal.length", Kind::Real, 0, 1000000, true, false, "", "1"},
    {"line.curve-extension.type", Kind::Choice, 0, 0, false, false, "line|arc|smooth", "line"},
    {"circle.deformable.point-count", Kind::Int, 4, 1000, false, false, "", "8"},
    {"rectangle.around-curve.aligned", Kind::Bool, 0, 0, false, false, "", "off"},
    {"loft.end-points", Kind::Bool, 0, 0, false, false, "", "off"},
    {"sweep1.rebuild-points", Kind::Int, 2, 1000, false, false, "", "10"},
    {"sweep1.refit-tolerance", Kind::Real, 0, 1000, true, false, "", "0.01"},
    {"extrude.taper-corner", Kind::Choice, 0, 0, false, false, "sharp|round", "sharp"},
    {"revolve.start-angle", Kind::Real, 0, 360, false, true, "", "0"},
    {"revolve.end-angle", Kind::Real, 0, 360, true, false, "", "360"},
    {"revolve.deformable", Kind::Bool, 0, 0, false, false, "", "off"},
    {"boolean.delete-input", Kind::Bool, 0, 0, false, false, "", "off"},
    {"rebuild.delete-input", Kind::Bool, 0, 0, false, false, "", "off"},
    {"rebuild.u-count", Kind::Int, 2, 1000, false, false, "", "10"},
    {"rebuild.v-count", Kind::Int, 2, 1000, false, false, "", "10"},
    {"trim.extend-cutters", Kind::Bool, 0, 0, false, false, "", "off"},
    {"trim.keep-original", Kind::Bool, 0, 0, false, false, "", "off"},
    {"split.shrink", Kind::Bool, 0, 0, false, false, "", "off"},
    {"project.delete-input", Kind::Bool, 0, 0, false, false, "", "off"},
    {"pull.delete-input", Kind::Bool, 0, 0, false, false, "", "off"},
    {"contour.count", Kind::Int, 1, 1000, false, false, "", "10"},
    {"menu.file.visible", Kind::Bool, 0, 0, false, false, "", "on"},
    {"menu.edit.visible", Kind::Bool, 0, 0, false, false, "", "on"},
    {"menu.view.visible", Kind::Bool, 0, 0, false, false, "", "on"},
    {"menu.surface.visible", Kind::Bool, 0, 0, false, false, "", "on"},
    {"menu.solid.visible", Kind::Bool, 0, 0, false, false, "", "on"},
    {"menu.dimension.visible", Kind::Bool, 0, 0, false, false, "", "on"},
    {"menu.transform.visible", Kind::Bool, 0, 0, false, false, "", "on"},
    {"menu.tools.visible", Kind::Bool, 0, 0, false, false, "", "on"},
    {"menu.analyze.visible", Kind::Bool, 0, 0, false, false, "", "on"},
    {"submenu.edit-select-objects.visible", Kind::Bool, 0, 0, false, false, "", "on"},
    {"submenu.edit-visibility.visible", Kind::Bool, 0, 0, false, false, "", "on"},
    {"submenu.edit-control-points.visible", Kind::Bool, 0, 0, false, false, "", "on"},
    {"submenu.curve-free-form.visible", Kind::Bool, 0, 0, false, false, "", "on"},
    {"submenu.curve-line.visible", Kind::Bool, 0, 0, false, false, "", "on"},
    {"submenu.curve-arc.visible", Kind::Bool, 0, 0, false, false, "", "on"},
    {"submenu.curve-circle.visible", Kind::Bool, 0, 0, false, false, "", "on"},
    {"submenu.curve-ellipse.visible", Kind::Bool, 0, 0, false, false, "", "on"},
    {"submenu.curve-rectangle.visible", Kind::Bool, 0, 0, false, false, "", "on"},
    {"submenu.curve-polygon.visible", Kind::Bool, 0, 0, false, false, "", "on"},
    {"submenu.curve-from-objects.visible", Kind::Bool, 0, 0, false, false, "", "on"},
    {"submenu.curve-edit-tools.visible", Kind::Bool, 0, 0, false, false, "", "on"},
    {"submenu.curve-point-objects.visible", Kind::Bool, 0, 0, false, false, "", "on"},
    {"submenu.surface-extrude-curve.visible", Kind::Bool, 0, 0, false, false, "", "on"},
    {"submenu.solid-box.visible", Kind::Bool, 0, 0, false, false, "", "on"},
    {"submenu.transform-array.visible", Kind::Bool, 0, 0, false, false, "", "on"},
    {"panel.library.visible", Kind::Bool, 0, 0, false, false, "", "on"},
    {"panel.properties-object.visible", Kind::Bool, 0, 0, false, false, "", "on"},
    {"toolbar.standard.visible", Kind::Bool, 0, 0, false, false, "", "on"},
    {"toolbar.main1.visible", Kind::Bool, 0, 0, false, false, "", "on"},
    {"toolbar.main2.visible", Kind::Bool, 0, 0, false, false, "", "on"},
    {"toolbar.viewport-layout.visible", Kind::Bool, 0, 0, false, false, "", "off"},
    {"toolbar.visibility.visible", Kind::Bool, 0, 0, false, false, "", "off"},
    {"toolbar.transform.visible", Kind::Bool, 0, 0, false, false, "", "off"},
    {"toolbar.curve-tools.visible", Kind::Bool, 0, 0, false, false, "", "off"},
    {"toolbar.surface-tools.visible", Kind::Bool, 0, 0, false, false, "", "off"},
    {"toolbar.solid-tools.visible", Kind::Bool, 0, 0, false, false, "", "off"},
    {"toolbar.subd-tools.visible", Kind::Bool, 0, 0, false, false, "", "off"},
    {"toolbar.mesh-tools.visible", Kind::Bool, 0, 0, false, false, "", "off"},
    {"toolbar.render-tools.visible", Kind::Bool, 0, 0, false, false, "", "off"},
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

// Evenly spaced contour planes: `count` planes cut a body of the given height into count + 1 slabs of equal thickness, so neighbouring planes are
// height / (count + 1) apart.
inline double ContourSpacing(double count, double height) { return height / (count + 1.0); }

// The angle swept by a partial revolution from `start` to `end` degrees counted counter-clockwise: the difference when end lies above start, else the
// difference plus a full turn.
inline double SweptAngle(double end, double start) { return end > start ? end - start : end - start + 360.0; }

// The number of control points of a surface with u points in one direction and v points in the other.
inline double SurfacePointCount(double u, double v) { return u * v; }

}  // namespace dino8::kernel::optionsettings63
