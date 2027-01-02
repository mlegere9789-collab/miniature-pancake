// SQ6 cad squad: drafting rows tested against the application's own self-contained sources, compiled into this test binary (tests/CMakeLists.txt): the hatch pattern library
// (drafting/HatchLibrary.cpp), the dimension geometry builders (commands/DimGeometry.h) and the Lisp interpreter (script/Lisp.cpp). The expected values come from the PAT line
// definition written out as a membership test, from the 3-4-5 triangle and plain offsets, and from what the AutoLISP program defined, not from the code under test.
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "test_registry.h"

#ifdef DINO8_TEST_HAS_APP_DRAFTING
#include "commands/DimGeometry.h"
#include "dino8/kernel/cad2d_text.h"
#include "drafting/HatchLibrary.h"
#include "io/DigitalSignature.h"
#include "script/Lisp.h"

namespace dino8::app {
// DimGeometry.h declares these two (defined in commands/CommandEngine.cpp, which needs the whole application): same behaviour as the application's FormatNumber without the
// decimal-comma setting, the same arrangement tests/test_dim_precision.cpp uses.
std::string FormatNumber(double v) {
  char buf[64];
  if (std::abs(v - std::round(v)) < 1e-9) {
    double r = std::round(v);
    if (r == 0) r = 0;
    std::snprintf(buf, sizeof(buf), "%.0f", r);
  } else {
    std::snprintf(buf, sizeof(buf), "%.4g", v);
  }
  return buf;
}
bool DecimalComma() { return false; }
// io/DigitalSignature.cpp names the configuration folder only for its stored signing key, which this test never reads (the same stub tests/test_digital_signature.cpp uses).
std::string ConfigDirectory() { return "/tmp/dino8_test_config_unused"; }
}  // namespace dino8::app

namespace {

namespace hl = dino8::app::drafting;
using dino8::kernel::NurbsCurve;
using dino8::kernel::Point3d;
using dino8::kernel::Vector3d;

bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }
bool NearPt(const Point3d& p, double x, double y, double z = 0, double tol = 1e-9) { return Near(p.x, x, tol) && Near(p.y, y, tol) && Near(p.z, z, tol); }

struct Seg {
  double x0, y0, x1, y1;
};
// The two end points of a segment curve.
Seg SegOf(const NurbsCurve& c) {
  const Point3d a = c.ControlPointAt(0), b = c.ControlPointAt(c.ControlPointCount() - 1);
  return {a.x, a.y, b.x, b.y};
}
std::vector<Seg> Generate(const hl::HatchPattern& pat, double x0, double y0, double x1, double y1, double scale = 1.0, double rot = 0.0, double bx = 0.0, double by = 0.0) {
  const ON_Plane plane(ON_origin, ON_xaxis, ON_yaxis);
  hl::Loop loop = {Point3d(x0, y0, 0), Point3d(x1, y0, 0), Point3d(x1, y1, 0), Point3d(x0, y1, 0)};
  const auto curves = hl::HatchPatternCurves(pat, {loop}, plane, scale, rot, Point3d(bx, by, 0));
  std::vector<Seg> out;
  for (const NurbsCurve& c : curves) out.push_back(SegOf(c));
  return out;
}
double DistToSeg(const Seg& s, double x, double y) {
  const double dx = s.x1 - s.x0, dy = s.y1 - s.y0, l2 = dx * dx + dy * dy;
  double t = l2 > 0 ? ((x - s.x0) * dx + (y - s.y0) * dy) / l2 : 0;
  t = std::max(0.0, std::min(1.0, t));
  return std::hypot(s.x0 + t * dx - x, s.y0 + t * dy - y);
}
bool Covered(const std::vector<Seg>& segs, double x, double y, double tol = 1e-6) {
  for (const Seg& s : segs) if (DistToSeg(s, x, y) < tol) return true;
  return false;
}

// The PAT line definition as a membership test: the point is on line k of the family when its distance across the lines from the family origin is k x dy; the dashes of line k start k x dx along
// the line from the origin and repeat with the period of the dash list; a positive element is drawn, a negative one is a gap. `margin` is the distance to the nearest end of the dash it is in.
bool OnFamily(const hl::HatchFamily& f, double x, double y, double scale, double rot_deg, double bx, double by, double& margin) {
  margin = 1e9;
  const double r = rot_deg * 3.14159265358979323846 / 180.0;
  // Back into the pattern's own space: undo the base point, the rotation and the scale.
  const double px = x - bx, py = y - by;
  const double qx = (std::cos(-r) * px - std::sin(-r) * py) / scale, qy = (std::sin(-r) * px + std::cos(-r) * py) / scale;
  const double a = f.angle * 3.14159265358979323846 / 180.0;
  const double ux = std::cos(a), uy = std::sin(a), nx = -std::sin(a), ny = std::cos(a);
  const double dx = qx - f.x0, dy = qy - f.y0;
  const double v = dx * nx + dy * ny;
  const double kf = v / f.dy;
  const double k = std::round(kf);
  if (std::fabs(kf - k) > 1e-9) return false;
  if (f.dashes.empty()) return true;
  const double s = dx * ux + dy * uy - k * f.dx;
  double period = 0;
  for (double d : f.dashes) period += std::fabs(d);
  double m = std::fmod(s, period);
  if (m < 0) m += period;
  double acc = 0;
  for (double d : f.dashes) {
    const double len = std::fabs(d);
    if (m < acc + len) {
      margin = std::min(m - acc, acc + len - m) * scale;
      return d > 0;
    }
    acc += len;
  }
  return false;
}

// Checks one family: every point of every generated segment is on the family (soundness), and every grid point the definition puts on the family is on some segment (completeness).
struct FamilyCheck {
  bool sound = true, complete = true;
  int segments = 0, grid_hits = 0;
};
FamilyCheck CheckFamily(const hl::HatchFamily& fam, double x0, double y0, double x1, double y1, double scale, double rot, double bx, double by) {
  hl::HatchPattern one;
  one.name = "one";
  one.families = {fam};
  const std::vector<Seg> segs = Generate(one, x0, y0, x1, y1, scale, rot, bx, by);
  FamilyCheck r;
  r.segments = static_cast<int>(segs.size());
  for (const Seg& s : segs) {
    for (int i = 1; i <= 7; ++i) {
      const double t = i / 8.0, x = s.x0 + t * (s.x1 - s.x0), y = s.y0 + t * (s.y1 - s.y0);
      double m;
      if (!OnFamily(fam, x, y, scale, rot, bx, by, m) && !(m < 1e-6)) r.sound = false;
    }
  }
  for (double x = x0; x <= x1 + 1e-9; x += 0.5)
    for (double y = y0; y <= y1 + 1e-9; y += 0.5) {
      double m;
      if (OnFamily(fam, x, y, scale, rot, bx, by, m) && m > 1e-6) {
        ++r.grid_hits;
        if (!Covered(segs, x, y)) r.complete = false;
      }
    }
  return r;
}

