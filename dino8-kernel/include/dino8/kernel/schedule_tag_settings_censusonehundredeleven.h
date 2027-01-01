#pragma once

// Typed settings of the schedule, quantity take-off and tag/label format rows (tag content words, label styles, sort and group orders,
// unit display words and decimal counts of two building-design programs)
// (header only, namespace dino8::kernel::scheduletagsettings). The setting kinds, their text rules (Spec, Canonical) come from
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

namespace dino8::kernel::scheduletagsettings {

namespace ms = dino8::kernel::modelsettings;

using ms::Kind;
using ms::Spec;

// The declared settings (Dino 8's own names, words, ranges and defaults).
inline std::vector<Spec> BuildRegistry() {
  return {
      ms::MkWhole("beam_annotation.elevation_decimals", 2, 0, 4),
      ms::MkChoice("beam_annotation.tag_position", {"start", "middle", "end"}, "middle"),
      ms::MkChoice("column_tag.content", {"mark", "type", "size"}, "mark"),
      ms::MkSwitch("multi_rebar_annotation.show_count", true),
      ms::MkChoice("rebar_tag.content", {"mark", "size", "spacing"}, "mark"),
      ms::MkChoice("duct_fitting_tag.content", {"type", "size", "system"}, "size"),
      ms::MkChoice("duct_accessory_tag.content", {"type", "size", "mark"}, "type"),
      ms::MkWhole("air_terminal_tag.flow_decimals", 0, 0, 4),
      ms::MkChoice("mechanical_equipment_tag.content", {"mark", "type", "system"}, "mark"),
      ms::MkChoice("pipe_tag.content", {"diameter", "system", "both"}, "diameter"),
      ms::MkChoice("pipe_fitting_tag.content", {"type", "size", "system"}, "size"),
      ms::MkChoice("pipe_accessory_tag.content", {"type", "size", "mark"}, "type"),
      ms::MkChoice("plumbing_fixture_tag.content", {"type", "mark", "system"}, "type"),
      ms::MkChoice("sprinkler_tag.content", {"type", "mark", "coverage"}, "type"),
      ms::MkChoice("wire_tag.content", {"circuit", "gauge", "conductor_count"}, "circuit"),
      ms::MkChoice("cable_tray_tag.content", {"size", "type", "mark"}, "size"),
      ms::MkChoice("cable_tray_fitting_tag.content", {"type", "size", "mark"}, "type"),
      ms::MkChoice("conduit_tag.content", {"size", "type", "mark"}, "size"),
      ms::MkChoice("conduit_fitting_tag.content", {"type", "size", "mark"}, "type"),
      ms::MkChoice("electrical_equipment_tag.content", {"mark", "panel", "voltage"}, "mark"),
      ms::MkChoice("electrical_fixture_tag.content", {"mark", "type", "circuit"}, "mark"),
      ms::MkChoice("lighting_fixture_tag.content", {"mark", "type", "wattage"}, "mark"),
      ms::MkChoice("tag_all.leader", {"none", "attached", "free"}, "none"),
      ms::MkText("multi_category_tag.parameter", "Mark", 64, false),
      ms::MkChoice("element_keynote.display", {"key", "text", "key_and_text"}, "key"),
      ms::MkChoice("material_keynote.display", {"key", "text", "key_and_text"}, "text"),
      ms::MkChoice("user_keynote.display", {"key", "text", "key_and_text"}, "key_and_text"),
      ms::MkText("tag_family.value_separator", "|", 8, false),
      ms::MkChoice("revision_cloud_tag.number_style", {"numeric", "alphabetic", "roman"}, "numeric"),
      ms::MkChoice("elevation_tag.head_style", {"circle", "square", "triangle"}, "circle"),
      ms::MkChoice("callout_tag.head_shape", {"circle", "rectangle", "flag"}, "circle"),
      ms::MkChoice("section_tag.head_shape", {"circle", "rectangle", "flag"}, "rectangle"),
      ms::MkChoice("property_line_label.bearing_style", {"degrees_minutes_seconds", "decimal_degrees", "quadrant"}, "quadrant"),
      ms::MkWhole("contour_label.decimals", 1, 0, 3),
      ms::MkText("array_label.parameter", "Count", 64, false),
      ms::MkChoice("area_scheme.unit_display", {"none", "square_meters", "square_feet"}, "square_meters"),
      ms::MkWhole("mass_properties.volume_decimals", 3, 0, 6),
      ms::MkWhole("perimeter_readout.decimals", 2, 0, 6),
      ms::MkWhole("analytical_space.volume_decimals", 3, 0, 6),
      ms::MkChoice("column_schedule.sort_order", {"ascending", "descending"}, "ascending"),
      ms::MkChoice("note_block.group_order", {"by_key", "by_text"}, "by_key"),
      ms::MkChoice("keynote_legend.sort_order", {"by_key", "by_text", "by_count"}, "by_key"),
      ms::MkChoice("revision_schedule.sort_order", {"ascending", "descending"}, "descending"),
      ms::MkChoice("report_export.format", {"csv", "html", "xml"}, "csv"),
      ms::MkWhole("room_area_report.area_decimals", 2, 0, 6),
      ms::MkSwitch("schedule_definition.itemize_every_instance", true),
      ms::MkChoice("schedule_field.calculation", {"standard", "totals", "minimum", "maximum", "average"}, "standard"),
      ms::MkChoice("panel_schedule_view.circuit_order", {"by_number", "by_load"}, "by_number"),
      ms::MkWhole("panel_schedule_template.column_count", 2, 1, 3),
      ms::MkChoice("group_double_click.action", {"edit_group", "select_members", "none"}, "edit_group"),
      ms::MkChoice("schedule_export.decimal_separator", {"dot", "comma"}, "dot"),
      ms::MkChoice("layout_subset.numbering_style", {"numeric", "alphabetic", "roman"}, "numeric"),
      ms::MkSwitch("selection_info.show_count", true),
      ms::MkWhole("str_format.decimals", 3, 0, 8),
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

}  // namespace dino8::kernel::scheduletagsettings
