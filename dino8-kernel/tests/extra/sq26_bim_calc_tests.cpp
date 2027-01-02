// SQ26 bim: space loads (D8-REVIT-CENSUS-0473), rotating elements (D8-REVIT-MODIFY-0007), cutting a spline into beams (D8-GH-SPLITB-1601) and OSM massing
// (D8-GH-ELK-7504); include/dino8/kernel/sq26_bim_calc.h, src/sq26_bim_calc.cpp. Oracles are hand worked in the comments before the checks.
#include <cmath>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/sq26_bim_calc.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel;

bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }
bool V(const FrV3& p, double x, double y, double z, double tol = 1e-9) { return Near(p.x, x, tol) && Near(p.y, y, tol) && Near(p.z, z, tol); }
const double kPi = 3.14159265358979323846;

EnvelopeElement El(double area, double u, double f, double g, double irr) {
  EnvelopeElement e;
  e.area = area;
  e.u_value = u;
  e.temp_factor = f;
  e.solar_aperture = g;
  e.solar_irradiance = irr;
  return e;
}
}  // namespace

// D8-REVIT-CENSUS-0473: "calculates peak heating and cooling loads of spaces" (steady state, EN 12831 form; sums over spaces).
// Space 1: wall 30 m2 U 0.3, window 6 m2 U 1.4 g 0.6 irradiance 400, floor on ground 25 m2 U 0.25 factor 0.5. Volume 75 m3, 0.5 air changes/h, rho cp 1200.
// UA = 0.3 x 30 + 1.4 x 6 + 0.25 x 25 x 0.5 = 9 + 8.4 + 3.125 = 20.525 W/K. Hv = 1200 x 0.5 x 75/3600 = 12.5 W/K. Heating 20 C in, -10 C out (30 K):
// transmission 615.75, ventilation 375, load 990.75 W. Cooling 24 C in, 32 C out (8 K): transmission 164.2, ventilation 100, solar 6 x 0.6 x 400 = 1440, internal
// 500: load 2204.2 W. Space 2: 10 m2 U 0.5, 30 m3, 1 change/h: UA 5, Hv 10: heating 15 x 30 = 450, cooling transmission 40, ventilation 80, load 120.
// Sums: heating 1440.75, cooling 2324.2, coefficient 33.025 + 15 = 48.025. Outdoor 25 C against indoor 20 C: transmission -102.625 W, the load is 0, not negative.
// Cooling with outdoor 10 C, indoor 24 C (-14 K): transmission -287.35, ventilation -175, plus 1440 + 500 = 1477.65; without solar and internal gains -462.35 -> 0.
D8_EXTRA_TEST(Sq26SpaceLoadsHeatingAndCooling) {
  SpaceLoadInput s1;
  s1.elements = {El(30, 0.3, 1.0, 0.0, 0.0), El(6, 1.4, 1.0, 0.6, 400.0), El(25, 0.25, 0.5, 0.0, 0.0)};
  s1.volume = 75.0;
  s1.air_change_rate = 0.5;
  s1.internal_gains = 500.0;
  const SpaceLoads a = ComputeSpaceLoads(s1);
  d8test::Check(a.ok && Near(a.heat_loss_coefficient, 33.025) && Near(a.transmission_heating, 615.75) && Near(a.ventilation_heating, 375.0) && Near(a.heating_load, 990.75), "loads: UA 20.525 + Hv 12.5 = 33.025 W/K, heating 615.75 + 375 = 990.75 W");
  d8test::Check(Near(a.transmission_cooling, 164.2) && Near(a.ventilation_cooling, 100.0) && Near(a.solar_gain, 1440.0) && Near(a.cooling_load, 2204.2), "loads: cooling 164.2 + 100 + 1440 solar + 500 internal = 2204.2 W");
  SpaceLoadInput s2;
  s2.elements = {El(10, 0.5, 1.0, 0.0, 0.0)};
  s2.volume = 30.0;
  s2.air_change_rate = 1.0;
  const SpaceLoads b = ComputeSpaceLoads(s2);
  d8test::Check(b.ok && Near(b.heating_load, 450.0) && Near(b.transmission_cooling, 40.0) && Near(b.ventilation_cooling, 80.0) && Near(b.cooling_load, 120.0) && b.solar_gain == 0.0, "loads: second space heating 450 W, cooling 120 W");
  const SpaceLoads sum = SumSpaceLoads({s1, s2});
  d8test::Check(sum.ok && Near(sum.heating_load, 1440.75) && Near(sum.cooling_load, 2324.2) && Near(sum.heat_loss_coefficient, 48.025) && Near(sum.solar_gain, 1440.0), "loads: the sum over both spaces: heating 1440.75, cooling 2324.2, 48.025 W/K");
  d8test::Check(Near(sum.transmission_heating, 615.75 + 150.0) && Near(sum.ventilation_heating, 375.0 + 300.0) && Near(sum.transmission_cooling, 164.2 + 40.0) && Near(sum.ventilation_cooling, 100.0 + 80.0), "loads: every component of the sum adds up");
  SpaceLoadInput warm = s1;
  warm.heating_outdoor = 25.0;
  const SpaceLoads w = ComputeSpaceLoads(warm);
  d8test::Check(w.ok && Near(w.transmission_heating, -102.625) && Near(w.heating_load, 0.0) && w.heating_load >= 0.0, "loads: an outdoor design temperature above the indoor one leaves a heating load of 0, not a negative one");
  SpaceLoadInput cold = s1;
  cold.cooling_outdoor = 10.0;
  const SpaceLoads c = ComputeSpaceLoads(cold);
  d8test::Check(c.ok && Near(c.transmission_cooling, -287.35) && Near(c.ventilation_cooling, -175.0) && Near(c.cooling_load, 1477.65), "loads: cooling with a cold outdoor design temperature keeps the negative transmission and ventilation terms (1477.65)");
  cold.internal_gains = 0.0;
  cold.elements[1].solar_irradiance = 0.0;
  const SpaceLoads z = ComputeSpaceLoads(cold);
  d8test::Check(z.ok && Near(z.cooling_load, 0.0) && z.cooling_load >= 0.0 && Near(z.transmission_cooling + z.ventilation_cooling, -462.35), "loads: a net cooling loss is a cooling load of 0");
  SpaceLoadInput rc = s1;
  rc.rho_cp = 1000.0;
  d8test::Check(Near(ComputeSpaceLoads(rc).ventilation_heating, 1000.0 * 0.5 * 75.0 / 3600.0 * 30.0), "loads: rho cp is a parameter (1000 J/m3K gives 312.5 W)");
  SpaceLoadInput none;
  const SpaceLoads empty = ComputeSpaceLoads(none);
  d8test::Check(empty.ok && empty.heating_load == 0.0 && empty.cooling_load == 0.0 && empty.heat_loss_coefficient == 0.0, "loads: an empty space has no loads");
  // refusals
  const SpaceLoadInput base = s1;
  SpaceLoadInput bad[10] = {base, base, base, base, base, base, base, base, base, base};
  bad[0].elements[0].area = -1;
  bad[1].elements[0].u_value = -0.1;
  bad[2].elements[0].temp_factor = 1.1;
  bad[3].elements[1].solar_aperture = 1.1;
  bad[4].elements[1].solar_irradiance = -5;
  bad[5].volume = -1;
  bad[6].air_change_rate = -0.1;
  bad[7].internal_gains = -1;
  bad[8].rho_cp = -1;
  bad[9].elements[0].temp_factor = -0.1;
  bool refused = true;
  for (const SpaceLoadInput& x : bad) refused = refused && !ComputeSpaceLoads(x).ok && !ComputeSpaceLoads(x).error.empty();
  d8test::Check(refused, "loads refused: negative area, U value, irradiance, volume, air change rate, gains or rho cp; temperature factor or g value outside 0..1");
  SpaceLoadInput edge = base;
  edge.elements[0].temp_factor = 0.0;
  edge.elements[1].solar_aperture = 1.0;
  edge.elements[2].temp_factor = 1.0;
  d8test::Check(ComputeSpaceLoads(edge).ok, "loads: a temperature factor of 0 and a g value of 1 are inside the range");
  const SpaceLoads bs = SumSpaceLoads({s1, bad[5], s2});
  d8test::Check(!bs.ok && bs.error.find("space 1") != std::string::npos, "loads: a failing space is named by its index in the sum");
}

