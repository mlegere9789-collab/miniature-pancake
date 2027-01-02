// SQ15 mesh squad: Add Quad Sphere (D8-BLENDER-MESH-0104), normal smoothing by angle (D8-BLENDER-CENSUS-1940) and the rise:run slope entry
// (D8-SKETCHUP-CENSUS-0122) against closed forms. Volumes, areas, orientation and counts are measured with the helpers of sq10_mesh_support.h,
// which share no code with the functions under test.
#include <algorithm>
#include <cmath>
#include <set>
#include <stdexcept>
#include <string>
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

// The independent expectation of the quad sphere: the cube surface grid points (a, b, c) in {-1, -1 + 2 / n, ..., 1}^3 with max |coordinate| = 1,
// listed with z slowest then y then x, scaled to length r.
std::vector<Point3d> ExpectedQuadSphere(int n, double r) {
  std::vector<Point3d> out;
  for (int k = 0; k <= n; ++k)
    for (int j = 0; j <= n; ++j)
      for (int i = 0; i <= n; ++i) {
        if (i != 0 && i != n && j != 0 && j != n && k != 0 && k != n) continue;
        const double a = -1.0 + 2.0 * i / n, b = -1.0 + 2.0 * j / n, c = -1.0 + 2.0 * k / n;
        const double s = r / std::sqrt(a * a + b * b + c * c);
        out.push_back(Point3d(a * s, b * s, c * s));
      }
  return out;
}

Vector3d FaceNormal(const Mesh& m, int f) {
  const std::vector<int> r = Ring(m, f);
  Vector3d n(0, 0, 0);
  for (size_t k = 0; k < r.size(); ++k) {
    const Point3d a = Vtx(m, r[k]), b = Vtx(m, r[(k + 1) % r.size()]);
    n.x += (a.y - b.y) * (a.z + b.z);
    n.y += (a.z - b.z) * (a.x + b.x);
    n.z += (a.x - b.x) * (a.y + b.y);
  }
  n.Unitize();
  return n;
}

Point3d Centroid(const Mesh& m, int f) {
  const std::vector<int> r = Ring(m, f);
  Vector3d s(0, 0, 0);
  for (int v : r) s += Vtx(m, v) - Point3d::Origin;
  s /= static_cast<double>(r.size());
  return Point3d::Origin + s;
}

}  // namespace

