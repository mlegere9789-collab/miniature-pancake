#pragma once

// Typed settings of the scene, shadow, fog, tag, material, component, export, import, layout and preference groups (header only,
// namespace dino8::kernel::modelsettingsmore). The kinds, the spelling rules and the checking of typed text are those of
// model_settings_table.h (Spec, the Mk builders and Canonical are reused, not copied); this header adds its own declared settings and a
// Model over them. Set takes the text a person types, stores the canonical spelling and refuses anything else with a message naming the
// setting, leaving the stored value as it was. Each change that alters a value is journaled so Undo and Redo walk it back and forth;
// Save writes one "key=value" line per setting in key order and Load reads such text back, counting the lines it could not apply.

#include <cstddef>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/model_settings_table.h"

namespace dino8::kernel::modelsettingsmore {

namespace ms = dino8::kernel::modelsettings;

inline std::vector<ms::Spec> BuildRegistry() {
  return {
      ms::MkSwitch("prefs.show_start_window", true),
      ms::MkSwitch("toolbar.large_icons", false),
      ms::MkWhole("model.fade_similar_percent", 70, 0, 100),
      ms::MkWhole("model.fade_rest_percent", 30, 0, 100),
      ms::MkText("model.credit_author", "", 128, true),
      ms::MkSwitch("model.manual_location", false),
      ms::MkText("prefs.image_editor_path", "", 260, true),
      ms::MkChoice("prefs.draw_click_mode", {"auto", "click_drag", "click_move_click"}, "auto"),
      ms::MkText("prefs.models_folder", "", 260, true),
      ms::MkText("prefs.default_template", "Simple", 128, false),
      ms::MkSwitch("material.use_texture_image", false),
      ms::MkText("material.texture_file", "", 260, true),
      ms::MkSwitch("material.colorize", false),
      ms::MkWhole("material.opacity_percent", 100, 0, 100),
      ms::MkSwitch("material.lock_aspect", true),
      ms::MkChoice("component.glue_to", {"none", "any", "horizontal", "vertical", "sloped"}, "none"),
      ms::MkSwitch("component.shadows_face_sun", false),
      ms::MkSwitch("component.replace_selection", false),
      ms::MkSwitch("style.watermark_stretch_to_fit", false),
      ms::MkChoice("style.watermark_position", {"center", "top_left", "top_right", "bottom_left", "bottom_right"}, "center"),
      ms::MkText("scene.name", "Scene", 64, false),
      ms::MkText("scene.description", "", 1024, true),
      ms::MkSwitch("scene.include_in_animation", true),
      ms::MkSwitch("scene.keep_axes_location", true),
      ms::MkSwitch("shadow.display", false),
      ms::MkReal("shadow.utc_offset_hours", 0.0, -12.0, 14.0, false),
      ms::MkSwitch("fog.display", false),
      ms::MkReal("fog.near_distance", 0.0, 0.0, 1000000.0, false),
      ms::MkColour("fog.color", "#C0C0C0"),
      ms::MkSwitch("fog.use_background_color", true),
      ms::MkSwitch("soften.coplanar_only", false),
      ms::MkSwitch("tag.visible", true),
      ms::MkColour("tag.color", "#808080"),
      ms::MkText("tag.untagged_name", "Untagged", 64, false),
      ms::MkReal("dynamic.x", 0.0, -1000000.0, 1000000.0, false),
      ms::MkReal("dynamic.y", 0.0, -1000000.0, 1000000.0, false),
      ms::MkReal("dynamic.z", 0.0, -1000000.0, 1000000.0, false),
      ms::MkReal("dynamic.size_y", 1.0, 0.0, 1000000.0, true),
      ms::MkReal("dynamic.size_z", 1.0, 0.0, 1000000.0, true),
      ms::MkReal("dynamic.rotate_y", 0.0, -360.0, 360.0, false),
      ms::MkReal("dynamic.rotate_z", 0.0, -360.0, 360.0, false),
      ms::MkSwitch("export.use_view_size", true),
      ms::MkWhole("export.jpeg_quality", 85, 0, 100),
      ms::MkSwitch("export.transparent_background", false),
      ms::MkSwitch("export.two_sided_faces", false),
      ms::MkSwitch("export.triangulate", false),
      ms::MkSwitch("export.selection_only", false),
      ms::MkSwitch("import.merge_coplanar", true),
      ms::MkSwitch("import.orient_faces", true),
      ms::MkSwitch("import.preserve_origin", false),
      ms::MkChoice("export.cad_version", {"v2000", "v2007", "v2013", "v2018"}, "v2018"),
      ms::MkChoice("layout.page_orientation", {"portrait", "landscape"}, "landscape"),
      ms::MkSwitch("layout.show_margins", true),
      ms::MkColour("layout.page_color", "#FFFFFF"),
      ms::MkReal("layout.major_grid_spacing", 1.0, 0.0, 10000.0, true),
      ms::MkWhole("layout.grid_divisions", 4, 1, 100),
      ms::MkWhole("layout.units_precision", 2, 0, 8),
      ms::MkChoice("layout.export_format", {"png", "jpg", "tif"}, "png"),
      ms::MkWhole("layout.export_dpi", 300, 1, 2400),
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

}  // namespace dino8::kernel::modelsettingsmore
