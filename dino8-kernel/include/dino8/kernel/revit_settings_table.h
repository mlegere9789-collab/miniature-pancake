#pragma once

// Typed settings of the project-wide groups units, phasing, worksets, line styles and patterns, object styles, snaps, view templates and
// scaling (header only, namespace dino8::kernel::revitsettings). It reuses the setting kinds and the text rules of
// model_settings_table.h (Spec, Canonical and the Mk builders) and adds its own declared list plus a Model class over that list:
// Set takes the text a person types, checks it against the declared rules, stores the canonical spelling and refuses anything else with
// a message naming the setting; every change that alters a value is journaled so Undo and Redo walk it back and forth; Save writes one
// "key=value" line per setting in key order and Load reads such text back (counting the lines it could not apply).

#include <cstddef>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/model_settings_table.h"

namespace dino8::kernel::revitsettings {

using modelsettings::Kind;
using modelsettings::Spec;

inline std::vector<Spec> BuildRegistry() {
  using namespace modelsettings;
  return {
      // units
      MkChoice("units.length", {"mm", "cm", "m", "in", "ft"}, "mm"),
      MkWhole("units.length_decimals", 2, 0, 8),
      MkChoice("units.mass_density", {"kg_m3", "g_cm3", "lb_ft3"}, "kg_m3"),
      MkChoice("units.number_layout", {"dot_comma", "comma_dot", "comma_space"}, "dot_comma"),
      MkSwitch("dimension.override_project_units", false),
      MkChoice("dwgexport.units", {"mm", "cm", "m", "in", "ft"}, "mm"),
      // phasing
      MkWhole("phase.view_phase", 1, 1, 99),
      MkChoice("phase.filter", {"show_all", "show_new", "show_existing", "show_demolished"}, "show_all"),
      MkChoice("phase.status_filter", {"new", "existing", "demolished", "temporary"}, "new"),
      MkSwitch("phase.demolish_mode", false),
      MkText("phase.name", "Phase 1", 40, false),
      // worksets
      MkText("workset.active", "Workset 1", 40, false),
      MkText("workset.owner", "", 40, true),
      MkSwitch("workset.opened", true),
      MkSwitch("workset.visible_all_views", true),
      MkText("workset.shared_levels_grids", "Levels and grids", 40, false),
      MkText("workset.default_user_name", "Workset 1", 40, false),
      MkText("workset.view", "Views", 40, false),
      MkChoice("workset.delete_elements", {"move_to_other", "delete_with_workset"}, "move_to_other"),
      MkText("workset.name", "Workset 1", 40, false),
      MkSwitch("workset.status_bar_shown", true),
      MkChoice("save.open_workset", {"all", "editable", "last_viewed", "ask"}, "last_viewed"),
      MkSwitch("workset.filter_inverted", false),
      MkText("workset.workgroup", "", 40, true),
      // line styles, line patterns, object styles
      MkWhole("linestyle.weight", 1, 1, 16),
      MkChoice("linestyle.detail_default", {"thin", "medium", "wide", "hidden", "centre"}, "thin"),
      MkText("linework.override_style", "", 40, true),
      MkSwitch("linestyle.invisible_not_printed", true),
      MkChoice("linestyle.hidden_pattern", {"dash", "dot", "dash_dot", "solid"}, "dash"),
      MkWhole("linestyle.silhouette_weight", 4, 1, 16),
      MkText("linepattern.name", "Pattern 1", 40, false),
      MkReal("linepattern.dash_length", 3, 0, 1000, true),
      MkReal("linepattern.dot_length", 0.5, 0.01, 1000, false),
      MkReal("linepattern.space_length", 1.5, 0, 1000, false),
      MkWhole("objectstyle.model_weight", 1, 1, 16),
      // snaps
      MkSwitch("snap.enabled", true),
      MkReal("snap.increment", 10, 0, 100000, true),
      MkSwitch("snap.endpoints", true),
      MkSwitch("snap.midpoints", true),
      MkSwitch("snap.centres", true),
      MkSwitch("snap.intersections", true),
      MkSwitch("snap.perpendicular", false),
      MkSwitch("snap.tangents", false),
      MkSwitch("snap.nearest", false),
      MkSwitch("snap.grid", false),
      MkSwitch("snap.quadrants", true),
      MkSwitch("snap.points", true),
      MkSwitch("snap.remote_objects", false),
      // view templates, filters, scaling
      MkText("viewtemplate.name", "", 40, true),
      MkSwitch("viewtemplate.temporary", false),
      MkSwitch("viewtemplate.script_access", true),
      MkSwitch("filter.hide_in_view", false),
      MkChoice("scaling.geometry", {"small", "medium", "large"}, "medium"),
      MkWhole("scaling.render_precision", 3, 1, 6),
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

}  // namespace dino8::kernel::revitsettings
