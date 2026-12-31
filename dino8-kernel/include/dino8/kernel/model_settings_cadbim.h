#pragma once

// Typed settings of the Options-dialog, Modify-tab, status-bar, open and export groups of the drafting and building-model programs
// (namespace dino8::kernel::cadbimsettings). The setting kinds, their canonical spelling and the refusal rules are those of
// model_settings_table.h (Spec, the Mk builders and Canonical are used as they are); this header only adds its own list of declared
// settings and a model over any such list: Set checks typed text against the declared rules, stores the canonical spelling and refuses
// the rest with a message naming the setting; every change that alters a value is journaled for Undo and Redo; Save writes one
// "key=value" line per setting in key order and Load reads such text back, counting the lines it could not apply.

#include <cstddef>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/model_settings_table.h"

namespace dino8::kernel::cadbimsettings {

using modelsettings::Canonical;
using modelsettings::Kind;
using modelsettings::MkChoice;
using modelsettings::MkColour;
using modelsettings::MkReal;
using modelsettings::MkSwitch;
using modelsettings::MkText;
using modelsettings::MkWhole;
using modelsettings::Spec;
using modelsettings::TrimBlanks;

// The declared settings: key, kind, default and accepted values are this table's own definitions.
inline std::vector<Spec> BuildRegistry() {
  return {
      // drafting program, Options dialog: display
      MkSwitch("ui.scroll_bars", true),
      MkSwitch("ui.large_toolbar_buttons", false),
      MkSwitch("ui.full_path_in_title", true),
      MkSwitch("layout.show_tabs", true),
      MkSwitch("layout.show_printable_area", true),
      MkSwitch("layout.show_paper_background", true),
      MkSwitch("layout.show_paper_shadow", false),
      MkSwitch("layout.page_setup_for_new", true),
      MkSwitch("layout.viewport_for_new", true),
      MkSwitch("display.raster_frame_only", false),
      MkSwitch("display.text_frame_only", false),
      MkSwitch("display.true_silhouettes", false),
      MkWhole("display.arc_smoothness", 1000, 1, 20000),
      MkWhole("display.polyline_curve_segments", 8, 0, 200),
      MkReal("display.rendered_smoothness", 0.5, 0.01, 10, false),
      MkWhole("display.contour_lines", 4, 0, 2000),
      MkWhole("display.xref_fade", 70, 0, 90),
      // open and save
      MkSwitch("save.backup_copy", true),
      MkSwitch("save.full_crc", false),
      MkSwitch("save.session_log", false),
      MkWhole("save.autosave_minutes", 10, 0, 600),
      MkWhole("general.recent_files", 9, 0, 9),
      MkSwitch("xref.allow_refedit_by_others", true),
      // files
      MkText("files.colour_book_folder", "", 260, true),
      MkText("files.publish_log_folder", "", 260, true),
      // plot
      MkText("plot.default_device", "None", 128, false),
      MkChoice("plot.spool_alert", {"always", "first_only", "never"}, "first_only"),
      MkChoice("plot.ole_quality", {"monochrome", "low", "normal", "high", "automatic"}, "automatic"),
      MkChoice("plot.offset_relative_to", {"printable_area", "paper_edge"}, "printable_area"),
      MkChoice("plot.style_behaviour", {"colour_dependent", "named"}, "colour_dependent"),
      // general
      MkSwitch("general.beep_on_error", false),
      MkSwitch("general.tables_read_only", false),
      MkSwitch("hyperlink.tooltip", true),
      MkSwitch("dim.associative", true),
      // snapping, tracking, crosshairs, selection, grips
      MkSwitch("snap.ignore_negative_z", false),
      MkSwitch("track.show_polar_vector", true),
      MkSwitch("crosshair.show_z_axis", false),
      MkChoice("create3d.deletion_control", {"keep_nothing", "keep_profiles", "ask"}, "ask"),
      MkSwitch("select.implied_window", true),
      MkColour("select.crossing_colour", "#00AA00"),
      MkSwitch("grips.enabled", true),
      MkSwitch("grips.show_tips", true),
      MkColour("grips.selected_colour", "#FF0000"),
      MkColour("grips.hover_colour", "#FF7F00"),
      MkWhole("grips.object_limit", 100, 1, 32000),
      // building-model program: Modify tab options, measure, status bar, open, export, user
      MkSwitch("modify.multiple", false),
      MkSwitch("modify.constrain", false),
      MkSwitch("modify.disjoin", false),
      MkSwitch("modify.chain", true),
      MkReal("modify.fillet_radius", 0.5, 0, 1000000, false),
      MkSwitch("measure.chain", false),
      MkSwitch("status.select_by_face", false),
      MkSwitch("status.select_pinned", true),
      MkSwitch("open.audit", false),
      MkChoice("open.worksets", {"specify", "last_viewed", "all_editable", "all_closed"}, "last_viewed"),
      MkChoice("export_image.raster_quality", {"draft", "standard", "high", "maximum"}, "standard"),
      MkText("user.name", "user", 64, false),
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
    if (!Canonical(*sp, text, canon, msg)) return false;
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
      const std::string t = TrimBlanks(line);
      if (t.empty() || t[0] == '#') continue;
      const size_t eq = t.find('=');
      if (eq == std::string::npos) { ++bad; continue; }
      const Spec* sp = FindSpec(TrimBlanks(t.substr(0, eq)));
      std::string canon, msg;
      if (!sp || !Canonical(*sp, t.substr(eq + 1), canon, msg)) { ++bad; continue; }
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

}  // namespace dino8::kernel::cadbimsettings
