// SQ15 outscape: post-processing tests for the Register rows D8-ENSCAPE-EXPOSURE-0010, -0013, -0014, -0015, -0018, -0019, -0020 and
// D8-ENSCAPE-LENS-0006, -0007, -0008, -0011. Functions under test: dino8/kernel/outscape_post.h (white balance, vibrance, brightness,
// shadows and highlights, exposure bias, vignette, chromatic aberration, film grain and the lens effect stack).
// Oracles: Planck's law integrated against the Wyman, Sloan and Shirley (2013) multi-lobe fit of the CIE 1931 colour matching functions and
// the XYZ to linear sRGB matrix (a separate route from the cubic-spline blackbody fit the implementation uses), numbers worked by hand from
// the definitions quoted in each test, closed-form fixed points, and the statistics of a uniform distribution.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <limits>
#include <string>
#include <vector>

#include "dino8/kernel/outscape_post.h"
#include "test_registry.h"

namespace {

namespace os = dino8::kernel::outscape;
using os::Rgb3;

void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }
bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }
std::string S(double v) { char b[64]; std::snprintf(b, sizeof b, "%g", v); return b; }

// Wyman, Sloan, Shirley 2013, "Simple analytic approximations to the CIE XYZ colour matching functions": sums of piecewise Gaussians.
double Lobe(double l, double mu, double s1, double s2) {
  const double t = (l - mu) / (l < mu ? s1 : s2);
  return std::exp(-0.5 * t * t);
}
// Linear Rec.709 colour of a blackbody at `kelvin` relative to its green channel (r/g, 1, b/g): integral of Planck's law times the
// matching functions every nanometre from 360 to 830 nm, then the XYZ to sRGB matrix.
Rgb3 PlanckRgbOverGreen(double kelvin) {
  double X = 0, Y = 0, Z = 0;
  for (int nm = 360; nm <= 830; ++nm) {
    const double l = nm;
    const double xb = 1.056 * Lobe(l, 599.8, 37.9, 31.0) + 0.362 * Lobe(l, 442.0, 16.0, 26.7) - 0.065 * Lobe(l, 501.1, 20.4, 26.2);
    const double yb = 0.821 * Lobe(l, 568.8, 46.9, 40.5) + 0.286 * Lobe(l, 530.9, 16.3, 31.1);
    const double zb = 1.217 * Lobe(l, 437.0, 11.8, 36.0) + 0.681 * Lobe(l, 459.0, 26.0, 13.8);
    const double m = l * 1e-9;
    const double p = 1.0 / (std::pow(m, 5) * (std::exp(1.4387769e-2 / (m * kelvin)) - 1.0));
    X += xb * p; Y += yb * p; Z += zb * p;
  }
  const double r = 3.2404542 * X - 1.5371385 * Y - 0.4985314 * Z;
  const double g = -0.9692660 * X + 1.8760108 * Y + 0.0415560 * Z;
  const double b = 0.0556434 * X - 0.2040259 * Y + 1.0572252 * Z;
  return {r / g, 1.0, b / g};
}

}  // namespace

