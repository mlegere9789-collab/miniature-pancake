#pragma once

// Typed settings of the class, namespace and interface item rows of one modelling program API (vector, surface, brep, mesh, subdivision,
// list, document object, table and display classes, each with the one typed parameter its row text allows)
// (header only, namespace dino8::kernel::rhinoapiclasssettings). The setting kinds, their text rules (Spec, Canonical) come from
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

namespace dino8::kernel::rhinoapiclasssettings {

namespace ms = dino8::kernel::modelsettings;

using ms::Kind;
using ms::Spec;

// The declared settings (Dino 8's own names, words, ranges and defaults).
inline std::vector<Spec> BuildRegistry() {
  return {
      ms::MkWhole("vector3f.display_decimals", 3, 0, 9),
      ms::MkWhole("surface.preview_isocurves", 5, 0, 100),
      ms::MkWhole("sum_surface.preview_divisions", 16, 2, 256),
      ms::MkSwitch("brep_face.show_normal", false),
      ms::MkReal("brep_edge.join_tolerance", 1e-06, 0, 1, true),
      ms::MkReal("brep_loop.closure_gap", 1e-07, 0, 1, true),
      ms::MkChoice("brep_trim.type_filter", {"all", "boundary", "seam", "mated"}, "all"),
      ms::MkWhole("brep_vertex.marker_size", 4, 1, 64),
      ms::MkChoice("mesh_face.kind_filter", {"triangle", "quad", "either"}, "either"),
      ms::MkWhole("mesh_vertex_list.initial_capacity", 0, 0, 10000000),
      ms::MkSwitch("mesh_face_list.split_quads", false),
      ms::MkSwitch("mesh_vertex_normal.angle_weighting", true),
      ms::MkSwitch("mesh_face_normal.unitize", true),
      ms::MkReal("mesh_topology_vertex.weld_distance", 1e-06, 0, 1, true),
      ms::MkReal("mesh_topology_edge.sharp_angle_degrees", 30, 0, 180, false),
      ms::MkWhole("subd_face.max_sides", 4, 3, 64),
      ms::MkChoice("subd_edge.tag", {"smooth", "crease"}, "smooth"),
      ms::MkChoice("subd_vertex.tag", {"smooth", "crease", "corner", "dart"}, "smooth"),
      ms::MkColour("point_cloud_item.colour", "#808080"),
      ms::MkText("instance_definition_geometry.name", "Block", 64, false),
      ms::MkReal("instance_reference_geometry.scale_factor", 1, 0, 1000, true),
      ms::MkWhole("geometry_base.user_string_limit", 1024, 1, 65536),
      ms::MkText("common_object.label", "", 32, true),
      ms::MkReal("curve_intersections.tolerance", 0.001, 0, 1, true),
      ms::MkSwitch("intersection_event.overlap_only", false),
      ms::MkReal("space_morph.tolerance", 0.001, 0, 1, true),
      ms::MkReal("splop_morph.rotation_degrees", 0, -360, 360, false),
      ms::MkSwitch("sporph_morph.flip_target", false),
      ms::MkChoice("brep_face_list.sort_order", {"index", "area", "name"}, "index"),
      ms::MkSwitch("brep_edge_list.naked_only", false),
      ms::MkReal("brep_vertex_list.merge_distance", 0.0001, 0, 1, false),
      ms::MkSwitch("brep_loop_list.outer_first", true),
      ms::MkWhole("brep_trim_list.page_size", 100, 1, 10000),
      ms::MkWhole("nurbs_curve_point_list.display_size", 3, 1, 50),
      ms::MkWhole("nurbs_surface_point_list.display_size", 4, 1, 50),
      ms::MkWhole("nurbs_curve_knot_list.repeat_limit", 4, 1, 12),
      ms::MkWhole("point3d_list.initial_capacity", 16, 0, 1000000),
      ms::MkReal("rhino_doc.absolute_tolerance", 0.01, 0, 1000, true),
      ms::MkWhole("rhino_app.command_history_size", 100, 1, 10000),
      ms::MkReal("rhino_viewport.lens_length", 50, 1, 1000, false),
      ms::MkText("rhino_view.title_text", "Perspective", 64, false),
      ms::MkChoice("rhino_page_view.paper_size", {"a4", "a3", "a2", "letter", "custom"}, "a4"),
      ms::MkColour("rhino_object.highlight_colour", "#FFFF00"),
      ms::MkWhole("curve_object.display_width", 1, 1, 32),
      ms::MkWhole("brep_object.wire_density", 1, 0, 20),
      ms::MkSwitch("mesh_object.show_wires", false),
      ms::MkChoice("point_object.style", {"dot", "cross", "circle"}, "dot"),
      ms::MkWhole("subd_object.display_density", 2, 1, 6),
      ms::MkChoice("extrusion_object.cap_shading", {"flat", "smooth", "none"}, "smooth"),
      ms::MkWhole("text_dot_object.height", 11, 1, 200),
      ms::MkReal("hatch_object.pattern_scale", 1, 0, 1000, true),
      ms::MkReal("light_object.intensity", 1, 0, 100, false),
      ms::MkReal("clipping_plane_object.depth", 0, 0, 100000, false),
      ms::MkWhole("linear_dimension_object.precision", 2, 0, 8),
      ms::MkChoice("instance_definition.update_type", {"embedded", "linked", "linked_and_embedded"}, "embedded"),
      ms::MkReal("viewport_info.field_of_view_degrees", 45, 0, 170, true),
      ms::MkWhole("construction_plane.grid_line_count", 20, 1, 1000),
      ms::MkColour("layer_table.default_colour", "#000000"),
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

}  // namespace dino8::kernel::rhinoapiclasssettings
