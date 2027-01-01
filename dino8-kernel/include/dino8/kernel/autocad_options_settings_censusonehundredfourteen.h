#pragma once

// Typed settings of the system-variable and options-dialog rows of a drafting program (search path, command bit set, session names, file
// locations, layout, thumbnail, notification, security, field update, tracking, selection, colour and profile options)
// (header only, namespace dino8::kernel::acadoptionsettings). The setting kinds, their text rules (Spec, Canonical) come from
// model_settings_table.h; this file declares the settings registry and a Model over it that behaves the same way: Set takes the text a person
// types, checks it against the setting's declared rules, stores the canonical spelling and refuses anything else with a message that
// names the setting, leaving the stored value as it was; every change that alters a value is journaled for Undo and Redo; Save writes one
// "key=value" line per setting in key order and Load reads such text back, counting the lines it could not apply.

#include <cstddef>
#include <cstdlib>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/model_settings_table.h"

namespace dino8::kernel::acadoptionsettings {

namespace ms = dino8::kernel::modelsettings;

using ms::Kind;
using ms::Spec;

// The declared settings (Dino 8's own names, words, ranges and defaults).
inline std::vector<Spec> BuildRegistry() {
  return {
      ms::MkText("support.search_path", "", 1024, true),
      ms::MkReal("session.calendar_date", 20000101.0, 10101.0, 99991231.5, false),
      ms::MkWhole("command.active_kinds", 0, 0, 127),
      ms::MkText("command.active_names", "", 256, true),
      ms::MkSwitch("database_connect.manager_loaded", false),
      ms::MkText("session.login_name", "user", 64, false),
      ms::MkText("session.platform_name", "Dino 8 host", 64, false),
      ms::MkText("session.program_name", "Dino 8", 64, false),
      ms::MkText("drawing.saved_path", "", 260, true),
      ms::MkReal("drawing.last_update_julian", 2451544.5, 0.0, 10000000.0, true),
      ms::MkReal("ucs.x_direction_component", 1.0, -1.0, 1.0, false),
      ms::MkText("files.help_location", "", 260, true),
      ms::MkText("files.text_editor", "", 260, true),
      ms::MkSwitch("layout.show_paper_background", true),
      ms::MkChoice("save.thumbnail_preview", {"none", "small", "large"}, "small"),
      ms::MkText("plot.default_device", "None", 64, false),
      ms::MkWhole("infocenter.balloon_seconds", 5, 1, 60),
      ms::MkSwitch("enabler.check_online", true),
      ms::MkChoice("security.load_policy", {"off", "trusted_only", "ask"}, "ask"),
      ms::MkSwitch("behavior.double_click_edits", true),
      ms::MkChoice("fields.update_event", {"open", "save", "plot", "all"}, "save"),
      ms::MkSwitch("autotrack.show_polar_vector", true),
      ms::MkChoice("alignment.acquire_mode", {"automatic", "shift"}, "automatic"),
      ms::MkColour("camera_glyph.colour", "#3C8CFF"),
      ms::MkChoice("animation.output_format", {"mp4", "avi", "webm", "mov"}, "mp4"),
      ms::MkSwitch("selection.noun_verb", true),
      ms::MkColour("selection_effect.window_colour", "#5078C8"),
      ms::MkText("profiles.current_name", "Default", 64, false),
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
      const Spec* sp = FindSpec(ms::TrimBlanks(t.substr(0, eq)));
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
    for (const Spec& s : Registry()) values_[s.key] = s.def;
    journal_.clear();
    cursor_ = 0;
  }
  std::map<std::string, std::string> values_;
  std::vector<Change> journal_;
  size_t cursor_ = 0;
};

}  // namespace dino8::kernel::acadoptionsettings
