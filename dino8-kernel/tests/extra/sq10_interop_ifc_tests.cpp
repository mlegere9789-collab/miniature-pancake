// SQ10 interop squad: IFC export choices written by dino8::kernel::WriteIfc4 (classification, surface styles, class override, visible-only,
// schema choice, export presets, cutting at storeys).
//
// Rows: D8-ARCHICAD-CENSUS-0274 (classification references)   -> Sq10InteropIfcClassificationReferences
//       D8-ARCHICAD-CENSUS-0276 (surface colour styles)       -> Sq10InteropIfcSurfaceStyleColours
//       D8-REVIT-CENSUS-2412    (IFC class override)          -> Sq10InteropIfcClassOverride
//       D8-REVIT-CENSUS-2393    (only visible elements)       -> Sq10InteropIfcVisibleOnly
//       D8-REVIT-IFC-0001       (schema choice 2x3 / 4)       -> Sq10InteropIfcSchemaChoiceLayouts, Sq10InteropIfcFileContentBothSchemas
//       D8-REVIT-IFC-0029       (schema + view presets)       -> Sq10InteropIfcExportPresets
//       D8-ARCHICAD-CENSUS-0271 (cut at storey boundaries)    -> Sq10InteropIfcSplitAtStoreys
//
// ORACLE. ISO 10303-21 (STEP physical file) syntax and the EXPRESS schemas IFC4 (ISO 16739-1:2018) and IFC2x3 TC1, from which the attribute lists
// below are written down by hand (counts include the inherited attributes):
//   IfcRoot 4 (GlobalId, OwnerHistory, Name, Description); IfcObject +1 ObjectType; IfcProduct +2 ObjectPlacement, Representation; IfcElement +1 Tag
//   -> IfcWall/Slab/Column/Beam/Covering/Member/Plate/Footing/BuildingElementProxy: 9 in IFC4 (+PredefinedType); in IFC2x3 only IfcSlab, IfcCovering and
//   IfcBuildingElementProxy carry one more attribute (PredefinedType / CompositionType), wall, column, beam, member and plate stop at Tag (8).
//   IfcClassification: IFC4 (Source, Edition, EditionDate, Name, Description, Location, ReferenceTokens) = 7; IFC2x3 (Source, Edition, EditionDate, Name) = 4.
//   IfcClassificationReference: IFC4 (Location, Identification, Name, ReferencedSource, Description, Sort) = 6; IFC2x3 (Location, ItemReference, Name,
//   ReferencedSource) = 4. IfcRelAssociatesClassification(GlobalId, OwnerHistory, Name, Description, RelatedObjects, RelatingClassification) = 6.
//   IfcQuantityLength/Area/Volume: IFC4 (Name, Description, Unit, Value, Formula) = 5; IFC2x3 without Formula = 4.
//   IfcColourRgb(Name, Red, Green, Blue) = 4; IfcSurfaceStyleRendering(SurfaceColour, Transparency, DiffuseColour, TransmissionColour,
//   DiffuseTransmissionColour, ReflectionColour, SpecularColour, SpecularHighlight, ReflectanceMethod) = 9; IfcSurfaceStyle(Name, Side, Styles) = 3;
//   IfcStyledItem(Item, Styles, Name) = 3 (IFC2x3: Styles are IfcPresentationStyleAssignment(Styles) wrapping the IfcSurfaceStyle).
//   IFC2x3 owner history: IfcOwnerHistory(OwningUser, OwningApplication, State, ChangeAction, LastModifiedDate, LastModifyingUser,
//   LastModifyingApplication, CreationDate) = 8, IfcPersonAndOrganization 3, IfcPerson 8, IfcOrganization 5, IfcApplication 4; mandatory on rooted entities.
// The file is taken apart by the STEP scanner in sq8_interop_step.h (plain text scanner, shares no code with src/ifc_writer.cpp). Every expected id,
// count and number below follows from the model that the test builds and these schemas, not from the writer's output.
#include <algorithm>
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

using namespace dino8::kernel;
using sq8i::Entity;
using sq8i::RefId;
using sq8i::RefList;
using sq8i::SplitArgs;
using sq8i::Unquote;

using Ents = std::map<int, Entity>;

bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol * std::max(1.0, std::fabs(b)); }
double Real(const std::string& s) { return std::strtod(s.c_str(), nullptr); }

struct File {
  bool ok = false;
  Ents ents;
  std::string text;
};
File ParseText(const std::string& text) {
  File f;
  f.text = text;
  f.ents = sq8i::ParseStep(text, f.ok);
  return f;
}

int Count(const Ents& e, const std::string& name) {
  int n = 0;
  for (const auto& kv : e) n += kv.second.name == name ? 1 : 0;
  return n;
}
std::vector<int> IdsOf(const Ents& e, const std::string& name) {
  std::vector<int> v;
  for (const auto& kv : e)
    if (kv.second.name == name) v.push_back(kv.first);
  return v;
}

const char* kElementClasses[] = {"IFCWALL", "IFCSLAB", "IFCCOLUMN", "IFCBEAM", "IFCCOVERING", "IFCMEMBER", "IFCPLATE", "IFCFOOTING", "IFCBUILDINGELEMENTPROXY"};
bool IsElementClass(const std::string& n) {
  for (const char* c : kElementClasses)
    if (n == c) return true;
  return false;
}

// The building element entity whose Name is `name` (-1 when absent).
int ElementId(const Ents& e, const std::string& name) {
  for (const auto& kv : e)
    if (IsElementClass(kv.second.name) && kv.second.args.size() > 2 && Unquote(kv.second.args[2]) == name) return kv.first;
  return -1;
}
int ElementCount(const Ents& e) {
  int n = 0;
  for (const auto& kv : e) n += IsElementClass(kv.second.name) ? 1 : 0;
  return n;
}

// The IfcExtrudedAreaSolid of an element: Representation (arg 6) -> IfcProductDefinitionShape.Representations (arg 2) -> IfcShapeRepresentation.Items (arg 3).
int SolidOf(const Ents& e, int el) {
  const auto it = e.find(el);
  if (it == e.end() || it->second.args.size() < 7) return -1;
  const auto shape = e.find(RefId(it->second.args[6]));
  if (shape == e.end() || shape->second.args.size() != 3) return -1;
  const std::vector<int> reps = RefList(shape->second.args[2]);
  if (reps.size() != 1) return -1;
  const auto rep = e.find(reps[0]);
  if (rep == e.end() || rep->second.args.size() != 4) return -1;
  const std::vector<int> items = RefList(rep->second.args[3]);
  return items.size() == 1 ? items[0] : -1;
}

// The relation-defined quantity-set name of an element (IfcRelDefinesByProperties -> IfcElementQuantity), "" if none.
std::string QuantitySetName(const Ents& e, int el) {
  for (const auto& kv : e) {
    if (kv.second.name != "IFCRELDEFINESBYPROPERTIES" || kv.second.args.size() != 6) continue;
    const std::vector<int> rel = RefList(kv.second.args[4]);
    if (rel.size() != 1 || rel[0] != el) continue;
    const auto def = e.find(RefId(kv.second.args[5]));
    if (def != e.end() && def->second.name == "IFCELEMENTQUANTITY") return Unquote(def->second.args[2]);
  }
  return "";
}

// EXPRESS attribute counts of every entity the writer may emit, per schema (see the header comment).
const std::map<std::string, int>& Layout(IfcSchema s) {
  static const std::map<std::string, int> common = {
      {"IFCPROJECT", 9}, {"IFCSITE", 14}, {"IFCBUILDING", 12}, {"IFCBUILDINGSTOREY", 10}, {"IFCRELAGGREGATES", 6},
      {"IFCRELCONTAINEDINSPATIALSTRUCTURE", 6}, {"IFCRELDEFINESBYPROPERTIES", 6}, {"IFCRELASSOCIATESCLASSIFICATION", 6},
      {"IFCELEMENTQUANTITY", 6}, {"IFCPROPERTYSET", 5}, {"IFCPROPERTYSINGLEVALUE", 4}, {"IFCCOLOURRGB", 4},
      {"IFCSURFACESTYLERENDERING", 9}, {"IFCSURFACESTYLE", 3}, {"IFCSTYLEDITEM", 3}, {"IFCSIUNIT", 4}, {"IFCUNITASSIGNMENT", 1},
      {"IFCLOCALPLACEMENT", 2}, {"IFCAXIS2PLACEMENT3D", 3}, {"IFCAXIS2PLACEMENT2D", 2}, {"IFCCARTESIANPOINT", 1}, {"IFCDIRECTION", 1},
      {"IFCRECTANGLEPROFILEDEF", 5}, {"IFCEXTRUDEDAREASOLID", 4}, {"IFCSHAPEREPRESENTATION", 4}, {"IFCPRODUCTDEFINITIONSHAPE", 3},
      {"IFCGEOMETRICREPRESENTATIONCONTEXT", 6}};
  static const std::map<std::string, int> v4 = [] {
    std::map<std::string, int> m = common;
    for (const char* c : kElementClasses) m[c] = 9;
    m["IFCCLASSIFICATION"] = 7;
    m["IFCCLASSIFICATIONREFERENCE"] = 6;
    m["IFCQUANTITYLENGTH"] = m["IFCQUANTITYAREA"] = m["IFCQUANTITYVOLUME"] = 5;
    return m;
  }();
  static const std::map<std::string, int> v23 = [] {
    std::map<std::string, int> m = common;
    for (const char* c : kElementClasses) m[c] = 8;
    m["IFCSLAB"] = m["IFCCOVERING"] = m["IFCBUILDINGELEMENTPROXY"] = 9;
    m["IFCCLASSIFICATION"] = 4;
    m["IFCCLASSIFICATIONREFERENCE"] = 4;
    m["IFCQUANTITYLENGTH"] = m["IFCQUANTITYAREA"] = m["IFCQUANTITYVOLUME"] = 4;
    m["IFCOWNERHISTORY"] = 8;
    m["IFCPERSONANDORGANIZATION"] = 3;
    m["IFCPERSON"] = 8;
    m["IFCORGANIZATION"] = 5;
    m["IFCAPPLICATION"] = 4;
    m["IFCPRESENTATIONSTYLEASSIGNMENT"] = 1;
    return m;
  }();
  return s == IfcSchema::Ifc4 ? v4 : v23;
}

// Every entity has exactly the attribute count its schema gives it; no entity outside the schema's list; every #ref is defined.
bool LayoutConforms(const File& f, IfcSchema s) {
  if (!f.ok) return false;
  const auto& lay = Layout(s);
  for (const auto& kv : f.ents) {
    const auto it = lay.find(kv.second.name);
    if (it == lay.end() || static_cast<int>(kv.second.args.size()) != it->second) {
      std::fprintf(stderr, "layout: #%d %s has %zu attributes, schema says %d\n", kv.first, kv.second.name.c_str(), kv.second.args.size(), it == lay.end() ? -1 : it->second);
      return false;
    }
    std::string body;
    bool in = false;
    for (const std::string& a : kv.second.args) {
      body.push_back(' ');
      for (char c : a) {
        if (c == '\'') in = !in;
        if (!in) body.push_back(c);
      }
    }
    for (size_t i = 0; i < body.size(); ++i)
      if (body[i] == '#') {
        const int id = std::atoi(body.c_str() + i + 1);
        if (!f.ents.count(id)) {
          std::fprintf(stderr, "layout: #%d refers to the undefined #%d\n", kv.first, id);
          return false;
        }
      }
  }
  return true;
}

