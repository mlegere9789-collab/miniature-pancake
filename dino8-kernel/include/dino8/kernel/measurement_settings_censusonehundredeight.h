#pragma once

// Typed settings of the measurement-parameter rows (lengths, distances, angles, offsets, scale factors, unit words and decimal counts of many programs)
// (header only, namespace dino8::kernel::measurementsettings). The setting kinds, their text rules (Spec, Canonical) come from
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

namespace dino8::kernel::measurementsettings {

namespace ms = dino8::kernel::modelsettings;

using ms::Kind;
using ms::Spec;

// The declared settings (Dino 8's own names, words, ranges and defaults).
inline std::vector<Spec> BuildRegistry() {
  return {
      ms::MkWhole("screen.region_scale_percent", 100, 10, 400),
      ms::MkWhole("wm.redraw_timer_iterations", 10, 1, 10000),
      ms::MkReal("gpencil.length_change", 0, -1000, 1000, false),
      ms::MkReal("gpencil.weight_angle_deg", 90, 0, 180, false),
      ms::MkReal("gpencil.weight_proximity_distance", 1, 0, 1000000, true),
      ms::MkChoice("measure.unit_system", {"none", "metric", "imperial"}, "metric"),
      ms::MkReal("edge_slide.offset_factor", 0, -1, 1, false),
      ms::MkReal("curve.point_radius", 1, 0, 1000000, false),
      ms::MkWhole("gpencil.brush_thickness_px", 10, 1, 500),
      ms::MkReal("hair.length_scale", 1, 0, 10, true),
      ms::MkReal("particle.hair_length_scale", 1, 0, 10, true),
      ms::MkReal("mask.feather_scale", 1, 0, 100, false),
      ms::MkReal("viewport.clip_near_distance", 0.01, 0, 1000000, true),
      ms::MkWhole("proportional.projected_radius_px", 100, 1, 10000),
      ms::MkReal("sculpt.view_normal_limit_deg", 90, 0, 180, false),
      ms::MkWhole("sculpt.stroke_spacing_percent", 10, 1, 1000),
      ms::MkReal("sculpt.normal_radius", 0.5, 0, 1, false),
      ms::MkReal("sculpt.plane_offset", 0, -2, 2, false),
      ms::MkReal("sculpt.plane_trim_distance", 0.5, 0, 1, true),
      ms::MkReal("sculpt.sharp_angle_deg", 30, 0, 180, false),
      ms::MkWhole("sculpt.brush_spacing_percent", 10, 1, 1000),
      ms::MkReal("sculpt.plane_angle_deg", 0, 0, 180, false),
      ms::MkReal("sculpt.elastic_volume_keep", 0.4, 0, 1, false),
      ms::MkReal("texpaint.normal_angle_limit_deg", 80, 0, 90, false),
      ms::MkReal("node.auto_offset_margin", 20, 0, 1000, false),
      ms::MkWhole("gpencil.applied_thickness_px", 3, 1, 1000),
      ms::MkReal("gpencil.merge_distance", 0.001, 0, 1000, false),
      ms::MkReal("brep.edge_length_min", 0, 0, 1000000000, false),
      ms::MkReal("kangaroo.angle_goal_deg", 90, 0, 360, false),
      ms::MkReal("kangaroo.length_goal_strength", 1, 0, 1000000, true),
      ms::MkReal("kangaroo.hinge_fold_deg", 0, -180, 180, false),
      ms::MkReal("honeybee.aperture_ratio", 0.4, 0.01, 0.99, false),
      ms::MkChoice("drawing.insert_units", {"unitless", "millimeters", "centimeters", "meters", "inches", "feet"}, "unitless"),
      ms::MkReal("mtext.oblique_angle_deg", 0, -85, 85, false),
      ms::MkChoice("status.units_display", {"decimal", "architectural", "engineering", "fractional"}, "decimal"),
      ms::MkWhole("status.viewport_scale_denominator", 1, 1, 1000000),
      ms::MkReal("grip.scale_factor", 2, 0, 1000, true),
      ms::MkChoice("area.boundary_location", {"finish", "centre", "core"}, "finish"),
      ms::MkReal("wall.base_offset_mm", 0, -1000000, 1000000, false),
      ms::MkReal("wall.top_offset_mm", 0, -1000000, 1000000, false),
      ms::MkReal("stair.nosing_length_mm", 25, 0, 1000, false),
      ms::MkReal("framing.start_cutback_mm", 0, 0, 10000, false),
      ms::MkReal("framing.end_cutback_mm", 0, 0, 10000, false),
      ms::MkReal("foundation.eccentricity_mm", 0, -10000, 10000, false),
      ms::MkReal("rebar.cover_mm", 25, 0, 500, true),
      ms::MkReal("detail.repeat_spacing_mm", 100, 0, 1000000, true),
      ms::MkSwitch("measure.show_total_length", false),
      ms::MkReal("view.depth_cue_fade_distance_mm", 10000, 0, 1000000000, true),
      ms::MkReal("view.far_clip_offset_mm", 0, -1000000, 1000000, false),
      ms::MkChoice("unit.convert_target", {"mm", "cm", "m", "in", "ft"}, "m"),
      ms::MkReal("offset.last_distance_mm", 100, 0, 1000000, true),
      ms::MkReal("camera.field_of_view_deg", 35, 1, 120, false),
      ms::MkWhole("entity_info.area_decimals", 2, 0, 8),
      ms::MkWhole("entity_info.volume_decimals", 3, 0, 8),
      ms::MkChoice("dimension.endpoint_style", {"none", "open", "filled", "dot", "slash"}, "open"),
      ms::MkReal("dimstyle.text_height", 1, 0, 1000000, true),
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

}  // namespace dino8::kernel::measurementsettings
