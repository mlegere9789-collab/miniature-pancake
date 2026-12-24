// SQ15 outscape: sun and sky tests for the Register rows D8-ENSCAPE-SKY-0016 (twilight), -0011 (sun brightness multiplier), -0018 (sky brightness
// multiplier), -0014 (sunlight turns warmer as the sun lowers) and D8-ENSCAPE-CLOUDS-0001 (coverage grows monotonically), -0003 (seed changes the
// pattern, not the coverage), -0008 (full cover: no direct sun, overcast sky). Functions under test: dino8/kernel/outscape_skylight.h.
// Oracles: numbers worked by hand (a separate script written from the formulas quoted in the comments, not from implementation output), the
// CIE standard overcast sky and its closed-form horizontal illuminance 7 pi / 9 Lz, the Rayleigh optical depth at 550 nm, the inverse fourth
// power law, and counting arguments for the cloud cells (a bijection of cell ranks gives exactly ceil(c N) covered cells).
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <set>
#include <string>
#include <vector>

#include "dino8/kernel/outscape_skylight.h"
#include "test_registry.h"

namespace {

namespace os = dino8::kernel::outscape;
constexpr double kPi = 3.14159265358979323846;

void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }
bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }
bool Rel(double a, double b, double tol) { return std::fabs(a - b) <= tol * std::max(std::fabs(a), std::fabs(b)); }
std::string S(double v) { char b[64]; std::snprintf(b, sizeof b, "%g", v); return b; }

struct SkyCaseDay { double e, lux; };

}  // namespace

// SKY-0016. Clauses: the sky brightness is 1 with the sun on or above the horizon; below it it falls steadily (every half degree to 17.5 degrees
// down) with the hand values (10^(-0.345 d) - 10^(-6.21)) / (1 - 10^(-6.21)): 0.451856 at 1 degree, 0.0922566 at 3, 0.00851077 at 6 (the civil
// twilight depth: about 1/118, in line with the commonly tabulated 3.4 lx against 400 lx), 7.18270e-5 at 12, 7.47989e-7 at 17; it is exactly 0
// at 18 degrees and beyond; the sky dome illuminance follows it (hand values 334.494 lx at the horizon, 30.8593 lx at 3 degrees down, 2.84680 lx at
// 6, 0.0240257 lx at 12, 0 at 18); the sun itself gives no light below the horizon; an unknown elevation counts as the horizon.
D8_EXTRA_TEST(Sq15OutscapeSkyBrightnessFallsThroughTwilightToDarkAtEighteenDegrees) {
  for (double e : {0.0, 0.5, 10.0, 45.0, 90.0}) Chk(os::TwilightSkyFactor(e) == 1.0, "the sky factor is 1 for a sun at " + S(e) + " degrees");
  struct Case { double e, f; };
  const Case cases[] = {{-1, 0.451855606}, {-3, 0.0922565830}, {-6, 0.00851076903}, {-9, 0.000784619523}, {-12, 7.18270453e-5}, {-15, 6.06684791e-6}, {-17, 7.47988596e-7}};
  for (const Case& c : cases) Chk(Rel(os::TwilightSkyFactor(c.e), c.f, 1e-6), "the sky factor at " + S(c.e) + " degrees is " + S(c.f));
  Chk(os::TwilightSkyFactor(-18.0) == 0.0 && os::TwilightSkyFactor(-18.5) == 0.0 && os::TwilightSkyFactor(-90.0) == 0.0, "fully dark at 18 degrees below the horizon and beyond");
  Chk(os::TwilightSkyFactor(-17.99) > 0.0, "still a trace of light just above the 18 degree depth");
  double prev = 2.0;
  for (double e = 0.0; e >= -17.5; e -= 0.5) {
    const double f = os::TwilightSkyFactor(e);
    Chk(f < prev || e == 0.0, "the sky factor falls at " + S(e) + " degrees");
    prev = f;
  }
  Chk(Near(os::TwilightSkyFactor(-1e-9), 1.0, 1e-8), "the fall starts continuously at the horizon");
  Chk(os::TwilightSkyFactor(std::nan("")) == 1.0, "an unknown elevation counts as the horizon");
  Chk(os::TwilightSkyFactor(-6.0) > 0.006 && os::TwilightSkyFactor(-6.0) < 0.011, "at the civil twilight depth the sky is a few thousandths as bright");
  Chk(os::kTwilightEndDepthDeg == 18.0, "the dark depth is 18 degrees");
  struct SkyCase { double e, lux; };
  const SkyCase sky[] = {{0, 334.494395}, {-3, 30.8593099}, {-6, 2.84680454}, {-12, 0.0240257440}};
  for (const SkyCase& c : sky) Chk(Rel(os::SkyDiffuseHorizontalLux(c.e), c.lux, 1e-6), "the sky dome illuminance at " + S(c.e) + " degrees is " + S(c.lux) + " lx");
  Chk(os::SkyDiffuseHorizontalLux(-18.0) == 0.0 && os::SkyDiffuseHorizontalLux(-30.0) == 0.0, "the sky dome is dark from 18 degrees down");
  for (double e : {-1.0, -6.0, -12.0}) Chk(os::SunNormalIlluminance(e) == 0.0, "the sun gives no light at " + S(e) + " degrees");
  const SkyCaseDay dayCases[] = {{90, 16836.98612}, {30, 14763.82866}, {5, 5827.090847}};
  for (const SkyCaseDay& c : dayCases) Chk(Rel(os::SkyDiffuseHorizontalLux(c.e), c.lux, 1e-8), "the sky dome illuminance at " + S(c.e) + " degrees is " + S(c.lux) + " lx");
  Chk(Rel(os::SkyDiffuseHorizontalLux(std::nan("")), 334.494395, 1e-6) && Rel(os::SkyDiffuseHorizontalLux(200.0), 16836.98612, 1e-8), "an unknown elevation counts as the horizon and one beyond the zenith as the zenith");
  Chk(os::SkyDiffuseHorizontalLux(-6.0) < os::SkyDiffuseHorizontalLux(-3.0) && os::SkyDiffuseHorizontalLux(-3.0) < os::SkyDiffuseHorizontalLux(0.0), "the sky dome illuminance falls through twilight");
}

