#include "dino8/kernel/ifc_export_filter.h"

#include <cctype>

namespace dino8::kernel {
namespace {

std::string Lower(std::string s) {
  for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

const char* const kClassNames[] = {"IfcWall", "IfcSlab", "IfcColumn", "IfcBeam", "IfcCovering", "IfcMember", "IfcPlate", "IfcBuildingElementProxy", "IfcFooting"};

}  // namespace

std::string IfcEffectiveClass(const IfcElementSpec& e, IfcSchema schema) {
  if (!e.ifc_class.empty() && IfcClassOverrideSupported(e.ifc_class, schema)) {
    const std::string l = Lower(e.ifc_class);
    for (const char* n : kClassNames)
      if (Lower(n) == l) return n;
  }
  switch (e.kind) {
    case IfcElementKind::Wall: return "IfcWall";
    case IfcElementKind::Slab: return "IfcSlab";
    case IfcElementKind::Column: return "IfcColumn";
    case IfcElementKind::Beam: return "IfcBeam";
  }
  return "IfcBuildingElementProxy";
}

IfcModelSpec IfcFilteredModel(const IfcModelSpec& model, const IfcExportFilter& f, int* kept) {
  IfcModelSpec out = model;
  std::set<std::string> classes;
  for (const std::string& c : f.classes) classes.insert(Lower(c));
  int n = 0;
  for (size_t si = 0; si < out.storeys.size(); ++si) {
    for (size_t ei = 0; ei < out.storeys[si].elements.size(); ++ei) {
      IfcElementSpec& e = out.storeys[si].elements[ei];
      bool pass = true;
      switch (f.scope) {
        case IfcExportScope::Entire: break;
        case IfcExportScope::Visible: pass = e.visible; break;
        case IfcExportScope::Selected: pass = f.selected.count({static_cast<int>(si), static_cast<int>(ei)}) > 0; break;
      }
      if (pass) {
        switch (f.structural) {
          case IfcStructuralFilter::Any: break;
          case IfcStructuralFilter::LoadBearing: pass = e.load_bearing.has_value() && *e.load_bearing; break;
          case IfcStructuralFilter::NotLoadBearing: pass = e.load_bearing.has_value() && !*e.load_bearing; break;
          case IfcStructuralFilter::NotStated: pass = !e.load_bearing.has_value(); break;
        }
      }
      if (pass && !classes.empty()) pass = classes.count(Lower(IfcEffectiveClass(e, model.schema))) > 0;
      e.visible = pass;
      if (pass) ++n;
    }
  }
  out.visible_only = true;
  if (kept) *kept = n;
  return out;
}

}  // namespace dino8::kernel
