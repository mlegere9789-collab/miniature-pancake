// CENSUS2: census rows of the cad-2d factory rewritten into measurable clauses (D8-AUTOCAD-CENSUS-*).
// Kernel code under test: cad2d_census2.h (ArcThroughThreePoints, CircleCentresTwoObjectsRadius, CirclesTangentToThreeLines, TaperWidths, BreakBetweenVertices, MoveVertex, StraightenBetween,
// SetSegmentTangent, ConvertSegmentToArc, ConvertSegmentToLine, SetRadiusFromGrip, MoveCentreFromGrip, FromPoint, MidBetween, IsNegligible, ContactPoints), cad2d_sq11_snap.h (GridLines,
// DisplayedGridSpacing, ParseOsnap3d), cad2d_sq12_select.h (SelectionSession: Add, Pick, Last, SetRemoveMode, Undo).
// Oracle: data/fam_census2_data.h from tools/xo/family_harness/gen_census2.py (exact rational circumcentres and offset-curve intersections, incentre and excentre formulas, arc length in closed form,
// arcs built forward from centre, radius and sweep for the tangent clause, exact lattices and displayed spacings), computed outside the C++.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <limits>
#include <string>
#include <vector>

#include "data/fam_census2_data.h"
#include "dino8/kernel/cad2d_census2.h"
#include "dino8/kernel/cad2d_geom.h"
#include "dino8/kernel/cad2d_sq11_snap.h"
#include "dino8/kernel/cad2d_sq12_select.h"
#include "test_registry.h"

namespace fam_census2 {
namespace c2 = dino8::kernel::cad2d;
namespace cs = dino8::kernel::cad2d::census2;

bool Near(double got, double want, double tol) { return std::fabs(got - want) <= tol * std::max(1.0, std::fabs(want)); }
// Relative to the expected value, but never finer than `floor` (the circles of a few 1e-9 in size need a floor far below 1).
bool NearFloor(double got, double want, double tol, double floor) { return std::fabs(got - want) <= tol * std::max(floor, std::fabs(want)); }
bool SameAngle(double got, double want, double tol) {
  double d = std::fmod(std::fabs(got - want), 360.0);
  if (d > 180.0) d = 360.0 - d;
  return d <= tol;
}
void Report(const char* group, const std::string& label, bool ok, const std::string& why = std::string()) {
  const std::string what = std::string(group) + ": " + label + (ok ? "" : " - " + why);
  d8test::Check(ok, what.c_str());
}
std::string Num(double v) {
  char b[64];
  std::snprintf(b, sizeof b, "%.17g", v);
  return b;
}
c2::P2 P(const Pt& p) { return {p.x, p.y}; }
cs::WidePline Make(const std::vector<Vtx>& in, bool closed) {
  cs::WidePline pl;
  pl.closed = closed;
  for (const Vtx& v : in) {
    cs::WideVertex w;
    w.p = {v.x, v.y};
    w.bulge = v.bulge;
    w.w0 = v.w0;
    w.w1 = v.w1;
    pl.v.push_back(w);
  }
  return pl;
}
c2::Pline MakeBulge(const std::vector<Vtx>& in, bool closed) {
  c2::Pline pl;
  pl.closed = closed;
  for (const Vtx& v : in) {
    c2::PlineVertex w;
    w.p = {v.x, v.y};
    w.bulge = v.bulge;
    pl.v.push_back(w);
  }
  return pl;
}
bool SameVertices(const cs::WidePline& got, const std::vector<Vtx>& want, double tol, std::string& why) {
  if (got.v.size() != want.size()) { why = "vertex count " + std::to_string(got.v.size()) + " instead of " + std::to_string(want.size()); return false; }
  for (std::size_t i = 0; i < want.size(); ++i) {
    const cs::WideVertex& g = got.v[i];
    if (!Near(g.p.x, want[i].x, tol) || !Near(g.p.y, want[i].y, tol) || !Near(g.bulge, want[i].bulge, tol) || !Near(g.w0, want[i].w0, tol) || !Near(g.w1, want[i].w1, tol)) {
      why = "vertex " + std::to_string(i) + " is (" + Num(g.p.x) + "," + Num(g.p.y) + ") bulge " + Num(g.bulge) + " widths " + Num(g.w0) + " " + Num(g.w1);
      return false;
    }
  }
  return true;
}
// Distance from a point to the unbounded line through a and b.
double LineDistance(c2::P2 p, c2::P2 a, c2::P2 b) {
  return std::fabs((b.x - a.x) * (p.y - a.y) - (b.y - a.y) * (p.x - a.x)) / std::hypot(b.x - a.x, b.y - a.y);
}
// The circle (centre c, radius r) touches the object: a line at distance r from the centre, a circle at distance R + r or |R - r|.
bool TouchesObject(const Obj& o, c2::P2 c, double r) {
  if (!o.circle) return std::fabs(LineDistance(c, {o.ax, o.ay}, {o.bx, o.by}) - r) <= 2e-8 * std::max(1.0, r);
  const double d = std::hypot(c.x - o.ax, c.y - o.ay);
  return std::fabs(d - (o.r + r)) <= 2e-8 * std::max(1.0, d) || std::fabs(d - std::fabs(o.r - r)) <= 2e-8 * std::max(1.0, d);
}
cs::TangentSource Source(const Obj& o) {
  cs::TangentSource s;
  s.is_circle = o.circle != 0;
  s.a = {o.ax, o.ay};
  s.b = {o.bx, o.by};
  s.radius = o.r;
  return s;
}
c2::Ent MakeEnt(int kind, const Pt& c, double r, double a0, double a1) {
  c2::Ent e;
  e.kind = kind == 0 ? c2::EntKind::Circle : kind == 1 ? c2::EntKind::Arc : c2::EntKind::Line;
  e.c = P(c);
  e.r = r;
  e.a0 = a0;
  e.a1 = a1;
  return e;
}
}  // namespace fam_census2

