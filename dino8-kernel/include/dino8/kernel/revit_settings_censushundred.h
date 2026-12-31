#pragma once

// Typed settings of the Revit census rows (wall, opening, connector, view, display, design option, selection, interface, macro, node, Dynamo run, command attribute and arrowhead options)
// (header only, namespace dino8::kernel::revitsettingscensushundred). The setting kinds, their text rules (Spec, Canonical) come from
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

namespace dino8::kernel::revitsettingscensushundred {

namespace ms = dino8::kernel::modelsettings;

using ms::Kind;
using ms::Spec;

// The declared settings (Dino 8's own names, words, ranges and defaults).
inline std::vector<Spec> BuildRegistry() {
  return {
      ms::MkChoice("wall.structural_usage", {"non_bearing", "bearing", "shear"}, "non_bearing"),
      ms::MkReal("wall.angle_from_vertical_deg", 0.0, -89.0, 89.0, false),
      ms::MkReal("opening.head_height", 2.1, 0.0, 1000.0, true),
      ms::MkChoice("refplane.reference_kind", {"not_a_reference", "weak", "strong"}, "not_a_reference"),
      ms::MkChoice("rebar.bar_style", {"standard", "stirrup_tie"}, "standard"),
      ms::MkChoice("connector.flow_direction", {"in", "out", "bidirectional"}, "bidirectional"),
      ms::MkChoice("connector.flow_configuration", {"preset", "calculated", "system"}, "calculated"),
      ms::MkChoice("connector.system_classification", {"supply_air", "return_air", "exhaust_air", "hydronic_supply", "hydronic_return", "domestic_hot_water", "domestic_cold_water", "sanitary", "fire_protection", "power_circuit", "other"}, "other"),
      ms::MkChoice("tag.orientation", {"horizontal", "vertical"}, "horizontal"),
      ms::MkReal("site.angle_to_true_north_deg", 0.0, -180.0, 180.0, false),
      ms::MkChoice("cutprofile.mode", {"face", "boundary"}, "face"),
      ms::MkSwitch("view.show_edges", true),
      ms::MkSwitch("view.show_ambient_shadows", false),
      ms::MkChoice("view.visual_style", {"wireframe", "hidden_line", "shaded", "consistent_colours", "realistic", "ray_trace"}, "shaded"),
      ms::MkChoice("parts.visibility", {"show_parts", "show_original", "show_both"}, "show_parts"),
      ms::MkChoice("designoption.role", {"main_model", "primary", "secondary"}, "main_model"),
      ms::MkChoice("selection.mode", {"modify", "select_multiple"}, "modify"),
      ms::MkSwitch("status.select_underlay_elements", false),
      ms::MkWhole("worksharing.update_interval_seconds", 300, 1, 3600),
      ms::MkChoice("view.default_discipline", {"architectural", "structural", "mechanical", "electrical", "plumbing", "coordination"}, "architectural"),
      ms::MkText("paths.user_files", "files", 260, false),
      ms::MkText("paths.family_templates", "templates", 260, false),
      ms::MkText("paths.project_template", "template", 260, false),
      ms::MkChoice("ui.tab_display_behavior", {"show_full_ribbon", "show_tabs_and_panel_titles", "show_tabs_only"}, "show_full_ribbon"),
      ms::MkSwitch("ui.show_contextual_tab_on_selection", true),
      ms::MkSwitch("ui.recent_files_page_at_startup", true),
      ms::MkSwitch("macros.application_enabled", false),
      ms::MkSwitch("macros.document_enabled", false),
      ms::MkSwitch("node.boolean_input", false),
      ms::MkSwitch("node.keep_list_structure", false),
      ms::MkSwitch("node.show_geometry_preview", true),
      ms::MkChoice("dynamo.run_mode", {"automatic", "manual", "periodic"}, "automatic"),
      ms::MkChoice("dynamo.geometry_scaling", {"small", "medium", "large", "extra_large"}, "medium"),
      ms::MkSwitch("dynamo.show_code_block_line_numbers", false),
      ms::MkSwitch("dynamo.time_span_field_enabled", false),
      ms::MkChoice("command.transaction_mode", {"manual", "read_only"}, "manual"),
      ms::MkChoice("command.regeneration_option", {"automatic", "manual"}, "automatic"),
      ms::MkChoice("command.journaling_mode", {"automatic", "disabled"}, "automatic"),
      ms::MkChoice("arrowhead.style", {"arrow", "diagonal", "heavy_end_tick", "dot", "loop", "datum_triangle", "elevation_target", "tick"}, "arrow"),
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

}  // namespace dino8::kernel::revitsettingscensushundred
