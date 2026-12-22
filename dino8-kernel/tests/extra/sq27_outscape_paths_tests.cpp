// SQ27 outscape: bounce limits and Russian roulette of light paths. Functions under test: dino8/kernel/outscape_sq27_paths.h. Rows: D8-BLENDER-CENSUS-0689 (bounces before Russian roulette),
// D8-BLENDER-CENSUS-0693 (maximum transmission bounces), D8-BLENDER-CENSUS-0695 (maximum transparent bounces).
// Oracles: the furnace of path-tracing theory: the radiance after k diffuse bounces of albedo a is e a^k, so the sum is the geometric series e (1 - a^(K+1)) / (1 - a); Russian roulette with the weight 1/q is an
// unbiased estimator, so its expected radiance is that same series whatever the number of free bounces; the probability that a path is still alive at bounce k > m is a^k (the throughput after the reweighting is 1), so the expected
// number of vertices is min(m, K) + 1 + the sum of a^k for k = m + 1 .. K; the transmittance of N equal glass sheets is t^N.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/outscape_sq27_paths.h"
#include "test_registry.h"

namespace {

namespace os = dino8::kernel::outscape;
using os::BounceKind;
using os::BounceLayer;
using os::BounceLimits;

void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }
bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }
double Series(double a, int k0, int k1) {  // sum of a^k for k = k0 .. k1
  double s = 0.0;
  for (int k = k0; k <= k1; ++k) s += std::pow(a, k);
  return s;
}
std::vector<BounceLayer> Sheets(BounceKind kind, int n, double factor) { return std::vector<BounceLayer>(static_cast<size_t>(n), BounceLayer{kind, factor}); }

}  // namespace

// D8-BLENDER-CENSUS-0689 (bounces before Russian roulette). Clauses: for albedo 0.5, emission 1, 1 free bounce and at most 3 bounces the expected radiance is 1.875 (1 + 0.5 + 0.25 + 0.125) and the expected number of path vertices
// 2.375 (1 + 1 + 0.25 + 0.125); over albedo 0.2, 0.5, 0.8, 0.95 and 1, free bounces 0 .. 6 and at most 0, 1, 5 and 12 bounces the expected radiance is e (a^0 + ... + a^K) whatever the number of free bounces (unbiased) and the expected
// vertices are min(m, K) + 1 + (a^(m+1) + ... + a^K); with albedo 1 nothing is ever terminated (K + 1 vertices); with albedo 0 the path has one vertex and radiance e; the number of vertices never decreases as the free
// bounces grow, and for albedo below 1 it increases strictly while m < K; more free bounces than K give the full K + 1 vertices (no roulette); an albedo below 0 or not a number counts as 0 and one above 1 as 1; a negative number of
// free bounces counts as 0 and a negative maximum as 0; negative control: roulette shortens paths (m = 0 gives fewer vertices than m = K) but not the radiance.
D8_EXTRA_TEST(Sq27OutscapeRouletteKeepsTheRadianceAndShortensThePaths) {
  const os::RouletteExpectation hand = os::RouletteExpected(0.5, 1.0, 1, 3);
  Chk(Near(hand.radiance, 1.875, 1e-12) && Near(hand.vertices, 2.375, 1e-12), "albedo 0.5, 1 free bounce, at most 3: radiance 1.875, vertices 2.375");
  bool radianceOk = true, verticesOk = true;
  for (double a : {0.2, 0.5, 0.8, 0.95, 1.0})
    for (int m = 0; m <= 6; ++m)
      for (int k : {0, 1, 5, 12}) {
        const os::RouletteExpectation r = os::RouletteExpected(a, 3.0, m, k);
        radianceOk = radianceOk && Near(r.radiance, 3.0 * Series(a, 0, k), 1e-9);
        verticesOk = verticesOk && Near(r.vertices, std::min(m, k) + 1 + Series(a, m + 1, k), 1e-9);
      }
  Chk(radianceOk, "the expected radiance is e times the geometric series whatever the number of free bounces (unbiased)");
  Chk(verticesOk, "the expected number of vertices is min(m, K) + 1 + the series of a^k from m + 1 to K");
  bool ones = true;
  for (int m = 0; m <= 4; ++m) ones = ones && Near(os::RouletteExpected(1.0, 2.0, m, 7).vertices, 8.0, 1e-12) && Near(os::RouletteExpected(1.0, 2.0, m, 7).radiance, 16.0, 1e-12);
  Chk(ones, "with albedo 1 nothing is terminated: 8 vertices and radiance 16 for emission 2 and 7 bounces");
  Chk(Near(os::RouletteExpected(0.0, 2.5, 0, 9).radiance, 2.5, 1e-12) && Near(os::RouletteExpected(0.0, 2.5, 3, 9).vertices, 1.0, 1e-12), "with albedo 0 the path has one vertex and the radiance e");
  bool mono = true, strict = true;
  for (double a : {0.3, 0.7, 0.9}) {
    double prev = os::RouletteExpected(a, 1.0, 0, 8).vertices;
    for (int m = 1; m <= 10; ++m) {
      const double v = os::RouletteExpected(a, 1.0, m, 8).vertices;
      mono = mono && v >= prev - 1e-12;
      if (m <= 8) strict = strict && v > prev + 1e-9;
      prev = v;
    }
  }
  Chk(mono && strict, "more free bounces never shorten the expected path, and lengthen it strictly while m < K (albedo below 1)");
  Chk(Near(os::RouletteExpected(0.6, 1.0, 8, 8).vertices, 9.0, 1e-12) && Near(os::RouletteExpected(0.6, 1.0, 20, 8).vertices, 9.0, 1e-12), "free bounces of K or more leave the full K + 1 vertices");
  bool bad = true;
  for (double a : {-0.5, -1e-9, std::nan("")}) bad = bad && Near(os::RouletteExpected(a, 2.0, 1, 5).radiance, 2.0, 1e-12) && Near(os::RouletteExpected(a, 2.0, 1, 5).vertices, 1.0, 1e-12);
  Chk(bad && Near(os::RouletteExpected(1.5, 2.0, 1, 5).radiance, 12.0, 1e-12) && Near(os::RouletteExpected(1.5, 2.0, 1, 5).vertices, 6.0, 1e-12) && Near(os::RouletteExpected(7.0, 2.0, 0, 5).vertices, 6.0, 1e-12), "an albedo below 0 or not a number counts as 0, one above 1 counts as 1 (every bounce survives: 6 vertices, radiance 12)");
  Chk(Near(os::RouletteExpected(0.5, 1.0, -4, 3).vertices, os::RouletteExpected(0.5, 1.0, 0, 3).vertices, 1e-12) && Near(os::RouletteExpected(0.5, 1.0, 2, -3).radiance, 1.0, 1e-12) && Near(os::RouletteExpected(0.5, 1.0, 2, -3).vertices, 1.0, 1e-12), "a negative number of free bounces counts as 0, a negative maximum as 0");
  Chk(os::RouletteExpected(0.5, 1.0, 0, 8).vertices < os::RouletteExpected(0.5, 1.0, 8, 8).vertices - 3.0 && Near(os::RouletteExpected(0.5, 1.0, 0, 8).radiance, os::RouletteExpected(0.5, 1.0, 8, 8).radiance, 1e-12), "negative control: roulette shortens the paths (m = 0 against m = K) but keeps the radiance");
}

