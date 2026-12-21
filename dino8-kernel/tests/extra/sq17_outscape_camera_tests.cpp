// SQ17 outscape: camera rows. Header under test: dino8/kernel/outscape_sq17.h (clip range, culling, aperture, lens jitter) and the sizing functions of
// outscape_view.h / outscape_output.h. Every expected value is worked out in the comments from a closed form, a hand fraction or a separate
// derivation (reciprocal-depth interpolation, paraxial ray transfer through a thin lens, plane geometry with hand-picked tangent spheres); no test reads
// an expected number back from the function it checks.
//
// Rows: D8-BLENDER-CENSUS-1018 (clip start), D8-ARCHICAD-CENSUS-0192 (near and far clipping planes), D8-BLENDER-CENSUS-0717 (camera culling),
// D8-BLENDER-CENSUS-1023 (aperture f-stop), D8-BLENDER-CENSUS-0793 (depth-of-field jitter), D8-ARCHICAD-CENSUS-0632 (image output size).
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

#include "dino8/kernel/outscape_calc.h"
#include "dino8/kernel/outscape_output.h"
#include "dino8/kernel/outscape_sq17.h"
#include "dino8/kernel/outscape_view.h"
#include "test_registry.h"

namespace {

namespace os = dino8::kernel::outscape;
constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();
constexpr double kInf = std::numeric_limits<double>::infinity();

bool Near(double a, double b, double tol = 1e-12) { return std::fabs(a - b) <= tol; }
void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }

// A camera whose horizontal half angle is exactly 45 degrees (focal length = half the sensor width) and a square frame: both side tangents are 1.
os::PinholeCamera SquareNinetyDegreeCamera() {
  os::PinholeCamera c;
  c.sensorWidthMm = 36.0;
  c.focalMm = 18.0;
  c.aspect = 1.0;
  return c;
}

}  // namespace

// ---- D8-BLENDER-CENSUS-1018 -----------------------------------------------------------------------------------------------
// Clauses: (1) a point at depth z is drawn when z >= clip start, the start itself included, just nearer excluded; (2) a segment that crosses the clip
// start is cut where its depth equals the start (either direction); a segment wholly nearer is dropped; one wholly inside is unchanged; a segment that
// only touches the start at its end keeps that one point; (3) the depth value is 0 at the clip start and follows 1/z linearly (checked by interpolating
// reciprocals); (4) a clip start that is zero, negative, NaN, infinite or not below the clip end makes the range invalid: nothing is drawn.
D8_EXTRA_TEST(Sq17OutscapeClipStartCutsNearerGeometry) {
  const os::ClipRange c{0.5, 100.0};
  Chk(os::ClipRangeValid(c), "clip start 0.5, end 100 is a valid range");
  Chk(os::InsideClipRange(c, 0.5), "a point exactly at the clip start is drawn");
  Chk(os::InsideClipRange(c, 0.5000001), "a point just beyond the clip start is drawn");
  Chk(!os::InsideClipRange(c, 0.4999999), "a point just nearer than the clip start is not drawn");
  Chk(!os::InsideClipRange(c, 0.0), "a point at the eye is not drawn");
  Chk(!os::InsideClipRange(c, -3.0), "a point behind the eye is not drawn");
  Chk(os::InsideClipRange(c, 7.0), "a point at depth 7 is drawn");
  Chk(os::InsideClipRange(c, 100.0) && !os::InsideClipRange(c, 100.0001), "the clip end itself is drawn, a hair beyond it is not");

  // depth value: 0 at the start; at z = 1 it is (1/0.5 - 1/1) / (1/0.5 - 1/100) = 1 / 1.99 (reciprocal-depth interpolation)
  Chk(Near(os::ClipDepth01(c, 0.5), 0.0, 1e-12), "the depth value at the clip start is 0");
  auto recip = [&](double z) { return (1.0 / c.nearDist - 1.0 / z) / (1.0 / c.nearDist - 1.0 / c.farDist); };
  for (double z : {0.6, 1.0, 2.0, 10.0, 50.0}) Chk(Near(os::ClipDepth01(c, z), recip(z), 1e-12), "the depth value at z = " + std::to_string(z) + " follows 1/z linearly");
  Chk(Near(os::ClipDepth01(c, 1.0), 1.0 / 1.99, 1e-12), "the depth value at z = 1 is 1 / 1.99");
  Chk(std::isnan(os::ClipDepth01(c, 0.4)), "a point nearer than the clip start has no depth value");

  double t0 = -1.0, t1 = -1.0;
  // z(t) = 0.1 + t * (1.1 - 0.1): z = 0.5 at t = 0.4
  Chk(os::ClipSegmentDepth(c, 0.1, 1.1, &t0, &t1) && Near(t0, 0.4) && Near(t1, 1.0), "segment from depth 0.1 to 1.1 is cut at t = 0.4");
  // z(t) = 1.1 - t: z = 0.5 at t = 0.6
  Chk(os::ClipSegmentDepth(c, 1.1, 0.1, &t0, &t1) && Near(t0, 0.0) && Near(t1, 0.6), "the reversed segment keeps t in [0, 0.6]");
  Chk(!os::ClipSegmentDepth(c, 0.1, 0.4, &t0, &t1), "a segment wholly nearer than the clip start is dropped");
  Chk(!os::ClipSegmentDepth(c, 0.2, 0.2, &t0, &t1), "a constant-depth segment nearer than the start is dropped");
  Chk(os::ClipSegmentDepth(c, 0.7, 0.7, &t0, &t1) && Near(t0, 0.0) && Near(t1, 1.0), "a constant-depth segment inside is kept whole");
  Chk(os::ClipSegmentDepth(c, 0.5, 0.5, &t0, &t1) && Near(t0, 0.0) && Near(t1, 1.0), "a constant-depth segment exactly at the clip start is kept whole");
  Chk(os::ClipSegmentDepth(c, 2.0, 30.0, &t0, &t1) && Near(t0, 0.0) && Near(t1, 1.0), "a segment wholly inside is unchanged");
  // z(t) = 50 + 100 t: z = 100 at t = 0.5, the clip end cuts the far part away
  Chk(os::ClipSegmentDepth(c, 50.0, 150.0, &t0, &t1) && Near(t0, 0.0) && Near(t1, 0.5), "a segment running past the clip end is cut there too");
  // z(t) = 0.5 - 0.3 t: only t = 0 is at or beyond the start
  Chk(os::ClipSegmentDepth(c, 0.5, 0.2, &t0, &t1) && Near(t0, 0.0) && Near(t1, 0.0), "a segment touching the clip start only at its end keeps that point");

  // invalid starts
  Chk(!os::ClipRangeValid({0.0, 100.0}), "a clip start of 0 is invalid");
  Chk(!os::ClipRangeValid({-1.0, 100.0}), "a negative clip start is invalid");
  Chk(!os::ClipRangeValid({kNaN, 100.0}), "a NaN clip start is invalid");
  Chk(!os::ClipRangeValid({kInf, kInf}), "an infinite clip start is invalid");
  Chk(!os::ClipRangeValid({5.0, 5.0}), "a clip start equal to the clip end is invalid");
  Chk(!os::ClipRangeValid({0.5, kInf}) && !os::ClipRangeValid({0.5, kNaN}), "an infinite or NaN clip end is invalid");
  Chk(!os::ClipRangeValid({6.0, 5.0}), "a clip start beyond the clip end is invalid");
  Chk(!os::InsideClipRange({0.0, 100.0}, 1.0), "nothing is drawn with an invalid range");
  Chk(!os::ClipSegmentDepth({6.0, 5.0}, 1.0, 9.0, &t0, &t1), "no segment survives an invalid range");
  Chk(std::isnan(os::ClipDepth01({0.0, 100.0}, 1.0)), "an invalid range gives no depth value");
}

