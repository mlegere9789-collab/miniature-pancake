#pragma once

// Typed settings with a description text, a listing, reset to default and undo of resets, for a set of 60 settings of the bim, cad, render and
// animation programs (switches, word lists, whole numbers and decimals).
// (header only, namespace dino8::kernel::settingsresetcensusonehundredsixtytwo). The setting kinds and their text rules (Spec, Canonical) come from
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

namespace dino8::kernel::settingsresetcensusonehundredsixtytwo {

namespace ms = dino8::kernel::modelsettings;

using ms::Kind;
using ms::Spec;

// The declared settings (Dino 8's own names, words, ranges and defaults).
inline std::vector<Spec> BuildRegistry() {
  return {
      ms::MkChoice("layout_id.mode", {"subset_hierarchy", "flat"}, "subset_hierarchy"),
      ms::MkChoice("output.stereo_views_format", {"stereo_3d", "multiview"}, "stereo_3d"),
      ms::MkChoice("macros.security", {"disabled", "ask", "enabled"}, "ask"),
      ms::MkChoice("door.opening_direction", {"left_in", "left_out", "right_in", "right_out"}, "left_in"),
      ms::MkChoice("boundary.point_support", {"fixed", "pinned", "roller", "free"}, "fixed"),
      ms::MkChoice("export.nwc_coordinates", {"shared", "internal"}, "shared"),
      ms::MkChoice("export.ply_encoding", {"ascii", "binary_little_endian", "binary_big_endian"}, "binary_little_endian"),
      ms::MkChoice("drawing.update_mode", {"auto", "manual"}, "auto"),
      ms::MkChoice("layout.list_format", {"none", "bullets", "numbers", "letters"}, "none"),
      ms::MkChoice("object.parent.bone_follow", {"absolute", "relative"}, "absolute"),
      ms::MkChoice("file.kml_altitude_mode", {"clamp_to_ground", "relative_to_ground", "absolute"}, "clamp_to_ground"),
      ms::MkChoice("link_display.mode", {"by_host", "by_linked_view", "custom"}, "by_host"),
      ms::MkChoice("plot.area", {"display", "extents", "layout", "view", "window"}, "layout"),
      ms::MkChoice("camera.lens_type", {"perspective", "orthographic", "panoramic"}, "perspective"),
      ms::MkChoice("sysvar.visual_style_transparency_quality", {"low", "medium", "high"}, "medium"),
      ms::MkChoice("saf_export.scope", {"whole_project", "visible", "selection"}, "whole_project"),
      ms::MkChoice("file.bmp_bit_depth", {"8", "24", "32"}, "24"),
      ms::MkChoice("texture_mapping_table.default_kind", {"planar", "box", "sphere", "cylinder"}, "planar"),
      ms::MkSwitch("render.light_linking", false),
      ms::MkSwitch("database_connect.manager_loaded", false),
      ms::MkSwitch("camera.motion_blur", false),
      ms::MkSwitch("measure.chain", false),
      ms::MkSwitch("dimstyle.place_text_manually", false),
      ms::MkSwitch("modifier_tape.guide_creation", false),
      ms::MkSwitch("mesh_face_list.split_quads", false),
      ms::MkSwitch("viewlayer.pass_glossy_indirect", false),
      ms::MkSwitch("view_layer.pass_material_index", false),
      ms::MkSwitch("gizmo_camera.show_focus", false),
      ms::MkSwitch("select.links", true),
      ms::MkSwitch("sysvar.drawing_writable", true),
      ms::MkSwitch("snap.tangents", false),
      ms::MkSwitch("save.links_index", true),
      ms::MkWhole("sculpt.pose.smooth_iterations", 4, 0, 100),
      ms::MkWhole("uv.sync_frames", 1, 0, 60),
      ms::MkWhole("flexduct.max_length_mm", 1800, 100, 20000),
      ms::MkWhole("snap.dwell_ms", 150, 0, 5000),
      ms::MkWhole("quad_subdivision.levels", 1, 0, 6),
      ms::MkWhole("cabletray.fitting_radius_mm", 150, 10, 2000),
      ms::MkWhole("instancing.gpu_threshold_count", 1000, 2, 1000000),
      ms::MkWhole("object.build_minutes", 15, 1, 600),
      ms::MkWhole("hatch.gradient.inverted_spherical.centre_y_percent", 50, 0, 100),
      ms::MkWhole("export.webm_bitrate_kbps", 5000, 100, 100000),
      ms::MkWhole("remesh.keep_detail_percent", 50, 0, 100),
      ms::MkWhole("shadow.intensity", 50, 1, 100),
      ms::MkWhole("error.dead_ends_max", 0, 0, 1000),
      ms::MkWhole("exchange.incremental_minutes", 1, 1, 600),
      ms::MkWhole("player.start_ms", 300, 1, 60000),
      ms::MkWhole("phase.view_phase", 1, 1, 99),
      ms::MkReal("selection.opacity", 0.5, 0.0, 1.0, false),
      ms::MkReal("pencil_layer.opacity", 1.0, 0.0, 1.0, false),
      ms::MkReal("unwrap.seconds", 2.0, 0.0, 600.0, true),
      ms::MkReal("import.lwo_smoothing_angle_deg", 45.0, 0.0, 180.0, false),
      ms::MkReal("measure.error_units", 1e-06, 0.0, 1.0, true),
      ms::MkReal("asset.lod_fade_width", 2.0, 0.0, 1000.0, false),
      ms::MkReal("instance_reference_geometry.scale_factor", 1.0, 0.0, 1000.0, true),
      ms::MkReal("extension.isolate_seconds", 1.0, 0.0, 60.0, true),
      ms::MkReal("gdl.param_default_angle", 0.0, -360.0, 360.0, false),
      ms::MkReal("image_diff.max_percent", 0.5, 0.0, 100.0, false),
      ms::MkReal("aggregation_connection.angle", 0.0, -180.0, 180.0, false),
      ms::MkReal("cycles.render_noise_threshold", 0.01, 0.0, 1.0, true),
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

}  // namespace dino8::kernel::settingsresetcensusonehundredsixtytwo
