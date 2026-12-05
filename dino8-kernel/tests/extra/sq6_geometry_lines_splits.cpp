// Register rows of the kernel-geometry and mesh-subd-sculpt factories (lines, UV mesh, mesh splitting, SubD cone, loft solid), squad 6 geometry.
// Every oracle is written in the comment above its test before the code under test is looked at: box volumes by inclusion-exclusion, the
// published Catmull-Clark limit-point formula (Halstead, Kass, DeRose), tangent lengths of a circle by Pythagoras, frustum volumes and
// closed-form line directions.
#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/boolean.h"
#include "dino8/kernel/brep.h"
#include "dino8/kernel/curve.h"
#include "dino8/kernel/geom_ops.h"
#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_edit.h"
#include "dino8/kernel/subd.h"
#include "dino8/kernel/surface.h"
#include "test_registry.h"

namespace {

using dino8::kernel::Brep;
using dino8::kernel::Mesh;
using dino8::kernel::NurbsCurve;
using dino8::kernel::NurbsSurface;
using dino8::kernel::Point2d;
using dino8::kernel::Point3d;
using dino8::kernel::Result;
using dino8::kernel::Vector3d;

const double kPi = 3.14159265358979323846;

Point3d P(double x, double y, double z) { return Point3d(x, y, z); }
std::string Msg(const std::string& what, double v) { return what + " (" + std::to_string(v) + ")"; }

Point3d V(const Mesh& m, int i) {
  const ON_3fPoint& p = m.raw().m_V[i];
  return Point3d(p.x, p.y, p.z);
}

// Divergence theorem: sum over triangles (fan-split quads) of p0 . (p1 x p2) / 6.
double SignedVolume(const Mesh& m) {
  double vol = 0.0;
  for (int f = 0; f < m.raw().m_F.Count(); ++f) {
    const ON_MeshFace& face = m.raw().m_F[f];
    const int n = face.IsQuad() ? 4 : 3;
    for (int k = 1; k + 1 < n; ++k) vol += Vector3d(V(m, face.vi[0])) * ON_CrossProduct(Vector3d(V(m, face.vi[k])), Vector3d(V(m, face.vi[k + 1]))) / 6.0;
  }
  return vol;
}

double Area(const Mesh& m) {
  double a = 0.0;
  for (int f = 0; f < m.raw().m_F.Count(); ++f) {
    const ON_MeshFace& face = m.raw().m_F[f];
    const int n = face.IsQuad() ? 4 : 3;
    for (int k = 1; k + 1 < n; ++k) a += 0.5 * ON_CrossProduct(V(m, face.vi[k]) - V(m, face.vi[0]), V(m, face.vi[k + 1]) - V(m, face.vi[0])).Length();
  }
  return a;
}

// Axis-aligned box as 12 outward triangles.
Mesh Box(double x0, double y0, double z0, double x1, double y1, double z1) {
  Mesh m;
  ON_Mesh& r = m.raw();
  for (int z = 0; z < 2; ++z)
    for (int y = 0; y < 2; ++y)
      for (int x = 0; x < 2; ++x) r.m_V.Append(ON_3fPoint(float(x ? x1 : x0), float(y ? y1 : y0), float(z ? z1 : z0)));
  const int t[12][3] = {{0, 2, 3}, {0, 3, 1}, {4, 5, 7}, {4, 7, 6}, {0, 1, 5}, {0, 5, 4}, {2, 6, 7}, {2, 7, 3}, {0, 4, 6}, {0, 6, 2}, {1, 3, 7}, {1, 7, 5}};
  for (const auto& f : t) {
    ON_MeshFace face;
    face.vi[0] = f[0];
    face.vi[1] = f[1];
    face.vi[2] = f[2];
    face.vi[3] = f[2];
    r.m_F.Append(face);
  }
  return m;
}

}  // namespace

// MESH-0016 ExtractUVMesh: "Duplicate the UV mesh of an object." Oracle: a cylinder side of radius 1 and height 1 with 8 segments (the seam column
// duplicated, 9 x 2 vertices, 8 quads) carries the unrolled texture coordinates (u, v) = (2 pi i / 8, j). Its UV mesh has the same 18 vertices and 8 quads,
// every vertex at (u, v, 0), and the area of the unrolled strip 2 pi x 1 = 6.2832, while the curved mesh itself has the area
// 8 * 2 sin(pi/8) * 1 = 6.1229. A mesh without texture coordinates has no UV mesh.
D8_EXTRA_TEST(Sq6GeoExtractUvMeshIsTheMeshOnTheTextureCoordinates) {
  Mesh tube;
  std::vector<Point2d> uvs;
  for (int j = 0; j < 2; ++j)
    for (int i = 0; i <= 8; ++i) {
      const double a = 2.0 * kPi * i / 8.0;
      tube.raw().m_V.Append(ON_3fPoint(float(std::cos(a)), float(std::sin(a)), float(j)));
      uvs.push_back(Point2d(a, j));
    }
  for (int i = 0; i < 8; ++i) {
    ON_MeshFace f;
    f.vi[0] = i;
    f.vi[1] = i + 1;
    f.vi[2] = 9 + i + 1;
    f.vi[3] = 9 + i;
    tube.raw().m_F.Append(f);
  }
  d8test::Check(tube.SetTextureCoordinates(uvs) == Result::Ok && tube.HasTextureCoordinates(), "the tube carries unrolled texture coordinates");
  d8test::Check(std::fabs(Area(tube) - 16.0 * std::sin(kPi / 8.0)) < 1e-5, "the curved tube has the area 16 sin(pi/8) = 6.1229");
  const Mesh uv = dino8::kernel::ExtractUvMesh(tube);
  d8test::Check(uv.VertexCount() == 18 && uv.FaceCount() == 8, "the UV mesh has the same 18 vertices and 8 faces");
  bool placed = true, same_faces = true;
  for (int j = 0; j < 2; ++j)
    for (int i = 0; i <= 8; ++i) placed = placed && V(uv, j * 9 + i).DistanceTo(P(2.0 * kPi * i / 8.0, j, 0.0)) < 1e-6;
  for (int f = 0; f < 8; ++f)
    for (int k = 0; k < 4; ++k) same_faces = same_faces && uv.raw().m_F[f].vi[k] == tube.raw().m_F[f].vi[k];
  d8test::Check(placed && same_faces, "every vertex is at (u, v, 0) and the face indices are those of the 3D mesh");
  d8test::Check(std::fabs(Area(uv) - 2.0 * kPi) < 1e-5, Msg("the UV mesh has the area of the unrolled strip 2 pi", Area(uv) - 2.0 * kPi).c_str());
  d8test::Check(std::fabs(Area(uv) - Area(tube)) > 0.1, "the UV mesh differs from the 3D mesh (area 6.2832 against 6.1229)");
  bool threw = false;
  try { dino8::kernel::ExtractUvMesh(Box(0, 0, 0, 1, 1, 1)); } catch (const std::invalid_argument&) { threw = true; }
  d8test::Check(threw, "a mesh without texture coordinates has no UV mesh");
}

// MESH-0057 MeshSplit: "Divide a mesh into parts using another object." Oracle: the box A = [0,10]^3 (volume 1000) divided by the box B = [5,15] x [-5,15] x [-5,15]
// (which covers the half x >= 5 of A) gives the part outside B, [0,5] x [0,10] x [0,10] of volume 500, and the part inside B, [5,10] x [0,10] x [0,10] of volume 500: both
// closed, the volumes add up to 1000. A cutter that misses the target (the box [20,30]^3) leaves the whole target outside and nothing inside; a cutter that contains the target
// leaves nothing outside.
D8_EXTRA_TEST(Sq6GeoMeshSplitDividesTheTargetIntoThePartsOutsideAndInsideTheCutter) {
  using dino8::kernel::MeshSplitByMesh;
  const Mesh a = Box(0, 0, 0, 10, 10, 10), b = Box(5, -5, -5, 15, 15, 15);
  const auto parts = MeshSplitByMesh(a, b);
  d8test::Check(parts.outside.IsClosedManifold() && parts.inside.IsClosedManifold(), "both parts are closed manifold meshes");
  d8test::Check(std::fabs(SignedVolume(parts.outside) - 500.0) < 1e-3 && std::fabs(SignedVolume(parts.inside) - 500.0) < 1e-3, Msg("both parts have the volume 500", SignedVolume(parts.outside) - 500.0).c_str());
  d8test::Check(std::fabs(SignedVolume(parts.outside) + SignedVolume(parts.inside) - 1000.0) < 1e-3, "the volumes add up to the target's 1000");
  const ON_BoundingBox bo = parts.outside.raw().BoundingBox(), bi = parts.inside.raw().BoundingBox();
  d8test::Check(std::fabs(bo.Max().x - 5.0) < 1e-4 && std::fabs(bo.Min().x) < 1e-4 && std::fabs(bi.Min().x - 5.0) < 1e-4 && std::fabs(bi.Max().x - 10.0) < 1e-4, "the outside part is x in [0,5], the inside part x in [5,10]");
  const auto away = MeshSplitByMesh(a, Box(20, 20, 20, 30, 30, 30));
  d8test::Check(std::fabs(SignedVolume(away.outside) - 1000.0) < 1e-3 && away.inside.FaceCount() == 0, "a cutter that misses leaves the whole target outside");
  const auto swallowed = MeshSplitByMesh(a, Box(-5, -5, -5, 15, 15, 15));
  d8test::Check(swallowed.outside.FaceCount() == 0 && std::fabs(SignedVolume(swallowed.inside) - 1000.0) < 1e-3, "a cutter that contains the target leaves nothing outside");
}