// ---- D8-ARCHICAD-CENSUS-0192 ----------------------------------------------------------------------------------------------
// Clauses: near and far cutoffs: (1) drawn only when near <= z <= far, both limits included, a hair beyond either excluded; (2) the depth value runs
// from 0 at near to 1 at far, strictly increasing between, with 1/z linear; (3) a segment is cut at both planes: from depth 0.2 to 200 over [1, 100]
// the kept parameters are 4/999 and 499/999; (4) a segment wholly beyond the far plane is dropped; (5) an inverted range is refused.
D8_EXTRA_TEST(Sq17OutscapeClipPlanesCutNearAndFar) {
  const os::ClipRange c{1.0, 100.0};
  Chk(os::InsideClipRange(c, 1.0) && os::InsideClipRange(c, 100.0), "both limits belong to the range");
  Chk(!os::InsideClipRange(c, 0.999999) && !os::InsideClipRange(c, 100.000001), "a hair outside either limit is not drawn");
  Chk(os::InsideClipRange(c, 50.0), "the middle of the range is drawn");
  Chk(Near(os::ClipDepth01(c, 1.0), 0.0) && Near(os::ClipDepth01(c, 100.0), 1.0), "the depth value is 0 at the near plane and 1 at the far plane");
  // 1/z linear: z = 2 gives (1 - 0.5) / (1 - 0.01) = 0.5 / 0.99; z = 4 gives 0.75 / 0.99; z = 10 gives 0.9 / 0.99
  Chk(Near(os::ClipDepth01(c, 2.0), 0.5 / 0.99, 1e-12), "depth at z = 2 is 0.5 / 0.99");
  Chk(Near(os::ClipDepth01(c, 4.0), 0.75 / 0.99, 1e-12), "depth at z = 4 is 0.75 / 0.99");
  Chk(Near(os::ClipDepth01(c, 10.0), 0.9 / 0.99, 1e-12), "depth at z = 10 is 0.9 / 0.99");
  double prev = -1.0;
  bool increasing = true;
  for (double z = 1.0; z <= 100.0; z += 3.0) {
    const double d = os::ClipDepth01(c, z);
    if (!(d > prev)) increasing = false;
    prev = d;
  }
  Chk(increasing, "the depth value increases with the distance");
  Chk(std::isnan(os::ClipDepth01(c, 100.5)), "a point beyond the far plane has no depth value");

  double t0 = -1.0, t1 = -1.0;
  // z(t) = 0.2 + 199.8 t: z = 1 at t = 0.8 / 199.8 = 4/999; z = 100 at t = 99.8 / 199.8 = 499/999
  Chk(os::ClipSegmentDepth(c, 0.2, 200.0, &t0, &t1) && Near(t0, 4.0 / 999.0) && Near(t1, 499.0 / 999.0), "a segment crossing both planes is cut at both");
  // reversed: z(t) = 200 - 199.8 t: z = 100 at t = 100/199.8 = 500/999, z = 1 at t = 199/199.8 = 995/999
  Chk(os::ClipSegmentDepth(c, 200.0, 0.2, &t0, &t1) && Near(t0, 500.0 / 999.0) && Near(t1, 995.0 / 999.0), "the reversed segment is cut at both planes");
  Chk(!os::ClipSegmentDepth(c, 150.0, 300.0, &t0, &t1), "a segment wholly beyond the far plane is dropped");
  Chk(!os::ClipSegmentDepth(c, 120.0, 120.0, &t0, &t1), "a constant-depth segment beyond the far plane is dropped");
  // z(t) = 90 + 20 t: z = 100 at t = 0.5
  Chk(os::ClipSegmentDepth(c, 90.0, 110.0, &t0, &t1) && Near(t0, 0.0) && Near(t1, 0.5), "a segment leaving through the far plane keeps its first half");
  // wholly inside, constant depths, and segments that only touch a plane at their end point
  Chk(os::ClipSegmentDepth(c, 2.0, 30.0, &t0, &t1) && Near(t0, 0.0) && Near(t1, 1.0), "a segment wholly between the planes is unchanged");
  Chk(os::ClipSegmentDepth(c, 50.0, 50.0, &t0, &t1) && Near(t0, 0.0) && Near(t1, 1.0), "a constant-depth segment between the planes is kept whole");
  Chk(os::ClipSegmentDepth(c, 1.0, 1.0, &t0, &t1) && Near(t1, 1.0), "a constant-depth segment exactly on the near plane is kept");
  Chk(os::ClipSegmentDepth(c, 100.0, 100.0, &t0, &t1) && Near(t1, 1.0), "a constant-depth segment exactly on the far plane is kept");
  Chk(!os::ClipSegmentDepth(c, 0.5, 0.5, &t0, &t1), "a constant-depth segment just in front of the near plane is dropped");
  // z(t) = 1 - 0.5 t: only t = 0 reaches the near plane
  Chk(os::ClipSegmentDepth(c, 1.0, 0.5, &t0, &t1) && Near(t0, 0.0) && Near(t1, 0.0), "a segment leaving the range at the near plane keeps its first point");
  // z(t) = 0.5 + 0.5 t: only t = 1 reaches the near plane
  Chk(os::ClipSegmentDepth(c, 0.5, 1.0, &t0, &t1) && Near(t0, 1.0) && Near(t1, 1.0), "a segment arriving at the near plane keeps its last point");
  Chk(os::ClipSegmentDepth(c, 100.0, 150.0, &t0, &t1) && Near(t0, 0.0) && Near(t1, 0.0), "a segment leaving at the far plane keeps its first point");
  Chk(!os::ClipRangeValid({100.0, 1.0}), "an inverted range (near beyond far) is invalid");
  Chk(!os::ClipRangeValid({5.0, 5.0}), "a range whose near plane equals its far plane is invalid");
  Chk(!os::InsideClipRange({100.0, 1.0}, 50.0), "an inverted range draws nothing");
  Chk(!os::InsideClipRange({5.0, 5.0}, 5.0), "a range with near equal to far draws nothing, not even the point on both planes");
  Chk(!os::ClipSegmentDepth({100.0, 1.0}, 10.0, 50.0, &t0, &t1), "an inverted range keeps no segment");
}

