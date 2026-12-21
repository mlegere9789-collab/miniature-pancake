// SQ14 drafting: typed object-snap keywords (MID, CEN, QUA, PER, QUI), the centre of a closed shape, and the grid "major line every" setting
// (include/dino8/kernel/cad2d_sq14_snap.h and cad2d_sq11_snap.h). Every expected point is worked out on paper in the comment above its test from the
// closed form of the point (a middle, a centre of area, a quadrant, the foot of a perpendicular); none is read back from the code under test.
#include <cmath>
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

// The common scene. Segments S0 (0,0)-(10,0), S1 (20,0)-(20,6), S2 (1,2)-(4,6). Circle A0 about (50,50), radius 10. Arc A1 about (0,30), radius 5, from 30 to
// 150 degrees. Ellipse E0 about (100,0), semi-axes 6 and 2, the long one pointing up (rotation 90). Closed L-shaped polygon P0 moved by (1000,2000).
SnapScene Scene() {
  SnapScene s;
  s.segs = {{{0, 0}, {10, 0}}, {{20, 0}, {20, 6}}, {{1, 2}, {4, 6}}};
  s.arcs = {{{50, 50}, 10, 0, 360}, {{0, 30}, 5, 30, 120}};
  s.ellipses = {{{100, 0}, 6, 2, 90}};
  s.polys = {{{{1000, 2000}, {1004, 2000}, {1004, 2001}, {1001, 2001}, {1001, 2003}, {1000, 2003}}, true}};
  return s;
}
bool Snap(const std::string& kw, const SnapScene& sc, double px, double py, double ap, P2& out, double bx = 0, double by = 0) {
  return OverrideSnap(kw, sc, {px, py}, {bx, by}, ap, out);
}

