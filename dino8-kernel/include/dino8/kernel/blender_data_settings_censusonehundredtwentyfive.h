#pragma once

// Typed settings of the animation, curve, sculpt, clip, grease-pencil, sequencer, viewport, text and object setting rows of the Blender groups (radii, weights,
// sizes, counts, angles, mode and type words, switches)
// (header only, namespace dino8::kernel::blenderdatasettings). The setting kinds, their text rules (Spec, Canonical) come from
// model_settings_table.h; this file declares the settings registry and a Model over it that behaves the same way: Set takes the text a person
// types, checks it against the setting's declared rules, stores the canonical spelling and refuses anything else with a message that
// names the setting, leaving the stored value as it was; every change that alters a value is journaled for Undo and Redo; Save writes one
// "key=value" line per setting in key order and Load reads such text back, counting the lines it could not apply.

#include <cstddef>
#include <cstdlib>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/model_settings_table.h"

namespace dino8::kernel::blenderdatasettings {

namespace ms = dino8::kernel::modelsettings;

using ms::Kind;
using ms::Spec;

// The declared settings (Dino 8's own names, words, ranges and defaults).
inline std::vector<Spec> BuildRegistry() {
  return {
      ms::MkChoice("animation.fcurve_extrapolation", {"constant", "linear", "cyclic", "cyclic_offset"}, "constant"),
      ms::MkChoice("animation.keyframe_handle_type", {"auto_clamped", "auto", "vector", "aligned", "free"}, "auto_clamped"),
      ms::MkChoice("curve.handle_type", {"automatic", "vector", "aligned", "free"}, "automatic"),
      ms::MkReal("curve.point_radius", 1.0, 0.0, 1000.0, false),
      ms::MkReal("curve.goal_weight", 1.0, 0.0, 1.0, false),
      ms::MkReal("hair_sculpt.minimum_distance", 0.05, 0.0, 100.0, true),
      ms::MkReal("sculpt.detail_size_pixels", 10.0, 0.5, 40.0, false),
      ms::MkReal("object.remesh_voxel_size", 0.25, 0.0, 1000.0, true),
      ms::MkWhole("clip.prefetch_frame_count", 0, 0, 1000),
      ms::MkReal("clip.solution_scale", 1.0, 0.0, 1000000.0, true),
      ms::MkReal("clip.orientation_scale", 1.0, 0.0, 1000000.0, true),
      ms::MkChoice("clip.editor_mode", {"tracking", "reconstruction", "distortion"}, "tracking"),
      ms::MkChoice("hair_curves.select_mode", {"point", "curve"}, "point"),
      ms::MkChoice("hair_curves.curve_type", {"catmull", "poly", "bezier", "nurbs"}, "catmull"),
      ms::MkChoice("pose.rotation_mode", {"quaternion", "xyz", "xzy", "yxz", "yzx", "zxy", "zyx", "axis_angle"}, "quaternion"),
      ms::MkWhole("stroke.curve_resolution", 32, 1, 64),
      ms::MkChoice("stroke.corner_type", {"round", "flat", "sharp"}, "round"),
      ms::MkChoice("stroke.curve_kind", {"poly", "bezier"}, "poly"),
      ms::MkReal("stroke.uniform_thickness", 2.0, 0.0, 1000.0, true),
      ms::MkChoice("stroke.caps", {"both", "start", "end", "none"}, "both"),
      ms::MkChoice("stroke.handle_type", {"auto", "vector", "aligned", "free"}, "auto"),
      ms::MkSwitch("stroke.cyclic", false),
      ms::MkReal("sequencer.strip_speed", 1.0, 0.01, 100.0, false),
      ms::MkChoice("sequencer.render_size", {"scene", "quarter", "half", "three_quarter", "full"}, "scene"),
      ms::MkReal("viewport.roll_degrees", 0.0, -180.0, 180.0, false),
      ms::MkWhole("node.group_default_width", 200, 40, 1000),
      ms::MkReal("paint.weight_value", 1.0, 0.0, 1.0, false),
      ms::MkChoice("text.case_mode", {"upper", "lower"}, "upper"),
      ms::MkWhole("text.character_spacing", 0, -100, 100),
      ms::MkChoice("text.style_kind", {"regular", "bold", "italic", "underline", "small_caps"}, "regular"),
      ms::MkChoice("object.interaction_mode", {"object", "edit", "sculpt", "vertex_paint", "weight_paint", "texture_paint", "pose"}, "object"),
      ms::MkWhole("object.subdivision_level", 1, 0, 6),
      ms::MkSwitch("outliner.holdout", false),
      ms::MkSwitch("outliner.indirect_only", false),
      ms::MkSwitch("viewport.render_region", false),
      ms::MkSwitch("render.use_nodes", false),
      ms::MkChoice("mask.handle_type", {"auto", "vector", "aligned", "free"}, "auto"),
      ms::MkChoice("image.curve_point_kind", {"black", "white"}, "black"),
      ms::MkChoice("sequencer.effect_kind", {"cross", "add", "subtract", "multiply", "wipe"}, "cross"),
  };
}

inline const std::vector<Spec>& Registry() {
  static const std::vector<Spec> r = BuildRegistry();
  return r;
}

inline const Spec* FindSpec(const std::string& key) {
  for (const Spec& s : Registry())
    if (s.key == key) return &s;
  return nullptr;
}

class Model {
 public:
  Model() { Reset(); }