// ---- D8-BLENDER-CENSUS-0717 -----------------------------------------------------------------------------------------------
// Camera: 90 degree horizontal angle (side tangent 1), square frame, clip [0.1, 1000]. Hand-picked tangent spheres (distance of a centre to an
// inward plane n.p = 0 with n = (-1, 0, 1)/sqrt 2 is (z - x)/sqrt 2): a sphere of radius sqrt 2 centred at z = 4 touches the right plane at x = 6.
D8_EXTRA_TEST(Sq17OutscapeCullingSkipsObjectsOutsideTheView) {
  os::PinholeCamera cam = SquareNinetyDegreeCamera();
  const os::ClipRange clip{0.1, 1000.0};
  const double r2 = std::sqrt(2.0);
  auto kept = [&](const os::PinholeCamera& c, double x, double y, double z, double r, double margin = 0.0) {
    return os::SphereIntersectsView(c, clip, x, y, z, r, margin);
  };
  Chk(kept(cam, 0, 0, 10, 1), "a sphere on the axis is kept");
  Chk(!kept(cam, 0, 0, -10, 1), "a sphere behind the camera is culled");
  Chk(kept(cam, 0, 0, 0, 1), "a sphere that surrounds the camera is kept");
  // side planes, tangent at 6 / -6 / 6 / -6 for radius sqrt 2 at depth 4
  Chk(kept(cam, 5.999, 0, 4, r2) && !kept(cam, 6.001, 0, 4, r2), "right plane: sphere at x 5.999 is kept, at 6.001 culled");
  Chk(kept(cam, -5.999, 0, 4, r2) && !kept(cam, -6.001, 0, 4, r2), "left plane: sphere at x -5.999 is kept, at -6.001 culled");
  Chk(kept(cam, 0, 5.999, 4, r2) && !kept(cam, 0, 6.001, 4, r2), "top plane: sphere at y 5.999 is kept, at 6.001 culled");
  Chk(kept(cam, 0, -5.999, 4, r2) && !kept(cam, 0, -6.001, 4, r2), "bottom plane: sphere at y -5.999 is kept, at -6.001 culled");
  // margin 0.5 widens the radius to sqrt 2 + 0.5: tangent at x = 4 + sqrt 2 (sqrt 2 + 0.5) = 6 + 0.5 sqrt 2 = 6.7071068
  Chk(kept(cam, 6.70, 0, 4, r2, 0.5) && !kept(cam, 6.72, 0, 4, r2, 0.5), "a margin of 0.5 keeps objects up to 6.7071 on the right");
  Chk(!kept(cam, 6.72, 0, 4, r2, 0.0), "the same sphere without the margin is culled");
  // clip planes: near 0.1, a sphere of radius 1 centred at z = -0.95 reaches z = 0.05 only
  Chk(!kept(cam, 0, 0, -0.95, 1) && kept(cam, 0, 0, -0.85, 1), "near plane: reach to 0.05 is culled, reach to 0.15 is kept");
  Chk(!kept(cam, 0, 0, 1001.001, 1) && kept(cam, 0, 0, 1000.999, 1), "far plane: a sphere starting beyond 1000 is culled, one reaching back is kept");
  // aspect 2: vertical tangent 0.5; sphere of radius sqrt 1.25 at z = 4 touches the top plane (y = 0.5 z) at y = 2 + 1.25 = 3.25
  os::PinholeCamera wide = cam;
  wide.aspect = 2.0;
  const double r125 = std::sqrt(1.25);
  Chk(kept(wide, 0, 3.2, 4, r125) && !kept(wide, 0, 3.3, 4, r125), "aspect 2: the top plane is at tangent 0.5");
  Chk(!kept(wide, 6.001, 0, 4, r2) && kept(wide, 5.999, 0, 4, r2), "aspect 2: the right plane is unchanged");
  // lens shift 0.25 of the frame width: image x/z in [-1.5, 0.5]. Right: plane x = 0.5 z, radius sqrt 1.25 at z = 4 touches at x = 2 + 1.25 = 3.25;
  // left: plane x = -1.5 z, radius sqrt 3.25 at z = 4 touches at x = -(6 + 3.25) = -9.25
  os::PinholeCamera shifted = cam;
  shifted.shiftX = 0.25;
  Chk(kept(shifted, 3.2, 0, 4, r125) && !kept(shifted, 3.3, 0, 4, r125), "lens shift 0.25: the right plane moves to x = 0.5 z");
  Chk(kept(shifted, -9.2, 0, 4, std::sqrt(3.25)) && !kept(shifted, -9.3, 0, 4, std::sqrt(3.25)), "lens shift 0.25: the left plane moves to x = -1.5 z");
  // vertical shift 0.25 of the frame height (frame is square): y/z in [-1.5, 0.5]
  os::PinholeCamera up = cam;
  up.shiftY = 0.25;
  Chk(kept(up, 0, 3.2, 4, r125) && !kept(up, 0, 3.3, 4, r125), "vertical shift 0.25: the top plane moves to y = 0.5 z");
  Chk(kept(up, 0, -9.2, 4, std::sqrt(3.25)) && !kept(up, 0, -9.3, 4, std::sqrt(3.25)), "vertical shift 0.25: the bottom plane moves to y = -1.5 z");
  // a rolled camera is never culled by the sides (pyramid not axis aligned), but the clip range still applies
  os::PinholeCamera rolled = cam;
  rolled.rollRad = 0.3;
  Chk(kept(rolled, 100, 0, 1, 1) && !kept(cam, 100, 0, 1, 1), "with a roll the side planes do not cull");
  Chk(!kept(rolled, 0, 0, -10, 1), "with a roll the clip range still culls");
  // the margin defaults to 0 (no widening): right plane tangent at 6, so 6.001 is culled and 5.999 kept without any margin argument
  Chk(!os::SphereIntersectsView(cam, clip, 6.001, 0, 4, r2) && os::SphereIntersectsView(cam, clip, 5.999, 0, 4, r2), "without a margin argument the planes are not widened");
  // a sphere that just touches a clip plane is kept (integers, exact arithmetic): clip 1..100, reach exactly 1 at the near plane and 100 at the far plane
  const os::ClipRange tight{1.0, 100.0};
  Chk(os::SphereIntersectsView(cam, tight, 0, 0, -0.5, 1.5) && !os::SphereIntersectsView(cam, tight, 0, 0, -0.75, 1.5), "a sphere reaching exactly the near plane is kept, one short of it is culled");
  Chk(os::SphereIntersectsView(cam, tight, 0, 0, 103, 3) && !os::SphereIntersectsView(cam, tight, 0, 0, 104, 3), "a sphere reaching back exactly to the far plane is kept, one beyond it is culled");
  Chk(!os::SphereIntersectsView(cam, {5.0, 5.0}, 0, 0, 5, 1), "a range whose near plane equals its far plane keeps nothing");
  // a point (radius 0) is allowed
  Chk(kept(cam, 0, 0, 10, 0.0) && !kept(cam, 100, 0, 10, 0.0), "a radius of 0 is a point: inside kept, outside culled");
  // refusals
  Chk(!kept(cam, 0, 0, 10, -1), "a negative radius is refused");
  Chk(!kept(cam, 0, 0, 10, 1, -0.5), "a negative margin is refused");
  Chk(!os::SphereIntersectsView(cam, {0.0, 10.0}, 0, 0, 5, 1), "an invalid clip range keeps nothing");
  // counting what a renderer would draw: 5 spheres of radius 1 at (0,0,5) in, (7,0,5) side (tangent at x = 5 + 1.414 = 6.41) out, (-6,0,5) in,
  // (0,0,-5) out, (0, 6.4, 5) in
  const double xs[5] = {0, 7, -6, 0, 0}, ys[5] = {0, 0, 0, 0, 6.4}, zs[5] = {5, 5, 5, -5, 5};
  int n = 0;
  for (int i = 0; i < 5; ++i) n += kept(cam, xs[i], ys[i], zs[i], 1) ? 1 : 0;
  Chk(n == 3, "of five spheres three intersect the view");
}

