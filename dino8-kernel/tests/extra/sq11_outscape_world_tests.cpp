// SQ11 outscape: scene sound, water and texture filtering tests for the Register rows D8-ENSCAPE-SOUND-0002 (distance law), D8-ENSCAPE-SOUND-0003
// (equal-power panning), D8-ENSCAPE-WATER-0004 (absorption with depth), D8-ENSCAPE-WATER-0005 (Fresnel weight of the surface), D8-ENSCAPE-WATER-0006
// (apparent depth) and D8-ENSCAPE-QUALITY-0020 (texture level from the pixel footprint). Functions under test in dino8/kernel/outscape_world.h:
// DistanceGain, EqualPowerPan, SourceStereoGains, WaterTransmittance, WaterSurfaceMix, ApparentDepth, MipLevelCount, MipLevel. Oracles: the inverse
// distance law in decibels, constant power and the known values cos(pi/8) and sin(pi/8), Beer-Lambert written with exp and ln, the Fresnel equations
// written out from the s and p amplitude coefficients, Snell's law applied to real rays, and the OpenGL specification's footprint rule.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

#include "dino8/kernel/outscape_world.h"
#include "test_registry.h"

namespace {

namespace os = dino8::kernel::outscape;
constexpr double kPi = 3.14159265358979323846;

void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }
bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }
bool Rel(double a, double b, double tol) { return std::fabs(a - b) <= tol * std::max(std::fabs(a), std::fabs(b)); }

}  // namespace

// SOUND-0002. Clauses: gain 1 at distance 0, below, and exactly at the reference distance; ref / d beyond (4 m is half of 2 m for a reference of 1 m,
// i.e. 0.25 and 0.5); 6.0206 dB less per doubling at any distance beyond; the reference distance scales the knee (gain(10) with reference 5 is 0.5);
// continuous at the reference distance; never above 1 and never rising with distance; a non-positive reference distance, a negative or unknown
// distance are refused with -1.
D8_EXTRA_TEST(Sq11OutscapeSoundLoudnessFollowsTheInverseDistanceLaw) {
  Chk(os::DistanceGain(0.0, 1.0) == 1.0, "sound: gain 1 at the source");
  Chk(os::DistanceGain(0.5, 1.0) == 1.0, "sound: gain 1 inside the reference distance");
  Chk(os::DistanceGain(1.0, 1.0) == 1.0, "sound: gain 1 exactly at the reference distance");
  Chk(Near(os::DistanceGain(2.0, 1.0), 0.5, 1e-12) && Near(os::DistanceGain(4.0, 1.0), 0.25, 1e-12), "sound: 0.5 at 2 m and 0.25 at 4 m for a 1 m reference");
  Chk(Near(os::DistanceGain(4.0, 1.0) * 2.0, os::DistanceGain(2.0, 1.0), 1e-12), "sound: the gain at 4 m is half that at 2 m");
  Chk(Near(os::DistanceGain(10.0, 5.0), 0.5, 1e-12) && os::DistanceGain(4.0, 5.0) == 1.0, "sound: a 5 m reference keeps full loudness to 5 m and gives 0.5 at 10 m");
  for (double d : {1.5, 3.0, 17.0, 250.0}) {
    const double db = 20.0 * std::log10(os::DistanceGain(2.0 * d, 1.0) / os::DistanceGain(d, 1.0));
    Chk(Near(db, -6.0206, 1e-3), "sound: 6.02 dB less per doubling at " + std::to_string(d) + " m");
  }
  Chk(Near(os::DistanceGain(1.0 + 1e-9, 1.0), 1.0, 1e-8), "sound: continuous at the reference distance");
  double prev = 2.0;
  for (double d = 0.0; d <= 40.0; d += 0.5) {
    const double g = os::DistanceGain(d, 3.0);
    Chk(g <= 1.0 && g <= prev && g > 0.0, "sound: never above 1 and never rising, at " + std::to_string(d) + " m");
    prev = g;
  }
  Chk(os::DistanceGain(3.0, 0.0) == -1.0 && os::DistanceGain(3.0, -1.0) == -1.0, "sound: a non-positive reference distance is refused");
  Chk(os::DistanceGain(-1.0, 1.0) == -1.0 && os::DistanceGain(std::nan(""), 1.0) == -1.0, "sound: a negative or unknown distance is refused");
  Chk(os::DistanceGain(2.0, std::nan("")) == -1.0, "sound: an unknown reference distance is refused");
  Chk(!Near(os::DistanceGain(4.0, 1.0), 0.5, 1e-3), "sound: negative control, a 1 / sqrt(d) law would give 0.5 at 4 m");
}

