#pragma once

// Typed viewport workflow settings (header only, namespace dino8::kernel::viewworkflowninetynine).
// The declaration of one setting (key, kind, default, accepted values) and the reading of typed text come from the typed settings table of
// model_settings_table.h, which this header includes: Spec, the Mk builders and Canonical decide what a text means. This header adds its own
// list of viewport settings (overlays, gizmos, snapping and shading choices), a Store that holds one value per setting
// (Set takes typed text and refuses every text the table refuses with a message naming the setting; each changed value is journaled so Undo and
// Redo walk it; Save writes one "key=value" line per setting in key order; Load reads such text back and counts the lines it cannot apply),
// and one closed-form effect of a setting: the blend of a preview value with the world value.

#include <cmath>
#include <cstddef>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/model_settings_table.h"

namespace dino8::kernel::viewworkflowninetynine {

namespace ms = dino8::kernel::modelsettings;
using ms::MkChoice;
using ms::MkReal;
using ms::MkSwitch;
using ms::MkWhole;

inline std::vector<ms::Spec> BuildRegistry() {
  return {
      MkSwitch("view.overlay.grid_floor", true),
      MkSwitch("view.overlay.axes", true),
      MkSwitch("view.overlay.text_info", true),
      MkSwitch("view.overlay.statistics", false),
      MkSwitch("view.overlay.cursor_3d", true),
      MkSwitch("view.overlay.annotations", true),
      MkSwitch("view.overlay.extras", true),
      MkSwitch("view.overlay.outline_selected", true),
      MkSwitch("view.overlay.motion_tracking", false),
      MkSwitch("view.overlay.object_origins", true),
      MkSwitch("view.overlay.object_origins_all", false),
      MkSwitch("view.overlay.fade_inactive", false),
      MkSwitch("view.overlay.wireframe", false),
      MkSwitch("view.overlay.face_orientation", false),
      MkSwitch("view.overlay.hdri_preview", false),
      MkSwitch("view.overlay.vertex_normals", false),
      MkSwitch("view.overlay.split_normals", false),
      MkSwitch("view.overlay.face_normals", false),
      MkSwitch("view.overlay.indices", false),
      MkSwitch("view.overlay.edge_angle", false),
      MkSwitch("view.overlay.face_area", false),
      MkSwitch("view.overlay.edit_seams", true),
      MkSwitch("view.overlay.edit_sharp", true),
      MkSwitch("view.overlay.edit_crease", true),
      MkSwitch("view.overlay.edit_bevel", true),
      MkSwitch("view.overlay.edit_freestyle", false),
      MkSwitch("view.overlay.edit_weights", false),
      MkSwitch("view.gizmo.navigate", true),
      MkSwitch("view.gizmo.active_tools", true),
      MkSwitch("view.gizmo.active_object", true),
      MkSwitch("view.gizmo.object_move", false),
      MkSwitch("view.gizmo.object_rotate", false),
      MkSwitch("view.gizmo.object_scale", false),
      MkSwitch("edit.snap.enabled", false),
      MkSwitch("edit.snap.affect_move", true),
      MkSwitch("edit.snap.affect_rotate", false),
      MkSwitch("edit.snap.affect_scale", false),
      MkSwitch("edit.snap.backface_culling", false),
      MkSwitch("edit.snap.include_active", true),
      MkSwitch("edit.snap.include_edited", true),
      MkSwitch("edit.snap.include_non_edited", true),
      MkSwitch("edit.snap.include_not_selectable", false),
      MkSwitch("edit.snap.selectable_only", true),
      MkChoice("view.shading.mode", {"wireframe", "solid", "material_preview", "rendered"}, "solid"),
      MkChoice("view.shading.light", {"studio", "matcap", "flat"}, "studio"),
      MkChoice("view.shading.color_type", {"material", "object", "attribute", "single", "random"}, "material"),
      MkChoice("view.shading.background", {"theme", "world", "viewport"}, "theme"),
      MkReal("view.shading.hdri_world_opacity", 0, 0, 1, false),
      MkReal("view.shading.wireframe_opacity", 1, 0.1, 1, true),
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

// Effect of view.shading.hdri_world_opacity: the value shown for a picture element is the stored opacity times the preview value plus one minus
// the opacity times the world value, so opacity 0 shows only the world and opacity 1 only the preview.
inline double BlendWithWorld(double preview, double world, double opacity) {
  return opacity * preview + (1.0 - opacity) * world;
}

}  // namespace dino8::kernel::viewworkflowninetynine
