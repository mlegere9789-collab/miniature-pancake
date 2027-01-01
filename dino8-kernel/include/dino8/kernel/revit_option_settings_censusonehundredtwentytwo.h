#pragma once

// Typed settings of the option rows of one building-design program (terrain and placement distances, wall, window, level and
// railing options, structural and systems switches, numbering and array counts, reminders, print and export choices)
// (header only, namespace dino8::kernel::revitoptionsettings). The setting kinds, their text rules (Spec, Canonical) come from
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

namespace dino8::kernel::revitoptionsettings {

namespace ms = dino8::kernel::modelsettings;

using ms::Kind;
using ms::Spec;

// The declared settings (Dino 8's own names, words, ranges and defaults).
inline std::vector<Spec> BuildRegistry() {
  return {
      ms::MkReal("topography_contour.interval_m", 1.0, 0.0, 1000.0, true),
      ms::MkReal("toposolid.points_keep_percent", 100.0, 0.0, 100.0, true),
      ms::MkReal("toposolid_subdivision.offset_m", 0.0, -1000.0, 1000.0, false),
      ms::MkReal("project_position.true_north_angle_deg", 0.0, -180.0, 180.0, false),
      ms::MkReal("mass_wall.height_m", 3.0, 0.0, 1000.0, true),
      ms::MkChoice("fitting.allowed_angles", {"any", "step_15", "step_30", "step_45", "step_60", "step_90"}, "any"),
      ms::MkChoice("mep_view.detail_level", {"coarse", "medium", "fine"}, "medium"),
      ms::MkChoice("circuit_path.mode", {"farthest_device", "all_devices", "custom"}, "farthest_device"),
      ms::MkReal("cable_tray.width_m", 0.1, 0.0, 5.0, true),
      ms::MkReal("conduit.offset_m", 0.0, -100.0, 100.0, false),
      ms::MkSwitch("duct.size_lock", false),
      ms::MkText("circuit_naming.separator", "-", 8, true),
      ms::MkChoice("wall_join.auto_mode", {"off", "join", "join_lock"}, "join"),
      ms::MkReal("window.sill_height_m", 0.9, 0.0, 10.0, false),
      ms::MkSwitch("railing.follow_host_slope", true),
      ms::MkSwitch("wall.room_bounding", true),
      ms::MkSwitch("work_plane.show", false),
      ms::MkChoice("datum.extent_mode", {"mode_2d", "mode_3d"}, "mode_3d"),
      ms::MkSwitch("line_family.chain", false),
      ms::MkChoice("face_family.orientation", {"vertical_only", "any"}, "any"),
      ms::MkWhole("stair_number.start_value", 1, 0, 100000),
      ms::MkReal("text_3d.depth_m", 0.05, 0.0, 100.0, true),
      ms::MkReal("level.elevation_m", 0.0, -10000.0, 10000.0, false),
      ms::MkChoice("beam_join.kind", {"square_off", "miter"}, "square_off"),
      ms::MkSwitch("analytical_link.rigid", true),
      ms::MkSwitch("analytical_node.hosting", true),
      ms::MkSwitch("analytical_panel.cladding", false),
      ms::MkChoice("brace.plan_symbol", {"parallel_line", "angled_line", "kicker"}, "parallel_line"),
      ms::MkWhole("area_reinforcement.layer_count", 2, 1, 4),
      ms::MkReal("analytical_alignment.level_search_m", 0.3, 0.0, 100.0, false),
      ms::MkColour("edit_mode.element_colour", "#FFA500"),
      ms::MkChoice("list_lacing.mode", {"shortest", "longest", "cross_product"}, "shortest"),
      ms::MkReal("raster_image.scale", 1.0, 0.0, 1000.0, true),
      ms::MkChoice("wall.location_line", {"wall_centre", "core_centre", "finish_exterior", "finish_interior", "core_exterior", "core_interior"}, "wall_centre"),
      ms::MkReal("wall_sketch.offset_m", 0.0, -1000.0, 1000.0, false),
      ms::MkChoice("shared_parameter.data_type", {"text", "number", "length", "area", "volume", "angle", "slope", "url", "material", "yes_no", "family_type"}, "text"),
      ms::MkWhole("view_control.scale_denominator", 100, 1, 100000),
      ms::MkReal("roof_layer.thickness_m", 0.1, 0.0, 10.0, true),
      ms::MkSwitch("level.create_plan_views", true),
      ms::MkReal("text_type.size_mm", 2.5, 0.0, 1000.0, true),
      ms::MkSwitch("tag_on_place.auto_tag", false),
      ms::MkReal("revolve.angle_deg", 360.0, 0.0, 360.0, true),
      ms::MkWhole("family_array.member_count", 2, 2, 1000),
      ms::MkWhole("linear_array.count", 2, 2, 10000),
      ms::MkSwitch("copy.multiple", false),
      ms::MkReal("scale_tool.factor", 1.0, 0.0, 1000.0, true),
      ms::MkSwitch("mirror.copy", true),
      ms::MkReal("plan_view.view_depth_offset_m", 0.0, -1000.0, 1000.0, false),
      ms::MkWhole("reminder.save_interval_min", 30, 1, 1440),
      ms::MkChoice("detach.worksets", {"preserve", "discard"}, "preserve"),
      ms::MkSwitch("synchronize.compact_central", false),
      ms::MkChoice("ifc_export.boundary_level", {"none", "first", "second"}, "none"),
      ms::MkChoice("ifc_export.tessellation", {"extra_low", "low", "medium", "high"}, "medium"),
      ms::MkSwitch("ifc_export.split_by_storey", false),
      ms::MkChoice("print.orientation", {"portrait", "landscape"}, "portrait"),
      ms::MkChoice("fbx_export.detail", {"low", "medium", "high"}, "medium"),
      ms::MkSwitch("macros.enabled", false),
      ms::MkReal("callout_head.corner_radius_mm", 0.0, 0.0, 100.0, false),
      ms::MkSwitch("view.show_hidden_lines", false),
      ms::MkText("keynote_table.file_name", "keynotes.txt", 128, false),
      ms::MkText("ifc_export_setup.name", "Setup", 64, false),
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

}  // namespace dino8::kernel::revitoptionsettings
