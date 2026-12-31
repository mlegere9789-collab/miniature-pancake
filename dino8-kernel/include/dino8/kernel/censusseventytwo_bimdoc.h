#pragma once

// Document-model tables of a building-information model (header only, namespace dino8::kernel::censusseventytwo).
//  1. StoryTable: the stories (name and elevation) in ascending elevation, the active story with next / previous moves, a whole-table
//     replace that is checked first and journaled for undo / redo, a text form with a count of the lines it could not apply, and the
//     level constraints of elements (height offset, wall height between levels or unconnected, sill, paste at the same relative height,
//     plan cut plane, space volume between levels).
//  2. AttributeStore: nine kinds of named attribute records (layer, building material, composite, fill, line, surface, profile, pen
//     table, zone category) with typed fields checked by the typed settings table (model_settings_table.h), one-based indices, unique names
//     per kind, creation, field changes, undo / redo and a text form. Composite records hold skins that name building materials.
//  3. PropertyStore: single-choice and multiple-choice property definitions with their option lists, and the value of a property on an element.
//  4. Schedules: the derived-quantity tables of walls, openings, zones, columns, beams and slabs (closed-form lengths, areas, volumes and totals),
//     their export as comma-separated text, XML and HTML, and the import of comma-separated text.
// A change that is refused leaves the object as it was and reports a message that names the thing refused.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/model_settings_table.h"

namespace dino8::kernel::censusseventytwo {

namespace ms = dino8::kernel::modelsettings;

// A name: blanks around it removed, 1 to 63 bytes, no control characters and none of the separators | = ; , used by the text forms.
inline bool CleanName(const std::string& raw, const char* what, std::string& name, std::string& msg) {
  const std::string t = ms::TrimBlanks(raw);
  if (t.empty()) { msg = std::string(what) + ": the name must not be empty"; return false; }
  if (t.size() > 63) { msg = std::string(what) + ": the name is longer than 63 bytes"; return false; }
  for (char c : t) {
    if (static_cast<unsigned char>(c) < 0x20 || c == 0x7f || c == '|' || c == '=' || c == ';' || c == ',') {
      msg = std::string(what) + ": the name has a character that is not allowed";
      return false;
    }
  }
  name = t;
  return true;
}

inline std::string SameName(const std::string& s) { return ms::Lower(s); }

inline bool FiniteWithin(double v, double bound) { return std::isfinite(v) && std::fabs(v) <= bound; }

// ------------------------------------------------------------------------------------------------------------------ stories

struct Story {
  std::string name;
  double elevation = 0;
};

class StoryTable {
 public:
  StoryTable() { stories_.push_back({"Story 0", 0.0}); }

  size_t Count() const { return stories_.size(); }
  const Story& At(size_t i) const { return stories_[i]; }
  size_t Active() const { return active_; }
  size_t UndoDepth() const { return past_.size(); }
  size_t RedoDepth() const { return future_.size(); }

  // The height of story i is the distance up to the next story; the top story reports 0.
  double Height(size_t i) const { return i + 1 < stories_.size() ? stories_[i + 1].elevation - stories_[i].elevation : 0.0; }

  const Story* Find(const std::string& name) const {
    const std::string want = SameName(ms::TrimBlanks(name));
    for (const Story& s : stories_)
      if (SameName(s.name) == want) return &s;
    return nullptr;
  }

  // Replaces the whole table: 1 to 200 stories, each with a name and an elevation within 100000 in either direction, no two with the same
  // name (letter case ignored) or the same elevation; stored in ascending elevation. The active story stays on the same name when it is still
  // there and goes to the lowest otherwise. An unchanged table is accepted and adds no undo entry.
  bool Set(const std::vector<Story>& in, std::string& msg) {
    std::vector<Story> next;
    if (!Check(in, next, msg)) return false;
    size_t act = 0;
    for (size_t i = 0; i < next.size(); ++i)
      if (SameName(next[i].name) == SameName(stories_[active_].name)) act = i;
    if (Same(next, stories_)) { active_ = act; return true; }
    past_.push_back({stories_, active_});
    future_.clear();
    stories_ = next;
    active_ = act;
    return true;
  }