// EXPOSURE-0015. Clauses: at 6500 K and tint 0 every colour comes out bit for bit as it went in (HDR values above 1, black, greys, saturated and
// mixed colours); the gains are exactly 1; the identity needs both settings at their neutral values: another temperature (6400, 6600, 3000, 9000)
// or a non-zero tint changes the colour (tint only the green channel); an unknown temperature or tint counts as the neutral value.
D8_EXTRA_TEST(Sq15OutscapeWhiteBalanceAtReferenceAndZeroTintIsIdentity) {
  const Rgb3 samples[] = {{0, 0, 0}, {1, 1, 1}, {0.18, 0.18, 0.18}, {5.5, 0.25, 12.0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {0.3, 0.6, 0.9}, {1e-6, 3e3, 0.5}};
  for (const Rgb3& c : samples) {
    const Rgb3 o = os::ApplyWhiteBalance(c, 6500.0, 0.0);
    Chk(o.r == c.r && o.g == c.g && o.b == c.b, "6500 K with zero tint returns the colour unchanged: " + S(c.r) + " " + S(c.g) + " " + S(c.b));
  }
  const Rgb3 g = os::WhiteBalanceGains(6500.0, 0.0);
  Chk(g.r == 1.0 && g.g == 1.0 && g.b == 1.0, "the gains at the reference temperature and zero tint are exactly 1");
  const Rgb3 c{0.4, 0.5, 0.6};
  for (double k : {6400.0, 6600.0, 3000.0, 9000.0}) {
    const Rgb3 o = os::ApplyWhiteBalance(c, k, 0.0);
    Chk(o.r != c.r && o.b != c.b, "another temperature changes red and blue (" + S(k) + " K)");
    Chk(o.g == c.g, "a temperature alone leaves green alone (" + S(k) + " K)");
  }
  const Rgb3 warm = os::ApplyWhiteBalance(c, 3000.0, 0.0), cool = os::ApplyWhiteBalance(c, 9000.0, 0.0);
  Chk(warm.r < c.r && warm.b > c.b && cool.r > c.r && cool.b < c.b, "a warm source is corrected toward blue and a cool one toward red");
  const Rgb3 t = os::ApplyWhiteBalance(c, 6500.0, 0.25);
  Chk(t.g != c.g && t.r == c.r && t.b == c.b, "a tint alone changes only green");
  Chk(Near(t.g, c.g * std::exp2(-0.25), 1e-15) && t.g < c.g, "a positive tint lowers green by 2^-tint");
  const Rgb3 tn = os::ApplyWhiteBalance(c, 6500.0, -0.25);
  Chk(Near(tn.g, c.g * std::exp2(0.25), 1e-15) && tn.g > c.g, "a negative tint raises green");
  const Rgb3 nanT = os::ApplyWhiteBalance(c, std::nan(""), std::nan(""));
  Chk(nanT.r == c.r && nanT.g == c.g && nanT.b == c.b, "an unknown temperature and tint count as the neutral values");
}

// EXPOSURE-0013. Clauses: a neutral surface lit by a source of the chosen temperature comes out as it does under the 6500 K reference source
// (both worked by Planck integration against the Wyman colour matching fit, relative to green, within 3 % per channel) for 2500 to 12000 K;
// warm sources (below 6500 K) are corrected toward blue (red gain below 1, blue gain above 1), cool ones toward red; the correction grows the
// farther the source is from the reference; the control is limited to 2000 to 12000 K (a value beyond counts as the limit).
D8_EXTRA_TEST(Sq15OutscapeWhiteBalanceTemperatureNeutralisesTheSource) {
  const Rgb3 ref = PlanckRgbOverGreen(6500.0);
  for (double k : {2500.0, 3000.0, 4000.0, 5000.0, 5600.0, 6000.0, 7500.0, 9000.0, 12000.0}) {
    const Rgb3 lit = PlanckRgbOverGreen(k);  // what a neutral white surface looks like under that source
    const Rgb3 o = os::ApplyWhiteBalance(lit, k, 0.0);
    Chk(Near(o.r / ref.r, 1.0, 0.03) && Near(o.g / ref.g, 1.0, 1e-12) && Near(o.b / ref.b, 1.0, 0.03), "a neutral surface lit by " + S(k) + " K renders as under the reference source");
    // negative control: the same surface without the correction is off by far more than the tolerance (for sources well away from 6500 K)
    if (std::fabs(k - 6500.0) >= 1500.0) Chk(!Near(lit.r / ref.r, 1.0, 0.06) || !Near(lit.b / ref.b, 1.0, 0.06), "without the correction the surface lit by " + S(k) + " K is visibly tinted");
  }
  const Rgb3 warm = os::WhiteBalanceGains(3200.0, 0.0), cool = os::WhiteBalanceGains(9000.0, 0.0);
  Chk(warm.r < 1.0 && warm.b > 1.0, "a warm source is corrected toward blue");
  Chk(cool.r > 1.0 && cool.b < 1.0, "a cool source is corrected toward red");
  Chk(os::WhiteBalanceGains(2500.0, 0.0).b > os::WhiteBalanceGains(4000.0, 0.0).b && os::WhiteBalanceGains(4000.0, 0.0).b > os::WhiteBalanceGains(5500.0, 0.0).b, "the blue gain grows as the source gets warmer");
  Chk(os::WhiteBalanceGains(4500.0, std::nan("")).g == 1.0, "an unknown tint leaves green alone");
  const Rgb3 tinted = os::ApplyWhiteBalance(Rgb3{0.4, 0.5, 0.6}, 4500.0, 0.5), untinted = os::ApplyWhiteBalance(Rgb3{0.4, 0.5, 0.6}, 4500.0, 0.0);
  Chk(tinted.r == untinted.r && tinted.b == untinted.b && Near(tinted.g, 0.5 * std::exp2(-0.5), 1e-12), "applying the gains multiplies green by the tint's factor");
  const Rgb3 unk = os::WhiteBalanceGains(std::nan(""), 0.0);
  Chk(unk.r == 1.0 && unk.g == 1.0 && unk.b == 1.0, "an unknown temperature gives the identity gains");
  Chk(os::WhiteBalanceGains(4500.0, 0.5).g == std::exp2(-0.5) && os::WhiteBalanceGains(4500.0, 0.5).r == os::WhiteBalanceGains(4500.0, 0.0).r, "the temperature stage does not touch the tint's green gain");
  const Rgb3 lo = os::WhiteBalanceGains(500.0, 0.0), lo2 = os::WhiteBalanceGains(2000.0, 0.0), hi = os::WhiteBalanceGains(40000.0, 0.0), hi2 = os::WhiteBalanceGains(12000.0, 0.0);
  Chk(lo.r == lo2.r && lo.b == lo2.b, "below 2000 K counts as 2000 K");
  Chk(hi.r == hi2.r && hi.b == hi2.b, "above 12000 K counts as 12000 K");
  Chk(std::isfinite(lo.b) && lo.b > 1.0 && std::isfinite(hi.r) && hi.r > 1.0, "the limited gains are finite");
}

// EXPOSURE-0014. Clauses: the tint changes only the green channel by 2^(-tint) (hand values: tint 1 halves green, tint -1 doubles it, tint 0.5
// scales it by 0.70711), leaving the red to blue balance alone at every temperature; the tint is limited to -1..1; positive tint is the
// magenta direction (green lowered relative to red and blue), negative the green direction; the effect of the tint does not depend on the
// temperature and the temperature does not depend on the tint (the gains at (T, t) are those at (T, 0) times those at (6500, t)).
D8_EXTRA_TEST(Sq15OutscapeTintMovesAlongGreenMagentaAxisIndependentOfTemperature) {
  const Rgb3 c{0.8, 0.8, 0.8};
  const Rgb3 m = os::ApplyWhiteBalance(c, 6500.0, 1.0), gr = os::ApplyWhiteBalance(c, 6500.0, -1.0), h = os::ApplyWhiteBalance(c, 6500.0, 0.5);
  Chk(Near(m.g, 0.4, 1e-12) && m.r == 0.8 && m.b == 0.8, "tint +1 halves green and leaves red and blue");
  Chk(Near(gr.g, 1.6, 1e-12) && gr.r == 0.8 && gr.b == 0.8, "tint -1 doubles green and leaves red and blue");
  Chk(Near(h.g, 0.8 * 0.70710678118654752, 1e-12), "tint 0.5 scales green by 0.70711");
  Chk(m.g < m.r && m.g < m.b, "positive tint pushes toward magenta (green below red and blue)");
  Chk(gr.g > gr.r && gr.g > gr.b, "negative tint pushes toward green (green above red and blue)");
  const Rgb3 over = os::WhiteBalanceGains(6500.0, 3.0), under = os::WhiteBalanceGains(6500.0, -7.0);
  Chk(over.g == m.g / 0.8 && under.g == gr.g / 0.8, "the tint is limited to -1..1");
  const Rgb3 nanTint = os::WhiteBalanceGains(6500.0, std::nan(""));
  Chk(nanTint.g == 1.0, "an unknown tint counts as 0");
  const Rgb3 nanK = os::WhiteBalanceGains(std::nan(""), 0.3);
  Chk(nanK.r == 1.0 && nanK.b == 1.0 && nanK.g == std::exp2(-0.3), "an unknown temperature leaves red and blue alone and the tint still works");
  for (double k : {2800.0, 4500.0, 6500.0, 8500.0, 11000.0}) {
    for (double t : {-1.0, -0.4, 0.0, 0.3, 1.0}) {
      const Rgb3 both = os::WhiteBalanceGains(k, t), temp = os::WhiteBalanceGains(k, 0.0), tin = os::WhiteBalanceGains(6500.0, t);
      Chk(both.r == temp.r && both.b == temp.b, "the tint leaves the red and blue gains alone at " + S(k) + " K, tint " + S(t));
      Chk(Near(both.g, temp.g * tin.g, 1e-15), "the green gain is the tint's alone at " + S(k) + " K, tint " + S(t));
      Chk(Near(both.g, std::pow(2.0, -t), 1e-12), "the green gain is 2^-tint at " + S(k) + " K");
      if (t != 0.0) Chk(both.g != temp.g, "a non-zero tint moves the green gain");
      const Rgb3 lit = PlanckRgbOverGreen(k), refw = PlanckRgbOverGreen(6500.0);
      const Rgb3 o = os::ApplyWhiteBalance(lit, k, t);
      Chk(Near((o.r / o.b) / (refw.r / refw.b), 1.0, 0.04), "the red to blue balance is still corrected at " + S(k) + " K with tint " + S(t));
    }
  }
  const Rgb3 w3 = os::ApplyWhiteBalance(Rgb3{0.5, 0.5, 0.5}, 3000.0, 0.5);
  Chk(w3.r < 0.5 && w3.b > 0.5 && Near(w3.g, 0.5 * std::exp2(-0.5), 1e-12), "a tinted warm correction lowers red, raises blue and scales green by the tint");
}

// EXPOSURE-0018. Clauses (k = 1 + v (1 - s), s = (max - min) / max, c' = Y + k (c - Y)): hand values for a dull colour (0.6, 0.5, 0.4) at v 0.9
// (s 1/3, k 1.6: 0.651576 0.491576 0.331576) and for a nearly saturated one (0.9, 0.1, 0.05) (k 1.05: 0.9316765 0.0916765 0.0391765); the dull
// colour's chroma grows by a larger factor than the saturated one's; a pure primary and every grey are unchanged at any vibrance; vibrance 0 is
// the identity; the luminance is kept; a negative vibrance mutes the dull colour more; the range is limited to -1..1.
D8_EXTRA_TEST(Sq15OutscapeVibranceBoostsDullColoursMoreThanSaturatedOnes) {
  const Rgb3 dull{0.6, 0.5, 0.4}, vivid{0.9, 0.1, 0.05};
  const Rgb3 d = os::ApplyVibrance(dull, 0.9), s = os::ApplyVibrance(vivid, 0.9);
  Chk(Near(d.r, 0.651576, 1e-9) && Near(d.g, 0.491576, 1e-9) && Near(d.b, 0.331576, 1e-9), "dull colour at vibrance 0.9");
  Chk(Near(s.r, 0.9316765, 1e-9) && Near(s.g, 0.0916765, 1e-9) && Near(s.b, 0.0391765, 1e-9), "nearly saturated colour at vibrance 0.9");
  const double yd = 0.51404, ys = 0.26647;
  const double chromaDull = (d.r - yd) / (dull.r - yd), chromaVivid = (s.r - ys) / (vivid.r - ys);
  Chk(Near(chromaDull, 1.6, 1e-6) && Near(chromaVivid, 1.05, 1e-6), "the chroma factors are 1.6 and 1.05");
  Chk(chromaDull > chromaVivid && chromaVivid > 1.0, "the duller colour gains the larger share and the vivid one still gains a little");
  const Rgb3 primaries[] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {2.5, 0, 0}};
  for (const Rgb3& p : primaries) {
    const Rgb3 o = os::ApplyVibrance(p, 1.0);
    Chk(Near(o.r, p.r, 1e-12) && Near(o.g, p.g, 1e-12) && Near(o.b, p.b, 1e-12), "a pure primary is unchanged by vibrance");
  }
  const Rgb3 greys[] = {{0, 0, 0}, {0.18, 0.18, 0.18}, {7, 7, 7}};
  for (const Rgb3& p : greys) {
    const Rgb3 o = os::ApplyVibrance(p, 1.0);
    Chk(Near(o.r, p.r, 1e-12) && Near(o.g, p.g, 1e-12) && Near(o.b, p.b, 1e-12), "a grey is unchanged by vibrance");
  }
  const Rgb3 z = os::ApplyVibrance(dull, 0.0);
  Chk(z.r == dull.r && z.g == dull.g && z.b == dull.b, "vibrance 0 is the identity");
  for (double v : {-1.0, -0.5, 0.3, 1.0}) {
    const Rgb3 o = os::ApplyVibrance({0.5, 0.4, 0.3}, v);
    Chk(Near(0.2126 * o.r + 0.7152 * o.g + 0.0722 * o.b, 0.41404, 1e-12), "the luminance is kept at vibrance " + S(v));
  }
  const Rgb3 m = os::ApplyVibrance(dull, -0.9);
  Chk(Near(m.r, 0.548424, 1e-9) && Near(m.g, 0.508424, 1e-9) && Near(m.b, 0.468424, 1e-9), "negative vibrance mutes the dull colour (k = 0.4)");
  Chk((m.r - m.b) < (dull.r - dull.b), "a negative vibrance lowers the saturation");
  const Rgb3 over = os::ApplyVibrance(dull, 25.0);
  Chk(over.r == os::ApplyVibrance(dull, 1.0).r && os::ApplyVibrance(dull, -25.0).b == os::ApplyVibrance(dull, -1.0).b, "the vibrance is limited to -1..1");
  const Rgb3 n = os::ApplyVibrance(dull, std::nan(""));
  Chk(n.r == dull.r && n.g == dull.g, "an unknown vibrance counts as 0");
}

