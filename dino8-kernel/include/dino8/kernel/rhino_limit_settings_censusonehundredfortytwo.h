#pragma once

// Typed settings of the measurable limit, default and mode rows of one program's pain, requirement and interface groups (times, frame rates,
// tolerances in millimetres and percent, counts, sizes, percentages, modes chosen from word lists and switches)
// (header only, namespace dino8::kernel::rhinolimitsettings). The setting kinds, their text rules (Spec, Canonical) come from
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

namespace dino8::kernel::rhinolimitsettings {

namespace ms = dino8::kernel::modelsettings;

using ms::Kind;
using ms::Spec;

// The declared settings (Dino 8's own names, words, ranges and defaults).
inline std::vector<Spec> BuildRegistry() {
  return {
      ms::MkReal("release.crash_rate_rise_percent", 0, 0, 100, false),
      ms::MkReal("release.slowdown_percent", 0, 0, 100, false),
      ms::MkWhole("render.refine_interval_ms", 250, 10, 10000),
      ms::MkWhole("drawing.view_update_seconds", 5, 1, 600),
      ms::MkChoice("reference.load_mode", {"eager", "lazy"}, "lazy"),
      ms::MkReal("tolerance.working_mm", 0.001, 0, 1000, true),
      ms::MkReal("offset.distance_error_mm", 0.0001, 0, 1, true),
      ms::MkChoice("loft.seam_alignment", {"automatic", "manual", "off"}, "automatic"),
      ms::MkWhole("subd.crease_levels", 3, 1, 10),
      ms::MkWhole("remesh.keep_detail_percent", 50, 0, 100),
      ms::MkChoice("pdf.font_embedding", {"subset", "full", "none"}, "subset"),
      ms::MkChoice("text.shaping_mode", {"simple", "complex"}, "complex"),
      ms::MkChoice("layerstate.restore_mode", {"exact", "visibility"}, "exact"),
      ms::MkSwitch("undo.include_selection", true),
      ms::MkSwitch("undo.journal_append_only", true),
      ms::MkSwitch("selection.visible_only", false),
      ms::MkChoice("gumball.invalid_edit_policy", {"refuse", "repair", "warn"}, "refuse"),
      ms::MkWhole("interface.icon_size_px", 24, 12, 64),
      ms::MkWhole("workspace.package_version", 1, 1, 20),
      ms::MkWhole("display.scale_percent", 100, 50, 400),
      ms::MkWhole("icon.render_dpi", 96, 72, 600),
      ms::MkChoice("layout.platform_style", {"native", "classic", "unified"}, "native"),
      ms::MkSwitch("panels.group_floating", true),
      ms::MkChoice("onboarding.hint_level", {"off", "contextual", "guided"}, "contextual"),
      ms::MkSwitch("command.browser_preview", true),
      ms::MkChoice("aids.status_strip", {"hidden", "plain", "detailed"}, "plain"),
      ms::MkChoice("units.default_system", {"metric", "imperial"}, "metric"),
      ms::MkChoice("pricing.tier", {"maker", "standard", "pro"}, "standard"),
      ms::MkChoice("licence.discovery_method", {"dns", "url", "broadcast"}, "dns"),
      ms::MkWhole("licence.offline_days", 30, 0, 365),
      ms::MkWhole("preview.removal_notice_days", 90, 0, 730),
      ms::MkChoice("ifc.schema", {"ifc2x3", "ifc4", "ifc4x3"}, "ifc4"),
      ms::MkSwitch("exchange.keep_identity", true),
      ms::MkWhole("file.save_down_versions", 2, 1, 10),
      ms::MkChoice("install.update_channel", {"stable", "preview", "frozen"}, "stable"),
      ms::MkSwitch("reference.pin_version", true),
      ms::MkChoice("block.nesting_mode", {"flatten", "instance", "automatic"}, "automatic"),
      ms::MkWhole("retopo.guide_curves_max", 16, 0, 256),
      ms::MkWhole("uv.pack_margin_px", 4, 0, 64),
      ms::MkWhole("render.max_bounces", 8, 1, 64),
      ms::MkSwitch("render.sun_sky_enabled", true),
      ms::MkChoice("featuretree.rebuild_mode", {"anywhere", "forward"}, "anywhere"),
      ms::MkChoice("view.override_scope", {"view", "detail", "layout"}, "view"),
      ms::MkReal("sheetmetal.bend_factor_percent", 44, 0, 100, false),
      ms::MkWhole("gdt.datum_count_max", 3, 1, 8),
      ms::MkSwitch("accessibility.high_contrast", false),
      ms::MkReal("scan.feature_angle_degrees", 30, 0, 90, true),
      ms::MkWhole("snap.active_max", 1, 1, 8),
      ms::MkChoice("navigation.scheme", {"classic", "modern", "turntable"}, "modern"),
      ms::MkChoice("display.shadow_quality", {"low", "medium", "high"}, "medium"),
      ms::MkReal("headset.drift_mm", 1, 0, 100, true),
      ms::MkWhole("save.recovery_interval_seconds", 60, 5, 3600),
      ms::MkWhole("update.staged_percent", 10, 1, 100),
      ms::MkWhole("origin.rebase_distance_m", 10000, 1, 1000000),
      ms::MkChoice("purchase.term", {"perpetual", "annual", "short"}, "perpetual"),
      ms::MkWhole("roadmap.release_interval_days", 30, 7, 365),
      ms::MkChoice("layout.preset", {"default", "classic", "compact"}, "default"),
      ms::MkWhole("pointcloud.density_percent", 100, 1, 100),
      ms::MkChoice("fillet.kind", {"constant", "variable", "setback", "corner"}, "constant"),
      ms::MkChoice("trim.mode", {"normal", "view", "planar"}, "normal"),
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

}  // namespace dino8::kernel::rhinolimitsettings
