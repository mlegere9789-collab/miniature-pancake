#pragma once

// Interface and input preferences, and the keyboard shortcut table (header only, namespace dino8::kernel::uipreferences).
//
// PreferenceModel is a typed settings model for the interface, navigation-input and keymap preferences: it uses the setting kinds and
// the canonical-spelling rules of dino8/kernel/model_settings_table.h (the table the model-info settings use) with its own list of
// declared settings. Set takes typed text, stores the canonical spelling or refuses with a message naming the setting; changes are
// journaled for Undo and Redo; Save writes one "key=value" line per setting in key order and Load reads such text back.
//
// ShortcutTable maps key chords ("Ctrl+Shift+V", "F9") to command ids. A chord is written with any letter case, blanks around the
// parts and any order of the modifiers Ctrl, Alt and Shift followed by one key; it is stored in the canonical spelling
// (Ctrl+Alt+Shift+Key, key spelled as in KeyNames). A chord holds one command; a command may hold several chords. Bind refuses an
// unknown command, a malformed chord and a chord held by another command; every change is journaled for Undo and Redo; Save writes one
// "chord=command" line per binding in chord order and Load replaces all bindings with the lines of the text.

#include <algorithm>
#include <cstddef>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/model_settings_table.h"

namespace dino8::kernel::uipreferences {

namespace ms = dino8::kernel::modelsettings;

// ------------------------------------------------------------------------------------------------------------ preferences

inline std::vector<ms::Spec> BuildPreferenceRegistry() {
  return {
      ms::MkSwitch("ui.python_tooltips", false),
      ms::MkSwitch("ui.translate_tooltips", true),
      ms::MkSwitch("ui.translate_new_names", true),
      ms::MkSwitch("ui.splash_screen", true),
      ms::MkSwitch("ui.status_scene_stats", false),
      ms::MkSwitch("ui.status_memory", false),
      ms::MkSwitch("ui.status_version", false),
      ms::MkSwitch("ui.region_overlap", true),
      ms::MkChoice("ui.color_picker_style", {"ring", "disc", "square"}, "ring"),
      ms::MkWhole("ui.eyedropper_sample_size", 1, 1, 128),
      ms::MkChoice("ui.text_rendering", {"none", "light", "full"}, "light"),
      ms::MkSwitch("input.emulate_middle_button", false),
      ms::MkSwitch("input.continuous_grab", true),
      ms::MkWhole("input.drag_threshold", 3, 0, 200),
      ms::MkWhole("input.double_click_ms", 350, 1, 2000),
      ms::MkSwitch("input.reverse_wheel_zoom", false),
      ms::MkSwitch("input.zoom_to_cursor", false),
      ms::MkSwitch("input.orbit_around_selection", false),
      ms::MkSwitch("input.auto_perspective", true),
      ms::MkChoice("input.orbit_method", {"turntable", "trackball"}, "turntable"),
      ms::MkSwitch("input.invert_zoom_drag", false),
      ms::MkChoice("input.tablet_api", {"native", "ink", "auto"}, "auto"),
      ms::MkReal("input.pressure_threshold", 0, 0, 1, false),
      ms::MkReal("input.pressure_softness", 0.5, 0, 1, false),
      ms::MkReal("input.ndof_sensitivity", 1, 0, 10, true),
      ms::MkReal("input.ndof_deadzone", 0.1, 0, 1, false),
      ms::MkChoice("input.ndof_navigate_method", {"free", "orbit"}, "free"),
      ms::MkChoice("input.ndof_rotate_method", {"turntable", "trackball"}, "trackball"),
      ms::MkSwitch("input.ndof_show_guide", true),
      ms::MkSwitch("input.fly_mouse_reverse", false),
      ms::MkReal("input.walk_mouse_speed", 1, 0, 100, true),
      ms::MkReal("input.walk_speed", 4, 0, 100, true),
      ms::MkReal("input.walk_speed_factor", 5, 1, 20, false),
      ms::MkReal("input.walk_gravity", 9.81, 0, 100, false),
      ms::MkReal("input.walk_jump_height", 0.4, 0, 100, false),
      ms::MkReal("input.walk_view_height", 1.6, 0, 100, true),
      ms::MkReal("input.walk_teleport_time", 0.2, 0, 10, false),
      ms::MkSwitch("input.walk_use_gravity", false),
      ms::MkSwitch("input.walk_mouse_reverse", false),
      ms::MkChoice("keymap.select_with", {"left", "right"}, "left"),
  };
}

inline const std::vector<ms::Spec>& PreferenceRegistry() {
  static const std::vector<ms::Spec> r = BuildPreferenceRegistry();
  return r;
}

inline const ms::Spec* FindPreference(const std::string& key) {
  for (const ms::Spec& s : PreferenceRegistry())
    if (s.key == key) return &s;
  return nullptr;
}

class PreferenceModel {
 public:
  PreferenceModel() { Reset(); }

