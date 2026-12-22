// SQ23 drafting: dash lengths and line offsets of hatch pattern lines (cad2d_sq12_lin.h ParsePat, cad2d_sq19_hatch.h HatchSegments).
// Row D8-AUTOCAD-HATCH-0030: "interpret dash lengths in hatch pattern lines (positive is drawn, negative is a gap, zero is a dot, up to six per line, cycling from the
// origin) and apply the delta-x shift and delta-y spacing for offsetting successive lines".
// Oracle: the plain layout of a pattern line "angle, x-origin, y-origin, delta-x, delta-y, dash, ..." and plane geometry, worked out by hand. Line k of a family passes
// through the origin moved by k times (delta-x along the line direction, delta-y across it); on it the dash numbers repeat from that moved origin in both directions: a
// positive number draws that length, a negative number leaves a gap of that length, 0 draws a dot at the place reached. With the pattern "dash 0.5, gap 0.25, dot, gap 0.25"
// one repeat is 1.0 long, the dash covers [0, 0.5] of it and the dot sits at 0.75.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_sq12_lin.h"
#include "dino8/kernel/cad2d_sq19_hatch.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::cad2d;
using dino8::kernel::cad2d::sq19::HatchSeg;
using dino8::kernel::cad2d::sq19::HatchSegments;

bool Near(double a, double b, double t = 1e-9) { return std::fabs(a - b) <= t; }
bool Has(const std::vector<HatchSeg>& s, double ax, double ay, double bx, double by) {
  for (const HatchSeg& g : s)
    if ((Near(g.a.x, ax) && Near(g.a.y, ay) && Near(g.b.x, bx) && Near(g.b.y, by)) || (Near(g.a.x, bx) && Near(g.a.y, by) && Near(g.b.x, ax) && Near(g.b.y, ay))) return true;
  return false;
}
int Dots(const std::vector<HatchSeg>& s) {
  int n = 0;
  for (const HatchSeg& g : s)
    if (Near(g.a.x, g.b.x, 1e-12) && Near(g.a.y, g.b.y, 1e-12)) ++n;
  return n;
}
double Length(const std::vector<HatchSeg>& s) {
  double t = 0;
  for (const HatchSeg& g : s) t += std::hypot(g.b.x - g.a.x, g.b.y - g.a.y);
  return t;
}
const sq12::HatchPattern* One(const std::vector<sq12::HatchPattern>& lib) { return lib.size() == 1 ? &lib[0] : nullptr; }