// D8-AUTOCAD-HATCH-0029: "Dino 8 must support PAT patterns composed of several definition lines with differing angles, non-zero origins and offsets, so each line family is positioned independently
// and the combined pattern (such as AR-B816 or an inverted-U) tiles correctly."
// Two patterns of my own: a brick (courses 0, origin (0,0), spacing 8; vertical joints 90, spacing 16, offset 8 along the line, dashes 8 on / 8 off) and an inverted U in 12 x 12 cells (a bar at
// y = 10 from x = 2 for 8 on / 4 off; legs at x = 2 and x = 10 for 10 on / 2 off). Closed form for the brick in the region [3,35]^2: courses at y = 8, 16, 24, 32 span the region (4 segments); the
// joints are on the lines x = -16 k: x = 16 (k = -1) has dashes starting at -8 + 16 m, so [8,16] and [24,32]; x = 32 (k = -2) has dashes at -16 + 16 m: [0,8] cut to [3,8], [16,24], [32,40] cut to [32,35]:
// 5 segments, 9 in all. A 45 degree line family with origin (1,2) and spacing 5 lies on y - x = 1 + 5 sqrt2 k: for k = -1, 0, 1 the three lines cross [0,10]^2 (from (6.071,0) to (10,3.929), from (0,1) to
// (9,10) and from (0,8.071) to (1.929,10)); with origin (0,0) the middle line is y = x. Each family on its own is then compared with the membership test above, in the region, scaled by 2, rotated by
// 90 degrees (the family origins turn with the pattern) and moved to a base point. Tiling: the coverage of the cell [0,12]^2 equals the coverage of [12,24] x [0,12] and [0,12] x [12,24] moved back, and
// equals the definition. A line family with a negative offset numbers its lines the other way: the dash stagger (dx) changes sign.
D8_EXTRA_TEST(Sq6CadHatchMultiLinePatterns) {
  std::vector<hl::HatchPattern> pats;
  std::string err;
  const int n = hl::ParsePatText(
      "*SQ6BRICK, brick courses with staggered joints\n0, 0,0, 0,8\n90, 0,0, 8,16, 8,-8\n"
      "*SQ6INVU, inverted U cells of 12 by 12\n0, 2,10, 0,12, 8,-4\n90, 2,0, 0,12, 10,-2\n90, 10,0, 0,12, 10,-2\n"
      "*SQ6SLASH, one slanted family with an origin\n45, 1,2, 0,5\n"
      "*SQ6NEG, negative offset\n90, 0,0, 4,-16, 8,-8\n",
      pats, &err);
  d8test::Check(n == 4 && pats.size() == 4 && pats[0].families.size() == 2 && pats[1].families.size() == 3 && pats[1].families[0].x0 == 2 && pats[1].families[0].y0 == 10 && pats[1].families[2].x0 == 10 && pats[0].families[1].dx == 8 && pats[0].families[1].dy == 16 &&
                    pats[0].families[1].dashes.size() == 2 && pats[3].families[0].dy == -16,
                "PAT: four patterns with 2, 3, 1 and 1 definition lines parse with their angles, origins, offsets and dashes");
  const hl::HatchPattern& brick = pats[0];
  const std::vector<Seg> b = Generate(brick, 3, 3, 35, 35);
  int horizontals = 0, verticals = 0;
  bool v16a = false, v16b = false, v32a = false, v32b = false, v32c = false;
  for (const Seg& s : b) {
    if (Near(s.y0, s.y1) && Near(std::min(s.x0, s.x1), 3) && Near(std::max(s.x0, s.x1), 35)) ++horizontals;
    if (Near(s.x0, s.x1)) {
      ++verticals;
      const double lo = std::min(s.y0, s.y1), hi = std::max(s.y0, s.y1);
      if (Near(s.x0, 16) && Near(lo, 8) && Near(hi, 16)) v16a = true;
      if (Near(s.x0, 16) && Near(lo, 24) && Near(hi, 32)) v16b = true;
      if (Near(s.x0, 32) && Near(lo, 3) && Near(hi, 8)) v32a = true;
      if (Near(s.x0, 32) && Near(lo, 16) && Near(hi, 24)) v32b = true;
      if (Near(s.x0, 32) && Near(lo, 32) && Near(hi, 35)) v32c = true;
    }
  }
  d8test::Check(b.size() == 9 && horizontals == 4 && verticals == 5 && v16a && v16b && v32a && v32b && v32c, "PAT brick in [3,35]^2: 4 courses and the 5 staggered joint dashes at x = 16 and x = 32, anchored at the pattern origin");
  const auto slash = Generate(pats[2], 0, 0, 10, 10);
  const double off = 5 * std::sqrt(2.0);
  bool mid = false, up = false, down = false;
  for (const Seg& s : slash) {
    const double c = (s.y0 - s.x0);
    if (Near(c, 1, 1e-9) && Near(s.x0 + s.x1, 9, 1e-9)) mid = true;
    if (Near(c, 1 + off, 1e-9)) up = true;
    if (Near(c, 1 - off, 1e-9)) down = true;
  }
  d8test::Check(slash.size() == 3 && mid && up && down, "PAT slanted family with origin (1,2): three lines on y - x = 1 + 5 sqrt2 k (k = -1, 0, 1)");
  hl::HatchPattern origin0 = pats[2];
  origin0.families[0].x0 = 0;
  origin0.families[0].y0 = 0;
  const auto diag = Generate(origin0, 0, 0, 10, 10);
  bool is_diag = false;
  for (const Seg& s : diag) if (Near(s.y0 - s.x0, 0) && Near(s.x1 - s.x0, 10)) is_diag = true;
  d8test::Check(is_diag && !slash.empty(), "PAT slanted family with origin (0,0): the middle line is y = x; moving the origin to (1,2) moves the lines");

  bool all_sound = true, all_complete = true;
  int hits = 0, segs_total = 0;
  for (size_t pi = 0; pi < pats.size(); ++pi) {
    for (const hl::HatchFamily& f : pats[pi].families) {
      for (int variant = 0; variant < 4; ++variant) {
        const double scale = variant == 1 ? 2.0 : 1.0, rot = variant == 2 ? 90.0 : 0.0;
        const double bx = variant == 3 ? 5.0 : 0.0, by = variant == 3 ? 7.0 : 0.0;
        const FamilyCheck fc = CheckFamily(f, 3, 3, 35, 35, scale, rot, bx, by);
        all_sound = all_sound && fc.sound;
        all_complete = all_complete && fc.complete;
        hits += fc.grid_hits;
        segs_total += fc.segments;
      }
    }
  }
  d8test::Check(all_sound && all_complete && hits > 500 && segs_total > 40, "PAT: every family, on its own and at scale 2, rotated 90 degrees and at a base point, draws exactly the lines its definition gives");

  // Tiling: the inverted-U cell looks the same in every cell.
  const hl::HatchPattern& u = pats[1];
  const auto cell = Generate(u, 0, 0, 12, 12), right = Generate(u, 12, 0, 24, 12), above = Generate(u, 0, 12, 12, 24);
  bool tile = true;
  int on_points = 0;
  for (double x = 0.5; x < 12; x += 0.5)
    for (double y = 0.5; y < 12; y += 0.5) {
      const bool c0 = Covered(cell, x, y), c1 = Covered(right, x + 12, y), c2 = Covered(above, x, y + 12);
      if (c0 != c1 || c0 != c2) tile = false;
      if (c0) ++on_points;
      // And all three agree with the definition itself (a point near the end of a dash is skipped).
      bool def_on = false, near_end = false;
      for (const hl::HatchFamily& f : u.families) {
        double m;
        if (OnFamily(f, x, y, 1.0, 0.0, 0.0, 0.0, m)) def_on = true;
        if (m < 1e-6) near_end = true;
      }
      if (!near_end && def_on != c0) tile = false;
    }
  d8test::Check(tile && on_points > 20 && !cell.empty(), "PAT: the inverted-U pattern covers the same points in the cell, the cell to its right and the cell above (it tiles)");
  // Soundness of the U shape itself: the bar y = 10 runs x = 2..10 in this cell, the legs x = 2 and x = 10 run y = 0..10.
  bool bar = false, leg_a = false, leg_b = false;
  for (const Seg& s : cell) {
    if (Near(s.y0, 10) && Near(s.y1, 10) && Near(std::min(s.x0, s.x1), 2) && Near(std::max(s.x0, s.x1), 10)) bar = true;
    if (Near(s.x0, 2) && Near(s.x1, 2) && Near(std::min(s.y0, s.y1), 0) && Near(std::max(s.y0, s.y1), 10)) leg_a = true;
    if (Near(s.x0, 10) && Near(s.x1, 10) && Near(std::min(s.y0, s.y1), 0) && Near(std::max(s.y0, s.y1), 10)) leg_b = true;
  }
  d8test::Check(bar && leg_a && leg_b, "PAT: the cell [0,12]^2 holds the bar (2,10)-(10,10) and the legs (2,0)-(2,10), (10,0)-(10,10): an inverted U");
  // The thumbnail preview (pattern units in the square [0,10]^2) gives plane coordinates: the 45 degree family with origin (1,2) gives lines at 45 degrees on y - x = 1 + 5 sqrt2 k.
  const std::vector<double> pv = hl::HatchPatternPreview(pats[2], 10.0, 1.0, 0.0);
  bool preview_ok = pv.size() == 12;
  for (size_t i = 0; i + 3 < pv.size(); i += 4) {
    const double dxv = pv[i + 2] - pv[i], dyv = pv[i + 3] - pv[i + 1];
    const double c = (pv[i + 1] - pv[i]) / 5.0 / std::sqrt(2.0);  // (y - x) / (5 sqrt2) should be an integer plus 1 / (5 sqrt2) since the origin is (1,2)
    const double k = c - 1.0 / (5.0 * std::sqrt(2.0));
    preview_ok = preview_ok && Near(dxv, dyv, 1e-9) && dxv > 0 && Near(k, std::round(k), 1e-9) && pv[i] >= -1e-9 && pv[i + 2] <= 10 + 1e-9 && pv[i + 1] >= -1e-9 && pv[i + 3] <= 10 + 1e-9;
  }
  d8test::Check(preview_ok, "PAT preview: a 45 degree family with origin (1,2) previews as three 45 degree lines on y - x = 1 + 5 sqrt2 k inside the square");
  // A negative offset numbers the lines the other way: the stagger flips; on the lines x = 16 and x = 32 the joints are the mirror of the brick's.
  const auto neg = Generate(pats[3], 3, 3, 35, 35);
  bool neg_a = false, neg_b = false;
  int neg16 = 0;
  for (const Seg& s : neg) if (Near(s.x0, 16) && Near(s.x1, 16)) {
    ++neg16;
    const double lo = std::min(s.y0, s.y1), hi = std::max(s.y0, s.y1);
    if (Near(lo, 4) && Near(hi, 12)) neg_a = true;
    if (Near(lo, 20) && Near(hi, 28)) neg_b = true;
  }
  // dy = -16, dx = 4: the line at x = 16 is line k = +1 (its origin is O + k (dx u + dy n), n = (-1,0)), so its dashes start at +4 and are on [4 + 16 m, 12 + 16 m]: [4,12] and [20,28] in the region.
  d8test::Check(neg16 == 2 && neg_a && neg_b, "PAT: with dy = -16 and dx = 4 the line x = 16 is line 1: its dashes are [4,12] and [20,28]");
}

