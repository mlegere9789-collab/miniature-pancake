#pragma once

// Typed settings with a description text, a listing, reset to default and undo of resets, for a set of 150 settings of the bim, cad, render and
// animation programs (switches, word lists, whole numbers and decimals).
// (header only, namespace dino8::kernel::settingsresetcensusonehundredsixtyfive). The setting kinds and their text rules (Spec, Canonical) come from
// model_settings_table.h; this file declares the settings registry and a Model over it. Set takes the text a person types, checks it against the
// setting's declared rules, stores the canonical spelling and refuses anything else with a message that names the setting; every change that alters a
// value is journaled as one step for Undo and Redo. Describe writes the rule of a setting as one line of text, ListLine and Listing show the current
// values (a value that differs from its default carries the default), ResetOne and ResetAll put values back to their defaults as one undoable step,
// Save writes one "key=value" line per setting in key order and Load reads such text back, counting the lines it could not apply.

#include <cstddef>
#include <cstdlib>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/model_settings_table.h"

namespace dino8::kernel::settingsresetcensusonehundredsixtyfive {

namespace ms = dino8::kernel::modelsettings;

using ms::Kind;
using ms::Spec;

// The declared settings (Dino 8's own names, words, ranges and defaults).
inline std::vector<Spec> BuildRegistry() {
  return {
      ms::MkChoice("ifc.reference_import_mode", {"reference", "editable"}, "reference"),
      ms::MkReal("dwg.linetype_scale", 1.0, 0.0, 1000.0, true),
      ms::MkWhole("obj.export_group_vertex_limit", 65535, 1, 100000),
      ms::MkSwitch("obj.import_as_part", true),
      ms::MkChoice("dwg.link_reference_mode", {"overlay", "attach"}, "overlay"),
      ms::MkChoice("support.coordinate_system", {"global", "element_local"}, "global"),
      ms::MkChoice("render_marquee.mode", {"crop", "region_rerender"}, "crop"),
      ms::MkReal("plan_view.cut_plane_height_m", 1.0, 0.0, 20.0, true),
      ms::MkChoice("energy_export.format", {"ifc_zone_boundaries", "excel_table"}, "ifc_zone_boundaries"),
      ms::MkWhole("document.drawing_scale", 100, 1, 100000),
      ms::MkSwitch("wall.link_to_home_story", true),
      ms::MkReal("zone.manual_area", 0.0, 0.0, 1000000.0, false),
      ms::MkReal("sun.intensity", 1.0, 0.0, 10.0, false),
      ms::MkChoice("linetype.scale_mode", {"drawing", "paper"}, "drawing"),
      ms::MkSwitch("teamwork.show_unreserved", false),
      ms::MkReal("trace.opacity", 0.5, 0.0, 1.0, false),
      ms::MkChoice("schedule_export.decimal_separator", {"dot", "comma"}, "dot"),
      ms::MkWhole("sheet.refresh_block_ms", 200, 1, 10000),
      ms::MkWhole("mobile.walkthrough_fps", 20, 1, 240),
      ms::MkReal("coordinate.max_error_mm", 0.1, 0.0, 10.0, true),
      ms::MkReal("terrain.volume_percent", 1.0, 0.0, 100.0, true),
      ms::MkWhole("view.update_ms", 300, 1, 10000),
      ms::MkWhole("publish.flatten_dpi", 300, 72, 1200),
      ms::MkReal("workspace.rating_target", 4.3, 1.0, 5.0, false),
      ms::MkWhole("session.recover_seconds", 30, 1, 3600),
      ms::MkSwitch("guides.visible", true),
      ms::MkChoice("mouse.middle_button", {"pan", "orbit", "none"}, "pan"),
      ms::MkReal("view.cut_plane_height", 1100.0, -100000.0, 100000.0, false),
      ms::MkWhole("element.cut_line_pen", 1, 1, 255),
      ms::MkChoice("element.overhead_line_type", {"solid", "dashed", "dotted", "dash_dot"}, "dashed"),
      ms::MkSwitch("element.use_fill_origin", false),
      ms::MkWhole("window.snap_distance_px", 12, 0, 100),
      ms::MkChoice("issues.import_scope", {"selected", "marked", "all"}, "all"),
      ms::MkChoice("pdf.output", {"merged", "separate"}, "merged"),
      ms::MkChoice("hotlink.nested_modules", {"include", "skip"}, "include"),
      ms::MkChoice("team.colour_mode", {"by_user", "own_free_others"}, "own_free_others"),
      ms::MkChoice("fill.orientation", {"project_origin", "fill_origin"}, "project_origin"),
      ms::MkSwitch("new.reset_settings", false),
      ms::MkReal("fill.spacing", 10.0, 0.0, 10000.0, true),
      ms::MkChoice("layout.layer_override_display", {"hidden", "shown", "highlighted"}, "shown"),
      ms::MkSwitch("plotstyle.adaptive_adjustment", false),
      ms::MkWhole("sysvar.autocompletemode", 3, 0, 7),
      ms::MkWhole("sysvar.menuecho", 0, 0, 15),
      ms::MkSwitch("sysvar.tableindicator", true),
      ms::MkChoice("sysvar.texted", {"internal", "external"}, "internal"),
      ms::MkWhole("sysvar.treemax", 10000000, 0, 99999999),
      ms::MkSwitch("ui.scroll_bars", true),
      ms::MkSwitch("display.true_silhouettes", false),
      ms::MkSwitch("snap.ignore_negative_z", false),
      ms::MkWhole("general.recent_files", 9, 0, 9),
      ms::MkReal("drawing.last_update_julian", 2451544.5, 0.0, 10000000.0, true),
      ms::MkChoice("save.thumbnail_preview", {"none", "small", "large"}, "small"),
      ms::MkSwitch("updates.check_only_while_open", true),
      ms::MkWhole("licence.renewal_notice_days", 90, 90, 365),
      ms::MkChoice("snap.object_keyword", {"nod", "ins", "tan", "nea", "app", "ext", "par", "non", "gce", "end", "mid", "cen", "qua", "int", "per"}, "non"),
      ms::MkSwitch("var.dimsho", true),
      ms::MkSwitch("var.rtdisplay", true),
      ms::MkChoice("var.edgemode", {"no_extend", "extend"}, "no_extend"),
      ms::MkWhole("var.hideprecision", 0, 0, 1),
      ms::MkWhole("var.mtextfixed", 2, 0, 2),
      ms::MkReal("var.msolescale", 1.0, 0.0, 1000000.0, true),
      ms::MkChoice("polysolid.justify", {"left", "centre", "right"}, "left"),
      ms::MkSwitch("acad.arrayeditstate", false),
      ms::MkSwitch("acad.matstate", false),
      ms::MkSwitch("acad.ssmstate", false),
      ms::MkSwitch("acad.paperupdate", false),
      ms::MkChoice("acad.zoomwheel", {"forward_in", "forward_out"}, "forward_in"),
      ms::MkWhole("acad.selectionareaopacity", 25, 0, 100),
      ms::MkReal("acad.loftmag1", 0.0, -100.0, 100.0, false),
      ms::MkChoice("block.parameter_grip_count", {"0", "1", "2", "4"}, "1"),
      ms::MkChoice("cmdline.tablet_transform", {"orthogonal", "affine", "projective"}, "orthogonal"),
      ms::MkWhole("lisp.command_version", 1, 1, 99),
      ms::MkSwitch("solid3d.auto_validate", true),
      ms::MkChoice("solid3d.wall_justification", {"left", "centre", "right"}, "centre"),
      ms::MkReal("boolean.success_percent", 99.9, 0.0, 100.0, false),
      ms::MkWhole("help.load_ms", 500, 1, 60000),
      ms::MkWhole("hatch.gradient.inverted_curved.tint_percent", 0, 0, 100),
      ms::MkSwitch("xref.workingset.add_nested", true),
      ms::MkChoice("wblock.source", {"block", "entire_drawing", "objects"}, "objects"),
      ms::MkReal("dynblock.grip_linear.step", 1.0, 0.0, 10000.0, true),
      ms::MkSwitch("xref.retain_layer_changes", true),
      ms::MkSwitch("autocad.fullplotpath", true),
      ms::MkReal("autocad.northdirection", 0.0, 0.0, 360.0, false),
      ms::MkWhole("autocad.facetersmoothlev", 0, 0, 4),
      ms::MkChoice("autocad.xreftype", {"attach", "overlay"}, "attach"),
      ms::MkWhole("platform.feature_gap_max", 0, 0, 1000),
      ms::MkWhole("collab.editors_max", 10, 1, 200),
      ms::MkWhole("diesel.rtos_precision", 4, 0, 8),
      ms::MkChoice("dwg.import_unit", {"auto", "mm", "cm", "m", "inch", "foot"}, "auto"),
      ms::MkSwitch("ifc.import_keep_properties", true),
      ms::MkReal("dwg.export_line_scale", 1.0, 0.01, 100.0, false),
      ms::MkWhole("stair.stringer_count", 2, 0, 6),
      ms::MkChoice("filter.override_source", {"filter", "template", "view"}, "filter"),
      ms::MkWhole("rebar.split_length_mm", 12000, 1000, 24000),
      ms::MkReal("ifc.extrusion_tolerance_mm", 0.01, 0.0, 10.0, true),
      ms::MkWhole("theme.tone_step", 3, 0, 10),
      ms::MkSwitch("export.dialog_remember", true),
      ms::MkChoice("icons.set", {"line", "solid", "duotone"}, "line"),
      ms::MkWhole("feedback.vote_limit", 10, 1, 1000),
      ms::MkSwitch("phase.demolish_mode", false),
      ms::MkSwitch("snap.points", true),
      ms::MkChoice("units.mass_density", {"kg_m3", "g_cm3", "lb_ft3"}, "kg_m3"),
      ms::MkReal("linepattern.space_length", 1.5, 0.0, 1000.0, false),
      ms::MkChoice("column_tag.content", {"mark", "type", "size"}, "mark"),
      ms::MkWhole("air_terminal_tag.flow_decimals", 0, 0, 4),
      ms::MkChoice("plumbing_fixture_tag.content", {"type", "mark", "system"}, "type"),
      ms::MkChoice("electrical_fixture_tag.content", {"mark", "type", "circuit"}, "mark"),
      ms::MkChoice("callout_tag.head_shape", {"circle", "rectangle", "flag"}, "circle"),
      ms::MkChoice("schedule_field.calculation", {"standard", "totals", "minimum", "maximum", "average"}, "standard"),
      ms::MkChoice("link.path_type", {"relative", "absolute"}, "relative"),
      ms::MkChoice("render.background", {"sky", "colour", "image"}, "sky"),
      ms::MkWhole("render.dpi", 150, 72, 1200),
      ms::MkSwitch("view.scope_box_visible", false),
      ms::MkSwitch("move.constrain", false),
      ms::MkSwitch("modify.constrain", false),
      ms::MkReal("toposolid_subdivision.offset_m", 0.0, -1000.0, 1000.0, false),
      ms::MkChoice("wall_join.auto_mode", {"off", "join", "join_lock"}, "join"),
      ms::MkSwitch("line_family.chain", false),
      ms::MkReal("level.elevation_m", 0.0, -10000.0, 10000.0, false),
      ms::MkReal("scale_tool.factor", 1.0, 0.0, 1000.0, true),
      ms::MkChoice("detach.worksets", {"preserve", "discard"}, "preserve"),
      ms::MkSwitch("view.show_hidden_lines", false),
      ms::MkChoice("loadcombo.state", {"strength", "serviceability"}, "strength"),
      ms::MkWhole("analytical.surface_mesh_size_mm", 500, 10, 10000),
      ms::MkChoice("connector.type", {"end", "curve", "tap", "fixed_point", "logical"}, "end"),
      ms::MkReal("analysisdisplay.vector_scale", 1.0, 0.0, 100.0, true),
      ms::MkWhole("duct.round_max_diameter_mm", 1500, 50, 5000),
      ms::MkChoice("cabletray.type_shape", {"ladder", "channel", "solid", "wire_mesh"}, "ladder"),
      ms::MkReal("space.area_per_person_m2", 10.0, 0.5, 100.0, false),
      ms::MkSwitch("mep.disconnects_visible", false),
      ms::MkChoice("schedule.sort_order", {"ascending", "descending"}, "ascending"),
      ms::MkSwitch("param.visible", true),
      ms::MkChoice("design_option.visibility", {"automatic", "primary", "custom"}, "automatic"),
      ms::MkChoice("wall_type.vertical_structure_tool", {"sweeps", "reveals", "split_region", "merge_regions", "assign_layers"}, "sweeps"),
      ms::MkReal("framing.start_cutback_mm", 0.0, 0.0, 10000.0, false),
      ms::MkReal("site.latitude", 0.0, -90.0, 90.0, false),
      ms::MkWhole("repeating_detail.fixed_number", 5, 1, 1000),
      ms::MkChoice("export.dwf_quality", {"draft", "standard", "high"}, "standard"),
      ms::MkSwitch("revision.issued", false),
      ms::MkChoice("textnote.align", {"left", "centre", "right"}, "left"),
      ms::MkReal("textnote.size_mm", 2.5, 0.0, 1000.0, true),
      ms::MkSwitch("param.shared", false),
      ms::MkChoice("export.pdf_paper", {"a4", "a3", "letter", "tabloid"}, "a4"),
      ms::MkSwitch("ribbon.toggle_on", false),
      ms::MkChoice("link.cad_type", {"dwg", "dxf", "dgn"}, "dwg"),
      ms::MkWhole("linework.model_scale_rows", 8, 1, 64),
      ms::MkChoice("rebar.bar_style", {"standard", "stirrup_tie"}, "standard"),
      ms::MkChoice("designoption.role", {"main_model", "primary", "secondary"}, "main_model"),
      ms::MkWhole("publish.manual_batches_max", 0, 0, 100),
      ms::MkWhole("mac.suite_failures_max", 0, 0, 1000),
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
    Push({{key, cur, canon}});
    cur = canon;
    return true;
  }

  // Puts one setting back to its default as one undoable step. A key that is not declared is refused with a message naming it; a setting that
  // already holds its default is accepted and nothing is journaled.
  bool ResetOne(const std::string& key, std::string& msg) {
    const Spec* sp = FindSpec(key);
    if (!sp) { msg = key + ": no such setting"; return false; }
    std::string& cur = values_[key];
    if (cur == sp->def) return true;
    Push({{key, cur, sp->def}});
    cur = sp->def;
    return true;
  }

  // Puts every setting that differs from its default back as ONE undoable step; returns how many settings changed (no step when none).
  int ResetAll() {
    Change ch;
    for (const Spec& s : Registry()) {
      std::string& cur = values_[s.key];
      if (cur != s.def) ch.push_back({s.key, cur, s.def});
    }
    if (ch.empty()) return 0;
    const int n = static_cast<int>(ch.size());
    for (const Item& it : ch) values_[it.key] = it.after;
    Push(ch);
    return n;
  }

  bool Undo() {
    if (cursor_ == 0) return false;
    --cursor_;
    for (const Item& it : journal_[cursor_]) values_[it.key] = it.before;
    return true;
  }
  bool Redo() {
    if (cursor_ >= journal_.size()) return false;
    for (const Item& it : journal_[cursor_]) values_[it.key] = it.after;
    ++cursor_;
    return true;
  }
  size_t UndoDepth() const { return cursor_; }
  size_t RedoDepth() const { return journal_.size() - cursor_; }

  // The rule of one setting as one line; empty for a key that is not declared.
  static std::string Describe(const std::string& key) {
    const Spec* sp = FindSpec(key);
    if (!sp) return std::string();
    std::string out = key + ": ";
    if (sp->kind == Kind::Switch) {
      out += "a switch, true or false";
    } else if (sp->kind == Kind::Choice) {
      out += "one of the words ";
      for (size_t i = 0; i < sp->words.size(); ++i) out += (i ? ", " : "") + sp->words[i];
    } else if (sp->kind == Kind::Whole) {
      out += "a whole number from " + std::to_string(static_cast<long long>(sp->lo)) + " to " + std::to_string(static_cast<long long>(sp->hi));
    } else {  // the registry declares only the four kinds above and decimals
      out += std::string("a decimal number ") + (sp->lo_excl ? "above " : "from ") + ms::RealText(sp->lo) + " up to " + ms::RealText(sp->hi);
    }
    return out + ", default " + sp->def;
  }

  // One line of the listing: key = value, and for a value that differs from the default also " (default D)". Empty for a key that is not declared.
  std::string ListLine(const std::string& key) const {
    const Spec* sp = FindSpec(key);
    if (!sp) return std::string();
    const std::string& v = values_.at(key);
    return key + " = " + v + (v == sp->def ? std::string() : " (default " + sp->def + ")") + "\n";
  }

  // Every setting in key order, one ListLine each.
  std::string Listing() const {
    std::string out;
    for (const auto& kv : values_) out += ListLine(kv.first);
    return out;
  }

  // Only the settings that differ from their default, in key order.
  std::string ChangedListing() const {
    std::string out;
    for (const auto& kv : values_)
      if (kv.second != FindSpec(kv.first)->def) out += ListLine(kv.first);
    return out;
  }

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
  struct Item {
    std::string key, before, after;
  };
  using Change = std::vector<Item>;
  void Push(const Change& ch) {
    journal_.resize(cursor_);
    journal_.push_back(ch);
    cursor_ = journal_.size();
  }
  void Reset() {
    for (const Spec& s : Registry()) values_[s.key] = s.def;
    journal_.clear();
    cursor_ = 0;
  }
  std::map<std::string, std::string> values_;
  std::vector<Change> journal_;
  size_t cursor_ = 0;
};

}  // namespace dino8::kernel::settingsresetcensusonehundredsixtyfive
