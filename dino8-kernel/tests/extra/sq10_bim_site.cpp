// Tests of include/dino8/kernel/bim10_site.h: noise against day and night limits, area share per daylight class with its CSV table, cut and
// fill with slope limits, and the survey point with the IFC map conversion (Register rows D8-FORMA-ANALYSIS-0021, D8-FORMA-REQ-0005,
// D8-FORMA-REQ-0013, D8-ARCHICAD-ANALYSIS-0029). Every expected value is derived by hand in the comment above its test (fixed fixtures with
// sums worked out on paper, plane geometry, RFC 4180 for the CSV, the IFC4 IfcMapConversion equations); none comes from running the code.
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/bim10_site.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::bim10;

bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

// D8-FORMA-ANALYSIS-0021 (narrowed): facade noise levels (day and night) are compared with a day limit and a night limit; a level is over only
// when strictly greater than its limit; the colour class of a level is ceil(excess / 5 dB) capped at 4 (0 when within); a facade has the larger of
// its two classes; the facades above a limit are listed with the largest excess first (equal excess by id) and the share of the facade area above
// a limit is reported.
// Limits day 55 / night 45. Facades (area, day, night):
//   F1 10 m2, 55, 45 -> within (equal to the limit), class 0
//   F2 20 m2, 58.5, 40 -> over by day 3.5, class 1
//   F3 30 m2, 50, 52 -> over by night 7, class ceil(1.4) = 2
//   F4 40 m2, 71, 66 -> over both: day 16 (class min(4, ceil(3.2) = 4)), night 21 (class 4)
//   F5 100 m2, 54.5, 44.5 -> within
//   A9 0 m2, 55, 52 -> over by night 7 (a tie with F3, listed first by id), no area
// Listing: F4 (21), A9 (7), F3 (7), F2 (3.5). Area above 20 + 30 + 40 + 0 = 90 of 200 -> 0.45.
D8_EXTRA_TEST(Sq10BimNoiseAgainstDayAndNightLimits) {
  const std::vector<FacadeNoise> fx = {{"F1", 10, 55, 45}, {"F2", 20, 58.5, 40}, {"F3", 30, 50, 52}, {"F4", 40, 71, 66}, {"F5", 100, 54.5, 44.5}, {"A9", 0, 55, 52}};
  const NoiseReport r = CheckNoise(fx, NoiseLimit{55.0, 45.0});
  d8test::Check(r.facades.size() == 6 && r.invalid.empty(), "noise: six valid facades in input order");
  d8test::Check(r.facades[0].id == "F1" && r.facades[1].id == "F2" && r.facades[2].id == "F3" && r.facades[3].id == "F4" && r.facades[4].id == "F5" && r.facades[5].id == "A9", "noise: every result carries the id of its facade");
  d8test::Check(r.facades[0].status == NoiseStatus::Within && r.facades[0].excessDay == 0.0 && r.facades[0].excessNight == 0.0 && r.facades[0].colourClass == 0, "noise: a level equal to the limit is within");
  d8test::Check(r.facades[1].status == NoiseStatus::OverDay && Near(r.facades[1].excessDay, 3.5, 1e-12) && r.facades[1].excessNight == 0.0 && r.facades[1].colourClass == 1, "noise: F2 is over by day, 3.5 dB, class 1");
  d8test::Check(r.facades[2].status == NoiseStatus::OverNight && r.facades[2].excessDay == 0.0 && Near(r.facades[2].excessNight, 7.0, 1e-12) && r.facades[2].colourClass == 2, "noise: F3 is over by night, 7 dB, class 2");
  d8test::Check(r.facades[3].status == NoiseStatus::OverBoth && Near(r.facades[3].excessDay, 16.0, 1e-12) && Near(r.facades[3].excessNight, 21.0, 1e-12) && r.facades[3].colourClass == 4, "noise: F4 is over day and night, 16 and 21 dB, class 4");
  d8test::Check(r.facades[4].status == NoiseStatus::Within && r.facades[4].colourClass == 0 && r.facades[5].status == NoiseStatus::OverNight, "noise: F5 just under both limits is within, A9 is over by night");
  d8test::Check(r.above.size() == 4 && r.above[0] == "F4" && r.above[1] == "A9" && r.above[2] == "F3" && r.above[3] == "F2", "noise: facades above a limit, largest excess first, the tie at 7 dB by id");
  d8test::Check(Near(r.areaShareAbove, 0.45, 1e-12), "noise: the share of facade area above a limit is 90 / 200");
  // Colour class boundaries (limit 55): 55 -> 0, 54.9 -> 0, 55.1 -> 1, 60 -> 1 (5 dB over, inclusive), 60.5 -> 2, 65 -> 2, 70 -> 3, 70.5 -> 4, 100 -> 4.
  d8test::Check(NoiseColourClass(55.0, 55.0) == 0 && NoiseColourClass(54.9, 55.0) == 0 && NoiseColourClass(55.1, 55.0) == 1 && NoiseColourClass(60.0, 55.0) == 1 && NoiseColourClass(60.5, 55.0) == 2, "noise colour: 0 up to the limit, 1 up to 5 dB over inclusive, 2 above");
  d8test::Check(NoiseColourClass(65.0, 55.0) == 2 && NoiseColourClass(65.5, 55.0) == 3 && NoiseColourClass(70.0, 55.0) == 3 && NoiseColourClass(70.5, 55.0) == 4 && NoiseColourClass(100.0, 55.0) == 4, "noise colour: 3 for 10 to 15 dB over, 4 beyond, capped");
  d8test::Check(NoiseColourClass(40.0, 45.0) == 0 && NoiseColourClass(46.0, 45.0) == 1, "noise colour: the limit of the night is a separate number");
  // The limits are inputs: day 60 / night 50 turns F2 (58.5 / 40) and F3 (50 / 52 -> night over by 2) as follows.
  const NoiseReport h = CheckNoise(fx, NoiseLimit{60.0, 50.0});
  d8test::Check(h.facades[1].status == NoiseStatus::Within && h.facades[2].status == NoiseStatus::OverNight && Near(h.facades[2].excessNight, 2.0, 1e-12) && h.facades[2].colourClass == 1, "noise: raising the limits to 60 / 50 clears F2 and leaves F3 2 dB over");
  d8test::Check(h.above.size() == 3 && h.above[0] == "F4" && h.above[1] == "A9" && h.above[2] == "F3" && Near(h.areaShareAbove, 70.0 / 200.0, 1e-12), "noise: with the higher limits F4 (day 11, night 16), then the 2 dB tie A9 before F3 remain, 70 / 200 of the area");
  // Day only and night only differ: a facade at 50 / 50 with limits 55 / 45 is over by night only, not by day.
  const NoiseReport s = CheckNoise({{"S", 5, 50, 50}}, NoiseLimit{55.0, 45.0});
  d8test::Check(s.facades[0].status == NoiseStatus::OverNight && s.facades[0].colourClass == 1 && s.facades[0].excessDay == 0.0 && Near(s.facades[0].excessNight, 5.0, 1e-12), "noise: 50 / 50 against 55 / 45 is over by night only, 5 dB over: class 1");
  // Invalid input is set aside and does not count.
  const NoiseReport bad = CheckNoise({{"N", 10, std::nan(""), 40}, {"M", -1, 50, 40}, {"G", 10, 60, 40}}, NoiseLimit{55.0, 45.0});
  d8test::Check(bad.invalid.size() == 2 && bad.invalid[0] == "N" && bad.invalid[1] == "M" && bad.facades.size() == 1 && bad.above.size() == 1 && Near(bad.areaShareAbove, 1.0, 1e-12), "noise: a level that is not a number or a negative area is listed as invalid and left out of the share");
  const NoiseReport tiny = CheckNoise({{"T1", 0.25, 60, 40}, {"T2", 0.25, 50, 40}}, NoiseLimit{55.0, 45.0});
  d8test::Check(Near(tiny.areaShareAbove, 0.5, 1e-12), "noise: the share is area over area also for facades of a quarter square metre (0.25 of 0.5)");
  const NoiseReport none = CheckNoise({}, NoiseLimit{55.0, 45.0});
  d8test::Check(none.facades.empty() && none.above.empty() && none.areaShareAbove == 0.0, "noise: no facades, no share");
}

