// SQ20 r3 test repair (row D8-GH-VECTOR-0051, Plane Fit: best-fit plane through points with deviation).
//
// Gaps the mutation gate found in Sq6NodesPlaneFitLeastSquares, and the oracle for each:
//  1. Fewer than three points are flagged with the "at least three points" message (two points are also collinear, so the only thing that tells the guard apart is the message).
//  2. Points that are a hair off a line still fix a plane. Points (0,0,0) (1,0,0) (2,0,0) (1,e,0), e = 1e-5, all lie in z = 0 with centroid (1, e/4, 0). The covariance sums:
//     xx = 1 + 0 + 1 + 0 = 2; the y offsets are -e/4 (three points) and 3e/4 (one), so yy = 3 e^2/16 + 9 e^2/16 = 3 e^2/4; xy = (-1)(-e/4) + 0 + (1)(-e/4) + 0 = 0; no z at all.
//     Eigenvalues 0, 3e^2/4 = 7.5e-11 and 2: the plane is z = 0 (normal +z) through the centroid, deviation 0, X along the x axis. The ratio middle/largest is 3.75e-11,
//     far above rounding noise and below the 1e-9 that a coarser line test would use.
//  3. The normal's sign: the first non-zero component among Z, Y, X is positive. Planes are built from a chosen normal N (unit) and two vectors perpendicular to it, five
//     non-collinear points per plane at a centre c; the expected normal is N or -N, whichever has its first non-zero component positive. The list covers all eight sign
//     patterns, a normal with z = 0, with z and y = 0, and one whose z is 1e-7 (tiny but not zero, so z still decides the sign, not y).
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <cmath>
#include <string>
#include <vector>

#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;

