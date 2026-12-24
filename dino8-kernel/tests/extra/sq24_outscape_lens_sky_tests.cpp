// SQ24 outscape: lens, exposure and sky tests for the Register rows D8-ENSCAPE-LENS-0005 (ghost images along the line through the frame centre), -0013 (effect sizes follow the
// image size), -0011 (effects off give the plain tone-mapped image), D8-ENSCAPE-EXPOSURE-0025 (automatic exposure of a night room), D8-ENSCAPE-CLOUDS-0004 (cloud altitude sets
// apparent size and parallax) and -0005 (cloud drift). Functions under test: dino8/kernel/outscape_sq24.h (LensGhostPositions, CloudDriftPosition, CloudLayerDirection,
// CloudAngularSeparation) and dino8/kernel/outscape_post.h (ApplyBloomToImage, ArtisticVignetteGain, ChromaticAberrationSource, ApplyLensStage), outscape_calc.h (LogAverageLuminance,
// AutoExposureScale) and outscape_sq21.h (RunGrade).
// Oracles: the cross product of the ghost offset with the source offset, the angle between two directions from the cosine of a triangle worked out by hand, the arctangent of a
// ground displacement over the layer height, the geometric mean computed in the test with its own loop, and the second moment of a Gaussian glow.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <string>
#include <vector>

#include "dino8/kernel/outscape_calc.h"
#include "dino8/kernel/outscape_post.h"
#include "dino8/kernel/outscape_sq21.h"
#include "dino8/kernel/outscape_sq24.h"
#include "test_registry.h"

namespace {

namespace os = dino8::kernel::outscape;
using os::Rgb3;

void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }
bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }
std::string S(double v) { char b[64]; std::snprintf(b, sizeof b, "%g", v); return b; }

}  // namespace

// LENS-0005. Clauses (frame 1920 x 1080, centre (960, 540), source (1500, 300), so the source offset is (540, -240)): the four default ghosts sit at the centre plus -1.2, -0.7, -0.3
// and 0.5 times the source offset: (312, 828), (582, 708), (798, 612), (1230, 420); every ghost is on the straight line through the centre and the source (cross product of its offset and the
// source offset below 1e-9) and the three with a negative factor are on the far side of the centre (negative dot product) while the one with 0.5 is on the source's side; the number of ghosts
// is the number of offsets (a list of two gives two, an empty list none); offsets that put a ghost outside the frame are still reported (offset 2 gives (2040, 60)); a source at the centre
// puts every ghost at the centre; a source on the horizontal or vertical centre line gives ghosts on that line; a source at the corner pixel (0, 0) is inside and gives ghosts at
// (2112, 1188) for offset -1.2; a source outside the frame (x or y below 0, x at or beyond the width, y at or beyond the height, or not a number) makes no ghosts; a frame without size makes none.
D8_EXTRA_TEST(Sq24OutscapeGhostsLieOnTheLineThroughTheFrameCentre) {
  const int w = 1920, h = 1080;
  const double sx = 1500.0, sy = 300.0, cx = 960.0, cy = 540.0;
  const std::vector<os::GhostPoint> g = os::LensGhostPositions(sx, sy, w, h, os::DefaultGhostOffsets());
  Chk(g.size() == 4, "four default ghosts");
  if (g.size() == 4) {
    const double ex[4] = {312.0, 582.0, 798.0, 1230.0}, ey[4] = {828.0, 708.0, 612.0, 420.0};
    for (int i = 0; i < 4; ++i) {
      Chk(Near(g[i].x, ex[i], 1e-9) && Near(g[i].y, ey[i], 1e-9), "ghost " + S(i) + " is at (" + S(ex[i]) + ", " + S(ey[i]) + ")");
      const double ox = g[i].x - cx, oy = g[i].y - cy;
      Chk(Near(ox * (sy - cy) - oy * (sx - cx), 0.0, 1e-9), "ghost " + S(i) + " is on the line through the centre and the source");
      const double dot = ox * (sx - cx) + oy * (sy - cy);
      Chk(i < 3 ? dot < 0.0 : dot > 0.0, "ghost " + S(i) + " is on the " + std::string(i < 3 ? "far" : "source") + " side of the centre");
    }
  }
  const std::vector<os::GhostPoint> two = os::LensGhostPositions(sx, sy, w, h, {-1.0, 0.25});
  Chk(two.size() == 2 && Near(two[0].x, 420.0, 1e-9) && Near(two[0].y, 780.0, 1e-9) && Near(two[1].x, 1095.0, 1e-9) && Near(two[1].y, 480.0, 1e-9), "two offsets give two ghosts: (420, 780) and (1095, 480)");
  Chk(os::LensGhostPositions(sx, sy, w, h, {}).empty(), "no offsets, no ghosts");
  const std::vector<os::GhostPoint> farGhost = os::LensGhostPositions(sx, sy, w, h, {2.0});
  Chk(farGhost.size() == 1 && Near(farGhost[0].x, 2040.0, 1e-9) && Near(farGhost[0].y, 60.0, 1e-9), "a ghost outside the frame is still reported: (2040, 60)");
  const std::vector<os::GhostPoint> mid = os::LensGhostPositions(cx, cy, w, h, os::DefaultGhostOffsets());
  bool atCentre = mid.size() == 4;
  for (const os::GhostPoint& p : mid) atCentre = atCentre && Near(p.x, cx, 1e-12) && Near(p.y, cy, 1e-12);
  Chk(atCentre, "a source at the centre puts every ghost at the centre");
  const std::vector<os::GhostPoint> hor = os::LensGhostPositions(1500.0, 540.0, w, h, os::DefaultGhostOffsets()), ver = os::LensGhostPositions(960.0, 100.0, w, h, os::DefaultGhostOffsets());
  bool onLines = hor.size() == 4 && ver.size() == 4;
  for (const os::GhostPoint& p : hor) onLines = onLines && Near(p.y, 540.0, 1e-12);
  for (const os::GhostPoint& p : ver) onLines = onLines && Near(p.x, 960.0, 1e-12);
  Chk(onLines, "a source on the horizontal or vertical centre line gives ghosts on that line");
  const std::vector<os::GhostPoint> corner = os::LensGhostPositions(0.0, 0.0, w, h, {-1.2});
  Chk(corner.size() == 1 && Near(corner[0].x, 2112.0, 1e-9) && Near(corner[0].y, 1188.0, 1e-9), "a source at the corner pixel (0, 0) is inside the frame");
  Chk(os::LensGhostPositions(-1.0, 100.0, w, h, {-1.0}).empty() && os::LensGhostPositions(100.0, -0.5, w, h, {-1.0}).empty(), "a source left of or above the frame makes no ghosts");
  Chk(os::LensGhostPositions(1920.0, 100.0, w, h, {-1.0}).empty() && os::LensGhostPositions(100.0, 1080.0, w, h, {-1.0}).empty(), "a source at or beyond the width or height makes no ghosts");
  Chk(!os::LensGhostPositions(1919.0, 1079.0, w, h, {-1.0}).empty(), "a source just inside the last pixel makes ghosts");
  Chk(os::LensGhostPositions(std::nan(""), 100.0, w, h, {-1.0}).empty() && os::LensGhostPositions(100.0, std::nan(""), w, h, {-1.0}).empty(), "a source that is not a number makes no ghosts");
  Chk(os::LensGhostPositions(10.0, 10.0, 0, 0, {-1.0}).empty() && os::LensGhostPositions(0.0, 0.0, 0, 10, {-1.0}).empty() && os::LensGhostPositions(0.0, 0.0, 10, 0, {-1.0}).empty(), "a frame without size makes no ghosts");
  // negative control: a point moved off the line is not collinear
  const double offLine = (g[1].x - cx) * (sy - cy) - (g[1].y + 5.0 - cy) * (sx - cx);
  Chk(std::fabs(offLine) > 1000.0, "a point 5 pixels off the line fails the collinearity test");
}