// SKY-0011. Clauses: the direct sun illuminance is the sun multiplier times the unscaled value, linearly, whatever the sky multiplier is (sun multipliers 0, 0.25, 1, 2, 3.7 against sky
// multipliers 0.5 and 2.5 at 90, 30 and 5 degrees: hand values 100126.03, 75038.49 and 6737.35 lx at multiplier 1); the sky dome stays at its own multiplier times its value
// (16836.99, 14763.83 and 5827.09 lx) for every sun multiplier; a sun multiplier of 0 switches the sun off and leaves the sky; negative and unknown sun multipliers count as 0
// (unknown sky multipliers likewise); the sun does not move; below the horizon the sun stays dark for any multiplier while the twilight sky remains (30.8593 lx at 3 degrees down),
// from 18 degrees down the sky is dark too; an unknown elevation gives no sun and the horizon sky.
D8_EXTRA_TEST(Sq15OutscapeSunBrightnessMultiplierScalesTheDirectSunAndNotTheSky) {
  struct Case { double e, sun, sky; };
  const Case cases[] = {{90, 100126.0278, 16836.98612}, {30, 75038.49289, 14763.82866}, {5, 6737.349934, 5827.090847}};
  for (const Case& c : cases) {
    for (double k : {0.5, 2.5})
      for (double m : {0.0, 0.25, 1.0, 2.0, 3.7}) {
        os::SunSkySettings s;
        s.sunBrightness = m;
        s.skyBrightness = k;
        const os::SunSkyLight l = os::ComputeSunSkyLight(c.e, s);
        Chk(Rel(l.sunNormalLux, m * c.sun, 1e-9) || (m == 0.0 && l.sunNormalLux == 0.0), "sun at " + S(c.e) + " degrees with multiplier " + S(m) + " and sky multiplier " + S(k));
        Chk(Rel(l.skyHorizontalLux, k * c.sky, 1e-9), "the sky is untouched by the sun multiplier " + S(m) + " at " + S(c.e) + " degrees");
        Chk(l.sunElevationDeg == c.e, "the sun does not move");
      }
    os::SunSkySettings a, b;
    a.sunBrightness = 0.7; b.sunBrightness = 1.4;
    Chk(Rel(os::ComputeSunSkyLight(c.e, b).sunNormalLux, 2.0 * os::ComputeSunSkyLight(c.e, a).sunNormalLux, 1e-12), "doubling the multiplier doubles the sun at " + S(c.e) + " degrees");
  }
  os::SunSkySettings neg, nan;
  neg.sunBrightness = -2.0;
  nan.sunBrightness = std::nan("");
  Chk(os::ComputeSunSkyLight(60.0, neg).sunNormalLux == 0.0 && os::ComputeSunSkyLight(60.0, nan).sunNormalLux == 0.0, "negative and unknown multipliers count as 0");
  Chk(os::ComputeSunSkyLight(60.0, neg).skyHorizontalLux == os::ComputeSunSkyLight(60.0, os::SunSkySettings{}).skyHorizontalLux, "and still leave the sky alone");
  os::SunSkySettings skyNan;
  skyNan.skyBrightness = std::nan("");
  Chk(os::ComputeSunSkyLight(60.0, skyNan).skyHorizontalLux == 0.0 && os::ComputeSunSkyLight(60.0, skyNan).sunNormalLux == os::ComputeSunSkyLight(60.0, os::SunSkySettings{}).sunNormalLux, "an unknown sky multiplier counts as 0 and leaves the sun alone");
  os::SunSkySettings big;
  big.sunBrightness = 5.0;
  const os::SunSkyLight dusk = os::ComputeSunSkyLight(-3.0, big);
  Chk(dusk.sunNormalLux == 0.0 && Rel(dusk.skyHorizontalLux, 30.8593099, 1e-6), "below the horizon no multiplier brings the sun back and the twilight sky stays");
  const os::SunSkyLight night = os::ComputeSunSkyLight(-20.0, big);
  Chk(night.sunNormalLux == 0.0 && night.skyHorizontalLux == 0.0, "20 degrees down both are dark");
  const os::SunSkyLight unk = os::ComputeSunSkyLight(std::nan(""), big);
  Chk(unk.sunNormalLux == 0.0 && Rel(unk.skyHorizontalLux, 334.494395, 1e-6), "an unknown elevation gives no sun and the horizon sky");
  const os::SunSkyLight beyond = os::ComputeSunSkyLight(120.0, big);
  Chk(Rel(beyond.sunNormalLux, 5.0 * 100126.0278, 1e-9) && Rel(beyond.skyHorizontalLux, 16836.98612, 1e-9), "a sun beyond the zenith counts as at the zenith");
}

