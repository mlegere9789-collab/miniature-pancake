// SQ15 mesh squad: four snapping and cursor operations against closed forms. Snap to the nearest face point (D8-BLENDER-CENSUS-1790), snap to the world grid
// (D8-BLENDER-CENSUS-1801), 3D cursor to the selection (D8-BLENDER-CENSUS-1856) and the Normal transform orientation (D8-BLENDER-CENSUS-1817).
// Oracles are worked by hand in the comments of each test.
#include <algorithm>
#include <cmath>
#include <optional>
#include <stdexcept>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_sq15.h"
#include "sq10_mesh_support.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;
using namespace sq10;

template <typename F>
bool Throws(F&& f) {
  try {
    f();
  } catch (const std::invalid_argument&) {
    return true;
  }
  return false;
}

bool Hit(const std::optional<MeshFaceSnap>& h, double x, double y, double z, double d, int face, double tol = 1e-6) {
  return h && h->point.DistanceTo(Point3d(x, y, z)) < tol && std::abs(h->distance - d) < tol && h->face == face;
}

bool P(const Point3d& p, double x, double y, double z, double tol = 1e-12) { return p.DistanceTo(Point3d(x, y, z)) < tol; }

// A separate way to the closest point of the triangle abc to p: the best of the three vertices, the three edge projections clamped to the edge, and, when the foot of the perpendicular on
// the plane lies inside the triangle (barycentric coordinates all >= 0), that foot. (The code under test classifies the Voronoi regions instead.)
Point3d ReferenceClosest(const Point3d& p, const Point3d& a, const Point3d& b, const Point3d& c) {
  const Point3d v[3] = {a, b, c};
  Point3d best = a;
  double bd = p.DistanceTo(a);
  for (int i = 0; i < 3; ++i) {
    const Point3d s = v[i], e = v[(i + 1) % 3];
    const Vector3d d = e - s;
    double t = ((p - s) * d) / (d * d);
    t = std::min(std::max(t, 0.0), 1.0);
    const Point3d q = s + d * t;
    if (p.DistanceTo(q) < bd) {
      bd = p.DistanceTo(q);
      best = q;
    }
  }
  const Vector3d n = ON_CrossProduct(b - a, c - a);
  const double nn = n * n;
  const Point3d foot = p - n * (((p - a) * n) / nn);
  const double wa = (ON_CrossProduct(b - foot, c - foot) * n) / nn, wb = (ON_CrossProduct(c - foot, a - foot) * n) / nn, wc = (ON_CrossProduct(a - foot, b - foot) * n) / nn;
  if (wa >= 0 && wb >= 0 && wc >= 0 && p.DistanceTo(foot) < bd) best = foot;
  return best;
}

}  // namespace