// CLOUDS-0004. Clauses (a layer of clouds `altitude` above the camera; the camera directly below the layer origin): the angle between the directions to two cloud points 1000 apart
// (x = -500 and 500 on the line y = 0) is acos((H^2 - 250000) / (H^2 + 250000)) from the triangle with the sides H and 500: 0.9272952 rad at H = 1000 (cosine 0.6), 0.4899573 at 2000
// (cosine 0.88235) and 0.2487100 at 4000 (cosine 0.96923); it falls as the altitude rises (strictly, over 8 altitudes from 500 to 20000) and at 4000 is close to half of its value at 2000
// (ratio 0.5076 within 0.002); the parallax, the angle between the directions to the cloud point straight above the camera before and after the camera moves 100 sideways, is
// acos(H / hypot(H, 100)): 0.0996687 at 1000, 0.0499584 at 2000, 0.0249948 at 4000, falling as the altitude rises, so a lower layer shifts more; the same moves 100 along y give the same
// angle; a horizontal offset of 3000 at H = 1000 is atan 3 = 1.2490458 away from the zenith; the direction vectors have length 1 and point up; an altitude that is 0, negative or not a
// number or infinite gives the zero vector and the angle 0 (an altitude of 0.5 is above the camera: points 1 apart there are pi / 2 apart); points 10000 apart at 1000 are 2 atan 5 =
// 2.7468 rad apart and points 2e7 apart pi - 2 atan(1e-4); a camera at (100, -50) sees the point (300, 200) at the angle 0.1051546 from where the origin camera sees it, and two points seen
// from a camera at (100, 0) are 0.4769130 apart (worked from the vectors); identical points never give a not-a-number angle (400 pseudo-random pairs).
D8_EXTRA_TEST(Sq24OutscapeCloudAltitudeSetsAngularSizeAndParallax) {
  auto sizeRef = [](double H) { return std::acos((H * H - 250000.0) / (H * H + 250000.0)); };
  const double hs[3] = {1000.0, 2000.0, 4000.0}, want[3] = {0.9272952180016122, 0.4899573262537283, 0.2487099890925000};
  for (int i = 0; i < 3; ++i) {
    const double a = os::CloudAngularSeparation(-500.0, 0.0, 500.0, 0.0, hs[i]);
    Chk(Near(a, want[i], 1e-9) && Near(a, sizeRef(hs[i]), 1e-12), "angular size of 1000 of cloud at altitude " + S(hs[i]) + " is " + S(want[i]));
  }
  double prev = 10.0;
  bool falls = true;
  for (double H : {500.0, 1000.0, 2000.0, 3000.0, 5000.0, 8000.0, 12000.0, 20000.0}) {
    const double a = os::CloudAngularSeparation(-500.0, 0.0, 500.0, 0.0, H);
    falls = falls && a < prev && Near(a, sizeRef(H), 1e-12);
    prev = a;
  }
  Chk(falls, "the apparent size falls as the altitude rises");
  Chk(Near(os::CloudAngularSeparation(-500.0, 0.0, 500.0, 0.0, 4000.0) / os::CloudAngularSeparation(-500.0, 0.0, 500.0, 0.0, 2000.0), 0.5076, 0.002), "doubling the altitude nearly halves the size");
  const double par[3] = {0.09966865249116204, 0.049958395721942765, 0.02499479361892016};
  double prevP = 10.0;
  bool parFalls = true;
  for (int i = 0; i < 3; ++i) {
    const double p = os::CloudAngularSeparation(0.0, 0.0, 0.0, 0.0, hs[i], 0.0, 0.0);  // control: no camera move
    Chk(p == 0.0, "no camera move, no shift at altitude " + S(hs[i]));
    // the same cloud point straight above the camera; the camera moves 100 along x
    const os::Pt3 d0 = os::CloudLayerDirection(0.0, 0.0, hs[i]), d1 = os::CloudLayerDirection(0.0, 0.0, hs[i], 100.0, 0.0), d2 = os::CloudLayerDirection(0.0, 0.0, hs[i], 0.0, 100.0);
    const double ang1 = std::acos(std::min(1.0, d0.x * d1.x + d0.y * d1.y + d0.z * d1.z)), ang2 = std::acos(std::min(1.0, d0.x * d2.x + d0.y * d2.y + d0.z * d2.z));
    Chk(Near(ang1, par[i], 1e-9) && Near(ang1, std::acos(hs[i] / std::hypot(hs[i], 100.0)), 1e-12), "parallax of a 100 camera move at altitude " + S(hs[i]));
    Chk(Near(ang2, ang1, 1e-12), "the same move along y gives the same parallax at altitude " + S(hs[i]));
    const double viaFn = os::CloudAngularSeparation(0.0, 0.0, 0.0, 0.0, hs[i], 0.0, 0.0) + os::CloudAngularSeparation(100.0, 0.0, 0.0, 0.0, hs[i]);
    Chk(Near(viaFn, ang1, 1e-9), "the separation of the cloud point from the point that was above the moved camera is the same angle (altitude " + S(hs[i]) + ")");
    parFalls = parFalls && ang1 < prevP;
    prevP = ang1;
  }
  Chk(parFalls, "a lower layer shifts more than a higher one");
  Chk(Near(os::CloudAngularSeparation(0.0, 0.0, 3000.0, 0.0, 1000.0), 1.2490457723982544, 1e-9), "an offset of 3000 at altitude 1000 is atan 3 from the zenith");
  // the camera moves in both axes: one cloud point (300, 200) at altitude 1000 seen from the origin and from the camera at (100, -50): the vectors (300, 200, 1000) and (200, 250, 1000),
  // cos = (60000 + 50000 + 1000000) / (sqrt 1130000 sqrt 1102500), angle 0.1051546 (worked by hand); two points (300, 0) and (0, 400) seen from the camera at (100, 0): the vectors
  // (200, 0, 1000) and (-100, 400, 1000), cos = (-20000 + 1000000) / (sqrt 1040000 sqrt 1170000), angle 0.4769130
  {
    const os::Pt3 d0 = os::CloudLayerDirection(300.0, 200.0, 1000.0), d1 = os::CloudLayerDirection(300.0, 200.0, 1000.0, 100.0, -50.0);
    Chk(Near(d0.x, 300.0 / std::sqrt(1130000.0), 1e-12) && Near(d0.y, 200.0 / std::sqrt(1130000.0), 1e-12) && Near(d1.x, 200.0 / std::sqrt(1102500.0), 1e-12) && Near(d1.y, 250.0 / std::sqrt(1102500.0), 1e-12) && Near(d1.z, 1000.0 / 1050.0, 1e-12), "the direction vectors from a camera at (100, -50) are (200, 250, 1000) / norm");
    Chk(Near(std::acos(std::min(1.0, d0.x * d1.x + d0.y * d1.y + d0.z * d1.z)), 0.10515461046629924, 1e-12), "a camera move in x and y: the angle between the two views of one cloud point is 0.1051546");
    Chk(Near(os::CloudAngularSeparation(300.0, 0.0, 0.0, 400.0, 1000.0, 100.0, 0.0), 0.4769129874384718, 1e-12), "the separation of two points seen from a camera at (100, 0) is 0.4769130");
    Chk(Near(os::CloudAngularSeparation(300.0, 0.0, 0.0, 400.0, 1000.0, 100.0, 0.0), os::CloudAngularSeparation(200.0, 0.0, -100.0, 400.0, 1000.0), 1e-12), "moving the camera equals moving both points the other way");
  }
  // wide angles: points 10000 apart at altitude 1000 are 2 atan 5 = 2.7468 rad apart (cosine -24/26), more than a right angle
  Chk(Near(os::CloudAngularSeparation(-5000.0, 0.0, 5000.0, 0.0, 1000.0), 2.0 * std::atan(5.0), 1e-12) && Near(os::CloudAngularSeparation(-5000.0, 0.0, 5000.0, 0.0, 1000.0), 2.7468015338900327, 1e-12), "two points 10000 apart at altitude 1000 are 2.7468 rad apart, more than a right angle");
  Chk(Near(os::CloudAngularSeparation(-1e7, 0.0, 1e7, 0.0, 1000.0), 3.14159265358979323846 - 2.0 * std::atan(1e-4), 1e-9), "points 2e7 apart are pi - 2 atan(1e-4) apart, nearly opposite horizons");
  // small altitudes still count as above the camera: points 1 apart at altitude 0.5 are a right angle apart (cosine (0.25 - 0.25) / (0.25 + 0.25) = 0); an infinite altitude is no altitude
  Chk(Near(os::CloudAngularSeparation(-0.5, 0.0, 0.5, 0.0, 0.5), 1.5707963267948966, 1e-12) && os::CloudLayerDirection(1.0, 1.0, 0.5).z > 0.0, "an altitude of 0.5 is above the camera");
  Chk(os::CloudLayerDirection(1.0, 1.0, std::numeric_limits<double>::infinity()).z == 0.0 && os::CloudAngularSeparation(-500.0, 0.0, 500.0, 0.0, std::numeric_limits<double>::infinity()) == 0.0, "an infinite altitude gives the zero vector and the angle 0");
  // identical points never give a not-a-number angle (the cosine of a unit vector with itself may round just above 1)
  {
    bool finite = true;
    unsigned seed = 12345u;
    for (int i = 0; i < 400; ++i) {
      seed = seed * 1664525u + 1013904223u;
      const double x = ((seed >> 8) % 20000) / 7.0 - 1400.0;
      seed = seed * 1664525u + 1013904223u;
      const double y = ((seed >> 8) % 20000) / 3.0 - 3000.0;
      seed = seed * 1664525u + 1013904223u;
      const double h = 100.0 + ((seed >> 8) % 90000) / 11.0;
      const double a = os::CloudAngularSeparation(x, y, x, y, h);
      finite = finite && std::isfinite(a) && a >= 0.0 && a < 1e-6;
    }
    Chk(finite, "400 pseudo-random identical point pairs all give an angle below 1e-6, never not-a-number");
  }
  const os::Pt3 u = os::CloudLayerDirection(300.0, -400.0, 1200.0);
  Chk(Near(u.x * u.x + u.y * u.y + u.z * u.z, 1.0, 1e-12) && u.z > 0.0 && Near(u.x, 300.0 / 1300.0, 1e-12) && Near(u.y, -400.0 / 1300.0, 1e-12) && Near(u.z, 1200.0 / 1300.0, 1e-12), "the direction to (300, -400) at altitude 1200 is (300, -400, 1200) / 1300");
  const os::Pt3 z0 = os::CloudLayerDirection(1.0, 1.0, 0.0), z1 = os::CloudLayerDirection(1.0, 1.0, -5.0), z2 = os::CloudLayerDirection(1.0, 1.0, std::nan(""));
  Chk(z0.x == 0.0 && z0.y == 0.0 && z0.z == 0.0 && z1.z == 0.0 && z2.z == 0.0, "an altitude of 0, below 0 or not a number gives the zero vector");
  Chk(os::CloudAngularSeparation(-500.0, 0.0, 500.0, 0.0, 0.0) == 0.0 && os::CloudAngularSeparation(-500.0, 0.0, 500.0, 0.0, -10.0) == 0.0, "and the angle 0");
}

