// SQ8 outscape: tests of include/dino8/kernel/outscape_shade.h (light sources, glass, fog) for the Register rows D8-ENSCAPE-LIGHT-0005/0006/0008/0009/
// 0013/0014/0016, D8-ENSCAPE-SKY-0012, D8-ENSCAPE-GLASS-0003/0006/0012/0013 and D8-ENSCAPE-FOG-0004/0005/0012. Every expected value is derived in the comment
// above its test (closed forms, an independent numeric quadrature or ray construction written in the test, or a bounce-by-bounce energy simulation), never read
// from the code under test, and every test carries a negative control.
#include <cmath>
#include <vector>

#include "dino8/kernel/outscape_shade.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::outscape;

const double kPiS = 3.14159265358979323846;
bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }
double Rad(double d) { return d * kPiS / 180.0; }

// D8-ENSCAPE-LIGHT-0008. Statement: a uniform disc of luminance L and radius r seen from its axis at distance d gives the illuminance pi L r^2 / (r^2 + d^2) on a
// facing receiver. Independent route: the illuminance integral E = integral of L cos(theta_s) cos(theta_r) / s^2 dA over the disc; on the axis both cosines are d/s with
// s^2 = rho^2 + d^2, so E = L integral from 0 to r of d^2 / (rho^2 + d^2)^2 * 2 pi rho drho, evaluated here by a 200000-step midpoint rule. Hand values: L = 1000,
// r = 0.5, d = 1.5: pi * 1000 * 0.25 / 2.5 = 100 pi = 314.159265; d = 0 (touching the disc): pi L = 3141.59265 (the whole hemisphere is covered); r = 1, d = 1: pi L / 2
// = 1570.7963. A point source of the same intensity pi L r^2 would give pi L r^2 / d^2 = 349.07 at 1.5, which is 11 % too high. Refused with -1: negative luminance, r = 0, d < 0.
D8_EXTRA_TEST(Sq8OutscapeDiscLightIlluminanceOnAxis) {
  d8test::Check(Near(DiscLightIlluminance(1000.0, 0.5, 1.5), 314.1592653589793, 1e-9), "disc light: L 1000, r 0.5, d 1.5 gives 100 pi lux");
  d8test::Check(Near(DiscLightIlluminance(1000.0, 0.5, 0.0), 3141.592653589793, 1e-9) && Near(DiscLightIlluminance(1000.0, 1.0, 1.0), 1570.7963267948967, 1e-9), "disc light: touching the disc gives pi L, r = d gives pi L / 2");
  bool quadrature = true;
  const double cases[][3] = {{1000.0, 0.5, 1.5}, {250.0, 2.0, 0.7}, {80.0, 0.1, 10.0}, {3.0, 5.0, 5.0}};
  for (const auto& c : cases) {
    const int N = 200000;
    double e = 0.0;
    for (int i = 0; i < N; ++i) {
      const double rho = (i + 0.5) / N * c[1];
      const double s2 = rho * rho + c[2] * c[2];
      e += c[0] * c[2] * c[2] / (s2 * s2) * 2.0 * kPiS * rho * (c[1] / N);
    }
    if (std::fabs(DiscLightIlluminance(c[0], c[1], c[2]) - e) > 1e-7 * e) quadrature = false;
  }
  d8test::Check(quadrature, "disc light: matches the numeric integral of L cos cos / s^2 over the disc for four disc/distance pairs");
  d8test::Check(!Near(kPiS * 1000.0 * 0.25 / (1.5 * 1.5), DiscLightIlluminance(1000.0, 0.5, 1.5), 10.0), "disc light negative control: the point-source formula pi L r^2 / d^2 (349.07) is not the disc result");
  d8test::Check(DiscLightIlluminance(0.0, 0.5, 1.5) == 0.0 && Near(DiscLightIlluminance(0.5, 0.5, 1.5), 0.15707963267948966, 1e-12), "disc light: a dark disc gives 0 lux and a dim disc (L 0.5) gives 0.15708 lux (small luminances are not refused)");
  d8test::Check(DiscLightIlluminance(-1.0, 0.5, 1.5) == -1.0 && DiscLightIlluminance(1000.0, 0.0, 1.5) == -1.0 && DiscLightIlluminance(1000.0, 0.5, -0.1) == -1.0, "disc light: negative luminance, zero radius and negative distance are refused");
}

// D8-ENSCAPE-LIGHT-0009. Statement: a sphere light of uniform luminance L radiates evenly (its intensity is the same in every direction), has total flux 4 pi^2 r^2 L, and at
// a distance d > r from its centre lights a facing surface with pi L r^2 / d^2, exactly what a point of the same flux would; at d <= r the illuminance is refused (-1).
// Independent routes: (1) the intensity seen from a direction is L times the projected area of the sphere, the integral of max(0, n . dir) over the surface; that is summed
// here over a 300 x 600 grid of surface patches for the directions x, y and (1,1,1)/sqrt3, giving pi r^2 for each (isotropy). (2) The illuminance from a cap of half angle alpha
// = asin(r/d): E = L 2 pi integral of cos(theta) sin(theta) dtheta from 0 to alpha, midpoint rule 100000 steps. Hand values: L = 2000, r = 0.2: intensity pi L r^2 = 251.327412;
// flux 4 pi * 251.327412 = 3158.273408 lm; at d = 1: 251.327412 lux; at d = 0.22 (just outside): 251.327412 / 0.0484 = 5192.69. Negative control: using the sphere surface
// area 4 pi r^2 for the projected area would give an intensity four times too large.
D8_EXTRA_TEST(Sq8OutscapeSphereLightActsAsPointOfSameFlux) {
  d8test::Check(Near(SphereLightIntensity(2000.0, 0.2), 251.32741228718345, 1e-9) && Near(SphereLightFlux(2000.0, 0.2), 3158.273408348595, 1e-8), "sphere light: L 2000, r 0.2 has intensity 251.327 cd and flux 3158.27 lm");
  d8test::Check(Near(SphereLightIlluminance(2000.0, 0.2, 1.0), 251.32741228718345, 1e-9) && Near(SphereLightIlluminance(2000.0, 0.2, 0.22), 251.32741228718345 / 0.0484, 1e-6), "sphere light: illuminance is intensity / d^2 at d = 1 and just outside the sphere");
  d8test::Check(Near(SphereLightIlluminance(2000.0, 0.2, 1.0), SphereLightFlux(2000.0, 0.2) / (4.0 * kPiS * 1.0), 1e-9), "sphere light: the same as a point source of the same flux (flux / (4 pi d^2))");
  const double dirs[3][3] = {{1, 0, 0}, {0, 1, 0}, {0.5773502691896258, 0.5773502691896258, 0.5773502691896258}};
  bool isotropic = true;
  for (const auto& dir : dirs) {
    double area = 0.0;
    const int NT = 300, NP = 600;
    for (int i = 0; i < NT; ++i) {
      const double th = (i + 0.5) / NT * kPiS;
      for (int j = 0; j < NP; ++j) {
        const double ph = (j + 0.5) / NP * 2.0 * kPiS;
        const double nx = std::sin(th) * std::cos(ph), ny = std::sin(th) * std::sin(ph), nz = std::cos(th);
        const double c = nx * dir[0] + ny * dir[1] + nz * dir[2];
        if (c > 0.0) area += c * std::sin(th) * (kPiS / NT) * (2.0 * kPiS / NP) * 0.04;  // r = 0.2: r^2 = 0.04
      }
    }
    if (!Near(2000.0 * area, 251.32741228718345, 0.05)) isotropic = false;
  }
  d8test::Check(isotropic, "sphere light: the projected area (and so the intensity) is pi r^2 in the x, y and diagonal directions");
  const double alpha = std::asin(0.2 / 1.0);
  double cap = 0.0;
  const int N = 100000;
  for (int i = 0; i < N; ++i) {
    const double th = (i + 0.5) / N * alpha;
    cap += 2000.0 * 2.0 * kPiS * std::cos(th) * std::sin(th) * (alpha / N);
  }
  d8test::Check(Near(cap, SphereLightIlluminance(2000.0, 0.2, 1.0), 1e-5), "sphere light: the integral over the subtended cap equals the formula");
  d8test::Check(SphereLightIlluminance(0.0, 0.2, 1.0) == 0.0 && Near(SphereLightIlluminance(0.5, 0.2, 1.0), 0.06283185307179587, 1e-12), "sphere light: a dark sphere gives 0 lux and a dim one (L 0.5) 0.062832 lux (small luminances are not refused)");
  d8test::Check(SphereLightIlluminance(2000.0, 0.2, 0.2) == -1.0 && SphereLightIlluminance(2000.0, 0.2, 0.1) == -1.0 && SphereLightIlluminance(2000.0, 0.0, 1.0) == -1.0 && SphereLightIlluminance(-1.0, 0.2, 1.0) == -1.0,
                "sphere light: a distance at or inside the radius, a zero radius and a negative luminance are refused");
  d8test::Check(!Near(4.0 * kPiS * 0.04 * 2000.0, SphereLightIntensity(2000.0, 0.2), 100.0), "sphere light negative control: the surface area 4 pi r^2 is not the projected area");
}

