// Squad "flow", wave 27, comparison and logic components: Smaller Than, Similarity, Vector Compare, Boolean Math, Boolean and Vector (constants).
// Each test builds a real Flow graph around the component, solves it headlessly, saves it to .dflow text, reloads and solves again. Every expected value is a truth table,
// a hand-worked difference on exact binary values or a chord length worked out in the comment next to it; nothing is read back from the component under test.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;

std::string F(double x) { char b[48]; std::snprintf(b, sizeof b, "%.10g", x); return b; }
bool Truth(const Value& v) { return v.kind == Kind::Boolean && v.num != 0; }
bool IsBoolean(const Value& v, bool want) { return v.kind == Kind::Boolean && (v.num != 0) == want; }
const double kNaN = std::nan("");
const double kInf = 1.0 / 0.0 * 1.0;

// ---------------------------------------------------------------------------------------------------------------------
// Smaller Than. Clauses: (1) ports A, B, Tolerance (default 0) in; Smaller and Smaller Or Equal (booleans) out; in Maths > Operators; (2) Smaller is B - A > Tolerance (strict), Smaller Or Equal is B - A >= -Tolerance (inclusive).
// Hand-worked on exact binary values, (A, B, tol -> smaller, or-equal): tolerance 0: (2,3) true true; (2,2) false true; (3,2) false false. Tolerance 0.5 (B - A on the boundary +0.5 is not above it, -0.5 is still inside): (2,2.5) false true;
// (2,2.75) true true; (2,1.5) false true; (2,1.25) false false; tolerance 10: (5,0) gives B - A = -5, inside: false true; (2,7) gives 5, not above 10: false true; negatives (-4,-3,0.5) gives 1: true true and (-3,-4,0.5) gives -1: false false;
// (3) the defaults are A = B = 0 and Tolerance 0 (a slightly larger B is smaller, a slightly smaller B is not even smaller-or-equal); (4) a negative tolerance and a NaN or infinite number are flagged with no output; text on any port is flagged; (5) the same after .dflow save and load.
D8_EXTRA_TEST(Sq27FlowSmallerThanWithTolerance) {
  Chk(InPalette("Smaller Than", "Maths", "Operators"), "Smaller Than is in the palette under Maths > Operators");
  Chk(Palette("Smaller Than") && PortSignature(Palette("Smaller Than")->inputs) == "A:Number:item, B:Number:item, Tolerance:Number:item" &&
          PortSignature(Palette("Smaller Than")->outputs) == "Smaller:Boolean:item, Smaller Or Equal:Boolean:item",
      "Smaller Than: ports in order");
  struct Case { double a, b, t; bool smaller, orequal; };
  const Case cases[] = {{2, 3, 0, true, true},       {2, 2, 0, false, true},     {3, 2, 0, false, false},     {2, 2.5, 0.5, false, true},  {2, 2.75, 0.5, true, true},
                        {2, 1.5, 0.5, false, true},  {2, 1.25, 0.5, false, false}, {5, 0, 10, false, true},   {2, 7, 10, false, true},     {-4, -3, 0.5, true, true},
                        {-3, -4, 0.5, false, false}};
  for (const Case& cs : cases) {
    Rig r("Smaller Than");
    r.FeedNums(0, {cs.a});
    r.FeedNums(1, {cs.b});
    r.FeedNums(2, {cs.t});
    BothWays(r, "Smaller Than " + F(cs.a) + " vs " + F(cs.b) + " tol " + F(cs.t), [&](Rig& x, const std::string& what) {
      Chk(x.node->error.empty() && IsBoolean(x.Item(0), cs.smaller) && IsBoolean(x.Item(1), cs.orequal),
          what + ": smaller " + (cs.smaller ? "true" : "false") + ", smaller or equal " + (cs.orequal ? "true" : "false"));
    });
  }
  {
    Rig d0("Smaller Than");
    d0.Solve();
    Chk(d0.node->error.empty() && IsBoolean(d0.Item(0), false) && IsBoolean(d0.Item(1), true), "Smaller Than: the defaults A = B = 0 give smaller false, smaller or equal true");
    Rig d("Smaller Than");
    d.Set(0, N(1.9999999));
    d.Set(1, N(2));
    d.Solve();
    Chk(d.node->error.empty() && IsBoolean(d.Item(0), true) && IsBoolean(d.Item(1), true), "Smaller Than: the default Tolerance is 0 (1.9999999 is smaller than 2)");
    Rig e("Smaller Than");
    e.Set(0, N(2.0000001));
    e.Set(1, N(2));
    e.Solve();
    Chk(IsBoolean(e.Item(0), false) && IsBoolean(e.Item(1), false), "Smaller Than: the default Tolerance is 0 (2.0000001 is neither smaller nor equal to 2)");
  }
  {
    const double bad[][3] = {{1, 2, -0.5}, {kNaN, 1, 0}, {1, kInf, 0}, {1, 2, kNaN}, {-kInf, 2, 0}, {1, 2, kInf}};
    for (const auto& b : bad) {
      Rig r("Smaller Than");
      r.FeedNums(0, {b[0]}); r.FeedNums(1, {b[1]}); r.FeedNums(2, {b[2]});
      r.Solve();
      Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0 && r.Out(1).ItemCount() == 0, "Smaller Than refuses a negative tolerance and non-finite inputs: " + F(b[0]) + ", " + F(b[1]) + ", " + F(b[2]));
    }
    for (int port : {0, 1, 2}) {
      Rig r("Smaller Than");
      r.FeedList(port, {T("abc")});
      r.Solve();
      Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0 && r.Out(1).ItemCount() == 0, "Smaller Than refuses text on input " + std::to_string(port));
    }
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Similarity. Clauses: (1) ports A, B (default 0) and Threshold (percent, default 1) in; Similar (boolean) and Difference (number) out; in Maths > Operators; (2) Difference = 100 |A - B| / max(|A|, |B|), 0 when both are 0; Similar is Difference <= Threshold, the boundary included.
// Worked on exact binary values: (4,3) is 100 x 1 / 4 = 25 and so is (3,4), (-4,-3) and (-3,-4); (4,-4) is 100 x 8 / 4 = 200; (8,7) is 12.5; (0,5) and (-5,0) are 100; (0,0) is 0; (100,99) is 1; (200,198) is 1; (200,197) is 1.5; (100,99.5) is 0.5; (100,98) is 2.
// Thresholds on the boundary: 25 gives true for (4,3) and 24.5 false; 12.5 true and 12.25 false for (8,7); threshold 0 is true for (1,1) and (0,0) and false for (1,2); (3) defaults: A = B = 0 (Similar true, Difference 0) and Threshold 1 ((100,99) true on the boundary, (200,197) false, (100,98) false);
// (4) text, NaN and infinite numbers on any port and a negative threshold are flagged with no output; (5) the same after .dflow save and load.
D8_EXTRA_TEST(Sq27FlowSimilarityByPercentage) {
  Chk(InPalette("Similarity", "Maths", "Operators"), "Similarity is in the palette under Maths > Operators");
  Chk(Palette("Similarity") && PortSignature(Palette("Similarity")->inputs) == "A:Number:item, B:Number:item, Threshold:Number:item" && PortSignature(Palette("Similarity")->outputs) == "Similar:Boolean:item, Difference:Number:item",
      "Similarity: ports in order");
  struct Case { double a, b, t, diff; bool similar; };
  const Case cases[] = {{4, 3, 25, 25, true},   {4, 3, 24.5, 25, false}, {3, 4, 25, 25, true},     {3, 4, 24.5, 25, false},  {-4, -3, 25, 25, true}, {-3, -4, 24.5, 25, false}, {4, -4, 199, 200, false}, {4, -4, 200, 200, true},
                        {8, 7, 12.5, 12.5, true}, {8, 7, 12.25, 12.5, false}, {0, 5, 99, 100, false},   {0, 5, 100, 100, true}, {-5, 0, 100, 100, true}, {1, 1, 0, 0, true},         {0, 0, 0, 0, true},       {1, 2, 0, 50, false},
                        {0, 0, 5, 0, true},       {7, 7, 0, 0, true}};
  for (const Case& cs : cases) {
    Rig r("Similarity");
    r.FeedNums(0, {cs.a});
    r.FeedNums(1, {cs.b});
    r.FeedNums(2, {cs.t});
    BothWays(r, "Similarity " + F(cs.a) + " vs " + F(cs.b) + " threshold " + F(cs.t), [&](Rig& x, const std::string& what) {
      Chk(x.node->error.empty() && IsBoolean(x.Item(0), cs.similar) && x.Item(1).kind == Kind::Number && Near(x.Num(1), cs.diff, 1e-12), what + ": difference " + F(cs.diff) + ", similar " + (cs.similar ? "true" : "false") + " (got " + F(x.Num(1)) + ")");
    });
  }
  {
    Rig z("Similarity");
    z.Solve();
    Chk(z.node->error.empty() && IsBoolean(z.Item(0), true) && Near(z.Num(1), 0, 1e-12), "Similarity: the defaults A = B = 0 are similar with difference 0");
    struct Def { double a, b, diff; bool similar; };
    const Def defs[] = {{100, 99, 1, true}, {200, 198, 1, true}, {100, 99.5, 0.5, true}, {200, 197, 1.5, false}, {100, 98, 2, false}};
    for (const Def& dd : defs) {
      Rig r("Similarity");
      r.Set(0, N(dd.a));
      r.Set(1, N(dd.b));
      r.Solve();
      Chk(r.node->error.empty() && IsBoolean(r.Item(0), dd.similar) && Near(r.Num(1), dd.diff, 1e-12), "Similarity: the default Threshold is 1 percent, inclusive: " + F(dd.a) + " vs " + F(dd.b));
    }
  }
  {
    const double bad[][3] = {{1, 2, -1}, {kNaN, 1, 1}, {1, kInf, 1}, {1, 2, kNaN}, {1, 2, kInf}, {-kInf, 2, 1}};
    for (const auto& b : bad) {
      Rig r("Similarity");
      r.FeedNums(0, {b[0]}); r.FeedNums(1, {b[1]}); r.FeedNums(2, {b[2]});
      r.Solve();
      Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0 && r.Out(1).ItemCount() == 0, "Similarity refuses a negative threshold and non-finite inputs: " + F(b[0]) + ", " + F(b[1]) + ", " + F(b[2]));
    }
    for (int port : {0, 1, 2}) {
      Rig r("Similarity");
      r.FeedList(port, {T("abc")});
      r.Solve();
      Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0 && r.Out(1).ItemCount() == 0, "Similarity refuses text on input " + std::to_string(port));
    }
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Vector Compare. Clauses: (1) ports A, B (default 0,0,0) vectors and Tolerance (default 1e-9) in; Equal, Parallel and Anti-Parallel (booleans) out; in Vector > Vector; (2) Equal is |A - B| <= Tolerance (boundary included, length 0 allowed); (3) Parallel is |A/|A| - B/|B|| <= Tolerance and
// Anti-Parallel is |A/|A| + B/|B|| <= Tolerance, so the lengths of the vectors do not matter; (4) a vector of length 0 has no direction: Parallel and Anti-Parallel are both false while Equal still compares lengths.
// Chord lengths between unit vectors are worked by hand: the same direction gives 0, opposite directions 2 (a chord through the centre), perpendicular directions sqrt 2 (1.41421356...). Cases (A, B, tol -> equal parallel anti): (1,0,0)(1,0,0) tol 0: T T F; (1,0,0)(2,0,0) tol 0.5: F T F (|A-B| = 1) and tol 1: T T F;
// (1,0,0)(-5,0,0) tol 0.5: F F T, and with tol 2 Parallel is true on the boundary (the chord is exactly 2) while with tol 1.99 it is false; (0,3,0)(0,3,0) tol 0 Anti-Parallel false and Equal true; (1,0,0)(0,1,0) tol 1.41 F F F and tol 1.42 T T T; (0,0,0)(0,0,0) tol 0: T F F; (0,0,0)(1,0,0) tol 1: T F F;
// (1,2,3)(2,4,6) tol 1e-12: F T F; (1,2,3)(-1,-2,-3) tol 1e-12: F F T; (1,0,0)(1,1e-6,0) tol 1e-9: F F F and tol 1e-5: T T F; (5) defaults: Tolerance 1e-9 ((1,0,0) against (1,1e-10,0): T T F; against (1,1e-8,0): F F F) and A = B = 0 (T F F);
// (6) a vector with NaN or infinite parts, a negative, NaN or infinite tolerance and text are flagged with no output; (7) the same after .dflow save and load.
D8_EXTRA_TEST(Sq27FlowVectorCompareTolerance) {
  Chk(InPalette("Vector Compare", "Vector", "Vector"), "Vector Compare is in the palette under Vector > Vector");
  Chk(Palette("Vector Compare") && PortSignature(Palette("Vector Compare")->inputs) == "A:Vector:item, B:Vector:item, Tolerance:Number:item" &&
          PortSignature(Palette("Vector Compare")->outputs) == "Equal:Boolean:item, Parallel:Boolean:item, Anti-Parallel:Boolean:item",
      "Vector Compare: ports in order");
  struct Case { double a[3], b[3], t; bool eq, par, anti; };
  const Case cases[] = {
      {{1, 0, 0}, {1, 0, 0}, 0, true, true, false},       {{1, 0, 0}, {2, 0, 0}, 0.5, false, true, false}, {{1, 0, 0}, {2, 0, 0}, 1, true, true, false},   {{1, 0, 0}, {-5, 0, 0}, 0.5, false, false, true},
      {{1, 0, 0}, {-5, 0, 0}, 2, false, true, true},      {{1, 0, 0}, {-5, 0, 0}, 1.99, false, false, true}, {{0, 3, 0}, {0, 3, 0}, 0, true, true, false},   {{1, 0, 0}, {0, 1, 0}, 1.41, false, false, false},
      {{1, 0, 0}, {0, 1, 0}, 1.42, true, true, true},     {{0, 0, 0}, {0, 0, 0}, 0, true, false, false},   {{0, 0, 0}, {1, 0, 0}, 1, true, false, false},   {{1, 0, 0}, {0, 0, 0}, 1, true, false, false},
      {{1, 2, 3}, {2, 4, 6}, 1e-12, false, true, false},  {{1, 2, 3}, {-1, -2, -3}, 1e-12, false, false, true}, {{1, 0, 0}, {1, 1e-6, 0}, 1e-9, false, false, false}, {{1, 0, 0}, {1, 1e-6, 0}, 1e-5, true, true, false},
      {{-2, 1, 0}, {-2, 1, 0}, 0, true, true, false},     {{0, 0, 7}, {0, 0, -1}, 1e-12, false, false, true}};
  for (const Case& cs : cases) {
    Rig r("Vector Compare");
    r.FeedList(0, {V(cs.a[0], cs.a[1], cs.a[2])});
    r.FeedList(1, {V(cs.b[0], cs.b[1], cs.b[2])});
    r.FeedNums(2, {cs.t});
    const std::string name = "Vector Compare (" + F(cs.a[0]) + "," + F(cs.a[1]) + "," + F(cs.a[2]) + ") (" + F(cs.b[0]) + "," + F(cs.b[1]) + "," + F(cs.b[2]) + ") tol " + F(cs.t);
    BothWays(r, name, [&](Rig& x, const std::string& what) {
      Chk(x.node->error.empty() && IsBoolean(x.Item(0), cs.eq) && IsBoolean(x.Item(1), cs.par) && IsBoolean(x.Item(2), cs.anti),
          what + ": equal " + (cs.eq ? "T" : "F") + " parallel " + (cs.par ? "T" : "F") + " anti-parallel " + (cs.anti ? "T" : "F") + " (got " + (Truth(x.Item(0)) ? "T" : "F") + (Truth(x.Item(1)) ? "T" : "F") + (Truth(x.Item(2)) ? "T" : "F") + ")");
    });
    // swapping A and B changes nothing (all three relations are symmetric)
    Rig s("Vector Compare");
    s.FeedList(0, {V(cs.b[0], cs.b[1], cs.b[2])});
    s.FeedList(1, {V(cs.a[0], cs.a[1], cs.a[2])});
    s.FeedNums(2, {cs.t});
    s.Solve();
    Chk(s.node->error.empty() && IsBoolean(s.Item(0), cs.eq) && IsBoolean(s.Item(1), cs.par) && IsBoolean(s.Item(2), cs.anti), name + ": symmetric in A and B");
  }
  {
    Rig z("Vector Compare");
    z.Solve();
    Chk(z.node->error.empty() && IsBoolean(z.Item(0), true) && IsBoolean(z.Item(1), false) && IsBoolean(z.Item(2), false), "Vector Compare: the defaults A = B = (0,0,0) are equal, with no direction");
    Rig a("Vector Compare");
    a.Set(0, V(1, 0, 0));
    a.Set(1, V(1, 1e-10, 0));
    a.Solve();
    Chk(a.node->error.empty() && IsBoolean(a.Item(0), true) && IsBoolean(a.Item(1), true) && IsBoolean(a.Item(2), false), "Vector Compare: the default Tolerance 1e-9 accepts a difference of 1e-10");
    Rig b("Vector Compare");
    b.Set(0, V(1, 0, 0));
    b.Set(1, V(1, 1e-8, 0));
    b.Solve();
    Chk(IsBoolean(b.Item(0), false) && IsBoolean(b.Item(1), false) && IsBoolean(b.Item(2), false), "Vector Compare: the default Tolerance 1e-9 rejects a difference of 1e-8");
  }
  {
    struct Bad { double a[3], b[3], t; const char* name; };
    const Bad bad[] = {{{kNaN, 0, 0}, {1, 0, 0}, 1e-9, "NaN in A"}, {{1, 0, 0}, {1, kInf, 0}, 1e-9, "infinity in B"}, {{1, 0, 0}, {1, 0, 0}, -1e-9, "negative tolerance"}, {{1, 0, 0}, {1, 0, 0}, kNaN, "NaN tolerance"}, {{1, 0, 0}, {1, 0, 0}, kInf, "infinite tolerance"}};
    for (const Bad& b : bad) {
      Rig r("Vector Compare");
      r.FeedList(0, {V(b.a[0], b.a[1], b.a[2])});
      r.FeedList(1, {V(b.b[0], b.b[1], b.b[2])});
      r.FeedNums(2, {b.t});
      r.Solve();
      Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0 && r.Out(1).ItemCount() == 0 && r.Out(2).ItemCount() == 0, std::string("Vector Compare refuses ") + b.name);
    }
    for (int port : {0, 1}) {
      Rig r("Vector Compare");
      r.FeedList(port, {T("abc")});
      r.Solve();
      Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0, "Vector Compare refuses text on input " + std::to_string(port));
    }
    Rig t("Vector Compare");
    t.FeedList(2, {T("abc")});
    t.Solve();
    Chk(!t.node->error.empty() && t.Out(0).ItemCount() == 0, "Vector Compare refuses text as Tolerance");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Boolean Math. Clauses: (1) ports A, B (default false) and Operation (integer, default 0) in; Boolean out; in Blender Geometry > Utilities; (2) the nine operations by the standard truth tables, rows (A,B) = FF FT TF TT:
