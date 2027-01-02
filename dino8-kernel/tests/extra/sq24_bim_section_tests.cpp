// SQ24 bim: D8-GH-KARAMBA-5705 -- area, second moments, centroid and principal-axis angle of closed polyline sections with holes
// (include/dino8/kernel/sq24_bim_section.h, src/sq24_bim_section.cpp). Expected values are the closed forms of the common shapes
// (b h^3 / 12, the parallel-axis theorem, the right-triangle formulas b h^3 / 36 and -b^2 h^2 / 72, the rotation law of the second
// moments) written out below; the L section and the eccentric holes are composed from rectangles by a separate reference
// (CompRect) that shares no code with the polygon integrator under test.
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/sq24_bim_section.h"
#include "test_registry.h"

namespace {
using dino8::kernel::ComputePolygonSection;
using dino8::kernel::PolygonSectionProps;
using dino8::kernel::SecPt;

bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }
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

// Which hole vertices are accepted. U-shaped outer loop (0,0) (10,0) (10,10) (6,10) (6,4) (4,4) (4,10) (0,10) (area 88): the notch is x 4..6, y 4..10. A hole is a triangle with one
// probe vertex and two vertices at (1,1) and (1.5,2) that are inside; the probe decides: inside and boundary points are accepted (corner, reflex corner, points on straight and on notch
// edges, points whose y equals a vertex y of the outline), points in the notch, beyond the outline and on the extension of an edge are refused.
D8_EXTRA_TEST(Sq24SectionHoleContainmentProbes) {
  const std::vector<SecPt> u = {{0, 0}, {10, 0}, {10, 10}, {6, 10}, {6, 4}, {4, 4}, {4, 10}, {0, 10}};
  const SecPt inside[] = {{2, 2}, {8, 9}, {1, 9.5}, {9, 5}, {5, 2}, {8, 4}, {2, 4}, {3.9999, 5}, {6.0001, 5}, {9.9999, 9.9999}, {5, 3.9999}};
  const SecPt boundary[] = {{10, 10}, {10, 5}, {6, 7}, {4, 4}, {5, 4}, {2, 10}, {0, 5}, {6, 4}, {5, 0}, {10, 0}, {0, 10}, {4, 7}};
  const SecPt outside[] = {{5, 8}, {5, 4.5}, {5, 9.99}, {4.0001, 5}, {5.9999, 5}, {11, 5}, {-0.1, 5}, {5, -0.1}, {5, 10.1}, {10.0001, 5}, {5, 10}, {12, 10}, {-3, 4}, {-3, 10}, {20, 0}, {10, 10.0001}, {5, 4.0001 + 5.9}};
  int bad_in = 0, bad_out = 0, bad_edge = 0;
  for (const SecPt& p : inside) {
    if (!ComputePolygonSection(u, {{p, {1, 1}, {1.5, 2.2}}}).valid) ++bad_in;
  }
  for (const SecPt& p : boundary) {
    if (!ComputePolygonSection(u, {{p, {1, 1}, {1.5, 2.2}}}).valid) ++bad_edge;
  }
  for (const SecPt& p : outside) {
    const PolygonSectionProps r = ComputePolygonSection(u, {{p, {1, 1}, {1.5, 2.2}}});
    if (r.valid || r.error.find("outside") == std::string::npos) ++bad_out;
  }
  d8test::Check(bad_in == 0, "section: hole vertices inside the U shaped outline (including y equal to a vertex y, and 1e-4 from the notch) are accepted");
  d8test::Check(bad_edge == 0, "section: hole vertices on the outline (corners, reflex corner, straight and notch edges) are accepted");
  d8test::Check(bad_out == 0, "section: hole vertices in the notch, beyond the outline, or on the extension of an edge are refused with a message about the outside");
  // a slanted outline: right triangle (0,0) (10,0) (0,10); the hypotenuse is x + y = 10
  const std::vector<SecPt> tri = {{0, 0}, {10, 0}, {0, 10}};
  const SecPt tin[] = {{5, 5}, {2.5, 7.5}, {7.5, 2.5}, {4.99, 5}, {1, 8.9}, {8.9, 1}};
  const SecPt tout[] = {{5.01, 5}, {5.1, 5.1}, {7.5, 2.51}, {2.51, 7.5}, {10.01, 0}, {0, 10.01}, {-0.01, 5}, {5, -0.01}, {11, -1}, {6, 6}};
  int tb_in = 0, tb_out = 0;
  for (const SecPt& p : tin) {
    if (!ComputePolygonSection(tri, {{p, {1, 1}, {1.5, 2.2}}}).valid) ++tb_in;
  }
  for (const SecPt& p : tout) {
    if (ComputePolygonSection(tri, {{p, {1, 1}, {1.5, 2.2}}}).valid) ++tb_out;
  }
  d8test::Check(tb_in == 0 && tb_out == 0, "section: on a slanted hypotenuse (5,5), (2.5,7.5), (7.5,2.5) and points just inside are accepted; points 0.01 beyond it, beyond the corners or on its extension are refused");
  // a turned square (30 degrees) with a hole vertex at the middle of a turned edge: accepted; 1e-6 further out: refused
  const double c = std::cos(30.0 * 3.14159265358979323846 / 180.0), sn = std::sin(30.0 * 3.14159265358979323846 / 180.0);
  std::vector<SecPt> sq;
  for (const SecPt& q : Rect(0, 0, 10, 10)) sq.push_back({q.x * c - q.y * sn, q.x * sn + q.y * c});
  const SecPt mid = {(sq[0].x + sq[1].x) / 2, (sq[0].y + sq[1].y) / 2};
  const SecPt nrm = {sn, -c};  // outward normal of the bottom edge (direction (c, sn) turned clockwise)
  const SecPt centre = {(sq[0].x + sq[2].x) / 2, (sq[0].y + sq[2].y) / 2};
  d8test::Check(ComputePolygonSection(sq, {{mid, centre, {centre.x + 0.5, centre.y + 0.2}}}).valid, "section: a hole vertex at the middle of a turned outline edge is accepted");
  const SecPt out1 = {mid.x + 1e-6 * nrm.x, mid.y + 1e-6 * nrm.y};
  const SecPt out2 = {mid.x + 1e-3 * nrm.x, mid.y + 1e-3 * nrm.y};
  d8test::Check(!ComputePolygonSection(sq, {{out1, centre, {centre.x + 0.5, centre.y + 0.2}}}).valid && !ComputePolygonSection(sq, {{out2, centre, {centre.x + 0.5, centre.y + 0.2}}}).valid, "section: a hole vertex 1e-6 or 1e-3 outside the turned edge is refused");
  // messages of the refusals
  d8test::Check(ComputePolygonSection({{0, 0}, {1, 0}}, {}).error.find("three") != std::string::npos && ComputePolygonSection({{0, 0}, {1, 0}, {0, 0}}, {}).error.find("zero area") != std::string::npos && ComputePolygonSection({{0, 0}, {1, 0}, {0, 0}}, {}).valid == false, "section: a loop with two distinct vertices is refused with a message about three vertices (two written) or zero area (closed form, three written)");
  d8test::Check(ComputePolygonSection({{0, 0}, {1, 1}, {2, 2}}, {}).error.find("zero area") != std::string::npos, "section: a collinear outer loop is refused as having zero area");
  d8test::Check(ComputePolygonSection(Rect(0, 0, 200, 200), {{{50, 50}, {60, 60}}}).error.find("three") != std::string::npos && ComputePolygonSection(Rect(0, 0, 200, 200), {{{50, 50}, {60, 60}, {70, 70}}}).error.find("zero area") != std::string::npos && ComputePolygonSection(Rect(0, 0, 200, 200), {Rect(0, 0, 200, 200)}).error.find("all the material") != std::string::npos, "section: the hole refusals say why (three vertices, zero area, all the material)");
  // a very small section in metres (0.1 x 0.2): the isotropy test scales with the moments, so a square section of 0.1 m is isotropic and a 0.1 x 0.2 one is not
  const PolygonSectionProps small_sq = ComputePolygonSection(Rect(0, 0, 0.1, 0.1), {});
  const PolygonSectionProps small_rc = ComputePolygonSection(Rect(0, 0, 0.1, 0.2), {});
  d8test::Check(small_sq.valid && small_sq.angle_deg == 0.0 && Rel(small_sq.ix, 0.1 * 0.1 * 0.1 * 0.1 / 12.0) && small_rc.valid && Rel(small_rc.ix, 0.1 * 0.2 * 0.2 * 0.2 / 12.0) && Rel(small_rc.iy, 0.2 * 0.1 * 0.1 * 0.1 / 12.0) && Near(small_rc.angle_deg, 0.0), "section: a 0.1 m square is isotropic (angle 0); a 0.1 x 0.2 m rectangle has Ix = 6.667e-5 and Iy = 1.667e-5 m4");
  const PolygonSectionProps nearly = ComputePolygonSection(Rect(0, 0, 1.0000001, 1.0), {});
  d8test::Check(nearly.valid && nearly.i_major > nearly.i_minor && Near(nearly.angle_deg, 90.0, 1e-9), "section: a 1.0000001 x 1 rectangle is already anisotropic: its major axis is the y axis (90 degrees)");
}