// Snap to the nearest point of the faces. Fixture: triangle T0 (0,0,0) (2,0,0) (0,2,0) as face 0 and T1 (10,0,0) (12,0,0) (10,2,0) as face 1. Hand derivation:
// (0.5, 0.5, 3) is above the interior: foot (0.5, 0.5, 0), distance 3; (3, -1, 0) is nearest to the vertex (2, 0, 0), distance sqrt 2; (1.5, 1.5, 0.5) is beyond the
// hypotenuse x + y = 2: foot (1, 1, 0), distance sqrt(0.5^2 + 0.5^2 + 0.5^2); (-1, 1, 0) is beyond the edge x = 0: foot (0, 1, 0), distance 1; (9, 0.5, 1) is nearest to
// T1's edge x = 10 at (10, 0.5, 0), distance sqrt 2 (face 1). The non-planar quad (0,0,0) (2,0,0) (2,2,1) (0,2,0) is the triangles (0,1,2) and (0,2,3); the centroid
// (2/3, 4/3, 1/3) of the second has the unit normal (-2, 0, 4) / sqrt 20, and the cursor centroid + 2 n is at distance 2 from it.
D8_EXTRA_TEST(Sq15SnapToNearestFacePointIsTheClosestPointOfTheFaces) {
  Mesh m;
  const double pts[6][3] = {{0, 0, 0}, {2, 0, 0}, {0, 2, 0}, {10, 0, 0}, {12, 0, 0}, {10, 2, 0}};
  for (const auto& p : pts) m.raw().m_V.Append(ON_3fPoint(float(p[0]), float(p[1]), float(p[2])));
  AddTri(m, 0, 1, 2);
  AddTri(m, 3, 4, 5);
  d8test::Check(Hit(SnapToNearestOnMeshFaces(m, Point3d(0.5, 0.5, 3), 5.0), 0.5, 0.5, 0, 3.0, 0), "cursor above the interior: foot (0.5, 0.5, 0), distance 3, face 0");
  d8test::Check(Hit(SnapToNearestOnMeshFaces(m, Point3d(3, -1, 0), 2.0), 2, 0, 0, std::sqrt(2.0), 0), "cursor beside a corner: the vertex (2, 0, 0), distance sqrt 2");
  d8test::Check(Hit(SnapToNearestOnMeshFaces(m, Point3d(1.5, 1.5, 0.5), 2.0), 1, 1, 0, std::sqrt(0.75), 0), "cursor beyond the hypotenuse: foot (1, 1, 0), distance sqrt 0.75");
  d8test::Check(Hit(SnapToNearestOnMeshFaces(m, Point3d(-1, 1, 0), 2.0), 0, 1, 0, 1.0, 0), "cursor beyond the edge x = 0: foot (0, 1, 0), distance 1");
  d8test::Check(Hit(SnapToNearestOnMeshFaces(m, Point3d(0.5, 0.5, 0), 0.0), 0.5, 0.5, 0, 0.0, 0), "cursor on the face with radius 0: hit at distance 0");
  // the remaining regions of the triangle (0,0,0) (2,0,0) (0,2,0): the edge y = 0, the corners (0,0,0) and (0,2,0), and an edge foot lifted off the plane.
  d8test::Check(Hit(SnapToNearestOnMeshFaces(m, Point3d(1, -1, 0), 2.0), 1, 0, 0, 1.0, 0), "cursor below the edge y = 0: foot (1, 0, 0), distance 1");
  d8test::Check(Hit(SnapToNearestOnMeshFaces(m, Point3d(-1, -1, 0), 2.0), 0, 0, 0, std::sqrt(2.0), 0), "cursor beyond the corner (0,0,0): that vertex, distance sqrt 2");
  d8test::Check(Hit(SnapToNearestOnMeshFaces(m, Point3d(-1, 3, 0), 2.0), 0, 2, 0, std::sqrt(2.0), 0), "cursor beyond the corner (0,2,0): that vertex, distance sqrt 2");
  d8test::Check(Hit(SnapToNearestOnMeshFaces(m, Point3d(0.5, -1, 2), 3.0), 0.5, 0, 0, std::sqrt(5.0), 0), "cursor above and below the edge y = 0: foot (0.5, 0, 0), distance sqrt 5");
  d8test::Check(Hit(SnapToNearestOnMeshFaces(m, Point3d(0, 3.5, 0), 2.0), 0, 2, 0, 1.5, 0) && Hit(SnapToNearestOnMeshFaces(m, Point3d(-0.5, 2.5, 1), 2.0), 0, 2, 0, std::sqrt(1.5), 0), "beyond the corner (0,2,0) along the edge x = 0: the corner at 1.5; off to the side and up: sqrt 1.5");
  {
    // two skewed triangles in space against the reference closest point over a lattice of 6 x 6 x 3 cursors each.
    const Point3d tri[2][3] = {{Point3d(0, 0, 0), Point3d(4, 0, 0), Point3d(1, 3, 0)}, {Point3d(1, 0, 0), Point3d(0, 2, 1), Point3d(-1, -1, 2)}};
    int checked = 0, wrong = 0;
    for (const auto& t : tri) {
      Mesh one;
      for (const Point3d& q : t) one.raw().m_V.Append(ON_3fPoint(float(q.x), float(q.y), float(q.z)));
      AddTri(one, 0, 1, 2);
      for (int i = 0; i < 6; ++i)
        for (int j = 0; j < 6; ++j)
          for (int k = 0; k < 3; ++k) {
            const Point3d cur(-2.0 + 1.1 * i, -2.0 + 1.0 * j, -1.0 + 1.3 * k);
            const Point3d ref = ReferenceClosest(cur, t[0], t[1], t[2]);
            const auto hit = SnapToNearestOnMeshFaces(one, cur, 1e9);
            ++checked;
            if (!hit || hit->point.DistanceTo(ref) > 1e-5 || std::abs(hit->distance - cur.DistanceTo(ref)) > 1e-5) ++wrong;
          }
    }
    // a triangle with a very acute corner at A (ab . ac = 10 > |ac|^2 = 2) and cursors just beyond C where the nearest point is on C's other edge: the regions are not the naive ones there.
    {
      const Point3d a(0, 0, 0), b(10, 0, 0), c(1, 1, 0);
      Mesh acute;
      for (const Point3d& q : {a, b, c}) acute.raw().m_V.Append(ON_3fPoint(float(q.x), float(q.y), float(q.z)));
      AddTri(acute, 0, 1, 2);
      const Point3d cursors[] = {Point3d(1.05, 1.2, 0), Point3d(1.1, 1.3, 0.4), Point3d(0.95, 1.2, 0), Point3d(1.2, 1.05, 0), Point3d(5, 3, 1), Point3d(-1, 0.5, 0), Point3d(11, -1, 0), Point3d(2, 0.2, -1)};
      for (const Point3d& cur : cursors) {
        const Point3d ref = ReferenceClosest(cur, a, b, c);
        const auto hit = SnapToNearestOnMeshFaces(acute, cur, 1e9);
        ++checked;
        if (!hit || hit->point.DistanceTo(ref) > 1e-5 || std::abs(hit->distance - cur.DistanceTo(ref)) > 1e-5) ++wrong;
      }
    }
    d8test::Check(checked == 224 && wrong == 0, W("224 cursors around three skewed triangles agree with the reference closest point (vertex, edge, interior regions): %.0f wrong", wrong));
  }
  d8test::Check(Hit(SnapToNearestOnMeshFaces(m, Point3d(9, 0.5, 1), 2.0), 10, 0.5, 0, std::sqrt(2.0), 1), "the nearer of two faces wins: face 1 at (10, 0.5, 0)");
  d8test::Check(Hit(SnapToNearestOnMeshFaces(m, Point3d(0.5, 0.5, 3), 3.0), 0.5, 0.5, 0, 3.0, 0) && !SnapToNearestOnMeshFaces(m, Point3d(0.5, 0.5, 3), 2.999), "the radius is inclusive: 3.0 hits at distance 3, 2.999 does not");
  d8test::Check(!SnapToNearestOnMeshFaces(m, Point3d(0.5, 0.5, 3), -1.0) && !SnapToNearestOnMeshFaces(m, Point3d(0.5, 0.5, 3), std::nan("")) && !SnapToNearestOnMeshFaces(Mesh(), Point3d(0, 0, 0), 5.0),
                "a negative or NaN radius and an empty mesh hit nothing");
  {
    Mesh dup;
    for (int i = 0; i < 2; ++i) {
      dup.raw().m_V.Append(ON_3fPoint(0, 0, 0));
      dup.raw().m_V.Append(ON_3fPoint(1, 0, 0));
      dup.raw().m_V.Append(ON_3fPoint(0, 1, 0));
    }
    AddTri(dup, 3, 4, 5);
    AddTri(dup, 0, 1, 2);
    d8test::Check(Hit(SnapToNearestOnMeshFaces(dup, Point3d(0.2, 0.2, 1), 2.0), 0.2, 0.2, 0, 1.0, 0), "two equally near faces: the lower face index wins");
  }
  {
    Mesh q;
    const double qp[4][3] = {{0, 0, 0}, {2, 0, 0}, {2, 2, 1}, {0, 2, 0}};
    for (const auto& p : qp) q.raw().m_V.Append(ON_3fPoint(float(p[0]), float(p[1]), float(p[2])));
    AddQuad(q, 0, 1, 2, 3);
    const double n[3] = {-2.0 / std::sqrt(20.0), 0.0, 4.0 / std::sqrt(20.0)};
    const Point3d cur(2.0 / 3.0 + 2 * n[0], 4.0 / 3.0 + 2 * n[1], 1.0 / 3.0 + 2 * n[2]);
    const auto h = SnapToNearestOnMeshFaces(q, cur, 2.05);
    d8test::Check(h && h->face == 0 && h->point.DistanceTo(Point3d(2.0 / 3.0, 4.0 / 3.0, 1.0 / 3.0)) < 1e-5 && std::abs(h->distance - 2.0) < 1e-5, "a quad is two triangles: the centroid of the second one is found at distance 2");
  }
}