// SOUND-0003. Clauses: pan -1 gives left 1 and right 0, pan +1 the mirror, centre gives 1 / sqrt(2) in each; left^2 + right^2 = 1 for every pan
// (equal power) and the gains at -p and +p swap; pan -0.5 gives cos(pi/8) = 0.9238795 and sin(pi/8) = 0.3826834; pans beyond +-1 are limited; the
// left channel is louder for a source on the listener's left and the right for the right, whatever way the listener faces (north, east, south,
// west, a diagonal, a non-unit forward vector); a source ahead, behind, above or at the listener pans to the centre; a zero forward direction
// pans to the centre; the loudness follows the distance law on top (sum of squares is the squared distance gain).
D8_EXTRA_TEST(Sq11OutscapeSoundPansLeftAndRightWithEqualPower) {
  const os::StereoGain hl = os::EqualPowerPan(-1.0), hr = os::EqualPowerPan(1.0), c = os::EqualPowerPan(0.0);
  Chk(Near(hl.left, 1.0, 1e-12) && Near(hl.right, 0.0, 1e-12), "pan: hard left has left 1 and right 0");
  Chk(Near(hr.left, 0.0, 1e-12) && Near(hr.right, 1.0, 1e-12), "pan: hard right has left 0 and right 1");
  Chk(Near(c.left, std::sqrt(0.5), 1e-12) && Near(c.right, std::sqrt(0.5), 1e-12), "pan: the centre is 1 / sqrt(2) in each channel");
  for (double p = -1.0; p <= 1.0; p += 0.125) {
    const os::StereoGain g = os::EqualPowerPan(p), m = os::EqualPowerPan(-p);
    Chk(Near(g.left * g.left + g.right * g.right, 1.0, 1e-12), "pan: equal power at pan " + std::to_string(p));
    Chk(Near(g.left, m.right, 1e-12) && Near(g.right, m.left, 1e-12), "pan: mirror symmetry at pan " + std::to_string(p));
  }
  const os::StereoGain q = os::EqualPowerPan(-0.5);
  Chk(Near(q.left, 0.9238795325, 1e-9) && Near(q.right, 0.3826834324, 1e-9), "pan: pan -0.5 is cos(pi/8), sin(pi/8)");
  Chk(Near(os::EqualPowerPan(-3.0).left, 1.0, 1e-12) && Near(os::EqualPowerPan(7.0).right, 1.0, 1e-12), "pan: values beyond +-1 are limited");
  double prevLeft = 2.0;
  for (double p = -1.0; p <= 1.0; p += 0.1) {
    const double l = os::EqualPowerPan(p).left;
    Chk(l < prevLeft, "pan: the left gain falls as the source moves right, at pan " + std::to_string(p));
    prevLeft = l;
  }
  // geometry: listener at the origin, facing north (0,1): left is -x, right is +x
  os::StereoGain g = os::SourceStereoGains(0, 0, 0, 0, 1, -5, 0, 0, 1.0);
  Chk(Near(g.left, 0.2, 1e-12) && Near(g.right, 0.0, 1e-12), "sound: a source 5 m to the left of a north-facing listener is all left at 0.2");
  g = os::SourceStereoGains(0, 0, 0, 0, 1, -1, 0, 0, 1.0);
  Chk(Near(g.left, 1.0, 1e-12) && Near(g.right, 0.0, 1e-12), "sound: a source 1 m to the left (at the reference distance) has left gain 1 and right gain 0");
  g = os::SourceStereoGains(0, 0, 0, 0, 1, 5, 0, 0, 1.0);
  Chk(Near(g.left, 0.0, 1e-12) && Near(g.right, 0.2, 1e-12), "sound: a source 5 m to the right is all right at 0.2");
  g = os::SourceStereoGains(0, 0, 0, 0, 1, 0, 5, 0, 1.0);
  Chk(Near(g.left, 0.2 * std::sqrt(0.5), 1e-12) && Near(g.right, 0.2 * std::sqrt(0.5), 1e-12), "sound: a source straight ahead is centred");
  g = os::SourceStereoGains(0, 0, 0, 0, 1, 0, -5, 0, 1.0);
  Chk(Near(g.left, g.right, 1e-12) && g.left > 0.0, "sound: a source straight behind is centred too");
  g = os::SourceStereoGains(0, 0, 0, 0, 1, 0, 0, 5, 1.0);
  Chk(Near(g.left, g.right, 1e-12) && Near(g.left, 0.2 * std::sqrt(0.5), 1e-12), "sound: a source straight above is centred");
  g = os::SourceStereoGains(1, 2, 3, 0, 1, 1, 2, 3, 1.0);
  Chk(Near(g.left, std::sqrt(0.5), 1e-12) && Near(g.right, std::sqrt(0.5), 1e-12), "sound: a source at the listener is centred at full loudness");
  // the listener turns: the world direction of the source is fixed, left/right follow the facing
  struct Face { double fx, fy, sx, sy; bool leftExpected; };
  const Face faces[] = {{0, 1, -3, 0, true},  {0, 1, 3, 0, false}, {1, 0, 0, 3, true},   {1, 0, 0, -3, false}, {0, -1, 3, 0, true},
                        {0, -1, -3, 0, false}, {-1, 0, 0, -3, true}, {-1, 0, 0, 3, false}, {1, 1, -3, 3, true},  {1, 1, 3, -3, false},
                        {0, 4, -3, 0, true},   {0, 0.25, 3, 0, false}};
  int idx = 0;
  for (const Face& f : faces) {
    const os::StereoGain s = os::SourceStereoGains(0, 0, 0, f.fx, f.fy, f.sx, f.sy, 0, 1.0);
    Chk(f.leftExpected ? s.left > s.right + 0.1 : s.right > s.left + 0.1, "sound: left/right follows the facing direction, case " + std::to_string(idx++));
  }
  g = os::SourceStereoGains(0, 0, 0, 0, 1, -5, 0, 0, 0.0);
  Chk(Near(g.left, -1.0, 1e-12) && Near(g.right, 0.0, 1e-12), "sound: a reference distance that is not positive passes the refusal gain -1 through, left source in the left channel");
  g = os::SourceStereoGains(0, 0, 0, 0, 0, -5, 0, 0, 1.0);
  Chk(Near(g.left, g.right, 1e-12), "sound: a zero forward direction pans to the centre");
  // sum of squares = squared distance gain; 45 degrees to the left at 4 m: pan -sin(45)
  g = os::SourceStereoGains(0, 0, 0, 0, 1, -std::sqrt(8.0), std::sqrt(8.0), 0, 1.0);
  Chk(Near(g.left * g.left + g.right * g.right, 0.25 * 0.25, 1e-12), "sound: the power is the squared distance gain 0.25^2 at 4 m");
  const os::StereoGain ref = os::EqualPowerPan(-std::sqrt(0.5));
  Chk(Near(g.left, 0.25 * ref.left, 1e-12) && Near(g.right, 0.25 * ref.right, 1e-12), "sound: 45 degrees to the left pans by -sin(45 degrees)");
  Chk(!Near(os::SourceStereoGains(0, 0, 0, 0, 1, -5, 0, 0, 1.0).right, 0.2, 1e-3), "sound: negative control, the left source is not in the right channel");
}

