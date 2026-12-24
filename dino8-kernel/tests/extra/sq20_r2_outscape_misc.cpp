// SQ20 repair squad r2: extra assertions for the outscape rows D8-ENSCAPE-MATERIAL-0029, D8-ENSCAPE-FOG-0004, D8-ENSCAPE-EXPOSURE-0022 and
// D8-ENSCAPE-EXPOSURE-0026. Every expected value is derived here from a closed form or a published formula, never read back from the code under test.
//  * Roughness (perceptual) is the product of the value and the map clamped to 0..1, and the microfacet width alpha is its square: p = clamp(v m, 0, 1), alpha = p^2.
//  * Fog of extinction sigma over a path d has the transmittance T = exp(-sigma d); the colour seen is surface T + fog (1 - T) in EVERY channel; sigma 0 leaves the surface colour exactly.
//  * Display encoding: a tone value of exactly 1 (or beyond) is white 1.0 exactly; linear mode keeps the exposed value up to the 1e30 cap and applies the exposure scale.
//  * Tone curves: Reinhard 2002 L / (1 + L) and the Narkowicz ACES fit (2.51 x^2 + 0.03 x) / (2.43 x^2 + 0.59 x + 0.14) clamped to 1, zero for x <= 0.
#include <cmath>
#include <limits>

#include "dino8/kernel/outscape_calc.h"
#include "dino8/kernel/outscape_grade.h"
#include "dino8/kernel/outscape_shade.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::outscape;
bool NearR2(double a, double b, double tol) { return std::fabs(a - b) <= tol; }
}  // namespace

D8_EXTRA_TEST(Sq20R2MicrofacetAlphaIsTheSquareOfTheClampedRoughnessProduct) {
  d8test::Check(NearR2(MicrofacetAlpha(0.5, 1.0), 0.25, 1e-15) && NearR2(MicrofacetAlpha(0.5, 0.5), 0.0625, 1e-15) && NearR2(MicrofacetAlpha(1.2, 0.5), 0.36, 1e-15), "alpha: the square of the product 0.5, 0.25 and 0.6");
  d8test::Check(MicrofacetAlpha(1.5, 1.0) == 1.0 && MicrofacetAlpha(2.0, 0.9) == 1.0 && MicrofacetAlpha(1.0, 1.0) == 1.0 && MicrofacetAlpha(3.0, 3.0) == 1.0, "alpha: a product above 1 is limited to 1, so alpha is exactly 1");
  d8test::Check(MicrofacetAlpha(-0.5, 1.0) == 0.0 && MicrofacetAlpha(0.3, 0.0) == 0.0 && MicrofacetAlpha(-2.0, -2.0) == 1.0, "alpha: a negative product is limited to 0 (and two negatives multiply to a positive)");
  // the width follows roughness monotonically through the mapping: a rougher product never narrows the highlight
  double prev = -1.0;
  bool grows = true;
  for (int i = 0; i <= 8; ++i) {
    const double w = GgxHighlightHalfWidth(MicrofacetAlpha(0.1 * i, 1.0));
    if (w < prev) grows = false;
    prev = w;
  }
  d8test::Check(grows, "highlight width does not decrease as the roughness value goes 0 .. 0.8");
}

D8_EXTRA_TEST(Sq20R2FogColourIsTheTransmittanceBlendInEveryChannel) {
  const Rgb3 surface{0.2, 0.6, 0.9}, fog{0.8, 0.3, 0.5};
  for (double sigma : {0.5, 0.05, 2.0}) {
    for (double d : {2.0, 7.5}) {
      const double T = std::exp(-sigma * d);
      const Rgb3 got = ApplyFog(surface, fog, sigma, d);
      d8test::Check(NearR2(got.r, 0.2 * T + 0.8 * (1.0 - T), 1e-12) && NearR2(got.g, 0.6 * T + 0.3 * (1.0 - T), 1e-12) && NearR2(got.b, 0.9 * T + 0.5 * (1.0 - T), 1e-12), "fog: every channel is surface * T + fog * (1 - T) with T = exp(-sigma d)");
    }
  }
  const Rgb3 none = ApplyFog(surface, fog, 0.0, 5.0), neg = ApplyFog(surface, fog, -1.0, 5.0), back = ApplyFog(surface, fog, 0.7, -3.0);
  d8test::Check(none.r == 0.2 && none.g == 0.6 && none.b == 0.9 && neg.r == 0.2 && neg.g == 0.6 && neg.b == 0.9, "fog: zero (or negative) density leaves the surface colour exactly");
  d8test::Check(back.r == 0.2 && back.g == 0.6 && back.b == 0.9, "fog: a negative distance is no distance (surface colour exactly)");
  const Rgb3 thick = ApplyFog(surface, fog, 50.0, 10.0);
  d8test::Check(NearR2(thick.r, 0.8, 1e-12) && NearR2(thick.g, 0.3, 1e-12) && NearR2(thick.b, 0.5, 1e-12), "fog: an optically thick fog shows exactly the fog colour");
  double prev = -1.0;
  bool monotone = true;
  for (double s : {0.0, 0.01, 0.1, 0.5, 1.0, 3.0}) {
    const double o = FogOpacity(s, 2.0);
    if (!(o >= prev) || o < 0.0 || o > 1.0) monotone = false;
    prev = o;
  }
  d8test::Check(monotone && NearR2(FogOpacity(0.5, 2.0), 1.0 - std::exp(-1.0), 1e-15), "fog: opacity rises with the density and is 1 - exp(-sigma d)");
}

