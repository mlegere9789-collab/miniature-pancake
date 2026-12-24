// SQ21 outscape: photometric file units and rotation, distance haze and the halo of fog around the sun. Header under test: dino8/kernel/outscape_sq21.h
// (IesOpeningMetres, IesCandelaRotated, FoggedRadiance, ClearAirExtinction, FogHaloRadiance) with the LM-63 parser of outscape_calc.h to build the files.
// Rows: D8-ENSCAPE-LIGHT-0018 (a photometric file in feet is converted to metres for the opening size), D8-ENSCAPE-LIGHT-0017 (a photometric light can be rotated about its axis),
// D8-ENSCAPE-FOG-0011 (distant objects lose contrast and shift toward the sky colour, also in clear air), D8-ENSCAPE-FOG-0008 (the halo around the sun falls with the angle).
// Oracles: the international foot (0.3048 m), the table values of the parsed file read by hand, Beer-Lambert extinction, Koschmieder's 2 percent visibility definition
// (sigma = ln 50 / V) and the Henyey-Greenstein phase function (1941) written out in the test.
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

#include "dino8/kernel/outscape_sq21.h"
#include "test_registry.h"

namespace {

namespace os = dino8::kernel::outscape;
constexpr double kPiT = 3.14159265358979323846;
constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

bool Near(double a, double b, double tol = 1e-12) { return std::fabs(a - b) <= tol; }
bool Rel(double a, double b, double tol) { return std::fabs(a - b) <= tol * std::max(std::fabs(a), std::fabs(b)); }
void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }
std::string S(double v) { char b[64]; std::snprintf(b, sizeof b, "%g", v); return b; }
double Hg(double g, double c) { return (1.0 - g * g) / (4.0 * kPiT * std::pow(1.0 + g * g - 2.0 * g * c, 1.5)); }

}  // namespace

// ---- D8-ENSCAPE-LIGHT-0018 -------------------------------------------------------------------------------------------------
// Clauses: a file whose units type is 1 (feet) with the opening 3.280839895 x 1.640419948 x 0.5 reads 1 x 0.5 x 0.1524 m (1 ft = 0.3048 m exactly; 3.2808 ft is 0.99999 m); the same numbers with units
// type 2 (metres) stay 3.280839895 x 1.640419948 x 0.5 m; a file in feet with width 3.2808 reads 0.99999 m; the candela table is not touched by the unit (the same values in both files); a profile
// that did not parse and a units type other than 1 or 2 give NaN; the opening of 0 stays 0 in both units.
D8_EXTRA_TEST(Sq21OutscapePhotometricOpeningInFeetIsConvertedToMetres) {
  const std::string tail = "1 1 50\n0 90\n0\n100 40\n";
  const os::IesProfile feet = os::ParseIesLm63("IESNA:LM-63-2002\nTILT=NONE\n1 -1 1 2 1 1 1 3.280839895 1.640419948 0.5\n" + tail);
  const os::IesProfile metres = os::ParseIesLm63("IESNA:LM-63-2002\nTILT=NONE\n1 -1 1 2 1 1 2 3.280839895 1.640419948 0.5\n" + tail);
  Chk(feet.ok && metres.ok && feet.unitsType == 1 && metres.unitsType == 2, "both files parse with their units types");
  const os::OpeningMetres f = os::IesOpeningMetres(feet), m = os::IesOpeningMetres(metres);
  Chk(Near(f.width, 1.0, 1e-9) && Near(f.length, 0.5, 1e-9) && Near(f.height, 0.1524, 1e-12), "3.280839895 x 1.640419948 x 0.5 ft is 1 x 0.5 x 0.1524 m");
  Chk(m.width == 3.280839895 && m.length == 1.640419948 && m.height == 0.5, "the same numbers in metres stay as they are");
  const os::IesProfile small = os::ParseIesLm63("IESNA:LM-63-2002\nTILT=NONE\n1 -1 1 2 1 1 1 3.2808 0 0\n" + tail);
  Chk(small.ok && Near(os::IesOpeningMetres(small).width, 0.99999, 1e-5) && Near(os::IesOpeningMetres(small).width, 3.2808 * 0.3048, 1e-12), "3.2808 ft is 0.99999 m");
  Chk(feet.candela == metres.candela && feet.candela.size() == 2 && feet.candela[0] == 100.0 && feet.candela[1] == 40.0 && feet.CandelaAt(0.0, 0.0) == metres.CandelaAt(0.0, 0.0), "the candela values do not depend on the unit");
  const os::OpeningMetres zero = os::IesOpeningMetres(os::ParseIesLm63("IESNA:LM-63-2002\nTILT=NONE\n1 -1 1 2 1 1 1 0 0 0\n" + tail));
  Chk(zero.width == 0.0 && zero.length == 0.0 && zero.height == 0.0, "no opening stays no opening");
  const os::OpeningMetres bad = os::IesOpeningMetres(os::IesProfile{});
  Chk(std::isnan(bad.width) && std::isnan(bad.length) && std::isnan(bad.height), "a profile that did not parse gives NaN");
  os::IesProfile odd = feet;
  odd.unitsType = 3;
  Chk(std::isnan(os::IesOpeningMetres(odd).width), "an unknown units type gives NaN");
  odd.unitsType = 0;
  Chk(std::isnan(os::IesOpeningMetres(odd).height), "units type 0 gives NaN");
  os::IesProfile twelve = feet;
  twelve.width = 12.0;
  twelve.length = 24.0;
  twelve.height = 1.0;
  const os::OpeningMetres t = os::IesOpeningMetres(twelve);
  Chk(Near(t.width, 3.6576, 1e-12) && Near(t.length, 7.3152, 1e-12) && Near(t.height, 0.3048, 1e-12), "12 ft is 3.6576 m, 24 ft 7.3152 m, 1 ft 0.3048 m");
}