// ---- D8-BLENDER-CENSUS-1023 -----------------------------------------------------------------------------------------------
// Clauses: (1) the aperture diameter is f / N (50 mm at f/2 is 25 mm; f/1.4 is 35.714285...), area proportional to 1 / N^2; (2) one full stop (N times
// sqrt 2) changes EV100 by exactly 1 (EV = log2 N^2 at 1 s and ISO 100 gives 0, 1, 2, 3, 4 for N = 1, sqrt 2, 2, 2 sqrt 2, 4), halving the exposure scale;
// (3) the blur circle of an out-of-focus point is the aperture times (v_f - v) / v for the image distances of the lens equation, so it falls as 1 / N;
// (4) a focal length or f-number that is not positive and finite is refused with -1.
D8_EXTRA_TEST(Sq17OutscapeApertureFStopSetsExposureAndBlur) {
  Chk(Near(os::ApertureDiameter(50.0, 2.0), 25.0), "50 mm at f/2: aperture 25 mm");
  Chk(Near(os::ApertureDiameter(50.0, 1.4), 50.0 / 1.4), "50 mm at f/1.4: aperture 35.7142857 mm");
  Chk(Near(os::ApertureDiameter(35.0, 1.0), 35.0), "f/1 aperture equals the focal length");
  const double a2 = os::ApertureDiameter(50.0, 2.0), a4 = os::ApertureDiameter(50.0, 4.0);
  Chk(Near(a2 / a4, 2.0), "doubling the f-number halves the aperture diameter");
  Chk(Near((a2 * a2) / (a4 * a4), 4.0), "doubling the f-number quarters the aperture area");
  Chk(os::ApertureDiameter(0.0, 2.0) == -1.0 && os::ApertureDiameter(-50.0, 2.0) == -1.0 && os::ApertureDiameter(50.0, 0.0) == -1.0 &&
          os::ApertureDiameter(50.0, -2.0) == -1.0 && os::ApertureDiameter(kNaN, 2.0) == -1.0 && os::ApertureDiameter(50.0, kInf) == -1.0 &&
          os::ApertureDiameter(kInf, 2.0) == -1.0 && os::ApertureDiameter(50.0, kNaN) == -1.0,
      "a zero, negative, NaN or infinite focal length or f-number is refused with -1");

  const double s2 = std::sqrt(2.0);
  const double stops[5] = {1.0, s2, 2.0, 2.0 * s2, 4.0};
  for (int k = 0; k < 5; ++k) Chk(Near(os::Ev100(stops[k], 1.0, 100.0), static_cast<double>(k), 1e-12), "f-number " + std::to_string(stops[k]) + " at 1 s, ISO 100 is EV " + std::to_string(k));
  for (int k = 0; k < 4; ++k) {
    const double s0 = os::ExposureScale(os::Ev100(stops[k], 1.0, 100.0)), s1 = os::ExposureScale(os::Ev100(stops[k + 1], 1.0, 100.0));
    Chk(Near(s0 / s1, 2.0, 1e-12), "one full stop of aperture halves the exposure scale (step " + std::to_string(k) + ")");
  }

  // blur circle: f = 50, focus at 2000, object at 4000 (all mm). v = 50 * 4000 / 3950 = 50.6329113924..., v_f = 50 * 2000 / 1950 = 51.2820512820...
  const double f = 50.0, sf = 2000.0, so = 4000.0;
  const double v = f * so / (so - f), vf = f * sf / (sf - f);
  for (double n : {1.4, 2.8, 4.0, 8.0}) {
    const double expected = os::ApertureDiameter(f, n) * (vf - v) / v;
    Chk(Near(os::ThinLensBlurDiameter(f, n, sf, so), expected, 1e-12), "blur circle at f/" + std::to_string(n) + " equals the aperture times (v_f - v) / v");
  }
  const double b28 = os::ThinLensBlurDiameter(f, 2.8, sf, so), b56 = os::ThinLensBlurDiameter(f, 5.6, sf, so);
  Chk(Near(b28 / b56, 2.0, 1e-12), "doubling the f-number halves the blur circle");
  Chk(Near(os::ThinLensBlurDiameter(f, 2.8, sf, sf), 0.0, 1e-12), "a point in the focus plane has no blur");
  // an object nearer than the focus plane (1000 mm): v = 50 * 1000 / 950 = 52.631578947..., the blur is A (v - v_f) / v and positive
  const double vNear = f * 1000.0 / (1000.0 - f);
  Chk(Near(os::ThinLensBlurDiameter(f, 2.8, sf, 1000.0), os::ApertureDiameter(f, 2.8) * (vNear - vf) / vNear, 1e-12) && os::ThinLensBlurDiameter(f, 2.8, sf, 1000.0) > 0.0,
      "an object nearer than the focus plane has the positive blur A (v - v_f) / v");
}

