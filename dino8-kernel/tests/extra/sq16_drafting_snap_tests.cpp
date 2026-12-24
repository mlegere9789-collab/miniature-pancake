// SQ16 drafting: the typed object-snap keywords NOD (node), APP (apparent intersection) and NON (none), with the point each gives and the modes in force for a pick
// (include/dino8/kernel/cad2d_sq14_snap.h). Every expected point is worked out on paper in the comment above its test; none is read back from the code under test.
#include <cctype>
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
bool Hits(const std::string& kw, const SnapScene& sc, P2 pick, double ap, double ex, double ey) {
  P2 o{-777, -777};
  return OverrideSnap(kw, sc, pick, {0, 0}, ap, o) && Near(o.x, ex) && Near(o.y, ey);
}
bool Misses(const std::string& kw, const SnapScene& sc, P2 pick, double ap) {
  P2 o{-777, -777};
  return !OverrideSnap(kw, sc, pick, {0, 0}, ap, o) && Near(o.x, -777) && Near(o.y, -777);
}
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
std::string Lower(std::string s) {
  for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}
// The whole keyword table, written from the object-snap bit list (1 end, 2 mid, 4 centre, 8 node, 16 quadrant, 32 intersection, 64 insertion, 128 perpendicular, 256 tangent, 512 nearest,
// 2048 apparent intersection, 4096 extension, 8192 parallel; Quick is no bit, NONE has none): each word in full, cut to three letters, in lower case, with spaces. Every keyword of this
// file's rows runs it, so no keyword can be changed without the row noticing.
void CheckKeywordTable(const char* row) {
  struct E { const char* full; int bit; };
  const E table[13] = {{"ENDPOINT", 1},  {"MIDPOINT", 2},       {"CENTER", 4},    {"NODE", 8},        {"QUADRANT", 16},   {"INTERSECTION", 32}, {"INSERTION", 64},
                       {"PERPENDICULAR", 128}, {"TANGENT", 256}, {"NEAREST", 512}, {"APPARENT", 2048}, {"EXTENSION", 4096}, {"PARALLEL", 8192}};
  bool all = true;
  for (const E& e : table) {
    const std::string full = e.full, three = full.substr(0, 3);
    all = all && Parses(full, e.bit) && Parses(three, e.bit) && Parses(Lower(full), e.bit) && Parses("  " + three + " ", e.bit) && Refused(full.substr(0, 2)) && Refused(full + "S") && Refused(three.substr(0, 2) + "Z");
  }
  d8test::Check(all, (std::string(row) + ": all thirteen snap keywords: full, three letters, any case, spaces; two letters, a longer word and a wrong word refused").c_str());
  d8test::Check(Parses("QUI", 0, true) && Parses("NONE", 0, false, true) && Parses("non", 0, false, true) && Refused("NONE,MID") && Refused("MID,NONE") && Refused("NONE,NONE") && Refused("NONE,") && Refused(""), (std::string(row) + ": QUI is Quick, NONE stands alone").c_str());
}

