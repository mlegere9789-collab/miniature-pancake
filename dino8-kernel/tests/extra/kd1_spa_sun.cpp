// KD1 defect 6 (Register D8-FORMA-ANALYSIS-0001, acceptance entry T-FORMA-ANALYSIS-0001-FULLSCOPE): the sun position to 0.0005 degree.
//
// The kernel's sun position was the NOAA / Meeus low-order series (about 0.003 degree, measured 0.0023 degree off in azimuth at the sample below). It is now the
// full algorithm of Reda and Andreas (2004), "Solar position algorithm for solar radiation applications", Solar Energy 76(5), 577-589 (NREL/TP-560-34302):
// VSOP87 periodic terms for the Earth, IAU 1980 nutation, aberration, apparent sidereal time, topocentric parallax. The expected values below are published or
// defined, never read back from the code:
//
//  1. Reda and Andreas (2004), the worked example of the report: 2003-10-17 12:30:30 local time (UT-7, so 19:30:30 UT), latitude 39.742476, longitude
//     -105.1786, elevation 1830.14 m, delta T = 67 s. Published: Julian day 2452930.312847; heliocentric longitude L = 24.0182616917 deg, latitude
//     B = -0.0001011219 deg, radius R = 0.9965422974 AU; nutation in longitude -0.00399840 deg and in obliquity 0.00166657 deg; true obliquity 23.440465 deg;
//     aberration -0.005711360 deg; apparent longitude 204.0085519 deg; apparent sidereal time at Greenwich 318.5119 deg; geocentric right ascension
//     202.22741 deg and declination -9.31434 deg; observer hour angle 11.10590 deg; topocentric right ascension 202.22704, declination -9.316179, hour angle
//     11.10627; topocentric elevation before refraction 39.872046 (zenith 50.127954); azimuth 194.340241 (eastward from north). The row's tolerance is 0.0005 deg
//     on zenith and azimuth. (The nutation series here is cut after 35 of its 63 terms: Delta psi differs from the published value by 5e-7 deg = 0.002 arcsecond,
//     which is why that line is checked at 1e-5 deg, not at the published digit.)
//  2. The four seasons of 2007 and the March equinox of 2000 as the U.S. Naval Observatory's "Earth's Seasons" table gives them, to the minute: March 20 2000
//     07:35 UT, March 21 2007 00:07, June 21 2007 18:06, September 23 2007 09:51, December 22 2007 06:08 (all UT). An equinox or solstice is DEFINED by the
//     sun's apparent ecliptic longitude being 0, 90, 180 or 270 degrees, so at the listed minute the longitude must be within the rounding of the table (half a
//     minute of the sun's motion 0.0411 deg/h = 0.00034 deg) of that value; at an equinox the declination is |delta| = sin^-1(sin(eps) sin(lambda)) <= 0.00014
//     deg, and at a solstice it is +-23.44 (the true obliquity).
//  3. Meeus (1998), Astronomical Algorithms 2nd ed., Example 25.a (his low-accuracy method, stated accuracy 0.01 deg): 1992 October 13, 0h TD:
//     apparent longitude 199.90895 deg, apparent right ascension 198.38083, declination -7.78507, distance 0.99766 AU. The full algorithm must agree within the
//     0.01 deg of that method (and is not expected to equal it: measured 0.003 deg).
#include <cmath>
#include <cstdio>
#include <string>

#include "dino8/kernel/forma_solar.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::forma;

bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }
double Ang(double a, double b) {  // smallest absolute difference of two angles in degrees
  double d = std::fmod(std::fabs(a - b), 360.0);
  return d > 180.0 ? 360.0 - d : d;
}
std::string F(const char* what, double v) {
  char buf[256];
  std::snprintf(buf, sizeof buf, "%s (%.9g)", what, v);
  return buf;
}
}  // namespace

