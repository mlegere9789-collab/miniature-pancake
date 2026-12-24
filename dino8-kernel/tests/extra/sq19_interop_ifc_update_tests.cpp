// SQ19 interop squad: updating the elements of a project from an IFC file by GlobalId (ifc_update.h).
//
// Row D8-ARCHICAD-IFC-0052 (update properties, attributes and classification references of the elements already in the project from an IFC file by matching
// GlobalIds, ignoring geometry changes and deleted elements) -> Sq19InteropIfcUpdateByGlobalId, Sq19InteropIfcUpdateCounts, Sq19InteropIfcUpdateValues, Sq19InteropIfcUpdateRefusals
//
// ORACLE. IFC4 (ISO 16739-1) and ISO 10303-21: the file written for an edited model is the "other program's" version of the project. The project elements are typed
// out by hand with the old values and the GlobalIds that the file carries (the GlobalIds are set through the element parameter that the writer honours, so the
// matching key is known in advance and not read from the code under test); the edited model differs from the old values in a list of changes written next to the
// models, and the result of each update is worked out from that list. The STEP escapes and the shortest-real rule are checked with hand-written literals
// (\X2\00DC\X0\ is U+00DC, the surrogate pair D83D DE00 is U+1F600) and by reading the text back with strtod.
//
// Model OLD (project) / model NEW (the file), one storey, GlobalIds G1..G4 fixed:
//   W1 wall  Pset_WallCommon: FireRating label EI30 -> EI60, ThermalTransmittance real 0.25 -> 0.3, IsExternal true = true, Reference text "O'Neil \ Ünï" = same;
//            classification Uniclass EF_25_10 Walls -> EF_25_11 Walls; geometry: depth 3 -> 4 and a colour appears (never read)
//   W2 wall  LOCKED in the project; name W2 -> "Wall Two", FireRating EI90 -> EI120, same new classification as W1
//   C1 column  name C1 -> "Column 1"; Pset_ColumnCommon: Reference "C-1" is new to the project; classification System2 21.2 Columns = same
//   B1 beam   only in the file;   D1  only in the project (not in the file)
//
// Clauses:
//  u1 matching is by exact GlobalId: W1, W2, C1 are matched; B1 and the four spatial entities (project, site, building, storey) are in the file only (5); D1 is
//     in the project only and is kept untouched (not_in_file 1); nothing is added and nothing is deleted;
//  u2 W1 gets FireRating EI60 and ThermalTransmittance 0.3, keeps IsExternal, Reference and the property the file does not mention (Custom/Note); its name, its other
//     map (geometry, colour, layer) and its locked flag are unchanged; its classification of the same system is replaced (EF_25_11), the one of another system stays;
//  u3 W2 (locked) is not changed at all although the file differs; C1 gets its new name and the new property, keeps its classification; counts: updated 2, locked 1,
//     names 1, properties 3, classifications 1;
//  u4 an unchanged file (the OLD model exported) changes nothing and reports updated 0; a second run with the changed file after the first changes nothing more;
//  u5 value texts: label, text, boolean (true / false), real shortest ("0.25", "2"), unset; STEP escapes; a name with an apostrophe, backslash and non-ASCII
//     letters arrives exactly; IfcShortestReal reads back as the same double for a list of values, "2" for 2.0 and "0.25";
//  u6 refusals leave the project as it was: not a STEP file, no DATA, no ENDSEC, a line that is not an entity, an IfcRelDefinesByProperties that points at nothing,
//     a property set that lists a missing property.
// ============================================================================================================================================
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

#include "dino8/kernel/ifc_update.h"
#include "dino8/kernel/ifc_writer.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;

const char* G1 = "1aaaaaaaaaaaaaaaaaaaa1";
const char* G2 = "1bbbbbbbbbbbbbbbbbbbb2";
const char* G3 = "2cccccccccccccccccccc3";
const char* G4 = "3dddddddddddddddddddd4";
const char* G9 = "0eeeeeeeeeeeeeeeeeeee9";

IfcProperty Label(const std::string& n, const std::string& v) {
  IfcProperty p;
  p.name = n;
  p.text = v;
  return p;
}
IfcProperty Real(const std::string& n, double v) {
  IfcProperty p;
  p.name = n;
  p.is_real = true;
  p.real = v;
  return p;
}
IfcProperty Bool(const std::string& n, bool v) {
  IfcProperty p;
  p.name = n;
  p.is_bool = true;
  p.boolean = v;
  return p;
}

