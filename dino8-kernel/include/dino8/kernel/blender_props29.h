// A typed property registry for render, output, scene, light and object settings (namespace dino8::kernel::blenderprops29), written from the plain behaviour of a declared setting:
//  * every property is declared in the spec table (blender_props29_spec.h) with a kind, a range or a list of choices, and a default;
//  * Set accepts only a value of the declared kind inside the declared range and refuses everything else with a message that names the property and says why, leaving the value unchanged;
//  * every accepted change of a value is one undo step (a value set to what it already is records nothing), a new change ends the redo chain;
//  * ToText / FromText save and reload every property as one `name=value` line each;
//  * ConvertUnit and LengthInMetres hold the closed-form conversion factors of the unit choices (length, mass, time, temperature, rotation).
// Number text is plain decimal (optional minus, digits, optional point and digits); values are kept as normalised decimal text (no leading zeros, no trailing zeros after the point, no negative zero).
#pragma once

#include <cstddef>
#include <cstdlib>
#include <stdexcept>
#include <string>
#include <vector>

#include "dino8/kernel/blender_props29_spec.h"

namespace dino8::kernel::blenderprops29 {

struct SetResult {
  bool ok = false;
  std::string message;  // empty when ok
};

// Splits plain decimal text into its normalised form and value; false when the text is not of the form -?digits(.digits)?.
inline bool NormaliseDecimal(const std::string& s, std::string* canon, double* value) {
  std::size_t i = 0;
  bool neg = false;
  if (i < s.size() && s[i] == '-') {
    neg = true;
    ++i;
  }
  const std::size_t ib = i;
  while (i < s.size() && s[i] >= '0' && s[i] <= '9') ++i;
  if (i == ib) return false;
  std::string ip = s.substr(ib, i - ib);
  std::string fp;
  if (i < s.size() && s[i] == '.') {
    ++i;
    const std::size_t fb = i;
    while (i < s.size() && s[i] >= '0' && s[i] <= '9') ++i;
    if (i == fb) return false;
    fp = s.substr(fb, i - fb);
  }
  if (i != s.size()) return false;
  std::size_t z = 0;
  while (z + 1 < ip.size() && ip[z] == '0') ++z;
  ip = ip.substr(z);
  while (!fp.empty() && fp.back() == '0') fp.pop_back();
  const bool zero = ip == "0" && fp.empty();
  *canon = (neg && !zero ? "-" : "") + ip + (fp.empty() ? "" : "." + fp);
  *value = std::strtod(canon->c_str(), nullptr);
  return true;
}

// Checks `text` against the property: returns "" and the stored form in *canon when accepted, else the reason.
inline std::string Validate(const PropSpec& sp, const std::string& text, std::string* canon) {
  std::string c;
  double v = 0.0;
  switch (sp.kind) {
    case Kind::Bool:
      if (text == "true" || text == "false") {
        *canon = text;
        return "";
      }
      return "not a boolean (use true or false)";
    case Kind::Int: {
      if (text.find('.') != std::string::npos) return "not a whole number";
      if (!NormaliseDecimal(text, &c, &v)) return "not a whole number";
      if (c.size() > 12 || v < sp.lo || v > sp.hi) return "out of range";
      *canon = c;
      return "";
    }
    case Kind::Float:
      if (!NormaliseDecimal(text, &c, &v)) return "not a number";
      if (v < sp.lo || v > sp.hi) return "out of range";
      *canon = c;
      return "";
    case Kind::Enum:
      for (const std::string& ch : sp.choices)
        if (ch == text) {
          *canon = text;
          return "";
        }
      return "not an allowed choice";
    case Kind::Text:
      if (static_cast<double>(text.size()) > sp.hi) return "text too long";
      for (char ch : text)
        if (static_cast<unsigned char>(ch) < 0x20 || static_cast<unsigned char>(ch) == 0x7f) return "text has a control character";
      *canon = text;
      return "";
    case Kind::Vec3: {
      std::vector<std::string> parts;
      std::size_t from = 0;
      for (;;) {
        const std::size_t sp1 = text.find(' ', from);
        if (sp1 == std::string::npos) {
          parts.push_back(text.substr(from));
          break;
        }
        parts.push_back(text.substr(from, sp1 - from));
        from = sp1 + 1;
      }
      if (parts.size() != 3) return "needs three numbers separated by single spaces";
      std::string joined;
      for (std::size_t k = 0; k < 3; ++k) {
        if (!NormaliseDecimal(parts[k], &c, &v)) return "not a number";
        if (v < sp.lo || v > sp.hi) return "out of range";
        joined += (k ? " " : "") + c;
      }
      *canon = joined;
      return "";
    }
  }
  return "unsupported kind";
}

class Registry {
 public:
  Registry() {
    for (const PropSpec& sp : Spec()) values_.push_back(sp.def);
  }
  bool Has(const std::string& name) const { return Find(name) != kNone; }
  // The stored text; std::invalid_argument for an undeclared name.
  std::string Get(const std::string& name) const {
    const std::size_t k = Find(name);
    if (k == kNone) throw std::invalid_argument(name + ": unknown property");
    return values_[k];
  }
  SetResult Set(const std::string& name, const std::string& text) {
    const std::size_t k = Find(name);
    if (k == kNone) return {false, name + ": unknown property"};
    std::string canon;
    const std::string why = Validate(Spec()[k], text, &canon);
    if (!why.empty()) return {false, name + ": " + why};
    if (canon != values_[k]) {
      undo_.push_back({k, values_[k], canon});
      redo_.clear();
      values_[k] = canon;
    }
    return {true, ""};
  }
  std::size_t UndoDepth() const { return undo_.size(); }
  std::size_t RedoDepth() const { return redo_.size(); }
  bool Undo() {
    if (undo_.empty()) return false;
    const Step s = undo_.back();
    undo_.pop_back();
    values_[s.index] = s.before;
    redo_.push_back(s);
    return true;
  }
  bool Redo() {
    if (redo_.empty()) return false;
    const Step s = redo_.back();
    redo_.pop_back();
    values_[s.index] = s.after;
    undo_.push_back(s);
    return true;
  }
  // One `name=value` line per declared property, in declaration order, each ended by a line feed.
  std::string ToText() const {
    std::string out;
    const std::vector<PropSpec>& spec = Spec();
    for (std::size_t k = 0; k < spec.size(); ++k) out += spec[k].name + std::string("=") + values_[k] + "\n";
    return out;
  }
  // Loads text written by ToText: empty lines are skipped, a property that is not named gets its default, the history is empty afterwards. A line without `=`, an undeclared name, a name
  // given twice or a value that Set would refuse makes the whole load fail, with a message starting `line <n>: `, and `out` stays as it was.
  static SetResult FromText(const std::string& text, Registry& out) {
    Registry fresh;
    std::vector<bool> seen(Spec().size(), false);
    std::size_t pos = 0;
    int line = 0;
    while (pos < text.size()) {
      std::size_t end = text.find('\n', pos);
      if (end == std::string::npos) end = text.size();
      const std::string ln = text.substr(pos, end - pos);
      pos = end + 1;
      ++line;
      if (ln.empty()) continue;
      const std::string at = "line " + std::to_string(line) + ": ";
      const std::size_t eq = ln.find('=');
      if (eq == std::string::npos) return {false, at + "no equals sign"};
      const std::string name = ln.substr(0, eq);
      const std::size_t k = fresh.Find(name);
      if (k == kNone) return {false, at + name + ": unknown property"};
      if (seen[k]) return {false, at + name + ": repeated"};
      seen[k] = true;
      std::string canon;
      const std::string why = Validate(Spec()[k], ln.substr(eq + 1), &canon);
      if (!why.empty()) return {false, at + name + ": " + why};
      fresh.values_[k] = canon;
    }
    out = fresh;
    return {true, ""};
  }