  bool GoNext(std::string& msg) {
    if (active_ + 1 >= stories_.size()) { msg = "stories: already on the top story"; return false; }
    ++active_;
    return true;
  }
  bool GoPrev(std::string& msg) {
    if (active_ == 0) { msg = "stories: already on the lowest story"; return false; }
    --active_;
    return true;
  }
  bool Select(const std::string& name, std::string& msg) {
    const std::string want = SameName(ms::TrimBlanks(name));
    for (size_t i = 0; i < stories_.size(); ++i)
      if (SameName(stories_[i].name) == want) { active_ = i; return true; }
    msg = "stories: no story named " + name;
    return false;
  }

  bool Undo() {
    if (past_.empty()) return false;
    future_.push_back({stories_, active_});
    stories_ = past_.back().first;
    active_ = past_.back().second;
    past_.pop_back();
    return true;
  }
  bool Redo() {
    if (future_.empty()) return false;
    past_.push_back({stories_, active_});
    stories_ = future_.back().first;
    active_ = future_.back().second;
    future_.pop_back();
    return true;
  }

  // One line per story "index|name|elevation|height" (index from 0), then "active=<index>".
  std::string Describe() const {
    std::string out;
    for (size_t i = 0; i < stories_.size(); ++i)
      out += std::to_string(i) + "|" + stories_[i].name + "|" + ms::RealText(stories_[i].elevation) + "|" + ms::RealText(Height(i)) + "\n";
    return out + "active=" + std::to_string(active_) + "\n";
  }

  // "active=<name>" then one "story=<name>|<elevation>" line per story.
  std::string Save() const {
    std::string out = "active=" + stories_[active_].name + "\n";
    for (const Story& s : stories_) out += "story=" + s.name + "|" + ms::RealText(s.elevation) + "\n";
    return out;
  }

  // Replaces the table by the text (the default table when it holds no valid set of stories), empties both lists, and returns how many lines
  // were not applied (a line of neither kind, a story line that is not name|number, or every story line when the set is refused).
  int Load(const std::string& text) {
    int bad = 0;
    std::vector<Story> in;
    std::string want_active;
    size_t pos = 0;
    while (pos < text.size()) {
      size_t nl = text.find('\n', pos);
      if (nl == std::string::npos) nl = text.size();
      const std::string line = text.substr(pos, nl - pos);
      pos = nl + 1;
      if (line.empty()) continue;
      if (line.compare(0, 7, "active=") == 0) { want_active = line.substr(7); continue; }
      const size_t bar = line.find('|');
      if (line.compare(0, 6, "story=") != 0 || bar == std::string::npos) { ++bad; continue; }
      const std::string num = line.substr(bar + 1);
      char* end = nullptr;
      const double v = std::strtod(num.c_str(), &end);
      if (num.empty() || *end != '\0') { ++bad; continue; }
      in.push_back({line.substr(6, bar - 6), v});
    }
    std::vector<Story> next;
    std::string msg;
    past_.clear();
    future_.clear();
    if (!Check(in, next, msg)) {
      bad += static_cast<int>(in.size());
      stories_.assign(1, Story{"Story 0", 0.0});
      active_ = 0;
      return bad;
    }
    stories_ = next;
    active_ = 0;
    for (size_t i = 0; i < stories_.size(); ++i)
      if (SameName(stories_[i].name) == SameName(want_active)) active_ = i;
    return bad;
  }

 private:
  using Snapshot = std::pair<std::vector<Story>, size_t>;
  static bool Same(const std::vector<Story>& a, const std::vector<Story>& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i)
      if (a[i].name != b[i].name || a[i].elevation != b[i].elevation) return false;
    return true;
  }
  static bool Check(const std::vector<Story>& in, std::vector<Story>& out, std::string& msg) {
    if (in.empty()) { msg = "stories: at least one story is required"; return false; }
    if (in.size() > 200) { msg = "stories: more than 200 stories"; return false; }
    std::vector<Story> v;
    for (const Story& s : in) {
      Story c;
      if (!CleanName(s.name, "stories", c.name, msg)) return false;
      if (!FiniteWithin(s.elevation, 100000.0)) { msg = "stories: the elevation of " + c.name + " is not a number within 100000"; return false; }
      c.elevation = s.elevation == 0 ? 0.0 : s.elevation;
      v.push_back(c);
    }
    std::stable_sort(v.begin(), v.end(), [](const Story& a, const Story& b) { return a.elevation < b.elevation; });
    for (size_t i = 0; i < v.size(); ++i) {
      for (size_t j = 0; j < i; ++j) {
        if (SameName(v[i].name) == SameName(v[j].name)) { msg = "stories: the name " + v[i].name + " is used twice"; return false; }
      }
      if (i > 0 && v[i].elevation == v[i - 1].elevation) { msg = "stories: two stories share the elevation of " + v[i].name; return false; }
    }
    out = v;
    return true;
  }

