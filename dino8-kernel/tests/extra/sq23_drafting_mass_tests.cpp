// SQ23 drafting: mass properties of planar regions (cad2d_sq23_mass.h, RegionMassProperties). Row D8-AUTOCAD-SPLIT-9954 (narrowed): the area, perimeter, centroid, moments
// of inertia, product of inertia, radii of gyration and principal moments of closed polylines with straight and arc sides and of regions with islands.
// Oracle: the textbook closed forms of simple shapes, written out in the comments before each check: a rectangle b x h (A = bh, Ix = b h^3 / 3 about its base, centroidal bh^3/12,
// product of inertia (b^2/2)(h^2/2) about a corner); a right triangle with legs b and h (centroidal b h^3/36, h b^3/36 and -b^2 h^2 / 72, about the corner b h^3/12, h b^3/12,
// b^2 h^2/24); a circle (A = pi r^2, centroidal pi r^4 / 4, radius of gyration r/2); a half disc (A = pi r^2 / 2, centroid 4r/(3 pi) from the flat side, pi r^4 / 8 about the flat
// side, centroidal (pi/8 - 8/(9 pi)) r^4); a quarter disc (A = pi r^2 / 4, pi r^4 / 16 about each straight side, r^4 / 8 product); a circular segment of sweep phi and radius r (area
// r^2 (phi - sin phi) / 2, centroid 4 r sin^3(phi/2) / (3 (phi - sin phi)) from the circle centre); the parallel axis theorem; the principal moments of a tensor.
#include <algorithm>
#include <cmath>
#include <vector>

#include "dino8/kernel/cad2d_sq23_mass.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::cad2d;
using namespace dino8::kernel::cad2d::sq23;

constexpr double kPiT = 3.14159265358979323846;
bool Near(double a, double b, double rel = 1e-9) { return std::fabs(a - b) <= rel * std::max(1.0, std::fabs(b)); }
MassLoop Rect(double x, double y, double w, double h, bool ccw = true) {
  MassLoop l{{{x, y}, 0}, {{x + w, y}, 0}, {{x + w, y + h}, 0}, {{x, y + h}, 0}};
  if (!ccw) std::reverse(l.begin(), l.end());
  return l;
}
MassLoop Circle(double cx, double cy, double r, double b = 1) { return MassLoop{{{cx - r, cy}, b}, {{cx + r, cy}, b}}; }