// Tolerance of 'on the outline': 1e-12 of the outline size (the larger of the extents from its first vertex). The U shape (size 10) accepts a probe 1e-12 beyond its east edge and refuses
// 5e-9 and 1e-9; moved by (1000, 500) the size is still 10 (measured from the first vertex), so the 1e-9 probe is refused there too. A turned very flat anisotropy (a 0.0100001 x 0.01
// rectangle, relative difference of the moments 1e-5, absolute 1e-14) is not taken for isotropic: its major axis is y (90 degrees).
D8_EXTRA_TEST(Sq24SectionOutlineToleranceAndTinyAnisotropy) {
  const std::vector<SecPt> u = {{0, 0}, {10, 0}, {10, 10}, {6, 10}, {6, 4}, {4, 4}, {4, 10}, {0, 10}};
  std::vector<SecPt> moved;
  for (const SecPt& q : u) moved.push_back({q.x + 1000.0, q.y + 500.0});
  auto accepts = [&](const std::vector<SecPt>& outline, double dx, double px, double py) {
    return ComputePolygonSection(outline, {{{px + dx, py}, {px - 8.0 + dx, py - 2.0}, {px - 8.5 + dx, py - 3.0}}}).valid;
  };
  d8test::Check(accepts(u, 1e-12, 10.0, 5.0) && !accepts(u, 5e-9, 10.0, 5.0) && !accepts(u, 1e-9, 10.0, 5.0), "section: a hole vertex 1e-12 beyond the outline is on it; 1e-9 and 5e-9 beyond is outside");
  d8test::Check(accepts(moved, 1e-12, 1010.0, 505.0) && !accepts(moved, 1e-9, 1010.0, 505.0) && !accepts(moved, 5e-9, 1010.0, 505.0), "section: the same holds when the outline sits at (1000, 500): the size is measured from the first vertex");
  const PolygonSectionProps f = ComputePolygonSection(Rect(0, 0, 0.0100001, 0.01), {});
  d8test::Check(f.valid && Near(f.angle_deg, 90.0, 1e-6) && f.i_major > f.i_minor && Rel(f.i_major, 0.01 * 0.0100001 * 0.0100001 * 0.0100001 / 12.0), "section: a 0.0100001 x 0.01 rectangle has its major axis along y (90 degrees), not 'no preferred direction'");
  const PolygonSectionProps g = ComputePolygonSection(Rect(0, 0, 0.01, 0.0100001), {});
  d8test::Check(g.valid && Near(g.angle_deg, 0.0, 1e-6) && Rel(g.i_major, 0.01 * 0.0100001 * 0.0100001 * 0.0100001 / 12.0), "section: a 0.01 x 0.0100001 rectangle has its major axis along x");
}

