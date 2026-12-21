// SQ17 bim: route resizing report (D8-ARCHICAD-SPLIT-5608) and parking metrics (D8-FORMA-SITE-0013). Expected values are worked out by hand in the comments.
#include <cmath>
#include <vector>

#include "dino8/kernel/forma_site.h"
#include "dino8/kernel/sq13_bim.h"
#include "test_registry.h"

namespace {
bool Near(double a, double b, double tol = 1e-12) { return std::fabs(a - b) <= tol; }
const double kPi = 3.14159265358979323846;
}  // namespace

// D8-ARCHICAD-SPLIT-5608 (narrowed): resizing the elements of a selected duct or pipe route to the user limits and reporting whether any element changed.
// Clauses: (1) each element takes the smallest listed size inside the diameter limits whose velocity 4Q/(pi d^2) lies within [vMin, vMax]; (2) an element
// whose size already is that size is not 'changed'; (3) the route reports whether any element changed; (4) elements for which no size exists keep their
// diameter, are counted as infeasible and are not 'changed'; (5) ducts (m3/s) and pipes use the same rule with their own series and limits; (6) a velocity below
// the minimum is also refused (no smaller size exists); (7) when the flow and diameter lists differ in length only the paired elements are resized.
// EN 1506 round duct series 0.1 0.125 0.16 0.2 0.25 0.315 0.4 0.5 0.63 0.8, limits 2..6 m/s: Q 0.5 needs d >= sqrt(4 x 0.5/(pi 6)) = 0.3257 -> 0.4 (3.9789 m/s); Q 0.1 needs
// d >= 0.1457 -> 0.16 (4.9736); Q 0.02 needs d >= 0.0652 -> 0.1 (2.5465, above the 2 m/s minimum); Q 3.0 needs d >= 0.7979 -> 0.8 (5.9683); Q 5.0 needs 1.03 > 0.8: infeasible.
// Pipes, limits 0.5..2.0 m/s, series 0.016 0.02 0.025 0.032 0.04 0.05 0.065: Q 0.002 needs d >= 0.03568 -> 0.04 (1.5915); Q 0.0002 -> 0.016 (0.9947); Q 0.0001: 0.016 gives 0.4974 < 0.5
// and no smaller size exists: infeasible; Q 0.0: velocity 0 < 0.5: infeasible.
D8_EXTRA_TEST(Sq17RouteResizeReportsChanges) {
  using namespace dino8::kernel::sq13bim;
  const std::vector<double> en = {0.5, 0.4, 0.1, 0.125, 0.16, 0.2, 0.25, 0.315, 0.63, 0.8};  // unsorted on purpose, 0.5 first
  const SizeLimits duct{2.0, 6.0, 0.1, 0.8};
  RouteResize r = ResizeRoute({0.5, 0.1, 0.02, 3.0, 5.0}, {0.25, 0.16, 0.2, 0.63, 0.5}, en, duct);
  const double want[5] = {0.4, 0.16, 0.1, 0.8, 0.5};
  const bool chg[5] = {true, false, true, true, false}, feas[5] = {true, true, true, true, false};
  const double q[5] = {0.5, 0.1, 0.02, 3.0, 5.0};
  bool each = r.elements.size() == 5;
  for (int i = 0; each && i < 5; ++i) {
    const Resized& e = r.elements[i];
    each = Near(e.diameter, want[i]) && e.changed == chg[i] && e.feasible == feas[i] && (!feas[i] || Near(e.velocity, 4.0 * q[i] / (kPi * want[i] * want[i]), 1e-12));
  }
  d8test::Check(each, "route resize: a duct route takes 0.4, 0.16, 0.1, 0.8 and keeps 0.5 where no size fits; only the resized ones are marked changed");
  d8test::Check(r.anyChanged && r.infeasible == 1, "route resize: the route reports that something changed and that one element has no size");
  d8test::Check(Near(r.elements[0].velocity, 3.9788735772973833, 1e-9) && Near(r.elements[2].velocity, 2.5464790894703255, 1e-9) && Near(r.elements[3].velocity, 5.968310365946075, 1e-9), "route resize: velocities 3.9789, 2.5465 and 5.9683 m/s");
  RouteResize same = ResizeRoute({0.5, 0.1}, {0.4, 0.16}, en, duct);
  d8test::Check(!same.anyChanged && same.infeasible == 0 && same.elements.size() == 2 && !same.elements[0].changed && !same.elements[1].changed, "route resize: a route that already fits is not changed");
  RouteResize stuck = ResizeRoute({5.0, 6.0}, {0.5, 0.63}, en, duct);
  d8test::Check(!stuck.anyChanged && stuck.infeasible == 2 && Near(stuck.elements[0].diameter, 0.5) && Near(stuck.elements[1].diameter, 0.63), "route resize: a route where nothing fits is unchanged with 2 infeasible elements");
  RouteResize cap = ResizeRoute({0.5}, {0.25}, en, SizeLimits{2.0, 6.0, 0.1, 0.35});
  d8test::Check(cap.elements.size() == 1 && !cap.elements[0].feasible && Near(cap.elements[0].diameter, 0.25) && cap.infeasible == 1 && !cap.anyChanged, "route resize: a maximum diameter of 0.35 leaves no size for 0.5 m3/s, the duct is kept");
  RouteResize floor = ResizeRoute({0.5}, {0.25}, en, SizeLimits{2.0, 6.0, 0.5, 0.8});
  d8test::Check(floor.elements.size() == 1 && floor.elements[0].feasible && Near(floor.elements[0].diameter, 0.5) && floor.anyChanged && Near(floor.elements[0].velocity, 2.5464790894703255, 1e-9), "route resize: a minimum diameter of 0.5 forces 0.5 m (2.5465 m/s)");
  RouteResize near = ResizeRoute({0.5, 0.5}, {0.4000005, 0.4 + 1e-12}, en, duct);
  d8test::Check(near.elements.size() == 2 && near.elements[0].changed && Near(near.elements[0].diameter, 0.4) && !near.elements[1].changed && near.anyChanged, "route resize: a diameter 5e-7 off the chosen size is changed, 1e-12 off is rounding noise");
  RouteResize one = ResizeRoute({0.5, 0.1}, {0.4, 0.2}, en, duct);
  d8test::Check(one.anyChanged && !one.elements[0].changed && one.elements[1].changed && Near(one.elements[1].diameter, 0.16), "route resize: one changed element is enough to report a change");
  const std::vector<double> dn = {0.065, 0.016, 0.02, 0.025, 0.032, 0.04, 0.05};
  const SizeLimits pipe{0.5, 2.0, 0.016, 0.065};
  RouteResize p = ResizeRoute({0.002, 0.0002, 0.0001, 0.0}, {0.05, 0.02, 0.025, 0.03}, dn, pipe);
  d8test::Check(p.elements.size() == 4 && Near(p.elements[0].diameter, 0.04) && p.elements[0].changed && Near(p.elements[0].velocity, 1.5915494309189535, 1e-9) && Near(p.elements[1].diameter, 0.016) && p.elements[1].changed && Near(p.elements[1].velocity, 0.9947183943243459, 1e-9), "route resize: a pipe route at 0.5 to 2 m/s takes 0.04 m and 0.016 m");
  d8test::Check(!p.elements[2].feasible && Near(p.elements[2].diameter, 0.025) && !p.elements[2].changed && !p.elements[3].feasible && Near(p.elements[3].diameter, 0.03) && p.infeasible == 2 && p.anyChanged, "route resize: a flow whose velocity is below the minimum even in the smallest size, or no flow, is infeasible and keeps its diameter");
  RouteResize len = ResizeRoute({0.5, 0.1, 3.0}, {0.25, 0.2}, en, duct);
  d8test::Check(len.elements.size() == 2 && Near(len.elements[1].diameter, 0.16), "route resize: with 3 flows and 2 diameters only the 2 paired elements are resized");
  len = ResizeRoute({0.5}, {0.25, 0.2, 0.1}, en, duct);
  d8test::Check(len.elements.size() == 1 && Near(len.elements[0].diameter, 0.4), "route resize: with 1 flow and 3 diameters only the paired element is resized");
  RouteResize empty = ResizeRoute({}, {}, en, duct);
  d8test::Check(empty.elements.empty() && !empty.anyChanged && empty.infeasible == 0, "route resize: an empty route is unchanged");
}

