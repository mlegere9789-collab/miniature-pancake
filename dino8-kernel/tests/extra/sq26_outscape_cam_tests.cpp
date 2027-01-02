// SQ26 outscape: camera and output settings. Functions under test: dino8/kernel/outscape_sq26_cam.h. Rows: D8-BLENDER-CENSUS-1025 (polygon aperture rotation), -1016 (sensor width and
// height), D8-ENSCAPE-CAMERA-0017 (clip planes), D8-ENSCAPE-EXPORT-0016 (largest image for a memory budget), D8-BLENDER-CENSUS-0839 (frame stretching), -0845 (file name extensions),
// -0861 (date stamp), -0872 (render time stamp). Oracles: the area and the apothem of a regular polygon, a half-plane test of a polygon built in the test, the tangent identities of a
// pinhole sensor, hand-worked box depths, a linear scan over the widths, the dates of Python's datetime (a third-party library; values copied into the test) and hand arithmetic.
#include <cstdlib>
#include <cstdio>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

#include "dino8/kernel/outscape_sq26_cam.h"
#include "test_registry.h"

namespace {

namespace os = dino8::kernel::outscape;

void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }
bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }
const double kPi = 3.14159265358979323846;
const double kNaN = std::numeric_limits<double>::quiet_NaN();
const double kInf = std::numeric_limits<double>::infinity();

}  // namespace

