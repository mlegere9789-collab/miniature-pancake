// Register rows of the mesh-subd-sculpt factory (mesh part), squad 6 geometry. Every oracle is a closed form or a counting argument
// written in the comment above its test, before the code under test is looked at: the volume of a pyramid scaled linearly to its apex,
// the shoelace area of a polygon, Euler's formula and the formula 2 n - 2 - h for the triangles of a point set, the empty-circle
// definition of a Delaunay triangulation, edge lengths of 3-4-5 and equilateral triangles, and the divergence theorem applied to a
// hand-listed face table. Each test names the Register row it supports and has negative controls.
#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/geom_ops.h"
#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_edit.h"
#include "dino8/kernel/point_cloud.h"
#include "test_registry.h"

namespace {

using dino8::kernel::Mesh;
using dino8::kernel::Point3d;
using dino8::kernel::Vector3d;

const double kPi = 3.14159265358979323846;

std::string Msg(const std::string& what, double v) { return what + " (" + std::to_string(v) + ")"; }

struct Face {
  std::vector<int> v;
};

std::vector<Face> FacesOf(const Mesh& m) {
  std::vector<Face> out;
  const ON_Mesh& r = m.raw();
  for (int i = 0; i < r.m_F.Count(); ++i) {
    const ON_MeshFace& f = r.m_F[i];
    Face g;
    g.v = {f.vi[0], f.vi[1], f.vi[2]};
    if (f.IsQuad()) g.v.push_back(f.vi[3]);
    out.push_back(g);
  }
  return out;
}

Point3d V(const Mesh& m, int i) {
  const ON_3fPoint& p = m.raw().m_V[i];
  return Point3d(p.x, p.y, p.z);
}

// Edge counts straight from the faces: undirected edge -> number of faces that use it.
std::map<std::pair<int, int>, int> EdgeUse(const Mesh& m) {
  std::map<std::pair<int, int>, int> use;
  for (const Face& f : FacesOf(m))
    for (size_t k = 0; k < f.v.size(); ++k) {
      const int a = f.v[k], b = f.v[(k + 1) % f.v.size()];
      ++use[{std::min(a, b), std::max(a, b)}];
    }
  return use;
}

// Divergence theorem written out: volume = sum over triangles (fan-split quads) of p0 . (p1 x p2) / 6.
double SignedVolume(const Mesh& m) {
  double vol = 0.0;
  for (const Face& f : FacesOf(m))
    for (size_t k = 1; k + 1 < f.v.size(); ++k) {
      const Vector3d a(V(m, f.v[0])), b(V(m, f.v[k])), c(V(m, f.v[k + 1]));
      vol += a * ON_CrossProduct(b, c) / 6.0;
    }
  return vol;
}

double SurfaceArea(const Mesh& m) {
  double area = 0.0;
  for (const Face& f : FacesOf(m))
    for (size_t k = 1; k + 1 < f.v.size(); ++k) {
      const Vector3d a = V(m, f.v[k]) - V(m, f.v[0]), b = V(m, f.v[k + 1]) - V(m, f.v[0]);
      area += 0.5 * ON_CrossProduct(a, b).Length();
    }
  return area;
}

void AddTri(Mesh& m, int a, int b, int c) {
  ON_MeshFace f;
  f.vi[0] = a;
  f.vi[1] = b;
  f.vi[2] = c;
  f.vi[3] = c;
  m.raw().m_F.Append(f);
}
void AddQuad(Mesh& m, int a, int b, int c, int d) {
  ON_MeshFace f;
  f.vi[0] = a;
  f.vi[1] = b;
  f.vi[2] = c;
  f.vi[3] = d;
  m.raw().m_F.Append(f);
}
int AddV(Mesh& m, double x, double y, double z) {
  m.raw().m_V.Append(ON_3fPoint(float(x), float(y), float(z)));
  return m.raw().m_V.Count() - 1;
}

// Quad cube of side 2 centred on the origin: vertex index = x + 2 y + 4 z with coordinates -1 / +1; outward quads.
Mesh QuadCube() {
  Mesh m;
  for (int z = 0; z < 2; ++z)
    for (int y = 0; y < 2; ++y)
      for (int x = 0; x < 2; ++x) AddV(m, x ? 1 : -1, y ? 1 : -1, z ? 1 : -1);
  AddQuad(m, 0, 2, 3, 1);  // z = -1, normal -z
  AddQuad(m, 4, 5, 7, 6);  // z = +1
  AddQuad(m, 0, 1, 5, 4);  // y = -1
  AddQuad(m, 2, 6, 7, 3);  // y = +1
  AddQuad(m, 0, 4, 6, 2);  // x = -1
  AddQuad(m, 1, 3, 7, 5);  // x = +1
  return m;
}

}  // namespace

// MESH-0043 MeshCone: "Create a mesh cone with vertical and radial face counts." Oracle, derived before running the code:
// with `vertical` rows and `radial` faces around, a ring k carries `radial` vertices, plus one apex and one base-centre vertex, so
// V = radial * vertical + 2; the faces are radial * (vertical - 1) quads, radial apex triangles and radial base triangles, so
// F = radial * (vertical + 1); a closed sphere-like surface has V - E + F = 2, so E = V + F - 2, and the test counts the edges from the
// faces (each of the E edges must be used by exactly two faces). A horizontal section at height z is the regular radial-gon scaled by
// (1 - z / height), so the volume is (1/3) * (radial / 2) R^2 sin(2 pi / radial) * height exactly (a pyramid over the inscribed
// polygon), and the area is the polygon (base) plus radial isosceles triangles of chord 2 R sin(pi / radial) and slant
// sqrt(height^2 + (R cos(pi / radial))^2).
D8_EXTRA_TEST(Sq6GeoMeshConeHasTheVerticalAndRadialCountsAndTheClosedFormVolumeAndArea) {
  using dino8::kernel::MakeConeMeshByCounts;
  const struct { int vertical, radial; double R, H; } cases[] = {{3, 8, 2.0, 3.0}, {1, 3, 1.5, 2.0}, {5, 12, 0.75, 4.0}};
  for (const auto& c : cases) {
    const Mesh m = MakeConeMeshByCounts(c.vertical, c.radial, c.R, c.H, true);
    const int Vn = c.radial * c.vertical + 2, Fn = c.radial * (c.vertical + 1);
    d8test::Check(m.VertexCount() == Vn && m.FaceCount() == Fn, Msg("vertex and face counts radial * vertical + 2 and radial * (vertical + 1)", m.VertexCount() * 1000 + m.FaceCount()).c_str());
    const auto use = EdgeUse(m);
    bool two = true;
    for (const auto& e : use) two = two && e.second == 2;
    d8test::Check(static_cast<int>(use.size()) == Vn + Fn - 2 && two, "Euler: E = V + F - 2 and every edge is used by exactly two faces");
    const double polygon = 0.5 * c.radial * c.R * c.R * std::sin(2.0 * kPi / c.radial);
    const double volume = polygon * c.H / 3.0;
    const double chord = 2.0 * c.R * std::sin(kPi / c.radial), apothem = c.R * std::cos(kPi / c.radial);
    const double area = polygon + c.radial * 0.5 * chord * std::sqrt(c.H * c.H + apothem * apothem);
    d8test::Check(std::fabs(SignedVolume(m) - volume) < 1e-5 * volume, Msg("volume equals the closed form (outward winding gives a positive sign)", SignedVolume(m) - volume).c_str());
    d8test::Check(std::fabs(SurfaceArea(m) - area) < 1e-5 * area, Msg("area equals the closed form", SurfaceArea(m) - area).c_str());
    bool rings = true;
    for (int k = 0; k < c.vertical; ++k)
      for (int i = 0; i < c.radial; ++i) {
        const Point3d p = V(m, k * c.radial + i);
        rings = rings && std::fabs(std::hypot(p.x, p.y) - c.R * (1.0 - double(k) / c.vertical)) < 1e-5 && std::fabs(p.z - c.H * k / c.vertical) < 1e-5;
      }
    d8test::Check(rings, "ring k sits at radius R (1 - k / vertical) and height H k / vertical");
  }
  // H7: "faces are wound outward" and the base cap faces -z. Every directed edge is used once and its reverse once (a consistently oriented closed surface), every face normal (right-hand rule of
  // the corner order) points away from the interior point (0, 0, H/4) of the convex cone, and the cap triangles have the normal -z exactly.
  for (const auto& c : cases) {
    const Mesh m = MakeConeMeshByCounts(c.vertical, c.radial, c.R, c.H, true);
    std::map<std::pair<int, int>, int> directed;
    bool outward = true, cap_down = true;
    int cap_faces = 0;
    for (const Face& f : FacesOf(m)) {
      for (size_t k = 0; k < f.v.size(); ++k) ++directed[{f.v[k], f.v[(k + 1) % f.v.size()]}];
      const Vector3d n = ON_CrossProduct(V(m, f.v[1]) - V(m, f.v[0]), V(m, f.v[2]) - V(m, f.v[0]));
      Point3d mid(0, 0, 0);
      for (int v : f.v) mid += V(m, v);
      mid /= static_cast<double>(f.v.size());
      outward = outward && n * (mid - Point3d(0, 0, 0.25 * c.H)) > 0.0;
      if (std::fabs(mid.z) < 1e-9 && std::fabs(V(m, f.v[0]).z) < 1e-9 && std::fabs(V(m, f.v[1]).z) < 1e-9 && std::fabs(V(m, f.v[2]).z) < 1e-9) {
        ++cap_faces;
        Vector3d u = n;
        u.Unitize();
        cap_down = cap_down && std::fabs(u.x) < 1e-6 && std::fabs(u.y) < 1e-6 && u.z < -0.999999;
      }
    }
    bool paired = true;
    for (const auto& e : directed) paired = paired && e.second == 1 && directed.count({e.first.second, e.first.first}) == 1;
    d8test::Check(paired, "H7: every directed edge is used once and its reverse once (a consistently oriented closed surface)");
    d8test::Check(outward, "H7: every face normal points away from the inside of the cone");
    d8test::Check(cap_faces == c.radial && cap_down, "H7: the base cap is radial triangles with the normal -z");
  }
  // Negative controls: other counts give other counts and without the cap the base is open (radial naked edges).
  const Mesh open = MakeConeMeshByCounts(3, 8, 2.0, 3.0, false);
  int naked = 0;
  for (const auto& e : EdgeUse(open)) naked += e.second == 1 ? 1 : 0;
  d8test::Check(open.FaceCount() == 8 * 3 && naked == 8, "without the base cap there are radial * vertical faces and radial naked edges");
  d8test::Check(MakeConeMeshByCounts(4, 8, 2.0, 3.0).FaceCount() != MakeConeMeshByCounts(3, 8, 2.0, 3.0).FaceCount(), "a different vertical count gives a different face count");
  bool threw = false;
  try { MakeConeMeshByCounts(0, 8, 1.0, 1.0); } catch (const std::invalid_argument&) { threw = true; }
  bool threw2 = false;
  try { MakeConeMeshByCounts(2, 2, 1.0, 1.0); } catch (const std::invalid_argument&) { threw2 = true; }
  d8test::Check(threw && threw2, "zero rows and fewer than three faces around are rejected");
  // H7: the radius and the height must each be positive and finite: 0, -1, NaN and infinity are rejected for either one.
  int bad_dims = 0;
  for (const double v : {0.0, -1.0, std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity()}) {
    try { MakeConeMeshByCounts(2, 8, v, 1.0); } catch (const std::invalid_argument&) { ++bad_dims; }
    try { MakeConeMeshByCounts(2, 8, 1.0, v); } catch (const std::invalid_argument&) { ++bad_dims; }
  }
  d8test::Check(bad_dims == 8, "H7: a radius or a height of 0, -1, NaN or infinity is rejected");
}

