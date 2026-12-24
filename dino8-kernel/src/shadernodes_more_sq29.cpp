#include "dino8/kernel/shadernodes_more_sq29.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace dino8::kernel::shadernodes_more {
namespace {

constexpr double kMaxBlend = 0.99999;

double Dot3(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
double Len3(V3 a) { return std::sqrt(Dot3(a, a)); }

bool Finite3(V3 a) { return std::isfinite(a.x) && std::isfinite(a.y) && std::isfinite(a.z); }

// p expressed in the frame of the affine matrix m (row-major, last row 0 0 0 1): the inverse of m applied to p. A matrix that is not affine
// or has a zero determinant is refused.
V3 ToLocal(const Mat4& m, V3 p) {
  if (m[12] != 0.0 || m[13] != 0.0 || m[14] != 0.0 || m[15] != 1.0) throw std::invalid_argument("the matrix must be affine");
  const double a = m[0], b = m[1], c = m[2], d = m[4], e = m[5], f = m[6], g = m[8], h = m[9], i = m[10];
  const double co0 = e * i - f * h, co1 = f * g - d * i, co2 = d * h - e * g;
  const double det = a * co0 + b * co1 + c * co2;
  if (det == 0.0) throw std::invalid_argument("the matrix is singular");
  const V3 q = {p.x - m[3], p.y - m[7], p.z - m[11]};
  // the adjugate (cofactor transpose) of the 3x3 part, row by row, divided by the determinant
  const double i01 = c * h - b * i, i02 = b * f - c * e, i11 = a * i - c * g, i12 = c * d - a * f, i21 = b * g - a * h, i22 = a * e - b * d;
  return {(co0 * q.x + i01 * q.y + i02 * q.z) / det, (co1 * q.x + i11 * q.y + i12 * q.z) / det, (co2 * q.x + i21 * q.y + i22 * q.z) / det};
}

void CheckCurve(const CurveXY& c) {
  if (c.x.empty() || c.x.size() != c.y.size()) throw std::invalid_argument("a curve needs matching, non-empty x and y lists");
  for (std::size_t i = 1; i < c.x.size(); ++i)
    if (!(c.x[i] > c.x[i - 1])) throw std::invalid_argument("curve x values must strictly increase");
}

// v mapped so that lo becomes 0 and hi becomes 1; 0 when the range has no size.
double UnitCoordinate(double v, double lo, double hi) { return hi > lo ? (v - lo) / (hi - lo) : 0.0; }

double Mix(double from, double to, double t) { return from + t * (to - from); }

double EvalCurve(const CurveXY& c, double v) {
  if (v <= c.x.front()) return c.y.front();
  if (v >= c.x.back()) return c.y.back();
  const std::size_t k = static_cast<std::size_t>(std::lower_bound(c.x.begin(), c.x.end(), v) - c.x.begin());
  const double t = (v - c.x.at(k - 1)) / (c.x.at(k) - c.x.at(k - 1));
  return Mix(c.y.at(k - 1), c.y.at(k), t);
}

}  // namespace

// facing = (1 - c)^e and fresnel = the unpolarised Fresnel reflectance of a dielectric interface of relative index eta, both at the cosine
// c = |n . i| of the unit normal and unit incoming direction. blend is limited to [0, 0.99999]; e = 2 blend below 0.5 and 0.5 / (1 - blend)
// from 0.5 on; eta = 1 / (1 - blend); reflectance = 1/2 A^2 (1 + B^2) with g = sqrt(eta^2 - 1 + c^2), A = (g - c) / (g + c) and
// B = (c (g + c) - 1) / (c (g - c) + 1); a ray at grazing incidence (c = 0) is fully reflected. A zero-length or not-finite vector and a
// not-finite blend are refused.
LayerWeight LayerWeightEval(double blend, V3 normal, V3 incoming) {
  if (!std::isfinite(blend) || !Finite3(normal) || !Finite3(incoming)) throw std::invalid_argument("inputs must be finite");
  const double ln = Len3(normal), li = Len3(incoming);
  if (ln == 0.0 || li == 0.0) throw std::invalid_argument("a direction must have a length");
  const double c = std::min(std::fabs(Dot3(normal, incoming)) / (ln * li), 1.0);
  const double b = std::min(std::max(blend, 0.0), kMaxBlend);
  const double e = b < 0.5 ? 2.0 * b : 0.5 / (1.0 - b);
  LayerWeight out;
  out.facing = std::pow(1.0 - c, e);
  if (c == 0.0) {
    out.fresnel = 1.0;
  } else {
    const double eta_squared = 1.0 / ((1.0 - b) * (1.0 - b));
    const double g = std::sqrt(eta_squared - 1.0 + c * c);
    const double A = (g - c) / (g + c);
    const double B = (c * (g + c) - 1.0) / (c * (g - c) + 1.0);
    out.fresnel = 0.5 * A * A * (1.0 + B * B);
  }
  return out;
}

// What the node hands to the light's own inverse-square law: kind 0 (quadratic) strength, kind 1 (linear) strength * distance, kind 2 (constant)
// strength * distance^2, so that after the 1 / distance^2 of the light the intensity is strength / d^2, strength / d and strength. A negative or
// not-a-number distance, a not-a-number strength and another kind are refused.
double LightFalloff(double strength, double distance, int kind) {
  if (!(distance >= 0.0) || std::isnan(strength)) throw std::invalid_argument("distance must be a non-negative number and strength a number");
  if (kind == 0) return strength;
  if (kind == 1) return strength * distance;
  if (kind == 2) return strength * distance * distance;
  throw std::invalid_argument("kind must be 0, 1 or 2");
}

// The world point in the camera's frame (camera_to_world is an affine matrix; the camera looks down its -z axis): the unit vector to the point
// (zero for a point at the camera), the depth along the viewing axis (-z) and the straight distance. A non-affine or singular matrix is refused.
CameraView CameraData(const Mat4& camera_to_world, V3 world_point) {
  const V3 p = ToLocal(camera_to_world, world_point);
  CameraView out;
  out.distance = Len3(p);
  out.z_depth = -p.z;
  if (out.distance > 0.0) out.view_vector = {p.x / out.distance, p.y / out.distance, p.z / out.distance};
  return out;
}

// object = the world point in the frame of the affine object_to_world matrix; generated = object mapped so the box bbox_min .. bbox_max becomes
// 0 .. 1 on each axis (an axis of zero size gives 0). A non-affine or singular matrix and a box with max below min on an axis are refused.
TexCoords TextureCoordinates(const Mat4& object_to_world, V3 bbox_min, V3 bbox_max, V3 world_point) {
  if (bbox_max.x < bbox_min.x || bbox_max.y < bbox_min.y || bbox_max.z < bbox_min.z) throw std::invalid_argument("box max below min");
  TexCoords out;
  out.object = ToLocal(object_to_world, world_point);
  out.generated = {UnitCoordinate(out.object.x, bbox_min.x, bbox_max.x), UnitCoordinate(out.object.y, bbox_min.y, bbox_max.y), UnitCoordinate(out.object.z, bbox_min.z, bbox_max.z)};
  return out;
}

// Each channel goes through its own piecewise-linear curve (constant outside the control points); the result is the input moved towards it by
// fac, which is limited to [0, 1]. A curve with no point, lists of different lengths or x values that do not strictly increase are refused.
V3 VectorCurves(const CurveXY& cx, const CurveXY& cy, const CurveXY& cz, V3 value, double fac) {
  CheckCurve(cx);
  CheckCurve(cy);
  CheckCurve(cz);
  if (std::isnan(fac)) throw std::invalid_argument("fac must be a number");
  const double f = std::min(std::max(fac, 0.0), 1.0);
  return {Mix(value.x, EvalCurve(cx, value.x), f), Mix(value.y, EvalCurve(cy, value.y), f), Mix(value.z, EvalCurve(cz, value.z), f)};
}

}  // namespace dino8::kernel::shadernodes_more
