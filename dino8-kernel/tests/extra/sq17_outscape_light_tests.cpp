// SQ17 outscape: light, environment and image-scope rows. Header under test: dino8/kernel/outscape_sq17.h (and SunDirection of outscape_sunpath.h).
// Every expected value is worked by hand in the comments (smoothstep values, hand fractions, closed-form solid angles, sphere geometry, histogram counts);
// nothing is read back from the function under test.
//
// Rows: D8-ENSCAPE-LIGHT-0031 (the sun is one parallel light), D8-BLENDER-CENSUS-1003 (spot blend), D8-BLENDER-CENSUS-0999 (specular multiplier),
// D8-BLENDER-CENSUS-1000 (diffuse multiplier), D8-BLENDER-CENSUS-0951 (world sun threshold), D8-BLENDER-CENSUS-2057 (waveform),
// D8-SKETCHUP-CENSUS-0304 (texture tile size).
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

#include "dino8/kernel/outscape_sq17.h"
#include "dino8/kernel/outscape_sunpath.h"
#include "test_registry.h"

namespace {

namespace os = dino8::kernel::outscape;
constexpr double kPiT = 3.14159265358979323846;
constexpr double kDeg = kPiT / 180.0;
constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();
constexpr double kInf = std::numeric_limits<double>::infinity();

bool Near(double a, double b, double tol = 1e-12) { return std::fabs(a - b) <= tol; }
void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }
double Len(const os::Pt3& p) { return std::sqrt(p.x * p.x + p.y * p.y + p.z * p.z); }

}  // namespace

