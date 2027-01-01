#pragma once

// Typed settings of sixty feature rows of a modelling, drawing and building program family (viewport display switches, copy and snap
// switches, overlay opacities, sizes, word lists, colours and a name), each with the one typed parameter its row text allows
// (header only, namespace dino8::kernel::modelfamilysettingscensusonehundredthirtyseven). The setting kinds, their text rules (Spec, Canonical) come from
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

namespace dino8::kernel::modelfamilysettingscensusonehundredthirtyseven {

namespace ms = dino8::kernel::modelsettings;

using ms::Kind;
using ms::Spec;

// The declared settings (Dino 8's own names, words, ranges and defaults).
inline std::vector<Spec> BuildRegistry() {
  return {
      ms::MkSwitch("view_layer.pass_depth", false),
      ms::MkSwitch("view_layer.pass_vector", false),
      ms::MkSwitch("view_layer.pass_uv", false),
      ms::MkSwitch("view_layer.pass_object_index", false),
      ms::MkSwitch("view_layer.pass_material_index", false),
      ms::MkSwitch("view_layer.pass_diffuse_direct", false),
      ms::MkSwitch("view_layer.pass_diffuse_colour", false),
      ms::MkSwitch("view_layer.pass_environment", false),
      ms::MkSwitch("view_layer.pass_ambient_occlusion", false),
      ms::MkSwitch("view_layer.use_line_drawing", false),
      ms::MkChoice("object.rotation_mode", {"euler", "quaternion", "axis_angle"}, "euler"),
      ms::MkSwitch("object_visibility.selectable", true),
      ms::MkSwitch("object_visibility.indirect_only", false),
      ms::MkSwitch("object_visibility.ray_camera", true),
      ms::MkSwitch("object_visibility.ray_diffuse", true),
      ms::MkSwitch("object_visibility.ray_glossy", true),
      ms::MkSwitch("object_visibility.ray_transmission", true),
      ms::MkSwitch("interaction.lock_object_modes", true),
      ms::MkSwitch("interaction.face_selection_masking", false),
      ms::MkSwitch("viewport_shading.show_outline", true),
      ms::MkSwitch("viewport_shading.show_specular", true),
      ms::MkSwitch("viewport_shading.use_scene_world", false),
      ms::MkReal("viewport_shading.hdri_rotation", 0, -360, 360, false),
      ms::MkSwitch("viewport_shading.backface_culling", false),
      ms::MkSwitch("viewport.use_clip_region", false),
      ms::MkSwitch("viewport.lock_camera_to_view", false),
      ms::MkSwitch("viewport.lock_to_cursor", false),
      ms::MkSwitch("overlay_mesh_analysis.show_overhang", false),
      ms::MkSwitch("overlay_mesh_analysis.show_intersect", false),
      ms::MkSwitch("overlay_sculpt.show_face_sets", true),
      ms::MkSwitch("overlay_image.show_reference", true),
      ms::MkSwitch("overlay_pencil.fade_layers", false),
      ms::MkSwitch("overlay_pencil.show_edit_lines", true),
      ms::MkSwitch("gizmo_camera.show_focus", false),
      ms::MkSwitch("gizmo_cursor.show", true),
      ms::MkSwitch("transform_affect.only_origins", false),
      ms::MkSwitch("transform_affect.only_parents", false),
      ms::MkWhole("image.udim_tile_count", 1, 1, 200),
      ms::MkText("image.colour_space_name", "srgb", 32, true),
      ms::MkReal("sculpt_stroke.smooth_factor", 0.9, 0, 1, false),
      ms::MkReal("sculpt_stroke.jitter", 0, 0, 1, false),
      ms::MkSwitch("sculpt_brush.accumulate", false),
      ms::MkSwitch("sculpt_brush.original_plane", false),
      ms::MkChoice("sculpt_brush.texture_mapping", {"view", "area", "tiled", "3d", "random"}, "view"),
      ms::MkReal("sculpt_brush.hardness", 0.5, 0, 1, true),
      ms::MkSwitch("sculpt_brush.size_unprojected", false),
      ms::MkSwitch("sculpt_brush.unified_strength", false),
      ms::MkChoice("sculpt_dyntopo.detail_mode", {"relative", "constant", "brush", "manual"}, "relative"),
      ms::MkSwitch("sculpt_dyntopo.smooth_shading", false),
      ms::MkChoice("sculpt_boundary.falloff", {"constant", "radial", "loop", "loop_and_radial"}, "constant"),
      ms::MkChoice("sculpt_elastic.deformation_type", {"grab", "scale", "twist"}, "grab"),
      ms::MkSwitch("sculpt_smooth.preserve_face_sets", false),
      ms::MkWhole("texture_paint.seam_bleed", 2, 0, 64),
      ms::MkChoice("image.extension_mode", {"repeat", "extend", "clip", "mirror"}, "repeat"),
      ms::MkSwitch("shader_editor.use_nodes", false),
      ms::MkChoice("sequencer.display_mode", {"sequencer", "preview", "both"}, "sequencer"),
      ms::MkChoice("file_browser.display_mode", {"list", "thumbnail", "vertical_list"}, "list"),
      ms::MkSwitch("spreadsheet.selected_only", false),
      ms::MkColour("movie_clip.track_colour", "#FF0000"),
      ms::MkText("studio_light.name", "default", 64, false),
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

}  // namespace dino8::kernel::modelfamilysettingscensusonehundredthirtyseven