// D8-ENSCAPE-LIGHT-0005. Statement: a spot light has an outer cone angle beyond which it gives no light and an inner angle inside which it is at full strength.
// Hand values with inner 20 deg, outer 40 deg: 0 deg -> 1, 10 -> 1, exactly 20 -> 1, 41 -> 0, 90 -> 0, exactly 40 -> 0 (smooth end). Degenerate cone inner = outer = 30 deg is hard:
// 29.9 -> 1, exactly 30 -> 1 (inside), 30.1 -> 0; an inner angle above the outer one (40, 30): 30 -> 1, 31 -> 0. Negative control: a cone that is lit beyond the outer angle (value at 45 deg) fails.
D8_EXTRA_TEST(Sq8OutscapeSpotConeInnerFullOuterDark) {
  const double in = Rad(20.0), out = Rad(40.0);
  d8test::Check(SpotConeFalloff(0.0, in, out) == 1.0 && SpotConeFalloff(Rad(10.0), in, out) == 1.0 && SpotConeFalloff(in, in, out) == 1.0, "spot cone: full strength at the axis, inside the inner angle and exactly at it");
  d8test::Check(SpotConeFalloff(Rad(41.0), in, out) == 0.0 && SpotConeFalloff(Rad(90.0), in, out) == 0.0 && Near(SpotConeFalloff(out, in, out), 0.0, 1e-15), "spot cone: no light beyond the outer angle (and none at it)");
  d8test::Check(SpotConeFalloff(Rad(29.9), Rad(30.0), Rad(30.0)) == 1.0 && SpotConeFalloff(Rad(30.0), Rad(30.0), Rad(30.0)) == 1.0 && SpotConeFalloff(Rad(30.1), Rad(30.0), Rad(30.0)) == 0.0, "spot cone: equal inner and outer angles make a hard cone that includes its edge");
  d8test::Check(SpotConeFalloff(Rad(30.0), Rad(40.0), Rad(30.0)) == 1.0 && SpotConeFalloff(Rad(31.0), Rad(40.0), Rad(30.0)) == 0.0, "spot cone: an inner angle above the outer one acts as a hard cone at the outer angle");
  d8test::Check(SpotConeFalloff(Rad(30.0), in, out) > 0.0 && SpotConeFalloff(Rad(30.0), in, out) < 1.0, "spot cone: between the angles the strength is partial");
  d8test::Check(!(SpotConeFalloff(Rad(45.0), in, out) > 0.0), "spot cone negative control: 45 deg is outside a 40 deg outer cone");
}

// D8-ENSCAPE-LIGHT-0006. Statement: between the inner and outer cone the spot falls off smoothly (the smoothstep t^2 (3 - 2t) of t = (outer - theta)/(outer - inner)), with no visible ring
// at the inner edge (zero slope there and at the outer edge). Hand values inner 20, outer 40 deg: 30 deg -> t = 0.5 -> 0.5; 25 -> t = 0.75 -> 0.84375; 35 -> t = 0.25 -> 0.15625;
// 22 -> t = 0.9 -> 0.972; 38 -> t = 0.1 -> 0.028. No ring: one tenth of a milliradian inside the ramp from the inner angle the value is still within 1e-6 of 1 (a linear ramp would
// already have lost 2.9e-4); the same at the outer edge. The value never increases with the angle (sampled every 0.01 degree) and stays in [0, 1].
D8_EXTRA_TEST(Sq8OutscapeSpotConeSmoothFalloff) {
  const double in = Rad(20.0), out = Rad(40.0);
  d8test::Check(Near(SpotConeFalloff(Rad(30.0), in, out), 0.5, 1e-12) && Near(SpotConeFalloff(Rad(25.0), in, out), 0.84375, 1e-12) && Near(SpotConeFalloff(Rad(35.0), in, out), 0.15625, 1e-12), "spot falloff: 0.5, 0.84375 and 0.15625 at 30, 25 and 35 degrees");
  d8test::Check(Near(SpotConeFalloff(Rad(22.0), in, out), 0.972, 1e-12) && Near(SpotConeFalloff(Rad(38.0), in, out), 0.028, 1e-12), "spot falloff: 0.972 at 22 degrees and 0.028 at 38 degrees");
  d8test::Check(Near(SpotConeFalloff(in + 1e-4, in, out), 1.0, 1e-6) && Near(SpotConeFalloff(out - 1e-4, in, out), 0.0, 1e-6), "spot falloff: zero slope at both edges (no ring at the inner edge)");
  bool monotone = true;
  double prev = 1.0;
  for (int i = 0; i <= 6000; ++i) {
    const double v = SpotConeFalloff(Rad(i * 0.01), in, out);
    if (v > prev + 1e-15 || v < 0.0 || v > 1.0) monotone = false;
    prev = v;
  }
  d8test::Check(monotone, "spot falloff: non-increasing and within [0, 1] over 0 to 60 degrees in 0.01 degree steps");
  d8test::Check(!Near(1.0 - (Rad(25.0) - in) / (out - in), SpotConeFalloff(Rad(25.0), in, out), 0.05), "spot falloff negative control: a linear ramp (0.75 at 25 degrees) is not the smooth curve (0.84375)");
}