// ---- D8-ENSCAPE-LIGHT-0031 ------------------------------------------------------------------------------------------------
// Clauses: (1) the sun direction is a unit vector; (2) it follows the sun model: with the model's azimuth A (clockwise from north) and elevation E it is
// (sin(A + a) cos E, cos(A + a) cos E, sin E) in model space for a north angle a; (3) it points to the right side of the sky: at 40 N on the June solstice
// the sun is east in the morning, south at noon (elevation 90 - 40 + 23.44 = 73.44 degrees) and west in the afternoon, and a north angle of 90 turns
// south into -x; (4) it is one direction for the whole model: poles of equal height at five positions cast identical parallel shadows of length
// h / tan(E) pointing away from the sun; (5) at night (elevation below 0) there is no ground shadow.
D8_EXTRA_TEST(Sq17OutscapeSunIsOneParallelLightFromTheSunModel) {
  os::SunSetting noon;
  noon.year = 2026;
  noon.month = 6;
  noon.day = 21;
  noon.latDeg = 40.0;
  noon.lonDeg = 0.0;
  noon.utcOffsetHours = 0.0;
  noon.clockHours = 12.03;  // the sun crosses the meridian near 12:02 on this date (equation of time about -1.8 minutes)

  const os::Pt3 d = os::SunDirection(noon);
  Chk(Near(Len(d), 1.0, 1e-12), "the sun direction is a unit vector");
  // noon: south = -y, elevation 73.44 degrees (tolerance 0.4 degrees)
  Chk(d.y < -0.2 && std::fabs(d.x) < 0.05, "at noon the sun is south: negative y, almost no x");
  Chk(Near(std::asin(d.z) / kDeg, 90.0 - 40.0 + 23.44, 0.4), "the noon elevation at 40 N on the solstice is 73.44 degrees");
  Chk(Near(d.y, -std::cos((90.0 - 40.0 + 23.44) * kDeg), 0.01), "the horizontal part at noon is -cos(elevation) along y");

  os::SunSetting morning = noon, afternoon = noon;
  morning.clockHours = 8.0;
  afternoon.clockHours = 16.0;
  const os::Pt3 dm = os::SunDirection(morning), da = os::SunDirection(afternoon);
  Chk(dm.x > 0.3 && da.x < -0.3, "the sun is east (+x) in the morning and west (-x) in the afternoon");
  Chk(dm.z > 0.0 && da.z > 0.0, "the sun is above the horizon at 8 and 16 o'clock on the solstice");
  Chk(std::fabs(dm.x + da.x) < 0.1 && Near(dm.z, da.z, 0.1), "morning and afternoon are mirror images about the meridian");

  os::SunSetting turned = noon;
  turned.northAngleDeg = 90.0;  // north is +x: a southern sun is at -x
  const os::Pt3 dt = os::SunDirection(turned);
  Chk(dt.x < -0.2 && std::fabs(dt.y) < 0.05 && Near(dt.z, d.z, 1e-12), "with a north angle of 90 degrees the noon sun is at -x and keeps its height");

  // the model rule for several settings, worked with the model's own azimuth and elevation
  const double lats[4] = {40.0, -33.9, 0.0, 65.0};
  const double clocks[4] = {9.5, 14.25, 6.0, 12.0};
  const double norths[4] = {0.0, 30.0, -75.0, 200.0};
  const int months[4] = {6, 12, 3, 9};
  for (int i = 0; i < 4; ++i) {
    os::SunSetting s;
    s.year = 2026;
    s.month = months[i];
    s.day = 15;
    s.clockHours = clocks[i];
    s.latDeg = lats[i];
    s.lonDeg = 10.0;
    s.utcOffsetHours = 1.0;
    s.northAngleDeg = norths[i];
    const os::SunPosition p = os::SunPositionOf(s);
    const os::Pt3 v = os::SunDirection(s);
    const double a = (p.azimuthDeg + s.northAngleDeg) * kDeg, e = p.elevationDeg * kDeg;
    Chk(Near(v.x, std::sin(a) * std::cos(e), 1e-12) && Near(v.y, std::cos(a) * std::cos(e), 1e-12) && Near(v.z, std::sin(e), 1e-12),
        "setting " + std::to_string(i) + ": direction = (sin(A + a) cos E, cos(A + a) cos E, sin E)");
    Chk(Near(Len(v), 1.0, 1e-12), "setting " + std::to_string(i) + ": unit length");
  }

  // parallel shadows of five poles of height 3
  const os::Pt3 poles[5] = {{0, 0, 3}, {10, 0, 3}, {-7, 4, 3}, {2.5, -30, 3}, {100, 100, 3}};
  os::Pt3 first{};
  bool parallel = true, away = true;
  const double h = 3.0;
  const double elev = std::asin(d.z);
  for (int i = 0; i < 5; ++i) {
    os::Pt3 sh;
    const bool ok = os::ShadowOnGroundPlane(poles[i], d, &sh);
    Chk(ok, "the shadow of pole " + std::to_string(i) + " exists in daylight");
    const os::Pt3 off{sh.x - poles[i].x, sh.y - poles[i].y, sh.z};
    if (i == 0) first = off;
    parallel = parallel && Near(off.x, first.x, 1e-12) && Near(off.y, first.y, 1e-12);
    away = away && Near(std::hypot(off.x, off.y), h / std::tan(elev), 1e-9) && (off.x * d.x + off.y * d.y) < 0.0 && Near(sh.z, 0.0, 1e-12);
  }
  Chk(parallel, "all five poles cast the same shadow offset");
  Chk(away, "each shadow has length h / tan(elevation), lies on the ground and points away from the sun");
  Chk(Near(std::hypot(first.x, first.y), h / std::tan((90.0 - 40.0 + 23.44) * kDeg), 0.03), "the noon shadow of a 3 m pole is 0.895 m long (73.44 degree sun)");
  Chk(first.y > 0.0, "the noon shadow of a pole falls toward the north (+y)");

  // shadows of the morning and afternoon sun: offset = -(h / tan E) * the horizontal unit vector toward the sun, in both horizontal components
  for (const os::Pt3& sun : {dm, da}) {
    const double hz = std::hypot(sun.x, sun.y), E = std::asin(sun.z);
    for (int i = 0; i < 5; ++i) {
      os::Pt3 sh2;
      const bool ok2 = os::ShadowOnGroundPlane(poles[i], sun, &sh2);
      const double len = h / std::tan(E);
      Chk(ok2 && Near(sh2.x - poles[i].x, -len * sun.x / hz, 1e-9) && Near(sh2.y - poles[i].y, -len * sun.y / hz, 1e-9),
          "pole " + std::to_string(i) + ": the shadow lies opposite the sun in both horizontal components");
    }
  }
  // daylight saving: with the clock one hour ahead the same instant is read an hour later, so 13:02 with daylight saving is the sun of 12:02 without
  {
    os::SunSetting dst = noon;
    dst.clockHours = 13.03;
    dst.daylightSaving = true;
    const os::Pt3 dd = os::SunDirection(dst);
    Chk(Near(dd.x, d.x, 1e-12) && Near(dd.y, d.y, 1e-12) && Near(dd.z, d.z, 1e-12), "13:02 on daylight saving time is the sun of 12:02 on standard time");
    dst.daylightSaving = false;
    Chk(std::fabs(os::SunDirection(dst).z - d.z) > 0.001 || std::fabs(os::SunDirection(dst).x - d.x) > 0.05, "without daylight saving the clock 13:02 is a different sun");
  }

  // night: midnight at 40 N in June has the sun at about -26.6 degrees
  os::SunSetting night = noon;
  night.clockHours = 0.0;
  const os::Pt3 dn = os::SunDirection(night);
  os::Pt3 sh;
  Chk(dn.z < -0.3 && !os::ShadowOnGroundPlane(poles[0], dn, &sh), "at midnight the sun is below the horizon and nothing casts a ground shadow");
  Chk(!os::ShadowOnGroundPlane({0, 0, -1}, d, &sh), "a point below the ground has no shadow");
  Chk(!os::ShadowOnGroundPlane(poles[0], {1.0, 0.0, 0.0}, &sh), "a sun on the horizon casts no finite shadow");
  Chk(os::ShadowOnGroundPlane({4, 5, 0}, d, &sh) && Near(sh.x, 4.0) && Near(sh.y, 5.0), "a point on the ground is its own shadow");
}