  bool Has(const std::string& key) const { return values_.count(key) != 0; }
  std::string Get(const std::string& key) const {
    auto it = values_.find(key);
    return it == values_.end() ? std::string() : it->second;
  }
  double Number(const std::string& key) const { return std::strtod(Get(key).c_str(), nullptr); }

  // Sets one setting from typed text. Returns false and fills msg when the text is refused (nothing changes).
  bool Set(const std::string& key, const std::string& text, std::string& msg) {
    const Spec* sp = FindSpec(key);
    if (!sp) { msg = key + ": no such setting"; return false; }
    std::string canon;
    if (!ms::Canonical(*sp, text, canon, msg)) return false;
    std::string& cur = values_[key];
    if (canon == cur) return true;  // unchanged: accepted, nothing to undo
    journal_.resize(cursor_);
    journal_.push_back({key, cur, canon});
    cursor_ = journal_.size();
    cur = canon;
    return true;
  }

  bool Undo() {
    if (cursor_ == 0) return false;
    --cursor_;
    values_[journal_[cursor_].key] = journal_[cursor_].before;
    return true;
  }
  bool Redo() {
    if (cursor_ >= journal_.size()) return false;
    values_[journal_[cursor_].key] = journal_[cursor_].after;
    ++cursor_;
    return true;
  }
  size_t UndoDepth() const { return cursor_; }
  size_t RedoDepth() const { return journal_.size() - cursor_; }

  // One "key=value" line per setting, in key order.
  std::string Save() const {
    std::string out;
    for (const auto& kv : values_) out += kv.first + "=" + kv.second + "\n";
    return out;
  }

  // Resets every setting to its default, clears the journal, then applies the lines of text; returns how many lines were not applied.
  int Load(const std::string& text) {
    Reset();
    int bad = 0;
    size_t pos = 0;
    while (pos < text.size()) {
      size_t nl = text.find('\n', pos);
      if (nl == std::string::npos) nl = text.size();
      std::string line = text.substr(pos, nl - pos);
      pos = nl + 1;
      if (!line.empty() && line.back() == '\r') line.pop_back();
      const std::string t = ms::TrimBlanks(line);
      if (t.empty() || t[0] == '#') continue;
      const size_t eq = t.find('=');
      if (eq == std::string::npos) { ++bad; continue; }
      const Spec* sp = FindSpec(ms::TrimBlanks(t.substr(0, eq)));
      std::string canon, msg;
      if (!sp || !ms::Canonical(*sp, t.substr(eq + 1), canon, msg)) { ++bad; continue; }
      values_[sp->key] = canon;
    }
    return bad;
  }

 private:
  struct Change {
    std::string key, before, after;
  };
  void Reset() {
    for (const Spec& s : Registry()) values_[s.key] = s.def;
    journal_.clear();
    cursor_ = 0;
  }
  std::map<std::string, std::string> values_;
  std::vector<Change> journal_;
  size_t cursor_ = 0;
};

}  // namespace dino8::kernel::blenderdatasettings
