// Squad "flow", wave 27, vector and point components in the Dynamo style: Vector.Add, Vector.Subtract, Vector.Cross, Vector.Normalize, Vector.ZAxis, Vector.ByTwoPoints, Point.X, Point.Y, Point.Z, Point.Origin
// and Plane.YZ. Each test builds a real Flow graph around the component, solves it headlessly, saves it to .dflow text, reloads and solves again. Every expected value is a hand-worked sum, difference,
// cross product or length written in the comment next to it (the cross product is also checked against the Lagrange identity); nothing is read back from the component under test.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;

std::string F(double x) { char b[48]; std::snprintf(b, sizeof b, "%.10g", x); return b; }
const double kNaN = std::nan("");
const double kInf = 1.0 / 0.0 * 1.0;

bool IsVec(const Value& v, double x, double y, double z, double tol = 1e-12) { return v.kind == Kind::Vector && Near(v.point.x, x, tol) && Near(v.point.y, y, tol) && Near(v.point.z, z, tol); }
std::string Show(const Value& v) { return F(v.point.x) + "," + F(v.point.y) + "," + F(v.point.z); }

// The shared check of the three two-vector components: ports A and B (default 0,0,0) in, Vector out, in Vector > Vector; hand-worked cases; defaults; a point read as a vector; refusals.
struct PairCase { double a[3], b[3], want[3]; };
void CheckVectorPair(const char* type, const std::vector<PairCase>& cases, const PairCase& pointCase) {
  Chk(InPalette(type, "Vector", "Vector"), std::string(type) + " is in the palette under Vector > Vector");
  Chk(Palette(type) && PortSignature(Palette(type)->inputs) == "A:Vector:item, B:Vector:item" && PortSignature(Palette(type)->outputs) == "Vector:Vector:item", std::string(type) + ": ports in order");
  for (const PairCase& cs : cases) {
    Rig r(type);
    r.FeedList(0, {V(cs.a[0], cs.a[1], cs.a[2])});
    r.FeedList(1, {V(cs.b[0], cs.b[1], cs.b[2])});
    BothWays(r, std::string(type) + " (" + F(cs.a[0]) + "," + F(cs.a[1]) + "," + F(cs.a[2]) + ") (" + F(cs.b[0]) + "," + F(cs.b[1]) + "," + F(cs.b[2]) + ")", [&](Rig& x, const std::string& what) {
      Chk(x.node->error.empty() && IsVec(x.Item(0), cs.want[0], cs.want[1], cs.want[2]), what + ": (" + F(cs.want[0]) + "," + F(cs.want[1]) + "," + F(cs.want[2]) + ") (got " + Show(x.Item(0)) + ")");
    });
  }
  Rig z(type);
  z.Solve();
  Chk(z.node->error.empty() && IsVec(z.Item(0), 0, 0, 0), std::string(type) + ": the defaults A = B = (0,0,0) give the zero vector");
  {  // a point as A and a vector as B: the point is read as the vector from the origin
    Rig p(type);
    p.FeedList(0, {P(pointCase.a[0], pointCase.a[1], pointCase.a[2])});
    p.FeedList(1, {V(pointCase.b[0], pointCase.b[1], pointCase.b[2])});
    p.Solve();
    Chk(p.node->error.empty() && IsVec(p.Item(0), pointCase.want[0], pointCase.want[1], pointCase.want[2]), std::string(type) + ": a point as A is read as a vector");
  }
  for (int port : {0, 1}) {
    Rig t(type);
    t.FeedList(port, {T("abc")});
    t.Solve();
    Chk(!t.node->error.empty() && t.Out(0).ItemCount() == 0, std::string(type) + " refuses text on input " + std::to_string(port));
    Rig n(type);
    n.FeedList(port, {N(3)});
    n.Solve();
    Chk(!n.node->error.empty() && n.Out(0).ItemCount() == 0, std::string(type) + " refuses a number on input " + std::to_string(port));
    for (int part = 0; part < 3; ++part) {
      double bad[3] = {1, 2, 3};
      bad[part] = (part == 1) ? kInf : kNaN;
      Rig b(type);
      b.FeedList(port, {V(bad[0], bad[1], bad[2])});
      b.Solve();
      Chk(!b.node->error.empty() && b.Out(0).ItemCount() == 0, std::string(type) + " refuses a non-finite part " + std::to_string(part) + " on input " + std::to_string(port));
    }
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Vector.Add. Clauses: (1) ports A and B (default 0,0,0), output Vector, in Vector > Vector; (2) the sum part by part: (1,2,3) + (10,20,30) = (11,22,33); (-1.5,0,2) + (1.5,-4,-2) = (0,-4,0); (1,0,0) + (0,2,0) = (1,2,0) (the parts do not mix); (0,0,5) + (0,0,0) = (0,0,5);
// (0.25,-0.5,8) + (0.25,-0.5,8) = (0.5,-1,16); (2) the defaults give the zero vector; a point as A is read as the vector to it ((1,1,1) + (1,2,3) = (2,3,4)); (3) text, a number and a NaN or infinite part are flagged with no output on either input; (4) after .dflow save and load.
D8_EXTRA_TEST(Sq27FlowVectorAddByParts) {
  CheckVectorPair("Vector.Add",
                  {{{1, 2, 3}, {10, 20, 30}, {11, 22, 33}}, {{-1.5, 0, 2}, {1.5, -4, -2}, {0, -4, 0}}, {{1, 0, 0}, {0, 2, 0}, {1, 2, 0}}, {{0, 0, 5}, {0, 0, 0}, {0, 0, 5}}, {{0.25, -0.5, 8}, {0.25, -0.5, 8}, {0.5, -1, 16}}},
                  {{1, 1, 1}, {1, 2, 3}, {2, 3, 4}});
}

// ---------------------------------------------------------------------------------------------------------------------
// Vector.Subtract. Clauses: (1) ports A and B (default 0,0,0), output Vector, in Vector > Vector; (2) the difference A - B part by part: (5,7,9) - (1,2,3) = (4,5,6); the order matters: (1,2,3) - (5,7,9) = (-4,-5,-6); (3,3,3) - (3,3,3) = (0,0,0); (1,0,0) - (0,2,0) = (1,-2,0);
// (0,0,0) - (0.5,-0.25,4) = (-0.5,0.25,-4); (3) the defaults give the zero vector; a point as A is read as the vector to it ((5,5,5) - (1,2,3) = (4,3,2)); (4) text, a number and a NaN or infinite part are flagged with no output on either input; (5) after .dflow save and load.
D8_EXTRA_TEST(Sq27FlowVectorSubtractByParts) {
  CheckVectorPair("Vector.Subtract",
                  {{{5, 7, 9}, {1, 2, 3}, {4, 5, 6}}, {{1, 2, 3}, {5, 7, 9}, {-4, -5, -6}}, {{3, 3, 3}, {3, 3, 3}, {0, 0, 0}}, {{1, 0, 0}, {0, 2, 0}, {1, -2, 0}}, {{0, 0, 0}, {0.5, -0.25, 4}, {-0.5, 0.25, -4}}},
                  {{5, 5, 5}, {1, 2, 3}, {4, 3, 2}});
}

// ---------------------------------------------------------------------------------------------------------------------
// Vector.Cross. Clauses: (1) ports A and B (default 0,0,0), output Vector, in Vector > Vector; (2) the right-handed cross product: X x Y = Z, Y x Z = X, Z x X = Y and the reverse order flips the sign (Y x X = -Z); (1,2,3) x (4,5,6) = (2 x 6 - 3 x 5, 3 x 4 - 1 x 6, 1 x 5 - 2 x 4) = (-3,6,-3);
// parallel vectors ((1,2,3) x (2,4,6)) and a zero vector give (0,0,0); (3) for 8 scattered pairs the result is at right angles to both inputs and its squared length is |A|^2 |B|^2 - (A.B)^2 (the Lagrange identity); (4) the defaults give the zero vector, a point as A is read as a vector;
// (5) text, a number and a NaN or infinite part are flagged with no output on either input; (6) after .dflow save and load.
D8_EXTRA_TEST(Sq27FlowVectorCrossProduct) {
  CheckVectorPair("Vector.Cross",
                  {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, {{0, 1, 0}, {0, 0, 1}, {1, 0, 0}}, {{0, 0, 1}, {1, 0, 0}, {0, 1, 0}}, {{0, 1, 0}, {1, 0, 0}, {0, 0, -1}}, {{1, 2, 3}, {4, 5, 6}, {-3, 6, -3}}, {{1, 2, 3}, {2, 4, 6}, {0, 0, 0}},
                   {{0, 0, 0}, {4, 5, 6}, {0, 0, 0}}, {{2, 0, 0}, {0, 3, 0}, {0, 0, 6}}},
                  {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}});
  const double pairs[8][6] = {{1, 2, 3, -2, 0.5, 4}, {0.3, -1.2, 2.5, 7, 1, -3}, {-4, 4, 1, 0.2, 0.1, 0.9}, {10, 0, 0, 3, 3, 3}, {0, 5, -2, 1, 1, 0}, {1e-3, 2e-3, -1e-3, 5, -6, 7}, {2, 2, 2, 2, 2, 3}, {-1, -2, -3, 4, -5, 6}};
  for (const auto& p : pairs) {
    Rig r("Vector.Cross");
    r.FeedList(0, {V(p[0], p[1], p[2])});
    r.FeedList(1, {V(p[3], p[4], p[5])});
    r.Solve();
    const Value c = r.Item(0);
    const double aa = p[0] * p[0] + p[1] * p[1] + p[2] * p[2], bb = p[3] * p[3] + p[4] * p[4] + p[5] * p[5], ab = p[0] * p[3] + p[1] * p[4] + p[2] * p[5];
    const double ca = c.point.x * p[0] + c.point.y * p[1] + c.point.z * p[2], cb = c.point.x * p[3] + c.point.y * p[4] + c.point.z * p[5];
    const double len2 = c.point.x * c.point.x + c.point.y * c.point.y + c.point.z * c.point.z;
    Chk(r.node->error.empty() && std::fabs(ca) <= 1e-12 * std::sqrt(aa * len2) + 1e-15 && std::fabs(cb) <= 1e-12 * std::sqrt(bb * len2) + 1e-15 && Near(len2, aa * bb - ab * ab, 1e-12 * (aa * bb + 1e-30)),
        "Vector.Cross of the pair " + F(p[0]) + "," + F(p[1]) + "," + F(p[2]) + " x " + F(p[3]) + "," + F(p[4]) + "," + F(p[5]) + " is orthogonal with the Lagrange length");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Vector.Normalize. Clauses: (1) port Vector (default 0,0,1), output Vector, in Vector > Vector; (2) the same direction at length 1: (3,4,0) gives (0.6,0.8,0), (0,0,-5) gives (0,0,-1), (1,1,1) gives (1/sqrt 3 each), (-2,0,0) gives (-1,0,0); (-1,2,-2) (length 3) gives (-1/3,2/3,-2/3);
// the default (0,0,1) gives (0,0,1); (3) very small and very large vectors keep their direction: (1e-200,0,0) gives (1,0,0), (1e-200,1e-200,0) gives (sqrt 0.5, sqrt 0.5, 0), (1e200,0,-1e200) gives (sqrt 0.5, 0, -sqrt 0.5); (4) the zero vector, a NaN or infinite part, text and a number
// are flagged with no output; (5) a point is read as the vector to it; (6) after .dflow save and load.
D8_EXTRA_TEST(Sq27FlowVectorNormalizeKeepsDirection) {
  Chk(InPalette("Vector.Normalize", "Vector", "Vector"), "Vector.Normalize is in the palette under Vector > Vector");
  Chk(Palette("Vector.Normalize") && PortSignature(Palette("Vector.Normalize")->inputs) == "Vector:Vector:item" && PortSignature(Palette("Vector.Normalize")->outputs) == "Vector:Vector:item", "Vector.Normalize: ports");
  const double s3 = 1.0 / std::sqrt(3.0), h = std::sqrt(0.5);
  struct Case { double in[3], want[3]; };
  const Case cases[] = {{{3, 4, 0}, {0.6, 0.8, 0}}, {{0, 0, -5}, {0, 0, -1}}, {{1, 1, 1}, {s3, s3, s3}}, {{-2, 0, 0}, {-1, 0, 0}}, {{-1, 2, -2}, {-1.0 / 3, 2.0 / 3, -2.0 / 3}}, {{1e-200, 0, 0}, {1, 0, 0}}, {{1e-200, 1e-200, 0}, {h, h, 0}}, {{1e200, 0, -1e200}, {h, 0, -h}}};
  for (const Case& cs : cases) {
    Rig r("Vector.Normalize");
    r.FeedList(0, {V(cs.in[0], cs.in[1], cs.in[2])});
    BothWays(r, "Vector.Normalize (" + F(cs.in[0]) + "," + F(cs.in[1]) + "," + F(cs.in[2]) + ")", [&](Rig& x, const std::string& what) {
      Chk(x.node->error.empty() && IsVec(x.Item(0), cs.want[0], cs.want[1], cs.want[2], 1e-15), what + ": (" + F(cs.want[0]) + "," + F(cs.want[1]) + "," + F(cs.want[2]) + ") (got " + Show(x.Item(0)) + ")");
    });
  }
  {
    Rig d("Vector.Normalize");
    d.Solve();
    Chk(d.node->error.empty() && IsVec(d.Item(0), 0, 0, 1), "Vector.Normalize: the default (0,0,1) stays (0,0,1)");
    Rig p("Vector.Normalize");
    p.FeedList(0, {P(0, -3, 4)});
    p.Solve();
    Chk(p.node->error.empty() && IsVec(p.Item(0), 0, -0.6, 0.8), "Vector.Normalize: a point is read as the vector to it");
    Rig z("Vector.Normalize");
    z.FeedList(0, {V(0, 0, 0)});
    z.Solve();
    Chk(!z.node->error.empty() && z.Out(0).ItemCount() == 0, "Vector.Normalize refuses the zero vector");
    Rig t("Vector.Normalize");
    t.FeedList(0, {T("abc")});
    t.Solve();
    Chk(!t.node->error.empty() && t.Out(0).ItemCount() == 0, "Vector.Normalize refuses text");
    Rig n("Vector.Normalize");
    n.FeedList(0, {N(2)});
    n.Solve();
    Chk(!n.node->error.empty() && n.Out(0).ItemCount() == 0, "Vector.Normalize refuses a number");
    for (int part = 0; part < 3; ++part) {
      double bad[3] = {1, 2, 3};
      bad[part] = part == 2 ? kInf : kNaN;
      Rig b("Vector.Normalize");
      b.FeedList(0, {V(bad[0], bad[1], bad[2])});
      b.Solve();
      Chk(!b.node->error.empty() && b.Out(0).ItemCount() == 0, "Vector.Normalize refuses a non-finite part " + std::to_string(part));
    }
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Vector.ZAxis. Clauses: (1) no inputs, output Vector, in Vector > Vector; (2) the output is the vector (0,0,1) exactly, of kind Vector; after .dflow save and load too.
D8_EXTRA_TEST(Sq27FlowVectorZAxisIsUnitZ) {
  Chk(InPalette("Vector.ZAxis", "Vector", "Vector"), "Vector.ZAxis is in the palette under Vector > Vector");
  Chk(Palette("Vector.ZAxis") && Palette("Vector.ZAxis")->inputs.empty() && PortSignature(Palette("Vector.ZAxis")->outputs) == "Vector:Vector:item", "Vector.ZAxis: no inputs, one Vector output");
  Rig r("Vector.ZAxis");
  BothWays(r, "Vector.ZAxis", [&](Rig& x, const std::string& what) {
    Chk(x.node->error.empty() && x.Out(0).ItemCount() == 1 && x.Item(0).kind == Kind::Vector && x.Item(0).point.x == 0 && x.Item(0).point.y == 0 && x.Item(0).point.z == 1, what + ": (0,0,1) exactly (got " + Show(x.Item(0)) + ")");
  });
}

// ---------------------------------------------------------------------------------------------------------------------
// Vector.ByTwoPoints. Clauses: (1) ports Start and End (default origin), output Vector, in Vector > Vector; (2) the vector from Start to End, End - Start: (1,2,3) to (4,6,8) is (3,4,5); the reverse is (-3,-4,-5); equal points give (0,0,0); (0,0,0) to (0.5,-0.25,4) is (0.5,-0.25,4);
// (-2,1,1) to (-2,1,5) is (0,0,4); (3) the defaults give the zero vector, and End alone at (2,3,4) gives (2,3,4) (Start defaults to the origin); (4) text, a number and a NaN or infinite part are flagged with no output; (5) after .dflow save and load.
D8_EXTRA_TEST(Sq27FlowVectorByTwoPointsIsEndMinusStart) {
  Chk(InPalette("Vector.ByTwoPoints", "Vector", "Vector"), "Vector.ByTwoPoints is in the palette under Vector > Vector");
  Chk(Palette("Vector.ByTwoPoints") && PortSignature(Palette("Vector.ByTwoPoints")->inputs) == "Start:Point:item, End:Point:item" && PortSignature(Palette("Vector.ByTwoPoints")->outputs) == "Vector:Vector:item", "Vector.ByTwoPoints: ports in order");
  struct Case { double s[3], e[3], want[3]; };
  const Case cases[] = {{{1, 2, 3}, {4, 6, 8}, {3, 4, 5}}, {{4, 6, 8}, {1, 2, 3}, {-3, -4, -5}}, {{7, 7, 7}, {7, 7, 7}, {0, 0, 0}}, {{0, 0, 0}, {0.5, -0.25, 4}, {0.5, -0.25, 4}}, {{-2, 1, 1}, {-2, 1, 5}, {0, 0, 4}}};
  for (const Case& cs : cases) {
    Rig r("Vector.ByTwoPoints");
    r.FeedList(0, {P(cs.s[0], cs.s[1], cs.s[2])});
    r.FeedList(1, {P(cs.e[0], cs.e[1], cs.e[2])});
    BothWays(r, "Vector.ByTwoPoints (" + F(cs.s[0]) + "," + F(cs.s[1]) + "," + F(cs.s[2]) + ") to (" + F(cs.e[0]) + "," + F(cs.e[1]) + "," + F(cs.e[2]) + ")", [&](Rig& x, const std::string& what) {
      Chk(x.node->error.empty() && IsVec(x.Item(0), cs.want[0], cs.want[1], cs.want[2]), what + ": (" + F(cs.want[0]) + "," + F(cs.want[1]) + "," + F(cs.want[2]) + ") (got " + Show(x.Item(0)) + ")");
    });
  }
  Rig z("Vector.ByTwoPoints");
  z.Solve();
  Chk(z.node->error.empty() && IsVec(z.Item(0), 0, 0, 0), "Vector.ByTwoPoints: the defaults give the zero vector");
  Rig e("Vector.ByTwoPoints");
  e.Set(1, P(2, 3, 4));
  e.Solve();
  Chk(e.node->error.empty() && IsVec(e.Item(0), 2, 3, 4), "Vector.ByTwoPoints: Start defaults to the origin");
  for (int port : {0, 1}) {
    Rig t("Vector.ByTwoPoints");
    t.FeedList(port, {T("abc")});
    t.Solve();
    Chk(!t.node->error.empty() && t.Out(0).ItemCount() == 0, "Vector.ByTwoPoints refuses text on input " + std::to_string(port));
    Rig n("Vector.ByTwoPoints");
    n.FeedList(port, {N(1)});
    n.Solve();
    Chk(!n.node->error.empty() && n.Out(0).ItemCount() == 0, "Vector.ByTwoPoints refuses a number on input " + std::to_string(port));
    Rig b("Vector.ByTwoPoints");
    b.FeedList(port, {P(1, kNaN, 3)});
    b.Solve();
    Chk(!b.node->error.empty() && b.Out(0).ItemCount() == 0, "Vector.ByTwoPoints refuses a NaN part on input " + std::to_string(port));
    Rig i("Vector.ByTwoPoints");
    i.FeedList(port, {P(1, 2, kInf)});
    i.Solve();
    Chk(!i.node->error.empty() && i.Out(0).ItemCount() == 0, "Vector.ByTwoPoints refuses an infinite part on input " + std::to_string(port));
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Point.X, Point.Y and Point.Z. Clauses: (1) port Point (default origin), output Number (named X, Y or Z), in Vector > Point; (2) the one coordinate of the point: (7,-8,9) gives 7, -8 and 9 for X, Y and Z (the others give the other two, never the same), (0.5,-0.25,1e9) gives 0.5, -0.25, 1e9;
// the default gives 0; a vector is read as the point at its tip ((4,5,6) gives 4, 5, 6); (3) text, a number and a NaN or infinite part (in any coordinate, also the ones not asked for) are flagged with no output; (4) after .dflow save and load.
void CheckPointCoordinate(int axis) {
  const char* const names[3] = {"Point.X", "Point.Y", "Point.Z"};
  const char* const outs[3] = {"X", "Y", "Z"};
  const std::string type = names[axis];
  Chk(InPalette(type, "Vector", "Point"), type + " is in the palette under Vector > Point");
  Chk(Palette(type) && PortSignature(Palette(type)->inputs) == "Point:Point:item" && PortSignature(Palette(type)->outputs) == std::string(outs[axis]) + ":Number:item", type + ": ports");
  const double pts[2][3] = {{7, -8, 9}, {0.5, -0.25, 1e9}};
  for (const auto& p : pts) {
    Rig r(type);
    r.FeedList(0, {P(p[0], p[1], p[2])});
    BothWays(r, type + " of (" + F(p[0]) + "," + F(p[1]) + "," + F(p[2]) + ")", [&](Rig& x, const std::string& what) {
      Chk(x.node->error.empty() && x.Item(0).kind == Kind::Number && x.Item(0).num == p[axis], what + ": " + F(p[axis]) + " (got " + F(x.Num(0)) + ")");
    });
  }
  Rig d(type);
  d.Solve();
  Chk(d.node->error.empty() && d.Item(0).kind == Kind::Number && d.Item(0).num == 0, type + ": the default point gives 0");
  Rig v(type);
  v.FeedList(0, {V(4, 5, 6)});
  v.Solve();
  Chk(v.node->error.empty() && v.Item(0).num == 4.0 + axis, type + ": a vector is read as the point at its tip");
  Rig t(type);
  t.FeedList(0, {T("abc")});
  t.Solve();
  Chk(!t.node->error.empty() && t.Out(0).ItemCount() == 0, type + " refuses text");
  Rig n(type);
  n.FeedList(0, {N(2)});
  n.Solve();
  Chk(!n.node->error.empty() && n.Out(0).ItemCount() == 0, type + " refuses a number");
  for (int part = 0; part < 3; ++part) {
    double bad[3] = {1, 2, 3};
    bad[part] = part == 1 ? kInf : kNaN;
    Rig b(type);
    b.FeedList(0, {P(bad[0], bad[1], bad[2])});
    b.Solve();
    Chk(!b.node->error.empty() && b.Out(0).ItemCount() == 0, type + " refuses a non-finite coordinate " + std::to_string(part));
  }
}
D8_EXTRA_TEST(Sq27FlowPointXCoordinate) { CheckPointCoordinate(0); }
D8_EXTRA_TEST(Sq27FlowPointYCoordinate) { CheckPointCoordinate(1); }
D8_EXTRA_TEST(Sq27FlowPointZCoordinate) { CheckPointCoordinate(2); }

// ---------------------------------------------------------------------------------------------------------------------
// Point.Origin. Clauses: (1) no inputs, output Point, in Vector > Point; (2) the output is the point (0,0,0) exactly, of kind Point (not a vector); after .dflow save and load too.
D8_EXTRA_TEST(Sq27FlowPointOriginIsZero) {
  Chk(InPalette("Point.Origin", "Vector", "Point"), "Point.Origin is in the palette under Vector > Point");
  Chk(Palette("Point.Origin") && Palette("Point.Origin")->inputs.empty() && PortSignature(Palette("Point.Origin")->outputs) == "Point:Point:item", "Point.Origin: no inputs, one Point output");
  Rig r("Point.Origin");
  BothWays(r, "Point.Origin", [&](Rig& x, const std::string& what) {
    Chk(x.node->error.empty() && x.Out(0).ItemCount() == 1 && x.Item(0).kind == Kind::Point && x.Item(0).point.x == 0 && x.Item(0).point.y == 0 && x.Item(0).point.z == 0, what + ": (0,0,0) exactly");
  });
}

// ---------------------------------------------------------------------------------------------------------------------
// Plane.YZ. Clauses: (1) no inputs, output Plane, in Vector > Plane; (2) the world YZ plane: origin (0,0,0), X axis (0,1,0), Y axis (0,0,1), so the normal X x Y = (1,0,0) (hand cross product: (1*1 - 0*0, 0*0 - 0*1, 0*0 - 1*0)); (3) points of the plane have x = 0: the plane's point at (u,v) = (2,3) is (0,2,3);
// after .dflow save and load too.
D8_EXTRA_TEST(Sq27FlowPlaneYzIsTheWorldYzPlane) {
  Chk(InPalette("Plane.YZ", "Vector", "Plane"), "Plane.YZ is in the palette under Vector > Plane");
  Chk(Palette("Plane.YZ") && Palette("Plane.YZ")->inputs.empty() && PortSignature(Palette("Plane.YZ")->outputs) == "Plane:Plane:item", "Plane.YZ: no inputs, one Plane output");
  Rig r("Plane.YZ");
  BothWays(r, "Plane.YZ", [&](Rig& x, const std::string& what) {
    Plane p;
    const bool got = x.Item(0).kind == Kind::Plane && x.Item(0).AsPlane(p);
    Chk(x.node->error.empty() && got && p.origin.x == 0 && p.origin.y == 0 && p.origin.z == 0 && Near(p.x.x, 0, 0) && Near(p.x.y, 1, 0) && Near(p.x.z, 0, 0) && Near(p.y.x, 0, 0) && Near(p.y.y, 0, 0) && Near(p.y.z, 1, 0), what + ": origin and axes");
    const Vector3d n = p.Normal();
    const Point3d q = p.At(2, 3);
    Chk(got && Near(n.x, 1, 1e-15) && Near(n.y, 0, 1e-15) && Near(n.z, 0, 1e-15) && Near(q.x, 0, 1e-15) && Near(q.y, 2, 1e-15) && Near(q.z, 3, 1e-15), what + ": normal (1,0,0), the point at (2,3) is (0,2,3)");
  });
}

}  // namespace

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
