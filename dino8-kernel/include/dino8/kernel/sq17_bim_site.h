#pragma once

// Cut and fill between two triangulated ground surfaces that share one triangulation (same triangles, same plan positions, different
// heights). Metres and cubic metres, no geometry kernel.
#include <array>
#include <string>
#include <vector>

namespace dino8::kernel::sq17 {

struct SurfPoint {
  double x = 0, y = 0, z = 0;
};
struct TinSurface {
  std::vector<SurfPoint> verts;
  std::vector<std::array<int, 3>> tris;   // vertex indices, either winding
};
struct TinCutFill {
  bool ok = false;
  std::string error;
  double cut = 0, fill = 0, net = 0;      // net = fill - cut; cut and fill are volumes (>= 0)
};
// Per triangle the height difference d = proposed - existing is linear; where d > 0 material is added (fill), where d < 0 removed (cut). The volumes are the
// exact integrals of the positive and negative parts of d over the triangle. Refused when the two surfaces differ in their vertex count, triangles or plan
// positions, when a triangle index is out of range, or when there is no triangle.
TinCutFill CutAndFillTin(const TinSurface& existing, const TinSurface& proposed);

}  // namespace dino8::kernel::sq17