// 0 And: F F F T; 1 Or: F T T T; 2 Not (of A only, B ignored): T T F F; 3 Nand: T T T F; 4 Nor: T F F F; 5 Xnor: T F F T; 6 Xor: F T T F; 7 Imply (not A or B): T T F T; 8 Not Imply (A and not B): F F T F; (3) a number is a truth value (non-zero is true: 2, -0.5 true, 0 false);
// (4) the default Operation is 0 (And): A true, B true gives true and A true, B false gives false (Or would give true); the defaults A = B = false give false; (5) an Operation outside 0..8 (9, -1), fractional (1.5) or NaN is flagged with no output; NaN as A or B is flagged; text on A, or on B for every operation except Not, is flagged, and Not ignores a bad B; (6) after .dflow save and load.
D8_EXTRA_TEST(Sq27FlowBooleanMathTruthTable) {
  Chk(InPalette("Boolean Math", "Blender Geometry", "Utilities"), "Boolean Math is in the palette under Blender Geometry > Utilities");
  Chk(Palette("Boolean Math") && PortSignature(Palette("Boolean Math")->inputs) == "A:Boolean:item, B:Boolean:item, Operation:Integer:item" && PortSignature(Palette("Boolean Math")->outputs) == "Boolean:Boolean:item",
      "Boolean Math: ports in order");
  const char* const tables[9] = {"FFFT", "FTTT", "TTFF", "TTTF", "TFFF", "TFFT", "FTTF", "TTFT", "FFTF"};
  const bool as[4] = {false, false, true, true}, bs[4] = {false, true, false, true};
  for (int op = 0; op < 9; ++op)
    for (int row = 0; row < 4; ++row) {
      Rig r("Boolean Math");
      r.FeedList(0, {B(as[row])});
      r.FeedList(1, {B(bs[row])});
      r.FeedList(2, {I(op)});
      const bool want = tables[op][row] == 'T';
      BothWays(r, "Boolean Math op " + std::to_string(op) + " A " + (as[row] ? "T" : "F") + " B " + (bs[row] ? "T" : "F"), [&](Rig& x, const std::string& what) {
        Chk(x.node->error.empty() && IsBoolean(x.Item(0), want), what + ": " + (want ? "true" : "false"));
      });
    }
  {  // numbers as truth values
    struct Num { double a, b; bool want; };
    const Num nums[] = {{2, -0.5, true}, {0, 5, false}, {3, 0, false}, {-0.5, 0.25, true}};
    for (const Num& n : nums) {
      Rig r("Boolean Math");
      r.FeedNums(0, {n.a});
      r.FeedNums(1, {n.b});
      r.FeedList(2, {I(0)});
      r.Solve();
      Chk(r.node->error.empty() && IsBoolean(r.Item(0), n.want), "Boolean Math And of the numbers " + F(n.a) + " and " + F(n.b));
    }
  }
  {  // integers as truth values: And of (3, 0) is false, Or is true, Not of 0 is true
    const long long a = 3, b = 0;
    for (int op : {0, 1, 2}) {
      Rig r("Boolean Math");
      r.FeedList(0, {I(a)});
      r.FeedList(1, {I(b)});
      r.FeedList(2, {I(op)});
      r.Solve();
      const bool want = op == 1;
      Chk(r.node->error.empty() && IsBoolean(r.Item(0), op == 2 ? false : want), "Boolean Math on the integers 3 and 0, operation " + std::to_string(op));
    }
  }
  {  // defaults
    Rig d("Boolean Math");
    d.Solve();
    Chk(d.node->error.empty() && IsBoolean(d.Item(0), false), "Boolean Math: the defaults A = B = false give false");
    Rig tt("Boolean Math");
    tt.Set(0, B(true));
    tt.Set(1, B(true));
    tt.Solve();
    Chk(tt.node->error.empty() && IsBoolean(tt.Item(0), true), "Boolean Math: the default Operation And gives true for true and true");
    Rig tf("Boolean Math");
    tf.Set(0, B(true));
    tf.Set(1, B(false));
    tf.Solve();
    Chk(tf.node->error.empty() && IsBoolean(tf.Item(0), false), "Boolean Math: the default Operation is And, not Or (true and false gives false)");
  }
  {  // refusals
    const double badops[] = {9, -1, 1.5, kNaN};
    for (double op : badops) {
      Rig r("Boolean Math");
      r.FeedList(0, {B(true)});
      r.FeedList(1, {B(true)});
      r.FeedNums(2, {op});
      r.Solve();
      Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0, "Boolean Math refuses the Operation " + F(op));
    }
    Rig na("Boolean Math");
    na.FeedNums(0, {kNaN});
    na.Solve();
    Chk(!na.node->error.empty() && na.Out(0).ItemCount() == 0, "Boolean Math refuses NaN as A");
    Rig nb("Boolean Math");
    nb.FeedList(0, {B(true)});
    nb.FeedNums(1, {kNaN});
    nb.Solve();
    Chk(!nb.node->error.empty() && nb.Out(0).ItemCount() == 0, "Boolean Math refuses NaN as B");
    Rig ta("Boolean Math");
    ta.FeedList(0, {T("abc")});
    ta.Solve();
    Chk(!ta.node->error.empty() && ta.Out(0).ItemCount() == 0, "Boolean Math refuses text as A");
    for (int op : {0, 1, 3, 4, 5, 6, 7, 8}) {
      Rig tb("Boolean Math");
      tb.FeedList(0, {B(true)});
      tb.FeedList(1, {T("abc")});
      tb.FeedList(2, {I(op)});
      tb.Solve();
      Chk(!tb.node->error.empty() && tb.Out(0).ItemCount() == 0, "Boolean Math refuses text as B for operation " + std::to_string(op));
    }
    Rig nt("Boolean Math");
    nt.FeedList(0, {B(false)});
    nt.FeedList(1, {T("abc")});
    nt.FeedList(2, {I(2)});
    nt.Solve();
    Chk(nt.node->error.empty() && IsBoolean(nt.Item(0), true), "Boolean Math: Not does not read B, so a bad B is no error");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Boolean (constant). Clauses: (1) one input Boolean (default false), one output Boolean; in Blender Geometry > Input; (2) the value typed in comes out unchanged: false gives false, true gives true; (3) a number is a truth value (0 false, 2 and -0.5 true);
// (4) a text, NaN and nothing wired as text are flagged with no output; (5) after .dflow save and load.
D8_EXTRA_TEST(Sq27FlowBooleanConstant) {
  Chk(InPalette("Boolean", "Blender Geometry", "Input"), "Boolean is in the palette under Blender Geometry > Input");
  Chk(Palette("Boolean") && PortSignature(Palette("Boolean")->inputs) == "Boolean:Boolean:item" && PortSignature(Palette("Boolean")->outputs) == "Boolean:Boolean:item", "Boolean: ports");
  {
    Rig d("Boolean");
    BothWays(d, "Boolean default", [&](Rig& x, const std::string& what) { Chk(x.node->error.empty() && IsBoolean(x.Item(0), false), what + ": false"); });
  }
  for (bool v : {true, false}) {
    Rig r("Boolean");
    r.Set(0, B(v));
    BothWays(r, std::string("Boolean typed ") + (v ? "true" : "false"), [&](Rig& x, const std::string& what) { Chk(x.node->error.empty() && IsBoolean(x.Item(0), v), what); });
  }
  struct Num { double v; bool want; };
  for (const Num& n : {Num{0, false}, Num{2, true}, Num{-0.5, true}, Num{1e-300, true}}) {
    Rig r("Boolean");
    r.FeedNums(0, {n.v});
    r.Solve();
    Chk(r.node->error.empty() && IsBoolean(r.Item(0), n.want), "Boolean of the number " + F(n.v));
  }
  for (long long iv : {0LL, 3LL, -2LL}) {  // integers are truth values too
    Rig r("Boolean");
    r.FeedList(0, {I(iv)});
    r.Solve();
    Chk(r.node->error.empty() && IsBoolean(r.Item(0), iv != 0), "Boolean of the integer " + std::to_string(iv));
  }
  {
    Rig t("Boolean");
    t.FeedList(0, {T("abc")});
    t.Solve();
    Chk(!t.node->error.empty() && t.Out(0).ItemCount() == 0, "Boolean refuses text");
    Rig n("Boolean");
    n.FeedNums(0, {kNaN});
    n.Solve();
    Chk(!n.node->error.empty() && n.Out(0).ItemCount() == 0, "Boolean refuses NaN");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Vector (constant). Clauses: (1) one input Vector (default 0,0,0), one output Vector; in Blender Geometry > Input; (2) the vector typed in comes out unchanged and as a vector: (1.5,-2,3e10) and (0,0,0) exactly, the default is (0,0,0); (3) a point is read as the vector from the origin to it ((4,5,-6) gives (4,5,-6) as a vector);
// (4) a vector with a NaN or infinite part, and text, are flagged with no output; (5) after .dflow save and load.
D8_EXTRA_TEST(Sq27FlowVectorConstant) {
  Chk(InPalette("Vector", "Blender Geometry", "Input"), "Vector is in the palette under Blender Geometry > Input");
  Chk(Palette("Vector") && PortSignature(Palette("Vector")->inputs) == "Vector:Vector:item" && PortSignature(Palette("Vector")->outputs) == "Vector:Vector:item", "Vector: ports");
  auto isvec = [](const Value& v, double x, double y, double z) { return v.kind == Kind::Vector && v.point.x == x && v.point.y == y && v.point.z == z; };
  {
    Rig d("Vector");
    BothWays(d, "Vector default", [&](Rig& x, const std::string& what) { Chk(x.node->error.empty() && isvec(x.Item(0), 0, 0, 0), what + ": (0,0,0)"); });
  }
  struct C { double x, y, z; };
  for (const C& c : {C{1.5, -2, 3e10}, C{0, 0, 0}, C{-0.25, 1e-300, 7}}) {
    Rig r("Vector");
    r.Set(0, V(c.x, c.y, c.z));
    BothWays(r, "Vector typed (" + F(c.x) + "," + F(c.y) + "," + F(c.z) + ")", [&](Rig& x, const std::string& what) { Chk(x.node->error.empty() && isvec(x.Item(0), c.x, c.y, c.z), what); });
  }
  {
    Rig p("Vector");
    p.FeedList(0, {P(4, 5, -6)});
    p.Solve();
    Chk(p.node->error.empty() && isvec(p.Item(0), 4, 5, -6), "Vector: a point is read as the vector from the origin");
    Rig t("Vector");
    t.FeedList(0, {T("abc")});
    t.Solve();
    Chk(!t.node->error.empty() && t.Out(0).ItemCount() == 0, "Vector refuses text");
    Rig n("Vector");
    n.FeedList(0, {N(2)});
    n.Solve();
    Chk(!n.node->error.empty() && n.Out(0).ItemCount() == 0, "Vector refuses a number");
    for (int k = 0; k < 3; ++k) {
      double c[3] = {1, 2, 3};
      c[k] = kNaN;
      Rig a("Vector");
      a.FeedList(0, {V(c[0], c[1], c[2])});
      a.Solve();
      Chk(!a.node->error.empty() && a.Out(0).ItemCount() == 0, "Vector refuses NaN in part " + std::to_string(k));
      c[k] = kInf;
      Rig b("Vector");
      b.FeedList(0, {V(c[0], c[1], c[2])});
      b.Solve();
      Chk(!b.node->error.empty() && b.Out(0).ItemCount() == 0, "Vector refuses infinity in part " + std::to_string(k));
    }
  }
}

}  // namespace

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