// ---- D8-BLENDER-CENSUS-1003 -----------------------------------------------------------------------------------------------
// Clauses: the blend (0 .. 1) sets the soft part of the cone: inner angle = outer (1 - blend); strength 1 inside the inner angle, 0 beyond the outer
// angle, smoothstep t^2 (3 - 2t), t = (outer - theta) / (outer - inner), between; blend 0 is a hard cone (the outer angle itself is lit); blend values
// outside 0..1 are clamped. Hand values for outer = 60 degrees.
D8_EXTRA_TEST(Sq17OutscapeSpotBlendSetsTheEdgeSoftness) {
  const double outer = 60.0 * kDeg;
  auto S = [&](double thetaDeg, double blend) { return os::SpotStrengthWithBlend(thetaDeg * kDeg, outer, blend); };
  Chk(Near(os::SpotInnerAngleForBlend(outer, 0.5), 30.0 * kDeg), "blend 0.5 puts the inner angle at 30 degrees");
  Chk(Near(os::SpotInnerAngleForBlend(outer, 0.0), 60.0 * kDeg) && Near(os::SpotInnerAngleForBlend(outer, 1.0), 0.0), "blend 0 puts it at the outer angle, blend 1 at 0");
  Chk(Near(os::SpotInnerAngleForBlend(outer, 0.25), 45.0 * kDeg), "blend 0.25 puts the inner angle at 45 degrees");
  Chk(Near(os::SpotInnerAngleForBlend(outer, -0.3), 60.0 * kDeg) && Near(os::SpotInnerAngleForBlend(outer, 1.5), 0.0), "a blend outside 0..1 is clamped before the inner angle is formed");
  // blend 0.5: inner 30. theta 45 -> t = 0.5 -> 0.5; 37.5 -> t = 0.75 -> 0.5625 * 1.5 = 0.84375; 52.5 -> t = 0.25 -> 0.0625 * 2.5 = 0.15625
  Chk(Near(S(45.0, 0.5), 0.5), "blend 0.5, 45 degrees: half strength");
  Chk(Near(S(37.5, 0.5), 0.84375), "blend 0.5, 37.5 degrees: 0.84375");
  Chk(Near(S(52.5, 0.5), 0.15625), "blend 0.5, 52.5 degrees: 0.15625");
  Chk(Near(S(30.0, 0.5), 1.0) && Near(S(10.0, 0.5), 1.0) && Near(S(0.0, 0.5), 1.0), "inside the inner angle the light is at full strength");
  Chk(Near(S(60.0, 0.5), 0.0) && Near(S(61.0, 0.5), 0.0) && Near(S(120.0, 0.5), 0.0), "at and beyond the outer angle the light is off");
  // blend 1: inner 0. theta 30 -> t = 0.5 -> 0.5; 15 -> t = 0.75 -> 0.84375; 45 -> t = 0.25 -> 0.15625
  Chk(Near(S(30.0, 1.0), 0.5) && Near(S(15.0, 1.0), 0.84375) && Near(S(45.0, 1.0), 0.15625), "blend 1: the whole cone is soft");
  Chk(Near(S(0.0, 1.0), 1.0), "blend 1: the axis is at full strength");
  // blend 0.25: inner 45. theta 52.5 -> t = 7.5 / 15 = 0.5 -> 0.5
  Chk(Near(S(52.5, 0.25), 0.5) && Near(S(44.0, 0.25), 1.0), "blend 0.25: soft only between 45 and 60 degrees");
  // blend 0: a hard cone, the outer angle itself lit
  Chk(Near(S(59.99, 0.0), 1.0) && Near(S(60.0, 0.0), 1.0) && Near(S(60.01, 0.0), 0.0), "blend 0: a hard edge at the outer angle");
  // clamping
  Chk(Near(S(45.0, 1.5), S(45.0, 1.0)) && Near(S(45.0, 7.0), 0.15625), "a blend above 1 acts as 1");
  Chk(Near(S(59.0, -0.3), 1.0) && Near(S(61.0, -0.3), 0.0), "a blend below 0 acts as 0");
  // the softer the blend the brighter the area just outside the hard edge... and the dimmer just inside it: at 55 degrees
  Chk(S(55.0, 0.0) == 1.0 && S(55.0, 0.5) < 0.2 && S(55.0, 0.5) > 0.0, "at 55 degrees a hard cone is full and a soft one is dim but on");
  // monotone fall from the axis to the edge
  bool mono = true;
  double last = 2.0;
  for (int k = 0; k <= 120; ++k) {
    const double v = S(k * 0.5, 0.6);
    if (v > last + 1e-15) mono = false;
    last = v;
  }
  Chk(mono, "the strength never rises with the angle from the axis");
}

// ---- D8-BLENDER-CENSUS-0999 / 1000 -----------------------------------------------------------------------------------------
// Hand lobes (diffuse (0.10, 0.20, 0.30), specular (0.04, 0.05, 0.06)), irradiance E = 2: radiance = E (md diffuse + ms specular).
namespace {
os::BrdfLobes HandLobes() {
  os::BrdfLobes l;
  l.diffuse = {0.10, 0.20, 0.30};
  l.specular = {0.04, 0.05, 0.06};
  return l;
}
bool NearRgb3(const os::Rgb3& c, double r, double g, double b, double tol = 1e-12) { return Near(c.r, r, tol) && Near(c.g, g, tol) && Near(c.b, b, tol); }
}  // namespace

