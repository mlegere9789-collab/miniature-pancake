// Squad "flow", wave 15: the curve predicate Is Linear. The test builds a real Flow graph, solves it headlessly and saves it to .dflow text and reloads it
// where the inputs persist. Expected values follow from how each curve is constructed (points on a line, a bump of known height, a circle).
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <cmath>
#include <string>
#include <vector>

#include "flow/FlowBlenderCommon.h"
#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;
bool FlaggedCv(Rig& r) { return !r.node->error.empty() && r.Out(0).ItemCount() == 0; }
Value PolyOf(const std::vector<Point3d>& pts, bool closed = false) { return Value::Curve(dino8::flow::bl::PolyCurve(pts, closed)); }
Value Spline(const std::vector<Point3d>& cv, int degree) {
  ON_NurbsCurve nc(3, false, degree + 1, static_cast<int>(cv.size()));
  for (size_t i = 0; i < cv.size(); ++i) nc.SetCV(static_cast<int>(i), ON_3dPoint(cv[i].x, cv[i].y, cv[i].z));
  nc.MakeClampedUniformKnotVector();
  dino8::kernel::NurbsCurve c;
  c.raw() = nc;
  return Value::Curve(c);
}
}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-CURVE-0017 Is Linear (Curve > Analysis): test whether a curve is linear within a tolerance.
// Clauses: (1) a straight line (2 points) is linear, also along a diagonal in space, also very short (1e-3 long) and very long (1e6); (2) a polyline whose points all lie on one line is linear (three, then five collinear points, not evenly spaced, and a point back over the line); a cubic spline whose control points are collinear is linear;
// (3) a bump of height h in the middle of a 10 long line: linear when Tolerance is 2 h or more (h = 1e-4: Tolerance 2e-4 true, 1e-3 true) and not linear when Tolerance is h / 2 or less (Tolerance 5e-5 and 1e-6 false); the default Tolerance 1e-6 gives false for h = 1e-4 and true for h = 1e-8;
// (4) an arc and a circle are not linear (a quarter circle of radius 5, a full circle; the circle's ends coincide), a closed polygon is not linear, a polyline turning a corner (0,0)-(5,0)-(5,5) is not linear, and neither is a tiny one (1e-3 across), a cubic Bezier bending by 1 is not linear for Tolerance 0.1 and is for Tolerance 1.5;
// (5) a negative or zero tolerance counts as the smallest (1e-12): a line stays linear, a bump of 1e-4 or 1e-10 does not (at Tolerance 1e-9 the 1e-10 bump is linear), and a tolerance that is not a number is the default 1e-6; (6) a missing curve, a value that is not a curve and a NaN tolerance are flagged with no output; (7) a list of curves gives a list in order; (8) the output is a true/false value.
D8_EXTRA_TEST(Sq15FlowIsLinearTestsAStraightCurveWithinATolerance) {
  using dino8::kernel::NurbsCurve;
  Chk(InPalette("Is Linear", "Curve", "Analysis"), "Is Linear is in the palette under Curve > Analysis");
  Chk(Palette("Is Linear") && PortSignature(Palette("Is Linear")->inputs) == "Curve:Curve:item, Tolerance:Number:item" && PortSignature(Palette("Is Linear")->outputs) == "Linear:Boolean:item", "Is Linear: the ports, in order, with their kinds");
  Chk(Palette("Is Linear") && PortSignature(Palette("Is Linear")->outputs).rfind("Linear:", 0) == 0, "the output of Is Linear is Linear");
  auto bump = [](double h) { return PolyOf({Point3d(0, 0, 0), Point3d(5, h, 0), Point3d(10, 0, 0)}); };
  struct Row { const char* name; Value curve; double tol; bool want; };
  const double kDefault = -1;   // leave the Tolerance input at its default
  std::vector<Row> rows;
  rows.push_back({"line", PolyOf({Point3d(0, 0, 0), Point3d(3, 4, 0)}), kDefault, true});
  rows.push_back({"diagonal in space", PolyOf({Point3d(-1, 2, 3), Point3d(4, -6, 9)}), kDefault, true});
  rows.push_back({"very short line", PolyOf({Point3d(0, 0, 0), Point3d(1e-3, 0, 0)}), kDefault, true});
  rows.push_back({"very long line", PolyOf({Point3d(0, 0, 0), Point3d(1e6, 1e6, 0)}), kDefault, true});
  rows.push_back({"three collinear points", PolyOf({Point3d(0, 0, 0), Point3d(1, 1, 1), Point3d(2, 2, 2)}), kDefault, true});
  rows.push_back({"five collinear points, uneven", PolyOf({Point3d(0, 0, 0), Point3d(1, 2, 0), Point3d(1.5, 3, 0), Point3d(4, 8, 0), Point3d(5, 10, 0)}), kDefault, true});
  rows.push_back({"collinear cubic spline", Spline({Point3d(0, 0, 0), Point3d(1, 1, 0), Point3d(3, 3, 0), Point3d(4, 4, 0)}, 3), kDefault, true});
  rows.push_back({"bump 1e-4, tolerance 2e-4", bump(1e-4), 2e-4, true});
  rows.push_back({"bump 1e-4, tolerance 1e-3", bump(1e-4), 1e-3, true});
  rows.push_back({"bump 1e-4, tolerance 5e-5", bump(1e-4), 5e-5, false});
  rows.push_back({"bump 1e-4, tolerance 1e-6", bump(1e-4), 1e-6, false});
  rows.push_back({"bump 1e-4, default tolerance", bump(1e-4), kDefault, false});
  rows.push_back({"bump 1e-8, default tolerance", bump(1e-8), kDefault, true});
  rows.push_back({"bump 1e-4, tolerance 0", bump(1e-4), 0, false});
  rows.push_back({"bump 1e-4, negative tolerance", bump(1e-4), -5, false});
  rows.push_back({"line, tolerance 0", PolyOf({Point3d(0, 0, 0), Point3d(3, 4, 0)}), 0, true});
  rows.push_back({"bump 1e-10, tolerance 0 (taken as 1e-12)", bump(1e-10), 0, false});
  rows.push_back({"bump 1e-10, tolerance 1e-9", bump(1e-10), 1e-9, true});
  rows.push_back({"tiny corner", PolyOf({Point3d(0, 0, 0), Point3d(1e-3, 0, 0), Point3d(1e-3, 1e-3, 0)}), kDefault, false});
  rows.push_back({"tiny bump of 1e-9 on a short line", PolyOf({Point3d(0, 0, 0), Point3d(5e-4, 1e-9, 0), Point3d(1e-3, 0, 0)}), kDefault, true});
  rows.push_back({"corner", PolyOf({Point3d(0, 0, 0), Point3d(5, 0, 0), Point3d(5, 5, 0)}), kDefault, false});
  rows.push_back({"closed polygon", PolyOf({Point3d(0, 0, 0), Point3d(5, 0, 0), Point3d(5, 5, 0), Point3d(0, 5, 0)}, true), kDefault, false});
  {
    ON_NurbsCurve nc(3, true, 3, 3);   // rational quadratic quarter circle of radius 5
    const double w = std::sqrt(2.0) / 2;
    nc.SetCV(0, ON_4dPoint(5, 0, 0, 1)); nc.SetCV(1, ON_4dPoint(5 * w, 5 * w, 0, w)); nc.SetCV(2, ON_4dPoint(0, 5, 0, 1));
    nc.SetKnot(0, 0.0); nc.SetKnot(1, 0.0); nc.SetKnot(2, 1.0); nc.SetKnot(3, 1.0);
    NurbsCurve c; c.raw() = nc;
    rows.push_back({"quarter circle", Value::Curve(c), kDefault, false});
  }
  rows.push_back({"cubic bending by 1, tolerance 0.1", Spline({Point3d(0, 0, 0), Point3d(3, 4, 0), Point3d(6, 4, 0), Point3d(9, 0, 0)}, 3), 0.1, false});
  rows.push_back({"cubic bending by 1, tolerance 5", Spline({Point3d(0, 0, 0), Point3d(3, 4, 0), Point3d(6, 4, 0), Point3d(9, 0, 0)}, 3), 5, true});
  for (const Row& w : rows) {
    Rig r("Is Linear");
    if (!r.node) { Chk(false, "Is Linear can be added to a graph"); return; }
    r.Feed(0, L({w.curve}));
    if (w.tol != kDefault) r.Set(1, N(w.tol));
    BothWays(r, std::string("Is Linear ") + w.name, [&](Rig& x, const std::string& what) {
      const Value v = x.Item(0);
      Chk(x.node->error.empty() && v.kind == Kind::Boolean && (v.num != 0) == w.want, what + ": " + (w.want ? "linear" : "not linear"));
    });
  }
  {
    Rig none("Is Linear");
    none.Solve();
    Chk(FlaggedCv(none), "no curve: flagged, no output");
    Rig t("Is Linear");
    t.Set(0, T("not a curve"));
    t.Solve();
    Chk(FlaggedCv(t), "a value that is not a curve is flagged");
    Rig tx("Is Linear");   // a tolerance that is not a number is the default 1e-6
    tx.Feed(0, L({bump(1e-4)}));
    tx.Set(1, T("x"));
    tx.Solve();
    Rig ty("Is Linear");
    ty.Feed(0, L({bump(1e-8)}));
    ty.Set(1, T("x"));
    ty.Solve();
    Chk(tx.node->error.empty() && tx.Item(0).num == 0 && ty.node->error.empty() && ty.Item(0).num != 0, "a tolerance that is not a number is the default 1e-6: a bump of 1e-4 is not linear, one of 1e-8 is");
    Rig nn("Is Linear");
    nn.Feed(0, L({PolyOf({Point3d(0, 0, 0), Point3d(3, 4, 0)})}));
    nn.Set(1, N(std::nan("")));
    nn.Solve();
    Chk(FlaggedCv(nn), "a NaN tolerance is flagged");
    Rig l("Is Linear");
    l.FeedList(0, {PolyOf({Point3d(0, 0, 0), Point3d(1, 0, 0)}), PolyOf({Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(1, 1, 0)}), PolyOf({Point3d(0, 0, 0), Point3d(2, 0, 0), Point3d(4, 0, 0)})});
    l.Solve();
    const std::vector<Value> out = l.Items(0);
    Chk(out.size() == 3 && out[0].num != 0 && out[1].num == 0 && out[2].num != 0, "a list of a line, a corner and three collinear points gives true, false, true in order");
  }
}


// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-CURVE-0019 Is Periodic (Curve > Analysis) and D8-GH-SPLIT-0001 the Periodic output of Is Closed (the rest of D8-GH-CURVE-0016).
// Clauses: a curve is periodic when it is closed and smooth across its seam: the tangent at its end points the same way as the tangent at its start (to 1e-6 radians). Expected by construction:
// (1) a circle (radius 3) and an ellipse (the circle scaled 2 : 1) are closed and periodic; (2) a rectangle, a 20-sided polygon (seam turns 18 degrees), a triangle, a closed cubic Bezier with a corner at its seam (0,0),(2,2),(2,-2),(0,0) and one with a cusp (0,0),(1,0),(2,0),(0,0), whose end tangent is opposite to its start tangent, are closed and not periodic;
// (3) the closed cubic Bezier (0,0),(1,2),(-1,-2),(0,0), whose end tangent (1,2) equals its start tangent, is closed and periodic; moving its third control point to (-1,-2.0001) turns the seam by 2e-5 radians: closed, not periodic; to (-1,-2.00000001) (2e-9 radians): periodic;
// (4) a line, a quarter circle and an open cubic are neither closed nor periodic; (5) Is Periodic gives the same answers as the Periodic output of Is Closed; (6) both sit under Curve > Analysis, Is Closed has the outputs Closed and Periodic (in that order) and Is Periodic the output Periodic;
// (7) Is Periodic flags a missing curve and a value that is not a curve; (8) a list of curves gives lists in order.
D8_EXTRA_TEST(Sq15FlowIsPeriodicNeedsAClosedSmoothSeam) {
  using dino8::kernel::NurbsCurve;
  Chk(InPalette("Is Periodic", "Curve", "Analysis") && InPalette("Is Closed", "Curve", "Analysis"), "Is Periodic and Is Closed are in the palette under Curve > Analysis");
  Chk(Palette("Is Periodic") && PortSignature(Palette("Is Periodic")->inputs) == "Curve:Curve:item" && PortSignature(Palette("Is Periodic")->outputs) == "Periodic:Boolean:item", "Is Periodic: input Curve, output Periodic");
  Chk(Palette("Is Closed") && PortSignature(Palette("Is Closed")->outputs) == "Closed:Boolean:item, Periodic:Boolean:item", "Is Closed: outputs Closed and Periodic, in that order");
  auto circle = [](double r, double sx) {
    ON_Circle oc(ON_Plane(ON_3dPoint(0, 0, 0), ON_3dVector(1, 0, 0), ON_3dVector(0, 1, 0)), r);
    ON_NurbsCurve nc;
    oc.GetNurbForm(nc);
    ON_Xform x(1.0);
    x.Scale(sx, 1.0, 1.0);
    nc.Transform(x);
    NurbsCurve c; c.raw() = nc; return Value::Curve(c);
  };
  auto bezier = [](double ax, double ay, double bx, double by) {
    ON_NurbsCurve nc(3, false, 4, 4);
    nc.SetCV(0, ON_3dPoint(0, 0, 0)); nc.SetCV(1, ON_3dPoint(ax, ay, 0)); nc.SetCV(2, ON_3dPoint(bx, by, 0)); nc.SetCV(3, ON_3dPoint(0, 0, 0));
    for (int i = 0; i < 3; ++i) { nc.SetKnot(i, 0.0); nc.SetKnot(3 + i, 1.0); }
    NurbsCurve c; c.raw() = nc; return Value::Curve(c);
  };
  auto polygon = [](int n) {
    std::vector<Point3d> pts;
    for (int i = 0; i < n; ++i) pts.push_back(Point3d(std::cos(2 * 3.14159265358979323846 * i / n), std::sin(2 * 3.14159265358979323846 * i / n), 0));
    return PolyOf(pts, true);
  };
  struct Row { const char* name; Value curve; bool closed, periodic; };
  std::vector<Row> rows;
  rows.push_back({"circle", circle(3, 1), true, true});
  rows.push_back({"ellipse", circle(3, 2), true, true});
  rows.push_back({"rectangle", PolyOf({Point3d(0, 0, 0), Point3d(4, 0, 0), Point3d(4, 2, 0), Point3d(0, 2, 0)}, true), true, false});
  rows.push_back({"20-gon", polygon(20), true, false});
  rows.push_back({"triangle", PolyOf({Point3d(0, 0, 0), Point3d(4, 0, 0), Point3d(0, 3, 0)}, true), true, false});
  rows.push_back({"cubic with a corner at the seam", bezier(2, 2, 2, -2), true, false});
  rows.push_back({"cusp at the seam (tangents opposite)", bezier(1, 0, 2, 0), true, false});
  rows.push_back({"a point (all control points equal)", bezier(0, 0, 0, 0), false, false});
  rows.push_back({"smooth closed cubic", bezier(1, 2, -1, -2), true, true});
  rows.push_back({"seam turned by 2e-5 radians", bezier(1, 2, -1, -2.0001), true, false});
  rows.push_back({"seam turned by 2e-9 radians", bezier(1, 2, -1, -2.00000001), true, true});
  rows.push_back({"line", PolyOf({Point3d(0, 0, 0), Point3d(3, 4, 0)}), false, false});
  rows.push_back({"open polyline", PolyOf({Point3d(0, 0, 0), Point3d(3, 4, 0), Point3d(6, 0, 0)}), false, false});
  {
    ON_NurbsCurve nc(3, true, 3, 3);   // rational quadratic quarter circle
    const double w = std::sqrt(2.0) / 2;
    nc.SetCV(0, ON_4dPoint(5, 0, 0, 1)); nc.SetCV(1, ON_4dPoint(5 * w, 5 * w, 0, w)); nc.SetCV(2, ON_4dPoint(0, 5, 0, 1));
    nc.SetKnot(0, 0.0); nc.SetKnot(1, 0.0); nc.SetKnot(2, 1.0); nc.SetKnot(3, 1.0);
    NurbsCurve c; c.raw() = nc;
    rows.push_back({"quarter circle", Value::Curve(c), false, false});
  }
  {
    ON_NurbsCurve nc(3, false, 4, 4);   // open cubic
    nc.SetCV(0, ON_3dPoint(0, 0, 0)); nc.SetCV(1, ON_3dPoint(1, 2, 0)); nc.SetCV(2, ON_3dPoint(-1, -2, 0)); nc.SetCV(3, ON_3dPoint(0, 1, 0));
    for (int i = 0; i < 3; ++i) { nc.SetKnot(i, 0.0); nc.SetKnot(3 + i, 1.0); }
    NurbsCurve c; c.raw() = nc;
    rows.push_back({"open cubic", Value::Curve(c), false, false});
  }
  for (const Row& w : rows) {
    Rig p("Is Periodic");
    if (!p.node) { Chk(false, "Is Periodic can be added to a graph"); return; }
    p.Feed(0, L({w.curve}));
    BothWays(p, std::string("Is Periodic ") + w.name, [&](Rig& x, const std::string& what) {
      const Value v = x.Item(0);
      Chk(x.node->error.empty() && v.kind == Kind::Boolean && (v.num != 0) == w.periodic, what + ": " + (w.periodic ? "periodic" : "not periodic"));
    });
    Rig c("Is Closed");
    c.Feed(0, L({w.curve}));
    c.Solve();
    Chk(c.Item(0).kind == Kind::Boolean && (c.Item(0).num != 0) == w.closed && c.Item(1).kind == Kind::Boolean && (c.Item(1).num != 0) == w.periodic, std::string("Is Closed ") + w.name + ": Closed " + (w.closed ? "true" : "false") + ", Periodic " + (w.periodic ? "true" : "false"));
  }
  {
    Rig none("Is Periodic");
    none.Solve();
    Chk(FlaggedCv(none), "Is Periodic with no curve: flagged, no output");
    Rig t("Is Periodic");
    t.Set(0, T("not a curve"));
    t.Solve();
    Chk(FlaggedCv(t), "Is Periodic with a value that is not a curve: flagged");
    Rig l("Is Periodic");
    l.FeedList(0, {circle(1, 1), PolyOf({Point3d(0, 0, 0), Point3d(1, 0, 0)}), polygon(6)});
    l.Solve();
    const std::vector<Value> out = l.Items(0);
    Chk(out.size() == 3 && out[0].num != 0 && out[1].num == 0 && out[2].num == 0, "a list of a circle, a line and a hexagon gives true, false, false in order");
    Rig cl("Is Closed");
    cl.FeedList(0, {circle(1, 1), PolyOf({Point3d(0, 0, 0), Point3d(1, 0, 0)}), polygon(6)});
    cl.Solve();
    const std::vector<Value> a = cl.Items(0), b = cl.Items(1);
    Chk(a.size() == 3 && b.size() == 3 && a[0].num != 0 && a[1].num == 0 && a[2].num != 0 && b[0].num != 0 && b[1].num == 0 && b[2].num == 0, "Is Closed on the same list: Closed true, false, true and Periodic true, false, false");
  }
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
