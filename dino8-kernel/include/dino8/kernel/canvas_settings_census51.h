#pragma once

// Typed settings of the node-canvas display and the 3D-view options of Dino 8 (header only, namespace dino8::kernel::censusfiftyonesettings).
// It reuses the setting kinds, the Spec record, the builders and the checking function Canonical of model_settings_table.h
// (namespace dino8::kernel::modelsettings) and adds its own table of settings and its own store. The store takes the text a person
// types, checks it against the setting's declared rules, keeps the canonical spelling, refuses anything else with a message that names the
// setting and leaves the stored value as it was, journals every change for Undo and Redo, writes one "key=value" line per setting in key
// order (Save) and reads such text back (Load, which counts the lines it could not apply). Every name, range and default is a choice of
// this table, made from the wording of the Register rows.

#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/model_settings_table.h"

namespace dino8::kernel::censusfiftyonesettings {

namespace ms = dino8::kernel::modelsettings;

inline std::vector<ms::Spec> BuildRegistry() {
  return {
      ms::MkSwitch("canvas.draw_icons", false),
      ms::MkSwitch("canvas.full_names", false),
      ms::MkSwitch("canvas.fancy_wires", true),
      ms::MkChoice("canvas.preview_mode", {"off", "wireframe", "shaded"}, "shaded"),
      ms::MkSwitch("canvas.preview_selected_only", false),
      ms::MkSwitch("canvas.widgets", true),
      ms::MkSwitch("mouse.middle_popup", true),
      ms::MkSwitch("track.orthogonal", true),
      ms::MkSwitch("track.cplane_axes", true),
      ms::MkSwitch("texture.mipmaps", true),
      ms::MkWhole("texture.anisotropy", 4, 1, 16),
      ms::MkSwitch("view.gpu_tessellation", true),
      ms::MkSwitch("texture.compression", false),
      ms::MkSwitch("file.locking", true),
      ms::MkSwitch("file.reload_linked", false),
      ms::MkSwitch("view.world_axes_icon", true),
      ms::MkSwitch("mesh.jagged_seams", false),
      ms::MkSwitch("mesh.simple_planes", false),
      ms::MkChoice("dim.arrowhead", {"solid", "open", "rectangle", "long_triangle", "long_open"}, "solid"),
      ms::MkColour("dim.line_color", "#000000"),
      ms::MkColour("dim.text_mask_color", "#FFFFFF"),
      ms::MkSwitch("render.channels", false),
      ms::MkSwitch("render.denoiser", true),
      ms::MkSwitch("snap.strack", true),
      ms::MkSwitch("snap.tangent_from", false),
      ms::MkSwitch("snap.perpendicular_from", false),
      ms::MkSwitch("display.ambient_occlusion", false),
      ms::MkSwitch("display.silhouettes", false),
      ms::MkReal("viewport.rotation", 0, -180, 180, false),
      ms::MkColour("material.base_color", "#CCCCCC"),
      ms::MkReal("material.metallic", 0, 0, 1, false),
      ms::MkReal("material.roughness", 0.5, 0, 1, false),
      ms::MkReal("material.opacity", 1, 0, 1, false),
      ms::MkReal("material.ior", 1.5, 1, 3, false),
      ms::MkReal("material.emission", 0, 0, 1000, false),
      ms::MkText("material.bump_map", "", 64, true),
      ms::MkSwitch("environment.use_background", true),
      ms::MkSwitch("environment.use_skylight", true),
      ms::MkSwitch("environment.use_reflection", true),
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

}  // namespace dino8::kernel::censusfiftyonesettings
