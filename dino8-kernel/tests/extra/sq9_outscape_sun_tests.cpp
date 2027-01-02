// SQ9 outscape: sun setting tests for the Register rows D8-ENSCAPE-SKY-0006 (time of day), -0007 (date), -0008 (latitude, longitude, zone),
// -0009 (north direction), -0010 (daylight saving) and D8-ARCHICAD-VIZ-0020 (sun setting kept with each gallery camera). Functions under test:
// SunDirection, SunPositionOf, SerializeGallery and ParseGallery in dino8/kernel/outscape_sunpath.h. The oracle for the sun position is a SEPARATE
// model written in this file: the Fourier series of Spencer (1971) for the solar declination and the equation of time, and the spherical
// astronomy of the hour angle (sin h = sin(lat) sin(dec) + cos(lat) cos(dec) cos(H)); the code under test uses the longer series of Meeus.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "dino8/kernel/outscape_sunpath.h"
#include "test_registry.h"

namespace {

namespace os = dino8::kernel::outscape;
constexpr double kPi = 3.14159265358979323846;
constexpr double kDeg = kPi / 180.0;

bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }
void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }

int DayOfYear(int y, int m, int d) {
  static const int cum[12] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};
  const bool leap = (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
  return cum[m - 1] + d + (leap && m > 2 ? 1 : 0);
}

struct Ref { double decDeg, eotMin, elevDeg, azDeg; };

// Spencer (1971): Gamma = 2 pi (N - 1 + (UT hour - 12) / 24) / 365 (the fractional day matters near the equinoxes, where the declination changes
// 0.4 degrees a day); declination in radians and equation of time in minutes.
Ref RefSun(int y, int m, int d, double clock, double tzTotal, double lat, double lon) {
  const int n = DayOfYear(y, m, d);
  const double g = 2.0 * kPi * (n - 1 + (clock - tzTotal - 12.0) / 24.0) / 365.0;
  const double dec = 0.006918 - 0.399912 * std::cos(g) + 0.070257 * std::sin(g) - 0.006758 * std::cos(2 * g) + 0.000907 * std::sin(2 * g) -
                     0.002697 * std::cos(3 * g) + 0.00148 * std::sin(3 * g);
  const double eot = 229.18 * (0.000075 + 0.001868 * std::cos(g) - 0.032077 * std::sin(g) - 0.014615 * std::cos(2 * g) - 0.040849 * std::sin(2 * g));
  const double solar = clock - tzTotal + lon / 15.0 + eot / 60.0;
  const double h = 15.0 * (solar - 12.0) * kDeg;
  const double phi = lat * kDeg;
  const double sinEl = std::sin(phi) * std::sin(dec) + std::cos(phi) * std::cos(dec) * std::cos(h);
  const double el = std::asin(std::max(-1.0, std::min(1.0, sinEl)));
  // azimuth clockwise from north: atan2(sin H, cos H sin(phi) - tan(dec) cos(phi)) measured from south, then + 180
  const double aSouth = std::atan2(std::sin(h), std::cos(h) * std::sin(phi) - std::tan(dec) * std::cos(phi));
  double az = std::fmod(aSouth / kDeg + 180.0 + 720.0, 360.0);
  return {dec / kDeg, eot, el / kDeg, az};
}

os::Pt3 DirOf(double elDeg, double azDeg) {
  return {std::sin(azDeg * kDeg) * std::cos(elDeg * kDeg), std::cos(azDeg * kDeg) * std::cos(elDeg * kDeg), std::sin(elDeg * kDeg)};
}
double AngleBetweenDeg(const os::Pt3& a, const os::Pt3& b) {
  const double c = std::max(-1.0, std::min(1.0, (a.x * b.x + a.y * b.y + a.z * b.z)));
  return std::acos(c) / kDeg;
}

os::SunSetting Setting(int y, int m, int d, double clock, double tz, bool dst, double lat, double lon, double north = 0.0) {
  os::SunSetting s;
  s.year = y; s.month = m; s.day = d; s.clockHours = clock; s.utcOffsetHours = tz; s.daylightSaving = dst; s.latDeg = lat; s.lonDeg = lon; s.northAngleDeg = north;
  return s;
}

}  // namespace

