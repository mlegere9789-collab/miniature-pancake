#pragma once

// Typed settings of the measurable limit, default and mode rows of the SketchUp and LayOut census groups (switches, counts, factors, word lists and texts)
// (header only, namespace dino8::kernel::sketchupparametersettingscensusfortyeight). The setting kinds, their text rules (Spec, Canonical) come from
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

namespace dino8::kernel::sketchupparametersettingscensusfortyeight {

namespace ms = dino8::kernel::modelsettings;

using ms::Kind;
using ms::Spec;

// The declared settings (Dino 8's own names, words, ranges and defaults).
inline std::vector<Spec> BuildRegistry() {
  return {
      ms::MkReal("animation.transition_seconds", 2.0, 0.0, 300.0, false),
      ms::MkSwitch("ui.measurements_box_visible", true),
      ms::MkSwitch("ui.status_bar_visible", true),
      ms::MkSwitch("ui.status_prompt_visible", true),
      ms::MkSwitch("select.double_click_face_edges", true),
      ms::MkSwitch("select.triple_click_connected", true),
      ms::MkSwitch("paint.fill_adjacent", false),
      ms::MkSwitch("paint.fill_matching_connected", false),
      ms::MkSwitch("paint.sample_mode", false),
      ms::MkSwitch("eraser.hide_instead", false),
      ms::MkSwitch("eraser.soften_instead", false),
      ms::MkSwitch("eraser.unsoften_instead", false),
      ms::MkSwitch("pushpull.keep_original_face", false),
      ms::MkSwitch("followme.use_face_perimeter", false),
      ms::MkReal("pushpull.repeat_distance", 0.0, 0.0, 100000.0, false),
      ms::MkSwitch("orbit.pan_while_orbiting", false),
      ms::MkSwitch("view.centre_on_double_click", true),
      ms::MkText("dimension.text_override", "", 64, true),
      ms::MkReal("walk.run_factor", 2.0, 1.0, 10.0, false),
      ms::MkSwitch("walk.strafe_mode", false),
      ms::MkSwitch("walk.ignore_collision", false),
      ms::MkSwitch("inference.endpoint_in_group", true),
      ms::MkSwitch("inference.midpoint_in_group", true),
      ms::MkSwitch("inference.intersection_in_group", true),
      ms::MkSwitch("inference.edge_in_group", true),
      ms::MkSwitch("inference.face_in_group", true),
      ms::MkSwitch("inference.endpoint_in_component", true),
      ms::MkSwitch("inference.midpoint_in_component", true),
      ms::MkSwitch("inference.edge_in_component", true),
      ms::MkSwitch("inference.face_in_component", true),
      ms::MkSwitch("inference.tooltips_visible", true),
      ms::MkText("entity.back_material_name", "Default", 64, false),
      ms::MkText("components.search_text", "", 128, true),
      ms::MkSwitch("materials.large_thumbnails", false),
      ms::MkSwitch("materials.list_view", false),
      ms::MkSwitch("scenes.thumbnails_visible", true),
      ms::MkText("tags.legacy_default_name", "Layer0", 64, false),
      ms::MkText("dynamic.onclick_formula", "", 256, true),
      ms::MkReal("layout.zoom_out_factor", 0.8, 0.0, 1.0, true),
      ms::MkSwitch("layout.tab_cycles_overlapping", true),
      ms::MkText("layout.viewport_visible_tags", "", 256, true),
      ms::MkChoice("layout.list_format", {"none", "bullets", "numbers", "letters"}, "none"),
      ms::MkSwitch("axes.hidden", false),
      ms::MkText("entity.tag_name", "Untagged", 64, false),
      ms::MkText("entity.material_name", "Default", 64, false),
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

}  // namespace dino8::kernel::sketchupparametersettingscensusfortyeight
