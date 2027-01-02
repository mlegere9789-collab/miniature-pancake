// Tests of include/dino8/kernel/bim10_slab.h (Register row D8-ARCHICAD-TOOLBOX-0022): slab outlines with straight and curved edges, rectangles and
// rotated rectangles, and the slab quantities from thickness and reference plane. Expected values are closed forms: the half disc pi / 2, the quarter
// disc pi / 4, a circle from two half circles, a square with a half-circle edge 4 + pi / 2, the circular segment r^2 / 2 (theta - sin theta) of an arc
// of 253.74 degrees (chord 2, sine of half the angle 0.8, radius 1.25, checked as circle minus the minor segment), rotation of the corners of a rectangle.
#include <cmath>
#include <vector>

#include "dino8/kernel/bim10_slab.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::bim10;

constexpr double kPi = 3.14159265358979323846;
bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

// D8-ARCHICAD-TOOLBOX-0022 (narrowed): a slab outline is a polygon whose edges are straight or circular arcs (bulge = tan(angle / 4), positive
// counter-clockwise from the edge start), or a rectangle, or a rectangle rotated about its centre; its area, perimeter, volume (area x thickness)
// and top and bottom elevations follow from the thickness and the reference plane (top, bottom or middle) elevation; fewer than 3 vertices, an arc on a
// zero-length edge, a thickness of 0 or less are refused; either winding gives the same positive area.
D8_EXTRA_TEST(Sq10BimSlabOutlineWithCurvedEdges) {
  const OutlineQuantities sq = OutlineArea(RectangleOutline(0, 0, 1, 1));
  d8test::Check(sq.ok && Near(sq.area, 1.0, 1e-12) && Near(sq.perimeter, 4.0, 1e-12), "outline: unit square, area 1, perimeter 4");
  const OutlineQuantities hd = OutlineArea({{1, 0, 1.0}, {-1, 0, 0.0}, {0, 0, 0.0}});
  d8test::Check(hd.ok && Near(hd.area, kPi / 2.0, 1e-12) && Near(hd.perimeter, kPi + 2.0, 1e-12), "outline: a half circle of radius 1 (bulge 1) closed by its diameter: area pi/2, perimeter pi + 2");
  const double q = 0.41421356237309503;  // tan(pi / 8): a quarter circle
  const OutlineQuantities four = OutlineArea({{1, 0, q}, {0, 1, q}, {-1, 0, q}, {0, -1, q}});
  d8test::Check(four.ok && Near(four.area, kPi, 1e-12) && Near(four.perimeter, 2.0 * kPi, 1e-12), "outline: four quarter arcs make the unit disc: area pi, perimeter 2 pi");
  const double t3 = std::tan(kPi / 6.0);  // tan(30 degrees): an arc of 120 degrees
  const OutlineQuantities three = OutlineArea({{1, 0, t3}, {-0.5, 0.8660254037844386, t3}, {-0.5, -0.8660254037844386, t3}});
  d8test::Check(three.ok && Near(three.area, kPi, 1e-9) && Near(three.perimeter, 2.0 * kPi, 1e-9), "outline: three arcs of 120 degrees (bulge tan 30) between points 120 degrees apart make the unit disc");
  const OutlineQuantities quarter = OutlineArea({{0, 0, 0.0}, {1, 0, 0.41421356237309503}, {0, 1, 0.0}});
  d8test::Check(quarter.ok && Near(quarter.area, kPi / 4.0, 1e-12) && Near(quarter.perimeter, 2.0 + kPi / 2.0, 1e-12), "outline: a quarter circle (bulge tan(pi/8)) is a quarter disc: area pi/4, perimeter 2 + pi/2");
  const OutlineQuantities bump = OutlineArea({{0, 0, 1.0}, {2, 0, 0.0}, {2, 2, 0.0}, {0, 2, 0.0}});
  d8test::Check(bump.ok && Near(bump.area, 4.0 + kPi / 2.0, 1e-12) && Near(bump.perimeter, 6.0 + kPi, 1e-12), "outline: a 2 x 2 square whose bottom edge is a half circle bulging outward: area 4 + pi/2, perimeter 6 + pi");
  const OutlineQuantities dent = OutlineArea({{0, 0, -1.0}, {2, 0, 0.0}, {2, 2, 0.0}, {0, 2, 0.0}});
  d8test::Check(dent.ok && Near(dent.area, 4.0 - kPi / 2.0, 1e-12) && Near(dent.perimeter, 6.0 + kPi, 1e-12), "outline: the same edge bulging inward (bulge -1): area 4 - pi/2, perimeter unchanged");
  const OutlineQuantities cw = OutlineArea({{0, 2, 0.0}, {2, 2, 0.0}, {2, 0, 0.0}, {0, 0, 1.0}});
  d8test::Check(cw.ok && Near(cw.area, 4.0 - kPi / 2.0, 1e-12), "outline: walked clockwise the bulge of the same edge turns inward: the area of the mirror image is 4 - pi/2, the winding does not change the sign of the area");
  const OutlineQuantities major = OutlineArea({{0, 0, 0.0}, {4, 0, 0.0}, {4, 4, 0.0}, {0, 4, 2.0}});
  d8test::Check(major.ok && Near(major.area, 32.839358972426126, 1e-9) && Near(major.perimeter, 23.071487177940902, 1e-9), "outline: a 4 x 4 square with a major arc of bulge 2 (253.74 degrees, radius 2.5) on its left edge: area 16 + 16.8394, perimeter 12 + 11.0715");
  d8test::Check(!OutlineArea({{0, 0, 0}, {1, 1, 0}}).ok && !OutlineArea({}).ok && !OutlineArea({{0, 0, 0}, {1, 0, 0}}).ok, "outline refused: fewer than 3 vertices");
  d8test::Check(!OutlineArea({{0, 0, 0}, {1, 0, 0.5}, {1, 0, 0}, {0, 1, 0}}).ok, "outline refused: a curved edge between two coincident vertices");
  d8test::Check(!OutlineArea({{0, 0, std::nan("")}, {1, 0, 0}, {0, 1, 0}}).ok, "outline refused: a bulge that is not a number");

  const std::vector<SlabVertex> rr = RotatedRectangleOutline(5, 5, 4, 2, 30.0);
  d8test::Check(rr.size() == 4 && Near(rr[2].x, 6.232050807568878, 1e-12) && Near(rr[2].y, 6.866025403784438, 1e-12) && Near(rr[0].x, 5.0 - 2.0 * std::cos(kPi / 6.0) + 1.0 * 0.5, 1e-12), "rotated rectangle: corner (2, 1) of the 4 x 2 rectangle turned 30 degrees about (5, 5) is (6.2321, 6.8660)");
  const OutlineQuantities rq = OutlineArea(rr);
  d8test::Check(rq.ok && Near(rq.area, 8.0, 1e-12) && Near(rq.perimeter, 12.0, 1e-12), "rotated rectangle: the area 8 and perimeter 12 do not depend on the angle");
  const std::vector<SlabVertex> r90 = RotatedRectangleOutline(5, 5, 4, 2, 90.0);
  d8test::Check(Near(r90[0].x, 6.0, 1e-12) && Near(r90[0].y, 3.0, 1e-12) && Near(r90[1].x, 6.0, 1e-12) && Near(r90[1].y, 7.0, 1e-12) && Near(r90[2].x, 4.0, 1e-12) && Near(r90[2].y, 7.0, 1e-12), "rotated rectangle: at 90 degrees the 4 x 2 rectangle stands upright, corners (6, 3), (6, 7), (4, 7), (4, 3)");
  const std::vector<SlabVertex> r0 = RotatedRectangleOutline(1, 2, 6, 4, 0.0);
  d8test::Check(Near(r0[0].x, -2.0, 1e-12) && Near(r0[0].y, 0.0, 1e-12) && Near(r0[2].x, 4.0, 1e-12) && Near(r0[2].y, 4.0, 1e-12), "rotated rectangle: at 0 degrees the corners are (-2, 0) .. (4, 4)");
  const std::vector<SlabVertex> rect = RectangleOutline(4, 3, 1, 0);
  d8test::Check(rect.size() == 4 && rect[0].x == 1.0 && rect[0].y == 0.0 && rect[2].x == 4.0 && rect[2].y == 3.0 && Near(OutlineArea(rect).area, 9.0, 1e-12), "rectangle: two opposite corners in any order give the corners (1, 0) .. (4, 3), area 9");

  const std::vector<SlabVertex> r = RotatedRectangleOutline(5, 5, 4, 2, 30.0);
  const SlabQuantities top = SlabFromOutline(r, 0.3, SlabReference::Top, 3.0);
  d8test::Check(top.ok && Near(top.area, 8.0, 1e-12) && Near(top.perimeter, 12.0, 1e-12) && Near(top.volume, 2.4, 1e-12) && Near(top.topZ, 3.0, 1e-12) && Near(top.bottomZ, 2.7, 1e-12), "slab: area 8 x thickness 0.3 = 2.4 m3; reference plane at the top 3.0: bottom 2.7");
  const SlabQuantities bot = SlabFromOutline(r, 0.3, SlabReference::Bottom, 3.0);
  d8test::Check(bot.ok && Near(bot.bottomZ, 3.0, 1e-12) && Near(bot.topZ, 3.3, 1e-12) && Near(bot.volume, 2.4, 1e-12), "slab: reference plane at the bottom 3.0: top 3.3");
  const SlabQuantities mid = SlabFromOutline(r, 0.3, SlabReference::Middle, 3.0);
  d8test::Check(mid.ok && Near(mid.topZ, 3.15, 1e-12) && Near(mid.bottomZ, 2.85, 1e-12), "slab: reference plane in the middle 3.0: 3.15 and 2.85");
  const SlabQuantities curved = SlabFromOutline({{0, 0, 1.0}, {2, 0, 0.0}, {2, 2, 0.0}, {0, 2, 0.0}}, 0.2, SlabReference::Top, 0.0);
  d8test::Check(curved.ok && Near(curved.volume, (4.0 + kPi / 2.0) * 0.2, 1e-12) && Near(curved.bottomZ, -0.2, 1e-12), "slab: a curved outline has volume area x 0.2");
  d8test::Check(!SlabFromOutline(r, 0.0, SlabReference::Top, 0.0).ok && !SlabFromOutline(r, -0.2, SlabReference::Top, 0.0).ok && !SlabFromOutline(r, std::nan(""), SlabReference::Top, 0.0).ok && !SlabFromOutline({{0, 0, 0}, {1, 0, 0}}, 0.2, SlabReference::Top, 0.0).ok && !SlabFromOutline(r, 0.2, SlabReference::Top, std::nan("")).ok, "slab refused: thickness 0, negative or not a number, fewer than 3 vertices, a reference elevation that is not a number");
  const SlabQuantities none = SlabFromOutline({{0, 0, 0}, {1, 0, 0}}, 0.2, SlabReference::Top, 1.0);
  d8test::Check(none.volume == 0.0 && none.area == 0.0 && none.topZ == 0.0, "slab: a refused slab has no quantities");
}
}  // namespace
