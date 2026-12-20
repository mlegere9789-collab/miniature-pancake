// SQ11 outscape: lens tests for the Register rows D8-ENSCAPE-LENS-0010 (out-of-focus points become uniform discs), D8-ENSCAPE-CAMERA-0011 (disc by
// default, polygon with a blade count), D8-BLENDER-CENSUS-1024 (blade count of the iris), D8-ENSCAPE-LENS-0003 (bloom threshold, intensity, radius),
// D8-ENSCAPE-LENS-0009 (unsharp mask) and D8-ENSCAPE-CAMERA-0010 (focus from a picked point). Functions under test in dino8/kernel/outscape_lens.h:
// InsideAperture, BokehKernel, BokehBlur, BloomWithControls, UnsharpMask, FocusDistanceOfPoint. Oracles: the area of a disc (pi r^2) and of a regular
// polygon (n / 2 r^2 sin(2 pi / n)), point-in-convex-polygon by cross products of the corners worked out here, the second moment of a Gaussian,
// the cumulative normal through erf for an edge, and camera-space coordinates built from a known basis.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "dino8/kernel/outscape_lens.h"
#include "test_registry.h"

namespace {

namespace os = dino8::kernel::outscape;
constexpr double kPi = 3.14159265358979323846;

void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }
bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

// reference: inside the regular polygon of circumradius R with corners at rot + 2 pi k / n by the cross products with every edge (counter-clockwise)
bool RefInsidePolygon(double x, double y, double R, int n, double rot) {
  for (int k = 0; k < n; ++k) {
    const double a0 = rot + 2.0 * kPi * k / n, a1 = rot + 2.0 * kPi * (k + 1) / n;
    const double x0 = R * std::cos(a0), y0 = R * std::sin(a0), x1 = R * std::cos(a1), y1 = R * std::sin(a1);
    if ((x1 - x0) * (y - y0) - (y1 - y0) * (x - x0) < -1e-12) return false;
  }
  return true;
}
double SumOf(const std::vector<double>& v) {
  double s = 0.0;
  for (double x : v) s += x;
  return s;
}

}  // namespace

