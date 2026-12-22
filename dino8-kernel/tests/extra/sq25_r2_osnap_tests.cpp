// SQ25 r2 test repair, the typed object-snap keywords (kernel cad2d_sq14_snap.h): INT on arcs whose centre is off the axes, a pick just beyond an arc end, and the apparent intersection
// that INT must not give. All expected points are plane geometry worked out in the comments; nothing is read back from the code under test.
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_sq14_snap.h"
#include "test_registry.h"

namespace {
namespace c2 = dino8::kernel::cad2d;
using c2::P2;
using namespace dino8::kernel::cad2d::sq14;

const double kD = 3.14159265358979323846 / 180;
bool Near(double a, double b, double t = 1e-9) { return std::fabs(a - b) <= t; }
bool NearP(P2 p, double x, double y, double t = 1e-9) { return Near(p.x, x, t) && Near(p.y, y, t); }

void Hit(const char* what, const std::string& kw, const SnapScene& sc, double px, double py, double ap, double ex, double ey, double tol = 1e-9) {
  P2 o{-777, -777};
  const bool ok = OverrideSnap(kw, sc, {px, py}, {0, 0}, ap, o);
  d8test::Check(ok && NearP(o, ex, ey, tol), (std::string(what) + " [" + kw + "]").c_str());
}
void Miss(const char* what, const std::string& kw, const SnapScene& sc, double px, double py, double ap) {
  P2 o{-777, -777};
  const bool ok = OverrideSnap(kw, sc, {px, py}, {0, 0}, ap, o);
  d8test::Check(!ok && NearP(o, -777, -777), (std::string(what) + " [" + kw + "]").c_str());
}
SnapArc Arc(double cx, double cy, double r, double a0, double sweep) {
  SnapArc a;
  a.c = {cx, cy};
  a.r = r;
  a.a0_deg = a0;
  a.sweep_deg = sweep;
  return a;
}
}  // namespace

