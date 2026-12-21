// Tests of the pipe sizing criteria and the fabric sheet layout of include/dino8/kernel/sq15_bim_calc.h for the Register rows D8-REVIT-SYS-0098 and
// D8-REVIT-STRUCT-0017. Expected values: the Hazen-Williams head-loss gradient 10.67 Q^1.852 / (C^1.852 d^4.87) and the continuity relation v = 4Q/(pi d^2)
// evaluated with a separate python line (Q = 0.002 m3/s, C = 140), and counting arguments for the sheets (ceil of the lapped coverage) worked out by hand.
#include <cmath>
#include <vector>

#include "dino8/kernel/sq15_bim_calc.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::sq15;

bool Near(double a, double b, double tol = 1e-12) { return std::fabs(a - b) <= tol; }
bool Rel(double a, double b, double rel = 1e-12) { return std::fabs(a - b) <= rel * std::fabs(b); }
std::vector<int> Idx(const PipeSizingResult& r) {
  std::vector<int> v;
  for (const QualifyingSize& q : r.sizes) v.push_back(q.index);
  return v;
}
PipeSizingCriteria C(bool uf, double f, bool uv, double v, double tol = 0.0, double lo = 0.0, double hi = 1e9) {
  PipeSizingCriteria c;
  c.use_friction = uf;
  c.max_friction = f;
  c.use_velocity = uv;
  c.max_velocity = v;
  c.tolerance = tol;
  c.min_diameter = lo;
  c.max_diameter = hi;
  return c;
}