// MESH-0040 MeshBooleanSplit: "Split and close meshes at their intersections." Oracle: A = [0,10]^3 (volume 1000) and B = [5,20] x [5,15] x [5,15] (volume 15 * 10 * 10 = 1500)
// overlap in [5,10]^3 (volume 125): the three pieces have the volumes A minus B 1000 - 125 = 875, common 125, B minus A 1500 - 125 = 1375 (reaching x = 20), each closed, and the pieces add
// up to the union 1000 + 1500 - 125 = 2375 (inclusion-exclusion). Disjoint boxes give
// the two whole boxes and no common piece.
D8_EXTRA_TEST(Sq6GeoMeshBooleanSplitGivesTheThreeClosedPiecesOfTwoOverlappingBoxes) {
  using dino8::kernel::MeshBooleanSplitOfMeshes;
  const auto p = MeshBooleanSplitOfMeshes(Box(0, 0, 0, 10, 10, 10), Box(5, 5, 5, 20, 15, 15));
  d8test::Check(p.a_only.IsClosedManifold() && p.common.IsClosedManifold() && p.b_only.IsClosedManifold(), "all three pieces are closed manifold meshes");
  d8test::Check(std::fabs(SignedVolume(p.a_only) - 875.0) < 1e-3 && std::fabs(SignedVolume(p.common) - 125.0) < 1e-3 && std::fabs(SignedVolume(p.b_only) - 1375.0) < 1e-3,
                Msg("volumes 875, 125 and 1375", SignedVolume(p.common) - 125.0).c_str());
  d8test::Check(std::fabs(SignedVolume(p.a_only) + SignedVolume(p.common) + SignedVolume(p.b_only) - 2375.0) < 1e-3, "the pieces add up to the union 2375");
  d8test::Check(std::fabs(p.b_only.raw().BoundingBox().Max().x - 20.0) < 1e-4 && std::fabs(p.a_only.raw().BoundingBox().Max().x - 10.0) < 1e-4, "b_only reaches x = 20, a_only stops at x = 10");
  const ON_BoundingBox cb = p.common.raw().BoundingBox();
  d8test::Check(std::fabs(cb.Min().x - 5.0) < 1e-4 && std::fabs(cb.Max().x - 10.0) < 1e-4 && std::fabs(cb.Min().z - 5.0) < 1e-4 && std::fabs(cb.Max().z - 10.0) < 1e-4, "the common piece is the box [5,10]^3");
  const auto apart = MeshBooleanSplitOfMeshes(Box(0, 0, 0, 10, 10, 10), Box(20, 20, 20, 30, 30, 30));
  d8test::Check(apart.common.FaceCount() == 0 && std::fabs(SignedVolume(apart.a_only) - 1000.0) < 1e-3 && std::fabs(SignedVolume(apart.b_only) - 1000.0) < 1e-3, "disjoint boxes give both boxes whole and no common piece");
}

// SUBD-0015 SubDCone: "Create a SubD cone." Oracle: the cage with 3 rows and 8 faces around (R = 3, H = 6) has V = 8 * 3 + 2 = 26, F = 8 * 4 = 32 (16 quads, 16 triangles), E = V + F - 2 =
// 56; one Catmull-Clark step gives F' = sum of face sides = 16 * 4 + 16 * 3 = 112, V' = V + E + F = 114, E' = 2 E + sum of sides = 224 and Euler 2. A ring-1 vertex has valence 4 and
// only quad faces around it, so its limit point is the Halstead-Kass-DeRose value (n^2 p + 4 sum(edge neighbours) + sum(diagonal neighbours)) / (n (n + 5)), n = 4, written out here with
// the ring-0 and ring-2 neighbours (the cage is stored in single precision, so the comparison is made to 1e-6); by the 8-fold symmetry every ring-1 vertex has that radius and height H / 3, and the apex and the base centre lie on the axis.
D8_EXTRA_TEST(Sq6GeoSubDConeHasTheCageCountsTheCatmullClarkCountsAndTheClosedFormLimitRing) {
  using dino8::kernel::MakeSubDCone;
  using dino8::kernel::SubD;
  const double R = 3.0, H = 6.0;
  SubD cone = MakeSubDCone(3, 8, R, H);
  d8test::Check(cone.IsValid() && cone.VertexCount() == 26 && cone.FaceCount() == 32 && cone.EdgeCount() == 56, Msg("26 vertices, 32 faces, 56 edges", cone.EdgeCount()).c_str());
  SubD refined = cone;
  refined.Subdivide(1);
  d8test::Check(refined.VertexCount() == 114 && refined.FaceCount() == 112 && refined.EdgeCount() == 224 && refined.VertexCount() - refined.EdgeCount() + refined.FaceCount() == 2, "one subdivision step gives 114 vertices, 224 edges, 112 faces");
  // The published limit formula for the ring-1 vertex (i = 0): p = (2R/3, 0, H/3).
  const double phi = 2.0 * kPi / 8.0, r1 = 2.0 * R / 3.0, r0 = R, r2 = R / 3.0;
  const double edge_x = r0 + r2 + 2.0 * r1 * std::cos(phi);
  const double diag_x = 2.0 * r0 * std::cos(phi) + 2.0 * r2 * std::cos(phi);
  const double want_r = (16.0 * r1 + 4.0 * edge_x + diag_x) / 36.0;
  const auto limit = cone.LimitPoints();
  d8test::Check(limit.size() == 26, "one limit point per control vertex");
  int ring1 = 0, axis = 0;
  double worst = 0.0, axis_err = 0.0;
  bool shrinks = true;
  for (const auto& lp : limit) {
    const double cr = std::hypot(lp.control_point.x, lp.control_point.y);
    if (std::fabs(lp.control_point.z - H / 3.0) < 1e-6 && std::fabs(cr - r1) < 1e-6) {
      ++ring1;
      worst = std::max(worst, std::fabs(std::hypot(lp.limit_point.x, lp.limit_point.y) - want_r));
      worst = std::max(worst, std::fabs(lp.limit_point.z - H / 3.0));
      shrinks = shrinks && lp.valence == 4;
    }
    if (cr < 1e-9) {
      ++axis;
      axis_err = std::max(axis_err, std::hypot(lp.limit_point.x, lp.limit_point.y));
      // the apex (control z = H) is pulled below its control point, the flat base centre (control z = 0) stays in its plane
      shrinks = shrinks && lp.valence == 8 && (lp.control_point.z > 0.5 * H ? (lp.limit_point.z > 0.0 && lp.limit_point.z < H) : std::fabs(lp.limit_point.z) < 1e-9);
    }
  }
  d8test::Check(ring1 == 8 && worst < 1e-6 && shrinks, Msg("the eight ring-1 vertices have valence 4 and the closed-form limit radius", worst).c_str());
  d8test::Check(axis == 2 && axis_err < 1e-6, "the apex and the base centre have valence 8 and their limit points stay on the axis");
  // Negative controls: another radial count gives other counts; an open base has no base fan.
  d8test::Check(MakeSubDCone(3, 6, R, H).FaceCount() == 6 * 4 && MakeSubDCone(3, 6, R, H).VertexCount() == 20, "6 faces around: 24 faces, 20 vertices");
  d8test::Check(MakeSubDCone(3, 8, R, H, false).FaceCount() == 24 && MakeSubDCone(3, 8, R, H, false).VertexCount() == 25, "without the base cap: 24 faces, 25 vertices");
}

// SURF-0137 EdgeSrf (four_sided): "Rhino 9: always create a four-sided surface from three open curves in EdgeSrf." Oracle: the three open straight edges A B, B C and C A of the
// triangle A = (0,0,0), B = (4,0,0), C = (0,3,0) give ONE surface over a rectangular parameter domain whose four sides are the three curves and one collapsed side (the point A). For
// straight edges the collapsed bilinear map S(u, v) = (1 - u) A + u (1 - v) B + u v C holds, written out at normalised parameters; the boundary isocurve at the far u is the edge B C,
// at v = 0 the edge A B and at v = 1 the edge A C, and the area is the triangle's 6. Three curves that do not close into a loop are refused.
D8_EXTRA_TEST(Sq6GeoEdgeSrfOfThreeOpenCurvesIsOneFourSidedSurfaceWithACollapsedSide) {
  const Point3d A = P(0, 0, 0), B = P(4, 0, 0), C = P(0, 3, 0);
  const NurbsCurve ab = NurbsCurve::FromControlPoints({A, B}, 1), bc = NurbsCurve::FromControlPoints({B, C}, 1), ca = NurbsCurve::FromControlPoints({C, A}, 1);
  NurbsSurface s;
  d8test::Check(NurbsSurface::CoonsPatchTriangular(ab, bc, ca, s) == Result::Ok, "one surface is made from the three open curves");
  const auto du = s.Domain(0), dv = s.Domain(1);
  d8test::Check(du.max > du.min && dv.max > dv.min, "its parameter domain is a rectangle (four sides)");
  double worst = 0.0;
  for (int i = 0; i <= 10; ++i)
    for (int j = 0; j <= 10; ++j) {
      const double u = i / 10.0, v = j / 10.0;
      const Point3d want = Point3d((1 - u) * 0 + u * (1 - v) * 4 + u * v * 0, u * (1 - v) * 0 + u * v * 3, 0.0);
      worst = std::max(worst, s.PointAt(du.min + u * (du.max - du.min), dv.min + v * (dv.max - dv.min)).DistanceTo(want));
    }
  d8test::Check(worst < 1e-9, Msg("S(u, v) = (1-u) A + u (1-v) B + u v C at 121 parameters", worst).c_str());
  double collapsed = 0.0, side_ab = 0.0, side_bc = 0.0;
  for (int k = 0; k <= 10; ++k) {
    const double t = k / 10.0;
    collapsed = std::max(collapsed, s.PointAt(du.min, dv.min + t * (dv.max - dv.min)).DistanceTo(A));
    side_ab = std::max(side_ab, s.PointAt(du.min + t * (du.max - du.min), dv.min).DistanceTo(P(4 * t, 0, 0)));
    side_bc = std::max(side_bc, s.PointAt(du.max, dv.min + t * (dv.max - dv.min)).DistanceTo(P(4 * (1 - t), 3 * t, 0)));
  }
  d8test::Check(collapsed < 1e-9 && side_ab < 1e-9 && side_bc < 1e-9, "one side is the collapsed point A and the other sides are the edges A B and B C");
  d8test::Check(std::fabs(s.ApproximateArea(60, 60) - 6.0) < 1e-6, Msg("the area is the triangle's 6", s.ApproximateArea(60, 60) - 6.0).c_str());
  NurbsSurface none;
  d8test::Check(NurbsSurface::CoonsPatchTriangular(ab, bc, NurbsCurve::FromControlPoints({C, P(-1, -1, 0)}, 1), none) == Result::Failed, "three curves that do not close into a loop are refused");
}