// MESH-0053 MeshPolyline: "Create a mesh from a closed polyline." Oracle: an L-shaped polygon with the corners (0,0) (4,0) (4,2) (2,2)
// (2,4) (0,4) has the shoelace area 16 - 4 = 12 (its convex hull would be 14), and n - 2 = 4 triangles. It is placed in the tilted plane
// spanned by the orthonormal frame e1 = (1,2,2)/3, e2 = (2,1,-2)/3 (e3 = e1 x e2 = (-2,2,-1)/3) shifted by (1,1,1), so a mesh that
// ignored the plane would get the area wrong. Counter-clockwise corners give triangles with normal e3, clockwise corners the opposite.
D8_EXTRA_TEST(Sq6GeoMeshFromClosedPolylineGivesTheShoelaceAreaWithTheCornersAsVertices) {
  using dino8::kernel::MeshFromClosedPolyline;
  const Vector3d e1(1.0 / 3, 2.0 / 3, 2.0 / 3), e2(2.0 / 3, 1.0 / 3, -2.0 / 3), e3(-2.0 / 3, 2.0 / 3, -1.0 / 3);
  const double L[6][2] = {{0, 0}, {4, 0}, {4, 2}, {2, 2}, {2, 4}, {0, 4}};
  std::vector<Point3d> ccw;
  for (const auto& q : L) ccw.push_back(Point3d(1, 1, 1) + q[0] * e1 + q[1] * e2);
  const Mesh m = MeshFromClosedPolyline(ccw);
  d8test::Check(m.VertexCount() == 6 && m.FaceCount() == 4, "six corner vertices and n - 2 = 4 triangles");
  double dev = 0.0;
  for (int i = 0; i < 6; ++i) dev = std::max(dev, V(m, i).DistanceTo(ccw[static_cast<size_t>(i)]));
  d8test::Check(dev < 2e-6, Msg("the vertices are the polyline's corners", dev).c_str());
  d8test::Check(std::fabs(SurfaceArea(m) - 12.0) < 1e-5, Msg("area is the shoelace area 12, not the hull area 14", SurfaceArea(m) - 12.0).c_str());
  bool up = true;
  for (const Face& f : FacesOf(m)) {
    const Vector3d n = ON_CrossProduct(V(m, f.v[1]) - V(m, f.v[0]), V(m, f.v[2]) - V(m, f.v[0]));
    up = up && n * e3 > 0.0 && std::fabs(n.Length() - n * e3) < 1e-5;
  }
  d8test::Check(up, "every triangle lies in the plane with the normal e3 (right-hand rule of the polyline)");
  std::vector<Point3d> cw(ccw.rbegin(), ccw.rend());
  const Mesh back = MeshFromClosedPolyline(cw);
  bool down = back.FaceCount() == 4 && std::fabs(SurfaceArea(back) - 12.0) < 1e-5;
  for (const Face& f : FacesOf(back)) down = down && ON_CrossProduct(V(back, f.v[1]) - V(back, f.v[0]), V(back, f.v[2]) - V(back, f.v[0])) * e3 < 0.0;
  d8test::Check(down, "the reversed polyline gives the same area with the opposite normal");
  // A closing repeat of the first corner is dropped.
  std::vector<Point3d> closed = ccw;
  closed.push_back(ccw.front());
  d8test::Check(MeshFromClosedPolyline(closed).FaceCount() == 4, "a repeated first corner at the end is dropped");
  // Negative controls: a corner lifted out of the plane, a bow-tie, and too few corners are rejected.
  std::vector<Point3d> bent = ccw;
  bent[3] += 0.5 * e3;
  bool bent_throws = false, bow_throws = false, few_throws = false;
  try { MeshFromClosedPolyline(bent); } catch (const std::invalid_argument&) { bent_throws = true; }
  try { MeshFromClosedPolyline({Point3d(0, 0, 0), Point3d(2, 2, 0), Point3d(2, 0, 0), Point3d(0, 2, 0)}); } catch (const std::invalid_argument&) { bow_throws = true; }
  try { MeshFromClosedPolyline({Point3d(0, 0, 0), Point3d(1, 0, 0)}); } catch (const std::invalid_argument&) { few_throws = true; }
  d8test::Check(bent_throws, "a non-planar polyline is rejected");
  d8test::Check(bow_throws, "a self-crossing bow-tie outline is rejected");
  d8test::Check(few_throws, "fewer than three corners are rejected");
  // H7 hardening. A closed input (first corner repeated) gives exactly the six corners as vertices (the repeat is not a vertex); a zero-area outline (three corners on a line) and an outline that returns
  // to itself with two distinct corners are rejected; exactly three corners give one triangle with the right-hand normal: (0,0,0) (2,0,0) (0,3,0) has the area 3 and the normal +z.
  const Mesh closed_mesh = MeshFromClosedPolyline(closed);
  d8test::Check(closed_mesh.VertexCount() == 6 && closed_mesh.FaceCount() == 4, "H7: a closed input has the six corners as vertices and 4 triangles");
  int degenerate = 0;
  try { MeshFromClosedPolyline({Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(2, 0, 0)}); } catch (const std::invalid_argument&) { ++degenerate; }
  try { MeshFromClosedPolyline({Point3d(0, 0, 0), Point3d(1, 1, 1), Point3d(0, 0, 0)}); } catch (const std::invalid_argument&) { ++degenerate; }
  try { MeshFromClosedPolyline({Point3d(0, 0, 0), Point3d(1, 1, 1), Point3d(2, 2, 2), Point3d(3, 3, 3)}); } catch (const std::invalid_argument&) { ++degenerate; }
  d8test::Check(degenerate == 3, "H7: collinear corners and a polyline that returns to its start are rejected");
  const Mesh tri = MeshFromClosedPolyline({Point3d(0, 0, 0), Point3d(2, 0, 0), Point3d(0, 3, 0)});
  d8test::Check(tri.VertexCount() == 3 && tri.FaceCount() == 1 && std::fabs(SurfaceArea(tri) - 3.0) < 1e-6 && ON_CrossProduct(V(tri, tri.raw().m_F[0].vi[1]) - V(tri, tri.raw().m_F[0].vi[0]), V(tri, tri.raw().m_F[0].vi[2]) - V(tri, tri.raw().m_F[0].vi[0])).z > 0.0, "H7: three corners give one triangle of area 3 with the normal +z");
  // The planarity tolerance is a parameter: a corner 0.01 above the plane is accepted at the tolerance 0.05 and rejected at the default 1e-6.
  std::vector<Point3d> slight = {Point3d(0, 0, 0), Point3d(2, 0, 0), Point3d(2, 2, 0.01), Point3d(0, 2, 0)};
  bool slight_default = false;
  try { MeshFromClosedPolyline(slight); } catch (const std::invalid_argument&) { slight_default = true; }
  d8test::Check(slight_default && MeshFromClosedPolyline(slight, 0.05).FaceCount() == 2, "H7: a corner 0.01 off the plane is refused by default and accepted with the tolerance 0.05");
}