// BLENDER-CENSUS-1025 (aperture rotation). Clauses: the corners of an n-blade opening lie on the unit circle at rotation + 2 pi k / n (hexagon: (1, 0), (1/2, sqrt3/2), ...; rotated by
// pi / 6: (cos 30, sin 30)); the radius in a corner direction is 1 and in the middle of an edge the apothem cos(pi / n) (square at 45 degrees 0.70711, hexagon at 30 degrees 0.86603, triangle
// at 60 degrees 0.5); turning the opening by 2 pi / n changes nothing, turning it by pi / n turns the square's corner to 45 degrees (the radius at 0 degrees is then 0.70711); the radius
// follows the rotation (r(a; rot) = r(a - rot; 0)) and is periodic in the angle (also for negative angles and beyond 2 pi); the area integral of r^2 / 2 equals n sin(2 pi / n) / 2 whatever
// the rotation; membership agrees with a half-plane test against the corners at a grid of points; fewer than 3 blades give the unit circle; the point (0.9, 0) is inside the unrotated square
// and outside the square turned by 45 degrees.
D8_EXTRA_TEST(Sq26OutscapeApertureRotatesThePolygonOpening) {
  const double r3 = std::sqrt(3.0);
  auto c6 = os::ApertureCorners(6, 0.0);
  Chk(c6.size() == 6 && Near(c6[0].x, 1, 1e-12) && Near(c6[0].y, 0, 1e-12) && Near(c6[1].x, 0.5, 1e-12) && Near(c6[1].y, r3 / 2, 1e-12) && Near(c6[2].x, -0.5, 1e-12) && Near(c6[3].x, -1, 1e-12) && Near(c6[5].y, -r3 / 2, 1e-12), "the hexagon corners are (1, 0), (1/2, sqrt3/2), (-1/2, sqrt3/2), (-1, 0), ... (1/2, -sqrt3/2)");
  c6 = os::ApertureCorners(6, kPi / 6);
  Chk(c6.size() == 6 && Near(c6[0].x, r3 / 2, 1e-12) && Near(c6[0].y, 0.5, 1e-12) && Near(c6[1].x, 0, 1e-12) && Near(c6[1].y, 1, 1e-12), "turned by 30 degrees the first corner is (cos 30, sin 30) and the next is straight up");
  const auto c3 = os::ApertureCorners(3, 0.0);
  Chk(c3.size() == 3 && Near(c3[1].x, -0.5, 1e-12) && Near(c3[1].y, r3 / 2, 1e-12) && Near(c3[2].y, -r3 / 2, 1e-12), "the triangle corners are at 0, 120 and 240 degrees");
  Chk(os::ApertureCorners(2, 0.0).empty() && os::ApertureCorners(0, 0.0).empty() && os::ApertureCorners(-4, 0.0).empty(), "fewer than 3 blades have no corners");
  Chk(Near(os::ApertureRadius(4, 0, 0), 1, 1e-12) && Near(os::ApertureRadius(4, 0, kPi / 2), 1, 1e-12) && Near(os::ApertureRadius(6, 0, 2 * kPi / 3), 1, 1e-12), "the radius in a corner direction is 1");
  Chk(Near(os::ApertureRadius(4, 0, kPi / 4), std::sqrt(0.5), 1e-12) && Near(os::ApertureRadius(6, 0, kPi / 6), r3 / 2, 1e-12) && Near(os::ApertureRadius(3, 0, kPi / 3), 0.5, 1e-12), "the radius in the middle of an edge is the apothem cos(pi / n): square 0.70711, hexagon 0.86603, triangle 0.5");
  Chk(Near(os::ApertureRadius(5, 0, 0.7), os::ApertureRadius(5, 2 * kPi / 5, 0.7), 1e-12) && Near(os::ApertureRadius(8, 1.0, 2.0), os::ApertureRadius(8, 1.0 + 2 * kPi / 8, 2.0), 1e-12), "turning the opening by 2 pi / n changes nothing");
  Chk(Near(os::ApertureRadius(4, kPi / 4, 0), std::sqrt(0.5), 1e-12) && Near(os::ApertureRadius(4, kPi / 4, kPi / 4), 1, 1e-12), "turned by pi / n the square has a corner at 45 degrees and an edge middle at 0 degrees");
  bool follows = true, periodic = true;
  for (int k = -20; k < 20; ++k) {
    const double a = 0.37 * k, rot = 0.9;
    follows = follows && Near(os::ApertureRadius(7, rot, a), os::ApertureRadius(7, 0.0, a - rot), 1e-12);
    periodic = periodic && Near(os::ApertureRadius(5, rot, a), os::ApertureRadius(5, rot, a + 2 * kPi), 1e-9) && Near(os::ApertureRadius(5, rot, a), os::ApertureRadius(5, rot, a - 6 * kPi), 1e-9);
  }
  Chk(follows, "the radius follows the rotation: r(a; rot) = r(a - rot; 0)");
  Chk(periodic, "the radius is periodic in the angle, also for negative angles and beyond 2 pi");
  bool area = true;
  for (int n : {3, 4, 5, 6, 8, 12})
    for (double rot : {0.0, 0.3, -1.1}) {
      const int steps = 40000;
      double sum = 0.0;
      for (int i = 0; i < steps; ++i) {
        const double a = 2 * kPi * (i + 0.5) / steps;
        const double r = os::ApertureRadius(n, rot, a);
        sum += 0.5 * r * r * (2 * kPi / steps);
      }
      area = area && Near(sum, 0.5 * n * std::sin(2 * kPi / n), 1e-6);
    }
  Chk(area, "the area (integral of r^2 / 2) of every n-gon equals n sin(2 pi / n) / 2 whatever the rotation");
  bool membership = true;
  int inside = 0, total = 0;
  for (int n : {3, 5, 6}) {
    const double rot = 0.4;
    std::vector<std::pair<double, double>> v;
    for (int k = 0; k < n; ++k) v.push_back({std::cos(rot + 2 * kPi * k / n), std::sin(rot + 2 * kPi * k / n)});
    for (int i = -23; i <= 23; ++i)
      for (int j = -23; j <= 23; ++j) {
        const double x = i * 0.0437 + 0.0011, y = j * 0.0437 - 0.0013;
        bool in = true;
        for (int k = 0; k < n; ++k) {
          const auto a = v[k], b = v[(k + 1) % n];
          if ((b.first - a.first) * (y - a.second) - (b.second - a.second) * (x - a.first) < 0) in = false;
        }
        membership = membership && (os::ApertureContains(n, rot, x, y) == in);
        inside += in ? 1 : 0;
        ++total;
      }
  }
  Chk(membership && inside > 400 && inside < total - 400, "membership agrees with a half-plane test against the corners at 3 x 47 x 47 points (a good share inside, a good share outside)");
  Chk(os::ApertureContains(4, 0.0, 0.0, 0.0) && os::ApertureContains(7, 1.0, 0.0, 0.0), "the centre is inside");
  Chk(os::ApertureContains(2, 0.0, 0.99, 0.0) && !os::ApertureContains(2, 0.0, 1.01, 0.0) && os::ApertureContains(0, 0.0, 0.7, 0.7) && !os::ApertureContains(0, 0.0, 0.8, 0.8) && Near(os::ApertureRadius(1, 0.5, 2.0), 1.0, 0), "fewer than 3 blades give the unit circle");
  Chk(os::ApertureContains(4, 0.0, 0.9, 0.0) && !os::ApertureContains(4, kPi / 4, 0.9, 0.0), "negative control: the point (0.9, 0) is in the square and out of the square turned by 45 degrees");
}