// SKY-0018. Clauses: the sky dome illuminance is the sky multiplier times the unscaled value, linearly, whatever the sun multiplier is (sky multipliers 0, 0.25, 1, 2, 3.7 against
// sun multipliers 0.5 and 2.5 at 90, 30 and 5 degrees; hand values as in the sun test); the direct sun stays at its own multiplier times its value for every sky multiplier; a sky
// multiplier of 0 darkens the dome; negative and unknown count as 0; the sun does not move; the multiplier also scales the twilight dome (30.8593 lx at 3 degrees down at multiplier
// 1, doubled at 2) and the dome is dark from 18 degrees down at any multiplier; an unknown elevation gives the horizon dome.
D8_EXTRA_TEST(Sq15OutscapeSkyBrightnessMultiplierScalesTheDomeAndDoesNotMoveTheSun) {
  struct Case { double e, sun, sky; };
  const Case cases[] = {{90, 100126.0278, 16836.98612}, {30, 75038.49289, 14763.82866}, {5, 6737.349934, 5827.090847}};
  for (const Case& c : cases) {
    for (double k : {0.5, 2.5})
      for (double m : {0.0, 0.25, 1.0, 2.0, 3.7}) {
        os::SunSkySettings s;
        s.skyBrightness = m;
        s.sunBrightness = k;
        const os::SunSkyLight l = os::ComputeSunSkyLight(c.e, s);
        Chk(Rel(l.skyHorizontalLux, m * c.sky, 1e-9) || (m == 0.0 && l.skyHorizontalLux == 0.0), "sky at " + S(c.e) + " degrees with multiplier " + S(m) + " and sun multiplier " + S(k));
        Chk(Rel(l.sunNormalLux, k * c.sun, 1e-9), "the sun is untouched by the sky multiplier " + S(m) + " at " + S(c.e) + " degrees");
        Chk(l.sunElevationDeg == c.e, "the sun stays where it is");
      }
    os::SunSkySettings a, b;
    a.skyBrightness = 0.7; b.skyBrightness = 1.4;
    Chk(Rel(os::ComputeSunSkyLight(c.e, b).skyHorizontalLux, 2.0 * os::ComputeSunSkyLight(c.e, a).skyHorizontalLux, 1e-12), "doubling the multiplier doubles the sky at " + S(c.e) + " degrees");
  }
  os::SunSkySettings neg, nan, tw;
  neg.skyBrightness = -1.0;
  nan.skyBrightness = std::nan("");
  tw.skyBrightness = 2.0;
  Chk(os::ComputeSunSkyLight(60.0, neg).skyHorizontalLux == 0.0 && os::ComputeSunSkyLight(60.0, nan).skyHorizontalLux == 0.0, "negative and unknown multipliers count as 0");
  Chk(Rel(os::ComputeSunSkyLight(-3.0, tw).skyHorizontalLux, 2.0 * 30.8593099, 1e-6), "the twilight dome is scaled too");
  Chk(os::ComputeSunSkyLight(60.0, neg).sunNormalLux == os::ComputeSunSkyLight(60.0, os::SunSkySettings{}).sunNormalLux, "a negative sky multiplier leaves the sun alone");
  os::SunSkySettings sunNan;
  sunNan.sunBrightness = std::nan("");
  Chk(os::ComputeSunSkyLight(60.0, sunNan).sunNormalLux == 0.0 && os::ComputeSunSkyLight(60.0, sunNan).skyHorizontalLux == os::ComputeSunSkyLight(60.0, os::SunSkySettings{}).skyHorizontalLux, "an unknown sun multiplier counts as 0 and leaves the sky alone");
  os::SunSkySettings big;
  big.skyBrightness = 7.0;
  Chk(os::ComputeSunSkyLight(-20.0, big).skyHorizontalLux == 0.0 && os::ComputeSunSkyLight(-18.0, big).skyHorizontalLux == 0.0, "the dome is dark from 18 degrees down at any multiplier");
  Chk(Rel(os::ComputeSunSkyLight(std::nan(""), tw).skyHorizontalLux, 2.0 * 334.494395, 1e-6), "an unknown elevation gives the horizon dome");
  const os::SunSkyLight beyond = os::ComputeSunSkyLight(120.0, tw);
  Chk(Rel(beyond.skyHorizontalLux, 2.0 * 16836.98612, 1e-9) && Rel(beyond.sunNormalLux, 100126.0278, 1e-9), "a sun beyond the zenith counts as at the zenith");
}

