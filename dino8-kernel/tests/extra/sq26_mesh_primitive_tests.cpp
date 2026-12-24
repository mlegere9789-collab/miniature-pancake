// SQ26 mesh squad: mesh primitives with a tessellation count per dimension and an initial smoothness level (MakeMeshPrimitive of dino8/kernel/mesh_sq26.h). Counts follow
// from the lattice or ring construction (worked out per primitive below); volumes and areas are the exact values of the inscribed polyhedron (separate formulas in
// sq26_mesh_support.h), with the analytic solids as a closeness check for the sphere.
#include <cstdlib>
#include <algorithm>
#include <cmath>
#include <set>
#include <stdexcept>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_sq21.h"
#include "dino8/kernel/mesh_sq26.h"
#include "sq26_mesh_support.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel;
using sq26::kPi;
using sq26::MeshEdgeCount;
using sq26::MeshQuadCount;
using sq26::TripleArea;
using sq26::TripleVolume;

bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }
bool Rel(double a, double b, double rel) { return std::fabs(a - b) <= rel * std::fabs(b); }

template <typename F>
bool Refuses(F&& f) {
  try {
    f();
  } catch (const std::invalid_argument&) {
    return true;
  } catch (...) {
    return false;
  }
  return false;
}

void Extent(const Mesh& m, double lo[3], double hi[3]) {
  for (int a = 0; a < 3; ++a) {
    lo[a] = 1e300;
    hi[a] = -1e300;
  }
  for (int i = 0; i < m.raw().m_V.Count(); ++i) {
    const ON_3fPoint& p = m.raw().m_V[i];
    const double c[3] = {p.x, p.y, p.z};
    for (int a = 0; a < 3; ++a) {
      lo[a] = std::min(lo[a], c[a]);
      hi[a] = std::max(hi[a], c[a]);
    }
  }
}

int DistinctCoordinates(const Mesh& m, int axis) {
  std::set<long long> s;
  for (int i = 0; i < m.raw().m_V.Count(); ++i) {
    const ON_3fPoint& p = m.raw().m_V[i];
    const double c[3] = {p.x, p.y, p.z};
    s.insert(std::llround(c[axis] * 1e4));
  }
  return static_cast<int>(s.size());
}

// number of vertices in the plane z = `z` (x, y measured from `cx`, `cy`) whose distance from the axis is `radius`
int VerticesAtRadius(const Mesh& m, double cx, double cy, double z, double radius) {
  int c = 0;
  for (int i = 0; i < m.raw().m_V.Count(); ++i) {
    const ON_3fPoint& p = m.raw().m_V[i];
    if (std::fabs(p.z - z) < 1e-5 && std::fabs(std::hypot(double(p.x) - cx, double(p.y) - cy) - radius) < 1e-5) ++c;
  }
  return c;
}

MeshPrimitiveSpec Box(double l, double w, double h, int nx, int ny, int nz) {
  MeshPrimitiveSpec s;
  s.kind = MeshPrimitiveKind::Box;
  s.length = l;
  s.width = w;
  s.height = h;
  s.length_divisions = nx;
  s.width_divisions = ny;
  s.height_divisions = nz;
  return s;
}
}  // namespace

