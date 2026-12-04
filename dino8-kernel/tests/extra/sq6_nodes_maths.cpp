// Squad "nodes", Grasshopper Maths components. One test per Register row. Each test builds a real Flow graph around the
// component, solves it headlessly, saves it to .dflow text, reloads the text into a fresh graph, solves again and compares the
// outputs of BOTH graphs with expected values worked out below from closed forms (published constants, definitions of the
// functions, hand-worked examples). Nothing is read back from the component being tested.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <cmath>
#include <limits>
#include <string>
#include <vector>

#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;

constexpr double kPiDigits = 3.14159265358979323846;  // the published digits of pi

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-MATHS-0036 Pi (Maths > Trig): Pi multiples and constants.
// Oracle: Result = Factor * pi with pi = 3.14159265358979323846 (published digits). Hand-worked: 1 -> pi; 2 -> 6.28318530717958647692;
// 0.5 -> 1.57079632679489661923; 1/180 -> 0.0174532925199432957692; 0 -> 0; -1 -> -pi. A factor list gives one result per factor.
D8_EXTRA_TEST(Sq6NodesPiMultiples) {
  Chk(InPalette("Pi", "Maths", "Trig"), "Pi is in the palette under Maths > Trig");
  const double k_third = 1.0 / 3.0;
  const double typed = 0.1234567890123;  // needs 13 significant digits: a 6-digit save would corrupt it
  {
    Rig r("Pi");
    Chk(r.node != nullptr, "Pi can be added to a graph");
    r.Solve();
    Chk(r.Out(0).ItemCount() == 1 && Near(r.Numbers(0)[0], kPiDigits, 1e-12), "default Factor 1 gives pi itself (Result is a Number)");
  }
  Rig r("Pi");
  r.FeedNums(0, {1, 2, 0.5, 1.0 / 180.0, 0, -1, k_third});
  BothWays(r, "Pi factor list", [&](Rig& x, const std::string& w) {
    const std::vector<double> want = {kPiDigits, 2 * kPiDigits, 0.5 * kPiDigits, kPiDigits / 180.0, 0.0, -kPiDigits, kPiDigits / 3.0};
    Chk(SameNums(x.Numbers(0), want, 1e-12), w + ": Pi multiples " + Join(want) + " got " + Join(x.Numbers(0)));
    Chk(!Near(x.Numbers(0).size() > 1 ? x.Numbers(0)[1] : 0, kPiDigits, 1e-6), w + ": factor 2 is not pi (not a constant)");
  });
  Rig t("Pi");
  t.Set(0, N(typed));
  BothWays(t, "Pi typed factor", [&](Rig& x, const std::string& w) {
    Chk(x.Numbers(0).size() == 1 && Near(x.Numbers(0)[0], typed * kPiDigits, 1e-13), w + ": typed factor 0.1234567890123 keeps all its digits");
  });
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-MATHS-0021 Round, Floor, Ceiling, Truncate (Maths > Operators): Rounding functions (covered together).
// Oracle: the definitions. floor(x) = largest integer <= x; ceiling(x) = smallest integer >= x; truncate(x) = integer part toward zero;
// round(x) = nearest integer, exact halves away from zero (ISO C99 7.12.9.6). Hand-worked table:
//    x        round  floor  ceil  trunc
//    2.5        3      2      3     2
//   -2.5       -3     -3     -2    -2
//    1.2        1      1      2     1
//   -1.2       -1     -2     -1    -1
//    7.9999     8      7      8     7
//   -0.4        0     -1      0     0
//    3          3      3      3     3
D8_EXTRA_TEST(Sq6NodesRoundingFamily) {
  Chk(InPalette("Round", "Maths", "Operators") && InPalette("Floor", "Maths", "Operators") &&
          InPalette("Ceiling", "Maths", "Operators") && InPalette("Truncate", "Maths", "Operators"),
      "Round, Floor, Ceiling and Truncate are in the palette under Maths > Operators");
  const std::vector<double> xs = {2.5, -2.5, 1.2, -1.2, 7.9999, -0.4, 3.0};
  struct Col { const char* node; std::vector<double> want; };
  const Col cols[] = {
      {"Round", {3, -3, 1, -1, 8, 0, 3}},
      {"Floor", {2, -3, 1, -2, 7, -1, 3}},
      {"Ceiling", {3, -2, 2, -1, 8, 0, 3}},
      {"Truncate", {2, -2, 1, -1, 7, 0, 3}},
  };
  for (const Col& col : cols) {
    Rig r(col.node);
    Chk(r.node != nullptr, std::string(col.node) + " can be added to a graph");
    if (!r.node) continue;
    r.FeedNums(0, xs);
    BothWays(r, col.node, [&](Rig& x, const std::string& w) {
      std::vector<double> got = x.Numbers(0);
      for (double& g : got) if (g == 0) g = 0;  // -0 compares equal to 0 anyway
      Chk(SameNums(got, col.want, 0.0), w + ": table column " + Join(col.want) + " got " + Join(got));
    });
  }
  // Negative control: the four functions differ on -2.5, so none may be a copy of another.
  Rig a("Round"), b("Floor"), c("Ceiling"), d("Truncate");
  for (Rig* r : {&a, &b, &c, &d}) { r->Set(0, N(-2.5)); r->Solve(); }
  Chk(a.Numbers(0)[0] == -3 && b.Numbers(0)[0] == -3 && c.Numbers(0)[0] == -2 && d.Numbers(0)[0] == -2 &&
          a.Numbers(0)[0] != c.Numbers(0)[0],
      "at -2.5: round -3, floor -3, ceiling -2, truncate -2 (ceiling differs from round)");
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-MATHS-0023 Log N (Maths > Operators): Log in arbitrary base.
// Oracle: log_b(x) = y exactly when b^y = x. Hand-worked: log_2(8) = 3 (2^3), log_10(1000) = 3, log_3(81) = 4 (3^4),
// log_0.5(8) = -3 (0.5^-3 = 8), log_b(1) = 0 for every base, log_e(e) = 1 with e = 2.718281828459045. A value <= 0, a base <= 0 or a
// base of 1 has no logarithm: the component must flag an error and emit nothing (negative control).
D8_EXTRA_TEST(Sq6NodesLogNArbitraryBase) {
  Chk(InPalette("Log N", "Maths", "Operators"), "Log N is in the palette under Maths > Operators");
  Rig r("Log N");
  r.FeedNums(0, {8, 1000, 81, 8, 1, 2.718281828459045, 5});
  r.FeedNums(1, {2, 10, 3, 0.5, 7, 2.718281828459045, 5});
  BothWays(r, "Log N", [&](Rig& x, const std::string& w) {
    const std::vector<double> want = {3, 3, 4, -3, 0, 1, 1};
    Chk(SameNums(x.Numbers(0), want, 1e-12), w + ": logs " + Join(want) + " got " + Join(x.Numbers(0)));
    Chk(x.node->error.empty(), w + ": no error for valid inputs");
  });
  struct Bad { double v, b; const char* why; };
  const Bad bads[] = {{0, 10, "value 0"}, {-4, 10, "negative value"}, {8, 1, "base 1"}, {8, 0, "base 0"}, {8, -2, "negative base"}};
  for (const Bad& bad : bads) {
    Rig q("Log N");
    q.Set(0, N(bad.v));
    q.Set(1, N(bad.b));
    q.Solve();
    Chk(!q.node->error.empty() && q.Out(0).ItemCount() == 0, std::string("Log N flags an error and emits nothing for ") + bad.why);
  }
  Rig typed("Log N");
  typed.Set(0, N(12345.6789012));
  typed.Set(1, N(7.00000123));
  BothWays(typed, "Log N typed", [&](Rig& x, const std::string& w) {
    const double want = std::log10(12345.6789012) / std::log10(7.00000123);  // a different route: change of base through log10
    Chk(x.Numbers(0).size() == 1 && Near(x.Numbers(0)[0], want, 1e-12), w + ": typed value and base keep all their digits");
  });
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-SETS-0020 Item Index (Sets > List): Find index of item.
// Oracle: by definition the index of the FIRST item of the list equal to the searched item, counting from 0; -1 when the list does
// not hold it. List [5, 3, 9, 3]: 3 -> 1 (not 3: the first of two), 9 -> 2, 5 -> 0, 4 -> -1. Text ["a","b","c"]: "c" -> 2.
// Points [(0,0,0), (1,2,3)]: (1,2,3) -> 1. An item list searches each item in turn.
D8_EXTRA_TEST(Sq6NodesItemIndexFindsFirst) {
  Chk(InPalette("Item Index", "Sets", "List"), "Item Index is in the palette under Sets > List");
  {
    Rig r("Item Index");
    r.FeedNums(0, {5, 3, 9, 3});
    r.FeedNums(1, {3, 9, 5, 4});
    BothWays(r, "Item Index numbers", [&](Rig& x, const std::string& w) {
      Chk(SameNums(x.Numbers(0), {1, 2, 0, -1}, 0.0), w + ": indices [1, 2, 0, -1] got " + Join(x.Numbers(0)));
    });
  }
  {
    Rig r("Item Index");
    r.FeedList(0, {T("a"), T("b"), T("c")});
    r.Set(1, T("c"));
    BothWays(r, "Item Index text", [&](Rig& x, const std::string& w) {
      Chk(SameNums(x.Numbers(0), {2}, 0.0), w + ": \"c\" is at index 2");
    });
  }
  {
    Rig r("Item Index");
    r.FeedList(0, {P(0, 0, 0), P(1, 2, 3)});
    r.Set(1, P(1, 2, 3));
    BothWays(r, "Item Index points", [&](Rig& x, const std::string& w) {
      Chk(SameNums(x.Numbers(0), {1}, 0.0), w + ": the point (1,2,3) is at index 1");
    });
    Rig miss("Item Index");
    miss.FeedList(0, {P(0, 0, 0), P(1, 2, 3)});
    miss.Set(1, P(1, 2, 4));
    miss.Solve();
    Chk(SameNums(miss.Numbers(0), {-1}, 0.0), "a point that is not in the list gives -1");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-MATHS-0093 Number Clamp (Maths > Util): Clamp into a domain (boundaries inclusive).
// Oracle: clamp(x; a, b) = a for x < a, b for x > b, x otherwise, with a <= b. Domain [2, 5]:
//   -10 -> 2, 1.999 -> 2, 2 -> 2 (bound kept), 3.5 -> 3.5 (unchanged), 5 -> 5 (bound kept), 5.001 -> 5, 100 -> 5.
// A reversed domain [5, 2] is the same interval. Domain [-3, -1]: 0 -> -1, -4 -> -3, -2 -> -2. A one-point domain [4, 4] gives 4.
D8_EXTRA_TEST(Sq6NodesNumberClampInclusive) {
  Chk(InPalette("Number Clamp", "Maths", "Util"), "Number Clamp is in the palette under Maths > Util");
  const std::vector<double> xs = {-10, 1.999, 2, 3.5, 5, 5.001, 100};
  {
    Rig r("Number Clamp");
    r.FeedNums(0, xs);
    r.Set(1, N(2));
    r.Set(2, N(5));
    BothWays(r, "Number Clamp [2, 5]", [&](Rig& x, const std::string& w) {
      Chk(SameNums(x.Numbers(0), {2, 2, 2, 3.5, 5, 5, 5}, 0.0), w + ": clamped values " + Join(x.Numbers(0)));
    });
  }
  {
    Rig r("Number Clamp");
    r.FeedNums(0, xs);
    r.Set(1, N(5));
    r.Set(2, N(2));
    r.Solve();
    Chk(SameNums(r.Numbers(0), {2, 2, 2, 3.5, 5, 5, 5}, 0.0), "a reversed domain [5, 2] clamps like [2, 5]");
  }
  {
    Rig r("Number Clamp");
    r.FeedNums(0, {0, -4, -2});
    r.Set(1, N(-3));
    r.Set(2, N(-1));
    r.Solve();
    Chk(SameNums(r.Numbers(0), {-1, -3, -2}, 0.0), "negative domain [-3, -1]: 0 -> -1, -4 -> -3, -2 -> -2");
  }
  {
    Rig r("Number Clamp");
    r.FeedNums(0, {-7, 4, 9});
    r.Set(1, N(4));
    r.Set(2, N(4));
    r.Solve();
    Chk(SameNums(r.Numbers(0), {4, 4, 4}, 0.0), "a one-point domain [4, 4] gives 4 for every number");
  }
  {
    Rig r("Number Clamp");
    r.Set(0, N(0.1));
    r.Set(1, N(0.1234567890123));  // typed bound with 13 significant digits
    r.Set(2, N(0.9));
    BothWays(r, "Number Clamp typed", [&](Rig& x, const std::string& w) {
      Chk(x.Numbers(0).size() == 1 && Near(x.Numbers(0)[0], 0.1234567890123, 1e-15), w + ": 0.1 is raised to the typed bound 0.1234567890123");
    });
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-MATHS-0092 Closest Number (Maths > Util): Find nearest number in list.
// Oracle: the member of the set with the smallest |s - target|; first one wins a tie. Set [10, 3.5, -2, 7, 3.5]:
//   target 4: distances 6, 0.5, 6, 3, 0.5 -> 3.5 at index 1 (the first of the two 3.5);
//   target 8.5: 1.5, 5, 10.5, 1.5, 5 -> tie between 10 (index 0) and 7 (index 3): the first, 10 at index 0;
//   target 100 -> 10 at index 0; target -50 -> -2 at index 2.
// An empty set has no closest number: error, no output.
D8_EXTRA_TEST(Sq6NodesClosestNumberNearestFirstTie) {
  Chk(InPalette("Closest Number", "Maths", "Util"), "Closest Number is in the palette under Maths > Util");
  Rig r("Closest Number");
  r.FeedNums(0, {4, 8.5, 100, -50});
  r.FeedNums(1, {10, 3.5, -2, 7, 3.5});
  BothWays(r, "Closest Number", [&](Rig& x, const std::string& w) {
    Chk(SameNums(x.Numbers(0), {3.5, 10, 10, -2}, 0.0), w + ": closest numbers " + Join(x.Numbers(0)));
    Chk(SameNums(x.Numbers(1), {1, 0, 0, 2}, 0.0), w + ": indices " + Join(x.Numbers(1)));
  });
  Rig e("Closest Number");
  e.Set(0, N(1));
  e.Solve();
  Chk(!e.node->error.empty() && e.Out(0).ItemCount() == 0 && e.Out(1).ItemCount() == 0, "an empty set is flagged and gives no output");
  Rig one("Closest Number");
  one.Set(0, N(-1e9));
  one.FeedNums(1, {42});
  one.Solve();
  Chk(SameNums(one.Numbers(0), {42}, 0.0) && SameNums(one.Numbers(1), {0}, 0.0), "a one-number set always answers with that number at index 0");
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-MATHS-0096 Prime Test (Maths > Util): Primality test.
// Oracle: a separate algorithm, the sieve of Eratosthenes, written in the test, for every integer 0..4999, plus known values:
// 7919 is the 1000th prime, 2147483647 = 2^31 - 1 is a Mersenne prime, 4294967311 = 2^32 + 15 is the first prime above 2^32,
// 561 = 3*11*17 (a Carmichael number) and 4294967297 = 641*6700417 (2^32 + 1) are composite, and 0, 1 and negative numbers are not prime.
D8_EXTRA_TEST(Sq6NodesPrimeTestAgainstSieve) {
  Chk(InPalette("Prime Test", "Maths", "Util"), "Prime Test is in the palette under Maths > Util");
  const int kN = 5000;
  std::vector<bool> sieve(kN, true);
  sieve[0] = sieve[1] = false;
  for (int i = 2; i * i < kN; ++i) if (sieve[static_cast<size_t>(i)]) for (int j = i * i; j < kN; j += i) sieve[static_cast<size_t>(j)] = false;
  std::vector<Value> ints;
  for (int i = 0; i < kN; ++i) ints.push_back(I(i));
  Rig r("Prime Test");
  r.FeedList(0, ints);
  BothWays(r, "Prime Test 0..4999", [&](Rig& x, const std::string& w) {
    const std::vector<double> got = x.Numbers(0);
    bool same = got.size() == static_cast<size_t>(kN);
    int primes = 0;
    for (int i = 0; same && i < kN; ++i) { if (got[static_cast<size_t>(i)] != (sieve[static_cast<size_t>(i)] ? 1.0 : 0.0)) same = false; primes += sieve[static_cast<size_t>(i)] ? 1 : 0; }
    Chk(same, w + ": every integer below 5000 agrees with the sieve");
    Chk(primes == 669, w + ": there are 669 primes below 5000 (the sieve in the test finds " + std::to_string(primes) + ")");
  });
  const struct { double n; bool prime; const char* why; } known[] = {
      {7919, true, "7919 (the 1000th prime)"}, {7917, false, "7917 = 3*7*13*29"}, {561, false, "561 = 3*11*17"},
      {2147483647.0, true, "2^31 - 1 (Mersenne prime)"}, {2147483646.0, false, "2^31 - 2 (even)"},
      {4294967297.0, false, "2^32 + 1 = 641 * 6700417"}, {4294967311.0, true, "2^32 + 15 (prime)"},
      {1000000007.0, true, "10^9 + 7 (prime)"}, {-7, false, "-7 (negative)"}, {1, false, "1"}, {0, false, "0"}, {2, true, "2"}};
  for (const auto& k : known) {
    Rig q("Prime Test");
    q.Set(0, N(k.n));
    q.Solve();
    Chk(q.Out(0).ItemCount() == 1 && q.Out(0).First()->kind == Kind::Boolean && (q.Numbers(0)[0] != 0) == k.prime, std::string("Prime Test says ") + (k.prime ? "prime" : "not prime") + " for " + k.why);
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-MATHS-0002 Bounds 2D (Maths > Domain): Smallest 2D domain enclosing 2D points.
// Oracle: U = [min x, max x], V = [min y, max y]. Points (1,5,9), (-2,3,-4), (4,-1,0), (0,0,100): U = [-2, 4], V = [-1, 5]
// (z is ignored: the 100 and -4 change nothing). One point (3,7,2): U = [3, 3], V = [7, 7]. No points: error, no output.
D8_EXTRA_TEST(Sq6NodesBounds2DEnclosesPoints) {
  Chk(InPalette("Bounds 2D", "Maths", "Domain"), "Bounds 2D is in the palette under Maths > Domain");
  Rig r("Bounds 2D");
  r.FeedList(0, {P(1, 5, 9), P(-2, 3, -4), P(4, -1, 0), P(0, 0, 100)});
  BothWays(r, "Bounds 2D", [&](Rig& x, const std::string& w) {
    Chk(SameNums(x.Numbers(0), {-2}, 0.0) && SameNums(x.Numbers(1), {4}, 0.0), w + ": U domain is [-2, 4]");
    Chk(SameNums(x.Numbers(2), {-1}, 0.0) && SameNums(x.Numbers(3), {5}, 0.0), w + ": V domain is [-1, 5]");
  });
  Rig one("Bounds 2D");
  one.FeedList(0, {P(3, 7, 2)});
  one.Solve();
  Chk(SameNums(one.Numbers(0), {3}, 0.0) && SameNums(one.Numbers(1), {3}, 0.0) && SameNums(one.Numbers(2), {7}, 0.0) && SameNums(one.Numbers(3), {7}, 0.0),
      "a single point gives a zero-size domain at that point");
  Rig none("Bounds 2D");
  none.Solve();
  Chk(!none.node->error.empty() && none.Out(0).ItemCount() == 0, "no points: flagged and no output");
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