// ---- D8-ENSCAPE-LIGHT-0017 -------------------------------------------------------------------------------------------------
// Clauses (a type C file with the horizontal planes 0, 90, 180, 270, 360 and the vertical angles 0 and 90, 10 cd everywhere except 100 cd at v = 0, h = 90): (1) unrotated the lobe is at h = 90 (100 cd), 10 cd
// at h = 0 and 180, and between the planes the table is linear: h = 60 gives 10 + (60/90) 90 = 70 cd. (2) Turned by 30 degrees every value moves by exactly 30 degrees: the lobe (100 cd) is at h = 120, h = 90 now
// reads the old h = 60 (70 cd) and h = 60 reads the old h = 30 (40 cd). (3) A turn of -90 puts the lobe at h = 0, a turn of 90 puts it at 180, and a turn of 360 or -360 changes nothing (the lobe stays at 90).
// (4) The vertical angle is not changed by the turn: at v = 90 the table is 10 cd at every turn and angle. (5) A rotationally symmetric file (one horizontal angle) does not change under any turn (100 cd
// at v = 0 for turns of 0, 45, 170 and -300).
D8_EXTRA_TEST(Sq21OutscapePhotometricLightRotatesItsPatternAboutItsAxis) {
  const os::IesProfile p = os::ParseIesLm63("IESNA:LM-63-2002\nTILT=NONE\n1 -1 1 2 5 1 2 0 0 0\n1 1 50\n0 90\n0 90 180 270 360\n10 10\n100 10\n10 10\n10 10\n10 10\n");
  Chk(p.ok && p.hAngles.size() == 5 && p.candela.size() == 10, "the table parses");
  auto at = [&](double v, double h, double rot) { return os::IesCandelaRotated(p, v, h, rot); };
  Chk(Near(at(0, 90, 0), 100.0) && Near(at(0, 0, 0), 10.0) && Near(at(0, 180, 0), 10.0) && Near(at(0, 60, 0), 70.0), "unrotated: lobe 100 cd at h = 90, 10 cd at 0 and 180, 70 cd at 60");
  Chk(Near(at(0, 120, 30), 100.0) && Near(at(0, 90, 30), 70.0) && Near(at(0, 60, 30), 40.0) && Near(at(0, 150, 30), 70.0), "turned by 30 degrees: the lobe is at h = 120, h = 90 reads 70, h = 60 reads 40, h = 150 reads 70");
  Chk(Near(at(0, 90, 30), 70.0) && !Near(at(0, 90, 30), at(0, 90, 0)), "the turn moves the pattern: h = 90 is no longer the lobe");
  Chk(Near(at(0, 0, -90), 100.0) && Near(at(0, 180, 90), 100.0) && Near(at(0, 90, 90), 10.0) && Near(at(0, 90, -90), 10.0), "a turn of -90 puts the lobe at h = 0, a turn of 90 puts it at 180");
  Chk(Near(at(0, 90, 360), 100.0) && Near(at(0, 90, -360), 100.0) && Near(at(0, 450, 0), 100.0), "a full turn changes nothing");
  for (double rot : {0.0, 30.0, 90.0, -45.0, 200.0})
    for (double h : {0.0, 45.0, 90.0, 135.0, 270.0}) Chk(Near(at(90, h, rot), 10.0), "v = 90 is 10 cd at turn " + S(rot) + " and h " + S(h));
  const os::IesProfile sym = os::ParseIesLm63("IESNA:LM-63-2002\nTILT=NONE\n1 -1 1 2 1 1 2 0 0 0\n1 1 50\n0 90\n0\n100 40\n");
  for (double rot : {0.0, 45.0, 170.0, -300.0}) Chk(Near(os::IesCandelaRotated(sym, 0.0, 33.0, rot), 100.0) && Near(os::IesCandelaRotated(sym, 90.0, 200.0, rot), 40.0), "a symmetric file is unchanged by a turn of " + S(rot));
}