// ---- D8-BLENDER-CENSUS-0793 -----------------------------------------------------------------------------------------------
// Clauses: (1) n lens samples cover the aperture disc of radius f / (2 N) evenly: all inside the disc, the count inside radius rho is
// floor(n rho^2 / R^2 + 1/2) (the sample radii are R sqrt((i + 1/2) / n)), sample i sits at the angle i * golden angle; an empty list for n < 1 or a
// radius that is not positive; (2) the sensor position through every lens sample is checked against paraxial ray transfer (free flight s, thin lens
// theta' = theta - y / f, free flight v_f): a point in the focus plane lands on one position for every sample, a point off the plane spreads linearly
// with the lens offset and its rim samples +-R are exactly one blur diameter A |v - v_f| / v apart.
D8_EXTRA_TEST(Sq17OutscapeLensJitterSpreadsOutOfFocusPoints) {
  const double kPi = 3.14159265358979323846;
  const double R = 4.0;
  const int n = 64;
  const std::vector<os::Pt2> s = os::ApertureSamples(n, R);
  Chk(static_cast<int>(s.size()) == n, "64 samples are made");
  bool inside = true;
  for (const os::Pt2& p : s) inside = inside && (std::hypot(p.x, p.y) < R);
  Chk(inside, "every sample lies inside the aperture disc");
  // count inside rho = R/2: n rho^2 / R^2 + 1/2 = 16.5 -> 16; hand: sample i has radius R sqrt((i + .5) / 64) <= R/2 <=> i + .5 <= 16 <=> i <= 15 (16 samples)
  int cnt = 0, cnt3 = 0;
  for (const os::Pt2& p : s) {
    if (std::hypot(p.x, p.y) <= R / 2.0) ++cnt;
    if (std::hypot(p.x, p.y) <= 0.3 * R) ++cnt3;
  }
  Chk(cnt == 16, "16 of the 64 samples lie within half the radius (a quarter of the area)");
  // rho = 0.3 R: n * 0.09 + 0.5 = 6.26 -> 6 (samples with i + .5 <= 5.76, i = 0..5)
  Chk(cnt3 == 6, "6 of the 64 samples lie within 0.3 of the radius");
  const double golden = kPi * (3.0 - std::sqrt(5.0));
  Chk(Near(golden, 2.399963229728653, 1e-12), "golden angle is 2.39996322972865 rad (137.5077640500378 degrees)");
  bool angles = true;
  for (int i = 0; i < n; ++i) {
    const double want = std::atan2(std::sin(i * golden), std::cos(i * golden));
    const double got = std::atan2(s[static_cast<size_t>(i)].y, s[static_cast<size_t>(i)].x);
    angles = angles && Near(std::cos(want), std::cos(got), 1e-9) && Near(std::sin(want), std::sin(got), 1e-9);
  }
  Chk(angles, "sample i sits at i golden angles");
  Chk(Near(std::hypot(s[0].x, s[0].y), R * std::sqrt(0.5 / 64.0), 1e-12), "the first sample has radius R sqrt(1/128)");
  Chk(Near(std::hypot(s[63].x, s[63].y), R * std::sqrt(63.5 / 64.0), 1e-12), "the last sample has radius R sqrt(63.5/64)");
  Chk(os::ApertureSamples(0, R).empty() && os::ApertureSamples(-3, R).empty(), "no samples for n below 1");
  Chk(os::ApertureSamples(8, 0.0).empty() && os::ApertureSamples(8, -1.0).empty() && os::ApertureSamples(8, kNaN).empty() && os::ApertureSamples(8, kInf).empty(),
      "no samples for a radius that is not positive and finite");
  {
    const std::vector<os::Pt2> tiny = os::ApertureSamples(4, 0.25);  // a small aperture (radius below 1) still gets its samples: radii 0.25 sqrt((i + 1/2) / 4)
    Chk(tiny.size() == 4 && Near(std::hypot(tiny[0].x, tiny[0].y), 0.25 * std::sqrt(0.125), 1e-12) && Near(std::hypot(tiny[3].x, tiny[3].y), 0.25 * std::sqrt(0.875), 1e-12),
        "a radius of 0.25 gives 4 samples at radii 0.25 sqrt(1/8) ... 0.25 sqrt(7/8)");
  }
  Chk(os::ApertureSamples(1, R).size() == 1 && Near(std::hypot(os::ApertureSamples(1, R)[0].x, os::ApertureSamples(1, R)[0].y), R * std::sqrt(0.5), 1e-12),
      "a single sample is at radius R sqrt(1/2)");

  // optics: f = 50, f/2.8 (aperture 17.857...), focus at 2000, lateral position of the object 100 mm
  const double f = 50.0, sf = 2000.0, X = 100.0, aperture = f / 2.8, rim = aperture / 2.0;
  const double vf = f * sf / (sf - f);
  auto paraxial = [&](double depth, double d) {
    const double theta0 = (d - X) / depth;  // ray from the object point to lens height d
    const double theta1 = theta0 - d / f;   // thin lens
    return d + vf * theta1;                 // position on the sensor plane
  };
  for (double d : {-rim, -0.4 * rim, 0.0, 0.7 * rim, rim})
    Chk(Near(os::LensSensorPosition(f, sf, sf, X, d), paraxial(sf, d), 1e-9), "focus plane point through lens offset " + std::to_string(d) + " matches the ray transfer");
  const double p0 = os::LensSensorPosition(f, sf, sf, X, 0.0);
  bool same = true;
  for (const os::Pt2& p : os::ApertureSamples(40, rim)) same = same && Near(os::LensSensorPosition(f, sf, sf, X, p.x), p0, 1e-9);
  Chk(same, "a point in the focus plane lands on one sensor position for every lens sample");
  Chk(Near(p0, -X * vf / sf, 1e-9), "and that position is the pinhole image -X v_f / s_f");
  for (double depth : {1000.0, 4000.0, 20000.0}) {
    bool match = true;
    for (const os::Pt2& p : os::ApertureSamples(25, rim)) match = match && Near(os::LensSensorPosition(f, sf, depth, X, p.x), paraxial(depth, p.x), 1e-9);
    Chk(match, "out-of-focus point at " + std::to_string(depth) + " mm matches the ray transfer for 25 lens samples");
    const double v = f * depth / (depth - f);
    const double blurDiameter = aperture * std::fabs(v - vf) / v;
    const double spread = std::fabs(os::LensSensorPosition(f, sf, depth, X, rim) - os::LensSensorPosition(f, sf, depth, X, -rim));
    Chk(Near(spread, blurDiameter, 1e-9), "the rim samples spread over one blur diameter at " + std::to_string(depth) + " mm");
    Chk(spread > 1e-3, "an out-of-focus point is spread by more than a thousandth of a millimetre");
  }
}

