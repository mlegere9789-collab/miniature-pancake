#pragma once

// Typed render, review and site settings (header only, namespace dino8::kernel::renderreviewoptionsonehundredtwentysix).
// The declaration of one setting (key, kind, default, accepted values) and the reading of typed text come from the typed settings table of
// model_settings_table.h, which this header includes: Spec, the Mk builders and Canonical decide what a text means. This header adds its own
// list of render, review and site settings (switches, choices, numbers), a Store that holds one value per setting
// (Set takes typed text and refuses every text the table refuses with a message naming the setting; each changed value is journaled so Undo and
// Redo walk it; Save writes one "key=value" line per setting in key order; Load reads such text back and counts the lines it cannot apply).

#include <cmath>
#include <cstddef>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/model_settings_table.h"

namespace dino8::kernel::renderreviewoptionsonehundredtwentysix {

namespace ms = dino8::kernel::modelsettings;
using ms::MkChoice;
using ms::MkReal;
using ms::MkSwitch;
using ms::MkText;
using ms::MkWhole;

inline std::vector<ms::Spec> BuildRegistry() {
  return {
      MkSwitch("section.removed_geometry_blocks_light", false),
      MkWhole("licence.offline_grace_days", 30, 1, 365),
      MkWhole("licence.renewal_reminder_days", 14, 1, 90),
      MkWhole("support.first_response_hours", 4, 1, 72),
      MkSwitch("licence.perpetual_option", true),
      MkChoice("lighting.quality_level", {"low", "medium", "high", "converged_reference"}, "medium"),
      MkChoice("render.final_mode", {"live", "progressive_reference"}, "live"),
      MkSwitch("navigation.adaptive_resolution", true),
      MkWhole("memory.video_budget_percent", 80, 10, 100),
      MkWhole("link.update_budget_ms", 500, 1, 999),
      MkChoice("window.layout_mode", {"docked", "floating", "multi_monitor"}, "docked"),
      MkWhole("assets.download_retries", 3, 0, 10),
      MkWhole("share.upload_chunk_kb", 1024, 64, 65536),
      MkSwitch("wind.animate_imported_plants", true),
      MkReal("scatter.max_slope_degrees", 35, 0, 90, false),
      MkReal("light.dim_level", 1, 0, 1, false),
      MkWhole("window.watchdog_seconds", 30, 5, 600),
      MkSwitch("runtime.recover_device_loss", true),
      MkChoice("update.channel", {"stable", "beta", "nightly"}, "stable"),
      MkSwitch("import.optimise_heavy_meshes", true),
      MkSwitch("library.auto_optimise", true),
      MkWhole("traffic.default_volume_per_day", 5000, 0, 1000000),
      MkChoice("wind.comfort_criterion", {"nen_8100", "lawson", "davenport"}, "lawson"),
      MkSwitch("context.flag_estimated_heights", true),
      MkSwitch("terrain.reseat_buildings", true),
      MkWhole("streaming.tile_size_m", 500, 50, 5000),
      MkWhole("memory.limit_mb", 4096, 256, 65536),
      MkSwitch("analysis.progressive_refine", true),
      MkChoice("site.location_overwrite", {"ask", "never", "always"}, "ask"),
      MkSwitch("import.detect_coordinate_system", true),
      MkReal("import.mesh_offset_x_m", 0, -1000000, 1000000, false),
      MkSwitch("measure.snapping", true),
      MkSwitch("panel.fullscreen", false),
      MkSwitch("board.colour_by_function", false),
      MkSwitch("archive.include_history", true),
      MkChoice("download.bundle_mode", {"single", "bundle"}, "bundle"),
      MkSwitch("terrain.keep_absolute_elevation", true),
      MkSwitch("noise.rail_source_enabled", true),
      MkSwitch("collab.show_seat_state_on_invite", true),
  };
}

inline const std::vector<ms::Spec>& Registry() {
  static const std::vector<ms::Spec> r = BuildRegistry();
  return r;
}

inline const ms::Spec* FindSpec(const std::string& key) {
  for (const ms::Spec& s : Registry())
    if (s.key == key) return &s;
  return nullptr;
}

class Store {
 public:
  Store() { Reset(); }

  bool Has(const std::string& key) const { return values_.count(key) != 0; }
  std::string Get(const std::string& key) const {
    auto it = values_.find(key);
    return it == values_.end() ? std::string() : it->second;
  }
  double Number(const std::string& key) const { return std::strtod(Get(key).c_str(), nullptr); }

  // Sets one setting from typed text. Returns false and fills msg when the text is refused (nothing changes).
  bool Set(const std::string& key, const std::string& text, std::string& msg) {
    const ms::Spec* sp = FindSpec(key);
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
      const ms::Spec* sp = FindSpec(ms::TrimBlanks(t.substr(0, eq)));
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
    for (const ms::Spec& s : Registry()) values_[s.key] = s.def;
    journal_.clear();
    cursor_ = 0;
  }
  std::map<std::string, std::string> values_;
  std::vector<Change> journal_;
  size_t cursor_ = 0;
};

}  // namespace dino8::kernel::renderreviewoptionsonehundredtwentysix