// SURF-0129 Loft (solid): "Rhino 9: loft with a solid option that caps the end sections into a closed solid." Oracle: lofting the circles r = 2 at z = 0 and r = 1 at z = 3 in a straight
// (ruled) loft gives the cone frustum, volume (pi h / 3)(R^2 + R r + r^2) = 7 pi and lateral area pi (R + r) sqrt(h^2 + (R - r)^2) = 3 pi sqrt 10; with the solid option the two discs
// close it (area adds pi (4 + 1)) and the body is a closed solid; without it the loft is an open surface of the lateral area only. Squares of side 4 and 2 give the frustum 28 and area 12 sqrt 10 + 20.
D8_EXTRA_TEST(Sq6GeoLoftWithTheSolidOptionClosesTheEndsIntoTheFrustumOfClosedFormVolume) {
  const auto circle = [](double r, double z) {
    NurbsCurve c;
    ON_ArcCurve(ON_Circle(ON_Plane(ON_3dPoint(0, 0, z), ON_3dVector(0, 0, 1)), r)).GetNurbForm(c.raw());
    return c;
  };
  const auto square = [](double side, double z) {
    const double h = side / 2;
    return NurbsCurve::FromControlPoints({P(-h, -h, z), P(h, -h, z), P(h, h, z), P(-h, h, z), P(-h, -h, z)}, 1);
  };
  const Brep solid = Brep::Loft({circle(2.0, 0.0), circle(1.0, 3.0)}, 1, false, true);
  d8test::Check(solid.raw().IsValid() && solid.raw().IsSolid(), "the solid option gives a closed solid");
  d8test::Check(std::fabs(solid.Volume() - 7.0 * kPi) < 1e-6 * 7.0 * kPi, Msg("the volume is 7 pi", solid.Volume() - 7.0 * kPi).c_str());
  const double lateral = 3.0 * kPi * std::sqrt(10.0);
  d8test::Check(std::fabs(solid.Area() - (lateral + 5.0 * kPi)) < 1e-4, Msg("the area is the lateral 3 pi sqrt 10 plus the two discs 5 pi", solid.Area() - lateral - 5.0 * kPi).c_str());
  const Brep sheet = Brep::Loft({circle(2.0, 0.0), circle(1.0, 3.0)}, 1, false, false);
  d8test::Check(!sheet.raw().IsSolid() && std::fabs(sheet.Area() - lateral) < 1e-4, "without the solid option the loft is the open lateral surface only");
  const Brep boxy = Brep::Loft({square(4.0, 0.0), square(2.0, 3.0)}, 1, false, true);
  d8test::Check(boxy.raw().IsValid() && std::fabs(boxy.Volume() - 28.0) < 1e-6, Msg("the square frustum has the volume 28", boxy.Volume() - 28.0).c_str());
  d8test::Check(std::fabs(boxy.Area() - (12.0 * std::sqrt(10.0) + 20.0)) < 1e-4, "its area is 12 sqrt 10 + 16 + 4");
}

// CURVE-0075 Line: "Draw a single line segment with angle, bisector, perpendicular, tangent, vertical and from-midpoint options." Oracle by closed forms. Angle: from (1,2,0) along +x turned
// 30 degrees about +z, length 4, ends at (1 + 4 cos 30, 2 + 4 sin 30, 0) = (4.4641, 4, 0). Bisector: the rays from the origin to (3,0,0) and (0,3,0) have the bisector direction (1,1,0)/sqrt 2: the
// line of length 2 ends at (sqrt 2, sqrt 2, 0); opposite rays have no bisector. Perpendicular: from (5,0,0) to the circle of radius 2 at the origin the foot is (2,0,0) (length 3); from (3,4,0) to
// the line y = 0 the foot is (3,0,0). Tangent: from (5,0,0) to the circle of radius 2 the tangent points are (r^2 / d, +-r sqrt(d^2 - r^2) / d) = (0.8, +-1.8330, 0), each with tangent length sqrt 21 and
// perpendicular to the radius; from (0,-1,0) to the parabola y = x^2 the tangent points are (+-1, 1, 0) (a^2 + 1 = 2 a^2). Vertical: straight up 5 from (1,1,1) to (1,1,6). From the midpoint:
// midpoint (2,3,0) with an end at (5,7,0) gives the other end (-1,-1,0).
D8_EXTRA_TEST(Sq6GeoLineOptionsGiveTheClosedFormEndPoints) {
  using namespace dino8::kernel;
  ON_Line l = LineFromAngle(P(1, 2, 0), Vector3d(1, 0, 0), 30.0 * kPi / 180.0, 4.0);
  d8test::Check(Point3d(l.from).DistanceTo(P(1, 2, 0)) < 1e-12 && Point3d(l.to).DistanceTo(P(1 + 4 * std::cos(kPi / 6), 4.0, 0)) < 1e-12 && std::fabs(l.Length() - 4.0) < 1e-12, "angle: 30 degrees from +x, length 4");
  const ON_Line down = LineFromAngle(P(0, 0, 0), Vector3d(1, 0, 0), -kPi / 2, 2.0);
  d8test::Check(Point3d(down.to).DistanceTo(P(0, -2, 0)) < 1e-12, "angle: -90 degrees points to -y");
  ON_Line b;
  d8test::Check(LineBisector(P(0, 0, 0), P(3, 0, 0), P(0, 3, 0), 2.0, b) && Point3d(b.to).DistanceTo(P(std::sqrt(2.0), std::sqrt(2.0), 0)) < 1e-12, "bisector: from the origin towards (sqrt 2, sqrt 2)");
  d8test::Check(!LineBisector(P(0, 0, 0), P(3, 0, 0), P(-3, 0, 0), 2.0, b), "bisector: opposite rays have none");
  ON_NurbsCurve circle_nurbs;
  ON_ArcCurve(ON_Circle(ON_Plane::World_xy, 2.0)).GetNurbForm(circle_nurbs);
  NurbsCurve circle;
  circle.raw() = circle_nurbs;
  ON_Line perp;
  d8test::Check(LinePerpendicularToCurve(P(5, 0, 0), circle, perp) && Point3d(perp.to).DistanceTo(P(2, 0, 0)) < 1e-6 && std::fabs(perp.Length() - 3.0) < 1e-6, "perpendicular: from (5,0,0) the foot on the circle is (2,0,0)");
  const NurbsCurve x_axis = NurbsCurve::FromControlPoints({P(-10, 0, 0), P(10, 0, 0)}, 1);
  d8test::Check(LinePerpendicularToCurve(P(3, 4, 0), x_axis, perp) && Point3d(perp.to).DistanceTo(P(3, 0, 0)) < 1e-6, "perpendicular: from (3,4,0) the foot on the x axis is (3,0,0)");
  d8test::Check(!LinePerpendicularToCurve(P(20, 4, 0), x_axis, perp), "perpendicular: beyond the end of the curve no perpendicular exists");
  d8test::Check(!LinePerpendicularToCurve(P(2, 0, 0), x_axis, perp), "perpendicular: a point on the curve has none");
  const auto tangents = LinesTangentFromPoint(P(5, 0, 0), circle);
  d8test::Check(tangents.size() == 2, "tangent: two tangents from an outside point to the circle");
  bool tangent_ok = tangents.size() == 2;
  for (const ON_Line& t : tangents) {
    const Point3d touch = t.to;
    tangent_ok = tangent_ok && std::fabs(touch.x - 0.8) < 1e-6 && std::fabs(std::fabs(touch.y) - 2.0 * std::sqrt(21.0) / 5.0) < 1e-6 && std::fabs(t.Length() - std::sqrt(21.0)) < 1e-6 &&
                 std::fabs(Vector3d(touch) * (touch - Point3d(5, 0, 0))) < 1e-6 * 21.0;
  }
  d8test::Check(tangent_ok, "tangent: touch points (0.8, +-1.8330), tangent length sqrt 21, perpendicular to the radius");
  d8test::Check(LinesTangentFromPoint(P(1, 0, 0), circle).empty(), "tangent: no tangent from a point inside the circle");
  const NurbsCurve parabola = NurbsCurve::FromControlPoints({P(-1, 1, 0), P(0, -1, 0), P(1, 1, 0)}, 2);
  const auto pt = LinesTangentFromPoint(P(0, -1, 0), parabola);
  bool para_ok = pt.size() == 2;
  for (const ON_Line& t : pt) para_ok = para_ok && std::fabs(std::fabs(t.to.x) - 1.0) < 1e-6 && std::fabs(t.to.y - 1.0) < 1e-6;
  d8test::Check(para_ok, "tangent: from (0,-1,0) to the parabola y = x^2 the touch points are (+-1, 1)");
  d8test::Check(Point3d(LineVertical(P(1, 1, 1), 5.0).to).DistanceTo(P(1, 1, 6)) < 1e-12, "vertical: 5 up from (1,1,1)");
  // H7: rotation about an arbitrary axis (Rodrigues: v cos a + (n x v) sin a + n (n . v)(1 - cos a)), reference length ignored, unit-normalised normal.
  // Turning (1,0,1)/sqrt 2 by 90 degrees about +z keeps the z part and gives (0,1,1)/sqrt 2: with length 2 the end is (0, sqrt 2, sqrt 2).
  d8test::Check(Point3d(LineFromAngle(P(0, 0, 0), Vector3d(1, 0, 1), kPi / 2, 2.0).to).DistanceTo(P(0, std::sqrt(2.0), std::sqrt(2.0))) < 1e-12, "H7: angle: the axial part of the reference is kept (90 degrees about z of (1,0,1))");
  // +x turned 90 degrees about +y goes to -z (right-hand rule); a normal of length 2 and a reference of length 3 change nothing: the end is start + length * direction.
  d8test::Check(Point3d(LineFromAngle(P(1, 1, 1), Vector3d(3, 0, 0), kPi / 2, 3.0, Vector3d(0, 2, 0)).to).DistanceTo(P(1, 1, -2)) < 1e-12, "H7: angle: 90 degrees about +y takes +x to -z, lengths of the reference and the normal do not matter");
  d8test::Check(Point3d(LineFromAngle(P(0, 0, 0), Vector3d(3, 0, 0), 0.0, 4.0).to).DistanceTo(P(4, 0, 0)) < 1e-12 && Point3d(LineFromAngle(P(0, 0, 0), Vector3d(1, 0, 0), kPi, 2.0).to).DistanceTo(P(-2, 0, 0)) < 1e-12, "H7: angle 0 keeps the direction and 180 degrees reverses it");
  // Bisector: unequal ray lengths and an obtuse pair: from (1,1,0) the rays along -x (length 2) and +z (length 7) have the bisector (-1,0,1)/sqrt 2.
  ON_Line b2;
  d8test::Check(LineBisector(P(1, 1, 0), P(-1, 1, 0), P(1, 1, 7), 3.0, b2) && Point3d(b2.from).DistanceTo(P(1, 1, 0)) < 1e-12 && Point3d(b2.to).DistanceTo(P(1 - 3 / std::sqrt(2.0), 1, 3 / std::sqrt(2.0))) < 1e-12, "H7: bisector of rays of unequal length is independent of the lengths");
  d8test::Check(!LineBisector(P(1, 1, 0), P(1, 1, 0), P(1, 5, 0), 2.0, b2), "H7: bisector: a ray of length zero has none");
  // Tangent: from a point on the circle the only 'tangent' is the zero-length one, which is not a line.
  d8test::Check(LinesTangentFromPoint(P(2, 0, 0), circle).empty(), "H7: tangent: from a point on the circle there is no tangent line");
  // Tangent in a plane other than xy: the circle of radius 2 in the plane x = 0 (normal +x) and the point (0,5,0): the touch points are (0, r^2/d, +-r sqrt(d^2 - r^2)/d) = (0, 0.8, +-1.8330) with tangent length sqrt 21;
  // the search needs the plane normal (+x), with the default normal +z the construction does not apply.
  ON_NurbsCurve yz_nurbs;
  ON_ArcCurve(ON_Circle(ON_Plane(ON_3dPoint(0, 0, 0), ON_3dVector(1, 0, 0)), 2.0)).GetNurbForm(yz_nurbs);
  NurbsCurve yz_circle;
  yz_circle.raw() = yz_nurbs;
  const auto yz_tangents = LinesTangentFromPoint(P(0, 5, 0), yz_circle, Vector3d(1, 0, 0));
  bool yz_ok = yz_tangents.size() == 2;
  for (const ON_Line& t : yz_tangents) yz_ok = yz_ok && std::fabs(t.to.x) < 1e-6 && std::fabs(t.to.y - 0.8) < 1e-6 && std::fabs(std::fabs(t.to.z) - 2.0 * std::sqrt(21.0) / 5.0) < 1e-6 && std::fabs(t.Length() - std::sqrt(21.0)) < 1e-6;
  d8test::Check(yz_ok, "H7: tangent from (0,5,0) to the circle in the plane x = 0 with the plane normal +x: touch points (0, 0.8, +-1.8330)");
  d8test::Check(LinesTangentFromPoint(P(0, 5, 0), yz_circle, Vector3d(0, 0, 0)).empty(), "H7: a zero plane normal gives no tangent");
  // Vertical: along a non-unit up vector the direction is normalised: 2 along (3,0,0)... gives (+2, 0, 0).
  d8test::Check(Point3d(LineVertical(P(1, 1, 1), 2.0, Vector3d(0, 0, 2)).to).DistanceTo(P(1, 1, 3)) < 1e-12 && Point3d(LineVertical(P(1, 1, 1), 2.0, Vector3d(3, 0, 0)).to).DistanceTo(P(3, 1, 1)) < 1e-12 && Point3d(LineVertical(P(1, 1, 1), -2.0).to).DistanceTo(P(1, 1, -1)) < 1e-12,
                "H7: vertical: 'up' is normalised and a negative length goes down");
  int vertical_bad = 0;
  try { LineVertical(P(0, 0, 0), std::numeric_limits<double>::quiet_NaN()); } catch (const std::invalid_argument&) { ++vertical_bad; }
  try { LineVertical(P(0, 0, 0), std::numeric_limits<double>::infinity()); } catch (const std::invalid_argument&) { ++vertical_bad; }
  try { LineVertical(P(0, 0, 0), 2.0, Vector3d(0, 0, 0)); } catch (const std::invalid_argument&) { ++vertical_bad; }
  d8test::Check(vertical_bad == 3, "H7: vertical: a NaN or infinite length and a zero up vector are rejected");
  const ON_Line m = LineFromMidpoint(P(2, 3, 0), P(5, 7, 0));
  d8test::Check(Point3d(m.from).DistanceTo(P(-1, -1, 0)) < 1e-12 && Point3d(m.to).DistanceTo(P(5, 7, 0)) < 1e-12 && Point3d(m.PointAt(0.5)).DistanceTo(P(2, 3, 0)) < 1e-12, "from midpoint: (2,3,0) with the end (5,7,0) gives the other end (-1,-1,0)");
}

