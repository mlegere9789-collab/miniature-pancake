// SQ10 interop squad: saved IFC export setups and property-set mapping (dino8::kernel::IfcExportSetup*, ParseIfcPropertyMapping, IfcApplyPropertyMapping,
// and the switches they set on WriteIfc4).
//
// Rows: D8-REVIT-CENSUS-1087 (export setup for IFC)           -> Sq10InteropIfcExportSetup
//       D8-REVIT-CENSUS-2405 (property sets from a mapping)   -> Sq10InteropIfcPropertyMapping
//
// ORACLE. The text forms are fixed by the contract written in ifc_writer.h and restated below as literal expected strings that are worked out by hand
// from that contract (not read from the writer); the written IFC4 file is taken apart by the STEP scanner in sq8_interop_step.h under the IFC4 schema:
// IfcPropertySet(GlobalId, OwnerHistory, Name, Description, HasProperties) of IfcPropertySingleValue(Name, Description, NominalValue, Unit) with
// IfcLabel / IfcReal values, attached by IfcRelDefinesByProperties; IfcElementQuantity with IfcQuantityLength / Area / Volume.
//
// Setup clauses (t1..t8):
//  t1 the default setup is the literal text `ifc-export-setup 1 / name=Default / schema=IFC4 / view= / visible_only=false / split_multistorey=false /
//     base_quantities=true / property_sets=true`;
//  t2 every field survives text -> parse -> text, including a name with spaces and '=' and the schema IFC2X3;
//  t3 keys may come in any order, missing keys keep the defaults, `#` lines, blank lines and CRLF are ignored;
//  t4 refusals leave the setup untouched and name the line: wrong or missing first line, unknown key, repeated key, a line without '=', schema other
//     than IFC4 / IFC2X3, a boolean other than true / false, an empty name;
//  t5 applying a setup copies schema, view and the four switches into the model and changes nothing else;
//  t6 base_quantities=false writes no IfcElementQuantity, no quantity entity and no relation to one for any of the four kinds, keeping property sets;
//     property_sets=false the reverse; both true writes both;
//  t7 end to end: setup text -> parse -> apply -> write gives an IFC2X3 file with the view, without the hidden element and with the cut pieces.
//
// Mapping clauses (m1..m9):
//  m1 `set <name>: <kinds>` with kinds `*` or a comma list of wall slab column beam, followed by `<property> = <label|real> <parameter>` lines;
//  m2 an element of a mapped kind gets one property set per set holding the properties whose parameter it has, in the mapping's order;
//  m3 a label becomes IfcLabel with the parameter's text, a real becomes IfcReal with the parameter read as a number;
//  m4 a real whose text is not a number (also "12.5kN", a number followed by text) is left out and reported by element and parameter;
//  m5 a set that ends up with no property is not added; an element of another kind gets nothing from the set;
//  m6 property sets the element already has stay in front;
//  m7 `*` maps every kind;
//  m8 the file written from the mapped model holds exactly these sets and values;
//  m9 refusals leave the output untouched and name the line: a property before any set, a set line without ':' or name, an unknown kind or type, a
//     property without name or parameter, a set without property (in the middle or at the end), a line that is none of the forms.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/ifc_writer.h"
#include "sq8_interop_step.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;
using sq8i::Entity;
using sq8i::RefId;
using sq8i::RefList;
using sq8i::Unquote;

using Ents = std::map<int, Entity>;

bool Near(double a, double b) { return std::fabs(a - b) <= 1e-9 * std::max(1.0, std::fabs(b)); }

int Count(const Ents& e, const std::string& name) {
  int n = 0;
  for (const auto& kv : e) n += kv.second.name == name ? 1 : 0;
  return n;
}

IfcElementSpec Elem(IfcElementKind k, const std::string& name, double x, double y, double d) {
  IfcElementSpec e;
  e.kind = k;
  e.name = name;
  e.x_dim = x;
  e.y_dim = y;
  e.depth = d;
  return e;
}

