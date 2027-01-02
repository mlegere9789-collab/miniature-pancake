#pragma once

// Typed settings of sixty algorithmic-component rows of a visual-programming family (curve, surface, mesh, transform, display, physics and
// structure components, each with the one typed parameter its row text allows: switches, word lists, whole numbers, decimal numbers
// with bounds, and two folder paths; header only, namespace dino8::kernel::componentparametersettingscensusonehundredthirtysix). The setting kinds and their text rules (Spec, Canonical)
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

namespace dino8::kernel::componentparametersettingscensusonehundredthirtysix {

namespace ms = dino8::kernel::modelsettings;

using ms::Kind;
using ms::Spec;

// The declared settings (Dino 8's own names, words, ranges and defaults).
inline std::vector<Spec> BuildRegistry() {
  return {
      ms::MkReal("interpolate_curve.end_tangent_weight", 1, 0, 10, false),
      ms::MkReal("blend_curve_point.bulge", 0.5, 0, 1, false),
      ms::MkReal("catenary_extended.sag_scale", 1, 0, 100, true),
      ms::MkSwitch("polyarc.close_curve", false),
      ms::MkWhole("surface_dimensions.sample_count", 16, 2, 1000),
      ms::MkReal("edge_select_directions.angle_limit", 5, 0, 90, false),
      ms::MkSwitch("edge_select_faces.include_shared", false),
      ms::MkReal("edge_select_points.search_distance", 0.01, 0, 1000000, true),
      ms::MkWhole("surface_frames.count_u", 10, 1, 1000),
      ms::MkWhole("fragment_patch.span_count", 10, 1, 200),
      ms::MkChoice("loft_options.style", {"smooth", "relaxed", "taut", "ruled", "developable", "even"}, "smooth"),
      ms::MkSwitch("rail_revolution.keep_height", true),
      ms::MkChoice("cap_holes.continuity", {"position", "tangent", "curvature"}, "position"),
      ms::MkReal("copy_trim.match_tolerance", 0.001, 0, 1, true),
      ms::MkReal("offset_surface_loose.distance", 1, -1000000, 1000000, false),
      ms::MkReal("fillet_edge.radius", 1, 0, 1000000, true),
      ms::MkReal("chamfer_edge.distance", 1, 0, 1000000, true),
      ms::MkWhole("subd_box.divisions", 1, 1, 64),
      ms::MkSwitch("face_circles.include_degenerate", false),
      ms::MkWhole("facet_dome.ring_count", 8, 1, 200),
      ms::MkReal("disjoint_mesh.weld_distance", 0, 0, 1, false),
      ms::MkReal("collision_one_many.margin", 0, 0, 1000, false),
      ms::MkReal("collision_many_many.margin", 0, 0, 1000, false),
      ms::MkChoice("trim_with_region.keep", {"inside", "outside"}, "inside"),
      ms::MkSwitch("move_to_plane.keep_orientation", false),
      ms::MkReal("camera_obscura.pinhole_distance", 1, 0, 1000000, true),
      ms::MkReal("blend_box.twist_degrees", 0, -360, 360, false),
      ms::MkReal("maelstrom.swirl_degrees", 45, -720, 720, false),
      ms::MkSwitch("splop.flip_direction", false),
      ms::MkSwitch("sporph.fit_scale", true),
      ms::MkReal("surface_box.height", 1, 0, 1000000, true),
      ms::MkChoice("compound_transform.order", {"first_to_last", "last_to_first"}, "first_to_last"),
      ms::MkWhole("symbol_simple.size", 6, 1, 200),
      ms::MkReal("symbol_advanced.rotation_degrees", 0, -360, 360, false),
      ms::MkWhole("cloud_display.point_size", 3, 1, 50),
      ms::MkSwitch("special_folders.show_hidden", false),
      ms::MkText("components_folder.path", "", 260, true),
      ms::MkText("user_object_folder.path", "", 260, true),
      ms::MkSwitch("preferences.keep_open", false),
      ms::MkSwitch("about_window.show_build_details", false),
      ms::MkWhole("physics_solver.iteration_limit", 1000, 1, 100000),
      ms::MkReal("anchor_goal.strength", 1, 0, 1000000, false),
      ms::MkReal("pressure_goal.pressure", 1, -1000000, 1000000, false),
      ms::MkReal("collider_goal.radius", 0.5, 0, 1000000, true),
      ms::MkReal("plane_goal.strength", 1, 0, 1000000, false),
      ms::MkReal("curve_goal.strength", 1, 0, 1000000, false),
      ms::MkReal("mesh_goal.strength", 1, 0, 1000000, false),
      ms::MkReal("show_goal.vector_scale", 1, 0, 1000, true),
      ms::MkReal("smooth_goal.strength", 0.5, 0, 1, false),
      ms::MkReal("soap_film_goal.tension", 1, 0, 1000000, true),
      ms::MkText("line_to_beam.section_name", "standard", 32, false),
      ms::MkReal("mesh_to_shell.thickness", 0.01, 0, 10, true),
      ms::MkReal("assemble_model.merge_tolerance", 0.001, 0, 1, true),
      ms::MkWhole("linear_analysis.load_case", 0, 0, 1000),
      ms::MkWhole("second_order_analysis.iteration_limit", 10, 1, 1000),
      ms::MkWhole("large_deformation.step_count", 10, 1, 1000),
      ms::MkWhole("eigen_modes.mode_count", 5, 1, 100),
      ms::MkWhole("buckling_modes.mode_count", 5, 1, 100),
      ms::MkSwitch("support_fixity.rotation_fixed", false),
      ms::MkReal("point_load.magnitude", 1, -1000000, 1000000, false),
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

}  // namespace dino8::kernel::componentparametersettingscensusonehundredthirtysix