// BLENDER-CENSUS-1016 (sensor width and height). Clauses: a 36 x 24 mm sensor behind 18 mm gives a horizontal angle of 90 degrees and a vertical one whose half-angle has tangent 24 / 36 (2/3);
// the diagonal's half-angle has tangent hypot(36, 24) / 36 and satisfies tan^2(d/2) = tan^2(h/2) + tan^2(v/2); at 50 mm the horizontal tangent is 0.36 and at 36 mm it is 0.5 (doubling the focal
// length halves every tangent); swapping width and height swaps the two angles; a longer lens narrows all three; a width, height or focal length that is 0, negative, infinite or not a number is
// refused with the output untouched.
D8_EXTRA_TEST(Sq26OutscapeSensorWidthAndHeightGiveTheFieldsOfView) {
  os::SensorAngles a;
  Chk(os::SensorFieldsOfView(36.0, 24.0, 18.0, &a), "a 36 x 24 mm sensor behind an 18 mm lens is accepted");
  Chk(Near(a.horizontal, kPi / 2, 1e-12), "the horizontal angle is 90 degrees");
  Chk(Near(std::tan(a.vertical / 2), 24.0 / 36.0, 1e-12) && Near(a.vertical * 180 / kPi, 67.38013505, 1e-6), "the vertical half-angle has the tangent 24 / 36 (67.38 degrees)");
  Chk(Near(std::tan(a.diagonal / 2), std::hypot(36.0, 24.0) / 36.0, 1e-12), "the diagonal half-angle has the tangent hypot(36, 24) / 36");
  const double th = std::tan(a.horizontal / 2), tv = std::tan(a.vertical / 2), td = std::tan(a.diagonal / 2);
  Chk(Near(td * td, th * th + tv * tv, 1e-12), "tan^2(d/2) = tan^2(h/2) + tan^2(v/2)");
  os::SensorAngles b;
  Chk(os::SensorFieldsOfView(36.0, 24.0, 50.0, &b) && Near(std::tan(b.horizontal / 2), 0.36, 1e-12) && Near(std::tan(b.vertical / 2), 0.24, 1e-12), "at 50 mm the tangents are 0.36 and 0.24");
  os::SensorAngles c;
  Chk(os::SensorFieldsOfView(36.0, 24.0, 36.0, &c) && Near(std::tan(c.horizontal / 2), 0.5, 1e-12) && Near(std::tan(c.vertical / 2), 1.0 / 3.0, 1e-12) && Near(std::tan(c.diagonal / 2), std::hypot(36.0, 24.0) / 72.0, 1e-12), "at 36 mm every tangent is half of the 18 mm value");
  os::SensorAngles d;
  Chk(os::SensorFieldsOfView(24.0, 36.0, 18.0, &d) && Near(d.horizontal, a.vertical, 1e-12) && Near(d.vertical, a.horizontal, 1e-12) && Near(d.diagonal, a.diagonal, 1e-12), "swapping width and height swaps the two angles and keeps the diagonal");
  Chk(b.horizontal < a.horizontal && b.vertical < a.vertical && b.diagonal < a.diagonal, "negative control: a longer lens narrows all three angles");
  os::SensorAngles keep{7.0, 8.0, 9.0};
  const double bad[][3] = {{0, 24, 18}, {36, 0, 18}, {36, 24, 0}, {-36, 24, 18}, {36, -24, 18}, {36, 24, -18}, {kNaN, 24, 18}, {36, kNaN, 18}, {36, 24, kNaN}, {kInf, 24, 18}, {36, kInf, 18}, {36, 24, kInf}};
  bool refused = true;
  for (const auto& t : bad) refused = refused && !os::SensorFieldsOfView(t[0], t[1], t[2], &keep) && keep.horizontal == 7.0 && keep.vertical == 8.0 && keep.diagonal == 9.0;
  Chk(refused, "a size or focal length that is 0, negative, infinite or not a number is refused and the output stays as it was");
}