// D8-BLENDER-CENSUS-0693 (maximum transmission bounces). Clauses: three glass sheets of transmittance 0.9 in front of an emitter of radiance 10 give 10 x 0.729 = 7.29 when 3 transmission bounces are allowed and nothing with 2;
// one sheet with a limit of 0 gives nothing (a limit of 0 forbids the kind), a limit below 0 counts as 0; the default limit is 12: twelve sheets of 0.9 give 10 x 0.9^12 and thirteen give nothing; diffuse, glossy and
// transparent surfaces do not use up the transmission limit (two sheets and three other surfaces with a transmission limit of 2 still pass: 10 x 0.9^2 x the other factors) while the total limit counts every kind (the same path
// with total 4 gives nothing, with 5 it passes); an empty list gives the emitter radiance whatever the limits; the limit of another kind does not matter (diffuse 0 with only glass in the path); a factor above 1 counts as 1, a factor below 0 or
// not a number as 0 (no light); the order of the surfaces does not change the result; negative control: the same path with limit 3 and with limit 2 differs.
D8_EXTRA_TEST(Sq27OutscapeMaxTransmissionBouncesEndLongGlassPaths) {
  BounceLimits lim;
  lim.transmission = 3;
  Chk(Near(os::PathRadianceThroughLayers(Sheets(BounceKind::Transmission, 3, 0.9), lim, 10.0), 7.29, 1e-9), "three sheets of 0.9 with 3 transmission bounces allowed give 7.29");
  lim.transmission = 2;
  Chk(os::PathRadianceThroughLayers(Sheets(BounceKind::Transmission, 3, 0.9), lim, 10.0) == 0.0 && Near(os::PathRadianceThroughLayers(Sheets(BounceKind::Transmission, 2, 0.9), lim, 10.0), 8.1, 1e-9), "with 2 allowed the third sheet ends the path, two sheets give 8.1");
  lim.transmission = 0;
  Chk(os::PathRadianceThroughLayers(Sheets(BounceKind::Transmission, 1, 0.9), lim, 10.0) == 0.0 && Near(os::PathRadianceThroughLayers({}, lim, 10.0), 10.0, 0.0), "a limit of 0 forbids glass; no surfaces at all give the emitter radiance");
  lim.transmission = -5;
  Chk(os::PathRadianceThroughLayers(Sheets(BounceKind::Transmission, 1, 0.9), lim, 10.0) == 0.0, "a limit below 0 counts as 0");
  const BounceLimits def;
  Chk(Near(os::PathRadianceThroughLayers(Sheets(BounceKind::Transmission, 12, 0.9), def, 10.0), 10.0 * std::pow(0.9, 12), 1e-9) && os::PathRadianceThroughLayers(Sheets(BounceKind::Transmission, 13, 0.9), def, 10.0) == 0.0, "the default limit is 12: twelve sheets pass, thirteen do not");
  std::vector<BounceLayer> mixed = {{BounceKind::Diffuse, 0.8}, {BounceKind::Transmission, 0.9}, {BounceKind::Transparent, 0.5}, {BounceKind::Transmission, 0.9}, {BounceKind::Glossy, 0.7}};
  BounceLimits two = def;
  two.transmission = 2;
  Chk(Near(os::PathRadianceThroughLayers(mixed, two, 10.0), 10.0 * 0.8 * 0.9 * 0.5 * 0.9 * 0.7, 1e-9), "other kinds do not use up the transmission limit");
  two.total = 4;
  Chk(os::PathRadianceThroughLayers(mixed, two, 10.0) == 0.0, "the total limit counts every kind: 5 bounces with total 4 give nothing");
  two.total = 5;
  Chk(Near(os::PathRadianceThroughLayers(mixed, two, 10.0), 10.0 * 0.8 * 0.9 * 0.5 * 0.9 * 0.7, 1e-9), "total 5 lets the same path pass");
  BounceLimits noDiffuse = def;
  noDiffuse.diffuse = 0; noDiffuse.glossy = 0; noDiffuse.transparent = 0;
  Chk(Near(os::PathRadianceThroughLayers(Sheets(BounceKind::Transmission, 4, 0.9), noDiffuse, 10.0), 10.0 * std::pow(0.9, 4), 1e-9), "the limits of the other kinds do not matter for a path of glass only");
  Chk(Near(os::PathRadianceThroughLayers(Sheets(BounceKind::Transmission, 2, 1.5), def, 10.0), 10.0, 1e-12) && os::PathRadianceThroughLayers(Sheets(BounceKind::Transmission, 2, -0.1), def, 10.0) == 0.0 && os::PathRadianceThroughLayers(Sheets(BounceKind::Transmission, 2, std::nan("")), def, 10.0) == 0.0 && Near(os::PathRadianceThroughLayers(Sheets(BounceKind::Transmission, 2, 1.0), def, 10.0), 10.0, 1e-12) && os::PathRadianceThroughLayers(Sheets(BounceKind::Transmission, 2, 0.0), def, 10.0) == 0.0 && Near(os::PathRadianceThroughLayers(Sheets(BounceKind::Transmission, 2, 0.5), def, 10.0), 2.5, 1e-12), "a factor above 1 counts as 1, below 0 or not a number as 0; 1 passes everything, 0 nothing, 0.5 twice gives a quarter");
  std::vector<BounceLayer> rev(mixed.rbegin(), mixed.rend());
  Chk(Near(os::PathRadianceThroughLayers(rev, two, 10.0), os::PathRadianceThroughLayers(mixed, two, 10.0), 1e-9), "the order of the surfaces does not change the result");
  BounceLimits l3 = def, l2 = def;
  l3.transmission = 3; l2.transmission = 2;
  Chk(os::PathRadianceThroughLayers(Sheets(BounceKind::Transmission, 3, 0.9), l3, 10.0) != os::PathRadianceThroughLayers(Sheets(BounceKind::Transmission, 3, 0.9), l2, 10.0), "negative control: limit 3 and limit 2 give different results for three sheets");
}