// D8-AUTOCAD-CENSUS-0004 (rewritten): the arc that starts at a point, passes through a second and ends at a third.
D8_EXTRA_TEST(Census2ArcThroughThreePointsCentreSweepAndBulge) {
  using namespace fam_census2;
  for (const ArcCase& c : kArcs) {
    const cs::ThreePointArc g = cs::ArcThroughThreePoints(P(c.a), P(c.m), P(c.b));
    // clause: D8-AUTOCAD-CENSUS-0004 3
    if (!c.ok || !g.ok) {
      Report("three-point arc", c.label, g.ok == c.ok, "ok flag differs");
      continue;
    }
    // clause: D8-AUTOCAD-CENSUS-0004 1
    const bool centre = Near(g.centre.x, c.centre.x, 1e-9) && Near(g.centre.y, c.centre.y, 1e-9) && Near(g.radius, c.radius, 1e-9);
    // clause: D8-AUTOCAD-CENSUS-0004 2
    const bool in_range = g.start_deg >= 0 && g.start_deg < 360 && g.end_deg >= 0 && g.end_deg < 360 && g.sweep_deg > 0 && g.sweep_deg < 360;
    const bool angles = in_range && SameAngle(g.start_deg, c.start, 1e-7) && SameAngle(g.end_deg, c.end, 1e-7) && std::fabs(g.sweep_deg - c.sweep) <= 1e-7 && g.ccw == c.ccw;
    const bool sizes = Near(g.length, c.length, 1e-9) && Near(g.bulge, c.bulge, 1e-9);
    Report("three-point arc", c.label, centre && angles && sizes,
           "centre " + Num(g.centre.x) + "," + Num(g.centre.y) + " r " + Num(g.radius) + " start " + Num(g.start_deg) + " end " + Num(g.end_deg) + " sweep " + Num(g.sweep_deg) + " bulge " + Num(g.bulge));
  }
}