// Place, date and time. Clauses: the sun direction follows the independent Spencer model within 0.8 degrees (Spencer is a mean over the leap cycle and is
// up to 0.45 degrees off in a given year near the equinoxes, 15 degrees of hour angle per hour dwarfs that) for many places, dates and clock times
// (so latitude, longitude, zone and date all drive it); noon elevation is 90 - |lat - declination| and moves one degree per degree of latitude;
// the time of the highest sun follows 12 - (lon - 15 tz) / 15 - E / 60; the sun rises and sets at the hour angle cos H0 = -tan(lat) tan(dec);
// seasons order the noon heights; sunrise azimuth follows cos A = sin(dec) / cos(lat).
D8_EXTRA_TEST(Sq9OutscapeSunPathFollowsPlaceDateAndClock) {
  struct Sc { int y, m, d; double clock, tz, lat, lon; };
  const Sc scenes[] = {
      {2026, 6, 21, 12.0, 0.0, 51.5, 0.0},    {2026, 6, 21, 9.0, 1.0, 48.2, 16.4},   {2026, 12, 21, 12.0, 1.0, 48.2, 16.4}, {2026, 3, 20, 10.5, -5.0, 40.7, -74.0},
      {2026, 9, 22, 15.25, -8.0, 37.8, -122.4}, {2026, 1, 15, 7.5, 9.0, 35.7, 139.7},  {2026, 7, 4, 17.75, 10.0, -33.9, 151.2}, {2026, 12, 21, 11.0, 2.0, -26.2, 28.0},
      {2024, 2, 29, 14.0, 0.0, 0.0, 0.0},     {2026, 11, 3, 13.3, 5.5, 28.6, 77.2},   {2026, 5, 10, 6.0, 3.0, 55.75, 37.6},  {2028, 8, 31, 16.5, -3.0, -23.5, -46.6},
      {2026, 4, 8, 12.0, 12.0, -41.3, 174.8}, {2026, 10, 30, 10.0, -7.0, 64.1, -21.9}, {2027, 6, 21, 23.5, 0.0, 78.2, 15.6},   {2026, 2, 2, 12.5, 8.0, 1.35, 103.8},
  };
  double worst = 0.0;
  for (const Sc& s : scenes) {
    const Ref r = RefSun(s.y, s.m, s.d, s.clock, s.tz, s.lat, s.lon);
    const os::Pt3 got = os::SunDirection(Setting(s.y, s.m, s.d, s.clock, s.tz, false, s.lat, s.lon));
    const double err = AngleBetweenDeg(got, DirOf(r.elevDeg, r.azDeg));
    worst = std::max(worst, err);
    char b[160];
    std::snprintf(b, sizeof b, "%d-%02d-%02d %05.2f tz %.1f lat %.2f lon %.2f: sun within 0.8 degrees of the Spencer model (error %.3f, elevation %.2f)", s.y, s.m, s.d, s.clock, s.tz, s.lat, s.lon, err, r.elevDeg);
    Chk(err < 0.8, b);
  }
  Chk(worst < 0.8, "worst of 16 scenes " + std::to_string(worst) + " degrees");
  // Noon (highest sun) elevation 90 - |lat - dec| by a scan of the clock every minute, the declination from Spencer.
  auto noon = [&](int y, int m, int d, double tz, double lat, double lon, double* atClock) {
    double best = -90.0, bestT = 0.0;
    for (int minute = 0; minute < 1440; ++minute) {
      const double clock = minute / 60.0;
      const double el = os::SunPositionOf(Setting(y, m, d, clock, tz, false, lat, lon)).elevationDeg;
      if (el > best) { best = el; bestT = clock; }
    }
    *atClock = bestT;
    return best;
  };
  double tJune = 0, tDec = 0, tEq = 0;
  const double eJune = noon(2026, 6, 21, 0.0, 50.0, 0.0, &tJune), eDec = noon(2026, 12, 21, 0.0, 50.0, 0.0, &tDec), eEq = noon(2026, 3, 20, 0.0, 50.0, 0.0, &tEq);
  const double decJune = RefSun(2026, 6, 21, 12, 0, 50, 0).decDeg, decDec = RefSun(2026, 12, 21, 12, 0, 50, 0).decDeg, decEq = RefSun(2026, 3, 20, 12, 0, 50, 0).decDeg;
  Chk(Near(eJune, 90.0 - std::fabs(50.0 - decJune), 0.6) && Near(eDec, 90.0 - std::fabs(50.0 - decDec), 0.6) && Near(eEq, 90.0 - std::fabs(50.0 - decEq), 0.6),
      "noon elevation at 50 N is 90 - |lat - declination| in June (63.4), December (16.6) and at the equinox (40)");
  Chk(eJune > eEq + 15.0 && eEq > eDec + 15.0, "the seasons order the noon heights: June above March above December by more than 15 degrees");
  Chk(Near(eJune, 63.4, 0.3) && Near(eDec, 16.6, 0.3), "the solstice noons are 63.4 and 16.6 degrees at 50 N");
  // Latitude: one degree north moves the noon sun one degree lower (sun in the south), and one degree south one degree higher.
  double tmp;
  const double e51 = noon(2026, 6, 21, 0.0, 51.0, 0.0, &tmp), e49 = noon(2026, 6, 21, 0.0, 49.0, 0.0, &tmp);
  Chk(Near(eJune - e51, 1.0, 0.05) && Near(e49 - eJune, 1.0, 0.05), "one degree of latitude moves the noon sun one degree");
  // Longitude and zone: the highest sun is at 12 - (lon - 15 tz) / 15 - E / 60 (E the equation of time of Spencer, minutes).
  struct Site { double tz, lon; };
  for (const Site& si : {Site{0.0, 0.0}, Site{0.0, 15.0}, Site{1.0, 15.0}, Site{1.0, 30.0}, Site{-5.0, -80.0}, Site{2.0, 10.0}}) {
    double t = 0.0;
    noon(2026, 9, 22, si.tz, 45.0, si.lon, &t);
    const double eot = RefSun(2026, 9, 22, 12, si.tz, 45.0, si.lon).eotMin;
    const double want = 12.0 - (si.lon - 15.0 * si.tz) / 15.0 - eot / 60.0;
    Chk(Near(t, want, 2.5 / 60.0), "highest sun for zone " + std::to_string(si.tz) + " lon " + std::to_string(si.lon) + " at the expected clock time " + std::to_string(want));
  }
  // 15 degrees of longitude east is one hour earlier on the same clock.
  {
    double a = 0, b = 0;
    noon(2026, 9, 22, 0.0, 45.0, 0.0, &a);
    noon(2026, 9, 22, 0.0, 45.0, 15.0, &b);
    Chk(Near(a - b, 1.0, 2.0 / 60.0), "moving the site 15 degrees east brings the noon one hour earlier");
  }
  // Sunrise and sunset: the clock times at which the elevation crosses 0, expected at noon -+ H0 / 15 with cos H0 = -tan(lat) tan(dec), and the sunrise azimuth
  // cos A = sin(dec) / cos(lat) (from north, east of north): north-east in June (49 degrees), south-east in December (128 degrees).
  for (int month : {6, 12}) {
    const double lat = 50.0, dec = RefSun(2026, month, 21, 12, 0, lat, 0).decDeg;
    const double h0 = std::acos(-std::tan(lat * kDeg) * std::tan(dec * kDeg)) / kDeg;
    const double eot = RefSun(2026, month, 21, 12, 0, lat, 0).eotMin;
    const double rise = 12.0 - h0 / 15.0 - eot / 60.0, set = 12.0 + h0 / 15.0 - eot / 60.0;
    double gotRise = -1, gotSet = -1;
    double prev = os::SunPositionOf(Setting(2026, month, 21, 0.0, 0.0, false, lat, 0.0)).elevationDeg;
    for (int minute = 1; minute < 1440; ++minute) {
      const double el = os::SunPositionOf(Setting(2026, month, 21, minute / 60.0, 0.0, false, lat, 0.0)).elevationDeg;
      if (prev <= 0.0 && el > 0.0) gotRise = minute / 60.0;
      if (prev > 0.0 && el <= 0.0) gotSet = minute / 60.0;
      prev = el;
    }
    const std::string mname = month == 6 ? "June" : "December";
    Chk(Near(gotRise, rise, 4.0 / 60.0) && Near(gotSet, set, 4.0 / 60.0), "sunrise and sunset at 50 N on the " + mname + " solstice agree with the hour-angle formula within 4 minutes");
    const double azRise = std::acos(std::sin(dec * kDeg) / std::cos(lat * kDeg)) / kDeg;
    const double azGot = os::SunPositionOf(Setting(2026, month, 21, gotRise, 0.0, false, lat, 0.0)).azimuthDeg;
    Chk(Near(azGot, azRise, 1.5) && (month == 6 ? azGot < 60.0 : azGot > 120.0), "the " + mname + " sun rises at azimuth " + std::to_string(azRise) + " (north-east in June, south-east in December)");
    // sunset mirrors it: azimuth 360 - A
    const double azSet = os::SunPositionOf(Setting(2026, month, 21, gotSet - 1.0 / 60.0, 0.0, false, lat, 0.0)).azimuthDeg;
    Chk(Near(azSet, 360.0 - azRise, 1.5), "the " + mname + " sun sets at azimuth " + std::to_string(360.0 - azRise));
  }
  // Time of day: the elevation is continuous across the day and the sun moves clockwise (azimuth increasing through the day) while above the horizon.
  {
    double prevEl = 0.0, prevAz = 0.0;
    bool continuous = true, clockwise = true, first = true;
    for (int minute = 0; minute <= 1440; ++minute) {
      const os::SunPosition p = os::SunPositionOf(Setting(2026, 6, 21, minute / 60.0, 0.0, false, 50.0, 0.0));
      if (!first) {
        if (std::fabs(p.elevationDeg - prevEl) > 0.3) continuous = false;  // at most 15 degrees per hour = 0.25 per minute
        if (p.elevationDeg > 0.0 && prevEl > 0.0) {
          double dAz = p.azimuthDeg - prevAz;
          if (dAz < -180.0) dAz += 360.0;
          if (dAz <= 0.0) clockwise = false;
        }
      }
      prevEl = p.elevationDeg;
      prevAz = p.azimuthDeg;
      first = false;
    }
    Chk(continuous, "stepping the clock minute by minute moves the elevation by less than 0.3 degrees a step across the whole day");
    Chk(clockwise, "while the sun is up its azimuth increases at every minute (it moves clockwise seen from above)");
    // Elevation rises until noon and falls after it.
    const double e6 = os::SunPositionOf(Setting(2026, 6, 21, 6.0, 0.0, false, 50.0, 0.0)).elevationDeg, e9 = os::SunPositionOf(Setting(2026, 6, 21, 9.0, 0.0, false, 50.0, 0.0)).elevationDeg;
    const double e12 = os::SunPositionOf(Setting(2026, 6, 21, 12.0, 0.0, false, 50.0, 0.0)).elevationDeg, e18 = os::SunPositionOf(Setting(2026, 6, 21, 18.0, 0.0, false, 50.0, 0.0)).elevationDeg;
    Chk(e6 < e9 && e9 < e12 && e12 > e18 && e12 > 62.0, "the sun climbs to its noon height and descends afterwards");
  }
}