// CAMERA-0017 (clip planes). Clauses (camera at the origin looking along +x unless said): the box [2,5] x [-1,1] x [-1,1] gives near 2 and far 5, also for the direction (3, 0, 0); the direction
// (1, 1, 0) and the box [1,2] x [1,2] x [0,1] give near 2 / sqrt2 and far 4 / sqrt2; a camera at (10, 0, 0) looking along -x at the first box gives near 5 and far 8; a box around the camera
// (or reaching it) gets near = minNear (0.01 by default, or the value given) and the far distance of its farthest corner; a box wholly behind the camera, or touching the camera plane from behind,
// is refused; a flat box at depth 5 gives near = far = 5; a zero direction, a corner below its opposite corner and a minNear of 0 or less are refused; every point of the box at a depth of at
// least minNear lies between near and far (a grid of 11^3 points).
D8_EXTRA_TEST(Sq26OutscapeClipPlanesBracketTheSceneBox) {
  const double o[3] = {0, 0, 0}, px[3] = {1, 0, 0};
  const double lo[3] = {2, -1, -1}, hi[3] = {5, 1, 1};
  auto r = os::ClipPlanesForBox(o, px, lo, hi);
  Chk(r.ok && Near(r.nearDist, 2.0, 1e-12) && Near(r.farDist, 5.0, 1e-12), "the box [2,5] x [-1,1]^2 seen along +x gives near 2 and far 5");
  const double p3[3] = {3, 0, 0};
  r = os::ClipPlanesForBox(o, p3, lo, hi);
  Chk(r.ok && Near(r.nearDist, 2.0, 1e-12) && Near(r.farDist, 5.0, 1e-12), "a direction of length 3 gives the same distances");
  const double d11[3] = {1, 1, 0}, lo2[3] = {1, 1, 0}, hi2[3] = {2, 2, 1};
  r = os::ClipPlanesForBox(o, d11, lo2, hi2);
  Chk(r.ok && Near(r.nearDist, 2.0 / std::sqrt(2.0), 1e-12) && Near(r.farDist, 4.0 / std::sqrt(2.0), 1e-12), "the direction (1, 1, 0) and the box [1,2]^2 x [0,1] give 2 / sqrt2 and 4 / sqrt2");
  const double c10[3] = {10, 0, 0}, mx[3] = {-1, 0, 0};
  r = os::ClipPlanesForBox(c10, mx, lo, hi);
  Chk(r.ok && Near(r.nearDist, 5.0, 1e-12) && Near(r.farDist, 8.0, 1e-12), "a camera at x = 10 looking along -x sees the box between 5 and 8");
  const double lo3[3] = {-3, -1, -1}, hi3[3] = {4, 1, 1};
  r = os::ClipPlanesForBox(o, px, lo3, hi3);
  Chk(r.ok && Near(r.nearDist, 0.01, 1e-15) && Near(r.farDist, 4.0, 1e-12), "a box around the camera gets the default minNear 0.01 and its far corner at 4");
  r = os::ClipPlanesForBox(o, px, lo3, hi3, 0.5);
  Chk(r.ok && Near(r.nearDist, 0.5, 1e-15) && Near(r.farDist, 4.0, 1e-12), "minNear 0.5 is used when the box reaches the camera");
  const double lo4[3] = {0.2, -1, -1}, hi4[3] = {3, 1, 1};
  r = os::ClipPlanesForBox(o, px, lo4, hi4, 0.5);
  Chk(r.ok && Near(r.nearDist, 0.5, 1e-15) && Near(r.farDist, 3.0, 1e-12), "a box starting at depth 0.2 gets near 0.5 (minNear)");
  r = os::ClipPlanesForBox(o, px, lo4, hi4, 0.1);
  Chk(r.ok && Near(r.nearDist, 0.2, 1e-15), "with minNear 0.1 the same box keeps its own near distance 0.2");
  const double lo5[3] = {-5, -1, -1}, hi5[3] = {-2, 1, 1}, hi6[3] = {0, 1, 1};
  Chk(!os::ClipPlanesForBox(o, px, lo5, hi5).ok && !os::ClipPlanesForBox(o, px, lo5, hi6).ok, "a box wholly behind the camera, or touching the camera plane from behind, is refused");
  const double lo7[3] = {5, -1, -1}, hi7[3] = {5, 1, 1};
  r = os::ClipPlanesForBox(o, px, lo7, hi7);
  Chk(r.ok && Near(r.nearDist, 5.0, 1e-12) && Near(r.farDist, 5.0, 1e-12), "a flat box at depth 5 gives near = far = 5");
  const double zero[3] = {0, 0, 0}, flip[3] = {2, 3, 3};
  Chk(!os::ClipPlanesForBox(o, zero, lo, hi).ok && !os::ClipPlanesForBox(o, px, hi, lo).ok && !os::ClipPlanesForBox(o, px, lo, hi, 0.0).ok && !os::ClipPlanesForBox(o, px, lo, hi, -1.0).ok, "a zero direction, swapped corners and a minNear of 0 or below are refused");
  Chk(!os::ClipPlanesForBox(o, px, flip, hi).ok && os::ClipPlanesForBox(o, px, lo, hi).ok, "one corner coordinate above its opposite is refused (control: the right order is accepted)");
  const double dirs[3][3] = {{1, 0, 0}, {1, 0.3, -0.2}, {-0.4, 1, 0.5}};
  bool bracket = true;
  for (const auto& dd : dirs) {
    const double blo[3] = {-1.0, 0.5, -2.0}, bhi[3] = {3.0, 4.0, 1.0};
    const double cam[3] = {-2.0, -1.0, 0.5};
    const auto pl = os::ClipPlanesForBox(cam, dd, blo, bhi, 0.05);
    const double len = std::sqrt(dd[0] * dd[0] + dd[1] * dd[1] + dd[2] * dd[2]);
    if (!pl.ok) { bracket = false; continue; }
    double dmaxSeen = -1e9;
    for (int i = 0; i <= 10; ++i)
      for (int j = 0; j <= 10; ++j)
        for (int k = 0; k <= 10; ++k) {
          const double x = blo[0] + (bhi[0] - blo[0]) * i / 10, y = blo[1] + (bhi[1] - blo[1]) * j / 10, z = blo[2] + (bhi[2] - blo[2]) * k / 10;
          const double depth = ((x - cam[0]) * dd[0] + (y - cam[1]) * dd[1] + (z - cam[2]) * dd[2]) / len;
          dmaxSeen = std::max(dmaxSeen, depth);
          if (depth >= 0.05) bracket = bracket && depth >= pl.nearDist - 1e-9 && depth <= pl.farDist + 1e-9;
        }
    bracket = bracket && Near(dmaxSeen, pl.farDist, 1e-9);
  }
  Chk(bracket, "every grid point of the box at a depth of 0.05 or more lies between near and far, and the farthest corner is the far distance");
}