// D8-BLENDER-CENSUS-0695 (maximum transparent bounces). Clauses: five cut-out layers of alpha 0.25 (they pass 0.75 each) in front of an emitter of radiance 8 give 8 x 0.75^5 = 1.8984375; the default limit is 8: eight layers pass, nine
// give nothing; with the limit 4 the fifth layer ends the path (four layers pass), a limit of 0 or below forbids any; a fully transparent layer (alpha 0, factor 1) still counts one bounce, so nine of them end the path
// with the default limit; the transparent limit is separate from the transmission limit (default 12): ten glass sheets and eight cut-outs pass together, and nine cut-outs do not even with a huge transmission limit; the total
// limit (default 12) counts them too: eight cut-outs and five sheets (13 bounces) give nothing; a layer of alpha 1 (factor 0) blocks the light even within the limit; negative control: a limit of 5 and of 4 differ for five layers.
D8_EXTRA_TEST(Sq27OutscapeMaxTransparentBouncesEndLongCutoutPaths) {
  const BounceLimits def;
  Chk(Near(os::PathRadianceThroughLayers(Sheets(BounceKind::Transparent, 5, 0.75), def, 8.0), 1.8984375, 1e-12), "five cut-outs of alpha 0.25 give 8 x 0.75^5 = 1.8984375");
  Chk(Near(os::PathRadianceThroughLayers(Sheets(BounceKind::Transparent, 8, 0.75), def, 8.0), 8.0 * std::pow(0.75, 8), 1e-12) && os::PathRadianceThroughLayers(Sheets(BounceKind::Transparent, 9, 0.75), def, 8.0) == 0.0, "the default limit is 8: eight layers pass, nine give nothing");
  BounceLimits four = def;
  four.transparent = 4;
  Chk(Near(os::PathRadianceThroughLayers(Sheets(BounceKind::Transparent, 4, 0.75), four, 8.0), 8.0 * std::pow(0.75, 4), 1e-12) && os::PathRadianceThroughLayers(Sheets(BounceKind::Transparent, 5, 0.75), four, 8.0) == 0.0, "with the limit 4 the fifth layer ends the path");
  BounceLimits none = def;
  none.transparent = 0;
  Chk(os::PathRadianceThroughLayers(Sheets(BounceKind::Transparent, 1, 0.75), none, 8.0) == 0.0 && Near(os::PathRadianceThroughLayers({}, none, 8.0), 8.0, 0.0), "a limit of 0 forbids any cut-out layer");
  none.transparent = -3;
  Chk(os::PathRadianceThroughLayers(Sheets(BounceKind::Transparent, 1, 1.0), none, 8.0) == 0.0, "a limit below 0 counts as 0");
  Chk(Near(os::PathRadianceThroughLayers(Sheets(BounceKind::Transparent, 8, 1.0), def, 8.0), 8.0, 1e-12) && os::PathRadianceThroughLayers(Sheets(BounceKind::Transparent, 9, 1.0), def, 8.0) == 0.0, "a fully transparent layer (factor 1) still counts one bounce");
  std::vector<BounceLayer> both = Sheets(BounceKind::Transmission, 4, 0.9);
  const std::vector<BounceLayer> cut = Sheets(BounceKind::Transparent, 8, 0.75);
  both.insert(both.end(), cut.begin(), cut.end());
  BounceLimits wide = def;
  wide.total = 100; wide.transmission = 100;
  Chk(Near(os::PathRadianceThroughLayers(both, def, 8.0), 8.0 * std::pow(0.9, 4) * std::pow(0.75, 8), 1e-12), "four sheets and eight cut-outs (12 bounces) pass together under the defaults");
  both.push_back({BounceKind::Transmission, 0.9});
  Chk(os::PathRadianceThroughLayers(both, def, 8.0) == 0.0 && Near(os::PathRadianceThroughLayers(both, wide, 8.0), 8.0 * std::pow(0.9, 5) * std::pow(0.75, 8), 1e-12), "13 bounces exceed the default total of 12 but pass with a total of 100");
  wide.transparent = 8;
  Chk(os::PathRadianceThroughLayers(Sheets(BounceKind::Transparent, 9, 0.75), wide, 8.0) == 0.0, "nine cut-outs do not pass even with huge transmission and total limits");
  Chk(os::PathRadianceThroughLayers(Sheets(BounceKind::Transparent, 3, 0.0), def, 8.0) == 0.0 && Near(os::PathRadianceThroughLayers(Sheets(BounceKind::Transparent, 2, 1.0 + 1e-9), def, 8.0), 8.0, 1e-12) && os::PathRadianceThroughLayers(Sheets(BounceKind::Transparent, 2, std::nan("")), def, 8.0) == 0.0 && os::PathRadianceThroughLayers(Sheets(BounceKind::Transparent, 2, -0.5), def, 8.0) == 0.0, "an opaque layer (factor 0) blocks the light within the limit; a factor slightly above 1 counts as 1, below 0 or not a number as 0");
  BounceLimits five = def, four2 = def;
  five.transparent = 5; four2.transparent = 4;
  Chk(os::PathRadianceThroughLayers(Sheets(BounceKind::Transparent, 5, 0.75), five, 8.0) > 0.0 && os::PathRadianceThroughLayers(Sheets(BounceKind::Transparent, 5, 0.75), four2, 8.0) == 0.0, "negative control: limit 5 and limit 4 differ for five layers");
}
