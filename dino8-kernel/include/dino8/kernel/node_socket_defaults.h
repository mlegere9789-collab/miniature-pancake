#pragma once

// Typed node socket settings (geometry-node and shader-node socket defaults, ranges and word lists) (header only, namespace dino8::kernel::nodesocketdefaults). The setting declarations are this table's own: a key,
// a kind (switch, one of a fixed list of words, whole number, real number, colour, text), a default and the values it accepts. The kinds and the
// checking of typed text come from the typed settings table in model_settings_table.h (Spec, the Mk builders, Canonical); this header adds the declared
// settings of the shader and geometry nodes named in the generator table, and a document-state model: Set takes typed text, stores the canonical spelling or refuses it with a message
// that names the setting, every change is journaled for Undo and Redo, Save writes one "key=value" line per setting in key order and Load reads it back.

#include <cstddef>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/model_settings_table.h"

namespace dino8::kernel::nodesocketdefaults {

namespace ms = dino8::kernel::modelsettings;

inline std::vector<ms::Spec> BuildRegistry() {
  return {
      ms::MkChoice("geonode.accumulate_field.domain", {"point", "edge", "face", "face_corner", "curve", "instance"}, "point"),
      ms::MkWhole("geonode.blur_attribute.iterations", 1, 0, 1000),
      ms::MkChoice("geonode.capture_attribute.domain", {"point", "edge", "face", "face_corner", "curve", "instance"}, "point"),
      ms::MkReal("geonode.cluster_by_distance.distance", 0.1, 0.0, 1000000.0, false),
      ms::MkChoice("geonode.collection_info.transform_space", {"original", "relative"}, "original"),
      ms::MkChoice("geonode.distribute_points_on_faces.mode", {"random", "poisson_disk"}, "random"),
      ms::MkChoice("geonode.handle_type_selection.handle_type", {"free", "auto", "vector", "align"}, "auto"),
      ms::MkChoice("geonode.linear_gizmo.draw_style", {"arrow", "cross", "box"}, "arrow"),
      ms::MkWhole("geonode.mesh_bevel.segments", 1, 1, 1000),
      ms::MkChoice("geonode.mesh_to_volume.resolution_mode", {"amount", "size"}, "amount"),
      ms::MkText("geonode.object.name", "", 64, true),
      ms::MkChoice("geonode.object_info.transform_space", {"original", "relative"}, "original"),
      ms::MkReal("geonode.pack_uv_islands.margin", 0.001, 0.0, 1.0, false),
      ms::MkChoice("geonode.sample_grid.interpolation", {"nearest", "trilinear", "triquadratic"}, "trilinear"),
      ms::MkChoice("geonode.set_handle_type.side", {"left", "right", "both"}, "both"),
      ms::MkChoice("geonode.set_spline_type.spline_type", {"cubic_bezier", "catmull_rom", "poly", "nurbs"}, "poly"),
      ms::MkChoice("geonode.string_to_curves.align_x", {"left", "center", "right", "justify", "flush"}, "left"),
      ms::MkChoice("geonode.transfer_attributes.mode", {"nearest", "index", "corner"}, "nearest"),
      ms::MkChoice("geonode.uv_unwrap.method", {"angle_based", "conformal"}, "angle_based"),
      ms::MkChoice("geonode.volume_to_mesh.resolution_mode", {"grid", "amount", "size"}, "grid"),
      ms::MkWhole("shader.ambient_occlusion.samples", 16, 1, 128),
      ms::MkText("shader.aov_output.name", "AOV", 64, false),
      ms::MkChoice("shader.attribute.source_type", {"geometry", "object", "instancer", "view_layer"}, "geometry"),
      ms::MkReal("shader.background.strength", 1.0, 0.0, 1000000.0, false),
      ms::MkWhole("shader.bevel.samples", 8, 2, 128),
      ms::MkReal("shader.blackbody.temperature_kelvin", 1500.0, 800.0, 40000.0, false),
      ms::MkReal("shader.brick_texture.offset", 0.5, 0.0, 1.0, false),
      ms::MkSwitch("shader.bump.invert", false),
      ms::MkColour("shader.color.value", "#CCCCCC"),
      ms::MkText("shader.color_attribute.layer_name", "", 64, true),
      ms::MkChoice("shader.environment_texture.projection", {"equirectangular", "mirror_ball"}, "equirectangular"),
      ms::MkChoice("shader.gabor_texture.type", {"2d", "3d"}, "2d"),
      ms::MkReal("shader.glass_bsdf.ior", 1.45, 0.0, 1000.0, true),
      ms::MkChoice("shader.glossy_bsdf.distribution", {"ggx", "beckmann", "multi_ggx"}, "multi_ggx"),
      ms::MkChoice("shader.hair_bsdf.component", {"reflection", "transmission"}, "reflection"),
      ms::MkChoice("shader.image_texture.extension", {"repeat", "extend", "clip", "mirror"}, "repeat"),
      ms::MkWhole("shader.magic_texture.depth", 2, 0, 10),
      ms::MkChoice("shader.material_output.target", {"all", "eevee", "cycles"}, "all"),
      ms::MkChoice("shader.noise_texture.dimensions", {"1d", "2d", "3d", "4d"}, "3d"),
      ms::MkChoice("shader.principled_bsdf.subsurface_method", {"random_walk", "burley", "none"}, "random_walk"),
      ms::MkChoice("shader.principled_hair_bsdf.model", {"chiang", "huang"}, "chiang"),
      ms::MkReal("shader.principled_volume.anisotropy", 0.0, -1.0, 1.0, false),
      ms::MkWhole("shader.radial_tiling.sides", 5, 3, 1000),
      ms::MkSwitch("shader.raycast.only_local", false),
      ms::MkChoice("shader.refraction_bsdf.distribution", {"sharp", "ggx", "beckmann"}, "ggx"),
      ms::MkChoice("shader.sheen_bsdf.distribution", {"ashikhmin", "microfiber"}, "microfiber"),
      ms::MkSwitch("shader.sky_texture.sun_disc", true),
      ms::MkChoice("shader.subsurface_scattering.method", {"random_walk", "burley"}, "random_walk"),
      ms::MkChoice("shader.tangent.direction_type", {"radial", "uv_map"}, "radial"),
      ms::MkChoice("shader.toon_bsdf.component", {"diffuse", "glossy"}, "diffuse"),
      ms::MkReal("shader.value.value", 0.5, -1000000.0, 1000000.0, false),
      ms::MkReal("shader.volume_absorption.density", 1.0, 0.0, 1000000.0, false),
      ms::MkChoice("shader.volume_scatter.phase", {"henyey_greenstein", "fournier_forand"}, "henyey_greenstein"),
      ms::MkChoice("shader.voronoi_texture.feature", {"f1", "f2", "smooth_f1", "distance_to_edge", "n_sphere_radius"}, "f1"),
      ms::MkChoice("shader.wave_texture.profile", {"sine", "saw", "triangle"}, "sine"),
      ms::MkChoice("shader.white_noise_texture.dimensions", {"1d", "2d", "3d", "4d"}, "3d"),
  };
}

inline const std::vector<ms::Spec>& Registry() {
  static const std::vector<ms::Spec> r = BuildRegistry();
  return r;
}

inline const ms::Spec* FindSpec(const std::string& key) {
  for (const ms::Spec& s : Registry())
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

  // Sets one option from typed text. Returns false and fills msg when the text is refused (nothing changes).
  bool Set(const std::string& key, const std::string& text, std::string& msg) {
    const ms::Spec* sp = FindSpec(key);
    if (!sp) { msg = key + ": no such option"; return false; }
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

  // One "key=value" line per option, in key order.
  std::string Save() const {
    std::string out;
    for (const auto& kv : values_) out += kv.first + "=" + kv.second + "\n";
    return out;
  }

  // Resets every option to its default, clears the journal, then applies the lines of text; returns how many lines were not applied.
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
      const ms::Spec* sp = FindSpec(ms::TrimBlanks(t.substr(0, eq)));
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
    for (const ms::Spec& s : Registry()) values_[s.key] = s.def;
    journal_.clear();
    cursor_ = 0;
  }
  std::map<std::string, std::string> values_;
  std::vector<Change> journal_;
  size_t cursor_ = 0;
};

}  // namespace dino8::kernel::nodesocketdefaults