// MESH-0048 MeshFromPoints: "Create a mesh from point objects or point clouds." Oracle: the Delaunay triangulation is DEFINED by the
// empty-circle property (no point strictly inside the circumcircle of any triangle), and for n distinct points of which h lie on the
// boundary of the convex hull there are exactly 2 n - 2 - h triangles tiling the hull. The point set: the corners of the box
// [0,4] x [0,3], the point (2,0) on a hull edge, and three interior points (1,1), (3,1.5), (2,2.2): n = 8, h = 5, so 9 triangles; the
// hull area is 12. Heights z = x + y must survive. The same points as a PointCloud give the same count.
D8_EXTRA_TEST(Sq6GeoMeshFromPointsIsTheEmptyCircleTriangulationOfTheHull) {
  using dino8::kernel::MeshFromPoints;
  const double xy[8][2] = {{0, 0}, {4, 0}, {4, 3}, {0, 3}, {2, 0}, {1, 1}, {3, 1.5}, {2, 2.2}};
  std::vector<Point3d> pts;
  for (const auto& q : xy) pts.push_back(Point3d(q[0], q[1], q[0] + q[1]));
  const Mesh m = MeshFromPoints(pts);
  d8test::Check(m.VertexCount() == 8 && m.FaceCount() == 9, Msg("8 vertices and 2 n - 2 - h = 9 triangles", m.FaceCount()).c_str());
  double projected = 0.0;
  bool empty_circle = true, up = true, heights = true;
  for (int i = 0; i < 8; ++i) heights = heights && std::fabs(V(m, i).z - (xy[i][0] + xy[i][1])) < 1e-5;
  for (const Face& f : FacesOf(m)) {
    const double ax = V(m, f.v[0]).x, ay = V(m, f.v[0]).y, bx = V(m, f.v[1]).x, by = V(m, f.v[1]).y, cx = V(m, f.v[2]).x, cy = V(m, f.v[2]).y;
    const double area2 = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
    up = up && area2 > 0.0;
    projected += 0.5 * area2;
    // Circumcentre by the textbook formula; every other point must be at least as far from it as the corners.
    const double d = 2.0 * (ax * (by - cy) + bx * (cy - ay) + cx * (ay - by));
    const double ux = ((ax * ax + ay * ay) * (by - cy) + (bx * bx + by * by) * (cy - ay) + (cx * cx + cy * cy) * (ay - by)) / d;
    const double uy = ((ax * ax + ay * ay) * (cx - bx) + (bx * bx + by * by) * (ax - cx) + (cx * cx + cy * cy) * (bx - ax)) / d;
    const double r2 = (ax - ux) * (ax - ux) + (ay - uy) * (ay - uy);
    for (int i = 0; i < 8; ++i)
      if (std::find(f.v.begin(), f.v.end(), i) == f.v.end()) {
        const double dx = V(m, i).x - ux, dy = V(m, i).y - uy;
        empty_circle = empty_circle && dx * dx + dy * dy >= r2 * (1.0 - 1e-6);
      }
  }
  d8test::Check(std::fabs(projected - 12.0) < 1e-5, Msg("the triangles tile the hull: total area 12", projected - 12.0).c_str());
  d8test::Check(empty_circle, "no input point lies inside the circumcircle of a triangle (Delaunay)");
  d8test::Check(up && heights, "triangles are counter-clockwise seen from +z and the heights z = x + y are kept");
  bool in_order = true;
  for (int i = 0; i < 8; ++i) in_order = in_order && std::fabs(V(m, i).x - xy[i][0]) < 1e-6 && std::fabs(V(m, i).y - xy[i][1]) < 1e-6;
  d8test::Check(in_order, "H7: the vertices are the input points in input order");
  {
    std::vector<Point3d> dup = pts;
    dup.push_back(Point3d(xy[0][0], xy[0][1], 99.0));  // a second point at the (x, y) of point 0 is merged into it
    const Mesh dm = MeshFromPoints(dup);
    d8test::Check(dm.VertexCount() == 8 && dm.FaceCount() == 9 && std::fabs(V(dm, 0).z) < 1e-6, "H7: a duplicate (x, y) location is merged into the first point");
  }
  dino8::kernel::PointCloud cloud;
  for (const Point3d& p : pts) cloud.AppendPoint(p);
  d8test::Check(MeshFromPoints(cloud).FaceCount() == 9, "the same points as a point cloud give the same nine triangles");
  // A scatter of 60 pseudo-random points (linear congruential generator): the same properties hold in general position, with the hull found here by gift wrapping.
  {
    std::vector<Point3d> scatter;
    unsigned long long state = 12345ULL;
    const auto next = [&state]() {
      state = state * 6364136223846793005ULL + 1442695040888963407ULL;
      return double((state >> 33) & 0xFFFFFF) / double(0x1000000) * 10.0;
    };
    for (int i = 0; i < 60; ++i) {
      const double x = next(), y = next();
      scatter.push_back(Point3d(x, y, 0.0));
    }
    const Mesh sm = MeshFromPoints(scatter);
    // hull by gift wrapping: start at the leftmost point, always turn to the most clockwise point
    size_t start = 0;
    for (size_t i = 1; i < scatter.size(); ++i)
      if (scatter[i].x < scatter[start].x) start = i;
    std::vector<size_t> hull;
    size_t cur = start;
    do {
      hull.push_back(cur);
      size_t nxt = (cur + 1) % scatter.size();
      for (size_t i = 0; i < scatter.size(); ++i) {
        const double cr = (scatter[nxt].x - scatter[cur].x) * (scatter[i].y - scatter[cur].y) - (scatter[nxt].y - scatter[cur].y) * (scatter[i].x - scatter[cur].x);
        if (cr < 0) nxt = i;
      }
      cur = nxt;
    } while (cur != start && hull.size() <= scatter.size());
    double hull_area = 0.0;
    for (size_t i = 0; i < hull.size(); ++i) {
      const Point3d &a = scatter[hull[i]], &b = scatter[hull[(i + 1) % hull.size()]];
      hull_area += 0.5 * (a.x * b.y - b.x * a.y);
    }
    // H7: the mesh stores single-precision vertices, so the hull area of the stored vertices (same gift wrapping order, the vertices are the input points in input order) is compared at 1e-9.
    double stored_hull_area = 0.0;
    for (size_t i = 0; i < hull.size(); ++i) {
      const Point3d a = V(sm, static_cast<int>(hull[i])), b = V(sm, static_cast<int>(hull[(i + 1) % hull.size()]));
      stored_hull_area += 0.5 * (a.x * b.y - b.x * a.y);
    }
    d8test::Check(sm.FaceCount() == 2 * 60 - 2 - int(hull.size()), Msg("60 scattered points give 2 n - 2 - h triangles", double(sm.FaceCount())).c_str());
    double tri_area = 0.0;
    bool delaunay = true;
    for (const Face& f : FacesOf(sm)) {
      const double ax = V(sm, f.v[0]).x, ay = V(sm, f.v[0]).y, bx = V(sm, f.v[1]).x, by = V(sm, f.v[1]).y, cx = V(sm, f.v[2]).x, cy = V(sm, f.v[2]).y;
      const double area2 = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
      tri_area += 0.5 * area2;
      const double d = 2.0 * (ax * (by - cy) + bx * (cy - ay) + cx * (ay - by));
      const double ux = ((ax * ax + ay * ay) * (by - cy) + (bx * bx + by * by) * (cy - ay) + (cx * cx + cy * cy) * (ay - by)) / d;
      const double uy = ((ax * ax + ay * ay) * (cx - bx) + (bx * bx + by * by) * (ax - cx) + (cx * cx + cy * cy) * (bx - ax)) / d;
      const double r2 = (ax - ux) * (ax - ux) + (ay - uy) * (ay - uy);
      for (int i = 0; i < sm.VertexCount(); ++i)
        if (i != f.v[0] && i != f.v[1] && i != f.v[2]) delaunay = delaunay && (V(sm, i).x - ux) * (V(sm, i).x - ux) + (V(sm, i).y - uy) * (V(sm, i).y - uy) >= r2 * (1.0 - 1e-5);
    }
    d8test::Check(std::fabs(tri_area - hull_area) < 1e-4 && delaunay, Msg("the scatter is tiled exactly over its hull, with empty circles", tri_area - hull_area).c_str());
    d8test::Check(std::fabs(tri_area - stored_hull_area) < 1e-9, Msg("H7: the triangles tile the hull of the stored vertices to 1e-9", tri_area - stored_hull_area).c_str());
    d8test::Check(std::fabs(stored_hull_area - hull_area) < 1e-5, "H7: the single-precision hull is within the row's 1e-5 of the input hull");
    bool empty6 = true;
    for (const Face& f : FacesOf(sm)) {
      const double ax = V(sm, f.v[0]).x, ay = V(sm, f.v[0]).y, bx = V(sm, f.v[1]).x, by = V(sm, f.v[1]).y, cx = V(sm, f.v[2]).x, cy = V(sm, f.v[2]).y;
      const double d = 2.0 * (ax * (by - cy) + bx * (cy - ay) + cx * (ay - by));
      const double ux = ((ax * ax + ay * ay) * (by - cy) + (bx * bx + by * by) * (cy - ay) + (cx * cx + cy * cy) * (ay - by)) / d;
      const double uy = ((ax * ax + ay * ay) * (cx - bx) + (bx * bx + by * by) * (ax - cx) + (cx * cx + cy * cy) * (bx - ax)) / d;
      const double r2 = (ax - ux) * (ax - ux) + (ay - uy) * (ay - uy);
      for (int i = 0; i < sm.VertexCount(); ++i)
        if (i != f.v[0] && i != f.v[1] && i != f.v[2]) empty6 = empty6 && (V(sm, i).x - ux) * (V(sm, i).x - ux) + (V(sm, i).y - uy) * (V(sm, i).y - uy) >= r2 * (1.0 - 1e-6);
    }
    d8test::Check(empty6, "H7: the empty-circle property holds at the row's 1e-6 relative");
  }
  // Negative controls: a 4 x 3 grid (n = 12, h = 10) has 2 n - 2 - h = 12 triangles of total area 6, a wrong count for the set above;
  // collinear points and fewer than three points are rejected.
  std::vector<Point3d> grid;
  for (int i = 0; i < 4; ++i)
    for (int j = 0; j < 3; ++j) grid.push_back(Point3d(i, j, 0));
  const Mesh gm = MeshFromPoints(grid);
  d8test::Check(gm.FaceCount() == 12 && std::fabs(SurfaceArea(gm) - 6.0) < 1e-5, "a 4 x 3 grid gives 2 * 12 - 2 - 10 = 12 triangles of total area 6");
  bool line = false, two = false;
  try { MeshFromPoints({Point3d(0, 0, 0), Point3d(1, 1, 0), Point3d(2, 2, 0), Point3d(3, 3, 5)}); } catch (const std::invalid_argument&) { line = true; }
  try { MeshFromPoints({Point3d(0, 0, 0), Point3d(1, 1, 0)}); } catch (const std::invalid_argument&) { two = true; }
  d8test::Check(line && two, "collinear points and two points are rejected");
  bool nan_point = false;
  try { MeshFromPoints({Point3d(0, 0, 0), Point3d(1, std::nan(""), 0), Point3d(2, 1, 0), Point3d(0, 2, 0)}); } catch (const std::invalid_argument&) { nan_point = true; }
  d8test::Check(nan_point, "H7: a point with a NaN coordinate is rejected");
  // H7 hardening. Points that are nearly cocircular (24 points on a circle of radius 5 with a deterministic radial jitter of up to 1e-4 relative, taken from a linear congruential generator): the empty-circle
  // property must hold for every triangle to 1e-6 relative, with 2 n - 2 - h = 22 triangles (all 24 points are on the hull), tiling the polygon of the points (shoelace area).
  {
    std::vector<Point3d> ring;
    unsigned long long st = 4242ULL;
    for (int i = 0; i < 24; ++i) {
      st = st * 6364136223846793005ULL + 1442695040888963407ULL;
      const double jitter = (double((st >> 40) & 0xFFFF) / 65535.0 - 0.5) * 2e-4;
      const double a = 2.0 * kPi * i / 24.0 + 0.1;
      ring.push_back(Point3d(5.0 * (1.0 + jitter) * std::cos(a), 5.0 * (1.0 + jitter) * std::sin(a), 0.0));
    }
    const Mesh rm = MeshFromPoints(ring);
    d8test::Check(rm.FaceCount() == 22, Msg("H7: 24 near-cocircular points on the hull give 22 triangles", rm.FaceCount()).c_str());
    bool ring_empty = true;
    double ring_area = 0.0, poly_area = 0.0;
    for (const Face& f : FacesOf(rm)) {
      const double ax = V(rm, f.v[0]).x, ay = V(rm, f.v[0]).y, bx = V(rm, f.v[1]).x, by = V(rm, f.v[1]).y, cx = V(rm, f.v[2]).x, cy = V(rm, f.v[2]).y;
      const double d = 2.0 * (ax * (by - cy) + bx * (cy - ay) + cx * (ay - by));
      const double ux = ((ax * ax + ay * ay) * (by - cy) + (bx * bx + by * by) * (cy - ay) + (cx * cx + cy * cy) * (ay - by)) / d;
      const double uy = ((ax * ax + ay * ay) * (cx - bx) + (bx * bx + by * by) * (ax - cx) + (cx * cx + cy * cy) * (bx - ax)) / d;
      const double r2 = (ax - ux) * (ax - ux) + (ay - uy) * (ay - uy);
      ring_area += 0.5 * ((bx - ax) * (cy - ay) - (by - ay) * (cx - ax));
      for (int i = 0; i < rm.VertexCount(); ++i)
        if (i != f.v[0] && i != f.v[1] && i != f.v[2]) ring_empty = ring_empty && (V(rm, i).x - ux) * (V(rm, i).x - ux) + (V(rm, i).y - uy) * (V(rm, i).y - uy) >= r2 * (1.0 - 1e-6);
    }
    for (int i = 0; i < 24; ++i) poly_area += 0.5 * (V(rm, i).x * V(rm, (i + 1) % 24).y - V(rm, (i + 1) % 24).x * V(rm, i).y);
    d8test::Check(ring_empty, "H7: no point of the near-cocircular ring is inside the circumcircle of a triangle (1e-6 relative)");
    d8test::Check(std::fabs(ring_area - poly_area) < 1e-9, Msg("H7: the triangles tile the polygon of the points", ring_area - poly_area).c_str());
  }
  // H7: a deterministic sweep over 600 subsets of the 5 x 5 integer grid (many collinear and cocircular points, shuffled order): the triangle count is 2 n - 2 - h (h counts the points on the boundary of
  // the hull, corners and points on edges, by exact integer arithmetic), the triangles are counter-clockwise, tile the hull (area from the integer hull) and are empty-circle triangles.
  {
    unsigned long long gs = 99ULL;
    const auto grnd = [&gs](int n) {
      gs = gs * 6364136223846793005ULL + 1442695040888963407ULL;
      return int((gs >> 33) % static_cast<unsigned long long>(n));
    };
    const auto cr = [](long ox, long oy, long ax, long ay, long bx, long by) { return (ax - ox) * (by - oy) - (ay - oy) * (bx - ox); };
    int swept = 0, wrong = 0;
    for (int c = 0; c < 600; ++c) {
      std::set<std::pair<int, int>> chosen;
      const int n = 4 + grnd(8);
      while (static_cast<int>(chosen.size()) < n) chosen.insert({grnd(5), grnd(5)});
      std::vector<std::pair<int, int>> v(chosen.begin(), chosen.end());
      for (int i = static_cast<int>(v.size()) - 1; i > 0; --i) std::swap(v[static_cast<size_t>(i)], v[static_cast<size_t>(grnd(i + 1))]);
      std::vector<std::pair<int, int>> sorted(v);
      std::sort(sorted.begin(), sorted.end());
      std::vector<std::pair<int, int>> hull(2 * sorted.size());
      size_t k = 0;
      for (size_t i = 0; i < sorted.size(); ++i) {
        while (k >= 2 && cr(hull[k - 2].first, hull[k - 2].second, hull[k - 1].first, hull[k - 1].second, sorted[i].first, sorted[i].second) <= 0) --k;
        hull[k++] = sorted[i];
      }
      for (size_t i = sorted.size() - 1, t = k + 1; i > 0; --i) {
        while (k >= t && cr(hull[k - 2].first, hull[k - 2].second, hull[k - 1].first, hull[k - 1].second, sorted[i - 1].first, sorted[i - 1].second) <= 0) --k;
        hull[k++] = sorted[i - 1];
      }
      hull.resize(k - 1);
      if (hull.size() < 3) continue;
      long twice_area = 0;
      for (size_t i = 0; i < hull.size(); ++i) twice_area += hull[i].first * hull[(i + 1) % hull.size()].second - hull[(i + 1) % hull.size()].first * hull[i].second;
      int on_boundary = 0;
      for (const auto& p : v) {
        bool on = false;
        for (size_t i = 0; i < hull.size(); ++i) {
          const auto a = hull[i], b = hull[(i + 1) % hull.size()];
          on = on || (cr(a.first, a.second, b.first, b.second, p.first, p.second) == 0 && std::min(a.first, b.first) <= p.first && p.first <= std::max(a.first, b.first) && std::min(a.second, b.second) <= p.second && p.second <= std::max(a.second, b.second));
        }
        on_boundary += on ? 1 : 0;
      }
      std::vector<Point3d> gp;
      for (const auto& p : v) gp.push_back(Point3d(p.first, p.second, 0.0));
      const Mesh gm2 = MeshFromPoints(gp);
      double tri_area = 0.0;
      bool ccw = true;
      for (const Face& f : FacesOf(gm2)) {
        const double a2 = (V(gm2, f.v[1]).x - V(gm2, f.v[0]).x) * (V(gm2, f.v[2]).y - V(gm2, f.v[0]).y) - (V(gm2, f.v[1]).y - V(gm2, f.v[0]).y) * (V(gm2, f.v[2]).x - V(gm2, f.v[0]).x);
        ccw = ccw && a2 > 0.0;
        tri_area += 0.5 * a2;
      }
      ++swept;
      if (gm2.FaceCount() != 2 * static_cast<int>(v.size()) - 2 - on_boundary || std::fabs(tri_area - 0.5 * double(twice_area)) > 1e-9 || !ccw) ++wrong;
    }
    d8test::Check(swept > 500 && wrong == 0, Msg("H7: 600 grid subsets give 2 n - 2 - h counter-clockwise triangles tiling the integer hull", wrong).c_str());
  }
  // H7: exactly three points are a triangle (one counter-clockwise face, three vertices), and the same eight points scaled by 1000 (a super triangle that is a fixed multiple of the extent) triangulate the same way:
  // 9 triangles of total area 12 * 1e6.
  {
    const Mesh three = MeshFromPoints({Point3d(0, 0, 0), Point3d(4, 0, 0), Point3d(0, 3, 0)});
    d8test::Check(three.VertexCount() == 3 && three.FaceCount() == 1 && std::fabs(SurfaceArea(three) - 6.0) < 1e-6, "H7: three points are one triangle of area 6");
    std::vector<Point3d> big_pts;
    for (const auto& q : xy) big_pts.push_back(Point3d(1000.0 * q[0], 1000.0 * q[1], 0.0));
    const Mesh big = MeshFromPoints(big_pts);
    d8test::Check(big.VertexCount() == 8 && big.FaceCount() == 9 && std::fabs(SurfaceArea(big) - 12.0e6) < 1.0, Msg("H7: the same eight points scaled by 1000 give 9 triangles of area 12e6", SurfaceArea(big) - 12.0e6).c_str());
  }
  // Several points on one hull edge: the rectangle [0,6] x [0,2] with the extra boundary points (2,0), (4,0), (6,1) and (3,2) (n = 8, h = 8) has 2 n - 2 - h = 6 triangles of total area 12, whatever the input order.
  for (int order = 0; order < 3; ++order) {
    std::vector<Point3d> edge = {Point3d(0, 0, 0), Point3d(6, 0, 0), Point3d(6, 2, 0), Point3d(0, 2, 0), Point3d(2, 0, 0), Point3d(4, 0, 0), Point3d(6, 1, 0), Point3d(3, 2, 0)};
    if (order == 1) std::reverse(edge.begin(), edge.end());
    if (order == 2) std::rotate(edge.begin(), edge.begin() + 3, edge.end());
    const Mesh em = MeshFromPoints(edge);
    d8test::Check(em.VertexCount() == 8 && em.FaceCount() == 6 && std::fabs(SurfaceArea(em) - 12.0) < 1e-6, Msg("H7: boundary points on hull edges give 2 n - 2 - h = 6 triangles of area 12 in any input order", em.FaceCount()).c_str());
  }
}

