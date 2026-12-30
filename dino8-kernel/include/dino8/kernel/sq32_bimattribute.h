// Attribute tables and building-element closed forms of the bimattribute batch (namespace dino8::kernel::bimattribute). Header-only, standard
// library only, no geometry kernel. Lengths in metres unless a name says otherwise, angles in degrees where named.
//   * layers with an undeletable fallback, layer combinations and a bounded undo history of quick layer actions
//   * attribute store: reference counts, purge, delete-and-replace, mapping by name
//   * face surfaces (material surface, per-face override, general surface), pen sets and pen weights, texture channel from a file name,
//     a dimension text format
//   * layered stacks (skin volumes, floor and ceiling stacks, grid lines), slab edges and holes, beam reference axis, wall footprint,
//     wall openings, winder division, box stretch and skew, hosted wall, grid labels
//   * IFC GlobalId codec, class by schema, OBJ unit and axis conversion
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace dino8::kernel::bimattribute {

constexpr double kBimAttributePi = 3.14159265358979323846;

// ---- layers ------------------------------------------------------------------------------------------------------------
struct LayerStatus {
  bool shown = true;
  bool locked = false;
};
enum class QuickAction { HideSelected, HideOthers, LockSelected, LockOthers, UnlockSelected, UnlockOthers, ToggleAllShown };

class LayerTable {
 public:
  static const char* FallbackName() { return "Default"; }
  LayerTable() {
    names_.push_back(FallbackName());
    status_.push_back(LayerStatus());
  }
  const std::vector<std::string>& Names() const { return names_; }
  bool Has(const std::string& name) const { return IndexOf(name) >= 0; }
  bool Add(const std::string& name) {
    if (name.empty() || Has(name)) return false;
    names_.push_back(name);
    status_.push_back(LayerStatus());
    return true;
  }
  // The fallback layer and unknown names are refused; the elements of a deleted layer move to the fallback layer.
  bool Delete(const std::string& name) {
    const int i = IndexOf(name);
    if (i <= 0) return false;
    for (auto& kv : layer_of_)
      if (kv.second == name) kv.second = FallbackName();
    names_.erase(names_.begin() + i);
    status_.erase(status_.begin() + i);
    for (auto& c : combos_) c.second.erase(name);
    return true;
  }
  // An empty layer name means the fallback layer. Moving an element replaces its layer: it is on exactly one.
  bool Assign(const std::string& element, const std::string& layer) {
    const std::string target = layer.empty() ? std::string(FallbackName()) : layer;
    if (element.empty() || !Has(target)) return false;
    layer_of_[element] = target;
    return true;
  }
  std::string LayerOf(const std::string& element) const {
    auto it = layer_of_.find(element);
    return it == layer_of_.end() ? std::string() : it->second;
  }
  bool SetShown(const std::string& name, bool v) {
    const int i = IndexOf(name);
    if (i < 0) return false;
    status_[i].shown = v;
    return true;
  }
  bool SetLocked(const std::string& name, bool v) {
    const int i = IndexOf(name);
    if (i < 0) return false;
    status_[i].locked = v;
    return true;
  }
  bool StatusOf(const std::string& name, LayerStatus* out) const {
    const int i = IndexOf(name);
    if (i < 0) return false;
    *out = status_[i];
    return true;
  }
  // A combination holds the status of every layer at the time it is stored; a stored name is overwritten.
  bool StoreCombination(const std::string& name) {
    if (name.empty()) return false;
    combos_[name] = Snapshot();
    return true;
  }
  // Layers named in the combination that still exist take its status; layers created later keep theirs.
  bool ApplyCombination(const std::string& name) {
    auto it = combos_.find(name);
    if (it == combos_.end()) return false;
    Restore(it->second);
    return true;
  }
  // Quick action on the layers of the selected elements ("selected layers") or on every other layer. Always records an undo step (at most
  // ten are kept, the oldest is dropped first) and clears the redo steps.
  void Quick(QuickAction a, const std::set<std::string>& selected_elements) {
    undo_.push_back(Snapshot());
    if (undo_.size() > 10) undo_.erase(undo_.begin());
    redo_.clear();
    std::set<std::string> sel;
    for (const std::string& e : selected_elements) {
      const std::string l = LayerOf(e);
      if (!l.empty()) sel.insert(l);
    }
    for (std::size_t i = 0; i < names_.size(); ++i) {
      const bool in_sel = sel.count(names_[i]) != 0;
      switch (a) {
        case QuickAction::HideSelected: if (in_sel) status_[i].shown = false; break;
        case QuickAction::HideOthers: if (!in_sel) status_[i].shown = false; break;
        case QuickAction::LockSelected: if (in_sel) status_[i].locked = true; break;
        case QuickAction::LockOthers: if (!in_sel) status_[i].locked = true; break;
        case QuickAction::UnlockSelected: if (in_sel) status_[i].locked = false; break;
        case QuickAction::UnlockOthers: if (!in_sel) status_[i].locked = false; break;
        case QuickAction::ToggleAllShown: status_[i].shown = !status_[i].shown; break;
      }
    }
  }
  bool Undo() {
    if (undo_.empty()) return false;
    redo_.push_back(Snapshot());
    Restore(undo_.back());
    undo_.pop_back();
    return true;
  }
  bool Redo() {
    if (redo_.empty()) return false;
    undo_.push_back(Snapshot());
    Restore(redo_.back());
    redo_.pop_back();
    return true;
  }

 private:
  using Snap = std::map<std::string, LayerStatus>;
  int IndexOf(const std::string& name) const {
    for (std::size_t i = 0; i < names_.size(); ++i)
      if (names_[i] == name) return static_cast<int>(i);
    return -1;
  }
  Snap Snapshot() const {
    Snap s;
    for (std::size_t i = 0; i < names_.size(); ++i) s[names_[i]] = status_[i];
    return s;
  }
  void Restore(const Snap& s) {
    for (std::size_t i = 0; i < names_.size(); ++i) {
      auto it = s.find(names_[i]);
      if (it != s.end()) status_[i] = it->second;
    }
  }
  std::vector<std::string> names_;
  std::vector<LayerStatus> status_;
  std::map<std::string, std::string> layer_of_;
  std::map<std::string, Snap> combos_;
  std::vector<Snap> undo_, redo_;
};

// ---- attribute store -----------------------------------------------------------------------------------------------------
struct Attribute {
  int index = 0;
  std::string name, kind, definition;
};

class AttributeStore {
 public:
  const std::vector<Attribute>& All() const { return attrs_; }  // in index order
  const Attribute* Find(const std::string& name) const {
    for (const Attribute& a : attrs_)
      if (a.name == name) return &a;
    return nullptr;
  }
  int FreeIndex() const {
    int i = 1;
    for (const Attribute& a : attrs_) {
      if (a.index == i) ++i;
      else if (a.index > i) break;
    }
    return i;
  }
  // The preferred index is kept when it is positive and free, else the lowest free index is taken. 0 for an empty or a used name.
  int Add(const std::string& name, const std::string& kind, const std::string& definition, int preferred = 0) {
    if (name.empty() || Find(name)) return 0;
    int idx = FreeIndex();
    if (preferred > 0 && !IndexUsed(preferred)) idx = preferred;
    Attribute a;
    a.index = idx;
    a.name = name;
    a.kind = kind;
    a.definition = definition;
    auto pos = std::find_if(attrs_.begin(), attrs_.end(), [&](const Attribute& x) { return x.index > idx; });
    attrs_.insert(pos, a);
    return idx;
  }
  bool Use(const std::string& element, const std::string& name) {
    if (element.empty() || !Find(name)) return false;
    uses_[element] = name;
    return true;
  }
  std::string UseOf(const std::string& element) const {
    auto it = uses_.find(element);
    return it == uses_.end() ? std::string() : it->second;
  }
  int Refs(const std::string& name) const {
    int n = 0;
    for (const auto& kv : uses_)
      if (kv.second == name) ++n;
    return n;
  }
  // The listed attributes of a selection that nothing refers to, once each, in index order.
  std::vector<std::string> PurgeCandidates(const std::vector<std::string>& selection) const {
    std::vector<std::string> out;
    for (const Attribute& a : attrs_) {
      if (std::find(selection.begin(), selection.end(), a.name) == selection.end()) continue;
      if (Refs(a.name) == 0) out.push_back(a.name);
    }
    return out;
  }
  // Removes the candidates that are not unticked; returns the removed names in index order. Never creates anything.
  std::vector<std::string> Purge(const std::vector<std::string>& selection, const std::set<std::string>& unticked) {
    std::vector<std::string> removed;
    for (const std::string& n : PurgeCandidates(selection)) {
      if (unticked.count(n)) continue;
      Remove(n);
      removed.push_back(n);
    }
    return removed;
  }
  struct ReplaceResult {
    bool ok = false;
    int changed = 0;  // elements switched to the replacement
    int missing = 0;  // elements left without the attribute because no replacement was given
  };
  // Deletes `name`. With a replacement (existing, different) every reference moves to it; with an empty replacement the references are
  // dropped and counted as missing. An unknown name, an unknown replacement or the attribute itself as replacement is refused unchanged.
  ReplaceResult ReplaceAndDelete(const std::string& name, const std::string& replacement) {
    ReplaceResult r;
    if (!Find(name)) return r;
    if (!replacement.empty() && (replacement == name || !Find(replacement))) return r;
    for (auto it = uses_.begin(); it != uses_.end();) {
      if (it->second != name) {
        ++it;
        continue;
      }
      if (replacement.empty()) {
        ++r.missing;
        it = uses_.erase(it);
      } else {
        ++r.changed;
        it->second = replacement;
        ++it;
      }
    }
    Remove(name);
    r.ok = true;
    return r;
  }
  // Brings incoming attributes in by name, in order: a same-name attribute of the same kind and definition is reused; a same-name attribute that
  // differs gets a new attribute called name~k (k = 2, 3, ... the first unused); an unknown name is added. New attributes keep the incoming index
  // when it is free, else take the lowest free one. Returns the local index of every incoming attribute.
  std::vector<int> MapIncoming(const std::vector<Attribute>& incoming) {
    std::vector<int> out;
    for (const Attribute& in : incoming) {
      const Attribute* have = Find(in.name);
      if (!have) {
        out.push_back(Add(in.name, in.kind, in.definition, in.index));
      } else if (have->kind == in.kind && have->definition == in.definition) {
        out.push_back(have->index);
      } else {
        int k = 2;
        while (Find(in.name + "~" + std::to_string(k))) ++k;
        out.push_back(Add(in.name + "~" + std::to_string(k), in.kind, in.definition, in.index));
      }
    }
    return out;
  }

 private:
  bool IndexUsed(int idx) const {
    for (const Attribute& a : attrs_)
      if (a.index == idx) return true;
    return false;
  }
  void Remove(const std::string& name) {
    attrs_.erase(std::remove_if(attrs_.begin(), attrs_.end(), [&](const Attribute& a) { return a.name == name; }), attrs_.end());
  }
  std::vector<Attribute> attrs_;
  std::map<std::string, std::string> uses_;
};

// ---- face surfaces ---------------------------------------------------------------------------------------------------------
// The surface of a face is its override when it has one, else the surface of the building material, else the general surface.
class FaceSurfaces {
 public:
  FaceSurfaces(int faces, const std::string& material_surface, const std::string& general) : n_(faces < 0 ? 0 : faces), material_(material_surface), general_(general) {}
  bool Override(int face, const std::string& surface) {
    if (face < 0 || face >= n_ || surface.empty()) return false;
    over_[face] = surface;
    return true;
  }
  bool OverrideAll(const std::string& surface) {
    if (surface.empty()) return false;
    for (int f = 0; f < n_; ++f) over_[f] = surface;
    return true;
  }
  bool Remove(int face) { return over_.erase(face) != 0; }
  void RemoveAll() { over_.clear(); }
  void SetMaterialSurface(const std::string& s) { material_ = s; }
  std::string SurfaceOf(int face) const {
    if (face < 0 || face >= n_) return std::string();
    auto it = over_.find(face);
    if (it != over_.end()) return it->second;
    return material_.empty() ? general_ : material_;
  }
  // The general surface shows the colour of the element's uncut line pen; any other surface shows its own colour (0xRRGGBB).
  std::uint32_t ColourOf(int face, const std::map<std::string, std::uint32_t>& own_colours, std::uint32_t pen_colour) const {
    const std::string s = SurfaceOf(face);
    if (s.empty() || s == general_) return pen_colour;
    auto it = own_colours.find(s);
    return it == own_colours.end() ? pen_colour : it->second;
  }

 private:
  int n_;
  std::string material_, general_;
  std::map<int, std::string> over_;
};

// ---- pens ----------------------------------------------------------------------------------------------------------------
inline double PointsToMillimetres(double pt) { return pt * 25.4 / 72.0; }
inline double MillimetresToPoints(double mm) { return mm * 72.0 / 25.4; }
// The weight drawn on screen in millimetres: the true weight when the display is switched to true-to-weight, else a hairline (0, the thinnest
// line); a weight of 0 is a hairline either way. A negative weight is a hairline too.
inline double DisplayedWeightMm(double weight_mm, bool true_to_weight) {
  if (!true_to_weight || !(weight_mm > 0.0)) return 0.0;
  return weight_mm;
}

struct Pen {
  int r = 0, g = 0, b = 0;
  double weight_mm = 0.13;
};

class PenSets {
 public:
  static constexpr int kPenCount = 255;
  static const char* DefaultName() { return "Standard"; }
  PenSets() {
    sets_[DefaultName()] = std::vector<Pen>(kPenCount);
    order_.push_back(DefaultName());
    assigned_["model"] = DefaultName();
    assigned_["layout"] = DefaultName();
  }
  const std::vector<std::string>& Names() const { return order_; }
  bool Has(const std::string& s) const { return sets_.count(s) != 0; }
  bool SetPen(const std::string& set, int pen, int r, int g, int b, double weight_mm) {
    auto it = sets_.find(set);
    if (it == sets_.end() || pen < 1 || pen > kPenCount) return false;
    if (r < 0 || r > 255 || g < 0 || g > 255 || b < 0 || b > 255 || !(weight_mm >= 0.0)) return false;
    Pen& p = it->second[static_cast<std::size_t>(pen - 1)];
    p.r = r;
    p.g = g;
    p.b = b;
    p.weight_mm = weight_mm;
    return true;
  }
  bool GetPen(const std::string& set, int pen, Pen* out) const {
    auto it = sets_.find(set);
    if (it == sets_.end() || pen < 1 || pen > kPenCount) return false;
    *out = it->second[static_cast<std::size_t>(pen - 1)];
    return true;
  }
  // A new custom set is a copy of an existing one.
  bool Duplicate(const std::string& from, const std::string& to) {
    auto it = sets_.find(from);
    if (it == sets_.end() || to.empty() || Has(to)) return false;
    sets_[to] = it->second;
    order_.push_back(to);
    return true;
  }
  // The standard set cannot be renamed; a new name must be non-empty and unused. Assignments follow the rename.
  bool Rename(const std::string& from, const std::string& to) {
    if (from == DefaultName() || !Has(from) || to.empty() || Has(to)) return false;
    sets_[to] = sets_[from];
    sets_.erase(from);
    for (std::string& n : order_)
      if (n == from) n = to;
    for (auto& kv : assigned_)
      if (kv.second == from) kv.second = to;
    return true;
  }
  // The standard set and a set that is assigned to a target cannot be deleted.
  bool Delete(const std::string& name) {
    if (name == DefaultName() || !Has(name)) return false;
    for (const auto& kv : assigned_)
      if (kv.second == name) return false;
    sets_.erase(name);
    order_.erase(std::find(order_.begin(), order_.end(), name));
    return true;
  }
  // Targets are "model", "layout" and any "drawing:<name>"; a drawing without an assignment uses the set of the model.
  bool Assign(const std::string& target, const std::string& set) {
    if (target.empty() || !Has(set)) return false;
    assigned_[target] = set;
    return true;
  }
  std::string AssignedTo(const std::string& target) const {
    auto it = assigned_.find(target);
    if (it != assigned_.end()) return it->second;
    if (target.compare(0, 8, "drawing:") == 0) return assigned_.at("model");
    return std::string();
  }

 private:
  std::map<std::string, std::vector<Pen>> sets_;
  std::vector<std::string> order_;
  std::map<std::string, std::string> assigned_;
};

// ---- texture channel from a file name ---------------------------------------------------------------------------------
inline std::string LowerAscii(std::string s) {
  for (char& c : s)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return s;
}
// The name of an image without directory and extension.
inline std::string TextureStem(const std::string& path) {
  std::size_t slash = path.find_last_of("/\\");
  std::string base = slash == std::string::npos ? path : path.substr(slash + 1);
  std::size_t dot = base.find_last_of('.');
  if (dot != std::string::npos && dot > 0) base = base.substr(0, dot);
  return base;
}
// The channel an image feeds, read from the text after the last '_' or '-' of its stem (compared without regard to case):
// col/color/colour -> colour, dif/diff/diffuse/diffusion -> diffusion, bump -> bump, nrm/normal -> normal, alpha/opacity -> alpha,
// spec/specular -> specular, glow/emission -> glow, disp/displacement -> displacement. No postfix or an unknown one -> colour.
inline std::string TextureChannel(const std::string& path) {
  const std::string stem = TextureStem(path);
  const std::size_t cut = stem.find_last_of("_-");
  if (cut == std::string::npos) return "colour";
  const std::string post = LowerAscii(stem.substr(cut + 1));
  static const std::pair<const char*, const char*> table[] = {
      {"col", "colour"},   {"color", "colour"},   {"colour", "colour"},   {"dif", "diffusion"},  {"diff", "diffusion"},
      {"diffuse", "diffusion"}, {"diffusion", "diffusion"}, {"bump", "bump"}, {"nrm", "normal"}, {"normal", "normal"},
      {"alpha", "alpha"},  {"opacity", "alpha"},  {"spec", "specular"},   {"specular", "specular"}, {"glow", "glow"},
      {"emission", "glow"}, {"disp", "displacement"}, {"displacement", "displacement"}};
  for (const auto& e : table)
    if (post == e.first) return e.second;
  return "colour";
}
// Two image names are the same texture when their stems agree without regard to case (extension and directory ignored).
inline bool SameTextureName(const std::string& a, const std::string& b) { return LowerAscii(TextureStem(a)) == LowerAscii(TextureStem(b)); }

// ---- dimension text ----------------------------------------------------------------------------------------------------
// A length in metres written in a unit (mm, cm, m, in, ft) with a fixed number of decimals (0 to 6), the last digit rounded half away from zero
// and a negative zero written without sign; the unit text follows after one blank. Empty for an unknown unit or decimals outside 0..6.
inline std::string FormatLength(double metres, const std::string& unit, int decimals) {
  double per_metre = 0;
  if (unit == "mm") per_metre = 1000.0;
  else if (unit == "cm") per_metre = 100.0;
  else if (unit == "m") per_metre = 1.0;
  else if (unit == "in") per_metre = 1.0 / 0.0254;
  else if (unit == "ft") per_metre = 1.0 / 0.3048;
  else return std::string();
  if (decimals < 0 || decimals > 6 || !std::isfinite(metres)) return std::string();
  const double v = metres * per_metre;
  double p = 1.0;
  for (int i = 0; i < decimals; ++i) p *= 10.0;
  double r = std::round(v * p) / p;
  if (r == 0.0) r = 0.0;  // drops the sign of a negative zero
  char buf[64];
  std::snprintf(buf, sizeof buf, "%.*f", decimals, std::fabs(r));
  std::string s = std::string(r < 0 ? "-" : "") + buf + " " + unit;
  return s;
}

// ---- layered stacks ----------------------------------------------------------------------------------------------------
struct Skin {
  std::string material;
  double thickness = 0;
};
struct SkinRow {
  std::string material;
  double thickness = 0, gross_volume = 0, net_volume = 0;
};
struct MaterialTotal {
  std::string material;
  double thickness = 0, gross_volume = 0, net_volume = 0;
};
struct SkinReport {
  bool ok = false;
  std::vector<SkinRow> rows;
  std::vector<MaterialTotal> by_material;  // in order of first appearance
  double total_thickness = 0;
};
// One row per skin: volume = area x thickness for the gross area and for the net area (gross minus the openings). Refused for no skin, a skin
// thickness that is not positive, a negative gross area or an opening area that is negative or larger than the gross area.
inline SkinReport SkinComponents(const std::vector<Skin>& skins, double gross_area, double opening_area) {
  SkinReport r;
  if (skins.empty() || !(gross_area >= 0.0) || !(opening_area >= 0.0) || opening_area > gross_area) return r;
  const double net_area = gross_area - opening_area;
  for (const Skin& s : skins) {
    if (!(s.thickness > 0.0)) return SkinReport();
    SkinRow row;
    row.material = s.material;
    row.thickness = s.thickness;
    row.gross_volume = gross_area * s.thickness;
    row.net_volume = net_area * s.thickness;
    r.rows.push_back(row);
    r.total_thickness += s.thickness;
    auto it = std::find_if(r.by_material.begin(), r.by_material.end(), [&](const MaterialTotal& m) { return m.material == s.material; });
    if (it == r.by_material.end()) {
      MaterialTotal m;
      m.material = s.material;
      r.by_material.push_back(m);
      it = r.by_material.end() - 1;
    }
    it->thickness += row.thickness;
    it->gross_volume += row.gross_volume;
    it->net_volume += row.net_volume;
  }
  r.ok = true;
  return r;
}

struct StackLayer {
  std::string name;
  double thickness = 0;
  bool deck = false;
};
struct StackPlaced {
  std::string name;
  double upper = 0, lower = 0;  // elevations of the upper and lower face of the layer
};
struct StackResult {
  bool ok = false;
  double total_thickness = 0;
  int deck_index = -1;
  std::vector<StackPlaced> layers;  // in the order given
};
// Layers listed from the upper face downward (a floor), the upper face of the first layer at `reference`. Refused for no layer, a thickness that is
// not positive, or more than one deck layer.
inline StackResult StackFromUpperFace(const std::vector<StackLayer>& layers, double reference) {
  StackResult r;
  if (layers.empty()) return r;
  int decks = 0;
  double z = reference;
  for (std::size_t i = 0; i < layers.size(); ++i) {
    if (!(layers[i].thickness > 0.0)) return StackResult();
    if (layers[i].deck) {
      ++decks;
      r.deck_index = static_cast<int>(i);
    }
    StackPlaced p;
    p.name = layers[i].name;
    p.upper = z;
    z -= layers[i].thickness;
    p.lower = z;
    r.layers.push_back(p);
    r.total_thickness += layers[i].thickness;
  }
  if (decks > 1) return StackResult();
  r.ok = true;
  return r;
}
// Layers listed from the lower (visible) face upward (a ceiling), the lower face of the first layer at `reference`; same refusals.
inline StackResult StackFromLowerFace(const std::vector<StackLayer>& layers, double reference) {
  StackResult r;
  if (layers.empty()) return r;
  int decks = 0;
  double z = reference;
  for (std::size_t i = 0; i < layers.size(); ++i) {
    if (!(layers[i].thickness > 0.0)) return StackResult();
    if (layers[i].deck) {
      ++decks;
      r.deck_index = static_cast<int>(i);
    }
    StackPlaced p;
    p.name = layers[i].name;
    p.lower = z;
    z += layers[i].thickness;
    p.upper = z;
    r.layers.push_back(p);
    r.total_thickness += layers[i].thickness;
  }
  if (decks > 1) return StackResult();
  r.ok = true;
  return r;
}
// Grid lines of a ceiling over an extent: positions origin + k x spacing for k = 0, 1, ... while the position is at most origin + extent (a position
// within 1e-9 of the end counts); empty for a spacing that is not positive or an extent that is negative.
inline std::vector<double> GridLinePositions(double origin, double spacing, double extent) {
  std::vector<double> out;
  if (!(spacing > 0.0) || !(extent >= 0.0)) return out;
  for (int k = 0;; ++k) {
    const double off = k * spacing;
    if (off > extent + 1e-9) break;
    out.push_back(origin + off);
  }
  return out;
}

// ---- slabs ---------------------------------------------------------------------------------------------------------------
struct SlabEdgeResult {
  bool ok = false;
  double bottom_offset = 0;  // horizontal shift of the lower edge relative to the upper edge, positive away from the slab
  double face_width = 0;     // width of the sloped edge face, t / cos(angle)
  double face_area = 0;      // for the given edge length
};
// A slab of thickness t whose edge leans by `angle_deg` from the vertical (0 = vertical edge, positive leans outward going down).
inline SlabEdgeResult SlabEdgeFace(double thickness, double angle_deg, double edge_length) {
  SlabEdgeResult r;
  if (!(thickness > 0.0) || !(edge_length >= 0.0) || !(std::fabs(angle_deg) < 90.0)) return r;
  const double a = angle_deg * kBimAttributePi / 180.0;
  r.bottom_offset = thickness * std::tan(a);
  r.face_width = thickness / std::cos(a);
  r.face_area = edge_length * r.face_width;
  r.ok = true;
  return r;
}

struct Pt2 {
  double x = 0, y = 0;
};
inline double SignedArea2(const std::vector<Pt2>& p) {
  double s = 0;
  for (std::size_t i = 0; i < p.size(); ++i) {
    const Pt2& a = p[i];
    const Pt2& b = p[(i + 1) % p.size()];
    s += a.x * b.y - b.x * a.y;
  }
  return 0.5 * s;
}
inline double Perimeter(const std::vector<Pt2>& p) {
  double s = 0;
  for (std::size_t i = 0; i < p.size(); ++i) {
    const Pt2& a = p[i];
    const Pt2& b = p[(i + 1) % p.size()];
    s += std::hypot(b.x - a.x, b.y - a.y);
  }
  return s;
}
// 1 inside, 0 on the boundary (within 1e-9), -1 outside, for a simple polygon.
inline int PointInPolygon(const std::vector<Pt2>& poly, Pt2 q) {
  bool inside = false;
  const std::size_t n = poly.size();
  for (std::size_t i = 0, j = n - 1; i < n; j = i++) {
    const Pt2& a = poly[j];
    const Pt2& b = poly[i];
    const double abx = b.x - a.x, aby = b.y - a.y;
    const double len = std::hypot(abx, aby);
    if (len > 0.0) {
      const double t = ((q.x - a.x) * abx + (q.y - a.y) * aby) / (len * len);
      const double tc = t < 0.0 ? 0.0 : (t > 1.0 ? 1.0 : t);
      if (std::hypot(q.x - (a.x + tc * abx), q.y - (a.y + tc * aby)) <= 1e-9) return 0;
    }
    if ((a.y > q.y) != (b.y > q.y)) {
      const double xc = a.x + (q.y - a.y) * abx / aby;
      if (q.x < xc) inside = !inside;
    }
  }
  return inside ? 1 : -1;
}
struct SlabNet {
  bool ok = false;
  double gross_area = 0, holes_area = 0, net_area = 0, net_volume = 0, hole_edge_area = 0;
};
// A slab outline with holes: net area = outline area - sum of the hole areas, net volume = net area x thickness, hole edge area = sum of the hole
// perimeters x thickness. Refused for an outline or hole with fewer than 3 vertices or no area, a hole vertex outside the outline, a thickness that is
// not positive, or a net area that is not positive. Winding of the polygons does not matter.
inline SlabNet SlabWithHoles(const std::vector<Pt2>& outline, const std::vector<std::vector<Pt2>>& holes, double thickness) {
  SlabNet r;
  if (outline.size() < 3 || !(thickness > 0.0)) return r;
  r.gross_area = std::fabs(SignedArea2(outline));
  if (!(r.gross_area > 0.0)) return SlabNet();
  double perimeters = 0;
  for (const std::vector<Pt2>& h : holes) {
    if (h.size() < 3) return SlabNet();
    const double a = std::fabs(SignedArea2(h));
    if (!(a > 0.0)) return SlabNet();
    for (const Pt2& v : h)
      if (PointInPolygon(outline, v) < 0) return SlabNet();
    r.holes_area += a;
    perimeters += Perimeter(h);
  }
  r.net_area = r.gross_area - r.holes_area;
  if (!(r.net_area > 0.0)) return SlabNet();
  r.net_volume = r.net_area * thickness;
  r.hole_edge_area = perimeters * thickness;
  r.ok = true;
  return r;
}

// ---- beam reference axis -------------------------------------------------------------------------------------------------------
struct BeamSectionPlacement {
  bool ok = false;
  double axis_z = 0, centre_dx = 0, centre_z = 0, top_z = 0, bottom_z = 0;
};
// The nine reference points of a rectangular section are numbered row by row from the top left: 0 1 2 / 3 4 5 / 6 7 8 (top, middle, bottom rows; left,
// centre, right columns). The axis runs through the chosen point at the story elevation plus the vertical offset; centre_dx is the horizontal offset of
// the section centre from the axis (positive to the right).
inline BeamSectionPlacement BeamAxisPlacement(double width, double height, int ref_point, double story_elevation, double offset) {
  BeamSectionPlacement r;
  if (!(width > 0.0) || !(height > 0.0) || ref_point < 0 || ref_point > 8) return r;
  const double px = (ref_point % 3 - 1) * width / 2.0;
  const double pz = (1 - ref_point / 3) * height / 2.0;
  r.axis_z = story_elevation + offset;
  r.centre_dx = -px;
  r.centre_z = r.axis_z - pz;
  r.top_z = r.centre_z + height / 2.0;
  r.bottom_z = r.centre_z - height / 2.0;
  r.ok = true;
  return r;
}

// ---- wall footprint and openings --------------------------------------------------------------------------------------------
enum class WallLine { Outside, Centre, Inside };
struct WallFootprint {
  bool ok = false;
  double length = 0, area = 0;
  Pt2 corner[4];  // start on the reference side first: start of the left face, end of the left face, end of the right face, start of the right face
};
// A straight wall of thickness t drawn from a to b. The outside face is on the left of the drawing direction and the inside face on the right; the
// reference line is the outside face, the centre or the inside face. Refused for a zero length or a thickness that is not positive.
inline WallFootprint WallFootprintFromLine(Pt2 a, Pt2 b, double thickness, WallLine line) {
  WallFootprint w;
  const double dx = b.x - a.x, dy = b.y - a.y, len = std::hypot(dx, dy);
  if (!(len > 0.0) || !(thickness > 0.0)) return w;
  const double nx = -dy / len, ny = dx / len;  // left normal
  double left = 0;                             // distance of the left (outside) face from the reference line
  if (line == WallLine::Outside) left = 0;
  else if (line == WallLine::Centre) left = thickness / 2.0;
  else left = thickness;
  const double right = left - thickness;  // distance of the right (inside) face, negative when on the right
  w.corner[0] = Pt2{a.x + nx * left, a.y + ny * left};
  w.corner[1] = Pt2{b.x + nx * left, b.y + ny * left};
  w.corner[2] = Pt2{b.x + nx * right, b.y + ny * right};
  w.corner[3] = Pt2{a.x + nx * right, a.y + ny * right};
  w.length = len;
  w.area = len * thickness;
  w.ok = true;
  return w;
}

struct OpeningRect {
  double x0 = 0, y0 = 0, x1 = 0, y1 = 0;  // along the wall and up from its base
};
struct WallNet {
  bool ok = false;
  double gross_area = 0, opening_area = 0, net_area = 0;
};
// Gross face area length x height minus rectangular openings. An opening must have positive width and height, lie inside the wall face (touching its
// edges is fine) and not overlap another opening in an area (touching is fine); otherwise the whole call is refused.
inline WallNet WallFaceNet(double length, double height, const std::vector<OpeningRect>& openings) {
  WallNet r;
  if (!(length > 0.0) || !(height > 0.0)) return r;
  r.gross_area = length * height;
  for (std::size_t i = 0; i < openings.size(); ++i) {
    const OpeningRect& o = openings[i];
    if (!(o.x1 > o.x0) || !(o.y1 > o.y0)) return WallNet();
    if (o.x0 < 0.0 || o.y0 < 0.0 || o.x1 > length || o.y1 > height) return WallNet();
    for (std::size_t j = 0; j < i; ++j) {
      const OpeningRect& p = openings[j];
      if (o.x0 < p.x1 && p.x0 < o.x1 && o.y0 < p.y1 && p.y0 < o.y1) return WallNet();
    }
    r.opening_area += (o.x1 - o.x0) * (o.y1 - o.y0);
  }
  r.net_area = r.gross_area - r.opening_area;
  r.ok = true;
  return r;
}

// A wall hosted on another straight wall: its ends sit at distances u0 and u1 along the host from the host start and at a non-negative offset from the
// host's reference line towards the left. The world positions follow any rigid move of the host.
struct HostedEnds {
  bool ok = false;
  Pt2 start, end;
};
inline HostedEnds HostedWallEnds(Pt2 host_a, Pt2 host_b, double u0, double u1, double offset) {
  HostedEnds r;
  const double dx = host_b.x - host_a.x, dy = host_b.y - host_a.y, len = std::hypot(dx, dy);
  if (!(len > 0.0) || !(offset >= 0.0) || u0 < 0.0 || u1 < 0.0 || u0 > len || u1 > len || u0 == u1) return r;
  const double ux = dx / len, uy = dy / len;
  r.start = Pt2{host_a.x + ux * u0 - uy * offset, host_a.y + uy * u0 + ux * offset};
  r.end = Pt2{host_a.x + ux * u1 - uy * offset, host_a.y + uy * u1 + ux * offset};
  r.ok = true;
  return r;
}

// ---- winders -----------------------------------------------------------------------------------------------------------------
struct WinderDivision {
  bool ok = false;
  std::vector<double> angles_deg;  // n + 1 dividing lines from 0 to the turning angle
  std::vector<double> goings;      // n lengths measured along the straight edge x = distance
};
// A turning of `turn_deg` (0 to 90, exclusive) about a pivot at the origin, divided into n steps by lines from the pivot; the straight edge lies at
// distance D from the pivot, perpendicular to the first dividing line (the line at angle 0). Each going is the length the neighbouring dividing lines
// cut from the edge. Equal angles: the lines are turn/n apart. Equal goings: the cuts are equal, so line i is at atan(i tan(turn) / n).
inline WinderDivision DivideWinder(double turn_deg, int steps, double distance, bool equal_goings) {
  WinderDivision w;
  if (!(turn_deg > 0.0) || !(turn_deg < 90.0) || steps < 1 || !(distance > 0.0)) return w;
  const double turn = turn_deg * kBimAttributePi / 180.0;
  std::vector<double> y;
  for (int i = 0; i <= steps; ++i) {
    double ang = 0;
    if (i == steps) ang = turn;
    else if (equal_goings) ang = std::atan(i * std::tan(turn) / steps);
    else ang = turn * i / steps;
    w.angles_deg.push_back(ang * 180.0 / kBimAttributePi);
    y.push_back(distance * std::tan(ang));
  }
  for (int i = 0; i < steps; ++i) w.goings.push_back(y[static_cast<std::size_t>(i + 1)] - y[static_cast<std::size_t>(i)]);
  w.ok = true;
  return w;
}

// ---- box stretch and skew ----------------------------------------------------------------------------------------------------------
struct Box2 {
  double x0 = 0, y0 = 0, x1 = 0, y1 = 0;
};
enum class BoxSide { Left, Right, Bottom, Top };
// Dragging one face of a box by `delta` outward (negative inward): the opposite face stays, or with `from_centre` moves by the same amount the other
// way. Refused (ok false, box unchanged) for a box without size or when the result would not keep a positive size.
inline bool StretchBox(Box2* box, BoxSide side, double delta, bool from_centre) {
  if (!(box->x1 > box->x0) || !(box->y1 > box->y0)) return false;
  Box2 b = *box;
  switch (side) {
    case BoxSide::Left: b.x0 -= delta; if (from_centre) b.x1 += delta; break;
    case BoxSide::Right: b.x1 += delta; if (from_centre) b.x0 -= delta; break;
    case BoxSide::Bottom: b.y0 -= delta; if (from_centre) b.y1 += delta; break;
    case BoxSide::Top: b.y1 += delta; if (from_centre) b.y0 -= delta; break;
  }
  if (!(b.x1 > b.x0) || !(b.y1 > b.y0)) return false;
  *box = b;
  return true;
}
// Dragging one edge of the box by `delta` along itself (to the right for the top and bottom edges, up for the left and right edges) shears the content:
// points on the dragged edge move by delta, points on the opposite edge stay, others move in proportion to their distance from the opposite edge.
inline bool SkewPoint(const Box2& box, BoxSide side, double delta, Pt2* p) {
  if (!(box.x1 > box.x0) || !(box.y1 > box.y0)) return false;
  const double w = box.x1 - box.x0, h = box.y1 - box.y0;
  switch (side) {
    case BoxSide::Top: p->x += delta * (p->y - box.y0) / h; break;
    case BoxSide::Bottom: p->x += delta * (box.y1 - p->y) / h; break;
    case BoxSide::Right: p->y += delta * (p->x - box.x0) / w; break;
    case BoxSide::Left: p->y += delta * (box.x1 - p->x) / w; break;
  }
  return true;
}

// ---- grid labels -----------------------------------------------------------------------------------------------------------------
// The label after `last`: a label that ends in digits counts that number up by one and keeps its width ("A-09" -> "A-10", "99" -> "100", "007" ->
// "008"); a label of capital letters only counts like a spreadsheet column ("Z" -> "AA", "AZ" -> "BA", "ZZ" -> "AAA"), lower case likewise; an empty
// label gives "1". Any other label gives an empty string.
inline std::string NextGridLabel(const std::string& last) {
  if (last.empty()) return "1";
  std::size_t d = last.size();
  while (d > 0 && last[d - 1] >= '0' && last[d - 1] <= '9') --d;
  if (d < last.size()) {
    std::string digits = last.substr(d);
    int i = static_cast<int>(digits.size()) - 1;
    while (i >= 0) {
      if (digits[static_cast<std::size_t>(i)] == '9') {
        digits[static_cast<std::size_t>(i)] = '0';
        --i;
      } else {
        ++digits[static_cast<std::size_t>(i)];
        break;
      }
    }
    if (i < 0) digits = "1" + digits;
    return last.substr(0, d) + digits;
  }
  bool upper = true, lower = true;
  for (char c : last) {
    if (c < 'A' || c > 'Z') upper = false;
    if (c < 'a' || c > 'z') lower = false;
  }
  if (!upper && !lower) return std::string();
  const char base = upper ? 'A' : 'a';
  std::string s = last;
  int i = static_cast<int>(s.size()) - 1;
  while (i >= 0) {
    if (s[static_cast<std::size_t>(i)] == base + 25) {
      s[static_cast<std::size_t>(i)] = base;
      --i;
    } else {
      ++s[static_cast<std::size_t>(i)];
      break;
    }
  }
  if (i < 0) s = std::string(1, base) + s;
  return s;
}

// ---- IFC GlobalId codec ------------------------------------------------------------------------------------------------------------
inline const char* IfcGuidAlphabet() { return "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz_$"; }
// 128 bits read as one big-endian number are written as 22 characters of the alphabet: the first carries the top 2 bits, each of the other 21 carries 6.
inline std::string IfcGuidEncode(const std::array<std::uint8_t, 16>& bytes) {
  std::string s(22, '0');
  for (int k = 0; k < 22; ++k) {
    int bits = k == 0 ? 2 : 6;
    int first = k == 0 ? 0 : 2 + 6 * (k - 1);
    int v = 0;
    for (int b = 0; b < bits; ++b) {
      const int pos = first + b;
      const int bit = (bytes[static_cast<std::size_t>(pos / 8)] >> (7 - pos % 8)) & 1;
      v = v * 2 + bit;
    }
    s[static_cast<std::size_t>(k)] = IfcGuidAlphabet()[v];
  }
  return s;
}
// False for a text that is not 22 characters of the alphabet or whose first character is above '3'.
inline bool IfcGuidDecode(const std::string& text, std::array<std::uint8_t, 16>* out) {
  if (text.size() != 22) return false;
  std::array<std::uint8_t, 16> b{};
  const std::string alpha = IfcGuidAlphabet();
  for (int k = 0; k < 22; ++k) {
    const std::size_t v = alpha.find(text[static_cast<std::size_t>(k)]);
    if (v == std::string::npos || (k == 0 && v > 3)) return false;
    const int bits = k == 0 ? 2 : 6;
    const int first = k == 0 ? 0 : 2 + 6 * (k - 1);
    for (int i = 0; i < bits; ++i) {
      const int pos = first + i;
      if ((v >> (bits - 1 - i)) & 1) b[static_cast<std::size_t>(pos / 8)] = static_cast<std::uint8_t>(b[static_cast<std::size_t>(pos / 8)] | (1 << (7 - pos % 8)));
    }
  }
  *out = b;
  return true;
}
// A text of the form 8-4-4-4-12 hexadecimal digits (either case) as the 16 bytes in reading order; false otherwise.
inline bool UuidTextToBytes(const std::string& text, std::array<std::uint8_t, 16>* out) {
  if (text.size() != 36) return false;
  std::array<std::uint8_t, 16> b{};
  int nib = 0;
  for (std::size_t i = 0; i < text.size(); ++i) {
    const char c = text[i];
    if (i == 8 || i == 13 || i == 18 || i == 23) {
      if (c != '-') return false;
      continue;
    }
    int v = 0;
    if (c >= '0' && c <= '9') v = c - '0';
    else if (c >= 'a' && c <= 'f') v = c - 'a' + 10;
    else if (c >= 'A' && c <= 'F') v = c - 'A' + 10;
    else return false;
    b[static_cast<std::size_t>(nib / 2)] = static_cast<std::uint8_t>(b[static_cast<std::size_t>(nib / 2)] | (nib % 2 == 0 ? v << 4 : v));
    ++nib;
  }
  *out = b;
  return true;
}
// A valid GlobalId text: 22 characters of the alphabet, the first at most '3'.
inline bool IfcGuidIsWellFormed(const std::string& text) {
  std::array<std::uint8_t, 16> b;
  return IfcGuidDecode(text, &b);
}

// ---- IFC class by schema ----------------------------------------------------------------------------------------------------------------
enum class IfcSchemaId { Ifc2x3, Ifc4, Ifc4x3 };
// The IFC entity a zone or a morph is written as. A zone or a morph classified as a spatial zone becomes IfcSpatialZone in IFC4 and IFC4x3, where that
// entity exists; IFC2x3 has no such entity, so a zone stays IfcSpace and a morph IfcBuildingElementProxy. Unclassified: zone IfcSpace, morph
// IfcBuildingElementProxy.
inline std::string IfcClassForZoneOrMorph(bool is_zone, bool classified_spatial_zone, IfcSchemaId schema) {
  if (classified_spatial_zone && schema != IfcSchemaId::Ifc2x3) return "IfcSpatialZone";
  return is_zone ? "IfcSpace" : "IfcBuildingElementProxy";
}
// True when the schema defines the entity (a few classes of the model: IfcSpace and IfcWall in all three; IfcSpatialZone from IFC4; IfcBuildingElement
// up to IFC4 and IfcBuiltElement from IFC4x3).
inline bool IfcEntityInSchema(const std::string& entity, IfcSchemaId schema) {
  if (entity == "IfcSpace" || entity == "IfcWall" || entity == "IfcSlab" || entity == "IfcBuildingElementProxy") return true;
  if (entity == "IfcSpatialZone") return schema != IfcSchemaId::Ifc2x3;
  if (entity == "IfcBuildingElement") return schema != IfcSchemaId::Ifc4x3;
  if (entity == "IfcBuiltElement") return schema == IfcSchemaId::Ifc4x3;
  return false;
}

// ---- OBJ import and export --------------------------------------------------------------------------------------------------------------
struct Vec3 {
  double x = 0, y = 0, z = 0;
};
// Metres per file unit for mm, cm, m, in, ft; 0 for an unknown unit.
inline double ObjUnitMetres(const std::string& unit) {
  if (unit == "mm") return 0.001;
  if (unit == "cm") return 0.01;
  if (unit == "m") return 1.0;
  if (unit == "in") return 0.0254;
  if (unit == "ft") return 0.3048;
  return 0.0;
}
// A file point to the model (metres, z up). A y-up file maps (x, y, z) to (x, -z, y); a z-up file keeps the axes.
inline bool ObjToModel(Vec3 p, const std::string& unit, bool y_up, Vec3* out) {
  const double s = ObjUnitMetres(unit);
  if (!(s > 0.0)) return false;
  *out = y_up ? Vec3{p.x * s, -p.z * s, p.y * s} : Vec3{p.x * s, p.y * s, p.z * s};
  return true;
}
// The inverse: a model point (metres, z up) to the file's unit and up axis, (X, Y, Z) -> (X, Z, -Y) for a y-up file.
inline bool ModelToObj(Vec3 p, const std::string& unit, bool y_up, Vec3* out) {
  const double s = ObjUnitMetres(unit);
  if (!(s > 0.0)) return false;
  *out = y_up ? Vec3{p.x / s, p.z / s, -p.y / s} : Vec3{p.x / s, p.y / s, p.z / s};
  return true;
}

}  // namespace dino8::kernel::bimattribute
