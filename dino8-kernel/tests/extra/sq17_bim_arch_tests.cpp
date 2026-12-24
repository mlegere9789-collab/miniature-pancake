// SQ17 bim: radial array, sloped ceiling and slab planes, exposed surface area, U-value with override, space volume, building height.
// Every expected value is a closed form worked out in the comment above its test (nothing taken from the implementation's output).
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/sq17_bim_arch.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::sq17;
bool Near(double a, double b, double tol = 1e-12) { return std::fabs(a - b) <= tol; }
bool PtNear(const P2& p, double x, double y, double tol = 1e-12) { return Near(p.x, x, tol) && Near(p.y, y, tol); }
}  // namespace

// D8-REVIT-MODIFY-0014: "Create radial arrays with a centre, angle and count."
// Clauses: (1) members = count, the original included and unchanged; (2) rotation about the chosen centre, counter-clockwise for a positive
// angle, clockwise for a negative one; (3) Last mode: the angle is the sweep to the last member, step = angle/(count-1); (4) a full 360
// sweep spaces the members angle/count apart (the last member must not land on the original); (5) Second mode: the angle is the step;
// (6) each member is rotated with its own orientation (a shape keeps its form); (7) refusals: count below 2, angle 0 or beyond 360, empty shape.
// Worked values: centre (0,0), point (2,0), 90 degrees over 4 members -> 0, 30, 60, 90 degrees: (2,0), (sqrt3,1), (1,sqrt3), (0,2).
// Centre (1,1), square (3,1)(4,1)(4,2)(3,2) turned 90: (x,y) -> (1-(y-1), 1+(x-1)) = (1,3)(1,4)(0,4)(0,3). 360 over 6 -> step 60: member 3 = (-2,0)
// (a 72 degree step would give 216 degrees). -360 over 4 -> step -90: member 1 = (0,-2). Second mode 100 degrees, 5 members: member 4 at 400 degrees
// = 40 degrees: (2 cos40, 2 sin40) = (1.5320888862379562, 1.2855752193730785).
D8_EXTRA_TEST(Sq17RadialArrayCentreAngleCount) {
  const double s3 = 1.7320508075688772;
  RadialArrayResult a = RadialArray({{2, 0}}, {0, 0}, 90, 4, ArrayAngleMode::Last);
  d8test::Check(a.ok && a.members.size() == 4 && Near(a.step_deg, 30.0) && PtNear(a.members[0].points[0], 2, 0, 0.0) && PtNear(a.members[1].points[0], s3, 1) && PtNear(a.members[2].points[0], 1, s3) && PtNear(a.members[3].points[0], 0, 2),
                "radial array: 90 degrees over 4 members puts (2,0) at 0, 30, 60 and 90 degrees");
  d8test::Check(Near(a.members[0].rotation_deg, 0) && Near(a.members[1].rotation_deg, 30) && Near(a.members[3].rotation_deg, 90), "radial array: each member reports its rotation");
  const std::vector<P2> sq = {{3, 1}, {4, 1}, {4, 2}, {3, 2}};
  RadialArrayResult b = RadialArray(sq, {1, 1}, 90, 2, ArrayAngleMode::Last);
  d8test::Check(b.ok && b.members.size() == 2 && PtNear(b.members[0].points[2], 4, 2, 0.0) && PtNear(b.members[1].points[0], 1, 3) && PtNear(b.members[1].points[1], 1, 4) && PtNear(b.members[1].points[2], 0, 4) && PtNear(b.members[1].points[3], 0, 3),
                "radial array: a square turned 90 degrees about (1,1) keeps its orientation with the shape (1,3)(1,4)(0,4)(0,3)");
  RadialArrayResult c = RadialArray({{2, 0}}, {0, 0}, 360, 6, ArrayAngleMode::Last);
  d8test::Check(c.ok && Near(c.step_deg, 60.0) && PtNear(c.members[3].points[0], -2, 0) && PtNear(c.members[1].points[0], 1, s3) && PtNear(c.members[5].points[0], 1, -s3), "radial array: a full circle over 6 members steps 60 degrees (member 3 is opposite the original)");
  d8test::Check(Near(c.members[5].rotation_deg, 300.0) && !PtNear(c.members[5].points[0], 2, 0, 1e-6), "radial array: the last member of a full circle does not land on the original");
  RadialArrayResult d = RadialArray({{2, 0}}, {0, 0}, -360, 4, ArrayAngleMode::Last);
  d8test::Check(d.ok && Near(d.step_deg, -90.0) && PtNear(d.members[1].points[0], 0, -2) && PtNear(d.members[2].points[0], -2, 0) && PtNear(d.members[3].points[0], 0, 2), "radial array: -360 degrees over 4 members goes clockwise in 90 degree steps");
  RadialArrayResult e = RadialArray({{2, 0}}, {0, 0}, -90, 4, ArrayAngleMode::Last);
  d8test::Check(e.ok && Near(e.step_deg, -30.0) && PtNear(e.members[1].points[0], s3, -1) && PtNear(e.members[3].points[0], 0, -2), "radial array: a negative angle turns clockwise: (sqrt3,-1) and (0,-2)");
  RadialArrayResult f = RadialArray({{2, 0}}, {0, 0}, 100, 5, ArrayAngleMode::Second);
  d8test::Check(f.ok && Near(f.step_deg, 100.0) && f.members.size() == 5 && Near(f.members[4].rotation_deg, 400.0) && PtNear(f.members[4].points[0], 1.532088886237956, 1.2855752193730785) && PtNear(f.members[1].points[0], 2 * std::cos(100.0 * 3.14159265358979323846 / 180.0), 2 * std::sin(100.0 * 3.14159265358979323846 / 180.0)),
                "radial array: in Second mode the angle is the step, 5 members reach 400 degrees = 40 degrees");
  RadialArrayResult g = RadialArray({{2, 0}}, {0, 0}, 360, 2, ArrayAngleMode::Last);
  RadialArrayResult h = RadialArray({{2, 0}}, {0, 0}, 180, 2, ArrayAngleMode::Last);
  d8test::Check(g.ok && Near(g.step_deg, 180.0) && PtNear(g.members[1].points[0], -2, 0) && h.ok && Near(h.step_deg, 180.0) && PtNear(h.members[1].points[0], -2, 0), "radial array: two members over 360 or over 180 degrees both end opposite the original");
  d8test::Check(!RadialArray({{2, 0}}, {0, 0}, 90, 1, ArrayAngleMode::Last).ok && !RadialArray({{2, 0}}, {0, 0}, 90, 0, ArrayAngleMode::Last).ok && !RadialArray({{2, 0}}, {0, 0}, 90, -3, ArrayAngleMode::Last).ok, "radial array: a count below 2 is refused");
  RadialArrayResult z = RadialArray({{2, 0}}, {0, 0}, 0, 4, ArrayAngleMode::Last);
  d8test::Check(!z.ok && !z.error.empty() && z.members.empty() && !RadialArray({{2, 0}}, {0, 0}, 360.5, 4, ArrayAngleMode::Last).ok && !RadialArray({{2, 0}}, {0, 0}, -361, 4, ArrayAngleMode::Last).ok && RadialArray({{2, 0}}, {0, 0}, 360, 4, ArrayAngleMode::Last).ok, "radial array: a zero angle or one beyond 360 degrees is refused, exactly 360 is allowed");
  d8test::Check(!RadialArray({}, {0, 0}, 90, 4, ArrayAngleMode::Last).ok, "radial array: an empty shape is refused");
}

