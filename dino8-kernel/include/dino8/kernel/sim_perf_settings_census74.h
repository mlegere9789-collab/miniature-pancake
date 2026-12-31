#pragma once

// Typed settings of the physics (force fields, cloth, soft body, fluid, rigid body, dynamic paint, particles, boids) and the
// system-performance preferences (compute device, audio, textures, text drawing), header only, namespace
// dino8::kernel::simperfsettings. The kinds, the text rules and the canonical spellings are those of the shared typed table in
// model_settings_table.h (modelsettings::Spec and modelsettings::Canonical); this header only adds its own list of declared
// settings and a store over that list. Store::Set takes typed text, stores the canonical spelling, and refuses anything else with a
// message naming the setting while leaving the stored value alone. A change that alters a value is journaled for Undo and Redo;
// Save writes one "key=value" line per setting in key order and Load reads such text back, counting the lines it could not apply.

#include <cstddef>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/model_settings_table.h"

namespace dino8::kernel::simperfsettings {

namespace base = dino8::kernel::modelsettings;

// The declared settings. Names, words, bounds and defaults are this project's own definitions.
inline std::vector<base::Spec> BuildRegistry() {
  using base::MkChoice;
  using base::MkReal;
  using base::MkSwitch;
  using base::MkText;
  using base::MkWhole;
  return {
      MkReal("physics.force_field.strength", 1, -1000000, 1000000, false),
      MkChoice("physics.force_field.type", {"force", "wind", "magnetic", "lennard_jones", "texture", "curve_guide", "boid", "fluid_flow"}, "force"),
      MkSwitch("physics.cloth.sewing", false),
      MkSwitch("physics.cloth.internal_springs", false),
      MkSwitch("physics.cloth.dynamic_mesh", false),
      MkSwitch("physics.soft_body.self_collision", false),
      MkChoice("physics.fluid.flow_role", {"inflow", "outflow", "geometry"}, "inflow"),
      MkSwitch("physics.fluid.effector", false),
      MkChoice("physics.fluid.domain_type", {"gas", "liquid"}, "gas"),
      MkSwitch("physics.fluid.adaptive_domain", false),
      MkReal("physics.fluid.diffusion", 1, 0, 100, true),
      MkSwitch("physics.fluid.guides", false),
      MkSwitch("physics.fluid.surface_mesh", false),
      MkChoice("physics.fluid.secondary_particles", {"none", "spray", "foam", "bubbles"}, "none"),
      MkChoice("physics.fluid.cache_mode", {"replay", "modular", "all"}, "replay"),
      MkChoice("physics.rigid_body.type", {"active", "passive"}, "active"),
      MkSwitch("physics.rigid_body.constraint", false),
      MkChoice("physics.rigid_body.constraint_type", {"fixed", "point", "hinge", "slider", "piston", "generic", "generic_spring"}, "fixed"),
      MkSwitch("physics.paint.canvas", false),
      MkSwitch("physics.paint.brush", false),
      MkChoice("physics.paint.surface_format", {"image_sequence", "vertex"}, "image_sequence"),
      MkChoice("physics.paint.effect", {"none", "spread", "drip", "shrink"}, "none"),
      MkChoice("physics.particles.type", {"emitter", "hair"}, "emitter"),
      MkWhole("physics.particles.count", 1000, 1, 10000000),
      MkChoice("physics.particles.rotation_mode", {"none", "normal", "velocity", "global_x", "global_y", "global_z"}, "none"),
      MkChoice("physics.particles.physics", {"none", "newtonian", "keyed", "boids", "fluid"}, "newtonian"),
      MkChoice("physics.particles.render_as", {"none", "halo", "line", "path", "object", "collection", "billboard"}, "halo"),
      MkChoice("physics.particles.children", {"none", "simple", "interpolated"}, "none"),
      MkReal("physics.particles.gravity_weight", 1, -200, 200, false),
      MkSwitch("physics.particles.hair_dynamics", false),
      MkText("physics.particles.density_group", "Density", 64, false),
      MkChoice("physics.boids.rule", {"goal", "avoid", "avoid_collision", "separate", "flock", "follow_leader", "average_speed", "fight"}, "separate"),
      MkText("physics.particles.texture_slot", "", 64, true),
      MkChoice("prefs.system.compute_device", {"none", "cuda", "optix", "hip", "oneapi", "metal"}, "none"),
      MkChoice("prefs.system.audio_backend", {"none", "sdl", "openal", "jack", "pulse", "wasapi", "coreaudio"}, "none"),
      MkChoice("prefs.system.audio_sample_format", {"u8", "s16", "s24", "s32", "float32", "float64"}, "s16"),
      MkSwitch("prefs.system.texture_mipmaps", true),
      MkChoice("prefs.system.text_smoothing", {"none", "slight", "full", "auto"}, "slight"),
  };
}

inline const std::vector<base::Spec>& Registry() {
  static const std::vector<base::Spec> r = BuildRegistry();
  return r;
}

inline const base::Spec* FindSpec(const std::string& key) {
  for (const base::Spec& s : Registry())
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
    const base::Spec* sp = FindSpec(key);
    if (!sp) { msg = key + ": no such setting"; return false; }
    std::string canon;
    if (!base::Canonical(*sp, text, canon, msg)) return false;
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
      const std::string t = base::TrimBlanks(line);
      if (t.empty() || t[0] == '#') continue;
      const size_t eq = t.find('=');
      if (eq == std::string::npos) { ++bad; continue; }
      const base::Spec* sp = FindSpec(base::TrimBlanks(t.substr(0, eq)));
      std::string canon, msg;
      if (!sp || !base::Canonical(*sp, t.substr(eq + 1), canon, msg)) { ++bad; continue; }
      values_[sp->key] = canon;
    }
    return bad;
  }

 private:
  struct Change {
    std::string key, before, after;
  };
  void Reset() {
    for (const base::Spec& s : Registry()) values_[s.key] = s.def;
    journal_.clear();
    cursor_ = 0;
  }
  std::map<std::string, std::string> values_;
  std::vector<Change> journal_;
  size_t cursor_ = 0;
};

}  // namespace dino8::kernel::simperfsettings