// D8-ENSCAPE-LIGHT-0013. Statement: light strength can be entered as lumens, candela or watts with a luminous efficacy, and watts times efficacy gives lumens. Hand values: 100 W at
// 15 lm/W = 1500 lm; 10 W at 683 lm/W = 6830 lm; 0 W = 0 lm. A bare lumen figure spreads over the sphere, I = Phi / (4 pi): 1500 lm = 119.366207 cd; 60 W at 12 lm/W = 720 lm,
// 720 / (4 pi) = 180 / pi = 57.2957795 cd; candela pass through unchanged (300 cd = 300). A lumen figure in a 60 degree (full angle) cone covers 2 pi (1 - cos 30 deg) =
// 0.841787214 sr: 800 lm -> 950.358934 cd; a 180 degree cone is a hemisphere (2 pi sr): 1000 lm -> 159.154943 cd. Refused with -1: negative values, efficacy <= 0 for watts, a cone wider than
// 360 degrees. Negative control: dividing by 2 pi (hemisphere) for a sphere figure would give 238.7 cd for 1500 lm.
D8_EXTRA_TEST(Sq8OutscapeLightStrengthUnits) {
  d8test::Check(Near(LumensFromWatts(100.0, 15.0), 1500.0, 1e-12) && Near(LumensFromWatts(10.0, 683.0), 6830.0, 1e-12) && LumensFromWatts(0.0, 15.0) == 0.0, "units: watts times efficacy is lumens (100 W at 15 lm/W is 1500 lm)");
  d8test::Check(Near(IntensityCandela(StrengthUnit::Lumens, 1500.0), 119.36620731892151, 1e-9), "units: 1500 lm over the sphere is 119.366 cd");
  d8test::Check(Near(IntensityCandela(StrengthUnit::Watts, 60.0, 12.0), 180.0 / kPiS, 1e-9), "units: 60 W at 12 lm/W is 720 lm = 180/pi = 57.2958 cd");
  d8test::Check(IntensityCandela(StrengthUnit::Candela, 300.0) == 300.0, "units: a candela value passes through unchanged");
  d8test::Check(Near(IntensityCandela(StrengthUnit::Lumens, 800.0, 0.0, Rad(60.0)), 950.3589342314992, 1e-8) && Near(IntensityCandela(StrengthUnit::Lumens, 1000.0, 0.0, Rad(180.0)), 159.15494309189535, 1e-9), "units: 800 lm in a 60 degree cone is 950.359 cd, 1000 lm in a hemisphere 159.155 cd");
  d8test::Check(IntensityCandela(StrengthUnit::Lumens, -1.0) == -1.0 && IntensityCandela(StrengthUnit::Watts, 5.0, 0.0) == -1.0 && IntensityCandela(StrengthUnit::Watts, 5.0, -3.0) == -1.0 && IntensityCandela(StrengthUnit::Watts, -5.0, 15.0) == -1.0 &&
                    IntensityCandela(StrengthUnit::Lumens, 100.0, 0.0, Rad(400.0)) == -1.0 && IntensityCandela(StrengthUnit::Candela, -2.0) == -1.0, "units: negative values, a zero or negative efficacy and a cone wider than 360 degrees are refused");
  d8test::Check(Near(LumensFromWatts(10.0, 0.5), 5.0, 1e-15) && Near(CandelaFromLumens(1500.0), 119.36620731892151, 1e-9) && CandelaFromLumens(0.0) == 0.0 && IntensityCandela(StrengthUnit::Lumens, 0.0) == 0.0 && IntensityCandela(StrengthUnit::Candela, 0.0) == 0.0 &&
                    IntensityCandela(StrengthUnit::Watts, 0.0, 15.0) == 0.0 && Near(IntensityCandela(StrengthUnit::Watts, 0.5, 1.0), 0.039788735772973836, 1e-12), "units: zero strengths are valid (0 cd), small ones are not refused (0.5 W at 1 lm/W is 0.0398 cd), the sphere is the default spread");
  d8test::Check(Near(CandelaFromLumens(100.0, 0.5), 511.95671020277496, 1e-9) && Near(CandelaFromLumens(100.0, 2.0 * kPiS), 100.0 / (4.0 * kPiS), 1e-12) && IntensityCandela(StrengthUnit::Watts, 5.0) == -1.0, "units: a 0.5 rad cone gives 511.957 cd per 100 lm, a 360 degree cone is the whole sphere, and watts without an efficacy are refused");
  d8test::Check(LumensFromWatts(-5.0, 15.0) == -1.0 && LumensFromWatts(5.0, 0.0) == -1.0 && LumensFromWatts(5.0, -3.0) == -1.0 && CandelaFromLumens(-1.0) == -1.0 && CandelaFromLumens(100.0, Rad(400.0)) == -1.0, "units: the conversion functions themselves refuse negative watts, a zero or negative efficacy, negative lumens and an over-wide cone");
  d8test::Check(!Near(IntensityCandela(StrengthUnit::Lumens, 1500.0), 1500.0 / (2.0 * kPiS), 1.0), "units negative control: a sphere figure is not divided by 2 pi");
}

// D8-ENSCAPE-LIGHT-0014. Statement: a dimming control from 0 to 100 percent scales intensity linearly (values outside the range are clamped to it). Hand values for I = 800 cd: 0 % -> 0,
// 100 % -> 800, 50 % -> 400, 37.5 % -> 300, 25 % -> 200; additivity of the factor: D(I, 30) + D(I, 45) = D(I, 75) = 600; clamping: -10 % -> 0, 130 % -> 800. Negative control: a
// squared (perceptual) curve would give 200 for 50 %.
D8_EXTRA_TEST(Sq8OutscapeDimmingIsLinear) {
  d8test::Check(DimmedIntensity(800.0, 0.0) == 0.0 && Near(DimmedIntensity(800.0, 100.0), 800.0, 1e-12) && Near(DimmedIntensity(800.0, 50.0), 400.0, 1e-12) && Near(DimmedIntensity(800.0, 37.5), 300.0, 1e-12) && Near(DimmedIntensity(800.0, 25.0), 200.0, 1e-12), "dimming: 0, 100, 50, 37.5 and 25 percent of 800 cd");
  d8test::Check(Near(DimmedIntensity(800.0, 30.0) + DimmedIntensity(800.0, 45.0), DimmedIntensity(800.0, 75.0), 1e-12) && Near(DimmedIntensity(800.0, 75.0), 600.0, 1e-12), "dimming: linear (30 % + 45 % = 75 % = 600 cd)");
  d8test::Check(DimmedIntensity(800.0, -10.0) == 0.0 && Near(DimmedIntensity(800.0, 130.0), 800.0, 1e-12), "dimming: values outside 0..100 are clamped");
  d8test::Check(!Near(DimmedIntensity(800.0, 50.0), 200.0, 1.0), "dimming negative control: 50 percent is not a squared curve");
}

