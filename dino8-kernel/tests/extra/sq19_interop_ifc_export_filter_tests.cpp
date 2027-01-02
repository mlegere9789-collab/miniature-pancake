// SQ19 interop squad: what an IFC export contains (ifc_export_filter.h): scope entire / visible / selected, narrowed by structural function and IFC class.
//
// Row D8-ARCHICAD-IFC-0013 (export selected elements, visible elements or the entire project, further narrowed by a model filter on structural function and IFC
// domain) -> Sq19InteropIfcExportScope, Sq19InteropIfcExportFilters, Sq19InteropIfcExportClassNames
//
// ORACLE. The model below is typed out element by element (name, kind, load-bearing value, visibility, class override); the elements each filter must keep are
// listed by hand next to the call. The exported text is read by the STEP scanner of the tests (sq8_interop_step.h, which shares no code with the writer): the
// Name attribute of every IfcWall, IfcSlab, IfcColumn, IfcBeam, IfcMember and IfcFooting is read from the file and compared with the hand-made list, in
// file order; the GlobalId of an element is compared with the one in the full export; the IfcBoolean LoadBearing properties in the file are counted
// against the hand count of kept load-bearing elements (elements with a class override carry no classification property).
//
// Model (storey 0 / storey 1), "lb" = load_bearing:
//   0: W1 wall lb=true | W2 wall lb=false | W3 wall lb unset, HIDDEN | C1 column lb=true | B1 beam lb unset | SL1 slab lb=true | P1 beam written as IfcMember, lb=true
//   1: W4 wall lb=true | C2 column lb=false | SL2 slab lb=false, HIDDEN | F1 slab written as IfcFooting
//
// Clauses:
//  f1 scope Entire keeps all 11 elements (hidden ones too), Visible keeps 9 (not W3, SL2), Selected keeps exactly the listed ones, hidden or not, in model order, and
//     none for an empty selection; the file still holds the project, site, building and both storeys; the source model is not changed; the count is returned;
//  f2 structural: LoadBearing keeps W1 C1 SL1 P1 W4; NotLoadBearing keeps W2 C2 SL2; NotStated keeps W3 B1 F1; Any keeps all; the LoadBearing properties in
//     the file are as many as the kept elements that carry one;
//  f3 filters combine by AND: Visible + LoadBearing + {IfcWall, ifccolumn} keeps W1 C1 W4; Selected + NotLoadBearing; classes alone;
//  f4 the class is the one the element is written as: {IfcMember} keeps P1 only, {IfcBeam} keeps B1 only (P1 is a beam by kind but a member as written),
//     {IfcFooting} keeps F1 in IFC4 and nothing in IFC2x3 where F1 is a slab (IfcEffectiveClass names IfcSlab there);
//  f5 GlobalIds of the kept elements are the ones of the full export; the written names are in the order of the model.
// ============================================================================================================================================
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/ifc_export_filter.h"
#include "dino8/kernel/ifc_writer.h"
#include "sq8_interop_step.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;

IfcElementSpec El(IfcElementKind k, const std::string& name, double x, std::optional<bool> lb, bool visible = true, const std::string& cls = "") {
  IfcElementSpec e;
  e.kind = k;
  e.name = name;
  e.origin = {x, 0, 0};
  e.x_dim = 2;
  e.y_dim = 0.3;
  e.depth = 3;
  e.load_bearing = lb;
  e.visible = visible;
  e.ifc_class = cls;
  return e;
}

IfcModelSpec Model() {
  IfcModelSpec m;
  IfcStoreySpec s0, s1;
  s0.name = "Level 0";
  s0.elevation = 0;
  s1.name = "Level 1";
  s1.elevation = 3;
  s0.elements = {El(IfcElementKind::Wall, "W1", 0, true), El(IfcElementKind::Wall, "W2", 3, false), El(IfcElementKind::Wall, "W3", 6, std::nullopt, false), El(IfcElementKind::Column, "C1", 9, true),
                 El(IfcElementKind::Beam, "B1", 12, std::nullopt), El(IfcElementKind::Slab, "SL1", 15, true), El(IfcElementKind::Beam, "P1", 18, true, true, "IfcMember")};
  s1.elements = {El(IfcElementKind::Wall, "W4", 0, true), El(IfcElementKind::Column, "C2", 3, false), El(IfcElementKind::Slab, "SL2", 6, false, false), El(IfcElementKind::Slab, "F1", 9, std::nullopt, true, "IfcFooting")};
  m.storeys = {s0, s1};
  return m;
}