// SKY-0014. Clauses: the Rayleigh optical depth of the air is 0.0973 at 550 nm (within 1 %, the standard-atmosphere value) and follows the inverse
// fourth power of the wavelength (450 nm against 550 nm: 2.275, between 2.2 and 2.35 and within 2.5 % of (550 / 450)^4 = 2.2315); the sunlight
// colour, scaled to its largest channel (red), has the hand values green / blue 0.96711 / 0.87853 at 90 degrees, 0.93547 / 0.77233 at 30, 0.82957 /
// 0.48499 at 10, 0.70842 / 0.26315 at 5, 0.60250 / 0.14054 at 3, 0.41476 / 0.03310 at 1 degree (1e-4); it is near neutral with the sun at noon
// (every channel above 0.85 of red) and orange near the horizon (green between 0.3 and 0.7 and blue below 0.15 of red at 3 degrees); the blue
// and green shares fall steadily with every degree the sun lowers from 90 to 1; a sun at or below the horizon gets the colour of 0.1 degrees.
D8_EXTRA_TEST(Sq15OutscapeSunlightTurnsWarmerAsTheSunLowers) {
  Chk(Rel(os::RayleighOpticalDepth(0.55), 0.0973, 0.01), "the Rayleigh optical depth at 550 nm is 0.0973");
  const double ratio = os::RayleighOpticalDepth(0.45) / os::RayleighOpticalDepth(0.55);
  Chk(ratio > 2.2 && ratio < 2.35 && Rel(ratio, std::pow(0.55 / 0.45, 4.0), 0.025), "the optical depth follows the inverse fourth power of the wavelength");
  Chk(os::RayleighOpticalDepth(0.40) > os::RayleighOpticalDepth(0.50) && os::RayleighOpticalDepth(0.50) > os::RayleighOpticalDepth(0.70), "shorter wavelengths scatter more");
  struct Case { double e, g, b; };
  const Case cases[] = {{90, 0.967113702, 0.878529433}, {30, 0.935469453, 0.772327162}, {10, 0.829571121, 0.484987170}, {5, 0.708420958, 0.263146344}, {3, 0.602496024, 0.140536816}, {1, 0.414759018, 0.0330956666}};
  for (const Case& c : cases) {
    const os::Rgb3 col = os::SunLightColour(c.e);
    Chk(col.r == 1.0, "red is the largest channel at " + S(c.e) + " degrees");
    Chk(Near(col.g, c.g, 1e-4) && Near(col.b, c.b, 1e-4), "the sunlight colour at " + S(c.e) + " degrees");
  }
  const os::Rgb3 noon = os::SunLightColour(90.0), low = os::SunLightColour(3.0);
  Chk(noon.g > 0.85 && noon.b > 0.85, "the noon sun is near neutral");
  Chk(low.g > 0.3 && low.g < 0.7 && low.b < 0.15, "the sun at 3 degrees is orange");
  double pg = 2.0, pb = 2.0;
  for (double e = 90.0; e >= 1.0; e -= 1.0) {
    const os::Rgb3 c = os::SunLightColour(e);
    Chk(c.g < pg && c.b < pb, "the sunlight is warmer at " + S(e) + " degrees");
    pg = c.g; pb = c.b;
  }
  const os::Rgb3 h0 = os::SunLightColour(0.0), hb = os::SunLightColour(-10.0), h1 = os::SunLightColour(0.1), hn = os::SunLightColour(std::nan(""));
  Chk(h0.g == h1.g && h0.b == h1.b && hb.g == h1.g && hn.b == h1.b, "a sun on or below the horizon gets the colour at 0.1 degrees");
  Chk(Near(h1.g, 0.295298, 1e-4) && Near(h1.b, 0.00887938, 1e-5), "the colour at 0.1 degrees");
}

