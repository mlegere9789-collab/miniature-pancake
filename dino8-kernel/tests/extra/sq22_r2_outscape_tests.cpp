// SQ22 r2: extra assertions for the Outscape rows that the mutation gate found weakly covered (spot cone hard edge, penumbra upper bound,
// oblique Fresnel and the glass energy shares seen from the glass material row, dither range and noise statistics).
// Every expected value is derived in the comment above the test from a closed form, a standard formula written in a different form from the
// code, or a separate reference computation in the test.
#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

#include "dino8/kernel/outscape_grade.h"
#include "dino8/kernel/outscape_shade.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::outscape;

const double kPi22 = 3.14159265358979323846;
bool Near22(double a, double b, double tol) { return std::fabs(a - b) <= tol; }
double Rad22(double d) { return d * kPi22 / 180.0; }
}  // namespace

// D8-ENSCAPE-LIGHT-0006 (spot cone edges). Statement: between the inner and outer cone the falloff is smooth, with no visible ring at the inner edge.
// Oracle: smoothstep s(t) = t^2 (3 - 2t) with t = (outer - theta)/(outer - inner): s(1) = 1 and s(0) = 0, with s'(0) = s'(1) = 0, so the ramp
// meets the plateau value 1 at the inner angle and 0 at the outer angle exactly (no jump = no ring). The edge values are therefore exact:
// theta = inner gives 1 and theta = outer gives 0 for 20 deg / 40 deg. When the inner angle is not below the outer one the cone is hard: 1 up to and
// including the outer angle, 0 beyond it (an equal pair of angles must never divide 0 by 0); that is the limit of the smooth ramp as the width goes to 0.
D8_EXTRA_TEST(Sq22R2SpotConeEdgesAreExactAndAZeroWidthRampIsAHardCone) {
  const double in = Rad22(20.0), out = Rad22(40.0);
  d8test::Check(SpotConeFalloff(in, in, out) == 1.0 && SpotConeFalloff(out, in, out) == 0.0, "spot edges: exactly 1 at the inner angle and exactly 0 at the outer angle (no step at either end of the ramp)");
  d8test::Check(SpotConeFalloff(0.0, in, out) == 1.0 && SpotConeFalloff(Rad22(41.0), in, out) == 0.0, "spot edges: 1 inside the inner cone, 0 outside the outer cone");
  const double a = Rad22(30.0);
  d8test::Check(SpotConeFalloff(a, a, a) == 1.0 && SpotConeFalloff(std::nextafter(a, 4.0), a, a) == 0.0 && SpotConeFalloff(Rad22(10.0), a, a) == 1.0, "spot hard cone (inner = outer): 1 up to and including the edge, 0 just beyond it, never NaN");
  d8test::Check(SpotConeFalloff(Rad22(30.0), Rad22(35.0), Rad22(30.0)) == 1.0 && SpotConeFalloff(Rad22(30.5), Rad22(35.0), Rad22(30.0)) == 0.0, "spot hard cone (inner above outer): 1 up to and including the outer angle, 0 beyond");
  // closed form in the middle of the ramp as a reference: t = 0.25 gives 0.0625 (3 - 0.5) = 0.15625
  d8test::Check(Near22(SpotConeFalloff(Rad22(35.0), in, out), 0.15625, 1e-12), "spot edges: a quarter of the way in from the outer edge gives 0.15625");
}

