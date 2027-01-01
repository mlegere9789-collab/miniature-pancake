#pragma once

// Typed settings of the option rows of two programs' IFC, collaboration, team, hotlink, properties, navigation, graphic, 2D, MEP and renovation groups
// (word lists, switches, whole numbers and two real numbers)
// (header only, namespace dino8::kernel::programsettingscensusonehundredfortythree). The setting kinds, their text rules (Spec, Canonical) come from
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

namespace dino8::kernel::programsettingscensusonehundredfortythree {

namespace ms = dino8::kernel::modelsettings;

using ms::Kind;
using ms::Spec;

// The declared settings (Dino 8's own names, words, ranges and defaults).
inline std::vector<Spec> BuildRegistry() {
  return {
      ms::MkChoice("ifc.space_boundary_level", {"none", "first", "second"}, "none"),
      ms::MkChoice("ifc.tessellation_level", {"extra_low", "low", "medium", "high"}, "medium"),
      ms::MkChoice("ifc.solid_geometry", {"extrusion", "brep", "mixed", "triangulated"}, "mixed"),
      ms::MkChoice("ifc.link_origin", {"internal_origin", "survey_point"}, "internal_origin"),
      ms::MkChoice("ifc.linked_output", {"separate", "combined", "shared_site"}, "separate"),
      ms::MkSwitch("ifc.split_by_story", false),
      ms::MkSwitch("worksets.grey_others", true),
      ms::MkSwitch("backup.becomes_central", false),
      ms::MkChoice("collab.colour_by", {"owner", "checkout_status", "model_updates", "workset"}, "owner"),
      ms::MkChoice("detach.worksets", {"keep", "discard"}, "keep"),
      ms::MkSwitch("sync.compact_central", false),
      ms::MkChoice("cloud.open_mode", {"plain", "worksets", "audit"}, "plain"),
      ms::MkWhole("collab.save_reminder_minutes", 30, 1, 600),
      ms::MkWhole("link.transparency_percent", 0, 0, 100),
      ms::MkChoice("ifc.schema", {"ifc2x3", "ifc4", "ifc4x3"}, "ifc4"),
      ms::MkChoice("ifc.geometry_mode", {"brep_all", "parametric", "parametric_with_brep"}, "parametric_with_brep"),
      ms::MkSwitch("ifc.space_boundaries", false),
      ms::MkChoice("markup.duplicates", {"skip", "include"}, "skip"),
      ms::MkChoice("cad.merge_target", {"model_space", "paper_spaces", "external_drawing"}, "model_space"),
      ms::MkReal("pointcloud.scale", 1, 0.001, 1000, false),
      ms::MkChoice("issues.import_scope", {"selected", "marked", "all"}, "all"),
      ms::MkChoice("property.default_kind", {"undefined", "fixed", "expression"}, "undefined"),
      ms::MkChoice("property.availability", {"all", "none", "custom"}, "all"),
      ms::MkChoice("element.structural_function", {"undefined", "load_bearing", "non_load_bearing"}, "undefined"),
      ms::MkChoice("id.renumber_scope", {"all_of_type", "selection_only"}, "all_of_type"),
      ms::MkChoice("view3d.projection", {"parallel", "perspective"}, "perspective"),
      ms::MkChoice("doc3d.source", {"floor_plan", "window_projection"}, "floor_plan"),
      ms::MkChoice("master.draw_order", {"above", "below"}, "below"),
      ms::MkChoice("drawing.update_mode", {"auto", "manual"}, "auto"),
      ms::MkWhole("drawing.scale_denominator", 100, 1, 100000),
      ms::MkChoice("layout_id.mode", {"subset_hierarchy", "flat"}, "subset_hierarchy"),
      ms::MkChoice("pdf.output", {"merged", "separate"}, "merged"),
      ms::MkChoice("print.scaling", {"fit_to_page", "percent"}, "fit_to_page"),
      ms::MkChoice("image.format", {"bmp", "jpeg", "gif", "tiff", "png"}, "png"),
      ms::MkChoice("publish.structure", {"single_file", "folders", "flat"}, "folders"),
      ms::MkChoice("publish.target", {"whole_set", "selected_items", "current_transmittal"}, "whole_set"),
      ms::MkChoice("arrange.sequence", {"name", "id", "navigator_position"}, "name"),
      ms::MkChoice("viewindex.filter", {"none", "not_on_layout", "not_in_publisher"}, "none"),
      ms::MkChoice("hotlink.alignment", {"project_origin", "survey_point"}, "project_origin"),
      ms::MkChoice("hotlink.nested_modules", {"include", "skip"}, "include"),
      ms::MkChoice("xref.nested_handling", {"attachment", "overlay"}, "attachment"),
      ms::MkChoice("duct.segment_shape", {"rectangular", "circular"}, "rectangular"),
      ms::MkReal("opening.offset_mm", 2.5, 0, 1000, true),
      ms::MkChoice("mep.plan_display", {"projected", "full", "simplified", "schematic"}, "projected"),
      ms::MkChoice("system.route_kind", {"duct", "pipe", "cable"}, "duct"),
      ms::MkChoice("rollback.mode", {"overwrite", "new_project"}, "new_project"),
      ms::MkChoice("team.colour_mode", {"by_user", "own_free_others"}, "own_free_others"),
      ms::MkChoice("reno.filter", {"existing_plan", "demolition_plan", "after_demolition", "planned_status"}, "existing_plan"),
      ms::MkChoice("reno.cut_fill", {"original", "solid"}, "original"),
      ms::MkChoice("reno.fallback_status", {"existing", "demolished", "new"}, "existing"),
      ms::MkSwitch("reno.exclude_annotations", true),
      ms::MkWhole("cutting_planes.max", 0, 0, 9),
      ms::MkChoice("curtain.detail_level", {"detailed", "simplified", "schematic"}, "detailed"),
      ms::MkChoice("style.view_mode", {"wireframe", "hidden_line", "shading"}, "shading"),
      ms::MkChoice("sketch.line_style", {"felt_tip", "pencil", "graphite", "marker"}, "pencil"),
      ms::MkWhole("style.contour_quality", 5, 1, 10),
      ms::MkChoice("display.filter", {"all", "selected", "story_range"}, "all"),
      ms::MkChoice("fill.orientation", {"project_origin", "fill_origin"}, "project_origin"),
      ms::MkChoice("elevation.dimension_origin", {"project_zero", "sea_level", "reference_level"}, "project_zero"),
      ms::MkChoice("gradient.kind", {"linear", "radial"}, "linear"),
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

}  // namespace dino8::kernel::programsettingscensusonehundredfortythree