// CLOUDS-0005. Clauses (position after t seconds of drift at speed v toward the direction d, counter-clockwise from +x, from the point (100, -50)): speed 10, 3 s: direction 0 gives (130, -50),
// 90 gives (100, -20), 180 gives (70, -50), 270 gives (100, -80), -90 gives (100, -80) too, 45 gives (100 + 30 cos 45, -50 + 30 sin 45) = (121.2132, -28.7868); the distance covered is v t for
// any direction (checked at 7 directions); doubling the speed doubles the displacement; a speed of 0 or a time of 0 leaves the point where it is; a negative speed drifts the other way; between
// two frames of a 24 frames per second clip a feature straight over the camera under a layer at altitude 1000 moves 1000 tan 0.05 = 50.0417 m when the speed is 24 times that per second,
// the angle between its directions at the two frames is then exactly 0.05 rad; after a second frame the angle moved is
// atan(2 x 50.0417 / 1000) - atan(50.0417 / 1000), smaller than 0.05 because the feature has moved toward the horizon (the drift is steady on the ground, not in the angle); a feature that drifts
// at the same speed in a layer twice as high moves by about half that angle.
D8_EXTRA_TEST(Sq24OutscapeCloudsDriftBySpeedAndDirection) {
  const double tol = 1e-9;
  const double ex[6] = {130.0, 100.0, 70.0, 100.0, 100.0, 121.21320343559643}, ey[6] = {-50.0, -20.0, -50.0, -80.0, -80.0, -28.786796564403577};
  const double dirs[6] = {0.0, 90.0, 180.0, 270.0, -90.0, 45.0};
  for (int i = 0; i < 6; ++i) {
    const os::GhostPoint p = os::CloudDriftPosition(100.0, -50.0, 10.0, dirs[i], 3.0);
    Chk(Near(p.x, ex[i], tol) && Near(p.y, ey[i], tol), "direction " + S(dirs[i]) + " after 3 s at speed 10");
  }
  bool dist = true;
  for (double d : {0.0, 17.0, 45.0, 90.0, 133.0, 200.0, 301.0}) {
    const os::GhostPoint p = os::CloudDriftPosition(100.0, -50.0, 10.0, d, 3.0);
    dist = dist && Near(std::hypot(p.x - 100.0, p.y + 50.0), 30.0, 1e-9);
  }
  Chk(dist, "the distance covered is speed times time in every direction");
  const os::GhostPoint d20 = os::CloudDriftPosition(100.0, -50.0, 20.0, 90.0, 3.0);
  Chk(Near(d20.x, 100.0, tol) && Near(d20.y, 10.0, tol), "doubling the speed doubles the displacement");
  const os::GhostPoint s0 = os::CloudDriftPosition(100.0, -50.0, 0.0, 90.0, 3.0), t0 = os::CloudDriftPosition(100.0, -50.0, 10.0, 90.0, 0.0);
  Chk(s0.x == 100.0 && s0.y == -50.0 && t0.x == 100.0 && t0.y == -50.0, "a speed of 0 or a time of 0 leaves the cloud where it is");
  const os::GhostPoint neg = os::CloudDriftPosition(100.0, -50.0, -10.0, 0.0, 3.0);
  Chk(Near(neg.x, 70.0, tol) && Near(neg.y, -50.0, tol), "a negative speed drifts the other way");
  const double H = 1000.0, step = 1000.0 * std::tan(0.05), fps = 24.0;
  const double speed = step * fps;
  const os::GhostPoint f0 = os::CloudDriftPosition(0.0, 0.0, speed, 0.0, 0.0 / fps), f1 = os::CloudDriftPosition(0.0, 0.0, speed, 0.0, 1.0 / fps), f2 = os::CloudDriftPosition(0.0, 0.0, speed, 0.0, 2.0 / fps);
  Chk(Near(f1.x, 50.04170837553879, 1e-6) && Near(f2.x, 100.08341675107758, 1e-6) && f1.y == 0.0 && f0.x == 0.0, "frame 1 is 50.0417 m along, frame 2 is 100.0834 m");
  Chk(Near(os::CloudAngularSeparation(f0.x, f0.y, f1.x, f1.y, H), 0.05, 1e-12), "between frames 0 and 1 the feature moved 0.05 rad on the sky");
  const double second = os::CloudAngularSeparation(f1.x, f1.y, f2.x, f2.y, H);
  Chk(Near(second, std::atan(100.08341675107758 / H) - std::atan(50.04170837553879 / H), 1e-9) && second < 0.05, "between frames 1 and 2 it moved atan(0.10008) - atan(0.05004) rad, less than 0.05");
  const os::GhostPoint hi = os::CloudDriftPosition(0.0, 0.0, speed, 0.0, 1.0 / fps);
  const double angHigh = os::CloudAngularSeparation(0.0, 0.0, hi.x, hi.y, 2.0 * H);
  Chk(Near(angHigh, std::atan(50.04170837553879 / 2000.0), 1e-12) && angHigh < 0.0251 && angHigh > 0.0249, "a layer twice as high moves the feature by about half the angle");
}

