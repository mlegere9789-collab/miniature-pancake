#pragma once

// Typed settings of the AutoCAD block, external reference, attribute, hatch and annotative option rows (hatch type and gradient options, xref and in-place reference editing options, block insertion and attribute options, dynamic block grip options, proxy and constraint display options)
// (header only, namespace dino8::kernel::blockxrefsettings). The setting kinds, their text rules (Spec, Canonical) come from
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

namespace dino8::kernel::blockxrefsettings {

namespace ms = dino8::kernel::modelsettings;

using ms::Kind;
using ms::Spec;

// The declared settings (Dino 8's own names, words, ranges and defaults).
inline std::vector<Spec> BuildRegistry() {
  return {
      ms::MkChoice("hatch.recreate_boundary_kind", {"polyline", "region"}, "polyline"),
      ms::MkChoice("hatch.type", {"solid", "gradient", "pattern", "user_defined"}, "pattern"),
      ms::MkSwitch("hatch.match.properties_enabled", true),
      ms::MkSwitch("hatch.match.use_current_origin", false),
      ms::MkSwitch("hatch.match.use_source_origin", true),
      ms::MkReal("hatch.gradient.linear.angle_deg", 0, 0, 360, false),
      ms::MkSwitch("hatch.gradient.cylinder.centred", true),
      ms::MkSwitch("hatch.gradient.inverted_cylinder.reverse_colours", true),
      ms::MkWhole("hatch.gradient.spherical.centre_x_percent", 50, 0, 100),
      ms::MkWhole("hatch.gradient.inverted_spherical.centre_y_percent", 50, 0, 100),
      ms::MkWhole("hatch.gradient.hemispherical.steps", 16, 2, 256),
      ms::MkReal("hatch.gradient.inverted_hemispherical.shade_percent", 100, 0, 100, false),
      ms::MkReal("hatch.gradient.curved.curvature", 0.5, 0, 1, false),
      ms::MkWhole("hatch.gradient.inverted_curved.tint_percent", 0, 0, 100),
      ms::MkChoice("xref.path_type", {"full", "relative", "none"}, "relative"),
      ms::MkChoice("xref.bind_type", {"bind", "insert"}, "bind"),
      ms::MkSwitch("xref.found_at_display", true),
      ms::MkText("xref.new_path_text", "refs", 260, false),
      ms::MkSwitch("xref.open_in_new_window", false),
      ms::MkChoice("xref.list_view_sort", {"name", "status", "type", "size", "date"}, "name"),
      ms::MkWhole("xref.tree_view_expanded_levels", 2, 0, 32),
      ms::MkSwitch("xref.workingset.add_nested", true),
      ms::MkSwitch("xref.workingset.remove_confirm", true),
      ms::MkSwitch("xref.refedit.save_confirm", true),
      ms::MkWhole("xref.refedit.fade_percent", 50, 0, 90),
      ms::MkText("xref.refedit.name_prefix", "xr_", 31, true),
      ms::MkSwitch("xref.refedit.show_attdefs", false),
      ms::MkSwitch("block.match_orientation_to_layout", false),
      ms::MkSwitch("block.open_editor_after_create", false),
      ms::MkText("insertpalette.libraries_path", "blocks", 260, false),
      ms::MkChoice("insertpalette.sort", {"name", "date", "size", "usage"}, "name"),
      ms::MkChoice("insertpalette.view", {"list", "icons"}, "list"),
      ms::MkText("wblock.destination_folder", ".", 260, false),
      ms::MkChoice("wblock.source", {"block", "entire_drawing", "objects"}, "objects"),
      ms::MkText("attribute.prompt_text", "Value", 255, true),
      ms::MkText("attribute.default_value", "", 255, true),
      ms::MkReal("attribute.text_height", 2.5, 0.1, 10000, true),
      ms::MkSwitch("attribute.align_below_previous", true),
      ms::MkWhole("attrman.move_up_step", 1, 1, 100),
      ms::MkWhole("attrman.move_down_step", 1, 1, 100),
      ms::MkSwitch("attrman.edit_applies_to_instances", true),
      ms::MkSwitch("attrman.remove_confirm", true),
      ms::MkChoice("attrman.list_display_mode", {"all", "visible", "constant"}, "all"),
      ms::MkReal("dynblock.grip_linear.step", 1, 0, 10000, true),
      ms::MkReal("dynblock.grip_rotation.step_deg", 15, 0.5, 180, false),
      ms::MkWhole("dynblock.grip_polar.angle_snap_deg", 15, 1, 90),
      ms::MkWhole("dynblock.grip_basepoint.size_px", 8, 1, 255),
      ms::MkText("xref.demand_load_folder", "tmp", 260, false),
      ms::MkSwitch("annotative.keep_per_scale_forms", true),
      ms::MkSwitch("xref.retain_layer_changes", true),
      ms::MkChoice("proxy.show_info_on_open", {"never", "when_present", "always"}, "when_present"),
      ms::MkText("refedit.name", "", 255, true),
      ms::MkChoice("annotative.sync_scope", {"none", "selected", "all"}, "none"),
      ms::MkChoice("constraint.radial.display_style", {"name", "value", "name_and_value"}, "name_and_value"),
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

}  // namespace dino8::kernel::blockxrefsettings
