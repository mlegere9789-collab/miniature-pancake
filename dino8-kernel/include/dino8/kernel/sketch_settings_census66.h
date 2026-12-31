#pragma once

// Typed document and tool settings of Dino 8 (view, dimension, text, print, animation, layout and shape settings and two canvas settings) (header only, namespace dino8::kernel::censussixtysixsettings).
// It reuses the setting kinds, the Spec record, the builders and the checking function Canonical of model_settings_table.h
// (namespace dino8::kernel::modelsettings) and adds its own table of settings and its own store. The store takes the text a person
// types, checks it against the setting's declared rules, keeps the canonical spelling, refuses anything else with a message that names the
// setting and leaves the stored value as it was, journals every change for Undo and Redo, writes one "key=value" line per setting in key
// order (Save) and reads such text back (Load, which counts the lines it could not apply). Every name, range and default is a choice of
// this table, made from the wording of the Register rows.

#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/model_settings_table.h"

namespace dino8::kernel::censussixtysixsettings {

namespace ms = dino8::kernel::modelsettings;

inline std::vector<ms::Spec> BuildRegistry() {
  return {
      ms::MkText("object.display_name", "Component", 64, false),
      ms::MkSwitch("parameter.unitize", false),
      ms::MkSwitch("view.edges", true),
      ms::MkSwitch("view.back_edges", false),
      ms::MkSwitch("view.monochrome", false),
      ms::MkChoice("context.rest_of_model", {"visible", "dimmed", "hidden"}, "visible"),
      ms::MkChoice("context.similar_instances", {"visible", "dimmed", "hidden"}, "visible"),
      ms::MkSwitch("view.photo_overlay", true),
      ms::MkSwitch("draw.click_drag_release", false),
      ms::MkSwitch("draw.continue_line", false),
      ms::MkSwitch("texture.projected", false),
      ms::MkChoice("dimension.text_align", {"screen", "line"}, "screen"),
      ms::MkSwitch("dimension.highlight_unanchored", false),
      ms::MkChoice("dimension.text_position", {"above", "centered", "outside"}, "above"),
      ms::MkChoice("leader.anchor", {"pushpin", "view_based"}, "pushpin"),
      ms::MkReal("text3d.height", 1.0, 0.0, 1000000.0, true),
      ms::MkSwitch("text3d.extruded", false),
      ms::MkSwitch("text3d.filled", true),
      ms::MkChoice("text3d.align", {"left", "center", "right"}, "left"),
      ms::MkText("section.plane_symbol", "", 8, true),
      ms::MkReal("photo.opacity", 0.5, 0.0, 1.0, false),
      ms::MkSwitch("layout.show_grid", false),
      ms::MkSwitch("layout.snap_to_grid", true),
      ms::MkSwitch("layout.show_margins", true),
      ms::MkSwitch("viewport.keep_scale", true),
      ms::MkChoice("viewport.resolution", {"draft", "low", "medium", "high", "custom"}, "medium"),
      ms::MkSwitch("viewport.fog", false),
      ms::MkColour("shape.fill_color", "#FFFFFF"),
      ms::MkColour("shape.stroke_color", "#000000"),
      ms::MkText("text.font", "Sans", 64, false),
      ms::MkReal("text.size", 12.0, 0.0, 1000.0, true),
      ms::MkSwitch("text.bold", false),
      ms::MkSwitch("text.italic", false),
      ms::MkSwitch("text.underline", false),
      ms::MkChoice("text.alignment", {"left", "center", "right"}, "left"),
      ms::MkWhole("layout.dimension_digits", 2, 0, 8),
      ms::MkReal("layout.dimension_offset", 0.25, 0.0, 1000.0, false),
      ms::MkChoice("export.cad_version", {"2000", "2004", "2010", "2018"}, "2018"),
      ms::MkChoice("export.cad_units", {"inches", "feet", "millimeters", "centimeters", "meters"}, "millimeters"),
      ms::MkSwitch("layer.shared", false),
      ms::MkSwitch("layer.visible", true),
      ms::MkSwitch("layer.locked", false),
      ms::MkReal("text.line_spacing", 1.0, 0.1, 10.0, false),
      ms::MkReal("shape.dash_scale", 1.0, 0.0, 100.0, true),
      ms::MkReal("shape.arrow_size", 1.0, 0.0, 100.0, true),
      ms::MkReal("shape.opacity", 100.0, 0.0, 100.0, false),
      ms::MkSwitch("print.fit_to_page", true),
      ms::MkSwitch("print.use_model_extents", false),
      ms::MkReal("print.scale", 1.0, 0.0, 1000000.0, true),
      ms::MkSwitch("print.high_accuracy_lines", false),
      ms::MkChoice("print.quality", {"draft", "normal", "high"}, "normal"),
      ms::MkChoice("print.paper_size", {"a4", "a3", "letter", "legal", "tabloid"}, "a4"),
      ms::MkChoice("print.orientation", {"portrait", "landscape"}, "portrait"),
      ms::MkWhole("animation.width", 1280, 16, 8192),
      ms::MkSwitch("animation.loop_to_start", false),
      ms::MkSwitch("animation.smooth_frames", true),
      ms::MkSwitch("animation.ask_each_time", true),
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

}  // namespace dino8::kernel::censussixtysixsettings
