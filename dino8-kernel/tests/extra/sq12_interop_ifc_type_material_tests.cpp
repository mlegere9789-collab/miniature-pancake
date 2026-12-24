// SQ12 interop squad: IFC predefined type and material layer sets written by dino8::kernel::WriteIfc4.
//
// Rows: D8-REVIT-CENSUS-2414 (IFC export: IfcExportType, parameter that sets the predefined type) -> Sq12InteropIfcPredefinedType
//       D8-ARCHICAD-IFC-0009 (composites as material layer sets / material lists)               -> Sq12InteropIfcMaterialLayers
//
// ORACLE. EXPRESS of IFC4 (ISO 16739-1:2018) and IFC2x3 TC1.
//  PredefinedType enumerations (IFC4): IfcWallTypeEnum MOVABLE PARAPET PARTITIONING PLUMBINGWALL SHEAR SOLIDWALL STANDARD POLYGONAL ELEMENTEDWALL
//   USERDEFINED NOTDEFINED; IfcSlabTypeEnum FLOOR ROOF LANDING BASESLAB USERDEFINED NOTDEFINED; IfcColumnTypeEnum COLUMN PILASTER USERDEFINED NOTDEFINED;
//   IfcBeamTypeEnum BEAM JOIST HOLLOWCORE LINTEL SPANDREL T_BEAM USERDEFINED NOTDEFINED; IfcCoveringTypeEnum CEILING FLOORING CLADDING ROOFING MOLDING
//   SKIRTINGBOARD INSULATION MEMBRANE SLEEVING WRAPPING USERDEFINED NOTDEFINED; IfcMemberTypeEnum BRACE CHORD COLLAR MEMBER MULLION PLATE POST PURLIN RAFTER
//   STRINGER STRUT STUD USERDEFINED NOTDEFINED; IfcPlateTypeEnum CURTAIN_PANEL SHEET USERDEFINED NOTDEFINED. The attribute is the 9th (index 8) of these
//   entities in IFC4 (GlobalId, OwnerHistory, Name, Description, ObjectType, ObjectPlacement, Representation, Tag, PredefinedType). IFC2x3: only IfcSlab
//   (FLOOR ROOF LANDING BASESLAB USERDEFINED NOTDEFINED) and IfcCovering carry it; IfcWall, IfcColumn and IfcBeam have 8 attributes and no type. The writer
//   offers every item except USERDEFINED (which needs an ObjectType text).
//  Materials: IFC4 IfcMaterial(Name, Description, Category) 3; IfcMaterialLayer(Material, LayerThickness, IsVentilated, Name, Description, Category,
//   Priority) 7; IfcMaterialLayerSet(MaterialLayers, LayerSetName, Description) 3; IfcMaterialLayerSetUsage(ForLayerSet, LayerSetDirection, DirectionSense,
//   OffsetFromReferenceLine, ReferenceExtent) 5; IfcMaterialList(Materials) 1; IfcRelAssociatesMaterial(GlobalId, OwnerHistory, Name, Description,
//   RelatedObjects, RelatingMaterial) 6. IFC2x3: IfcMaterial 1, IfcMaterialLayer 3, IfcMaterialLayerSet 2, IfcMaterialLayerSetUsage 4. The layers of a set
//   are listed from the reference side in the direction of the usage, so for a wall whose profile is centred on its reference line (thickness T along local
//   y, AXIS2, sense POSITIVE) the offset from the reference line is -T/2, and for a slab (extruded along local z from its top face, AXIS3) it is 0.
//
// Clauses of Sq12InteropIfcPredefinedType:
//  t1 for each of the seven classes and every item of its IFC4 enumeration (all but USERDEFINED), in any letter case, the attribute 8 is that item;
//  t2 the default without a predefined_type is unchanged (.STANDARD. wall, .FLOOR. slab, .COLUMN., .BEAM.);
//  t3 an item of another class's enumeration (SOLIDWALL on a slab, FLOOR on a wall, CEILING on a beam), USERDEFINED, a misspelled and an empty... item:
//     the default is written and the report names the element (class override: the item is checked against the overriding class);
//  t4 IfcPredefinedTypeSupported over the cross product of the seven classes and the union of all items agrees with the enumerations above, also for the
//     class name in lower case, and is false for IfcFooting (not offered) and for an unknown class;
//  t5 IFC2x3: a slab accepts its four items (and refuses WALL items), IfcCovering by override has no item offered, and a wall with SOLIDWALL stays at 8
//     attributes with the report line;
//  t6 an overridden element (IfcCovering with CEILING, IfcMember with MULLION, IfcPlate with SHEET) writes the item of the overriding class.
// Clauses of Sq12InteropIfcMaterialLayers:
//  l1 a 3-layer wall (brick 0.1, air 0.05, brick 0.1, wall thickness 0.25): 3 IfcMaterialLayer in that order with those thicknesses, one IfcMaterialLayerSet
//     naming the wall, one usage with AXIS2, POSITIVE, offset -0.125, one IfcRelAssociatesMaterial from the wall to the usage;
//  l2 the same material name shares one IfcMaterial (brick, air: two materials for three layers) also across two elements;
//  l3 a slab is written with AXIS3 and offset 0.0 (sum of layers = depth);
//  l4 refusals, each reported and writing no material for the element: layer sum 2e-6 above the thickness, 2e-6 below, a zero-thickness layer, a negative
//     one, a layer without a name; layers on a column or a beam;
//  l5 the sum tolerance is 1e-6: sums 5e-7 off are written (negative control for l4);
//  l6 material_list writes one IfcMaterialList of the distinct material names in order of first use and no layer set, for a wall and for a column;
//     material_list without a named material is reported and writes nothing;
//  l7 an element without layers writes no material entity at all;
//  l8 IFC2x3 attribute counts (IfcMaterial 1, IfcMaterialLayer 3, IfcMaterialLayerSet 2, IfcMaterialLayerSetUsage 4) and IFC4 counts (3, 7, 3, 5, list 1,
//     relation 6) hold, every reference resolves and all GlobalIds are unique.
// ============================================================================================================================================
#include <cctype>
#include <cstdio>
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "sq12_interop_ifc_support.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;
using namespace sq12i;
using sq8i::SplitArgs;

