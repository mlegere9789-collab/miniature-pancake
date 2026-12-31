#pragma once

// Typed option settings of the project-level view, link, text, worksharing display, interface, selection, family and material options
// (header only, namespace dino8::kernel::revitsettings). The setting kinds, their text rules (Spec, Canonical) come from
// model_settings_table.h; this file declares the option registry and a Model over it that behaves the same way: Set takes the text a person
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

namespace dino8::kernel::revitsettings {

namespace ms = dino8::kernel::modelsettings;

using ms::Kind;
using ms::Spec;

// The declared option settings (Dino 8's own names, words, ranges and defaults).
inline std::vector<Spec> BuildRegistry() {
  return {
      ms::MkChoice("view.detail_level", {"coarse", "medium", "fine"}, "medium"),
      ms::MkChoice("worksharing.display_mode", {"checkout_status", "owners", "model_updates", "worksets"}, "checkout_status"),
      ms::MkChoice("ui.tooltip_level", {"normal", "minimal", "high", "none"}, "normal"),
      ms::MkChoice("wall.join_display", {"clean", "dont_clean"}, "clean"),
      ms::MkChoice("mass.display", {"by_view_settings", "form_and_floors"}, "by_view_settings"),
      ms::MkChoice("link.path_type", {"relative", "absolute"}, "relative"),
      ms::MkChoice("link.reference_type", {"overlay", "attachment"}, "overlay"),
      ms::MkChoice("annotation.leader_type", {"straight", "arc"}, "straight"),
      ms::MkChoice("text.background", {"opaque", "transparent"}, "opaque"),
      ms::MkChoice("duct.system_type", {"supply_air", "return_air", "exhaust_air"}, "supply_air"),
      ms::MkChoice("structural_plan.view_direction", {"down", "up"}, "down"),
      ms::MkChoice("view.discipline", {"architectural", "structural", "mechanical", "electrical", "coordination"}, "architectural"),
      ms::MkChoice("render.lighting_scheme", {"sun", "artificial", "both"}, "sun"),
      ms::MkChoice("render.background", {"sky", "colour", "image"}, "sky"),
      ms::MkChoice("align.prefer", {"wall_face", "wall_centre"}, "wall_face"),
      ms::MkChoice("import.units", {"auto", "inches", "feet", "millimeters", "centimeters", "meters"}, "auto"),
      ms::MkReal("material.transparency", 0, 0, 1, false),
      ms::MkReal("sketchy.jitter", 1, 0.25, 10, false),
      ms::MkReal("sketchy.extension", 1, 0, 10, true),
      ms::MkWhole("render.dpi", 150, 72, 1200),
      ms::MkText("text.font", "Sans", 64, false),
      ms::MkColour("material.shading_color", "#808080"),
      ms::MkSwitch("view.crop_region_visible", false),
      ms::MkSwitch("ui.project_browser", true),
      ms::MkSwitch("ui.status_bar", true),
      ms::MkSwitch("ui.system_browser", false),
      ms::MkSwitch("view.scope_box_visible", false),
      ms::MkSwitch("sheet.appears_in_list", true),
      ms::MkSwitch("parameter.visible", true),
      ms::MkSwitch("family.can_host_rebar", false),
      ms::MkSwitch("family.cut_with_voids", false),
      ms::MkSwitch("graphics.smooth_lines", true),
      ms::MkSwitch("graphics.invert_background", false),
      ms::MkSwitch("steering.text_visible", true),
      ms::MkSwitch("select.editable_only", false),
      ms::MkWhole("view_range.offset_mm", 0, -10000, 10000),
      ms::MkSwitch("select.links", true),
      ms::MkSwitch("select.drag_on_selection", true),
      ms::MkSwitch("move.constrain", false),
      ms::MkSwitch("move.disjoin", false),
      ms::MkSwitch("copy.multiple", false),
      ms::MkText("parameter.group", "", 64, true),
      ms::MkSwitch("curtain.auto_embed", false),
      ms::MkSwitch("curtain.adjust_mullion_size", true),
      ms::MkSwitch("framing.snap_3d", false),
      ms::MkSwitch("rebar.view_unobscured", false),
      ms::MkSwitch("import.correct_off_axis", false),
      ms::MkSwitch("material.use_render_appearance", false),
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

}  // namespace dino8::kernel::revitsettings