struct Read {
  std::vector<std::string> names;                // Name of every element entity in file order
  std::map<std::string, std::string> guid_of;    // Name -> GlobalId
  int lb_true = 0, lb_false = 0;                 // IfcBoolean LoadBearing property values
  int storeys = 0, projects = 0, sites = 0, buildings = 0;
  bool ok = false;
};

Read Scan(const std::string& step) {
  Read r;
  bool ok = false;
  const std::map<int, sq8i::Entity> ents = sq8i::ParseStep(step, ok);
  r.ok = ok;
  for (const auto& kv : ents) {
    const sq8i::Entity& e = kv.second;
    if (e.name == "IFCWALL" || e.name == "IFCSLAB" || e.name == "IFCCOLUMN" || e.name == "IFCBEAM" || e.name == "IFCMEMBER" || e.name == "IFCFOOTING" || e.name == "IFCCOVERING" ||
        e.name == "IFCPLATE" || e.name == "IFCBUILDINGELEMENTPROXY") {
      const std::string name = sq8i::Unquote(e.args[2]);
      r.names.push_back(name);
      r.guid_of[name] = sq8i::Unquote(e.args[0]);
    }
    if (e.name == "IFCPROPERTYSINGLEVALUE" && sq8i::Unquote(e.args[0]) == "LoadBearing") {
      if (e.args[2].find(".T.") != std::string::npos) ++r.lb_true;
      if (e.args[2].find(".F.") != std::string::npos) ++r.lb_false;
    }
    if (e.name == "IFCBUILDINGSTOREY") ++r.storeys;
    if (e.name == "IFCPROJECT") ++r.projects;
    if (e.name == "IFCSITE") ++r.sites;
    if (e.name == "IFCBUILDING") ++r.buildings;
  }
  return r;
}

using Names = std::vector<std::string>;

Read Export(const IfcModelSpec& m, const IfcExportFilter& f, int* kept = nullptr) { return Scan(WriteIfc4(IfcFilteredModel(m, f, kept))); }

}  // namespace

D8_EXTRA_TEST(Sq19InteropIfcExportScope) {
  using d8test::Check;
  const IfcModelSpec m = Model();
  const Read full = Scan(WriteIfc4(m));
  Check(full.ok && full.names == Names({"W1", "W2", "W3", "C1", "B1", "SL1", "P1", "W4", "C2", "SL2", "F1"}), "scope: the plain full export (control) holds all 11 elements in model order, hidden ones too");
  Check(full.lb_true == 4 && full.lb_false == 3, "scope: the plain export has seven LoadBearing properties: true on W1 C1 SL1 W4, false on W2 C2 SL2 (W3 B1 F1 state nothing; P1 and F1 carry none because of their class override)");
  IfcExportFilter f;
  int kept = -1;
  Read r = Export(m, f, &kept);
  Check(r.ok && kept == 11 && r.names == full.names, "scope Entire: 11 elements, hidden ones included");
  f.scope = IfcExportScope::Visible;
  r = Export(m, f, &kept);
  Check(kept == 9 && r.names == Names({"W1", "W2", "C1", "B1", "SL1", "P1", "W4", "C2", "F1"}), "scope Visible: 9 elements, not W3 and SL2");
  f.scope = IfcExportScope::Selected;
  f.selected = {{1, 1}, {0, 0}, {0, 2}, {1, 3}};  // C2, W1, W3 (hidden), F1
  r = Export(m, f, &kept);
  Check(kept == 4 && r.names == Names({"W1", "W3", "C2", "F1"}), "scope Selected: W1, W3 (hidden but selected), C2, F1 in model order");
  f.selected = {{0, 0}, {0, 0}, {5, 0}, {0, 99}, {-1, 0}};
  r = Export(m, f, &kept);
  Check(kept == 1 && r.names == Names({"W1"}), "scope Selected: indices outside the model name nothing, a repeat counts once");
  f.selected.clear();
  r = Export(m, f, &kept);
  Check(r.ok && kept == 0 && r.names.empty() && r.projects == 1 && r.sites == 1 && r.buildings == 1 && r.storeys == 2, "scope Selected: an empty selection writes no element but keeps project, site, building and both storeys");
  // the source model is unchanged
  const IfcModelSpec n = Model();
  bool same = m.visible_only == n.visible_only && m.storeys.size() == n.storeys.size();
  for (size_t s = 0; same && s < m.storeys.size(); ++s)
    for (size_t e = 0; same && e < m.storeys[s].elements.size(); ++e) same = m.storeys[s].elements[e].visible == n.storeys[s].elements[e].visible;
  IfcExportFilter v;
  v.scope = IfcExportScope::Visible;
  v.structural = IfcStructuralFilter::LoadBearing;
  Export(m, v);
  bool unchanged = !m.visible_only && m.storeys[0].elements[2].visible == false && m.storeys[0].elements[0].visible == true && m.storeys[1].elements[2].visible == false;
  Check(same && unchanged, "scope: the model passed in keeps its visible flags and visible_only");
  // GlobalIds of kept elements are those of the full export
  f.scope = IfcExportScope::Selected;
  f.selected = {{0, 0}, {1, 0}, {0, 5}};
  r = Export(m, f);
  bool ids = r.names == Names({"W1", "SL1", "W4"});
  for (const std::string& name : r.names) ids = ids && r.guid_of.at(name) == full.guid_of.at(name) && r.guid_of.at(name).size() == 22;
  Check(ids, "scope: W1, SL1 and W4 carry the GlobalIds of the full export");
  // the filtered file is not the full file
  Check(WriteIfc4(IfcFilteredModel(m, f)) != WriteIfc4(m), "scope: the filtered text differs from the full text (negative control)");
}

