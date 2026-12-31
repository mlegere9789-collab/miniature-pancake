#pragma once

// Typed settings of the preferences, editing, keyframing, animation, keymap, save, file path, extension, development, viewport and theme
// groups plus a few material and render options (header only, namespace dino8::kernel::blenderprefsetup). It reuses the setting kinds and
// the text rules of model_settings_table.h (Spec, Canonical and the Mk builders) and adds its own declared list plus a Model class over
// that list: Set takes the text a person types, checks it against the declared rules, stores the canonical spelling and refuses anything
// else with a message naming the setting; every change that alters a value is journaled so Undo and Redo walk it back and forth; Save
// writes one "key=value" line per setting in key order and Load reads such text back (counting the lines it could not apply).

#include <cstddef>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/model_settings_table.h"

namespace dino8::kernel::blenderprefsetup {

using modelsettings::Kind;
using modelsettings::Spec;

inline std::vector<Spec> BuildRegistry() {
  using namespace modelsettings;
  return {
      MkSwitch("animation.allow_negative_frames", false),
      MkSwitch("animation.play_auto_frame_rate", false),
      MkSwitch("duplicate.armature", false),
      MkSwitch("duplicate.curve", false),
      MkSwitch("duplicate.lattice", false),
      MkSwitch("duplicate.light", false),
      MkSwitch("duplicate.material", false),
      MkSwitch("duplicate.mesh", false),
      MkChoice("edit.align_to", {"world", "view", "cursor"}, "world"),
      MkSwitch("edit.auto_merge", false),
      MkSwitch("edit.global_undo", true),
      MkWhole("edit.mouse_drag_threshold", 3, 0, 1000),
      MkSwitch("edit.new_objects_enter_edit_mode", true),
      MkSwitch("edit.release_confirms", false),
      MkWhole("edit.tablet_drag_threshold", 10, 0, 1000),
      MkWhole("edit.undo_memory_limit_mb", 0, 0, 4096),
      MkWhole("experimental.debug_value", 0, 0, 255),
      MkSwitch("experimental.new_features", false),
      MkSwitch("extensions.allow_online_access", false),
      MkSwitch("extensions.check_updates_on_start", false),
      MkReal("fcurve.unselected_opacity", 0.25, 0.1, 1.0, false),
      MkSwitch("keyframes.auto_keying", false),
      MkSwitch("keyframes.only_insert_needed", false),
      MkSwitch("keyframes.visual_keying", false),
      MkChoice("keymap.cursor_placement", {"click", "drag"}, "click"),
      MkSwitch("keymap.extra_shading_pie", false),
      MkChoice("keymap.gizmo_action", {"tweak", "select"}, "tweak"),
      MkSwitch("keymap.industry_compatible", false),
      MkChoice("keymap.preset", {"default", "industry", "legacy"}, "default"),
      MkChoice("keymap.spacebar_action", {"play", "tools", "search"}, "play"),
      MkChoice("keymap.tool_keys", {"direct", "modifier"}, "direct"),
      MkSwitch("keymap.use_alt_tab", false),
      MkChoice("material.link", {"data", "object"}, "data"),
      MkReal("material.viewport_metallic", 0.0, 0.0, 1.0, false),
      MkReal("material.viewport_roughness", 0.4, 0.0, 1.0, true),
      MkText("paths.animation_player", "", 120, true),
      MkChoice("paths.animation_player_preset", {"internal", "external", "custom"}, "internal"),
      MkText("paths.i18n_branches", "", 120, true),
      MkText("paths.image_editor", "", 120, true),
      MkText("paths.render_output", "render", 120, false),
      MkText("paths.scripts", "", 120, true),
      MkText("paths.sounds", "", 120, true),
      MkText("paths.temporary_files", "temp", 120, true),
      MkSwitch("render.fast_gi", false),
      MkWhole("render.final_memory_cache_mb", 0, 0, 65536),
      MkSwitch("render.simplify_grease_pencil", true),
      MkSwitch("save.auto_execution", false),
      MkSwitch("save.auto_save", true),
      MkWhole("save.auto_save_minutes", 2, 1, 60),
      MkWhole("save.backup_versions", 1, 0, 32),
      MkSwitch("save.compress_file", false),
      MkSwitch("save.default_relative_paths", true),
      MkChoice("save.file_preview", {"none", "screenshot", "auto"}, "auto"),
      MkSwitch("save.load_ui", true),
      MkSwitch("save.trusted_source", false),
      MkColour("theme.node_editor_background", "#303030"),
      MkChoice("theme.preset", {"default", "light", "dark", "high_contrast"}, "default"),
      MkColour("theme.viewport_3d_background", "#3D3D3D"),
      MkWhole("viewport.gizmo_size_navigate", 80, 20, 200),
      MkWhole("viewport.object_origin_size", 12, 1, 100),
  };
}

inline const std::vector<Spec>& Registry() {
  static const std::vector<Spec> r = BuildRegistry();
  return r;
}

inline const Spec* FindSpec(const std::string& key) {
  for (const Spec& s : Registry())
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
    const Spec* sp = FindSpec(key);
    if (!sp) { msg = key + ": no such setting"; return false; }
    std::string canon;
    if (!modelsettings::Canonical(*sp, text, canon, msg)) return false;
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
      const std::string t = modelsettings::TrimBlanks(line);
      if (t.empty() || t[0] == '#') continue;
      const size_t eq = t.find('=');
      if (eq == std::string::npos) { ++bad; continue; }
      const Spec* sp = FindSpec(modelsettings::TrimBlanks(t.substr(0, eq)));
      std::string canon, msg;
      if (!sp || !modelsettings::Canonical(*sp, t.substr(eq + 1), canon, msg)) { ++bad; continue; }
      values_[sp->key] = canon;
    }
    return bad;
  }

 private:
  struct Change {
    std::string key, before, after;
  };
  void Reset() {
    for (const Spec& s : Registry()) values_[s.key] = s.def;
    journal_.clear();
    cursor_ = 0;
  }
  std::map<std::string, std::string> values_;
  std::vector<Change> journal_;
  size_t cursor_ = 0;
};

}  // namespace dino8::kernel::blenderprefsetup