// GlobalIds of rooted entities: 22 characters of the IFC base-64 alphabet, first character 0..3, unique across the file.
bool GuidsValid(const File& f) {
  static const std::string alpha = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz_$";
  std::set<std::string> seen;
  for (const auto& kv : f.ents) {
    if (kv.second.args.empty()) continue;
    const std::string& a = kv.second.args[0];
    if (a.size() != 24 || a.front() != '\'' || a.back() != '\'') continue;
    const std::string g = a.substr(1, 22);
    if (g[0] < '0' || g[0] > '3') return false;
    for (char c : g)
      if (alpha.find(c) == std::string::npos) return false;
    if (!seen.insert(g).second) return false;
  }
  return !seen.empty();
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

IfcClassRef Ref(const std::string& sys, const std::string& id, const std::string& name) { return {sys, id, name}; }

// ============================================================================================================================================
// Row D8-ARCHICAD-CENSUS-0274: classification references on export.
//
// Clauses (c1..c9):
//  c1 an element carrying a reference gets an IfcRelAssociatesClassification to an IfcClassificationReference whose Identification and Name are the
//     reference's code and title, and whose ReferencedSource is the IfcClassification of its system;
//  c2 elements sharing (system, code) share one reference entity and one relation that lists exactly those elements, in element order;
//  c3 an element without references appears in no association (negative control);
//  c4 one IfcClassification per system used, in order of first use, with Source and Edition from the model's list, "$" (unset) when the model gives none;
//  c5 a system the elements use but the model does not list is still written (Name only);
//  c6 an element in two systems has two associations;
//  c7 the same reference listed twice on one element associates it once;
//  c8 a system listed in the model but used by no element is not written;
//  c9 attribute lists as in the IFC4 schema, GlobalIds valid and unique, references resolve.
// Hand-worked expectation for the model below: systems Uniclass (source NBS, edition 2015) and OmniClass (no source) and the unlisted Local;
// references: "Ss_25_10" (W1, W2 -> one reference), "Ss_30_10" (S1), "21-02 10" (S1), "L-7" (B1) => 4 IfcClassificationReference, 4 relations, 3 systems.
// ============================================================================================================================================
D8_EXTRA_TEST(Sq10InteropIfcClassificationReferences) {
  IfcModelSpec m;
  m.classifications = {{"Uniclass", "NBS", "2015"}, {"OmniClass", "", ""}, {"Unused", "X", "1"}};
  IfcStoreySpec st;
  st.name = "L1";
  IfcElementSpec w1 = Elem(IfcElementKind::Wall, "W1", 5, 0.2, 3), w2 = Elem(IfcElementKind::Wall, "W2", 4, 0.2, 3);
  IfcElementSpec s1 = Elem(IfcElementKind::Slab, "S1", 6, 4, 0.25), c1 = Elem(IfcElementKind::Column, "C1", 0.4, 0.3, 3);
  IfcElementSpec b1 = Elem(IfcElementKind::Beam, "B1", 0.2, 0.5, 6);
  w1.classifications = {Ref("Uniclass", "Ss_25_10", "Wall systems")};
  w2.classifications = {Ref("Uniclass", "Ss_25_10", "Wall systems"), Ref("Uniclass", "Ss_25_10", "Wall systems")};  // c7: listed twice
  s1.classifications = {Ref("Uniclass", "Ss_30_10", "Floor systems"), Ref("OmniClass", "21-02 10", "")};        // c6
  b1.classifications = {Ref("Local", "L-7", "Site code")};                                                      // c5
  st.elements = {w1, w2, s1, c1, b1};
  m.storeys.push_back(st);

  const File f = ParseText(WriteIfc4(m));
  d8test::Check(f.ok, "classification: the output is a well-formed ISO 10303-21 file");
  d8test::Check(LayoutConforms(f, IfcSchema::Ifc4), "classification: every entity has its IFC4 attribute count and every reference resolves (c9)");
  d8test::Check(GuidsValid(f), "classification: GlobalIds are 22 IFC base-64 characters and unique (c9)");

  // c4, c5, c8: the systems, in order of first use (Uniclass via W1, OmniClass via S1, Local via B1).
  const std::vector<int> sys = IdsOf(f.ents, "IFCCLASSIFICATION");
  d8test::Check(sys.size() == 3, "classification: three systems written - Uniclass, OmniClass, Local - and not the listed but unused one (c4, c5, c8)");
  if (sys.size() == 3) {
    const Entity& u = f.ents.at(sys[0]);
    const Entity& o = f.ents.at(sys[1]);
    const Entity& l = f.ents.at(sys[2]);
    d8test::Check(Unquote(u.args[3]) == "Uniclass" && Unquote(u.args[0]) == "NBS" && Unquote(u.args[1]) == "2015",
                  "classification: Uniclass carries Name, Source NBS and Edition 2015 (c4)");
    d8test::Check(Unquote(o.args[3]) == "OmniClass" && o.args[0] == "$" && o.args[1] == "$", "classification: OmniClass has Source and Edition unset ($) because the model gives none (c4)");
    d8test::Check(Unquote(l.args[3]) == "Local" && l.args[0] == "$" && l.args[1] == "$", "classification: the unlisted system Local is written with its Name only (c5)");
    d8test::Check(u.args[2] == "$" && u.args[4] == "$" && u.args[5] == "$" && u.args[6] == "$", "classification: EditionDate, Description, Location, ReferenceTokens stay unset (c9)");
  }

  // c1, c2: references and relations.
  const std::vector<int> refs = IdsOf(f.ents, "IFCCLASSIFICATIONREFERENCE");
  const std::vector<int> rels = IdsOf(f.ents, "IFCRELASSOCIATESCLASSIFICATION");
  d8test::Check(refs.size() == 4 && rels.size() == 4, "classification: four distinct (system, code) pairs give four references and four associations (c2, c6, c7)");

  const int iw1 = ElementId(f.ents, "W1"), iw2 = ElementId(f.ents, "W2"), is1 = ElementId(f.ents, "S1"), ic1 = ElementId(f.ents, "C1"), ib1 = ElementId(f.ents, "B1");
  // The relation that carries reference code `code`, as (related element ids, reference entity).
  auto relation_for = [&](const std::string& code, std::vector<int>& related, const Entity*& ref) {
    related.clear();
    ref = nullptr;
    int found = 0;
    for (int r : rels) {
      const Entity& rel = f.ents.at(r);
      const auto it = f.ents.find(RefId(rel.args[5]));
      if (it == f.ents.end() || it->second.name != "IFCCLASSIFICATIONREFERENCE" || Unquote(it->second.args[1]) != code) continue;
      ++found;
      related = RefList(rel.args[4]);
      ref = &it->second;
    }
    return found;
  };
  std::vector<int> related;
  const Entity* ref = nullptr;
  d8test::Check(relation_for("Ss_25_10", related, ref) == 1 && related == std::vector<int>({iw1, iw2}),
                "classification: W1 and W2 share one reference and one association listing exactly W1 then W2 (c2, c7)");
  if (ref) {
    d8test::Check(Unquote(ref->args[2]) == "Wall systems" && ref->args[0] == "$" && ref->args[4] == "$" && ref->args[5] == "$",
                  "classification: the reference carries the title 'Wall systems' as Name (c1)");
    const auto src = f.ents.find(RefId(ref->args[3]));
    d8test::Check(src != f.ents.end() && src->second.name == "IFCCLASSIFICATION" && Unquote(src->second.args[3]) == "Uniclass",
                  "classification: ReferencedSource of 'Ss_25_10' is the Uniclass classification (c1)");
  }
  d8test::Check(relation_for("Ss_30_10", related, ref) == 1 && related == std::vector<int>({is1}), "classification: Ss_30_10 is associated with S1 only (c6)");
  d8test::Check(relation_for("21-02 10", related, ref) == 1 && related == std::vector<int>({is1}), "classification: 21-02 10 is associated with S1 only (c6)");
  if (ref) {
    d8test::Check(ref->args[2] == "$", "classification: a reference given no title has an unset Name");
    const auto src = f.ents.find(RefId(ref->args[3]));
    d8test::Check(src != f.ents.end() && Unquote(src->second.args[3]) == "OmniClass", "classification: ReferencedSource of '21-02 10' is OmniClass (c1)");
  }
  d8test::Check(relation_for("L-7", related, ref) == 1 && related == std::vector<int>({ib1}), "classification: L-7 is associated with B1 only (c5)");
  // c3: C1 appears in no association.
  bool c1_associated = false;
  for (int r : rels)
    for (int id : RefList(f.ents.at(r).args[4])) c1_associated = c1_associated || id == ic1;
  d8test::Check(ic1 > 0 && !c1_associated, "classification: the element without references is in no association (c3)");

  // Negative control: the same model without any references writes no classification entities at all.
  IfcModelSpec plain = m;
  for (IfcElementSpec& e : plain.storeys[0].elements) e.classifications.clear();
  const File g = ParseText(WriteIfc4(plain));
  d8test::Check(g.ok && Count(g.ents, "IFCCLASSIFICATION") == 0 && Count(g.ents, "IFCCLASSIFICATIONREFERENCE") == 0 && Count(g.ents, "IFCRELASSOCIATESCLASSIFICATION") == 0,
                "classification: with no references nothing classification-related is written, although the model lists systems");
}

// ============================================================================================================================================
// Row D8-ARCHICAD-CENSUS-0276: surface colours (and transparency) on export.
//
// Clauses (s1..s8):
//  s1 a coloured element's body (IfcExtrudedAreaSolid) is the Item of exactly one IfcStyledItem;
//  s2 the style chain is IfcStyledItem -> IfcSurfaceStyle(Name $, Side BOTH, one rendering) -> IfcSurfaceStyleRendering(SurfaceColour -> IfcColourRgb);
//  s3 Red, Green, Blue equal the element's components, Transparency equals its transparency;
//  s4 ReflectanceMethod NOTDEFINED, the other rendering attributes unset;
//  s5 an element without a colour has no styled item (negative control);
//  s6 components and transparency outside 0..1 are clamped into it;
//  s7 elements with the same colour and transparency share one IfcSurfaceStyle, different values do not;
//  s8 attribute lists per IFC4.
// Expectation: W1 (0.8, 0.2, 0.1) t 0.25 and W2 same -> one style; S1 (0.1, 0.5, 0.9) t 0 -> second; B1 (1.5, -0.2, 0.5) t 2 -> clamped (1, 0, 0.5) t 1;
// C1 uncoloured. So 3 IfcSurfaceStyle, 3 IfcColourRgb, 4 IfcStyledItem.
// ============================================================================================================================================
D8_EXTRA_TEST(Sq10InteropIfcSurfaceStyleColours) {
  IfcModelSpec m;
  IfcStoreySpec st;
  st.name = "L1";
  IfcElementSpec w1 = Elem(IfcElementKind::Wall, "W1", 5, 0.2, 3), w2 = Elem(IfcElementKind::Wall, "W2", 4, 0.2, 3);
  IfcElementSpec s1 = Elem(IfcElementKind::Slab, "S1", 6, 4, 0.25), c1 = Elem(IfcElementKind::Column, "C1", 0.4, 0.3, 3);
  IfcElementSpec b1 = Elem(IfcElementKind::Beam, "B1", 0.2, 0.5, 6);
  auto colour = [](IfcElementSpec& e, double r, double g, double b, double t) {
    e.has_colour = true;
    e.colour_r = r;
    e.colour_g = g;
    e.colour_b = b;
    e.transparency = t;
  };
  colour(w1, 0.8, 0.2, 0.1, 0.25);
  colour(w2, 0.8, 0.2, 0.1, 0.25);
  colour(s1, 0.1, 0.5, 0.9, 0.0);
  colour(b1, 1.5, -0.2, 0.5, 2.0);
  st.elements = {w1, w2, s1, c1, b1};
  m.storeys.push_back(st);

  const File f = ParseText(WriteIfc4(m));
  d8test::Check(f.ok && LayoutConforms(f, IfcSchema::Ifc4), "style: well-formed file, IFC4 attribute counts, references resolve (s8)");
  d8test::Check(Count(f.ents, "IFCSTYLEDITEM") == 4, "style: four coloured elements give four styled items, the uncoloured one none (s1, s5)");
  d8test::Check(Count(f.ents, "IFCSURFACESTYLE") == 3 && Count(f.ents, "IFCCOLOURRGB") == 3 && Count(f.ents, "IFCSURFACESTYLERENDERING") == 3,
                "style: W1 and W2 share a style, S1 and B1 each have their own - three styles, colours and renderings (s7)");

  struct Want {
    const char* name;
    double r, g, b, t;
  };
  const Want wants[] = {{"W1", 0.8, 0.2, 0.1, 0.25}, {"W2", 0.8, 0.2, 0.1, 0.25}, {"S1", 0.1, 0.5, 0.9, 0.0}, {"B1", 1.0, 0.0, 0.5, 1.0}};
  std::map<std::string, int> style_of;
  for (const Want& w : wants) {
    const int el = ElementId(f.ents, w.name);
    const int solid = SolidOf(f.ents, el);
    std::vector<const Entity*> items;
    for (const auto& kv : f.ents)
      if (kv.second.name == "IFCSTYLEDITEM" && RefId(kv.second.args[0]) == solid) items.push_back(&kv.second);
    const std::string who = w.name;
    d8test::Check(solid > 0 && items.size() == 1, (who + ": the body solid is the Item of exactly one styled item (s1)").c_str());
    if (items.size() != 1) continue;
    const std::vector<int> styles = RefList(items[0]->args[1]);
    d8test::Check(styles.size() == 1 && items[0]->args[2] == "$", (who + ": one style in the styled item, no name (s2)").c_str());
    if (styles.size() != 1) continue;
    const auto ss = f.ents.find(styles[0]);
    d8test::Check(ss != f.ents.end() && ss->second.name == "IFCSURFACESTYLE" && ss->second.args[0] == "$" && ss->second.args[1] == ".BOTH.",
                  (who + ": the style is an IfcSurfaceStyle, unnamed, both sides (s2)").c_str());
    if (ss == f.ents.end()) continue;
    style_of[w.name] = ss->first;
    const std::vector<int> elems = RefList(ss->second.args[2]);
    const auto rend = elems.size() == 1 ? f.ents.find(elems[0]) : f.ents.end();
    d8test::Check(rend != f.ents.end() && rend->second.name == "IFCSURFACESTYLERENDERING", (who + ": the style holds one IfcSurfaceStyleRendering (s2)").c_str());
    if (rend == f.ents.end()) continue;
    const Entity& r = rend->second;
    const auto col = f.ents.find(RefId(r.args[0]));
    d8test::Check(col != f.ents.end() && col->second.name == "IFCCOLOURRGB" && col->second.args[0] == "$", (who + ": SurfaceColour is an unnamed IfcColourRgb (s2)").c_str());
    if (col == f.ents.end()) continue;
    d8test::Check(Near(Real(col->second.args[1]), w.r) && Near(Real(col->second.args[2]), w.g) && Near(Real(col->second.args[3]), w.b),
                  (who + ": Red, Green, Blue equal the element's (clamped to 0..1) components (s3, s6)").c_str());
    d8test::Check(Near(Real(r.args[1]), w.t), (who + ": Transparency equals the element's (clamped to 0..1) transparency (s3, s6)").c_str());
    d8test::Check(r.args[2] == "$" && r.args[3] == "$" && r.args[4] == "$" && r.args[5] == "$" && r.args[6] == "$" && r.args[7] == "$" && r.args[8] == ".NOTDEFINED.",
                  (who + ": the other rendering attributes are unset and ReflectanceMethod is NOTDEFINED (s4)").c_str());
  }
  d8test::Check(style_of["W1"] != 0 && style_of["W1"] == style_of["W2"], "style: W1 and W2 point at the same IfcSurfaceStyle (s7)");
  d8test::Check(style_of["S1"] != style_of["W1"] && style_of["B1"] != style_of["W1"] && style_of["B1"] != style_of["S1"], "style: different colours have different styles (s7)");
  const int ic1 = ElementId(f.ents, "C1");
  const int solid_c1 = SolidOf(f.ents, ic1);
  bool c1_styled = false;
  for (const auto& kv : f.ents) c1_styled = c1_styled || (kv.second.name == "IFCSTYLEDITEM" && RefId(kv.second.args[0]) == solid_c1);
  d8test::Check(solid_c1 > 0 && !c1_styled, "style: the uncoloured column has no styled item (s5)");

  // Same colour, different transparency: a different style (s7).
  IfcModelSpec m2;
  IfcStoreySpec st2;
  IfcElementSpec a = Elem(IfcElementKind::Wall, "A", 1, 1, 1), b = Elem(IfcElementKind::Wall, "B", 1, 1, 1);
  colour(a, 0.5, 0.5, 0.5, 0.0);
  colour(b, 0.5, 0.5, 0.5, 0.5);
  st2.elements = {a, b};
  m2.storeys.push_back(st2);
  const File g = ParseText(WriteIfc4(m2));
  d8test::Check(g.ok && Count(g.ents, "IFCSURFACESTYLE") == 2, "style: the same colour with a different transparency is a different style (s7)");
}

// ============================================================================================================================================
// Row D8-REVIT-CENSUS-2412: the IFC class of an element can be overridden.
//
// Clauses (o1..o8):
//  o1 an element with a supported override is written as that class instead of the class of its kind (all of Wall Slab Column Beam Covering Member
//     Plate BuildingElementProxy Footing in IFC4);
//  o2 the class name is matched case-insensitively;
//  o3 an unsupported override (IfcRoof, IfcDoor, "") is reported by name and the element keeps the class of its kind;
//  o4 the overridden element has 9 attributes with PredefinedType unset ($), the default Wall keeps .STANDARD.;
//  o5 an overridden element's quantity set is named BaseQuantities, an element that keeps its class keeps the Qto_ name (also after a refused override);
//  o6 IfcFooting is supported in IFC4 but refused in IFC2x3 (where its PredefinedType is mandatory) - IfcClassOverrideSupported says so;
//  o7 the helper IfcClassOverrideSupported matches the writer, including the empty name;
//  o8 an override does not change geometry: the body of the element is still its extrusion (depth, profile) - checked through the quantity values.
// ============================================================================================================================================
D8_EXTRA_TEST(Sq10InteropIfcClassOverride) {
  IfcModelSpec m;
  IfcStoreySpec st;
  st.name = "L1";
  struct Case {
    IfcElementKind kind;
    const char* name;
    const char* override_class;
    const char* want;  // expected STEP entity
  };
  const Case cases[] = {
      {IfcElementKind::Wall, "W1", "ifcPlate", "IFCPLATE"},                        // o2: mixed case
      {IfcElementKind::Slab, "S1", "IfcCovering", "IFCCOVERING"},
      {IfcElementKind::Column, "C1", "IFCBUILDINGELEMENTPROXY", "IFCBUILDINGELEMENTPROXY"},
      {IfcElementKind::Beam, "B1", "IfcWall", "IFCWALL"},
      {IfcElementKind::Wall, "W2", "IfcRoof", "IFCWALL"},                           // o3: refused
      {IfcElementKind::Wall, "W3", "IfcFooting", "IFCFOOTING"},
      {IfcElementKind::Wall, "W4", "", "IFCWALL"},                                  // no override
      {IfcElementKind::Slab, "S2", "IfcMember", "IFCMEMBER"},
      {IfcElementKind::Column, "C2", "IfcDoor", "IFCCOLUMN"},                       // o3: refused
      {IfcElementKind::Beam, "B2", "IfcSlab", "IFCSLAB"},
      {IfcElementKind::Slab, "S3", "IfcSlab", "IFCSLAB"},                           // override to the own class
  };
  for (const Case& c : cases) {
    IfcElementSpec e = Elem(c.kind, c.name, 2, 3, 4);  // quantities: footprint 6, volume 24
    e.ifc_class = c.override_class;
    st.elements.push_back(e);
  }
  m.storeys.push_back(st);
  std::vector<std::string> report;
  const File f = ParseText(WriteIfc4(m, &report));
  d8test::Check(f.ok && LayoutConforms(f, IfcSchema::Ifc4), "override: well-formed file, IFC4 attribute counts (o4)");
  d8test::Check(ElementCount(f.ents) == 11, "override: the eleven elements are all written");
  for (const Case& c : cases) {
    const int id = ElementId(f.ents, c.name);
    const std::string who = c.name;
    d8test::Check(id > 0 && f.ents.at(id).name == c.want, (who + ": written as " + c.want + " (o1, o2, o3)").c_str());
    if (id <= 0) continue;
    const Entity& e = f.ents.at(id);
    const std::string qset = QuantitySetName(f.ents, id);
    const bool overridden = std::string(c.override_class).size() && IfcClassOverrideSupported(c.override_class, IfcSchema::Ifc4);
    if (overridden) {
      d8test::Check(e.args.size() == 9 && e.args[8] == "$", (who + ": an overridden element has PredefinedType unset (o4)").c_str());
      d8test::Check(qset == "BaseQuantities", (who + ": an overridden element's quantity set is BaseQuantities (o5)").c_str());
    } else {
      const char* want_pre = c.kind == IfcElementKind::Wall ? ".STANDARD." : c.kind == IfcElementKind::Slab ? ".FLOOR." : c.kind == IfcElementKind::Column ? ".COLUMN." : ".BEAM.";
      const char* want_q = c.kind == IfcElementKind::Wall ? "Qto_WallBaseQuantities" : c.kind == IfcElementKind::Slab ? "Qto_SlabBaseQuantities"
                         : c.kind == IfcElementKind::Column ? "Qto_ColumnBaseQuantities" : "Qto_BeamBaseQuantities";
      d8test::Check(e.args.size() == 9 && e.args[8] == want_pre, (who + ": an element that keeps its class keeps the PredefinedType of its kind (o4)").c_str());
      d8test::Check(qset == want_q, (who + ": an element that keeps its class keeps its Qto_ set name (o5)").c_str());
    }
  }
  // o8: geometry untouched: the extrusion depth of the overridden wall-to-plate is still 4 and its profile 2 x 3.
  {
    const int solid = SolidOf(f.ents, ElementId(f.ents, "W1"));
    const auto s = f.ents.find(solid);
    const auto prof = s == f.ents.end() ? f.ents.end() : f.ents.find(RefId(s->second.args[0]));
    d8test::Check(s != f.ents.end() && Near(Real(s->second.args[3]), 4.0) && prof != f.ents.end() && Near(Real(prof->second.args[3]), 2.0) && Near(Real(prof->second.args[4]), 3.0),
                  "override: the overridden element keeps its extrusion (depth 4, profile 2 x 3) (o8)");
  }
  // o3: exactly two reports, naming the refused element and class.
  int w2 = 0, c2 = 0, other = 0;
  for (const std::string& r : report) {
    if (r.find("'W2'") != std::string::npos && r.find("'IfcRoof'") != std::string::npos) ++w2;
    else if (r.find("'C2'") != std::string::npos && r.find("'IfcDoor'") != std::string::npos) ++c2;
    else ++other;
  }
  d8test::Check(w2 == 1 && c2 == 1 && other == 0, "override: exactly the two unsupported overrides are reported, each naming element and class (o3)");

  // o6, o7: helper and IFC2x3.
  d8test::Check(IfcClassOverrideSupported("IfcWall", IfcSchema::Ifc4) && IfcClassOverrideSupported("ifcwall", IfcSchema::Ifc4) && IfcClassOverrideSupported("IFCFOOTING", IfcSchema::Ifc4),
                "override: IfcWall, ifcwall and IFCFOOTING are supported in IFC4 (o2, o6, o7)");
  d8test::Check(!IfcClassOverrideSupported("IfcFooting", IfcSchema::Ifc2x3) && IfcClassOverrideSupported("IfcMember", IfcSchema::Ifc2x3),
                "override: IfcFooting is not offered in IFC2x3, IfcMember is (o6)");
  d8test::Check(!IfcClassOverrideSupported("", IfcSchema::Ifc4) && !IfcClassOverrideSupported("IfcDoor", IfcSchema::Ifc4) && !IfcClassOverrideSupported("Wall", IfcSchema::Ifc4),
                "override: the empty name, IfcDoor and the name without the Ifc prefix are not supported (o7)");
  IfcModelSpec m23;
  m23.schema = IfcSchema::Ifc2x3;
  IfcStoreySpec s23;
  IfcElementSpec f1 = Elem(IfcElementKind::Wall, "F1", 1, 1, 1), f2 = Elem(IfcElementKind::Wall, "F2", 1, 1, 1);
  f1.ifc_class = "IfcFooting";
  f2.ifc_class = "IfcProxy";
  IfcElementSpec f3 = Elem(IfcElementKind::Slab, "F3", 1, 1, 1), f4 = Elem(IfcElementKind::Wall, "F4", 1, 1, 1), f5 = Elem(IfcElementKind::Column, "F5", 1, 1, 1), f6 = Elem(IfcElementKind::Beam, "F6", 1, 1, 1);
  f3.ifc_class = "IfcPlate";                     // 8 attributes in IFC2x3 (no PredefinedType)
  f4.ifc_class = "IfcCovering";                  // 9 attributes, PredefinedType unset
  f5.ifc_class = "IfcBuildingElementProxy";      // 9 attributes, CompositionType unset
  f6.ifc_class = "IfcMember";                    // 8 attributes
  s23.elements = {f1, f2, f3, f4, f5, f6};
  m23.storeys.push_back(s23);
  std::vector<std::string> rep23;
  const File g = ParseText(WriteIfc4(m23, &rep23));
  d8test::Check(g.ok && LayoutConforms(g, IfcSchema::Ifc2x3) && ElementCount(g.ents) == 6 && Count(g.ents, "IFCFOOTING") == 0 && Count(g.ents, "IFCWALL") == 2 && rep23.size() == 2,
                "override: in IFC2x3 IfcFooting is refused like an unknown class: both elements stay IfcWall and both are reported (o6)");
  auto cls = [&](const char* n) { return g.ok ? g.ents.at(ElementId(g.ents, n)).name : std::string("?"); };
  auto nargs = [&](const char* n) { return g.ok ? g.ents.at(ElementId(g.ents, n)).args.size() : size_t(0); };
  d8test::Check(cls("F3") == "IFCPLATE" && nargs("F3") == 8 && cls("F4") == "IFCCOVERING" && nargs("F4") == 9 && g.ents.at(ElementId(g.ents, "F4")).args[8] == "$" && cls("F5") == "IFCBUILDINGELEMENTPROXY" &&
                    nargs("F5") == 9 && g.ents.at(ElementId(g.ents, "F5")).args[8] == "$" && cls("F6") == "IFCMEMBER" && nargs("F6") == 8,
                "override: in IFC2x3 IfcPlate and IfcMember have 8 attributes, IfcCovering and IfcBuildingElementProxy 9 with the last unset (o1, o4)");
}

// ============================================================================================================================================
// Row D8-REVIT-CENSUS-2393: export only the elements visible in the view.
//
// Clauses (v1..v8):
//  v1 with visible_only unset every element is written, whatever its visible flag (negative control);
//  v2 with visible_only set a hidden element has no entity of its own and no quantity set, property set, relation, style or classification;
//  v3 the visible elements are all written, with the same GlobalId as in the full export;
//  v4 containment lists contain only visible elements;
//  v5 storeys are written even when all their elements are hidden;
//  v6 the report names the number of hidden elements left out; the full export has no such line;
//  v7 a classification or style used only by hidden elements is not written;
//  v8 the entity counts follow: elements 2 of 5, quantity sets 2, property sets 1, classification reference 1, styled items 1.
// ============================================================================================================================================
D8_EXTRA_TEST(Sq10InteropIfcVisibleOnly) {
  IfcModelSpec m;
  m.classifications = {{"Uniclass", "NBS", "2015"}};
  IfcStoreySpec a, b;
  a.name = "A";
  b.name = "B";
  IfcElementSpec w1 = Elem(IfcElementKind::Wall, "W1", 5, 0.2, 3), w2 = Elem(IfcElementKind::Wall, "W2", 4, 0.2, 3);
  IfcElementSpec s1 = Elem(IfcElementKind::Slab, "S1", 6, 4, 0.25), c1 = Elem(IfcElementKind::Column, "C1", 0.4, 0.3, 3);
  IfcElementSpec b1 = Elem(IfcElementKind::Beam, "B1", 0.2, 0.5, 6);
  w1.classifications = {Ref("Uniclass", "Ss_25_10", "Wall systems")};  // visible: reference stays
  w2.classifications = {Ref("Uniclass", "Ss_99", "Hidden only")};      // hidden: reference must not appear
  w2.visible = false;
  w2.has_colour = true;                                                // hidden: style must not appear
  c1.visible = false;                                                  // storey B has only hidden elements
  b1.visible = false;
  IfcPropertySetSpec ps;
  ps.name = "Pset_WallCommon";
  ps.properties.push_back({"Reference", "W-01", false, 0});
  w1.property_sets = {ps};
  IfcPropertySetSpec ps2 = ps;
  ps2.properties[0].text = "W-02";
  w2.property_sets = {ps2};
  s1.has_colour = true;  // visible: style stays
  a.elements = {w1, w2, s1};
  b.elements = {c1, b1};
  m.storeys = {a, b};

  std::vector<std::string> rep_full, rep_vis;
  const File full = ParseText(WriteIfc4(m, &rep_full));
  m.visible_only = true;
  const File vis = ParseText(WriteIfc4(m, &rep_vis));
  d8test::Check(full.ok && vis.ok && LayoutConforms(full, IfcSchema::Ifc4) && LayoutConforms(vis, IfcSchema::Ifc4), "visible: both exports are well-formed IFC4");

  d8test::Check(ElementCount(full.ents) == 5 && ElementId(full.ents, "W2") > 0 && ElementId(full.ents, "C1") > 0 && ElementId(full.ents, "B1") > 0,
                "visible: without the option all five elements are written, hidden flags ignored (v1)");
  d8test::Check(rep_full.empty(), "visible: the full export reports nothing (v6)");

  d8test::Check(ElementCount(vis.ents) == 2 && ElementId(vis.ents, "W2") < 0 && ElementId(vis.ents, "C1") < 0 && ElementId(vis.ents, "B1") < 0,
                "visible: only W1 and S1 remain: W2, C1, B1 are gone (v2, v8)");
  d8test::Check(ElementId(vis.ents, "W1") > 0 && ElementId(vis.ents, "S1") > 0, "visible: W1 and S1 are written (v3)");
  d8test::Check(Count(vis.ents, "IFCELEMENTQUANTITY") == 2 && Count(vis.ents, "IFCPROPERTYSET") == 1 && Count(vis.ents, "IFCRELDEFINESBYPROPERTIES") == 3,
                "visible: 2 quantity sets, 1 property set and 3 defining relations - nothing left over for the hidden elements (v2, v8)");
  d8test::Check(Count(vis.ents, "IFCCLASSIFICATIONREFERENCE") == 1 && Count(vis.ents, "IFCRELASSOCIATESCLASSIFICATION") == 1 && Count(vis.ents, "IFCCLASSIFICATION") == 1,
                "visible: only the reference of the visible wall is written (v7, v8)");
  d8test::Check(Count(vis.ents, "IFCSTYLEDITEM") == 1 && Count(full.ents, "IFCSTYLEDITEM") == 2, "visible: the hidden wall's style is gone, the slab's stays (full export: 2) (v7, v8)");
  // v3: GlobalIds of the elements that remain are those of the full export.
  auto guid = [](const File& f, const char* n) {
    const int id = ElementId(f.ents, n);
    return id < 0 ? std::string() : f.ents.at(id).args[0];
  };
  d8test::Check(!guid(vis, "W1").empty() && guid(vis, "W1") == guid(full, "W1") && guid(vis, "S1") == guid(full, "S1"),
                "visible: the remaining elements keep the GlobalIds they have in the full export (v3)");
  // v4: containment.
  const std::vector<int> cont = IdsOf(vis.ents, "IFCRELCONTAINEDINSPATIALSTRUCTURE");
  d8test::Check(cont.size() == 1, "visible: storey B has no contained elements, so only storey A has a containment relation (v4, v5)");
  if (cont.size() == 1) {
    std::vector<int> want = {ElementId(vis.ents, "W1"), ElementId(vis.ents, "S1")};
    d8test::Check(RefList(vis.ents.at(cont[0]).args[4]) == want, "visible: the containment list is exactly W1 and S1 in order (v4)");
  }
  d8test::Check(Count(vis.ents, "IFCBUILDINGSTOREY") == 2, "visible: both storeys are written although B has no visible element (v5)");
  d8test::Check(rep_vis.size() == 1 && rep_vis[0] == "3 hidden elements left out", "visible: the report says '3 hidden elements left out' (v6)");
}

// ============================================================================================================================================
// Row D8-REVIT-IFC-0001: the schema of the export can be chosen, IFC2x3 or IFC4.
//
// Clauses (x1..x9):
//  x1 IFC4 (default): FILE_SCHEMA(('IFC4')), OwnerHistory unset ($) on rooted entities, 9-attribute elements, 5-attribute quantities, 7- and 6-attribute classification;
//  x2 IFC2x3: FILE_SCHEMA(('IFC2X3')); exactly one IfcOwnerHistory (with IfcPersonAndOrganization, IfcPerson, IfcOrganization, IfcApplication) that every
//     rooted entity references; wall, column, beam 8 attributes, slab 9 with PredefinedType FLOOR, quantities 4 attributes, classification 4 and 4;
//  x3 styles in IFC2x3 are wrapped in IfcPresentationStyleAssignment, in IFC4 they are not;
//  x4 both schemas contain the same number of each element class and each spatial / quantity / property entity (the choice changes layout, not content);
//  x5 the 2x3 classification uses '' for an unlisted Source / Edition (mandatory there), IFC4 uses $;
//  x6 the file description names the schema's default view definition: IFC4 CoordinationView, IFC2x3 CoordinationView_V2.0, or the model's own text;
//  x7 every #ref resolves and the GlobalIds are valid and unique in both;
//  x8 the entity ids of one schema's file are a permutation-free 1..N sequence (no gaps);
//  x9 the same model gives the same bytes twice (determinism);
//  x10 the spatial hierarchy: Project aggregates Site, Site aggregates Building, Building aggregates the storeys in order, each storey contains exactly its own elements.
// ============================================================================================================================================
D8_EXTRA_TEST(Sq10InteropIfcSchemaChoiceLayouts) {
  IfcModelSpec m;
  m.classifications = {{"Uniclass", "NBS", "2015"}};
  IfcStoreySpec st;
  st.name = "L1";
  IfcElementSpec w = Elem(IfcElementKind::Wall, "W1", 5, 0.2, 3), s = Elem(IfcElementKind::Slab, "S1", 6, 4, 0.25);
  IfcElementSpec c = Elem(IfcElementKind::Column, "C1", 0.4, 0.3, 3), b = Elem(IfcElementKind::Beam, "B1", 0.2, 0.5, 6);
  IfcPropertySetSpec ps;
  ps.name = "Pset_WallCommon";
  ps.properties.push_back({"IsExternal", "T", false, 0});
  w.property_sets = {ps};
  w.classifications = {Ref("Uniclass", "Ss_25_10", "Wall systems"), Ref("Other", "X1", "")};
  s.has_colour = true;
  s.colour_r = 0.3;
  st.elements = {w, s, c, b};
  m.storeys = {st, st};
  m.storeys[1].name = "L2";
  m.storeys[1].elevation = 3;

  IfcModelSpec m4 = m, m23 = m;
  m4.schema = IfcSchema::Ifc4;
  m23.schema = IfcSchema::Ifc2x3;
  const std::string t4 = WriteIfc4(m4), t23 = WriteIfc4(m23);
  d8test::Check(t4 == WriteIfc4(m4) && t23 == WriteIfc4(m23), "schema: the same model gives the same bytes twice (x9)");
  const File f4 = ParseText(t4), f23 = ParseText(t23);
  d8test::Check(f4.ok && f23.ok, "schema: both files are well-formed STEP");
  d8test::Check(LayoutConforms(f4, IfcSchema::Ifc4), "schema: the IFC4 file has the IFC4 attribute count on every entity and resolves every reference (x1, x7)");
  d8test::Check(LayoutConforms(f23, IfcSchema::Ifc2x3), "schema: the IFC2x3 file has the IFC2x3 attribute count on every entity and resolves every reference (x2, x7)");
  d8test::Check(GuidsValid(f4) && GuidsValid(f23), "schema: GlobalIds valid and unique in both files (x7)");
  d8test::Check(t4.find("FILE_SCHEMA(('IFC4'));") != std::string::npos && t4.find("FILE_SCHEMA(('IFC2X3'));") == std::string::npos, "schema: the IFC4 file names IFC4 (x1)");
  d8test::Check(t23.find("FILE_SCHEMA(('IFC2X3'));") != std::string::npos && t23.find("FILE_SCHEMA(('IFC4'));") == std::string::npos, "schema: the 2x3 file names IFC2X3 (x2)");
  d8test::Check(t4.find("ViewDefinition [CoordinationView]") != std::string::npos, "schema: IFC4 default view definition is CoordinationView (x6)");
  d8test::Check(t23.find("ViewDefinition [CoordinationView_V2.0]") != std::string::npos, "schema: IFC2x3 default view definition is CoordinationView_V2.0 (x6)");
  IfcModelSpec mv = m23;
  mv.view_definition = "MyView";
  d8test::Check(WriteIfc4(mv).find("ViewDefinition [MyView]") != std::string::npos && WriteIfc4(mv).find("CoordinationView") == std::string::npos,
                "schema: an explicit view definition replaces the default (x6)");

  // x8: ids 1..N without gaps.
  for (const File* f : {&f4, &f23}) {
    int expect = 1;
    bool dense = true;
    for (const auto& kv : f->ents) dense = dense && kv.first == expect++;
    d8test::Check(dense, "schema: entity ids run 1..N without gaps (x8)");
  }

  // x1: IFC4 specifics.
  bool oh_unset4 = true;
  for (const char* n : {"IFCPROJECT", "IFCSITE", "IFCBUILDING", "IFCBUILDINGSTOREY", "IFCWALL", "IFCSLAB", "IFCRELAGGREGATES", "IFCELEMENTQUANTITY", "IFCPROPERTYSET", "IFCRELASSOCIATESCLASSIFICATION"})
    for (int id : IdsOf(f4.ents, n)) oh_unset4 = oh_unset4 && f4.ents.at(id).args[1] == "$";
  d8test::Check(oh_unset4 && Count(f4.ents, "IFCOWNERHISTORY") == 0, "schema: IFC4 leaves OwnerHistory unset and writes no IfcOwnerHistory (x1)");
  d8test::Check(f4.ents.at(ElementId(f4.ents, "W1")).args[8] == ".STANDARD." && f4.ents.at(ElementId(f4.ents, "S1")).args[8] == ".FLOOR.", "schema: IFC4 walls and slabs carry PredefinedType (x1)");
  d8test::Check(Count(f4.ents, "IFCSTYLEDITEM") == 2 && Count(f4.ents, "IFCPRESENTATIONSTYLEASSIGNMENT") == 0, "schema: IFC4 styles are not wrapped (x3)");

  // x2: IFC2x3 specifics.
  const std::vector<int> ohs = IdsOf(f23.ents, "IFCOWNERHISTORY");
  d8test::Check(ohs.size() == 1 && Count(f23.ents, "IFCPERSON") == 1 && Count(f23.ents, "IFCORGANIZATION") == 1 && Count(f23.ents, "IFCAPPLICATION") == 1 &&
                    Count(f23.ents, "IFCPERSONANDORGANIZATION") == 1,
                "schema: IFC2x3 has exactly one IfcOwnerHistory with its person, organization and application (x2)");
  if (ohs.size() == 1) {
    bool all_ref = true;
    int rooted = 0;
    for (const auto& kv : f23.ents) {
      if (kv.second.args.empty()) continue;
      const std::string& a0 = kv.second.args[0];
      if (a0.size() != 24 || a0.front() != '\'') continue;  // rooted entities start with the GlobalId string
      ++rooted;
      all_ref = all_ref && RefId(kv.second.args[1]) == ohs[0];
    }
    d8test::Check(rooted > 20 && all_ref, "schema: every rooted entity of the 2x3 file references the owner history (x2)");
    const Entity& oh = f23.ents.at(ohs[0]);
    d8test::Check(oh.args[3] == ".ADDED." && oh.args[7] == "0", "schema: the owner history has ChangeAction ADDED and a CreationDate (x2)");
  }
  d8test::Check(f23.ents.at(ElementId(f23.ents, "S1")).args[8] == ".FLOOR." && f23.ents.at(ElementId(f23.ents, "W1")).args.size() == 8 &&
                    f23.ents.at(ElementId(f23.ents, "C1")).args.size() == 8 && f23.ents.at(ElementId(f23.ents, "B1")).args.size() == 8,
                "schema: in IFC2x3 the slab keeps FLOOR, wall column beam stop at Tag (x2)");
  d8test::Check(Count(f23.ents, "IFCSTYLEDITEM") == 2 && Count(f23.ents, "IFCPRESENTATIONSTYLEASSIGNMENT") == 1, "schema: IFC2x3 wraps the shared style in one IfcPresentationStyleAssignment (x3)");
  for (int id : IdsOf(f23.ents, "IFCSTYLEDITEM")) {
    const std::vector<int> sty = RefList(f23.ents.at(id).args[1]);
    d8test::Check(sty.size() == 1 && f23.ents.at(sty[0]).name == "IFCPRESENTATIONSTYLEASSIGNMENT", "schema: the styled item of 2x3 points at the assignment, not at the style (x3)");
  }

  // x10: the spatial hierarchy in both schemas: Project -> Site -> Building -> (L1, L2), each storey containing its own four elements.
  for (const File* f : {&f4, &f23}) {
    const std::vector<int> proj = IdsOf(f->ents, "IFCPROJECT"), site = IdsOf(f->ents, "IFCSITE"), bld = IdsOf(f->ents, "IFCBUILDING"), sto = IdsOf(f->ents, "IFCBUILDINGSTOREY");
    bool chain = proj.size() == 1 && site.size() == 1 && bld.size() == 1 && sto.size() == 2;
    int p2s = 0, s2b = 0, b2s = 0;
    for (int id : IdsOf(f->ents, "IFCRELAGGREGATES")) {
      const Entity& r = f->ents.at(id);
      const int from = RefId(r.args[4]);
      const std::vector<int> to = RefList(r.args[5]);
      if (chain && from == proj[0] && to == std::vector<int>({site[0]})) ++p2s;
      if (chain && from == site[0] && to == std::vector<int>({bld[0]})) ++s2b;
      if (chain && from == bld[0] && to == std::vector<int>({sto[0], sto[1]})) ++b2s;
    }
    d8test::Check(chain && p2s == 1 && s2b == 1 && b2s == 1, "schema: project aggregates the site, the site the building, the building the storeys L1 and L2 in order (x10)");
    bool contained = chain;
    for (size_t k = 0; contained && k < 2; ++k) {
      int found = 0;
      for (int id : IdsOf(f->ents, "IFCRELCONTAINEDINSPATIALSTRUCTURE")) {
        const Entity& r = f->ents.at(id);
        if (RefId(r.args[5]) != sto[k]) continue;
        ++found;
        const std::vector<int> els = RefList(r.args[4]);
        contained = contained && els.size() == 4 && f->ents.at(els[0]).name == "IFCWALL" && f->ents.at(els[1]).name == "IFCSLAB" && f->ents.at(els[2]).name == "IFCCOLUMN" && f->ents.at(els[3]).name == "IFCBEAM";
      }
      contained = contained && found == 1;
    }
    d8test::Check(contained && Unquote(f->ents.at(sto[0]).args[2]) == "L1" && Unquote(f->ents.at(sto[1]).args[2]) == "L2",
                  "schema: each storey contains exactly its wall, slab, column and beam in order, in one containment relation (x10)");
  }

  // x4: same content counts.
  bool same = true;
  for (const char* n : {"IFCPROJECT", "IFCSITE", "IFCBUILDING", "IFCBUILDINGSTOREY", "IFCWALL", "IFCSLAB", "IFCCOLUMN", "IFCBEAM", "IFCRELAGGREGATES", "IFCRELCONTAINEDINSPATIALSTRUCTURE",
                        "IFCRELDEFINESBYPROPERTIES", "IFCELEMENTQUANTITY", "IFCQUANTITYLENGTH", "IFCQUANTITYAREA", "IFCQUANTITYVOLUME", "IFCPROPERTYSET", "IFCCLASSIFICATION",
                        "IFCCLASSIFICATIONREFERENCE", "IFCRELASSOCIATESCLASSIFICATION", "IFCSURFACESTYLE", "IFCEXTRUDEDAREASOLID"})
    same = same && Count(f4.ents, n) == Count(f23.ents, n);
  d8test::Check(same && Count(f4.ents, "IFCWALL") == 2 && Count(f4.ents, "IFCSLAB") == 2 && Count(f4.ents, "IFCQUANTITYLENGTH") == 2 * (3 + 2 + 1 + 1) &&
                    Count(f4.ents, "IFCCLASSIFICATIONREFERENCE") == 2 && Count(f4.ents, "IFCCLASSIFICATION") == 2,
                "schema: both schemas contain the same entities per class: 2 walls, 2 slabs, 14 length quantities, 2 classification references (x4)");

  // x5: classification attribute lists.
  const std::vector<int> cl4 = IdsOf(f4.ents, "IFCCLASSIFICATION"), cl23 = IdsOf(f23.ents, "IFCCLASSIFICATION");
  if (cl4.size() == 2 && cl23.size() == 2) {
    const Entity &u4 = f4.ents.at(cl4[0]), &o4 = f4.ents.at(cl4[1]), &u23 = f23.ents.at(cl23[0]), &o23 = f23.ents.at(cl23[1]);
    d8test::Check(Unquote(u23.args[0]) == "NBS" && Unquote(u23.args[1]) == "2015" && u23.args[2] == "$" && Unquote(u23.args[3]) == "Uniclass",
                  "schema: IFC2x3 IfcClassification is (Source, Edition, EditionDate, Name) (x2)");
    d8test::Check(o23.args[0] == "''" && o23.args[1] == "''" && Unquote(o23.args[3]) == "Other", "schema: an unlisted system has '' Source and Edition in IFC2x3, where they are mandatory (x5)");
    d8test::Check(o4.args[0] == "$" && o4.args[1] == "$" && Unquote(o4.args[3]) == "Other" && Unquote(u4.args[3]) == "Uniclass", "schema: the same system has $ in IFC4 (x5)");
  } else {
    d8test::Check(false, "schema: two classifications in both files (x5)");
  }
  const std::vector<int> cr23 = IdsOf(f23.ents, "IFCCLASSIFICATIONREFERENCE");
  if (!cr23.empty()) {
    const Entity& r = f23.ents.at(cr23[0]);
    d8test::Check(Unquote(r.args[1]) == "Ss_25_10" && Unquote(r.args[2]) == "Wall systems" && f23.ents.at(RefId(r.args[3])).name == "IFCCLASSIFICATION",
                  "schema: IFC2x3 IfcClassificationReference is (Location, ItemReference, Name, ReferencedSource) (x2)");
  }
  // quantities: 2x3 has no Formula, value in the 4th place
  const std::vector<int> q23 = IdsOf(f23.ents, "IFCQUANTITYLENGTH");
  d8test::Check(!q23.empty() && f23.ents.at(q23[0]).args.size() == 4 && Near(Real(f23.ents.at(q23[0]).args[3]), 5.0), "schema: IFC2x3 IfcQuantityLength is (Name, Description, Unit, Value) with the wall Length 5 first (x2)");
}

// ============================================================================================================================================
// Row D8-REVIT-IFC-0029: a list of schema and model view choices, each setting the export.
//
// Clauses (p1..p6):
//  p1 the list offers IFC2x3 Coordination View 2.0 (schema 2x3, view CoordinationView_V2.0), IFC4 Reference View (IFC4, ReferenceView_V1.2) and
//     IFC4 Design Transfer View (IFC4, DesignTransferView_V1.0), three entries with distinct keys and non-empty labels;
//  p2 applying a preset sets the model's schema and view definition and nothing else (name fields, elements);
//  p3 the file written for a preset carries that schema in FILE_SCHEMA and that view in FILE_DESCRIPTION, and has the layout of the schema;
//  p4 an unknown key is refused and leaves the model unchanged;
//  p5 applying a second preset replaces the first (no residue);
//  p6 the names are the published model view definition identifiers (buildingSMART) - fixed strings pinned above.
// ============================================================================================================================================
D8_EXTRA_TEST(Sq10InteropIfcExportPresets) {
  const std::vector<IfcExportPreset>& list = IfcExportPresets();
  d8test::Check(list.size() == 3, "presets: three choices are offered (p1)");
  struct Want {
    const char* key;
    IfcSchema schema;
    const char* view;
    const char* label;
  };
  const Want want[] = {{"ifc2x3-coordination-v2", IfcSchema::Ifc2x3, "CoordinationView_V2.0", "IFC2x3 Coordination View 2.0"},
                       {"ifc4-reference-view", IfcSchema::Ifc4, "ReferenceView_V1.2", "IFC4 Reference View"},
                       {"ifc4-design-transfer", IfcSchema::Ifc4, "DesignTransferView_V1.0", "IFC4 Design Transfer View"}};
  std::set<std::string> keys;
  for (const IfcExportPreset& p : list) keys.insert(p.key);
  d8test::Check(keys.size() == list.size(), "presets: the keys are distinct (p1)");
  for (const Want& w : want) {
    const IfcExportPreset* found = nullptr;
    for (const IfcExportPreset& p : list)
      if (p.key == w.key) found = &p;
    const std::string who = w.key;
    d8test::Check(found && found->schema == w.schema && found->view_definition == w.view && found->label == w.label, (who + ": schema, view definition and label are as listed (p1, p6)").c_str());

    IfcModelSpec m;
    m.project_name = "Keep";
    m.storeys.resize(1);
    m.storeys[0].elements.push_back(Elem(IfcElementKind::Wall, "W", 1, 1, 1));
    m.visible_only = true;
    d8test::Check(IfcApplyExportPreset(m, w.key), (who + ": the preset can be applied (p2)").c_str());
    d8test::Check(m.schema == w.schema && m.view_definition == w.view && m.project_name == "Keep" && m.visible_only && m.storeys[0].elements.size() == 1,
                  (who + ": applying sets schema and view only, other fields stay (p2)").c_str());
    const File f = ParseText(WriteIfc4(m));
    const bool v4 = w.schema == IfcSchema::Ifc4;
    d8test::Check(f.ok && LayoutConforms(f, w.schema) && f.text.find(std::string("FILE_SCHEMA(('") + (v4 ? "IFC4" : "IFC2X3") + "'));") != std::string::npos &&
                      f.text.find(std::string("FILE_DESCRIPTION(('ViewDefinition [") + w.view + "]'),'2;1');") != std::string::npos,
                  (who + ": the file carries the preset's schema, view and the schema's layout (p3)").c_str());
  }
  IfcModelSpec m;
  m.schema = IfcSchema::Ifc4;
  m.view_definition = "Keep";
  d8test::Check(!IfcApplyExportPreset(m, "ifc9-nonsense") && !IfcApplyExportPreset(m, "") && m.schema == IfcSchema::Ifc4 && m.view_definition == "Keep",
                "presets: an unknown or empty key is refused and the model stays as it was (p4)");
  IfcApplyExportPreset(m, "ifc2x3-coordination-v2");
  IfcApplyExportPreset(m, "ifc4-design-transfer");
  d8test::Check(m.schema == IfcSchema::Ifc4 && m.view_definition == "DesignTransferView_V1.0", "presets: the second preset replaces the first completely (p5)");
}

// ============================================================================================================================================
// Row D8-ARCHICAD-CENSUS-0271: walls and columns that cross storey elevations are cut at them on export.
//
// Clauses (k1..k10):
//  k1 a vertical wall or column [z0, z1] is cut at each storey elevation e with z0 + 1e-6 < e < z1 - 1e-6; the pieces cover [z0, z1] without gap or overlap;
//  k2 each piece goes to the storey with the highest elevation at or below its bottom (the lowest storey if it starts below all);
//  k3 piece names "<name> [k/n]" bottom to top; every other field is the element's (dimensions, kind, property sets, colour, class);
//  k4 an element that ends exactly at an elevation, or within 1e-6 of it, is not cut and keeps its name (no sliver);
//  k5 slabs, beams and elements whose axis is not +z are never cut; storeys with unordered elevations work;
//  k6 the sum of piece volumes equals the volume of the element (closed form), and the IFC file written with split_multistorey has the pieces as separate
//     elements with their own quantities (Height = piece depth) and the containment of k2;
//  k7 with split_multistorey unset nothing is cut (negative control);
//  k8 the report says how many pieces were added.
// Worked example: storeys L1 at 0, L2 at 3, L3 at 6. Column 0.4 x 0.3 from z = 0 to 9: cuts 3, 6 => three pieces of depth 3 in L1, L2, L3.
// Wall 5 x 0.2 from z = 1 to 7: cuts 3, 6 => depths 2, 3, 1 in L1, L2, L3. Column from 0 to 3 exactly: unchanged. Column 3 to 6.0000005: unchanged.
// ============================================================================================================================================
D8_EXTRA_TEST(Sq10InteropIfcSplitAtStoreys) {
  auto at = [](IfcElementSpec e, double z) {
    e.origin.z = z;
    return e;
  };
  IfcStoreySpec l1, l2, l3;
  l1.name = "L1";
  l1.elevation = 0;
  l2.name = "L2";
  l2.elevation = 3;
  l3.name = "L3";
  l3.elevation = 6;
  IfcElementSpec col = at(Elem(IfcElementKind::Column, "Col", 0.4, 0.3, 9), 0);
  col.has_colour = true;
  col.colour_r = 0.25;
  col.ifc_class = "IfcMember";
  IfcPropertySetSpec ps;
  ps.name = "Pset_X";
  ps.properties.push_back({"P", "v", false, 0});
  col.property_sets = {ps};
  IfcElementSpec wall = at(Elem(IfcElementKind::Wall, "Wall", 5, 0.2, 6), 1);
  IfcElementSpec exact = at(Elem(IfcElementKind::Column, "Exact", 0.4, 0.3, 3), 0);
  IfcElementSpec near_top = at(Elem(IfcElementKind::Column, "Near", 0.4, 0.3, 3.0000005), 3);
  IfcElementSpec near_bottom = at(Elem(IfcElementKind::Column, "NearBot", 0.4, 0.3, 2.9999995), 3.0000005);
  IfcElementSpec slab = at(Elem(IfcElementKind::Slab, "Slab", 6, 4, 8), 0);        // vertical-looking dimensions but a slab: never cut
  IfcElementSpec beam = at(Elem(IfcElementKind::Beam, "Beam", 0.2, 0.5, 10), 0);   // spans all elevations, never cut
  IfcElementSpec lying = at(Elem(IfcElementKind::Column, "Lying", 0.4, 0.3, 9), 0);
  lying.axis_z = {1, 0, 0};                                                         // not vertical: never cut
  IfcElementSpec down = at(Elem(IfcElementKind::Column, "Down", 0.4, 0.3, 9), 0);
  down.axis_z = {0, 0, -1};                                                         // downward extrusion: not cut
  IfcElementSpec below = at(Elem(IfcElementKind::Wall, "Below", 5, 0.2, 5), -2);   // -2 .. 3: starts below the lowest storey, one cut? no: cut at 0
  l1.elements = {col, wall, exact, near_top, near_bottom, slab, beam, lying, down, below};
  const std::vector<IfcStoreySpec> in = {l1, l2, l3};

  const std::vector<IfcStoreySpec> out = IfcSplitAtStoreys(in);
  d8test::Check(out.size() == 3 && out[0].name == "L1" && out[1].name == "L2" && out[2].name == "L3" && out[1].elevation == 3, "split: the storeys are kept in order with their elevations");
  auto find = [&](const std::string& name, int* storey) -> const IfcElementSpec* {
    for (size_t i = 0; i < out.size(); ++i)
      for (const IfcElementSpec& e : out[i].elements)
        if (e.name == name) {
          if (storey) *storey = static_cast<int>(i);
          return &e;
        }
    return nullptr;
  };
  // Column 0..9 -> three pieces of depth 3 (k1, k2, k3).
  for (int k = 0; k < 3; ++k) {
    int s = -1;
    const IfcElementSpec* p = find("Col [" + std::to_string(k + 1) + "/3]", &s);
    const std::string who = "Col [" + std::to_string(k + 1) + "/3]";
    d8test::Check(p && s == k && Near(p->origin.z, 3.0 * k) && Near(p->depth, 3.0), (who + ": bottom " + std::to_string(3 * k) + ", depth 3, in storey L" + std::to_string(k + 1) + " (k1, k2)").c_str());
    d8test::Check(p && p->kind == IfcElementKind::Column && p->x_dim == 0.4 && p->y_dim == 0.3 && p->property_sets.size() == 1 && p->has_colour && p->colour_r == 0.25 && p->ifc_class == "IfcMember",
                  (who + ": dimensions, property sets, colour and class are the element's (k3)").c_str());
  }
  d8test::Check(!find("Col", nullptr), "split: the uncut name does not survive when the element is cut (k3)");
  // Wall 1..7 -> depths 2, 3, 1.
  const double wd[3] = {2, 3, 1}, wz[3] = {1, 3, 6};
  for (int k = 0; k < 3; ++k) {
    int s = -1;
    const IfcElementSpec* p = find("Wall [" + std::to_string(k + 1) + "/3]", &s);
    const std::string who = "Wall piece " + std::to_string(k + 1);
    d8test::Check(p && s == k && Near(p->origin.z, wz[k]) && Near(p->depth, wd[k]) && p->kind == IfcElementKind::Wall && p->x_dim == 5, (who + ": bottom, depth and storey as worked out (k1, k2)").c_str());
  }
  // k4: no cut, original names, in the storey they were listed in.
  int s = -1;
  const IfcElementSpec* e = find("Exact", &s);
  d8test::Check(e && s == 0 && Near(e->depth, 3.0) && !find("Exact [1/2]", nullptr), "split: a column ending exactly at an elevation is not cut (k4)");
  e = find("Near", &s);
  d8test::Check(e && s == 0 && Near(e->depth, 3.0000005, 1e-12) && !find("Near [1/2]", nullptr), "split: a column ending 5e-7 above an elevation is not cut (k4)");
  e = find("NearBot", &s);
  d8test::Check(e && s == 0 && Near(e->origin.z, 3.0000005, 1e-12) && !find("NearBot [1/2]", nullptr), "split: a column starting 5e-7 above an elevation is not cut (k4)");
  // k5: never cut.
  d8test::Check(find("Slab", &s) && s == 0 && find("Beam", &s) && s == 0 && find("Lying", &s) && s == 0 && find("Down", &s) && s == 0 && !find("Slab [1/2]", nullptr) && !find("Beam [1/2]", nullptr) &&
                    !find("Lying [1/2]", nullptr) && !find("Down [1/2]", nullptr),
                "split: slabs, beams, non-vertical and downward elements are never cut (k5)");
  // Starts below the lowest storey: cut at 0 and 3? depth 5 from -2: spans [-2, 3]; cut at 0 only (3 is the end). Pieces: [-2,0] in L1 (lowest), [0,3] in L1.
  const IfcElementSpec* b1 = find("Below [1/2]", &s);
  d8test::Check(b1 && s == 0 && Near(b1->origin.z, -2.0) && Near(b1->depth, 2.0), "split: a piece below the lowest storey goes to the lowest storey (k2)");
  const IfcElementSpec* b2 = find("Below [2/2]", &s);
  d8test::Check(b2 && s == 0 && Near(b2->origin.z, 0.0) && Near(b2->depth, 3.0), "split: the upper piece [0, 3] of the wall starting below the lowest storey is in L1 (k1, k2)");
  // total number of elements: 10 inputs, +2 (col) +2 (wall) +1 (below) = 15 (k1)
  size_t total = 0;
  for (const IfcStoreySpec& st : out) total += st.elements.size();
  d8test::Check(total == 15, "split: 10 elements become 15 (column 3, wall 3, wall below 2, seven uncut) (k1)");
  // volume conservation (k1, k6): sum of piece volumes of Col and Wall equal 0.4*0.3*9 and 5*0.2*6.
  double vc = 0, vw = 0;
  for (const IfcStoreySpec& st : out)
    for (const IfcElementSpec& x : st.elements) {
      if (x.name.rfind("Col [", 0) == 0) vc += x.x_dim * x.y_dim * x.depth;
      if (x.name.rfind("Wall [", 0) == 0) vw += x.x_dim * x.y_dim * x.depth;
    }
  d8test::Check(Near(vc, 0.4 * 0.3 * 9) && Near(vw, 5 * 0.2 * 6), "split: piece volumes add up to the volume of the whole element (k1)");

  // An empty storey list and a single storey (no elevation to cut at) are fine.
  d8test::Check(IfcSplitAtStoreys({}).empty(), "split: no storeys, nothing to do");
  IfcStoreySpec only = l1;
  only.elements = {col};
  const std::vector<IfcStoreySpec> one = IfcSplitAtStoreys({only});
  d8test::Check(one.size() == 1 && one[0].elements.size() == 1 && one[0].elements[0].name == "Col", "split: with one storey elevation at 0 (the element's bottom) there is nothing to cut at (k4)");
  // Unordered storeys: elevations 6, 0, 3 in that order; the pieces go to the right storey by elevation, not by list position.
  std::vector<IfcStoreySpec> shuffled = {l3, l1, l2};
  shuffled[1].elements = {col};
  const std::vector<IfcStoreySpec> sh = IfcSplitAtStoreys(shuffled);
  d8test::Check(sh.size() == 3 && sh[0].name == "L3" && sh[0].elements.size() == 1 && Near(sh[0].elements[0].origin.z, 6.0) && sh[1].elements.size() == 1 && Near(sh[1].elements[0].origin.z, 0.0) &&
                    sh[2].elements.size() == 1 && Near(sh[2].elements[0].origin.z, 3.0),
                "split: with storeys listed 6, 0, 3 the pieces land in the storeys of their elevations (k2, k5)");

  // Two storeys at the same elevation 3: the column is cut once there, not twice.
  IfcStoreySpec l2b = l2;
  l2b.name = "L2b";
  l2b.elements.clear();
  IfcStoreySpec l1d = l1;
  l1d.elements = {col};
  const std::vector<IfcStoreySpec> dup = IfcSplitAtStoreys({l1d, l2, l2b, l3});
  size_t dup_pieces = 0;
  for (const IfcStoreySpec& st2 : dup) dup_pieces += st2.elements.size();
  d8test::Check(dup_pieces == 3, "split: with two storeys at the same elevation 3 the column 0..9 is cut into three pieces, not four (k1)");

  // k6, k7, k8 through the file.
  IfcModelSpec m;
  m.storeys = in;
  m.storeys[0].elements = {col, wall};
  std::vector<std::string> rep_off, rep_on;
  const File off = ParseText(WriteIfc4(m, &rep_off));
  m.split_multistorey = true;
  const File on = ParseText(WriteIfc4(m, &rep_on));
  d8test::Check(off.ok && on.ok && LayoutConforms(on, IfcSchema::Ifc4), "split: both files are well-formed IFC4");
  d8test::Check(ElementCount(off.ents) == 2 && ElementId(off.ents, "Col") > 0 && rep_off.empty(), "split: without the option nothing is cut and nothing is reported (k7)");
  d8test::Check(ElementCount(on.ents) == 6 && ElementId(on.ents, "Col") < 0 && ElementId(on.ents, "Col [3/3]") > 0 && ElementId(on.ents, "Wall [3/3]") > 0,
                "split: with the option the column and the wall become three pieces each (k6)");
  d8test::Check(rep_on.size() == 1 && rep_on[0] == "4 pieces added by cutting elements at storey elevations", "split: the report says 4 pieces were added (k8)");
  // quantities of the pieces: Height of 'Wall [1/3]' is 2, of '[2/3]' 3, of '[3/3]' 1.
  const double hw[3] = {2, 3, 1};
  for (int k = 0; k < 3; ++k) {
    const int id = ElementId(on.ents, "Wall [" + std::to_string(k + 1) + "/3]");
    double height = -1;
    for (const auto& kv : on.ents) {
      if (kv.second.name != "IFCRELDEFINESBYPROPERTIES" || RefList(kv.second.args[4]) != std::vector<int>({id})) continue;
      const Entity& def = on.ents.at(RefId(kv.second.args[5]));
      if (def.name != "IFCELEMENTQUANTITY") continue;
      for (int q : RefList(def.args[5]))
        if (Unquote(on.ents.at(q).args[0]) == "Height") height = Real(on.ents.at(q).args[3]);
    }
    d8test::Check(id > 0 && Near(height, hw[k]), ("split: the wall piece " + std::to_string(k + 1) + " has a Height quantity equal to its depth").c_str());
  }
  // containment per storey: L1: Col[1/3], Wall[1/3]; L2: Col[2/3], Wall[2/3]; L3: Col[3/3], Wall[3/3].
  const std::vector<int> cont = IdsOf(on.ents, "IFCRELCONTAINEDINSPATIALSTRUCTURE");
  bool by_storey = cont.size() == 3;
  for (size_t k = 0; by_storey && k < 3; ++k) {
    const Entity& rel = on.ents.at(cont[k]);
    const std::vector<int> want = {ElementId(on.ents, "Col [" + std::to_string(k + 1) + "/3]"), ElementId(on.ents, "Wall [" + std::to_string(k + 1) + "/3]")};
    std::vector<int> got = RefList(rel.args[4]);
    std::sort(got.begin(), got.end());
    std::vector<int> w = want;
    std::sort(w.begin(), w.end());
    by_storey = by_storey && got == w && on.ents.at(RefId(rel.args[5])).name == "IFCBUILDINGSTOREY" && Unquote(on.ents.at(RefId(rel.args[5])).args[2]) == "L" + std::to_string(k + 1);
  }
  d8test::Check(by_storey, "split: each storey contains the piece of the column and of the wall that start in it (k2, k6)");
}

// ============================================================================================================================================
// Row D8-REVIT-IFC-0001 (continued): the content of the file in both schemas.
//
// Clauses (f1..f9):
//  f1 header: FILE_DESCRIPTION(('ViewDefinition [<view>]'),'2;1'), FILE_NAME(<name>,<time stamp>,(<author>),(''),'Dino 8','Dino 8',''), FILE_SCHEMA, in that order,
//     with the model's file name, time stamp and author written as string literals;
//  f2 STEP strings (project name with apostrophe, backslash and e-acute, site name with euro sign and a tab, building name with an emoji): an apostrophe is doubled, a backslash is doubled, a character above 127 in the basic plane is \X2\hhhh\X0\, anything else that cannot be
//     written (a character outside the plane, a control character) becomes '?'; decoded by the rules of ISO 10303-21 the names read back as given;
//  f3 STEP reals: every number in the file is an INTEGER or a REAL of the ISO 10303-21 grammar (a REAL has a point), also for 1e-7, 1.2e14 and for a
//     non-finite input, which never appears as nan or inf but is written as 0. (a zero is written 0., never as nothing);
//  f4 units: length metre, area square metre, volume cubic metre, plane angle radian, in the project's unit assignment, and the model context of dimension 3;
//  f5 placements: an element's location is its world origin minus the storey elevation, its axis the normalised axis_z, its reference direction the
//     reference direction made perpendicular to the axis (unit length); an axis not given in unit length is normalised; the storey's own placement is at its
//     elevation and the building and the site are placed at the world origin;
//  f6 bodies: the profile is the rectangle x_dim by y_dim centred at (0,0) in the profile plane, the extrusion is `depth` along the local z of the placement;
//  f7 base quantity values and names for each kind (the closed forms of the header comment of ifc_writer.h), in that order, followed by the extras;
//  f8 storeys: name and elevation as given;
//  f9 GlobalIds: 22 characters of the IFC alphabet, first character 0..3, distinct for 600 different seeds, every position using many different characters.
// ============================================================================================================================================
std::string DecodeStepString(const std::string& lit, bool& ok) {
  // lit includes the surrounding quotes
  std::string out;
  ok = lit.size() >= 2 && lit.front() == '\'' && lit.back() == '\'';
  if (!ok) return out;
  auto utf8 = [&](unsigned cp) {
    if (cp < 0x80) out.push_back(static_cast<char>(cp));
    else if (cp < 0x800) { out.push_back(static_cast<char>(0xC0 | (cp >> 6))); out.push_back(static_cast<char>(0x80 | (cp & 0x3F))); }
    else { out.push_back(static_cast<char>(0xE0 | (cp >> 12))); out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F))); out.push_back(static_cast<char>(0x80 | (cp & 0x3F))); }
  };
  for (size_t i = 1; i + 1 < lit.size();) {
    if (lit[i] == '\'') {
      if (i + 2 < lit.size() && lit[i + 1] == '\'') { out.push_back('\''); i += 2; continue; }
      ok = false;  // a lone apostrophe inside a string
      return out;
    }
    if (lit[i] == '\\') {
      if (i + 1 < lit.size() && lit[i + 1] == '\\') { out.push_back('\\'); i += 2; continue; }
      if (lit.compare(i, 4, "\\X2\\") == 0) {
        const size_t end = lit.find("\\X0\\", i + 4);
        if (end == std::string::npos || (end - (i + 4)) % 4 != 0) { ok = false; return out; }
        for (size_t k = i + 4; k < end; k += 4) utf8(static_cast<unsigned>(std::strtoul(lit.substr(k, 4).c_str(), nullptr, 16)));
        i = end + 4;
        continue;
      }
      ok = false;  // another escape: not produced by the writer
      return out;
    }
    out.push_back(lit[i]);
    ++i;
  }
  return out;
}

