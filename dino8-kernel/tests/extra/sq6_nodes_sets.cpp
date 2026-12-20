// Squad "nodes", Grasshopper Sets components (List, Sequence, Sets, Text, Tree) and the Text parameter. One test per Register row.
// Each test builds a real Flow graph around the component, solves it headlessly, saves it to .dflow text, reloads the text into a
// fresh graph, solves again and compares BOTH results with expected values worked out by hand in the comment above the test.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <cmath>
#include <string>
#include <vector>

#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;

std::vector<std::string> Strs(const Rig& r, int port) { return r.Texts(port); }
bool SameStrs(const std::vector<std::string>& a, const std::vector<std::string>& b) { return a == b; }
std::string Show(const std::vector<std::string>& v) {
  std::string s = "[";
  for (size_t i = 0; i < v.size(); ++i) s += (i ? "|" : "") + v[i];
  return s + "]";
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-SETS-0026 Longest List (Sets > List): Match list lengths to longest by repeating last.
// Oracle: both outputs have length max(|A|, |B|); the shorter list is continued with its own last item.
// A = [1, 2, 3, 4], B = ["a", "b"]  ->  A' = [1, 2, 3, 4], B' = ["a", "b", "b", "b"]. Swapped roles the same. Equal lengths: unchanged.
// An empty list has no last item to repeat: it stays empty, the other list is unchanged, and the node warns (negative control).
D8_EXTRA_TEST(Sq6NodesLongestListRepeatsLast) {
  Chk(InPalette("Longest List", "Sets", "List"), "Longest List is in the palette under Sets > List");
  {
    Rig r("Longest List");
    r.FeedNums(0, {1, 2, 3, 4});
    r.FeedList(1, {T("a"), T("b")});
    BothWays(r, "Longest List A longer", [&](Rig& x, const std::string& w) {
      Chk(SameStrs(Strs(x, 0), {"1", "2", "3", "4"}), w + ": A is unchanged " + Show(Strs(x, 0)));
      Chk(SameStrs(Strs(x, 1), {"a", "b", "b", "b"}), w + ": B is continued with its last item " + Show(Strs(x, 1)));
    });
  }
  {
    Rig r("Longest List");
    r.FeedList(0, {T("x")});
    r.FeedNums(1, {10, 20, 30});
    r.Solve();
    Chk(SameStrs(Strs(r, 0), {"x", "x", "x"}) && SameStrs(Strs(r, 1), {"10", "20", "30"}), "B longer: A = [x] becomes [x, x, x]");
  }
  {
    // H7 hardening. A two-item list A is continued with ITS OWN last item (not its first, not B's): A = [1, 2], B = [a, b, c, d]
    // -> A' = [1, 2, 2, 2]. An empty List A (nothing to repeat) stays empty, B is unchanged and the node warns.
    Rig r("Longest List");
    r.FeedNums(0, {1, 2});
    r.FeedList(1, {T("a"), T("b"), T("c"), T("d")});
    r.Solve();
    Chk(SameStrs(Strs(r, 0), {"1", "2", "2", "2"}) && SameStrs(Strs(r, 1), {"a", "b", "c", "d"}), "A = [1,2] against four items becomes [1,2,2,2], B unchanged: " + Show(Strs(r, 0)));
    Rig e("Longest List");
    e.FeedNums(1, {1, 2});
    e.Solve();
    Chk(e.Out(0).ItemCount() == 0 && SameStrs(Strs(e, 1), {"1", "2"}) && !e.node->warning.empty() && e.node->error.empty(),
        "an empty List A stays empty, B is unchanged and the node warns without an error");
  }
  {
    Rig r("Longest List");
    r.FeedNums(0, {1, 2});
    r.FeedNums(1, {7, 8});
    r.Solve();
    Chk(SameStrs(Strs(r, 0), {"1", "2"}) && SameStrs(Strs(r, 1), {"7", "8"}), "equal lengths: both lists unchanged");
  }
  {
    Rig r("Longest List");
    r.FeedNums(0, {1, 2, 3});
    r.Solve();
    Chk(SameStrs(Strs(r, 0), {"1", "2", "3"}) && r.Out(1).ItemCount() == 0 && !r.node->warning.empty(),
        "an empty B stays empty (nothing to repeat), A is unchanged and the node warns");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-SETS-0012 Weave (Sets > List): Weave lists by pattern.
// Oracle (worked by hand; the pattern repeats, entry k takes the next unused item of stream k, an exhausted stream is skipped):
//  pattern [0,0,1], S0 = [1,2,3,4], S1 = [10,20]  ->  1 2 10 | 3 4 20            = [1,2,10,3,4,20]
//  pattern [0,1],   S0 = [1,2,3],   S1 = [10]     ->  1 10 | 2 (skip) | 3         = [1,10,2,3]
//  pattern [1,0],   S0 = [1,2],     S1 = [10,20]  ->  10 1 | 20 2                 = [10,1,20,2]
//  pattern [0,1,2], S0 = [1,2], S1 = [10,20], S2 = [100] -> 1 10 100 | 2 20       = [1,10,100,2,20]
//  pattern [0],     S0 = [1,2], S1 = [10]  -> only stream 0 is named: [1,2]       (stream 1 is never taken)
// A pattern entry that names a stream that does not exist, and an empty pattern, are flagged and give no output.
D8_EXTRA_TEST(Sq6NodesWeaveByPattern) {
  Chk(InPalette("Weave", "Sets", "List"), "Weave is in the palette under Sets > List");
  auto weave = [](const std::vector<double>& pattern, const std::vector<double>& s0, const std::vector<double>& s1,
                  const std::vector<double>* s2) {
    std::unique_ptr<Rig> r(new Rig("Weave"));
    r->FeedNums(0, pattern);
    r->FeedNums(1, s0);
    r->FeedNums(2, s1);
    if (s2) r->FeedNums(3, *s2);
    return r;
  };
  {
    auto r = weave({0, 0, 1}, {1, 2, 3, 4}, {10, 20}, nullptr);
    BothWays(*r, "Weave [0,0,1]", [&](Rig& x, const std::string& w) {
      Chk(SameNums(x.Numbers(0), {1, 2, 10, 3, 4, 20}, 0.0), w + ": " + Join(x.Numbers(0)));
    });
  }
  {
    auto r = weave({0, 1}, {1, 2, 3}, {10}, nullptr);
    r->Solve();
    Chk(SameNums(r->Numbers(0), {1, 10, 2, 3}, 0.0), "pattern [0,1] with a short stream 1: " + Join(r->Numbers(0)));
  }
  {
    auto r = weave({1, 0}, {1, 2}, {10, 20}, nullptr);
    r->Solve();
    Chk(SameNums(r->Numbers(0), {10, 1, 20, 2}, 0.0), "pattern [1,0] starts with stream 1: " + Join(r->Numbers(0)));
  }
  {
    const std::vector<double> s2 = {100};
    auto r = weave({0, 1, 2}, {1, 2}, {10, 20}, &s2);
    r->Solve();
    Chk(SameNums(r->Numbers(0), {1, 10, 100, 2, 20}, 0.0), "three streams: " + Join(r->Numbers(0)));
  }
  {
    auto r = weave({0}, {1, 2}, {10}, nullptr);
    r->Solve();
    Chk(SameNums(r->Numbers(0), {1, 2}, 0.0), "a stream the pattern never names is left out: " + Join(r->Numbers(0)));
  }
  {
    auto r = weave({0, 3}, {1, 2}, {10}, nullptr);
    r->Solve();
    Chk(!r->node->error.empty() && r->Out(0).ItemCount() == 0, "a pattern entry naming stream 3 is flagged and gives no output");
    auto neg = weave({0, -1}, {1, 2}, {10}, nullptr);
    neg->Solve();
    Chk(!neg->node->error.empty() && neg->Out(0).ItemCount() == 0, "a pattern entry naming stream -1 is flagged and gives no output");
    // H7 hardening. A fractional pattern entry is read as the nearest stream number: 0.6 -> stream 1 gives [10] (a truncation to 0 would give [1]).
    auto fr = weave({0.6}, {1}, {10}, nullptr);
    fr->Solve();
    Chk(SameNums(fr->Numbers(0), {10}, 0.0), "pattern entry 0.6 is rounded to stream 1: " + Join(fr->Numbers(0)));
    Rig empty("Weave");
    empty.FeedNums(1, {1, 2});
    empty.Solve();
    Chk(!empty.node->error.empty() && empty.Out(0).ItemCount() == 0, "an empty pattern is flagged and gives no output");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-SETS-0032 Repeat Data (Sets > Sequence): Repeat data to length.
// Oracle: result[i] = data[i mod |data|] for i < Length. Data [a, b, c], Length 7 -> a b c a b c a. Length 2 -> a b (a cut, not a copy
// of the whole list). Length 0 -> empty. Numbers [1.5, 2.5], Length 5 -> 1.5 2.5 1.5 2.5 1.5.
// A negative length and empty data with a positive length cannot be answered: flagged, no output.
D8_EXTRA_TEST(Sq6NodesRepeatDataToLength) {
  Chk(InPalette("Repeat Data", "Sets", "Sequence"), "Repeat Data is in the palette under Sets > Sequence");
  {
    Rig r("Repeat Data");
    r.FeedList(0, {T("a"), T("b"), T("c")});
    r.Set(1, I(7));
    BothWays(r, "Repeat Data length 7", [&](Rig& x, const std::string& w) {
      Chk(SameStrs(Strs(x, 0), {"a", "b", "c", "a", "b", "c", "a"}), w + ": " + Show(Strs(x, 0)));
    });
  }
  {
    Rig r("Repeat Data");
    r.FeedList(0, {T("a"), T("b"), T("c")});
    r.Set(1, I(2));
    r.Solve();
    Chk(SameStrs(Strs(r, 0), {"a", "b"}), "length 2 keeps the first two items");
    r.Set(1, I(0));
    r.Solve();
    Chk(r.Out(0).ItemCount() == 0 && r.node->error.empty(), "length 0 gives an empty list without an error");
  }
  {
    Rig r("Repeat Data");
    r.FeedNums(0, {1.5, 2.5});
    r.Set(1, I(5));
    r.Solve();
    Chk(SameNums(r.Numbers(0), {1.5, 2.5, 1.5, 2.5, 1.5}, 0.0), "numbers repeat the same way");
  }
  {
    Rig r("Repeat Data");
    r.FeedNums(0, {1, 2});
    r.Set(1, I(-3));
    r.Solve();
    Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0, "a negative length is flagged and gives no output");
    Rig e("Repeat Data");
    e.Set(1, I(3));
    e.Solve();
    Chk(!e.node->error.empty() && e.Out(0).ItemCount() == 0, "empty data with a positive length is flagged and gives no output");
    // H7 hardening. Empty data with length 0 is an empty list without an error; a length above the 1000000 limit is flagged.
    Rig z("Repeat Data");
    z.Set(1, I(0));
    z.Solve();
    Chk(z.node->error.empty() && z.Out(0).ItemCount() == 0, "empty data with length 0 gives an empty list and no error");
    Rig big("Repeat Data");
    big.FeedNums(0, {1});
    big.Set(1, I(1000001));
    big.Solve();
    Chk(!big.node->error.empty() && big.Out(0).ItemCount() == 0, "a length of 1000001 is over the limit: flagged, no output");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-SETS-0036 Set Intersection (Sets > Sets): Items in both.
// Oracle: x is in the result exactly when x is in A and in B; each such value once, in the order of first appearance in A.
//  A = [1, 2, 2, 3, 5, "x"], B = [2, 5, 7, 2, "x"]  ->  [2, 5, "x"]      (the duplicate 2 of A is listed once; 3 is not in B; 7 is not in A)
//  A = [5, 3, 5], B = [3, 5]  ->  [5, 3]                                  (A's order, not B's)
//  A = [(0,0,0), (1,1,1)], B = [(1,1,1)]  ->  [(1,1,1)]                  (points by coordinates)
//  disjoint sets -> empty; the number 2 and the text "2" are different items.
D8_EXTRA_TEST(Sq6NodesSetIntersectionBothOnly) {
  Chk(InPalette("Set Intersection", "Sets", "Sets"), "Set Intersection is in the palette under Sets > Sets");
  {
    Rig r("Set Intersection");
    r.FeedList(0, {N(1), N(2), N(2), N(3), N(5), T("x")});
    r.FeedList(1, {N(2), N(5), N(7), N(2), T("x")});
    BothWays(r, "Set Intersection", [&](Rig& x, const std::string& w) {
      Chk(SameStrs(Strs(x, 0), {"2", "5", "x"}), w + ": " + Show(Strs(x, 0)));
    });
  }
  {
    Rig r("Set Intersection");
    r.FeedNums(0, {5, 3, 5});
    r.FeedNums(1, {3, 5});
    r.Solve();
    Chk(SameNums(r.Numbers(0), {5, 3}, 0.0), "the order of Set A decides: " + Join(r.Numbers(0)));
  }
  {
    Rig r("Set Intersection");
    r.FeedList(0, {P(0, 0, 0), P(1, 1, 1)});
    r.FeedList(1, {P(1, 1, 1)});
    r.Solve();
    Chk(r.Items(0).size() == 1 && PointIs(r.Items(0)[0], 1, 1, 1), "points are compared by coordinates");
  }
  {
    // H7 hardening. Points that differ in exactly ONE coordinate are different points; equal points match.
    const Value a = P(1, 2, 3);
    const Value off[] = {P(0, 2, 3), P(1, 0, 3), P(1, 2, 0)};
    for (const Value& o : off) {
      Rig r("Set Intersection");
      r.FeedList(0, {a});
      r.FeedList(1, {o});
      r.Solve();
      Chk(r.Out(0).ItemCount() == 0, "points that differ in one coordinate are not the same point");
    }
    Rig same("Set Intersection");
    same.FeedList(0, {a});
    same.FeedList(1, {off[0], off[1], off[2], P(1, 2, 3)});
    same.Solve();
    Chk(same.Items(0).size() == 1 && PointIs(same.Items(0)[0], 1, 2, 3), "the equal point among three near misses is found");
    // numbers compare by value exactly: 1 and 1.0000001 are different numbers
    Rig num("Set Intersection");
    num.FeedNums(0, {1, 1.0000001});
    num.FeedNums(1, {1.0000001});
    num.Solve();
    Chk(SameNums(num.Numbers(0), {1.0000001}, 0.0), "1 and 1.0000001 are different numbers: " + Join(num.Numbers(0)));
    // text compares by content: "ab" and "cd" have the same length, "cd" is the only common item
    Rig txt("Set Intersection");
    txt.FeedList(0, {T("ab"), T("cd")});
    txt.FeedList(1, {T("cd"), T("ac")});
    txt.Solve();
    Chk(SameStrs(Strs(txt, 0), {"cd"}), "texts of equal length are compared by content: " + Show(Strs(txt, 0)));
  }
  {
    Rig r("Set Intersection");
    r.FeedNums(0, {1, 2, 3});
    r.FeedNums(1, {4, 5, 6});
    r.Solve();
    Chk(r.Out(0).ItemCount() == 0, "disjoint sets have an empty intersection");
    Rig q("Set Intersection");
    q.FeedList(0, {N(2)});
    q.FeedList(1, {T("2")});
    q.Solve();
    Chk(q.Out(0).ItemCount() == 0, "the number 2 and the text \"2\" are different items");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-SETS-0039 Delete Duplicate Points (Sets > Sets): Cull points within tolerance.
// Oracle: scan the points in order; a point within the tolerance (distance <= tol) of a point already kept is dropped, the first of
// the cluster is kept. Points a (0,0,0), b (0.0005,0,0), c (1,0,0), d (1,0.0009,0), e (5,5,5), tolerance 0.001:
//   b is 0.0005 from a, d is 0.0009 from c -> kept a, c, e; Index [0,0,1,1,2]; Valence [2,2,1].
// With tolerance 0.0001 nothing merges: 5 points kept, Index [0..4], Valence all 1 (negative control).
// Boundary: (0,0,0) and (3,4,0) are exactly 5 apart; tolerance 5 merges them, tolerance 4.999 does not.
// Not transitive: p (0,0,0), q (0.0008,0,0), r (0.0016,0,0), tol 0.001: q merges into p; r is 0.0016 from p, so it is kept: Index [0,0,1].
// Across a grid-cell edge: (0.00099,0,0) and (0.00179,0,0) are 0.0008 apart and merge. Tolerance 0 merges only identical points.
D8_EXTRA_TEST(Sq6NodesDeleteDuplicatePointsWithinTolerance) {
  Chk(InPalette("Delete Duplicate Points", "Sets", "Sets"), "Delete Duplicate Points is in the palette under Sets > Sets");
  const std::vector<Value> pts = {P(0, 0, 0), P(0.0005, 0, 0), P(1, 0, 0), P(1, 0.0009, 0), P(5, 5, 5)};
  {
    Rig r("Delete Duplicate Points");
    r.FeedList(0, pts);
    r.Set(1, N(0.001));
    BothWays(r, "Delete Duplicate Points tol 0.001", [&](Rig& x, const std::string& w) {
      const std::vector<Value> kept = x.Items(0);
      Chk(kept.size() == 3 && PointIs(kept[0], 0, 0, 0) && PointIs(kept[1], 1, 0, 0) && PointIs(kept[2], 5, 5, 5), w + ": kept points are a, c, e");
      Chk(SameNums(x.Numbers(1), {0, 0, 1, 1, 2}, 0.0), w + ": index " + Join(x.Numbers(1)));
      Chk(SameNums(x.Numbers(2), {2, 2, 1}, 0.0), w + ": valence " + Join(x.Numbers(2)));
    });
  }
  {
    Rig r("Delete Duplicate Points");
    r.FeedList(0, pts);
    r.Set(1, N(0.0001));
    r.Solve();
    Chk(r.Items(0).size() == 5 && SameNums(r.Numbers(1), {0, 1, 2, 3, 4}, 0.0) && SameNums(r.Numbers(2), {1, 1, 1, 1, 1}, 0.0),
        "tolerance 0.0001 merges nothing");
  }
  {
    Rig r("Delete Duplicate Points");
    r.FeedList(0, {P(0, 0, 0), P(3, 4, 0)});
    r.Set(1, N(5));
    r.Solve();
    Chk(r.Items(0).size() == 1 && SameNums(r.Numbers(2), {2}, 0.0), "points exactly 5 apart merge at tolerance 5");
    r.Set(1, N(4.999));
    r.Solve();
    Chk(r.Items(0).size() == 2, "points exactly 5 apart stay apart at tolerance 4.999");
  }
  {
    Rig r("Delete Duplicate Points");
    r.FeedList(0, {P(0, 0, 0), P(0.0008, 0, 0), P(0.0016, 0, 0)});
    r.Set(1, N(0.001));
    r.Solve();
    Chk(SameNums(r.Numbers(1), {0, 0, 1}, 0.0) && r.Items(0).size() == 2, "a point is compared with the kept points only (not transitive): Index [0,0,1]");
  }
  {
    Rig r("Delete Duplicate Points");
    r.FeedList(0, {P(0.00099, 0, 0), P(0.00179, 0, 0)});
    r.Set(1, N(0.001));
    r.Solve();
    Chk(r.Items(0).size() == 1, "points on either side of a cell edge, 0.0008 apart, still merge");
  }
  {
    // H7 hardening. A pair 0.0008 apart across a grid-cell edge merges in EVERY axis and in BOTH list orders (tolerance 0.001):
    // the low point first and the high point first, along x, y and z.
    const double lo = 0.00099, hi = 0.00179;
    for (int axis = 0; axis < 3; ++axis)
      for (int order = 0; order < 2; ++order) {
        Point3d a(0, 0, 0), b(0, 0, 0);
        (axis == 0 ? a.x : axis == 1 ? a.y : a.z) = order == 0 ? lo : hi;
        (axis == 0 ? b.x : axis == 1 ? b.y : b.z) = order == 0 ? hi : lo;
        Rig r("Delete Duplicate Points");
        r.FeedList(0, {Value::Point(a), Value::Point(b)});
        r.Set(1, N(0.001));
        r.Solve();
        Chk(r.Items(0).size() == 1 && SameNums(r.Numbers(1), {0, 0}, 0.0) && SameNums(r.Numbers(2), {2}, 0.0),
            "a pair 0.0008 apart across a cell edge merges (axis " + std::to_string(axis) + ", order " + std::to_string(order) + ")");
      }
    // Default Tolerance is 0.001: points 0.0005 apart merge, points 0.002 apart do not.
    Rig d("Delete Duplicate Points");
    d.FeedList(0, {P(0, 0, 0), P(0.0005, 0, 0), P(0.0025, 0, 0)});
    d.Solve();
    Chk(SameNums(d.Numbers(1), {0, 0, 1}, 0.0), "with no tolerance typed the default 0.001 merges 0.0005 and keeps 0.002 apart: " + Join(d.Numbers(1)));
  }
  {
    Rig r("Delete Duplicate Points");
    r.FeedList(0, {P(1, 2, 3), P(1, 2, 3), P(1, 2, 3.0000001)});
    r.Set(1, N(0));
    r.Solve();
    Chk(SameNums(r.Numbers(1), {0, 0, 1}, 0.0), "tolerance 0 merges identical points only");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-SETS-0040 Concatenate (Sets > Text): Concatenate strings with {0} placeholders.
// Oracle: .NET-style composite format, worked by hand. "x={0}, y={1}" with A = 3, B = 4.5 -> "x=3, y=4.5".
//  "{1}{0}{1}" with A = "ab", B = "cd" -> "cdabcd".  "{{0}} is {0}" with A = 7 -> "{0} is 7" (doubled braces are literal).
//  "n={0}" with A = [1, 2] -> "n=1", "n=2" (one result per item).  "{0}+{1}+{2}" with 1, 2, 3 -> "1+2+3".
//  A = 0.1 + 0.2 prints as "0.3" (15 significant digits), 1/3 as "0.333333333333333".
// A placeholder with no input behind it ({3}, or {0} with A unwired), a malformed placeholder ({x}) and a lone "}" are flagged: no output.
D8_EXTRA_TEST(Sq6NodesConcatenatePlaceholders) {
  Chk(InPalette("Concatenate", "Sets", "Text"), "Concatenate is in the palette under Sets > Text");
  {
    Rig r("Concatenate");
    r.Set(0, T("x={0}, y={1}"));
    r.Set(1, N(3));
    r.Set(2, N(4.5));
    BothWays(r, "Concatenate x,y", [&](Rig& x, const std::string& w) { Chk(SameStrs(Strs(x, 0), {"x=3, y=4.5"}), w + ": " + Show(Strs(x, 0))); });
  }
  {
    Rig r("Concatenate");
    r.Set(0, T("{1}{0}{1}"));
    r.Set(1, T("ab"));
    r.Set(2, T("cd"));
    r.Solve();
    Chk(SameStrs(Strs(r, 0), {"cdabcd"}), "placeholders can repeat and come in any order");
  }
  {
    Rig r("Concatenate");
    r.Set(0, T("{{0}} is {0}"));
    r.Set(1, N(7));
    r.Solve();
    Chk(SameStrs(Strs(r, 0), {"{0} is 7"}), "doubled braces are literal braces");
  }
  {
    Rig r("Concatenate");
    r.Set(0, T("n={0}"));
    r.FeedNums(1, {1, 2});
    r.Solve();
    Chk(SameStrs(Strs(r, 0), {"n=1", "n=2"}), "a list of items gives one text per item");
  }
  {
    Rig r("Concatenate");
    r.Set(0, T("{0}+{1}+{2}"));
    r.Set(1, N(1));
    r.Set(2, N(2));
    r.Set(3, N(3));
    r.Solve();
    Chk(SameStrs(Strs(r, 0), {"1+2+3"}), "all three inputs can be used");
    Rig n("Concatenate");
    n.Set(0, T("{0}|{1}"));
    n.Set(1, N(0.1 + 0.2));
    n.Set(2, N(1.0 / 3.0));
    n.Solve();
    Chk(SameStrs(Strs(n, 0), {"0.3|0.333333333333333"}), "numbers print with 15 significant digits: " + Show(Strs(n, 0)));
  }
  {
    // H7 hardening. Default Format is "{0}": with only A = 5 typed the result is "5".
    Rig d("Concatenate");
    d.Set(1, N(5));
    d.Solve();
    Chk(SameStrs(Strs(d, 0), {"5"}), "the default format {0} gives the text of input A: " + Show(Strs(d, 0)));
  }
  const char* bad[] = {"{3}", "{0}{x}", "}", "{0", "{}", "{ 0}", "{-1}", "{0,5}", "ab{"};
  for (const char* fmt : bad) {
    Rig r("Concatenate");
    r.Set(0, T(fmt));
    r.Set(1, N(1));
    r.Solve();
    Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0, std::string("the format \"") + fmt + "\" is flagged and gives no output");
  }
  Rig missing("Concatenate");
  missing.Set(0, T("{0}"));
  missing.Solve();
  Chk(!missing.node->error.empty() && missing.Out(0).ItemCount() == 0, "{0} with input A unwired is flagged and gives no output");
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-SETS-0042 Text Case (Sets > Text): Upper/lower/title case.
// Oracle (ASCII letters only, hand-worked):
//  "hello WORLD"       upper "HELLO WORLD"      lower "hello world"      title "Hello World"
//  "o'neil-smith 2nd"  upper "O'NEIL-SMITH 2ND" lower "o'neil-smith 2nd" title "O'neil-Smith 2nd"   (a letter after an apostrophe or digit is not a word start)
//  "naive cafe\xC3\xA9" : bytes of non-ASCII characters are kept untouched; "" -> "" in all three.
D8_EXTRA_TEST(Sq6NodesTextCaseUpperLowerTitle) {
  Chk(InPalette("Text Case", "Sets", "Text"), "Text Case is in the palette under Sets > Text");
  struct Row { const char* in; const char* up; const char* lo; const char* ti; };
  const Row rows[] = {
      {"hello WORLD", "HELLO WORLD", "hello world", "Hello World"},
      {"o'neil-smith 2nd", "O'NEIL-SMITH 2ND", "o'neil-smith 2nd", "O'neil-Smith 2nd"},
      {"naive caf\xC3\xA9 BAR", "NAIVE CAF\xC3\xA9 BAR", "naive caf\xC3\xA9 bar", "Naive Caf\xC3\xA9 Bar"},
      {"", "", "", ""},
      {"MiXeD123abc", "MIXED123ABC", "mixed123abc", "Mixed123abc"},
      // H7 hardening. The ASCII letter range ends exactly at a/z and A/Z; the neighbours @ [ ` { are not letters and stay as they are.
      // Title: a, z, A, Z in one word give A z a z; after the space z starts a word (Z) and the Z after it is lower (z).
      {"azAZ@[`{ zZ", "AZAZ@[`{ ZZ", "azaz@[`{ zz", "Azaz@[`{ Zz"},
      // Word starts after a tab, a line feed and an underscore; a letter after a non-ASCII byte also starts a word (only A-Z a-z are letters).
      {"ab\tcd\nef_gh", "AB\tCD\nEF_GH", "ab\tcd\nef_gh", "Ab\tCd\nEf_Gh"},
      {"\xC3\xA9tude \xC3\x89" "COLE", "\xC3\xA9TUDE \xC3\x89" "COLE", "\xC3\xA9tude \xC3\x89" "cole", "\xC3\xA9Tude \xC3\x89" "Cole"},
  };
  for (const Row& row : rows) {
    Rig r("Text Case");
    r.Set(0, T(row.in));
    BothWays(r, std::string("Text Case \"") + row.in + "\"", [&](Rig& x, const std::string& w) {
      Chk(Strs(x, 0) == std::vector<std::string>{row.up} && Strs(x, 1) == std::vector<std::string>{row.lo} && Strs(x, 2) == std::vector<std::string>{row.ti},
          w + ": upper, lower and title as worked by hand (got " + Show(Strs(x, 0)) + Show(Strs(x, 1)) + Show(Strs(x, 2)) + ")");
    });
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-SETS-0069 Flip Matrix (Sets > Tree): Transpose a tree of equal-length branches.
// Oracle: the transpose M^T of the matrix whose rows are the branches: out[j][i] = in[i][j], new branch {j} holds the items i = 0..m-1.
//  rows {0}=[1,2,3,4], {1}=[5,6,7,8], {2}=[9,10,11,12]  ->  {0}=[1,5,9], {1}=[2,6,10], {2}=[3,7,11], {3}=[4,8,12].
//  2 x 3: {0;0}=[a,b,c], {0;1}=[d,e,f]  ->  {0}=[a,d], {1}=[b,e], {2}=[c,f].
//  Flipping twice gives the original matrix back. Branches of different length are flagged and give no output.
D8_EXTRA_TEST(Sq6NodesFlipMatrixTransposes) {
  Chk(InPalette("Flip Matrix", "Sets", "Tree"), "Flip Matrix is in the palette under Sets > Tree");
  Tree m;
  for (int row = 0; row < 3; ++row)
    for (int col = 0; col < 4; ++col) m.Add(N(1 + row * 4 + col), {row});
  {
    Rig r("Flip Matrix");
    r.Feed(0, m);
    BothWays(r, "Flip Matrix 3x4", [&](Rig& x, const std::string& w) {
      Chk(Dump(x.Out(0)) == "{0}[1,5,9];{1}[2,6,10];{2}[3,7,11];{3}[4,8,12]", w + ": transposed tree " + Dump(x.Out(0)));
    });
    // flip the result again with a second component wired behind the first
    Node* second = r.g.Add("Flip Matrix", 220, 0);
    r.g.Connect(r.node->id, 0, second->id, 0);
    r.Solve();
    Chk(Dump(second->outputs[0].data) == Dump(m), "flipping twice returns the original matrix: " + Dump(second->outputs[0].data));
  }
  {
    Tree t;
    t.Add(T("a"), {0, 0}); t.Add(T("b"), {0, 0}); t.Add(T("c"), {0, 0});
    t.Add(T("d"), {0, 1}); t.Add(T("e"), {0, 1}); t.Add(T("f"), {0, 1});
    Rig r("Flip Matrix");
    r.Feed(0, t);
    r.Solve();
    Chk(Dump(r.Out(0)) == "{0}[a,d];{1}[b,e];{2}[c,f]", "2x3 matrix with nested paths: " + Dump(r.Out(0)));
  }
  {
    // H7 hardening. A LATER branch that is longer than the first is flagged too ({0}=[1,2], {1}=[3,4,5]); a single branch [7,8,9]
    // flips to three branches of one item ({0}=[7], {1}=[8], {2}=[9]); three one-item branches flip to ONE branch {0}=[4,5,6].
    Tree longer;
    longer.Add(N(1), {0}); longer.Add(N(2), {0});
    longer.Add(N(3), {1}); longer.Add(N(4), {1}); longer.Add(N(5), {1});
    Rig lr("Flip Matrix");
    lr.Feed(0, longer);
    lr.Solve();
    Chk(!lr.node->error.empty() && lr.Out(0).ItemCount() == 0, "a later branch that is longer than the first is flagged and gives no output");
    Tree row;
    row.Add(N(7), {0}); row.Add(N(8), {0}); row.Add(N(9), {0});
    Rig rr("Flip Matrix");
    rr.Feed(0, row);
    rr.Solve();
    Chk(Dump(rr.Out(0)) == "{0}[7];{1}[8];{2}[9]", "a single branch flips to one item per branch: " + Dump(rr.Out(0)));
    Tree col;
    col.Add(N(4), {0}); col.Add(N(5), {1}); col.Add(N(6), {2});
    Rig cr("Flip Matrix");
    cr.Feed(0, col);
    cr.Solve();
    Chk(Dump(cr.Out(0)) == "{0}[4,5,6]", "three one-item branches flip to one branch: " + Dump(cr.Out(0)));
  }
  {
    Tree t;
    t.Add(N(1), {0}); t.Add(N(2), {0});
    t.Add(N(3), {1});
    Rig r("Flip Matrix");
    r.Feed(0, t);
    r.Solve();
    Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0, "branches of different length are flagged and give no output");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-SETS-0061 Shift Paths (Sets > Tree): Shift path indices.
// Oracle: every index of every path is increased by Offset, items stay with their branch. Offset 2:
//  {0}=[a], {0;1}=[b,c], {2;0;5}=[d]  ->  {2}=[a], {2;3}=[b,c], {4;2;7}=[d].   Offset 0: identical tree.   Offset -1 on {1;2}: {0;1}.
// A shift that would make an index negative (Offset -1 on {0}) cannot be a path: flagged, no output.
D8_EXTRA_TEST(Sq6NodesShiftPathsAddsOffset) {
  Chk(InPalette("Shift Paths", "Sets", "Tree"), "Shift Paths is in the palette under Sets > Tree");
  Tree t;
  t.Add(T("a"), {0});
  t.Add(T("b"), {0, 1}); t.Add(T("c"), {0, 1});
  t.Add(T("d"), {2, 0, 5});
  {
    Rig r("Shift Paths");
    r.Feed(0, t);
    r.Set(1, I(2));
    BothWays(r, "Shift Paths +2", [&](Rig& x, const std::string& w) {
      Chk(Dump(x.Out(0)) == "{2}[a];{2;3}[b,c];{4;2;7}[d]", w + ": " + Dump(x.Out(0)));
    });
    r.Set(1, I(0));
    r.Solve();
    Chk(Dump(r.Out(0)) == Dump(t), "Offset 0 leaves the tree as it was");
    // H7 hardening. The default Offset is 0: with no offset typed the tree comes out as it went in.
    Rig dflt("Shift Paths");
    dflt.Feed(0, t);
    dflt.Solve();
    Chk(Dump(dflt.Out(0)) == Dump(t), "with no Offset typed the tree is unchanged (default Offset 0)");
  }
  {
    Tree u;
    u.Add(N(9), {1, 2});
    Rig r("Shift Paths");
    r.Feed(0, u);
    r.Set(1, I(-1));
    r.Solve();
    Chk(Dump(r.Out(0)) == "{0;1}[9]", "Offset -1 moves {1;2} to {0;1}");
    Tree v;
    v.Add(N(9), {0});
    Rig bad("Shift Paths");
    bad.Feed(0, v);
    bad.Set(1, I(-1));
    bad.Solve();
    Chk(!bad.node->error.empty() && bad.Out(0).ItemCount() == 0, "a shift below index 0 is flagged and gives no output");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-PARAMS-0038 Text (Params > Primitive): Text string parameter.
// Oracle: identity. The text typed into the parameter comes out unchanged, and after Save and Open it is still the same text, byte
// for byte: quotes, backslash, tab, carriage return, line feed, a control character and UTF-8 text included. The saved file must be
// valid JSON text: RFC 8259 section 7 requires every character below U+0020 inside a string to be escaped, so the saved text holds
// no raw byte below 0x20. A different typed text must give a different output (negative control).
D8_EXTRA_TEST(Sq6NodesTextParameterKeepsText) {
  Chk(InPalette("Text", "Params", "Primitive"), "Text is in the palette under Params > Primitive");
  const std::string tricky = std::string("He said \"hi\" \\ and left;\ttab\r\ncr-lf\nline \x01 ctrl; caf\xC3\xA9 \xE2\x82\xAC {x}");
  Rig r("Text");
  r.Set(0, T(tricky));
  std::string json;
  BothWays(r, "Text parameter", [&](Rig& x, const std::string& w) {
    Chk(x.Items(0).size() == 1 && x.Items(0)[0].kind == Kind::Text && x.Items(0)[0].text == tricky, w + ": the output is the typed text, byte for byte");
  });
  r.Reload(&json);
  bool raw_control = false;
  for (unsigned char ch : json) if (ch < 0x20) raw_control = true;
  Chk(!json.empty() && !raw_control, "the saved .dflow text holds no unescaped control character (RFC 8259 section 7)");
  {
    // H7 hardening. More awkward text, byte for byte through solve, save and reload: leading and trailing spaces (not trimmed), the control
    // characters U+0002 U+0008 (backspace) U+000B U+000C (form feed) U+001F and DEL, a 4-byte UTF-8 emoji (U+1F600), Hebrew and Arabic
    // right-to-left runs, and an embedded NUL byte.
    const std::string awkward = std::string("  padded \x02\x08\x0b\x0c\x1f\x7f \xF0\x9F\x98\x80 \xD7\xA9\xD7\x9C\xD7\x95\xD7\x9D \xD8\xB3\xD9\x84\xD8\xA7\xD9\x85 nul") +
                                std::string(1, '\0') + "end  ";
    Rig a("Text");
    a.Set(0, T(awkward));
    std::string ajson;
    BothWays(a, "Text parameter, awkward characters", [&](Rig& x, const std::string& w) {
      Chk(x.Items(0).size() == 1 && x.Items(0)[0].kind == Kind::Text && x.Items(0)[0].text == awkward, w + ": the output is the typed text, byte for byte");
    });
    a.Reload(&ajson);
    bool raw = false;
    for (unsigned char ch : ajson) if (ch < 0x20) raw = true;
    Chk(!ajson.empty() && !raw, "the saved .dflow text of the awkward text holds no unescaped control character");
    const std::string spaces = "   ";
    Rig sp("Text");
    sp.Set(0, T(spaces));
    BothWays(sp, "Text parameter, only spaces", [&](Rig& x, const std::string& w) {
      Chk(x.Items(0).size() == 1 && x.Items(0)[0].text == spaces, w + ": a text of three spaces is not trimmed");
    });
    // a wired list with awkward items goes through save and reload item by item
    Rig wl("Text");
    wl.FeedList(0, {T("tab\there"), T(" lead"), T("trail "), T("q\"b\\s")});
    BothWays(wl, "Text parameter, wired list", [&](Rig& x, const std::string& w) {
      Chk(SameStrs(Strs(x, 0), {"tab\there", " lead", "trail ", "q\"b\\s"}), w + ": the wired texts pass through unchanged");
    });
  }
  Rig other("Text");
  other.Set(0, T("another"));
  other.Solve();
  Chk(other.Items(0).size() == 1 && other.Items(0)[0].text == "another" && other.Items(0)[0].text != tricky, "a different text gives a different output");
  Rig wired("Text");
  wired.FeedList(0, {T("one"), T("two")});
  wired.Solve();
  Chk(SameStrs(Strs(wired, 0), {"one", "two"}), "a wired list of texts passes through item by item");
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
