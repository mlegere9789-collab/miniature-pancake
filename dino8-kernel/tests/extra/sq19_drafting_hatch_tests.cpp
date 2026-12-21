// SQ19 drafting: filling a boundary with a custom hatch pattern read from PAT text (include/dino8/kernel/cad2d_sq19_hatch.h, cad2d_sq12_lin.h). Every expected value is worked out on paper
// in the comment above the test (spacing of parallel lines, the even-odd rule, dash arithmetic); none is read back from the code under test.
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_sq19_hatch.h"
#include "test_registry.h"

namespace {
namespace c2 = dino8::kernel::cad2d;
namespace sq12 = dino8::kernel::cad2d::sq12;
using c2::P2;
using namespace dino8::kernel::cad2d::sq19;

bool Near(double a, double b, double t = 1e-9) { return std::fabs(a - b) <= t; }
const sq12::HatchPattern* Load(const std::vector<sq12::HatchPattern>& l, const char* name) { return sq12::FindPattern(l, name); }
bool HasSeg(const std::vector<HatchSeg>& s, double ax, double ay, double bx, double by) {
  for (const HatchSeg& g : s)
    if ((Near(g.a.x, ax) && Near(g.a.y, ay) && Near(g.b.x, bx) && Near(g.b.y, by)) || (Near(g.a.x, bx) && Near(g.a.y, by) && Near(g.b.x, ax) && Near(g.b.y, ay))) return true;
  return false;
}

// D8-REVIT-CENSUS-0413 (narrowed): "A custom hatch pattern is read from PAT text (several line families, each with angle, origin, shift, spacing and dashes) and fills a boundary with the lines of that pattern."
// Rectangle R = (0.1,0.1)-(2.1,1.3). The pattern HORZ "0,0,0,0,0.5" has the lines y = 0.5k: y 0.5 and 1.0 cross R (0 is below it, 1.5 above), each from x 0.1 to 2.1: two segments, total length 4. VERT
// "90,0,0,0,0.5": angle 90 turns the spacing (0,0.5) to (-0.5,0): the lines x = -0.5k, so x = 0.5, 1.0, 1.5, 2.0 cross R, each from y 0.1 to 1.3: four segments, total 4.8. SHIFT "0,0.25,0,0.1,0.5" with dashes
// 0.5, -0.25 (period 0.75): line k lies at y 0.5k and starts its dashes at x 0.25 + 0.1k: k = 1 (y 0.5) starts at 0.35, dashes [0.35,0.85], [1.1,1.6], [1.85,2.35] cut to 2.1, and the dash before,
// [-0.4,0.1], ends at the left edge, so nothing: three segments, 1.25 long; k = 2 (y 1.0) starts at 0.45: [-0.3,0.2] cut to [0.1,0.2], [0.45,0.95], [1.2,1.7], [1.95,2.45] cut to [1.95,2.1]: four
// segments, 1.25 long. DIAG "45,0,0,0,1" on the square (0,0)-(3,3) (lines through its corners): the line k is y - x = k sqrt 2 and its chord is (3 - |k| sqrt 2) sqrt 2 long for k = 0, +-1, +-2: the
// length is sqrt 2 (3 + 2 (3 - sqrt 2) + 2 (3 - 2 sqrt 2)) = 15 sqrt 2 - 12 = 9.2132, five segments. GRID "0,0,0,0,1" and "90,0,0,0,1" (two families) on (0.5,0.5)-(2.5,2.5): horizontals y 1 and 2
// and verticals x 1 and 2 (the lines x = -k, k = -1, -2), each 2 long: four segments, total 8. A U shape (0,0),(3,0),(3,2),(2,2),(2,1),(1,1),(1,2),(0,2) with "0,0,0.25,0,0.5" (lines y = 0.25 + 0.5k):
// y 0.25 and 0.75 cross the full width (3 each, one segment each), y 1.25 and 1.75 cross the two arms [0,1] and [2,3] (two segments of 1 each): six segments, 10 long. Scale 2 on HORZ over R: the spacing 1, (SHIFT and U at scale 2 are below)
// the only line y = 1.0, one segment 2 long. A line along an edge is not drawn: the lines y = 0.5k on (0,0.5)-(2,1.5) are y = 0.5, 1.0 and 1.5; 0.5 and 1.5 lie on the edges, so only y = 1.0: one
// segment. PAT text: a name is found in any case, an unknown name has no pattern, a pattern whose spacing is 0 is not loaded, and an empty boundary or a scale of 0 gives nothing.
D8_EXTRA_TEST(Sq19CustomPatHatchFill) {
  const std::string pat =
      "*HORZ, horizontal lines\n0,0,0,0,0.5\n"
      "*VERT, vertical lines\n90,0,0,0,0.5\n"
      "*SHIFT, dashed and shifted\n0,0.25,0,0.1,0.5,0.5,-0.25\n"
      "*DIAG, diagonal\n45,0,0,0,1\n"
      "*GRID, a grid\n0,0,0,0,1\n90,0,0,0,1\n"
      "*U, horizontals offset\n0,0,0.25,0,0.5\n"
      "*BAD, zero spacing\n0,0,0,0,0\n"
      "*VX, one vertical line\n90,1,0,0,100\n"
      "*ZERO, only a zero dash\n0,0,0,0,0.5,0\n"
      "*LONG, long dashes\n0,0,0,0,0.5,2,-1\n"
      "*TWO, two dashes in a period\n0,0,0,0,0.5,0.5,-0.25,0.25,-0.5\n"
      "*DOT, dash and dots\n0,0,0,0,1,0.5,-0.25,0,-0.25\n";
  const std::vector<sq12::HatchPattern> lib = sq12::ParsePat(pat);
  d8test::Check(lib.size() == 11 && Load(lib, "horz") && Load(lib, "GRID") && !Load(lib, "BAD") && !Load(lib, "NOPE"), "eleven patterns load, any case; the zero spacing one does not; an unknown name has none");
  d8test::Check(Load(lib, "GRID")->lines.size() == 2, "GRID has two families");
  const std::vector<P2> r{{0.1, 0.1}, {2.1, 0.1}, {2.1, 1.3}, {0.1, 1.3}};
  std::vector<HatchSeg> s = HatchSegments(*Load(lib, "HORZ"), r);
  d8test::Check(s.size() == 2 && HasSeg(s, 0.1, 0.5, 2.1, 0.5) && HasSeg(s, 0.1, 1.0, 2.1, 1.0) && Near(HatchLength(s), 4), "HORZ: y 0.5 and 1.0, 4 long");
  s = HatchSegments(*Load(lib, "VERT"), r);
  d8test::Check(s.size() == 4 && HasSeg(s, 0.5, 0.1, 0.5, 1.3) && HasSeg(s, 1.0, 0.1, 1.0, 1.3) && HasSeg(s, 1.5, 0.1, 1.5, 1.3) && HasSeg(s, 2.0, 0.1, 2.0, 1.3) && Near(HatchLength(s), 4.8), "VERT: x 0.5, 1.0, 1.5, 2.0, 4.8 long");
  s = HatchSegments(*Load(lib, "SHIFT"), r);
  d8test::Check(s.size() == 7 && Near(HatchLength(s), 2.5), "SHIFT: seven dashes, 2.5 long");
  d8test::Check(HasSeg(s, 0.35, 0.5, 0.85, 0.5) && HasSeg(s, 1.1, 0.5, 1.6, 0.5) && HasSeg(s, 1.85, 0.5, 2.1, 0.5), "SHIFT: the dashes of y 0.5");
  d8test::Check(HasSeg(s, 0.1, 1.0, 0.2, 1.0) && HasSeg(s, 0.45, 1.0, 0.95, 1.0) && HasSeg(s, 1.2, 1.0, 1.7, 1.0) && HasSeg(s, 1.95, 1.0, 2.1, 1.0), "SHIFT: the dashes of y 1.0");
  const std::vector<P2> sq{{0, 0}, {3, 0}, {3, 3}, {0, 3}};
  s = HatchSegments(*Load(lib, "DIAG"), sq);
  d8test::Check(s.size() == 5 && Near(HatchLength(s), 15 * std::sqrt(2.0) - 12, 1e-9), "DIAG: five segments");
  d8test::Check(HasSeg(s, 0, 0, 3, 3), "DIAG: the line through the corners is the full diagonal");
  const std::vector<P2> sq2{{0.5, 0.5}, {2.5, 0.5}, {2.5, 2.5}, {0.5, 2.5}};
  s = HatchSegments(*Load(lib, "GRID"), sq2);
  d8test::Check(s.size() == 4 && Near(HatchLength(s), 8) && HasSeg(s, 0.5, 1, 2.5, 1) && HasSeg(s, 0.5, 2, 2.5, 2) && HasSeg(s, 1, 0.5, 1, 2.5) && HasSeg(s, 2, 0.5, 2, 2.5), "GRID: two families, 8 long");
  const std::vector<P2> u{{0, 0}, {3, 0}, {3, 2}, {2, 2}, {2, 1}, {1, 1}, {1, 2}, {0, 2}};
  s = HatchSegments(*Load(lib, "U"), u);
  d8test::Check(s.size() == 6 && Near(HatchLength(s), 10) && HasSeg(s, 0, 0.25, 3, 0.25) && HasSeg(s, 0, 0.75, 3, 0.75) && HasSeg(s, 0, 1.25, 1, 1.25) && HasSeg(s, 2, 1.25, 3, 1.25) && HasSeg(s, 0, 1.75, 1, 1.75) && HasSeg(s, 2, 1.75, 3, 1.75),
                "U shape: six segments, the arms are two pieces, 10 long");
  s = HatchSegments(*Load(lib, "HORZ"), r, 2);
  d8test::Check(s.size() == 1 && HasSeg(s, 0.1, 1.0, 2.1, 1.0), "scale 2: spacing 1, the one line y = 1.0");
  // Scale 2 scales origin, shift, spacing and dashes together: SHIFT has lines y = 1.0 k, k = 1 at y 1.0 starting its dashes (1.0 on, 0.5 off, period 1.5) at x = 0.5 + 0.2 = 0.7: [0.7,1.7] and the
  // dash before it [-0.8,0.2] cut to [0.1,0.2] (the next one starts at 2.2, outside): two segments, 1.1 long. U has the origin y 0.25, scaled 0.5, spacing 1: the lines y = 0.5 + k, one line y = 0.5 crosses R.
  s = HatchSegments(*Load(lib, "SHIFT"), r, 2);
  d8test::Check(s.size() == 2 && HasSeg(s, 0.1, 1.0, 0.2, 1.0) && HasSeg(s, 0.7, 1.0, 1.7, 1.0) && Near(HatchLength(s), 1.1), "scale 2 on SHIFT: [0.1,0.2] and [0.7,1.7] on y = 1.0");
  s = HatchSegments(*Load(lib, "U"), r, 2);
  d8test::Check(s.size() == 1 && HasSeg(s, 0.1, 0.5, 2.1, 0.5), "scale 2 on U: the origin moves to y 0.5, one line");
  const std::vector<P2> edge{{0, 0.5}, {2, 0.5}, {2, 1.5}, {0, 1.5}};
  s = HatchSegments(*Load(lib, "HORZ"), edge);
  d8test::Check(s.size() == 1 && HasSeg(s, 0, 1.0, 2, 1.0), "lines along the edges are not drawn");
  // Lines along each edge of a rectangle are left out whatever the edge: VERT on (0,0.5)-(2,1.5) has the lines x = 0 and 2 on the vertical edges (left out) and x 0.5, 1.0, 1.5 inside: three segments, 3 long.
  s = HatchSegments(*Load(lib, "VERT"), edge);
  d8test::Check(s.size() == 3 && HasSeg(s, 0.5, 0.5, 0.5, 1.5) && HasSeg(s, 1.0, 0.5, 1.0, 1.5) && HasSeg(s, 1.5, 0.5, 1.5, 1.5) && Near(HatchLength(s), 3), "lines along the vertical edges are left out too");
  // A line that lies on the extension of an edge but not on the boundary is drawn: the U shape with the one vertical line x = 1 (VX) is cut by the bottom edge and the notch edge (1,1)-(2,1), so the segment
  // (1,0)-(1,1) is drawn although its middle (1,0.5) is on the line through the notch edge (1,1)-(1,2).
  s = HatchSegments(*Load(lib, "VX"), u);
  d8test::Check(s.size() == 1 && HasSeg(s, 1, 0, 1, 1), "a line on the extension of an edge, off the boundary, is drawn: (1,0)-(1,1)");
  // A triangle (0,0),(4,0),(0,4) with HORZ (y = 0.5k): y 0.5 to 3.5 give chords 4 - y (the bottom edge y = 0 is left out, the apex y = 4 has no length): seven segments, 28 - 14 = 14 long.
  const std::vector<P2> tri{{0, 0}, {4, 0}, {0, 4}};
  s = HatchSegments(*Load(lib, "HORZ"), tri);
  d8test::Check(s.size() == 7 && Near(HatchLength(s), 14) && HasSeg(s, 0, 0.5, 3.5, 0.5) && HasSeg(s, 0, 3.5, 0.5, 3.5), "triangle: seven chords, 14 long");
  // A house (0,0),(4,0),(4,2),(2,4),(0,2) with HORZ: y 0.5 to 2.0 are 4 wide, y 2.5, 3.0, 3.5 are 3, 2, 1 wide (width 2 (4 - y) above 2, between x = y - 2 and x = 6 - y): seven segments, 4 4 4 4 3 2 1 = 22 long.
  const std::vector<P2> house{{0, 0}, {4, 0}, {4, 2}, {2, 4}, {0, 2}};
  s = HatchSegments(*Load(lib, "HORZ"), house);
  d8test::Check(s.size() == 7 && Near(HatchLength(s), 22) && HasSeg(s, 0, 2.0, 4, 2.0) && HasSeg(s, 0.5, 2.5, 3.5, 2.5) && HasSeg(s, 1.5, 3.5, 2.5, 3.5), "house: seven segments, 22 long");
  // The same house with VERT (lines x = 0.5k, from the origin 0 and 4 along the edges): x 0 and 4 lie on the left and right edges and are left out, x 0.5 to 2.0 have the height x + 2 (up to the roof edge
  // y = x + 2): 2.5, 3, 3.5, 4; x 2.5 to 3.5 have the height 6 - x: 3.5, 3, 2.5: seven segments, 22 long, none on x = 0 or x = 4.
  s = HatchSegments(*Load(lib, "VERT"), house);
  bool on_edges = false;
  for (const HatchSeg& g : s) on_edges = on_edges || Near(g.a.x, 0) || Near(g.a.x, 4);
  d8test::Check(s.size() == 7 && Near(HatchLength(s), 22) && !on_edges && HasSeg(s, 0.5, 0, 0.5, 2.5) && HasSeg(s, 2.0, 0, 2.0, 4.0) && HasSeg(s, 3.5, 0, 3.5, 2.5), "house, vertical lines: seven segments, 22 long, none along the side edges");
  // Dashes. A family whose only dash number is 0 has no period and is drawn solid: 2 segments, 4 long on R. LONG (2 on, 1 off, period 3) on (7.2,0.1)-(9.9,1.3), lines y 0.5 and 1.0: the dashes
  // [6,8] and [9,11] cut to [7.2,8.0] and [9.0,9.9]: two per line, 1.7 per line, 3.4 in all. TWO (0.5 on, 0.25 off, 0.25 on, 0.5 off, period 1.5) on R: [0.1,0.5], [0.75,1.0], [1.5,2.0] per line (the
  // next dash [2.25,2.5] is outside): six segments, 0.4 + 0.25 + 0.5 = 1.15 per line, 2.3 in all. DOT (0.5 on, 0.25 off, a dot, 0.25 off, period 1) on R, the one line y = 1.0: dashes [0.1,0.5], [1.0,1.5],
  // [2.0,2.1] and dots at x 0.75 and 1.75: five segments, 1.0 long.
  s = HatchSegments(*Load(lib, "ZERO"), r);
  d8test::Check(s.size() == 2 && Near(HatchLength(s), 4), "a pattern of only a zero dash is solid");
  const std::vector<P2> far{{7.2, 0.1}, {9.9, 0.1}, {9.9, 1.3}, {7.2, 1.3}};
  s = HatchSegments(*Load(lib, "LONG"), far);
  d8test::Check(s.size() == 4 && Near(HatchLength(s), 3.4) && HasSeg(s, 7.2, 0.5, 8.0, 0.5) && HasSeg(s, 9.0, 0.5, 9.9, 0.5) && HasSeg(s, 7.2, 1.0, 8.0, 1.0) && HasSeg(s, 9.0, 1.0, 9.9, 1.0), "LONG far from the origin: [7.2,8.0] and [9.0,9.9] on both lines");
  s = HatchSegments(*Load(lib, "TWO"), r);
  d8test::Check(s.size() == 6 && Near(HatchLength(s), 2.3) && HasSeg(s, 0.1, 1.0, 0.5, 1.0) && HasSeg(s, 0.75, 1.0, 1.0, 1.0) && HasSeg(s, 1.5, 1.0, 2.0, 1.0) && HasSeg(s, 0.75, 0.5, 1.0, 0.5), "TWO: three dashes per line");
  s = HatchSegments(*Load(lib, "DOT"), r);
  d8test::Check(s.size() == 5 && Near(HatchLength(s), 1.0) && HasSeg(s, 0.1, 1, 0.5, 1) && HasSeg(s, 0.75, 1, 0.75, 1) && HasSeg(s, 1.0, 1, 1.5, 1) && HasSeg(s, 1.75, 1, 1.75, 1) && HasSeg(s, 2.0, 1, 2.1, 1), "DOT: three dashes and two dots");
  d8test::Check(HatchSegments(*Load(lib, "HORZ"), {}).empty() && HatchSegments(*Load(lib, "HORZ"), r, 0).empty() && HatchSegments(*Load(lib, "HORZ"), {{0, 0}, {1, 1}}).empty(), "no boundary or no scale: nothing");
}

}  // namespace
