// Squad "flow", wave 13: colour construction nodes (Colour RGB, Colour XYZ, Colour LAB, Combine Color, Separate Color).
// One test per Register row. Each builds a real Flow graph around the component, solves it headlessly, saves it to .dflow text,
// reloads and solves again. Expected values come from (a) hand-worked cases, (b) a reference sRGB / CIE chain written in this file
// from the published definitions (IEC 61966-2-1 primaries and transfer curve, CIE 1976 L*a*b* with epsilon 216/24389 and kappa
// 24389/27) and run in the OPPOSITE direction to the component (the test goes from display RGB to XYZ / Lab, the component goes
// back), and (c) tables produced by Python's colorsys module (a third-party library: hsv_to_rgb, hls_to_rgb, rgb_to_hsv,
// rgb_to_hls). Nothing is read back from the component under test.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <algorithm>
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

// ------------------------------------------------------------------------------------------------ reference colour chain
// The matrix from linear sRGB to XYZ, solved from the chromaticities with Cramer's rule: find S with  [xr/yr xg/yg xb/yb; 1 1 1; zr/yr zg/yg zb/yb] * S = white (X,Y,Z),
// then the columns are scaled by S. The inverse is the adjugate over the determinant. White xy = (0.3127, 0.3290).
struct RefSpace {
  double M[3][3];
  double Mi[3][3];
  double W[3];
  RefSpace() {
    const double xr = 0.64, yr = 0.33, xg = 0.30, yg = 0.60, xb = 0.15, yb = 0.06, wx = 0.3127, wy = 0.3290;
    W[0] = wx / wy; W[1] = 1.0; W[2] = (1.0 - wx - wy) / wy;
    const double P[3][3] = {{xr / yr, xg / yg, xb / yb}, {1, 1, 1}, {(1 - xr - yr) / yr, (1 - xg - yg) / yg, (1 - xb - yb) / yb}};
    const double dP = Det(P);
    double S[3];
    for (int k = 0; k < 3; ++k) {
      double Q[3][3];
      for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) Q[i][j] = (j == k) ? W[i] : P[i][j];
      S[k] = Det(Q) / dP;
    }
    for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) M[i][j] = P[i][j] * S[j];
    const double dM = Det(M);
    for (int i = 0; i < 3; ++i)
      for (int j = 0; j < 3; ++j) {
        // cofactor of element (j, i) using cyclic indices
        const int r0 = (j + 1) % 3, r1 = (j + 2) % 3, c0 = (i + 1) % 3, c1 = (i + 2) % 3;
        Mi[i][j] = (M[r0][c0] * M[r1][c1] - M[r0][c1] * M[r1][c0]) / dM;
      }
  }
  static double Det(const double a[3][3]) {
    return a[0][0] * (a[1][1] * a[2][2] - a[1][2] * a[2][1]) - a[0][1] * (a[1][0] * a[2][2] - a[1][2] * a[2][0]) + a[0][2] * (a[1][0] * a[2][1] - a[1][1] * a[2][0]);
  }
};
const RefSpace& Ref() { static const RefSpace s; return s; }

double Decode(double c) { return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4); }
double Encode(double l) { return l <= 0.0031308 ? 12.92 * l : 1.055 * std::pow(l, 1.0 / 2.4) - 0.055; }

// display channels (0..1) -> XYZ
void RgbToXyz(const double c[3], double xyz[3]) {
  double lin[3] = {Decode(c[0]), Decode(c[1]), Decode(c[2])};
  for (int i = 0; i < 3; ++i) xyz[i] = Ref().M[i][0] * lin[0] + Ref().M[i][1] * lin[1] + Ref().M[i][2] * lin[2];
}
// XYZ -> CIE L*a*b* (forward direction; the component runs it backwards)
void XyzToLab(const double xyz[3], double lab[3]) {
  const double eps = 216.0 / 24389.0, kappa = 24389.0 / 27.0;
  double f[3];
  for (int i = 0; i < 3; ++i) {
    const double t = xyz[i] / Ref().W[i];
    f[i] = t > eps ? std::cbrt(t) : (kappa * t + 16.0) / 116.0;
  }
  lab[0] = 116.0 * f[1] - 16.0;
  lab[1] = 500.0 * (f[0] - f[1]);
  lab[2] = 200.0 * (f[1] - f[2]);
}

