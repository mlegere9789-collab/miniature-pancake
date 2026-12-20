// Tests of include/dino8/kernel/bim10_solar.h: the series of sun positions of a sun study, the sun path diagram of one date and the
// ground shadow of a pole (Register rows D8-ARCHICAD-ANALYSIS-0009, D8-REVIT-ANALYZE-0009, D8-REVIT-ANALYZE-0008).
//
// Oracles written here, none of them calls the code under test or the solar position algorithm of the header:
//  * Spencer(): the NOAA "General Solar Position Calculations" with the Fourier series of Spencer (1971) for the declination and the
//    equation of time (declination error 0.04 degree, equation of time 0.7 minute), a different formulation from the periodic-term
//    algorithm of the header. Tolerance of the comparisons: 0.3 degree in azimuth and elevation.
//  * counting by integer arithmetic for the number of frames of a series (days x (floor((end - start) / interval) + 1)).
//  * the sunrise equation cos(H0) = -tan(lat) tan(decl) for sunrise and sunset, the transit elevation 90 - |lat - decl|.
//  * the azimuthal equidistant chart: radius (90 - elevation) / 90 at the points of the compass.
//  * shadows of a pole from plane trigonometry: length h / tan(elevation), pointing away from the sun.
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/bim10_solar.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel;

constexpr double kPi = 3.14159265358979323846;
bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

int DayOfYear(int y, int m, int d) {
  static const int cum[12] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};
  const bool leap = (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
  return cum[m - 1] + d + (leap && m > 2 ? 1 : 0);
}

struct Ref {
  double az, el, decl, eqtime;
};
// NOAA low-precision solar position for local clock hours (tz: hours east of UTC).
Ref Spencer(double lat, double lon, double tz, int y, int m, int d, double hour) {
  const double g = 2.0 * kPi / 365.0 * (DayOfYear(y, m, d) - 1 + (hour - 12.0) / 24.0);
  const double eq = 229.18 * (0.000075 + 0.001868 * std::cos(g) - 0.032077 * std::sin(g) - 0.014615 * std::cos(2 * g) - 0.040849 * std::sin(2 * g));
  const double dc = 0.006918 - 0.399912 * std::cos(g) + 0.070257 * std::sin(g) - 0.006758 * std::cos(2 * g) + 0.000907 * std::sin(2 * g) - 0.002697 * std::cos(3 * g) + 0.00148 * std::sin(3 * g);
  const double tst = hour * 60.0 + eq + 4.0 * lon - 60.0 * tz;  // true solar time, minutes
  const double ha = (tst / 4.0 - 180.0) * kPi / 180.0;
  const double ph = lat * kPi / 180.0;
  const double sinel = std::sin(ph) * std::sin(dc) + std::cos(ph) * std::cos(dc) * std::cos(ha);
  const double el = std::asin(sinel);
  // azimuth from north clockwise: the usual atan2 with the hour angle measured from the south meridian
  double az = std::atan2(std::sin(ha), std::cos(ha) * std::sin(ph) - std::tan(dc) * std::cos(ph)) * 180.0 / kPi + 180.0;
  if (az >= 360.0) az -= 360.0;
  return {az, el * 180.0 / kPi, dc * 180.0 / kPi, eq};
}
double AngDiff(double a, double b) {
  double d = std::fmod(std::fabs(a - b), 360.0);
  return d > 180.0 ? 360.0 - d : d;
}
// Same direction in the sky within tol degrees of arc (the great-circle angle, so that near the zenith a large azimuth difference does not count).
bool SameSun(const forma::SunPos& s, const Ref& r, double tol) {
  const double a1 = s.azimuthDeg * kPi / 180.0, e1 = s.elevationDeg * kPi / 180.0, a2 = r.az * kPi / 180.0, e2 = r.el * kPi / 180.0;
  const double dot = std::cos(e1) * std::cos(e2) * std::cos(a1 - a2) + std::sin(e1) * std::sin(e2);
  return std::acos(std::fmax(-1.0, std::fmin(1.0, dot))) * 180.0 / kPi <= tol;
}