// Small areas: a 2 x 2 section with a centred 0.5 x 0.5 hole (area 0.25, below 1), counter-clockwise and clockwise: A = 3.75, centroid (1,1), I = (2^4 - 0.5^4)/12 = 1.328125; the hole
// removes its own 0.25 m2 whichever way it is written. A 0.5 x 0.5 outline written clockwise has area 0.25.
D8_EXTRA_TEST(Sq24SectionAreasBelowOne) {
  const PolygonSectionProps a = ComputePolygonSection(Rect(0, 0, 2, 2), {Rect(0.75, 0.75, 1.25, 1.25)});
  const PolygonSectionProps b = ComputePolygonSection(Rect(0, 0, 2, 2), {Reversed(Rect(0.75, 0.75, 1.25, 1.25))});
  d8test::Check(a.valid && Rel(a.area, 3.75) && Rel(a.cx, 1.0) && Rel(a.cy, 1.0) && Rel(a.ix, (16.0 - 0.0625) / 12.0) && Rel(a.iy, a.ix), "section: a 0.5 x 0.5 hole in a 2 x 2 square: A 3.75, I = 1.328125");
  d8test::Check(b.valid && Rel(b.area, 3.75) && Rel(b.ix, a.ix), "section: the same hole written clockwise removes the same area");
  const PolygonSectionProps c = ComputePolygonSection(Reversed(Rect(0, 0, 0.5, 0.5)), {});
  d8test::Check(c.valid && Rel(c.area, 0.25) && Rel(c.cx, 0.25) && Rel(c.ix, 0.5 * 0.5 * 0.5 * 0.5 / 12.0), "section: a clockwise 0.5 x 0.5 outline has area 0.25");
}

// Tolerances at other scales. A section of size 0.01 (outline 0.01 x 0.01): the 'on the outline' tolerance scales with the outline (1e-14 here), so a hole vertex 1e-13 beyond the east edge is
// refused, and one 1e-15 beyond is on it. A rectangle 1.0000000003 x 1 (relative difference of the moments 3e-10, between 1e-12 and 1e-9) is not isotropic: its major axis is y.
D8_EXTRA_TEST(Sq24SectionToleranceScales) {
  const std::vector<SecPt> tinyRect = Rect(0, 0, 0.01, 0.01);
  auto accepts = [&](double dx) { return ComputePolygonSection(tinyRect, {{{0.01 + dx, 0.005}, {0.002, 0.002}, {0.003, 0.004}}}).valid; };
  d8test::Check(accepts(1e-15) && accepts(0.0) && !accepts(1e-13) && !accepts(1e-11), "section: on a 0.01 outline a vertex 1e-15 beyond the edge is on it, 1e-13 and 1e-11 beyond are outside");
  const PolygonSectionProps r = ComputePolygonSection(Rect(0, 0, 1.0000000003, 1.0), {});
  d8test::Check(r.valid && Near(r.angle_deg, 90.0, 1e-3) && r.i_major > r.i_minor, "section: a relative difference of 3e-10 between the moments is real anisotropy (major axis y)");
  const PolygonSectionProps q = ComputePolygonSection(Rect(0, 0, 1.0 + 1e-14, 1.0), {});
  d8test::Check(q.valid && q.angle_deg == 0.0, "section: a relative difference of 1e-14 is below the isotropy tolerance (angle 0)");
}
}  // namespace
