// SQ8 interop squad: IFC4 base quantity sets written by dino8::kernel::WriteIfc4.
//
// Rows: D8-REVIT-CENSUS-2391    (export base quantities)        -> Sq8InteropIfcBaseQuantityValues
//       D8-ARCHICAD-CENSUS-0269 (base quantities export, sets)  -> Sq8InteropIfcQuantitySetStructure
//
// ORACLE. The public IFC4 schema (ISO 16739-1) and the ISO 10303-21 (STEP physical file) syntax. IfcElementQuantity(GlobalId, OwnerHistory,
// Name, Description, MethodOfMeasurement, Quantities) is attached to an element by IfcRelDefinesByProperties(GlobalId, OwnerHistory, Name,
// Description, RelatedObjects, RelatingPropertyDefinition); IfcQuantityLength / Area / Volume(Name, Description, Unit, Value, Formula).
// The standard base quantity sets are named Qto_WallBaseQuantities, Qto_SlabBaseQuantities, Qto_ColumnBaseQuantities and
// Qto_BeamBaseQuantities. The values are closed forms of the extrusion dimensions (derived in comments below), not read from the writer.
// The output text is taken apart by the small STEP scanner in this file (entity lines `#id=NAME(args);`, top-level argument splitting
// that respects nested parentheses and quoted strings), written for this test and sharing nothing with src/ifc_writer.cpp.
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "dino8/kernel/ifc_writer.h"
#include "test_registry.h"

