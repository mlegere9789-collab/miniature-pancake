#pragma once

// Typed exchange-format options (header only, namespace dino8::kernel::exchangeoptions): the import and export options of the
// CAD, IFC, OBJ and STL file formats as typed settings. It uses the setting kinds, the builders and the text checker of the typed
// settings table in model_settings_table.h (the same canonical spellings and refusal messages); only the list of declared options and the
// holder class are here. A setting has a key, a kind, a default and the values it accepts. Set takes the text a person types, stores the
// canonical spelling, and refuses anything else with a message that names the option, leaving the stored value as it was. Every change that
// alters a value is journaled so Undo and Redo walk it back and forth; Save writes one "key=value" line per option in key order and Load reads
// such text back, counting the lines it could not apply. The names, words, ranges and defaults are Dino 8's own.

#include <cstddef>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/model_settings_table.h"

namespace dino8::kernel::exchangeoptions {

namespace ms = dino8::kernel::modelsettings;
using ms::Kind;
using ms::Spec;

inline std::vector<Spec> BuildRegistry() {
  return {
      ms::MkText("cad.translator_setup_name", "Default", 64, false),
      ms::MkText("ifc.scheme_name", "Default scheme", 64, false),
      ms::MkChoice("ifc.reference_import_mode", {"reference", "editable"}, "reference"),
      ms::MkChoice("ifc.property_mapping_mode", {"none", "by_name", "custom_table"}, "by_name"),
      ms::MkChoice("ifc.type_mapping_mode", {"automatic", "custom_table"}, "automatic"),
      ms::MkText("ifc.custom_property_set_name", "", 64, true),
      ms::MkText("dwg.translator_layer_table_name", "Layers", 64, false),
      ms::MkReal("dwg.linetype_scale", 1.0, 0.0, 1000.0, true),
      ms::MkText("dwg.fallback_font", "Sans", 64, false),
      ms::MkChoice("dwg.block_import_mode", {"group", "component", "explode"}, "component"),
      ms::MkChoice("dwg.export_3d_mode", {"none", "mesh", "solid"}, "mesh"),
      ms::MkChoice("dxf.layer_name_case", {"keep", "upper", "lower"}, "keep"),
      ms::MkChoice("cad.xref_mode", {"ignore", "link", "bind"}, "link"),
      ms::MkWhole("obj.export_precision", 6, 1, 12),
      ms::MkChoice("stl.export_encoding", {"binary", "ascii"}, "binary"),
      ms::MkSwitch("obj.import_as_part", true),
      ms::MkSwitch("ifc.link_read_only", true),
      ms::MkChoice("dwg.link_reference_mode", {"overlay", "attach"}, "overlay"),
      ms::MkChoice("dxf.import_encoding", {"auto", "utf8", "ansi1252"}, "auto"),
      ms::MkChoice("dxf.export_version", {"r12", "2000", "2004", "2007", "2010", "2013", "2018"}, "2018"),
      ms::MkChoice("ifc.import_unit_source", {"file", "model"}, "file"),
      ms::MkChoice("ifc.export_schema", {"ifc2x3", "ifc4", "ifc4x3"}, "ifc4"),
      ms::MkChoice("stl.import_unit", {"mm", "cm", "m", "inch"}, "mm"),
      ms::MkChoice("cad.link_positioning", {"origin_to_origin", "center_to_center", "shared_coordinates"}, "origin_to_origin"),
      ms::MkText("ifc.open_mapping_file", "", 260, true),
      ms::MkChoice("dwg.import_unit", {"auto", "mm", "cm", "m", "inch", "foot"}, "auto"),
      ms::MkChoice("dwg.export_file_version", {"2000", "2004", "2007", "2010", "2013", "2018"}, "2018"),
      ms::MkChoice("ifc.export_file_format", {"ifc", "ifcxml", "ifczip"}, "ifc"),
      ms::MkSwitch("ifc.import_keep_properties", true),
      ms::MkText("dwg.export_setup_name", "Default", 64, false),
      ms::MkChoice("ifc.export_base_point", {"project_base", "survey_point", "shared_site"}, "project_base"),
      ms::MkChoice("dwg.export_layer_mapping", {"keep", "by_category", "custom_table"}, "keep"),
      ms::MkReal("dwg.export_line_scale", 1.0, 0.0, 1000.0, true),
      ms::MkChoice("dwg.export_hatch_mode", {"native", "lines", "none"}, "native"),
      ms::MkChoice("dwg.export_text_mode", {"single_line", "multiline"}, "multiline"),
      ms::MkColour("dwg.export_default_colour", "#FFFFFF"),
      ms::MkChoice("dwg.export_solid_mode", {"polymesh", "acis"}, "polymesh"),
      ms::MkChoice("dwg.export_coordinate_system", {"model", "shared"}, "model"),
      ms::MkText("dwg.export_layer_standard_file", "", 260, true),
      ms::MkSwitch("dwg.read_recover_errors", false),
      ms::MkText("stl.export_header_text", "", 79, true),
      ms::MkSwitch("dwg.import_merge_coplanar", true),
      ms::MkChoice("dwg.export_geometry_kind", {"faces", "edges", "both"}, "both"),
      ms::MkChoice("dxf.export_geometry_kind", {"faces", "edges", "both"}, "both"),
      ms::MkReal("stl.export_weld_tolerance", 0.0001, 0.0, 10.0, false),
      ms::MkSwitch("obj.export_write_normals", true),
      ms::MkChoice("cad.insert_layer_handling", {"keep", "merge_to_current"}, "keep"),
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

  // Sets one option from typed text. Returns false and fills msg when the text is refused (nothing changes).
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

}  // namespace dino8::kernel::exchangeoptions