Colour Col(Rig& r, size_t k = 0) {
  const Value v = r.Item(0, k);
  Colour c; c.r = c.g = c.b = -99.f; c.a = -99.f;
  if (v.kind == Kind::Colour) c = v.colour;
  return c;
}
bool ColIs(const Colour& c, double r, double g, double b, double a, double tol) {
  return std::fabs(c.r - r) <= tol && std::fabs(c.g - g) <= tol && std::fabs(c.b - b) <= tol && std::fabs(c.a - a) <= tol;
}
std::string ColText(const Colour& c) {
  char b[96];
  std::snprintf(b, sizeof b, "(%.7g, %.7g, %.7g, %.7g)", c.r, c.g, c.b, c.a);
  return b;
}
}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-DISPLAY-0001 Colour RGB: colour from red, green, blue and alpha channels (0..255).
// Clauses: (1) the stored channel is value / 255 for R, G, B and A in that order; (2) defaults are black and alpha 255 (opaque);
// (3) values below 0 become 0 and above 255 become 255 (clamp, each channel on its own); (4) the output has colour kind; (5) the
// values survive the .dflow save. Oracle: 255 -> 1, 0 -> 0, 51 -> 0.2, 102 -> 0.4, 204 -> 0.8 (51 x 5 = 255), 128 -> 128/255 = 0.50196078,
// alpha 0 -> 0, alpha 191 -> 0.7490196. Negative controls: red and blue are not swapped (R=255 only gives (1,0,0)); a fractional channel 127.5 is half.
D8_EXTRA_TEST(Sq13FlowColourRgbChannelsOver255) {
  Chk(InPalette("Colour RGB", "Display", "Colour"), "Colour RGB is in the palette under Display > Colour");
  Chk(Documented("Colour RGB"), "Colour RGB carries a description in the palette");
  struct Row { double r, g, b, a; double er, eg, eb, ea; };
  const Row rows[] = {
      {255, 0, 0, 255, 1, 0, 0, 1},
      {0, 255, 0, 255, 0, 1, 0, 1},
      {0, 0, 255, 255, 0, 0, 1, 1},
      {51, 102, 204, 255, 0.2, 0.4, 0.8, 1},
      {128, 64, 32, 191, 128.0 / 255.0, 64.0 / 255.0, 32.0 / 255.0, 191.0 / 255.0},
      {0, 0, 0, 0, 0, 0, 0, 0},
      {127.5, 127.5, 127.5, 127.5, 0.5, 0.5, 0.5, 0.5},
      {-10, 300, 255.0001, -1, 0, 1, 1, 0},     // each channel is clamped on its own, alpha below 0 gives 0
      {1e9, -1e9, 0, 1e9, 1, 0, 0, 1},
  };
  for (const Row& w : rows) {
    Rig r("Colour RGB");
    Chk(r.node != nullptr, "Colour RGB can be added to a graph");
    if (!r.node) return;
    r.Set(0, N(w.r)); r.Set(1, N(w.g)); r.Set(2, N(w.b)); r.Set(3, N(w.a));
    BothWays(r, "Colour RGB " + Join({w.r, w.g, w.b, w.a}), [&](Rig& x, const std::string& what) {
      Chk(x.Items(0).size() == 1 && x.Item(0).kind == Kind::Colour, what + ": one colour value");
      Chk(ColIs(Col(x), w.er, w.eg, w.eb, w.ea, 1e-6), what + ": channels over 255 (got " + ColText(Col(x)) + ")");
    });
  }
  // defaults: black, opaque
  Rig d("Colour RGB");
  d.Solve();
  Chk(ColIs(Col(d), 0, 0, 0, 1, 1e-6), "with nothing typed the colour is opaque black (got " + ColText(Col(d)) + ")");
  // a channel that is not a number counts as its default: 0, and 255 for alpha
  Rig t("Colour RGB");
  t.Set(0, T("abc")); t.Set(1, T("")); t.Set(2, N(51)); t.Set(3, T("x"));
  t.Solve();
  Chk(ColIs(Col(t), 0, 0, 0.2, 1, 1e-6), "channels that are not numbers count as 0 and alpha as 255: (0,0,0.2,1) (got " + ColText(Col(t)) + ")");
  // only alpha typed: the colour channels stay 0
  Rig a("Colour RGB");
  a.Set(3, N(51));
  a.Solve();
  Chk(ColIs(Col(a), 0, 0, 0, 0.2, 1e-6), "alpha alone: (0,0,0,0.2) (got " + ColText(Col(a)) + ")");
  // lists: three reds give three colours in order
  Rig l("Colour RGB");
  l.FeedNums(0, {0, 51, 255});
  l.Solve();
  Chk(l.Items(0).size() == 3 && Col(l, 0).r == 0.f && std::fabs(Col(l, 1).r - 0.2) < 1e-6 && Col(l, 2).r == 1.f && Col(l, 2).g == 0.f, "a list of red values gives one colour each, in order");
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-DISPLAY-0005 Colour XYZ: colour from CIE XYZ (Y = 1 for white) in sRGB (IEC 61966-2-1).
// Clauses: (1) XYZ -> linear RGB by the inverse of the primaries matrix, then clamp 0..1 and the sRGB curve; checked by taking display
// colours c, converting them FORWARD with the reference chain of this file (decode curve, primaries matrix) and expecting the component to return c within 1e-6
// (grid of 0, 3, 8, 10, 11, 40, 128, 200, 255 per channel in distinct combinations, which crosses the curve's linear toe at 0.04045 and
// the 0.0031308 threshold and keeps the channels distinguishable); (2) the white point (0.3127/0.3290, 1, (1-0.3127-0.3290)/0.3290) gives (1,1,1) and 0,0,0 gives black; (3) the red primary's XYZ
// column gives (1,0,0), likewise green and blue; (4) a hand-worked toe value: XYZ = 0.002 x white gives linear 0.002 per channel and 12.92 x 0.002 = 0.02584;
// (5) XYZ outside the gamut is clamped to 0..1 per channel and the node carries a warning, while an in-gamut colour has none; (6) alpha 0..1 passes on, clamped, default 1;
// (7) the values survive the .dflow save. Negative controls: the XYZ of display (255,0,0) does not give (0,0,255) (channel order) and XYZ of mid grey is not the grey of the same number.
D8_EXTRA_TEST(Sq13FlowColourXyzMatchesSrgb) {
  Chk(InPalette("Colour XYZ", "Display", "Colour"), "Colour XYZ is in the palette under Display > Colour");
  Chk(Documented("Colour XYZ"), "Colour XYZ carries a description in the palette");
  const double lv[] = {0, 3, 8, 10, 11, 40, 128, 200, 255};
  int count = 0;
  for (int i = 0; i < 9; ++i) {
    for (int j = 0; j < 9; j += 2) {
      const int k = (i * 5 + j * 3) % 9;
      const double c[3] = {lv[i] / 255.0, lv[j] / 255.0, lv[k] / 255.0};
      double xyz[3];
      RgbToXyz(c, xyz);
      Rig r("Colour XYZ");
      if (!r.node) { Chk(false, "Colour XYZ can be added to a graph"); return; }
      r.Set(0, N(xyz[0])); r.Set(1, N(xyz[1])); r.Set(2, N(xyz[2]));
      r.Solve();
      Chk(ColIs(Col(r), c[0], c[1], c[2], 1, 1e-6), "XYZ of display " + Join({lv[i], lv[j], lv[k]}) + " returns the colour (got " + ColText(Col(r)) + ")");
      Chk(r.node->warning.empty(), "an in-gamut colour has no warning: " + r.node->warning);
      ++count;
    }
  }
  Chk(count >= 40, "the grid has enough colours");
  // reload keeps the typed values
  {
    const double c[3] = {200.0 / 255.0, 40.0 / 255.0, 11.0 / 255.0};
    double xyz[3];
    RgbToXyz(c, xyz);
    Rig r("Colour XYZ");
    r.Set(0, N(xyz[0])); r.Set(1, N(xyz[1])); r.Set(2, N(xyz[2])); r.Set(3, N(0.25));
    BothWays(r, "Colour XYZ typed", [&](Rig& x, const std::string& w) {
      Chk(ColIs(Col(x), c[0], c[1], c[2], 0.25, 1e-6), w + ": colour and alpha 0.25 (got " + ColText(Col(x)) + ")");
    });
  }
  // white point and black
  const double wx = 0.3127 / 0.3290, wz = (1 - 0.3127 - 0.3290) / 0.3290;
  {
    Rig r("Colour XYZ");
    r.Set(0, N(wx)); r.Set(1, N(1)); r.Set(2, N(wz));
    r.Solve();
    Chk(ColIs(Col(r), 1, 1, 1, 1, 1e-6), "the D65 white point gives white (got " + ColText(Col(r)) + ")");
    Chk(r.node->warning.empty(), "white is inside the gamut: no warning");
    Rig z("Colour XYZ");
    z.Solve();
    Chk(ColIs(Col(z), 0, 0, 0, 1, 1e-6), "XYZ 0,0,0 is black, opaque (got " + ColText(Col(z)) + ")");
  }
  // primaries: XYZ of a primary is its chromaticity column  (x/y, 1, z/y) scaled by its luminance; with the matrix derived in this file the
  // linear-red column is M[:,0]
  for (int p = 0; p < 3; ++p) {
    Rig r("Colour XYZ");
    r.Set(0, N(Ref().M[0][p])); r.Set(1, N(Ref().M[1][p])); r.Set(2, N(Ref().M[2][p]));
    r.Solve();
    Chk(ColIs(Col(r), p == 0, p == 1, p == 2, 1, 1e-6), "the primary column " + std::to_string(p) + " gives that pure primary (got " + ColText(Col(r)) + ")");
  }
  // toe: 0.002 x white -> linear 0.002 -> 12.92 x 0.002 = 0.02584 per channel (hand arithmetic)
  {
    Rig r("Colour XYZ");
    r.Set(0, N(0.002 * wx)); r.Set(1, N(0.002)); r.Set(2, N(0.002 * wz));
    r.Solve();
    Chk(ColIs(Col(r), 0.02584, 0.02584, 0.02584, 1, 1e-6), "the linear toe of the sRGB curve: 0.002 -> 0.02584 (got " + ColText(Col(r)) + ")");
  }
  // out of gamut: Y = 1 with X = Z = 0 needs a negative red and blue: red and blue clamp to 0; linear green = 1.0 + (a negative) ...
  {
    Rig r("Colour XYZ");
    r.Set(0, N(0)); r.Set(1, N(1)); r.Set(2, N(0));
    r.Solve();
    Chk(!r.node->warning.empty(), "XYZ (0,1,0) lies outside the sRGB gamut: the node carries a warning");
    Chk(Col(r).r >= 0.f && Col(r).r <= 1.f && Col(r).g >= 0.f && Col(r).g <= 1.f && Col(r).b >= 0.f && Col(r).b <= 1.f, "the channels are clamped to 0..1");
    Chk(Col(r).r == 0.f, "the red of XYZ (0,1,0) is negative and clamps to 0 (got " + ColText(Col(r)) + ")");
    // above 1: twice the white is linear 2 -> clamps to 1 with a warning
    Rig t("Colour XYZ");
    t.Set(0, N(2 * wx)); t.Set(1, N(2)); t.Set(2, N(2 * wz));
    t.Solve();
    Chk(ColIs(Col(t), 1, 1, 1, 1, 1e-6) && !t.node->warning.empty(), "twice white clamps to white with a warning (got " + ColText(Col(t)) + ")");
  }
  // values that are not numbers count as 0 (alpha: 1)
  {
    Rig t("Colour XYZ");
    t.Set(0, T("abc")); t.Set(1, T("")); t.Set(2, T("z")); t.Set(3, T("q"));
    t.Solve();
    Chk(ColIs(Col(t), 0, 0, 0, 1, 1e-6), "XYZ that are not numbers count as 0 and alpha as 1: opaque black (got " + ColText(Col(t)) + ")");
  }
  // the gamut edge: a linear channel within 1e-9 of 0 or 1 is inside (rounding), 2e-9 beyond is outside and warned
  for (double d : {5e-10, -5e-10, 2e-9, -2e-9}) {
    const double lin = d > 0 ? 1.0 + d : d;           // red channel just above 1, or just below 0
    Rig e("Colour XYZ");
    e.Set(0, N(Ref().M[0][0] * lin)); e.Set(1, N(Ref().M[1][0] * lin)); e.Set(2, N(Ref().M[2][0] * lin));
    e.Solve();
    const bool outside = std::fabs(d) > 1e-9;
    Chk(e.node->warning.empty() == !outside, "linear red " + std::to_string(lin) + (outside ? " is outside the gamut: warning" : " is inside (rounding): no warning"));
  }
  // alpha: clamped 0..1
  {
    Rig lo("Colour XYZ"), hi("Colour XYZ");
    lo.Set(3, N(-0.5)); hi.Set(3, N(1.5));
    lo.Solve(); hi.Solve();
    Chk(Col(lo).a == 0.f && Col(hi).a == 1.f, "alpha is clamped to 0..1");
  }
  // negative controls: the channel order and the grey are not mixed up
  {
    const double c[3] = {1, 0, 0};
    double xyz[3];
    RgbToXyz(c, xyz);
    Rig r("Colour XYZ");
    r.Set(0, N(xyz[0])); r.Set(1, N(xyz[1])); r.Set(2, N(xyz[2]));
    r.Solve();
    Chk(!ColIs(Col(r), 0, 0, 1, 1, 0.1), "negative control: red is not returned as blue");
    const double g[3] = {0.5, 0.5, 0.5};
    RgbToXyz(g, xyz);
    Chk(std::fabs(xyz[1] - 0.5) > 0.2, "negative control: the luminance of display grey 0.5 is far from 0.5 (the curve matters; 0.2140 expected)");
    Rig m("Colour XYZ");
    m.Set(0, N(xyz[0])); m.Set(1, N(xyz[1])); m.Set(2, N(xyz[2]));
    m.Solve();
    Chk(ColIs(Col(m), 0.5, 0.5, 0.5, 1, 1e-6), "the XYZ of display grey 0.5 gives grey 0.5 back (got " + ColText(Col(m)) + ")");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-DISPLAY-0006 Colour LAB: colour from CIE L*a*b* against the sRGB D65 white.
// Clauses: (1) the colour returned for Lab values computed from a display colour c by the FORWARD reference chain of this file equals c within 1e-5
// (display grid including the Lab toe below L = 8 where Y = L / kappa, and low-light blues whose X and Z fall in the f-linear branch); (2) L = 100, a = b = 0 is white, L = 0 is black whatever a and b are;
// (3) L = 50, a = b = 0 gives equal channels whose value is the sRGB encoding of ((50+16)/116)^3 (hand: Y = 0.18419, grey 0.4663); (4) out-of-gamut values (L 50, a 100, b 100) are clamped into 0..1 and warned, in-gamut ones are not;
// (5) L above 100 behaves as 100 and below 0 as 0; (6) alpha 0..1 clamps and defaults to 1; (7) typed values survive the .dflow save. Negative controls: a and b are not swapped (Lab of a reddish and of a yellowish colour give different channels);
// mid grey is not returned as 0.5 lightness.
D8_EXTRA_TEST(Sq13FlowColourLabMatchesCie) {
  Chk(InPalette("Colour LAB", "Display", "Colour"), "Colour LAB is in the palette under Display > Colour");
  Chk(Documented("Colour LAB"), "Colour LAB carries a description in the palette");
  const double lv[] = {0, 2, 5, 8, 15, 40, 90, 128, 200, 255};
  int count = 0;
  for (int i = 0; i < 10; ++i)
    for (int j = 0; j < 10; j += 3)
      for (int k = 0; k < 10; k += 4) {
        const double c[3] = {lv[i] / 255.0, lv[j] / 255.0, lv[(k + i) % 10] / 255.0};
        double xyz[3], lab[3];
        RgbToXyz(c, xyz);
        XyzToLab(xyz, lab);
        Rig r("Colour LAB");
        if (!r.node) { Chk(false, "Colour LAB can be added to a graph"); return; }
        r.Set(0, N(lab[0])); r.Set(1, N(lab[1])); r.Set(2, N(lab[2]));
        r.Solve();
        Chk(ColIs(Col(r), c[0], c[1], c[2], 1, 1e-5), "Lab of display " + Join({lv[i], lv[j], lv[(k + i) % 10]}) + " returns the colour (got " + ColText(Col(r)) + ")");
        ++count;
      }
  Chk(count >= 100, "the Lab grid has enough colours");
  // reload keeps the typed values
  {
    double xyz[3], lab[3];
    const double c[3] = {200.0 / 255.0, 15.0 / 255.0, 128.0 / 255.0};
    RgbToXyz(c, xyz);
    XyzToLab(xyz, lab);
    Rig r("Colour LAB");
    r.Set(0, N(lab[0])); r.Set(1, N(lab[1])); r.Set(2, N(lab[2])); r.Set(3, N(0.75));
    BothWays(r, "Colour LAB typed", [&](Rig& x, const std::string& w) {
      Chk(ColIs(Col(x), c[0], c[1], c[2], 0.75, 1e-5), w + ": colour and alpha 0.75 (got " + ColText(Col(x)) + ")");
    });
  }
  // white, black
  {
    Rig w("Colour LAB");
    w.Set(0, N(100));
    w.Solve();
    Chk(ColIs(Col(w), 1, 1, 1, 1, 1e-6) && w.node->warning.empty(), "L 100, a 0, b 0 is white (got " + ColText(Col(w)) + ")");
    Rig b("Colour LAB");
    b.Set(0, N(0)); b.Set(1, N(0)); b.Set(2, N(0));
    b.Solve();
    Chk(ColIs(Col(b), 0, 0, 0, 1, 1e-6), "L 0 is black (got " + ColText(Col(b)) + ")");
    Rig d("Colour LAB");
    d.Solve();
    Chk(ColIs(Col(d), 0, 0, 0, 1, 1e-6), "all defaults give opaque black");
    // L above 100 acts as exactly 100: with a strong blue shift the red and green still depend on L, so L 130 must equal L 100 and differ from L 90
    Rig l100("Colour LAB"), l130("Colour LAB"), l90("Colour LAB");
    l100.Set(0, N(100)); l100.Set(2, N(-30));
    l130.Set(0, N(130)); l130.Set(2, N(-30));
    l90.Set(0, N(90)); l90.Set(2, N(-30));
    l100.Solve(); l130.Solve(); l90.Solve();
    Chk(ColIs(Col(l130), Col(l100).r, Col(l100).g, Col(l100).b, 1, 1e-7) && Col(l100).r < 0.99 && Col(l100).r > 0.5, "L 130 gives the same colour as L 100 (red " + std::to_string(Col(l100).r) + " vs " + std::to_string(Col(l130).r) + ")");
    Chk(!ColIs(Col(l90), Col(l100).r, Col(l100).g, Col(l100).b, 1, 0.01), "negative control: L 90 is a different colour from L 100");
    Rig hi("Colour LAB"), lo("Colour LAB");
    hi.Set(0, N(250)); lo.Set(0, N(-30));
    hi.Solve(); lo.Solve();
    Chk(ColIs(Col(hi), 1, 1, 1, 1, 1e-6), "L above 100 is taken as 100 (got " + ColText(Col(hi)) + ")");
    Chk(ColIs(Col(lo), 0, 0, 0, 1, 1e-6), "L below 0 is taken as 0 (got " + ColText(Col(lo)) + ")");
  }
  // L 50 grey: hand arithmetic Y = (66/116)^3, then the sRGB curve
  {
    const double y = std::pow(66.0 / 116.0, 3.0);
    Chk(std::fabs(y - 0.18419) < 1e-5, "hand arithmetic: Y of L 50 is 0.18419");
    const double g = 1.055 * std::pow(y, 1.0 / 2.4) - 0.055;
    Chk(std::fabs(g - 0.4663) < 1e-4, "hand arithmetic: the grey is 0.4663");
    Rig r("Colour LAB");
    r.Set(0, N(50)); r.Set(1, N(0)); r.Set(2, N(0));
    r.Solve();
    Chk(ColIs(Col(r), g, g, g, 1, 1e-6), "L 50 neutral is grey " + std::to_string(g) + " (got " + ColText(Col(r)) + ")");
  }
  // gamut
  {
    Rig r("Colour LAB");
    r.Set(0, N(50)); r.Set(1, N(100)); r.Set(2, N(100));
    r.Solve();
    const Colour c = Col(r);
    Chk(!r.node->warning.empty(), "Lab 50, 100, 100 is outside the sRGB gamut: warning");
    Chk(c.r >= 0 && c.r <= 1 && c.g >= 0 && c.g <= 1 && c.b >= 0 && c.b <= 1 && c.r == 1.f, "the channels are clamped to 0..1, the red to 1 (got " + ColText(c) + ")");
  }
  // values that are not numbers count as 0 (alpha: 1)
  {
    Rig t("Colour LAB");
    t.Set(0, T("abc")); t.Set(1, T("")); t.Set(2, T("z")); t.Set(3, T("q"));
    t.Solve();
    Chk(ColIs(Col(t), 0, 0, 0, 1, 1e-6), "Lab values that are not numbers count as 0 and alpha as 1: opaque black (got " + ColText(Col(t)) + ")");
  }
  // alpha
  {
    Rig lo("Colour LAB"), hi("Colour LAB");
    lo.Set(3, N(-2)); hi.Set(3, N(7));
    lo.Solve(); hi.Solve();
    Chk(Col(lo).a == 0.f && Col(hi).a == 1.f, "alpha is clamped to 0..1");
  }
  // a and b are not interchangeable: reddish (a>0) versus yellowish (b>0)
  {
    Rig p("Colour LAB"), q("Colour LAB");
    p.Set(0, N(60)); p.Set(1, N(40)); p.Set(2, N(0));
    q.Set(0, N(60)); q.Set(1, N(0)); q.Set(2, N(40));
    p.Solve(); q.Solve();
    // from the definitions: positive a pushes towards red (R above G), positive b towards yellow (blue the smallest channel)
    Chk(Col(p).r > Col(p).g && Col(p).r > Col(p).b, "positive a pushes towards red (got " + ColText(Col(p)) + ")");
    Chk(Col(q).b < Col(q).r && Col(q).b < Col(q).g && Col(q).r > Col(q).b + 0.1, "positive b pushes towards yellow: blue is the smallest channel (got " + ColText(Col(q)) + ")");
  }
}

namespace {
// Python colorsys tables (hsv_to_rgb(h, s, v) and hls_to_rgb(h, l, s) evaluated at these inputs).
struct HsRow { double h, s, v, r, g, b; };
const HsRow kHsv[] = {
    {0, 1, 1, 1, 0, 0},
    {0.33333333333333331, 1, 1, 0, 1, 0},
    {0.66666666666666663, 1, 1, 0, 0, 1},
    {0.5, 0.5, 1, 0.5, 1, 1},
    {0.1, 0.8, 0.6, 0.6, 0.408, 0.12},
    {0.9, 0.3, 0.4, 0.4, 0.28, 0.352},
    {0.75, 1, 0.5, 0.25, 0, 0.5},
    {0.25, 0, 0.7, 0.7, 0.7, 0.7},
    {0.4, 0.65, 0, 0, 0, 0},
    {0.05, 0.5, 0.95, 0.95, 0.6175, 0.475},
    {0.58, 0.21, 0.77, 0.6083, 0.692384, 0.77},
    {0.999, 1, 1, 1, 0, 0.006},
    {0.17, 0.9, 0.3, 0.2946, 0.3, 0.03},
};
const HsRow kHsl[] = {  // h, s, l -> r, g, b
    {0, 1, 0.5, 1, 0, 0},
    {0.5, 1, 0.5, 0, 1, 1},
    {0.33333333333333331, 1, 0.25, 0, 0.5, 0},
    {0, 0.5, 0.5, 0.75, 0.25, 0.25},
    {0.8, 0.6, 0.7, 0.808, 0.52, 0.88},
    {0.12, 0.4, 0.2, 0.28, 0.2352, 0.12},
    {0.66, 0.9, 0.85, 0.715, 0.7258, 0.985},
    {0.3, 0, 0.4, 0.4, 0.4, 0.4},
    {0.95, 0.7, 0.35, 0.595, 0.105, 0.252},
    {0.45, 0.25, 0.6, 0.5, 0.7, 0.64},
    {0.2, 1, 0, 0, 0, 0},
    {0.2, 1, 1, 1, 1, 1},
    {0.62, 0.33, 0.44, 0.2948, 0.376112, 0.5852},
};
}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// D8-BLENDER-CENSUS-0424 Combine Color: make a colour from channels (modes RGB, HSV, HSL).
// Clauses: (1) mode 0 (the default) takes red, green, blue as they are, no clamping (1.5 stays 1.5, -0.25 stays -0.25), alpha passes on (default 1);
// (2) mode 1 is HSV: Python colorsys.hsv_to_rgb on a 13-row table (primaries, a mid blend, grey for s = 0, black for v = 0) within 1e-6, hue wraps (1.25 = 0.25, -0.25 = 0.75, 2 = 0), saturation clamps to 0..1 (2 gives the same as 1,
// -1 as 0), the value is not clamped (v 2 at s 1, h 0 gives (2,0,0)); (3) mode 2 is HSL: colorsys.hls_to_rgb on a 13-row table, hue wraps the same way, lightness 1 gives white and 0 black for any hue, lightness above 1 is white and below 0 black (clamp),
// saturation clamps; (4) a mode other than 0, 1, 2 is flagged and gives no colour, a mode or alpha that is not a number counts as 0 / 1 and an infinite hue as 0; (5) every mode survives the .dflow save. Negative controls: HSV and HSL tables differ for the same triple (0.8, 0.6, 0.7), the mode is not ignored.
D8_EXTRA_TEST(Sq13FlowCombineColorModes) {
  Chk(InPalette("Combine Color", "Blender Geometry", "Utilities"), "Combine Color is in the palette under Blender Geometry > Utilities");
  Chk(Documented("Combine Color"), "Combine Color carries a description in the palette");
  // RGB
  {
    Rig r("Combine Color");
    if (!r.node) { Chk(false, "Combine Color can be added to a graph"); return; }
    r.Set(1, N(1.5)); r.Set(2, N(-0.25)); r.Set(3, N(0.125)); r.Set(4, N(0.3));
    BothWays(r, "Combine Color RGB", [&](Rig& x, const std::string& w) {
      Chk(x.Item(0).kind == Kind::Colour && ColIs(Col(x), 1.5, -0.25, 0.125, 0.3, 1e-6), w + ": channels pass on unclamped with alpha (got " + ColText(Col(x)) + ")");
    });
    Rig d("Combine Color");
    d.Solve();
    Chk(ColIs(Col(d), 0, 0, 0, 1, 1e-6), "defaults: mode RGB, black, alpha 1 (got " + ColText(Col(d)) + ")");
  }
  // HSV and HSL tables
  for (int mode = 1; mode <= 2; ++mode) {
    const HsRow* tab = mode == 1 ? kHsv : kHsl;
    for (int i = 0; i < 13; ++i) {
      Rig r("Combine Color");
      r.Set(0, I(mode)); r.Set(1, N(tab[i].h)); r.Set(2, N(tab[i].s)); r.Set(3, N(tab[i].v)); r.Set(4, N(0.5));
      r.Solve();
      Chk(ColIs(Col(r), tab[i].r, tab[i].g, tab[i].b, 0.5, 1e-6), std::string(mode == 1 ? "HSV" : "HSL") + " row " + std::to_string(i) + " matches colorsys (got " + ColText(Col(r)) + ")");
    }
    Rig s("Combine Color");
    s.Set(0, I(mode)); s.Set(1, N(tab[4].h)); s.Set(2, N(tab[4].s)); s.Set(3, N(tab[4].v));
    BothWays(s, std::string(mode == 1 ? "HSV" : "HSL") + " reload", [&](Rig& x, const std::string& w) {
      Chk(ColIs(Col(x), tab[4].r, tab[4].g, tab[4].b, 1, 1e-6), w + ": the mode and values survive the save (got " + ColText(Col(x)) + ")");
    });
  }
  // negative control: the same triple in the two modes
  {
    Rig a("Combine Color"), b("Combine Color");
    a.Set(0, I(1)); a.Set(1, N(0.8)); a.Set(2, N(0.6)); a.Set(3, N(0.7));
    b.Set(0, I(2)); b.Set(1, N(0.8)); b.Set(2, N(0.6)); b.Set(3, N(0.7));
    a.Solve(); b.Solve();
    Chk(!ColIs(Col(a), Col(b).r, Col(b).g, Col(b).b, 1, 0.01), "negative control: HSV and HSL give different colours for the same numbers");
  }
  // hue wraps; saturation and lightness clamp; HSV value is not clamped
  struct Hw { double h; double r, g, b; };
  const Hw wraps[] = {{1.25, 0.5, 1, 0}, {-0.25, 0.5, 0, 1}, {2.0, 1, 0, 0}, {1.0, 1, 0, 0}, {-1.0, 1, 0, 0}, {3.5, 0, 1, 1}};
  for (int mode = 1; mode <= 2; ++mode)
    for (const Hw& w : wraps) {
      Rig r("Combine Color");
      r.Set(0, I(mode)); r.Set(1, N(w.h)); r.Set(2, N(1)); r.Set(3, N(mode == 1 ? 1.0 : 0.5));
      r.Solve();
      Chk(ColIs(Col(r), w.r, w.g, w.b, 1, 1e-6), std::string(mode == 1 ? "HSV" : "HSL") + " hue " + std::to_string(w.h) + " wraps (got " + ColText(Col(r)) + ")");
    }
  for (int mode = 1; mode <= 2; ++mode) {
    const double third = mode == 1 ? 1.0 : 0.5;
    Rig hi("Combine Color"), lo("Combine Color");
    hi.Set(0, I(mode)); hi.Set(1, N(0)); hi.Set(2, N(2)); hi.Set(3, N(third));
    lo.Set(0, I(mode)); lo.Set(1, N(0.3)); lo.Set(2, N(-1)); lo.Set(3, N(mode == 1 ? 0.6 : 0.5));
    hi.Solve(); lo.Solve();
    Chk(ColIs(Col(hi), 1, 0, 0, 1, 1e-6), "saturation 2 is taken as 1: pure red (got " + ColText(Col(hi)) + ")");
    Chk(Col(lo).r == Col(lo).g && Col(lo).g == Col(lo).b, "saturation -1 is taken as 0: grey (got " + ColText(Col(lo)) + ")");
  }
  {
    Rig v("Combine Color");
    v.Set(0, I(1)); v.Set(1, N(0)); v.Set(2, N(1)); v.Set(3, N(2));
    v.Solve();
    Chk(ColIs(Col(v), 2, 0, 0, 1, 1e-6), "HSV value 2 is not clamped: (2,0,0) (got " + ColText(Col(v)) + ")");
    Rig w("Combine Color"), k("Combine Color"), w2("Combine Color"), k2("Combine Color");
    w.Set(0, I(2)); w.Set(1, N(0.37)); w.Set(2, N(0.8)); w.Set(3, N(1));
    k.Set(0, I(2)); k.Set(1, N(0.37)); k.Set(2, N(0.8)); k.Set(3, N(0));
    w2.Set(0, I(2)); w2.Set(1, N(0.37)); w2.Set(2, N(0.8)); w2.Set(3, N(1.7));
    k2.Set(0, I(2)); k2.Set(1, N(0.37)); k2.Set(2, N(0.8)); k2.Set(3, N(-0.7));
    w.Solve(); k.Solve(); w2.Solve(); k2.Solve();
    Chk(ColIs(Col(w), 1, 1, 1, 1, 1e-6) && ColIs(Col(k), 0, 0, 0, 1, 1e-6), "HSL lightness 1 is white and 0 is black for any hue");
    Chk(ColIs(Col(w2), 1, 1, 1, 1, 1e-6) && ColIs(Col(k2), 0, 0, 0, 1, 1e-6), "HSL lightness above 1 is white and below 0 is black (clamped)");
  }
  // values that are not numbers: the mode counts as 0 (RGB), the alpha as 1, an infinite hue as 0 (red)
  {
    Rig n("Combine Color");
    n.Set(0, T("x")); n.Set(1, N(0.25)); n.Set(2, N(0.5)); n.Set(3, N(0.75)); n.Set(4, T("q"));
    n.Solve();
    Chk(ColIs(Col(n), 0.25, 0.5, 0.75, 1, 1e-6), "a mode and an alpha that are not numbers count as RGB and 1 (got " + ColText(Col(n)) + ")");
    // a hue a hair below 0 wraps to 1.0 in floating point and must still be red
    Rig hair("Combine Color");
    hair.Set(0, I(1)); hair.Set(1, N(-1e-20)); hair.Set(2, N(1)); hair.Set(3, N(1));
    hair.Solve();
    Chk(ColIs(Col(hair), 1, 0, 0, 1, 1e-6), "a hue of -1e-20 is red, not magenta (got " + ColText(Col(hair)) + ")");
    Rig inf("Combine Color");
    inf.Set(0, I(1)); inf.Set(1, N(HUGE_VAL)); inf.Set(2, N(1)); inf.Set(3, N(1));
    inf.Solve();
    Chk(ColIs(Col(inf), 1, 0, 0, 1, 1e-6), "an infinite hue counts as 0: red (got " + ColText(Col(inf)) + ")");
  }
  // bad mode
  for (int bad : {3, -1, 7}) {
    Rig r("Combine Color");
    r.Set(0, I(bad)); r.Set(1, N(0.5));
    r.Solve();
    Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0, "mode " + std::to_string(bad) + " is flagged and gives no colour");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-BLENDER-CENSUS-0425 Separate Color: split a colour into channels (modes RGB, HSV, HSL).
// Clauses: (1) mode 0 (default) outputs red, green, blue and alpha of the colour, including channels above 1 (2,1,0 stays 2,1,0) and alpha (0.25 comes out 0.25, also after the .dflow save);
// (2) mode 1 outputs hue, saturation, value as Python colorsys.rgb_to_hsv on a 13-row table (primaries, greys, black, white, mixed colours) within 1e-6, hue 0 for greys, saturation 0 for black;
// (3) mode 2 outputs hue, saturation, lightness as colorsys.rgb_to_hls on the same table (hls gives l before s: the table lists them in this node's order); (4) HDR colour (2,1,0) in HSV is hue 1/12, saturation 1, value 2 (hand: (g-b)/(max-min)/6, (max-min)/max);
// (5) another mode is flagged with no output; (6) Combine Color of the Separate Color output in the same mode gives the colour back (round trip in all three modes, 13 colours). Negative controls: HSV saturation differs from HSL saturation for the same colour.
namespace {
struct SepRow { double r, g, b, h1, s1, v1, h2, s2, l2; };
const SepRow kSep[] = {
    {1, 0, 0, 0, 1, 1, 0, 1, 0.5},
    {0, 1, 0, 0.33333333333333331, 1, 1, 0.33333333333333331, 1, 0.5},
    {0, 0, 1, 0.66666666666666663, 1, 1, 0.66666666666666663, 1, 0.5},
    {0.2, 0.4, 0.6, 0.58333333333333337, 0.66666666666666663, 0.6, 0.58333333333333337, 0.5, 0.4},
    {0.9, 0.5, 0.1, 0.083333333333333329, 0.88888888888888895, 0.9, 0.083333333333333329, 0.8, 0.5},
    {0.3, 0.3, 0.3, 0, 0, 0.3, 0, 0, 0.3},
    {1, 1, 1, 0, 0, 1, 0, 0, 1},
    {0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0.5, 0.1, 0.8, 0.76190476190476186, 0.875, 0.8, 0.76190476190476186, 0.77777777777777779, 0.45},
    {0.7, 0.7, 0.2, 0.16666666666666666, 0.7142857142857143, 0.7, 0.16666666666666666, 0.55555555555555558, 0.45},
    {0.25, 0.75, 0.5, 0.41666666666666669, 0.66666666666666663, 0.75, 0.41666666666666669, 0.5, 0.5},
    {0.8, 0.2, 0.4, 0.94444444444444442, 0.75, 0.8, 0.94444444444444442, 0.6, 0.5},
    {0.15, 0.05, 0.05, 0, 0.66666666666666663, 0.15, 0, 0.5, 0.1},
};
}  // namespace

D8_EXTRA_TEST(Sq13FlowSeparateColorModes) {
  Chk(InPalette("Separate Color", "Blender Geometry", "Utilities"), "Separate Color is in the palette under Blender Geometry > Utilities");
  Chk(Documented("Separate Color"), "Separate Color carries a description in the palette");
  Colour hdr; hdr.r = 2.f; hdr.g = 1.f; hdr.b = 0.f; hdr.a = 0.25f;
  {
    Rig r("Separate Color");
    if (!r.node) { Chk(false, "Separate Color can be added to a graph"); return; }
    r.Set(0, Value::ColourV(hdr));
    BothWays(r, "Separate Color RGB", [&](Rig& x, const std::string& w) {
      Chk(Near(x.Num(0), 2, 1e-6) && Near(x.Num(1), 1, 1e-6) && Near(x.Num(2), 0, 1e-6) && Near(x.Num(3), 0.25, 1e-6),
          w + ": red 2, green 1, blue 0, alpha 0.25 (got " + Join({x.Num(0), x.Num(1), x.Num(2), x.Num(3)}) + ")");
    });
    Rig d("Separate Color");
    d.Solve();
    Chk(Near(d.Num(0), 0, 1e-6) && Near(d.Num(3), 1, 1e-6), "default colour is opaque black: alpha 1 (got " + Join({d.Num(0), d.Num(3)}) + ")");
  }
  // HDR in HSV
  {
    Rig r("Separate Color");
    r.Set(0, Value::ColourV(hdr)); r.Set(1, I(1));
    BothWays(r, "Separate Color HSV of (2,1,0)", [&](Rig& x, const std::string& w) {
      Chk(Near(x.Num(0), 1.0 / 12.0, 1e-6) && Near(x.Num(1), 1, 1e-6) && Near(x.Num(2), 2, 1e-6) && Near(x.Num(3), 0.25, 1e-6),
          w + ": hue 1/12, saturation 1, value 2, alpha 0.25 (got " + Join({x.Num(0), x.Num(1), x.Num(2), x.Num(3)}) + ")");
    });
  }
  for (int i = 0; i < 13; ++i) {
    Colour c; c.r = static_cast<float>(kSep[i].r); c.g = static_cast<float>(kSep[i].g); c.b = static_cast<float>(kSep[i].b); c.a = 1.f;
    // the float colour is what the node sees: use the float values for the oracle input (tables above are at the double values; tolerance covers float rounding)
    for (int mode = 1; mode <= 2; ++mode) {
      Rig r("Separate Color");
      r.Set(0, Value::ColourV(c)); r.Set(1, I(mode));
      r.Solve();
      const double eh = mode == 1 ? kSep[i].h1 : kSep[i].h2, es = mode == 1 ? kSep[i].s1 : kSep[i].s2, ev = mode == 1 ? kSep[i].v1 : kSep[i].l2;
      Chk(Near(r.Num(0), eh, 2e-6) && Near(r.Num(1), es, 2e-6) && Near(r.Num(2), ev, 2e-6),
          std::string(mode == 1 ? "HSV" : "HSL") + " of row " + std::to_string(i) + " matches colorsys: want " + Join({eh, es, ev}) + " got " + Join({r.Num(0), r.Num(1), r.Num(2)}));
    }
    // RGB mode returns the channels
    Rig q("Separate Color");
    q.Set(0, Value::ColourV(c));
    q.Solve();
    Chk(Near(q.Num(0), kSep[i].r, 1e-6) && Near(q.Num(1), kSep[i].g, 1e-6) && Near(q.Num(2), kSep[i].b, 1e-6), "RGB of row " + std::to_string(i) + " is the channels");
  }
  // round trip through Combine Color in each mode (wires: Separate -> Combine, Mode typed on both)
  for (int mode = 0; mode <= 2; ++mode)
    for (int i = 0; i < 13; ++i) {
      Colour c; c.r = static_cast<float>(kSep[i].r); c.g = static_cast<float>(kSep[i].g); c.b = static_cast<float>(kSep[i].b); c.a = 0.5f;
      Rig comb("Combine Color");
      Node* sep = comb.g.Add("Separate Color", -300, 0);
      sep->inputs[0].user_value = Value::ColourV(c); sep->inputs[0].has_user_value = true;
      sep->inputs[1].user_value = I(mode); sep->inputs[1].has_user_value = true;
      comb.Set(0, I(mode));
      for (int k = 0; k < 4; ++k) comb.g.Connect(sep->id, k, comb.node->id, k + 1);
      comb.Solve();
      Chk(ColIs(Col(comb), kSep[i].r, kSep[i].g, kSep[i].b, 0.5, 2e-6), "round trip mode " + std::to_string(mode) + " row " + std::to_string(i) + " (got " + ColText(Col(comb)) + ")");
    }
  // negative control: HSV and HSL saturation of the same colour differ
  {
    Rig a("Separate Color"), b("Separate Color");
    Colour c; c.r = 0.9f; c.g = 0.5f; c.b = 0.1f; c.a = 1.f;
    a.Set(0, Value::ColourV(c)); a.Set(1, I(1));
    b.Set(0, Value::ColourV(c)); b.Set(1, I(2));
    a.Solve(); b.Solve();
    Chk(std::fabs(a.Num(1) - b.Num(1)) > 0.05, "negative control: HSV saturation 0.889 and HSL saturation 0.8 are different numbers");
  }
  for (int bad : {3, -2}) {
    Rig r("Separate Color");
    r.Set(1, I(bad));
    r.Solve();
    Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0, "mode " + std::to_string(bad) + " is flagged and gives no output");
  }
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
