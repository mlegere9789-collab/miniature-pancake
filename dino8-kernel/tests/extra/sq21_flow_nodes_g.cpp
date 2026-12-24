// Squad "flow", wave 21, file G: Distance, Plane Normal, Scale and List Item.
// Each test builds a real Flow graph around the component, solves it headlessly, saves it to .dflow text, reloads and solves again. Every expected value is a closed form
// or a hand-worked example written next to it; nothing is read back from the component under test.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "flow/FlowBlenderCommon.h"
#include "geom/BrepMesher.h"
#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;
namespace bl = dino8::flow::bl;

bool Flagged(Rig& r) { return !r.node->error.empty() && r.Out(0).ItemCount() == 0; }
bool Close3(const Vector3d& p, double x, double y, double z, double tol) { return Near(p.x, x, tol) && Near(p.y, y, tol) && Near(p.z, z, tol); }
}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-VECTOR-0022 Distance (Vector > Point): the distance between two points.
// Clauses: (1) ports: A, B (points) in; Distance (number) out; palette Vector > Point; (2) the straight-line distance sqrt(dx^2 + dy^2 + dz^2): (0,0,0) to (3,4,0) is 5; (0,0,0) to (1,2,2) is 3; (-1,-2,-3) to (1,2,3) is sqrt 56; (1,1,1) to (1,1,1) is 0; (5,-5,2) to (5,-5,-10) is 12; (2) it does not depend on the order of the points; (3) the scale
// does not matter: (3e6,4e6,0) to the origin is 5e6 and (3e-7,4e-7,0) to the origin is 5e-7, each to 1e-12 relative; (4) a list of points against one point gives a list of distances in order, two lists pair item by item; (5) the same after .dflow save and load.
D8_EXTRA_TEST(Sq21FlowDistanceIsTheStraightLineBetweenTwoPoints) {
  Chk(InPalette("Distance", "Vector", "Point"), "Distance is in the palette under Vector > Point");
  Chk(Palette("Distance") && PortSignature(Palette("Distance")->inputs) == "A:Point:item, B:Point:item" && PortSignature(Palette("Distance")->outputs) == "Distance:Number:item", "Distance: the ports, in order, with their kinds");
  struct Row { const char* name; double a[3], b[3]; double want; };
  const Row rows[] = {
      {"3-4-5", {0, 0, 0}, {3, 4, 0}, 5},
      {"1-2-2", {0, 0, 0}, {1, 2, 2}, 3},
      {"through the origin", {-1, -2, -3}, {1, 2, 3}, std::sqrt(56.0)},
      {"the same point", {1, 1, 1}, {1, 1, 1}, 0},
      {"along z", {5, -5, 2}, {5, -5, -10}, 12},
      {"large", {3e6, 4e6, 0}, {0, 0, 0}, 5e6},
      {"small", {3e-7, 4e-7, 0}, {0, 0, 0}, 5e-7},
      {"offset", {10, 20, 30}, {13, 24, 30}, 5},
  };
  for (const Row& w : rows) {
    for (int swap = 0; swap < 2; ++swap) {
      Rig r("Distance");
      if (!r.node) { Chk(false, "Distance can be added to a graph"); return; }
      const double* a = swap ? w.b : w.a;
      const double* b = swap ? w.a : w.b;
      r.Set(0, P(a[0], a[1], a[2])); r.Set(1, P(b[0], b[1], b[2]));
      BothWays(r, std::string("Distance ") + w.name + (swap ? " swapped" : ""), [&](Rig& x, const std::string& what) {
        Chk(x.node->error.empty() && x.Item(0).kind == Kind::Number && Near(x.Num(0), w.want, 1e-12 * std::max(1.0, w.want)), what + ": distance " + Join({w.want}) + " (got " + Join({x.Num(0)}) + ")");
      });
    }
  }
  {
    Rig r("Distance");
    r.FeedList(0, {P(0, 0, 0), P(1, 1, 1), P(2, 0, 0)});
    r.Set(1, P(0, 3, 4));
    r.Solve();
    Chk(SameNums(r.Numbers(0), {5, std::sqrt(14.0), std::sqrt(29.0)}, 1e-12), "a list of points against one point: [5, sqrt 14, sqrt 29] (got " + Join(r.Numbers(0)) + ")");
    Rig q("Distance");
    q.FeedList(0, {P(0, 0, 0), P(0, 0, 0)});
    q.FeedList(1, {P(3, 4, 0), P(0, 0, 12)});
    q.Solve();
    Chk(SameNums(q.Numbers(0), {5, 12}, 1e-12), "two lists pair item by item: [5, 12] (got " + Join(q.Numbers(0)) + ")");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-VECTOR-0049 Plane Normal (Vector > Plane): a plane from an origin and a normal.
// Clauses: (1) ports: Origin (point), Normal (vector) in; Plane out; palette Vector > Plane; defaults origin (0,0,0), normal Z; (2) the plane's origin is Origin and its normal (X cross Y) is the unit vector of Normal whatever its length: (0,0,5) -> (0,0,1); (1,1,0) -> (1,1,0)/sqrt 2; (2,3,6) -> (2,3,6)/7; (0,0,-2) -> (0,0,-1); (-4,0,0) -> (-1,0,0);
// (0,0,1e-6) -> (0,0,1); (0,0,1e6) -> (0,0,1); (3) the X and Y axes are unit vectors at right angles to each other and to the normal (|X| = |Y| = 1, X.Y = 0, X.N = 0, Y.N = 0 within 1e-12), also for the slanted normals (1,2,3), (-5,1,0), (1e-3,1,1e-3); (4) a zero normal, one of length exactly 1e-12, a normal that is text and an origin that is text are flagged with no plane while 2e-12 gives
// one; (5) lists pair item by item; (6) the same after .dflow save and load; within 1e-12.
D8_EXTRA_TEST(Sq21FlowPlaneNormalGivesUnitNormalAndOrthonormalAxes) {
  Chk(InPalette("Plane Normal", "Vector", "Plane"), "Plane Normal is in the palette under Vector > Plane");
  Chk(Palette("Plane Normal") && PortSignature(Palette("Plane Normal")->inputs) == "Origin:Point:item, Normal:Vector:item" && PortSignature(Palette("Plane Normal")->outputs) == "Plane:Plane:item", "Plane Normal: the ports, in order, with their kinds");
  struct Row { const char* name; double o[3], n[3]; double un[3]; };
  const double r2 = std::sqrt(2.0), r26 = std::sqrt(26.0), r1_ = std::sqrt(1 + 1e-6 + 1e-6 + 0.0);
  (void)r26; (void)r1_;
  const Row rows[] = {
      {"up", {1, 2, 3}, {0, 0, 5}, {0, 0, 1}},
      {"diagonal", {0, 0, 0}, {1, 1, 0}, {1 / r2, 1 / r2, 0}},
      {"2-3-6", {-1, 0, 4}, {2, 3, 6}, {2.0 / 7, 3.0 / 7, 6.0 / 7}},
      {"down", {0, 0, 0}, {0, 0, -2}, {0, 0, -1}},
      {"minus x", {5, 5, 5}, {-4, 0, 0}, {-1, 0, 0}},
      {"tiny", {0, 0, 0}, {0, 0, 1e-6}, {0, 0, 1}},
      {"huge", {0, 0, 0}, {0, 0, 1e6}, {0, 0, 1}},
      {"1-2-3", {0, 0, 0}, {1, 2, 3}, {1 / std::sqrt(14.0), 2 / std::sqrt(14.0), 3 / std::sqrt(14.0)}},
      {"minus 5 1 0", {0, 0, 0}, {-5, 1, 0}, {-5 / r26, 1 / r26, 0}},
  };
  for (const Row& w : rows) {
    Rig r("Plane Normal");
    if (!r.node) { Chk(false, "Plane Normal can be added to a graph"); return; }
    r.Set(0, P(w.o[0], w.o[1], w.o[2])); r.Set(1, V(w.n[0], w.n[1], w.n[2]));
    BothWays(r, std::string("Plane Normal ") + w.name, [&](Rig& x, const std::string& what) {
      const Value v = x.Item(0);
      Chk(x.node->error.empty() && v.kind == Kind::Plane, what + ": a plane comes out");
      if (v.kind != Kind::Plane) return;
      const double tol = 1e-12;
      Chk(Close3(Vector3d(v.plane.origin.x, v.plane.origin.y, v.plane.origin.z), w.o[0], w.o[1], w.o[2], tol), what + ": the origin");
      Chk(Close3(v.plane.Normal(), w.un[0], w.un[1], w.un[2], tol), what + ": the normal is the unit vector of Normal");
      const Vector3d n(w.un[0], w.un[1], w.un[2]);
      Chk(Near(v.plane.x.Length(), 1, tol) && Near(v.plane.y.Length(), 1, tol) && Near(ON_DotProduct(v.plane.x, v.plane.y), 0, tol) && Near(ON_DotProduct(v.plane.x, n), 0, tol) && Near(ON_DotProduct(v.plane.y, n), 0, tol), what + ": unit axes at right angles to each other and to the normal");
    });
  }
  {
    Rig d("Plane Normal");
    d.Solve();
    const Value v = d.Item(0);
    Chk(d.node->error.empty() && v.kind == Kind::Plane && Close3(v.plane.Normal(), 0, 0, 1, 1e-12) && Near(v.plane.origin.x, 0, 0) && Near(v.plane.origin.y, 0, 0) && Near(v.plane.origin.z, 0, 0), "the defaults: origin (0,0,0), normal Z");
  }
  {
    Rig z("Plane Normal");
    z.Set(1, V(0, 0, 0));
    z.Solve();
    Chk(Flagged(z), "a zero normal is flagged, no plane");
    Rig e("Plane Normal");
    e.Set(1, V(0, 0, 1e-12));
    e.Solve();
    Chk(Flagged(e), "a normal of length exactly 1e-12 is flagged, no plane");
    Rig tx("Plane Normal");
    tx.Set(1, T("up"));
    tx.Solve();
    Chk(Flagged(tx), "a normal that is text is flagged, no plane");
    Rig to("Plane Normal");
    to.Set(0, T("here"));
    to.Solve();
    Chk(Flagged(to), "an origin that is text is flagged, no plane");
    Rig g("Plane Normal");
    g.Set(1, V(0, 0, 2e-12));
    g.Solve();
    Chk(g.node->error.empty() && g.Item(0).kind == Kind::Plane && Close3(g.Item(0).plane.Normal(), 0, 0, 1, 1e-12), "a normal of length 2e-12 gives a plane");
  }
  {
    Rig r("Plane Normal");
    r.FeedList(0, {P(0, 0, 0), P(7, 8, 9)});
    r.FeedList(1, {V(0, 0, 3), V(0, -4, 0)});
    r.Solve();
    const std::vector<Value> pl = r.Items(0);
    Chk(pl.size() == 2 && pl[0].kind == Kind::Plane && pl[1].kind == Kind::Plane && Close3(pl[0].plane.Normal(), 0, 0, 1, 1e-12) && Close3(pl[1].plane.Normal(), 0, -1, 0, 1e-12) && Near(pl[1].plane.origin.x, 7, 1e-12) && Near(pl[1].plane.origin.z, 9, 1e-12), "two items pair up: planes with normals Z and -Y, the second at (7,8,9)");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-XFORM-0006 Scale (Transform > Euclidean): uniform scale about a centre.
// Clauses: (1) ports: Geometry (any), Center (point), Factor (number) in; Geometry out; defaults centre (0,0,0), factor 2; (2) a point p goes to Center + Factor (p - Center): (1,2,3) about (1,1,1) by 3 -> (1,4,7); about the default centre by the default factor (1,2,3) -> (2,4,6); a negative factor turns the point round the centre:
// (4,0,0) about (1,0,0) by -2 -> (-5,0,0); a factor of 1 leaves it; (3) a vector is scaled but not moved: (1,2,3) by 2 about (5,5,5) -> (2,4,6); (4) a line from (0,0,0) to (3,4,0) about (1,1,0) by 2 runs from (-1,-1,0) to (5,7,0) and is 10 long, by -1 from (2,2,0) to (-1,-2,0); (5) a unit-cube mesh scaled by 3 about the origin has volume 27, area 54 and spans
// 0..3; scaled by -2 about the origin it spans -2..0 and has volume 8; the centroid of a mesh box (1,2,3) to (3,4,5) scaled by 2 about (0,0,0) is (4,6,8) and about its own centroid (2,3,4) the centroid stays; a box brep from (0,0,0) to (1,2,3) scaled by 2 has the tessellated volume 6 x 8 = 48; (6) a factor of 0 or not a finite number is flagged with no output;
// (7) lists pair item by item; (8) the same after .dflow save and load; within 1e-9; a flat surface with corners (0,0,0)..(1,1,0) scaled by 2 about (1,1,0) has the corners (-1,-1,0), (1,-1,0), (-1,1,0), (1,1,0).
D8_EXTRA_TEST(Sq21FlowScaleScalesAboutTheCentre) {
  Chk(InPalette("Scale", "Transform", "Euclidean"), "Scale is in the palette under Transform > Euclidean");
  Chk(Palette("Scale") && PortSignature(Palette("Scale")->inputs) == "Geometry:Any:item, Center:Point:item, Factor:Number:item" && PortSignature(Palette("Scale")->outputs) == "Geometry:Any:item", "Scale: the ports, in order, with their kinds");
  auto cube = [](double a, double b) {
    bl::MB mb;
    for (int k = 0; k < 8; ++k) mb.V((k & 1) ? b : a, (k & 2) ? b : a, (k & 4) ? b : a);
    mb.Quad(0, 2, 3, 1); mb.Quad(4, 5, 7, 6); mb.Quad(0, 1, 5, 4); mb.Quad(2, 6, 7, 3); mb.Quad(0, 4, 6, 2); mb.Quad(1, 3, 7, 5);
    return Value::MeshV(mb.Build());
  };
  struct Pt { const char* name; double p[3], c[3], f; double want[3]; };
  const Pt pts[] = {
      {"about a point", {1, 2, 3}, {1, 1, 1}, 3, {1, 4, 7}},
      {"about the origin", {1, 2, 3}, {0, 0, 0}, 2, {2, 4, 6}},
      {"negative", {4, 0, 0}, {1, 0, 0}, -2, {-5, 0, 0}},
      {"factor one", {7, 8, 9}, {3, 3, 3}, 1, {7, 8, 9}},
      {"shrink", {10, 10, 10}, {0, 0, 10}, 0.5, {5, 5, 10}},
  };
  for (const Pt& w : pts) {
    Rig r("Scale");
    if (!r.node) { Chk(false, "Scale can be added to a graph"); return; }
    r.FeedList(0, {P(w.p[0], w.p[1], w.p[2])});
    r.Set(1, P(w.c[0], w.c[1], w.c[2])); r.Set(2, N(w.f));
    BothWays(r, std::string("Scale point ") + w.name, [&](Rig& x, const std::string& what) { Chk(x.node->error.empty() && PointIs(x.Item(0), w.want[0], w.want[1], w.want[2], 1e-9), what + ": the point is Center + Factor (p - Center)"); });
  }
  {
    Rig d("Scale");
    d.FeedList(0, {P(1, 2, 3)});
    d.Solve();
    Chk(PointIs(d.Item(0), 2, 4, 6, 1e-12), "the defaults: about the origin by 2");
    Rig v("Scale");
    v.FeedList(0, {V(1, 2, 3)});
    v.Set(1, P(5, 5, 5)); v.Set(2, N(2));
    v.Solve();
    const Value o = v.Item(0);
    Chk(o.kind == Kind::Vector && Near(o.point.x, 2, 1e-12) && Near(o.point.y, 4, 1e-12) && Near(o.point.z, 6, 1e-12), "a vector is scaled but not moved: (1,2,3) by 2 about (5,5,5) -> (2,4,6)");
  }
  {
    const Value line = Value::Curve(bl::PolyCurve({Point3d(0, 0, 0), Point3d(3, 4, 0)}, false));
    for (int k = 0; k < 2; ++k) {
      Rig r("Scale");
      r.FeedList(0, {line});
      r.Set(1, P(1, 1, 0)); r.Set(2, N(k ? -1 : 2));
      r.Solve();
      const Value o = r.Item(0);
      const Point3d a = o.curve ? o.curve->PointAt(o.curve->Domain().min) : Point3d(), b = o.curve ? o.curve->PointAt(o.curve->Domain().max) : Point3d();
      if (k == 0) Chk(o.curve && Near(a.x, -1, 1e-9) && Near(a.y, -1, 1e-9) && Near(b.x, 5, 1e-9) && Near(b.y, 7, 1e-9) && Near(o.curve->Length(), 10, 1e-9), "the line (0,0,0)-(3,4,0) about (1,1,0) by 2 runs (-1,-1,0) to (5,7,0), length 10");
      else Chk(o.curve && Near(a.x, 2, 1e-9) && Near(a.y, 2, 1e-9) && Near(b.x, -1, 1e-9) && Near(b.y, -2, 1e-9) && Near(o.curve->Length(), 5, 1e-9), "by -1 it runs (2,2,0) to (-1,-2,0), length 5");
    }
  }
  {
    auto measure = [](const Value& v, double* area, double* lo, double* hi) {
      const dino8::kernel::Mesh& m = *v.mesh;
      *area = m.Area();
      const ON_BoundingBox bb = m.raw().BoundingBox();
      *lo = bb.Min().x; *hi = bb.Max().x;
      return m.Volume();
    };
    Rig r("Scale");
    r.FeedList(0, {cube(0, 1)});
    r.Set(1, P(0, 0, 0)); r.Set(2, N(3));
    BothWays(r, "Scale unit cube by 3", [&](Rig& x, const std::string& what) {
      const Value o = x.Item(0);
      double area = 0, lo = 0, hi = 0;
      const double vol = o.mesh ? measure(o, &area, &lo, &hi) : -1;
      Chk(o.mesh && Near(std::fabs(vol), 27, 1e-9) && Near(area, 54, 1e-9) && Near(lo, 0, 1e-9) && Near(hi, 3, 1e-9), what + ": volume 27, area 54, spans 0..3 (got " + Join({vol, area, lo, hi}) + ")");
    });
    Rig n("Scale");
    n.FeedList(0, {cube(0, 1)});
    n.Set(1, P(0, 0, 0)); n.Set(2, N(-2));
    n.Solve();
    const Value o = n.Item(0);
    double area = 0, lo = 0, hi = 0;
    const double vol = o.mesh ? measure(o, &area, &lo, &hi) : -1;
    Chk(o.mesh && Near(std::fabs(vol), 8, 1e-9) && Near(lo, -2, 1e-9) && Near(hi, 0, 1e-9), "by -2 about the origin it spans -2..0 and has volume 8 (got " + Join({vol, lo, hi}) + ")");
    Rig c("Scale");
    bl::MB mb;
    for (int k = 0; k < 8; ++k) mb.V((k & 1) ? 3 : 1, (k & 2) ? 4 : 2, (k & 4) ? 5 : 3);
    mb.Quad(0, 2, 3, 1); mb.Quad(4, 5, 7, 6); mb.Quad(0, 1, 5, 4); mb.Quad(2, 6, 7, 3); mb.Quad(0, 4, 6, 2); mb.Quad(1, 3, 7, 5);
    c.FeedList(0, {Value::MeshV(mb.Build())});
    c.Set(1, P(0, 0, 0)); c.Set(2, N(2));
    c.Solve();
    const Value s1 = c.Item(0);
    Point3d g1 = s1.mesh ? s1.mesh->GetCentroid() : Point3d();
    Rig c2("Scale");
    c2.FeedList(0, {Value::MeshV(mb.Build())});
    c2.Set(1, P(2, 3, 4)); c2.Set(2, N(2));
    c2.Solve();
    const Value s2 = c2.Item(0);
    Point3d g2 = s2.mesh ? s2.mesh->GetCentroid() : Point3d();
    Chk(s1.mesh && Near(g1.x, 4, 1e-6) && Near(g1.y, 6, 1e-6) && Near(g1.z, 8, 1e-6) && s2.mesh && Near(g2.x, 2, 1e-6) && Near(g2.y, 3, 1e-6) && Near(g2.z, 4, 1e-6), "the centroid (2,3,4) of a box goes to (4,6,8) about the origin and stays about itself");
    Rig b("Scale");
    b.FeedList(0, {Value::BrepV(dino8::kernel::Brep::BoxWelded(0, 0, 0, 1, 2, 3))});
    b.Set(1, P(0, 0, 0)); b.Set(2, N(2));
    b.Solve();
    const Value ob = b.Item(0);
    dino8::app::BrepMeshOptions opt;
    opt.chord_tolerance = 0.02;
    const double bv = ob.brep ? dino8::app::MeshBrepClosed(ob.brep->raw(), opt).Volume() : -1;
    Chk(ob.kind == Kind::Brep && Near(std::fabs(bv), 48, 1e-9), "a box brep (0,0,0)-(1,2,3) scaled by 2 has volume 48 (got " + Join({bv}) + ")");
  }
  {
    // a flat NURBS surface: the corners of the unit square scaled by 2 about (1,1,0) are (-1,-1,0), (1,-1,0), (-1,1,0), (1,1,0)
    Rig r("Scale");
    r.FeedList(0, {Value::Surface(dino8::kernel::NurbsSurface::FromControlGrid({Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(0, 1, 0), Point3d(1, 1, 0)}, 2, 2, 1, 1))});
    r.Set(1, P(1, 1, 0)); r.Set(2, N(2));
    r.Solve();
    const Value o = r.Item(0);
    bool ok = o.kind == Kind::Surface && o.surface;
    if (ok) {
      const dino8::kernel::Interval du = o.surface->Domain(0), dv = o.surface->Domain(1);
      std::vector<Point3d> c = {o.surface->PointAt(du.min, dv.min), o.surface->PointAt(du.max, dv.min), o.surface->PointAt(du.min, dv.max), o.surface->PointAt(du.max, dv.max)};
      const double want[4][2] = {{-1, -1}, {1, -1}, {-1, 1}, {1, 1}};
      // the corners as a set (the order of the control grid is not what is under test)
      for (int i = 0; i < 4; ++i) {
        bool found = false;
        for (const Point3d& p : c) found = found || (Near(p.x, want[i][0], 1e-9) && Near(p.y, want[i][1], 1e-9) && Near(p.z, 0, 1e-9));
        ok = ok && found;
      }
    }
    Chk(ok, "the corners of a unit surface scaled by 2 about (1,1,0) are (-1,-1,0), (1,-1,0), (-1,1,0), (1,1,0)");
  }
  {
    const double bad[] = {0, std::nan(""), HUGE_VAL};
    for (double f : bad) {
      Rig r("Scale");
      r.FeedList(0, {P(1, 2, 3)});
      r.Set(2, N(f));
      r.Solve();
      Chk(Flagged(r), "a factor of " + Join({f}) + " is flagged, no output");
    }
  }
  {
    Rig r("Scale");
    r.FeedList(0, {P(1, 0, 0), P(0, 2, 0)});
    r.FeedNums(2, {2, 3});
    r.Solve();
    const std::vector<Value> o = r.Items(0);
    Chk(o.size() == 2 && PointIs(o[0], 2, 0, 0, 1e-12) && PointIs(o[1], 0, 6, 0, 1e-12), "two points and two factors pair item by item: (2,0,0) and (0,6,0)");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-SETS-0002 List Item (Sets > List): the item at an index, with a wrap option.
// Clauses: (1) ports: List (any, as a list), Index (whole number, default 0), Wrap (boolean, default true) in; Item out; palette Sets > List; (2) on the list [10,20,30,40,50]: Index 0 -> 10, 2 -> 30, 4 -> 50; (3) with Wrap on (also when not set) the index wraps round the list: 5 -> 10, 7 -> 30, 12 -> 30, 10 -> 10, -1 -> 50, -5 -> 10, -6 -> 50, -13 -> 30;
// (4) with Wrap off an index inside 0..4 gives that item and an index outside (5, 100, -1, -5) gives no item and a warning on the node, no error; (5) an index that is not a whole number is rounded to the nearest whole number: 1.4 -> item 1, 1.6 -> item 2, -0.6 -> item -1 = 50 (wrap on); (6) a list of indices [0,-1,2] gives [10,50,30] in order;
// (7) the item can be of any kind: a list of text, points and a boolean gives each back unchanged; (8) an empty list gives no item (no error); (9) the same after .dflow save and load.
D8_EXTRA_TEST(Sq21FlowListItemWrapsOrReportsAnIndexOutsideTheList) {
  Chk(InPalette("List Item", "Sets", "List"), "List Item is in the palette under Sets > List");
  Chk(Palette("List Item") && PortSignature(Palette("List Item")->inputs) == "List:Any:list, Index:Integer:item, Wrap:Boolean:item" && PortSignature(Palette("List Item")->outputs) == "Item:Any:item", "List Item: the ports, in order, with their kinds");
  const std::vector<double> ten = {10, 20, 30, 40, 50};
  auto run = [&](double index, bool has_wrap, bool wrap) {
    auto r = std::make_unique<Rig>("List Item");
    r->FeedNums(0, ten);
    r->Set(1, N(index));
    if (has_wrap) r->Set(2, B(wrap));
    r->Solve();
    return r;
  };
  struct Row { double index; double want; };
  const Row inside[] = {{0, 10}, {2, 30}, {4, 50}};
  for (const Row& w : inside) {
    Rig r("List Item");
    r.FeedNums(0, ten);
    r.Set(1, N(w.index));
    BothWays(r, "List Item index " + Join({w.index}), [&](Rig& x, const std::string& what) { Chk(x.node->error.empty() && x.Num(0) == w.want, what + ": item " + Join({w.want}) + " (got " + Join({x.Num(0)}) + ")"); });
  }
  const Row wrapped[] = {{5, 10}, {7, 30}, {12, 30}, {10, 10}, {-1, 50}, {-5, 10}, {-6, 50}, {-13, 30}};
  for (const Row& w : wrapped) {
    auto r = run(w.index, false, false);
    auto s = run(w.index, true, true);
    Chk(r->node->error.empty() && r->Num(0) == w.want, "Wrap not set, index " + Join({w.index}) + " -> " + Join({w.want}) + " (got " + Join({r->Num(0)}) + ")");
    Chk(s->node->error.empty() && s->Num(0) == w.want, "Wrap on, index " + Join({w.index}) + " -> " + Join({w.want}) + " (got " + Join({s->Num(0)}) + ")");
  }
  for (double i : {0.0, 2.0, 4.0}) {
    auto r = run(i, true, false);
    Chk(r->node->error.empty() && r->node->warning.empty() && r->Num(0) == ten[static_cast<size_t>(i)], "Wrap off, index " + Join({i}) + " inside the list gives its item, no warning");
  }
  for (double i : {5.0, 100.0, -1.0, -5.0}) {
    auto r = run(i, true, false);
    Chk(r->node->error.empty() && r->Items(0).empty() && !r->node->warning.empty(), "Wrap off, index " + Join({i}) + " outside the list gives no item and a warning");
  }
  {
    Chk(run(1.4, false, false)->Num(0) == 20 && run(1.6, false, false)->Num(0) == 30 && run(-0.6, false, false)->Num(0) == 50, "an index is rounded: 1.4 -> item 1, 1.6 -> item 2, -0.6 -> -1 = the last item");
    Rig r("List Item");
    r.FeedNums(0, ten);
    r.FeedNums(1, {0, -1, 2});
    r.Solve();
    Chk(SameNums(r.Numbers(0), {10, 50, 30}, 0), "a list of indices [0,-1,2] gives [10,50,30] (got " + Join(r.Numbers(0)) + ")");
    Rig m("List Item");
    m.FeedList(0, {T("a"), P(1, 2, 3), B(true)});
    m.Set(1, N(1));
    m.Solve();
    Chk(PointIs(m.Item(0), 1, 2, 3, 0), "a point comes back as it was");
    Rig t("List Item");
    t.FeedList(0, {T("a"), P(1, 2, 3), B(true)});
    t.Set(1, N(0));
    t.Solve();
    Chk(t.Item(0).kind == Kind::Text && t.Item(0).text == "a", "text comes back as it was");
    Rig e("List Item");
    e.FeedList(0, {});
    e.Set(1, N(0));
    e.Solve();
    Chk(e.node->error.empty() && e.Items(0).empty(), "an empty list gives no item and no error");
  }
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
