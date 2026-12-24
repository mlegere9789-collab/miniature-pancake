// SQ24 bim: building-model logic (include/dino8/kernel/sq24_bim_arch.h, src/sq24_bim_arch.cpp):
//   D8-GH-DRAGONFL-5104 rooms as 2D floor plates with floor-to-ceiling height, stories with multipliers,
//   D8-GH-DRAGONFL-5128 splitting the end stories of a building so ground contact and roof exposure sit on multiplier-1 stories,
//   D8-ARCHICAD-TOOLBOX-0114 railing pattern distribution (fixed length, fixed divisions, stretch; inner posts; continuity across nodes),
//   D8-ARCHICAD-TOOLBOX-0118 zones that follow their walls only when updated, manual zones that cannot be updated,
//   D8-ARCHICAD-TOOLBOX-0124 solid check of a morph (every edge in exactly two faces), zero volume when not solid, solidify repair.
// Expected values are hand arithmetic (shoelace by decomposition into rectangles and triangles, 3-4-5 triangles, the volume of a box and
// of a tetrahedron) worked out in the comments before the checks.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/sq24_bim_arch.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel;

bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }

std::vector<P2> Rect(double w, double h) { return {{0, 0}, {w, 0}, {w, h}, {0, h}}; }
Room2D Room(const char* name, std::vector<P2> f, double h) {
  Room2D r;
  r.name = name;
  r.floor = std::move(f);
  r.height = h;
  return r;
}

// D8-GH-DRAGONFL-5104. Room 1: 5 x 4 rectangle (area 20, perimeter 18, h 2.7 -> volume 54). Room 2: L shape (0,0) (6,0) (6,2) (3,2) (3,5) (0,5): 6 x 2 + 3 x 3 = 21, perimeter 6+2+3+3+3+5 = 22,
// h 2.7 -> 56.7. Room 3: 3-4-5 triangle: area 6, perimeter 12, h 3.0 -> 18. Story of the three: floor area 47, volume 128.7, floor-to-floor = tallest room = 3.0; multiplier 10: totals 470, 1287, height 30.
// Explicit floor-to-floor 3.5: height 35, volumes unchanged; below the tallest room (2.9) refused, equal (3.0) allowed. Building: ground (4.0, x1, one room 100 m2 h 3.5), typical (x8), top (x1, 30 m2, h 3.2):
// base elevations 0, 4, 4 + 8 x 3 = 28; height 31.2; area 100 + 376 + 30 = 506.
D8_EXTRA_TEST(Sq24ArchRoomsAndStories) {
  const RoomProps a = ComputeRoom(Room("r1", Rect(5, 4), 2.7));
  d8test::Check(a.ok && Near(a.area, 20.0) && Near(a.perimeter, 18.0) && Near(a.volume, 54.0), "room: 5 x 4 x 2.7 has area 20, perimeter 18, volume 54");
  const RoomProps l = ComputeRoom(Room("r2", {{0, 0}, {6, 0}, {6, 2}, {3, 2}, {3, 5}, {0, 5}}, 2.7));
  d8test::Check(l.ok && Near(l.area, 21.0) && Near(l.perimeter, 22.0) && Near(l.volume, 56.7), "room: the L shaped room has area 21, perimeter 22, volume 56.7");
  const RoomProps t = ComputeRoom(Room("r3", {{0, 0}, {3, 0}, {0, 4}}, 3.0));
  const RoomProps tc = ComputeRoom(Room("r3c", {{0, 0}, {0, 4}, {3, 0}}, 3.0));
  d8test::Check(t.ok && Near(t.area, 6.0) && Near(t.perimeter, 12.0) && Near(t.volume, 18.0) && tc.ok && Near(tc.area, 6.0) && Near(tc.volume, 18.0), "room: the 3-4-5 triangle has area 6, perimeter 12, volume 18, in either vertex order");
  d8test::Check(!ComputeRoom(Room("x", {{0, 0}, {1, 0}}, 3.0)).ok && !ComputeRoom(Room("x", Rect(5, 4), 0.0)).ok && !ComputeRoom(Room("x", Rect(5, 4), -1.0)).ok && !ComputeRoom(Room("x", {{0, 0}, {1, 1}, {2, 2}}, 3.0)).ok && !ComputeRoom(Room("x", Rect(5, 4), 0.0)).error.empty(), "room: two vertices, height 0 or negative and a floor without area are refused");
  Story s;
  s.name = "typical";
  s.rooms = {Room("r1", Rect(5, 4), 2.7), Room("r2", {{0, 0}, {6, 0}, {6, 2}, {3, 2}, {3, 5}, {0, 5}}, 2.7), Room("r3", {{0, 0}, {3, 0}, {0, 4}}, 3.0)};
  s.multiplier = 10;
  const StoryProps p = ComputeStory(s);
  d8test::Check(p.ok && Near(p.floor_area, 47.0) && Near(p.volume, 128.7) && Near(p.floor_to_floor, 3.0), "story: three rooms add up to 47 m2 and 128.7 m3, floor-to-floor = tallest room 3.0");
  d8test::Check(Near(p.total_area, 470.0) && Near(p.total_volume, 1287.0) && Near(p.total_height, 30.0), "story: multiplier 10 gives 470 m2, 1287 m3 and 30 m");
  s.floor_to_floor = 3.5;
  const StoryProps q = ComputeStory(s);
  d8test::Check(q.ok && Near(q.floor_to_floor, 3.5) && Near(q.total_height, 35.0) && Near(q.total_volume, 1287.0) && Near(q.total_area, 470.0), "story: an explicit floor-to-floor 3.5 gives height 35, volumes unchanged");
  s.floor_to_floor = 3.0;
  const bool equal_ok = ComputeStory(s).ok;
  s.floor_to_floor = 2.9;
  const StoryProps low = ComputeStory(s);
  d8test::Check(equal_ok && !low.ok && !low.error.empty(), "story: a floor-to-floor equal to the tallest room is allowed, 2.9 is refused");
  s.floor_to_floor = -1.0;
  d8test::Check(!ComputeStory(s).ok, "story: a negative floor-to-floor is refused");
  s.floor_to_floor = 0;
  s.multiplier = 0;
  Story empty = s;
  empty.multiplier = 2;
  empty.rooms.clear();
  Story badroom = s;
  badroom.multiplier = 2;
  badroom.rooms.push_back(Room("bad", {{0, 0}, {1, 0}}, 3.0));
  d8test::Check(!ComputeStory(s).ok && !ComputeStory(empty).ok && !ComputeStory(badroom).ok && ComputeStory(badroom).error.find("bad") != std::string::npos, "story: multiplier 0, no rooms and a bad room (named in the error) are refused");
  Story ground, typical = s, top;
  ground.name = "ground"; ground.rooms = {Room("g", Rect(10, 10), 3.5)}; ground.floor_to_floor = 4.0;
  typical.multiplier = 8; typical.floor_to_floor = 3.0;
  top.name = "top"; top.rooms = {Room("t", Rect(6, 5), 3.2)};
  const BuildingProps b = ComputeBuilding({ground, typical, top});
  d8test::Check(b.ok && b.base_elevation.size() == 3 && Near(b.base_elevation[0], 0.0) && Near(b.base_elevation[1], 4.0) && Near(b.base_elevation[2], 28.0), "building: base elevations 0, 4 and 4 + 8 x 3 = 28");
  d8test::Check(b.ok && Near(b.total_height, 31.2) && Near(b.total_area, 100.0 + 376.0 + 30.0) && Near(b.total_volume, 350.0 + 8 * 128.7 + 96.0), "building: height 31.2 m, area 506 m2, volume 350 + 1029.6 + 96 m3");
  Story bad = typical;
  bad.multiplier = 0;
  d8test::Check(!ComputeBuilding({}).ok && !ComputeBuilding({ground, bad}).ok && !ComputeBuilding({ground, bad}).error.empty() && ComputeBuilding({ground, bad}).base_elevation.empty(), "building: no stories or a bad story is refused");
}