// D8-REVIT-MODIFY-0007: "Rotate selected elements around a centre by an angle with optional copy."
// Centre (1, 1). Element 1 at (3, 1, 5), heading 10; element 2 an outline (1, 3, 0), (1, 1, 2), heading 350. 90 degrees: (2, 0) -> (0, 2) gives (1, 3, 5); outline
// (0, 2) -> (-2, 0) gives (-1, 1, 0) and (0, 0) -> (1, 1, 2); headings 100 and 440 mod 360 = 80. -90: (2, 0) -> (0, -2) gives (1, -1, 5), heading 10 - 90 = 280.
// 180: (-1, 1, 5). 45: (2, 0) -> (sqrt2, sqrt2). 360 and 0: unchanged.
D8_EXTRA_TEST(Sq26RotateElementsCentreAngleAndCopy) {
  RotElement e1;
  e1.id = 1;
  e1.points = {{3, 1, 5}};
  e1.heading_deg = 10;
  RotElement e2;
  e2.id = 2;
  e2.points = {{1, 3, 0}, {1, 1, 2}};
  e2.heading_deg = 350;
  const std::vector<RotElement> sel = {e1, e2};
  const RotateResult r = RotateElements(sel, 1.0, 1.0, 90.0, false);
  d8test::Check(r.ok && r.rotated == 2 && r.elements.size() == 2 && r.elements[0].id == 1 && r.elements[1].id == 2, "rotate: two elements, same ids and order, no copy");
  d8test::Check(r.elements.size() == 2 && r.elements[0].points.size() == 1 && V(r.elements[0].points[0], 1, 3, 5) && Near(r.elements[0].heading_deg, 100.0), "rotate 90: (3, 1, 5) -> (1, 3, 5), z kept, heading 100");
  d8test::Check(r.elements.size() == 2 && r.elements[1].points.size() == 2 && V(r.elements[1].points[0], -1, 1, 0) && V(r.elements[1].points[1], 1, 1, 2) && Near(r.elements[1].heading_deg, 80.0), "rotate 90: the outline goes to (-1, 1, 0) and (1, 1, 2), heading 440 wraps to 80");
  d8test::Check(V(sel[0].points[0], 3, 1, 5) && sel[0].heading_deg == 10.0, "rotate: the selection passed in is not modified");
  const RotateResult m = RotateElements(sel, 1.0, 1.0, -90.0, false);
  d8test::Check(m.ok && V(m.elements[0].points[0], 1, -1, 5) && Near(m.elements[0].heading_deg, 280.0), "rotate -90 is clockwise: (3, 1) -> (1, -1), heading 280");
  const RotateResult h = RotateElements(sel, 1.0, 1.0, 180.0, false);
  d8test::Check(h.ok && V(h.elements[0].points[0], -1, 1, 5) && Near(h.elements[0].heading_deg, 190.0), "rotate 180: (3, 1) -> (-1, 1)");
  const RotateResult q = RotateElements(sel, 1.0, 1.0, 45.0, false);
  d8test::Check(q.ok && V(q.elements[0].points[0], 1 + std::sqrt(2.0), 1 + std::sqrt(2.0), 5) && Near(q.elements[0].heading_deg, 55.0), "rotate 45: (3, 1) -> (1 + sqrt 2, 1 + sqrt 2)");
  const RotateResult f = RotateElements(sel, 1.0, 1.0, 360.0, false);
  const RotateResult z = RotateElements(sel, 1.0, 1.0, 0.0, false);
  d8test::Check(f.ok && V(f.elements[0].points[0], 3, 1, 5, 1e-12) && Near(f.elements[0].heading_deg, 10.0) && z.ok && V(z.elements[1].points[1], 1, 1, 2, 1e-15) && Near(z.elements[1].heading_deg, 350.0), "rotate: 360 and 0 degrees leave positions and headings unchanged");
  // 45 degrees about (1, 1): the outline point (1, 3) is (0, 2) from the centre -> (-1.41421356, 1.41421356) -> (-0.41421356, 2.41421356); (1, 1, 2) is the centre and stays
  const RotateResult q2 = RotateElements(sel, 1.0, 1.0, 45.0, false);
  d8test::Check(q2.ok && V(q2.elements[1].points[0], 1 - std::sqrt(2.0), 1 + std::sqrt(2.0), 0) && V(q2.elements[1].points[1], 1, 1, 2) && Near(q2.elements[1].heading_deg, 35.0), "rotate 45: the outline point (1, 3) goes to (1 - sqrt 2, 1 + sqrt 2), the centre stays, heading 350 + 45 = 395 wraps to 35");
  // 30 degrees: (3, 1) is (2, 0) -> (1 + 2 cos 30, 1 + 2 sin 30) = (2.7320508, 2); (1, 3) is (0, 2) -> (1 - 2 sin 30, 1 + 2 cos 30) = (0, 2.7320508)
  const RotateResult t30 = RotateElements(sel, 1.0, 1.0, 30.0, false);
  d8test::Check(t30.ok && V(t30.elements[0].points[0], 1 + std::sqrt(3.0), 2.0, 5) && V(t30.elements[1].points[0], 0.0, 1 + std::sqrt(3.0), 0), "rotate 30: (3, 1) -> (2.7320508, 2) and (1, 3) -> (0, 2.7320508)");
  const RotateResult t180 = RotateElements(sel, 1.0, 1.0, 180.0, false);
  d8test::Check(t180.ok && V(t180.elements[1].points[0], 1.0, -1.0, 0) && V(t180.elements[1].points[1], 1.0, 1.0, 2) && Near(t180.elements[1].heading_deg, 170.0), "rotate 180: (1, 3) -> (1, -1), heading 530 wraps to 170");
  const RotateResult t10 = RotateElements(sel, 1.0, 1.0, 10.0, false);
  d8test::Check(t10.ok && Near(t10.elements[1].heading_deg, 0.0) && t10.elements[1].heading_deg >= 0.0 && t10.elements[1].heading_deg < 1e-9, "rotate 10: heading 350 + 10 = 360 is 0, not 360");
  const RotateResult big = RotateElements(sel, 1.0, 1.0, -400.0, false);
  d8test::Check(big.ok && Near(big.elements[0].heading_deg, 330.0) && Near(big.elements[1].heading_deg, 310.0), "rotate -400: headings 10 - 400 = -390 -> 330 and 350 - 400 = -50 -> 310");
  const RotateResult off = RotateElements(sel, 0.0, 0.0, 90.0, false);
  d8test::Check(off.ok && V(off.elements[0].points[0], -1, 3, 5), "rotate about the origin: (3, 1) -> (-1, 3) (the centre matters)");
  const RotateResult cp = RotateElements(sel, 1.0, 1.0, 90.0, true, 500);
  d8test::Check(cp.ok && cp.rotated == 2 && cp.elements.size() == 4, "rotate with copy: originals plus two copies");
  d8test::Check(cp.elements.size() == 4 && cp.elements[0].id == 1 && V(cp.elements[0].points[0], 3, 1, 5) && cp.elements[1].id == 2 && V(cp.elements[1].points[0], 1, 3, 0) && cp.elements[0].heading_deg == 10.0, "rotate with copy: the originals stay where they were");
  d8test::Check(cp.elements.size() == 4 && cp.elements[2].id == 500 && cp.elements[3].id == 501 && V(cp.elements[2].points[0], 1, 3, 5) && V(cp.elements[3].points[0], -1, 1, 0) && Near(cp.elements[2].heading_deg, 100.0), "rotate with copy: the copies get ids 500 and 501 in selection order and carry the rotation");
  d8test::Check(RotateElements(sel, 1.0, 1.0, 90.0, true).elements[2].id == 1000, "rotate with copy: the default first copy id is 1000");
  const RotateResult clash = RotateElements(sel, 1.0, 1.0, 90.0, true, 2);
  d8test::Check(!clash.ok && !clash.error.empty() && clash.elements.empty(), "rotate with copy: a copy id equal to a selected id is refused");
  d8test::Check(RotateElements(sel, 1.0, 1.0, 90.0, false, 2).ok, "rotate without copy: the first copy id is not used, so no clash");
  d8test::Check(RotateElements(sel, 1.0, 1.0, 90.0, true, 3).ok && !RotateElements(sel, 1.0, 1.0, 90.0, true, 1).ok, "rotate with copy: ids 3 and 4 are free, id 1 is taken");
  const double nan = std::nan("");
  d8test::Check(!RotateElements(sel, 1.0, 1.0, nan, false).ok && !RotateElements(sel, nan, 1.0, 10.0, false).ok && !RotateElements(sel, 1.0, nan, 10.0, false).ok && !RotateElements(sel, 1.0, 1.0, INFINITY, false).ok, "rotate: a non-finite angle or centre is refused");
  const RotateResult bad_angle = RotateElements(sel, 1.0, 1.0, nan, true, 500);
  d8test::Check(!bad_angle.ok && !bad_angle.error.empty() && bad_angle.elements.empty() && bad_angle.rotated == 0 && bad_angle.error != clash.error, "rotate: a refusal carries its message, returns no elements and rotates nothing");
  d8test::Check(!RotateElements(sel, 1.0, 1.0, 90.0, true, 0).ok && !RotateElements(sel, 1.0, 1.0, 90.0, true, 1).ok && RotateElements(sel, 1.0, 1.0, 90.0, true, 3).ok, "rotate with copy: a clash at the last copy id (ids 0 and 1 against 1 and 2) is found too");
  const RotateResult none = RotateElements({}, 1.0, 1.0, 90.0, true);
  d8test::Check(none.ok && none.rotated == 0 && none.elements.empty(), "rotate: an empty selection rotates nothing");
}