// EXPORT-0016 (largest image). Clauses: 1:1 at 16 bytes a pixel and 16 000 000 bytes gives 1000 x 1000 and one byte less gives 999 x 999; a linear scan over the widths agrees with the answer for
// aspect 16/9 and 3 x 16 bytes a pixel at 512 MiB (and the width is close to sqrt(budget aspect / bytes)); every budget of a sweep of 300 agrees with the scan for aspect 1.5 at 12 bytes a pixel and
// the width never shrinks as the budget grows; a budget that is not the limit gives the side limit (16384 x 9216 for 16/9, 16384 x 16384 for 1:1, and for aspect 0.5 the height limit 8192 x 16384); the height
// rounds halves up (budget 15 bytes, 1 byte a pixel, aspect 2: 5 x 3; budget 14: 4 x 2) and is at least 1 (aspect 4, budget 1: 1 x 1); a budget below one pixel, a budget, pixel size or aspect that
// is 0, negative, infinite or not a number, and a maxSide below 1 are refused; the megapixel figure is width x height / 1e6; the report reads "Largest image: 1000 x 1000 pixels (1.0 megapixels)" and
// "Largest image: none fits".
D8_EXTRA_TEST(Sq26OutscapeLargestImageFollowsTheMemoryBudget) {
  auto L = [](double b, double bpp, double asp, int side = 16384) { return os::LargestImageForMemory(b, bpp, asp, side); };
  auto scan = [](double budget, double bpp, double aspect, int maxSide, int* w, int* h) {
    *w = 0;
    *h = 0;
    for (long long x = 1; x <= maxSide; ++x) {
      long long y = static_cast<long long>(std::floor(x / aspect + 0.5));
      if (y < 1) y = 1;
      if (y > maxSide || static_cast<double>(x) * static_cast<double>(y) * bpp > budget) continue;
      *w = static_cast<int>(x);
      *h = static_cast<int>(y);
    }
  };
  auto s = L(16000000.0, 16.0, 1.0);
  Chk(s.ok && s.width == 1000 && s.height == 1000 && Near(s.megapixels, 1.0, 1e-12), "16 000 000 bytes at 16 bytes a pixel, 1:1: 1000 x 1000, 1.0 megapixels");
  s = L(15999999.0, 16.0, 1.0);
  Chk(s.ok && s.width == 999 && s.height == 999, "one byte less gives 999 x 999");
  const double mem = 536870912.0;
  s = L(mem, 48.0, 16.0 / 9.0);
  int w = 0, h = 0;
  scan(mem, 48.0, 16.0 / 9.0, 16384, &w, &h);
  Chk(s.ok && s.width == w && s.height == h && std::abs(s.width - std::sqrt(mem * (16.0 / 9.0) / 48.0)) <= 2.0, "512 MiB at 3 x 16 bytes a pixel, 16:9, agrees with the linear scan and with sqrt(budget aspect / bytes)");
  bool sweep = true, mono = true;
  int prevW = 0;
  for (int i = 1; i <= 300; ++i) {
    const double budget = 12.0 * 977.0 * i * i * 1.37 + (i % 7);
    const auto big = L(budget, 12.0, 1.5);
    scan(budget, 12.0, 1.5, 16384, &w, &h);
    sweep = sweep && big.ok && big.width == w && big.height == h;
    mono = mono && big.width >= prevW;
    prevW = big.width;
  }
  Chk(sweep, "300 budgets of a sweep agree with the linear scan (aspect 1.5, 12 bytes a pixel)");
  Chk(mono, "the width never shrinks as the budget grows");
  s = L(1e18, 16.0, 16.0 / 9.0);
  Chk(s.ok && s.width == 16384 && s.height == 9216, "plenty of memory gives the side limit: 16384 x 9216 for 16:9");
  s = L(1e18, 16.0, 1.0);
  Chk(s.ok && s.width == 16384 && s.height == 16384, "plenty of memory gives 16384 x 16384 for 1:1");
  s = L(1e18, 16.0, 0.5);
  Chk(s.ok && s.width == 8192 && s.height == 16384, "aspect 0.5 is limited by its height: 8192 x 16384");
  s = L(1e18, 16.0, 1.0, 100);
  Chk(s.ok && s.width == 100 && s.height == 100, "a side limit of 100 gives 100 x 100");
  s = L(15.0, 1.0, 2.0);
  Chk(s.ok && s.width == 5 && s.height == 3, "budget 15, aspect 2: 5 x 3 (the height 2.5 rounds up)");
  s = L(14.0, 1.0, 2.0);
  Chk(s.ok && s.width == 4 && s.height == 2, "budget 14, aspect 2: 4 x 2");
  s = L(1.0, 1.0, 4.0);
  Chk(s.ok && s.width == 1 && s.height == 1, "a height below 1 is raised to 1");
  Chk(!L(0.5, 1.0, 1.0).ok && !L(15.0, 16.0, 1.0).ok, "a budget below one pixel is refused");
  const double bad[][3] = {{0, 16, 1}, {-5, 16, 1}, {kNaN, 16, 1}, {kInf, 16, 1}, {1e9, 0, 1}, {1e9, -1, 1}, {1e9, kNaN, 1}, {1e9, kInf, 1}, {1e9, 16, 0}, {1e9, 16, -1}, {1e9, 16, kNaN}, {1e9, 16, kInf}};
  bool refused = true;
  for (const auto& t : bad) refused = refused && !L(t[0], t[1], t[2]).ok;
  Chk(refused && !L(1e9, 16.0, 1.0, 0).ok && !L(1e9, 16.0, 1.0, -3).ok, "a budget, pixel size or aspect that is 0, negative, infinite or not a number, or a side limit below 1, is refused");
  Chk(os::LargestImageReport(L(16000000.0, 16.0, 1.0)) == "Largest image: 1000 x 1000 pixels (1.0 megapixels)", "the report reads 'Largest image: 1000 x 1000 pixels (1.0 megapixels)'");
  s = L(mem, 48.0, 16.0 / 9.0);
  char want[96];
  std::snprintf(want, sizeof want, "Largest image: %d x %d pixels (%.1f megapixels)", s.width, s.height, 1.0 * s.width * s.height / 1e6);
  Chk(os::LargestImageReport(s) == want && os::LargestImageReport(s).find("11.2 megapixels") != std::string::npos, "the 512 MiB report shows its size with one decimal (11.2 megapixels)");
  Chk(os::LargestImageReport(L(0.5, 1.0, 1.0)) == "Largest image: none fits", "a refusal is reported as 'Largest image: none fits'");
}