// D8-GH-DRAGONFL-5128. Building ground (x1), typical (x8), top (x1): the end stories already have multiplier 1: only the flags change (ground contact on the first, exposed
// roof on the last); middle untouched. One story (typical, multiplier 10): bottom (1, ground), middle (8), top (1, roof); multiplier 2: bottom + top; multiplier 1: one story with both
// flags. A first story of multiplier 3 and a last story of multiplier 4: first -> bottom (1) + rest (2); last -> rest (3) + top (1). Total area, volume and height never change.
D8_EXTRA_TEST(Sq24ArchSplitEndStories) {
  Story typical;
  typical.name = "typical";
  typical.rooms = {Room("r", Rect(5, 4), 3.0)};
  typical.multiplier = 10;
  const std::vector<Story> one = SplitEndStories({typical});
  d8test::Check(one.size() == 3 && one[0].name == "typical_bottom" && one[1].name == "typical_middle" && one[2].name == "typical_top" && one[0].multiplier == 1 && one[1].multiplier == 8 && one[2].multiplier == 1, "split: a single story of multiplier 10 becomes bottom (1), middle (8), top (1)");
  d8test::Check(one.size() == 3 && one[0].ground_contact && !one[0].roof_exposed && !one[1].ground_contact && !one[1].roof_exposed && !one[2].ground_contact && one[2].roof_exposed, "split: ground contact only on the bottom, an exposed roof only on the top, none in the middle");
  const BuildingProps before = ComputeBuilding({typical}), after = ComputeBuilding(one);
  d8test::Check(before.ok && after.ok && Near(before.total_area, after.total_area) && Near(before.total_volume, after.total_volume) && Near(before.total_height, after.total_height) && Near(after.total_area, 200.0) && Near(after.total_height, 30.0) && Near(after.base_elevation[1], 3.0) && Near(after.base_elevation[2], 27.0), "split: total area 200, volume, height 30 unchanged; the top story starts at 27");
  typical.multiplier = 2;
  const std::vector<Story> two = SplitEndStories({typical});
  d8test::Check(two.size() == 2 && two[0].name == "typical_bottom" && two[0].ground_contact && two[1].name == "typical_top" && two[1].roof_exposed && two[0].multiplier == 1 && two[1].multiplier == 1, "split: multiplier 2 gives bottom and top only");
  typical.multiplier = 1;
  const std::vector<Story> single = SplitEndStories({typical});
  d8test::Check(single.size() == 1 && single[0].name == "typical" && single[0].ground_contact && single[0].roof_exposed && single[0].multiplier == 1, "split: a one-floor building keeps its story with both flags");
  Story g = typical, m = typical, t = typical;
  g.name = "ground"; g.multiplier = 1;
  m.name = "mid"; m.multiplier = 8;
  t.name = "top"; t.multiplier = 1;
  const std::vector<Story> three = SplitEndStories({g, m, t});
  d8test::Check(three.size() == 3 && three[0].name == "ground" && three[0].ground_contact && !three[0].roof_exposed && three[1].name == "mid" && three[1].multiplier == 8 && !three[1].ground_contact && !three[1].roof_exposed && three[2].name == "top" && three[2].roof_exposed && !three[2].ground_contact, "split: ground x1, typical x8, top x1 keep their stories; only the end flags are set");
  Story a = typical, c = typical;
  a.name = "A"; a.multiplier = 3;
  c.name = "C"; c.multiplier = 4;
  const std::vector<Story> mixed = SplitEndStories({a, m, c});
  d8test::Check(mixed.size() == 5 && mixed[0].name == "A_bottom" && mixed[0].multiplier == 1 && mixed[0].ground_contact && mixed[1].name == "A" && mixed[1].multiplier == 2 && !mixed[1].ground_contact && mixed[2].name == "mid" && mixed[3].name == "C" && mixed[3].multiplier == 3 && !mixed[3].roof_exposed && mixed[4].name == "C_top" && mixed[4].multiplier == 1 && mixed[4].roof_exposed, "split: a first story x3 gives bottom x1 + rest x2, a last story x4 gives rest x3 + top x1");
  const BuildingProps bm = ComputeBuilding({a, m, c}), am = ComputeBuilding(mixed);
  d8test::Check(bm.ok && am.ok && Near(bm.total_area, am.total_area) && Near(bm.total_volume, am.total_volume) && Near(bm.total_height, am.total_height) && Near(am.base_elevation[4], 3 * 3.0 + 8 * 3.0 + 3 * 3.0), "split: the mixed building keeps its totals, the roof story starts at 42");
  Story zero = typical;
  zero.multiplier = 0;
  d8test::Check(SplitEndStories({}).empty() && SplitEndStories({zero}).empty() && SplitEndStories({g, zero}).empty(), "split: an empty building or a multiplier below 1 gives nothing");
  // the input stories are not changed
  d8test::Check(typical.multiplier == 1 && !typical.ground_contact && !typical.roof_exposed, "split: the original story is untouched");
}

