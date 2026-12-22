// Squad "flow", wave 26, sets and small geometry components: Symmetric Difference, Stream Filter, Collinear, Plane.ByLineAndPoint and Point.ByCylindricalCoordinates.
// Each test builds a real Flow graph around the component, solves it headlessly, saves it to .dflow text, reloads and solves again. Every expected value is a hand-worked
// set, tree, distance or frame; nothing is read back from the component under test.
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
std::string ItemsText(const Rig& r, int port) {
  std::string s;
  for (const Value& v : r.Items(port)) s += (s.empty() ? "" : ",") + v.AsText();
  return s;
}

// ---------------------------------------------------------------------------------------------------------------------
// Symmetric Difference. Clauses: (1) ports Set A and Set B in (lists), Difference out; (2) the items in exactly one set, A's own first then B's, each once, in order of first appearance: {1,2,3,4} and {3,4,5,6} give {1,2,5,6}; {5,1} and {9,0} give {5,1,9,0}; repeats collapse ({1,2,2,3} and {3,4,4} give {1,2,4});
// one empty set gives the other set without repeats; equal sets, and two empty sets, give nothing; (3) text compares by content, case counts ({"a","b"} and {"b","c"} give {"a","c"}, "A" and "a" differ); (4) a whole number and the same value as a decimal number are the same item; (5) points compare by coordinates ({(0,0,0),(1,1,1)} and
// {(1,1,1),(2,2,2)} give {(0,0,0),(2,2,2)}), a point and a vector with the same coordinates are different items; (6) an item that is not a number, text, point or vector (a curve) in either set is flagged and nothing comes out; (7) the same after .dflow save and load.
D8_EXTRA_TEST(Sq26FlowSymmetricDifferenceOfSets) {
  Chk(InPalette("Symmetric Difference", "Sets", "Sets"), "Symmetric Difference is in the palette under Sets > Sets");
  Chk(Palette("Symmetric Difference") && PortSignature(Palette("Symmetric Difference")->inputs) == "Set A:Any:list, Set B:Any:list" && PortSignature(Palette("Symmetric Difference")->outputs) == "Difference:Any:item", "Symmetric Difference: ports in order");
  auto nums = [](const std::vector<double>& xs) { std::vector<Value> v; for (double x : xs) v.push_back(N(x)); return v; };
  auto texts = [](const std::vector<std::string>& xs) { std::vector<Value> v; for (const std::string& x : xs) v.push_back(T(x)); return v; };
  struct Case { const char* name; std::vector<Value> a, b; std::string want; };
  // the points are compared by kind and coordinates, not by their text form
  auto same_items = [](const Rig& r, const std::vector<Value>& want) {
    const std::vector<Value> got = r.Items(0);
    if (got.size() != want.size()) return false;
    for (size_t i = 0; i < got.size(); ++i)
      if (got[i].kind != want[i].kind || got[i].point.x != want[i].point.x || got[i].point.y != want[i].point.y || got[i].point.z != want[i].point.z) return false;
    return true;
  };
  const Case cases[] = {
      {"overlap", nums({1, 2, 3, 4}), nums({3, 4, 5, 6}), "1,2,5,6"},
      {"order of first appearance", nums({5, 1}), nums({9, 0}), "5,1,9,0"},
      {"repeats collapse", nums({1, 2, 2, 3}), nums({3, 4, 4}), "1,2,4"},
      {"A empty", {}, nums({7, 8, 7}), "7,8"},
      {"B empty", nums({1, 1, 2}), {}, "1,2"},
      {"equal sets", nums({1, 2, 3}), nums({3, 2, 1}), ""},
      {"both empty", {}, {}, ""},
      {"text", texts({"a", "b"}), texts({"b", "c"}), "a,c"},
      {"text case", texts({"A"}), texts({"a"}), "A,a"},
      {"integer and number", {I(2), I(3)}, {N(2), N(5)}, "3,5"},
      {"points", {P(0, 0, 0), P(1, 1, 1)}, {P(1, 1, 1), P(2, 2, 2)}, "@"},
      {"a point is not a vector", {P(1, 1, 1)}, {V(1, 1, 1)}, "@"},
      {"a number is not text", {N(1)}, {T("x")}, "1,x"},
      {"zero is not text", {N(0)}, {T("zero")}, "0,zero"},
      {"zero is not a point", {N(0)}, {P(0, 0, 0)}, "@zero"},
      {"points sharing x only", {P(1, 2, 3)}, {P(1, 0, 0)}, "@x"},
      {"points sharing y only", {P(1, 2, 3)}, {P(0, 2, 0)}, "@y"},
      {"points sharing z only", {P(1, 2, 3)}, {P(0, 0, 3)}, "@z"},
      {"points sharing y and z", {P(1, 2, 3)}, {P(9, 2, 3)}, "@yz"},
  };
  for (const Case& cs : cases) {
    Rig r("Symmetric Difference");
    if (!cs.a.empty()) r.FeedList(0, cs.a);
    if (!cs.b.empty()) r.FeedList(1, cs.b);
    BothWays(r, std::string("Symmetric Difference ") + cs.name, [&](Rig& x, const std::string& what) {
      if (!cs.want.empty() && cs.want[0] == '@') {
        // the expected items are the two sets' items in the order A then B (nothing is shared in these cases), except for "points" and "a point is not a vector"
        std::vector<Value> want = cs.a;
        want.insert(want.end(), cs.b.begin(), cs.b.end());
        if (std::string(cs.name) == "points") want = {P(0, 0, 0), P(2, 2, 2)};
        Chk(x.node->error.empty() && same_items(x, want), what + ": the expected items with their kinds (got " + ItemsText(x, 0) + ")");
      } else {
        Chk(x.node->error.empty() && ItemsText(x, 0) == cs.want, what + ": {" + cs.want + "} (got {" + ItemsText(x, 0) + "})");
      }
    });
  }
  {  // the kind of an item is kept, so a point stays a point and a vector a vector
    Rig r("Symmetric Difference");
    r.FeedList(0, {P(1, 1, 1)});
    r.FeedList(1, {V(1, 1, 1)});
    r.Solve();
    Chk(r.Out(0).ItemCount() == 2 && r.Item(0, 0).kind == Kind::Point && r.Item(0, 1).kind == Kind::Vector, "Symmetric Difference: the point and the vector both stay, with their kinds");
  }
  {
    Rig r("Symmetric Difference");
    r.FeedList(0, {N(1), Value::Curve(bl::PolyCurve({Point3d(0, 0, 0), Point3d(1, 0, 0)}, false))});
    r.FeedList(1, {N(2)});
    r.Solve();
    Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0, "Symmetric Difference: a curve in Set A is flagged, nothing comes out");
    Rig q("Symmetric Difference");
    q.FeedList(0, {N(1)});
    q.FeedList(1, {Value::Curve(bl::PolyCurve({Point3d(0, 0, 0), Point3d(1, 0, 0)}, false))});
    q.Solve();
    Chk(!q.node->error.empty() && q.Out(0).ItemCount() == 0, "Symmetric Difference: a curve in Set B is flagged, nothing comes out");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Stream Filter. Clauses: (1) ports Gate (default 0), Stream 0 to Stream 3 (trees) in; Stream out; (2) Gate 0, 1, 2, 3 each pass exactly the tree of that stream, branch paths and item order unchanged ({0}[1,2];{1}[3] stays {0}[1,2];{1}[3]; a deeper path {2;1}[x] stays {2;1}[x]); the other
// streams are dropped; (3) the default gate passes Stream 0; (4) a chosen stream with no data gives an empty output and no error; (5) a Gate of 4, -1, 1.5 or NaN is flagged, nothing comes out; (6) the same after .dflow save and load.
D8_EXTRA_TEST(Sq26FlowStreamFilterPassesOneStream) {
  Chk(InPalette("Stream Filter", "Sets", "Tree"), "Stream Filter is in the palette under Sets > Tree");
  Chk(Palette("Stream Filter") && PortSignature(Palette("Stream Filter")->inputs) == "Gate:Integer:item, Stream 0:Any:tree, Stream 1:Any:tree, Stream 2:Any:tree, Stream 3:Any:tree" && PortSignature(Palette("Stream Filter")->outputs) == "Stream:Any:item",
      "Stream Filter: ports in order");
  Tree t0, t1, t2, t3;
  t0.Add(N(1), {0}); t0.Add(N(2), {0}); t0.Add(N(3), {1});
  t1.Add(T("p"), {0}); t1.Add(T("q"), {0});
  t2.Add(T("x"), {2, 1});
  t3.Add(N(10), {5}); t3.Add(N(11), {5}); t3.Add(N(12), {6}); t3.Add(N(13), {5});
  const std::string want[4] = {"{0}[1,2];{1}[3]", "{0}[p,q]", "{2;1}[x]", "{5}[10,11,13];{6}[12]"};
  const Tree* trees[4] = {&t0, &t1, &t2, &t3};
  for (int g = 0; g < 4; ++g) {
    Rig r("Stream Filter");
    r.FeedList(0, {I(g)});
    for (int i = 0; i < 4; ++i) r.Feed(1 + i, *trees[i]);
    BothWays(r, "Stream Filter gate " + std::to_string(g), [&](Rig& x, const std::string& what) {
      Chk(x.node->error.empty() && Dump(x.Out(0)) == want[g], what + ": " + want[g] + " (got " + Dump(x.Out(0)) + ")");
    });
  }
  {
    Rig r("Stream Filter");
    for (int i = 0; i < 4; ++i) r.Feed(1 + i, *trees[i]);
    r.Solve();
    Chk(r.node->error.empty() && Dump(r.Out(0)) == want[0], "Stream Filter: the default gate is 0");
  }
  {
    Rig r("Stream Filter");
    r.FeedList(0, {I(2)});
    r.Feed(1, t0);
    r.Solve();
    Chk(r.node->error.empty() && r.Out(0).ItemCount() == 0, "Stream Filter: a chosen stream with no data gives an empty output and no error");
  }
  {
    const double nan = std::nan("");
    for (double g : {4.0, -1.0, 1.5, nan}) {
      Rig r("Stream Filter");
      r.FeedNums(0, {g});
      for (int i = 0; i < 4; ++i) r.Feed(1 + i, *trees[i]);
      r.Solve();
      Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0, "Stream Filter: a gate of " + F(g) + " is flagged, nothing comes out");
    }
    Rig t("Stream Filter");
    t.FeedList(0, {T("abc")});
    for (int i = 0; i < 4; ++i) t.Feed(1 + i, *trees[i]);
    t.Solve();
    Chk(!t.node->error.empty() && t.Out(0).ItemCount() == 0, "Stream Filter: text for the gate is flagged, nothing comes out");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Collinear. Clauses: (1) ports Points (list), Tolerance (default 1e-6) in; Collinear (boolean) and Deviation out; (2) the line is the one through the two points farthest apart: (0,0,0) (1,1,0) (10,0,0) has the farthest pair (0,0,0)-(10,0,0) and deviation 1 (a line through the first two points would give 7.07), the same
// points in another order (5,1,0) (0,0,0) (10,0,0) also give 1; (3) Deviation is the largest distance from that line: (0,0,0) (10,0,0) (5,1,0) gives exactly 1; (0,0,0) (0,0,4) (3,0,2) gives 3; the oblique line (0,0,0) (1,2,2) (3,6,6) (2,4,4.5) gives sqrt(11.25) / 9; (4) Collinear is true when Deviation is no more than the Tolerance, boundary
// included (1 is collinear at tolerance 1 and not at 0.999; 3 at 3 and not at 2.9); (5) exactly collinear points on a diagonal are collinear at tolerance 0; (6) one point, two points and points that all coincide are collinear with Deviation 0; (7) the default Tolerance 1e-6 accepts a deviation of 5e-7 and rejects 2e-6; (8) an empty list, a negative
// or NaN tolerance, a NaN point and an item that is not a point are flagged with no output; (9) the same after .dflow save and load.
D8_EXTRA_TEST(Sq26FlowCollinearPointsWithinTolerance) {
  Chk(InPalette("Collinear", "Vector", "Point"), "Collinear is in the palette under Vector > Point");
  Chk(Palette("Collinear") && PortSignature(Palette("Collinear")->inputs) == "Points:Point:list, Tolerance:Number:item" && PortSignature(Palette("Collinear")->outputs) == "Collinear:Boolean:item, Deviation:Number:item", "Collinear: ports in order");
  struct Case { const char* name; std::vector<Point3d> pts; double tol; bool collinear; double dev; };
  const Case cases[] = {
      {"farthest pair, diagonal first", {Point3d(0, 0, 0), Point3d(1, 1, 0), Point3d(10, 0, 0)}, 0.5, false, 1.0},
      {"farthest pair, middle first", {Point3d(5, 1, 0), Point3d(0, 0, 0), Point3d(10, 0, 0)}, 1.0, true, 1.0},
      {"offset 1, tolerance 1", {Point3d(0, 0, 0), Point3d(10, 0, 0), Point3d(5, 1, 0)}, 1.0, true, 1.0},
      {"offset 1, tolerance 0.999", {Point3d(0, 0, 0), Point3d(10, 0, 0), Point3d(5, 1, 0)}, 0.999, false, 1.0},
      {"offset 3 in 3D, tolerance 3", {Point3d(0, 0, 0), Point3d(0, 0, 4), Point3d(3, 0, 2)}, 3.0, true, 3.0},
      {"offset 3 in 3D, tolerance 2.9", {Point3d(0, 0, 0), Point3d(0, 0, 4), Point3d(3, 0, 2)}, 2.9, false, 3.0},
      {"oblique line", {Point3d(0, 0, 0), Point3d(1, 2, 2), Point3d(3, 6, 6), Point3d(2, 4, 4.5)}, 0.4, true, std::sqrt(11.25) / 9.0},
      {"oblique line, tolerance below", {Point3d(0, 0, 0), Point3d(1, 2, 2), Point3d(3, 6, 6), Point3d(2, 4, 4.5)}, 0.37, false, std::sqrt(11.25) / 9.0},
      {"exact diagonal at tolerance 0", {Point3d(0, 0, 0), Point3d(1, 1, 1), Point3d(2, 2, 2), Point3d(-1, -1, -1)}, 0.0, true, 0.0},
      {"one point", {Point3d(3, 4, 5)}, 0.0, true, 0.0},
      {"two points", {Point3d(3, 4, 5), Point3d(-1, 2, 0)}, 0.0, true, 0.0},
      {"all coincide", {Point3d(1, 1, 1), Point3d(1, 1, 1), Point3d(1, 1, 1)}, 0.0, true, 0.0},
      {"two off-line points, the larger counts", {Point3d(0, 0, 0), Point3d(10, 0, 0), Point3d(3, 1, 0), Point3d(7, 2, 0)}, 2.0, true, 2.0},
      {"two off-line points, below the larger", {Point3d(0, 0, 0), Point3d(10, 0, 0), Point3d(3, 1, 0), Point3d(7, 2, 0)}, 1.99, false, 2.0},
      {"equally far pairs, the first one is the axis", {Point3d(2, 1, 0), Point3d(5, 0, 0), Point3d(4, 4, 0), Point3d(3, 0, 0)}, 3.0, true, 11.0 / std::sqrt(17.0)},
      {"a small cloud is measured too", {Point3d(0, 0, 0), Point3d(1e-4, 0, 0), Point3d(5e-5, 2e-5, 0)}, 3e-5, true, 2e-5},
      {"a small cloud against the default tolerance", {Point3d(0, 0, 0), Point3d(1e-4, 0, 0), Point3d(5e-5, 2e-5, 0)}, -1.0, false, 2e-5},
      {"default tolerance accepts 5e-7", {Point3d(0, 0, 0), Point3d(10, 0, 0), Point3d(5, 5e-7, 0)}, -1.0, true, 5e-7},
      {"default tolerance rejects 2e-6", {Point3d(0, 0, 0), Point3d(10, 0, 0), Point3d(5, 2e-6, 0)}, -1.0, false, 2e-6},
  };
  for (const Case& cs : cases) {
    Rig r("Collinear");
    std::vector<Value> v;
    for (const Point3d& p : cs.pts) v.push_back(P(p.x, p.y, p.z));
    r.FeedList(0, v);
    if (cs.tol >= 0) r.FeedNums(1, {cs.tol});
    BothWays(r, std::string("Collinear ") + cs.name, [&](Rig& x, const std::string& what) {
      const Value c = x.Item(0);
      Chk(x.node->error.empty() && c.kind == Kind::Boolean && (c.num != 0) == cs.collinear && Near(x.Num(1), cs.dev, 1e-12), what + ": " + (cs.collinear ? "collinear" : "not collinear") + ", deviation " + F(cs.dev) + " (got " + F(x.Num(1)) + ")");
    });
  }
  {
    const double nan = std::nan("");
    struct Bad { const char* name; std::vector<Value> pts; double tol; };
    const Bad bad[] = {{"an empty list", {}, 0.1}, {"a negative tolerance", {P(0, 0, 0), P(1, 0, 0)}, -0.1}, {"a NaN tolerance", {P(0, 0, 0), P(1, 0, 0)}, nan}, {"a NaN point", {P(0, 0, 0), P(nan, 0, 0)}, 0.1},
                       {"text", {P(0, 0, 0), T("x")}, 0.1}};
    for (const Bad& b : bad) {
      Rig r("Collinear");
      if (!b.pts.empty()) r.FeedList(0, b.pts);
      r.FeedNums(1, {b.tol});
      r.Solve();
      Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0 && r.Out(1).ItemCount() == 0, std::string("Collinear refuses ") + b.name);
    }
    Rig t("Collinear");
    t.FeedList(0, {P(0, 0, 0), P(1, 0, 0)});
    t.FeedList(1, {T("abc")});
    t.Solve();
    Chk(!t.node->error.empty() && t.Out(0).ItemCount() == 0, "Collinear refuses text for the tolerance");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Plane.ByLineAndPoint. Clauses: (1) ports Line (curve), Point in; Plane out; (2) hand-worked frames: line (0,0,0)-(4,0,0) with the point (1,3,0) is origin (0,0,0), X (1,0,0), Y (0,1,0); with (1,-3,0) the Y axis flips to (0,-1,0) (the point is always on the positive Y side); the vertical line (1,1,1)-(1,1,5)
// with (4,1,3) is origin (1,1,1), X (0,0,1), Y (1,0,0); the reversed line (4,0,0)-(0,0,0) with (1,3,0) is origin (4,0,0), X (-1,0,0), Y (0,1,0); the oblique line (0,0,0)-(2,2,1) with (0,3,0) is X (2,2,1)/3, Y (-4,5,-2)/(3 sqrt5) and the point has the plane coordinates (2, sqrt5); a polyline whose control points are on one line is a line, also with a bend of 1e-10 (straight to within 1e-9), and a bend of 1e-8 is not a line; (3) the frame
// is orthonormal and right-handed, contains the point, and the point's plane coordinates are (dir.q/|dir|, distance from the line) for 12 scattered lines and points; (4) a point within 1e-10 of the line is refused (it does not define a plane) while 1e-8 away is accepted; a curve that is not a straight line (a bent polyline), no curve, a zero-length
// line and a non-finite point are flagged with no plane; (5) the same after .dflow save and load.
D8_EXTRA_TEST(Sq26FlowPlaneByLineAndPointFrame) {
  Chk(InPalette("Plane.ByLineAndPoint", "Vector", "Plane"), "Plane.ByLineAndPoint is in the palette under Vector > Plane");
  Chk(Palette("Plane.ByLineAndPoint") && PortSignature(Palette("Plane.ByLineAndPoint")->inputs) == "Line:Curve:item, Point:Point:item" && PortSignature(Palette("Plane.ByLineAndPoint")->outputs) == "Plane:Plane:item", "Plane.ByLineAndPoint: ports in order");
  auto line = [](const Point3d& a, const Point3d& b) { return Value::Curve(bl::PolyCurve({a, b}, false)); };
  auto run = [&](const Value& crv, const Point3d& p) {
    auto r = std::make_unique<Rig>("Plane.ByLineAndPoint");
    r->FeedList(0, {crv});
    r->FeedList(1, {P(p.x, p.y, p.z)});
    return r;
  };
  auto plane = [](const Rig& r) { Plane p; r.Item(0).AsPlane(p); return p; };
  auto vec_is = [](const Vector3d& v, double x, double y, double z) { return Near(v.x, x, 1e-12) && Near(v.y, y, 1e-12) && Near(v.z, z, 1e-12); };
  const double s5 = std::sqrt(5.0);
  struct Fr { const char* name; Value crv; Point3d p; Point3d o; Vector3d x, y; };
  const Fr frames[] = {
      {"along x, point above", line(Point3d(0, 0, 0), Point3d(4, 0, 0)), Point3d(1, 3, 0), Point3d(0, 0, 0), Vector3d(1, 0, 0), Vector3d(0, 1, 0)},
      {"along x, point below", line(Point3d(0, 0, 0), Point3d(4, 0, 0)), Point3d(1, -3, 0), Point3d(0, 0, 0), Vector3d(1, 0, 0), Vector3d(0, -1, 0)},
      {"vertical line", line(Point3d(1, 1, 1), Point3d(1, 1, 5)), Point3d(4, 1, 3), Point3d(1, 1, 1), Vector3d(0, 0, 1), Vector3d(1, 0, 0)},
      {"reversed line", line(Point3d(4, 0, 0), Point3d(0, 0, 0)), Point3d(1, 3, 0), Point3d(4, 0, 0), Vector3d(-1, 0, 0), Vector3d(0, 1, 0)},
      {"oblique line", line(Point3d(0, 0, 0), Point3d(2, 2, 1)), Point3d(0, 3, 0), Point3d(0, 0, 0), Vector3d(2.0 / 3, 2.0 / 3, 1.0 / 3), Vector3d(-4 / (3 * s5), 5 / (3 * s5), -2 / (3 * s5))},
      {"collinear polyline", Value::Curve(bl::PolyCurve({Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(4, 0, 0)}, false)), Point3d(1, 2, 0), Point3d(0, 0, 0), Vector3d(1, 0, 0), Vector3d(0, 1, 0)},
      {"a bend of 1e-10 is still a line", Value::Curve(bl::PolyCurve({Point3d(0, 0, 0), Point3d(2, 1e-10, 0), Point3d(4, 0, 0)}, false)), Point3d(1, 3, 0), Point3d(0, 0, 0), Vector3d(1, 0, 0), Vector3d(0, 1, 0)},
      {"point 1e-8 from the line", line(Point3d(0, 0, 0), Point3d(4, 0, 0)), Point3d(2, 1e-8, 0), Point3d(0, 0, 0), Vector3d(1, 0, 0), Vector3d(0, 1, 0)},
      {"point 2e-9 from a short line", line(Point3d(0, 0, 0), Point3d(0.1, 0, 0)), Point3d(0.05, 2e-9, 0), Point3d(0, 0, 0), Vector3d(1, 0, 0), Vector3d(0, 1, 0)},
  };
  for (const Fr& f : frames) {
    auto r = run(f.crv, f.p);
    BothWays(*r, std::string("Plane.ByLineAndPoint ") + f.name, [&](Rig& x, const std::string& what) {
      const Plane p = plane(x);
      Chk(x.node->error.empty() && x.Item(0).kind == Kind::Plane, what + ": no error (" + x.node->error + ")");
      Chk(PointIs(Value::Point(p.origin), f.o.x, f.o.y, f.o.z, 1e-12), what + ": origin is the start of the line");
      Chk(vec_is(p.x, f.x.x, f.x.y, f.x.z), what + ": X axis (" + F(f.x.x) + ", " + F(f.x.y) + ", " + F(f.x.z) + ") (got " + F(p.x.x) + ", " + F(p.x.y) + ", " + F(p.x.z) + ")");
      Chk(vec_is(p.y, f.y.x, f.y.y, f.y.z), what + ": Y axis (" + F(f.y.x) + ", " + F(f.y.y) + ", " + F(f.y.z) + ") (got " + F(p.y.x) + ", " + F(p.y.y) + ", " + F(p.y.z) + ")");
    });
  }
  {  // the oblique frame puts the point at (2, sqrt5)
    auto r = run(line(Point3d(0, 0, 0), Point3d(2, 2, 1)), Point3d(0, 3, 0));
    r->Solve();
    const Plane p = plane(*r);
    const Vector3d q(0, 3, 0);
    Chk(Near(q * p.x, 2.0, 1e-12) && Near(q * p.y, s5, 1e-12) && Near(q * p.Normal(), 0.0, 1e-12), "Plane.ByLineAndPoint: the point has the plane coordinates (2, sqrt5, 0)");
  }
  {  // 12 scattered lines and points: orthonormal right-handed frame, the point inside, plane coordinates by the distance formulas
    unsigned s = 20261222u;
    auto rnd = [&]() { s = s * 1664525u + 1013904223u; return (s >> 8) / 16777216.0 * 2.0 - 1.0; };
    int done = 0;
    bool ok = true;
    for (int i = 0; i < 40 && done < 12; ++i) {
      const Point3d a(rnd() * 5, rnd() * 5, rnd() * 5), b(rnd() * 5, rnd() * 5, rnd() * 5), q(rnd() * 5, rnd() * 5, rnd() * 5);
      const Vector3d dir = b - a, w = q - a;
      const double len = dir.Length();
      const double dist = ON_CrossProduct(dir, w).Length() / len;
      if (len < 0.5 || dist < 0.2) continue;
      ++done;
      auto r = run(line(a, b), q);
      r->Solve();
      const Plane p = plane(*r);
      const Vector3d n = p.Normal();
      ok = ok && r->node->error.empty() && PointIs(Value::Point(p.origin), a.x, a.y, a.z, 1e-12) && Near(p.x.Length(), 1, 1e-12) && Near(p.y.Length(), 1, 1e-12) && Near(p.x * p.y, 0, 1e-12) && Near(n.Length(), 1, 1e-12) &&
           Near(n * w, 0, 1e-12) && Near(w * p.x, (dir * w) / len, 1e-12) && Near(w * p.y, dist, 1e-12);
    }
    Chk(done == 12 && ok, "Plane.ByLineAndPoint: 12 scattered lines and points give an orthonormal frame with the point on the positive Y side at its distance from the line");
  }
  {  // refused
    const double nan = std::nan("");
    struct Bad { const char* name; Value crv; Point3d p; };
    const Bad bad[] = {{"a point within 1e-10 of the line", line(Point3d(0, 0, 0), Point3d(4, 0, 0)), Point3d(2, 1e-10, 0)}, {"a point on the line", line(Point3d(0, 0, 0), Point3d(4, 0, 0)), Point3d(7, 0, 0)},
                       {"a point within 5e-10 of a long line", line(Point3d(0, 0, 0), Point3d(4, 0, 0)), Point3d(2, 5e-10, 0)},
                       {"a bent polyline", Value::Curve(bl::PolyCurve({Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(1, 1, 0)}, false)), Point3d(0, 3, 0)}, {"a NaN point", line(Point3d(0, 0, 0), Point3d(4, 0, 0)), Point3d(nan, 1, 0)},
                       {"a bend of 1e-8 is not a line", Value::Curve(bl::PolyCurve({Point3d(0, 0, 0), Point3d(2, 1e-8, 0), Point3d(4, 0, 0)}, false)), Point3d(1, 3, 0)},
                       {"text for the line", T("x"), Point3d(0, 3, 0)}, {"a line of no length", line(Point3d(1, 1, 1), Point3d(1, 1, 1)), Point3d(0, 3, 0)}};
    for (const Bad& b : bad) {
      auto r = run(b.crv, b.p);
      r->Solve();
      Chk(!r->node->error.empty() && r->Out(0).ItemCount() == 0, std::string("Plane.ByLineAndPoint refuses ") + b.name);
    }
    auto nanp = run(line(Point3d(0, 0, 0), Point3d(4, 0, 0)), Point3d(nan, 1, 0));
    nanp->Solve();
    Chk(nanp->node->error.find("finite") != std::string::npos, "Plane.ByLineAndPoint: a NaN point is named as not finite (not as lying on the line)");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Point.ByCylindricalCoordinates. Clauses: (1) ports Plane (default world XY), Radius (default 1), Angle (default 0), Elevation (default 0) in; Point out; (2) the angle is in degrees and counter-clockwise from X seen from the plane's normal: radius 2 at 90 degrees and elevation 3 is (0,2,3), at 0 it is (2,0,3), at 180 radius 1 is (-1,0,0),
// radius sqrt2 at 45 is (1,1,0), radius 4 at 30 degrees is (2 sqrt3, 2, h), the angle 390 is the same as 30 and -90 is the same as 270 ((0,-r)); a pi/2 angle is 1.57 degrees (not a quarter turn); (3) a negative radius is the opposite point (r = -2 at 0 gives (-2,0,0)); (4) in the plane with origin (1,2,3), X (0,1,0) and Y (0,0,1) (normal (1,0,0)) radius 2,
// angle 90, elevation 5 is origin + 2 Y + 5 N = (6,2,5), and angle 0 radius 2 elevation -1 is origin + 2 X - N = (0,4,3); (5) the defaults give (1,0,0); (6) 20 scattered values agree with x = r cos a, y = r sin a, z = h; (7) a NaN or infinite radius, angle or elevation is flagged with no point; (8) the same after .dflow save and load.
D8_EXTRA_TEST(Sq26FlowPointByCylindricalCoordinates) {
  Chk(InPalette("Point.ByCylindricalCoordinates", "Vector", "Point"), "Point.ByCylindricalCoordinates is in the palette under Vector > Point");
  Chk(Palette("Point.ByCylindricalCoordinates") && PortSignature(Palette("Point.ByCylindricalCoordinates")->inputs) == "Plane:Plane:item, Radius:Number:item, Angle:Number:item, Elevation:Number:item" &&
          PortSignature(Palette("Point.ByCylindricalCoordinates")->outputs) == "Point:Point:item",
      "Point.ByCylindricalCoordinates: ports in order");
  const double kPi = 3.14159265358979323846;
  auto run = [&](const Plane& pl, double r, double a, double h) {
    auto x = std::make_unique<Rig>("Point.ByCylindricalCoordinates");
    x->FeedList(0, {Value::PlaneV(pl)});
    x->FeedNums(1, {r});
    x->FeedNums(2, {a});
    x->FeedNums(3, {h});
    return x;
  };
  const Plane world;
  const double s2 = std::sqrt(2.0), s3 = std::sqrt(3.0);
  struct Case { const char* name; double r, a, h; Point3d want; };
  const Case cases[] = {{"quarter turn", 2, 90, 3, Point3d(0, 2, 3)}, {"zero angle", 2, 0, 3, Point3d(2, 0, 3)}, {"half turn", 1, 180, 0, Point3d(-1, 0, 0)}, {"45 degrees", s2, 45, 0, Point3d(1, 1, 0)},
                        {"30 degrees", 4, 30, 7, Point3d(2 * s3, 2, 7)}, {"390 degrees", 4, 390, 7, Point3d(2 * s3, 2, 7)}, {"-90 degrees", 3, -90, 0, Point3d(0, -3, 0)}, {"negative radius", -2, 0, 0, Point3d(-2, 0, 0)},
                        {"radians are not degrees", 1, kPi / 2, 0, Point3d(std::cos(kPi / 2 * kPi / 180), std::sin(kPi / 2 * kPi / 180), 0)}, {"zero radius", 0, 77, 4, Point3d(0, 0, 4)}};
  for (const Case& cs : cases) {
    auto r = run(world, cs.r, cs.a, cs.h);
    BothWays(*r, std::string("Point.ByCylindricalCoordinates ") + cs.name, [&](Rig& x, const std::string& what) {
      Chk(x.node->error.empty() && PointIs(x.Item(0), cs.want.x, cs.want.y, cs.want.z, 1e-12), what + ": (" + F(cs.want.x) + ", " + F(cs.want.y) + ", " + F(cs.want.z) + ") (got " + F(x.Item(0).point.x) + ", " + F(x.Item(0).point.y) + ", " + F(x.Item(0).point.z) + ")");
    });
  }
  {  // a tilted plane
    Plane pl;
    pl.origin = Point3d(1, 2, 3);
    pl.x = Vector3d(0, 1, 0);
    pl.y = Vector3d(0, 0, 1);
    auto a = run(pl, 2, 90, 5);
    BothWays(*a, "Point.ByCylindricalCoordinates in a tilted plane, 90 degrees", [&](Rig& x, const std::string& what) { Chk(PointIs(x.Item(0), 6, 2, 5, 1e-12), what + ": (6, 2, 5)"); });
    auto b = run(pl, 2, 0, -1);
    b->Solve();
    Chk(PointIs(b->Item(0), 0, 4, 3, 1e-12), "Point.ByCylindricalCoordinates in a tilted plane, angle 0, elevation -1: (0, 4, 3)");
  }
  {  // defaults
    Rig r("Point.ByCylindricalCoordinates");
    r.Solve();
    Chk(r.node->error.empty() && PointIs(r.Item(0), 1, 0, 0, 1e-12), "Point.ByCylindricalCoordinates: the defaults (world XY, radius 1, angle 0, elevation 0) give (1, 0, 0)");
    Rig e("Point.ByCylindricalCoordinates");
    e.Set(3, N(4));
    e.Solve();
    Chk(PointIs(e.Item(0), 1, 0, 4, 1e-12), "Point.ByCylindricalCoordinates: the elevation is along the plane normal");
  }
  {  // scattered values
    unsigned s = 5551212u;
    auto rnd = [&]() { s = s * 1664525u + 1013904223u; return (s >> 8) / 16777216.0 * 2.0 - 1.0; };
    bool ok = true;
    for (int i = 0; i < 20; ++i) {
      const double rr = rnd() * 9, aa = rnd() * 720, hh = rnd() * 9;
      auto r = run(world, rr, aa, hh);
      r->Solve();
      ok = ok && PointIs(r->Item(0), rr * std::cos(aa * kPi / 180), rr * std::sin(aa * kPi / 180), hh, 1e-12);
    }
    Chk(ok, "Point.ByCylindricalCoordinates: 20 scattered values agree with x = r cos a, y = r sin a, z = h (a in degrees)");
  }
  {  // refused
    const double nan = std::nan(""), inf = 1.0 / 0.0 * 1.0;
    const double bad[][3] = {{nan, 0, 0}, {1, inf, 0}, {1, 0, nan}, {inf, 0, 0}};
    for (const auto& b : bad) {
      auto r = run(world, b[0], b[1], b[2]);
      r->Solve();
      Chk(!r->node->error.empty() && r->Out(0).ItemCount() == 0, "Point.ByCylindricalCoordinates refuses a NaN or infinite value");
    }
    Plane nan_plane;
    nan_plane.origin = Point3d(nan, 0, 0);
    auto np = run(nan_plane, 1, 0, 0);
    np->Solve();
    Chk(!np->node->error.empty() && np->Out(0).ItemCount() == 0, "Point.ByCylindricalCoordinates refuses a plane whose origin is not finite");
    for (int port : {0, 1, 2, 3}) {
      Rig t("Point.ByCylindricalCoordinates");
      t.FeedList(port, {T("abc")});
      t.Solve();
      Chk(!t.node->error.empty() && t.Out(0).ItemCount() == 0, "Point.ByCylindricalCoordinates refuses text on input " + std::to_string(port));
    }
  }
}

}  // namespace

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
