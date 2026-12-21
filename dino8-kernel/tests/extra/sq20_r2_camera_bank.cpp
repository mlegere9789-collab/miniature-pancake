// SQ20 repair squad r2: extra assertions for D8-RHINO-REQ-0027 (camera look-at, roll and automatic banking). Oracle written before reading the code:
// a vehicle on a circle of radius R at travel speed v leans by tan(bank) = v^2 / (R g) whatever the parameter the path is written in (the curvature of the circle
// is 1/R for every parametrisation), right turn positive. (A) a circle written with the parameter squared, theta = 0.1 u^2, has a parameter speed that changes
// with u and a tangential acceleration, so the unit tangent must be normalised by the true speed: R = 40, v = 12 gives atan(144 / (40 g)) = 20.15 degrees,
// negative for the mirrored path. (B) a keyed orbit through the rig with a tight radius (R = 20, one revolution in 8 s, a key every 0.1 s, smooth keys) at 15 m/s
// banks atan(225 / (20 g)) = 48.9 degrees; the rig has to estimate the second derivative with a step small against the key spacing, so it stays within 0.5 degrees (a step of 1 s would be 4.4 degrees off).
// (C) the roll of the rig adds to the manual roll track. (D) Looking straight down gives no horizon, banking is 0 there.
#include <cmath>
#include <functional>
#include <string>

#include "dino8/kernel/outscape_anim.h"
#include "test_registry.h"

namespace {
namespace os = dino8::kernel::outscape;
constexpr double kPiR2 = 3.14159265358979323846;
constexpr double kGR2 = 9.80665;
double DegR2(double r) { return r * 180.0 / kPiR2; }
}  // namespace

D8_EXTRA_TEST(Sq20R2AutoBankIsIndependentOfTheParameterSpeedOfThePath) {
  const double R = 40.0, v = 12.0;
  const double want = DegR2(std::atan(v * v / (R * kGR2)));
  auto right = [&](double u) { const double th = 0.1 * u * u; return os::Pt3{R * std::cos(th), -R * std::sin(th), 0.0}; };
  auto left = [&](double u) { const double th = 0.1 * u * u; return os::Pt3{R * std::cos(th), R * std::sin(th), 0.0}; };
  for (double u : {1.0, 2.0, 3.5}) {
    d8test::Check(std::fabs(DegR2(os::AutoBankRoll(right, u, v)) - want) < 0.02, "a circle traced with a changing parameter speed banks the closed-form angle to the right");
    d8test::Check(std::fabs(DegR2(os::AutoBankRoll(left, u, v)) + want) < 0.02, "the mirrored circle banks the same angle to the left");
  }
  // a circle traced at constant speed 3 (theta = 0.075 u): same lean
  auto fast = [&](double u) { return os::Pt3{R * std::cos(0.075 * u), -R * std::sin(0.075 * u), 0.0}; };
  d8test::Check(std::fabs(DegR2(os::AutoBankRoll(fast, 2.0, v)) - want) < 0.02, "a circle traced at parameter speed 3 banks the same angle");
}

D8_EXTRA_TEST(Sq20R2KeyedTightOrbitBanksWithinTheClosedFormThroughTheRig) {
  os::CameraRig orbit;
  const double R = 20.0, period = 8.0;
  for (int i = 0; i <= 80; ++i) {
    const double t = 0.1 * i, th = 2.0 * kPiR2 * t / period;
    os::InsertKey(orbit.position[0], t, R * std::cos(th), os::KeyInterp::Smooth);
    os::InsertKey(orbit.position[1], t, -R * std::sin(th), os::KeyInterp::Smooth);
    os::InsertKey(orbit.position[2], t, 2.0, os::KeyInterp::Smooth);
    os::InsertKey(orbit.target[0], t, 0.0);
    os::InsertKey(orbit.target[1], t, 0.0);
    os::InsertKey(orbit.target[2], t, 4.0);
  }
  orbit.bankSpeed = 15.0;
  orbit.autoBank = true;
  const double want = std::atan(225.0 / (R * kGR2));
  double worst = 0.0;
  for (double t : {1.37, 2.9, 4.1, 5.55, 6.78}) worst = std::max(worst, std::fabs(DegR2(os::RigRoll(orbit, t) - want)));
  d8test::Check(worst < 0.5, ("keyed tight orbit: rig bank within 0.5 degrees of atan(v^2/(R g)), worst " + std::to_string(worst)).c_str());
  // the manual roll track adds to the bank
  os::InsertKey(orbit.roll, 0.0, 0.1);
  os::InsertKey(orbit.roll, 8.0, 0.1);
  double worst2 = 0.0;
  for (double t : {1.37, 4.1, 6.78}) worst2 = std::max(worst2, std::fabs(DegR2(os::RigRoll(orbit, t) - want - 0.1)));
  d8test::Check(worst2 < 0.5, "the manual roll track 0.1 rad adds to the automatic bank");
}
