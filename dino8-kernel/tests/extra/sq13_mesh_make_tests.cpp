// SQ13 mesh squad, file make: the Add Cone, Add Grid and Add Cube primitives against closed forms of regular n-gon solids.
//  * A ring of n points of circumradius r bounds a polygon of area (n / 2) r^2 sin(2 pi / n).
//  * The convex solid between a bottom n-gon of circumradius r1 and a parallel top n-gon of circumradius r2 at height h (a prism, a frustum
//    or a pyramid) has volume (n / 2) sin(2 pi / n) * h / 3 * (r1^2 + r1 r2 + r2^2).
//  * Its side faces are trapezoids (triangles when r2 = 0) of parallel sides 2 r sin(pi / n) and height sqrt(h^2 + ((r1 - r2) cos(pi / n))^2).
// Volumes and areas are measured with the triple-product and cross-product helpers of sq10_mesh_support.h, not with the Mesh methods.
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_edit.h"
#include "dino8/kernel/mesh_edit_sq13.h"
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

struct Box3 {
  double lo[3] = {1e300, 1e300, 1e300}, hi[3] = {-1e300, -1e300, -1e300};
};
Box3 BoxOf(const Mesh& m) {
  Box3 b;
  for (int i = 0; i < m.raw().m_V.Count(); ++i) {
    const double p[3] = {m.raw().m_V[i].x, m.raw().m_V[i].y, m.raw().m_V[i].z};
    for (int k = 0; k < 3; ++k) {
      b.lo[k] = std::min(b.lo[k], p[k]);
      b.hi[k] = std::max(b.hi[k], p[k]);
    }
  }
  return b;
}
bool BoxIs(const Box3& b, double x0, double x1, double y0, double y1, double z0, double z1, double tol) {
  return Near(b.lo[0], x0, tol) && Near(b.hi[0], x1, tol) && Near(b.lo[1], y0, tol) && Near(b.hi[1], y1, tol) && Near(b.lo[2], z0, tol) && Near(b.hi[2], z1, tol);
}

double PolygonArea(int n, double r) { return 0.5 * n * r * r * std::sin(2.0 * kPi / n); }
double FrustumVolume(int n, double r1, double r2, double h) { return 0.5 * n * std::sin(2.0 * kPi / n) * h / 3.0 * (r1 * r1 + r1 * r2 + r2 * r2); }
// Lateral area: n trapezoids with parallel sides 2 r1 sin(pi / n), 2 r2 sin(pi / n) at slant height sqrt(h^2 + ((r1 - r2) cos(pi / n))^2).
double LateralArea(int n, double r1, double r2, double h) {
  const double a = std::sin(kPi / n), c = std::cos(kPi / n);
  return n * (r1 * a + r2 * a) * std::sqrt(h * h + (r1 - r2) * (r1 - r2) * c * c);
}

}  // namespace