D8_EXTRA_TEST(Sq20R2OutputEncodingSaturatesAtExactWhiteAndLinearKeepsTheExposedValue) {
  const double inf = std::numeric_limits<double>::infinity();
  for (ToneCurve c : {ToneCurve::Reinhard, ToneCurve::Aces}) {
    d8test::Check(EncodeOutputChannel(OutputEncoding::SrgbDisplay, c, 1e300, 1.0) == 1.0 && EncodeOutputChannel(OutputEncoding::SrgbDisplay, c, inf, 1.0) == 1.0 && EncodeOutputChannel(OutputEncoding::SrgbDisplay, c, 1e25, 1e25) == 1.0, "display: a very bright value is exactly white 1.0");
  }
  // 1e30 / (1 + 1e30) rounds to exactly 1.0 in double precision, so the Reinhard tone value is 1 and the encoded value must be exactly 1 (not the curve's 0.99999999999999989)
  d8test::Check(EncodeOutputChannel(OutputEncoding::SrgbDisplay, ToneCurve::Reinhard, 1e30, 1.0) == 1.0, "display: a tone value of exactly 1 encodes to exactly 1.0");
  // mid value: Reinhard(1) = 0.5, sRGB transfer 1.055 * 0.5^(1/2.4) - 0.055
  const double want = 1.055 * std::pow(0.5, 1.0 / 2.4) - 0.055;
  d8test::Check(NearR2(EncodeOutputChannel(OutputEncoding::SrgbDisplay, ToneCurve::Reinhard, 1.0, 1.0), want, 1e-9), "display: scene value 1 is tone 0.5 and then the sRGB curve");
  d8test::Check(EncodeOutputChannel(OutputEncoding::LinearScene, ToneCurve::Reinhard, 1e31, 1.0) == 1e30 && EncodeOutputChannel(OutputEncoding::LinearScene, ToneCurve::Aces, inf, 1.0) == 1e30 && EncodeOutputChannel(OutputEncoding::LinearScene, ToneCurve::Aces, 5e29, 1.0) == 5e29 && EncodeOutputChannel(OutputEncoding::LinearScene, ToneCurve::Reinhard, 1e29, 100.0) == 1e30, "linear: values beyond 1e30 (and +inf) are capped at +1e30 and values below it pass");
  const double nan = std::numeric_limits<double>::quiet_NaN();
  d8test::Check(EncodeOutputChannel(OutputEncoding::LinearScene, ToneCurve::Reinhard, -2.0, 1.0) == 0.0 && EncodeOutputChannel(OutputEncoding::LinearScene, ToneCurve::Aces, nan, 1.0) == 0.0 && EncodeOutputChannel(OutputEncoding::LinearScene, ToneCurve::Aces, 1.0, -2.0) == 0.0 &&
                    EncodeOutputChannel(OutputEncoding::LinearScene, ToneCurve::Aces, -inf, 1.0) == 0.0 && EncodeOutputChannel(OutputEncoding::SrgbDisplay, ToneCurve::Reinhard, -2.0, 1.0) == 0.0 && EncodeOutputChannel(OutputEncoding::SrgbDisplay, ToneCurve::Aces, nan, 1.0) == 0.0, "linear and display: negative values, a negative exposure scale and NaN give exactly 0");
  d8test::Check(EncodeOutputChannel(OutputEncoding::LinearScene, ToneCurve::Reinhard, 0.25, 8.0) == 2.0 && EncodeOutputChannel(OutputEncoding::LinearScene, ToneCurve::Aces, 3.0, 0.5) == 1.5, "linear: the exposure scale multiplies the value and nothing else is applied (no tone curve, no clamp at 1)");
}

D8_EXTRA_TEST(Sq20R2ToneCurvesFollowTheirPublishedFormulas) {
  for (double x : {0.05, 0.25, 1.0, 3.0, 40.0}) d8test::Check(NearR2(ToneReinhard(x), x / (1.0 + x), 1e-14), "Reinhard L / (1 + L)");
  d8test::Check(ToneReinhard(0.0) == 0.0 && ToneReinhard(-2.0) == 0.0, "Reinhard: zero and negative give 0");
  for (double x : {0.05, 0.18, 0.5, 1.0, 3.0}) {
    const double want = (2.51 * x * x + 0.03 * x) / (2.43 * x * x + 0.59 * x + 0.14);
    d8test::Check(NearR2(ToneAcesFit(x), want, 1e-12), "ACES fit (2.51 x^2 + 0.03 x) / (2.43 x^2 + 0.59 x + 0.14)");
  }
  // beyond x = 100 the unclamped fit is 1.0329 > 1: clamped to exactly 1
  d8test::Check(ToneAcesFit(100.0) == 1.0 && ToneAcesFit(1e6) == 1.0 && ToneAcesFit(0.0) == 0.0 && ToneAcesFit(-3.0) == 0.0, "ACES fit: clamped to 1 above its crossing, 0 for x <= 0");
  d8test::Check(ToneAcesFit(0.18) > 0.26 && ToneAcesFit(0.18) < 0.27, "ACES fit of middle grey 0.18 is about 0.2669");
}