// CLOUDS-0008. Clauses: the direct sun factor is 1 - c (clear 1, quarter 0.75, half 0.5, full cover exactly 0), limited to 0..1, unknown counts as
// clear; at full cover the sky luminance is Lz (1 + 2 cos zeta) / 3 (hand values: zenith Lz, 60 degrees 2/3 Lz, 90 degrees 1/3 Lz, 45 degrees
// 0.804738 Lz), so the horizon is a third of the zenith, and the illuminance it gives on a horizontal plane is 7 pi / 9 Lz = 2.44346 Lz (midpoint
// integral, 1e-6); clear sky (cover 0) is even; half cover is the mean of the two; the direct sun illuminance times the full-cover factor is 0 at
// any sun height while at cover 0 it is the clear value.
D8_EXTRA_TEST(Sq15OutscapeFullCloudCoverRemovesTheSunAndLeavesTheStandardOvercastSky) {
  Chk(os::CloudCoverSunFactor(0.0) == 1.0 && os::CloudCoverSunFactor(0.25) == 0.75 && os::CloudCoverSunFactor(0.5) == 0.5 && os::CloudCoverSunFactor(1.0) == 0.0, "the sun factor is 1 - cover");
  Chk(os::CloudCoverSunFactor(2.0) == 0.0 && os::CloudCoverSunFactor(-1.0) == 1.0 && os::CloudCoverSunFactor(std::nan("")) == 1.0, "cover beyond 0..1 is limited and unknown counts as clear");
  for (double h : {5.0, 30.0, 60.0, 90.0}) {
    Chk(os::SunNormalIlluminance(h) * os::CloudCoverSunFactor(1.0) == 0.0, "no direct sun at full cover, sun at " + S(h) + " degrees");
    Chk(os::SunNormalIlluminance(h) * os::CloudCoverSunFactor(0.0) == os::SunNormalIlluminance(h), "clear sky keeps the sun at " + S(h) + " degrees");
  }
  const double Lz = 1500.0;
  Chk(Near(os::CloudSkyLuminance(Lz, 0.0, 1.0), Lz, 1e-9), "overcast zenith luminance is Lz");
  Chk(Near(os::CloudSkyLuminance(Lz, kPi / 3.0, 1.0), Lz * 2.0 / 3.0, 1e-9), "overcast at 60 degrees is 2/3 of the zenith");
  Chk(Near(os::CloudSkyLuminance(Lz, kPi / 2.0, 1.0), Lz / 3.0, 1e-9), "overcast horizon is a third of the zenith");
  Chk(Near(os::CloudSkyLuminance(Lz, kPi / 4.0, 1.0), Lz * 0.80473785412, 1e-6), "overcast at 45 degrees is 0.804738 of the zenith");
  for (double z : {0.0, 0.5, 1.0, 1.5}) {
    Chk(Near(os::CloudSkyLuminance(Lz, z, 0.0), Lz, 1e-12), "clear sky is even at zenith angle " + S(z));
    Chk(Near(os::CloudSkyLuminance(Lz, z, 0.5), 0.5 * (Lz + Lz * (1.0 + 2.0 * std::cos(z)) / 3.0), 1e-9), "half cover is the mean at zenith angle " + S(z));
  }
  double e = 0.0;
  const int steps = 20000;
  for (int i = 0; i < steps; ++i) {
    const double z = (i + 0.5) * (kPi / 2.0) / steps;
    e += os::CloudSkyLuminance(1.0, z, 1.0) * std::cos(z) * std::sin(z);
  }
  e *= 2.0 * kPi * (kPi / 2.0) / steps;
  Chk(Near(e, 7.0 * kPi / 9.0, 1e-6), "the overcast sky gives 7 pi / 9 Lz on a horizontal plane");
  double ec = 0.0;
  for (int i = 0; i < steps; ++i) {
    const double z = (i + 0.5) * (kPi / 2.0) / steps;
    ec += os::CloudSkyLuminance(1.0, z, 0.0) * std::cos(z) * std::sin(z);
  }
  ec *= 2.0 * kPi * (kPi / 2.0) / steps;
  Chk(Near(ec, kPi, 1e-6), "an even clear sky gives pi Lz");
  Chk(Near(os::CloudSkyLuminance(Lz, kPi / 2.0, 7.0), Lz / 3.0, 1e-9) && Near(os::CloudSkyLuminance(Lz, kPi / 2.0, -3.0), Lz, 1e-9), "cover beyond 0..1 is limited in the sky too");
  Chk(Near(os::CloudSkyLuminance(Lz, kPi / 2.0, std::nan("")), Lz, 1e-9), "an unknown cover counts as clear in the sky too");
}

