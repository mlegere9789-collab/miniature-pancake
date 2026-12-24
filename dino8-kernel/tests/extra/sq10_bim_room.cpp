// Tests of the slope planes, room limits and room numbering of include/dino8/kernel/bim3_calc.h and bim4_calc.h (Register rows D8-REVIT-CENSUS-0063,
// D8-REVIT-CENSUS-0067, D8-REVIT-CENSUS-0301, D8-REVIT-CENSUS-2383). Expected values come from plane geometry (heights at measured distances from a
// line, 3-4-5 triangles) and from counting, worked out in the comments.
#include <cmath>
#include <set>
#include <string>
#include <vector>

#include "dino8/kernel/bim3_calc.h"
#include "dino8/kernel/bim4_calc.h"
#include "test_registry.h"

namespace {
namespace b3 = dino8::kernel::bim3;
namespace b4 = dino8::kernel::bim4;

bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

// D8-REVIT-CENSUS-0063 (narrowed): a boundary line that defines the slope makes the plane pass through that line at its height and rise (or fall,
// for a negative slope) by `slope` per unit of horizontal distance measured perpendicular to the line, on the left of the line direction for side +1
// and on the right for side -1; a line of no length defines nothing.
// Line (0, 0) -> (10, 0) at 3 m, slope 0.5: 2 m to the left (+y) is 4.0, 2 m to the right is 2.0; on the line 3.0 everywhere. Side -1 swaps them.
// Line (0, 0) -> (3, 4), left normal (-0.8, 0.6): the point (-4, 3) is 5 m left of it, height 3 + 0.5 x 5 = 5.5; (4, -3) is 5 m right, 0.5.
D8_EXTRA_TEST(Sq10BimEdgeThatDefinesSlope) {
  b3::SlopePlane p;
  d8test::Check(b3::SlopeFromDefiningLine({0, 0}, {10, 0}, 3.0, 0.5, 1, p) && Near(p.ZAt(5, 2), 4.0, 1e-12) && Near(p.ZAt(5, -2), 2.0, 1e-12) && Near(p.ZAt(-7, 0), 3.0, 1e-12) && Near(p.ZAt(40, 0), 3.0, 1e-12), "defining line: slope 0.5 off a line at 3 m: 4.0 at 2 m left, 2.0 at 2 m right, 3.0 on the line");
  b3::SlopePlane r;
  d8test::Check(b3::SlopeFromDefiningLine({0, 0}, {10, 0}, 3.0, 0.5, -1, r) && Near(r.ZAt(5, 2), 2.0, 1e-12) && Near(r.ZAt(5, -2), 4.0, 1e-12), "defining line: side -1 rises to the right instead");
  b3::SlopePlane d;
  d8test::Check(b3::SlopeFromDefiningLine({0, 0}, {3, 4}, 3.0, 0.5, 1, d) && Near(d.ZAt(-4, 3), 5.5, 1e-12) && Near(d.ZAt(4, -3), 0.5, 1e-12) && Near(d.ZAt(1.5, 2.0), 3.0, 1e-12), "defining line: along a 3-4-5 line the point (-4, 3) at 5 m left has height 5.5, (4, -3) has 0.5");
  b3::SlopePlane rev;
  d8test::Check(b3::SlopeFromDefiningLine({10, 0}, {0, 0}, 3.0, 0.5, 1, rev) && Near(rev.ZAt(5, -2), 4.0, 1e-12), "defining line: reversing the line direction swaps left and right");
  b3::SlopePlane fall;
  d8test::Check(b3::SlopeFromDefiningLine({0, 0}, {10, 0}, 3.0, -0.25, 1, fall) && Near(fall.ZAt(5, 4), 2.0, 1e-12), "defining line: a negative slope falls away from the line, -0.25 over 4 m is -1");
  b3::SlopePlane flat;
  d8test::Check(b3::SlopeFromDefiningLine({0, 0}, {10, 0}, 3.0, 0.0, 1, flat) && Near(flat.ZAt(2, 9), 3.0, 1e-12), "defining line: slope 0 is a level plane");
  b3::SlopePlane off;
  d8test::Check(b3::SlopeFromDefiningLine({10, 10}, {10, 20}, 5.0, 0.5, 1, off) && Near(off.ZAt(8, 15), 6.0, 1e-12) && Near(off.ZAt(12, 15), 4.0, 1e-12) && Near(off.ZAt(10, 0), 5.0, 1e-12) && Near(off.ZAt(10, 99), 5.0, 1e-12), "defining line: a line away from the origin, (10, 10) -> (10, 20) at 5 m: 6.0 at 2 m left (x = 8), 4.0 at 2 m right, 5.0 along the line");
  b3::SlopePlane none;
  d8test::Check(!b3::SlopeFromDefiningLine({1, 1}, {1, 1}, 3.0, 0.5, 1, none), "defining line refused: a line of no length");
  d8test::Check(Near(p.AngleDeg(), 26.56505117707799, 1e-9) && Near(p.Percent(), 50.0, 1e-12), "defining line: slope 0.5 is 26.5651 degrees, 50 percent");
}

// D8-REVIT-CENSUS-0067 (narrowed): the slope of a floor or roof boundary line sets the plane's slope as rise over horizontal run: by a slope arrow
// (height difference over the arrow's horizontal length), by two parallel boundary lines at different heights (height difference over their
// distance), the slope being expressed as angle and percent; lines that are not parallel, coincide, or an arrow of no length do not define a slope.
// Arrow (0, 0) -> (4, 3) from 0 to 2.5 m: length 5, slope 0.5 (50 %, 26.565 degrees), z at (4, 3) is 2.5 and at the midpoint 1.25. Parallel lines
// y = 0 at 0 m and y = 4 at 1 m: slope 0.25 rising towards +y, z(x, 2) = 0.5; swapping the heights makes it fall.
D8_EXTRA_TEST(Sq10BimBoundaryLineSlopeFromArrowAndParallelLines) {
  b3::SlopePlane a;
  d8test::Check(b3::SlopeFromArrow({0, 0}, {4, 3}, 0.0, 2.5, a) && Near(a.slope, 0.5, 1e-12) && Near(a.Percent(), 50.0, 1e-12) && Near(a.AngleDeg(), 26.56505117707799, 1e-9), "arrow: 2.5 m over a 5 m run is slope 0.5, 50 percent");
  d8test::Check(Near(a.ZAt(4, 3), 2.5, 1e-12) && Near(a.ZAt(2, 1.5), 1.25, 1e-12) && Near(a.ZAt(0, 0), 0.0, 1e-12) && Near(a.ZAt(-4, -3), -2.5, 1e-12), "arrow: heights 2.5 at the head, 1.25 at the midpoint, 0 at the tail, -2.5 beyond the tail");
  d8test::Check(Near(a.ZAt(3, -4), 0.0, 1e-12) && Near(a.ZAt(-3, 4), 0.0, 1e-12), "arrow: a point at right angles to the arrow keeps the tail height");
  b3::SlopePlane arrOff;
  d8test::Check(b3::SlopeFromArrow({2, 3}, {6, 6}, 0.0, 2.5, arrOff) && Near(arrOff.slope, 0.5, 1e-12) && Near(arrOff.ZAt(6, 6), 2.5, 1e-12) && Near(arrOff.ZAt(4, 4.5), 1.25, 1e-12) && Near(arrOff.ZAt(2, 3), 0.0, 1e-12) && Near(arrOff.ZAt(0, 0), -1.7, 1e-12), "arrow: an arrow away from the origin, (2, 3) -> (6, 6) from 0 to 2.5 m: 1.25 half way, -1.7 at the origin, 3.4 m behind the tail");
  b3::SlopePlane down;
  d8test::Check(b3::SlopeFromArrow({0, 0}, {10, 0}, 5.0, 3.0, down) && Near(down.slope, -0.2, 1e-12) && Near(down.ZAt(5, 7), 4.0, 1e-12), "arrow: a lower head makes a falling plane, -0.2");
  b3::SlopePlane nope;
  d8test::Check(!b3::SlopeFromArrow({2, 2}, {2, 2}, 0.0, 1.0, nope), "arrow refused: head at the tail");
  b3::SlopePlane pl;
  d8test::Check(b3::SlopeFromParallelLines({0, 0}, {10, 0}, 0.0, {0, 4}, {10, 4}, 1.0, pl) && Near(pl.slope, 0.25, 1e-12) && Near(pl.ZAt(3, 2), 0.5, 1e-12) && Near(pl.ZAt(3, 4), 1.0, 1e-12) && Near(pl.ZAt(3, 0), 0.0, 1e-12), "parallel lines: 1 m over 4 m is slope 0.25, z(x, 2) = 0.5");
  b3::SlopePlane pl2;
  d8test::Check(b3::SlopeFromParallelLines({0, 0}, {10, 0}, 1.0, {0, 4}, {10, 4}, 0.0, pl2) && Near(pl2.slope, -0.25, 1e-12) && Near(pl2.ZAt(3, 2), 0.5, 1e-12) && Near(pl2.ZAt(3, 4), 0.0, 1e-12), "parallel lines: swapping the heights makes it fall: -0.25");
  b3::SlopePlane pl3;
  d8test::Check(b3::SlopeFromParallelLines({0, 0}, {10, 0}, 0.0, {0, -4}, {10, -4}, 1.0, pl3) && Near(pl3.slope, 0.25, 1e-12) && Near(pl3.ZAt(3, -2), 0.5, 1e-12), "parallel lines: the second line on the other side rises towards -y, z(x, -2) = 0.5");
  b3::SlopePlane tilt;
  d8test::Check(b3::SlopeFromParallelLines({0, 0}, {3, 4}, 0.0, {-8, 6}, {-5, 10}, 2.0, tilt) && Near(tilt.slope, 0.2, 1e-12) && Near(tilt.ZAt(-4, 3), 1.0, 1e-12), "parallel lines: slanted lines 10 m apart (the distance of (-8, 6) from the 3-4-5 line) at 0 and 2 m: slope 0.2, 1.0 half way");
  b3::SlopePlane tilt2;
  d8test::Check(b3::SlopeFromParallelLines({2, 1}, {5, 5}, 0.0, {-6, 7}, {-3, 11}, 2.0, tilt2) && Near(tilt2.slope, 0.2, 1e-12) && Near(tilt2.ZAt(-2, 4), 1.0, 1e-12) && Near(tilt2.ZAt(2, 1), 0.0, 1e-12) && Near(tilt2.ZAt(-6, 7), 2.0, 1e-12), "parallel lines: slanted lines away from the origin, (2, 1) -> (5, 5) at 0 m and the line through (-6, 7) at 2 m (10 m apart): slope 0.2, 1.0 half way at (-2, 4)");
  b3::SlopePlane back;
  d8test::Check(b3::SlopeFromParallelLines({5, 5}, {2, 1}, 0.0, {-3, 11}, {-6, 7}, 2.0, back) && Near(back.slope, 0.2, 1e-12) && Near(back.ZAt(-2, 4), 1.0, 1e-12), "parallel lines: both lines drawn in the opposite direction give the same plane");
  b3::SlopePlane near1;
  d8test::Check(!b3::SlopeFromParallelLines({0, 0}, {1000, 0}, 0.0, {0, 4}, {1000, 4.0001}, 1.0, near1) && b3::SlopeFromParallelLines({0, 0}, {1000, 0}, 0.0, {0, 4}, {1000, 4.0}, 1.0, near1), "parallel lines: a skew of 1e-7 (4 m to 4.0001 m over 1000 m) is not parallel, an exact pair is");
  b3::SlopePlane bad;
  d8test::Check(!b3::SlopeFromParallelLines({0, 0}, {10, 0}, 0.0, {0, 4}, {10, 5}, 1.0, bad), "parallel lines refused: lines that are not parallel");
  d8test::Check(!b3::SlopeFromParallelLines({0, 0}, {10, 0}, 0.0, {2, 0}, {8, 0}, 1.0, bad), "parallel lines refused: lines on top of each other");
  d8test::Check(!b3::SlopeFromParallelLines({0, 0}, {0, 0}, 0.0, {0, 4}, {10, 4}, 1.0, bad) && !b3::SlopeFromParallelLines({0, 0}, {10, 0}, 0.0, {0, 4}, {0, 4}, 1.0, bad), "parallel lines refused: a line of no length");
}

// D8-REVIT-CENSUS-0301 (narrowed): the room height is the upper limit level plus its offset minus the base level plus its offset, and the room volume is
// area x height, 0 when the upper limit is not above the base.
// Base 0 + 0.1, limit 3.0 - 0.2: height 2.7, area 20: 54 m3. Base level 3.0 offset 0, limit level 6.0 offset +0.5: 3.5. Limit offset -3.0 on 3.0: 0.
D8_EXTRA_TEST(Sq10BimRoomLimitOffsets) {
  b3::RoomLimits l;
  l.base_level = 0.0; l.base_offset = 0.1; l.limit_level = 3.0; l.limit_offset = -0.2;
  d8test::Check(Near(l.Height(), 2.7, 1e-12) && Near(b3::RoomVolume(20.0, l), 54.0, 1e-12), "room: base +0.1, limit -0.2 under 3.0: height 2.7 m, volume 54 m3");
  b3::RoomLimits lowRoom;
  lowRoom.limit_level = 0.5;
  d8test::Check(Near(lowRoom.Height(), 0.5, 1e-15) && Near(b3::RoomVolume(10.0, lowRoom), 5.0, 1e-12), "room: a room half a metre high of 10 m2 has 5 m3");
  b3::RoomLimits u;
  u.base_level = 3.0; u.base_offset = 0.0; u.limit_level = 6.0; u.limit_offset = 0.5;
  d8test::Check(Near(u.Height(), 3.5, 1e-12) && Near(b3::RoomVolume(10.0, u), 35.0, 1e-12), "room: a room from level 3.0 to 6.0 with +0.5 limit offset is 3.5 m high");
  b3::RoomLimits z = l;
  z.limit_offset = -3.0;
  d8test::Check(Near(z.Height(), -0.1, 1e-12) && b3::RoomVolume(20.0, z) == 0.0, "room: a limit below the base (height -0.1) has volume 0");
  z.limit_offset = -3.0;
  z.base_offset = 0.0;
  d8test::Check(Near(z.Height(), 0.0, 1e-12) && b3::RoomVolume(20.0, z) == 0.0, "room: a limit exactly at the base has volume 0");
  b3::RoomLimits w = l;
  w.base_offset = 0.0;
  d8test::Check(Near(w.Height(), 2.8, 1e-12), "room: the base offset alone lowers the height by 0.1");
  w.limit_offset = 0.0;
  d8test::Check(Near(w.Height(), 3.0, 1e-12) && Near(b3::RoomVolume(0.0, w), 0.0, 1e-15) && Near(b3::RoomVolume(12.5, w), 37.5, 1e-12), "room: no offsets give the level difference 3.0; no area has no volume; 12.5 m2 gives 37.5 m3");
}

// D8-REVIT-CENSUS-2383 (narrowed): automatic room numbers are the prefix, a counter padded with zeros to `digits` and the suffix, counted from the
// start by the step (a step of 0 or less counts by 1), skipping numbers that are already in use, so that every new room gets a unique number.
// Rule "R-", 3 digits, start 101, step 1: R-101, R-102, R-103. With R-102 in use: R-101, R-103, R-104. Step 5: R-101, R-106, R-111. Suffix "A" and
// 2 digits from 7: 07A, 08A. Zero padding to 3 digits of 5 is 005; of 1234 stays 1234.
D8_EXTRA_TEST(Sq10BimAutomaticRoomNumbers) {
  b4::NumberingRule r;
  r.prefix = "R-"; r.digits = 3; r.start = 101; r.step = 1;
  const std::vector<std::string> a = b4::NumberRooms(3, r, {});
  d8test::Check(a.size() == 3 && a[0] == "R-101" && a[1] == "R-102" && a[2] == "R-103", "room numbers: R-101, R-102, R-103");
  const std::vector<std::string> b = b4::NumberRooms(3, r, std::set<std::string>{"R-102"});
  d8test::Check(b.size() == 3 && b[0] == "R-101" && b[1] == "R-103" && b[2] == "R-104", "room numbers: R-102 already in use is skipped");
  const std::vector<std::string> c = b4::NumberRooms(2, r, std::set<std::string>{"R-101", "R-102", "R-103"});
  d8test::Check(c.size() == 2 && c[0] == "R-104" && c[1] == "R-105", "room numbers: with the first three in use the new rooms start at R-104");
  b4::NumberingRule s5 = r;
  s5.step = 5;
  const std::vector<std::string> d = b4::NumberRooms(3, s5, {});
  d8test::Check(d.size() == 3 && d[0] == "R-101" && d[1] == "R-106" && d[2] == "R-111", "room numbers: step 5 gives R-101, R-106, R-111");
  b4::NumberingRule s0 = r;
  s0.step = 0;
  const std::vector<std::string> e = b4::NumberRooms(2, s0, {});
  d8test::Check(e.size() == 2 && e[0] == "R-101" && e[1] == "R-102", "room numbers: a step of 0 counts by 1");
  b4::NumberingRule sn = r;
  sn.step = -4;
  const std::vector<std::string> f = b4::NumberRooms(2, sn, {});
  d8test::Check(f.size() == 2 && f[0] == "R-101" && f[1] == "R-102", "room numbers: a negative step counts by 1");
  b4::NumberingRule sf;
  sf.suffix = "A"; sf.digits = 2; sf.start = 7;
  const std::vector<std::string> g = b4::NumberRooms(2, sf, {});
  d8test::Check(g.size() == 2 && g[0] == "07A" && g[1] == "08A", "room numbers: no prefix, 2 digits and the suffix A: 07A, 08A");
  b4::NumberingRule pad;
  pad.digits = 3;
  d8test::Check(b4::FormatNumber(pad, 5) == "005" && b4::FormatNumber(pad, 1234) == "1234" && b4::FormatNumber(pad, 0) == "000", "room numbers: zero padding to 3 digits: 005, 1234, 000");
  d8test::Check(b4::NumberRooms(0, r, {}).empty(), "room numbers: no rooms, no numbers");
  const std::vector<std::string> many = b4::NumberRooms(50, r, {});
  const std::set<std::string> uniq(many.begin(), many.end());
  d8test::Check(many.size() == 50 && uniq.size() == 50 && many[49] == "R-150", "room numbers: 50 rooms get 50 different numbers ending at R-150");
}
}  // namespace