IfcElementSpec El(IfcElementKind k, const std::string& name, const char* guid, double depth) {
  IfcElementSpec e;
  e.kind = k;
  e.name = name;
  e.x_dim = 2;
  e.y_dim = 0.3;
  e.depth = depth;
  e.parameters.push_back({IfcGuidParameterName(), guid});
  return e;
}

const char* kReference = "O'Neil \\ \xC3\x9Cn\xC3\xAF";

IfcModelSpec Model(bool changed) {
  IfcModelSpec m;
  IfcStoreySpec s;
  s.name = "L0";
  IfcElementSpec w1 = El(IfcElementKind::Wall, "W1", G1, changed ? 4 : 3);
  w1.property_sets.push_back({"Pset_WallCommon", {Label("FireRating", changed ? "EI60" : "EI30"), Real("ThermalTransmittance", changed ? 0.3 : 0.25), Bool("IsExternal", true), Label("Reference", kReference)}});
  w1.classifications.push_back({"Uniclass", changed ? "EF_25_11" : "EF_25_10", "Walls"});
  if (changed) {
    w1.has_colour = true;
    w1.colour_r = 1;
  }
  IfcElementSpec w2 = El(IfcElementKind::Wall, changed ? "Wall Two" : "W2", G2, 3);
  w2.property_sets.push_back({"Pset_WallCommon", {Label("FireRating", changed ? "EI120" : "EI90")}});
  w2.classifications.push_back({"Uniclass", changed ? "EF_25_11" : "EF_25_10", "Walls"});
  IfcElementSpec c1 = El(IfcElementKind::Column, changed ? "Column 1" : "C1", G3, 3);
  if (changed) c1.property_sets.push_back({"Pset_ColumnCommon", {Label("Reference", "C-1")}});
  c1.classifications.push_back({"System2", "21.2", "Columns"});
  s.elements = {w1, w2, c1};
  if (changed) s.elements.push_back(El(IfcElementKind::Beam, "B1", G4, 3));
  m.storeys.push_back(s);
  return m;
}

std::vector<UpdElement> Project() {
  UpdElement w1;
  w1.global_id = G1;
  w1.name = "W1";
  w1.properties = {{"Pset_WallCommon/FireRating", "EI30"}, {"Pset_WallCommon/ThermalTransmittance", "0.25"}, {"Pset_WallCommon/IsExternal", "true"}, {"Pset_WallCommon/Reference", kReference}, {"Custom/Note", "keep me"}};
  w1.classifications = {{"Uniclass", "EF_25_10", "Walls"}, {"Local", "L-1", "Local code"}};
  w1.other = {{"depth", "3"}, {"colour", "grey"}, {"layer", "A-WALL"}};
  UpdElement w2;
  w2.global_id = G2;
  w2.name = "W2";
  w2.properties = {{"Pset_WallCommon/FireRating", "EI90"}};
  w2.classifications = {{"Uniclass", "EF_25_10", "Walls"}};
  w2.locked = true;
  w2.other = {{"depth", "3"}};
  UpdElement c1;
  c1.global_id = G3;
  c1.name = "C1";
  c1.classifications = {{"System2", "21.2", "Columns"}};
  c1.other = {{"layer", "S-COL"}};
  UpdElement d1;
  d1.global_id = G9;
  d1.name = "D1";
  d1.properties = {{"X/Y", "z"}};
  d1.other = {{"layer", "gone"}};
  return {w1, w2, c1, d1};
}

bool SameEl(const UpdElement& a, const UpdElement& b) {
  if (a.global_id != b.global_id || a.name != b.name || a.properties != b.properties || a.locked != b.locked || a.other != b.other || a.classifications.size() != b.classifications.size()) return false;
  for (size_t i = 0; i < a.classifications.size(); ++i)
    if (a.classifications[i].system != b.classifications[i].system || a.classifications[i].identification != b.classifications[i].identification || a.classifications[i].name != b.classifications[i].name) return false;
  return true;
}

}  // namespace