// D8-GH-SPLITB-1601: "converting splines (curved curves) into beam elements, which needs a rule for cutting the curve into straight segments."
// Rule: fewest equal-parameter segments whose chords stay within a tolerance. Circle arc of radius r and angle th cut into n pieces: the largest deviation is the
// sagitta r (1 - cos(th/(2n))). Quarter circle r = 5, tolerance 0.01: n = 12 gives 0.010705 (too much), n = 13 gives 0.009122: 13 segments, chords 2 r sin(th/(2n)) =
// 0.603785. Half circle r = 1: n = 2 gives 1 - cos(pi/4) = 0.2928932188: tolerance 0.2928932 needs 3 segments, 0.2928933 needs 2, 0.999 needs 2 and 1.0 needs 1.
// Full circle r = 1, tolerance 0.01: n = 22 gives 0.010179, n = 23 gives 0.009314: 23 beams, first and last point merge: 23 nodes.
namespace {
FrV3 Arc(double r, double th, double t) { return {r * std::cos(th * t), r * std::sin(th * t), 0.0}; }
// independent reference: largest distance of 400 samples per segment from the chord segment, for n equal-parameter segments
double Dense(const std::function<FrV3(double)>& f, int n) {
  double worst = 0;
  for (int k = 0; k < n; ++k) {
    const FrV3 a = f(double(k) / n), b = f(double(k + 1) / n);
    const double ux = b.x - a.x, uy = b.y - a.y, uz = b.z - a.z, l2 = ux * ux + uy * uy + uz * uz;
    for (int i = 1; i < 400; ++i) {
      const FrV3 p = f((k + i / 400.0) / n);
      double u = l2 > 0 ? ((p.x - a.x) * ux + (p.y - a.y) * uy + (p.z - a.z) * uz) / l2 : 0;
      u = u < 0 ? 0 : (u > 1 ? 1 : u);
      const double dx = p.x - a.x - u * ux, dy = p.y - a.y - u * uy, dz = p.z - a.z - u * uz;
      worst = std::fmax(worst, std::sqrt(dx * dx + dy * dy + dz * dz));
    }
  }
  return worst;
}
}  // namespace