// D8-ENSCAPE-LIGHT-0016. Statement: the penumbra width behind an occluder is 2 d tan(alpha / 2) for a source of angular size alpha at distance d behind the occluder edge.
// Independent construction: a source of radius R seen at distance S spans the segment from (-R, S) to (R, S) over the occluder edge at the origin, so alpha = 2 atan(R/S). The two
// grazing rays run from the source ends through the edge and on to the receiver plane at height -d; a ray from P through the origin reaches y = -d at O + (d / P.y) (O - P) = (-P.x d / S, -d),
// so the lit/dark band between the two hits is 2 R d / S wide. Hand values: R = 1, S = 100, d = 5: 0.1; R = S (alpha 90 deg), d = 3: 6 (= 2 d tan 45); alpha 120 deg (R/S = tan 60 = 1.7320508), d = 2:
// 6.9282032. The sun, R = 6.957e8 m, S = 1.496e11 m, d = 10 m: 0.09300802 m. Alpha = 0 (a point source) gives 0 (hard shadow), d = 0 gives 0. Refused with -1: negative distance, alpha < 0 or alpha >= pi.
// Negative control: 2 d tan(alpha) gives 0.2 for the first case.
D8_EXTRA_TEST(Sq8OutscapePenumbraWidthFromAngularSize) {
  struct C { double R, S, d; };
  const C cases[] = {{1.0, 100.0, 5.0}, {1.0, 1.0, 3.0}, {1.7320508075688772, 1.0, 2.0}, {6.957e8, 1.496e11, 10.0}, {0.3, 7.0, 0.001}};
  bool all = true;
  for (const C& c : cases) {
    const double alpha = 2.0 * std::atan(c.R / c.S);
    // grazing rays from (R, S) and (-R, S) through the origin to the receiver plane y = -d
    const double hitA = -(c.R) * (c.d / c.S), hitB = -(-c.R) * (c.d / c.S);
    const double expected = std::fabs(hitB - hitA);
    if (!Near(PenumbraWidth(c.d, alpha), expected, 1e-12 * std::max(1.0, expected))) all = false;
  }
  d8test::Check(all, "penumbra: the formula matches the width between the two grazing rays for five source/occluder/receiver geometries");
  d8test::Check(Near(PenumbraWidth(5.0, 2.0 * std::atan(0.01)), 0.1, 1e-12) && Near(PenumbraWidth(3.0, Rad(90.0)), 6.0, 1e-12) && Near(PenumbraWidth(2.0, Rad(120.0)), 6.928203230275509, 1e-12), "penumbra: hand values 0.1, 6 and 6.9282");
  d8test::Check(Near(PenumbraWidth(10.0, 2.0 * std::atan(6.957e8 / 1.496e11)), 0.09300802139037433, 1e-12), "penumbra: the sun at 10 m gives 0.093008 m");
  d8test::Check(PenumbraWidth(5.0, 0.0) == 0.0 && PenumbraWidth(0.0, Rad(30.0)) == 0.0, "penumbra: a point source or a receiver at the occluder gives a hard edge (width 0)");
  d8test::Check(PenumbraWidth(-1.0, 0.1) == -1.0 && PenumbraWidth(1.0, -0.1) == -1.0 && PenumbraWidth(1.0, kPiS) == -1.0 && PenumbraWidth(1.0, 4.0) == -1.0, "penumbra: negative distance, negative angle and angles of 180 degrees or more are refused");
  d8test::Check(!Near(2.0 * 5.0 * std::tan(2.0 * std::atan(0.01)), PenumbraWidth(5.0, 2.0 * std::atan(0.01)), 0.05), "penumbra negative control: the full-angle tangent doubles the width");
}

// D8-ENSCAPE-SKY-0012. Statement: the sun's angular diameter, 0.533 degrees by default (published solar radius 6.957e8 m over the mean distance 1.496e11 m: 2 atan(R / S) =
// 0.5328929 degrees), controls how soft shadow edges are: the penumbra of an edge at 10 m is 2 * 10 * tan(0.2664464 deg) = 0.0930080 m, within 0.1 %; it grows with the diameter (1.0 degree gives
// 0.1745 m by 2 d tan(0.5 deg), double the default diameter gives about double the width) and is 0 for a diameter of 0 (hard shadows). Negative control: the 5.33 degree misreading would give ten
// times the width.
D8_EXTRA_TEST(Sq8OutscapeSunAngularDiameterSoftensShadows) {
  const double fromAstronomy = 2.0 * std::atan(6.957e8 / 1.496e11) * 180.0 / kPiS;
  d8test::Check(Near(kSunAngularDiameterDeg, fromAstronomy, 0.001) && kSunAngularDiameterDeg > 0.52 && kSunAngularDiameterDeg < 0.54, "sun disc: the default angular diameter is the published 0.533 degrees");
  const double w = PenumbraWidth(10.0, Rad(kSunAngularDiameterDeg));
  d8test::Check(Near(w, 0.09300802139037433, 0.09300802139037433 * 1e-3), "sun disc: the default gives a 0.0930 m penumbra at 10 m");
  d8test::Check(Near(PenumbraWidth(10.0, Rad(1.0)), 2.0 * 10.0 * std::tan(Rad(0.5)), 1e-12) && Near(PenumbraWidth(10.0, Rad(1.0)), 0.17453, 1e-4), "sun disc: a 1 degree disc gives 0.1745 m");
  d8test::Check(PenumbraWidth(10.0, Rad(2.0 * kSunAngularDiameterDeg)) > 1.99 * w && PenumbraWidth(10.0, Rad(2.0 * kSunAngularDiameterDeg)) < 2.01 * w && PenumbraWidth(10.0, 0.0) == 0.0, "sun disc: doubling the diameter doubles the softness, zero diameter is hard");
  d8test::Check(!(PenumbraWidth(10.0, Rad(5.33)) < 2.0 * w), "sun disc negative control: a 5.33 degree misreading is ten times softer");
}

// D8-ENSCAPE-GLASS-0003. Statement: the tint of coloured glass deepens with thickness: the colour at thickness t is the colour measured at a reference thickness raised, per channel, to the ratio
// t / t_ref. Hand values for a tint (0.8, 0.5, 0.9) measured at 6 mm: at 12 mm the squares (0.64, 0.25, 0.81); at 3 mm the roots (0.894427191, 0.707106781, 0.948683298); at 2 mm the cube roots
// (0.928317767, 0.793700526, 0.965489385); at 6 mm itself the tint; at 0 mm white (1, 1, 1), also for a channel that is 0 at the reference (which stays 0 for t > 0). Thicknesses add by multiplying the
// colours: T(5) T(7) = T(12) (to 1e-12). Refused with (-1, -1, -1): negative thickness, non-positive reference thickness. Negative control: a linear interpolation to white would give 0.9 at 3 mm for 0.8.
D8_EXTRA_TEST(Sq8OutscapeGlassTintDeepensWithThickness) {
  const Rgb3 tint{0.8, 0.5, 0.9};
  const Rgb3 t12 = GlassTintAtThickness(tint, 6.0, 12.0), t3 = GlassTintAtThickness(tint, 6.0, 3.0), t2 = GlassTintAtThickness(tint, 6.0, 2.0), t6 = GlassTintAtThickness(tint, 6.0, 6.0), t0 = GlassTintAtThickness(tint, 6.0, 0.0);
  d8test::Check(Near(t12.r, 0.64, 1e-12) && Near(t12.g, 0.25, 1e-12) && Near(t12.b, 0.81, 1e-12), "glass tint: twice the thickness squares the colour");
  d8test::Check(Near(t3.r, 0.8944271909999159, 1e-12) && Near(t3.g, 0.7071067811865476, 1e-12) && Near(t3.b, 0.9486832980505138, 1e-12), "glass tint: half the thickness takes the square root");
  d8test::Check(Near(t2.r, 0.9283177667225558, 1e-12) && Near(t2.g, 0.7937005259840998, 1e-12) && Near(t2.b, 0.9654893846056297, 1e-12), "glass tint: a third of the thickness takes the cube root");
  d8test::Check(Near(t6.r, 0.8, 1e-12) && Near(t6.g, 0.5, 1e-12) && Near(t6.b, 0.9, 1e-12) && t0.r == 1.0 && t0.g == 1.0 && t0.b == 1.0, "glass tint: the reference thickness gives the measured colour, zero thickness is clear");
  const Rgb3 a = GlassTintAtThickness(tint, 6.0, 5.0), b = GlassTintAtThickness(tint, 6.0, 7.0);
  d8test::Check(Near(a.r * b.r, t12.r, 1e-12) && Near(a.g * b.g, t12.g, 1e-12) && Near(a.b * b.b, t12.b, 1e-12), "glass tint: stacking 5 mm and 7 mm multiplies to the 12 mm colour");
  const Rgb3 black = GlassTintAtThickness({0.0, 0.5, 1.0}, 6.0, 3.0), blackZero = GlassTintAtThickness({0.0, 0.5, 1.0}, 6.0, 0.0);
  d8test::Check(black.r == 0.0 && black.b == 1.0 && blackZero.r == 1.0, "glass tint: an opaque channel stays opaque for t > 0, a clear channel stays clear");
  const Rgb3 u1 = GlassTintAtThickness(tint, 1.0, 2.0), u2 = GlassTintAtThickness(tint, 0.5, 1.0);
  d8test::Check(Near(u1.r, 0.64, 1e-12) && Near(u1.g, 0.25, 1e-12) && Near(u2.b, 0.81, 1e-12), "glass tint: reference thicknesses of 1 and 0.5 work like any other (ratio 2 squares the colour)");
  d8test::Check(GlassTintAtThickness(tint, 6.0, -1.0).r == -1.0 && GlassTintAtThickness(tint, 0.0, 1.0).g == -1.0 && GlassTintAtThickness(tint, -6.0, 1.0).b == -1.0, "glass tint: a negative thickness or a non-positive reference thickness is refused");
  d8test::Check(!Near(t3.r, 0.9, 0.001), "glass tint negative control: the 3 mm value is not the linear blend 0.9");
}