bool IsStepNumber(const std::string& t) {
  size_t i = 0;
  if (i < t.size() && (t[i] == '+' || t[i] == '-')) ++i;
  const size_t d0 = i;
  while (i < t.size() && std::isdigit(static_cast<unsigned char>(t[i]))) ++i;
  if (i == d0) return false;
  if (i == t.size()) return true;  // INTEGER
  if (t[i] != '.') return false;
  ++i;
  while (i < t.size() && std::isdigit(static_cast<unsigned char>(t[i]))) ++i;
  if (i == t.size()) return true;
  if (t[i] != 'E') return false;
  ++i;
  if (i < t.size() && (t[i] == '+' || t[i] == '-')) ++i;
  const size_t e0 = i;
  while (i < t.size() && std::isdigit(static_cast<unsigned char>(t[i]))) ++i;
  return i == t.size() && i > e0;
}

// Every numeric token of the DATA section outside strings and outside #refs and .ENUMS.
bool AllNumbersAreStep(const std::string& text, std::string& bad) {
  const size_t data = text.find("\nDATA;\n");
  if (data == std::string::npos) return false;
  bool in_str = false;
  std::string tok;
  auto flush = [&]() {
    if (tok.empty()) return true;
    const bool numeric_start = std::isdigit(static_cast<unsigned char>(tok[0])) || tok[0] == '+' || tok[0] == '-' || (tok[0] == '.' && tok.size() > 1 && std::isdigit(static_cast<unsigned char>(tok[1])));
    const bool ok = !numeric_start || IsStepNumber(tok);
    if (!ok) bad = tok;
    tok.clear();
    return ok;
  };
  for (size_t i = data + 7; i < text.size(); ++i) {
    const char c = text[i];
    if (c == '\'') {
      in_str = !in_str;
      if (!flush()) return false;
      continue;
    }
    if (in_str) continue;
    if (c == ',' || c == '(' || c == ')' || c == ';' || c == '=' || c == '\n' || c == '*' || c == '$') {
      if (!flush()) return false;
    } else if (c == '#') {
      tok = "#";  // a reference: skip its digits
      while (i + 1 < text.size() && std::isdigit(static_cast<unsigned char>(text[i + 1]))) ++i;
      tok.clear();
    } else {
      tok.push_back(c);
    }
  }
  return flush();
}

