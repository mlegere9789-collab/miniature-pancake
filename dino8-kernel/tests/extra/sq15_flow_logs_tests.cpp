// Squad "flow", wave 15: Logarithm (base 10), Natural Logarithm and Exponent. Each test builds a real Flow graph, solves it headlessly, saves it to
// .dflow text and reloads it. Expected values are closed forms or published constants derived in the comment above the test.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <cmath>
#include <string>
#include <vector>

#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;
bool FlaggedLg(Rig& r) { return !r.node->error.empty() && r.Out(0).ItemCount() == 0; }
// within 1e-12 absolute, or 1e-14 relative once the value is above 1 in size
bool Close(double got, double want) { return std::fabs(got - want) <= std::max(1e-12, 1e-14 * std::fabs(want)); }
}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-MATHS-0022 Logarithm, Natural Logarithm and Exponent (Maths > Operators): log base 10, ln and e^x.
// Clauses: (1) Logarithm of 10^k is k for k = -10 ... 15 (literals 1e-10 ... 1e15), of 2 is 0.301029995663981195 and of 5 is 0.698970004336018805 (published constants), of 0.01 is -2, of 1 is 0; (2) Natural Logarithm of 1 is 0, of e (2.718281828459045) is 1 within 1e-15,
// of 2 is 0.6931471805599453, of 10 is 2.302585092994046, of 0.5 is -0.6931471805599453, of 148.4131591025766 (e^5) is 5; (3) Exponent of 0 is 1, of 1 is 2.718281828459045, of -1 is 0.36787944117144233, of 2 is 7.38905609893065, of 10 is 22026.465794806718,
// of 0.6931471805599453 (ln 2) is 2; (4) the three are inverse to each other: Exponent(Natural Logarithm(x)) = x for x = 0.001, 0.5, 3, 1234.5, and Natural Logarithm(Exponent(x)) = x for x = -3, 0.25, 7; Logarithm(x) x Natural Logarithm(10) = Natural Logarithm(x);
// (5) a zero, negative or not-a-number input to either logarithm is flagged with no output; (6) Exponent of 709.78 is 1.79e308 (fits), of 709.79, 1000 and not-a-number is flagged; (7) lists give lists in order; (8) the defaults are Logarithm of 10 = 1, Natural Logarithm of 1 = 0, Exponent of 1 = e;
// (9) tolerance 1e-12 absolute (1e-14 relative above 1); (10) .dflow save.
D8_EXTRA_TEST(Sq15FlowLogarithmsAndExponentMatchClosedForms) {
  Chk(InPalette("Logarithm", "Maths", "Operators") && InPalette("Natural Logarithm", "Maths", "Operators") && InPalette("Exponent", "Maths", "Operators"), "the three components are in the palette under Maths > Operators");
  struct Row { const char* node; double in; double want; };
  std::vector<Row> rows;
  const double pow10[] = {1e-10, 1e-9, 1e-8, 1e-7, 1e-6, 1e-5, 1e-4, 1e-3, 1e-2, 1e-1, 1e0, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8, 1e9, 1e10, 1e11, 1e12, 1e13, 1e14, 1e15};
  for (int k = -10; k <= 15; ++k) rows.push_back({"Logarithm", pow10[k + 10], static_cast<double>(k)});
  rows.push_back({"Logarithm", 2, 0.301029995663981195});
  rows.push_back({"Logarithm", 5, 0.698970004336018805});
  rows.push_back({"Logarithm", 0.5, -0.301029995663981195});
  rows.push_back({"Natural Logarithm", 1, 0});
  rows.push_back({"Natural Logarithm", 2.718281828459045, 1});
  rows.push_back({"Natural Logarithm", 2, 0.6931471805599453});
  rows.push_back({"Natural Logarithm", 10, 2.302585092994046});
  rows.push_back({"Natural Logarithm", 0.5, -0.6931471805599453});
  rows.push_back({"Natural Logarithm", 148.4131591025766, 5});
  rows.push_back({"Natural Logarithm", 1e-300, -690.7755278982137});
  rows.push_back({"Exponent", 0, 1});
  rows.push_back({"Exponent", 1, 2.718281828459045});
  rows.push_back({"Exponent", -1, 0.36787944117144233});
  rows.push_back({"Exponent", 2, 7.38905609893065});
  rows.push_back({"Exponent", 10, 22026.465794806718});
  rows.push_back({"Exponent", 0.6931471805599453, 2});
  rows.push_back({"Exponent", -20, 2.061153622438558e-9});
  rows.push_back({"Exponent", 709.78, 1.7928227943945155e308});
  for (const Row& w : rows) {
    Rig r(w.node);
    if (!r.node) { Chk(false, std::string(w.node) + " can be added to a graph"); return; }
    r.Set(0, N(w.in));
    const bool big = w.want > 1e300;
    BothWays(r, std::string(w.node) + " of " + Join({w.in}), [&](Rig& x, const std::string& what) {
      Chk(x.node->error.empty() && (big ? std::fabs(x.Num(0) / w.want - 1) < 1e-12 : Close(x.Num(0), w.want)), what + ": " + Join({w.want}) + " (got " + Join({x.Num(0)}) + ")");
    });
  }
  // (4) inverse to each other
  for (double x : {0.001, 0.5, 3.0, 1234.5}) {
    Rig ln("Natural Logarithm"); ln.Set(0, N(x)); ln.Solve();
    Rig ex("Exponent"); ex.Set(0, N(ln.Num(0))); ex.Solve();
    Chk(Close(ex.Num(0), x), "Exponent(Natural Logarithm(" + Join({x}) + ")) gives " + Join({x}) + " back (got " + Join({ex.Num(0)}) + ")");
    Rig lg("Logarithm"); lg.Set(0, N(x)); lg.Solve();
    Chk(Close(lg.Num(0) * 2.302585092994046, ln.Num(0)), "Logarithm(" + Join({x}) + ") x ln 10 equals the natural logarithm");
  }
  for (double x : {-3.0, 0.25, 7.0}) {
    Rig ex("Exponent"); ex.Set(0, N(x)); ex.Solve();
    Rig ln("Natural Logarithm"); ln.Set(0, N(ex.Num(0))); ln.Solve();
    Chk(Close(ln.Num(0), x), "Natural Logarithm(Exponent(" + Join({x}) + ")) gives " + Join({x}) + " back (got " + Join({ln.Num(0)}) + ")");
  }
  // (5)(6) refusals
  for (const char* n : {"Logarithm", "Natural Logarithm"})
    for (double x : {0.0, -1.0, -1e-300, -HUGE_VAL, std::nan("")}) {
      Rig r(n); r.Set(0, N(x)); r.Solve();
      Chk(FlaggedLg(r), std::string(n) + " of " + Join({x}) + " is flagged, no output");
    }
  for (double x : {709.79, 1000.0, 1e6, HUGE_VAL, std::nan("")}) {
    Rig r("Exponent"); r.Set(0, N(x)); r.Solve();
    Chk(FlaggedLg(r), "Exponent of " + Join({x}) + " is flagged, no output");
  }
  {
    Rig r("Exponent"); r.Set(0, N(-1000)); r.Solve();
    Chk(r.node->error.empty() && r.Num(0) == 0.0, "Exponent of -1000 underflows quietly to 0");
  }
  // (7) lists
  {
    Rig r("Logarithm");
    r.FeedNums(0, {1, 10, 100, 1000});
    r.Solve();
    Chk(SameNums(r.Numbers(0), {0, 1, 2, 3}, 1e-12), "Logarithm of the list 1, 10, 100, 1000 is 0, 1, 2, 3");
    Rig e("Exponent");
    e.FeedNums(0, {0, 1, -1});
    e.Solve();
    Chk(SameNums(e.Numbers(0), {1, 2.718281828459045, 0.36787944117144233}, 1e-12), "Exponent of the list 0, 1, -1 is 1, e, 1/e");
  }
  // (8) defaults
  {
    Rig a("Logarithm"); a.Solve();
    Rig b("Natural Logarithm"); b.Solve();
    Rig c("Exponent"); c.Solve();
    Chk(Close(a.Num(0), 1) && Close(b.Num(0), 0) && Close(c.Num(0), 2.718281828459045), "the defaults: Logarithm of 10 is 1, Natural Logarithm of 1 is 0, Exponent of 1 is e");
  }
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