// BLENDER-CENSUS-0839 (time stretching). Clauses: ratio 1 keeps 10 frames and every output frame shows its own source time; new 2, old 1 doubles 10 frames to 20 and output frame f shows start + (f - start) / 2
// (start 1: frames 1, 2, 3, 20 show 1, 1.5, 2, 10.5); new 1, old 2 halves to 5 and frame 3 shows start + 2 x 2 = 5; the count rounds to the nearest with halves up (10 frames at 2/3 -> 7, at 4/3 -> 13,
// 5 frames at 1/2 -> 3); the start may be negative (start -5, end -1, new 3, old 1: 15 frames, frame -3 shows -5 + 2 / 3); an old or new range of 0 or below gives 0 frames and the start time; an end before
// the start gives 0 frames; stretching by 2 and by 1/2 differ (negative control).
D8_EXTRA_TEST(Sq26OutscapeFrameStretchRemapsOutputFrames) {
  Chk(os::StretchedFrameCount(1, 10, 1, 1) == 10 && os::StretchedFrameCount(0, 0, 5, 5) == 1, "ratio 1 keeps the frame count");
  Chk(Near(os::SourceTimeForOutputFrame(7, 1, 1, 1), 7.0, 1e-15) && Near(os::SourceTimeForOutputFrame(1, 1, 4, 4), 1.0, 1e-15), "ratio 1: every output frame shows its own time");
  Chk(os::StretchedFrameCount(1, 10, 1, 2) == 20, "new 2, old 1 doubles 10 frames to 20");
  Chk(Near(os::SourceTimeForOutputFrame(1, 1, 1, 2), 1.0, 1e-15) && Near(os::SourceTimeForOutputFrame(2, 1, 1, 2), 1.5, 1e-15) && Near(os::SourceTimeForOutputFrame(3, 1, 1, 2), 2.0, 1e-15) && Near(os::SourceTimeForOutputFrame(20, 1, 1, 2), 10.5, 1e-15), "output frames 1, 2, 3, 20 show 1, 1.5, 2, 10.5");
  Chk(os::StretchedFrameCount(1, 10, 2, 1) == 5 && Near(os::SourceTimeForOutputFrame(3, 1, 2, 1), 5.0, 1e-15), "new 1, old 2 halves 10 frames to 5 and frame 3 shows time 5");
  Chk(os::StretchedFrameCount(1, 10, 3, 2) == 7 && os::StretchedFrameCount(1, 10, 3, 4) == 13 && os::StretchedFrameCount(1, 5, 2, 1) == 3 && os::StretchedFrameCount(1, 3, 2, 1) == 2, "the count rounds to the nearest, halves up: 6.67 -> 7, 13.33 -> 13, 2.5 -> 3, 1.5 -> 2");
  Chk(os::StretchedFrameCount(-5, -1, 1, 3) == 15 && Near(os::SourceTimeForOutputFrame(-3, -5, 1, 3), -5.0 + 2.0 / 3.0, 1e-12), "a negative start works: -5..-1 stretched by 3 is 15 frames and frame -3 shows -4.333");
  Chk(os::StretchedFrameCount(1, 10, 0, 2) == 0 && os::StretchedFrameCount(1, 10, 2, 0) == 0 && os::StretchedFrameCount(1, 10, -1, 2) == 0 && os::StretchedFrameCount(1, 10, 2, -1) == 0, "an old or new range of 0 or below gives 0 frames");
  Chk(Near(os::SourceTimeForOutputFrame(9, 4, 0, 2), 4.0, 0) && Near(os::SourceTimeForOutputFrame(9, 4, 2, 0), 4.0, 0) && Near(os::SourceTimeForOutputFrame(9, 4, -2, 2), 4.0, 0), "the source time of a refused ratio is the start");
  Chk(os::StretchedFrameCount(5, 4, 1, 1) == 0 && os::StretchedFrameCount(5, 2, 1, 1) == 0 && os::StretchedFrameCount(5, -9, 3, 2) == 0 && os::StretchedFrameCount(5, 5, 1, 1) == 1, "an end before the start gives 0 frames; a single frame stays one");
  Chk(os::StretchedFrameCount(1, 10, 1, 2) != os::StretchedFrameCount(1, 10, 2, 1) && !Near(os::SourceTimeForOutputFrame(5, 1, 1, 2), os::SourceTimeForOutputFrame(5, 1, 2, 1), 1e-9), "negative control: stretching by 2 and by 1/2 differ");
}

