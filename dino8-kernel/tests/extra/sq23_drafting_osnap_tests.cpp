// SQ23 drafting: the typed object-snap keywords END and INT, and NONE for one pick (cad2d_sq14_snap.h: ParseOsnapKeywords, OverrideSnap, PickSnapMask).
// Rows: D8-AUTOCAD-CENSUS-1330 (END, typed keyword for endpoint), D8-AUTOCAD-CENSUS-1335 (INT, typed keyword for intersection), D8-AUTOCAD-CENSUS-1329 (snap to None: turns
// off object snaps for one pick).
// Oracle: plane geometry worked out by hand in the comments (ends of a segment or arc, the crossing of two lines, the points where a line meets a circle, the points where two
// circles meet at distance d: a = (r1^2 - r2^2 + d^2) / (2 d), h = sqrt(r1^2 - a^2)); an object is under the pick when its outline is within the aperture of the pick (the edge counts).
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_sq14_snap.h"
#include "test_registry.h"

namespace {
namespace c2 = dino8::kernel::cad2d;
namespace sv = dino8::kernel::cad2d::sv;
using c2::P2;
using namespace dino8::kernel::cad2d::sq14;

bool Near(double a, double b, double t = 1e-9) { return std::fabs(a - b) <= t; }
bool NearP(P2 p, double x, double y, double t = 1e-9) { return Near(p.x, x, t) && Near(p.y, y, t); }
const double kD = 3.14159265358979323846 / 180;

void Hit(const char* what, const std::string& kw, const SnapScene& sc, double px, double py, double ap, double ex, double ey) {
  P2 o{-777, -777};
  const bool ok = OverrideSnap(kw, sc, {px, py}, {0, 0}, ap, o);
  d8test::Check(ok && NearP(o, ex, ey), (std::string(what) + " [" + kw + "]").c_str());
}
void Miss(const char* what, const std::string& kw, const SnapScene& sc, double px, double py, double ap) {
  P2 o{-777, -777};
  const bool ok = OverrideSnap(kw, sc, {px, py}, {0, 0}, ap, o);
  d8test::Check(!ok && NearP(o, -777, -777), (std::string(what) + " [" + kw + "]").c_str());
}
bool Parses(const std::string& text, int mask, bool none = false) {
  OsnapKeywords k;
  k.mask = -5;
  return ParseOsnapKeywords(text, k) && k.mask == mask && !k.quick && k.none == none;
}
bool Refused(const std::string& text) {
  OsnapKeywords k;
  k.mask = 4242;
  return !ParseOsnapKeywords(text, k) && k.mask == 4242;
}
SnapArc Arc(double cx, double cy, double r, double a0, double sweep) {
  SnapArc a;
  a.c = {cx, cy};
  a.r = r;
  a.a0_deg = a0;
  a.sweep_deg = sweep;
  return a;
}

// END: the end points of what is under the pick.
D8_EXTRA_TEST(Sq23OsnapKeywordEnd) {
  d8test::Check(Parses("END", 1) && Parses("end", 1) && Parses("ENDP", 1) && Parses("endpoint", 1) && Parses("  End ", 1) && Parses("END,END", 1) && Parses("END,MID", 3) && Parses("per,end", 129),
                "END, end, ENDP, endpoint and ' End ' are the endpoint snap (bit 1); END,MID is 3");
  d8test::Check(Refused("EN") && Refused("ENDX") && Refused("ENDPOINTS") && Refused("END,") && Refused("END,NONE") && Refused("") && Parses("END", 1) && !Parses("MID", 1) && !Parses("CEN", 1),
                "EN, ENDX, ENDPOINTS, a trailing comma, END,NONE and an empty text are refused; MID and CEN are not END");
  SnapScene sc;
  // S0 (0,0)-(10,0), S1 (20,0)-(20,6), a point-sized segment Z at (30,30), arc A about (50,30) radius 5 from 30 to 150 degrees, circle C about (80,0) radius 3, node N (200,200),
  // closed triangle T (100,0) (110,0) (105,8) and open polyline O (300,0) (310,0) (310,10).
  sc.segs = {{{0, 0}, {10, 0}}, {{20, 0}, {20, 6}}, {{30, 30}, {30, 30}}};
  sc.arcs = {Arc(50, 30, 5, 30, 120), Arc(80, 0, 3, 0, 360)};
  sc.nodes = {{200, 200}};
  sc.polys = {{{{100, 0}, {110, 0}, {105, 8}}, true}, {{{300, 0}, {310, 0}, {310, 10}}, false}};
  // A segment: a pick over its start gives the start, over its end the end, over the middle the nearer end (4 against 6: the start).
  Hit("a pick near the start of S0", "END", sc, 0.5, 0.2, 1, 0, 0);
  Hit("a pick near the end of S0", "END", sc, 9.2, 0.3, 1, 10, 0);
  Hit("a pick 4 from the start and 6 from the end gives the start", "END", sc, 4, 0, 0.1, 0, 0);
  Hit("a pick 6 from the start and 4 from the end gives the end", "END", sc, 6, 0, 0.1, 10, 0);
  Hit("a vertical segment: near the top", "END", sc, 20.3, 5.5, 0.5, 20, 6);
  Hit("a vertical segment: near the bottom", "END", sc, 20.3, 0.4, 0.5, 20, 0);
  // The aperture: a pick exactly 1 above the segment is under it, just beyond is not; a pick beyond the end is measured to the end.
  Hit("a pick exactly one aperture above S0", "END", sc, 0, 1, 1, 0, 0);
  Miss("a pick just beyond the aperture", "END", sc, 0, 1, 0.999);
  Hit("a pick 2 beyond the end of S0, aperture 2", "END", sc, 12, 0, 2, 10, 0);
  Miss("the same with aperture 1.9", "END", sc, 12, 0, 1.9);
  Miss("a pick over nothing", "END", sc, 500, 500, 5);
  // Two objects under the pick: the nearest end of either, S0 ends at (10,0) and S3 starts at (10.5,0): pick (10.3,0.1) is 0.316 from (10,0) and 0.224 from (10.5,0).
  SnapScene two;
  two.segs = {{{0, 0}, {10, 0}}, {{10.5, 0}, {14, 3}}};
  Hit("two ends near the pick: the nearer, (10.5,0)", "END", two, 10.3, 0.1, 1, 10.5, 0);
  Hit("the other way round: pick (10.1,0.1) is nearer to (10,0)", "END", two, 10.1, 0.1, 1, 10, 0);
  // A segment of no length has its point as both ends.
  Hit("a zero-length segment", "END", sc, 30.2, 30.1, 0.5, 30, 30);
  // An arc: its two ends at 30 and 150 degrees; a pick at 40 degrees gives the start, at 140 degrees the end.
  Hit("arc A, pick at 40 degrees: the start at 30", "END", sc, 50 + 5 * std::cos(40 * kD), 30 + 5 * std::sin(40 * kD), 0.01, 50 + 5 * std::cos(30 * kD), 30 + 5 * std::sin(30 * kD));
  Hit("arc A, pick at 140 degrees: the end at 150", "END", sc, 50 + 5 * std::cos(140 * kD), 30 + 5 * std::sin(140 * kD), 0.01, 50 + 5 * std::cos(150 * kD), 30 + 5 * std::sin(150 * kD));
  Hit("arc A, pick at 91 degrees: the end at 150 is nearer than the start at 30? 59 against 61 degrees of arc: the end", "END", sc, 50 + 5 * std::cos(91 * kD), 30 + 5 * std::sin(91 * kD), 0.01,
      50 + 5 * std::cos(150 * kD), 30 + 5 * std::sin(150 * kD));
  // A full circle has no end point.
  Miss("a full circle has no end", "END", sc, 83, 0, 0.01);
  // A node is not an end.
  Miss("a node is no end", "END", sc, 200, 200, 1);
  // A closed polyline: every vertex; a pick near the apex (105,8) gives the apex, near (100,0) that corner, near (110,0) that one.
  Hit("triangle: the apex", "END", sc, 105.2, 7.5, 0.6, 105, 8);
  Hit("triangle: the left corner", "END", sc, 100.3, 0.2, 0.5, 100, 0);
  Hit("triangle: the right corner", "END", sc, 109.8, 0.3, 0.5, 110, 0);
  Hit("triangle: a pick over the middle of the base gives the nearer corner (4.5 against 5.5)", "END", sc, 104.5, 0, 0.1, 100, 0);
  // An open polyline: all its vertices too, the middle one as well: (310,0).
  Hit("open polyline: the middle vertex", "END", sc, 309.8, 0.2, 0.5, 310, 0);
  Hit("open polyline: the far end", "END", sc, 310.2, 9.7, 0.5, 310, 10);
  // Not the middle or the centre: with MID the same pick gives the middle.
  Hit("negative control: MID over S0 gives (5,0), END (0,0)", "MID", sc, 4, 0, 0.1, 5, 0);
  Hit("both modes END,MID: the nearer of end and middle", "END,MID", sc, 4.2, 0, 0.1, 5, 0);
  Hit("both modes: pick 0.8 from the start", "END,MID", sc, 0.8, 0, 0.1, 0, 0);
}

// INT: the crossings of two objects under the pick.
D8_EXTRA_TEST(Sq23OsnapKeywordInt) {
  d8test::Check(Parses("INT", 32) && Parses("int", 32) && Parses("INTE", 32) && Parses("intersection", 32) && Parses("  Int ", 32) && Parses("INT,END", 33) && Parses("INT,INT", 32) && Parses("per,int", 160),
                "INT, int, INTE, intersection and ' Int ' are the intersection snap (bit 32); INT,END is 33");
  d8test::Check(Refused("IN") && Refused("INTX") && Refused("INTERSECTIONS") && Refused("INT,") && Refused("INT,NONE") && Parses("INS", 64) && Parses("APP", 2048) && !Parses("INS", 32) && !Parses("APP", 32),
                "IN, INTX, INTERSECTIONS and INT,NONE are refused; INS is insertion and APP apparent intersection, not INT");
  SnapScene sc;
  // L1 (0,0)-(10,10) and L2 (0,10)-(10,0) cross at (5,5). L3 (20,0)-(20,10) and L4 (15,5)-(25,5) cross at (20,5). L5 (30,0)-(40,0) and L6 (30,1)-(40,1) are parallel.
  // L7 (50,0)-(60,0) and L8 (60,0)-(60,10) meet at their ends (60,0). L9 (70,0)-(80,0) and L10 (75,5)-(75,10) would cross at (75,0) only when extended.
  sc.segs = {{{0, 0}, {10, 10}}, {{0, 10}, {10, 0}}, {{20, 0}, {20, 10}}, {{15, 5}, {25, 5}}, {{30, 0}, {40, 0}}, {{30, 1}, {40, 1}}, {{50, 0}, {60, 0}}, {{60, 0}, {60, 10}}, {{70, 0}, {80, 0}}, {{75, 5}, {75, 10}}};
  Hit("two lines crossing in their middles", "INT", sc, 5.2, 5.1, 0.5, 5, 5);
  Hit("a vertical and a horizontal line", "INT", sc, 19.8, 5.3, 0.5, 20, 5);
  // The two objects have to be under the pick: (5,5.3) is 0.212 from both lines (aperture 0.4 hits, 0.2 does not); (1,1) is on L1 but 5.66 from L2.
  Hit("both lines 0.212 from the pick, aperture 0.4", "INT", sc, 5, 5.3, 0.4, 5, 5);
  Miss("aperture 0.2 reaches neither line", "INT", sc, 5, 5.3, 0.2);
  Miss("a pick on L1 far from L2", "INT", sc, 1, 1, 0.5);
  Hit("a pick right on the crossing with aperture 0", "INT", sc, 5, 5, 0, 5, 5);
  // Parallel lines never cross.
  Miss("parallel lines", "INT", sc, 35, 0.5, 1);
  // Two segments on one line that overlap ((0,0)-(10,0) and (5,0)-(15,0)) have no single crossing: nothing is found, also with the Quick modifier.
  SnapScene ov;
  ov.segs = {{{0, 0}, {10, 0}}, {{5, 0}, {15, 0}}};
  Miss("overlapping segments on one line", "INT", ov, 7, 0, 1);
  Miss("overlapping segments on one line, Quick", "QUI,INT", ov, 7, 0, 1);
  Hit("two crossing segments with Quick give their crossing", "QUI,INT", sc, 5.2, 5.1, 0.5, 5, 5);
  // Lines that meet at their ends: the end is a crossing (ends included).
  Hit("two segments that meet at an end", "INT", sc, 60.1, 0.1, 0.5, 60, 0);
  // Lines that only cross when extended do not give a point.
  Miss("segments that would cross if extended", "INT", sc, 75, 2.5, 3);
  // One line alone has no intersection, not even at its end.
  Miss("a single line", "INT", sc, 0, 0, 0.5);
  // A line and a circle: C about (100,0) radius 5, S (90,0)-(110,0): crossings (95,0) and (105,0); the pick chooses the nearer.
  SnapScene c;
  c.segs = {{{90, 0}, {110, 0}}};
  c.arcs = {Arc(100, 0, 5, 0, 360)};
  Hit("line and circle: the left crossing", "INT", c, 94.5, 0.2, 1, 95, 0);
  Hit("line and circle: the right crossing", "INT", c, 105.3, 0, 1, 105, 0);
  // A short line that stops before the circle: (90,0)-(98,0) meets it only at (95,0).
  SnapScene c2;
  c2.segs = {{{90, 0}, {98, 0}}};
  c2.arcs = {Arc(100, 0, 5, 0, 360)};
  Hit("a short line: the crossing inside it", "INT", c2, 96, 0, 2, 95, 0);
  Miss("a short line: the right crossing of the circle is beyond the end of the line", "INT", c2, 105, 0, 0.5);
  // Tangent: y = 5 from (95,5) to (105,5) touches the circle at (100,5): one point.
  SnapScene t;
  t.segs = {{{95, 5}, {105, 5}}};
  t.arcs = {Arc(100, 0, 5, 0, 360)};
  Hit("a tangent line touches the circle in one point", "INT", t, 100.2, 5.1, 0.5, 100, 5);
  // A line that misses the circle: y = 6.
  SnapScene m;
  m.segs = {{{95, 6}, {105, 6}}};
  m.arcs = {Arc(100, 0, 5, 0, 360)};
  Miss("a line above the circle", "INT", m, 100, 5.5, 1);
  // A partial arc: radius 10 about the origin from 0 to 90 degrees and the line y = 5 from (-5,5) to (15,5): x = +-sqrt(75) = +-8.660254; only +8.66 (30 degrees) is on the arc.
  SnapScene a;
  a.segs = {{{-15, 5}, {15, 5}}};
  a.arcs = {Arc(0, 0, 10, 0, 90)};
  Hit("an arc and a line: the point inside the sweep", "INT", a, 8.5, 5, 0.5, std::sqrt(75.0), 5);
  Miss("the other point of the circle (150 degrees) is not on the arc", "INT", a, -8.66, 5, 0.5);
  // With a wide aperture the pick (-3,5) is over the line and (through the arc's end (0,10), 5.83 away) over the arc: the point at 150 degrees (-8.66,5) is nearer (5.66 away) but
  // outside the sweep, so the point inside the sweep, (8.66,5), is the one.
  Hit("a wide aperture: the nearer point is off the arc, so the other one is found", "INT", a, -3, 5, 10, std::sqrt(75.0), 5);
  // Two circles: radius 5 about (0,0) and about (6,0) meet at (3,4) and (3,-4) (a = 3, h = 4).
  SnapScene cc;
  cc.arcs = {Arc(0, 0, 5, 0, 360), Arc(6, 0, 5, 0, 360)};
  Hit("two circles: the upper crossing", "INT", cc, 3, 3.5, 1, 3, 4);
  Hit("two circles: the lower crossing", "INT", cc, 3, -3.5, 1, 3, -4);
  // Circles of different radii: 5 about (0,0) and 3 about (6,0): a = (25 - 9 + 36) / 12 = 13/3 from the first centre, h = sqrt(25 - 169/9) = sqrt(56)/3 = 2.494438.
  SnapScene cu;
  cu.arcs = {Arc(0, 0, 5, 0, 360), Arc(6, 0, 3, 0, 360)};
  Hit("circles of radius 5 and 3: the upper crossing (13/3, sqrt 56 / 3)", "INT", cu, 4.3, 2.4, 1, 13.0 / 3, std::sqrt(56.0) / 3);
  Hit("circles of radius 5 and 3: the lower crossing", "INT", cu, 4.3, -2.4, 1, 13.0 / 3, -std::sqrt(56.0) / 3);
  // Two circles that just touch: radius 5 about (0,0) and (10,0) meet in (5,0) only. Circles apart or one inside the other do not meet.
  SnapScene tc;
  tc.arcs = {Arc(0, 0, 5, 0, 360), Arc(10, 0, 5, 0, 360)};
  Hit("two circles that touch", "INT", tc, 5, 0.2, 0.5, 5, 0);
  SnapScene ap;
  ap.arcs = {Arc(0, 0, 5, 0, 360), Arc(11, 0, 5, 0, 360)};
  Miss("two circles that are apart", "INT", ap, 5.5, 0, 1);
  SnapScene in;
  in.arcs = {Arc(0, 0, 5, 0, 360), Arc(1, 0, 2, 0, 360)};
  Miss("a circle inside another", "INT", in, 3, 0, 5);
  // Two arcs: the circles about (0,0) and (6,0), the first only from 0 to 90 degrees: (3,4) is at 53.13 degrees (on it), (3,-4) at -53.13 (not).
  SnapScene aa;
  aa.arcs = {Arc(0, 0, 5, 0, 90), Arc(6, 0, 5, 0, 360)};
  Hit("two arcs: the crossing inside both", "INT", aa, 3, 4, 0.5, 3, 4);
  Miss("two arcs: the lower crossing is off the first arc", "INT", aa, 3, -4, 0.5);
  // Polyline sides: a closed triangle (200,0) (210,0) (205,8) and the vertical line x = 203 from y = -2 to y = 6: crossings with the base (203,0) and the left side (203,4.8).
  SnapScene p;
  p.polys = {{{{200, 0}, {210, 0}, {205, 8}}, true}};
  p.segs = {{{203, -2}, {203, 6}}};
  Hit("polyline: the crossing with the base side", "INT", p, 203.1, 0.2, 0.3, 203, 0);
  Hit("polyline: the crossing with the left side at (203, 4.8)", "INT", p, 203.1, 4.7, 0.3, 203, 4.8);
  // Two sides of one polyline never give a crossing: the vertex (210,0) of the triangle is not an intersection, and neither is the bow-tie's own crossing; two separate segments are.
  SnapScene v;
  v.polys = {{{{200, 0}, {210, 0}, {205, 8}}, true}};
  Miss("the vertex of a polyline is not an intersection", "INT", v, 210, 0, 0.5);
  SnapScene bt;
  bt.polys = {{{{300, 0}, {310, 10}, {310, 0}, {300, 10}}, false}};
  Miss("the sides of one polyline do not cross each other", "INT", bt, 305, 5, 0.5);
  SnapScene bs;
  bs.segs = {{{300, 0}, {310, 10}}, {{310, 0}, {300, 10}}};
  Hit("the same two sides as separate segments cross at (305,5)", "INT", bs, 305, 5.2, 0.5, 305, 5);
  // The other modes are unaffected: END,INT near the crossing of L7 and L8 gives their common end (60,0); with INT alone also (60,0); with END alone (60,0) from either.
  Hit("END,INT at an end that is also a crossing", "END,INT", sc, 60.1, 0.1, 0.5, 60, 0);
  Hit("negative control: END over L1 gives its end (0,0), not a crossing", "END", sc, 0.2, 0.1, 0.5, 0, 0);
  // A pick near a crossing but with the nearer END candidate: END,INT picks the nearest of both kinds: pick (5.1,5.1) gives the crossing (5,5) (0.14) rather than an end.
  Hit("END,INT: the nearest of ends and crossings", "END,INT", sc, 5.1, 5.1, 7.5, 5, 5);
}

// NONE: no object snap for one pick.
D8_EXTRA_TEST(Sq23OsnapNoneTurnsSnapsOffForOnePick) {
  d8test::Check(Parses("NONE", 0, true) && Parses("none", 0, true) && Parses("NON", 0, true) && Parses("  non ", 0, true), "NONE, none, NON and ' non ' are the none override");
  d8test::Check(Refused("NO") && Refused("NONEX") && Refused("NONE,END") && Refused("END,NONE") && Refused("NONE,NONE") && Refused("NONE,QUI") && Refused("NODE,NONE"), "NO, NONEX and NONE next to anything are refused");
  d8test::Check(Parses("NOD", 8) && !Parses("NOD", 0, true), "NOD is the node snap, not NONE");
  // Running snaps are endpoint + midpoint (3): without a typed word they are in force; the typed NONE gives no mode for that pick; a typed END replaces them.
  sv::Store s(false);
  s.SetNumber("OSMODE", 3);
  d8test::Check(PickSnapMask(s, "") == 3 && PickSnapMask(s, "   ") == 3, "no typed word: the running modes 3");
  d8test::Check(PickSnapMask(s, "NON") == 0 && PickSnapMask(s, "none") == 0 && PickSnapMask(s, " NONE ") == 0, "typed NONE: no mode");
  d8test::Check(PickSnapMask(s, "END") == 1 && PickSnapMask(s, "CEN,MID") == 6, "a typed list replaces the running modes for that pick");
  d8test::Check(PickSnapMask(s, "xyz") == -1 && PickSnapMask(s, "NONE,END") == -1, "a bad typed word is -1");
  // The pick after the typed NONE is back to the running modes: nothing was changed in the settings.
  d8test::Check(PickSnapMask(s, "NONE") == 0 && PickSnapMask(s, "") == 3 && static_cast<int>(s.Num("OSMODE")) == 3, "the next pick has the running modes again and OSMODE is still 3");
  // With every running snap suppressed (16384) the running mask is 0, but a typed word still works for its pick.
  s.SetNumber("OSMODE", 16384 + 3);
  d8test::Check(PickSnapMask(s, "") == 0 && PickSnapMask(s, "END") == 1 && PickSnapMask(s, "NONE") == 0, "running snaps suppressed: 0, but a typed END gives 1 and NONE 0");
  // The snap itself: with objects exactly under the pick the typed NONE finds nothing and leaves the point alone, while END does.
  SnapScene sc;
  sc.segs = {{{0, 0}, {10, 0}}};
  sc.arcs = {Arc(50, 0, 5, 0, 360)};
  sc.nodes = {{0, 0}};
  Miss("NONE over an end, a node and a circle", "NONE", sc, 0, 0, 5);
  Miss("NON over a circle", "NON", sc, 55, 0, 1);
  Hit("negative control: END at the same pick", "END", sc, 0, 0, 5, 0, 0);
  Hit("negative control: CEN at the circle", "CEN", sc, 55, 0, 1, 50, 0);
  Hit("negative control: NOD at the node", "NOD", sc, 0.1, 0, 0.5, 0, 0);
}

}  // namespace
