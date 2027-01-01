#pragma once

// Typed settings of the workflow, interface, performance and sheet-editing rows of the SketchUp parity groups (frame-rate and thread
// counts, limits, tolerances, view and theme words, switches and lengths)
// (header only, namespace dino8::kernel::sketchupworkflowsettings). The setting kinds, their text rules (Spec, Canonical) come from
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

namespace dino8::kernel::sketchupworkflowsettings {

namespace ms = dino8::kernel::modelsettings;

using ms::Kind;
using ms::Spec;

// The declared settings (Dino 8's own names, words, ranges and defaults).
inline std::vector<Spec> BuildRegistry() {
  return {
      ms::MkWhole("instancing.gpu_threshold_count", 1000, 2, 1000000),
      ms::MkWhole("compute.worker_threads", 4, 1, 256),
      ms::MkWhole("import_budget.max_triangles", 500000, 1000, 100000000),
      ms::MkWhole("frame_rate.target_fps", 30, 5, 240),
      ms::MkSwitch("save.purge_unused", true),
      ms::MkWhole("video_export.parallel_frames", 4, 1, 64),
      ms::MkWhole("defect.fix_within_releases", 2, 1, 10),
      ms::MkReal("boolean.relative_tolerance_ppm", 1.0, 0.0, 1000.0, true),
      ms::MkReal("repair.volume_check_percent", 0.1, 0.0, 100.0, false),
      ms::MkWhole("sync.block_size_kib", 256, 4, 65536),
      ms::MkSwitch("inspector.explain_visibility", true),
      ms::MkWhole("viewport_dimension.decimals", 2, 0, 8),
      ms::MkReal("section_cut.line_weight_mm", 0.5, 0.0, 5.0, true),
      ms::MkWhole("sheet_export.parallel_sheets", 4, 1, 64),
      ms::MkWhole("interface.scale_percent", 100, 50, 400),
      ms::MkWhole("store_review.decision_days", 3, 1, 30),
      ms::MkChoice("licence.seat_kind", {"floating", "named"}, "floating"),
      ms::MkChoice("viewport.ink_mode", {"colour", "greyscale", "line_only", "custom"}, "colour"),
      ms::MkText("font.missing_replacement", "Sans", 64, false),
      ms::MkText("spelling.language_tag", "en", 35, false),
      ms::MkSwitch("drafting_aids.visible", true),
      ms::MkReal("library_item.real_width_m", 1.0, 0.0, 10000.0, true),
      ms::MkReal("bevel.distance_m", 0.01, 0.0, 1000.0, true),
      ms::MkChoice("animation.easing", {"linear", "ease_in", "ease_out", "ease_in_out"}, "linear"),
      ms::MkReal("sheet_fillet.radius_mm", 5.0, 0.0, 100000.0, true),
      ms::MkReal("paragraph.indent_mm", 0.0, 0.0, 1000.0, false),
      ms::MkChoice("sheet_field.date_format", {"iso", "day_month_year", "month_day_year"}, "iso"),
      ms::MkReal("subdivision.crease_sharpness", 0.0, 0.0, 10.0, false),
      ms::MkChoice("component_browser.search_scope", {"name", "tag", "material", "attribute"}, "name"),
      ms::MkReal("hatch.angle_degrees", 45.0, 0.0, 360.0, false),
      ms::MkSwitch("status_panel.show_utilisation", true),
      ms::MkChoice("dimension.kind", {"linear", "aligned", "angular", "radial", "diameter", "arc_length", "ordinate"}, "linear"),
      ms::MkChoice("selection.nesting_mode", {"top_level", "any_depth"}, "top_level"),
      ms::MkChoice("proxy.detail", {"full", "proxy"}, "full"),
      ms::MkReal("linetype.pattern_scale", 1.0, 0.0, 1000.0, true),
      ms::MkChoice("line_priority.winner", {"object", "tag", "material"}, "object"),
      ms::MkReal("ground_detection.tolerance_m", 0.05, 0.0, 100.0, true),
      ms::MkChoice("weld.result_kind", {"curve", "polyline"}, "curve"),
      ms::MkWhole("toolbar.default_tool_count", 8, 1, 12),
      ms::MkChoice("interface.theme", {"light", "dark"}, "light"),
      ms::MkWhole("hint.repeat_threshold", 3, 2, 10),
      ms::MkChoice("panel.state", {"expanded", "collapsed", "pinned"}, "expanded"),
      ms::MkWhole("palette.max_actions_to_reach", 2, 1, 2),
      ms::MkChoice("icon_set.name", {"outline", "filled", "classic"}, "outline"),
      ms::MkSwitch("classic_layout.enabled", false),
      ms::MkChoice("shortcut.conflict_policy", {"warn", "replace", "refuse"}, "warn"),
      ms::MkSwitch("solid.own_object_default", true),
      ms::MkReal("press_pull.typed_distance_m", 1.0, -10000.0, 10000.0, false),
      ms::MkChoice("workspace.stage", {"simple", "intermediate", "full"}, "simple"),
      ms::MkChoice("navigation.preset", {"native", "orbit_centric", "turntable"}, "native"),
      ms::MkChoice("outliner.filter_kind", {"none", "tag", "material", "type"}, "none"),
      ms::MkSwitch("content_browser.fit_to_scale", true),
      ms::MkWhole("snap.candidate_limit", 5, 1, 20),
      ms::MkSwitch("style.modified_indicator", true),
      ms::MkChoice("locked_tool.display", {"grey_labelled", "grey"}, "grey_labelled"),
      ms::MkChoice("material_browser.view", {"list", "grid"}, "grid"),
      ms::MkSwitch("type_a_value.cue", true),
      ms::MkSwitch("navigation_hint.first_use", true),
      ms::MkChoice("sheet_dimension.unit_basis", {"model", "page"}, "model"),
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

}  // namespace dino8::kernel::sketchupworkflowsettings