int ElementId(const Ents& e, const std::string& name) {
  for (const auto& kv : e)
    if ((kv.second.name == "IFCWALL" || kv.second.name == "IFCSLAB" || kv.second.name == "IFCCOLUMN" || kv.second.name == "IFCBEAM") && kv.second.args.size() > 2 && Unquote(kv.second.args[2]) == name) return kv.first;
  return -1;
}

// The property sets of an element from the file: (set name, list of (property name, NominalValue text)), in file order of the relations.
using PsetList = std::vector<std::pair<std::string, std::vector<std::pair<std::string, std::string>>>>;
PsetList PsetsOf(const Ents& e, int el) {
  PsetList out;
  for (const auto& kv : e) {
    if (kv.second.name != "IFCRELDEFINESBYPROPERTIES" || kv.second.args.size() != 6) continue;
    const std::vector<int> rel = RefList(kv.second.args[4]);
    if (rel.size() != 1 || rel[0] != el) continue;
    const auto def = e.find(RefId(kv.second.args[5]));
    if (def == e.end() || def->second.name != "IFCPROPERTYSET") continue;
    std::vector<std::pair<std::string, std::string>> props;
    for (int pid : RefList(def->second.args[4])) {
      const Entity& p = e.at(pid);
      props.emplace_back(Unquote(p.args[0]), p.args[2]);
    }
    out.emplace_back(Unquote(def->second.args[2]), props);
  }
  return out;
}

bool ParseFile(const std::string& text, Ents& e) {
  bool ok = false;
  e = sq8i::ParseStep(text, ok);
  return ok;
}

