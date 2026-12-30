// Typed settings model of Dino 8, second table (lane census42): the declared settings of the render, project, physics and
// preference rows of this lane, held by a store with save / reload as a key=value text and undo / redo of accepted changes
// (a strict parser turns the text of a value into its canonical form or a message), and six closed-form
// helpers (view turn, opacity, texture offset wrap, damped speed, exploded coordinate, snapping decision). Header only.
#pragma once

#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

#include <cstdio>
#include <cstdlib>
#include <utility>

namespace dino8 {
namespace kernel {
namespace censusfortytwo {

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

// The declared settings, in the order of the settings text.
inline const std::vector<Spec>& Table() {
  static const std::vector<Spec> t = {
      // render window settings
      {"mouse_sensitivity", Kind::Real, 0.1, 10, {}, "1"},
      {"invert_vertical_look", Kind::Bool, 0, 0, {}, "false"},
      {"controls_overlay_visible", Kind::Bool, 0, 0, {}, "false"},
      {"hide_screen_controls", Kind::Bool, 0, 0, {}, "false"},
      {"interface_language", Kind::Enum, 0, 0, {"english", "french", "german", "spanish", "italian", "japanese"}, "english"},
      {"material_type", Kind::Enum, 0, 0, {"standard", "glass", "water", "foliage", "emissive"}, "standard"},
      {"transparency_amount", Kind::Real, 0, 1, {}, "0"},
      {"texture_offset_u", Kind::Real, -100, 100, {}, "0"},
      // project and proposal settings
      {"default_member_role", Kind::Enum, 0, 0, {"viewer", "commenter", "editor", "administrator"}, "viewer"},
      {"layer_terrain_visible", Kind::Bool, 0, 0, {}, "true"},
      {"tint_buildings_by_function", Kind::Bool, 0, 0, {}, "true"},
      {"snap_distance_pixels", Kind::Real, 1, 50, {}, "10"},
      {"section_plane_offset", Kind::Real, -10000, 10000, {}, "0"},
      {"explode_amount", Kind::Real, 0, 10, {}, "0"},
      {"notification_channel", Kind::Enum, 0, 0, {"none", "in_app", "email", "in_app_and_email"}, "in_app"},
      {"invitation_role", Kind::Enum, 0, 0, {"viewer", "editor", "administrator"}, "viewer"},
      // physics and preference settings
      {"wind_force_strength", Kind::Real, -1000, 1000, {}, "1"},
      {"vortex_force_strength", Kind::Real, -1000, 1000, {}, "1"},
      {"harmonic_force_stiffness", Kind::Real, 0, 1000, {}, "1"},
      {"charge_force_strength", Kind::Real, -1000, 1000, {}, "1"},
      {"turbulence_noise_size", Kind::Real, 0.01, 100, {}, "1"},
      {"drag_linear_coefficient", Kind::Real, 0, 1, {}, "0.1"},
      {"collision_damping", Kind::Real, 0, 1, {}, "0.1"},
      {"cloth_quality_steps", Kind::Int, 1, 80, {}, "5"},
      {"cloth_pin_stiffness", Kind::Real, 0, 50, {}, "1"},
      {"cloth_pressure", Kind::Real, -1000, 1000, {}, "0"},
      {"cloth_self_collision_distance", Kind::Real, 0.001, 0.1, {}, "0.015"},
      {"soft_body_goal_strength", Kind::Real, 0, 1, {}, "0.7"},
      {"soft_body_edge_stiffness", Kind::Real, 0, 1, {}, "0.5"},
      {"fluid_domain_resolution", Kind::Int, 8, 1024, {}, "64"},
      {"fluid_domain_type", Kind::Enum, 0, 0, {"gas", "liquid"}, "gas"},
      {"fluid_viscosity", Kind::Real, 0, 1000, {}, "0.05"},
      {"fluid_noise_scale", Kind::Int, 1, 10, {}, "2"},
      {"fluid_border_collision", Kind::Enum, 0, 0, {"closed", "open", "vertical_open", "horizontal_open"}, "closed"},
      {"fluid_surface_tension", Kind::Real, 0, 100, {}, "0"},
      {"rigid_body_world_substeps", Kind::Int, 1, 1000, {}, "10"},
      {"rigid_body_enabled", Kind::Bool, 0, 0, {}, "true"},
      {"rigid_body_type", Kind::Enum, 0, 0, {"active", "passive"}, "active"},
      {"rigid_body_mass", Kind::Real, 0.001, 10000, {}, "1"},
      {"rigid_body_friction", Kind::Real, 0, 1, {}, "0.5"},
      {"rigid_body_bounciness", Kind::Real, 0, 1, {}, "0"},
      {"rigid_body_collision_shape", Kind::Enum, 0, 0, {"box", "sphere", "capsule", "cylinder", "cone", "convex_hull", "mesh"}, "convex_hull"},
      {"rigid_body_margin", Kind::Real, 0, 1, {}, "0.04"},
      {"rigid_body_linear_damping", Kind::Real, 0, 1, {}, "0.04"},
      {"rigid_body_deactivation", Kind::Bool, 0, 0, {}, "false"},
      {"hinge_limit_angle", Kind::Angle, -1e+06, 1e+06, {}, "0"},
      {"motor_target_velocity", Kind::Real, -1000, 1000, {}, "1"},
      {"particle_count", Kind::Int, 1, 1e+07, {}, "1000"},
      {"particle_initial_speed", Kind::Real, 0, 1000, {}, "1"},
      {"particle_gravity_factor", Kind::Real, -100, 100, {}, "1"},
      {"particle_render_as", Kind::Enum, 0, 0, {"none", "halo", "line", "path", "object", "collection", "billboard"}, "halo"},
      {"particle_child_count", Kind::Int, 0, 100000, {}, "10"},
      {"point_cache_frame_start", Kind::Int, 0, 1e+06, {}, "1"},
      {"undo_memory_limit_mb", Kind::Int, 0, 65536, {}, "0"},
      {"sequencer_disk_cache", Kind::Bool, 0, 0, {}, "false"},
      {"audio_sample_rate", Kind::Enum, 0, 0, {"44100", "48000", "96000", "192000"}, "48000"},
      {"graphics_backend", Kind::Enum, 0, 0, {"opengl", "vulkan"}, "opengl"},
      {"viewport_antialiasing", Kind::Enum, 0, 0, {"off", "fxaa", "2x", "4x", "8x"}, "fxaa"},
      {"anisotropic_filtering", Kind::Enum, 0, 0, {"off", "2x", "4x", "8x", "16x"}, "2x"},
      {"allow_online_access", Kind::Bool, 0, 0, {}, "false"},
  };
  return t;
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

// How far the view turns, in degrees, for a mouse movement of `pixels` at a sensitivity: pixels * sensitivity / 10, reversed in sign when the
// vertical look is inverted.
inline double TurnDegrees(double pixels, double sensitivity, bool invert) {
  const double d = pixels * sensitivity / 10.0;
  return invert ? -d : d;
}

// The opacity of a surface whose transparency amount is a fraction from 0 to 1.
inline double OpacityOf(double transparency) { return 1.0 - transparency; }

// A texture coordinate moved by an offset and wrapped back into the range from 0 up to below 1.
inline double WrappedCoordinate(double coordinate, double offset) {
  const double v = coordinate + offset;
  const double w = v - std::floor(v);
  return w >= 1.0 ? 0.0 : w;  // a tiny negative sum rounds up to exactly 1
}

// The speed left after `seconds` of damping at a fraction lost per second: speed * (1 - damping) ^ seconds.
inline double DampedSpeed(double speed, double damping, double seconds) { return speed * std::pow(1.0 - damping, seconds); }

// One coordinate of a part moved away from the centre of the model by an explode amount: centre + (part - centre) * (1 + amount).
inline double ExplodedCoordinate(double part, double centre, double amount) { return centre + (part - centre) * (1.0 + amount); }

// Whether a cursor at `distance` pixels from a snap target is pulled onto it: at the limit and closer, yes.
inline bool Snaps(double distance, double limit) { return distance <= limit; }

}  // namespace censusfortytwo
}  // namespace kernel
}  // namespace dino8