// Snap to the world grid. Hand worked: spacing 0.5 sends (0.2, 0.3, -0.26) to (0, 0.5, -0.5) (0.4 -> 0, 0.6 -> 1, -0.52 -> -1 in units of the spacing); exactly half way goes to
// the larger multiple (0.25 -> 0.5 and -0.25 -> 0); spacing 10 sends (14, 16, -4.9) to (10, 20, 0) and (-5, 5, 15) to (0, 10, 20); a point on the grid stays.
D8_EXTRA_TEST(Sq15SnapToWorldGridRoundsEveryCoordinateToTheNearestMultiple) {
  d8test::Check(P(SnapToWorldGrid(Point3d(0.2, 0.3, -0.26), 0.5), 0, 0.5, -0.5), "spacing 0.5: (0.2, 0.3, -0.26) -> (0, 0.5, -0.5)");
  d8test::Check(P(SnapToWorldGrid(Point3d(0.25, -0.25, 0.75), 0.5), 0.5, 0.0, 1.0), "half way goes to the larger multiple: 0.25 -> 0.5, -0.25 -> 0, 0.75 -> 1");
  d8test::Check(P(SnapToWorldGrid(Point3d(14, 16, -4.9), 10.0), 10, 20, 0) && P(SnapToWorldGrid(Point3d(-5, 5, 15), 10.0), 0, 10, 20), "spacing 10: (14, 16, -4.9) -> (10, 20, 0) and (-5, 5, 15) -> (0, 10, 20)");
  d8test::Check(P(SnapToWorldGrid(Point3d(3, -7, 0), 1.0), 3, -7, 0) && P(SnapToWorldGrid(Point3d(1.5, 2.5, -1.5), 1.0), 2, 3, -1), "spacing 1: a grid point stays; 1.5, 2.5, -1.5 go up to 2, 3, -1");
  d8test::Check(P(SnapToWorldGrid(Point3d(-2.4, -2.6, 2.4), 5.0), 0, -5, 0), "spacing 5: -2.4 -> 0, -2.6 -> -5, 2.4 -> 0");
  d8test::Check(Throws([] { SnapToWorldGrid(Point3d(1, 1, 1), 0.0); }) && Throws([] { SnapToWorldGrid(Point3d(1, 1, 1), -1.0); }) && Throws([] { SnapToWorldGrid(Point3d(1, 1, 1), std::nan("")); }) &&
                    Throws([] { SnapToWorldGrid(Point3d(1, 1, 1), INFINITY); }) && Throws([] { SnapToWorldGrid(Point3d(std::nan(""), 1, 1), 1.0); }) && Throws([] { SnapToWorldGrid(Point3d(1, std::nan(""), 1), 1.0); }) && Throws([] { SnapToWorldGrid(Point3d(1, 1, std::nan("")), 1.0); }) &&
                    Throws([] { SnapToWorldGrid(Point3d(1, INFINITY, 1), 1.0); }) && Throws([] { SnapToWorldGrid(Point3d(1, 1, -INFINITY), 1.0); }),
                "a spacing of 0, negative, NaN or infinite and a NaN coordinate are refused");
}