// Add Quad Sphere (D8-BLENDER-MESH-0104, narrowed). Clause list: (1) 6 n^2 + 2 vertices, 12 n^2 edges, 6 n^2 quad faces, Euler characteristic 2, closed
// and consistently wound; (2) every vertex at the radius; (3) the vertices are exactly the cube surface grid points pushed radially to the sphere, in
// the order z slowest, then y, then x; (4) exactly eight vertices of valence 3 (the cube corners) and the rest valence 4; (5) every face normal points
// away from the centre, for all six sides, and the six sides come as +x, +y, +z, -x, -y, -z with n^2 quads each, row by row; (6) one cut is the cube
// of half side r / sqrt(3): volume 8 r^3 / (3 sqrt 3), area 8 r^2; (7) the mesh area and volume stay below those of the sphere and tend to them
// (above 97 % at 8 cuts); (8) the default is 4 cuts of radius 1; (9) invalid arguments are refused.
D8_EXTRA_TEST(Sq15MeshQuadSphereHasTheClosedFormGrid) {
  for (const int n : {1, 2, 3, 5}) {
    const double r = n == 2 ? 2.5 : 1.0;
    const Mesh m = MakeQuadSphereMesh(n, r);
    const Counts c = CountsOf(m);
    d8test::Check(c.v == 6 * n * n + 2 && c.e == 12 * n * n && c.f == 6 * n * n && c.Euler() == 2,
                  W("quad sphere n = %.0f: V 6n^2+2, E 12n^2, F 6n^2, Euler 2 (got V %.0f E %.0f F %.0f)", n, c.v, c.e, c.f));
    bool all_quads = true;
    for (int f = 0; f < m.raw().m_F.Count(); ++f) all_quads = all_quads && m.raw().m_F[f].IsQuad();
    d8test::Check(all_quads && ClosedAndConsistent(m), W("quad sphere n = %.0f: only quads, closed, every edge once each way", n));
    const std::vector<Point3d> expect = ExpectedQuadSphere(n, r);
    bool same = static_cast<int>(expect.size()) == m.raw().m_V.Count();
    for (size_t i = 0; same && i < expect.size(); ++i) same = Vtx(m, static_cast<int>(i)).DistanceTo(expect[i]) < 1e-5;
    d8test::Check(same, W("quad sphere n = %.0f: vertex i is the i-th cube surface grid point pushed to radius %.1f", n, r));
    bool on_sphere = true;
    for (int i = 0; i < m.raw().m_V.Count(); ++i) on_sphere = on_sphere && std::abs((Vtx(m, i) - Point3d::Origin).Length() - r) < 1e-5;
    d8test::Check(on_sphere, W("quad sphere n = %.0f: every vertex at distance %.1f from the centre", n, r));
    // valence: edges per vertex.
    std::vector<int> val(static_cast<size_t>(m.raw().m_V.Count()), 0);
    for (const auto& kv : EdgeUses(m)) {
      ++val[static_cast<size_t>(kv.first.first)];
      ++val[static_cast<size_t>(kv.first.second)];
    }
    int v3 = 0, v4 = 0, other = 0;
    for (int d : val) (d == 3 ? v3 : d == 4 ? v4 : other)++;
    d8test::Check(v3 == 8 && v4 == c.v - 8 && other == 0, W("quad sphere n = %.0f: 8 vertices of valence 3, the others 4 (got %.0f of valence 3)", n, v3));
    // outward normals and side order.
    bool outward = true, order = true;
    for (int f = 0; f < c.f; ++f) {
      const Point3d g = Centroid(m, f);
      outward = outward && FaceNormal(m, f) * (g - Point3d::Origin) > 0.0;
      const int side = f / (n * n);
      const double comp[3] = {g.x, g.y, g.z};
      const int axis = side % 3;
      const bool plus = side < 3;
      // the face is on its side: its centroid has the largest |coordinate| on that axis, with the right sign.
      const double along = comp[axis];
      order = order && (plus ? along > 0 : along < 0) && std::abs(along) >= std::abs(comp[(axis + 1) % 3]) - 1e-9 && std::abs(along) >= std::abs(comp[(axis + 2) % 3]) - 1e-9;
    }
    d8test::Check(outward, W("quad sphere n = %.0f: every face normal points away from the centre", n));
    d8test::Check(order, W("quad sphere n = %.0f: faces come as +x, +y, +z, -x, -y, -z blocks of n^2", n));
  }
  // Row-by-row inside a side (n = 3, +x side: u runs along y, v along z): face u + 3 v has centroid y rising with u and z with v.
  {
    const Mesh m = MakeQuadSphereMesh(3, 1.0);
    bool rows = true;
    for (int v = 0; v < 3; ++v)
      for (int u = 0; u < 3; ++u) {
        const Point3d g = Centroid(m, u + 3 * v);
        const double ey = -1.0 + (2.0 * u + 1.0) / 3.0, ez = -1.0 + (2.0 * v + 1.0) / 3.0;
        rows = rows && (ey > 0.2 ? g.y > 0.1 : ey < -0.2 ? g.y < -0.1 : std::abs(g.y) < 0.1) && (ez > 0.2 ? g.z > 0.1 : ez < -0.2 ? g.z < -0.1 : std::abs(g.z) < 0.1);
      }
    d8test::Check(rows, "quad sphere: inside the +x side the faces run along y first, then z");
  }
  // (6) one cut is the cube of half side r / sqrt(3).
  {
    const double r = 2.0, side = 2.0 * r / std::sqrt(3.0);
    const Mesh m = MakeQuadSphereMesh(1, r);
    d8test::Check(Near(SignedVolume(m), side * side * side, 1e-4) && Near(TotalArea(m), 6.0 * side * side, 1e-4),
                  W("quad sphere with one cut and radius 2: the cube of side 2 r / sqrt 3 (volume %.5f, area %.5f)", SignedVolume(m), TotalArea(m)));
  }
  // (7) the sphere bounds.
  {
    const double r = 1.5, sphere_area = 4.0 * kPi * r * r, sphere_vol = 4.0 / 3.0 * kPi * r * r * r;
    const Mesh m8 = MakeQuadSphereMesh(8, r);
    const double a = TotalArea(m8), v = SignedVolume(m8);
    d8test::Check(a < sphere_area && a > 0.97 * sphere_area && v < sphere_vol && v > 0.97 * sphere_vol,
                  W("quad sphere with 8 cuts: area %.4f of 4 pi r^2 and volume %.4f of the ball's", a / sphere_area, v / sphere_vol));
    const Mesh m1 = MakeQuadSphereMesh(1, r);
    d8test::Check(TotalArea(m1) < 0.7 * sphere_area, "quad sphere with 1 cut is far below the sphere (area 2 / pi of it)");
  }
  // (8) defaults: 4 cuts, radius 1.
  {
    const Mesh m = MakeQuadSphereMesh();
    const std::vector<Point3d> expect = ExpectedQuadSphere(4, 1.0);
    bool same = static_cast<int>(expect.size()) == m.raw().m_V.Count() && m.raw().m_F.Count() == 96;
    for (size_t i = 0; same && i < expect.size(); ++i) same = Vtx(m, static_cast<int>(i)).DistanceTo(expect[i]) < 1e-5;
    d8test::Check(same, "quad sphere defaults: 4 cuts, radius 1");
  }
  // (9) refusals.
  d8test::Check(Throws([] { MakeQuadSphereMesh(0, 1.0); }) && Throws([] { MakeQuadSphereMesh(-3, 1.0); }) && Throws([] { MakeQuadSphereMesh(257, 1.0); }),
                "quad sphere: 0, negative or more than 256 cuts are refused");
  d8test::Check(Throws([] { MakeQuadSphereMesh(2, 0.0); }) && Throws([] { MakeQuadSphereMesh(2, -1.0); }) && Throws([] { MakeQuadSphereMesh(2, std::nan("")); }) &&
                    !Throws([] { MakeQuadSphereMesh(256, 1.0); }),
                "quad sphere: radius 0, negative or NaN is refused, 256 cuts is the accepted maximum");
}

