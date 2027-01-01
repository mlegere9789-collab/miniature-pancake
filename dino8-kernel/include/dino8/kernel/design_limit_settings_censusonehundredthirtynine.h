#pragma once

// Typed settings of the measurable limit, default and mode rows of three programs' pain, requirement and interface groups (times, frame rates,
// tolerances in millimetres and percent, shares, counts, interpolation and palette words and switches)
// (header only, namespace dino8::kernel::designlimitsettings). The setting kinds, their text rules (Spec, Canonical) come from
// model_settings_table.h; this file declares the settings registry and a Model over it that behaves the same way: Set takes the text a person
// types, checks it against the setting's declared rules, stores the canonical spelling and refuses anything else with a message that
// names the setting, leaving the stored value as it was; every change that alters a value is journaled for Undo and Redo; Save writes one
// "key=value" line per setting in key order and Load reads such text back, counting the lines it could not apply. NOTE: the gated Model below is a copy of the Model class of model_settings_table.h; the table's own Model (its line 269 onward) is unused here and outside the claim.

#include <cstddef>
#include <cstdlib>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/model_settings_table.h"

namespace dino8::kernel::designlimitsettings {

namespace ms = dino8::kernel::modelsettings;

using ms::Kind;
using ms::Spec;

// The declared settings (Dino 8's own names, words, ranges and defaults).
inline std::vector<Spec> BuildRegistry() {
  return {
      ms::MkWhole("costview.seeded_rank_max", 3, 1, 100),
      ms::MkWhole("drawing.refresh_return_ms", 1000, 1, 60000),
      ms::MkWhole("orbit.dense_mesh_fps", 60, 1, 240),
      ms::MkWhole("recovery.lost_seconds_max", 60, 0, 3600),
      ms::MkWhole("sheetset.generate_seconds", 60, 1, 3600),
      ms::MkReal("sheetlink.update_seconds", 2.0, 0.0, 60.0, true),
      ms::MkWhole("renewal.in_term_increase_max", 0, 0, 100),
      ms::MkWhole("licence.modules_min", 3, 1, 50),
      ms::MkWhole("edition.install_minutes", 5, 1, 120),
      ms::MkWhole("extension.idle_flag_months", 12, 1, 120),
      ms::MkReal("extension.isolate_seconds", 1.0, 0.0, 60.0, true),
      ms::MkWhole("update.rollback_seconds", 10, 1, 600),
      ms::MkWhole("repair.valid_percent_min", 95, 0, 100),
      ms::MkWhole("mac.frame_gap_percent", 15, 0, 100),
      ms::MkWhole("release.frame_drop_percent", 5, 0, 100),
      ms::MkReal("graphics.image_diff_percent", 1.0, 0.0, 100.0, true),
      ms::MkWhole("request.status_days", 14, 1, 365),
      ms::MkReal("scan.georef_tolerance_cm", 1.0, 0.0, 1000.0, true),
      ms::MkReal("dwg.spline_deviation_mm", 0.01, 0.0, 10.0, true),
      ms::MkReal("texture.density_deviation_percent", 5.0, 0.0, 100.0, true),
      ms::MkReal("print.pixel_diff_percent", 0.1, 0.0, 100.0, true),
      ms::MkWhole("support.first_reply_days", 1, 1, 30),
      ms::MkReal("terrain.height_error_m", 1.0, 0.0, 1000.0, true),
      ms::MkWhole("collab.propagation_ms", 500, 1, 60000),
      ms::MkWhole("bundle.install_seconds", 60, 1, 3600),
      ms::MkReal("schedule.refresh_seconds", 1.0, 0.0, 60.0, true),
      ms::MkReal("curve.deviation_mm", 0.001, 0.0, 1.0, true),
      ms::MkWhole("symbol.update_ms", 500, 1, 60000),
      ms::MkReal("step.surface_deviation_mm", 0.01, 0.0, 10.0, true),
      ms::MkWhole("novice.first_task_minutes", 15, 1, 240),
      ms::MkWhole("dialog.block_ms", 250, 1, 10000),
      ms::MkReal("frame.budget_ms", 16.7, 1.0, 100.0, false),
      ms::MkWhole("workspace.switch_ms", 500, 1, 60000),
      ms::MkWhole("sheet.text_edit_ms", 50, 1, 10000),
      ms::MkReal("origin.relative_error", 1e-09, 0.0, 1.0, true),
      ms::MkWhole("hatch.boundary_seconds", 1, 1, 60),
      ms::MkWhole("publish.sheetset_minutes", 5, 1, 240),
      ms::MkReal("font.pixel_diff_percent", 0.1, 0.0, 100.0, true),
      ms::MkWhole("pdf.editable_text_percent", 98, 0, 100),
      ms::MkReal("pdf.lineweight_mm", 0.02, 0.0, 1.0, true),
      ms::MkReal("boolean.success_percent", 99.9, 0.0, 100.0, false),
      ms::MkReal("section.slice_tolerance", 0.001, 0.0, 1.0, true),
      ms::MkWhole("help.load_ms", 500, 1, 60000),
      ms::MkReal("parallel.speedup_min", 6.0, 1.0, 64.0, false),
      ms::MkWhole("gpu.frame_ms", 8, 1, 100),
      ms::MkWhole("alias.apply_seconds", 1, 1, 60),
      ms::MkWhole("dpi.relayout_ms", 200, 1, 10000),
      ms::MkWhole("start.cold_seconds", 3, 1, 120),
      ms::MkWhole("licence.offline_years", 10, 1, 100),
      ms::MkWhole("navigation.input_latency_ms", 50, 1, 1000),
      ms::MkWhole("progress.min_operation_seconds", 1, 1, 3600),
      ms::MkWhole("autosave.intact_generations_min", 3, 1, 50),
      ms::MkWhole("autosave.kept_generations", 5, 1, 100),
      ms::MkChoice("attribute.transfer_interpolation", {"nearest", "linear", "cubic", "smooth"}, "linear"),
      ms::MkChoice("resample.interpolation", {"nearest", "linear", "cubic", "smooth"}, "linear"),
      ms::MkChoice("palette.vision_mode", {"standard", "protanopia", "deuteranopia", "tritanopia"}, "standard"),
      ms::MkSwitch("icons.category_colour", false),
      ms::MkSwitch("selection.through_solids", false),
      ms::MkChoice("navigation.preset", {"native", "cad", "dcc"}, "native"),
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

}  // namespace dino8::kernel::designlimitsettings