// D8-AUTOCAD-CENSUS-1331: "Dino 8 provides the Object snap keyword MID drafting aid: typed keyword for midpoint."
// Keyword: MID, mid, MIDP, MIDPOINT (any case, spaces round it) are the midpoint snap (bit 2, no other bit, no Quick); MI (two letters), MIX, MIDPOINTS, an empty
// item and a trailing comma are refused. "MID,CEN" is the bits 2 + 4 = 6.
// Midpoints on paper: S0 (5,0); S1 (20,3); S2 ((1+4)/2,(2+6)/2) = (2.5,4). Circles, ellipses and polygons have no midpoint.
//  pick (4,1) with aperture 1: S0 is 1 away (hit), S1 and S2 further (S2: the nearest point of S2 is (1.6,2.8), 3 away) -> (5,0). Aperture 1 at (5,1) is the edge: hit; 0.999 no.
//  pick on S2 at (2.5,4) -> (2.5,4). Pick (15,0), aperture 5: S0 (5 away) and S1 (5 away) are both hit, their midpoints are 10 and sqrt(25+9)=5.83 away -> (20,3); aperture 4.9 -> none.
//  Tie: two segments (0,0)-(10,0) and (20,0)-(30,0), pick (15,0) -> midpoints (5,0) and (25,0) both 10 away -> the first of the list; reversed list -> the other first.
//  The end snap on the same pick near (0,0) gives (0,0) not (5,0).
D8_EXTRA_TEST(Sq14OsnapKeywordMid) {
  OsnapKeywords k;
  for (const char* w : {"mid", "MID", "MIDP", "midpoint", "  Mid  "}) {
    d8test::Check(ParseOsnapKeywords(w, k) && k.mask == 2 && !k.quick && !k.none, (std::string("keyword '") + w + "' is the midpoint snap").c_str());
  }
  for (const char* w : {"MI", "MIX", "MIDPOINTS", "", "MID,", ",MID", "MID,,CEN"}) {
    k = OsnapKeywords();
    k.mask = 77;
    d8test::Check(!ParseOsnapKeywords(w, k) && k.mask == 77, (std::string("keyword '") + w + "' is refused and leaves the result alone").c_str());
  }
  d8test::Check(ParseOsnapKeywords("MID,CEN", k) && k.mask == 6, "MID,CEN is the bits 2 and 4");
  const SnapScene sc = Scene();
  P2 o{-1, -1};
  d8test::Check(Snap("MID", sc, 4, 1, 1, o) && NearP(o, 5, 0), "pick (4,1) over the segment (0,0)-(10,0) snaps to its middle (5,0)");
  d8test::Check(Snap("mid", sc, 5, 1, 1, o) && NearP(o, 5, 0), "a pick exactly one aperture from the segment is still over it");
  o = {-1, -1};
  d8test::Check(!Snap("MID", sc, 5, 1, 0.999, o) && NearP(o, -1, -1), "a pick just beyond the aperture finds nothing and leaves the output alone");
  d8test::Check(Snap("MID", sc, 2.5, 4, 0.01, o) && NearP(o, 2.5, 4), "the middle of the slanted segment (1,2)-(4,6) is (2.5,4)");
  d8test::Check(Snap("MID", sc, 15, 0, 5, o) && NearP(o, 20, 3), "two segments under the aperture: the nearer middle (20,3) wins over (5,0)");
  o = {-1, -1};
  d8test::Check(!Snap("MID", sc, 15, 0, 4.9, o) && NearP(o, -1, -1), "aperture 4.9: neither segment is under the pick");
  SnapScene tie;
  tie.segs = {{{0, 0}, {10, 0}}, {{20, 0}, {30, 0}}};
  d8test::Check(Snap("MID", tie, 15, 0, 5, o) && NearP(o, 5, 0), "equal distances: the first middle of the list");
  std::swap(tie.segs[0], tie.segs[1]);
  d8test::Check(Snap("MID", tie, 15, 0, 5, o) && NearP(o, 25, 0), "the reversed list gives the other one");
  d8test::Check(Snap("END", sc, 0.5, 0, 1, o) && NearP(o, 0, 0), "negative control: the end snap at the same place gives the end (0,0), not the middle");
  o = {-1, -1};
  d8test::Check(!Snap("MID", sc, 60, 50, 0.5, o) && !Snap("MID", sc, 100, 6, 0.5, o) && !Snap("MID", sc, 1002, 2000, 0.1, o) && NearP(o, -1, -1),
                "a circle, an ellipse and a polygon have no middle point");
  d8test::Check(!Snap("MID", sc, 300, 300, 5, o) && !Snap("NONE", sc, 4, 1, 1, o), "nothing under the pick: none; NONE gives no snap at all");
}

