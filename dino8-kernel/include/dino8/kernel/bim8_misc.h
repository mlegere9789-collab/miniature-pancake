// Small building-model and drafting rules (header only, namespace dino8::kernel::bim8): hour of the year, plot scale, typed properties,
// material intersection priority, composite skins and embodied-carbon assets. Written from calendar arithmetic, plain geometry and the
// stated rules of each feature; nothing here is taken from a vendor binary or help text.
#pragma once

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "dino8/kernel/bim8_units.h"

namespace dino8 {
namespace kernel {
namespace bim8 {

// ===================================================================================================================================
// Hour of the year. Hour 0 is 1 January 00:00; a minute adds 1/60 of an hour. A leap year has 8784 hours, others 8760.
// ===================================================================================================================================
inline int DaysInMonth(int month, bool leap) {
  static const int d[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (month < 1 || month > 12) return 0;
  return d[month - 1] + (month == 2 && leap ? 1 : 0);
}

// Refuses a month outside 1..12, a day outside the month, an hour outside 0..23 and a minute outside 0..59.
inline bool HourOfYear(int month, int day, int hour, int minute, bool leap, double& hoy) {
  if (month < 1 || month > 12 || day < 1 || day > DaysInMonth(month, leap) || hour < 0 || hour > 23 || minute < 0 || minute > 59) return false;
  int doy = day;
  for (int m = 1; m < month; ++m) doy += DaysInMonth(m, leap);
  hoy = (doy - 1) * 24.0 + hour + minute / 60.0;
  return true;
}

struct DateTimeParts { int month = 1, day = 1, hour = 0, minute = 0; };

// The inverse for a whole number of minutes: an hour of the year (fractions of an hour are minutes, rounded to the nearest minute) back to
// month, day, hour and minute. Refuses a negative value and a value of the year's hour count or more.
inline bool DateOfHourOfYear(double hoy, bool leap, DateTimeParts& out) {
  const long long total_min = std::llround(hoy * 60.0);
  const long long year_min = (leap ? 366LL : 365LL) * 24 * 60;
  if (!(hoy >= 0.0) || total_min >= year_min) return false;
  long long day_index = total_min / (24 * 60);
  const long long in_day = total_min - day_index * (24 * 60);  // minutes since midnight (total_min is not negative)
  int month = 1;
  while (day_index >= DaysInMonth(month, leap)) {
    day_index -= DaysInMonth(month, leap);
    ++month;
  }
  out.month = month;
  out.day = static_cast<int>(day_index) + 1;
  out.hour = static_cast<int>(in_day / 60);
  out.minute = static_cast<int>(in_day - out.hour * 60LL);
  return true;
}

// ===================================================================================================================================
// Plot scale. Paper lengths are millimetres. A drawing has a unit system (the real length of one drawing unit).
// ===================================================================================================================================
// Millimetres in one drawing unit of the unit system "mm", "cm", "m", "in" or "ft"; 0 for an unknown system.
inline double DrawingUnitMm(const std::string& system) {
  if (system == "mm") return 1.0;
  if (system == "cm") return 10.0;
  if (system == "m") return 1000.0;
  if (system == "in") return 25.4;
  if (system == "ft") return 304.8;
  return 0.0;
}

// A scale paper : real. 1:50 is {1, 50}; the architectural 1/4" = 1'-0" is {0.25 in, 12 in} = {0.25*25.4, 12*25.4} mm.
struct ScaleRatio { double paper_mm = 1.0, real_mm = 1.0; };

// The standard scales offered by name; the name is looked up exactly.
inline std::optional<ScaleRatio> StandardScale(const std::string& name) {
  static const std::map<std::string, ScaleRatio> t = {
      {"1:1", {1, 1}},       {"1:2", {1, 2}},       {"1:5", {1, 5}},         {"1:10", {1, 10}},       {"1:20", {1, 20}},      {"1:50", {1, 50}},
      {"1:100", {1, 100}},   {"1:200", {1, 200}},   {"1:500", {1, 500}},     {"2:1", {2, 1}},         {"10:1", {10, 1}},
      {"1\" = 1'-0\"", {25.4, 304.8}},   {"1/2\" = 1'-0\"", {12.7, 304.8}},   {"1/4\" = 1'-0\"", {6.35, 304.8}},   {"1/8\" = 1'-0\"", {3.175, 304.8}},
  };
  auto it = t.find(name);
  if (it == t.end()) return std::nullopt;
  return it->second;
}

// Paper length (mm) of a drawing length given in drawing units, at a standard scale: units x length of one unit x paper / real.
inline double PaperLengthStandard(double drawing_units, const std::string& system, const ScaleRatio& s) {
  return drawing_units * DrawingUnitMm(system) * s.paper_mm / s.real_mm;
}

// A custom scale "paper_amount paper_unit = drawing_units units": paper_amount is in "mm" or "in", the drawing side is a count of drawing
// units. Returns the paper millimetres per drawing unit, or 0 for a non-positive amount, a non-positive count or another paper unit.
inline double CustomScaleMmPerUnit(double paper_amount, const std::string& paper_unit, double drawing_units) {
  if (!(paper_amount > 0.0) || !(drawing_units > 0.0)) return 0.0;
  const double mm = paper_unit == "mm" ? 1.0 : paper_unit == "in" ? 25.4 : 0.0;
  return paper_amount * mm / drawing_units;
}

// Fit to Paper: the largest scale (paper mm per drawing unit) at which an extent w x h (drawing units) fits the printable area pw x ph (mm).
// Returns 0 when the extent or the printable area has no size.
inline double FitToPaperMmPerUnit(double w, double h, double pw, double ph) {
  if (!(w > 0.0) || !(h > 0.0) || !(pw > 0.0) || !(ph > 0.0)) return 0.0;
  return std::min(pw / w, ph / h);
}

// ===================================================================================================================================
// Typed properties. A property definition has a name, a data type, a description and, for option sets and tags lists, its options.
// ===================================================================================================================================
enum class PropType { String, Number, Integer, Length, Area, Volume, Angle, Bool, OptionSet, TagsList };

struct PropDef {
  std::string name;
  PropType type = PropType::String;
  std::string description;
  std::vector<std::string> options;  // option set and tags list: the allowed values
};

struct PropValue {
  PropType type = PropType::String;
  std::string text;               // String, OptionSet
  double number = 0.0;            // Number, Length, Area, Volume, Angle (SI), Integer, Bool (0 / 1)
  std::vector<std::string> tags;  // TagsList
};

inline bool PropDefValid(const PropDef& d) {
  if (d.name.empty()) return false;
  if (d.type == PropType::OptionSet || d.type == PropType::TagsList) {
    if (d.options.empty()) return false;
    std::set<std::string> seen;
    for (const std::string& o : d.options)
      if (o.empty() || !seen.insert(o).second) return false;
  }
  return true;
}

namespace propdetail {
inline std::string Trim(const std::string& s) {
  size_t a = 0, b = s.size();
  while (a < b && s[a] == ' ') ++a;
  while (b > a && s[b - 1] == ' ') --b;
  return s.substr(a, b - a);
}
}  // namespace propdetail

// Reads an entered text as a value of the property's type; false (and `out` untouched) when the text does not match:
//  string: any text; number: a decimal number; integer: optional sign and digits only; length, area, volume, angle: a number with an
//  optional unit of that quantity (read with `units`, stored in SI); true/false: "true" or "false" in any letter case;
//  option set: exactly one of the options; tags list: comma-separated options, none empty or unknown.
inline bool EnterValue(const PropDef& d, const std::string& text, const UnitSettings& units, PropValue& out) {
  PropValue v;
  v.type = d.type;
  switch (d.type) {
    case PropType::String: v.text = text; break;
    case PropType::Number: if (!StrToNum(text, v.number)) return false; break;
    case PropType::Integer: {
      const std::string t = propdetail::Trim(text);
      size_t i = (!t.empty() && (t[0] == '-' || t[0] == '+')) ? 1 : 0;
      if (i >= t.size()) return false;
      for (size_t k = i; k < t.size(); ++k)
        if (t[k] < '0' || t[k] > '9') return false;
      v.number = std::strtod(t.c_str(), nullptr);
      break;
    }
    case PropType::Length: if (!units.Parse(Quantity::Length, text, v.number)) return false; break;
    case PropType::Area: if (!units.Parse(Quantity::Area, text, v.number)) return false; break;
    case PropType::Volume: if (!units.Parse(Quantity::Volume, text, v.number)) return false; break;
    case PropType::Angle: if (!units.Parse(Quantity::Angle, text, v.number)) return false; break;
    case PropType::Bool: {
      std::string t = propdetail::Trim(text);
      for (char& c : t) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
      if (t == "true") v.number = 1.0;
      else if (t == "false") v.number = 0.0;
      else return false;
      break;
    }
    case PropType::OptionSet:
      if (std::find(d.options.begin(), d.options.end(), text) == d.options.end()) return false;
      v.text = text;
      break;
    case PropType::TagsList: {
      size_t pos = 0;
      for (;;) {
        const size_t c = text.find(',', pos);
        const std::string t = propdetail::Trim(text.substr(pos, c == std::string::npos ? std::string::npos : c - pos));
        if (t.empty() || std::find(d.options.begin(), d.options.end(), t) == d.options.end()) return false;
        v.tags.push_back(t);
        if (c == std::string::npos) break;
        pos = c + 1;
      }
      break;
    }
  }
  out = v;
  return true;
}

// A stored value as text: lengths, areas, volumes and angles in the current units of `units` (so they follow a change of project unit).
inline std::string ShowValue(const PropValue& v, const UnitSettings& units) {
  switch (v.type) {
    case PropType::String: case PropType::OptionSet: return v.text;
    case PropType::Number: { char b[64]; std::snprintf(b, sizeof b, "%g", v.number); return b; }
    case PropType::Integer: { char b[64]; std::snprintf(b, sizeof b, "%lld", static_cast<long long>(std::llround(v.number))); return b; }
    case PropType::Length: return units.Show(Quantity::Length, v.number);
    case PropType::Area: return units.Show(Quantity::Area, v.number);
    case PropType::Volume: return units.Show(Quantity::Volume, v.number);
    case PropType::Angle: return units.Show(Quantity::Angle, v.number);
    case PropType::Bool: return v.number != 0.0 ? "true" : "false";
    case PropType::TagsList: {
      std::string s;
      for (size_t i = 0; i < v.tags.size(); ++i) s += (i ? ", " : "") + v.tags[i];
      return s;
    }
  }
  return std::string();
}

// The definitions of a project: unique non-empty names.
class PropertyCatalog {
 public:
  bool Define(const PropDef& d) {
    if (!PropDefValid(d) || defs_.count(d.name)) return false;
    defs_[d.name] = d;
    return true;
  }
  const PropDef* Find(const std::string& name) const {
    auto it = defs_.find(name);
    return it == defs_.end() ? nullptr : &it->second;
  }
  size_t Size() const { return defs_.size(); }

 private:
  std::map<std::string, PropDef> defs_;
};

// ===================================================================================================================================
// Building material intersection priority (0..999). The list is ordered from the highest priority down; equal priorities keep list order.
// ===================================================================================================================================
struct PrioMaterial { std::string name; int priority = 0; };

class MaterialPriorities {
 public:
  static bool PriorityValid(int p) { return p >= 0 && p <= 999; }
  bool Add(const std::string& name, int priority) {
    if (name.empty() || !PriorityValid(priority) || Index(name) >= 0) return false;
    list_.push_back({name, priority});
    Sort();
    return true;
  }
  // The slider: sets one priority (0..999), re-sorting the list; a stable sort keeps the list order among equal priorities.
  bool SetPriority(const std::string& name, int priority) {
    const int i = Index(name);
    if (i < 0 || !PriorityValid(priority)) return false;
    list_[static_cast<size_t>(i)].priority = priority;
    Sort();
    return true;
  }
  // The list order: moves a material to position `to` (0 = first); the existing priority values stay in descending order along the new
  // list, so the moved material takes the value of the slot it lands in.
  bool MoveTo(const std::string& name, int to) {
    const int i = Index(name);
    if (i < 0 || to < 0 || to >= static_cast<int>(list_.size())) return false;
    std::vector<int> values;
    for (const PrioMaterial& m : list_) values.push_back(m.priority);
    PrioMaterial m = list_[static_cast<size_t>(i)];
    list_.erase(list_.begin() + i);
    list_.insert(list_.begin() + to, m);
    for (size_t k = 0; k < list_.size(); ++k) list_[k].priority = values[k];
    return true;
  }
  int Priority(const std::string& name) const {
    const int i = Index(name);
    return i < 0 ? -1 : list_[static_cast<size_t>(i)].priority;
  }
  const std::vector<PrioMaterial>& List() const { return list_; }
  // Which of two crossing materials prevails: the higher priority; equal priorities (or an unknown material) give "".
  std::string Prevailing(const std::string& a, const std::string& b) const {
    const int pa = Priority(a), pb = Priority(b);
    if (pa < 0 || pb < 0 || pa == pb) return std::string();
    return pa > pb ? a : b;
  }

 private:
  int Index(const std::string& n) const {
    for (size_t i = 0; i < list_.size(); ++i)
      if (list_[i].name == n) return static_cast<int>(i);
    return -1;
  }
  void Sort() { std::stable_sort(list_.begin(), list_.end(), [](const PrioMaterial& x, const PrioMaterial& y) { return x.priority > y.priority; }); }
  std::vector<PrioMaterial> list_;
};

// ===================================================================================================================================
// Composites: ordered skins (at most 48), each with a building material, a thickness, optional skin-end lines and a type; the skins are
// separated by lines (one above every skin and one below the last), each with its own line type and pen.
// ===================================================================================================================================
enum class SkinType { Core, Finish, Other };

struct Skin {
  std::string material;
  double thickness = 0.0;
  SkinType type = SkinType::Other;
  bool end_lines = false;
};
struct SepLine { std::string line_type = "solid"; int pen = 1; };

class Composite {
 public:
  static constexpr size_t kMaxSkins = 48;
  // Adds a skin at `index` (default: at the end) with the lines around it. Refused: more than 48 skins, an empty material, a thickness that is
  // not positive, an index beyond the end.
  bool AddSkin(const Skin& s, int index = -1) {
    if (skins_.size() >= kMaxSkins || s.material.empty() || !(s.thickness > 0.0)) return false;
    const int n = static_cast<int>(skins_.size());
    const int at = index < 0 ? n : index;
    if (at > n) return false;
    skins_.insert(skins_.begin() + at, s);
    lines_.insert(lines_.begin() + at, SepLine());
    if (lines_.size() == skins_.size()) lines_.push_back(SepLine());  // the first skin brings its top and bottom line
    return true;
  }
  bool RemoveSkin(int index) {
    if (index < 0 || index >= static_cast<int>(skins_.size())) return false;
    skins_.erase(skins_.begin() + index);
    lines_.erase(lines_.begin() + index);
    if (skins_.empty()) lines_.clear();
    return true;
  }
  // Line `i` is above skin i; line skins.size() is below the last skin.
  bool SetLine(int i, const SepLine& l) {
    if (i < 0 || i >= static_cast<int>(lines_.size()) || l.line_type.empty() || l.pen < 1) return false;
    lines_[static_cast<size_t>(i)] = l;
    return true;
  }
  bool SetSkinType(int i, SkinType t) { if (i < 0 || i >= static_cast<int>(skins_.size())) return false; skins_[static_cast<size_t>(i)].type = t; return true; }
  bool SetEndLines(int i, bool on) { if (i < 0 || i >= static_cast<int>(skins_.size())) return false; skins_[static_cast<size_t>(i)].end_lines = on; return true; }
  double TotalThickness() const { double t = 0; for (const Skin& s : skins_) t += s.thickness; return t; }
  const std::vector<Skin>& Skins() const { return skins_; }
  const std::vector<SepLine>& Lines() const { return lines_; }

 private:
  std::vector<Skin> skins_;
  std::vector<SepLine> lines_;
};

// ===================================================================================================================================
// Embodied-carbon assets referenced by materials.
// ===================================================================================================================================
enum class CarbonBasis { PerLength, PerArea, PerVolume, PerMass, PerItem };

struct CarbonProvider { std::string name, dataset, version, region; int year = 0; };
struct CarbonAsset {
  std::string id;
  double coefficient = 0.0;  // kg CO2e per basis unit (m, m2, m3, kg or item)
  CarbonBasis basis = CarbonBasis::PerVolume;
  CarbonProvider provider;
};
struct CarbonMaterial { std::string name; double density = 0.0; /* kg/m3 */ std::string asset_id; };
struct Quantities { double length = 0, area = 0, volume = 0, mass = 0, items = 0; };

class CarbonLibrary {
 public:
  bool AddAsset(const CarbonAsset& a) {
    if (a.id.empty() || !std::isfinite(a.coefficient) || assets_.count(a.id)) return false;
    assets_[a.id] = a;
    return true;
  }
  bool AddMaterial(const CarbonMaterial& m) {
    if (m.name.empty() || materials_.count(m.name)) return false;
    materials_[m.name] = m;
    return true;
  }
  // Links a material to an asset; unknown names are refused and leave the link as it was. An empty asset id removes the link.
  bool Link(const std::string& material, const std::string& asset_id) {
    auto m = materials_.find(material);
    if (m == materials_.end()) return false;
    if (!asset_id.empty() && !assets_.count(asset_id)) return false;
    m->second.asset_id = asset_id;
    return true;
  }
  const CarbonAsset* AssetOf(const std::string& material) const {
    auto m = materials_.find(material);
    if (m == materials_.end() || m->second.asset_id.empty()) return nullptr;
    auto a = assets_.find(m->second.asset_id);
    return a == assets_.end() ? nullptr : &a->second;
  }
  bool SetCoefficient(const std::string& asset_id, double c) {
    auto a = assets_.find(asset_id);
    if (a == assets_.end() || !std::isfinite(c)) return false;
    a->second.coefficient = c;
    return true;
  }
  // Embodied carbon (kg CO2e) of a quantity of a material: coefficient x the quantity of the asset's basis. The mass of a volume of the
  // material is volume x density when the mass is not given. A material without an asset has no carbon figure (false).
  bool EmbodiedCarbon(const std::string& material, const Quantities& q, double& kg) const {
    const CarbonAsset* a = AssetOf(material);
    if (!a) return false;
    double amount = 0.0;
    switch (a->basis) {
      case CarbonBasis::PerLength: amount = q.length; break;
      case CarbonBasis::PerArea: amount = q.area; break;
      case CarbonBasis::PerVolume: amount = q.volume; break;
      case CarbonBasis::PerMass: amount = q.mass > 0.0 ? q.mass : q.volume * materials_.at(material).density; break;
      case CarbonBasis::PerItem: amount = q.items; break;
    }
    kg = a->coefficient * amount;
    return true;
  }

 private:
  std::map<std::string, CarbonAsset> assets_;
  std::map<std::string, CarbonMaterial> materials_;
};

}  // namespace bim8
}  // namespace kernel
}  // namespace dino8