// D8-ENSCAPE-GLASS-0006. Statement: a line seen through a solid glass slab at incidence angle i is displaced sideways by thickness times sin(i - r) / cos r (sin r = sin i / n); a thin sheet does
// not bend the view (0). Independent route written here: vector Snell refraction and plane geometry. The ray d = (sin i, -cos i) hits the top face (normal N = (0, 1)) at the origin, the
// refracted direction is eta d + (eta cos i - sqrt(1 - eta^2 sin^2 i)) N with eta = 1/n, it travels to the depth y = -t, and the displacement is the perpendicular distance from that exit point to
// the original line, |d.x * p.y - d.y * p.x| (exiting parallel to the incident direction). Hand values (computed by the same construction at 15 digits): t = 10, n = 1.5: i = 45 deg 3.2914231 (r = 28.1255 deg),
// i = 60 deg 5.1247201, i = 30 deg 1.9381378; n = 2, i = 45: 4.3984554; 20 mm at 45 deg: 6.5828462 (twice the 10 mm value). i = 0: 0; n = 1: 0; thin sheet: 0. The path does not exist for n = 0.5 at
// 60 degrees (past the critical angle): NaN; negative thickness and n <= 0 give NaN. Negative control: the thickness times tan(i - r) (3.4546 at 45 deg) is not the displacement.
D8_EXTRA_TEST(Sq8OutscapeGlassSlabLateralShift) {
  auto vectorShift = [](double t, double i, double n) {
    const double dx = std::sin(i), dy = -std::cos(i), eta = 1.0 / n;
    const double cosI = std::cos(i), k = 1.0 - eta * eta * (1.0 - cosI * cosI);
    const double tx = eta * dx, ty = eta * dy + (eta * cosI - std::sqrt(k));
    const double px = tx * (t / std::fabs(ty)), py = -t;
    return std::fabs(dx * py - dy * px);
  };
  bool all = true;
  const double cases[][3] = {{10.0, 45.0, 1.5}, {10.0, 60.0, 1.5}, {10.0, 30.0, 1.5}, {10.0, 45.0, 2.0}, {20.0, 45.0, 1.5}, {6.0, 80.0, 1.52}, {3.0, 5.0, 1.33}};
  for (const auto& c : cases)
    if (!Near(GlassLateralShift(c[0], Rad(c[1]), c[2], true), vectorShift(c[0], Rad(c[1]), c[2]), 1e-12)) all = false;
  d8test::Check(all, "glass shift: sin(i-r)/cos r agrees with vector Snell refraction and plane geometry for seven cases");
  d8test::Check(Near(GlassLateralShift(10.0, Rad(45.0), 1.5, true), 3.291423081773203, 1e-9) && Near(GlassLateralShift(10.0, Rad(60.0), 1.5, true), 5.124720131911649, 1e-9) && Near(GlassLateralShift(10.0, Rad(30.0), 1.5, true), 1.9381378215210268, 1e-9) &&
                    Near(GlassLateralShift(10.0, Rad(45.0), 2.0, true), 4.398455392741232, 1e-9) && Near(GlassLateralShift(20.0, Rad(45.0), 1.5, true), 6.582846163546406, 1e-9), "glass shift: hand values 3.2914, 5.1247, 1.9381, 4.3985 and 6.5828");
  d8test::Check(GlassLateralShift(10.0, 0.0, 1.5, true) == 0.0 && Near(GlassLateralShift(10.0, Rad(45.0), 1.0, true), 0.0, 1e-12) && GlassLateralShift(10.0, Rad(45.0), 1.5, false) == 0.0, "glass shift: no shift at normal incidence, for n = 1 or for a thin sheet");
  d8test::Check(GlassLateralShift(0.0, Rad(45.0), 1.5, true) == 0.0 && Near(GlassLateralShift(0.5, Rad(45.0), 1.5, true), 0.1645711540885, 1e-9), "glass shift: a slab of zero thickness shifts nothing and a 0.5 thick one by 0.16457 (thin slabs are valid)");
  d8test::Check(std::isnan(GlassLateralShift(10.0, Rad(60.0), 0.5, true)) && std::isnan(GlassLateralShift(-1.0, 0.3, 1.5, true)) && std::isnan(GlassLateralShift(1.0, 0.3, 0.0, true)), "glass shift: no refracted path past the critical angle, negative thickness or n <= 0 give NaN");
  d8test::Check(!Near(10.0 * std::tan(Rad(45.0) - std::asin(std::sin(Rad(45.0)) / 1.5)), GlassLateralShift(10.0, Rad(45.0), 1.5, true), 0.1), "glass shift negative control: thickness times tan(i - r) is not the displacement");
}

