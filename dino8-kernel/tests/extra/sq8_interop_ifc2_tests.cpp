// SQ8 interop squad: the IFC4 file structure and geometry, and the property sets, written by dino8::kernel::WriteIfc4.
//
// Rows: D8-RHINO-CENSUS-0340 (IFC file format)  -> Sq8InteropIfcFileStructureAndGeometry
//       D8-REVIT-CENSUS-2395 (IFC property sets) -> Sq8InteropIfcPropertySets
//
// ORACLE. ISO 10303-21 (STEP physical file) and the IFC4 schema (ISO 16739-1): HEADER with FILE_DESCRIPTION, FILE_NAME and FILE_SCHEMA(('IFC4'));
// IfcProject -> IfcSite -> IfcBuilding -> IfcBuildingStorey joined by IfcRelAggregates(GlobalId, OwnerHistory, Name, Description, RelatingObject,
// RelatedObjects); IfcLocalPlacement(PlacementRelTo, RelativePlacement) with IfcAxis2Placement3D(Location, Axis, RefDirection); a building element
// IfcWall / IfcSlab / IfcColumn / IfcBeam(GlobalId, OwnerHistory, Name, Description, ObjectType, ObjectPlacement, Representation, Tag, PredefinedType)
// whose body is IfcProductDefinitionShape -> IfcShapeRepresentation('Body', 'SweptSolid') -> IfcExtrudedAreaSolid(SweptArea, Position,
// ExtrudedDirection, Depth) over an IfcRectangleProfileDef(ProfileType, ProfileName, Position, XDim, YDim);
// IfcRelContainedInSpatialStructure(GlobalId, OwnerHistory, Name, Description, RelatedElements, RelatingStructure);
// IfcPropertySet(GlobalId, OwnerHistory, Name, Description, HasProperties) of IfcPropertySingleValue(Name, Description, NominalValue, Unit) attached by
// IfcRelDefinesByProperties. All expected numbers below are worked out by hand from the dimensions; the file is taken apart by the STEP scanner in
// sq8_interop_step.h (written for the tests).
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "dino8/kernel/ifc_writer.h"
#include "sq8_interop_step.h"
#include "test_registry.h"

namespace {

using dino8::kernel::IfcElementKind;
using dino8::kernel::IfcElementSpec;
using dino8::kernel::IfcModelSpec;
using dino8::kernel::IfcProperty;
using dino8::kernel::IfcPropertySetSpec;
using dino8::kernel::IfcStoreySpec;
using dino8::kernel::WriteIfc4;
using sq8i::Entity;
using sq8i::ParseStep;
using sq8i::RefId;
using sq8i::RefList;
using sq8i::SplitArgs;
using sq8i::Unquote;

bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol * std::max(1.0, std::fabs(b)); }
double Real(const std::string& s) { return std::strtod(s.c_str(), nullptr); }

// "(1.,2.5,0.)" -> {1, 2.5, 0}
std::vector<double> Tuple(const std::string& s) {
  std::vector<double> out;
  if (s.size() < 2 || s.front() != '(' || s.back() != ')') return out;
  for (const std::string& a : SplitArgs(s.substr(1, s.size() - 2))) out.push_back(Real(a));
  return out;
}