// EXPOSURE-0019. Clauses: the curve is x^(2^-b) on display values: hand values 0.5 at b = 1 gives 0.70711, at b = 2 0.84090, at b = -1 0.25 and
// 0.2 at b = 1 gives 0.44721; positive b raises and negative b lowers every value strictly between 0 and 1; black (0) and white (1) stay fixed
// at every b, so the white point of the tone curve does not move; b = 0 is the identity; the result is increasing in x; input beyond 0..1
// is limited; brightness applied after the real tone curve keeps the tone curve's white output 1 (ToneReinhard of a huge value stays < 1).
D8_EXTRA_TEST(Sq15OutscapeBrightnessRaisesAndLowersWithoutMovingBlackOrWhite) {
  Chk(Near(os::BrightnessCurve(0.5, 1.0), 0.70710678118654752, 1e-12), "0.5 at brightness +1 is 0.70711");
  Chk(Near(os::BrightnessCurve(0.5, 2.0), 0.84089641525371454, 1e-12), "0.5 at brightness +2 is 0.84090");
  Chk(Near(os::BrightnessCurve(0.5, -1.0), 0.25, 1e-12), "0.5 at brightness -1 is 0.25");
  Chk(Near(os::BrightnessCurve(0.2, 1.0), 0.44721359549995794, 1e-12), "0.2 at brightness +1 is 0.44721");
  for (double b : {-5.0, -1.0, -0.1, 0.1, 1.0, 5.0}) {
    Chk(os::BrightnessCurve(0.0, b) == 0.0, "black stays black at brightness " + S(b));
    Chk(os::BrightnessCurve(1.0, b) == 1.0, "white stays white at brightness " + S(b));
    double prev = -1.0;
    for (int i = 1; i < 100; ++i) {
      const double x = i / 100.0, y = os::BrightnessCurve(x, b);
      Chk(b > 0 ? y > x : y < x, "brightness " + S(b) + " moves " + S(x) + " the right way");
      Chk(y > prev, "the curve is increasing at brightness " + S(b));
      prev = y;
    }
  }
  for (double x : {0.0, 0.1, 0.5, 0.97, 1.0}) Chk(os::BrightnessCurve(x, 0.0) == x, "brightness 0 is the identity at " + S(x));
  Chk(os::BrightnessCurve(-0.3, 1.0) == 0.0 && os::BrightnessCurve(1.7, 1.0) == 1.0, "values beyond 0..1 are limited");
  Chk(os::BrightnessCurve(0.5, std::nan("")) == 0.5, "an unknown brightness counts as 0");
  const double white = os::BrightnessCurve(os::ToneReinhard(1e12), 3.0);
  Chk(white < 1.0 && white > 0.999999, "a tone mapped near-white value stays below the white point after brightening");
}