// D8-RHINO-ANNOT-0003: "Draw horizontal or vertical linear dimensions." (Narrowed to the dimension geometry the command builds; picking the points and placing the dimension line is a separate row.)
// Points (1,2) and (7,6), text height 0.5. Horizontal with the dimension line at y = 10: the line runs (1,10)-(7,10), the extension lines (1,2)-(1,10) and (7,6)-(7,10), the measured value is
// |7 - 1| = 6, the label "6" sits at the middle (4,10) raised 0.6 x 0.5 = 0.3 to (4,10.3), and the two arrowheads have their tips on the ends of the line; each arrowhead's near corner is
// sqrt(0.5^2 + 0.15^2) = 0.5220 from its tip. Vertical with the line at x = 12: (12,2)-(12,6), extension lines (1,2)-(12,2) and (7,6)-(12,6), value |6 - 2| = 4, label "4". Two points at the same x
// give a horizontal dimension of zero length: refused.
D8_EXTRA_TEST(Sq6CadLinearDimensionGeometry) {
  using namespace dino8::app;
  LinearDimLayout h;
  h.aligned = false;
  h.horizontal = true;
  h.offset = 10;
  h.plane = ON_Plane(ON_origin, ON_xaxis, ON_yaxis);
  std::vector<NurbsCurve> curves;
  DimGlyphSpec text;
  std::map<std::string, std::string> tags;
  double len = 0;
  const bool ok = BuildLinearDimensionGeometry(Point3d(1, 2, 0), Point3d(7, 6, 0), h, 0.5, curves, text, tags, &len);
  d8test::Check(ok && curves.size() == 5 && Near(len, 6) && text.text == "6" && Near(text.height, 0.5), "linear dimension, horizontal: five curves, value 6, label \"6\"");
  const Seg dim = SegOf(curves[0]), e0 = SegOf(curves[1]), e1 = SegOf(curves[2]);
  d8test::Check(Near(dim.x0, 1) && Near(dim.y0, 10) && Near(dim.x1, 7) && Near(dim.y1, 10) && Near(e0.x0, 1) && Near(e0.y0, 2) && Near(e0.x1, 1) && Near(e0.y1, 10) && Near(e1.x0, 7) && Near(e1.y0, 6) && Near(e1.x1, 7) && Near(e1.y1, 10),
                "linear dimension, horizontal: dimension line (1,10)-(7,10), extension lines up to it from both points");
  const Point3d tip0 = curves[3].ControlPointAt(1), tip1 = curves[4].ControlPointAt(1);
  d8test::Check(NearPt(tip0, 1, 10) && NearPt(tip1, 7, 10) && Near(curves[3].ControlPointAt(0).DistanceTo(tip0), std::sqrt(0.25 + 0.0225), 1e-9) && NearPt(text.plane.origin, 4, 10.3), "linear dimension, horizontal: arrow tips on the line ends, label at (4,10.3)");
  LinearDimLayout v = h;
  v.horizontal = false;
  v.offset = 12;
  curves.clear();
  const bool okv = BuildLinearDimensionGeometry(Point3d(1, 2, 0), Point3d(7, 6, 0), v, 0.5, curves, text, tags, &len);
  const Seg vl = SegOf(curves[0]), ve0 = SegOf(curves[1]), ve1 = SegOf(curves[2]);
  d8test::Check(okv && Near(len, 4) && text.text == "4" && Near(vl.x0, 12) && Near(vl.y0, 2) && Near(vl.x1, 12) && Near(vl.y1, 6) && Near(ve0.x0, 1) && Near(ve0.x1, 12) && Near(ve0.y1, 2) && Near(ve1.x0, 7) && Near(ve1.y0, 6) && Near(ve1.x1, 12) && Near(ve1.y1, 6),
                "linear dimension, vertical: dimension line (12,2)-(12,6), value 4, extension lines run sideways to it");
  // H7 hardening. Each arrowhead points outwards along the dimension line with its base inside it: the head at (1,10) has its base 0.5 along the line at (1.5, 10 -+ 0.15), the head at (7,10) at (6.5, 10 -+ 0.15)
  // (width 0.3 x the text height 0.5 = 0.15 each side). With the points given right to left, (7,6) then (1,2), the horizontal dimension is the same line and the label is still above it at (4,10.3). In the vertical
  // dimension the arrowhead at (12,2) has its base 0.5 further along the line at (12 -+ 0.15, 2.5), the label (value 4) is 0.3 to the side of the line middle (12,4) (the side follows the picking direction), and the extension lines
  // start at the picked points.
  {
    curves.clear();
    BuildLinearDimensionGeometry(Point3d(1, 2, 0), Point3d(7, 6, 0), h, 0.5, curves, text, tags, &len);
    const Point3d h0 = curves[3].ControlPointAt(0), h1 = curves[3].ControlPointAt(2), g0 = curves[4].ControlPointAt(0), g1 = curves[4].ControlPointAt(2);
    d8test::Check(Near(h0.x, 1.5) && Near(h1.x, 1.5) && Near(std::fabs(h0.y - 10), 0.15) && Near(std::fabs(h1.y - 10), 0.15) && !Near(h0.y, h1.y) && Near(g0.x, 6.5) && Near(g1.x, 6.5) && Near(std::fabs(g0.y - 10), 0.15) && !Near(g0.y, g1.y) && curves[3].ControlPointCount() == 4,
                  "linear dimension, horizontal: both arrowheads have their base inside the line, 0.5 from the tip and 0.15 to each side");
    std::vector<NurbsCurve> rev;
    DimGlyphSpec rtext;
    double rlen = 0;
    const bool okr = BuildLinearDimensionGeometry(Point3d(7, 6, 0), Point3d(1, 2, 0), h, 0.5, rev, rtext, tags, &rlen);
    const Seg rd = SegOf(rev[0]), re0 = SegOf(rev[1]), re1 = SegOf(rev[2]);
    d8test::Check(okr && rev.size() == 5 && Near(rlen, 6) && rtext.text == "6" && NearPt(rtext.plane.origin, 4, 10.3) && Near(rd.y0, 10) && Near(rd.y1, 10) && Near(rd.x0, 7) && Near(rd.x1, 1) && Near(re0.x0, 7) && Near(re0.y0, 6) && Near(re0.y1, 10) && Near(re1.x0, 1) && Near(re1.y0, 2) && Near(re1.y1, 10) && NearPt(rev[3].ControlPointAt(1), 7, 10) && NearPt(rev[4].ControlPointAt(1), 1, 10),
                  "linear dimension, horizontal, points right to left: the same line and value, the label still above the line at (4,10.3)");
    curves.clear();
    BuildLinearDimensionGeometry(Point3d(1, 2, 0), Point3d(7, 6, 0), v, 0.5, curves, text, tags, &len);
    const Point3d va0 = curves[3].ControlPointAt(0), va1 = curves[3].ControlPointAt(2);
    d8test::Check(NearPt(curves[3].ControlPointAt(1), 12, 2) && NearPt(curves[4].ControlPointAt(1), 12, 6) && Near(va0.y, 2.5) && Near(va1.y, 2.5) && Near(std::fabs(va0.x - 12), 0.15) && !Near(va0.x, va1.x) && Near(std::fabs(text.plane.origin.x - 12), 0.3) && Near(text.plane.origin.y, 4) && Near(text.height, 0.5),
                  "linear dimension, vertical: arrow tips on the line ends with their bases 0.5 inside, the label 0.3 beside the middle of the line");
    // A dimension plane that is not the world plane: the plane through (0,0,5) with the same axes (a floor at height 5): the dimension line is on the plane at v = 10 and everything else keeps its z = 5 when the points are on the plane.
    LinearDimLayout hp = h;
    hp.plane = ON_Plane(ON_3dPoint(0, 0, 5), ON_xaxis, ON_yaxis);
    std::vector<NurbsCurve> pc;
    const bool okp = BuildLinearDimensionGeometry(Point3d(1, 2, 5), Point3d(7, 6, 5), hp, 0.5, pc, text, tags, &len);
    const Seg pd = SegOf(pc[0]);
    d8test::Check(okp && Near(len, 6) && Near(pd.x0, 1) && Near(pd.y0, 10) && Near(pd.x1, 7) && Near(pc[0].ControlPointAt(0).z, 5) && NearPt(text.plane.origin, 4, 10.3, 5), "linear dimension: on a plane at height 5 the dimension line and the label stay on that plane");
  }
  std::vector<NurbsCurve> none;
  d8test::Check(!BuildLinearDimensionGeometry(Point3d(3, 2, 0), Point3d(3, 9, 0), h, 0.5, none, text, tags) && none.empty() && BuildLinearDimensionGeometry(Point3d(3, 2, 0), Point3d(3, 9, 0), v, 0.5, none, text, tags, &len) && Near(len, 7),
                "linear dimension: two points above each other have no horizontal length (refused) but a vertical one of 7");
}