// D8-REVIT-ARCH-0118: "Slope a ceiling via slope arrow or per-edge heights."
// Clauses: (1) slope arrow tail/head with heights: slope = dz / length, constant across the arrow; (2) arrow with a slope value (2 % over 5 m = 100 mm);
// (3) heights at the boundary vertices define the plane, a vertex that is off the plane by more than the tolerance is refused; (4) the true
// (sloped) ceiling area is the plan area x sqrt(1 + a^2 + b^2); (5) degenerate arrow / fewer than 3 vertices / collinear vertices are refused.
// Arrow (0,0)->(5,0), heights 2.7 -> 2.8: slope 0.02, z(2.5, any y) = 2.75, z(-5, 3) = 2.6. Arrow (0,0)->(3,4) (length 5), 3.0 -> 3.5: slope 0.1, z(1.5,2) = 3.25,
// perpendicular point (4,-3) stays 3.0. Arrow slope: tail (1,1) head (1,6), 2.5, slope 0.02 -> z(1,6) = 2.6, slope -0.05 -> 2.25.
// Rectangle 6 x 4 with corner heights 3, 3.6, 3.6, 3.0: a = 0.1, b = 0, z(3,2) = 3.3, angle atan 0.1 = 5.7105931 degrees, area 24 sqrt(1.01) = 24.1197015.
// Rectangle 4 x 3, corners (0,0) 3.0, (4,0) 3.4, (4,3) 3.7, (0,3) 3.3: a = b = 0.1, gradient 0.1414214, area 12 sqrt(1.02) = 12.1194059. Raising the last corner to 3.35 is 0.05 off the plane.
// Collinear start (0,0)(2,0)(4,0)(4,3) with 3, 3.2, 3.4, 3.7: the plane uses (4,3): a = 0.1, b = 0.1.
D8_EXTRA_TEST(Sq17CeilingSlopeArrowAndEdgeHeights) {
  SlopePlane p = SlopeFromArrow({0, 0}, {5, 0}, 2.7, 2.8);
  d8test::Check(p.ok && Near(p.Gradient(), 0.02) && Near(p.HeightAt(0, 0), 2.7) && Near(p.HeightAt(5, 0), 2.8) && Near(p.HeightAt(2.5, 0), 2.75) && Near(p.HeightAt(2.5, 10), 2.75) && Near(p.HeightAt(-5, 3), 2.6), "ceiling slope arrow: 2.7 -> 2.8 over 5 m is 2 %, constant across the arrow");
  p = SlopeFromArrow({0, 0}, {3, 4}, 3.0, 3.5);
  d8test::Check(p.ok && Near(p.Gradient(), 0.1) && Near(p.HeightAt(3, 4), 3.5) && Near(p.HeightAt(1.5, 2), 3.25) && Near(p.HeightAt(4, -3), 3.0) && Near(p.HeightAt(0.6, 0.8), 3.1), "ceiling slope arrow: a diagonal arrow slopes along its own direction only");
  p = SlopeFromArrow({0, 0}, {5, 0}, 2.8, 2.7);
  d8test::Check(p.ok && Near(p.HeightAt(5, 0), 2.7) && Near(p.HeightAt(0, 0), 2.8) && p.a < 0, "ceiling slope arrow: a falling arrow gives a negative gradient");
  p = SlopeFromArrowSlope({1, 1}, {1, 6}, 2.5, 0.02);
  d8test::Check(p.ok && Near(p.HeightAt(1, 6), 2.6) && Near(p.HeightAt(1, 1), 2.5) && Near(p.HeightAt(9, 1), 2.5) && Near(p.b, 0.02) && Near(p.a, 0.0), "ceiling slope arrow: 2 % over 5 m raises the head by 100 mm");
  p = SlopeFromArrowSlope({1, 1}, {1, 6}, 2.5, -0.05);
  d8test::Check(p.ok && Near(p.HeightAt(1, 6), 2.25), "ceiling slope arrow: slope -5 % lowers the head by 250 mm");
  d8test::Check(!SlopeFromArrow({2, 2}, {2, 2}, 3, 4).ok && !SlopeFromArrowSlope({2, 2}, {2, 2}, 3, 0.1).ok && !SlopeFromArrow({2, 2}, {2, 2}, 3, 4).error.empty(), "ceiling slope arrow: an arrow of zero length is refused");
  const std::vector<P2> rect6 = {{0, 0}, {6, 0}, {6, 4}, {0, 4}};
  p = SlopeFromVertexHeights(rect6, {3.0, 3.6, 3.6, 3.0}, 1e-9);
  d8test::Check(p.ok && Near(p.a, 0.1) && Near(p.b, 0.0) && Near(p.HeightAt(3, 2), 3.3) && Near(p.AngleDeg(), 5.710593137499643, 1e-9) && Near(PolygonSurfaceArea(rect6, p), 24.119701490690133, 1e-9) && Near(PolygonPlanArea(rect6), 24.0), "ceiling edge heights: corner heights 3.0/3.6 give 10 %, 5.7106 degrees and a true area of 24.1197 m2");
  const std::vector<P2> rect4 = {{0, 0}, {4, 0}, {4, 3}, {0, 3}};
  p = SlopeFromVertexHeights(rect4, {3.0, 3.4, 3.7, 3.3}, 1e-9);
  d8test::Check(p.ok && Near(p.a, 0.1) && Near(p.b, 0.1) && Near(p.Gradient(), 0.1414213562373095) && Near(PolygonSurfaceArea(rect4, p), 12.119405926034494, 1e-9) && Near(p.HeightAt(2, 1.5), 3.35), "ceiling edge heights: a plane tilted both ways, gradient 0.14142 and area 12.1194 m2");
  d8test::Check(!SlopeFromVertexHeights(rect4, {3.0, 3.4, 3.7, 3.35}, 1e-6).ok && !SlopeFromVertexHeights(rect4, {3.0, 3.4, 3.7, 3.35}, 0.04).ok && !SlopeFromVertexHeights(rect4, {3.0, 3.4, 3.7, 3.35}, 1e-6).error.empty(), "ceiling edge heights: a corner 0.05 off the plane is refused within a tolerance of 0.04 or less");
  d8test::Check(SlopeFromVertexHeights(rect4, {3.0, 3.4, 3.7, 3.35}, 0.06).ok, "ceiling edge heights: a tolerance of 0.06 accepts the 0.05 deviation");
  p = SlopeFromVertexHeights({{0, 0}, {2, 0}, {4, 0}, {4, 3}}, {3.0, 3.2, 3.4, 3.7}, 1e-9);
  d8test::Check(p.ok && Near(p.a, 0.1) && Near(p.b, 0.1), "ceiling edge heights: collinear leading vertices are skipped when fitting the plane");
  p = SlopeFromVertexHeights({{0, 0}, {4, 0}, {0, 3}}, {1.0, 1.4, 1.3}, 1e-9);
  d8test::Check(p.ok && Near(p.a, 0.1) && Near(p.b, 0.1) && Near(p.c, 1.0), "ceiling edge heights: three vertices determine the plane");
  d8test::Check(!SlopeFromVertexHeights({{0, 0}, {4, 0}}, {1, 2}, 1e-9).ok && !SlopeFromVertexHeights(rect4, {1, 2, 3}, 1e-9).ok && !SlopeFromVertexHeights({{0, 0}, {1, 1}, {2, 2}, {3, 3}}, {1, 2, 3, 4}, 1e-9).ok, "ceiling edge heights: two vertices, a missing height or collinear vertices are refused");
  p = SlopeFromArrow({10, 20}, {13, 24}, 5.0, 5.5);
  d8test::Check(p.ok && Near(p.Gradient(), 0.1) && Near(p.HeightAt(10, 20), 5.0) && Near(p.HeightAt(13, 24), 5.5) && Near(p.HeightAt(11.5, 22), 5.25) && Near(p.HeightAt(14, 17), 5.0) && Near(p.HeightAt(0, 0), 2.8), "ceiling slope arrow: an arrow away from the origin, (10,20) -> (13,24) rising 0.5 over 5 m, is 10 % and constant across it (z(0,0) = 2.8)");
  p = SlopeFromVertexHeights({{2, 1}, {5, 3}, {1, 6}, {6, -1}}, {2.15, 2.35, 1.8, 2.65}, 1e-9);
  d8test::Check(p.ok && Near(p.a, 0.1) && Near(p.b, -0.05) && Near(p.c, 2.0) && Near(p.HeightAt(10, 10), 2.5), "ceiling edge heights: an irregular quadrilateral away from the origin gives z = 2 + 0.1 x - 0.05 y");
  p = SlopeFromVertexHeights({{0, 0}, {2, 2}, {4, 4}, {4, 0}}, {1.0, 1.6, 2.2, 1.4}, 1e-9);
  d8test::Check(p.ok && Near(p.a, 0.1) && Near(p.b, 0.2) && Near(p.c, 1.0), "ceiling edge heights: three leading vertices on a diagonal line are skipped (z = 1 + 0.1 x + 0.2 y)");
  const std::vector<P2> offCcw = {{2, 3}, {8, 3}, {8, 7}, {2, 7}}, offCw = {{2, 3}, {2, 7}, {8, 7}, {8, 3}};
  p = SlopeFromVertexHeights(offCcw, {3.2, 3.8, 3.8, 3.2}, 1e-9);
  d8test::Check(p.ok && Near(PolygonPlanArea(offCcw), 24.0) && Near(PolygonPlanArea(offCw), 24.0) && Near(PolygonSurfaceArea(offCw, p), 24.119701490690133, 1e-9) && Near(PolygonPlanArea({{0, 0}, {4, 0}, {0, 3}}), 6.0), "ceiling area: a polygon away from the origin has the same area whichever way it winds (24 m2, 24.1197 m2 sloped), a triangle 6 m2");
  d8test::Check(!SlopeFromVertexHeights({{0, 0}, {2, 0}}, {1, 2}, 1e-9).error.empty() && !SlopeFromVertexHeights({{0, 0}, {1, 1}, {2, 2}}, {1, 2, 3}, 1e-9).error.empty(), "ceiling edge heights: every refusal carries a message");
  d8test::Check(Near(SlopeFromArrow({0, 0}, {5, 0}, 2.7, 2.7).AreaFactor(), 1.0) && Near(SlopeFromArrow({0, 0}, {1, 0}, 0, 1).AngleDeg(), 45.0, 1e-12), "ceiling slope: a level ceiling has area factor 1 and a 1:1 slope is 45 degrees");
}

