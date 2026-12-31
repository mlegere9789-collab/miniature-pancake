#pragma once

// Typed settings of the annotation, sheet, schedule, parameter, keynote, export and print groups (header only, namespace
// dino8::kernel::revitsheetsched). It reuses the setting kinds and the text rules of model_settings_table.h (Spec, Canonical and the Mk
// builders) and adds its own declared list plus a Model class over that list: Set takes the text a person types, checks it against the
// declared rules, stores the canonical spelling and refuses anything else with a message naming the setting; every change that alters a
// value is journaled so Undo and Redo walk it back and forth; Save writes one "key=value" line per setting in key order and Load reads
// such text back (counting the lines it could not apply).

#include <cstddef>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/model_settings_table.h"

namespace dino8::kernel::revitsheetsched {

using modelsettings::Kind;
using modelsettings::Spec;

inline std::vector<Spec> BuildRegistry() {
  using namespace modelsettings;
  return {
      MkChoice("dimension.eq_display", {"eq", "value"}, "value"),
      MkSwitch("dimension.leader", true),
      MkSwitch("dimension.locked", false),
      MkText("dimension.prefix", "", 40, true),
      MkText("dimension.replace_text", "", 40, true),
      MkReal("dimension.temp_text_size", 2.0, 0.5, 100.0, false),
      MkChoice("dimension.tick_mark", {"arrow", "tick", "dot", "slash"}, "arrow"),
      MkChoice("export.image_format", {"png", "jpg", "bmp", "tif"}, "png"),
      MkText("export.image_path", "", 120, true),
      MkChoice("export.image_scope", {"current_view", "visible_views", "selected_views"}, "current_view"),
      MkWhole("export.image_zoom", 100, 10, 400),
      MkSwitch("export.nwc_convert_links", false),
      MkSwitch("export.nwc_convert_properties", false),
      MkChoice("export.nwc_coordinates", {"shared", "internal"}, "shared"),
      MkSwitch("export.nwc_divide_levels", false),
      MkSwitch("export.nwc_parts", false),
      MkSwitch("export.nwc_room_geometry", false),
      MkChoice("export.pdf_paper", {"a4", "a3", "letter", "tabloid"}, "a4"),
      MkChoice("keynote.numbering", {"by_keynote", "by_sheet"}, "by_keynote"),
      MkText("keynote.table_file", "", 120, true),
      MkText("param.formula", "", 128, true),
      MkText("param.label", "", 40, true),
      MkChoice("param.scope", {"instance", "type"}, "type"),
      MkSwitch("param.shared", false),
      MkSwitch("print.combine", false),
      MkChoice("print.range", {"current_window", "visible_portion", "selected_views"}, "current_window"),
      MkChoice("print.raster_quality", {"low", "medium", "high", "presentation"}, "high"),
      MkSwitch("print.to_file", false),
      MkText("revision.date", "", 40, true),
      MkText("revision.description", "", 256, true),
      MkSwitch("revision.issued", false),
      MkChoice("revision.numbering", {"per_project", "per_sheet"}, "per_project"),
      MkChoice("revision.show", {"none", "cloud", "cloud_and_tag"}, "cloud_and_tag"),
      MkWhole("schedule.blank_lines", 1, 0, 5),
      MkText("schedule.calculated_formula", "", 128, true),
      MkText("schedule.category", "Walls", 40, false),
      MkSwitch("schedule.column_hidden", false),
      MkText("schedule.header_group", "", 40, true),
      MkSwitch("schedule.is_key", false),
      MkText("schedule.key_name", "Key 1", 40, false),
      MkSwitch("schedule.material_takeoff", false),
      MkSwitch("schedule.multi_category", false),
      MkWhole("sheet.guide_grid_offset_mm", 0, -1000, 1000),
      MkText("sheet.number", "A101", 40, false),
      MkSwitch("sheet.placeholder", false),
      MkSwitch("sheet.reference", false),
      MkChoice("textnote.align", {"left", "centre", "right"}, "left"),
      MkChoice("textnote.justify", {"left", "centre", "right"}, "left"),
      MkChoice("textnote.leader_arrow", {"none", "arrow", "dot", "tick"}, "arrow"),
      MkChoice("textnote.leader_attach", {"top", "middle", "bottom"}, "middle"),
      MkChoice("textnote.leader_style", {"none", "straight", "arc"}, "none"),
      MkReal("textnote.size_mm", 2.5, 0.0, 1000.0, true),
      MkText("textnote.type", "Text", 40, false),
      MkChoice("textnote.valign", {"top", "middle", "bottom"}, "top"),
      MkReal("textnote.width_factor", 1.0, 0.1, 10.0, false),
      MkChoice("view.crop_size", {"view", "annotation"}, "view"),
      MkText("viewport.label", "", 40, true),
      MkReal("viewport.rotation_degrees", 0.0, -180.0, 180.0, false),
      MkSwitch("viewport.title_shown", true),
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

}  // namespace dino8::kernel::revitsheetsched
