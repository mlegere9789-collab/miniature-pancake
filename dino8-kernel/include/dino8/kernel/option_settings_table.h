#pragma once

// Typed option settings of the AutoCAD system-variable group and the Revit option group taken up by census49 (header only,
// namespace dino8::kernel::optionsettings). The rules of every kind (switch, one of a fixed list of words, whole number, real number,
// colour, text) come from the shared typed table in model_settings_table.h (Spec, Canonical); this file adds its own declared
// settings and a model that stores, journals, saves and loads them. Set takes the text a person types, stores the canonical spelling,
// and refuses anything else with a message that names the setting and leaves the stored value as it was. Every change that alters a
// value is journaled so Undo and Redo walk it back and forth; Save writes one "key=value" line per setting in key order and Load
// reads such text back, counting the lines it could not apply. Names, kinds, ranges and defaults are this project's own.

#include <cstddef>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/model_settings_table.h"

namespace dino8::kernel::optionsettings {

namespace base = dino8::kernel::modelsettings;
using base::Kind;
using base::Spec;

inline std::vector<Spec> BuildRegistry() {
  using namespace base;
  return {
      // AutoCAD system-variable group
      MkSwitch("autocad.bdependencyhighlight", true),
      MkSwitch("autocad.btmarkdisplay", true),
      MkSwitch("autocad.cleanscreenstate", false),
      MkSwitch("autocad.clistate", true),
      MkSwitch("autocad.cursorbadge", true),
      MkSwitch("autocad.dimconstrainticon", true),
      MkSwitch("autocad.dynconstraintmode", false),
      MkSwitch("autocad.dyninfotips", true),
      MkSwitch("autocad.erhighlight", true),
      MkSwitch("autocad.explmode", true),
      MkSwitch("autocad.fullplotpath", true),
      MkSwitch("autocad.hpquickpreview", true),
      MkSwitch("autocad.objectisolationmode", false),
      MkColour("autocad.bactioncolor", "#FF0000"),
      MkColour("autocad.bgripobjcolor", "#00FFFF"),
      MkColour("autocad.bparametercolor", "#0000FF"),
      MkColour("autocad.crossingareacolor", "#00FF00"),
      MkColour("autocad.dimclrd", "#FFFFFF"),
      MkColour("autocad.dimclre", "#C0C0C0"),
      MkColour("autocad.interferecolor", "#FF00FF"),
      MkColour("autocad.intersectioncolor", "#FFFF00"),
      MkColour("autocad.obscuredcolor", "#808080"),
      MkColour("autocad.vsedgecolor", "#000000"),
      MkColour("autocad.windowareacolor", "#3366CC"),
      MkReal("autocad.backz", 0, -1000000, 1000000, false),
      MkReal("autocad.frontz", 0, -1000000, 1000000, false),
      MkReal("autocad.cmlscale", 1, 0, 1000000, true),
      MkReal("autocad.bptextheight", 0.1, 0, 10000, true),
      MkReal("autocad.dimfxl", 1, 0, 1000000, false),
      MkReal("autocad.northdirection", 0, 0, 360, false),
      MkReal("autocad.longitude", 0, -180, 180, false),
      MkWhole("autocad.bgripobjsize", 8, 1, 255),
      MkWhole("autocad.facetersmoothlev", 0, 0, 4),
      MkWhole("autocad.navvcubesize", 100, 16, 512),
      MkWhole("autocad.undomarks", 20, 0, 100),
      MkWhole("autocad.splinesegs", 8, 1, 200),
      MkChoice("autocad.cmljust", {"top", "middle", "bottom"}, "top"),
      MkChoice("autocad.navvcubelocation", {"topleft", "topright", "bottomleft", "bottomright"}, "topright"),
      MkChoice("autocad.snaptype", {"grid", "polar"}, "grid"),
      MkChoice("autocad.xreftype", {"attach", "overlay"}, "attach"),
      MkChoice("autocad.snapstyl", {"standard", "isometric"}, "standard"),
      MkText("autocad.centerlayer", "Centre", 64, false),
      MkText("autocad.cmleaderstyle", "Standard", 64, false),
      MkText("autocad.ctablestyle", "Standard", 64, false),
      MkText("autocad.logfilename", "", 260, true),
      // Revit option group
      MkChoice("revit.ramp_shape", {"thick", "solid"}, "thick"),
      MkChoice("revit.link_reference_type", {"overlay", "attachment"}, "overlay"),
      MkChoice("revit.link_display", {"linked_view", "by_host_view", "custom"}, "by_host_view"),
      MkChoice("revit.import_colors", {"preserve", "invert", "black_and_white"}, "preserve"),
      MkChoice("revit.dimension_pick", {"individual_references", "entire_walls"}, "individual_references"),
      MkChoice("revit.dimension_wall_reference", {"wall_centerlines", "wall_faces", "core_center"}, "wall_centerlines"),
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
    if (!base::Canonical(*sp, text, canon, msg)) return false;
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
      const std::string t = base::TrimBlanks(line);
      if (t.empty() || t[0] == '#') continue;
      const size_t eq = t.find('=');
      if (eq == std::string::npos) { ++bad; continue; }
      const Spec* sp = FindSpec(base::TrimBlanks(t.substr(0, eq)));
      std::string canon, msg;
      if (!sp || !base::Canonical(*sp, t.substr(eq + 1), canon, msg)) { ++bad; continue; }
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

}  // namespace dino8::kernel::optionsettings
