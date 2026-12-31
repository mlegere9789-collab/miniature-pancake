#pragma once

// Typed settings of the plotting, printing, publishing, sheet set and PDF, DWF and image export options (page setup, plot area and offset, plot style pens, shaded plot quality, publish log, publish scope, layout regeneration)
// (header only, namespace dino8::kernel::publishprintsettings). The setting kinds, their text rules (Spec, Canonical) come from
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

namespace dino8::kernel::publishprintsettings {

namespace ms = dino8::kernel::modelsettings;

using ms::Kind;
using ms::Spec;

// The declared settings (Dino 8's own names, words, ranges and defaults).
inline std::vector<Spec> BuildRegistry() {
  return {
      ms::MkText("layout.current_tab", "Model", 255, false),
      ms::MkText("sheetset.found_file", "", 260, true),
      ms::MkChoice("layout.layer_override_display", {"hidden", "shown", "highlighted"}, "shown"),
      ms::MkText("plot.prolog_section_name", "", 64, true),
      ms::MkSwitch("plot.use_last_successful", false),
      ms::MkText("plot.layer0_style", "Normal", 64, false),
      ms::MkText("plot.object_style", "ByLayer", 64, false),
      ms::MkSwitch("plot.background_processing", true),
      ms::MkSwitch("publish.log_enabled", true),
      ms::MkSwitch("publish.log_single_file", false),
      ms::MkChoice("layout.regen_mode", {"on_tab_switch", "cache_model_tab", "cache_all_tabs"}, "cache_model_tab"),
      ms::MkSwitch("layout.cache_tabs", true),
      ms::MkSwitch("linetype.use_paper_units", true),
      ms::MkText("plot.device_name", "None", 128, false),
      ms::MkChoice("plot.area", {"display", "extents", "layout", "view", "window"}, "layout"),
      ms::MkSwitch("plot.centered", true),
      ms::MkReal("plot.offset_x_mm", 0, -10000, 10000, false),
      ms::MkReal("plot.offset_y_mm", 0, -10000, 10000, false),
      ms::MkChoice("plot.shade_quality", {"draft", "preview", "normal", "presentation", "maximum", "custom"}, "normal"),
      ms::MkSwitch("plot.hide_paperspace_objects", false),
      ms::MkWhole("plotstyle.pen_number", 0, 0, 255),
      ms::MkWhole("plotstyle.virtual_pen", 0, 0, 255),
      ms::MkSwitch("plotstyle.adaptive_adjustment", false),
      ms::MkChoice("plotstyle.line_end_style", {"butt", "square", "round", "diamond"}, "round"),
      ms::MkSwitch("publish.password_protect", false),
      ms::MkSwitch("layer.plot", true),
      ms::MkSwitch("block.match_layout_orientation", false),
      ms::MkText("sheetset.view_category", "", 64, true),
      ms::MkText("publisher.set_name", "Publisher Set", 64, false),
      ms::MkSwitch("print.selected_area_only", false),
      ms::MkChoice("publish.scope", {"all_sheets", "selected_sheets", "selected_views"}, "all_sheets"),
      ms::MkChoice("print.range", {"current_window", "visible_portion", "selected_views_sheets"}, "selected_views_sheets"),
      ms::MkSwitch("print.hide_scope_boxes", true),
      ms::MkText("publish.sheet_set_name", "Sheet Set", 64, false),
      ms::MkSwitch("pdf.export_combine_files", false),
      ms::MkText("dwf.export_setup_name", "Default", 64, false),
      ms::MkChoice("print.destination", {"printer", "file", "combined_file"}, "printer"),
      ms::MkChoice("print.orientation", {"portrait", "landscape"}, "portrait"),
      ms::MkWhole("print.copies", 1, 1, 999),
      ms::MkReal("view.sheet_size_zoom_factor", 1, 0, 16, true),
      ms::MkChoice("layout.export_image_format", {"png", "jpg", "tif"}, "png"),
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

}  // namespace dino8::kernel::publishprintsettings