// BLENDER-CENSUS-0845 (file name extensions). Clauses: the extensions are .png .jpg .tga .exr .bmp .tif .hdr; with the option on, "shot" becomes "shot.png" and so on for every format; a name that
// already ends with the extension (any letter case) is left alone ("shot.png", "SHOT.PNG", ".png"), a JPEG name may end with .jpeg and a TIFF name with .tiff, another extension is not replaced
// ("shot.png" as JPEG gives "shot.png.jpg"), a lookalike without the dot gets one ("shotpng" -> "shotpng.png"); with the option off the name is returned as given; an empty name stays empty.
D8_EXTRA_TEST(Sq26OutscapeOutputFileNamesTakeTheFormatExtension) {
  using os::OutputFormat;
  Chk(std::string(os::OutputFormatExtension(OutputFormat::Png)) == ".png" && std::string(os::OutputFormatExtension(OutputFormat::Jpeg)) == ".jpg" && std::string(os::OutputFormatExtension(OutputFormat::Tga)) == ".tga" && std::string(os::OutputFormatExtension(OutputFormat::Exr)) == ".exr" && std::string(os::OutputFormatExtension(OutputFormat::Bmp)) == ".bmp" && std::string(os::OutputFormatExtension(OutputFormat::Tiff)) == ".tif" && std::string(os::OutputFormatExtension(OutputFormat::Hdr)) == ".hdr", "the extensions are .png .jpg .tga .exr .bmp .tif .hdr");
  Chk(os::OutputFileName("shot", OutputFormat::Png, true) == "shot.png" && os::OutputFileName("shot", OutputFormat::Jpeg, true) == "shot.jpg" && os::OutputFileName("shot", OutputFormat::Tga, true) == "shot.tga" && os::OutputFileName("shot", OutputFormat::Exr, true) == "shot.exr" && os::OutputFileName("shot", OutputFormat::Bmp, true) == "shot.bmp" && os::OutputFileName("shot", OutputFormat::Tiff, true) == "shot.tif" && os::OutputFileName("shot", OutputFormat::Hdr, true) == "shot.hdr", "with the option on, shot gets the extension of every format");
  Chk(os::OutputFileName("shot.png", OutputFormat::Png, true) == "shot.png" && os::OutputFileName("SHOT.PNG", OutputFormat::Png, true) == "SHOT.PNG" && os::OutputFileName(".png", OutputFormat::Png, true) == ".png" && os::OutputFileName("a.ExR", OutputFormat::Exr, true) == "a.ExR", "a name that already ends with the extension, in any letter case, is left alone");
  Chk(os::OutputFileName("shot.jpeg", OutputFormat::Jpeg, true) == "shot.jpeg" && os::OutputFileName("shot.JPEG", OutputFormat::Jpeg, true) == "shot.JPEG" && os::OutputFileName("shot.tiff", OutputFormat::Tiff, true) == "shot.tiff" && os::OutputFileName("shot.TIFF", OutputFormat::Tiff, true) == "shot.TIFF", "a JPEG name may end with .jpeg and a TIFF name with .tiff");
  Chk(os::OutputFileName("shot.jpeg", OutputFormat::Png, true) == "shot.jpeg.png" && os::OutputFileName("shot.tiff", OutputFormat::Jpeg, true) == "shot.tiff.jpg" && os::OutputFileName("shot.png", OutputFormat::Jpeg, true) == "shot.png.jpg", ".jpeg and .tiff are accepted only for their own formats; another extension is not replaced");
  Chk(os::OutputFileName("shotpng", OutputFormat::Png, true) == "shotpng.png" && os::OutputFileName("a", OutputFormat::Png, true) == "a.png" && os::OutputFileName("png", OutputFormat::Png, true) == "png.png", "a lookalike without the dot gets the extension; a name shorter than the extension too");
  Chk(os::OutputFileName("shot", OutputFormat::Png, false) == "shot" && os::OutputFileName("shot.jpg", OutputFormat::Png, false) == "shot.jpg", "with the option off the name is returned as given");
  Chk(os::OutputFileName("", OutputFormat::Png, true).empty() && os::OutputFileName("", OutputFormat::Png, false).empty(), "an empty name stays empty");
}