namespace {
// Luminance (cd/m2) of a room: a list of (fraction of the image, value) groups laid out in order.
std::vector<double> RoomLuminance(const std::vector<std::pair<double, double>>& groups, int n) {
  std::vector<double> l;
  for (const auto& g : groups) l.insert(l.end(), static_cast<size_t>(std::lround(g.first * n)), g.second);
  return l;
}
double OwnGeoMean(const std::vector<double>& l) {
  double s = 0.0;
  for (double v : l) s += std::log(v);
  return std::exp(s / l.size());
}
// Display value of a scene luminance l after the scale: Reinhard x / (1 + x), then the sRGB transfer curve of IEC 61966-2-1, worked here.
double DisplayValue(double l, double scale) {
  const double x = l * scale, t = x / (1.0 + x);
  return t <= 0.0031308 ? 12.92 * t : 1.055 * std::pow(t, 1.0 / 2.4) - 0.055;
}
double MeanDisplay(const std::vector<double>& l, double scale) {
  double s = 0.0;
  for (double v : l) s += DisplayValue(v, scale);
  return s / l.size();
}
}  // namespace

// EXPOSURE-0025. Clauses (3072 pixel rooms in cd/m2: the daylit room 45 percent wall 120, 30 percent floor 80, 8 percent window 6000, 17 percent shaded corner 30; the same room at midnight lit
// by lamps only: 60 percent wall 0.25, 5 percent lamp pools 40, 1 percent lamp shades 3000, 34 percent dark corner 0.05): the automatic scale is the key 0.18 over the geometric mean luminance
// of the room (computed here with a plain loop) within 0.2 percent for each room, so the scaled geometric mean is 0.18 in both; with that scale the mean display value (Reinhard then the sRGB
// curve) is 0.4223 by day and 0.4132 at night by an independent worked sum, differing by less than 0.1 (0.009); with the scale of the daylit room kept the night room would show a mean of 0.0262,
// 0.396 below the day (the exposure really is automatic: it differs between the rooms by more than a factor of 500); a darker room gets a larger scale (monotone over 6 means); a scene whose
// log average is not positive keeps the scale 1.
D8_EXTRA_TEST(Sq24OutscapeAutoExposureBringsANightRoomToDaylitBrightness) {
  const int n = 3072;
  const std::vector<double> day = RoomLuminance({{0.45, 120.0}, {0.30, 80.0}, {0.08, 6000.0}, {0.17, 30.0}}, n);
  const std::vector<double> night = RoomLuminance({{0.60, 0.25}, {0.05, 40.0}, {0.01, 3000.0}, {0.34, 0.05}}, n);
  Chk(day.size() == static_cast<size_t>(n) && night.size() == static_cast<size_t>(n), "both rooms have 3072 pixels");
  const double sDay = os::AutoExposureScale(os::LogAverageLuminance(day)), sNight = os::AutoExposureScale(os::LogAverageLuminance(night));
  Chk(Near(sDay, 0.18 / OwnGeoMean(day), 0.002 * sDay), "the daylit room's scale is 0.18 over its geometric mean");
  Chk(Near(sNight, 0.18 / OwnGeoMean(night), 0.002 * sNight), "the night room's scale is 0.18 over its geometric mean");
  Chk(Near(OwnGeoMean(day) * sDay, 0.18, 0.001) && Near(OwnGeoMean(night) * sNight, 0.18, 0.001), "the scaled geometric mean is the key 0.18 in both rooms");
  const double mDay = MeanDisplay(day, sDay), mNight = MeanDisplay(night, sNight);
  Chk(Near(mDay, 0.4223, 0.003), "the daylit room's mean display value is about 0.4223 (got " + S(mDay) + ")");
  Chk(Near(mNight, 0.4132, 0.003), "the night room's mean display value is about 0.4132 (got " + S(mNight) + ")");
  Chk(std::fabs(mDay - mNight) < 0.1, "the two rooms differ by less than 0.1 in mean display value");
  const double mFixed = MeanDisplay(night, sDay);
  Chk(Near(mFixed, 0.0262, 0.003) && mDay - mFixed > 0.3, "negative control: with the day's exposure the night room is far darker (mean " + S(mFixed) + ")");
  Chk(sNight / sDay > 500.0, "the night room needs more than 500 times the day's scale");
  double prev = 0.0;
  bool monotone = true;
  for (double avg : {200.0, 20.0, 2.0, 0.2, 0.02, 0.002}) {
    const double s = os::AutoExposureScale(os::LogAverageLuminance(std::vector<double>(16, avg)));
    // the scaled average is the key 0.18 up to the small offset of 1e-4 that keeps the logarithm of a black pixel finite: 0.18 avg / (avg + 1e-4) <= s avg <= 0.18
    monotone = monotone && s > prev && s * avg <= 0.18 * (1.0 + 1e-12) && s * avg >= 0.18 * avg / (avg + 1.0001e-4);
    prev = s;
  }
  Chk(monotone, "the darker the room the larger the scale, and the scaled average is 0.18");
  Chk(os::AutoExposureScale(0.0) == 1.0 && os::AutoExposureScale(-3.0) == 1.0, "a log average that is not positive keeps the scale 1");
}

