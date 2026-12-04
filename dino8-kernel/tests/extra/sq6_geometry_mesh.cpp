// Register rows of the mesh-subd-sculpt factory (mesh part), squad 6 geometry. Every oracle is a closed form or a counting argument
// written in the comment above its test, before the code under test is looked at: the volume of a pyramid scaled linearly to its apex,
// the shoelace area of a polygon, Euler's formula and the formula 2 n - 2 - h for the triangles of a point set, the empty-circle
// definition of a Delaunay triangulation, edge lengths of 3-4-5 and equilateral triangles, and the divergence theorem applied to a
// hand-listed face table. Each test names the Register row it supports and has negative controls.
#include <algorithm>
#include <cmath>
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
}