D8_EXTRA_TEST(Sq19InteropIfcUpdateByGlobalId) {
  using d8test::Check;
  const std::string file = WriteIfc4(Model(true));
  std::vector<UpdElement> p = Project();
  const std::vector<UpdElement> before = p;
  IfcUpdateReport rep;
  std::string err;
  Check(UpdateFromIfc(p, file, &rep, &err), "update: the edited model's file is applied");
  // u1
  Check(rep.matched == 3 && rep.not_in_project == 5 && rep.not_in_file == 1 && p.size() == 4, "update: W1, W2, C1 matched; B1 and four spatial entities only in the file; D1 only in the project; no element added or deleted");
  Check(SameEl(p[3], before[3]), "update: D1, which the file does not mention, is untouched");
  // u2
  const UpdElement& w1 = p[0];
  Check(w1.properties.at("Pset_WallCommon/FireRating") == "EI60" && w1.properties.at("Pset_WallCommon/ThermalTransmittance") == "0.3", "update: W1 gets FireRating EI60 and ThermalTransmittance 0.3");
  Check(w1.properties.at("Pset_WallCommon/IsExternal") == "true" && w1.properties.at("Pset_WallCommon/Reference") == kReference && w1.properties.at("Custom/Note") == "keep me" && w1.properties.size() == 5,
        "update: W1 keeps IsExternal, the Reference text with quote, backslash and non-ASCII letters, and the property the file does not mention");
  Check(w1.name == "W1" && w1.other == before[0].other && !w1.locked, "update: W1's name, geometry map and lock are unchanged although the file has other geometry and a colour");
  Check(w1.classifications.size() == 2 && w1.classifications[0].system == "Uniclass" && w1.classifications[0].identification == "EF_25_11" && w1.classifications[0].name == "Walls" && w1.classifications[1].system == "Local" &&
            w1.classifications[1].identification == "L-1",
        "update: W1's Uniclass reference is replaced by EF_25_11, the Local reference stays");
  // u3
  Check(SameEl(p[1], before[1]), "update: the locked W2 is not changed at all (the file has another name, FireRating and classification)");
  const UpdElement& c1 = p[2];
  Check(c1.name == "Column 1" && c1.properties.size() == 1 && c1.properties.at("Pset_ColumnCommon/Reference") == "C-1" && c1.classifications.size() == 1 && c1.classifications[0].identification == "21.2" && c1.other == before[2].other,
        "update: C1 gets its new name and the new property; its classification and layer are as before");
  Check(rep.updated == 2 && rep.locked_skipped == 1 && rep.changed_names == 1 && rep.changed_properties == 3 && rep.changed_classifications == 1, "update: 2 updated, 1 locked, 1 name, 3 properties, 1 classification");
  // u4: running again changes nothing
  std::vector<UpdElement> again = p;
  IfcUpdateReport rep2;
  Check(UpdateFromIfc(again, file, &rep2) && rep2.updated == 0 && rep2.changed_names == 0 && rep2.changed_properties == 0 && rep2.changed_classifications == 0 && rep2.matched == 3 && rep2.locked_skipped == 1, "update: a second run with the same file changes nothing");
  bool same = again.size() == p.size();
  for (size_t i = 0; same && i < p.size(); ++i) same = SameEl(again[i], p[i]);
  Check(same, "update: the project is the same after the second run");
  // the file of the unchanged model changes nothing in the original project
  std::vector<UpdElement> q = Project();
  IfcUpdateReport rep3;
  Check(UpdateFromIfc(q, WriteIfc4(Model(false)), &rep3) && rep3.updated == 0 && rep3.matched == 3 && rep3.changed_properties == 0 && rep3.changed_names == 0 && rep3.changed_classifications == 0 && rep3.locked_skipped == 1 &&
            rep3.not_in_project == 4 && rep3.not_in_file == 1,
        "update: the file of the unchanged model updates nothing (3 matched, one of them locked, the four spatial entities not in the project)");
  bool same_q = q.size() == before.size();
  for (size_t i = 0; same_q && i < q.size(); ++i) same_q = SameEl(q[i], before[i]);
  Check(same_q, "update: the project is exactly as before");
}

