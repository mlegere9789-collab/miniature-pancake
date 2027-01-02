#pragma once

// Typed settings of the measurable limit, default and mode rows of one program's grease pencil, sequencer, viewport and transform features (counts, sizes,
// factors, modes chosen from word lists and switches)
// (header only, namespace dino8::kernel::blendertypedsettingsonehundredfiftynine). The setting kinds, their text rules (Spec, Canonical) come from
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

namespace dino8::kernel::blendertypedsettingsonehundredfiftynine {

namespace ms = dino8::kernel::modelsettings;

using ms::Kind;
using ms::Spec;

// The declared settings (Dino 8's own names, words, ranges and defaults).
inline std::vector<Spec> BuildRegistry() {
  return {
      ms::MkSwitch("gp.layer.use_lights", false),
      ms::MkWhole("gp.onion.frames_before", 1, 0, 120),
      ms::MkSwitch("gp.multiframe.enabled", false),
      ms::MkChoice("gp.interpolation.easing", {"linear", "sine", "quad", "cubic", "quart", "quint", "expo", "circ", "back", "bounce", "elastic"}, "linear"),
      ms::MkChoice("gp.drawing_plane", {"view", "front", "side", "top", "cursor"}, "view"),
      ms::MkWhole("gp.stabilizer.radius_px", 35, 0, 200),
      ms::MkWhole("gp.autofill.gap_px", 0, 0, 50),
      ms::MkSwitch("gp.autolock.enabled", false),
      ms::MkWhole("gp.smooth.iterations", 1, 0, 100),
      ms::MkReal("gp.simplify.error", 0.01, 0.0, 10.0, true),
      ms::MkChoice("gp.eraser.mode", {"point", "hard", "soft", "stroke"}, "soft"),
      ms::MkChoice("gp.stroke_placement", {"origin", "cursor", "surface", "stroke"}, "origin"),
      ms::MkWhole("gp.canvas.grid_lines", 10, 1, 100),
      ms::MkSwitch("gp.layer.isolated", false),
      ms::MkSwitch("gp.layer.locked", false),
      ms::MkSwitch("gp.layer.hidden", false),
      ms::MkWhole("sequencer.channel_count", 32, 1, 128),
      ms::MkReal("sequencer.fade.seconds", 1.0, 0.0, 60.0, false),
      ms::MkReal("sequencer.strip.scale", 1.0, 0.0, 100.0, true),
      ms::MkWhole("sequencer.strip.crop_px", 0, 0, 16384),
      ms::MkChoice("sequencer.strip.blend_type", {"replace", "cross", "add", "subtract", "multiply", "screen", "overlay", "alpha_over"}, "replace"),
      ms::MkChoice("sequencer.strip.color_tag", {"none", "color_01", "color_02", "color_03", "color_04", "color_05", "color_06", "color_07", "color_08", "color_09"}, "none"),
      ms::MkReal("sequencer.strip.speed", 1.0, 0.01, 100.0, false),
      ms::MkSwitch("sequencer.strip.show_waveform", false),
      ms::MkWhole("sequencer.multicam.source_channel", 1, 1, 128),
      ms::MkChoice("sequencer.scope.kind", {"none", "histogram", "waveform", "vectorscope", "parade"}, "none"),
      ms::MkSwitch("sequencer.preview.show_frame_overlay", false),
      ms::MkSwitch("sequencer.preview.show_safe_areas", false),
      ms::MkSwitch("sequencer.channel.muted", false),
      ms::MkSwitch("sequencer.channel.locked", false),
      ms::MkSwitch("sequencer.snapping.enabled", true),
      ms::MkChoice("sequencer.cache.location", {"memory", "disk"}, "memory"),
      ms::MkChoice("sequencer.proxy.size", {"quarter", "half", "three_quarter", "full"}, "quarter"),
      ms::MkSwitch("sequencer.timeline.show_overlays", true),
      ms::MkChoice("clip.distortion_model", {"polynomial", "division", "nuke", "brown"}, "polynomial"),
      ms::MkReal("view.camera.passepartout_alpha", 0.5, 0.0, 1.0, false),
      ms::MkSwitch("view.material_preview.scene_lights", false),
      ms::MkSwitch("view.material_preview.show_hdri_spheres", false),
      ms::MkReal("view.xray_alpha", 0.5, 0.0, 1.0, false),
      ms::MkWhole("view.smooth_view_ms", 200, 0, 1000),
      ms::MkSwitch("view.shading.cavity", false),
      ms::MkSwitch("mesh.mirror_topology", false),
      ms::MkSwitch("transform.sticky_selection", false),
      ms::MkChoice("transform.pivot", {"median_point", "bounding_box_center", "cursor", "individual_origins", "active_element"}, "median_point"),
      ms::MkSwitch("transform.pivot_only_locations", false),
      ms::MkChoice("transform.orientation", {"global", "local", "normal", "gimbal", "view", "cursor", "custom"}, "global"),
      ms::MkChoice("proportional.falloff", {"smooth", "sphere", "root", "inverse_square", "sharp", "linear", "constant", "random"}, "smooth"),
      ms::MkSwitch("node_editor.snap_to_grid", true),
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

}  // namespace dino8::kernel::blendertypedsettingsonehundredfiftynine