// D8-RHINO-ANNOT-0009 (DimDiameter) and D8-RHINO-ANNOT-0011 (DimRadius): a circle or arc of centre (2,3), radius 5, text height 0.5, the dimension line along +x with 3 extra beyond the circle.
// Radius: the line runs from the centre to (2 + 5 + 3, 3) = (10,3), one arrowhead with its tip on the circle at (7,3), value 5, label "R 5", label at (10.5,3). Diameter: the line runs from
// (2 - 5, 3) = (-3,3) through the centre to (10,3), arrowheads on both circle points (-3,3) and (7,3), value 10, label "D 10". Along +y the radius line is (2,3)-(2,11) with the tip at (2,8). An arc of
// the same centre and radius (quarter circle) gives the same dimension. A style with 2 decimals prints "D 10.00" and with a suffix "D 10.00 mm". A radius of zero or less is refused.
D8_EXTRA_TEST(Sq6CadDimDiameterGeometry) {
  using namespace dino8::app;
  RadiusDimLayout d;
  d.diameter = true;
  d.plane = ON_Plane(ON_origin, ON_xaxis, ON_yaxis);
  d.dir = Vector3d(1, 0, 0);
  d.extra = 3;
  std::vector<NurbsCurve> curves;
  DimGlyphSpec text;
  std::map<std::string, std::string> tags;
  double val = 0;
  const bool ok = BuildRadiusDimensionGeometry(Point3d(2, 3, 0), 5, d, 0.5, curves, text, tags, &val);
  const Seg line = SegOf(curves[0]);
  d8test::Check(ok && curves.size() == 3 && Near(val, 10) && text.text == "D 10" && Near(line.x0, -3) && Near(line.y0, 3) && Near(line.x1, 10) && Near(line.y1, 3) && NearPt(curves[1].ControlPointAt(1), -3, 3) && NearPt(curves[2].ControlPointAt(1), 7, 3),
                "diameter dimension: line (-3,3)-(10,3), arrowheads on (-3,3) and (7,3), value 10, label \"D 10\"");
  const ON_Arc arc(ON_Circle(ON_Plane(ON_origin, ON_xaxis, ON_yaxis), ON_3dPoint(2, 3, 0), 5.0), ON_Interval(0.0, ON_PI / 2));
  curves.clear();
  const bool okarc = BuildRadiusDimensionGeometry(Point3d(arc.Center().x, arc.Center().y, arc.Center().z), arc.Radius(), d, 0.5, curves, text, tags, &val);
  d8test::Check(okarc && Near(val, 10) && text.text == "D 10" && NearPt(curves[2].ControlPointAt(1), 7, 3), "diameter dimension: an arc of the same centre and radius gives the same dimension");
  DimStyleParams st;
  st.precision = 2;
  curves.clear();
  BuildRadiusDimensionGeometry(Point3d(2, 3, 0), 5, d, 0.5, curves, text, tags, &val, st);
  const std::string two = text.text;
  st.suffix = "mm";
  BuildRadiusDimensionGeometry(Point3d(2, 3, 0), 5, d, 0.5, curves, text, tags, &val, st);
  d8test::Check(two == "D 10.00" && text.text == "D 10.00 mm", "diameter dimension: the style's precision and suffix reach the label");
  d8test::Check(!BuildRadiusDimensionGeometry(Point3d(2, 3, 0), 0, d, 0.5, curves, text, tags) && !BuildRadiusDimensionGeometry(Point3d(2, 3, 0), -1, d, 0.5, curves, text, tags), "diameter dimension: a radius of zero or less is refused");
  // H7 hardening. The arrowheads of the diameter dimension point outwards on the circle with their bases inside (0.5 along the line, 0.15 to each side): the head at (-3,3) has its base at (-2.5, 3 -+ 0.15), the one at (7,3) at (6.5, 3 -+ 0.15);
  // the label sits one text height (0.5) beyond the line end: (10.5,3). A direction that is not a unit vector, (3,4), is normalised: the circle points are (2,3) -+ 5 (0.6,0.8) = (-1,-1) and (5,7), the line ends at 8 along it, (6.8,9.4), the label 0.5 further
  // at (7.1,9.8). A zero direction falls back to the plane's X axis. Without extra length the line ends on the circle at (7,3) and the label is at (7.5,3).
  {
    curves.clear();
    BuildRadiusDimensionGeometry(Point3d(2, 3, 0), 5, d, 0.5, curves, text, tags, &val);
    const Point3d a0 = curves[1].ControlPointAt(0), a2 = curves[1].ControlPointAt(2), b0 = curves[2].ControlPointAt(0), b2 = curves[2].ControlPointAt(2);
    d8test::Check(Near(a0.x, -2.5) && Near(a2.x, -2.5) && Near(std::fabs(a0.y - 3), 0.15) && !Near(a0.y, a2.y) && Near(b0.x, 6.5) && Near(b2.x, 6.5) && Near(std::fabs(b0.y - 3), 0.15) && !Near(b0.y, b2.y) && NearPt(text.plane.origin, 10.5, 3) && Near(text.height, 0.5),
                  "diameter dimension: both arrowheads point outwards with their bases inside the circle, the label is one text height beyond the line end");
    RadiusDimLayout slant = d;
    slant.dir = Vector3d(3, 4, 0);
    curves.clear();
    const bool oks = BuildRadiusDimensionGeometry(Point3d(2, 3, 0), 5, slant, 0.5, curves, text, tags, &val);
    const Seg sl = SegOf(curves[0]);
    d8test::Check(oks && Near(val, 10) && Near(sl.x0, -1) && Near(sl.y0, -1) && Near(sl.x1, 6.8) && Near(sl.y1, 9.4) && NearPt(curves[1].ControlPointAt(1), -1, -1) && NearPt(curves[2].ControlPointAt(1), 5, 7) && NearPt(text.plane.origin, 7.1, 9.8), "diameter dimension: a direction (3,4) is normalised: circle points (-1,-1) and (5,7), line to (6.8,9.4)");
    RadiusDimLayout zero_dir = d;
    zero_dir.dir = Vector3d(0, 0, 0);
    curves.clear();
    const bool okz = BuildRadiusDimensionGeometry(Point3d(2, 3, 0), 5, zero_dir, 0.5, curves, text, tags, &val);
    RadiusDimLayout no_extra = d;
    no_extra.extra = 0;
    std::vector<NurbsCurve> ne;
    const bool okn = BuildRadiusDimensionGeometry(Point3d(2, 3, 0), 5, no_extra, 0.5, ne, text, tags, &val);
    d8test::Check(okz && Near(SegOf(curves[0]).x0, -3) && Near(SegOf(curves[0]).x1, 10) && NearPt(curves[2].ControlPointAt(1), 7, 3) && okn && Near(SegOf(ne[0]).x0, -3) && Near(SegOf(ne[0]).x1, 7) && NearPt(text.plane.origin, 7.5, 3), "diameter dimension: a zero direction falls back to the X axis; without extra length the line ends on the circle");
  }
  RadiusDimLayout up = d;
  up.diameter = false;
  up.dir = Vector3d(0, 1, 0);
  curves.clear();
  const bool okr = BuildRadiusDimensionGeometry(Point3d(2, 3, 0), 5, up, 0.5, curves, text, tags, &val);
  const Seg ru = SegOf(curves[0]);
  d8test::Check(okr && curves.size() == 2 && Near(val, 5) && text.text == "R 5" && Near(ru.x0, 2) && Near(ru.y0, 3) && Near(ru.x1, 2) && Near(ru.y1, 11) && NearPt(curves[1].ControlPointAt(1), 2, 8), "diameter and radius share the builder: the radius along +y is (2,3)-(2,11) with the tip at (2,8)");
}