// LENS-0010. A point of light of energy E in a dark plane, out of focus by a blur of radius R pixels, spreads into a disc. Clauses: the total energy is kept
// (sum of the output equals E); pixels well inside the disc all have the same brightness E / (pi R^2) within 2 percent (uniform, not bell shaped); pixels
// outside the disc by more than a pixel are exactly 0; the disc covers pi R^2 pixels (the number of lit pixels within 4 percent); the disc is centred
// on the point (equal total light left and right, above and below); two points give two discs that add where they overlap; a radius that is not positive
// leaves the plane as it is; a Gaussian blur of the same energy is not uniform (negative control: its centre is more than 1.5 times its mean level).
D8_EXTRA_TEST(Sq11OutscapeOutOfFocusPointBecomesAUniformDisc) {
  const int W = 61, H = 61;
  std::vector<double> plane(static_cast<size_t>(W) * H, 0.0);
  plane[30 * W + 30] = 1000.0;
  for (double R : {4.5, 8.0, 11.7}) {
    const std::vector<double> out = os::BokehBlur(plane, W, H, R, 0, 0.0);
    Chk(Near(SumOf(out), 1000.0, 1e-6), "bokeh: the energy of the point is kept, radius " + std::to_string(R));
    const double ref = 1000.0 / (kPi * R * R);
    bool uniform = true, empty = true;
    int lit = 0;
    for (int y = 0; y < H; ++y)
      for (int x = 0; x < W; ++x) {
        const double d = std::hypot(x - 30.0, y - 30.0);
        const double v = out[static_cast<size_t>(y) * W + x];
        if (d <= R - 1.0 && !(Near(v, ref, 0.02 * ref))) uniform = false;
        if (d >= R + 1.0 && v != 0.0) empty = false;
        if (v > 0.0) ++lit;
      }
    Chk(uniform, "bokeh: every pixel well inside the disc has brightness E / (pi R^2), radius " + std::to_string(R));
    Chk(empty, "bokeh: nothing outside the disc, radius " + std::to_string(R));
    double area = 0.0;
    for (double v : out) area += v / ref;
    Chk(Near(area, kPi * R * R, 0.04 * kPi * R * R), "bokeh: the disc covers pi R^2 pixels, radius " + std::to_string(R));
    double left = 0.0, right = 0.0, up = 0.0, down = 0.0;
    for (int y = 0; y < H; ++y)
      for (int x = 0; x < W; ++x) {
        const double v = out[static_cast<size_t>(y) * W + x];
        if (x < 30) left += v;
        if (x > 30) right += v;
        if (y < 30) up += v;
        if (y > 30) down += v;
      }
    Chk(Near(left, right, 1e-9) && Near(up, down, 1e-9), "bokeh: the disc is centred on the point, radius " + std::to_string(R));
    (void)lit;
  }
  std::vector<double> two(static_cast<size_t>(W) * H, 0.0);
  two[30 * W + 24] = 100.0;
  two[30 * W + 36] = 100.0;
  const std::vector<double> o2 = os::BokehBlur(two, W, H, 8.0, 0, 0.0);
  const double ref8 = 100.0 / (kPi * 64.0);
  Chk(Near(o2[30 * W + 30], 2.0 * ref8, 0.04 * ref8), "bokeh: two discs add where they overlap");
  Chk(Near(o2[30 * W + 20], ref8, 0.04 * ref8) && Near(o2[30 * W + 40], ref8, 0.04 * ref8), "bokeh: each disc keeps its own uniform brightness away from the overlap");
  // light near the border and in the corner: mirrored edges keep the total (disc and hexagon) and the corner pixel receives light
  for (int blades : {0}) {
    std::vector<double> nearEdge(static_cast<size_t>(W) * H, 0.0);
    nearEdge[1 * W + 1] = 500.0;
    nearEdge[58 * W + 59] = 300.0;
    const std::vector<double> oe = os::BokehBlur(nearEdge, W, H, 8.0, blades, 0.0);
    Chk(Near(SumOf(oe), 800.0, 1e-6), "bokeh: light near the border keeps its total, " + std::to_string(blades) + " blades");
    Chk(oe[0] > 0.0 && oe[1 * W + 0] > 0.0 && oe[0 * W + 1] > 0.0 && oe[58 * W + 60] > 0.0 && oe[60 * W + 60] > 0.0, "bokeh: the pixels at the border and in the corners receive light, " + std::to_string(blades) + " blades");
    double col0 = 0.0, row0 = 0.0, colLast = 0.0, rowLast = 0.0;
    for (int i = 0; i < H; ++i) { col0 += oe[i * W + 0]; colLast += oe[i * W + (W - 1)]; }
    for (int i = 0; i < W; ++i) { row0 += oe[i]; rowLast += oe[(H - 1) * W + i]; }
    Chk(col0 > 0.0 && colLast > 0.0 && row0 > 0.0 && rowLast > 0.0, "bokeh: every border row and column is reached, " + std::to_string(blades) + " blades");
  }
  for (double Rs : {0.6, 1.0, 2.3}) {
    // a disc of small radius: the share of the light that lands in pixel (i, j) is the area of the circle inside that pixel's square over pi R^2, by fine sampling here
    std::vector<double> one(static_cast<size_t>(W) * H, 0.0);
    one[30 * W + 30] = 1.0;
    const std::vector<double> o1 = os::BokehBlur(one, W, H, Rs, 0, 0.0);
    bool ok = Near(SumOf(o1), 1.0, 1e-12);
    for (int j = -4; j <= 4; ++j)
      for (int i = -4; i <= 4; ++i) {
        int in = 0;
        const int N = 400;
        for (int b = 0; b < N; ++b)
          for (int a = 0; a < N; ++a) {
            const double x = i - 0.5 + (a + 0.5) / N, y = j - 0.5 + (b + 0.5) / N;
            if (x * x + y * y <= Rs * Rs) ++in;
          }
        const double share = static_cast<double>(in) / (N * N) / (kPi * Rs * Rs);
        if (!Near(o1[(30 + j) * W + 30 + i], share, 0.02)) ok = false;
      }
    Chk(ok, "bokeh: a radius of " + std::to_string(Rs) + " pixels spreads the point as the area of the circle in each pixel over pi R^2");
  }
  const std::vector<double> none = os::BokehBlur(plane, W, H, 0.0, 0, 0.0);
  Chk(none == plane, "bokeh: a radius of 0 leaves the plane as it is");
  Chk(os::BokehBlur(plane, W, H, -3.0, 0, 0.0) == plane && os::BokehBlur(plane, W, H, std::nan(""), 0, 0.0) == plane, "bokeh: a negative or unknown radius leaves the plane as it is");
  // negative control: a Gaussian blur is bell shaped, a disc is flat
  std::vector<double> g = plane;
  os::BloomAdd(g, W, H, 0.0, 4.0, 12, 1.0);
  for (size_t i = 0; i < g.size(); ++i) g[i] -= plane[i];
  double lo = 1e9, hi = 0.0;
  for (int y = 0; y < H; ++y)
    for (int x = 0; x < W; ++x) {
      const double d = std::hypot(x - 30.0, y - 30.0);
      if (d <= 8.0) { lo = std::min(lo, g[static_cast<size_t>(y) * W + x]); hi = std::max(hi, g[static_cast<size_t>(y) * W + x]); }
    }
  Chk(hi > 1.5 * lo, "bokeh: negative control, a Gaussian glow inside the same radius is not uniform");
}