// D8-ARCHICAD-TOOLBOX-0023 (narrowed): a slab sloped by a single edge angle or by a pitch defined from an axis.
// Edge angle 10 degrees across a 4 m run: the far edge is 4 tan10 = 0.7053079228 m higher, and the true area of a 4 x 6 slab is 24/cos10 = 24.37023869.
// Axis pitch: the plane passes through the axis at z0 and rises tan(pitch) per metre on the left of a -> b, falls on the right. A negative angle falls into the slab.
D8_EXTRA_TEST(Sq17SlabSlopeEdgeAngleAndAxisPitch) {
  const std::vector<P2> slab = {{0, 0}, {6, 0}, {6, 4}, {0, 4}};
  SlopePlane e = SlopeFromEdgeAngle({0, 0}, {6, 0}, 3.0, 10.0, {3, 2});
  d8test::Check(e.ok && Near(e.HeightAt(3, 0), 3.0) && Near(e.HeightAt(3, 4), 3.0 + 0.7053079228338599, 1e-12) && Near(e.HeightAt(3, 4) - e.HeightAt(0, 0), 0.7053079228338599, 1e-12) && Near(e.AngleDeg(), 10.0, 1e-9) && Near(e.HeightAt(0, 4), e.HeightAt(6, 4)), "slab edge angle: 10 degrees over a 4 m run raises the far edge 0.7053 m, the edge itself stays at 3.0");
  d8test::Check(Near(PolygonSurfaceArea(slab, e), 24.37023868525788, 1e-9), "slab edge angle: the sloped slab surface is 24 / cos 10 = 24.3702 m2");
  SlopePlane r = SlopeFromEdgeAngle({6, 0}, {0, 0}, 3.0, 10.0, {3, 2});
  d8test::Check(r.ok && Near(r.HeightAt(3, 4), 3.0 + 0.7053079228338599, 1e-12) && Near(r.HeightAt(5, 0), 3.0), "slab edge angle: the slab rises towards the interior whichever way the edge runs");
  SlopePlane s = SlopeFromEdgeAngle({0, 4}, {6, 4}, 3.0, 10.0, {3, 2});
  d8test::Check(s.ok && Near(s.HeightAt(3, 0), 3.0 + 0.7053079228338599, 1e-12) && Near(s.HeightAt(3, 4), 3.0) && s.b < 0, "slab edge angle: from the top edge the slab rises towards the bottom");
  SlopePlane n = SlopeFromEdgeAngle({0, 0}, {6, 0}, 3.0, -10.0, {3, 2});
  d8test::Check(n.ok && Near(n.HeightAt(3, 4), 3.0 - 0.7053079228338599, 1e-12), "slab edge angle: a negative angle falls into the slab");
  SlopePlane v = SlopeFromEdgeAngle({0, 0}, {0, 4}, 3.0, 45.0, {3, 2});
  d8test::Check(v.ok && Near(v.HeightAt(3, 2), 6.0, 1e-12) && Near(v.HeightAt(0, 3), 3.0) && Near(v.a, 1.0, 1e-12), "slab edge angle: 45 degrees along a vertical edge rises 1 m per metre of run");
  SlopePlane ax = SlopeFromAxisPitch({0, 2}, {6, 2}, 5.0, 20.0);
  const double t20 = 0.36397023426620234;
  d8test::Check(ax.ok && Near(ax.HeightAt(1, 2), 5.0) && Near(ax.HeightAt(4, 3), 5.0 + t20, 1e-12) && Near(ax.HeightAt(4, 0), 5.0 - 2 * t20, 1e-12) && Near(ax.HeightAt(-3, 4), ax.HeightAt(3, 4)), "slab axis pitch: a 20 degree pitch from an axis along x rises on the left, falls on the right, level along the axis");
  SlopePlane ax2 = SlopeFromAxisPitch({6, 2}, {0, 2}, 5.0, 20.0);
  d8test::Check(ax2.ok && Near(ax2.HeightAt(4, 3), 5.0 - t20, 1e-12) && Near(ax2.HeightAt(4, 0), 5.0 + 2 * t20, 1e-12), "slab axis pitch: reversing the axis direction swaps the rising side");
  SlopePlane ax3 = SlopeFromAxisPitch({1, 1}, {4, 5}, 0.0, 30.0);
  const double t30 = 0.5773502691896257;
  d8test::Check(ax3.ok && Near(ax3.HeightAt(1, 1), 0.0) && Near(ax3.HeightAt(4, 5), 0.0) && Near(ax3.HeightAt(1 - 0.8, 1 + 0.6), t30, 1e-12) && Near(ax3.Gradient(), t30, 1e-12), "slab axis pitch: an inclined axis (3,4,5) rises tan 30 per metre at right angles to it");
  SlopePlane inc = SlopeFromEdgeAngle({2, 1}, {7, 4}, 3.0, 15.0, {4, 6});
  d8test::Check(inc.ok && Near(inc.HeightAt(4, 6), 3.873105240448292, 1e-12) && Near(inc.HeightAt(2, 1), 3.0) && Near(inc.HeightAt(7, 4), 3.0, 1e-12) && Near(inc.HeightAt(4.5, 2.5), 3.0, 1e-12), "slab edge angle: an inclined edge (2,1)-(7,4), 15 degrees, interior (4,6): 3 + 3.2585 tan15 = 3.8731 there, the edge line stays at 3.0");
  SlopePlane incr = SlopeFromEdgeAngle({2, 1}, {7, 4}, 3.0, 15.0, {6, 0});
  d8test::Check(incr.ok && Near(incr.HeightAt(6, 0), 3.781199425664261, 1e-12) && Near(incr.HeightAt(4, 6), 3.0 - 3.2584731177076676 * 0.2679491924311227, 1e-12), "slab edge angle: with the interior on the right of the edge the slab rises to the right (3.7812 at (6,0)) and falls away from it");
  SlopePlane close = SlopeFromEdgeAngle({0, 0}, {1, 0}, 0.0, 45.0, {0.5, 0.25});
  d8test::Check(close.ok && Near(close.HeightAt(0.5, 0.25), 0.25, 1e-12) && Near(close.HeightAt(0.5, 0.75), 0.75, 1e-12), "slab edge angle: an interior point very close to the edge (0.25 m) still decides the side");
  d8test::Check(!SlopeFromEdgeAngle({0, 0}, {6, 0}, 0, 10, {3, 0}).error.empty() && !SlopeFromAxisPitch({1, 1}, {1, 1}, 0, 10).error.empty() && !SlopeFromAxisPitch({0, 0}, {1, 0}, 0, 95).error.empty(), "slab slope: every refusal carries a message");
  const std::vector<P2> slabOff = {{2, 3}, {8, 3}, {8, 7}, {2, 7}}, slabCw = {{2, 3}, {2, 7}, {8, 7}, {8, 3}};
  const double f30 = 1.1547005383792515;
  d8test::Check(Near(ax3.AreaFactor(), f30, 1e-12) && Near(ax3.AngleDeg(), 30.0, 1e-9) && Near(PolygonSurfaceArea(slabOff, ax3), 24.0 * f30, 1e-9) && Near(PolygonSurfaceArea(slabCw, ax3), 24.0 * f30, 1e-9), "slab pitch: a 30 degree plane inclined in both directions has area factor 1/cos30 = 1.1547 whichever way the outline winds");
  d8test::Check(!SlopeFromAxisPitch({1, 1}, {1, 1}, 0, 10).ok && !SlopeFromAxisPitch({0, 0}, {1, 0}, 0, 90).ok && !SlopeFromAxisPitch({0, 0}, {1, 0}, 0, -90).ok && SlopeFromAxisPitch({0, 0}, {1, 0}, 0, 89.9).ok && !SlopeFromEdgeAngle({0, 0}, {6, 0}, 0, 10, {3, 0}).ok, "slab slope: a zero-length axis, a pitch of 90 degrees or more, or an interior point on the edge line is refused");
  d8test::Check(Near(SlopeFromAxisPitch({0, 0}, {1, 0}, 2.0, 0.0).Gradient(), 0.0) && Near(SlopeFromAxisPitch({0, 0}, {1, 0}, 2.0, 0.0).HeightAt(7, 9), 2.0), "slab slope: a pitch of 0 is a level slab at z0");
}

