// Squad "flow", wave 11: Grasshopper list, tree and maths components that had no headless test (Remap Numbers, Series, Reverse List,
// Partition List, Simplify Tree). Each test builds a real Flow graph around the component, solves it headlessly, saves it to .dflow
// text, reloads and solves again. Expected values are hand-worked tables written below.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <cmath>
#include <string>
#include <vector>

#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;
// Each component documents itself: the palette entry carries a description of what it does and which corners it settles.
bool Documented(const std::string& type) {
  const NodeDef* d = Palette(type);
  return d && d->description.size() > 60;
}
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-MATHS-0011 Remap Numbers: remap numbers from a source domain to a target domain.
// Oracle: linear interpolation, worked by hand (t = (v - s0) / (s1 - s0), result t0 + t (t1 - t0)):
//   (5; 0..10 -> 0..100) 50; (0) 0; (10) 100; (15) 150 and (-5) -50 (extrapolated, not clamped);
//   target reversed (5; 0..10 -> 100..0) 50, (2.5; 0..10 -> 100..0) 75; source reversed (3; 10..0 -> 0..100) 70;
//   offset domains (7; 4..8 -> -1..1): t = 0.75, result 0.5; defaults (source 0..1, target 0..1): 0.25 -> 0.25;
//   zero-width source (5; 3..3 -> 10..20) gives Target Min 10; zero-width target (4; 0..8 -> 7..7) gives 7.
D8_EXTRA_TEST(Sq11FlowRemapNumbersLinearMapping) {
  Chk(InPalette("Remap Numbers", "Maths", "Domain"), "Remap Numbers is in the palette under Maths > Domain");
  Chk(Documented("Remap Numbers"), "Remap Numbers carries a description in the palette");
  struct Row { double v, s0, s1, t0, t1, want; };
  const std::vector<Row> rows = {
      {5, 0, 10, 0, 100, 50}, {0, 0, 10, 0, 100, 0}, {10, 0, 10, 0, 100, 100}, {15, 0, 10, 0, 100, 150}, {-5, 0, 10, 0, 100, -50},
      {5, 0, 10, 100, 0, 50}, {2.5, 0, 10, 100, 0, 75}, {3, 10, 0, 0, 100, 70}, {7, 4, 8, -1, 1, 0.5}, {5, 3, 3, 10, 20, 10}, {4, 0, 8, 7, 7, 7},
  };
  for (const Row& w : rows) {
    Rig r("Remap Numbers");
    Chk(r.node != nullptr, "Remap Numbers can be added to a graph");
    if (!r.node) return;
    r.Set(0, N(w.v)); r.Set(1, N(w.s0)); r.Set(2, N(w.s1)); r.Set(3, N(w.t0)); r.Set(4, N(w.t1));
    BothWays(r, "Remap " + std::to_string(w.v) + " from " + std::to_string(w.s0) + ".." + std::to_string(w.s1) + " to " + std::to_string(w.t0) + ".." + std::to_string(w.t1), [&](Rig& x, const std::string& ww) {
      Chk(x.node->error.empty() && x.Items(0).size() == 1 && Near(x.Num(0), w.want, 1e-12), ww + ": " + std::to_string(w.want) + " (got " + std::to_string(x.Num(0)) + ")");
    });
  }
  {  // defaults: source 0..1 and target 0..1 give the identity
    Rig r("Remap Numbers");
    r.FeedNums(0, {0.25, 0.0, 1.0, 2.0, -0.5});
    r.Solve();
    Chk(SameNums(r.Numbers(0), {0.25, 0, 1, 2, -0.5}, 1e-12), "with the default domains (0..1 to 0..1) every number maps to itself, got " + Join(r.Numbers(0)));
  }
  {  // a list of values and a list of target maxima combine item by item (longest-list matching)
    Rig r("Remap Numbers");
    r.FeedNums(0, {2.5, 5, 7.5});
    r.Set(1, N(0)); r.Set(2, N(10)); r.Set(3, N(0)); r.Set(4, N(1));
    r.Solve();
    Chk(SameNums(r.Numbers(0), {0.25, 0.5, 0.75}, 1e-12), "a list of values maps item by item: 2.5, 5, 7.5 on 0..10 -> 0..1 gives 0.25, 0.5, 0.75, got " + Join(r.Numbers(0)));
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-SETS-0030 Series: series with start, step and count.
// Oracle: item i of the series is Start + Step x i (hand-worked):
//   (0, 1, 5) 0 1 2 3 4;  (10, -2.5, 4) 10 7.5 5 2.5;  (3, 0, 3) 3 3 3;  (2, 4, 1) 2;  Count 0 and Count -3 give nothing;
//   (0, 0.1, 10): item i is i / 10 within 1e-15 (the last is 0.9) and (0, 0.1, 1000): item i within 1e-13 of i / 10 (adding 0.1 a thousand times would be 1.4e-12 off);  (1e6, 0.001, 5): 1000000, 1000000.001, ... (item i = 1e6 + i / 1000, within 1e-9);
//   defaults Start 0, Step 1, Count 10: 0 .. 9;  Count 100001 is limited to 100000 items (the last is 99999).
D8_EXTRA_TEST(Sq11FlowSeriesStartStepCount) {
  Chk(InPalette("Series", "Maths", "Sequence"), "Series is in the palette under Maths > Sequence");
  Chk(Documented("Series"), "Series carries a description in the palette");
  struct Row { double a, s; int n; std::vector<double> want; };
  const std::vector<Row> rows = {
      {0, 1, 5, {0, 1, 2, 3, 4}}, {10, -2.5, 4, {10, 7.5, 5, 2.5}}, {3, 0, 3, {3, 3, 3}}, {2, 4, 1, {2}}, {5, 1, 0, {}}, {5, 1, -3, {}},
  };
  for (const Row& w : rows) {
    Rig r("Series");
    Chk(r.node != nullptr, "Series can be added to a graph");
    if (!r.node) return;
    r.Set(0, N(w.a)); r.Set(1, N(w.s)); r.Set(2, I(w.n));
    BothWays(r, "Series (" + std::to_string(w.a) + ", " + std::to_string(w.s) + ", " + std::to_string(w.n) + ")", [&](Rig& x, const std::string& ww) {
      Chk(SameNums(x.Numbers(0), w.want, 1e-12), ww + ": " + Join(w.want) + " got " + Join(x.Numbers(0)));
    });
  }
  {
    Rig r("Series");
    r.Set(0, N(0)); r.Set(1, N(0.1)); r.Set(2, I(10));
    r.Solve();
    const std::vector<double> got = r.Numbers(0);
    bool ok = got.size() == 10;
    for (size_t i = 0; ok && i < got.size(); ++i) ok = std::fabs(got[i] - static_cast<double>(i) / 10.0) <= 1e-15;
    Chk(ok && got.size() == 10 && std::fabs(got[9] - 0.9) <= 1e-15, "Series (0, 0.1, 10): item i is i / 10 within 1e-15, the last is 0.9");
  }
  {  // no accumulation: item i of 1000 is 0.1 i, within 1e-13 of i / 10 (adding 0.1 a thousand times is 1.4e-12 off)
    Rig r("Series");
    r.Set(0, N(0)); r.Set(1, N(0.1)); r.Set(2, I(1000));
    r.Solve();
    const std::vector<double> got = r.Numbers(0);
    bool ok = got.size() == 1000;
    for (size_t i = 0; ok && i < got.size(); ++i) ok = std::fabs(got[i] - static_cast<double>(i) / 10.0) <= 1e-13;
    Chk(ok, "Series (0, 0.1, 1000): every item i is within 1e-13 of i / 10 (no error builds up)");
  }
  {
    Rig r("Series");
    r.Set(0, N(1e6)); r.Set(1, N(0.001)); r.Set(2, I(5));
    r.Solve();
    const std::vector<double> got = r.Numbers(0);
    bool ok = got.size() == 5;
    for (size_t i = 0; ok && i < got.size(); ++i) ok = std::fabs(got[i] - (1e6 + static_cast<double>(i) / 1000.0)) <= 1e-9;
    Chk(ok, "Series (1e6, 0.001, 5): item i is 1e6 + i / 1000 within 1e-9");
  }
  {  // defaults
    Rig r("Series");
    r.Solve();
    Chk(SameNums(r.Numbers(0), {0, 1, 2, 3, 4, 5, 6, 7, 8, 9}, 0.0), "the defaults (Start 0, Step 1, Count 10) give 0 to 9, got " + Join(r.Numbers(0)));
  }
  {  // count limit
    Rig r("Series");
    r.Set(0, N(0)); r.Set(1, N(1)); r.Set(2, I(100001));
    r.Solve();
    const std::vector<double> got = r.Numbers(0);
    Chk(got.size() == 100000 && got.back() == 99999 && got.front() == 0, "Count 100001 is limited to 100000 items (0 .. 99999), got " + std::to_string(got.size()));
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-SETS-0004 Reverse List: reverse the order of a list.
// Oracle: the definition. [a b c d e] -> [e d c b a]; one item stays; an empty list stays empty; two numbers [1 2] -> [2 1]; mixed kinds (number, text, point) keep their kind
// and move together; reversing twice gives the original; a list on branch {0} of a tree is reversed in place: {0}[1 2 3] -> {0}[3 2 1].
D8_EXTRA_TEST(Sq11FlowReverseListOrder) {
  Chk(InPalette("Reverse List", "Sets", "List"), "Reverse List is in the palette under Sets > List");
  Chk(Documented("Reverse List"), "Reverse List carries a description in the palette");
  {
    Rig r("Reverse List");
    Chk(r.node != nullptr, "Reverse List can be added to a graph");
    if (!r.node) return;
    r.FeedList(0, {T("a"), T("b"), T("c"), T("d"), T("e")});
    BothWays(r, "Reverse List five texts", [&](Rig& x, const std::string& w) {
      Chk(x.Texts(0) == std::vector<std::string>({"e", "d", "c", "b", "a"}), w + ": [a b c d e] -> [e d c b a]");
    });
  }
  {
    Rig one("Reverse List");
    one.FeedList(0, {N(7)});
    one.Solve();
    Chk(SameNums(one.Numbers(0), {7}, 0.0), "one item stays");
    Rig two("Reverse List");
    two.FeedNums(0, {1, 2});
    two.Solve();
    Chk(SameNums(two.Numbers(0), {2, 1}, 0.0), "[1 2] -> [2 1]");
    Rig none("Reverse List");
    none.Solve();
    Chk(none.Out(0).ItemCount() == 0, "an empty list stays empty");
  }
  {
    Rig r("Reverse List");
    r.FeedList(0, {N(1), T("two"), P(3, 3, 3)});
    r.Solve();
    const std::vector<Value> out = r.Items(0);
    Chk(out.size() == 3 && out[0].kind == Kind::Point && PointIs(out[0], 3, 3, 3) && out[1].kind == Kind::Text && out[1].text == "two" && out[2].kind == Kind::Number && out[2].num == 1,
        "mixed kinds move together: [1, \"two\", (3,3,3)] -> [(3,3,3), \"two\", 1]");
    Rig back("Reverse List");
    back.Feed(0, Tree::FromList(out));
    back.Solve();
    const std::vector<Value> again = back.Items(0);
    Chk(again.size() == 3 && again[0].kind == Kind::Number && again[0].num == 1 && again[2].kind == Kind::Point, "reversing twice gives the original order");
  }
  {  // a list that arrives as a one-branch tree is reversed in place
    Tree t;
    for (double x : {1, 2, 3}) t.Add(N(x), {0});
    Rig r("Reverse List");
    r.Feed(0, t);
    BothWays(r, "Reverse List tree", [&](Rig& x, const std::string& w) {
      Chk(Dump(x.Out(0)) == "{0}[3,2,1]", w + ": {0}[1 2 3] -> {0}[3 2 1], got " + Dump(x.Out(0)));
    });
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-SETS-0015 Partition List: partition a list into sublists as a tree.
// Oracle: the definition, ten items 0..9 with Size 3 -> four branches {0;0}[0 1 2] {0;1}[3 4 5] {0;2}[6 7 8] {0;3}[9] (the last holds the remainder 1);
//   Size 5 -> {0;0}[0..4] {0;1}[5..9]; Size 10 and Size 11 -> one branch of ten; Size 1 -> ten branches of one; Size 0 and -2 count as 1;
//   an empty list gives no branches; the default Size is 3.
D8_EXTRA_TEST(Sq11FlowPartitionListChunks) {
  Chk(InPalette("Partition List", "Sets", "List"), "Partition List is in the palette under Sets > List");
  Chk(Documented("Partition List"), "Partition List carries a description in the palette");
  std::vector<double> ten;
  for (int i = 0; i < 10; ++i) ten.push_back(i);
  struct Row { int size; std::string want; };
  const std::vector<Row> rows = {
      {3, "{0;0}[0,1,2];{0;1}[3,4,5];{0;2}[6,7,8];{0;3}[9]"},
      {5, "{0;0}[0,1,2,3,4];{0;1}[5,6,7,8,9]"},
      {10, "{0;0}[0,1,2,3,4,5,6,7,8,9]"},
      {11, "{0;0}[0,1,2,3,4,5,6,7,8,9]"},
      {1, "{0;0}[0];{0;1}[1];{0;2}[2];{0;3}[3];{0;4}[4];{0;5}[5];{0;6}[6];{0;7}[7];{0;8}[8];{0;9}[9]"},
      {0, "{0;0}[0];{0;1}[1];{0;2}[2];{0;3}[3];{0;4}[4];{0;5}[5];{0;6}[6];{0;7}[7];{0;8}[8];{0;9}[9]"},
      {-2, "{0;0}[0];{0;1}[1];{0;2}[2];{0;3}[3];{0;4}[4];{0;5}[5];{0;6}[6];{0;7}[7];{0;8}[8];{0;9}[9]"},
  };
  for (const Row& w : rows) {
    Rig r("Partition List");
    Chk(r.node != nullptr, "Partition List can be added to a graph");
    if (!r.node) return;
    r.FeedNums(0, ten);
    r.Set(1, I(w.size));
    BothWays(r, "Partition List size " + std::to_string(w.size), [&](Rig& x, const std::string& ww) {
      Chk(Dump(x.Out(0)) == w.want, ww + ": " + w.want + " got " + Dump(x.Out(0)));
    });
  }
  {
    Rig r("Partition List");
    r.Solve();
    Chk(r.Out(0).ItemCount() == 0 && r.Out(0).branches.empty(), "an empty list gives no branches");
  }
  {  // default Size is 3
    Rig r("Partition List");
    r.FeedNums(0, ten);
    r.Solve();
    Chk(r.Out(0).branches.size() == 4, "the default Size is 3 (ten items give 4 branches), got " + std::to_string(r.Out(0).branches.size()));
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-SETS-0053 Simplify Tree: remove the common path prefix.
// Oracle: the definition (drop the leading indices every branch path starts with), hand-worked:
//   {0;0;0}[a] {0;0;1}[b] -> {0}[a] {1}[b];   {0;0;0}[a] {0;1;0}[b] -> {0;0}[a] {1;0}[b] (only {0} is shared);   {0}[a] {1}[b] -> unchanged (nothing shared);
//   {4;2;7}[a] {5;2;8}[b] -> unchanged (a later index that happens to be equal does not count when the first differs);
//   {5;2;7}[a] {4;2;8}[b] -> unchanged (the first indices differ whichever is larger);
//   an empty path next to {1;2} -> {0} and {1;2} (nothing is shared, and a branch never stays without a path);
//   {0;1}[a] {0;1;2}[b] -> {0;1}[a] {2}[b] and {0;1;2}[a] {0;1}[b] -> {2}[a] {0;1}[b] (the shared prefix is {0;1}; a branch whose whole path it is keeps its path, so no branch is left without one);
//   one branch {2;3}[a b] -> {0}[a b];   {0;1;5}[a] {0;1;7;1}[b] -> {5}[a] {7;1}[b] (different lengths, shared {0;1});   {4;2}[a] {5;2}[b] -> unchanged (the first index differs);
//   the items and their order never change.
D8_EXTRA_TEST(Sq11FlowSimplifyTreeCommonPrefix) {
  Chk(InPalette("Simplify Tree", "Sets", "Tree"), "Simplify Tree is in the palette under Sets > Tree");
  Chk(Documented("Simplify Tree"), "Simplify Tree carries a description in the palette");
  struct Br { std::vector<int> path; std::vector<std::string> items; };
  struct Case { std::vector<Br> in; std::string want; std::string what; };
  const std::vector<Case> cases = {
      {{{{0, 0, 0}, {"a"}}, {{0, 0, 1}, {"b"}}}, "{0}[a];{1}[b]", "two branches sharing {0;0}"},
      {{{{0, 0, 0}, {"a"}}, {{0, 1, 0}, {"b"}}}, "{0;0}[a];{1;0}[b]", "two branches sharing only {0}"},
      {{{{0}, {"a"}}, {{1}, {"b"}}}, "{0}[a];{1}[b]", "nothing shared"},
      {{{{2, 3}, {"a", "b"}}}, "{0}[a,b]", "one branch"},
      {{{{0, 1, 5}, {"a"}}, {{0, 1, 7, 1}, {"b"}}}, "{5}[a];{7;1}[b]", "different lengths"},
      {{{{4, 2}, {"a"}}, {{5, 2}, {"b"}}}, "{4;2}[a];{5;2}[b]", "first index differs"},
      {{{{4, 2, 7}, {"a"}}, {{5, 2, 8}, {"b"}}}, "{4;2;7}[a];{5;2;8}[b]", "first index differs, later indices partly equal"},
      {{{{5, 2, 7}, {"a"}}, {{4, 2, 8}, {"b"}}}, "{5;2;7}[a];{4;2;8}[b]", "first index differs, the later branch has the smaller one"},
      {{{{0, 1}, {"a"}}, {{0, 1, 2}, {"b"}}}, "{0;1}[a];{2}[b]", "a branch whose whole path is the shared prefix keeps its path"},
      {{{{0, 1, 2}, {"a"}}, {{0, 1}, {"b"}}}, "{2}[a];{0;1}[b]", "the shorter branch last"},
      {{{{}, {"a"}}, {{1, 2}, {"b"}}}, "{0}[a];{1;2}[b]", "a branch with an empty path gets {0}"},
      {{{{0, 0, 0}, {"a", "b"}}, {{0, 0, 1}, {"c"}}, {{0, 0, 2}, {"d", "e", "f"}}}, "{0}[a,b];{1}[c];{2}[d,e,f]", "three branches, order of items kept"},
  };
  for (const Case& cs : cases) {
    Tree t;
    for (const Br& b : cs.in) for (const std::string& it : b.items) t.Add(T(it), b.path);
    Rig r("Simplify Tree");
    Chk(r.node != nullptr, "Simplify Tree can be added to a graph");
    if (!r.node) return;
    r.Feed(0, t);
    BothWays(r, "Simplify Tree " + cs.what, [&](Rig& x, const std::string& w) {
      Chk(Dump(x.Out(0)) == cs.want, w + ": " + cs.want + " got " + Dump(x.Out(0)));
    });
  }
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