// EXPOSURE-0020. Clauses (m = 0.18): shadows lift or deepen x < m by s m u (1 - u), u = x / m: hand values 0.135 for x = 0.09 at s = 1,
// 0.045 at s = -1, 0.1125 at s = 0.5, 0.07875 for x = 0.045; highlights darken or brighten x > m by h (1 - m) w (1 - w), w = (x - m) / (1 - m):
// 0.385 for x = 0.59 at h = 1, 0.795 at h = -1, 0.4875 at h = 0.5, 0.812195 for x = 0.9 (0.9 - 0.072/0.82); middle grey, black and white do not move at any
// setting; the shadows control leaves x >= m alone and the highlights control x <= m; both zero is the identity; the curve stays increasing
// at the extremes; settings are limited to -1..1.
D8_EXTRA_TEST(Sq15OutscapeShadowsAndHighlightsLeaveMiddleGreyAlone) {
  Chk(Near(os::ShadowsHighlightsCurve(0.09, 1.0, 0.0), 0.135, 1e-12), "x 0.09 at shadows +1");
  Chk(Near(os::ShadowsHighlightsCurve(0.09, -1.0, 0.0), 0.045, 1e-12), "x 0.09 at shadows -1");
  Chk(Near(os::ShadowsHighlightsCurve(0.09, 0.5, 0.0), 0.1125, 1e-12), "x 0.09 at shadows +0.5");
  Chk(Near(os::ShadowsHighlightsCurve(0.045, 1.0, 0.0), 0.07875, 1e-12), "x 0.045 at shadows +1");
  Chk(Near(os::ShadowsHighlightsCurve(0.59, 0.0, 1.0), 0.385, 1e-12), "x 0.59 at highlights +1");
  Chk(Near(os::ShadowsHighlightsCurve(0.59, 0.0, -1.0), 0.795, 1e-12), "x 0.59 at highlights -1");
  Chk(Near(os::ShadowsHighlightsCurve(0.59, 0.0, 0.5), 0.4875, 1e-12), "x 0.59 at highlights +0.5");
  Chk(Near(os::ShadowsHighlightsCurve(0.9, 0.0, 1.0), 0.9 - 0.072 / 0.82, 1e-12), "x 0.9 at highlights +1");
  for (double s : {-1.0, -0.3, 0.0, 0.7, 1.0})
    for (double h : {-1.0, -0.3, 0.0, 0.7, 1.0}) {
      Chk(os::ShadowsHighlightsCurve(0.18, s, h) == 0.18, "middle grey does not move at shadows " + S(s) + " highlights " + S(h));
      Chk(os::ShadowsHighlightsCurve(0.0, s, h) == 0.0, "black does not move");
      Chk(os::ShadowsHighlightsCurve(1.0, s, h) == 1.0, "white does not move");
      double prev = -1.0;
      for (int i = 0; i <= 200; ++i) {
        const double y = os::ShadowsHighlightsCurve(i / 200.0, s, h);
        Chk(y > prev, "the curve increases at " + S(i / 200.0));
        prev = y;
      }
    }
  for (double x : {0.18, 0.25, 0.5, 0.8, 0.99}) Chk(os::ShadowsHighlightsCurve(x, 1.0, 0.0) == x, "shadows leave " + S(x) + " (at or above middle grey) alone");
  for (double x : {0.01, 0.05, 0.12, 0.18}) Chk(os::ShadowsHighlightsCurve(x, 0.0, 1.0) == x, "highlights leave " + S(x) + " (at or below middle grey) alone");
  Chk(os::ShadowsHighlightsCurve(0.09, 0.0, 0.0) == 0.09 && os::ShadowsHighlightsCurve(0.59, 0.0, 0.0) == 0.59, "both at zero is the identity");
  Chk(os::ShadowsHighlightsCurve(0.09, 9.0, 0.0) == os::ShadowsHighlightsCurve(0.09, 1.0, 0.0) && os::ShadowsHighlightsCurve(0.59, 0.0, -9.0) == os::ShadowsHighlightsCurve(0.59, 0.0, -1.0), "settings are limited to -1..1");
  Chk(os::ShadowsHighlightsCurve(0.09, std::nan(""), std::nan("")) == 0.09 && os::ShadowsHighlightsCurve(0.59, std::nan(""), std::nan("")) == 0.59, "unknown settings count as 0 on both sides of middle grey");
  Chk(os::ShadowsHighlightsCurve(0.5, 0.0, 1.0, 0.4) != os::ShadowsHighlightsCurve(0.5, 0.0, 1.0, 0.18), "the middle grey is a parameter of the bumps");
}

// EXPOSURE-0010. Clauses: the bias stacks on automatic exposure: for a uniform scene of luminance L the automatic scale 0.18 / L brings it to 0.18,
// and a bias of +1 stop brings it to 0.36, -2 stops to 0.045, 0 leaves 0.18 (hand values); the limit is 5 stops both ways: +5 gives 0.18 * 32 =
// 5.76, -5 gives 0.18 / 32 = 0.005625, +9 and -9 give the same as +-5; the limit constant is 5; an unknown bias counts as 0; a bias does not
// replace the automatic scale (the result still depends on L).
D8_EXTRA_TEST(Sq15OutscapeExposureBiasStacksOnAutomaticExposureWithinItsLimit) {
  for (double L : {0.02, 1.0, 340.0}) {
    const double autoScale = os::AutoExposureScale(L);
    Chk(Near(L * os::ExposureScaleWithBias(autoScale, 0.0), 0.18, 1e-12), "bias 0 gives the automatic result at L " + S(L));
    Chk(Near(L * os::ExposureScaleWithBias(autoScale, 1.0), 0.36, 1e-12), "bias +1 stop doubles the automatic result at L " + S(L));
    Chk(Near(L * os::ExposureScaleWithBias(autoScale, -2.0), 0.045, 1e-12), "bias -2 stops quarters the automatic result at L " + S(L));
    Chk(Near(L * os::ExposureScaleWithBias(autoScale, 5.0), 5.76, 1e-9), "bias +5 stops at L " + S(L));
    Chk(Near(L * os::ExposureScaleWithBias(autoScale, -5.0), 0.005625, 1e-12), "bias -5 stops at L " + S(L));
    Chk(L * os::ExposureScaleWithBias(autoScale, 9.0) == L * os::ExposureScaleWithBias(autoScale, 5.0), "bias +9 counts as +5 at L " + S(L));
    Chk(L * os::ExposureScaleWithBias(autoScale, -9.0) == L * os::ExposureScaleWithBias(autoScale, -5.0), "bias -9 counts as -5 at L " + S(L));
  }
  Chk(os::ExposureScaleWithBias(0.5, 1.0) != os::ExposureScaleWithBias(0.25, 1.0), "the bias does not replace the automatic scale");
  Chk(os::kExposureBiasLimitStops == 5.0, "the documented range is 5 stops either way");
  Chk(os::ClampExposureBias(4.999) == 4.999 && os::ClampExposureBias(-4.999) == -4.999 && os::ClampExposureBias(5.001) == 5.0 && os::ClampExposureBias(-5.001) == -5.0, "values just inside the limit pass and just outside are limited");
  Chk(os::ExposureScaleWithBias(0.4, std::nan("")) == 0.4, "an unknown bias counts as 0");
  Chk(os::ClampExposureBias(std::numeric_limits<double>::infinity()) == 0.0, "an infinite bias counts as unknown");
}