// D8-ARCHICAD-PROPS-0015: "Provide the exposed area of each surface, discounting parts covered by other elements, so finish quantities per surface
// or material can be listed."
// Clauses: (1) exposed = face area minus the area covered; (2) covers that overlap each other are counted once; (3) a cover is clipped to the face
// (the part outside does not count); a cover outside or only touching the face removes nothing; (4) per-material totals, in order of first appearance;
// (5) a degenerate face or cover is refused.
// Wall face 6 x 3 = 18. Door (1,0)-(2,2.1) = 2.1, window (3,1)-(4.2,2.2) = 1.44, cabinet (1.5,0)-(2.5,1) overlaps the door in x 1.5-2, y 0-1 = 0.5 and adds
// 1.0 - 0.5 = 0.5: covered 4.04, exposed 13.96 (double counting would give 13.46). A cover (5,2)-(8,4) adds only x 5-6, y 2-3 = 1: covered 5.04, exposed 12.96.
// A cover (7,0)-(9,1) outside and (6,0)-(7,3) touching the right edge remove nothing. A cover equal to the face removes all (0).
// Cross of (1,0)-(2,3) and (0,1)-(3,2) on a 3 x 3 face: 3 + 3 - 1 = 5 covered, 4 exposed. Per material: brick faces 12.96 + (4 x 2.5 = 10 minus the corner cover
// (0,0)-(1,1) = 9) -> gross 28, exposed 21.96; plaster 18 / 18.
D8_EXTRA_TEST(Sq17ExposedSurfaceAreaDiscountsCovers) {
  const Rect wall{0, 0, 6, 3};
  SurfaceFace f{"brick", wall, {{1, 0, 2, 2.1}, {3, 1, 4.2, 2.2}}};
  ExposedResult r = ExposedArea(f);
  d8test::Check(r.ok && Near(r.gross, 18.0) && Near(r.covered, 3.54, 1e-12) && Near(r.exposed, 14.46, 1e-12), "exposed area: wall 18 m2 minus door 2.1 and window 1.44 leaves 14.46 m2");
  f.covers.push_back({1.5, 0, 2.5, 1});
  r = ExposedArea(f);
  d8test::Check(r.ok && Near(r.covered, 4.04, 1e-12) && Near(r.exposed, 13.96, 1e-12) && !Near(r.exposed, 13.46, 1e-6), "exposed area: a cover overlapping the door is counted once (covered 4.04, not 4.54)");
  f.covers.push_back({5, 2, 8, 4});
  r = ExposedArea(f);
  d8test::Check(r.ok && Near(r.covered, 5.04, 1e-12) && Near(r.exposed, 12.96, 1e-12), "exposed area: a cover sticking out of the wall counts only where it lies on the wall (1 m2)");
  f.covers.push_back({1, 4, 2, 6});
  f.covers.push_back({7, 0, 9, 1});
  f.covers.push_back({6, 0, 7, 3});
  f.covers.push_back({-2, -2, 0, 3});
  r = ExposedArea(f);
  d8test::Check(r.ok && Near(r.exposed, 12.96, 1e-12), "exposed area: covers outside the face or only touching its edge remove nothing");
  d8test::Check(Near(ExposedArea({"x", wall, {wall}}).exposed, 0.0, 1e-12) && Near(ExposedArea({"x", wall, {{-1, -1, 9, 9}}}).exposed, 0.0, 1e-12) && Near(ExposedArea({"x", wall, {}}).exposed, 18.0), "exposed area: a cover over the whole face leaves nothing, no cover leaves the face");
  r = ExposedArea({"x", {0, 0, 3, 3}, {{1, 0, 2, 3}, {0, 1, 3, 2}}});
  d8test::Check(r.ok && Near(r.covered, 5.0, 1e-12) && Near(r.exposed, 4.0, 1e-12), "exposed area: two crossing strips cover 3 + 3 - 1 = 5 m2");
  // union of 0.5-aligned rectangles against a cell count on a 0.5 grid (independent of the sweep used by the code)
  const std::vector<Rect> sets[3] = {{{0, 0, 2, 2}, {1, 1, 3, 3}, {0.5, 0.5, 2.5, 2.5}}, {{0, 0, 4, 1}, {0, 0, 1, 4}, {3, 0, 4, 4}, {0, 3, 4, 4}}, {{0.5, 0.5, 1.5, 3.5}, {1, 0, 2, 1}, {1.5, 2, 3.5, 3}, {2.5, 0.5, 3.5, 2.5}, {0, 0, 0.5, 0.5}}};
  bool grid = true;
  for (int k = 0; k < 3; ++k) {
    int cells = 0;
    for (int i = 0; i < 8; ++i)
      for (int j = 0; j < 8; ++j) {
        const double cx = 0.25 + 0.5 * i, cy = 0.25 + 0.5 * j;
        bool in = false;
        for (const Rect& c : sets[k]) in = in || (cx > c.x0 && cx < c.x1 && cy > c.y0 && cy < c.y1);
        cells += in ? 1 : 0;
      }
    const ExposedResult e = ExposedArea({"m", {0, 0, 4, 4}, sets[k]});
    grid = grid && e.ok && Near(e.covered, cells * 0.25, 1e-12) && Near(e.exposed, 16.0 - cells * 0.25, 1e-12);
  }
  d8test::Check(grid, "exposed area: the union of three overlapping rectangle sets equals the cell count of an independent grid");
  const std::vector<SurfaceFace> faces = {{"brick", wall, {{1, 0, 2, 2.1}, {3, 1, 4.2, 2.2}, {1.5, 0, 2.5, 1}, {5, 2, 8, 4}}}, {"glass", wall, {}}, {"brick", {0, 0, 4, 2.5}, {{0, 0, 1, 1}}}};
  bool ok = false;
  const std::vector<MaterialArea> m = ExposedByMaterial(faces, &ok);
  d8test::Check(ok && m.size() == 2 && m[0].material == "brick" && Near(m[0].gross, 28.0) && Near(m[0].exposed, 21.96, 1e-12) && m[1].material == "glass" && Near(m[1].gross, 18.0) && Near(m[1].exposed, 18.0), "exposed area per material: brick 28 / 21.96 m2 (two faces), plaster 18 / 18, in order of first appearance");
  r = ExposedArea({"x", {10, 20, 14, 23}, {{11, 20, 12, 22}, {11.5, 21, 13, 23}, {13.5, 19, 15, 21}}});
  d8test::Check(r.ok && Near(r.gross, 12.0) && Near(r.covered, 5.0, 1e-12) && Near(r.exposed, 7.0, 1e-12), "exposed area: a face away from the origin, 4 x 3 at (10,20): covers 2 + 3 - 0.5 overlap + 0.5 clipped = 5, exposed 7");
  d8test::Check(!ExposedArea({"x", {0, 2, 3, 2}, {}}).ok && !ExposedArea({"x", {1, 0, 1, 2}, {}}).ok && !ExposedArea({"x", {0, 0, 3, 3}, {{0, 1, 2, 1}}}).ok, "exposed area: a face or cover of zero height or zero width is refused");
  d8test::Check(!ExposedArea({"x", {0, 0, 0, 3}, {}}).ok && !ExposedArea({"x", {0, 0, 3, 3}, {{1, 1, 1, 2}}}).ok && !ExposedArea({"x", {2, 0, 1, 3}, {}}).ok && !ExposedArea({"x", {0, 3, 3, 1}, {}}).ok, "exposed area: a face or cover with no extent is refused");
  bool ok2 = true;
  const std::vector<MaterialArea> bad = ExposedByMaterial({{"a", wall, {}}, {"b", {0, 0, 0, 0}, {}}}, &ok2);
  d8test::Check(!ok2 && bad.empty(), "exposed area per material: one invalid face refuses the list");
}