// ---- D8-ENSCAPE-FOG-0011 ---------------------------------------------------------------------------------------------------
// Clauses (air colour (0.5, 0.6, 0.9), extinction sigma): (1) a white (1, 1, 1) and a black (0, 0, 0) target seen through d metres have the difference exp(-sigma d) in every channel (Beer-Lambert): sigma = 1e-4,
// d = 5000 gives 0.6065307, d = 0 gives 1; (2) a surface shifts toward the air colour: at d = ln 2 / sigma = 6931.472 m the colour is the mean of surface and air (surface (0.8, 0.2, 0.4) gives (0.65, 0.4, 0.65)),
// at a very great distance it is the air colour; (3) the colour is s t + a (1 - t) per channel with t = exp(-sigma d); distance 0 shows the surface, a negative distance counts as 0, sigma 0 (no air) shows the surface
// at any distance; (4) in clear air the extinction comes from the visibility V by Koschmieder (a black target keeps 2 percent contrast at V): sigma = ln 50 / V = 9.78006e-5 for V = 40 km; the contrast of the
// white-black pair falls to 0.02 at d = V, to 0.02^(1/4) = 0.3760603 at V/4 (10 km) and to exp(-sigma 1000) = 0.9068297 at 1 km (a loss of 9.3 percent even in clear air); the contrast falls steadily with the distance.
D8_EXTRA_TEST(Sq21OutscapeDistantObjectsLoseContrastAndShiftTowardTheAirColour) {
  const os::Rgb3 air{0.5, 0.6, 0.9}, white{1, 1, 1}, black{0, 0, 0};
  auto contrast = [&](double sigma, double d) {
    const os::Rgb3 w = os::FoggedRadiance(white, air, sigma, d), b = os::FoggedRadiance(black, air, sigma, d);
    return os::Rgb3{w.r - b.r, w.g - b.g, w.b - b.b};
  };
  const os::Rgb3 c0 = contrast(1e-4, 0.0), c5 = contrast(1e-4, 5000.0);
  Chk(c0.r == 1.0 && c0.g == 1.0 && c0.b == 1.0, "no distance: full contrast");
  Chk(Near(c5.r, 0.6065307, 1e-7) && Near(c5.g, std::exp(-0.5), 1e-12) && Near(c5.b, std::exp(-0.5), 1e-12), "5 km at sigma 1e-4: the contrast is exp(-0.5) = 0.6065307");
  const os::Rgb3 half = os::FoggedRadiance({0.8, 0.2, 0.4}, air, 1e-4, std::log(2.0) / 1e-4);
  Chk(Near(half.r, 0.65, 1e-12) && Near(half.g, 0.4, 1e-12) && Near(half.b, 0.65, 1e-12) && Near(std::log(2.0) / 1e-4, 6931.4718, 1e-3), "at ln 2 / sigma the colour is the mean of surface and air");
  const os::Rgb3 far = os::FoggedRadiance({0.8, 0.2, 0.4}, air, 1e-4, 1e9);
  Chk(far.r == 0.5 && far.g == 0.6 && far.b == 0.9, "at a very great distance only the air colour is left");
  const os::Rgb3 near0 = os::FoggedRadiance({0.8, 0.2, 0.4}, air, 1e-4, 0.0), neg = os::FoggedRadiance({0.8, 0.2, 0.4}, air, 1e-4, -50.0), none = os::FoggedRadiance({0.8, 0.2, 0.4}, air, 0.0, 12345.0);
  Chk(near0.r == 0.8 && near0.g == 0.2 && near0.b == 0.4 && neg.r == 0.8 && neg.g == 0.2 && none.r == 0.8 && none.b == 0.4, "distance 0, a negative distance and no air show the surface");
  const double t = std::exp(-2e-4 * 3000.0);
  const os::Rgb3 mid = os::FoggedRadiance({0.8, 0.2, 0.4}, air, 2e-4, 3000.0);
  Chk(Near(mid.r, 0.8 * t + 0.5 * (1.0 - t), 1e-12) && Near(mid.g, 0.2 * t + 0.6 * (1.0 - t), 1e-12) && Near(mid.b, 0.4 * t + 0.9 * (1.0 - t), 1e-12), "each channel is s t + a (1 - t)");
  const double sigma = os::ClearAirExtinction(40000.0);
  Chk(Near(sigma, 9.78006e-5, 1e-10) && Near(sigma, std::log(50.0) / 40000.0, 1e-18), "clear air with 40 km visibility has the extinction 9.78006e-5 per metre");
  Chk(Near(contrast(sigma, 40000.0).g, 0.02, 1e-12) && Near(contrast(sigma, 10000.0).g, 0.3760603, 1e-7) && Near(contrast(sigma, 1000.0).g, 0.9068297, 1e-7), "contrast 0.02 at the visibility, 0.3760603 at a quarter of it, 0.9068297 at 1 km");
  double prev = 2.0;
  for (double d : {0.0, 100.0, 1000.0, 5000.0, 20000.0, 80000.0}) {
    const double c = contrast(sigma, d).r;
    Chk(c < prev || d == 0.0, "the contrast falls with the distance " + S(d));
    prev = c;
  }
  Chk(contrast(sigma, 1000.0).r < 0.91 && contrast(sigma, 1000.0).r > 0.90, "even clear air costs about 9 percent of contrast in 1 km");
  Chk(Near(os::ClearAirExtinction(20000.0), 2.0 * sigma, 1e-18), "half the visibility, twice the extinction");
}

