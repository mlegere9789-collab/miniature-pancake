#pragma once

// Typed scene and render settings table (header only, namespace dino8::kernel::scenesettings). It reuses the setting kinds, the
// builders and the text checker of model_settings_table.h (Spec, Mk*, Canonical) and adds its own registry of scene, render, output
// and preference settings. Model::Set takes the text a person types, checks it against the setting's declared rules, stores the
// canonical spelling and refuses anything else with a message naming the setting; each change that alters a value is journaled so
// Undo and Redo walk it back and forth; Save writes one "key=value" line per setting in key order; Load reads such text back and
// counts the lines it could not apply.

#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/model_settings_table.h"

namespace dino8::kernel::scenesettings {

namespace ms = dino8::kernel::modelsettings;

inline std::vector<ms::Spec> BuildRegistry() {
  return {
      ms::MkReal("bake.cage_extrusion", 0, 0, 10, false),
      ms::MkSwitch("bake.clear_image", true),
      ms::MkChoice("bake.normal_space", {"tangent", "object"}, "tangent"),
      ms::MkSwitch("bake.use_cage", false),
      ms::MkSwitch("bake.use_selected_to_active", false),
      ms::MkSwitch("color.use_curves", false),
      ms::MkSwitch("cycles.adaptive_sampling", true),
      ms::MkWhole("cycles.ao_bounces", 1, 0, 1024),
      ms::MkSwitch("cycles.denoise_render", true),
      ms::MkSwitch("cycles.denoise_use_gpu", true),
      ms::MkChoice("cycles.denoising_prefilter", {"none", "fast", "accurate"}, "accurate"),
      ms::MkSwitch("cycles.fast_gi", false),
      ms::MkSwitch("cycles.light_tree", true),
      ms::MkWhole("cycles.max_bounces_diffuse", 4, 0, 1024),
      ms::MkWhole("cycles.max_bounces_glossy", 4, 0, 1024),
      ms::MkWhole("cycles.max_bounces_transmission", 12, 0, 1024),
      ms::MkWhole("cycles.max_bounces_transparent", 8, 0, 1024),
      ms::MkSwitch("cycles.path_guiding", false),
      ms::MkSwitch("cycles.refractive_caustics", false),
      ms::MkWhole("cycles.render_min_samples", 0, 0, 16384),
      ms::MkReal("cycles.render_noise_threshold", 0.01, 0, 1, true),
      ms::MkWhole("cycles.viewport_min_samples", 0, 0, 4096),
      ms::MkReal("cycles.volume_step_rate_render", 1, 0.01, 100, false),
      ms::MkReal("eevee.film_filter_size", 1.5, 0, 100, false),
      ms::MkSwitch("eevee.film_transparent", false),
      ms::MkReal("eevee.light_threshold", 0.01, 0, 1, true),
      ms::MkSwitch("eevee.motion_blur", false),
      ms::MkReal("eevee.motion_blur_shutter", 0.5, 0, 1, false),
      ms::MkSwitch("eevee.raytracing", false),
      ms::MkSwitch("eevee.raytracing_denoise", true),
      ms::MkChoice("eevee.raytracing_resolution", {"1", "2", "4", "8", "16"}, "1"),
      ms::MkWhole("eevee.sampling_viewport", 16, 1, 4096),
      ms::MkWhole("eevee.shadow_ray_count", 1, 1, 4),
      ms::MkWhole("eevee.shadow_step_count", 6, 1, 16),
      ms::MkSwitch("eevee.shadows", true),
      ms::MkSwitch("eevee.volume_shadows", false),
      ms::MkReal("film.exposure", 1, 0, 10, false),
      ms::MkReal("film.roughness_threshold", 0.1, 0, 1, false),
      ms::MkSwitch("film.transparent_glass", false),
      ms::MkColour("material.display_color", "#CCCCCC"),
      ms::MkChoice("motion_blur.rolling_shutter", {"none", "top"}, "none"),
      ms::MkReal("motion_blur.rolling_shutter_duration", 0.1, 0, 1, false),
      ms::MkColour("object.display_color", "#808080"),
      ms::MkChoice("output.color_depth", {"8", "16", "32"}, "8"),
      ms::MkWhole("output.quality", 90, 0, 100),
      ms::MkSwitch("output.render_region", false),
      ms::MkText("paths.fonts", "fonts", 260, false),
      ms::MkText("paths.textures", "", 260, true),
      ms::MkSwitch("performance.use_hair_bvh", true),
      ms::MkSwitch("performance.use_spatial_splits", false),
      ms::MkChoice("performance.viewport_pixel_size", {"auto", "1", "2", "4", "8"}, "auto"),
      ms::MkSwitch("simplify.distance_culling", false),
      ms::MkWhole("simplify.render_max_subdivision", 6, 0, 12),
      ms::MkWhole("simplify.viewport_max_subdivision", 6, 0, 12),
      ms::MkSwitch("simplify.viewport_normals", false),
      ms::MkSwitch("workbench.backface_culling", false),
      ms::MkSwitch("workbench.cavity", false),
      ms::MkChoice("workbench.render_aa_samples", {"0", "2", "4", "8", "16", "32"}, "8"),
      ms::MkSwitch("workbench.specular_lighting", true),
      ms::MkSwitch("workbench.xray", false),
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

  // Sets one setting from typed text. Returns false and fills msg when the text is refused (nothing changes).
  bool Set(const std::string& key, const std::string& text, std::string& msg) {
    const ms::Spec* sp = FindSpec(key);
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

}  // namespace dino8::kernel::scenesettings