// D8-REVIT-SYS-0098: "Set sizing criteria for a selected pipe by friction and/or velocity with tolerance sliders and size limits, list qualifying sizes and apply one."
// Flow 0.002 m3/s, C = 140, inside diameters 0.020, 0.025, 0.032, 0.040, 0.050, 0.063 (indices 0..5). Friction (m/m): 2.1331764006543277, 0.7195732449087253, 0.21625315630895212,
// 0.0729475468410652, 0.024607014671855294, 0.00798462222896243; velocity (m/s): 6.366197723675813, 4.074366543152521, 2.486795985810865, 1.5915494309189533, 1.0185916357881302,
// 0.6415921112296109. Friction <= 0.1 -> {3,4,5}; velocity <= 1.2 -> {4,5}; both -> {4,5}; friction <= 0.3 alone -> {2,3,4,5} but with velocity <= 1.2 as well {4,5}; friction <= 0.1 and velocity <= 3 -> {3,4,5} (velocity
// alone <= 3 would add 2). Tolerance: friction <= 0.07 -> {4,5}; the slider at 0.05 raises the limit to 0.0735 -> {3,4,5}; at 0.04 the limit 0.0728 still excludes index 3; velocity <= 1.5: slider 0.06 (limit 1.59) excludes
// index 3 (1.5915), 0.07 (1.605) admits it. Size limits (inclusive): 0.032 to 0.050 with no criterion -> {2,3,4}; with friction <= 0.1 -> {3,4}; min above max -> none; no limits and no criterion -> all six. Double the flow
// (0.004): friction <= 0.1 -> {4,5} (index 3 reaches 0.263). Applying: index 4 gives 0.05; index 0 (fails) and 9 (outside) are refused. Refused: negative flow, C <= 0, negative tolerance, a size <= 0, an active limit <= 0.
D8_EXTRA_TEST(Sq15PipeSizingCriteriaListQualifyingSizes) {
  const std::vector<double> sizes = {0.020, 0.025, 0.032, 0.040, 0.050, 0.063};
  const PipeSizingResult f = QualifyingPipeSizes(0.002, 140.0, sizes, C(true, 0.1, false, 0.0));
  d8test::Check(f.ok && Idx(f) == std::vector<int>({3, 4, 5}), "pipe sizing: friction 0.1 m/m qualifies the three largest sizes");
  d8test::Check(f.sizes.size() == 3 && Rel(f.sizes[0].friction, 0.0729475468410652) && Rel(f.sizes[1].friction, 0.024607014671855294) && Rel(f.sizes[2].friction, 0.00798462222896243) && Rel(f.sizes[0].velocity, 1.5915494309189533) && Rel(f.sizes[1].velocity, 1.0185916357881302) && Rel(f.sizes[2].velocity, 0.6415921112296109) && Near(f.sizes[0].diameter, 0.040), "pipe sizing: the listed friction and velocity of each size");
  d8test::Check(Idx(QualifyingPipeSizes(0.002, 140.0, sizes, C(false, 0, true, 1.2))) == std::vector<int>({4, 5}) && Idx(QualifyingPipeSizes(0.002, 140.0, sizes, C(true, 0.3, false, 0))) == std::vector<int>({2, 3, 4, 5}) && Idx(QualifyingPipeSizes(0.002, 140.0, sizes, C(true, 0.3, true, 1.2))) == std::vector<int>({4, 5}), "pipe sizing: velocity alone, friction alone, both together");
  d8test::Check(Idx(QualifyingPipeSizes(0.002, 140.0, sizes, C(true, 0.1, true, 3.0))) == std::vector<int>({3, 4, 5}) && Idx(QualifyingPipeSizes(0.002, 140.0, sizes, C(false, 0, true, 3.0))) == std::vector<int>({2, 3, 4, 5}), "pipe sizing: a criterion that is not active does not filter, an active one does");
  d8test::Check(Idx(QualifyingPipeSizes(0.002, 140.0, sizes, C(true, 0.07, false, 0, 0.0))) == std::vector<int>({4, 5}) && Idx(QualifyingPipeSizes(0.002, 140.0, sizes, C(true, 0.07, false, 0, 0.05))) == std::vector<int>({3, 4, 5}) && Idx(QualifyingPipeSizes(0.002, 140.0, sizes, C(true, 0.07, false, 0, 0.04))) == std::vector<int>({4, 5}), "pipe sizing: the tolerance slider raises the friction limit by its share");
  d8test::Check(Idx(QualifyingPipeSizes(0.002, 140.0, sizes, C(false, 0, true, 1.5, 0.06))) == std::vector<int>({4, 5}) && Idx(QualifyingPipeSizes(0.002, 140.0, sizes, C(false, 0, true, 1.5, 0.07))) == std::vector<int>({3, 4, 5}) && Idx(QualifyingPipeSizes(0.002, 140.0, sizes, C(false, 0, true, 1.5, 0.0))) == std::vector<int>({4, 5}), "pipe sizing: the tolerance slider raises the velocity limit by its share");
  d8test::Check(Idx(QualifyingPipeSizes(0.002, 140.0, sizes, C(false, 0, false, 0, 0.0, 0.032, 0.050))) == std::vector<int>({2, 3, 4}) && Idx(QualifyingPipeSizes(0.002, 140.0, sizes, C(true, 0.1, false, 0, 0.0, 0.032, 0.050))) == std::vector<int>({3, 4}) && QualifyingPipeSizes(0.002, 140.0, sizes, C(false, 0, false, 0, 0.0, 0.05, 0.03)).sizes.empty() && Idx(QualifyingPipeSizes(0.002, 140.0, sizes, C(false, 0, false, 0))) == std::vector<int>({0, 1, 2, 3, 4, 5}), "pipe sizing: size limits are inclusive, no criterion lists every size in the limits");
  d8test::Check(Idx(QualifyingPipeSizes(0.004, 140.0, sizes, C(true, 0.1, false, 0))) == std::vector<int>({4, 5}) && Rel(QualifyingPipeSizes(0.004, 140.0, sizes, C(true, 0.1, false, 0)).sizes[0].friction, 0.024607014671855294 * std::pow(2.0, 1.852), 1e-12), "pipe sizing: doubling the flow raises the friction by 2^1.852 and drops a size");
  d8test::Check(Idx(QualifyingPipeSizes(0.002, 140.0, sizes, C(false, 0, true, f.sizes[0].velocity))) == std::vector<int>({3, 4, 5}) && Idx(QualifyingPipeSizes(0.002, 140.0, sizes, C(true, f.sizes[0].friction, false, 0))) == std::vector<int>({3, 4, 5}) && Idx(QualifyingPipeSizes(0.002, 140.0, sizes, C(true, f.sizes[0].friction * 0.999999, false, 0))) == std::vector<int>({4, 5}), "pipe sizing: a size exactly at a limit qualifies, a hair over does not");
  double d = 0;
  d8test::Check(ApplyPipeSize(f, 4, d) && Near(d, 0.05) && ApplyPipeSize(f, 3, d) && Near(d, 0.04) && !ApplyPipeSize(f, 0, d) && !ApplyPipeSize(f, 9, d) && !ApplyPipeSize(f, -1, d) && Near(d, 0.04), "pipe sizing: only a qualifying size can be applied");
  d8test::Check(!ApplyPipeSize(QualifyingPipeSizes(-1.0, 140.0, sizes, C(false, 0, false, 0)), 0, d), "pipe sizing: nothing is applied from a refused list");
  d8test::Check(QualifyingPipeSizes(-0.1, 140.0, sizes, C(true, 0.1, false, 0)).error == "flow, roughness coefficient and tolerance must not be negative or zero" && QualifyingPipeSizes(0.002, 140.0, {0.02, 0.0}, C(true, 0.1, false, 0)).error == "every size must be positive" && QualifyingPipeSizes(0.002, 140.0, sizes, C(true, 0.0, false, 0)).error == "an active limit must be positive" && QualifyingPipeSizes(0.002, 140.0, sizes, C(false, 0, true, 0.0)).error == "an active limit must be positive" && QualifyingPipeSizes(0.002, 140.0, sizes, C(false, 0, false, 0.0)).ok, "pipe sizing: a refusal says why, a limit that is not active may be 0");
  d8test::Check(!QualifyingPipeSizes(-0.1, 140.0, sizes, C(true, 0.1, false, 0)).ok && !QualifyingPipeSizes(0.002, 0.0, sizes, C(true, 0.1, false, 0)).ok && !QualifyingPipeSizes(0.002, 140.0, sizes, C(true, 0.1, false, 0, -0.1)).ok && !QualifyingPipeSizes(0.002, 140.0, {0.02, 0.0}, C(true, 0.1, false, 0)).ok && !QualifyingPipeSizes(0.002, 140.0, sizes, C(true, 0.0, false, 0)).ok && !QualifyingPipeSizes(0.002, 140.0, sizes, C(false, 0, true, -1.0)).ok && QualifyingPipeSizes(0.0, 140.0, sizes, C(true, 0.1, false, 0)).sizes.size() == 6 && QualifyingPipeSizes(0.002, 140.0, {}, C(true, 0.1, false, 0)).sizes.empty(), "pipe sizing: bad flow, coefficient, tolerance, sizes and limits are refused; zero flow fits every size");
}

