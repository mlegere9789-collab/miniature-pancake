// Tests of include/dino8/kernel/arch_calc.h (src/arch_calc.cpp): the pitch of a roof plane in its three notations and the plane it defines, and the
// calculated area and volume of a zone (Register rows D8-ARCHICAD-CENSUS-0091, D8-ARCHICAD-CENSUS-0121). Expected values are closed forms worked out
// by hand or outside the code: tan and atan of the stated angles, rectangle areas, half-plane areas of a rectangle under a ceiling that slopes
// linearly.
#include <cmath>
#include <vector>

#include "dino8/kernel/arch_calc.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel;

bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

// D8-ARCHICAD-CENSUS-0091 (narrowed): the pitch of a roof plane is given as an angle, a percent slope (100 x rise / run) or a rise over a run and
// converts exactly between them; a falling plane has a negative pitch; a vertical plane (90 degrees or more), a run of 0 or less and a value that is
// not a number are not a pitch; the plane through an eave line at the eave elevation rises by pitch x distance measured perpendicular to the eave on
// the chosen side.
// 45 degrees = 100 % = 1:1; 30 degrees = tan 30 = 57.7350269 %; 25 % = atan 0.25 = 14.0362435 degrees (rise 3 over run 12 as well); 50 % =
// 26.5650512 degrees; -10 % = -5.7105931 degrees; z 3 -> 4.5 over 3 m = 50 %.
// Plane: eave (0, 0) -> (10, 0) at z 3, pitch 30 degrees rising to the left of the eave direction (+y): z(x, 2) = 3 + 2 tan 30 = 4.1547005, z(x, -2) =
// 3 - 1.1547005 = 1.8452995; rising to the right it is the other way round. 45 degrees rising to +y has the normal (0, -1, 1) / sqrt 2.
D8_EXTRA_TEST(Sq10ArchRoofPitchNotationsAndPlane) {
  const RoofPitch p45 = PitchFromDegrees(45.0);
  d8test::Check(p45.valid && Near(p45.degrees, 45.0, 1e-12) && Near(p45.percent, 100.0, 1e-9) && Near(p45.rise_per_run, 1.0, 1e-12), "pitch: 45 degrees is 100 percent, rise 1 per run 1");
  const RoofPitch p30 = PitchFromDegrees(30.0);
  d8test::Check(p30.valid && Near(p30.percent, 57.73502691896257, 1e-9) && Near(p30.rise_per_run, 0.5773502691896257, 1e-12), "pitch: 30 degrees is 57.7350 percent");
  const RoofPitch q25 = PitchFromPercent(25.0);
  d8test::Check(q25.valid && Near(q25.degrees, 14.036243467926477, 1e-9) && Near(q25.percent, 25.0, 1e-9) && Near(q25.rise_per_run, 0.25, 1e-12), "pitch: 25 percent is 14.0362 degrees");
  const RoofPitch r312 = PitchFromRiseRun(3.0, 12.0);
  d8test::Check(r312.valid && Near(r312.degrees, 14.036243467926477, 1e-9) && Near(r312.percent, 25.0, 1e-9), "pitch: rise 3 over run 12 equals 25 percent");
  const RoofPitch p50 = PitchFromPercent(50.0);
  d8test::Check(Near(p50.degrees, 26.56505117707799, 1e-9) && Near(PitchFromRiseRun(1.0, 2.0).degrees, p50.degrees, 1e-12) && Near(PitchFromDegrees(p50.degrees).percent, 50.0, 1e-9), "pitch: 50 percent is 26.5651 degrees, and back");
  const RoofPitch neg = PitchFromPercent(-10.0);
  d8test::Check(neg.valid && Near(neg.degrees, -5.710593137499643, 1e-9) && neg.rise_per_run < 0 && PitchFromDegrees(-30.0).percent < 0 && Near(PitchFromRiseRun(-1.0, 4.0).percent, -25.0, 1e-9), "pitch: a falling plane has a negative pitch, -10 percent is -5.7106 degrees");
  const RoofPitch el = PitchFromElevation(3.0, 4.5, 3.0);
  d8test::Check(el.valid && Near(el.percent, 50.0, 1e-9) && Near(PitchFromElevation(3.0, 1.5, 3.0).percent, -50.0, 1e-9) && Near(PitchFromElevation(2.0, 2.0, 5.0).degrees, 0.0, 1e-12), "pitch: from heights 3 and 4.5 over 3 m it is 50 percent, down to 1.5 it is -50 percent, level it is 0");
  bool rt = true;
  for (double deg : {-80.0, -45.0, -1.0, 0.0, 0.5, 10.0, 33.0, 60.0, 85.0}) {
    const RoofPitch a = PitchFromDegrees(deg), b = PitchFromPercent(a.percent), c = PitchFromRiseRun(a.rise_per_run * 7.0, 7.0);
    rt = rt && a.valid && b.valid && c.valid && Near(b.degrees, deg, 1e-9) && Near(c.degrees, deg, 1e-9) && Near(a.percent, 100.0 * std::tan(deg * 3.14159265358979323846 / 180.0), 1e-9);
  }
  d8test::Check(rt, "pitch: degrees -> percent -> degrees and -> rise over run return the angle for nine angles between -80 and 85");
  d8test::Check(!PitchFromDegrees(90.0).valid && !PitchFromDegrees(-90.0).valid && !PitchFromDegrees(91.0).valid && !PitchFromDegrees(std::nan("")).valid && PitchFromDegrees(89.9).valid, "pitch refused: 90 degrees (vertical), beyond it, not a number; 89.9 is a pitch");
  d8test::Check(!PitchFromRiseRun(1.0, 0.0).valid && !PitchFromRiseRun(1.0, -2.0).valid && !PitchFromElevation(0.0, 1.0, 0.0).valid && !PitchFromPercent(std::nan("")).valid, "pitch refused: a run of 0 or less, a distance of 0, a percent that is not a number");
  d8test::Check(PitchFromDegrees(0.0).valid && Near(PitchFromDegrees(0.0).percent, 0.0, 1e-15) && PitchFromPercent(0.0).valid, "pitch: level is a pitch of 0");

  const RoofPlane left = RoofPlaneFromPitch({0, 0}, {10, 0}, 3.0, p30, true);
  d8test::Check(left.valid && Near(RoofPlaneElevationAt(left, 4.0, 2.0), 3.0 + 2.0 * 0.5773502691896257, 1e-12) && Near(RoofPlaneElevationAt(left, 4.0, -2.0), 3.0 - 2.0 * 0.5773502691896257, 1e-12) && Near(RoofPlaneElevationAt(left, 7.0, 0.0), 3.0, 1e-12), "plane: pitch 30 rising to the left of the eave: 4.1547 at 2 m left, 1.8453 at 2 m right, 3.0 on the eave");
  const RoofPlane right = RoofPlaneFromPitch({0, 0}, {10, 0}, 3.0, p30, false);
  d8test::Check(right.valid && Near(RoofPlaneElevationAt(right, 4.0, 2.0), 3.0 - 1.1547005383792515, 1e-12) && Near(RoofPlaneElevationAt(right, 4.0, -2.0), 3.0 + 1.1547005383792515, 1e-12), "plane: rising to the right it is the other way round");
  const RoofPlane rev = RoofPlaneFromPitch({10, 0}, {0, 0}, 3.0, p30, true);
  d8test::Check(Near(RoofPlaneElevationAt(rev, 4.0, -2.0), 3.0 + 1.1547005383792515, 1e-12), "plane: reversing the eave direction swaps its left and right");
  const RoofPlane fall = RoofPlaneFromPitch({0, 0}, {10, 0}, 3.0, neg, true);
  d8test::Check(fall.valid && RoofPlaneElevationAt(fall, 5.0, 4.0) < 3.0 && Near(RoofPlaneElevationAt(fall, 5.0, 4.0), 3.0 - 0.4, 1e-12), "plane: a negative pitch falls away from the eave, -10 percent over 4 m is -0.4");
  const RoofPlane diag = RoofPlaneFromPitch({0, 0}, {3, 4}, 0.0, p45, true);
  d8test::Check(diag.valid && Near(RoofPlaneElevationAt(diag, -4.0, 3.0), 5.0, 1e-12), "plane: the distance is measured perpendicular to a slanted eave: (-4, 3) is 5 m from the eave 0-(3, 4), height 5 at 45 degrees");
  double n[3];
  RoofPlaneNormal(RoofPlaneFromPitch({0, 0}, {10, 0}, 0.0, p45, true), n);
  d8test::Check(Near(n[0], 0.0, 1e-12) && Near(n[1], -0.7071067811865476, 1e-12) && Near(n[2], 0.7071067811865476, 1e-12), "plane: the normal of a 45 degree plane rising to +y is (0, -0.7071, 0.7071)");
  // An eave that does not pass through the origin and whose up-slope direction has an x part: eave (5, 5) -> (5, 9) at 2.0, 25 percent rising to the
  // left of +y, which is -x: z(3, 7) = 2 + 0.25 x 2 = 2.5, z(7, 7) = 1.5, z(5, 100) = 2.0 along the eave line.
  const RoofPlane vert = RoofPlaneFromPitch({5, 5}, {5, 9}, 2.0, q25, true);
  d8test::Check(vert.valid && Near(RoofPlaneElevationAt(vert, 3.0, 7.0), 2.5, 1e-12) && Near(RoofPlaneElevationAt(vert, 7.0, 7.0), 1.5, 1e-12) && Near(RoofPlaneElevationAt(vert, 5.0, 100.0), 2.0, 1e-12) && Near(RoofPlaneElevationAt(vert, 5.0, -3.0), 2.0, 1e-12), "plane: an eave away from the origin: 0.5 higher 2 m to the left, 0.5 lower 2 m to the right, level along the eave");
  // The normal of the 45 degree plane over the 3-4-5 eave (0, 0) -> (3, 4) rises to (-0.8, 0.6): (0.8, -0.6, 1) / sqrt 2 = (0.565685, -0.424264, 0.707107).
  double nn[3];
  RoofPlaneNormal(RoofPlaneFromPitch({0, 0}, {3, 4}, 0.0, p45, true), nn);
  d8test::Check(Near(nn[0], 0.8 * 0.7071067811865476, 1e-12) && Near(nn[1], -0.6 * 0.7071067811865476, 1e-12) && Near(nn[2], 0.7071067811865476, 1e-12) && Near(nn[0] * nn[0] + nn[1] * nn[1] + nn[2] * nn[2], 1.0, 1e-12), "plane: the unit normal over a slanted eave is (0.5657, -0.4243, 0.7071)");
  double zz[3] = {9, 9, 9};
  RoofPlaneNormal(RoofPlane(), zz);
  d8test::Check(zz[0] == 0.0 && zz[1] == 0.0 && zz[2] == 0.0, "plane: an invalid plane has the normal (0, 0, 0)");
  d8test::Check(!RoofPlaneFromPitch({1, 1}, {1, 1}, 0.0, p45, true).valid && !RoofPlaneFromPitch({0, 0}, {1, 0}, 0.0, PitchFromDegrees(90.0), true).valid && std::isnan(RoofPlaneElevationAt(RoofPlane(), 0, 0)), "plane refused: coincident eave points, an invalid pitch; an invalid plane has no elevation");
}