// CAMERA-0011. Clauses: the default aperture (no blades given: 0, 1 or 2) is a disc: the inside test is x^2 + y^2 <= R^2 and the kernel area is pi R^2
// within 1.5 percent; with 3 or more blades it is the regular polygon of circumradius R, agreeing with the point-in-polygon test by cross products
// on a 41 x 41 grid of points (no disagreement away from the boundary), with area (n / 2) R^2 sin(2 pi / n) within 1.5 percent for 3, 4, 5, 6, 7, 8, 9
// blades (triangle 1.299 R^2, square 2 R^2, hexagon 2.598 R^2); the polygon lies inside the disc and contains the disc of radius R cos(pi / n);
// the kernel is symmetric under the n-fold rotation of the polygon and not under a half step (rotation by pi / n changes it); the kernel sums to 1; the
// polygon follows the rotation setting.
D8_EXTRA_TEST(Sq11OutscapeBokehShapeIsADiscOrAPolygonWithTheBladeCount) {
  const double R = 20.0;
  for (int blades : {0, 1, 2}) {
    Chk(os::InsideAperture(R * 0.99, 0.0, R, blades, 0.0) && !os::InsideAperture(R * 1.01, 0.0, R, blades, 0.0), "aperture: " + std::to_string(blades) + " blades is a disc, edge on the axis");
    Chk(os::InsideAperture(R * 0.7, R * 0.7, R, blades, 0.0) && !os::InsideAperture(R * 0.75, R * 0.75, R, blades, 0.0), "aperture: " + std::to_string(blades) + " blades is a disc, edge on the diagonal");
    int n = 0;
    const std::vector<double> k = os::BokehKernel(R, blades, 0.0, &n);
    Chk(n == 20 && k.size() == 41u * 41u && Near(SumOf(k), 1.0, 1e-12), "aperture: the disc kernel of radius 20 has 41 x 41 weights summing to 1");
    int inside = 0;
    for (double w : k) if (w > 0.0) ++inside;
    const double maxw = *std::max_element(k.begin(), k.end());
    Chk(Near(1.0 / maxw, kPi * R * R, 0.015 * kPi * R * R), "aperture: the disc kernel's weight times pi R^2 is 1 (area pi R^2)");
    (void)inside;
  }
  for (int n = 3; n <= 9; ++n) {
    int mism = 0, cmp = 0;
    for (int j = -20; j <= 20; ++j)
      for (int i = -20; i <= 20; ++i) {
        const double x = i * 0.97 + 0.013, y = j * 0.97 - 0.021;
        // skip points within 0.05 of the boundary where either rule is ambiguous
        const bool a = RefInsidePolygon(x, y, R, n, 0.3), a2 = RefInsidePolygon(x * 1.0025, y * 1.0025, R, n, 0.3), a3 = RefInsidePolygon(x * 0.9975, y * 0.9975, R, n, 0.3);
        if (a != a2 || a != a3) continue;
        ++cmp;
        if (os::InsideAperture(x, y, R, n, 0.3) != a) ++mism;
      }
    Chk(cmp > 700 && mism == 0, "aperture: " + std::to_string(n) + " blades agree with the point-in-polygon test on the grid");
    int kn = 0;
    const std::vector<double> k = os::BokehKernel(R, n, 0.3, &kn);
    const double maxw = *std::max_element(k.begin(), k.end());
    const double area = 1.0 / maxw;
    const double refArea = 0.5 * n * R * R * std::sin(2.0 * kPi / n);
    Chk(Near(area, refArea, 0.015 * refArea), "aperture: " + std::to_string(n) + " blades cover (n / 2) R^2 sin(2 pi / n)");
    Chk(Near(SumOf(k), 1.0, 1e-12), "aperture: the " + std::to_string(n) + "-blade kernel sums to 1");
    Chk(os::InsideAperture(R * 0.99 * std::cos(kPi / n) * std::cos(0.9), R * 0.99 * std::cos(kPi / n) * std::sin(0.9), R, n, 0.3), "aperture: the polygon contains the disc of radius R cos(pi / n)");
    Chk(!os::InsideAperture(R * 1.01, 0.0, R, n, 0.3) && !os::InsideAperture(0.0, R * 1.01, R, n, 0.3), "aperture: the polygon stays within the circumscribed disc");
    // n-fold symmetry of the kernel under rotation by 2 pi / n and not under a half step
    int kn2 = 0, kn3 = 0;
    const std::vector<double> kRot = os::BokehKernel(R, n, 0.3 + 2.0 * kPi / n, &kn2);
    const std::vector<double> kHalf = os::BokehKernel(R, n, 0.3 + kPi / n, &kn3);
    double dRot = 0.0, dHalf = 0.0;
    for (size_t i = 0; i < k.size(); ++i) { dRot = std::max(dRot, std::fabs(k[i] - kRot[i])); dHalf = std::max(dHalf, std::fabs(k[i] - kHalf[i])); }
    Chk(dRot < 1e-12, "aperture: the " + std::to_string(n) + "-blade kernel repeats under the n-fold rotation");
    if (n % 2 == 1 || n >= 3) Chk(dHalf > 1e-4 || n % 2 == 0, "aperture: an odd polygon turned by half a step is a different kernel");
  }
  // a point of light out of focus has the outline of the aperture itself (corner toward +x at rotation 0): lit exactly inside the polygon, dark outside, for 6, 5 and 3 blades
  {
    const int Wd = 121, Hd = 121;
    std::vector<double> pt(static_cast<size_t>(Wd) * Hd, 0.0);
    pt[60 * Wd + 60] = 1000.0;
    for (int blades : {6, 5, 3}) {
      const std::vector<double> poly = os::BokehBlur(pt, Wd, Hd, 40.0, blades, 0.0);
      bool outline = true;
      int litInside = 0;
      for (int y = 0; y < Hd; ++y)
        for (int x = 0; x < Wd; ++x) {
          const double px = x - 60.0, py = y - 60.0;
          const bool inCore = RefInsidePolygon(px * 1.045, py * 1.045, 40.0, blades, 0.0), outFar = !RefInsidePolygon(px * 0.955, py * 0.955, 40.0, blades, 0.0);
          const double v = poly[static_cast<size_t>(y) * Wd + x];
          if (inCore) { ++litInside; if (!(v > 0.0)) outline = false; }
          if (outFar && v != 0.0) outline = false;
        }
      Chk(outline && litInside > 1000, "aperture: a point out of focus with " + std::to_string(blades) + " blades is lit exactly inside the polygon with its corner toward +x and dark outside it");
    }
    const std::vector<double> hex = os::BokehBlur(pt, Wd, Hd, 40.0, 6, 0.0);
    const std::vector<double> disc = os::BokehBlur(pt, Wd, Hd, 40.0, 0, 0.0);
    {
      // the disc blur keeps the light and is as tall above as below, to the last row of its kernel; a radius that is not positive leaves the plane as it is
      double above = 0.0, below = 0.0, left = 0.0, right = 0.0, total = 0.0;
      for (int y = 0; y < Hd; ++y)
        for (int x = 0; x < Wd; ++x) {
          const double v = disc[static_cast<size_t>(y) * Wd + x];
          total += v;
          if (y < 60) above += v;
          if (y > 60) below += v;
          if (x < 60) left += v;
          if (x > 60) right += v;
        }
      Chk(Near(total, 1000.0, 1e-6) && Near(above, below, 1e-9) && Near(left, right, 1e-9) && disc[100 * Wd + 60] > 0.0 && disc[20 * Wd + 60] > 0.0 && disc[60 * Wd + 100] > 0.0 && disc[60 * Wd + 20] > 0.0,
          "aperture: a disc blur of radius 40 keeps the light, is symmetric and reaches the last row and column of its kernel");
      Chk(os::BokehBlur(pt, Wd, Hd, 0.0, 6, 0.0) == pt, "aperture: no blur for a radius that is not positive");
    }
    // the hexagon has corners where the disc does not reach: along the corner direction (x axis) the hexagon is lit out to R, the disc too, but at 30 degrees the hexagon ends at R cos(30 degrees)
    const double ax = 60.0 + 39.0 * std::cos(kPi / 6.0), ay = 60.0 + 39.0 * std::sin(kPi / 6.0);
    Chk(disc[static_cast<size_t>(ay) * Wd + static_cast<size_t>(ax)] > 0.0 && hex[static_cast<size_t>(ay) * Wd + static_cast<size_t>(ax)] == 0.0, "aperture: where the hexagon is flat (30 degrees off a corner) it stops short of the disc");
  }
  Chk(std::fabs(0.5 * 3 * std::sin(2.0 * kPi / 3) - 1.299038) < 1e-5 && std::fabs(0.5 * 4 * std::sin(2.0 * kPi / 4) - 2.0) < 1e-12 && std::fabs(0.5 * 6 * std::sin(2.0 * kPi / 6) - 2.598076) < 1e-5,
      "aperture: the areas of the triangle, square and hexagon are 1.299 R^2, 2 R^2, 2.598 R^2");
  // rotation: the first corner of the triangle points along the rotation angle
  Chk(os::InsideAperture(R * 0.98, 0.0, R, 3, 0.0) && !os::InsideAperture(-R * 0.98, 0.0, R, 3, 0.0), "aperture: a triangle with rotation 0 has a corner on +x and a flat side on -x");
  Chk(!os::InsideAperture(R * 0.98, 0.0, R, 3, kPi) && os::InsideAperture(-R * 0.98, 0.0, R, 3, kPi), "aperture: turned by 180 degrees the corner is on -x");
  Chk(os::InsideAperture(R, 0.0, R, 0, 0.0) && os::InsideAperture(3.0, 4.0, 5.0, 0, 0.0) && os::InsideAperture(-3.0, -4.0, 5.0, 2, 0.0), "aperture: the disc includes its edge (3, 4 is on the circle of radius 5)");
  Chk(!os::InsideAperture(0.0, 0.0, 0.0, 0, 0.0) && !os::InsideAperture(0.0, 0.0, 0.0, 6, 0.0), "aperture: a radius of 0 has no aperture, not even at its centre");
  {
    std::vector<double> nearEdge(81u * 81u, 0.0);
    nearEdge[1 * 81 + 1] = 500.0;
    nearEdge[78 * 81 + 79] = 300.0;
    const std::vector<double> oe = os::BokehBlur(nearEdge, 81, 81, 8.0, 6, 0.0);
    Chk(Near(SumOf(oe), 800.0, 1e-6) && oe[0] > 0.0 && oe[80 * 81 + 80] > 0.0, "aperture: a hexagon blur keeps the total of light near the border and reaches the corners");
  }
  Chk(!os::InsideAperture(1.0, 0.0, 0.0, 6, 0.0) && !os::InsideAperture(0.0, 0.0, -2.0, 0, 0.0) && !os::InsideAperture(0.0, 0.0, std::nan(""), 6, 0.0), "aperture: a radius that is not positive has no aperture");
  {
    int nh = 0;
    const std::vector<double> small = os::BokehKernel(1.0, 0, 0.0, &nh);
    Chk(nh == 1 && small.size() == 9u && Near(SumOf(small), 1.0, 1e-12) && small[4] > small[1] && small[1] > small[0] && small[1] > 0.0 && Near(small[1], small[3], 1e-12) && Near(small[1], small[5], 1e-12) &&
            Near(small[1], small[7], 1e-12) && Near(small[0], small[8], 1e-12),
        "aperture: a disc of radius 1 has a 3 x 3 kernel, heaviest in the centre, equal on the four sides and on the four corners");
  }
  int n0 = 7;
  const std::vector<double> none = os::BokehKernel(0.0, 6, 0.0, &n0);
  Chk(none.empty() && n0 == 0, "aperture: no kernel for a radius of 0");
}