  std::vector<Story> stories_;
  size_t active_ = 0;
  std::vector<Snapshot> past_, future_;
};

// ------------------------------------------------------------------------------------------------------------ level constraints

inline bool LevelElevation(const StoryTable& t, const std::string& level, double& elevation, std::string& msg) {
  const Story* s = t.Find(level);
  if (!s) { msg = "level: no story named " + level; return false; }
  elevation = s->elevation;
  return true;
}

// Elevation of something kept at an offset above (or below) a level: the level's elevation plus the offset (|offset| within 100000).
inline bool OffsetElevation(const StoryTable& t, const std::string& level, double offset, double& out, std::string& msg) {
  double e = 0;
  if (!LevelElevation(t, level, e, msg)) return false;
  if (!FiniteWithin(offset, 100000.0)) { msg = "offset: not a number within 100000"; return false; }
  out = e + offset;
  return true;
}

// A wall whose base sits on a level (plus offset) and whose top sits on another level (plus offset): its height is the difference; it
// must be above zero.
inline bool WallHeightBetween(const StoryTable& t, const std::string& base, double base_off, const std::string& top, double top_off, double& height, std::string& msg) {
  double b = 0, u = 0;
  if (!OffsetElevation(t, base, base_off, b, msg) || !OffsetElevation(t, top, top_off, u, msg)) return false;
  if (!(u - b > 0)) { msg = "wall: the top is not above the base"; return false; }
  height = u - b;
  return true;
}

// A wall with a base on a level and a height of its own (above 0, at most 100000): the top elevation is base elevation plus height.
inline bool WallTopUnconnected(const StoryTable& t, const std::string& base, double base_off, double height, double& top, std::string& msg) {
  double b = 0;
  if (!OffsetElevation(t, base, base_off, b, msg)) return false;
  if (!(std::isfinite(height) && height > 0 && height <= 100000.0)) { msg = "wall: the unconnected height must be above 0 and at most 100000"; return false; }
  top = b + height;
  return true;
}

// Elevation of the sill of a window in a wall: level plus sill height; the sill height is at least 0 and the window must fit under the wall top.
inline bool SillElevation(const StoryTable& t, const std::string& level, double sill, double window_height, double wall_height, double& out, std::string& msg) {
  double e = 0;
  if (!LevelElevation(t, level, e, msg)) return false;
  if (!(std::isfinite(sill) && sill >= 0)) { msg = "sill: the sill height must be 0 or more"; return false; }
  if (!(std::isfinite(window_height) && window_height > 0 && std::isfinite(wall_height))) { msg = "sill: the window height must be above 0"; return false; }
  if (sill + window_height > wall_height) { msg = "sill: the window does not fit under the wall top"; return false; }
  out = e + sill;
  return true;
}

// Pasting an element standing at elevation e on level `from` onto chosen levels keeps its height above the level: the copy on level L is at
// L's elevation plus (e - the elevation of `from`). Every level must exist, none may be named twice, and at least one must be named.
inline bool PasteAligned(const StoryTable& t, const std::string& from, double elevation, const std::vector<std::string>& targets, std::vector<double>& out, std::string& msg) {
  double f = 0;
  if (!LevelElevation(t, from, f, msg)) return false;
  if (!std::isfinite(elevation)) { msg = "paste: the elevation is not a number"; return false; }
  if (targets.empty()) { msg = "paste: no target level is chosen"; return false; }
  std::vector<double> res;
  std::vector<const Story*> seen;
  for (const std::string& n : targets) {
    const Story* s = t.Find(n);
    if (!s) { msg = "paste: no story named " + n; return false; }
    if (std::find(seen.begin(), seen.end(), s) != seen.end()) { msg = "paste: the level " + n + " is chosen twice"; return false; }
    seen.push_back(s);
    res.push_back(s->elevation + (elevation - f));
  }
  out = res;
  return true;
}