// LENS-0007. Clauses: the gain is 1 - s rn^2 with rn the distance from the frame middle in half-width / half-height units over sqrt 2 (corners 1):
// 5 x 5 image, s 0.5: corner pixel 0.68, pixel (1, 2) 0.96, centre pixel 1; 9 x 5 image, s 1: pixel (0, 2) 0.604938, pixel (4, 0) 0.68, corner
// (0, 0) at s 0.8 is 0.42795; a large frame's corner gets close to 1 - s; the gain only falls with the distance and all four corners are equal;
// strength 0 gives 1 everywhere (nothing changes); the strength is limited to 0..1 (2 counts as 1, -1 as 0); the stack applies it per pixel to
// a flat image (every channel) and leaves it alone at strength 0.
D8_EXTRA_TEST(Sq15OutscapeVignetteStrengthDarkensEdgesAndZeroDoesNothing) {
  Chk(Near(os::ArtisticVignetteGain(0, 0, 5, 5, 0.5), 0.68, 1e-12), "corner of a 5 x 5 frame at strength 0.5");
  Chk(Near(os::ArtisticVignetteGain(1, 2, 5, 5, 0.5), 0.96, 1e-12), "pixel (1, 2) of a 5 x 5 frame at strength 0.5");
  Chk(os::ArtisticVignetteGain(2, 2, 5, 5, 0.5) == 1.0, "the middle pixel of a 5 x 5 frame is not darkened");
  Chk(Near(os::ArtisticVignetteGain(0, 2, 9, 5, 1.0), 0.6049382716, 1e-9), "pixel (0, 2) of a 9 x 5 frame at strength 1");
  Chk(Near(os::ArtisticVignetteGain(4, 0, 9, 5, 1.0), 0.68, 1e-12), "pixel (4, 0) of a 9 x 5 frame at strength 1");
  Chk(Near(os::ArtisticVignetteGain(0, 0, 9, 5, 0.8), 0.42795, 1e-5), "corner of a 9 x 5 frame at strength 0.8");
  Chk(Near(os::ArtisticVignetteGain(0, 0, 1001, 1001, 1.0), 0.0, 0.005), "the corner of a large frame goes to 1 - strength");
  const int w = 9, h = 7;
  for (double s : {0.2, 0.7, 1.0}) {
    const double c00 = os::ArtisticVignetteGain(0, 0, w, h, s), c10 = os::ArtisticVignetteGain(w - 1, 0, w, h, s), c01 = os::ArtisticVignetteGain(0, h - 1, w, h, s), c11 = os::ArtisticVignetteGain(w - 1, h - 1, w, h, s);
    Chk(Near(c00, c10, 1e-15) && Near(c00, c01, 1e-15) && Near(c00, c11, 1e-15), "all four corners are darkened equally at strength " + S(s));
    Chk(c00 < 1.0 && c00 >= 1.0 - s, "the corners are darker than the middle and not below 1 - strength");
    double prev = 2.0;
    for (int x = w / 2; x < w; ++x) {  // along the middle row, outward
      const double g = os::ArtisticVignetteGain(x, h / 2, w, h, s);
      Chk(g <= prev, "the gain falls outward along the middle row");
      prev = g;
    }
  }
  for (int y = 0; y < 7; ++y)
    for (int x = 0; x < 9; ++x) Chk(os::ArtisticVignetteGain(x, y, 9, 7, 0.0) == 1.0, "strength 0 changes nothing");
  Chk(os::ArtisticVignetteGain(0, 0, 5, 5, 2.0) == os::ArtisticVignetteGain(0, 0, 5, 5, 1.0), "strength above 1 counts as 1");
  Chk(os::ArtisticVignetteGain(0, 0, 5, 5, -1.0) == 1.0, "a negative strength counts as 0");
  Chk(os::ArtisticVignetteGain(0, 0, 5, 5, std::nan("")) == 1.0, "an unknown strength counts as 0");
  // applied to a flat image: pixel * gain, every channel
  std::vector<Rgb3> flat(5 * 5, Rgb3{2.0, 1.0, 0.5});
  os::ApplyArtisticVignette(&flat, 5, 5, 0.5);
  Chk(Near(flat[0].r, 2.0 * 0.68, 1e-12) && Near(flat[0].g, 0.68, 1e-12) && Near(flat[0].b, 0.34, 1e-12), "the corner of a flat image is darkened by 0.68 in every channel");
  Chk(flat[12].r == 2.0 && flat[12].g == 1.0 && flat[12].b == 0.5, "the middle pixel is left alone");
  Chk(Near(flat[1 * 5 + 2].g, 0.96, 1e-12), "pixel (2, 1) is darkened by 0.96");
  Chk(Near(flat[4 * 5 + 4].b, 0.5 * 0.68, 1e-12) && Near(flat[4 * 5].r, 2.0 * 0.68, 1e-12) && Near(flat[2 * 5 + 4].g, 1.0 - 0.5 * 0.5 * 0.64, 1e-12), "the other corners and an edge middle");
  std::vector<Rgb3> same(5 * 5, Rgb3{2.0, 1.0, 0.5});
  os::ApplyArtisticVignette(&same, 5, 5, 0.0);
  os::ApplyArtisticVignette(&same, 5, 5, -0.5);
  bool untouched = true;
  for (const Rgb3& p : same) untouched = untouched && p.r == 2.0 && p.g == 1.0 && p.b == 0.5;
  Chk(untouched, "strength 0 and below leaves the image untouched");
  std::vector<Rgb3> wrong(7, Rgb3{1.0, 1.0, 1.0});
  os::ApplyArtisticVignette(&wrong, 5, 5, 0.5);
  Chk(wrong[0].r == 1.0, "a buffer that does not match the size is left alone");
  std::vector<Rgb3> wide(9 * 5, Rgb3{1.0, 1.0, 1.0});
  os::ApplyArtisticVignette(&wide, 9, 5, 1.0);
  Chk(Near(wide[2 * 9 + 0].r, 0.6049382716, 1e-9) && Near(wide[0 * 9 + 4].r, 0.68, 1e-12) && Near(wide[4 * 9 + 8].g, 1.0 - 0.715061728395, 1e-9), "a 9 x 5 image: edge middles and the far corner");
}

