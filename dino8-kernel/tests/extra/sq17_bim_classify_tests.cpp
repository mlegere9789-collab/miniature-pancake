// D8-ARCHICAD-TOOLBOX-0021 (narrowed): elements are classified as load-bearing or not and as exterior or interior; the values drive a search and the IFC
// properties LoadBearing and IsExternal. The IFC side is checked against the buildingSMART definition of the common property sets: Pset_WallCommon,
// Pset_SlabCommon, Pset_ColumnCommon and Pset_BeamCommon each define IsExternal and LoadBearing as IfcBoolean, and a property is the entity
// IFCPROPERTYSINGLEVALUE(Name, Description, NominalValue, Unit), so a true value is IFCPROPERTYSINGLEVALUE('LoadBearing',$,IFCBOOLEAN(.T.),$).
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "dino8/kernel/ifc_writer.h"
#include "dino8/kernel/sq17_bim_classify.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel;
using namespace dino8::kernel::sq17;

// A minimal STEP reader: entity id -> body text ("IFCWALL(...)").
std::map<int, std::string> Entities(const std::string& ifc) {
  std::map<int, std::string> m;
  size_t pos = 0;
  while (pos < ifc.size()) {
    size_t eol = ifc.find('\n', pos);
    if (eol == std::string::npos) eol = ifc.size();
    const std::string line = ifc.substr(pos, eol - pos);
    pos = eol + 1;
    if (line.empty() || line[0] != '#') continue;
    const size_t eq = line.find('=');
    if (eq == std::string::npos) continue;
    std::string body = line.substr(eq + 1);
    while (!body.empty() && (body.back() == ';' || body.back() == '\r')) body.pop_back();
    m[std::stoi(line.substr(1, eq - 1))] = body;
  }
  return m;
}
std::vector<int> Refs(const std::string& list) {  // "(#3,#4)" -> {3, 4}
  std::vector<int> r;
  for (size_t i = 0; i < list.size(); ++i)
    if (list[i] == '#') r.push_back(std::atoi(list.c_str() + i + 1));
  return r;
}
// The property sets of the element with the given name: (set name, its properties as written).
std::vector<std::pair<std::string, std::vector<std::string>>> PsetsOf(const std::map<int, std::string>& ent, const std::string& element) {
  std::vector<std::pair<std::string, std::vector<std::string>>> out;
  int el = -1;
  for (const auto& kv : ent)
    if ((kv.second.rfind("IFCWALL(", 0) == 0 || kv.second.rfind("IFCSLAB(", 0) == 0 || kv.second.rfind("IFCCOLUMN(", 0) == 0 || kv.second.rfind("IFCBEAM(", 0) == 0 || kv.second.rfind("IFCCOVERING(", 0) == 0) && kv.second.find(",'" + element + "',") != std::string::npos) el = kv.first;
  for (const auto& kv : ent) {
    if (kv.second.rfind("IFCRELDEFINESBYPROPERTIES(", 0) != 0) continue;
    const size_t open = kv.second.find(",(#");
    if (open == std::string::npos || Refs(kv.second.substr(open, kv.second.find(')', open) - open + 1)) != std::vector<int>{el}) continue;
    const size_t close = kv.second.find("),#", open);
    const int pset = std::atoi(kv.second.c_str() + close + 3);
    const std::string& ps = ent.at(pset);
    if (ps.rfind("IFCPROPERTYSET(", 0) != 0) continue;
    // name is the third attribute: IFCPROPERTYSET('guid',owner,'Name',$,(#a,#b))
    const size_t n1 = ps.find(",'", ps.find(',') + 1);
    const size_t n2 = ps.find('\'', n1 + 2);
    std::vector<std::string> props;
    for (int id : Refs(ps.substr(ps.rfind(",(")))) props.push_back(ent.at(id));
    out.push_back({ps.substr(n1 + 2, n2 - n1 - 2), props});
  }
  return out;
}
// True when no GlobalId (the first attribute of a rooted entity, 22 characters) occurs twice in the file.
bool GlobalIdsUnique(const std::map<int, std::string>& ent) {
  std::map<std::string, int> seen;
  for (const auto& kv : ent) {
    if (kv.second.rfind("IFC", 0) != 0) continue;
    const size_t a = kv.second.find("('");
    if (a == std::string::npos) continue;
    const size_t b = kv.second.find('\'', a + 2);
    if (b == std::string::npos || b - (a + 2) != 22) continue;
    if (++seen[kv.second.substr(a + 2, 22)] > 1) return false;
  }
  return !seen.empty();
}
int CountPsets(const std::map<int, std::string>& ent) {
  int n = 0;
  for (const auto& kv : ent)
    if (kv.second.rfind("IFCPROPERTYSET(", 0) == 0) ++n;
  return n;
}
IfcElementSpec El(IfcElementKind k, const std::string& name) {
  IfcElementSpec e;
  e.kind = k;
  e.name = name;
  return e;
}
const std::string T = ".T.", F = ".F.";
std::string Bool(const char* n, bool v) { return std::string("IFCPROPERTYSINGLEVALUE('") + n + "',$,IFCBOOLEAN(" + (v ? T : F) + "),$)"; }
}  // namespace