// D8-AUTOCAD-CENSUS-1330 (END) and -1335 (INT). By hand:
// (1) An arc about (0,5) of radius 3 from 0 to 60 degrees, and the vertical segment x = 3 cos 30 = 2.598076 from y = 4 to y = 9: the circle meets the line at y = 5 + 3 sin 30 = 6.5 (angle 30,
//     inside the arc) and at y = 3.5 (below the segment). A pick on the crossing (2.598076, 6.5), aperture 0.2, snaps to (2.598076, 6.5). The same arc about (0,0) with a pick at the
//     same place would not be the same arc: the centre height counts in the angle of the pick.
// (2) Just beyond the end of an arc the pick is still on the arc when it is within the aperture of the end point: the arc about (0,0), radius 3, from 0 to 60 degrees; the vertical segment
//     x = 1.5 from y = 0 to 4 meets the circle at (1.5, 3 sin 60) = (1.5, 2.598076), the arc's far end. A pick at angle 65 on the circle, (3 cos 65, 3 sin 65) = (1.267857, 2.718923), is
//     0.2322 from the segment and 0.2618 from the arc end: with the aperture 0.3 the snap is (1.5, 2.598076); with the aperture 0.2 neither is under the pick. The near end: the segment y = 0 from
//     x = 0 to 5 meets the circle at (3,0), the arc's start; a pick at angle -5, (2.988585, -0.261472), is 0.2615 from both: the snap is (3,0) with the aperture 0.3.
// (3) Two segments in space whose views from above cross at (5,5) (one runs (0,0,0)-(10,10,0), the other (0,10,5)-(10,0,5)) do not intersect: INT finds nothing for them; APP finds the crossing
//     in the view (5,5), also together with INT; a pick far from the second one finds nothing with APP either. (4) is the pair of circles described just above the scene.
D8_EXTRA_TEST(Sq25R2OsnapIntersectionOffCentreArcArcEndsAndTheApparentMode) {
  SnapScene a;
  a.arcs = {Arc(0, 5, 3, 0, 60)};
  const double x30 = 3 * std::cos(30 * kD);
  a.segs = {{{x30, 4}, {x30, 9}}};
  Hit("arc about (0,5) crossed by a vertical segment at its 30 degree point", "INT", a, x30, 6.5, 0.2, x30, 6.5);
  Hit("the same with the end typed in full", "INTERSECTION", a, x30 + 0.05, 6.45, 0.2, x30, 6.5);
  SnapScene b;
  b.arcs = {Arc(0, 0, 3, 0, 60)};
  b.segs = {{{1.5, 0}, {1.5, 4}}};
  const double ex = 1.5, ey = 3 * std::sin(60 * kD);
  Hit("pick just beyond the far end of an arc, aperture 0.3", "INT", b, 3 * std::cos(65 * kD), 3 * std::sin(65 * kD), 0.3, ex, ey);
  Miss("pick just beyond the far end of an arc, aperture 0.2", "INT", b, 3 * std::cos(65 * kD), 3 * std::sin(65 * kD), 0.2);
  SnapScene c;
  c.arcs = {Arc(0, 0, 3, 0, 60)};
  c.segs = {{{0, 0}, {5, 0}}};
  Hit("pick just before the start of an arc, aperture 0.3", "INT", c, 3 * std::cos(-5 * kD), 3 * std::sin(-5 * kD), 0.3, 3, 0);
  Miss("pick just before the start of an arc, aperture 0.2", "INT", c, 3 * std::cos(-5 * kD), 3 * std::sin(-5 * kD), 0.2);
  // (4) Two circles about (2,1) and (8,1), both of radius 5 (centres 6 apart): the common chord is the line x = 5; with a = (25 - 25 + 36) / 12 = 3 from the first centre and half chord
  //     h = sqrt(25 - 9) = 4 the crossings are (5, 1 + 4) = (5,5) and (5, 1 - 4) = (5,-3). A pick near (5,5) (0.14 from one circle, 0.02 from the other) snaps to (5,5), one near (5,-3) to (5,-3).
  SnapScene cc;
  cc.arcs = {Arc(2, 1, 5, 0, 360), Arc(8, 1, 5, 0, 360)};
  Hit("two circles off the origin: the upper crossing", "INT", cc, 5.1, 4.9, 0.5, 5, 5);
  Hit("two circles off the origin: the lower crossing", "INT", cc, 4.9, -2.9, 0.5, 5, -3);
  // (5) An arc about (4,0) of radius 3 from 40 to 90 degrees and the horizontal segment y = 3 sin 60 = 2.598076 from x = 3 to 8: the circle meets the line at x = 4 + 1.5 = 5.5 (angle 60,
  //     inside the arc) and at x = 2.5 (angle 120, outside the arc and the segment): a pick on (5.5, 2.598076) snaps there (the centre's x counts in the angle of the pick).
  SnapScene off;
  off.arcs = {Arc(4, 0, 3, 40, 50)};
  off.segs = {{{3, 3 * std::sin(60 * kD)}, {8, 3 * std::sin(60 * kD)}}};
  Hit("arc about (4,0) from 40 to 90 degrees crossed at its 60 degree point", "INT", off, 5.5, 3 * std::sin(60 * kD), 0.2, 5.5, 3 * std::sin(60 * kD));
  // (6) The ends of an arc count within a rounding error only: the arc about (0,0), radius 3, from 0 to 60 degrees. The horizontal segment y = 3 sin(-5e-7 degrees) from x = 0 to 5 meets the
  //     circle at the angle -5e-7 degrees (just before the start, which is beyond the rounding error 1e-9): no crossing on the arc; at -5e-10 degrees it is within the error: the crossing
  //     (3 cos, 3 sin) is the start (3,0) to within 3e-8. The vertical segment x = 3 cos(60.0000005 degrees) from y = 0 to 4 meets the circle at that angle (beyond the end by 5e-7 degrees):
  //     no crossing; at 60 + 5e-10 degrees it is accepted: (1.5, 2.598076).
  SnapScene before;
  before.arcs = {Arc(0, 0, 3, 0, 60)};
  before.segs = {{{0, 3 * std::sin(-5e-7 * kD)}, {5, 3 * std::sin(-5e-7 * kD)}}};
  Miss("an angle 5e-7 degrees before the start of an arc is not on it", "INT", before, 2.9, -0.1, 0.3);
  SnapScene before_ok;
  before_ok.arcs = {Arc(0, 0, 3, 0, 60)};
  before_ok.segs = {{{0, 3 * std::sin(-5e-10 * kD)}, {5, 3 * std::sin(-5e-10 * kD)}}};
  Hit("an angle 5e-10 degrees before the start of an arc is on it", "INT", before_ok, 2.9, -0.1, 0.3, 3, 0, 1e-7);
  SnapScene beyond;
  beyond.arcs = {Arc(0, 0, 3, 0, 60)};
  beyond.segs = {{{3 * std::cos((60 + 5e-7) * kD), 0}, {3 * std::cos((60 + 5e-7) * kD), 4}}};
  Miss("an angle 5e-7 degrees beyond the end of an arc is not on it", "INT", beyond, 1.4, 2.6, 0.3);
  SnapScene beyond_ok;
  beyond_ok.arcs = {Arc(0, 0, 3, 0, 60)};
  beyond_ok.segs = {{{3 * std::cos((60 + 5e-10) * kD), 0}, {3 * std::cos((60 + 5e-10) * kD), 4}}};
  Hit("an angle 5e-10 degrees beyond the end of an arc is on it", "INT", beyond_ok, 1.4, 2.6, 0.3, 1.5, 3 * std::sin(60 * kD), 1e-7);
  SnapScene s;
  s.segs3 = {{0, 0, 0, 10, 10, 0}, {0, 10, 5, 10, 0, 5}};
  Miss("segments in space that only look as if they cross are not an intersection", "INT", s, 5, 5, 0.5);
  Hit("the apparent intersection is the crossing in the view", "APP", s, 5.1, 4.9, 0.5, 5, 5);
  Hit("the apparent intersection together with the intersection", "INT,APP", s, 5.1, 4.9, 0.5, 5, 5);
  Miss("a pick near only one of the two segments gives no apparent intersection", "APP", s, 1, 1, 0.5);
  Miss("a pick away from the crossing but within reach of nothing", "APP", s, 5, 8, 0.5);
}
