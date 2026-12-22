// SQ24 bim: D8-GH-KARAMBA-5705 -- area, second moments, centroid and principal-axis angle of closed polyline sections with holes
// (include/dino8/kernel/sq24_bim_section.h, src/sq24_bim_section.cpp). Expected values are the closed forms of the common shapes
// (b h^3 / 12, the parallel-axis theorem, the right-triangle formulas b h^3 / 36 and -b^2 h^2 / 72, the rotation law of the second
// moments) written out below; the L section and the eccentric holes are composed from rectangles by a separate reference
// (CompRect) that shares no code with the polygon integrator under test.
#include <cmath>
#include <vector>

#include "dino8/kernel/sq24_bim_section.h"
#include "test_registry.h"

namespace {
using dino8::kernel::ComputePolygonSection;
using dino8::kernel::PolygonSectionProps;
using dino8::kernel::SecPt;

bool Rel(double a, double b, double rel = 1e-9) { return std::fabs(a - b) <= rel * std::fmax(1.0, std::fabs(b)); }

std::vector<SecPt> Rect(double x0, double y0, double x1, double y1) { return {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}; }
std::vector<SecPt> Reversed(std::vector<SecPt> v) { return std::vector<SecPt>(v.rbegin(), v.rend()); }

// Reference by composition of axis-parallel rectangles (sign +1 solid, -1 void): A, centroid and the moments about the centroid by
// the parallel-axis theorem I = sum (b h^3/12 + A dy^2), Iy = sum (h b^3/12 + A dx^2), Ixy = sum A dx dy.
struct CompRect { double x0, y0, x1, y1, sign; };
struct Ref { double a, cx, cy, ix, iy, ixy; };
Ref Compose(const std::vector<CompRect>& rs) {
  Ref r{0, 0, 0, 0, 0, 0};
  double sx = 0, sy = 0;
  for (const CompRect& c : rs) {
    const double a = c.sign * (c.x1 - c.x0) * (c.y1 - c.y0);
    r.a += a;
    sx += a * (c.x0 + c.x1) / 2;
    sy += a * (c.y0 + c.y1) / 2;
  }
  r.cx = sx / r.a;
  r.cy = sy / r.a;
  for (const CompRect& c : rs) {
    const double b = c.x1 - c.x0, h = c.y1 - c.y0, a = c.sign * b * h;
    const double dx = (c.x0 + c.x1) / 2 - r.cx, dy = (c.y0 + c.y1) / 2 - r.cy;
    r.ix += c.sign * b * h * h * h / 12 + a * dy * dy;
    r.iy += c.sign * h * b * b * b / 12 + a * dx * dx;
    r.ixy += a * dx * dy;
  }
  return r;
}

bool Matches(const PolygonSectionProps& p, const Ref& r, double rel = 1e-9) {
  return p.valid && Rel(p.area, r.a, rel) && Rel(p.cx, r.cx, rel) && Rel(p.cy, r.cy, rel) && Rel(p.ix, r.ix, rel) && Rel(p.iy, r.iy, rel) &&
         Rel(p.ixy, r.ixy, rel);
}

// Clause list (Register row D8-GH-KARAMBA-5705): area; centroid; Ix; Iy; Ixy; principal moments; principal-axis angle incl. its sign
// and the 0 / 90 degree limits; either vertex order; repeated closing vertex; holes (centred, eccentric, two, either order);
// refusals (two vertices, zero area, hole outside the outer loop, holes removing all the material).
// 200 x 400 rectangle (x wide, y tall) with its corner at (10, 20), in mm: A = 80000, centroid (110, 220), Ix = 200 * 400^3 / 12 =
// 1.0666667e9 about the horizontal axis, Iy = 400 * 200^3 / 12 = 2.6666667e8, Ixy = 0. Ix > Iy: the major axis is the x axis, 0 degrees.
D8_EXTRA_TEST(Sq24SectionRectangleAndAxisAngle) {
  const PolygonSectionProps r = ComputePolygonSection(Rect(10, 20, 210, 420), {});
  d8test::Check(r.valid && Rel(r.area, 80000.0) && Rel(r.cx, 110.0) && Rel(r.cy, 220.0), "section: rectangle 200 x 400 at (10,20) has A 80000 and centroid (110, 220)");
  d8test::Check(Rel(r.ix, 200.0 * 400 * 400 * 400 / 12.0) && Rel(r.iy, 400.0 * 200 * 200 * 200 / 12.0) && std::fabs(r.ixy) < 1e-3, "section: Ix = b h^3/12 = 1.06667e9, Iy = h b^3/12 = 2.66667e8, Ixy = 0");
  d8test::Check(Rel(r.i_major, 1066666666.6666666) && Rel(r.i_minor, 266666666.66666666) && std::fabs(r.angle_deg) < 1e-9, "section: principal moments 1.06667e9 / 2.66667e8, major axis along x (0 degrees)");
  // the same rectangle turned on its side: the major axis is the y axis, 90 degrees (the range is (-90, 90])
  const PolygonSectionProps t = ComputePolygonSection(Rect(0, 0, 400, 200), {});
  d8test::Check(t.valid && Rel(t.ix, 400.0 * 200 * 200 * 200 / 12.0) && Rel(t.iy, 200.0 * 400 * 400 * 400 / 12.0) && Rel(t.angle_deg, 90.0, 1e-12) && Rel(t.i_major, 1066666666.6666666), "section: a 400 x 200 rectangle has its major axis along y (90 degrees)");
  // negative control: a square has no preferred direction: angle 0 and equal principal moments
  const PolygonSectionProps sq = ComputePolygonSection(Rect(-50, -50, 50, 50), {});
  d8test::Check(sq.valid && Rel(sq.i_major, 100.0 * 100 * 100 * 100 / 12.0) && Rel(sq.i_minor, sq.i_major) && sq.angle_deg == 0.0, "section: a square gives equal principal moments and angle 0");
}

// Vertex order and closing vertex: a clockwise copy and a copy repeating its first vertex give the same numbers (the same rectangle).
D8_EXTRA_TEST(Sq24SectionVertexOrderAndClosingVertex) {
  const PolygonSectionProps a = ComputePolygonSection(Rect(10, 20, 210, 420), {});
  const PolygonSectionProps cw = ComputePolygonSection(Reversed(Rect(10, 20, 210, 420)), {});
  std::vector<SecPt> closed = Rect(10, 20, 210, 420);
  closed.push_back(closed.front());
  const PolygonSectionProps cl = ComputePolygonSection(closed, {});
  d8test::Check(cw.valid && Rel(cw.area, 80000.0) && Rel(cw.cx, 110.0) && Rel(cw.cy, 220.0) && Rel(cw.ix, a.ix) && Rel(cw.iy, a.iy) && std::fabs(cw.ixy) < 1e-3 && std::fabs(cw.angle_deg) < 1e-9, "section: a clockwise outer loop gives the same section");
  d8test::Check(cl.valid && Rel(cl.area, 80000.0) && Rel(cl.ix, 200.0 * 400 * 400 * 400 / 12.0) && Rel(cl.iy, 400.0 * 200 * 200 * 200 / 12.0), "section: a repeated closing vertex is dropped (area not changed)");
  // a clockwise L section keeps the sign of Ixy (it must not flip with the loop direction)
  const std::vector<SecPt> l = {{0, 0}, {100, 0}, {100, 10}, {10, 10}, {10, 100}, {0, 100}};
  const PolygonSectionProps ccw = ComputePolygonSection(l, {});
  const PolygonSectionProps cwl = ComputePolygonSection(Reversed(l), {});
  d8test::Check(ccw.valid && cwl.valid && ccw.ixy < 0 && cwl.ixy < 0 && Rel(cwl.ixy, ccw.ixy) && Rel(cwl.angle_deg, ccw.angle_deg), "section: the sign of Ixy and the axis angle do not depend on the loop direction");
}

// L section 100 x 100 x 10 mm (legs along +x and +y from the corner, without root fillets) composed from [0,100]x[0,10] and
// [0,10]x[10,100]: A = 1900, centroid (28.684, 28.684) by Compose(); the material lies on both sides of the centroid with opposite
// signs of (x - cx)(y - cy), so Ixy < 0, Ix = Iy and the major axis is the diagonal at +45 degrees; mirrored in x the product turns
// positive and the angle is -45 degrees. Principal moments for Ix = Iy: Ix +- |Ixy|.
D8_EXTRA_TEST(Sq24SectionLShapeAnalytic) {
  const Ref ref = Compose({{0, 0, 100, 10, 1}, {0, 10, 10, 100, 1}});
  const PolygonSectionProps p = ComputePolygonSection({{0, 0}, {100, 0}, {100, 10}, {10, 10}, {10, 100}, {0, 100}}, {});
  d8test::Check(Matches(p, ref) && Rel(p.area, 1900.0) && p.ixy < 0 && Rel(p.ix, p.iy), "section: L 100x100x10 matches the rectangle composition (A, centroid, Ix, Iy, Ixy)");
  d8test::Check(Rel(p.i_major, ref.ix + std::fabs(ref.ixy)) && Rel(p.i_minor, ref.ix - std::fabs(ref.ixy)) && Rel(p.angle_deg, 45.0, 1e-9), "section: L principal moments Ix +- |Ixy| and the major axis at 45 degrees");
  const PolygonSectionProps m = ComputePolygonSection({{0, 0}, {-100, 0}, {-100, 10}, {-10, 10}, {-10, 100}, {0, 100}}, {});
  d8test::Check(m.valid && m.ixy > 0 && Rel(m.ixy, -ref.ixy) && Rel(m.angle_deg, -45.0, 1e-9) && Rel(m.cx, -ref.cx), "section: the mirrored L has Ixy > 0 and its major axis at -45 degrees");
}

// A 3 x 4 right triangle with the right angle at the origin: A = 6, centroid (1, 4/3), Ix = b h^3/36 = 16/3, Iy = h b^3/36 = 3, Ixy =
// -b^2 h^2/72 = -2. Invariants: I1 + I2 = 25/3, I1 I2 = Ix Iy - Ixy^2 = 12. tan 2t = -2 Ixy/(Ix - Iy) = 4/(7/3): t = 29.8717814 degrees.
// Rotated rectangle 200 x 400 turned 30 degrees counter-clockwise about the origin: the moments follow the rotation law
// Ixy' = (Iy - Ix) sin a cos a (= -3.4641016e8), the axis angle is 30 degrees and the centroid is the turned (100, 200).
D8_EXTRA_TEST(Sq24SectionTriangleAndRotatedRectangle) {
  const PolygonSectionProps t = ComputePolygonSection({{0, 0}, {3, 0}, {0, 4}}, {});
  d8test::Check(t.valid && Rel(t.area, 6.0) && Rel(t.cx, 1.0) && Rel(t.cy, 4.0 / 3.0) && Rel(t.ix, 16.0 / 3.0) && Rel(t.iy, 3.0) && Rel(t.ixy, -2.0), "section: right triangle 3 x 4: A 6, centroid (1, 4/3), Ix 16/3, Iy 3, Ixy -2");
  d8test::Check(Rel(t.i_major + t.i_minor, 25.0 / 3.0) && Rel(t.i_major * t.i_minor, 12.0) && t.i_major >= t.i_minor && Rel(t.angle_deg, 29.871781418235372, 1e-9), "section: triangle invariants I1+I2 = 25/3, I1 I2 = 12 and the axis at 29.8718 degrees");
  const double a = 30.0 * 3.14159265358979323846 / 180.0, c = std::cos(a), s = std::sin(a);
  std::vector<SecPt> rot;
  for (const SecPt& q : Rect(0, 0, 200, 400)) rot.push_back({q.x * c - q.y * s, q.x * s + q.y * c});
  const PolygonSectionProps r = ComputePolygonSection(rot, {});
  const double ix0 = 200.0 * 400 * 400 * 400 / 12.0, iy0 = 400.0 * 200 * 200 * 200 / 12.0;
  d8test::Check(r.valid && Rel(r.area, 80000.0) && Rel(r.cx, 100 * c - 200 * s) && Rel(r.cy, 100 * s + 200 * c), "section: the rotated rectangle keeps its area and its centroid turns with it");
  d8test::Check(Rel(r.ix, ix0 * c * c + iy0 * s * s) && Rel(r.iy, ix0 * s * s + iy0 * c * c) && Rel(r.ixy, (iy0 - ix0) * s * c), "section: Ix, Iy, Ixy of the rotated rectangle follow the rotation law");
  d8test::Check(Rel(r.i_major, ix0) && Rel(r.i_minor, iy0) && Rel(r.angle_deg, 30.0, 1e-9), "section: the principal moments are those of the unrotated rectangle and the axis is at 30 degrees");
}

// Holes. 200 x 200 square with a centred 160 x 160 hole: A = 14400, I = (200^4 - 160^4)/12 = 7.872e7 about both axes (hole in
// either loop direction). An eccentric 100 x 100 hole at [20,120] x [50,150] and a second 30 x 30 hole at [150,180] x [10,40] are
// composed with negative rectangles by Compose(). A hole that is not inside, a hole as large as the outer loop and loops with
// fewer than three vertices or without area are refused.
D8_EXTRA_TEST(Sq24SectionHolesAndRefusals) {
  const PolygonSectionProps tube = ComputePolygonSection(Rect(0, 0, 200, 200), {Rect(20, 20, 180, 180)});
  d8test::Check(tube.valid && Rel(tube.area, 14400.0) && Rel(tube.cx, 100.0) && Rel(tube.cy, 100.0) && Rel(tube.ix, (200.0 * 200 * 200 * 200 - 160.0 * 160 * 160 * 160) / 12.0) && Rel(tube.iy, tube.ix) && std::fabs(tube.ixy) < 1e-3, "section: square tube 200 / 160: A 14400, I 7.872e7");
  const PolygonSectionProps cwhole = ComputePolygonSection(Rect(0, 0, 200, 200), {Reversed(Rect(20, 20, 180, 180))});
  d8test::Check(cwhole.valid && Rel(cwhole.area, 14400.0) && Rel(cwhole.ix, tube.ix), "section: a clockwise hole removes the same area");
  const Ref one = Compose({{0, 0, 200, 200, 1}, {20, 50, 120, 150, -1}});
  d8test::Check(Matches(ComputePolygonSection(Rect(0, 0, 200, 200), {Rect(20, 50, 120, 150)}), one) && Rel(one.a, 30000.0), "section: an eccentric hole shifts the centroid and the moments by the parallel-axis theorem");
  const Ref two = Compose({{0, 0, 200, 200, 1}, {20, 50, 120, 150, -1}, {150, 10, 180, 40, -1}});
  const PolygonSectionProps p2 = ComputePolygonSection(Rect(0, 0, 200, 200), {Reversed(Rect(20, 50, 120, 150)), Rect(150, 10, 180, 40)});
  d8test::Check(Matches(p2, two) && Rel(two.a, 29100.0) && p2.ixy != 0.0, "section: two holes (one clockwise) subtract their areas and moments");
  // negative controls: the same eccentric hole as a solid addition would give a larger area
  d8test::Check(p2.area < 40000.0 && p2.area > 29000.0, "section: holes reduce the area below the outer loop");
  d8test::Check(!ComputePolygonSection({{0, 0}, {1, 0}}, {}).valid && !ComputePolygonSection({}, {}).valid, "section: fewer than three vertices is refused");
  d8test::Check(!ComputePolygonSection({{0, 0}, {1, 1}, {2, 2}}, {}).valid && !ComputePolygonSection({{0, 0}, {0, 0}, {0, 0}}, {}).valid, "section: a loop without area is refused");
  d8test::Check(!ComputePolygonSection(Rect(0, 0, 200, 200), {Rect(150, 150, 250, 250)}).valid && !ComputePolygonSection(Rect(0, 0, 200, 200), {Rect(300, 0, 400, 100)}).valid, "section: a hole that sticks out of the outer loop is refused");
  d8test::Check(!ComputePolygonSection(Rect(0, 0, 200, 200), {Rect(0, 0, 200, 200)}).valid && !ComputePolygonSection(Rect(0, 0, 200, 200), {{{50, 50}, {60, 60}}}).valid, "section: a hole as large as the outer loop or with two vertices is refused");
  d8test::Check(!ComputePolygonSection(Rect(0, 0, 200, 200), {{{50, 50}, {60, 60}, {70, 70}}}).valid, "section: a hole without area is refused");
  // a hole touching the outer boundary (on the edge) is allowed
  d8test::Check(ComputePolygonSection(Rect(0, 0, 200, 200), {Rect(0, 50, 100, 150)}).valid, "section: a hole with vertices on the outer boundary is accepted");
}
}  // namespace
