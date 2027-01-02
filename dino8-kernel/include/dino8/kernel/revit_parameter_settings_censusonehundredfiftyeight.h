#pragma once

// Typed settings of the measurable limit, default and mode rows of one program's pain, requirement and interface groups (times, frame rates,
// tolerances in millimetres and percent, counts, sizes, percentages, modes chosen from word lists and switches)
// (header only, namespace dino8::kernel::revitcensusparametersettings). The setting kinds, their text rules (Spec, Canonical) come from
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

namespace dino8::kernel::revitcensusparametersettings {

namespace ms = dino8::kernel::modelsettings;

using ms::Kind;
using ms::Spec;

// The declared settings (Dino 8's own names, words, ranges and defaults).
inline std::vector<Spec> BuildRegistry() {
  return {
      ms::MkReal("detail.repeat_spacing_mm", 100.0, 0.0, 100000.0, true),
      ms::MkReal("detail.repeat_rotation_degrees", 0.0, -360.0, 360.0, false),
      ms::MkReal("framing.section_rotation_degrees", 0.0, -180.0, 180.0, false),
      ms::MkReal("floor.span_direction_degrees", 0.0, 0.0, 180.0, false),
      ms::MkChoice("wall.layer_function", {"structure", "substrate", "insulation", "finish", "membrane"}, "structure"),
      ms::MkSwitch("pattern.drafting_scales_with_view", true),
      ms::MkSwitch("pattern.model_tied_to_model_size", true),
      ms::MkSwitch("ribbon.toggle_on", false),
      ms::MkChoice("api.transaction_mode", {"automatic", "manual", "read_only"}, "manual"),
      ms::MkChoice("tag.mode", {"by_category", "by_material", "by_multicategory"}, "by_category"),
      ms::MkChoice("print.paper_size", {"a0", "a1", "a2", "a3", "a4", "letter", "legal", "tabloid"}, "a4"),
      ms::MkChoice("draw.vertex_format", {"position", "position_normal", "position_colour", "position_normal_colour"}, "position"),
      ms::MkChoice("link.cad_type", {"dwg", "dxf", "dgn"}, "dwg"),
      ms::MkChoice("stair.stringer_type", {"open", "closed", "none"}, "closed"),
      ms::MkChoice("beam.end_release", {"fixed", "pinned", "roller", "free"}, "fixed"),
      ms::MkReal("load.line_kn_per_m", 0.0, -100000.0, 100000.0, false),
      ms::MkWhole("linework.model_scale_rows", 8, 1, 64),
      ms::MkReal("stair.handrail_offset_mm", 0.0, -1000.0, 1000.0, false),
      ms::MkReal("stair.top_rail_height_mm", 900.0, 0.0, 5000.0, true),
      ms::MkSwitch("detail.spacing_controls_visible", true),
      ms::MkChoice("view.default_3d_kind", {"isometric", "perspective"}, "isometric"),
      ms::MkChoice("footing.default_family", {"rectangular", "strip", "circular"}, "rectangular"),
      ms::MkChoice("analytical.default_alignment", {"auto_detect", "projection", "centreline"}, "auto_detect"),
      ms::MkSwitch("dimension.equal_spacing_shown", true),
      ms::MkReal("floor.support_slope_percent", 0.0, -100.0, 100.0, false),
      ms::MkWhole("list.normalize_depth", 1, 0, 64),
      ms::MkReal("curve.offset_distance_mm", 0.0, -1000000.0, 1000000.0, false),
      ms::MkReal("surface.offset_distance_mm", 0.0, -1000000.0, 1000000.0, false),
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

}  // namespace dino8::kernel::revitcensusparametersettings
