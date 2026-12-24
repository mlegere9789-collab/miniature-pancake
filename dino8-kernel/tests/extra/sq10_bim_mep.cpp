// Tests of include/dino8/kernel/bim3_calc.h air distribution (Register rows D8-ARCHICAD-CENSUS-0353, D8-REVIT-CENSUS-0303): flow rate, velocity and
// diameter of a round duct, equivalent diameter of a rectangular duct, and the sizing of a round duct from a flow rate. Oracles: the continuity
// equation Q = v A with A = pi d^2 / 4, the Huebscher equivalent diameter De = 1.30 (ab)^0.625 / (a + b)^0.25 worked out outside the code, and a
// separate solution of the Colebrook equation written in Python for the sizing cases (dynamic pressure 0.5 x 1.204 x v^2, Darcy friction, air 1.204
// kg/m3, 1.825e-5 Pa s, roughness 0.09 mm), checked in the test against the explicit Haaland formula within 3 %.
#include <cmath>
#include <vector>

#include "dino8/kernel/bim3_calc.h"
#include "test_registry.h"

namespace {
namespace b3 = dino8::kernel::bim3;

bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }
constexpr double kPi = 3.14159265358979323846;

// Haaland's explicit friction factor, 1 / sqrt(f) = -1.8 log10((e / D / 3.7)^1.11 + 6.9 / Re), good to about 2 % against Colebrook.
double HaalandGradient(double q, double d, double eps, double rho, double mu) {
  const double v = q / (kPi * d * d / 4.0), re = rho * v * d / mu;
  const double s = -1.8 * std::log10(std::pow(eps / d / 3.7, 1.11) + 6.9 / re);
  return 1.0 / (s * s) / d * 0.5 * rho * v * v;
}

// D8-ARCHICAD-CENSUS-0353 (narrowed): the flow rate through a round duct is the volume moved per time, Q = v x pi d^2 / 4; the velocity of a given
// flow rate is Q / A; the diameter that carries Q at velocity v is sqrt(4 Q / (pi v)); halving the diameter at the same flow rate quadruples the
// velocity; two branches carrying Q2 and Q3 at the same velocity as the main need a main of diameter sqrt(d2^2 + d3^2); the dynamic pressure is
// 0.5 rho v^2; a rectangular duct a x b has the hydraulic diameter 2ab / (a + b) and the circular equivalent 1.30 (ab)^0.625 / (a + b)^0.25.
// 0.5 m3/s in d 0.4: A = 0.1256637 m2, v = 3.9788736 m/s; diameter for 4 m/s: 0.3989423 m; dynamic pressure 0.5 x 1.204 x 3.9788736^2 = 9.5305238 Pa;
// 300 x 200 mm: hydraulic 0.24 m, equivalent 0.2664068 m; branches 0.3 and 0.4 carry the same velocity as a main of 0.5 (3-4-5).
D8_EXTRA_TEST(Sq10MepFlowRateVelocityDiameter) {
  d8test::Check(Near(b3::CircleArea(0.4), 0.12566370614359174, 1e-15) && Near(b3::CircleArea(1.0), kPi / 4.0, 1e-15), "flow: the area of a 0.4 m duct is 0.1256637 m2");
  d8test::Check(Near(b3::VelocityRound(0.5, 0.4), 3.9788735772973833, 1e-12), "flow: 0.5 m3/s through a 0.4 m duct moves at 3.9789 m/s");
  d8test::Check(Near(b3::VelocityRound(0.5, 0.4) * b3::CircleArea(0.4), 0.5, 1e-15) && Near(b3::VelocityRound(0.5, 0.2), 4.0 * b3::VelocityRound(0.5, 0.4), 1e-12), "flow: Q = v A is recovered, and half the diameter quadruples the velocity");
  d8test::Check(Near(b3::DiameterForVelocity(0.5, 4.0), 0.3989422804014327, 1e-12) && Near(b3::VelocityRound(0.5, b3::DiameterForVelocity(0.5, 4.0)), 4.0, 1e-12), "flow: the diameter for 0.5 m3/s at 4 m/s is 0.39894 m and carries it at 4 m/s");
  d8test::Check(Near(b3::DiameterForVelocity(2.0, 5.0), 2.0 * b3::DiameterForVelocity(0.5, 5.0), 1e-12), "flow: four times the flow rate at the same velocity needs twice the diameter");
  const double main = std::sqrt(0.3 * 0.3 + 0.4 * 0.4);
  const double v = 6.0, q2 = v * b3::CircleArea(0.3), q3 = v * b3::CircleArea(0.4);
  d8test::Check(Near(main, 0.5, 1e-15) && Near(b3::DiameterForVelocity(q2 + q3, v), 0.5, 1e-12), "flow: branches of 0.3 and 0.4 m at 6 m/s add up to a main of 0.5 m at 6 m/s (continuity at the junction)");
  d8test::Check(Near(b3::DynamicPressure(1.204, 3.9788735772973833), 9.530523836357396, 1e-9) && b3::DynamicPressure(1.204, 0.0) == 0.0, "flow: the dynamic pressure at 3.9789 m/s in air is 9.5305 Pa, none at rest");
  d8test::Check(Near(b3::DynamicPressure(2.0, 3.0), 9.0, 1e-15) && Near(b3::DynamicPressure(1000.0, 2.0), 2000.0, 1e-12), "flow: 0.5 x 2 x 9 = 9, water at 2 m/s is 2000 Pa");
  d8test::Check(Near(b3::HydraulicDiameterRect(0.3, 0.2), 0.24, 1e-15) && Near(b3::HydraulicDiameterRect(0.25, 0.25), 0.25, 1e-15), "duct: hydraulic diameter of 300 x 200 mm is 0.24 m, of a square it is the side");
  d8test::Check(Near(b3::EquivalentDiameterRect(0.3, 0.2), 0.2664068470870339, 1e-12) && Near(b3::EquivalentDiameterRect(0.25, 0.25), 0.2732913349574573, 1e-12) && Near(b3::EquivalentDiameterRect(0.3, 0.2), b3::EquivalentDiameterRect(0.2, 0.3), 1e-15), "duct: the circular equivalent of 300 x 200 mm is 0.2664 m and of a 250 mm square 0.2733 m, symmetric in the sides");
}

