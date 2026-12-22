// Squad "flow", wave 27, geometry components in the Dynamo style: Circle.ByCenterPointRadius, Circle.ByThreePoints, Arc.ByThreePoints, Curve.EndPoint, Curve.TangentAtParameter, Surface.PointAtParameter,
// Sphere.ByCenterPointRadius, Point.PruneDuplicates, Geometry.Translate and Geometry.Mirror. Each test builds a real Flow graph around the component, solves it headlessly, saves it to .dflow text, reloads and
// solves again. Every expected value is a closed form (a circle equation, an arc length r x sweep, a Bezier derivative, a bilinear blend, a sphere volume, a reflection formula) built in the test from numbers
// chosen first; the points handed to the component are constructed from a known centre, frame and angles, so nothing is read back from the component under test.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "flow/FlowBlenderCommon.h"
#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;
using dino8::kernel::Point3d;
using dino8::kernel::Vector3d;

std::string F(double x) { char b[48]; std::snprintf(b, sizeof b, "%.10g", x); return b; }
const double kNaN = std::nan("");
const double kInf = 1.0 / 0.0 * 1.0;
const double kPi = 3.14159265358979323846;

Vector3d Cr(const Vector3d& a, const Vector3d& b) { return Vector3d(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
double Dt(const Vector3d& a, const Vector3d& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
double Ln(const Vector3d& a) { return std::sqrt(Dt(a, a)); }
Vector3d Sub(const Point3d& a, const Point3d& b) { return Vector3d(a.x - b.x, a.y - b.y, a.z - b.z); }

// n + 1 points of a curve value at equal steps of its own parameter.
std::vector<Point3d> Samples(const Value& v, int n) {
  std::vector<Point3d> r;
  if (v.kind != Kind::Curve || !v.curve) return r;
  const ON_NurbsCurve& nc = v.curve->raw();
  const ON_Interval dm = nc.Domain();
  for (int i = 0; i <= n; ++i) r.push_back(nc.PointAt(dm.ParameterAt(static_cast<double>(i) / n)));
  return r;
}
double PolyLen(const std::vector<Point3d>& p) {
  double l = 0;
  for (size_t i = 1; i < p.size(); ++i) l += p[i].DistanceTo(p[i - 1]);
  return l;
}
// A known frame: centre, unit axes x and y, normal n = x cross y and a point at radius r and angle t.
struct Frame {
  Point3d c;
  Vector3d x, y;
  Vector3d N() const { return Cr(x, y); }
  Point3d At(double r, double t) const { return Point3d(c.x + r * (std::cos(t) * x.x + std::sin(t) * y.x), c.y + r * (std::cos(t) * x.y + std::sin(t) * y.y), c.z + r * (std::cos(t) * x.z + std::sin(t) * y.z)); }
};
// x = (1,2,2)/3, y = (-2,-1,2)/3: unit length each ((1+4+4)/9) and at right angles (-2 - 2 + 4 = 0); n = (2,-2,1)/3 by the cross product.
Frame TiltedFrame() { return Frame{Point3d(1, -2, 3), Vector3d(1.0 / 3, 2.0 / 3, 2.0 / 3), Vector3d(-2.0 / 3, -1.0 / 3, 2.0 / 3)}; }

bool OnCircle(const std::vector<Point3d>& s, const Point3d& c, const Vector3d& n, double r, double tol) {
  for (const Point3d& p : s) {
    const Vector3d d = Sub(p, c);
    if (std::fabs(Ln(d) - r) > tol || std::fabs(Dt(d, n)) > tol) return false;
  }
  return !s.empty();
}
// The signed area swept about n by the polygon of the samples, seen from the centre (pi r^2 for a full counter-clockwise turn).
double SweptAreaAbout(const std::vector<Point3d>& s, const Point3d& c, const Vector3d& n) {
  double a = 0;
  for (size_t i = 1; i < s.size(); ++i) a += 0.5 * Dt(Cr(Sub(s[i - 1], c), Sub(s[i], c)), n);
  return a;
}

// ---------------------------------------------------------------------------------------------------------------------
// Circle.ByCenterPointRadius. Clauses: (1) ports Center (default origin) and Radius (default 1), output Circle (a curve), in Curve > Primitive; (2) the circle of that radius about the centre in the plane z = centre.z: every sampled point is at distance r from the centre with the same z (1e-12);
// it starts at (cx + r, cy, cz), closes on itself, runs counter-clockwise seen from +Z (the polygon area of 8192 samples is +pi r^2 within 1e-5 relative) and has the length 2 pi r (the polygon length of 8192 samples within 1e-6 relative); cases: centre (1,2,3) radius 2.5, centre (-4,0,-1) radius 0.125,
// the defaults (unit circle at the origin); (3) a radius of 0, below 0, NaN, infinite or text and a centre with a NaN or infinite part or text are flagged with no output; (4) after .dflow save and load.
D8_EXTRA_TEST(Sq27FlowCircleByCenterPointRadius) {
  Chk(InPalette("Circle.ByCenterPointRadius", "Curve", "Primitive"), "Circle.ByCenterPointRadius is in the palette under Curve > Primitive");
  Chk(Palette("Circle.ByCenterPointRadius") && PortSignature(Palette("Circle.ByCenterPointRadius")->inputs) == "Center:Point:item, Radius:Number:item" && PortSignature(Palette("Circle.ByCenterPointRadius")->outputs) == "Circle:Curve:item",
      "Circle.ByCenterPointRadius: ports in order");
  auto check = [&](Rig& x, const std::string& what, const Point3d& c, double r) {
    const Value v = x.Item(0);
    const std::vector<Point3d> s = Samples(v, 8192);
    bool ok = x.node->error.empty() && s.size() == 8193;
    for (const Point3d& p : s) ok = ok && std::fabs(p.DistanceTo(c) - r) <= 1e-12 * (1 + r) && std::fabs(p.z - c.z) <= 1e-12 * (1 + r);
    Chk(ok, what + ": every point is at distance r in the plane z = cz");
    if (s.size() != 8193) return;
    Chk(s.front().DistanceTo(Point3d(c.x + r, c.y, c.z)) <= 1e-12 * (1 + r) && s.front().DistanceTo(s.back()) <= 1e-12 * (1 + r), what + ": starts at (cx + r, cy, cz) and closes");
    Chk(Near(SweptAreaAbout(s, c, Vector3d(0, 0, 1)), kPi * r * r, 1e-5 * r * r) && Near(PolyLen(s), 2 * kPi * r, 1e-6 * r), what + ": counter-clockwise, area pi r^2 and length 2 pi r");
  };
  struct Case { Point3d c; double r; };
  for (const Case& cs : {Case{Point3d(1, 2, 3), 2.5}, Case{Point3d(-4, 0, -1), 0.125}}) {
    Rig r("Circle.ByCenterPointRadius");
    r.FeedList(0, {P(cs.c.x, cs.c.y, cs.c.z)});
    r.FeedNums(1, {cs.r});
    BothWays(r, "Circle.ByCenterPointRadius r " + F(cs.r), [&](Rig& x, const std::string& what) { check(x, what, cs.c, cs.r); });
  }
  {
    Rig d("Circle.ByCenterPointRadius");
    BothWays(d, "Circle.ByCenterPointRadius defaults", [&](Rig& x, const std::string& what) { check(x, what, Point3d(0, 0, 0), 1); });
  }
  {
    const double bad[] = {0, -1, kNaN, kInf};
    for (double rad : bad) {
      Rig r("Circle.ByCenterPointRadius");
      r.FeedNums(1, {rad});
      r.Solve();
      Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0, "Circle.ByCenterPointRadius refuses the radius " + F(rad));
    }
    Rig t("Circle.ByCenterPointRadius");
    t.FeedList(1, {T("abc")});
    t.Solve();
    Chk(!t.node->error.empty() && t.Out(0).ItemCount() == 0, "Circle.ByCenterPointRadius refuses a text radius");
    Rig c1("Circle.ByCenterPointRadius");
    c1.FeedList(0, {P(1, kNaN, 0)});
    c1.Solve();
    Chk(!c1.node->error.empty() && c1.Out(0).ItemCount() == 0, "Circle.ByCenterPointRadius refuses a NaN centre");
    Rig c2("Circle.ByCenterPointRadius");
    c2.FeedList(0, {P(0, 0, kInf)});
    c2.Solve();
    Chk(!c2.node->error.empty() && c2.Out(0).ItemCount() == 0, "Circle.ByCenterPointRadius refuses an infinite centre");
    Rig c3("Circle.ByCenterPointRadius");
    c3.FeedList(0, {T("abc")});
    c3.Solve();
    Chk(!c3.node->error.empty() && c3.Out(0).ItemCount() == 0, "Circle.ByCenterPointRadius refuses a text centre");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Circle.ByThreePoints. Clauses: (1) ports Point 1, Point 2, Point 3 (defaults (0,0,0), (1,0,0), (0,1,0)), output Circle (a curve), in Curve > Primitive; (2) the circle through the three points: for points built on a known circle (centre (1,-2,3), radius 2.5, frame x = (1,2,2)/3, y = (-2,-1,2)/3, angles
// 0.3, 2.0 and 4.0 radians) every sampled point of the result is at distance 2.5 from the centre and in the plane (1e-9); it starts at Point 1 and closes there; it runs counter-clockwise seen from the tip of (P2 - P1) x (P3 - P1): the swept area about the frame normal is +pi r^2 for
// the order 1, 2, 3 and -pi r^2 for the order 1, 3, 2; (3) hand-worked: (0,0,0), (4,0,0), (0,3,0) (a right angle at the first point, so the hypotenuse is a diameter) gives the circle about (2,1.5,0) of radius 2.5 in the plane z = 0, counter-clockwise from +Z; the defaults give the circle about (0.5,0.5,0) of
// radius sqrt 0.5; (4) the unit circle through (1,0,0), (0,1,0), (-1,0,0) and a small circle (radius 1e-3 about (5,5,5), same frame) work; (5) points that coincide (any two), points on a line, and a sine at the first point of 1e-10 / 2 (below 1e-9: (0,0,0), (1,0,0), (2,1e-10,0)) are flagged with no output,
// while (0,0,0), (1,0,0), (2,1e-8,0) is a circle that starts at the first point; NaN, infinity, text and a number are flagged; (6) after .dflow save and load.
D8_EXTRA_TEST(Sq27FlowCircleByThreePointsIsTheCircumcircle) {
  Chk(InPalette("Circle.ByThreePoints", "Curve", "Primitive"), "Circle.ByThreePoints is in the palette under Curve > Primitive");
  Chk(Palette("Circle.ByThreePoints") && PortSignature(Palette("Circle.ByThreePoints")->inputs) == "Point 1:Point:item, Point 2:Point:item, Point 3:Point:item" && PortSignature(Palette("Circle.ByThreePoints")->outputs) == "Circle:Curve:item",
      "Circle.ByThreePoints: ports in order");
  auto run = [&](const Point3d& a, const Point3d& b, const Point3d& c) {
    auto r = std::make_unique<Rig>("Circle.ByThreePoints");
    r->FeedList(0, {P(a.x, a.y, a.z)});
    r->FeedList(1, {P(b.x, b.y, b.z)});
    r->FeedList(2, {P(c.x, c.y, c.z)});
    return r;
  };
  auto check = [&](Rig& x, const std::string& what, const Point3d& p1, const Point3d& c, const Vector3d& n, double r, double sign, double tol) {
    const std::vector<Point3d> s = Samples(x.Item(0), 8192);
    bool ok = x.node->error.empty() && s.size() == 8193 && OnCircle(s, c, n, r, tol);
    Chk(ok, what + ": every point is on the circle about the centre in its plane");
    if (s.size() != 8193) return;
    Chk(s.front().DistanceTo(p1) <= tol && s.front().DistanceTo(s.back()) <= tol, what + ": starts at Point 1 and closes there");
    Chk(Near(SweptAreaAbout(s, c, n), sign * kPi * r * r, 1e-5 * r * r), what + ": runs " + (sign > 0 ? "counter-clockwise" : "clockwise") + " about the frame normal");
  };
  const Frame fr = TiltedFrame();
  const Vector3d n = fr.N();
  Chk(Near(n.x, 2.0 / 3, 1e-15) && Near(n.y, -2.0 / 3, 1e-15) && Near(n.z, 1.0 / 3, 1e-15), "the test frame has the hand-worked normal (2,-2,1)/3");
  {
    const Point3d p1 = fr.At(2.5, 0.3), p2 = fr.At(2.5, 2.0), p3 = fr.At(2.5, 4.0);
    auto r = run(p1, p2, p3);
    BothWays(*r, "Circle.ByThreePoints on the tilted circle", [&](Rig& x, const std::string& what) { check(x, what, p1, fr.c, n, 2.5, 1, 1e-9); });
    auto rev = run(p1, p3, p2);
    BothWays(*rev, "Circle.ByThreePoints in the order 1, 3, 2", [&](Rig& x, const std::string& what) { check(x, what, p1, fr.c, n, 2.5, -1, 1e-9); });
  }
  {
    auto r = run(Point3d(0, 0, 0), Point3d(4, 0, 0), Point3d(0, 3, 0));
    BothWays(*r, "Circle.ByThreePoints on the right triangle 4, 3", [&](Rig& x, const std::string& what) { check(x, what, Point3d(0, 0, 0), Point3d(2, 1.5, 0), Vector3d(0, 0, 1), 2.5, 1, 1e-9); });
    Rig d("Circle.ByThreePoints");
    BothWays(d, "Circle.ByThreePoints defaults", [&](Rig& x, const std::string& what) { check(x, what, Point3d(0, 0, 0), Point3d(0.5, 0.5, 0), Vector3d(0, 0, 1), std::sqrt(0.5), 1, 1e-9); });
    auto u = run(Point3d(1, 0, 0), Point3d(0, 1, 0), Point3d(-1, 0, 0));
    u->Solve();
    check(*u, "Circle.ByThreePoints on the unit circle", Point3d(1, 0, 0), Point3d(0, 0, 0), Vector3d(0, 0, 1), 1, 1, 1e-9);
    Frame small = fr;
    small.c = Point3d(5, 5, 5);
    auto s = run(small.At(1e-3, 0.5), small.At(1e-3, 2.5), small.At(1e-3, 5.0));
    s->Solve();
    check(*s, "Circle.ByThreePoints on a circle of radius 1e-3", small.At(1e-3, 0.5), small.c, n, 1e-3, 1, 1e-12);
  }
  {
    const Point3d o(0, 0, 0), a(1, 1, 1), b(2, 2, 2);
    const struct { Point3d p, q, r; const char* name; } bad[] = {{o, a, b, "points on a line"}, {o, o, a, "Point 1 = Point 2"}, {a, o, o, "Point 2 = Point 3"}, {o, a, o, "Point 1 = Point 3"}, {o, Point3d(1, 0, 0), Point3d(2, 1e-10, 0), "a sine of 5e-11"},
                                                    {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(kNaN, 1, 0), "a NaN part"}, {o, Point3d(1, 0, kInf), a, "an infinite part"}};
    for (const auto& bd : bad) {
      auto r = run(bd.p, bd.q, bd.r);
      r->Solve();
      Chk(!r->node->error.empty() && r->Out(0).ItemCount() == 0, std::string("Circle.ByThreePoints refuses ") + bd.name);
    }
    auto ok = run(Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(2, 1e-8, 0));
    ok->Solve();
    const std::vector<Point3d> s = Samples(ok->Item(0), 16);
    Chk(ok->node->error.empty() && s.size() == 17 && s.front().DistanceTo(Point3d(0, 0, 0)) <= 1e-6, "Circle.ByThreePoints accepts a sine of 5e-9 and starts at Point 1");
    for (int port = 0; port < 3; ++port) {
      Rig t("Circle.ByThreePoints");
      t.FeedList(port, {T("abc")});
      t.Solve();
      Chk(!t.node->error.empty() && t.Out(0).ItemCount() == 0, "Circle.ByThreePoints refuses text on input " + std::to_string(port));
      Rig nn("Circle.ByThreePoints");
      nn.FeedList(port, {N(2)});
      nn.Solve();
      Chk(!nn.node->error.empty() && nn.Out(0).ItemCount() == 0, "Circle.ByThreePoints refuses a number on input " + std::to_string(port));
    }
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Arc.ByThreePoints. Clauses: (1) ports Start (default (1,0,0)), Middle (default (0,1,0)), End (default (-1,0,0)), output Arc (a curve), in Curve > Primitive; (2) the arc that starts at Start, passes through Middle and ends at End on the circle through the three points: for points built on a known circle with angles a1 < a2 < a3
// the arc has length r (a3 - a1) (the polygon length of 20000 samples, within 1e-7 relative), starts at Start and ends at End (1e-9), lies on the circle (1e-9) and comes within 1e-3 r of Middle; cases: unit circle 0, pi/2, pi (half circle, length pi); (1,0,0), (-1,0,0), (0,-1,0) (three quarters: length 3 pi / 2, passes
// (-1,0,0)); (1,0,0), (0,-1,0), (-1,0,0) (the half circle below the x axis, length pi, clockwise from above); the tilted circle (centre (1,-2,3), radius 2.5, frame x = (1,2,2)/3, y = (-2,-1,2)/3) with angles 0.3, 2.0, 4.0 (length 9.25), 0.3, 3.5, 6.0 (length 14.25) and a very short arc 0.1, 0.105, 0.11 on the unit circle (length 0.01);
// a nearly closed arc 0, 3, 6.2 on the unit circle (length 6.2); (3) the defaults give the half circle of the unit circle through (1,0,0), (0,1,0), (-1,0,0); (4) coincident points, points on a line, NaN, infinity, text and numbers are flagged with no output; (5) after .dflow save and load.
D8_EXTRA_TEST(Sq27FlowArcByThreePointsPassesTheMiddlePoint) {
  Chk(InPalette("Arc.ByThreePoints", "Curve", "Primitive"), "Arc.ByThreePoints is in the palette under Curve > Primitive");
  Chk(Palette("Arc.ByThreePoints") && PortSignature(Palette("Arc.ByThreePoints")->inputs) == "Start:Point:item, Middle:Point:item, End:Point:item" && PortSignature(Palette("Arc.ByThreePoints")->outputs) == "Arc:Curve:item", "Arc.ByThreePoints: ports in order");
  auto run = [&](const Point3d& a, const Point3d& b, const Point3d& c) {
    auto r = std::make_unique<Rig>("Arc.ByThreePoints");
    r->FeedList(0, {P(a.x, a.y, a.z)});
    r->FeedList(1, {P(b.x, b.y, b.z)});
    r->FeedList(2, {P(c.x, c.y, c.z)});
    return r;
  };
  auto check = [&](Rig& x, const std::string& what, const Point3d& p1, const Point3d& p2, const Point3d& p3, const Point3d& c, const Vector3d& n, double r, double length) {
    const std::vector<Point3d> s = Samples(x.Item(0), 20000);
    bool ok = x.node->error.empty() && s.size() == 20001 && OnCircle(s, c, n, r, 1e-9);
    Chk(ok, what + ": every point is on the circle");
    if (s.size() != 20001) return;
    Chk(s.front().DistanceTo(p1) <= 1e-9 && s.back().DistanceTo(p3) <= 1e-9, what + ": starts at Start and ends at End");
    Chk(Near(PolyLen(s), length, 1e-7 * length), what + ": length " + F(length) + " (got " + F(PolyLen(s)) + ")");
    double best = 1e300;
    for (const Point3d& q : s) best = std::min(best, q.DistanceTo(p2));
    Chk(best <= 1e-3 * r, what + ": passes the middle point (closest sample " + F(best) + ")");
  };
  const Frame unit{Point3d(0, 0, 0), Vector3d(1, 0, 0), Vector3d(0, 1, 0)};
  const Frame tilt = TiltedFrame();
  struct Case { Frame f; double r, a1, a2, a3; const char* name; };
  const Case cases[] = {{unit, 1, 0, kPi / 2, kPi, "half circle"},          {unit, 1, 0, kPi, 1.5 * kPi, "three quarters"}, {tilt, 2.5, 0.3, 2.0, 4.0, "tilted, 3.7 rad"}, {tilt, 2.5, 0.3, 3.5, 6.0, "tilted, 5.7 rad"},
                        {unit, 1, 0.1, 0.105, 0.11, "very short"},          {unit, 1, 0, 3, 6.2, "nearly closed"}};
  for (const Case& cs : cases) {
    const Point3d p1 = cs.f.At(cs.r, cs.a1), p2 = cs.f.At(cs.r, cs.a2), p3 = cs.f.At(cs.r, cs.a3);
    auto r = run(p1, p2, p3);
    BothWays(*r, std::string("Arc.ByThreePoints ") + cs.name, [&](Rig& x, const std::string& what) { check(x, what, p1, p2, p3, cs.f.c, cs.f.N(), cs.r, cs.r * (cs.a3 - cs.a1)); });
  }
  {  // the clockwise half circle: the frame is the unit circle seen from below (x = (1,0,0), y = (0,-1,0), n = (0,0,-1)), angles 0, pi/2, pi
    const Frame below{Point3d(0, 0, 0), Vector3d(1, 0, 0), Vector3d(0, -1, 0)};
    auto r = run(Point3d(1, 0, 0), Point3d(0, -1, 0), Point3d(-1, 0, 0));
    BothWays(*r, "Arc.ByThreePoints the half circle below the x axis", [&](Rig& x, const std::string& what) { check(x, what, Point3d(1, 0, 0), Point3d(0, -1, 0), Point3d(-1, 0, 0), Point3d(0, 0, 0), below.N(), 1, kPi); });
  }
  {
    Rig d("Arc.ByThreePoints");
    BothWays(d, "Arc.ByThreePoints defaults", [&](Rig& x, const std::string& what) { check(x, what, Point3d(1, 0, 0), Point3d(0, 1, 0), Point3d(-1, 0, 0), Point3d(0, 0, 0), Vector3d(0, 0, 1), 1, kPi); });
  }
  {
    const Point3d o(0, 0, 0), a(1, 1, 1), b(2, 2, 2);
    const struct { Point3d p, q, r; const char* name; } bad[] = {{o, a, b, "points on a line"}, {o, o, a, "Start = Middle"}, {a, o, o, "Middle = End"}, {o, a, o, "Start = End"}, {Point3d(kNaN, 0, 0), a, b, "a NaN part"}, {o, Point3d(1, kInf, 0), a, "an infinite part"}};
    for (const auto& bd : bad) {
      auto r = run(bd.p, bd.q, bd.r);
      r->Solve();
      Chk(!r->node->error.empty() && r->Out(0).ItemCount() == 0, std::string("Arc.ByThreePoints refuses ") + bd.name);
    }
    for (int port = 0; port < 3; ++port) {
      Rig t("Arc.ByThreePoints");
      t.FeedList(port, {T("abc")});
      t.Solve();
      Chk(!t.node->error.empty() && t.Out(0).ItemCount() == 0, "Arc.ByThreePoints refuses text on input " + std::to_string(port));
      Rig nn("Arc.ByThreePoints");
      nn.FeedList(port, {N(2)});
      nn.Solve();
      Chk(!nn.node->error.empty() && nn.Out(0).ItemCount() == 0, "Arc.ByThreePoints refuses a number on input " + std::to_string(port));
    }
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Curve.EndPoint. Clauses: (1) port Curve, output Point, in Curve > Analysis; (2) the point at the end of the curve: the line (0,0,0)-(3,4,5) ends at (3,4,5); the 4-point polyline (0,0,0), (1,0,0), (1,2,0), (-2,2,7) ends at (-2,2,7); the cubic Bezier through control points (0,0,0), (1,2,0), (3,2,1), (4,0,1) ends at its last
// control point (4,0,1); the quarter arc of the circle of radius 2 about (1,1,0) from angle 0 to pi/2 ends at (1,3,0) and its start is not returned; a closed circle ends where it starts (cx + r, cy, cz); (3) a point, text, a number and nothing at all are flagged with no output; (4) after .dflow save and load.
D8_EXTRA_TEST(Sq27FlowCurveEndPointIsTheLastPoint) {
  Chk(InPalette("Curve.EndPoint", "Curve", "Analysis"), "Curve.EndPoint is in the palette under Curve > Analysis");
  Chk(Palette("Curve.EndPoint") && PortSignature(Palette("Curve.EndPoint")->inputs) == "Curve:Curve:item" && PortSignature(Palette("Curve.EndPoint")->outputs) == "Point:Point:item", "Curve.EndPoint: ports");
  using dino8::kernel::NurbsCurve;
  ON_NurbsCurve arc, circle;
  ON_Arc(ON_Circle(ON_Plane(ON_3dPoint(1, 1, 0), ON_3dVector(0, 0, 1)), 2.0), ON_Interval(0.0, kPi / 2)).GetNurbForm(arc);
  ON_Circle(ON_Plane(ON_3dPoint(1, 1, 0), ON_3dVector(0, 0, 1)), 2.0).GetNurbForm(circle);
  NurbsCurve arcc, circc;
  arcc.raw() = arc;
  circc.raw() = circle;
  struct Case { Value curve; Point3d want; const char* name; };
  const Case cases[] = {{Value::Curve(NurbsCurve::FromControlPoints({Point3d(0, 0, 0), Point3d(3, 4, 5)}, 1)), Point3d(3, 4, 5), "line"},
                        {Value::Curve(NurbsCurve::FromControlPoints({Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(1, 2, 0), Point3d(-2, 2, 7)}, 1)), Point3d(-2, 2, 7), "polyline"},
                        {Value::Curve(NurbsCurve::FromControlPoints({Point3d(0, 0, 0), Point3d(1, 2, 0), Point3d(3, 2, 1), Point3d(4, 0, 1)}, 3)), Point3d(4, 0, 1), "cubic Bezier"},
                        {Value::Curve(arcc), Point3d(1, 3, 0), "quarter arc"},
                        {Value::Curve(circc), Point3d(3, 1, 0), "circle"}};
  for (const Case& cs : cases) {
    Rig r("Curve.EndPoint");
    r.FeedList(0, {cs.curve});
    BothWays(r, std::string("Curve.EndPoint of the ") + cs.name, [&](Rig& x, const std::string& what) {
      Chk(x.node->error.empty() && PointIs(x.Item(0), cs.want.x, cs.want.y, cs.want.z, 1e-12), what + ": (" + F(cs.want.x) + "," + F(cs.want.y) + "," + F(cs.want.z) + ")");
    });
  }
  for (const Value& bad : {P(1, 2, 3), T("abc"), N(1)}) {
    Rig r("Curve.EndPoint");
    r.FeedList(0, {bad});
    r.Solve();
    Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0, "Curve.EndPoint refuses a " + std::string(KindName(bad.kind)));
  }
  Rig e("Curve.EndPoint");
  e.Solve();
  Chk(!e.node->error.empty() && e.Out(0).ItemCount() == 0, "Curve.EndPoint refuses a missing curve");
}

// ---------------------------------------------------------------------------------------------------------------------
// Curve.TangentAtParameter. Clauses: (1) ports Curve and Parameter (default 0), output Tangent (a vector), in Curve > Analysis; (2) the unit tangent in the direction of travel at the fraction Parameter (0 to 1, ends included) of the curve's own parameter domain: the line (0,0,0)-(3,4,0) has (0.6,0.8,0) everywhere;
// the polyline (0,0,0), (2,0,0), (2,2,0) has (1,0,0) at 0.25 and (0,1,0) at 0.75 (two equal segments); the cubic Bezier through control points P0 (0,0,0), P1 (1,2,0), P2 (3,2,1), P3 (4,0,1) has the normalised derivative 3 ((1-s)^2 (P1-P0) + 2 (1-s) s (P2-P1) + s^2 (P3-P2)) at s = 0, 0.3, 0.5, 0.9, 1 (a single span, so the fraction is s itself);
// the circle of radius 2 about (1,2,3) has at 0, 0.2, 0.5, 0.8 and 1 a tangent at right angles to the radius, counter-clockwise (the z of radius x tangent is positive), unit length, in the plane, and exactly (0,1,0) at 0; (3) the default Parameter is 0; (4) a Parameter below 0 or above 1, NaN, infinite or text, a point or text as the curve and a curve of zero speed (two equal control points)
// are flagged with no output; (5) after .dflow save and load.
D8_EXTRA_TEST(Sq27FlowCurveTangentAtParameterIsTheUnitDirection) {
  Chk(InPalette("Curve.TangentAtParameter", "Curve", "Analysis"), "Curve.TangentAtParameter is in the palette under Curve > Analysis");
  Chk(Palette("Curve.TangentAtParameter") && PortSignature(Palette("Curve.TangentAtParameter")->inputs) == "Curve:Curve:item, Parameter:Number:item" && PortSignature(Palette("Curve.TangentAtParameter")->outputs) == "Tangent:Vector:item",
      "Curve.TangentAtParameter: ports in order");
  using dino8::kernel::NurbsCurve;
  auto run = [&](const Value& crv, double t) {
    auto r = std::make_unique<Rig>("Curve.TangentAtParameter");
    r->FeedList(0, {crv});
    r->FeedNums(1, {t});
    return r;
  };
  auto isvec = [](const Value& v, double x, double y, double z, double tol) { return v.kind == Kind::Vector && Near(v.point.x, x, tol) && Near(v.point.y, y, tol) && Near(v.point.z, z, tol); };
  {
    const Value line = Value::Curve(NurbsCurve::FromControlPoints({Point3d(0, 0, 0), Point3d(3, 4, 0)}, 1));
    for (double t : {0.0, 0.5, 1.0}) {
      auto r = run(line, t);
      BothWays(*r, "Curve.TangentAtParameter line t " + F(t), [&](Rig& x, const std::string& what) { Chk(x.node->error.empty() && isvec(x.Item(0), 0.6, 0.8, 0, 1e-12), what + ": (0.6,0.8,0)"); });
    }
    const Value poly = Value::Curve(NurbsCurve::FromControlPoints({Point3d(0, 0, 0), Point3d(2, 0, 0), Point3d(2, 2, 0)}, 1));
    auto a = run(poly, 0.25), b = run(poly, 0.75);
    a->Solve();
    b->Solve();
    Chk(a->node->error.empty() && isvec(a->Item(0), 1, 0, 0, 1e-12) && b->node->error.empty() && isvec(b->Item(0), 0, 1, 0, 1e-12), "Curve.TangentAtParameter polyline: (1,0,0) at 0.25 and (0,1,0) at 0.75");
  }
  {
    const Point3d P0(0, 0, 0), P1(1, 2, 0), P2(3, 2, 1), P3(4, 0, 1);
    const Value bez = Value::Curve(NurbsCurve::FromControlPoints({P0, P1, P2, P3}, 3));
    for (double s : {0.0, 0.3, 0.5, 0.9, 1.0}) {
      const double a = (1 - s) * (1 - s), b = 2 * (1 - s) * s, c = s * s;
      Vector3d d(3 * (a * (P1.x - P0.x) + b * (P2.x - P1.x) + c * (P3.x - P2.x)), 3 * (a * (P1.y - P0.y) + b * (P2.y - P1.y) + c * (P3.y - P2.y)), 3 * (a * (P1.z - P0.z) + b * (P2.z - P1.z) + c * (P3.z - P2.z)));
      const double l = Ln(d);
      auto r = run(bez, s);
      BothWays(*r, "Curve.TangentAtParameter Bezier s " + F(s), [&](Rig& x, const std::string& what) { Chk(x.node->error.empty() && isvec(x.Item(0), d.x / l, d.y / l, d.z / l, 1e-12), what + ": the normalised Bezier derivative"); });
    }
  }
  {
    NurbsCurve cc;
    ON_NurbsCurve nc;
    ON_Circle(ON_Plane(ON_3dPoint(1, 2, 3), ON_3dVector(0, 0, 1)), 2.0).GetNurbForm(nc);
    cc.raw() = nc;
    const Value circle = Value::Curve(cc);
    const ON_Interval dm = nc.Domain();
    for (double t : {0.0, 0.2, 0.5, 0.8, 1.0}) {
      auto r = run(circle, t);
      BothWays(*r, "Curve.TangentAtParameter circle t " + F(t), [&](Rig& x, const std::string& what) {
        const Point3d p = nc.PointAt(dm.ParameterAt(t));
        const Vector3d rad = Sub(p, Point3d(1, 2, 3));
        const Value v = x.Item(0);
        const Vector3d tv(v.point.x, v.point.y, v.point.z);
        Chk(x.node->error.empty() && v.kind == Kind::Vector && Near(Ln(tv), 1, 1e-12) && std::fabs(Dt(tv, rad)) <= 1e-12 && Near(tv.z, 0, 1e-12) && Cr(rad, tv).z > 1.9, what + ": unit, at right angles to the radius, counter-clockwise");
      });
    }
    auto s = run(circle, 0);
    s->Solve();
    Chk(s->node->error.empty() && isvec(s->Item(0), 0, 1, 0, 1e-12), "Curve.TangentAtParameter circle start: (0,1,0)");
  }
  {
    Rig d("Curve.TangentAtParameter");
    d.FeedList(0, {Value::Curve(NurbsCurve::FromControlPoints({Point3d(0, 0, 0), Point3d(2, 0, 0), Point3d(2, 2, 0)}, 1))});
    d.Solve();
    Chk(d.node->error.empty() && isvec(d.Item(0), 1, 0, 0, 1e-12), "Curve.TangentAtParameter: the default Parameter is 0 (the first segment of the polyline)");
    const Value line = Value::Curve(NurbsCurve::FromControlPoints({Point3d(0, 0, 0), Point3d(3, 4, 0)}, 1));
    for (double t : {-0.001, 1.001, kNaN, kInf, -kInf}) {
      auto r = run(line, t);
      r->Solve();
      Chk(!r->node->error.empty() && r->Out(0).ItemCount() == 0, "Curve.TangentAtParameter refuses the parameter " + F(t));
    }
    Rig tx("Curve.TangentAtParameter");
    tx.FeedList(0, {line});
    tx.FeedList(1, {T("abc")});
    tx.Solve();
    Chk(!tx.node->error.empty() && tx.Out(0).ItemCount() == 0, "Curve.TangentAtParameter refuses a text parameter");
    for (const Value& bad : {P(1, 2, 3), T("abc")}) {
      auto r = run(bad, 0.5);
      r->Solve();
      Chk(!r->node->error.empty() && r->Out(0).ItemCount() == 0, "Curve.TangentAtParameter refuses a " + std::string(KindName(bad.kind)) + " as the curve");
    }
    auto z = run(Value::Curve(NurbsCurve::FromControlPoints({Point3d(1, 1, 1), Point3d(1, 1, 1)}, 1)), 0.5);
    z->Solve();
    Chk(!z->node->error.empty() && z->Out(0).ItemCount() == 0, "Curve.TangentAtParameter refuses a curve of zero speed");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Surface.PointAtParameter. Clauses: (1) ports Surface, U and V (default 0 and 0), output Point, in Surface > Analysis; (2) the point at U and V from 0 to 1 (ends included) over the surface's own domains, U first: the bilinear patch with corners S(0,0) = (0,0,0), S(0,1) = (0,3,2), S(1,0) = (4,0,1), S(1,1) = (5,6,7)
// is (1-u)(1-v) S00 + (1-u) v S01 + u (1-v) S10 + u v S11, e.g. (1.125, 1.875, 1.75) at (0.25, 0.5) by hand; the corners and (0.5,0.5), (1,0.25), (0.75,1), (0,0.9) follow the formula; the same patch with the domains moved to U 2..6 and V -1..3 gives the same points for the same fractions;
// the quadratic patch with control rows (0,0,0), (2,0,2), (4,0,0) at v = 0 and (0,5,0), (2,5,2), (4,5,0) at v = 1 is S(u,v) = (4u, 5v, 4u(1-u)); (3) the default U and V give the start corner; (4) a U or V below 0 or above 1, NaN or text, a curve or a point as the surface are flagged with no output; (5) after .dflow save and load.
D8_EXTRA_TEST(Sq27FlowSurfacePointAtParameterFractions) {
  Chk(InPalette("Surface.PointAtParameter", "Surface", "Analysis"), "Surface.PointAtParameter is in the palette under Surface > Analysis");
  Chk(Palette("Surface.PointAtParameter") && PortSignature(Palette("Surface.PointAtParameter")->inputs) == "Surface:Surface:item, U:Number:item, V:Number:item" && PortSignature(Palette("Surface.PointAtParameter")->outputs) == "Point:Point:item",
      "Surface.PointAtParameter: ports in order");
  using dino8::kernel::NurbsSurface;
  const Point3d S00(0, 0, 0), S01(0, 3, 2), S10(4, 0, 1), S11(5, 6, 7);
  const NurbsSurface bil = NurbsSurface::FromControlGrid({S00, S01, S10, S11}, 2, 2, 1, 1);
  NurbsSurface moved = bil;
  moved.raw().SetDomain(0, 2.0, 6.0);
  moved.raw().SetDomain(1, -1.0, 3.0);
  const NurbsSurface quad = NurbsSurface::FromControlGrid({Point3d(0, 0, 0), Point3d(0, 5, 0), Point3d(2, 0, 2), Point3d(2, 5, 2), Point3d(4, 0, 0), Point3d(4, 5, 0)}, 3, 2, 2, 1);
  auto blend = [&](double u, double v) {
    return Point3d((1 - u) * (1 - v) * S00.x + (1 - u) * v * S01.x + u * (1 - v) * S10.x + u * v * S11.x, (1 - u) * (1 - v) * S00.y + (1 - u) * v * S01.y + u * (1 - v) * S10.y + u * v * S11.y,
                   (1 - u) * (1 - v) * S00.z + (1 - u) * v * S01.z + u * (1 - v) * S10.z + u * v * S11.z);
  };
  auto run = [&](const Value& s, double u, double v) {
    auto r = std::make_unique<Rig>("Surface.PointAtParameter");
    r->FeedList(0, {s});
    r->FeedNums(1, {u});
    r->FeedNums(2, {v});
    return r;
  };
  const double uv[][2] = {{0, 0}, {1, 0}, {0, 1}, {1, 1}, {0.25, 0.5}, {0.5, 0.5}, {1, 0.25}, {0.75, 1}, {0, 0.9}};
  {
    const Point3d hand = blend(0.25, 0.5);
    Chk(Near(hand.x, 1.125, 1e-15) && Near(hand.y, 1.875, 1e-15) && Near(hand.z, 1.75, 1e-15), "the bilinear formula gives the hand value (1.125,1.875,1.75) at (0.25,0.5)");
  }
  for (const Value& surf : {Value::Surface(bil), Value::Surface(moved)}) {
    for (const auto& q : uv) {
      const Point3d w = blend(q[0], q[1]);
      auto r = run(surf, q[0], q[1]);
      BothWays(*r, "Surface.PointAtParameter at (" + F(q[0]) + "," + F(q[1]) + ")", [&](Rig& x, const std::string& what) { Chk(x.node->error.empty() && PointIs(x.Item(0), w.x, w.y, w.z, 1e-12), what + ": (" + F(w.x) + "," + F(w.y) + "," + F(w.z) + ")"); });
    }
  }
  for (const auto& q : uv) {
    auto r = run(Value::Surface(quad), q[0], q[1]);
    r->Solve();
    Chk(r->node->error.empty() && PointIs(r->Item(0), 4 * q[0], 5 * q[1], 4 * q[0] * (1 - q[0]), 1e-12), "Surface.PointAtParameter quadratic patch at (" + F(q[0]) + "," + F(q[1]) + ")");
  }
  {
    Rig d("Surface.PointAtParameter");
    d.FeedList(0, {Value::Surface(moved)});
    d.Solve();
    Chk(d.node->error.empty() && PointIs(d.Item(0), 0, 0, 0, 1e-12), "Surface.PointAtParameter: the default U and V give the start corner");
    const std::vector<std::pair<double, double>> badq = {{-0.001, 0.5}, {1.001, 0.5}, {0.5, -0.001}, {0.5, 1.001}, {kNaN, 0.5}, {0.5, kNaN}, {kInf, 0.5}};
    for (const auto& q : badq) {
      auto r = run(Value::Surface(bil), q.first, q.second);
      r->Solve();
      Chk(!r->node->error.empty() && r->Out(0).ItemCount() == 0, "Surface.PointAtParameter refuses (" + F(q.first) + "," + F(q.second) + ")");
    }
    Rig tx("Surface.PointAtParameter");
    tx.FeedList(0, {Value::Surface(bil)});
    tx.FeedList(1, {T("abc")});
    tx.Solve();
    Chk(!tx.node->error.empty() && tx.Out(0).ItemCount() == 0, "Surface.PointAtParameter refuses a text U");
    for (const Value& bad : {P(1, 2, 3), Value::Curve(dino8::kernel::NurbsCurve::FromControlPoints({Point3d(0, 0, 0), Point3d(1, 0, 0)}, 1))}) {
      auto r = run(bad, 0.5, 0.5);
      r->Solve();
      Chk(!r->node->error.empty() && r->Out(0).ItemCount() == 0, "Surface.PointAtParameter refuses a " + std::string(KindName(bad.kind)) + " as the surface");
    }
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Sphere.ByCenterPointRadius. Clauses: (1) ports Center (default origin) and Radius (default 1), output Sphere (a solid), in Surface > Primitive; (2) the solid sphere about the centre: volume 4/3 pi r^3 (1e-6 relative) and the corner box [c - r, c + r] on every axis (1e-9), closed (a solid): centre (1,-2,3) radius 2, centre (0,0,0)
// radius 0.5, the defaults (unit sphere: 4.18879...); (3) a radius of 0, below 0, NaN, infinite or text and a centre with a NaN or infinite part or text are flagged with no output; (4) after .dflow save and load.
D8_EXTRA_TEST(Sq27FlowSphereByCenterPointRadiusVolume) {
  Chk(InPalette("Sphere.ByCenterPointRadius", "Surface", "Primitive"), "Sphere.ByCenterPointRadius is in the palette under Surface > Primitive");
  Chk(Palette("Sphere.ByCenterPointRadius") && PortSignature(Palette("Sphere.ByCenterPointRadius")->inputs) == "Center:Point:item, Radius:Number:item" && PortSignature(Palette("Sphere.ByCenterPointRadius")->outputs) == "Sphere:Brep:item",
      "Sphere.ByCenterPointRadius: ports in order");
  auto check = [&](Rig& x, const std::string& what, const Point3d& c, double r) {
    const Value v = x.Item(0);
    Chk(x.node->error.empty() && v.kind == Kind::Brep && v.brep != nullptr, what + ": a solid comes out");
    if (v.kind != Kind::Brep || !v.brep) return;
    const double vol = 4.0 / 3.0 * kPi * r * r * r;
    Chk(Near(v.brep->Volume(), vol, 1e-6 * vol), what + ": volume 4/3 pi r^3 = " + F(vol) + " (got " + F(v.brep->Volume()) + ")");
    const dino8::kernel::BoundingBox bb = v.brep->GetTightBoundingBox();
    Chk(Near(bb.min.x, c.x - r, 1e-9) && Near(bb.max.x, c.x + r, 1e-9) && Near(bb.min.y, c.y - r, 1e-9) && Near(bb.max.y, c.y + r, 1e-9) && Near(bb.min.z, c.z - r, 1e-9) && Near(bb.max.z, c.z + r, 1e-9), what + ": the box is centre +- radius (got " + F(bb.min.x) + ".." + F(bb.max.x) + ", " + F(bb.min.y) + ".." + F(bb.max.y) + ", " + F(bb.min.z) + ".." + F(bb.max.z) + ")");
  };
  struct Case { Point3d c; double r; };
  for (const Case& cs : {Case{Point3d(1, -2, 3), 2}, Case{Point3d(0, 0, 0), 0.5}}) {
    Rig r("Sphere.ByCenterPointRadius");
    r.FeedList(0, {P(cs.c.x, cs.c.y, cs.c.z)});
    r.FeedNums(1, {cs.r});
    BothWays(r, "Sphere.ByCenterPointRadius r " + F(cs.r), [&](Rig& x, const std::string& what) { check(x, what, cs.c, cs.r); });
  }
  {
    Rig d("Sphere.ByCenterPointRadius");
    BothWays(d, "Sphere.ByCenterPointRadius defaults", [&](Rig& x, const std::string& what) { check(x, what, Point3d(0, 0, 0), 1); });
    for (double rad : {0.0, -1.0, kNaN, kInf}) {
      Rig r("Sphere.ByCenterPointRadius");
      r.FeedNums(1, {rad});
      r.Solve();
      Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0, "Sphere.ByCenterPointRadius refuses the radius " + F(rad));
    }
    Rig t("Sphere.ByCenterPointRadius");
    t.FeedList(1, {T("abc")});
    t.Solve();
    Chk(!t.node->error.empty() && t.Out(0).ItemCount() == 0, "Sphere.ByCenterPointRadius refuses a text radius");
    for (const Value& bad : {P(kNaN, 0, 0), P(0, kInf, 0), T("abc")}) {
      Rig c("Sphere.ByCenterPointRadius");
      c.FeedList(0, {bad});
      c.Solve();
      Chk(!c.node->error.empty() && c.Out(0).ItemCount() == 0, "Sphere.ByCenterPointRadius refuses a bad centre");
    }
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Point.PruneDuplicates. Clauses: (1) ports Points (a list) and Tolerance (default 0.001), output Points (a list), in Vector > Point; (2) the points are visited in order and one is dropped when it is within Tolerance (inclusive) of a point that was kept before; the kept points keep their order: (0,0,0), (0.5,0,0), (1,0,0) with
// tolerance 0.5 keeps the first and third (the second is exactly 0.5 away, the third is 1 away from the only kept point), with 0.25 keeps all three, with 1 keeps only the first; distances are 3D: (0,0,0), (0,3,4) is 5 apart (dropped with tolerance 5, kept with 4.99); exact repeats go with tolerance 0: (1,1,1), (2,2,2), (1,1,1), (2,2,2), (3,3,3)
// gives (1,1,1), (2,2,2), (3,3,3); a dropped point hides nothing: (0,0,0), (0.75,0,0), (1.5,0,0) with tolerance 1 keeps the first and third; the order of the first visit is kept: (5,0,0), (1,0,0), (5,0,0.0005), (9,0,0) gives (5,0,0), (1,0,0), (9,0,0) with the default tolerance; (3) an empty list gives an empty list; one point stays;
// (4) a negative or NaN or infinite tolerance, text as tolerance and an item that is not a point (text, a number, a NaN part) are flagged with no output; (5) after .dflow save and load.
D8_EXTRA_TEST(Sq27FlowPointPruneDuplicatesKeepsFirstVisit) {
  Chk(InPalette("Point.PruneDuplicates", "Vector", "Point"), "Point.PruneDuplicates is in the palette under Vector > Point");
  Chk(Palette("Point.PruneDuplicates") && PortSignature(Palette("Point.PruneDuplicates")->inputs) == "Points:Point:list, Tolerance:Number:item" && PortSignature(Palette("Point.PruneDuplicates")->outputs) == "Points:Point:item", "Point.PruneDuplicates: ports in order");
  auto pts = [](const std::vector<Point3d>& v) {
    std::vector<Value> r;
    for (const Point3d& p : v) r.push_back(P(p.x, p.y, p.z));
    return r;
  };
  auto text = [](const std::vector<Value>& v) {
    std::string s;
    for (const Value& x : v) s += "(" + F(x.point.x) + "," + F(x.point.y) + "," + F(x.point.z) + ")";
    return s;
  };
  struct Case { std::vector<Point3d> in; double tol; std::string want; };
  const Case cases[] = {{{Point3d(0, 0, 0), Point3d(0.5, 0, 0), Point3d(1, 0, 0)}, 0.5, "(0,0,0)(1,0,0)"},
                        {{Point3d(0, 0, 0), Point3d(0.5, 0, 0), Point3d(1, 0, 0)}, 0.25, "(0,0,0)(0.5,0,0)(1,0,0)"},
                        {{Point3d(0, 0, 0), Point3d(0.5, 0, 0), Point3d(1, 0, 0)}, 1, "(0,0,0)"},
                        {{Point3d(0, 0, 0), Point3d(0, 3, 4)}, 5, "(0,0,0)"},
                        {{Point3d(0, 0, 0), Point3d(0, 3, 4)}, 4.99, "(0,0,0)(0,3,4)"},
                        {{Point3d(1, 1, 1), Point3d(2, 2, 2), Point3d(1, 1, 1), Point3d(2, 2, 2), Point3d(3, 3, 3)}, 0, "(1,1,1)(2,2,2)(3,3,3)"},
                        {{Point3d(0, 0, 0), Point3d(0.75, 0, 0), Point3d(1.5, 0, 0)}, 1, "(0,0,0)(1.5,0,0)"},
                        {{Point3d(5, 0, 0), Point3d(1, 0, 0), Point3d(5, 0, 0.0005), Point3d(9, 0, 0)}, 0.001, "(5,0,0)(1,0,0)(9,0,0)"},
                        {{Point3d(2, 2, 2)}, 0.001, "(2,2,2)"}};
  for (const Case& cs : cases) {
    Rig r("Point.PruneDuplicates");
    r.FeedList(0, pts(cs.in));
    r.FeedNums(1, {cs.tol});
    BothWays(r, "Point.PruneDuplicates of " + std::to_string(cs.in.size()) + " points tol " + F(cs.tol), [&](Rig& x, const std::string& what) {
      Chk(x.node->error.empty() && text(x.Items(0)) == cs.want, what + ": " + cs.want + " (got " + text(x.Items(0)) + ")");
    });
  }
  {
    Rig d("Point.PruneDuplicates");  // default tolerance 0.001: 0.0005 is a duplicate, 0.002 is not
    d.FeedList(0, pts({Point3d(0, 0, 0), Point3d(0.0005, 0, 0), Point3d(0.002, 0, 0)}));
    d.Solve();
    Chk(d.node->error.empty() && text(d.Items(0)) == "(0,0,0)(0.002,0,0)", "Point.PruneDuplicates: the default Tolerance is 0.001 (got " + text(d.Items(0)) + ")");
    Rig e("Point.PruneDuplicates");
    e.Solve();
    Chk(e.node->error.empty() && e.Out(0).ItemCount() == 0, "Point.PruneDuplicates: an empty list gives an empty list");
    for (double tol : {-0.5, kNaN, kInf}) {
      Rig r("Point.PruneDuplicates");
      r.FeedList(0, pts({Point3d(0, 0, 0)}));
      r.FeedNums(1, {tol});
      r.Solve();
      Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0, "Point.PruneDuplicates refuses the tolerance " + F(tol));
    }
    Rig t("Point.PruneDuplicates");
    t.FeedList(0, pts({Point3d(0, 0, 0)}));
    t.FeedList(1, {T("abc")});
    t.Solve();
    Chk(!t.node->error.empty() && t.Out(0).ItemCount() == 0, "Point.PruneDuplicates refuses a text tolerance");
    for (const Value& bad : {T("abc"), N(2), P(kNaN, 0, 0)}) {
      Rig r("Point.PruneDuplicates");
      r.FeedList(0, {P(0, 0, 0), bad});
      r.Solve();
      Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0, "Point.PruneDuplicates refuses a list item that is not a point");
    }
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Geometry.Translate. Clauses: (1) ports Geometry and Vector (default 0,0,0), output Geometry, in Transform > Euclidean; (2) every point of the geometry moves by the vector and nothing else changes: the point (1,2,3) by (10,-20,30) is (11,-18,33); the line (0,0,0)-(3,4,0) by (1,1,1) is (1,1,1)-(4,5,1) (ends and a mid sample);
// a plane about (1,2,3) with axes X, Y keeps its axes and its origin moves; the bilinear surface corner S(1,1) = (5,6,7) by (-5,0,2) is (0,6,9); a sphere of radius 2 about (1,-2,3) by (0.5,0.25,-8) has the box [c - 2, c + 2] shifted by the vector and the same volume; a one-triangle mesh (0,0,0), (1,0,0), (0,1,0) by (0,0,5) has its corners at z = 5;
// a vector has no position and is returned as it was; the default vector (0,0,0) changes nothing; (3) text, a number and nothing at all as Geometry, and text, a number and a NaN or infinite part as the vector are flagged with no output; (4) after .dflow save and load.
D8_EXTRA_TEST(Sq27FlowGeometryTranslateMovesEveryPoint) {
  Chk(InPalette("Geometry.Translate", "Transform", "Euclidean"), "Geometry.Translate is in the palette under Transform > Euclidean");
  Chk(Palette("Geometry.Translate") && PortSignature(Palette("Geometry.Translate")->inputs) == "Geometry:Any:item, Vector:Vector:item" && PortSignature(Palette("Geometry.Translate")->outputs) == "Geometry:Any:item", "Geometry.Translate: ports in order");
  using dino8::kernel::NurbsCurve;
  using dino8::kernel::NurbsSurface;
  auto run = [&](const Value& g, double x, double y, double z) {
    auto r = std::make_unique<Rig>("Geometry.Translate");
    r->FeedList(0, {g});
    r->FeedList(1, {V(x, y, z)});
    return r;
  };
  {
    auto r = run(P(1, 2, 3), 10, -20, 30);
    BothWays(*r, "Geometry.Translate a point", [&](Rig& x, const std::string& what) { Chk(x.node->error.empty() && PointIs(x.Item(0), 11, -18, 33), what + ": (11,-18,33)"); });
  }
  {
    auto r = run(Value::Curve(NurbsCurve::FromControlPoints({Point3d(0, 0, 0), Point3d(3, 4, 0)}, 1)), 1, 1, 1);
    BothWays(*r, "Geometry.Translate a line", [&](Rig& x, const std::string& what) {
      const Value c = x.Item(0);
      const bool ok = x.node->error.empty() && c.kind == Kind::Curve && c.curve;
      Chk(ok, what + ": a curve comes out");
      if (!ok) return;
      const ON_NurbsCurve& nc = c.curve->raw();
      const ON_Interval dm = nc.Domain();
      Chk(nc.PointAtStart().DistanceTo(Point3d(1, 1, 1)) <= 1e-12 && nc.PointAtEnd().DistanceTo(Point3d(4, 5, 1)) <= 1e-12 && nc.PointAt(dm.ParameterAt(0.5)).DistanceTo(Point3d(2.5, 3, 1)) <= 1e-12, what + ": (1,1,1) to (4,5,1), middle (2.5,3,1)");
    });
  }
  {
    Plane pl;
    pl.origin = Point3d(1, 2, 3);
    pl.x = Vector3d(0, 1, 0);
    pl.y = Vector3d(0, 0, 1);
    auto r = run(Value::PlaneV(pl), 1, 2, 3);
    BothWays(*r, "Geometry.Translate a plane", [&](Rig& x, const std::string& what) {
      Plane q;
      const bool got = x.Item(0).kind == Kind::Plane && x.Item(0).AsPlane(q);
      Chk(x.node->error.empty() && got && Near(q.origin.x, 2, 1e-12) && Near(q.origin.y, 4, 1e-12) && Near(q.origin.z, 6, 1e-12) && Near(q.x.y, 1, 1e-12) && Near(q.y.z, 1, 1e-12) && Near(q.x.x, 0, 1e-12) && Near(q.y.y, 0, 1e-12), what + ": origin (2,4,6), axes unchanged");
    });
  }
  {
    const NurbsSurface bil = NurbsSurface::FromControlGrid({Point3d(0, 0, 0), Point3d(0, 3, 2), Point3d(4, 0, 1), Point3d(5, 6, 7)}, 2, 2, 1, 1);
    auto r = run(Value::Surface(bil), -5, 0, 2);
    BothWays(*r, "Geometry.Translate a surface", [&](Rig& x, const std::string& what) {
      const Value s = x.Item(0);
      const bool ok = x.node->error.empty() && s.kind == Kind::Surface && s.surface;
      Chk(ok, what + ": a surface comes out");
      if (!ok) return;
      const dino8::kernel::Interval du = s.surface->Domain(0), dv = s.surface->Domain(1);
      Chk(s.surface->PointAt(du.max, dv.max).DistanceTo(Point3d(0, 6, 9)) <= 1e-12 && s.surface->PointAt(du.min, dv.min).DistanceTo(Point3d(-5, 0, 2)) <= 1e-12, what + ": the corners (0,6,9) and (-5,0,2)");
    });
  }
  {
    auto r = run(Value::BrepV(dino8::kernel::Brep::Sphere(Point3d(1, -2, 3), 2)), 0.5, 0.25, -8);
    BothWays(*r, "Geometry.Translate a sphere", [&](Rig& x, const std::string& what) {
      const Value b = x.Item(0);
      const bool ok = x.node->error.empty() && b.kind == Kind::Brep && b.brep;
      Chk(ok, what + ": a solid comes out");
      if (!ok) return;
      const dino8::kernel::BoundingBox bb = b.brep->GetTightBoundingBox();
      const double vol = 4.0 / 3.0 * kPi * 8;
      Chk(Near(bb.min.x, -0.5, 1e-9) && Near(bb.max.x, 3.5, 1e-9) && Near(bb.min.y, -3.75, 1e-9) && Near(bb.max.y, 0.25, 1e-9) && Near(bb.min.z, -7, 1e-9) && Near(bb.max.z, -3, 1e-9) && Near(b.brep->Volume(), vol, 1e-6 * vol), what + ": box shifted, volume kept");
    });
  }
  {
    dino8::kernel::Mesh m;
    m.raw().m_V.Append(ON_3fPoint(0, 0, 0));
    m.raw().m_V.Append(ON_3fPoint(1, 0, 0));
    m.raw().m_V.Append(ON_3fPoint(0, 1, 0));
    m.raw().m_F.AppendNew().vi[0] = 0;
    ON_MeshFace& f = m.raw().m_F[0];
    f.vi[1] = 1;
    f.vi[2] = 2;
    f.vi[3] = 2;
    auto r = run(Value::MeshV(m), 0, 0, 5);
    BothWays(*r, "Geometry.Translate a mesh", [&](Rig& x, const std::string& what) {
      const Value v = x.Item(0);
      const bool ok = x.node->error.empty() && v.kind == Kind::Mesh && v.mesh && v.mesh->raw().m_V.Count() == 3;
      Chk(ok, what + ": a mesh with three vertices comes out");
      if (!ok) return;
      const ON_Mesh& om = v.mesh->raw();
      Chk(Near(om.m_V[0].z, 5, 1e-6) && Near(om.m_V[1].x, 1, 1e-6) && Near(om.m_V[1].z, 5, 1e-6) && Near(om.m_V[2].y, 1, 1e-6) && Near(om.m_V[2].z, 5, 1e-6) && Near(om.m_V[0].x, 0, 1e-6), what + ": corners at z = 5, x and y kept");
    });
  }
  {
    auto r = run(V(1, 2, 3), 10, 10, 10);
    r->Solve();
    Chk(r->node->error.empty() && r->Item(0).kind == Kind::Vector && Near(r->Item(0).point.x, 1, 1e-12) && Near(r->Item(0).point.y, 2, 1e-12) && Near(r->Item(0).point.z, 3, 1e-12), "Geometry.Translate: a vector is returned as it was");
    Rig d("Geometry.Translate");
    d.FeedList(0, {P(1, 2, 3)});
    d.Solve();
    Chk(d.node->error.empty() && PointIs(d.Item(0), 1, 2, 3), "Geometry.Translate: the default vector (0,0,0) changes nothing");
    for (const Value& bad : {T("abc"), N(3)}) {
      auto g = run(bad, 1, 1, 1);
      g->Solve();
      Chk(!g->node->error.empty() && g->Out(0).ItemCount() == 0, "Geometry.Translate refuses a " + std::string(KindName(bad.kind)) + " as the geometry");
    }
    Rig none("Geometry.Translate");
    none.FeedList(1, {V(1, 1, 1)});
    none.Solve();
    Chk(!none.node->error.empty() && none.Out(0).ItemCount() == 0, "Geometry.Translate refuses missing geometry");
    for (const Value& bad : {T("abc"), N(3), V(kNaN, 0, 0), V(0, kInf, 0)}) {
      Rig g("Geometry.Translate");
      g.FeedList(0, {P(1, 2, 3)});
      g.FeedList(1, {bad});
      g.Solve();
      Chk(!g.node->error.empty() && g.Out(0).ItemCount() == 0, "Geometry.Translate refuses a bad vector");
    }
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Geometry.Mirror. Clauses: (1) ports Geometry and Plane (default the world XY plane), output Geometry, in Transform > Euclidean; (2) a point p goes to p - 2 ((p - o) . n) n with n the unit normal of the plane (X x Y): the plane x = 2 (origin (2,0,0), X = (0,1,0), Y = (0,0,1), normal (1,0,0)) takes (5,1,1) to (-1,1,1) and
// (2,7,7) to itself; the plane through the origin with X = (1,-1,0)/sqrt 2, Y = (0,0,1) (a mirror along the line y = -x: normal (-1,-1,0)/sqrt 2) takes (3,1,5) to (-1,-3,5); axes that are not unit length count by direction: origin (0,0,1), X = (2,0,0), Y = (0,3,0) takes (1,2,5) to (1,2,-3); the default plane (z = 0) takes (1,2,5) to (1,2,-5);
// a vector is reflected as a direction: (1,2,3) in the plane x = 2 is (-1,2,3); a line (0,0,0)-(4,2,2) in the plane x = 2 is (4,0,0)-(0,2,2); a plane's origin is reflected ((3,0,0) in x = 2 goes to (1,0,0)); a sphere of radius 2 about (5,1,1) in x = 2 has the box centred at (-1,1,1) and keeps its volume magnitude;
// (3) text, a number or nothing as Geometry, a point or text as the Plane and a plane whose axes are parallel are flagged with no output; (4) after .dflow save and load.
D8_EXTRA_TEST(Sq27FlowGeometryMirrorReflectsAcrossThePlane) {
  Chk(InPalette("Geometry.Mirror", "Transform", "Euclidean"), "Geometry.Mirror is in the palette under Transform > Euclidean");
  Chk(Palette("Geometry.Mirror") && PortSignature(Palette("Geometry.Mirror")->inputs) == "Geometry:Any:item, Plane:Plane:item" && PortSignature(Palette("Geometry.Mirror")->outputs) == "Geometry:Any:item", "Geometry.Mirror: ports in order");
  using dino8::kernel::NurbsCurve;
  auto mkplane = [](const Point3d& o, const Vector3d& x, const Vector3d& y) { Plane p; p.origin = o; p.x = x; p.y = y; return Value::PlaneV(p); };
  const Value px2 = mkplane(Point3d(2, 0, 0), Vector3d(0, 1, 0), Vector3d(0, 0, 1));
  const double r2 = std::sqrt(0.5);
  const Value diag = mkplane(Point3d(0, 0, 0), Vector3d(r2, -r2, 0), Vector3d(0, 0, 1));
  const Value scaled = mkplane(Point3d(0, 0, 1), Vector3d(2, 0, 0), Vector3d(0, 3, 0));
  auto run = [&](const Value& g, const Value& pl) {
    auto r = std::make_unique<Rig>("Geometry.Mirror");
    r->FeedList(0, {g});
    r->FeedList(1, {pl});
    return r;
  };
  struct Case { Value pl; Point3d in, want; const char* name; };
  const Case cases[] = {{px2, Point3d(5, 1, 1), Point3d(-1, 1, 1), "plane x = 2"}, {px2, Point3d(2, 7, 7), Point3d(2, 7, 7), "a point on the plane"}, {diag, Point3d(3, 1, 5), Point3d(-1, -3, 5), "the diagonal plane"}, {scaled, Point3d(1, 2, 5), Point3d(1, 2, -3), "axes of other lengths"}};
  for (const Case& cs : cases) {
    auto r = run(P(cs.in.x, cs.in.y, cs.in.z), cs.pl);
    BothWays(*r, std::string("Geometry.Mirror a point in ") + cs.name, [&](Rig& x, const std::string& what) { Chk(x.node->error.empty() && PointIs(x.Item(0), cs.want.x, cs.want.y, cs.want.z, 1e-12), what + ": (" + F(cs.want.x) + "," + F(cs.want.y) + "," + F(cs.want.z) + ")"); });
  }
  {
    Rig d("Geometry.Mirror");
    d.FeedList(0, {P(1, 2, 5)});
    d.Solve();
    Chk(d.node->error.empty() && PointIs(d.Item(0), 1, 2, -5), "Geometry.Mirror: the default plane is z = 0");
    auto v = run(V(1, 2, 3), px2);
    v->Solve();
    Chk(v->node->error.empty() && v->Item(0).kind == Kind::Vector && Near(v->Item(0).point.x, -1, 1e-12) && Near(v->Item(0).point.y, 2, 1e-12) && Near(v->Item(0).point.z, 3, 1e-12), "Geometry.Mirror: a vector is reflected as a direction");
    auto l = run(Value::Curve(NurbsCurve::FromControlPoints({Point3d(0, 0, 0), Point3d(4, 2, 2)}, 1)), px2);
    BothWays(*l, "Geometry.Mirror a line", [&](Rig& x, const std::string& what) {
      const Value c = x.Item(0);
      const bool ok = x.node->error.empty() && c.kind == Kind::Curve && c.curve;
      Chk(ok, what + ": a curve comes out");
      if (ok) Chk(c.curve->raw().PointAtStart().DistanceTo(Point3d(4, 0, 0)) <= 1e-12 && c.curve->raw().PointAtEnd().DistanceTo(Point3d(0, 2, 2)) <= 1e-12, what + ": (4,0,0)-(0,2,2)");
    });
    Plane src;
    src.origin = Point3d(3, 0, 0);
    auto pl = run(Value::PlaneV(src), px2);
    pl->Solve();
    Plane q;
    const bool got = pl->Item(0).kind == Kind::Plane && pl->Item(0).AsPlane(q);
    Chk(pl->node->error.empty() && got && Near(q.origin.x, 1, 1e-12) && Near(q.origin.y, 0, 1e-12) && Near(q.origin.z, 0, 1e-12), "Geometry.Mirror: the origin of a plane is reflected");
    auto sp = run(Value::BrepV(dino8::kernel::Brep::Sphere(Point3d(5, 1, 1), 2)), px2);
    sp->Solve();
    const Value b = sp->Item(0);
    const bool ok = sp->node->error.empty() && b.kind == Kind::Brep && b.brep;
    Chk(ok, "Geometry.Mirror: a sphere comes out as a solid");
    if (ok) {
      const dino8::kernel::BoundingBox bb = b.brep->GetTightBoundingBox();
      const double vol = 4.0 / 3.0 * kPi * 8;
      Chk(Near(bb.min.x, -3, 1e-9) && Near(bb.max.x, 1, 1e-9) && Near(bb.min.y, -1, 1e-9) && Near(bb.max.y, 3, 1e-9) && Near(std::fabs(b.brep->Volume()), vol, 1e-6 * vol), "Geometry.Mirror: the mirrored sphere's box is x -3..1, y -1..3 and its volume magnitude is kept");
    }
    for (const Value& bad : {T("abc"), N(3)}) {
      auto g = run(bad, px2);
      g->Solve();
      Chk(!g->node->error.empty() && g->Out(0).ItemCount() == 0, "Geometry.Mirror refuses a " + std::string(KindName(bad.kind)) + " as the geometry");
    }
    Rig none("Geometry.Mirror");
    none.FeedList(1, {px2});
    none.Solve();
    Chk(!none.node->error.empty() && none.Out(0).ItemCount() == 0, "Geometry.Mirror refuses missing geometry");
    for (const Value& bad : {P(0, 0, 0), T("abc"), mkplane(Point3d(0, 0, 0), Vector3d(1, 0, 0), Vector3d(2, 0, 0))}) {
      auto g = run(P(1, 1, 1), bad);
      g->Solve();
      Chk(!g->node->error.empty() && g->Out(0).ItemCount() == 0, "Geometry.Mirror refuses a bad Plane (" + std::string(KindName(bad.kind)) + ")");
    }
  }
}

}  // namespace

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