D8_EXTRA_TEST(Sq23HatchDashLengthsCycleFromTheShiftedOrigin) {
  // Angle 0, origin (0,0), delta-x 0.3, delta-y 1, dash 0.5, gap 0.25, dot, gap 0.25. Boundary x 0 to 3, y 0.5 to 2.5: the lines y = 1 and y = 2 (y = 0 and y = 3 are outside).
  const std::vector<sq12::HatchPattern> lib = sq12::ParsePat("*SHIFTDOT, dash gap dot gap\n0, 0,0, 0.3,1, 0.5,-0.25,0,-0.25\n");
  const sq12::HatchPattern* pat = One(lib);
  d8test::Check(pat != nullptr && pat->lines.size() == 1 && pat->lines[0].dashes == std::vector<double>({0.5, -0.25, 0, -0.25}), "the pattern line reads with the four dash numbers 0.5 -0.25 0 -0.25");
  if (!pat) return;
  const std::vector<P2> r{{0, 0.5}, {3, 0.5}, {3, 2.5}, {0, 2.5}};
  const std::vector<HatchSeg> s = HatchSegments(*pat, r);
  // Line y = 1 (k = 1): origin x 0.3. Repeats start at 0.3 + n: dashes [0.3,0.8] [1.3,1.8] [2.3,2.8]; dots at start + 0.75: 0.05 1.05 2.05 (3.05 is outside).
  d8test::Check(Has(s, 0.3, 1, 0.8, 1) && Has(s, 1.3, 1, 1.8, 1) && Has(s, 2.3, 1, 2.8, 1), "y = 1: dashes [0.3,0.8] [1.3,1.8] [2.3,2.8], the cycle starts at the shifted origin 0.3");
  d8test::Check(Has(s, 0.05, 1, 0.05, 1) && Has(s, 1.05, 1, 1.05, 1) && Has(s, 2.05, 1, 2.05, 1), "y = 1: dots at 0.05, 1.05 and 2.05");
  // Line y = 2 (k = 2): origin x 0.6: dashes [0.6,1.1] [1.6,2.1] [2.6,3.1 cut to 3] and the dash before the boundary [-0.4,0.1] cut to [0,0.1]; dots at 0.35 1.35 2.35.
  d8test::Check(Has(s, 0.6, 2, 1.1, 2) && Has(s, 1.6, 2, 2.1, 2) && Has(s, 2.6, 2, 3.0, 2) && Has(s, 0.0, 2, 0.1, 2), "y = 2: dashes [0,0.1] [0.6,1.1] [1.6,2.1] [2.6,3], origin shifted by 2 * 0.3");
  d8test::Check(Has(s, 0.35, 2, 0.35, 2) && Has(s, 1.35, 2, 1.35, 2) && Has(s, 2.35, 2, 2.35, 2), "y = 2: dots at 0.35, 1.35 and 2.35");
  // Nothing else: 13 pieces (7 dashes, 6 dots), six dots, total dash length 1.5 + 1.5 = 3, and no piece off the two lines.
  bool on_lines = true;
  for (const HatchSeg& g : s) on_lines = on_lines && (Near(g.a.y, 1) || Near(g.a.y, 2)) && Near(g.a.y, g.b.y);
  d8test::Check(s.size() == 13 && Dots(s) == 6 && Near(Length(s), 3.0) && on_lines, "13 pieces: seven dashes and six dots, 3 long in all, only on y = 1 and y = 2");
  // Delta-x 0: both lines start their cycle at x = 0 (dashes [0,0.5] [1,1.5] [2,2.5]); a negative delta-x -0.3 puts line 1 at -0.3: dashes [0.7,1.2]... and [-0.3,0.2] cut to [0,0.2].
  const std::vector<sq12::HatchPattern> z = sq12::ParsePat("*Z\n0, 0,0, 0,1, 0.5,-0.25,0,-0.25\n");
  std::vector<HatchSeg> sz = HatchSegments(*One(z), r);
  d8test::Check(Has(sz, 0, 1, 0.5, 1) && Has(sz, 1, 1, 1.5, 1) && Has(sz, 2, 1, 2.5, 1) && Has(sz, 0, 2, 0.5, 2) && Has(sz, 2, 2, 2.5, 2) && Has(sz, 0.75, 1, 0.75, 1), "delta-x 0: both lines start at x = 0 and the dot is at 0.75");
  const std::vector<sq12::HatchPattern> ng = sq12::ParsePat("*N\n0, 0,0, -0.3,1, 0.5,-0.25,0,-0.25\n");
  std::vector<HatchSeg> sn = HatchSegments(*One(ng), r);
  d8test::Check(Has(sn, 0.0, 1, 0.2, 1) && Has(sn, 0.7, 1, 1.2, 1) && Has(sn, 1.7, 1, 2.2, 1) && Has(sn, 2.7, 1, 3.0, 1), "delta-x -0.3: line 1 starts its cycle at x = -0.3, dashes [0,0.2] [0.7,1.2] [1.7,2.2] [2.7,3]");
  // The origin: a pattern with origin x 0.1 and delta-x 0 on y = 1 (origin y 1): dash [0.1,0.6]. The y of the origin moves the lines: origin y 0.25 with delta-y 1 gives lines y = 1.25 and 2.25.
  const std::vector<sq12::HatchPattern> og = sq12::ParsePat("*O\n0, 0.1,0.25, 0,1, 0.5,-0.25\n");
  std::vector<HatchSeg> so = HatchSegments(*One(og), r);
  d8test::Check(Has(so, 0.1, 1.25, 0.6, 1.25) && Has(so, 0.85, 1.25, 1.35, 1.25) && Has(so, 0.1, 2.25, 0.6, 2.25) && so.size() == 8, "origin (0.1,0.25): lines y = 1.25 and 2.25, the cycle starts at x = 0.1 (dash 0.5, gap 0.25)");
}

