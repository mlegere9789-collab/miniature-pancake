#pragma once

// Typed command and dialog option settings (header only, namespace dino8::kernel::commandoptionsonehundredsix).
// The declaration of one setting (key, kind, default, accepted values) and the reading of typed text come from the typed settings table of
// model_settings_table.h, which this header includes: Spec, the Mk builders and Canonical decide what a text means. This header adds its own
// list of command and dialog option settings (switches, choices, numbers and texts), a Store that holds one value per setting
// (Set takes typed text and refuses every text the table refuses with a message naming the setting; each changed value is journaled so Undo and
// Redo walk it; Save writes one "key=value" line per setting in key order; Load reads such text back and counts the lines it cannot apply).

#include <cmath>
#include <cstddef>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/model_settings_table.h"

namespace dino8::kernel::commandoptionsonehundredsix {

namespace ms = dino8::kernel::modelsettings;
using ms::MkChoice;
using ms::MkReal;
using ms::MkSwitch;
using ms::MkText;
using ms::MkWhole;

inline std::vector<ms::Spec> BuildRegistry() {
  return {
      MkSwitch("areavolume.compute_enabled", true),
      MkChoice("wall.join_style", {"miter", "butt", "square_off"}, "miter"),
      MkChoice("wall.insert_wrapping", {"do_not_wrap", "exterior", "interior", "both"}, "do_not_wrap"),
      MkChoice("roof.rafter_cut", {"plumb", "two_plumb", "square"}, "plumb"),
      MkReal("floor.span_angle_deg", 0.0, -180.0, 180.0, false),
      MkChoice("railing.rail_join", {"extend", "add_segments"}, "extend"),
      MkChoice("curtainwall.cross_section", {"vertical", "slanted"}, "vertical"),
      MkWhole("rebar.cover_mm", 25, 0, 200),
      MkChoice("rebar.set_display", {"all", "first_last", "first", "last", "middle"}, "all"),
      MkReal("steel.shorten_mm", 0.0, 0.0, 10000.0, false),
      MkChoice("framing.symbolic_display", {"model", "symbolic"}, "symbolic"),
      MkText("space.default_building_type", "office", 64, false),
      MkChoice("dimension.auto_wall_reference", {"centre", "faces", "core_centre", "core_faces"}, "centre"),
      MkReal("lineweight.pen_width_mm", 0.18, 0.01, 10.0, false),
      MkReal("text.width_factor", 1.0, 0.1, 10.0, false),
      MkChoice("energy.model_display", {"surfaces", "shaded", "wireframe"}, "shaded"),
      MkSwitch("dividedsurface.nodes_visible", false),
      MkReal("topo.contour_interval_m", 1.0, 0.001, 1000.0, false),
      MkWhole("display.model_transparency", 0, 0, 100),
      MkSwitch("shadows.cast_enabled", false),
      MkWhole("guidegrid.spacing_mm", 1000, 10, 100000),
      MkSwitch("ui.status_bar_visible", true),
      MkWhole("save.max_backups", 3, 0, 100),
      MkText("general.user_name", "user", 64, false),
      MkChoice("ui.theme", {"light", "dark", "system"}, "light"),
      MkSwitch("graphics.smooth_lines", true),
      MkText("spelling.dictionary", "english", 64, false),
      MkWhole("wheel.opacity_percent", 50, 0, 100),
      MkChoice("viewcube.position", {"top_right", "top_left", "bottom_left", "bottom_right"}, "top_right"),
      MkChoice("macros.security", {"disabled", "ask", "enabled"}, "ask"),
      MkChoice("dblclick.family_action", {"edit", "select", "none"}, "edit"),
      MkSwitch("spelling.check_text_notes", true),
      MkChoice("textnote.alignment", {"left", "centre", "right"}, "left"),
      MkChoice("export.dgn_units", {"mm", "m", "inch", "foot"}, "mm"),
      MkWhole("export.image_pixel_size", 1920, 16, 16384),
      MkSwitch("export.nwc_element_properties", false),
      MkSwitch("export.fbx_include_textures", true),
      MkReal("export.sat_tolerance_mm", 0.01, 0.001, 10.0, false),
      MkText("sync.comment", "", 256, true),
      MkSwitch("relinquish.standard_worksets", true),
      MkChoice("open.detach_mode", {"none", "detach_keep_worksets", "detach_discard_worksets"}, "none"),
      MkChoice("open.workset_choice", {"all", "none", "last_viewed"}, "all"),
      MkChoice("tempdim.opening_reference", {"centre", "edges"}, "centre"),
      MkText("startview.name", "default", 64, false),
      MkChoice("analysis.display_style", {"surface", "vectors", "deformed"}, "surface"),
      MkWhole("override.transparency_percent", 0, 0, 100),
      MkText("assembly.name_format", "assembly", 64, false),
      MkReal("coordination.monitor_offset_mm", 0.0, 0.0, 1000.0, false),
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

class Store {
 public:
  Store() { Reset(); }

  bool Has(const std::string& key) const { return values_.count(key) != 0; }
  std::string Get(const std::string& key) const {
    auto it = values_.find(key);
    return it == values_.end() ? std::string() : it->second;
  }
  double Number(const std::string& key) const { return std::strtod(Get(key).c_str(), nullptr); }

  // Sets one setting from typed text. Returns false and fills msg when the text is refused (nothing changes).
  bool Set(const std::string& key, const std::string& text, std::string& msg) {
    const ms::Spec* sp = FindSpec(key);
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

}  // namespace dino8::kernel::commandoptionsonehundredsix