// Cursor to the selection. Points (0,0,0), (4,0,0), (1,3,0): the median point (mean) is (5/3, 1, 0), the bounding box centre is (2, 1.5, 0); one point is itself; three
// points on a line x = t, y = 2 t give the mean t = 1 for t in {0, 1, 2} and 1 for the bounding box.
D8_EXTRA_TEST(Sq15CursorToSelectionIsTheMedianOrTheBoundsCentre) {
  const std::vector<Point3d> tri = {Point3d(0, 0, 0), Point3d(4, 0, 0), Point3d(1, 3, 0)};
  d8test::Check(P(CursorPositionForSelection(tri, false), 5.0 / 3.0, 1.0, 0.0), "median point of (0,0,0), (4,0,0), (1,3,0) is (5/3, 1, 0)");
  d8test::Check(P(CursorPositionForSelection(tri, true), 2.0, 1.5, 0.0), "bounding box centre of the same points is (2, 1.5, 0)");
  d8test::Check(P(CursorPositionForSelection({Point3d(7, -2, 3)}, false), 7, -2, 3) && P(CursorPositionForSelection({Point3d(7, -2, 3)}, true), 7, -2, 3), "one point is its own median and bounds centre");
  const std::vector<Point3d> skew = {Point3d(0, 0, -1), Point3d(0, 0, 0), Point3d(0, 0, 5)};
  d8test::Check(P(CursorPositionForSelection(skew, false), 0, 0, 4.0 / 3.0) && P(CursorPositionForSelection(skew, true), 0, 0, 2.0), "an uneven column: mean z 4/3, bounds centre z 2 (the two differ)");
  d8test::Check(P(CursorPositionForSelection({Point3d(-3, 8, 1), Point3d(5, -4, 2)}, true), 1, 2, 1.5) && P(CursorPositionForSelection({Point3d(-3, 8, 1), Point3d(5, -4, 2)}, false), 1, 2, 1.5), "two points: both rules give the midpoint (1, 2, 1.5)");
  {
    // no coordinate has its extreme at the first point: x in [-1, 5], y in [-4, 5], z in [-2, 8]; the mean is (7/3, 1, 11/3).
    const std::vector<Point3d> spread = {Point3d(5, 5, 5), Point3d(-1, 2, 8), Point3d(3, -4, -2)};
    d8test::Check(P(CursorPositionForSelection(spread, true), 2.0, 0.5, 3.0) && P(CursorPositionForSelection(spread, false), 7.0 / 3.0, 1.0, 11.0 / 3.0), "(5,5,5), (-1,2,8), (3,-4,-2): bounds centre (2, 0.5, 3), median point (7/3, 1, 11/3)");
  }
  d8test::Check(Throws([] { CursorPositionForSelection({}, false); }) && Throws([] { CursorPositionForSelection({}, true); }), "an empty selection is refused");
}