// Add Cone (D8-BLENDER-MESH-0096, bounding box of D8-BLENDER-SPLIT-0179).
// Clause list: (1) ring points at angle 2 pi i / n from +x, bottom ring at -depth / 2 with radius1, top ring at +depth / 2 with radius2
// (vertex n + i), or one apex vertex n when radius2 = 0; (2) outward closed consistent surface, volume and area of the closed forms;
// (3) end fill NGon / TriFan / Nothing change the face and vertex counts as derived, not the volume; (4) the bounding box follows the ring
// samples (odd n has no vertex at angle pi); (5) the defaults 32 / 1 / 0 / 2 / NGon; (6) invalid arguments are refused.
D8_EXTRA_TEST(Sq13MeshAddConeHasTheClosedFormShape) {
  // Frustum, 8 sides, radii 2 and 1, depth 3, polygon caps (each cap n - 2 = 6 triangles).
  const int n = 8;
  const Mesh f = MakeConeMesh(n, 2.0, 1.0, 3.0, CapFill::NGon);
  Counts c = CountsOf(f);
  d8test::Check(f.raw().m_V.Count() == 16 && f.raw().m_F.Count() == 8 + 6 + 6, "frustum: 16 vertices, 8 side quads + 2 caps of 6 triangles");
  d8test::Check(c.v == 16 && c.e == 34 && c.f == 20 && c.Euler() == 2, "frustum: V 16, E 16 + 8 + 5 + 5 = 34, F 20, Euler 2");
  d8test::Check(ClosedAndConsistent(f), "frustum: closed, every edge once in each direction");
  d8test::Check(Near(SignedVolume(f), FrustumVolume(n, 2.0, 1.0, 3.0), 1e-4), W("frustum volume %.5f (closed form %.5f)", SignedVolume(f), FrustumVolume(n, 2.0, 1.0, 3.0)));
  const double area = PolygonArea(n, 2.0) + PolygonArea(n, 1.0) + LateralArea(n, 2.0, 1.0, 3.0);
  d8test::Check(Near(TotalArea(f), area, 1e-4), W("frustum area %.5f (closed form %.5f)", TotalArea(f), area));
  bool ring_ok = true;
  for (int i = 0; i < n; ++i) {
    const double a = 2.0 * kPi * i / n;
    ring_ok = ring_ok && Vtx(f, i).DistanceTo(Point3d(2.0 * std::cos(a), 2.0 * std::sin(a), -1.5)) < 1e-5 && Vtx(f, n + i).DistanceTo(Point3d(1.0 * std::cos(a), 1.0 * std::sin(a), 1.5)) < 1e-5;
  }
  d8test::Check(ring_ok, "frustum: vertex i on the bottom ring (radius 2, z -1.5) and n + i on the top ring (radius 1, z +1.5) at angle 2 pi i / n");
  d8test::Check(BoxIs(BoxOf(f), -2, 2, -2, 2, -1.5, 1.5, 1e-5), "frustum: bounding box +-2 x +-2 x +-1.5 (n = 8 has a vertex at angle pi and pi / 2)");

  // Cylinder case radius2 == radius1 and a hexagon: volume k r^2 h.
  const Mesh cyl = MakeConeMesh(6, 1.5, 1.5, 2.0, CapFill::NGon);
  d8test::Check(Near(SignedVolume(cyl), PolygonArea(6, 1.5) * 2.0, 1e-4) && ClosedAndConsistent(cyl), "equal radii: hexagonal prism, volume = base area * depth");

  // Pyramid-like cone, 6 sides, radius 1, depth 2: apex vertex 6 at z = +1, 7 vertices, 6 side triangles + 4 base triangles.
  const Mesh p = MakeConeMesh(6, 1.0, 0.0, 2.0, CapFill::NGon);
  c = CountsOf(p);
  d8test::Check(p.raw().m_V.Count() == 7 && p.raw().m_F.Count() == 10, "cone: 7 vertices, 6 side triangles + 4 base triangles");
  d8test::Check(Vtx(p, 6).DistanceTo(Point3d(0, 0, 1)) < 1e-6, "cone: the apex is vertex n at (0, 0, +depth / 2)");
  d8test::Check(c.Euler() == 2 && ClosedAndConsistent(p), "cone: Euler 2, closed and consistent");
  d8test::Check(Near(SignedVolume(p), FrustumVolume(6, 1.0, 0.0, 2.0), 1e-4), W("cone volume %.5f (closed form %.5f)", SignedVolume(p), FrustumVolume(6, 1.0, 0.0, 2.0)));
  // For r2 = 0 the lateral faces are triangles of area (1/2) 2 r sin(pi/n) * slant, which LateralArea gives with r2 = 0.
  d8test::Check(Near(TotalArea(p), PolygonArea(6, 1.0) + LateralArea(6, 1.0, 0.0, 2.0), 1e-4), W("cone area %.5f", TotalArea(p)));
  // Fill options: TriFan adds a centre vertex at the base (-1) and n triangles instead of n - 2; Nothing leaves the base open.
  const Mesh fan = MakeConeMesh(6, 1.0, 0.0, 2.0, CapFill::TriFan);
  d8test::Check(fan.raw().m_V.Count() == 8 && fan.raw().m_F.Count() == 12 && Vtx(fan, 7).DistanceTo(Point3d(0, 0, -1)) < 1e-6, "TriFan: 8 vertices (centre last at z -1), 6 + 6 faces");
  d8test::Check(ClosedAndConsistent(fan) && Near(SignedVolume(fan), SignedVolume(p), 1e-5) && Near(TotalArea(fan), TotalArea(p), 1e-5), "TriFan: closed, same volume and area as the polygon fill");
  const Mesh open = MakeConeMesh(6, 1.0, 0.0, 2.0, CapFill::Nothing);
  d8test::Check(open.raw().m_V.Count() == 7 && open.raw().m_F.Count() == 6 && NakedLoopCount(open) == 1 && !ClosedAndConsistent(open), "Nothing: 6 side triangles, one open boundary loop");
  const Mesh open2 = MakeConeMesh(8, 2.0, 1.0, 3.0, CapFill::Nothing);
  d8test::Check(open2.raw().m_V.Count() == 16 && open2.raw().m_F.Count() == 8 && NakedLoopCount(open2) == 2, "Nothing on a frustum: 8 side quads, two open loops");
  const Mesh fan2 = MakeConeMesh(8, 2.0, 1.0, 3.0, CapFill::TriFan);
  d8test::Check(fan2.raw().m_V.Count() == 18 && fan2.raw().m_F.Count() == 8 + 16 && ClosedAndConsistent(fan2) && Near(SignedVolume(fan2), SignedVolume(f), 1e-5),
                "TriFan on a frustum: 2 centre vertices, 8 + 16 faces, same volume");

  // Odd side count: no vertex at angle pi. Radius 2, 5 sides: x from -2 cos(36 degrees) to 2, y within +-2 sin(72 degrees).
  const Mesh five = MakeConeMesh(5, 2.0, 0.0, 3.0, CapFill::NGon);
  d8test::Check(BoxIs(BoxOf(five), -2.0 * std::cos(kPi / 5), 2.0, -2.0 * std::sin(2.0 * kPi / 5), 2.0 * std::sin(2.0 * kPi / 5), -1.5, 1.5, 1e-5), "pentagon cone: bounding box follows the ring samples");
  d8test::Check(Near(SignedVolume(five), FrustumVolume(5, 2.0, 0.0, 3.0), 1e-4), "pentagon cone volume");

  // Defaults: 32 sides, radius 1, radius2 0, depth 2, polygon caps.
  const Mesh d = MakeConeMesh();
  d8test::Check(d.raw().m_V.Count() == 33 && d.raw().m_F.Count() == 32 + 30, "defaults: 32 sides give 33 vertices and 32 + 30 faces");
  d8test::Check(BoxIs(BoxOf(d), -1, 1, -1, 1, -1, 1, 1e-5) && Near(SignedVolume(d), FrustumVolume(32, 1.0, 0.0, 2.0), 1e-4), "defaults: radius 1, depth 2, closed-form volume");

  d8test::Check(Throws([] { MakeConeMesh(2, 1, 0, 2); }) && Throws([] { MakeConeMesh(8, 0, 0, 2); }) && Throws([] { MakeConeMesh(8, -1, 0, 2); }), "fewer than 3 sides or radius1 <= 0 is refused");
  d8test::Check(Throws([] { MakeConeMesh(8, 1, -0.5, 2); }) && Throws([] { MakeConeMesh(8, 1, 0, 0); }) && Throws([] { MakeConeMesh(8, 1, 0, -2); }), "negative radius2 or depth <= 0 is refused");
  d8test::Check(Throws([] { MakeConeMesh(8, std::nan(""), 0, 2); }) && Throws([] { MakeConeMesh(8, 1, 0, INFINITY); }), "non-finite arguments are refused");
  d8test::Check(!Throws([] { MakeConeMesh(3, 1, 0, 1); }), "3 sides is allowed");
}

