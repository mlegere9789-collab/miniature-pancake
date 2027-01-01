#pragma once

// Typed settings of the view, style, scene and visibility rows of two modelling programs (background, visual style, detail level,
// edge, face and section display, shadows, fog, units, link and scope-box display, export formats)
// (header only, namespace dino8::kernel::viewstylesettings). The setting kinds, their text rules (Spec, Canonical) come from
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

namespace dino8::kernel::viewstylesettings {

namespace ms = dino8::kernel::modelsettings;

using ms::Kind;
using ms::Spec;

// The declared settings (Dino 8's own names, words, ranges and defaults).
inline std::vector<Spec> BuildRegistry() {
  return {
      ms::MkWhole("silhouette.line_weight", 3, 1, 16),
      ms::MkSwitch("sketchy_lines.enabled", false),
      ms::MkReal("ambient_light.brightness", 25.0, 0.0, 100.0, false),
      ms::MkChoice("view_background.kind", {"sky", "gradient", "image", "colour"}, "sky"),
      ms::MkText("analysis_display.style_name", "Default", 64, false),
      ms::MkChoice("far_clip.mode", {"off", "with_line", "without_line"}, "off"),
      ms::MkChoice("underlay.orientation", {"look_down", "look_up"}, "look_down"),
      ms::MkChoice("view.visual_style", {"wireframe", "hidden_line", "shaded", "consistent_colours", "realistic"}, "shaded"),
      ms::MkChoice("design_option.visibility", {"automatic", "primary", "custom"}, "automatic"),
      ms::MkChoice("section_view.type", {"building", "wall", "detail"}, "building"),
      ms::MkChoice("link_display.mode", {"by_host", "by_linked_view", "custom"}, "by_host"),
      ms::MkText("plan_underlay.level_name", "Level 1", 64, false),
      ms::MkChoice("view.detail_level", {"coarse", "medium", "fine"}, "medium"),
      ms::MkSwitch("view.shadows_enabled", false),
      ms::MkChoice("view.discipline", {"coordination", "architectural", "structural", "mechanical", "electrical"}, "architectural"),
      ms::MkReal("section_view.far_clip_offset_m", 10.0, 0.0, 1000.0, true),
      ms::MkWhole("category_override.transparency_percent", 0, 0, 100),
      ms::MkChoice("scope_box.display", {"automatic", "shown", "hidden"}, "automatic"),
      ms::MkChoice("link_display.line_weight_source", {"host", "linked"}, "host"),
      ms::MkReal("scene_animation.delay_seconds", 1.0, 0.0, 60.0, false),
      ms::MkChoice("video_export.format", {"mp4", "avi", "webm", "ogv"}, "mp4"),
      ms::MkSwitch("scene_tabs.visible", true),
      ms::MkChoice("style_panel.predefined", {"default", "hidden_line", "sketchy_edges", "colour_edges"}, "default"),
      ms::MkWhole("edge_style.extension_px", 0, 0, 100),
      ms::MkChoice("face_style.mode", {"wireframe", "hidden_line", "shaded", "textured", "monochrome", "physically_based"}, "shaded"),
      ms::MkReal("ambient_occlusion.distance_m", 1.0, 0.0, 1000.0, true),
      ms::MkColour("background_style.sky_colour", "#A0C8F0"),
      ms::MkReal("watermark.scale", 1.0, 0.0, 100.0, true),
      ms::MkColour("modeling_colours.inactive_section", "#909090"),
      ms::MkSwitch("fast_style.disable_edge_effects", false),
      ms::MkWhole("shadow_panel.dark_intensity", 45, 0, 100),
      ms::MkReal("fog.distance_m", 500.0, 0.0, 1000000.0, true),
      ms::MkChoice("graphics.max_texture_size", {"512", "1024", "2048", "4096", "8192"}, "2048"),
      ms::MkChoice("image_export.format", {"png", "jpg", "tiff", "bmp", "pdf", "eps"}, "png"),
      ms::MkChoice("section_style.fill_mode", {"solid", "hatch", "none"}, "solid"),
      ms::MkChoice("units.length_unit", {"inches", "feet", "millimetres", "centimetres", "metres"}, "metres"),
      ms::MkText("active_tag.name", "Untagged", 64, false),
      ms::MkText("viewport.style_name", "Default", 64, false),
      ms::MkText("viewport.environment_name", "Default", 64, false),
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

}  // namespace dino8::kernel::viewstylesettings
