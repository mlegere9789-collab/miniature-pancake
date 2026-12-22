// Squad "flow", wave 24, colour, units and number components: Colour HSV, Colour LCH, Convert Units, Power of E, Natural Logarithm and Power of 10.
// Each test builds a real Flow graph around the component, solves it headlessly, saves it to .dflow text, reloads and solves again. Every expected value is a closed form, a
// published constant or definition, or a separate re-derivation written in the test (the sRGB matrix solved from the standard's chromaticities); nothing is read back from the component under test.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;

std::string F(double x) { char b[48]; std::snprintf(b, sizeof b, "%.12g", x); return b; }

struct Rgba { double r, g, b, a; };
Rgba ColourOf(const Value& v) {
  if (v.kind != Kind::Colour) return {-9, -9, -9, -9};
  return {v.colour.r, v.colour.g, v.colour.b, v.colour.a};
}
bool RgbNear(const Rgba& c, double r, double g, double b, double tol) { return Near(c.r, r, tol) && Near(c.g, g, tol) && Near(c.b, b, tol); }
std::string Show(const Rgba& c) { return "(" + F(c.r) + ", " + F(c.g) + ", " + F(c.b) + ", " + F(c.a) + ")"; }

// ---------------------------------------------------------------------------------------------------------------------
// Colour HSV. Clauses: (1) ports Hue, Saturation, Value, Alpha in (defaults 0, 1, 1, 1: opaque red); Colour out; (2) at saturation 1 and value 1 the hue 0, 1/6, 1/3, 1/2, 2/3, 5/6 gives red, yellow, green, cyan, blue, magenta,
// and 1/12, 1/4, 7/12, 11/12 give (1,.5,0), (.5,1,0), (0,.5,1), (1,0,.5); (3) hue is a fraction of the turn and wraps: 1 is red, 1.25 is 0.25, -0.25 is 0.75 (.5,0,1), 3.5 is 0.5; (4) saturation 0 gives the grey (v,v,v) for any hue, value 0 gives black;
// (5) the hand-worked (0.5, 0.5, 0.8) = (0.4, 0.8, 0.8) and (0.1, 0.3, 0.5) = (0.5, 0.44, 0.35); (6) saturation and value are clamped to 0..1: saturation 2 is 1, -1 is 0, value 1.5 is 1, -0.5 is 0; (7) alpha is clamped to 0..1 (0.25 stays, 2 gives 1, -1 gives 0);
// (8) over a grid of 6 hues, 5 saturations and 5 values the largest channel is the value and the smallest is value x (1 - saturation); (9) a value that is not a finite number is flagged with no colour; (10) the same after .dflow save and load; within 1e-6.
D8_EXTRA_TEST(Sq24FlowColourHsvSectorsAndRanges) {
  Chk(InPalette("Colour HSV", "Display", "Colour"), "Colour HSV is in the palette under Display > Colour");
  Chk(Palette("Colour HSV") && PortSignature(Palette("Colour HSV")->inputs) == "Hue:Number:item, Saturation:Number:item, Value:Number:item, Alpha:Number:item" &&
          PortSignature(Palette("Colour HSV")->outputs) == "Colour:Colour:item", "Colour HSV: ports in order");
  auto run = [&](double h, double s, double v, double a) {
    auto r = std::make_unique<Rig>("Colour HSV");
    r->FeedNums(0, {h});
    r->FeedNums(1, {s});
    r->FeedNums(2, {v});
    r->FeedNums(3, {a});
    return r;
  };
  struct Hand { const char* name; double h, s, v, r, g, b; };
  const Hand hand[] = {
      {"red", 0, 1, 1, 1, 0, 0}, {"yellow", 1.0 / 6, 1, 1, 1, 1, 0}, {"green", 1.0 / 3, 1, 1, 0, 1, 0}, {"cyan", 0.5, 1, 1, 0, 1, 1}, {"blue", 2.0 / 3, 1, 1, 0, 0, 1}, {"magenta", 5.0 / 6, 1, 1, 1, 0, 1},
      {"orange 1/12", 1.0 / 12, 1, 1, 1, 0.5, 0}, {"chartreuse 1/4", 0.25, 1, 1, 0.5, 1, 0}, {"azure 7/12", 7.0 / 12, 1, 1, 0, 0.5, 1}, {"rose 11/12", 11.0 / 12, 1, 1, 1, 0, 0.5},
      {"hue 1 is red", 1.0, 1, 1, 1, 0, 0}, {"hue 1.25", 1.25, 1, 1, 0.5, 1, 0}, {"hue -0.25", -0.25, 1, 1, 0.5, 0, 1}, {"hue 3.5", 3.5, 1, 1, 0, 1, 1},
      {"grey at any hue", 0.37, 0, 0.6, 0.6, 0.6, 0.6}, {"black", 0.9, 1, 0, 0, 0, 0}, {"hand 1", 0.5, 0.5, 0.8, 0.4, 0.8, 0.8}, {"hand 2", 0.1, 0.3, 0.5, 0.5, 0.44, 0.35},
      {"saturation 2 is 1", 0.5, 2, 1, 0, 1, 1}, {"saturation -1 is 0", 0.5, -1, 0.7, 0.7, 0.7, 0.7}, {"value 1.5 is 1", 0, 1, 1.5, 1, 0, 0}, {"value -0.5 is 0", 0, 1, -0.5, 0, 0, 0},
  };
  for (const Hand& w : hand) {
    auto r = run(w.h, w.s, w.v, 1);
    BothWays(*r, std::string("Colour HSV ") + w.name, [&](Rig& x, const std::string& what) {
      const Rgba c = ColourOf(x.Item(0));
      Chk(x.node->error.empty() && RgbNear(c, w.r, w.g, w.b, 1e-6), what + ": (" + F(w.r) + ", " + F(w.g) + ", " + F(w.b) + ") (got " + Show(c) + ")");
    });
  }
  {
    const double al[][2] = {{0.25, 0.25}, {2, 1}, {-1, 0}, {0, 0}, {1, 1}};
    for (const auto& a : al) {
      auto r = run(0, 1, 1, a[0]);
      r->Solve();
      Chk(Near(ColourOf(r->Item(0)).a, a[1], 1e-6), "Colour HSV: alpha " + F(a[0]) + " gives " + F(a[1]));
    }
    Rig d("Colour HSV");
    d.Solve();
    Chk(d.node->error.empty() && RgbNear(ColourOf(d.Item(0)), 1, 0, 0, 1e-6) && Near(ColourOf(d.Item(0)).a, 1, 1e-6), "Colour HSV: the defaults are opaque red");
  }
  {  // the largest channel is the value, the smallest is value x (1 - saturation)
    bool ok = true;
    int n = 0;
    for (int hi = 0; hi < 6; ++hi)
      for (int si = 0; si < 5; ++si)
        for (int vi = 0; vi < 5; ++vi) {
          const double h = (hi + 0.37) / 6.0, s = si / 4.0, v = vi / 4.0;
          auto r = run(h, s, v, 1);
          r->Solve();
          const Rgba c = ColourOf(r->Item(0));
          const double mx = std::max(c.r, std::max(c.g, c.b)), mn = std::min(c.r, std::min(c.g, c.b));
          ok = ok && Near(mx, v, 1e-6) && Near(mn, v * (1 - s), 1e-6);
          ++n;
        }
    Chk(ok && n == 150, "Colour HSV: over 150 sample colours the largest channel is the value and the smallest is value x (1 - saturation)");
  }
  {
    const double bad[][4] = {{std::nan(""), 1, 1, 1}, {0, std::nan(""), 1, 1}, {0, 1, std::nan(""), 1}, {0, 1, 1, std::nan("")}, {1.0 / 0.0 * 1.0, 1, 1, 1}};
    for (const auto& b : bad) {
      auto r = run(b[0], b[1], b[2], b[3]);
      r->Solve();
      Chk(!r->node->error.empty() && r->Out(0).ItemCount() == 0, "Colour HSV: a channel that is not finite is flagged, no colour");
    }
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Colour LCH. The reference below solves the sRGB matrix from the standard's chromaticities (R 0.64,0.33; G 0.30,0.60; B 0.15,0.06; white D65 0.3127,0.3290), the component uses the standard's printed matrix.
// Clauses: (1) ports L, C, H, Alpha in (defaults 0,0,0,1), Colour out; (2) L=100 C=0 is white, L=0 is black, L=50 C=0 is the grey 1.055 ((66/116)^3)^(1/2.4) - 0.055 on every channel; (3) the published L*a*b* of the sRGB primaries
// (red 53.2408, 80.0925, 67.2032; green 87.7347, -86.1827, 83.1793; blue 32.2970, 79.1875, -107.8602) given as chroma and hue angle gives (1,0,0), (0,1,0), (0,0,1) within 2e-3;
// (4) a grid of 5 lightness values, 4 chromas and 6 hue angles agrees with the reference (within 2e-5); (5) hue is in degrees and wraps: 400 is 40, -320 is 40; hue 90 with L=60 C=20 differs from hue 0;
// (6) L above 100 is 100, below 0 is 0; (7) alpha 0.25 stays, 2 gives 1, -1 gives 0, default 1; (8) a colour whose linear channels leave 0..1 by more than 0.001 is clamped and carries a warning, one that leaves by 0.0005 does not
// (found by bisecting the reference), white at L=100 does not (its linear channels differ from 1 by under 2e-4); (9) a negative chroma and a value that is not finite are flagged with no colour; (10) the same after .dflow save and load.
struct Mat3 { double m[3][3]; };
Mat3 Inverse(const Mat3& a) {
  const double (*m)[3] = a.m;
  const double det = m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
  Mat3 r;
  r.m[0][0] = (m[1][1] * m[2][2] - m[1][2] * m[2][1]) / det; r.m[0][1] = (m[0][2] * m[2][1] - m[0][1] * m[2][2]) / det; r.m[0][2] = (m[0][1] * m[1][2] - m[0][2] * m[1][1]) / det;
  r.m[1][0] = (m[1][2] * m[2][0] - m[1][0] * m[2][2]) / det; r.m[1][1] = (m[0][0] * m[2][2] - m[0][2] * m[2][0]) / det; r.m[1][2] = (m[0][2] * m[1][0] - m[0][0] * m[1][2]) / det;
  r.m[2][0] = (m[1][0] * m[2][1] - m[1][1] * m[2][0]) / det; r.m[2][1] = (m[0][1] * m[2][0] - m[0][0] * m[2][1]) / det; r.m[2][2] = (m[0][0] * m[1][1] - m[0][1] * m[1][0]) / det;
  return r;
}
const Mat3& XyzToLinear() {
  static const Mat3 m = [] {
    const double xy[3][2] = {{0.64, 0.33}, {0.30, 0.60}, {0.15, 0.06}};
    Mat3 p;  // columns: XYZ of each primary at Y = 1
    for (int i = 0; i < 3; ++i) { p.m[0][i] = xy[i][0] / xy[i][1]; p.m[1][i] = 1.0; p.m[2][i] = (1 - xy[i][0] - xy[i][1]) / xy[i][1]; }
    const double w[3] = {0.3127 / 0.3290, 1.0, (1 - 0.3127 - 0.3290) / 0.3290};
    const Mat3 pi = Inverse(p);
    double s[3];
    for (int i = 0; i < 3; ++i) s[i] = pi.m[i][0] * w[0] + pi.m[i][1] * w[1] + pi.m[i][2] * w[2];
    Mat3 q;
    for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) q.m[i][j] = p.m[i][j] * s[j];
    return Inverse(q);
  }();
  return m;
}
// L, C, H (degrees) to the three linear channels, before any clamping
void RefLinear(double L, double C, double Hdeg, double lin[3]) {
  const double pi = 3.14159265358979323846;
  const double a = C * std::cos(Hdeg * pi / 180), b = C * std::sin(Hdeg * pi / 180);
  const double fy = (L + 16) / 116, fx = fy + a / 500, fz = fy - b / 200;
  auto finv = [](double t) { return t * t * t > 216.0 / 24389.0 ? t * t * t : (116 * t - 16) / (24389.0 / 27.0); };
  const double X = 0.3127 / 0.3290 * finv(fx), Y = L > 8 ? fy * fy * fy : L / (24389.0 / 27.0), Z = (1 - 0.3127 - 0.3290) / 0.3290 * finv(fz);
  const Mat3& m = XyzToLinear();
  for (int i = 0; i < 3; ++i) lin[i] = m.m[i][0] * X + m.m[i][1] * Y + m.m[i][2] * Z;
}
double RefEncode(double l) { l = std::min(1.0, std::max(0.0, l)); return l <= 0.0031308 ? 12.92 * l : 1.055 * std::pow(l, 1 / 2.4) - 0.055; }
Rgba RefLch(double L, double C, double Hdeg) {
  double lin[3];
  RefLinear(L, C, Hdeg, lin);
  return {RefEncode(lin[0]), RefEncode(lin[1]), RefEncode(lin[2]), 1};
}
double RefExcess(double L, double C, double Hdeg) {
  double lin[3];
  RefLinear(L, C, Hdeg, lin);
  double e = 0;
  for (int i = 0; i < 3; ++i) e = std::max(e, std::max(-lin[i], lin[i] - 1));
  return e;
}

D8_EXTRA_TEST(Sq24FlowColourLchAgainstTheSrgbStandard) {
  Chk(InPalette("Colour LCH", "Display", "Colour"), "Colour LCH is in the palette under Display > Colour");
  Chk(Palette("Colour LCH") && PortSignature(Palette("Colour LCH")->inputs) == "L:Number:item, C:Number:item, H:Number:item, Alpha:Number:item" && PortSignature(Palette("Colour LCH")->outputs) == "Colour:Colour:item",
      "Colour LCH: ports in order");
  const double pi = 3.14159265358979323846;
  auto run = [&](double L, double C, double H, double a) {
    auto r = std::make_unique<Rig>("Colour LCH");
    r->FeedNums(0, {L});
    r->FeedNums(1, {C});
    r->FeedNums(2, {H});
    r->FeedNums(3, {a});
    return r;
  };
  {  // white, black, grey
    const double grey = 1.055 * std::pow(std::pow(66.0 / 116.0, 3), 1 / 2.4) - 0.055;
    struct K { const char* name; double L; double v; };
    // L* <= 8 is on the linear branch Y = L* 27 / 24389 (CIE), L* > 8 on the cube Y = ((L* + 16) / 116)^3; the sRGB curve has a linear toe below 0.0031308
    auto enc = [](double y) { return y <= 0.0031308 ? 12.92 * y : 1.055 * std::pow(y, 1 / 2.4) - 0.055; };
    const K k[] = {{"white", 100, 1}, {"black", 0, 0}, {"mid grey", 50, grey}, {"above 100 is white", 130, 1}, {"below 0 is black", -20, 0},
                   {"L 2 (linear branch, sRGB toe)", 2, enc(2.0 * 27.0 / 24389.0)}, {"L 5 (linear branch)", 5, enc(5.0 * 27.0 / 24389.0)}, {"L 12 (cube branch just above 8)", 12, enc(std::pow(28.0 / 116.0, 3))},
                   {"L 8.5 (just above 8)", 8.5, enc(std::pow(24.5 / 116.0, 3))}};
    for (const K& w : k) {
      auto r = run(w.L, 0, 0, 1);
      BothWays(*r, std::string("Colour LCH ") + w.name, [&](Rig& x, const std::string& what) {
        const Rgba c = ColourOf(x.Item(0));
        Chk(x.node->error.empty() && RgbNear(c, w.v, w.v, w.v, 2e-5), what + ": " + F(w.v) + " on every channel (got " + Show(c) + ")");
        Chk(x.node->warning.empty(), what + ": no warning (" + x.node->warning + ")");
      });
    }
  }
  {  // published Lab of the sRGB primaries
    struct P { const char* name; double L, a, b; double r, g, bl; };
    const P prim[] = {{"red", 53.2408, 80.0925, 67.2032, 1, 0, 0}, {"green", 87.7347, -86.1827, 83.1793, 0, 1, 0}, {"blue", 32.2970, 79.1875, -107.8602, 0, 0, 1}};
    for (const P& p : prim) {
      const double C = std::sqrt(p.a * p.a + p.b * p.b), H = std::atan2(p.b, p.a) * 180 / pi;
      auto r = run(p.L, C, H, 1);
      r->Solve();
      const Rgba c = ColourOf(r->Item(0));
      Chk(r->node->error.empty() && RgbNear(c, p.r, p.g, p.bl, 2e-3), std::string("Colour LCH: the published Lab of sRGB ") + p.name + " gives it back (got " + Show(c) + ")");
    }
  }
  {  // grid against the reference
    const double Ls[] = {20, 40, 60, 75, 90}, Cs[] = {5, 15, 30, 50};
    int n = 0;
    bool ok = true;
    double worst = 0;
    for (double L : Ls)
      for (double C : Cs)
        for (int h = 0; h < 6; ++h) {
          const double H = 15 + 60.0 * h;
          auto r = run(L, C, H, 1);
          r->Solve();
          const Rgba c = ColourOf(r->Item(0)), w = RefLch(L, C, H);
          worst = std::max(worst, std::max(std::fabs(c.r - w.r), std::max(std::fabs(c.g - w.g), std::fabs(c.b - w.b))));
          ok = ok && RgbNear(c, w.r, w.g, w.b, 2e-5);
          ++n;
        }
    Chk(ok && n == 120, "Colour LCH: 120 colours agree with the reference within 2e-5 (worst " + F(worst) + ")");
    // one concrete case worked by hand: L=60, C=0 is grey 0.5? no: L=60 gives Y = (76/116)^3 = 0.28123 -> sRGB 0.5148 on all channels
    auto g = run(60, 0, 77, 1);
    g->Solve();
    const double y = std::pow(76.0 / 116.0, 3), enc = 1.055 * std::pow(y, 1 / 2.4) - 0.055;
    Chk(RgbNear(ColourOf(g->Item(0)), enc, enc, enc, 2e-5), "Colour LCH: L=60 with no chroma is the grey " + F(enc) + " whatever the hue");
  }
  {  // hue wrap and hue sensitivity
    auto a = run(60, 20, 40, 1), b = run(60, 20, 400, 1), c = run(60, 20, -320, 1), d = run(60, 20, 90, 1), e = run(60, 20, 0, 1);
    for (Rig* r : {a.get(), b.get(), c.get(), d.get(), e.get()}) r->Solve();
    const Rgba ca = ColourOf(a->Item(0)), cb = ColourOf(b->Item(0)), cc = ColourOf(c->Item(0)), cd = ColourOf(d->Item(0)), ce = ColourOf(e->Item(0));
    Chk(RgbNear(cb, ca.r, ca.g, ca.b, 1e-6) && RgbNear(cc, ca.r, ca.g, ca.b, 1e-6), "Colour LCH: hue 400 and hue -320 are hue 40 (degrees)");
    Chk(!RgbNear(cd, ca.r, ca.g, ca.b, 1e-2) && !RgbNear(ce, ca.r, ca.g, ca.b, 1e-2) && !RgbNear(cd, ce.r, ce.g, ce.b, 1e-2), "Colour LCH: hue 0, 40 and 90 differ");
    const Rgba w = RefLch(60, 20, 90);
    Chk(RgbNear(cd, w.r, w.g, w.b, 2e-5), "Colour LCH: hue 90 is a pure +b* (a yellowish colour) as in the reference");
  }
  {  // alpha
    const double al[][2] = {{0.25, 0.25}, {2, 1}, {-1, 0}, {1, 1}};
    for (const auto& a : al) {
      auto r = run(50, 10, 10, a[0]);
      r->Solve();
      Chk(Near(ColourOf(r->Item(0)).a, a[1], 1e-6), "Colour LCH: alpha " + F(a[0]) + " gives " + F(a[1]));
    }
    Rig d("Colour LCH");
    d.Solve();
    Chk(d.node->error.empty() && RgbNear(ColourOf(d.Item(0)), 0, 0, 0, 1e-6) && Near(ColourOf(d.Item(0)).a, 1, 1e-6), "Colour LCH: the defaults are opaque black");
  }
  {  // gamut warning at 0.001, found by bisecting the reference excess at L=50, H=40
    auto find = [&](double target) {
      double lo = 0, hi = 300;
      for (int i = 0; i < 80; ++i) { const double mid = 0.5 * (lo + hi); (RefExcess(50, mid, 40) < target ? lo : hi) = mid; }
      return 0.5 * (lo + hi);
    };
    const double c_in = find(0.0005), c_out = find(0.002);
    Chk(RefExcess(50, c_in, 40) > 0.0004 && RefExcess(50, c_out, 40) < 0.0021, "the bisected chromas sit 0.0005 and 0.002 outside the gamut");
    auto in = run(50, c_in, 40, 1), out = run(50, c_out, 40, 1), farRig = run(50, 130, 40, 1), ok = run(60, 20, 100, 1);
    for (Rig* r : {in.get(), out.get(), farRig.get(), ok.get()}) r->Solve();
    Chk(in->node->warning.empty() && in->node->error.empty(), "Colour LCH: a colour 0.0005 outside the gamut carries no warning");
    Chk(!out->node->warning.empty() && out->node->error.empty(), "Colour LCH: a colour 0.002 outside the gamut is clamped with a warning");
    Chk(!farRig->node->warning.empty() && ok->node->warning.empty(), "Colour LCH: a far out colour warns, an in-gamut one does not");
    const Rgba c = ColourOf(farRig->Item(0));
    Chk(c.r >= 0 && c.r <= 1 && c.g >= 0 && c.g <= 1 && c.b >= 0 && c.b <= 1, "Colour LCH: an out-of-gamut colour is clamped to 0..1 channels");
    const Rgba w = RefLch(50, 130, 40);
    Chk(RgbNear(c, w.r, w.g, w.b, 2e-5), "Colour LCH: the clamped colour is the reference with each linear channel clamped");
    // an overshoot on the bright side only: L = 100, C = 10, H = 30 has the linear channels (1.2026, 0.948, 0.9186) (none below 0), so the excess is 0.2 above 1
    double lin_hi[3];
    RefLinear(100, 10, 30, lin_hi);
    auto hi = run(100, 10, 30, 1);
    hi->Solve();
    const Rgba ch = ColourOf(hi->Item(0));
    const Rgba wh = RefLch(100, 10, 30);
    Chk(lin_hi[0] > 1.2 && lin_hi[1] > 0 && lin_hi[2] > 0 && lin_hi[1] < 1 && lin_hi[2] < 1, "the reference linear channels at L=100, C=10, H=30 overshoot 1 in red only");
    Chk(hi->node->error.empty() && !hi->node->warning.empty() && Near(ch.r, 1, 1e-6) && RgbNear(ch, wh.r, wh.g, wh.b, 2e-5), "Colour LCH: an overshoot above 1 alone warns and clamps red to 1");
  }
  {
    Rig neg("Colour LCH");
    neg.FeedNums(0, {50});
    neg.FeedNums(1, {-1});
    neg.Solve();
    Chk(!neg.node->error.empty() && neg.Out(0).ItemCount() == 0, "Colour LCH: a negative chroma is flagged, no colour");
    const double bad[][4] = {{std::nan(""), 1, 1, 1}, {50, std::nan(""), 1, 1}, {50, 1, std::nan(""), 1}, {50, 1, 1, std::nan("")}, {50, 1.0 / 0.0 * 1.0, 1, 1}};
    for (const auto& b : bad) {
      auto r = run(b[0], b[1], b[2], b[3]);
      r->Solve();
      Chk(!r->node->error.empty() && r->Out(0).ItemCount() == 0, "Colour LCH: a value that is not finite is flagged, no colour");
    }
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Convert Units. Clauses: (1) ports Value (default 1), From (default metre), To (default millimetre) in; Result and Factor out; the defaults turn 1 metre into 1000 millimetres, Factor 1000; (2) each unit is its exact legal length in
// metres: 1 mm = 0.001, cm = 0.01, km = 1000, micron = 1e-6, mil = 2.54e-5, inch = 0.0254, foot = 0.3048, yard = 0.9144, mile = 1609.344, nautical mile = 1852 (within 1e-12 relative); (3) the legal relations: 1 mile = 5280 ft, 1 yard = 3 ft = 36 in,
// 1 ft = 12 in, 1 in = 25.4 mm, 1 mil = 0.001 in, 1 nautical mile = 1.852 km, 1 micron = 0.001 mm; (4) names ignore case and surrounding spaces and accept plurals and short forms (Metres, METRE, " mm ", Inches, feet, Foot, nautical miles, NMI,
// meter, millimeters, centimeters, microns, kilometers, yards, miles, mils, ft, yd, mi, in, cm, km, m); (5) Result = Value x Factor with the sign kept (-3.5 ft is -1.0668 m, 0 stays 0) and Factor = metres per From over metres per To; converting
// from A to B and back to A gives the value back (all 90 ordered pairs of the ten distinct units, within 1e-12 relative); (6) a list of values converts item by item; (7) a unit that is not on the list ("furlong", "", "ms"), a Value that is not a number are
// flagged with no output; (8) the same after .dflow save and load.
D8_EXTRA_TEST(Sq24FlowConvertUnitsExactDefinitions) {
  Chk(InPalette("Convert Units", "Rhino", "Content"), "Convert Units is in the palette under Rhino > Content");
  Chk(Palette("Convert Units") && PortSignature(Palette("Convert Units")->inputs) == "Value:Number:item, From:Text:item, To:Text:item" && PortSignature(Palette("Convert Units")->outputs) == "Result:Number:item, Factor:Number:item",
      "Convert Units: ports in order");
  auto run = [&](double v, const std::string& from, const std::string& to) {
    auto r = std::make_unique<Rig>("Convert Units");
    r->FeedNums(0, {v});
    r->FeedList(1, {T(from)});
    r->FeedList(2, {T(to)});
    return r;
  };
  auto rel = [](double got, double want) { return std::fabs(got - want) <= 1e-12 * std::fabs(want); };
  {
    Rig d("Convert Units");
    d.Solve();
    Chk(d.node->error.empty() && rel(d.Num(0), 1000) && rel(d.Num(1), 1000), "Convert Units: the defaults turn 1 metre into 1000 millimetres");
  }
  struct U { const char* name; double metres; };
  const U units[] = {{"millimetre", 0.001}, {"centimetre", 0.01}, {"metre", 1}, {"kilometre", 1000}, {"micron", 1e-6}, {"mil", 2.54e-5}, {"inch", 0.0254}, {"foot", 0.3048}, {"yard", 0.9144}, {"mile", 1609.344}, {"nautical mile", 1852}};
  for (const U& u : units) {
    auto r = run(1, u.name, "metre");
    BothWays(*r, std::string("Convert Units 1 ") + u.name + " to metres", [&](Rig& x, const std::string& what) {
      Chk(x.node->error.empty() && rel(x.Num(0), u.metres) && rel(x.Num(1), u.metres), what + ": " + F(u.metres) + " m (got " + F(x.Num(0)) + ")");
    });
  }
  struct Rel { const char* from; const char* to; double want; };
  const Rel relations[] = {{"mile", "foot", 5280}, {"yard", "foot", 3}, {"yard", "inch", 36}, {"foot", "inch", 12}, {"inch", "millimetre", 25.4}, {"mil", "inch", 0.001}, {"nautical mile", "kilometre", 1.852}, {"micron", "millimetre", 0.001},
                           {"mile", "yard", 1760}, {"foot", "millimetre", 304.8}, {"kilometre", "metre", 1000}, {"centimetre", "millimetre", 10}, {"metre", "centimetre", 100}};
  for (const Rel& w : relations) {
    auto r = run(1, w.from, w.to);
    r->Solve();
    Chk(rel(r->Num(0), w.want), std::string("Convert Units: 1 ") + w.from + " is " + F(w.want) + " " + w.to + " (got " + F(r->Num(0)) + ")");
  }
  {  // names
    struct Nm { const char* from; double metres; };
    const Nm names[] = {{"Metres", 1}, {"METRE", 1}, {"  mm ", 0.001}, {"Inches", 0.0254}, {"feet", 0.3048}, {"Foot", 0.3048}, {"nautical miles", 1852}, {"NMI", 1852}, {"meter", 1}, {"millimeters", 0.001}, {"centimeters", 0.01},
                        {"microns", 1e-6}, {"kilometers", 1000}, {"yards", 0.9144}, {"miles", 1609.344}, {"mils", 2.54e-5}, {"ft", 0.3048}, {"yd", 0.9144}, {"mi", 1609.344}, {"in", 0.0254}, {"cm", 0.01}, {"km", 1000}, {"m", 1}, {"Nautical Mile", 1852}};
    for (const Nm& n : names) {
      auto r = run(1, n.from, "m");
      r->Solve();
      Chk(r->node->error.empty() && rel(r->Num(0), n.metres), std::string("Convert Units accepts the name \"") + n.from + "\" (got " + F(r->Num(0)) + ")");
    }
    auto to = run(1, "m", " FEET ");
    to->Solve();
    Chk(rel(to->Num(0), 1 / 0.3048), "Convert Units: the To name is read the same way");
  }
  {  // value, sign, factor
    auto r = run(-3.5, "ft", "m");
    r->Solve();
    Chk(rel(r->Num(0), -1.0668) && rel(r->Num(1), 0.3048), "Convert Units: -3.5 ft is -1.0668 m and the factor is 0.3048");
    auto z = run(0, "mile", "km");
    z->Solve();
    Chk(z->node->error.empty() && z->Num(0) == 0 && rel(z->Num(1), 1.609344), "Convert Units: 0 stays 0 and the factor mile to km is 1.609344");
    auto big = run(1e300, "mm", "km");
    big->Solve();
    Chk(rel(big->Num(0), 1e294), "Convert Units: 1e300 mm is 1e294 km");
    auto same = run(7.25, "inch", "in");
    same->Solve();
    Chk(rel(same->Num(0), 7.25) && rel(same->Num(1), 1), "Convert Units: from a unit to itself under another name is the identity");
  }
  {  // all ordered pairs of the ten distinct units, back and forth
    const char* ten[] = {"millimetre", "centimetre", "metre", "kilometre", "micron", "mil", "inch", "foot", "yard", "mile"};
    int pairs = 0;
    bool ok = true;
    for (const char* a : ten)
      for (const char* b : ten) {
        if (std::string(a) == b) continue;
        auto fwd = run(37.5, a, b);
        fwd->Solve();
        auto back = run(fwd->Num(0), b, a);
        back->Solve();
        ok = ok && rel(back->Num(0), 37.5);
        ++pairs;
      }
    Chk(ok && pairs == 90, "Convert Units: converting there and back gives the value back for all 90 ordered pairs of ten units");
  }
  {  // lists
    Rig r("Convert Units");
    r.FeedNums(0, {1, 2, 3});
    r.FeedList(1, {T("foot")});
    r.FeedList(2, {T("inch")});
    r.Solve();
    const std::vector<double> got = r.Numbers(0);
    Chk(got.size() == 3 && rel(got[0], 12) && rel(got[1], 24) && rel(got[2], 36), "Convert Units: a list of values is converted item by item");
  }
  {  // refused
    const char* bad[] = {"furlong", "", "ms", "kms", "mms", "metr", "meters per second", "   "};
    for (const char* b : bad) {
      auto r = run(1, b, "m");
      r->Solve();
      Chk(!r->node->error.empty() && r->Out(0).ItemCount() == 0, std::string("Convert Units refuses the unit \"") + b + "\" in From");
      if (std::string(b) == "furlong") Chk(r->node->error.find("furlong") != std::string::npos, "Convert Units: the error names the unit that is not known (got: " + r->node->error + ")");
      auto s = run(1, "m", b);
      s->Solve();
      Chk(!s->node->error.empty() && s->Out(0).ItemCount() == 0, std::string("Convert Units refuses the unit \"") + b + "\" in To");
    }
    Rig v("Convert Units");
    v.FeedList(0, {T("abc")});
    v.Solve();
    Chk(!v.node->error.empty() && v.Out(0).ItemCount() == 0, "Convert Units: a Value that is not a number is flagged");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Power of E. Clauses: (1) ports Exponent (default 1) in; Result out; the default gives e; (2) closed forms: e^0 = 1, e^1 = 2.718281828459045, e^-1 = 0.36787944117144233, e^2 = 7.38905609893065, e^10 = 22026.465794806718,
// e^-10 = 4.5399929762484854e-5, e^(ln 2) = 2 (within 1e-13 relative); (3) the largest exponent: 709.782712893384 gives 1.7976931348622732e308 and 709.79, 710 and 1e10 are flagged with no output; (4) very negative exponents give 0 or a denormal
// without an error (-745 gives 5e-324, -800 gives 0); (5) NaN and infinities are flagged; (6) it undoes the Natural Logarithm component: ln(e^x) = x for x = -5.5, 0.25, 3, 100 (within 1e-13 relative); (7) a list of exponents is mapped item by item;
// (8) the same after .dflow save and load.
D8_EXTRA_TEST(Sq24FlowPowerOfEClosedForms) {
  Chk(InPalette("Power of E", "Maths", "Polynomials"), "Power of E is in the palette under Maths > Polynomials");
  Chk(Palette("Power of E") && PortSignature(Palette("Power of E")->inputs) == "Exponent:Number:item" && PortSignature(Palette("Power of E")->outputs) == "Result:Number:item", "Power of E: ports in order");
  auto run = [&](double x) {
    auto r = std::make_unique<Rig>("Power of E");
    r->FeedNums(0, {x});
    return r;
  };
  auto rel = [](double got, double want) { return std::fabs(got - want) <= 1e-13 * std::fabs(want); };
  {
    Rig d("Power of E");
    d.Solve();
    Chk(d.node->error.empty() && rel(d.Num(0), 2.718281828459045), "Power of E: the default exponent 1 gives e");
  }
  struct K { double x, want; };
  const K k[] = {{0, 1}, {1, 2.718281828459045}, {-1, 0.36787944117144233}, {2, 7.38905609893065}, {10, 22026.465794806718}, {-10, 4.5399929762484854e-5}, {0.6931471805599453, 2.0}, {709.782712893384, 1.7976931348622732e308}, {700, 1.0142320547350045e304}};
  for (const K& w : k) {
    auto r = run(w.x);
    BothWays(*r, "Power of E at " + F(w.x), [&](Rig& x, const std::string& what) {
      Chk(x.node->error.empty() && rel(x.Num(0), w.want), what + ": " + F(w.want) + " (got " + F(x.Num(0)) + ")");
    });
  }
  for (double x : {709.79, 710.0, 1e10, 1.0 / 0.0 * 1.0, -1.0 / 0.0 * 1.0, std::nan("")}) {
    auto r = run(x);
    r->Solve();
    Chk(!r->node->error.empty() && r->Out(0).ItemCount() == 0, "Power of E: the exponent " + F(x) + " is flagged, no output");
  }
  {
    auto a = run(-745), b = run(-800);
    a->Solve();
    b->Solve();
    Chk(a->node->error.empty() && a->Num(0) > 0 && a->Num(0) < 1e-322, "Power of E: -745 gives a denormal number without an error");
    Chk(b->node->error.empty() && b->Num(0) == 0, "Power of E: -800 gives 0 without an error");
  }
  {  // inverse of the Natural Logarithm component
    for (double x : {-5.5, 0.25, 3.0, 100.0}) {
      auto e = run(x);
      e->Solve();
      Rig ln("Natural Logarithm");
      ln.FeedNums(0, {e->Num(0)});
      ln.Solve();
      Chk(std::fabs(ln.Num(0) - x) <= 1e-13 * std::fabs(x), "Power of E: the Natural Logarithm of e^" + F(x) + " is " + F(x) + " (got " + F(ln.Num(0)) + ")");
    }
  }
  {
    Rig r("Power of E");
    r.FeedNums(0, {0, 1, 2});
    r.Solve();
    const std::vector<double> got = r.Numbers(0);
    Chk(got.size() == 3 && rel(got[0], 1) && rel(got[1], 2.718281828459045) && rel(got[2], 7.38905609893065), "Power of E: a list of exponents is mapped item by item");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Natural Logarithm. Clauses: (1) ports Value (default 1) in; Result out; the default gives 0; (2) closed forms: ln 1 = 0, ln e = 1, ln 2 = 0.6931471805599453, ln 10 = 2.302585092994046, ln 0.5 = -ln 2, ln 1e300 = 690.7755278982137,
// ln 1e-300 = -690.7755278982137, ln(e^50) = 50 (within 1e-13 relative, 1e-15 absolute near 0); (3) ln(a b) = ln a + ln b for a = 3, b = 7 and ln(x^2) = 2 ln x for x = 1.7; (4) it is the inverse of Power of E (also tested there);
// (5) zero, negative values, NaN and negative infinity are flagged with no output; a tiny positive value 1e-320 (denormal) is accepted and gives -736.8; (6) a list of values is mapped item by item; (7) the same after .dflow save and load.
D8_EXTRA_TEST(Sq24FlowNaturalLogarithmClosedForms) {
  Chk(InPalette("Natural Logarithm", "Maths", "Operators"), "Natural Logarithm is in the palette under Maths > Operators");
  Chk(Palette("Natural Logarithm") && PortSignature(Palette("Natural Logarithm")->inputs) == "Value:Number:item" && PortSignature(Palette("Natural Logarithm")->outputs) == "Result:Number:item", "Natural Logarithm: ports in order");
  auto run = [&](double x) {
    auto r = std::make_unique<Rig>("Natural Logarithm");
    r->FeedNums(0, {x});
    return r;
  };
  auto close = [](double got, double want) { return std::fabs(got - want) <= 1e-13 * std::fabs(want) + 1e-15; };
  {
    Rig d("Natural Logarithm");
    d.Solve();
    Chk(d.node->error.empty() && d.Num(0) == 0, "Natural Logarithm: the default value 1 gives 0");
  }
  struct K { double x, want; };
  const K k[] = {{1, 0}, {2.718281828459045, 1}, {2, 0.6931471805599453}, {10, 2.302585092994046}, {0.5, -0.6931471805599453}, {1e300, 690.7755278982137}, {1e-300, -690.7755278982137}, {5.184705528587072e21, 50}};
  for (const K& w : k) {
    auto r = run(w.x);
    BothWays(*r, "Natural Logarithm of " + F(w.x), [&](Rig& x, const std::string& what) {
      Chk(x.node->error.empty() && close(x.Num(0), w.want), what + ": " + F(w.want) + " (got " + F(x.Num(0)) + ")");
    });
  }
  {
    auto a = run(3), b = run(7), ab = run(21), s = run(1.7), s2 = run(1.7 * 1.7);
    for (Rig* r : {a.get(), b.get(), ab.get(), s.get(), s2.get()}) r->Solve();
    Chk(close(ab->Num(0), a->Num(0) + b->Num(0)), "Natural Logarithm: ln(3 x 7) = ln 3 + ln 7");
    Chk(close(s2->Num(0), 2 * s->Num(0)), "Natural Logarithm: ln(1.7^2) = 2 ln 1.7");
  }
  for (double x : {0.0, -1.0, -1e-300, std::nan(""), -1.0 / 0.0 * 1.0}) {
    auto r = run(x);
    r->Solve();
    Chk(!r->node->error.empty() && r->Out(0).ItemCount() == 0, "Natural Logarithm: the value " + F(x) + " is flagged, no output");
  }
  {
    auto t = run(1e-320);
    t->Solve();
    Chk(t->node->error.empty() && std::fabs(t->Num(0) + 736.8) < 0.05, "Natural Logarithm: a denormal 1e-320 is accepted and gives about -736.8 (got " + F(t->Num(0)) + ")");
    Rig r("Natural Logarithm");
    r.FeedNums(0, {1, 2.718281828459045, 100});
    r.Solve();
    const std::vector<double> got = r.Numbers(0);
    Chk(got.size() == 3 && close(got[0], 0) && close(got[1], 1) && close(got[2], 4.605170185988092), "Natural Logarithm: a list is mapped item by item");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Power of 10. Clauses: (1) ports Exponent (default 0) in; Result out; the default gives 1; (2) closed forms: 10^3 = 1000, 10^-2 = 0.01, 10^0 = 1, 10^0.5 = sqrt 10 = 3.1622776601683795, 10^-0.5 = 0.31622776601683794, 10^15 = 1e15, 10^308 = 1e308,
// 10^308.25 = 1.7782794100389228e308 (within 1e-12 relative); (3) log10(10^x) = x for x = -7.25, 2.5, 100 through the Logarithm component; (4) exponents above 308.2547155599167 (the largest power that fits a double) are flagged with no output: 308.26, 400, 1e10,
// infinity; NaN is flagged; (5) an exponent below about -323.3 underflows to 0 and the node carries a warning (-400: 0 with a warning), while -323 (a denormal 1e-323) gives a positive number with no warning; (6) a list of exponents is mapped item by item; (7) the same after .dflow save and load.
D8_EXTRA_TEST(Sq24FlowPowerOfTenClosedForms) {
  Chk(InPalette("Power of 10", "Maths", "Polynomials"), "Power of 10 is in the palette under Maths > Polynomials");
  Chk(Palette("Power of 10") && PortSignature(Palette("Power of 10")->inputs) == "Exponent:Number:item" && PortSignature(Palette("Power of 10")->outputs) == "Result:Number:item", "Power of 10: ports in order");
  auto run = [&](double x) {
    auto r = std::make_unique<Rig>("Power of 10");
    r->FeedNums(0, {x});
    return r;
  };
  auto rel = [](double got, double want) { return std::fabs(got - want) <= 1e-12 * std::fabs(want); };
  {
    Rig d("Power of 10");
    d.Solve();
    Chk(d.node->error.empty() && d.Num(0) == 1, "Power of 10: the default exponent 0 gives 1");
  }
  struct K { double x, want; };
  const K k[] = {{3, 1000}, {-2, 0.01}, {0, 1}, {0.5, 3.1622776601683795}, {-0.5, 0.31622776601683794}, {15, 1e15}, {308, 1e308}, {308.25, 1.7782794100389228e308}, {-7, 1e-7}};
  for (const K& w : k) {
    auto r = run(w.x);
    BothWays(*r, "Power of 10 at " + F(w.x), [&](Rig& x, const std::string& what) {
      Chk(x.node->error.empty() && rel(x.Num(0), w.want), what + ": " + F(w.want) + " (got " + F(x.Num(0)) + ")");
    });
  }
  for (double x : {-7.25, 2.5, 100.0}) {
    auto p = run(x);
    p->Solve();
    Rig lg("Logarithm");
    lg.FeedNums(0, {p->Num(0)});
    lg.Solve();
    Chk(std::fabs(lg.Num(0) - x) <= 1e-12 * std::fabs(x), "Power of 10: log10 of 10^" + F(x) + " is " + F(x) + " (got " + F(lg.Num(0)) + ")");
  }
  for (double x : {308.26, 400.0, 1e10, 1.0 / 0.0 * 1.0, std::nan("")}) {
    auto r = run(x);
    r->Solve();
    Chk(!r->node->error.empty() && r->Out(0).ItemCount() == 0, "Power of 10: the exponent " + F(x) + " is flagged, no output");
  }
  {
    auto u = run(-400), d = run(-323);
    u->Solve();
    d->Solve();
    Chk(u->node->error.empty() && u->Num(0) == 0 && !u->node->warning.empty(), "Power of 10: -400 underflows to 0 with a warning");
    Chk(d->node->error.empty() && d->Num(0) > 0 && d->Num(0) < 1e-322 && d->node->warning.empty(), "Power of 10: -323 is a positive denormal with no warning");
    Rig r("Power of 10");
    r.FeedNums(0, {0, 1, 2});
    r.Solve();
    const std::vector<double> got = r.Numbers(0);
    Chk(got.size() == 3 && got[0] == 1 && rel(got[1], 10) && rel(got[2], 100), "Power of 10: a list of exponents is mapped item by item");
  }
}

}  // namespace

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
