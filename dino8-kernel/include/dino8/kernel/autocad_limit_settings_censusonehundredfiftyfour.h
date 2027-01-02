#pragma once

// Typed settings of the measurable limit, default and mode rows of one program's pain, requirement and interface groups (times, frame rates,
// tolerances in millimetres and percent, counts, sizes, percentages, modes chosen from word lists and switches)
// (header only, namespace dino8::kernel::autocadlimitsettings). The setting kinds, their text rules (Spec, Canonical) come from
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

namespace dino8::kernel::autocadlimitsettings {

namespace ms = dino8::kernel::modelsettings;

using ms::Kind;
using ms::Spec;

// The declared settings (Dino 8's own names, words, ranges and defaults).
inline std::vector<Spec> BuildRegistry() {
  return {
      ms::MkChoice("block.attribute_visibility", {"normal", "on", "off"}, "normal"),
      ms::MkChoice("block.parameter_grip_count", {"0", "1", "2", "4"}, "1"),
      ms::MkChoice("block.constraint_status_mode", {"off", "colour", "shade"}, "off"),
      ms::MkSwitch("block.definition_annotative", false),
      ms::MkSwitch("block.scale_uniformly", false),
      ms::MkReal("block.insert_scale_factor", 1.0, 0.0, 1000000.0, true),
      ms::MkWhole("block.extraction_max_columns", 255, 1, 255),
      ms::MkChoice("block.attribute_extract_format", {"cdf", "sdf", "dxf"}, "cdf"),
      ms::MkChoice("block.write_source_action", {"retain", "convert", "delete"}, "retain"),
      ms::MkChoice("block.make_source_action", {"retain", "convert", "delete"}, "delete"),
      ms::MkChoice("block.extraction_output_format", {"csv", "txt", "xlsx", "mdb"}, "csv"),
      ms::MkWhole("cmdline.prompt_history_lines", 3, 0, 50),
      ms::MkSwitch("cmdline.file_dialogs", true),
      ms::MkChoice("cmdline.drag_display", {"on", "off", "auto"}, "auto"),
      ms::MkWhole("cmdline.menu_command_limit", 999, 1, 999),
      ms::MkWhole("cmdline.tablet_menu_areas", 1, 1, 4),
      ms::MkSwitch("cmdline.highlight_new", true),
      ms::MkSwitch("cmdline.hyperlink_pointer", true),
      ms::MkChoice("cmdline.window_arrangement", {"cascade", "horizontal", "vertical", "icons"}, "cascade"),
      ms::MkChoice("cmdline.tablet_transform", {"orthogonal", "affine", "projective"}, "orthogonal"),
      ms::MkChoice("cmdline.graphics_acceleration", {"software", "hardware"}, "hardware"),
      ms::MkSwitch("cmdline.block_edit_lock", false),
      ms::MkWhole("dwgfid.incremental_save_percent", 50, 0, 100),
      ms::MkChoice("dwgfid.proxy_display", {"graphics", "box"}, "graphics"),
      ms::MkChoice("dwgfid.unit_display_type", {"scientific", "decimal", "engineering", "architectural", "fractional"}, "decimal"),
      ms::MkSwitch("lisp.dimension_auto_update", true),
      ms::MkWhole("lisp.layer_translate_flags", 15, 0, 15),
      ms::MkChoice("lisp.beep_sound", {"-1", "0", "16", "32", "48", "64"}, "0"),
      ms::MkWhole("lisp.command_version", 1, 1, 99),
      ms::MkWhole("lisp.compile_system_mode", 1, 0, 1),
      ms::MkSwitch("solid3d.keep_history", false),
      ms::MkSwitch("solid3d.auto_validate", true),
      ms::MkWhole("solid3d.contour_lines", 4, 0, 2047),
      ms::MkWhole("solid3d.source_delete_mode", 1, 0, 3),
      ms::MkChoice("solid3d.blend_continuity", {"g0", "g1", "g2"}, "g1"),
      ms::MkChoice("solid3d.mesh_convert_style", {"smooth", "faceted"}, "smooth"),
      ms::MkChoice("solid3d.subobject_filter", {"none", "vertex", "edge", "face", "history"}, "none"),
      ms::MkSwitch("solid3d.draft_gradient", false),
      ms::MkChoice("solid3d.smooth_convert_style", {"smooth_merged", "smooth_kept", "faceted_merged", "faceted_kept"}, "smooth_merged"),
      ms::MkSwitch("solid3d.orbit_auto_target", true),
      ms::MkWhole("solid3d.rotate_min_vertices", 2, 1, 16),
      ms::MkChoice("solid3d.wall_justification", {"left", "centre", "right"}, "centre"),
      ms::MkReal("solid3d.last_z", 0.0, -1000000.0, 1000000.0, false),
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

}  // namespace dino8::kernel::autocadlimitsettings