// D8-ENSCAPE-GLASS-0012. Statement: for a glass slab, reflected plus transmitted plus absorbed light add to the incident light, counting every inter-reflection; the absorbed share is 0 for clear glass.
// Independent route: a bounce-by-bounce simulation written here: 1 unit arrives, at each interface R is reflected and 1 - R enters/leaves, each pass through the body keeps tau of the energy and
// the rest is booked as absorbed; 400 round trips are summed. Compared with the formulas for R = 0.04 (the normal-incidence value ((n - 1)/(n + 1))^2 = 0.04 of n = 1.5) and tau = 1, 0.8, 0.5: clear glass
// gives R = 2R/(1+R) = 0.0769231, T = 0.9230769, A = 0; tau 0.8 gives R = 0.0636171, T = 0.7380357, A = 0.1983471 (sum 1). Oblique incidence: the exact Fresnel equations for n = 1.5 give 0.0400 at 0 degrees,
// 0.0415226 at 30, 0.0891867 at 60, 0.3877044 at 80, 0.9041849 at 89 degrees. The sum of the three is 1 at all of them. Negative control: the plain sum of the two interface reflectances (0.08) is not the clear slab's total 0.0769231.
D8_EXTRA_TEST(Sq8OutscapeGlassSlabEnergyBalance) {
  d8test::Check(Near(FresnelUnpolarised(1.0, 1.5, 1.0), 0.04, 1e-12) && Near(FresnelUnpolarised(1.0, 1.5, std::cos(Rad(30.0))), 0.04152262597582152, 1e-12) && Near(FresnelUnpolarised(1.0, 1.5, std::cos(Rad(60.0))), 0.08918671280221274, 1e-12) &&
                    Near(FresnelUnpolarised(1.0, 1.5, std::cos(Rad(80.0))), 0.3877043546914726, 1e-12) && Near(FresnelUnpolarised(1.0, 1.5, std::cos(Rad(89.0))), 0.9041849497801886, 1e-12), "glass balance: Fresnel reflectance of n = 1.5 at 0, 30, 60, 80, 89 degrees");
  // from glass into air (n 1.5 -> 1): total reflection beyond the critical angle asin(1/1.5) = 41.81 deg (R = 1 at 60 degrees); below it the reflectance obeys reciprocity: R(1.5 -> 1 at 30 deg) equals
  // R(1 -> 1.5 at the refracted angle asin(1.5 sin 30 deg) = 48.5904 deg) = 0.0551902
  d8test::Check(FresnelUnpolarised(1.5, 1.0, std::cos(Rad(60.0))) == 1.0 && FresnelUnpolarised(1.5, 1.0, std::cos(Rad(45.0))) == 1.0 && Near(FresnelUnpolarised(1.5, 1.0, std::cos(Rad(30.0))), 0.05519016729537589, 1e-12), "glass balance: glass to air reflects totally past the critical angle and obeys reciprocity below it");
  const double taus[] = {1.0, 0.8, 0.5, 0.0};
  const double Rs[] = {0.04, 0.0891867128, 0.3877043547, 0.9041849498, 0.0};
  bool simulation = true, sumsToOne = true;
  for (double R : Rs)
    for (double tau : taus) {
      double refl = R, trans = 0.0, absorbed = 0.0;
      double down = 1.0 - R;  // energy entering the glass
      absorbed += down * (1.0 - tau);
      down *= tau;
      for (int bounce = 0; bounce < 400; ++bounce) {
        trans += down * (1.0 - R);
        double up = down * R;  // reflected at the back face
        absorbed += up * (1.0 - tau);
        up *= tau;
        refl += up * (1.0 - R);  // leaves through the front
        down = up * R;           // reflected again at the front face
        absorbed += down * (1.0 - tau);
        down *= tau;
      }
      const SlabBalance s = GlassSlabBalance(R, tau);
      if (!Near(s.reflected, refl, 1e-12) || !Near(s.transmitted, trans, 1e-12) || !Near(s.absorbed, absorbed, 1e-12)) simulation = false;
      if (!Near(s.reflected + s.transmitted + s.absorbed, 1.0, 1e-12)) sumsToOne = false;
    }
  d8test::Check(simulation, "glass balance: reflected, transmitted and absorbed match the 400-bounce simulation for five interface reflectances and four body transmittances");
  d8test::Check(sumsToOne, "glass balance: reflected + transmitted + absorbed = 1 in every case");
  const SlabBalance clear = GlassSlabBalance(0.04, 1.0), tinted = GlassSlabBalance(0.04, 0.8);
  d8test::Check(Near(clear.reflected, 0.0769230769230769, 1e-12) && Near(clear.transmitted, 0.9230769230769231, 1e-12) && clear.absorbed == 0.0, "glass balance: clear glass at normal incidence reflects 0.076923 and transmits 0.923077, absorbs nothing");
  d8test::Check(Near(tinted.reflected, 0.06361714395541035, 1e-12) && Near(tinted.transmitted, 0.7380357486065732, 1e-12) && Near(tinted.absorbed, 0.19834710743801648, 1e-12), "glass balance: tau 0.8 gives 0.063617 / 0.738036 / 0.198347");
  d8test::Check(!Near(2.0 * 0.04, clear.reflected, 0.002), "glass balance negative control: the plain sum of two interface reflectances (0.08) is not the slab's total (0.076923)");
}

// D8-ENSCAPE-GLASS-0013. Statement: glass units reflect with the combined reflectance of their interfaces including the light bouncing between them; each glass-air interface reflects r = 0.04 at normal incidence
// (n = 1.5), and a double-glazed unit (two panes, four interfaces) reflects 4 r / (1 + 3 r) = 1/7 = 0.142857, transmitting 6/7. Closed forms for N identical lossless interfaces: R = N r / (1 + (N - 1) r),
// T = (1 - r) / (1 + (N - 1) r): N = 1 -> 0.04, N = 2 -> 0.0769231, N = 3 -> 0.1090909 (= 0.12/1.08), N = 4 -> 0.1428571. Two different interfaces r1 = 0.04, r2 = 0.25: R = 0.04 + 0.96^2 * 0.25/(1 - 0.01) = 3/11 =
// 0.2727273 (the same with the order swapped), T = 0.96 * 0.75/0.99 = 8/11; N = 0 is transparent (R 0, T 1). Independent bounce simulation of the two-interface case written here. Negative controls: the sum of
// reflectances (0.16 for four) and the no-inter-reflection value 1 - 0.96^4 = 0.1507 are not the combined reflectance.
D8_EXTRA_TEST(Sq8OutscapeGlassUnitInterReflection) {
  bool closed = true;
  for (int n = 1; n <= 8; ++n) {
    const double r = 0.04;
    const ReflectTransmit rt = GlassStackReflectance(r, n);
    if (!Near(rt.reflected, n * r / (1.0 + (n - 1) * r), 1e-12) || !Near(rt.transmitted, (1.0 - r) / (1.0 + (n - 1) * r), 1e-12) || !Near(rt.reflected + rt.transmitted, 1.0, 1e-12)) closed = false;
  }
  d8test::Check(closed, "glass unit: N = 1 .. 8 identical interfaces follow N r / (1 + (N-1) r) and conserve energy");
  const ReflectTransmit four = GlassStackReflectance(0.04, 4);
  d8test::Check(Near(four.reflected, 1.0 / 7.0, 1e-12) && Near(four.transmitted, 6.0 / 7.0, 1e-12), "glass unit: a double-glazed unit (four interfaces) reflects 1/7 and transmits 6/7");
  d8test::Check(GlassStackReflectance(0.04, 0).reflected == 0.0 && GlassStackReflectance(0.04, 0).transmitted == 1.0 && GlassStackReflectance(0.04, -1).reflected == -1.0 && GlassStackReflectance(0.04, -1).transmitted == -1.0, "glass unit: no interface is transparent, a negative count is refused");
  d8test::Check(Near(TwoInterfaceReflectance(0.04, 0.25), 3.0 / 11.0, 1e-12) && Near(TwoInterfaceReflectance(0.25, 0.04), 3.0 / 11.0, 1e-12) && Near(TwoInterfaceTransmittance(0.04, 0.25), 8.0 / 11.0, 1e-12), "glass unit: r 0.04 and 0.25 combine to 3/11 reflected, 8/11 transmitted, in either order");
  double refl = 0.04, trans = 0.0, down = 0.96;  // simulate the pair
  for (int i = 0; i < 400; ++i) {
    trans += down * (1.0 - 0.25);
    const double up = down * 0.25;
    refl += up * (1.0 - 0.04);
    down = up * 0.04;
  }
  d8test::Check(Near(TwoInterfaceReflectance(0.04, 0.25), refl, 1e-12) && Near(TwoInterfaceTransmittance(0.04, 0.25), trans, 1e-12), "glass unit: the closed form equals the 400-bounce simulation");
  d8test::Check(!Near(4.0 * 0.04, four.reflected, 0.01) && !Near(1.0 - std::pow(0.96, 4.0), four.reflected, 0.005), "glass unit negative control: neither the plain sum 0.16 nor 1 - 0.96^4 is the combined reflectance");
}