// D8-AUTOCAD-CENSUS-0002 (rewritten): the centres of the circles of a given radius that touch two lines and/or circles.
D8_EXTRA_TEST(Census2CircleCentresTwoObjectsRadius) {
  using namespace fam_census2;
  for (const TtrCase& c : kTtr) {
    const std::vector<c2::P2> got = cs::CircleCentresTwoObjectsRadius(Source(c.o1), Source(c.o2), c.r);
    // clause: D8-AUTOCAD-CENSUS-0002 1
    bool ok = got.size() == c.want.size();
    std::string why = "got " + std::to_string(got.size()) + " centres, wanted " + std::to_string(c.want.size());
    for (std::size_t i = 0; ok && i < c.want.size(); ++i) {
      bool found = false;
      for (const c2::P2& g : got) found = found || (Near(g.x, c.want[i].x, 1e-8) && Near(g.y, c.want[i].y, 1e-8));
      if (!found) { ok = false; why = "centre " + Num(c.want[i].x) + "," + Num(c.want[i].y) + " missing"; }
    }
    // clause: D8-AUTOCAD-CENSUS-0002 2
    // clause: D8-AUTOCAD-CENSUS-0002 3
    // clause: D8-AUTOCAD-CENSUS-0002 4
    for (const c2::P2& g : got)
      if (!TouchesObject(c.o1, g, c.r) || !TouchesObject(c.o2, g, c.r)) { ok = false; why = "centre " + Num(g.x) + "," + Num(g.y) + " does not touch both objects"; }
    Report("tangent circles by radius", c.label, ok, why);
  }
}

// D8-AUTOCAD-CENSUS-0003 (rewritten, three lines only): the circles that touch three lines.
D8_EXTRA_TEST(Census2CirclesTangentToThreeLines) {
  using namespace fam_census2;
  for (const TttCase& c : kTtt) {
    cs::TangentSource lines[3];
    for (int i = 0; i < 3; ++i) {
      lines[i].a = P(c.a[i]);
      lines[i].b = P(c.b[i]);
    }
    const std::vector<cs::TangentCircle> got = cs::CirclesTangentToThreeLines(lines[0], lines[1], lines[2]);
    // clause: D8-AUTOCAD-CENSUS-0003 1
    // clause: D8-AUTOCAD-CENSUS-0003 2
    // clause: D8-AUTOCAD-CENSUS-0003 3
    // clause: D8-AUTOCAD-CENSUS-0003 4
    bool ok = got.size() == c.want.size();
    std::string why = "got " + std::to_string(got.size()) + " circles, wanted " + std::to_string(c.want.size());
    for (std::size_t i = 0; ok && i < c.want.size(); ++i) {
      bool found = false;
      for (const cs::TangentCircle& g : got)
        found = found || (NearFloor(g.centre.x, c.want[i].x, c.tol, c.floor) && NearFloor(g.centre.y, c.want[i].y, c.tol, c.floor) && NearFloor(g.radius, c.want[i].r, c.tol, c.floor));
      if (!found) { ok = false; why = "circle " + Num(c.want[i].x) + "," + Num(c.want[i].y) + " r " + Num(c.want[i].r) + " missing"; }
    }
    for (const cs::TangentCircle& g : got)
      for (int i = 0; i < 3; ++i)
        if (std::fabs(LineDistance(g.centre, lines[i].a, lines[i].b) - g.radius) > c.tol * std::max(c.floor, g.radius)) { ok = false; why = "a circle does not touch line " + std::to_string(i); }
    Report("tangent circles to three lines", c.label, ok, why);
  }
}

// D8-AUTOCAD-CENSUS-0006 (rewritten): the width of a polyline grows in a straight line along its length from a start width to an end width.
D8_EXTRA_TEST(Census2PolylineTaperWidthsAlongLength) {
  using namespace fam_census2;
  for (const TaperCase& c : kTaper) {
    cs::WidePline pl = Make(c.in, c.closed);
    const bool ok = cs::TaperWidths(pl, c.w0, c.w1);
    // clause: D8-AUTOCAD-CENSUS-0006 4
    std::string why;
    bool good = ok == c.ok;
    if (!good) why = "ok flag differs";
    // clause: D8-AUTOCAD-CENSUS-0006 1
    // clause: D8-AUTOCAD-CENSUS-0006 2
    // clause: D8-AUTOCAD-CENSUS-0006 3
    if (good && c.ok) good = SameVertices(pl, c.want, 1e-9, why);
    if (good && !c.ok) good = SameVertices(pl, c.in, 0.0, why);  // a refusal leaves the polyline as it was
    Report("polyline taper", c.label, good, why);
  }
}