// Add Grid (D8-BLENDER-MESH-0100).
// Clause list: (1) x_cells by y_cells quads in z = 0 centred on the origin spanning size; (2) vertex (i, j) is id j (x + 1) + i at
// ((i / x - 1/2) size, (j / y - 1/2) size); (3) face (i, j) is id j x + i, counter-clockwise from +z; (4) counts V (x + 1)(y + 1), F x y,
// E x (y + 1) + y (x + 1), Euler 1, total area size^2; (5) a cell count below 1 or a non-positive or non-finite size is refused.
D8_EXTRA_TEST(Sq13MeshAddGridHasTheClosedFormLattice) {
  const int nx = 3, ny = 2;
  const double size = 4.0;
  const Mesh g = MakeGridMesh(nx, ny, size);
  const Counts c = CountsOf(g);
  d8test::Check(c.v == (nx + 1) * (ny + 1) && c.f == nx * ny && c.e == nx * (ny + 1) + ny * (nx + 1) && c.Euler() == 1, "3 x 2 grid: V 12, F 6, E 17, Euler 1");
  bool pos_ok = true;
  for (int j = 0; j <= ny; ++j)
    for (int i = 0; i <= nx; ++i)
      pos_ok = pos_ok && Vtx(g, j * (nx + 1) + i).DistanceTo(Point3d((double(i) / nx - 0.5) * size, (double(j) / ny - 0.5) * size, 0.0)) < 1e-6;
  d8test::Check(pos_ok, "vertex (i, j) at ((i / 3 - 1/2) 4, (j / 2 - 1/2) 4, 0)");
  d8test::Check(Near(TotalArea(g), size * size, 1e-5), "total area size^2 = 16");
  bool face_ok = true;
  for (int j = 0; j < ny; ++j)
    for (int i = 0; i < nx; ++i) {
      const std::vector<int> r = Ring(g, j * nx + i);
      const int a = j * (nx + 1) + i;
      face_ok = face_ok && r.size() == 4 && r[0] == a && r[1] == a + 1 && r[2] == a + nx + 2 && r[3] == a + nx + 1;
    }
  d8test::Check(face_ok, "face (i, j) is the quad (a, a + 1, a + x + 2, a + x + 1) with a the vertex (i, j)");
  const std::vector<Vector3d> nrm = g.ComputeFaceNormals();
  bool up = nrm.size() == 6;
  for (const Vector3d& v : nrm) up = up && Near(v.x, 0, 1e-9) && Near(v.y, 0, 1e-9) && Near(v.z, 1.0, 1e-9);
  d8test::Check(up, "every face normal is +z");
  d8test::Check(BoxIs(BoxOf(g), -2, 2, -2, 2, 0, 0, 1e-6), "bounding box +-2 x +-2 x 0");
  d8test::Check(NakedLoopCount(g) == 1, "an open sheet with a single boundary loop");
  const Mesh one = MakeGridMesh(1, 1, 3.0);
  d8test::Check(one.raw().m_V.Count() == 4 && one.raw().m_F.Count() == 1 && Near(TotalArea(one), 9.0, 1e-5) && BoxIs(BoxOf(one), -1.5, 1.5, -1.5, 1.5, 0, 0, 1e-6), "1 x 1 grid: one quad of area 9");
  const Mesh wide = MakeGridMesh(4, 1, 2.0);
  d8test::Check(wide.raw().m_V.Count() == 10 && wide.raw().m_F.Count() == 4 && Vtx(wide, 4).DistanceTo(Point3d(1.0, -1.0, 0.0)) < 1e-6 && Vtx(wide, 5).DistanceTo(Point3d(-1.0, 1.0, 0.0)) < 1e-6,
                "4 x 1 grid: x steps first, vertex 4 at (+1, -1), vertex 5 at (-1, +1)");
  const Mesh def = MakeGridMesh();
  d8test::Check(def.raw().m_V.Count() == 121 && def.raw().m_F.Count() == 100 && Near(TotalArea(def), 4.0, 1e-4), "defaults: 10 x 10 cells over size 2");
  d8test::Check(Throws([] { MakeGridMesh(0, 3, 1.0); }) && Throws([] { MakeGridMesh(3, 0, 1.0); }) && Throws([] { MakeGridMesh(-1, 3, 1.0); }), "a cell count below 1 is refused");
  d8test::Check(Throws([] { MakeGridMesh(2, 2, 0.0); }) && Throws([] { MakeGridMesh(2, 2, -1.0); }) && Throws([] { MakeGridMesh(2, 2, std::nan("")); }), "size <= 0 or NaN is refused");
}