// D8-ENSCAPE-FOG-0004. Statement: a fog density (extinction) control increases opacity monotonically, 1 - exp(-sigma d), and zero density gives an image identical to no fog. Hand values: sigma d = 1 -> 0.6321205588;
// sigma d = 0.5 -> 0.3934693403; sigma 0.1 over 10 m is the same 0.6321205588; opacity strictly increases over sigma = 0.01 .. 1 (step 0.01) at 20 m and stays below 1; zero or negative density gives
// opacity 0 and the colour is returned EXACTLY (bit for bit) at 0 m and at 1e30 m and at an infinite distance; at distance 0 the colour is unchanged for any density.
// Negative control: a linear opacity sigma * d would give 1.0 for sigma d = 1.
D8_EXTRA_TEST(Sq8OutscapeFogDensityOpacityMonotone) {
  d8test::Check(Near(FogOpacity(0.5, 2.0), 0.6321205588285577, 1e-12) && Near(FogOpacity(0.1, 10.0), 0.6321205588285577, 1e-12) && Near(FogOpacity(0.5, 1.0), 0.3934693402873666, 1e-12), "fog opacity: 1 - exp(-1) = 0.632121 and 1 - exp(-0.5) = 0.393469");
  bool increasing = true;
  double prev = 0.0;
  for (int i = 1; i <= 100; ++i) {
    const double o = FogOpacity(i * 0.01, 20.0);
    if (!(o > prev) || !(o < 1.0)) increasing = false;
    prev = o;
  }
  d8test::Check(increasing, "fog opacity: strictly increasing and below 1 for sigma = 0.01 .. 1 at 20 m");
  const Rgb3 c{0.25, 0.5, 0.75}, fog{0.9, 0.9, 1.0};
  bool identical = true;
  for (double dist : {0.0, 3.0, 1e30, std::numeric_limits<double>::infinity()}) {
    const Rgb3 o = ApplyFog(c, fog, 0.0, dist), n = ApplyFog(c, fog, -1.0, dist);
    if (o.r != c.r || o.g != c.g || o.b != c.b || n.r != c.r || n.g != c.g || n.b != c.b) identical = false;
  }
  d8test::Check(identical, "fog opacity: zero (or negative) density returns the colour unchanged at every distance");
  const Rgb3 near0 = ApplyFog(c, fog, 5.0, 0.0);
  d8test::Check(near0.r == c.r && near0.g == c.g && near0.b == c.b, "fog opacity: no distance, no fog");
  d8test::Check(!Near(0.5 * 2.0, FogOpacity(0.5, 2.0), 0.1), "fog opacity negative control: a linear opacity (1.0) is not exponential (0.632)");
}

// D8-ENSCAPE-FOG-0005. Statement: fog has its own colour, separate from the sky colour, which distant objects fade toward: colour = surface * exp(-sigma d) + fogColour * (1 - exp(-sigma d)). Hand values: surface
// (0.2, 0.4, 0.8), fog (0.9, 0.8, 0.6), sigma d = ln 2 (T = 0.5): (0.55, 0.6, 0.7); sigma d = 3 (T = e^-3 = 0.0497871): surface * 0.0497871 + fog * 0.9502129 = (0.865...): r = 0.2 * 0.04978707 + 0.9 *
// 0.95021293 = 0.8652; g = 0.4 * 0.04978707 + 0.8 * 0.95021293 = 0.78009; b = 0.8 * 0.04978707 + 0.6 * 0.95021293 = 0.61004; a very large distance gives exactly the fog colour (opacity 1 to double precision);
// distance 0 gives the surface colour. The sky colour does not appear in the call: two renders with different sky colours and the same fog colour give the same fogged pixel, two different fog colours
// do not. Negative control: fading toward the surface-independent white sky (1,1,1) at T = 0.5 would give (0.6, 0.7, 0.9).
D8_EXTRA_TEST(Sq8OutscapeFogHasItsOwnColour) {
  const Rgb3 surf{0.2, 0.4, 0.8}, fog{0.9, 0.8, 0.6};
  const double s = std::log(2.0);
  const Rgb3 half = ApplyFog(surf, fog, s, 1.0);
  d8test::Check(Near(half.r, 0.55, 1e-12) && Near(half.g, 0.6, 1e-12) && Near(half.b, 0.7, 1e-12), "fog colour: half transmittance gives the mean of surface and fog colour");
  const Rgb3 far3 = ApplyFog(surf, fog, 1.0, 3.0);
  const double t = std::exp(-3.0);
  d8test::Check(Near(far3.r, 0.2 * t + 0.9 * (1.0 - t), 1e-12) && Near(far3.g, 0.4 * t + 0.8 * (1.0 - t), 1e-12) && Near(far3.b, 0.8 * t + 0.6 * (1.0 - t), 1e-12) && Near(far3.r, 0.8652, 1e-4), "fog colour: sigma d = 3 fades to (0.8652, 0.7801, 0.6100)");
  const Rgb3 vfar = ApplyFog(surf, fog, 1.0, 1e4), zero = ApplyFog(surf, fog, 1.0, 0.0);
  d8test::Check(vfar.r == fog.r && vfar.g == fog.g && vfar.b == fog.b && zero.r == surf.r && zero.g == surf.g && zero.b == surf.b, "fog colour: very far is exactly the fog colour, distance 0 exactly the surface");
  const Rgb3 other = ApplyFog(surf, {0.1, 0.1, 0.9}, s, 1.0);
  d8test::Check(!Near(other.r, half.r, 0.1), "fog colour: a different fog colour gives a different faded colour");
  d8test::Check(!Near(0.6, half.r, 0.01) , "fog colour negative control: fading toward white (0.6) is not fading toward the fog colour (0.55)");
}

