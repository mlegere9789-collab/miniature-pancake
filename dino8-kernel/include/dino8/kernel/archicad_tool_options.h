#pragma once

// Typed tool and command options (header only, namespace dino8::kernel::archicadtooloptions). The option declarations are this table's own: a key,
// a kind (switch, one of a fixed list of words, whole number, real number, colour, text), a default and the values it accepts. The kinds and the
// checking of typed text come from the typed settings table in model_settings_table.h (Spec, the Mk builders, Canonical); this header adds the declared
// options of the drafting tools and commands and a document-state model: Set takes typed text, stores the canonical spelling or refuses it with a message
// that names the option, every change is journaled for Undo and Redo, Save writes one "key=value" line per option in key order and Load reads it back.

#include <cstddef>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/model_settings_table.h"

namespace dino8::kernel::archicadtooloptions {

namespace ms = dino8::kernel::modelsettings;

inline std::vector<ms::Spec> BuildRegistry() {
  return {
      ms::MkChoice("select.marquee_shape", {"rectangular", "rotated", "polygonal"}, "rectangular"),
      ms::MkChoice("select.marquee_story_scope", {"single_story", "all_stories"}, "single_story"),
      ms::MkChoice("wall.geometry_method", {"straight", "trapezoid", "polygonal", "curved"}, "straight"),
      ms::MkWhole("wall.top_link_offset", 1, -50, 50),
      ms::MkChoice("beam.section_kind", {"rectangular", "profile"}, "rectangular"),
      ms::MkReal("slab.slope_degrees", 0, 0, 89, false),
      ms::MkChoice("slab.geometry_method", {"polygonal", "rectangular", "from_walls"}, "polygonal"),
      ms::MkChoice("roof.geometry_method", {"single_plane", "multi_plane", "polygonal"}, "single_plane"),
      ms::MkChoice("morph.creation_method", {"polygon", "extruded", "box"}, "polygon"),
      ms::MkReal("mesh.level_step", 1, 0, 1000, true),
      ms::MkText("zone.name", "Zone", 64, false),
      ms::MkChoice("zone.geometry_method", {"inner_edge", "reference_line", "manual"}, "inner_edge"),
      ms::MkSwitch("stair.show_walking_line", true),
      ms::MkSwitch("stair.show_break_mark", true),
      ms::MkReal("railing.toprail_height", 1, 0, 5, true),
      ms::MkWhole("railing.rail_count", 2, 0, 20),
      ms::MkReal("railing.baluster_spacing", 0.12, 0, 5, true),
      ms::MkReal("curtainwall.mullion_width", 0.05, 0, 1, true),
      ms::MkReal("curtainwall.boundary_frame_width", 0.06, 0, 1, true),
      ms::MkSwitch("curtainwall.allow_custom_frames", true),
      ms::MkReal("curtainwall.main_panel_thickness", 0.02, 0, 1, true),
      ms::MkReal("curtainwall.boundary_panel_thickness", 0.03, 0, 1, true),
      ms::MkSwitch("curtainwall.allow_custom_panels", true),
      ms::MkWhole("curtainwall.scheme_columns", 4, 1, 200),
      ms::MkChoice("opening.anchor_point", {"center", "left", "right", "bottom", "top"}, "center"),
      ms::MkChoice("text.width_mode", {"auto", "fixed"}, "auto"),
      ms::MkChoice("text.list_style", {"none", "bullet", "numbered"}, "none"),
      ms::MkReal("text.tab_stop_spacing", 10, 0, 100, true),
      ms::MkChoice("label.kind", {"simple", "text", "symbol"}, "simple"),
      ms::MkChoice("arc.circle_method", {"three_points", "diameter", "center_radius"}, "center_radius"),
      ms::MkChoice("arc.arc_method", {"center", "three_points", "tangent"}, "center"),
      ms::MkChoice("polyline.segment_kind", {"straight", "arc", "bezier"}, "straight"),
      ms::MkSwitch("section.show_marker", true),
      ms::MkChoice("detail.boundary_shape", {"rectangle", "polygon", "ellipse"}, "rectangle"),
      ms::MkWhole("camera.set_frames", 120, 2, 2000),
      ms::MkChoice("view3d.engine", {"shaded", "internal"}, "shaded"),
      ms::MkChoice("view3d.projection", {"perspective", "parallel", "isometric", "military"}, "perspective"),
      ms::MkReal("hotlink.rotation_degrees", 0, -360, 360, false),
      ms::MkColour("teamwork.reserved_color", "#FF8000"),
      ms::MkColour("reference.compare_color", "#00AA55"),
      ms::MkReal("reference.offset_x", 0, -1000000, 1000000, false),
      ms::MkSwitch("view.ghost_story_enabled", false),
      ms::MkChoice("tracker.coordinate_mode", {"absolute", "relative", "polar"}, "relative"),
      ms::MkChoice("story.visibility_mode", {"all", "current", "range"}, "all"),
      ms::MkText("find.criterion_story", "", 32, true),
      ms::MkSwitch("window.show_marker", true),
      ms::MkReal("lamp.cone_angle", 60, 0, 180, true),
      ms::MkSwitch("window.shutter_enabled", false),
      ms::MkSwitch("window.blind_enabled", false),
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

class Model {
 public:
  Model() { Reset(); }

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

}  // namespace dino8::kernel::archicadtooloptions