bool Report(const std::vector<std::string>& r, const std::string& needle) {
  for (const std::string& l : r)
    if (l.find(needle) != std::string::npos) return true;
  return false;
}

std::vector<std::string> Words(const std::string& s) {
  std::vector<std::string> w;
  std::string cur;
  for (char c : s) {
    if (c == ' ') {
      if (!cur.empty()) w.push_back(cur);
      cur.clear();
    } else {
      cur.push_back(c);
    }
  }
  if (!cur.empty()) w.push_back(cur);
  return w;
}

struct ClassEnum {
  const char* cls;
  IfcElementKind kind;  // the kind whose class this is (when it is one of the four), else Wall with an override
  bool override;
  const char* items;
};
const ClassEnum kEnums[] = {
    {"IFCWALL", IfcElementKind::Wall, false, "MOVABLE PARAPET PARTITIONING PLUMBINGWALL SHEAR SOLIDWALL STANDARD POLYGONAL ELEMENTEDWALL USERDEFINED NOTDEFINED"},
    {"IFCSLAB", IfcElementKind::Slab, false, "FLOOR ROOF LANDING BASESLAB USERDEFINED NOTDEFINED"},
    {"IFCCOLUMN", IfcElementKind::Column, false, "COLUMN PILASTER USERDEFINED NOTDEFINED"},
    {"IFCBEAM", IfcElementKind::Beam, false, "BEAM JOIST HOLLOWCORE LINTEL SPANDREL T_BEAM USERDEFINED NOTDEFINED"},
    {"IFCCOVERING", IfcElementKind::Slab, true, "CEILING FLOORING CLADDING ROOFING MOLDING SKIRTINGBOARD INSULATION MEMBRANE SLEEVING WRAPPING USERDEFINED NOTDEFINED"},
    {"IFCMEMBER", IfcElementKind::Beam, true, "BRACE CHORD COLLAR MEMBER MULLION PLATE POST PURLIN RAFTER STRINGER STRUT STUD USERDEFINED NOTDEFINED"},
    {"IFCPLATE", IfcElementKind::Slab, true, "CURTAIN_PANEL SHEET USERDEFINED NOTDEFINED"},
};