// D8-ENSCAPE-SKY-0012 (penumbra bounds). Statement: the sun's angular diameter controls how soft shadows are. Oracle: w = 2 d tan(alpha / 2) is the width
// of the penumbra of a source of full angular size alpha seen from an occluder; tan(alpha/2) is finite only below alpha = pi (a source spanning the whole half
// space has no penumbra width), so alpha = pi is refused with -1 (as is anything above it) while just below pi the width is huge: 2 d / tan(eps/2) with eps = pi - alpha.
D8_EXTRA_TEST(Sq22R2PenumbraWidthRefusesAHalfSpaceSourceAndGrowsWithoutBoundBelowIt) {
  d8test::Check(PenumbraWidth(10.0, kPi22) == -1.0 && PenumbraWidth(10.0, kPi22 + 0.1) == -1.0 && PenumbraWidth(10.0, 7.0) == -1.0, "penumbra: an angular size of pi or more is refused with -1");
  const double alpha = kPi22 - 1e-6;
  const double want = 2.0 * 10.0 / std::tan(0.5e-6);  // tan(alpha/2) = 1/tan((pi - alpha)/2)
  d8test::Check(Near22(PenumbraWidth(10.0, alpha) / want, 1.0, 1e-6), "penumbra: just below pi the width is 2 d / tan((pi - alpha) / 2), about 4e7 for d = 10");
  d8test::Check(PenumbraWidth(-1e-12, 0.01) == -1.0 && PenumbraWidth(5.0, -1e-12) == -1.0 && PenumbraWidth(0.0, 0.01) == 0.0, "penumbra: a negative distance or size is refused, zero distance gives zero width");
}

