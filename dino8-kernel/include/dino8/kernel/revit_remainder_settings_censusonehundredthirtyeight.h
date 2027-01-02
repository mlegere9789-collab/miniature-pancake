#pragma once

// Typed settings of the limit, count, distance, mode and switch rows of one program's remaining pain, requirement and interface groups (memory and list limits,
// angles, distances, scales, a choice of scope or source and a switch)
// (header only, namespace dino8::kernel::revitremaindersettings). The setting kinds, their text rules (Spec, Canonical) come from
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

namespace dino8::kernel::revitremaindersettings {

namespace ms = dino8::kernel::modelsettings;

using ms::Kind;
using ms::Spec;

// The declared settings (Dino 8's own names, words, ranges and defaults).
inline std::vector<Spec> BuildRegistry() {
  return {
      ms::MkWhole("graph.memory_limit_mb", 2048, 64, 65536),
      ms::MkWhole("link.tree_depth_max", 8, 1, 32),
      ms::MkReal("import.estimate_error_percent", 10, 0, 100, true),
      ms::MkWhole("profiler.top_list_length", 20, 1, 1000),
      ms::MkReal("pattern.preview_scale", 1, 0.01, 100, false),
      ms::MkWhole("parallel.worker_count", 8, 1, 256),
      ms::MkReal("theme.menu_contrast", 4.5, 1, 21, false),
      ms::MkWhole("workspace.saved_max", 16, 1, 100),
      ms::MkReal("wall.tilt_limit_degrees", 30, 0, 90, true),
      ms::MkReal("railing.baluster_spacing_mm", 100, 1, 1000, false),
      ms::MkWhole("stair.stringer_count", 2, 0, 6),
      ms::MkWhole("format.rules_per_column_max", 8, 1, 64),
      ms::MkWhole("schedule.formula_chain_max", 5, 1, 32),
      ms::MkWhole("legend.rotation_step_degrees", 15, 1, 90),
      ms::MkChoice("filter.override_source", {"filter", "template", "view"}, "filter"),
      ms::MkChoice("linked.override_scope", {"model", "element"}, "element"),
      ms::MkWhole("template.multi_edit_max", 10, 1, 100),
      ms::MkWhole("leader.snap_angle_degrees", 15, 1, 90),
      ms::MkReal("tag.min_gap_mm", 2, 0, 50, false),
      ms::MkWhole("option.concurrent_editors_max", 10, 1, 100),
      ms::MkChoice("export.remember_scope", {"project", "user", "none"}, "project"),
      ms::MkWhole("dwg.sheets_per_file", 1, 1, 500),
      ms::MkSwitch("linked.sheet_export_enabled", true),
      ms::MkWhole("rebar.split_length_mm", 12000, 1000, 24000),
      ms::MkChoice("rebar.shape_library", {"metric", "imperial", "custom"}, "metric"),
      ms::MkWhole("curtain.mullion_segments", 16, 2, 512),
      ms::MkSwitch("wall.independent_faces", false),
      ms::MkWhole("sweep.path_chain_max", 32, 1, 1000),
      ms::MkSwitch("family.types_editor_modal", false),
      ms::MkWhole("family.type_choices_max", 20, 1, 500),
      ms::MkWhole("parameter.help_text_max_chars", 200, 0, 2000),
      ms::MkSwitch("parameter.family_only_warnings", false),
      ms::MkChoice("dimension.override_policy", {"keep", "clear", "ask"}, "keep"),
      ms::MkWhole("dimension.snap_tolerance_px", 8, 1, 50),
      ms::MkSwitch("constraint.equality_always", true),
      ms::MkSwitch("linked.select_similar_enabled", true),
      ms::MkWhole("browser.dock_count_max", 4, 1, 16),
      ms::MkSwitch("tier.entry_filter_overrides", true),
      ms::MkReal("ifc.extrusion_tolerance_mm", 0.01, 0, 10, true),
      ms::MkWhole("workspace.command_groups_max", 12, 1, 100),
      ms::MkWhole("theme.tone_step", 3, 0, 10),
      ms::MkWhole("browser.saved_organisations_max", 20, 1, 200),
      ms::MkWhole("request.release_link_days", 30, 1, 365),
      ms::MkWhole("properties.pinned_max", 10, 0, 100),
      ms::MkChoice("selection.filter_bar_mode", {"off", "compact", "full"}, "compact"),
      ms::MkSwitch("types_editor.live_link", true),
      ms::MkWhole("interface.scale_percent", 100, 50, 400),
      ms::MkWhole("warning.words_max", 25, 1, 200),
      ms::MkChoice("routing.failure_report", {"cause", "fix", "manual"}, "cause"),
      ms::MkSwitch("visibility.source_display", true),
      ms::MkWhole("schedule.header_rotation_degrees", 0, 0, 90),
      ms::MkSwitch("export.dialog_remember", true),
      ms::MkReal("annotation.snap_distance_mm", 2, 0, 100, true),
      ms::MkChoice("context_menu.scope_default", {"category", "family", "type", "instance"}, "type"),
      ms::MkSwitch("ribbon.reset_enabled", true),
      ms::MkChoice("icons.set", {"line", "solid", "duotone"}, "line"),
      ms::MkWhole("parameter.groups_max", 30, 1, 200),
      ms::MkWhole("teamwork.presence_seconds", 5, 1, 300),
      ms::MkReal("dimension.text_offset_mm", 3, 0, 500, false),
      ms::MkWhole("feedback.vote_limit", 10, 1, 1000),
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

}  // namespace dino8::kernel::revitremaindersettings