// D8-REVIT-CENSUS-0303 (narrowed): a round duct is sized from the flow rate: by a velocity limit the smallest listed diameter with V <= Vmax
// (a velocity exactly at the limit passes) and by equal friction the smallest listed diameter whose friction gradient is at most the target; the
// result carries the exact diameter, the velocity and the friction of the chosen size; no listed size that is big enough gives no result.
// Q 0.5, Vmax 5: sizes 0.3 (7.07 m/s), 0.315 (6.42), 0.355 (5.05), 0.4 (3.98), 0.45, 0.5: the smallest with V <= 5 is 0.4, exact diameter 0.3568248.
// Equal friction 1.0 Pa/m (Colebrook, roughness 0.09 mm): exact diameter 0.3402535, so 0.355 is chosen (friction 0.8116 Pa/m); 0.315 would give 1.4626.
D8_EXTRA_TEST(Sq10MepRoundDuctSizing) {
  const b3::Fluid air;
  const std::vector<double> sizes = {0.3, 0.315, 0.355, 0.4, 0.45, 0.5};
  const b3::DuctSize a = b3::SizeRoundDuctVelocity(0.5, 5.0, air, 9e-5, sizes);
  d8test::Check(a.ok && Near(a.selected, 0.4, 1e-15) && Near(a.exact, 0.3568248232305542, 1e-12) && Near(a.velocity, 3.9788735772973833, 1e-12), "velocity sizing: 0.5 m3/s at 5 m/s limit selects 0.4 m (3.979 m/s), exact 0.35682 m");
  d8test::Check(Near(b3::SizeRoundDuctVelocity(0.5, 5.0, air, 9e-5, {0.5, 0.4, 0.3, 0.45, 0.355, 0.315}).selected, 0.4, 1e-15), "velocity sizing: the order of the list does not matter");
  d8test::Check(Near(b3::SizeRoundDuctVelocity(0.5, 4.0, air, 9e-5, sizes).selected, 0.4, 1e-15) && Near(b3::SizeRoundDuctVelocity(0.5, 3.9, air, 9e-5, sizes).selected, 0.45, 1e-15), "velocity sizing: a limit of 4 m/s still allows 0.4 m (3.979), 3.9 m/s needs 0.45 m (3.14 m/s)");
  d8test::Check(Near(b3::SizeRoundDuctVelocity(0.5, 3.9788735772973833, air, 9e-5, sizes).selected, 0.4, 1e-15), "velocity sizing: a velocity exactly at the limit passes");
  d8test::Check(Near(b3::SizeRoundDuctVelocity(0.5, 2.0, air, 9e-5, sizes).selected, 0.0, 1e-15) && !b3::SizeRoundDuctVelocity(0.5, 2.0, air, 9e-5, sizes).ok && !b3::SizeRoundDuctVelocity(5.0, 5.0, air, 9e-5, sizes).ok && !b3::SizeRoundDuctVelocity(0.5, 5.0, air, 9e-5, {}).ok, "velocity sizing refused: no listed size is large enough (0.5 m3/s at 2 m/s needs 0.5642 m), no sizes at all");
  d8test::Check(Near(b3::SizeRoundDuctVelocity(0.5, 5.0, air, 9e-5, sizes).friction, 0.4520209683450826, 1e-6) && Near(HaalandGradient(0.5, 0.4, 9e-5, air.rho, air.mu), a.friction, 0.03 * a.friction), "velocity sizing: the friction of the chosen 0.4 m duct is 0.452 Pa/m, within 3 % of the Haaland formula");

  // Laminar flow (Re 419): the gradient is the Hagen-Poiseuille value 32 mu v / d^2 = 4.6473e-4 Pa/m for 1 L/s in a 0.2 m pipe, whatever the roughness.
  d8test::Check(Near(b3::FrictionGradient(0.001, 0.2, air, 9e-5), 32.0 * air.mu * (0.001 / b3::CircleArea(0.2)) / (0.2 * 0.2), 1e-12) && Near(b3::FrictionGradient(0.001, 0.2, air, 9e-5), 4.647324338e-4, 1e-12) && Near(b3::FrictionGradient(0.001, 0.2, air, 1e-3), b3::FrictionGradient(0.001, 0.2, air, 9e-5), 1e-15), "friction: laminar flow follows the Poiseuille law 32 mu v / d^2, independent of the roughness");
  const b3::DuctSize f = b3::SizeRoundDuctEqualFriction(0.5, 1.0, air, 9e-5, sizes);
  d8test::Check(f.ok && Near(f.selected, 0.355, 1e-15) && Near(f.exact, 0.3402535281020701, 1e-6), "friction sizing: 1.0 Pa/m at 0.5 m3/s needs 0.3403 m exactly, the listed size 0.355 m is chosen");
  d8test::Check(Near(f.friction, 0.8116433496560764, 1e-6) && f.friction <= 1.0 && Near(f.velocity, 0.5 / b3::CircleArea(0.355), 1e-12) && Near(HaalandGradient(0.5, 0.355, 9e-5, air.rho, air.mu), f.friction, 0.03 * f.friction), "friction sizing: the chosen size has 0.8116 Pa/m, below the target, and agrees with the Haaland formula within 3 %");
  d8test::Check(HaalandGradient(0.5, 0.315, 9e-5, air.rho, air.mu) > 1.0 && HaalandGradient(0.5, 0.3402, 9e-5, air.rho, air.mu) * 0.97 < 1.0 + 0.03, "friction sizing: the next smaller size 0.315 m would exceed the target (Haaland 1.44 Pa/m)");
  d8test::Check(Near(b3::SizeRoundDuctEqualFriction(0.5, 1.0, air, 9e-5, {0.5, 0.355, 0.4, 0.3}).selected, 0.355, 1e-15), "friction sizing: the order of the list does not matter");
  d8test::Check(Near(b3::SizeRoundDuctEqualFriction(0.5, 0.46, air, 9e-5, sizes).selected, 0.4, 1e-15) && Near(b3::SizeRoundDuctEqualFriction(0.5, 0.45, air, 9e-5, sizes).selected, 0.45, 1e-15), "friction sizing: 0.4 m has 0.4520 Pa/m: a target of 0.46 allows it, a target of 0.45 needs 0.45 m");
  const double ex = 0.3402535281020701;  // the exact diameter for 1.0 Pa/m: a listed size just above it passes, one just below it does not
  d8test::Check(Near(b3::SizeRoundDuctEqualFriction(0.5, 1.0, air, 9e-5, {0.5, ex + 1e-4}).selected, ex + 1e-4, 1e-15) && Near(b3::SizeRoundDuctEqualFriction(0.5, 1.0, air, 9e-5, {0.5, ex - 1e-4}).selected, 0.5, 1e-15), "friction sizing: a size 0.1 mm above the exact diameter passes, one 0.1 mm below it is skipped");
  d8test::Check(!b3::SizeRoundDuctEqualFriction(0.5, 0.15, air, 9e-5, sizes).ok, "friction sizing refused: 0.5 m (0.1522 Pa/m) is the largest listed and still above 0.15");
  d8test::Check(!b3::SizeRoundDuctEqualFriction(0.5, 1.0, air, 9e-5, {0.2, 0.25}).ok && !b3::SizeRoundDuctEqualFriction(0.5, 1.0, air, 9e-5, {}).ok, "friction sizing refused: only too small sizes, or none");
  d8test::Check(b3::SizeRoundDuctEqualFriction(0.5, 1.0, air, 9e-5, sizes).selected > b3::SizeRoundDuctEqualFriction(0.2, 1.0, air, 9e-5, sizes).selected, "friction sizing: more flow needs a bigger duct at the same friction");
}
}  // namespace