// D8-FORMA-SITE-0013 (narrowed): parking spot counts and parking area are carried on each building and reported in the proposal area metrics.
// Site 100 x 80 = 8000 (zones: landscape 30 x 20 + 10 x 10 = 700, paving 20 x 10 = 200). B1 40 x 20 footprint: one retail floor and two parking basements: GFA 800 above, 1600 below, 100 spots on 1600 m2. B2 30 x 20: four residential
// floors 2400, 40 units of 50 m2 and 20 of 80 m2, no parking (0, 0). B3 20 x 20: two office floors and one basement: 800 above, 400 below, 35 spots on 437.5 m2.
// Totals: 135 spots, 2037.5 m2 of parking; GFA above 4000, below 2000, total 6000; footprint 800 + 600 + 400 = 1800, coverage 0.225; 60 units. The parking area is the stated figure,
// not the parking floor area (2000). Ratios: 2037.5 / 135 = 15.0925926 m2 per spot, 135 / 60 = 2.25 spots per unit, spots per GFA 135 / 6000 = 0.0225; a zero denominator gives 0.
D8_EXTRA_TEST(Sq17ParkingCountsInProposalMetrics) {
  using namespace dino8::kernel::forma;
  auto rect = [](double x0, double y0, double x1, double y1) { return std::vector<P2>{{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}; };
  BuildingSpec b1;
  b1.id = "B1";
  b1.footprint = rect(0, 0, 40, 20);
  b1.floors = {{3.0, 1, "retail", {}}};
  b1.basements = {{3.0, 2, "parking", {}}};
  b1.parkingSpots = 100;
  b1.parkingArea = 1600;
  BuildingSpec b2;
  b2.id = "B2";
  b2.footprint = rect(50, 0, 80, 20);
  b2.floors = {{3.0, 4, "residential", {}}};
  b2.units = {{"1BR", 50, 40}, {"2BR", 80, 20}};
  BuildingSpec b3;
  b3.id = "B3";
  b3.footprint = rect(0, 40, 20, 60);
  b3.floors = {{3.0, 2, "office", {}}};
  b3.basements = {{3.0, 1, "parking", {}}};
  b3.parkingSpots = 35;
  b3.parkingArea = 437.5;
  const std::vector<P2> site = rect(0, 0, 100, 80);
  const std::vector<Zone> zones = {{"landscape", rect(0, 60, 30, 80)}, {"paving", rect(40, 60, 60, 70)}, {"landscape", rect(70, 60, 80, 70)}};
  const Metrics m = ProposalMetrics(site, {b1, b2, b3}, zones);
  d8test::Check(m.parkingSpots == 135 && Near(m.parkingArea, 2037.5) && MetricValue(m, "parking_spots") == 135.0 && Near(MetricValue(m, "parking_area"), 2037.5), "parking metrics: 100 + 0 + 35 spots and 1600 + 0 + 437.5 m2 add up to 135 spots and 2037.5 m2, readable under parking_spots and parking_area");
  d8test::Check(Near(m.siteArea, 8000) && Near(m.gfaAbove, 4000) && Near(m.gfaBelow, 2000) && Near(m.gfaTotal, 6000) && Near(m.groundFootprint, 1800) && Near(m.coverage, 0.225) && m.unitCount == 60, "parking metrics: the area program is unaffected (GFA 4000 above, 2000 below, coverage 0.225, 60 units)");
  d8test::Check(Near(m.gfaByFunction.at("parking"), 2000) && !Near(m.parkingArea, m.gfaByFunction.at("parking"), 1.0) && m.gfaByFunction.size() == 4, "parking metrics: the stated parking area (2037.5) is not the parking floor area of the levels (2000)");
  d8test::Check(m.unitsByType.at("1BR") == 40 && m.unitsByType.at("2BR") == 20 && Near(m.unitAreaByType.at("1BR"), 2000) && Near(m.unitAreaByType.at("2BR"), 1600), "parking metrics: unit counts per type are not mixed with parking spots");
  d8test::Check(Near(CustomRatio(m, "parking_area", "parking_spots"), 2037.5 / 135.0) && Near(CustomRatio(m, "parking_spots", "units"), 2.25) && Near(CustomRatio(m, "parking_spots", "gfa"), 0.0225) && CustomRatio(m, "parking_spots", "nothing") == 0.0, "parking metrics: 15.0926 m2 per spot, 2.25 spots per unit, 0.0225 spots per m2 of GFA, and a zero denominator gives 0");
  d8test::Check(Near(m.zoneAreaByType.at("landscape"), 700.0) && Near(m.zoneAreaByType.at("paving"), 200.0) && m.zoneAreaByType.size() == 2, "parking metrics: zones add up per type (landscape 600 + 100, paving 200)");
  d8test::Check(Near(MetricValue(m, "gfa"), 6000) && Near(MetricValue(m, "gfa_above"), 4000) && Near(MetricValue(m, "gfa_below"), 2000) && Near(MetricValue(m, "site_area"), 8000) && Near(MetricValue(m, "footprint"), 1800) && Near(MetricValue(m, "coverage"), 0.225) && MetricValue(m, "units") == 60.0 && MetricValue(m, "nothing") == 0.0, "parking metrics: every built-in metric key reads its own figure");
  const Metrics nosite = ProposalMetrics({}, {b1});
  d8test::Check(nosite.siteArea == 0.0 && nosite.coverage == 0.0 && nosite.parkingSpots == 100, "parking metrics: without a site the coverage is 0 and the parking is still reported");
  const Metrics swapped = ProposalMetrics(site, {b3, b1, b2});
  d8test::Check(swapped.parkingSpots == 135 && Near(swapped.parkingArea, 2037.5), "parking metrics: the order of the buildings does not matter");
  const Metrics one = ProposalMetrics(site, {b3});
  d8test::Check(one.parkingSpots == 35 && Near(one.parkingArea, 437.5) && Near(MetricValue(one, "parking_area"), 437.5), "parking metrics: a proposal of one building reports that building's parking");
  const Metrics none = ProposalMetrics(site, {b2});
  d8test::Check(none.parkingSpots == 0 && none.parkingArea == 0.0 && MetricValue(none, "parking_spots") == 0.0, "parking metrics: a building without parking reports 0 spots and 0 m2");
  const Metrics empty = ProposalMetrics(site, {});
  d8test::Check(empty.parkingSpots == 0 && empty.parkingArea == 0.0 && Near(empty.siteArea, 8000) && MetricValue(empty, "unknown_key") == 0.0, "parking metrics: an empty proposal has no parking, and an unknown key reads 0");
}
