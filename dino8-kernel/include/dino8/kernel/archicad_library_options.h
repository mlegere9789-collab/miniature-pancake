#pragma once

// Typed library part, GDL parameter, attribute and find options (header only, namespace dino8::kernel::archicadlibraryoptions). The option declarations are this table's own: a key,
// a kind (switch, one of a fixed list of words, whole number, real number, colour, text), a default and the values it accepts. The kinds and the
// checking of typed text come from the typed settings table in model_settings_table.h (Spec, the Mk builders, Canonical); this header adds the declared
// options of library parts, GDL parameter types, attributes and find criteria and a document-state model: Set takes typed text, stores the canonical spelling or refuses it with a message
// that names the option, every change is journaled for Undo and Redo, Save writes one "key=value" line per option in key order and Load reads it back.

#include <cstddef>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/model_settings_table.h"

namespace dino8::kernel::archicadlibraryoptions {

namespace ms = dino8::kernel::modelsettings;

inline std::vector<ms::Spec> BuildRegistry() {
  return {
      ms::MkReal("gdl.param_default_length", 1.0, -1000000.0, 1000000.0, false),
      ms::MkReal("gdl.param_default_angle", 0.0, -360.0, 360.0, false),
      ms::MkWhole("gdl.param_default_integer", 0, -1000000, 1000000),
      ms::MkReal("gdl.param_default_real", 0.0, -1000000.0, 1000000.0, false),
      ms::MkSwitch("gdl.param_default_boolean", false),
      ms::MkText("gdl.param_default_string", "", 64, true),
      ms::MkWhole("gdl.param_default_material", 1, 1, 4096),
      ms::MkWhole("gdl.param_default_fill", 1, 1, 4096),
      ms::MkWhole("gdl.param_default_line_type", 1, 1, 1024),
      ms::MkWhole("gdl.param_default_pen", 1, 1, 255),
      ms::MkWhole("gdl.param_default_building_material", 1, 1, 4096),
      ms::MkWhole("gdl.param_default_profile", 1, 1, 4096),
      ms::MkChoice("gdl.separator_style", {"line", "blank", "dotted"}, "line"),
      ms::MkText("gdl.title_text", "Title", 48, false),
      ms::MkChoice("gdl.parameter_flag", {"none", "child", "bold", "unique", "hidden"}, "none"),
      ms::MkChoice("gdl.preview_format", {"png", "jpeg", "none"}, "png"),
      ms::MkText("gdl.keywords", "", 128, true),
      ms::MkText("gdl.description", "", 256, true),
      ms::MkChoice("library.object_subtype", {"plain", "door", "window", "zone_stamp", "label", "marker", "light", "stair_component", "railing_component", "curtain_wall_component", "dimension_marker", "level_dimension"}, "plain"),
      ms::MkWhole("gdl.circle_segments", 36, 3, 360),
      ms::MkReal("gdl.arc_tolerance", 0.01, 0.0, 1.0, true),
      ms::MkChoice("gdl.shadow_mode", {"auto", "on", "off"}, "auto"),
      ms::MkWhole("gdl.current_fill", 1, 1, 4096),
      ms::MkWhole("gdl.current_material", 1, 1, 4096),
      ms::MkText("find.criterion_layer", "", 64, true),
      ms::MkWhole("find.criterion_pen", 1, 1, 255),
      ms::MkText("find.criterion_part_name", "", 64, true),
      ms::MkChoice("library.door_kind", {"single", "double", "sliding", "garage"}, "single"),
      ms::MkChoice("library.window_kind", {"casement", "double_hung", "fixed"}, "casement"),
      ms::MkText("classification.annotation", "", 256, true),
      ms::MkText("favorites.folder_name", "Favorites", 48, false),
      ms::MkChoice("favorites.exchange_format", {"json", "text"}, "json"),
      ms::MkChoice("hotlink.layer_mapping", {"keep_names", "prefix_module", "merge_by_name"}, "keep_names"),
      ms::MkReal("mep.insulation_thickness", 0.025, 0.0, 0.5, true),
      ms::MkReal("pet.fillet_radius", 0.1, 0.0, 1000.0, true),
      ms::MkText("render.scene_name", "Scene 1", 48, false),
      ms::MkSwitch("document.cover_hidden", false),
      ms::MkChoice("composite.skin_fill_orientation", {"element_origin", "project_origin", "skin_origin"}, "element_origin"),
      ms::MkSwitch("window.interior_sill", true),
      ms::MkSwitch("window.exterior_sill", true),
      ms::MkSwitch("door.threshold", false),
      ms::MkReal("fill.vector_line_spacing", 5.0, 0.0, 1000.0, true),
      ms::MkReal("buildingmaterial.cut_fill_scale", 1.0, 0.0, 100.0, true),
      ms::MkChoice("property.choice_pick_mode", {"single", "multiple"}, "single"),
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

}  // namespace dino8::kernel::archicadlibraryoptions
