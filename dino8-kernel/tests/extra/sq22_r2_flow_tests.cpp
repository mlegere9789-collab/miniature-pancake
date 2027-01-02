// SQ22 r2: extra assertions for Flow node rows that the mutation gate found weakly covered. Each expected value is a closed form or a definition written in the test.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;
}  // namespace

// D8-GH-PARAMS-0045 (a solved swatch is clean). Statement: a colour parameter whose output is exactly the colour it holds, also after save and load. Oracle: solving a graph evaluates
// every node that is marked as needing it and then leaves nothing marked, so right after a solve no node is dirty and a second solve (without marking anything) evaluates
// no node; after a change of the swatch colour and a new marking the next solve evaluates exactly the one node and gives the new colour; the reloaded graph is clean after its solve too.
D8_EXTRA_TEST(Sq22R2ColourSwatchLeavesNothingDirtyAfterASolveAndReSolvesOnlyWhenMarked) {
  Rig r("Colour Swatch");
  if (!r.node) { Chk(false, "Colour Swatch can be added to a graph"); return; }
  r.node->colour = Colour{0.25f, 0.5f, 0.75f, 0.125f};
  r.g.MarkAllDirty();
  Chk(r.g.AnyDirty() && r.node->dirty, "marked: the swatch is dirty");
  const SolveStats first = r.g.Solve(nullptr);
  Chk(first.solved_nodes == 1 && !r.node->dirty && !r.g.AnyDirty(), "the first solve evaluates the one node and leaves it clean");
  const SolveStats second = r.g.Solve(nullptr);
  Chk(second.solved_nodes == 0, "a second solve without marking evaluates nothing");
  Chk(r.Item(0).kind == Kind::Colour && r.Item(0).colour.r == 0.25f && r.Item(0).colour.g == 0.5f && r.Item(0).colour.b == 0.75f && r.Item(0).colour.a == 0.125f, "the output stays the colour held");
  r.node->colour = Colour{1.f, 0.f, 0.5f, 1.f};
  r.g.MarkAllDirty();
  const SolveStats third = r.g.Solve(nullptr);
  Chk(third.solved_nodes == 1 && !r.g.AnyDirty() && r.Item(0).colour.r == 1.f && r.Item(0).colour.g == 0.f && r.Item(0).colour.b == 0.5f && r.Item(0).colour.a == 1.f, "a changed colour is re-solved once when marked, and the graph is clean again");
  std::unique_ptr<Rig> again = r.Reload();
  if (!again->node) { Chk(false, "the swatch survives a save and a load"); return; }
  again->g.MarkAllDirty();
  const SolveStats loaded = again->g.Solve(nullptr);
  Chk(loaded.solved_nodes == 1 && !again->g.AnyDirty() && again->Item(0).colour.r == 1.f && again->Item(0).colour.g == 0.f && again->Item(0).colour.b == 0.5f && again->Item(0).colour.a == 1.f, "the reloaded graph solves once to the same colour and is clean");
}

// D8-GH-XFORM-0006 (a Factor that is not a number). Statement: Scale multiplies by Factor about Center; the port Factor defaults to 2. Oracle: a Factor input that does not hold a
// number is read as an unset input, which takes the port default 2 (clause: defaults centre (0,0,0) and factor 2), so the point (1,2,3) goes to (2,4,6) about the origin; a
// numeric Factor given as text is not a number either; a Factor of 1 (the identity) must differ from the default, so the point (1,2,3) stays (1,2,3) there.
D8_EXTRA_TEST(Sq22R2ScaleReadsAFactorThatIsNotANumberAsTheDefaultTwo) {
  Rig r("Scale");
  if (!r.node) { Chk(false, "Scale can be added to a graph"); return; }
  r.FeedList(0, {P(1, 2, 3)});
  r.Set(1, P(0, 0, 0));
  r.Set(2, T("not a number"));
  r.Solve();
  const Value o = r.Item(0);
  Chk(r.node->error.empty() && o.kind == Kind::Point && Near(o.point.x, 2.0, 1e-12) && Near(o.point.y, 4.0, 1e-12) && Near(o.point.z, 6.0, 1e-12), "a text Factor is unset: the default 2 gives (2, 4, 6)");
  Rig one("Scale");
  one.FeedList(0, {P(1, 2, 3)});
  one.Set(1, P(0, 0, 0));
  one.Set(2, N(1.0));
  one.Solve();
  const Value u = one.Item(0);
  Chk(one.node->error.empty() && u.kind == Kind::Point && Near(u.point.x, 1.0, 1e-12) && Near(u.point.y, 2.0, 1e-12) && Near(u.point.z, 3.0, 1e-12), "Factor 1 leaves the point where it is (the default is not 1)");
  Rig neg("Scale");
  neg.FeedList(0, {P(1, 2, 3)});
  neg.Set(1, P(0, 0, 0));
  neg.Set(2, N(-2.0));
  neg.Solve();
  const Value m = neg.Item(0);
  Chk(neg.node->error.empty() && m.kind == Kind::Point && Near(m.point.x, -2.0, 1e-12) && Near(m.point.y, -4.0, 1e-12) && Near(m.point.z, -6.0, 1e-12), "Factor -2 gives (-2, -4, -6): the default is not -2");
}

// D8-BLENDER-CENSUS-0419 (huge exponents of 0, 1 and -1). Statement: Integer Math Power on whole numbers up to 2^53. Oracle: 1^n = 1 and 0^n = 0 (n >= 1) for every n, and (-1)^n is
// 1 for even n and -1 for odd n; the exponent can be as large as 2^53 - 1 = 9007199254740991 (an odd number) or 2^53 (even), so the node has to answer at once and not count to n: the
// answers 1, 0, 1, -1 and -1, 1 are exact values below 2^53. The test returns at once for the correct node; a node that multiplies n times never returns in test time.
D8_EXTRA_TEST(Sq22R2IntegerPowerOfZeroOneAndMinusOneAnswersForHugeExponents) {
  auto run = [](long long a, long long b) {
    auto r = std::make_unique<Rig>("Integer Math");
    r->Set(0, I(6)); r->Set(1, N(static_cast<double>(a))); r->Set(2, N(static_cast<double>(b))); r->Set(3, N(0));
    r->Solve();
    return r;
  };
  const long long big = 9007199254740991LL, huge = 9007199254740992LL;
  struct Case { long long a, b, want; };
  const Case cases[] = {{1, big, 1}, {1, huge, 1}, {0, big, 0}, {0, huge, 0}, {-1, big, -1}, {-1, huge, 1}, {1, 0, 1}, {0, 0, 1}, {-1, 0, 1}, {-1, 1, -1}, {-1, 2, 1}};
  for (const Case& c : cases) {
    auto r = run(c.a, c.b);
    Chk(r->node->error.empty() && r->Num(0) == static_cast<double>(c.want), "Integer Math power " + std::to_string(c.a) + "^" + std::to_string(c.b) + " = " + std::to_string(c.want));
  }
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