D8_EXTRA_TEST(Sq19InteropIfcExportFilters) {
  using d8test::Check;
  const IfcModelSpec m = Model();
  IfcExportFilter f;
  int kept = -1;
  f.structural = IfcStructuralFilter::LoadBearing;
  Read r = Export(m, f, &kept);
  Check(kept == 5 && r.names == Names({"W1", "C1", "SL1", "P1", "W4"}), "structural LoadBearing: W1 C1 SL1 P1 W4");
  Check(r.lb_true == 4 && r.lb_false == 0, "structural LoadBearing: four LoadBearing=true properties in the file (P1 has a class override and carries none)");
  f.structural = IfcStructuralFilter::NotLoadBearing;
  r = Export(m, f, &kept);
  Check(kept == 3 && r.names == Names({"W2", "C2", "SL2"}) && r.lb_false == 3 && r.lb_true == 0, "structural NotLoadBearing: W2 C2 SL2, three LoadBearing=false properties");
  f.structural = IfcStructuralFilter::NotStated;
  r = Export(m, f, &kept);
  Check(kept == 3 && r.names == Names({"W3", "B1", "F1"}) && r.lb_true == 0 && r.lb_false == 0, "structural NotStated: W3 B1 F1, no LoadBearing property");
  f.structural = IfcStructuralFilter::Any;
  r = Export(m, f, &kept);
  Check(kept == 11, "structural Any: all 11");
  // f3: AND
  f.scope = IfcExportScope::Visible;
  f.structural = IfcStructuralFilter::LoadBearing;
  f.classes = {"IfcWall", "ifccolumn"};
  r = Export(m, f, &kept);
  Check(kept == 3 && r.names == Names({"W1", "C1", "W4"}), "Visible + LoadBearing + {IfcWall, ifccolumn}: W1 C1 W4 (SL1 and P1 fail on the class)");
  f.scope = IfcExportScope::Entire;
  f.structural = IfcStructuralFilter::Any;
  f.classes = {"IFCWALL"};
  r = Export(m, f, &kept);
  Check(kept == 4 && r.names == Names({"W1", "W2", "W3", "W4"}), "classes {IFCWALL} alone: the four walls, hidden W3 included");
  f.scope = IfcExportScope::Selected;
  f.selected = {{0, 0}, {0, 1}, {0, 2}, {1, 1}};
  f.classes.clear();
  f.structural = IfcStructuralFilter::NotLoadBearing;
  r = Export(m, f, &kept);
  Check(kept == 2 && r.names == Names({"W2", "C2"}), "Selected {W1 W2 W3 C2} + NotLoadBearing: W2 C2");
  f.structural = IfcStructuralFilter::NotStated;
  r = Export(m, f, &kept);
  Check(kept == 1 && r.names == Names({"W3"}), "Selected {W1 W2 W3 C2} + NotStated: W3");
  f = IfcExportFilter();
  f.classes = {"IfcWall", "IfcSlab", "IfcColumn", "IfcBeam", "IfcMember", "IfcFooting"};
  r = Export(m, f, &kept);
  Check(kept == 11, "classes: listing every class keeps everything");
  f.classes = {"IfcRoof"};
  r = Export(m, f, &kept);
  Check(kept == 0 && r.names.empty(), "classes: a class no element is written as keeps nothing");
}