namespace {

Mesh Triangles(const std::vector<Point3d>& pts, const std::vector<std::vector<int>>& faces) {
  Mesh m;
  for (const Point3d& p : pts) m.raw().m_V.Append(ON_3fPoint(float(p.x), float(p.y), float(p.z)));
  for (const auto& f : faces) f.size() == 3 ? AddTri(m, f[0], f[1], f[2]) : AddQuad(m, f[0], f[1], f[2], f[3]);
  return m;
}

bool NearV(const Vector3d& a, double x, double y, double z, double tol) { return (a - Vector3d(x, y, z)).Length() < tol; }

}  // namespace

// Normal smoothing by angle (D8-BLENDER-CENSUS-1940, narrowed to the corner-normal rule). Clause list: (1) a cube (all dihedral angles 90 degrees) stays
// flat below 90 degrees, and from exactly 90 degrees up every corner normal is (+-1, +-1, +-1) / sqrt 3; (2) a 12-sided prism: sides join at 30 degrees, so
// at 45 degrees a side corner normal is the radial direction and the caps stay (0, 0, +-1), while at 29 degrees the sides stay flat; (3) the faces
// around a vertex are averaged weighted by their interior angle at the vertex, not by area and not equally (a fold of 60 degrees whose faces have 90
// and 45 degree corners at one vertex: normal (0, sin 60, 2 + cos 60) / |.|); (4) the edge angle is the face-normal angle, so the same fold is flat
// at 59 degrees and smooth at 61 degrees; (5) an edge shared by three faces never joins them; (6) one list of corner normals per face, 3 for a
// triangle and 4 for a quad; (7) an angle of 0 joins coplanar faces only, and angles below 0 or above 180 or NaN are refused; (9) a degenerate face has the zero normal and adds nothing to its neighbours; (8) faces reached only through a chain of neighbours around the vertex are included (a square pyramid at 70 degrees shares one apex normal across its opposite faces).
D8_EXTRA_TEST(Sq15MeshAutoSmoothCornerNormalsFollowTheAngleRule) {
  const double s3 = 1.0 / std::sqrt(3.0);
  // (1) cube.
  {
    const Mesh cube = QuadBox(-1, -1, -1, 1, 1, 1);
    const auto flat = AutoSmoothCornerNormals(cube, 89.0);
    bool ok = flat.size() == 6;
    for (size_t f = 0; ok && f < flat.size(); ++f) {
      ok = flat[f].size() == 4;
      const Vector3d n = FaceNormal(cube, static_cast<int>(f));
      for (size_t k = 0; ok && k < 4; ++k) ok = (flat[f][k] - n).Length() < 1e-6;
    }
    d8test::Check(ok, "cube at 89 degrees: 6 faces with 4 corners, every corner normal equals its face normal");
    for (const double a : {90.0, 91.0, 180.0}) {
      const auto smooth = AutoSmoothCornerNormals(cube, a);
      bool sm = smooth.size() == 6;
      for (size_t f = 0; sm && f < smooth.size(); ++f)
        for (size_t k = 0; sm && k < smooth[f].size(); ++k) {
          const Point3d p = Vtx(cube, cube.raw().m_F[static_cast<int>(f)].vi[k]);
          sm = NearV(smooth[f][k], p.x * s3, p.y * s3, p.z * s3, 1e-6);
        }
      d8test::Check(sm, W("cube at %.0f degrees: each corner normal is (+-1, +-1, +-1) / sqrt 3 pointing out of its cube corner", a));
    }
  }
  // (2) 12-sided prism, radius 1, height 2, caps as triangle fans around centre vertices.
  {
    const int n = 12;
    std::vector<Point3d> pts;
    for (int i = 0; i < n; ++i) pts.push_back(Point3d(std::cos(2 * kPi * i / n), std::sin(2 * kPi * i / n), -1.0));
    for (int i = 0; i < n; ++i) pts.push_back(Point3d(std::cos(2 * kPi * i / n), std::sin(2 * kPi * i / n), 1.0));
    pts.push_back(Point3d(0, 0, -1.0));  // 24
    pts.push_back(Point3d(0, 0, 1.0));   // 25
    std::vector<std::vector<int>> faces;
    for (int i = 0; i < n; ++i) faces.push_back({i, (i + 1) % n, n + (i + 1) % n, n + i});  // side i (outward)
    for (int i = 0; i < n; ++i) faces.push_back({24, (i + 1) % n, i});                     // bottom fan, facing down
    for (int i = 0; i < n; ++i) faces.push_back({25, n + i, n + (i + 1) % n});             // top fan, facing up
    const Mesh prism = Triangles(pts, faces);
    const auto sm = AutoSmoothCornerNormals(prism, 45.0);
    bool sides = sm.size() == 36, caps = true;
    for (int i = 0; sides && i < n; ++i) {
      // corner 0 of side i is bottom vertex i, corner 1 bottom vertex i + 1, corner 2 top vertex i + 1, corner 3 top vertex i.
      const double a0 = 2 * kPi * i / n, a1 = 2 * kPi * (i + 1) / n;
      sides = sides && NearV(sm[static_cast<size_t>(i)][0], std::cos(a0), std::sin(a0), 0, 1e-5) && NearV(sm[static_cast<size_t>(i)][1], std::cos(a1), std::sin(a1), 0, 1e-5) &&
              NearV(sm[static_cast<size_t>(i)][2], std::cos(a1), std::sin(a1), 0, 1e-5) && NearV(sm[static_cast<size_t>(i)][3], std::cos(a0), std::sin(a0), 0, 1e-5);
    }
    for (int i = 0; i < n; ++i)
      for (int k = 0; k < 3; ++k) caps = caps && NearV(sm[static_cast<size_t>(n + i)][static_cast<size_t>(k)], 0, 0, -1, 1e-5) && NearV(sm[static_cast<size_t>(2 * n + i)][static_cast<size_t>(k)], 0, 0, 1, 1e-5);
    d8test::Check(sides, "12-gon prism at 45 degrees: side corner normals are the radial direction (the 30 degree edges join, the 90 degree rim does not)");
    d8test::Check(caps, "12-gon prism at 45 degrees: the cap fans keep (0, 0, -1) and (0, 0, 1)");
    const auto fl = AutoSmoothCornerNormals(prism, 29.0);
    bool flat = true;
    for (int i = 0; i < n; ++i) {
      const double am = 2 * kPi * (i + 0.5) / n;
      for (int k = 0; k < 4; ++k) flat = flat && NearV(fl[static_cast<size_t>(i)][static_cast<size_t>(k)], std::cos(am), std::sin(am), 0, 1e-5);
    }
    d8test::Check(flat, "12-gon prism at 29 degrees: each side keeps its own face normal (30 degree edges stay sharp)");
  }
  // (3), (4) fold of 60 degrees. A = (v, (1,0,0), (0,1,0)) normal +z with a 90 degree corner at v and 45 degrees at (1,0,0); B = (v, w, (1,0,0))
  // with w = (1, -cos 60, sin 60): normal (0, sin 60, cos 60), 45 degrees at v and 90 degrees at (1,0,0).
  {
    const double c = 0.5, s = std::sqrt(3.0) / 2.0;
    const Mesh fold = Triangles({Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(0, 1, 0), Point3d(1, -c, s)}, {{0, 1, 2}, {0, 3, 1}});
    const Vector3d nB = FaceNormal(fold, 1);
    d8test::Check(NearV(FaceNormal(fold, 0), 0, 0, 1, 1e-6) && NearV(nB, 0, s, c, 1e-6), "fold fixture: normals (0, 0, 1) and (0, sin 60, cos 60)");
    const auto sm = AutoSmoothCornerNormals(fold, 61.0);
    // at v: 90 degrees of A and 45 degrees of B: (2 nA + nB) normalised.
    const double l0 = std::sqrt(s * s + (2 + c) * (2 + c));
    const Vector3d at_v(0, s / l0, (2 + c) / l0);
    // at (1,0,0): 45 degrees of A and 90 degrees of B: (nA + 2 nB) normalised.
    const double l1 = std::sqrt(4 * s * s + (1 + 2 * c) * (1 + 2 * c));
    const Vector3d at_1(0, 2 * s / l1, (1 + 2 * c) / l1);
    d8test::Check(NearV(sm[0][0], at_v.x, at_v.y, at_v.z, 1e-6) && NearV(sm[1][0], at_v.x, at_v.y, at_v.z, 1e-6), W("fold at 61 degrees: both faces share the angle-weighted normal at the 90/45 vertex (z %.4f)", at_v.z));
    d8test::Check(NearV(sm[0][1], at_1.x, at_1.y, at_1.z, 1e-6) && NearV(sm[1][2], at_1.x, at_1.y, at_1.z, 1e-6), W("fold at 61 degrees: both faces share the angle-weighted normal at the 45/90 vertex (z %.4f)", at_1.z));
    d8test::Check((at_v - Vector3d(0, 0.5, s)).Length() > 0.1, "the weighted normal differs from the equal-weight (or equal-area) normal (0, 0.5, 0.866)");
    d8test::Check(NearV(sm[0][2], 0, 0, 1, 1e-6) && NearV(sm[1][1], nB.x, nB.y, nB.z, 1e-6), "fold at 61 degrees: the vertices of one face only keep the face normal");
    const auto fl = AutoSmoothCornerNormals(fold, 59.0);
    d8test::Check(NearV(fl[0][0], 0, 0, 1, 1e-6) && NearV(fl[1][0], nB.x, nB.y, nB.z, 1e-6) && NearV(fl[0][1], 0, 0, 1, 1e-6) && NearV(fl[1][2], nB.x, nB.y, nB.z, 1e-6),
                  "fold at 59 degrees: the 60 degree edge stays sharp, both faces keep their normals");
  }
  // (5) three faces on one edge are never joined, two are.
  {
    const double c = 0.5, s = std::sqrt(3.0) / 2.0;
    const Mesh book3 = Triangles({Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(0, 1, 0), Point3d(0, -1, 0), Point3d(0, -c, s)}, {{0, 1, 2}, {0, 3, 1}, {0, 1, 4}});
    const auto sm = AutoSmoothCornerNormals(book3, 180.0);
    bool alone = true;
    for (int f = 0; f < 3; ++f) alone = alone && NearV(sm[static_cast<size_t>(f)][0], FaceNormal(book3, f).x, FaceNormal(book3, f).y, FaceNormal(book3, f).z, 1e-6);
    d8test::Check(alone, "three faces on one edge: even at 180 degrees every face keeps its own normal");
    const Mesh book2 = Triangles({Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(0, 1, 0), Point3d(0, -1, 0)}, {{0, 1, 2}, {0, 3, 1}});
    const auto sm2 = AutoSmoothCornerNormals(book2, 180.0);
    d8test::Check(NearV(sm2[0][0], 0, 0, 1, 1e-6) && NearV(sm2[1][0], 0, 0, 1, 1e-6), "two coplanar faces on an edge are joined (normal (0, 0, 1) from both)");
  }
  // (8) a square pyramid (base (+-1, +-1, 0), apex (0, 0, 4/3)): face normals (0.8, 0, 0.6), (0, 0.8, 0.6), (-0.8, 0, 0.6), (0, -0.8, 0.6), so neighbouring faces
  // differ by acos 0.36 = 68.9 degrees and opposite faces by acos(-0.28) = 106.3 degrees. At 70 degrees the neighbours join and the opposite faces are
  // reached through them, so all four share the apex normal (0, 0, 1); a base corner (1, 1, 0) joins two faces with equal corner angles: (0.8, 0.8, 1.2) / 1.6492.
  // At 60 degrees nothing joins.
  {
    const double h = 4.0 / 3.0;
    const Mesh pyr = Triangles({Point3d(1, -1, 0), Point3d(1, 1, 0), Point3d(-1, 1, 0), Point3d(-1, -1, 0), Point3d(0, 0, h)}, {{0, 1, 4}, {1, 2, 4}, {2, 3, 4}, {3, 0, 4}});
    const Vector3d n0 = FaceNormal(pyr, 0);
    d8test::Check(NearV(n0, 0.8, 0.0, 0.6, 1e-6) && NearV(FaceNormal(pyr, 2), -0.8, 0.0, 0.6, 1e-6), "pyramid fixture: the +x face normal is (0.8, 0, 0.6), the -x face (-0.8, 0, 0.6)");
    const auto sm = AutoSmoothCornerNormals(pyr, 70.0);
    bool apex = true;
    for (size_t f = 0; f < 4; ++f) apex = apex && NearV(sm[f][2], 0, 0, 1, 1e-6);
    d8test::Check(apex, "pyramid at 70 degrees: all four faces share the apex normal (0, 0, 1), the opposite faces being reached through their neighbours");
    const double l = std::sqrt(0.8 * 0.8 + 0.8 * 0.8 + 1.2 * 1.2);
    d8test::Check(NearV(sm[0][1], 0.8 / l, 0.8 / l, 1.2 / l, 1e-6) && NearV(sm[1][0], 0.8 / l, 0.8 / l, 1.2 / l, 1e-6), "pyramid at 70 degrees: the base corner (1, 1, 0) gets (0.8, 0.8, 1.2) / 1.6492 from both faces");
    const auto lo = AutoSmoothCornerNormals(pyr, 60.0);
    bool flat = true;
    for (size_t f = 0; f < 4; ++f)
      for (size_t k = 0; k < 3; ++k) {
        const Vector3d fn = FaceNormal(pyr, static_cast<int>(f));
        flat = flat && NearV(lo[f][k], fn.x, fn.y, fn.z, 1e-6);
      }
    d8test::Check(flat, "pyramid at 60 degrees: nothing joins, every corner keeps its face normal");
  }
  // (9) a degenerate face (three collinear points: zero area, no normal) has the zero normal and is ignored by its neighbours. A = (0,0,0) (1,0,0) (0,1,0) has the normal +z; B = (0,0,0)
  // (1,0,0) (2,0,0) shares the edge 0-1 with A and has an interior angle of 180 degrees at its middle vertex (1,0,0). At 180 degrees B is joined to A there, but it adds nothing to the sum, so A keeps
  // (0,0,1) at that vertex; a lone degenerate face has the zero vector at every corner.
  {
    const Mesh two = Triangles({Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(0, 1, 0), Point3d(2, 0, 0)}, {{0, 1, 2}, {0, 1, 3}});
    const auto sm = AutoSmoothCornerNormals(two, 180.0);
    d8test::Check(NearV(sm[0][1], 0, 0, 1, 1e-6) && NearV(sm[0][0], 0, 0, 1, 1e-6), "a degenerate neighbour with a 180 degree corner adds nothing: the normals of the real triangle stay (0, 0, 1)");
    const Mesh lone = Triangles({Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(2, 0, 0)}, {{0, 1, 2}});
    const auto z = AutoSmoothCornerNormals(lone, 90.0);
    d8test::Check(z.size() == 1 && z[0].size() == 3 && NearV(z[0][0], 0, 0, 0, 1e-12) && NearV(z[0][1], 0, 0, 0, 1e-12) && NearV(z[0][2], 0, 0, 0, 1e-12), "a lone degenerate triangle has the zero vector at all three corners");
  }
  // (7) angle 0 and refusals.
  {
    const Mesh flat = FlatSheet(2, 1.0);
    const auto sm = AutoSmoothCornerNormals(flat, 0.0);
    bool ok = sm.size() == 4;
    for (size_t f = 0; ok && f < sm.size(); ++f)
      for (const Vector3d& n : sm[f]) ok = ok && NearV(n, 0, 0, 1, 1e-6);
    d8test::Check(ok, "a flat sheet at angle 0: every corner normal (0, 0, 1)");
    const Mesh cube = QuadBox(-1, -1, -1, 1, 1, 1);
    const auto z = AutoSmoothCornerNormals(cube, 0.0);
    d8test::Check(NearV(z[0][0], FaceNormal(cube, 0).x, FaceNormal(cube, 0).y, FaceNormal(cube, 0).z, 1e-6), "a cube at angle 0 stays flat");
    d8test::Check(Throws([&] { AutoSmoothCornerNormals(cube, -0.5); }) && Throws([&] { AutoSmoothCornerNormals(cube, 180.5); }) && Throws([&] { AutoSmoothCornerNormals(cube, std::nan("")); }),
                  "angles below 0, above 180 and NaN are refused");
  }
}