// Clauses (specular multiplier): default 1 adds the whole specular lobe; 0 removes only the specular lobe (what remains is E diffuse); 2 doubles only the
// specular lobe; it does not touch the diffuse lobe; negative counts as 0; NaN counts as the default 1; no light, no radiance.
D8_EXTRA_TEST(Sq17OutscapeLightSpecularMultiplierScalesOnlyTheSpecularLobe) {
  const os::BrdfLobes l = HandLobes();
  os::LightMultipliers m;
  Chk(NearRgb3(os::ShadeLobesWithMultipliers(l, m, 2.0), 0.28, 0.50, 0.72), "multipliers 1, 1: E (diffuse + specular) = (0.28, 0.50, 0.72)");
  m.specular = 0.0;
  Chk(NearRgb3(os::ShadeLobesWithMultipliers(l, m, 2.0), 0.20, 0.40, 0.60), "specular multiplier 0: only the diffuse lobe remains (0.20, 0.40, 0.60)");
  m.specular = 2.0;
  Chk(NearRgb3(os::ShadeLobesWithMultipliers(l, m, 2.0), 0.36, 0.60, 0.84), "specular multiplier 2: (0.20 + 0.16, 0.40 + 0.20, 0.60 + 0.24)");
  m.specular = 0.5;
  Chk(NearRgb3(os::ShadeLobesWithMultipliers(l, m, 2.0), 0.24, 0.45, 0.66), "specular multiplier 0.5: (0.20 + 0.04, 0.40 + 0.05, 0.60 + 0.06)");
  m.specular = -3.0;
  Chk(NearRgb3(os::ShadeLobesWithMultipliers(l, m, 2.0), 0.20, 0.40, 0.60), "a negative specular multiplier counts as 0");
  m.specular = kNaN;
  Chk(NearRgb3(os::ShadeLobesWithMultipliers(l, m, 2.0), 0.28, 0.50, 0.72), "a NaN specular multiplier counts as the default 1");
  m.specular = kInf;
  Chk(NearRgb3(os::ShadeLobesWithMultipliers(l, m, 2.0), 0.28, 0.50, 0.72), "an infinite specular multiplier counts as the default 1");
  m.specular = 2.0;
  m.diffuse = 0.0;
  Chk(NearRgb3(os::ShadeLobesWithMultipliers(l, m, 2.0), 0.16, 0.20, 0.24), "diffuse 0 and specular 2 leave 2 * 2 * specular = (0.16, 0.20, 0.24)");
  m.diffuse = 1.0;
  Chk(NearRgb3(os::ShadeLobesWithMultipliers(l, m, 0.0), 0.0, 0.0, 0.0) && NearRgb3(os::ShadeLobesWithMultipliers(l, m, -1.0), 0.0, 0.0, 0.0),
      "no irradiance, no radiance (a negative irradiance counts as none)");
  Chk(NearRgb3(os::ShadeLobesWithMultipliers(l, m, 4.0), 0.72, 1.20, 1.68), "radiance is proportional to the irradiance (E = 4, specular 2)");
  // with the real lobes of a glossy material the multiplier 0 removes exactly the highlight
  os::BrdfParams bp;
  bp.baseColour = {0.8, 0.2, 0.2};
  bp.roughness = 0.2;
  bp.metallic = 0.0;
  const os::Vec3d v{0.0, 0.0, 1.0}, lv{0.0, 0.0, 1.0};
  const os::BrdfLobes real = os::EvaluateBrdf(bp, v, lv);
  os::LightMultipliers off;
  off.specular = 0.0;
  const os::Rgb3 noSpec = os::ShadeLobesWithMultipliers(real, off, 1.5);
  Chk(NearRgb3(noSpec, 1.5 * real.diffuse.r, 1.5 * real.diffuse.g, 1.5 * real.diffuse.b), "real material: specular multiplier 0 leaves exactly the diffuse lobe");
  Chk(os::ShadeLobesWithMultipliers(real, os::LightMultipliers{}, 1.5).r > noSpec.r, "real material: the default multiplier adds a highlight");
}

// Clauses (diffuse multiplier): same lobes; default 1; 0 removes only the diffuse lobe; 2 doubles only the diffuse lobe; negative counts as 0; NaN as 1.
D8_EXTRA_TEST(Sq17OutscapeLightDiffuseMultiplierScalesOnlyTheDiffuseLobe) {
  const os::BrdfLobes l = HandLobes();
  os::LightMultipliers m;
  m.diffuse = 0.0;
  Chk(NearRgb3(os::ShadeLobesWithMultipliers(l, m, 2.0), 0.08, 0.10, 0.12), "diffuse multiplier 0: only the specular lobe remains (0.08, 0.10, 0.12)");
  m.diffuse = 2.0;
  Chk(NearRgb3(os::ShadeLobesWithMultipliers(l, m, 2.0), 0.48, 0.90, 1.32), "diffuse multiplier 2: (0.40 + 0.08, 0.80 + 0.10, 1.20 + 0.12)");
  m.diffuse = 0.5;
  Chk(NearRgb3(os::ShadeLobesWithMultipliers(l, m, 2.0), 0.18, 0.30, 0.42), "diffuse multiplier 0.5: (0.10 + 0.08, 0.20 + 0.10, 0.30 + 0.12)");
  m.diffuse = -1.0;
  Chk(NearRgb3(os::ShadeLobesWithMultipliers(l, m, 2.0), 0.08, 0.10, 0.12), "a negative diffuse multiplier counts as 0");
  m.diffuse = kNaN;
  Chk(NearRgb3(os::ShadeLobesWithMultipliers(l, m, 2.0), 0.28, 0.50, 0.72), "a NaN diffuse multiplier counts as the default 1");
  m.diffuse = 3.0;
  m.specular = 0.0;
  Chk(NearRgb3(os::ShadeLobesWithMultipliers(l, m, 1.0), 0.30, 0.60, 0.90), "diffuse 3, specular 0, E = 1: three times the diffuse lobe");
  Chk(os::SanitiseLightMultiplier(1.0) == 1.0 && os::SanitiseLightMultiplier(0.0) == 0.0 && os::SanitiseLightMultiplier(-0.0001) == 0.0 &&
          os::SanitiseLightMultiplier(2.5) == 2.5,
      "multipliers pass through unchanged from 0 upward");
  os::LightMultipliers dflt;
  Chk(dflt.diffuse == 1.0 && dflt.specular == 1.0, "a new light has both multipliers at 1");
  // with a real rough diffuse material the multiplier 0 leaves only the specular lobe
  os::BrdfParams bp;
  bp.baseColour = {0.5, 0.5, 0.5};
  bp.roughness = 0.6;
  const os::Vec3d v{0.0, 0.0, 1.0}, lv{0.6, 0.0, 0.8};
  const os::BrdfLobes real = os::EvaluateBrdf(bp, v, lv);
  os::LightMultipliers off;
  off.diffuse = 0.0;
  const os::Rgb3 onlySpec = os::ShadeLobesWithMultipliers(real, off, 2.0);
  Chk(NearRgb3(onlySpec, 2.0 * real.specular.r, 2.0 * real.specular.g, 2.0 * real.specular.b), "real material: diffuse multiplier 0 leaves exactly the specular lobe");
}