// Clause list: (1) Box: nx x ny x nz divisions give the lattice on the surface: V = (nx+1)(ny+1)(nz+1) - (nx-1)(ny-1)(nz-1) vertices, F = 2 (nx ny + nx nz + ny nz) quads, E = V + F - 2
// edges (Euler characteristic 2), closed manifold with outward faces, volume l w h, area 2 (l w + l h + w h), extent origin .. origin + sizes, nx + 1, ny + 1, nz + 1 distinct
// coordinates; (2) Cylinder with n corners, H rows, B base rings: V = n (H + 1) + 2 (n (B - 1) + 1), F = n H + 2 (n (B - 1) quads + n triangles), volume (n/2) r^2 sin(2 pi / n) h, area
// 2 n r sin(pi / n) h / 2 ... = n 2 r sin(pi/n) h + n r^2 sin(2 pi / n); (3) Cone: V = n H + 1 + n (B - 1) + 1, n triangles at the apex and n (H - 1) side quads, base as the cylinder, volume
// (1/3) base area h, lateral area n r sin(pi/n) sqrt(h^2 + r^2 cos^2(pi/n)); (4) Sphere with n meridians and S bands: V = 2 + n (S - 1), 2 n triangles and n (S - 2) quads, exact polyhedron
// volume and area, within 1 percent of 4/3 pi r^3 and 4 pi r^2 for n = 64, S = 32, every vertex at distance r; (5) Torus with n and t divisions: n t vertices and n t quads, 2 n t edges, volume
// n sin(2 pi / n) x (t / 2) r^2 sin(2 pi / t) x R; (6) the object carries the smoothness level 0 to 4 asked for and its display after level k has the Catmull-Clark counts
// (F_1 = number of corners, then 4 F, V' = V + E + F); (7) refusals, and counts that the chosen kind does not use are not checked.
D8_EXTRA_TEST(Sq26MeshPrimitivesFollowTheirTessellationCountsAndClosedForms) {
  // ---- box ----
  {
    const int cases[3][3] = {{1, 1, 1}, {2, 3, 4}, {3, 1, 2}};
    for (const auto& c : cases) {
      const int nx = c[0], ny = c[1], nz = c[2];
      MeshPrimitiveSpec spec = Box(6.0, 4.0, 2.0, nx, ny, nz);
      spec.origin = Point3d(2, -3, 5);
      const SmoothMeshObject o = MakeMeshPrimitive(spec);
      const Mesh& m = o.cage;
      const int expect_v = (nx + 1) * (ny + 1) * (nz + 1) - (nx - 1) * (ny - 1) * (nz - 1);
      const int expect_f = 2 * (nx * ny + nx * nz + ny * nz);
      d8test::Check(m.raw().m_V.Count() == expect_v && m.raw().m_F.Count() == expect_f && MeshQuadCount(m) == expect_f, "box: V = (nx+1)(ny+1)(nz+1) - (nx-1)(ny-1)(nz-1) vertices and 2 (nx ny + nx nz + ny nz) quads");
      d8test::Check(MeshEdgeCount(m) == expect_v + expect_f - 2 && m.IsClosedManifold(), "box: E = V + F - 2 edges and a closed manifold");
      d8test::Check(Rel(TripleVolume(m), 48.0, 1e-5) && Rel(TripleArea(m), 2 * (24.0 + 12.0 + 8.0), 1e-5), "box 6 x 4 x 2: outward, volume 48 and area 88");
      double lo[3], hi[3];
      Extent(m, lo, hi);
      d8test::Check(Near(lo[0], 2, 1e-5) && Near(hi[0], 8, 1e-5) && Near(lo[1], -3, 1e-5) && Near(hi[1], 1, 1e-5) && Near(lo[2], 5, 1e-5) && Near(hi[2], 7, 1e-5), "box at origin (2,-3,5): extent x 2..8, y -3..1, z 5..7");
      d8test::Check(DistinctCoordinates(m, 0) == nx + 1 && DistinctCoordinates(m, 1) == ny + 1 && DistinctCoordinates(m, 2) == nz + 1, "box: nx + 1, ny + 1 and nz + 1 distinct coordinates");
      d8test::Check(o.level == 0 && !o.refined, "box: smoothness level 0 by default");
    }
    // 2 x 3 x 4 divisions in the lattice: the x coordinates are 2 + 6 i / 2
    const SmoothMeshObject o = MakeMeshPrimitive(Box(6.0, 4.0, 2.0, 2, 3, 4));
    std::set<long long> xs;
    for (int i = 0; i < o.cage.raw().m_V.Count(); ++i) xs.insert(std::llround(o.cage.raw().m_V[i].x * 1000));
    d8test::Check(xs == std::set<long long>({0, 3000, 6000}), "box 2 x 3 x 4: the x coordinates are 0, 3, 6");
  }
  // ---- cylinder ----
  {
    MeshPrimitiveSpec s;
    s.kind = MeshPrimitiveKind::Cylinder;
    s.origin = Point3d(1, 2, 3);
    s.radius = 2.0;
    s.height = 5.0;
    s.axis_divisions = 12;
    s.height_divisions = 3;
    s.base_divisions = 2;
    const SmoothMeshObject o = MakeMeshPrimitive(s);
    const Mesh& m = o.cage;
    const int n = 12, H = 3, B = 2;
    const int expect_v = n * (H + 1) + 2 * (n * (B - 1) + 1), expect_f = n * H + 2 * (n * (B - 1) + n);
    d8test::Check(m.raw().m_V.Count() == expect_v && expect_v == 74 && m.raw().m_F.Count() == expect_f && expect_f == 84, "cylinder 12 x 3 x 2: 74 vertices and 84 faces");
    d8test::Check(MeshQuadCount(m) == n * H + 2 * n * (B - 1) && m.raw().m_F.Count() - MeshQuadCount(m) == 2 * n, "cylinder: 60 quads and 24 triangles (a fan on each cap)");
    d8test::Check(MeshEdgeCount(m) == expect_v + expect_f - 2 && m.IsClosedManifold(), "cylinder: E = V + F - 2 and closed");
    const double area_poly = n / 2.0 * 4.0 * std::sin(2 * kPi / n);
    d8test::Check(Rel(TripleVolume(m), area_poly * 5.0, 1e-5), "cylinder: outward, volume (n/2) r^2 sin(2 pi/n) h");
    d8test::Check(Rel(TripleArea(m), n * 2 * 2.0 * std::sin(kPi / n) * 5.0 + 2 * area_poly, 1e-5), "cylinder: area n 2 r sin(pi/n) h + 2 base polygons");
    double lo[3], hi[3];
    Extent(m, lo, hi);
    d8test::Check(Near(lo[2], 3, 1e-5) && Near(hi[2], 8, 1e-5) && Near(hi[0], 3, 1e-5) && Near(lo[0], -1, 1e-5), "cylinder at (1,2,3): z from 3 to 8, x from -1 to 3 (radius 2)");
    d8test::Check(DistinctCoordinates(m, 2) == H + 1, "cylinder: H + 1 = 4 distinct heights");
    d8test::Check(VerticesAtRadius(m, 1, 2, 3, 2.0) == 12 && VerticesAtRadius(m, 1, 2, 3, 1.0) == 12 && VerticesAtRadius(m, 1, 2, 3, 0.0) == 1 && VerticesAtRadius(m, 1, 2, 8, 2.0) == 12 && VerticesAtRadius(m, 1, 2, 8, 1.0) == 12 && VerticesAtRadius(m, 1, 2, 8, 0.0) == 1,
                  "cylinder: each cap has the rim ring (radius 2), one inner ring at radius r / 2 = 1 and a centre vertex");
    // a single row and a single base ring
    MeshPrimitiveSpec t = s;
    t.height_divisions = 1;
    t.base_divisions = 1;
    t.axis_divisions = 5;
    const Mesh p = MakeMeshPrimitive(t).cage;
    d8test::Check(p.raw().m_V.Count() == 5 * 2 + 2 && p.raw().m_F.Count() == 5 + 10 && MeshQuadCount(p) == 5 && p.IsClosedManifold() && Rel(TripleVolume(p), 2.5 * 4.0 * std::sin(2 * kPi / 5) * 5.0, 1e-5),
                  "cylinder 5 x 1 x 1: 12 vertices, 5 quads and 10 triangles, volume of the pentagonal prism");
  }
  // ---- cone ----
  {
    MeshPrimitiveSpec s;
    s.kind = MeshPrimitiveKind::Cone;
    s.radius = 3.0;
    s.height = 4.0;
    s.axis_divisions = 10;
    s.height_divisions = 3;
    s.base_divisions = 2;
    const SmoothMeshObject o = MakeMeshPrimitive(s);
    const Mesh& m = o.cage;
    const int n = 10, H = 3, B = 2;
    const int expect_v = n * H + 1 + n * (B - 1) + 1;
    const int expect_f = n + n * (H - 1) + n * (B - 1) + n;
    d8test::Check(m.raw().m_V.Count() == expect_v && expect_v == 42 && m.raw().m_F.Count() == expect_f && expect_f == 50, "cone 10 x 3 x 2: 42 vertices and 50 faces");
    d8test::Check(MeshQuadCount(m) == n * (H - 1) + n * (B - 1) && m.raw().m_F.Count() - MeshQuadCount(m) == 2 * n && MeshEdgeCount(m) == expect_v + expect_f - 2 && m.IsClosedManifold(), "cone: 30 quads, 20 triangles (apex fan and base fan), E = V + F - 2, closed");
    const double base = n / 2.0 * 9.0 * std::sin(2 * kPi / n);
    d8test::Check(Rel(TripleVolume(m), base * 4.0 / 3.0, 1e-5), "cone: outward, volume (1/3) base polygon x h");
    const double lateral = n * 3.0 * std::sin(kPi / n) * std::sqrt(16.0 + 9.0 * std::cos(kPi / n) * std::cos(kPi / n));
    d8test::Check(Rel(TripleArea(m), lateral + base, 1e-5), "cone: area n r sin(pi/n) sqrt(h^2 + r^2 cos^2(pi/n)) + base polygon");
    bool apex = false;
    int at_top = 0;
    for (int i = 0; i < m.raw().m_V.Count(); ++i) {
      const ON_3fPoint& p = m.raw().m_V[i];
      if (std::fabs(p.z - 4.0f) < 1e-5) {
        ++at_top;
        apex = std::fabs(p.x) < 1e-6 && std::fabs(p.y) < 1e-6;
      }
    }
    d8test::Check(at_top == 1 && apex && DistinctCoordinates(m, 2) == H + 1, "cone: a single apex vertex at (0,0,4) and H + 1 = 4 distinct heights");
    d8test::Check(VerticesAtRadius(m, 0, 0, 0, 3.0) == 10 && VerticesAtRadius(m, 0, 0, 0, 1.5) == 10 && VerticesAtRadius(m, 0, 0, 0, 0.0) == 1 && VerticesAtRadius(m, 0, 0, 4.0 / 3.0, 2.0) == 10 && VerticesAtRadius(m, 0, 0, 8.0 / 3.0, 1.0) == 10,
                  "cone: the base has the rim ring (radius 3), one inner ring at 3/2 and a centre; the side rings at heights 4/3 and 8/3 have radius 2 and 1");
  }
  // ---- sphere ----
  {
    MeshPrimitiveSpec s;
    s.kind = MeshPrimitiveKind::Sphere;
    s.origin = Point3d(0, 0, 1);
    s.radius = 2.0;
    s.axis_divisions = 64;
    s.height_divisions = 32;
    const SmoothMeshObject o = MakeMeshPrimitive(s);
    const Mesh& m = o.cage;
    const int n = 64, S = 32;
    d8test::Check(m.raw().m_V.Count() == 2 + n * (S - 1) && m.raw().m_F.Count() == 2 * n + n * (S - 2) && MeshQuadCount(m) == n * (S - 2), "sphere 64 x 32: 1986 vertices, 128 triangles and 1920 quads");
    d8test::Check(MeshEdgeCount(m) == m.raw().m_V.Count() + m.raw().m_F.Count() - 2 && m.IsClosedManifold(), "sphere: E = V + F - 2, closed");
    std::vector<std::pair<double, double>> pr;
    for (int j = 0; j <= S; ++j) {
      const double th = kPi * j / S;
      pr.push_back({j == 0 || j == S ? 0.0 : 2.0 * std::sin(th), -2.0 * std::cos(th)});
    }
    double ev, ea;
    sq26::PolyhedronOfRevolution(pr, n, false, &ev, &ea);
    d8test::Check(Rel(TripleVolume(m), ev, 2e-5) && Rel(TripleArea(m), ea, 2e-5), "sphere: outward, volume and area equal the exact polyhedron values");
    d8test::Check(Rel(TripleVolume(m), 4.0 / 3.0 * kPi * 8.0, 1e-2) && Rel(TripleArea(m), 4 * kPi * 4.0, 1e-2), "sphere: within 1 percent of 4/3 pi r^3 and 4 pi r^2");
    bool on = true;
    for (int i = 0; i < m.raw().m_V.Count(); ++i) {
      const ON_3fPoint& p = m.raw().m_V[i];
      on = on && std::fabs(std::sqrt(double(p.x) * p.x + double(p.y) * p.y + (double(p.z) - 1.0) * (double(p.z) - 1.0)) - 2.0) < 1e-5;
    }
    double lo[3], hi[3];
    Extent(m, lo, hi);
    d8test::Check(on && Near(lo[2], -1, 1e-5) && Near(hi[2], 3, 1e-5), "sphere at (0,0,1), r = 2: every vertex at distance 2 from the centre, poles at z = -1 and 3");
  }
  // ---- torus ----
  {
    MeshPrimitiveSpec s;
    s.kind = MeshPrimitiveKind::Torus;
    s.radius = 5.0;
    s.tube_radius = 1.0;
    s.axis_divisions = 24;
    s.tube_divisions = 12;
    const SmoothMeshObject o = MakeMeshPrimitive(s);
    const Mesh& m = o.cage;
    const int n = 24, t = 12;
    d8test::Check(m.raw().m_V.Count() == n * t && m.raw().m_F.Count() == n * t && MeshQuadCount(m) == n * t && MeshEdgeCount(m) == 2 * n * t && m.IsClosedManifold(), "torus 24 x 12: 288 vertices, 288 quads, 576 edges, closed (Euler 0)");
    const double vol = n * std::sin(2 * kPi / n) * (t / 2.0) * 1.0 * std::sin(2 * kPi / t) * 5.0;
    d8test::Check(Rel(TripleVolume(m), vol, 1e-5), "torus: outward, volume n sin(2 pi / n) (t/2) r^2 sin(2 pi / t) R");
    // the 12-gon tube has (12 / 2 pi) sin(2 pi / 12) = 0.955 of the circle's area and the 24 steps round the axis another 0.9886: 5.6 percent below 2 pi^2 R r^2
    d8test::Check(Rel(TripleVolume(m), 2 * kPi * kPi * 5.0, 7e-2) && TripleVolume(m) < 2 * kPi * kPi * 5.0, "torus: below and within 7 percent of 2 pi^2 R r^2");
    double lo[3], hi[3];
    Extent(m, lo, hi);
    d8test::Check(Near(hi[0], 6, 1e-5) && Near(lo[0], -6, 1e-5) && Near(hi[2], 1, 1e-5) && Near(lo[2], -1, 1e-5), "torus R = 5, r = 1: extent +-6 in x and y, +-1 in z");
  }
  // ---- smoothness ----
  {
    for (int level = 0; level <= 4; ++level) {
      MeshPrimitiveSpec spec = Box(2.0, 2.0, 2.0, 2, 2, 2);
      spec.smoothness = level;
      const SmoothMeshObject o = MakeMeshPrimitive(spec);
      d8test::Check(o.level == level && !o.refined && o.cage.raw().m_F.Count() == 24, "smoothness level is stored with the object and the cage stays the 24-quad primitive");
      const Mesh shown = SmoothMeshDisplay(o);
      // Catmull-Clark counts of the cage: V0 = 26, E0 = 48, F0 = 24 quads (96 corners)
      long long v = 26, e = 48, f = 24, corners = 96;
      for (int k = 0; k < level; ++k) {
        v = v + e + f;
        e = 2 * e + corners;
        f = corners;
        corners = 4 * f;
      }
      d8test::Check(shown.raw().m_F.Count() == f && shown.raw().m_V.Count() == v, "the displayed mesh after level k has the Catmull-Clark counts (V + E + F, one quad per corner)");
    }
    MeshPrimitiveSpec torus;
    torus.kind = MeshPrimitiveKind::Torus;
    torus.axis_divisions = 8;
    torus.tube_divisions = 6;
    torus.smoothness = 3;
    const SmoothMeshObject o = MakeMeshPrimitive(torus);
    const Mesh shown = SmoothMeshDisplay(o);
    d8test::Check(o.level == 3 && shown.raw().m_F.Count() == 48 * 4 * 4 * 4, "torus 8 x 6 at level 3: 48 x 64 = 3072 displayed quads");
    MeshPrimitiveSpec sph;
    sph.kind = MeshPrimitiveKind::Sphere;
    sph.axis_divisions = 6;
    sph.height_divisions = 4;
    sph.smoothness = 2;
    const Mesh sshown = SmoothMeshDisplay(MakeMeshPrimitive(sph));
    // sphere cage: 12 triangles + 12 quads = 36 + 48 = 84 corners: level 1 gives 84 quads, level 2 gives 336
    d8test::Check(sshown.raw().m_F.Count() == 336, "sphere 6 x 4 at level 2: 84 corners give 84 quads, then 336");
  }
  // ---- refusals ----
  {
    for (const int bad : {-1, 5}) {
      MeshPrimitiveSpec s;
      s.smoothness = bad;
      d8test::Check(Refuses([&] { MakeMeshPrimitive(s); }), "a smoothness level of -1 or 5 is refused");
    }
    for (const int ok : {0, 4}) {
      MeshPrimitiveSpec s;
      s.smoothness = ok;
      d8test::Check(!Refuses([&] { MakeMeshPrimitive(s); }), "smoothness levels 0 and 4 are accepted");
    }
    d8test::Check(Refuses([&] { MakeMeshPrimitive(Box(1, 1, 1, 0, 1, 1)); }) && Refuses([&] { MakeMeshPrimitive(Box(1, 1, 1, 1, 0, 1)); }) && Refuses([&] { MakeMeshPrimitive(Box(1, 1, 1, 1, 1, 0)); }) && !Refuses([&] { MakeMeshPrimitive(Box(1, 1, 1, 1, 1, 1)); }), "box: a division count of 0 in any direction is refused, 1 is accepted");
    d8test::Check(Refuses([&] { MakeMeshPrimitive(Box(0, 1, 1, 1, 1, 1)); }) && Refuses([&] { MakeMeshPrimitive(Box(1, -1, 1, 1, 1, 1)); }) && Refuses([&] { MakeMeshPrimitive(Box(1, 1, std::nan(""), 1, 1, 1)); }) && Refuses([&] { MakeMeshPrimitive(Box(INFINITY, 1, 1, 1, 1, 1)); }), "box: a zero, negative, NaN or infinite extent is refused");
    MeshPrimitiveSpec cyl;
    cyl.kind = MeshPrimitiveKind::Cylinder;
    MeshPrimitiveSpec c1 = cyl, c2 = cyl, c3 = cyl, c4 = cyl, c5 = cyl, c6 = cyl;
    c1.axis_divisions = 2;
    c2.height_divisions = 0;
    c3.base_divisions = 0;
    c4.radius = 0;
    c5.height = -1;
    c6.axis_divisions = 3;
    d8test::Check(Refuses([&] { MakeMeshPrimitive(c1); }) && Refuses([&] { MakeMeshPrimitive(c2); }) && Refuses([&] { MakeMeshPrimitive(c3); }) && Refuses([&] { MakeMeshPrimitive(c4); }) && Refuses([&] { MakeMeshPrimitive(c5); }) && !Refuses([&] { MakeMeshPrimitive(c6); }),
                  "cylinder: 2 axis divisions, 0 height or base divisions, a zero radius and a negative height are refused, 3 axis divisions are accepted");
    MeshPrimitiveSpec cone = cyl;
    cone.kind = MeshPrimitiveKind::Cone;
    MeshPrimitiveSpec k1 = cone, k2 = cone;
    k1.axis_divisions = 2;
    k2.height = 0;
    d8test::Check(Refuses([&] { MakeMeshPrimitive(k1); }) && Refuses([&] { MakeMeshPrimitive(k2); }) && !Refuses([&] { MakeMeshPrimitive(cone); }), "cone: 2 axis divisions and a zero height are refused");
    MeshPrimitiveSpec sph;
    sph.kind = MeshPrimitiveKind::Sphere;
    MeshPrimitiveSpec s1 = sph, s2 = sph, s3 = sph, s4 = sph;
    s1.axis_divisions = 2;
    s2.height_divisions = 1;
    s3.radius = -2;
    s4.height_divisions = 2;
    d8test::Check(Refuses([&] { MakeMeshPrimitive(s1); }) && Refuses([&] { MakeMeshPrimitive(s2); }) && Refuses([&] { MakeMeshPrimitive(s3); }) && !Refuses([&] { MakeMeshPrimitive(s4); }), "sphere: 2 axis divisions, 1 height division and a negative radius are refused, 2 height divisions are accepted");
    MeshPrimitiveSpec tor;
    tor.kind = MeshPrimitiveKind::Torus;
    MeshPrimitiveSpec t1 = tor, t2 = tor, t3 = tor, t4 = tor, t5 = tor;
    t1.axis_divisions = 2;
    t2.tube_divisions = 2;
    t3.tube_radius = 1.0;  // equal to the radius
    t4.tube_radius = 1.5;
    t5.tube_radius = 0.99;
    d8test::Check(Refuses([&] { MakeMeshPrimitive(t1); }) && Refuses([&] { MakeMeshPrimitive(t2); }) && Refuses([&] { MakeMeshPrimitive(t3); }) && Refuses([&] { MakeMeshPrimitive(t4); }) && !Refuses([&] { MakeMeshPrimitive(t5); }),
                  "torus: 2 divisions round the axis or the tube, and a tube radius equal to or above the torus radius are refused, 0.99 is accepted");
    MeshPrimitiveSpec far_away;
    far_away.origin = Point3d(std::nan(""), 0, 0);
    d8test::Check(Refuses([&] { MakeMeshPrimitive(far_away); }), "a non-finite origin is refused");
    // counts the kind does not use are not looked at
    MeshPrimitiveSpec unused = Box(1, 1, 1, 1, 1, 1);
    unused.axis_divisions = 0;
    unused.tube_divisions = 0;
    unused.base_divisions = 0;
    unused.radius = -1;
    MeshPrimitiveSpec unused_t;
    unused_t.kind = MeshPrimitiveKind::Torus;
    unused_t.length_divisions = 0;
    unused_t.height = -3;
    d8test::Check(!Refuses([&] { MakeMeshPrimitive(unused); }) && !Refuses([&] { MakeMeshPrimitive(unused_t); }), "settings a primitive does not use (a box's axis divisions and radius, a torus's length divisions and height) are not checked");
  }
}