// D8-ENSCAPE-GLASS-0002 (oblique reflectance and the energy shares of a pane). Statement: the glass index sets the surface reflectance and the pane transmits what the
// two surfaces and the body let through.
// Oracle 1: Fresnel reflectance for unpolarised light written with the incidence and refraction ANGLES: sin t = sin i / n, rs = -sin(i - t)/sin(i + t),
// rp = tan(i - t)/tan(i + t), R = (rs^2 + rp^2)/2 (the library routine works from cosines, so this is a different form). The limit i -> 0 is ((n - 1)/(n + 1))^2.
// Beyond the critical angle asin(n2/n1) (light going from the denser medium out) everything is reflected: R = 1.
// Oracle 2: a bounce-by-bounce series for the pane with the interface reflectance R and the single-pass transmittance tau: the light that enters is (1 - R); every round trip
// inside multiplies the beam by R^2 tau^2; the sums are written as explicit loops of 200 round trips.
D8_EXTRA_TEST(Sq22R2GlassObliqueFresnelAndPaneSharesFollowIndependentForms) {
  bool fresnel = true;
  const double indices[] = {1.5, 2.0, 1.33, 1.05};
  for (double n : indices)
    for (double deg : {5.0, 30.0, 60.0, 80.0, 89.0}) {
      const double i = Rad22(deg), t = std::asin(std::sin(i) / n);
      const double rs = -std::sin(i - t) / std::sin(i + t), rp = std::tan(i - t) / std::tan(i + t);
      const double want = 0.5 * (rs * rs + rp * rp);
      if (!Near22(FresnelUnpolarised(1.0, n, std::cos(i)), want, 1e-12)) fresnel = false;
    }
  d8test::Check(fresnel, "oblique Fresnel: the cosine form agrees with the sine/tangent form for n 1.5, 2, 1.33, 1.05 at 5..89 degrees");
  d8test::Check(Near22(FresnelUnpolarised(1.0, 1.33, 1.0), 0.33 * 0.33 / (2.33 * 2.33), 1e-14) && Near22(FresnelUnpolarised(1.0, 2.0, 1.0), 1.0 / 9.0, 1e-14), "normal incidence: ((n - 1)/(n + 1))^2 for n = 1.33 and n = 2");
  // glass to air: the same formula with the angles swapped, and total reflection above asin(1/n)
  bool out = true;
  for (double deg : {10.0, 25.0, 40.0}) {
    const double i = Rad22(deg), t = std::asin(1.5 * std::sin(i));
    const double rs = -std::sin(i - t) / std::sin(i + t), rp = std::tan(i - t) / std::tan(i + t);
    if (!Near22(FresnelUnpolarised(1.5, 1.0, std::cos(i)), 0.5 * (rs * rs + rp * rp), 1e-12)) out = false;
  }
  d8test::Check(out && FresnelUnpolarised(1.5, 1.0, std::cos(Rad22(42.0))) == 1.0 && FresnelUnpolarised(1.5, 1.0, std::cos(Rad22(89.0))) == 1.0 && FresnelUnpolarised(1.5, 1.0, std::cos(Rad22(41.0))) < 1.0, "glass to air: the angle form agrees below the critical angle 41.81 degrees and everything is reflected above it");
  // the shares of a pane
  bool shares = true;
  for (double R : {0.04, 1.0 / 9.0, 0.3})
    for (double tau : {1.0, 0.8, 0.5}) {
      double refl = R, trans = 0.0, absorbed = 0.0, down = 1.0 - R;
      absorbed += down * (1.0 - tau);
      down *= tau;
      for (int k = 0; k < 200; ++k) {
        trans += down * (1.0 - R);
        double up = down * R;
        absorbed += up * (1.0 - tau);
        up *= tau;
        refl += up * (1.0 - R);
        down = up * R;
        absorbed += down * (1.0 - tau);
        down *= tau;
      }
      const SlabBalance s = GlassSlabBalance(R, tau);
      if (!Near22(s.reflected, refl, 1e-12) || !Near22(s.transmitted, trans, 1e-12) || !Near22(s.absorbed, absorbed, 1e-12)) shares = false;
    }
  d8test::Check(shares, "pane shares: reflected, transmitted and absorbed equal the round-trip series for three reflectances and three body transmittances");
  // the default pane in closed form: R = 0.04, tau = 1: reflected 2R/(1+R), transmitted (1-R)/(1+R), nothing absorbed; tint 0.5: absorbed (1-R)(1-tau)/(1-R tau)
  const SlabBalance clear = GlassSlabBalance(0.04, 1.0), half = GlassSlabBalance(0.04, 0.5);
  d8test::Check(Near22(clear.reflected, 0.08 / 1.04, 1e-14) && Near22(clear.transmitted, 0.96 / 1.04, 1e-14) && clear.absorbed == 0.0 && Near22(half.absorbed, 0.96 * 0.5 / 0.98, 1e-14), "default pane: reflects 0.08/1.04, transmits 0.96/1.04, absorbs nothing; tau 0.5 absorbs 0.96 * 0.5 / 0.98");
  // a glass material passes through the same balance per channel
  GlassMaterial g;
  g.tint = {1.0, 0.5, 0.0};
  g.ior = 1.5;
  const Rgb3 t = GlassNormalTransmittance(g);
  d8test::Check(Near22(t.r, 0.96 / 1.04, 1e-14) && Near22(t.g, 0.96 * 0.96 * 0.5 / (1.0 - 0.0016 * 0.25), 1e-14) && t.b == 0.0, "glass material: per channel T = (1 - R)^2 tau / (1 - R^2 tau^2) with R = 0.04 for tau 1, 0.5 and 0");
}