// MESH-0066 PointCloud: "Create a point cloud from point objects." Oracle: the cloud holds exactly the points given, in order, duplicates
// included, with the bounding box equal to the componentwise minimum and maximum of the inputs; adding a point grows the count by one and
// can grow the box; an empty cloud has no box (rejected).
D8_EXTRA_TEST(Sq6GeoPointCloudFromPointObjectsKeepsEveryPointInOrder) {
  const std::vector<Point3d> pts = {Point3d(1, 2, 3), Point3d(-4, 0.5, 7), Point3d(1, 2, 3), Point3d(9, -2, -6), Point3d(0, 0, 0)};
  dino8::kernel::PointCloud cloud;
  d8test::Check(cloud.PointCount() == 0, "a new cloud is empty");
  for (const Point3d& p : pts) cloud.AppendPoint(p);
  d8test::Check(cloud.PointCount() == 5, "five point objects give five cloud points, the duplicate included");
  bool same = true;
  for (int i = 0; i < 5; ++i) same = same && cloud.PointAt(i).DistanceTo(pts[static_cast<size_t>(i)]) == 0.0;
  d8test::Check(same, "the points are stored exactly, in the order given");
  const auto box = cloud.GetBoundingBox();
  d8test::Check(box.min.x == -4 && box.min.y == -2 && box.min.z == -6 && box.max.x == 9 && box.max.y == 2 && box.max.z == 7, "the bounding box is the componentwise min and max of the inputs");
  cloud.AppendPoint(Point3d(20, 0, 0));
  d8test::Check(cloud.PointCount() == 6 && cloud.GetBoundingBox().max.x == 20 && cloud.GetBoundingBox().min.x == -4, "one more point grows the count and the box");
  dino8::kernel::PointCloud empty;
  bool threw = false;
  try { empty.GetBoundingBox(); } catch (const std::invalid_argument&) { threw = true; }
  d8test::Check(threw, "an empty cloud has no bounding box");
}