D8_EXTRA_TEST(Sq26SplineCutIntoBeams) {
  auto quarter = [](double t) { return Arc(5.0, kPi / 2, t); };
  const CurveCut q = CutCurve(quarter, 0.01);
  d8test::Check(q.ok && q.segments == 13 && q.points.size() == 14, "cut: a quarter circle of radius 5 within 0.01 takes 13 segments (12 give 0.0107)");
  bool on = q.points.size() == 14;
  for (size_t k = 0; on && k < q.points.size(); ++k) on = V(q.points[k], 5.0 * std::cos(kPi / 2 * k / 13.0), 5.0 * std::sin(kPi / 2 * k / 13.0), 0.0, 1e-12);
  d8test::Check(on, "cut: the 14 points lie on the curve at the equal parameters k/13, first (5, 0) and last (0, 5)");
  d8test::Check(CutCurve(quarter, 0.01071).segments == 12 && CutCurve(quarter, 0.0107).segments == 13 && CutCurve(quarter, 0.00913).segments == 13 && CutCurve(quarter, 0.00912).segments == 14, "cut: the segment count follows the tolerance exactly (0.01071 -> 12, 0.0107 -> 13, 0.00913 -> 13, 0.00912 -> 14)");
  auto half = [](double t) { return Arc(1.0, kPi, t); };
  d8test::Check(CutCurve(half, 0.2928932).segments == 3 && CutCurve(half, 0.2928933).segments == 2 && CutCurve(half, 0.999).segments == 2 && CutCurve(half, 1.0).segments == 1 && CutCurve(half, 5.0).segments == 1, "cut: half circle 3 / 2 / 2 / 1 / 1 segments around the sagitta 0.2928932188 and the radius");
  auto line = [](double t) { return FrV3{2.0 * t, 3.0 * t, 6.0 * t}; };
  const CurveCut ln = CutCurve(line, 1e-12);
  d8test::Check(ln.ok && ln.segments == 1 && ln.points.size() == 2 && V(ln.points[0], 0, 0, 0) && V(ln.points[1], 2, 3, 6), "cut: a straight curve is one segment whatever the tolerance");
  // the same quarter circle in the other coordinate planes: the deviation is measured in all three coordinates
  auto quarter_xz = [](double t) { return FrV3{5.0 * std::cos(kPi / 2 * t), 0.0, 5.0 * std::sin(kPi / 2 * t)}; };
  auto quarter_yz = [](double t) { return FrV3{0.0, 5.0 * std::cos(kPi / 2 * t), 5.0 * std::sin(kPi / 2 * t)}; };
  d8test::Check(CutCurve(quarter_xz, 0.01).segments == 13 && CutCurve(quarter_yz, 0.01).segments == 13 && CutCurve(quarter_xz, 0.01071).segments == 12 && CutCurve(quarter_yz, 0.0107).segments == 13, "cut: quarter circles in the XZ and YZ planes need the same 13 segments (12 at 0.01071)");
  // a tent: (0,0), (1,1), (2,0) as one curve, the apex at parameter 0.5 is a sample point of the single segment; its distance from the chord is exactly 1
  auto tent = [](double t) { return FrV3{2.0 * t, 1.0 - std::fabs(2.0 * t - 1.0), 0.0}; };
  d8test::Check(CutCurve(tent, 1.0).segments == 1 && CutCurve(tent, 0.999999).segments == 2 && CutCurve(tent, 0.5).segments == 2 && CutCurve(tent, 2.0).segments == 1, "cut: a deviation exactly equal to the tolerance fits (tolerance 1.0: one segment; just below: two)");
  d8test::Check(CutCurve(line, 0.001, 1).ok && CutCurve(line, 0.001, 1).segments == 1, "cut: a cap of 1 is enough for a straight curve");
  // brute-force oracle on curves without a closed form: a cubic Bezier S curve and a helix
  auto bez = [](double t) {
    const double u = 1 - t;
    return FrV3{u * u * u * 0 + 3 * u * u * t * 2 + 3 * u * t * t * 4 + t * t * t * 6, 3 * u * u * t * 4 + 3 * u * t * t * -4, 0.0};
  };
  auto helix = [](double t) { return FrV3{std::cos(4 * kPi * t), std::sin(4 * kPi * t), 3.0 * t}; };
  for (int variant = 0; variant < 2; ++variant) {
    const std::function<FrV3(double)> f = variant == 0 ? std::function<FrV3(double)>(bez) : std::function<FrV3(double)>(helix);
    const double tol = variant == 0 ? 0.05 : 0.02;
    const CurveCut c = CutCurve(f, tol);
    const int n = c.segments;
    d8test::Check(c.ok && n >= 2 && Dense(f, n) <= tol * 1.02, variant == 0 ? "cut: the Bezier S curve within 0.05: a dense check of the chosen cut stays within the tolerance" : "cut: the helix within 0.02: a dense check of the chosen cut stays within the tolerance");
    d8test::Check(c.ok && n >= 2 && Dense(f, n - 1) > tol, variant == 0 ? "cut: one segment fewer would exceed 0.05 (the cut is the fewest)" : "cut: one segment fewer would exceed 0.02 (the cut is the fewest)");
  }
  // refusals
  const CurveCut r0 = CutCurve(quarter, 0.0), r1 = CutCurve(quarter, -1.0), r2 = CutCurve(quarter, std::nan("")), r3 = CutCurve(quarter, 1e-9, 10), r4 = CutCurve(quarter, 0.01, 0);
  auto bad = [](double t) { return FrV3{t < 0.5 ? 0.0 : std::nan(""), 0.0, 0.0}; };
  const CurveCut r5 = CutCurve(bad, 0.1);
  d8test::Check(!r0.ok && !r1.ok && !r2.ok && !r3.ok && !r4.ok && !r5.ok && r0.points.empty() && r3.points.empty(), "cut refused: tolerance 0, negative or NaN, more segments than the cap, a cap of 0, a non-finite curve point");
  d8test::Check(CutCurve(quarter, 0.01, 13).ok && !CutCurve(quarter, 0.01, 12).ok, "cut: a cap of 13 is enough for the quarter circle, a cap of 12 is not");
  d8test::Check(r0.error == "the deviation tolerance must be positive" && r4.error == "the segment cap must be at least 1" && r5.error == "the curve has a non-finite point" && r3.error == "the curve needs more segments than the cap", "cut: the exact refusal messages");
  d8test::Check(r3.error != r4.error && r4.error != r5.error && r0.error != r3.error && r5.error != r3.error && r5.error != r0.error && r4.error != r0.error, "cut: the refusals have different messages");
  // beams
  BeamCurve proto;
  proto.cross_section = 7;
  proto.colour = 0x123456u;
  proto.name = "arc";
  const FrameModel m = SplineToBeams(quarter, 0.01, proto, 1e-6, 40);
  d8test::Check(m.ok && m.beams.size() == 13 && m.nodes.size() == 14 && m.dropped_segments == 0, "beams: 13 beams on 14 nodes");
  bool chain = m.beams.size() == 13;
  for (size_t k = 0; chain && k < m.beams.size(); ++k) {
    chain = m.beams[k].id == 40 + int(k) && m.beams[k].cross_section == 7 && m.beams[k].colour == 0x123456u && m.beams[k].name == "arc" && Near(m.beams[k].length, 0.6037849742228605, 1e-9) && m.beams[k].node_a == int(k) && m.beams[k].node_b == int(k) + 1;
  }
  d8test::Check(chain, "beams: ids 40 to 52, cross section 7, colour, name, chord length 0.603785 and consecutive nodes");
  auto circle = [](double t) { return Arc(1.0, 2 * kPi, t); };
  const FrameModel cm = SplineToBeams(circle, 0.01, proto, 1e-6);
  d8test::Check(cm.ok && cm.beams.size() == 23 && cm.nodes.size() == 23 && cm.beams[22].node_b == 0 && Near(cm.beams[0].length, 0.2723332981924932, 1e-9), "beams: a full circle of radius 1 within 0.01 is 23 beams on 23 nodes, the last beam ends at node 0 (chord 0.272333)");
  const FrameModel bad_model = SplineToBeams(quarter, 0.0, proto, 1e-6);
  d8test::Check(!bad_model.ok && !bad_model.error.empty() && bad_model.beams.empty(), "beams: a bad tolerance gives no model and the reason");
  const FrameModel capped = SplineToBeams(quarter, 0.01, proto, 1e-6, 0, 5);
  d8test::Check(!capped.ok && capped.beams.empty(), "beams: the segment cap passes through");
}