D8_EXTRA_TEST(Sq6CadDimRadiusGeometry) {
  using namespace dino8::app;
  RadiusDimLayout r;
  r.diameter = false;
  r.plane = ON_Plane(ON_origin, ON_xaxis, ON_yaxis);
  r.dir = Vector3d(1, 0, 0);
  r.extra = 3;
  std::vector<NurbsCurve> curves;
  DimGlyphSpec text;
  std::map<std::string, std::string> tags;
  double val = 0;
  const bool ok = BuildRadiusDimensionGeometry(Point3d(2, 3, 0), 5, r, 0.5, curves, text, tags, &val);
  const Seg line = SegOf(curves[0]);
  d8test::Check(ok && curves.size() == 2 && Near(val, 5) && text.text == "R 5" && Near(line.x0, 2) && Near(line.y0, 3) && Near(line.x1, 10) && Near(line.y1, 3) && NearPt(curves[1].ControlPointAt(1), 7, 3) && NearPt(text.plane.origin, 10.5, 3),
                "radius dimension: line (2,3)-(10,3), one arrowhead on the circle at (7,3), value 5, label \"R 5\" at (10.5,3)");
  const ON_Arc arc(ON_Circle(ON_Plane(ON_origin, ON_xaxis, ON_yaxis), ON_3dPoint(2, 3, 0), 5.0), ON_Interval(0.0, ON_PI / 2));
  curves.clear();
  const bool okarc = BuildRadiusDimensionGeometry(Point3d(arc.Center().x, arc.Center().y, arc.Center().z), arc.Radius(), r, 0.5, curves, text, tags, &val);
  d8test::Check(okarc && Near(val, 5) && text.text == "R 5" && curves.size() == 2, "radius dimension: an arc of the same centre and radius gives the same dimension");
  RadiusDimLayout up = r;
  up.dir = Vector3d(0, 3, 0);  // not a unit vector: it is normalised
  curves.clear();
  const bool oku = BuildRadiusDimensionGeometry(Point3d(2, 3, 0), 5, up, 0.5, curves, text, tags, &val);
  const Seg ru = SegOf(curves[0]);
  d8test::Check(oku && Near(ru.x1, 2) && Near(ru.y1, 11) && NearPt(curves[1].ControlPointAt(1), 2, 8), "radius dimension: a direction that is not a unit vector is normalised (line to (2,11), tip at (2,8))");
  // H7 hardening. The arrowhead at (7,3) points outwards with its base 0.5 inside at (6.5, 3 -+ 0.15). A direction (3,4,0) is normalised: the circle point is (2,3) + 5 (0.6,0.8) = (5,7), the line runs from the centre to 8 along it,
  // (6.8,9.4), and the label sits 0.5 further at (7.1,9.8). The dimension line starts at the centre, not on the circle. Without extra length the line ends on the circle at (7,3) and the label is at (7.5,3). A zero direction falls back to the X axis.
  {
    curves.clear();
    BuildRadiusDimensionGeometry(Point3d(2, 3, 0), 5, r, 0.5, curves, text, tags, &val);
    const Point3d a0 = curves[1].ControlPointAt(0), a2 = curves[1].ControlPointAt(2);
    d8test::Check(Near(a0.x, 6.5) && Near(a2.x, 6.5) && Near(std::fabs(a0.y - 3), 0.15) && !Near(a0.y, a2.y) && Near(text.height, 0.5), "radius dimension: the arrowhead points outwards with its base 0.5 inside the circle and 0.15 to each side");
    RadiusDimLayout slant = r;
    slant.dir = Vector3d(3, 4, 0);
    curves.clear();
    const bool oks = BuildRadiusDimensionGeometry(Point3d(2, 3, 0), 5, slant, 0.5, curves, text, tags, &val);
    d8test::Check(oks && curves.size() == 2 && Near(val, 5) && Near(SegOf(curves[0]).x0, 2) && Near(SegOf(curves[0]).y0, 3) && Near(SegOf(curves[0]).x1, 6.8) && Near(SegOf(curves[0]).y1, 9.4) && NearPt(curves[1].ControlPointAt(1), 5, 7) && NearPt(text.plane.origin, 7.1, 9.8), "radius dimension: a direction (3,4) gives the circle point (5,7) and the line to (6.8,9.4)");
    RadiusDimLayout zero_dir = r;
    zero_dir.dir = Vector3d(0, 0, 0);
    RadiusDimLayout no_extra = r;
    no_extra.extra = 0;
    std::vector<NurbsCurve> zc, nc;
    const bool okz = BuildRadiusDimensionGeometry(Point3d(2, 3, 0), 5, zero_dir, 0.5, zc, text, tags, &val);
    const bool okn = BuildRadiusDimensionGeometry(Point3d(2, 3, 0), 5, no_extra, 0.5, nc, text, tags, &val);
    d8test::Check(okz && Near(SegOf(zc[0]).x1, 10) && Near(SegOf(zc[0]).y1, 3) && okn && Near(SegOf(nc[0]).x0, 2) && Near(SegOf(nc[0]).x1, 7) && NearPt(text.plane.origin, 7.5, 3), "radius dimension: a zero direction falls back to the X axis; without extra length the line ends on the circle");
    DimStyleParams ps;
    ps.precision = 1;
    ps.suffix = "m";
    std::vector<NurbsCurve> sc;
    BuildRadiusDimensionGeometry(Point3d(2, 3, 0), 5, r, 0.5, sc, text, tags, &val, ps);
    d8test::Check(text.text == "R 5.0 m", "radius dimension: the style's precision and suffix reach the label (R 5.0 m)");
  }
  const bool big = BuildRadiusDimensionGeometry(Point3d(0, 0, 0), 12.5, r, 0.5, curves, text, tags, &val);
  d8test::Check(big && Near(val, 12.5) && text.text == "R 12.5" && !BuildRadiusDimensionGeometry(Point3d(0, 0, 0), 0, r, 0.5, curves, text, tags), "radius dimension: a radius of 12.5 reads \"R 12.5\"; zero is refused");
}

