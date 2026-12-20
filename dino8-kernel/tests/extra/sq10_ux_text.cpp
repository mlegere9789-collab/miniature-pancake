// SQ10 ux squad: the length readout of an edge or curve (ux_text.h).
//
// Oracles: every expected text is worked out by hand in the comment next to the check: Pythagoras for straight edges (3-4-5, 1-2-2), edge sums for
// polylines, r x sweep for arcs and 2 pi r for circles (pi to 17 digits written out here), and the unit ratios of the definitions (inch = 25.4 mm,
// foot = 304.8 mm, kilometre = 1000 m).
#include <cmath>
#include <string>

#include "opennurbs.h"
#include "dino8/kernel/curve.h"
#include "dino8/kernel/units.h"
#include "dino8/kernel/ux_text.h"
#include "test_registry.h"

namespace {

using dino8::kernel::NurbsCurve;
using dino8::kernel::Point3d;
using dino8::kernel::UnitSystem;
using namespace dino8::kernel::ux;

const double kPi = 3.14159265358979323846;

NurbsCurve Arc(Point3d c, double r, double sweep) {
  NurbsCurve out;
  const ON_Arc arc(ON_Plane(c, ON_3dVector(1, 0, 0), ON_3dVector(0, 1, 0)), r, sweep);
  arc.GetNurbForm(out.raw());
  return out;
}

// D8-SKETCHUP-CENSUS-0198: the length readout of an edge or curve.
D8_EXTRA_TEST(Sq10UxLengthReadout) {
  const UnitSystem mm = UnitSystem::Millimeters;
  // FormatLength: the number with its decimals, a blank and the abbreviation.
  d8test::Check(FormatLength(1.5, UnitSystem::Feet, 2) == "1.50 ft" && FormatLength(0.0, mm, 3) == "0.000 mm" && FormatLength(1234.5678, UnitSystem::Meters, 1) == "1234.6 m", "1.5 ft with 2 decimals is 1.50 ft; zero is 0.000 mm; 1234.5678 m with 1 decimal is 1234.6 m");
  d8test::Check(FormatLength(2.5, UnitSystem::Inches, 0) == "2 in" || FormatLength(2.5, UnitSystem::Inches, 0) == "3 in", "setup: a value halfway between two whole numbers is written as one of them");
  d8test::Check(FormatLength(2.4, UnitSystem::Inches, 0) == "2 in" && FormatLength(2.6, UnitSystem::Inches, 0) == "3 in" && FormatLength(-2.6, UnitSystem::Inches, 0) == "-3 in", "0 decimals round to the nearest whole number and keep the sign: 2.4 -> 2, 2.6 -> 3, -2.6 -> -3");
  d8test::Check(FormatLength(0.126, mm, 2) == "0.13 mm" && FormatLength(0.124, mm, 2) == "0.12 mm" && FormatLength(0.9996, mm, 3) == "1.000 mm", "rounding to 2 decimals: 0.126 -> 0.13, 0.124 -> 0.12; 0.9996 to 3 decimals carries to 1.000");
  d8test::Check(FormatLength(-1.5, UnitSystem::Meters, 1) == "-1.5 m", "a negative value keeps its sign");
  // Decimals are clamped to 0..12.
  d8test::Check(FormatLength(1.0, mm, -3) == "1 mm" && FormatLength(1.0, mm, 0) == "1 mm" && FormatLength(1.0, mm, 12) == "1.000000000000 mm" && FormatLength(1.0, mm, 13) == "1.000000000000 mm" && FormatLength(1.0, mm, 99) == "1.000000000000 mm" && FormatLength(1.0, mm, 11) == "1.00000000000 mm",
                "decimals below 0 count as 0 and above 12 as 12 (11 gives 11 digits, 12 gives 12)");
  // Other units and None.
  d8test::Check(FormatLength(7.0, UnitSystem::Angstroms, 1) == "7.0 \xC3\x85" && FormatLength(7.0, UnitSystem::NauticalMiles, 0) == "7 nmi" && FormatLength(3.25, UnitSystem::None, 2) == "3.25" && FormatLength(3.25, UnitSystem::None, 0) == "3",
                "the unit's own abbreviation is used (angstrom, nautical mile) and the no-unit setting writes only the number");

  // A straight edge (3, 4, 0) from the origin has length 5 (3-4-5). In millimetres: 5 mm.
  const NurbsCurve edge = NurbsCurve::FromControlPoints({Point3d(0, 0, 0), Point3d(3, 4, 0)}, 1);
  d8test::Check(CurveLengthReadout(edge, mm, mm, 2) == "5.00 mm", "an edge from (0,0,0) to (3,4,0) in millimetres reads 5.00 mm");
  // Converted: 5 mm = 0.005 m = 5 / 25.4 in = 0.19685039... in = 5 / 304.8 ft = 0.016404199... ft = 5e-6 km.
  d8test::Check(CurveLengthReadout(edge, mm, UnitSystem::Meters, 3) == "0.005 m", "the same edge shown in metres reads 0.005 m");
  d8test::Check(CurveLengthReadout(edge, mm, UnitSystem::Inches, 4) == "0.1969 in" && CurveLengthReadout(edge, mm, UnitSystem::Inches, 6) == "0.196850 in" && CurveLengthReadout(edge, mm, UnitSystem::Inches, 0) == "0 in", "shown in inches (5 / 25.4 = 0.1968504): 0.1969 with 4 decimals, 0.196850 with 6, 0 with none");
  d8test::Check(CurveLengthReadout(edge, mm, UnitSystem::Feet, 5) == "0.01640 ft" && CurveLengthReadout(edge, mm, UnitSystem::Kilometers, 7) == "0.0000050 km", "shown in feet (5 / 304.8 = 0.0164042) 0.01640 ft, in kilometres (5e-6) 0.0000050 km");
  // A model in metres: the same coordinates are 5 m; in millimetres 5000.
  d8test::Check(CurveLengthReadout(edge, UnitSystem::Meters, UnitSystem::Millimeters, 1) == "5000.0 mm" && CurveLengthReadout(edge, UnitSystem::Meters, UnitSystem::Meters, 1) == "5.0 m" && CurveLengthReadout(edge, UnitSystem::Feet, UnitSystem::Inches, 1) == "60.0 in",
                "the same coordinates in a metre model read 5000.0 mm and 5.0 m; in a foot model 5 ft = 60.0 in");
  // A diagonal in space (1, 2, 2): sqrt(1 + 4 + 4) = 3.
  d8test::Check(CurveLengthReadout(NurbsCurve::FromControlPoints({Point3d(0, 0, 0), Point3d(1, 2, 2)}, 1), UnitSystem::Feet, UnitSystem::Feet, 2) == "3.00 ft", "an edge (0,0,0)-(1,2,2) reads 3.00 ft in a foot model");
  // A polyline (0,0,0) (3,4,0) (3,4,12): 5 + 12 = 17.
  const NurbsCurve poly = NurbsCurve::FromControlPoints({Point3d(0, 0, 0), Point3d(3, 4, 0), Point3d(3, 4, 12)}, 1);
  d8test::Check(CurveLengthReadout(poly, UnitSystem::Meters, UnitSystem::Meters, 1) == "17.0 m" && CurveLengthReadout(poly, UnitSystem::Meters, UnitSystem::Kilometers, 4) == "0.0170 km", "a polyline of edges 5 and 12 reads 17.0 m, and 0.0170 km");
  // Arcs and circles: r x sweep and 2 pi r. Quarter circle r = 2: pi = 3.14159265; half circle r = 1.5: 1.5 pi = 4.71238898; circle r = 5: 10 pi = 31.4159265.
  d8test::Check(CurveLengthReadout(Arc(Point3d(0, 0, 0), 2.0, kPi / 2), mm, mm, 4) == "3.1416 mm", "a quarter circle of radius 2 reads 3.1416 mm (pi)");
  d8test::Check(CurveLengthReadout(Arc(Point3d(4, 4, 0), 1.5, kPi), mm, mm, 2) == "4.71 mm", "a half circle of radius 1.5 reads 4.71 mm (1.5 pi)");
  d8test::Check(CurveLengthReadout(Arc(Point3d(0, 0, 0), 5.0, 2 * kPi), mm, mm, 3) == "31.416 mm", "a circle of radius 5 reads 31.416 mm (10 pi)");
  d8test::Check(CurveLengthReadout(Arc(Point3d(0, 0, 0), 2.0, kPi / 2), mm, mm, 9) == "3.141592654 mm" && CurveLengthReadout(Arc(Point3d(0, 0, 0), 5.0, 2 * kPi), mm, mm, 9) == "31.415926536 mm", "to 9 decimals the quarter circle of radius 2 reads 3.141592654 mm and the circle of radius 5 reads 31.415926536 mm (pi and 10 pi)");
  d8test::Check(CurveLengthReadout(Arc(Point3d(0, 0, 0), 5.0, 2 * kPi), mm, UnitSystem::Centimeters, 4) == "3.1416 cm", "and 3.1416 cm shown in centimetres");
  d8test::Check(CurveLengthReadout(Arc(Point3d(0, 0, 0), 0.5, 3 * kPi / 2), mm, mm, 5) == "2.35619 mm", "a three-quarter arc of radius 0.5 reads 2.35619 mm (0.75 pi)");
  // A free-form curve: the parabola with control points (0,0) (5,10) (10,0) is C(t) = (10 t, 20 t (1 - t)), speed |C'| = sqrt(100 + u^2) with u = 20 - 40 t, so
  // L = (1/40) integral of sqrt(100 + u^2) du from -20 to 20 = (1/20) (10 sqrt(500) + 50 asinh(2)) = 0.5 sqrt(500) + 2.5 asinh(2) = 14.7894 (closed form).
  const NurbsCurve para = NurbsCurve::FromControlPoints({Point3d(0, 0, 0), Point3d(5, 10, 0), Point3d(10, 0, 0)}, 2);
  const double closed = 0.5 * std::sqrt(500.0) + 2.5 * std::asinh(2.0);
  char want[64];
  std::snprintf(want, sizeof want, "%.4f m", closed);
  d8test::Check(CurveLengthReadout(para, UnitSystem::Meters, UnitSystem::Meters, 4) == want && std::fabs(closed - 14.7894) < 1e-4, "a parabola arc reads its closed-form length 14.7894 m");
  // No unit on either side: the number alone in model units.
  d8test::Check(CurveLengthReadout(edge, UnitSystem::None, mm, 1) == "5.0" && CurveLengthReadout(edge, mm, UnitSystem::None, 2) == "5.00" && CurveLengthReadout(edge, UnitSystem::None, UnitSystem::None, 0) == "5", "with no unit on either side the number is the length in model units and no unit text is added");
  // A zero-length edge.
  d8test::Check(CurveLengthReadout(NurbsCurve::FromControlPoints({Point3d(2, 2, 2), Point3d(2, 2, 2)}, 1), mm, mm, 2) == "0.00 mm", "an edge of zero length reads 0.00 mm");
}

}  // namespace