// D8-AUTOCAD-CENSUS-1333: "Dino 8 provides the Object snap keyword NOD drafting aid: typed keyword for node."
// Keyword: NOD, nod, NODE, node (spaces round it allowed) are the node snap (bit 8, no other bit, no Quick); NO (two letters), NODES and NOX are refused; NOD is not NON (none) and not NEA (nearest, 512);
// "NOD,CEN" is 8 + 4 = 12. The point: the node snap gives the position of a point object under the pick (its distance from the pick is at most the aperture, the edge included) and nothing else:
// nodes N0 (3,4), N1 (10,0), N2 (10.5,0.5) and the segment (0,0)-(10,0). Pick (3,4.3) with aperture 0.5 finds (3,4); aperture 0.3 finds it (0.3 away, the edge) and 0.29 does not. Pick (10.2,0.2) aperture 1: N1 is
// sqrt(0.08) = 0.283 away and N2 sqrt(0.09+0.09) = 0.424 away -> (10,0); with the nodes listed N2 first, Quick takes the first found (10.5,0.5). Two nodes (0,0) and (2,0), pick (1,0), aperture 1: both 1 away ->
// the first of the list, the reversed list the other. A pick on the segment at (5,0) finds nothing: ends and middles of segments are not nodes (END finds (0,0) or (10,0) there, so the same pick with END shows the
// difference); a scene without nodes finds nothing.
D8_EXTRA_TEST(Sq16OsnapKeywordNod) {
  CheckKeywordTable("NOD");
  d8test::Check(Parses("NOD", 8) && Parses("nod", 8) && Parses("NODE", 8) && Parses("node", 8) && Parses(" nod ", 8) && Refused("NO") && Refused("NODES") && Refused("NOX"), "NOD, nod, NODE and node are the node snap; NO, NODES and NOX are refused");
  d8test::Check(!Parses("NOD", 0, false, true) && !Parses("NON", 8) && Parses("NON", 0, false, true) && !Parses("NEA", 8) && Parses("NEA", 512) && Parses("NOD,CEN", 12), "NOD is not NON and not NEA; NOD,CEN is 12");
  SnapScene sc;
  sc.nodes = {{3, 4}, {10, 0}, {10.5, 0.5}};
  sc.segs = {{{0, 0}, {10, 0}}};
  d8test::Check(Hits("NOD", sc, {3, 4.3}, 0.5, 3, 4) && Hits("NOD", sc, {3, 5}, 1, 3, 4) && Misses("NOD", sc, {3, 5}, 0.999) && Misses("NOD", sc, {3, 4.3}, 0.29), "a node under the pick: at the edge of the aperture a hit, just inside it not");
  d8test::Check(Hits("NOD", sc, {10.2, 0.2}, 1, 10, 0), "the nearer of two nodes under the pick: (10,0)");
  SnapScene rev;
  rev.nodes = {{10.5, 0.5}, {10, 0}};
  d8test::Check(Hits("NOD", rev, {10.2, 0.2}, 1, 10, 0) && Hits("QUI,NOD", rev, {10.2, 0.2}, 1, 10.5, 0.5) && Hits("QUI,NOD", sc, {10.2, 0.2}, 1, 10, 0), "Quick takes the first found, not the nearest");
  SnapScene tie, tie2;
  tie.nodes = {{0, 0}, {2, 0}};
  tie2.nodes = {{2, 0}, {0, 0}};
  d8test::Check(Hits("NOD", tie, {1, 0}, 1, 0, 0) && Hits("NOD", tie2, {1, 0}, 1, 2, 0), "two nodes the same distance away: the first of the list");
  SnapScene segs_only;
  segs_only.segs = {{{0, 0}, {10, 0}}};
  d8test::Check(Misses("NOD", segs_only, {5, 0}, 1) && Misses("NOD", segs_only, {0.1, 0}, 1) && Hits("END", segs_only, {0.1, 0}, 1, 0, 0) && Hits("MID", segs_only, {5, 0}, 1, 5, 0),
                "segments have no nodes: NOD finds nothing where END and MID find their points");
  d8test::Check(Misses("NOD", sc, {5, 0}, 1), "a pick on the segment away from every node finds nothing");
  // Other objects have no nodes either. The middle of the sloped segment (0,0)-(4,6) is (2,3) (half of each coordinate); the circle of radius 5 about the origin has its centre (0,0) and no ends; the
  // quarter arc from 0 to 90 degrees has the ends (5,0) and (0,5). A pick 0.5 beyond either end of the segment (0,0)-(10,0) is inside an aperture of 1, a pick 2 away is not.
  SnapScene slope, circ, quarter;
  slope.segs = {{{0, 0}, {4, 6}}};
  circ.arcs = {{{0, 0}, 5, 0, 360}};
  quarter.arcs = {{{0, 0}, 5, 0, 90}};
  d8test::Check(Hits("MID", slope, {2.1, 3}, 0.5, 2, 3) && Misses("NOD", slope, {2.1, 3}, 0.5) && Hits("CEN", circ, {3, 4.1}, 0.5, 0, 0) && Misses("NOD", circ, {3, 4.1}, 0.5) && Misses("END", circ, {3, 4.1}, 0.5) &&
                    Hits("END", quarter, {5.1, 0.1}, 0.5, 5, 0) && Misses("NOD", quarter, {5.1, 0.1}, 0.5),
                "NOD finds nothing among segments, circles and arcs, where MID, CEN and END find (2,3), (0,0) and (5,0)");
  d8test::Check(Hits("END", segs_only, {10.5, 0}, 1, 10, 0) && Hits("END", segs_only, {-0.5, 0}, 1, 0, 0) && Misses("END", segs_only, {12, 0}, 1) && Misses("END", segs_only, {-2, 0}, 1),
                "a pick beyond the end of a segment counts its distance from the end, not from the line");
  d8test::Check(Hits("END,NOD", sc, {10.02, 0.02}, 0.5, 10, 0), "END,NOD: both modes count, the end of the segment and the node coincide at (10,0)");
  d8test::Check(Hits("NOD,MID", sc, {5, 0.2}, 0.5, 5, 0) && Hits("NOD,MID", sc, {3, 4.1}, 0.5, 3, 4), "NOD,MID: the middle of the segment under one pick and the node under another");
  SnapScene none;
  d8test::Check(Misses("NOD", none, {0, 0}, 5), "a scene without nodes finds nothing");
}