// ---- D8-BLENDER-CENSUS-0951 -----------------------------------------------------------------------------------------------
// Clauses: (1) a positive threshold T caps every pixel at T and moves the excess into one sun; (2) the sun irradiance is the sum of excess times the solid
// angle of the pixel (rows of an 8 x 4 map are the latitude bands 90..45, 45..0, 0..-45, -45..-90: solid angles (pi/4)(1 - sqrt2/2), (pi/4) sqrt2/2, the
// same, the first); (3) the sun direction is the excess-weighted mean pixel direction: one pixel at column 2 row 1 (longitude -67.5, latitude 22.5 degrees)
// gives (-cos^2 22.5, sin 22.5, sin 22.5 cos 22.5) and two mirror pixels (columns 2 and 5) give the normalised (0, sin 22.5, cos 67.5 cos 22.5);
// (4) energy is conserved: capped map + sun = original map (weighted by solid angle), and the weights sum to 4 pi; (5) a pixel at or below T gives no
// sun; (6) T <= 0, NaN or infinity switches the extraction off; (7) a size that does not match is refused.
D8_EXTRA_TEST(Sq17OutscapeWorldSunThresholdMovesTheExcessIntoOneSun) {
  const int w = 8, h = 4;
  const double rowOmega[4] = {kPiT / 4.0 * (1.0 - std::sqrt(0.5)), kPiT / 4.0 * std::sqrt(0.5), kPiT / 4.0 * std::sqrt(0.5), kPiT / 4.0 * (1.0 - std::sqrt(0.5))};
  double total = 0.0;
  for (int y = 0; y < h; ++y) total += rowOmega[y] * w;
  Chk(Near(total, 4.0 * kPiT, 1e-12), "the hand solid angles of the pixels sum to 4 pi");
  for (int y = 0; y < h; ++y) Chk(Near(os::EnvironmentPixelSolidAngle(y, w, h), rowOmega[y], 1e-12), "solid angle of pixel row " + std::to_string(y));

  std::vector<double> env(static_cast<size_t>(w) * h, 1.0);
  os::SunExtraction e = os::ExtractSunFromEnvironment(env, w, h, 2.0);
  Chk(!e.hasSun && e.sunIrradiance == 0.0 && e.clamped == env, "a map below the threshold has no sun and is unchanged");
  e = os::ExtractSunFromEnvironment(env, w, h, 1.0);
  Chk(!e.hasSun && e.clamped == env, "pixels exactly at the threshold have no excess and give no sun");

  env[static_cast<size_t>(1) * w + 2] = 11.0;  // column 2, row 1
  e = os::ExtractSunFromEnvironment(env, w, h, 1.0);
  Chk(e.hasSun, "one bright pixel makes a sun");
  Chk(Near(e.sunIrradiance, 10.0 * rowOmega[1], 1e-12), "sun irradiance = excess 10 times the pixel solid angle");
  Chk(Near(e.clamped[static_cast<size_t>(1) * w + 2], 1.0) && Near(e.clamped[0], 1.0) && Near(e.clamped[static_cast<size_t>(3) * w + 7], 1.0), "the bright pixel is capped at the threshold, others stay");
  const double c22 = std::cos(22.5 * kDeg), s22 = std::sin(22.5 * kDeg);
  Chk(Near(e.sunDirection.x, -c22 * c22, 1e-9) && Near(e.sunDirection.y, s22, 1e-9) && Near(e.sunDirection.z, s22 * c22, 1e-9),
      "the sun points at the pixel centre (-0.853553, 0.382683, 0.353553)");
  Chk(Near(std::sqrt(e.sunDirection.x * e.sunDirection.x + e.sunDirection.y * e.sunDirection.y + e.sunDirection.z * e.sunDirection.z), 1.0, 1e-12),
      "the sun direction is a unit vector");

  env[static_cast<size_t>(1) * w + 5] = 11.0;  // the mirror pixel at longitude +67.5
  e = os::ExtractSunFromEnvironment(env, w, h, 1.0);
  const double n2 = std::sqrt(s22 * s22 + std::pow(std::cos(67.5 * kDeg) * c22, 2.0));
  Chk(Near(e.sunIrradiance, 20.0 * rowOmega[1], 1e-12), "two bright pixels add their irradiance");
  Chk(Near(e.sunDirection.x, 0.0, 1e-9) && Near(e.sunDirection.y, s22 / n2, 1e-9) && Near(e.sunDirection.z, std::cos(67.5 * kDeg) * c22 / n2, 1e-9),
      "mirror pixels give a sun in the middle: (0, 0.734525, 0.678598)");

  // a lower pixel with a lower excess: the sun leans toward the stronger pixel (weights excess * solid angle)
  env[static_cast<size_t>(3) * w + 0] = 3.0;  // column 0, row 3: lon = (0.5/8 - 0.5) 2 pi = -157.5, lat = -67.5 degrees, excess 2
  e = os::ExtractSunFromEnvironment(env, w, h, 1.0);
  Chk(Near(e.sunIrradiance, 20.0 * rowOmega[1] + 2.0 * rowOmega[3], 1e-12), "three pixels: 10 + 10 over row 1 and 2 over row 3");

  // two bright pixels in different latitude bands (column 3: longitude -22.5 degrees; row 1: latitude 22.5, row 0: latitude 67.5), equal excess 10: the
  // direction is weighted by excess times solid angle, and the bands have different solid angles (0.555 and 0.230), so the sum is
  // 10 wA dA + 10 wB dB with dA = (sin(-22.5) cos 22.5, sin 22.5, cos(-22.5) cos 22.5), dB = (sin(-22.5) cos 67.5, sin 67.5, cos(-22.5) cos 67.5)
  {
    std::vector<double> two(static_cast<size_t>(w) * h, 1.0);
    two[static_cast<size_t>(1) * w + 3] = 11.0;
    two[static_cast<size_t>(0) * w + 3] = 11.0;
    const double wA = rowOmega[1], wB = rowOmega[0];
    const double lon = -22.5 * kDeg, la = 22.5 * kDeg, lb = 67.5 * kDeg;
    const double ax = std::sin(lon) * std::cos(la), ay = std::sin(la), az = std::cos(lon) * std::cos(la);
    const double bx = std::sin(lon) * std::cos(lb), by = std::sin(lb), bz = std::cos(lon) * std::cos(lb);
    const double vx = wA * ax + wB * bx, vy = wA * ay + wB * by, vz = wA * az + wB * bz, vn = std::sqrt(vx * vx + vy * vy + vz * vz);
    e = os::ExtractSunFromEnvironment(two, w, h, 1.0);
    Chk(Near(e.sunIrradiance, 10.0 * (wA + wB), 1e-12) && Near(e.sunIrradiance, 10.0 * kPiT / 4.0, 1e-12), "two bands: irradiance 10 (wA + wB) = 10 pi / 4");
    Chk(Near(e.sunDirection.x, vx / vn, 1e-9) && Near(e.sunDirection.y, vy / vn, 1e-9) && Near(e.sunDirection.z, vz / vn, 1e-9),
        "two bands: the direction is weighted by the solid angle of each pixel");
    // the unweighted mean direction would lie elsewhere: its y / z ratio differs
    const double ux = ax + bx, uy = ay + by, uz = az + bz;
    Chk(std::fabs(uy / uz - vy / vz) > 0.05, "the weighted and the unweighted directions differ (negative control)");
    // and the excess weights as well: excess 10 in the lower band, 2 in the upper
    two[static_cast<size_t>(0) * w + 3] = 3.0;
    e = os::ExtractSunFromEnvironment(two, w, h, 1.0);
    const double px = 10.0 * wA * ax + 2.0 * wB * bx, py = 10.0 * wA * ay + 2.0 * wB * by, pz = 10.0 * wA * az + 2.0 * wB * bz, pn = std::sqrt(px * px + py * py + pz * pz);
    Chk(Near(e.sunDirection.x, px / pn, 1e-9) && Near(e.sunDirection.y, py / pn, 1e-9) && Near(e.sunDirection.z, pz / pn, 1e-9), "unequal excess: weights excess times solid angle");
    (void)ux;
  }

  // a narrow map of one column and two rows (w = 1): the bands are the two hemispheres, solid angle 2 pi each; the excess 2 in the top pixel gives the
  // irradiance 4 pi and the direction of the pixel centre (longitude 0, latitude 45 degrees): (0, sin 45, cos 45)
  {
    const os::SunExtraction one = os::ExtractSunFromEnvironment({3.0, 1.0}, 1, 2, 1.0);
    Chk(one.hasSun && Near(one.sunIrradiance, 4.0 * kPiT, 1e-12) && Near(one.sunDirection.x, 0.0, 1e-12) && Near(one.sunDirection.y, std::sqrt(0.5), 1e-12) &&
            Near(one.sunDirection.z, std::sqrt(0.5), 1e-12),
        "a one-column map: irradiance 4 pi towards (0, sqrt(1/2), sqrt(1/2))");
  }
  // a small excess still makes a sun (irradiance below 1): excess 0.5 in column 2 of row 1
  {
    std::vector<double> faint(static_cast<size_t>(w) * h, 1.0);
    faint[static_cast<size_t>(1) * w + 2] = 1.5;
    const os::SunExtraction f = os::ExtractSunFromEnvironment(faint, w, h, 1.0);
    Chk(f.hasSun && Near(f.sunIrradiance, 0.5 * rowOmega[1], 1e-12) && f.sunIrradiance < 1.0, "an excess of 0.5 makes a sun of irradiance 0.5 times the pixel solid angle");
  }
  // two opposite pixels with the same excess cancel in direction: column 0 row 1 (longitude -157.5, latitude 22.5) and column 4 row 2 (22.5, -22.5) are antipodal;
  // the irradiance is the sum but there is no direction to give, so no sun is reported and the default direction stays
  {
    std::vector<double> anti(static_cast<size_t>(w) * h, 1.0);
    anti[static_cast<size_t>(1) * w + 0] = 5.0;
    anti[static_cast<size_t>(2) * w + 4] = 5.0;
    const os::SunExtraction a = os::ExtractSunFromEnvironment(anti, w, h, 1.0);
    Chk(!a.hasSun && Near(a.sunIrradiance, 8.0 * rowOmega[1], 1e-12) && a.clamped[static_cast<size_t>(1) * w + 0] == 1.0, "antipodal pixels of equal excess cancel: no direction, no sun, capped map as usual");
  }

  // energy conservation on a pseudo-random map
  std::vector<double> rnd(static_cast<size_t>(w) * h);
  uint32_t st = 12345u;
  for (double& v : rnd) {
    st = st * 1664525u + 1013904223u;
    v = (st >> 8) * (1.0 / 16777216.0) * 8.0;  // 0 .. 8
  }
  e = os::ExtractSunFromEnvironment(rnd, w, h, 3.0);
  double before = 0.0, after = 0.0;
  bool capped = true;
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      const size_t i = static_cast<size_t>(y) * w + x;
      before += rnd[i] * rowOmega[y];
      after += e.clamped[i] * rowOmega[y];
      capped = capped && Near(e.clamped[i], std::min(rnd[i], 3.0), 1e-15);
    }
  Chk(capped, "every pixel becomes min(value, threshold)");
  Chk(Near(before, after + e.sunIrradiance, 1e-9), "capped map plus sun equals the original (solid-angle weighted)");
  Chk(e.hasSun && e.sunIrradiance > 0.0, "the random map has pixels above 3");

  // off switches
  for (double t : {0.0, -1.0, kNaN, kInf}) {
    const os::SunExtraction off = os::ExtractSunFromEnvironment(env, w, h, t);
    Chk(!off.hasSun && off.sunIrradiance == 0.0 && off.clamped == env, "a threshold of " + std::to_string(t) + " leaves the map unchanged and makes no sun");
  }
  Chk(os::ExtractSunFromEnvironment(std::vector<double>(5, 1.0), w, h, 1.0).clamped.empty(), "a data size that does not match is refused");
  Chk(os::ExtractSunFromEnvironment(env, 0, h, 1.0).clamped.empty() && os::ExtractSunFromEnvironment(env, w, 0, 1.0).clamped.empty(), "a zero width or height is refused");
}