// D8-ARCHICAD-ANALYSIS-0009 (statement narrowed in the Register to this): a sun study series runs over every date from the first to the
// last date (inclusive) and on each date over the local times start, start + interval, ... up to and including the end when it falls on
// a step, giving frames in date-major order with the sun position of that place and local time; a zero or negative interval, an end
// before the start, a last date before the first and an impossible date give no series.
// Counting oracle: 3 dates, 08:00..16:00 every 90 minutes: steps 0, 90, ..., 450 (480 / 90 = 5.33) = 6 per date, 18 frames; every 60: 9 per
// date. 2028 is a leap year: 28 Feb .. 1 Mar covers 28, 29 Feb and 1 Mar.
D8_EXTRA_TEST(Sq10BimSunStudySeriesOverDatesAndTimes) {
  using bim10::BuildSunSeries;
  using bim10::SunSeriesSpec;
  SunSeriesSpec a;
  a.latDeg = 48.14; a.lonDeg = 11.58; a.tzHours = 2.0;
  a.year0 = 2026; a.month0 = 6; a.day0 = 20; a.year1 = 2026; a.month1 = 6; a.day1 = 22;
  a.startMinute = 480; a.endMinute = 960; a.intervalMinutes = 90;
  const bim10::SunSeries s90 = BuildSunSeries(a);
  d8test::Check(s90.ok && s90.frames.size() == 18, "series: 3 dates x 6 steps (08:00 .. 15:30 every 90 min) = 18 frames; 16:00 is not on a step");
  bool order = true;
  for (size_t i = 0; i < s90.frames.size(); ++i) {
    const size_t di = i / 6, ti = i % 6;
    order = order && s90.frames[i].index == static_cast<int>(i) && s90.frames[i].day == 20 + static_cast<int>(di) && s90.frames[i].month == 6 &&
            s90.frames[i].year == 2026 && s90.frames[i].minute == 480 + 90 * static_cast<int>(ti);
  }
  d8test::Check(order, "series: indices 0..17 run date by date, then by time of day, minutes 480, 570, ..., 930");
  a.intervalMinutes = 60;
  const bim10::SunSeries s60 = BuildSunSeries(a);
  d8test::Check(s60.ok && s60.frames.size() == 27 && s60.frames[8].minute == 960 && s60.frames[9].minute == 480 && s60.frames[9].day == 21,
                "series: every 60 minutes the end 16:00 is included, 9 frames per date, 27 in all");
  a.intervalMinutes = 15; a.startMinute = 0; a.endMinute = 60; a.day1 = 20;
  const bim10::SunSeries s15 = BuildSunSeries(a);
  d8test::Check(s15.ok && s15.frames.size() == 5 && s15.frames[4].minute == 60 && s15.frames[1].minute == 15, "series: one date, 00:00 .. 01:00 every 15 minutes = 5 frames");
  a.startMinute = 600; a.endMinute = 600;
  const bim10::SunSeries one = BuildSunSeries(a);
  d8test::Check(one.ok && one.frames.size() == 1 && one.frames[0].minute == 600, "series: start = end gives exactly one frame per date");
  SunSeriesSpec leap;
  leap.year0 = 2028; leap.month0 = 2; leap.day0 = 28; leap.year1 = 2028; leap.month1 = 3; leap.day1 = 1;
  leap.startMinute = 720; leap.endMinute = 720; leap.intervalMinutes = 30;
  const bim10::SunSeries sl = BuildSunSeries(leap);
  d8test::Check(sl.ok && sl.frames.size() == 3 && sl.frames[1].month == 2 && sl.frames[1].day == 29 && sl.frames[2].month == 3 && sl.frames[2].day == 1,
                "series: 28 Feb .. 1 Mar 2028 has three dates, the middle one the leap day 29 Feb");
  leap.year0 = 2027; leap.year1 = 2027;
  d8test::Check(BuildSunSeries(leap).frames.size() == 2, "series: in 2027 the same range 28 Feb .. 1 Mar has two dates");
  const bim10::SunSeries full = BuildSunSeries(SunSeriesSpec());
  d8test::Check(full.ok && full.frames.size() == 25 && full.frames[24].minute == 1440, "series: the default window 00:00 .. 24:00 every hour has 25 frames");

  // Positions: every frame agrees with the independent low-precision position of its place and local time, in three places.
  struct Place { double lat, lon, tz; int y, m, d; } places[3] = {{48.14, 11.58, 2.0, 2026, 6, 21}, {-33.87, 151.21, 11.0, 2026, 12, 21}, {40.71, -74.0, -4.0, 2026, 7, 15}};
  for (const Place& p : places) {
    SunSeriesSpec q;
    q.latDeg = p.lat; q.lonDeg = p.lon; q.tzHours = p.tz;
    q.year0 = q.year1 = p.y; q.month0 = q.month1 = p.m; q.day0 = q.day1 = p.d;
    q.startMinute = 0; q.endMinute = 1380; q.intervalMinutes = 60;
    const bim10::SunSeries sr = BuildSunSeries(q);
    bool all = sr.ok && sr.frames.size() == 24;
    for (const bim10::SunFrame& f : sr.frames) all = all && SameSun(f.sun, Spencer(p.lat, p.lon, p.tz, p.y, p.m, p.d, f.minute / 60.0), 0.3);
    d8test::Check(all, "series: 24 hourly frames follow the independent sun position within 0.3 degree of arc (Munich June, Sydney December, New York July)");
  }
  // Minutes that are not whole hours: from 07:35 every 37 minutes up to 17:00 (07:35, 08:12, ..., 16:38), Munich on 21 June, 14 frames.
  SunSeriesSpec odd;
  odd.latDeg = 48.14; odd.lonDeg = 11.58; odd.tzHours = 2.0;
  odd.year0 = odd.year1 = 2026; odd.month0 = odd.month1 = 6; odd.day0 = odd.day1 = 21;
  odd.startMinute = 455; odd.endMinute = 1020; odd.intervalMinutes = 37;
  const bim10::SunSeries so = BuildSunSeries(odd);
  bool oddOk = so.ok && so.frames.size() == 16;
  for (size_t i = 0; oddOk && i < so.frames.size(); ++i)
    oddOk = so.frames[i].minute == 455 + 37 * static_cast<int>(i) && SameSun(so.frames[i].sun, Spencer(48.14, 11.58, 2.0, 2026, 6, 21, so.frames[i].minute / 60.0), 0.3);
  d8test::Check(oddOk, "series: 16 frames from 07:35 every 37 minutes (minutes 455 + 37 i, the last 1010) follow the independent sun position, so minutes are not rounded to hours");
  // The clock matters: 12:00 at +1 h from UTC is the same instant as 11:00 at UTC.
  SunSeriesSpec t1, t0;
  t1.latDeg = t0.latDeg = 10.0; t1.lonDeg = t0.lonDeg = 20.0;
  t1.tzHours = 1.0; t0.tzHours = 0.0;
  t1.startMinute = t1.endMinute = 720; t0.startMinute = t0.endMinute = 660;
  const forma::SunPos p1 = BuildSunSeries(t1).frames[0].sun, p0 = BuildSunSeries(t0).frames[0].sun;
  d8test::Check(Near(p1.elevationDeg, p0.elevationDeg, 1e-9) && Near(p1.azimuthDeg, p0.azimuthDeg, 1e-9), "series: 12:00 at UTC+1 is the same instant as 11:00 at UTC");
  t0.tzHours = 1.0;  // negative control: the same clock time at another zone differs by 15 degrees of hour angle per hour
  d8test::Check(!Near(BuildSunSeries(t0).frames[0].sun.azimuthDeg, p0.azimuthDeg, 1.0) || !Near(BuildSunSeries(t0).frames[0].sun.elevationDeg, p0.elevationDeg, 1.0), "series: the same clock minute in another zone is a different sun position");
  // Transit elevation: the highest sun of the day at 48.14 N on 21 June is 90 - |48.14 - 23.44| = 65.3 degrees.
  double best = -90;
  SunSeriesSpec day = a;
  day.year0 = day.year1 = 2026; day.month0 = day.month1 = 6; day.day0 = day.day1 = 21;
  day.startMinute = 0; day.endMinute = 1440; day.intervalMinutes = 10;
  for (const bim10::SunFrame& f : BuildSunSeries(day).frames) best = std::max(best, f.sun.elevationDeg);
  d8test::Check(Near(best, 90.0 - (48.14 - 23.44), 0.3), "series: the highest elevation of 21 June at 48.14 N is 65.3 degrees");

  // Every refusal says why, with a different reason for each kind; a series that works has no error text.
  SunSeriesSpec e1 = a, e2 = a, e3 = a, e4 = a;
  e1.intervalMinutes = 0;
  e2.startMinute = 700; e2.endMinute = 600;
  e3.day1 = 19;
  e4.day0 = 31; e4.month0 = 4;
  const std::string m1 = BuildSunSeries(e1).error, m2 = BuildSunSeries(e2).error, m3 = BuildSunSeries(e3).error, m4 = BuildSunSeries(e4).error;
  d8test::Check(!m1.empty() && !m2.empty() && !m3.empty() && !m4.empty() && m1 != m2 && m1 != m3 && m1 != m4 && m2 != m3 && m2 != m4 && m3 != m4 && s90.error.empty(), "series refusals: a distinct reason for a bad interval, a bad time window, dates in the wrong order and a date that does not exist; none for a good series");
  d8test::Check(BuildSunSeries(e1).frames.empty() && BuildSunSeries(e2).frames.empty() && BuildSunSeries(e3).frames.empty() && BuildSunSeries(e4).frames.empty(), "series refusals: no frames");
  // Refusals.
  SunSeriesSpec r = a;
  r.intervalMinutes = 0;
  d8test::Check(!BuildSunSeries(r).ok && BuildSunSeries(r).frames.empty(), "series refused: zero interval");
  r.intervalMinutes = -30;
  d8test::Check(!BuildSunSeries(r).ok, "series refused: negative interval");
  r = a; r.startMinute = 600; r.endMinute = 599;
  d8test::Check(!BuildSunSeries(r).ok, "series refused: the end time before the start time");
  r = a; r.endMinute = 1441;
  d8test::Check(!BuildSunSeries(r).ok, "series refused: an end after 24:00");
  r = a; r.startMinute = -1;
  d8test::Check(!BuildSunSeries(r).ok, "series refused: a start before 00:00");
  r = a; r.day1 = 19;
  d8test::Check(!BuildSunSeries(r).ok, "series refused: the last date before the first");
  r = a; r.month0 = 2; r.day0 = 30; r.month1 = 3;
  d8test::Check(!BuildSunSeries(r).ok, "series refused: 30 February does not exist");
  r = a; r.month1 = 13;
  d8test::Check(!BuildSunSeries(r).ok, "series refused: month 13");
  r = a; r.year0 = 2027; r.month0 = 2; r.day0 = 29; r.year1 = 2027; r.month1 = 3; r.day1 = 2;
  d8test::Check(!BuildSunSeries(r).ok && bim10::ValidDate(2028, 2, 29) && !bim10::ValidDate(2100, 2, 29) && bim10::ValidDate(2000, 2, 29), "series refused: 29 February 2027 does not exist (2028 and 2000 are leap years, 2100 is not)");
  d8test::Check(!bim10::ValidDate(2026, 6, 0) && !bim10::ValidDate(2026, 6, 31) && !bim10::ValidDate(2026, 1, 32) && !bim10::ValidDate(2026, 0, 10) && !bim10::ValidDate(2026, 12, 0) && bim10::ValidDate(2026, 1, 31) && bim10::ValidDate(2026, 12, 31) && bim10::ValidDate(2026, 6, 30) && bim10::ValidDate(2026, 1, 1), "dates: day 0, day 31 of June, day 32, month 0 do not exist; 1 Jan, 31 Jan, 30 June, 31 Dec do");
}

