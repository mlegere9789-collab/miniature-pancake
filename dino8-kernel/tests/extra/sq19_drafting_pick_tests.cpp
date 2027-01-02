// SQ19 drafting: object snap tracking paths and the selection cycling list (include/dino8/kernel/cad2d_sq19_pick.h, cad2d_sysvars.h). Every expected value is worked out on paper in the
// comment above its test (plane geometry, angles of the compass); none is read back from the code under test.
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_sq19_pick.h"
#include "test_registry.h"

namespace {
namespace c2 = dino8::kernel::cad2d;
namespace sv = dino8::kernel::cad2d::sv;
using c2::P2;
using namespace dino8::kernel::cad2d::sq19;

bool Near(double a, double b, double t = 1e-9) { return std::fabs(a - b) <= t; }
const double kPi = 3.14159265358979323846;

// D8-AUTOCAD-CENSUS-0988: "Dino 8 provides the Track orthogonally only Drafting Settings item: object snap tracking along ortho paths."
// The setting is POLARMODE bit 2 (value 2): clear (0 at the start) is "track orthogonally only", set is "track using all polar angle settings". POLARMODE is a whole number 0 to 15; 16, -1 and 1.5 are
// refused. With the bit clear the paths from an acquired point are 0, 90, 180 and 270 degrees whatever POLARANG is (30 here); with it set they are the multiples of POLARANG: 30 gives twelve paths 0, 30, ...,
// 330; 45 gives eight; the default 90 gives the same four as the orthogonal ones. The value 1 (bit 1 only, a different setting) leaves the paths orthogonal; 3 has the bit 2. The cursor is carried onto the
// nearest path within the tolerance (5 degrees), at its own distance from the acquired point. By hand, from (0,0) with POLARANG 30 and the bit clear: a cursor (7,0.3), 2.45 degrees up, goes to the 0 degree
// path at distance sqrt(49 + 0.09) = 7.0064, point (7.0064,0); (10 cos 30, 10 sin 30) = (8.6603,5) is 30 degrees, 30 from any orthogonal path, so it is not tracked. With the bit set it is tracked at 30
// degrees, to itself (8.6603,5). From (2,3) a cursor (2.4,9), 86.19 degrees, goes to the 90 degree path: (2, 3 + sqrt(0.16 + 36)) = (2,9.0133). A cursor at 359 degrees (distance 1) goes to the 0 degree path
// (the path 360 is the path 0). A cursor 6 degrees off a path is outside the 5 degrees; one 0.5 degrees above the X axis is tracked with a tolerance of 0.6 and not with 0.4. A cursor on the acquired point has no direction. POLARANG 45 and the bit set: the cursor (3,3.1), 45.9 degrees, is
// tracked at 45 degrees, at distance sqrt(9 + 9.61) = 4.3139, point (3.0505,3.0505); with the bit clear it is not tracked (44.1 degrees from 0 and from 90).
D8_EXTRA_TEST(Sq19ObjectTrackOrthogonalOnly) {
  sv::Store s(false), m(true);
  d8test::Check(s.Num("POLARMODE") == 0 && m.Num("POLARMODE") == 0, "POLARMODE is 0 at the start, imperial and metric");
  d8test::Check(s.SetNumber("POLARMODE", 16) == sv::Res::OutOfRange && s.SetNumber("POLARMODE", -1) == sv::Res::OutOfRange && s.SetText("POLARMODE", "1.5") == sv::Res::BadType && s.Num("POLARMODE") == 0,
                "16, -1 and 1.5 are refused and the value stays");
  d8test::Check(s.SetNumber("POLARMODE", 15) == sv::Res::Ok && s.SetNumber("POLARMODE", 0) == sv::Res::Ok, "0 and 15 are the ends of the range");
  s.SetNumber("POLARANG", 30);
  std::vector<double> a = ObjectTrackAngles(s);
  d8test::Check(a.size() == 4 && a[0] == 0 && a[1] == 90 && a[2] == 180 && a[3] == 270, "bit clear, POLARANG 30: the four orthogonal paths");
  s.SetNumber("POLARMODE", 1);
  a = ObjectTrackAngles(s);
  d8test::Check(a.size() == 4 && a[1] == 90, "POLARMODE 1 (another bit): still the four orthogonal paths");
  P2 out;
  double ang = -1;
  s.SetNumber("POLARMODE", 0);
  d8test::Check(ObjectTrack(s, {0, 0}, {7, 0.3}, 5, out, ang) && Near(ang, 0) && Near(out.x, std::sqrt(49.09)) && Near(out.y, 0), "(7,0.3) goes to the 0 degree path at distance 7.0064");
  d8test::Check(!ObjectTrack(s, {0, 0}, {10 * std::cos(kPi / 6), 10 * std::sin(kPi / 6)}, 5, out, ang), "30 degrees is not a path with orthogonal tracking");
  d8test::Check(ObjectTrack(s, {2, 3}, {2.4, 9}, 5, out, ang) && Near(ang, 90) && Near(out.x, 2) && Near(out.y, 3 + std::sqrt(36.16)), "from (2,3): the 90 degree path, (2,9.0133)");
  d8test::Check(ObjectTrack(s, {0, 0}, {std::cos(359 * kPi / 180), std::sin(359 * kPi / 180)}, 5, out, ang) && Near(ang, 0) && Near(out.x, 1) && Near(out.y, 0), "359 degrees goes to the 0 degree path");
  d8test::Check(ObjectTrack(s, {0, 0}, {-4, 0.2}, 5, out, ang) && Near(ang, 180) && Near(out.y, 0, 1e-9) && Near(out.x, -std::sqrt(16.04)), "(-4,0.2) goes to the 180 degree path");
  d8test::Check(ObjectTrack(s, {0, 0}, {0.3, -5}, 5, out, ang) && Near(ang, 270) && Near(out.x, 0, 1e-9) && Near(out.y, -std::sqrt(25.09)), "(0.3,-5) goes to the 270 degree path");
  d8test::Check(ObjectTrack(s, {0, 0}, {std::cos(4 * kPi / 180), std::sin(4 * kPi / 180)}, 5, out, ang) && !ObjectTrack(s, {0, 0}, {std::cos(6 * kPi / 180), std::sin(6 * kPi / 180)}, 5, out, ang),
                "4 degrees off a path is tracked, 6 degrees is not");
  d8test::Check(!ObjectTrack(s, {1, 1}, {1, 1}, 5, out, ang), "a cursor on the acquired point has no direction");
  // A cursor 0.5 degrees above the X axis is 0.5 degrees from the 0 degree path: tracked with a tolerance of 0.6, not with 0.4.
  const P2 half{std::cos(0.5 * kPi / 180), std::sin(0.5 * kPi / 180)};
  d8test::Check(ObjectTrack(s, {0, 0}, half, 0.6, out, ang) && Near(ang, 0) && !ObjectTrack(s, {0, 0}, half, 0.4, out, ang), "0.5 degrees off the path: tracked within 0.6, not within 0.4");
  // A cursor exactly between two paths, (1,1) at 45 degrees from both the 0 and 90 degree paths, takes the lower path 0 and lands at distance sqrt 2: (1.4142,0), within a tolerance of 50.
  d8test::Check(ObjectTrack(s, {0, 0}, {1, 1}, 50, out, ang) && Near(ang, 0) && Near(out.x, std::sqrt(2.0)) && Near(out.y, 0), "a tie between two paths takes the lower one");
  // The tolerance is inclusive: the cursor (2,1) is 30 - atan2(1,2) = 3.43495 degrees from the 30 degree path (POLARMODE 2, POLARANG 30), tracked with exactly that tolerance and not with the next smaller one.
  s.SetNumber("POLARMODE", 2);
  const double edge = 30 - std::atan2(1.0, 2.0) * 180.0 / kPi;
  d8test::Check(ObjectTrack(s, {0, 0}, {2, 1}, edge, out, ang) && Near(ang, 30) && !ObjectTrack(s, {0, 0}, {2, 1}, std::nextafter(edge, 0.0), out, ang), "the tolerance is inclusive: tracked at 3.43495, not below");
  s.SetNumber("POLARMODE", 2);
  a = ObjectTrackAngles(s);
  d8test::Check(a.size() == 12 && a[0] == 0 && a[1] == 30 && a[11] == 330, "bit set, POLARANG 30: twelve paths 0 to 330");
  d8test::Check(ObjectTrack(s, {0, 0}, {10 * std::cos(kPi / 6), 10 * std::sin(kPi / 6)}, 5, out, ang) && Near(ang, 30) && Near(out.x, 8.660254037844386) && Near(out.y, 5), "bit set: 30 degrees is tracked, to itself");
  s.SetNumber("POLARMODE", 3);
  d8test::Check(ObjectTrackAngles(s).size() == 12, "POLARMODE 3 has the bit too");
  s.SetNumber("POLARANG", 45);
  d8test::Check(ObjectTrackAngles(s).size() == 8 && ObjectTrack(s, {0, 0}, {3, 3.1}, 5, out, ang) && Near(ang, 45) && Near(out.x, std::sqrt(18.61) / std::sqrt(2.0)) && Near(out.y, out.x), "POLARANG 45: eight paths, (3,3.1) to (3.0505,3.0505)");
  s.SetNumber("POLARANG", 90);
  d8test::Check(ObjectTrackAngles(s).size() == 4, "POLARANG 90 with the bit set: the same four paths");
  s.SetNumber("POLARANG", 45);
  s.SetNumber("POLARMODE", 0);
  d8test::Check(!ObjectTrack(s, {0, 0}, {3, 3.1}, 5, out, ang), "bit clear with POLARANG 45: (3,3.1) is not tracked");
}

// D8-AUTOCAD-CENSUS-0997: "Dino 8 provides the Display selection cycling list Drafting Settings item: shows list of overlapping objects."
// SELECTIONCYCLING decides: 0 nothing, 1 the badge only, 2 the badge and the list; the list names the objects whose outline passes within the aperture of the pick, and only when there are two or more.
// Objects: 1 the segment (0,0)-(10,0), 2 the segment (5,-5)-(5,5), 3 the circle of radius 3 about (5,0). Pick (5,0.2), aperture 0.5: object 1 is 0.2 away, object 2 is 0 away, the circle 2.8 away: hits 1 and 2.
// Pick (8,0): object 1 is 0 away, object 2 is 3 away, the circle |3 - 3| = 0 away: hits 1 and 3. Pick (5,0.5) aperture 0.5: object 1 exactly 0.5 away is included (inclusive), object 2 included, the circle
// 2.5 away is not: hits 1 and 2. Pick (5,0.6): object 1 is 0.6 away, outside: only object 2 is a hit and with a single hit no badge and no list are shown whatever SELECTIONCYCLING is. Pick (20,20): no hit.
// A pick at the end of segment 1 beyond it, (11,0), aperture 0.5: 1 away from the segment's end: not a hit; the same before its start, (-2,0.1): 2.0025 from the start, not a hit (the segment does not extend). The hits keep the order of the drawing's list: with the objects listed 3,2,1 the pick (5,0.2) hits
// 2, 1 in that order. SELECTIONCYCLING 0: hits found, no badge, no list; 1: badge, no list; 2: badge and list.
D8_EXTRA_TEST(Sq19SelectionCyclingListOfOverlappingObjects) {
  sv::Store s(false);
  const std::vector<PickObject> objs = {{1, false, {0, 0}, {10, 0}, 0}, {2, false, {5, -5}, {5, 5}, 0}, {3, true, {5, 0}, {0, 0}, 3}};
  d8test::Check(s.Num("SELECTIONCYCLING") == 0, "SELECTIONCYCLING is 0 at the start");
  CyclingResult r = SelectionCycling(s, objs, {5, 0.2}, 0.5);
  d8test::Check(r.hits == std::vector<int>({1, 2}) && !r.badge && !r.list, "0: the two hits are found, nothing is shown");
  s.SetNumber("SELECTIONCYCLING", 1);
  r = SelectionCycling(s, objs, {5, 0.2}, 0.5);
  d8test::Check(r.hits == std::vector<int>({1, 2}) && r.badge && !r.list, "1: the badge, no list");
  s.SetNumber("SELECTIONCYCLING", 2);
  r = SelectionCycling(s, objs, {5, 0.2}, 0.5);
  d8test::Check(r.hits == std::vector<int>({1, 2}) && r.badge && r.list, "2: the badge and the list of objects 1 and 2");
  r = SelectionCycling(s, objs, {8, 0}, 0.5);
  d8test::Check(r.hits == std::vector<int>({1, 3}) && r.list, "pick (8,0): objects 1 and 3 (the circle)");
  r = SelectionCycling(s, objs, {5, 0.5}, 0.5);
  d8test::Check(r.hits == std::vector<int>({1, 2}) && r.list, "pick (5,0.5): the object exactly at the aperture is included");
  r = SelectionCycling(s, objs, {5, 0.6}, 0.5);
  d8test::Check(r.hits == std::vector<int>({2}) && !r.badge && !r.list, "pick (5,0.6): a single hit, no badge and no list");
  r = SelectionCycling(s, objs, {20, 20}, 0.5);
  d8test::Check(r.hits.empty() && !r.list, "nothing under (20,20)");
  r = SelectionCycling(s, objs, {11, 0}, 0.5);
  d8test::Check(r.hits.empty(), "beyond the end of the segment, 1 away: not a hit");
  r = SelectionCycling(s, objs, {-2, 0.1}, 0.5);
  d8test::Check(r.hits.empty(), "before the start of segment 1, 2 away, 0.1 off its extended line: not a hit");
  const std::vector<PickObject> rev = {objs[2], objs[1], objs[0]};
  r = SelectionCycling(s, rev, {5, 0.2}, 0.5);
  d8test::Check(r.hits == std::vector<int>({2, 1}), "the hits keep the order of the drawing's list: 2, 1");
  d8test::Check(s.SetNumber("SELECTIONCYCLING", 3) == sv::Res::OutOfRange && s.SetNumber("SELECTIONCYCLING", -1) == sv::Res::OutOfRange && s.Num("SELECTIONCYCLING") == 2, "3 and -1 are refused");
}

}  // namespace
