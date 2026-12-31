#pragma once

// Typed settings of the import, export, file-format, document-unit and preference groups of the modelling, layout and scripting programs
// (namespace dino8::kernel::interchangesettings). The setting kinds, their canonical spelling and the refusal rules are those of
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

namespace dino8::kernel::interchangesettings {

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
      MkChoice("import.target_kind", {"geometry", "image", "cad"}, "geometry"),
      MkChoice("export.model_format", {"obj", "stl", "gltf", "dae", "ifc"}, "obj"),
      MkChoice("export.graphic_kind", {"image", "vector"}, "image"),
      MkChoice("export.slice_format", {"dxf", "dwg"}, "dxf"),
      MkChoice("export.animation_output", {"video", "image_sequence"}, "video"),
      MkSwitch("terrain.visible", true),
      MkSwitch("window.dialogs_hidden", false),
      MkSwitch("start.welcome_visible", true),
      MkChoice("toolbar.placement", {"docked", "floating"}, "docked"),
      MkColour("photo_grid.colour", "#FF0000"),
      MkText("import.classification_file", "", 260, true),
      MkChoice("template.simple_units", {"inches", "feet", "millimetres", "centimetres", "metres"}, "inches"),
      MkChoice("template.engineering_units", {"inches", "feet", "millimetres", "centimetres", "metres"}, "feet"),
      MkReal("export.usdz_metres_per_unit", 1, 0, 1000, true),
      MkReal("import.dem_vertical_scale", 1, 0, 1000, true),
      MkWhole("import.ddf_sample_step", 1, 1, 1000),
      MkSwitch("export.jpg_progressive", false),
      MkSwitch("export.png_transparent", false),
      MkChoice("export.tif_compression", {"none", "lzw", "packbits"}, "lzw"),
      MkSwitch("import.tga_flip_vertical", false),
      MkSwitch("import.psd_flatten_layers", true),
      MkWhole("export.mp4_frame_rate", 30, 1, 120),
      MkWhole("export.webm_bitrate_kbps", 5000, 100, 100000),
      MkWhole("export.avi_frame_rate", 25, 1, 120),
      MkWhole("export.mov_frame_rate", 24, 1, 120),
      MkReal("export.hidden_line_profile_weight", 1, 0, 20, false),
      MkChoice("layout.paper_orientation", {"portrait", "landscape"}, "landscape"),
      MkReal("layout.grid_major_spacing", 1, 0, 1000000, true),
      MkChoice("layout.document_units", {"inches", "feet", "millimetres", "centimetres", "metres"}, "inches"),
      MkText("layout.image_editor_path", "", 260, true),
      MkSwitch("layout.show_start_window", true),
      MkChoice("shape.start_arrow", {"none", "open", "filled", "dot", "slash"}, "none"),
      MkChoice("shape.end_arrow", {"none", "open", "filled", "dot", "slash"}, "none"),
      MkChoice("dimension.unit_format", {"decimal", "fractional", "architectural", "engineering"}, "decimal"),
      MkChoice("dimension.end_style", {"none", "open", "filled", "dot", "slash"}, "filled"),
      MkChoice("dimension.text_position", {"above", "centred", "outside"}, "centred"),
      MkText("export.pdf_page_range", "all", 128, false),
      MkColour("text.colour", "#000000"),
      MkSwitch("text.superscript", false),
      MkSwitch("text.subscript", false),
      MkReal("shape.arrow_scale", 4, 0, 100, true),
      MkText("print.tile_range", "all", 128, true),
      MkChoice("file.bmp_bit_depth", {"8", "24", "32"}, "24"),
      MkWhole("file.jpg_quality", 90, 1, 100),
      MkWhole("file.png_compression", 6, 0, 9),
      MkChoice("file.tif_compression", {"none", "lzw", "packbits"}, "lzw"),
      MkSwitch("file.tga_rle", false),
      MkChoice("file.pdf_page_size", {"a4", "a3", "letter", "legal"}, "a4"),
      MkReal("file.emf_line_scale", 1, 0.25, 100, false),
      MkSwitch("file.kmz_compress", true),
      MkChoice("file.kml_altitude_mode", {"clamp_to_ground", "relative_to_ground", "absolute"}, "clamp_to_ground"),
      MkChoice("file.step_schema", {"ap203", "ap214", "ap242"}, "ap214"),
      MkSwitch("file.fbx_binary", true),
      MkWhole("file.e57_decimal_places", 6, 0, 9),
      MkWhole("file.model_save_version", 8, 2, 8),
      MkWhole("file.backup_copies", 1, 1, 99),
      MkReal("file.slc_layer_thickness", 0.5, 0, 1000, true),
      MkWhole("export.hires_width_px", 4096, 16, 32768),
      MkChoice("file.save_format", {"gh", "ghx"}, "gh"),
      MkText("files.settings_folder", "", 260, true),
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

}  // namespace dino8::kernel::interchangesettings