// MESH-0036 MergeFaces (mesh faces whose outline has four corners or fewer): "Merge a connected set of mesh faces into one face." Oracle: two triangles that make up the unit square merge into ONE quad
// of area 1 with four vertices; the four triangles of a 2 x 2 square fanned around its centre merge into ONE quad of area 4 with the centre vertex gone; the normal stays +z. Negative controls: two
// triangles that do not touch are not merged (2 faces stay), and merging a single face changes nothing.
D8_EXTRA_TEST(Sq6GeoMergeFacesJoinsAConnectedSetIntoOneFaceWhenTheOutlineHasFourCorners) {
  using dino8::kernel::DissolveFaces;
  Mesh two;
  for (const Point3d& p : {P(0, 0, 0), P(1, 0, 0), P(1, 1, 0), P(0, 1, 0)}) two.raw().m_V.Append(ON_3fPoint(float(p.x), float(p.y), float(p.z)));
  const int t[2][3] = {{0, 1, 2}, {0, 2, 3}};
  for (const auto& f : t) {
    ON_MeshFace face;
    face.vi[0] = f[0];
    face.vi[1] = f[1];
    face.vi[2] = f[2];
    face.vi[3] = f[2];
    two.raw().m_F.Append(face);
  }
  const Mesh one = DissolveFaces(two, {0, 1});
  d8test::Check(one.FaceCount() == 1 && one.raw().m_F[0].IsQuad() && one.VertexCount() == 4, "two triangles merge into one quad with four vertices");
  d8test::Check(std::fabs(Area(one) - 1.0) < 1e-6, "the merged face has the area 1");
  const Vector3d n = ON_CrossProduct(V(one, one.raw().m_F[0].vi[1]) - V(one, one.raw().m_F[0].vi[0]), V(one, one.raw().m_F[0].vi[2]) - V(one, one.raw().m_F[0].vi[0]));
  d8test::Check(n.z > 0.0 && std::fabs(n.x) < 1e-9 && std::fabs(n.y) < 1e-9, "the normal stays +z");
  Mesh fan;
  for (const Point3d& p : {P(-1, -1, 0), P(1, -1, 0), P(1, 1, 0), P(-1, 1, 0), P(0, 0, 0)}) fan.raw().m_V.Append(ON_3fPoint(float(p.x), float(p.y), float(p.z)));
  const int f4[4][3] = {{0, 1, 4}, {1, 2, 4}, {2, 3, 4}, {3, 0, 4}};
  for (const auto& f : f4) {
    ON_MeshFace face;
    face.vi[0] = f[0];
    face.vi[1] = f[1];
    face.vi[2] = f[2];
    face.vi[3] = f[2];
    fan.raw().m_F.Append(face);
  }
  const Mesh merged = DissolveFaces(fan, {0, 1, 2, 3});
  d8test::Check(merged.FaceCount() == 1 && merged.VertexCount() == 4 && std::fabs(Area(merged) - 4.0) < 1e-6, "the four triangles of the fan merge into one quad of area 4 without the centre vertex");
  Mesh apart;
  for (const Point3d& p : {P(0, 0, 0), P(1, 0, 0), P(0, 1, 0), P(5, 0, 0), P(6, 0, 0), P(5, 1, 0)}) apart.raw().m_V.Append(ON_3fPoint(float(p.x), float(p.y), float(p.z)));
  const int ft[2][3] = {{0, 1, 2}, {3, 4, 5}};
  for (const auto& f : ft) {
    ON_MeshFace face;
    face.vi[0] = f[0];
    face.vi[1] = f[1];
    face.vi[2] = f[2];
    face.vi[3] = f[2];
    apart.raw().m_F.Append(face);
  }
  const Mesh stay = DissolveFaces(apart, {0, 1});
  d8test::Check(stay.FaceCount() == 2 && std::fabs(Area(stay) - 1.0) < 1e-6, "two triangles that do not touch stay two faces");
  d8test::Check(DissolveFaces(two, {0}).FaceCount() == 2, "a single listed face is not merged with its unlisted neighbour");
  // H7: the merged quad's corners are the square's four corners in counter-clockwise order from some start, the faces that are not listed are kept untouched, and a bad index is refused.
  {
    const ON_MeshFace& q = one.raw().m_F[0];
    const Point3d ring[4] = {P(0, 0, 0), P(1, 0, 0), P(1, 1, 0), P(0, 1, 0)};
    int start = -1;
    for (int i = 0; i < 4; ++i)
      if (V(one, q.vi[0]).DistanceTo(ring[i]) < 1e-9) start = i;
    bool cyclic = start >= 0;
    for (int k = 0; k < 4 && cyclic; ++k) cyclic = V(one, q.vi[k]).DistanceTo(ring[(start + k) % 4]) < 1e-9;
    d8test::Check(cyclic, "H7: the merged face runs (0,0) (1,0) (1,1) (0,1) counter-clockwise from some corner");
  }
  Mesh mixed = two;
  const int m0 = mixed.VertexCount();
  mixed.raw().m_V.Append(ON_3fPoint(7.0f, 0.0f, 0.0f));
  mixed.raw().m_V.Append(ON_3fPoint(8.0f, 0.0f, 0.0f));
  mixed.raw().m_V.Append(ON_3fPoint(7.0f, 2.0f, 0.0f));
  {
    ON_MeshFace face;
    face.vi[0] = m0; face.vi[1] = m0 + 1; face.vi[2] = m0 + 2; face.vi[3] = m0 + 2;
    mixed.raw().m_F.Append(face);
  }
  const Mesh part = DissolveFaces(mixed, {0, 1});
  d8test::Check(part.FaceCount() == 2 && part.VertexCount() == 7 && std::fabs(Area(part) - 2.0) < 1e-6, "H7: the face that is not listed is kept: a quad of area 1 and the triangle of area 1, 7 vertices");
  bool bad_index = false;
  try { DissolveFaces(two, {5}); } catch (const std::invalid_argument&) { bad_index = true; }
  d8test::Check(bad_index, "H7: a face index out of range is refused");
  // H7: a single listed face stays exactly as it was (same corners in the same order, and the faces keep their order); faces whose outline is not one simple loop (a ring of eight triangles around a
  // square hole has two boundary loops) are refused.
  const Mesh same_two = DissolveFaces(two, {0});
  bool unchanged = same_two.FaceCount() == 2 && same_two.VertexCount() == 4;
  for (int f = 0; f < 2 && unchanged; ++f)
    for (int k = 0; k < 4; ++k) unchanged = unchanged && same_two.raw().m_F[f].vi[k] == two.raw().m_F[f].vi[k];
  d8test::Check(unchanged, "H7: one listed face leaves the mesh exactly as it was, faces in the same order");
  Mesh ring;
  for (const Point3d& p : {P(0, 0, 0), P(3, 0, 0), P(3, 3, 0), P(0, 3, 0), P(1, 1, 0), P(2, 1, 0), P(2, 2, 0), P(1, 2, 0)}) ring.raw().m_V.Append(ON_3fPoint(float(p.x), float(p.y), float(p.z)));
  const int rt[8][3] = {{0, 1, 5}, {0, 5, 4}, {1, 2, 6}, {1, 6, 5}, {2, 3, 7}, {2, 7, 6}, {3, 0, 4}, {3, 4, 7}};
  for (const auto& f : rt) {
    ON_MeshFace face;
    face.vi[0] = f[0]; face.vi[1] = f[1]; face.vi[2] = f[2]; face.vi[3] = f[2];
    ring.raw().m_F.Append(face);
  }
  bool ring_refused = false;
  try { DissolveFaces(ring, {0, 1, 2, 3, 4, 5, 6, 7}); } catch (const std::invalid_argument&) { ring_refused = true; }
  d8test::Check(ring_refused, "H7: eight triangles around a hole have two boundary loops and are not merged");
  // Faces that are only connected through an UNLISTED face are not merged with each other: the fan of three triangles (c, p0, p1), (c, p1, p2), (c, p2, p3) around c with the first and the third listed
  // stays three faces (they share only the vertex c; the middle one is not listed).
  Mesh fan3;
  for (const Point3d& p : {P(0, 0, 0), P(2, 0, 0), P(2, 2, 0), P(0, 2, 0), P(-2, 0, 0)}) fan3.raw().m_V.Append(ON_3fPoint(float(p.x), float(p.y), float(p.z)));
  const int ft3[3][3] = {{0, 1, 2}, {0, 2, 3}, {0, 3, 4}};
  for (const auto& f : ft3) {
    ON_MeshFace face;
    face.vi[0] = f[0]; face.vi[1] = f[1]; face.vi[2] = f[2]; face.vi[3] = f[2];
    fan3.raw().m_F.Append(face);
  }
  const Mesh through = DissolveFaces(fan3, {0, 2});
  bool through_same = through.FaceCount() == 3 && through.VertexCount() == 5;
  for (int f = 0; f < 3 && through_same; ++f)
    for (int k = 0; k < 4; ++k) through_same = through_same && through.raw().m_F[f].vi[k] == fan3.raw().m_F[f].vi[k];
  d8test::Check(through_same, "H7: two listed faces that are connected only through an unlisted face are not merged: the mesh is unchanged");
  // H7: an outline that touches itself at one vertex is not one simple loop either. Seven unit squares of a 3 x 3 block, the centre and the corner (2,2) left out: the squares (1,2) and (2,1) touch only at the
  // grid point (2,2), where two outline edges leave, so the dissolve is refused (and no face is changed).
  Mesh pinch;
  for (int y = 0; y < 4; ++y)
    for (int x = 0; x < 4; ++x) pinch.raw().m_V.Append(ON_3fPoint(float(x), float(y), 0.0f));
  for (int cy = 0; cy < 3; ++cy)
    for (int cx = 0; cx < 3; ++cx) {
      if ((cx == 1 && cy == 1) || (cx == 2 && cy == 2)) continue;
      ON_MeshFace face;
      face.vi[0] = cy * 4 + cx; face.vi[1] = cy * 4 + cx + 1; face.vi[2] = (cy + 1) * 4 + cx + 1; face.vi[3] = (cy + 1) * 4 + cx;
      pinch.raw().m_F.Append(face);
    }
  bool pinch_refused = false;
  try { DissolveFaces(pinch, {0, 1, 2, 3, 4, 5, 6}); } catch (const std::invalid_argument&) { pinch_refused = true; }
  d8test::Check(pinch_refused, "H7: seven squares whose outline touches itself at one vertex are not merged into one face");
}