// D8-ARCHICAD-CENSUS-0121 (narrowed): the calculated area of a zone follows its geometry and its rules: the gross area is the polygon area (either
// winding); the net area subtracts the elements that reduce it (Subtract and ReduceArea effects) whose area is at least the minimum element area;
// the volume is (gross - the Subtract elements counted) x height; elements with effect None or area below the minimum count for nothing; under low
// ceilings the area below a limit counts with a reduced share; recesses add their area when deep and/or large enough.
// Zone 6 x 4 = 24 m2, height 2.5. Elements: column 0.25 (Subtract), wall stub 0.04 (Subtract, under the minimum 0.1), cupboard 1.0 (ReduceArea),
// hatch 2.0 (None): net 24 - 0.25 - 1.0 = 22.75, volume (24 - 0.25) x 2.5 = 59.375, 2 elements counted. A minimum equal to the area counts.
// Ceiling h = 1 + 0.5 x over x = 0 .. 6: h < 1.5 for x < 1: 4 m2; h < 2.5 for x < 3: 12 m2. One limit 1.5 counting 50 %: 24 - 0.5 x 4 = 22. Two
// limits 2.5 (50 %) and 1.5 (100 %): 24 - 0.5 x (12 - 4) - 1.0 x 4 = 16.
// Recesses (depth, area) (0.15, 0.3) (0.05, 0.5) (0.2, 0.05) with minimum depth 0.1 and area 0.2: both required 0.3; either 0.3 + 0.5 + 0.05 = 0.85.
D8_EXTRA_TEST(Sq10ArchZoneCalculatedArea) {
  const std::vector<ArchPt2> ccw = {{0, 0}, {6, 0}, {6, 4}, {0, 4}}, cw = {{0, 0}, {0, 4}, {6, 4}, {6, 0}};
  const std::vector<ZoneElement> els = {{0.25, ZoneEffect::Subtract}, {0.04, ZoneEffect::Subtract}, {1.0, ZoneEffect::ReduceArea}, {2.0, ZoneEffect::None}};
  const ZoneQuantities z = ComputeZone(ccw, 2.5, els, 0.1);
  d8test::Check(Near(z.gross_area, 24.0, 1e-12) && Near(z.net_area, 22.75, 1e-12) && Near(z.volume, 59.375, 1e-12) && z.elements_counted == 2, "zone: gross 24, net 22.75, volume 59.375, two elements counted");
  d8test::Check(Near(ComputeZone(cw, 2.5, els, 0.1).gross_area, 24.0, 1e-12) && Near(ComputeZone(cw, 2.5, els, 0.1).net_area, 22.75, 1e-12), "zone: a clockwise polygon gives the same positive area");
  d8test::Check(Near(PolygonAreaSigned(ccw), 24.0, 1e-12) && Near(PolygonAreaSigned(cw), -24.0, 1e-12) && Near(PolygonArea(cw), 24.0, 1e-12), "polygon: the signed area is positive counter-clockwise, negative clockwise");
  const ZoneQuantities lo = ComputeZone(ccw, 2.5, els, 0.04);
  d8test::Check(Near(lo.net_area, 22.71, 1e-12) && Near(lo.volume, (24.0 - 0.25 - 0.04) * 2.5, 1e-12) && lo.elements_counted == 3, "zone: a minimum of 0.04 equal to the stub's area counts it (inclusive): net 22.71, volume 59.275");
  const ZoneQuantities none = ComputeZone(ccw, 2.5, {}, 0.0);
  d8test::Check(Near(none.net_area, 24.0, 1e-12) && Near(none.volume, 60.0, 1e-12) && none.elements_counted == 0, "zone: no elements, net = gross, volume 60");
  const ZoneQuantities red = ComputeZone(ccw, 3.0, {{1.0, ZoneEffect::ReduceArea}}, 0.0);
  d8test::Check(Near(red.net_area, 23.0, 1e-12) && Near(red.volume, 72.0, 1e-12), "zone: a ReduceArea element lowers the area but not the volume (height 3: 72)");
  const ZoneQuantities sub = ComputeZone(ccw, 3.0, {{1.0, ZoneEffect::Subtract}}, 0.0);
  d8test::Check(Near(sub.net_area, 23.0, 1e-12) && Near(sub.volume, 69.0, 1e-12), "zone: a Subtract element lowers both (23 and 69)");
  d8test::Check(Near(ComputeZone(ccw, 3.0, {{0.0, ZoneEffect::Subtract}, {-1.0, ZoneEffect::Subtract}}, 0.0).net_area, 24.0, 1e-12), "zone: elements with no or negative area are ignored");

  LowCeilingRule one;
  one.limit1 = 1.5; one.pct1 = 0.5;
  const LowCeilingResult l1 = ZoneAreaUnderLowCeilings(ccw, 1.0, 0.5, 0.0, one);
  d8test::Check(Near(l1.full_area, 24.0, 1e-12) && Near(l1.area_below1, 4.0, 1e-12) && l1.area_below2 == 0.0 && Near(l1.counted_area, 22.0, 1e-12), "low ceiling: 4 m2 below 1.5 m counted at 50 %: 22 m2");
  LowCeilingRule two;
  two.limit1 = 2.5; two.pct1 = 0.5; two.two_limits = true; two.limit2 = 1.5; two.pct2 = 1.0;
  const LowCeilingResult l2 = ZoneAreaUnderLowCeilings(ccw, 1.0, 0.5, 0.0, two);
  d8test::Check(Near(l2.area_below1, 12.0, 1e-12) && Near(l2.area_below2, 4.0, 1e-12) && Near(l2.counted_area, 16.0, 1e-12), "low ceiling: two limits 2.5 (50 %) and 1.5 (100 %): 12 and 4 m2 below, 16 m2 counted");
  LowCeilingRule swapped = two;
  swapped.limit1 = 1.5; swapped.pct1 = 1.0; swapped.limit2 = 2.5; swapped.pct2 = 0.5;
  d8test::Check(Near(ZoneAreaUnderLowCeilings(ccw, 1.0, 0.5, 0.0, swapped).counted_area, 16.0, 1e-12), "low ceiling: the two limits may be given in either order");
  // Different shares make the order matter: limits 2.5 (30 %) and 1.5 (90 %): 24 - 0.3 x (12 - 4) - 0.9 x 4 = 18.0 in either order.
  LowCeilingRule o1;
  o1.limit1 = 2.5; o1.pct1 = 0.3; o1.two_limits = true; o1.limit2 = 1.5; o1.pct2 = 0.9;
  LowCeilingRule o2;
  o2.limit1 = 1.5; o2.pct1 = 0.9; o2.two_limits = true; o2.limit2 = 2.5; o2.pct2 = 0.3;
  d8test::Check(Near(ZoneAreaUnderLowCeilings(ccw, 1.0, 0.5, 0.0, o1).counted_area, 18.0, 1e-12) && Near(ZoneAreaUnderLowCeilings(ccw, 1.0, 0.5, 0.0, o2).counted_area, 18.0, 1e-12), "low ceiling: limits 2.5 (30 %) and 1.5 (90 %) count 18.0 m2 whichever limit is written first");
  d8test::Check(Near(ZoneAreaUnderLowCeilings(ccw, 5.0, 0.0, 0.0, one).counted_area, 24.0, 1e-12) && Near(ZoneAreaUnderLowCeilings(ccw, 1.0, 0.0, 0.0, one).counted_area, 12.0, 1e-12), "low ceiling: a flat ceiling at 5 m reduces nothing; one at 1 m below the limit reduces the whole zone to 50 %");
  const std::vector<WallRecess> rec = {{0.15, 0.3}, {0.05, 0.5}, {0.2, 0.05}};
  d8test::Check(Near(RecessAddedArea(rec, 0.1, 0.2, RecessRule::DepthAndArea), 0.3, 1e-12) && Near(RecessAddedArea(rec, 0.1, 0.2, RecessRule::DepthOrArea), 0.85, 1e-12), "recess: deep and large enough adds 0.3; deep or large enough adds 0.85");
  d8test::Check(Near(RecessAddedArea({{0.1, 0.2}}, 0.1, 0.2, RecessRule::DepthAndArea), 0.2, 1e-12) && RecessAddedArea({}, 0.1, 0.2, RecessRule::DepthOrArea) == 0.0, "recess: a depth and area exactly at the minimum count; no recesses add nothing");
  d8test::Check(RecessAddedArea({{0.05, 0.1}}, 0.1, 0.2, RecessRule::DepthOrArea) == 0.0, "recess: shallow and small adds nothing under either rule");
}
}  // namespace
