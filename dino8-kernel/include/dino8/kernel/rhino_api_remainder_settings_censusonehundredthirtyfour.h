#pragma once

// Typed settings of the remaining table, input option, display, render, plug-in and file item rows of one modelling program API (each with
// the one typed parameter its row text allows)
// (header only, namespace dino8::kernel::rhinoapiremaindersettings). The setting kinds, their text rules (Spec, Canonical) come from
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

namespace dino8::kernel::rhinoapiremaindersettings {

namespace ms = dino8::kernel::modelsettings;

using ms::Kind;
using ms::Spec;

// The declared settings (Dino 8's own names, words, ranges and defaults).
inline std::vector<Spec> BuildRegistry() {
  return {
      ms::MkWhole("instance_object.nesting_depth_limit", 8, 1, 64),
      ms::MkWhole("object_table.undelete_history", 20, 0, 1000),
      ms::MkReal("material_table.default_transparency", 0, 0, 1, false),
      ms::MkWhole("block_table.name_max_length", 64, 1, 255),
      ms::MkChoice("view_table.default_projection", {"parallel", "perspective", "two_point"}, "perspective"),
      ms::MkText("named_view_table.name_prefix", "View", 32, false),
      ms::MkReal("named_cplane_table.grid_spacing", 1, 0, 1000000, true),
      ms::MkReal("linetype_table.pattern_scale", 1, 0, 1000, true),
      ms::MkReal("hatch_pattern_table.default_angle_degrees", 0, -360, 360, false),
      ms::MkReal("dim_style_table.arrow_size", 1, 0, 1000, true),
      ms::MkText("group_table.name_prefix", "Group", 32, false),
      ms::MkWhole("font_table.default_size", 12, 1, 1000),
      ms::MkWhole("bitmap_table.max_dimension", 4096, 16, 65536),
      ms::MkWhole("string_table.max_value_length", 4096, 1, 1000000),
      ms::MkChoice("texture_mapping_table.default_kind", {"planar", "box", "sphere", "cylinder"}, "planar"),
      ms::MkColour("light_table.default_colour", "#FFFFFF"),
      ms::MkText("rhino_get.prompt_text", "Select", 80, false),
      ms::MkSwitch("get_object.sub_object_selection", false),
      ms::MkChoice("get_option.display_style", {"inline", "dialog", "menu"}, "inline"),
      ms::MkSwitch("option_toggle.initial_state", false),
      ms::MkReal("option_double.default_value", 0, -1000000, 1000000, false),
      ms::MkWhole("display_pipeline.frame_rate_limit", 60, 1, 240),
      ms::MkSwitch("display_conduit.draw_overlay", true),
      ms::MkReal("display_material.transparency", 0, 0, 1, false),
      ms::MkWhole("display_bitmap.max_texture_size", 2048, 64, 16384),
      ms::MkText("display_mode_description.name", "Shaded", 48, false),
      ms::MkReal("display_attributes.line_width", 1, 0, 100, true),
      ms::MkReal("render_material.roughness", 0.5, 0, 1, false),
      ms::MkColour("render_environment.background_colour", "#C8D8F0"),
      ms::MkWhole("render_texture.repeat_count", 1, 1, 1000),
      ms::MkChoice("render_plugin.quality", {"draft", "normal", "high"}, "normal"),
      ms::MkWhole("render_pipeline.sample_count", 16, 1, 65536),
      ms::MkReal("file_import_plugin.unit_scale", 1, 0, 1000000, true),
      ms::MkWhole("file_export_plugin.precision_digits", 6, 1, 17),
      ms::MkWhole("digitizer_plugin.sample_rate", 60, 1, 1000),
      ms::MkChoice("utility_plugin.load_mode", {"at_start", "on_demand", "disabled"}, "on_demand"),
      ms::MkText("plug_in_info.version_text", "1.0", 32, false),
      ms::MkWhole("file3dm.chunk_size_kilobytes", 64, 1, 65536),
      ms::MkText("file3dm_object.name", "", 64, true),
      ms::MkSwitch("file3dm_write_options.compress", true),
      ms::MkChoice("file_read_options.import_units", {"millimetres", "centimetres", "metres", "inches", "feet"}, "millimetres"),
      ms::MkSwitch("file_write_options.selected_only", false),
      ms::MkReal("python_script.timeout_seconds", 30, 0, 3600, true),
      ms::MkChoice("host_utils.log_level", {"error", "warning", "info", "debug"}, "warning"),
      ms::MkText("layer_name.default_text", "Layer", 64, false),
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

}  // namespace dino8::kernel::rhinoapiremaindersettings