bool Posts(const RailSegment& s, const std::vector<double>& e, double tol = 1e-9) {
  if (s.inner_posts.size() != e.size()) return false;
  for (size_t i = 0; i < e.size(); ++i) {
    if (!Near(s.inner_posts[i], e[i], tol)) return false;
  }
  return true;
}

// D8-ARCHICAD-TOOLBOX-0114. 5 m run, pattern 1.2 fixed length: 4 whole patterns, remainder 0.2, inner posts 1.2 2.4 3.6 4.8; pattern 1.25: 4 patterns, no remainder, posts 1.25 2.5 3.75 (the end is not inner);
// 0.3 m with pattern 0.1: 3 patterns (floating point 0.3 / 0.1 = 2.9999999999999996 still counts 3), posts 0.1, 0.2. Fixed divisions 4: pattern 1.25, posts 1.25 2.5 3.75; 1 division: no posts.
// Stretch p 1.2: round(4.17) = 4 -> 1.25; p 1.1: round(4.55) = 5 -> 1.0, posts 1 2 3 4; p 1.0 on 0.4: n = 1, 0.4; p 2 on 5: 2.5 rounds half up to 3 -> 1.6667, posts 1.6667 3.3333.
// Continuity: runs 3 + 4 with p 1.2: separate posts 1.2 2.4 | 1.2 2.4 3.6; continued: 1.2 2.4 | 0.6 1.8 3.0 (3.6, 4.8, 6.0 along the run). Runs 2.5 + 2.5, p 1.0: continued second posts 0.5, 1.5.
D8_EXTRA_TEST(Sq24ArchRailingPatterns) {
  const RailLayout a = LayOutRailing({5.0}, RailMode::FixedLength, 1.2, 0, false);
  d8test::Check(a.ok && a.segments.size() == 1 && a.segments[0].patterns == 4 && Near(a.segments[0].remainder, 0.2) && Near(a.segments[0].pattern_length, 1.2) && Posts(a.segments[0], {1.2, 2.4, 3.6, 4.8}), "railing: 5 m at pattern 1.2: 4 patterns, remainder 0.2, posts 1.2 2.4 3.6 4.8");
  const RailLayout b = LayOutRailing({5.0}, RailMode::FixedLength, 1.25, 0, false);
  d8test::Check(b.ok && b.segments[0].patterns == 4 && Near(b.segments[0].remainder, 0.0) && Posts(b.segments[0], {1.25, 2.5, 3.75}), "railing: 5 m at pattern 1.25 fits exactly: 4 patterns, posts 1.25 2.5 3.75, no remainder");
  const RailLayout f = LayOutRailing({0.3}, RailMode::FixedLength, 0.1, 0, false);
  d8test::Check(f.ok && f.segments[0].patterns == 3 && f.segments[0].remainder == 0.0 && Posts(f.segments[0], {0.1, 0.2}), "railing: 0.3 m at pattern 0.1 counts 3 patterns despite floating point error, posts 0.1 0.2");
  const RailLayout sh = LayOutRailing({0.5}, RailMode::FixedLength, 1.2, 0, false);
  d8test::Check(sh.ok && sh.segments[0].patterns == 0 && Near(sh.segments[0].remainder, 0.5) && sh.segments[0].inner_posts.empty(), "railing: a segment shorter than the pattern has 0 patterns, remainder = its length, no posts");
  const RailLayout d = LayOutRailing({5.0}, RailMode::FixedDivisions, 0.0, 4, false);
  d8test::Check(d.ok && d.segments[0].patterns == 4 && Near(d.segments[0].pattern_length, 1.25) && Near(d.segments[0].remainder, 0.0) && Posts(d.segments[0], {1.25, 2.5, 3.75}), "railing: 4 fixed divisions of 5 m: 1.25 each, posts 1.25 2.5 3.75");
  const RailLayout d1 = LayOutRailing({5.0, 2.0}, RailMode::FixedDivisions, 0.0, 1, false);
  d8test::Check(d1.ok && d1.segments.size() == 2 && d1.segments[0].inner_posts.empty() && d1.segments[1].inner_posts.empty() && Near(d1.segments[1].pattern_length, 2.0), "railing: one division per segment has no inner posts");
  const RailLayout d3 = LayOutRailing({3.0, 6.0}, RailMode::FixedDivisions, 0.0, 3, true);
  d8test::Check(d3.ok && Posts(d3.segments[0], {1.0, 2.0}) && Posts(d3.segments[1], {2.0, 4.0}), "railing: fixed divisions are per segment (continuity does not apply)");
  const RailLayout s1 = LayOutRailing({5.0}, RailMode::Stretch, 1.2, 0, false);
  d8test::Check(s1.ok && s1.segments[0].patterns == 4 && Near(s1.segments[0].pattern_length, 1.25) && Posts(s1.segments[0], {1.25, 2.5, 3.75}), "railing: stretch at 1.2 over 5 m uses 4 repeats of 1.25");
  const RailLayout s2 = LayOutRailing({5.0}, RailMode::Stretch, 1.1, 0, false);
  d8test::Check(s2.ok && s2.segments[0].patterns == 5 && Near(s2.segments[0].pattern_length, 1.0) && Posts(s2.segments[0], {1, 2, 3, 4}), "railing: stretch at 1.1 over 5 m rounds 4.55 up to 5 repeats of 1.0");
  const RailLayout s3 = LayOutRailing({0.4, 5.0}, RailMode::Stretch, 1.0, 0, false);
  d8test::Check(s3.ok && s3.segments[0].patterns == 1 && Near(s3.segments[0].pattern_length, 0.4) && s3.segments[0].inner_posts.empty() && s3.segments[1].patterns == 5, "railing: a segment shorter than half the pattern still gets one stretched repeat");
  const RailLayout s4 = LayOutRailing({5.0}, RailMode::Stretch, 2.0, 0, false);
  d8test::Check(s4.ok && s4.segments[0].patterns == 3 && Near(s4.segments[0].pattern_length, 5.0 / 3.0) && Posts(s4.segments[0], {5.0 / 3.0, 10.0 / 3.0}), "railing: 2.5 repeats round half up to 3 (1.6667 each)");
  const RailLayout n1 = LayOutRailing({3.0, 4.0}, RailMode::FixedLength, 1.2, 0, false);
  d8test::Check(n1.ok && Posts(n1.segments[0], {1.2, 2.4}) && Posts(n1.segments[1], {1.2, 2.4, 3.6}) && Near(n1.segments[0].remainder, 0.6) && Near(n1.segments[1].remainder, 0.4), "railing: without continuity every segment starts its pattern afresh (1.2 2.4 | 1.2 2.4 3.6)");
  const RailLayout c1 = LayOutRailing({3.0, 4.0}, RailMode::FixedLength, 1.2, 0, true);
  d8test::Check(c1.ok && Posts(c1.segments[0], {1.2, 2.4}) && Posts(c1.segments[1], {0.6, 1.8, 3.0}), "railing: with continuity the second segment's posts are at 3.6, 4.8, 6.0 along the run (0.6 1.8 3.0)");
  const RailLayout c2 = LayOutRailing({2.5, 2.5}, RailMode::FixedLength, 1.0, 0, true);
  d8test::Check(c2.ok && Posts(c2.segments[0], {1.0, 2.0}) && Posts(c2.segments[1], {0.5, 1.5}), "railing: runs 2.5 + 2.5 at pattern 1.0 continue as 0.5 1.5 on the second segment");
  const RailLayout c3 = LayOutRailing({2.4, 2.4, 2.4}, RailMode::FixedLength, 1.2, 0, true);
  d8test::Check(c3.ok && Posts(c3.segments[0], {1.2}) && Posts(c3.segments[1], {1.2}) && Posts(c3.segments[2], {1.2}), "railing: when a node falls on a pattern boundary the next segment continues without a post at its start");
  d8test::Check(!LayOutRailing({}, RailMode::FixedLength, 1.0, 0, false).ok && !LayOutRailing({1.0, 0.0}, RailMode::FixedLength, 1.0, 0, false).ok && !LayOutRailing({1.0, -2.0}, RailMode::Stretch, 1.0, 0, false).ok && !LayOutRailing({1.0}, RailMode::FixedLength, 0.0, 0, false).ok && !LayOutRailing({1.0}, RailMode::Stretch, -1.0, 0, false).ok && !LayOutRailing({1.0}, RailMode::FixedDivisions, 0.0, 0, false).ok && LayOutRailing({1.0}, RailMode::FixedDivisions, 0.0, 2, false).ok, "railing: no segments, a segment length of 0 or below, a pattern of 0 or below (not for fixed divisions) and 0 divisions are refused");
  d8test::Check(!LayOutRailing({1.0}, RailMode::FixedLength, 0.0, 0, false).error.empty() && LayOutRailing({1.0, 0.0}, RailMode::FixedLength, 1.0, 0, false).segments.empty(), "railing: a refusal carries a message and no segments");
}