namespace {
// The covered cells of a 2^m x 2^m sky at one cover and seed as a bit list.
std::vector<char> Mask(uint32_t seed, int m, double cover) {
  const int n = 1 << m;
  std::vector<char> v(static_cast<size_t>(n) * n);
  for (int j = 0; j < n; ++j)
    for (int i = 0; i < n; ++i) v[static_cast<size_t>(j) * n + i] = os::CloudCellCovered(seed, i, j, m, cover) ? 1 : 0;
  return v;
}
size_t Count(const std::vector<char>& v) { return static_cast<size_t>(std::count(v.begin(), v.end(), 1)); }
// The rank of a cell written out from the documented steps: n = 2^m, x = j n + i, s = seed * 0x9E3779B97F4A7C15, and three rounds r = 0, 1, 2 of
// x = (x + (s >> (8 r + 3))) mod N, x = x * ((0x2545F491 xor ((s >> (11 + 7 r)) * 2)) or 1) mod N, x = x xor (x >> (m + 1)), with N = 4^m and m limited to 1..12.
uint32_t RefRank(uint32_t seed, int i, int j, int m0) {
  const int m = m0 < 1 ? 1 : (m0 > 12 ? 12 : m0);
  const uint64_t n = 1ULL << m, N = 1ULL << (2 * m);
  uint64_t x = (uint64_t(j) & (n - 1)) * n + (uint64_t(i) & (n - 1));
  const uint64_t s = uint64_t(seed) * 0x9E3779B97F4A7C15ULL;
  for (int r = 0; r < 3; ++r) {
    x = (x + (s >> (8 * r + 3))) % N;
    const uint64_t mulr = (0x2545F491ULL ^ ((s >> (11 + 7 * r)) * 2ULL)) | 1ULL;
    x = (x * mulr) % N;
    x ^= x >> (m + 1);
  }
  return static_cast<uint32_t>(x);
}
}  // namespace

