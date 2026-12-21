// SQ20 r3 test repair for two Maths components of the flow engine: Closest Number (row D8-GH-MATHS-0092) and Bounds 2D (row D8-GH-MATHS-0002).
//
// Gaps the mutation gate found: both components skip list items that are not usable (a non-number, a NaN, a non-point) but the old tests only fed clean lists, so a skip that
// stops the scan instead ("break" for "continue") or does not skip survives. Oracles are worked by hand next to each case.
//
// Closest Number, target 2, set [NaN, "a", 5, 1, NaN, 2.5]: the usable numbers are 5 (distance 3), 1 (distance 1), 2.5 (distance 0.5); the nearest is 2.5 at index 5, and the
// items before it (NaN at 0, text at 1, NaN at 4) must not take part: a NaN that were taken as the first candidate would stay nearest (every comparison with NaN is false).
// An unconnected Number port means the target 0: the set [-0.25, 1, 3] gives -0.25 (distance 0.25, against 1 and 3 away) at index 0; a default target of 1 would have chosen 1 at index 1.
// Target 2 with set ["a", NaN, 7, 4.5]: 7 (5), 4.5 (2.5) -> 4.5 at index 3. A set with nothing usable ([NaN, "a"]) is flagged like an empty set.
//
// Bounds 2D of [text, (1,2,0), text, (5,-3,9), text, (-4,6,1)]: the points are (1,2), (5,-3), (-4,6): U [-4, 5], V [-3, 6]; the first item is not a point, so a scan that stops
// at the first non-point would find nothing, and one that stops at the second would miss (5,-3) and (-4,6).
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <cmath>
#include <limits>
#include <string>
#include <vector>

#include "sq6_nodes_support.h"

D8_EXTRA_TEST(Sq20R3ClosestNumberSkipsNaNAndNonNumbers) {
  using namespace sq6n;
  const double nan = std::numeric_limits<double>::quiet_NaN();
  {
    Rig r("Closest Number");
    r.Set(0, N(2));
    r.FeedList(1, {N(nan), T("a"), N(5), N(1), N(nan), N(2.5)});
    BothWays(r, "Closest Number with NaN and text in the set", [&](Rig& x, const std::string& w) {
      Chk(SameNums(x.Numbers(0), {2.5}, 0.0) && SameNums(x.Numbers(1), {5}, 0.0), w + ": 2.5 at index 5 (got " + Join(x.Numbers(0)) + " at " + Join(x.Numbers(1)) + ")");
    });
  }
  {
    Rig r("Closest Number");
    r.Set(0, N(2));
    r.FeedList(1, {T("a"), N(nan), N(7), N(4.5)});
    r.Solve();
    Chk(SameNums(r.Numbers(0), {4.5}, 0.0) && SameNums(r.Numbers(1), {3}, 0.0), "text and NaN first, then 7 and 4.5: 4.5 at index 3 (got " + Join(r.Numbers(0)) + " at " + Join(r.Numbers(1)) + ")");
  }
  {
    const NodeDef* def = Palette("Closest Number");
    Chk(def && def->description.find("equally near") != std::string::npos && def->description.find("first one in the set wins") != std::string::npos,
        "the description of Closest Number states the tie rule (the first of two equally near numbers wins)");
  }
  {
    Rig r("Closest Number");
    r.FeedList(1, {N(-0.25), N(1), N(3)});
    r.Solve();
    Chk(SameNums(r.Numbers(0), {-0.25}, 0.0) && SameNums(r.Numbers(1), {0}, 0.0), "with no target given the default target is 0: -0.25 at index 0 (got " + Join(r.Numbers(0)) + " at " + Join(r.Numbers(1)) + ")");
  }
  {
    Rig r("Closest Number");
    r.Set(0, N(2));
    r.FeedList(1, {N(nan), T("a")});
    r.Solve();
    Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0 && r.Out(1).ItemCount() == 0, "a set with nothing usable (NaN, text) is flagged like an empty set");
  }
}

D8_EXTRA_TEST(Sq20R3Bounds2DSkipsItemsThatAreNotPoints) {
  using namespace sq6n;
  Rig r("Bounds 2D");
  r.FeedList(0, {T("x"), P(1, 2, 0), T("y"), P(5, -3, 9), T("z"), P(-4, 6, 1)});
  BothWays(r, "Bounds 2D with text among the points", [&](Rig& x, const std::string& w) {
    Chk(SameNums(x.Numbers(0), {-4}, 0.0) && SameNums(x.Numbers(1), {5}, 0.0), w + ": U domain [-4, 5] (got " + Join(x.Numbers(0)) + ", " + Join(x.Numbers(1)) + ")");
    Chk(SameNums(x.Numbers(2), {-3}, 0.0) && SameNums(x.Numbers(3), {6}, 0.0), w + ": V domain [-3, 6] (got " + Join(x.Numbers(2)) + ", " + Join(x.Numbers(3)) + ")");
  });
  Rig z("Bounds 2D");
  z.FeedList(0, {T("x"), T("y")});
  z.Solve();
  Chk(!z.node->error.empty() && z.Out(0).ItemCount() == 0, "no point at all is flagged");
}

// Barycentric (row D8-GH-VECTOR-0028): every coordinate, z included, is divided by the weight sum. Triangle A (0,0,1), B (4,0,5), C (0,4,9):
//   weights (1,1,2), sum 4:      x = (0 + 4 + 0)/4 = 1, y = (0 + 0 + 8)/4 = 2, z = (1 + 5 + 18)/4 = 6      -> (1, 2, 6)
//   weights (0.1,0.2,0.2), sum 0.5: x = 0.8/0.5 = 1.6, y = 0.8/0.5 = 1.6, z = (0.1 + 1 + 1.8)/0.5 = 5.8     -> (1.6, 1.6, 5.8)
//   weights (1e-299, 3e-299, 6e-299), sum 1e-298: the same as (0.1, 0.3, 0.6): x = 0.3 x 4 = 1.2, y = 0.6 x 4 = 2.4, z = 0.1 + 1.5 + 5.4 = 7  -> (1.2, 2.4, 7): only the ratio of the weights counts, however small they are
D8_EXTRA_TEST(Sq20R3BarycentricDividesEveryCoordinateByTheWeightSum) {
  using namespace sq6n;
  const double w[3][3] = {{1, 1, 2}, {0.1, 0.2, 0.2}, {1e-299, 3e-299, 6e-299}};
  const double want[3][3] = {{1, 2, 6}, {1.6, 1.6, 5.8}, {1.2, 2.4, 7}};
  for (int k = 0; k < 3; ++k) {
    Rig r("Barycentric");
    r.Set(0, P(0, 0, 1));
    r.Set(1, P(4, 0, 5));
    r.Set(2, P(0, 4, 9));
    r.Set(3, N(w[k][0]));
    r.Set(4, N(w[k][1]));
    r.Set(5, N(w[k][2]));
    BothWays(r, "Barycentric weights " + Join({w[k][0], w[k][1], w[k][2]}), [&](Rig& x, const std::string& what) {
      Chk(x.Items(0).size() == 1 && PointIs(x.Items(0)[0], want[k][0], want[k][1], want[k][2], 1e-12), what + ": the point (" + Join({want[k][0], want[k][1], want[k][2]}) + ")");
    });
  }
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