Wall W(double ax, double ay, double bx, double by, double t) { return Wall{{ax, ay}, {bx, by}, t}; }

// D8-ARCHICAD-TOOLBOX-0118. Walls 0..3 are the centre lines of a 5 x 4 room, thickness 0.2: the inner faces give 4.8 x 3.8 = 18.24 m2. An automatic zone made in it has that area; a manual zone drawn as 5 x 4 has 20.
// After moving the east wall to x = 6 the zones keep their areas until the update; after it the automatic zone is 5.8 x 3.8 = 22.04, the manual zone still 20 and reported as not updatable.
// A clockwise chain gives the same 18.24. A 0.4 thick east wall: 4.7 x 3.8 = 17.86. L shaped room (0,0) (6,0) (6,2) (3,2) (3,5) (0,5), thickness 0.2: 5.8 x 1.8 + 2.8 x 3.0 = 18.84.
// Parallel neighbours (the top wall turned vertical) no longer close: the update reports the zone as failed and keeps its old numbers.
D8_EXTRA_TEST(Sq24ArchZonesUpdateOnDemand) {
  std::vector<Wall> walls = {W(0, 0, 5, 0, 0.2), W(5, 0, 5, 4, 0.2), W(5, 4, 0, 4, 0.2), W(0, 4, 0, 0, 0.2)};
  Zone z;
  d8test::Check(MakeAutomaticZone("room", walls, {0, 1, 2, 3}, z) && z.automatic && Near(z.area, 18.24) && z.boundary.size() == 4 && z.walls.size() == 4, "zone: the inner faces of a 5 x 4 room with 0.2 walls enclose 18.24 m2");
    d8test::Check(z.boundary.size() == 4 && Near(z.boundary[0].x, 4.9) && Near(z.boundary[0].y, 0.1) && Near(z.boundary[1].x, 4.9) && Near(z.boundary[1].y, 3.9) && Near(z.boundary[2].x, 0.1) && Near(z.boundary[2].y, 3.9) && Near(z.boundary[3].x, 0.1) && Near(z.boundary[3].y, 0.1), "zone: corner i is where wall i meets wall i + 1: (4.9,0.1) (4.9,3.9) (0.1,3.9) (0.1,0.1)");
  const Zone man = MakeManualZone("manual", Rect(5, 4));
  d8test::Check(!man.automatic && Near(man.area, 20.0) && man.boundary.size() == 4, "zone: a manual zone drawn as 5 x 4 has area 20");
  std::vector<Zone> zones = {z, man};
  walls[1] = W(6, 0, 6, 4, 0.2);
  d8test::Check(Near(zones[0].area, 18.24) && Near(zones[1].area, 20.0), "zone: moving a wall changes nothing by itself");
  const ZoneUpdate up = UpdateZones(zones, walls);
  d8test::Check(up.updated == 1 && up.manual == 1 && up.failed == 0 && up.updated_index == std::vector<int>({0}) && up.manual_index == std::vector<int>({1}), "zone: the update reports one automatic zone updated and one manual zone");
  d8test::Check(Near(zones[0].area, 22.04) && Near(zones[0].boundary[0].x, 5.9) && Near(zones[0].boundary[1].x, 5.9) && Near(zones[1].area, 20.0) && Near(zones[1].boundary[1].x, 5.0), "zone: after the update the automatic zone is 5.8 x 3.8 = 22.04 m2 (east face at 5.9), the manual zone is untouched");
  // clockwise chain
  std::vector<Wall> cw = {W(0, 0, 0, 4, 0.2), W(0, 4, 5, 4, 0.2), W(5, 4, 5, 0, 0.2), W(5, 0, 0, 0, 0.2)};
  Zone zc;
  d8test::Check(MakeAutomaticZone("cw", cw, {0, 1, 2, 3}, zc) && Near(zc.area, 18.24), "zone: a clockwise wall chain encloses the same 18.24 m2");
  // different thickness
  std::vector<Wall> mixed = {W(0, 0, 5, 0, 0.2), W(5, 0, 5, 4, 0.4), W(5, 4, 0, 4, 0.2), W(0, 4, 0, 0, 0.2)};
  Zone zm;
  d8test::Check(MakeAutomaticZone("mixed", mixed, {0, 1, 2, 3}, zm) && Near(zm.area, 4.7 * 3.8), "zone: a 0.4 thick east wall leaves 4.7 x 3.8 = 17.86 m2");
  // wall order of the chain may start anywhere
  Zone zr;
  d8test::Check(MakeAutomaticZone("rot", mixed, {2, 3, 0, 1}, zr) && Near(zr.area, 4.7 * 3.8), "zone: the chain may start at any wall");
  // L shape
  std::vector<Wall> ls = {W(0, 0, 6, 0, 0.2), W(6, 0, 6, 2, 0.2), W(6, 2, 3, 2, 0.2), W(3, 2, 3, 5, 0.2), W(3, 5, 0, 5, 0.2), W(0, 5, 0, 0, 0.2)};
  Zone zl;
  d8test::Check(MakeAutomaticZone("L", ls, {0, 1, 2, 3, 4, 5}, zl) && zl.boundary.size() == 6 && Near(zl.area, 18.84) && Near(zl.boundary[2].x, 2.9) && Near(zl.boundary[2].y, 1.9), "zone: the L shaped room encloses 18.84 m2 (reflex corner at (2.9, 1.9))");
  // refusals
  Zone junk;
  d8test::Check(!MakeAutomaticZone("a", walls, {0, 1}, junk) && !MakeAutomaticZone("a", walls, {0, 1, 2, 9}, junk) && !MakeAutomaticZone("a", walls, {0, 1, 2, -1}, junk) && !MakeAutomaticZone("a", walls, {}, junk), "zone: fewer than three walls and wall indices out of range are refused");
  std::vector<Wall> degenerate = walls;
  degenerate[2] = W(1, 1, 1, 1, 0.2);
  d8test::Check(!MakeAutomaticZone("a", degenerate, {0, 1, 2, 3}, junk), "zone: a zero length wall is refused");
  // failure after the update keeps the old numbers
  std::vector<Wall> broken = walls;
  broken[2] = W(6, 4, 6, 0, 0.2);  // parallel to wall 1
  const double old_area = zones[0].area;
  const ZoneUpdate bad = UpdateZones(zones, broken);
  d8test::Check(bad.updated == 0 && bad.failed == 1 && bad.manual == 1 && bad.failed_index == std::vector<int>({0}) && Near(zones[0].area, old_area) && Near(zones[0].boundary[1].x, 5.9), "zone: a chain whose neighbours become parallel fails to update and keeps its boundary and area");
  // an automatic zone pointing at a removed wall fails as well
  const ZoneUpdate gone = UpdateZones(zones, std::vector<Wall>(walls.begin(), walls.begin() + 2));
  d8test::Check(gone.failed == 1 && gone.updated == 0, "zone: an automatic zone whose wall no longer exists fails to update");
  std::vector<Zone> empty_zones;
  d8test::Check(UpdateZones(empty_zones, walls).updated == 0 && Near(PolygonArea({{0, 0}, {4, 0}, {4, 3}}), 6.0) && Near(PolygonArea({{0, 0}, {0, 3}, {4, 0}}), 6.0), "zone: polygon area is the absolute shoelace area (3-4-5 triangle 6 either way)");
}