// North direction. Clauses: rotating north by an angle adds that angle to every sun azimuth in the model (exactly), leaves the elevation alone and keeps
// the vector a unit vector; north at 0 puts true north on the model +y axis; 90 puts north on +x.
D8_EXTRA_TEST(Sq9OutscapeNorthAngleAddsToEverySunAzimuth) {
  // With north at 0: the sun at due south, noon, equator on the equinox... use a place and time where the Spencer model says the sun is south-ish.
  const os::SunSetting base = Setting(2026, 6, 21, 12.0, 0.0, false, 20.0, 0.0);  // the sun is north of the zenith at 20 N in June (dec 23.4)
  const os::SunPosition p0 = os::SunPositionOf(base);
  double worst = 0.0;
  bool elevationKept = true, unit = true;
  for (double beta : {0.0, 30.0, 90.0, 180.0, 270.0, 359.0, -45.0, 725.0}) {
    for (double hour : {7.0, 10.0, 13.5, 17.0}) {
      os::SunSetting s = Setting(2026, 6, 21, hour, 0.0, false, 40.0, 10.0, beta);
      os::SunSetting z = s;
      z.northAngleDeg = 0.0;
      const os::Pt3 d = os::SunDirection(s), d0 = os::SunDirection(z);
      const double azTrue = std::atan2(d0.x, d0.y) / kDeg;  // clockwise from +y
      const double azModel = std::atan2(d.x, d.y) / kDeg;
      double diff = std::fmod(azModel - azTrue - beta, 360.0);
      if (diff > 180.0) diff -= 360.0;
      if (diff < -180.0) diff += 360.0;
      worst = std::max(worst, std::fabs(diff));
      if (!Near(d.z, d0.z, 1e-12)) elevationKept = false;
      if (!Near(d.x * d.x + d.y * d.y + d.z * d.z, 1.0, 1e-12)) unit = false;
    }
  }
  Chk(worst < 1e-9, "turning north by beta adds exactly beta degrees to the model azimuth (30, 90, 180, 270, 359, -45, 725 and 0; error " + std::to_string(worst) + ")");
  Chk(elevationKept, "the sun's height never changes with the north angle");
  Chk(unit, "the direction stays a unit vector");
  // Anchors worked by hand. At 20 N on the June solstice at solar noon the sun is north of the zenith (dec 23.44 > 20): azimuth about 0, elevation 86.56 degrees.
  // North angle 0: x about 0, y > 0. North angle 90: north is +x, so the sun is on +x: x > 0.99 * cos(86.56 deg) side. North angle 180: y < 0.
  {
    const os::Pt3 a = os::SunDirection(Setting(2026, 6, 21, 11.97, 0.0, false, 20.0, 0.0, 0.0));
    const os::Pt3 b = os::SunDirection(Setting(2026, 6, 21, 11.97, 0.0, false, 20.0, 0.0, 90.0));
    const os::Pt3 c = os::SunDirection(Setting(2026, 6, 21, 11.97, 0.0, false, 20.0, 0.0, 180.0));
    Chk(a.y > 0.05 && std::fabs(a.x) < 0.02, "north 0: the noon sun at 20 N in June is on the +y (north) side");
    Chk(b.x > 0.05 && std::fabs(b.y) < 0.02, "north 90: north is +x, so the same sun is on the +x side");
    Chk(c.y < -0.05 && std::fabs(c.x) < 0.02, "north 180: north is -y, so the same sun is on the -y side");
    Chk(Near(a.z, 0.998, 0.002) && Near(a.z, b.z, 1e-12) && Near(a.z, c.z, 1e-12), "the noon sun is at 86.5 degrees (z = 0.998) whatever the north angle");
  }
  // The morning sun at mid-latitude is in the east: with north 0 its x is positive; with north 90 (north on +x, east on -y) its y is negative.
  {
    const os::Pt3 m0 = os::SunDirection(Setting(2026, 9, 22, 8.0, 0.0, false, 45.0, 0.0, 0.0));
    const os::Pt3 m90 = os::SunDirection(Setting(2026, 9, 22, 8.0, 0.0, false, 45.0, 0.0, 90.0));
    Chk(m0.x > 0.5 && m90.y < -0.5, "the equinox morning sun is in the east: +x for north 0, -y when north points along +x");
  }
  (void)p0;
}

