#pragma once

// Typed settings of the analysis, report and schedule output rows of two building-design programs (report periods and formats, area
// measures, sampling counts, thresholds, units, render and schedule output choices)
// (header only, namespace dino8::kernel::analysisreportsettings). The setting kinds, their text rules (Spec, Canonical) come from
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

namespace dino8::kernel::analysisreportsettings {

namespace ms = dino8::kernel::modelsettings;

using ms::Kind;
using ms::Spec;

// The declared settings (Dino 8's own names, words, ranges and defaults).
inline std::vector<Spec> BuildRegistry() {
  return {
      ms::MkChoice("energy_report.balance_period", {"weekly", "monthly"}, "monthly"),
      ms::MkReal("daylight_factor.grid_spacing_m", 0.5, 0.0, 100.0, true),
      ms::MkChoice("zone_area.measure", {"measured", "net", "calculated"}, "net"),
      ms::MkChoice("terrain_import.placement", {"file_coordinates", "click_point"}, "file_coordinates"),
      ms::MkChoice("ground_contact.mode", {"grade_offset", "mesh"}, "grade_offset"),
      ms::MkWhole("life_cycle_indicator.decimals", 3, 0, 8),
      ms::MkChoice("mesh_creation.shape", {"polygonal", "rectangular", "regular_sloped"}, "polygonal"),
      ms::MkReal("collision_check.volume_tolerance", 0.0, 0.0, 1000000.0, false),
      ms::MkReal("opening_frame.psi_value", 0.05, 0.0, 10.0, false),
      ms::MkWhole("embodied_carbon.decimals", 2, 0, 6),
      ms::MkSwitch("collision_material.participates", true),
      ms::MkReal("stair_headroom.clearance_m", 2.1, 0.0, 10.0, true),
      ms::MkText("phpp_export.template_name", "Template", 64, false),
      ms::MkChoice("system_configuration.kind", {"heating", "cooling", "ventilation"}, "heating"),
      ms::MkChoice("mesh_excavation.fit_mode", {"ridge_preserving", "plain"}, "ridge_preserving"),
      ms::MkChoice("support.coordinate_system", {"global", "element_local"}, "global"),
      ms::MkChoice("saf_export.scope", {"whole_project", "visible", "selection"}, "whole_project"),
      ms::MkText("thermal_block.name", "Block", 64, false),
      ms::MkChoice("finish_takeoff.scheme", {"all_finishes", "by_element"}, "all_finishes"),
      ms::MkChoice("schedule_save.format", {"tabbed_text", "dwf", "xls", "pdf", "doc"}, "tabbed_text"),
      ms::MkColour("schedule_format.stripe_colour", "#F0F0F0"),
      ms::MkSwitch("component_schedule.keep_components_together", false),
      ms::MkSwitch("object_schedule.merge_identical", true),
      ms::MkText("schedule_filter.property", "Name", 64, false),
      ms::MkChoice("door_window_schedule.size_basis", {"nominal", "leaf", "egress", "frame"}, "nominal"),
      ms::MkChoice("schedule_preview.kind", {"plan_2d", "model_3d"}, "plan_2d"),
      ms::MkChoice("render.quality", {"draft", "normal", "high"}, "normal"),
      ms::MkWhole("gi.sample_count", 64, 1, 100000),
      ms::MkChoice("render_environment.kind", {"physical_sky", "hdri"}, "physical_sky"),
      ms::MkChoice("light.intensity_unit", {"relative", "candela", "lumen"}, "relative"),
      ms::MkChoice("render_marquee.mode", {"crop", "region_rerender"}, "crop"),
      ms::MkSwitch("render.alpha_channel", false),
      ms::MkWhole("camera.iso", 100, 50, 102400),
      ms::MkWhole("sun_study.interval_minutes", 60, 1, 1440),
      ms::MkSwitch("physical_renderer.enabled", false),
      ms::MkChoice("energy_report_pdf.page_size", {"a4", "a3", "letter"}, "a4"),
      ms::MkChoice("clash_report.min_severity", {"low", "medium", "high"}, "low"),
      ms::MkChoice("gbxml_export.length_unit", {"metre", "foot"}, "metre"),
      ms::MkChoice("bimx_measurement.unit_system", {"metric", "imperial"}, "metric"),
      ms::MkText("dimension_text_override.text", "", 64, true),
      ms::MkChoice("zone_boundary.element_effect", {"bounds", "reduces_area", "subtracts", "none"}, "bounds"),
      ms::MkSwitch("zone_edge_offset.keep_area", true),
      ms::MkSwitch("zone_crop.ignore_roof_holes", false),
      ms::MkWhole("project_units.area_decimals", 2, 0, 8),
      ms::MkWhole("calculation_units.length_decimals", 3, 0, 8),
      ms::MkReal("project_location.latitude", 0.0, -90.0, 90.0, false),
      ms::MkChoice("component_quantity.volume_kind", {"net", "gross", "conditional"}, "net"),
      ms::MkChoice("print.colour_mode", {"colour", "grayscale", "black_and_white"}, "colour"),
      ms::MkReal("heatmap_rule.area_threshold", 20.0, 0.0, 1000000.0, false),
      ms::MkReal("plan_view.cut_plane_height_m", 1.0, 0.0, 20.0, true),
      ms::MkReal("mep_collision.volume_tolerance", 0.0, 0.0, 1000000.0, false),
      ms::MkChoice("energy_export.format", {"ifc_zone_boundaries", "excel_table"}, "ifc_zone_boundaries"),
      ms::MkSwitch("option_set_property.allow_multiple", false),
      ms::MkChoice("renovation.default_status", {"existing", "new", "to_be_demolished"}, "new"),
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

}  // namespace dino8::kernel::analysisreportsettings
