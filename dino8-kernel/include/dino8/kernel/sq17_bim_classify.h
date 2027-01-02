#pragma once

// Search over the classification of building elements (load-bearing or not, exterior or interior), the values that also drive the IFC properties
// LoadBearing and IsExternal (see IfcElementSpec::load_bearing and ::exterior).
#include <optional>
#include <vector>

#include "dino8/kernel/ifc_writer.h"

namespace dino8::kernel::sq17 {

// Indices (in order) of the elements whose classification equals every given filter. A filter left empty does not restrict; an element whose value is not set
// (unclassified) never matches a filter on that value, not even `false`.
std::vector<int> FindByClassification(const std::vector<IfcElementSpec>& elements, std::optional<bool> load_bearing, std::optional<bool> exterior);

}  // namespace dino8::kernel::sq17
