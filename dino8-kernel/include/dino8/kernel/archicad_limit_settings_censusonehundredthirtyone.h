#pragma once

// Typed settings of the measurable limit, default and ordering rows of one program's pain, requirement and interface groups (frame times, open
// and regeneration times, tolerances in millimetres and percent, counts, scores, a layer print mode, a pick mode, a colour and switches)
// (header only, namespace dino8::kernel::archicadlimitsettings). The setting kinds, their text rules (Spec, Canonical) come from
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

namespace dino8::kernel::archicadlimitsettings {

namespace ms = dino8::kernel::modelsettings;

using ms::Kind;
using ms::Spec;

// The declared settings (Dino 8's own names, words, ranges and defaults).
inline std::vector<Spec> BuildRegistry() {
  return {
      ms::MkWhole("navigation.frame_time_ms", 33, 1, 1000),
      ms::MkWhole("sheet.refresh_block_ms", 200, 1, 10000),
      ms::MkWhole("project.open_seconds", 20, 1, 3600),
      ms::MkReal("trim.edit_seconds", 1, 0, 3600, true),
      ms::MkWhole("section.regenerate_seconds", 5, 1, 3600),
      ms::MkWhole("link.refresh_seconds", 10, 1, 3600),
      ms::MkWhole("graphics.min_fps_percent", 50, 1, 100),
      ms::MkWhole("shadow.frame_time_ms", 33, 1, 1000),
      ms::MkReal("regen.speedup_8_cores", 1.6, 1, 64, false),
      ms::MkWhole("publish.pdf_seconds", 60, 1, 3600),
      ms::MkWhole("export.dwg_minutes", 2, 1, 600),
      ms::MkWhole("mobile.walkthrough_fps", 20, 1, 240),
      ms::MkWhole("recovery.max_lost_seconds", 30, 1, 3600),
      ms::MkReal("coordinate.max_error_mm", 0.1, 0, 10, true),
      ms::MkReal("survey.export_tolerance_mm", 1, 0, 100, true),
      ms::MkWhole("alerts.max_grouped", 10, 1, 1000),
      ms::MkWhole("sync.recovery_seconds", 60, 1, 3600),
      ms::MkWhole("server.install_minutes", 15, 1, 600),
      ms::MkReal("ifc.volume_deviation_percent", 0.5, 0, 100, true),
      ms::MkWhole("reimport.rounds", 3, 1, 100),
      ms::MkWhole("exchange.incremental_minutes", 1, 1, 600),
      ms::MkReal("ifc.curve_error_mm", 0.5, 0, 100, true),
      ms::MkWhole("stair.build_minutes", 3, 1, 600),
      ms::MkReal("curtain.surface_fit_mm", 1, 0, 100, true),
      ms::MkReal("joint.gap_mm", 0.1, 0, 10, true),
      ms::MkReal("wall.terrain_fit_mm", 5, 0, 1000, true),
      ms::MkReal("terrain.volume_percent", 1, 0, 100, true),
      ms::MkWhole("terrain.import_seconds", 60, 1, 3600),
      ms::MkReal("schedule.formula_percent", 0.01, 0, 100, false),
      ms::MkWhole("view.update_ms", 300, 1, 10000),
      ms::MkWhole("object.build_minutes", 15, 1, 600),
      ms::MkWhole("render.still_seconds", 20, 1, 3600),
      ms::MkWhole("print.quality_score", 90, 1, 100),
      ms::MkWhole("roadmap.status_count", 20, 1, 1000),
      ms::MkWhole("onboarding.first_model_minutes", 60, 1, 600),
      ms::MkReal("sheet.pixel_diff_percent", 0.1, 0, 100, false),
      ms::MkWhole("release.max_slowdown_percent", 10, 0, 100),
      ms::MkWhole("view.detach_update_ms", 300, 1, 10000),
      ms::MkWhole("viewport.live_count", 4, 1, 64),
      ms::MkReal("site.volume_percent", 1, 0, 100, true),
      ms::MkReal("coordinate.build_error_mm", 0.1, 0, 10, true),
      ms::MkChoice("layer.print_mode", {"printing", "visible_only"}, "printing"),
      ms::MkReal("rollup.match_percent", 0.01, 0, 100, true),
      ms::MkWhole("publish.flatten_dpi", 300, 72, 1200),
      ms::MkReal("curtain.panelise_mm", 1, 0, 100, true),
      ms::MkWhole("content.native_percent", 90, 1, 100),
      ms::MkWhole("visual_object.build_minutes", 15, 1, 600),
      ms::MkWhole("learn.sus_score", 85, 1, 100),
      ms::MkWhole("command.search_clicks", 3, 1, 20),
      ms::MkReal("workspace.rating_target", 4.3, 1, 5, false),
      ms::MkWhole("settings.search_seconds", 2, 1, 60),
      ms::MkSwitch("dialog.remember_geometry", true),
      ms::MkChoice("pick.repeat_mode", {"cycle", "first_only"}, "cycle"),
      ms::MkWhole("cursor.marker_px", 12, 4, 64),
      ms::MkSwitch("tree.remember_state", true),
      ms::MkReal("theme.min_text_contrast", 4.5, 1, 21, false),
      ms::MkColour("canvas.background", "#FFFFFF"),
      ms::MkWhole("window.switch_seconds", 2, 1, 60),
      ms::MkWhole("session.recover_seconds", 30, 1, 3600),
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

}  // namespace dino8::kernel::archicadlimitsettings