// D8-ARCHICAD-ANALYSIS-0002 (narrowed to the calculation and override): "Calculate the U-value or R-value of a structure from each skin's thickness,
// conductivity, density and heat capacity ..., with a manual override."
// Skins outside to inside: 0.10 m lambda 0.04 (rho 30, c 1400) and 0.20 m lambda 1.0 (rho 2400, c 1000): R layers = 0.1/0.04 + 0.2/1.0 = 2.5 + 0.2 = 2.7.
// ISO 6946 surface resistances: R_se 0.04, R_si 0.13 horizontal / 0.10 upward / 0.17 downward: R_total 2.87 / 2.84 / 2.91, U = 0.3484320557 / 0.3521126761 / 0.3436426117.
// Areal heat capacity 30 x 1400 x 0.1 + 2400 x 1000 x 0.2 = 4200 + 480000 = 484200 J/m2K, mass 3 + 480 = 483 kg/m2. Override U 0.25: R_total 4, R shown when
// asked for. Refusals: override <= 0, no skins without override, a skin without thickness or conductivity, a negative density or heat capacity.
D8_EXTRA_TEST(Sq17StructureUOrRValueWithOverride) {
  ThermalSpec sp;
  sp.skins = {{0.10, 0.04, 30, 1400}, {0.20, 1.0, 2400, 1000}};
  ThermalOutput o = ThermalFromSkins(sp);
  d8test::Check(o.ok && Near(o.r_layers, 2.7, 1e-12) && Near(o.r_si, 0.13) && Near(o.r_se, 0.04) && Near(o.r_total, 2.87, 1e-12) && Near(o.u_value, 0.3484320557491289, 1e-12) && Near(o.headline, o.u_value) && !o.overridden, "U-value: 0.1 m at 0.04 plus 0.2 m at 1.0 with R_si 0.13 and R_se 0.04 gives R 2.87 and U 0.34843");
  d8test::Check(Near(o.areal_heat_capacity, 484200.0, 1e-6) && Near(o.mass_per_area, 483.0, 1e-9), "U-value: areal heat capacity 484200 J/m2K and mass 483 kg/m2 from density and heat capacity");
  sp.flow = HeatFlow::Upward;
  o = ThermalFromSkins(sp);
  d8test::Check(o.ok && Near(o.r_si, 0.10) && Near(o.r_total, 2.84, 1e-12) && Near(o.u_value, 0.35211267605633806, 1e-12), "U-value: upward heat flow uses R_si 0.10 (R 2.84)");
  sp.flow = HeatFlow::Downward;
  o = ThermalFromSkins(sp);
  d8test::Check(o.ok && Near(o.r_si, 0.17) && Near(o.r_total, 2.91, 1e-12) && Near(o.u_value, 0.3436426116838488, 1e-12), "U-value: downward heat flow uses R_si 0.17 (R 2.91)");
  sp.flow = HeatFlow::Horizontal;
  sp.report_r = true;
  o = ThermalFromSkins(sp);
  d8test::Check(o.ok && Near(o.headline, 2.87, 1e-12) && Near(o.u_value, 0.3484320557491289, 1e-12), "U-value: the R-value toggle makes R the headline value, U is still reported");
  sp.override_u = 0.25;
  o = ThermalFromSkins(sp);
  d8test::Check(o.ok && o.overridden && Near(o.u_value, 0.25) && Near(o.r_total, 4.0, 1e-12) && Near(o.headline, 4.0, 1e-12) && Near(o.r_layers, 2.7, 1e-12) && Near(o.areal_heat_capacity, 484200.0, 1e-6), "U-value: a manual override of 0.25 replaces the calculated value (R 4.0); skin data are still reported");
  sp.report_r = false;
  o = ThermalFromSkins(sp);
  d8test::Check(Near(o.headline, 0.25), "U-value: with the override and U shown the headline is 0.25");
  ThermalSpec only;
  only.override_u = 0.5;
  o = ThermalFromSkins(only);
  d8test::Check(o.ok && Near(o.u_value, 0.5) && Near(o.r_total, 2.0) && o.overridden, "U-value: an override needs no skins");
  ThermalSpec reorder;
  reorder.skins = {{0.20, 1.0, 2400, 1000}, {0.10, 0.04, 30, 1400}};
  d8test::Check(Near(ThermalFromSkins(reorder).u_value, 0.3484320557491289, 1e-12), "U-value: the order of the skins does not change the steady-state U-value");
  ThermalSpec bad;
  bad.skins = {{0.1, 0.04, 30, 1400}};
  bad.override_u = 0.0;
  d8test::Check(!ThermalFromSkins(bad).ok && !ThermalFromSkins(bad).error.empty(), "U-value: an override of 0 is refused");
  bad.override_u = -0.2;
  d8test::Check(!ThermalFromSkins(bad).ok, "U-value: a negative override is refused");
  bad.override_u.reset();
  d8test::Check(ThermalFromSkins(bad).ok && !ThermalFromSkins(ThermalSpec()).ok, "U-value: no skins and no override is refused");
  ThermalSpec b2;
  b2.skins = {{0.0, 0.04, 30, 1400}};
  ThermalSpec b3;
  b3.skins = {{0.1, 0.0, 30, 1400}};
  ThermalSpec b4;
  b4.skins = {{0.1, 0.04, -1, 1400}};
  ThermalSpec b5;
  b5.skins = {{0.1, 0.04, 30, -1}};
  ThermalSpec b6;
  b6.skins = {{0.1, 0.04, 0, 0}};
  d8test::Check(!ThermalFromSkins(b2).ok && !ThermalFromSkins(b3).ok && !ThermalFromSkins(b4).ok && !ThermalFromSkins(b5).ok && ThermalFromSkins(b6).ok, "U-value: a skin without thickness or conductivity, or with negative density or heat capacity, is refused (zero density is allowed)");
}