// MESH-0023 ExtractMeshFacesByEdgeLength and MESH-0021 ExtractMeshFacesByAspectRatio ("Separate mesh faces from a mesh by edge length /
// by aspect ratio"). Oracle: a mesh of four separate faces with hand-computed edges: T0 equilateral, side 2 (aspect 1, area sqrt 3);
// T1 right triangle 3-4-5 (longest 5, shortest 3, aspect 5/3, area 6); T2 isosceles with base 1.9 and legs 1 (aspect 1.9, area
// 0.95 sqrt(0.0975)); Q3 rectangle 6 x 1 (longest 6, shortest 1, aspect 6, area 6). Thresholds on both sides of every value pick exactly the
// faces whose measure crosses them, and the separated mesh has the summed area while the remainder keeps the rest.
D8_EXTRA_TEST(Sq6GeoFacesByEdgeLengthAndAspectRatioSeparateExactlyTheFacesBeyondTheThreshold) {
  using namespace dino8::kernel;
  Mesh m;
  const double h = std::sqrt(0.0975);
  int a = AddV(m, 0, 0, 0), b = AddV(m, 2, 0, 0), c = AddV(m, 1, std::sqrt(3.0), 0);
  AddTri(m, a, b, c);
  a = AddV(m, 10, 0, 0); b = AddV(m, 14, 0, 0); c = AddV(m, 10, 3, 0);
  AddTri(m, a, b, c);
  a = AddV(m, 20, 0, 0); b = AddV(m, 21.9, 0, 0); c = AddV(m, 20.95, h, 0);
  AddTri(m, a, b, c);
  a = AddV(m, 30, 0, 0); b = AddV(m, 36, 0, 0); c = AddV(m, 36, 1, 0);
  const int d = AddV(m, 30, 1, 0);
  AddQuad(m, a, b, c, d);
  using Idx = std::vector<int>;
  d8test::Check(FacesByEdgeLength(m, 4.5, EdgeLengthTest::LongerThan) == Idx({1, 3}), "longer than 4.5: the 3-4-5 triangle (5) and the rectangle (6)");
  d8test::Check(FacesByEdgeLength(m, 5.5, EdgeLengthTest::LongerThan) == Idx({3}), "longer than 5.5: only the rectangle");
  d8test::Check(FacesByEdgeLength(m, 1.95, EdgeLengthTest::LongerThan) == Idx({0, 1, 3}), "longer than 1.95: the base 1.9 of T2 does not count, 2 does");
  d8test::Check(FacesByEdgeLength(m, 1.5, EdgeLengthTest::ShorterThan) == Idx({2, 3}), "shorter than 1.5: the legs 1 of T2 and the short side 1 of the rectangle");
  d8test::Check(FacesByEdgeLength(m, 0.5, EdgeLengthTest::ShorterThan).empty() && FacesByEdgeLength(m, 100.0, EdgeLengthTest::LongerThan).empty(), "thresholds beyond every edge select nothing");
  d8test::Check(FacesByAspectRatio(m, 1.5, AspectTest::LargerThan) == Idx({1, 2, 3}), "aspect > 1.5: 5/3, 1.9 and 6");
  d8test::Check(FacesByAspectRatio(m, 1.8, AspectTest::LargerThan) == Idx({2, 3}), "aspect > 1.8: 1.9 and 6, not 5/3");
  d8test::Check(FacesByAspectRatio(m, 5.0, AspectTest::LargerThan) == Idx({3}), "aspect > 5: only the rectangle (6)");
  d8test::Check(FacesByAspectRatio(m, 1.2, AspectTest::SmallerThan) == Idx({0}), "aspect < 1.2: only the equilateral triangle (1)");
  const MeshSeparation sep = SeparateFaces(m, FacesByEdgeLength(m, 4.5, EdgeLengthTest::LongerThan));
  d8test::Check(sep.extracted.FaceCount() == 2 && sep.remaining.FaceCount() == 2 && sep.faces == Idx({1, 3}), "two faces are separated and two remain");
  d8test::Check(std::fabs(SurfaceArea(sep.extracted) - 12.0) < 1e-5, Msg("the separated faces have the area 6 + 6", SurfaceArea(sep.extracted) - 12.0).c_str());
  const double rest = std::sqrt(3.0) + 0.5 * 1.9 * h;
  d8test::Check(std::fabs(SurfaceArea(sep.remaining) - rest) < 1e-5, Msg("the remainder keeps the area of T0 and T2", SurfaceArea(sep.remaining) - rest).c_str());
  d8test::Check(sep.extracted.VertexCount() == 7 && sep.remaining.VertexCount() == 6, "each part keeps only the vertices its faces use (3 + 4 and 3 + 3)");
  const MeshSeparation by_aspect = SeparateFaces(m, FacesByAspectRatio(m, 1.8, AspectTest::LargerThan));
  d8test::Check(by_aspect.faces == Idx({2, 3}) && by_aspect.extracted.FaceCount() == 2 && by_aspect.remaining.FaceCount() == 2, "separating by aspect ratio > 1.8 takes the thin triangle and the rectangle");
  d8test::Check(std::fabs(SurfaceArea(by_aspect.extracted) - (6.0 + 0.5 * 1.9 * h)) < 1e-5 && std::fabs(SurfaceArea(by_aspect.remaining) - (std::sqrt(3.0) + 6.0)) < 1e-5, "the separated areas are 6 + area(T2) and area(T0) + 6");
  bool threw = false;
  try { SeparateFaces(m, {9}); } catch (const std::invalid_argument&) { threw = true; }
  bool threw2 = false;
  try { FacesByAspectRatio(m, 0.5, AspectTest::LargerThan); } catch (const std::invalid_argument&) { threw2 = true; }
  d8test::Check(threw && threw2, "a face index out of range and an aspect ratio below 1 are rejected");

  // H7 hardening. (1) 'Longer than' and 'shorter than' are strict: the 3-4-5 triangle has the longest edge exactly 5 and the shortest exactly 3, the rectangle the longest exactly 6 (all coordinates
  // are exact in single precision). Longer than 5 leaves out the triangle, longer than 4.9999 takes it; shorter than 3 leaves it out, shorter than 3.001 takes it; longer than 6 selects nothing.
  d8test::Check(FacesByEdgeLength(m, 5.0, EdgeLengthTest::LongerThan) == Idx({3}) && FacesByEdgeLength(m, 4.9999, EdgeLengthTest::LongerThan) == Idx({1, 3}), "H7: longer than 5 excludes the face whose longest edge is exactly 5");
  d8test::Check(FacesByEdgeLength(m, 6.0, EdgeLengthTest::LongerThan).empty(), "H7: longer than 6 excludes the rectangle whose longest edge is exactly 6");
  d8test::Check(FacesByEdgeLength(m, 3.0, EdgeLengthTest::ShorterThan) == Idx({0, 2, 3}) && FacesByEdgeLength(m, 3.001, EdgeLengthTest::ShorterThan) == Idx({0, 1, 2, 3}), "H7: shorter than 3 excludes the face whose shortest edge is exactly 3");
  // (2) The aspect ratio is strict as well: the rectangle's ratio is exactly 6 and a unit square's exactly 1; ratio 1 is a legal argument.
  d8test::Check(FacesByAspectRatio(m, 6.0, AspectTest::LargerThan).empty() && FacesByAspectRatio(m, 5.999, AspectTest::LargerThan) == Idx({3}), "H7: aspect larger than 6 excludes the rectangle of ratio exactly 6");
  d8test::Check(FacesByAspectRatio(m, 6.0, AspectTest::SmallerThan) == Idx({0, 1, 2}) && FacesByAspectRatio(m, 6.001, AspectTest::SmallerThan) == Idx({0, 1, 2, 3}), "H7: aspect smaller than 6 excludes the rectangle");
  Mesh unit;
  {
    const int q0 = AddV(unit, 0, 0, 0), q1 = AddV(unit, 1, 0, 0), q2 = AddV(unit, 1, 1, 0), q3 = AddV(unit, 0, 1, 0);
    AddQuad(unit, q0, q1, q2, q3);
  }
  d8test::Check(FacesByAspectRatio(unit, 1.0, AspectTest::LargerThan).empty() && FacesByAspectRatio(unit, 1.0, AspectTest::SmallerThan).empty(), "H7: the ratio 1.0 is legal and a unit square (ratio exactly 1) is neither larger nor smaller");
  d8test::Check(FacesByAspectRatio(unit, 1.0001, AspectTest::SmallerThan) == Idx({0}) && FacesByAspectRatio(unit, 1.0, AspectTest::LargerThan).empty(), "H7: a unit square is smaller than the ratio 1.0001");
  d8test::Check(FacesByEdgeLength(unit, 1.0, EdgeLengthTest::LongerThan).empty() && FacesByEdgeLength(unit, 1.0, EdgeLengthTest::ShorterThan).empty() &&
                    FacesByEdgeLength(unit, 0.9999, EdgeLengthTest::LongerThan) == Idx({0}) && FacesByEdgeLength(unit, 1.0001, EdgeLengthTest::ShorterThan) == Idx({0}),
                "H7: edge length 1.0 of the unit square is neither longer nor shorter than 1.0");
  // (3) A face with a zero-length edge has the infinite ratio: larger than any ratio, never smaller than one, and its shortest edge is 0.
  Mesh sliver;
  {
    const int s0 = AddV(sliver, 0, 0, 0), s1 = AddV(sliver, 0, 0, 0), s2 = AddV(sliver, 1, 0, 0);
    AddTri(sliver, s0, s1, s2);
  }
  d8test::Check(FacesByAspectRatio(sliver, 1e9, AspectTest::LargerThan) == Idx({0}) && FacesByAspectRatio(sliver, 1e9, AspectTest::SmallerThan).empty(), "H7: a face with a zero-length edge has an infinite aspect ratio");
  d8test::Check(FacesByEdgeLength(sliver, 0.5, EdgeLengthTest::ShorterThan) == Idx({0}) && FacesByEdgeLength(sliver, 0.5, EdgeLengthTest::LongerThan) == Idx({0}), "H7: the sliver has a shortest edge 0 and a longest edge 1");
  // A face whose three corners coincide has the longest edge 0 as well: its ratio is still infinite (not 0 / 0), so it is larger than any ratio and shorter than any length.
  Mesh point_face;
  {
    const int p0 = AddV(point_face, 2, 2, 2), p1 = AddV(point_face, 2, 2, 2), p2 = AddV(point_face, 2, 2, 2);
    AddTri(point_face, p0, p1, p2);
  }
  d8test::Check(FacesByAspectRatio(point_face, 1e9, AspectTest::LargerThan) == Idx({0}) && FacesByAspectRatio(point_face, 1e9, AspectTest::SmallerThan).empty() && FacesByEdgeLength(point_face, 0.001, EdgeLengthTest::ShorterThan) == Idx({0}) && FacesByEdgeLength(point_face, 0.001, EdgeLengthTest::LongerThan).empty(),
                "H7: a face of three coincident corners has an infinite ratio and a zero longest edge");
  // (4) Arguments: a zero, negative, NaN or infinite length and an aspect ratio below 1, NaN or infinite are rejected (ratio exactly 1 is accepted, above).
  int bad = 0;
  for (const double v : {0.0, -1.0, std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity()}) {
    try { FacesByEdgeLength(m, v, EdgeLengthTest::LongerThan); } catch (const std::invalid_argument&) { ++bad; }
  }
  for (const double v : {0.999, std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity()}) {
    try { FacesByAspectRatio(m, v, AspectTest::LargerThan); } catch (const std::invalid_argument&) { ++bad; }
  }
  d8test::Check(bad == 7, "H7: lengths 0, -1, NaN, infinity and ratios 0.999, NaN, infinity are rejected");
  // (5) Separation: the index list is returned sorted without repeats, an empty selection extracts nothing, all faces leave nothing, a negative index is rejected,
  // the extracted vertices are the original ones in first-use order (positions exact) and the input is unchanged.
  const MeshSeparation two_of = SeparateFaces(m, {3, 1, 3});
  d8test::Check(two_of.faces == Idx({1, 3}), "H7: the separated face list is sorted without repeats");
  d8test::Check(V(two_of.extracted, 0).DistanceTo(Point3d(10, 0, 0)) == 0.0 && V(two_of.extracted, 1).DistanceTo(Point3d(14, 0, 0)) == 0.0 && V(two_of.extracted, 2).DistanceTo(Point3d(10, 3, 0)) == 0.0 &&
                    V(two_of.extracted, 3).DistanceTo(Point3d(30, 0, 0)) == 0.0 && V(two_of.extracted, 6).DistanceTo(Point3d(30, 1, 0)) == 0.0 && two_of.extracted.raw().m_F[0].vi[0] == 0 && two_of.extracted.raw().m_F[1].vi[0] == 3,
                "H7: the extracted mesh keeps the original positions in first-use order and renumbered faces");
  const MeshSeparation none_of = SeparateFaces(m, {}), all_of = SeparateFaces(m, {0, 1, 2, 3});
  d8test::Check(none_of.extracted.FaceCount() == 0 && none_of.remaining.FaceCount() == 4 && none_of.faces.empty() && all_of.extracted.FaceCount() == 4 && all_of.remaining.FaceCount() == 0, "H7: an empty list extracts nothing and the full list leaves nothing");
  bool neg = false;
  try { SeparateFaces(m, {-1}); } catch (const std::invalid_argument&) { neg = true; }
  d8test::Check(neg && m.FaceCount() == 4 && m.VertexCount() == 13, "H7: a negative face index is rejected and the input mesh is unchanged");
  bool at_count = false;
  try { SeparateFaces(m, {4}); } catch (const std::invalid_argument&) { at_count = true; }
  d8test::Check(at_count, "H7: a face index equal to the face count is rejected");
}