MorphMesh Cube(double sx, double sy, double sz) {
  MorphMesh m;
  const double v[8][3] = {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}, {0, 0, 1}, {1, 0, 1}, {1, 1, 1}, {0, 1, 1}};
  for (const auto& p : v) m.vertices.push_back({p[0] * sx, p[1] * sy, p[2] * sz});
  m.faces = {{0, 3, 2, 1}, {4, 5, 6, 7}, {0, 1, 5, 4}, {3, 7, 6, 2}, {0, 4, 7, 3}, {1, 2, 6, 5}};
  return m;
}

// D8-ARCHICAD-TOOLBOX-0124. Unit cube (6 quads, outward): 12 edges each in two faces: solid, volume 1; scaled 2 x 3 x 4: volume 24. Tetrahedron (0,0,0) (1,0,0) (0,1,0) (0,0,1): 6 edges, volume 1/6.
// Cube without its top face: the four top edges (4,5) (5,6) (6,7) (4,7) are used once: not solid, volume 0; solidify adds one cap and restores volume 1 and 12 edges in two faces each.
// Both top and bottom missing: two loops, both capped. A face listed twice: its edges are used three times: offending (counts 3), not repairable. Two triangles that touch at one vertex: not repairable.
D8_EXTRA_TEST(Sq24ArchMorphSolidCheck) {
  const MorphMesh cube = Cube(1, 1, 1);
  const SolidReport r = CheckSolid(cube);
  d8test::Check(r.valid_input && r.solid && r.edge_count == 12 && r.offending_edges.empty() && Near(MorphVolume(cube), 1.0), "morph: the unit cube is solid with 12 edges, none offending, volume 1");
  d8test::Check(Near(MorphVolume(Cube(2, 3, 4)), 24.0), "morph: a 2 x 3 x 4 box has volume 24");
  MorphMesh tet;
  tet.vertices = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
  tet.faces = {{0, 2, 1}, {0, 1, 3}, {0, 3, 2}, {1, 2, 3}};
  const SolidReport tr = CheckSolid(tet);
  d8test::Check(tr.solid && tr.edge_count == 6 && Near(MorphVolume(tet), 1.0 / 6.0), "morph: the tetrahedron is solid with 6 edges and volume 1/6");
  MorphMesh inward = cube;
  for (auto& f : inward.faces) std::reverse(f.begin(), f.end());
  d8test::Check(Near(MorphVolume(inward), 1.0), "morph: faces wound inward still give volume 1 (absolute value)");
  MorphMesh open = cube;
  open.faces.erase(open.faces.begin() + 1);  // remove the top face {4,5,6,7}
  const SolidReport o = CheckSolid(open);
  d8test::Check(o.valid_input && !o.solid && o.edge_count == 12 && o.offending_edges.size() == 4 && o.offending_face_counts == std::vector<int>({1, 1, 1, 1}), "morph: the cube without its top has 4 offending edges, each in one face");
  bool has[4] = {false, false, false, false};
  for (const auto& e : o.offending_edges) {
    if (e == std::make_pair(4, 5)) has[0] = true;
    if (e == std::make_pair(5, 6)) has[1] = true;
    if (e == std::make_pair(6, 7)) has[2] = true;
    if (e == std::make_pair(4, 7)) has[3] = true;
  }
  d8test::Check(has[0] && has[1] && has[2] && has[3] && MorphVolume(open) == 0.0, "morph: the offending edges are the four top edges (4,5) (5,6) (6,7) (4,7); a non-solid morph has volume 0");
  d8test::Check(Solidify(open) && open.faces.size() == 6 && open.faces.back().size() == 4, "morph: solidify adds one four-sided cap");
  const SolidReport fixed = CheckSolid(open);
  d8test::Check(fixed.solid && fixed.edge_count == 12 && fixed.offending_edges.empty() && Near(MorphVolume(open), 1.0), "morph: after solidify the cube is solid again, 12 edges in two faces each, volume 1");
  // the cap runs against the used direction: it is the top face wound outward (4 5 6 7), so the absolute volume is right and faces are consistent
  std::vector<int> cap = open.faces.back();
  bool ring = cap.size() == 4;
  for (int v : cap) ring = ring && (v >= 4 && v <= 7);
  d8test::Check(ring && cap[0] == 4 && cap[1] == 5 && cap[2] == 6 && cap[3] == 7, "morph: the cap is (4 5 6 7), opposite to the way the side faces use those edges");
  // tetrahedron missing its slanted face: triangle cap
  MorphMesh t3 = tet;
  t3.faces.pop_back();
  d8test::Check(!CheckSolid(t3).solid && CheckSolid(t3).offending_edges.size() == 3 && Solidify(t3) && t3.faces.size() == 4 && t3.faces.back().size() == 3 && Near(MorphVolume(t3), 1.0 / 6.0), "morph: a tetrahedron without one face has 3 free edges; the triangle cap restores volume 1/6");
  // two openings: top and bottom missing
  MorphMesh tube = cube;
  tube.faces.erase(tube.faces.begin() + 1);
  tube.faces.erase(tube.faces.begin());
  const SolidReport tb = CheckSolid(tube);
  d8test::Check(!tb.solid && tb.offending_edges.size() == 8 && Solidify(tube) && tube.faces.size() == 6 && CheckSolid(tube).solid && Near(MorphVolume(tube), 1.0), "morph: with top and bottom missing there are 8 free edges in two loops; both get a cap and the volume is 1");
  // adjacent faces missing: one hexagonal loop
  MorphMesh two = cube;
  two.faces.erase(two.faces.begin() + 2);
  two.faces.erase(two.faces.begin() + 1);
  d8test::Check(!CheckSolid(two).solid && CheckSolid(two).offending_edges.size() == 6 && Solidify(two) && two.faces.size() == 5 && two.faces.back().size() == 6 && CheckSolid(two).solid, "morph: with top and front missing the six free edges close into one hexagonal cap");
  // a face used twice: edges in three faces
  MorphMesh dup = cube;
  dup.faces.push_back(dup.faces[1]);
  const SolidReport dr = CheckSolid(dup);
  d8test::Check(!dr.solid && dr.offending_edges.size() == 4 && dr.offending_face_counts == std::vector<int>({3, 3, 3, 3}), "morph: a face listed twice makes its four edges belong to three faces each");
  const size_t before = dup.faces.size();
  d8test::Check(!Solidify(dup) && dup.faces.size() == before, "morph: an edge in three faces cannot be repaired and the mesh is left unchanged");
  MorphMesh touch;
  touch.vertices = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {-1, 0, 0}, {0, -1, 0}};
  touch.faces = {{0, 1, 2}, {0, 3, 4}};
  d8test::Check(!CheckSolid(touch).solid && !Solidify(touch) && touch.faces.size() == 2, "morph: two triangles that meet at one vertex cannot be closed by a cap");
  // solid meshes need nothing; invalid meshes are reported
  MorphMesh solid = cube;
  d8test::Check(Solidify(solid) && solid.faces.size() == 6, "morph: solidify on a solid morph changes nothing");
  MorphMesh bad = cube;
  bad.faces.push_back({0, 1});
  MorphMesh badidx = cube;
  badidx.faces.push_back({0, 1, 99});
  MorphMesh none;
  d8test::Check(!CheckSolid(bad).valid_input && !CheckSolid(bad).solid && !CheckSolid(badidx).valid_input && !CheckSolid(none).valid_input && MorphVolume(bad) == 0.0 && !Solidify(bad) && !Solidify(badidx) && !Solidify(none), "morph: a face of two vertices, an index out of range and an empty mesh are invalid input");
}

