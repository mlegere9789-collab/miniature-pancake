// Squad "flow", wave 26, utility maths components: Map Range, Mix, Vector Math, Similarity and Larger Than.
// Each test builds a real Flow graph around the component, solves it headlessly, saves it to .dflow text, reloads and solves again. Every expected value is a closed form
// (a range mapping, a smoothstep polynomial, a blend formula, a vector identity) worked by hand in the comment next to it; nothing is read back from the component under test.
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
const double kPi = 3.14159265358979323846;

// ---------------------------------------------------------------------------------------------------------------------
// Map Range. Clauses: (1) ports Value, From Min, From Max, To Min, To Max, Steps, Mode, Clamp in; Result out; (2) Linear: v = 2.5 on 0..10 to 100..200 is 125, the ends and the middle map to 100, 200, 150; (3) Clamp on holds the result between To Min and To Max for a value
// outside the range (-5 gives 100, 15 gives 200) and off lets it run (50, 250); (4) a reversed From range (10..0: 2.5 gives 75) and a reversed To range (200..100: 2.5 on 0..10 gives 175, and 15 clamps to 100, -5 to 200) work; negative ranges
// ((-3) from -10..10 to -1..1 is -0.3); (5) Stepped with Steps n gives floor(t (n+1)) / n: Steps 3 on 0..1 to 0..9: 0.25 gives 3 and 0.2499 gives 0 (boundary inclusive), 0.5 gives 6, 0.75 gives 9, 0.74 gives 6, 1.0 gives 12 held to 9 with
// Clamp and 12 without, a value below the range gives -3 without Clamp and 0 with; Steps 0 gives To Min; Steps 1 gives 1 from t = 0.5 and 0 below; (6) Smooth Step 3t^2-2t^3 and Smoother Step 6t^5-15t^4+10t^3 of the clamped t: at 0, 0.25, 0.5, 0.75, 1 (1.25 / 4 / 6.75 / 8 and 0.828125 / 4 /
// 7.171875 / 8 on 0..8), and t outside 0..1 held to the ends even with Clamp off; (7) From Min = From Max gives To Min in every mode; (8) defaults: range 0..1 to 0..1, Steps 4, Mode 0, Clamp on, Value 1; (9) a NaN or infinite number, a Mode outside 0..3, Steps negative
// or fractional are flagged with no output; (10) the same after .dflow save and load.
D8_EXTRA_TEST(Sq26FlowMapRangeModes) {
  Chk(InPalette("Map Range", "Blender Geometry", "Utilities"), "Map Range is in the palette under Blender Geometry > Utilities");
  Chk(Palette("Map Range") && PortSignature(Palette("Map Range")->inputs) == "Value:Number:item, From Min:Number:item, From Max:Number:item, To Min:Number:item, To Max:Number:item, Steps:Integer:item, Mode:Integer:item, Clamp:Boolean:item" &&
          PortSignature(Palette("Map Range")->outputs) == "Result:Number:item",
      "Map Range: ports in order");
  auto make = [&](const std::vector<double>& vals, double f0, double f1, double t0, double t1, int steps, int mode, bool clamp) {
    auto r = std::make_unique<Rig>("Map Range");
    r->FeedNums(0, vals);
    r->FeedNums(1, {f0});
    r->FeedNums(2, {f1});
    r->FeedNums(3, {t0});
    r->FeedNums(4, {t1});
    r->FeedList(5, {I(steps)});
    r->FeedList(6, {I(mode)});
    r->FeedList(7, {B(clamp)});
    return r;
  };
  struct Case { const char* name; std::vector<double> v; double f0, f1, t0, t1; int steps, mode; bool clamp; std::vector<double> want; };
  const Case cases[] = {
      {"linear 0..10 to 100..200", {2.5, 0, 10, 5}, 0, 10, 100, 200, 4, 0, true, {125, 100, 200, 150}},
      {"linear outside, clamp on", {-5, 15}, 0, 10, 100, 200, 4, 0, true, {100, 200}},
      {"linear outside, clamp off", {-5, 15}, 0, 10, 100, 200, 4, 0, false, {50, 250}},
      {"reversed from range", {2.5, 10, 0}, 10, 0, 0, 100, 4, 0, true, {75, 0, 100}},
      {"reversed to range", {2.5, 0, 10}, 0, 10, 200, 100, 4, 0, true, {175, 200, 100}},
      {"reversed to range, outside, clamp on", {15, -5}, 0, 10, 200, 100, 4, 0, true, {100, 200}},
      {"reversed to range, outside, clamp off", {15, -5}, 0, 10, 200, 100, 4, 0, false, {50, 250}},
      {"negative ranges", {-3, 0}, -10, 10, -1, 1, 4, 0, true, {-0.3, 0}},
      {"stepped, 3 steps", {0.25, 0.2499, 0.5, 0.75, 0.74, 0}, 0, 1, 0, 9, 3, 1, true, {3, 0, 6, 9, 6, 0}},
      {"stepped, top and below, clamp on", {1.0, -0.1}, 0, 1, 0, 9, 3, 1, true, {9, 0}},
      {"stepped, top and below, clamp off", {1.0, -0.1}, 0, 1, 0, 9, 3, 1, false, {12, -3}},
      {"stepped, 0 steps gives To Min", {0.7, 0.2}, 0, 1, 5, 9, 0, 1, true, {5, 5}},
      {"stepped, 1 step", {0.5, 0.49}, 0, 1, 0, 1, 1, 1, true, {1, 0}},
      {"stepped, reversed from range", {0.25}, 1, 0, 0, 9, 3, 1, true, {9}},
      {"smooth step", {0, 0.25, 0.5, 0.75, 1, 1.5, -0.5}, 0, 1, 0, 8, 4, 2, false, {0, 1.25, 4, 6.75, 8, 8, 0}},
      {"smoother step", {0, 0.25, 0.5, 0.75, 1, 1.5, -0.5}, 0, 1, 0, 8, 4, 3, false, {0, 0.828125, 4, 7.171875, 8, 8, 0}},
      {"equal from bounds, linear", {5, -2}, 3, 3, 7, 9, 4, 0, true, {7, 7}},
      {"equal from bounds, stepped", {5}, 3, 3, 7, 9, 4, 1, true, {7}},
      {"equal from bounds, smooth", {5}, 3, 3, 7, 9, 4, 2, true, {7}},
      {"equal from bounds, smoother", {5}, 3, 3, 7, 9, 4, 3, true, {7}},
  };
  for (const Case& cs : cases) {
    auto r = make(cs.v, cs.f0, cs.f1, cs.t0, cs.t1, cs.steps, cs.mode, cs.clamp);
    BothWays(*r, std::string("Map Range ") + cs.name, [&](Rig& x, const std::string& what) {
      Chk(x.node->error.empty() && SameNums(x.Numbers(0), cs.want, 1e-12), what + ": " + Join(cs.want) + " (got " + Join(x.Numbers(0)) + ")");
    });
  }
  {  // defaults: range 0..1 to 0..1, Steps 4, Mode linear, Clamp on, Value 1
    Rig a("Map Range");
    a.Solve();
    Chk(a.node->error.empty() && Near(a.Num(0), 1.0, 1e-12), "Map Range: the default Value 1 on the default ranges gives 1");
    Rig b("Map Range");
    b.Set(0, N(0.25));
    b.Set(4, N(10));
    b.Solve();
    Chk(Near(b.Num(0), 2.5, 1e-12), "Map Range: the default from range is 0..1 and the default To Min is 0 (0.25 to 0..10 gives 2.5)");
    Rig c("Map Range");
    c.Set(0, N(2));
    c.Solve();
    Chk(Near(c.Num(0), 1.0, 1e-12), "Map Range: Clamp is on by default (2 on 0..1 gives 1)");
    Rig s("Map Range");
    s.Set(0, N(0.3));
    s.Set(6, I(1));
    s.Solve();
    Chk(Near(s.Num(0), 0.25, 1e-12), "Map Range: the default Steps is 4 (0.3 stepped gives floor(1.5) / 4 = 0.25)");
    Rig m("Map Range");
    m.Set(0, N(0.25));
    m.Solve();
    Chk(Near(m.Num(0), 0.25, 1e-12), "Map Range: the default Mode is linear (0.25 gives 0.25, not 0.15625)");
  }
  {  // refused
    struct Bad { const char* name; double v, f0, f1, t0, t1; double steps, mode; };
    const double nan = std::nan(""), inf = 1.0 / 0.0 * 1.0;
    const Bad bad[] = {{"NaN value", nan, 0, 1, 0, 1, 4, 0}, {"infinite from min", 0.5, inf, 1, 0, 1, 4, 0}, {"NaN to max", 0.5, 0, 1, 0, nan, 4, 0}, {"mode 4", 0.5, 0, 1, 0, 1, 4, 4},
                       {"mode -1", 0.5, 0, 1, 0, 1, 4, -1}, {"negative steps", 0.5, 0, 1, 0, 1, -1, 1}, {"fractional steps", 0.5, 0, 1, 0, 1, 2.5, 1}};
    for (const Bad& b : bad) {
      Rig r("Map Range");
      r.FeedNums(0, {b.v}); r.FeedNums(1, {b.f0}); r.FeedNums(2, {b.f1}); r.FeedNums(3, {b.t0}); r.FeedNums(4, {b.t1}); r.FeedNums(5, {b.steps}); r.FeedNums(6, {b.mode});
      r.Solve();
      Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0, std::string("Map Range refuses ") + b.name);
    }
    for (int port : {0, 1, 4, 5, 6}) {  // text where a number is needed
      Rig r("Map Range");
      r.FeedList(port, {T("abc")});
      r.Solve();
      Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0, "Map Range refuses text on input " + std::to_string(port));
    }
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Mix. Clauses: (1) ports Factor (0.5), A, B, Mode, Clamp Factor (on), Clamp Result (off) in; Result out; (2) numbers: result = A (1-f) + B f: 10 and 20 at f = 0.25 gives 12.5, f 0 gives 10, f 1 gives 20, the default f gives 15; Clamp Factor on holds f to 0..1 (1.5 gives 20, -0.5 gives 10) and off
// lets it run (25 and 5); (3) vectors per component: (1,2,3) and (5,-6,7) at f = 0.25 give (2,0,4), at f = 2 without the clamp (9,-14,11); (4) colours A = (0.75, 0.5, 0.25, 1) and B = (0.5, 0.25, 0.5, 0.5) at f = 1: Mix (0.5,0.25,0.5), Darken (min) (0.5,0.25,0.25), Multiply
// (0.375,0.125,0.125), Lighten (0.75,0.5,0.5), Screen 1-(1-a)(1-b) (0.875,0.625,0.625), Add (1.25,0.75,0.75), Subtract (0.25,0.25,-0.25), Difference (0.25,0.25,0.25), Divide (1.5,2,0.5), Overlay (0.75,0.25,0.25), Exclusion a+b-2ab (0.5,0.5,0.5), alpha 0.5 at f = 1
// and 1 at f = 0; Divide by a channel of 0 keeps a; Multiply at f = 0.5 is the average of A and A.B: (0.5625,0.3125,0.1875) with alpha 0.75; Clamp Result holds Add to (1,0.75,0.75) and Subtract to (0.25,0.25,0); (5) Mode other than 0 on numbers or vectors, a Mode outside 0..10, A and B of different kinds, text,
// a NaN factor are flagged with no output; (6) the same after .dflow save and load.
D8_EXTRA_TEST(Sq26FlowMixBlendsNumbersVectorsColours) {
  Chk(InPalette("Mix", "Blender Geometry", "Utilities"), "Mix is in the palette under Blender Geometry > Utilities");
  Chk(Palette("Mix") && PortSignature(Palette("Mix")->inputs) == "Factor:Number:item, A:Any:item, B:Any:item, Mode:Integer:item, Clamp Factor:Boolean:item, Clamp Result:Boolean:item" && PortSignature(Palette("Mix")->outputs) == "Result:Any:item",
      "Mix: ports in order");
  auto make = [&](const std::vector<double>& f, const Value& a, const Value& b, int mode, bool cf, bool cr) {
    auto r = std::make_unique<Rig>("Mix");
    r->FeedNums(0, f);
    r->FeedList(1, {a});
    r->FeedList(2, {b});
    r->FeedList(3, {I(mode)});
    r->FeedList(4, {B(cf)});
    r->FeedList(5, {B(cr)});
    return r;
  };
  struct NumCase { const char* name; std::vector<double> f; bool clamp; std::vector<double> want; };
  const NumCase nums[] = {{"numbers, plain", {0.25, 0, 1, 0.5}, true, {12.5, 10, 20, 15}}, {"numbers, factor clamped", {1.5, -0.5}, true, {20, 10}}, {"numbers, factor free", {1.5, -0.5}, false, {25, 5}}};
  for (const NumCase& nc : nums) {
    auto r = make(nc.f, N(10), N(20), 0, nc.clamp, false);
    BothWays(*r, std::string("Mix ") + nc.name, [&](Rig& x, const std::string& what) {
      Chk(x.node->error.empty() && SameNums(x.Numbers(0), nc.want, 1e-12), what + ": " + Join(nc.want) + " (got " + Join(x.Numbers(0)) + ")");
    });
  }
  {
    Rig d("Mix");
    d.Set(1, N(10));
    d.Set(2, N(20));
    d.Solve();
    Chk(d.node->error.empty() && Near(d.Num(0), 15, 1e-12), "Mix: the default factor is 0.5");
  }
  {  // the defaults of the two clamps: Clamp Factor on, Clamp Result off
    Rig f("Mix");
    f.Set(0, N(1.5));
    f.Set(1, N(10));
    f.Set(2, N(20));
    f.Solve();
    Chk(f.node->error.empty() && Near(f.Num(0), 20.0, 1e-12), "Mix: Clamp Factor is on by default (factor 1.5 gives B)");
    Rig c("Mix");
    c.Set(0, N(1));
    c.Set(1, Value::ColourV(Colour{0.75f, 0.5f, 0.25f, 1.f}));
    c.Set(2, Value::ColourV(Colour{0.5f, 0.25f, 0.5f, 0.5f}));
    c.Set(3, I(5));
    c.Solve();
    Chk(c.node->error.empty() && Near(c.Item(0).colour.r, 1.25, 1e-6), "Mix: Clamp Result is off by default (Add gives 1.25)");
  }
  {  // Overlay with a second pair, A = (0.25, 0.75, 0.5) and B = (0.75, 0.25, 0.25): 2ab = 0.375; 1 - 2 (1-a)(1-b) = 1 - 2 (0.25)(0.75) = 0.625; a = 0.5 is not below 0.5: 1 - 2 (0.5)(0.75) = 0.25
    auto r = make({1}, Value::ColourV(Colour{0.25f, 0.75f, 0.5f, 1.f}), Value::ColourV(Colour{0.75f, 0.25f, 0.25f, 1.f}), 9, true, false);
    r->Solve();
    Chk(Near(r->Item(0).colour.r, 0.375, 1e-6) && Near(r->Item(0).colour.g, 0.625, 1e-6) && Near(r->Item(0).colour.b, 0.25, 1e-6), "Mix colour Overlay: the test is on the A channel, (0.375, 0.625, 0.25)");
  }
  {  // vectors
    auto r = make({0.25}, V(1, 2, 3), V(5, -6, 7), 0, true, false);
    BothWays(*r, "Mix vectors at 0.25", [&](Rig& x, const std::string& what) {
      const Value v = x.Item(0);
      Chk(v.kind == Kind::Vector && Near(v.point.x, 2, 1e-12) && Near(v.point.y, 0, 1e-12) && Near(v.point.z, 4, 1e-12), what + ": (2, 0, 4)");
    });
    auto f = make({2}, V(1, 2, 3), V(5, -6, 7), 0, false, false);
    f->Solve();
    const Value v = f->Item(0);
    Chk(v.kind == Kind::Vector && Near(v.point.x, 9, 1e-12) && Near(v.point.y, -14, 1e-12) && Near(v.point.z, 11, 1e-12), "Mix vectors: a free factor of 2 gives (9, -14, 11)");
    auto g = make({2}, V(1, 2, 3), V(5, -6, 7), 0, true, false);
    g->Solve();
    Chk(Near(g->Item(0).point.x, 5, 1e-12) && Near(g->Item(0).point.y, -6, 1e-12) && Near(g->Item(0).point.z, 7, 1e-12), "Mix vectors: the clamped factor of 2 is 1, so the result is B");
  }
  {  // colours
    const Value ca = Value::ColourV(Colour{0.75f, 0.5f, 0.25f, 1.f}), cb = Value::ColourV(Colour{0.5f, 0.25f, 0.5f, 0.5f});
    struct Mode { const char* name; int mode; double want[3]; };
    const Mode modes[] = {{"Mix", 0, {0.5, 0.25, 0.5}}, {"Darken", 1, {0.5, 0.25, 0.25}}, {"Multiply", 2, {0.375, 0.125, 0.125}}, {"Lighten", 3, {0.75, 0.5, 0.5}}, {"Screen", 4, {0.875, 0.625, 0.625}},
                          {"Add", 5, {1.25, 0.75, 0.75}}, {"Subtract", 6, {0.25, 0.25, -0.25}}, {"Difference", 7, {0.25, 0.25, 0.25}}, {"Divide", 8, {1.5, 2.0, 0.5}}, {"Overlay", 9, {0.75, 0.25, 0.25}},
                          {"Exclusion", 10, {0.5, 0.5, 0.5}}};
    for (const Mode& m : modes) {
      auto r = make({1}, ca, cb, m.mode, true, false);
      BothWays(*r, std::string("Mix colour ") + m.name, [&](Rig& x, const std::string& what) {
        const Value v = x.Item(0);
        Chk(v.kind == Kind::Colour && Near(v.colour.r, m.want[0], 1e-6) && Near(v.colour.g, m.want[1], 1e-6) && Near(v.colour.b, m.want[2], 1e-6) && Near(v.colour.a, 0.5, 1e-6),
            what + ": (" + F(m.want[0]) + ", " + F(m.want[1]) + ", " + F(m.want[2]) + ") alpha 0.5 (got " + F(v.colour.r) + ", " + F(v.colour.g) + ", " + F(v.colour.b) + ", " + F(v.colour.a) + ")");
      });
    }
    auto zero = make({1}, ca, Value::ColourV(Colour{0.f, 0.25f, 0.5f, 1.f}), 8, true, false);
    zero->Solve();
    Chk(Near(zero->Item(0).colour.r, 0.75, 1e-6) && Near(zero->Item(0).colour.g, 2.0, 1e-6), "Mix colour Divide: a channel of B equal to 0 keeps the channel of A, others divide");
    auto f0 = make({0}, ca, cb, 2, true, false);
    f0->Solve();
    Chk(Near(f0->Item(0).colour.r, 0.75, 1e-6) && Near(f0->Item(0).colour.g, 0.5, 1e-6) && Near(f0->Item(0).colour.b, 0.25, 1e-6) && Near(f0->Item(0).colour.a, 1.0, 1e-6), "Mix colour: factor 0 gives A, alpha 1");
    auto half = make({0.5}, ca, cb, 2, true, false);
    half->Solve();
    Chk(Near(half->Item(0).colour.r, 0.5625, 1e-6) && Near(half->Item(0).colour.g, 0.3125, 1e-6) && Near(half->Item(0).colour.b, 0.1875, 1e-6) && Near(half->Item(0).colour.a, 0.75, 1e-6),
        "Mix colour Multiply at factor 0.5 is the average of A and A.B, alpha 0.75");
    auto addc = make({1}, ca, cb, 5, true, true);
    addc->Solve();
    Chk(Near(addc->Item(0).colour.r, 1.0, 1e-6) && Near(addc->Item(0).colour.g, 0.75, 1e-6) && Near(addc->Item(0).colour.b, 0.75, 1e-6), "Mix colour Add with Clamp Result: (1, 0.75, 0.75)");
    auto sub = make({1}, ca, cb, 6, true, true);
    sub->Solve();
    Chk(Near(sub->Item(0).colour.r, 0.25, 1e-6) && Near(sub->Item(0).colour.g, 0.25, 1e-6) && Near(sub->Item(0).colour.b, 0.0, 1e-6), "Mix colour Subtract with Clamp Result: (0.25, 0.25, 0)");
    auto sub_free = make({1}, ca, cb, 6, true, false);
    sub_free->Solve();
    Chk(Near(sub_free->Item(0).colour.b, -0.25, 1e-6), "Mix colour: the result is not clamped by default");
  }
  {  // refused
    const Value ca = Value::ColourV(Colour{0.75f, 0.5f, 0.25f, 1.f});
    struct Bad { const char* name; std::unique_ptr<Rig> r; };
    std::vector<Bad> bad;
    bad.push_back({"mode 1 on numbers", make({0.5}, N(1), N(2), 1, true, false)});
    bad.push_back({"mode 2 on vectors", make({0.5}, V(1, 2, 3), V(1, 2, 3), 2, true, false)});
    bad.push_back({"mode 11", make({0.5}, ca, ca, 11, true, false)});
    bad.push_back({"mode -1", make({0.5}, ca, ca, -1, true, false)});
    bad.push_back({"number and vector", make({0.5}, N(1), V(1, 2, 3), 0, true, false)});
    bad.push_back({"text", make({0.5}, T("a"), T("b"), 0, true, false)});
    bad.push_back({"NaN factor", make({std::nan("")}, N(1), N(2), 0, true, false)});
    {
      auto t = std::make_unique<Rig>("Mix");
      t->FeedList(0, {T("x")});
      t->FeedList(1, {N(1)});
      t->FeedList(2, {N(2)});
      bad.push_back({"text for the factor", std::move(t)});
      auto m = std::make_unique<Rig>("Mix");
      m->FeedList(1, {N(1)});
      m->FeedList(2, {N(2)});
      m->FeedList(3, {T("x")});
      bad.push_back({"text for the mode", std::move(m)});
    }
    for (Bad& b : bad) {
      b.r->Solve();
      Chk(!b.r->node->error.empty() && b.r->Out(0).ItemCount() == 0, std::string("Mix refuses ") + b.name);
    }
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Vector Math. Clauses: (1) ports Operation, A, B, C, Scale in; Vector and Value out, each operation fills only the output of its kind; (2) hand-worked values for the 26 operations: Add (1,2,3)+(4,-5,6)=(5,-3,9), Subtract (-3,7,-3), Multiply (4,-10,18), Divide (1,2,3)/(4,0,-2) = (0.25,0,-1.5)
// (a zero divisor component gives 0), Cross (27,6,-13), Project (1,2,3) onto (1,1,0) = (1.5,1.5,0) and onto zero = 0, Reflect (1,2,3) in the normal (0,0,3) = (1,2,-3) and (2,0,0) in (1,1,0) = (0,-2,0), zero normal keeps A, Dot 12, Distance (1,2,3)-(4,6,3) = 5, Length (2,3,6) = 7, Scale (1,-2,3) x 2.5 = (2.5,-5,7.5),
// Normalize (0,3,4) = (0,0.6,0.8) and zero stays zero, Absolute, Minimum, Maximum, Floor (-1.5,2.5,0.2) = (-2,2,0), Ceiling (-1,3,1), Fraction (-1.5,2.25,-0.25) = (0.5,0.25,0.75), Modulo (7,-7,5.5) by (3,3,0) = (1,-1,0), Wrap (5,-1,3.5) into [(0,0,1),(3,3,2)) = (2,2,1.5) with the upper end
// wrapping to the lower end (3 into [0,3) is 0) and an equal pair giving B, Snap (7.3,-1.2,5) by (2,0.5,0) = (6,-1.5,0), Sine/Cosine/Tangent at the angles 0, pi/2, pi and pi/4, Multiply Add (11,18,27), Faceforward (A when C.B < 0, else -A, 0 gives -A); (3) a C below B in Wrap, an Operation outside 0..25 or fractional,
// a non-finite vector are flagged with no output; (4) Scale defaults to 1; (5) the same after .dflow save and load.
D8_EXTRA_TEST(Sq26FlowVectorMathOperations) {
  Chk(InPalette("Vector Math", "Blender Geometry", "Utilities"), "Vector Math is in the palette under Blender Geometry > Utilities");
  Chk(Palette("Vector Math") && PortSignature(Palette("Vector Math")->inputs) == "Operation:Integer:item, A:Vector:item, B:Vector:item, C:Vector:item, Scale:Number:item" && PortSignature(Palette("Vector Math")->outputs) == "Vector:Vector:item, Value:Number:item",
      "Vector Math: ports in order");
  struct Op { int op; const char* name; Vector3d a, b, c; double scale; bool scalar; Vector3d vec; double num; };
  const double s2 = std::sqrt(2.0);
  const Vector3d Z(0, 0, 0);
  const Op ops[] = {
      {0, "Add", Vector3d(1, 2, 3), Vector3d(4, -5, 6), Z, 1, false, Vector3d(5, -3, 9), 0},
      {1, "Subtract", Vector3d(1, 2, 3), Vector3d(4, -5, 6), Z, 1, false, Vector3d(-3, 7, -3), 0},
      {2, "Multiply", Vector3d(1, 2, 3), Vector3d(4, -5, 6), Z, 1, false, Vector3d(4, -10, 18), 0},
      {3, "Divide", Vector3d(1, 2, 3), Vector3d(4, 0, -2), Z, 1, false, Vector3d(0.25, 0, -1.5), 0},
      {4, "Cross", Vector3d(1, 2, 3), Vector3d(4, -5, 6), Z, 1, false, Vector3d(27, 6, -13), 0},
      {5, "Project", Vector3d(1, 2, 3), Vector3d(1, 1, 0), Z, 1, false, Vector3d(1.5, 1.5, 0), 0},
      {5, "Project onto zero", Vector3d(1, 2, 3), Z, Z, 1, false, Vector3d(0, 0, 0), 0},
      {6, "Reflect in z", Vector3d(1, 2, 3), Vector3d(0, 0, 3), Z, 1, false, Vector3d(1, 2, -3), 0},
      {6, "Reflect in a diagonal", Vector3d(2, 0, 0), Vector3d(1, 1, 0), Z, 1, false, Vector3d(0, -2, 0), 0},
      {6, "Reflect in zero", Vector3d(2, 5, 7), Z, Z, 1, false, Vector3d(2, 5, 7), 0},
      {7, "Dot", Vector3d(1, 2, 3), Vector3d(4, -5, 6), Z, 1, true, Z, 12},
      {8, "Distance", Vector3d(1, 2, 3), Vector3d(4, 6, 3), Z, 1, true, Z, 5},
      {9, "Length", Vector3d(2, 3, 6), Vector3d(9, 9, 9), Z, 1, true, Z, 7},
      {10, "Scale", Vector3d(1, -2, 3), Z, Z, 2.5, false, Vector3d(2.5, -5, 7.5), 0},
      {11, "Normalize", Vector3d(0, 3, 4), Z, Z, 1, false, Vector3d(0, 0.6, 0.8), 0},
      {11, "Normalize zero", Z, Z, Z, 1, false, Vector3d(0, 0, 0), 0},
      {12, "Absolute", Vector3d(-1, 2, -3), Z, Z, 1, false, Vector3d(1, 2, 3), 0},
      {13, "Minimum", Vector3d(1, 5, -3), Vector3d(2, 4, -6), Z, 1, false, Vector3d(1, 4, -6), 0},
      {14, "Maximum", Vector3d(1, 5, -3), Vector3d(2, 4, -6), Z, 1, false, Vector3d(2, 5, -3), 0},
      {15, "Floor", Vector3d(-1.5, 2.5, 0.2), Z, Z, 1, false, Vector3d(-2, 2, 0), 0},
      {16, "Ceiling", Vector3d(-1.5, 2.5, 0.2), Z, Z, 1, false, Vector3d(-1, 3, 1), 0},
      {17, "Fraction", Vector3d(-1.5, 2.25, -0.25), Z, Z, 1, false, Vector3d(0.5, 0.25, 0.75), 0},
      {18, "Modulo", Vector3d(7, -7, 5.5), Vector3d(3, 3, 0), Z, 1, false, Vector3d(1, -1, 0), 0},
      {19, "Wrap", Vector3d(5, -1, 3.5), Vector3d(0, 0, 1), Vector3d(3, 3, 2), 1, false, Vector3d(2, 2, 1.5), 0},
      {19, "Wrap at the upper end", Vector3d(3, 6, 2), Vector3d(0, 0, 1), Vector3d(3, 3, 2), 1, false, Vector3d(0, 0, 1), 0},
      {19, "Wrap with equal bounds", Vector3d(5, 6, 7), Vector3d(1, 2, 3), Vector3d(1, 2, 3), 1, false, Vector3d(1, 2, 3), 0},
      {20, "Snap", Vector3d(7.3, -1.2, 5), Vector3d(2, 0.5, 0), Z, 1, false, Vector3d(6, -1.5, 0), 0},
      {21, "Sine", Vector3d(0, kPi / 2, kPi), Z, Z, 1, false, Vector3d(0, 1, 0), 0},
      {22, "Cosine", Vector3d(0, kPi / 2, kPi), Z, Z, 1, false, Vector3d(1, 0, -1), 0},
      {23, "Tangent", Vector3d(0, kPi / 4, -kPi / 4), Z, Z, 1, false, Vector3d(0, 1, -1), 0},
      {24, "Multiply Add", Vector3d(1, 2, 3), Vector3d(4, 5, 6), Vector3d(7, 8, 9), 1, false, Vector3d(11, 18, 27), 0},
      {25, "Faceforward keeps A", Vector3d(1, 2, 3), Vector3d(0, 0, -1), Vector3d(0, 0, 1), 1, false, Vector3d(1, 2, 3), 0},
      {25, "Faceforward flips A", Vector3d(1, 2, 3), Vector3d(0, 0, 1), Vector3d(0, 0, 1), 1, false, Vector3d(-1, -2, -3), 0},
      {25, "Faceforward at zero", Vector3d(1, 2, 3), Vector3d(1, 0, 0), Vector3d(0, 1, 0), 1, false, Vector3d(-1, -2, -3), 0},
  };
  (void)s2;
  for (const Op& o : ops) {
    auto r = std::make_unique<Rig>("Vector Math");
    r->FeedList(0, {I(o.op)});
    r->FeedList(1, {V(o.a.x, o.a.y, o.a.z)});
    r->FeedList(2, {V(o.b.x, o.b.y, o.b.z)});
    r->FeedList(3, {V(o.c.x, o.c.y, o.c.z)});
    r->FeedNums(4, {o.scale});
    BothWays(*r, std::string("Vector Math ") + o.name, [&](Rig& x, const std::string& what) {
      Chk(x.node->error.empty(), what + ": no error (" + x.node->error + ")");
      if (o.scalar) {
        Chk(x.Out(0).ItemCount() == 0 && x.Out(1).ItemCount() == 1 && Near(x.Num(1), o.num, 1e-12), what + ": Value " + F(o.num) + " (got " + F(x.Num(1)) + "), no vector output");
      } else {
        const Value v = x.Item(0);
        Chk(x.Out(1).ItemCount() == 0 && v.kind == Kind::Vector && Near(v.point.x, o.vec.x, 1e-12) && Near(v.point.y, o.vec.y, 1e-12) && Near(v.point.z, o.vec.z, 1e-12),
            what + ": (" + F(o.vec.x) + ", " + F(o.vec.y) + ", " + F(o.vec.z) + ") (got " + F(v.point.x) + ", " + F(v.point.y) + ", " + F(v.point.z) + "), no value output");
      }
    });
  }
  {  // Scale defaults to 1
    Rig r("Vector Math");
    r.Set(0, I(10));
    r.Set(1, V(1, -2, 3));
    r.Solve();
    Chk(Near(r.Item(0).point.x, 1, 1e-12) && Near(r.Item(0).point.y, -2, 1e-12) && Near(r.Item(0).point.z, 3, 1e-12), "Vector Math: the default Scale is 1");
  }
  {  // refused
    struct Bad { const char* name; double op; Vector3d a, b, c; };
    const double nan = std::nan("");
    const Bad bad[] = {{"wrap with C below B", 19, Vector3d(1, 1, 1), Vector3d(0, 0, 0), Vector3d(3, -1, 3)}, {"operation 26", 26, Vector3d(1, 1, 1), Z, Z}, {"operation -1", -1, Vector3d(1, 1, 1), Z, Z},
                       {"operation 1.5", 1.5, Vector3d(1, 1, 1), Z, Z}, {"NaN in A", 0, Vector3d(nan, 1, 1), Z, Z}, {"infinite in B", 0, Z, Vector3d(1, 1.0 / 0.0 * 1.0, 1), Z}};
    for (const Bad& b : bad) {
      Rig r("Vector Math");
      r.FeedNums(0, {b.op});
      r.FeedList(1, {V(b.a.x, b.a.y, b.a.z)});
      r.FeedList(2, {V(b.b.x, b.b.y, b.b.z)});
      r.FeedList(3, {V(b.c.x, b.c.y, b.c.z)});
      r.Solve();
      Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0 && r.Out(1).ItemCount() == 0, std::string("Vector Math refuses ") + b.name);
    }
    for (int port : {0, 1, 2, 3, 4}) {  // text where a number or a vector is needed
      Rig r("Vector Math");
      r.FeedList(port, {T("abc")});
      r.Solve();
      Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0 && r.Out(1).ItemCount() == 0, "Vector Math refuses text on input " + std::to_string(port));
    }
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Similarity. Clauses: (1) ports A, B, Threshold (default 1) in; Similar (boolean) and Difference (number) out; (2) Difference = 100 |A-B| / max(|A|,|B|): 8 and 7 give 12.5 in either order and for -8 and -7; 0 and 0 give 0; 0 and 5 give 100; 100 and 50 give 50; -8 and 8 give 200; (3) Similar is true when Difference
// is no more than Threshold, boundary included (8 and 7: true at 12.5, false at 12.4; 100 and 50 true at 50, false at 49.9; 0 and 5 true at 100, false at 99.9); the default Threshold 1 accepts 100 and 99 (difference exactly 1) and 100 and 99.5 and rejects 100 and 98.5; (4) a negative Threshold and a NaN or infinite
// input are flagged with no output; (5) the same after .dflow save and load.
D8_EXTRA_TEST(Sq26FlowSimilarityByPercentage) {
  Chk(InPalette("Similarity", "Maths", "Operators"), "Similarity is in the palette under Maths > Operators");
  Chk(Palette("Similarity") && PortSignature(Palette("Similarity")->inputs) == "A:Number:item, B:Number:item, Threshold:Number:item" && PortSignature(Palette("Similarity")->outputs) == "Similar:Boolean:item, Difference:Number:item", "Similarity: ports in order");
  struct Case { double a, b, t; bool similar; double diff; };
  const Case cases[] = {{8, 7, 12.5, true, 12.5}, {8, 7, 12.4, false, 12.5}, {7, 8, 12.5, true, 12.5}, {-8, -7, 12.5, true, 12.5}, {-8, -7, 12.4, false, 12.5}, {0, 0, 0, true, 0}, {0, 5, 100, true, 100}, {0, 5, 99.9, false, 100},
                        {5, 0, 99.9, false, 100}, {100, 50, 50, true, 50}, {100, 50, 49.9, false, 50}, {-8, 8, 100, false, 200}, {-8, 8, 200, true, 200}, {100, 99, 1, true, 1}, {100, 99.5, 1, true, 0.5}, {100, 98.5, 1, false, 1.5},
                        {3, 3, 0, true, 0}, {3, 3.5, 0, false, 100.0 * 0.5 / 3.5}};
  for (const Case& cs : cases) {
    Rig r("Similarity");
    r.FeedNums(0, {cs.a});
    r.FeedNums(1, {cs.b});
    r.FeedNums(2, {cs.t});
    BothWays(r, "Similarity " + F(cs.a) + " vs " + F(cs.b) + " at " + F(cs.t), [&](Rig& x, const std::string& what) {
      const Value s = x.Item(0);
      Chk(x.node->error.empty() && s.kind == Kind::Boolean && (s.num != 0) == cs.similar && Near(x.Num(1), cs.diff, 1e-12), what + ": similar " + (cs.similar ? "true" : "false") + ", difference " + F(cs.diff) + " (got " + F(x.Num(1)) + ")");
    });
  }
  {
    Rig d("Similarity");
    d.Set(0, N(100));
    d.Set(1, N(99));
    d.Solve();
    Chk(d.node->error.empty() && d.Item(0).num != 0, "Similarity: the default Threshold is 1 (100 and 99 are similar)");
    Rig e("Similarity");
    e.Set(0, N(100));
    e.Set(1, N(98.5));
    e.Solve();
    Chk(e.node->error.empty() && e.Item(0).num == 0, "Similarity: the default Threshold is not larger than 1 (100 and 98.5 are not similar)");
  }
  {
    const double nan = std::nan(""), inf = 1.0 / 0.0 * 1.0;
    const double bad[][3] = {{1, 2, -1}, {nan, 1, 1}, {1, inf, 1}, {1, 2, nan}};
    for (const auto& b : bad) {
      Rig r("Similarity");
      r.FeedNums(0, {b[0]}); r.FeedNums(1, {b[1]}); r.FeedNums(2, {b[2]});
      r.Solve();
      Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0 && r.Out(1).ItemCount() == 0, "Similarity refuses a negative threshold and non-finite inputs");
    }
    for (int port : {0, 1, 2}) {
      Rig r("Similarity");
      r.FeedList(port, {T("abc")});
      r.Solve();
      Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0, "Similarity refuses text on input " + std::to_string(port));
    }
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Larger Than. Clauses: (1) ports A, B, Tolerance (default 0) in; Larger and Larger Or Equal (booleans) out; (2) Larger is A - B > Tolerance (strict), Larger Or Equal is A - B >= -Tolerance (inclusive): with tolerance 0: 3 and 2 give (true, true), 2 and 2 give (false, true), 1 and 2 give (false, false);
// with tolerance 0.5: 2.5 and 2 give (false, true) (the difference 0.5 is not above it), 2.75 and 2 give (true, true), 1.5 and 2 give (false, true) (-0.5 is inside the tolerance), 1.25 and 2 give (false, false); a tolerance of 10 makes 0 against 5 (false, true); (3) a negative tolerance and a NaN or
// infinite input are flagged with no output; (4) the same after .dflow save and load.
D8_EXTRA_TEST(Sq26FlowLargerThanWithTolerance) {
  Chk(InPalette("Larger Than", "Maths", "Operators"), "Larger Than is in the palette under Maths > Operators");
  Chk(Palette("Larger Than") && PortSignature(Palette("Larger Than")->inputs) == "A:Number:item, B:Number:item, Tolerance:Number:item" && PortSignature(Palette("Larger Than")->outputs) == "Larger:Boolean:item, Larger Or Equal:Boolean:item",
      "Larger Than: ports in order");
  struct Case { double a, b, t; bool larger, orequal; };
  const Case cases[] = {{3, 2, 0, true, true}, {2, 2, 0, false, true}, {1, 2, 0, false, false}, {2.5, 2, 0.5, false, true}, {2.75, 2, 0.5, true, true}, {1.5, 2, 0.5, false, true}, {1.25, 2, 0.5, false, false}, {0, 5, 10, false, true},
                        {7, 2, 10, false, true}, {-3, -4, 0.5, true, true}, {-4, -3, 0.5, false, false}};
  for (const Case& cs : cases) {
    Rig r("Larger Than");
    r.FeedNums(0, {cs.a});
    r.FeedNums(1, {cs.b});
    r.FeedNums(2, {cs.t});
    BothWays(r, "Larger Than " + F(cs.a) + " vs " + F(cs.b) + " tol " + F(cs.t), [&](Rig& x, const std::string& what) {
      const Value l = x.Item(0), e = x.Item(1);
      Chk(x.node->error.empty() && l.kind == Kind::Boolean && e.kind == Kind::Boolean && (l.num != 0) == cs.larger && (e.num != 0) == cs.orequal,
          what + ": larger " + (cs.larger ? "true" : "false") + ", larger or equal " + (cs.orequal ? "true" : "false"));
    });
  }
  {
    Rig d("Larger Than");
    d.Set(0, N(2.0000001));
    d.Set(1, N(2));
    d.Solve();
    Chk(d.node->error.empty() && d.Item(0).num != 0 && d.Item(1).num != 0, "Larger Than: the default Tolerance is 0");
    Rig e("Larger Than");
    e.Set(0, N(1.9999999));
    e.Set(1, N(2));
    e.Solve();
    Chk(e.Item(0).num == 0 && e.Item(1).num == 0, "Larger Than: the default Tolerance is 0, so a slightly smaller A is not larger or equal");
  }
  {
    const double nan = std::nan(""), inf = 1.0 / 0.0 * 1.0;
    const double bad[][3] = {{1, 2, -0.5}, {nan, 1, 0}, {1, inf, 0}, {1, 2, nan}};
    for (const auto& b : bad) {
      Rig r("Larger Than");
      r.FeedNums(0, {b[0]}); r.FeedNums(1, {b[1]}); r.FeedNums(2, {b[2]});
      r.Solve();
      Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0 && r.Out(1).ItemCount() == 0, "Larger Than refuses a negative tolerance and non-finite inputs");
    }
    for (int port : {0, 1, 2}) {
      Rig r("Larger Than");
      r.FeedList(port, {T("abc")});
      r.Solve();
      Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0, "Larger Than refuses text on input " + std::to_string(port));
    }
  }
}

}  // namespace

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