// ============================================================================================================================================
D8_EXTRA_TEST(Sq10InteropIfcExportSetup) {
  // t1: the default text, worked out from the contract.
  const std::string want_default =
      "ifc-export-setup 1\nname=Default\nschema=IFC4\nview=\nvisible_only=false\nsplit_multistorey=false\nbase_quantities=true\nproperty_sets=true\n";
  d8test::Check(IfcExportSetupToText(IfcExportSetup()) == want_default, "setup: the default setup is exactly the documented eight lines (t1)");

  // t2: round trip with every field changed.
  IfcExportSetup s;
  s.name = "Coordination = 2x3 (A)";
  s.schema = IfcSchema::Ifc2x3;
  s.view_definition = "CoordinationView_V2.0";
  s.visible_only = true;
  s.split_multistorey = true;
  s.base_quantities = false;
  s.property_sets = false;
  const std::string text = IfcExportSetupToText(s);
  d8test::Check(text ==
                    "ifc-export-setup 1\nname=Coordination = 2x3 (A)\nschema=IFC2X3\nview=CoordinationView_V2.0\nvisible_only=true\nsplit_multistorey=true\nbase_quantities=false\nproperty_sets=false\n",
                "setup: a changed setup is written with each value in its line (t2)");
  IfcExportSetup back;
  std::string err;
  d8test::Check(IfcExportSetupFromText(text, back, &err) && back.name == s.name && back.schema == IfcSchema::Ifc2x3 && back.view_definition == s.view_definition && back.visible_only &&
                    back.split_multistorey && !back.base_quantities && !back.property_sets,
                "setup: the text reads back into the same setup (t2)");
  d8test::Check(IfcExportSetupToText(back) == text, "setup: text -> setup -> text is the identity (t2)");
  IfcExportSetup back2;
  d8test::Check(IfcExportSetupFromText(want_default, back2) && back2.name == "Default" && back2.schema == IfcSchema::Ifc4 && back2.view_definition.empty() && !back2.visible_only && !back2.split_multistorey &&
                    back2.base_quantities && back2.property_sets,
                "setup: the default text reads back as the default setup (t2)");

  IfcExportSetup spaced;
  spaced.name = "  spaced name  ";
  spaced.view_definition = " V ";
  IfcExportSetup spaced_back;
  d8test::Check(IfcExportSetupFromText(IfcExportSetupToText(spaced), spaced_back) && spaced_back.name == "  spaced name  " && spaced_back.view_definition == " V ",
                "setup: a name and a view with leading and trailing spaces survive the text form unchanged (t2)");

  // t3: any order, missing keys keep defaults, comments, blanks, CRLF.
  IfcExportSetup part;
  d8test::Check(IfcExportSetupFromText("ifc-export-setup 1\r\n# my setup\r\n\r\nvisible_only = true\r\nschema=IFC2X3\r\n", part) && part.schema == IfcSchema::Ifc2x3 && part.visible_only && part.name == "Default" &&
                    part.view_definition.empty() && !part.split_multistorey && part.base_quantities && part.property_sets,
                "setup: keys in any order with comments, blank lines, CRLF and spaces around the value; missing keys keep defaults (t3)");

  // t4: refusals leave the setup untouched and name the line.
  struct Bad {
    const char* what;
    std::string text;
    const char* line;  // expected "line N" in the message
  };
  const std::string h = "ifc-export-setup 1\n";
  const std::vector<Bad> bad = {
      {"empty text", "", "line 1"},
      {"wrong first line", "ifc-export-setup 2\nname=A\n", "line 1"},
      {"no first line", "name=A\n", "line 1"},
      {"unknown key", h + "name=A\ncolour=red\n", "line 3"},
      {"repeated key", h + "name=A\nschema=IFC4\nname=B\n", "line 4"},
      {"a line without =", h + "name=A\nvisible_only true\n", "line 3"},
      {"schema IFC5", h + "schema=IFC5\n", "line 2"},
      {"schema in lower case", h + "schema=ifc4\n", "line 2"},
      {"boolean yes", h + "visible_only=yes\n", "line 2"},
      {"boolean True", h + "split_multistorey=True\n", "line 2"},
      {"boolean 1", h + "base_quantities=1\n", "line 2"},
      {"boolean empty", h + "property_sets=\n", "line 2"},
      {"empty name", h + "name=   \n", "line 2"},
  };
  for (const Bad& b : bad) {
    IfcExportSetup keep = s;
    std::string e;
    const bool ok = IfcExportSetupFromText(b.text, keep, &e);
    d8test::Check(!ok && keep.name == s.name && keep.schema == IfcSchema::Ifc2x3 && keep.base_quantities == false && e.find(b.line) != std::string::npos,
                  (std::string("setup: ") + b.what + " is refused, the setup stays and the message names " + b.line + " (t4)").c_str());
  }

  // t5: apply.
  IfcModelSpec m;
  m.project_name = "Keep";
  m.storeys.resize(2);
  m.classifications = {{"U", "NBS", "1"}};
  IfcApplyExportSetup(m, s);
  d8test::Check(m.schema == IfcSchema::Ifc2x3 && m.view_definition == "CoordinationView_V2.0" && m.visible_only && m.split_multistorey && !m.write_quantities && !m.write_property_sets,
                "setup: applying sets schema, view and the four switches (t5)");
  d8test::Check(m.project_name == "Keep" && m.storeys.size() == 2 && m.classifications.size() == 1, "setup: applying changes nothing else of the model (t5)");
  IfcApplyExportSetup(m, IfcExportSetup());
  d8test::Check(m.schema == IfcSchema::Ifc4 && m.view_definition.empty() && !m.visible_only && !m.split_multistorey && m.write_quantities && m.write_property_sets, "setup: applying the default setup switches everything back (t5)");

  // t6: switches in the file. A wall with two property sets of 2 and 1 properties, a slab, a column and a beam without; base quantities 6 + 4 + 3 + 3 = 16.
  IfcModelSpec w;
  IfcStoreySpec st;
  IfcElementSpec wall = Elem(IfcElementKind::Wall, "W1", 5, 0.2, 3);
  IfcPropertySetSpec a, b;
  a.name = "Pset_A";
  a.properties = {{"P1", "x", false, 0}, {"P2", "", true, 2.5}};
  b.name = "Pset_B";
  b.properties = {{"P3", "y", false, 0}};
  wall.property_sets = {a, b};
  st.elements = {wall, Elem(IfcElementKind::Slab, "S1", 6, 4, 0.25), Elem(IfcElementKind::Column, "C1", 0.4, 0.3, 3), Elem(IfcElementKind::Beam, "B1", 0.2, 0.5, 6)};
  w.storeys = {st};
  auto count = [&](bool q, bool p, int& qsets, int& qty, int& psets, int& props, int& rels) {
    IfcExportSetup es;
    es.base_quantities = q;
    es.property_sets = p;
    IfcModelSpec mm = w;
    IfcApplyExportSetup(mm, es);
    Ents e;
    const bool ok = ParseFile(WriteIfc4(mm), e);
    qsets = Count(e, "IFCELEMENTQUANTITY");
    qty = Count(e, "IFCQUANTITYLENGTH") + Count(e, "IFCQUANTITYAREA") + Count(e, "IFCQUANTITYVOLUME");
    psets = Count(e, "IFCPROPERTYSET");
    props = Count(e, "IFCPROPERTYSINGLEVALUE");
    rels = Count(e, "IFCRELDEFINESBYPROPERTIES");
    return ok;
  };
  int qs, qt, ps, pr, rl;
  d8test::Check(count(true, true, qs, qt, ps, pr, rl) && qs == 4 && qt == 16 && ps == 2 && pr == 3 && rl == 6,
                "setup: with both switches on the four elements have 4 quantity sets (16 quantities), the wall 2 property sets (3 properties), 6 relations in all (t6)");
  d8test::Check(count(false, true, qs, qt, ps, pr, rl) && qs == 0 && qt == 0 && ps == 2 && pr == 3 && rl == 2,
                "setup: base_quantities=false: no quantity set and no quantity for any of the four elements, 2 relations left for the property sets (t6)");
  d8test::Check(count(true, false, qs, qt, ps, pr, rl) && qs == 4 && qt == 16 && ps == 0 && pr == 0 && rl == 4,
                "setup: property_sets=false: no property set or property, the four quantity sets and their relations stay (t6)");
  d8test::Check(count(false, false, qs, qt, ps, pr, rl) && qs == 0 && qt == 0 && ps == 0 && pr == 0 && rl == 0, "setup: both switches off: no definition relation at all (t6)");

  // t7: end to end.
  IfcModelSpec e2e;
  IfcStoreySpec l1, l2;
  l1.name = "L1";
  l1.elevation = 0;
  l2.name = "L2";
  l2.elevation = 3;
  IfcElementSpec col = Elem(IfcElementKind::Column, "Col", 0.4, 0.3, 6);
  IfcElementSpec hid = Elem(IfcElementKind::Wall, "Hidden", 5, 0.2, 3);
  hid.visible = false;
  l1.elements = {col, hid};
  e2e.storeys = {l1, l2};
  IfcExportSetup chosen;
  d8test::Check(IfcExportSetupFromText("ifc-export-setup 1\nname=E2E\nschema=IFC2X3\nview=CoordinationView_V2.0\nvisible_only=true\nsplit_multistorey=true\nproperty_sets=false\n", chosen), "setup: the end-to-end setup text parses");
  IfcApplyExportSetup(e2e, chosen);
  const std::string txt = WriteIfc4(e2e);
  Ents fe;
  d8test::Check(ParseFile(txt, fe), "setup: the file written with the setup is well-formed");
  d8test::Check(txt.find("FILE_SCHEMA(('IFC2X3'));") != std::string::npos && txt.find("ViewDefinition [CoordinationView_V2.0]") != std::string::npos, "setup: the file is IFC2X3 with the chosen view (t7)");
  d8test::Check(ElementId(fe, "Hidden") < 0 && ElementId(fe, "Col [1/2]") > 0 && ElementId(fe, "Col [2/2]") > 0 && ElementId(fe, "Col") < 0,
                "setup: the hidden wall is gone and the column is cut at the elevation 3 into two pieces (t7)");
}