// Further clauses. Rooms lower than 1 m: the default floor-to-floor is the tallest room, 0.5. Stale flags: a story that arrives with ground contact or a roof set keeps them only when its position
// says so (a middle story loses them; after splitting a single story, only the bottom has ground contact and only the top a roof). Messages. Three concurrent walls and nearly parallel neighbours
// do not close a zone. A face index equal to the vertex count is out of range.
D8_EXTRA_TEST(Sq24ArchFurtherClauses) {
  Story low;
  low.name = "low";
  low.rooms = {Room("a", Rect(2, 2), 0.5), Room("b", Rect(1, 1), 0.4)};
  low.multiplier = 3;
  const StoryProps lp = ComputeStory(low);
  d8test::Check(lp.ok && Near(lp.floor_to_floor, 0.5) && Near(lp.total_height, 1.5) && Near(lp.floor_area, 5.0) && Near(lp.volume, 2.0 * 0.5 * 2 + 0.4), "story: rooms 0.5 and 0.4 high: floor-to-floor 0.5, three floors 1.5 m, area 5, volume 2.4");
  Story stale;
  stale.name = "s";
  stale.rooms = {Room("r", Rect(5, 4), 3.0)};
  stale.multiplier = 6;
  stale.ground_contact = true;
  stale.roof_exposed = true;
  const std::vector<Story> sp = SplitEndStories({stale});
  d8test::Check(sp.size() == 3 && sp[0].ground_contact && !sp[0].roof_exposed && !sp[1].ground_contact && !sp[1].roof_exposed && sp[1].multiplier == 4 && !sp[2].ground_contact && sp[2].roof_exposed, "split: stale flags on the input do not leak: bottom ground only, middle none, top roof only");
  Story a = stale, b = stale, c = stale;
  a.name = "A"; a.multiplier = 1; a.ground_contact = false; a.roof_exposed = true;
  b.name = "B"; b.multiplier = 5;
  c.name = "C"; c.multiplier = 1; c.ground_contact = true; c.roof_exposed = false;
  const std::vector<Story> three = SplitEndStories({a, b, c});
  d8test::Check(three.size() == 3 && three[0].ground_contact && !three[0].roof_exposed && !three[1].ground_contact && !three[1].roof_exposed && three[1].multiplier == 5 && !three[2].ground_contact && three[2].roof_exposed, "split: flags follow the position: first story ground, last story roof, a middle story neither, whatever the input said");
  d8test::Check(ComputeBuilding({}).error.find("no stories") != std::string::npos, "building: the refusal of an empty building says so");
  d8test::Check(LayOutRailing({1.0}, RailMode::FixedDivisions, 0.0, 0, false).error.find("division") != std::string::npos && LayOutRailing({}, RailMode::Stretch, 1.0, 0, false).error.find("segment") != std::string::npos && LayOutRailing({1.0, -1.0}, RailMode::Stretch, 1.0, 0, false).error.find("length") != std::string::npos && LayOutRailing({1.0}, RailMode::Stretch, 0.0, 0, false).error.find("pattern") != std::string::npos, "railing: each refusal says what is wrong (division, segments, length, pattern)");
  // three concurrent walls: W0 (0,0)-(4,0), W1 (4,0)-(4,3), W2 (4,0)-(0,3) meet in one point, so the chain has a segment of length 0
  std::vector<Wall> walls = {W(0, 0, 4, 0, 0.2), W(4, 0, 4, 3, 0.2), W(4, 0, 0, 3, 0.2), W(0, 3, 0, 0, 0.2)};
  Zone z;
  d8test::Check(!MakeAutomaticZone("c", walls, {0, 1, 2, 3}, z), "zone: three walls through one point leave a zero length side: refused");
  // nearly parallel neighbours: W0 along x, 100 long; W1 turned by 1e-13 rad, 1 long: refused
  const double eps_angle = 1e-13;
  std::vector<Wall> near_par = {W(0, 0, 100, 0, 0.2), W(100, 0, 100 + std::cos(eps_angle), std::sin(eps_angle), 0.2), W(100 + std::cos(eps_angle), std::sin(eps_angle), 100, 50, 0.2), W(100, 50, 0, 50, 0.2), W(0, 50, 0, 0, 0.2)};
  d8test::Check(!MakeAutomaticZone("n", near_par, {0, 1, 2, 3, 4}, z), "zone: neighbouring walls 1e-13 rad off parallel count as parallel and do not close");
  // face index equal to the vertex count
  MorphMesh cube = Cube(1, 1, 1);
  MorphMesh edge = cube;
  edge.faces.push_back({0, 1, 8});
  MorphMesh neg = cube;
  neg.faces.push_back({0, 1, -1});
  d8test::Check(!CheckSolid(edge).valid_input && !Solidify(edge) && !CheckSolid(neg).valid_input && CheckSolid(cube).valid_input, "morph: a vertex index equal to the vertex count (8) or -1 is invalid input");
}