// D8-FORMA-REQ-0005 (narrowed): the area share per daylight class: cells (value, area) fall into the last class whose lower bound is <= the value
// (a value under the first bound goes to the first class), each class has a count, an area and a share in percent of the total area, the shares
// sum to 100, cells with a value that is not a number or a negative area are ignored, and the table is CSV in the RFC 4180 form (CRLF lines, a
// field with a comma or quote quoted, quotes doubled).
// Classes "<2" from 0, "2 to 5, mid" from 2, "5-10" from 5, ">=10" from 10. Cells (value, area): (0.5, 10) (1.99, 10) (-1, 5) -> class 1: 3 cells,
// 25 m2; (2.0, 20) (4.99, 5) -> class 2: 2 cells, 25 m2 (2.0 is on the bound, included); (5.0, 15) (9.9, 10) -> class 3: 2, 25 m2; (10, 20) (35, 10)
// -> class 4: 2, 30 m2; ignored: NaN value, area -1. Total 105 m2: shares 25/105 = 23.80952381 %, 23.80952381 %, 23.80952381 %, 30/105 = 28.57142857 %.
D8_EXTRA_TEST(Sq10BimDaylightClassShareTable) {
  const std::vector<DaylightClassDef> defs = {{"<2", 0.0}, {"2 to 5, mid", 2.0}, {"5-10", 5.0}, {">=10", 10.0}};
  const std::vector<DaylightCell> cells = {{0.5, 10}, {1.99, 10}, {2.0, 20}, {4.99, 5}, {5.0, 15}, {9.9, 10}, {10.0, 20}, {35.0, 10}, {-1.0, 5}, {std::nan(""), 7}, {3.0, -1.0}};
  const std::vector<DaylightClassRow> r = DaylightClassShares(cells, defs);
  d8test::Check(r.size() == 4 && r[0].name == "<2" && r[3].name == ">=10", "daylight: one row per class in the given order");
  d8test::Check(r[0].count == 3 && Near(r[0].area, 25.0, 1e-12) && r[1].count == 2 && Near(r[1].area, 25.0, 1e-12) && r[2].count == 2 && Near(r[2].area, 25.0, 1e-12) && r[3].count == 2 && Near(r[3].area, 30.0, 1e-12), "daylight: counts 3 / 2 / 2 / 2 and areas 25 / 25 / 25 / 30 m2 (value 2.0 is in the second class, -1 is clamped to the first)");
  d8test::Check(Near(r[0].sharePercent, 25.0 / 105.0 * 100.0, 1e-9) && Near(r[0].sharePercent, 23.80952381, 1e-8) && Near(r[3].sharePercent, 28.57142857, 1e-8), "daylight: shares 23.8095 %, 23.8095 %, 23.8095 %, 28.5714 %");
  d8test::Check(Near(r[0].sharePercent + r[1].sharePercent + r[2].sharePercent + r[3].sharePercent, 100.0, 1e-9), "daylight: the shares add up to 100 %");
  const std::string csv = DaylightTableCsv(r);
  d8test::Check(csv == "class,count,area_m2,share_percent\r\n<2,3,25,23.80952381\r\n\"2 to 5, mid\",2,25,23.80952381\r\n5-10,2,25,23.80952381\r\n>=10,2,30,28.57142857\r\n", "daylight table: RFC 4180 CSV with the header, CRLF line ends and the name with a comma quoted");
  d8test::Check(CsvField("plain") == "plain" && CsvField("a,b") == "\"a,b\"" && CsvField("say \"hi\"") == "\"say \"\"hi\"\"\"" && CsvField("two\nlines") == "\"two\nlines\"" && CsvField("") == "", "csv fields: quoted when they hold a comma, a quote or a line break, quotes doubled");
  d8test::Check(CsvNumber(0.0) == "0" && CsvNumber(12.5) == "12.5" && CsvNumber(100.0) == "100", "csv numbers: shortest form without trailing zeros");
  const std::vector<DaylightClassRow> one = DaylightClassShares({{3.0, 4.0}, {7.0, 4.0}}, {{"all", 0.0}});
  d8test::Check(one.size() == 1 && one[0].count == 2 && Near(one[0].sharePercent, 100.0, 1e-12), "daylight: a single class holds everything, 100 %");
  const std::vector<DaylightClassRow> z = DaylightClassShares({{3.0, 0.0}}, defs);
  d8test::Check(z.size() == 4 && z[1].count == 1 && z[0].sharePercent == 0.0 && z[1].sharePercent == 0.0, "daylight: cells with no area count but have no share");
  d8test::Check(DaylightClassShares(cells, {}).empty() && DaylightClassShares({}, defs).size() == 4 && DaylightClassShares({}, defs)[0].count == 0, "daylight: no classes, no rows; no cells, zero rows");
}

