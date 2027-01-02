// SQ26 bim: D8-GH-LADYBUG-5022, the parallel-projection view along a sun vector (include/dino8/kernel/sq26_bim_sunview.h, src/sq26_bim_sunview.cpp).
// Oracles: vector algebra worked by hand, and the silhouette of a box: the area a convex solid covers seen along a unit direction s is the sum over its faces of
// area x max(0, n . s); for a cube of side a that is a^2 (|sx| + |sy| + |sz|). Values (cube side 2, so a^2 = 4): altitude 30, azimuth 0: s = (0, 0.8660254, 0.5), area
// 4 x 1.3660254 = 5.4641016; the isometric view (altitude atan(1/sqrt 2) = 35.2643897, azimuth 45): s = (1, 1, 1)/sqrt 3, a regular hexagon of area 4 sqrt 3 = 6.9282032;
// the sun at the zenith: 4; altitude 10, azimuth 200: 5.7435554; altitude 47.8, azimuth 123.4: 6.6854334; altitude 5, azimuth -60: 5.7919320.
// Axes: at altitude 30 azimuth 0 (sun in the north) up = (0, -0.5, 0.8660254), right = (-1, 0, 0) (facing south the right hand is west); at altitude 30 azimuth 90
// (sun in the east) up = (-0.5, 0, 0.8660254), right = (0, 1, 0). Point (1, 2, 3) in the first view: u = -1, v = -0.5 x 2 + 0.8660254 x 3 = 1.5980762, depth =
// 0.8660254 x 2 + 0.5 x 3 = 3.2320508.
#include <array>
#include <cmath>
#include <vector>

#include "dino8/kernel/sq26_bim_sunview.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel;
using V3 = std::array<double, 3>;
bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }
bool V(const V3& a, double x, double y, double z, double tol = 1e-9) { return Near(a[0], x, tol) && Near(a[1], y, tol) && Near(a[2], z, tol); }
double Dot(const V3& a, const V3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
std::vector<V3> Cube(double a) {
  std::vector<V3> c;
  for (int i = 0; i < 8; ++i) c.push_back({(i & 1) * a, ((i >> 1) & 1) * a, ((i >> 2) & 1) * a});
  return c;
}
}  // namespace

