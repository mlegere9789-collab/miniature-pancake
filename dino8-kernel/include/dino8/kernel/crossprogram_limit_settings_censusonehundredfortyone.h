#pragma once

// Typed settings of the measurable limit, default and mode rows of five programs' pain, requirement and interface groups (times, frame rates,
// counts with a limit of zero, a tolerance in millimetres and a drift in percent, word lists for modes and units, and switches)
// (header only, namespace dino8::kernel::crossprogramlimitsettings). The setting kinds, their text rules (Spec, Canonical) come from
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

namespace dino8::kernel::crossprogramlimitsettings {

namespace ms = dino8::kernel::modelsettings;

using ms::Kind;
using ms::Spec;

// The declared settings (Dino 8's own names, words, ranges and defaults).
inline std::vector<Spec> BuildRegistry() {
  return {
      ms::MkWhole("largefile.frame_ms", 33, 1, 1000),
      ms::MkWhole("clean.undo_steps", 1, 1, 10),
      ms::MkWhole("journal.restore_loss_max", 0, 0, 100),
      ms::MkWhole("mac.beta_test_lag_days", 14, 0, 365),
      ms::MkWhole("platform.feature_gap_max", 0, 0, 1000),
      ms::MkWhole("uninstall.residue_files_max", 0, 0, 1000),
      ms::MkWhole("plan.pause_months_max", 6, 1, 24),
      ms::MkChoice("licence.lapsed_file_access", {"view", "edit", "none"}, "edit"),
      ms::MkWhole("import.loose_annotation_max", 0, 0, 1000),
      ms::MkWhole("extension.compat_releases", 3, 1, 50),
      ms::MkSwitch("leader.reevaluate_on_edit", true),
      ms::MkChoice("draworder.saved_scope", {"model", "layout", "block", "all"}, "all"),
      ms::MkWhole("defects.fix_window_days", 90, 1, 365),
      ms::MkReal("grip.drift_mm", 0.01, 0.0, 10.0, true),
      ms::MkWhole("community.lost_posts_max", 0, 0, 1000),
      ms::MkWhole("help.language_gap_max", 0, 0, 50),
      ms::MkWhole("collab.editors_max", 10, 1, 200),
      ms::MkWhole("ideas.reply_days", 14, 1, 90),
      ms::MkWhole("block.visibility_sets_max", 64, 1, 1000),
      ms::MkChoice("fonts.embed_mode", {"off", "used", "all"}, "used"),
      ms::MkSwitch("installer.shared_downgrade", false),
      ms::MkSwitch("layout.kept_on_update", true),
      ms::MkReal("commandsearch.find_seconds", 5.0, 0.0, 60.0, false),
      ms::MkWhole("display.scale_percent_max", 400, 100, 800),
      ms::MkWhole("workspace.reshape_seconds", 30, 1, 600),
      ms::MkSwitch("print.preview_first", true),
      ms::MkChoice("assist.mode", {"off", "request", "suggest"}, "request"),
      ms::MkWhole("history.keep_days", 365, 1, 3650),
      ms::MkWhole("error.dead_ends_max", 0, 0, 1000),
      ms::MkSwitch("panel.state_remembered", true),
      ms::MkWhole("signin.prompts_max", 1, 0, 10),
      ms::MkWhole("help.search_ms", 200, 1, 5000),
      ms::MkSwitch("dimension.text_position_kept", true),
      ms::MkSwitch("library.verify_before_save", true),
      ms::MkWhole("pricing.published_years", 3, 1, 10),
      ms::MkWhole("pricing.median_percent_max", 100, 1, 200),
      ms::MkWhole("terms.notice_days", 180, 0, 730),
      ms::MkSwitch("canvas.colour_independent", true),
      ms::MkWhole("roadmap.update_days", 30, 1, 365),
      ms::MkWhole("label.overlaps_max", 0, 0, 1000),
      ms::MkChoice("dimension.second_unit", {"none", "millimetre", "centimetre", "metre", "inch", "foot"}, "none"),
      ms::MkWhole("commandbar.autocomplete_chars", 2, 1, 10),
      ms::MkWhole("window.snap_distance_px", 12, 0, 100),
      ms::MkWhole("tips.first_model_minutes", 30, 1, 240),
      ms::MkWhole("licence.update_months", 12, 0, 120),
      ms::MkWhole("autosave.interval_seconds", 60, 1, 3600),
      ms::MkWhole("cloudsave.retry_max", 3, 0, 20),
      ms::MkWhole("modelling.failed_residue_max", 0, 0, 100),
      ms::MkReal("renderer.frame_drift_percent", 5.0, 1.0, 100.0, false),
      ms::MkWhole("content.triangles_max", 1000000, 1000, 100000000),
      ms::MkWhole("demo.seconds_max", 30, 5, 600),
      ms::MkSwitch("renderer.safe_path_on_fault", true),
      ms::MkWhole("material.edit_apply_ms", 100, 1, 5000),
      ms::MkWhole("livelink.update_ms", 1000, 1, 60000),
      ms::MkWhole("actors.min_fps", 30, 1, 240),
      ms::MkWhole("start.clicks_to_image", 1, 1, 10),
      ms::MkWhole("preview.first_frame_ms", 500, 1, 10000),
      ms::MkSwitch("install.admin_rights", false),
      ms::MkWhole("layers.nesting_depth_max", 16, 1, 100),
      ms::MkWhole("gis.stream_batch", 10000, 1, 1000000),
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

}  // namespace dino8::kernel::crossprogramlimitsettings
