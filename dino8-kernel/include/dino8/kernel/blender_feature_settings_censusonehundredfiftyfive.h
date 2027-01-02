#pragma once

// Typed settings of the census rows of one program's features, operators, nodes and tools that name one parameter (counts, sizes, fractions, factors,
// modes chosen from word lists)
// (header only, namespace dino8::kernel::blenderfeaturesettings). The setting kinds, their text rules (Spec, Canonical) come from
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

namespace dino8::kernel::blenderfeaturesettings {

namespace ms = dino8::kernel::modelsettings;

using ms::Kind;
using ms::Spec;

// The declared settings (Dino 8's own names, words, ranges and defaults).
inline std::vector<Spec> BuildRegistry() {
  return {
      ms::MkChoice("sculpt.falloff_shape", {"sphere", "projected"}, "sphere"),
      ms::MkChoice("dyntopo.refine_method", {"subdivide", "collapse", "both"}, "both"),
      ms::MkChoice("sculpt.boundary_deform", {"bend", "expand", "inflate", "grab", "twist"}, "bend"),
      ms::MkChoice("sculpt.smooth_kind", {"laplacian", "surface"}, "surface"),
      ms::MkChoice("image.alpha_mode", {"straight", "premultiplied", "channelpacked"}, "straight"),
      ms::MkChoice("uv.stretch_display", {"angle", "area"}, "angle"),
      ms::MkChoice("clip.distortion_model", {"polynomial", "division", "nuke", "brown"}, "polynomial"),
      ms::MkChoice("browser.sort_mode", {"name", "size", "date"}, "name"),
      ms::MkChoice("sequencer.effect_kind", {"add", "subtract", "multiply", "glow", "speed", "transform"}, "add"),
      ms::MkChoice("sculpt.stroke_method", {"spaced", "dotted", "continuous"}, "spaced"),
      ms::MkChoice("sculpt.pivot_position", {"origin", "cursor", "surface"}, "origin"),
      ms::MkChoice("uv.sticky_mode", {"none", "location", "vertex"}, "location"),
      ms::MkChoice("uv.pivot_kind", {"median", "bounds", "cursor"}, "median"),
      ms::MkChoice("uv.snap_kind", {"off", "pixel", "vertex"}, "off"),
      ms::MkChoice("gpencil.drawing_plane", {"view", "front", "side", "top", "cursor"}, "view"),
      ms::MkChoice("sculpt.paint_blend", {"mix", "add", "multiply", "lighten", "darken"}, "mix"),
      ms::MkChoice("material.link_target", {"data", "object"}, "data"),
      ms::MkChoice("spreadsheet.eval_state", {"original", "evaluated", "viewer"}, "evaluated"),
      ms::MkChoice("sequencer.cache_place", {"memory", "disk"}, "memory"),
      ms::MkChoice("curves.falloff_preset", {"constant", "linear", "smooth", "sharp"}, "smooth"),
      ms::MkChoice("console.language", {"python", "plain"}, "python"),
      ms::MkChoice("workspace.default", {"general", "modeling", "sculpting", "animation"}, "general"),
      ms::MkChoice("align.axis", {"x", "y", "z"}, "x"),
      ms::MkChoice("transform.orientation", {"global", "local", "view", "cursor"}, "global"),
      ms::MkChoice("stereo.display_mode", {"anaglyph", "interlace", "sidebyside", "topbottom"}, "anaglyph"),
      ms::MkChoice("sequencer.mix_kind", {"mix", "add", "subtract", "multiply"}, "mix"),
      ms::MkChoice("gpencil.guide_kind", {"parallel", "radial", "grid", "isometric"}, "grid"),
      ms::MkWhole("sculpt.multiplane_planes", 2, 1, 16),
      ms::MkWhole("multires.sculpt_level", 0, 0, 8),
      ms::MkWhole("sculpt.radial_count", 1, 1, 64),
      ms::MkWhole("history.repeat_index", 1, 1, 256),
      ms::MkWhole("render.frame_step", 1, 1, 100),
      ms::MkWhole("sequencer.speed_percent", 100, 1, 1000),
      ms::MkWhole("sequencer.fade_frames", 12, 0, 250),
      ms::MkWhole("gpencil.stabilizer_radius_px", 35, 0, 200),
      ms::MkWhole("gpencil.smooth_iterations", 1, 0, 100),
      ms::MkWhole("gpencil.grid_divisions", 10, 1, 100),
      ms::MkWhole("node.snap_grid_px", 20, 1, 256),
      ms::MkWhole("proportional.random_seed", 0, 0, 9999999),
      ms::MkWhole("sequencer.snap_distance_px", 10, 0, 100),
      ms::MkWhole("gpencil.pressure_min_percent", 0, 0, 100),
      ms::MkWhole("paint.blur_radius_px", 5, 1, 500),
      ms::MkWhole("paint.soften_radius_px", 8, 1, 500),
      ms::MkWhole("whitenoise.dimensions", 3, 1, 4),
      ms::MkWhole("clouds.depth", 2, 0, 10),
      ms::MkWhole("fractal.octaves", 2, 1, 16),
      ms::MkWhole("node.frame_margin_px", 30, 0, 200),
      ms::MkWhole("gpencil.layer_thickness_px", 0, -200, 200),
      ms::MkReal("pointdensity.density", 1.0, 0.0, 10000.0, false),
      ms::MkReal("curve.time_fraction", 0.0, 0.0, 1.0, false),
      ms::MkReal("gpencil.point_strength", 1.0, 0.0, 1.0, false),
      ms::MkReal("hair.brush_density", 1.0, 0.0, 1000.0, true),
      ms::MkReal("sculpt.normal_weight", 0.0, 0.0, 1.0, false),
      ms::MkReal("gpencil.layer_offset", 0.0, -1000.0, 1000.0, false),
      ms::MkReal("paint.dither_strength", 0.0, 0.0, 1.0, false),
      ms::MkReal("overlay.canvas_opacity", 0.5, 0.0, 1.0, false),
      ms::MkReal("camera.passepartout_alpha", 0.5, 0.0, 1.0, false),
      ms::MkReal("sculpt.layer_height", 1.0, 0.0, 100.0, true),
      ms::MkReal("gpencil.ink_noise", 0.0, 0.0, 1.0, false),
      ms::MkReal("noise.scale", 5.0, 0.0, 1000.0, true),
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

}  // namespace dino8::kernel::blenderfeaturesettings
