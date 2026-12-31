#pragma once

// Typed animation, rigging, constraint, physics and particle settings (header only, namespace dino8::kernel::animphysicsninetyfive).
// The declaration of one setting (key, kind, default, accepted values) and the reading of typed text come from the typed settings table of
// model_settings_table.h, which this header includes: Spec, the Mk builders and Canonical decide what a text means. This header adds its own
// list of settings (drivers, keyframes, playback, strips of the non-linear animation stack, baking, armature display and posing, cloth and pose sculpting, overlays), a Store that holds one value per setting
// (Set takes typed text and refuses every text the table refuses with a message naming the setting; each changed value is journaled so Undo and
// Redo walk it; Save writes one "key=value" line per setting in key order; Load reads such text back and counts the lines it cannot apply),
// and three closed-form effects of settings: the blend of a strip by its influence, the length of a repeated strip and the number of keys of a stepped bake.

#include <cmath>
#include <cstddef>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/model_settings_table.h"

namespace dino8::kernel::animphysicsninetyfive {

namespace ms = dino8::kernel::modelsettings;
using ms::MkChoice;
using ms::MkReal;
using ms::MkSwitch;
using ms::MkWhole;

inline std::vector<ms::Spec> BuildRegistry() {
  return {
      MkChoice("anim.driver.type", {"average", "sum", "scripted", "minimum", "maximum"}, "average"),
      MkChoice("anim.driver.target_kind", {"property", "transform_channel", "rotation_difference", "distance", "context_property", "shape_key"}, "property"),
      MkChoice("anim.key.handle_type", {"free", "aligned", "vector", "automatic", "clamped"}, "automatic"),
      MkChoice("anim.key.type", {"keyframe", "breakdown", "moving_hold", "extreme", "jitter", "generated"}, "keyframe"),
      MkSwitch("anim.autokey.only_available", false),
      MkSwitch("anim.onion_skin.enabled", false),
      MkSwitch("anim.motion_paths.visible", false),
      MkChoice("anim.playback.sync", {"play_every_frame", "frame_dropping", "sync_to_audio"}, "frame_dropping"),
      MkSwitch("anim.preview_range.enabled", false),
      MkSwitch("anim.pose_markers.visible", true),
      MkChoice("anim.nla.blend_mode", {"replace", "combine", "add", "subtract"}, "replace"),
      MkChoice("anim.nla.extrapolation", {"hold", "hold_forward", "nothing"}, "hold"),
      MkReal("anim.nla.influence", 1, 0, 1, false),
      MkReal("anim.nla.repeat", 1, 0.1, 1000, false),
      MkSwitch("anim.nla.sync_length", false),
      MkSwitch("anim.nla.solo", false),
      MkSwitch("anim.nla.tweak_mode", false),
      MkWhole("anim.bake.step", 1, 1, 100),
      MkChoice("armature.display_type", {"octahedral", "stick", "bbone", "envelope", "wire"}, "octahedral"),
      MkSwitch("armature.bone.local_location", false),
      MkSwitch("armature.pose.mirror", false),
      MkSwitch("armature.pose.auto_ik", false),
      MkReal("armature.bone.roll_degrees", 0, -360, 360, false),
      MkChoice("armature.parent.weights", {"automatic", "envelope", "empty"}, "automatic"),
      MkChoice("object.parent.bone_follow", {"absolute", "relative"}, "absolute"),
      MkChoice("sculpt.cloth.area", {"local", "global", "dynamic"}, "local"),
      MkReal("sculpt.cloth.mass", 1, 0, 1000, true),
      MkReal("sculpt.cloth.damping", 0.01, 0, 1, false),
      MkReal("sculpt.cloth.softbody_influence", 0, 0, 1, false),
      MkChoice("sculpt.pose.origin", {"topology", "face_sets", "active_vertex"}, "topology"),
      MkWhole("sculpt.pose.smooth_iterations", 4, 0, 100),
      MkWhole("sculpt.pose.segments", 2, 1, 64),
      MkChoice("sculpt.pose.ik_mode", {"ik", "rotate"}, "ik"),
      MkSwitch("overlay.gizmo.force_field", true),
      MkSwitch("overlay.relationship_lines", true),
      MkSwitch("overlay.bones", true),
      MkSwitch("overlay.sculpt_curve_cages", false),
      MkSwitch("transform.auto_constraint", false),
      MkSwitch("prefs.edit.duplicate_particle", false),
      MkWhole("grease.time_offset", 0, -1000, 1000),
  };
}

inline const std::vector<ms::Spec>& Registry() {
  static const std::vector<ms::Spec> r = BuildRegistry();
  return r;
}

inline const ms::Spec* FindSpec(const std::string& key) {
  for (const ms::Spec& s : Registry())
    if (s.key == key) return &s;
  return nullptr;
}

class Store {
 public:
  Store() { Reset(); }

  bool Has(const std::string& key) const { return values_.count(key) != 0; }
  std::string Get(const std::string& key) const {
    auto it = values_.find(key);
    return it == values_.end() ? std::string() : it->second;
  }
  double Number(const std::string& key) const { return std::strtod(Get(key).c_str(), nullptr); }

  // Sets one setting from typed text. Returns false and fills msg when the text is refused (nothing changes).
  bool Set(const std::string& key, const std::string& text, std::string& msg) {
    const ms::Spec* sp = FindSpec(key);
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
      const ms::Spec* sp = FindSpec(ms::TrimBlanks(t.substr(0, eq)));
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
    for (const ms::Spec& s : Registry()) values_[s.key] = s.def;
    journal_.clear();
    cursor_ = 0;
  }
  std::map<std::string, std::string> values_;
  std::vector<Change> journal_;
  size_t cursor_ = 0;
};

// Effect of anim.nla.influence: a strip of value strip_value laid over a base value with the given influence gives base + (strip - base) * influence,
// so influence 0 keeps the base and influence 1 takes the strip value.
inline double BlendByInfluence(double base_value, double strip_value, double influence) {
  return base_value + (strip_value - base_value) * influence;
}

// Effect of anim.nla.repeat: a strip whose action is action_length frames long, played repeat times, is repeat * action_length frames long.
inline double RepeatedLength(double action_length, double repeat) {
  return action_length * repeat;
}

// Effect of anim.bake.step: baking the frames first..last (inclusive) every step frames puts a key on first, first + step, ... as long as the frame
// does not pass last; the number of keys is (last - first) / step rounded down, plus one, and none for an empty range (last before first).
inline int BakedKeyCount(int first, int last, int step) {
  if (last < first || step < 1) return 0;
  return (last - first) / step + 1;
}

}  // namespace dino8::kernel::animphysicsninetyfive
