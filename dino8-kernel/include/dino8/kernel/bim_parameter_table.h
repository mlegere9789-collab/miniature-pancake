#pragma once

// Typed parameter, schedule-field and view-setting table (header only, namespace dino8::kernel::parametertable).
// The declared values are this project's own definitions. A setting has a key, a kind and the values it accepts; the rules of
// each kind are the ones of dino8/kernel/model_settings_table.h (modelsettings::Spec and modelsettings::Canonical). Model::Set takes
// the text a person types, stores the canonical spelling or refuses with a message naming the setting; every change is journaled for
// Undo and Redo; Save writes one "key=value" line per setting in key order; Load reads such text back and counts the lines it could
// not apply. ParseLength and ParseArea read a typed quantity with a unit into SI metres and square metres; PercentOfTotal gives each
// value of a schedule column as a percentage of the column total.

#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/model_settings_table.h"

namespace dino8::kernel::parametertable {

namespace ms = dino8::kernel::modelsettings;
using ms::Spec;

// The declared settings: view graphics, schedule fields and family parameters.
inline std::vector<Spec> BuildRegistry() {
  return {
      ms::MkSwitch("view.crop_enabled", false),
      ms::MkSwitch("view.annotation_crop", false),
      ms::MkSwitch("view.crop_region_hidden", false),
      ms::MkSwitch("view.analytical_visible", false),
      ms::MkChoice("view.parts_visibility", {"parts", "original", "both"}, "original"),
      ms::MkSwitch("view.temporary_properties", false),
      ms::MkSwitch("override.halftone", false),
      ms::MkWhole("override.transparency", 0, 0, 100),
      ms::MkChoice("override.foreground_pattern", {"solid", "horizontal", "vertical", "cross", "diagonal"}, "solid"),
      ms::MkText("schedule.title", "", 128, true),
      ms::MkSwitch("schedule.grid_in_headers", false),
      ms::MkChoice("schedule.phase_filter", {"show_all", "show_new", "show_existing", "show_demolished"}, "show_all"),
      ms::MkReal("schedule.column_width_mm", 25, 0, 1000, true),
      ms::MkChoice("schedule.column_alignment", {"left", "center", "right"}, "left"),
      ms::MkChoice("schedule.sort_order", {"ascending", "descending"}, "ascending"),
      ms::MkChoice("schedule.totals", {"off", "totals", "titles_and_totals"}, "off"),
      ms::MkSwitch("param.always_vertical", false),
      ms::MkSwitch("param.shared_family", false),
      ms::MkChoice("param.part_type", {"other", "generic_model", "door", "window", "column"}, "other"),
      ms::MkText("param.omniclass_number", "", 16, true),
      ms::MkText("param.omniclass_title", "", 64, true),
      ms::MkText("param.assembly_code", "", 16, true),
      ms::MkText("param.type_mark", "", 32, true),
      ms::MkChoice("param.phase_created", {"existing", "new_construction"}, "new_construction"),
      ms::MkChoice("param.phase_demolished", {"none", "existing", "new_construction"}, "none"),
      ms::MkSwitch("param.visible", true),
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

// Reads "<number>[ ]<unit>" into SI. The number is a decimal with an optional sign, fraction and exponent; the unit is one of the
// listed lower case spellings (an empty unit means metres or square metres). Refuses with a message naming the problem.
struct UnitFactor {
  const char* unit;
  double factor;
};

inline bool ParseQuantity(const std::string& raw, const UnitFactor* table, size_t count, const char* what, double& si, std::string& msg) {
  const std::string t = ms::TrimBlanks(raw);
  size_t i = 0;
  if (i < t.size() && (t[i] == '+' || t[i] == '-')) ++i;
  size_t digits = 0, dots = 0;
  while (i < t.size() && ((t[i] >= '0' && t[i] <= '9') || t[i] == '.')) {
    if (t[i] == '.') ++dots; else ++digits;
    ++i;
  }
  if (digits == 0 || dots > 1) { msg = std::string(what) + ": expected a number first"; return false; }
  if (i < t.size() && (t[i] == 'e' || t[i] == 'E')) {
    size_t j = i + 1;
    if (j < t.size() && (t[j] == '+' || t[j] == '-')) ++j;
    if (j < t.size() && t[j] >= '0' && t[j] <= '9') {
      while (j < t.size() && t[j] >= '0' && t[j] <= '9') ++j;
      i = j;
    }
  }
  const double v = std::strtod(t.substr(0, i).c_str(), nullptr);
  const std::string unit = ms::TrimBlanks(t.substr(i));
  double factor = 0;
  bool found = unit.empty();
  if (unit.empty()) factor = 1;
  for (size_t k = 0; k < count && !found; ++k)
    if (unit == table[k].unit) { factor = table[k].factor; found = true; }
  if (!found) { msg = std::string(what) + ": unknown unit"; return false; }
  const double out = v * factor;
  if (!std::isfinite(out)) { msg = std::string(what) + ": value is not finite"; return false; }
  si = out == 0 ? 0.0 : out;  // no negative zero
  return true;
}

inline bool ParseLength(const std::string& raw, double& metres, std::string& msg) {
  static const UnitFactor k[] = {{"mm", 0.001}, {"cm", 0.01}, {"m", 1.0}, {"in", 0.0254}, {"ft", 0.3048}};
  return ParseQuantity(raw, k, 5, "length", metres, msg);
}

inline bool ParseArea(const std::string& raw, double& square_metres, std::string& msg) {
  static const UnitFactor k[] = {{"mm2", 1e-6}, {"cm2", 1e-4}, {"m2", 1.0}, {"in2", 0.00064516}, {"ft2", 0.09290304}};
  double v = 0;
  if (!ParseQuantity(raw, k, 5, "area", v, msg)) return false;
  if (v < 0) { msg = "area: must not be negative"; return false; }
  square_metres = v;
  return true;
}

// Each value of a schedule column as a percentage of the column total; refuses a total of zero.
inline bool PercentOfTotal(const std::vector<double>& values, std::vector<double>& percent, std::string& msg) {
  double total = 0;
  for (double v : values) total += v;
  if (values.empty()) { msg = "percentage: no values"; return false; }
  if (total == 0) { msg = "percentage: the total is zero"; return false; }
  percent.clear();
  for (double v : values) percent.push_back(v * 100.0 / total);
  return true;
}

}  // namespace dino8::kernel::parametertable