std::vector<double> Tup(const std::string& s) {
  std::vector<double> out;
  if (s.size() < 2 || s.front() != '(' || s.back() != ')') return out;
  for (const std::string& a : SplitArgs(s.substr(1, s.size() - 2))) out.push_back(std::strtod(a.c_str(), nullptr));
  return out;
}

struct Placed {
  bool ok = false;
  std::vector<double> loc, z, x;
  int rel_to = -1;
};
// An IfcLocalPlacement entity id -> its location and axes.
Placed PlacementOf(const Ents& e, int pl) {
  Placed r;
  const auto it = e.find(pl);
  if (it == e.end() || it->second.name != "IFCLOCALPLACEMENT" || it->second.args.size() != 2) return r;
  r.rel_to = it->second.args[0] == "$" ? -1 : RefId(it->second.args[0]);
  const auto ax = e.find(RefId(it->second.args[1]));
  if (ax == e.end() || ax->second.name != "IFCAXIS2PLACEMENT3D") return r;
  const auto loc = e.find(RefId(ax->second.args[0]));
  const auto z = e.find(RefId(ax->second.args[1]));
  const auto x = e.find(RefId(ax->second.args[2]));
  if (loc == e.end() || z == e.end() || x == e.end()) return r;
  r.loc = Tup(loc->second.args[0]);
  r.z = Tup(z->second.args[0]);
  r.x = Tup(x->second.args[0]);
  r.ok = r.loc.size() == 3 && r.z.size() == 3 && r.x.size() == 3;
  return r;
}

