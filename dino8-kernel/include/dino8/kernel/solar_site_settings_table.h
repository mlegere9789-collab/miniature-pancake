#pragma once

// Typed sun, shadow, wind and site settings table (header only, namespace dino8::kernel::solarsitesettings). It reuses the setting kinds, the
// builders and the text checker of model_settings_table.h (Spec, Mk*, Canonical) and adds its own registry of sun, shadow, wind, sky, light and site
// option settings. Model::Set takes the text a person types, checks it against the setting's declared rules, stores the
// canonical spelling and refuses anything else with a message naming the setting; each change that alters a value is journaled so
// Undo and Redo walk it back and forth; Save writes one "key=value" line per setting in key order; Load reads such text back and
// counts the lines it could not apply.

#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/model_settings_table.h"

namespace dino8::kernel::solarsitesettings {

namespace ms = dino8::kernel::modelsettings;

inline std::vector<ms::Spec> BuildRegistry() {
  return {
      ms::MkChoice("cshadow.mode", {"cast_and_receive", "cast", "receive", "none"}, "cast_and_receive"),
      ms::MkReal("cloud.shadow_strength", 0.5, 0, 1, false),
      ms::MkSwitch("glass.tinted_shadow", true),
      ms::MkSwitch("layer.pass_shadow_catcher", false),
      ms::MkSwitch("layout.viewport_shadows", false),
      ms::MkChoice("light.show", {"both", "daylight", "artificial"}, "both"),
      ms::MkSwitch("light.cast_shadows", true),
      ms::MkSwitch("mass.visible", false),
      ms::MkSwitch("object.cast_shadow", true),
      ms::MkSwitch("object.display_shadow", false),
      ms::MkSwitch("object.shadow_catcher", false),
      ms::MkWhole("shadow.intensity", 50, 1, 100),
      ms::MkChoice("shadow.quality", {"low", "medium", "high", "ultra"}, "medium"),
      ms::MkReal("shadow_plane.location", 0, -1000000, 1000000, false),
      ms::MkReal("site.contour_interval", 1, 0, 1000, true),
      ms::MkReal("site.latitude", 0, -90, 90, false),
      ms::MkReal("site.longitude", 0, -180, 180, false),
      ms::MkReal("site.north_angle", 0, 0, 360, false),
      ms::MkChoice("site.position_mode", {"origin", "project_base", "survey_point"}, "origin"),
      ms::MkText("site.weather_station", "unset", 64, false),
      ms::MkReal("sky.haze", 0.2, 0, 1, false),
      ms::MkReal("sky.star_sun_altitude", -12, -90, 0, false),
      ms::MkSwitch("sun.shadows_visible", false),
      ms::MkChoice("sun.study_type", {"still", "single_day", "multi_day"}, "still"),
      ms::MkReal("sun.view_azimuth", 180, 0, 360, false),
      ms::MkSwitch("viewport.solid_shadows", false),
      ms::MkSwitch("wind.leaf_follows_strength", true),
      ms::MkReal("wind.grass_strength", 0.5, 0, 1, false),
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

}  // namespace dino8::kernel::solarsitesettings