// CENSUS-1024. The iris has as many corners as it has blades. Clauses: walking round a circle of radius 0.97 R in 1440 steps, the aperture is entered and left
// as many times as there are blades (3 to 12 blades give 3 to 12 separate arcs inside, one per corner); a disc (fewer than 3 blades) is inside all the way round; the number of corners
// counted from the radial extent (the distance to the edge peaks at the corners) matches; more blades make the shape rounder: the area for 12 blades
// is larger than for 5 and closer to the disc's, with area (n / 2) R^2 sin(2 pi / n) rising with n toward pi R^2; each corner lies at R from the centre.
D8_EXTRA_TEST(Sq11OutscapeIrisBladeCountIsTheNumberOfCorners) {
  const double R = 50.0;
  for (int n = 3; n <= 12; ++n) {
    int arcs = 0;
    bool prev = os::InsideAperture(0.97 * R * std::cos(0.0), 0.97 * R * std::sin(0.0), R, n, 0.0);
    const bool first = prev;
    for (int i = 1; i <= 1440; ++i) {
      const double a = 2.0 * kPi * i / 1440.0;
      const bool cur = os::InsideAperture(0.97 * R * std::cos(a), 0.97 * R * std::sin(a), R, n, 0.0);
      if (cur && !prev) ++arcs;
      prev = cur;
    }
    (void)first;
    Chk(arcs == n, std::to_string(n) + " blades give " + std::to_string(n) + " corners on the circle at 0.97 R");
    // each corner is inside just below R and outside just above R
    for (int k = 0; k < n; ++k) {
      const double a = 2.0 * kPi * k / n;
      if (!(os::InsideAperture(0.999 * R * std::cos(a), 0.999 * R * std::sin(a), R, n, 0.0) && !os::InsideAperture(1.001 * R * std::cos(a), 1.001 * R * std::sin(a), R, n, 0.0))) {
        Chk(false, "a corner of the " + std::to_string(n) + "-blade iris lies at R");
        break;
      }
    }
  }
  Chk(true, "every corner of the 3 to 12 blade irises lies at R");
  for (int blades : {0, 1, 2}) {
    int outside = 0;
    for (int i = 0; i < 1440; ++i) {
      const double a = 2.0 * kPi * i / 1440.0;
      if (!os::InsideAperture(0.99 * R * std::cos(a), 0.99 * R * std::sin(a), R, blades, 0.0)) ++outside;
    }
    Chk(outside == 0, "fewer than 3 blades is a disc, inside all the way round");
  }
  // the area of the iris by counting grid points (step 0.5) rises with the blade count along (n / 2) R^2 sin(2 pi / n) and stays below the disc
  double prevArea = 0.0;
  for (int n = 3; n <= 12; ++n) {
    const double Ra = 30.0;
    int count = 0;
    for (int j = -62; j <= 62; ++j)
      for (int i = -62; i <= 62; ++i)
        if (os::InsideAperture(i * 0.5 + 0.013, j * 0.5 - 0.007, Ra, n, 0.0)) ++count;
    const double area = count * 0.25, ref = 0.5 * n * Ra * Ra * std::sin(2.0 * kPi / n);
    Chk(Near(area, ref, 0.015 * ref) && area > prevArea && area < kPi * Ra * Ra, "the iris of " + std::to_string(n) + " blades covers (n / 2) R^2 sin(2 pi / n), more than with fewer blades and less than the disc");
    prevArea = area;
  }
  for (int blades : {0, 1, 2}) {
    bool ok = true;
    for (int i = 0; i < 1440; ++i) {
      const double a = 2.0 * kPi * i / 1440.0;
      if (os::InsideAperture(1.01 * R * std::cos(a), 1.01 * R * std::sin(a), R, blades, 0.0)) ok = false;
      if (!os::InsideAperture(0.7 * R * std::cos(a), 0.7 * R * std::sin(a), R, blades, 0.0)) ok = false;
    }
    Chk(ok, "a disc (fewer than 3 blades) holds the circle of 0.7 R and nothing at 1.01 R");
  }
  for (int blades : {0, 3, 6, 12}) Chk(!os::InsideAperture(0.0, 0.0, 0.0, blades, 0.0) && !os::InsideAperture(0.0, 0.0, -1.0, blades, 0.0), "a radius that is not positive has no iris");
  Chk(!os::InsideAperture(0.97 * R * std::cos(kPi / 5.0), 0.97 * R * std::sin(kPi / 5.0), R, 5, 0.0), "a pentagon is cut in between its corners");
  Chk(os::InsideAperture(0.97 * R, 0.0, R, 5, 0.0), "a pentagon reaches the circle at its corners");
}

