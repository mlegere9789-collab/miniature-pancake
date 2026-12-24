// Squad "flow", wave 17: vector, plane, curve and transform components (Plane 3Pt, Unit X/Y/Z, Line SDL, Evaluate Length, Rotate, Polar Array).
// Each test builds a real Flow graph around the component, solves it headlessly, saves it to .dflow text, reloads and solves again.
// Every expected value is a closed form or a hand-worked example written next to it; nothing is read back from the component under test.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "flow/FlowBlenderCommon.h"
#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;
namespace bl = dino8::flow::bl;
constexpr double kPi = 3.14159265358979323846;

bool Flagged(Rig& r) { return !r.node->error.empty() && r.Out(0).ItemCount() == 0; }
Point3d StartOf(const Value& v) { return v.curve->PointAt(v.curve->Domain().min); }
Point3d EndOf(const Value& v) { return v.curve->PointAt(v.curve->Domain().max); }
bool Near3(const Point3d& p, double x, double y, double z, double tol) { return Near(p.x, x, tol) && Near(p.y, y, tol) && Near(p.z, z, tol); }
bool Vec3(const Vector3d& p, double x, double y, double z, double tol) { return Near(p.x, x, tol) && Near(p.y, y, tol) && Near(p.z, z, tol); }

dino8::kernel::Mesh UnitCubeMesh() {
  bl::MB mb;
  for (int k = 0; k < 8; ++k) mb.V((k & 1) ? 1 : 0, (k & 2) ? 1 : 0, (k & 4) ? 1 : 0);
  mb.Quad(0, 2, 3, 1); mb.Quad(4, 5, 7, 6); mb.Quad(0, 1, 5, 4); mb.Quad(2, 6, 7, 3); mb.Quad(0, 4, 6, 2); mb.Quad(1, 3, 7, 5);
  return mb.Build();
}
// The vertex box of a mesh value, read from the raw single-precision vertices.
struct Box3 { double x0, y0, z0, x1, y1, z1; };
Box3 VertexBox(const dino8::kernel::Mesh& m) {
  Box3 b{1e300, 1e300, 1e300, -1e300, -1e300, -1e300};
  const ON_Mesh& r = m.raw();
  for (int i = 0; i < r.VertexCount(); ++i) {
    const ON_3fPoint& p = r.m_V[i];
    b.x0 = std::min(b.x0, static_cast<double>(p.x)); b.y0 = std::min(b.y0, static_cast<double>(p.y)); b.z0 = std::min(b.z0, static_cast<double>(p.z));
    b.x1 = std::max(b.x1, static_cast<double>(p.x)); b.y1 = std::max(b.y1, static_cast<double>(p.y)); b.z1 = std::max(b.z1, static_cast<double>(p.z));
  }
  return b;
}
bool BoxIs(const Box3& b, double x0, double y0, double z0, double x1, double y1, double z1, double tol) {
  return Near(b.x0, x0, tol) && Near(b.y0, y0, tol) && Near(b.z0, z0, tol) && Near(b.x1, x1, tol) && Near(b.y1, y1, tol) && Near(b.z1, z1, tol);
}
Plane PlaneOf(double ox, double oy, double oz, Vector3d x, Vector3d y) {
  Plane p; p.origin = Point3d(ox, oy, oz); p.x = x; p.y = y; return p;
}
}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-VECTOR-0050 Plane 3Pt (Vector > Plane): the plane through three points.
// Clauses: (1) ports: Origin, X Point, Y Point (points) in; Plane out; (2) the origin is the first point, the X axis is the unit vector from the first toward the second point, the Y axis is the unit vector perpendicular to X, in the plane,
// on the side of the third point, and the normal is X cross Y (the unit vector of (B - A) x (C - A)): (0,0,0),(1,0,0),(0,1,0) -> X (1,0,0), Y (0,1,0), normal (0,0,1); (1,2,3),(4,2,3),(1,6,3) -> origin (1,2,3), same axes;
// (1,2,3),(1,2,8),(3,2,3) -> X (0,0,1), Y (1,0,0), normal (0,1,0); a third point that is not above the X axis, (0,0,0),(2,0,0),(1,3,0) -> Y (0,1,0); a third point below, (0,0,0),(1,0,0),(0,-1,0) -> Y (0,-1,0), normal (0,0,-1);
// a slanted case (0,0,0),(1,1,0),(0,1,1) -> X (1,1,0)/sqrt 2, Y (-1/2,1/2,1)/sqrt 1.5, normal (1,-1,1)/sqrt 3; (3) the axes are unit length and at right angles, also for triangles of side 1e-7, 1e-3 and 1e6 (scale does not matter);
// swapping the second and third points swaps the axes and turns the normal around; (4) collinear points ((0,0,0),(1,1,1),(2,2,2)), a repeated point, three equal points, and a third point so close to the X axis that
// sin(angle) is 5e-15 are flagged with no plane; a third point at sin(angle) exactly 1e-12 is flagged too (the limit is inclusive), and one at sin(angle) 5e-10 still gives a plane; nothing wired is flagged; (5) a list of three triples gives three planes in order; (6) the same after .dflow save and load; within 1e-12.
D8_EXTRA_TEST(Sq17FlowPlane3PtOriginXAxisAndYSide) {
  Chk(InPalette("Plane 3Pt", "Vector", "Plane"), "Plane 3Pt is in the palette under Vector > Plane");
  Chk(Palette("Plane 3Pt") && PortSignature(Palette("Plane 3Pt")->inputs) == "Origin:Point:item, X Point:Point:item, Y Point:Point:item" && PortSignature(Palette("Plane 3Pt")->outputs) == "Plane:Plane:item", "Plane 3Pt: the ports, in order, with their kinds");
  const double r2 = std::sqrt(2.0), r15 = std::sqrt(1.5), r3 = std::sqrt(3.0);
  struct Row { const char* name; double a[3], b[3], c[3]; double ox, oy, oz; double x[3], y[3], n[3]; };
  const Row rows[] = {
      {"unit XY", {0, 0, 0}, {1, 0, 0}, {0, 1, 0}, 0, 0, 0, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}},
      {"shifted XY", {1, 2, 3}, {4, 2, 3}, {1, 6, 3}, 1, 2, 3, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}},
      {"X along Z", {1, 2, 3}, {1, 2, 8}, {3, 2, 3}, 1, 2, 3, {0, 0, 1}, {1, 0, 0}, {0, 1, 0}},
      {"third point not above the axis", {0, 0, 0}, {2, 0, 0}, {1, 3, 0}, 0, 0, 0, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}},
      {"third point below", {0, 0, 0}, {1, 0, 0}, {0, -1, 0}, 0, 0, 0, {1, 0, 0}, {0, -1, 0}, {0, 0, -1}},
      {"slanted", {0, 0, 0}, {1, 1, 0}, {0, 1, 1}, 0, 0, 0, {1 / r2, 1 / r2, 0}, {-0.5 / r15, 0.5 / r15, 1 / r15}, {1 / r3, -1 / r3, 1 / r3}},
      {"swapped second and third", {0, 0, 0}, {0, 1, 0}, {1, 0, 0}, 0, 0, 0, {0, 1, 0}, {1, 0, 0}, {0, 0, -1}},
      {"tiny triangle", {0, 0, 0}, {1e-3, 0, 0}, {0, 1e-3, 0}, 0, 0, 0, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}},
      {"huge triangle", {0, 0, 0}, {1e6, 0, 0}, {0, 1e6, 0}, 0, 0, 0, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}},
      {"very tiny triangle", {0, 0, 0}, {1e-7, 0, 0}, {0, 1e-7, 0}, 0, 0, 0, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}},
      {"sin 5e-10", {0, 0, 0}, {1, 0, 0}, {2, 1e-9, 0}, 0, 0, 0, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}},
  };
  for (const Row& w : rows) {
    Rig r("Plane 3Pt");
    if (!r.node) { Chk(false, "Plane 3Pt can be added to a graph"); return; }
    r.Set(0, P(w.a[0], w.a[1], w.a[2])); r.Set(1, P(w.b[0], w.b[1], w.b[2])); r.Set(2, P(w.c[0], w.c[1], w.c[2]));
    BothWays(r, std::string("Plane 3Pt ") + w.name, [&](Rig& x, const std::string& what) {
      const Value v = x.Item(0);
      Chk(x.node->error.empty() && v.kind == Kind::Plane, what + ": a plane comes out");
      if (v.kind != Kind::Plane) return;
      const double tol = 1e-12;
      Chk(Near3(v.plane.origin, w.ox, w.oy, w.oz, 1e-12), what + ": the origin is the first point");
      Chk(Vec3(v.plane.x, w.x[0], w.x[1], w.x[2], tol), what + ": X axis");
      Chk(Vec3(v.plane.y, w.y[0], w.y[1], w.y[2], tol), what + ": Y axis");
      const Vector3d n = v.plane.Normal();
      Chk(Vec3(n, w.n[0], w.n[1], w.n[2], tol), what + ": normal X cross Y");
      Chk(Near(v.plane.x.Length(), 1, 1e-12) && Near(v.plane.y.Length(), 1, 1e-12) && Near(ON_DotProduct(v.plane.x, v.plane.y), 0, 1e-12), what + ": unit axes at right angles");
    });
  }
  struct Bad { const char* name; double a[3], b[3], c[3]; };
  const Bad bads[] = {
      {"collinear", {0, 0, 0}, {1, 1, 1}, {2, 2, 2}},
      {"repeated point", {0, 0, 0}, {0, 0, 0}, {1, 0, 0}},
      {"second equals third", {0, 0, 0}, {1, 0, 0}, {1, 0, 0}},
      {"three equal points", {5, 5, 5}, {5, 5, 5}, {5, 5, 5}},
      {"sin 5e-15", {0, 0, 0}, {1, 0, 0}, {2, 1e-14, 0}},
      {"sin exactly 1e-12", {0, 0, 0}, {1, 0, 0}, {1, 1e-12, 0}},
      {"third point behind the first on the line", {0, 0, 0}, {1, 0, 0}, {-3, 0, 0}},
  };
  for (const Bad& w : bads) {
    Rig r("Plane 3Pt");
    r.Set(0, P(w.a[0], w.a[1], w.a[2])); r.Set(1, P(w.b[0], w.b[1], w.b[2])); r.Set(2, P(w.c[0], w.c[1], w.c[2]));
    r.Solve();
    Chk(Flagged(r), std::string("Plane 3Pt ") + w.name + ": flagged, no plane");
  }
  {
    Rig r("Plane 3Pt");
    r.Solve();
    Chk(Flagged(r), "nothing wired: flagged, no plane");
  }
  {
    Rig r("Plane 3Pt");
    r.FeedList(0, {P(0, 0, 0), P(0, 0, 1)});
    r.FeedList(1, {P(1, 0, 0), P(0, 1, 1)});
    r.FeedList(2, {P(0, 1, 0), P(0, 0, 2)});
    r.Solve();
    const std::vector<Value> pl = r.Items(0);
    Chk(pl.size() == 2 && pl[0].kind == Kind::Plane && pl[1].kind == Kind::Plane, "a list of two triples gives two planes");
    if (pl.size() == 2 && pl[0].kind == Kind::Plane && pl[1].kind == Kind::Plane) {
      Chk(Near3(pl[0].plane.origin, 0, 0, 0, 1e-12) && Vec3(pl[0].plane.Normal(), 0, 0, 1, 1e-12), "the first plane: origin (0,0,0), normal Z");
      // second: A (0,0,1), B (0,1,1) -> X (0,1,0); C - A = (0,0,1) -> Y (0,0,1); normal X cross Y = (1,0,0)
      Chk(Near3(pl[1].plane.origin, 0, 0, 1, 1e-12) && Vec3(pl[1].plane.x, 0, 1, 0, 1e-12) && Vec3(pl[1].plane.y, 0, 0, 1, 1e-12) && Vec3(pl[1].plane.Normal(), 1, 0, 0, 1e-12), "the second plane: origin (0,0,1), X (0,1,0), Y (0,0,1), normal (1,0,0)");
    }
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-SPLIT-0008 (rest of D8-GH-VECTOR-0004) Unit X, Unit Y, Unit Z: a list of factors.
// Clauses: (1) a list of factors gives a list of vectors, one per factor and in the same order, each the world axis times its factor: Unit X of [1, -2, 0.5, 0] -> (1,0,0), (-2,0,0), (0.5,0,0), (0,0,0); Unit Y -> (0,1,0), (0,-2,0), (0,0.5,0),
// (0,0,0); Unit Z -> (0,0,1), (0,0,-2), (0,0,0.5), (0,0,0); (2) a tree of factors keeps its branches: {0}[2, 3], {1}[-1] gives {0}[(2,0,0), (3,0,0)], {1}[(-1,0,0)] (the same for the Y and Z axes); (3) a factor of 1e300 and of -1e-300 pass
// through without rounding; (4) the same after .dflow save and load; exact (a product with 1 or 0 of a double).
D8_EXTRA_TEST(Sq17FlowUnitAxesTakeAListOfFactors) {
  const char* names[3] = {"Unit X", "Unit Y", "Unit Z"};
  for (int ax = 0; ax < 3; ++ax) {
    Chk(InPalette(names[ax], "Vector", "Vector"), std::string(names[ax]) + " is in the palette under Vector > Vector");
    auto vec = [&](double f) { return Vector3d(ax == 0 ? f : 0, ax == 1 ? f : 0, ax == 2 ? f : 0); };
    {
      Rig r(names[ax]);
      if (!r.node) { Chk(false, std::string(names[ax]) + " can be added to a graph"); return; }
      r.FeedNums(0, {1, -2, 0.5, 0, 1e300, -1e-300});
      const double fs[6] = {1, -2, 0.5, 0, 1e300, -1e-300};
      BothWays(r, std::string(names[ax]) + " of six factors", [&](Rig& x, const std::string& what) {
        const std::vector<Value> v = x.Items(0);
        Chk(v.size() == 6, what + ": six vectors");
        for (size_t i = 0; i < v.size() && i < 6; ++i) {
          const Vector3d w = vec(fs[i]);
          Chk(v[i].kind == Kind::Vector && v[i].point.x == w.x && v[i].point.y == w.y && v[i].point.z == w.z, what + ": vector " + std::to_string(i) + " is the axis times " + Join({fs[i]}));
        }
      });
    }
    {
      Rig r(names[ax]);
      Tree t;
      t.Add(N(2), {0}); t.Add(N(3), {0}); t.Add(N(-1), {1});
      r.Feed(0, t);
      r.Solve();
      const Tree& o = r.Out(0);
      Chk(o.branches.size() == 2 && o.branches[0].path == std::vector<int>({0}) && o.branches[1].path == std::vector<int>({1}) && o.branches[0].items.size() == 2 && o.branches[1].items.size() == 1, std::string(names[ax]) + " of a tree: two branches {0} (2 items) and {1} (1 item)");
      if (o.branches.size() == 2 && o.branches[0].items.size() == 2 && o.branches[1].items.size() == 1) {
        const Vector3d a = vec(2), b = vec(3), c = vec(-1);
        const Value& v0 = o.branches[0].items[0]; const Value& v1 = o.branches[0].items[1]; const Value& v2 = o.branches[1].items[0];
        Chk(Vec3(Vector3d(v0.point.x, v0.point.y, v0.point.z), a.x, a.y, a.z, 0) && Vec3(Vector3d(v1.point.x, v1.point.y, v1.point.z), b.x, b.y, b.z, 0) && Vec3(Vector3d(v2.point.x, v2.point.y, v2.point.z), c.x, c.y, c.z, 0), std::string(names[ax]) + " of a tree: the vectors of {0} are 2 and 3 times the axis, the vector of {1} is -1 times it");
      }
    }
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-REVIT-CENSUS-1555 Line.ByStartPointDirectionLength: a line from a start point, a direction and a length.
// Clauses: (1) ports: Start (point), Direction (vector), Length (number) in; Line (curve) out, Curve > Primitive; defaults start (0,0,0), direction X, length 1; (2) the line runs from Start to Start + unit(Direction) * Length, whatever the
// size of Direction: start (1,2,3), direction (0,0,7), length 2 -> end (1,2,5); direction (3,4,0), length 10 from the origin -> end (6,8,0); direction (1,1,1), length sqrt 3 -> end (1,1,1) + start; (3) a negative length runs against the
// direction: start (0,0,0), direction X, length -4 -> end (-4,0,0); (4) the curve is a straight segment whose length is |Length|: 10 for the 3-4-5 case, 4 for the negative one; (5) a zero direction (no longer than 1e-12) is flagged with no line while one of 2e-12 is a direction, a nan
// length is flagged; (6) a list of lengths [1, 2, 3] gives three lines in order, ending at x = 1, 2, 3; (7) the same after .dflow save and load; within 1e-12.
D8_EXTRA_TEST(Sq17FlowLineSdlRunsFromStartAlongTheUnitDirection) {
  Chk(InPalette("Line SDL", "Curve", "Primitive"), "Line SDL is in the palette under Curve > Primitive");
  Chk(Palette("Line SDL") && PortSignature(Palette("Line SDL")->inputs) == "Start:Point:item, Direction:Vector:item, Length:Number:item" && PortSignature(Palette("Line SDL")->outputs) == "Line:Curve:item", "Line SDL: the ports, in order, with their kinds");
  struct Row { const char* name; double s[3], d[3], len; double e[3]; double want_len; };
  const Row rows[] = {
      {"along Z from (1,2,3)", {1, 2, 3}, {0, 0, 7}, 2, {1, 2, 5}, 2},
      {"3-4-5", {0, 0, 0}, {3, 4, 0}, 10, {6, 8, 0}, 10},
      {"diagonal", {5, -1, 2}, {1, 1, 1}, std::sqrt(3.0), {6, 0, 3}, std::sqrt(3.0)},
      {"negative length", {0, 0, 0}, {1, 0, 0}, -4, {-4, 0, 0}, 4},
      {"tiny direction", {0, 0, 0}, {0, 2e-9, 0}, 5, {0, 5, 0}, 5},
      {"direction of 2e-12", {0, 0, 0}, {2e-12, 0, 0}, 5, {5, 0, 0}, 5},
      {"huge direction", {0, 1, 0}, {-1e200, 0, 0}, 3, {-3, 1, 0}, 3},
  };
  for (const Row& w : rows) {
    Rig r("Line SDL");
    if (!r.node) { Chk(false, "Line SDL can be added to a graph"); return; }
    r.Set(0, P(w.s[0], w.s[1], w.s[2])); r.Set(1, V(w.d[0], w.d[1], w.d[2])); r.Set(2, N(w.len));
    BothWays(r, std::string("Line SDL ") + w.name, [&](Rig& x, const std::string& what) {
      const Value v = x.Item(0);
      Chk(x.node->error.empty() && v.kind == Kind::Curve && v.curve, what + ": a curve comes out");
      if (v.kind != Kind::Curve || !v.curve) return;
      Chk(Near3(StartOf(v), w.s[0], w.s[1], w.s[2], 1e-12), what + ": it starts at Start");
      Chk(Near3(EndOf(v), w.e[0], w.e[1], w.e[2], 1e-12), what + ": it ends at Start + unit(Direction) * Length");
      Chk(Near(v.curve->Length(), w.want_len, 1e-9) && v.curve->IsLinear(1e-12), what + ": a straight segment of length |Length|");
    });
  }
  {
    Rig d("Line SDL");
    d.Solve();
    const Value v = d.Item(0);
    Chk(d.node->error.empty() && v.kind == Kind::Curve && v.curve && Near3(StartOf(v), 0, 0, 0, 1e-12) && Near3(EndOf(v), 1, 0, 0, 1e-12), "the defaults: from (0,0,0) to (1,0,0)");
  }
  {
    Rig r("Line SDL");
    r.Set(0, P(0, 0, 0)); r.Set(1, V(0, 0, 0)); r.Set(2, N(3));
    r.Solve();
    Chk(Flagged(r), "a zero direction is flagged, no line");
    Rig e("Line SDL");
    e.Set(0, P(0, 0, 0)); e.Set(1, V(1e-12, 0, 0)); e.Set(2, N(3));
    e.Solve();
    Chk(Flagged(e), "a direction of length exactly 1e-12 counts as zero: flagged, no line");
    Rig q("Line SDL");
    q.Set(2, N(std::nan("")));
    q.Solve();
    Chk(Flagged(q), "a not-a-number length is flagged, no line");
  }
  {
    Rig r("Line SDL");
    r.Set(0, P(0, 0, 0)); r.Set(1, V(1, 0, 0));
    r.FeedNums(2, {1, 2, 3});
    r.Solve();
    const std::vector<Value> ls = r.Items(0);
    Chk(ls.size() == 3 && ls[0].curve && ls[1].curve && ls[2].curve && Near3(EndOf(ls[0]), 1, 0, 0, 1e-12) && Near3(EndOf(ls[1]), 2, 0, 0, 1e-12) && Near3(EndOf(ls[2]), 3, 0, 0, 1e-12), "lengths [1, 2, 3] give three lines ending at x = 1, 2, 3 in order");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-REVIT-CENSUS-1584 Curve.PointAtSegmentLength: the point at a given arc length along a curve.
// Clauses: (1) ports: Curve, Length (number), Normalized (boolean, default false) in; Point, Tangent, Parameter out; (2) the point lies on the curve at the stated distance measured along it from its start (to 1e-9), and the Parameter output is a parameter inside the curve's domain that evaluates to that point (to 1e-9), 0 distance giving the domain start and the whole length its end:
// polyline (0,0,0) (3,0,0) (3,4,0) of length 7: Length 3 -> (3,0,0); 5 -> (3,2,0); 1 -> (1,0,0); 7 -> (3,4,0); 0 -> (0,0,0); the tangent is the unit direction of the leg: (1,0,0) at 1, (0,1,0) at 5;
// (3) Normalized reads Length as a fraction of the whole length: 3/7 -> (3,0,0), 5/7 -> (3,2,0), 1 -> the end, 0 -> the start; (4) a circle of radius 2 about (1,1,0) (counter-clockwise from (3,1,0)): arc length pi -> a quarter turn
// -> (1,3,0), tangent (-1,0,0); 2 pi -> (-1,1,0); 3 pi -> (1,-1,0); the whole 4 pi -> back at (3,1,0); Normalized 1/8 -> an eighth turn -> (1 + sqrt 2, 1 + sqrt 2, 0); (5) arc length, not the parameter: a cubic whose control points
// (0,0,0) (1,0,0) (5,0,0) (10,0,0) lie on a line is the segment 0 to 10, so Length 4 -> (4,0,0) and Length 7.5 -> (7.5,0,0) although the parameter runs unevenly; (6) a length beyond the curve gives the end point and a negative one the
// start point; (7) a missing curve and a not-a-number length are flagged with no output; (8) the same after .dflow save and load.
D8_EXTRA_TEST(Sq17FlowEvaluateLengthGivesThePointAtAnArcLength) {
  Chk(InPalette("Evaluate Length", "Curve", "Analysis"), "Evaluate Length is in the palette under Curve > Analysis");
  Chk(Palette("Evaluate Length") && PortSignature(Palette("Evaluate Length")->inputs) == "Curve:Curve:item, Length:Number:item, Normalized:Boolean:item" && PortSignature(Palette("Evaluate Length")->outputs) == "Point:Point:item, Tangent:Vector:item, Parameter:Number:item", "Evaluate Length: the ports, in order, with their kinds");
  using dino8::kernel::NurbsCurve;
  const Value poly = Value::Curve(NurbsCurve::FromControlPoints({Point3d(0, 0, 0), Point3d(3, 0, 0), Point3d(3, 4, 0)}, 1));
  ON_Circle circ(ON_Plane(ON_3dPoint(1, 1, 0), ON_3dVector(1, 0, 0), ON_3dVector(0, 1, 0)), 2.0);
  ON_NurbsCurve cn;
  circ.GetNurbForm(cn);
  NurbsCurve ck;
  ck.raw() = cn;
  const Value circle = Value::Curve(ck);
  const Value cubic = Value::Curve(NurbsCurve::FromControlPoints({Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(5, 0, 0), Point3d(10, 0, 0)}, 3));
  struct Row { const char* name; const Value* c; double len; bool norm; double p[3]; bool has_t; double t[3]; };
  const double q = std::sqrt(2.0);
  const Row rows[] = {
      {"polyline 3", &poly, 3, false, {3, 0, 0}, false, {0, 0, 0}},
      {"polyline 5", &poly, 5, false, {3, 2, 0}, true, {0, 1, 0}},
      {"polyline 1", &poly, 1, false, {1, 0, 0}, true, {1, 0, 0}},
      {"polyline whole", &poly, 7, false, {3, 4, 0}, false, {0, 0, 0}},
      {"polyline zero", &poly, 0, false, {0, 0, 0}, false, {0, 0, 0}},
      {"polyline 3/7 normalized", &poly, 3.0 / 7, true, {3, 0, 0}, false, {0, 0, 0}},
      {"polyline 5/7 normalized", &poly, 5.0 / 7, true, {3, 2, 0}, true, {0, 1, 0}},
      {"polyline normalized 1", &poly, 1, true, {3, 4, 0}, false, {0, 0, 0}},
      {"polyline normalized 0", &poly, 0, true, {0, 0, 0}, false, {0, 0, 0}},
      {"polyline beyond", &poly, 100, false, {3, 4, 0}, false, {0, 0, 0}},
      {"polyline negative", &poly, -5, false, {0, 0, 0}, false, {0, 0, 0}},
      {"circle quarter", &circle, kPi, false, {1, 3, 0}, true, {-1, 0, 0}},
      {"circle half", &circle, 2 * kPi, false, {-1, 1, 0}, true, {0, -1, 0}},
      {"circle three quarters", &circle, 3 * kPi, false, {1, -1, 0}, true, {1, 0, 0}},
      {"circle whole", &circle, 4 * kPi, false, {3, 1, 0}, false, {0, 0, 0}},
      {"circle eighth normalized", &circle, 0.125, true, {1 + q, 1 + q, 0}, true, {-1 / q, 1 / q, 0}},
      {"cubic on a line 4", &cubic, 4, false, {4, 0, 0}, true, {1, 0, 0}},
      {"cubic on a line 7.5", &cubic, 7.5, false, {7.5, 0, 0}, true, {1, 0, 0}},
  };
  for (const Row& w : rows) {
    Rig r("Evaluate Length");
    if (!r.node) { Chk(false, "Evaluate Length can be added to a graph"); return; }
    r.Feed(0, L({*w.c}));
    r.Set(1, N(w.len)); r.Set(2, B(w.norm));
    BothWays(r, std::string("Evaluate Length ") + w.name, [&](Rig& x, const std::string& what) {
      Chk(x.node->error.empty() && PointIs(x.Item(0), w.p[0], w.p[1], w.p[2], 1e-9), what + ": the point (" + Join({w.p[0], w.p[1], w.p[2]}) + ")");
      // the parameter is a parameter of the curve that evaluates to that point, inside the curve's domain
      const double par = x.Num(2);
      const dino8::kernel::Interval dm = w.c->curve->Domain();
      Chk(par >= dm.min - 1e-12 && par <= dm.max + 1e-12 && Near3(w.c->curve->PointAt(par), w.p[0], w.p[1], w.p[2], 1e-9), what + ": the parameter lies in the domain and evaluates to the point");
      if (w.len == 0 && !w.norm) Chk(Near(par, dm.min, 1e-12), what + ": a distance of 0 gives the start of the domain");
      if (w.len >= 100 && !w.norm) Chk(Near(par, dm.max, 1e-12), what + ": a distance beyond the curve gives the end of the domain");
      if (w.has_t) { const Value t = x.Item(1); Chk(t.kind == Kind::Vector && Near(t.point.x, w.t[0], 1e-9) && Near(t.point.y, w.t[1], 1e-9) && Near(t.point.z, w.t[2], 1e-9), what + ": the unit tangent"); }
    });
  }
  {
    Rig r("Evaluate Length");
    r.Set(1, N(3));
    r.Solve();
    Chk(Flagged(r) || (!r.node->error.empty() && r.Out(0).ItemCount() == 0), "a missing curve is flagged, no output");
    Rig n("Evaluate Length");
    n.Feed(0, L({poly}));
    n.Set(1, N(std::nan("")));
    n.Solve();
    Chk(Flagged(n), "a not-a-number length is flagged, no output");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-SPLIT-0013 (rest of D8-GH-XFORM-0008) Rotate: geometry other than points.
// Clauses: (1) Rotate turns curves, planes, vectors, meshes and breps (and leaves numbers and text alone) by Angle radians counter-clockwise about the normal of Plane through the plane's origin (to 1e-12 for curves, planes, vectors, breps, 1e-6 for
// the single-precision mesh vertices): curve (1,0,0)-(2,0,0) by pi/2 about Z -> (0,1,0)-(0,2,0); by -pi/2 -> (0,-1,0)-(0,-2,0); by pi -> (-1,0,0)-(-2,0,0); about the plane with origin (1,1,0) by pi/2 -> (2,1,0)-(2,2,0); about the normal (1,0,0) of the plane
// X (0,1,0), Y (0,0,1): the curve (0,1,0)-(0,2,0) by pi/2 -> (0,0,1)-(0,0,2); (2) a plane (origin (1,0,0), X (1,0,0), Y (0,1,0)) by pi/2 about Z through the origin -> origin (0,1,0), X (0,1,0), Y (-1,0,0); (3) a vector turns without being moved: (1,0,0) by pi/2 about the
// plane at origin (5,5,5) -> (0,1,0); (4) a unit cube mesh by pi/2 about Z -> vertex box [-1,0] x [0,1] x [0,1], volume 1, vertex mean (-1/2, 1/2, 1/2); about the plane with origin (1,0,0) -> box [0,1] x [-1,0] x [0,1]; a box brep (0,0,0)-(2,1,1) by pi/2 about Z ->
// bounding box [-1,0] x [0,2] x [0,1]; (5) a number 7.5 and text "hi" come out unchanged; (6) Angle 0 and 2 pi are the identity; (7) the same after .dflow save and load.
D8_EXTRA_TEST(Sq17FlowRotateTurnsCurvesPlanesVectorsMeshesAndBreps) {
  Chk(InPalette("Rotate", "Transform", "Euclidean"), "Rotate is in the palette under Transform > Euclidean");
  Chk(Palette("Rotate") && PortSignature(Palette("Rotate")->inputs) == "Geometry:Any:item, Angle:Number:item, Plane:Plane:item" && PortSignature(Palette("Rotate")->outputs) == "Geometry:Any:item", "Rotate: the ports, in order, with their kinds");
  using dino8::kernel::NurbsCurve;
  const Value seg = Value::Curve(NurbsCurve::FromControlPoints({Point3d(1, 0, 0), Point3d(2, 0, 0)}, 1));
  const Value segy = Value::Curve(NurbsCurve::FromControlPoints({Point3d(0, 1, 0), Point3d(0, 2, 0)}, 1));
  const Plane xy = PlaneOf(0, 0, 0, Vector3d(1, 0, 0), Vector3d(0, 1, 0));
  struct CRow { const char* name; const Value* g; double ang; Plane pl; double s[3], e[3]; };
  const CRow crows[] = {
      {"quarter turn about Z", &seg, kPi / 2, xy, {0, 1, 0}, {0, 2, 0}},
      {"minus a quarter turn", &seg, -kPi / 2, xy, {0, -1, 0}, {0, -2, 0}},
      {"half turn", &seg, kPi, xy, {-1, 0, 0}, {-2, 0, 0}},
      {"about the plane at (1,1,0)", &seg, kPi / 2, PlaneOf(1, 1, 0, Vector3d(1, 0, 0), Vector3d(0, 1, 0)), {2, 1, 0}, {2, 2, 0}},
      {"about the X axis plane", &segy, kPi / 2, PlaneOf(0, 0, 0, Vector3d(0, 1, 0), Vector3d(0, 0, 1)), {0, 0, 1}, {0, 0, 2}},
      {"angle zero", &seg, 0, xy, {1, 0, 0}, {2, 0, 0}},
      {"full turn", &seg, 2 * kPi, xy, {1, 0, 0}, {2, 0, 0}},
  };
  for (const CRow& w : crows) {
    Rig r("Rotate");
    if (!r.node) { Chk(false, "Rotate can be added to a graph"); return; }
    r.Feed(0, L({*w.g})); r.Set(1, N(w.ang)); r.Set(2, Value::PlaneV(w.pl));
    BothWays(r, std::string("Rotate a curve ") + w.name, [&](Rig& x, const std::string& what) {
      const Value v = x.Item(0);
      Chk(x.node->error.empty() && v.kind == Kind::Curve && v.curve && Near3(StartOf(v), w.s[0], w.s[1], w.s[2], 1e-12) && Near3(EndOf(v), w.e[0], w.e[1], w.e[2], 1e-12), what + ": the curve ends are (" + Join({w.s[0], w.s[1], w.s[2]}) + ") and (" + Join({w.e[0], w.e[1], w.e[2]}) + ")");
    });
  }
  {
    Rig r("Rotate");
    r.Feed(0, L({Value::PlaneV(PlaneOf(1, 0, 0, Vector3d(1, 0, 0), Vector3d(0, 1, 0)))})); r.Set(1, N(kPi / 2)); r.Set(2, Value::PlaneV(xy));
    BothWays(r, "Rotate a plane", [&](Rig& x, const std::string& what) {
      const Value v = x.Item(0);
      Chk(v.kind == Kind::Plane && Near3(v.plane.origin, 0, 1, 0, 1e-12) && Vec3(v.plane.x, 0, 1, 0, 1e-12) && Vec3(v.plane.y, -1, 0, 0, 1e-12), what + ": origin (0,1,0), X (0,1,0), Y (-1,0,0)");
    });
    Rig w("Rotate");
    w.Feed(0, L({V(1, 0, 0)})); w.Set(1, N(kPi / 2)); w.Set(2, Value::PlaneV(PlaneOf(5, 5, 5, Vector3d(1, 0, 0), Vector3d(0, 1, 0))));
    BothWays(w, "Rotate a vector", [&](Rig& x, const std::string& what) {
      const Value v = x.Item(0);
      Chk(v.kind == Kind::Vector && Near(v.point.x, 0, 1e-12) && Near(v.point.y, 1, 1e-12) && Near(v.point.z, 0, 1e-12), what + ": (1,0,0) becomes (0,1,0) and is not moved by the plane origin");
    });
  }
  {
    Rig r("Rotate");
    r.Feed(0, L({Value::MeshV(UnitCubeMesh())})); r.Set(1, N(kPi / 2)); r.Set(2, Value::PlaneV(xy));
    BothWays(r, "Rotate a unit cube mesh about Z", [&](Rig& x, const std::string& what) {
      const Value v = x.Item(0);
      Chk(v.kind == Kind::Mesh && v.mesh, what + ": a mesh comes out");
      if (v.kind != Kind::Mesh || !v.mesh) return;
      Chk(BoxIs(VertexBox(*v.mesh), -1, 0, 0, 0, 1, 1, 1e-6), what + ": vertex box [-1,0] x [0,1] x [0,1]");
      Chk(Near(v.mesh->Volume(), 1, 1e-6), what + ": volume 1");
      double mx = 0, my = 0, mz = 0;
      const ON_Mesh& m = v.mesh->raw();
      for (int i = 0; i < m.VertexCount(); ++i) { mx += m.m_V[i].x; my += m.m_V[i].y; mz += m.m_V[i].z; }
      const double nv = m.VertexCount();
      Chk(nv == 8 && Near(mx / nv, -0.5, 1e-6) && Near(my / nv, 0.5, 1e-6) && Near(mz / nv, 0.5, 1e-6), what + ": eight vertices with mean (-1/2, 1/2, 1/2)");
    });
    Rig a("Rotate");
    a.Feed(0, L({Value::MeshV(UnitCubeMesh())})); a.Set(1, N(kPi / 2)); a.Set(2, Value::PlaneV(PlaneOf(1, 0, 0, Vector3d(1, 0, 0), Vector3d(0, 1, 0))));
    a.Solve();
    // about (1,0,0): (x,y) -> (1 - y, x - 1): x in [0,1] -> y' in [-1,0]; y in [0,1] -> x' in [0,1]
    Chk(a.Item(0).mesh && BoxIs(VertexBox(*a.Item(0).mesh), 0, -1, 0, 1, 0, 1, 1e-6), "Rotate the cube about the plane at (1,0,0): vertex box [0,1] x [-1,0] x [0,1]");
  }
  {
    Rig r("Rotate");
    r.Feed(0, L({Value::BrepV(dino8::kernel::Brep::Box(0, 0, 0, 2, 1, 1))})); r.Set(1, N(kPi / 2)); r.Set(2, Value::PlaneV(xy));
    BothWays(r, "Rotate a box brep about Z", [&](Rig& x, const std::string& what) {
      const Value v = x.Item(0);
      Chk(v.kind == Kind::Brep && v.brep, what + ": a brep comes out");
      if (v.kind != Kind::Brep || !v.brep) return;
      const dino8::kernel::BoundingBox bb = v.brep->GetTightBoundingBox();
      Chk(Near(bb.min.x, -1, 1e-9) && Near(bb.max.x, 0, 1e-9) && Near(bb.min.y, 0, 1e-9) && Near(bb.max.y, 2, 1e-9) && Near(bb.min.z, 0, 1e-9) && Near(bb.max.z, 1, 1e-9), what + ": bounding box [-1,0] x [0,2] x [0,1]");
    });
  }
  {
    Rig r("Rotate");
    r.Feed(0, L({N(7.5), T("hi")})); r.Set(1, N(kPi / 2)); r.Set(2, Value::PlaneV(xy));
    r.Solve();
    const std::vector<Value> v = r.Items(0);
    Chk(v.size() == 2 && v[0].kind == Kind::Number && v[0].num == 7.5 && v[1].kind == Kind::Text && v[1].text == "hi", "a number and text pass through unchanged");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-SPLIT-0017 (rest of D8-GH-XFORM-0017) Polar Array: geometry other than points, and a partial arc.
// Clauses: (1) the Count copies of any geometry (a curve, a mesh, a plane) are the original turned by Angle * i / Count radians (i = 0 .. Count - 1) counter-clockwise about the normal of Plane through its origin: the default Angle 2 pi is a full circle, a
// smaller Angle is a partial arc whose spacing is Angle / Count (a choice of this program: the last copy stops one step short of the end of the arc); (2) a curve (1,0,0)-(2,0,0), Count 4, Angle pi: copies at 0, 45, 90, 135 degrees: the far ends
// (2,0,0), (sqrt 2, sqrt 2, 0), (0,2,0), (-sqrt 2, sqrt 2, 0); with Angle pi/2 and Count 3: 0, 30, 60 degrees; Angle -pi, Count 2: 0 and -90 degrees; about the plane at (1,1,0) the curve (2,1,0)-(3,1,0), Count 2, full circle: the second copy (half a turn)
// is (0,1,0)-(-1,1,0); (3) a unit cube mesh, Count 3, full circle: copy 1 (120 degrees) has vertex box x in [-(1/2 + sqrt3/2), 0], y in [-1/2, sqrt3/2], copy 2 (240 degrees) x in [-1/2, sqrt3/2], y in [-(1/2 + sqrt3/2), 0]; each copy has volume 1; (3b) about a plane that is not the XY plane (X (0,1,0), Y (0,0,1), normal (1,0,0)) the curve (0,1,0)-(0,2,0) in four copies over a full circle ends at (0,2,0), (0,0,2), (0,-2,0), (0,0,-2); (4) a plane copy: origin (1,0,0), X (1,0,0), Count 4, Angle 2 pi:
// the origins (1,0,0), (0,1,0), (-1,0,0), (0,-1,0) and the X axes (1,0,0), (0,1,0), (-1,0,0), (0,-1,0); (5) a Count of 1, and a Count below 1 (0, -3), gives the original alone; (6) the same after .dflow save and load; within 1e-12 (1e-6 for mesh vertices).
D8_EXTRA_TEST(Sq17FlowPolarArrayCopiesAnyGeometryOverAPartialArc) {
  Chk(InPalette("Polar Array", "Transform", "Array"), "Polar Array is in the palette under Transform > Array");
  Chk(Palette("Polar Array") && PortSignature(Palette("Polar Array")->inputs) == "Geometry:Any:item, Plane:Plane:item, Count:Integer:item, Angle:Number:item" && PortSignature(Palette("Polar Array")->outputs) == "Geometry:Any:item", "Polar Array: the ports, in order, with their kinds");
  using dino8::kernel::NurbsCurve;
  const Value seg = Value::Curve(NurbsCurve::FromControlPoints({Point3d(1, 0, 0), Point3d(2, 0, 0)}, 1));
  const Plane xy = PlaneOf(0, 0, 0, Vector3d(1, 0, 0), Vector3d(0, 1, 0));
  const double q = std::sqrt(2.0), h3 = std::sqrt(3.0) / 2;
  struct Row { const char* name; Plane pl; int count; double ang; std::vector<std::vector<double>> ends; };
  const Row rows[] = {
      {"four copies over pi", xy, 4, kPi, {{2, 0, 0}, {q, q, 0}, {0, 2, 0}, {-q, q, 0}}},
      {"three copies over pi/2", xy, 3, kPi / 2, {{2, 0, 0}, {2 * h3, 1, 0}, {1, 2 * h3, 0}}},
      {"two copies over minus pi", xy, 2, -kPi, {{2, 0, 0}, {0, -2, 0}}},
      {"one copy", xy, 1, kPi, {{2, 0, 0}}},
      {"full circle default of four", xy, 4, 2 * kPi, {{2, 0, 0}, {0, 2, 0}, {-2, 0, 0}, {0, -2, 0}}},
  };
  for (const Row& w : rows) {
    Rig r("Polar Array");
    if (!r.node) { Chk(false, "Polar Array can be added to a graph"); return; }
    r.Feed(0, L({seg})); r.Set(1, Value::PlaneV(w.pl)); r.Set(2, I(w.count)); r.Set(3, N(w.ang));
    BothWays(r, std::string("Polar Array of a curve: ") + w.name, [&](Rig& x, const std::string& what) {
      const std::vector<Value> v = x.Items(0);
      Chk(v.size() == w.ends.size(), what + ": " + std::to_string(w.ends.size()) + " copies (got " + std::to_string(v.size()) + ")");
      for (size_t i = 0; i < v.size() && i < w.ends.size(); ++i)
        Chk(v[i].kind == Kind::Curve && v[i].curve && Near3(EndOf(v[i]), w.ends[i][0], w.ends[i][1], w.ends[i][2], 1e-12), what + ": copy " + std::to_string(i) + " ends at (" + Join(w.ends[i]) + ")");
    });
  }
  {
    Rig r("Polar Array");
    r.Feed(0, L({Value::Curve(NurbsCurve::FromControlPoints({Point3d(2, 1, 0), Point3d(3, 1, 0)}, 1))})); r.Set(1, Value::PlaneV(PlaneOf(1, 1, 0, Vector3d(1, 0, 0), Vector3d(0, 1, 0)))); r.Set(2, I(2)); r.Set(3, N(2 * kPi));
    r.Solve();
    const std::vector<Value> v = r.Items(0);
    // about (1,1,0): copy 1 is turned half a turn: (2,1,0)-(3,1,0) -> (0,1,0)-(-1,1,0)
    Chk(v.size() == 2 && v[1].curve && Near3(StartOf(v[1]), 0, 1, 0, 1e-12) && Near3(EndOf(v[1]), -1, 1, 0, 1e-12) && Near3(EndOf(v[0]), 3, 1, 0, 1e-12), "about the plane at (1,1,0), two copies: the second is turned half a turn, (0,1,0)-(-1,1,0)");
  }
  {
    // a Count below 1 is read as 1: the original alone
    for (int cnt : {0, -3}) {
      Rig r("Polar Array");
      r.Feed(0, L({seg})); r.Set(1, Value::PlaneV(xy)); r.Set(2, I(cnt)); r.Set(3, N(kPi));
      r.Solve();
      const std::vector<Value> v = r.Items(0);
      Chk(v.size() == 1 && v[0].curve && Near3(StartOf(v[0]), 1, 0, 0, 1e-12) && Near3(EndOf(v[0]), 2, 0, 0, 1e-12), "a Count of " + std::to_string(cnt) + " gives the original curve alone");
    }
  }
  {
    // about the normal of a plane that is not the XY plane: X (0,1,0), Y (0,0,1) has the normal (1,0,0); the curve (0,1,0)-(0,2,0) in four copies over a full circle turns about +X: y to z
    Rig r("Polar Array");
    r.Feed(0, L({Value::Curve(NurbsCurve::FromControlPoints({Point3d(0, 1, 0), Point3d(0, 2, 0)}, 1))})); r.Set(1, Value::PlaneV(PlaneOf(0, 0, 0, Vector3d(0, 1, 0), Vector3d(0, 0, 1)))); r.Set(2, I(4)); r.Set(3, N(2 * kPi));
    BothWays(r, "Polar Array about the X axis", [&](Rig& x, const std::string& what) {
      const std::vector<Value> v = x.Items(0);
      const double we[4][3] = {{0, 2, 0}, {0, 0, 2}, {0, -2, 0}, {0, 0, -2}};
      Chk(v.size() == 4, what + ": four copies");
      for (size_t i = 0; i < v.size() && i < 4; ++i)
        Chk(v[i].kind == Kind::Curve && v[i].curve && Near3(EndOf(v[i]), we[i][0], we[i][1], we[i][2], 1e-12), what + ": copy " + std::to_string(i) + " ends at (" + Join({we[i][0], we[i][1], we[i][2]}) + ")");
    });
  }
  {
    Rig r("Polar Array");
    r.Feed(0, L({Value::MeshV(UnitCubeMesh())})); r.Set(1, Value::PlaneV(xy)); r.Set(2, I(3)); r.Set(3, N(2 * kPi));
    BothWays(r, "Polar Array of a unit cube, 3 copies, full circle", [&](Rig& x, const std::string& what) {
      const std::vector<Value> v = x.Items(0);
      Chk(v.size() == 3, what + ": three copies");
      if (v.size() != 3 || !v[0].mesh || !v[1].mesh || !v[2].mesh) return;
      // corners (0,0),(1,0),(1,1),(0,1) turned by t: x' = x cos t - y sin t, y' = x sin t + y cos t
      // t = 120 deg (cos -1/2, sin sqrt3/2): x' in {0, -1/2, -1/2 - sqrt3/2, -sqrt3/2} -> [-1/2 - sqrt3/2, 0]; y' in {0, sqrt3/2, sqrt3/2 - 1/2, -1/2} -> [-1/2, sqrt3/2]
      // t = 240 deg (cos -1/2, sin -sqrt3/2): x' in {0, -1/2, -1/2 + sqrt3/2, sqrt3/2} -> [-1/2, sqrt3/2]; y' in {0, -sqrt3/2, -sqrt3/2 - 1/2, -1/2} -> [-1/2 - sqrt3/2, 0]
      Chk(BoxIs(VertexBox(*v[0].mesh), 0, 0, 0, 1, 1, 1, 1e-6), what + ": copy 0 is the cube itself");
      Chk(BoxIs(VertexBox(*v[1].mesh), -0.5 - h3, -0.5, 0, 0, h3, 1, 1e-6), what + ": copy 1 (120 degrees) has box [-1/2 - sqrt3/2, 0] x [-1/2, sqrt3/2] x [0,1]");
      Chk(BoxIs(VertexBox(*v[2].mesh), -0.5, -0.5 - h3, 0, h3, 0, 1, 1e-6), what + ": copy 2 (240 degrees) has box [-1/2, sqrt3/2] x [-1/2 - sqrt3/2, 0] x [0,1]");
      Chk(Near(v[1].mesh->Volume(), 1, 1e-6) && Near(v[2].mesh->Volume(), 1, 1e-6), what + ": every copy has volume 1");
    });
  }
  {
    Rig r("Polar Array");
    r.Feed(0, L({Value::PlaneV(PlaneOf(1, 0, 0, Vector3d(1, 0, 0), Vector3d(0, 1, 0)))})); r.Set(1, Value::PlaneV(xy)); r.Set(2, I(4)); r.Set(3, N(2 * kPi));
    r.Solve();
    const std::vector<Value> v = r.Items(0);
    const double wo[4][2] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};
    bool ok = v.size() == 4;
    for (size_t i = 0; ok && i < 4; ++i) ok = v[i].kind == Kind::Plane && Near3(v[i].plane.origin, wo[i][0], wo[i][1], 0, 1e-12) && Vec3(v[i].plane.x, wo[i][0], wo[i][1], 0, 1e-12);
    Chk(ok, "four copies of the plane at (1,0,0) over a full circle: origins and X axes (1,0,0), (0,1,0), (-1,0,0), (0,-1,0)");
  }
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
