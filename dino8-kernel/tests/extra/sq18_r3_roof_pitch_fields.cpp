// SQ18 r3 test repair: the roof pitch value (degrees, rise per run, percent) and the roof plane of an eave that does not start at the origin.
//  * a pitch of d degrees has rise per run tan d and percent 100 tan d; a pitch typed as a percentage p is atan(p / 100) degrees; a pitch from rise and run is atan2(rise, run) degrees;
//    a vertical or non-finite pitch is invalid and carries zeros.
//  * the plane through the eave (x1, y1) - (x2, y2) rises by rise_per_run per unit of plan distance from that line: the distance is measured from the eave line, not from the origin.
//  * the normal of an invalid plane is the zero vector and its elevation is NaN.
//
// Oracle (closed forms): tan 30 degrees = 1 / sqrt 3, tan 45 degrees = 1, atan(0.5) = 26.565051177 degrees (tan 26.565 = 0.5), atan2(3, 4) = 36.8698976 degrees (the 3-4-5 triangle:
// sin = 3/5, tan = 3/4). Eave (2,1) - (5,5) has length 5 and direction (3,4)/5, its left normal is (-4, 3)/5; the point (2,1) + d (-4,3)/5 is at distance d from the eave.
#include <cmath>

#include "dino8/kernel/arch_calc.h"
#include "test_registry.h"

namespace {
const double kPi = 3.14159265358979323846;
bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }
}  // namespace

D8_EXTRA_TEST(Sq18R3RoofPitchCarriesDegreesRisePerRunAndPercent) {
  using namespace dino8::kernel;
  const RoofPitch p30 = PitchFromDegrees(30.0);
  d8test::Check(p30.valid && Near(p30.degrees, 30.0, 1e-12) && Near(p30.rise_per_run, 1.0 / std::sqrt(3.0), 1e-12) && Near(p30.percent, 100.0 / std::sqrt(3.0), 1e-10), "30 degrees: tan = 1/sqrt 3, percent 57.735");
  const RoofPitch m45 = PitchFromDegrees(-45.0);
  d8test::Check(m45.valid && Near(m45.degrees, -45.0, 1e-12) && Near(m45.rise_per_run, -1.0, 1e-12) && Near(m45.percent, -100.0, 1e-10), "-45 degrees: rise per run -1, percent -100");
  const RoofPitch pc = PitchFromPercent(50.0);
  d8test::Check(pc.valid && Near(pc.rise_per_run, 0.5, 1e-12) && Near(pc.percent, 50.0, 1e-10) && Near(std::tan(pc.degrees * kPi / 180.0), 0.5, 1e-12) && Near(pc.degrees, 26.565051177078, 1e-9),
                "50 percent: rise per run 0.5, 26.565 degrees");
  const RoofPitch rr = PitchFromRiseRun(3.0, 4.0);
  d8test::Check(rr.valid && Near(rr.rise_per_run, 0.75, 1e-12) && Near(rr.percent, 75.0, 1e-10) && Near(rr.degrees, 36.869897645844, 1e-9), "rise 3 over run 4: 0.75, 75 percent, 36.8699 degrees");
  // a run of one unit or less is a run: rise 0.5 over run 0.5 is 45 degrees (100 percent), rise 0.25 over run 1 is atan(0.25) = 14.0362 degrees
  const RoofPitch short_run = PitchFromRiseRun(0.5, 0.5), unit_run = PitchFromRiseRun(0.25, 1.0);
  d8test::Check(short_run.valid && Near(short_run.degrees, 45.0, 1e-9) && Near(short_run.percent, 100.0, 1e-9) && unit_run.valid && Near(unit_run.degrees, 14.036243467926, 1e-9) && Near(unit_run.rise_per_run, 0.25, 1e-12),
                "rise 0.5 over run 0.5 is 45 degrees and rise 0.25 over run 1 is 14.0362 degrees: a run of one unit or less is a run");
  const RoofPitch zero = PitchFromDegrees(0.0);
  d8test::Check(zero.valid && zero.degrees == 0.0 && zero.rise_per_run == 0.0 && zero.percent == 0.0, "a flat roof: 0 degrees, 0 rise, 0 percent");
  const RoofPitch vertical = PitchFromDegrees(90.0), nan = PitchFromDegrees(std::nan("")), norun = PitchFromRiseRun(1.0, 0.0);
  d8test::Check(!vertical.valid && vertical.degrees == 0.0 && vertical.rise_per_run == 0.0 && vertical.percent == 0.0 && !nan.valid && nan.degrees == 0.0 && !norun.valid, "a vertical, NaN or run-less pitch is invalid and carries zeros");
}

D8_EXTRA_TEST(Sq18R3RoofPlaneMeasuresFromTheEaveLineNotTheOrigin) {
  using namespace dino8::kernel;
  const ArchPt2 a{2, 1}, b{5, 5};
  const RoofPlane left = RoofPlaneFromPitch(a, b, 3.0, PitchFromRiseRun(1.0, 2.0));  // rise 0.5 per unit
  // left normal (-0.8, 0.6): the point at distance d is (2 - 0.8 d, 1 + 0.6 d) with z = 3 + 0.5 d
  d8test::Check(left.valid && Near(RoofPlaneElevationAt(left, 2 - 0.8 * 2, 1 + 0.6 * 2), 4.0) && Near(RoofPlaneElevationAt(left, 2 - 0.8 * 3, 1 + 0.6 * 3), 4.5) && Near(RoofPlaneElevationAt(left, 5, 5), 3.0) &&
                    Near(RoofPlaneElevationAt(left, 2, 1), 3.0) && Near(RoofPlaneElevationAt(left, 2 + 0.8 * 2, 1 - 0.6 * 2), 2.0),
                "eave (2,1)-(5,5), rise 0.5: z = 4 two units to the left of the eave, 4.5 at three, 3 on it (both end points), 2 two units to the right");
  const RoofPlane right = RoofPlaneFromPitch(a, b, 3.0, PitchFromRiseRun(1.0, 2.0), false);
  d8test::Check(right.valid && Near(RoofPlaneElevationAt(right, 2 + 0.8 * 2, 1 - 0.6 * 2), 4.0) && Near(RoofPlaneElevationAt(right, 2 - 0.8 * 2, 1 + 0.6 * 2), 2.0), "rising to the right: 4 two units to the right of the eave");
  // the normal: (-rise ux, -rise uy, 1)/sqrt(1 + rise^2) with u = (-0.8, 0.6), rise 0.5: (0.4, -0.3, 1) / sqrt(1.25)
  double n[3] = {9, 9, 9};
  RoofPlaneNormal(left, n);
  const double k = 1.0 / std::sqrt(1.25);
  d8test::Check(Near(n[0], 0.4 * k, 1e-12) && Near(n[1], -0.3 * k, 1e-12) && Near(n[2], k, 1e-12) && Near(n[0] * n[0] + n[1] * n[1] + n[2] * n[2], 1.0, 1e-12), "the unit normal is (0.4, -0.3, 1) / sqrt 1.25");
  const RoofPlane none = RoofPlaneFromPitch({1, 1}, {1, 1}, 3.0, PitchFromDegrees(30.0));
  double z[3] = {9, 9, 9};
  RoofPlaneNormal(none, z);
  d8test::Check(!none.valid && z[0] == 0.0 && z[1] == 0.0 && z[2] == 0.0 && std::isnan(RoofPlaneElevationAt(none, 1, 2)), "an invalid plane has the zero normal and NaN elevations");
}