D8_EXTRA_TEST(Sq19InteropIfcUpdateCounts) {
  using d8test::Check;
  // GlobalIds are compared exactly: a project id that differs in one letter or in case is a different element
  std::vector<UpdElement> p = Project();
  p[0].global_id = "1aaaaaaaaaaaaaaaaaaaA1";
  p[1].global_id = std::string(G2) + "x";
  IfcUpdateReport rep;
  Check(UpdateFromIfc(p, WriteIfc4(Model(true)), &rep) && rep.matched == 1 && rep.not_in_project == 7 && rep.not_in_file == 3 && rep.updated == 1, "ids: only C1 matches when two project ids differ in case or have an extra letter");
  Check(p[0].name == "W1" && p[0].properties.at("Pset_WallCommon/FireRating") == "EI30", "ids: the element whose id differs in case is not updated");
  // an empty project: nothing is added
  std::vector<UpdElement> none;
  Check(UpdateFromIfc(none, WriteIfc4(Model(true)), &rep) && none.empty() && rep.matched == 0 && rep.not_in_project == 8 && rep.not_in_file == 0, "ids: an empty project stays empty; 8 entities of the file are not in it");
  // an empty model
  std::vector<UpdElement> q = Project();
  const std::vector<UpdElement> before = q;
  IfcModelSpec empty;
  Check(UpdateFromIfc(q, WriteIfc4(empty), &rep) && rep.matched == 0 && rep.not_in_file == 4 && rep.updated == 0, "ids: a file with no elements matches nothing, and the project is kept");
  bool same = q.size() == before.size();
  for (size_t i = 0; same && i < q.size(); ++i) same = SameEl(q[i], before[i]);
  Check(same, "ids: no project element is changed by a file with no elements");
  // two elements with the same GlobalId in the project: the first is the match
  std::vector<UpdElement> twin = Project();
  twin.push_back(twin[0]);
  twin.back().name = "W1 copy";
  Check(UpdateFromIfc(twin, WriteIfc4(Model(true)), &rep) && twin[0].properties.at("Pset_WallCommon/FireRating") == "EI60" && twin[4].properties.at("Pset_WallCommon/FireRating") == "EI30", "ids: with a repeated GlobalId in the project the first one is updated");
}