bool Vec3Near(const std::vector<double>& v, double a, double b, double c, double tol = 1e-9) {
  return v.size() == 3 && std::fabs(v[0] - a) <= tol && std::fabs(v[1] - b) <= tol && std::fabs(v[2] - c) <= tol;
}

// The quantity set of an element as (set name, [(entity, name, value)]).
struct QRow {
  std::string kind, name;
  double value;
};
std::pair<std::string, std::vector<QRow>> QuantitiesOf(const Ents& e, int el) {
  std::pair<std::string, std::vector<QRow>> out;
  for (const auto& kv : e) {
    if (kv.second.name != "IFCRELDEFINESBYPROPERTIES" || kv.second.args.size() != 6) continue;
    const std::vector<int> rel = RefList(kv.second.args[4]);
    if (rel.size() != 1 || rel[0] != el) continue;
    const auto def = e.find(RefId(kv.second.args[5]));
    if (def == e.end() || def->second.name != "IFCELEMENTQUANTITY") continue;
    out.first = Unquote(def->second.args[2]);
    for (int q : RefList(def->second.args[5])) out.second.push_back({e.at(q).name, Unquote(e.at(q).args[0]), std::strtod(e.at(q).args[3].c_str(), nullptr)});
  }
  return out;
}

D8_EXTRA_TEST(Sq10InteropIfcFileContentBothSchemas) {
  IfcModelSpec m;
  m.project_name = "P'1 \\ \xC3\xA9";                 // P'1 \ é
  m.site_name = "Site \xE2\x82\xAC\tS";               // Site, euro sign, tab, S
  m.building_name = "B\xF0\x9F\x98\x80X";               // B, an emoji outside the basic plane, X
  m.file_name = "x'y.ifc";
  m.timestamp = "2027-02-03T04:05:06";
  m.author = "Zo\xC3\xAB";
  IfcStoreySpec l1, l2;
  l1.name = "L1";
  l1.elevation = 0;
  l2.name = "L2";
  l2.elevation = 3.5;
  // wall in L2: origin (10,20,5) -> relative z 1.5
  IfcElementSpec w = Elem(IfcElementKind::Wall, "W", 5, 0.2, 3);
  w.origin = {10, 20, 5};
  // slab in L2: downward axis not of unit length, reference direction +y
  IfcElementSpec sl = Elem(IfcElementKind::Slab, "S", 6, 4, 0.25);
  sl.origin = {1, 2, 3.5};
  sl.axis_z = {0, 0, -2};
  sl.ref_x = {0, 1, 0};
  // column in L1: axis +y, reference direction (1,1,1) made perpendicular -> (1,0,1)/sqrt(2)
  IfcElementSpec c = Elem(IfcElementKind::Column, "C", 0.4, 0.3, 3);
  c.origin = {0.5, 0.5, 0};
  c.axis_z = {0, 1, 0};
  c.ref_x = {1, 1, 1};
  // beam in L1: axis +x, reference direction (1,1,1) made perpendicular -> (0,1,1)/sqrt(2)
  IfcElementSpec b = Elem(IfcElementKind::Beam, "B", 0.2, 0.5, 6);
  b.origin = {0, 0, 2.5};
  b.axis_z = {1, 0, 0};
  b.ref_x = {1, 1, 1};
  b.extra_quantities = {{IfcQuantityKind::Area, "Extra", 7.5}};
  // extreme numbers in L1
  IfcElementSpec x = Elem(IfcElementKind::Column, "X", 1e-7, 123456789012345.0, 0.5);
  x.origin = {std::nan(""), HUGE_VAL, 0};
  // tilted reference direction: (1,1,1) made perpendicular to the axis +z is (1,1,0)/sqrt(2)
  // reference direction parallel to the axis: any unit vector perpendicular to the axis is right
  IfcElementSpec pa = Elem(IfcElementKind::Column, "P", 1, 1, 1);
  pa.ref_x = {0, 0, 5};
  IfcElementSpec tl = Elem(IfcElementKind::Wall, "T", 1, 1, 1);
  tl.ref_x = {1, 1, 1};
  l1.elements = {c, b, x, tl, pa};
  l2.elements = {w, sl};
  m.storeys = {l1, l2};

  struct Case {
    IfcSchema schema;
    const char* tag;
    const char* schema_text;
    const char* view;
  };
  const Case cases[] = {{IfcSchema::Ifc4, "IFC4", "IFC4", "CoordinationView"}, {IfcSchema::Ifc2x3, "IFC2x3", "IFC2X3", "CoordinationView_V2.0"}};
  for (const Case& cs : cases) {
    m.schema = cs.schema;
    const std::string tag = cs.tag;
    const File f = ParseText(WriteIfc4(m));
    d8test::Check(f.ok && LayoutConforms(f, cs.schema), (tag + ": the file is well-formed and has the schema's attribute lists").c_str());
    // f1
    const std::string want_head = std::string("FILE_DESCRIPTION(('ViewDefinition [") + cs.view + "]'),'2;1');\nFILE_NAME('x''y.ifc','2027-02-03T04:05:06',('Zo\\X2\\00EB\\X0\\'),(''),'Dino 8','Dino 8','');\nFILE_SCHEMA(('" + cs.schema_text + "'));\nENDSEC;\nDATA;\n";
    d8test::Check(f.text.compare(0, 22, "ISO-10303-21;\nHEADER;\n") == 0 && f.text.compare(22, want_head.size(), want_head) == 0,
                  (tag + ": the header has FILE_DESCRIPTION, FILE_NAME (name with a doubled apostrophe, author with \\X2\\ escape) and FILE_SCHEMA in order (f1)").c_str());
    // f2: project / site / building names
    bool ok1 = false, ok2 = false, ok3 = false;
    const std::vector<int> pj = IdsOf(f.ents, "IFCPROJECT"), si = IdsOf(f.ents, "IFCSITE"), bl = IdsOf(f.ents, "IFCBUILDING");
    if (pj.size() == 1 && si.size() == 1 && bl.size() == 1) {
      const std::string pn = DecodeStepString(f.ents.at(pj[0]).args[2], ok1), sn = DecodeStepString(f.ents.at(si[0]).args[2], ok2), bn = DecodeStepString(f.ents.at(bl[0]).args[2], ok3);
      d8test::Check(ok1 && pn == "P'1 \\ \xC3\xA9", (tag + ": the project name P'1 \\ e-acute decodes to what was given (f2)").c_str());
      d8test::Check(ok2 && sn == "Site \xE2\x82\xAC?S", (tag + ": the site name with the euro sign decodes to what was given, the tab became ? (f2)").c_str());
      d8test::Check(ok3 && bn == "B?X", (tag + ": a character outside the basic plane becomes one '?' (f2)").c_str());
      d8test::Check(f.ents.at(pj[0]).args[2] == "'P''1 \\\\ \\X2\\00E9\\X0\\'", (tag + ": the project name literal is exactly 'P''1 \\\\ \\X2\\00E9\\X0\\' (f2)").c_str());
    } else {
      d8test::Check(false, (tag + ": project, site and building are written once (f2)").c_str());
    }
    // f3
    std::string bad;
    d8test::Check(AllNumbersAreStep(f.text, bad), (tag + ": every number in the DATA section is a STEP INTEGER or REAL (f3) " + bad).c_str());
    {
      // no empty list element: a zero is written 0., never as nothing
      const std::string data = f.text.substr(f.text.find("\nDATA;\n"));
      bool empty_elem = false, in_str = false;
      for (size_t i = 1; i < data.size(); ++i) {
        if (data[i] == '\'') in_str = !in_str;
        if (in_str) continue;
        const char a = data[i - 1], b = data[i];
        if ((a == ',' && b == ',') || (a == '(' && b == ',') || (a == ',' && b == ')')) empty_elem = true;
      }
      d8test::Check(!empty_elem && f.text.find("IFCCARTESIANPOINT((0.,0.,0.))") != std::string::npos && f.text.find("IFCDIRECTION((1.,0.))") != std::string::npos,
                    (tag + ": zero is written as 0. (the world origin is (0.,0.,0.)), no list element is empty (f3)").c_str());
    }
    d8test::Check(f.text.find("nan") == std::string::npos && f.text.find("inf") == std::string::npos,
                  (tag + ": no nan or inf literal is written for the non-finite input (f3)").c_str());
    d8test::Check(f.text.find("1.E-07") != std::string::npos || f.text.find("1.E-7") != std::string::npos || f.text.find("1.0E-07") != std::string::npos, (tag + ": 1e-7 is written in exponent form with a point (f3)").c_str());
    // f4 units
    const std::vector<int> si_units = IdsOf(f.ents, "IFCSIUNIT");
    std::vector<std::string> unit_texts;
    for (int id : si_units) unit_texts.push_back(f.ents.at(id).args[1] + "/" + f.ents.at(id).args[3]);
    d8test::Check(unit_texts == std::vector<std::string>({".LENGTHUNIT./.METRE.", ".AREAUNIT./.SQUARE_METRE.", ".VOLUMEUNIT./.CUBIC_METRE.", ".PLANEANGLEUNIT./.RADIAN."}),
                  (tag + ": the four units are metre, square metre, cubic metre, radian (f4)").c_str());
    const std::vector<int> ua = IdsOf(f.ents, "IFCUNITASSIGNMENT");
    d8test::Check(ua.size() == 1 && RefList(f.ents.at(ua[0]).args[0]) == si_units && !pj.empty() && RefId(f.ents.at(pj[0]).args[8]) == ua[0], (tag + ": the unit assignment lists the four units and is the project's (f4)").c_str());
    const std::vector<int> ctx = IdsOf(f.ents, "IFCGEOMETRICREPRESENTATIONCONTEXT");
    d8test::Check(ctx.size() == 1 && f.ents.at(ctx[0]).args[2] == "3" && !pj.empty() && RefList(f.ents.at(pj[0]).args[7]) == ctx, (tag + ": one model context of dimension 3 is the project's (f4)").c_str());
    // f8 storeys
    const std::vector<int> sto = IdsOf(f.ents, "IFCBUILDINGSTOREY");
    if (sto.size() == 2) {
      d8test::Check(Unquote(f.ents.at(sto[0]).args[2]) == "L1" && Unquote(f.ents.at(sto[1]).args[2]) == "L2" && Near(std::strtod(f.ents.at(sto[0]).args[9].c_str(), nullptr), 0.0) &&
                        Near(std::strtod(f.ents.at(sto[1]).args[9].c_str(), nullptr), 3.5),
                    (tag + ": storeys L1 at elevation 0 and L2 at 3.5 (f8)").c_str());
      // f5: placements
      const Placed p1 = PlacementOf(f.ents, RefId(f.ents.at(sto[0]).args[5])), p2 = PlacementOf(f.ents, RefId(f.ents.at(sto[1]).args[5]));
      const Placed pb = PlacementOf(f.ents, RefId(f.ents.at(bl[0]).args[5])), ps = PlacementOf(f.ents, RefId(f.ents.at(si[0]).args[5]));
      d8test::Check(p1.ok && p2.ok && Vec3Near(p1.loc, 0, 0, 0) && Vec3Near(p2.loc, 0, 0, 3.5) && Vec3Near(p2.z, 0, 0, 1) && Vec3Near(p2.x, 1, 0, 0), (tag + ": the storey placements are at their elevations, upright (f5)").c_str());
      d8test::Check(pb.ok && ps.ok && Vec3Near(pb.loc, 0, 0, 0) && Vec3Near(ps.loc, 0, 0, 0) && p2.rel_to == RefId(f.ents.at(bl[0]).args[5]) && pb.rel_to == RefId(f.ents.at(si[0]).args[5]) && ps.rel_to == -1,
                    (tag + ": the site is placed in the world, the building in the site, each storey in the building (f5)").c_str());
      auto element_placement = [&](const char* name) { return PlacementOf(f.ents, RefId(f.ents.at(ElementId(f.ents, name)).args[5])); };
      const Placed pw = element_placement("W"), pS = element_placement("S"), pc = element_placement("C"), pbm = element_placement("B");
      d8test::Check(pw.ok && Vec3Near(pw.loc, 10, 20, 1.5) && Vec3Near(pw.z, 0, 0, 1) && Vec3Near(pw.x, 1, 0, 0) && pw.rel_to == RefId(f.ents.at(sto[1]).args[5]),
                    (tag + ": wall W at (10,20,1.5) above its storey (5 - 3.5), axis +z, direction +x, placed in L2 (f5)").c_str());
      d8test::Check(pS.ok && Vec3Near(pS.loc, 1, 2, 0) && Vec3Near(pS.z, 0, 0, -1) && Vec3Near(pS.x, 0, 1, 0), (tag + ": slab S at (1,2,0): axis (0,0,-2) written as (0,0,-1), direction +y (f5)").c_str());
      d8test::Check(pc.ok && Vec3Near(pc.loc, 0.5, 0.5, 0) && Vec3Near(pc.z, 0, 1, 0) && Vec3Near(pc.x, 0.7071067811865476, 0, 0.7071067811865476) && pc.rel_to == RefId(f.ents.at(sto[0]).args[5]),
                    (tag + ": column C: axis +y, direction (1,1,1) made perpendicular to it is (1,0,1)/sqrt(2), placed in L1 (f5)").c_str());
      const Placed pp = element_placement("P");
      const double dotp = pp.ok ? pp.z[0] * pp.x[0] + pp.z[1] * pp.x[1] + pp.z[2] * pp.x[2] : 1;
      const double lenx = pp.ok ? std::sqrt(pp.x[0] * pp.x[0] + pp.x[1] * pp.x[1] + pp.x[2] * pp.x[2]) : 0;
      d8test::Check(pbm.ok && Vec3Near(pbm.loc, 0, 0, 2.5) && Vec3Near(pbm.z, 1, 0, 0) && Vec3Near(pbm.x, 0, 0.7071067811865476, 0.7071067811865476),
                    (tag + ": beam B: axis +x, direction (1,1,1) made perpendicular to it is (0,1,1)/sqrt(2) (f5)").c_str());
      d8test::Check(pp.ok && Vec3Near(pp.z, 0, 0, 1) && std::fabs(dotp) < 1e-9 && std::fabs(lenx - 1) < 1e-9,
                    (tag + ": element P: a reference direction parallel to the axis is replaced by a unit vector perpendicular to the axis (f5)").c_str());
      const Placed px = element_placement("X");
      d8test::Check(px.ok && Vec3Near(px.loc, 0, 0, 0), (tag + ": element X with a NaN and an infinite coordinate of its origin is placed at (0,0,0): a non-finite number is written as 0. (f3)").c_str());
      const Placed pt = element_placement("T");
      d8test::Check(pt.ok && Vec3Near(pt.z, 0, 0, 1) && Vec3Near(pt.x, 0.7071067811865476, 0.7071067811865476, 0), (tag + ": element T: the direction (1,1,1) made perpendicular to the axis +z is (1,1,0)/sqrt(2) (f5)").c_str());
      // f6 bodies
      for (const char* nm : {"W", "S", "C", "B", "X"}) {
        const int el = ElementId(f.ents, nm);
        const int solid = SolidOf(f.ents, el);
        const Entity& sol = f.ents.at(solid);
        const Entity& prof = f.ents.at(RefId(sol.args[0]));
        const IfcElementSpec* spec = nullptr;
        for (const IfcStoreySpec& st : m.storeys)
          for (const IfcElementSpec& es : st.elements)
            if (es.name == nm) spec = &es;
        const std::string who = std::string(nm);
        d8test::Check(spec && prof.name == "IFCRECTANGLEPROFILEDEF" && prof.args[0] == ".AREA." && Near(std::strtod(prof.args[3].c_str(), nullptr), spec->x_dim, 1e-10) &&
                          Near(std::strtod(prof.args[4].c_str(), nullptr), spec->y_dim, 1e-10) && Near(std::strtod(sol.args[3].c_str(), nullptr), spec->depth, 1e-10),
                      (tag + ": " + who + ": rectangle profile x_dim by y_dim and extrusion depth as given (f6)").c_str());
        const Entity& dir = f.ents.at(RefId(sol.args[2]));
        const Entity& pax = f.ents.at(RefId(prof.args[2]));
        d8test::Check(dir.name == "IFCDIRECTION" && Vec3Near(Tup(dir.args[0]), 0, 0, 1) && pax.name == "IFCAXIS2PLACEMENT2D" && f.ents.at(RefId(pax.args[0])).args[0] == "(0.,0.)",
                      (tag + ": " + who + ": extruded along local +z, profile centred at (0,0) (f6)").c_str());
      }
      // f7 quantities
      struct QWant {
        const char* el;
        const char* qto;
        std::vector<QRow> rows;
      };
      const std::vector<QWant> qw = {
          {"W", "Qto_WallBaseQuantities", {{"IFCQUANTITYLENGTH", "Length", 5}, {"IFCQUANTITYLENGTH", "Width", 0.2}, {"IFCQUANTITYLENGTH", "Height", 3}, {"IFCQUANTITYAREA", "GrossFootprintArea", 1.0}, {"IFCQUANTITYAREA", "GrossSideArea", 15}, {"IFCQUANTITYVOLUME", "GrossVolume", 3}}},
          {"S", "Qto_SlabBaseQuantities", {{"IFCQUANTITYLENGTH", "Depth", 0.25}, {"IFCQUANTITYLENGTH", "Perimeter", 20}, {"IFCQUANTITYAREA", "GrossArea", 24}, {"IFCQUANTITYVOLUME", "GrossVolume", 6}}},
          {"C", "Qto_ColumnBaseQuantities", {{"IFCQUANTITYLENGTH", "Length", 3}, {"IFCQUANTITYAREA", "CrossSectionArea", 0.12}, {"IFCQUANTITYVOLUME", "GrossVolume", 0.36}}},
          {"B", "Qto_BeamBaseQuantities", {{"IFCQUANTITYLENGTH", "Length", 6}, {"IFCQUANTITYAREA", "CrossSectionArea", 0.1}, {"IFCQUANTITYVOLUME", "GrossVolume", 0.6}, {"IFCQUANTITYAREA", "Extra", 7.5}}},
      };
      for (const QWant& q : qw) {
        const auto got = QuantitiesOf(f.ents, ElementId(f.ents, q.el));
        bool same = got.first == q.qto && got.second.size() == q.rows.size();
        for (size_t i = 0; same && i < q.rows.size(); ++i) same = got.second[i].kind == q.rows[i].kind && got.second[i].name == q.rows[i].name && Near(got.second[i].value, q.rows[i].value, 1e-10);
        d8test::Check(same, (tag + ": " + q.el + ": quantity set " + q.qto + " with the closed-form values in order (f7)").c_str());
      }
    } else {
      d8test::Check(false, (tag + ": two storeys are written (f8)").c_str());
    }
  }

  // f9: GlobalIds from 600 seeds.
  static const std::string alpha = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz_$";
  std::set<std::string> distinct;
  std::vector<std::set<char>> per_pos(22);
  std::set<char> first;
  bool shape = true;
  for (int i = 0; i < 600; ++i) {
    const std::string g = IfcGuid("seed|" + std::to_string(i));
    shape = shape && g.size() == 22;
    if (g.size() != 22) continue;
    distinct.insert(g);
    first.insert(g[0]);
    for (size_t k = 0; k < 22; ++k) {
      shape = shape && alpha.find(g[k]) != std::string::npos;
      per_pos[k].insert(g[k]);
    }
  }
  bool spread = true;
  for (size_t k = 1; k < 22; ++k) spread = spread && per_pos[k].size() >= 50;
  d8test::Check(shape && distinct.size() == 600, "guid: 600 seeds give 600 distinct 22-character GlobalIds of the IFC alphabet (f9)");
  d8test::Check(spread && first == std::set<char>({'0', '1', '2', '3'}), "guid: the first character takes exactly the four values 0..3, every other position at least 50 of the 64 characters (f9)");
}

}  // namespace