D8_EXTRA_TEST(Kd1SpaSunMatchesTheReportedWorkedExample) {
  SpaDetail d;
  const double jd = JulianDay(2003, 10, 17, 19.0 + 30.0 / 60.0 + 30.0 / 3600.0);
  const SunPos p = SunPositionSpa(39.742476, -105.1786, jd, 67.0, 1830.14, &d);
  d8test::Check(Near(d.jd, 2452930.312847, 1e-6), F("Julian day 2452930.312847", d.jd - 2452930.312847).c_str());
  d8test::Check(Near(d.heliocentricLongitudeDeg, 24.0182616917, 1e-8), F("heliocentric longitude 24.0182616917", d.heliocentricLongitudeDeg - 24.0182616917).c_str());
  d8test::Check(Near(d.heliocentricLatitudeDeg, -0.0001011219, 1e-8), F("heliocentric latitude -0.0001011219", d.heliocentricLatitudeDeg + 0.0001011219).c_str());
  d8test::Check(Near(d.radiusAu, 0.9965422974, 1e-8), F("radius vector 0.9965422974 AU", d.radiusAu - 0.9965422974).c_str());
  d8test::Check(Near(d.nutationLongitudeDeg, -0.00399840, 1e-5) && Near(d.nutationObliquityDeg, 0.00166657, 1e-5),
                F("nutation -0.00399840 and 0.00166657 (cut series: 1e-5)", d.nutationLongitudeDeg + 0.00399840).c_str());
  d8test::Check(Near(d.trueObliquityDeg, 23.440465, 1e-5), F("true obliquity 23.440465", d.trueObliquityDeg - 23.440465).c_str());
  d8test::Check(Near(d.aberrationDeg, -0.005711360, 1e-8), F("aberration -0.005711360", d.aberrationDeg + 0.005711360).c_str());
  d8test::Check(Near(d.apparentLongitudeDeg, 204.0085519, 1e-5), F("apparent longitude 204.0085519", d.apparentLongitudeDeg - 204.0085519).c_str());
  d8test::Check(Near(d.apparentSiderealDeg, 318.5119, 1e-3), F("apparent sidereal time 318.5119", d.apparentSiderealDeg - 318.5119).c_str());
  d8test::Check(Near(d.rightAscensionDeg, 202.22741, 1e-4) && Near(d.declinationDeg, -9.31434, 1e-4),
                F("geocentric right ascension 202.22741 and declination -9.31434", d.rightAscensionDeg - 202.22741).c_str());
  d8test::Check(Near(d.hourAngleDeg, 11.10590, 1e-4), F("hour angle 11.10590", d.hourAngleDeg - 11.10590).c_str());
  d8test::Check(Near(d.topocentricRightAscensionDeg, 202.22704, 1e-4) && Near(d.topocentricDeclinationDeg, -9.316179, 1e-4) && Near(d.topocentricHourAngleDeg, 11.10627, 1e-4),
                F("topocentric right ascension 202.22704, declination -9.316179, hour angle 11.10627", d.topocentricDeclinationDeg + 9.316179).c_str());
  const double zen = 90.0 - p.elevationDeg;
  d8test::Check(Near(zen, 50.127954, 0.0005), F("unrefracted zenith 50.127954 within the row's 0.0005 degree", zen - 50.127954).c_str());
  d8test::Check(Near(p.azimuthDeg, 194.340241, 0.0005), F("azimuth 194.340241 within the row's 0.0005 degree", p.azimuthDeg - 194.340241).c_str());
  d8test::Check(Near(zen, 50.127954, 1e-5) && Near(p.azimuthDeg, 194.340241, 1e-5), "the published digits are reproduced to 1e-5 degree");
  // the refracted zenith of the report, 50.111622, through the kernel's refraction formula (0.016332 at 820 mbar and 11 C)
  d8test::Check(Near(90.0 - (p.elevationDeg + RefractionDeg(p.elevationDeg, 820.0, 11.0)), 50.111622, 0.0005), "refracted zenith 50.111622 within 0.0005 degree");
  // the default entry point is the same algorithm (delta T estimated for the date: a few seconds of difference moves the sun by 1e-5 degree)
  const SunPos q = SunPositionAt(39.742476, -105.1786, jd);
  d8test::Check(Near(q.azimuthDeg, p.azimuthDeg, 0.0005) && Near(q.elevationDeg, p.elevationDeg, 0.0005), "SunPositionAt() is the same algorithm");
}

D8_EXTRA_TEST(Kd1SpaSunApparentLongitudeAtTheEquinoxesAndSolsticesOfTheAlmanac) {
  struct Ev { int y, m, d; double h, lambda; };
  const Ev evs[] = {{2000, 3, 20, 7 + 35 / 60.0, 0},   {2007, 3, 21, 0 + 7 / 60.0, 0},   {2007, 6, 21, 18 + 6 / 60.0, 90},
                    {2007, 9, 23, 9 + 51 / 60.0, 180}, {2007, 12, 22, 6 + 8 / 60.0, 270}};
  double worst = 0.0, worstDecl = 0.0;
  for (const Ev& e : evs) {
    SpaDetail d;
    SunPositionSpa(0.0, 0.0, JulianDay(e.y, e.m, e.d, e.h), -1e300, 0.0, &d);
    worst = std::max(worst, Ang(d.apparentLongitudeDeg, e.lambda));
    const bool equinox = e.lambda == 0 || e.lambda == 180;
    worstDecl = std::max(worstDecl, equinox ? std::fabs(d.declinationDeg) : std::fabs(std::fabs(d.declinationDeg) - d.trueObliquityDeg));
  }
  d8test::Check(worst < 0.0004, F("apparent longitude at the five listed minutes within the 0.00034 degree rounding of the table", worst).c_str());
  d8test::Check(worstDecl < 0.0004, F("declination 0 at the equinoxes and the true obliquity at the solstices", worstDecl).c_str());
}

D8_EXTRA_TEST(Kd1SpaSunAgreesWithMeeusExample25a) {
  SpaDetail d;
  SunPositionSpa(0.0, 0.0, 2448908.5, 0.0, 0.0, &d);  // 1992 Oct 13, 0h TD (delta T 0: the example is in dynamical time, only the sidereal time would move)
  d8test::Check(Near(d.apparentLongitudeDeg, 199.90895, 0.01), F("apparent longitude 199.90895 within 0.01", d.apparentLongitudeDeg - 199.90895).c_str());
  d8test::Check(Near(d.rightAscensionDeg, 198.38083, 0.01), F("right ascension 198.38083 within 0.01", d.rightAscensionDeg - 198.38083).c_str());
  d8test::Check(Near(d.declinationDeg, -7.78507, 0.01), F("declination -7.78507 within 0.01", d.declinationDeg + 7.78507).c_str());
  d8test::Check(Near(d.radiusAu, 0.99766, 1e-4), F("distance 0.99766 AU", d.radiusAu - 0.99766).c_str());
}

D8_EXTRA_TEST(Kd1SpaDeltaTEstimateIsNearTheObservedValues) {
  // Observed delta T (IERS, U.S. Naval Observatory): about 63.8 s at 2000.0, 64.7 s at 2005.0 and 66.1 s at 2010.0; the fit is good to about a second
  // (the sun moves 1.1e-5 degree per second of delta T).
  d8test::Check(Near(spa_detail::DeltaTSeconds(2000.0), 63.8, 1.0) && Near(spa_detail::DeltaTSeconds(2005.0), 64.7, 1.0) && Near(spa_detail::DeltaTSeconds(2010.0), 66.1, 1.0),
                "delta T estimate within a second of the observed 63.8, 64.7 and 66.1 s");
}