// Messages and fields that the earlier checks left open; zones away from the origin, very small zones in either direction, a manual zone before an automatic one; a hexagonal cap's volume.
// Rooms: refusal messages name the problem. Segment lengths are kept. Zone names are kept. A room 10 m east and 20 m north of the origin is shifted copy of the first: same area 18.24.
// Small zone: centre lines of a 0.5 x 0.4 room with 0.02 walls: inner face 0.48 x 0.38 = 0.1824, counter-clockwise and clockwise.
D8_EXTRA_TEST(Sq24ArchMessagesNamesAndSmallZones) {
  d8test::Check(ComputeRoom(Room("x", {{0, 0}, {1, 0}}, 3.0)).error.find("three") != std::string::npos && ComputeRoom(Room("x", Rect(5, 4), 0.0)).error.find("height") != std::string::npos && ComputeRoom(Room("x", {{0, 0}, {1, 1}, {2, 2}}, 3.0)).error.find("no area") != std::string::npos && !ComputeRoom(Room("x", {{0, 0}, {1, 1}, {2, 2}}, 3.0)).ok && ComputeRoom(Room("x", {{0, 0}, {1, 1}, {2, 2}}, 3.0)).area == 0.0, "room: refusals name the problem (three vertices, height, no area)");
  Story s;
  s.rooms = {Room("a", Rect(5, 4), 3.0)};
  s.multiplier = 0;
  const StoryProps a = ComputeStory(s);
  s.multiplier = 2;
  s.floor_to_floor = -2.0;
  const StoryProps b = ComputeStory(s);
  s.floor_to_floor = 2.5;
  const StoryProps c = ComputeStory(s);
  d8test::Check(a.error.find("multiplier") != std::string::npos && b.error.find("negative") != std::string::npos && c.error.find("below the tallest") != std::string::npos && !a.ok && !b.ok && !c.ok, "story: refusals name the problem (multiplier, negative floor-to-floor, below the tallest room)");
  const RailLayout r = LayOutRailing({5.0, 3.0}, RailMode::FixedLength, 1.2, 0, false);
  d8test::Check(r.ok && r.segments.size() == 2 && Near(r.segments[0].length, 5.0) && Near(r.segments[1].length, 3.0), "railing: each segment reports its length");
  std::vector<Wall> farWalls = {W(10, 20, 15, 20, 0.2), W(15, 20, 15, 24, 0.2), W(15, 24, 10, 24, 0.2), W(10, 24, 10, 20, 0.2)};
  Zone z;
  d8test::Check(MakeAutomaticZone("far room", farWalls, {0, 1, 2, 3}, z) && z.name == "far room" && Near(z.area, 18.24) && Near(z.boundary[0].x, 14.9) && Near(z.boundary[0].y, 20.1) && Near(z.boundary[2].x, 10.1) && Near(z.boundary[2].y, 23.9), "zone: a room 10 east and 20 north of the origin has the same area 18.24 and corners shifted by (10, 20); the name is kept");
  std::vector<Wall> small_ccw = {W(0, 0, 0.5, 0, 0.02), W(0.5, 0, 0.5, 0.4, 0.02), W(0.5, 0.4, 0, 0.4, 0.02), W(0, 0.4, 0, 0, 0.02)};
  std::vector<Wall> small_cw = {W(0, 0, 0, 0.4, 0.02), W(0, 0.4, 0.5, 0.4, 0.02), W(0.5, 0.4, 0.5, 0, 0.02), W(0.5, 0, 0, 0, 0.02)};
  Zone zs, zc;
  d8test::Check(MakeAutomaticZone("s", small_ccw, {0, 1, 2, 3}, zs) && Near(zs.area, 0.1824) && MakeAutomaticZone("c", small_cw, {0, 1, 2, 3}, zc) && Near(zc.area, 0.1824), "zone: a 0.5 x 0.4 room with 0.02 walls encloses 0.1824 m2 in either direction");
  const Zone manual = MakeManualZone("manual first", Rect(5, 4));
  Zone autoz;
  std::vector<Wall> walls = {W(0, 0, 5, 0, 0.2), W(5, 0, 5, 4, 0.2), W(5, 4, 0, 4, 0.2), W(0, 4, 0, 0, 0.2)};
  MakeAutomaticZone("auto second", walls, {0, 1, 2, 3}, autoz);
  walls[1] = W(7, 0, 7, 4, 0.2);
  std::vector<Zone> zones = {manual, autoz, manual};
  const ZoneUpdate u = UpdateZones(zones, walls);
  d8test::Check(u.updated == 1 && u.manual == 2 && u.updated_index == std::vector<int>({1}) && u.manual_index == std::vector<int>({0, 2}) && Near(zones[1].area, 6.8 * 3.8) && zones[1].name == "auto second", "zone: a manual zone before the automatic one does not stop the update (6.8 x 3.8 = 25.84 m2); both manual zones are reported");
  // the volume of a cube with a hexagonal cap: top and front removed then solidified: faces fan around their own centroids; the box volume 1 minus nothing: the hexagon (0 1 5 6 7 4) lies on a bent surface, so only check it is positive and finite
  MorphMesh two = Cube(1, 1, 1);
  two.faces.erase(two.faces.begin() + 2);
  two.faces.erase(two.faces.begin() + 1);
  Solidify(two);
  const double v = MorphVolume(two);
  d8test::Check(v > 0.5 && v < 1.0 && CheckSolid(two).solid, "morph: the cube closed with a bent hexagonal cap has a volume below 1 and above 0.5");
  MorphMesh bad = Cube(1, 1, 1);
  bad.faces.push_back({0, 1, 99});
  d8test::Check(!CheckSolid(bad).solid && CheckSolid(bad).edge_count == 0 && CheckSolid(bad).offending_edges.empty() && MorphVolume(bad) == 0.0, "morph: invalid input reports no edges and volume 0");
  MorphMesh none;
  d8test::Check(!CheckSolid(none).valid_input && !CheckSolid(none).solid && CheckSolid(none).edge_count == 0, "morph: an empty mesh is invalid input without edges");
}
}  // namespace
