#pragma once

// Typed settings of fifty-eight plug-in component rows (weather and sun analysis, building model, aggregation, panelling, mesh subdivision, solver and
// host pick components, each with the one typed parameter its row text allows: switches, word lists, whole numbers, decimal numbers
// with bounds, a colour and short texts; header only, namespace dino8::kernel::componentparametersettingscensusonehundredforty). The setting kinds and their text rules (Spec, Canonical)
// come from model_settings_table.h; this file declares the settings registry and a Model over it that behaves the same way: Set takes the text a
// person types, checks it against the setting's declared rules, stores the canonical spelling and refuses anything else with a message that
// names the setting, leaving the stored value as it was; every change that alters a value is journaled for Undo and Redo; Save writes one
// "key=value" line per setting in key order and Load reads such text back, counting the lines it could not apply.

#include <cstddef>
#include <cstdlib>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/model_settings_table.h"

namespace dino8::kernel::componentparametersettingscensusonehundredforty {

namespace ms = dino8::kernel::modelsettings;

using ms::Kind;
using ms::Spec;

// The declared settings (Dino 8's own names, words, ranges and defaults).
inline std::vector<Spec> BuildRegistry() {
  return {
      ms::MkWhole("weather_import.header_lines", 8, 0, 100),
      ms::MkReal("weather_download.search_radius", 50, 0, 1000, true),
      ms::MkReal("sun_path.scale", 1, 0, 1000, true),
      ms::MkWhole("wind_rose.direction_bins", 16, 4, 72),
      ms::MkSwitch("monthly_chart.stack_series", false),
      ms::MkColour("hourly_plot.low_colour", "#2040A0"),
      ms::MkReal("psychrometric_chart.pressure", 101.325, 1, 200, false),
      ms::MkWhole("radiation_rose.sector_count", 36, 4, 360),
      ms::MkChoice("sky_matrix.patch_density", {"coarse", "normal", "fine"}, "normal"),
      ms::MkSwitch("cumulative_sky.include_night", false),
      ms::MkReal("incident_radiation.ground_reflectance", 0.2, 0, 1, false),
      ms::MkWhole("direct_sun_hours.timestep", 60, 1, 60),
      ms::MkReal("outdoor_mean_radiant.ground_albedo", 0.25, 0, 1, false),
      ms::MkText("spatial_heatmap.legend_title", "", 40, true),
      ms::MkText("construct_data.unit_label", "unit", 16, false),
      ms::MkSwitch("deconstruct_data.keep_header", true),
      ms::MkText("room_model.name_prefix", "room", 24, false),
      ms::MkChoice("room_face.boundary", {"outdoors", "ground", "adiabatic", "surface"}, "outdoors"),
      ms::MkSwitch("window_opening.operable", false),
      ms::MkSwitch("door_opening.glazed", false),
      ms::MkSwitch("shade_element.detached", false),
      ms::MkReal("building_model.tolerance", 0.01, 0, 1, true),
      ms::MkReal("subface_adder.merge_distance", 0.05, 0, 10, false),
      ms::MkWhole("louver_shades.count", 5, 1, 100),
      ms::MkReal("room_from_solid.wall_thickness", 0.2, 0, 10, true),
      ms::MkChoice("ideal_air.economiser", {"off", "temperature", "enthalpy"}, "off"),
      ms::MkWhole("window_construction.layer_count", 2, 1, 6),
      ms::MkWhole("aggregation_part.connection_count", 4, 1, 64),
      ms::MkText("aggregation_advanced.attribute_name", "weight", 32, false),
      ms::MkReal("aggregation_connection.angle", 0, -180, 180, false),
      ms::MkWhole("aggregation_rules.limit", 100, 1, 10000),
      ms::MkWhole("aggregation_random.seed", 1, 0, 1000000),
      ms::MkReal("aggregation_field.field_weight", 1, 0, 1, false),
      ms::MkSwitch("aggregation_part_read.show_collider", true),
      ms::MkChoice("aggregation_mesh_limit.mode", {"inside", "outside", "on"}, "inside"),
      ms::MkWhole("loop_begin.iterations", 10, 1, 100000),
      ms::MkSwitch("loop_close.keep_history", false),
      ms::MkReal("hexagon_cells.cell_size", 1, 0, 1000000, true),
      ms::MkWhole("diagonal_grid.divisions", 8, 1, 200),
      ms::MkReal("zigzag_quads.offset_ratio", 0.5, 0, 1, false),
      ms::MkReal("random_quads.offset_limit", 0.2, 0, 1, false),
      ms::MkText("sheet_reader.sheet_name", "Sheet1", 31, false),
      ms::MkText("sheet_writer.start_cell", "A1", 12, false),
      ms::MkWhole("quad_subdivision.levels", 1, 0, 6),
      ms::MkWhole("triangle_subdivision.levels", 1, 0, 6),
      ms::MkReal("face_frame.width_ratio", 0.1, 0, 0.5, true),
      ms::MkReal("face_windows.opening_ratio", 0.5, 0, 1, true),
      ms::MkWhole("laplacian_relax.iterations", 1, 1, 1000),
      ms::MkWhole("feedback_loop.step_limit", 100, 1, 100000),
      ms::MkWhole("multi_objective_solver.population", 100, 2, 10000),
      ms::MkWhole("interactive_solver.generation_size", 12, 2, 100),
      ms::MkWhole("model_based_solver.trial_count", 200, 1, 100000),
      ms::MkReal("analytic_solver.mutation_rate", 0.1, 0, 1, false),
      ms::MkChoice("board_reader.baud_rate", {"9600", "19200", "57600", "115200"}, "9600"),
      ms::MkText("board_writer.port_name", "port0", 16, false),
      ms::MkText("mixed_reality_sync.session_code", "", 12, true),
      ms::MkText("host_pick_one.layer_filter", "", 64, true),
      ms::MkWhole("host_pick_many.object_limit", 1000, 1, 100000),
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

}  // namespace dino8::kernel::componentparametersettingscensusonehundredforty