// The cut plane of the plan view of a level lies at the level's elevation plus the cut height (0 or more); below the top story it must stay
// below the next story.
inline bool PlanCutElevation(const StoryTable& t, const std::string& level, double cut, double& out, std::string& msg) {
  const Story* s = t.Find(level);
  if (!s) { msg = "plan view: no story named " + level; return false; }
  if (!(std::isfinite(cut) && cut >= 0)) { msg = "plan view: the cut height must be 0 or more"; return false; }
  size_t idx = 0;
  while (&t.At(idx) != s) ++idx;
  if (idx + 1 < t.Count() && !(cut < t.Height(idx))) { msg = "plan view: the cut plane is not below the next story"; return false; }
  out = s->elevation + cut;
  return true;
}

// A space of a given floor area extends from a lower level (plus offset) up to an upper level (plus offset): volume = area x height, area above 0.
inline bool SpaceVolume(const StoryTable& t, double area, const std::string& lower, double lower_off, const std::string& upper, double upper_off, double& volume, std::string& msg) {
  double h = 0;
  if (!WallHeightBetween(t, lower, lower_off, upper, upper_off, h, msg)) return false;
  if (!(std::isfinite(area) && area > 0)) { msg = "space: the area must be above 0"; return false; }
  volume = area * h;
  return true;
}

// ---------------------------------------------------------------------------------------------------------------- attributes

struct Skin {
  std::string material;
  std::string thickness;  // canonical real text
};

struct Record {
  size_t index = 0;  // from 1
  std::string name;
  std::vector<std::pair<std::string, std::string>> fields;  // in the kind's field order, canonical text
  std::vector<Skin> skins;                                   // composites only
};

struct KindDef {
  const char* kind;
  std::vector<ms::Spec> fields;
};

inline const std::vector<KindDef>& Kinds() {
  static const std::vector<KindDef> k = {
      {"layer", {ms::MkSwitch("visible", true), ms::MkSwitch("locked", false), ms::MkWhole("group", 0, 0, 99)}},
      {"building_material", {ms::MkWhole("priority", 500, 0, 9999), ms::MkReal("density", 1800, 0, 30000, true), ms::MkChoice("category", {"structural", "finish", "insulation", "other"}, "other")}},
      {"composite", {}},
      {"fill", {ms::MkChoice("type", {"solid", "vector", "symbol", "image"}, "solid"), ms::MkReal("angle", 0, 0, 360, false), ms::MkReal("spacing", 1, 0, 1000, true)}},
      {"line", {ms::MkChoice("type", {"solid", "dashed", "dotted", "symbol"}, "solid"), ms::MkReal("period", 1, 0, 1000, true), ms::MkReal("weight", 0.25, 0, 100, true)}},
      {"surface", {ms::MkColour("colour", "#D2D2D2"), ms::MkReal("roughness", 0.5, 0, 1, false), ms::MkReal("transparency", 0, 0, 1, false)}},
      {"profile", {ms::MkReal("width", 1, 0, 100000, true), ms::MkReal("depth", 1, 0, 100000, true), ms::MkReal("rotation", 0, -180, 180, false)}},
      {"pen_table", {ms::MkWhole("pen_count", 16, 1, 255), ms::MkColour("background", "#FFFFFF"), ms::MkChoice("unit", {"mm", "pt"}, "mm"), ms::MkWhole("shift", 0, -50, 50)}},
      {"zone_category", {ms::MkColour("colour", "#C8C8C8"), ms::MkText("code", "Z", 16, false), ms::MkReal("min_area", 0, 0, 1000000, false), ms::MkText("note", "", 32, true)}},
  };
  return k;
}

inline const KindDef* FindKind(const std::string& kind) {
  for (const KindDef& k : Kinds())
    if (kind == k.kind) return &k;
  return nullptr;
}

class AttributeStore {
 public:
  AttributeStore() { for (const KindDef& k : Kinds()) data_[k.kind]; }

  size_t Count(const std::string& kind) const {
    auto it = data_.find(kind);
    return it == data_.end() ? 0 : it->second.size();
  }
  size_t UndoDepth() const { return past_.size(); }
  size_t RedoDepth() const { return future_.size(); }