// LENS-0008. Clauses: the noise is uniform in [-1, 1) with mean 0 and variance 1/3 (over a 256 x 256 frame: mean within 5 sigma = 0.0113, variance
// within 3 % of 1/3, half the samples non-negative within 1 %, no value outside [-1, 1)); the average brightness of a flat image is the same
// with grain (within 5 sigma of the mean of the noise) and the spread of the grained pixels is v g / sqrt 3 (within 3 %), growing in proportion
// to the strength (strength 0.8 against 0.2 gives 4 times the spread within 5 %); strength 0 changes nothing (bit for bit); the same pixel and seed
// always give the same grain and another seed gives other grain; the strength is limited to 0..1 so a value never turns negative.
D8_EXTRA_TEST(Sq15OutscapeFilmGrainIsZeroMeanAndScalesWithStrength) {
  const int W = 256, H = 256;
  const double N = static_cast<double>(W) * H;
  double sum = 0, sum2 = 0, nonNeg = 0, lo = 1e9, hi = -1e9;
  for (int y = 0; y < H; ++y)
    for (int x = 0; x < W; ++x) {
      const double n = os::FilmGrainNoise(x, y, 7u);
      sum += n; sum2 += n * n; nonNeg += n >= 0.0 ? 1.0 : 0.0;
      lo = std::min(lo, n); hi = std::max(hi, n);
    }
  const double mean = sum / N, var = sum2 / N - mean * mean;
  Chk(lo >= -1.0 && hi < 1.0, "the noise stays within [-1, 1)");
  Chk(std::fabs(mean) < 5.0 * std::sqrt(1.0 / 3.0 / N), "the noise has mean zero (" + S(mean) + ")");
  Chk(Near(var, 1.0 / 3.0, 0.01), "the noise has variance 1/3 (" + S(var) + ")");
  Chk(Near(nonNeg / N, 0.5, 0.01), "half the noise values are non-negative");
  auto spread = [&](double g, double* avg) {
    double s = 0, s2 = 0;
    for (int y = 0; y < H; ++y)
      for (int x = 0; x < W; ++x) {
        const double v = os::ApplyFilmGrain(0.5, g, x, y, 7u);
        s += v; s2 += v * v;
      }
    *avg = s / N;
    return std::sqrt(std::max(0.0, s2 / N - (s / N) * (s / N)));
  };
  double a2 = 0, a8 = 0;
  const double sd2 = spread(0.2, &a2), sd8 = spread(0.8, &a8);
  Chk(std::fabs(a2 - 0.5) < 5.0 * 0.5 * 0.2 * std::sqrt(1.0 / 3.0 / N), "the average brightness is kept at grain 0.2 (" + S(a2) + ")");
  Chk(std::fabs(a8 - 0.5) < 5.0 * 0.5 * 0.8 * std::sqrt(1.0 / 3.0 / N), "the average brightness is kept at grain 0.8 (" + S(a8) + ")");
  Chk(Near(sd2, 0.5 * 0.2 / std::sqrt(3.0), 0.03 * 0.5 * 0.2 / std::sqrt(3.0)), "the spread at grain 0.2 is v g / sqrt 3 (" + S(sd2) + ")");
  Chk(Near(sd8, 0.5 * 0.8 / std::sqrt(3.0), 0.03 * 0.5 * 0.8 / std::sqrt(3.0)), "the spread at grain 0.8 is v g / sqrt 3 (" + S(sd8) + ")");
  Chk(Near(sd8 / sd2, 4.0, 0.2), "the spread grows in proportion to the strength");
  bool same = true, anyDiff = false, zeroSame = true, neg = false;
  for (int y = 0; y < 16; ++y)
    for (int x = 0; x < 16; ++x) {
      same = same && os::ApplyFilmGrain(0.7, 0.5, x, y, 3u) == os::ApplyFilmGrain(0.7, 0.5, x, y, 3u);
      anyDiff = anyDiff || os::ApplyFilmGrain(0.7, 0.5, x, y, 3u) != os::ApplyFilmGrain(0.7, 0.5, x, y, 4u);
      zeroSame = zeroSame && os::ApplyFilmGrain(0.7, 0.0, x, y, 3u) == 0.7;
      neg = neg || os::ApplyFilmGrain(0.7, 5.0, x, y, 3u) < 0.0;
    }
  Chk(same, "the same pixel and seed give the same grain");
  Chk(anyDiff, "another seed gives other grain");
  Chk(zeroSame, "strength 0 changes nothing");
  Chk(!neg, "a strength beyond 1 is limited so no value turns negative");
  Chk(os::ApplyFilmGrain(0.7, std::nan(""), 3, 4) == 0.7 && os::ApplyFilmGrain(0.7, -2.0, 3, 4) == 0.7, "an unknown or negative strength counts as 0");
  Chk(os::ApplyFilmGrain(0.0, 1.0, 3, 4) == 0.0, "black stays black");
  // applied to a flat image: one grain value per pixel for all channels, mean kept
  std::vector<Rgb3> flat(64 * 64, Rgb3{1.0, 2.0, 4.0});
  os::ApplyFilmGrainToImage(&flat, 64, 64, 0.6, 11u);
  double mr = 0, mg = 0, mb = 0;
  bool ratios = true, perPixel = true;
  for (int y = 0; y < 64; ++y)
    for (int x = 0; x < 64; ++x) {
      const Rgb3& p = flat[y * 64 + x];
      mr += p.r; mg += p.g; mb += p.b;
      ratios = ratios && Near(p.g, 2.0 * p.r, 1e-12) && Near(p.b, 4.0 * p.r, 1e-12) && p.r >= 0.4 && p.r < 1.6;
      perPixel = perPixel && p.r == os::ApplyFilmGrain(1.0, 0.6, x, y, 11u);
    }
  Chk(ratios, "the grain multiplies the three channels of a pixel alike and stays within 1 +- strength");
  Chk(perPixel, "the grain of a pixel is the noise of its own position and the seed");
  Chk(std::fabs(mr / flat.size() - 1.0) < 5.0 * 0.6 * std::sqrt(1.0 / 3.0 / flat.size()) && std::fabs(mg / flat.size() - 2.0) < 0.05 && std::fabs(mb / flat.size() - 4.0) < 0.1, "the average brightness is kept");
  std::vector<Rgb3> off(16 * 16, Rgb3{1.0, 2.0, 4.0});
  os::ApplyFilmGrainToImage(&off, 16, 16, 0.0, 11u);
  os::ApplyFilmGrainToImage(&off, 16, 16, -0.5, 11u);
  bool untouched = true;
  for (const Rgb3& p : off) untouched = untouched && p.r == 1.0 && p.g == 2.0 && p.b == 4.0;
  Chk(untouched, "strength 0 and below leaves the image untouched");
  std::vector<Rgb3> wrong(7, Rgb3{1.0, 1.0, 1.0});
  os::ApplyFilmGrainToImage(&wrong, 16, 16, 0.5, 1u);
  Chk(wrong[0].r == 1.0, "a buffer that does not match the size is left alone");
  std::vector<Rgb3> seeded(16 * 16, Rgb3{1.0, 1.0, 1.0}), seeded2(16 * 16, Rgb3{1.0, 1.0, 1.0});
  os::ApplyFilmGrainToImage(&seeded, 16, 16, 0.5, 1u);
  os::ApplyFilmGrainToImage(&seeded2, 16, 16, 0.5, 2u);
  Chk(seeded[5].r != seeded2[5].r || seeded[77].r != seeded2[77].r, "the seed of the image grain changes the grain");
}

