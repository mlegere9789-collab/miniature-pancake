#pragma once

// Typed settings of the measurable limit, default and ordering rows of three programs (line weights, history depths, snap timing, search result
// counts, contrast ratios, deadlines, frame rates, counts and layout modes)
// (header only, namespace dino8::kernel::interactionlimitsettings). The setting kinds, their text rules (Spec, Canonical) come from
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

namespace dino8::kernel::interactionlimitsettings {

namespace ms = dino8::kernel::modelsettings;

using ms::Kind;
using ms::Spec;

// The declared settings (Dino 8's own names, words, ranges and defaults).
inline std::vector<Spec> BuildRegistry() {
  return {
      ms::MkWhole("embed.warn_megabytes", 10, 1, 1000),
      ms::MkWhole("comment.max_chars", 2000, 2000, 100000),
      ms::MkChoice("comment.attach_target", {"node", "wire", "group"}, "node"),
      ms::MkWhole("canvas.min_frames_per_second", 60, 1, 240),
      ms::MkWhole("autosave.recovery_window_seconds", 5, 1, 3600),
      ms::MkWhole("instance.bytes_each", 64, 1, 4096),
      ms::MkChoice("node.label_mode", {"name", "icon", "name_and_icon"}, "name"),
      ms::MkChoice("node.density", {"compact", "comfortable", "spacious"}, "comfortable"),
      ms::MkWhole("layout.crossing_cut_percent", 60, 0, 100),
      ms::MkWhole("solver.cancel_deadline_ms", 250, 1, 250),
      ms::MkReal("progress.show_after_seconds", 1, 0, 3600, false),
      ms::MkReal("solver.time_budget_seconds", 5, 0, 86400, true),
      ms::MkWhole("ui.min_frames_during_solve", 30, 1, 240),
      ms::MkWhole("search.result_count", 5, 1, 50),
      ms::MkWhole("search.popup_deadline_ms", 100, 1, 1000),
      ms::MkReal("theme.min_contrast_ratio", 4.5, 1, 21, false),
      ms::MkWhole("align_control.min_target_px", 24, 1, 512),
      ms::MkWhole("hover.explainer_deadline_ms", 300, 1, 5000),
      ms::MkWhole("wire.badge_deadline_ms", 100, 1, 1000),
      ms::MkWhole("connection.check_deadline_ms", 50, 1, 1000),
      ms::MkWhole("timeline.frame_count", 300, 1, 100000),
      ms::MkReal("slider.smallest_value", 1e-12, 1e-300, 1, false),
      ms::MkReal("bar_schedule.mass_tolerance_percent", 1, 0, 100, true),
      ms::MkWhole("library.search_deadline_ms", 200, 1, 5000),
      ms::MkReal("rename.update_deadline_seconds", 1, 0, 60, true),
      ms::MkReal("print.line_weight_mm", 0.25, 0.01, 2, false),
      ms::MkReal("print.weight_accuracy_mm", 0.01, 0, 1, true),
      ms::MkWhole("selection_history.depth", 100, 1, 10000),
      ms::MkSwitch("history.exclude_view_and_layer", false),
      ms::MkWhole("snap.dwell_ms", 150, 0, 5000),
      ms::MkReal("snap.max_error_px", 0.5, 0, 10, true),
      ms::MkSwitch("snap.see_through", false),
      ms::MkReal("annotation.paper_height_tolerance_mm", 0.05, 0, 5, true),
      ms::MkChoice("network_surface.continuity", {"g0", "g1", "g2", "g3"}, "g1"),
      ms::MkChoice("sweep_surface.continuity", {"g0", "g1", "g2", "g3"}, "g1"),
      ms::MkWhole("blend.control_point_limit", 150, 2, 10000),
      ms::MkReal("sketch.solve_tolerance", 1e-09, 1e-15, 0.001, false),
      ms::MkReal("sheet_metal.flat_pattern_tolerance_mm", 0.1, 0, 10, true),
      ms::MkWhole("maker_tier.price_cap_percent", 25, 1, 100),
      ms::MkWhole("command_bar.min_letters", 3, 1, 10),
      ms::MkReal("curve.operation_budget_seconds", 2, 0, 3600, true),
      ms::MkWhole("outliner.search_deadline_ms", 100, 1, 5000),
      ms::MkWhole("outliner.virtual_objects", 100000, 1000, 100000000),
      ms::MkWhole("sculpt.interactive_polygons", 10000000, 1000, 1000000000),
      ms::MkWhole("viewport.target_triangles", 50000000, 1000, 1000000000),
      ms::MkChoice("layout.mode", {"beginner", "expert"}, "beginner"),
      ms::MkSwitch("layout.legacy", false),
      ms::MkSwitch("sidebar.multiple_sections", true),
      ms::MkChoice("workspace.tab_set", {"workspace_default", "all", "custom"}, "workspace_default"),
      ms::MkWhole("ux.common_actions_count", 20, 1, 200),
      ms::MkReal("accessibility.min_text_contrast", 4.5, 3, 21, false),
      ms::MkWhole("autosave.interval_minutes", 2, 1, 120),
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

}  // namespace dino8::kernel::interactionlimitsettings