// ---- D8-ENSCAPE-FOG-0008 ---------------------------------------------------------------------------------------------------
// Clauses (fog sigma_s 0.02, sigma_t 0.05, g = 0.6, sun 1000 lx, a path of 100 m): the halo radiance at an angle theta from the sun is sigma_s HG(g, cos theta) E (1 - exp(-sigma_t L)) / sigma_t: 316.165 at 0 degrees,
// 268.918 at 10, 111.379 at 30, 12.7581 at 90 and 4.94008 at 180 (hand values from the Henyey-Greenstein formula); it falls steadily with the angle for g > 0 and the 0 to 90 degree ratio is 24.78 (0.7957747 / 0.0321116);
// it is the same left and right of the sun (theta and -theta, and 360 - theta); isotropic fog (g = 0) has no halo, the same at every angle (0.02 / (4 pi) x 1000 x 0.993262 / 0.05 = 31.6167); a fog that scatters
// backward (g = -0.5) is brightest away from the sun; no scattering, no sun or no path gives exactly 0.
D8_EXTRA_TEST(Sq21OutscapeFogHaloIsBrightestAtTheSunAndFallsWithTheAngle) {
  const os::FogMedium fog{0.02, 0.05, 0.6};
  struct Case { double deg, want; };
  const Case cases[] = {{0, 316.16513104139966}, {10, 268.918195969163}, {30, 111.3792561059924}, {90, 12.758087681175505}, {180, 4.940080172521866}};
  for (const Case& c : cases) {
    const double got = os::FogHaloRadiance(fog, 1000.0, 100.0, c.deg);
    Chk(Rel(got, c.want, 1e-12) && Rel(c.want, 0.02 * Hg(0.6, std::cos(c.deg * kPiT / 180.0)) * 1000.0 * (1.0 - std::exp(-5.0)) / 0.05, 1e-12), "the halo at " + S(c.deg) + " degrees is " + S(c.want) + " (got " + S(got) + ")");
  }
  double prev = 1e9;
  for (int deg = 0; deg <= 180; deg += 10) {
    const double h = os::FogHaloRadiance(fog, 1000.0, 100.0, deg);
    Chk(h < prev, "the halo falls with the angle at " + S(deg) + " degrees");
    prev = h;
  }
  Chk(Rel(os::FogHaloRadiance(fog, 1000.0, 100.0, 0.0) / os::FogHaloRadiance(fog, 1000.0, 100.0, 90.0), 24.78154555, 1e-8), "the 0 to 90 degree ratio is 24.78");
  Chk(Near(os::FogHaloRadiance(fog, 1000.0, 100.0, -30.0), os::FogHaloRadiance(fog, 1000.0, 100.0, 30.0), 1e-9) && Near(os::FogHaloRadiance(fog, 1000.0, 100.0, 330.0), os::FogHaloRadiance(fog, 1000.0, 100.0, 30.0), 1e-9), "the halo is the same on both sides of the sun");
  const os::FogMedium iso{0.02, 0.05, 0.0};
  for (double deg : {0.0, 45.0, 90.0, 180.0}) Chk(Rel(os::FogHaloRadiance(iso, 1000.0, 100.0, deg), 0.02 / (4.0 * kPiT) * 1000.0 * (1.0 - std::exp(-5.0)) / 0.05, 1e-12), "isotropic fog: no halo at " + S(deg) + " degrees");
  const os::FogMedium back{0.02, 0.05, -0.5};
  Chk(os::FogHaloRadiance(back, 1000.0, 100.0, 180.0) > os::FogHaloRadiance(back, 1000.0, 100.0, 90.0) && os::FogHaloRadiance(back, 1000.0, 100.0, 90.0) > os::FogHaloRadiance(back, 1000.0, 100.0, 0.0), "backward scattering fog is brightest away from the sun");
  Chk(os::FogHaloRadiance({0.0, 0.05, 0.6}, 1000.0, 100.0, 0.0) == 0.0 && os::FogHaloRadiance(fog, 0.0, 100.0, 0.0) == 0.0 && os::FogHaloRadiance(fog, 1000.0, 0.0, 0.0) == 0.0 && os::FogHaloRadiance({0.02, 0.0, 0.6}, 1000.0, 100.0, 0.0) == 0.0, "no scattering, no sun, no path or no extinction gives 0");
  Chk(os::FogHaloRadiance(fog, -1000.0, 100.0, 30.0) == 0.0 && os::FogHaloRadiance(fog, 1000.0, -100.0, 30.0) == 0.0, "a negative illuminance or path gives 0, not a negative radiance");
  Chk(Near(os::FogHaloRadiance(fog, 2000.0, 100.0, 30.0), 2.0 * os::FogHaloRadiance(fog, 1000.0, 100.0, 30.0), 1e-9), "the halo is proportional to the sun illuminance");
  Chk(os::FogHaloRadiance(fog, 1000.0, 10.0, 30.0) < os::FogHaloRadiance(fog, 1000.0, 100.0, 30.0) && Rel(os::FogHaloRadiance(fog, 1000.0, 10.0, 30.0), 0.02 * Hg(0.6, std::cos(30.0 * kPiT / 180.0)) * 1000.0 * (1.0 - std::exp(-0.5)) / 0.05, 1e-12), "a shorter path gives a dimmer halo by the transmittance integral");
}
