// Squad "flow", wave 24, geometry query components: Plane.ByOriginNormal, Surface.NormalAtPoint and Curve.PointAtChordLength.
// Each test builds a real Flow graph around the component, solves it headlessly, saves it to .dflow text, reloads and solves again. Every expected value is a hand-worked
// frame, a circle chord formula, a hand-walked polyline or a finite-difference cross product written in the test; nothing is read back from the component under test.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "flow/FlowBlenderCommon.h"
#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;
namespace bl = dino8::flow::bl;
using dino8::kernel::Point3d;
using dino8::kernel::Vector3d;

std::string F(double x) { char b[48]; std::snprintf(b, sizeof b, "%.10g", x); return b; }
bool VecValIs(const Value& v, double x, double y, double z, double tol) { return v.kind == Kind::Vector && Near(v.point.x, x, tol) && Near(v.point.y, y, tol) && Near(v.point.z, z, tol); }

bool VecIs(const Vector3d& v, double x, double y, double z, double tol) { return Near(v.x, x, tol) && Near(v.y, y, tol) && Near(v.z, z, tol); }

// ---------------------------------------------------------------------------------------------------------------------
// Plane.ByOriginNormal. Clauses: (1) ports Origin (default 0,0,0), Normal (default 0,0,1) in; Plane out; the defaults give the world XY plane; (2) hand-worked frames (X = unit of world Z x normal, Y = normal x X): normal (0,0,1) gives X (1,0,0), Y (0,1,0);
// (0,0,-1) gives X (1,0,0), Y (0,-1,0); (0,1,0) gives X (-1,0,0), Y (0,0,1); (1,0,0) gives X (0,1,0), Y (0,0,1); (1,1,1) gives X (-1,1,0)/sqrt2, Y (-1,-1,2)/sqrt6; the origin is kept; (3) the length of the normal does not matter ((0,0,5), (4,0,0));
// (4) the frame is orthonormal and right-handed (X x Y = unit normal) for 30 scattered normals, X is horizontal for a tilted plane; (5) the vertical rule is relative: a normal (1e-6,0,1) is tilted (X = (0,1,0), the cross product has length 1e-6) while (1e-12,0,1) counts as vertical (X = (1,0,0));
// (6) a zero normal, a NaN normal, an infinite origin are flagged with no plane; (7) the same after .dflow save and load.
D8_EXTRA_TEST(Sq24FlowPlaneByOriginNormalFrame) {
  Chk(InPalette("Plane.ByOriginNormal", "Vector", "Plane"), "Plane.ByOriginNormal is in the palette under Vector > Plane");
  Chk(Palette("Plane.ByOriginNormal") && PortSignature(Palette("Plane.ByOriginNormal")->inputs) == "Origin:Point:item, Normal:Vector:item" && PortSignature(Palette("Plane.ByOriginNormal")->outputs) == "Plane:Plane:item",
      "Plane.ByOriginNormal: ports in order");
  auto run = [&](const Point3d& o, const Vector3d& n) {
    auto r = std::make_unique<Rig>("Plane.ByOriginNormal");
    r->FeedList(0, {P(o.x, o.y, o.z)});
    r->FeedList(1, {V(n.x, n.y, n.z)});
    return r;
  };
  auto plane = [](const Rig& r) { Plane p; r.Item(0).AsPlane(p); return p; };
  {
    Rig d("Plane.ByOriginNormal");
    d.Solve();
    Plane p;
    d.Item(0).AsPlane(p);
    Chk(d.node->error.empty() && d.Item(0).kind == Kind::Plane && PointIs(Value::Point(p.origin), 0, 0, 0) && VecIs(p.x, 1, 0, 0, 1e-12) && VecIs(p.y, 0, 1, 0, 1e-12), "Plane.ByOriginNormal: the defaults give the world XY plane");
  }
  const double s2 = std::sqrt(2.0), s6 = std::sqrt(6.0);
  struct Fr { const char* name; Point3d o; Vector3d n; Vector3d x, y; };
  const Fr frames[] = {
      {"up", Point3d(1, 2, 3), Vector3d(0, 0, 1), Vector3d(1, 0, 0), Vector3d(0, 1, 0)},
      {"down", Point3d(0, 0, 0), Vector3d(0, 0, -1), Vector3d(1, 0, 0), Vector3d(0, -1, 0)},
      {"north", Point3d(-4, 5, 6), Vector3d(0, 1, 0), Vector3d(-1, 0, 0), Vector3d(0, 0, 1)},
      {"east", Point3d(0, 0, 0), Vector3d(1, 0, 0), Vector3d(0, 1, 0), Vector3d(0, 0, 1)},
      {"diagonal", Point3d(7, 7, 7), Vector3d(1, 1, 1), Vector3d(-1 / s2, 1 / s2, 0), Vector3d(-1 / s6, -1 / s6, 2 / s6)},
      {"length 5 up", Point3d(0, 0, 0), Vector3d(0, 0, 5), Vector3d(1, 0, 0), Vector3d(0, 1, 0)},
      {"length 4 east", Point3d(0, 0, 0), Vector3d(4, 0, 0), Vector3d(0, 1, 0), Vector3d(0, 0, 1)},
      {"nearly vertical, tilted", Point3d(0, 0, 0), Vector3d(1e-6, 0, 1), Vector3d(0, 1, 0), Vector3d(-1, 0, 1e-6)},
      {"vertical within 1e-9", Point3d(0, 0, 0), Vector3d(1e-12, 0, 1), Vector3d(1, 0, 0), Vector3d(0, 1, 0)},
      {"vertical within 1e-9 (1e-10)", Point3d(0, 0, 0), Vector3d(1e-10, 0, 1), Vector3d(1, 0, 0), Vector3d(0, 1, 0)},
  };
  for (const Fr& f : frames) {
    auto r = run(f.o, f.n);
    BothWays(*r, std::string("Plane.ByOriginNormal ") + f.name, [&](Rig& x, const std::string& what) {
      const Plane p = plane(x);
      Chk(x.node->error.empty() && x.Item(0).kind == Kind::Plane, what + ": no error (" + x.node->error + ")");
      Chk(Near(p.origin.x, f.o.x, 1e-12) && Near(p.origin.y, f.o.y, 1e-12) && Near(p.origin.z, f.o.z, 1e-12), what + ": the origin is kept");
      Chk(VecIs(p.x, f.x.x, f.x.y, f.x.z, 1e-9), what + ": X axis (" + F(f.x.x) + ", " + F(f.x.y) + ", " + F(f.x.z) + ") (got " + F(p.x.x) + ", " + F(p.x.y) + ", " + F(p.x.z) + ")");
      Chk(VecIs(p.y, f.y.x, f.y.y, f.y.z, 1e-9), what + ": Y axis (" + F(f.y.x) + ", " + F(f.y.y) + ", " + F(f.y.z) + ") (got " + F(p.y.x) + ", " + F(p.y.y) + ", " + F(p.y.z) + ")");
    });
  }
  {  // 30 scattered normals
    unsigned s = 4242u;
    auto rnd = [&]() { s = s * 1664525u + 1013904223u; return (s >> 8) / 16777216.0 * 2.0 - 1.0; };
    bool ok = true;
    for (int i = 0; i < 30; ++i) {
      Vector3d n(rnd() * 7, rnd() * 7, rnd() * 7);
      if (n.Length() < 0.05) continue;
      auto r = run(Point3d(i, -i, 2 * i), n);
      r->Solve();
      const Plane p = plane(*r);
      Vector3d u = n;
      u.Unitize();
      const Vector3d z = ON_CrossProduct(p.x, p.y);
      ok = ok && Near(p.x.Length(), 1, 1e-12) && Near(p.y.Length(), 1, 1e-12) && Near(p.x * p.y, 0, 1e-12) && Near(p.x * u, 0, 1e-12) && Near(p.y * u, 0, 1e-12) && VecIs(z, u.x, u.y, u.z, 1e-12) && Near(p.x.z, 0, 1e-12);
    }
    Chk(ok, "Plane.ByOriginNormal: 30 scattered normals give an orthonormal right-handed frame with X horizontal and X x Y = the unit normal");
  }
  {
    const Vector3d zero(0, 0, 0), nan(std::nan(""), 0, 1);
    for (const Vector3d& n : {zero, nan}) {
      auto r = run(Point3d(0, 0, 0), n);
      r->Solve();
      Chk(!r->node->error.empty() && r->Out(0).ItemCount() == 0, "Plane.ByOriginNormal: a zero or NaN normal is flagged, no plane");
    }
    auto inf = run(Point3d(1.0 / 0.0 * 1.0, 0, 0), Vector3d(0, 0, 1));
    inf->Solve();
    Chk(!inf->node->error.empty() && inf->Out(0).ItemCount() == 0, "Plane.ByOriginNormal: an infinite origin is flagged, no plane");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Surface.NormalAtPoint. Clauses: (1) ports Surface, Point in; Normal (vector) and Closest (point) out; (2) on a flat 10 x 6 patch the closest point of (3,2,5), of (3,2,-4) and of the point (-5,3,2) beyond an edge is the foot (3,2,0), (3,2,0), (0,3,0)
// and the normal is the unit cross product of the patch's U and V directions (read from the patch), the same on both sides of the patch; (3) on a tilted flat patch through (0,0,0) (4,0,0) (0,3,0) (0,0,... the normal is the unit cross product of its edge vectors and the closest point is the foot of the perpendicular worked out in the test;
// (4) on a quarter cylinder of radius 4 about the Z axis, height 6, a point at radius 10, angle 30 degrees, height 2 gives the closest point (4 cos 30, 4 sin 30, 2) and a normal along +-(cos 30, sin 30, 0) whose sign is the sign of the finite-difference cross product
// of the surface's U and V tangents there; a point inside the cylinder (radius 1) gives the same normal and the same closest point direction; (5) the normal has length 1; (6) a missing surface and a point that is not finite are flagged with no output; (7) the same after .dflow save and load.
D8_EXTRA_TEST(Sq24FlowSurfaceNormalAtPointNearestFoot) {
  using dino8::kernel::NurbsSurface;
  Chk(InPalette("Surface.NormalAtPoint", "Surface", "Analysis"), "Surface.NormalAtPoint is in the palette under Surface > Analysis");
  Chk(Palette("Surface.NormalAtPoint") && PortSignature(Palette("Surface.NormalAtPoint")->inputs) == "Surface:Surface:item, Point:Point:item" && PortSignature(Palette("Surface.NormalAtPoint")->outputs) == "Normal:Vector:item, Closest:Point:item",
      "Surface.NormalAtPoint: ports in order");
  auto run = [&](const Value& srf, const Point3d& q) {
    auto r = std::make_unique<Rig>("Surface.NormalAtPoint");
    r->FeedList(0, {srf});
    r->FeedList(1, {P(q.x, q.y, q.z)});
    return r;
  };
  // the unit cross product of the U and V directions of a planar patch, from three of its corners read back from the surface
  auto patch_normal = [](const ON_NurbsSurface& n) {
    const ON_3dPoint a = n.PointAt(n.Domain(0).Min(), n.Domain(1).Min()), b = n.PointAt(n.Domain(0).Max(), n.Domain(1).Min()), c = n.PointAt(n.Domain(0).Min(), n.Domain(1).Max());
    Vector3d w = ON_CrossProduct(b - a, c - a);
    w.Unitize();
    return w;
  };
  Plane pl;
  const Value flat = Value::Surface(NurbsSurface::FromControlGrid({pl.At(0, 0), pl.At(10, 0), pl.At(0, 6), pl.At(10, 6)}, 2, 2, 1, 1));
  {
    const Vector3d n = patch_normal(flat.surface->raw());
    Chk(Near(std::fabs(n.z), 1, 1e-12), "the flat patch lies in the XY plane");
    struct Q { const char* name; Point3d q, foot; };
    const Q qs[] = {{"above", Point3d(3, 2, 5), Point3d(3, 2, 0)}, {"below", Point3d(3, 2, -4), Point3d(3, 2, 0)}, {"beyond an edge", Point3d(-5, 3, 2), Point3d(0, 3, 0)}, {"beyond a corner", Point3d(14, 9, 1), Point3d(10, 6, 0)}};
    for (const Q& q : qs) {
      auto r = run(flat, q.q);
      BothWays(*r, std::string("Surface.NormalAtPoint flat ") + q.name, [&](Rig& x, const std::string& what) {
        Chk(x.node->error.empty() && x.Item(0).kind == Kind::Vector, what + ": no error (" + x.node->error + ")");
        Chk(VecValIs(x.Item(0), n.x, n.y, n.z, 1e-9), what + ": the normal is the patch normal (" + F(n.x) + ", " + F(n.y) + ", " + F(n.z) + ")");
        Chk(PointIs(x.Item(1), q.foot.x, q.foot.y, q.foot.z, 1e-6), what + ": the closest point is (" + F(q.foot.x) + ", " + F(q.foot.y) + ", " + F(q.foot.z) + ") (got " + F(x.Item(1).point.x) + ", " + F(x.Item(1).point.y) + ", " + F(x.Item(1).point.z) + ")");
        const Vector3d got(x.Item(0).point.x, x.Item(0).point.y, x.Item(0).point.z);
        Chk(Near(got.Length(), 1, 1e-9), what + ": the normal has length 1");
      });
    }
  }
  {  // a tilted flat patch: corners (0,0,0), (4,0,0), (0,3,5), (4,3,5): plane through them has the normal (0,-5,3)/sqrt34 up to sign
    const Value tilt = Value::Surface(NurbsSurface::FromControlGrid({Point3d(0, 0, 0), Point3d(4, 0, 0), Point3d(0, 3, 5), Point3d(4, 3, 5)}, 2, 2, 1, 1));
    const ON_NurbsSurface& tn = tilt.surface->raw();
    const ON_3dPoint a = tn.PointAt(tn.Domain(0).Min(), tn.Domain(1).Min()), b = tn.PointAt(tn.Domain(0).Max(), tn.Domain(1).Min()), c = tn.PointAt(tn.Domain(0).Min(), tn.Domain(1).Max());
    Vector3d n = ON_CrossProduct(b - a, c - a);
    n.Unitize();
    Chk(Near(std::fabs(n.y), 5 / std::sqrt(34.0), 1e-12) && Near(std::fabs(n.z), 3 / std::sqrt(34.0), 1e-12) && Near(n.x, 0, 1e-12), "the tilted patch has the normal +-(0,5,-3)/sqrt34");
    // the foot of (2,1,4): inside the patch, distance d along the normal from the plane: d = (q - a) . n; foot = q - d n
    const Point3d q(2, 1, 4);
    const double d = (q - Point3d(0, 0, 0)) * n;
    const Point3d foot = q - d * n;
    auto r = run(tilt, q);
    BothWays(*r, "Surface.NormalAtPoint tilted patch", [&](Rig& x, const std::string& what) {
      Chk(VecValIs(x.Item(0), n.x, n.y, n.z, 1e-9), what + ": the normal is the unit cross product of the edge vectors");
      Chk(PointIs(x.Item(1), foot.x, foot.y, foot.z, 1e-6), what + ": the closest point is the foot of the perpendicular (" + F(foot.x) + ", " + F(foot.y) + ", " + F(foot.z) + ")");
    });
  }
  {  // a quarter cylinder of radius 4 about the Z axis, height 6
    const double r = 4, h = 6, pi = 3.14159265358979323846;
    ON_Arc arc(ON_Circle(ON_Plane::World_xy, r), ON_Interval(0, pi / 2));
    ON_ArcCurve ac(arc);
    ON_SumSurface ss;
    ON_NurbsSurface ns;
    const bool built = ss.Create(ac, ON_3dVector(0, 0, h)) && ss.GetNurbForm(ns);
    Chk(built, "the quarter cylinder is built");
    if (built) {
      dino8::kernel::NurbsSurface ks;
      ks.raw() = ns;
      const Value cyl = Value::Surface(ks);
      const double ang = 30.0 * pi / 180;
      // the sign of the surface normal at a point, from the finite-difference cross product of its tangents at the sample nearest to `foot`
      auto expected_sign = [&](const Point3d& foot) {
        double bu = ns.Domain(0).Min(), bv = ns.Domain(1).Min(), best = 1e300;
        const int n = 400;
        for (int i = 0; i <= n; ++i)
          for (int j = 0; j <= 12; ++j) {
            const double u = ns.Domain(0).ParameterAt(i / double(n)), v = ns.Domain(1).ParameterAt(j / 12.0);
            const double dd = ns.PointAt(u, v).DistanceTo(foot);
            if (dd < best) { best = dd; bu = u; bv = v; }
          }
        const double hu = 1e-5 * (ns.Domain(0).Length()), hv = 1e-5 * (ns.Domain(1).Length());
        const Vector3d su = ns.PointAt(bu + hu, bv) - ns.PointAt(bu - hu, bv), sv = ns.PointAt(bu, bv + hv) - ns.PointAt(bu, bv - hv);
        const Vector3d cr = ON_CrossProduct(su, sv);
        const Vector3d radial(std::cos(ang), std::sin(ang), 0);
        return cr * radial >= 0 ? 1.0 : -1.0;
      };
      const Point3d foot(r * std::cos(ang), r * std::sin(ang), 2);
      const double sg = expected_sign(foot);
      struct Q { const char* name; double rad; };
      const Q qs[] = {{"outside at radius 10", 10}, {"inside at radius 1", 1}, {"just off the wall", 4.5}};
      for (const Q& q : qs) {
        auto rr = run(cyl, Point3d(q.rad * std::cos(ang), q.rad * std::sin(ang), 2));
        BothWays(*rr, std::string("Surface.NormalAtPoint cylinder ") + q.name, [&](Rig& x, const std::string& what) {
          Chk(x.node->error.empty(), what + ": no error (" + x.node->error + ")");
          Chk(PointIs(x.Item(1), foot.x, foot.y, foot.z, 1e-6), what + ": the closest point is on the wall at the same angle and height (got " + F(x.Item(1).point.x) + ", " + F(x.Item(1).point.y) + ", " + F(x.Item(1).point.z) + ")");
          Chk(VecValIs(x.Item(0), sg * std::cos(ang), sg * std::sin(ang), 0, 1e-6), what + ": the normal is " + (sg > 0 ? "+" : "-") + "(cos 30, sin 30, 0), the same on both sides of the wall (got " + F(x.Item(0).point.x) + ", " + F(x.Item(0).point.y) + ", " + F(x.Item(0).point.z) + ")");
        });
      }
    }
  }
  {  // refused
    Rig none("Surface.NormalAtPoint");
    none.FeedList(0, {N(3)});
    none.FeedList(1, {P(0, 0, 0)});
    none.Solve();
    Chk(!none.node->error.empty() && none.Out(0).ItemCount() == 0, "Surface.NormalAtPoint: an input that is not a surface is flagged");
    auto nan = run(flat, Point3d(std::nan(""), 0, 0));
    nan->Solve();
    Chk(!nan->node->error.empty() && nan->Out(0).ItemCount() == 0, "Surface.NormalAtPoint: a point that is not finite is flagged");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Curve.PointAtChordLength. Clauses: (1) ports Curve, Chord (default 1), Start (optional parameter) in; Point and Parameter out; (2) on the circle of radius 5 round the origin from (5,0) the point at chord c is at the angle 2 asin(c/10): chords 1, 2, 5, 8, 9.9 give
// (5 cos a, 5 sin a) for those angles; chord 0 gives the start point itself with Parameter = the start; (3) on the polyline (0,0) (3,0) (3,4) (6,4) the chord 3.5 from the start gives (3, sqrt 3.25), chord 5 from the start gives (3,4) at the vertex (distance 5 is not reached before it: sqrt(9+y^2) = 5 at y = 4),
// chord 4 from the vertex (3,0) (Start = its parameter) gives (3,4); chord 5 from (3,0) gives the end (6,4); (4) the FIRST crossing is taken: on the hairpin (0,0) (10,0) (10,1) (0,1) chord 5 gives (5,0) and chord 10.04 gives (10, sqrt(10.04^2 - 100)), the first of two places at that distance, not (sqrt(10.04^2 - 1), 1);
// (5) Point is the curve point at Parameter; (6) a negative chord, a chord the curve never reaches (circle: 10.5; polyline: 7.3 from the start), a Start outside the domain, a value that is not finite, a missing curve are flagged with no output; (7) the same after .dflow save and load; within 1e-7.
D8_EXTRA_TEST(Sq24FlowCurvePointAtChordLengthFirstCrossing) {
  Chk(InPalette("Curve.PointAtChordLength", "Curve", "Analysis"), "Curve.PointAtChordLength is in the palette under Curve > Analysis");
  Chk(Palette("Curve.PointAtChordLength") && PortSignature(Palette("Curve.PointAtChordLength")->inputs) == "Curve:Curve:item, Chord:Number:item, Start:Number:item" &&
          PortSignature(Palette("Curve.PointAtChordLength")->outputs) == "Point:Point:item, Parameter:Number:item", "Curve.PointAtChordLength: ports in order");
  const double pi = 3.14159265358979323846;
  ON_NurbsCurve cnc;
  ON_ArcCurve(ON_Circle(ON_Plane::World_xy, 5.0)).GetNurbForm(cnc);
  dino8::kernel::NurbsCurve ck;
  ck.raw() = cnc;
  const Value circle = Value::Curve(ck);
  const Value poly = Value::Curve(bl::PolyCurve({Point3d(0, 0, 0), Point3d(3, 0, 0), Point3d(3, 4, 0), Point3d(6, 4, 0)}, false));
  const Value hair = Value::Curve(bl::PolyCurve({Point3d(0, 0, 0), Point3d(10, 0, 0), Point3d(10, 1, 0), Point3d(0, 1, 0)}, false));
  auto run = [&](const Value& crv, double chord, bool has_start, double start) {
    auto r = std::make_unique<Rig>("Curve.PointAtChordLength");
    r->FeedList(0, {crv});
    r->FeedNums(1, {chord});
    if (has_start) r->Set(2, N(start));
    return r;
  };
  {
    for (double c : {1.0, 2.0, 5.0, 8.0, 9.9}) {
      const double a = 2 * std::asin(c / 10);
      auto r = run(circle, c, false, 0);
      BothWays(*r, "Curve.PointAtChordLength circle chord " + F(c), [&](Rig& x, const std::string& what) {
        Chk(x.node->error.empty() && PointIs(x.Item(0), 5 * std::cos(a), 5 * std::sin(a), 0, 1e-7), what + ": the point at angle 2 asin(c/10) (got " + F(x.Item(0).point.x) + ", " + F(x.Item(0).point.y) + ")");
        const dino8::kernel::Point3d q = circle.curve->raw().PointAt(x.Num(1));
        Chk(Near(q.x, x.Item(0).point.x, 1e-9) && Near(q.y, x.Item(0).point.y, 1e-9), what + ": Point is the curve point at Parameter");
      });
    }
    auto z = run(circle, 0, false, 0);
    z->Solve();
    Chk(z->node->error.empty() && PointIs(z->Item(0), 5, 0, 0, 1e-9) && Near(z->Num(1), circle.curve->raw().Domain().Min(), 1e-12), "Curve.PointAtChordLength: chord 0 is the start point at the start parameter");
  }
  {  // polyline walks
    const ON_NurbsCurve& pn = poly.curve->raw();
    auto a = run(poly, 3.5, false, 0);
    BothWays(*a, "Curve.PointAtChordLength polyline 3.5", [&](Rig& x, const std::string& what) { Chk(PointIs(x.Item(0), 3, std::sqrt(3.25), 0, 1e-7), what + ": (3, sqrt 3.25) (got " + F(x.Item(0).point.x) + ", " + F(x.Item(0).point.y) + ")"); });
    auto b = run(poly, 5, false, 0);
    b->Solve();
    Chk(PointIs(b->Item(0), 3, 4, 0, 1e-7), "Curve.PointAtChordLength: chord 5 from the start of the polyline is the vertex (3,4)");
    // the parameter of the vertex (3,0): the sample of the curve nearest to it
    double tvert = pn.Domain().Min();
    for (int i = 0; i <= 3000; ++i) {
      const double t = pn.Domain().ParameterAt(i / 3000.0);
      if (pn.PointAt(t).DistanceTo(ON_3dPoint(3, 0, 0)) < pn.PointAt(tvert).DistanceTo(ON_3dPoint(3, 0, 0))) tvert = t;
    }
    auto c = run(poly, 4, true, tvert);
    BothWays(*c, "Curve.PointAtChordLength polyline from the vertex", [&](Rig& x, const std::string& what) { Chk(x.node->error.empty() && PointIs(x.Item(0), 3, 4, 0, 1e-6), what + ": chord 4 from (3,0) is (3,4) (got " + F(x.Item(0).point.x) + ", " + F(x.Item(0).point.y) + ")"); });
    auto d = run(poly, 5, true, tvert);
    d->Solve();
    Chk(d->node->error.empty() && PointIs(d->Item(0), 6, 4, 0, 1e-6), "Curve.PointAtChordLength: chord 5 from (3,0) is the end (6,4)");
    // Start is where the walk begins: the same chord from the start and from the vertex gives different points
    auto e = run(poly, 3.5, true, tvert);
    e->Solve();
    Chk(PointIs(e->Item(0), 3, 3.5, 0, 1e-6), "Curve.PointAtChordLength: chord 3.5 from (3,0) is (3,3.5)");
    // the walk goes forward only: from (3,0) a chord of 2 is reached forwards at (3,2); the point (1,0) two units BEHIND the start (earlier on the curve) does not count
    auto f2 = run(poly, 2, true, tvert);
    f2->Solve();
    Chk(f2->node->error.empty() && PointIs(f2->Item(0), 3, 2, 0, 1e-6) && f2->Num(1) > tvert, "Curve.PointAtChordLength: chord 2 from (3,0) is (3,2), forwards, not (1,0) behind the start");
  }
  {  // first crossing on the hairpin
    auto a = run(hair, 5, false, 0);
    a->Solve();
    Chk(PointIs(a->Item(0), 5, 0, 0, 1e-7), "Curve.PointAtChordLength: chord 5 on the hairpin is (5,0)");
    const double y = std::sqrt(10.04 * 10.04 - 100.0);
    auto b = run(hair, 10.04, false, 0);
    BothWays(*b, "Curve.PointAtChordLength hairpin 10.04", [&](Rig& x, const std::string& what) {
      Chk(x.node->error.empty() && PointIs(x.Item(0), 10, y, 0, 1e-7), what + ": the first crossing (10, " + F(y) + "), not the later one on the way back (got " + F(x.Item(0).point.x) + ", " + F(x.Item(0).point.y) + ")");
    });
  }
  {  // refused
    struct Bad { const char* name; const Value* crv; double chord; bool has_start; double start; };
    const Value none = N(3);
    const Bad bad[] = {{"negative chord", &poly, -1, false, 0}, {"circle chord 10.5", &circle, 10.5, false, 0}, {"polyline chord 7.3", &poly, 7.3, false, 0}, {"NaN chord", &poly, std::nan(""), false, 0}, {"infinite chord", &poly, 1.0 / 0.0 * 1.0, false, 0},
                       {"start below the domain", &poly, 1, true, -0.5}, {"start above the domain", &poly, 1, true, 99}, {"NaN start", &poly, 1, true, std::nan("")}, {"not a curve", &none, 1, false, 0}};
    for (const Bad& b : bad) {
      auto r = run(*b.crv, b.chord, b.has_start, b.start);
      r->Solve();
      Chk(!r->node->error.empty() && r->Out(0).ItemCount() == 0 && r->Out(1).ItemCount() == 0, std::string("Curve.PointAtChordLength refuses ") + b.name);
    }
    Rig dflt("Curve.PointAtChordLength");
    dflt.FeedList(0, {poly});
    dflt.Solve();
    Chk(dflt.node->error.empty() && PointIs(dflt.Item(0), 1, 0, 0, 1e-7), "Curve.PointAtChordLength: the default chord 1 on the first leg is (1,0)");
  }
  (void)pi;
}

}  // namespace

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