// CLOUDS-0001. Clauses (16 x 16 cells, N = 256): the ranks of the cells are a permutation of 0..255 for every seed tried; the covered cells number
// exactly ceil(c N): 0 at cover 0, 26 at 0.1, 64 at 0.25, 128 at 0.5, 231 at 0.9, 256 at cover 1 (hand counts); cover 0 is a clear sky and cover 1 is
// full overcast (every cell); the covered set only grows with the cover (each of 21 steps from 0 to 1 contains the previous set, and the count
// never falls); cover beyond 0..1 is limited and unknown counts as clear; the same holds on other grid sizes (4 x 4: 8 cells at 0.5; 64 x 64: 2048).
D8_EXTRA_TEST(Sq15OutscapeCloudCoverageGrowsMonotonicallyFromClearToOvercast) {
  for (uint32_t seed : {0u, 1u, 2u, 77u, 123456u}) {
    std::set<uint32_t> ranks;
    for (int j = 0; j < 16; ++j)
      for (int i = 0; i < 16; ++i) ranks.insert(os::CloudCellRank(seed, i, j, 4));
    Chk(ranks.size() == 256 && *ranks.begin() == 0u && *ranks.rbegin() == 255u, "the cell ranks are a permutation of 0..255 for seed " + S(seed));
    struct Case { double c; size_t n; };
    const Case cases[] = {{0.0, 0}, {0.1, 26}, {0.25, 64}, {0.5, 128}, {0.9, 231}, {1.0, 256}};
    for (const Case& k : cases) Chk(Count(Mask(seed, 4, k.c)) == k.n, "cover " + S(k.c) + " covers " + S(static_cast<double>(k.n)) + " cells, seed " + S(seed));
    std::vector<char> prev = Mask(seed, 4, 0.0);
    size_t prevCount = 0;
    for (int s = 1; s <= 20; ++s) {
      const std::vector<char> now = Mask(seed, 4, s / 20.0);
      bool superset = true;
      for (size_t t = 0; t < now.size(); ++t) superset = superset && (!prev[t] || now[t]);
      Chk(superset, "the cells covered at cover " + S((s - 1) / 20.0) + " stay covered at " + S(s / 20.0));
      Chk(Count(now) >= prevCount, "the covered amount does not fall");
      prev = now;
      prevCount = Count(now);
    }
  }
  Chk(Count(Mask(5u, 4, 7.0)) == 256 && Count(Mask(5u, 4, -2.0)) == 0 && Count(Mask(5u, 4, std::nan(""))) == 0, "cover beyond 0..1 is limited and unknown counts as clear");
  Chk(Count(Mask(9u, 2, 0.5)) == 8 && Count(Mask(9u, 6, 0.5)) == 2048, "the count is ceil(c N) on other grid sizes");
  Chk(Count(Mask(3u, 7, 0.5)) == 8192, "and on a 128 x 128 sky");
  for (int m : {1, 0, -3})  // the smallest grid is 2 x 2: a smaller exponent is limited to 1, so the four cells are covered 1, 2 and 3 at cover 0.25, 0.5 and 0.75 (ceil(c N) with N = 4)
    for (uint32_t seed : {5u, 6u}) {
      int c25 = 0, c50 = 0, c75 = 0, c100 = 0, c0 = 0;
      for (int j = 0; j < 2; ++j)
        for (int i = 0; i < 2; ++i) {
          c25 += os::CloudCellCovered(seed, i, j, m, 0.25) ? 1 : 0;
          c50 += os::CloudCellCovered(seed, i, j, m, 0.5) ? 1 : 0;
          c75 += os::CloudCellCovered(seed, i, j, m, 0.75) ? 1 : 0;
          c100 += os::CloudCellCovered(seed, i, j, m, 1.0) ? 1 : 0;
          c0 += os::CloudCellCovered(seed, i, j, m, 0.0) ? 1 : 0;
        }
      Chk(c0 == 0 && c25 == 1 && c50 == 2 && c75 == 3 && c100 == 4, "a 2 x 2 sky (exponent " + S(m) + ", seed " + S(seed) + ") is covered by 0, 1, 2, 3 and 4 cells at cover 0, 0.25, 0.5, 0.75 and 1");
    }
  for (uint32_t seed : {0u, 1u, 77u, 123456u}) {
    bool same = true;
    for (int j = 0; j < 16; ++j)
      for (int i = 0; i < 16; ++i) same = same && os::CloudCellRank(seed, i, j, 4) == RefRank(seed, i, j, 4);
    Chk(same, "the cell ranks follow the documented steps for seed " + S(seed));
  }
  bool limits = true;
  for (int m : {-3, 0, 1, 2}) limits = limits && os::CloudCellRank(5u, 1, 1, m) == RefRank(5u, 1, 1, m);
  for (int m : {12, 13, 20}) limits = limits && os::CloudCellRank(5u, 1000, 3000, m) == RefRank(5u, 1000, 3000, m);
  Chk(limits, "the grid size is limited to 1..12");
  Chk(os::CloudCellRank(5u, 3, 2, 1) == os::CloudCellRank(5u, 1, 0, 1) && os::CloudCellRank(5u, 4, 4, 2) == os::CloudCellRank(5u, 0, 0, 2), "cell indices wrap around the grid");
}