// WATER-0004. Clauses: the fraction that passes depth d is c^d per channel, equal to exp(-sigma d) with sigma = -ln c (written with exp and
// ln here); depth 0 passes everything, 1 m passes c, and 2 m is the square of 1 m; paths add (T(a+b) = T(a) T(b)); water of colour (0.6, 0.8, 0.95)
// at 10 m gives 0.006047, 0.107374, 0.598737, darker with depth in every channel and bluer with depth (the blue to red ratio grows); a channel
// that absorbs completely passes nothing beyond zero depth; channels above 1 or below 0 are limited to 0..1 (water never amplifies); a negative path
// counts as zero.
D8_EXTRA_TEST(Sq11OutscapeWaterDarkensAndTintsWithDepthByTheExponentialLaw) {
  const os::Rgb3 col{0.6, 0.8, 0.95};
  const os::Rgb3 t0 = os::WaterTransmittance(col, 0.0), t1 = os::WaterTransmittance(col, 1.0), t2 = os::WaterTransmittance(col, 2.0);
  Chk(t0.r == 1.0 && t0.g == 1.0 && t0.b == 1.0, "water: depth 0 passes everything");
  Chk(Near(t1.r, 0.6, 1e-12) && Near(t1.g, 0.8, 1e-12) && Near(t1.b, 0.95, 1e-12), "water: 1 m passes the absorption colour");
  Chk(Near(t2.r, t1.r * t1.r, 1e-12) && Near(t2.g, t1.g * t1.g, 1e-12) && Near(t2.b, t1.b * t1.b, 1e-12), "water: transmittance at 2 m is the square of that at 1 m");
  const double sig[3] = {-std::log(0.6), -std::log(0.8), -std::log(0.95)};
  for (double d : {0.25, 1.7, 5.0, 10.0, 30.0}) {
    const os::Rgb3 t = os::WaterTransmittance(col, d);
    Chk(Near(t.r, std::exp(-sig[0] * d), 1e-12) && Near(t.g, std::exp(-sig[1] * d), 1e-12) && Near(t.b, std::exp(-sig[2] * d), 1e-12), "water: exp(-sigma d) at " + std::to_string(d) + " m");
    const os::Rgb3 a = os::WaterTransmittance(col, d), b = os::WaterTransmittance(col, 3.0), ab = os::WaterTransmittance(col, d + 3.0);
    Chk(Near(ab.r, a.r * b.r, 1e-12) && Near(ab.g, a.g * b.g, 1e-12) && Near(ab.b, a.b * b.b, 1e-12), "water: paths add, transmittances multiply, at " + std::to_string(d) + " m");
  }
  const os::Rgb3 t10 = os::WaterTransmittance(col, 10.0);
  Chk(Near(t10.r, 0.0060466, 1e-6) && Near(t10.g, 0.1073742, 1e-6) && Near(t10.b, 0.5987369, 1e-6), "water: 10 m of (0.6, 0.8, 0.95) passes 0.006047, 0.107374, 0.598737");
  double prevR = 2, prevG = 2, prevB = 2, prevRatio = 0.0;
  for (double d = 0.0; d <= 12.0; d += 1.0) {
    const os::Rgb3 t = os::WaterTransmittance(col, d);
    Chk(t.r < prevR && t.g < prevG && t.b < prevB, "water: darker in every channel with depth " + std::to_string(d));
    Chk(t.b / t.r > prevRatio - 1e-12, "water: bluer with depth " + std::to_string(d));
    prevR = t.r; prevG = t.g; prevB = t.b; prevRatio = t.b / t.r;
  }
  Chk(t10.b / t10.r > 90.0 && t1.b / t1.r < 1.6, "water: the blue to red ratio grows from 1.58 at 1 m to 99 at 10 m");
  const os::Rgb3 red{0.0, 0.5, 1.0};
  Chk(os::WaterTransmittance(red, 0.001).r == 0.0 && os::WaterTransmittance(red, 3.0).r == 0.0, "water: a completely absorbed channel passes nothing beyond zero depth");
  Chk(os::WaterTransmittance(red, 3.0).b == 1.0 && Near(os::WaterTransmittance(red, 3.0).g, 0.125, 1e-12), "water: a clear channel stays 1 and 0.5 at 3 m is 0.125");
  const os::Rgb3 amp{1.5, -0.2, 1.0};
  const os::Rgb3 ta = os::WaterTransmittance(amp, 4.0);
  Chk(ta.r == 1.0 && ta.g == 0.0 && ta.b == 1.0, "water: colour channels are limited to 0..1, never amplifying");
  const os::Rgb3 tn = os::WaterTransmittance(col, -3.0);
  Chk(tn.r == 1.0 && tn.g == 1.0 && tn.b == 1.0, "water: a negative path counts as zero");
  Chk(!Near(t2.r, 2.0 * t1.r - 1.0, 1e-3), "water: negative control, absorption is not linear in depth");
}