// CURVE-0004 ArcBlend: "Join two curves with a curve made of two arcs that matches the end positions and end tangents." Oracle (closed forms worked out before running): (1) the half circle:
// from (1,0,0) heading +y to (-1,0,0) heading -y the equal-tangent biarc is the unit circle's two quarter arcs (d = 1, joint (0,1,0)), so every point has |p| = 1 and the length is pi.
// (2) The S-curve between the line ending at (0,0,0) heading +x and the line starting at (4,2,0) heading +x: V = (4,2,0), V . t = 8, d = V.V / (2 V.t) = 1.25, joint (2,1,0), joint tangent
// (0.6, 0.8, 0), each arc has radius 2.5 and sweep atan2(0.8, 0.6) = 0.927295, so each arc is 2.318238 long. (3) In 3D (a start along +z, an end along +x) the curve still starts and ends at the
// given points with the given unit tangents, is G1 at the joint and has constant curvature on each of its two arcs. Negative controls: coincident end points, and parallel tangents with the end point behind the start, have no blend.
D8_EXTRA_TEST(Sq6GeoArcBlendJoinsTwoCurvesWithTwoArcsMatchingEndPositionsAndTangents) {
  using dino8::kernel::ArcBlend;
  using dino8::kernel::ArcBlendCurves;
  NurbsCurve half;
  d8test::Check(ArcBlend(P(1, 0, 0), Vector3d(0, 1, 0), P(-1, 0, 0), Vector3d(0, -1, 0), half) == Result::Ok, "the half circle data have a blend");
  double on_circle = 0.0;
  for (int i = 0; i <= 100; ++i) on_circle = std::max(on_circle, std::fabs(Vector3d(half.PointAt(half.Domain().min + (half.Domain().max - half.Domain().min) * i / 100.0)).Length() - 1.0));
  d8test::Check(on_circle < 1e-12 && std::fabs(half.LengthToTolerance(1e-9) - kPi) < 1e-8, Msg("the blend is the unit half circle (|p| = 1, length pi)", on_circle).c_str());
  d8test::Check(half.PointAt(1.0).DistanceTo(P(0, 1, 0)) < 1e-12, "the joint is the top of the circle (0,1,0)");

  const NurbsCurve left = NurbsCurve::FromControlPoints({P(-5, 0, 0), P(0, 0, 0)}, 1), right = NurbsCurve::FromControlPoints({P(4, 2, 0), P(9, 2, 0)}, 1);
  NurbsCurve s;
  d8test::Check(ArcBlendCurves(left, true, right, false, s) == Result::Ok, "the two lines have an S blend");
  d8test::Check(s.PointAt(s.Domain().min).DistanceTo(P(0, 0, 0)) < 1e-12 && s.PointAt(s.Domain().max).DistanceTo(P(4, 2, 0)) < 1e-12 && s.PointAt(1.0).DistanceTo(P(2, 1, 0)) < 1e-12, "it runs from (0,0,0) to (4,2,0) through the joint (2,1,0)");
  Vector3d tj_left, tj_right;
  Point3d pj;
  s.raw().Ev1Der(1.0, pj, tj_left, -1);
  s.raw().Ev1Der(1.0, pj, tj_right, +1);
  tj_left.Unitize();
  tj_right.Unitize();
  d8test::Check((tj_left - Vector3d(0.6, 0.8, 0)).Length() < 1e-9 && (tj_right - Vector3d(0.6, 0.8, 0)).Length() < 1e-9, "G1 at the joint with the tangent (0.6, 0.8, 0)");
  double r1 = 0.0, r2 = 0.0;
  for (int i = 1; i < 20; ++i) {
    r1 = std::max(r1, std::fabs(1.0 / s.CurvatureAt(i / 20.0).Length() - 2.5));
    r2 = std::max(r2, std::fabs(1.0 / s.CurvatureAt(1.0 + i / 20.0).Length() - 2.5));
  }
  d8test::Check(r1 < 1e-9 && r2 < 1e-9, "both arcs have the radius 2.5");
  const double arc_length = 2.5 * std::atan2(0.8, 0.6);
  d8test::Check(std::fabs(s.LengthToTolerance(1e-9) - 2.0 * arc_length) < 1e-7, Msg("the two arcs are 2 * 2.5 * atan2(0.8, 0.6) long", s.LengthToTolerance(1e-9) - 2.0 * arc_length).c_str());
  // The same blend from the reversed curves: leaving the start of `a` backwards and arriving at the end of `b` against its direction.
  NurbsCurve left_r = left, right_r = right;
  left_r.Reverse();
  right_r.Reverse();
  NurbsCurve s_rev;
  d8test::Check(ArcBlendCurves(left_r, false, right_r, true, s_rev) == Result::Ok, "the reversed curves give a blend");
  double same_blend = 0.0;
  for (int i = 0; i <= 40; ++i) same_blend = std::max(same_blend, s.PointAt(s.Domain().min + (s.Domain().max - s.Domain().min) * i / 40.0).DistanceTo(s_rev.PointAt(s_rev.Domain().min + (s_rev.Domain().max - s_rev.Domain().min) * i / 40.0)));
  d8test::Check(same_blend < 1e-9, Msg("choosing the other ends of the reversed curves gives the same blend", same_blend).c_str());
  const Vector3d start_t = s.TangentAt(s.Domain().min), end_t = s.TangentAt(s.Domain().max);
  d8test::Check((start_t - Vector3d(1, 0, 0)).Length() < 1e-9 && (end_t - Vector3d(1, 0, 0)).Length() < 1e-9, "the end tangents are the tangents of the two lines");

  NurbsCurve spatial;
  const Point3d a0 = P(0, 0, 0), a1 = P(2, 1, 3);
  Vector3d ta(0, 0, 1), tb(1, 0, 0);
  d8test::Check(ArcBlend(a0, ta, a1, tb, spatial) == Result::Ok, "a spatial blend exists");
  Vector3d e0 = spatial.TangentAt(spatial.Domain().min), e1 = spatial.TangentAt(spatial.Domain().max);
  d8test::Check(spatial.PointAt(spatial.Domain().min).DistanceTo(a0) < 1e-12 && spatial.PointAt(spatial.Domain().max).DistanceTo(a1) < 1e-12 && (e0 - ta).Length() < 1e-9 && (e1 - tb).Length() < 1e-9, "spatial blend: end points and end tangents match");
  Vector3d sl, sr;
  spatial.raw().Ev1Der(1.0, pj, sl, -1);
  spatial.raw().Ev1Der(1.0, pj, sr, +1);
  sl.Unitize();
  sr.Unitize();
  double kv = 0.0;
  for (int i = 1; i < 20; ++i) {
    kv = std::max(kv, std::fabs(spatial.CurvatureAt(i / 20.0).Length() - spatial.CurvatureAt(0.5).Length()));
    kv = std::max(kv, std::fabs(spatial.CurvatureAt(1.0 + i / 20.0).Length() - spatial.CurvatureAt(1.5).Length()));
  }
  d8test::Check((sl - sr).Length() < 1e-9 && kv < 1e-9, "spatial blend: G1 at the joint and constant curvature on each arc");
  NurbsCurve none;
  d8test::Check(ArcBlend(P(1, 1, 1), Vector3d(1, 0, 0), P(1, 1, 1), Vector3d(0, 1, 0), none) == Result::Failed, "coincident end points have no blend");
  d8test::Check(ArcBlend(P(0, 0, 0), Vector3d(1, 0, 0), P(-3, 1, 0), Vector3d(1, 0, 0), none) == Result::Failed, "parallel tangents with the end point behind the start have no blend");

  // H7 hardening. The defining equation of the header, checked on data where the tangents are neither parallel nor opposite: the control points of the curve are p0, Q0 = p0 + d t0,
  // the joint, Q1 = p1 - d t1 and p1 with d the positive root of 2 (1 - c) d^2 + 2 (V . t) d - V . V = 0 (c = t0 . t1, V = p1 - p0, t = t0 + t1); the joint is the midpoint of Q0 Q1, |Q0 Q1| = 2 d,
  // and each arc has the radius d / tan(sweep / 2) with sweep the angle between its end tangents. Case A: t0 = +x, t1 = +y, V = (3,2,0): c = 0, 2 d^2 + 10 d - 13 = 0, d = (-10 + sqrt 204) / 4.
  // Case B (c < 0): t0 = +x, t1 = (-0.6, 0.8, 0), V = (1,3,0): c = -0.6, t = (0.4, 0.8, 0), V . t = 2.8, V . V = 10, 3.2 d^2 + 5.6 d - 10 = 0.
  struct BlendCase { Point3d p0; Vector3d t0; Point3d p1; Vector3d t1; };
  const BlendCase cases[2] = {{P(0, 0, 0), Vector3d(1, 0, 0), P(3, 2, 0), Vector3d(0, 1, 0)}, {P(0, 0, 0), Vector3d(1, 0, 0), P(1, 3, 0), Vector3d(-0.6, 0.8, 0)}};
  const double d_case[2] = {(-10.0 + std::sqrt(204.0)) / 4.0, (-5.6 + std::sqrt(5.6 * 5.6 + 4.0 * 3.2 * 10.0)) / (2.0 * 3.2)};
  for (int k = 0; k < 2; ++k) {
    const BlendCase& bc = cases[k];
    NurbsCurve bl;
    d8test::Check(ArcBlend(bc.p0, bc.t0, bc.p1, bc.t1, bl) == Result::Ok && bl.ControlPointCount() == 5 && bl.Degree() == 2, "H7: the blend is one degree-2 curve with 5 control points");
    if (bl.ControlPointCount() != 5) continue;
    const double d = d_case[k];
    const Point3d q0 = bc.p0 + d * bc.t0, q1 = bc.p1 - d * bc.t1, joint = Point3d(0.5 * (q0.x + q1.x), 0.5 * (q0.y + q1.y), 0.5 * (q0.z + q1.z));
    d8test::Check(bl.ControlPointAt(0).DistanceTo(bc.p0) < 1e-12 && bl.ControlPointAt(1).DistanceTo(q0) < 1e-9 && bl.ControlPointAt(2).DistanceTo(joint) < 1e-9 && bl.ControlPointAt(3).DistanceTo(q1) < 1e-9 && bl.ControlPointAt(4).DistanceTo(bc.p1) < 1e-12,
                  Msg("H7: control points are p0, Q0, the joint, Q1, p1 with the equal tangent length d from the quadratic", bl.ControlPointAt(1).DistanceTo(q0)).c_str());
    d8test::Check(std::fabs(q0.DistanceTo(q1) - 2.0 * d) < 1e-9 && bl.PointAt(0.0).DistanceTo(bc.p0) < 1e-12 && bl.PointAt(2.0).DistanceTo(bc.p1) < 1e-12, "H7: |Q0 Q1| = 2 d and the curve runs from p0 to p1 over [0, 2]");
    Vector3d tj = q1 - q0;
    tj.Unitize();
    const double r1 = d / std::tan(0.5 * std::acos(bc.t0 * tj)), r2 = d / std::tan(0.5 * std::acos(tj * bc.t1));
    double e1 = 0.0, e2 = 0.0;
    for (int i = 1; i < 10; ++i) {
      e1 = std::max(e1, std::fabs(1.0 / bl.CurvatureAt(i / 10.0).Length() - r1));
      e2 = std::max(e2, std::fabs(1.0 / bl.CurvatureAt(1.0 + i / 10.0).Length() - r2));
    }
    d8test::Check(e1 < 1e-9 && e2 < 1e-9, Msg("H7: arc radii d / tan(sweep / 2)", std::max(e1, e2)).c_str());
    const Vector3d s0 = bl.TangentAt(0.0), s1 = bl.TangentAt(2.0);
    d8test::Check((s0 - bc.t0).Length() < 1e-9 && (s1 - bc.t1).Length() < 1e-9, "H7: the end tangents are the given ones");
  }
  // The tangents need not be unit vectors, a zero tangent has no blend, and an arc that would turn by a half circle or more is no quadratic: from (0,0,0) heading +x to (-2,0,0) heading -x.
  NurbsCurve scaled;
  d8test::Check(ArcBlend(cases[0].p0, 5.0 * cases[0].t0, cases[0].p1, 0.25 * cases[0].t1, scaled) == Result::Ok && scaled.ControlPointAt(1).DistanceTo(cases[0].p0 + d_case[0] * cases[0].t0) < 1e-9, "H7: tangents are normalised");
  d8test::Check(ArcBlend(P(0, 0, 0), Vector3d(0, 0, 0), P(3, 2, 0), Vector3d(0, 1, 0), none) == Result::Failed && ArcBlend(P(0, 0, 0), Vector3d(1, 0, 0), P(3, 2, 0), Vector3d(0, 0, 0), none) == Result::Failed, "H7: a zero tangent has no blend");
  d8test::Check(ArcBlend(P(0, 0, 0), Vector3d(1, 0, 0), P(-2, 0, 0), Vector3d(-1, 0, 0), none) == Result::Failed, "H7: arcs of a half turn or more are refused");
  // Collinear heading, end ahead: the straight-through limit c = 1 is an S blend (the case above with an offset) and with the end point exactly beside the start (V . t = 0) there is none.
  NurbsCurve beside;
  d8test::Check(ArcBlend(P(0, 0, 0), Vector3d(1, 0, 0), P(0, 4, 0), Vector3d(1, 0, 0), beside) == Result::Failed, "H7: parallel tangents with the end point exactly beside the start have no blend");
}

