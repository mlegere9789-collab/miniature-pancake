#pragma once

// Typed render quality settings (header only, namespace dino8::kernel::renderqualityninety).
// The declaration of one setting (key, kind, default, accepted values) and the reading of typed text come from the typed settings table of
// model_settings_table.h, which this header includes: Spec, the Mk builders and Canonical decide what a text means. This header adds its own
// list of render settings (sampling, denoising, motion blur, film, output and engine options), a Store that holds one value per setting
// (Set takes typed text and refuses every text the table refuses with a message naming the setting; each changed value is journaled so Undo and
// Redo walk it; Save writes one "key=value" line per setting in key order; Load reads such text back and counts the lines it cannot apply),
// and two closed-form effects of settings: the time limit of a render and the padded size of the film.

#include <cmath>
#include <cstddef>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/model_settings_table.h"

namespace dino8::kernel::renderqualityninety {

namespace ms = dino8::kernel::modelsettings;

inline std::vector<ms::Spec> BuildRegistry() {
  return {
      ms::MkChoice("render.perf.build_mode", {"fast_build", "balanced", "fast_trace"}, "balanced"),
      ms::MkChoice("render.bake.pass_filter", {"combined", "direct", "indirect", "color"}, "combined"),
      ms::MkChoice("render.bake.multires_kind", {"displacement", "normals"}, "normals"),
      ms::MkSwitch("render.layer.world_override", false),
      ms::MkSwitch("render.object.visibility_holdout", false),
      ms::MkSwitch("render.stills.current_frame_only", false),
      ms::MkWhole("render.slots.count", 8, 1, 32),
      ms::MkChoice("render.result.window_mode", {"new_window", "full_screen", "image_editor"}, "image_editor"),
      ms::MkSwitch("render.border.enabled", false),
      ms::MkSwitch("render.stamp.metadata", false),
      ms::MkSwitch("render.shadow_catcher", false),
      ms::MkSwitch("render.holdout", false),
      ms::MkSwitch("render.indirect_only", false),
      ms::MkSwitch("render.denoise.passes", false),
      ms::MkSwitch("render.fast_gi", false),
      ms::MkSwitch("render.sampling.adaptive", true),
      ms::MkReal("render.time_limit_seconds", 0, 0, 86400, false),
      ms::MkSwitch("render.persistent_data", false),
      ms::MkChoice("render.subsurface.method", {"random_walk", "burley"}, "random_walk"),
      ms::MkChoice("render.hair.model", {"chiang", "huang"}, "chiang"),
      ms::MkChoice("render.displacement.method", {"bump", "displacement", "both"}, "bump"),
      ms::MkReal("render.shadow_terminator.offset", 0, 0, 1, false),
      ms::MkChoice("render.hair.shape", {"ribbon", "thick"}, "ribbon"),
      ms::MkChoice("render.volume.sampling", {"distance", "equiangular", "multiple"}, "distance"),
      ms::MkSwitch("render.light_portal", false),
      ms::MkSwitch("render.denoise.data", false),
      ms::MkSwitch("render.texture_cache", false),
      ms::MkSwitch("render.adaptive_subdivision", false),
      ms::MkReal("render.dicing.rate", 1, 0.1, 1000, false),
      ms::MkSwitch("render.motion_blur.camera", false),
      ms::MkSwitch("render.motion_blur.object", false),
      ms::MkSwitch("render.motion_blur.deformation", false),
      ms::MkSwitch("render.eevee.screen_space_tracing", false),
      ms::MkSwitch("render.eevee.horizon_scan", false),
      ms::MkSwitch("render.eevee.volumetrics", false),
      ms::MkSwitch("render.eevee.subsurface", true),
      ms::MkChoice("render.eevee.transparency_mode", {"blend", "hashed", "clip"}, "hashed"),
      ms::MkChoice("render.eevee.displacement_mode", {"bump", "displacement", "both"}, "bump"),
      ms::MkChoice("render.eevee.shadow_method", {"map", "ray_traced"}, "map"),
      ms::MkReal("render.eevee.film_filter_width", 1.5, 0, 10, false),
      ms::MkReal("render.eevee.overscan_percent", 0, 0, 50, false),
      ms::MkSwitch("render.eevee.legacy_bloom", false),
      ms::MkSwitch("render.eevee.legacy_contact_shadows", false),
      ms::MkSwitch("render.eevee.legacy_soft_shadows", false),
      ms::MkSwitch("render.eevee.legacy_indirect_lighting", false),
      ms::MkSwitch("render.eevee.legacy_reflections", false),
      ms::MkChoice("render.output.image_format", {"png", "jpeg", "tiff", "exr", "bmp"}, "png"),
      ms::MkChoice("render.output.stereo_format", {"side_by_side", "top_bottom", "interlace", "anaglyph"}, "side_by_side"),
      ms::MkSwitch("render.metadata_display", false),
      ms::MkChoice("render.bake.type", {"combined", "ao", "shadow", "normal", "uv", "roughness", "emit"}, "combined"),
      ms::MkWhole("render.lightgroups.count", 0, 0, 32),
      ms::MkSwitch("render.debug_passes", false),
      ms::MkSwitch("render.passes.lighting_components", false),
      ms::MkSwitch("render.multiview", false),
      ms::MkSwitch("render.freestyle_lines", false),
      ms::MkSwitch("render.line_art", false),
      ms::MkSwitch("render.light_linking", false),
      ms::MkChoice("render.engine", {"cycles", "eevee", "workbench"}, "cycles"),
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

// Effect of render.time_limit_seconds: a limit of zero means no limit; otherwise rendering stops once the elapsed seconds reach the limit.
inline bool TimeLimitReached(double elapsed_seconds, double limit_seconds) {
  if (limit_seconds <= 0) return false;
  return elapsed_seconds >= limit_seconds;
}

// Effect of render.eevee.overscan_percent: the film is padded on every side by the given percent of its own width (left and right) and of its
// own height (top and bottom), each margin rounded up to a whole pixel, so the padded size is the size plus twice the margin.
inline void PaddedFilm(int width, int height, double overscan_percent, int& padded_width, int& padded_height) {
  const int mx = static_cast<int>(std::ceil(width * overscan_percent / 100.0));
  const int my = static_cast<int>(std::ceil(height * overscan_percent / 100.0));
  padded_width = width + 2 * mx;
  padded_height = height + 2 * my;
}

}  // namespace dino8::kernel::renderqualityninety