const Entity* Find(const std::map<int, Entity>& e, const std::string& name, const std::string& arg2 = "") {
  for (const auto& kv : e)
    if (kv.second.name == name && (arg2.empty() || (kv.second.args.size() > 2 && kv.second.args[2] == arg2))) return &kv.second;
  return nullptr;
}
const Entity* Get(const std::map<int, Entity>& e, const std::string& ref) {
  const auto it = e.find(RefId(ref));
  return it == e.end() ? nullptr : &it->second;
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

// the placement chain of an element entity: (location relative to the storey, Z direction, X direction)
struct Placement {
  bool ok = false;
  std::vector<double> loc, z, x;
  int rel_to = -1;
};
Placement PlacementOf(const std::map<int, Entity>& ents, const Entity& element) {
  Placement p;
  const Entity* lp = Get(ents, element.args[5]);
  if (!lp || lp->name != "IFCLOCALPLACEMENT" || lp->args.size() != 2) return p;
  p.rel_to = RefId(lp->args[0]);
  const Entity* ax = Get(ents, lp->args[1]);
  if (!ax || ax->name != "IFCAXIS2PLACEMENT3D" || ax->args.size() != 3) return p;
  const Entity *loc = Get(ents, ax->args[0]), *z = Get(ents, ax->args[1]), *x = Get(ents, ax->args[2]);
  if (!loc || !z || !x || loc->name != "IFCCARTESIANPOINT" || z->name != "IFCDIRECTION" || x->name != "IFCDIRECTION") return p;
  p.loc = Tuple(loc->args[0]);
  p.z = Tuple(z->args[0]);
  p.x = Tuple(x->args[0]);
  p.ok = p.loc.size() == 3 && p.z.size() == 3 && p.x.size() == 3;
  return p;
}

// Model: project / site / building with accents and a quote, two storeys (0 and 3 m), five elements.
//   Level 1: Wall W (origin (2.5, 1, 0), 5 x 0.2, height 2.4); Slab S (origin (3,2,0), axis (0,0,-1), 6 x 4, thickness 0.25)
//   Level 2 (elevation 3): Column C (origin (1,2,3.5), 0.4 x 0.3, height 3, axis_z (0,0,2) i.e. not unit, ref_x (3,0,1) i.e. not orthogonal, not unit)
//                           Beam B (origin (0,0,5.8), axis (1,0,0), ref_x (0,0,1), 0.2 x 0.4, length 5.5)
//   Expected placements relative to the storey: Wall (2.5,1,0) Z (0,0,1) X (1,0,0); Slab (3,2,0) Z (0,0,-1) X (1,0,0);
//   Column (1,2,0.5): Z = (0,0,2)/2 = (0,0,1); X = (3,0,1) - ((3,0,1).(0,0,1)) (0,0,1) = (3,0,0) -> (1,0,0);
//   Beam (0,0,5.8-3 = 2.8): Z (1,0,0) X (0,0,1)
IfcModelSpec Model() {
  IfcModelSpec m;
  m.project_name = "M\xC3\xBChle's plan";  // Muhle with u-umlaut, plus an apostrophe
  m.site_name = "Site";
  m.building_name = "Haus 1";
  m.file_name = "plan.ifc";
  m.timestamp = "2026-12-20T10:00:00";
  m.author = "Tester";
  IfcStoreySpec l1, l2;
  l1.name = "Level 1";
  l2.name = "Level 2";
  l2.elevation = 3.0;
  IfcElementSpec wall = Elem(IfcElementKind::Wall, "W", 5, 0.2, 2.4);
  wall.origin = {2.5, 1, 0};
  IfcElementSpec slab = Elem(IfcElementKind::Slab, "S", 6, 4, 0.25);
  slab.origin = {3, 2, 0};
  slab.axis_z = {0, 0, -1};
  IfcElementSpec col = Elem(IfcElementKind::Column, "C", 0.4, 0.3, 3);
  col.origin = {1, 2, 3.5};
  col.axis_z = {0, 0, 2};
  col.ref_x = {3, 0, 1};
  IfcElementSpec beam = Elem(IfcElementKind::Beam, "B", 0.2, 0.4, 5.5);
  beam.origin = {0, 0, 5.8};
  beam.axis_z = {1, 0, 0};
  beam.ref_x = {0, 0, 1};
  l1.elements = {wall, slab};
  l2.elements = {col, beam};
  m.storeys = {l1, l2};
  return m;
}

D8_EXTRA_TEST(Sq8InteropIfcFileStructureAndGeometry) {
  const std::string text = WriteIfc4(Model());
  // --- the STEP envelope
  d8test::Check(text.compare(0, 14, "ISO-10303-21;\n") == 0 && text.find("\nHEADER;\n") != std::string::npos && text.find("\nENDSEC;\nDATA;\n") != std::string::npos &&
                    text.size() > 30 && text.compare(text.size() - 26, 26, "ENDSEC;\nEND-ISO-10303-21;\n") == 0,
                "ISO-10303-21 envelope: HEADER section, ENDSEC, DATA section, ENDSEC, END-ISO-10303-21");
  const size_t fd = text.find("FILE_DESCRIPTION("), fn = text.find("FILE_NAME("), fs = text.find("FILE_SCHEMA(");
  d8test::Check(fd != std::string::npos && fn > fd && fs > fn, "the header entities come in the required order: FILE_DESCRIPTION, FILE_NAME, FILE_SCHEMA");
  d8test::Check(text.find("FILE_SCHEMA(('IFC4'));") != std::string::npos, "FILE_SCHEMA names IFC4");
  d8test::Check(text.find("FILE_NAME('plan.ifc','2026-12-20T10:00:00',('Tester'),(''),") != std::string::npos, "FILE_NAME carries the file name, the timestamp and the author");
  d8test::Check(text.find("FILE_DESCRIPTION(('ViewDefinition [CoordinationView]'),'2;1');") != std::string::npos, "FILE_DESCRIPTION declares the coordination view and implementation level 2;1");
  bool ok = false;
  const std::map<int, Entity> ents = ParseStep(text, ok);
  d8test::Check(ok, "every DATA line is `#id=NAME(args);`");
  // --- spatial structure
  const Entity* project = Find(ents, "IFCPROJECT");
  d8test::Check(project && project->args.size() == 9 && project->args[2] == "'M\\X2\\00FC\\X0\\hle''s plan'", "IfcProject has 9 attributes and the name Muhle's plan with the u-umlaut escaped \\X2\\00FC\\X0\\ and the quote doubled");
  const Entity* site = Find(ents, "IFCSITE");
  const Entity* building = Find(ents, "IFCBUILDING");
  const Entity *s1 = Find(ents, "IFCBUILDINGSTOREY", "'Level 1'"), *s2 = Find(ents, "IFCBUILDINGSTOREY", "'Level 2'");
  d8test::Check(site && building && s1 && s2 && site->args.size() == 14 && building->args.size() == 12 && s1->args.size() == 10, "site (14), building (12) and storey (10) attribute counts of the IFC4 schema");
  d8test::Check(s1 && s2 && Near(Real(s1->args[9]), 0.0) && Near(Real(s2->args[9]), 3.0), "storey Elevation attributes are 0 and 3");
  auto id_of = [&](const Entity* e) { return e ? e->id : -1; };
  bool agg_project = false, agg_site = false, agg_building = false;
  for (const auto& kv : ents) {
    const Entity& r = kv.second;
    if (r.name != "IFCRELAGGREGATES" || r.args.size() != 6) continue;
    const int rel = RefId(r.args[4]);
    const std::vector<int> kids = RefList(r.args[5]);
    if (rel == id_of(project) && kids == std::vector<int>({id_of(site)})) agg_project = true;
    if (rel == id_of(site) && kids == std::vector<int>({id_of(building)})) agg_site = true;
    if (rel == id_of(building) && kids == std::vector<int>({id_of(s1), id_of(s2)})) agg_building = true;
  }
  d8test::Check(agg_project && agg_site && agg_building, "IfcRelAggregates: project -> site, site -> building, building -> (Level 1, Level 2) in that order");
  // storey placement: relative to the building placement, location (0,0,elevation)
  auto storey_z = [&](const Entity* st) {
    const Placement p = PlacementOf(ents, *st);
    return p.ok ? p.loc[2] : -999.0;
  };
  d8test::Check(s1 && s2 && Near(storey_z(s1), 0.0) && Near(storey_z(s2), 3.0), "the storey placements sit at z = 0 and z = 3 (the elevation)");
  const Placement ps1 = s1 ? PlacementOf(ents, *s1) : Placement(), ps2 = s2 ? PlacementOf(ents, *s2) : Placement();
  // --- elements
  struct Want {
    const char* entity;
    const char* name;
    const Entity* storey;
    const char* predefined;
    double loc[3], z[3], x[3], xdim, ydim, depth;
  };
  const Want wants[4] = {
      {"IFCWALL", "'W'", s1, ".STANDARD.", {2.5, 1, 0}, {0, 0, 1}, {1, 0, 0}, 5, 0.2, 2.4},
      {"IFCSLAB", "'S'", s1, ".FLOOR.", {3, 2, 0}, {0, 0, -1}, {1, 0, 0}, 6, 4, 0.25},
      {"IFCCOLUMN", "'C'", s2, ".COLUMN.", {1, 2, 0.5}, {0, 0, 1}, {1, 0, 0}, 0.4, 0.3, 3},
      {"IFCBEAM", "'B'", s2, ".BEAM.", {0, 0, 2.8}, {1, 0, 0}, {0, 0, 1}, 0.2, 0.4, 5.5},
  };
  for (const Want& w : wants) {
    const std::string tag = std::string(w.entity) + ": ";
    const Entity* el = Find(ents, w.entity, w.name);
    d8test::Check(el && el->args.size() == 9, (tag + "written with the 9 IFC4 attributes").c_str());
    if (!el || el->args.size() != 9) continue;
    d8test::Check(el->args[8] == w.predefined, (tag + "PredefinedType " + w.predefined).c_str());
    const Placement p = PlacementOf(ents, *el);
    const Placement& sp = w.storey == s1 ? ps1 : ps2;
    d8test::Check(p.ok && sp.ok, (tag + "IfcLocalPlacement -> IfcAxis2Placement3D(point, direction, direction)").c_str());
    if (!p.ok) continue;
    // the element's placement is relative to its storey's placement
    const Entity* rel = Get(ents, "#" + std::to_string(p.rel_to));
    d8test::Check(rel && rel->name == "IFCLOCALPLACEMENT" && w.storey && RefId(w.storey->args[5]) == p.rel_to, (tag + "its placement is relative to its storey's placement").c_str());
    bool loc = true, zd = true, xd = true;
    for (int k = 0; k < 3; ++k) {
      loc = loc && Near(p.loc[static_cast<size_t>(k)], w.loc[k], 1e-9);
      zd = zd && Near(p.z[static_cast<size_t>(k)], w.z[k], 1e-9);
      xd = xd && Near(p.x[static_cast<size_t>(k)], w.x[k], 1e-9);
    }
    d8test::Check(loc, (tag + "location relative to the storey is the origin minus the elevation (hand values)").c_str());
    d8test::Check(zd && xd, (tag + "axis and reference direction are the normalised axis_z and the orthogonalised normalised ref_x (hand values)").c_str());
    // body: IfcProductDefinitionShape -> IfcShapeRepresentation('Body','SweptSolid') -> IfcExtrudedAreaSolid over the rectangle
    const Entity* shape = Get(ents, el->args[6]);
    const Entity* rep = shape && shape->name == "IFCPRODUCTDEFINITIONSHAPE" && shape->args.size() == 3 ? Get(ents, RefList(shape->args[2]).empty() ? "" : "#" + std::to_string(RefList(shape->args[2])[0])) : nullptr;
    d8test::Check(rep && rep->name == "IFCSHAPEREPRESENTATION" && rep->args.size() == 4 && rep->args[1] == "'Body'" && rep->args[2] == "'SweptSolid'", (tag + "the body is a Body / SweptSolid shape representation").c_str());
    if (!rep || rep->args.size() != 4) continue;
    const Entity* solid = RefList(rep->args[3]).empty() ? nullptr : Get(ents, "#" + std::to_string(RefList(rep->args[3])[0]));
    d8test::Check(solid && solid->name == "IFCEXTRUDEDAREASOLID" && solid->args.size() == 4, (tag + "one IfcExtrudedAreaSolid with 4 attributes").c_str());
    if (!solid || solid->args.size() != 4) continue;
    const Entity* dir = Get(ents, solid->args[2]);
    d8test::Check(dir && dir->name == "IFCDIRECTION" && Tuple(dir->args[0]) == std::vector<double>({0, 0, 1}), (tag + "extruded along local +z (0,0,1)").c_str());
    d8test::Check(Near(Real(solid->args[3]), w.depth), (tag + "the extrusion depth is the element depth").c_str());
    const Entity* prof = Get(ents, solid->args[0]);
    d8test::Check(prof && prof->name == "IFCRECTANGLEPROFILEDEF" && prof->args.size() == 5 && prof->args[0] == ".AREA." && Near(Real(prof->args[3]), w.xdim) && Near(Real(prof->args[4]), w.ydim),
                  (tag + "an area rectangle profile with XDim and YDim equal to x_dim and y_dim").c_str());
    // containment
    bool contained = false;
    for (const auto& kv : ents) {
      const Entity& r = kv.second;
      if (r.name != "IFCRELCONTAINEDINSPATIALSTRUCTURE" || r.args.size() != 6) continue;
      for (int rid : RefList(r.args[4]))
        if (rid == el->id) contained = RefId(r.args[5]) == id_of(w.storey);
    }
    d8test::Check(contained, (tag + "contained in the storey it was given for").c_str());
  }
  // --- units
  bool units = false;
  for (const auto& kv : ents)
    if (kv.second.name == "IFCUNITASSIGNMENT" && kv.second.args.size() == 1) {
      std::set<std::string> kinds;
      for (int u : RefList(kv.second.args[0])) {
        const auto it = ents.find(u);
        if (it != ents.end() && it->second.name == "IFCSIUNIT" && it->second.args.size() == 4) kinds.insert(it->second.args[1] + it->second.args[3]);
      }
      units = kinds == std::set<std::string>({".LENGTHUNIT..METRE.", ".AREAUNIT..SQUARE_METRE.", ".VOLUMEUNIT..CUBIC_METRE.", ".PLANEANGLEUNIT..RADIAN."});
    }
  d8test::Check(units, "the unit assignment is metre, square metre, cubic metre and radian");
  // --- determinism and a negative control: a different elevation changes the relative z of the same element
  d8test::Check(WriteIfc4(Model()) == text, "the same model writes the same bytes");
  {
    IfcModelSpec m2 = Model();
    m2.storeys[1].elevation = 2.0;  // the column at z = 3.5 is now 1.5 above its storey
    bool ok2 = false;
    const std::map<int, Entity> e2 = ParseStep(WriteIfc4(m2), ok2);
    const Entity* c2 = Find(e2, "IFCCOLUMN", "'C'");
    const Placement p2 = c2 ? PlacementOf(e2, *c2) : Placement();
    d8test::Check(ok2 && p2.ok && Near(p2.loc[2], 1.5), "negative control: with the storey at 2 m the column sits 1.5 m above it");
  }
  // an empty model is still a well formed file
  {
    bool ok3 = false;
    const std::map<int, Entity> e3 = ParseStep(WriteIfc4(IfcModelSpec()), ok3);
    d8test::Check(ok3 && Find(e3, "IFCPROJECT") && Find(e3, "IFCSITE") && Find(e3, "IFCBUILDING") && !Find(e3, "IFCBUILDINGSTOREY") && !Find(e3, "IFCWALL"), "a model with no storeys is a valid file with project, site and building only");
  }
}

D8_EXTRA_TEST(Sq8InteropIfcPropertySets) {
  // Wall W with two sets, Slab S with one, Column C with none.
  //   Pset_WallCommon: Reference (label "W-01"), FireRating (label "REI 60"), ThermalTransmittance (real 0.34)
  //   Pset_Custom: Note (label "it's \"ok\"") -> quote doubled
  //   Slab: Pset_SlabCommon: LoadBearing (label "TRUE"), Span (real 6.5)
  IfcModelSpec m;
  IfcStoreySpec st;
  st.name = "L";
  IfcElementSpec wall = Elem(IfcElementKind::Wall, "W", 5, 0.2, 2.4);
  wall.property_sets.push_back({"Pset_WallCommon", {{"Reference", "W-01", false, 0}, {"FireRating", "REI 60", false, 0}, {"ThermalTransmittance", "", true, 0.34}}});
  wall.property_sets.push_back({"Pset_Custom", {{"Note", "it's \"ok\"", false, 0}}});
  IfcElementSpec slab = Elem(IfcElementKind::Slab, "S", 6, 4, 0.25);
  slab.property_sets.push_back({"Pset_SlabCommon", {{"LoadBearing", "TRUE", false, 0}, {"Span", "", true, 6.5}}});
  IfcElementSpec col = Elem(IfcElementKind::Column, "C", 0.4, 0.3, 3);
  st.elements = {wall, slab, col};
  m.storeys = {st};
  bool ok = false;
  const std::map<int, Entity> ents = ParseStep(WriteIfc4(m), ok);
  d8test::Check(ok, "the file parses as STEP");
  struct Prop {
    std::string name, value;
  };
  struct Set {
    std::string name;
    std::vector<Prop> props;
    std::string guid;
  };
  // the property sets attached to an element, in file order
  auto sets_of = [&](const std::string& entity, const std::string& name) {
    std::vector<Set> out;
    const Entity* el = Find(ents, entity, name);
    if (!el) return out;
    for (const auto& kv : ents) {
      const Entity& r = kv.second;
      if (r.name != "IFCRELDEFINESBYPROPERTIES" || r.args.size() != 6) continue;
      if (RefList(r.args[4]) != std::vector<int>({el->id})) continue;
      const Entity* def = Get(ents, r.args[5]);
      if (!def || def->name != "IFCPROPERTYSET" || def->args.size() != 5) continue;
      Set s;
      s.name = def->args[2];
      s.guid = def->args[0];
      for (int pid : RefList(def->args[4])) {
        const auto it = ents.find(pid);
        if (it == ents.end() || it->second.name != "IFCPROPERTYSINGLEVALUE" || it->second.args.size() != 4) continue;
        s.props.push_back({it->second.args[0], it->second.args[2]});
      }
      out.push_back(s);
    }
    return out;
  };
  const std::vector<Set> w = sets_of("IFCWALL", "'W'");
  d8test::Check(w.size() == 2, "the wall has two property sets, each attached by its own IfcRelDefinesByProperties naming only the wall");
  if (w.size() == 2) {
    d8test::Check(w[0].name == "'Pset_WallCommon'" && w[1].name == "'Pset_Custom'", "set names Pset_WallCommon then Pset_Custom, in the order given");
    d8test::Check(w[0].props.size() == 3 && w[0].props[0].name == "'Reference'" && w[0].props[1].name == "'FireRating'" && w[0].props[2].name == "'ThermalTransmittance'", "Pset_WallCommon has Reference, FireRating, ThermalTransmittance in that order");
    d8test::Check(w[0].props.size() == 3 && w[0].props[0].value == "IFCLABEL('W-01')" && w[0].props[1].value == "IFCLABEL('REI 60')", "text values are IfcLabel strings: 'W-01', 'REI 60'");
    d8test::Check(w[0].props.size() == 3 && w[0].props[2].value == "IFCREAL(0.34)", "a number is an IfcReal: IFCREAL(0.34)");
    d8test::Check(w[1].props.size() == 1 && w[1].props[0].value == "IFCLABEL('it''s \"ok\"')", "a quote inside a label is doubled: 'it''s \"ok\"'");
    d8test::Check(w[0].guid != w[1].guid && w[0].guid.size() == 24, "the two sets have different 22-character GlobalIds");
  }
  const std::vector<Set> s = sets_of("IFCSLAB", "'S'");
  d8test::Check(s.size() == 1 && s[0].name == "'Pset_SlabCommon'" && s[0].props.size() == 2 && s[0].props[0].value == "IFCLABEL('TRUE')" && s[0].props[1].value == "IFCREAL(6.5)",
                "the slab has its own set Pset_SlabCommon with IFCLABEL('TRUE') and IFCREAL(6.5), not the wall's");
  d8test::Check(sets_of("IFCCOLUMN", "'C'").empty(), "negative control: the column was given no property set and has none (the quantity set is a different entity)");
  // the property set count in the file is exactly the number of sets given (3), none shared
  int n = 0;
  std::set<int> ids;
  for (const auto& kv : ents)
    if (kv.second.name == "IFCPROPERTYSET") {
      ++n;
      ids.insert(kv.first);
    }
  d8test::Check(n == 3 && ids.size() == 3, "exactly 3 IfcPropertySet entities are written for the 3 sets given");
  // a real keeps 12 significant digits and an exponent form for small values
  {
    IfcModelSpec m2;
    IfcStoreySpec st2;
    st2.name = "L";
    IfcElementSpec e = Elem(IfcElementKind::Wall, "W", 1, 1, 1);
    e.property_sets.push_back({"P", {{"a", "", true, 1234.5678}, {"b", "", true, 1.5e-7}, {"c", "", true, 3.0}, {"d", "", true, -0.25}}});
    st2.elements = {e};
    m2.storeys = {st2};
    bool ok2 = false;
    const std::map<int, Entity> e2 = ParseStep(WriteIfc4(m2), ok2);
    std::vector<std::string> vals;
    for (const auto& kv : e2)
      if (kv.second.name == "IFCPROPERTYSINGLEVALUE") vals.push_back(kv.second.args[2]);
    d8test::Check(ok2 && vals == std::vector<std::string>({"IFCREAL(1234.5678)", "IFCREAL(1.5E-07)", "IFCREAL(3.)", "IFCREAL(-0.25)"}), "real values are written in STEP syntax: 1234.5678, 1.5E-07, 3. (always a decimal point), -0.25");
  }
}

}  // namespace