// MESH-0091 UnweldVertex: "Unweld selected mesh vertices." Oracle: in the quad cube (8 vertices, 6 faces, every edge used by two faces)
// a vertex lies in 3 faces. Unwelding one vertex gives each of its 3 faces its own copy: 8 - 1 + 3 = 10 vertices, the same 6 faces, the same
// area 24 and volume 8, and each of the 3 edges at that corner becomes two edges used once (6 naked edges, none before). Unwelding all 8
// vertices gives 8 + 8 (3 - 1) = 24 = 6 faces x 4 corners vertices and all 12 edges become two naked edges each (24). An empty selection
// changes nothing.
D8_EXTRA_TEST(Sq6GeoUnweldVertexGivesEachFaceItsOwnCopyAtTheSamePosition) {
  using dino8::kernel::UnweldVertices;
  const Mesh cube = QuadCube();
  const auto naked = [](const Mesh& m) {
    int n = 0;
    for (const auto& e : EdgeUse(m)) n += e.second == 1 ? 1 : 0;
    return n;
  };
  d8test::Check(cube.VertexCount() == 8 && naked(cube) == 0 && std::fabs(SignedVolume(cube) - 8.0) < 1e-5, "the cube is a closed quad mesh of volume 8");
  const Mesh one = UnweldVertices(cube, {0});
  d8test::Check(one.VertexCount() == 10 && one.FaceCount() == 6, "unwelding one corner gives 8 - 1 + 3 = 10 vertices and the same 6 faces");
  d8test::Check(naked(one) == 6, Msg("the 3 edges at the corner become 6 naked edges", naked(one)).c_str());
  d8test::Check(std::fabs(SurfaceArea(one) - 24.0) < 1e-5 && std::fabs(SignedVolume(one) - 8.0) < 1e-5, "area and volume do not change");
  int at_corner = 0;
  for (int i = 0; i < one.VertexCount(); ++i) at_corner += V(one, i).DistanceTo(Point3d(-1, -1, -1)) < 1e-9 ? 1 : 0;
  d8test::Check(at_corner == 3, "the three copies sit at the old position");
  const Mesh all = UnweldVertices(cube, {0, 1, 2, 3, 4, 5, 6, 7});
  d8test::Check(all.VertexCount() == 24 && naked(all) == 24, "all eight corners unwelded: 24 vertices and 24 naked edges");
  const Mesh none = UnweldVertices(cube, {});
  d8test::Check(none.VertexCount() == 8 && naked(none) == 0, "an empty selection changes nothing");
  // Negative control: the same corner unwelded twice in the list counts once; an index out of range is rejected.
  d8test::Check(UnweldVertices(cube, {0, 0}).VertexCount() == 10, "a repeated index is the same vertex");
  bool threw = false;
  try { UnweldVertices(cube, {8}); } catch (const std::invalid_argument&) { threw = true; }
  d8test::Check(threw, "a vertex index out of range is rejected");
  // H7: each face keeps its own corner positions (same geometry face by face), the faces away from an unwelded corner keep their indices, the three faces at the corner own three distinct vertices
  // (the first face keeps the original index), and a negative index is rejected too.
  bool same_geometry = true, untouched_indices = true;
  for (int f = 0; f < 6; ++f)
    for (int k = 0; k < 4; ++k) {
      same_geometry = same_geometry && V(one, one.raw().m_F[f].vi[k]).DistanceTo(V(cube, cube.raw().m_F[f].vi[k])) == 0.0 && V(all, all.raw().m_F[f].vi[k]).DistanceTo(V(cube, cube.raw().m_F[f].vi[k])) == 0.0;
      if (f == 1 || f == 3 || f == 5) untouched_indices = untouched_indices && one.raw().m_F[f].vi[k] == cube.raw().m_F[f].vi[k];
    }
  d8test::Check(same_geometry && untouched_indices, "H7: every face keeps its corner positions and the faces away from the corner keep their vertex indices");
  std::set<int> corner_owners;
  for (int f : {0, 2, 4})
    for (int k = 0; k < 4; ++k)
      if (V(one, one.raw().m_F[f].vi[k]).DistanceTo(Point3d(-1, -1, -1)) < 1e-9) corner_owners.insert(one.raw().m_F[f].vi[k]);
  d8test::Check(corner_owners.size() == 3 && corner_owners.count(0) == 1 && one.raw().m_F[0].vi[0] == 0, "H7: the three faces at the corner own three distinct vertices and the first face keeps the original index");
  std::set<int> distinct;
  for (int f = 0; f < 6; ++f)
    for (int k = 0; k < 4; ++k) distinct.insert(all.raw().m_F[f].vi[k]);
  d8test::Check(distinct.size() == 24, "H7: with all corners unwelded the 24 face corners are 24 distinct vertices");
  bool negative = false;
  try { UnweldVertices(cube, {-1}); } catch (const std::invalid_argument&) { negative = true; }
  d8test::Check(negative, "H7: a negative vertex index is rejected");
}