// D8-GH-ELK-7504: "Turn OSM building footprints into extruded massing using height or levels tags, with a documented default when no tag exists."
// Outer ring 20 x 10 (200 m2, closing corner repeated), courtyard 4 x 5 (20 m2): footprint 180. Heights: tag 12 -> 12 m, volume 2160; 12.5 m -> 2250; 40 ft = 12.192 m
// -> 2194.56; levels 4 at 3 m -> 12 m (2160), at 3.2 m -> 12.8 m (2304); height 9 beats levels 10; unusable height tags (-3, 0, tall, 5 yd) fall back to levels;
// no usable tag: 6 m (1080), or a given default 9 m (1620). min_height 4 with height 12: base 4, extruded 8, volume 1440; min_level 1 with levels 4: base 3, height 9.
// Triangle (0,0) (4,0) (0,3): area 6.
D8_EXTRA_TEST(Sq26OsmFootprintMassing) {
  const std::vector<std::pair<double, double>> outer = {{0, 0}, {20, 0}, {20, 10}, {0, 10}, {0, 0}};
  const std::vector<std::vector<std::pair<double, double>>> yard = {{{5, 2}, {9, 2}, {9, 7}, {5, 7}}};
  auto tagged = [&](const char* h, const char* lv, const char* mh = "", const char* ml = "") {
    OsmTags t;
    t.height = h;
    t.levels = lv;
    t.min_height = mh;
    t.min_level = ml;
    return BuildOsmMassing(outer, yard, t);
  };
  const OsmBuilding a = tagged("12", "");
  d8test::Check(a.ok && Near(a.footprint_area, 180.0) && Near(a.height, 12.0) && Near(a.base, 0.0) && Near(a.volume, 2160.0) && a.height_source == 1, "osm: height 12 on 180 m2 (courtyard subtracted): volume 2160, source height tag");
  d8test::Check(Near(tagged("12.5 m", "").volume, 2250.0) && Near(tagged("12.5m", "").volume, 2250.0) && Near(tagged("12m", "").height, 12.0) && Near(tagged(" 12 ", "").height, 12.0), "osm: 12.5 m, 12.5m, 12m and a padded 12 are read as metres");
  d8test::Check(Near(tagged("40 ft", "").height, 12.192) && Near(tagged("40'", "").height, 12.192) && Near(tagged("40 ft", "").volume, 2194.56), "osm: 40 ft and 40' are 12.192 m (volume 2194.56)");
  const OsmBuilding lv = tagged("", "4");
  d8test::Check(lv.ok && Near(lv.height, 12.0) && Near(lv.volume, 2160.0) && lv.height_source == 2, "osm: levels 4 at 3 m give 12 m, source levels tag");
  OsmDefaults d32;
  d32.level_height = 3.2;
  OsmTags t4;
  t4.levels = "4";
  d8test::Check(Near(BuildOsmMassing(outer, yard, t4, d32).height, 12.8) && Near(BuildOsmMassing(outer, yard, t4, d32).volume, 2304.0), "osm: a level height of 3.2 m gives 12.8 m (2304)");
  d8test::Check(Near(tagged("9", "10").height, 9.0) && tagged("9", "10").height_source == 1, "osm: the height tag wins over the levels tag");
  const char* unusable[] = {"-3", "0", "tall", "5 yd", "", "12 m m", "1,5"};
  bool fb = true;
  for (const char* u : unusable) fb = fb && tagged(u, "4").height_source == 2 && Near(tagged(u, "4").height, 12.0);
  d8test::Check(fb, "osm: unusable height tags (-3, 0, tall, 5 yd, empty, two units, comma) fall back to the levels");
  const OsmBuilding def = tagged("", "");
  d8test::Check(def.ok && Near(def.height, 6.0) && Near(def.volume, 1080.0) && def.height_source == 3, "osm: no tag at all gives the default 6 m (1080)");
  const char* badlv[] = {"0", "x", "-2", "3 levels"};
  bool dl = true;
  for (const char* u : badlv) dl = dl && tagged("", u).height_source == 3 && Near(tagged("", u).height, 6.0);
  d8test::Check(dl, "osm: levels 0, x, -2 and '3 levels' are unusable too: default");
  OsmDefaults d9;
  d9.default_height = 9.0;
  OsmTags none;
  d8test::Check(Near(BuildOsmMassing(outer, yard, none, d9).volume, 1620.0), "osm: the default height is a setting (9 m gives 1620)");
  const OsmBuilding base = tagged("12", "", "4");
  d8test::Check(base.ok && Near(base.base, 4.0) && Near(base.height, 8.0) && Near(base.volume, 1440.0), "osm: height 12 with min_height 4 extrudes 8 m from a base of 4 (1440)");
  const OsmBuilding lbase = tagged("", "4", "", "1");
  d8test::Check(lbase.ok && Near(lbase.base, 3.0) && Near(lbase.height, 9.0) && Near(lbase.volume, 1620.0), "osm: levels 4 with min_level 1 extrudes 9 m from a base of 3");
  d8test::Check(Near(tagged("12", "", "", "2").base, 0.0) && Near(tagged("12", "", "abc").base, 0.0) && Near(tagged("", "4", "5", "").base, 0.0) && Near(tagged("", "4", "", "-1").base, 0.0), "osm: min_level does not apply to a height tag, an unparsable min_height or a negative min_level counts as no base, min_height does not apply to levels");
  d8test::Check(!tagged("5", "", "5").ok && !tagged("5", "", "6").ok && !tagged("", "2", "", "2").ok && !tagged("", "2", "", "3").ok, "osm refused: a base at or above the top");
  d8test::Check(tagged("5", "", "4.99").ok, "osm: a base just below the top is accepted");
  const std::vector<std::pair<double, double>> tri = {{0, 0}, {4, 0}, {0, 3}};
  OsmTags h2;
  h2.height = "2";
  const OsmBuilding tb = BuildOsmMassing(tri, {}, h2);
  d8test::Check(tb.ok && Near(tb.footprint_area, 6.0) && Near(tb.volume, 12.0), "osm: an unclosed triangle ring 4 x 3 has area 6, volume 12 at height 2");
  const std::vector<std::pair<double, double>> cw = {{0, 3}, {4, 0}, {0, 0}};
  d8test::Check(Near(BuildOsmMassing(cw, {}, h2).footprint_area, 6.0), "osm: the winding of the ring does not matter");
  const std::vector<std::pair<double, double>> closed_tri = {{0, 0}, {4, 0}, {0, 3}, {0, 0}}, closed3 = {{0, 0}, {4, 0}, {0, 0}}, repeated = {{0, 0}, {4, 0}, {4, 0}, {4, 3}};
  d8test::Check(BuildOsmMassing(closed_tri, {}, h2).ok && Near(BuildOsmMassing(closed_tri, {}, h2).footprint_area, 6.0) && !BuildOsmMassing(closed3, {}, h2).ok && !BuildOsmMassing(repeated, {}, h2).ok, "osm: a closed triangle ring (closing corner repeated) has area 6, a closed ring of three entries and a ring that repeats a corner with positive area are refused");
  const std::vector<std::pair<double, double>> two = {{0, 0}, {4, 0}}, dup = {{0, 0}, {4, 0}, {4, 0}}, flat = {{0, 0}, {2, 0}, {4, 0}};
  d8test::Check(!BuildOsmMassing(two, {}, h2).ok && !BuildOsmMassing(dup, {}, h2).ok && !BuildOsmMassing(flat, {}, h2).ok && !BuildOsmMassing({}, {}, h2).ok, "osm refused: an outer ring of two corners, with a repeated corner, with zero area or empty");
  const std::vector<std::vector<std::pair<double, double>>> big = {{{0, 0}, {20, 0}, {20, 10}, {0, 10}}}, equal_area = {{{1, 1}, {21, 1}, {21, 11}, {1, 11}}}, line_yard = {{{5, 2}, {6, 2}, {7, 2}}}, two_yard = {{{5, 2}, {6, 2}}};
  OsmTags h3;
  h3.height = "3";
  d8test::Check(!BuildOsmMassing(outer, big, h3).ok && !BuildOsmMassing(outer, equal_area, h3).ok && !BuildOsmMassing(outer, line_yard, h3).ok && !BuildOsmMassing(outer, two_yard, h3).ok, "osm refused: a courtyard as large as the outer ring, of the same area, flat or with two corners");
  const std::vector<std::vector<std::pair<double, double>>> almost = {{{0, 0}, {19.9, 0}, {19.9, 10}, {0, 10}}};
  d8test::Check(BuildOsmMassing(outer, almost, h3).ok && Near(BuildOsmMassing(outer, almost, h3).footprint_area, 1.0), "osm: a courtyard slightly smaller than the outer ring is accepted (area 1)");
  const std::vector<std::vector<std::pair<double, double>>> two_yards = {{{1, 1}, {3, 1}, {3, 3}, {1, 3}}, {{10, 1}, {12, 1}, {12, 4}, {10, 4}}};
  d8test::Check(Near(BuildOsmMassing(outer, two_yards, h3).footprint_area, 200.0 - 4.0 - 6.0), "osm: two courtyards are both subtracted (200 - 4 - 6)");
  OsmDefaults zero;
  zero.level_height = 0.0;
  OsmDefaults zero2;
  zero2.default_height = 0.0;
  d8test::Check(!BuildOsmMassing(outer, yard, h3, zero).ok && !BuildOsmMassing(outer, yard, h3, zero2).ok, "osm refused: a level height or default height of 0");
  double m = -1;
  d8test::Check(ParseOsmLength("12 m ", m) && m == 12.0 && ParseOsmLength("  40 ft   ", m) && Near(m, 12.192) && ParseOsmLength("40'  ", m) && Near(m, 12.192) && ParseOsmLength("  7", m) && m == 7.0, "osm length: spaces after the unit and around the number are ignored");
  const std::vector<std::pair<double, double>> bowtie = {{0, 0}, {4, 0}, {4, 4}, {2, 2}, {0, 4}, {2, 2}};
  d8test::Check(!BuildOsmMassing(bowtie, {}, h3).ok, "osm refused: a ring that repeats a corner that is not next to itself (area 8 as a polygon)");
  OsmDefaults odf;
  odf.level_height = -1.0;
  const std::vector<std::vector<std::pair<double, double>>> twin = {{{0, 0}, {15, 0}, {15, 10}, {0, 10}}, {{0, 0}, {15, 0}, {15, 10}, {0, 10}}};
  d8test::Check(BuildOsmMassing(outer, {}, h3, odf).error == "the level height and the default height must be positive" && BuildOsmMassing(two, {}, h3).error == "the outer ring needs three distinct corners and a non-zero area" &&
                    BuildOsmMassing(outer, line_yard, h3).error == "a courtyard needs three distinct corners and a non-zero area" && BuildOsmMassing(outer, big, h3).error == "a courtyard is not smaller than the outer ring" &&
                    BuildOsmMassing(outer, twin, h3).error == "the courtyards take up the whole footprint" && tagged("5", "", "5").error == "the base is at or above the top",
                "osm refused: the exact messages (settings, outer ring, flat courtyard, courtyard too large, courtyards that fill the footprint, base at the top)");
  d8test::Check(ParseOsmLength("12", m) && m == 12.0 && ParseOsmLength("0", m) && m == 0.0 && !ParseOsmLength("", m) && !ParseOsmLength("m", m) && !ParseOsmLength("ft", m) && !ParseOsmLength("-5", m) && !ParseOsmLength("12 cm", m) && !ParseOsmLength("abc", m), "osm length: 12 and 0 parse, empty, bare units, negative and other units do not");
}