// D8-AUTOCAD-CENSUS-1332: "Dino 8 provides the Object snap keyword CEN drafting aid: typed keyword for centre."
// Keyword: CEN, cen, CENT, CENTER are the centre snap (bit 4); CE and CENTERS are refused.
// Centres on paper: the circle A0 (50,50); the arc A1 (0,30) (the centre of the circle it lies on, not an end); the ellipse E0 (100,0); the L-shaped polygon
// by two rectangles 4 x 1 (centre (2,0.5)) and 1 x 2 (centre (0.5,2)): ((4*2+2*0.5)/6, (4*0.5+2*2)/6) = (1.5,1), moved by (1000,2000) -> (1001.5,2001).
// Picks are on the outlines: (60,50) on A0, (0,35) on A1, (100,6) on E0, (1002,2000) on the polygon's bottom edge. A pick inside the polygon, 0.5 from every edge, with
// aperture 0.1 is not over it; a segment has no centre.
D8_EXTRA_TEST(Sq14OsnapKeywordCen) {
  OsnapKeywords k;
  for (const char* w : {"CEN", "cen", "CENT", "Center"}) d8test::Check(ParseOsnapKeywords(w, k) && k.mask == 4 && !k.quick, (std::string("keyword '") + w + "' is the centre snap").c_str());
  for (const char* w : {"CE", "CENTERS", "CNT"}) d8test::Check(!ParseOsnapKeywords(w, k), (std::string("keyword '") + w + "' is refused").c_str());
  const SnapScene sc = Scene();
  P2 o{-1, -1};
  d8test::Check(Snap("CEN", sc, 60, 50, 0.5, o) && NearP(o, 50, 50), "on the circle: its centre (50,50)");
  d8test::Check(Snap("CEN", sc, 0, 35, 0.5, o) && NearP(o, 0, 30), "on the arc: the centre of its circle (0,30)");
  d8test::Check(Snap("CEN", sc, 100, 6, 0.5, o) && NearP(o, 100, 0), "on the ellipse: its centre (100,0)");
  d8test::Check(Snap("CEN", sc, 1002, 2000, 0.1, o) && NearP(o, 1001.5, 2001), "on the polygon: its centre of area (1001.5,2001)");
  o = {-1, -1};
  d8test::Check(!Snap("CEN", sc, 1002, 2000.5, 0.1, o) && NearP(o, -1, -1), "a pick inside the polygon but not over its outline finds nothing");
  d8test::Check(!Snap("CEN", sc, 5, 0, 0.5, o) && NearP(o, -1, -1), "a segment has no centre");
  d8test::Check(Snap("CEN", sc, 1002, 2000, 0.1, o) && !NearP(o, 1002, 2001.5, 1e-3) && !NearP(o, 1000 + 10.0 / 6, 2000 + 8.0 / 6, 1e-3),
                "the centre is the centre of area, not the middle of the box (1002,2001.5) nor the mean of the corners (1001.667,2001.333)");
  d8test::Check(Snap("MID,CEN", sc, 4, 1, 1, o) && NearP(o, 5, 0), "a list of modes finds the mode that has a point on the picked object");
}

// D8-AUTOCAD-CENSUS-1334: "Dino 8 provides the Object snap keyword QUA drafting aid: typed keyword for quadrant."
// Keyword: QUA, qua, QUAD, QUADRANT = bit 16; QU is refused (two letters, and QUI is the Quick modifier).
// Quadrant points are at 0, 90, 180 and 270 degrees from the UCS X axis. Circle A0: (60,50), (50,60), (40,50), (50,40). Pick on A0 at 60 degrees,
// (55, 50 + 5 sqrt3 = 58.66025): the 90-degree point is 5.18 away, the 0-degree point 10 away -> (50,60). Pick at 200 degrees (50 + 10 cos200 = 40.60307,
// 50 + 10 sin200 = 46.57980): the 180-degree point is nearest -> (40,50).
// Arc A1 (about (0,30), radius 5, 30 to 150 degrees) has only the 90-degree point (0,35) inside its sweep; a pick at 40 degrees (3.83022, 33.21394) is nearer to the
// outside 0-degree point (5,30) (3.4 away, against 4.2), so only the sweep rule gives (0,35).
// Ellipse E0 (about (100,0), semi-axes 6 and 2, long axis up): quadrant points (100,6), (98,0), (100,-6), (102,0). The pick at eccentric angle 30 degrees (99, 5.19615) is
// 1.28 from (100,6); an unrotated ellipse would have (100,2) (3.2 away) nearer. A segment has no quadrant.
D8_EXTRA_TEST(Sq14OsnapKeywordQua) {
  OsnapKeywords k;
  for (const char* w : {"QUA", "qua", "QUAD", "quadrant"}) d8test::Check(ParseOsnapKeywords(w, k) && k.mask == 16 && !k.quick, (std::string("keyword '") + w + "' is the quadrant snap").c_str());
  for (const char* w : {"QU", "QUADRANTS", "QAU"}) d8test::Check(!ParseOsnapKeywords(w, k), (std::string("keyword '") + w + "' is refused").c_str());
  const SnapScene sc = Scene();
  P2 o{-1, -1};
  d8test::Check(Snap("QUA", sc, 55, 50 + 5 * std::sqrt(3.0), 0.01, o) && NearP(o, 50, 60), "circle, pick at 60 degrees: the 90-degree point (50,60)");
  d8test::Check(Snap("QUA", sc, 50 + 10 * std::cos(200 * 3.14159265358979323846 / 180), 50 + 10 * std::sin(200 * 3.14159265358979323846 / 180), 0.01, o) && NearP(o, 40, 50),
                "circle, pick at 200 degrees: the 180-degree point (40,50)");
  d8test::Check(Snap("QUA", sc, 60, 50, 0.01, o) && NearP(o, 60, 50) && Snap("QUA", sc, 50, 40, 0.01, o) && NearP(o, 50, 40), "a pick on a quadrant gives it");
  d8test::Check(Snap("QUA", sc, 5 * std::cos(40 * 3.14159265358979323846 / 180), 30 + 5 * std::sin(40 * 3.14159265358979323846 / 180), 0.01, o) && NearP(o, 0, 35),
                "arc, pick at 40 degrees: only the quadrant inside the sweep, (0,35)");
  d8test::Check(Snap("QUA", sc, 99, 6 * std::cos(30 * 3.14159265358979323846 / 180), 0.01, o) && NearP(o, 100, 6), "rotated ellipse: the end of its long axis (100,6)");
  d8test::Check(Snap("QUA", sc, 98, 0, 0.01, o) && NearP(o, 98, 0) && Snap("QUA", sc, 102, 0, 0.01, o) && NearP(o, 102, 0), "rotated ellipse: the ends of its short axis (98,0) and (102,0)");
  o = {-1, -1};
  d8test::Check(!Snap("QUA", sc, 5, 0, 0.5, o) && !Snap("QUA", sc, 1002, 2000, 0.1, o) && NearP(o, -1, -1), "a segment and a polygon have no quadrant");
}