// BLENDER-CENSUS-0861 (date stamp). Clauses (dates from Python's datetime, UTC): 0 is 1970-01-01, 86399 the same day, 86400 1970-01-02, -1 and -86400 1969-12-31, -86401 1969-12-30; 951782400 2000-02-29 and
// 951868800 2000-03-01 (a leap century year); 1709164800 2024-02-29 and 1709251200 2024-03-01; 4107456000 2100-02-28 and 4107542400 2100-03-01 (no leap day in 2100); -2203977600 1900-02-28 and -2203891200
// 1900-03-01; -11670998400 1600-02-29 and -11670912000 1600-03-01; 978220800 2000-12-31, 946598400 1999-12-31, 1767225599 2025-12-31 and 1767225600 2026-01-01; 1234567890 2009-02-13; 1000000000 2001-09-09;
// 253402300799 9999-12-31; -62162121600 is 0000-02-29 (year 0 is a leap year of the proleptic calendar), -62162035200 0000-03-01, -62167219200 0000-01-01 and -62135596800 0001-01-01 (day counts worked by hand from the 400-year cycle); the format is YYYY-MM-DD with zero padding.
D8_EXTRA_TEST(Sq26OutscapeDateStampWritesIsoCivilDates) {
  struct Case { long long t; const char* date; };
  const Case cases[] = {{0, "1970-01-01"}, {86399, "1970-01-01"}, {86400, "1970-01-02"}, {-1, "1969-12-31"}, {-86400, "1969-12-31"}, {-86401, "1969-12-30"}, {951782400, "2000-02-29"}, {951868800, "2000-03-01"},
                        {1709164800, "2024-02-29"}, {1709251200, "2024-03-01"}, {4107456000LL, "2100-02-28"}, {4107542400LL, "2100-03-01"}, {-2203977600LL, "1900-02-28"}, {-2203891200LL, "1900-03-01"},
                        {-11670998400LL, "1600-02-29"}, {-11670912000LL, "1600-03-01"}, {978220800, "2000-12-31"}, {946598400, "1999-12-31"}, {1767225599, "2025-12-31"}, {1767225600, "2026-01-01"},
                        {1234567890, "2009-02-13"}, {1000000000, "2001-09-09"}, {253402300799LL, "9999-12-31"}, {1078012800, "2004-02-29"}, {-14256000, "1969-07-20"}};
  bool all = true;
  std::string firstBad;
  for (const Case& c : cases)
    if (os::StampDate(c.t) != c.date) { all = false; if (firstBad.empty()) firstBad = std::to_string(c.t) + " gave " + os::StampDate(c.t); }
  Chk(all, "the date stamps of 25 instants (leap days, century years, negative times) equal Python's datetime dates" + (firstBad.empty() ? std::string() : " [" + firstBad + "]"));
  Chk(os::StampDate(-62162121600LL) == "0000-02-29" && os::StampDate(-62162035200LL) == "0000-03-01" && os::StampDate(-62167219200LL) == "0000-01-01" && os::StampDate(-62135596800LL) == "0001-01-01" && os::StampDate(-62162035201LL) == "0000-02-29", "before the first of March of year 0 (a leap year of the proleptic calendar) the days count back correctly: 0000-02-29, 0000-03-01, 0000-01-01, 0001-01-01");
  Chk(os::StampDate(1709164800).size() == 10 && os::StampDate(1709164800 + 10 * 86400) == "2024-03-10" && os::StampDate(1709164800 - 60 * 86400) == "2023-12-31", "10 characters, zero-padded day (2024-03-10), and the day count carries across a year end (2023-12-31)");
  Chk(os::StampDate(0) != os::StampDate(86400), "negative control: consecutive days differ");
}

// BLENDER-CENSUS-0872 (render-time stamp). Clauses: 0 is 00:00:00.00; 3725.5 s is 01:02:05.50 (1 h = 3600, 2 min = 120, 5.5 s); 59.999 s rounds to 00:01:00.00 (the hundredths carry); 0.0049 is 00:00:00.00 and
// 0.0051 is 00:00:00.01; 1.25 is 00:00:01.25; 86399.99 is 23:59:59.99; 360000 s is 100:00:00.00 (more than two hour digits); 59.994 is 00:00:59.99; 3599.996 carries to 01:00:00.00; a negative time, a
// NaN and an infinite time are 00:00:00.00; 1e15 counts as 1e12 s = 277777777:46:40.00.
D8_EXTRA_TEST(Sq26OutscapeRenderTimeStampWritesClockText) {
  Chk(os::StampRenderTime(0.0) == "00:00:00.00", "0 s is 00:00:00.00");
  Chk(os::StampRenderTime(3725.5) == "01:02:05.50", "3725.5 s is 01:02:05.50");
  Chk(os::StampRenderTime(59.999) == "00:01:00.00" && os::StampRenderTime(3599.996) == "01:00:00.00", "the rounded hundredths carry into seconds, minutes and hours");
  Chk(os::StampRenderTime(0.0049) == "00:00:00.00" && os::StampRenderTime(0.0051) == "00:00:00.01" && os::StampRenderTime(59.994) == "00:00:59.99", "hundredths are rounded to the nearest");
  Chk(os::StampRenderTime(1.25) == "00:00:01.25" && os::StampRenderTime(86399.99) == "23:59:59.99" && os::StampRenderTime(61.0) == "00:01:01.00", "1.25 s, 86399.99 s and 61 s");
  Chk(os::StampRenderTime(360000.0) == "100:00:00.00" && os::StampRenderTime(36000.0) == "10:00:00.00", "hours have at least two digits and more when needed");
  Chk(os::StampRenderTime(-5.0) == "00:00:00.00" && os::StampRenderTime(kNaN) == "00:00:00.00" && os::StampRenderTime(kInf) == "00:00:00.00" && os::StampRenderTime(-kInf) == "00:00:00.00", "a negative, NaN or infinite time is 00:00:00.00");
  Chk(os::StampRenderTime(1e15) == "277777777:46:40.00" && os::StampRenderTime(1e12) == "277777777:46:40.00", "a time above 1e12 s counts as 1e12 s");
  Chk(os::StampRenderTime(3600.0) != os::StampRenderTime(60.0), "negative control: an hour and a minute differ");
}