std::string Lower(std::string s) {
  for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

// The PredefinedType attribute text of the single element entity "E" written for `e` (the empty string when the element has fewer than 9 attributes).
std::string TypeOf(const IfcElementSpec& e, IfcSchema sc, std::vector<std::string>* rep, size_t* attrs = nullptr, std::string* cls = nullptr) {
  IfcModelSpec m;
  m.schema = sc;
  IfcStoreySpec st;
  st.name = "L";
  st.elements.push_back(e);
  m.storeys.push_back(st);
  const File f = Parse(WriteIfc4(m, rep));
  const int id = ElementId(f.ents, e.name);
  if (id < 0) return "?";
  const sq8i::Entity& en = f.ents.at(id);
  if (attrs) *attrs = en.args.size();
  if (cls) *cls = en.name;
  return en.args.size() >= 9 ? en.args[8] : std::string();
}

}  // namespace

D8_EXTRA_TEST(Sq12InteropIfcPredefinedType) {
  // t1, t6: every item of every class.
  size_t checked = 0, good = 0;
  for (const ClassEnum& ce : kEnums) {
    for (const std::string& item : Words(ce.items)) {
      if (item == "USERDEFINED") continue;
      IfcElementSpec e = Elem(ce.kind, "E", 1, 1, 1);
      if (ce.override) e.ifc_class = ce.cls;
      e.predefined_type = (checked % 2) ? Lower(item) : item;
      std::vector<std::string> rep;
      std::string cls;
      const std::string got = TypeOf(e, IfcSchema::Ifc4, &rep, nullptr, &cls);
      ++checked;
      if (got == "." + item + "." && cls == ce.cls && rep.empty()) ++good;
      else std::fprintf(stderr, "predefined type: %s %s -> %s (%s)\n", ce.cls, item.c_str(), got.c_str(), cls.c_str());
    }
  }
  d8test::Check(checked == 52, "predefined type t1: 52 (class, item) pairs were tried (10 wall, 5 slab, 3 column, 7 beam, 11 covering, 13 member, 3 plate)");
  d8test::Check(good == checked, "predefined type t1: every item of every class enumeration is written as that item, in either letter case, with the class kept");

  // t2: defaults.
  size_t a = 0;
  d8test::Check(TypeOf(Elem(IfcElementKind::Wall, "E", 1, 1, 1), IfcSchema::Ifc4, nullptr, &a) == ".STANDARD." && a == 9, "predefined type t2: a wall without a type is .STANDARD.");
  d8test::Check(TypeOf(Elem(IfcElementKind::Slab, "E", 1, 1, 1), IfcSchema::Ifc4, nullptr) == ".FLOOR.", "predefined type t2: a slab without a type is .FLOOR.");
  d8test::Check(TypeOf(Elem(IfcElementKind::Column, "E", 1, 1, 1), IfcSchema::Ifc4, nullptr) == ".COLUMN.", "predefined type t2: a column without a type is .COLUMN.");
  d8test::Check(TypeOf(Elem(IfcElementKind::Beam, "E", 1, 1, 1), IfcSchema::Ifc4, nullptr) == ".BEAM.", "predefined type t2: a beam without a type is .BEAM.");
  IfcElementSpec ov = Elem(IfcElementKind::Slab, "E", 1, 1, 1);
  ov.ifc_class = "IfcCovering";
  d8test::Check(TypeOf(ov, IfcSchema::Ifc4, nullptr) == "$", "predefined type t2: an overridden class without a type has it unset ($)");

  // t3: refusals.
  struct Bad {
    IfcElementKind k;
    const char* cls;
    const char* item;
  };
  const Bad bads[] = {{IfcElementKind::Slab, "", "SOLIDWALL"}, {IfcElementKind::Wall, "", "FLOOR"}, {IfcElementKind::Beam, "", "CEILING"}, {IfcElementKind::Wall, "", "USERDEFINED"},
                      {IfcElementKind::Wall, "", "SOLID WALL"}, {IfcElementKind::Column, "", "COLUMNS"}, {IfcElementKind::Slab, "IfcCovering", "FLOOR"},
                      {IfcElementKind::Slab, "IfcPlate", "CEILING"}, {IfcElementKind::Beam, "IfcMember", "BEAM"}};
  size_t refused = 0;
  for (const Bad& b : bads) {
    IfcElementSpec e = Elem(b.k, "E", 1, 1, 1);
    e.ifc_class = b.cls;
    e.predefined_type = b.item;
    std::vector<std::string> rep;
    const std::string got = TypeOf(e, IfcSchema::Ifc4, &rep);
    const std::string def = std::string(b.cls).empty() ? (b.k == IfcElementKind::Wall ? ".STANDARD." : b.k == IfcElementKind::Slab ? ".FLOOR." : b.k == IfcElementKind::Column ? ".COLUMN." : ".BEAM.") : "$";
    if (got == def && Report(rep, "'E'")) ++refused;
    else std::fprintf(stderr, "predefined type refusal: %s %s -> %s\n", b.cls, b.item, got.c_str());
  }
  d8test::Check(refused == sizeof bads / sizeof bads[0], "predefined type t3: an item of another class, USERDEFINED, a split or a plural item write the default and are reported");
  // The empty type is no request.
  IfcElementSpec emp = Elem(IfcElementKind::Wall, "E", 1, 1, 1);
  std::vector<std::string> rep0;
  d8test::Check(TypeOf(emp, IfcSchema::Ifc4, &rep0) == ".STANDARD." && rep0.empty(), "predefined type t3: an empty predefined_type is no request and no report");

  // t4: the support query against the enumerations.
  size_t agree = 0, total = 0;
  std::set<std::string> uni;
  for (const ClassEnum& ce : kEnums)
    for (const std::string& w : Words(ce.items)) uni.insert(w);
  uni.insert("NOTANITEM");
  for (const ClassEnum& ce : kEnums) {
    const std::vector<std::string> its = Words(ce.items);
    for (const std::string& u : uni) {
      bool in = false;
      for (const std::string& w : its) in = in || w == u;
      const bool want = in && u != "USERDEFINED";
      ++total;
      if (IfcPredefinedTypeSupported(ce.cls, u, IfcSchema::Ifc4) == want && IfcPredefinedTypeSupported(Lower(ce.cls), Lower(u), IfcSchema::Ifc4) == want) ++agree;
    }
  }
  d8test::Check(total > 100 && agree == total, "predefined type t4: IfcPredefinedTypeSupported agrees with the enumerations for the class x item cross product, in either letter case");
  d8test::Check(!IfcPredefinedTypeSupported("IFCFOOTING", "PAD_FOOTING", IfcSchema::Ifc4) && !IfcPredefinedTypeSupported("IFCNOTHING", "FLOOR", IfcSchema::Ifc4) &&
                    !IfcPredefinedTypeSupported("IFCSLAB", "", IfcSchema::Ifc4),
                "predefined type t4: IfcFooting, an unknown class and the empty item are not offered");

  // t5: IFC2x3.
  size_t ok23 = 0;
  for (const char* item : {"FLOOR", "ROOF", "LANDING", "BASESLAB", "NOTDEFINED"}) {
    IfcElementSpec e = Elem(IfcElementKind::Slab, "E", 1, 1, 1);
    e.predefined_type = item;
    std::vector<std::string> rep;
    if (TypeOf(e, IfcSchema::Ifc2x3, &rep) == std::string(".") + item + "." && rep.empty()) ++ok23;
  }
  d8test::Check(ok23 == 5, "predefined type t5: an IFC2x3 slab takes FLOOR ROOF LANDING BASESLAB NOTDEFINED");
  IfcElementSpec s23 = Elem(IfcElementKind::Slab, "E", 1, 1, 1);
  s23.predefined_type = "SOLIDWALL";
  std::vector<std::string> r23;
  d8test::Check(TypeOf(s23, IfcSchema::Ifc2x3, &r23) == ".FLOOR." && !r23.empty(), "predefined type t5: an IFC2x3 slab refuses a wall item and keeps .FLOOR.");
  IfcElementSpec w23 = Elem(IfcElementKind::Wall, "E", 1, 1, 1);
  w23.predefined_type = "SOLIDWALL";
  std::vector<std::string> rw23;
  size_t aw = 0;
  const std::string tw = TypeOf(w23, IfcSchema::Ifc2x3, &rw23, &aw);
  d8test::Check(aw == 8 && tw.empty() && !rw23.empty(), "predefined type t5: an IFC2x3 wall has no predefined type: still 8 attributes, reported");
  IfcElementSpec c23 = Elem(IfcElementKind::Slab, "E", 1, 1, 1);
  c23.ifc_class = "IfcCovering";
  c23.predefined_type = "CEILING";
  std::vector<std::string> rc23;
  d8test::Check(TypeOf(c23, IfcSchema::Ifc2x3, &rc23) == "$" && !rc23.empty(), "predefined type t5: an IFC2x3 covering is not offered a type (kept $, reported)");
  d8test::Check(IfcPredefinedTypeSupported("IfcSlab", "roof", IfcSchema::Ifc2x3) && !IfcPredefinedTypeSupported("IfcWall", "STANDARD", IfcSchema::Ifc2x3) &&
                    !IfcPredefinedTypeSupported("IfcColumn", "COLUMN", IfcSchema::Ifc2x3),
                "predefined type t5: the query says slab yes, wall and column no in IFC2x3");
}