// Rise:run slope entry (D8-SKETCHUP-CENSUS-0122, narrowed). Clause list: (1) "8:12" is atan(8 / 12) = 33.6901 degrees, 1:1 is 45, 3:4 is 36.8699, 0:12 is 0,
// 5:0 is 90, decimals (0.5:1 is 26.5651), blanks around the parts ignored, a negative rise is a negative angle; (2) entries that are not rise:run are
// refused: nothing, one number, a missing part, two colons, letters, 0:0, a negative run, signs on the run; (3) a refused entry leaves the angle
// untouched; (4) a point rotates about the axis through the centre by that angle, counter-clockwise looking against the axis (a reversed axis reverses the
// turn, an axis of any length gives the same turn); (5) a bad entry or a zero axis throws.
D8_EXTRA_TEST(Sq15SlopeEntryRotatesByTheRiseOverRunAngle) {
  const auto angle_of = [](const std::string& text, double* out) { return ParseSlopeEntry(text, out); };
  const struct {
    const char* text;
    double degrees;
  } good[] = {{"8:12", 33.690067525979785}, {"1:1", 45.0}, {"3:4", 36.86989764584402}, {"0:12", 0.0}, {"5:0", 90.0}, {"0.5:1", 26.56505117707799}, {" 8 : 12 ", 33.690067525979785},
              {"-8:12", -33.690067525979785}, {"12:12", 45.0}, {"+3:4", 36.86989764584402}, {"1:2.5", 21.801409486351815}};
  for (const auto& g : good) {
    double a = 123.0;
    const bool ok = angle_of(g.text, &a);
    d8test::Check(ok && std::abs(a * 180.0 / kPi - g.degrees) < 1e-9, W(std::string(std::string("slope entry '") + g.text + "' is " + std::to_string(g.degrees) + " degrees (got %.9f)").c_str(), ok ? a * 180.0 / kPi : 999.0));
  }
  for (const char* bad : {"", "8", "8:", ":12", "8:12:3", "a:b", "0:0", "8:-12", "8:+12", "8::12", "8 12", ".:1", "1:.", "1e1:2", "1.2.3:4", "8:1.2.3", "  :1", "1:  ", "\t:1", "8:12x", "--1:2", "   "}) {
    double a = 7.5;
    const bool ok = angle_of(bad, &a);
    d8test::Check(!ok && a == 7.5, W(std::string(std::string("slope entry '") + bad + "' is refused and leaves the angle alone").c_str()));
  }
  {
    // 8:12 about z through (1, 0, 0): (2, 0, 0) is one unit from the centre, turned by 33.69 degrees.
    const double t = std::atan2(8.0, 12.0);
    const Point3d p = RotateBySlopeEntry(Point3d(2, 0, 0), Point3d(1, 0, 0), Vector3d(0, 0, 1), "8:12");
    d8test::Check(p.DistanceTo(Point3d(1 + std::cos(t), std::sin(t), 0)) < 1e-9, "8:12 about +z through (1, 0, 0) turns (2, 0, 0) to (1 + cos t, sin t, 0)");
    const Point3d q = RotateBySlopeEntry(Point3d(2, 0, 0), Point3d(1, 0, 0), Vector3d(0, 0, -5), "8:12");
    d8test::Check(q.DistanceTo(Point3d(1 + std::cos(t), -std::sin(t), 0)) < 1e-9, "the reversed axis (any length) turns the other way");
    const Point3d r = RotateBySlopeEntry(Point3d(0, 0, 3), Point3d(0, 0, 0), Vector3d(1, 0, 0), "1:1");
    d8test::Check(r.DistanceTo(Point3d(0, -3 * std::sin(kPi / 4), 3 * std::cos(kPi / 4))) < 1e-9, "1:1 about +x turns (0, 0, 3) to (0, -3 sin 45, 3 cos 45)");
    const Point3d same = RotateBySlopeEntry(Point3d(5, 6, 7), Point3d(5, 6, 7), Vector3d(0, 1, 0), "8:12");
    d8test::Check(same.DistanceTo(Point3d(5, 6, 7)) < 1e-12, "the centre itself does not move");
    d8test::Check(Throws([] { RotateBySlopeEntry(Point3d(1, 0, 0), Point3d(0, 0, 0), Vector3d(0, 0, 1), "8-12"); }) &&
                      Throws([] { RotateBySlopeEntry(Point3d(1, 0, 0), Point3d(0, 0, 0), Vector3d(0, 0, 0), "8:12"); }),
                  "a bad entry and a zero axis are refused");
  }
}