// D8-REVIT-STRUCT-0017: "Place fabric sheets with sheet size, wire spacing and overlap rules."
// Region 7 x 14, sheet 2.4 x 6.0, laps 0.2 across and 0.3 along (pitches 2.2 and 5.7): across (7 - 2.4)/2.2 = 2.09 -> 3 more -> 4 sheets reaching 2.4 + 3 x 2.2 = 9.0; along (14 - 6)/5.7 = 1.40 -> 2 more -> 3 sheets reaching 6 + 2 x 5.7 = 17.4;
// 12 sheets, sheet area 12 x 14.4 = 172.8, waste 172.8 - 98 = 74.8; origins (0,0), (2.2,0), (4.4,0), (6.6,0), (0,5.7), ... (6.6, 11.4). Wires: spacing 0.15 across a 2.4 sheet -> 16 intervals -> 17 wires; 0.2 along 6.0 -> 30 -> 31 wires; wire length per
// sheet 17 x 6 + 31 x 2.4 = 176.4. An exact fit counts no extra sheet (width 6.8: 2.4 + 2 x 2.2 = 6.8 -> 3 sheets); a region no wider than the sheet needs one sheet (2.4), 2.5 needs two; without laps 4.8 -> 2 sheets, 4.81 -> 3. A lap of
// 0 gives pitch = sheet size. Refused: a lap that is negative or not smaller than the sheet, zero spacing, a non-positive sheet or area.
D8_EXTRA_TEST(Sq15FabricSheetsCoverTheRegionWithLaps) {
  FabricSpec sp;
  sp.sheet_width = 2.4;
  sp.sheet_length = 6.0;
  sp.lap_across = 0.2;
  sp.lap_along = 0.3;
  sp.wire_spacing_across = 0.15;
  sp.wire_spacing_along = 0.2;
  const FabricLayout l = PlaceFabric(7.0, 14.0, sp);
  d8test::Check(l.ok && l.sheets_across == 4 && l.sheets_along == 3 && l.total == 12 && Near(l.covered_width, 9.0) && Near(l.covered_length, 17.4), "fabric: 4 x 3 sheets reaching 9.0 x 17.4");
  d8test::Check(Near(l.sheet_area_total, 172.8, 1e-10) && Near(l.waste_area, 74.8, 1e-10), "fabric: sheet area 172.8, waste 74.8");
  d8test::Check(l.origins.size() == 12 && Near(l.origins[0].first, 0) && Near(l.origins[0].second, 0) && Near(l.origins[1].first, 2.2) && Near(l.origins[3].first, 6.6) && Near(l.origins[4].first, 0) && Near(l.origins[4].second, 5.7) && Near(l.origins[11].first, 6.6) && Near(l.origins[11].second, 11.4), "fabric: sheet origins step by size minus lap, across first");
  d8test::Check(l.wires_across_per_sheet == 17 && l.wires_along_per_sheet == 31 && Near(l.wire_length_per_sheet, 176.4, 1e-10), "fabric: 17 and 31 wires per sheet, 176.4 m of wire");
  d8test::Check(PlaceFabric(6.8, 14.0, sp).sheets_across == 3 && PlaceFabric(6.9, 14.0, sp).sheets_across == 4 && PlaceFabric(2.4, 6.0, sp).total == 1 && PlaceFabric(2.5, 6.0, sp).sheets_across == 2 && PlaceFabric(2.4, 6.1, sp).sheets_along == 2 && PlaceFabric(7.0, 11.7, sp).sheets_along == 2 && PlaceFabric(7.0, 11.8, sp).sheets_along == 3, "fabric: exact fits add no sheet, a little more adds one");
  d8test::Check(PlaceFabric(6.80000000264, 14.0, sp).sheets_across == 3 && PlaceFabric(6.80000011, 14.0, sp).sheets_across == 4 && PlaceFabric(6.8, 14.0, sp).sheets_across == 3, "fabric: a coverage within 1e-9 (relative) of a whole number of sheets is that number, one beyond it needs another sheet");
  FabricSpec nolap = sp;
  nolap.lap_across = 0;
  nolap.lap_along = 0;
  d8test::Check(PlaceFabric(4.8, 6.0, nolap).sheets_across == 2 && PlaceFabric(4.81, 6.0, nolap).sheets_across == 3 && Near(PlaceFabric(4.8, 12.0, nolap).origins[1].first, 2.4) && Near(PlaceFabric(4.8, 12.0, nolap).origins[2].second, 6.0) && PlaceFabric(4.8, 12.0, nolap).total == 4, "fabric: without laps the sheets are placed edge to edge");
  FabricSpec w = sp;
  w.wire_spacing_across = 0.25;
  w.wire_spacing_along = 1.0;
  d8test::Check(PlaceFabric(7.0, 14.0, w).wires_across_per_sheet == 10 && PlaceFabric(7.0, 14.0, w).wires_along_per_sheet == 7 && Near(PlaceFabric(7.0, 14.0, w).wire_length_per_sheet, 10 * 6.0 + 7 * 2.4, 1e-10), "fabric: wires at 0, s, 2s ... inside the sheet");
  FabricSpec bad = sp;
  bad.lap_across = 2.4;
  FabricSpec neg = sp;
  neg.lap_along = -0.1;
  FabricSpec zs = sp;
  zs.wire_spacing_along = 0.0;
  FabricSpec zw = sp;
  zw.sheet_width = 0.0;
  d8test::Check(PlaceFabric(0, 14, sp).error == "the area must be positive" && PlaceFabric(7, 14, zw).error == "sheet size and wire spacing must be positive" && PlaceFabric(7, 14, zs).error == "sheet size and wire spacing must be positive" && PlaceFabric(7, 14, bad).error == "a lap must be at least 0 and smaller than the sheet" && PlaceFabric(7, 14, neg).error == "a lap must be at least 0 and smaller than the sheet", "fabric: a refusal says why");
  d8test::Check(!PlaceFabric(7, 14, bad).ok && !PlaceFabric(7, 14, neg).ok && !PlaceFabric(7, 14, zs).ok && !PlaceFabric(7, 14, zw).ok && !PlaceFabric(0, 14, sp).ok && !PlaceFabric(7, -1, sp).ok && PlaceFabric(7, 14, sp).ok, "fabric: a bad lap, spacing, sheet or area is refused");
}

}  // namespace
