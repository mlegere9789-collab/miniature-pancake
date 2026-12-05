// Site-analysis solar and sky maths (Forma-style sun hours, shadows, sky view and daylight potential).
//
// Header-only, standard library only. Frame: x east, y north, z up (metres); azimuth is measured from north, clockwise.
//
//  * SunPosition: the solar position algorithm of Reda and Andreas (NREL/TP-560-34302, 2004): VSOP87 periodic terms for the Earth, nutation,
//    aberration, apparent sidereal time, topocentric parallax; stated uncertainty +-0.0003 degree (the NOAA equations this replaced are good
//    to about 0.01 degree). The elevation is geometric (no refraction).
//  * SunSamples: a study as a list of sun directions for a date or date range, a local-time window and a sampling rate.
//  * SunHoursAt: direct sun hours at a point (optionally with a surface normal) against triangle occluders.
//  * SkyFactor: sky visibility seen from a point: cosine-weighted (uniform sky, the sky view factor on a horizontal plane) or CIE
//    overcast sky (vertical sky component, VSC, on a vertical plane), by midpoint quadrature over elevation x azimuth patches.
//  * ShadowOfPrism: ground shadow of a vertical prism for one sun direction.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <stdexcept>
#include <vector>

namespace dino8 {
namespace kernel {
namespace forma {

constexpr double kPi = 3.14159265358979323846;
inline double Rad(double d) { return d * kPi / 180.0; }
inline double Deg(double r) { return r * 180.0 / kPi; }

struct V3 {
  double x = 0, y = 0, z = 0;
};
inline V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V3 operator*(V3 a, double s) { return {a.x * s, a.y * s, a.z * s}; }
inline double Dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 Cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline double Len(V3 a) { return std::sqrt(Dot(a, a)); }

struct P2 {
  double x = 0, y = 0;
};

// ------------------------------------------------------------------------------------------------------------------------------
// Calendar
// ------------------------------------------------------------------------------------------------------------------------------
// Days since 1970-01-01 of a proleptic Gregorian date (Hinnant's civil-days algorithm) and the inverse.
inline long DaysFromCivil(int y, int m, int d) {
  y -= m <= 2;
  const long era = (y >= 0 ? y : y - 399) / 400;
  const long yoe = y - era * 400;
  const long doy = (153L * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + doe - 719468;
}
inline void CivilFromDays(long z, int& y, int& m, int& d) {
  z += 719468;
  const long era = (z >= 0 ? z : z - 146096) / 146097;
  const long doe = z - era * 146097;
  const long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  const long yy = yoe + era * 400;
  const long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const long mp = (5 * doy + 2) / 153;
  d = static_cast<int>(doy - (153 * mp + 2) / 5 + 1);
  m = static_cast<int>(mp < 10 ? mp + 3 : mp - 9);
  y = static_cast<int>(yy + (m <= 2));
}

// Julian day number of a Gregorian date at `utcHours` (any real number of hours, also negative or above 24).
inline double JulianDay(int y, int m, int d, double utcHours) {
  return static_cast<double>(DaysFromCivil(y, m, d)) + 2440587.5 + utcHours / 24.0;
}

// ------------------------------------------------------------------------------------------------------------------------------
// Sun position (NOAA)
// ------------------------------------------------------------------------------------------------------------------------------
struct SunPos {
  double azimuthDeg = 0;        // from north, clockwise
  double elevationDeg = 0;      // geometric, above the horizon
  double declinationDeg = 0;
  double equationOfTimeMin = 0;
  V3 dir;                       // unit vector towards the sun, east / north / up
};

inline V3 DirFromAzEl(double azimuthDeg, double elevationDeg) {
  const double a = Rad(azimuthDeg), e = Rad(elevationDeg);
  return {std::cos(e) * std::sin(a), std::cos(e) * std::cos(a), std::sin(e)};
}

// ------------------------------------------------------------------------------------------------------------------------------
// The sun position algorithm of Reda and Andreas (2004), "Solar position algorithm for solar radiation applications", Solar Energy 76(5),
// 577-589 (NREL/TP-560-34302), uncertainty +-0.0003 degree for the years -2000 to 6000. Its steps:
//   1. Julian day, ephemeris day (JDE = JD + deltaT) and the millennium JME of the ephemeris time;
//   2. the heliocentric longitude L, latitude B and radius R of the Earth from the periodic terms of Bretagnon and Francou's VSOP87 theory (the
//      truncation of Meeus 1998, Astronomical Algorithms 2nd ed., Appendix III: 64 + 34 + 20 + 7 + 3 + 1 terms for L, 5 + 2 for B, 40 + 10 + 6 + 2 + 1 for R);
//   3. the geocentric longitude and latitude (L + 180 degrees, -B), the nutation in longitude and obliquity from the IAU 1980 series (Meeus Table 22.A),
//      the mean obliquity (Laskar 1986), the aberration -20.4898" / R and the apparent longitude;
//   4. the apparent sidereal time at Greenwich, the geocentric right ascension and declination, the local hour angle;
//   5. the topocentric correction for the observer's parallax (equatorial horizontal parallax 8.794" / R), and the topocentric zenith and azimuth.
// The nutation series is cut after its 35 largest terms (the 28 omitted ones are each below 0.0007", together below 0.003"); everything
// else is the published procedure. The elevation stays geometric (no refraction); RefractionDeg() below adds it.
// ------------------------------------------------------------------------------------------------------------------------------
namespace spa_detail {
struct Term {
  double a, b, c;
};
// Earth heliocentric longitude, in 1e-8 radian: sum over i of tau^i * sum of a cos(b + c tau), tau = JME.
inline const std::vector<std::vector<Term>>& EarthL() {
  static const std::vector<std::vector<Term>> t = {
      {{175347046, 0, 0}, {3341656, 4.6692568, 6283.07585}, {34894, 4.6261, 12566.1517}, {3497, 2.7441, 5753.3849}, {3418, 2.8289, 3.5231},
       {3136, 3.6277, 77713.7715}, {2676, 4.4181, 7860.4194}, {2343, 6.1352, 3930.2097}, {1324, 0.7425, 11506.7698}, {1273, 2.0371, 529.691},
       {1199, 1.1096, 1577.3435}, {990, 5.233, 5884.927}, {902, 2.045, 26.298}, {857, 3.508, 398.149}, {780, 1.179, 5223.694},
       {753, 2.533, 5507.553}, {505, 4.583, 18849.228}, {492, 4.205, 775.523}, {357, 2.92, 0.067}, {317, 5.849, 11790.629},
       {284, 1.899, 796.298}, {271, 0.315, 10977.079}, {243, 0.345, 5486.778}, {206, 4.806, 2544.314}, {205, 1.869, 5573.143},
       {202, 2.458, 6069.777}, {156, 0.833, 213.299}, {132, 3.411, 2942.463}, {126, 1.083, 20.775}, {115, 0.645, 0.98},
       {103, 0.636, 4694.003}, {102, 0.976, 15720.839}, {102, 4.267, 7.114}, {99, 6.21, 2146.17}, {98, 0.68, 155.42},
       {86, 5.98, 161000.69}, {85, 1.3, 6275.96}, {85, 3.67, 71430.7}, {80, 1.81, 17260.15}, {79, 3.04, 12036.46},
       {75, 1.76, 5088.63}, {74, 3.5, 3154.69}, {74, 4.68, 801.82}, {70, 0.83, 9437.76}, {62, 3.98, 8827.39},
       {61, 1.82, 7084.9}, {57, 2.78, 6286.6}, {56, 4.39, 14143.5}, {56, 3.47, 6279.55}, {52, 0.19, 12139.55},
       {52, 1.33, 1748.02}, {51, 0.28, 5856.48}, {49, 0.49, 1194.45}, {41, 5.37, 8429.24}, {41, 2.4, 19651.05},
       {39, 6.17, 10447.39}, {37, 6.04, 10213.29}, {37, 2.57, 1059.38}, {36, 1.71, 2352.87}, {36, 1.78, 6812.77},
       {33, 0.59, 17789.85}, {30, 0.44, 83996.85}, {30, 2.74, 1349.87}, {25, 3.16, 4690.48}},
      {{628331966747.0, 0, 0}, {206059, 2.678235, 6283.07585}, {4303, 2.6351, 12566.1517}, {425, 1.59, 3.523}, {119, 5.796, 26.298},
       {109, 2.966, 1577.344}, {93, 2.59, 18849.23}, {72, 1.14, 529.69}, {68, 1.87, 398.15}, {67, 4.41, 5507.55},
       {59, 2.89, 5223.69}, {56, 2.17, 155.42}, {45, 0.4, 796.3}, {36, 0.47, 775.52}, {29, 2.65, 7.11}, {21, 5.34, 0.98},
       {19, 1.85, 5486.78}, {19, 4.97, 213.3}, {17, 2.99, 6275.96}, {16, 0.03, 2544.31}, {16, 1.43, 2146.17}, {15, 1.21, 10977.08},
       {12, 2.83, 1748.02}, {12, 3.26, 5088.63}, {12, 5.27, 1194.45}, {12, 2.08, 4694.0}, {11, 0.77, 553.57}, {10, 1.3, 6286.6},
       {10, 4.24, 1349.87}, {9, 2.7, 242.73}, {9, 5.64, 951.72}, {8, 5.3, 2352.87}, {6, 2.65, 9437.76}, {6, 4.67, 4690.48}},
      {{52919, 0, 0}, {8720, 1.0721, 6283.0758}, {309, 0.867, 12566.152}, {27, 0.05, 3.52}, {16, 5.19, 26.3}, {16, 3.68, 155.42},
       {10, 0.76, 18849.23}, {9, 2.06, 77713.77}, {7, 0.83, 775.52}, {5, 4.66, 1577.34}, {4, 1.03, 7.11}, {4, 3.44, 5573.14},
       {3, 5.14, 796.3}, {3, 6.05, 5507.55}, {3, 1.19, 242.73}, {3, 6.12, 529.69}, {3, 0.31, 398.15}, {3, 2.28, 553.57},
       {2, 4.38, 5223.69}, {2, 3.75, 0.98}},
      {{289, 5.844, 6283.076}, {35, 0, 0}, {17, 5.49, 12566.15}, {3, 5.2, 155.42}, {1, 4.72, 3.52}, {1, 5.3, 18849.23}, {1, 5.97, 242.73}},
      {{114, 3.142, 0}, {8, 4.13, 6283.08}, {1, 3.84, 12566.15}},
      {{1, 3.14, 0}}};
  return t;
}
inline const std::vector<std::vector<Term>>& EarthB() {
  static const std::vector<std::vector<Term>> t = {
      {{280, 3.199, 84334.662}, {102, 5.422, 5507.553}, {80, 3.88, 5223.69}, {44, 3.7, 2352.87}, {32, 4.0, 1577.34}},
      {{9, 3.9, 5507.55}, {6, 1.73, 5223.69}}};
  return t;
}
inline const std::vector<std::vector<Term>>& EarthR() {
  static const std::vector<std::vector<Term>> t = {
      {{100013989, 0, 0}, {1670700, 3.0984635, 6283.07585}, {13956, 3.05525, 12566.1517}, {3084, 5.1985, 77713.7715},
       {1628, 1.1739, 5753.3849}, {1576, 2.8469, 7860.4194}, {925, 5.453, 11506.77}, {542, 4.564, 3930.21}, {472, 3.661, 5884.927},
       {346, 0.964, 5507.553}, {329, 5.9, 5223.694}, {307, 0.299, 5573.143}, {243, 4.273, 11790.629}, {212, 5.847, 1577.344},
       {186, 5.022, 10977.079}, {175, 3.012, 18849.228}, {110, 5.055, 5486.778}, {98, 0.89, 6069.78}, {86, 5.69, 15720.84},
       {86, 1.27, 161000.69}, {65, 0.27, 17260.15}, {63, 0.92, 529.69}, {57, 2.01, 83996.85}, {56, 5.24, 71430.7},
       {49, 3.25, 2544.31}, {47, 2.58, 775.52}, {45, 5.54, 9437.76}, {43, 6.01, 6275.96}, {39, 5.36, 4694.0}, {38, 2.39, 8827.39},
       {37, 0.83, 19651.05}, {37, 4.9, 12139.55}, {36, 1.67, 12036.46}, {35, 1.84, 2942.46}, {33, 0.24, 7084.9}, {32, 0.18, 5088.63},
       {32, 1.78, 398.15}, {28, 1.21, 6286.6}, {28, 1.9, 6279.55}, {26, 4.59, 10447.39}},
      {{103019, 1.10749, 6283.07585}, {1721, 1.0644, 12566.1517}, {702, 3.142, 0}, {32, 1.02, 18849.23}, {31, 2.84, 5507.55},
       {25, 1.32, 5223.69}, {18, 1.42, 1577.34}, {10, 5.91, 10977.08}, {9, 1.42, 6275.96}, {9, 0.27, 5486.78}},
      {{4359, 5.7846, 6283.0758}, {124, 5.579, 12566.152}, {12, 3.14, 0}, {9, 3.63, 77713.77}, {6, 1.87, 5573.14}, {3, 5.47, 18849.23}},
      {{145, 4.273, 6283.076}, {7, 3.92, 12566.15}},
      {{4, 2.56, 6283.08}}};
  return t;
}
inline double SeriesSum(const std::vector<std::vector<Term>>& table, double tau) {
  double total = 0, tp = 1;
  for (const std::vector<Term>& row : table) {
    double s = 0;
    for (const Term& t : row) s += t.a * std::cos(t.b + t.c * tau);
    total += s * tp;
    tp *= tau;
  }
  return total;  // in 1e-8 rad (or 1e-8 AU for R)
}
// IAU 1980 nutation (Meeus Table 22.A): multipliers of (D, M, M', F, Omega), then the sine coefficients of the longitude (a + b T) and the cosine
// coefficients of the obliquity (c + d T), in units of 0.0001 arcsecond.
struct NutRow {
  int d, m, mp, f, om;
  double a, b, c, e;
};
inline const std::vector<NutRow>& Nutation() {
  static const std::vector<NutRow> t = {
      {0, 0, 0, 0, 1, -171996, -174.2, 92025, 8.9}, {-2, 0, 0, 2, 2, -13187, -1.6, 5736, -3.1}, {0, 0, 0, 2, 2, -2274, -0.2, 977, -0.5},
      {0, 0, 0, 0, 2, 2062, 0.2, -895, 0.5},        {0, 1, 0, 0, 0, 1426, -3.4, 54, -0.1},      {0, 0, 1, 0, 0, 712, 0.1, -7, 0},
      {-2, 1, 0, 2, 2, -517, 1.2, 224, -0.6},       {0, 0, 0, 2, 1, -386, -0.4, 200, 0},        {0, 0, 1, 2, 2, -301, 0, 129, -0.1},
      {-2, -1, 0, 2, 2, 217, -0.5, -95, 0.3},       {-2, 0, 1, 0, 0, -158, 0, 0, 0},            {-2, 0, 0, 2, 1, 129, 0.1, -70, 0},
      {0, 0, -1, 2, 2, 123, 0, -53, 0},             {2, 0, 0, 0, 0, 63, 0, 0, 0},               {0, 0, 1, 0, 1, 63, 0.1, -33, 0},
      {2, 0, -1, 2, 2, -59, 0, 26, 0},              {0, 0, -1, 0, 1, -58, -0.1, 32, 0},         {0, 0, 1, 2, 1, -51, 0, 27, 0},
      {-2, 0, 2, 0, 0, 48, 0, 0, 0},                {0, 0, -2, 2, 1, 46, 0, -24, 0},            {2, 0, 0, 2, 2, -38, 0, 16, 0},
      {0, 0, 2, 2, 2, -31, 0, 13, 0},               {0, 0, 2, 0, 0, 29, 0, 0, 0},               {-2, 0, 1, 2, 2, 29, 0, -12, 0},
      {0, 0, 0, 2, 0, 26, 0, 0, 0},                 {-2, 0, 0, 2, 0, -22, 0, 0, 0},             {0, 0, -1, 2, 1, 21, 0, -10, 0},
      {0, 2, 0, 0, 0, 17, -0.1, 0, 0},              {2, 0, -1, 0, 1, 16, 0, -8, 0},             {-2, 2, 0, 2, 2, -16, 0.1, 7, 0},
      {0, 1, 0, 0, 1, -15, 0, 9, 0},                {-2, 0, 1, 0, 1, -13, 0, 7, 0},             {0, -1, 0, 0, 1, -12, 0, 6, 0},
      {0, 0, 2, -2, 0, 11, 0, 0, 0},                {2, 0, -1, 2, 1, -10, 0, 5, 0}};
  return t;
}
inline double Wrap360(double d) {
  d = std::fmod(d, 360.0);
  return d < 0 ? d + 360.0 : d;
}
// deltaT = TT - UT1 in seconds (Espenak and Meeus polynomial fits, NASA "Five Millennium Canon of Solar Eclipses"), for a decimal year.
inline double DeltaTSeconds(double year) {
  if (year >= 2050) { const double u = (year - 1820) / 100; return -20 + 32 * u * u - 0.5628 * (2150 - year); }
  if (year >= 2005) { const double t = year - 2000; return 62.92 + 0.32217 * t + 0.005589 * t * t; }
  if (year >= 1986) { const double t = year - 2000; return 63.86 + 0.3345 * t - 0.060374 * t * t + 0.0017275 * t * t * t + 0.000651814 * t * t * t * t + 0.00002373599 * t * t * t * t * t; }
  if (year >= 1961) { const double t = year - 1975; return 45.45 + 1.067 * t - t * t / 260.0 - t * t * t / 718.0; }
  if (year >= 1941) { const double t = year - 1950; return 29.07 + 0.407 * t - t * t / 233.0 + t * t * t / 2547.0; }
  if (year >= 1920) { const double t = year - 1920; return 21.20 + 0.84493 * t - 0.076100 * t * t + 0.0020936 * t * t * t; }
  if (year >= 1900) { const double t = year - 1900; return -2.79 + 1.494119 * t - 0.0598939 * t * t + 0.0061966 * t * t * t - 0.000197 * t * t * t * t; }
  const double u = (year - 1820) / 100;
  return -20 + 32 * u * u;
}
}  // namespace spa_detail

// The intermediate quantities of the algorithm, for tests and for callers that want the geocentric values.
struct SpaDetail {
  double jd = 0, jde = 0;
  double heliocentricLongitudeDeg = 0, heliocentricLatitudeDeg = 0, radiusAu = 0;
  double nutationLongitudeDeg = 0, nutationObliquityDeg = 0, trueObliquityDeg = 0;
  double aberrationDeg = 0, apparentLongitudeDeg = 0, apparentSiderealDeg = 0;
  double rightAscensionDeg = 0, declinationDeg = 0, hourAngleDeg = 0;
  double topocentricRightAscensionDeg = 0, topocentricDeclinationDeg = 0, topocentricHourAngleDeg = 0;
};

// latitude north positive, longitude east positive (degrees); julianDay the UT instant (UT1 taken as UTC); deltaTSeconds = TT - UT1 (negative: the
// built-in estimate for that date); elevationM the observer's height above sea level (it only enters the parallax, by 1e-5 degree per 3 km).
inline SunPos SunPositionSpa(double latDeg, double lonDeg, double julianDay, double deltaTSeconds = -1e300, double elevationM = 0.0, SpaDetail* detail = nullptr) {
  using namespace spa_detail;
  if (deltaTSeconds < -1e200) {
    int y, m, d;
    CivilFromDays(static_cast<long>(std::floor(julianDay - 2440587.5)), y, m, d);
    deltaTSeconds = DeltaTSeconds(y + (m - 0.5) / 12.0);
  }
  const double jd = julianDay, jde = jd + deltaTSeconds / 86400.0;
  const double jc = (jd - 2451545.0) / 36525.0, jce = (jde - 2451545.0) / 36525.0, jme = jce / 10.0;
  // heliocentric position of the Earth
  const double L = Wrap360(Deg(SeriesSum(EarthL(), jme) / 1e8));
  const double B = Deg(SeriesSum(EarthB(), jme) / 1e8);
  const double R = SeriesSum(EarthR(), jme) / 1e8;
  // geocentric
  const double theta = Wrap360(L + 180.0), beta = -B;
  // nutation: the five fundamental arguments (degrees), T = JCE
  const double T = jce;
  const double X0 = 297.85036 + 445267.111480 * T - 0.0019142 * T * T + T * T * T / 189474.0;
  const double X1 = 357.52772 + 35999.050340 * T - 0.0001603 * T * T - T * T * T / 300000.0;
  const double X2 = 134.96298 + 477198.867398 * T + 0.0086972 * T * T + T * T * T / 56250.0;
  const double X3 = 93.27191 + 483202.017538 * T - 0.0036825 * T * T + T * T * T / 327270.0;
  const double X4 = 125.04452 - 1934.136261 * T + 0.0020708 * T * T + T * T * T / 450000.0;
  double dpsi = 0, deps = 0;
  for (const NutRow& r : Nutation()) {
    const double arg = Rad(r.d * X0 + r.m * X1 + r.mp * X2 + r.f * X3 + r.om * X4);
    dpsi += (r.a + r.b * T) * std::sin(arg);
    deps += (r.c + r.e * T) * std::cos(arg);
  }
  dpsi /= 10000.0 * 3600.0;  // 0.0001 arcsecond -> degree
  deps /= 10000.0 * 3600.0;
  const double U = jme / 10.0;
  const double eps0 = 84381.448 + U * (-4680.93 + U * (-1.55 + U * (1999.25 + U * (-51.38 + U * (-249.67 + U * (-39.05 + U * (7.12 + U * (27.87 + U * (5.79 + U * 2.45)))))))));
  const double eps = eps0 / 3600.0 + deps;
  const double aberr = -20.4898 / (3600.0 * R);
  const double lambda = theta + dpsi + aberr;
  // apparent sidereal time at Greenwich
  const double nu0 = Wrap360(280.46061837 + 360.98564736629 * (jd - 2451545.0) + 0.000387933 * jc * jc - jc * jc * jc / 38710000.0);
  const double nu = nu0 + dpsi * std::cos(Rad(eps));
  const double lamR = Rad(lambda), epsR = Rad(eps), betR = Rad(beta);
  const double alpha = Wrap360(Deg(std::atan2(std::sin(lamR) * std::cos(epsR) - std::tan(betR) * std::sin(epsR), std::cos(lamR))));
  const double delta = Deg(std::asin(std::sin(betR) * std::cos(epsR) + std::cos(betR) * std::sin(epsR) * std::sin(lamR)));
  const double H = Wrap360(nu + lonDeg - alpha);
  // topocentric parallax
  const double xi = 8.794 / (3600.0 * R);
  const double lat = Rad(latDeg);
  const double u = std::atan(0.99664719 * std::tan(lat));
  const double xp = std::cos(u) + elevationM / 6378140.0 * std::cos(lat);
  const double yp = 0.99664719 * std::sin(u) + elevationM / 6378140.0 * std::sin(lat);
  const double xiR = Rad(xi), HR = Rad(H), dR = Rad(delta);
  const double dAlpha = std::atan2(-xp * std::sin(xiR) * std::sin(HR), std::cos(dR) - xp * std::sin(xiR) * std::cos(HR));
  const double dPrime = std::atan2((std::sin(dR) - yp * std::sin(xiR)) * std::cos(dAlpha), std::cos(dR) - xp * std::sin(xiR) * std::cos(HR));
  const double HPrime = HR - dAlpha;
  const double e0 = std::asin(std::sin(lat) * std::sin(dPrime) + std::cos(lat) * std::cos(dPrime) * std::cos(HPrime));
  // azimuth from north, clockwise: the astronomers' azimuth (from south, westward) plus 180 degrees
  const double gamma = Deg(std::atan2(std::sin(HPrime), std::cos(HPrime) * std::sin(lat) - std::tan(dPrime) * std::cos(lat)));
  const double az = Wrap360(gamma + 180.0);
  // equation of time (minutes): E = M - 0.0057183 - alpha + dpsi cos(eps), M the sun's mean longitude
  const double Mean = Wrap360(280.4664567 + 360007.6982779 * jme + 0.03032028 * jme * jme + jme * jme * jme / 49931.0 - jme * jme * jme * jme / 15300.0 -
                              jme * jme * jme * jme * jme / 2000000.0);
  double E = Mean - 0.0057183 - alpha + dpsi * std::cos(epsR);
  E = std::fmod(E, 360.0);
  if (E > 180.0) E -= 360.0;
  if (E < -180.0) E += 360.0;
  SunPos p;
  p.azimuthDeg = az;
  p.elevationDeg = Deg(e0);
  p.declinationDeg = delta;
  p.equationOfTimeMin = 4.0 * E;
  p.dir = DirFromAzEl(p.azimuthDeg, p.elevationDeg);
  if (detail) {
    detail->jd = jd; detail->jde = jde;
    detail->heliocentricLongitudeDeg = L; detail->heliocentricLatitudeDeg = B; detail->radiusAu = R;
    detail->nutationLongitudeDeg = dpsi; detail->nutationObliquityDeg = deps; detail->trueObliquityDeg = eps;
    detail->aberrationDeg = aberr; detail->apparentLongitudeDeg = lambda; detail->apparentSiderealDeg = nu;
    detail->rightAscensionDeg = alpha; detail->declinationDeg = delta; detail->hourAngleDeg = H;
    detail->topocentricRightAscensionDeg = Wrap360(alpha + Deg(dAlpha)); detail->topocentricDeclinationDeg = Deg(dPrime);
    detail->topocentricHourAngleDeg = Deg(HPrime);
  }
  return p;
}

// latitude north positive, longitude east positive (degrees); julianDay the UT instant. The sun position of Reda and Andreas (2004), see above:
// topocentric azimuth and geometric elevation, geocentric declination.
inline SunPos SunPositionAt(double latDeg, double lonDeg, double julianDay) { return SunPositionSpa(latDeg, lonDeg, julianDay); }

inline SunPos SunPosition(double latDeg, double lonDeg, int y, int m, int d, double utcHours) {
  return SunPositionAt(latDeg, lonDeg, JulianDay(y, m, d, utcHours));
}

// Local clock time -> sun position (tzHours: offset of local time from UTC, east positive).
inline SunPos SunPositionLocal(double latDeg, double lonDeg, double tzHours, int y, int m, int d, double localHours) {
  return SunPosition(latDeg, lonDeg, y, m, d, localHours - tzHours);
}

// Atmospheric refraction in degrees for a geometric (airless) elevation e0 in degrees, pressure in millibar and temperature in degrees
// Celsius: (P / 1010) (283 / (273 + T)) 1.02 / (60 tan(e0 + 10.3 / (e0 + 5.11))). Zero below the apparent horizon of the sun's centre
// (e0 < -0.83337 degree: the solar radius 0.26667 plus the horizon refraction 0.5667). The elevation of SunPositionAt stays geometric;
// add this to get the apparent elevation.
inline double RefractionDeg(double e0Deg, double pressureMb = 1010.0, double tempC = 10.0) {
  if (e0Deg < -0.83337) return 0.0;
  return (pressureMb / 1010.0) * (283.0 / (273.0 + tempC)) * 1.02 / (60.0 * std::tan(Rad(e0Deg + 10.3 / (e0Deg + 5.11))));
}

// ------------------------------------------------------------------------------------------------------------------------------
// Studies: sun samples for a date or date range and a local-time window
// ------------------------------------------------------------------------------------------------------------------------------
struct SunSample {
  int dayIndex = 0;          // 0 for the first date of the range
  double localHour = 0;      // centre of the sample slot
  V3 dir;
  double elevationDeg = 0;
};

struct SunStudy {
  double latDeg = 0, lonDeg = 0, tzHours = 0;
  int year = 2026;
  int month1 = 6, day1 = 21, month2 = 6, day2 = 21;   // inclusive range; equal = one date
  double startHour = 0, endHour = 24;                // local window [start, end)
  int samplesPerHour = 4;
};

// The named dates of the year (nominal: Mar 20, Jun 21, Sep 22, Dec 21).
enum class NamedDate { SpringEquinox, SummerSolstice, AutumnEquinox, WinterSolstice };
inline void NamedDateMonthDay(NamedDate n, int& month, int& day) {
  switch (n) {
    case NamedDate::SpringEquinox: month = 3; day = 20; break;
    case NamedDate::SummerSolstice: month = 6; day = 21; break;
    case NamedDate::AutumnEquinox: month = 9; day = 22; break;
    case NamedDate::WinterSolstice: month = 12; day = 21; break;
  }
}

inline int StudyDayCount(const SunStudy& s) {
  const long a = DaysFromCivil(s.year, s.month1, s.day1), b = DaysFromCivil(s.year, s.month2, s.day2);
  return b >= a ? static_cast<int>(b - a + 1) : 0;
}

// One sample per slot of 1/samplesPerHour hours inside the window, evaluated at the slot centre; slots with the sun below the horizon are
// kept (dir has z <= 0) so that daylight hours can be counted; exposure code skips them.
inline std::vector<SunSample> SunSamples(const SunStudy& s) {
  std::vector<SunSample> out;
  const int days = StudyDayCount(s);
  const int slots = static_cast<int>(std::floor((s.endHour - s.startHour) * s.samplesPerHour + 1e-9));
  const long d0 = DaysFromCivil(s.year, s.month1, s.day1);
  for (int di = 0; di < days; ++di) {
    int y, m, d;
    CivilFromDays(d0 + di, y, m, d);
    for (int k = 0; k < slots; ++k) {
      SunSample q;
      q.dayIndex = di;
      q.localHour = s.startHour + (k + 0.5) / s.samplesPerHour;
      const SunPos p = SunPositionLocal(s.latDeg, s.lonDeg, s.tzHours, y, m, d, q.localHour);
      q.dir = p.dir;
      q.elevationDeg = p.elevationDeg;
      out.push_back(q);
    }
  }
  return out;
}

// Hours of daylight (sun above the horizon) inside the study window, summed over the dates of the range.
inline double DaylightHours(const std::vector<SunSample>& samples, int samplesPerHour) {
  int n = 0;
  for (const auto& q : samples)
    if (q.elevationDeg > 0) ++n;
  return static_cast<double>(n) / samplesPerHour;
}

// ------------------------------------------------------------------------------------------------------------------------------
// Occluders: triangles, prisms
// ------------------------------------------------------------------------------------------------------------------------------
struct Tri {
  V3 a, b, c;
};

inline double PolygonArea2(const std::vector<P2>& p) {  // signed area, counter-clockwise positive (shoelace)
  double a = 0;
  for (size_t i = 0, n = p.size(); i < n; ++i) a += p[i].x * p[(i + 1) % n].y - p[(i + 1) % n].x * p[i].y;
  return a / 2.0;
}

// Ear-clipping triangulation of a simple polygon (any orientation); returns index triples of counter-clockwise triangles.
inline std::vector<std::array<int, 3>> TriangulateEarClip(const std::vector<P2>& poly) {
  std::vector<std::array<int, 3>> tris;
  const int n = static_cast<int>(poly.size());
  if (n < 3) return tris;
  std::vector<int> idx(n);
  for (int i = 0; i < n; ++i) idx[i] = i;
  if (PolygonArea2(poly) < 0) std::reverse(idx.begin(), idx.end());
  auto cross = [&](int a, int b, int c) {
    return (poly[b].x - poly[a].x) * (poly[c].y - poly[a].y) - (poly[b].y - poly[a].y) * (poly[c].x - poly[a].x);
  };
  int guard = 0;
  while (idx.size() > 3 && guard++ < 10000) {
    bool clipped = false;
    const int m = static_cast<int>(idx.size());
    for (int i = 0; i < m; ++i) {
      const int a = idx[(i + m - 1) % m], b = idx[i], c = idx[(i + 1) % m];
      if (cross(a, b, c) <= 1e-12) continue;
      bool inside = false;
      for (int j = 0; j < m && !inside; ++j) {
        const int p = idx[j];
        if (p == a || p == b || p == c) continue;
        if (cross(a, b, p) >= -1e-12 && cross(b, c, p) >= -1e-12 && cross(c, a, p) >= -1e-12) inside = true;
      }
      if (inside) continue;
      tris.push_back({a, b, c});
      idx.erase(idx.begin() + i);
      clipped = true;
      break;
    }
    if (!clipped) break;
  }
  if (idx.size() == 3) tris.push_back({idx[0], idx[1], idx[2]});
  return tris;
}

// Closed prism over a footprint between heights z0 and z1: side quads (two triangles each) and both caps.
inline std::vector<Tri> PrismTriangles(const std::vector<P2>& fp, double z0, double z1) {
  std::vector<Tri> out;
  const size_t n = fp.size();
  for (size_t i = 0; i < n; ++i) {
    const P2 &a = fp[i], &b = fp[(i + 1) % n];
    const V3 a0{a.x, a.y, z0}, b0{b.x, b.y, z0}, a1{a.x, a.y, z1}, b1{b.x, b.y, z1};
    out.push_back({a0, b0, b1});
    out.push_back({a0, b1, a1});
  }
  for (const auto& t : TriangulateEarClip(fp)) {
    out.push_back({{fp[t[0]].x, fp[t[0]].y, z1}, {fp[t[1]].x, fp[t[1]].y, z1}, {fp[t[2]].x, fp[t[2]].y, z1}});
    out.push_back({{fp[t[0]].x, fp[t[0]].y, z0}, {fp[t[1]].x, fp[t[1]].y, z0}, {fp[t[2]].x, fp[t[2]].y, z0}});
  }
  return out;
}

// Any hit along origin + t * dir, t > 0 (Moeller-Trumbore, edges and corners inclusive within 1e-12).
inline bool RayHitsAny(V3 o, V3 d, const std::vector<Tri>& tris) {
  for (const Tri& t : tris) {
    const V3 e1 = t.b - t.a, e2 = t.c - t.a;
    const V3 pv = Cross(d, e2);
    const double det = Dot(e1, pv);
    if (std::fabs(det) < 1e-14) continue;
    const double inv = 1.0 / det;
    const V3 tv = o - t.a;
    const double u = Dot(tv, pv) * inv;
    if (u < -1e-12 || u > 1.0 + 1e-12) continue;
    const V3 qv = Cross(tv, e1);
    const double v = Dot(d, qv) * inv;
    if (v < -1e-12 || u + v > 1.0 + 1e-12) continue;
    if (Dot(e2, qv) * inv > 1e-9) return true;
  }
  return false;
}

// ------------------------------------------------------------------------------------------------------------------------------
// Direct sun at a point or surface cell
// ------------------------------------------------------------------------------------------------------------------------------
// Lit samples at `p` with surface normal `n` (zero vector = a ground point that only needs the sun above the horizon and no occluder).
// A sample counts when the sun is above the horizon, faces the surface (n . dir > 0) and the ray from p towards the sun hits nothing.
inline int SunLitSamples(V3 p, V3 n, const std::vector<Tri>& occluders, const std::vector<SunSample>& samples) {
  int lit = 0;
  const bool hasN = Len(n) > 0;
  const V3 o = hasN ? p + n * 1e-6 : p + V3{0, 0, 1e-6};
  for (const SunSample& s : samples) {
    if (s.dir.z <= 0) continue;
    if (hasN && Dot(n, s.dir) <= 0) continue;
    if (RayHitsAny(o, s.dir, occluders)) continue;
    ++lit;
  }
  return lit;
}

struct SunHoursResult {
  double totalHours = 0;   // summed over all dates of the study
  double hoursPerDay = 0;  // total divided by the number of dates (the mean day)
};
inline SunHoursResult SunHoursAt(V3 p, V3 n, const std::vector<Tri>& occluders, const std::vector<SunSample>& samples, int samplesPerHour,
                                 int days) {
  SunHoursResult r;
  r.totalHours = static_cast<double>(SunLitSamples(p, n, occluders, samples)) / samplesPerHour;
  r.hoursPerDay = days > 0 ? r.totalHours / days : 0;
  return r;
}

// A cell of an analysed surface.
struct Cell {
  V3 center, normal;
  double area = 0;
  int surface = 0;
};

// nu x nv cells over the parallelogram origin + s u + t v (s, t in [0,1]); the normal is the unit vector along u x v.
inline std::vector<Cell> GridCells(V3 origin, V3 u, V3 v, int nu, int nv, int surfaceId) {
  std::vector<Cell> out;
  V3 n = Cross(u, v);
  const double len = Len(n);
  const double area = len / (nu * nv);
  n = n * (1.0 / len);
  for (int j = 0; j < nv; ++j)
    for (int i = 0; i < nu; ++i) {
      Cell c;
      c.center = origin + u * ((i + 0.5) / nu) + v * ((j + 0.5) / nv);
      c.normal = n;
      c.area = area;
      c.surface = surfaceId;
      out.push_back(c);
    }
  return out;
}

struct SurfaceStats {
  int surface = 0;
  int count = 0;
  double minV = 0, maxV = 0, meanV = 0;   // meanV is area weighted
  double area = 0;
};
inline std::vector<SurfaceStats> StatsBySurface(const std::vector<Cell>& cells, const std::vector<double>& values) {
  std::vector<SurfaceStats> out;
  for (size_t i = 0; i < cells.size(); ++i) {
    SurfaceStats* s = nullptr;
    for (auto& x : out)
      if (x.surface == cells[i].surface) s = &x;
    if (!s) {
      out.push_back({});
      s = &out.back();
      s->surface = cells[i].surface;
      s->minV = values[i];
      s->maxV = values[i];
    }
    s->count++;
    s->minV = std::min(s->minV, values[i]);
    s->maxV = std::max(s->maxV, values[i]);
    s->meanV += values[i] * cells[i].area;
    s->area += cells[i].area;
  }
  for (auto& s : out)
    if (s.area > 0) s.meanV /= s.area;
  return out;
}

// Legend: `bins` equal bins over [lo, hi]; a value below lo falls in bin 0, at or above hi in the last bin.
struct Legend {
  double lo = 0, hi = 1;
  int bins = 5;
  double Edge(int i) const { return lo + (hi - lo) * i / bins; }
  int BinOf(double v) const {
    if (hi <= lo) return 0;
    int b = static_cast<int>(std::floor((v - lo) / (hi - lo) * bins));
    return std::max(0, std::min(bins - 1, b));
  }
};

// Share of the total area whose value reaches `threshold` (value >= threshold counts).
inline double AreaShareAtLeast(const std::vector<Cell>& cells, const std::vector<double>& values, double threshold) {
  double pass = 0, all = 0;
  for (size_t i = 0; i < cells.size(); ++i) {
    all += cells[i].area;
    if (values[i] >= threshold) pass += cells[i].area;
  }
  return all > 0 ? pass / all : 0;
}

// ------------------------------------------------------------------------------------------------------------------------------
// Sky visibility
// ------------------------------------------------------------------------------------------------------------------------------
enum class SkyModel { Uniform, CieOvercast };

inline double SkyRelativeLuminance(SkyModel m, double elevationRad) {
  return m == SkyModel::Uniform ? 1.0 : (1.0 + 2.0 * std::sin(elevationRad)) / 3.0;
}

// Illuminance on a horizontal plane under the unobstructed sky, in units of the zenith luminance: pi (uniform) or 7 pi / 9 (CIE overcast).
inline double SkyHorizontalIlluminance(SkyModel m) { return m == SkyModel::Uniform ? kPi : 7.0 * kPi / 9.0; }

// Sky component at point p with surface normal n: illuminance from the visible sky over the unobstructed horizontal illuminance of the same
// sky. Horizontal plane + uniform sky = the sky view factor; vertical plane + CIE overcast = the vertical sky component as a fraction
// (times 100 for percent). Midpoint quadrature over nEl x nAz patches of the upper hemisphere with exact patch solid angles.
inline double SkyFactor(V3 p, V3 n, const std::vector<Tri>& occluders, SkyModel model, int nEl = 180, int nAz = 360) {
  const double dEl = (kPi / 2) / nEl, dAz = 2 * kPi / nAz;
  const V3 o = p + n * 1e-6;
  double sum = 0;
  for (int i = 0; i < nEl; ++i) {
    const double e1 = i * dEl, e2 = (i + 1) * dEl, em = (e1 + e2) / 2;
    const double dOmega = (std::sin(e2) - std::sin(e1)) * dAz;
    const double L = SkyRelativeLuminance(model, em);
    for (int j = 0; j < nAz; ++j) {
      const double az = (j + 0.5) * dAz;
      const V3 d{std::cos(em) * std::sin(az), std::cos(em) * std::cos(az), std::sin(em)};
      const double c = Dot(n, d);
      if (c <= 0) continue;
      if (RayHitsAny(o, d, occluders)) continue;
      sum += L * c * dOmega;
    }
  }
  return sum / SkyHorizontalIlluminance(model);
}

// ------------------------------------------------------------------------------------------------------------------------------
// Shadows
// ------------------------------------------------------------------------------------------------------------------------------
// Ground (z = 0) point where the ray from (x, y, z) towards the sun's opposite meets the ground. Requires dir.z > 0.
inline P2 ProjectToGround(V3 p, V3 sunDir) { return {p.x - p.z * sunDir.x / sunDir.z, p.y - p.z * sunDir.y / sunDir.z}; }

inline std::vector<P2> ConvexHull2(std::vector<P2> pts) {
  for (P2& q : pts) {   // snap to a 1e-9 grid so that coordinates equal up to rounding noise compare equal
    q.x = std::round(q.x * 1e9) / 1e9 + 0.0;
    q.y = std::round(q.y * 1e9) / 1e9 + 0.0;
  }
  std::sort(pts.begin(), pts.end(), [](const P2& a, const P2& b) { return a.x < b.x || (a.x == b.x && a.y < b.y); });
  pts.erase(std::unique(pts.begin(), pts.end(), [](const P2& a, const P2& b) { return a.x == b.x && a.y == b.y; }), pts.end());
  if (pts.size() < 3) return pts;
  std::vector<P2> h(2 * pts.size());
  size_t k = 0;
  auto cross = [](const P2& o, const P2& a, const P2& b) { return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x); };
  for (size_t i = 0; i < pts.size(); ++i) {
    while (k >= 2 && cross(h[k - 2], h[k - 1], pts[i]) <= 0) --k;
    h[k++] = pts[i];
  }
  for (size_t i = pts.size() - 1, t = k + 1; i > 0; --i) {
    while (k >= t && cross(h[k - 2], h[k - 1], pts[i - 1]) <= 0) --k;
    h[k++] = pts[i - 1];
  }
  h.resize(k - 1);
  return h;
}

// Outline of the ground shadow of a vertical prism (convex footprint, height `height`, base at z = 0) with the sun in direction sunDir:
// the convex hull of the footprint and of the footprint projected from the roof. Empty when the sun is not above the horizon.
inline std::vector<P2> ShadowOfPrism(const std::vector<P2>& footprint, double height, V3 sunDir) {
  if (sunDir.z <= 0) return {};
  std::vector<P2> pts = footprint;
  for (const P2& q : footprint) pts.push_back(ProjectToGround({q.x, q.y, height}, sunDir));
  return ConvexHull2(pts);
}

// ------------------------------------------------------------------------------------------------------------------------------
// Guidance levels
// ------------------------------------------------------------------------------------------------------------------------------
// Values (for example vertical sky component in percent) against a selectable minimum level: a value passes when it is at least the level.
struct GuidanceReport {
  int pass = 0, fail = 0;
  double passShare = 0;
  std::vector<int> failing;   // indices of the values below the level
};
inline GuidanceReport GuidanceCheck(const std::vector<double>& values, double level) {
  GuidanceReport r;
  for (size_t i = 0; i < values.size(); ++i) {
    if (values[i] >= level) {
      ++r.pass;
    } else {
      ++r.fail;
      r.failing.push_back(static_cast<int>(i));
    }
  }
  if (!values.empty()) r.passShare = static_cast<double>(r.pass) / values.size();
  return r;
}

// The two-part daylight guideline of the BRE 209 note: a point of the proposed development passes when its value is at least `level` (the absolute test above)
// OR is at least `ratio` times the value the same point has before the development (the reduction test; 0.8 in the note). `existing` holds the values before, one
// per point. A point with an existing value of 0 passes the reduction test with any value of at least 0. Throws std::invalid_argument when the two lists have
// different sizes or `ratio` is outside [0, 1].
inline GuidanceReport GuidanceCheckWithReduction(const std::vector<double>& proposed, const std::vector<double>& existing, double level, double ratio) {
  if (proposed.size() != existing.size()) throw std::invalid_argument("GuidanceCheckWithReduction: one existing value per proposed value is needed");
  if (!(ratio >= 0.0 && ratio <= 1.0)) throw std::invalid_argument("GuidanceCheckWithReduction: the ratio must be in [0, 1]");
  GuidanceReport r;
  for (size_t i = 0; i < proposed.size(); ++i) {
    if (proposed[i] >= level || proposed[i] >= ratio * existing[i]) {
      ++r.pass;
    } else {
      ++r.fail;
      r.failing.push_back(static_cast<int>(i));
    }
  }
  if (!proposed.empty()) r.passShare = static_cast<double>(r.pass) / proposed.size();
  return r;
}

}  // namespace forma
}  // namespace kernel
}  // namespace dino8