// Clauses: (1) a set value is written as an IfcBoolean property of the element's common property set, IsExternal before LoadBearing; (2) the set belongs to the kind
// (wall, slab, column, beam); (3) an unset value writes no property and an element with neither set gets no set; (4) the properties join a property set of the same
// name the element already has and replace a property of the same name; (5) a class override gets none and a note; none are written when property sets are off; (6) the
// search finds the elements with the asked values, an unclassified element never matches, filters combine with AND.
// Worked file: W1 exterior load-bearing; W2 interior non-load-bearing; S1 load-bearing only; C1 exterior only; B1 nothing; W3 exterior with an own Pset_WallCommon holding FireRating;
// W4 exterior false with an own IsExternal label; W5 exterior with class override IfcCovering (classification not written); W6 exterior, not load-bearing, with an own Pset_Custom (so it has two sets). Property sets in the file: W1, W2, S1, C1, W3, W4 and two of W6 = 8.
// Search: load-bearing true {W1, S1}; exterior true {W1, C1, W3, W5, W6}; both {W1}; exterior false {W2, W4}; load-bearing false {W2, W6}; non-load-bearing and exterior {W6}; no filter all 9.
D8_EXTRA_TEST(Sq17ClassificationDrivesSearchAndIfcBooleans) {
  IfcElementSpec w1 = El(IfcElementKind::Wall, "W1"), w2 = El(IfcElementKind::Wall, "W2"), s1 = El(IfcElementKind::Slab, "S1"), c1 = El(IfcElementKind::Column, "C1"), b1 = El(IfcElementKind::Beam, "B1");
  IfcElementSpec w3 = El(IfcElementKind::Wall, "W3"), w4 = El(IfcElementKind::Wall, "W4"), w5 = El(IfcElementKind::Wall, "W5"), w6 = El(IfcElementKind::Wall, "W6");
  w1.exterior = true;
  w1.load_bearing = true;
  w2.exterior = false;
  w2.load_bearing = false;
  s1.load_bearing = true;
  c1.exterior = true;
  w3.exterior = true;
  w3.property_sets = {{"Pset_WallCommon", {{"FireRating", "REI60", false, 0}}}};
  w4.exterior = false;
  w4.property_sets = {{"Pset_WallCommon", {{"IsExternal", "yes", false, 0}, {"Reference", "R1", false, 0}}}};
  w5.exterior = true;
  w5.ifc_class = "IfcCovering";
  w6.exterior = true;
  w6.load_bearing = false;
  w6.property_sets = {{"Pset_Custom", {{"Tag", "T6", false, 0}}}};
  IfcModelSpec m;
  IfcStoreySpec st;
  st.name = "L1";
  st.elements = {w1, w2, s1, c1, b1, w3, w4, w5, w6};
  m.storeys = {st};
  std::vector<std::string> report;
  const std::string ifc = WriteIfc4(m, &report);
  const auto ent = Entities(ifc);
  typedef std::vector<std::pair<std::string, std::vector<std::string>>> PS;
  d8test::Check(PsetsOf(ent, "W1") == PS{{"Pset_WallCommon", {Bool("IsExternal", true), Bool("LoadBearing", true)}}}, "classification IFC: an exterior load-bearing wall gets Pset_WallCommon with IsExternal and LoadBearing as IfcBoolean .T.");
  d8test::Check(PsetsOf(ent, "W2") == PS{{"Pset_WallCommon", {Bool("IsExternal", false), Bool("LoadBearing", false)}}}, "classification IFC: an interior non-load-bearing wall gets both properties .F.");
  d8test::Check(PsetsOf(ent, "S1") == PS{{"Pset_SlabCommon", {Bool("LoadBearing", true)}}}, "classification IFC: a slab with only the structural function gets Pset_SlabCommon with LoadBearing and no IsExternal");
  d8test::Check(PsetsOf(ent, "C1") == PS{{"Pset_ColumnCommon", {Bool("IsExternal", true)}}}, "classification IFC: a column with only the position gets Pset_ColumnCommon with IsExternal");
  d8test::Check(PsetsOf(ent, "B1").empty(), "classification IFC: an unclassified beam gets no property set");
  d8test::Check(PsetsOf(ent, "W3") == PS{{"Pset_WallCommon", {"IFCPROPERTYSINGLEVALUE('FireRating',$,IFCLABEL('REI60'),$)", Bool("IsExternal", true)}}}, "classification IFC: the properties join the element's own Pset_WallCommon after its FireRating");
  d8test::Check(PsetsOf(ent, "W4") == PS{{"Pset_WallCommon", {Bool("IsExternal", false), "IFCPROPERTYSINGLEVALUE('Reference',$,IFCLABEL('R1'),$)"}}}, "classification IFC: an own IsExternal property is replaced by the classification value, other properties stay");
  d8test::Check(PsetsOf(ent, "W6") == PS{{"Pset_Custom", {"IFCPROPERTYSINGLEVALUE('Tag',$,IFCLABEL('T6'),$)"}}, {"Pset_WallCommon", {Bool("IsExternal", true), Bool("LoadBearing", false)}}}, "classification IFC: with an own property set of another name the classification set follows it as a second set");
  d8test::Check(GlobalIdsUnique(ent), "classification IFC: every property set and relation keeps its own GlobalId (no duplicates in the file)");
  d8test::Check(PsetsOf(ent, "W5").empty(), "classification IFC: an element with a class override gets no classification properties");
  bool noted = false;
  for (const std::string& r : report) noted = noted || (r.find("W5") != std::string::npos && r.find("class override") != std::string::npos);
  d8test::Check(noted && CountPsets(ent) == 8, "classification IFC: the class override is reported and the file holds exactly 8 property sets");
  IfcModelSpec off = m;
  off.write_property_sets = false;
  d8test::Check(CountPsets(Entities(WriteIfc4(off))) == 0, "classification IFC: no property set is written when property sets are switched off");
  IfcModelSpec v23 = m;
  v23.schema = IfcSchema::Ifc2x3;
  d8test::Check(PsetsOf(Entities(WriteIfc4(v23)), "W1") == PS{{"Pset_WallCommon", {Bool("IsExternal", true), Bool("LoadBearing", true)}}}, "classification IFC: IFC2x3 writes the same booleans");
  const std::vector<IfcElementSpec>& all = st.elements;
  typedef std::vector<int> V;
  d8test::Check(FindByClassification(all, true, std::nullopt) == V({0, 2}), "classification search: load-bearing finds W1 and S1");
  d8test::Check(FindByClassification(all, std::nullopt, true) == V({0, 3, 5, 7, 8}), "classification search: exterior finds W1, C1, W3, W5 and W6");
  d8test::Check(FindByClassification(all, true, true) == V({0}), "classification search: load-bearing and exterior finds W1 only");
  d8test::Check(FindByClassification(all, std::nullopt, false) == V({1, 6}) && FindByClassification(all, false, std::nullopt) == V({1, 8}), "classification search: interior finds W2 and W4, non-load-bearing finds W2 and W6 (unclassified elements never match false)");
  d8test::Check(FindByClassification(all, std::nullopt, std::nullopt).size() == 9 && FindByClassification(all, false, true) == V({8}) && FindByClassification({}, true, true).empty(), "classification search: no filter returns every element, non-load-bearing and exterior finds W6");
}