// ============================================================================================================================================
D8_EXTRA_TEST(Sq10InteropIfcPropertyMapping) {
  const std::string mapping =
      "# property mapping\n"
      "set Pset_FireData: wall, slab\n"
      "  Fire rating = label FireRating\n"
      "\tLoad = real LoadKN\r\n"
      "\n"
      "set Pset_All:*\n"
      "  Mark = label Mark\n";
  std::vector<IfcPropertyMappingSet> sets;
  std::string err;
  d8test::Check(ParseIfcPropertyMapping(mapping, sets, &err), "mapping: the example mapping parses (m1)");
  if (sets.size() == 2) {
    d8test::Check(sets[0].name == "Pset_FireData" && sets[0].kinds == std::vector<IfcElementKind>({IfcElementKind::Wall, IfcElementKind::Slab}) && sets[0].entries.size() == 2, "mapping: first set Pset_FireData for wall and slab with two properties (m1)");
    d8test::Check(sets[0].entries[0].name == "Fire rating" && !sets[0].entries[0].is_real && sets[0].entries[0].parameter == "FireRating" && sets[0].entries[1].name == "Load" && sets[0].entries[1].is_real &&
                      sets[0].entries[1].parameter == "LoadKN",
                  "mapping: 'Fire rating' is a label of FireRating, 'Load' a real of LoadKN (m1)");
    d8test::Check(sets[1].name == "Pset_All" && sets[1].kinds.empty() && sets[1].entries.size() == 1 && sets[1].entries[0].name == "Mark" && sets[1].entries[0].parameter == "Mark", "mapping: second set Pset_All for every kind (m1, m7)");
  } else {
    d8test::Check(false, "mapping: two sets are read (m1)");
    return;
  }

  IfcModelSpec m;
  IfcStoreySpec st;
  IfcElementSpec w1 = Elem(IfcElementKind::Wall, "W1", 5, 0.2, 3), s1 = Elem(IfcElementKind::Slab, "S1", 6, 4, 0.25), c1 = Elem(IfcElementKind::Column, "C1", 0.4, 0.3, 3);
  IfcElementSpec b1 = Elem(IfcElementKind::Beam, "B1", 0.2, 0.5, 6), w2 = Elem(IfcElementKind::Wall, "W2", 4, 0.2, 3);
  w1.parameters = {{"FireRating", "EI60"}, {"LoadKN", "12.5"}, {"Mark", "W-01"}, {"Unmapped", "zzz"}};
  s1.parameters = {{"FireRating", "REI90"}, {"LoadKN", "abc"}, {"Mark", "S-1"}};
  c1.parameters = {{"FireRating", "X"}, {"LoadKN", "7"}, {"Mark", "C-1"}};  // column: the first set does not apply
  IfcElementSpec s2 = Elem(IfcElementKind::Slab, "S2", 6, 4, 0.25);
  s2.parameters = {{"FireRating", "REI60"}, {"LoadKN", "12.5kN"}, {"Mark", "S-2"}};  // a number followed by text is not a number
  w2.parameters = {{"LoadKN", "3"}};                                       // no Mark: Pset_All gets no property
  IfcPropertySetSpec own;
  own.name = "Own";
  own.properties = {{"K", "v", false, 0}};
  w2.property_sets = {own};
  st.elements = {w1, s1, c1, b1, w2, s2};
  m.storeys = {st};
  std::vector<std::string> report;
  IfcApplyPropertyMapping(m, sets, &report);

  const IfcElementSpec& rw1 = m.storeys[0].elements[0];
  d8test::Check(rw1.property_sets.size() == 2 && rw1.property_sets[0].name == "Pset_FireData" && rw1.property_sets[0].properties.size() == 2 && rw1.property_sets[1].name == "Pset_All",
                "mapping: W1 gets Pset_FireData (2 properties) and Pset_All in the mapping's order (m2)");
  d8test::Check(rw1.property_sets[0].properties[0].name == "Fire rating" && rw1.property_sets[0].properties[0].text == "EI60" && !rw1.property_sets[0].properties[0].is_real &&
                    rw1.property_sets[0].properties[1].name == "Load" && rw1.property_sets[0].properties[1].is_real && Near(rw1.property_sets[0].properties[1].real, 12.5),
                "mapping: W1's label is 'EI60' and its real is 12.5 (m3)");
  d8test::Check(rw1.property_sets[1].properties.size() == 1 && rw1.property_sets[1].properties[0].text == "W-01", "mapping: the unmapped parameter 'Unmapped' is not written, Mark is (m2)");
  const IfcElementSpec& rs1 = m.storeys[0].elements[1];
  d8test::Check(rs1.property_sets.size() == 2 && rs1.property_sets[0].properties.size() == 1 && rs1.property_sets[0].properties[0].name == "Fire rating" && rs1.property_sets[0].properties[0].text == "REI90",
                "mapping: S1's Load (text 'abc') is left out, its Fire rating stays (m4)");
  d8test::Check(report.size() == 2 && report[0].find("'S1'") != std::string::npos && report[0].find("'LoadKN'") != std::string::npos && report[0].find("'Load'") != std::string::npos &&
                    report[1].find("'S2'") != std::string::npos && report[1].find("'LoadKN'") != std::string::npos,
                "mapping: exactly two report lines: S1 (text 'abc') and S2 (text '12.5kN'), each naming the parameter LoadKN and the property Load (m4)");
  const IfcElementSpec& rs2 = m.storeys[0].elements[5];
  d8test::Check(rs2.property_sets.size() == 2 && rs2.property_sets[0].properties.size() == 1 && rs2.property_sets[0].properties[0].name == "Fire rating" && rs2.property_sets[0].properties[0].text == "REI60",
                "mapping: S2's Load ('12.5kN' is not a number) is left out, its Fire rating stays (m4)");
  const IfcElementSpec& rc1 = m.storeys[0].elements[2];
  d8test::Check(rc1.property_sets.size() == 1 && rc1.property_sets[0].name == "Pset_All" && rc1.property_sets[0].properties[0].text == "C-1", "mapping: the column gets only Pset_All (m5, m7)");
  d8test::Check(m.storeys[0].elements[3].property_sets.empty(), "mapping: the beam without parameters gets no property set (m5)");
  const IfcElementSpec& rw2 = m.storeys[0].elements[4];
  d8test::Check(rw2.property_sets.size() == 2 && rw2.property_sets[0].name == "Own" && rw2.property_sets[1].name == "Pset_FireData" && rw2.property_sets[1].properties.size() == 1 && rw2.property_sets[1].properties[0].name == "Load" &&
                    Near(rw2.property_sets[1].properties[0].real, 3.0),
                "mapping: W2 keeps its own set in front, gets Pset_FireData with Load 3 only, and no empty Pset_All (m5, m6)");

  // m8: the file.
  Ents fe;
  d8test::Check(ParseFile(WriteIfc4(m), fe), "mapping: the mapped model is written as a well-formed file");
  const PsetList p1 = PsetsOf(fe, ElementId(fe, "W1"));
  d8test::Check(p1.size() == 2 && p1[0].first == "Pset_FireData" && p1[0].second.size() == 2 && p1[0].second[0].first == "Fire rating" && p1[0].second[0].second == "IFCLABEL('EI60')" && p1[0].second[1].first == "Load" &&
                    p1[0].second[1].second == "IFCREAL(12.5)" && p1[1].first == "Pset_All" && p1[1].second.size() == 1 && p1[1].second[0].second == "IFCLABEL('W-01')",
                "mapping: W1 in the file: Pset_FireData {Fire rating IfcLabel('EI60'), Load IfcReal(12.5)} and Pset_All {Mark IfcLabel('W-01')} (m8)");
  const PsetList p2 = PsetsOf(fe, ElementId(fe, "W2"));
  d8test::Check(p2.size() == 2 && p2[0].first == "Own" && p2[1].first == "Pset_FireData" && p2[1].second.size() == 1 && p2[1].second[0].second == "IFCREAL(3.)", "mapping: W2 in the file: Own, then Pset_FireData {Load IfcReal(3.)} (m6, m8)");
  d8test::Check(Count(fe, "IFCPROPERTYSET") == 2 + 2 + 1 + 0 + 2 + 2, "mapping: the file has 9 property sets in all: W1 2, S1 2, C1 1, B1 0, W2 2, S2 2 (m5, m8)");

  // Negative control: the same elements without a mapping have no sets from it.
  IfcModelSpec plain;
  plain.storeys = {st};
  std::vector<std::string> rep0;
  IfcApplyPropertyMapping(plain, {}, &rep0);
  d8test::Check(plain.storeys[0].elements[0].property_sets.empty() && rep0.empty(), "mapping: an empty mapping adds nothing (m5)");

  // m9: refusals.
  struct Bad {
    const char* what;
    std::string text;
    const char* line;
  };
  const std::vector<Bad> bad = {
      {"a property before any set", "  P = label X\nset A: wall\n  Q = label Y\n", "line 1"},
      {"a set line without a colon", "set A wall\n  P = label X\n", "line 1"},
      {"a set without a name", "set : wall\n  P = label X\n", "line 1"},
      {"an unknown kind", "set A: wall, door\n  P = label X\n", "line 1"},
      {"an empty kind", "set A: wall,\n  P = label X\n", "line 1"},
      {"* together with another kind", "set A: *, wall\n  P = label X\n", "line 1"},
      {"an unknown type", "set A: *\n  P = int X\n", "line 2"},
      {"a property without a parameter", "set A: *\n  P = label\n", "line 2"},
      {"a property without a name", "set A: *\n  = label X\n", "line 2"},
      {"a property line without =", "set A: *\n  P label X\n", "line 2"},
      {"a set without a property in the middle", "set A: *\nset B: *\n  P = label X\n", "line 2"},
      {"a set without a property at the end", "set A: *\n  P = label X\nset B: *\n", "line 3"},
  };
  for (const Bad& b : bad) {
    std::vector<IfcPropertyMappingSet> keep = sets;
    std::string e;
    const bool ok = ParseIfcPropertyMapping(b.text, keep, &e);
    d8test::Check(!ok && keep.size() == 2 && keep[0].name == "Pset_FireData" && e.find(b.line) != std::string::npos,
                  (std::string("mapping: ") + b.what + " is refused, the output stays and the message names " + b.line + " (m9)").c_str());
  }
  std::vector<IfcPropertyMappingSet> empty;
  d8test::Check(ParseIfcPropertyMapping("", empty) && empty.empty() && ParseIfcPropertyMapping("# only a comment\n\n", empty) && empty.empty(), "mapping: an empty mapping and a comment-only mapping are valid and have no sets");
  std::vector<IfcPropertyMappingSet> kinds;
  d8test::Check(ParseIfcPropertyMapping("set K:column,beam\n P = real V\n", kinds) && kinds.size() == 1 && kinds[0].kinds == std::vector<IfcElementKind>({IfcElementKind::Column, IfcElementKind::Beam}),
                "mapping: kinds without spaces after the comma are read, column and beam are known kinds (m1)");
}

}  // namespace
