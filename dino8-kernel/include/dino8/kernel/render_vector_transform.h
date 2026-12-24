#pragma once

// Vector Transform node maths: a point, a direction or a normal expressed in one of the three spaces (world, object,
// camera) is re-expressed in another. Header-only and free of the document model, like render_math.h.
//
// A 4 x 4 matrix is row-major and acts on a column vector, so the object matrix maps object space to world space
// (p_world = M_obj p_obj) and the camera matrix maps camera space to world space. A point uses the whole matrix (the
// translation included), a direction only its 3 x 3 part, and a normal the inverse transpose of that 3 x 3 part followed
// by renormalising (so a normal stays perpendicular to a surface that is scaled non-uniformly).

#include <cmath>

#include "dino8/kernel/render_math.h"

namespace dino8::kernel::rendermath {

struct Mat4 {
  double m[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}};
};

enum class TransformType { Point, Vector, Normal };
enum class TransformSpace { World, Object, Camera };

// Inverse of the 3 x 3 block (adjugate over determinant); false when the block is singular (|det| < 1e-300).
inline bool InvertBlock3(const Mat4& a, double out[3][3]) {
  const double(*m)[4] = a.m;
  const double c00 = m[1][1] * m[2][2] - m[1][2] * m[2][1];
  const double c01 = m[1][2] * m[2][0] - m[1][0] * m[2][2];
  const double c02 = m[1][0] * m[2][1] - m[1][1] * m[2][0];
  const double det = m[0][0] * c00 + m[0][1] * c01 + m[0][2] * c02;
  if (!(std::fabs(det) >= 1e-300)) return false;
  const double inv = 1.0 / det;
  out[0][0] = c00 * inv;
  out[1][0] = c01 * inv;
  out[2][0] = c02 * inv;
  out[0][1] = (m[0][2] * m[2][1] - m[0][1] * m[2][2]) * inv;
  out[1][1] = (m[0][0] * m[2][2] - m[0][2] * m[2][0]) * inv;
  out[2][1] = (m[0][1] * m[2][0] - m[0][0] * m[2][1]) * inv;
  out[0][2] = (m[0][1] * m[1][2] - m[0][2] * m[1][1]) * inv;
  out[1][2] = (m[0][2] * m[1][0] - m[0][0] * m[1][2]) * inv;
  out[2][2] = (m[0][0] * m[1][1] - m[0][1] * m[1][0]) * inv;
  return true;
}

// Re-expresses `v` given in space `from` in space `to`. The matrices are the object-to-world and camera-to-world
// transforms. The same space returns the vector as it is (a normal is still normalised). A singular matrix gives the zero
// vector.
inline Vec3 VectorTransform(TransformType type, TransformSpace from, TransformSpace to, const Vec3& v,
                            const Mat4& objectToWorld, const Mat4& cameraToWorld) {
  auto toWorld = [&](TransformSpace s) -> const Mat4& { return s == TransformSpace::Object ? objectToWorld : cameraToWorld; };
  Vec3 p = v;
  auto applyForward = [&](const Mat4& a, Vec3 x) -> Vec3 {
    Vec3 r{a.m[0][0] * x.x + a.m[0][1] * x.y + a.m[0][2] * x.z, a.m[1][0] * x.x + a.m[1][1] * x.y + a.m[1][2] * x.z,
           a.m[2][0] * x.x + a.m[2][1] * x.y + a.m[2][2] * x.z};
    if (type == TransformType::Point) r = r + Vec3{a.m[0][3], a.m[1][3], a.m[2][3]};
    return r;
  };
  // inverse transpose of the 3 x 3 block applied to a normal going FORWARD through `a` is (a^-1)^T n
  auto applyNormalForward = [&](const Mat4& a, Vec3 n, bool* ok) -> Vec3 {
    double inv[3][3];
    if (!InvertBlock3(a, inv)) {
      *ok = false;
      return {};
    }
    return {inv[0][0] * n.x + inv[1][0] * n.y + inv[2][0] * n.z, inv[0][1] * n.x + inv[1][1] * n.y + inv[2][1] * n.z,
            inv[0][2] * n.x + inv[1][2] * n.y + inv[2][2] * n.z};
  };
  // the inverse transform of a point / vector: invert the whole affine matrix (block inverse, translation -B^-1 t)
  auto applyInverse = [&](const Mat4& a, Vec3 x, bool* ok) -> Vec3 {
    double inv[3][3];
    if (!InvertBlock3(a, inv)) {
      *ok = false;
      return {};
    }
    if (type == TransformType::Point) x = x - Vec3{a.m[0][3], a.m[1][3], a.m[2][3]};
    return {inv[0][0] * x.x + inv[0][1] * x.y + inv[0][2] * x.z, inv[1][0] * x.x + inv[1][1] * x.y + inv[1][2] * x.z,
            inv[2][0] * x.x + inv[2][1] * x.y + inv[2][2] * x.z};
  };
  if (from == to) return type == TransformType::Normal ? Normalize(v) : v;
  bool ok = true;
  if (type == TransformType::Normal) {
    if (from != TransformSpace::World) p = applyNormalForward(toWorld(from), p, &ok);
    if (to != TransformSpace::World) {
      // going back: the normal transforms by the transpose of the 3 x 3 block (inverse of the inverse transpose)
      const Mat4& a = toWorld(to);
      double chk[3][3];
      if (!InvertBlock3(a, chk)) ok = false;
      p = {a.m[0][0] * p.x + a.m[1][0] * p.y + a.m[2][0] * p.z, a.m[0][1] * p.x + a.m[1][1] * p.y + a.m[2][1] * p.z,
           a.m[0][2] * p.x + a.m[1][2] * p.y + a.m[2][2] * p.z};
    }
    return ok ? Normalize(p) : Vec3{};
  }
  if (from != TransformSpace::World) p = applyForward(toWorld(from), p);
  if (to != TransformSpace::World) p = applyInverse(toWorld(to), p, &ok);
  return ok ? p : Vec3{};
}

}  // namespace dino8::kernel::rendermath