// D8-AUTOCAD-CENSUS-0007 (rewritten): breaking a polyline between two vertices.
D8_EXTRA_TEST(Census2PolylineBreakBetweenVertices) {
  using namespace fam_census2;
  for (const BreakCase& c : kBreak) {
    const cs::WidePline pl = Make(c.in, c.closed);
    const cs::BreakResult r = cs::BreakBetweenVertices(pl, static_cast<std::size_t>(c.i), static_cast<std::size_t>(c.j));
    // clause: D8-AUTOCAD-CENSUS-0007 3
    std::string why = "ok flag differs";
    bool good = r.ok == c.ok;
    // clause: D8-AUTOCAD-CENSUS-0007 1
    // clause: D8-AUTOCAD-CENSUS-0007 2
    if (good && r.parts.size() != c.parts.size()) { good = false; why = "part count " + std::to_string(r.parts.size()) + " instead of " + std::to_string(c.parts.size()); }
    for (std::size_t k = 0; good && k < c.parts.size(); ++k) {
      good = SameVertices(r.parts[k], c.parts[k], 1e-12, why) && !r.parts[k].closed;
      if (!good && why.empty()) why = "part is closed";
    }
    Report("polyline break", c.label, good, why);
  }
}

// D8-AUTOCAD-CENSUS-0008 (rewritten): moving one vertex of a polyline.
D8_EXTRA_TEST(Census2PolylineMoveVertex) {
  using namespace fam_census2;
  for (const MoveCase& c : kMove) {
    cs::WidePline pl = Make(c.in, c.closed);
    const bool ok = cs::MoveVertex(pl, static_cast<std::size_t>(c.i), P(c.to));
    std::string why = "ok flag differs";
    bool good = ok == c.ok;
    // clause: D8-AUTOCAD-CENSUS-0008 3
    if (good && !c.ok) good = SameVertices(pl, c.in, 0.0, why);
    // clause: D8-AUTOCAD-CENSUS-0008 1
    if (good && c.ok) good = SameVertices(pl, c.want, 0.0, why);
    // clause: D8-AUTOCAD-CENSUS-0008 2
    if (good && c.ok) {
      const std::size_t segs = cs::WideSegmentCount(pl);
      if (segs != c.lens.size()) { good = false; why = "segment count"; }
      for (std::size_t k = 0; good && k < segs; ++k)
        if (!Near(cs::WideSegmentLength(pl, k), c.lens[k], 1e-9)) { good = false; why = "segment " + std::to_string(k) + " length " + Num(cs::WideSegmentLength(pl, k)) + " instead of " + Num(c.lens[k]); }
    }
    Report("polyline move vertex", c.label, good, why);
  }
}

// D8-AUTOCAD-CENSUS-0009 (rewritten): straightening a polyline between two vertices.
D8_EXTRA_TEST(Census2PolylineStraightenBetweenVertices) {
  using namespace fam_census2;
  for (const StraightCase& c : kStraight) {
    cs::WidePline pl = Make(c.in, c.closed);
    const bool ok = cs::StraightenBetween(pl, static_cast<std::size_t>(c.i), static_cast<std::size_t>(c.j));
    // clause: D8-AUTOCAD-CENSUS-0009 2
    std::string why = "ok flag differs";
    bool good = ok == c.ok;
    if (good && !c.ok) good = SameVertices(pl, c.in, 0.0, why);
    // clause: D8-AUTOCAD-CENSUS-0009 1
    if (good && c.ok) good = SameVertices(pl, c.want, 0.0, why);
    Report("polyline straighten", c.label, good, why);
  }
}

// D8-AUTOCAD-CENSUS-0010 (rewritten): setting the direction in which a segment leaves its first vertex.
D8_EXTRA_TEST(Census2PolylineSegmentTangentSetsBulge) {
  using namespace fam_census2;
  for (const TangentCase& c : kTangent) {
    cs::WidePline pl = Make(c.in, c.closed);
    const bool ok = cs::SetSegmentTangent(pl, static_cast<std::size_t>(c.i), c.tangent);
    // clause: D8-AUTOCAD-CENSUS-0010 3
    std::string why = "ok flag differs";
    bool good = ok == c.ok;
    if (good && !c.ok) good = SameVertices(pl, c.in, 0.0, why);
    // clause: D8-AUTOCAD-CENSUS-0010 1
    // clause: D8-AUTOCAD-CENSUS-0010 2
    // clause: D8-AUTOCAD-CENSUS-0010 4
    if (good && c.ok) {
      const double got = pl.v[static_cast<std::size_t>(c.i)].bulge;
      good = Near(got, c.bulge, c.tol);
      if (!good) why = "bulge " + Num(got) + " instead of " + Num(c.bulge);
      for (std::size_t k = 0; good && k < pl.v.size(); ++k)  // only the one segment changes
        if (static_cast<int>(k) != c.i && (pl.v[k].bulge != c.in[k].bulge || pl.v[k].p.x != c.in[k].x || pl.v[k].p.y != c.in[k].y)) { good = false; why = "another vertex changed"; }
    }
    Report("polyline tangent", c.label, good, why);
  }
}