// ---- D8-ARCHICAD-CENSUS-0632 ----------------------------------------------------------------------------------------------
// Clauses: the pixel dimensions of a render follow from the pixel height and the aspect: width = round half up (aspect * height), at least 1; the presets
// give the hand sizes 1080 -> 1920 / 1620 / 1440 / 1350 / 1080 / 2520; a non-positive or non-finite height or aspect is refused with 0; the size reads
// back as its aspect; a resolution scale renders round half up (scale * size) and a scale that is not positive is refused.
D8_EXTRA_TEST(Sq17OutscapeImageOutputSizeFollowsHeightAndAspect) {
  using AP = os::AspectPreset;
  Chk(os::PixelWidthForHeight(1080, os::AspectOfPreset(AP::k16x9)) == 1920, "1080 high at 16:9 is 1920 wide");
  Chk(os::PixelWidthForHeight(1080, os::AspectOfPreset(AP::k3x2)) == 1620, "1080 high at 3:2 is 1620 wide");
  Chk(os::PixelWidthForHeight(1080, os::AspectOfPreset(AP::k4x3)) == 1440, "1080 high at 4:3 is 1440 wide");
  Chk(os::PixelWidthForHeight(1080, os::AspectOfPreset(AP::k5x4)) == 1350, "1080 high at 5:4 is 1350 wide");
  Chk(os::PixelWidthForHeight(1080, os::AspectOfPreset(AP::k1x1)) == 1080, "1080 high at 1:1 is 1080 wide");
  Chk(os::PixelWidthForHeight(1080, os::AspectOfPreset(AP::k21x9)) == 2520, "1080 high at 21:9 is 2520 wide");
  Chk(os::PixelWidthForHeight(2160, 16.0 / 9.0) == 3840, "2160 high at 16:9 is 3840 wide");
  Chk(os::PixelWidthForHeight(7, 1.5) == 11, "7 high at 1.5: 10.5 rounds half up to 11");
  Chk(os::PixelWidthForHeight(1, 0.4) == 1, "a width below one pixel is raised to 1");
  Chk(os::PixelWidthForHeight(0, 1.5) == 0 && os::PixelWidthForHeight(-5, 1.5) == 0, "a zero or negative height is refused");
  Chk(os::PixelWidthForHeight(100, 0.0) == 0 && os::PixelWidthForHeight(100, -1.0) == 0 && os::PixelWidthForHeight(100, kNaN) == 0 &&
          os::PixelWidthForHeight(100, kInf) == 0,
      "a zero, negative, NaN or infinite aspect is refused");
  Chk(Near(os::AspectOfSize(1920, 1080), 16.0 / 9.0) && Near(os::AspectOfSize(1620, 1080), 1.5), "a size reads back as its aspect");
  Chk(os::AspectOfSize(100, 0) == 0.0, "a zero height has aspect 0");
  Chk(Near(os::AspectOfSize(5, 1), 5.0) && os::PixelWidthForHeight(1, 1.0) == 1 && os::PixelWidthForHeight(1, 5.0) == 5, "a one pixel high frame: aspect 5 gives 5 pixels");

  os::ScalePlan p = os::PlanResolutionScale(1920, 1080, 2.0);
  Chk(p.renderWidth == 3840 && p.renderHeight == 2160, "scale 2 renders 3840 x 2160");
  p = os::PlanResolutionScale(1920, 1080, 0.5);
  Chk(p.renderWidth == 960 && p.renderHeight == 540, "scale 0.5 renders 960 x 540");
  p = os::PlanResolutionScale(1920, 1080, 1.0);
  Chk(p.renderWidth == 1920 && p.renderHeight == 1080 && !p.downsample && !p.upsample, "scale 1 renders at the output size");
  p = os::PlanResolutionScale(101, 51, 0.5);
  Chk(p.renderWidth == 51 && p.renderHeight == 26, "50.5 and 25.5 round half up to 51 and 26");
  p = os::PlanResolutionScale(1920, 1080, 0.0);
  Chk(p.renderWidth == 0 && p.renderHeight == 0, "a zero scale is refused");
  p = os::PlanResolutionScale(1920, 1080, -2.0);
  Chk(p.renderWidth == 0 && p.renderHeight == 0, "a negative scale is refused");
  p = os::PlanResolutionScale(1920, 1080, kNaN);
  Chk(p.renderWidth == 0 && p.renderHeight == 0, "a NaN scale is refused");
  p = os::PlanResolutionScale(1920, 1080, kInf);
  Chk(p.renderWidth == 0 && p.renderHeight == 0, "an infinite scale is refused");
  p = os::PlanResolutionScale(0, 1080, 1.0);
  Chk(p.renderWidth == 0 && p.renderHeight == 0, "a zero output width is refused");
  p = os::PlanResolutionScale(1920, 0, 1.0);
  Chk(p.renderWidth == 0 && p.renderHeight == 0, "a zero output height is refused");
  p = os::PlanResolutionScale(1920, -5, 1.0);
  Chk(p.renderWidth == 0 && p.renderHeight == 0, "a negative output height is refused");
  p = os::PlanResolutionScale(1, 1, 1.0);
  Chk(p.renderWidth == 1 && p.renderHeight == 1, "a one pixel output renders one pixel");
  p = os::PlanResolutionScale(10, 10, 0.01);
  Chk(p.renderWidth == 1 && p.renderHeight == 1, "a render is never smaller than one pixel (0.1 rounds to 0, raised to 1)");
  p = os::PlanResolutionScale(1920, 1080, 2.0);
  Chk(Near(p.samplesPerOutputPixel, 4.0) && p.downsample && !p.upsample, "scale 2 puts 4 rendered pixels into each output pixel and averages down");
  p = os::PlanResolutionScale(1920, 1080, 0.5);
  Chk(Near(p.samplesPerOutputPixel, 0.25) && !p.downsample && p.upsample, "scale 0.5 renders a quarter of the pixels and resamples up");
  p = os::PlanResolutionScale(1920, 1080, 1.0);
  Chk(Near(p.samplesPerOutputPixel, 1.0), "scale 1 renders one pixel per output pixel");
}