// D8-AUTOCAD-CENSUS-1337: "Dino 8 provides the Object snap keyword PER drafting aid: typed keyword for perpendicular."
// Keyword: PER, per, PERP, PERPENDICULAR = bit 128; PE is refused; PAR is the parallel snap (bit 8192), not this one.
// Base point (3,5): the foot on S0 (the line y = 0) is (3,0), at parameter 0.3 (inside). Base (-5,5): the foot (-5,0) is at parameter -0.5, outside the segment -> none.
// Base (0,5): foot (0,0) at parameter 0, base (10,5): foot (10,0) at parameter 1, both on the ends and so accepted. S2 (1,2)-(4,6), direction (3,4)/5, base (6,2):
// parameter t = ((5,0).(3,4))/25 = 0.6 -> (1 + 1.8, 2 + 2.4) = (2.8,4.4). Circle A0, base (80,50): the line to the centre meets it at (60,50) and (40,50): a pick
// at 20 degrees (59.39693, 53.42020) is nearer to (60,50); base (50,80): points (50,60) and (50,40), a pick at 300 degrees (55, 41.33975) is nearer to (50,40).
// Arc A1 (0,30), 5, 30 to 150 degrees, base (0,60): the points (0,35) (90 degrees, inside the sweep) and (0,25) (270 degrees, outside) -> only (0,35). A base at a circle's
// centre has no perpendicular.
D8_EXTRA_TEST(Sq14OsnapKeywordPer) {
  OsnapKeywords k;
  for (const char* w : {"PER", "per", "PERP", "perpendicular"}) d8test::Check(ParseOsnapKeywords(w, k) && k.mask == 128 && !k.quick, (std::string("keyword '") + w + "' is the perpendicular snap").c_str());
  d8test::Check(!ParseOsnapKeywords("PE", k) && ParseOsnapKeywords("PAR", k) && k.mask == 8192, "PE is refused; PAR is another snap");
  const SnapScene sc = Scene();
  P2 o{-1, -1};
  d8test::Check(Snap("PER", sc, 6, 0, 0.5, o, 3, 5) && NearP(o, 3, 0), "base (3,5): the foot on the segment (0,0)-(10,0) is (3,0), though the pick is at (6,0)");
  o = {-1, -1};
  d8test::Check(!Snap("PER", sc, 6, 0, 0.5, o, -5, 5) && NearP(o, -1, -1), "base (-5,5): the foot lies beyond the segment end -> no snap");
  d8test::Check(Snap("PER", sc, 6, 0, 0.5, o, 0, 5) && NearP(o, 0, 0), "the foot exactly at the start of the segment is accepted");
  d8test::Check(Snap("PER", sc, 6, 0, 0.5, o, 10, 5) && NearP(o, 10, 0), "the foot exactly at the end of the segment is accepted");
  d8test::Check(Snap("PER", sc, 2.5, 4, 0.01, o, 6, 2) && NearP(o, 2.8, 4.4), "slanted segment: the foot of (6,2) is (2.8,4.4)");
  const double deg = 3.14159265358979323846 / 180;
  d8test::Check(Snap("PER", sc, 50 + 10 * std::cos(20 * deg), 50 + 10 * std::sin(20 * deg), 0.01, o, 80, 50) && NearP(o, 60, 50), "circle, base (80,50), pick at 20 degrees: (60,50)");
  d8test::Check(Snap("PER", sc, 50 + 10 * std::cos(300 * deg), 50 + 10 * std::sin(300 * deg), 0.01, o, 50, 80) && NearP(o, 50, 40), "circle, base (50,80), pick at 300 degrees: (50,40)");
  d8test::Check(Snap("PER", sc, 5 * std::cos(60 * deg), 30 + 5 * std::sin(60 * deg), 0.01, o, 0, 60) && NearP(o, 0, 35), "arc: only the radial point inside the sweep, (0,35)");
  o = {-1, -1};
  d8test::Check(!Snap("PER", sc, 60, 50, 0.01, o, 50, 50) && NearP(o, -1, -1), "a base at the circle's centre has no perpendicular");
}

