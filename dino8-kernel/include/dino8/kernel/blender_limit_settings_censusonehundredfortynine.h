#pragma once

// Typed settings of the measurable limit, default and mode rows of one program's pain, requirement and interface groups (times, frame rates,
// tolerances in millimetres and percent, counts, sizes, percentages, modes chosen from word lists and switches)
// (header only, namespace dino8::kernel::blenderlimitsettings). The setting kinds, their text rules (Spec, Canonical) come from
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

namespace dino8::kernel::blenderlimitsettings {

namespace ms = dino8::kernel::modelsettings;

using ms::Kind;
using ms::Spec;

// The declared settings (Dino 8's own names, words, ranges and defaults).
inline std::vector<Spec> BuildRegistry() {
  return {
      ms::MkReal("snap.move_error_units", 1e-06, 0.0, 1.0, true),
      ms::MkReal("coordinates.roundtrip_error_m", 1e-09, 0.0, 1.0, true),
      ms::MkReal("sheet.dimension_error_mm", 0.1, 0.0, 10.0, true),
      ms::MkReal("edit.frame_time_ms", 16.7, 1.0, 1000.0, true),
      ms::MkReal("edit.extra_memory_gb", 1.0, 0.0, 256.0, false),
      ms::MkReal("benchmark.regression_percent", 10.0, 0.0, 100.0, false),
      ms::MkReal("platform.spread_percent", 20.0, 0.0, 100.0, false),
      ms::MkWhole("lowspec.min_fps", 30, 1, 240),
      ms::MkWhole("cancel.latency_ms", 500, 1, 60000),
      ms::MkWhole("gpu.device_error_max", 0, 0, 64),
      ms::MkReal("pen.pressure_error_percent", 2.0, 0.0, 100.0, false),
      ms::MkReal("pen.stroke_deviation_px", 0.5, 0.0, 50.0, true),
      ms::MkReal("addon.pass_percent", 95.0, 0.0, 100.0, false),
      ms::MkReal("interchange.transform_error", 0.0001, 0.0, 1.0, true),
      ms::MkReal("normal.error_degrees", 1.0, 0.0, 180.0, false),
      ms::MkReal("override.resync_seconds", 2.0, 0.0, 3600.0, true),
      ms::MkWhole("coedit.propagation_ms", 500, 1, 60000),
      ms::MkWhole("onboarding.success_percent", 90, 0, 100),
      ms::MkWhole("search.find_seconds", 10, 1, 600),
      ms::MkWhole("keymap.coverage_percent", 95, 0, 100),
      ms::MkWhole("node.update_ms", 100, 1, 60000),
      ms::MkReal("node.abort_seconds", 2.0, 0.0, 3600.0, true),
      ms::MkReal("animation.mix_error", 1e-06, 0.0, 1.0, true),
      ms::MkWhole("cloth.sim_fps", 24, 1, 240),
      ms::MkReal("material.furnace_ratio", 1.001, 1.0, 2.0, true),
      ms::MkWhole("uv.pack_efficiency_percent", 90, 0, 100),
      ms::MkReal("text.glyph_error_em", 0.01, 0.0, 1.0, true),
      ms::MkWhole("pointcloud.nav_fps", 30, 1, 240),
      ms::MkReal("snap.position_error_units", 1e-06, 0.0, 1.0, true),
      ms::MkReal("measure.error_units", 1e-06, 0.0, 1.0, true),
      ms::MkReal("import.volume_deviation_percent", 0.01, 0.0, 100.0, true),
      ms::MkReal("export.volume_deviation_percent", 0.01, 0.0, 100.0, true),
      ms::MkReal("sketch.residual", 1e-09, 0.0, 1.0, true),
      ms::MkReal("trim.position_error_units", 1e-06, 0.0, 1.0, true),
      ms::MkWhole("section.update_ms", 100, 1, 60000),
      ms::MkReal("sync.latency_seconds", 2.0, 0.0, 600.0, true),
      ms::MkReal("surface.deviation_mm", 0.01, 0.0, 10.0, true),
      ms::MkWhole("rig.min_fps", 60, 1, 240),
      ms::MkReal("texture.blend_error_percent", 1.0, 0.0, 100.0, false),
      ms::MkWhole("retopo.quad_percent", 90, 0, 100),
      ms::MkReal("uv.distortion_percent", 5.0, 0.0, 100.0, false),
      ms::MkWhole("proxy.scrub_fps", 24, 1, 240),
      ms::MkWhole("multicam.sync_frames", 1, 0, 100),
      ms::MkReal("audio.loudness_error_lu", 0.5, 0.0, 10.0, true),
      ms::MkReal("pointcloud.coordinate_error_mm", 1.0, 0.0, 1000.0, true),
      ms::MkWhole("hair.sim_fps", 24, 1, 240),
      ms::MkReal("hair.density_error_percent", 5.0, 0.0, 100.0, false),
      ms::MkWhole("asset.search_ms", 100, 1, 60000),
      ms::MkReal("loft.error_units", 0.0001, 0.0, 1.0, true),
      ms::MkWhole("layout.actions_per_task", 3, 1, 20),
      ms::MkWhole("pie.action_ms", 400, 50, 5000),
      ms::MkWhole("pie.discovery_percent", 80, 0, 100),
      ms::MkWhole("menu.build_minutes", 2, 1, 60),
      ms::MkWhole("usability.score", 80, 0, 100),
      ms::MkWhole("ui.polish_score", 4, 1, 5),
      ms::MkReal("toolopts.time_delta_percent", 5.0, 0.0, 100.0, false),
      ms::MkWhole("workspace.tabs_max", 8, 1, 64),
      ms::MkWhole("ui.frame_ms_p95", 50, 1, 1000),
      ms::MkWhole("uv.sync_frames", 1, 0, 60),
      ms::MkReal("unwrap.seconds", 2.0, 0.0, 600.0, true),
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

}  // namespace dino8::kernel::blenderlimitsettings