// WATER-0005. Clauses: the surface reflects the Fresnel fraction F(angle) of the sky and transmits 1 - F of what is below, with F from the s and p
// Fresnel equations for air to water (n = 1.333): 2.04 % at normal incidence ((n-1)/(n+1))^2, 0.0215... checked against the amplitude coefficients at
// 30, 53.1 (Brewster: the p reflectance vanishes so F is half the s reflectance), 70 and 85 degrees; F rises steadily with the angle from the
// normal to 1 at grazing; the mixed colour is F * sky + (1 - F) * below channel by channel and a white sky over a white bed stays white
// (energy conservation); at normal incidence it is nearly all below, near grazing nearly all sky.
D8_EXTRA_TEST(Sq11OutscapeWaterSurfaceReflectsWithFresnelWeight) {
  const double n = 1.333;
  for (double deg : {0.0, 30.0, 53.13, 70.0, 85.0, 89.9}) {
    const double ci = std::cos(deg * kPi / 180.0), si = std::sin(deg * kPi / 180.0);
    const double st = si / n, ct = std::sqrt(1.0 - st * st);
    const double rs = (ci - n * ct) / (ci + n * ct);   // s polarisation amplitude coefficient, air to water
    const double rp = (n * ci - ct) / (n * ci + ct);   // p polarisation
    const double ref = 0.5 * (rs * rs + rp * rp);
    const os::Rgb3 sky{1.0, 0.0, 0.0}, below{0.0, 1.0, 0.0};
    const os::Rgb3 m = os::WaterSurfaceMix(sky, below, ci, n);
    Chk(Near(m.r, ref, 1e-9) && Near(m.g, 1.0 - ref, 1e-9) && Near(m.b, 0.0, 1e-12), "water: the sky weight at " + std::to_string(deg) + " degrees is the Fresnel reflectance");
  }
  const os::Rgb3 nrm = os::WaterSurfaceMix({1, 0, 0}, {0, 1, 0}, 1.0, n);
  Chk(Near(nrm.r, std::pow(0.333 / 2.333, 2.0), 1e-9), "water: 2.04 percent reflected at normal incidence");
  const double ctB = std::sqrt(1.0 - std::pow(std::sin(53.13 * kPi / 180.0) / n, 2.0));
  const double rpB = (n * std::cos(53.13 * kPi / 180.0) - ctB) / (n * std::cos(53.13 * kPi / 180.0) + ctB);
  Chk(Near(rpB, 0.0, 2e-4), "water: Brewster's angle atan(1.333) = 53.13 degrees has no p reflection");
  double prev = -1.0;
  for (double deg = 0.0; deg <= 89.0; deg += 1.0) {
    const double f = os::WaterSurfaceMix({1, 1, 1}, {0, 0, 0}, std::cos(deg * kPi / 180.0), n).r;
    Chk(f > prev, "water: more reflection with every degree toward grazing, at " + std::to_string(deg));
    prev = f;
  }
  {
    // a view cosine beyond 0..1 counts as the nearest end: straight down above 1, grazing below 0
    const os::Rgb3 over = os::WaterSurfaceMix({1, 0, 0}, {0, 1, 0}, 1.7, n), under = os::WaterSurfaceMix({1, 0, 0}, {0, 1, 0}, -0.3, n);
    Chk(Near(over.r, nrm.r, 1e-12) && Near(under.r, 1.0, 1e-12) && Near(under.g, 0.0, 1e-12), "water: a view cosine above 1 is straight down and below 0 is grazing");
  }
  Chk(os::WaterSurfaceMix({1, 1, 1}, {0, 0, 0}, std::cos(89.9 * kPi / 180.0), n).r > 0.9, "water: nearly all sky at grazing");
  Chk(nrm.g > 0.97, "water: nearly all the view below at normal incidence");
  const os::Rgb3 w = os::WaterSurfaceMix({0.7, 0.7, 0.7}, {0.7, 0.7, 0.7}, 0.3, n);
  Chk(Near(w.r, 0.7, 1e-12) && Near(w.g, 0.7, 1e-12) && Near(w.b, 0.7, 1e-12), "water: the weights sum to 1, equal colours stay unchanged");
  Chk(!Near(nrm.r, 0.5, 0.1), "water: negative control, not an even mix at normal incidence");
}