D8_EXTRA_TEST(Sq23MassPropertiesOfPolygonRegions) {
  // Rectangle 10 x 5 at the origin: area 50, perimeter 30, centroid (5,2.5); Ix = 10 * 5^3 / 3 = 416.6667, Iy = 5 * 10^3 / 3 = 1666.6667, Ixy = 50 * 12.5 = 625;
  // radii about those axes sqrt(Ix / A) = 5 / sqrt 3 = 2.88675 and 10 / sqrt 3 = 5.77350; centroidal Ix = 10 * 125 / 12 = 104.16667, Iy = 5 * 1000 / 12 = 416.66667, Ixy = 625 - 50 * 5 * 2.5 = 0;
  // centroidal radii 5 / sqrt 12 = 1.443376 and 10 / sqrt 12 = 2.886751; polar 520.8333; principal 416.6667 and 104.1667.
  MassProps m = RegionMassProperties(Rect(0, 0, 10, 5));
  d8test::Check(m.ok && Near(m.area, 50) && Near(m.perimeter, 30) && Near(m.centroid.x, 5) && Near(m.centroid.y, 2.5), "10 x 5: area 50, perimeter 30, centroid (5,2.5)");
  d8test::Check(Near(m.ix, 10.0 * 125 / 3) && Near(m.iy, 5.0 * 1000 / 3) && Near(m.ixy, 625), "10 x 5: Ix = 416.667, Iy = 1666.667, Ixy = 625 about the origin");
  d8test::Check(Near(m.rx, 5 / std::sqrt(3.0)) && Near(m.ry, 10 / std::sqrt(3.0)), "10 x 5: radii of gyration 2.88675 and 5.77350");
  d8test::Check(Near(m.ixc, 10.0 * 125 / 12) && Near(m.iyc, 5.0 * 1000 / 12) && std::fabs(m.ixyc) < 1e-9 && Near(m.rxc, 5 / std::sqrt(12.0)) && Near(m.ryc, 10 / std::sqrt(12.0)), "10 x 5: centroidal moments 104.1667 and 416.6667, no product, radii 1.443376 and 2.886751");
  d8test::Check(Near(m.polar, 10.0 * 125 / 12 + 5.0 * 1000 / 12) && Near(m.i1, 5.0 * 1000 / 12) && Near(m.i2, 10.0 * 125 / 12), "10 x 5: polar 520.8333, principal 416.6667 and 104.1667");
  // The same rectangle clockwise, and moved by (100,200): the centroidal figures do not change; the figures about the origin follow the parallel axis theorem:
  // Ix = 104.16667 + 50 * 202.5^2, Iy = 416.66667 + 50 * 105^2, Ixy = 0 + 50 * 105 * 202.5.
  const MassProps cw = RegionMassProperties(Rect(0, 0, 10, 5, false));
  d8test::Check(cw.ok && Near(cw.area, 50) && Near(cw.ix, m.ix) && Near(cw.iy, m.iy) && Near(cw.ixy, m.ixy) && Near(cw.centroid.x, 5), "the same rectangle clockwise gives the same figures");
  const MassProps mv = RegionMassProperties(Rect(100, 200, 10, 5));
  d8test::Check(Near(mv.centroid.x, 105) && Near(mv.centroid.y, 202.5) && Near(mv.ixc, 10.0 * 125 / 12, 1e-9) && Near(mv.iyc, 5.0 * 1000 / 12, 1e-9) && Near(mv.ix, 10.0 * 125 / 12 + 50 * 202.5 * 202.5) &&
                    Near(mv.iy, 5.0 * 1000 / 12 + 50 * 105.0 * 105.0) && Near(mv.ixy, 50 * 105.0 * 202.5),
                "moved by (100,200): centroid (105,202.5), centroidal moments the same, moments about the origin by the parallel axis theorem");
  // Right triangle (0,0) (6,0) (0,8): area 24, perimeter 6 + 8 + 10, centroid (2, 8/3); about the origin Ix = 6 * 512 / 12 = 256, Iy = 8 * 216 / 12 = 144, Ixy = 36 * 64 / 24 = 96;
  // centroidal 6 * 512 / 36 = 85.3333, 8 * 216 / 36 = 48, -36 * 64 / 72 = -32; principal moments 66.6667 +- sqrt(18.6667^2 + 32^2) = 103.71318 and 29.62015.
  m = RegionMassProperties({{{0, 0}, 0}, {{6, 0}, 0}, {{0, 8}, 0}});
  d8test::Check(m.ok && Near(m.area, 24) && Near(m.perimeter, 24) && Near(m.centroid.x, 2) && Near(m.centroid.y, 8.0 / 3), "triangle 6 x 8: area 24, perimeter 24, centroid (2, 2.6667)");
  d8test::Check(Near(m.ix, 256) && Near(m.iy, 144) && Near(m.ixy, 96), "triangle: Ix = 256, Iy = 144, Ixy = 96 about the origin");
  d8test::Check(Near(m.ixc, 6.0 * 512 / 36) && Near(m.iyc, 48) && Near(m.ixyc, -32), "triangle: centroidal 85.3333, 48 and the product -32");
  d8test::Check(Near(m.i1, 103.71318397186613) && Near(m.i2, 29.620149361467178) && Near(m.i1 * m.i2, 85.33333333333333 * 48 - 32 * 32, 1e-9) && Near(m.i1 + m.i2, m.polar), "triangle: principal moments 103.713 and 29.6201 (their product is Ix Iy - Ixy^2)");
  // L shape (0,0) (4,0) (4,1) (1,1) (1,3) (0,3): rectangle 4x1 and rectangle 1x2 on top: area 6, centroid x = (4*2 + 2*0.5) / 6 = 1.5, y = (4*0.5 + 2*2) / 6 = 1.0.
  // Iy about the origin = (1 * 4^3 / 3) + (2 * 1^3 / 3) = 21.3333 + 0.6667 = 22; Ix = (4 * 1^3 / 3) + (1 * (3^3 - 1^3) / 3) = 1.3333 + 8.6667 = 10; Ixy = (8 * 0.5 ... ) by parts: 4x1: (16/2)(1/2) = 4; 1x2 on y 1..3: (1/2)(9/2 - 1/2) = 2 -> 6.
  m = RegionMassProperties({{{0, 0}, 0}, {{4, 0}, 0}, {{4, 1}, 0}, {{1, 1}, 0}, {{1, 3}, 0}, {{0, 3}, 0}});
  d8test::Check(m.ok && Near(m.area, 6) && Near(m.perimeter, 14) && Near(m.centroid.x, 1.5) && Near(m.centroid.y, 1.0) && Near(m.iy, 22) && Near(m.ix, 10) && Near(m.ixy, 6), "L shape: area 6, perimeter 14, centroid (1.5,1), Ix = 10, Iy = 22, Ixy = 6");
  // Refusals: a point, two coincident points, three points on a line (no area), a coordinate that is not a number.
  d8test::Check(!RegionMassProperties({{{0, 0}, 0}}).ok && !RegionMassProperties({{{1, 1}, 0}, {{1, 1}, 0}}).ok && !RegionMassProperties({{{0, 0}, 0}, {{1, 1}, 0}, {{2, 2}, 0}}).ok &&
                    !RegionMassProperties({{{0, 0}, 0}, {{std::nan(""), 0}, 0}, {{0, 1}, 0}}).ok && !RegionMassProperties({}).ok,
                "no region from a point, coincident points, collinear points, a NaN or nothing");
}

