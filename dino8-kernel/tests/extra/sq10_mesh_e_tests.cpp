// SQ10 mesh squad, file E: Normalize All over vertex groups (per-vertex sum 1, with locked groups).
#include <cmath>
#include <map>
#include <stdexcept>
#include <vector>

#include "dino8/kernel/vertex_weights.h"
#include "sq10_mesh_support.h"
#include "test_registry.h"

// ---- D8-BLENDER-SPLIT-0206: Normalize All and the lock option of vertex-group normalisation ------------------------------------------------------------------
// Groups A, B, C on 9 vertices. Per vertex the weights over all groups are scaled to sum 1: (0.1, 0.2, 0.2) sums to 0.5 and becomes (0.2, 0.4, 0.4); a vertex only in B
// with 0.3 becomes 1; (0.9, 0.9) becomes (0.5, 0.5); a vertex already adding up to 1 stays; all-zero members and a vertex in no group are unchanged; membership never
// changes. With A locked: (0.1, 0.2, 0.2) keeps A = 0.1 and scales B and C to share 0.9: (0.1, 0.45, 0.45); (A 0.9, B 0.9) gives (0.9, 0.1); (A 1.0, B 0.3) gives
// B = 0 (still a member); (A 0.4, B 0, C 0) is left as it is; a vertex with only A in the group set keeps A. A locked group out of range is refused.
D8_EXTRA_TEST(Sq10VertexGroupsNormalizeAllMakesEveryVertexSumToOneWithLocks) {
  using namespace dino8::kernel;
  using namespace sq10;
  const auto build = [] {
    VertexGroupSet set(9);
    const int a = AddVertexGroup(set, "A"), b = AddVertexGroup(set, "B"), c = AddVertexGroup(set, "C");
    set.weights[0] = {{a, 0.1f}, {b, 0.2f}, {c, 0.2f}};
    set.weights[1] = {{b, 0.3f}};
    set.weights[2] = {{a, 0.9f}, {b, 0.9f}};
    set.weights[3] = {{a, 0.25f}, {b, 0.25f}, {c, 0.5f}};
    set.weights[4] = {{a, 0.0f}, {b, 0.0f}};
    set.weights[5] = {};
    set.weights[6] = {{a, 1.0f}, {b, 0.3f}};
    set.weights[7] = {{a, 0.4f}, {b, 0.0f}, {c, 0.0f}};
    set.weights[8] = {{a, 0.7f}};
    return set;
  };
  const auto sum = [](const VertexGroupSet& s, int v) {
    double t = 0;
    for (const auto& [g, w] : s.weights[static_cast<size_t>(v)]) t += w;
    return t;
  };
  {
    VertexGroupSet s = build();
    NormalizeAllGroups(s);
    d8test::Check(Near(s.weights[0].at(0), 0.2, 1e-6) && Near(s.weights[0].at(1), 0.4, 1e-6) && Near(s.weights[0].at(2), 0.4, 1e-6), "(0.1, 0.2, 0.2) becomes (0.2, 0.4, 0.4)");
    d8test::Check(Near(s.weights[1].at(1), 1.0, 1e-6), "a vertex only in B with 0.3 becomes 1");
    d8test::Check(Near(s.weights[2].at(0), 0.5, 1e-6) && Near(s.weights[2].at(1), 0.5, 1e-6), "(0.9, 0.9) becomes (0.5, 0.5)");
    d8test::Check(Near(s.weights[3].at(0), 0.25, 1e-6) && Near(s.weights[3].at(2), 0.5, 1e-6), "a vertex that already adds up to 1 stays");
    d8test::Check(s.weights[4].size() == 2 && s.weights[4].at(0) == 0.0f && s.weights[4].at(1) == 0.0f && s.weights[5].empty(), "all-zero members and a vertex in no group are unchanged");
    d8test::Check(Near(s.weights[6].at(0), 1.0 / 1.3, 1e-6) && Near(s.weights[6].at(1), 0.3 / 1.3, 1e-6), "(1.0, 0.3) becomes (0.769231, 0.230769)");
    bool all_one = true;
    for (int v : {0, 1, 2, 3, 6, 7, 8}) all_one = all_one && Near(sum(s, v), 1.0, 1e-5);
    d8test::Check(all_one, "every vertex with a nonzero weight sums to 1");
    d8test::Check(s.weights[7].size() == 3 && s.weights[0].size() == 3 && s.weights[8].size() == 1 && Near(s.weights[8].at(0), 1.0, 1e-6), "membership never changes (a single group at 0.7 becomes 1)");
  }
  {
    VertexGroupSet s = build();
    NormalizeAllGroups(s, {0});
    d8test::Check(Near(s.weights[0].at(0), 0.1, 1e-6) && Near(s.weights[0].at(1), 0.45, 1e-6) && Near(s.weights[0].at(2), 0.45, 1e-6), "A locked: (0.1, 0.2, 0.2) becomes (0.1, 0.45, 0.45)");
    d8test::Check(Near(s.weights[2].at(0), 0.9, 1e-6) && Near(s.weights[2].at(1), 0.1, 1e-6), "A locked: (0.9, 0.9) becomes (0.9, 0.1)");
    d8test::Check(s.weights[6].size() == 2 && s.weights[6].at(0) == 1.0f && Near(s.weights[6].at(1), 0.0, 1e-9), "A locked at 1.0: B becomes 0 and stays a member");
    d8test::Check(s.weights[7].at(0) == 0.4f && s.weights[7].at(1) == 0.0f && s.weights[7].at(2) == 0.0f, "A locked, the others 0: left as it is (cannot reach 1)");
    d8test::Check(s.weights[8].at(0) == 0.7f && s.weights[1].size() == 1 && Near(s.weights[1].at(1), 1.0, 1e-6), "a vertex with only the locked group keeps it; one only in an unlocked group still goes to 1");
    VertexGroupSet two = build();
    NormalizeAllGroups(two, {0, 2});
    d8test::Check(Near(two.weights[0].at(0), 0.1, 1e-6) && Near(two.weights[0].at(2), 0.2, 1e-6) && Near(two.weights[0].at(1), 0.7, 1e-6), "A and C locked: (0.1, 0.2, 0.2) becomes (0.1, 0.7, 0.2)");
  }
  VertexGroupSet bad = build();
  bool threw = false, threw_neg = false;
  try { NormalizeAllGroups(bad, {3}); } catch (const std::invalid_argument&) { threw = true; }
  try { NormalizeAllGroups(bad, {-1}); } catch (const std::invalid_argument&) { threw_neg = true; }
  d8test::Check(threw && threw_neg, "a locked group out of range is refused");
}
