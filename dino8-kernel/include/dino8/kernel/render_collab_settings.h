#pragma once

// Typed render, review and collaboration settings (header only, namespace dino8::kernel::rendercollab).
// Builds on the typed settings table of model_settings_table.h (Spec, the Mk builders and Canonical, which checks one typed text
// against a setting's declared rules and gives its canonical spelling). Store keeps one value per declared setting, journals every
// change so Undo and Redo walk it back and forth, writes and reads "key=value" text, resets one group (the part of the key before
// the first dot) or everything as a single undoable step, and keeps named presets: a preset is a snapshot of all values taken by
// SavePreset, applied by LoadPreset as a single undoable step, renamed by RenamePreset and removed by DeletePreset.

#include <cstddef>
#include <cstdlib>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/model_settings_table.h"

namespace dino8::kernel::rendercollab {

namespace ms = dino8::kernel::modelsettings;

inline std::vector<ms::Spec> BuildRegistry() {
  return {
      ms::MkReal("camera.focus_distance", 5, 0, 1000000, true),
      ms::MkSwitch("camera.link_host_to_render", true),
      ms::MkReal("material.bevel_radius", 0, 0, 100, false),
      ms::MkReal("sky.hdri_rotation", 0, -360, 360, false),
      ms::MkWhole("foliage.grass_density", 40, 0, 100),
      ms::MkChoice("environment.preset", {"interior", "exterior", "night", "studio"}, "exterior"),
      ms::MkChoice("weather.mode", {"auto", "clear", "rain", "snow", "fog"}, "auto"),
      ms::MkChoice("export.id_pass", {"off", "flat_colours", "layered"}, "off"),
      ms::MkReal("video.draft_scale", 0.25, 0.05, 1, false),
      ms::MkReal("enhance.strength", 0.5, 0, 1, false),
      ms::MkReal("grade.bloom", 0.1, 0, 1, false),
      ms::MkSwitch("capture.refine_in_background", true),
      ms::MkSwitch("viewer.allow_scene_save", false),
      ms::MkReal("sound.master_volume", 1, 0, 1, false),
      ms::MkText("general.interface_language", "en", 16, false),
      ms::MkReal("water.wave_height", 0.5, 0, 50, false),
      ms::MkReal("effects.wind_speed", 2, 0, 100, false),
      ms::MkChoice("queue.output_format", {"png", "jpeg", "exr", "mp4"}, "png"),
      ms::MkReal("decal.opacity", 1, 0, 1, false),
      ms::MkWhole("share.upload_limit_mb", 100, 1, 2000),
      ms::MkChoice("review.participant_role", {"viewer", "commenter", "editor"}, "viewer"),
      ms::MkWhole("sun.study_first_day", 172, 1, 366),
      ms::MkSwitch("export.png_include_legend", true),
      ms::MkSwitch("export.stamp_settings", true),
      ms::MkColour("palette.function_colour", "#4F81BD"),
      ms::MkReal("legend.scale", 1, 0.25, 4, false),
      ms::MkReal("street.curve_radius", 50, 0, 100000, true),
      ms::MkChoice("building.terrain_step_rule", {"none", "per_floor", "per_building"}, "none"),
      ms::MkText("proposal.name", "Proposal 1", 80, false),
      ms::MkText("element.custom_name", "", 80, true),
      ms::MkText("site.name", "Site 1", 80, false),
      ms::MkChoice("collab.member_role", {"viewer", "commenter", "editor", "admin"}, "viewer"),
      ms::MkText("collab.company_name", "", 80, true),
      ms::MkChoice("share.link_access", {"none", "view", "comment", "edit"}, "none"),
      ms::MkChoice("issue.status", {"open", "in_progress", "resolved", "closed"}, "open"),
      ms::MkText("issue.type", "General", 48, false),
      ms::MkChoice("export.table_format", {"csv", "xlsx"}, "csv"),
      ms::MkChoice("analysis.run_mode", {"rapid", "detailed"}, "rapid"),
      ms::MkSwitch("share.inherit_permissions", true),
      ms::MkSwitch("exchange.access_follows_project", true),
      ms::MkWhole("review.step_count", 1, 1, 12),
      ms::MkReal("analysis.daylight_target", 2, 0, 100, false),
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

inline std::string GroupOf(const std::string& key) { return key.substr(0, key.find('.')); }

// A preset name: 1 to 32 bytes after blanks are trimmed, no control characters and no equals sign.
inline bool PresetNameOk(const std::string& name) {
  if (name.empty() || name.size() > 32) return false;
  for (char c : name)
    if (static_cast<unsigned char>(c) < 0x20 || c == 0x7f || c == '=') return false;
  return true;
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
    Push({{key, cur, canon}});
    cur = canon;
    return true;
  }

  bool Undo() {
    if (cursor_ == 0) return false;
    --cursor_;
    for (const Change& c : journal_[cursor_]) values_[c.key] = c.before;
    return true;
  }
  bool Redo() {
    if (cursor_ >= journal_.size()) return false;
    for (const Change& c : journal_[cursor_]) values_[c.key] = c.after;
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

  // The names of the declared groups in the order of their first setting.
  static std::vector<std::string> Groups() {
    std::vector<std::string> out;
    for (const ms::Spec& s : Registry()) {
      const std::string g = GroupOf(s.key);
      bool seen = false;
      for (const std::string& x : out) seen = seen || x == g;
      if (!seen) out.push_back(g);
    }
    return out;
  }

  // Returns every setting of one group to its default as one undoable step; false (and a message) when no such group is declared.
  bool ResetGroup(const std::string& group, std::string& msg) {
    bool known = false;
    for (const ms::Spec& s : Registry()) known = known || GroupOf(s.key) == group;
    if (!known) { msg = group + ": no such group"; return false; }
    std::vector<Change> step;
    for (const ms::Spec& s : Registry()) {
      if (GroupOf(s.key) != group) continue;
      std::string& cur = values_[s.key];
      if (cur != s.def) { step.push_back({s.key, cur, s.def}); cur = s.def; }
    }
    if (!step.empty()) Push(step);
    return true;
  }

  // Returns every setting to its default as one undoable step.
  void ResetAll() {
    std::vector<Change> step;
    for (const ms::Spec& s : Registry()) {
      std::string& cur = values_[s.key];
      if (cur != s.def) { step.push_back({s.key, cur, s.def}); cur = s.def; }
    }
    if (!step.empty()) Push(step);
  }

  // Presets.
  std::vector<std::string> PresetNames() const {
    std::vector<std::string> out;
    for (const auto& kv : presets_) out.push_back(kv.first);
    return out;
  }
  bool SavePreset(const std::string& raw, std::string& msg) {
    const std::string name = ms::TrimBlanks(raw);
    if (!PresetNameOk(name)) { msg = "preset name: 1 to 32 characters without control characters or '='"; return false; }
    if (presets_.count(name)) { msg = name + ": a preset with this name exists"; return false; }
    presets_[name] = values_;
    return true;
  }
  bool LoadPreset(const std::string& raw, std::string& msg) {
    const std::string name = ms::TrimBlanks(raw);
    auto it = presets_.find(name);
    if (it == presets_.end()) { msg = name + ": no such preset"; return false; }
    std::vector<Change> step;
    for (const auto& kv : it->second) {
      std::string& cur = values_[kv.first];
      if (cur != kv.second) { step.push_back({kv.first, cur, kv.second}); cur = kv.second; }
    }
    if (!step.empty()) Push(step);
    return true;
  }
  bool RenamePreset(const std::string& from_raw, const std::string& to_raw, std::string& msg) {
    const std::string from = ms::TrimBlanks(from_raw), to = ms::TrimBlanks(to_raw);
    auto it = presets_.find(from);
    if (it == presets_.end()) { msg = from + ": no such preset"; return false; }
    if (!PresetNameOk(to)) { msg = "preset name: 1 to 32 characters without control characters or '='"; return false; }
    if (presets_.count(to)) { msg = to + ": a preset with this name exists"; return false; }
    presets_[to] = it->second;
    presets_.erase(from);
    return true;
  }
  bool DeletePreset(const std::string& raw, std::string& msg) {
    const std::string name = ms::TrimBlanks(raw);
    if (presets_.erase(name) == 0) { msg = name + ": no such preset"; return false; }
    return true;
  }

 private:
  struct Change {
    std::string key, before, after;
  };
  void Push(std::vector<Change> step) {
    journal_.resize(cursor_);
    journal_.push_back(std::move(step));
    cursor_ = journal_.size();
  }
  void Reset() {
    for (const ms::Spec& s : Registry()) values_[s.key] = s.def;
    journal_.clear();
    cursor_ = 0;
  }
  std::map<std::string, std::string> values_;
  std::map<std::string, std::map<std::string, std::string>> presets_;
  std::vector<std::vector<Change>> journal_;
  size_t cursor_ = 0;
};

}  // namespace dino8::kernel::rendercollab
