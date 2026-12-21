// SQ14 drafting: typed object-snap keywords (MID, CEN, QUA, PER, QUI), the centre of a closed shape, and the grid "major line every" setting
// (include/dino8/kernel/cad2d_sq14_snap.h and cad2d_sq11_snap.h). Every expected point is worked out on paper in the comment above its test from the
// closed form of the point (a middle, a centre of area, a quadrant, the foot of a perpendicular); none is read back from the code under test.
#include <cctype>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_sq11_snap.h"
#include "dino8/kernel/cad2d_sq14_snap.h"
#include "test_registry.h"

namespace {
namespace c2 = dino8::kernel::cad2d;
namespace sv = dino8::kernel::cad2d::sv;
using c2::P2;
using namespace dino8::kernel::cad2d::sq14;

bool Near(double a, double b, double t = 1e-9) { return std::fabs(a - b) <= t; }
bool NearP(P2 p, double x, double y, double t = 1e-9) { return Near(p.x, x, t) && Near(p.y, y, t); }

bool Snap(const std::string& kw, const SnapScene& sc, double px, double py, double ap, P2& out, double bx = 0, double by = 0) {
  return OverrideSnap(kw, sc, {px, py}, {bx, by}, ap, out);
}
std::string Lbl(const char* what, const std::string& kw, double px, double py, double ap) {
  char b[160];
  std::snprintf(b, sizeof b, "%s [%s at (%g,%g), aperture %g]", what, kw.c_str(), px, py, ap);
  return b;
}
// The pick (px,py) with the aperture finds exactly the point (ex,ey).
void Hit(const char* what, const std::string& kw, const SnapScene& sc, double px, double py, double ap, double ex, double ey, double bx = 0, double by = 0, double tol = 1e-9) {
  P2 o{-777, -777};
  const bool ok = Snap(kw, sc, px, py, ap, o, bx, by);
  d8test::Check(ok && NearP(o, ex, ey, tol), Lbl(what, kw, px, py, ap).c_str());
}
// The pick finds nothing and leaves the output alone.
void Miss(const char* what, const std::string& kw, const SnapScene& sc, double px, double py, double ap, double bx = 0, double by = 0) {
  P2 o{-777, -777};
  const bool ok = Snap(kw, sc, px, py, ap, o, bx, by);
  d8test::Check(!ok && NearP(o, -777, -777), Lbl(what, kw, px, py, ap).c_str());
}
// The keyword list parses to this mask / quick / none.
bool Parses(const std::string& text, int mask, bool quick = false, bool none = false) {
  OsnapKeywords k;
  k.mask = -5;
  return ParseOsnapKeywords(text, k) && k.mask == mask && k.quick == quick && k.none == none;
}
bool Refused(const std::string& text) {
  OsnapKeywords k;
  k.mask = 4242;
  return !ParseOsnapKeywords(text, k) && k.mask == 4242;
}
// The whole keyword table, written from the object-snap bit list (1 end, 2 mid, 4 centre, 8 node, 16 quadrant, 32 intersection, 64 insertion, 128 perpendicular, 256 tangent,
// 512 nearest, 2048 apparent intersection, 4096 extension, 8192 parallel): each keyword in full, cut to three letters, in other cases, with spaces; two letters, one letter too many,
// an empty item and a doubled comma are refused; Quick is no snap bit; NONE stands alone. Every keyword row runs it, so no keyword can be changed without that row noticing.
void CheckKeywordTable(const char* row) {
  struct E { const char* full; int bit; };
  const E table[13] = {{"ENDPOINT", 1},  {"MIDPOINT", 2},       {"CENTER", 4},    {"NODE", 8},        {"QUADRANT", 16},   {"INTERSECTION", 32}, {"INSERTION", 64},
                       {"PERPENDICULAR", 128}, {"TANGENT", 256}, {"NEAREST", 512}, {"APPARENT", 2048}, {"EXTENSION", 4096}, {"PARALLEL", 8192}};
  bool all = true;
  for (const E& e : table) {
    const std::string full = e.full, three = full.substr(0, 3);
    std::string lower = full;
    for (char& c : lower) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    all = all && Parses(full, e.bit) && Parses(three, e.bit) && Parses(lower, e.bit) && Parses("  " + three + " ", e.bit) && Parses(full.substr(0, full.size() - 1), e.bit) &&
          Refused(full.substr(0, 2)) && Refused(full + "S") && Refused(three.substr(0, 2) + "Z");
  }
  d8test::Check(all, (std::string(row) + ": all thirteen snap keywords: full, three letters, any case, spaces; two letters, a longer word and a wrong word refused").c_str());
  d8test::Check(Parses("QUI", 0, true) && Parses("quick", 0, true) && Parses("QUIC", 0, true) && Refused("QU") && Refused("QUICKS") && Parses("QUA", 16), (std::string(row) + ": QUI is the Quick modifier, QUA the quadrant").c_str());
  d8test::Check(Parses("NONE", 0, false, true) && Parses("non", 0, false, true) && Parses(" none ", 0, false, true), (std::string(row) + ": NONE alone clears every mode").c_str());
  d8test::Check(Refused("NONE,MID") && Refused("MID,NONE") && Refused("NONE,QUI") && Refused("NONE,NONE") && Refused("MID,") && Refused(",MID") && Refused("MID,,CEN") && Refused("") && Refused(","),
                (std::string(row) + ": NONE next to anything, an empty item and an empty list are refused").c_str());
  d8test::Check(Parses("MID,CEN", 6) && Parses("end, per ,QUA", 1 + 128 + 16) && Parses("MID,MID", 2) && Parses("QUI,MID", 2, true) && Parses("mid,quick", 2, true), (std::string(row) + ": lists add the bits").c_str());
}

// The scenes. Segments S0 (0,0)-(10,0), S1 (20,0)-(20,6), S2 (1,2)-(4,6), and the single point Z (30,30). Circle C about (50,50), radius 10. Arc A about (0,30), radius 5,
// from 30 to 150 degrees. Arc W about the origin, radius 4, from 300 to 60 degrees (across the X axis). Arc B about the origin, radius 3, from 60 to 300 degrees. Arc Q
// about the origin, radius 3, from 0 to 90 degrees. Ellipse E about (100,0), semi-axes 6 and 2, the long one pointing up (rotation 90): its point at the eccentric angle t is
// (100 - 2 sin t, 6 cos t). Closed L-shaped polygon P moved by (1000,2000).
SnapScene Segs() {
  SnapScene s;
  s.segs = {{{0, 0}, {10, 0}}, {{20, 0}, {20, 6}}, {{1, 2}, {4, 6}}, {{30, 30}, {30, 30}}};
  return s;
}
const double kD = 3.14159265358979323846 / 180;
double Cx(double c, double r, double deg) { return c + r * std::cos(deg * kD); }
double Sy(double c, double r, double deg) { return c + r * std::sin(deg * kD); }
SnapArc Arc(double cx, double cy, double r, double a0, double sweep) { SnapArc a; a.c = {cx, cy}; a.r = r; a.a0_deg = a0; a.sweep_deg = sweep; return a; }
// Ellipse F about (200,0), semi-axes 6 and 2, the long one turned 30 degrees: its point at the eccentric angle t.
double Fx(double t) { return 200 + 6 * std::cos(t * kD) * std::cos(30 * kD) - 2 * std::sin(t * kD) * std::sin(30 * kD); }
double Fy(double t) { return 6 * std::cos(t * kD) * std::sin(30 * kD) + 2 * std::sin(t * kD) * std::cos(30 * kD); }
double Ex(double t) { return 100 - 2 * std::sin(t * kD); }
double Ey(double t) { return 6 * std::cos(t * kD); }

// Code every snap row shares: the distance of a pick from a segment (at the middle, beyond either end, to either side), the choice of the nearer candidate and of the first for Quick, the
// middle of a slanted segment, and the end points of a partial arc. Segments R (0,0)-(10,0), T (0,10)-(10,10), P (20,2)-(23,6) (direction (0.6,0.8), middle (21.5,4)); arc A about (50,30),
// radius 5, 30 to 150 degrees. Pick (5,7), aperture 7: R is 7 away and T 3, the middles (5,0) and (5,10) are 7 and 3 from it -> (5,10); from (5,3): (5,0); Quick takes R first -> (5,0). A pick one unit
// beyond the end (23,6) along the line, (23.6,6.8), is 1 from P: aperture 1.001 hits, 0.99 not; likewise (19.4,1.2) before the start; 0.5 to the left of the middle, (21.1,4.3): aperture 0.501 hits, 0.49 not.
// END for the arc (only in the rows that have arcs): a pick at 40 degrees gives the start (at 30 degrees), at 140 degrees the end (at 150).
void PinSharedPaths(const char* row, bool with_arcs) {
  const std::string w = row;
  SnapScene sp;
  sp.segs = {{{0, 0}, {10, 0}}, {{0, 10}, {10, 10}}, {{20, 2}, {23, 6}}};
  if (with_arcs) sp.arcs = {Arc(50, 30, 5, 30, 120)};
  Hit((w + ": the nearer middle by distance in both coordinates").c_str(), "MID", sp, 5, 7, 7, 5, 10);
  Hit((w + ": and from below").c_str(), "MID", sp, 5, 3, 7, 5, 0);
  Hit((w + ": Quick takes the first found").c_str(), "QUI,MID", sp, 5, 7, 7, 5, 0);
  Hit((w + ": the middle of a slanted segment").c_str(), "MID", sp, 21.5, 4, 0.01, 21.5, 4);
  Hit((w + ": a pick beyond the end of a slanted segment, 1 away").c_str(), "MID", sp, 23.6, 6.8, 1.001, 21.5, 4);
  Miss((w + ": the same with aperture 0.99").c_str(), "MID", sp, 23.6, 6.8, 0.99);
  Hit((w + ": a pick before its start, 1 away").c_str(), "MID", sp, 19.4, 1.2, 1.001, 21.5, 4);
  Miss((w + ": the same with aperture 0.99").c_str(), "MID", sp, 19.4, 1.2, 0.99);
  Hit((w + ": a pick 0.5 beside its middle").c_str(), "MID", sp, 21.1, 4.3, 0.501, 21.5, 4);
  Miss((w + ": the same with aperture 0.49").c_str(), "MID", sp, 21.1, 4.3, 0.49);
  if (!with_arcs) return;
  Hit((w + ": END of a partial arc, pick at 40 degrees").c_str(), "END", sp, Cx(50, 5, 40), Sy(30, 5, 40), 0.01, Cx(50, 5, 30), Sy(30, 5, 30));
  Hit((w + ": END of a partial arc, pick at 140 degrees").c_str(), "END", sp, Cx(50, 5, 140), Sy(30, 5, 140), 0.01, Cx(50, 5, 150), Sy(30, 5, 150));
}

// D8-AUTOCAD-CENSUS-1331: "Dino 8 provides the Object snap keyword MID drafting aid: typed keyword for midpoint."
// Keyword: MID, mid, MIDP, MIDPOINT (spaces round it allowed) are the midpoint snap (bit 2, no other bit, no Quick); MI (two letters), MIX, MIDPOINTS, an empty item and a trailing
// comma are refused. "MID,CEN" is the bits 2 + 4 = 6.
// Midpoints on paper: S0 (5,0); S1 (20,3); S2 ((1+4)/2,(2+6)/2) = (2.5,4); the point Z (30,30).
//  pick (4,1) with aperture 1: S0 is 1 away (hit); S2's nearest point (1.6,2.8) is 3 away -> (5,0). Aperture 1 at (5,1) is the edge: hit; 0.999 no.
//  A pick beyond the end of a segment is as far from it as from the end point: (12,0) is 2 from S0, so aperture 2 hits and 1.9 does not; (20,8) is 2 from the end (20,6) of S1 -> (20,3).
//  pick on S2 at (2.5,4) -> (2.5,4); (0,2.5)... not near anything. Pick (15,0), aperture 5: S0 (5 away) and S1 (5 away) are both hit, their middles are 10 and sqrt(25+9)=5.83 away -> (20,3); aperture 4.9 -> none.
//  Tie: two segments (0,0)-(10,0) and (20,0)-(30,0), pick (15,0) -> middles (5,0) and (25,0) both 10 away -> the first of the list; the reversed list -> the other one.
//  The end snap on the same pick near (0,0) gives (0,0) not (5,0) (END (0,0),(10,0): 0.5 against 9.5). A segment of length 0 has its point as middle.
D8_EXTRA_TEST(Sq14OsnapKeywordMid) {
  CheckKeywordTable("MID");
  PinSharedPaths("MID", false);
  d8test::Check(Parses("mid", 2) && Parses("MIDP", 2) && Parses("midpoint", 2) && Parses("  Mid  ", 2) && Refused("MI") && Refused("MIX") && Refused("MIDPOINTS") && Refused("MID,") && Refused(""),
                "MID, mid, MIDP, midpoint, ' Mid ' are the midpoint snap; MI, MIX, MIDPOINTS, a trailing comma and an empty text are refused");
  const SnapScene sc = Segs();
  Hit("a pick over S0 snaps to its middle", "MID", sc, 4, 1, 1, 5, 0);
  Hit("a pick exactly one aperture from the segment is still over it", "mid", sc, 5, 1, 1, 5, 0);
  Miss("a pick just beyond the aperture finds nothing", "MID", sc, 5, 1, 0.999);
  Hit("the middle of the slanted segment (1,2)-(4,6)", "MID", sc, 2.5, 4, 0.01, 2.5, 4);
  Hit("a pick past the end of S0 is measured to the end point", "MID", sc, 12, 0, 2, 5, 0);
  Miss("just beyond that", "MID", sc, 12, 0, 1.9);
  Hit("a pick past the end of S1", "MID", sc, 20, 8, 2, 20, 3);
  Hit("a pick before the start of S0 (-1,-1) is sqrt2 from (0,0)", "MID", sc, -1, -1, 1.5, 5, 0);
  Miss("and not within 1.4", "MID", sc, -1, -1, 1.4);
  Hit("two segments under the aperture: the nearer middle (20,3) wins over (5,0)", "MID", sc, 15, 0, 5, 20, 3);
  Miss("aperture 4.9: neither segment is under the pick", "MID", sc, 15, 0, 4.9);
  Hit("a segment of length 0 is its own middle", "MID", sc, 30, 31, 1, 30, 30);
  Miss("nothing under the pick", "MID", sc, 300, 300, 5);
  Miss("NONE gives no snap", "NONE", sc, 4, 1, 1);
  Hit("negative control: END at the same place gives the end (0,0), not the middle", "END", sc, 0.5, 0, 1, 0, 0);
  SnapScene tie;
  tie.segs = {{{0, 0}, {10, 0}}, {{20, 0}, {30, 0}}};
  Hit("equal distances: the first middle of the list", "MID", tie, 15, 0, 5, 5, 0);
  Hit("Quick takes the first found as well", "QUI,MID", tie, 15, 0, 5, 5, 0);
  std::swap(tie.segs[0], tie.segs[1]);
  Hit("the reversed list gives the other one", "MID", tie, 15, 0, 5, 25, 0);
  Hit("Quick on the reversed list gives that one", "MID,QUICK", tie, 15, 0, 5, 25, 0);
  // Two segments one above the other, a pick between them nearer the upper one: the middles (5,0) and (5,10) are 7 and 3 from (5,7).
  SnapScene two;
  two.segs = {{{0, 0}, {10, 0}}, {{0, 10}, {10, 10}}};
  Hit("the nearer of two middles by distance in both coordinates: (5,10)", "MID", two, 5, 7, 7, 5, 10);
  Hit("and from below: (5,0)", "MID", two, 5, 3, 7, 5, 0);
  Hit("the middle of a segment is the same whatever the sign of the coordinates", "MID", two, -2, 11, 3, 5, 10);
}

// D8-AUTOCAD-CENSUS-1332: "Dino 8 provides the Object snap keyword CEN drafting aid: typed keyword for centre."
// Keyword: CEN, cen, CENT, CENTER are the centre snap (bit 4); CE and CENTERS are refused.
// Centres on paper: circle C (50,50); arc A (0,30) (the centre of the circle it lies on, not an end); arc W (0,0); ellipse E (100,0); the L-shaped polygon, by two rectangles 4 x 1
// (centre (2,0.5)) and 1 x 2 (centre (0.5,2)): ((4*2+2*0.5)/6, (4*0.5+2*2)/6) = (1.5,1), moved by (1000,2000) -> (1001.5,2001). The pick must be over the outline:
//  circle: picks on it at 0, 90 and 225 degrees; radially 0.5 off with aperture 0.5 is the edge (hit), 0.49 misses; the centre of the circle itself is 10 from the outline (miss).
//  arc A (30 to 150 degrees): picks at 30, 90 and 150 degrees (both ends and the middle); at 29 degrees the pick is 2 x 5 x sin(0.5 degrees) = 0.0873 from the end: aperture 0.05 misses, 0.1 hits;
//  at 270 degrees (the far side of its circle) it misses. Arc W (300 to 60 degrees, across the X axis): hit at 300, 0 and 60 degrees, miss at 180.
//  ellipse E: picks at eccentric angles 0, 30, 90, 180, 270; 0.5 above its top (100,6.5) misses with aperture 0.4 and hits with 0.6.
//  polygon: picks on each of its six edges (the closing edge x = 1000 included) -> (1001.5,2001); a pick inside, 0.5 from the nearest edge, with aperture 0.1 misses.
D8_EXTRA_TEST(Sq14OsnapKeywordCen) {
  CheckKeywordTable("CEN");
  PinSharedPaths("CEN", true);
  d8test::Check(Parses("CEN", 4) && Parses("cen", 4) && Parses("CENT", 4) && Parses("Center", 4) && Refused("CE") && Refused("CENTERS") && Refused("CNT"), "CEN, cen, CENT, Center are the centre snap; CE, CENTERS, CNT are refused");
  SnapScene sc;
  sc.arcs = {Arc(50, 50, 10, 0, 360), Arc(0, 30, 5, 30, 120), Arc(0, 0, 4, 300, 120)};
  sc.ellipses = {{{100, 0}, 6, 2, 90}, {{200, 0}, 6, 2, 30}};
  sc.polys = {{{{1000, 2000}, {1004, 2000}, {1004, 2001}, {1001, 2001}, {1001, 2003}, {1000, 2003}}, true}};
  Hit("circle, pick at 0 degrees", "CEN", sc, 60, 50, 0.01, 50, 50);
  Hit("circle, pick at 90 degrees", "CEN", sc, 50, 60, 0.01, 50, 50);
  Hit("circle, pick at 225 degrees", "CEN", sc, Cx(50, 10, 225), Sy(50, 10, 225), 0.01, 50, 50);
  Hit("circle, pick 0.5 outside with aperture 0.5", "CEN", sc, 60.5, 50, 0.5, 50, 50);
  Hit("circle, pick 0.5 inside with aperture 0.5", "CEN", sc, 59.5, 50, 0.5, 50, 50);
  Miss("circle, aperture 0.49", "CEN", sc, 60.5, 50, 0.49);
  Miss("circle, the centre itself is 10 from the outline", "CEN", sc, 50, 50, 5);
  Hit("arc A, pick at 90 degrees: the centre of its circle", "CEN", sc, 0, 35, 0.01, 0, 30);
  Hit("arc A, pick at its start (30 degrees)", "CEN", sc, Cx(0, 5, 30), Sy(30, 5, 30), 0.01, 0, 30);
  Hit("arc A, pick at its end (150 degrees)", "CEN", sc, Cx(0, 5, 150), Sy(30, 5, 150), 0.01, 0, 30);
  Miss("arc A, pick at 29 degrees with aperture 0.05: past the end", "CEN", sc, Cx(0, 5, 29), Sy(30, 5, 29), 0.05);
  Hit("arc A, the same pick with aperture 0.1: near the end point", "CEN", sc, Cx(0, 5, 29), Sy(30, 5, 29), 0.1, 0, 30);
  Miss("arc A, pick at 151 degrees with aperture 0.05", "CEN", sc, Cx(0, 5, 151), Sy(30, 5, 151), 0.05);
  Miss("arc A, pick on the far side of its circle (270 degrees)", "CEN", sc, 0, 25, 1);
  Hit("arc W across the X axis, pick at 0 degrees", "CEN", sc, 4, 0, 0.01, 0, 0);
  Hit("arc W, pick at its start (300 degrees)", "CEN", sc, Cx(0, 4, 300), Sy(0, 4, 300), 0.01, 0, 0);
  Hit("arc W, pick at its end (60 degrees)", "CEN", sc, Cx(0, 4, 60), Sy(0, 4, 60), 0.01, 0, 0);
  Miss("arc W, pick at 180 degrees", "CEN", sc, -4, 0, 0.5);
  Miss("arc W, pick at 250 degrees (also outside the sweep, and more than a turn from its start)", "CEN", sc, Cx(0, 4, 250), Sy(0, 4, 250), 0.5);
  Hit("ellipse, pick at t = 0 (the top)", "CEN", sc, Ex(0), Ey(0), 0.01, 100, 0);
  Hit("ellipse, pick at t = 30", "CEN", sc, Ex(30), Ey(30), 0.01, 100, 0);
  Hit("ellipse, pick at t = 90", "CEN", sc, Ex(90), Ey(90), 0.01, 100, 0);
  Hit("ellipse, pick at t = 180", "CEN", sc, Ex(180), Ey(180), 0.01, 100, 0);
  Hit("ellipse, pick at t = 270", "CEN", sc, Ex(270), Ey(270), 0.01, 100, 0);
  Hit("ellipse F turned 30 degrees, pick at t = 0", "CEN", sc, Fx(0), Fy(0), 0.01, 200, 0);
  Hit("ellipse F, pick at t = 45", "CEN", sc, Fx(45), Fy(45), 0.01, 200, 0);
  Hit("ellipse F, pick at t = 100", "CEN", sc, Fx(100), Fy(100), 0.01, 200, 0);
  Hit("ellipse F, pick at t = 200", "CEN", sc, Fx(200), Fy(200), 0.01, 200, 0);
  Miss("ellipse F, the point that would be on it without the turn (206,0) is 3 away", "CEN", sc, 206, 0, 0.5);
  Miss("ellipse, 0.5 above its top with aperture 0.4", "CEN", sc, 100, 6.5, 0.4);
  Hit("ellipse, 0.5 above its top with aperture 0.6", "CEN", sc, 100, 6.5, 0.6, 100, 0);
  Miss("ellipse, the unrotated ellipse's top (100,2) is 4 inside: not over it", "CEN", sc, 100, 3, 0.5);
  Hit("polygon, bottom edge", "CEN", sc, 1002, 2000, 0.1, 1001.5, 2001);
  Hit("polygon, right edge", "CEN", sc, 1004, 2000.5, 0.1, 1001.5, 2001);
  Hit("polygon, step edge", "CEN", sc, 1002.5, 2001, 0.1, 1001.5, 2001);
  Hit("polygon, inner vertical edge", "CEN", sc, 1001, 2002, 0.1, 1001.5, 2001);
  Hit("polygon, top edge", "CEN", sc, 1000.5, 2003, 0.1, 1001.5, 2001);
  Hit("polygon, the closing edge x = 1000", "CEN", sc, 1000, 2001.5, 0.1, 1001.5, 2001);
  Miss("polygon, inside and 0.5 from the nearest edge, aperture 0.1", "CEN", sc, 1002, 2000.5, 0.1);
  Miss("polygon, outside and 0.5 from the nearest edge, aperture 0.1", "CEN", sc, 1002, 1999.5, 0.1);
  Miss("nothing there", "CEN", sc, 500, 500, 5);
  Hit("arc A, pick at 151 degrees with aperture 0.1: near the end point", "CEN", sc, Cx(0, 5, 151), Sy(30, 5, 151), 0.1, 0, 30);
  Hit("arc A, pick half a degree after its start", "CEN", sc, Cx(0, 5, 30.5), Sy(30, 5, 30.5), 0.01, 0, 30);
  Hit("arc A, pick half a degree before its end", "CEN", sc, Cx(0, 5, 149.5), Sy(30, 5, 149.5), 0.01, 0, 30);
  Hit("arc W, pick half a degree after its start (300.5 degrees)", "CEN", sc, Cx(0, 4, 300.5), Sy(0, 4, 300.5), 0.01, 0, 0);
  Hit("arc W, pick half a degree before its end (59.5 degrees)", "CEN", sc, Cx(0, 4, 59.5), Sy(0, 4, 59.5), 0.01, 0, 0);
  SnapScene seg = Segs();
  Miss("a segment has no centre", "CEN", seg, 5, 0, 0.5);
  Hit("negative control: the same pick with MID,CEN finds the middle of the segment", "MID,CEN", seg, 5, 0, 0.5, 5, 0);
  Hit("negative control: the slanted segment's middle (2.5,4) with MID,CEN", "CEN,MID", seg, 2.5, 4, 0.01, 2.5, 4);
  Hit("the centre is the centre of area, not the middle of the box (1002,2001.5)", "CEN", sc, 1002, 2000, 0.1, 1001.5, 2001);
  // Two circles under one pick: the nearer centre wins, by the distance in both coordinates.
  SnapScene two;
  two.arcs = {Arc(0, 0, 5, 0, 360), Arc(0, 20, 5, 0, 360)};
  Hit("two circles about (0,0) and (0,20), pick (0,12), aperture 8: the nearer centre (0,20)", "CEN", two, 0, 12, 8, 0, 20);
  Hit("and from (0,8): (0,0)", "CEN", two, 0, 8, 8, 0, 0);
  Hit("Quick takes the first circle of the list whichever is nearer", "QUI,CEN", two, 0, 12, 8, 0, 0);
  Hit("with the mode END a partial arc gives its start: pick at 40 degrees on arc A", "END", sc, Cx(0, 5, 40), Sy(30, 5, 40), 0.01, Cx(0, 5, 30), Sy(30, 5, 30));
  Hit("... and its end: pick at 140 degrees", "END", sc, Cx(0, 5, 140), Sy(30, 5, 140), 0.01, Cx(0, 5, 150), Sy(30, 5, 150));
  Miss("a full circle has no end point", "END", sc, 60, 50, 0.01);
}

// D8-AUTOCAD-CENSUS-1334: "Dino 8 provides the Object snap keyword QUA drafting aid: typed keyword for quadrant."
// Keyword: QUA, qua, QUAD, QUADRANT = bit 16; QU is refused (two letters, and QUI is the Quick modifier).
// Quadrant points are at 0, 90, 180 and 270 degrees from the UCS X axis. Circle C: (60,50), (50,60), (40,50), (50,40). Pick on C at 60 degrees, (55, 50 + 5 sqrt3 = 58.66025):
// the 90-degree point is 5.18 away, the 0-degree point 10 away -> (50,60). At 200 degrees the 180-degree point is nearest -> (40,50); at 300 degrees (50,40) (the 270-degree point is 5.2 away).
// Ties go to the first in angle order: 45 degrees -> (60,50), 135 degrees -> (50,60).
// Arc A (about (0,30), radius 5, 30 to 150 degrees) has only the 90-degree point (0,35) inside its sweep; a pick at 40 degrees is nearer to the outside 0-degree point (5,30) (3.4 away, against
// 4.2), so only the sweep rule gives (0,35). Arc B (about the origin, radius 3, 60 to 300 degrees) has (0,3), (-3,0), (0,-3): pick at 200 -> (-3,0), at 250 -> (0,-3), at 80 -> (0,3).
// Arc Q (0 to 90 degrees) has both its end quadrants: pick at 80 degrees -> (0,3), at 10 degrees -> (3,0). Arc W (300 to 60) has (4,0) only.
// Ellipse E (about (100,0), semi-axes 6 and 2, long axis up): quadrant points (100,6), (98,0), (100,-6), (102,0). Pick at eccentric angle 30 (99, 5.19615) is 1.28 from (100,6) (an unrotated ellipse
// would have (100,2) nearer); t = 120 (98.268,-3): (98,0); t = 200 (100.684,-5.638): (100,-6); t = 250 (101.879,-2.052): (102,0).
D8_EXTRA_TEST(Sq14OsnapKeywordQua) {
  CheckKeywordTable("QUA");
  PinSharedPaths("QUA", true);
  d8test::Check(Parses("QUA", 16) && Parses("qua", 16) && Parses("QUAD", 16) && Parses("quadrant", 16) && Refused("QU") && Refused("QUADRANTS") && Refused("QAU"), "QUA, qua, QUAD, quadrant are the quadrant snap; QU, QUADRANTS, QAU are refused");
  SnapScene sc;
  sc.arcs = {Arc(50, 50, 10, 0, 360), Arc(0, 30, 5, 30, 120), Arc(0, 0, 3, 60, 240), Arc(0, 0, 3, 0, 90), Arc(0, 0, 4, 300, 120)};
  sc.ellipses = {{{100, 0}, 6, 2, 90}, {{200, 0}, 6, 2, 30}};
  Hit("circle, pick at 60 degrees: the 90-degree point", "QUA", sc, 55, 50 + 5 * std::sqrt(3.0), 0.01, 50, 60);
  Hit("circle, pick at 200 degrees: the 180-degree point", "QUA", sc, Cx(50, 10, 200), Sy(50, 10, 200), 0.01, 40, 50);
  Hit("circle, pick at 300 degrees: the 270-degree point", "QUA", sc, Cx(50, 10, 300), Sy(50, 10, 300), 0.01, 50, 40);
  Hit("circle, pick at 45 degrees: a tie goes to the first (0 degrees)", "QUA", sc, Cx(50, 10, 45), Sy(50, 10, 45), 0.01, 60, 50);
  Hit("circle, pick at 135 degrees: a tie goes to the first (90 degrees)", "QUA", sc, Cx(50, 10, 135), Sy(50, 10, 135), 0.01, 50, 60);
  Hit("circle, a pick on a quadrant gives it", "QUA", sc, 50, 40, 0.01, 50, 40);
  Miss("circle, the pick is 0.5 beyond the aperture", "QUA", sc, 60.5, 50, 0.49);
  Hit("arc A, pick at 40 degrees: only the quadrant inside the sweep", "QUA", sc, Cx(0, 5, 40), Sy(30, 5, 40), 0.01, 0, 35);
  Hit("arc B, pick at 200 degrees", "QUA", sc, Cx(0, 3, 200), Sy(0, 3, 200), 0.01, -3, 0);
  Hit("arc B, pick at 250 degrees", "QUA", sc, Cx(0, 3, 250), Sy(0, 3, 250), 0.01, 0, -3);
  Hit("arc B, pick at 80 degrees", "QUA", sc, Cx(0, 3, 80), Sy(0, 3, 80), 0.01, 0, 3);
  Hit("arc Q, pick at 80 degrees: the end quadrant (0,3) is in the sweep", "QUA", sc, Cx(0, 3, 80), Sy(0, 3, 80), 0.01, 0, 3);
  Hit("arc Q, pick at 10 degrees: (3,0)", "QUA", sc, Cx(0, 3, 10), Sy(0, 3, 10), 0.01, 3, 0);
  Miss("arc W, pick at 250 degrees: outside the sweep", "QUA", sc, Cx(0, 4, 250), Sy(0, 4, 250), 0.5);
  Hit("arc W across the X axis has (4,0): pick at 20 degrees", "QUA", sc, Cx(0, 4, 20), Sy(0, 4, 20), 0.01, 4, 0);
  Hit("arc W, pick at 330 degrees", "QUA", sc, Cx(0, 4, 330), Sy(0, 4, 330), 0.01, 4, 0);
  Hit("ellipse, t = 30: the end of the long axis (100,6)", "QUA", sc, Ex(30), Ey(30), 0.01, 100, 6);
  Hit("ellipse, t = 120: (98,0)", "QUA", sc, Ex(120), Ey(120), 0.01, 98, 0);
  Hit("ellipse, t = 200: (100,-6)", "QUA", sc, Ex(200), Ey(200), 0.01, 100, -6);
  Hit("ellipse, t = 250: (102,0)", "QUA", sc, Ex(250), Ey(250), 0.01, 102, 0);
  Hit("ellipse F (turned 30 degrees), t = 20: the end of its long axis (205.196,3)", "QUA", sc, Fx(20), Fy(20), 0.01, 200 + 6 * std::cos(30 * kD), 3);
  Hit("ellipse F, t = 70: the end of its short axis (199,1.732)", "QUA", sc, Fx(70), Fy(70), 0.01, 199, 2 * std::cos(30 * kD));
  Hit("ellipse F, t = 130: (194.804,-3)", "QUA", sc, Fx(130), Fy(130), 0.01, 200 - 6 * std::cos(30 * kD), -3);
  Hit("ellipse F, t = 250: (201,-1.732)", "QUA", sc, Fx(250), Fy(250), 0.01, 201, -2 * std::cos(30 * kD));
  Hit("arc A, pick at 151 degrees with aperture 0.1: near the end point", "QUA", sc, Cx(0, 5, 151), Sy(30, 5, 151), 0.1, 0, 35);
  Hit("ellipse, a pick on (98,0)", "QUA", sc, 98, 0, 0.01, 98, 0);
  Miss("ellipse, 0.5 above its top with aperture 0.4", "QUA", sc, 100, 6.5, 0.4);
  Miss("nothing there", "QUA", sc, 500, 500, 5);
  SnapScene seg = Segs();
  Miss("a segment has no quadrant", "QUA", seg, 5, 0, 0.5);
}

// D8-AUTOCAD-CENSUS-1337: "Dino 8 provides the Object snap keyword PER drafting aid: typed keyword for perpendicular."
// Keyword: PER, per, PERP, PERPENDICULAR = bit 128; PE is refused; PAR is the parallel snap (bit 8192), not this one.
// Base point (3,5): the foot on S0 (the line y = 0) is (3,0), at parameter 0.3 (inside). Base (-5,5): the foot (-5,0) is at parameter -0.5, outside the segment -> none.
// Base (0,5): foot (0,0) at parameter 0, base (10,5): foot (10,0) at parameter 1, both on the ends and so accepted; base (-0.001,5) and (10.001,5) are outside. S2 (1,2)-(4,6), direction (3,4)/5,
// base (6,2): parameter t = ((5,0).(3,4))/25 = 0.6 -> (1 + 1.8, 2 + 2.4) = (2.8,4.4); base (0,0): t = (-1,-2).(3,4)/25 = -0.44 -> outside; base (8,9): (7,7).(3,4)/25 = 1.96 -> outside; base (4,6) is on the
// end: foot (4,6). Zero-length Z has no direction -> none. Circle C, base (80,50): the line to the centre meets it at (60,50) and (40,50): a pick at 20 degrees (59.39693, 53.42020) is nearer to
// (60,50); base (50,80): points (50,60) and (50,40), a pick at 300 degrees (55, 41.33975) is nearer to (50,40); base (53,54) at distance 5 from the centre along (0.6,0.8): points (56,58) and (44,42).
// Arc A (0,30), 5, 30 to 150 degrees, base (0,60): the points (0,35) (90 degrees, inside the sweep) and (0,25) (270 degrees, outside) -> only (0,35). A base at a circle's centre has no perpendicular.
D8_EXTRA_TEST(Sq14OsnapKeywordPer) {
  CheckKeywordTable("PER");
  PinSharedPaths("PER", true);
  d8test::Check(Parses("PER", 128) && Parses("per", 128) && Parses("PERP", 128) && Parses("perpendicular", 128) && Refused("PE") && Refused("PERPENDICULARS") && Parses("PAR", 8192), "PER, per, PERP, perpendicular are the perpendicular snap; PE refused; PAR is another snap");
  SnapScene sc = Segs();
  sc.arcs = {Arc(50, 50, 10, 0, 360), Arc(0, 30, 5, 30, 120), Arc(0, 0, 4, 300, 120)};
  Hit("base (3,5): the foot on S0 is (3,0), though the pick is at (6,0)", "PER", sc, 6, 0, 0.5, 3, 0, 3, 5);
  Miss("base (-5,5): the foot lies beyond the segment end", "PER", sc, 6, 0, 0.5, -5, 5);
  Hit("the foot exactly at the start of the segment is accepted", "PER", sc, 6, 0, 0.5, 0, 0, 0, 5);
  Hit("the foot exactly at the end of the segment is accepted", "PER", sc, 6, 0, 0.5, 10, 0, 10, 5);
  Miss("a foot just before the start", "PER", sc, 6, 0, 0.5, -0.001, 5);
  Miss("a foot just after the end", "PER", sc, 6, 0, 0.5, 10.001, 5);
  Hit("slanted segment: the foot of (6,2) is (2.8,4.4)", "PER", sc, 2.5, 4, 0.01, 2.8, 4.4, 6, 2);
  Miss("slanted segment: base (0,0) has its foot at parameter -0.44", "PER", sc, 2.5, 4, 0.01, 0, 0);
  Miss("slanted segment: base (8,9) has its foot at parameter 1.96", "PER", sc, 2.5, 4, 0.01, 8, 9);
  Hit("slanted segment: a base on the end gives the end", "PER", sc, 2.5, 4, 0.01, 4, 6, 4, 6);
  Miss("a segment of length 0 has no perpendicular", "PER", sc, 30, 30, 0.5, 31, 31);
  Hit("circle, base (80,50), pick at 20 degrees", "PER", sc, Cx(50, 10, 20), Sy(50, 10, 20), 0.01, 60, 50, 80, 50);
  Hit("circle, base (80,50), pick at 160 degrees: the other end of the diameter", "PER", sc, Cx(50, 10, 160), Sy(50, 10, 160), 0.01, 40, 50, 80, 50);
  Hit("circle, base (50,80), pick at 300 degrees", "PER", sc, Cx(50, 10, 300), Sy(50, 10, 300), 0.01, 50, 40, 50, 80);
  Hit("circle, base (53,54), pick at 60 degrees", "PER", sc, Cx(50, 10, 60), Sy(50, 10, 60), 0.01, 56, 58, 53, 54);
  Hit("circle, base (53,54), pick at 230 degrees", "PER", sc, Cx(50, 10, 230), Sy(50, 10, 230), 0.01, 44, 42, 53, 54);
  Hit("arc: only the radial point inside the sweep, (0,35)", "PER", sc, Cx(0, 5, 60), Sy(30, 5, 60), 0.01, 0, 35, 0, 60);
  Hit("arc, base below: the radial point (0,25) lies outside the sweep, so (0,35) cannot come from it", "PER", sc, Cx(0, 5, 60), Sy(30, 5, 60), 0.01, 0, 35, 0, 0);
  Miss("arc, base on the 30-degree side beyond the sweep", "PER", sc, Cx(0, 5, 100), Sy(30, 5, 100), 0.01, 10, 30);
  Hit("arc: a base in the direction of the arc's start (30 degrees) gives the start point (the end of the sweep is inside)", "PER", sc, Cx(0, 5, 30), Sy(30, 5, 30), 0.01, Cx(0, 5, 30), Sy(30, 5, 30), Cx(0, 20, 30), Sy(30, 20, 30));
  Hit("arc: a base in the direction of the arc's end (150 degrees) gives the end point", "PER", sc, Cx(0, 5, 150), Sy(30, 5, 150), 0.01, Cx(0, 5, 150), Sy(30, 5, 150), Cx(0, 20, 150), Sy(30, 20, 150));
  Hit("arc: a pick at 151 degrees (0.0873 from the end) with aperture 0.1 and base above", "PER", sc, Cx(0, 5, 151), Sy(30, 5, 151), 0.1, 0, 35, 0, 60);
  Hit("arc: a pick at 29 degrees with aperture 0.1 and base above", "PER", sc, Cx(0, 5, 29), Sy(30, 5, 29), 0.1, 0, 35, 0, 60);
  Hit("arc: a pick half a degree after the start with base above", "PER", sc, Cx(0, 5, 30.5), Sy(30, 5, 30.5), 0.01, 0, 35, 0, 60);
  Hit("arc W (300 to 60 degrees): base at 10 degrees gives the radial point at 10 degrees", "PER", sc, Cx(0, 4, 20), Sy(0, 4, 20), 0.01, Cx(0, 4, 10), Sy(0, 4, 10), Cx(0, 9, 10), Sy(0, 9, 10));
  Miss("arc W: a base at 250 degrees has its radial points at 250 and 70 degrees, both outside the sweep", "PER", sc, Cx(0, 4, 20), Sy(0, 4, 20), 0.01, Cx(0, 9, 250), Sy(0, 9, 250));
  Miss("a base at the circle's centre has no perpendicular", "PER", sc, 60, 50, 0.01, 50, 50);
}

// D8-AUTOCAD-CENSUS-1344: "Dino 8 provides the Object snap keyword QUI drafting aid: typed keyword for quick."
// Keyword: QUI, qui, QUIC, QUICK are the Quick modifier (no snap bit of their own, mask 0); QU is refused; QUA is the quadrant snap and not Quick;
// "QUI,MID" is Quick with the midpoint snap; NONE with anything else is refused.
// Quick takes the first point found instead of the nearest. Segments Sa (0,0)-(10,0) and Sb (14,0)-(20,0), pick (12,0), aperture 2: both are 2 away (hit). Middles
// (5,0) and (17,0) are 7 and 5 from the pick: nearest -> (17,0); Quick -> the first found, (5,0). Ends (0,0), (10,0), (14,0), (20,0): Quick with END -> (0,0). Without
// Quick the nearest end of the pick (11,0), aperture 3: (10,0) 1 away. With the modes MID and END the points of one object come in the order of the snap bits (END, then MID): Quick gives (0,0).
// Quick alone has no snap point: no result.
D8_EXTRA_TEST(Sq14OsnapKeywordQuick) {
  CheckKeywordTable("QUI");
  PinSharedPaths("QUI", false);
  d8test::Check(Parses("QUI", 0, true) && Parses("qui", 0, true) && Parses("QUIC", 0, true) && Parses("Quick", 0, true) && Refused("QU") && Refused("QUICKLY") && Parses("QUA", 16), "QUI, qui, QUIC, Quick are the Quick modifier; QU and QUICKLY are refused; QUA is not Quick");
  SnapScene sc;
  sc.segs = {{{0, 0}, {10, 0}}, {{14, 0}, {20, 0}}};
  Hit("without Quick the nearest middle (17,0)", "MID", sc, 12, 0, 2, 17, 0);
  Hit("with Quick the first middle found (5,0)", "QUI,MID", sc, 12, 0, 2, 5, 0);
  Hit("Quick written after the mode", "mid,quick", sc, 12, 0, 2, 5, 0);
  Hit("with Quick the first end found (0,0)", "quick,end", sc, 12, 0, 2, 0, 0);
  Hit("with Quick and two modes: END comes before MID", "QUI,MID,END", sc, 12, 0, 2, 0, 0);
  Hit("without Quick the nearest end (10,0)", "END", sc, 11, 0, 3, 10, 0);
  Hit("with Quick only the objects under the pick count: Sb alone", "QUI,MID", sc, 18, 1, 1.5, 17, 0);
  Miss("Quick alone has no point of its own", "QUI", sc, 12, 0, 2);
  Miss("Quick finds nothing when no object is under the pick", "QUI,MID", sc, 12, 5, 2);
  Miss("NONE gives nothing", "NONE", sc, 12, 0, 2);
}

// D8-AUTOCAD-REQ-0004: "Dino 8 snaps to the centre of every closed shape, polygons included, so that drafting on polygons needs no construction lines."
// The centre of a closed shape is the centre of its area. Circle and ellipse: their centre. Polygons (any winding, any place):
//  triangle (0,0),(6,0),(0,9): the mean of the corners (2,3); the same triangle clockwise (0,0),(0,9),(6,0) gives the same point;
//  rectangle (2,1),(8,1),(8,5),(2,5): (5,3); L shape of the CEN test: (1.5,1); a regular hexagon of circumradius 4 about (7,-3): its centre (7,-3);
//  the L shape moved by (1e8,1e8): (100000001.5,100000001) to 1e-6; the trapezoid (0,0),(6,0),(5,2),(1,2), cut into the middle box [1,5] x [0,2] (area 8, centre (3,1)) and
//  two triangles of area 1 with centres (2/3,2/3) and (16/3,2/3): x = (8*3 + 2/3 + 16/3)/10 = 3, y = (8*1 + 2/3 + 2/3)/10 = 0.93333.
// An open polygon, fewer than three corners, and corners on one line (zero area) have no centre.
D8_EXTRA_TEST(Sq14ClosedShapeCentreSnap) {
  P2 c;
  SnapPoly tri{{{0, 0}, {6, 0}, {0, 9}}, true}, tri_cw{{{0, 0}, {0, 9}, {6, 0}}, true};
  d8test::Check(PolygonCentre(tri, c) && NearP(c, 2, 3) && PolygonCentre(tri_cw, c) && NearP(c, 2, 3), "triangle, either winding: the mean of the corners (2,3)");
  SnapPoly rect{{{2, 1}, {8, 1}, {8, 5}, {2, 5}}, true};
  d8test::Check(PolygonCentre(rect, c) && NearP(c, 5, 3), "rectangle: (5,3)");
  SnapPoly ell{{{0, 0}, {4, 0}, {4, 1}, {1, 1}, {1, 3}, {0, 3}}, true};
  d8test::Check(PolygonCentre(ell, c) && NearP(c, 1.5, 1), "L shape: (1.5,1), not the middle of its box (2,1.5) nor the mean of its corners (1.667,1.333)");
  SnapPoly hexa;
  for (int k = 0; k < 6; ++k) hexa.v.push_back({7 + 4 * std::cos(k * 3.14159265358979323846 / 3), -3 + 4 * std::sin(k * 3.14159265358979323846 / 3)});
  d8test::Check(PolygonCentre(hexa, c) && NearP(c, 7, -3, 1e-12), "regular hexagon: its centre (7,-3)");
  SnapPoly far = ell;
  for (P2& p : far.v) { p.x += 1e8; p.y += 1e8; }
  d8test::Check(PolygonCentre(far, c) && NearP(c, 100000001.5, 100000001, 1e-6), "the L shape moved a hundred million units away: (100000001.5,100000001) to 1e-6");
  SnapPoly trap{{{0, 0}, {6, 0}, {5, 2}, {1, 2}}, true};
  d8test::Check(PolygonCentre(trap, c) && NearP(c, 3, 0.9333333333333333, 1e-9), "trapezoid: (3,0.93333)");
  SnapPoly open = tri;
  open.closed = false;
  SnapPoly two{{{0, 0}, {1, 1}}, true}, line{{{0, 0}, {1, 1}, {2, 2}, {5, 5}}, true};
  d8test::Check(!PolygonCentre(open, c) && !PolygonCentre(two, c) && !PolygonCentre(line, c), "open, two corners, and corners on one line have no centre");
  // The snap on every kind of closed shape in one drawing.
  SnapScene sc;
  sc.ellipses = {{{50, 50}, 10, 10, 0}, {{100, 0}, 6, 2, 90}, {{200, 0}, 6, 2, 30}};  // the first is a circle
  sc.polys = {{{{1000, 2000}, {1004, 2000}, {1004, 2001}, {1001, 2001}, {1001, 2003}, {1000, 2003}}, true}, tri, rect, hexa};
  CheckKeywordTable("closed shapes");
  PinSharedPaths("closed shapes", false);
  Hit("circle at 30 degrees", "CEN", sc, Cx(50, 10, 30), Sy(50, 10, 30), 0.01, 50, 50);
  Hit("circle at 200 degrees", "CEN", sc, Cx(50, 10, 200), Sy(50, 10, 200), 0.01, 50, 50);
  Miss("circle, 0.5 outside with aperture 0.49", "CEN", sc, 60.5, 50, 0.49);
  Hit("ellipse at t = 30", "CEN", sc, Ex(30), Ey(30), 0.01, 100, 0);
  Hit("ellipse at t = 250", "CEN", sc, Ex(250), Ey(250), 0.01, 100, 0);
  Hit("ellipse F turned 30 degrees, t = 45", "CEN", sc, Fx(45), Fy(45), 0.01, 200, 0);
  Hit("ellipse F, t = 200", "CEN", sc, Fx(200), Fy(200), 0.01, 200, 0);
  Miss("ellipse, 0.5 above its top with aperture 0.4", "CEN", sc, 100, 6.5, 0.4);
  Hit("ellipse, with aperture 0.6", "CEN", sc, 100, 6.5, 0.6, 100, 0);
  Hit("polygon L: pick on its bottom edge", "CEN", sc, 1000.5, 2000, 0.1, 1001.5, 2001);
  Hit("circle of the same drawing", "CEN", sc, 50, 60, 0.1, 50, 50);
  Miss("circle: the centre is not on its outline", "CEN", sc, 50, 50, 5);
  Hit("ellipse of the same drawing", "CEN", sc, 100, -6, 0.1, 100, 0);
  Hit("triangle polygon: pick on its hypotenuse (3,4.5)", "CEN", sc, 3, 4.5, 0.01, 2, 3);
  Hit("triangle polygon: pick on its left side", "CEN", sc, 0, 4, 0.01, 2, 3);
  Hit("rectangle polygon: pick on its top edge", "CEN", sc, 5, 5, 0.01, 5, 3);
  Hit("rectangle polygon: pick on its closing edge x = 2", "CEN", sc, 2, 3, 0.01, 5, 3);
  Hit("regular hexagon: pick on its first vertex", "CEN", sc, 11, -3, 0.01, 7, -3);
  Miss("a pick inside the rectangle, 1 from its edges, with aperture 0.5", "CEN", sc, 5, 4, 0.5);
  SnapScene opened;
  opened.polys = {{{{0, 0}, {6, 0}, {0, 9}}, false}};
  Miss("an open polyline of the same corners has no centre to snap to", "CEN", opened, 3, 0, 0.01);
  SnapScene dot;
  dot.polys = {line};
  Miss("corners on one line: no centre", "CEN", dot, 1, 1, 0.01);
}

// D8-AUTOCAD-CENSUS-0986: "Dino 8 provides the Major line every Drafting Settings item: number of grid lines per major line."
// The GRID command option MAJOR n (cut to M, MAJ, ...) sets n, a whole number of at least 1; every n-th line of a direction is a major line, counted from the grid
// origin, so n - 1 minor lines lie between two major lines. Grid with spacing 2 from the origin 0.5: the lines of -10..10 are 0.5 + 2k for k = -5..4 (-9.5 ... 8.5,
// k from -5 to 4: positions -9.5,-7.5,...,8.5 = 10 lines); for n = 4 the major ones are k = -4 and 0 and 4: -7.5, 0.5, 8.5; for n = 3: k = -3, 0, 3: -5.5, 0.5, 6.5;
// n = 1: all ten; n = 10: only k = 0 (0.5).
D8_EXTRA_TEST(Sq14GridMajorLineEvery) {
  sv::Store s(false);
  c2::sq11::GridExtras ex;
  for (int n : {4, 3, 1, 10}) {
    d8test::Check(c2::sq11::GridCommand(s, ex, "MAJOR " + std::to_string(n), false) == c2::sq11::GridRes::Ok && ex.major == n, ("MAJOR " + std::to_string(n) + " is accepted").c_str());
    const std::vector<c2::sq11::GridLine> g = c2::sq11::GridLines(-10, 10, 0.5, 2, ex.major);
    d8test::Check(g.size() == 10, "ten lines in -10..10 for spacing 2 from 0.5");
    std::vector<double> majors;
    for (const auto& l : g)
      if (l.major) majors.push_back(l.pos);
    std::vector<double> want;
    if (n == 4) want = {-7.5, 0.5, 8.5};
    if (n == 3) want = {-5.5, 0.5, 6.5};
    if (n == 1) want = {-9.5, -7.5, -5.5, -3.5, -1.5, 0.5, 2.5, 4.5, 6.5, 8.5};
    if (n == 10) want = {0.5};
    bool same = majors.size() == want.size();
    for (size_t i = 0; same && i < want.size(); ++i) same = Near(majors[i], want[i]);
    d8test::Check(same, ("every " + std::to_string(n) + "th grid line is a major line, counted from the origin").c_str());
  }
  d8test::Check(c2::sq11::GridCommand(s, ex, "M 7", false) == c2::sq11::GridRes::Ok && ex.major == 7 && c2::sq11::GridCommand(s, ex, "maj 2", false) == c2::sq11::GridRes::Ok && ex.major == 2,
                "the option may be cut to M or MAJ, any case");
  // Between two major lines n - 1 minor lines: the first 7 lines of spacing 1 from 0 with n = 3 are major, minor, minor, major, minor, minor, major.
  const std::vector<c2::sq11::GridLine> g3 = c2::sq11::GridLines(0, 6, 0, 1, 3);
  const bool pat[7] = {true, false, false, true, false, false, true};
  bool ok = g3.size() == 7;
  for (size_t i = 0; ok && i < 7; ++i) ok = g3[i].major == pat[i] && Near(g3[i].pos, static_cast<double>(i));
  d8test::Check(ok, "n = 3: major, minor, minor, major, ... two minor lines between majors");
  // Refused entries change nothing.
  const int before = ex.major;
  for (const char* bad : {"MAJOR 0", "MAJOR -2", "MAJOR 2.5", "MAJOR x", "MAJOR", "MAJOR 3 4"}) {
    d8test::Check(c2::sq11::GridCommand(s, ex, bad, false) == c2::sq11::GridRes::Refused && ex.major == before, (std::string("'") + bad + "' is refused and leaves the major frequency").c_str());
  }
}

}  // namespace