// D8-AUTOCAD-CENSUS-1340: "Dino 8 provides the Object snap keyword APP drafting aid: typed keyword for apparent intersection."
// Keyword: APP, app, APPA, APPARENT (spaces round it allowed) are the apparent-intersection snap (bit 2048, no other bit); AP (two letters), APPARENTS and APX are refused; "APP,END" is 2048 + 1 = 2049.
// The point: two segments in space that are both under the pick and whose views from above cross (ends included) in one point give that point of the view, whether or not they meet in space.
// A (0,0,0)-(10,10,5) and B (0,10,3)-(10,0,3) cross in the view at (5,5) (A is at height 2.5 there and B at 3, so they do not meet). Pick (5.2,4.9) with aperture 1 -> (5,5); aperture 0.2 does not
// reach A (the distance of the pick from the line y = x is 0.3/sqrt 2 = 0.212): nothing. C (0,0,0)-(2,2,0) and D (0,10,0)-(10,0,0): their lines cross at (5,5) beyond the end of C, so the views do not cross:
// pick (4,4) aperture 3 (both under it) finds nothing. E (0,0,0)-(10,0,0) and F (0,1,5)-(10,1,5) are parallel in the view: nothing; E and E2 (3,0,1)-(8,0,2) on one line: nothing. G (0,0,0)-(4,4,0)
// and H (4,4,9)-(8,0,9) meet at their ends (4,4): pick (4.1,3.9) -> (4,4). With A, B and I (0,6,0)-(10,6,0): A and I cross at (6,6); pick (5.2,5.1), aperture 1.5: A-B at (5,5) is 0.22 away, A-I at (6,6) is
// 1.1 away -> (5,5); the list I, A, B with Quick takes the first pair found, (I,A) -> (6,6). A pick outside the aperture of one of the two segments finds nothing: pick (5.9,6) aperture 1 is 0.07 from A and 1.34 from B,
// so only A and I count -> (6,6). The other keywords do not find it: END on this scene finds nothing (no plain segments).
D8_EXTRA_TEST(Sq16OsnapKeywordApp) {
  CheckKeywordTable("APP");
  d8test::Check(Parses("APP", 2048) && Parses("app", 2048) && Parses("APPA", 2048) && Parses("APPARENT", 2048) && Parses(" app ", 2048) && Refused("AP") && Refused("APPARENTS") && Refused("APX") && Parses("APP,END", 2049),
                "APP, app, APPA and APPARENT are the apparent intersection; AP, APPARENTS and APX are refused; APP,END is 2049");
  SnapScene s;
  s.segs3 = {{0, 0, 0, 10, 10, 5}, {0, 10, 3, 10, 0, 3}};
  d8test::Check(Hits("APP", s, {5.2, 4.9}, 1, 5, 5) && Misses("APP", s, {5.2, 4.9}, 0.2) && Hits("APP", s, {5.2, 4.9}, 0.22, 5, 5), "A and B cross in the view at (5,5): found with aperture 1 and 0.22, not with 0.2");
  SnapScene ext, ext2;
  ext.segs3 = {{0, 0, 0, 2, 2, 0}, {0, 10, 0, 10, 0, 0}};
  ext2.segs3 = {{0, 10, 0, 10, 0, 0}, {0, 0, 0, 2, 2, 0}};
  d8test::Check(Misses("APP", ext, {4, 4}, 3) && Misses("APP", ext2, {4, 4}, 3) && Misses("QUI,APP", ext, {4, 4}, 3) && Misses("QUI,APP", ext2, {4, 4}, 3),
                "the lines cross beyond the end of one segment (either of the two): no apparent intersection, with Quick too");
  SnapScene par;
  par.segs3 = {{0, 0, 0, 10, 0, 0}, {0, 1, 5, 10, 1, 5}};
  d8test::Check(Misses("APP", par, {5, 0.5}, 2) && Misses("QUI,APP", par, {5, 0.5}, 2), "parallel in the view: nothing");
  SnapScene col;
  col.segs3 = {{0, 0, 0, 10, 0, 0}, {3, 0, 1, 8, 0, 2}};
  d8test::Check(Misses("APP", col, {5, 0}, 2) && Misses("QUI,APP", col, {5, 0}, 2), "on one line in the view: nothing");
  SnapScene ends;
  ends.segs3 = {{0, 0, 0, 4, 4, 0}, {4, 4, 9, 8, 0, 9}};
  d8test::Check(Hits("APP", ends, {4.1, 3.9}, 0.5, 4, 4), "meeting at their ends in the view: (4,4)");
  // Meeting at (4,4) with the second segment running along y = 4 to (8,4): the pick (4.5,4) is 0.5 from the end of the first and on the second, aperture 1.5 -> (4,4); the pick (6,4) is on the
  // second but 2 from the end of the first (the line y = x is only 1.414 away, beyond the end), so with aperture 1.5 nothing; the pick (2.5,4) is 1.5 before the start of the second -> nothing at 1.2.
  SnapScene ends2;
  ends2.segs3 = {{0, 0, 0, 4, 4, 0}, {4, 4, 9, 8, 4, 9}};
  d8test::Check(Hits("APP", ends2, {4.5, 4}, 1.5, 4, 4) && Misses("APP", ends2, {6, 4}, 1.5) && Misses("APP", ends2, {2.5, 4}, 1.2), "the distance of the pick from a segment stops at its ends");
  SnapScene three;
  three.segs3 = {{0, 0, 0, 10, 10, 5}, {0, 10, 3, 10, 0, 3}, {0, 6, 0, 10, 6, 0}};
  d8test::Check(Hits("APP", three, {5.2, 5.1}, 1.5, 5, 5) && Hits("APP", three, {5.9, 6}, 1, 6, 6), "of several crossings the nearest to the pick; a segment not under the pick does not count");
  SnapScene q;
  q.segs3 = {{0, 6, 0, 10, 6, 0}, {0, 0, 0, 10, 10, 5}, {0, 10, 3, 10, 0, 3}};
  d8test::Check(Hits("QUI,APP", q, {5.2, 5.1}, 1.5, 6, 6) && Hits("APP", q, {5.2, 5.1}, 1.5, 5, 5), "Quick takes the first pair found: (6,6); without it the nearest (5,5)");
  d8test::Check(Misses("END", s, {5.2, 4.9}, 1) && Misses("MID", s, {5.2, 4.9}, 1) && Misses("INT", s, {5.2, 4.9}, 1), "the other modes find nothing in a scene of segments in space");
  SnapScene none;
  d8test::Check(Misses("APP", none, {0, 0}, 5), "an empty scene finds nothing");
}

