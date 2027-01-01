#pragma once

// Typed modifier, constraint and related stack parameters (header only, namespace dino8::kernel::modifierconstraintparamsonehundredthirteen).
// The declaration of one setting (key, kind, default, accepted values) and the reading of typed text come from the typed settings table of
// model_settings_table.h, which this header includes: Spec, the Mk builders and Canonical decide what a text means. This header adds its own
// list of settings (drawing-stroke modifier options, strip modifier options, curve modifier options, line style modifier options, stack limits and the
// base influence of a constraint), a Store that holds one value per setting
// (Set takes typed text and refuses every text the table refuses with a message naming the setting; each changed value is journaled so Undo and
// Redo walk it; Save writes one "key=value" line per setting in key order; Load reads such text back and counts the lines it cannot apply),
// and three closed-form effects of settings: the blend by an influence, the frame held by a stepped curve modifier and the coefficient count of a polynomial.

#include <cmath>
#include <cstddef>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/model_settings_table.h"

namespace dino8::kernel::modifierconstraintparamsonehundredthirteen {

namespace ms = dino8::kernel::modelsettings;
using ms::MkChoice;
using ms::MkColour;
using ms::MkReal;
using ms::MkSwitch;
using ms::MkWhole;

inline std::vector<ms::Spec> BuildRegistry() {
  return {
      MkChoice("gpmod.armature.deform_source", {"vertex_groups", "envelopes", "both"}, "vertex_groups"),
      MkChoice("gpmod.build.mode", {"sequential", "concurrent", "additive"}, "sequential"),
      MkReal("gpmod.lineart.crease_angle", 90, 0, 180, false),
      MkWhole("gpmod.multiple.duplicates", 1, 1, 100),
      MkWhole("gpmod.outline.thickness", 1, 1, 1000),
      MkChoice("gpmod.shrinkwrap.mode", {"nearest_surface", "project", "nearest_vertex", "target_project"}, "nearest_surface"),
      MkChoice("gpmod.texture.mapping", {"stroke", "fill", "stroke_and_fill"}, "stroke"),
      MkChoice("gpmod.time_offset.mode", {"fixed", "relative", "ping_pong"}, "fixed"),
      MkSwitch("gpmod.lineart_legacy.use_contour", true),
      MkReal("texture.influence", 1, 0, 1, false),
      MkReal("skin.vertex.radius", 0.25, 0, 1000, true),
      MkWhole("object.modifier_stack.max_length", 32, 1, 64),
      MkWhole("object.constraint_stack.max_length", 32, 1, 64),
      MkReal("constraint.influence", 1, 0, 1, false),
      MkSwitch("modifier.show_viewport", true),
      MkChoice("seqmod.mask_input_type", {"strip", "mask"}, "strip"),
      MkReal("seqmod.bright_contrast.contrast", 0, -100, 100, false),
      MkChoice("seqmod.color_balance.method", {"lift_gamma_gain", "offset_power_slope"}, "lift_gamma_gain"),
      MkChoice("seqmod.curves.mode", {"combined", "rgb_channels"}, "combined"),
      MkReal("seqmod.hue_correct.saturation_scale", 1, 0, 4, false),
      MkChoice("seqmod.tonemap.type", {"simple", "adaptive"}, "simple"),
      MkColour("seqmod.white_balance.target", "#FFFFFF"),
      MkReal("fmodifier.influence", 1, 0, 1, false),
      MkChoice("fmodifier.cycles.mode_after", {"none", "repeat", "repeat_offset", "mirror"}, "repeat"),
      MkReal("fmodifier.envelope.reference", 0, -1000, 1000, false),
      MkChoice("fmodifier.function.type", {"sine", "cosine", "tangent", "square_root", "natural_log", "normalized_sine"}, "sine"),
      MkWhole("fmodifier.generator.order", 1, 1, 20),
      MkSwitch("fmodifier.limits.use_max_y", false),
      MkChoice("fmodifier.noise.blend_type", {"replace", "add", "subtract", "multiply"}, "replace"),
      MkReal("fmodifier.stepped.frame_step", 2, 0, 1000, true),
      MkChoice("linestyle.color_modifier.blend", {"mix", "add", "multiply", "subtract"}, "mix"),
      MkReal("linestyle.thickness_modifier.value_max", 10, 0, 1000, false),
      MkSwitch("linestyle.alpha_modifier.invert", false),
      MkReal("linestyle.geometry_modifier.amplitude", 5, 0, 1000, false),
      MkWhole("fcurve.modifier_stack.max_length", 16, 1, 64),
      MkSwitch("overlay.uv_edit.show_modified_edges", false),
      MkChoice("node_editor.geometry_nodes_modifier.context", {"active_modifier", "pinned"}, "active_modifier"),
      MkWhole("sequencer.strip_modifier_stack.max_length", 8, 1, 32),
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

// Effect of constraint.influence: a constraint that would put a value at target_value, laid over a base value with the given influence, gives
// base + (target - base) * influence, so influence 0 keeps the base and influence 1 takes the target value.
inline double BlendByInfluence(double base_value, double target_value, double influence) {
  return base_value + (target_value - base_value) * influence;
}

// Effect of fmodifier.stepped.frame_step: a stepped curve modifier holds the value of the curve at the last multiple of the step that is not after
// the frame, so the frame used for the evaluation is floor(frame / step) * step (a step that is not above 0 holds nothing and leaves the frame as it is).
inline double SteppedFrame(double frame, double step) {
  if (!(step > 0)) return frame;
  return std::floor(frame / step) * step;
}

// Effect of fmodifier.generator.order: a polynomial of the stored order has order + 1 coefficients (none for an order below 1).
inline int CoefficientCount(int order) {
  if (order < 1) return 0;
  return order + 1;
}

}  // namespace dino8::kernel::modifierconstraintparamsonehundredthirteen