D8_EXTRA_TEST(Sq23HatchDashesOnRotatedLines) {
  // The sketch pattern: angle 45, origin 0, delta-x 0, delta-y 0.5, dash 0.5, gap 0.25, dot, gap 0.25.
  const std::vector<sq12::HatchPattern> lib = sq12::ParsePat("*DDOT45\n45, 0,0, 0,.5, .5,-.25, 0,-.25\n");
  const sq12::HatchPattern* pat = One(lib);
  d8test::Check(pat != nullptr && Near(pat->lines[0].angle_deg, 45) && Near(pat->lines[0].dy, 0.5), "the 45 degree pattern reads");
  if (!pat) return;
  // A rectangle along the 45 degree direction u = (c,c), n = (-c,c), c = sqrt(1/2): t from -1 to 2.6 and h from -0.2 to 0.7, with corners t u + h n. The lines h = 0 and h = 0.5 cross it.
  const double c = std::sqrt(0.5);
  auto pt = [&](double t, double h) { return P2{t * c - h * c, t * c + h * c}; };
  const std::vector<P2> r{pt(-1, -0.2), pt(2.6, -0.2), pt(2.6, 0.7), pt(-1, 0.7)};
  const std::vector<HatchSeg> s = HatchSegments(*pat, r);
  // Line h = 0 (through the origin): dashes at t in [-1,-0.5] [0,0.5] [1,1.5] [2,2.5]; dots at t = -0.25, 0.75, 1.75 (2.75 is outside). The same on h = 0.5 (delta-x 0).
  const double dashes[4][2] = {{-1, -0.5}, {0, 0.5}, {1, 1.5}, {2, 2.5}};
  const double dots[3] = {-0.25, 0.75, 1.75};
  bool ok = true;
  for (double h : {0.0, 0.5}) {
    for (const auto& d : dashes) {
      const P2 a = pt(d[0], h), b = pt(d[1], h);
      ok = ok && Has(s, a.x, a.y, b.x, b.y);
    }
    for (double t : dots) {
      const P2 p = pt(t, h);
      ok = ok && Has(s, p.x, p.y, p.x, p.y);
    }
  }
  d8test::Check(ok, "both lines, 0.5 apart across, show dash [t,t+0.5], dot at t+0.75 for t = -1, 0, 1, 2 (the last dot is outside)");
  d8test::Check(s.size() == 14 && Dots(s) == 6 && Near(Length(s), 4.0), "14 pieces: 8 dashes and 6 dots, 4 long in all");
  // The spacing is across the lines: moving delta-y to 0.25 puts four lines in the band h from -0.2 to 0.7 (h = 0, 0.25, 0.5 and -0.0 ... h = 0, 0.25, 0.5): three lines.
  const std::vector<sq12::HatchPattern> close = sq12::ParsePat("*C\n45, 0,0, 0,.25, .5,-.25,0,-.25\n");
  const std::vector<HatchSeg> sc = HatchSegments(*One(close), r);
  d8test::Check(sc.size() == 21 && Near(Length(sc), 6.0), "delta-y 0.25: lines at h = 0, 0.25 and 0.5: 21 pieces, 6 long");
  // Scale 2 doubles the spacing, the origin shift and every dash number: delta-y 1 puts lines at h = 0 only in this band; dashes 1 long every 2: dashes [-2,-1]... [0,1] and [2,3] cut at 2.6.
  const std::vector<HatchSeg> s2 = HatchSegments(*pat, r, 2.0);
  const P2 a0 = pt(0, 0), a1 = pt(1, 0), b0 = pt(2, 0), b1 = pt(2.6, 0);
  d8test::Check(Has(s2, a0.x, a0.y, a1.x, a1.y) && Has(s2, b0.x, b0.y, b1.x, b1.y) && Has(s2, pt(1.5, 0).x, pt(1.5, 0).y, pt(1.5, 0).x, pt(1.5, 0).y), "scale 2: the line h = 0 has the dash [0,1], the dot at 1.5 and the dash [2,2.6]");
  // Angle 90 with the shift: "90, 0,0, 0.3,1, 0.5,-0.25": line k through (-k, 0.3 k) (delta-y turns to -x). Boundary x -2.5 to -0.5, y 0 to 3: lines x = -1 and x = -2.
  const std::vector<sq12::HatchPattern> v = sq12::ParsePat("*V\n90, 0,0, 0.3,1, 0.5,-0.25\n");
  const std::vector<P2> rv{{-2.5, 0}, {-0.5, 0}, {-0.5, 3}, {-2.5, 3}};
  const std::vector<HatchSeg> sv = HatchSegments(*One(v), rv);
  // x = -1: cycle from y = 0.3 with period 0.75: [0.3,0.8] [1.05,1.55] [1.8,2.3] [2.55,3.05 cut to 3] and [-0.45,0.05] cut to [0,0.05].
  d8test::Check(Has(sv, -1, 0, -1, 0.05) && Has(sv, -1, 0.3, -1, 0.8) && Has(sv, -1, 1.05, -1, 1.55) && Has(sv, -1, 1.8, -1, 2.3) && Has(sv, -1, 2.55, -1, 3.0), "x = -1: the cycle starts at y = 0.3");
  // x = -2: from y = 0.6: [0.6,1.1] [1.35,1.85] [2.1,2.6] [2.85,3.35 cut to 3] and [-0.15,0.35] cut to [0,0.35].
  d8test::Check(Has(sv, -2, 0, -2, 0.35) && Has(sv, -2, 0.6, -2, 1.1) && Has(sv, -2, 1.35, -2, 1.85) && Has(sv, -2, 2.1, -2, 2.6) && Has(sv, -2, 2.85, -2, 3.0), "x = -2: the cycle starts at y = 0.6");
  d8test::Check(sv.size() == 10 && Near(Length(sv), 4.0), "10 dashes, 4 long in all");
}

