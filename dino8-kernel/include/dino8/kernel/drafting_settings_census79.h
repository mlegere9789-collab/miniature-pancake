#pragma once

// Typed drafting, dimension-style, layer-filter and system-variable settings of Dino 8 (header only, namespace
// dino8::kernel::censusseventyninesettings). It reuses the setting kinds, the Spec record, the builders and the checking function Canonical of
// model_settings_table.h (namespace dino8::kernel::modelsettings) and adds its own table of settings, its own store and three small closed-form
// effects of the settings. The store takes the text a person types, checks it against the setting's declared rules, keeps the canonical spelling,
// refuses anything else with a message that names the setting and leaves the stored value as it was, journals every change for Undo and Redo,
// writes one "key=value" line per setting in key order (Save) and reads such text back (Load, which counts the lines it could not apply).
// Every name, range and default is a choice of this table, made from the wording of the Register rows.

#include <cmath>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/model_settings_table.h"

namespace dino8::kernel::censusseventyninesettings {

namespace ms = dino8::kernel::modelsettings;

inline std::vector<ms::Spec> BuildRegistry() {
  return {
      ms::MkWhole("sysvar.autocompletemode", 3, 0, 7),
      ms::MkChoice("sysvar.constraintnameformat", {"name", "value", "name_and_value"}, "name_and_value"),
      ms::MkChoice("sysvar.defaultgizmo", {"none", "move", "rotate", "scale"}, "none"),
      ms::MkText("sysvar.defaultlayerzeroplotstyle", "Normal", 255, false),
      ms::MkWhole("sysvar.draworderctl", 3, 0, 3),
      ms::MkChoice("sysvar.exportpagesetup", {"current", "prompt", "default"}, "current"),
      ms::MkChoice("sysvar.geolatlongformat", {"decimal", "degrees_minutes_seconds"}, "decimal"),
      ms::MkWhole("sysvar.gripmultifunctional", 3, 0, 3),
      ms::MkSwitch("sysvar.gtauto", true),
      ms::MkSwitch("sysvar.gtdefault", false),
      ms::MkWhole("sysvar.inputhistorymode", 15, 0, 15),
      ms::MkWhole("sysvar.insunitsdeftarget", 1, 0, 20),
      ms::MkSwitch("sysvar.intersectiondisplay", false),
      ms::MkWhole("sysvar.layerevalctl", 1, 0, 2),
      ms::MkWhole("sysvar.layerfilteralert", 2, 0, 3),
      ms::MkWhole("sysvar.loftparam", 7, 0, 15),
      ms::MkSwitch("sysvar.menuctl", true),
      ms::MkWhole("sysvar.menuecho", 0, 0, 15),
      ms::MkChoice("sysvar.navswheelmode", {"full", "mini_full", "mini_view_object", "mini_tour_building"}, "full"),
      ms::MkWhole("sysvar.recoverymode", 2, 0, 2),
      ms::MkSwitch("sysvar.selectionarea", true),
      ms::MkWhole("sysvar.selectsimilarmode", 130, 0, 255),
      ms::MkWhole("sysvar.setbylayermode", 127, 0, 255),
      ms::MkWhole("sysvar.sortents", 127, 0, 127),
      ms::MkSwitch("sysvar.splframe", false),
      ms::MkSwitch("sysvar.ssmautoopen", false),
      ms::MkWhole("sysvar.ssmsheetstatus", 2, 0, 2),
      ms::MkSwitch("sysvar.tableindicator", true),
      ms::MkText("sysvar.tempprefix", "", 260, true),
      ms::MkChoice("sysvar.texted", {"internal", "external"}, "internal"),
      ms::MkWhole("sysvar.trackpath", 0, 0, 3),
      ms::MkWhole("sysvar.treedepth", 3020, -32767, 32767),
      ms::MkWhole("sysvar.treemax", 10000000, 0, 99999999),
      ms::MkChoice("sysvar.vshideprecision", {"single", "double"}, "single"),
      ms::MkWhole("sysvar.xfadectl", 70, 0, 90),
      ms::MkText("sysvar.xloadpath", "", 260, true),
      ms::MkWhole("options.inplace_edit_fade", 50, 0, 90),
      ms::MkSwitch("options.keep_layout_paper_size", true),
      ms::MkSwitch("options.use_plot_device_paper_size", false),
      ms::MkSwitch("options.regen_on_layout_switch", false),
      ms::MkSwitch("options.autotrack_full_screen_vector", true),
      ms::MkSwitch("options.press_and_drag_window", false),
      ms::MkColour("options.window_selection_color", "#3366FF"),
      ms::MkColour("dimstyle.dimension_line_color", "#000000"),
      ms::MkReal("dimstyle.tick_extension", 0.0, 0.0, 1000.0, false),
      ms::MkSwitch("dimstyle.suppress_dimension_line_2", false),
      ms::MkColour("dimstyle.extension_line_color", "#000000"),
      ms::MkText("dimstyle.extension_line_1_linetype", "ByBlock", 255, false),
      ms::MkText("dimstyle.extension_line_2_linetype", "ByBlock", 255, false),
      ms::MkSwitch("dimstyle.suppress_extension_line_1", false),
      ms::MkSwitch("dimstyle.suppress_extension_line_2", false),
      ms::MkReal("dimstyle.extension_beyond_dimension_line", 1.25, 0.0, 1000.0, false),
      ms::MkReal("dimstyle.radius_jog_angle", 45.0, 5.0, 90.0, false),
      ms::MkReal("dimstyle.linear_jog_height_factor", 1.5, 0.0, 100.0, true),
      ms::MkSwitch("dimstyle.place_text_manually", false),
      ms::MkSwitch("dimstyle.force_dimension_line_inside", false),
      ms::MkSwitch("dimstyle.scale_layout_dimensions_only", false),
      ms::MkChoice("dimstyle.tolerance_vertical_position", {"top", "middle", "bottom"}, "middle"),
      ms::MkSwitch("layers.invert_filter", false),
      ms::MkSwitch("layers.new_viewport_frozen", false),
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


// ---- closed-form effects ------------------------------------------------------------------------------------------------------------------
// (the rules are this model's own definitions; each is a small formula pinned by tables from an independent oracle)

// A layer is shown by a layer filter when it matches the filter text and the invert switch is off, or it does not match and the switch is on.
inline bool LayerShown(const Store& m, bool matches) { return matches != (m.Get("layers.invert_filter") == "true"); }

// An extension line (which is 1 or 2) is drawn unless its suppress switch is on.
inline bool ExtensionLineDrawn(const Store& m, int which) {
  return m.Get(which == 1 ? "dimstyle.suppress_extension_line_1" : "dimstyle.suppress_extension_line_2") != "true";
}

struct Point {
  double x, y;
};

// The end of an extension line that starts at `origin` and runs through `on_dimension_line`: the line goes on beyond that point by the stored
// extension length, along the direction from the origin to the point (the point itself when the two coincide).
inline Point ExtensionLineEnd(const Store& m, const Point& origin, const Point& on_dimension_line) {
  const double dx = on_dimension_line.x - origin.x, dy = on_dimension_line.y - origin.y;
  const double len = std::sqrt(dx * dx + dy * dy);
  if (len == 0) return on_dimension_line;
  const double e = m.Number("dimstyle.extension_beyond_dimension_line");
  return {on_dimension_line.x + e * dx / len, on_dimension_line.y + e * dy / len};
}

}  // namespace dino8::kernel::censusseventyninesettings