// D8-FORMA-REQ-0013 (narrowed to the two clauses tested): cut and fill volumes between a separate existing and proposed ground (heights at the centres
// of square cells), and the slope limit on the proposed ground (neighbouring cells across an edge: |dz| / cell, violation when strictly above).
// Plane oracles: existing flat at 10 m, 4 x 3 cells of 2 m (cell area 4); the proposed ground tilts 0.5 per cell column about the middle: heights
// 9.25, 9.75, 10.25, 10.75 in every row: cut (0.75 + 0.25) x 4 per row x 3 rows = 12, fill 12, net 0. A uniform rise of 0.3 over 12 cells of 4 m2 is
// 14.4 m3 of fill; a drop of 0.3 is 14.4 m3 of cut. 2 x 2 cells of 1 m: existing 1, 2, 3, 5 against a platform at 2.5: differences +1.5, +0.5, -0.5,
// -2.5: fill 2.0, cut 3.0, net -1.0.
// Slope: 3 x 2 cells of 2 m, row 0 heights 0, 1, 3 and row 1 heights 0, 0.5, 3.5: east steps 0.5, 1.0 / 0.25, 1.5; north steps 0, 0.25, 0.25.
D8_EXTRA_TEST(Sq10BimCutFillAndSlopeLimit) {
  GroundGrid ex, pr;
  ex.nx = pr.nx = 4; ex.ny = pr.ny = 3; ex.cell = pr.cell = 2.0;
  ex.z.assign(12, 10.0);
  for (int j = 0; j < 3; ++j)
    for (int i = 0; i < 4; ++i) pr.z.push_back(10.0 + 0.5 * (i - 1.5));
  const CutFill tilt = CutAndFill(ex, pr);
  d8test::Check(tilt.ok && Near(tilt.cut, 12.0, 1e-12) && Near(tilt.fill, 12.0, 1e-12) && Near(tilt.net, 0.0, 1e-12), "cut and fill: a plane tilted about the middle cuts 12 m3 and fills 12 m3, net 0");
  GroundGrid up = pr;
  up.z.assign(12, 10.3);
  const CutFill rise = CutAndFill(ex, up);
  d8test::Check(rise.ok && Near(rise.fill, 14.4, 1e-9) && rise.cut == 0.0 && Near(rise.net, 14.4, 1e-9), "cut and fill: raising the whole ground by 0.3 m fills 14.4 m3");
  up.z.assign(12, 9.7);
  const CutFill drop = CutAndFill(ex, up);
  d8test::Check(drop.ok && Near(drop.cut, 14.4, 1e-9) && drop.fill == 0.0 && Near(drop.net, -14.4, 1e-9), "cut and fill: lowering it by 0.3 m cuts 14.4 m3, net negative");
  d8test::Check(CutAndFill(ex, ex).ok && CutAndFill(ex, ex).cut == 0.0 && CutAndFill(ex, ex).fill == 0.0, "cut and fill: identical surfaces move nothing");
  GroundGrid e2, p2;
  e2.nx = p2.nx = 2; e2.ny = p2.ny = 2; e2.cell = p2.cell = 1.0;
  e2.z = {1, 2, 3, 5};
  p2.z.assign(4, 2.5);
  const CutFill plat = CutAndFill(e2, p2);
  d8test::Check(plat.ok && Near(plat.fill, 2.0, 1e-12) && Near(plat.cut, 3.0, 1e-12) && Near(plat.net, -1.0, 1e-12), "cut and fill: a platform at 2.5 over ground 1, 2, 3, 5 fills 2 and cuts 3 m3");
  GroundGrid big = e2;
  big.cell = 3.0;
  big.z = {1, 2, 3, 5};
  GroundGrid bigp = big;
  bigp.z.assign(4, 2.5);
  d8test::Check(Near(CutAndFill(big, bigp).fill, 18.0, 1e-9) && Near(CutAndFill(big, bigp).cut, 27.0, 1e-9), "cut and fill: cells of 3 m have 9 m2: fill 18, cut 27");
  GroundGrid wrong = ex;
  wrong.nx = 3;
  GroundGrid shortz = pr;
  shortz.z.pop_back();
  GroundGrid cell = pr;
  cell.cell = 1.0;
  GroundGrid zero = ex, zerop = pr;
  zero.cell = zerop.cell = 0.0;
  d8test::Check(!CutAndFill(ex, wrong).ok && !CutAndFill(ex, shortz).ok && !CutAndFill(ex, cell).ok && !CutAndFill(zero, zerop).ok && !CutAndFill(GroundGrid(), GroundGrid()).ok, "cut and fill refused: different grids, a short height list, different cell sizes, no cell size, an empty grid");

  GroundGrid g;
  g.nx = 3; g.ny = 2; g.cell = 2.0;
  g.z = {0, 1, 3, 0, 0.5, 3.5};
  const std::vector<SlopeViolation> v5 = SlopeViolations(g, 0.5);
  d8test::Check(v5.size() == 2 && v5[0].i0 == 1 && v5[0].j0 == 0 && v5[0].i1 == 2 && v5[0].j1 == 0 && Near(v5[0].slope, 1.0, 1e-12) && v5[1].i0 == 1 && v5[1].j0 == 1 && v5[1].i1 == 2 && v5[1].j1 == 1 && Near(v5[1].slope, 1.5, 1e-12), "slope limit 0.5: two steps exceed it (1.0 and 1.5), the step of exactly 0.5 does not");
  const std::vector<SlopeViolation> v1 = SlopeViolations(g, 1.0);
  d8test::Check(v1.size() == 1 && Near(v1[0].slope, 1.5, 1e-12), "slope limit 1.0: only the 1.5 step exceeds it, the step of exactly 1.0 does not");
  d8test::Check(SlopeViolations(g, 2.0).empty(), "slope limit 2.0: nothing exceeds it");
  const std::vector<SlopeViolation> v2 = SlopeViolations(g, 0.2);
  d8test::Check(v2.size() == 6 && v2[0].i0 == 0 && v2[0].j0 == 0 && v2[0].i1 == 1 && v2[0].j1 == 0 && v2[2].i0 == 1 && v2[2].j0 == 0 && v2[2].i1 == 1 && v2[2].j1 == 1 && Near(v2[2].slope, 0.25, 1e-12) && v2[3].i0 == 2 && v2[3].j1 == 1 && v2[5].i0 == 1 && v2[5].j0 == 1, "slope limit 0.2: six pairs, row by row, east before north");
  d8test::Check(SlopeViolations(g, 0.25).size() == 3 && SlopeViolations(g, 0.25)[0].i0 == 0 && SlopeViolations(g, 0.25)[0].i1 == 1 && SlopeViolations(g, 0.25)[0].j0 == 0 && SlopeViolations(g, 0.25)[1].i0 == 1 && SlopeViolations(g, 0.25)[2].j0 == 1, "slope limit 0.25: the steps of exactly 0.25 (north and east) are not violations, the steps 0.5, 1.0 and 1.5 are");
  GroundGrid row1;
  row1.nx = 3; row1.ny = 1; row1.cell = 2.0; row1.z = {0, 1, 3};
  GroundGrid col1;
  col1.nx = 1; col1.ny = 3; col1.cell = 2.0; col1.z = {0, 1, 3};
  const std::vector<SlopeViolation> vr = SlopeViolations(row1, 0.75), vc = SlopeViolations(col1, 0.75);
  d8test::Check(vr.size() == 1 && vr[0].i0 == 1 && vr[0].i1 == 2 && vr[0].j0 == 0 && vr[0].j1 == 0 && Near(vr[0].slope, 1.0, 1e-12), "slope: a grid of one row has its east steps: 1.0 exceeds 0.75, 0.5 does not");
  d8test::Check(vc.size() == 1 && vc[0].j0 == 1 && vc[0].j1 == 2 && vc[0].i0 == 0 && vc[0].i1 == 0 && Near(vc[0].slope, 1.0, 1e-12), "slope: a grid of one column has its north steps: 1.0 exceeds 0.75, 0.5 does not");
  GroundGrid g2 = g;
  g2.cell = 4.0;
  d8test::Check(SlopeViolations(g2, 0.5).size() == 1 && Near(SlopeViolations(g2, 0.5)[0].slope, 0.75, 1e-12), "slope: the slope is the height step over the cell size, 3.0 / 4 = 0.75");
  GroundGrid bad = g;
  bad.z.pop_back();
  d8test::Check(SlopeViolations(bad, 0.0).empty() && SlopeViolations(GroundGrid(), 0.0).empty(), "slope: a malformed grid has no pairs");
}