// D8-ENSCAPE-EXPOSURE-0024 (dither range and spatial statistics). Statement: eight-bit output dithers so gradients show no banding and the dither has zero mean error.
// Oracle for the range: the code is floor(255 v + n + 0.5) limited to 0..255, with the noise n in (-1, 1): for v a hair below 1 (255 v = 255 - 2.5e-7) the unclamped codes
// are 254, 255 or 256 and the limit must keep every result at 255 or below; for v a hair above 0 they are -1, 0 or 1 and the result stays at 0 or above, so only
// {254, 255} and {0, 1} may occur and both members of each pair do occur. Oracle for the noise: the sum of two independent uniform (-0.5, 0.5) values has the
// triangular density (1 - |x|) on (-1, 1): the probability of each quarter-width bin [-1, -0.75), ... , [0.75, 1) is 1/32, 3/32, 5/32, 7/32, 7/32, 5/32, 3/32, 1/32
// (areas of the triangle), a pixel must be uncorrelated with its right, upper and diagonal neighbours and with its mirror pixel (y, x) (for N = 512 pixels per side the
// standard error of a correlation is 1/512 = 0.002, so |r| < 0.01 is five standard errors).
D8_EXTRA_TEST(Sq22R2DitherCodesStayInRangeAndTheNoiseIsTriangularAndSpatiallyUncorrelated) {
  bool hiOk = true, loOk = true, saw254 = false, saw255 = false, saw0 = false, saw1 = false;
  for (int y = 0; y < 128; ++y)
    for (int x = 0; x < 128; ++x) {
      const int hi = QuantizeDithered8(1.0 - 1e-9, x, y), lo = QuantizeDithered8(1e-9, x, y);
      if (hi != 254 && hi != 255) hiOk = false;
      if (lo != 0 && lo != 1) loOk = false;
      saw254 = saw254 || hi == 254;
      saw255 = saw255 || hi == 255;
      saw0 = saw0 || lo == 0;
      saw1 = saw1 || lo == 1;
    }
  d8test::Check(hiOk && saw254 && saw255, "dither range: just below white only the codes 254 and 255 occur (255 is the limit), both do");
  d8test::Check(loOk && saw0 && saw1, "dither range: just above black only the codes 0 and 1 occur (0 is the limit), both do");
  const int N = 512;
  std::vector<double> noise(static_cast<size_t>(N) * N);
  double bins[8] = {0, 0, 0, 0, 0, 0, 0, 0};
  for (int y = 0; y < N; ++y)
    for (int x = 0; x < N; ++x) {
      const double n = DitherNoise(x, y);
      noise[static_cast<size_t>(y) * N + x] = n;
      bins[std::min(7, std::max(0, static_cast<int>(std::floor((n + 1.0) * 4.0))))] += 1.0;
    }
  const double want[8] = {1.0 / 32, 3.0 / 32, 5.0 / 32, 7.0 / 32, 7.0 / 32, 5.0 / 32, 3.0 / 32, 1.0 / 32};
  bool hist = true;
  for (int b = 0; b < 8; ++b) {
    const double p = want[b], se = std::sqrt(p * (1.0 - p) / (N * N));
    if (std::fabs(bins[b] / (N * N) - p) > 5.0 * se) hist = false;
  }
  d8test::Check(hist, "dither noise: the eight quarter-width bins hold 1/32, 3/32, 5/32, 7/32, 7/32, 5/32, 3/32, 1/32 of the pixels (within five standard errors)");
  auto corr = [&](int dx, int dy, bool transpose) {
    double sa = 0.0, sb = 0.0, sab = 0.0, saa = 0.0, sbb = 0.0;
    int count = 0;
    for (int y = 0; y + dy < N; ++y)
      for (int x = 0; x + dx < N; ++x) {
        const double a = noise[static_cast<size_t>(y) * N + x];
        const double b = transpose ? noise[static_cast<size_t>(x) * N + y] : noise[static_cast<size_t>(y + dy) * N + (x + dx)];
        sa += a; sb += b; sab += a * b; saa += a * a; sbb += b * b;
        ++count;
      }
    const double ma = sa / count, mb = sb / count;
    return (sab / count - ma * mb) / std::sqrt((saa / count - ma * ma) * (sbb / count - mb * mb));
  };
  d8test::Check(std::fabs(corr(1, 0, false)) < 0.01 && std::fabs(corr(0, 1, false)) < 0.01 && std::fabs(corr(1, 1, false)) < 0.01 && std::fabs(corr(0, 0, true)) < 0.01, "dither noise: no correlation with the right, upper and diagonal neighbour or with the mirror pixel (|r| < 0.01)");
  d8test::Check(std::fabs(corr(2, 0, false)) < 0.01 && std::fabs(corr(0, 2, false)) < 0.01 && std::fabs(corr(7, 3, false)) < 0.01, "dither noise: no correlation at the offsets (2, 0), (0, 2) and (7, 3) either");
}
