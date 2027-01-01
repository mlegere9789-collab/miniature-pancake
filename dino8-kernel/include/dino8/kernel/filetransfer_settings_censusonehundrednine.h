#pragma once

// Typed settings of the import and export option rows (file format options: delimiters, encodings, resolutions, tolerances, scales and switches of exchange files)
// (header only, namespace dino8::kernel::filetransfersettings_censusonehundrednine). The setting kinds, their text rules (Spec, Canonical) come from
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

namespace dino8::kernel::filetransfersettings_censusonehundrednine {

namespace ms = dino8::kernel::modelsettings;

using ms::Kind;
using ms::Spec;

// The declared settings (Dino 8's own names, words, ranges and defaults).
inline std::vector<Spec> BuildRegistry() {
  return {
      ms::MkChoice("import.classification_encoding", {"utf8", "latin1", "utf16"}, "utf8"),
      ms::MkChoice("export.classification_delimiter", {"tab", "comma", "semicolon"}, "tab"),
      ms::MkChoice("keynote.file_delimiter", {"tab", "comma", "semicolon", "pipe"}, "tab"),
      ms::MkReal("export.collada_unit_scale", 1, 0, 1000, true),
      ms::MkWhole("export.threedm_mesh_density", 50, 1, 100),
      ms::MkReal("export.gbxml_merge_tolerance_mm", 1, 0, 1000, false),
      ms::MkReal("import.revit_link_scale", 1, 0, 1000, true),
      ms::MkChoice("import.rhino_layer_mode", {"keep", "flatten", "merge"}, "keep"),
      ms::MkReal("import.solid_chord_tolerance_mm", 0.1, 0, 100, true),
      ms::MkSwitch("import.nx_combine_bodies", false),
      ms::MkSwitch("import.creo_include_hidden", false),
      ms::MkWhole("export.dwfx_dpi", 300, 72, 1200),
      ms::MkReal("export.emf_line_scale", 1, 0, 100, true),
      ms::MkReal("plot.calibration_percent", 100, 50, 150, false),
      ms::MkWhole("autosave.interval_minutes", 10, 1, 1440),
      ms::MkWhole("lock.stale_seconds", 60, 5, 86400),
      ms::MkText("lock.details_text", "", 128, true),
      ms::MkText("palette.export_name", "Palette", 64, false),
      ms::MkChoice("attribute.export_delimiter", {"comma", "tab", "semicolon"}, "comma"),
      ms::MkSwitch("export.collada_apply_modifiers", true),
      ms::MkSwitch("import.collada_fix_orientation", true),
      ms::MkWhole("export.svg_decimals", 3, 0, 8),
      ms::MkReal("export.gpencil_svg_stroke_width_px", 1, 0, 100, true),
      ms::MkChoice("export.gpencil_pdf_page_size", {"a4", "a3", "letter"}, "a4"),
      ms::MkWhole("import.gpencil_svg_resolution", 10, 1, 1000),
      ms::MkChoice("subtitle.file_format", {"srt", "vtt"}, "srt"),
      ms::MkChoice("export.audio_sample_rate_hz", {"22050", "44100", "48000", "96000"}, "48000"),
      ms::MkChoice("export.usd_up_axis", {"y", "z"}, "y"),
      ms::MkWhole("export.obj_float_digits", 6, 1, 17),
      ms::MkReal("export.fbx_unit_scale", 1, 0, 1000, true),
      ms::MkChoice("export.gltf_container", {"glb", "gltf_separate", "gltf_embedded"}, "glb"),
      ms::MkChoice("export.ply_encoding", {"ascii", "binary_little_endian", "binary_big_endian"}, "binary_little_endian"),
      ms::MkReal("import.image_plane_size_mm", 100, 0, 100000, true),
      ms::MkReal("export.freestyle_line_width_px", 1, 0, 100, true),
      ms::MkChoice("asset.import_method", {"link", "append", "append_reuse"}, "link"),
      ms::MkReal("import.gbxml_area_tolerance", 0.001, 0, 1, false),
      ms::MkWhole("import.pdf_resolution_dpi", 150, 72, 600),
      ms::MkChoice("import.image_placement", {"centre", "origin"}, "centre"),
      ms::MkChoice("import.symbology_scope", {"layers", "line_styles", "both"}, "layers"),
      ms::MkSwitch("import.orient_to_view", false),
      ms::MkChoice("export.cad_layer_mapping", {"category", "single_layer"}, "category"),
      ms::MkSwitch("export.sat_solids_only", false),
      ms::MkChoice("export.dwf_quality", {"draft", "standard", "high"}, "standard"),
      ms::MkText("export.database_table_prefix", "d8_", 32, true),
      ms::MkWhole("export.image_pixel_size", 1600, 64, 16384),
      ms::MkWhole("export.walkthrough_frames_per_second", 15, 1, 60),
      ms::MkWhole("export.solar_study_frame_count", 24, 1, 1000),
      ms::MkChoice("export.family_types_delimiter", {"tab", "comma", "semicolon"}, "tab"),
      ms::MkChoice("export.twinmotion_scope", {"selection", "whole_model"}, "selection"),
      ms::MkReal("import.dgn_cell_scale", 1, 0, 1000, true),
      ms::MkReal("import.lwo_smoothing_angle_deg", 45, 0, 180, false),
      ms::MkSwitch("import.sat_heal_bodies", true),
      ms::MkWhole("export.wmf_pen_width_px", 1, 1, 50),
      ms::MkReal("import.xt_tolerance_mm", 0.001, 0, 1, true),
      ms::MkWhole("worksession.reference_limit", 16, 1, 256),
      ms::MkWhole("import.ifczip_size_limit_mb", 512, 1, 8192),
      ms::MkChoice("import.kmz_altitude_mode", {"ground", "absolute"}, "ground"),
      ms::MkWhole("material.file_thumbnail_px", 128, 16, 1024),
      ms::MkWhole("backup.keep_count", 1, 1, 20),
      ms::MkText("style.file_description", "", 256, true),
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

}  // namespace dino8::kernel::filetransfersettings_censusonehundrednine
