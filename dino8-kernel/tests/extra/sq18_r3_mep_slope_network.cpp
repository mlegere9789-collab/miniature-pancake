// SQ18 r3 test repair: ApplySlopeFromReference (bim4_calc.h), the rule that a new branch of a sloped pipe network inherits. A network of plan points joined by index
// pairs gets, at every node reachable from the reference node, the elevation  z_ref + slope x (path length from the reference along the pipes); an unreachable node and a
// reference index outside the list leave the elevations unchanged.
//
// Oracle: every path length is a 3-4-5 or 6-8-10 plan distance chosen here, and the expected elevations are z_ref + slope x length worked out in the comments.
#include <cmath>
#include <utility>
#include <vector>

#include "dino8/kernel/bim4_calc.h"
#include "test_registry.h"

namespace {
bool Near(double a, double b, double tol = 1e-12) { return std::fabs(a - b) <= tol; }
bool NearList(const std::vector<double>& a, const std::vector<double>& b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); ++i)
    if (!Near(a[i], b[i])) return false;
  return true;
}
}  // namespace

// Plan points p0 (0,0), p1 (3,4), p2 (3,10), p3 (-3,4), p4 (50,50) alone, p5 (3,4) on top of p1. Pipes (1,0), (1,2), (3,1), (1,5) (the pair order differs from the direction of
// travel on purpose). Starting elevations 5, 6, 7, 8, 9, 100; slope 0.1.
//  From the reference p1 (z 6): p0 is 5 away (|(3,4)|), p2 is 6 away, p3 is 6 away, p5 is 0 away, p4 is not connected:
//   p0 = 6 + 0.5 = 6.5, p1 = 6, p2 = 6 + 0.6 = 6.6, p3 = 6.6, p4 = 9 (as before), p5 = 6 (it lies on the reference, 0 away, so it is moved to 6 from its 100).
//  From the reference p3 (z 8): p1 is 6 away, p0 is 6 + 5 = 11 away, p2 is 6 + 6 = 12 away, p5 is 6 + 0 = 6 away, p4 not connected:
//   p3 = 8, p1 = 8.6, p0 = 8 + 1.1 = 9.1, p2 = 8 + 1.2 = 9.2, p5 = 8.6, p4 = 9.
//  From the reference p0 (z 5): p1 5 away, p2 11, p3 11, p5 5: p0 = 5, p1 = 5.5, p2 = 6.1, p3 = 6.1, p5 = 5.5, p4 = 9.
//  A negative slope -0.05 from p1: p0 = 6 - 0.25 = 5.75, p2 = 6 - 0.3 = 5.7.
//  A reference index of -1, 6 (= the point count) or 9 changes nothing; a network with no pipes changes only nothing (the reference keeps its own z).
D8_EXTRA_TEST(Sq18R3MepSlopeFromReferenceFollowsThePipePathLength) {
  using dino8::kernel::bim3::P2;
  const std::vector<P2> pts = {{0, 0}, {3, 4}, {3, 10}, {-3, 4}, {50, 50}, {3, 4}};
  const std::vector<std::pair<int, int>> pipes = {{1, 0}, {1, 2}, {3, 1}, {1, 5}};
  const std::vector<double> z = {5, 6, 7, 8, 9, 100};
  d8test::Check(NearList(dino8::kernel::bim4::ApplySlopeFromReference(pts, z, pipes, 1, 0.1), {6.5, 6.0, 6.6, 6.6, 9.0, 6.0}),
                "reference p1, slope 0.1: p0 6.5 (5 m away, reached through the pair written (1,0)), p2 6.6, p3 6.6 (pair (3,1)), p5 6 (on the reference), p4 not connected: unchanged 9");
  d8test::Check(NearList(dino8::kernel::bim4::ApplySlopeFromReference(pts, z, pipes, 3, 0.1), {9.1, 8.6, 9.2, 8.0, 9.0, 8.6}),
                "reference p3, slope 0.1: p1 8.6, p0 9.1 and p2 9.2 (path lengths 11 and 12 through p1), p5 8.6, p4 unchanged");
  d8test::Check(NearList(dino8::kernel::bim4::ApplySlopeFromReference(pts, z, pipes, 0, 0.1), {5.0, 5.5, 6.1, 6.1, 9.0, 5.5}), "reference p0, slope 0.1: 5, 5.5, 6.1, 6.1, unchanged 9, 5.5");
  d8test::Check(NearList(dino8::kernel::bim4::ApplySlopeFromReference(pts, z, pipes, 1, -0.05), {5.75, 6.0, 5.7, 5.7, 9.0, 6.0}), "reference p1, slope -0.05: the network falls away from the reference: 5.75, 6, 5.7, 5.7");
  for (int bad : {-1, 6, 9})
    d8test::Check(NearList(dino8::kernel::bim4::ApplySlopeFromReference(pts, z, pipes, bad, 0.1), z), "a reference index outside 0..5 changes no elevation");
  d8test::Check(NearList(dino8::kernel::bim4::ApplySlopeFromReference(pts, z, {}, 2, 0.1), z), "no pipes: nothing is reachable and the elevations stay (the reference keeps its own)");
  // a pipe whose far end is the reference's own neighbour in both pair orders gives the same answer
  d8test::Check(NearList(dino8::kernel::bim4::ApplySlopeFromReference(pts, z, {{0, 1}, {2, 1}, {1, 3}, {5, 1}}, 1, 0.1), {6.5, 6.0, 6.6, 6.6, 9.0, 6.0}), "the pair order of a pipe does not matter");
}

// AddBranchInheritingSlope from a junction that is not on the x axis: junction p1 (3,4) at elevation 6 in the network above, branch end (6,8): plan length |(3,4)| = 5, so the new
// point is at 6 + 0.1 x 5 = 6.5 (a wrong sign of dx or dy in the plan length would give hypot(9,4) = 9.85 or hypot(3,12) = 12.4). The branch end at (3,10) is 6 away: 6 + 0.6 = 6.6.
D8_EXTRA_TEST(Sq18R3MepNewBranchPlanLengthFromAnOffAxisJunction) {
  using dino8::kernel::bim3::P2;
  const std::vector<P2> pts = {{0, 0}, {3, 4}, {3, 10}};
  const std::vector<double> z = {5, 6, 7};
  const std::vector<double> a = dino8::kernel::bim4::AddBranchInheritingSlope(pts, z, 1, {6, 8}, 0.1);
  d8test::Check(a.size() == 4 && Near(a[3], 6.5) && Near(a[0], 5) && Near(a[1], 6) && Near(a[2], 7), "branch (3,4) -> (6,8): plan length 5, end at 6.5, the others kept");
  const std::vector<double> b = dino8::kernel::bim4::AddBranchInheritingSlope(pts, z, 1, {3, 10}, 0.1);
  d8test::Check(b.size() == 4 && Near(b[3], 6.6), "branch (3,4) -> (3,10): plan length 6, end at 6.6");
  const std::vector<double> c = dino8::kernel::bim4::AddBranchInheritingSlope(pts, z, 2, {-3, 2}, 0.0);
  d8test::Check(c.size() == 4 && Near(c[3], 7.0), "a flat route (slope 0): the branch end stays at the junction elevation 7");
  d8test::Check(dino8::kernel::bim4::AddBranchInheritingSlope(pts, z, 3, {0, 0}, 0.1).empty() && dino8::kernel::bim4::AddBranchInheritingSlope(pts, {1.0, 2.0}, 1, {0, 0}, 0.1).empty(),
                "a junction index equal to the point count, or an elevation list of the wrong length, gives no result");
}