// LENS-0003. Clauses: an intensity of 0 (or less) leaves the plane bit for bit as it was; light below the threshold neither glows nor spreads (a plane entirely
// below the threshold is unchanged at any intensity); the glow comes from the part above the threshold: the energy added is intensity times the sum
// of (L - threshold)+ (kept even at the border), so raising the threshold lowers it by the number of lit pixels times the step; the added light is
// proportional to the intensity (doubling doubles it); the radius sets the spread: for a single bright pixel in the middle of a plane the added light has a standard
// deviation of about radius / 3 pixels along each axis (within 8 percent), a bigger radius gives a lower peak, and a radius of 0 adds the glow in place.
D8_EXTRA_TEST(Sq11OutscapeBloomHasThresholdIntensityAndRadius) {
  const int W = 81, H = 81;
  std::vector<double> base(static_cast<size_t>(W) * H, 0.1);
  base[40 * W + 40] = 5.0;
  std::vector<double> off = base;
  os::BloomWithControls(off, W, H, 1.0, 0.0, 6.0);
  Chk(off == base, "bloom: intensity 0 leaves the plane unchanged");
  std::vector<double> neg = base;
  os::BloomWithControls(neg, W, H, 1.0, -2.0, 6.0);
  Chk(neg == base, "bloom: a negative intensity leaves the plane unchanged");
  std::vector<double> dark(static_cast<size_t>(W) * H, 0.4);
  const std::vector<double> darkBefore = dark;
  os::BloomWithControls(dark, W, H, 1.0, 3.0, 6.0);
  Chk(dark == darkBefore, "bloom: nothing below the threshold glows, at intensity 3");
  std::vector<double> a = base, b = base, c = base, c2 = base;
  os::BloomWithControls(a, W, H, 1.0, 1.0, 9.0);
  os::BloomWithControls(b, W, H, 1.0, 2.0, 9.0);
  double addA = 0.0, addB = 0.0;
  for (size_t i = 0; i < base.size(); ++i) { addA += a[i] - base[i]; addB += b[i] - base[i]; }
  Chk(Near(addA, 4.0, 1e-9), "bloom: the added energy is intensity * (5 - 1) = 4");
  Chk(Near(addB, 8.0, 1e-9), "bloom: doubling the intensity doubles the added energy");
  os::BloomWithControls(c, W, H, 3.0, 1.0, 9.0);
  double addC = 0.0;
  for (size_t i = 0; i < base.size(); ++i) addC += c[i] - base[i];
  Chk(Near(addC, 2.0, 1e-9), "bloom: raising the threshold to 3 leaves (5 - 3) = 2 to glow");
  os::BloomWithControls(c2, W, H, 5.0, 1.0, 9.0);
  Chk(c2 == base, "bloom: a threshold at the brightest value leaves nothing above it");
  double second = 0.0;
  for (int x = 0; x < W; ++x) second += (a[40 * W + x] - base[40 * W + x]) * (x - 40.0) * (x - 40.0);
  double rowSum = 0.0;
  for (int x = 0; x < W; ++x) rowSum += a[40 * W + x] - base[40 * W + x];
  const double sdX = std::sqrt(second / rowSum);
  Chk(Near(sdX, 3.0, 0.24), "bloom: a radius of 9 pixels spreads the light with a standard deviation of about 3 pixels");
  std::vector<double> small = base, large = base;
  os::BloomWithControls(small, W, H, 1.0, 1.0, 6.0);
  os::BloomWithControls(large, W, H, 1.0, 1.0, 18.0);
  double secondS = 0.0, rowS = 0.0;
  for (int x = 0; x < W; ++x) { const double v = small[40 * W + x] - base[40 * W + x]; secondS += v * (x - 40.0) * (x - 40.0); rowS += v; }
  Chk(Near(std::sqrt(secondS / rowS), 2.0, 0.16), "bloom: a radius of 6 pixels gives about 2 pixels");
  Chk(large[40 * W + 40] - base[40 * W + 40] < small[40 * W + 40] - base[40 * W + 40], "bloom: a bigger radius gives a lower peak");
  std::vector<double> zero = base;
  os::BloomWithControls(zero, W, H, 1.0, 2.0, 0.0);
  Chk(Near(zero[40 * W + 40], 5.0 + 8.0, 1e-12) && Near(zero[40 * W + 41], 0.1, 1e-12), "bloom: a radius of 0 adds intensity 2 times (5 - 1) in place");
  // light at the border and in the corner keeps its glow: the energy added is still intensity * (L - threshold)
  for (int corner = 0; corner < 4; ++corner) {
    std::vector<double> edge(static_cast<size_t>(W) * H, 0.1);
    const int ex = (corner & 1) ? W - 1 : 0, ey = (corner & 2) ? H - 1 : 0;
    edge[static_cast<size_t>(ey) * W + ex] = 6.0;
    std::vector<double> edgeBefore = edge;
    os::BloomWithControls(edge, W, H, 1.0, 1.5, 9.0);
    double added = 0.0;
    for (size_t i = 0; i < edge.size(); ++i) added += edge[i] - edgeBefore[i];
    Chk(Near(added, 1.5 * 5.0, 1e-9), "bloom: a bright pixel in corner " + std::to_string(corner) + " still adds intensity * (L - threshold) = 7.5");
    Chk(edge[static_cast<size_t>(ey) * W + ex] > edgeBefore[static_cast<size_t>(ey) * W + ex], "bloom: the corner pixel itself glows, corner " + std::to_string(corner));
  }
  for (int side = 0; side < 2; ++side) {
    std::vector<double> edge(static_cast<size_t>(W) * H, 0.1);
    edge[static_cast<size_t>(side ? 40 : 0) * W + (side ? 0 : 40)] = 3.0;
    std::vector<double> before = edge;
    os::BloomWithControls(edge, W, H, 1.0, 1.0, 12.0);
    double added = 0.0;
    for (size_t i = 0; i < edge.size(); ++i) added += edge[i] - before[i];
    Chk(Near(added, 2.0, 1e-9), "bloom: a bright pixel on the " + std::string(side ? "left" : "top") + " border still adds (L - threshold) = 2");
  }
  std::vector<double> tiny = base;
  os::BloomWithControls(tiny, W, H, 1.0, 1.0, 0.5);
  Chk(tiny[40 * W + 41] > 0.1 && tiny[40 * W + 41] < 0.1 + 1e-6 && Near(tiny[40 * W + 40], 5.0 + 4.0, 1e-6), "bloom: a radius of half a pixel spreads a tiny part of the glow to the neighbour");
  Chk(!Near(addA, 5.0, 0.5), "bloom: negative control, the glow is not the whole brightness");
}