// D8-REVIT-CENSUS-0299 (narrowed): a space extends upward to a chosen level plus an offset. height = (upper level + upper offset) - (base level +
// base offset), volume = area x height. Area 20, levels 0 and 3.0: 3 m, 60 m3; upper offset -0.3: 2.7 m, 54 m3; base offset 0.15 and upper offset -0.3: 2.55,
// 51 m3; upper level 6.0 with base 3.0 and base offset 0.1, upper offset 0.2: 3.1 m, 62 m3. A height of zero or below, or a negative area, is refused.
D8_EXTRA_TEST(Sq17SpaceExtendsToUpperLimit) {
  SpaceVolume v = ComputeSpaceVolume({20, 0, 0, 3.0, 0});
  d8test::Check(v.ok && Near(v.height, 3.0) && Near(v.volume, 60.0), "space: area 20 from level 0 to level 3.0 is 3 m high, 60 m3");
  v = ComputeSpaceVolume({20, 0, 0, 3.0, -0.3});
  d8test::Check(v.ok && Near(v.height, 2.7, 1e-12) && Near(v.volume, 54.0, 1e-12), "space: an upper offset of -0.3 lowers the limit (2.7 m, 54 m3)");
  v = ComputeSpaceVolume({20, 0, 0.15, 3.0, -0.3});
  d8test::Check(v.ok && Near(v.height, 2.55, 1e-12) && Near(v.volume, 51.0, 1e-12), "space: a base offset of 0.15 raises the bottom (2.55 m, 51 m3)");
  v = ComputeSpaceVolume({20, 3.0, 0.1, 6.0, 0.2});
  d8test::Check(v.ok && Near(v.height, 3.1, 1e-12) && Near(v.volume, 62.0, 1e-12), "space: between level 3.0 (+0.1) and level 6.0 (+0.2) the height is 3.1 m");
  d8test::Check(!ComputeSpaceVolume({20, 0, 0, 0, 0}).ok && !ComputeSpaceVolume({20, 3.0, 0, 3.0, -1.0}).ok && !ComputeSpaceVolume({20, 3.0, 0, 0, 0}).ok, "space: a zero or negative height is refused");
  d8test::Check(!ComputeSpaceVolume({-1, 0, 0, 3, 0}).ok && ComputeSpaceVolume({0, 0, 0, 3, 0}).ok && Near(ComputeSpaceVolume({0, 0, 0, 3, 0}).volume, 0.0), "space: a negative area is refused, a zero area has no volume");
}

