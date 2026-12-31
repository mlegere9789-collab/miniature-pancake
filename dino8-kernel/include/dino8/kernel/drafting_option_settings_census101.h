#pragma once

// Typed drafting and system option settings (header only, namespace dino8::kernel::draftingoptionsonehundredone).
// The declaration of one setting (key, kind, default, accepted values) and the reading of typed text come from the typed settings table of
// model_settings_table.h, which this header includes: Spec, the Mk builders and Canonical decide what a text means. This header adds its own
// list of drafting settings (system variables and Options dialog switches, choices, numbers and texts), a Store that holds one value per setting
// (Set takes typed text and refuses every text the table refuses with a message naming the setting; each changed value is journaled so Undo and
// Redo walk it; Save writes one "key=value" line per setting in key order; Load reads such text back and counts the lines it cannot apply).

#include <cmath>
#include <cstddef>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/model_settings_table.h"

namespace dino8::kernel::draftingoptionsonehundredone {

namespace ms = dino8::kernel::modelsettings;
using ms::MkChoice;
using ms::MkReal;
using ms::MkSwitch;
using ms::MkText;
using ms::MkWhole;

inline std::vector<ms::Spec> BuildRegistry() {
  return {
      MkChoice("sysvar.legacy_conversion_mode", {"no_convert", "materials", "lights", "both"}, "both"),
      MkReal("sysvar.annotation_scale_value", 1.0, 0.0001, 1000000.0, true),
      MkWhole("sysvar.tolerance_zero_suppression", 0, 0, 3),
      MkText("sysvar.drag_visual_style", "Wireframe", 64, false),
      MkSwitch("sysvar.xref_highlight_on_select", true),
      MkSwitch("sysvar.full_open", true),
      MkText("sysvar.interfere_object_style", "Shaded", 64, false),
      MkText("sysvar.interfere_viewport_style", "Wireframe", 64, false),
      MkSwitch("sysvar.viewcube_follow_ucs", true),
      MkText("sysvar.polar_extra_angles", "", 256, true),
      MkWhole("sysvar.quality_flags", 0, 0, 65535),
      MkChoice("sysvar.start_page_mode", {"hidden", "shown", "on_demand"}, "shown"),
      MkChoice("sysvar.log_text_encoding", {"ansi", "utf8", "utf16le", "utf16be"}, "utf8"),
      MkWhole("sysvar.time_zone_minutes", 0, -720, 840),
      MkReal("sysvar.trace_width", 0.05, 0.0, 1000000.0, false),
      MkText("sysvar.trusted_domains", "", 1024, true),
      MkText("sysvar.ucs_base_name", "World", 64, false),
      MkWhole("sysvar.undo_control", 5, 0, 31),
      MkWhole("sysvar.view_mode_flags", 0, 0, 127),
      MkSwitch("sysvar.viewport_layer_overrides_flag", false),
      MkSwitch("sysvar.visual_style_backgrounds", true),
      MkWhole("sysvar.visual_style_edge_overhang", 6, 0, 100),
      MkChoice("sysvar.visual_style_face_colour_mode", {"normal", "monochrome", "tint", "desaturate"}, "normal"),
      MkWhole("sysvar.visual_style_face_highlight", -30, -100, 100),
      MkSwitch("sysvar.visual_style_intersection_edges", false),
      MkChoice("sysvar.visual_style_material_mode", {"off", "materials", "materials_textures"}, "materials"),
      MkChoice("sysvar.visual_style_transparency_quality", {"low", "medium", "high"}, "medium"),
      MkSwitch("sysvar.metafile_background_transparent", false),
      MkSwitch("sysvar.metafile_foreground_assigned", false),
      MkSwitch("sysvar.world_ucs_active", true),
      MkSwitch("sysvar.drawing_writable", true),
      MkSwitch("ui.ribbon_icon_resize", true),
      MkSwitch("ui.tooltip_shortcut_keys", false),
      MkSwitch("display.raster_ole_during_pan", true),
      MkSwitch("save.size_compatibility", false),
      MkSwitch("plot.use_ole_application", false),
      MkSwitch("layout.cache_all_tabs", false),
      MkSwitch("startup.reload_script_per_drawing", false),
      MkSwitch("save.links_index", true),
      MkSwitch("hyperlink.cursor_icon", true),
      MkSwitch("field.show_background", true),
      MkSwitch("snap.replace_z_with_elevation", false),
      MkSwitch("track.show_tooltip", true),
      MkChoice("track.acquire_mode", {"automatic", "shift_key"}, "automatic"),
      MkSwitch("crosshair.label_axes", false),
      MkSwitch("crosshair.colour_per_axis", true),
      MkSwitch("grips.ctrl_cycling", true),
      MkSwitch("grips.single_for_groups", true),
      MkSwitch("grips.bounding_box_for_groups", false),
      MkSwitch("snap.equal_xy_spacing", false),
      MkSwitch("track.use_all_polar_angles", false),
      MkSwitch("dyninput.enabled", true),
      MkSwitch("dyninput.prompt_near_cursor", true),
      MkChoice("quickprops.location", {"cursor", "static"}, "cursor"),
      MkChoice("coordinate_entry.priority", {"running_snap", "keyboard", "keyboard_except_scripts"}, "keyboard_except_scripts"),
      MkText("create3d.visual_style", "Shaded", 64, false),
      MkSwitch("layer.new_viewport_freeze", false),
      MkSwitch("layer.viewport_freeze", false),
      MkChoice("ui.viewcube_ucs_icon", {"both", "viewcube", "ucs_icon", "neither"}, "both"),
      MkChoice("dyninput.dimension_display", {"one_dimension", "two_dimensions", "all_dimensions"}, "one_dimension"),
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

}  // namespace dino8::kernel::draftingoptionsonehundredone