// Daylight saving. Clauses: with the option on the clock runs one hour ahead, so 13:00 gives exactly the sun of 12:00 without it, for every place and
// date; it is not applied twice; across midnight it also holds; the option changes the sun for a given clock reading (13:00 with and without differ).
D8_EXTRA_TEST(Sq9OutscapeDaylightSavingShiftsTheClockNotTheSun) {
  bool identical = true;
  for (int tzi = -8; tzi <= 10; tzi += 3)
    for (double lat : {-40.0, 0.0, 35.0, 60.0})
      for (double hour : {0.5, 5.75, 12.0, 13.0, 20.25, 23.5}) {
        const double tz = tzi;
        const os::SunSetting with = Setting(2026, 7, 14, hour, tz, true, lat, 12.0);
        const os::SunSetting without = Setting(2026, 7, 14, hour - 1.0, tz, false, lat, 12.0);
        const os::SunPosition a = os::SunPositionOf(with), b = os::SunPositionOf(without);
        if (a.elevationDeg != b.elevationDeg || a.azimuthDeg != b.azimuthDeg) identical = false;
        const os::Pt3 da = os::SunDirection(with), db = os::SunDirection(without);
        if (da.x != db.x || da.y != db.y || da.z != db.z) identical = false;
      }
  Chk(identical, "13:00 with daylight saving is exactly the sun of 12:00 without it, for 6 zones, 4 latitudes and 6 times of day");
  // The two readings of the same clock differ by an hour of sun movement: 13:00 with and 13:00 without are 15 degrees of hour angle apart.
  {
    const os::SunPosition a = os::SunPositionOf(Setting(2026, 6, 21, 13.0, 0.0, true, 51.5, 0.0)), b = os::SunPositionOf(Setting(2026, 6, 21, 13.0, 0.0, false, 51.5, 0.0));
    Chk(Near(b.hourAngleDeg - a.hourAngleDeg, 15.0, 0.01), "the hour angle differs by 15 degrees between the two readings of the same clock");
    // Independent anchor: London on the June solstice, 13:00 summer time is within a few minutes of solar noon (equation of time -1.7 min): azimuth about 180.
    Chk(Near(a.azimuthDeg, 180.0, 3.0) && b.azimuthDeg > 195.0, "13:00 summer time in London is near solar noon (azimuth 180 within 3 degrees) while 13:00 standard time is past it");
    const Ref r = RefSun(2026, 6, 21, 13.0, 1.0, 51.5, 0.0);
    Chk(AngleBetweenDeg(os::SunDirection(Setting(2026, 6, 21, 13.0, 0.0, true, 51.5, 0.0)), DirOf(r.elevDeg, r.azDeg)) < 0.8, "and agrees with the independent Spencer model for zone +1 within 0.8 degrees");
  }
  // The saved-time offset adds to the zone offset instead of replacing it.
  {
    const os::SunSetting s = Setting(2026, 6, 21, 15.0, 2.0, true, 30.0, 40.0);
    const os::SunSetting t = Setting(2026, 6, 21, 15.0, 3.0, false, 30.0, 40.0);
    Chk(os::SunPositionOf(s).azimuthDeg == os::SunPositionOf(t).azimuthDeg && os::SunPositionOf(s).elevationDeg == os::SunPositionOf(t).elevationDeg,
        "zone +2 with daylight saving behaves as zone +3");
  }
}