// ---- D8-BLENDER-CENSUS-2057 -----------------------------------------------------------------------------------------------
// Clauses: per image column a histogram of the pixel values over `bins` equal bins of [0, 1]: bin = floor(v bins), 1 and above to the top bin, below 0 and
// NaN to the bottom; every column's counts sum to the image height; a vertical ramp fills the bins evenly; a refused size gives an empty scope.
D8_EXTRA_TEST(Sq17OutscapeWaveformCountsEachColumnsValuesIntoBins) {
  // 4 columns x 3 rows, 4 bins (edges 0, .25, .5, .75, 1)
  const int w = 4, h = 3, bins = 4;
  const double rows[3][4] = {{0.10, 0.30, 0.60, 1.00}, {0.10, 0.30, 0.60, 1.50}, {0.10, 0.30, 0.90, -0.20}};
  std::vector<double> img;
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) img.push_back(rows[y][x]);
  const std::vector<int> wf = os::WaveformScope(img, w, h, bins);
  Chk(wf.size() == static_cast<size_t>(w) * bins, "the scope has columns x bins entries");
  auto at = [&](int col, int bin) { return wf[static_cast<size_t>(col) * bins + bin]; };
  Chk(at(0, 0) == 3 && at(0, 1) == 0 && at(0, 2) == 0 && at(0, 3) == 0, "column 0 (0.1 x 3): all three in bin 0");
  Chk(at(1, 0) == 0 && at(1, 1) == 3 && at(1, 2) == 0 && at(1, 3) == 0, "column 1 (0.3 x 3): all three in bin 1");
  Chk(at(2, 0) == 0 && at(2, 1) == 0 && at(2, 2) == 2 && at(2, 3) == 1, "column 2 (0.6, 0.6, 0.9): two in bin 2, one in bin 3");
  Chk(at(3, 3) == 2 && at(3, 0) == 1 && at(3, 1) == 0 && at(3, 2) == 0, "column 3 (1.0, 1.5, -0.2): 1 and above go to the top bin, below 0 to the bottom");
  for (int c = 0; c < w; ++c) Chk(at(c, 0) + at(c, 1) + at(c, 2) + at(c, 3) == h, "column " + std::to_string(c) + " counts sum to the image height");

  // values on the bin edges go to the upper bin: 0.25 -> 1, 0.5 -> 2, 0.75 -> 3, 0 -> 0
  const std::vector<int> edge = os::WaveformScope({0.0, 0.25, 0.5, 0.75}, 1, 4, 4);
  Chk(edge.size() == 4 && edge[0] == 1 && edge[1] == 1 && edge[2] == 1 && edge[3] == 1, "values on the bin edges 0, 0.25, 0.5, 0.75 fall into bins 0, 1, 2, 3");
  const std::vector<int> nan = os::WaveformScope({kNaN, 0.6}, 1, 2, 4);
  Chk(nan.size() == 4 && nan[0] == 1 && nan[2] == 1 && nan[1] == 0 && nan[3] == 0, "a NaN pixel counts in the bottom bin");

  // a vertical ramp of 100 rows, values (y + 0.5) / 100, 10 bins: ten rows in every bin, in every column
  const int W = 3, H = 100, B = 10;
  std::vector<double> ramp;
  for (int y = 0; y < H; ++y)
    for (int x = 0; x < W; ++x) ramp.push_back((y + 0.5) / H);
  const std::vector<int> r = os::WaveformScope(ramp, W, H, B);
  bool even = r.size() == static_cast<size_t>(W) * B;
  for (size_t i = 0; i < r.size(); ++i) even = even && r[i] == 10;
  Chk(even, "a vertical ramp fills every bin of every column with 10 pixels");
  // a horizontal ramp puts each column in its own bin: 8 columns, 8 bins, value (x + 0.5) / 8
  std::vector<double> hr;
  for (int y = 0; y < 5; ++y)
    for (int x = 0; x < 8; ++x) hr.push_back((x + 0.5) / 8.0);
  const std::vector<int> hs = os::WaveformScope(hr, 8, 5, 8);
  bool diag = true;
  for (int x = 0; x < 8; ++x)
    for (int b = 0; b < 8; ++b) diag = diag && (hs[static_cast<size_t>(x) * 8 + b] == (x == b ? 5 : 0));
  Chk(diag, "a horizontal ramp draws a diagonal: column x has all five pixels in bin x");

  Chk(os::WaveformScope(img, w, h, 0).empty(), "zero bins are refused");
  Chk(os::WaveformScope(img, w, 2, bins).empty(), "a data size that does not match is refused");
  Chk(os::WaveformScope(img, 0, h, bins).empty() && os::WaveformScope(img, w, 0, bins).empty(), "a zero width or height is refused");
  Chk(os::WaveformScope({}, w, 0, bins).empty() && os::WaveformScope({}, 0, 0, bins).empty(), "an empty picture with a zero height or width gives an empty scope, not columns of zeros");
  Chk(os::WaveformScope(img, w, h, 1) == std::vector<int>({3, 3, 3, 3}), "one bin holds the whole column");
}