// D8-AUTOCAD-EXPRESS-0035: "The program must provide an Express Tool that lists the AutoLISP-defined commands, functions or variables on request, or opens the application loader." (Narrowed to the lists.)
// After (defun c:hello ...), (defun add2 ...), (setq counter 7), (setq label "abc") and (defun c:Zeta ...) the commands are C:HELLO and C:ZETA, the functions ADD2 and the variables COUNTER and LABEL,
// each list sorted. A fresh interpreter lists nothing (the constant PI and the built-in functions are not the program's). Defining add2 again does not duplicate it; a variable that becomes a function
// moves from the variables to the functions.
D8_EXTRA_TEST(Sq6CadLspListsDefinitions) {
  using dino8::lisp::Interp;
  Interp in;
  d8test::Check(in.DefinedSymbols(Interp::SymbolKind::Command).empty() && in.DefinedSymbols(Interp::SymbolKind::Function).empty() && in.DefinedSymbols(Interp::SymbolKind::Variable).empty(), "LSP: a fresh interpreter has no defined commands, functions or variables");
  in.EvalText("(defun c:hello () (princ \"hi\"))");
  in.EvalText("(defun add2 (x) (+ x 2))");
  in.EvalText("(setq counter 7)");
  in.EvalText("(setq label \"abc\")");
  in.EvalText("(defun c:Zeta () nil)");
  const auto cmds = in.DefinedSymbols(Interp::SymbolKind::Command), fns = in.DefinedSymbols(Interp::SymbolKind::Function), vars = in.DefinedSymbols(Interp::SymbolKind::Variable);
  d8test::Check(cmds == std::vector<std::string>({"C:HELLO", "C:ZETA"}) && fns == std::vector<std::string>({"ADD2"}) && vars == std::vector<std::string>({"COUNTER", "LABEL"}), "LSP: commands C:HELLO and C:ZETA, function ADD2, variables COUNTER and LABEL");
  // H7 hardening. The lists are sorted by the upper-case name, not in the order the interpreter keeps them: of a_b, aa and a1 the interpreter holds a1, a_b, aa (lower case, '_' sorts before 'a') but the sorted upper-case
  // list is A1, AA, A_B ('A' is 0x41 and '_' is 0x5F); of the functions f_x and fx it is FX, F_X. A variable named c:foo is a variable, not a command (a command is a function), and a function c:a with a one-letter name after the prefix is a command.
  {
    Interp in2;
    in2.EvalText("(setq c:foo 5)");
    in2.EvalText("(defun c:a () 1)");
    in2.EvalText("(setq a_b 1)");
    in2.EvalText("(setq aa 2)");
    in2.EvalText("(setq a1 3)");
    in2.EvalText("(defun f_x () 1)");
    in2.EvalText("(defun fx () 1)");
    d8test::Check(in2.DefinedSymbols(Interp::SymbolKind::Command) == std::vector<std::string>({"C:A"}) && in2.DefinedSymbols(Interp::SymbolKind::Function) == std::vector<std::string>({"FX", "F_X"}) && in2.DefinedSymbols(Interp::SymbolKind::Variable) == std::vector<std::string>({"A1", "AA", "A_B", "C:FOO"}),
                  "LSP: lists are sorted by the upper-case name (A1, AA, A_B; FX, F_X); a variable c:foo is a variable and a function c:a is a command");
  }
  in.EvalText("(defun add2 (x) (+ x 3))");
  in.EvalText("(defun counter () 1)");
  const auto fns2 = in.DefinedSymbols(Interp::SymbolKind::Function), vars2 = in.DefinedSymbols(Interp::SymbolKind::Variable);
  d8test::Check(fns2 == std::vector<std::string>({"ADD2", "COUNTER"}) && vars2 == std::vector<std::string>({"LABEL"}) && in.DefinedSymbols(Interp::SymbolKind::Command).size() == 2, "LSP: redefining a function does not duplicate it; a variable that became a function moves lists");
}


