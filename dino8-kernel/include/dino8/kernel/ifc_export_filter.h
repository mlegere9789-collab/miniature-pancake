#pragma once

#include <set>
#include <string>
#include <utility>

#include "dino8/kernel/ifc_writer.h"

namespace dino8::kernel {

// What an IFC export contains: the scope (the entire model, what is visible, or the selected elements), narrowed by a structural-function filter and a filter on
// the IFC class ("domain": walls, slabs, columns ...) that each element is written as.
//
//   scope Entire    every element, hidden ones included;
//   scope Visible   elements whose `visible` flag is set;
//   scope Selected  exactly the elements named in `selected`, whether visible or not; each is (storey index, element index in that storey) of the model.
//   structural      Any: no filter; LoadBearing / NotLoadBearing: the element's load_bearing value is set to true / false; NotStated: it is not set.
//   classes         empty: no filter; otherwise the element's effective class (IfcEffectiveClass) must be one of them, compared without regard to case.
// An element is exported when it passes the scope and both filters.
enum class IfcExportScope { Entire, Visible, Selected };
enum class IfcStructuralFilter { Any, LoadBearing, NotLoadBearing, NotStated };

struct IfcExportFilter {
  IfcExportScope scope = IfcExportScope::Entire;
  std::set<std::pair<int, int>> selected;
  IfcStructuralFilter structural = IfcStructuralFilter::Any;
  std::set<std::string> classes;
};

// The IFC class the element is written as in `schema`: the class override when one is named and supported in that schema (see IfcClassOverrideSupported;
// the name is returned in its standard spelling, "IfcMember"), else the class of its kind ("IfcWall", "IfcSlab", "IfcColumn", "IfcBeam").
std::string IfcEffectiveClass(const IfcElementSpec& element, IfcSchema schema);

// A copy of `model` in which the elements that pass are visible and the others are not, and visible_only is set, so that WriteIfc4 writes exactly the
// elements that pass (every other entity of a left-out element is omitted, and the GlobalIds of the written elements are those of a full export). The
// argument is not changed. `kept` receives the number of elements that pass.
IfcModelSpec IfcFilteredModel(const IfcModelSpec& model, const IfcExportFilter& filter, int* kept = nullptr);

}  // namespace dino8::kernel
