#pragma once

// Typed option table of the project, work-environment and element-default settings (header only, namespace
// dino8::kernel::archicadoptions). It reuses the setting kinds, the text checks and the canonical spellings of
// model_settings_table.h (switch, one of a fixed list of words, whole number, real number, colour, text) and adds its own list of
// declared options and its own store. Options::Set takes the text a person types, checks it against the option's declared rules,
// keeps the canonical spelling and refuses anything else with a message that names the option and leaves the stored value as it was.
// Every change that alters a value is journaled so Undo and Redo walk it back and forth; Save writes one "key=value" line per option
// in key order and Load reads such text back (counting the lines it could not apply).

#include <cstddef>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/model_settings_table.h"

namespace dino8::kernel::archicadoptions {

namespace ms = dino8::kernel::modelsettings;

// The declared options of the grid, project location, work environment, quick-bar, screen, element-default and grid-tool groups.
inline std::vector<ms::Spec> BuildRegistry() {
  const std::vector<std::string> pens_lines = {"solid", "dashed", "dotted", "dash_dot"};
  return {
      ms::MkReal("grid.spacing", 500, 0, 100000, true),
      ms::MkSwitch("grid.visible", true),
      ms::MkSwitch("grid.snap", true),
      ms::MkReal("grid.rotation", 0, -180, 180, false),
      ms::MkReal("grid.snap_angle", 15, 0, 90, true),
      ms::MkSwitch("guides.visible", true),
      ms::MkReal("project.sea_level", 0, -1000, 10000, false),
      ms::MkReal("project.site_elevation", 0, -1000, 10000, false),
      ms::MkSwitch("project.legacy_mode", false),
      ms::MkChoice("mouse.middle_button", {"pan", "orbit", "none"}, "pan"),
      ms::MkSwitch("mouse.wheel_zooms", true),
      ms::MkChoice("display.antialiasing", {"off", "2x", "4x", "8x"}, "4x"),
      ms::MkText("workspace.toolbar_scheme", "Standard", 40, false),
      ms::MkChoice("ui.language", {"en", "de", "fr", "es", "it", "ja"}, "en"),
      ms::MkText("ids.prefix", "", 8, true),
      ms::MkChoice("dwg.units", {"mm", "cm", "m", "in", "ft"}, "mm"),
      ms::MkWhole("pointcloud.point_size", 3, 1, 32),
      ms::MkWhole("api.port", 19723, 1024, 65535),
      ms::MkText("view.layer_combination", "All", 40, false),
      ms::MkWhole("view.scale_denominator", 100, 1, 100000),
      ms::MkText("view.pen_set", "Standard", 40, false),
      ms::MkChoice("view.structure_display", {"entire", "core_only", "without_finishes"}, "entire"),
      ms::MkText("view.model_options", "Standard", 40, false),
      ms::MkText("view.graphic_override", "", 40, true),
      ms::MkChoice("view.renovation_filter", {"all", "existing", "demolished", "new"}, "all"),
      ms::MkReal("view.cut_plane_height", 1100, -100000, 100000, false),
      ms::MkChoice("render.default_engine", {"fast", "standard", "detailed"}, "fast"),
      ms::MkSwitch("ui.tooltips", true),
      ms::MkSwitch("screen.hairlines", false),
      ms::MkSwitch("screen.line_weights", true),
      ms::MkSwitch("screen.fills", true),
      ms::MkSwitch("plan.door_swing", true),
      ms::MkSwitch("model.skin_separators", true),
      ms::MkSwitch("zone.boundary_visible", true),
      ms::MkWhole("cursor.size", 16, 1, 64),
      ms::MkColour("selection.marquee_colour", "#3366FF"),
      ms::MkReal("selection.opacity", 0.5, 0, 1, false),
      ms::MkText("story.name", "Story", 64, false),
      ms::MkReal("layout.custom_width", 210, 0, 100000, true),
      ms::MkWhole("render.iso", 100, 50, 25600),
      ms::MkWhole("element.cut_fill_pen", 1, 1, 255),
      ms::MkWhole("element.cut_fill_bg_pen", 0, 0, 255),
      ms::MkWhole("element.cut_line_pen", 1, 1, 255),
      ms::MkChoice("element.uncut_line_type", pens_lines, "solid"),
      ms::MkChoice("element.overhead_line_type", pens_lines, "dashed"),
      ms::MkWhole("element.overhead_line_pen", 2, 1, 255),
      ms::MkSwitch("element.use_fill_origin", false),
      ms::MkSwitch("element.distorted_fill", false),
      ms::MkChoice("element.position", {"exterior", "interior", "undefined"}, "undefined"),
      ms::MkChoice("gridtool.marker", {"none", "circle", "square"}, "circle"),
      ms::MkReal("gridtool.spacing", 3000, 0, 100000, true),
      ms::MkReal("gridtool.offset", 0, -100000, 100000, false),
      ms::MkText("zone.stamp_fields", "name,area", 80, true),
      ms::MkText("model.surface_reference", "General", 40, false),
      ms::MkText("model.surface_opposite", "General", 40, false),
      ms::MkText("model.surface_edge", "General", 40, false),
      ms::MkReal("drawing.rotation", 0, -360, 360, false),
  };
}

inline const std::vector<ms::Spec>& Registry() {
  static const std::vector<ms::Spec> r = BuildRegistry();
  return r;
}

inline const ms::Spec* FindSpec(const std::string& key) {
  for (const ms::Spec& s : Registry())
    if (s.key == key) return &s;
  return nullptr;
}

class Options {
 public:
  Options() { Reset(); }

  bool Has(const std::string& key) const { return values_.count(key) != 0; }
  std::string Get(const std::string& key) const {
    auto it = values_.find(key);
    return it == values_.end() ? std::string() : it->second;
  }
  double Number(const std::string& key) const { return std::strtod(Get(key).c_str(), nullptr); }

  // Sets one option from typed text. Returns false and fills msg when the text is refused (nothing changes).
  bool Set(const std::string& key, const std::string& text, std::string& msg) {
    const ms::Spec* sp = FindSpec(key);
    if (!sp) { msg = key + ": no such option"; return false; }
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

  // One "key=value" line per option, in key order.
  std::string Save() const {
    std::string out;
    for (const auto& kv : values_) out += kv.first + "=" + kv.second + "\n";
    return out;
  }

  // Resets every option to its default, clears the journal, then applies the lines of text; returns how many lines were not applied.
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
      const ms::Spec* sp = FindSpec(ms::TrimBlanks(t.substr(0, eq)));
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
    for (const ms::Spec& s : Registry()) values_[s.key] = s.def;
    journal_.clear();
    cursor_ = 0;
  }
  std::map<std::string, std::string> values_;
  std::vector<Change> journal_;
  size_t cursor_ = 0;
};

}  // namespace dino8::kernel::archicadoptions