// D8-AUTOCAD-CENSUS-1344: "Dino 8 provides the Object snap keyword QUI drafting aid: typed keyword for quick."
// Keyword: QUI, qui, QUIC, QUICK are the Quick modifier (no snap bit of their own, mask 0); QU is refused; QUA is the quadrant snap and not Quick;
// "QUI,MID" is Quick with the midpoint snap; NONE with anything else is refused.
// Quick takes the first point found instead of the nearest. Segments Sa (0,0)-(10,0) and Sb (14,0)-(20,0), pick (12,0), aperture 2: both are 2 away (hit). Middles
// (5,0) and (17,0) are 7 and 5 from the pick: nearest -> (17,0); Quick -> the first found, (5,0). Ends (0,0), (10,0), (14,0), (20,0): Quick with END -> (0,0). Without
// Quick the nearest end of the pick (11,0), aperture 3: (10,0) 1 away.
// Quick alone has no snap point: no result.
D8_EXTRA_TEST(Sq14OsnapKeywordQuick) {
  OsnapKeywords k;
  for (const char* w : {"QUI", "qui", "QUIC", "Quick"}) d8test::Check(ParseOsnapKeywords(w, k) && k.mask == 0 && k.quick && !k.none, (std::string("keyword '") + w + "' is the Quick modifier").c_str());
  d8test::Check(!ParseOsnapKeywords("QU", k) && !ParseOsnapKeywords("QUICKLY", k), "QU and QUICKLY are refused");
  d8test::Check(ParseOsnapKeywords("QUA", k) && k.mask == 16 && !k.quick, "QUA is quadrant, not Quick");
  d8test::Check(ParseOsnapKeywords("QUI,MID", k) && k.quick && k.mask == 2 && ParseOsnapKeywords("mid, quick", k) && k.quick && k.mask == 2, "Quick with the midpoint snap, either order");
  d8test::Check(ParseOsnapKeywords("NONE", k) && k.none && k.mask == 0 && !k.quick && ParseOsnapKeywords("NON", k) && k.none, "NONE clears every mode");
  d8test::Check(!ParseOsnapKeywords("NONE,MID", k) && !ParseOsnapKeywords("QUI,NONE", k), "NONE next to another item is refused");
  SnapScene sc;
  sc.segs = {{{0, 0}, {10, 0}}, {{14, 0}, {20, 0}}};
  P2 o{-1, -1};
  d8test::Check(Snap("MID", sc, 12, 0, 2, o) && NearP(o, 17, 0), "without Quick the nearest middle (17,0)");
  d8test::Check(Snap("QUI,MID", sc, 12, 0, 2, o) && NearP(o, 5, 0), "with Quick the first middle found (5,0)");
  d8test::Check(Snap("quick,end", sc, 12, 0, 2, o) && NearP(o, 0, 0), "with Quick the first end found (0,0)");
  d8test::Check(Snap("END", sc, 11, 0, 3, o) && NearP(o, 10, 0), "without Quick the nearest end (10,0)");
  o = {-1, -1};
  d8test::Check(!Snap("QUI", sc, 12, 0, 2, o) && NearP(o, -1, -1), "Quick alone has no point of its own");
  d8test::Check(!Snap("QUI,MID", sc, 12, 5, 2, o) && NearP(o, -1, -1), "Quick finds nothing when no object is under the pick");
}

