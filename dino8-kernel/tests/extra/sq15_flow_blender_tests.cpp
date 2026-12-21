// Squad "flow", wave 15: the Blender-category constants and the Clamp node (Clamp, Integer, Value). Each test builds a real Flow graph, solves it headlessly,
// saves it to .dflow text and reloads it. Expected values are closed forms derived in the comment above each test.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <cmath>
#include <cstring>
#include <string>
#include <vector>

#include "flow/FlowBlenderCommon.h"
#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;
bool FlaggedBl(Rig& r) { return !r.node->error.empty() && r.Out(0).ItemCount() == 0; }
bool SameBits(double a, double b) { return std::memcmp(&a, &b, sizeof a) == 0; }
}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// D8-BLENDER-CENSUS-0393 Clamp (Blender Geometry > Utilities): limit a value to a range.
// Clauses: (1) Clamp Type 0 (Min Max) gives min(max(Value, Min), Max): (5,0,1) -> 1, (-5,0,1) -> 0, (0.5,0,1) -> 0.5, the bounds themselves pass ((0,0,1) -> 0, (1,0,1) -> 1), (3,-2,-1) -> -1, (-7.5,-2,4) -> -2, (2.25,2,2) -> 2;
// (2) with Min above Max, type 0 gives Max: (2,3,1) -> 1, (0,3,1) -> 1, (5,3,1) -> 1; (3) Clamp Type 1 (Range) orders the bounds first: (2,3,1) -> 2, (0,3,1) -> 1, (5,3,1) -> 3, and for a right-way-round range it is the same as type 0: (5,0,1) -> 1, (-5,0,1) -> 0;
// (4) any other type (2, -1) and not-a-number in any input are flagged with no output; (5) infinite bounds are allowed: (7,-inf,inf) -> 7, (7,-inf,3) -> 3; (6) the defaults are Value 1, Min 0, Max 1, type 0 (result 1); (7) a list of values gives a list in order, exact to 1e-15; (8) .dflow save.
D8_EXTRA_TEST(Sq15FlowClampLimitsAValueToARange) {
  Chk(InPalette("Clamp", "Blender Geometry", "Utilities"), "Clamp is in the palette under Blender Geometry > Utilities");
  Chk(Palette("Clamp") && PortSignature(Palette("Clamp")->inputs) == "Value:Number:item, Min:Number:item, Max:Number:item, Clamp Type:Integer:item" && PortSignature(Palette("Clamp")->outputs) == "Result:Number:item", "Clamp: the ports, in order, with their kinds");
  Chk(Palette("Clamp") && PortSignature(Palette("Clamp")->inputs).rfind("Value:", 0) == 0, "the first input of Clamp is Value");
  struct Row { double v, lo, hi; int type; double want; };
  const Row rows[] = {
      {5, 0, 1, 0, 1}, {-5, 0, 1, 0, 0}, {0.5, 0, 1, 0, 0.5}, {0, 0, 1, 0, 0}, {1, 0, 1, 0, 1}, {3, -2, -1, 0, -1}, {-7.5, -2, 4, 0, -2}, {2.25, 2, 2, 0, 2}, {1e300, -1e300, 1e300, 0, 1e300},
      {2, 3, 1, 0, 1}, {0, 3, 1, 0, 1}, {5, 3, 1, 0, 1},
      {2, 3, 1, 1, 2}, {0, 3, 1, 1, 1}, {5, 3, 1, 1, 3}, {5, 0, 1, 1, 1}, {-5, 0, 1, 1, 0}, {0.25, 0, 1, 1, 0.25},
      {7, -HUGE_VAL, HUGE_VAL, 0, 7}, {7, -HUGE_VAL, 3, 0, 3}, {-7, 0, HUGE_VAL, 1, 0},
  };
  for (const Row& w : rows) {
    Rig r("Clamp");
    if (!r.node) { Chk(false, "Clamp can be added to a graph"); return; }
    const std::string name = "Clamp " + Join({w.v, w.lo, w.hi}) + " type " + std::to_string(w.type);
    r.Set(0, N(w.v)); r.Set(1, N(w.lo)); r.Set(2, N(w.hi)); r.Set(3, I(w.type));
    r.Solve();
    Chk(r.node->error.empty() && r.Item(0).kind == Kind::Number && Near(r.Num(0), w.want, 1e-15 * std::max(1.0, std::fabs(w.want))), name + ": " + Join({w.want}) + " (got " + Join({r.Num(0)}) + ")");
  }
  {
    Rig r("Clamp");
    r.Set(0, N(5)); r.Set(1, N(0)); r.Set(2, N(2)); r.Set(3, I(0));
    BothWays(r, "Clamp (5,0,2)", [&](Rig& x, const std::string& what) { Chk(Near(x.Num(0), 2, 1e-15), what + ": 2"); });
  }
  for (int type : {2, -1, 7}) {
    Rig r("Clamp");
    r.Set(3, I(type));
    r.Solve();
    Chk(FlaggedBl(r), "Clamp Type " + std::to_string(type) + " is flagged, no output");
  }
  for (int port = 0; port < 3; ++port) {
    Rig r("Clamp");
    r.Set(port, N(std::nan("")));
    r.Solve();
    Chk(FlaggedBl(r), "a NaN on input " + std::to_string(port) + " is flagged, no output");
  }
  {
    Rig d("Clamp");
    d.Solve();
    Chk(Near(d.Num(0), 1, 1e-15) && d.node->error.empty(), "the defaults: Value 1 in 0..1 gives 1");
    Rig l("Clamp");
    l.FeedNums(0, {-1, 0.25, 0.75, 2});
    l.Solve();
    Chk(SameNums(l.Numbers(0), {0, 0.25, 0.75, 1}, 1e-15), "a list -1, 0.25, 0.75, 2 in the default range gives 0, 0.25, 0.75, 1 in order");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-BLENDER-CENSUS-0385 Integer (Blender Geometry > Input): a constant whole number.
// Clauses: (1) the typed number is rounded to the nearest whole number, halves away from zero: 7 -> 7, 2.4 -> 2, 2.5 -> 3, 2.6 -> 3, -2.4 -> -2, -2.5 -> -3, -2.6 -> -3, 0.49999999999999994 -> 0 (the largest double below one half), 0.5 -> 1, -0.5 -> -1, 1e9 + 0.5 -> 1000000001;
// (2) the result is a whole number kind and stays within the 32-bit range: 2147483647 -> 2147483647, 2147483648 -> 2147483647, -2147483648 -> -2147483648, -2147483649 -> -2147483648, 1e10 -> 2147483647, -1e10 -> -2147483648;
// (3) infinity and not-a-number are flagged with no output; (4) the default is 0; (5) a list gives a list in order; (6) .dflow save.
D8_EXTRA_TEST(Sq15FlowIntegerNodeIsAConstantWholeNumber) {
  Chk(InPalette("Integer", "Blender Geometry", "Input"), "Integer is in the palette under Blender Geometry > Input");
  Chk(Palette("Integer") && PortSignature(Palette("Integer")->inputs) == "Integer:Integer:item" && PortSignature(Palette("Integer")->outputs) == "Integer:Integer:item", "Integer: the ports, in order, with their kinds");
  struct Row { double in; long long want; };
  const Row rows[] = {{7, 7}, {2.4, 2}, {2.5, 3}, {2.6, 3}, {-2.4, -2}, {-2.5, -3}, {-2.6, -3}, {0.49999999999999994, 0}, {0.5, 1}, {-0.5, -1}, {1e9 + 0.5, 1000000001}, {0, 0}, {-0.0, 0}, {1234567.0, 1234567},
                      {2147483647.0, 2147483647LL}, {2147483648.0, 2147483647LL}, {-2147483648.0, -2147483647LL - 1}, {-2147483649.0, -2147483647LL - 1}, {1e10, 2147483647LL}, {-1e10, -2147483647LL - 1}, {1e300, 2147483647LL}};
  for (const Row& w : rows) {
    Rig r("Integer");
    if (!r.node) { Chk(false, "Integer can be added to a graph"); return; }
    r.Set(0, N(w.in));
    BothWays(r, "Integer of " + Join({w.in}), [&](Rig& x, const std::string& what) {
      const Value v = x.Item(0);
      Chk(x.node->error.empty() && v.kind == Kind::Integer && v.num == static_cast<double>(w.want), what + ": " + std::to_string(w.want) + " (got " + Join({v.num}) + ")");
    });
  }
  for (double bad : {HUGE_VAL, -HUGE_VAL, std::nan("")}) {
    Rig r("Integer");
    r.Set(0, N(bad));
    r.Solve();
    Chk(FlaggedBl(r), "Integer of " + Join({bad}) + " is flagged, no output");
  }
  {
    Rig d("Integer");
    d.Solve();
    Chk(d.Item(0).kind == Kind::Integer && d.Num(0) == 0 && d.node->error.empty(), "nothing typed: 0");
    Rig l("Integer");
    l.FeedNums(0, {1.5, -1.5, 2.49, 3});
    l.Solve();
    Chk(SameNums(l.Numbers(0), {2, -2, 2, 3}, 0), "a list 1.5, -1.5, 2.49, 3 gives 2, -2, 2, 3 in order");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-BLENDER-CENSUS-0388 Value (Blender Geometry > Input): a constant number.
// Clauses: (1) the typed number passes on bit for bit, before and after the .dflow save and load: 1/3, 0.1, -0.0, 1e-300, 5e-324, 1.7976931348623157e308, 123456789.123456789, 2.5; (2) a whole number is widened (7 -> 7), true -> 1, false -> 0, and the output is a number;
// (3) text that is wholly a decimal number is read (' 2.5e3 ' -> 2500, '-0.125' -> -0.125) and other text ('12abc', '', '0x10', 'nan') is flagged with no output; (4) infinity and not-a-number are flagged; (5) a vector is not a number: flagged;
// (6) the default is 0.5; (7) a list gives a list in order.
D8_EXTRA_TEST(Sq15FlowValueNodeKeepsTheTypedNumberExactly) {
  Chk(InPalette("Value", "Blender Geometry", "Input"), "Value is in the palette under Blender Geometry > Input");
  Chk(Palette("Value") && PortSignature(Palette("Value")->inputs) == "Value:Number:item" && PortSignature(Palette("Value")->outputs) == "Value:Number:item", "Value: the ports, in order, with their kinds");
  for (double x : {1.0 / 3.0, 0.1, -0.0, 1e-300, 5e-324, 1.7976931348623157e308, 123456789.123456789, 2.5, -1.0 / 7.0}) {
    Rig r("Value");
    if (!r.node) { Chk(false, "Value can be added to a graph"); return; }
    r.Set(0, N(x));
    BothWays(r, "Value " + Join({x}), [&](Rig& y, const std::string& what) {
      const Value v = y.Item(0);
      Chk(y.node->error.empty() && v.kind == Kind::Number && SameBits(v.num, x), what + ": the same double, bit for bit (got " + Join({v.num}) + ")");
    });
  }
  {
    Rig a("Value"); a.Set(0, I(7)); a.Solve();
    Chk(a.Item(0).kind == Kind::Number && a.Num(0) == 7, "a whole number 7 gives the number 7");
    Rig t("Value"); t.Set(0, B(true)); t.Solve();
    Rig f("Value"); f.Set(0, B(false)); f.Solve();
    Chk(t.Num(0) == 1 && f.Num(0) == 0 && f.node->error.empty(), "true gives 1 and false gives 0");
    Rig x("Value"); x.Set(0, T(" 2.5e3 ")); x.Solve();
    Chk(x.node->error.empty() && x.Num(0) == 2500, "the text ' 2.5e3 ' is read as 2500");
    Rig y("Value"); y.Set(0, T("-0.125")); y.Solve();
    Chk(y.node->error.empty() && y.Num(0) == -0.125, "the text '-0.125' is read as -0.125");
    for (const char* bad : {"12abc", "", "0x10", "nan", "inf"}) {
      Rig r("Value"); r.Set(0, T(bad)); r.Solve();
      Chk(FlaggedBl(r), std::string("the text '") + bad + "' is flagged, no output");
    }
    for (double bad : {HUGE_VAL, -HUGE_VAL, std::nan("")}) {
      Rig r("Value"); r.Set(0, N(bad)); r.Solve();
      Chk(FlaggedBl(r), "the number " + Join({bad}) + " is flagged, no output");
    }
    Rig v("Value"); v.Set(0, V(3, 4, 0)); v.Solve();
    Chk(FlaggedBl(v), "a vector is not a number: flagged");
    Rig d("Value"); d.Solve();
    Chk(d.Item(0).kind == Kind::Number && d.Num(0) == 0.5, "nothing typed: 0.5");
    Rig l("Value"); l.FeedNums(0, {1.0 / 3.0, -2, 8});
    l.Solve();
    const std::vector<Value> out = l.Items(0);
    Chk(out.size() == 3 && SameBits(out[0].num, 1.0 / 3.0) && out[1].num == -2 && out[2].num == 8, "a list 1/3, -2, 8 gives 1/3, -2, 8 in order");
  }
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