D8_EXTRA_TEST(Sq23MassPropertiesOfArcsAndIslands) {
  // Circle of radius 3 about (1,2) as two half circles (bulge 1 each): area 9 pi, perimeter 6 pi, centroid (1,2); centroidal Ix = Iy = pi r^4 / 4 = 81 pi / 4, no product, radii r / 2 = 1.5,
  // polar pi r^4 / 2; about the origin Ix = 81 pi / 4 + 9 pi * 4 (the centre is 2 above), Iy = 81 pi / 4 + 9 pi * 1, Ixy = 9 pi * 1 * 2.
  MassProps m = RegionMassProperties(Circle(1, 2, 3));
  d8test::Check(m.ok && Near(m.area, 9 * kPiT) && Near(m.perimeter, 6 * kPiT) && Near(m.centroid.x, 1) && Near(m.centroid.y, 2), "circle r 3 about (1,2): area 9 pi, perimeter 6 pi, centroid (1,2)");
  d8test::Check(Near(m.ixc, 81 * kPiT / 4) && Near(m.iyc, 81 * kPiT / 4) && std::fabs(m.ixyc) < 1e-9 && Near(m.rxc, 1.5) && Near(m.ryc, 1.5) && Near(m.polar, 81 * kPiT / 2), "circle: centroidal moments 81 pi / 4, radii 1.5, polar 81 pi / 2");
  d8test::Check(Near(m.ix, 81 * kPiT / 4 + 9 * kPiT * 4) && Near(m.iy, 81 * kPiT / 4 + 9 * kPiT * 1) && Near(m.ixy, 9 * kPiT * 2), "circle: about the origin by the parallel axis theorem");
  // Clockwise circle (bulge -1): the same.
  const MassProps ccw = m;
  m = RegionMassProperties(Circle(1, 2, 3, -1));
  d8test::Check(m.ok && Near(m.area, ccw.area) && Near(m.ix, ccw.ix) && Near(m.ixy, ccw.ixy) && Near(m.perimeter, ccw.perimeter), "the circle drawn clockwise gives the same figures");
  // Half disc r = 3: the arc from (3,0) over the top to (-3,0) (bulge 1), then the flat side. Area 4.5 pi, perimeter 3 pi + 6, centroid (0, 4/pi);
  // Ix = Iy = pi r^4 / 8 = 81 pi / 8 about the flat side and the axis of symmetry, Ixy = 0; centroidal Ix = (pi/8 - 8/(9 pi)) * 81 = 8.890314.
  m = RegionMassProperties({{{3, 0}, 1}, {{-3, 0}, 0}});
  d8test::Check(m.ok && Near(m.area, 4.5 * kPiT) && Near(m.perimeter, 3 * kPiT + 6) && std::fabs(m.centroid.x) < 1e-9 && Near(m.centroid.y, 4 / kPiT), "half disc r 3: area 4.5 pi, perimeter 3 pi + 6, centroid (0, 4/pi)");
  d8test::Check(Near(m.ix, 81 * kPiT / 8) && Near(m.iy, 81 * kPiT / 8) && std::fabs(m.ixy) < 1e-9 && Near(m.ixc, (kPiT / 8 - 8 / (9 * kPiT)) * 81), "half disc: Ix = Iy = 81 pi / 8, no product, centroidal Ix = 8.890314");
  // Quarter disc r = 3 at the origin: (0,0), (3,0) with the bulge tan(pi / 8) = sqrt 2 - 1 to (0,3), then back along the straight side. Area 9 pi / 4, perimeter 6 + 1.5 pi,
  // centroid (4 r / (3 pi)) = 1.273240 both ways, Ix = Iy = pi r^4 / 16 = 81 pi / 16, Ixy = r^4 / 8 = 10.125.
  m = RegionMassProperties({{{0, 0}, 0}, {{3, 0}, std::sqrt(2.0) - 1}, {{0, 3}, 0}});
  d8test::Check(m.ok && Near(m.area, 9 * kPiT / 4) && Near(m.perimeter, 6 + 1.5 * kPiT) && Near(m.centroid.x, 4 / kPiT) && Near(m.centroid.y, 4 / kPiT), "quarter disc r 3: area 9 pi / 4, perimeter 6 + 1.5 pi, centroid (1.27324,1.27324)");
  d8test::Check(Near(m.ix, 81 * kPiT / 16) && Near(m.iy, 81 * kPiT / 16) && Near(m.ixy, 10.125), "quarter disc: Ix = Iy = 81 pi / 16, Ixy = 10.125");
  // A rectangle 10 x 5 whose top side (from (10,5) to (0,5)) is an arc of bulge 0.5 outward (north): a circular segment of chord 10 and bulge 0.5: sagitta 2.5, sweep 4 atan 0.5,
  // radius 10 / (2 sin(sweep / 2)) = 6.25, segment area r^2 (sweep - sin sweep) / 2; its centroid lies 4 r sin^3(sweep/2) / (3 (sweep - sin sweep)) from the circle centre, which is at y = 5 + 2.5 - 6.25 = 1.25.
  const double phi = 4 * std::atan(0.5), r = 10 / (2 * std::sin(phi / 2)), seg = r * r / 2 * (phi - std::sin(phi));
  const double segy = 1.25 + 4 * r * std::pow(std::sin(phi / 2), 3) / (3 * (phi - std::sin(phi)));
  m = RegionMassProperties({{{0, 0}, 0}, {{10, 0}, 0}, {{10, 5}, 0.5}, {{0, 5}, 0}});
  d8test::Check(m.ok && Near(r, 6.25) && Near(m.area, 50 + seg) && Near(m.perimeter, 5 + 5 + 10 + r * phi) && Near(m.centroid.x, 5) && Near(m.centroid.y, (50 * 2.5 + seg * segy) / (50 + seg)), "rectangle with a bulging top: area 50 + segment, centroid by the composite rule");
  // The bulge negative on the same side cuts the segment out of the rectangle: area 50 - segment; the centroid is that of the rectangle less the segment (the segment's centroid is 5 - (segy - 5)... mirrored about y = 5: 10 - segy).
  m = RegionMassProperties({{{0, 0}, 0}, {{10, 0}, 0}, {{10, 5}, -0.5}, {{0, 5}, 0}});
  d8test::Check(m.ok && Near(m.area, 50 - seg) && Near(m.perimeter, 5 + 5 + 10 + r * phi) && Near(m.centroid.y, (50 * 2.5 - seg * (10 - segy)) / (50 - seg)), "a bulge of -0.5 cuts the segment out: area 50 - segment");
  // Islands: the 10 x 5 rectangle with a circular hole r = 1 at its centre (5,2.5): area 50 - pi, perimeter 30 + 2 pi, centroid (5,2.5) by symmetry; centroidal Ix = 104.16667 - pi/4, Iy = 416.66667 - pi/4.
  m = RegionMassProperties(Rect(0, 0, 10, 5), {Circle(5, 2.5, 1)});
  d8test::Check(m.ok && Near(m.area, 50 - kPiT) && Near(m.perimeter, 30 + 2 * kPiT) && Near(m.centroid.x, 5) && Near(m.centroid.y, 2.5), "rectangle with a round hole: area 50 - pi, perimeter 30 + 2 pi, centroid (5,2.5)");
  d8test::Check(Near(m.ixc, 10.0 * 125 / 12 - kPiT / 4) && Near(m.iyc, 5.0 * 1000 / 12 - kPiT / 4) && std::fabs(m.ixyc) < 1e-9, "rectangle with a round hole: centroidal moments less pi / 4");
  // The hole's direction does not matter, and a hole off centre moves the centroid: hole r 1 at (2,2.5): area 50 - pi, centroid x = (50 * 5 - pi * 2) / (50 - pi).
  m = RegionMassProperties(Rect(0, 0, 10, 5), {Circle(2, 2.5, 1, -1)});
  d8test::Check(m.ok && Near(m.area, 50 - kPiT) && Near(m.centroid.x, (250 - 2 * kPiT) / (50 - kPiT)) && Near(m.centroid.y, 2.5), "an off-centre hole drawn clockwise: area 50 - pi, centroid x = (250 - 2 pi) / (50 - pi)");
  // Two holes: r 1 at (2,2.5) and a square 2 x 2 at (6..8, 1.5..3.5): area 50 - pi - 4, perimeter 30 + 2 pi + 8.
  m = RegionMassProperties(Rect(0, 0, 10, 5), {Circle(2, 2.5, 1), Rect(6, 1.5, 2, 2)});
  d8test::Check(m.ok && Near(m.area, 46 - kPiT) && Near(m.perimeter, 38 + 2 * kPiT) && Near(m.centroid.x, (250 - 2 * kPiT - 4 * 7) / (46 - kPiT)), "two holes: area 46 - pi, perimeter 38 + 2 pi, centroid x = (250 - 2 pi - 28) / (46 - pi)");
  // An island as large as the region or larger leaves nothing.
  d8test::Check(!RegionMassProperties(Rect(0, 0, 4, 4), {Rect(0, 0, 4, 4)}).ok && !RegionMassProperties(Rect(0, 0, 4, 4), {Rect(-1, -1, 6, 6)}).ok, "an island as big as, or bigger than, the region is refused");
  d8test::Check(!RegionMassProperties(Rect(0, 0, 4, 4), {MassLoop{{{1, 1}, 0}}}).ok, "an island that is not a loop is refused");
}

}  // namespace