// The Normal orientation. Hand worked: normal (0,0,1): X (1,0,0), Y (0,1,0); (0,0,-1): X (1,0,0), Y (0,-1,0); (1,0,0): X (0,1,0), Y (0,0,1); (0,1,0): X (-1,0,0), Y (0,0,1); (1,1,1):
// X (-1,1,0)/sqrt 2, Y (-1,-1,2)/sqrt 6; a normal of any length gives the same axes; the origin is kept.
D8_EXTRA_TEST(Sq15NormalOrientationHasZAlongTheNormalAndAHorizontalX) {
  const auto axes = [](Vector3d n, double zx, double zy, double zz, double xx, double xy, double xz, double yx, double yy, double yz, const char* what) {
    const ON_Plane p = NormalOrientation(n, Point3d(1, 2, 3));
    const double s = 1e-12;
    d8test::Check(p.origin.DistanceTo(Point3d(1, 2, 3)) < s && (p.zaxis - Vector3d(zx, zy, zz)).Length() < s && (p.xaxis - Vector3d(xx, xy, xz)).Length() < s && (p.yaxis - Vector3d(yx, yy, yz)).Length() < s, what);
  };
  axes(Vector3d(0, 0, 1), 0, 0, 1, 1, 0, 0, 0, 1, 0, "normal +z: X (1,0,0), Y (0,1,0)");
  axes(Vector3d(0, 0, -1), 0, 0, -1, 1, 0, 0, 0, -1, 0, "normal -z: X (1,0,0), Y (0,-1,0)");
  axes(Vector3d(1, 0, 0), 1, 0, 0, 0, 1, 0, 0, 0, 1, "normal +x: X (0,1,0), Y (0,0,1)");
  axes(Vector3d(0, 1, 0), 0, 1, 0, -1, 0, 0, 0, 0, 1, "normal +y: X (-1,0,0), Y (0,0,1)");
  const double s2 = 1.0 / std::sqrt(2.0), s3 = 1.0 / std::sqrt(3.0), s6 = 1.0 / std::sqrt(6.0);
  axes(Vector3d(1, 1, 1), s3, s3, s3, -s2, s2, 0, -s6, -s6, 2 * s6, "normal (1,1,1): X (-1,1,0)/sqrt 2, Y (-1,-1,2)/sqrt 6");
  axes(Vector3d(0, 0, 5), 0, 0, 1, 1, 0, 0, 0, 1, 0, "a normal of length 5 gives the same axes as the unit normal");
  axes(Vector3d(0, 3, 0), 0, 1, 0, -1, 0, 0, 0, 0, 1, "a normal (0,3,0) gives the axes of (0,1,0)");
  // general properties for other normals.
  bool ok = true;
  for (const double a : {0.3, 1.1, 2.0, 2.9, 4.0, 5.5})
    for (const double b : {-1.2, -0.4, 0.2, 0.9, 1.4}) {
      const Vector3d n(std::cos(a) * std::cos(b), std::sin(a) * std::cos(b), std::sin(b));
      const ON_Plane p = NormalOrientation(n * 3.7);
      ok = ok && (p.zaxis - n).Length() < 1e-9 && std::abs(p.xaxis.z) < 1e-12 && std::abs(p.xaxis * p.yaxis) < 1e-9 && std::abs(p.xaxis * p.zaxis) < 1e-9 && std::abs(p.yaxis * p.zaxis) < 1e-9 &&
           std::abs(p.xaxis.Length() - 1.0) < 1e-9 && std::abs(p.yaxis.Length() - 1.0) < 1e-9 && (ON_CrossProduct(p.xaxis, p.yaxis) - p.zaxis).Length() < 1e-9 && p.yaxis.z >= -1e-12;
    }
  d8test::Check(ok, "30 other normals: orthonormal right-handed axes, Z the unit normal, X horizontal, Y never pointing down");
  {
    // a normal that leans 2e-7 off the vertical still gets the rule: X = (0, 1, 0) (along (0,0,1) x normal), Y = Z x X; one that leans 1e-12 is vertical for the purpose: X = world X.
    const ON_Plane lean = NormalOrientation(Vector3d(2e-7, 0, 1));
    d8test::Check((lean.xaxis - Vector3d(0, 1, 0)).Length() < 1e-9 && std::abs(lean.xaxis * lean.zaxis) < 1e-12 && std::abs(lean.yaxis.Length() - 1.0) < 1e-12, "a normal 2e-7 off vertical: X = (0, 1, 0), orthogonal to Z and Y of unit length");
    const ON_Plane vert = NormalOrientation(Vector3d(1e-12, 0, 1));
    d8test::Check((vert.xaxis - Vector3d(1, 0, 0)).Length() < 1e-12, "a normal 1e-12 off vertical counts as vertical: X is the world X axis");
    // the plane is a valid plane whose equation matches its origin and Z axis: the signed distance of origin + 2 z is 2.
    const ON_Plane pl = NormalOrientation(Vector3d(1, 2, 2), Point3d(1, 2, 3));
    d8test::Check(pl.IsValid() && std::abs(pl.DistanceTo(Point3d(1, 2, 3) + pl.zaxis * 2.0) - 2.0) < 1e-12 && std::abs(pl.DistanceTo(Point3d(1, 2, 3))) < 1e-12 && std::abs(pl.yaxis.Length() - 1.0) < 1e-12, "the plane is valid and its equation matches: the signed distance of origin + 2 Z is 2");
  }
  d8test::Check(Throws([] { NormalOrientation(Vector3d(0, 0, 0)); }) && Throws([] { NormalOrientation(Vector3d(std::nan(""), 0, 1)); }), "a zero or NaN normal is refused");
}