 private:
  static constexpr std::size_t kNone = static_cast<std::size_t>(-1);
  struct Step {
    std::size_t index;
    std::string before, after;
  };
  std::size_t Find(const std::string& name) const {
    const std::vector<PropSpec>& spec = Spec();
    for (std::size_t k = 0; k < spec.size(); ++k)
      if (name == spec[k].name) return k;
    return kNone;
  }
  std::vector<std::string> values_;
  std::vector<Step> undo_, redo_;
};

// ---- Units ------------------------------------------------------------------------------------------------------------------------
// A unit is stored as the value in the base unit of its quantity = (value + shift) x factor (length in metres, mass in kilograms, time in seconds, temperature in kelvin, rotation in radians).
struct UnitDef {
  const char* quantity;
  const char* unit;
  double factor;
  double shift;
};
inline const std::vector<UnitDef>& Units() {
  static const std::vector<UnitDef> t = {
      {"length", "mm", 0.001, 0.0},     {"length", "cm", 0.01, 0.0},      {"length", "m", 1.0, 0.0},       {"length", "km", 1000.0, 0.0},
      {"length", "in", 0.0254, 0.0},    {"length", "ft", 0.3048, 0.0},    {"length", "yd", 0.9144, 0.0},   {"length", "mi", 1609.344, 0.0},
      {"mass", "g", 0.001, 0.0},        {"mass", "kg", 1.0, 0.0},         {"mass", "t", 1000.0, 0.0},      {"mass", "lb", 0.45359237, 0.0},
      {"mass", "oz", 0.028349523125, 0.0},
      {"time", "ms", 0.001, 0.0},       {"time", "s", 1.0, 0.0},          {"time", "min", 60.0, 0.0},      {"time", "h", 3600.0, 0.0},      {"time", "d", 86400.0, 0.0},
      {"temperature", "K", 1.0, 0.0},   {"temperature", "C", 1.0, 273.15}, {"temperature", "F", 5.0 / 9.0, 459.67},
      {"rotation", "deg", 3.14159265358979323846 / 180.0, 0.0},          {"rotation", "rad", 1.0, 0.0},
  };
  return t;
}
inline const UnitDef& FindUnit(const std::string& quantity, const std::string& unit) {
  for (const UnitDef& u : Units())
    if (quantity == u.quantity && unit == u.unit) return u;
  throw std::invalid_argument("dino8::kernel::blenderprops29::FindUnit: unknown unit " + quantity + "/" + unit);
}
// The same quantity written in another unit; std::invalid_argument for a unit that is not declared for the quantity.
inline double ConvertUnit(const std::string& quantity, const std::string& from, const std::string& to, double value) {
  const UnitDef& a = FindUnit(quantity, from);
  const UnitDef& b = FindUnit(quantity, to);
  const double base = (value + a.shift) * a.factor;
  return base / b.factor - b.shift;
}
// The size in metres of a length stored as `value` in `unit` when one scene unit is `scale` times as long.
inline double LengthInMetres(double value, double scale, const std::string& unit) { return value * scale * FindUnit("length", unit).factor; }

}  // namespace dino8::kernel::blenderprops29