struct V3 {
  double x, y, z;
};
V3 Cr(const V3& a, const V3& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
double Dt(const V3& a, const V3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
V3 Unit(const V3& a) {
  const double l = std::sqrt(Dt(a, a));
  return {a.x / l, a.y / l, a.z / l};
}
V3 Of(const dino8::flow::Vector3d& v) { return {v.x, v.y, v.z}; }

}  // namespace

D8_EXTRA_TEST(Sq20R3PlaneFitNeedsThreePointsAndAcceptsNearlyCollinearOnes) {
  {
    Rig r("Plane Fit");
    r.FeedList(0, {P(0, 0, 0), P(1, 2, 3)});
    r.Solve();
    Chk(r.node->error.find("three points") != std::string::npos && r.Out(0).ItemCount() == 0, "two points: flagged with the 'at least three points' message, no plane");
    Rig z("Plane Fit");
    z.FeedList(0, {P(0, 0, 0), P(0, 0, 0), P(0, 0, 0)});
    z.Solve();
    Chk(!z.node->error.empty() && z.node->error.find("three points") == std::string::npos && z.Out(0).ItemCount() == 0, "three coincident points: flagged as one line, not as too few points");
  }
  const double e = 1e-5;
  Rig q("Plane Fit");
  q.FeedList(0, {P(0, 0, 0), P(1, 0, 0), P(2, 0, 0), P(1, e, 0)});
  BothWays(q, "Plane Fit nearly collinear", [&](Rig& x, const std::string& w) {
    const std::vector<Value> pl = x.Items(0);
    Chk(x.node->error.empty() && pl.size() == 1 && pl[0].kind == Kind::Plane, w + ": a plane comes out (the middle eigenvalue 7.5e-11 is above 1e-12 of the largest)");
    if (pl.size() != 1) return;
    const Plane& p = pl[0].plane;
    const V3 n = Cr(Of(p.x), Of(p.y));
    Chk(Near(p.origin.x, 1, 1e-12) && Near(p.origin.y, e / 4, 1e-15) && Near(p.origin.z, 0, 1e-12), w + ": origin is the centroid (1, e/4, 0)");
    Chk(Near(n.x, 0, 1e-9) && Near(n.y, 0, 1e-9) && Near(n.z, 1, 1e-9), w + ": normal +z");
    Chk(Near(std::fabs(p.x.x), 1, 1e-9) && x.Numbers(1).size() == 1 && Near(x.Num(1), 0, 1e-12), w + ": X along the x axis, deviation 0");
  });
}

D8_EXTRA_TEST(Sq20R3PlaneFitNormalPointsTowardsPositiveZThenYThenX) {
  struct Case {
    V3 n;
    V3 c;
  };
  const Case cases[] = {{{0.3, 0.4, 0.5}, {1, 2, 3}},   {{-0.3, 0.4, 0.5}, {0, 0, 0}},  {{0.3, -0.4, 0.5}, {5, -1, 2}},  {{0.3, 0.4, -0.5}, {-2, 3, 1}},
                        {{-0.3, -0.4, 0.5}, {1, 1, 1}}, {{-0.3, 0.4, -0.5}, {2, 0, -3}}, {{0.3, -0.4, -0.5}, {-1, 4, 4}}, {{-0.3, -0.4, -0.5}, {3, 3, -3}},
                        {{0.6, -0.8, 0.0}, {1, 0, 0}},    {{-0.6, 0.8, 0.0}, {0, 1, 0}},   {{-1.0, 0.0, 0.0}, {2, 2, 2}},   {{1.0, 0.0, 0.0}, {0, 0, 1}},
                        {{0.6, -0.8, 1e-7}, {1, 1, 1}},   {{-0.6, 0.8, -1e-7}, {1, -1, 1}}, {{0.6, 0.8, -1e-7}, {0, 2, 0}},  {{-0.6, -0.8, 1e-7}, {3, 0, 3}}};
  int planes = 0, normal_ok = 0, origin_ok = 0, dev_ok = 0;
  std::string first_bad;
  for (const Case& cs : cases) {
    const V3 n0 = Unit(cs.n);
    // two vectors perpendicular to n0: u from the axis least aligned with n0, v = n0 x u
    const V3 axis = std::fabs(n0.x) <= std::fabs(n0.y) && std::fabs(n0.x) <= std::fabs(n0.z) ? V3{1, 0, 0} : std::fabs(n0.y) <= std::fabs(n0.z) ? V3{0, 1, 0} : V3{0, 0, 1};
    const V3 u = Unit(Cr(n0, axis)), v = Cr(n0, u);
    const double ab[5][2] = {{0, 0}, {2, 0}, {0, 1}, {-1, -1.5}, {1.5, 2}};
    std::vector<Value> pts;
    double mx = 0, my = 0, mz = 0;
    for (const auto& s : ab) {
      const double px = cs.c.x + s[0] * u.x + s[1] * v.x, py = cs.c.y + s[0] * u.y + s[1] * v.y, pz = cs.c.z + s[0] * u.z + s[1] * v.z;
      pts.push_back(P(px, py, pz));
      mx += px / 5;
      my += py / 5;
      mz += pz / 5;
    }
    // the expected normal: n0 or -n0, first non-zero component of (z, y, x) positive
    V3 want = n0;
    const double lead = n0.z != 0 ? n0.z : n0.y != 0 ? n0.y : n0.x;
    if (lead < 0) want = {-n0.x, -n0.y, -n0.z};
    Rig r("Plane Fit");
    r.FeedList(0, pts);
    r.Solve();
    const std::vector<Value> pl = r.Items(0);
    if (pl.size() != 1) continue;
    ++planes;
    const V3 got = Cr(Of(pl[0].plane.x), Of(pl[0].plane.y));
    const bool nok = Near(got.x, want.x, 1e-12) && Near(got.y, want.y, 1e-12) && Near(got.z, want.z, 1e-12);
    if (nok) ++normal_ok;
    else if (first_bad.empty()) first_bad = "N=(" + std::to_string(cs.n.x) + "," + std::to_string(cs.n.y) + "," + std::to_string(cs.n.z) + ") got (" + std::to_string(got.x) + "," + std::to_string(got.y) + "," + std::to_string(got.z) + ")";
    if (Near(pl[0].plane.origin.x, mx, 1e-12) && Near(pl[0].plane.origin.y, my, 1e-12) && Near(pl[0].plane.origin.z, mz, 1e-12)) ++origin_ok;
    if (r.Numbers(1).size() == 1 && Near(r.Num(1), 0, 1e-12)) ++dev_ok;
  }
  const int total = static_cast<int>(sizeof(cases) / sizeof(cases[0]));
  Chk(planes == total && origin_ok == total && dev_ok == total, "all " + std::to_string(total) + " planes come out through their centroid with deviation 0");
  Chk(normal_ok == total, "the normal has its first non-zero component among Z, Y, X positive for every sign pattern (" + std::to_string(normal_ok) + " of " + std::to_string(total) + " right; first wrong " + first_bad + ")");
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