namespace {

using dino8::kernel::IfcElementKind;
using dino8::kernel::IfcElementSpec;
using dino8::kernel::IfcModelSpec;
using dino8::kernel::IfcQuantity;
using dino8::kernel::IfcQuantityKind;
using dino8::kernel::IfcStoreySpec;
using dino8::kernel::WriteIfc4;

struct Entity {
  int id = 0;
  std::string name;
  std::vector<std::string> args;
};

// Splits `s` at top-level commas (not inside parentheses or single-quoted strings; '' inside a string is an escaped quote).
std::vector<std::string> SplitArgs(const std::string& s) {
  std::vector<std::string> out;
  std::string cur;
  int depth = 0;
  bool in_str = false;
  for (size_t i = 0; i < s.size(); ++i) {
    const char c = s[i];
    if (in_str) {
      cur.push_back(c);
      if (c == '\'') {
        if (i + 1 < s.size() && s[i + 1] == '\'') { cur.push_back('\''); ++i; }
        else in_str = false;
      }
      continue;
    }
    if (c == '\'') { in_str = true; cur.push_back(c); continue; }
    if (c == '(') ++depth;
    if (c == ')') --depth;
    if (c == ',' && depth == 0) { out.push_back(cur); cur.clear(); continue; }
    cur.push_back(c);
  }
  out.push_back(cur);
  return out;
}

std::map<int, Entity> ParseStep(const std::string& text, bool& ok) {
  std::map<int, Entity> ents;
  ok = text.compare(0, 13, "ISO-10303-21;") == 0;
  const size_t data = text.find("\nDATA;\n");
  const size_t endsec = text.find("ENDSEC;\nEND-ISO-10303-21;");
  if (data == std::string::npos || endsec == std::string::npos || endsec < data) { ok = false; return ents; }
  size_t pos = data + 7;
  while (pos < endsec) {
    const size_t eol = text.find('\n', pos);
    const std::string line = text.substr(pos, eol - pos);
    pos = eol + 1;
    if (line.empty()) continue;
    if (line[0] != '#' || line.back() != ';') { ok = false; continue; }
    const size_t eq = line.find('=');
    const size_t lp = line.find('(', eq);
    if (eq == std::string::npos || lp == std::string::npos || line[line.size() - 2] != ')') { ok = false; continue; }
    Entity e;
    e.id = std::atoi(line.substr(1, eq - 1).c_str());
    e.name = line.substr(eq + 1, lp - eq - 1);
    e.args = SplitArgs(line.substr(lp + 1, line.size() - 2 - lp - 1));
    ents[e.id] = e;
  }
  return ents;
}

int RefId(const std::string& s) { return s.size() > 1 && s[0] == '#' ? std::atoi(s.c_str() + 1) : -1; }

std::vector<int> RefList(const std::string& s) {
  std::vector<int> out;
  if (s.size() < 2 || s.front() != '(' || s.back() != ')') return out;
  for (const std::string& a : SplitArgs(s.substr(1, s.size() - 2))) out.push_back(RefId(a));
  return out;
}

std::string Unquote(const std::string& s) { return s.size() >= 2 && s.front() == '\'' && s.back() == '\'' ? s.substr(1, s.size() - 2) : s; }

bool Near(double a, double b, double rel = 1e-9) { return std::fabs(a - b) <= rel * std::max(1.0, std::fabs(b)); }

struct QSet {
  bool found = false;
  std::string name;
  std::vector<std::string> qnames;
  std::vector<std::string> qkinds;
  std::vector<double> qvalues;
  int rel_count = 0;  // IfcRelDefinesByProperties relating this element to a quantity set
};

// The quantity set attached to element entity `el_id`.
QSet QuantitySetOf(const std::map<int, Entity>& ents, int el_id) {
  QSet r;
  for (const auto& kv : ents) {
    const Entity& rel = kv.second;
    if (rel.name != "IFCRELDEFINESBYPROPERTIES" || rel.args.size() != 6) continue;
    const std::vector<int> related = RefList(rel.args[4]);
    if (related.size() != 1 || related[0] != el_id) continue;
    const auto def = ents.find(RefId(rel.args[5]));
    if (def == ents.end() || def->second.name != "IFCELEMENTQUANTITY" || def->second.args.size() != 6) continue;
    ++r.rel_count;
    r.found = true;
    r.name = Unquote(def->second.args[2]);
    for (int qid : RefList(def->second.args[5])) {
      const auto q = ents.find(qid);
      if (q == ents.end() || q->second.args.size() != 5) { r.found = false; continue; }
      r.qkinds.push_back(q->second.name);
      r.qnames.push_back(Unquote(q->second.args[0]));
      r.qvalues.push_back(std::strtod(q->second.args[3].c_str(), nullptr));
    }
  }
  return r;
}

IfcElementSpec Element(IfcElementKind kind, const std::string& name, double x, double y, double depth) {
  IfcElementSpec e;
  e.kind = kind;
  e.name = name;
  e.x_dim = x;
  e.y_dim = y;
  e.depth = depth;
  return e;
}

int FindElement(const std::map<int, Entity>& ents, const std::string& entity, const std::string& name) {
  for (const auto& kv : ents)
    if (kv.second.name == entity && kv.second.args.size() >= 3 && Unquote(kv.second.args[2]) == name) return kv.first;
  return -1;
}

// Wall 5 x 0.2, height 3:    Length 5, Width 0.2, Height 3, GrossFootprintArea 5*0.2 = 1, GrossSideArea 5*3 = 15, GrossVolume 5*0.2*3 = 3
// Slab 6 x 4, thickness 0.25: Depth 0.25, Perimeter 2*(6+4) = 20, GrossArea 24, GrossVolume 24*0.25 = 6
// Column 0.4 x 0.3, height 3: Length 3, CrossSectionArea 0.12, GrossVolume 0.12*3 = 0.36
// Beam 0.2 x 0.5, length 6:   Length 6, CrossSectionArea 0.1, GrossVolume 0.1*6 = 0.6
struct Expect {
  IfcElementKind kind;
  const char* entity;
  const char* name;
  const char* qto;
  std::vector<const char*> qnames;
  std::vector<const char*> qkinds;
  std::vector<double> values;
  double x, y, depth;
};
const std::vector<Expect>& Expected() {
  static const std::vector<Expect> e = {
      {IfcElementKind::Wall, "IFCWALL", "W1", "Qto_WallBaseQuantities",
       {"Length", "Width", "Height", "GrossFootprintArea", "GrossSideArea", "GrossVolume"},
       {"IFCQUANTITYLENGTH", "IFCQUANTITYLENGTH", "IFCQUANTITYLENGTH", "IFCQUANTITYAREA", "IFCQUANTITYAREA", "IFCQUANTITYVOLUME"},
       {5, 0.2, 3, 1.0, 15, 3.0}, 5, 0.2, 3},
      {IfcElementKind::Slab, "IFCSLAB", "S1", "Qto_SlabBaseQuantities",
       {"Depth", "Perimeter", "GrossArea", "GrossVolume"},
       {"IFCQUANTITYLENGTH", "IFCQUANTITYLENGTH", "IFCQUANTITYAREA", "IFCQUANTITYVOLUME"},
       {0.25, 20, 24, 6}, 6, 4, 0.25},
      {IfcElementKind::Column, "IFCCOLUMN", "C1", "Qto_ColumnBaseQuantities",
       {"Length", "CrossSectionArea", "GrossVolume"},
       {"IFCQUANTITYLENGTH", "IFCQUANTITYAREA", "IFCQUANTITYVOLUME"},
       {3, 0.12, 0.36}, 0.4, 0.3, 3},
      {IfcElementKind::Beam, "IFCBEAM", "B1", "Qto_BeamBaseQuantities",
       {"Length", "CrossSectionArea", "GrossVolume"},
       {"IFCQUANTITYLENGTH", "IFCQUANTITYAREA", "IFCQUANTITYVOLUME"},
       {6, 0.1, 0.6}, 0.2, 0.5, 6},
  };
  return e;
}

IfcModelSpec FourElementModel() {
  IfcModelSpec m;
  IfcStoreySpec st;
  st.name = "Level 1";
  for (const Expect& e : Expected()) st.elements.push_back(Element(e.kind, e.name, e.x, e.y, e.depth));
  m.storeys.push_back(st);
  return m;
}

D8_EXTRA_TEST(Sq8InteropIfcBaseQuantityValues) {
  bool ok = false;
  const std::map<int, Entity> ents = ParseStep(WriteIfc4(FourElementModel()), ok);
  d8test::Check(ok && !ents.empty(), "the output is a STEP physical file: ISO-10303-21 header, DATA section, one `#id=NAME(args);` per line");
  for (const Expect& e : Expected()) {
    const std::string tag = std::string(e.entity) + " ";
    const int id = FindElement(ents, e.entity, e.name);
    d8test::Check(id > 0, (tag + "the element entity is written").c_str());
    if (id <= 0) continue;
    const QSet q = QuantitySetOf(ents, id);
    d8test::Check(q.found && q.rel_count == 1, (tag + "exactly one quantity set is attached to the element through IfcRelDefinesByProperties").c_str());
    d8test::Check(q.name == e.qto, (tag + "the set is named " + e.qto).c_str());
    bool names = q.qnames.size() == e.qnames.size(), kinds = q.qkinds.size() == e.qkinds.size();
    for (size_t i = 0; names && i < e.qnames.size(); ++i) names = q.qnames[i] == e.qnames[i];
    for (size_t i = 0; kinds && i < e.qkinds.size(); ++i) kinds = q.qkinds[i] == e.qkinds[i];
    d8test::Check(names, (tag + "the quantities are named " + e.qnames.front() + " ... " + e.qnames.back() + ", in the standard order").c_str());
    d8test::Check(kinds, (tag + "each quantity is an IfcQuantityLength / Area / Volume as its dimension requires").c_str());
    bool vals = q.qvalues.size() == e.values.size();
    for (size_t i = 0; vals && i < e.values.size(); ++i) vals = Near(q.qvalues[i], e.values[i]);
    d8test::Check(vals, (tag + "the values are the closed forms of the dimensions (see the table in the test source)").c_str());
  }
  // negative control: swapping the footprint of the wall (0.2 x 5 instead of 5 x 0.2) changes Length and Width and keeps the areas that are symmetric
  {
    IfcModelSpec m;
    IfcStoreySpec st;
    st.name = "L";
    st.elements.push_back(Element(IfcElementKind::Wall, "W2", 0.2, 5, 3));
    m.storeys.push_back(st);
    bool ok2 = false;
    const std::map<int, Entity> e2 = ParseStep(WriteIfc4(m), ok2);
    const QSet q = QuantitySetOf(e2, FindElement(e2, "IFCWALL", "W2"));
    d8test::Check(ok2 && q.qvalues.size() == 6 && Near(q.qvalues[0], 0.2) && Near(q.qvalues[1], 5) && Near(q.qvalues[2], 3) && Near(q.qvalues[3], 1.0) && Near(q.qvalues[4], 0.6) && Near(q.qvalues[5], 3.0),
                  "a 0.2 x 5 wall: Length 0.2, Width 5, Height 3, footprint 1, side area 0.2*3 = 0.6, volume 3 (the values follow the dimensions, not fixed numbers)");
  }
  // extra quantities are appended after the base ones, in the caller's order and kind
  {
    IfcModelSpec m = FourElementModel();
    IfcQuantity extra1{IfcQuantityKind::Length, "NetLength", 4.5}, extra2{IfcQuantityKind::Volume, "NetVolume", 2.75};
    m.storeys[0].elements[0].extra_quantities = {extra1, extra2};
    bool ok3 = false;
    const std::map<int, Entity> e3 = ParseStep(WriteIfc4(m), ok3);
    const QSet q = QuantitySetOf(e3, FindElement(e3, "IFCWALL", "W1"));
    d8test::Check(ok3 && q.qnames.size() == 8 && q.qnames[6] == "NetLength" && q.qnames[7] == "NetVolume" && q.qkinds[6] == "IFCQUANTITYLENGTH" && q.qkinds[7] == "IFCQUANTITYVOLUME" &&
                      Near(q.qvalues[6], 4.5) && Near(q.qvalues[7], 2.75) && Near(q.qvalues[5], 3.0),
                  "two extra quantities follow the six base ones: NetLength 4.5 (length) and NetVolume 2.75 (volume)");
    const QSet other = QuantitySetOf(e3, FindElement(e3, "IFCSLAB", "S1"));
    d8test::Check(other.qnames.size() == 4, "the extras belong to the wall only: the slab still has its 4 base quantities");
  }
  // units: the quantities are SI, so the unit assignment names metre, square metre and cubic metre
  {
    std::set<std::string> si;
    for (const auto& kv : ents)
      if (kv.second.name == "IFCSIUNIT" && kv.second.args.size() == 4) si.insert(kv.second.args[1] + ":" + kv.second.args[3]);
    d8test::Check(si.count(".LENGTHUNIT.:.METRE.") && si.count(".AREAUNIT.:.SQUARE_METRE.") && si.count(".VOLUMEUNIT.:.CUBIC_METRE."),
                  "IFCUNITASSIGNMENT carries LENGTHUNIT METRE, AREAUNIT SQUARE_METRE and VOLUMEUNIT CUBIC_METRE, the units the values are in");
  }
}

D8_EXTRA_TEST(Sq8InteropIfcQuantitySetStructure) {
  // Two walls with different sizes and the four kinds in two storeys: every element gets its own quantity set with its own GUID, the relation
  // names exactly that element, and the entity ids it refers to all exist.
  IfcModelSpec m;
  IfcStoreySpec a, b;
  a.name = "Ground";
  b.name = "First";
  b.elevation = 3.0;
  a.elements.push_back(Element(IfcElementKind::Wall, "WallA", 5, 0.2, 3));
  a.elements.push_back(Element(IfcElementKind::Wall, "WallB", 2, 0.3, 2.5));
  a.elements.push_back(Element(IfcElementKind::Column, "Col", 0.4, 0.3, 3));
  b.elements.push_back(Element(IfcElementKind::Slab, "Slab", 6, 4, 0.25));
  b.elements.push_back(Element(IfcElementKind::Beam, "Beam", 0.2, 0.5, 6));
  m.storeys = {a, b};
  const std::string text = WriteIfc4(m);
  bool ok = false;
  const std::map<int, Entity> ents = ParseStep(text, ok);
  d8test::Check(ok, "the file parses as STEP");
  // referential integrity: every #n an argument names is defined
  bool refs = true;
  for (const auto& kv : ents) {
    for (const std::string& arg : kv.second.args) {
      // drop quoted strings (a '#' inside a name is text), then every remaining #n is a reference
      std::string bare;
      bool in_str = false;
      for (size_t i = 0; i < arg.size(); ++i) {
        if (arg[i] == '\'') {
          if (in_str && i + 1 < arg.size() && arg[i + 1] == '\'') { ++i; continue; }
          in_str = !in_str;
          continue;
        }
        if (!in_str) bare.push_back(arg[i]);
      }
      for (size_t i = 0; i < bare.size(); ++i)
        if (bare[i] == '#') refs = refs && ents.count(std::atoi(bare.c_str() + i + 1)) == 1;
    }
  }
  d8test::Check(refs, "every #id an entity refers to is defined in the file");
  const char* names[5] = {"WallA", "WallB", "Col", "Slab", "Beam"};
  const char* ents_name[5] = {"IFCWALL", "IFCWALL", "IFCCOLUMN", "IFCSLAB", "IFCBEAM"};
  const char* qto[5] = {"Qto_WallBaseQuantities", "Qto_WallBaseQuantities", "Qto_ColumnBaseQuantities", "Qto_SlabBaseQuantities", "Qto_BeamBaseQuantities"};
  const double first_value[5] = {5, 2, 3, 0.25, 6};   // Length / Length / Length / Depth / Length
  const double volume[5] = {3.0, 1.5, 0.36, 6.0, 0.6};  // 5*0.2*3, 2*0.3*2.5, 0.12*3, 24*0.25, 0.1*6
  std::set<std::string> guids;
  std::set<int> qsets;
  for (int i = 0; i < 5; ++i) {
    const std::string tag = std::string(names[i]) + ": ";
    const int id = FindElement(ents, ents_name[i], names[i]);
    d8test::Check(id > 0, (tag + "written as " + ents_name[i]).c_str());
    if (id <= 0) continue;
    const QSet q = QuantitySetOf(ents, id);
    d8test::Check(q.found && q.rel_count == 1 && q.name == qto[i], (tag + "one quantity set, named " + qto[i]).c_str());
    d8test::Check(!q.qvalues.empty() && Near(q.qvalues.front(), first_value[i]) && Near(q.qvalues.back(), volume[i]),
                  (tag + "its own first quantity and GrossVolume (not another element's)").c_str());
    // the set is a distinct entity per element and carries a valid 22-character IfcGloballyUniqueId
    for (const auto& kv : ents) {
      if (kv.second.name != "IFCRELDEFINESBYPROPERTIES") continue;
      const std::vector<int> rel = RefList(kv.second.args[4]);
      if (rel.size() == 1 && rel[0] == id) {
        const int def = RefId(kv.second.args[5]);
        d8test::Check(qsets.insert(def).second, (tag + "the quantity set entity is not shared with another element").c_str());
        const std::string g = Unquote(ents.at(def).args[0]);
        bool alpha = g.size() == 22 && (std::string("0123").find(g[0]) != std::string::npos);
        for (char c : g) alpha = alpha && (std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '$');
        d8test::Check(alpha && guids.insert(g).second, (tag + "its GlobalId is 22 IFC base-64 characters (first character 0-3) and unique").c_str());
      }
    }
  }
  // the element is in the storey it was given for: IfcRelContainedInSpatialStructure lists WallA, WallB, Col in "Ground" and Slab, Beam in "First"
  {
    std::map<std::string, std::set<std::string>> contained;
    for (const auto& kv : ents) {
      if (kv.second.name != "IFCRELCONTAINEDINSPATIALSTRUCTURE" || kv.second.args.size() != 6) continue;
      const std::string storey = Unquote(ents.at(RefId(kv.second.args[5])).args[2]);
      for (int el : RefList(kv.second.args[4])) contained[storey].insert(Unquote(ents.at(el).args[2]));
    }
    d8test::Check(contained["Ground"] == std::set<std::string>({"WallA", "WallB", "Col"}) && contained["First"] == std::set<std::string>({"Slab", "Beam"}),
                  "the elements, and with them their quantity sets, sit in the storeys they were given for");
  }
  // an element with no quantity (a model with no elements) writes no IfcElementQuantity at all
  {
    IfcModelSpec empty;
    empty.storeys.push_back(IfcStoreySpec());
    bool ok2 = false;
    const std::map<int, Entity> e2 = ParseStep(WriteIfc4(empty), ok2);
    int n = 0;
    for (const auto& kv : e2) n += kv.second.name == "IFCELEMENTQUANTITY";
    d8test::Check(ok2 && n == 0, "a storey without elements writes no quantity set (negative control)");
  }
  // determinism: the same model writes the same bytes
  d8test::Check(WriteIfc4(m) == text, "the same model writes the same bytes (GlobalIds are derived, not random)");
}

}  // namespace