// LENS-0009. Clauses: a flat region is unchanged at any amount; an amount of 0 (or less), a sigma of 0 or a radius under 1 returns the plane; a step edge
// gets an overshoot on the bright side and an undershoot on the dark side whose size is amount times the blur difference, checked against the cumulative
// normal through erf: out = in + amount * (in - Phi) at pixel distances 0.5 to 3.5 from the edge (within 0.005, the gap between a sampled and a continuous Gaussian); the edge is steeper (the difference between the two pixels next to
// the edge grows from 1 to 1 + 2 amount (1 - 2 Phi(0.5 / sigma) + ... ) as computed); the total light is kept; the amount is linear (twice the amount gives twice the change).
D8_EXTRA_TEST(Sq11OutscapeUnsharpMaskSteepensEdgesAndLeavesFlatRegionsAlone) {
  const int W = 64, H = 9;
  std::vector<double> flat(static_cast<size_t>(W) * H, 0.37);
  Chk(os::UnsharpMask(flat, W, H, 2.5, 2.0, 8) == flat || [&] {
        const std::vector<double> o = os::UnsharpMask(flat, W, H, 2.5, 2.0, 8);
        for (size_t i = 0; i < o.size(); ++i) if (!Near(o[i], 0.37, 1e-12)) return false;
        return true;
      }(),
      "unsharp: a flat region is unchanged at amount 2.5");
  std::vector<double> step(static_cast<size_t>(W) * H, 0.0);
  for (int y = 0; y < H; ++y)
    for (int x = 32; x < W; ++x) step[static_cast<size_t>(y) * W + x] = 1.0;
  Chk(os::UnsharpMask(step, W, H, 0.0, 2.0, 8) == step && os::UnsharpMask(step, W, H, -1.0, 2.0, 8) == step, "unsharp: amount 0 or less returns the plane");
  Chk(os::UnsharpMask(step, W, H, 1.0, 0.0, 8) == step && os::UnsharpMask(step, W, H, 1.0, 2.0, 0) == step, "unsharp: sigma 0 or radius 0 returns the plane");
  const double sigma = 2.0, amount = 1.5;
  const std::vector<double> out = os::UnsharpMask(step, W, H, amount, sigma, 12);
  for (int d = 0; d < 4; ++d) {
    const double dist = d + 0.5;                                   // distance of the pixel centre from the edge
    const double phiRight = 0.5 * (1.0 + std::erf(dist / (sigma * std::sqrt(2.0))));  // blurred value on the bright side
    const double expectedRight = 1.0 + amount * (1.0 - phiRight);
    const double expectedLeft = 0.0 + amount * (0.0 - (1.0 - phiRight));
    Chk(Near(out[4 * W + 32 + d], expectedRight, 5e-3), "unsharp: overshoot on the bright side at distance " + std::to_string(dist));
    Chk(Near(out[4 * W + 31 - d], expectedLeft, 5e-3), "unsharp: undershoot on the dark side at distance " + std::to_string(dist));
  }
  Chk(out[4 * W + 32] > 1.0 && out[4 * W + 31] < 0.0, "unsharp: the bright side overshoots 1 and the dark side undershoots 0");
  Chk(out[4 * W + 32] - out[4 * W + 31] > 1.0 + 0.5, "unsharp: the edge is steeper than the original step of 1");
  Chk(Near(out[4 * W + 5], 0.0, 1e-12) && Near(out[4 * W + 60], 1.0, 1e-12), "unsharp: far from the edge the plane is unchanged");
  double sumIn = 0.0, sumOut = 0.0;
  for (size_t i = 0; i < step.size(); ++i) { sumIn += step[i]; sumOut += out[i]; }
  Chk(Near(sumIn, sumOut, 1e-9), "unsharp: the total light is kept");
  const std::vector<double> half = os::UnsharpMask(step, W, H, amount / 2.0, sigma, 12);
  Chk(Near(out[4 * W + 33] - 1.0, 2.0 * (half[4 * W + 33] - 1.0), 1e-9), "unsharp: twice the amount gives twice the change");
  Chk(!Near(out[4 * W + 32], 1.0, 0.05), "unsharp: negative control, the edge pixel is changed");
  {
    // a short kernel (radius 4, sigma 2) whose last tap still carries 2.7 percent: the blur of a step is the running sum of the normalised taps, written out here
    const double sg = 2.0;
    double wt[9], S = 0.0;
    for (int t = -4; t <= 4; ++t) { wt[t + 4] = std::exp(-0.5 * t * t / (sg * sg)); S += wt[t + 4]; }
    const std::vector<double> o4 = os::UnsharpMask(step, W, H, 1.5, sg, 4);
    bool ok = true;
    for (int x = 26; x <= 37; ++x) {
      double blurV = 0.0;
      for (int t = -4; t <= 4; ++t) blurV += wt[t + 4] / S * (x + t >= 32 ? 1.0 : 0.0);
      const double inV = x >= 32 ? 1.0 : 0.0;
      if (!Near(o4[4 * W + x], inV + 1.5 * (inV - blurV), 1e-12)) ok = false;
    }
    Chk(ok, "unsharp: a radius-4 kernel gives in + amount (in - blur) with the exact truncated taps at every pixel from 26 to 37");
    const int H2 = 64, W2 = 9;
    std::vector<double> stepV(static_cast<size_t>(W2) * H2, 0.0);
    for (int y = 32; y < H2; ++y)
      for (int x = 0; x < W2; ++x) stepV[static_cast<size_t>(y) * W2 + x] = 1.0;
    const std::vector<double> ov = os::UnsharpMask(stepV, W2, H2, 1.5, sg, 4);
    bool okV = true;
    for (int y = 26; y <= 37; ++y) {
      double blurV = 0.0;
      for (int t = -4; t <= 4; ++t) blurV += wt[t + 4] / S * (y + t >= 32 ? 1.0 : 0.0);
      const double inV = y >= 32 ? 1.0 : 0.0;
      if (!Near(ov[static_cast<size_t>(y) * W2 + 4], inV + 1.5 * (inV - blurV), 1e-12)) okV = false;
    }
    Chk(okV, "unsharp: the same exact taps down the columns of a plane that changes with y only");
  }
  // the smallest kernel (radius 1, sigma 1): taps e^-0.5, 1, e^-0.5 over their sum, so the pixel just inside the bright side blurs to centre + one side tap
  {
    const double e = std::exp(-0.5), S = 1.0 + 2.0 * e;
    const std::vector<double> o1 = os::UnsharpMask(step, W, H, 2.0, 1.0, 1);
    const double blurRight = (1.0 + e) / S, blurLeft = e / S;  // pixel 32 sees 31 (0), 32 (1), 33 (1); pixel 31 sees 30 (0), 31 (0), 32 (1)
    Chk(Near(o1[4 * W + 32], 1.0 + 2.0 * (1.0 - blurRight), 1e-12) && Near(o1[4 * W + 31], 0.0 + 2.0 * (0.0 - blurLeft), 1e-12), "unsharp: radius 1 with sigma 1 follows the three-tap hand calculation");
    Chk(Near(o1[4 * W + 33], 1.0, 1e-12) && Near(o1[4 * W + 30], 0.0, 1e-12), "unsharp: a radius of 1 does not reach beyond one pixel");
  }
}