  bool Has(const std::string& key) const { return values_.count(key) != 0; }
  std::string Get(const std::string& key) const {
    auto it = values_.find(key);
    return it == values_.end() ? std::string() : it->second;
  }
  double Number(const std::string& key) const { return std::strtod(Get(key).c_str(), nullptr); }

  bool Set(const std::string& key, const std::string& text, std::string& msg) {
    const ms::Spec* sp = FindPreference(key);
    if (!sp) { msg = key + ": no such setting"; return false; }
    std::string canon;
    if (!ms::Canonical(*sp, text, canon, msg)) return false;
    std::string& cur = values_[key];
    if (canon == cur) return true;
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

  std::string Save() const {
    std::string out;
    for (const auto& kv : values_) out += kv.first + "=" + kv.second + "\n";
    return out;
  }

  // Resets every setting to its default, clears the journal, applies the lines of text; returns how many lines were not applied.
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
      const ms::Spec* sp = FindPreference(ms::TrimBlanks(t.substr(0, eq)));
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
    for (const ms::Spec& s : PreferenceRegistry()) values_[s.key] = s.def;
    journal_.clear();
    cursor_ = 0;
  }
  std::map<std::string, std::string> values_;
  std::vector<Change> journal_;
  size_t cursor_ = 0;
};

// ------------------------------------------------------------------------------------------------------------ key chords

struct Chord {
  bool ctrl = false, alt = false, shift = false;
  std::string key;  // canonical spelling from KeyNames
};

inline const std::vector<std::string>& KeyNames() {
  static const std::vector<std::string> k = {
      "F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "F11", "F12",
      "A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M", "N", "O", "P", "Q", "R", "S", "T", "U", "V", "W", "X", "Y", "Z",
      "0", "1", "2", "3", "4", "5", "6", "7", "8", "9",
      "Tab", "PageUp", "PageDown", "Escape", "Enter", "Space", "Delete", "Backspace", "Home", "End", "Insert", "Up", "Down", "Left", "Right"};
  return k;
}

// Parses a chord. On success out holds the parts; on refusal msg names the text.
inline bool ParseChord(const std::string& text, Chord& out, std::string& msg) {
  const std::string t = ms::TrimBlanks(text);
  const std::string shown = "shortcut '" + t + "': ";
  if (t.empty()) { msg = shown + "empty"; return false; }
  std::vector<std::string> parts;
  size_t from = 0;
  for (;;) {
    const size_t plus = t.find('+', from);
    if (plus == std::string::npos) { parts.push_back(ms::TrimBlanks(t.substr(from))); break; }
    parts.push_back(ms::TrimBlanks(t.substr(from, plus - from)));
    from = plus + 1;
  }
  Chord c;
  for (size_t i = 0; i + 1 < parts.size(); ++i) {
    const std::string w = ms::Lower(parts[i]);
    bool* flag = nullptr;
    if (w == "ctrl" || w == "control") flag = &c.ctrl;
    else if (w == "alt") flag = &c.alt;
    else if (w == "shift") flag = &c.shift;
    if (!flag) { msg = shown + "not a modifier: " + parts[i]; return false; }
    if (*flag) { msg = shown + "modifier repeated: " + parts[i]; return false; }
    *flag = true;
  }
  const std::string last = ms::Lower(parts.back());
  for (const std::string& k : KeyNames())
    if (ms::Lower(k) == last) { c.key = k; out = c; return true; }
  msg = shown + "not a key: " + parts.back();
  return false;
}

inline std::string FormatChord(const Chord& c) {
  std::string s;
  if (c.ctrl) s += "Ctrl+";
  if (c.alt) s += "Alt+";
  if (c.shift) s += "Shift+";
  return s + c.key;
}

// Canonical spelling of a chord text, or false with msg.
inline bool CanonicalChord(const std::string& text, std::string& canon, std::string& msg) {
  Chord c;
  if (!ParseChord(text, c, msg)) return false;
  canon = FormatChord(c);
  return true;
}

// ------------------------------------------------------------------------------------------------------------ shortcut table

inline const std::vector<std::string>& ShortcutCommands() {
  static const std::vector<std::string> k = {
      "text_window_toggle", "object_snap_toggle", "object_snap_3d_toggle", "isoplane_cycle", "snap_mode_toggle", "markup_manager_toggle",
      "quick_properties_toggle", "infer_constraints_toggle", "paste_as_block", "next_drawing", "prev_layout_tab", "next_layout_tab",
      "tablet_toggle", "cancel_command", "macro_dialog", "script_editor_open", "undo", "redo", "save", "help", "delete_selection",
      "copy", "paste", "zoom_extents", "orbit", "select_all"};
  return k;
}

inline bool IsCommand(const std::string& id) {
  for (const std::string& c : ShortcutCommands())
    if (c == id) return true;
  return false;
}

inline const std::vector<std::pair<std::string, std::string>>& DefaultBindings() {
  static const std::vector<std::pair<std::string, std::string>> k = {
      {"F2", "text_window_toggle"},
      {"F3", "object_snap_toggle"},
      {"F4", "object_snap_3d_toggle"},
      {"F5", "isoplane_cycle"},
      {"F9", "snap_mode_toggle"},
      {"Ctrl+7", "markup_manager_toggle"},
      {"Ctrl+Shift+P", "quick_properties_toggle"},
      {"Ctrl+Shift+I", "infer_constraints_toggle"},
      {"Ctrl+Shift+V", "paste_as_block"},
      {"Ctrl+Tab", "next_drawing"},
      {"Ctrl+PageUp", "prev_layout_tab"},
      {"Ctrl+PageDown", "next_layout_tab"},
      {"Ctrl+T", "tablet_toggle"},
      {"Escape", "cancel_command"},
      {"Alt+F8", "macro_dialog"},
      {"Alt+F11", "script_editor_open"},
      {"Ctrl+Z", "undo"},
      {"Ctrl+Y", "redo"},
      {"Ctrl+S", "save"},
      {"F1", "help"},
      {"Delete", "delete_selection"},
  };
  return k;
}

class ShortcutTable {
 public:
  ShortcutTable() {
    for (const auto& b : DefaultBindings()) map_[b.first] = b.second;
  }