// MESH-0083 Stitch (mesh vertices): "Match positions of a pair of mesh vertices." Oracle: the 3 x 3 vertex grid (z = 0, spacing 1, 4 quads) with vertex 0 at (0,0,0) and vertex 8 at (2,2,0): after
// matching vertex 0 to vertex 8 both sit at (2,2,0); matching 8 to 0 puts both at (0,0,0); the midpoint mode puts both at (1,1,0); all other 7 vertices and every face index are unchanged.
// Negative controls: the same vertex twice and an index out of range are refused.
D8_EXTRA_TEST(Sq6GeoStitchMatchesThePositionsOfAVertexPair) {
  using dino8::kernel::MatchMode;
  using dino8::kernel::MatchVertexPositions;
  Mesh grid;
  for (int j = 0; j < 3; ++j)
    for (int i = 0; i < 3; ++i) grid.raw().m_V.Append(ON_3fPoint(float(i), float(j), 0.0f));
  for (int j = 0; j < 2; ++j)
    for (int i = 0; i < 2; ++i) {
      ON_MeshFace f;
      f.vi[0] = j * 3 + i;
      f.vi[1] = j * 3 + i + 1;
      f.vi[2] = (j + 1) * 3 + i + 1;
      f.vi[3] = (j + 1) * 3 + i;
      grid.raw().m_F.Append(f);
    }
  const auto others_unchanged = [&](const Mesh& m) {
    bool ok = m.VertexCount() == 9 && m.FaceCount() == 4;
    for (int v = 1; v < 8; ++v) ok = ok && V(m, v).DistanceTo(V(grid, v)) == 0.0;
    for (int f = 0; f < 4; ++f)
      for (int k = 0; k < 4; ++k) ok = ok && m.raw().m_F[f].vi[k] == grid.raw().m_F[f].vi[k];
    return ok;
  };
  const Mesh to_second = MatchVertexPositions(grid, 0, 8, MatchMode::ToSecond);
  d8test::Check(V(to_second, 0).DistanceTo(P(2, 2, 0)) == 0.0 && V(to_second, 8).DistanceTo(P(2, 2, 0)) == 0.0 && others_unchanged(to_second), "vertex 0 moves onto vertex 8 at (2,2,0)");
  const Mesh to_first = MatchVertexPositions(grid, 0, 8, MatchMode::ToFirst);
  d8test::Check(V(to_first, 0).DistanceTo(P(0, 0, 0)) == 0.0 && V(to_first, 8).DistanceTo(P(0, 0, 0)) == 0.0 && others_unchanged(to_first), "vertex 8 moves onto vertex 0 at (0,0,0)");
  const Mesh mid = MatchVertexPositions(grid, 0, 8, MatchMode::Midpoint);
  d8test::Check(V(mid, 0).DistanceTo(P(1, 1, 0)) < 1e-12 && V(mid, 8).DistanceTo(P(1, 1, 0)) < 1e-12 && others_unchanged(mid), "both meet at the midpoint (1,1,0)");
  bool same = false, range = false;
  try { MatchVertexPositions(grid, 4, 4, MatchMode::Midpoint); } catch (const std::invalid_argument&) { same = true; }
  try { MatchVertexPositions(grid, 0, 9, MatchMode::Midpoint); } catch (const std::invalid_argument&) { range = true; }
  d8test::Check(same && range, "the same vertex twice and an index out of range are refused");
  // H7: every bound of the index check (a above, b below, a below zero, b below zero) and an off-diagonal pair with an asymmetric midpoint: vertices 1 (1,0,0) and 5 (2,1,0).
  int refused = 0;
  for (const auto& ab : std::vector<std::pair<int, int>>{{9, 0}, {0, 9}, {-1, 0}, {0, -1}, {8, 9}}) {
    try { MatchVertexPositions(grid, ab.first, ab.second, MatchMode::Midpoint); } catch (const std::invalid_argument&) { ++refused; }
  }
  d8test::Check(refused == 5, "H7: an index of 9 or -1 in either place is refused");
  const Mesh m15 = MatchVertexPositions(grid, 1, 5, MatchMode::Midpoint), a15 = MatchVertexPositions(grid, 5, 1, MatchMode::ToSecond), b15 = MatchVertexPositions(grid, 5, 1, MatchMode::ToFirst);
  d8test::Check(V(m15, 1).DistanceTo(P(1.5, 0.5, 0)) < 1e-12 && V(m15, 5).DistanceTo(P(1.5, 0.5, 0)) < 1e-12, "H7: the midpoint of (1,0,0) and (2,1,0) is (1.5, 0.5, 0)");
  d8test::Check(V(a15, 5).DistanceTo(P(1, 0, 0)) == 0.0 && V(a15, 1).DistanceTo(P(1, 0, 0)) == 0.0 && V(b15, 1).DistanceTo(P(2, 1, 0)) == 0.0 && V(b15, 5).DistanceTo(P(2, 1, 0)) == 0.0,
                "H7: (5, 1) ToSecond puts vertex 5 on vertex 1 and ToFirst puts vertex 1 on vertex 5, the other end staying");
  bool rest_same = true;
  for (int v = 0; v < 9; ++v)
    if (v != 1 && v != 5) rest_same = rest_same && V(m15, v).DistanceTo(V(grid, v)) == 0.0 && V(a15, v).DistanceTo(V(grid, v)) == 0.0 && V(b15, v).DistanceTo(V(grid, v)) == 0.0;
  d8test::Check(rest_same, "H7: all other vertices stay where they were");
}