// D8-REVIT-ANALYZE-0009 (narrowed): the sun path diagram of a date and place lists the sun at every whole local hour (azimuth, elevation, the
// plot position and whether it is above the horizon), the sun at the chosen time, and sunrise and sunset as the crossings of elevation 0, with
// polar day and polar night when the sun never sets or never rises.
// Plot oracle: radius (90 - el) / 90 with north up and east right: zenith (0, 0); horizon north (0, 1), east (1, 0), south (0, -1), west
// (-1, 0); elevation 45 toward south-east (az 135) = 0.5 (sin 135, cos 135) = (0.353553, -0.353553).
// Sunrise oracle: local solar noon 12 - eq/60 - lon/15 + tz hours, half day length H0 / 15 with cos H0 = -tan(lat) tan(decl).
D8_EXTRA_TEST(Sq10BimSunPathDiagramForDateAndPlace) {
  double x = 9, y = 9;
  bim10::PolarPlot(0.0, 90.0, x, y);
  d8test::Check(Near(x, 0.0, 1e-12) && Near(y, 0.0, 1e-12), "plot: the zenith is the centre");
  bim10::PolarPlot(0.0, 0.0, x, y);
  d8test::Check(Near(x, 0.0, 1e-12) && Near(y, 1.0, 1e-12), "plot: the north horizon is (0, 1)");
  bim10::PolarPlot(90.0, 0.0, x, y);
  d8test::Check(Near(x, 1.0, 1e-12) && Near(y, 0.0, 1e-12), "plot: the east horizon is (1, 0)");
  bim10::PolarPlot(180.0, 0.0, x, y);
  d8test::Check(Near(x, 0.0, 1e-12) && Near(y, -1.0, 1e-12), "plot: the south horizon is (0, -1)");
  bim10::PolarPlot(270.0, 0.0, x, y);
  d8test::Check(Near(x, -1.0, 1e-12) && Near(y, 0.0, 1e-12), "plot: the west horizon is (-1, 0)");
  bim10::PolarPlot(135.0, 45.0, x, y);
  d8test::Check(Near(x, 0.5 * std::sin(kPi * 0.75), 1e-12) && Near(y, 0.5 * std::cos(kPi * 0.75), 1e-12) && Near(x, 0.35355339059327373, 1e-12) && Near(y, -0.35355339059327373, 1e-12), "plot: elevation 45 at azimuth 135 is 0.5 from the centre toward the south-east");

  const double lat = 52.0, lon = 0.0, tz = 0.0;
  const bim10::SunPathDiagram g = bim10::BuildSunPath(lat, lon, tz, 2026, 6, 21, 15.5);
  d8test::Check(g.ok && g.hourly.size() == 24 && g.hourly[0].hour == 0.0 && g.hourly[23].hour == 23.0, "path: 24 hourly points for the local hours 0 .. 23");
  bool pts = g.hourly.size() == 24;
  int above = 0;
  for (size_t h = 0; pts && h < 24; ++h) {
    const Ref r = Spencer(lat, lon, tz, 2026, 6, 21, static_cast<double>(h));
    const bim10::PathPoint& p = g.hourly[h];
    const double rr = (90.0 - p.elevationDeg) / 90.0;
    pts = pts && p.hour == static_cast<double>(h) && SameSun(forma::SunPos{p.azimuthDeg, p.elevationDeg, 0, 0, {}}, r, 0.3) && Near(p.x, rr * std::sin(p.azimuthDeg * kPi / 180.0), 1e-12) &&
          Near(p.y, rr * std::cos(p.azimuthDeg * kPi / 180.0), 1e-12) && (p.above == (p.elevationDeg > 0.0));
    above += p.above ? 1 : 0;
  }
  d8test::Check(pts, "path: each hourly point agrees with the independent sun position within 0.3 degree, its plot position and above-flag follow from them");
  // Day length at 52 N on 21 June: cos H0 = -tan 52 tan 23.44 = -0.555 -> H0 = 123.7 degrees, half day 8.25 h around 12.03: sunrise 03:46, sunset
  // 20:17, so the whole hours 04 .. 20 are above the horizon (17 points).
  const Ref noonRef = Spencer(lat, lon, tz, 2026, 6, 21, 12.0);
  const double h0 = std::acos(-std::tan(lat * kPi / 180.0) * std::tan(noonRef.decl * kPi / 180.0)) * 180.0 / kPi / 15.0;
  const double noon = 12.0 - noonRef.eqtime / 60.0 - lon / 15.0 + tz;
  d8test::Check(Near(g.sunriseHour, noon - h0, 0.03) && Near(g.sunsetHour, noon + h0, 0.03), "path: sunrise 03:46 and sunset 20:17 follow the sunrise equation within 0.03 hour");
  // The reported times are crossings of elevation 0: the elevation there is 0 to within 0.001 degree, and a minute before sunrise (after sunset) it is below the horizon, a minute after (before) above.
  auto elAt = [&](double h) { return forma::SunPositionLocal(lat, lon, tz, 2026, 6, 21, h).elevationDeg; };
  d8test::Check(Near(elAt(g.sunriseHour), 0.0, 1e-3) && Near(elAt(g.sunsetHour), 0.0, 1e-3) && elAt(g.sunriseHour - 1.0 / 60.0) < 0 && elAt(g.sunriseHour + 1.0 / 60.0) > 0 && elAt(g.sunsetHour - 1.0 / 60.0) > 0 && elAt(g.sunsetHour + 1.0 / 60.0) < 0, "path: sunrise and sunset are exact crossings of elevation 0, not a minute off");
  d8test::Check(above == 17 && !g.hourly[3].above && g.hourly[4].above && g.hourly[20].above && !g.hourly[21].above, "path: the sun is above the horizon at the hours 04 .. 20 only, 17 points, 52 N on 21 June");
  const Ref mr = Spencer(lat, lon, tz, 2026, 6, 21, 15.5);
  d8test::Check(g.marker.hour == 15.5 && SameSun(forma::SunPos{g.marker.azimuthDeg, g.marker.elevationDeg, 0, 0, {}}, mr, 0.3) && g.marker.above, "path: the marker is the sun at the chosen time 15:30");
  d8test::Check(!g.polarDay && !g.polarNight, "path: no polar day or night at 52 N");
  // Winter: 21 December at 52 N: H0 from the equation, much shorter day.
  const bim10::SunPathDiagram w = bim10::BuildSunPath(lat, lon, tz, 2026, 12, 21, 12.0);
  const Ref wr = Spencer(lat, lon, tz, 2026, 12, 21, 12.0);
  const double hw = std::acos(-std::tan(lat * kPi / 180.0) * std::tan(wr.decl * kPi / 180.0)) * 180.0 / kPi / 15.0;
  const double nw = 12.0 - wr.eqtime / 60.0;
  d8test::Check(Near(w.sunriseHour, nw - hw, 0.03) && Near(w.sunsetHour, nw + hw, 0.03) && w.sunsetHour - w.sunriseHour < 7.7 && w.sunsetHour - w.sunriseHour > 7.3, "path: on 21 December sunrise and sunset follow the sunrise equation (cos H0 = +0.555, H0 = 56.3 degrees, day 7.5 hours)");
  // Another place and zone: Sydney (151.21 E, UTC+11 in summer), 21 December: the day is 14.2 h long.
  const bim10::SunPathDiagram sy = bim10::BuildSunPath(-33.87, 151.21, 11.0, 2026, 12, 21, 12.0);
  const Ref sr = Spencer(-33.87, 151.21, 11.0, 2026, 12, 21, 12.0);
  const double hs = std::acos(-std::tan(-33.87 * kPi / 180.0) * std::tan(sr.decl * kPi / 180.0)) * 180.0 / kPi / 15.0;
  const double ns = 12.0 - sr.eqtime / 60.0 - 151.21 / 15.0 + 11.0;
  d8test::Check(Near(sy.sunriseHour, ns - hs, 0.03) && Near(sy.sunsetHour, ns + hs, 0.03), "path: Sydney sunrise and sunset in local time follow the sunrise equation");
  // Hours just over and just under the horizon (52 N, 21 June): 2.5 degrees west the sun is 0.43 degree up at 04:00, 5 degrees east it is 0.43 degree down at 20:00.
  const bim10::SunPathDiagram w1 = bim10::BuildSunPath(52.0, -2.5, 0.0, 2026, 6, 21, 12.0), e1 = bim10::BuildSunPath(52.0, 5.0, 0.0, 2026, 6, 21, 12.0);
  d8test::Check(w1.hourly[4].above && w1.hourly[4].elevationDeg > 0.1 && w1.hourly[4].elevationDeg < 1.0 && !w1.hourly[3].above, "path: 0.43 degree above the horizon is above (04:00 at 2.5 W), 6 degrees below is not");
  d8test::Check(!e1.hourly[20].above && e1.hourly[20].elevationDeg < -0.1 && e1.hourly[20].elevationDeg > -1.0 && e1.hourly[19].above, "path: 0.43 degree below the horizon is not above (20:00 at 5 E), 7 degrees above is");
  // The clock zone only moves the local times: shifted so that sunrise falls 14 seconds after midnight, and sunset 18 seconds before 24:00, both are still found.
  const double tzRise = -(g.sunriseHour - 0.004), tzSet = 23.995 - g.sunsetHour;
  const bim10::SunPathDiagram early = bim10::BuildSunPath(lat, lon, tzRise, 2026, 6, 21, 12.0), late = bim10::BuildSunPath(lat, lon, tzSet, 2026, 6, 21, 12.0);
  d8test::Check(Near(early.sunriseHour, 0.004, 2e-3) && early.sunriseHour > 0.0 && Near(early.sunsetHour, g.sunsetHour + tzRise, 2e-3), "path: a sunrise in the first minute after midnight is found, the sunset moves with the zone");
  d8test::Check(Near(late.sunsetHour, 23.995, 2e-3) && late.sunsetHour < 24.0 && Near(late.sunriseHour, g.sunriseHour + tzSet, 2e-3), "path: a sunset in the last minute before 24:00 is found, the sunrise moves with the zone");
  // 67 N on 21 June: the sun never gets lower than 67 + 23.44 - 90 = 0.44 degree above the horizon: polar day although it is under 1 degree at midnight; 67 S is polar night.
  const bim10::SunPathDiagram edgeDay = bim10::BuildSunPath(67.0, 0.0, 0.0, 2026, 6, 21, 12.0), edgeNight = bim10::BuildSunPath(-67.0, 0.0, 0.0, 2026, 6, 21, 12.0);
  d8test::Check(edgeDay.polarDay && !edgeDay.polarNight && std::isnan(edgeDay.sunriseHour) && std::isnan(edgeDay.sunsetHour) && edgeDay.hourly[0].above && edgeDay.hourly[0].elevationDeg < 1.0, "path: 67 N on 21 June is polar day (0.44 degree at midnight), no sunrise or sunset");
  d8test::Check(edgeNight.polarNight && !edgeNight.polarDay && std::isnan(edgeNight.sunriseHour) && std::isnan(edgeNight.sunsetHour) && !edgeNight.hourly[12].above && edgeNight.hourly[12].elevationDeg > -1.0, "path: 67 S on 21 June is polar night (sun 0.44 degree below the horizon at noon)");
  // Polar day, polar night, equator.
  const bim10::SunPathDiagram pd = bim10::BuildSunPath(80.0, 0.0, 0.0, 2026, 6, 21, 12.0), pn = bim10::BuildSunPath(80.0, 0.0, 0.0, 2026, 12, 21, 12.0);
  d8test::Check(pd.ok && pd.polarDay && !pd.polarNight && std::isnan(pd.sunriseHour) && std::isnan(pd.sunsetHour), "path: 80 N on 21 June is polar day, no sunrise or sunset");
  d8test::Check(pn.ok && pn.polarNight && !pn.polarDay && std::isnan(pn.sunriseHour) && std::isnan(pn.sunsetHour), "path: 80 N on 21 December is polar night");
  const bim10::SunPathDiagram eq = bim10::BuildSunPath(0.0, 0.0, 0.0, 2026, 3, 20, 12.0);
  const Ref er = Spencer(0.0, 0.0, 0.0, 2026, 3, 20, 12.0);
  d8test::Check(Near(eq.sunsetHour - eq.sunriseHour, 12.0, 0.1) && Near(0.5 * (eq.sunriseHour + eq.sunsetHour), 12.0 - er.eqtime / 60.0, 0.03), "path: at the equator near the equinox the day is 12 hours around solar noon");
  // Negative controls.
  d8test::Check(!bim10::BuildSunPath(52.0, 0.0, 0.0, 2026, 2, 30, 12.0).ok && !bim10::BuildSunPath(52.0, 0.0, 0.0, 2026, 6, 21, -0.5).ok && !bim10::BuildSunPath(52.0, 0.0, 0.0, 2026, 6, 21, 24.5).ok && !bim10::BuildSunPath(91.0, 0.0, 0.0, 2026, 6, 21, 12.0).ok, "path refused: an impossible date, a marker outside the day, a latitude beyond the pole");
  d8test::Check(bim10::BuildSunPath(52.0, 0.0, 0.0, 2026, 6, 21, 0.0).ok && bim10::BuildSunPath(52.0, 0.0, 0.0, 2026, 6, 21, 24.0).ok, "path: the marker may be 00:00 or 24:00 exactly");
}

