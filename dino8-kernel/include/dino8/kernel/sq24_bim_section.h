#pragma once

#include <string>
#include <vector>

namespace dino8::kernel {

// Cross-section properties of arbitrary closed polyline sections, with holes. Pure plane geometry over plain numbers (one consistent
// unit system: lengths in metres give m^2 and m^4). The section lies in the (x, y) plane; Ix is about the horizontal centroidal axis
// (it integrates y^2), Iy about the vertical centroidal axis (it integrates x^2), Ixy = integral of (x - cx)(y - cy) dA.
struct SecPt {
  double x = 0, y = 0;
};

struct PolygonSectionProps {
  bool valid = false;
  std::string error;
  double area = 0;       // outer area minus the hole areas
  double cx = 0, cy = 0; // centroid
  double ix = 0, iy = 0, ixy = 0;  // second moments about the centroidal axes parallel to x and y
  double i_major = 0, i_minor = 0; // principal second moments, i_major >= i_minor
  double angle_deg = 0;            // counter-clockwise angle from +x to the major principal axis (the axis about which the moment is i_major),
                                   // in (-90, 90]; 0 when the section has no preferred direction (Ix == Iy and Ixy == 0)
};

// A loop may repeat its first vertex at the end (the extra edge has no length and changes nothing) and may run either way round. Refused: fewer
// than three vertices, a loop of zero area, a hole with a vertex strictly outside the outer loop, and holes that remove all the material
// (net area not positive).
PolygonSectionProps ComputePolygonSection(const std::vector<SecPt>& outer, const std::vector<std::vector<SecPt>>& holes);

}  // namespace dino8::kernel