// MESH-0015 ExtractRenderMesh (solids): "Duplicate an object's render mesh as a separate mesh." Oracle: the box [0,4] x [0,2] x [0,2] meshes exactly: volume 16, area 2 (8 + 8 + 4) = 40,
// closed manifold. The sphere of radius 2 meshed at the chord tolerance 0.01 is an inscribed polyhedron: every vertex has |p| = 2, so its volume is below 4/3 pi 8 = 33.5103 and its area below
// 16 pi, and (measured) the faces stay within 2.5 times the tolerance of the sphere, which keeps the volume above 97 percent of the sphere's. The mesh is separate: moving one of its vertices
// leaves the Brep's volume as it was.
D8_EXTRA_TEST(Sq6GeoExtractRenderMeshIsAClosedSeparateMeshWithinTheChordTolerance) {
  using dino8::kernel::ExtractRenderMesh;
  const Brep box = Brep::Box(0, 0, 0, 4, 2, 2);
  const Mesh mb = ExtractRenderMesh(box, 0.01);
  d8test::Check(mb.IsClosedManifold(), "the box render mesh is a closed manifold");
  d8test::Check(std::fabs(SignedVolume(mb) - 16.0) < 1e-4 && std::fabs(Area(mb) - 40.0) < 1e-4, Msg("volume 16 and area 40", SignedVolume(mb) - 16.0).c_str());
  // H7: the row says the box is exact: its corners are exact in single precision, so volume and area agree to 1e-9 and the mesh has exactly the 8 corner vertices of the box.
  d8test::Check(std::fabs(SignedVolume(mb) - 16.0) < 1e-9 && std::fabs(Area(mb) - 40.0) < 1e-9, Msg("H7: box volume 16 and area 40 to 1e-9", SignedVolume(mb) - 16.0).c_str());
  const ON_BoundingBox bbox = mb.raw().BoundingBox();
  d8test::Check(bbox.Min().DistanceTo(ON_3dPoint(0, 0, 0)) < 1e-12 && bbox.Max().DistanceTo(ON_3dPoint(4, 2, 2)) < 1e-12, "H7: the box mesh spans exactly [0,4] x [0,2] x [0,2]");
  const Brep sphere = Brep::Sphere(P(0, 0, 0), 2.0);
  Mesh ms = ExtractRenderMesh(sphere, 0.01);
  d8test::Check(ms.IsClosedManifold(), "the sphere render mesh is closed");
  double worst = 0.0, plane_min = 1e9;
  for (int i = 0; i < ms.VertexCount(); ++i) worst = std::max(worst, std::fabs(Vector3d(V(ms, i)).Length() - 2.0));
  for (int f = 0; f < ms.raw().m_F.Count(); ++f) {
    const ON_MeshFace& face = ms.raw().m_F[f];
    Vector3d n = ON_CrossProduct(V(ms, face.vi[1]) - V(ms, face.vi[0]), V(ms, face.vi[2]) - V(ms, face.vi[0]));
    if (n.Unitize()) plane_min = std::min(plane_min, std::fabs(n * Vector3d(V(ms, face.vi[0]))));
  }
  const double sphere_volume = 4.0 / 3.0 * kPi * 8.0;
  d8test::Check(worst < 1e-5, Msg("every vertex is on the sphere", worst).c_str());
  d8test::Check(SignedVolume(ms) < sphere_volume && Area(ms) < 16.0 * kPi, "the mesh is inscribed: volume and area are below the sphere's");
  d8test::Check(2.0 - plane_min <= 2.5 * 0.01, Msg("every face plane is within 2.5 x the tolerance of the sphere (measured)", 2.0 - plane_min).c_str());
  d8test::Check(SignedVolume(ms) > 0.97 * sphere_volume, Msg("the volume is above 97 percent of the sphere's", SignedVolume(ms) / sphere_volume).c_str());
  const double before = sphere.Volume();
  ms.raw().m_V[0] = ON_3fPoint(10.0f, 10.0f, 10.0f);
  d8test::Check(sphere.Volume() == before && std::fabs(before - sphere_volume) < 1e-5 * sphere_volume, "editing the mesh leaves the Brep (volume 32 pi / 3) alone");
  bool threw = false;
  try { ExtractRenderMesh(box, 0.0); } catch (const std::invalid_argument&) { threw = true; }
  d8test::Check(threw, "a non-positive chord tolerance is rejected");
  int bad_tol = 0;
  for (const double tol : {-0.5, std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity()}) {
    try { ExtractRenderMesh(box, tol); } catch (const std::invalid_argument&) { ++bad_tol; }
  }
  d8test::Check(bad_tol == 3, "H7: a negative, NaN or infinite chord tolerance is rejected");
  // H7: the chord tolerance option takes effect. At each of the tolerances 0.1, 0.01 and 0.002 the sphere mesh is closed, inscribed (every vertex at |p| = 2, volume below 4/3 pi 8),
  // every face plane stays within 2.5 x the tolerance of the sphere (the row's measured band), and the volume deficit stays below the sphere area times that band (16 pi x 2.5 tol);
  // a finer tolerance gives strictly more faces and a strictly larger volume.
  int previous_faces = 0;
  double previous_volume = 0.0;
  for (const double tol : {0.1, 0.01, 0.002}) {
    const Mesh m = ExtractRenderMesh(sphere, tol);
    double vertex_error = 0.0, gap = 1e9;
    for (int i = 0; i < m.VertexCount(); ++i) vertex_error = std::max(vertex_error, std::fabs(Vector3d(V(m, i)).Length() - 2.0));
    for (int f = 0; f < m.raw().m_F.Count(); ++f) {
      const ON_MeshFace& face = m.raw().m_F[f];
      Vector3d n = ON_CrossProduct(V(m, face.vi[1]) - V(m, face.vi[0]), V(m, face.vi[2]) - V(m, face.vi[0]));
      if (n.Unitize()) gap = std::min(gap, std::fabs(n * Vector3d(V(m, face.vi[0]))));
    }
    const double volume = SignedVolume(m);
    d8test::Check(m.IsClosedManifold() && vertex_error < 1e-5 && volume < sphere_volume, Msg("H7: the sphere mesh is closed and inscribed at this chord tolerance", tol).c_str());
    d8test::Check(2.0 - gap <= 2.5 * tol, Msg("H7: every face plane is within 2.5 x the chord tolerance", 2.0 - gap).c_str());
    d8test::Check(volume > sphere_volume - 16.0 * kPi * 2.5 * tol, Msg("H7: the volume deficit is below the sphere area times the band", sphere_volume - volume).c_str());
    d8test::Check(m.FaceCount() > previous_faces && volume > previous_volume, Msg("H7: a finer tolerance gives more faces and a larger volume", m.FaceCount()).c_str());
    previous_faces = m.FaceCount();
    previous_volume = volume;
  }
  // The extraction is a separate copy: two extractions share no vertex buffer and editing one leaves the other and the Brep alone.
  Mesh first = ExtractRenderMesh(sphere, 0.05), second = ExtractRenderMesh(sphere, 0.05);
  d8test::Check(first.raw().m_V.Array() != second.raw().m_V.Array() && first.VertexCount() == second.VertexCount(), "H7: two extractions own separate vertex buffers");
  const double second_volume = SignedVolume(second);
  first.raw().m_V[3] = ON_3fPoint(7.0f, 7.0f, 7.0f);
  d8test::Check(SignedVolume(second) == second_volume && sphere.Volume() == before, "H7: editing one extraction leaves the other and the Brep alone");
}

