// SQ15 mesh squad: Point Normals to Target (D8-BLENDER-MESH-0084, narrowed to the direction rule). Hand worked: the vertices (0,0,0), (3,0,0), (0,4,0) and the target
// (0,0,5): the directions to the target are (0,0,1), (-3,0,5)/sqrt 34 and (0,-4,5)/sqrt 41; away from it the negatives; aligned, the centre (1, 4/3, 0) gives
// (-1, -4/3, 5)/sqrt(1 + 16/9 + 25) = (-3, -4, 15)/sqrt 250 = (-0.18974, -0.25298, 0.94868).
#include <cmath>
#include <stdexcept>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_sq15b.h"
#include "sq10_mesh_support.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;
using namespace sq10;

bool Is(const Vector3d& v, double x, double y, double z, double tol = 1e-12) { return (v - Vector3d(x, y, z)).Length() < tol; }

template <typename F>
bool Throws(F&& f) {
  try {
    f();
  } catch (const std::invalid_argument&) {
    return true;
  }
  return false;
}

}  // namespace

// Clause list: (1) each listed vertex gets the unit direction to the target, in the order of the list (a subset and a reordering are honoured); (2) invert reverses every
// direction; (3) align gives all listed vertices the one direction from the mean of the listed vertices to the target (the mean of the listed vertices, not of the mesh), and
// invert reverses it; (4) a vertex at the target gets the zero vector, and with align a centre at the target gives all zero vectors; (5) an empty list gives an empty
// result; (6) a vertex index out of range and a non-finite target are refused.
D8_EXTRA_TEST(Sq15PointNormalsToTargetFollowsTheDirectionRule) {
  Mesh m;
  const double p[4][3] = {{0, 0, 0}, {3, 0, 0}, {0, 4, 0}, {10, 10, 10}};
  for (const auto& q : p) m.raw().m_V.Append(ON_3fPoint(float(q[0]), float(q[1]), float(q[2])));
  const Point3d target(0, 0, 5);
  const double s34 = std::sqrt(34.0), s41 = std::sqrt(41.0);
  {
    const auto n = PointNormalsToTarget(m, {0, 1, 2}, target);
    d8test::Check(n.size() == 3 && Is(n[0], 0, 0, 1) && Is(n[1], -3 / s34, 0, 5 / s34) && Is(n[2], 0, -4 / s41, 5 / s41), "directions to the target (0,0,5): (0,0,1), (-3,0,5)/sqrt 34, (0,-4,5)/sqrt 41");
    const auto r = PointNormalsToTarget(m, {2, 0}, target);
    d8test::Check(r.size() == 2 && Is(r[0], 0, -4 / s41, 5 / s41) && Is(r[1], 0, 0, 1), "a subset in another order: the normals come in the order of the list");
  }
  {
    const auto n = PointNormalsToTarget(m, {0, 1, 2}, target, true, false);
    d8test::Check(n.size() == 3 && Is(n[0], 0, 0, -1) && Is(n[1], 3 / s34, 0, -5 / s34) && Is(n[2], 0, 4 / s41, -5 / s41), "invert: the opposite directions, away from the target");
  }
  {
    const double s250 = std::sqrt(250.0);
    const auto n = PointNormalsToTarget(m, {0, 1, 2}, target, false, true);
    d8test::Check(n.size() == 3 && Is(n[0], -3 / s250, -4 / s250, 15 / s250) && Is(n[1], -3 / s250, -4 / s250, 15 / s250) && Is(n[2], -3 / s250, -4 / s250, 15 / s250), "align: all three get (-3, -4, 15)/sqrt 250 from the centre (1, 4/3, 0)");
    const auto only = PointNormalsToTarget(m, {0, 1}, target, false, true);
    // centre (1.5, 0, 0) -> (-1.5, 0, 5)/sqrt 27.25
    const double l = std::sqrt(1.5 * 1.5 + 25.0);
    d8test::Check(only.size() == 2 && Is(only[0], -1.5 / l, 0, 5 / l) && Is(only[1], -1.5 / l, 0, 5 / l), "align uses the mean of the listed vertices only: (1.5, 0, 0) gives (-1.5, 0, 5)/sqrt 27.25");
    const auto inv = PointNormalsToTarget(m, {0, 1, 2}, target, true, true);
    d8test::Check(Is(inv[0], 3 / s250, 4 / s250, -15 / s250), "align with invert reverses the common direction");
  }
  {
    const auto at = PointNormalsToTarget(m, {0}, Point3d(0, 0, 0));
    d8test::Check(at.size() == 1 && Is(at[0], 0, 0, 0), "a vertex at the target gets the zero vector");
    const auto cen = PointNormalsToTarget(m, {1}, Point3d(3, 0, 0), false, true);
    d8test::Check(cen.size() == 1 && Is(cen[0], 0, 0, 0), "with align, a centre at the target gives the zero vector");
    d8test::Check(PointNormalsToTarget(m, {}, target).empty(), "an empty list gives an empty result");
  }
  d8test::Check(Throws([&] { PointNormalsToTarget(m, {4}, target); }) && Throws([&] { PointNormalsToTarget(m, {-1}, target); }) && Throws([&] { PointNormalsToTarget(m, {0}, Point3d(std::nan(""), 0, 0)); }) &&
                    Throws([&] { PointNormalsToTarget(m, {0}, Point3d(0, INFINITY, 0)); }),
                "a vertex index out of range and a non-finite target are refused");
}
