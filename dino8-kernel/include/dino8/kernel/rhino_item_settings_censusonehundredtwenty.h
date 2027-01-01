#pragma once

// Typed settings of the command, file-format and programming-interface item rows of one modelling program (divide, developable and morph
// options, file format options, point, vector, curve, surface, mesh, dimension and text types, spatial tree, math and option helpers)
// (header only, namespace dino8::kernel::rhinoitemsettings). The setting kinds, their text rules (Spec, Canonical) come from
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

namespace dino8::kernel::rhinoitemsettings {

namespace ms = dino8::kernel::modelsettings;

using ms::Kind;
using ms::Spec;

// The declared settings (Dino 8's own names, words, ranges and defaults).
inline std::vector<Spec> BuildRegistry() {
  return {
      ms::MkWhole("divide_along_curve.object_count", 10, 2, 1000),
      ms::MkWhole("developable.ruling_count", 20, 2, 500),
      ms::MkReal("sporph.blend_fraction", 0.5, 0, 1, false),
      ms::MkSwitch("spell_check.ignore_upper_case", false),
      ms::MkChoice("file_format.skp.import_unit", {"model", "millimetres", "centimetres", "metres", "inches"}, "model"),
      ms::MkWhole("file_format.ghx.indent_width", 2, 0, 8),
      ms::MkSwitch("file_format.gh.compress", true),
      ms::MkSwitch("file_format.rhp.load_at_start", true),
      ms::MkSwitch("file_format.rhi.confirm_install", true),
      ms::MkChoice("file_format.rui.merge_mode", {"replace", "merge", "ask"}, "ask"),
      ms::MkWhole("file_format.rmtl.preview_size", 128, 16, 512),
      ms::MkColour("file_format.renv.backdrop_colour", "#87CEEB"),
      ms::MkText("file_format.gha.folder_name", "Libraries", 64, false),
      ms::MkReal("file_format.ghpy.timeout_seconds", 30, 0, 3600, true),
      ms::MkWhole("point3d.display_decimals", 3, 0, 15),
      ms::MkReal("point3f.compare_tolerance", 1e-06, 0, 1, true),
      ms::MkWhole("point2d.display_decimals", 4, 0, 12),
      ms::MkReal("point4d.minimum_weight", 1e-09, 0, 1, true),
      ms::MkReal("vector3d.unitize_tolerance", 1e-08, 0, 1, true),
      ms::MkChoice("vector2d.angle_unit", {"degrees", "radians", "gradians"}, "degrees"),
      ms::MkReal("plane_surface.grid_spacing", 1, 0, 100000, true),
      ms::MkSwitch("interval.swap_reversed_ends", false),
      ms::MkChoice("transform.matrix_layout", {"row_major", "column_major"}, "row_major"),
      ms::MkSwitch("quaternion.normalise_on_set", true),
      ms::MkWhole("nurbs_curve.new_degree", 3, 1, 11),
      ms::MkReal("polyline_curve.simplify_angle_degrees", 2, 0, 180, false),
      ms::MkReal("poly_curve.join_gap", 0.001, 0, 1000, false),
      ms::MkWhole("nurbs_surface.new_degree_u", 3, 1, 11),
      ms::MkReal("rev_surface.sweep_degrees", 360, 0, 360, true),
      ms::MkChoice("extrusion.cap_mode", {"none", "bottom", "top", "both"}, "both"),
      ms::MkSwitch("brep.merge_coplanar_faces", false),
      ms::MkWhole("mesh_ngon.max_sides", 8, 5, 1000),
      ms::MkWhole("mesh_texture.channel_count", 1, 1, 8),
      ms::MkColour("mesh_vertex_colour.fill", "#FFFFFF"),
      ms::MkReal("dimension.text_height", 2.5, 0, 1000, true),
      ms::MkChoice("linear_dimension.end_mark", {"arrow", "tick", "dot", "none"}, "arrow"),
      ms::MkWhole("angular_dimension.decimals", 1, 0, 8),
      ms::MkText("radial_dimension.prefix", "R", 16, true),
      ms::MkChoice("ordinate_dimension.axis", {"x", "y", "auto"}, "x"),
      ms::MkText("text_entity.font_name", "Sans", 64, false),
      ms::MkReal("text_3d.depth", 0.1, 0, 1000, false),
      ms::MkSwitch("clipping_plane.show_edge", true),
      ms::MkChoice("area_mass.accuracy", {"coarse", "normal", "fine"}, "normal"),
      ms::MkSwitch("volume_mass.use_moments", false),
      ms::MkReal("intersection.tolerance", 0.001, 0, 1, true),
      ms::MkWhole("rtree.node_capacity", 8, 2, 64),
      ms::MkSwitch("flow_morph.keep_structure", false),
      ms::MkReal("twist_morph.angle_degrees", 90, -3600, 3600, false),
      ms::MkReal("bend_morph.angle_degrees", 45, -360, 360, false),
      ms::MkReal("taper_morph.end_scale", 0.5, 0, 100, true),
      ms::MkReal("stretch_morph.factor", 2, 0, 1000, true),
      ms::MkReal("maelstrom_morph.turns", 1, -100, 100, false),
      ms::MkWhole("rhino_list.initial_capacity", 16, 0, 1000000),
      ms::MkSwitch("archivable_dictionary.case_sensitive", true),
      ms::MkReal("rhino_math.zero_tolerance", 2e-11, 0, 1, true),
      ms::MkText("object_attributes.default_name", "", 64, true),
      ms::MkText("font.default_family", "Sans", 64, false),
      ms::MkWhole("option_integer.default_value", 0, -1000000, 1000000),
      ms::MkColour("option_colour.default_value", "#000000"),
      ms::MkReal("colour4f.default_alpha", 1, 0, 1, false),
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

}  // namespace dino8::kernel::rhinoitemsettings
