// Squad "flow", wave 15: Colour ARGB, Split CMYK and Power of 10. Each test builds a real Flow graph, solves it headlessly, saves it to .dflow text
// and reloads it. Expected values are closed forms derived in the comment above each test.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <cmath>
#include <string>
#include <vector>

#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;

Value Col(double r, double g, double b, double a = 1.0) {
  Colour c;
  c.r = static_cast<float>(r); c.g = static_cast<float>(g); c.b = static_cast<float>(b); c.a = static_cast<float>(a);
  return Value::ColourV(c);
}
bool Flagged15(Rig& r) { return !r.node->error.empty() && r.Out(0).ItemCount() == 0; }
}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-DISPLAY-0002 Colour ARGB: a colour from alpha, red, green and blue channels, 0 to 255 each.
// Clauses: (1) the stored fractions are channel / 255 in the order alpha, red, green, blue: (255,255,0,0) is opaque red (1,0,0,1); (128,64,32,16) is r = 64/255, g = 32/255, b = 16/255, a = 128/255 (all different, so a swapped channel shows);
// (2) alpha is kept: alpha 0 is fully transparent, 255 opaque, 51 is 0.2 (51 = 255 x 0.2); (3) values outside 0..255 are clamped (300 -> 1, -5 -> 0, 255.5 -> 1) and a fractional channel keeps its fraction (127.5 -> 0.5);
// (4) the defaults are black and opaque (A 255, R G B 0); (5) a list of alpha values gives a list of colours in order; (6) the stored values agree to 1e-6 (they are single precision); (7) .dflow save; (8) a channel that is not a number (text) takes its default: alpha 255, the colour channels 0.
D8_EXTRA_TEST(Sq15FlowColourArgbKeepsAlphaAndScalesChannels) {
  Chk(InPalette("Colour ARGB", "Display", "Colour"), "Colour ARGB is in the palette under Display > Colour");
  Chk(Palette("Colour ARGB") && PortSignature(Palette("Colour ARGB")->inputs) == "Alpha:Number:item, Red:Number:item, Green:Number:item, Blue:Number:item" && PortSignature(Palette("Colour ARGB")->outputs) == "Colour:Colour:item", "Colour ARGB: the ports, in order, with their kinds");
  Chk(PortSignature(Palette("Colour ARGB")->inputs).rfind("Alpha:", 0) == 0, "the first input of Colour ARGB is Alpha");
  Chk(Palette("Colour ARGB")->description.size() > 100, "Colour ARGB carries a description in the palette");
  struct Row { const char* name; double a, r, g, b; double ea, er, eg, eb; };
  const Row rows[] = {
      {"opaque red", 255, 255, 0, 0, 1, 1, 0, 0},
      {"all different", 128, 64, 32, 16, 128.0 / 255, 64.0 / 255, 32.0 / 255, 16.0 / 255},
      {"transparent", 0, 10, 20, 30, 0, 10.0 / 255, 20.0 / 255, 30.0 / 255},
      {"alpha 51", 51, 255, 255, 255, 0.2, 1, 1, 1},
      {"clamp high", 300, 300, 1000, 255.5, 1, 1, 1, 1},
      {"clamp low", -5, -1, -255, -0.5, 0, 0, 0, 0},
      {"fraction kept", 127.5, 127.5, 25.5, 76.5, 0.5, 0.5, 0.1, 0.3},
      {"green only", 200, 0, 255, 0, 200.0 / 255, 0, 1, 0},
      {"blue only", 100, 0, 0, 255, 100.0 / 255, 0, 0, 1},
  };
  for (const Row& w : rows) {
    Rig r("Colour ARGB");
    if (!r.node) { Chk(false, "Colour ARGB can be added to a graph"); return; }
    r.Set(0, N(w.a)); r.Set(1, N(w.r)); r.Set(2, N(w.g)); r.Set(3, N(w.b));
    BothWays(r, std::string("Colour ARGB ") + w.name, [&](Rig& x, const std::string& what) {
      const Value v = x.Item(0);
      Chk(v.kind == Kind::Colour, what + ": the output is a colour");
      Chk(Near(v.colour.a, w.ea, 1e-6), what + ": alpha " + std::to_string(w.ea) + " (got " + std::to_string(v.colour.a) + ")");
      Chk(Near(v.colour.r, w.er, 1e-6), what + ": red " + std::to_string(w.er) + " (got " + std::to_string(v.colour.r) + ")");
      Chk(Near(v.colour.g, w.eg, 1e-6), what + ": green " + std::to_string(w.eg) + " (got " + std::to_string(v.colour.g) + ")");
      Chk(Near(v.colour.b, w.eb, 1e-6), what + ": blue " + std::to_string(w.eb) + " (got " + std::to_string(v.colour.b) + ")");
    });
  }
  {
    Rig r("Colour ARGB");
    r.Solve();
    const Colour c = r.Item(0).colour;
    Chk(r.Item(0).kind == Kind::Colour && Near(c.r, 0, 1e-9) && Near(c.g, 0, 1e-9) && Near(c.b, 0, 1e-9) && Near(c.a, 1, 1e-9), "nothing typed: black and opaque");
  }
  {
    // (8) a channel that is not a number takes its default: alpha 255, the colour channels 0
    Rig r("Colour ARGB");
    r.Set(0, T("abc")); r.Set(1, T("abc")); r.Set(2, T("abc")); r.Set(3, T("abc"));
    r.Solve();
    const Colour c = r.Item(0).colour;
    Chk(r.Item(0).kind == Kind::Colour && Near(c.r, 0, 1e-9) && Near(c.g, 0, 1e-9) && Near(c.b, 0, 1e-9) && Near(c.a, 1, 1e-9), "channels that are not numbers take their defaults: opaque black");
    Rig p("Colour ARGB");
    p.Set(0, N(51)); p.Set(1, T("abc")); p.Set(2, N(255)); p.Set(3, T("abc"));
    p.Solve();
    const Colour d = p.Item(0).colour;
    Chk(Near(d.a, 0.2, 1e-6) && Near(d.r, 0, 1e-9) && Near(d.g, 1, 1e-9) && Near(d.b, 0, 1e-9), "a mix: alpha 51 and green 255 are read, the two text channels are 0");
  }
  {
    Rig r("Colour ARGB");
    r.Set(1, N(255));
    r.FeedNums(0, {0, 51, 102, 153, 204, 255});
    r.Solve();
    const std::vector<Value> out = r.Items(0);
    bool ok = out.size() == 6;
    for (size_t i = 0; ok && i < 6; ++i) ok = out[i].kind == Kind::Colour && Near(out[i].colour.a, 0.2 * static_cast<double>(i), 1e-6) && Near(out[i].colour.r, 1, 1e-9) && Near(out[i].colour.g, 0, 1e-9);
    Chk(ok, "a list of six alpha values (0, 51 ... 255) gives six colours with alpha 0, 0.2 ... 1, in order");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-DISPLAY-0009 Split CMYK: a colour split into cyan, magenta, yellow and black fractions by the plain device conversion.
// Clauses: (1) K = 1 - max(R,G,B) and C,M,Y = (1 - channel - K) / (1 - K), derived by hand per row: red (1,0,0) -> C 0, M 1, Y 1, K 0; green -> 1,0,1,0 ... see rows; (0.25,0.5,0.75): K = 0.25, C = (1 - 0.25 - 0.25)/0.75 = 2/3, M = (1 - 0.5 - 0.25)/0.75 = 1/3, Y = 0;
// (2) black (0,0,0) has K = 1 and C = M = Y = 0 (no division by zero); white has all four 0; mid grey 0.5 has K = 0.5 and C = M = Y = 0; (3) channels outside 0..1 are clamped first, each one on its own: (2,-1,0.5) acts as (1,0,0.5) -> C 0, M 1, Y 0.5, K 0; (0.5,1.5,-0.5) acts as (0.5,1,0) -> C 0.5, M 0, Y 1, K 0; (0,-2,7) acts as (0,0,1) -> C 1, M 1, Y 0, K 0;
// (4) the colour comes back as R = (1 - C)(1 - K) etc. for 125 colours on a 5 x 5 x 5 grid, within 1e-12; (5) Alpha is the colour's opacity; (6) all outputs are numbers; (7) .dflow save.
D8_EXTRA_TEST(Sq15FlowSplitCmykIsTheDeviceConversion) {
  Chk(InPalette("Split CMYK", "Display", "Colour"), "Split CMYK is in the palette under Display > Colour");
  Chk(Palette("Split CMYK") && PortSignature(Palette("Split CMYK")->inputs) == "Colour:Colour:item" && PortSignature(Palette("Split CMYK")->outputs) == "C:Number:item, M:Number:item, Y:Number:item, K:Number:item, Alpha:Number:item", "Split CMYK: the ports, in order, with their kinds");
  Chk(PortSignature(Palette("Split CMYK")->outputs).rfind("C:", 0) == 0, "the first output of Split CMYK is C");
  struct Row { const char* name; double r, g, b, a; double c, m, y, k; };
  const Row rows[] = {
      {"red", 1, 0, 0, 1, 0, 1, 1, 0},
      {"green", 0, 1, 0, 1, 1, 0, 1, 0},
      {"blue", 0, 0, 1, 1, 1, 1, 0, 0},
      {"cyan", 0, 1, 1, 1, 1, 0, 0, 0},
      {"magenta", 1, 0, 1, 1, 0, 1, 0, 0},
      {"yellow", 1, 1, 0, 1, 0, 0, 1, 0},
      {"black", 0, 0, 0, 1, 0, 0, 0, 1},
      {"white", 1, 1, 1, 1, 0, 0, 0, 0},
      {"mid grey", 0.5, 0.5, 0.5, 1, 0, 0, 0, 0.5},
      {"quarter half three quarters", 0.25, 0.5, 0.75, 1, 2.0 / 3, 1.0 / 3, 0, 0.25},
      {"dark yellow", 0.5, 0.5, 0, 1, 0, 0, 1, 0.5},
      {"above range", 2, -1, 0.5, 1, 0, 1, 0.5, 0},
      {"green above and blue below", 0.5, 1.5, -0.5, 1, 0.5, 0, 1, 0},
      {"green below and blue above", 0, -2, 7, 1, 1, 1, 0, 0},
      {"alpha kept", 0.25, 0.25, 0.25, 0.5, 0, 0, 0, 0.75},
      {"transparent black", 0, 0, 0, 0, 0, 0, 0, 1},
  };
  for (const Row& w : rows) {
    Rig r("Split CMYK");
    if (!r.node) { Chk(false, "Split CMYK can be added to a graph"); return; }
    r.Set(0, Col(w.r, w.g, w.b, w.a));
    BothWays(r, std::string("Split CMYK ") + w.name, [&](Rig& x, const std::string& what) {
      const double want[5] = {w.c, w.m, w.y, w.k, w.a};
      const char* names[5] = {"C", "M", "Y", "K", "Alpha"};
      for (int i = 0; i < 5; ++i) {
        const Value v = x.Item(i);
        Chk(v.kind == Kind::Number && Near(v.num, want[i], 1e-12), what + ": " + names[i] + " " + std::to_string(want[i]) + " (got " + std::to_string(v.num) + ")");
      }
    });
  }
  // (4) the round trip on a grid
  {
    std::vector<Value> cols;
    std::vector<double> rs, gs, bs;
    for (int i = 0; i <= 4; ++i)
      for (int j = 0; j <= 4; ++j)
        for (int k = 0; k <= 4; ++k) { cols.push_back(Col(i / 4.0, j / 4.0, k / 4.0)); rs.push_back(i / 4.0); gs.push_back(j / 4.0); bs.push_back(k / 4.0); }
    Rig r("Split CMYK");
    r.FeedList(0, cols);
    r.Solve();
    bool ok = r.Items(3).size() == 125;
    int bad = 0;
    for (size_t i = 0; ok && i < 125; ++i) {
      const double c = r.Num(0, i), m = r.Num(1, i), y = r.Num(2, i), k = r.Num(3, i);
      const bool back = Near((1 - c) * (1 - k), rs[i], 1e-12) && Near((1 - m) * (1 - k), gs[i], 1e-12) && Near((1 - y) * (1 - k), bs[i], 1e-12);
      const bool range = c >= -1e-12 && c <= 1 + 1e-12 && m >= -1e-12 && m <= 1 + 1e-12 && y >= -1e-12 && y <= 1 + 1e-12 && k >= -1e-12 && k <= 1 + 1e-12;
      if (!back || !range) ++bad;
    }
    Chk(ok && bad == 0, "125 grid colours: (1-C)(1-K) etc. give the colour back and C, M, Y, K lie in 0..1 (" + std::to_string(bad) + " differ)");
  }
  // not a colour
  {
    Rig r("Split CMYK");
    r.Set(0, T("not a colour"));
    r.Solve();
    Chk(Flagged15(r), "a text that is not a colour is flagged, no output");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-CENSUS-0002 Power of 10: ten raised to a number.
// Clauses: (1) whole exponents -20 .. 22 give 10^n, expected by repeated multiplication (or division) by 10 in the test, relative 1e-14 (10^0 = 1 exactly, 10^3 = 1000, 10^-2 = 0.01); (2) fractional exponents: 0.5 -> sqrt(10) = 3.16227766016838,
// -0.5 -> 1/sqrt(10), 1.5 -> 10 sqrt(10), 0.25 -> sqrt(sqrt(10)); log10 of the result gives the exponent back (within 1e-12); (3) a result too large for a double (x = 308.26, 400, +inf) is flagged, no output, while 308 and 308.25 are fine (1e308, 1.778e308);
// (4) a result that underflows to 0 (x = -400, -inf) gives 0 and a warning, while -320 stays non-zero; (5) not-a-number is flagged; (6) a list gives a list in order; (7) the default exponent is 0 (result 1); (8) .dflow save.
D8_EXTRA_TEST(Sq15FlowPowerOfTenIsTenToTheX) {
  Chk(InPalette("Power of 10", "Maths", "Polynomials"), "Power of 10 is in the palette under Maths > Polynomials");
  Chk(Palette("Power of 10") && PortSignature(Palette("Power of 10")->inputs) == "Exponent:Number:item" && PortSignature(Palette("Power of 10")->outputs) == "Result:Number:item", "Power of 10: the ports, in order, with their kinds");
  Chk(Palette("Power of 10")->description.size() > 100, "Power of 10 carries a description in the palette");
  auto rel = [](double got, double want) { return std::fabs(got - want) <= 1e-14 * std::fabs(want); };
  for (int n = -20; n <= 22; ++n) {
    double want = 1;
    for (int i = 0; i < std::abs(n); ++i) want = n > 0 ? want * 10.0 : want / 10.0;
    Rig r("Power of 10");
    if (!r.node) { Chk(false, "Power of 10 can be added to a graph"); return; }
    r.Set(0, N(n));
    r.Solve();
    Chk(r.node->error.empty() && rel(r.Num(0), want), "10^" + std::to_string(n) + " (want " + std::to_string(want) + ", got " + std::to_string(r.Num(0)) + ")");
  }
  {
    Rig r("Power of 10");
    r.Set(0, N(3));
    BothWays(r, "Power of 10 of 3", [&](Rig& x, const std::string& what) { Chk(Near(x.Num(0), 1000.0, 1e-9) && x.Item(0).kind == Kind::Number, what + ": 1000, a number"); });
    Rig d("Power of 10");
    d.Solve();
    Chk(Near(d.Num(0), 1.0, 1e-15), "the default exponent 0 gives 1");
  }
  const double s10 = std::sqrt(10.0);
  struct Fr { double x, want; };
  const Fr frs[] = {{0.5, s10}, {-0.5, 1.0 / s10}, {1.5, 10 * s10}, {0.25, std::sqrt(s10)}, {2.5, 100 * s10}, {-1.5, 0.1 / s10}, {0.75, s10 * std::sqrt(s10)}};
  for (const Fr& f : frs) {
    Rig r("Power of 10");
    r.Set(0, N(f.x));
    r.Solve();
    Chk(rel(r.Num(0), f.want), "10^" + std::to_string(f.x) + " (want " + std::to_string(f.want) + ", got " + std::to_string(r.Num(0)) + ")");
    Chk(Near(std::log10(r.Num(0)), f.x, 1e-12), "log10 of 10^" + std::to_string(f.x) + " gives the exponent back");
  }
  const double big_ok[] = {308, 308.25};
  for (double x : big_ok) {
    Rig r("Power of 10");
    r.Set(0, N(x));
    r.Solve();
    Chk(r.node->error.empty() && std::isfinite(r.Num(0)) && std::fabs(std::log10(r.Num(0)) - x) < 1e-9, "10^" + std::to_string(x) + " still fits a number");
  }
  const double too_big[] = {308.26, 309, 400, 1e6, HUGE_VAL};
  for (double x : too_big) {
    Rig r("Power of 10");
    r.Set(0, N(x));
    r.Solve();
    Chk(Flagged15(r), "10^" + std::to_string(x) + " is too large: flagged, no output");
  }
  const double tiny[] = {-400, -330, -HUGE_VAL};
  for (double x : tiny) {
    Rig r("Power of 10");
    r.Set(0, N(x));
    r.Solve();
    Chk(r.node->error.empty() && r.Out(0).ItemCount() == 1 && r.Num(0) == 0.0 && !r.node->warning.empty(), "10^" + std::to_string(x) + " underflows: 0 with a warning");
  }
  {
    Rig r("Power of 10");
    r.Set(0, N(-320));
    r.Solve();
    Chk(r.node->error.empty() && r.Num(0) > 0 && r.Num(0) < 1e-318 && r.node->warning.empty(), "10^-320 is a tiny non-zero number, no warning");
    Rig n("Power of 10");
    n.Set(0, N(std::nan("")));
    n.Solve();
    Chk(Flagged15(n), "not-a-number is flagged, no output");
  }
  {
    Rig r("Power of 10");
    r.FeedNums(0, {-2, 0, 2, 4});
    r.Solve();
    Chk(SameNums(r.Numbers(0), {0.01, 1, 100, 10000}, 1e-12), "a list of exponents -2, 0, 2, 4 gives 0.01, 1, 100, 10000 in order");
  }
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