// D8-FORMA-CENSUS-0025: "a building height value derived from floor count and floor height that can also be typed directly and then drives floors."
// 12 floors x 3.2 = 38.4 m. Typing 38.4 gives back 12 floors of 3.2. Typing 10 m with 4 m floors: 10/4 = 2.5, the nearest whole number (half up) is 3, the floor
// height becomes 10/3 = 3.3333333 so that 3 floors fill 10 m exactly. 12.4 m at 3.0: 4.133 -> 4 floors of 3.1. 13.5 at 3.0: 4.5 -> 5 floors of 2.7. 2.0 m at 3.2: 0.625 ->
// at least 1 floor of 2.0. Zero or negative inputs are refused (floors 0).
D8_EXTRA_TEST(Sq17BuildingHeightFromFloorsOrTypedHeight) {
  BuildingHeight b = BuildingFromFloors(12, 3.2);
  d8test::Check(b.floors == 12 && Near(b.floor_height, 3.2) && Near(b.height, 38.4, 1e-12), "building height: 12 floors of 3.2 m make 38.4 m");
  b = BuildingFromHeight(38.4, 3.2);
  d8test::Check(b.floors == 12 && Near(b.floor_height, 3.2, 1e-12) && Near(b.height, 38.4), "building height: typing 38.4 m returns 12 floors of 3.2 m");
  b = BuildingFromHeight(10.0, 4.0);
  d8test::Check(b.floors == 3 && Near(b.floor_height, 10.0 / 3.0, 1e-12) && Near(b.height, 10.0) && Near(b.floors * b.floor_height, 10.0, 1e-12), "building height: typing 10 m with 4 m floors drives 3 floors (2.5 rounds up) of 3.3333 m");
  b = BuildingFromHeight(12.4, 3.0);
  d8test::Check(b.floors == 4 && Near(b.floor_height, 3.1, 1e-12) && Near(b.height, 12.4), "building height: 12.4 m at 3 m floors drives 4 floors of 3.1 m");
  b = BuildingFromHeight(13.5, 3.0);
  d8test::Check(b.floors == 5 && Near(b.floor_height, 2.7, 1e-12), "building height: 13.5 m at 3 m floors (4.5) drives 5 floors of 2.7 m");
  b = BuildingFromHeight(2.0, 3.2);
  d8test::Check(b.floors == 1 && Near(b.floor_height, 2.0) && Near(b.height, 2.0), "building height: a typed height below one floor gives one floor");
  b = BuildingFromFloors(3, 0.5);
  d8test::Check(b.floors == 3 && Near(b.floor_height, 0.5) && Near(b.height, 1.5), "building height: 3 floors of 0.5 m make 1.5 m (any positive floor height is valid)");
  b = BuildingFromHeight(2.0, 0.5);
  d8test::Check(b.floors == 4 && Near(b.floor_height, 0.5), "building height: typing 2 m with 0.5 m floors gives 4 floors");
  b = BuildingFromHeight(1.0, 3.2);
  d8test::Check(b.floors == 1 && Near(b.floor_height, 1.0) && Near(b.height, 1.0), "building height: 1 m typed with 3.2 m floors (0.31 of a floor) is still one floor of 1.0 m");
  b = BuildingFromHeight(3.0, 3.0);
  d8test::Check(b.floors == 1 && Near(b.floor_height, 3.0), "building height: exactly one floor height is one floor");
  d8test::Check(BuildingFromFloors(0, 3.2).floors == 0 && BuildingFromFloors(0, 3.2).floor_height == 0.0 && BuildingFromFloors(0, 3.2).height == 0.0 && BuildingFromFloors(-2, 3.2).floors == 0 && BuildingFromFloors(5, 0.0).floors == 0 && BuildingFromFloors(5, 0.0).height == 0.0 && BuildingFromFloors(5, -3.0).floors == 0 && BuildingFromFloors(1, 3.0).floors == 1, "building height: zero or negative floors or floor height are refused");
  d8test::Check(BuildingFromHeight(0.0, 3.2).floors == 0 && BuildingFromHeight(-4.0, 3.2).floors == 0 && BuildingFromHeight(10.0, 0.0).floors == 0 && BuildingFromHeight(10.0, 0.0).height == 0.0 && BuildingFromHeight(10.0, -3.0).floors == 0 && BuildingFromHeight(-1.0, 3.0).floor_height == 0.0 && Near(BuildingFromHeight(0, 3.2).height, 0.0), "building height: a typed height or floor height of zero or less is refused");
}
