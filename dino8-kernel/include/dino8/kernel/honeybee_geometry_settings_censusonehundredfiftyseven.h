#pragma once

// Typed settings of the parameter rows of the Honeybee, curve and surface groups of one visual-programming program (angles, distances in model
// units, fractions, counts, resolutions, modes chosen from word lists and switches)
// (header only, namespace dino8::kernel::honeybeegeometrysettings). The setting kinds, their text rules (Spec, Canonical) come from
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

namespace dino8::kernel::honeybeegeometrysettings {

namespace ms = dino8::kernel::modelsettings;

using ms::Kind;
using ms::Spec;

// The declared settings (Dino 8's own names, words, ranges and defaults).
inline std::vector<Spec> BuildRegistry() {
  return {
      ms::MkReal("hbee.room.roof_angle_degrees", 60.0, 0.0, 90.0, false),
      ms::MkChoice("hbee.adjacency.treatment", {"plain", "adiabatic", "airboundary"}, "plain"),
      ms::MkWhole("hbee.intersect.processors", 1, 1, 256),
      ms::MkReal("hbee.solid.mesh_tolerance_units", 0.01, 0.0, 10.0, true),
      ms::MkReal("hbee.window.sill_height_units", 0.8, 0.0, 10.0, false),
      ms::MkWhole("hbee.louver.count", 1, 1, 100),
      ms::MkReal("hbee.zoning.core_offset_units", 4.0, 0.0, 100.0, true),
      ms::MkWhole("hbee.json.indent_spaces", 2, 0, 16),
      ms::MkWhole("hbee.recipe.worker_cpus", 2, 1, 512),
      ms::MkReal("hbee.grid.floor_size_units", 1.0, 0.0, 100.0, true),
      ms::MkReal("hbee.grid.exterior_offset_units", 0.1, 0.0, 10.0, false),
      ms::MkChoice("hbee.view.projection", {"perspective", "fisheye", "parallel", "panorama"}, "perspective"),
      ms::MkReal("hbee.opaque.reflectance", 0.5, 0.0, 1.0, false),
      ms::MkReal("hbee.glass.transmittance", 0.6, 0.0, 1.0, false),
      ms::MkChoice("hbee.bsdf.kind", {"bsdf", "absdf"}, "bsdf"),
      ms::MkChoice("hbee.sky.cie_type", {"sunny", "intermediate", "cloudy", "uniform"}, "sunny"),
      ms::MkWhole("hbee.weather.timesteps_per_hour", 1, 1, 60),
      ms::MkReal("hbee.luminaire.loss_factor", 1.0, 0.0, 1.0, true),
      ms::MkChoice("hbee.study.quantity", {"illuminance", "irradiance", "luminance", "radiance"}, "illuminance"),
      ms::MkWhole("hbee.render.resolution_px", 512, 16, 8192),
      ms::MkReal("hbee.glare.threshold", 0.4, 0.0, 1.0, true),
      ms::MkChoice("hbee.skyview.overcast", {"uniform", "cloudy"}, "uniform"),
      ms::MkChoice("hbee.params.detail_level", {"low", "medium", "high"}, "medium"),
      ms::MkWhole("hbee.falsecolor.segments", 10, 2, 100),
      ms::MkReal("hbee.setpoint.cutout_difference", 0.0, 0.0, 20.0, false),
      ms::MkReal("hbee.idealair.heating_supply_temperature", 50.0, 30.0, 100.0, false),
      ms::MkReal("hbee.hvac.heat_recovery_effectiveness", 0.7, 0.0, 1.0, false),
      ms::MkReal("hbee.hotwater.heater_efficiency", 0.8, 0.0, 1.0, true),
      ms::MkWhole("hbee.sim.timesteps_per_hour", 6, 1, 60),
      ms::MkChoice("hbee.intensity.units", {"si", "ip"}, "si"),
      ms::MkReal("hbee.aperture.ratio", 0.4, 0.0, 1.0, true),
      ms::MkReal("hbee.modifier.specularity", 0.0, 0.0, 1.0, false),
      ms::MkReal("hbee.clearsky.clearness", 1.0, 0.0, 2.0, true),
      ms::MkReal("hbee.sky.uniform_lux", 10000.0, 0.0, 200000.0, true),
      ms::MkWhole("hbee.radial.directions", 8, 1, 64),
      ms::MkChoice("hbee.glare.index", {"dgp", "dgi", "ugr", "vcp", "cgi", "udp"}, "dgp"),
      ms::MkChoice("hbee.stats.statistic", {"peak", "sum", "average", "median", "minimum", "maximum", "cumulative"}, "average"),
      ms::MkWhole("hbee.states.count", 2, 2, 16),
      ms::MkReal("hbee.vent.discharge_coefficient", 0.6, 0.0, 1.0, true),
      ms::MkReal("hbee.pv.inverter_efficiency", 0.96, 0.0, 1.0, true),
      ms::MkChoice("hbee.designday.source", {"ddy", "epw"}, "ddy"),
      ms::MkReal("hbee.load.radiant_fraction", 0.3, 0.0, 1.0, false),
      ms::MkChoice("hbee.output.frequency", {"timestep", "hourly", "daily", "monthly", "annual"}, "hourly"),
      ms::MkWhole("gh.curve.derivative_count", 1, 1, 8),
      ms::MkWhole("gh.curve.frames_count", 10, 1, 10000),
      ms::MkWhole("gh.curve.polygon_sides", 5, 3, 1000),
      ms::MkWhole("gh.curve.interpolate_degree", 3, 1, 11),
      ms::MkReal("gh.curve.catenary_length_units", 10.0, 0.0, 100000.0, true),
      ms::MkReal("gh.curve.blend_bulge", 0.5, 0.0, 1.0, false),
      ms::MkSwitch("gh.curve.polyarc_closed", false),
      ms::MkReal("gh.curve.offset_distance_units", 1.0, 0.0, 100000.0, true),
      ms::MkReal("gh.curve.reduce_tolerance_units", 0.01, 0.0, 1.0, true),
      ms::MkReal("gh.curve.fillet_distance_units", 1.0, 0.0, 100000.0, true),
      ms::MkReal("gh.surface.fit_loft_tolerance_units", 0.01, 0.0, 1.0, true),
      ms::MkChoice("gh.surface.loft_style", {"normal", "loose", "tight", "straight", "uniform"}, "normal"),
      ms::MkWhole("gh.surface.sphere_subdivisions", 2, 1, 16),
      ms::MkReal("gh.surface.fillet_radius_units", 1.0, 0.0, 100000.0, true),
      ms::MkReal("gh.surface.linearity_tolerance_units", 0.001, 0.0, 1.0, true),
      ms::MkReal("gh.surface.loose_offset_units", 1.0, 0.0, 100000.0, true),
      ms::MkWhole("gh.surface.frame_count_u", 10, 1, 1000),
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

}  // namespace dino8::kernel::honeybeegeometrysettings