// D8-AUTOCAD-CENSUS-1360 (rewritten): a segment dragged to a point becomes the arc through its ends and that point.
D8_EXTRA_TEST(Census2GripConvertSegmentToArc) {
  using namespace fam_census2;
  for (const GripArcCase& c : kGripArc) {
    c2::Pline pl = MakeBulge(c.in, c.closed);
    const bool ok = cs::ConvertSegmentToArc(pl, static_cast<std::size_t>(c.i), P(c.through));
    // clause: D8-AUTOCAD-CENSUS-1360 2
    std::string why = "ok flag differs";
    bool good = ok == c.ok;
    if (good && !c.ok)
      for (std::size_t k = 0; k < pl.v.size(); ++k) good = good && pl.v[k].bulge == c.in[k].bulge;
    // clause: D8-AUTOCAD-CENSUS-1360 1
    if (good && c.ok) {
      const std::size_t i = static_cast<std::size_t>(c.i);
      good = Near(pl.v[i].bulge, c.bulge, 1e-9);
      if (!good) why = "bulge " + Num(pl.v[i].bulge) + " instead of " + Num(c.bulge);
      // the arc the segment now describes passes through the dragged point
      if (good) {
        const c2::Ent arc = c2::BulgeArc(pl.v[i].p, pl.v[(i + 1) % pl.v.size()].p, pl.v[i].bulge);
        good = Near(c2::Dist(arc.c, P(c.through)), arc.r, 1e-9);
        if (!good) why = "the arc does not pass through the dragged point";
      }
      for (std::size_t k = 0; good && k < pl.v.size(); ++k)
        if (k != i && pl.v[k].bulge != c.in[k].bulge) { good = false; why = "another segment changed"; }
    }
    Report("grip convert to arc", c.label, good, why);
  }
}

// D8-AUTOCAD-CENSUS-1361 (rewritten): a segment converted to a line.
D8_EXTRA_TEST(Census2GripConvertSegmentToLine) {
  using namespace fam_census2;
  for (const GripLineCase& c : kGripLine) {
    c2::Pline pl = MakeBulge(c.in, c.closed);
    const bool ok = cs::ConvertSegmentToLine(pl, static_cast<std::size_t>(c.i));
    // clause: D8-AUTOCAD-CENSUS-1361 2
    std::string why = "ok flag differs";
    bool good = ok == c.ok;
    // clause: D8-AUTOCAD-CENSUS-1361 1
    for (std::size_t k = 0; good && k < pl.v.size(); ++k)
      if (pl.v[k].bulge != c.bulges[k] || pl.v[k].p.x != c.in[k].x || pl.v[k].p.y != c.in[k].y) { good = false; why = "vertex " + std::to_string(k) + " differs"; }
    Report("grip convert to line", c.label, good, why);
  }
}

// D8-AUTOCAD-CENSUS-1364 (rewritten): the radius grip of a circle or arc.
D8_EXTRA_TEST(Census2GripRadiusFromDraggedPoint) {
  using namespace fam_census2;
  for (const GripRadiusCase& c : kGripRadius) {
    c2::Ent e = MakeEnt(c.kind, c.c, c.r, c.a0, c.a1);
    const bool ok = cs::SetRadiusFromGrip(e, P(c.grip));
    // clause: D8-AUTOCAD-CENSUS-1364 2
    // clause: D8-AUTOCAD-CENSUS-1364 1
    const bool good = ok == c.ok && Near(e.r, c.want_r, 1e-12) && e.c.x == c.c.x && e.c.y == c.c.y && e.a0 == c.a0 && e.a1 == c.a1;
    Report("grip radius", c.label, good, "radius " + Num(e.r) + " instead of " + Num(c.want_r));
  }
}