// WATER-0006. Clauses: a bed at depth d looks d / n deep from above (1.333 m of water looks 1 m deep; 2 m of water looks 1.5038 m); an index of 1
// leaves it unchanged; it agrees with Snell's law applied to a ray leaving the bed at a small angle (apparent depth = lateral offset / tan of the
// angle in air, 1e-4 rad); a viewer in glass of index 1.5 sees d * 1.5 / 1.333; a zero depth stays zero; a negative depth, a non-positive water or
// viewer index are refused with -1.
D8_EXTRA_TEST(Sq11OutscapeWaterBedAppearsAtDepthOverTheRefractiveIndex) {
  Chk(Near(os::ApparentDepth(1.333, 1.333), 1.0, 1e-12), "water: 1.333 m of water looks 1 m deep");
  Chk(Near(os::ApparentDepth(2.0, 1.333), 1.5003751, 1e-6), "water: 2 m looks 1.50038 m deep");
  Chk(Near(os::ApparentDepth(3.0, 1.0), 3.0, 1e-12), "water: an index of 1 changes nothing");
  Chk(os::ApparentDepth(0.0, 1.333) == 0.0, "water: zero depth stays zero");
  for (double d : {0.5, 2.0, 9.0}) {
    for (double nw : {1.2, 1.333, 1.5}) {
      const double thW = 1e-4;                        // ray angle in the water from the vertical
      const double thA = std::asin(nw * std::sin(thW));  // Snell: sin(theta_air) = n sin(theta_water)
      const double apparent = d * std::tan(thW) / std::tan(thA);
      Chk(Rel(os::ApparentDepth(d, nw), apparent, 1e-6), "water: apparent depth by Snell's law at d = " + std::to_string(d) + ", n = " + std::to_string(nw));
    }
  }
  Chk(Near(os::ApparentDepth(2.0, 1.333, 1.5), 2.0 * 1.5 / 1.333, 1e-12), "water: seen from glass of index 1.5 the bed looks d * 1.5 / 1.333 deep");
  {
    const double thW = 1e-4, nw = 1.333, nv = 1.5;
    const double thV = std::asin(nw / nv * std::sin(thW));
    Chk(Rel(os::ApparentDepth(2.0, nw, nv), 2.0 * std::tan(thW) / std::tan(thV), 1e-6), "water: seen from glass, the paraxial ray agrees with Snell's law");
  }
  Chk(os::ApparentDepth(-1.0, 1.333) == -1.0, "water: a negative depth is refused");
  Chk(os::ApparentDepth(1.0, 0.0) == -1.0 && os::ApparentDepth(1.0, -1.3) == -1.0, "water: a non-positive water index is refused");
  Chk(os::ApparentDepth(1.0, 1.333, 0.0) == -1.0, "water: a non-positive viewer index is refused");
  Chk(os::ApparentDepth(std::nan(""), 1.333) == -1.0, "water: an unknown depth is refused");
  Chk(!Near(os::ApparentDepth(2.0, 1.333), 2.0 * 1.333, 0.1), "water: negative control, the bed does not look deeper than it is");
}

