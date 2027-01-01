#pragma once

// Typed settings of the measurable limit and default rows of two programs' pain, requirement and interface groups (response and open times, frame
// rates, success and pass shares in percent, counts, depths, a speedup, contrast ratios, a tab position word, an accent colour and a switch)
// (header only, namespace dino8::kernel::rhinograsshopperlimitsettings). The setting kinds, their text rules (Spec, Canonical) come from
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

namespace dino8::kernel::rhinograsshopperlimitsettings {

namespace ms = dino8::kernel::modelsettings;

using ms::Kind;
using ms::Spec;

// The declared settings (Dino 8's own names, words, ranges and defaults).
inline std::vector<Spec> BuildRegistry() {
  return {
      ms::MkWhole("interface.block_limit_ms", 250, 1, 60000),
      ms::MkReal("display.recovery_seconds", 3, 0, 600, true),
      ms::MkWhole("crash.dump_seconds", 5, 1, 600),
      ms::MkWhole("material.panel_open_ms", 300, 1, 10000),
      ms::MkWhole("section.min_fps", 30, 1, 240),
      ms::MkWhole("engine.restart_seconds", 5, 1, 600),
      ms::MkWhole("recovery.max_lost_operations", 1, 0, 1000),
      ms::MkReal("file.min_load_percent", 99, 0, 100, false),
      ms::MkWhole("update.rollback_seconds", 60, 1, 3600),
      ms::MkWhole("debugger.restart_seconds", 2, 1, 600),
      ms::MkWhole("plugin.min_load_percent", 98, 0, 100),
      ms::MkWhole("save.incremental_seconds", 2, 1, 3600),
      ms::MkWhole("open.interactive_seconds", 10, 1, 3600),
      ms::MkWhole("input.click_feedback_ms", 50, 1, 1000),
      ms::MkWhole("render.draft_seconds", 15, 1, 3600),
      ms::MkWhole("scan.import_minutes", 10, 1, 1440),
      ms::MkWhole("mesh.edit_response_ms", 50, 1, 10000),
      ms::MkWhole("convert.max_patches", 2000, 1, 1000000),
      ms::MkWhole("far.placement_error_ppb", 1, 0, 1000),
      ms::MkReal("boolean.min_success_percent", 99.9, 0, 100, false),
      ms::MkWhole("fillet.min_success_percent", 98, 0, 100),
      ms::MkWhole("trim.min_success_percent", 99, 0, 100),
      ms::MkWhole("offset_surface.min_pass_percent", 95, 0, 100),
      ms::MkWhole("shadow.max_error_px", 1, 0, 16),
      ms::MkReal("image_diff.max_percent", 0.5, 0, 100, false),
      ms::MkWhole("style.update_ms", 200, 1, 10000),
      ms::MkWhole("layer.click_ms", 80, 1, 10000),
      ms::MkReal("spacemouse.idle_drift_deg_min", 0.1, 0, 10, true),
      ms::MkWhole("navigation.path_tolerance_percent", 3, 0, 100),
      ms::MkWhole("workspace.restore_seconds", 10, 1, 3600),
      ms::MkReal("icon.min_contrast", 3, 1, 21, false),
      ms::MkWhole("help.search_ms", 100, 1, 10000),
      ms::MkWhole("upgrade.free_months", 24, 0, 600),
      ms::MkWhole("licence.grace_days", 30, 0, 3650),
      ms::MkWhole("roadmap.first_response_days", 7, 1, 365),
      ms::MkWhole("node_editor.min_fps", 60, 1, 240),
      ms::MkWhole("collab.sync_latency_ms", 300, 1, 60000),
      ms::MkWhole("aid_strip.max_items", 8, 1, 64),
      ms::MkWhole("toolbar.edit_max_clicks", 3, 1, 20),
      ms::MkColour("theme.accent_colour", "#2266CC"),
      ms::MkChoice("viewport.tab_position", {"top", "bottom"}, "top"),
      ms::MkReal("solver.min_speedup_8_cores", 5, 1, 64, false),
      ms::MkWhole("canvas.coordinate_limit", 1000000, 1, 100000000),
      ms::MkWhole("preview.solve_overhead_percent", 10, 0, 100),
      ms::MkWhole("bim.recompute_ms", 500, 1, 60000),
      ms::MkWhole("player.start_ms", 300, 1, 60000),
      ms::MkWhole("profiler.mismatch_percent", 5, 0, 100),
      ms::MkSwitch("file.run_solver_on_open", false),
      ms::MkWhole("slider.min_fps", 30, 1, 240),
      ms::MkWhole("bake.max_seconds", 5, 1, 3600),
      ms::MkWhole("sheet.roundtrip_seconds", 3, 1, 3600),
      ms::MkWhole("viewer.open_seconds", 5, 1, 3600),
      ms::MkWhole("startup.max_seconds", 5, 1, 3600),
      ms::MkWhole("outline.jump_seconds", 1, 1, 60),
      ms::MkWhole("tree_view.open_ms", 200, 1, 10000),
      ms::MkWhole("breakpoint.pause_ms", 100, 1, 10000),
      ms::MkWhole("package.rollback_seconds", 10, 1, 3600),
      ms::MkWhole("panel.scroll_fps", 60, 1, 240),
      ms::MkReal("theme.min_contrast", 4.5, 1, 21, false),
      ms::MkWhole("display.hover_digits", 17, 1, 17),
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

}  // namespace dino8::kernel::rhinograsshopperlimitsettings