// D8-AUTOCAD-CENSUS-1365 (rewritten): the centre grip of a circle or arc.
D8_EXTRA_TEST(Census2GripCentreMovesCentre) {
  using namespace fam_census2;
  for (const GripCentreCase& c : kGripCentre) {
    c2::Ent e = MakeEnt(c.kind, c.c, c.r, c.a0, c.a1);
    const bool ok = cs::MoveCentreFromGrip(e, P(c.to));
    // clause: D8-AUTOCAD-CENSUS-1365 2
    // clause: D8-AUTOCAD-CENSUS-1365 1
    const bool good = ok == c.ok && e.c.x == c.want_c.x && e.c.y == c.want_c.y && e.r == c.r && e.a0 == c.a0 && e.a1 == c.a1;
    Report("grip centre", c.label, good, "centre " + Num(e.c.x) + "," + Num(e.c.y));
  }
}

// D8-AUTOCAD-CENSUS-1325 (rewritten): From: the point at an offset from a reference point.
D8_EXTRA_TEST(Census2FromPointReferencePlusOffset) {
  using namespace fam_census2;
  for (const PointCase& c : kPoints) {
    // clause: D8-AUTOCAD-CENSUS-1325 1
    const c2::P2 g = cs::FromPoint(P(c.p), P(c.q));
    Report("from point", c.label, g.x == c.from_sum.x && g.y == c.from_sum.y, "got " + Num(g.x) + "," + Num(g.y));
  }
}

// D8-AUTOCAD-CENSUS-1328 (rewritten): Mid Between 2 Points.
D8_EXTRA_TEST(Census2MidBetweenTwoPoints) {
  using namespace fam_census2;
  for (const PointCase& c : kPoints) {
    // clause: D8-AUTOCAD-CENSUS-1328 1
    const c2::P2 g = cs::MidBetween(P(c.p), P(c.q)), h = cs::MidBetween(P(c.q), P(c.p));
    Report("mid between", c.label, g.x == c.mid.x && g.y == c.mid.y && h.x == c.mid.x && h.y == c.mid.y, "got " + Num(g.x) + "," + Num(g.y));
  }
}

// D8-AUTOCAD-CENSUS-0984 and D8-AUTOCAD-CENSUS-0986 (rewritten): grid lines from a base point with every n-th line major.
D8_EXTRA_TEST(Census2GridLinesFromBaseWithMajorFrequency) {
  using namespace fam_census2;
  for (const GridCase& c : kGrid) {
    const std::vector<c2::sq11::GridLine> got = c2::sq11::GridLines(c.lo, c.hi, c.origin, c.spacing, c.major);
    std::string why = "got " + std::to_string(got.size()) + " lines, wanted " + std::to_string(c.want.size());
    bool good = got.size() == c.want.size();
    for (std::size_t k = 0; good && k < got.size(); ++k) {
      // clause: D8-AUTOCAD-CENSUS-0984 1
      // clause: D8-AUTOCAD-CENSUS-0984 2
      if (!Near(got[k].pos, c.want[k].pos, 1e-12)) { good = false; why = "line " + std::to_string(k) + " at " + Num(got[k].pos) + " instead of " + Num(c.want[k].pos); }
      // clause: D8-AUTOCAD-CENSUS-0986 1
      // clause: D8-AUTOCAD-CENSUS-0986 2
      else if (got[k].major != c.want[k].major) { good = false; why = "line " + std::to_string(k) + " major flag"; }
    }
    Report("grid lines", c.label, good, why);
  }
}

// D8-AUTOCAD-CENSUS-0987 (rewritten): the spacing the grid is drawn with when finer lines may appear on zooming in.
D8_EXTRA_TEST(Census2GridDisplayedSpacingSubdivision) {
  using namespace fam_census2;
  for (const DispCase& c : kDisp) {
    // clause: D8-AUTOCAD-CENSUS-0987 1
    // clause: D8-AUTOCAD-CENSUS-0987 2
    // clause: D8-AUTOCAD-CENSUS-0987 3
    const double got = c2::sq11::DisplayedGridSpacing(c.spacing, c.major, c.adaptive, c.subdivision, c.ppu);
    Report("displayed grid spacing", c.label, Near(got, c.want, 1e-12), "got " + Num(got) + " instead of " + Num(c.want));
  }
}

