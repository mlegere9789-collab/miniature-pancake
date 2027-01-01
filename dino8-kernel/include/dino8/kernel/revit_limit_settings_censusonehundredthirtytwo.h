#pragma once

// Typed settings of the measurable limit, default and mode rows of one program's pain, requirement and interface groups (times, frame rates,
// tolerances in millimetres and percent, counts with a limit of zero, scores, a close mode, a hide scope and a switch)
// (header only, namespace dino8::kernel::revitlimitsettings). The setting kinds, their text rules (Spec, Canonical) come from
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

namespace dino8::kernel::revitlimitsettings {

namespace ms = dino8::kernel::modelsettings;

using ms::Kind;
using ms::Spec;

// The declared settings (Dino 8's own names, words, ranges and defaults).
inline std::vector<Spec> BuildRegistry() {
  return {
      ms::MkWhole("navigation.view_switch_seconds", 2, 1, 60),
      ms::MkWhole("model.open_seconds", 15, 1, 3600),
      ms::MkReal("parallel.min_speedup", 3, 1, 64, false),
      ms::MkWhole("sync.p95_seconds", 10, 1, 3600),
      ms::MkWhole("option.forced_relinquish_max", 0, 0, 100),
      ms::MkWhole("publish.manual_batches_max", 0, 0, 100),
      ms::MkWhole("save.unrecoverable_files_max", 0, 0, 100),
      ms::MkWhole("session.crashes_max", 0, 0, 100),
      ms::MkReal("warnings.list_open_seconds", 1, 0, 60, true),
      ms::MkWhole("saveas.previous_versions", 2, 1, 10),
      ms::MkWhole("upgrade.hangs_max", 0, 0, 100),
      ms::MkWhole("release.regression_failures_max", 0, 0, 1000),
      ms::MkWhole("plugin.stable_releases", 3, 1, 50),
      ms::MkWhole("laptop.orbit_min_fps", 30, 1, 240),
      ms::MkWhole("mac.suite_failures_max", 0, 0, 1000),
      ms::MkWhole("dpi.clipped_elements_max", 0, 0, 1000),
      ms::MkWhole("licence.core_base_percent", 100, 0, 100),
      ms::MkWhole("roadmap.top_requests_shipped", 5, 0, 100),
      ms::MkWhole("request.first_status_days", 14, 1, 365),
      ms::MkReal("fabrication.export_deviation_mm", 0.1, 0, 10, true),
      ms::MkReal("import.deviation_mm", 0.01, 0, 10, true),
      ms::MkWhole("freeform.orbit_min_fps", 30, 1, 240),
      ms::MkReal("ifc.export_volume_percent", 0.1, 0, 100, true),
      ms::MkWhole("ifc.silent_drops_max", 0, 0, 1000),
      ms::MkReal("ifc.import_geometry_percent", 0.1, 0, 100, true),
      ms::MkWhole("stair.minutes", 10, 1, 600),
      ms::MkReal("railing.post_spacing_mm", 1, 0, 100, true),
      ms::MkWhole("wall.workaround_families_max", 0, 0, 100),
      ms::MkReal("curtain.sagitta_mm", 0.5, 0, 100, true),
      ms::MkWhole("join.unexplained_failures_max", 0, 0, 1000),
      ms::MkWhole("family.flex_test_seconds", 60, 1, 3600),
      ms::MkWhole("parameter.duplicate_collisions_max", 0, 0, 1000),
      ms::MkWhole("schedule.export_steps_max", 0, 0, 50),
      ms::MkWhole("tag.overlaps_max", 0, 0, 1000),
      ms::MkWhole("filter.propagation_seconds", 5, 1, 3600),
      ms::MkWhole("legend.update_seconds", 2, 1, 3600),
      ms::MkWhole("dimension.lost_overrides_max", 0, 0, 1000),
      ms::MkWhole("export.text_overflow_cells_max", 0, 0, 1000),
      ms::MkWhole("dwg.unmapped_layers_max", 0, 0, 1000),
      ms::MkWhole("selection.actions_max", 3, 1, 50),
      ms::MkReal("workspace.switch_seconds", 1, 0, 60, false),
      ms::MkReal("theme.min_contrast", 4.5, 1, 21, false),
      ms::MkWhole("onboarding.min_sus_score", 80, 0, 100),
      ms::MkWhole("constraint.dead_ends_max", 0, 0, 1000),
      ms::MkWhole("massing.minutes", 10, 1, 600),
      ms::MkWhole("browser.find_seconds", 3, 1, 600),
      ms::MkWhole("rebar.list_differences_max", 0, 0, 1000),
      ms::MkWhole("route.success_percent", 95, 0, 100),
      ms::MkWhole("terrain.edit_min_fps", 20, 1, 240),
      ms::MkWhole("graph.missing_nodes_max", 0, 0, 1000),
      ms::MkWhole("scripting.ui_coverage_percent", 100, 0, 100),
      ms::MkWhole("walkthrough.min_fps", 30, 1, 240),
      ms::MkWhole("family.simplified_triangles", 5000, 1, 1000000),
      ms::MkWhole("tier.excluded_core_features_max", 10, 0, 1000),
      ms::MkWhole("mac.cold_start_seconds", 10, 1, 600),
      ms::MkWhole("spelling.flag_latency_ms", 200, 1, 5000),
      ms::MkChoice("checkout.close_mode", {"prompt", "keep", "release"}, "prompt"),
      ms::MkSwitch("theme.apply_all_surfaces", true),
      ms::MkWhole("command.find_seconds", 60, 1, 600),
      ms::MkChoice("visibility.hide_scope", {"selection", "type"}, "selection"),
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

}  // namespace dino8::kernel::revitlimitsettings