// Gallery cameras with their own sun settings. Clauses: a gallery saves each camera's position, target and sun setting (date, clock, zone, daylight saving,
// place, north) and reloads them exactly; two cameras with 9:00 and 15:00 keep different sun directions that follow the independent model; names with
// special characters survive; damaged files are refused and leave the target untouched.
D8_EXTRA_TEST(Sq9OutscapeGalleryCamerasKeepTheirOwnSunTimes) {
  std::vector<os::GalleryCamera> cams(3);
  cams[0].name = "Morning 9:00";
  cams[0].position = {10.5, -3.25, 1.7};
  cams[0].target = {0, 0, 1.2};
  cams[0].sun = Setting(2026, 6, 21, 9.0, 1.0, true, 48.2082, 16.3738, 12.5);
  cams[1].name = "Afternoon 15:00, west \"façade\"";
  cams[1].position = {-8.125, 4.0, 1.7};
  cams[1].target = {0, 0, 1.2};
  cams[1].sun = Setting(2026, 6, 21, 15.0, 1.0, true, 48.2082, 16.3738, 12.5);
  cams[2].name = "";
  cams[2].position = {0.1, 0.2, 30.0};
  cams[2].target = {0.1, 0.2, 0.0};
  cams[2].sun = Setting(2025, 12, 21, 13.123456789012345, -3.5, false, -33.123456789, -70.5, -45.0);
  const std::string text = os::SerializeGallery(cams);
  std::vector<os::GalleryCamera> back;
  std::string err;
  Chk(os::ParseGallery(text, &back, &err) && back.size() == 3, "the gallery reloads with 3 cameras");
  bool exact = back.size() == 3;
  for (size_t i = 0; exact && i < 3; ++i) {
    const os::GalleryCamera &a = cams[i], &b = back[i];
    exact = a.name == b.name && a.position.x == b.position.x && a.position.y == b.position.y && a.position.z == b.position.z && a.target.x == b.target.x &&
            a.target.y == b.target.y && a.target.z == b.target.z && a.sun.year == b.sun.year && a.sun.month == b.sun.month && a.sun.day == b.sun.day &&
            a.sun.clockHours == b.sun.clockHours && a.sun.utcOffsetHours == b.sun.utcOffsetHours && a.sun.daylightSaving == b.sun.daylightSaving &&
            a.sun.latDeg == b.sun.latDeg && a.sun.lonDeg == b.sun.lonDeg && a.sun.northAngleDeg == b.sun.northAngleDeg;
  }
  Chk(exact, "every name, position, target and sun field reloads bit for bit (including a name with quotes and non-ASCII text, an empty name and a 17-digit clock)");
  if (back.size() == 3) {
    // The two Vienna cameras: 9:00 summer time is 8:00 standard = 4 hours before solar noon about; 15:00 summer time is 14:00 standard.
    const os::Pt3 d9 = os::SunDirection(back[0].sun), d15 = os::SunDirection(back[1].sun);
    const Ref r9 = RefSun(2026, 6, 21, 9.0, 2.0, 48.2082, 16.3738), r15 = RefSun(2026, 6, 21, 15.0, 2.0, 48.2082, 16.3738);
    // north angle 12.5 is added to the azimuth: build the expected model direction from the Spencer azimuth + 12.5
    const os::Pt3 w9 = DirOf(r9.elevDeg, std::fmod(r9.azDeg + 12.5, 360.0)), w15 = DirOf(r15.elevDeg, std::fmod(r15.azDeg + 12.5, 360.0));
    Chk(AngleBetweenDeg(d9, w9) < 0.8 && AngleBetweenDeg(d15, w15) < 0.8, "the 9:00 and 15:00 cameras reload with sun directions that agree with the independent model (north 12.5 added to the azimuth)");
    Chk(AngleBetweenDeg(d9, d15) > 60.0, "the two cameras' suns are more than 60 degrees apart");
    const os::SunPosition p9 = os::SunPositionOf(back[0].sun), p15 = os::SunPositionOf(back[1].sun);
    Chk(p9.azimuthDeg < 180.0 && p15.azimuthDeg > 180.0 && p9.elevationDeg > 20.0 && p15.elevationDeg > 20.0, "9:00 is a sun in the east and 15:00 a sun in the west, both well above the horizon");
    const os::Pt3 direct = os::SunDirection(cams[1].sun);
    Chk(d15.x == direct.x && d15.y == direct.y && d15.z == direct.z, "a reloaded camera gives exactly the sun direction of the camera that was saved");
  }
  // Damaged files.
  {
    std::vector<os::GalleryCamera> sentinel(2);
    const char* bad[] = {
        "dino8-gallery 2\n",
        "",
        "dino8-gallery 1\ncamera a 1 2 3 4 5 6 2026 6 21\n",
        "dino8-gallery 1\ncamera a 1 2 3 4 5 6 2026 6 21 9 1 2 48 16 0\n",
        "dino8-gallery 1\ncamera a 1 2 3 4 5 6 2026 13 21 9 1 0 48 16 0\n",
        "dino8-gallery 1\ncamera a 1 2 3 4 5 6 2026 6 0 9 1 0 48 16 0\n",
        "dino8-gallery 1\ncamera a%Z 1 2 3 4 5 6 2026 6 21 9 1 0 48 16 0\n",
        "dino8-gallery 1\nlight a 1 2 3 4 5 6 2026 6 21 9 1 0 48 16 0\n",
    };
    int refused = 0;
    for (const char* b : bad) {
      std::vector<os::GalleryCamera> t = sentinel;
      std::string e;
      if (!os::ParseGallery(b, &t, &e) && t.size() == 2 && !e.empty()) ++refused;
    }
    Chk(refused == 8, "8 damaged files (version, empty, short line, daylight flag 2, month 13, day 0, bad escape, wrong tag) are refused with a message and leave the target untouched");
    // Blank lines between and after the cameras are skipped.
    {
      const std::string spaced = "dino8-gallery 1\n\ncamera a 1 2 3 4 5 6 2026 6 21 9 1 0 48 16 0\n\n\ncamera b 7 8 9 4 5 6 2026 6 21 15 1 1 48 16 0\n\n";
      std::vector<os::GalleryCamera> two;
      Chk(os::ParseGallery(spaced, &two, &err) && two.size() == 2 && two[0].name == "a" && two[1].name == "b" && two[1].position.x == 7 && two[1].sun.daylightSaving && !two[0].sun.daylightSaving,
          "blank lines between and after the camera lines are skipped (2 cameras, the second with daylight saving)");
    }
    std::vector<os::GalleryCamera> none;
    Chk(os::ParseGallery("dino8-gallery 1\n", &none, &err) && none.empty(), "a gallery with no cameras is valid and empty");
  }
}
