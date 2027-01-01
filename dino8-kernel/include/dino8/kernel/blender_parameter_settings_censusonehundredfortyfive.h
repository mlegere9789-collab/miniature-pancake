#pragma once

// Typed settings of the measurable limit, default and mode rows of the Blender census groups of view layer passes, scene, object, material, texture, preferences and operator parameters (on-off switches,
// counts, factors, word lists and colours)
// (header only, namespace dino8::kernel::blenderparametersettingscensusfortyfive). The setting kinds, their text rules (Spec, Canonical) come from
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

namespace dino8::kernel::blenderparametersettingscensusfortyfive {

namespace ms = dino8::kernel::modelsettings;

using ms::Kind;
using ms::Spec;

// The declared settings (Dino 8's own names, words, ranges and defaults).
inline std::vector<Spec> BuildRegistry() {
  return {
      ms::MkSwitch("viewlayer.pass_position", false),
      ms::MkSwitch("viewlayer.pass_normal", false),
      ms::MkSwitch("viewlayer.pass_diffuse_indirect", false),
      ms::MkSwitch("viewlayer.pass_glossy_direct", false),
      ms::MkSwitch("viewlayer.pass_glossy_indirect", false),
      ms::MkSwitch("viewlayer.pass_glossy_colour", false),
      ms::MkSwitch("viewlayer.pass_transmission_direct", false),
      ms::MkSwitch("viewlayer.pass_transmission_indirect", false),
      ms::MkSwitch("viewlayer.pass_transmission_colour", false),
      ms::MkSwitch("viewlayer.pass_volume_direct", false),
      ms::MkSwitch("viewlayer.pass_volume_indirect", false),
      ms::MkSwitch("viewlayer.pass_emission", false),
      ms::MkSwitch("viewlayer.pass_cryptomatte_object", false),
      ms::MkSwitch("viewlayer.pass_cryptomatte_asset", false),
      ms::MkWhole("viewlayer.light_group_count", 0, 0, 32),
      ms::MkWhole("viewlayer.value_aov_count", 0, 0, 64),
      ms::MkWhole("viewlayer.colour_aov_count", 0, 0, 64),
      ms::MkWhole("scene.simulation_end_frame", 250, 1, 1048574),
      ms::MkChoice("object.rotation_mode", {"xyz", "xzy", "yxz", "yzx", "zxy", "zyx", "quaternion", "axis_angle"}, "xyz"),
      ms::MkReal("object.uniform_scale", 1.0, 0.0, 1000000.0, true),
      ms::MkSwitch("object.instance_on_vertices", false),
      ms::MkSwitch("object.instance_on_faces", false),
      ms::MkSwitch("object.instance_collection", false),
      ms::MkChoice("material.surface_shader", {"principled", "diffuse", "emission", "glass", "metallic"}, "principled"),
      ms::MkChoice("material.volume_shader", {"none", "absorption", "scatter", "principled"}, "none"),
      ms::MkSwitch("texture.image_interpolate", true),
      ms::MkWhole("texture.clouds_noise_depth", 2, 0, 6),
      ms::MkChoice("texture.blend_progression", {"linear", "quadratic", "easing", "diagonal", "spherical", "radial"}, "linear"),
      ms::MkReal("texture.distorted_noise_distortion", 1.0, 0.0, 10.0, false),
      ms::MkWhole("texture.magic_depth", 2, 0, 10),
      ms::MkWhole("texture.marble_noise_depth", 2, 0, 6),
      ms::MkReal("texture.musgrave_octaves", 2.0, 0.0, 8.0, false),
      ms::MkWhole("texture.noise_depth", 2, 0, 6),
      ms::MkChoice("texture.stucci_kind", {"plastic", "wall_in", "wall_out"}, "plastic"),
      ms::MkChoice("texture.voronoi_metric", {"euclidean", "manhattan", "chebychev", "minkowski"}, "euclidean"),
      ms::MkChoice("texture.wood_pattern", {"bands", "rings", "band_noise", "ring_noise"}, "bands"),
      ms::MkChoice("texture.mapping_extension", {"repeat", "extend", "clip", "clip_cube", "checker"}, "repeat"),
      ms::MkReal("texture.colour_brightness", 1.0, 0.0, 10.0, false),
      ms::MkColour("theme.properties_editor_colour", "#3D3D3D"),
      ms::MkColour("theme.text_editor_colour", "#1E1E1E"),
      ms::MkColour("theme.timeline_colour", "#303030"),
      ms::MkColour("theme.outliner_colour", "#252525"),
      ms::MkColour("theme.widget_colour", "#545454"),
      ms::MkSwitch("prefs.duplicate_data_mesh", true),
      ms::MkSwitch("prefs.duplicate_data_volume", false),
      ms::MkSwitch("prefs.duplicate_data_speaker", false),
      ms::MkSwitch("prefs.duplicate_data_grease_pencil", false),
      ms::MkText("prefs.render_cache_folder", "", 256, true),
      ms::MkText("prefs.script_folder", "", 256, true),
      ms::MkText("prefs.asset_library_name", "User Library", 64, false),
      ms::MkSwitch("prefs.addons_enabled_only", false),
      ms::MkChoice("brush.falloff_preset", {"smooth", "round", "root", "sharp", "line", "max"}, "smooth"),
      ms::MkReal("screen.area_split_factor", 0.5, 0.0, 1.0, true),
      ms::MkReal("view2d.zoom_in_factor", 1.25, 1.0, 10.0, true),
      ms::MkReal("view2d.zoom_out_factor", 0.8, 0.0, 1.0, true),
      ms::MkReal("gpencil.select_random_ratio", 0.5, 0.0, 1.0, false),
      ms::MkReal("gpencil.stroke_sample_length", 0.1, 0.0, 100.0, true),
      ms::MkReal("gpencil.stroke_simplify_factor", 0.0, 0.0, 100.0, false),
      ms::MkChoice("gpencil.select_mode", {"point", "stroke", "segment"}, "point"),
      ms::MkChoice("gpencil.stroke_cap", {"round", "flat"}, "round"),
      ms::MkChoice("gpencil.editcurve_handle_type", {"free", "vector", "align", "auto"}, "auto"),
      ms::MkSwitch("console.history_cycle_reverse", false),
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

}  // namespace dino8::kernel::blenderparametersettingscensusfortyfive