// D8-ARCHICAD-ANALYSIS-0029 (narrowed): the survey point maps project coordinates to map coordinates (easting, northing, elevation, with the project
// axes turned counter-clockwise by the north angle), maps back, gives coordinates relative to the survey point in map directions, and exports the
// IFC4 IfcMapConversion (eastings, northings, orthogonal height of the project origin and the x axis as abscissa, ordinate).
// Survey point at the project origin, E 500000, N 4000000, H 100: (10, 20, 5) at 0 degrees -> (500010, 4000020, 105). At 90 degrees the project x
// axis points north: (10, 0) -> (E, N + 10), (0, 10) -> (E - 10, N). At 30 degrees (10, 0) -> (E + 10 cos 30, N + 10 sin 30) = (+8.660254, +5).
// Survey point at project (100, 50, 2): that point is the survey point; (110, 50, 3) at 0 degrees -> (E + 10, N, H + 1). Moving the survey point
// from the origin to (10, 5) changes the coordinates shown for P (30, 40) from (30, 40) to (20, 35); turned 90 degrees P (30, 40) is (-40, 30) from it.
// IFC: map = (eastings, northings) + [a -b; b a] (x, y) with (a, b) = (cos, sin) of the angle; for the survey point at (100, 50) at 90 degrees the
// origin maps to E + 50, N - 100.
D8_EXTRA_TEST(Sq10BimSurveyPointMapsProjectToMapCoordinates) {
  SurveyPoint s;
  s.easting = 500000; s.northing = 4000000; s.elevation = 100;
  const P3 a = ProjectToMap(s, {10, 20, 5});
  d8test::Check(Near(a.x, 500010, 1e-9) && Near(a.y, 4000020, 1e-9) && Near(a.z, 105, 1e-9), "survey point: at 0 degrees (10, 20, 5) is (500010, 4000020, 105)");
  s.northAngleDeg = 90.0;
  const P3 b = ProjectToMap(s, {10, 0, 0}), c = ProjectToMap(s, {0, 10, 0});
  d8test::Check(Near(b.x, 500000, 1e-9) && Near(b.y, 4000010, 1e-9) && Near(c.x, 499990, 1e-9) && Near(c.y, 4000000, 1e-9), "survey point: at 90 degrees the project x axis points north and the y axis west");
  s.northAngleDeg = 30.0;
  const P3 d = ProjectToMap(s, {10, 0, 0});
  d8test::Check(Near(d.x, 500000 + 8.660254037844386, 1e-9) && Near(d.y, 4000005.0, 1e-9) && Near(d.z, 100.0, 1e-9), "survey point: at 30 degrees (10, 0) is 8.6603 east and 5 north");
  s.northAngleDeg = -90.0;
  const P3 e = ProjectToMap(s, {10, 0, 0});
  d8test::Check(Near(e.x, 500000, 1e-9) && Near(e.y, 3999990, 1e-9), "survey point: at -90 degrees the project x axis points south");

  SurveyPoint o;
  o.px = 100; o.py = 50; o.pz = 2; o.easting = 1000; o.northing = 2000; o.elevation = 30;
  const P3 at = ProjectToMap(o, {100, 50, 2}), nx = ProjectToMap(o, {110, 50, 3});
  d8test::Check(Near(at.x, 1000, 1e-9) && Near(at.y, 2000, 1e-9) && Near(at.z, 30, 1e-9) && Near(nx.x, 1010, 1e-9) && Near(nx.y, 2000, 1e-9) && Near(nx.z, 31, 1e-9), "survey point: the point at the survey point's project position has its map coordinates, a step of (10, 0, 1) moves (10, 0, 1)");
  bool rt = true;
  for (double ang : {-37.0, 0.0, 90.0, 180.0, 213.5}) {
    o.northAngleDeg = ang;
    for (P3 p : {P3{0, 0, 0}, P3{12.5, -7.25, 3}, P3{-300, 40, -1}}) {
      const P3 m = ProjectToMap(o, p), back = MapToProject(o, m);
      rt = rt && Near(back.x, p.x, 1e-9) && Near(back.y, p.y, 1e-9) && Near(back.z, p.z, 1e-9);
    }
  }
  d8test::Check(rt, "survey point: map to project undoes project to map at five north angles");
  o.northAngleDeg = 90.0;
  const P3 mp = MapToProject(o, {1000, 2010, 30});
  d8test::Check(Near(mp.x, 110, 1e-9) && Near(mp.y, 50, 1e-9) && Near(mp.z, 2, 1e-9), "survey point: at 90 degrees 10 m north of it in the map is 10 m along the project x axis");

  SurveyPoint m0;
  d8test::Check(Near(RelativeToSurveyPoint(m0, {30, 40, 0}).x, 30, 1e-12) && Near(RelativeToSurveyPoint(m0, {30, 40, 0}).y, 40, 1e-12), "relative: P (30, 40) from a survey point at the origin is (30, 40)");
  m0.px = 10; m0.py = 5;
  const P3 moved = RelativeToSurveyPoint(m0, {30, 40, 0});
  d8test::Check(Near(moved.x, 20, 1e-12) && Near(moved.y, 35, 1e-12), "relative: after moving the survey point by (10, 5) the shown coordinates change by (-10, -5)");
  SurveyPoint r90;
  r90.northAngleDeg = 90.0;
  const P3 rot = RelativeToSurveyPoint(r90, {30, 40, 0});
  d8test::Check(Near(rot.x, -40, 1e-9) && Near(rot.y, 30, 1e-9), "relative: turned 90 degrees, P (30, 40) is (-40, 30) from the survey point");
  r90.easting = 777; r90.northing = 888; r90.elevation = 99;
  d8test::Check(Near(RelativeToSurveyPoint(r90, {30, 40, 0}).y, 30, 1e-9) && Near(RelativeToSurveyPoint(r90, {30, 40, 0}).x, -40, 1e-9) && Near(RelativeToSurveyPoint(r90, {30, 40, 7}).z, 7, 1e-12), "relative: the map coordinates of the survey point itself do not change the relative values, heights are relative too");

  SurveyPoint f;
  f.px = 100; f.py = 50; f.pz = 2; f.easting = 1000; f.northing = 2000; f.elevation = 30; f.northAngleDeg = 90.0;
  const IfcMapConversion ifc = ToIfcMapConversion(f);
  d8test::Check(Near(ifc.eastings, 1050, 1e-9) && Near(ifc.northings, 1900, 1e-9) && Near(ifc.orthogonalHeight, 28, 1e-9) && Near(ifc.xAxisAbscissa, 0.0, 1e-12) && Near(ifc.xAxisOrdinate, 1.0, 1e-12) && ifc.scale == 1.0, "IFC map conversion: origin at (1050, 1900, 28), x axis (0, 1), scale 1");
  bool consistent = true;
  for (double ang : {0.0, 30.0, -125.0, 270.0}) {
    f.northAngleDeg = ang;
    const IfcMapConversion mc = ToIfcMapConversion(f);
    consistent = consistent && Near(mc.xAxisAbscissa * mc.xAxisAbscissa + mc.xAxisOrdinate * mc.xAxisOrdinate, 1.0, 1e-12);
    for (P3 p : {P3{1, 0, 0}, P3{-20, 35, 4}, P3{111, -9, 2}}) {
      const P3 mm = ProjectToMap(f, p);
      consistent = consistent && Near(mm.x, mc.eastings + mc.xAxisAbscissa * p.x - mc.xAxisOrdinate * p.y, 1e-9) && Near(mm.y, mc.northings + mc.xAxisOrdinate * p.x + mc.xAxisAbscissa * p.y, 1e-9) && Near(mm.z, mc.orthogonalHeight + p.z, 1e-9);
    }
  }
  d8test::Check(consistent, "IFC map conversion: the IFC4 equations E = eastings + a x - b y, N = northings + b x + a y, H = height + z reproduce the survey point placement at four angles");
  f.northAngleDeg = 30.0;
  d8test::Check(Near(ToIfcMapConversion(f).xAxisAbscissa, 0.8660254037844387, 1e-12) && Near(ToIfcMapConversion(f).xAxisOrdinate, 0.5, 1e-12), "IFC map conversion: at 30 degrees the x axis is (0.8660, 0.5)");
}
}  // namespace