D8_EXTRA_TEST(Sq26SunViewAxesProjectionAndSilhouette) {
  const SunView n = MakeSunView(30.0, 0.0);
  d8test::Check(n.ok && V(n.sun, 0.0, 0.8660254037844387, 0.5) && V(n.up, 0.0, -0.5, 0.8660254037844387) && V(n.right, -1.0, 0.0, 0.0), "view: sun in the north at 30 degrees: sun (0, 0.866, 0.5), up (0, -0.5, 0.866), right (-1, 0, 0)");
  const SunView e = MakeSunView(30.0, 90.0);
  d8test::Check(e.ok && V(e.sun, 0.8660254037844387, 0.0, 0.5) && V(e.up, -0.5, 0.0, 0.8660254037844387) && V(e.right, 0.0, 1.0, 0.0), "view: sun in the east at 30 degrees: right is north");
  const SunView s = MakeSunView(30.0, 180.0);
  d8test::Check(s.ok && V(s.sun, 0.0, -0.8660254037844387, 0.5) && V(s.right, 1.0, 0.0, 0.0), "view: sun in the south: right is east");
  const SunView z = MakeSunView(90.0, 180.0);
  d8test::Check(z.ok && V(z.sun, 0.0, 0.0, 1.0) && V(z.up, 0.0, 1.0, 0.0) && V(z.right, 1.0, 0.0, 0.0), "view: the sun at the zenith with azimuth 180 is the map view: up is north, right is east");
  const SunView w = MakeSunView(47.8, 123.4);
  d8test::Check(w.ok && Near(Dot(w.sun, w.sun), 1.0) && Near(Dot(w.up, w.up), 1.0) && Near(Dot(w.right, w.right), 1.0) && Near(Dot(w.sun, w.up), 0.0) && Near(Dot(w.sun, w.right), 0.0) && Near(Dot(w.up, w.right), 0.0), "view: sun, up and right are unit vectors at right angles (altitude 47.8, azimuth 123.4)");
  d8test::Check(V(MakeSunView(30.0, 360.0).sun, 0.0, 0.8660254037844387, 0.5, 1e-9) && V(MakeSunView(30.0, -90.0).sun, -0.8660254037844387, 0.0, 0.5, 1e-9), "view: an azimuth of 360 is north and -90 is west");
  const ViewPoint p = ProjectToSunView(n, {1, 2, 3});
  d8test::Check(Near(p.u, -1.0) && Near(p.v, 1.5980762113533159) && Near(p.depth, 3.2320508075688772), "project: (1, 2, 3) gives u -1, v 1.598076, depth 3.232051");
  const ViewPoint o = ProjectToSunView(n, {0, 0, 0});
  d8test::Check(o.u == 0.0 && o.v == 0.0 && o.depth == 0.0, "project: the origin stays at the origin");
  const std::vector<V3> cube = Cube(2.0);
  double best = -1e9, worst = 1e9;
  for (const V3& c : cube) {
    best = std::fmax(best, ProjectToSunView(n, c).depth);
    worst = std::fmin(worst, ProjectToSunView(n, c).depth);
  }
  d8test::Check(Near(best, 2 * 0.8660254037844387 + 1.0) && Near(worst, 0.0), "project: depth is largest at the corner nearest the sun (2.732) and 0 at the opposite one");
  // silhouette of a cube of side 2
  const struct { double alt, az, area; } cases[] = {{30, 0, 5.464101615137754}, {35.264389682754654, 45, 6.928203230275509}, {90, 0, 4.0}, {10, 200, 5.743555379594875}, {47.8, 123.4, 6.685433368535735}, {5, -60, 5.791932029825407}};
  bool all = true;
  for (const auto& c : cases) all = all && Near(SilhouetteArea(MakeSunView(c.alt, c.az), cube), c.area, 1e-9);
  d8test::Check(all, "silhouette: a cube of side 2 covers 5.4641, 6.9282 (isometric hexagon), 4, 5.7436, 6.6854 and 5.7919 in the six views");
  d8test::Check(Near(SilhouetteArea(MakeSunView(30.0, 0.0), Cube(3.0)), 9.0 * 1.3660254037844387), "silhouette: a cube of side 3 is 9 / 4 of the side 2 figure");
  // face areas
  double sum = 0.0;
  const V3 normals[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
  for (const V3& nm : normals) sum += ProjectedFaceArea(w, nm, 4.0);
  d8test::Check(Near(sum, SilhouetteArea(w, cube)) && Near(sum, 6.685433368535735), "faces: the projected areas of the six faces add up to the silhouette (6.6854)");
  d8test::Check(FaceFacesSun(n, {0, 1, 0}) && !FaceFacesSun(n, {0, -1, 0}) && FaceFacesSun(n, {0, 0, 1}) && !FaceFacesSun(n, {0, 0, -1}) && !FaceFacesSun(n, {1, 0, 0}) && !FaceFacesSun(n, {-1, 0, 0}), "faces: with the sun in the north at 30 degrees the north face and the roof are lit, the south face and the floor are not, the east and west faces are edge-on and not lit");
  d8test::Check(Near(ProjectedFaceArea(n, {0, 1, 0}, 4.0), 4 * 0.8660254037844387) && Near(ProjectedFaceArea(n, {0, 0, 1}, 4.0), 2.0) && ProjectedFaceArea(n, {0, -1, 0}, 4.0) == 0.0 && ProjectedFaceArea(n, {1, 0, 0}, 4.0) == 0.0, "faces: a 4 m2 north wall projects to 3.4641, a 4 m2 roof to 2.0, a face turned away or edge-on to 0");
  const std::vector<V3> wall = {{0, 0, 0}, {2, 0, 0}, {2, 0, 2}, {0, 0, 2}};
  const std::vector<V3> roof = {{0, 0, 2}, {2, 0, 2}, {2, 2, 2}, {0, 2, 2}};
  d8test::Check(Near(SilhouetteArea(n, wall), 4 * 0.8660254037844387) && Near(SilhouetteArea(n, roof), 2.0), "silhouette: a 2 x 2 wall facing north is 3.4641 and a 2 x 2 flat roof is 2.0 in the view");
  std::vector<V3> more = cube;
  more.push_back({1, 1, 1});
  more.push_back({1, 1, 0});
  more.push_back({0, 1, 1});
  d8test::Check(Near(SilhouetteArea(n, more), 5.464101615137754), "silhouette: points inside the solid do not change the area");
  const std::vector<V3> line = {{0, 0, 0}, {1, 0, 0}, {2, 0, 0}, {3, 0, 0}};
  d8test::Check(SilhouetteArea(n, {}) == 0.0 && SilhouetteArea(n, {{1, 2, 3}}) == 0.0 && SilhouetteArea(n, {{1, 2, 3}, {4, 5, 6}}) == 0.0 && SilhouetteArea(n, line) == 0.0 && SilhouetteArea(n, {{1, 2, 3}, {1, 2, 3}, {1, 2, 3}}) == 0.0, "silhouette: no points, one, two, collinear or repeated points cover 0");
  const std::vector<V3> edge_on = {{0, 0, 0}, {2, 0, 0}, {2, 2, 0}, {0, 2, 0}};
  d8test::Check(Near(SilhouetteArea(MakeSunView(90.0, 0.0), edge_on), 4.0) && Near(SilhouetteArea(MakeSunView(45.0, 0.0), edge_on), 4.0 * std::sqrt(0.5)), "silhouette: a floor square is 4 from the zenith and 4 sin(45) = 2.828 at 45 degrees");
  // refusals
  const SunView r1 = MakeSunView(0.0, 0.0), r2 = MakeSunView(-5.0, 0.0), r3 = MakeSunView(90.5, 0.0), r4 = MakeSunView(30.0, std::nan("")), r5 = MakeSunView(30.0, INFINITY);
  d8test::Check(r1.error == "the sun altitude must be above 0 and at most 90 degrees" && r4.error == "the sun azimuth must be finite" && r5.error == r4.error && r2.error == r1.error && r3.error == r1.error, "view refused: the exact messages");
  d8test::Check(!r1.ok && !r2.ok && !r3.ok && !r4.ok && !r5.ok && !r1.error.empty() && r1.error != r4.error, "view refused: altitude 0, -5 and 90.5 (no sun above the horizon or beyond the zenith), a non-finite azimuth");
  d8test::Check(MakeSunView(0.001, 0.0).ok && MakeSunView(90.0, 0.0).ok, "view: an altitude just above 0 and exactly 90 are accepted");
}
