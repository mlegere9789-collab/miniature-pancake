// More shader-node models (wave 29, lane geonodes2): the layer-weight pair, the light falloff, the camera data, two texture coordinates and the
// vector curves, from public definitions (the Fresnel equations of a dielectric interface, inverse-power light falloff, camera space, affine
// inverses, piecewise-linear curves). Pure data in, pure data out; invalid input is refused with std::invalid_argument.
#pragma once

#include <vector>

#include "dino8/kernel/geonodes_sq29.h"

namespace dino8::kernel::shadernodes_more {

using geonodes::Mat4;
using geonodes::V3;

struct LayerWeight {
  double fresnel = 0, facing = 0;
};
struct CameraView {
  V3 view_vector;
  double z_depth = 0, distance = 0;
};
struct TexCoords {
  V3 generated, object;
};
struct CurveXY {
  std::vector<double> x, y;  // control points, x strictly increasing, at least one
};

LayerWeight LayerWeightEval(double blend, V3 normal, V3 incoming);
double LightFalloff(double strength, double distance, int kind);
CameraView CameraData(const Mat4& camera_to_world, V3 world_point);
TexCoords TextureCoordinates(const Mat4& object_to_world, V3 bbox_min, V3 bbox_max, V3 world_point);
V3 VectorCurves(const CurveXY& cx, const CurveXY& cy, const CurveXY& cz, V3 value, double fac);

}  // namespace dino8::kernel::shadernodes_more