// LENS-0006. Clauses (a = strength, red read from c + (p - c) / (1 + a), blue from c + (p - c) / (1 - a), c the frame middle, green unchanged): on a ramp image
// whose red, green and blue channels are 1, 2 and 3 times the x coordinate of the pixel centre (9 x 7, a = 0.1) the output red is 4.5 + (x - 4) / 1.1, blue 3 (4.5 + (x - 4) / 0.9)
// limited to the first and last centre (0.5 and 8.5, so 3 times those), green is 2 (x + 0.5), so right of the middle red (per unit) is below green and blue above it
// (red moves outward, blue inward), and left of it the reverse; each channel reads from its own plane; the middle pixel is unchanged in all channels; a vertical ramp gives
// the same along y; a diagonal ramp x + y is shifted along both axes; the opposite strength swaps red and blue; strength 0 changes nothing; the strength is limited to +-0.2
// (5 counts as 0.2 and -5 as -0.2); a buffer that does not match the size is returned as it is.
D8_EXTRA_TEST(Sq15OutscapeChromaticAberrationShiftsRedAndBlueOppositelyAndNotAtTheCentre) {
  const int w = 9, h = 7;
  std::vector<Rgb3> ramp(w * h);
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) ramp[y * w + x] = {1.0 * (x + 0.5), 2.0 * (x + 0.5), 3.0 * (x + 0.5)};
  const std::vector<Rgb3> out = os::ApplyChromaticAberration(ramp, w, h, 0.1);
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      const Rgb3& p = out[y * w + x];
      const double red = 4.5 + (x - 4.0) / 1.1, blue = 4.5 + (x - 4.0) / 0.9;
      Chk(Near(p.r, 1.0 * std::min(8.5, std::max(0.5, red)), 1e-9), "red at (" + S(x) + ", " + S(y) + ")");
      Chk(Near(p.b, 3.0 * std::min(8.5, std::max(0.5, blue)), 1e-9), "blue at (" + S(x) + ", " + S(y) + ")");
      Chk(p.g == 2.0 * (x + 0.5), "green is unchanged at (" + S(x) + ", " + S(y) + ")");
      if (x > 4) Chk(p.r < 0.5 * p.g && p.b > 1.5 * p.g - 1e-12, "right of the middle red is pulled in and blue pushed out at x " + S(x));
      if (x < 4) Chk(p.r > 0.5 * p.g && p.b < 1.5 * p.g + 1e-12, "left of the middle red is pulled in and blue pushed out at x " + S(x));
    }
  const Rgb3& mid = out[3 * w + 4];
  Chk(mid.r == 4.5 && mid.g == 9.0 && mid.b == 13.5, "no shift at the middle of the frame");
  Chk(out[3 * w + 8].b == 25.5 && out[3 * w + 0].b == 1.5, "blue is limited to the edge values");
  // vertical ramp
  std::vector<Rgb3> vr(w * h);
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) vr[y * w + x] = {1.0 * (y + 0.5), 2.0 * (y + 0.5), 3.0 * (y + 0.5)};
  const std::vector<Rgb3> vo = os::ApplyChromaticAberration(vr, w, h, 0.1);
  for (int y = 0; y < h; ++y) {
    const double red = 3.5 + (y - 3.0) / 1.1, blue = 3.5 + (y - 3.0) / 0.9;
    Chk(Near(vo[y * w + 4].r, std::min(6.5, std::max(0.5, red)), 1e-9) && Near(vo[y * w + 4].b, 3.0 * std::min(6.5, std::max(0.5, blue)), 1e-9) && vo[y * w + 4].g == 2.0 * (y + 0.5), "the vertical ramp is shifted the same way at y " + S(y));
  }
  // diagonal ramp x + y at an interior pixel (6, 5): red at (4.5 + 2/1.1, 3.5 + 2/1.1), value sum of the two coordinates; bilinear of a linear ramp is exact
  std::vector<Rgb3> dr(w * h);
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) dr[y * w + x] = {x + y + 1.0, 0.0, x + y + 1.0};
  const std::vector<Rgb3> dout = os::ApplyChromaticAberration(dr, w, h, 0.1);
  Chk(Near(dout[5 * w + 6].r, (4.5 + 2.0 / 1.1) + (3.5 + 2.0 / 1.1), 1e-9), "red of a diagonal ramp reads the point shifted along both axes");
  Chk(Near(dout[5 * w + 6].b, (4.5 + 2.0 / 0.9) + (3.5 + 2.0 / 0.9), 1e-9), "blue of a diagonal ramp reads the point shifted along both axes");
  // opposite strength swaps the roles
  const std::vector<Rgb3> neg = os::ApplyChromaticAberration(ramp, w, h, -0.1);
  Chk(Near(neg[3 * w + 7].r, 4.5 + 3.0 / 0.9, 1e-9) && Near(neg[3 * w + 7].b, 3.0 * (4.5 + 3.0 / 1.1), 1e-9), "a negative strength swaps red and blue");
  // strength 0 and the limit
  const std::vector<Rgb3> none = os::ApplyChromaticAberration(ramp, w, h, 0.0);
  bool same = true;
  for (size_t i = 0; i < ramp.size(); ++i) same = same && none[i].r == ramp[i].r && none[i].g == ramp[i].g && none[i].b == ramp[i].b;
  Chk(same, "strength 0 changes nothing");
  const std::vector<Rgb3> big = os::ApplyChromaticAberration(ramp, w, h, 5.0), bigNeg = os::ApplyChromaticAberration(ramp, w, h, -5.0);
  Chk(Near(big[3 * w + 6].r, 4.5 + 2.0 / 1.2, 1e-9) && Near(big[3 * w + 6].b, 3.0 * (4.5 + 2.0 / 0.8), 1e-9), "the strength is limited to 0.2");
  Chk(Near(bigNeg[3 * w + 6].r, 4.5 + 2.0 / 0.8, 1e-9) && Near(bigNeg[3 * w + 6].b, 3.0 * (4.5 + 2.0 / 1.2), 1e-9), "and to -0.2");
  const std::vector<Rgb3> nanS = os::ApplyChromaticAberration(ramp, w, h, std::nan(""));
  Chk(nanS[3 * w + 6].r == ramp[3 * w + 6].r && nanS[3 * w + 6].b == ramp[3 * w + 6].b, "an unknown strength counts as 0");
  const std::vector<Rgb3> mism = os::ApplyChromaticAberration(std::vector<Rgb3>(10, Rgb3{1, 2, 3}), w, h, 0.1);
  Chk(mism.size() == 10 && mism[3].r == 1.0 && mism[3].b == 3.0, "a buffer that does not match the size is returned as it is");
  // the sampling positions themselves
  const os::ChromaSource s0 = os::ChromaticAberrationSource(4, 3, w, h, 0.15);
  Chk(s0.rx == 4.5 && s0.ry == 3.5 && s0.bx == 4.5 && s0.by == 3.5, "the middle pixel reads its own centre");
  const os::ChromaSource s1 = os::ChromaticAberrationSource(8, 0, w, h, 0.1);
  Chk(Near(s1.rx, 4.5 + 4.0 / 1.1, 1e-12) && Near(s1.ry, 3.5 - 3.0 / 1.1, 1e-12) && Near(s1.bx, 4.5 + 4.0 / 0.9, 1e-12) && Near(s1.by, 3.5 - 3.0 / 0.9, 1e-12), "the sampling positions of a corner pixel");
}

