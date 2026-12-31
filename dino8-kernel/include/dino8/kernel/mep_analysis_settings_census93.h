#pragma once

// Typed settings of the mechanical, piping, electrical and structural analysis options (load combinations, analytical model options, boundary supports, duct, pipe, cable tray and conduit sizing options, analysis display options)
// (header only, namespace dino8::kernel::mepanalysissettings). The setting kinds, their text rules (Spec, Canonical) come from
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

namespace dino8::kernel::mepanalysissettings {

namespace ms = dino8::kernel::modelsettings;

using ms::Kind;
using ms::Spec;

// The declared settings (Dino 8's own names, words, ranges and defaults).
inline std::vector<Spec> BuildRegistry() {
  return {
      ms::MkChoice("boundary.point_support", {"fixed", "pinned", "roller", "free"}, "fixed"),
      ms::MkChoice("boundary.line_support", {"fixed", "pinned", "roller", "spring"}, "pinned"),
      ms::MkChoice("boundary.area_support", {"rigid", "elastic", "free"}, "rigid"),
      ms::MkChoice("loadcombo.usage", {"steel", "concrete", "timber", "masonry", "general"}, "general"),
      ms::MkChoice("loadcombo.state", {"strength", "serviceability"}, "strength"),
      ms::MkChoice("loadcombo.type", {"combination", "envelope"}, "combination"),
      ms::MkSwitch("analytical.model_enabled", true),
      ms::MkReal("analytical.generation_tolerance_mm", 1, 0.1, 500, false),
      ms::MkReal("analytical.opening_min_area_m2", 0.01, 0, 1000, true),
      ms::MkReal("analytical.node_merge_distance_mm", 10, 0.1, 5000, false),
      ms::MkWhole("analytical.surface_mesh_size_mm", 500, 10, 10000),
      ms::MkChoice("analytical.alignment_method", {"auto_detect", "projection", "centre_line", "manual"}, "auto_detect"),
      ms::MkSwitch("analytical.check_supports", true),
      ms::MkSwitch("analytical.consistency_checks", true),
      ms::MkSwitch("analytical.categories_visible", true),
      ms::MkSwitch("analytical.adjust_to_supports", false),
      ms::MkChoice("structural.role", {"beam", "column", "brace", "footing", "slab", "wall", "other"}, "other"),
      ms::MkChoice("structural.material_kind", {"steel", "concrete", "timber", "aluminium", "precast", "other"}, "concrete"),
      ms::MkChoice("loadusage.kind", {"design", "service", "fire", "seismic", "wind"}, "design"),
      ms::MkChoice("structural.section_shape", {"i_shape", "channel", "angle", "tee", "rectangular_tube", "round_tube", "rectangle", "circle"}, "i_shape"),
      ms::MkChoice("electrical.system_type", {"power_balanced", "power_unbalanced", "data", "telephone", "security", "fire_alarm", "nurse_call", "controls"}, "power_balanced"),
      ms::MkChoice("connector.type", {"end", "curve", "tap", "fixed_point", "logical"}, "end"),
      ms::MkChoice("connector.domain", {"hvac", "piping", "electrical", "cable_tray", "conduit"}, "hvac"),
      ms::MkChoice("connector.flow_direction", {"in", "out", "bidirectional"}, "bidirectional"),
      ms::MkReal("analysisdisplay.surface_opacity", 1, 0, 1, false),
      ms::MkWhole("analysisdisplay.marker_size", 6, 1, 100),
      ms::MkReal("analysisdisplay.vector_scale", 1, 0, 100, true),
      ms::MkReal("analysisdisplay.deformed_scale", 1, 0, 1000, true),
      ms::MkChoice("analysisdisplay.legend_position", {"right", "left", "top", "bottom"}, "right"),
      ms::MkWhole("analysisdisplay.colour_steps", 10, 2, 64),
      ms::MkWhole("route.search_distance_mm", 20000, 100, 1000000),
      ms::MkChoice("spatial.boundary_location", {"finish", "centre", "core_centre", "core_finish"}, "centre"),
      ms::MkWhole("duct.size_increment_mm", 5, 1, 100),
      ms::MkChoice("duct.type_shape", {"rectangular", "round", "oval"}, "rectangular"),
      ms::MkWhole("routing.preferred_elbow_angle", 45, 1, 90),
      ms::MkReal("pipe.min_slope_percent", 1, 0, 100, false),
      ms::MkChoice("pipe.type_material", {"steel", "copper", "pvc", "pex", "cast_iron"}, "copper"),
      ms::MkWhole("cabletray.fitting_radius_mm", 150, 10, 2000),
      ms::MkReal("conduit.bend_radius_factor", 6, 1, 50, false),
      ms::MkWhole("conduit.default_size_mm", 20, 6, 200),
      ms::MkWhole("voltage.nominal_v", 230, 1, 100000),
      ms::MkChoice("distribution.phases", {"single_phase", "three_phase"}, "three_phase"),
      ms::MkReal("duct.rect_max_aspect_ratio", 4, 1, 20, false),
      ms::MkWhole("duct.round_max_diameter_mm", 1500, 50, 5000),
      ms::MkReal("mechanical.rise_drop_symbol_mm", 3, 0.5, 50, false),
      ms::MkReal("duct.max_velocity_mps", 8, 0.1, 50, false),
      ms::MkWhole("pipe.vent_min_diameter_mm", 32, 10, 300),
      ms::MkSwitch("cabletray.auto_fittings", true),
      ms::MkSwitch("conduit.auto_fittings", true),
      ms::MkChoice("piping.system_kind", {"domestic_hot", "domestic_cold", "sanitary", "vent", "hydronic_supply", "hydronic_return", "fire_wet", "fire_dry", "other"}, "other"),
      ms::MkChoice("cabletray.type_shape", {"ladder", "channel", "solid", "wire_mesh"}, "ladder"),
      ms::MkChoice("conduit.type_material", {"emt", "rigid", "flexible", "pvc"}, "emt"),
      ms::MkChoice("wire.insulation", {"thhn", "xhhw", "tw", "bare"}, "thhn"),
      ms::MkReal("zone.cooling_setpoint_c", 24, 10, 40, false),
      ms::MkReal("space.area_per_person_m2", 10, 0.5, 100, false),
      ms::MkSwitch("space.separator_visible", true),
      ms::MkSwitch("space.tag_show_area", true),
      ms::MkWhole("flexduct.max_length_mm", 1800, 100, 20000),
      ms::MkSwitch("mep.disconnects_visible", false),
      ms::MkChoice("duct.tag_content", {"size", "system", "both"}, "size"),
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

}  // namespace dino8::kernel::mepanalysissettings