// D8-AUTOCAD-REQ-0004: "Dino 8 snaps to the centre of every closed shape, polygons included, so that drafting on polygons needs no construction lines."
// The centre of a closed shape is the centre of its area. Circle and ellipse: their centre. Polygons (any winding, any place):
//  triangle (0,0),(6,0),(0,9): the mean of the corners (2,3); the same triangle clockwise (0,0),(0,9),(6,0) gives the same point;
//  rectangle (2,1),(8,1),(8,5),(2,5): (5,3); L shape of the CEN test: (1.5,1); a regular hexagon of circumradius 4 about (7,-3): its centre (7,-3);
//  the L shape moved by (1e6,1e6): (1000001.5,1000001) to 1e-6; the trapezoid (0,0),(6,0),(5,2),(1,2), cut into the middle box [1,5] x [0,2] (area 8, centre (3,1)) and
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
  for (P2& p : far.v) { p.x += 1e6; p.y += 1e6; }
  d8test::Check(PolygonCentre(far, c) && NearP(c, 1000001.5, 1000001, 1e-6), "the L shape moved a million units away: (1000001.5,1000001)");
  SnapPoly trap{{{0, 0}, {6, 0}, {5, 2}, {1, 2}}, true};
  d8test::Check(PolygonCentre(trap, c) && NearP(c, 3, 0.9333333333333333, 1e-9), "trapezoid: (3,0.93333)");
  SnapPoly open = tri;
  open.closed = false;
  SnapPoly two{{{0, 0}, {1, 1}}, true}, line{{{0, 0}, {1, 1}, {2, 2}, {5, 5}}, true};
  d8test::Check(!PolygonCentre(open, c) && !PolygonCentre(two, c) && !PolygonCentre(line, c), "open, two corners, and corners on one line have no centre");
  // The snap on every kind of closed shape in one drawing.
  SnapScene sc = Scene();
  P2 o{-1, -1};
  d8test::Check(Snap("CEN", sc, 1000.5, 2000, 0.1, o) && NearP(o, 1001.5, 2001) && Snap("CEN", sc, 50, 60, 0.1, o) && NearP(o, 50, 50) && Snap("CEN", sc, 100, -6, 0.1, o) && NearP(o, 100, 0),
                "the centre snap works on a polygon, a circle and an ellipse of the same drawing");
  sc.polys.push_back({{{0, 0}, {6, 0}, {0, 9}}, true});
  d8test::Check(Snap("CEN", sc, 3, 4.5, 0.01, o) && NearP(o, 2, 3), "a triangle polygon: pick on its hypotenuse (3,4.5) snaps to (2,3)");
  sc.polys.back().closed = false;
  o = {-1, -1};
  d8test::Check(!Snap("CEN", sc, 3, 4.5, 0.01, o) && NearP(o, -1, -1), "an open polyline of the same corners has no centre to snap to");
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