  const Record* Find(const std::string& kind, const std::string& name) const {
    auto it = data_.find(kind);
    if (it == data_.end()) return nullptr;
    const std::string want = SameName(ms::TrimBlanks(name));
    for (const Record& r : it->second)
      if (SameName(r.name) == want) return &r;
    return nullptr;
  }
  const Record* ByIndex(const std::string& kind, size_t index) const {
    auto it = data_.find(kind);
    if (it == data_.end() || index < 1 || index > it->second.size()) return nullptr;
    return &it->second[index - 1];
  }

  // The names of the records of a kind in index order, one per line; an unknown kind gives false.
  bool List(const std::string& kind, std::string& out, std::string& msg) const {
    if (!FindKind(kind)) { msg = "attribute: unknown kind " + kind; return false; }
    out.clear();
    for (const Record& r : data_.find(kind)->second) out += std::to_string(r.index) + "|" + r.name + "\n";
    return true;
  }

  // Creates a record: the name is clean and not used in the kind (letter case ignored); every named field exists and takes its text, every other
  // field takes its default; a composite takes 1 to 24 skins, each naming an existing building material and a thickness in (0, 10]; any other kind
  // takes no skins. The new record's index is the old count plus one. Nothing changes when anything is refused.
  bool Create(const std::string& kind, const std::string& raw_name, const std::vector<std::pair<std::string, std::string>>& given, const std::vector<Skin>& skins, size_t& index, std::string& msg) {
    Record r;
    if (!Build(kind, raw_name, given, skins, r, msg)) return false;
    past_.push_back(data_);
    future_.clear();
    std::vector<Record>& v = data_[kind];
    r.index = v.size() + 1;
    v.push_back(r);
    index = r.index;
    return true;
  }

  // Changes one field of an existing record.
  bool SetField(const std::string& kind, const std::string& name, const std::string& field, const std::string& text, std::string& msg) {
    const KindDef* kd = FindKind(kind);
    if (!kd) { msg = "attribute: unknown kind " + kind; return false; }
    const Record* rec = Find(kind, name);
    if (!rec) { msg = "attribute: no " + kind + " named " + name; return false; }
    const ms::Spec* sp = nullptr;
    for (const ms::Spec& s : kd->fields)
      if (s.key == field) sp = &s;
    if (!sp) { msg = "attribute: " + kind + " has no field " + field; return false; }
    std::string canon;
    if (!ms::Canonical(*sp, text, canon, msg)) return false;
    std::string* cur = nullptr;
    Record& mut = data_[kind][rec->index - 1];
    for (auto& f : mut.fields)
      if (f.first == field) cur = &f.second;
    if (*cur == canon) return true;
    past_.push_back(data_);
    future_.clear();
    *cur = canon;
    return true;
  }

  bool Undo() {
    if (past_.empty()) return false;
    future_.push_back(data_);
    data_ = past_.back();
    past_.pop_back();
    return true;
  }
  bool Redo() {
    if (future_.empty()) return false;
    past_.push_back(data_);
    data_ = future_.back();
    future_.pop_back();
    return true;
  }

  // The record read back as text: kind, index, name, one "field=value" line per field in the kind's order; a profile adds area (width x depth),
  // a composite one "skin=material|thickness" line per skin and total_thickness (the sum of its skins).
  bool Describe(const std::string& kind, size_t index, std::string& out, std::string& msg) const {
    if (!FindKind(kind)) { msg = "attribute: unknown kind " + kind; return false; }
    const Record* r = ByIndex(kind, index);
    if (!r) { msg = "attribute: no " + kind + " with index " + std::to_string(index); return false; }
    out = "kind=" + kind + "\nindex=" + std::to_string(r->index) + "\nname=" + r->name + "\n";
    for (const auto& f : r->fields) out += f.first + "=" + f.second + "\n";
    if (kind == "profile") out += "area=" + ms::RealText(std::strtod(r->fields[0].second.c_str(), nullptr) * std::strtod(r->fields[1].second.c_str(), nullptr)) + "\n";
    if (kind == "composite") {
      double total = 0;
      for (const Skin& s : r->skins) {
        out += "skin=" + s.material + "|" + s.thickness + "\n";
        total += std::strtod(s.thickness.c_str(), nullptr);
      }
      out += "total_thickness=" + ms::RealText(total) + "\n";
    }
    return true;
  }