// D8-REVIT-ANALYZE-0008 (narrowed): the shadow of a vertical pole on level ground for a sun position is as long as height / tan(elevation) and
// points away from the sun (azimuth + 180 degrees); there is none when the sun is on or below the horizon or the pole has no height; over a
// solar study the shadow is computed per frame, shortest at solar noon.
// Plane trigonometry: sun east at 45 degrees, pole 2: tip at (-2, 0), length 2, pointing west (270). Sun south at 30 degrees: length 2 / tan 30 =
// 3.4641 north (azimuth 0). Sun south-west (225) at 60: length 2 / tan 60 = 1.1547 to the north-east, tip (0.8165, 0.8165).
D8_EXTRA_TEST(Sq10BimPoleShadowForSolarStudy) {
  auto sunAt = [](double az, double el) {
    forma::SunPos p;
    p.azimuthDeg = az;
    p.elevationDeg = el;
    p.dir = forma::DirFromAzEl(az, el);
    return p;
  };
  const bim10::ShadowTip e = bim10::PoleShadow(2.0, sunAt(90.0, 45.0));
  d8test::Check(e.valid && Near(e.x, -2.0, 1e-12) && Near(e.y, 0.0, 1e-12) && Near(e.length, 2.0, 1e-12) && Near(e.azimuthDeg, 270.0, 1e-9), "shadow: sun in the east at 45 degrees throws a 2 m shadow of a 2 m pole to the west");
  const bim10::ShadowTip s = bim10::PoleShadow(2.0, sunAt(180.0, 30.0));
  d8test::Check(s.valid && Near(s.x, 0.0, 1e-12) && Near(s.y, 2.0 / std::tan(kPi / 6.0), 1e-12) && Near(s.length, 3.4641016151377544, 1e-12) && Near(s.azimuthDeg, 0.0, 1e-9), "shadow: sun in the south at 30 degrees throws 3.4641 m to the north");
  const bim10::ShadowTip w = bim10::PoleShadow(2.0, sunAt(225.0, 60.0));
  d8test::Check(w.valid && Near(w.length, 1.1547005383792515, 1e-12) && Near(w.x, 0.8164965809277260, 1e-12) && Near(w.y, 0.8164965809277260, 1e-12) && Near(w.azimuthDeg, 45.0, 1e-9), "shadow: sun in the south-west at 60 degrees throws 1.1547 m to the north-east");
  const bim10::ShadowTip n = bim10::PoleShadow(1.0, sunAt(0.0, 10.0));
  d8test::Check(n.valid && Near(n.length, 1.0 / std::tan(10.0 * kPi / 180.0), 1e-12) && Near(n.y, -n.length, 1e-12) && Near(n.azimuthDeg, 180.0, 1e-9), "shadow: sun in the north at 10 degrees throws a long shadow to the south, azimuth 180");
  d8test::Check(Near(bim10::PoleShadow(3.0, sunAt(0.0, 90.0)).length, 0.0, 1e-12) && bim10::PoleShadow(3.0, sunAt(0.0, 90.0)).valid, "shadow: sun at the zenith gives a valid shadow of length 0");
  const bim10::ShadowTip low = bim10::PoleShadow(2.0, sunAt(90.0, 0.5));
  d8test::Check(low.valid && Near(low.length, 229.17730025861923, 1e-9) && Near(low.x, -229.17730025861923, 1e-9), "shadow: a sun half a degree above the horizon throws a shadow of 2 / tan(0.5 degree) = 229.18 m");
  d8test::Check(!bim10::PoleShadow(2.0, sunAt(90.0, 0.0)).valid && !bim10::PoleShadow(2.0, sunAt(90.0, -10.0)).valid, "shadow: none with the sun on or below the horizon");
  d8test::Check(!bim10::PoleShadow(0.0, sunAt(90.0, 45.0)).valid && !bim10::PoleShadow(-1.0, sunAt(90.0, 45.0)).valid, "shadow: none for a pole of no height");
  d8test::Check(Near(bim10::PoleShadow(4.0, sunAt(90.0, 45.0)).length, 2.0 * e.length, 1e-12), "shadow: length is proportional to the height");

  // A study: Munich, 21 June, 08:00 .. 16:00 every 30 minutes, pole of 10 m. Each shadow agrees with the independent sun position.
  bim10::SunSeriesSpec sp;
  sp.latDeg = 48.14; sp.lonDeg = 11.58; sp.tzHours = 2.0;
  sp.year0 = sp.year1 = 2026; sp.month0 = sp.month1 = 6; sp.day0 = sp.day1 = 21;
  sp.startMinute = 480; sp.endMinute = 960; sp.intervalMinutes = 30;
  const bim10::SunSeries ser = bim10::BuildSunSeries(sp);
  const std::vector<bim10::ShadowTip> sh = bim10::PoleShadowSeries(10.0, ser);
  d8test::Check(ser.ok && sh.size() == ser.frames.size() && sh.size() == 17, "study: one shadow per frame, 17 frames from 08:00 to 16:00 every 30 minutes");
  bool all = sh.size() == 17;
  size_t shortest = 0;
  for (size_t i = 0; all && i < sh.size(); ++i) {
    const Ref r = Spencer(sp.latDeg, sp.lonDeg, sp.tzHours, 2026, 6, 21, ser.frames[i].minute / 60.0);
    const double refLen = 10.0 / std::tan(r.el * kPi / 180.0);
    const double rx = -refLen * std::sin(r.az * kPi / 180.0), ry = -refLen * std::cos(r.az * kPi / 180.0);
    all = all && sh[i].valid && Near(sh[i].length, refLen, 0.02 * refLen + 0.05) && std::hypot(sh[i].x - rx, sh[i].y - ry) <= 0.02 * refLen + 0.05 &&
          AngDiff(sh[i].azimuthDeg, std::fmod(r.az + 180.0, 360.0)) <= 1.0 && AngDiff(sh[i].azimuthDeg, std::atan2(sh[i].x, sh[i].y) * 180.0 / kPi + 360.0) <= 1e-9;
    if (sh[i].length < sh[shortest].length) shortest = i;
  }
  d8test::Check(all, "study: every shadow length is 10 / tan(elevation) and points away from the sun, both within the tolerance of the independent sun position");
  // Solar noon at 11.58 E with UTC+2 is 12 + 2 - 11.58 / 15 - eq/60 = 13.21 h clock time: the shortest of the half-hour steps is 13:00 or 13:30.
  d8test::Check(ser.frames[shortest].minute == 780 || ser.frames[shortest].minute == 810, "study: the shortest shadow of the day is around solar noon, 13:00 or 13:30 clock time");
  // Midsummer noon shadow of a 10 m pole at 48.14 N: elevation 65.3 -> 4.58 m (closed form with the declination 23.44).
  d8test::Check(Near(sh[shortest].length, 10.0 / std::tan((90.0 - (48.14 - 23.44)) * kPi / 180.0), 0.1), "study: the shortest shadow of a 10 m pole is 10 / tan(65.3) = 4.58 m");
  // At night no shadow: a series from 22:00 to 24:00 has no valid tip at 48 N in June.
  sp.startMinute = 1320; sp.endMinute = 1440;
  const std::vector<bim10::ShadowTip> night = bim10::PoleShadowSeries(10.0, bim10::BuildSunSeries(sp));
  bool none = night.size() == 5;
  for (const bim10::ShadowTip& t : night) none = none && !t.valid;
  d8test::Check(none, "study: 22:00 .. 24:00 at 48 N in June has no shadow at all");
  d8test::Check(bim10::PoleShadowSeries(10.0, bim10::SunSeries()).empty(), "study: an empty series has no shadows");
}
}  // namespace