// D8-ENSCAPE-FOG-0012. Statement: two fog layers on one ray multiply their transmittances and blend their colours in order along the ray. Layers: near (sigma d = ln 2, T1 = 0.5, colour (0.8, 0.8, 0.8)) and far
// (sigma d = ln 4, T2 = 0.25, colour (0.2, 0.4, 0.6)) over a surface (1, 0.5, 0). The light from the surface first crosses the far layer: c2 = surface T2 + far colour (1 - T2) = (0.25 + 0.15, 0.125 + 0.3, 0 + 0.45) =
// (0.4, 0.425, 0.45); then the near layer: c1 = c2 T1 + near colour (1 - T1) = (0.2 + 0.4, 0.2125 + 0.4, 0.225 + 0.4) = (0.6, 0.6125, 0.625). With the surface colour 0 the result is the
// "fog only" part, and the surface's contribution is scaled by T1 T2 = 0.125: surface (1,1,1) minus surface (0,0,0) gives 0.125 on every channel. Swapping the layers (near becomes far) gives
// (0.4*0.25 ... ) a different colour: c2' = surface T1 + near colour (1 - T1) = (0.9, 0.65, 0.4), c1' = c2' T2 + far colour (1 - T2) = (0.375, 0.4625, 0.55)? = (0.225 + 0.15, 0.1625 + 0.3, 0.1 + 0.45) = (0.375, 0.4625, 0.55).
D8_EXTRA_TEST(Sq8OutscapeTwoFogLayersCompositeInOrder) {
  const FogLayer nearL{std::log(2.0), 1.0, {0.8, 0.8, 0.8}}, farL{std::log(4.0), 1.0, {0.2, 0.4, 0.6}};
  const Rgb3 surf{1.0, 0.5, 0.0};
  const Rgb3 out = ApplyTwoFogLayers(surf, nearL, farL);
  d8test::Check(Near(out.r, 0.6, 1e-12) && Near(out.g, 0.6125, 1e-12) && Near(out.b, 0.625, 1e-12), "two fog layers: near over far gives (0.6, 0.6125, 0.625)");
  const Rgb3 swapped = ApplyTwoFogLayers(surf, farL, nearL);
  d8test::Check(Near(swapped.r, 0.375, 1e-12) && Near(swapped.g, 0.4625, 1e-12) && Near(swapped.b, 0.55, 1e-12), "two fog layers: swapping the layers gives a different colour (0.375, 0.4625, 0.55)");
  const Rgb3 white = ApplyTwoFogLayers({1.0, 1.0, 1.0}, nearL, farL), black = ApplyTwoFogLayers({0.0, 0.0, 0.0}, nearL, farL);
  d8test::Check(Near(white.r - black.r, 0.125, 1e-12) && Near(white.g - black.g, 0.125, 1e-12) && Near(white.b - black.b, 0.125, 1e-12), "two fog layers: the surface is scaled by the product of the transmittances (0.5 * 0.25)");
  const FogLayer clearL{0.0, 5.0, {0.0, 0.0, 0.0}};
  const Rgb3 one = ApplyTwoFogLayers(surf, nearL, clearL), plain = ApplyFog(surf, nearL.colour, nearL.sigma, nearL.length);
  d8test::Check(Near(one.r, plain.r, 1e-15) && Near(one.g, plain.g, 1e-15) && Near(one.b, plain.b, 1e-15), "two fog layers: a layer with zero density changes nothing");
  d8test::Check(!Near(out.r, swapped.r, 0.1) && !Near(out.r, (surf.r * 0.125 + 0.8 * 0.5 + 0.2 * 0.75) , 0.01), "two fog layers negative control: a plain sum of fog contributions is not the ordered composite");
}


// D8-ENSCAPE-GLASS-0002. Statement: a glass material is clear with a settable tint, refractive index (1.5 by default) and roughness. Defaults: tint white (1, 1, 1), index 1.5, roughness 0 (smooth, alpha 0). Clear: a default pane
// at normal incidence transmits (1 - R)/(1 + R) with R = ((1.5 - 1)/(1.5 + 1))^2 = 0.04, i.e. 0.9230769 in every channel (the 4 percent reflected at each surface is the only loss); index 2 gives R = 1/9 and T = 0.8; index 1 is
// invisible (T = 1). The tint multiplies per channel through the closed form T = (1 - R)^2 tau / (1 - R^2 tau^2) of a slab whose single pass keeps tau: tint (0.5, 0.8, 0) gives (0.4609844, 0.7380357, 0). Roughness is settable: 0.5 gives
// the microfacet width 0.25, 1 gives 1, 0 gives 0. Settings are limited to what the model can use: index 0.5 becomes 1, roughness 1.7 becomes 1 (and -1 becomes 0), a negative tint channel becomes 0, the defaults pass through unchanged.
// Negative control: a pane that ignored its index would transmit 0.9231 at index 2 as well.
D8_EXTRA_TEST(Sq8OutscapeGlassMaterialDefaultsAndSettings) {
  const GlassMaterial def;
  d8test::Check(def.ior == 1.5 && def.tint.r == 1.0 && def.tint.g == 1.0 && def.tint.b == 1.0 && def.roughness == 0.0 && GlassSurfaceAlpha(def) == 0.0, "glass material: the default is clear and smooth with index 1.5 and a white tint");
  const Rgb3 t = GlassNormalTransmittance(def);
  d8test::Check(Near(t.r, 0.9230769230769231, 1e-12) && Near(t.g, t.r, 1e-15) && Near(t.b, t.r, 1e-15), "glass material: a default pane transmits (1 - 0.04)/(1 + 0.04) = 0.923077 at normal incidence");
  GlassMaterial hi = def;
  hi.ior = 2.0;
  GlassMaterial vac = def;
  vac.ior = 1.0;
  d8test::Check(Near(GlassNormalTransmittance(hi).r, 0.8, 1e-12) && Near(GlassNormalTransmittance(vac).g, 1.0, 1e-15), "glass material: index 2 transmits 0.8 (R = 1/9), index 1 is invisible");
  GlassMaterial tinted = def;
  tinted.tint = {0.5, 0.8, 0.0};
  const Rgb3 tt = GlassNormalTransmittance(tinted);
  d8test::Check(Near(tt.r, 0.46098439375750294, 1e-12) && Near(tt.g, 0.7380357486065732, 1e-12) && tt.b == 0.0, "glass material: the tint acts per channel through the slab formula (0.4610, 0.7380, 0)");
  GlassMaterial rough = def;
  rough.roughness = 0.5;
  GlassMaterial full = def;
  full.roughness = 1.0;
  d8test::Check(Near(GlassSurfaceAlpha(rough), 0.25, 1e-15) && GlassSurfaceAlpha(full) == 1.0, "glass material: roughness 0.5 gives the microfacet width 0.25, roughness 1 gives 1");
  GlassMaterial wild;
  wild.ior = 0.5;
  wild.roughness = 1.7;
  wild.tint = {-0.2, 0.3, 1.2};
  const GlassMaterial n = GlassNormalise(wild), nn = GlassNormalise(GlassMaterial{{1.0, 1.0, 1.0}, 1.5, -1.0});
  d8test::Check(n.ior == 1.0 && n.roughness == 1.0 && n.tint.r == 0.0 && n.tint.g == 0.3 && n.tint.b == 1.2 && nn.roughness == 0.0 && GlassNormalise(def).ior == 1.5, "glass material: unusable settings are limited (index >= 1, roughness within 0..1, tint >= 0) and the defaults pass unchanged");
  d8test::Check(!Near(GlassNormalTransmittance(hi).r, 0.9230769230769231, 0.05), "glass material negative control: the index matters (0.8 at index 2, not 0.923)");
}

}  // namespace