namespace {

struct Mat {
  File f;
  std::vector<std::string> rep;
};

Mat WriteOne(const IfcElementSpec& e, IfcSchema sc = IfcSchema::Ifc4) {
  IfcModelSpec m;
  m.schema = sc;
  IfcStoreySpec st;
  st.name = "L";
  st.elements.push_back(e);
  m.storeys.push_back(st);
  Mat r;
  r.f = Parse(WriteIfc4(m, &r.rep));
  return r;
}

IfcElementSpec Wall3() {
  IfcElementSpec w = Elem(IfcElementKind::Wall, "W", 4, 0.25, 3);
  w.layers = {{"Brick", 0.1}, {"Air", 0.05}, {"Brick", 0.1}};
  return w;
}

int Cnt(const Mat& m, const char* n) { return static_cast<int>(IdsOf(m.f.ents, n).size()); }

}  // namespace

D8_EXTRA_TEST(Sq12InteropIfcMaterialLayers) {
  // l1, l2, l8 (IFC4 counts).
  const Mat m = WriteOne(Wall3());
  d8test::Check(m.f.ok && RefsResolve(m.f), "layers: the IFC4 file is well formed and every reference resolves");
  d8test::Check(Cnt(m, "IFCMATERIALLAYER") == 3 && Cnt(m, "IFCMATERIALLAYERSET") == 1 && Cnt(m, "IFCMATERIALLAYERSETUSAGE") == 1 && Cnt(m, "IFCRELASSOCIATESMATERIAL") == 1,
                "layers l1: three layers, one layer set, one usage, one association");
  d8test::Check(Cnt(m, "IFCMATERIAL") == 2 && Cnt(m, "IFCMATERIALLIST") == 0, "layers l2: brick, air, brick share two IfcMaterial and there is no material list");
  const std::vector<int> ls = IdsOf(m.f.ents, "IFCMATERIALLAYERSET");
  if (ls.size() == 1) {
    const sq8i::Entity& set = m.f.ents.at(ls[0]);
    d8test::Check(set.args.size() == 3 && Unquote(set.args[1]) == "W" && set.args[2] == "$", "layers l1: the layer set (3 attributes in IFC4) is named after the wall");
    const std::vector<int> lay = RefList(set.args[0]);
    d8test::Check(lay.size() == 3, "layers l1: the set lists three layers");
    const double want[3] = {0.1, 0.05, 0.1};
    const char* names[3] = {"Brick", "Air", "Brick"};
    int good = 0;
    std::set<int> mats;
    for (size_t i = 0; i < lay.size() && i < 3; ++i) {
      const sq8i::Entity& l = m.f.ents.at(lay[i]);
      const auto mt = m.f.ents.find(RefId(l.args[0]));
      mats.insert(RefId(l.args[0]));
      if (l.args.size() == 7 && Near(Real(l.args[1]), want[i], 1e-12) && mt != m.f.ents.end() && mt->second.name == "IFCMATERIAL" && mt->second.args.size() == 3 &&
          Unquote(mt->second.args[0]) == names[i] && l.args[2] == "$" && l.args[3] == "$" && l.args[6] == "$")
        ++good;
    }
    d8test::Check(good == 3, "layers l1: layers in order brick 0.1, air 0.05, brick 0.1 with the materials by name (7 attributes in IFC4)");
    d8test::Check(mats.size() == 2, "layers l2: the two brick layers point at the same material entity");
    const std::vector<int> us = IdsOf(m.f.ents, "IFCMATERIALLAYERSETUSAGE");
    if (us.size() == 1) {
      const sq8i::Entity& u = m.f.ents.at(us[0]);
      d8test::Check(u.args.size() == 5 && RefId(u.args[0]) == ls[0] && u.args[1] == ".AXIS2." && u.args[2] == ".POSITIVE." && Near(Real(u.args[3]), -0.125, 1e-12) && u.args[4] == "$",
                    "layers l1: the wall usage is AXIS2, POSITIVE, offset -0.125 (minus half of 0.25) with 5 attributes");
      const std::vector<int> rel = IdsOf(m.f.ents, "IFCRELASSOCIATESMATERIAL");
      const sq8i::Entity& r = m.f.ents.at(rel[0]);
      d8test::Check(r.args.size() == 6 && RefList(r.args[4]) == std::vector<int>({ElementId(m.f.ents, "W")}) && RefId(r.args[5]) == us[0], "layers l1: the association is from the wall to the usage");
    }
  } else {
    d8test::Check(false, "layers l1: one layer set");
  }

  // l2 across two elements, l8 unique ids.
  IfcModelSpec two;
  IfcStoreySpec st;
  st.name = "L";
  IfcElementSpec w2 = Wall3();
  w2.name = "W2";
  w2.layers = {{"Brick", 0.15}, {"Plaster", 0.1}};
  st.elements = {Wall3(), w2};
  two.storeys.push_back(st);
  const File ft = Parse(WriteIfc4(two));
  d8test::Check(IdsOf(ft.ents, "IFCMATERIAL").size() == 3 && IdsOf(ft.ents, "IFCMATERIALLAYERSET").size() == 2 && IdsOf(ft.ents, "IFCRELASSOCIATESMATERIAL").size() == 2,
                "layers l2: two walls with Brick, Air and Brick, Plaster share three materials, and have two sets and two associations");

  // l3: slab.
  IfcElementSpec slab = Elem(IfcElementKind::Slab, "S", 6, 4, 0.3);
  slab.layers = {{"Screed", 0.05}, {"Concrete", 0.25}};
  const Mat ms = WriteOne(slab);
  const std::vector<int> us = IdsOf(ms.f.ents, "IFCMATERIALLAYERSETUSAGE");
  d8test::Check(us.size() == 1 && ms.f.ents.at(us[0]).args[1] == ".AXIS3." && ms.f.ents.at(us[0]).args[2] == ".POSITIVE." && Near(Real(ms.f.ents.at(us[0]).args[3]), 0.0, 1e-12) &&
                    ms.f.ents.at(us[0]).args[3] == "0.",
                "layers l3: a slab usage is AXIS3, POSITIVE, offset 0.");

  // l4 / l5: refusals and the tolerance.
  auto refused = [&](IfcElementSpec e, const char* what) {
    const Mat r = WriteOne(e);
    d8test::Check(r.f.ok && Cnt(r, "IFCMATERIAL") == 0 && Cnt(r, "IFCMATERIALLAYER") == 0 && Cnt(r, "IFCRELASSOCIATESMATERIAL") == 0 && !r.rep.empty(), what);
  };
  IfcElementSpec e = Wall3();
  e.layers = {{"Brick", 0.1}, {"Air", 0.05}, {"Brick", 0.1 + 2e-6}};
  refused(e, "layers l4: a sum 2e-6 above the wall thickness writes no layer and is reported");
  e.layers = {{"Brick", 0.1}, {"Air", 0.05}, {"Brick", 0.1 - 2e-6}};
  refused(e, "layers l4: a sum 2e-6 below the wall thickness writes no layer and is reported");
  e.layers = {{"Brick", 0.15}, {"Air", 0.0}, {"Brick", 0.1}};
  refused(e, "layers l4: a layer of zero thickness is refused");
  e.layers = {{"Brick", 0.3}, {"Air", -0.05}};
  refused(e, "layers l4: a negative layer is refused although the sum is right");
  e.layers = {{"Brick", 0.1}, {"", 0.05}, {"Brick", 0.1}};
  refused(e, "layers l4: a layer without a name is refused");
  IfcElementSpec col = Elem(IfcElementKind::Column, "C", 0.4, 0.4, 3);
  col.layers = {{"Concrete", 3.0}};
  refused(col, "layers l4: a column has no layer structure: nothing written, reported");
  IfcElementSpec beam = Elem(IfcElementKind::Beam, "B", 0.2, 0.4, 5);
  beam.layers = {{"Timber", 5.0}};
  refused(beam, "layers l4: a beam has no layer structure either");
  IfcElementSpec near = Wall3();
  near.layers = {{"Brick", 0.1}, {"Air", 0.05}, {"Brick", 0.1 + 5e-7}};
  const Mat mn = WriteOne(near);
  d8test::Check(Cnt(mn, "IFCMATERIALLAYER") == 3 && mn.rep.empty(), "layers l5: a sum 5e-7 off the thickness is within the 1e-6 tolerance and written");
  IfcElementSpec nearlow = Wall3();
  nearlow.layers = {{"Brick", 0.1}, {"Air", 0.05}, {"Brick", 0.1 - 5e-7}};
  d8test::Check(Cnt(WriteOne(nearlow), "IFCMATERIALLAYER") == 3, "layers l5: a sum 5e-7 below the thickness is written too");

  // l6: material list.
  IfcElementSpec lw = Wall3();
  lw.material_list = true;
  const Mat ml = WriteOne(lw);
  const std::vector<int> lists = IdsOf(ml.f.ents, "IFCMATERIALLIST");
  d8test::Check(lists.size() == 1 && Cnt(ml, "IFCMATERIALLAYERSET") == 0 && Cnt(ml, "IFCMATERIALLAYER") == 0 && Cnt(ml, "IFCMATERIALLAYERSETUSAGE") == 0 && Cnt(ml, "IFCMATERIAL") == 2,
                "layers l6: material_list writes one material list of two materials and no layer set");
  if (lists.size() == 1) {
    const sq8i::Entity& l = ml.f.ents.at(lists[0]);
    const std::vector<int> mats = RefList(l.args[0]);
    d8test::Check(l.args.size() == 1 && mats.size() == 2 && Unquote(ml.f.ents.at(mats[0]).args[0]) == "Brick" && Unquote(ml.f.ents.at(mats[1]).args[0]) == "Air",
                  "layers l6: the list is Brick, Air (distinct names in order of first use)");
    const std::vector<int> rel = IdsOf(ml.f.ents, "IFCRELASSOCIATESMATERIAL");
    d8test::Check(rel.size() == 1 && RefId(ml.f.ents.at(rel[0]).args[5]) == lists[0], "layers l6: the element is associated with the list");
  }
  IfcElementSpec lc = Elem(IfcElementKind::Column, "C", 0.4, 0.4, 3);
  lc.layers = {{"Concrete", 3.0}, {"Steel", 0.1}};
  lc.material_list = true;
  const Mat mc = WriteOne(lc);
  d8test::Check(Cnt(mc, "IFCMATERIALLIST") == 1 && Cnt(mc, "IFCMATERIAL") == 2 && Cnt(mc, "IFCRELASSOCIATESMATERIAL") == 1, "layers l6: a column gets a material list too");
  IfcElementSpec le = Elem(IfcElementKind::Column, "C", 0.4, 0.4, 3);
  le.material_list = true;
  const Mat me = WriteOne(le);
  d8test::Check(Cnt(me, "IFCMATERIALLIST") == 0 && Cnt(me, "IFCMATERIAL") == 0 && !me.rep.empty(), "layers l6: a material list without a named material writes nothing and is reported");

  // l7: nothing for an element without layers.
  const Mat mp = WriteOne(Elem(IfcElementKind::Wall, "W", 4, 0.25, 3));
  d8test::Check(Cnt(mp, "IFCMATERIAL") + Cnt(mp, "IFCMATERIALLIST") + Cnt(mp, "IFCMATERIALLAYERSET") + Cnt(mp, "IFCRELASSOCIATESMATERIAL") == 0 && mp.rep.empty(), "layers l7: no layers, no material entity");

  // l8: IFC2x3 counts.
  const Mat m23 = WriteOne(Wall3(), IfcSchema::Ifc2x3);
  const std::vector<int> l23 = IdsOf(m23.f.ents, "IFCMATERIALLAYER");
  const std::vector<int> s23 = IdsOf(m23.f.ents, "IFCMATERIALLAYERSET");
  const std::vector<int> u23 = IdsOf(m23.f.ents, "IFCMATERIALLAYERSETUSAGE");
  const std::vector<int> mm23 = IdsOf(m23.f.ents, "IFCMATERIAL");
  d8test::Check(l23.size() == 3 && s23.size() == 1 && u23.size() == 1 && mm23.size() == 2 && m23.f.ents.at(l23[0]).args.size() == 3 && m23.f.ents.at(s23[0]).args.size() == 2 &&
                    m23.f.ents.at(u23[0]).args.size() == 4 && m23.f.ents.at(mm23[0]).args.size() == 1,
                "layers l8: IFC2x3 attribute counts IfcMaterialLayer 3, IfcMaterialLayerSet 2, IfcMaterialLayerSetUsage 4, IfcMaterial 1");
  d8test::Check(RefsResolve(m23.f) && m23.f.ents.at(u23[0]).args[1] == ".AXIS2." && Near(Real(m23.f.ents.at(u23[0]).args[3]), -0.125, 1e-12), "layers l8: IFC2x3 references resolve and the wall usage is the same as in IFC4");
  std::set<std::string> ids;
  size_t rooted = 0;
  for (const auto& kv : m.f.ents)
    if (!kv.second.args.empty() && kv.second.args[0].size() == 24 && kv.second.args[0][0] == '\'') {
      ++rooted;
      ids.insert(kv.second.args[0]);
    }
  d8test::Check(rooted == ids.size() && rooted > 8, "layers l8: every GlobalId in the file with layers is unique");
}
