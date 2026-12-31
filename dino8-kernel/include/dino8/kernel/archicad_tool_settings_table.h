#pragma once

// Typed option table of the project, work-environment and element-default settings (header only, namespace
// dino8::kernel::archicadtoolsettings). It reuses the setting kinds, the text checks and the canonical spellings of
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

namespace dino8::kernel::archicadtoolsettings {

namespace ms = dino8::kernel::modelsettings;

// The declared settings of the tool, element, attribute, view and interchange groups (wall, slab, roof, mesh, zone, stair, door and window, text, label, surfaces, materials, pens, layers, render, print, trace, lamp, teamwork, IFC and DWG).
inline std::vector<ms::Spec> BuildRegistry() {
  return {
      ms::MkWhole("document.drawing_scale", 100, 1, 100000),
      ms::MkSwitch("wall.link_to_home_story", true),
      ms::MkReal("wall.top_offset", 0, -100000, 100000, false),
      ms::MkReal("slab.offset_to_home_story", 0, -100000, 100000, false),
      ms::MkChoice("slab.structure_type", {"basic", "composite"}, "basic"),
      ms::MkReal("roof.thickness", 300, 0, 100000, true),
      ms::MkReal("mesh.skirt_height", 0, 0, 100000, false),
      ms::MkReal("mesh.base_level", 0, -100000, 100000, false),
      ms::MkReal("mesh.point_elevation", 0, -100000, 100000, false),
      ms::MkText("mesh.edge_surface", "General", 40, false),
      ms::MkReal("zone.manual_area", 0, 0, 1000000000, false),
      ms::MkChoice("stair.riser_type", {"open", "closed", "slanted"}, "closed"),
      ms::MkReal("stair.nosing", 0, 0, 1000, false),
      ms::MkChoice("stair.reference_line", {"left", "centre", "right"}, "centre"),
      ms::MkChoice("door.opening_direction", {"left_in", "left_out", "right_in", "right_out"}, "left_in"),
      ms::MkSwitch("door.swing_arc", true),
      ms::MkReal("window.sill_height", 900, 0, 100000, false),
      ms::MkReal("door.head_height", 2100, 0, 100000, true),
      ms::MkReal("opening.reveal_depth", 0, 0, 10000, false),
      ms::MkChoice("text.frame", {"none", "rectangle", "rounded"}, "none"),
      ms::MkChoice("text.justification", {"left", "centre", "right", "justified"}, "left"),
      ms::MkReal("text.line_spacing", 1.2, 0.5, 10, false),
      ms::MkSwitch("label.leader_line", true),
      ms::MkChoice("label.frame", {"none", "rectangle", "rounded"}, "none"),
      ms::MkWhole("fill.frame_pen", 1, 1, 255),
      ms::MkReal("section.depth_range", 5000, 0, 1000000, true),
      ms::MkReal("sun.intensity", 1, 0, 10, false),
      ms::MkChoice("linetype.scale_mode", {"drawing", "paper"}, "drawing"),
      ms::MkChoice("filltype.scale_mode", {"drawing", "paper"}, "drawing"),
      ms::MkReal("surface.transparency", 0, 0, 100, false),
      ms::MkReal("surface.shininess", 0, 0, 100, false),
      ms::MkColour("surface.glow_colour", "#000000"),
      ms::MkReal("material.thermal_conductivity", 1, 0, 1000, true),
      ms::MkReal("material.density", 1000, 0, 30000, true),
      ms::MkReal("material.heat_capacity", 1000, 0, 100000, true),
      ms::MkSwitch("layer.lock", false),
      ms::MkReal("pen.weight", 0.25, 0, 10, true),
      ms::MkColour("pen.colour", "#000000"),
      ms::MkText("print.pen_set", "Standard", 40, false),
      ms::MkSwitch("layout.auto_number", true),
      ms::MkChoice("view3d.style_engine", {"fast", "standard", "detailed"}, "standard"),
      ms::MkSwitch("ifc.export_hotlink_content", false),
      ms::MkSwitch("ifc.keep_element_id", true),
      ms::MkChoice("issue.status", {"open", "assigned", "closed"}, "open"),
      ms::MkText("issue.assignee", "", 64, true),
      ms::MkSwitch("dwg.paper_space_export", true),
      ms::MkChoice("bimx.navigation_mode", {"walk", "fly"}, "walk"),
      ms::MkChoice("mep.flow_direction", {"forward", "reverse"}, "forward"),
      ms::MkChoice("structure.function_filter", {"all", "load_bearing", "non_load_bearing"}, "all"),
      ms::MkSwitch("teamwork.show_reserved_by_me", false),
      ms::MkSwitch("teamwork.show_reserved_by_others", false),
      ms::MkSwitch("teamwork.show_unreserved", false),
      ms::MkWhole("flythrough.frame_rate", 25, 1, 120),
      ms::MkChoice("render.output_format", {"png", "jpg", "tiff", "bmp"}, "png"),
      ms::MkSwitch("print.black_and_white", false),
      ms::MkReal("trace.opacity", 0.5, 0, 1, false),
      ms::MkColour("trace.colour", "#FF0000"),
      ms::MkReal("lamp.intensity", 1, 0, 1000000, false),
      ms::MkWhole("lamp.colour_temperature", 4000, 1000, 12000),
      ms::MkReal("lamp.cone_angle", 45, 0, 180, true),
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

}  // namespace dino8::kernel::archicadtoolsettings
