// Squad "flow", wave 24, Proximity 2D and Proximity 3D. Each test builds a real Flow graph around the component, solves it headlessly, saves it to .dflow text, reloads and solves again.
// The expected pairs are worked by hand from the stated rule (each point joined to its nearest others, ties to the lower index); a separate brute-force reference written in the test checks 40 scattered points.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;
using dino8::kernel::Point3d;
using dino8::kernel::Vector3d;

std::string F(double x) { char b[48]; std::snprintf(b, sizeof b, "%.10g", x); return b; }

using Pairs = std::vector<std::pair<int, int>>;

std::string Show(const Pairs& p) {
  std::string s;
  for (const auto& q : p) s += "(" + std::to_string(q.first) + "," + std::to_string(q.second) + ")";
  return s;
}

Pairs PairsOf(const Rig& r) {
  Pairs p;
  const std::vector<double> a = r.Numbers(1), b = r.Numbers(2);
  if (a.size() != b.size()) return {{-1, -1}};
  for (size_t i = 0; i < a.size(); ++i) p.push_back({static_cast<int>(a[i]), static_cast<int>(b[i])});
  return p;
}

// A separate reference: the k nearest of each point by sorting (distance, index) pairs, the pair set sorted.
Pairs RefPairs(const std::vector<Point3d>& pts, int k, bool flat_xy) {
  Pairs out;
  for (size_t i = 0; i < pts.size(); ++i) {
    std::vector<std::pair<double, int>> d;
    for (size_t j = 0; j < pts.size(); ++j) {
      if (i == j) continue;
      const double dx = pts[i].x - pts[j].x, dy = pts[i].y - pts[j].y, dz = flat_xy ? 0.0 : pts[i].z - pts[j].z;
      d.push_back({dx * dx + dy * dy + dz * dz, static_cast<int>(j)});
    }
    std::sort(d.begin(), d.end());
    for (int t = 0; t < k && t < static_cast<int>(d.size()); ++t) {
      const int j = d[static_cast<size_t>(t)].second;
      out.push_back({std::min(static_cast<int>(i), j), std::max(static_cast<int>(i), j)});
    }
  }
  std::sort(out.begin(), out.end());
  out.erase(std::unique(out.begin(), out.end()), out.end());
  return out;
}

std::vector<Value> PointValues(const std::vector<Point3d>& pts) {
  std::vector<Value> v;
  for (const Point3d& p : pts) v.push_back(P(p.x, p.y, p.z));
  return v;
}