// Add Cube bounding box (D8-BLENDER-SPLIT-0179).
// Oracle: a cube of edge s centred on the origin spans [-s/2, s/2] on each axis, volume s^3, surface 6 s^2.
D8_EXTRA_TEST(Sq13MeshAddCubeBoxIsCentredWithTheClosedFormBounds) {
  const Mesh c3 = MakeCubeMesh(3.0);
  d8test::Check(BoxIs(BoxOf(c3), -1.5, 1.5, -1.5, 1.5, -1.5, 1.5, 1e-6), "cube of edge 3: bounding box +-1.5 on every axis");
  d8test::Check(Near(SignedVolume(c3), 27.0, 1e-4) && Near(TotalArea(c3), 54.0, 1e-4) && c3.raw().m_V.Count() == 8 && c3.raw().m_F.Count() == 6 && ClosedAndConsistent(c3), "edge 3: volume 27, area 54, 8 vertices, 6 quads, closed");
  const Mesh d = MakeCubeMesh();
  d8test::Check(BoxIs(BoxOf(d), -1, 1, -1, 1, -1, 1, 1e-6) && Near(SignedVolume(d), 8.0, 1e-5), "default cube: edge 2, bounding box +-1");
  const Mesh thin = MakeCubeMesh(0.5);
  d8test::Check(BoxIs(BoxOf(thin), -0.25, 0.25, -0.25, 0.25, -0.25, 0.25, 1e-7), "edge 0.5: bounding box +-0.25");
  d8test::Check(Throws([] { MakeCubeMesh(0.0); }) && Throws([] { MakeCubeMesh(-1.0); }), "a size <= 0 is refused");
}