D8_EXTRA_TEST(Sq19InteropIfcExportClassNames) {
  using d8test::Check;
  IfcModelSpec m = Model();
  IfcExportFilter f;
  int kept = -1;
  f.classes = {"IfcMember"};
  Read r = Export(m, f, &kept);
  Check(kept == 1 && r.names == Names({"P1"}), "class {IfcMember}: P1 only (a beam by kind, a member as written)");
  f.classes = {"IfcBeam"};
  r = Export(m, f, &kept);
  Check(kept == 1 && r.names == Names({"B1"}), "class {IfcBeam}: B1 only");
  f.classes = {"IfcFooting"};
  r = Export(m, f, &kept);
  Check(kept == 1 && r.names == Names({"F1"}), "class {IfcFooting}: F1 in IFC4");
  f.classes = {"IfcSlab"};
  r = Export(m, f, &kept);
  Check(kept == 2 && r.names == Names({"SL1", "SL2"}), "class {IfcSlab} in IFC4: SL1 and SL2, not the footing");
  m.schema = IfcSchema::Ifc2x3;
  f.classes = {"IfcFooting"};
  r = Export(m, f, &kept);
  Check(kept == 0 && r.names.empty(), "class {IfcFooting} in IFC2x3: nothing, the footing is not offered there");
  f.classes = {"IfcSlab"};
  r = Export(m, f, &kept);
  Check(kept == 3 && r.names == Names({"SL1", "SL2", "F1"}), "class {IfcSlab} in IFC2x3: F1 is written as a slab there");
  // IfcEffectiveClass directly
  IfcElementSpec e;
  e.kind = IfcElementKind::Wall;
  Check(IfcEffectiveClass(e, IfcSchema::Ifc4) == "IfcWall" && IfcEffectiveClass(e, IfcSchema::Ifc2x3) == "IfcWall", "effective class: a wall is IfcWall");
  e.kind = IfcElementKind::Slab;
  Check(IfcEffectiveClass(e, IfcSchema::Ifc4) == "IfcSlab", "effective class: a slab is IfcSlab");
  e.kind = IfcElementKind::Column;
  Check(IfcEffectiveClass(e, IfcSchema::Ifc4) == "IfcColumn", "effective class: a column is IfcColumn");
  e.kind = IfcElementKind::Beam;
  Check(IfcEffectiveClass(e, IfcSchema::Ifc4) == "IfcBeam", "effective class: a beam is IfcBeam");
  e.ifc_class = "ifcbuildingelementproxy";
  Check(IfcEffectiveClass(e, IfcSchema::Ifc4) == "IfcBuildingElementProxy" && IfcEffectiveClass(e, IfcSchema::Ifc2x3) == "IfcBuildingElementProxy", "effective class: an override in other case gets the standard spelling");
  e.ifc_class = "IfcDoor";
  Check(IfcEffectiveClass(e, IfcSchema::Ifc4) == "IfcBeam", "effective class: an unsupported override keeps the class of the kind");
  e.ifc_class = "IFCCOVERING";
  Check(IfcEffectiveClass(e, IfcSchema::Ifc4) == "IfcCovering" && IfcEffectiveClass(e, IfcSchema::Ifc2x3) == "IfcCovering", "effective class: IFCCOVERING is IfcCovering");
  e.ifc_class = "IfcPlate";
  Check(IfcEffectiveClass(e, IfcSchema::Ifc4) == "IfcPlate", "effective class: IfcPlate");
  e.ifc_class = "IfcMember";
  Check(IfcEffectiveClass(e, IfcSchema::Ifc4) == "IfcMember", "effective class: IfcMember");
  e.ifc_class = "IfcFooting";
  Check(IfcEffectiveClass(e, IfcSchema::Ifc4) == "IfcFooting" && IfcEffectiveClass(e, IfcSchema::Ifc2x3) == "IfcBeam", "effective class: IfcFooting only in IFC4");
  e.ifc_class = "IfcColumn";
  Check(IfcEffectiveClass(e, IfcSchema::Ifc4) == "IfcColumn", "effective class: an override named IfcColumn on a beam is IfcColumn");
  e.ifc_class = "IfcSlab";
  Check(IfcEffectiveClass(e, IfcSchema::Ifc4) == "IfcSlab", "effective class: IfcSlab");
  e.ifc_class = "IfcWall";
  Check(IfcEffectiveClass(e, IfcSchema::Ifc4) == "IfcWall", "effective class: IfcWall");
  e.ifc_class = "IfcBeam";
  e.kind = IfcElementKind::Wall;
  Check(IfcEffectiveClass(e, IfcSchema::Ifc4) == "IfcBeam", "effective class: IfcBeam on a wall");
}