  size_t Count() const { return map_.size(); }

  // The command a chord text is bound to ("" when not bound or the text is not a chord).
  std::string Lookup(const std::string& chord_text) const {
    std::string canon, msg;
    if (!CanonicalChord(chord_text, canon, msg)) return std::string();
    auto it = map_.find(canon);
    return it == map_.end() ? std::string() : it->second;
  }

  // The chords bound to a command, in chord order.
  std::vector<std::string> ChordsOf(const std::string& command) const {
    std::vector<std::string> out;
    for (const auto& kv : map_)
      if (kv.second == command) out.push_back(kv.first);
    return out;
  }

  // Bindings whose chord or command contains the query (letter case ignored), in chord order; an empty query lists all.
  std::vector<std::pair<std::string, std::string>> Filter(const std::string& query) const {
    std::vector<std::pair<std::string, std::string>> out;
    const std::string q = ms::Lower(query);
    for (const auto& kv : map_)
      if (ms::Lower(kv.first).find(q) != std::string::npos || kv.second.find(q) != std::string::npos) out.push_back(kv);
    return out;
  }

  bool Bind(const std::string& chord_text, const std::string& command, std::string& msg) {
    std::string canon;
    if (!CanonicalChord(chord_text, canon, msg)) return false;
    if (!IsCommand(command)) { msg = "command '" + command + "': not a declared command"; return false; }
    auto it = map_.find(canon);
    if (it != map_.end()) {
      if (it->second == command) return true;
      msg = canon + ": already bound to " + it->second;
      return false;
    }
    Record(canon, "", command);
    map_[canon] = command;
    return true;
  }

  bool Unbind(const std::string& chord_text, std::string& msg) {
    std::string canon;
    if (!CanonicalChord(chord_text, canon, msg)) return false;
    auto it = map_.find(canon);
    if (it == map_.end()) { msg = canon + ": not bound"; return false; }
    Record(canon, it->second, "");
    map_.erase(it);
    return true;
  }

  bool Undo() {
    if (cursor_ == 0) return false;
    --cursor_;
    Put(journal_[cursor_].chord, journal_[cursor_].before);
    return true;
  }
  bool Redo() {
    if (cursor_ >= journal_.size()) return false;
    Put(journal_[cursor_].chord, journal_[cursor_].after);
    ++cursor_;
    return true;
  }
  size_t UndoDepth() const { return cursor_; }
  size_t RedoDepth() const { return journal_.size() - cursor_; }

  std::string Save() const {
    std::string out;
    for (const auto& kv : map_) out += kv.first + "=" + kv.second + "\n";
    return out;
  }

  // Replaces every binding with the lines of text ("chord=command"; blank and # lines are skipped); the journal is cleared. Returns the
  // number of lines not applied (no equals sign, bad chord, unknown command, chord already given a different command by an earlier line).
  int Load(const std::string& text) {
    map_.clear();
    journal_.clear();
    cursor_ = 0;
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
      std::string canon, msg;
      const std::string cmd = ms::TrimBlanks(t.substr(eq + 1));
      if (!CanonicalChord(t.substr(0, eq), canon, msg) || !IsCommand(cmd)) { ++bad; continue; }
      auto it = map_.find(canon);
      if (it != map_.end() && it->second != cmd) { ++bad; continue; }
      map_[canon] = cmd;
    }
    return bad;
  }

 private:
  struct Change {
    std::string chord, before, after;  // an empty command means unbound
  };
  void Record(const std::string& chord, const std::string& before, const std::string& after) {
    journal_.resize(cursor_);
    journal_.push_back({chord, before, after});
    cursor_ = journal_.size();
  }
  void Put(const std::string& chord, const std::string& command) {
    if (command.empty()) map_.erase(chord);
    else map_[chord] = command;
  }
  std::map<std::string, std::string> map_;
  std::vector<Change> journal_;
  size_t cursor_ = 0;
};

}  // namespace dino8::kernel::uipreferences