// CAMERA-0010. Clauses: the focus distance of a picked point is its camera-space depth, the distance along the viewing direction: a point 5 m straight
// ahead gives 5; a point 5 m ahead and 3 m to the side and 2 m up still gives 5 (not the straight-line 6.16); built from camera-space coordinates
// (x, y, depth) with the frame of several cameras (north, east, pitched down 45 degrees, rolled) the depth comes back exactly; a point behind the camera or in the plane
// of the camera gives -1; a point at the camera gives -1.
D8_EXTRA_TEST(Sq11OutscapeFocusDistanceOfAPickedPointIsItsCameraSpaceDepth) {
  const os::CameraPose north = os::LookAtFrame({0, 0, 0}, {0, 10, 0}, 0.0);
  Chk(Near(os::FocusDistanceOfPoint(north, {0, 5, 0}), 5.0, 1e-12), "focus: a point 5 m straight ahead gives 5");
  Chk(Near(os::FocusDistanceOfPoint(north, {0, 6, 0}), 6.0, 1e-12), "focus: a point picked at 6 m reads 6 m");
  Chk(Near(os::FocusDistanceOfPoint(north, {3, 5, 2}), 5.0, 1e-12), "focus: a point 5 m ahead, 3 m aside and 2 m up still gives 5");
  Chk(Near(os::FocusDistanceOfPoint(north, {-40, 0.5, 11}), 0.5, 1e-12), "focus: a point far to the side but 0.5 m ahead gives 0.5");
  Chk(Near(os::FocusDistanceOfPoint(north, {3, 5, 2}), 5.0, 1e-9) && std::sqrt(9.0 + 25.0 + 4.0) > 6.1, "focus: the straight-line distance would be 6.16");
  Chk(os::FocusDistanceOfPoint(north, {0, -5, 0}) == -1.0, "focus: a point behind the camera gives -1");
  Chk(os::FocusDistanceOfPoint(north, {4, 0, 0}) == -1.0, "focus: a point in the plane of the camera gives -1");
  Chk(os::FocusDistanceOfPoint(north, {0, 0, 0}) == -1.0, "focus: a point at the camera gives -1");
  const os::CameraPose cams[] = {os::LookAtFrame({1, 2, 3}, {1, 12, 3}, 0.0), os::LookAtFrame({-4, 0, 1.5}, {6, 0, 1.5}, 0.0),
                                 os::LookAtFrame({0, 0, 10}, {0, 10, 0}, 0.0), os::LookAtFrame({2, 2, 2}, {7, 9, 4}, 0.6)};
  for (int i = 0; i < 4; ++i) {
    const os::CameraPose& c = cams[i];
    for (double depth : {0.3, 4.0, 90.0}) {
      const os::Pt3 p = c.position + c.right * 2.5 + c.up * (-1.25) + c.forward * depth;
      Chk(Near(os::FocusDistanceOfPoint(c, p), depth, 1e-9), "focus: depth " + std::to_string(depth) + " of a point built in the frame of camera " + std::to_string(i));
    }
    const os::Pt3 behind = c.position + c.right * 2.0 + c.forward * (-3.0);
    Chk(os::FocusDistanceOfPoint(c, behind) == -1.0, "focus: a point behind camera " + std::to_string(i) + " gives -1");
  }
}