// D8-AUTOCAD-CMDLINE-0201: "Dino 8 must verify digital signatures of its loadable executable code (ARX, DLL, LSP, FAS, VLX, scripts and similar), reporting signer and modification, and warn on unsigned
// or tampered files." (Narrowed to the check and its report; running it when code loads, and trusted publishers, are a separate row.)
// The fixture comes from OpenSSL, not from this code: a throwaway 1024-bit RSA key signed the file "(defun c:signed () 1)\n" with `openssl dgst -sha256 -sign` (PKCS#1 v1.5), `openssl dgst -verify`
// answered "Verified OK", and only the public modulus and the signature were kept. The signer fingerprint is sha256("<n>:10001") computed with Python's hashlib. A file with that signature file beside it
// is Signed with that fingerprint; after one more byte is appended it is Tampered (the warning says modified); without a signature file it is Unsigned; with the modulus changed in the last digit (another
// key) or a damaged signature file it is Tampered; a text file is not code and is never checked, signed or not. ARX, DLL, LSP, FAS, VLX, SCR (any case) are code; TXT and DWG are not.
D8_EXTRA_TEST(Sq6CadSignedLoadableCode) {
  namespace c2 = dino8::kernel::cad2d;
  namespace fs = std::filesystem;
  const std::string n_hex = "c08fede6b11e46623dde5701641d467cb384fcfc8a1bfcbf391bb48d7e279ed2b121577ddcf33b6f4e96837e783859a8214448ca85c9380dc892b78665edd1a6743529064ebea0cbeac10757c55d21710b9245f870a76396ef2c7e6df6e641b764e3190b8c4baf6e679f0d91e68f6cf598c1f0866bd2280c2d06ca43a4a122a3";
  const std::string sig_hex = "ad316942c6fd4f48de5d3ab3eca040ee2634920d504018962c71b3cbd2baa28ae21c72b7b6a09e35e90ecd46d9d3d16d53107bdb088503dc67e7104294eaad1e95870b53885a9ad71865f583db7a370a56ee6cc95e16339a83fcaa0dd3ecea9b887d166a00eb28b10c905d7f22016fd57dc53a75ea51d1931cb42f4848673a30";
  const std::string fingerprint = "140ca912fb1699a385ea4afb5f94278a5c5051297a6ae1c2f5b60623e058a22f";
  const std::string content = "(defun c:signed () 1)\n";
  const fs::path dir = fs::temp_directory_path() / ("d8_sq6_cad_sig_" + std::to_string(static_cast<long long>(std::hash<std::string>()(std::string(__TIME__) + "sig"))));
  fs::remove_all(dir);
  fs::create_directories(dir);
  auto write = [](const fs::path& p, const std::string& t) { std::ofstream f(p, std::ios::binary); f << t; };
  auto sidecar = [&](const std::string& n, const std::string& sig) {
    return "{\n  \"algorithm\": \"RSA-1024/SHA256/PKCS1v1.5\",\n  \"file\": \"tool.lsp\",\n  \"sha256\": \"858721bbb525e8b7f8db3371feba7f9dee4925aa6646fe5b3d68c3d675449733\",\n  \"public_key\": { \"n\": \"" + n +
           "\", \"e\": \"10001\" },\n  \"signature\": \"" + sig + "\"\n}\n";
  };
  const c2::SidecarVerifier verify = [](const std::string& path, std::string& signer, std::string& error) { return dino8::app::VerifySignatureSidecar(path, "", signer, error); };
  const std::string tool = (dir / "tool.lsp").string();
  write(tool, content);
  write(tool + ".sig", sidecar(n_hex, sig_hex));
  c2::SignatureCheck ok = c2::CheckLoadableCode(tool, verify);
  d8test::Check(ok.status == c2::SignatureStatus::Signed && ok.signer == fingerprint && ok.warning.empty(), "code signature: a file with a valid OpenSSL signature is Signed and reports the signer's fingerprint");
  write(tool, content + "x");
  const c2::SignatureCheck edited = c2::CheckLoadableCode(tool, verify);
  d8test::Check(edited.status == c2::SignatureStatus::Tampered && edited.signer.empty() && edited.warning.find("modified") != std::string::npos, "code signature: a file edited after signing is Tampered and the warning says modified");
  write(tool, content);
  const std::string other = (dir / "other.lsp").string();
  write(other, content);
  const c2::SignatureCheck unsigned_check = c2::CheckLoadableCode(other, verify);
  d8test::Check(unsigned_check.status == c2::SignatureStatus::Unsigned && unsigned_check.warning.find("unsigned") != std::string::npos && unsigned_check.signer.empty(), "code signature: code with no signature file is Unsigned with a warning");
  std::string n_other = n_hex;
  n_other.back() = n_other.back() == '3' ? '5' : '3';
  write(tool + ".sig", sidecar(n_other, sig_hex));
  const c2::SignatureCheck wrong_key = c2::CheckLoadableCode(tool, verify);
  write(tool + ".sig", "not a signature file");
  const c2::SignatureCheck damaged = c2::CheckLoadableCode(tool, verify);
  d8test::Check(wrong_key.status == c2::SignatureStatus::Tampered && damaged.status == c2::SignatureStatus::Tampered && !damaged.warning.empty(), "code signature: a signature that does not fit the key, and a damaged signature file, are Tampered (they fail closed)");
  const std::string note = (dir / "notes.txt").string();
  write(note, "hello");
  const c2::SignatureCheck text = c2::CheckLoadableCode(note, verify);
  write(note + ".sig", "junk");
  const c2::SignatureCheck text_sig = c2::CheckLoadableCode(note, verify);
  d8test::Check(text.status == c2::SignatureStatus::NotCode && text.warning.empty() && text_sig.status == c2::SignatureStatus::NotCode, "code signature: a text file is not code and is not checked, signed or not");
  d8test::Check(c2::IsLoadableCode("a.arx") && c2::IsLoadableCode("B.DLL") && c2::IsLoadableCode("dir.v1/c.Lsp") && c2::IsLoadableCode("d.fas") && c2::IsLoadableCode("e.vlx") && c2::IsLoadableCode("f.scr") && !c2::IsLoadableCode("g.txt") && !c2::IsLoadableCode("h.dwg") && !c2::IsLoadableCode("dir.lsp/noext") && !c2::IsLoadableCode("lsp"),
                "code signature: ARX, DLL, LSP, FAS, VLX and SCR files (any case) are code; TXT, DWG and a name without an extension are not");
  fs::remove_all(dir);
}

}  // namespace
#endif  // DINO8_TEST_HAS_APP_DRAFTING