D8_EXTRA_TEST(Sq19InteropIfcUpdateValues) {
  using d8test::Check;
  Check(IfcDecodeStepString("'plain'") == "plain" && IfcDecodeStepString("''") == "" && IfcDecodeStepString("'a''b'") == "a'b" && IfcDecodeStepString("'a\\\\b'") == "a\\b", "step string: plain, empty, doubled quote, doubled backslash");
  Check(IfcDecodeStepString("'\\X2\\00DC\\X0\\ber'") == "\xC3\x9C" "ber" && IfcDecodeStepString("'\\X2\\00DC00FC\\X0\\'") == "\xC3\x9C\xC3\xBC", "step string: \\X2\\ units, one and two");
  Check(IfcDecodeStepString("'\\X2\\D83DDE00\\X0\\!'") == "\xF0\x9F\x98\x80!" && IfcDecodeStepString("'\\X2\\20AC\\X0\\'") == "\xE2\x82\xAC", "step string: a surrogate pair is U+1F600, 20AC is the euro sign");
  Check(IfcDecodeStepString("'a'''") == "a'" && IfcDecodeStepString("''''") == "'" && IfcDecodeStepString("'\\X2\\00DC123'") == "\xC3\x9C", "step string: a doubled quote at the end; an unterminated \\X2\\ run keeps its complete units only");
  Check(IfcDecodeStepString("'\\X2\\D800DC00\\X0\\'") == "\xF0\x90\x80\x80" && IfcDecodeStepString("'\\X2\\DBFFDFFF\\X0\\'") == "\xF4\x8F\xBF\xBF" && IfcDecodeStepString("'\\X2\\FFFF\\X0\\'") == "\xEF\xBF\xBF" &&
            IfcDecodeStepString("'\\X2\\007F0080\\X0\\'") == "\x7F\xC2\x80" && IfcDecodeStepString("'\\X2\\07FF0800\\X0\\'") == "\xDF\xBF\xE0\xA0\x80",
        "step string: U+10000 and U+10FFFF as surrogate pairs, U+FFFF, and the edges of the one, two and three byte forms");
  Check(IfcDecodeStepString("noquotes") == "noquotes", "step string: text without quotes is returned as it is");
  Check(IfcShortestReal(2.0) == "2" && IfcShortestReal(0.25) == "0.25" && IfcShortestReal(0.1) == "0.1" && IfcShortestReal(-3.5) == "-3.5" && IfcShortestReal(123456.0) == "123456", "real text: 2, 0.25, 0.1, -3.5, 123456");
  // the shorter of the fixed and the scientific form wins (a tie is the fixed form): 100000 is 6 characters but 1e+05 is 5, 0.00001 is 7 but 1e-05 is 5
  Check(IfcShortestReal(100000.0) == "1e+05" && IfcShortestReal(0.00001) == "1e-05" && IfcShortestReal(1000.0) == "1000" && IfcShortestReal(0.0) == "0", "real text: 1e+05, 1e-05, 1000 (4 against 5 characters), 0");
  const double vals[] = {0.1, 1.0 / 3.0, 1e-9, 123456789.123456789, 5e-324, 1.7976931348623157e308, -0.000123, 299792458.0, 2.5e10};
  int ok = 0;
  for (double v : vals) {
    const std::string t = IfcShortestReal(v);
    if (std::strtod(t.c_str(), nullptr) == v && t.size() <= 24) ++ok;
  }
  Check(ok == 9, "real text: nine values read back as the same double");
  // values in a hand-written file: every typed value kind
  const std::string file =
      "ISO-10303-21;\nHEADER;\nFILE_DESCRIPTION(('x'),'2;1');\nENDSEC;\nDATA;\n"
      "#1=IFCWALL('1aaaaaaaaaaaaaaaaaaaa1',$,'Wall ''A''; (B), C',$,$,$,$,$,$);\n"
      "#2=IFCPROPERTYSINGLEVALUE('L',$,IFCLABEL('lab'),$);\n"
      "#3=IFCPROPERTYSINGLEVALUE('T',$,IFCTEXT('a, b (c); d'),$);\n"
      "#4=IFCPROPERTYSINGLEVALUE('B1',$,IFCBOOLEAN(.T.),$);\n"
      "#5=IFCPROPERTYSINGLEVALUE('B2',$,IFCBOOLEAN(.F.),$);\n"
      "#6=IFCPROPERTYSINGLEVALUE('R1',$,IFCREAL(2.),$);\n"
      "#7=IFCPROPERTYSINGLEVALUE('R2',$,IFCREAL(1.E-05),$);\n"
      "#8=IFCPROPERTYSINGLEVALUE('I',$,IFCINTEGER(-7),$);\n"
      "#9=IFCPROPERTYSINGLEVALUE('U',$,$,$);\n"
      "#10=IFCPROPERTYSINGLEVALUE('M',$,IFCPOSITIVELENGTHMEASURE(0.5),$);\n"
      "#11=IFCPROPERTYSINGLEVALUE('ID',$,IFCIDENTIFIER('X-1'),$);\n"
      "#14=IFCPROPERTYSINGLEVALUE('W',$,IFCLENGTHMEASURE(abc),$);\n"
      "#12=IFCPROPERTYSET('0aaaaaaaaaaaaaaaaaaaa2',$,'P',$,(#2,#3,#4,#5,#6,#7,#8,#9,#10,#11,#14));\n"
      "#13=IFCRELDEFINESBYPROPERTIES('0aaaaaaaaaaaaaaaaaaaa3',$,$,$,(#1),#12);\n"
      "ENDSEC;\nEND-ISO-10303-21;\n";
  UpdElement e;
  e.global_id = "1aaaaaaaaaaaaaaaaaaaa1";
  e.name = "old";
  std::vector<UpdElement> p = {e};
  IfcUpdateReport rep;
  std::string err;
  Check(UpdateFromIfc(p, file, &rep, &err), "values: the hand-written file is read");
  const auto& pr = p[0].properties;
  Check(p[0].name == "Wall 'A'; (B), C" && rep.changed_names == 1, "values: the name with doubled quotes, a semicolon, parentheses and a comma is Wall 'A'; (B), C");
  Check(pr.at("P/L") == "lab" && pr.at("P/T") == "a, b (c); d" && pr.at("P/B1") == "true" && pr.at("P/B2") == "false", "values: label, text with comma, parentheses and semicolon, true, false");
  Check(pr.at("P/R1") == "2" && pr.at("P/R2") == "1e-05" && pr.at("P/I") == "-7" && pr.at("P/U") == "" && pr.at("P/M") == "0.5" && pr.at("P/ID") == "X-1" && pr.at("P/W") == "abc" && pr.size() == 11 && rep.changed_properties == 11,
        "values: reals 2. and 1.E-05 as 2 and 1e-05, integer -7, unset as empty, a length measure 0.5, an identifier, a measure with non-numeric text kept as it is; eleven properties");
  // a value that equals the project's text is not a change, a numerically equal but differently written text is
  UpdElement f;
  f.global_id = "1aaaaaaaaaaaaaaaaaaaa1";
  f.name = "Wall 'A'; (B), C";
  f.properties = {{"P/R1", "2"}, {"P/R2", "0.00001"}, {"P/L", "lab"}};
  std::vector<UpdElement> p2 = {f};
  Check(UpdateFromIfc(p2, file, &rep) && rep.changed_properties == 9 && p2[0].properties.at("P/R2") == "1e-05" && rep.changed_names == 0, "values: equal texts (2, lab) are no change; 0.00001 and 1e-05 are different texts, so that one is rewritten");
  // properties are keyed by set name: the same property name in two sets
  const std::string two =
      "ISO-10303-21;\nDATA;\n#1=IFCWALL('1aaaaaaaaaaaaaaaaaaaa1',$,$,$,$,$,$,$,$);\n#2=IFCPROPERTYSINGLEVALUE('N',$,IFCLABEL('a'),$);\n#3=IFCPROPERTYSINGLEVALUE('N',$,IFCLABEL('b'),$);\n"
      "#4=IFCPROPERTYSET('0aaaaaaaaaaaaaaaaaaaa2',$,'S1',$,(#2));\n#5=IFCPROPERTYSET('0aaaaaaaaaaaaaaaaaaaa3',$,'S2',$,(#3));\n#6=IFCRELDEFINESBYPROPERTIES('0aaaaaaaaaaaaaaaaaaaa4',$,$,$,(#1),#4);\n"
      "#7=IFCRELDEFINESBYPROPERTIES('0aaaaaaaaaaaaaaaaaaaa5',$,$,$,(#1),#5);\nENDSEC;\nEND-ISO-10303-21;\n";
  UpdElement g;
  g.global_id = "1aaaaaaaaaaaaaaaaaaaa1";
  g.name = "keep";
  std::vector<UpdElement> p3 = {g};
  Check(UpdateFromIfc(p3, two, &rep) && p3[0].properties.at("S1/N") == "a" && p3[0].properties.at("S2/N") == "b" && p3[0].name == "keep" && rep.changed_names == 0, "values: the same property name in two sets gives two keys; an unset name ($) leaves the name alone");
  // only a classification changes: the element counts as updated; the first of two project references of one system is the one replaced
  {
    const std::string one_cls =
        "ISO-10303-21;\nDATA;\n#1=IFCWALL('1aaaaaaaaaaaaaaaaaaaa1',$,'W',$,$,$,$,$,$);\n#2=IFCCLASSIFICATION('src','1',$,'Other',$,$,$);\n#3=IFCCLASSIFICATIONREFERENCE($,'5','Five',#2,$,$);\n"
        "#4=IFCRELASSOCIATESCLASSIFICATION('0aaaaaaaaaaaaaaaaaaaa2',$,$,$,(#1),#3);\nENDSEC;\nEND-ISO-10303-21;\n";
    UpdElement k;
    k.global_id = "1aaaaaaaaaaaaaaaaaaaa1";
    k.name = "W";
    k.classifications = {{"Other", "9", "x"}, {"Other", "10", "y"}, {"Third", "1", "z"}};
    std::vector<UpdElement> pk = {k};
    Check(UpdateFromIfc(pk, one_cls, &rep) && rep.updated == 1 && rep.changed_classifications == 1 && rep.changed_properties == 0 && rep.changed_names == 0 && pk[0].classifications.size() == 3 && pk[0].classifications[0].identification == "5" &&
              pk[0].classifications[0].name == "Five" && pk[0].classifications[1].identification == "10" && pk[0].classifications[2].system == "Third",
          "values: a classification alone makes the element updated; of two references of one system the first is replaced, the other and the third system stay");
    pk[0].classifications[0] = {"Other", "5", "Five"};
    Check(UpdateFromIfc(pk, one_cls, &rep) && rep.updated == 0 && rep.changed_classifications == 0, "values: the same reference again is no change");
    pk[0].classifications[0] = {"Other", "5", "Other name"};
    Check(UpdateFromIfc(pk, one_cls, &rep) && rep.changed_classifications == 1 && pk[0].classifications[0].name == "Five", "values: a reference that differs only in its name is replaced");
  }
  // an entity with exactly three attributes has a name; empty statements and blank lines in DATA are skipped
  {
    const std::string three =
        "ISO-10303-21;\nDATA;\n\n#1=IFCZONE('1aaaaaaaaaaaaaaaaaaaa1',$,'Zone A');\n;\n   ;\n#2=IFCZONE('1bbbbbbbbbbbbbbbbbbbb2','x');\nENDSEC;\nEND-ISO-10303-21;\n";
    UpdElement z;
    z.global_id = "1aaaaaaaaaaaaaaaaaaaa1";
    z.name = "old";
    UpdElement z2;
    z2.global_id = "1bbbbbbbbbbbbbbbbbbbb2";
    z2.name = "keep";
    std::vector<UpdElement> pz = {z, z2};
    Check(UpdateFromIfc(pz, three, &rep) && pz[0].name == "Zone A" && pz[1].name == "keep" && rep.matched == 2 && rep.changed_names == 1, "values: three attributes carry the name; two attributes carry none; empty statements are skipped");
  }
  // an empty list of related objects relates nothing; an empty property list defines no property
  {
    const std::string empty_lists =
        "ISO-10303-21;\nDATA;\n#1=IFCWALL('1aaaaaaaaaaaaaaaaaaaa1',$,'E',$,$,$,$,$,$);\n#2=IFCPROPERTYSET('0aaaaaaaaaaaaaaaaaaaa2',$,'S',$,());\n#3=IFCRELDEFINESBYPROPERTIES('0aaaaaaaaaaaaaaaaaaaa3',$,$,$,(#1),#2);\n"
        "#4=IFCPROPERTYSINGLEVALUE('N',$,IFCLABEL('x'),$);\n#5=IFCPROPERTYSET('0aaaaaaaaaaaaaaaaaaaa4',$,'T',$,(#4));\n#6=IFCRELDEFINESBYPROPERTIES('0aaaaaaaaaaaaaaaaaaaa5',$,$,$,( ),#5);\nENDSEC;\nEND-ISO-10303-21;\n";
    UpdElement q;
    q.global_id = "1aaaaaaaaaaaaaaaaaaaa1";
    q.name = "E";
    std::vector<UpdElement> pq = {q};
    Check(UpdateFromIfc(pq, empty_lists, &rep) && pq[0].properties.empty() && rep.changed_properties == 0 && rep.matched == 1, "values: an empty property list and an empty list of related objects are accepted and relate nothing");
  }
  // a classification reference without a classification has the system ""; entities over several lines
  const std::string cls =
      "ISO-10303-21;\nDATA;\n#1=IFCWALL('1aaaaaaaaaaaaaaaaaaaa1',$,'W',$,$,$,$,$,$);\n#2=IFCCLASSIFICATIONREFERENCE($,'10.1','Walls',$,$,$);\n"
      "#3=IFCRELASSOCIATESCLASSIFICATION('0aaaaaaaaaaaaaaaaaaaa2',$,$,$,\n  (#1),\n  #2);\nENDSEC;\nEND-ISO-10303-21;\n";
  UpdElement h;
  h.global_id = "1aaaaaaaaaaaaaaaaaaaa1";
  h.name = "W";
  h.classifications = {{"Other", "9", "x"}};
  std::vector<UpdElement> p4 = {h};
  Check(UpdateFromIfc(p4, cls, &rep) && p4[0].classifications.size() == 2 && p4[0].classifications[1].system.empty() && p4[0].classifications[1].identification == "10.1" && p4[0].classifications[1].name == "Walls" && rep.changed_classifications == 1,
        "values: a reference without a classification has the empty system and is added next to the project's other system; a relation over three lines is read");
}