bool LinesMatch(const Rig& r, const std::vector<Point3d>& pts, const Pairs& want) {
  const std::vector<Value> lines = r.Items(0);
  if (lines.size() != want.size()) return false;
  for (size_t i = 0; i < lines.size(); ++i) {
    if (lines[i].kind != Kind::Curve || !lines[i].curve) return false;
    const ON_3dPoint s = lines[i].curve->PointAt(lines[i].curve->Domain().min), e = lines[i].curve->PointAt(lines[i].curve->Domain().max);
    const Point3d& a = pts[static_cast<size_t>(want[i].first)];
    const Point3d& b = pts[static_cast<size_t>(want[i].second)];
    if (!(Near(s.x, a.x, 1e-12) && Near(s.y, a.y, 1e-12) && Near(s.z, a.z, 1e-12) && Near(e.x, b.x, 1e-12) && Near(e.y, b.y, 1e-12) && Near(e.z, b.z, 1e-12))) return false;
  }
  return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// Proximity 3D. Clauses: (1) ports Points (list), Count (integer, default 1) in; Lines, A, B out; (2) points on a line at x = 0, 1, 3, 7, 15: Count 1 gives the pairs (0,1) (1,2) (2,3) (3,4) [each point's nearest: 1, 0, 1, 2, 3], Count 2 gives
// (0,1) (0,2) (1,2) (1,3) (2,3) (2,4) (3,4), Count 4 or more gives all 10 pairs; a pair found from both ends is made once, A is below B and the pairs run by A then B; (3) Lines joins the two original points of each pair, in the same order as A and B;
// (4) ties go to the lower index: the unit square (0,0) (1,0) (0,1) (1,1) with Count 1 gives (0,1) (0,2) (1,3); two coincident points are at distance 0 and are each other's nearest: (0,0,0) (0,0,0) (5,0,0) gives (0,1) (0,2);
// (5) height counts in 3D: A (0,0,0), B (4,0,0), C (3,0,5) gives (0,1) (1,2) with Count 1; (6) the default Count is 1; (7) 40 scattered points with Count 1, 2 and 3 agree with a brute-force reference; (8) fewer than two points, a Count below 1, above 1000
// or not whole, a point that is not finite, an item that is not a point are flagged with no output; (9) the same after .dflow save and load.
D8_EXTRA_TEST(Sq24FlowProximity3DNearestNeighbourPairs) {
  Chk(InPalette("Proximity 3D", "Mesh", "Triangulation"), "Proximity 3D is in the palette under Mesh > Triangulation");
  Chk(Palette("Proximity 3D") && PortSignature(Palette("Proximity 3D")->inputs) == "Points:Point:list, Count:Integer:item" && PortSignature(Palette("Proximity 3D")->outputs) == "Lines:Curve:item, A:Integer:item, B:Integer:item",
      "Proximity 3D: ports in order");
  auto run = [&](const std::vector<Point3d>& pts, int count) {
    auto r = std::make_unique<Rig>("Proximity 3D");
    r->FeedList(0, PointValues(pts));
    if (count > 0) r->Set(1, I(count));
    return r;
  };
  const std::vector<Point3d> line = {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(3, 0, 0), Point3d(7, 0, 0), Point3d(15, 0, 0)};
  struct Case { int count; Pairs want; };
  const Case cases[] = {{1, {{0, 1}, {1, 2}, {2, 3}, {3, 4}}},
                        {2, {{0, 1}, {0, 2}, {1, 2}, {1, 3}, {2, 3}, {2, 4}, {3, 4}}},
                        {3, {{0, 1}, {0, 2}, {0, 3}, {1, 2}, {1, 3}, {1, 4}, {2, 3}, {2, 4}, {3, 4}}},
                        {4, {{0, 1}, {0, 2}, {0, 3}, {0, 4}, {1, 2}, {1, 3}, {1, 4}, {2, 3}, {2, 4}, {3, 4}}},
                        {50, {{0, 1}, {0, 2}, {0, 3}, {0, 4}, {1, 2}, {1, 3}, {1, 4}, {2, 3}, {2, 4}, {3, 4}}}};
  for (const Case& c : cases) {
    auto r = run(line, c.count);
    BothWays(*r, "Proximity 3D line, count " + std::to_string(c.count), [&](Rig& x, const std::string& what) {
      Chk(x.node->error.empty(), what + ": no error (" + x.node->error + ")");
      const Pairs got = PairsOf(x);
      Chk(got == c.want, what + ": pairs " + Show(c.want) + " (got " + Show(got) + ")");
      Chk(LinesMatch(x, line, c.want), what + ": each line joins the two points of its pair, in order");
    });
  }
  {  // count 3 of the line: p0: 1, 3, 7 -> (0,1)(0,2)(0,3); hand check of the count-3 row used above
    auto r = run(line, 0);
    r->Solve();
    Chk(PairsOf(*r) == cases[0].want, "Proximity 3D: the default Count is 1");
  }
  {  // ties and coincident points
    const std::vector<Point3d> sq = {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(0, 1, 0), Point3d(1, 1, 0)};
    auto r = run(sq, 1);
    BothWays(*r, "Proximity 3D unit square", [&](Rig& x, const std::string& what) { Chk(PairsOf(x) == Pairs({{0, 1}, {0, 2}, {1, 3}}), what + ": ties go to the lower index: (0,1) (0,2) (1,3) (got " + Show(PairsOf(x)) + ")"); });
    const std::vector<Point3d> dup = {Point3d(0, 0, 0), Point3d(0, 0, 0), Point3d(5, 0, 0)};
    auto d = run(dup, 1);
    d->Solve();
    Chk(PairsOf(*d) == Pairs({{0, 1}, {0, 2}}), "Proximity 3D: coincident points are each other's nearest; (5,0,0) ties to index 0: (0,1) (0,2) (got " + Show(PairsOf(*d)) + ")");
    // the same square listed in another order: the lower index still wins, so the pairs follow the indices
    const std::vector<Point3d> sq2 = {Point3d(1, 1, 0), Point3d(0, 1, 0), Point3d(1, 0, 0), Point3d(0, 0, 0)};
    auto s2 = run(sq2, 1);
    s2->Solve();
    Chk(PairsOf(*s2) == Pairs({{0, 1}, {0, 2}, {1, 3}}), "Proximity 3D: the tie rule follows the index order of the input (got " + Show(PairsOf(*s2)) + ")");
  }
  {  // height counts
    const std::vector<Point3d> h = {Point3d(0, 0, 0), Point3d(4, 0, 0), Point3d(3, 0, 5)};
    auto r = run(h, 1);
    r->Solve();
    Chk(PairsOf(*r) == Pairs({{0, 1}, {1, 2}}), "Proximity 3D: height counts: (0,1) (1,2) (got " + Show(PairsOf(*r)) + ")");
  }
  {  // scattered points against the reference
    std::vector<Point3d> pts;
    unsigned s = 12345u;
    auto rnd = [&]() { s = s * 1664525u + 1013904223u; return (s >> 8) / 16777216.0 * 100.0; };
    for (int i = 0; i < 40; ++i) { const double x = rnd(), y = rnd(), z = rnd(); pts.push_back(Point3d(x, y, z)); }
    for (int k : {1, 2, 3}) {
      auto r = run(pts, k);
      r->Solve();
      const Pairs want = RefPairs(pts, k, false);
      Chk(r->node->error.empty() && PairsOf(*r) == want && LinesMatch(*r, pts, want), "Proximity 3D: 40 scattered points with Count " + std::to_string(k) + " agree with the brute-force reference (" + std::to_string(want.size()) + " pairs)");
    }
  }
  {  // refused
    auto one = run({Point3d(1, 2, 3)}, 1);
    one->Solve();
    Chk(!one->node->error.empty() && one->Out(0).ItemCount() == 0, "Proximity 3D: one point is flagged");
    auto two = run({Point3d(1, 2, 3), Point3d(4, 6, 3)}, 1);  // two points are enough: the single pair (0,1), a line of length 5
    two->Solve();
    Chk(two->node->error.empty() && PairsOf(*two) == Pairs({{0, 1}}), "Proximity 3D: two points give the single pair (0,1)");
    Rig none("Proximity 3D");
    none.Solve();
    Chk(!none.node->error.empty() && none.Out(0).ItemCount() == 0, "Proximity 3D: no points is flagged");
    for (double cnt : {0.0, -1.0, 1001.0, 2.5}) {
      Rig r("Proximity 3D");
      r.FeedList(0, PointValues(line));
      r.Set(1, N(cnt));
      r.Solve();
      Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0, "Proximity 3D: a Count of " + F(cnt) + " is flagged");
    }
    Rig ok("Proximity 3D");
    ok.FeedList(0, PointValues(line));
    ok.Set(1, I(1000));
    ok.Solve();
    Chk(ok.node->error.empty() && PairsOf(ok).size() == 10, "Proximity 3D: a Count of 1000 is accepted (all 10 pairs)");
    auto nan = run({Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(std::nan(""), 0, 0)}, 1);
    nan->Solve();
    Chk(!nan->node->error.empty() && nan->Out(0).ItemCount() == 0, "Proximity 3D: a NaN coordinate is flagged");
    Rig bad("Proximity 3D");
    bad.FeedList(0, {P(0, 0, 0), P(1, 0, 0), T("no")});
    bad.Solve();
    Chk(!bad.node->error.empty() && bad.Out(0).ItemCount() == 0, "Proximity 3D: an item that is not a point is flagged");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Proximity 2D. Clauses: (1) ports Points (list), Count (integer, default 1), Plane (default the world XY plane) in; Lines, A, B out; (2) the same neighbour rule as Proximity 3D but with distances measured inside the plane (the height above the plane
// is ignored): A (0,0,0), B (4,0,0), C (3,0,5) with Count 1 gives (0,2) (1,2), where Proximity 3D gives (0,1) (1,2); (3) another plane is honoured: in the XZ plane (x axis (1,0,0), y axis (0,0,1)) the points A (0,7,0), B (4,-3,0), C (3,9,0) lie at
// (0,0), (4,0), (3,0) and give (0,2) (1,2), while in the XY plane the same points give (0,1) (0,2); (4) Lines join the original points (their heights are kept, not projected), in the order of A and B; (5) ties go to the lower index; (6) 40 scattered points with
// Count 1, 2 and 3 agree with a brute-force reference that ignores z; (7) fewer than two points, a bad Count, a non-finite point or an item that is not a point are flagged with no output; (8) the same after .dflow save and load.
D8_EXTRA_TEST(Sq24FlowProximity2DInsideAPlane) {
  Chk(InPalette("Proximity 2D", "Mesh", "Triangulation"), "Proximity 2D is in the palette under Mesh > Triangulation");
  Chk(Palette("Proximity 2D") && PortSignature(Palette("Proximity 2D")->inputs) == "Points:Point:list, Count:Integer:item, Plane:Plane:item" && PortSignature(Palette("Proximity 2D")->outputs) == "Lines:Curve:item, A:Integer:item, B:Integer:item",
      "Proximity 2D: ports in order");
  auto run = [&](const std::vector<Point3d>& pts, int count, const Plane* pl) {
    auto r = std::make_unique<Rig>("Proximity 2D");
    r->FeedList(0, PointValues(pts));
    if (count > 0) r->Set(1, I(count));
    if (pl) r->Set(2, Value::PlaneV(*pl));
    return r;
  };
  {
    const std::vector<Point3d> h = {Point3d(0, 0, 0), Point3d(4, 0, 0), Point3d(3, 0, 5)};
    auto r = run(h, 1, nullptr);
    BothWays(*r, "Proximity 2D height ignored", [&](Rig& x, const std::string& what) {
      Chk(x.node->error.empty() && PairsOf(x) == Pairs({{0, 2}, {1, 2}}), what + ": (0,2) (1,2) (got " + Show(PairsOf(x)) + ")");
      Chk(LinesMatch(x, h, {{0, 2}, {1, 2}}), what + ": the lines join the original points, heights kept");
    });
    auto dflt = run(h, 0, nullptr);  // Count unset: the default is 1 (Count 2 would join all three pairs)
    dflt->Solve();
    Chk(dflt->node->error.empty() && PairsOf(*dflt) == Pairs({{0, 2}, {1, 2}}), "Proximity 2D: the default Count is 1 (got " + Show(PairsOf(*dflt)) + ")");
    Rig r3("Proximity 3D");
    r3.FeedList(0, PointValues(h));
    r3.Solve();
    Chk(PairsOf(r3) == Pairs({{0, 1}, {1, 2}}), "Proximity 3D on the same points gives (0,1) (1,2): the planar rule differs");
  }
  {  // other planes
    const std::vector<Point3d> pts = {Point3d(0, 7, 0), Point3d(4, -3, 0), Point3d(3, 9, 0)};
    Plane xz;
    xz.origin = Point3d(0, 0, 0);
    xz.x = Vector3d(1, 0, 0);
    xz.y = Vector3d(0, 0, 1);
    auto a = run(pts, 1, &xz);
    BothWays(*a, "Proximity 2D in the XZ plane", [&](Rig& x, const std::string& what) { Chk(PairsOf(x) == Pairs({{0, 2}, {1, 2}}), what + ": (0,2) (1,2) (got " + Show(PairsOf(x)) + ")"); });
    auto b = run(pts, 1, nullptr);
    b->Solve();
    Chk(PairsOf(*b) == Pairs({{0, 1}, {0, 2}}), "Proximity 2D: in the default XY plane the same points give (0,1) (0,2) (got " + Show(PairsOf(*b)) + ")");
    // a plane moved along its normal changes nothing; one rotated 90 degrees in its own plane keeps the distances
    Plane up = xz;
    up.origin = Point3d(5, 100, -20);
    auto c = run(pts, 1, &up);
    c->Solve();
    Chk(PairsOf(*c) == Pairs({{0, 2}, {1, 2}}), "Proximity 2D: the origin of the plane does not change the distances");
    Plane turned = xz;
    turned.x = Vector3d(0, 0, 1);
    turned.y = Vector3d(-1, 0, 0);
    auto d = run(pts, 1, &turned);
    d->Solve();
    Chk(PairsOf(*d) == Pairs({{0, 2}, {1, 2}}), "Proximity 2D: turning the plane in itself keeps the distances");
  }
  {  // ties
    const std::vector<Point3d> sq = {Point3d(0, 0, 9), Point3d(1, 0, -3), Point3d(0, 1, 4), Point3d(1, 1, 0)};
    auto r = run(sq, 1, nullptr);
    r->Solve();
    Chk(PairsOf(*r) == Pairs({{0, 1}, {0, 2}, {1, 3}}), "Proximity 2D: ties go to the lower index (got " + Show(PairsOf(*r)) + ")");
  }
  {
    std::vector<Point3d> pts;
    unsigned s = 987654u;
    auto rnd = [&]() { s = s * 1664525u + 1013904223u; return (s >> 8) / 16777216.0 * 100.0; };
    for (int i = 0; i < 40; ++i) { const double x = rnd(), y = rnd(), z = rnd(); pts.push_back(Point3d(x, y, z)); }
    for (int k : {1, 2, 3}) {
      auto r = run(pts, k, nullptr);
      r->Solve();
      const Pairs want = RefPairs(pts, k, true);
      Chk(r->node->error.empty() && PairsOf(*r) == want && LinesMatch(*r, pts, want), "Proximity 2D: 40 scattered points with Count " + std::to_string(k) + " agree with the brute-force reference (" + std::to_string(want.size()) + " pairs)");
    }
  }
  {
    auto one = run({Point3d(1, 2, 3)}, 1, nullptr);
    one->Solve();
    Chk(!one->node->error.empty() && one->Out(0).ItemCount() == 0, "Proximity 2D: one point is flagged");
    auto two = run({Point3d(1, 2, 3), Point3d(4, 6, 3)}, 1, nullptr);
    two->Solve();
    Chk(two->node->error.empty() && PairsOf(*two) == Pairs({{0, 1}}), "Proximity 2D: two points give the single pair (0,1)");
    const std::vector<Point3d> three = {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(3, 0, 0)};
    for (double cnt : {0.0, 1001.0, 1.5}) {
      Rig r("Proximity 2D");
      r.FeedList(0, PointValues(three));
      r.Set(1, N(cnt));
      r.Solve();
      Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0, "Proximity 2D: a Count of " + F(cnt) + " is flagged");
    }
    auto nan = run({Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(0, std::nan(""), 0)}, 1, nullptr);
    nan->Solve();
    Chk(!nan->node->error.empty() && nan->Out(0).ItemCount() == 0, "Proximity 2D: a NaN coordinate is flagged");
    Rig bad("Proximity 2D");
    bad.FeedList(0, {P(0, 0, 0), P(1, 0, 0), T("no")});
    bad.Solve();
    Chk(!bad.node->error.empty() && bad.Out(0).ItemCount() == 0, "Proximity 2D: an item that is not a point is flagged");
    auto all = run(three, 2, nullptr);
    all->Solve();
    Chk(PairsOf(*all) == Pairs({{0, 1}, {0, 2}, {1, 2}}), "Proximity 2D: Count 2 on three points gives all three pairs");
  }
}

}  // namespace

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
