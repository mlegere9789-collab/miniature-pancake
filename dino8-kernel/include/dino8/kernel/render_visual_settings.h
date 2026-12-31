#pragma once

// Typed render, view and output settings (header only, namespace dino8::kernel::rendervisualsettings). The setting declarations are this table's own: a key,
// a kind (switch, one of a fixed list of words, whole number, real number, colour, text), a default and the values it accepts. The kinds and the
// checking of typed text come from the typed settings table in model_settings_table.h (Spec, the Mk builders, Canonical); this header adds the declared
// settings of exposure and white balance, depth of field, sun and sky, quality presets, background and output, and a document-state model: Set takes typed text, stores the canonical spelling or refuses it with a message
// that names the setting, every change is journaled for Undo and Redo, Save writes one "key=value" line per setting in key order and Load reads it back.

#include <cstddef>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/model_settings_table.h"

namespace dino8::kernel::rendervisualsettings {

namespace ms = dino8::kernel::modelsettings;

inline std::vector<ms::Spec> BuildRegistry() {
  return {
      ms::MkChoice("acad.skystatus", {"off", "background", "background_and_light"}, "off"),
      ms::MkChoice("acad.vslightingquality", {"coarse", "normal", "fine"}, "normal"),
      ms::MkChoice("color.look", {"none", "low_contrast", "medium_contrast", "high_contrast"}, "none"),
      ms::MkChoice("color.sequencer_space", {"srgb", "linear", "raw"}, "srgb"),
      ms::MkReal("color.white_balance_kelvin", 6500.0, 1000.0, 40000.0, false),
      ms::MkChoice("cycles.denoise_input_passes", {"rgb", "rgb_albedo", "rgb_albedo_normal"}, "rgb_albedo_normal"),
      ms::MkChoice("cycles.denoiser_kind", {"none", "cpu_ai", "gpu_ai"}, "none"),
      ms::MkSwitch("eevee.ambient_occlusion", false),
      ms::MkSwitch("eevee.bloom", false),
      ms::MkSwitch("eevee.depth_of_field", false),
      ms::MkSwitch("eevee.screen_space_reflections", false),
      ms::MkChoice("eevee.shadow_cascade_size", {"64", "128", "256", "512", "1024", "2048", "4096"}, "1024"),
      ms::MkChoice("eevee.shadow_cube_size", {"64", "128", "256", "512", "1024", "2048", "4096"}, "512"),
      ms::MkChoice("eevee.shadow_mode", {"classic", "virtual"}, "classic"),
      ms::MkSwitch("eevee.soft_shadows", true),
      ms::MkChoice("eevee.volume_distribution", {"exponential", "linear"}, "exponential"),
      ms::MkWhole("export.image_long_edge_pixels", 1920, 16, 16384),
      ms::MkChoice("motion_blur.shutter_curve", {"linear", "smooth", "sharp", "custom"}, "linear"),
      ms::MkSwitch("object.show_in_renders", true),
      ms::MkChoice("output.encoding_preset", {"best", "good", "realtime"}, "good"),
      ms::MkChoice("output.stereo_views_format", {"stereo_3d", "multiview"}, "stereo_3d"),
      ms::MkChoice("output.video_codec", {"mpeg4", "h264", "vp9", "av1", "lossless"}, "h264"),
      ms::MkSwitch("photorender.ambient_occlusion", false),
      ms::MkChoice("photorender.background", {"none", "sky", "image"}, "none"),
      ms::MkChoice("photorender.engine", {"basic", "raytraced", "physical"}, "basic"),
      ms::MkReal("render.image_exposure", 0.0, -10.0, 10.0, false),
      ms::MkChoice("render.preview_scale_percent", {"25", "50", "100", "200"}, "100"),
      ms::MkChoice("render.quality_preset", {"draft", "low", "medium", "high", "best"}, "medium"),
      ms::MkChoice("render.sun_mode", {"still", "single_day", "multi_day", "lighting_only"}, "still"),
      ms::MkChoice("view.background", {"none", "sky", "gradient", "image"}, "none"),
      ms::MkChoice("view.lighting_scheme", {"sun_only", "artificial_only", "sun_and_artificial"}, "sun_and_artificial"),
      ms::MkSwitch("view.photographic_exposure", false),
      ms::MkReal("view.sun_altitude", 45.0, -90.0, 90.0, false),
      ms::MkReal("view.sun_azimuth", 180.0, 0.0, 360.0, false),
      ms::MkReal("view.sun_intensity", 50.0, 0.0, 100.0, false),
      ms::MkSwitch("view.sun_path_visible", false),
      ms::MkText("view_layer.material_override", "", 64, true),
      ms::MkSwitch("view_layer.pass_denoising_data", false),
      ms::MkSwitch("view_layer.pass_sample_count", false),
      ms::MkText("view_layer.shader_aov_name", "AOV", 64, false),
      ms::MkSwitch("view_layer.use_hair", true),
      ms::MkSwitch("view_layer.use_motion_blur", true),
      ms::MkSwitch("view_layer.use_sky", true),
      ms::MkSwitch("view_layer.use_volumes", true),
      ms::MkSwitch("viewport.depth_of_field", false),
      ms::MkChoice("workbench.color_source", {"material", "object", "attribute", "single", "random", "texture"}, "material"),
      ms::MkSwitch("workbench.depth_of_field", false),
      ms::MkChoice("workbench.lighting", {"flat", "studio", "matcap"}, "studio"),
      ms::MkSwitch("workbench.outline", false),
      ms::MkSwitch("workbench.shadow", false),
      ms::MkSwitch("world.sun_extraction", false),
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

}  // namespace dino8::kernel::rendervisualsettings