// D8-AUTOCAD-CENSUS-0990, -1346, -1347 and -1348 (rewritten): the list of 3D object snap modes.
D8_EXTRA_TEST(Census2Osnap3dModeWords) {
  using namespace fam_census2;
  for (const OsnapCase& c : kOsnap) {
    unsigned mask = c.start;
    const bool ok = c2::sq11::ParseOsnap3d(c.text, mask);
    // clause: D8-AUTOCAD-CENSUS-0990 1
    // clause: D8-AUTOCAD-CENSUS-0990 2
    // clause: D8-AUTOCAD-CENSUS-0990 3
    // clause: D8-AUTOCAD-CENSUS-1346 1
    // clause: D8-AUTOCAD-CENSUS-1347 1
    // clause: D8-AUTOCAD-CENSUS-1348 1
    Report("3D snap words", c.label, ok == c.ok && mask == c.want, "mask " + std::to_string(mask) + " instead of " + std::to_string(c.want));
  }
}

// D8-AUTOCAD-CENSUS-0002 and -0003 (rewritten): the tolerance rules the circle clauses use, tested at their edges.
D8_EXTRA_TEST(Census2ContactToleranceEdges) {
  using namespace fam_census2;
  // clause: D8-AUTOCAD-CENSUS-0002 4
  // clause: D8-AUTOCAD-CENSUS-0003 4
  for (const NegCase& c : kNeg) Report("negligible number", Num(c.v), cs::IsNegligible(c.v) == c.want, "wrong answer");
  // clause: D8-AUTOCAD-CENSUS-0002 4
  for (const ContactCase& c : kContact) {
    const int got = cs::ContactPoints(c.h2, c.scale);
    Report("contact points", "h2 " + Num(c.h2) + " scale " + Num(c.scale), got == c.want, "got " + std::to_string(got) + " instead of " + std::to_string(c.want));
  }
}

// D8-AUTOCAD-CENSUS-1351, -1353, -1354 and -1356 (rewritten): the Last selection, the Add and Remove modes and Undo of a selection set built by picks.
D8_EXTRA_TEST(Census2SelectionPickLastAddRemoveUndo) {
  using namespace fam_census2;
  using c2::sq12::SelectionSession;
  using c2::sq12::SelObject;
  for (const SelSeq& seq : kSelSeqs) {
    SelectionSession s;
    for (const SelObj& o : kSelScene) {
      if (seq.empty_scene) break;
      SelObject ob;
      ob.kind = o.kind == 0 ? SelObject::Line : o.kind == 1 ? SelObject::Circle : SelObject::Point;
      ob.a = {o.ax, o.ay};
      ob.b = {o.bx, o.by};
      ob.r = o.r;
      const int number = s.Add(ob);
      if (number != static_cast<int>(&o - &kSelScene[0]) + 1) d8test::Check(false, "objects are numbered 1, 2, 3 in the order they are added");
    }
    bool good = true;
    std::string why;
    for (std::size_t k = 0; good && k < seq.ops.size(); ++k) {
      const SelOp& op = seq.ops[k];
      bool r = true;
      if (op.op == 0) r = op.shift ? s.Pick({op.x, op.y}, op.aperture, true) : s.Pick({op.x, op.y}, op.aperture);
      else if (op.op == 1) r = s.Last();
      else if (op.op == 2) s.SetRemoveMode(op.x != 0);
      else if (op.op == 4) s.SetSingle(op.x != 0);
      else r = s.Undo();
      if (r != op.ok) { good = false; why = "step " + std::to_string(k) + " returned " + (r ? "true" : "false"); }
      else if (s.Selected() != op.set) {
        good = false;
        why = "step " + std::to_string(k) + " left";
        for (int id : s.Selected()) why += " " + std::to_string(id);
      }
    }
    // clause: D8-AUTOCAD-CENSUS-1351 1
    // clause: D8-AUTOCAD-CENSUS-1351 2
    // clause: D8-AUTOCAD-CENSUS-1353 1
    // clause: D8-AUTOCAD-CENSUS-1353 2
    // clause: D8-AUTOCAD-CENSUS-1354 1
    // clause: D8-AUTOCAD-CENSUS-1354 2
    // clause: D8-AUTOCAD-CENSUS-1356 1
    // clause: D8-AUTOCAD-CENSUS-1356 2
    // clause: D8-AUTOCAD-CENSUS-1356 3
    Report("selection sequence", seq.label, good, why);
  }
}