// D8-AUTOCAD-CENSUS-1343: "Dino 8 provides the Object snap keyword NON drafting aid: typed keyword for none."
// Keyword: NON, none, NONE (spaces round it allowed) switch every object snap off for the pick (the none flag, no bit); NO (two letters) and NONES are refused; NONE next to another keyword (NONE,MID or MID,NONE) is
// refused. Modes in force for one pick, with the running modes END + CEN + INT + EXT = 1 + 4 + 32 + 4096 = 4133 (the starting value of OSMODE): no typed word -> 4133; "NON" -> 0; "MID" -> 2 (the typed
// list replaces the running modes for that pick); "MID,CEN" -> 6; a bad word -> -1. With the running snaps suppressed (bit 16384 added) no typed word -> 0 and "END" -> 1. After the pick the running modes
// are still 4133 (the store is not changed). The point: with a segment (0,0)-(10,0), pick (0.1,0.05) aperture 1: END finds (0,0) and NON finds nothing, whatever the running modes; NON,END is refused and finds nothing.
D8_EXTRA_TEST(Sq16OsnapKeywordNon) {
  CheckKeywordTable("NON");
  d8test::Check(Parses("NON", 0, false, true) && Parses("none", 0, false, true) && Parses("NONE", 0, false, true) && Parses(" non ", 0, false, true) && Refused("NO") && Refused("NONES") && Refused("NONE,MID") && Refused("MID,NONE"),
                "NON, none and NONE are the none keyword; NO and NONES are refused; NONE next to another keyword is refused");
  sv::Store s(false);
  d8test::Check(s.Num("OSMODE") == 4133, "the running modes at the start: 4133");
  d8test::Check(PickSnapMask(s, "") == 4133 && PickSnapMask(s, "  ") == 4133 && PickSnapMask(s, "NON") == 0 && PickSnapMask(s, "none") == 0 && PickSnapMask(s, "MID") == 2 && PickSnapMask(s, "MID,CEN") == 6 && PickSnapMask(s, "XYZ") == -1 &&
                    PickSnapMask(s, "NONE,MID") == -1,
                "no typed word: the running modes; NON: none; MID replaces them; a bad word: -1");
  d8test::Check(s.Num("OSMODE") == 4133, "a pick does not change the running modes");
  s.SetNumber("OSMODE", 4133 + 16384);
  d8test::Check(PickSnapMask(s, "") == 0 && PickSnapMask(s, "END") == 1 && PickSnapMask(s, "NON") == 0, "running snaps suppressed: no typed word gives none, a typed override still works");
  s.SetNumber("OSMODE", 0);
  d8test::Check(PickSnapMask(s, "") == 0 && PickSnapMask(s, "CEN") == 4, "no running modes: none, and a typed override still works");
  SnapScene sc;
  sc.segs = {{{0, 0}, {10, 0}}};
  d8test::Check(Hits("END", sc, {0.1, 0.05}, 1, 0, 0) && Misses("NON", sc, {0.1, 0.05}, 1) && Misses("none", sc, {0.1, 0.05}, 1) && Misses("NON,END", sc, {0.1, 0.05}, 1) && Misses("END,NON", sc, {0.1, 0.05}, 1),
                "END finds the end, NON finds nothing, NONE next to END is refused and finds nothing");
}

}  // namespace