// LENS-0013. Clauses (bloom: an impulse of 101 in a dark square image, threshold 1, intensity 1, radius fraction 0.1 of the height): the glow added around it has the standard deviation
// 0.1 n / 3 along x for the image heights n = 31, 93 and 155 (that is 1.033, 3.1 and 5.167 pixels, each within 3 percent) with the total energy 100 kept, so the glow measured in image heights
// is the same at every size (sigma / n between 0.0323 and 0.0344) while a fixed 1 pixel radius would not be; vignette: the gain at the pixel (3 i + 1, 3 j + 1) of a 24 x 18 frame equals that
// at (i, j) of an 8 x 6 frame for every pixel (1e-12) while the corner pixels (0, 0) differ by more than 1e-3; chromatic aberration: the position the red channel is read from, measured in frame
// widths, is the same at corresponding pixels of the two frames (1e-12), so the shift in pixels is 3 times as large on the large frame; the whole lens stage (bloom 0.5 above 0.8 with radius
// fraction 0.1, aberration 0.05, vignette 0.5) on a smooth scene rendered at 30 x 20 and 90 x 60 gives the same image after the large one is averaged 3 x 3: the glow of the small image
// and the averaged glow of the large one differ by less than 10 percent of the glow in the sum of absolute differences, whereas a bloom radius kept at the small image's pixel count on the
// large image differs by more than 20 percent and by more than 2.5 times the first; vignette and aberration alone agree within 5 percent and the effect is more than 3 times that;
// the bloom radius follows the height, not the width (an impulse in a 93 x 31 and in a 31 x 93 frame has the glow sigma 0.1 h / 3 = 1.033 and 3.1 pixels along x and along y, each within 3 percent);
// the vignette gain is 1 - s (dx^2 + dy^2) / 2 with dx and dy in half widths and half heights (0.48898 at the corner pixel of an 8 x 6 frame at s = 0.7, 0.4663 at the corner of 9 x 7, 1 at the
// middle of the odd frame, 1 at strength 0, a strength above 1 counts as 1, below 0 or not a number as 0, a frame without size gives 1); the aberration applied to a linear ramp (which a bilinear sample reproduces) reads red from c + (p - c) / 1.05 and blue from c + (p - c) / 0.95 at
// 30 and at 90 pixels width, green untouched, also along y on a tilted plane (red = x + 100 y, blue = x - 50 y at 24 and 48 pixels width, every pixel including the edges, held at the edge value beyond the first and last centre); the aberration strength is limited to -0.2 .. 0.2 and a strength that is not
// a number counts as 0; a bloom radius of 0 adds the glow in place (v + 0.5 (v - 1) above the threshold 1).
D8_EXTRA_TEST(Sq24OutscapeLensEffectSizesFollowTheImageSize) {
  // bloom size on impulse images
  double sig[3] = {0, 0, 0};
  int k = 0;
  for (int n : {31, 93, 155}) {
    std::vector<os::Rgb3> img(static_cast<size_t>(n) * n, Rgb3{0.0, 0.0, 0.0});
    const int c = n / 2;
    img[static_cast<size_t>(c) * n + c] = {101.0, 101.0, 101.0};
    std::vector<os::Rgb3> out = img;
    os::ApplyBloomToImage(&out, n, n, 1.0, 1.0, 0.1);
    double total = 0.0, m2 = 0.0;
    for (int y = 0; y < n; ++y)
      for (int x = 0; x < n; ++x) {
        const double glow = out[static_cast<size_t>(y) * n + x].g - img[static_cast<size_t>(y) * n + x].g;
        total += glow;
        m2 += glow * (x - c) * (x - c);
      }
    const double sigma = std::sqrt(m2 / total);
    sig[k++] = sigma;
    Chk(Near(total, 100.0, 1e-9), "the glow energy is 100 at height " + S(n));
    Chk(Near(sigma, 0.1 * n / 3.0, 0.03 * 0.1 * n / 3.0), "the glow sigma is 0.1 n / 3 = " + S(0.1 * n / 3.0) + " at height " + S(n) + " (got " + S(sigma) + ")");
    Chk(sigma / n > 0.0323 && sigma / n < 0.0344, "sigma over height is the same at height " + S(n));
  }
  Chk(sig[2] / sig[0] > 4.8 && sig[2] / sig[0] < 5.2 && sig[1] / sig[0] > 2.9 && sig[1] / sig[0] < 3.1, "the glow of the 155 pixel image is 5 times that of the 31 pixel one and the 93 pixel one 3 times");
  // vignette gain at corresponding pixels
  bool vig = true;
  for (int j = 0; j < 6; ++j)
    for (int i = 0; i < 8; ++i) vig = vig && Near(os::ArtisticVignetteGain(i, j, 8, 6, 0.7), os::ArtisticVignetteGain(3 * i + 1, 3 * j + 1, 24, 18, 0.7), 1e-12);
  Chk(vig, "the vignette gain follows the position in the frame");
  Chk(std::fabs(os::ArtisticVignetteGain(0, 0, 8, 6, 0.7) - os::ArtisticVignetteGain(0, 0, 24, 18, 0.7)) > 1e-3, "negative control: the corner pixel of the big frame is not the corner pixel of the small one");
  // aberration read position, in frame widths
  bool ab = true;
  for (int j = 0; j < 6; ++j)
    for (int i = 0; i < 8; ++i) {
      const os::ChromaSource s = os::ChromaticAberrationSource(i, j, 8, 6, 0.1), b = os::ChromaticAberrationSource(3 * i + 1, 3 * j + 1, 24, 18, 0.1);
      ab = ab && Near(s.rx / 8.0, b.rx / 24.0, 1e-12) && Near(s.ry / 6.0, b.ry / 18.0, 1e-12) && Near(s.bx / 8.0, b.bx / 24.0, 1e-12) && Near(s.by / 6.0, b.by / 18.0, 1e-12);
      ab = ab && Near(3.0 * (s.rx - (i + 0.5)), b.rx - (3 * i + 1 + 0.5), 1e-9);
    }
  Chk(ab, "the aberration read position follows the position in the frame and its shift in pixels is 3 times as large");
  // the bloom radius follows the HEIGHT: an impulse in a 93 x 31 frame (wide) and in a 31 x 93 frame (tall) has the glow sigma 0.1 h / 3 along x (1.033 and 3.1 pixels), not 0.1 w / 3
  for (int shape = 0; shape < 2; ++shape) {
    const int gw = shape == 0 ? 93 : 31, gh = shape == 0 ? 31 : 93;
    std::vector<os::Rgb3> img(static_cast<size_t>(gw) * gh, Rgb3{0.0, 0.0, 0.0});
    const int cxp = gw / 2, cyp = gh / 2;
    img[static_cast<size_t>(cyp) * gw + cxp] = {101.0, 101.0, 101.0};
    std::vector<os::Rgb3> out = img;
    os::ApplyBloomToImage(&out, gw, gh, 1.0, 1.0, 0.1);
    double tot = 0.0, m2x = 0.0, m2y = 0.0;
    for (int y = 0; y < gh; ++y)
      for (int x = 0; x < gw; ++x) {
        const double g = out[static_cast<size_t>(y) * gw + x].g - img[static_cast<size_t>(y) * gw + x].g;
        tot += g; m2x += g * (x - cxp) * (x - cxp); m2y += g * (y - cyp) * (y - cyp);
      }
    const double want = 0.1 * gh / 3.0;
    Chk(Near(tot, 100.0, 1e-9) && Near(std::sqrt(m2x / tot), want, 0.03 * want) && Near(std::sqrt(m2y / tot), want, 0.03 * want), std::string("in a ") + S(gw) + " x " + S(gh) + " frame the glow sigma is 0.1 h / 3 = " + S(want) + " in x and in y (got " + S(std::sqrt(m2x / tot)) + ", " + S(std::sqrt(m2y / tot)) + ")");
  }
  // absolute vignette gain 1 - s (dx^2 + dy^2) / 2 with dx, dy in half widths and half heights of the frame: pixel (0, 0) of an 8 x 6 frame at s = 0.7 has dx = -0.875, dy = -5/6:
  // 1 - 0.35 (0.765625 + 0.694444) = 0.488986; pixel (4, 3) of a 9 x 7 frame is the middle (gain 1) and pixel (0, 0) of it dx = dy = -8/9, -6/7: 1 - 0.35 (0.790123 + 0.734694) = 0.466314 at s 0.7
  Chk(Near(os::ArtisticVignetteGain(0, 0, 8, 6, 0.7), 1.0 - 0.35 * (0.765625 + 25.0 / 36.0), 1e-12) && Near(os::ArtisticVignetteGain(0, 0, 8, 6, 0.7), 0.4889757, 1e-6), "vignette gain at the corner pixel of an 8 x 6 frame at strength 0.7 is 0.48898");
  Chk(Near(os::ArtisticVignetteGain(4, 3, 9, 7, 0.7), 1.0, 1e-12) && Near(os::ArtisticVignetteGain(0, 0, 9, 7, 0.7), 1.0 - 0.35 * (64.0 / 81.0 + 36.0 / 49.0), 1e-12) && Near(os::ArtisticVignetteGain(0, 0, 9, 7, 0.7), 0.4663, 1e-4), "vignette gain at the middle of a 9 x 7 frame is 1, at its corner pixel 0.4663");
  Chk(os::ArtisticVignetteGain(0, 0, 8, 6, 0.0) == 1.0 && os::ArtisticVignetteGain(7, 5, 8, 6, 1.0) < 0.6 && os::ArtisticVignetteGain(0, 0, 8, 6, 0.7) < os::ArtisticVignetteGain(1, 1, 8, 6, 0.7), "negative control: strength 0 gives gain 1 and the gain falls toward the corner");
  Chk(os::ArtisticVignetteGain(0, 0, 0, 5, 0.7) == 1.0 && os::ArtisticVignetteGain(0, 0, 5, 0, 0.7) == 1.0 && os::ArtisticVignetteGain(0, 0, 8, 6, 2.0) == os::ArtisticVignetteGain(0, 0, 8, 6, 1.0) && Near(os::ArtisticVignetteGain(0, 0, 8, 6, 2.0), 1.0 - 0.5 * (0.765625 + 25.0 / 36.0), 1e-12) && os::ArtisticVignetteGain(0, 0, 8, 6, -1.0) == 1.0 && os::ArtisticVignetteGain(0, 0, 8, 6, std::nan("")) == 1.0, "a frame without size, a strength above 1 (counts as 1), below 0 (counts as 0) or not a number (counts as 0) are handled");
  // the aberration applied to a ramp: a bilinear sample of a linear ramp reproduces the coordinate, so red at a pixel is c + (p - c) / (1 + a) and blue c + (p - c) / (1 - a), at both sizes
  for (int wgt : {30, 90}) {
    const int hgt = wgt * 2 / 3;
    std::vector<Rgb3> ramp(static_cast<size_t>(wgt) * hgt);
    for (int y = 0; y < hgt; ++y)
      for (int x = 0; x < wgt; ++x) ramp[static_cast<size_t>(y) * wgt + x] = {x + 0.5, 7.0, x + 0.5};
    const std::vector<Rgb3> ab = os::ApplyChromaticAberration(ramp, wgt, hgt, 0.05);
    bool ok = true;
    const double c0 = 0.5 * wgt;
    for (int x = wgt / 4; x < wgt - wgt / 4; ++x) {
      const Rgb3& q = ab[static_cast<size_t>(hgt / 2) * wgt + x];
      ok = ok && Near(q.r, c0 + (x + 0.5 - c0) / 1.05, 1e-9) && Near(q.b, c0 + (x + 0.5 - c0) / 0.95, 1e-9) && q.g == 7.0;
    }
    Chk(ok, "on a ramp of " + S(wgt) + " pixels width red reads from c + (p - c) / 1.05 and blue from c + (p - c) / 0.95, green stays");
  }
  // the aberration along y and on a tilted plane: red = (x + 1/2) + 100 (y + 1/2) and blue = (x + 1/2) - 50 (y + 1/2) are linear, so a bilinear sample reproduces them at the read positions of
  // ChromaticAberrationSource (red from c + (p - c) / 1.05, blue from c + (p - c) / 0.95, both axes); checked inside the frame at 24 x 16 and 48 x 32
  for (int wgt : {24, 48}) {
    const int hgt = wgt * 2 / 3;
    std::vector<Rgb3> plane(static_cast<size_t>(wgt) * hgt);
    for (int y = 0; y < hgt; ++y)
      for (int x = 0; x < wgt; ++x) plane[static_cast<size_t>(y) * wgt + x] = {(x + 0.5) + 100.0 * (y + 0.5), 3.0, (x + 0.5) - 50.0 * (y + 0.5)};
    const std::vector<Rgb3> ab = os::ApplyChromaticAberration(plane, wgt, hgt, 0.05);
    bool ok = true;
    const double cxw = 0.5 * wgt, cyh = 0.5 * hgt;
    auto clampTo = [](double v, double lo, double hi) { return std::min(std::max(v, lo), hi); };
    // every pixel, edges and corners included: a read position beyond the first or last pixel centre is held at that centre (the edge value)
    for (int y = 0; y < hgt; ++y)
      for (int x = 0; x < wgt; ++x) {
        const Rgb3& q = ab[static_cast<size_t>(y) * wgt + x];
        const double rx = clampTo(cxw + (x + 0.5 - cxw) / 1.05, 0.5, wgt - 0.5), ry = clampTo(cyh + (y + 0.5 - cyh) / 1.05, 0.5, hgt - 0.5);
        const double bx = clampTo(cxw + (x + 0.5 - cxw) / 0.95, 0.5, wgt - 0.5), by = clampTo(cyh + (y + 0.5 - cyh) / 0.95, 0.5, hgt - 0.5);
        ok = ok && Near(q.r, rx + 100.0 * ry, 1e-8) && Near(q.b, bx - 50.0 * by, 1e-8) && q.g == 3.0;
      }
    Chk(ok, "on a tilted plane of " + S(wgt) + " pixels width every pixel (edges included) reads red and blue from the scaled positions along both axes, held at the edge value beyond it");
  }
  {  // a frame one pixel high: the y read position is held at the only row; a buffer that does not fit the frame is returned as it is
    std::vector<Rgb3> row(12);
    for (int x = 0; x < 12; ++x) row[x] = {x + 0.5, 1.0, 2.0 * (x + 0.5)};
    const std::vector<Rgb3> ab = os::ApplyChromaticAberration(row, 12, 1, 0.05);
    bool ok = ab.size() == 12;
    for (int x = 0; x < 12 && ok; ++x) {
      const double rx = std::min(std::max(6.0 + (x + 0.5 - 6.0) / 1.05, 0.5), 11.5), bx = std::min(std::max(6.0 + (x + 0.5 - 6.0) / 0.95, 0.5), 11.5);
      ok = Near(ab[x].r, rx, 1e-9) && Near(ab[x].b, 2.0 * bx, 1e-9) && ab[x].g == 1.0;
    }
    Chk(ok, "a frame one pixel high reads red and blue along x (held at the edge value beyond the first and last centre)");
    const std::vector<Rgb3> mis = os::ApplyChromaticAberration(row, 12, 2, 0.05);
    bool same = mis.size() == 12;
    for (int x = 0; x < 12 && same; ++x) same = mis[x].r == row[x].r && mis[x].b == row[x].b;
    Chk(same, "a buffer that does not fit the frame is returned as it is");
  }
  {
    const os::ChromaSource hi = os::ChromaticAberrationSource(2, 1, 8, 6, 0.5), cap = os::ChromaticAberrationSource(2, 1, 8, 6, 0.2), lo = os::ChromaticAberrationSource(2, 1, 8, 6, -0.9), capLo = os::ChromaticAberrationSource(2, 1, 8, 6, -0.2), nan = os::ChromaticAberrationSource(2, 1, 8, 6, std::nan(""));
    Chk(hi.rx == cap.rx && hi.ry == cap.ry && hi.bx == cap.bx && hi.by == cap.by && lo.rx == capLo.rx && lo.by == capLo.by && Near(cap.rx, 4.0 + (2.5 - 4.0) / 1.2, 1e-12) && Near(capLo.rx, 4.0 + (2.5 - 4.0) / 0.8, 1e-12), "the aberration strength is limited to -0.2 .. 0.2");
    Chk(nan.rx == 2.5 && nan.ry == 1.5 && nan.bx == 2.5 && nan.by == 1.5, "a strength that is not a number counts as 0 (read position = pixel centre)");
  }
  {  // a bloom radius of 0 adds the glow in place: v + intensity (v - threshold) above the threshold, nothing below
    std::vector<Rgb3> im = {{3.0, 0.5, 1.0}, {0.2, 2.0, 5.0}};
    os::ApplyBloomToImage(&im, 2, 1, 1.0, 0.5, 0.0);
    Chk(Near(im[0].r, 4.0, 1e-12) && Near(im[0].g, 0.5, 1e-12) && Near(im[0].b, 1.0, 1e-12) && Near(im[1].r, 0.2, 1e-12) && Near(im[1].g, 2.5, 1e-12) && Near(im[1].b, 7.0, 1e-12), "a radius of 0 adds the glow in place: v + 0.5 (v - 1) above the threshold 1");
  }
  // whole stage on a smooth scene at two sizes
  auto scene = [](int w, int h) {
    std::vector<Rgb3> im(static_cast<size_t>(w) * h);
    for (int y = 0; y < h; ++y)
      for (int x = 0; x < w; ++x) {
        const double xn = (x + 0.5) / h, yn = (y + 0.5) / h;  // both in image heights
        const double blob = 30.0 * std::exp(-((xn - 0.7) * (xn - 0.7) + (yn - 0.4) * (yn - 0.4)) / (2.0 * 0.04 * 0.04));
        const double v = 0.3 + 0.2 * xn + blob;
        im[static_cast<size_t>(y) * w + x] = {v, 0.8 * v, 0.5 * v};
      }
    return im;
  };
  auto glow = [&](int w, int h, double fraction) {  // the bloom only: stage with bloom minus the image
    const std::vector<Rgb3> src = scene(w, h);
    os::LensEffects fx;
    fx.bloomIntensity = 0.5; fx.bloomThreshold = 0.8; fx.bloomRadiusFractionOfHeight = fraction;
    const std::vector<Rgb3> out = os::ApplyLensStage(src, w, h, fx, os::LensStageOps{});
    std::vector<double> g(src.size());
    for (size_t i = 0; i < g.size(); ++i) g[i] = out[i].r - src[i].r;
    return g;
  };
  auto boxAverage = [](const std::vector<double>& big, int w, int h) {
    std::vector<double> o(static_cast<size_t>(w / 3) * (h / 3), 0.0);
    for (int y = 0; y < h / 3; ++y)
      for (int x = 0; x < w / 3; ++x) {
        double s = 0.0;
        for (int dy = 0; dy < 3; ++dy)
          for (int dx = 0; dx < 3; ++dx) s += big[static_cast<size_t>(3 * y + dy) * w + 3 * x + dx];
        o[static_cast<size_t>(y) * (w / 3) + x] = s / 9.0;
      }
    return o;
  };
  auto relDiff = [](const std::vector<double>& a, const std::vector<double>& b) {
    double num = 0.0, den = 0.0;
    for (size_t i = 0; i < a.size(); ++i) { num += std::fabs(a[i] - b[i]); den += std::fabs(a[i]); }
    return num / den;
  };
  const std::vector<double> smallGlow = glow(30, 20, 0.1), big = boxAverage(glow(90, 60, 0.1), 90, 60), fixedPixels = boxAverage(glow(90, 60, 0.1 / 3.0), 90, 60);
  const double same = relDiff(smallGlow, big), fixedDiff = relDiff(smallGlow, fixedPixels);
  Chk(same < 0.10, "the glow of the small image and of the averaged large one agree to " + S(same));
  Chk(fixedDiff > 0.20 && fixedDiff > 2.5 * same, "negative control: a bloom radius kept at the small image's pixel count disagrees by " + S(fixedDiff) + " (same-fraction disagreement " + S(same) + ")");
  // the stage also keeps the vignette and aberration in step: no bloom, vignette 0.5 and aberration 0.05
  auto shaded = [&](int w, int h) {
    const std::vector<Rgb3> src = scene(w, h);
    os::LensEffects fx;
    fx.chromaticAberration = 0.05; fx.vignette = 0.5;
    return os::ApplyLensStage(src, w, h, fx, os::LensStageOps{});
  };
  const std::vector<Rgb3> sm = shaded(30, 20), bg = shaded(90, 60);
  double num = 0.0, den = 0.0;
  for (int y = 0; y < 20; ++y)
    for (int x = 0; x < 30; ++x) {
      double s = 0.0;
      for (int dy = 0; dy < 3; ++dy)
        for (int dx = 0; dx < 3; ++dx) s += bg[static_cast<size_t>(3 * y + dy) * 90 + 3 * x + dx].g;
      num += std::fabs(sm[static_cast<size_t>(y) * 30 + x].g - s / 9.0);
      den += std::fabs(sm[static_cast<size_t>(y) * 30 + x].g);
    }
  double effNum = 0.0, effDen = 0.0;
  {
    const std::vector<Rgb3> base = scene(30, 20);
    for (size_t i = 0; i < base.size(); ++i) { effNum += std::fabs(sm[i].g - base[i].g); effDen += std::fabs(base[i].g); }
  }
  Chk(num / den < 0.05, "vignette and aberration give the same picture at both sizes within 5 percent (got " + S(num / den) + ")");
  Chk(effNum / effDen > 3.0 * (num / den), "negative control: the effect itself changes the small image by " + S(effNum / effDen) + ", more than 3 times the disagreement between the sizes");
}