  // One line per record in kind order then index order: kind|name|field=value;field=value|material=thickness;material=thickness
  std::string Save() const {
    std::string out;
    for (const KindDef& k : Kinds()) {
      for (const Record& r : data_.find(k.kind)->second) {
        out += std::string(k.kind) + "|" + r.name + "|";
        for (size_t i = 0; i < r.fields.size(); ++i) out += (i ? ";" : "") + r.fields[i].first + "=" + r.fields[i].second;
        out += "|";
        for (size_t i = 0; i < r.skins.size(); ++i) out += (i ? ";" : "") + r.skins[i].material + "=" + r.skins[i].thickness;
        out += "\n";
      }
    }
    return out;
  }

  // Empties the store and both lists, then creates the records the text describes (lines that are refused are counted and skipped); returns the count refused.
  int Load(const std::string& text) {
    for (auto& kv : data_) kv.second.clear();
    past_.clear();
    future_.clear();
    int bad = 0;
    size_t pos = 0;
    while (pos < text.size()) {
      size_t nl = text.find('\n', pos);
      if (nl == std::string::npos) nl = text.size();
      const std::string line = text.substr(pos, nl - pos);
      pos = nl + 1;
      if (line.empty()) continue;
      std::vector<std::string> p = Split(line, '|');
      if (p.size() != 4) { ++bad; continue; }
      std::vector<std::pair<std::string, std::string>> fields;
      std::vector<Skin> skins;
      for (const std::string& kv : Split(p[2], ';')) {
        const size_t eq = kv.find('=');
        if (eq != std::string::npos) fields.push_back({kv.substr(0, eq), kv.substr(eq + 1)});
      }
      for (const std::string& kv : Split(p[3], ';')) {
        const size_t eq = kv.find('=');
        if (eq != std::string::npos) skins.push_back({kv.substr(0, eq), kv.substr(eq + 1)});
      }
      Record r;
      std::string msg;
      if (!Build(p[0], p[1], fields, skins, r, msg)) { ++bad; continue; }
      std::vector<Record>& v = data_[p[0]];
      r.index = v.size() + 1;
      v.push_back(r);
    }
    return bad;
  }

 private:
  static std::vector<std::string> Split(const std::string& s, char sep) {
    std::vector<std::string> out;
    size_t from = 0;
    while (true) {
      const size_t at = s.find(sep, from);
      if (at == std::string::npos) { out.push_back(s.substr(from)); break; }
      out.push_back(s.substr(from, at - from));
      from = at + 1;
    }
    return out;
  }

  bool Build(const std::string& kind, const std::string& raw_name, const std::vector<std::pair<std::string, std::string>>& given, const std::vector<Skin>& skins, Record& r, std::string& msg) const {
    const KindDef* kd = FindKind(kind);
    if (!kd) { msg = "attribute: unknown kind " + kind; return false; }
    if (!CleanName(raw_name, kind.c_str(), r.name, msg)) return false;
    if (Find(kind, r.name)) { msg = "attribute: the " + kind + " name " + r.name + " is already used"; return false; }
    for (const auto& g : given) {
      bool known = false;
      for (const ms::Spec& s : kd->fields)
        if (s.key == g.first) known = true;
      if (!known) { msg = "attribute: " + kind + " has no field " + g.first; return false; }
    }
    for (const ms::Spec& s : kd->fields) {
      std::string canon = s.def;
      for (const auto& g : given) {
        if (g.first != s.key) continue;
        if (!ms::Canonical(s, g.second, canon, msg)) return false;
      }
      r.fields.push_back({s.key, canon});
    }
    if (kind != "composite") {
      if (!skins.empty()) { msg = "attribute: only a composite has skins"; return false; }
      return true;
    }
    if (skins.empty() || skins.size() > 24) { msg = "attribute: a composite has 1 to 24 skins"; return false; }
    const ms::Spec thick = ms::MkReal("thickness", 1, 0, 10, true);
    for (const Skin& s : skins) {
      const Record* m = Find("building_material", s.material);
      if (!m) { msg = "attribute: skin material " + s.material + " is not a building material"; return false; }
      std::string canon;
      if (!ms::Canonical(thick, s.thickness, canon, msg)) return false;
      r.skins.push_back({m->name, canon});
    }
    return true;
  }

