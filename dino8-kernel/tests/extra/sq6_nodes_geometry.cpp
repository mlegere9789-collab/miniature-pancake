// Squad "nodes", Grasshopper Curve / Surface components: Control Points, Is Planar, Dash Pattern, Box Rectangle, Center Box. One test per
// Register row. Each test builds a real Flow graph around the component, feeds it geometry built here directly with OpenNURBS from known
// numbers, solves it, saves it to .dflow text, reloads it, solves again and compares BOTH results with values worked out by hand.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <cmath>
#include <string>
#include <vector>

#include "flow/FlowBlenderCommon.h"
#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;

constexpr double kPiDigits = 3.14159265358979323846;

dino8::kernel::NurbsCurve CurveOf(const ON_NurbsCurve& nc) {
  dino8::kernel::NurbsCurve c;
  c.raw() = nc;
  return c;
}
dino8::kernel::NurbsSurface SurfaceOf(const ON_NurbsSurface& ns) {
  dino8::kernel::NurbsSurface s;
  s.raw() = ns;
  return s;
}
// A bilinear patch over [0,1]^2 with the four corner points z(0,0), z(1,0), z(0,1), z(1,1) (x = u, y = v).
const ON_NurbsCurve* RawCurve(const Value& v) { return v.kind == Kind::Curve && v.curve ? &v.curve->raw() : nullptr; }
dino8::kernel::NurbsSurface Patch(double z00, double z10, double z01, double z11) {
  ON_NurbsSurface ns(3, false, 2, 2, 2, 2);
  ns.MakeClampedUniformKnotVector(0, 1.0);
  ns.MakeClampedUniformKnotVector(1, 1.0);
  ns.SetCV(0, 0, ON_3dPoint(0, 0, z00));
  ns.SetCV(1, 0, ON_3dPoint(1, 0, z10));
  ns.SetCV(0, 1, ON_3dPoint(0, 1, z01));
  ns.SetCV(1, 1, ON_3dPoint(1, 1, z11));
  return SurfaceOf(ns);
}
double Dist(const Point3d& a, const ON_3dPoint& b) { return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z)); }

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-CURVE-0002 Control Points (Curve > Analysis): Control points, weights and knots of a curve.
// Oracle: the numbers the curve is built from here (nothing is read from the component). A cubic curve with 5 control points
// (0,0,0) (1,2,0) (3,3,1) (5,1,2) (6,0,0), unit weights, knot vector [0,0,0,1,2,2,2] (n + p - 1 = 5 + 3 - 1 = 7 knots).
// A rational quadratic quarter circle: control points (1,0,0) (1,1,0) (0,1,0), weights 1, sqrt(1/2), 1 (the middle point is the corner of the
// tangent triangle; the curve passes through (sqrt(1/2), sqrt(1/2), 0)), knots [0,0,1,1] (3 + 2 - 1 = 4). The control points of a rational curve
// are positions (the middle one is (1,1,0), not the weighted (0.7071, 0.7071, 0)).
D8_EXTRA_TEST(Sq6NodesControlPointsWeightsKnots) {
  Chk(InPalette("Control Points", "Curve", "Analysis"), "Control Points is in the palette under Curve > Analysis");
  {
    ON_NurbsCurve nc(3, false, 4, 5);
    const double k[7] = {0, 0, 0, 1, 2, 2, 2};
    for (int i = 0; i < 7; ++i) nc.SetKnot(i, k[i]);
    const double cv[5][3] = {{0, 0, 0}, {1, 2, 0}, {3, 3, 1}, {5, 1, 2}, {6, 0, 0}};
    for (int i = 0; i < 5; ++i) nc.SetCV(i, ON_3dPoint(cv[i][0], cv[i][1], cv[i][2]));
    Rig r("Control Points");
    r.Feed(0, L({Value::Curve(CurveOf(nc))}));
    BothWays(r, "Control Points cubic", [&](Rig& x, const std::string& w) {
      const std::vector<Value> pts = x.Items(0);
      bool ok = pts.size() == 5;
      for (size_t i = 0; ok && i < 5; ++i) ok = PointIs(pts[i], cv[i][0], cv[i][1], cv[i][2]);
      Chk(ok, w + ": the five control points");
      Chk(SameNums(x.Numbers(1), {1, 1, 1, 1, 1}, 0.0), w + ": weights are all 1: " + Join(x.Numbers(1)));
      Chk(SameNums(x.Numbers(2), {0, 0, 0, 1, 2, 2, 2}, 0.0), w + ": knots [0,0,0,1,2,2,2]: " + Join(x.Numbers(2)));
    });
  }
  {
    const double wm = std::sqrt(0.5);
    ON_NurbsCurve nc(3, true, 3, 3);
    nc.SetKnot(0, 0); nc.SetKnot(1, 0); nc.SetKnot(2, 1); nc.SetKnot(3, 1);
    nc.SetCV(0, ON_4dPoint(1, 0, 0, 1));
    nc.SetCV(1, ON_4dPoint(1 * wm, 1 * wm, 0, wm));  // homogeneous: position (1,1,0), weight sqrt(1/2)
    nc.SetCV(2, ON_4dPoint(0, 1, 0, 1));
    // the construction really is the quarter circle: the point at parameter 0.5 is at 45 degrees on the unit circle
    const ON_3dPoint mid = nc.PointAt(0.5);
    Chk(Near(mid.x, wm, 1e-12) && Near(mid.y, wm, 1e-12), "the test's own quarter circle passes through (sqrt(1/2), sqrt(1/2), 0)");
    Rig r("Control Points");
    r.Feed(0, L({Value::Curve(CurveOf(nc))}));
    BothWays(r, "Control Points rational", [&](Rig& x, const std::string& w) {
      const std::vector<Value> pts = x.Items(0);
      Chk(pts.size() == 3 && PointIs(pts[0], 1, 0, 0) && PointIs(pts[1], 1, 1, 0) && PointIs(pts[2], 0, 1, 0), w + ": control points (1,0,0) (1,1,0) (0,1,0)");
      Chk(SameNums(x.Numbers(1), {1, wm, 1}, 1e-12), w + ": weights 1, sqrt(1/2), 1: " + Join(x.Numbers(1)));
      Chk(SameNums(x.Numbers(2), {0, 0, 1, 1}, 0.0), w + ": knots [0,0,1,1]: " + Join(x.Numbers(2)));
    });
  }
  Rig none("Control Points");
  none.Solve();
  Chk(none.Out(0).ItemCount() == 0 && none.Out(1).ItemCount() == 0 && none.Out(2).ItemCount() == 0, "no curve gives no points, weights or knots");
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-SURFACE-0012 Is Planar (Surface > Analysis): Planar surface test.
// Oracle: a surface is planar when one plane lies within the tolerance of every point.
//  Bilinear patch with corner heights z = x + y (0, 1, 1, 2) is part of the plane x + y - z = 0: planar, with a normal parallel to
//   (-1,-1,1)/sqrt 3 and a plane through the origin point (0,0,0) of the patch.
//  Corner heights (0, 0, 0, 1) give z = x*y, a saddle: not planar. A near-flat patch (0, 0, 0, 1e-4) is planar at tolerance 1e-3 and not at 1e-9
//   (its largest distance from any plane is about 1e-5).
//  A cylinder of radius 1 and height 2 is not planar. The surface of a Plane Surface component (plane origin (1,2,3), sizes 4 by 5) is planar with
//   normal +z through z = 3, wired into Is Planar in the same graph.
D8_EXTRA_TEST(Sq6NodesIsPlanarSurfaceTest) {
  Chk(InPalette("Is Planar", "Surface", "Analysis"), "Is Planar is in the palette under Surface > Analysis");
  const double s3 = std::sqrt(3.0);
  {
    Rig r("Is Planar");
    r.Feed(0, L({Value::Surface(Patch(0, 1, 1, 2))}));
    BothWays(r, "Is Planar tilted patch", [&](Rig& x, const std::string& w) {
      Chk(x.Items(0).size() == 1 && x.Items(0)[0].kind == Kind::Boolean && x.Items(0)[0].num == 1, w + ": the patch z = x + y is planar");
      const std::vector<Value> pl = x.Items(1);
      Chk(pl.size() == 1, w + ": a plane comes out");
      if (pl.size() != 1) return;
      const Plane& p = pl[0].plane;
      const Vector3d n = p.Normal();
      const double nl = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
      const double dot = (-n.x - n.y + n.z) / (nl * s3);
      Chk(Near(std::fabs(dot), 1.0, 1e-9), w + ": the plane's normal is parallel to (-1,-1,1)/sqrt 3");
      // H7: and it points along the surface normal Su x Sv = (1,0,1) x (0,1,1) = (-1,-1,1), not against it
      Chk(Near(dot, 1.0, 1e-9), w + ": the plane's normal points along the surface normal (-1,-1,1)/sqrt 3");
      const double off = (p.origin.x + p.origin.y - p.origin.z) / s3;  // distance of the plane's origin from x + y - z = 0
      Chk(Near(off, 0, 1e-9), w + ": the plane lies in x + y - z = 0");
    });
  }
  {
    Rig r("Is Planar");
    r.Feed(0, L({Value::Surface(Patch(0, 0, 0, 1))}));
    BothWays(r, "Is Planar saddle", [&](Rig& x, const std::string& w) {
      Chk(x.Items(0).size() == 1 && x.Items(0)[0].num == 0, w + ": the saddle z = x*y is not planar");
      Chk(x.Out(1).ItemCount() == 0, w + ": and gives no plane");
    });
  }
  {
    Rig r("Is Planar");
    r.Feed(0, L({Value::Surface(Patch(0, 0, 0, 1e-4))}));
    r.Set(1, N(1e-3));
    r.Solve();
    Chk(r.Items(0).size() == 1 && r.Items(0)[0].num == 1, "a patch 1e-4 off flat is planar at tolerance 1e-3");
    r.Set(1, N(1e-9));
    r.Solve();
    Chk(r.Items(0).size() == 1 && r.Items(0)[0].num == 0, "the same patch is not planar at tolerance 1e-9");
    // H7 hardening. The default tolerance is 1e-6: the patch 1e-4 off flat is NOT planar with no tolerance typed, while a patch 1e-8 off flat is.
    Rig d("Is Planar");
    d.Feed(0, L({Value::Surface(Patch(0, 0, 0, 1e-4))}));
    d.Solve();
    Chk(d.Items(0).size() == 1 && d.Items(0)[0].num == 0, "with the default tolerance (1e-6) a patch 1e-4 off flat is not planar");
    Rig d2("Is Planar");
    d2.Feed(0, L({Value::Surface(Patch(0, 0, 0, 1e-8))}));
    d2.Solve();
    Chk(d2.Items(0).size() == 1 && d2.Items(0)[0].num == 1, "with the default tolerance (1e-6) a patch 1e-8 off flat is planar");
  }
  {
    ON_Cylinder cyl(ON_Circle(ON_Plane::World_xy, 1.0), 2.0);
    ON_RevSurface* rev = cyl.RevSurfaceForm();
    ON_NurbsSurface ns;
    const bool ok = rev && rev->GetNurbForm(ns) > 0;
    delete rev;
    Chk(ok, "the test's cylinder surface exists");
    Rig r("Is Planar");
    r.Feed(0, L({Value::Surface(SurfaceOf(ns))}));
    r.Solve();
    Chk(r.Items(0).size() == 1 && r.Items(0)[0].num == 0, "a cylinder is not planar");
  }
  {
    Rig r("Is Planar");
    Plane pl;
    pl.origin = Point3d(1, 2, 3);
    Node* ps = r.g.Add("Plane Surface", -250, 0);
    ps->inputs[0].user_value = Value::PlaneV(pl);
    ps->inputs[0].has_user_value = true;
    ps->inputs[1].user_value = N(4); ps->inputs[1].has_user_value = true;
    ps->inputs[2].user_value = N(5); ps->inputs[2].has_user_value = true;
    Chk(r.g.Connect(ps->id, 0, r.node->id, 0), "Plane Surface is wired into Is Planar");
    BothWays(r, "Is Planar of a Plane Surface component", [&](Rig& x, const std::string& w) {
      Chk(x.Items(0).size() == 1 && x.Items(0)[0].num == 1, w + ": a plane surface is planar");
      const std::vector<Value> pv = x.Items(1);
      Chk(pv.size() == 1 && Near(std::fabs(pv[0].plane.Normal().z), 1.0, 1e-9) && Near(pv[0].plane.origin.z, 3.0, 1e-9), w + ": the plane has a vertical normal and passes through z = 3");
      // H7: the plane's normal is the surface's own normal (OpenNURBS NormalAt on the Plane Surface component's surface), not its opposite
      const Node* psn = nullptr;
      for (auto& nd : x.g.Nodes()) if (nd->type == "Plane Surface") psn = nd.get();
      const Value* sv = psn ? psn->outputs[0].data.First() : nullptr;
      if (pv.size() == 1 && sv && sv->surface) {
        const ON_3dVector sn = sv->surface->raw().NormalAt(0.5, 0.5);
        const Vector3d pn = pv[0].plane.Normal();
        const double pl_len = std::sqrt(pn.x * pn.x + pn.y * pn.y + pn.z * pn.z);
        Chk(Near((pn.x * sn.x + pn.y * sn.y + pn.z * sn.z) / pl_len, 1.0, 1e-9), w + ": the plane's normal equals the surface normal");
      } else {
        Chk(false, w + ": the Plane Surface component's surface is available for the comparison");
      }
    });
  }
  Rig bad("Is Planar");
  bad.Set(0, N(1));
  bad.Solve();
  Chk(!bad.node->error.empty() && bad.Out(0).ItemCount() == 0, "something that is not a surface is flagged");
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-CURVE-0037 Dash Pattern (Curve > Division): Apply a dash pattern to a curve.
// Oracle: lay the pattern (dash, gap, dash, gap, ...) along the curve's length from its start and cut off the part past the end.
//  Line (0,0,0)-(10,0,0), pattern [2,1]: dashes [0,2] [3,5] [6,8] [9,10] (the last one is cut short, length 1).
//  Pattern [2] (odd count: dash 2, gap 2): [0,2] [4,6] [8,10].  Pattern [1,1,3,0.5]: [0,1] [2,5] [5.5,6.5] [7.5,10] (the last dash 7.5..10.5 is cut at 10).
//  Quarter circle of radius 5 about the origin from (5,0,0) to (0,5,0) (length 5*pi/2 = 7.853981633974483), pattern [3,1]: dash 0..3 and dash 4..7,
//  and the gap 7..8 reaches past the end. A point at arc length s is (5 cos(s/5), 5 sin(s/5), 0): the dashes run from s = 0 to 3 and 4 to 7.
// A negative length, an empty pattern and a pattern whose dashes all have length 0 are flagged; no output.
D8_EXTRA_TEST(Sq6NodesDashPatternAlongLength) {
  Chk(InPalette("Dash Pattern", "Curve", "Division"), "Dash Pattern is in the palette under Curve > Division");
  ON_NurbsCurve line;
  ON_LineCurve(ON_3dPoint(0, 0, 0), ON_3dPoint(10, 0, 0)).GetNurbForm(line);
  struct Seg { double a, b; };
  auto check_line = [&](const std::vector<double>& pattern, const std::vector<Seg>& want, const std::string& what) {
    Rig r("Dash Pattern");
    r.Feed(0, L({Value::Curve(CurveOf(line))}));
    r.FeedNums(1, pattern);
    BothWays(r, what, [&](Rig& x, const std::string& w) {
      const std::vector<Value> d = x.Items(0);
      bool ok = d.size() == want.size();
      for (size_t i = 0; ok && i < d.size(); ++i) {
        const ON_NurbsCurve* nc = RawCurve(d[i]);
        if (!nc) { ok = false; break; }
        const ON_3dPoint a = nc->PointAt(nc->Domain().Min()), b = nc->PointAt(nc->Domain().Max());
        ok = Near(a.x, want[i].a, 1e-9) && Near(b.x, want[i].b, 1e-9) && Near(a.y, 0, 1e-9) && Near(b.y, 0, 1e-9);
      }
      Chk(ok, w + ": " + std::to_string(want.size()) + " dashes with the expected end points (got " + std::to_string(d.size()) + ")");
    });
  };
  check_line({2, 1}, {{0, 2}, {3, 5}, {6, 8}, {9, 10}}, "Dash Pattern [2,1]");
  check_line({2}, {{0, 2}, {4, 6}, {8, 10}}, "Dash Pattern [2]");
  check_line({1, 1, 3, 0.5}, {{0, 1}, {2, 5}, {5.5, 6.5}, {7.5, 10}}, "Dash Pattern [1,1,3,0.5]");
  // H7 hardening. Zero lengths are allowed in a pattern as long as some dash is longer than 0:
  //  [2,0]: dash 2, gap 0, dash 2, ... gives five touching dashes [0,2] [2,4] [4,6] [6,8] [8,10];
  //  [0,3,2,1]: the first dash has length 0 (no dash), gap 3, dash 2 at [3,5], gap 1, a zero dash, gap 3 (to 9), dash 2 cut at the end: [3,5] [9,10];
  //  a three-element odd pattern [1,2,3] repeats twice over (dash 1, gap 2, dash 3, gap 1, dash 2, gap 3): [0,1] [3,6] [7,9].
  check_line({2, 0}, {{0, 2}, {2, 4}, {4, 6}, {6, 8}, {8, 10}}, "Dash Pattern [2,0] (a zero gap)");
  check_line({0, 3, 2, 1}, {{3, 5}, {9, 10}}, "Dash Pattern [0,3,2,1] (zero dashes are skipped)");
  check_line({1, 2, 3}, {{0, 1}, {3, 6}, {7, 9}}, "Dash Pattern [1,2,3] (odd pattern of three)");
  {
    ON_NurbsCurve arc;
    ON_Arc(ON_Circle(ON_Plane::World_xy, 5.0), ON_Interval(0, kPiDigits / 2)).GetNurbForm(arc);
    Rig r("Dash Pattern");
    r.Feed(0, L({Value::Curve(CurveOf(arc))}));
    r.FeedNums(1, {3, 1});
    BothWays(r, "Dash Pattern quarter circle", [&](Rig& x, const std::string& w) {
      const std::vector<Value> d = x.Items(0);
      Chk(d.size() == 2, w + ": two dashes (the gap 7..8 reaches past the end of the 7.854 long arc)");
      if (d.size() != 2) return;
      const double s0[2] = {0, 4}, s1[2] = {3, 7};
      for (int i = 0; i < 2; ++i) {
        const ON_NurbsCurve* ncp = RawCurve(d[static_cast<size_t>(i)]);
        if (!ncp) { Chk(false, w + ": dash " + std::to_string(i) + " is a curve"); continue; }
        const ON_NurbsCurve& nc = *ncp;
        const ON_3dPoint a = nc.PointAt(nc.Domain().Min()), b = nc.PointAt(nc.Domain().Max());
        Chk(Near(a.x, 5 * std::cos(s0[i] / 5), 1e-9) && Near(a.y, 5 * std::sin(s0[i] / 5), 1e-9) && Near(b.x, 5 * std::cos(s1[i] / 5), 1e-9) && Near(b.y, 5 * std::sin(s1[i] / 5), 1e-9),
            w + ": dash " + std::to_string(i) + " runs from arc length " + std::to_string(s0[i]) + " to " + std::to_string(s1[i]));
        Chk(Near(d[static_cast<size_t>(i)].curve ? d[static_cast<size_t>(i)].curve->LengthToTolerance(1e-12) : -1.0, 3.0, 1e-9), w + ": dash " + std::to_string(i) + " is 3 long");
        // H7 hardening. Inside the dash: 9 points along the dash all lie on the circle of radius 5 (a straight chord would not) with an angle between the
        // dash's end angles s0/5 and s1/5, increasing along the dash.
        double last_ang = s0[i] / 5 - 1e-9;
        bool on_circle = true;
        for (int k = 0; k <= 8; ++k) {
          const ON_3dPoint q = nc.PointAt(nc.Domain().ParameterAt(k / 8.0));
          const double ang = std::atan2(q.y, q.x);
          on_circle = on_circle && Near(std::sqrt(q.x * q.x + q.y * q.y), 5.0, 1e-9) && Near(q.z, 0, 1e-9) && ang >= last_ang - 1e-12 && ang >= s0[i] / 5 - 1e-9 && ang <= s1[i] / 5 + 1e-9;
          last_ang = ang;
        }
        Chk(on_circle, w + ": dash " + std::to_string(i) + " follows the circle of radius 5 between its end angles");
      }
    });
  }
  const std::vector<std::vector<double>> bad = {{2, -1}, {}, {0, 3}, {0}, {0, 0, 0}, {-1}, {1, 1, -0.5}};
  for (const auto& pat : bad) {
    Rig r("Dash Pattern");
    r.Feed(0, L({Value::Curve(CurveOf(line))}));
    r.FeedNums(1, pat);
    r.Solve();
    Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0, "the pattern " + Join(pat) + " is flagged and gives no dashes");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-SURFACE-0051 Box Rectangle (Surface > Primitive): Box from rectangle and height.
// Oracle: the prism over the rectangle: volume = area * height, surface area = 2 * area + perimeter * height, a closed solid.
//  Rectangle (0,0,0) (4,0,0) (4,3,0) (0,3,0), height 2: volume 24, area 2*12 + 14*2 = 52, bounding box [0,4] x [0,3] x [0,2].
//  Height -2 goes to the other side: bounding box z in [-2, 0], the same volume.
//  Tilted rectangle (0,0,0) (4,0,0) (4,3,4) (0,3,4) (sides 4 and 5, area 20, normal (4,0,0)x(0,3,4) = (0,-16,12) -> (0,-0.8,0.6)), height 2:
//  volume 40; the lid is the base moved by (0,-1.6,1.2): bounding box [0,4] x [-1.6,3] x [0,5.2].
// An open polyline, a non-planar loop and a height of 0 are flagged: no box.
D8_EXTRA_TEST(Sq6NodesBoxRectangleExtrudesRectangle) {
  Chk(InPalette("Box Rectangle", "Surface", "Primitive"), "Box Rectangle is in the palette under Surface > Primitive");
  auto box = [&](const std::vector<Point3d>& corners, double h, double vol, double area, const Point3d& lo, const Point3d& hi, const std::string& what) {
    Rig r("Box Rectangle");
    r.Feed(0, L({Value::Curve(bl::PolyCurve(corners, true))}));
    r.Set(1, N(h));
    BothWays(r, what, [&](Rig& x, const std::string& w) {
      const std::vector<Value> b = x.Items(0);
      Chk(b.size() == 1 && b[0].kind == Kind::Brep && b[0].brep, w + ": a Brep comes out");
      if (b.size() != 1 || !b[0].brep) return;
      Chk(b[0].brep->raw().IsSolid(), w + ": it is a closed solid");
      Chk(Near(std::fabs(b[0].brep->Volume()), vol, 1e-9), w + ": volume " + std::to_string(vol));
      if (area > 0) Chk(Near(b[0].brep->Area(), area, 1e-9), w + ": surface area " + std::to_string(area));
      const dino8::kernel::BoundingBox bb = b[0].brep->GetTightBoundingBox();
      Chk(Near(bb.min.x, lo.x, 1e-9) && Near(bb.min.y, lo.y, 1e-9) && Near(bb.min.z, lo.z, 1e-9) && Near(bb.max.x, hi.x, 1e-9) &&
              Near(bb.max.y, hi.y, 1e-9) && Near(bb.max.z, hi.z, 1e-9),
          w + ": bounding box as worked by hand");
    });
  };
  const std::vector<Point3d> flat = {Point3d(0, 0, 0), Point3d(4, 0, 0), Point3d(4, 3, 0), Point3d(0, 3, 0)};
  // H7 hardening. The prism goes along the RIGHT-HAND normal of the corner order: the same rectangle with its corners clockwise seen from +z (normal -z) and
  // height 2 goes down: bounding box z in [-2, 0], same volume 24 and area 52. Any closed planar curve gives the prism over it: the triangle (0,0,0) (4,0,0)
  // (0,3,0) (area 6, perimeter 4 + 3 + 5 = 12) with height 2 has volume 12 and surface area 2*6 + 12*2 = 36. A height of 0.001 gives the volume 12 * 0.001.
  box({Point3d(0, 0, 0), Point3d(0, 3, 0), Point3d(4, 3, 0), Point3d(4, 0, 0)}, 2, 24, 52, Point3d(0, 0, -2), Point3d(4, 3, 0), "Box Rectangle clockwise corners");
  box({Point3d(0, 0, 0), Point3d(4, 0, 0), Point3d(0, 3, 0)}, 2, 12, 36, Point3d(0, 0, 0), Point3d(4, 3, 2), "Box Rectangle triangle");
  box(flat, 0.001, 0.012, 0, Point3d(0, 0, 0), Point3d(4, 3, 0.001), "Box Rectangle height 0.001");
  box(flat, 2, 24, 52, Point3d(0, 0, 0), Point3d(4, 3, 2), "Box Rectangle flat");
  box(flat, -2, 24, 52, Point3d(0, 0, -2), Point3d(4, 3, 0), "Box Rectangle negative height");
  box({Point3d(0, 0, 0), Point3d(4, 0, 0), Point3d(4, 3, 4), Point3d(0, 3, 4)}, 2, 40, 0, Point3d(0, -1.6, 0), Point3d(4, 3, 5.2), "Box Rectangle tilted");
  {
    Rig r("Box Rectangle");
    r.Feed(0, L({Value::Curve(bl::PolyCurve({Point3d(0, 0, 0), Point3d(4, 0, 0), Point3d(4, 3, 0)}, false))}));
    r.Solve();
    Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0, "an open polyline is flagged");
    Chk(r.node->error.find("closed planar") != std::string::npos, "the open polyline's message says the curve must be closed and planar: " + r.node->error);
    Rig z("Box Rectangle");
    z.Feed(0, L({Value::Curve(bl::PolyCurve(flat, true))}));
    z.Set(1, N(0));
    z.Solve();
    Chk(!z.node->error.empty() && z.Out(0).ItemCount() == 0, "a height of 0 is flagged");
    Chk(z.node->error.find("height") != std::string::npos, "the height-0 message names the height: " + z.node->error);
    Rig np("Box Rectangle");
    np.Feed(0, L({Value::Curve(bl::PolyCurve({Point3d(0, 0, 0), Point3d(4, 0, 0), Point3d(4, 3, 1), Point3d(0, 3, 0)}, true))}));
    np.Solve();
    Chk(!np.node->error.empty() && np.Out(0).ItemCount() == 0, "a loop that is not flat is flagged");
    Chk(np.node->error.find("closed planar") != std::string::npos, "the non-flat loop's message says the curve must be closed and planar: " + np.node->error);
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-SURFACE-0048 Center Box (Surface > Primitive): Box from plane and sizes about center.
// Oracle: a box of X Size by Y Size by Z Size whose centre is the plane origin, edges along the plane axes: volume X*Y*Z,
// surface area 2(XY + XZ + YZ), bounding box origin +- half sizes in the plane's own frame.
//  XY plane at (1,2,3), sizes 4, 6, 8: volume 192, area 2(24 + 32 + 48) = 208, bounding box [-1,3] x [-1,5] x [-1,7].
//  Plane turned 45 degrees about Z (X (s,s,0), Y (-s,s,0), s = sqrt(1/2)) at the origin, sizes 2, 2, 2: a cube, volume 8, area 24;
//  the turned square of side 2 spans +-sqrt 2 in x and y, so the bounding box is [-sqrt 2, sqrt 2]^2 x [-1, 1].
// A size of 0 or less is flagged: no box.
D8_EXTRA_TEST(Sq6NodesCenterBoxAboutPlaneOrigin) {
  Chk(InPalette("Center Box", "Surface", "Primitive"), "Center Box is in the palette under Surface > Primitive");
  const double s = std::sqrt(0.5);
  auto run = [&](const Plane& pl, double sx, double sy, double sz, double vol, double area, const Point3d& lo, const Point3d& hi, const std::string& what) {
    const Point3d origin = pl.origin;
    Rig r("Center Box");
    r.Set(0, Value::PlaneV(pl));
    r.Set(1, N(sx)); r.Set(2, N(sy)); r.Set(3, N(sz));
    BothWays(r, what, [&](Rig& x, const std::string& w) {
      const std::vector<Value> b = x.Items(0);
      Chk(b.size() == 1 && b[0].kind == Kind::Brep && b[0].brep, w + ": a Brep comes out");
      if (b.size() != 1 || !b[0].brep) return;
      Chk(b[0].brep->raw().IsSolid(), w + ": it is a closed solid");
      // H7: every face's own normal (OpenNURBS, face orientation included) points away from the box centre (the plane's origin)
      {
        bool outward = b[0].brep->raw().m_F.Count() >= 1;
        for (int f = 0; outward && f < b[0].brep->raw().m_F.Count(); ++f) {
          const ON_BrepFace& face = b[0].brep->raw().m_F[f];
          const ON_Interval du = face.Domain(0), dv = face.Domain(1);
          ON_3dPoint pt;
          ON_3dVector nrm;
          if (!face.EvNormal(du.ParameterAt(0.5), dv.ParameterAt(0.5), pt, nrm)) { outward = false; break; }
          outward = nrm.x * (pt.x - origin.x) + nrm.y * (pt.y - origin.y) + nrm.z * (pt.z - origin.z) > 0;
        }
        Chk(outward, w + ": every face of the Brep has its normal pointing away from the box centre");
      }
      Chk(Near(b[0].brep->Volume(), vol, 1e-9) && Near(b[0].brep->Area(), area, 1e-9), w + ": volume " + std::to_string(vol) + " and surface area " + std::to_string(area));
      const dino8::kernel::BoundingBox bb = b[0].brep->GetTightBoundingBox();
      Chk(Near(bb.min.x, lo.x, 1e-9) && Near(bb.min.y, lo.y, 1e-9) && Near(bb.min.z, lo.z, 1e-9) && Near(bb.max.x, hi.x, 1e-9) &&
              Near(bb.max.y, hi.y, 1e-9) && Near(bb.max.z, hi.z, 1e-9),
          w + ": bounding box as worked by hand");
    });
  };
  Plane at;
  at.origin = Point3d(1, 2, 3);
  run(at, 4, 6, 8, 192, 208, Point3d(-1, -1, -1), Point3d(3, 5, 7), "Center Box axis-aligned");
  {
    // H7 hardening. A plane TILTED about X by 30 degrees and away from the world origin: X (1,0,0), Y (0, cos 30, sin 30), normal X x Y = (0, -sin 30, cos 30)
    // = (0,-1/2, sqrt3/2), origin (1,2,3), sizes 4, 6, 8 (half sizes 2, 3, 4): volume 192, area 208. A box's bounding box half extent along a world axis is
    // |hx X_a| + |hy Y_a| + |hz N_a|: x: 2 -> [-1, 3]; y: 3 cos 30 + 4 * 1/2 = 3 sqrt3/2 + 2 = 4.598076211353316 -> [2 - that, 2 + that];
    // z: 3 sin 30 + 4 cos 30 = 3/2 + 2 sqrt 3 = 4.964101615137754 -> [3 - that, 3 + that].
    const double c30 = std::sqrt(3.0) / 2, s30 = 0.5;
    Plane tilt;
    tilt.origin = Point3d(1, 2, 3);
    tilt.x = Vector3d(1, 0, 0);
    tilt.y = Vector3d(0, c30, s30);
    const double hy = 3 * c30 + 4 * s30, hz = 3 * s30 + 4 * c30;
    run(tilt, 4, 6, 8, 192, 208, Point3d(-1, 2 - hy, 3 - hz), Point3d(3, 2 + hy, 3 + hz), "Center Box tilted about X by 30 degrees");
    // the same plane with axes of other lengths (X of length 3, Y of length 0.5): the axes are taken as directions, the sizes are real lengths
    Plane longer = tilt;
    longer.x = Vector3d(3, 0, 0);
    longer.y = Vector3d(0, c30 * 0.5, s30 * 0.5);
    run(longer, 4, 6, 8, 192, 208, Point3d(-1, 2 - hy, 3 - hz), Point3d(3, 2 + hy, 3 + hz), "Center Box with long and short plane axes");
    // sizes 1, 2, 3 tell the three axes apart in a plane turned the other way (Y down): X (1,0,0), Y (0,-1,0), normal (0,0,-1): the box is the same box.
    Plane down;
    down.origin = Point3d(0, 0, 0);
    down.y = Vector3d(0, -1, 0);
    run(down, 1, 2, 3, 6, 22, Point3d(-0.5, -1, -1.5), Point3d(0.5, 1, 1.5), "Center Box with a downward normal");
  }
  Plane turned;
  turned.x = Vector3d(s, s, 0);
  turned.y = Vector3d(-s, s, 0);
  run(turned, 2, 2, 2, 8, 24, Point3d(-std::sqrt(2.0), -std::sqrt(2.0), -1), Point3d(std::sqrt(2.0), std::sqrt(2.0), 1), "Center Box turned 45 degrees");
  const double bad[3][3] = {{0, 1, 1}, {1, -1, 1}, {1, 1, 0}};
  for (const auto& b : bad) {
    Rig r("Center Box");
    r.Set(1, N(b[0])); r.Set(2, N(b[1])); r.Set(3, N(b[2]));
    r.Solve();
    Chk(r.node->error.find("sizes above 0") != std::string::npos, "the refusal of a size of 0 or less says \"sizes above 0\": " + r.node->error);
    Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0, "sizes (" + std::to_string(b[0]) + "," + std::to_string(b[1]) + "," + std::to_string(b[2]) + ") are flagged and give no box");
  }
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
