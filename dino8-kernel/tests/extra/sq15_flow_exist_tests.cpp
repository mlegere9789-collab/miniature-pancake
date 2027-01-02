// Squad "flow", wave 15: components that already existed and had no test of their own for these rows: Plane Offset, the plain Angle between two vectors,
// the parameter output of Evaluate Length, the normal output of Evaluate Surface and the centred Rectangle. Each test builds a real Flow graph, solves it
// headlessly, saves it to .dflow text and reloads it where the inputs persist. Expected values are closed forms derived in the comment above each test.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <cmath>
#include <string>
#include <vector>

#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;
const double kPi15e = 3.14159265358979323846;

Value Pl15(double ox, double oy, double oz, Vector3d x, Vector3d y) {
  Plane p;
  p.origin = Point3d(ox, oy, oz);
  p.x = x;
  p.y = y;
  return Value::PlaneV(p);
}
bool Flagged15e(Rig& r) { return !r.node->error.empty() && r.Out(0).ItemCount() == 0; }
}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// D8-REVIT-CENSUS-1688 Plane.Offset: a plane moved along its own normal.
// Clauses: (1) the origin moves by Distance along the UNIT normal (cross product of the axes, normalized): world XY at (1,2,3) by 5 -> (1,2,8); by -5 -> (1,2,-2); by 0 -> unchanged; the default is the world XY plane moved by 1 -> (0,0,1);
// (2) the axes do not change (not even their lengths); (3) the length of the axes does not scale the move: X (3,0,0), Y (0,5,0) by 2 -> origin (0,0,2); (4) a plane whose axes are X and -Y has normal -Z: by 3 -> z = -3;
// (5) a tilted plane X (1,0,0), Y (0,s,s), s = 1/sqrt 2, has normal (0,-s,s): by 2 from (1,1,1) -> (1, 1 - 2s, 1 + 2s); (6) a plane with parallel axes has no normal: flagged, no output, and so is one whose axes have a cross product of 1e-12 or less (2e-12 still works);
// (7) a list of distances gives a list of planes in order; (8) .dflow save. Tolerance 1e-12.
D8_EXTRA_TEST(Sq15FlowPlaneOffsetMovesAlongTheUnitNormal) {
  Chk(InPalette("Plane Offset", "Vector", "Plane"), "Plane Offset is in the palette under Vector > Plane");
  Chk(Palette("Plane Offset")->description.size() > 60, "Plane Offset carries a description in the palette");
  const double s = 1.0 / std::sqrt(2.0);
  struct Row { const char* name; Value plane; double dist; double ex, ey, ez; };
  const Row rows[] = {
      {"up by 5", Pl15(1, 2, 3, Vector3d(1, 0, 0), Vector3d(0, 1, 0)), 5, 1, 2, 8},
      {"down by 5", Pl15(1, 2, 3, Vector3d(1, 0, 0), Vector3d(0, 1, 0)), -5, 1, 2, -2},
      {"by zero", Pl15(1, 2, 3, Vector3d(1, 0, 0), Vector3d(0, 1, 0)), 0, 1, 2, 3},
      {"long axes", Pl15(0, 0, 0, Vector3d(3, 0, 0), Vector3d(0, 5, 0)), 2, 0, 0, 2},
      {"tiny axes", Pl15(0, 0, 0, Vector3d(1e-3, 0, 0), Vector3d(0, 2e-3, 0)), 2, 0, 0, 2},
      {"flipped normal", Pl15(0, 0, 0, Vector3d(1, 0, 0), Vector3d(0, -1, 0)), 3, 0, 0, -3},
      {"tilted", Pl15(1, 1, 1, Vector3d(1, 0, 0), Vector3d(0, s, s)), 2, 1, 1 - 2 * s, 1 + 2 * s},
      {"normal along x", Pl15(0, 0, 0, Vector3d(0, 1, 0), Vector3d(0, 0, 1)), 4, 4, 0, 0},
      {"normal along y", Pl15(5, 5, 5, Vector3d(0, 0, 1), Vector3d(1, 0, 0)), -1.5, 5, 3.5, 5},
      {"oblique axes", Pl15(0, 0, 0, Vector3d(1, 0, 0), Vector3d(1, 1, 0)), 7, 0, 0, 7},
  };
  for (const Row& w : rows) {
    Rig r("Plane Offset");
    if (!r.node) { Chk(false, "Plane Offset can be added to a graph"); return; }
    r.Set(0, w.plane);
    r.Set(1, N(w.dist));
    BothWays(r, std::string("Plane Offset ") + w.name, [&](Rig& x, const std::string& what) {
      const Value v = x.Item(0);
      Chk(v.kind == Kind::Plane, what + ": the output is a plane");
      Chk(Near(v.plane.origin.x, w.ex, 1e-12) && Near(v.plane.origin.y, w.ey, 1e-12) && Near(v.plane.origin.z, w.ez, 1e-12),
          what + ": origin (" + std::to_string(w.ex) + ", " + std::to_string(w.ey) + ", " + std::to_string(w.ez) + ") (got " + std::to_string(v.plane.origin.x) + ", " + std::to_string(v.plane.origin.y) + ", " + std::to_string(v.plane.origin.z) + ")");
      const Plane& p0 = w.plane.plane;
      Chk(Near(v.plane.x.x, p0.x.x, 1e-15) && Near(v.plane.x.y, p0.x.y, 1e-15) && Near(v.plane.x.z, p0.x.z, 1e-15) && Near(v.plane.y.x, p0.y.x, 1e-15) && Near(v.plane.y.y, p0.y.y, 1e-15) && Near(v.plane.y.z, p0.y.z, 1e-15),
          what + ": the axes are unchanged");
    });
  }
  {
    Rig r("Plane Offset");
    r.Solve();
    const Value v = r.Item(0);
    Chk(v.kind == Kind::Plane && Near(v.plane.origin.x, 0, 1e-12) && Near(v.plane.origin.y, 0, 1e-12) && Near(v.plane.origin.z, 1, 1e-12), "nothing typed: the world XY plane moved by 1 is at (0,0,1)");
  }
  {
    // the normal is too short to have a direction when the cross product of the axes is no longer than 1e-12
    Rig edge("Plane Offset");
    edge.Set(0, Pl15(0, 0, 0, Vector3d(1e-12, 0, 0), Vector3d(0, 1, 0)));
    edge.Solve();
    Chk(Flagged15e(edge), "axes whose cross product is exactly 1e-12 long have no normal: flagged, no plane");
    Rig above("Plane Offset");
    above.Set(0, Pl15(0, 0, 0, Vector3d(2e-12, 0, 0), Vector3d(0, 1, 0)));
    above.Solve();
    Chk(above.node->error.empty() && above.Item(0).kind == Kind::Plane && Near(above.Item(0).plane.origin.z, 1, 1e-12), "axes whose cross product is 2e-12 long still have a normal: the origin moves by 1 along +z");
  }
  {
    Rig r("Plane Offset");
    r.Set(0, Pl15(0, 0, 0, Vector3d(1, 0, 0), Vector3d(2, 0, 0)));
    r.Solve();
    Chk(Flagged15e(r), "a plane with parallel axes is flagged, no plane");
    Rig z("Plane Offset");
    z.Set(0, Pl15(0, 0, 0, Vector3d(0, 0, 0), Vector3d(0, 1, 0)));
    z.Solve();
    Chk(Flagged15e(z), "a plane with a zero axis is flagged, no plane");
  }
  {
    Rig r("Plane Offset");
    r.Set(0, Pl15(1, 2, 3, Vector3d(1, 0, 0), Vector3d(0, 1, 0)));
    r.FeedNums(1, {0, 1, 2.5, -4});
    r.Solve();
    const std::vector<Value> out = r.Items(0);
    const double want[4] = {3, 4, 5.5, -1};
    bool ok = out.size() == 4;
    for (size_t i = 0; ok && i < 4; ++i) ok = out[i].kind == Kind::Plane && Near(out[i].plane.origin.z, want[i], 1e-12) && Near(out[i].plane.origin.x, 1, 1e-12);
    Chk(ok, "a list of distances 0, 1, 2.5, -4 gives planes at z = 3, 4, 5.5, -1 in order");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-REVIT-CENSUS-1677 Vector.AngleWithVector: the angle between two vectors (the Angle component without its optional plane).
// Clauses: (1) the angle is in [0, pi]: (1,0,0),(1,0,0) -> 0; (1,0,0),(0,1,0) -> pi/2; (1,0,0),(-1,0,0) -> pi; (1,0,0),(1,1,0) -> pi/4; (1,0,0),(-1,1,0) -> 3 pi/4; (1,0,0),(1,sqrt 3,0) -> pi/3; (1,0,0),(-1,sqrt 3,0) -> 2 pi/3;
// (2) the lengths do not matter: (1000,0,0),(0,1e-6,0) -> pi/2 and (5,0,0),(2,2,0) -> pi/4; (3) the order does not matter (the angle is unsigned) and a mirror image gives the same angle; (4) in 3D: (1,2,2),(2,1,2) has cosine 8/9 (dot 8 over 3 x 3);
// (1,1,1),(1,1,-1) has cosine 1/3; (0,0,1),(0,1,1) -> pi/4; (5) Reflex is 2 pi - Angle; (6) nearly parallel vectors keep their precision: (1,0,0),(1,1e-8,0) -> 1e-8 within 1e-15, and nearly opposite ones pi - 1e-8;
// (7) a vector no longer than 1e-12 has no direction (flagged, no output), one of 2e-12 does (angle pi/2 to (0,1,0)); (8) a list of vectors gives a list of angles in order; (9) .dflow save. Tolerance 1e-12.
D8_EXTRA_TEST(Sq15FlowAngleBetweenTwoVectorsIsUnsigned) {
  Chk(InPalette("Angle", "Vector", "Vector"), "Angle is in the palette under Vector > Vector");
  struct Row { const char* name; Vector3d a, b; double want; };
  const double r3 = std::sqrt(3.0);
  const Row rows[] = {
      {"same direction", Vector3d(1, 0, 0), Vector3d(1, 0, 0), 0},
      {"perpendicular", Vector3d(1, 0, 0), Vector3d(0, 1, 0), kPi15e / 2},
      {"opposite", Vector3d(1, 0, 0), Vector3d(-1, 0, 0), kPi15e},
      {"45 degrees", Vector3d(1, 0, 0), Vector3d(1, 1, 0), kPi15e / 4},
      {"135 degrees", Vector3d(1, 0, 0), Vector3d(-1, 1, 0), 3 * kPi15e / 4},
      {"60 degrees", Vector3d(1, 0, 0), Vector3d(1, r3, 0), kPi15e / 3},
      {"120 degrees", Vector3d(1, 0, 0), Vector3d(-1, r3, 0), 2 * kPi15e / 3},
      {"huge and tiny", Vector3d(1000, 0, 0), Vector3d(0, 1e-6, 0), kPi15e / 2},
      {"long and short at 45", Vector3d(5, 0, 0), Vector3d(2, 2, 0), kPi15e / 4},
      {"swapped order", Vector3d(1, 1, 0), Vector3d(1, 0, 0), kPi15e / 4},
      {"mirror image", Vector3d(1, -1, 0), Vector3d(1, 0, 0), kPi15e / 4},
      {"3D 8/9", Vector3d(1, 2, 2), Vector3d(2, 1, 2), std::acos(8.0 / 9.0)},
      {"3D 1/3", Vector3d(1, 1, 1), Vector3d(1, 1, -1), std::acos(1.0 / 3.0)},
      {"3D 45", Vector3d(0, 0, 1), Vector3d(0, 1, 1), kPi15e / 4},
      {"nearly parallel", Vector3d(1, 0, 0), Vector3d(1, 1e-8, 0), 1e-8},
      {"nearly opposite", Vector3d(1, 0, 0), Vector3d(-1, 1e-8, 0), kPi15e - 1e-8},
      {"just above the limit", Vector3d(2e-12, 0, 0), Vector3d(0, 1, 0), kPi15e / 2},
  };
  for (const Row& w : rows) {
    Rig r("Angle");
    if (!r.node) { Chk(false, "Angle can be added to a graph"); return; }
    r.Set(0, Value::Vector(w.a));
    r.Set(1, Value::Vector(w.b));
    BothWays(r, std::string("Angle ") + w.name, [&](Rig& x, const std::string& what) {
      const double tol = (w.want < 1e-6 || kPi15e - w.want < 1e-6) ? 4e-15 : 1e-12;
      Chk(x.node->error.empty() && Near(x.Num(0), w.want, tol), what + ": angle " + std::to_string(w.want) + " (got " + std::to_string(x.Num(0)) + ")");
      Chk(Near(x.Num(1), 2 * kPi15e - w.want, tol), what + ": Reflex is 2 pi minus the angle");
    });
  }
  {
    const Vector3d zeros[2] = {Vector3d(0, 0, 0), Vector3d(1e-12, 0, 0)};
    for (const Vector3d& z : zeros) {
      Rig a("Angle");
      a.Set(0, Value::Vector(z)); a.Set(1, Value::Vector(Vector3d(0, 1, 0)));
      a.Solve();
      Chk(Flagged15e(a), "a first vector no longer than 1e-12 has no direction: flagged, no angle");
      Rig b("Angle");
      b.Set(0, Value::Vector(Vector3d(0, 1, 0))); b.Set(1, Value::Vector(z));
      b.Solve();
      Chk(Flagged15e(b), "a second vector no longer than 1e-12 has no direction: flagged, no angle");
    }
  }
  {
    Rig r("Angle");
    r.Set(0, Value::Vector(Vector3d(1, 0, 0)));
    r.FeedList(1, {V(1, 0, 0), V(0, 1, 0), V(-1, 0, 0), V(1, 1, 0)});
    r.Solve();
    Chk(SameNums(r.Numbers(0), {0, kPi15e / 2, kPi15e, kPi15e / 4}, 1e-12), "a list of four vectors against X gives 0, pi/2, pi, pi/4 in order");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-REVIT-CENSUS-1613 Curve.ParameterAtSegmentLength: the curve parameter at a given arc length from the start (Evaluate Length, Parameter output).
// Clauses: (1) on a straight line of length 5 whose domain is 10..20 the parameter at length 2 is 14 (10 + 2/5 x 10), at 0 it is 10, at 5 it is 20; (2) on the three-segment polyline of lengths 3, 4, 12 on knots 0..3 the parameter at length 5 is 1 + 2/4 = 1.5,
// at 3 it is 1, at 7 it is 2, at 13 it is 2 + 6/12 = 2.5; (3) on the parabola x = t, y = t^2 (t in 0..1) the parameter t satisfies F(t) = L for F(t) = t sqrt(1+4t^2)/2 + asinh(2t)/4 (checked forward, within 1e-9) for L = 0.3, 0.7, 1.1;
// (4) on the radius 2 quarter circle (symmetric) the length pi/2 is 45 degrees so the parameter is 1/2, and the whole length pi gives 1; (5) Normalized reads Length as a fraction of the total: 0.5 on the polyline (total 19) is length 9.5 -> parameter 2 + 2.5/12;
// (6) a Length beyond the end gives the end parameter and a negative Length the start; (7) the Point output is the point at that parameter (line: (3,4,0) x 2/5); (8) the tangent output is the unit tangent at that point: line (0.6,0.8,0), polyline segments (1,0,0), (0,1,0), (0,0,1), the parabola (1,2t)/sqrt(1+4t^2), the 45 degree point of the quarter circle (-s,s,0); (9) a curve no longer than 1e-12 gives its start parameter, one of 1e-10 still divides by length (0.25 of its length is parameter 0.25); (10) tolerance 1e-9.
D8_EXTRA_TEST(Sq15FlowEvaluateLengthGivesTheParameterAtArcLength) {
  using dino8::kernel::NurbsCurve;
  Chk(InPalette("Evaluate Length", "Curve", "Analysis"), "Evaluate Length is in the palette under Curve > Analysis");
  auto line = [](double lo, double hi) {
    ON_NurbsCurve nc(3, false, 2, 2);
    nc.SetCV(0, ON_3dPoint(0, 0, 0)); nc.SetCV(1, ON_3dPoint(3, 4, 0));
    nc.SetKnot(0, lo); nc.SetKnot(1, hi);
    NurbsCurve c; c.raw() = nc; return Value::Curve(c);
  };
  auto poly = []() {
    ON_NurbsCurve nc(3, false, 2, 4);
    nc.SetCV(0, ON_3dPoint(0, 0, 0)); nc.SetCV(1, ON_3dPoint(3, 0, 0)); nc.SetCV(2, ON_3dPoint(3, 4, 0)); nc.SetCV(3, ON_3dPoint(3, 4, 12));
    nc.SetKnot(0, 0.0); nc.SetKnot(1, 1.0); nc.SetKnot(2, 2.0); nc.SetKnot(3, 3.0);
    NurbsCurve c; c.raw() = nc; return Value::Curve(c);
  };
  auto parabola = []() {
    ON_NurbsCurve nc(3, false, 3, 3);
    nc.SetCV(0, ON_3dPoint(0, 0, 0)); nc.SetCV(1, ON_3dPoint(0.5, 0, 0)); nc.SetCV(2, ON_3dPoint(1, 1, 0));
    nc.SetKnot(0, 0.0); nc.SetKnot(1, 0.0); nc.SetKnot(2, 1.0); nc.SetKnot(3, 1.0);
    NurbsCurve c; c.raw() = nc; return Value::Curve(c);
  };
  auto quarter = []() {
    ON_NurbsCurve nc(3, true, 3, 3);
    const double w = std::sqrt(2.0) / 2;
    nc.SetCV(0, ON_4dPoint(2, 0, 0, 1)); nc.SetCV(1, ON_4dPoint(2 * w, 2 * w, 0, w)); nc.SetCV(2, ON_4dPoint(0, 2, 0, 1));
    nc.SetKnot(0, 0.0); nc.SetKnot(1, 0.0); nc.SetKnot(2, 1.0); nc.SetKnot(3, 1.0);
    NurbsCurve c; c.raw() = nc; return Value::Curve(c);
  };
  auto F = [](double t) { return t * std::sqrt(1 + 4 * t * t) / 2 + std::asinh(2 * t) / 4; };
  struct Row { const char* name; Value curve; double len; bool norm; double want_t; };
  const std::vector<Row> rows = {
      {"line at 2", line(10, 20), 2, false, 14},
      {"line at 0", line(10, 20), 0, false, 10},
      {"line at the end", line(10, 20), 5, false, 20},
      {"polyline at 5", poly(), 5, false, 1.5},
      {"polyline at 3", poly(), 3, false, 1},
      {"polyline at 7", poly(), 7, false, 2},
      {"polyline at 13", poly(), 13, false, 2.5},
      {"quarter circle at pi/2", quarter(), kPi15e / 2, false, 0.5},
      {"quarter circle at the end", quarter(), kPi15e, false, 1},
      {"polyline normalized 0.5", poly(), 0.5, true, 2 + 2.5 / 12},
      {"polyline normalized 1", poly(), 1, true, 3},
      {"beyond the end", poly(), 30, false, 3},
      {"negative length", poly(), -2, false, 0},
  };
  for (const Row& w : rows) {
    Rig r("Evaluate Length");
    if (!r.node) { Chk(false, "Evaluate Length can be added to a graph"); return; }
    r.Feed(0, L({w.curve}));
    r.Set(1, N(w.len));
    r.Set(2, B(w.norm));
    BothWays(r, std::string("Evaluate Length ") + w.name, [&](Rig& x, const std::string& what) {
      Chk(x.node->error.empty() && Near(x.Num(2), w.want_t, 1e-9), what + ": parameter " + std::to_string(w.want_t) + " (got " + std::to_string(x.Num(2)) + ")");
    });
  }
  for (double target : {0.3, 0.7, 1.1}) {
    Rig r("Evaluate Length");
    r.Feed(0, L({parabola()}));
    r.Set(1, N(target));
    r.Solve();
    const double t = r.Num(2);
    Chk(t > 0 && t < 1 && Near(F(t), target, 1e-9), "parabola: the arc length up to the parameter " + std::to_string(t) + " is " + std::to_string(target) + " (forward length " + std::to_string(F(t)) + ")");
    const Value p = r.Item(0);
    Chk(p.kind == Kind::Point && Near(p.point.x, t, 1e-9) && Near(p.point.y, t * t, 1e-9), "parabola: the Point output is (t, t^2) at that parameter");
  }
  {
    Rig r("Evaluate Length");
    r.Feed(0, L({line(10, 20)}));
    r.Set(1, N(2));
    r.Solve();
    const Value p = r.Item(0);
    Chk(p.kind == Kind::Point && Near(p.point.x, 1.2, 1e-9) && Near(p.point.y, 1.6, 1e-9) && Near(p.point.z, 0, 1e-9), "line: the point at length 2 is (3,4,0) x 2/5 = (1.2, 1.6, 0)");
  }
  // the unit tangent output
  {
    struct Tg { const char* name; Value curve; double len; double tx, ty, tz; };
    const double h = std::sqrt(2.0) / 2;
    const Tg tgs[] = {{"line", line(10, 20), 2, 0.6, 0.8, 0}, {"polyline first segment", poly(), 1, 1, 0, 0}, {"polyline second segment", poly(), 5, 0, 1, 0}, {"polyline third segment", poly(), 13, 0, 0, 1},
                      {"quarter circle at 45 degrees", quarter(), kPi15e / 2, -h, h, 0}};
    for (const Tg& t : tgs) {
      Rig r("Evaluate Length");
      r.Feed(0, L({t.curve}));
      r.Set(1, N(t.len));
      r.Solve();
      const Value v = r.Item(1);
      Chk(v.kind == Kind::Vector && Near(v.point.x, t.tx, 1e-9) && Near(v.point.y, t.ty, 1e-9) && Near(v.point.z, t.tz, 1e-9), std::string("the unit tangent on the ") + t.name + " is (" + std::to_string(t.tx) + ", " + std::to_string(t.ty) + ", " + std::to_string(t.tz) + ")");
    }
    Rig r("Evaluate Length");
    r.Feed(0, L({parabola()}));
    r.Set(1, N(0.7));
    r.Solve();
    const double tt = r.Num(2), nl = std::sqrt(1 + 4 * tt * tt);
    const Value v = r.Item(1);
    Chk(v.kind == Kind::Vector && Near(v.point.x, 1 / nl, 1e-9) && Near(v.point.y, 2 * tt / nl, 1e-9), "the unit tangent on the parabola at that parameter is (1, 2t) / sqrt(1 + 4 t^2)");
  }
  // curves no longer than 1e-12 have no length to walk along: the start parameter
  {
    auto tiny = [](double len) {
      ON_NurbsCurve nc(3, false, 2, 2);
      nc.SetCV(0, ON_3dPoint(0, 0, 0)); nc.SetCV(1, ON_3dPoint(len, 0, 0));
      nc.SetKnot(0, 0.0); nc.SetKnot(1, 1.0);
      NurbsCurve c; c.raw() = nc; return Value::Curve(c);
    };
    Rig a("Evaluate Length");
    a.Feed(0, L({tiny(1e-12)}));
    a.Set(1, N(5e-13));
    a.Solve();
    Chk(a.node->error.empty() && Near(a.Num(2), 0, 1e-9), "a curve exactly 1e-12 long: the parameter at any length is its start");
    Rig b("Evaluate Length");
    b.Feed(0, L({tiny(1e-10)}));
    b.Set(1, N(2.5e-11));
    b.Solve();
    Chk(b.node->error.empty() && Near(b.Num(2), 0.25, 1e-6), "a curve 1e-10 long: a quarter of its length is parameter 0.25");
  }
  {
    // lengths of a list, in order
    Rig r("Evaluate Length");
    r.Feed(0, L({poly()}));
    r.FeedNums(1, {0, 3, 5, 7, 19});
    r.Solve();
    Chk(SameNums(r.Numbers(2), {0, 1, 1.5, 2, 3}, 1e-9), "a list of lengths 0, 3, 5, 7, 19 on the polyline gives parameters 0, 1, 1.5, 2, 3 in order");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-REVIT-CENSUS-1621 Surface.NormalAtParameter: the unit normal of a surface at (u, v) (Evaluate Surface, Normal output; u and v are fractions 0..1 of the domain, clamped).
// Clauses: (1) the bilinear patch S(u,v) = (u, v, u v) over (0,0,0),(1,0,0),(0,1,0),(1,1,1) has normal (-v,-u,1)/sqrt(1+u^2+v^2) (S_u x S_v with S_u = (1,0,v), S_v = (0,1,u)) at the nine points u, v in {0, 1/2, 1} ... and at (0.25, 0.75);
// (2) the paraboloid z = u^2 + v^2 (degree 2 x 2 Bezier) has normal (-2u,-2v,1)/sqrt(1+4u^2+4v^2); (3) a flat patch in the plane x + y... the XY plane patch 0..4 x 0..2 has normal (0,0,1) everywhere and a patch turned over (u and v swapped) has (0,0,-1);
// (4) the domain does not matter: the bilinear patch re-parameterized to u in 5..9 and v in -3..3 gives the same normals at the same fractions; (5) fractions outside 0..1 are clamped (u = 1.7 acts as 1, v = -2 as 0); (6) the Point output is the point (u, v, u v) of the bilinear patch;
// (7) the default fractions are 0.5, 0.5; (8) tolerance 1e-9; (9) the output is a unit vector.
D8_EXTRA_TEST(Sq15FlowEvaluateSurfaceNormalIsTheUnitCrossOfTheDerivatives) {
  using dino8::kernel::NurbsSurface;
  Chk(InPalette("Evaluate Surface", "Surface", "Analysis"), "Evaluate Surface is in the palette under Surface > Analysis");
  auto bilinear = [](double u0, double u1, double v0, double v1) {
    ON_NurbsSurface ns(3, false, 2, 2, 2, 2);
    ns.SetCV(0, 0, ON_3dPoint(0, 0, 0)); ns.SetCV(1, 0, ON_3dPoint(1, 0, 0)); ns.SetCV(0, 1, ON_3dPoint(0, 1, 0)); ns.SetCV(1, 1, ON_3dPoint(1, 1, 1));
    ns.SetKnot(0, 0, u0); ns.SetKnot(0, 1, u1); ns.SetKnot(1, 0, v0); ns.SetKnot(1, 1, v1);
    NurbsSurface s; s.raw() = ns; return Value::Surface(s);
  };
  auto paraboloid = []() {
    ON_NurbsSurface ns(3, false, 3, 3, 3, 3);
    const double a[3] = {0, 0, 1};
    for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) ns.SetCV(i, j, ON_3dPoint(i / 2.0, j / 2.0, a[i] + a[j]));
    for (int d = 0; d < 2; ++d) { ns.SetKnot(d, 0, 0.0); ns.SetKnot(d, 1, 0.0); ns.SetKnot(d, 2, 1.0); ns.SetKnot(d, 3, 1.0); }
    NurbsSurface s; s.raw() = ns; return Value::Surface(s);
  };
  auto flat = [](bool swapped) {
    ON_NurbsSurface ns(3, false, 2, 2, 2, 2);
    if (!swapped) { ns.SetCV(0, 0, ON_3dPoint(0, 0, 0)); ns.SetCV(1, 0, ON_3dPoint(4, 0, 0)); ns.SetCV(0, 1, ON_3dPoint(0, 2, 0)); ns.SetCV(1, 1, ON_3dPoint(4, 2, 0)); }
    else { ns.SetCV(0, 0, ON_3dPoint(0, 0, 0)); ns.SetCV(1, 0, ON_3dPoint(0, 2, 0)); ns.SetCV(0, 1, ON_3dPoint(4, 0, 0)); ns.SetCV(1, 1, ON_3dPoint(4, 2, 0)); }
    for (int d = 0; d < 2; ++d) { ns.SetKnot(d, 0, 0.0); ns.SetKnot(d, 1, 1.0); }
    NurbsSurface s; s.raw() = ns; return Value::Surface(s);
  };
  const double us[] = {0, 0.5, 1, 0.25};
  const double vs[] = {0, 0.5, 1, 0.75};
  for (double u : us)
    for (double v : vs) {
      const double nl = std::sqrt(1 + u * u + v * v);
      const double want[3] = {-v / nl, -u / nl, 1 / nl};
      Rig r("Evaluate Surface");
      if (!r.node) { Chk(false, "Evaluate Surface can be added to a graph"); return; }
      r.Feed(0, L({bilinear(0, 1, 0, 1)}));
      r.Set(1, N(u)); r.Set(2, N(v));
      r.Solve();
      const Value n = r.Item(1);
      Chk(n.kind == Kind::Vector && Near(n.point.x, want[0], 1e-9) && Near(n.point.y, want[1], 1e-9) && Near(n.point.z, want[2], 1e-9),
          "bilinear patch at (" + std::to_string(u) + ", " + std::to_string(v) + "): normal (-v,-u,1)/sqrt(1+u^2+v^2) (got " + std::to_string(n.point.x) + ", " + std::to_string(n.point.y) + ", " + std::to_string(n.point.z) + ")");
      const Value p = r.Item(0);
      Chk(p.kind == Kind::Point && Near(p.point.x, u, 1e-9) && Near(p.point.y, v, 1e-9) && Near(p.point.z, u * v, 1e-9), "bilinear patch at (" + std::to_string(u) + ", " + std::to_string(v) + "): the point is (u, v, u v)");
    }
  {
    const double pts[][2] = {{0, 0}, {0.5, 0.5}, {1, 1}, {0.2, 0.9}, {0.8, 0.3}};
    for (const auto& q : pts) {
      const double u = q[0], v = q[1], nl = std::sqrt(1 + 4 * u * u + 4 * v * v);
      Rig r("Evaluate Surface");
      r.Feed(0, L({paraboloid()}));
      r.Set(1, N(u)); r.Set(2, N(v));
      r.Solve();
      const Value n = r.Item(1);
      Chk(n.kind == Kind::Vector && Near(n.point.x, -2 * u / nl, 1e-9) && Near(n.point.y, -2 * v / nl, 1e-9) && Near(n.point.z, 1 / nl, 1e-9), "paraboloid at (" + std::to_string(u) + ", " + std::to_string(v) + "): normal (-2u,-2v,1)/sqrt(1+4u^2+4v^2)");
      const Value p = r.Item(0);
      Chk(Near(p.point.z, u * u + v * v, 1e-9), "paraboloid at (" + std::to_string(u) + ", " + std::to_string(v) + "): height u^2 + v^2");
    }
  }
  {
    Rig up("Evaluate Surface");
    up.Feed(0, L({flat(false)}));
    up.Set(1, N(0.3)); up.Set(2, N(0.6));
    up.Solve();
    Chk(Near(up.Item(1).point.z, 1, 1e-12) && Near(up.Item(1).point.x, 0, 1e-12), "the flat patch 4 x 2 has normal (0,0,1)");
    Chk(Near(up.Item(0).point.x, 1.2, 1e-9) && Near(up.Item(0).point.y, 1.2, 1e-9), "and the fractions (0.3, 0.6) are at (1.2, 1.2)");
    Rig dn("Evaluate Surface");
    dn.Feed(0, L({flat(true)}));
    dn.Set(1, N(0.3)); dn.Set(2, N(0.6));
    dn.Solve();
    Chk(Near(dn.Item(1).point.z, -1, 1e-12), "the same patch with u and v swapped has normal (0,0,-1)");
  }
  {
    const double u = 0.25, v = 0.75;
    Rig r("Evaluate Surface");
    r.Feed(0, L({bilinear(5, 9, -3, 3)}));
    r.Set(1, N(u)); r.Set(2, N(v));
    r.Solve();
    const Value n = r.Item(1);
    // dS/du and dS/dv scale with the domain widths 4 and 6: the normal is (-v/6, -u/4... ) normalized: S_u = (1,0,v)/4, S_v = (0,1,u)/6, cross = (-v/24... )
    const double cx = -v / 4.0 / 6.0 * 1.0, cy = -u / 4.0 / 6.0, cz = 1.0 / 24.0;
    const double cl = std::sqrt(cx * cx + cy * cy + cz * cz);
    Chk(Near(n.point.x, cx / cl, 1e-9) && Near(n.point.y, cy / cl, 1e-9) && Near(n.point.z, cz / cl, 1e-9), "the normal does not depend on the parameter domain: the same direction at the same fractions");
  }
  {
    Rig r("Evaluate Surface");
    r.Feed(0, L({bilinear(0, 1, 0, 1)}));
    r.Set(1, N(1.7)); r.Set(2, N(-2));
    r.Solve();
    const double nl = std::sqrt(1 + 1.0);
    Chk(Near(r.Item(1).point.x, 0, 1e-9) && Near(r.Item(1).point.y, -1 / nl, 1e-9) && Near(r.Item(1).point.z, 1 / nl, 1e-9) && Near(r.Item(0).point.x, 1, 1e-9) && Near(r.Item(0).point.y, 0, 1e-9), "fractions outside 0..1 are clamped: (1.7, -2) acts as (1, 0)");
  }
  {
    Rig r("Evaluate Surface");
    r.Feed(0, L({bilinear(0, 1, 0, 1)}));
    r.Solve();
    const double nl = std::sqrt(1 + 0.25 + 0.25);
    Chk(Near(r.Item(1).point.x, -0.5 / nl, 1e-9) && Near(r.Item(1).point.z, 1 / nl, 1e-9), "the default fractions are 0.5, 0.5");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-REVIT-CENSUS-1581 Rectangle.ByWidthLength: a rectangle of given width and length, centred on a plane.
// Clauses: (1) width runs along the plane's X axis, length along its Y axis: on the world XY plane, width 6 and length 4 give corners (-3,-2,0), (3,-2,0), (3,2,0), (-3,2,0) in this order (counter-clockwise from the lower left);
// (2) the rectangle is closed, planar and has perimeter 2 (6 + 4) = 20 and area 24 (Curve Length and Curve Area); (3) it sits on the plane: on the plane with origin (1,2,3) and axes (0,1,0), (0,0,1) the corners are origin + x(0,1,0) + y(0,0,1) for x = +-3, y = +-2;
// (4) the lengths of the plane's axes do not scale the rectangle and its Y axis is taken perpendicular to X inside the plane: X (2,0,0), Y (0,3,0), and X (0.5,0,0), Y (7,1,0), still give the corners (+-3,+-2) and perimeter 20; a zero axis or parallel axes (within 1e-9 of the length of the Y axis) are flagged with no output; a size that is not a number is 10; (5) the defaults are the world plane and 10 by 10;
// (6) a square 5 by 5 has the corners (+-2.5, +-2.5); (7) tolerance 1e-12.
D8_EXTRA_TEST(Sq15FlowRectangleIsCentredWithWidthAlongX) {
  Chk(InPalette("Rectangle", "Curve", "Primitive"), "Rectangle is in the palette under Curve > Primitive");
  auto corners = [](const Value& v, std::vector<Point3d>& out) {
    out.clear();
    if (v.kind != Kind::Curve || !v.curve) return false;
    const ON_NurbsCurve& nc = v.curve->raw();
    for (int i = 0; i < nc.CVCount(); ++i) { ON_3dPoint p; nc.GetCV(i, p); out.push_back(Point3d(p.x, p.y, p.z)); }
    return true;
  };
  auto same = [](const Point3d& p, double x, double y, double z) { return std::fabs(p.x - x) <= 1e-12 && std::fabs(p.y - y) <= 1e-12 && std::fabs(p.z - z) <= 1e-12; };
  {
    Rig r("Rectangle");
    if (!r.node) { Chk(false, "Rectangle can be added to a graph"); return; }
    r.Set(0, Pl15(0, 0, 0, Vector3d(1, 0, 0), Vector3d(0, 1, 0)));
    r.Set(1, N(6)); r.Set(2, N(4));
    BothWays(r, "Rectangle 6 x 4 on the world plane", [&](Rig& x, const std::string& what) {
      std::vector<Point3d> c;
      Chk(corners(x.Item(0), c) && c.size() >= 4, what + ": the output is a curve through the corners");
      if (c.size() < 4) return;
      Chk(same(c[0], -3, -2, 0) && same(c[1], 3, -2, 0) && same(c[2], 3, 2, 0) && same(c[3], -3, 2, 0), what + ": corners (-3,-2) (3,-2) (3,2) (-3,2) in order");
      Chk(c.size() == 5 && same(c[4], -3, -2, 0), what + ": closed (the last point repeats the first)");
    });
    Rig len("Curve Length");
    len.Feed(0, L({r.Item(0)}));
    len.Solve();
    Chk(Near(len.Num(0), 20, 1e-9), "its perimeter is 2 (6 + 4) = 20");
    Rig area("Curve Area");
    area.Feed(0, L({r.Item(0)}));
    area.Solve();
    Chk(Near(area.Num(0), 24, 1e-9), "its area is 24");
  }
  {
    Rig r("Rectangle");
    r.Set(0, Pl15(1, 2, 3, Vector3d(0, 1, 0), Vector3d(0, 0, 1)));
    r.Set(1, N(6)); r.Set(2, N(4));
    r.Solve();
    std::vector<Point3d> c;
    const bool ok = corners(r.Item(0), c) && c.size() >= 4;
    Chk(ok && same(c[0], 1, -1, 1) && same(c[1], 1, 5, 1) && same(c[2], 1, 5, 5) && same(c[3], 1, -1, 5), "on the plane with origin (1,2,3) and axes Y and Z the corners are (1,-1,1) (1,5,1) (1,5,5) (1,-1,5)");
  }
  {
    // long, oblique axes do not scale or skew the rectangle: width 6 along the unit direction of X, length 4 perpendicular to it in the plane
    const Value planes[2] = {Pl15(0, 0, 0, Vector3d(2, 0, 0), Vector3d(0, 3, 0)), Pl15(0, 0, 0, Vector3d(0.5, 0, 0), Vector3d(7, 1, 0))};
    for (const Value& pl : planes) {
      Rig r("Rectangle");
      r.Set(0, pl);
      r.Set(1, N(6)); r.Set(2, N(4));
      r.Solve();
      Rig len("Curve Length");
      len.Feed(0, L({r.Item(0)}));
      len.Solve();
      std::vector<Point3d> c;
      const bool ok = corners(r.Item(0), c) && c.size() >= 4;
      Chk(ok && Near(len.Num(0), 20, 1e-9) && same(c[0], -3, -2, 0) && same(c[1], 3, -2, 0) && same(c[2], 3, 2, 0) && same(c[3], -3, 2, 0), "axes that are long or not perpendicular do not change the size: still 6 x 4, perimeter 20");
    }
    Rig z("Rectangle");
    z.Set(0, Pl15(0, 0, 0, Vector3d(0, 0, 0), Vector3d(0, 1, 0)));
    z.Solve();
    Chk(Flagged15e(z), "a plane with a zero axis is flagged, no rectangle");
    Rig p("Rectangle");
    p.Set(0, Pl15(0, 0, 0, Vector3d(1, 0, 0), Vector3d(3, 0, 0)));
    p.Solve();
    Chk(Flagged15e(p), "a plane with parallel axes is flagged, no rectangle");
    // parallel to within 1e-9 of the length of the Y axis (relative): flagged; 1e-8 away from parallel: fine
    Rig near("Rectangle");
    near.Set(0, Pl15(0, 0, 0, Vector3d(1, 0, 0), Vector3d(1000, 1e-7, 0)));
    near.Solve();
    Chk(Flagged15e(near), "axes parallel to within 1e-10 (relative) are flagged, no rectangle");
    Rig apart("Rectangle");
    apart.Set(0, Pl15(0, 0, 0, Vector3d(1, 0, 0), Vector3d(1000, 1e-5, 0)));
    apart.Set(1, N(2)); apart.Set(2, N(4));
    apart.Solve();
    std::vector<Point3d> ca;
    Chk(corners(apart.Item(0), ca) && ca.size() >= 4 && same(ca[0], -1, -2, 0) && same(ca[2], 1, 2, 0), "axes 1e-8 away from parallel (relative) still make a rectangle: 2 by 4 with corners (+-1, +-2)");
    // a size that is not a number takes its default of 10
    Rig tx("Rectangle");
    tx.Set(1, T("x")); tx.Set(2, T("y"));
    tx.Solve();
    std::vector<Point3d> ct;
    Chk(corners(tx.Item(0), ct) && ct.size() >= 4 && same(ct[0], -5, -5, 0) && same(ct[2], 5, 5, 0), "sizes that are not numbers take their default of 10");
  }
  {
    Rig r("Rectangle");
    r.Solve();
    std::vector<Point3d> c;
    const bool ok = corners(r.Item(0), c) && c.size() >= 4;
    Chk(ok && same(c[0], -5, -5, 0) && same(c[2], 5, 5, 0), "nothing typed: a 10 by 10 square centred on the world origin");
    Rig q("Rectangle");
    q.Set(1, N(5)); q.Set(2, N(5));
    q.Solve();
    const bool ok2 = corners(q.Item(0), c) && c.size() >= 4;
    Chk(ok2 && same(c[0], -2.5, -2.5, 0) && same(c[1], 2.5, -2.5, 0) && same(c[2], 2.5, 2.5, 0) && same(c[3], -2.5, 2.5, 0), "a square 5 by 5 has the corners +-2.5");
  }
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