// SCULPT-0016 Init Face Sets (loose parts and flat regions): "Initialise face sets: every face gets the id of its connected part or of its flat region." Oracle by counting: two separate
// boxes (12 triangles each) are two loose parts: the face-set ids are 1 for the 12 faces of the first box and 2 for the 12 of the second; one box is one loose part, but by flat regions at 30
// degrees its six sides (two triangles each, 90 degrees apart) are six sets of 2 faces, and at 100 degrees (the 90 degree edges are crossed) one set. A strip of four quads folded by 10 degrees at
// each shared edge is one set at 12 degrees and four sets (ids 1 .. 4 in face order) at 5 degrees. A negative angle is rejected.
D8_EXTRA_TEST(Sq6GeoInitFaceSetsGroupsFacesByLoosePartsAndFlatRegions) {
  using dino8::kernel::FaceSetInit;
  using dino8::kernel::InitFaceSets;
  Mesh two = Box(0, 0, 0, 1, 1, 1);
  const Mesh other = Box(5, 5, 5, 6, 6, 6);
  const int base = two.VertexCount();
  for (int i = 0; i < other.VertexCount(); ++i) two.raw().m_V.Append(other.raw().m_V[i]);
  for (int f = 0; f < other.FaceCount(); ++f) {
    ON_MeshFace face = other.raw().m_F[f];
    for (int k = 0; k < 4; ++k) face.vi[k] += base;
    two.raw().m_F.Append(face);
  }
  const auto parts = InitFaceSets(two, FaceSetInit::LooseParts);
  int ones = 0, twos = 0;
  for (int i = 0; i < 12; ++i) ones += parts[static_cast<size_t>(i)] == 1 ? 1 : 0;
  for (int i = 12; i < 24; ++i) twos += parts[static_cast<size_t>(i)] == 2 ? 1 : 0;
  d8test::Check(parts.size() == 24 && ones == 12 && twos == 12, "two separate boxes are two loose parts with ids 1 and 2");
  const Mesh one = Box(0, 0, 0, 1, 1, 1);
  const auto single = InitFaceSets(one, FaceSetInit::LooseParts);
  d8test::Check(*std::max_element(single.begin(), single.end()) == 1 && *std::min_element(single.begin(), single.end()) == 1, "one box is one loose part");
  const auto sides = InitFaceSets(one, FaceSetInit::FlatRegions, 30.0);
  std::map<int, int> sizes;
  for (int id : sides) ++sizes[id];
  bool two_each = sizes.size() == 6;
  for (const auto& kv : sizes) two_each = two_each && kv.second == 2;
  d8test::Check(two_each, "at 30 degrees the six sides of a box are six sets of two triangles");
  const auto merged = InitFaceSets(one, FaceSetInit::FlatRegions, 100.0);
  d8test::Check(*std::max_element(merged.begin(), merged.end()) == 1, "at 100 degrees the 90 degree edges are crossed and the box is one set");
  // A strip of four quads folded about the lines x = i by 10 degrees each: the profile turns by `step` per segment.
  const double step = 10.0 * kPi / 180.0;
  Mesh strip;
  double x = 0.0, z = 0.0, angle = 0.0;
  strip.raw().m_V.Append(ON_3fPoint(0.0f, 0.0f, 0.0f));
  strip.raw().m_V.Append(ON_3fPoint(0.0f, 1.0f, 0.0f));
  for (int i = 1; i <= 4; ++i) {
    x += std::cos(angle);
    z += std::sin(angle);
    angle += step;
    strip.raw().m_V.Append(ON_3fPoint(float(x), 0.0f, float(z)));
    strip.raw().m_V.Append(ON_3fPoint(float(x), 1.0f, float(z)));
    ON_MeshFace f;
    f.vi[0] = 2 * (i - 1);
    f.vi[1] = 2 * i;
    f.vi[2] = 2 * i + 1;
    f.vi[3] = 2 * (i - 1) + 1;
    strip.raw().m_F.Append(f);
  }
  const auto gentle = InitFaceSets(strip, FaceSetInit::FlatRegions, 12.0), sharp = InitFaceSets(strip, FaceSetInit::FlatRegions, 5.0);
  d8test::Check(*std::max_element(gentle.begin(), gentle.end()) == 1, "four quads bent by 10 degrees at each edge are one set at 12 degrees");
  d8test::Check(*std::max_element(sharp.begin(), sharp.end()) == 4 && sharp[0] == 1 && sharp[3] == 4, "and four sets at 5 degrees");
  bool threw = false;
  try { InitFaceSets(one, FaceSetInit::FlatRegions, -1.0); } catch (const std::invalid_argument&) { threw = true; }
  d8test::Check(threw, "a negative angle is rejected");

  // H7 hardening. Full id vectors (not only their maxima), written from the box's face table: the triangles come in pairs per side in the order z = 0, z = 1, y = 0,
  // y = 1, x = 0, x = 1, so numbering by first face gives 1 1 2 2 3 3 4 4 5 5 6 6 at 30 degrees.
  using Ids = std::vector<int>;
  const Ids six_sets = {1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6};
  Ids want_two(24, 1);
  for (int i = 12; i < 24; ++i) want_two[static_cast<size_t>(i)] = 2;
  d8test::Check(parts == want_two, "H7: two boxes: faces 0..11 have the id 1 and faces 12..23 the id 2, exactly");
  d8test::Check(single == Ids(12, 1) && merged == Ids(12, 1), "H7: one box is the id 1 on all 12 faces, as loose part and at 100 degrees");
  d8test::Check(sides == six_sets, "H7: at 30 degrees the ids are 1 1 2 2 3 3 4 4 5 5 6 6 (the pairs on one side, numbered by first face)");
  d8test::Check(gentle == Ids(4, 1) && sharp == Ids({1, 2, 3, 4}), "H7: the strip is 1 1 1 1 at 12 degrees and 1 2 3 4 at 5 degrees");
  // The edge angle itself is inside ('at most'): the box edges are exactly 90 degrees, so 90 joins the six sides and 89.9 does not; angle 0 joins only coplanar faces.
  d8test::Check(InitFaceSets(one, FaceSetInit::FlatRegions, 90.0) == Ids(12, 1), "H7: an angle equal to the 90 degree edge angle crosses the edge (inclusive)");
  d8test::Check(InitFaceSets(one, FaceSetInit::FlatRegions, 89.9) == six_sets, "H7: 89.9 degrees does not cross the 90 degree edges");
  d8test::Check(InitFaceSets(one, FaceSetInit::FlatRegions, 0.0) == six_sets, "H7: angle 0 is legal and joins exactly the coplanar triangle pairs");
  // Numbering is by the first face of each set, not by the size or the last face: faces of two boxes interleaved give 1 2 1 2 ...
  Mesh woven = two;
  woven.raw().m_F.SetCount(0);
  for (int k = 0; k < 12; ++k) {
    woven.raw().m_F.Append(two.raw().m_F[k]);
    woven.raw().m_F.Append(two.raw().m_F[12 + k]);
  }
  Ids want_woven;
  for (int k = 0; k < 12; ++k) {
    want_woven.push_back(1);
    want_woven.push_back(2);
  }
  d8test::Check(InitFaceSets(woven, FaceSetInit::LooseParts) == want_woven, "H7: interleaved faces of two boxes are numbered 1 2 1 2 ... by their first face");
  // Two triangles folded back by 170 degrees at their shared edge (normals 170 degrees apart): one loose part (every manifold edge is crossed), two flat regions at 30 degrees.
  Mesh fold;
  const double back = 10.0 * kPi / 180.0;
  fold.raw().m_V.Append(ON_3fPoint(0.0f, 0.0f, 0.0f));
  fold.raw().m_V.Append(ON_3fPoint(1.0f, 0.0f, 0.0f));
  fold.raw().m_V.Append(ON_3fPoint(0.0f, 1.0f, 0.0f));
  fold.raw().m_V.Append(ON_3fPoint(0.0f, float(std::cos(back)), float(std::sin(back))));
  ON_MeshFace fa, fb;
  fa.vi[0] = 0; fa.vi[1] = 1; fa.vi[2] = 2; fa.vi[3] = 2;
  fb.vi[0] = 1; fb.vi[1] = 0; fb.vi[2] = 3; fb.vi[3] = 3;
  fold.raw().m_F.Append(fa);
  fold.raw().m_F.Append(fb);
  d8test::Check(InitFaceSets(fold, FaceSetInit::LooseParts) == Ids({1, 1}), "H7: a 170 degree crease is crossed by the loose-part rule");
  d8test::Check(InitFaceSets(fold, FaceSetInit::FlatRegions, 30.0) == Ids({1, 2}) && InitFaceSets(fold, FaceSetInit::FlatRegions, 165.0) == Ids({1, 2}) && InitFaceSets(fold, FaceSetInit::FlatRegions, 175.0) == Ids({1, 1}),
                "H7: the same fold is two flat regions at 30 and 165 degrees and one at 175 degrees");
  // Three triangles on one edge (a non-manifold edge, used by three faces) are not crossed, as documented: three sets in either mode.
  Mesh book;
  book.raw().m_V.Append(ON_3fPoint(0.0f, 0.0f, 0.0f));
  book.raw().m_V.Append(ON_3fPoint(1.0f, 0.0f, 0.0f));
  const float tips[3][3] = {{0.0f, 1.0f, 0.0f}, {0.0f, -1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}};
  for (int k = 0; k < 3; ++k) {
    book.raw().m_V.Append(ON_3fPoint(tips[k][0], tips[k][1], tips[k][2]));
    ON_MeshFace f;
    f.vi[0] = 0; f.vi[1] = 1; f.vi[2] = 2 + k; f.vi[3] = 2 + k;
    book.raw().m_F.Append(f);
  }
  d8test::Check(InitFaceSets(book, FaceSetInit::LooseParts) == Ids({1, 2, 3}) && InitFaceSets(book, FaceSetInit::FlatRegions, 180.0) == Ids({1, 2, 3}), "H7: faces on a non-manifold edge (three faces) are not joined");
  // Bad angles: NaN and infinity are rejected as well, for both modes; the loose-part mode rejects a negative angle too although it does not use it.
  int rejected = 0;
  for (const double bad : {std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity(), -0.5})
    for (const FaceSetInit mode : {FaceSetInit::FlatRegions, FaceSetInit::LooseParts}) {
      try { InitFaceSets(one, mode, bad); } catch (const std::invalid_argument&) { ++rejected; }
    }
  d8test::Check(rejected == 6, "H7: NaN, infinite and negative angles are rejected in both modes");
}