D8_EXTRA_TEST(Sq23HatchPatternLineAllowsSixDashNumbers) {
  // Up to six dash numbers per line: six are read, seven make the pattern not load at all (and the next pattern still loads).
  const std::string six = "*SIX\n0,0,0,0,1, 1,-1,0.5,-0.5,0,-0.25\n";
  const std::string seven = "*SEVEN\n0,0,0,0,1, 1,-1,0.5,-0.5,0,-0.25,0.1\n";
  std::vector<sq12::HatchPattern> lib = sq12::ParsePat(six);
  d8test::Check(lib.size() == 1 && lib[0].lines[0].dashes == std::vector<double>({1, -1, 0.5, -0.5, 0, -0.25}), "six dash numbers load");
  lib = sq12::ParsePat(seven);
  d8test::Check(lib.empty(), "seven dash numbers: the pattern is not loaded");
  lib = sq12::ParsePat(seven + "*NEXT\n0,0,0,0,1, 1,-1\n");
  d8test::Check(lib.size() == 1 && lib[0].name == "NEXT", "the pattern after a refused one loads");
  lib = sq12::ParsePat("*TWO\n0,0,0,0,1, 1,-1\n90,0,0,0,1, 1,-1,1,-1,1,-1,1\n");
  d8test::Check(lib.empty(), "a second line with seven dash numbers refuses the whole pattern");
  lib = sq12::ParsePat("*NONE\n0,0,0,0,1\n*ONE\n0,0,0,0,1, 2\n");
  d8test::Check(lib.size() == 2 && lib[0].lines[0].dashes.empty() && lib[1].lines[0].dashes == std::vector<double>({2}), "no dash numbers (solid) and one number load");
  // The six numbers cycle in order: a period of 1 + 1 + 0.5 + 0.5 + 0 + 0.25 = 3.25 from the origin; on y = 0 (origin (0,0), spacing 1) over x 0 to 3.25 (boundary y -0.5 to 0.5):
  // dash [0,1], gap, dash [2,2.5], gap [2.5,3], dot at 3, gap [3,3.25].
  const std::vector<sq12::HatchPattern> p = sq12::ParsePat(six);
  const std::vector<P2> r{{0, -0.5}, {3.25, -0.5}, {3.25, 0.5}, {0, 0.5}};
  const std::vector<HatchSeg> s = HatchSegments(p[0], r);
  d8test::Check(s.size() == 3 && Has(s, 0, 0, 1, 0) && Has(s, 2, 0, 2.5, 0) && Has(s, 3, 0, 3, 0), "the six numbers in order: dash 1, gap 1, dash 0.5, gap 0.5, dot, gap 0.25");
}

}  // namespace
