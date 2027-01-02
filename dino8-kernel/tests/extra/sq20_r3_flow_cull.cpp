// SQ20 r3 test repair for row D8-GH-SETS-0039 (Delete Duplicate Points: points within a tolerance of a kept point are dropped, the first of a cluster is kept).
//
// Gaps the mutation gate found: the stand-in used when the tolerance is not a number (0.001, the port default) was never read, a text among the points was never fed (it is
// skipped, the rest is still scanned), and no point was ever within the tolerance of two different kept points (which one it joins). Oracles, scanning in order against the
// points kept so far (distance <= tolerance, the first kept point of the cluster wins):
//  * Tolerance given as text: acts as 0.001. Points (0,0,0), (0.0005,0,0), (0.002,0,0): the second is 0.0005 from the first and joins it, the third is 0.002 away and is kept:
//    kept (0,0,0) and (0.002,0,0), Index [0,0,1], Valence [2,1]. (A stand-in of 0 would keep all three.)
//  * A text between the points is skipped: [(0,0,0), "x", (5,5,5), (0,0,0)] keeps (0,0,0) and (5,5,5), Index [0,1,0] (three points were scanned) and Valence [2,1].
//  * Tolerance 1: A (0,0,0) and B (1.5,0,0) are 1.5 apart (both kept); C (0.75,0,0) is 0.75 from each; it joins A, the first kept point: Index [0,1,0], Valence [2,1]. The same
//    holds in y and z, and when the points are negative: A (0,0,0), B (0,-1.5,0), C (0,-0.75,0) gives Index [0,1,0].
//  * A tolerance of 0 merges identical points only: (0.3,0.4,0.5) twice and (0.3000001,0.4,0.5) once keep two points, Index [0,0,1].
//  * A huge coordinate does not overflow: (1e300,0,0) twice and (-1e300,0,0) keep two points, Index [0,0,1].
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <string>
#include <vector>

#include "sq6_nodes_support.h"

D8_EXTRA_TEST(Sq20R3DeleteDuplicatePointsTextToleranceTextItemsAndTwoCandidates) {
  using namespace sq6n;
  auto run = [&](const std::vector<Value>& pts, const Value& tol, size_t kept, const std::vector<double>& index, const std::vector<double>& valence, const std::string& what) {
    Rig r("Delete Duplicate Points");
    r.FeedList(0, pts);
    r.Set(1, tol);
    r.Solve();
    Chk(r.node->error.empty() && r.Items(0).size() == kept && SameNums(r.Numbers(1), index, 0.0) && SameNums(r.Numbers(2), valence, 0.0),
        what + ": " + std::to_string(kept) + " points kept, index " + Join(index) + ", valence " + Join(valence) + " (got " + std::to_string(r.Items(0).size()) + ", index " + Join(r.Numbers(1)) +
            ", valence " + Join(r.Numbers(2)) + ", error '" + r.node->error + "')");
  };
  run({P(0, 0, 0), P(0.0005, 0, 0), P(0.002, 0, 0)}, T("close"), 2, {0, 0, 1}, {2, 1}, "tolerance given as text acts as 0.001");
  run({P(0, 0, 0), T("x"), P(5, 5, 5), P(0, 0, 0)}, N(0.001), 2, {0, 1, 0}, {2, 1}, "a text between the points is skipped");
  run({P(0, 0, 0), P(1.5, 0, 0), P(0.75, 0, 0)}, N(1.0), 2, {0, 1, 0}, {2, 1}, "a point 0.75 from two kept points joins the first (x)");
  run({P(0, 0, 0), P(0, 1.5, 0), P(0, 0.75, 0)}, N(1.0), 2, {0, 1, 0}, {2, 1}, "a point 0.75 from two kept points joins the first (y)");
  run({P(0, 0, 0), P(0, 0, 1.5), P(0, 0, 0.75)}, N(1.0), 2, {0, 1, 0}, {2, 1}, "a point 0.75 from two kept points joins the first (z)");
  run({P(0, 0, 0), P(0, -1.5, 0), P(0, -0.75, 0)}, N(1.0), 2, {0, 1, 0}, {2, 1}, "a point 0.75 from two kept points joins the first (negative y)");
  run({P(0, 0, 0), P(-1.5, 0, 0), P(-0.75, 0, 0)}, N(1.0), 2, {0, 1, 0}, {2, 1}, "a point 0.75 from two kept points joins the first (negative x)");
  run({P(0.3, 0.4, 0.5), P(0.3, 0.4, 0.5), P(0.3000001, 0.4, 0.5)}, N(0.0), 2, {0, 0, 1}, {2, 1}, "tolerance 0 merges identical points only");
  run({P(1e300, 0, 0), P(1e300, 0, 0), P(-1e300, 0, 0)}, N(0.001), 2, {0, 0, 1}, {2, 1}, "a huge coordinate does not overflow");
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