  std::map<std::string, std::vector<Record>> data_;
  std::vector<std::map<std::string, std::vector<Record>>> past_, future_;
};

// ----------------------------------------------------------------------------------------------------------------- properties

struct PropertyDef {
  std::string name;
  bool multi = false;
  std::vector<std::string> options;
};

class PropertyStore {
 public:
  // Declares a property with an option list: 1 to 64 options, clean names, none twice (letter case ignored); the property name is clean and new.
  bool Define(const std::string& raw_name, bool multi, const std::vector<std::string>& raw_options, std::string& msg) {
    PropertyDef d;
    if (!CleanName(raw_name, "property", d.name, msg)) return false;
    if (FindDef(d.name)) { msg = "property: the name " + d.name + " is already defined"; return false; }
    if (raw_options.empty() || raw_options.size() > 64) { msg = "property: " + d.name + " needs 1 to 64 options"; return false; }
    d.multi = multi;
    for (const std::string& o : raw_options) {
      std::string c;
      if (!CleanName(o, "property option", c, msg)) return false;
      for (const std::string& e : d.options)
        if (SameName(e) == SameName(c)) { msg = "property: the option " + c + " is listed twice"; return false; }
      d.options.push_back(c);
    }
    defs_.push_back(d);
    return true;
  }

  // "name|single or multiple|option,option" in the definition's order
  bool Describe(const std::string& name, std::string& out, std::string& msg) const {
    const PropertyDef* d = FindDef(ms::TrimBlanks(name));
    if (!d) { msg = "property: no property named " + name; return false; }
    out = d->name + "|" + (d->multi ? "multiple" : "single") + "|";
    for (size_t i = 0; i < d->options.size(); ++i) out += (i ? "," : "") + d->options[i];
    return true;
  }

  // Sets the value on an element. Single: one option (letter case ignored, blanks around it removed). Multiple: options separated by commas, none twice,
  // possibly none at all; stored in the order of the option list. Anything else is refused and the value stays.
  bool SetValue(const std::string& element, const std::string& prop, const std::string& text, std::string& msg) {
    std::string el;
    if (!CleanName(element, "element", el, msg)) return false;
    const PropertyDef* d = FindDef(ms::TrimBlanks(prop));
    if (!d) { msg = "property: no property named " + prop; return false; }
    std::vector<char> chosen(d->options.size(), 0);
    size_t from = 0;
    const std::string body = ms::TrimBlanks(text);
    if (!(d->multi && body.empty())) {
      while (true) {
        const size_t at = d->multi ? body.find(',', from) : std::string::npos;
        const std::string item = ms::TrimBlanks(body.substr(from, at == std::string::npos ? std::string::npos : at - from));
        size_t hit = d->options.size();
        for (size_t i = 0; i < d->options.size(); ++i)
          if (SameName(d->options[i]) == SameName(item)) hit = i;
        if (hit == d->options.size()) { msg = "property: " + d->name + " has no option " + item; return false; }
        if (chosen[hit]) { msg = "property: " + d->name + " option " + d->options[hit] + " is chosen twice"; return false; }
        chosen[hit] = true;
        if (at == std::string::npos) break;
        from = at + 1;
      }
    }
    std::string v;
    for (size_t i = 0; i < chosen.size(); ++i)
      if (chosen[i]) v += (v.empty() ? "" : ",") + d->options[i];
    values_[el + "|" + d->name] = v;
    return true;
  }

  // The value on an element; a property never set on the element reads as the empty text.
  bool GetValue(const std::string& element, const std::string& prop, std::string& out, std::string& msg) const {
    std::string el;
    if (!CleanName(element, "element", el, msg)) return false;
    const PropertyDef* d = FindDef(ms::TrimBlanks(prop));
    if (!d) { msg = "property: no property named " + prop; return false; }
    auto it = values_.find(el + "|" + d->name);
    out = it == values_.end() ? std::string() : it->second;
    return true;
  }

 private:
  const PropertyDef* FindDef(const std::string& name) const {
    for (const PropertyDef& d : defs_)
      if (SameName(d.name) == SameName(name)) return &d;
    return nullptr;
  }
  std::vector<PropertyDef> defs_;
  std::map<std::string, std::string> values_;
};

}  // namespace dino8::kernel::censusseventytwo
