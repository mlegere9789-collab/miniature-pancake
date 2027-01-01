#pragma once

// Typed settings of sixty feature rows of a modelling, drawing and building program family (viewport display switches, copy and snap
// switches, overlay opacities, sizes, word lists, colours and a name), each with the one typed parameter its row text allows
// (header only, namespace dino8::kernel::modelfamilysettings). The setting kinds, their text rules (Spec, Canonical) come from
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

namespace dino8::kernel::modelfamilysettings {

namespace ms = dino8::kernel::modelsettings;

using ms::Kind;
using ms::Spec;

// The declared settings (Dino 8's own names, words, ranges and defaults).
inline std::vector<Spec> BuildRegistry() {
  return {
      ms::MkSwitch("object_display.show_name", false),
      ms::MkSwitch("object_display.show_axes", false),
      ms::MkSwitch("object_display.show_wire", false),
      ms::MkSwitch("object_display.show_texture_space", false),
      ms::MkSwitch("object_display.show_in_front", false),
      ms::MkSwitch("copy_preferences.duplicate_metaball", false),
      ms::MkSwitch("copy_preferences.duplicate_surface", false),
      ms::MkSwitch("copy_preferences.duplicate_text", false),
      ms::MkSwitch("copy_preferences.duplicate_camera", true),
      ms::MkReal("overlay_paint.mask_opacity", 0.75, 0, 1, false),
      ms::MkWhole("gizmo_light.size", 75, 10, 200),
      ms::MkReal("sculpt_dyntopo.detail_size", 12, 0, 1000, true),
      ms::MkSwitch("proportional_edit.locked_only", false),
      ms::MkSwitch("transform_merge.auto_vertices", false),
      ms::MkSwitch("auto_key.only_insert_needed", false),
      ms::MkReal("pencil_layer.opacity", 1, 0, 1, false),
      ms::MkSwitch("performance_overlay.show_frame_rate", false),
      ms::MkSwitch("overlay_weight.show_contours", false),
      ms::MkChoice("overlay_weight.zero_weights", {"none", "active", "inverted"}, "none"),
      ms::MkSwitch("overlay_vertex_paint.show_wire", false),
      ms::MkSwitch("overlay_edit_mesh.show_statistics", false),
      ms::MkSwitch("overlay_edit_mesh.show_retopology", false),
      ms::MkSwitch("overlay_camera.show_frustum", true),
      ms::MkSwitch("overlay_light.show_gizmo", true),
      ms::MkSwitch("pencil_selection.opacity_toggle", false),
      ms::MkSwitch("snap_target.edge", false),
      ms::MkSwitch("snap_target.face", false),
      ms::MkSwitch("snap_target.volume", false),
      ms::MkSwitch("snap_target.face_project", false),
      ms::MkSwitch("snap_source.closest", false),
      ms::MkSwitch("snap_source.active", false),
      ms::MkSwitch("snap_rotation.align_to_target", false),
      ms::MkSwitch("snap_project.individual", false),
      ms::MkSwitch("snap_peel.object", false),
      ms::MkSwitch("snap_rotation.use_face", false),
      ms::MkWhole("wheel_navigation.size", 64, 16, 256),
      ms::MkReal("wheel_navigation.opacity", 0.8, 0, 1, false),
      ms::MkReal("repeating_detail.maximum_spacing", 300, 0, 100000, true),
      ms::MkWhole("repeating_detail.fixed_number", 5, 1, 1000),
      ms::MkChoice("repeating_detail.layout_rule", {"fixed_distance", "fixed_number", "maximum_spacing", "fill_available"}, "fixed_distance"),
      ms::MkReal("plan_view.cut_plane_height", 1.2, 0, 1000, false),
      ms::MkReal("split_gap.joint_width", 0, 0, 1000, false),
      ms::MkSwitch("analytical_view.show_model", false),
      ms::MkSwitch("stair_annotation.tread_numbers", false),
      ms::MkSwitch("snap_points.intersection", true),
      ms::MkSwitch("snap_points.gravity", true),
      ms::MkReal("dashed_line.dash_length", 4, 0, 1000, true),
      ms::MkChoice("surface_preview.shape", {"sphere", "cube", "plane"}, "sphere"),
      ms::MkSwitch("regen.automatic", true),
      ms::MkSwitch("mtext_editor.auto_capitals", false),
      ms::MkWhole("raster_import.display_quality", 0, 0, 100),
      ms::MkChoice("polysolid.justify", {"left", "centre", "right"}, "left"),
      ms::MkSwitch("layer_dialog.dim_unused_names", false),
      ms::MkColour("tooltip_appearance.background_colour", "#FFFFE0"),
      ms::MkColour("ucs_icon.colour", "#00FF00"),
      ms::MkSwitch("modifier_copy.toggle", false),
      ms::MkSwitch("modifier_scale.uniform", false),
      ms::MkSwitch("modifier_orbit.constrain", false),
      ms::MkSwitch("modifier_tape.guide_creation", false),
      ms::MkText("layout_layer.default_name", "Default", 64, false),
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

}  // namespace dino8::kernel::modelfamilysettings