// QUALITY-0020. Clauses (OpenGL 4.6 section 8.14.1): rho is the larger of the lengths of the footprint's two edges in texels (u scaled by the width,
// v by the height) and the level is log2(rho): 4 texels per pixel selects level 2; every power of two 1 to 256 gives its exponent; an anisotropic footprint
// uses its longer edge (8 texels along x, 2 along y gives 3); a footprint with both derivative components uses their length (3 and 4 texels give
// log2(5) = 2.3219); a non-square texture scales u and v by its own width and height; magnification (less than one texel per pixel) and a zero
// footprint use level 0; the level is limited to the last level of the chain (9 levels for 256 x 256, so 8); MipLevelCount is floor(log2(max side)) + 1.
D8_EXTRA_TEST(Sq11OutscapeTextureLevelIsLogTwoOfTexelsPerPixel) {
  Chk(os::MipLevelCount(256, 256) == 9 && os::MipLevelCount(512, 128) == 10 && os::MipLevelCount(1, 1) == 1 && os::MipLevelCount(300, 100) == 9 &&
          os::MipLevelCount(2, 1) == 2 && os::MipLevelCount(1024, 1) == 11 && os::MipLevelCount(128, 512) == 10 && os::MipLevelCount(1, 1024) == 11 && os::MipLevelCount(100, 300) == 9,
      "mip: the chain length is floor(log2(longest side)) + 1");
  Chk(os::MipLevelCount(0, 0) == 1, "mip: an empty texture has one level");
  Chk(Near(os::MipLevel(4.0 / 256, 0.0, 0.0, 4.0 / 256, 256, 256), 2.0, 1e-12), "mip: 4 texels per pixel selects level 2");
  for (int k = 0; k <= 8; ++k) {
    const double rho = std::ldexp(1.0, k);
    Chk(Near(os::MipLevel(rho / 256, 0.0, 0.0, rho / 256, 256, 256), static_cast<double>(k), 1e-12), "mip: " + std::to_string(rho) + " texels per pixel selects level " + std::to_string(k));
  }
  Chk(Near(os::MipLevel(8.0 / 256, 0.0, 0.0, 2.0 / 256, 256, 256), 3.0, 1e-12), "mip: an anisotropic footprint uses its longer edge (x longer)");
  Chk(Near(os::MipLevel(2.0 / 256, 0.0, 0.0, 8.0 / 256, 256, 256), 3.0, 1e-12), "mip: an anisotropic footprint uses its longer edge (y longer)");
  Chk(Near(os::MipLevel(3.0 / 256, 4.0 / 256, 0.0, 0.0, 256, 256), std::log2(5.0), 1e-12), "mip: a diagonal footprint of 3 and 4 texels is log2(5)");
  Chk(Near(os::MipLevel(3.0 / 256, 4.0 / 256, 0.0, 0.0, 256, 256), 2.3219280949, 1e-9), "mip: 2.3219 to ten digits");
  Chk(Near(os::MipLevel(1.0 / 512, 1.0 / 128, 0.0, 0.0, 512, 128), 0.5, 1e-12), "mip: a 512 x 128 texture scales u by 512 and v by 128, one texel each is level 0.5");
  Chk(Near(os::MipLevel(0.0, 0.0, 8.0 / 512, 0.0, 512, 128), 3.0, 1e-12), "mip: 8 texels along u of a 512 wide texture is level 3");
  Chk(Near(os::MipLevel(0.0, 8.0 / 128, 0.0, 0.0, 512, 128), 3.0, 1e-12), "mip: 8 texels along v of a 128 high texture is level 3");
  Chk(os::MipLevel(0.5 / 256, 0.0, 0.0, 0.5 / 256, 256, 256) == 0.0, "mip: magnification uses level 0");
  Chk(os::MipLevel(0.0, 0.0, 0.0, 0.0, 256, 256) == 0.0, "mip: a zero footprint uses level 0");
  Chk(Near(os::MipLevel(1000.0 / 256, 0.0, 0.0, 0.0, 256, 256), 8.0, 1e-12), "mip: limited to the last level of a 256 x 256 chain");
  Chk(Near(os::MipLevel(1000.0 / 300, 0.0, 0.0, 0.0, 300, 100), 8.0, 1e-12), "mip: the last level of a 300 x 100 chain is 8");
  Chk(Near(os::MipLevel(0.0, 0.0, -4.0 / 256, 0.0, 256, 256), 2.0, 1e-12), "mip: the footprint length ignores the sign of the derivative");
  Chk(!Near(os::MipLevel(4.0 / 256, 0.0, 0.0, 4.0 / 256, 256, 256), 4.0, 0.5), "mip: negative control, the level is the logarithm, not the texel count");
}