// LENS-0011. Clauses: with every effect off the output equals the input bit for bit (a 16 x 12 HDR image of pseudo-random values up to 6), including
// when the off effects still carry radius, threshold, seed and a negative vignette; a mismatched size returns the image unchanged; each effect on
// by itself changes the image: bloom by exactly the documented amount (an impulse of 5 over threshold 1 at intensity 0.5 and radius 0 becomes
// 5 + 0.5 (5 - 1) = 7 and nothing around it changes; with a radius the energy added is intensity * (5 - 1) = 2 spread symmetrically by the
// Gaussian weights), the vignette by its gain, the grain within 1 +- g, the aberration on a ramp; the effects do not leak into each other.
D8_EXTRA_TEST(Sq15OutscapeLensEffectsAllOffLeaveThePlainImageAlone) {
  const int w = 16, h = 12;
  std::vector<Rgb3> img(w * h);
  uint32_t st = 12345u;
  auto rnd = [&]() { st = st * 1664525u + 1013904223u; return (st >> 8) / 16777216.0 * 6.0; };
  for (Rgb3& p : img) p = {rnd(), rnd(), rnd()};
  auto equal = [&](const std::vector<Rgb3>& a, const std::vector<Rgb3>& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i)
      if (a[i].r != b[i].r || a[i].g != b[i].g || a[i].b != b[i].b) return false;
    return true;
  };
  os::LensEffects off;
  Chk(equal(os::ApplyLensEffects(img, w, h, off), img), "every effect off returns the plain image");
  os::LensEffects off2;
  off2.bloomIntensity = -0.5; off2.bloomThreshold = 0.1; off2.bloomRadiusFractionOfHeight = 0.3; off2.grainSeed = 99u; off2.vignette = -0.5; off2.grain = -1.0; off2.chromaticAberration = 0.0;
  Chk(equal(os::ApplyLensEffects(img, w, h, off2), img), "off effects that carry other settings still change nothing");
  Chk(equal(os::ApplyLensEffects(img, w + 1, h, os::LensEffects{0.5, 1.0, 0.1, 0.1, 0.5, 0.5, 1u}), img), "a size that does not match the buffer returns the image as it is");
  // bloom
  std::vector<Rgb3> dark(16 * 16, Rgb3{0.5, 0.5, 0.5});
  dark[8 * 16 + 8] = {5.0, 5.0, 0.2};
  os::LensEffects b0;
  b0.bloomIntensity = 0.5; b0.bloomThreshold = 1.0; b0.bloomRadiusFractionOfHeight = 0.0;
  const std::vector<Rgb3> o0 = os::ApplyLensEffects(dark, 16, 16, b0);
  Chk(Near(o0[8 * 16 + 8].r, 7.0, 1e-12) && Near(o0[8 * 16 + 8].g, 7.0, 1e-12) && o0[8 * 16 + 8].b == 0.2, "bloom at radius 0 adds intensity * (v - threshold) in place, only above the threshold");
  Chk(o0[8 * 16 + 9].r == 0.5 && o0[0].g == 0.5, "bloom at radius 0 leaves the neighbours alone");
  os::LensEffects b1 = b0;
  b1.bloomRadiusFractionOfHeight = 0.25;  // radius 4 px on a 16 px high image, sigma 4/3
  const std::vector<Rgb3> o1 = os::ApplyLensEffects(dark, 16, 16, b1);
  double kw[9], ks = 0;
  for (int i = -4; i <= 4; ++i) { kw[i + 4] = std::exp(-0.5 * i * i / (16.0 / 9.0)); ks += kw[i + 4]; }
  for (int i = 0; i < 9; ++i) kw[i] /= ks;
  double added = 0;
  bool shape = true;
  for (int y = 0; y < 16; ++y)
    for (int x = 0; x < 16; ++x) {
      const int dx = x - 8, dy = y - 8;
      const double expect = 0.5 + (std::abs(dx) <= 4 && std::abs(dy) <= 4 ? 0.5 * 4.0 * kw[dx + 4] * kw[dy + 4] : 0.0) + (x == 8 && y == 8 ? 4.5 : 0.0);
      shape = shape && Near(o1[y * 16 + x].g, expect, 1e-12);
      added += o1[y * 16 + x].g - dark[y * 16 + x].g;
    }
  Chk(shape, "bloom with a radius spreads the excess by the separable Gaussian weights sigma 4/3 cut at 4 pixels");
  Chk(Near(added, 0.5 * 4.0, 1e-9), "the energy added is intensity * (v - threshold)");
  Chk(Near(o1[8 * 16 + 8].b, 0.2, 1e-12) && Near(o1[8 * 16 + 9].b, 0.5, 1e-12), "the blue channel (below the threshold) glows nowhere");
  // the radius follows the image height: the same fraction on a taller image reaches farther
  std::vector<Rgb3> tall(16 * 32, Rgb3{0.5, 0.5, 0.5});
  tall[16 * 16 + 8] = {5.0, 5.0, 5.0};
  const std::vector<Rgb3> o2 = os::ApplyLensEffects(tall, 16, 32, b1);  // radius 8 px, sigma 8/3
  Chk(o2[16 * 21 + 8].g > 0.5 + 1e-4, "on a taller image the same fraction of the height reaches five pixels out");
  Chk(o1[13 * 16 + 8].g == 0.5, "while on the shorter image five pixels out is untouched");
  // vignette / grain each change the plain image
  os::LensEffects v;
  v.vignette = 0.4;
  const std::vector<Rgb3> ov = os::ApplyLensEffects(img, w, h, v);
  Chk(!equal(ov, img) && Near(ov[0].r, img[0].r * os::ArtisticVignetteGain(0, 0, w, h, 0.4), 1e-12), "the vignette on its own darkens by its gain");
  os::LensEffects g;
  g.grain = 0.3;
  const std::vector<Rgb3> og = os::ApplyLensEffects(img, w, h, g);
  bool within = true;
  for (size_t i = 0; i < img.size(); ++i) within = within && og[i].r >= img[i].r * 0.7 && og[i].r < img[i].r * 1.3 && og[i].r == os::ApplyFilmGrain(img[i].r, 0.3, static_cast<int>(i % w), static_cast<int>(i / w), 0u);
  Chk(!equal(og, img) && within, "the grain on its own multiplies by 1 +- strength");
  os::LensEffects c;
  c.chromaticAberration = 0.1;
  const std::vector<Rgb3> oc = os::ApplyLensEffects(img, w, h, c);
  bool greenSame = true;
  for (size_t i = 0; i < img.size(); ++i) greenSame = greenSame && oc[i].g == img[i].g;
  Chk(!equal(oc, img) && greenSame, "the aberration on its own changes red and blue and not green");
  // a negative aberration is an effect too (red and blue trade places)
  os::LensEffects negCa;
  negCa.chromaticAberration = -0.1;
  const std::vector<Rgb3> onegCa = os::ApplyLensEffects(img, w, h, negCa);
  Chk(!equal(onegCa, img) && equal(onegCa, os::ApplyChromaticAberration(img, w, h, -0.1)), "a negative aberration changes the image like the single-effect function");
  // all four on: the fixed order bloom, aberration, vignette, grain (written out here from the single-effect functions), and not another order
  os::LensEffects all;
  all.bloomIntensity = 0.5; all.bloomThreshold = 1.0; all.bloomRadiusFractionOfHeight = 0.25; all.chromaticAberration = 0.1; all.vignette = 0.4; all.grain = 0.3; all.grainSeed = 5u;
  const int W2 = 16, H2 = 16;
  std::vector<Rgb3> src(W2 * H2);
  for (int y = 0; y < H2; ++y)
    for (int x = 0; x < W2; ++x) src[y * W2 + x] = {0.5 + 0.1 * x, 0.4 + 0.05 * y, 0.3 + 0.02 * (x + y)};
  src[3 * W2 + 12] = {6.0, 5.0, 4.0};
  const std::vector<Rgb3> both = os::ApplyLensEffects(src, W2, H2, all);
  std::vector<Rgb3> ref = src;
  os::ApplyBloomToImage(&ref, W2, H2, 1.0, 0.5, 0.25);
  ref = os::ApplyChromaticAberration(ref, W2, H2, 0.1);
  os::ApplyArtisticVignette(&ref, W2, H2, 0.4);
  os::ApplyFilmGrainToImage(&ref, W2, H2, 0.3, 5u);
  Chk(equal(both, ref), "with all four effects on the stack equals bloom, aberration, vignette, grain in that order");
  std::vector<Rgb3> other = src;
  os::ApplyArtisticVignette(&other, W2, H2, 0.4);
  os::ApplyBloomToImage(&other, W2, H2, 1.0, 0.5, 0.25);
  other = os::ApplyChromaticAberration(other, W2, H2, 0.1);
  os::ApplyFilmGrainToImage(&other, W2, H2, 0.3, 5u);
  double worst = 0;
  for (size_t i = 0; i < ref.size(); ++i) worst = std::max(worst, std::fabs(ref[i].r - other[i].r));
  Chk(worst > 1e-3, "a different order gives a different image (vignette before bloom differs by " + S(worst) + ")");
  std::vector<Rgb3> other2 = src;
  os::ApplyBloomToImage(&other2, W2, H2, 1.0, 0.5, 0.25);
  os::ApplyFilmGrainToImage(&other2, W2, H2, 0.3, 5u);
  other2 = os::ApplyChromaticAberration(other2, W2, H2, 0.1);
  os::ApplyArtisticVignette(&other2, W2, H2, 0.4);
  double worst2 = 0;
  for (size_t i = 0; i < ref.size(); ++i) worst2 = std::max(worst2, std::fabs(ref[i].r - other2[i].r));
  Chk(worst2 > 1e-3, "grain before the aberration differs from grain last (" + S(worst2) + ")");
}