// LENS-0011. Clauses (scene-linear 8 x 6 image, lens stage then the grading stack with its defaults, which is the tone curve alone: Reinhard x / (1 + x) per channel): with every effect off the
// image after the stage is the scene bit for bit, so the tone-mapped output is the Reinhard value of the scene pixel for each of 48 pixels and 3 channels within 1e-12, also when the off
// effects carry other settings (a bloom threshold and radius, a seed) and with the real effects in place; each effect switched on alone changes the tone-mapped image (bloom: a pixel
// above its threshold; aberration 0.1; vignette 0.4; grain 0.3, each by more than 1e-3 somewhere), so the identity is not a property of the stage ignoring its settings; the vignette alone
// multiplies the scene before the curve (the middle pixel of an odd frame is unchanged, a corner pixel of a 5 x 5 frame at 0.5 is x 0.68 before the curve); a negative aberration strength is an
// effect that is on; the stage does not call an effect stage that is off (spy stages count calls: all off none, each effect on alone exactly its own stage once, negative strengths of bloom,
// vignette and grain call nothing); a one pixel high frame is processed and a buffer that does not fit the frame size is returned as it is.
D8_EXTRA_TEST(Sq24OutscapeEffectsOffGiveThePlainToneMappedImage) {
  const int w = 8, h = 6;
  std::vector<Rgb3> scene(static_cast<size_t>(w) * h);
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) scene[static_cast<size_t>(y) * w + x] = {0.05 * (x + 1) * (y + 1), 2.5 - 0.3 * x + 0.1 * y, 0.01 + 4.0 * ((x + y) % 3 == 0)};
  auto toneMap = [](const std::vector<Rgb3>& im) {
    std::vector<Rgb3> o;
    for (const Rgb3& p : im) o.push_back(os::RunGrade(os::GradeSettings{}, p).toneMapped);
    return o;
  };
  const std::vector<Rgb3> plain = toneMap(scene);
  bool matchesCurve = true;
  for (size_t i = 0; i < scene.size(); ++i)
    matchesCurve = matchesCurve && Near(plain[i].r, scene[i].r / (1.0 + scene[i].r), 1e-12) && Near(plain[i].g, scene[i].g / (1.0 + scene[i].g), 1e-12) && Near(plain[i].b, scene[i].b / (1.0 + scene[i].b), 1e-12);
  Chk(matchesCurve, "the plain tone-mapped image is x / (1 + x) per channel");
  os::LensEffects off;
  const std::vector<Rgb3> afterOff = os::ApplyLensStage(scene, w, h, off, os::LensStageOps{});
  bool bitEqual = afterOff.size() == scene.size();
  for (size_t i = 0; i < scene.size() && bitEqual; ++i) bitEqual = afterOff[i].r == scene[i].r && afterOff[i].g == scene[i].g && afterOff[i].b == scene[i].b;
  Chk(bitEqual, "with every effect off the stage returns the scene bit for bit");
  const std::vector<Rgb3> mapped = toneMap(afterOff);
  bool sameMapped = true;
  for (size_t i = 0; i < scene.size(); ++i) sameMapped = sameMapped && Near(mapped[i].r, plain[i].r, 1e-12) && Near(mapped[i].g, plain[i].g, 1e-12) && Near(mapped[i].b, plain[i].b, 1e-12) && Near(mapped[i].r, scene[i].r / (1.0 + scene[i].r), 1e-12);
  Chk(sameMapped, "so the output is the plain tone-mapped image at every pixel and channel");
  os::LensEffects off2;
  off2.bloomThreshold = 0.1; off2.bloomRadiusFractionOfHeight = 0.3; off2.grainSeed = 99u; off2.bloomIntensity = 0.0; off2.vignette = 0.0; off2.grain = 0.0; off2.chromaticAberration = 0.0;
  const std::vector<Rgb3> afterOff2 = os::ApplyLensStage(scene, w, h, off2, os::LensStageOps{});
  bool bitEqual2 = true;
  for (size_t i = 0; i < scene.size(); ++i) bitEqual2 = bitEqual2 && afterOff2[i].r == scene[i].r && afterOff2[i].g == scene[i].g && afterOff2[i].b == scene[i].b;
  Chk(bitEqual2, "off effects that carry other settings leave the scene as it is");
  struct On { const char* name; os::LensEffects fx; };
  std::vector<On> ons(5);
  ons[0].name = "bloom"; ons[0].fx.bloomIntensity = 0.5; ons[0].fx.bloomThreshold = 1.0; ons[0].fx.bloomRadiusFractionOfHeight = 0.2;
  ons[1].name = "aberration"; ons[1].fx.chromaticAberration = 0.1;
  ons[2].name = "vignette"; ons[2].fx.vignette = 0.4;
  ons[3].name = "grain"; ons[3].fx.grain = 0.3; ons[3].fx.grainSeed = 5u;
  ons[4].name = "negative aberration"; ons[4].fx.chromaticAberration = -0.1;
  for (const On& o : ons) {
    const std::vector<Rgb3> m = toneMap(os::ApplyLensStage(scene, w, h, o.fx, os::LensStageOps{}));
    double maxDiff = 0.0;
    for (size_t i = 0; i < scene.size(); ++i) maxDiff = std::max(maxDiff, std::max(std::fabs(m[i].r - plain[i].r), std::max(std::fabs(m[i].g - plain[i].g), std::fabs(m[i].b - plain[i].b))));
    Chk(maxDiff > 1e-3, std::string("negative control: with ") + o.name + " on the output differs from the plain image (max " + S(maxDiff) + ")");
  }
  // the stage does not even call an effect that is off: spy stages count their calls (all off: none; each effect on alone: only that one, once)
  {
    static int nb, na, nv, ng;
    struct Spy {
      static void Bloom(std::vector<Rgb3>*, int, int, double, double, double) { ++nb; }
      static std::vector<Rgb3> Aberr(const std::vector<Rgb3>& im, int, int, double) { ++na; return im; }
      static void Vig(std::vector<Rgb3>*, int, int, double) { ++nv; }
      static void Grain(std::vector<Rgb3>*, int, int, double, uint32_t) { ++ng; }
    };
    os::LensStageOps spy;
    spy.bloom = &Spy::Bloom; spy.aberration = &Spy::Aberr; spy.vignette = &Spy::Vig; spy.grain = &Spy::Grain;
    nb = na = nv = ng = 0;
    (void)os::ApplyLensStage(scene, w, h, os::LensEffects{}, spy);
    Chk(nb == 0 && na == 0 && nv == 0 && ng == 0, "with every effect off no effect stage is called");
    os::LensEffects f;
    f.bloomIntensity = 0.5;
    nb = na = nv = ng = 0; (void)os::ApplyLensStage(scene, w, h, f, spy);
    Chk(nb == 1 && na == 0 && nv == 0 && ng == 0, "bloom alone calls only the bloom stage");
    f = os::LensEffects{}; f.chromaticAberration = -0.1;
    nb = na = nv = ng = 0; (void)os::ApplyLensStage(scene, w, h, f, spy);
    Chk(nb == 0 && na == 1 && nv == 0 && ng == 0, "a negative aberration strength is on (only the aberration stage is called)");
    f = os::LensEffects{}; f.vignette = 0.3;
    nb = na = nv = ng = 0; (void)os::ApplyLensStage(scene, w, h, f, spy);
    Chk(nb == 0 && na == 0 && nv == 1 && ng == 0, "vignette alone calls only the vignette stage");
    f = os::LensEffects{}; f.grain = 0.2;
    nb = na = nv = ng = 0; (void)os::ApplyLensStage(scene, w, h, f, spy);
    Chk(nb == 0 && na == 0 && nv == 0 && ng == 1, "grain alone calls only the grain stage");
    f = os::LensEffects{}; f.vignette = -0.3; f.grain = -0.2; f.bloomIntensity = -1.0;
    nb = na = nv = ng = 0; (void)os::ApplyLensStage(scene, w, h, f, spy);
    Chk(nb == 0 && na == 0 && nv == 0 && ng == 0, "negative vignette, grain and bloom strengths are off");
  }
  // frames of one row or of no pixels: a one pixel high frame is processed (bloom with radius 0 raises 3 to 3 + 0.5 (3 - 1) = 4), a buffer that does not match its size is returned as it is
  {
    os::LensEffects bl;
    bl.bloomIntensity = 0.5; bl.bloomThreshold = 1.0; bl.bloomRadiusFractionOfHeight = 0.0;
    const std::vector<Rgb3> row(8, Rgb3{3.0, 3.0, 3.0});
    const std::vector<Rgb3> r1 = os::ApplyLensStage(row, 8, 1, bl, os::LensStageOps{});
    bool raised = r1.size() == 8;
    for (size_t i = 0; i < r1.size(); ++i) raised = raised && Near(r1[i].g, 4.0, 1e-12);
    Chk(raised, "a one pixel high frame is processed: bloom with radius 0 gives 4");
    const std::vector<Rgb3> r2 = os::ApplyLensStage(row, 8, 2, bl, os::LensStageOps{}), r3 = os::ApplyLensStage(row, 0, 1, bl, os::LensStageOps{}), r4 = os::ApplyLensStage(row, 8, 0, bl, os::LensStageOps{});
    bool kept = r2.size() == 8 && r3.size() == 8 && r4.size() == 8;
    for (size_t i = 0; i < 8 && kept; ++i) kept = r2[i].g == 3.0 && r3[i].g == 3.0 && r4[i].g == 3.0;
    Chk(kept, "a buffer that does not match the frame size, or a frame without size, is returned as it is");
  }
  // the vignette multiplies before the curve
  std::vector<Rgb3> flat(25, Rgb3{2.0, 1.0, 0.5});
  os::LensEffects v;
  v.vignette = 0.5;
  const std::vector<Rgb3> vo = os::ApplyLensStage(flat, 5, 5, v, os::LensStageOps{});
  const Rgb3 corner = os::RunGrade(os::GradeSettings{}, vo[0]).toneMapped, middle = os::RunGrade(os::GradeSettings{}, vo[12]).toneMapped;
  Chk(Near(corner.r, 1.36 / 2.36, 1e-12) && Near(middle.r, 2.0 / 3.0, 1e-12), "the vignette scales the scene before the curve: corner 2 x 0.68 = 1.36 gives 1.36 / 2.36, the middle stays 2 / 3");
}