// ---- D8-SKETCHUP-CENSUS-0304 ----------------------------------------------------------------------------------------------
// Clauses: u = x / tile width, v = y / tile height (the axes scale independently); the texture repeats every tile: the wrapped coordinate is the fractional
// part (-0.25 -> 0.75, 2 -> 0); doubling a tile side halves that coordinate; a tile side that is not positive and finite gives NaN.
D8_EXTRA_TEST(Sq17OutscapeTextureTileSizeSetsTheRepeat) {
  // tile 2 x 1 (model units)
  os::TextureUv t = os::TileTextureCoordinates(3.0, 0.5, 2.0, 1.0);
  Chk(Near(t.u, 1.5) && Near(t.v, 0.5), "tile 2 x 1: the point (3, 0.5) has coordinates (1.5, 0.5)");
  t = os::TileTextureWrapped(3.0, 0.5, 2.0, 1.0);
  Chk(Near(t.u, 0.5) && Near(t.v, 0.5), "and wraps to (0.5, 0.5)");
  t = os::TileTextureWrapped(-0.5, 2.25, 2.0, 1.0);
  Chk(Near(t.u, 0.75) && Near(t.v, 0.25), "(-0.5, 2.25) wraps to (0.75, 0.25): negative coordinates repeat too");
  t = os::TileTextureWrapped(4.0, 3.0, 2.0, 1.0);
  Chk(Near(t.u, 0.0) && Near(t.v, 0.0), "whole tiles wrap to 0");
  t = os::TileTextureCoordinates(1.0, 1.0, 4.0, 0.5);
  Chk(Near(t.u, 0.25) && Near(t.v, 2.0), "the two axes use their own tile sides: (1, 1) on a 4 x 0.5 tile is (0.25, 2)");
  const os::TextureUv a = os::TileTextureCoordinates(6.0, 6.0, 3.0, 3.0), b = os::TileTextureCoordinates(6.0, 6.0, 6.0, 6.0);
  Chk(Near(a.u, 2.0) && Near(b.u, 1.0) && Near(a.u / b.u, 2.0) && Near(a.v / b.v, 2.0), "doubling the tile size halves the coordinates (halves the repeats)");
  t = os::TileTextureCoordinates(1.0, 1.0, 0.5, 2.0);
  Chk(Near(t.u, 2.0) && Near(t.v, 0.5), "a tile narrower than 1 unit works: (1, 1) on a 0.5 x 2 tile is (2, 0.5)");
  t = os::TileTextureCoordinates(1.0, 1.0, 2.0, 0.25);
  Chk(Near(t.u, 0.5) && Near(t.v, 4.0), "a tile lower than 1 unit works: (1, 1) on a 2 x 0.25 tile is (0.5, 4)");
  const double bad[4] = {0.0, -1.0, kNaN, kInf};
  for (double s : bad) {
    const os::TextureUv u1 = os::TileTextureCoordinates(1.0, 1.0, s, 1.0), u2 = os::TileTextureCoordinates(1.0, 1.0, 1.0, s);
    Chk(std::isnan(u1.u) && std::isnan(u1.v) && std::isnan(u2.u) && std::isnan(u2.v), "a tile side of " + std::to_string(s) + " is refused with NaN coordinates");
  }
  Chk(os::TileTextureWrapped(1.0, 1.0, 0.0, 1.0).u != os::TileTextureWrapped(1.0, 1.0, 0.0, 1.0).u, "the wrapped coordinates of a refused tile are NaN too");
}