// MESH-0099 CollapseMeshEdge: "Collapse a mesh edge to a single vertex." Oracle: the octahedron with vertices +-x, +-y, +-z (|a| = 1)
// has 6 vertices, 12 edges, 8 faces and volume 4/3. Collapsing the edge (+x, +y) to its midpoint (1/2, 1/2, 0) removes the 2 faces that
// held both ends (the faces through z = +1 and z = -1 on that edge), so 5 vertices, 9 edges and 6 faces remain (Euler 5 - 9 + 6 = 2). The new
// solid is symmetric about z = 0 and each half is a pyramid over the equator triangle (1/2,1/2) (-1,0) (0,-1), whose area is
// |(-3/2)(-3/2) - (-1/2)(-1/2)| / 2 = 1, so the volume is 2 * (1/3) * 1 * 1 = 2/3.
D8_EXTRA_TEST(Sq6GeoCollapseMeshEdgeMergesTheTwoEndsAtTheMidpointAndDropsTheFacesOnTheEdge) {
  using dino8::kernel::MergeTarget;
  using dino8::kernel::MergeVerticesAt;
  Mesh oct;
  const int px = AddV(oct, 1, 0, 0), nx = AddV(oct, -1, 0, 0), py = AddV(oct, 0, 1, 0), ny = AddV(oct, 0, -1, 0), pz = AddV(oct, 0, 0, 1), nz = AddV(oct, 0, 0, -1);
  AddTri(oct, px, py, pz);
  AddTri(oct, py, nx, pz);
  AddTri(oct, nx, ny, pz);
  AddTri(oct, ny, px, pz);
  AddTri(oct, py, px, nz);
  AddTri(oct, nx, py, nz);
  AddTri(oct, ny, nx, nz);
  AddTri(oct, px, ny, nz);
  d8test::Check(EdgeUse(oct).size() == 12 && std::fabs(SignedVolume(oct) - 4.0 / 3.0) < 1e-5, "the octahedron has 12 edges and volume 4/3");
  const Mesh c = MergeVerticesAt(oct, {px, py}, MergeTarget::Center);
  d8test::Check(c.VertexCount() == 5 && c.FaceCount() == 6 && EdgeUse(c).size() == 9, "after the collapse: 5 vertices, 6 faces, 9 edges");
  bool two = true;
  for (const auto& e : EdgeUse(c)) two = two && e.second == 2;
  d8test::Check(two && 5 - 9 + 6 == 2, "the result is still closed (every edge used twice) with Euler characteristic 2");
  bool mid = false;
  for (int i = 0; i < c.VertexCount(); ++i) mid = mid || V(c, i).DistanceTo(Point3d(0.5, 0.5, 0)) < 1e-6;
  d8test::Check(mid, "the merged vertex is at the midpoint of the edge");
  d8test::Check(std::fabs(SignedVolume(c) - 2.0 / 3.0) < 1e-5, Msg("the volume is 2/3", SignedVolume(c) - 2.0 / 3.0).c_str());
  // Negative control: collapsing a different edge (+x, +z) gives the same counts but a different shape; two vertices that do not share an edge
  // (+x and -x) merge into a pinched vertex, the volume then is not 2/3.
  const Mesh other = MergeVerticesAt(oct, {px, pz}, MergeTarget::Center);
  d8test::Check(other.VertexCount() == 5 && other.FaceCount() == 6, "any edge of the octahedron collapses to 5 vertices and 6 faces");
  d8test::Check(std::fabs(SignedVolume(MergeVerticesAt(oct, {px, nx}, MergeTarget::Center)) - 2.0 / 3.0) > 0.05, "merging opposite corners is not an edge collapse and gives another volume");
  // H7: the surviving faces are exactly these six oriented triangles (the originals with the two ends replaced by the merged vertex M = (1/2, 1/2, 0)), written by hand from the face table:
  // (py nx pz) -> (M nx pz), (nx ny pz), (ny px pz) -> (ny M pz), (nx py nz) -> (nx M nz), (ny nx nz), (px ny nz) -> (M ny nz); the two faces on the edge (px py pz) and (py px nz) are gone.
  const auto key = [](const Mesh& m, const std::vector<int>& f) {
    std::vector<std::string> pts;
    for (int v : f) pts.push_back(std::to_string(int(std::lround(2 * V(m, v).x))) + "," + std::to_string(int(std::lround(2 * V(m, v).y))) + "," + std::to_string(int(std::lround(2 * V(m, v).z))));
    size_t lo = 0;
    for (size_t i = 1; i < pts.size(); ++i)
      if (pts[i] < pts[lo]) lo = i;
    std::string out;
    for (size_t i = 0; i < pts.size(); ++i) out += pts[(lo + i) % pts.size()] + ";";
    return out;
  };
  std::set<std::string> have, want;
  for (const Face& f : FacesOf(c)) have.insert(key(c, f.v));
  const std::string M = "1,1,0", NX = "-2,0,0", NY = "0,-2,0", PZ = "0,0,2", NZ = "0,0,-2";
  const auto tri = [](const std::string& a, const std::string& b, const std::string& d) {
    const std::vector<std::string> pts = {a, b, d};
    size_t lo = 0;
    for (size_t i = 1; i < 3; ++i)
      if (pts[i] < pts[lo]) lo = i;
    std::string out;
    for (size_t i = 0; i < 3; ++i) out += pts[(lo + i) % 3] + ";";
    return out;
  };
  want = {tri(M, NX, PZ), tri(NX, NY, PZ), tri(NY, M, PZ), tri(NX, M, NZ), tri(NY, NX, NZ), tri(M, NY, NZ)};
  d8test::Check(have == want, "H7: the six surviving faces are the six hand-listed oriented triangles");
  // The edge (+x, +z) collapses to its midpoint (1/2, 0, 1/2) with the same counts and the volume 2/3 (symmetric to the first by the swap of y and z... checked by the integral, not assumed).
  bool mid_xz = false;
  for (int i = 0; i < other.VertexCount(); ++i) mid_xz = mid_xz || V(other, i).DistanceTo(Point3d(0.5, 0, 0.5)) < 1e-6;
  d8test::Check(mid_xz && EdgeUse(other).size() == 9 && std::fabs(SignedVolume(other) - 2.0 / 3.0) < 1e-5, "H7: collapsing (+x, +z) puts the vertex at (1/2, 0, 1/2): 9 edges and the volume 2/3");
  // H7: the other targets: First puts the merged vertex on the first listed vertex, Last on the last one and Point on the given point; Center of three vertices is their mean.
  const auto vertex_at = [](const Mesh& m, const Point3d& p) {
    for (int i = 0; i < m.VertexCount(); ++i)
      if (V(m, i).DistanceTo(p) < 1e-6) return true;
    return false;
  };
  d8test::Check(vertex_at(MergeVerticesAt(oct, {px, py}, MergeTarget::First), Point3d(1, 0, 0)) && !vertex_at(MergeVerticesAt(oct, {px, py}, MergeTarget::First), Point3d(0, 1, 0)), "H7: First puts the merged vertex at the first listed vertex");
  d8test::Check(vertex_at(MergeVerticesAt(oct, {px, py}, MergeTarget::Last), Point3d(0, 1, 0)) && !vertex_at(MergeVerticesAt(oct, {px, py}, MergeTarget::Last), Point3d(1, 0, 0)), "H7: Last puts it at the last listed vertex");
  d8test::Check(vertex_at(MergeVerticesAt(oct, {px, py}, MergeTarget::Point, Point3d(0.25, 0.75, 0)), Point3d(0.25, 0.75, 0)), "H7: Point puts it at the given point");
  d8test::Check(vertex_at(MergeVerticesAt(oct, {px, py, pz}, MergeTarget::Center), Point3d(1.0 / 3, 1.0 / 3, 1.0 / 3)), "H7: the centre of three vertices is their mean");
  // H7: on a quad cube collapsing the edge (0, 1) (corners (-1,-1,-1) and (1,-1,-1)) turns the two quads that held the whole edge into triangles (the corner that wraps around from the last to the first
  // position is removed too): 7 vertices, 6 faces of which 2 are triangles and 4 quads, 11 edges (7 - 11 + 6 = 2) each used twice, and the merged vertex at (0,-1,-1).
  const Mesh cube = QuadCube();
  const Mesh q = MergeVerticesAt(cube, {0, 1}, MergeTarget::Center);
  int tris = 0, quads = 0;
  for (const Face& f : FacesOf(q)) (f.v.size() == 3 ? tris : quads) += 1;
  bool each_twice = true;
  for (const auto& e : EdgeUse(q)) each_twice = each_twice && e.second == 2;
  d8test::Check(q.VertexCount() == 7 && q.FaceCount() == 6 && tris == 2 && quads == 4 && EdgeUse(q).size() == 11 && each_twice && vertex_at(q, Point3d(0, -1, -1)), Msg("H7: the quad cube edge collapse gives 7 vertices, 2 triangles, 4 quads, 11 edges", q.VertexCount()).c_str());
}
