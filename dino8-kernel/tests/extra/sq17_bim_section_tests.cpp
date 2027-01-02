// D8-ARCHICAD-CENSUS-0355 (narrowed): "MEP Cross Section Shape: round, rectangular or oval profile of a route". The area, perimeter, hydraulic diameter and equal-area
// diameter of each shape follow the closed forms; expected values are worked out by hand.
// Round 0.4: A = pi 0.04 = 0.1256637, P = pi 0.4 = 1.2566371, Dh = 0.4, equal-area 0.4. Rectangular 0.5 x 0.3: A = 0.15, P = 1.6, Dh = 4 x 0.15/1.6 = 0.375, equal-area
// sqrt(0.6/pi) = 0.4370194; 0.2 x 0.8: A = 0.16, P = 2, Dh = 0.32. Oval 0.6 x 0.2 (straight part 0.4, half circles of diameter 0.2): A = 0.4 x 0.2 + pi 0.04/4 = 0.1114159, P = 0.8 + pi 0.2 = 1.4283185,
// Dh = 0.3120198, equal-area sqrt(4 A/pi) = 0.3766420; the same oval standing (0.2 x 0.6) has the same figures; an oval 0.3 x 0.3 is a circle: A = pi 0.09/4 = 0.0706858, P = 0.9424778, Dh = 0.3.
// A round section ignores its height. Refused: a width or (for rectangular and oval) a height of zero or below.
#include <cmath>

#include "dino8/kernel/sq17_bim_section.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::sq17;
bool Near(double a, double b, double tol = 1e-12) { return std::fabs(a - b) <= tol; }
bool Is(const SectionProps& p, double a, double per, double dh, double de) { return p.ok && Near(p.area, a) && Near(p.perimeter, per) && Near(p.hydraulic_diameter, dh) && Near(p.equal_area_diameter, de); }
}  // namespace

D8_EXTRA_TEST(Sq17RouteCrossSectionShapes) {
  d8test::Check(Is(RouteSectionProperties({RouteShape::Round, 0.4, 0.0}), 0.12566370614359174, 1.2566370614359172, 0.4, 0.4), "route section: a round 0.4 m section has area 0.12566 m2, perimeter 1.25664 m and hydraulic diameter 0.4");
  d8test::Check(Is(RouteSectionProperties({RouteShape::Round, 0.4, 9.0}), 0.12566370614359174, 1.2566370614359172, 0.4, 0.4), "route section: a round section ignores its height");
  d8test::Check(Is(RouteSectionProperties({RouteShape::Rectangular, 0.5, 0.3}), 0.15, 1.6, 0.375, 0.43701937223683163), "route section: a rectangular 0.5 x 0.3 section has area 0.15, perimeter 1.6, hydraulic diameter 0.375, equal-area diameter 0.43702");
  d8test::Check(Is(RouteSectionProperties({RouteShape::Rectangular, 0.2, 0.8}), 0.16, 2.0, 0.32, 0.4513516668382051), "route section: a rectangular 0.2 x 0.8 section has area 0.16, perimeter 2, hydraulic diameter 0.32");
  d8test::Check(Is(RouteSectionProperties({RouteShape::Oval, 0.6, 0.2}), 0.11141592653589794, 1.4283185307179584, 0.31201983070231154, 0.37664195674249173), "route section: an oval 0.6 x 0.2 section has area 0.111416, perimeter 1.428319, hydraulic diameter 0.312020");
  d8test::Check(Is(RouteSectionProperties({RouteShape::Oval, 0.2, 0.6}), 0.11141592653589794, 1.4283185307179584, 0.31201983070231154, 0.37664195674249173), "route section: a standing oval 0.2 x 0.6 has the same figures");
  d8test::Check(Is(RouteSectionProperties({RouteShape::Oval, 0.3, 0.3}), 0.070685834705770348, 0.94247779607693793, 0.3, 0.3), "route section: a square oval is a circle (area 0.070686, perimeter 0.942478)");
  d8test::Check(Near(RouteSectionProperties({RouteShape::Rectangular, 1.0, 1.0}).hydraulic_diameter, 1.0) && Near(RouteSectionProperties({RouteShape::Rectangular, 1.0, 1.0}).equal_area_diameter, 1.1283791670955126), "route section: a 1 m square has hydraulic diameter 1 and equal-area diameter 1.12838");
  d8test::Check(RouteSectionProperties({RouteShape::Oval, 0.6, 0.2}).area > RouteSectionProperties({RouteShape::Round, 0.2, 0.0}).area && RouteSectionProperties({RouteShape::Oval, 0.6, 0.2}).area < RouteSectionProperties({RouteShape::Rectangular, 0.6, 0.2}).area, "route section: an oval holds more than its short circle and less than the rectangle round it");
  const SectionProps bad = RouteSectionProperties({RouteShape::Round, 0.0, 0.0});
  d8test::Check(!bad.ok && !bad.error.empty() && bad.area == 0.0 && !RouteSectionProperties({RouteShape::Round, -0.4, 0.0}).ok, "route section: a round section needs a positive diameter");
  d8test::Check(!RouteSectionProperties({RouteShape::Rectangular, 0.5, 0.0}).ok && !RouteSectionProperties({RouteShape::Rectangular, 0.0, 0.5}).ok && !RouteSectionProperties({RouteShape::Rectangular, 0.5, -0.1}).ok, "route section: a rectangular section needs a positive width and height");
  d8test::Check(!RouteSectionProperties({RouteShape::Oval, 0.5, 0.0}).ok && !RouteSectionProperties({RouteShape::Oval, 0.0, 0.5}).ok && !RouteSectionProperties({RouteShape::Oval, -0.5, 0.2}).ok && RouteSectionProperties({RouteShape::Oval, 0.5, 0.1}).ok, "route section: an oval section needs a positive width and height");
}
