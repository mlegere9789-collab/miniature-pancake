#pragma once

// Typed scene property table for the render, output, view layer, scene, world, object and material settings of a Dino 8 document
// (header only, namespace dino8::kernel::blenderproperties). A property has a key, a kind (switch, one of a fixed list of words, whole
// number, real number), a default and the values it accepts; the checking of typed text is the one of model_settings_table.h.
// Store::Set takes the text a person types, stores the canonical spelling and refuses anything else with a message that names the
// property and leaves the stored value as it was. Every change that alters a value is journaled so Undo and Redo walk it back and
// forth; Save writes one "key=value" line per property in key order and Load reads such text back (counting the lines it could
// not apply).

#include <map>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/model_settings_table.h"

namespace dino8::kernel::blenderproperties {

namespace ms = dino8::kernel::modelsettings;

// The declared properties. Names, kinds, defaults and limits are Dino 8's own.
inline std::vector<ms::Spec> BuildRegistry() {
  return {
      ms::MkReal("render.sampling_scramble_distance", 1, 0, 1, false),
      ms::MkSwitch("render.noise_threshold_auto", true),
      ms::MkReal("render.volume_step_rate_viewport", 1, 0, 16, true),
      ms::MkReal("render.simplify_volume_resolution_viewport", 1, 0, 1, false),
      ms::MkReal("render.simplify_child_fraction_render", 1, 0, 1, false),
      ms::MkChoice("render.simplify_texture_limit_render", {"off", "128", "256", "512", "1024", "2048", "4096", "8192"}, "off"),
      ms::MkSwitch("render.compact_acceleration", false),
      ms::MkChoice("render.bake_kind", {"combined", "diffuse", "glossy", "normal", "emit", "shadow", "ao", "uv"}, "combined"),
      ms::MkReal("render.bake_ray_distance_max", 0, 0, 1000000, false),
      ms::MkChoice("render.bake_normal_swizzle", {"xyz", "xzy", "yxz", "yzx", "zxy", "zyx"}, "xyz"),
      ms::MkChoice("render.horizon_scan_resolution", {"25", "50", "75", "100"}, "50"),
      ms::MkReal("render.horizon_scan_distance", 10, 0, 100000, true),
      ms::MkReal("render.horizon_scan_thickness", 0.5, 0, 100, false),
      ms::MkReal("render.horizon_scan_bias", 0.1, 0, 1, false),
      ms::MkReal("render.shadow_resolution_scale", 1, 0.1, 4, false),
      ms::MkChoice("render.volume_resolution", {"1", "2", "4", "8", "16"}, "2"),
      ms::MkWhole("render.volume_steps", 64, 1, 256),
      ms::MkReal("render.volume_max_depth", 100, 0, 10000, true),
      ms::MkReal("render.film_overscan", 3, 0, 50, false),
      ms::MkWhole("render.motion_blur_max_pixels", 32, 0, 2048),
      ms::MkWhole("render.motion_blur_steps", 1, 1, 64),
      ms::MkReal("render.dof_max_radius", 100, 0, 1000, false),
      ms::MkReal("render.dof_overblur", 0, 0, 100, false),
      ms::MkSwitch("render.sampling_denoise", true),
      ms::MkReal("render.clamp_direct", 0, 0, 1000000, false),
      ms::MkReal("render.clamp_indirect", 10, 0, 1000000, false),
      ms::MkChoice("render.probe_volume_resolution", {"64", "128", "256", "512"}, "128"),
      ms::MkChoice("render.probe_sphere_resolution", {"128", "256", "512", "1024"}, "256"),
      ms::MkSwitch("render.probe_planar", false),
      ms::MkWhole("render.viewport_aa_samples", 8, 0, 64),
      ms::MkSwitch("output.crop_to_region", false),
      ms::MkSwitch("output.save_as_render", false),
      ms::MkSwitch("output.cache_result", false),
      ms::MkSwitch("output.placeholders", false),
      ms::MkSwitch("output.overwrite", true),
      ms::MkSwitch("output.stamp_time", true),
      ms::MkSwitch("output.stamp_frame", true),
      ms::MkSwitch("output.stamp_frame_range", false),
      ms::MkSwitch("output.stamp_memory", false),
      ms::MkSwitch("output.stamp_hostname", false),
      ms::MkSwitch("output.stamp_camera", true),
      ms::MkSwitch("output.stamp_scene", true),
      ms::MkSwitch("output.stamp_burn", false),
      ms::MkSwitch("output.use_compositing", true),
      ms::MkSwitch("layer.use_for_rendering", true),
      ms::MkSwitch("layer.single", false),
      ms::MkSwitch("layer.use_environment", true),
      ms::MkSwitch("layer.use_surfaces", true),
      ms::MkSwitch("layer.pass_combined", true),
      ms::MkSwitch("scene.use_gravity", true),
      ms::MkReal("scene.audio_volume", 1, 0, 1, false),
      ms::MkChoice("scene.audio_distance_model", {"none", "inverse", "linear", "exponential"}, "inverse"),
      ms::MkSwitch("world.use_nodes", true),
      ms::MkWhole("world.max_bounces", 12, 0, 1024),
      ms::MkWhole("object.pass_index", 0, 0, 32767),
      ms::MkSwitch("object.show_in_viewport", true),
      ms::MkChoice("object.display_as", {"bounds", "wire", "solid", "textured"}, "textured"),
      ms::MkSwitch("material.backface_culling", false),
      ms::MkChoice("material.blend_mode", {"opaque", "clip", "hashed", "blend"}, "opaque"),
      ms::MkSwitch("material.screen_space_refraction", false),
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

class Store {
 public:
  Store() { Reset(); }

  bool Has(const std::string& key) const { return values_.count(key) != 0; }
  std::string Get(const std::string& key) const {
    auto it = values_.find(key);
    return it == values_.end() ? std::string() : it->second;
  }
  double Number(const std::string& key) const { return std::strtod(Get(key).c_str(), nullptr); }

  // Sets one property from typed text. Returns false and fills msg when the text is refused (nothing changes).
  bool Set(const std::string& key, const std::string& text, std::string& msg) {
    const ms::Spec* sp = FindSpec(key);
    if (!sp) { msg = key + ": no such property"; return false; }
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

  // One "key=value" line per property, in key order.
  std::string Save() const {
    std::string out;
    for (const auto& kv : values_) out += kv.first + "=" + kv.second + "\n";
    return out;
  }

  // Resets every property to its default, clears the journal, then applies the lines of text; returns how many lines were not applied.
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

}  // namespace dino8::kernel::blenderproperties