// CLOUDS-0003. Clauses: for seeds 1, 2, 3 and 4 the covered count is the same exactly (128 of 256 at cover 0.5, 26 at 0.1, 231 at 0.9), so the seed
// does not change the coverage; the pattern does change: two different seeds disagree on more than a quarter of the cells at cover 0.5 (two
// independent half covered skies disagree on half of them); the same seed gives the identical pattern every time; every pair of the four seeds
// differs.
D8_EXTRA_TEST(Sq15OutscapeCloudSeedChangesThePatternAndNotTheCoverage) {
  const uint32_t seeds[] = {1u, 2u, 3u, 4u};
  std::vector<std::vector<char>> masks;
  for (uint32_t s : seeds) {
    masks.push_back(Mask(s, 4, 0.5));
    Chk(Count(masks.back()) == 128, "seed " + S(s) + " covers exactly half the cells at cover 0.5");
    Chk(Count(Mask(s, 4, 0.1)) == 26 && Count(Mask(s, 4, 0.9)) == 231, "seed " + S(s) + " keeps the counts at 0.1 and 0.9");
    Chk(Mask(s, 4, 0.5) == masks.back(), "the same seed gives the identical pattern");
    Chk(Count(Mask(s, 4, std::nan(""))) == 0, "an unknown cover counts as clear for seed " + S(s));
  }
  for (size_t a = 0; a < masks.size(); ++a)
    for (size_t b = a + 1; b < masks.size(); ++b) {
      size_t diff = 0;
      for (size_t t = 0; t < masks[a].size(); ++t) diff += masks[a][t] != masks[b][t] ? 1 : 0;
      Chk(diff > 64, "seeds " + S(seeds[a]) + " and " + S(seeds[b]) + " arrange the clouds differently (" + S(static_cast<double>(diff)) + " cells differ)");
    }
}