D8_EXTRA_TEST(Sq19InteropIfcUpdateRefusals) {
  using d8test::Check;
  const std::string good = WriteIfc4(Model(true));
  std::vector<UpdElement> p = Project();
  Check(UpdateFromIfc(p, good), "refusals: the good file is accepted (control)");
  struct Bad {
    std::string text;
    const char* what;
  };
  std::string no_end = good;
  no_end.erase(no_end.find("ENDSEC;\nEND-ISO"));
  std::string odd_line = good;
  odd_line.insert(odd_line.find("DATA;\n") + 6, "this is not an entity;\n");
  std::string dangling = good;
  const size_t rel = dangling.find("IFCRELDEFINESBYPROPERTIES(");
  const size_t close = dangling.find(");", rel);
  dangling.replace(dangling.rfind(",#", close) + 1, close - dangling.rfind(",#", close) - 1, "#99999");
  std::string missing_prop = good;
  const size_t ps = missing_prop.find("IFCPROPERTYSET(");
  const size_t lp = missing_prop.find(",(#", ps);
  missing_prop.insert(lp + 2, "#99998,");
  std::string no_ref = good;
  const size_t cr = no_ref.find("IFCRELASSOCIATESCLASSIFICATION(");
  const size_t ce = no_ref.find(");", cr);
  no_ref.replace(no_ref.rfind(",#", ce) + 1, ce - no_ref.rfind(",#", ce) - 1, "#99997");
  std::string bad_ref = good;
  const size_t rr = bad_ref.find("IFCRELDEFINESBYPROPERTIES(");
  const size_t re = bad_ref.find(");", rr);
  bad_ref.insert(re, "x");  // the last reference of the relation becomes "#NNx"
  std::string no_hash = good;
  no_hash.replace(no_hash.find("\n#1="), 5, "\n1=");
  std::string short_rel = good;
  short_rel.insert(short_rel.find("ENDSEC;\nEND-ISO"), "#999=IFCRELASSOCIATESCLASSIFICATION('0aaaaaaaaaaaaaaaaaaaa9',$,$,$,(#1));\n");
  std::string short_rel2 = good;
  short_rel2.insert(short_rel2.find("ENDSEC;\nEND-ISO"), "#999=IFCRELDEFINESBYPROPERTIES('0aaaaaaaaaaaaaaaaaaaa9',$,$,$,(#1));\n");
  std::string short_prop = good;
  short_prop.insert(short_prop.find("ENDSEC;\nEND-ISO"), "#998=IFCPROPERTYSINGLEVALUE('N',$);\n#999=IFCPROPERTYSET('0aaaaaaaaaaaaaaaaaaaa9',$,'S',$,(#998));\n#1000=IFCRELDEFINESBYPROPERTIES('0aaaaaaaaaaaaaaaaaaaa8',$,$,$,(#1),#999);\n");
  const Bad bad[] = {{"", "empty text"},
                     {short_prop, "a property with two attributes"},
                     {bad_ref, "a reference with a letter after the digits"},
                     {no_hash, "an entity line without the hash"},
                     {short_rel, "a classification relation with five attributes"},
                     {short_rel2, "a property relation with five attributes"},
                     {"hello", "not STEP"},
                     {"ISO-10303-21;\nHEADER;\nENDSEC;\n", "no DATA"},
                     {no_end, "no ENDSEC"},
                     {odd_line, "a line that is not an entity"},
                     {dangling, "a relation that points at nothing"},
                     {missing_prop, "a property set that lists a missing property"},
                     {no_ref, "a classification relation that points at nothing"}};
  for (const Bad& b : bad) {
    std::vector<UpdElement> q = Project();
    const std::vector<UpdElement> before = q;
    IfcUpdateReport rep;
    rep.updated = 77;
    std::string err;
    bool same = true;
    const bool ok = UpdateFromIfc(q, b.text, &rep, &err);
    for (size_t i = 0; i < q.size(); ++i) same = same && SameEl(q[i], before[i]);
    Check(!ok && !err.empty() && same && rep.updated == 77, (std::string("update refused, project untouched: ") + b.what).c_str());
  }
}
