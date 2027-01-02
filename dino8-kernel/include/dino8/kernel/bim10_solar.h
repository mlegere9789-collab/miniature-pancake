// Sun studies for building views: a series of sun positions over a date range and a daily time window at a fixed interval, the sun path
// diagram of one date (hourly positions, sunrise and sunset, the polar plot of an azimuth and elevation) and the ground shadow of a vertical
// pole for a sun position. Header-only, built on the solar position algorithm of forma_solar.h. Frame: x east, y north, z up; azimuth from
// north clockwise; elevation geometric (no refraction); local time = UTC + tzHours.
#pragma once

#include <cmath>
#include <limits>
#include <string>
#include <vector>

#include "dino8/kernel/forma_solar.h"

namespace dino8 {
namespace kernel {
namespace bim10 {

// A real calendar date (month 1..12, day inside the month, leap years included).
inline bool ValidDate(int y, int m, int d) {
  if (m < 1 || m > 12) return false;
  int yy, mm, dd;
  forma::CivilFromDays(forma::DaysFromCivil(y, m, d), yy, mm, dd);
  (void)yy;
  (void)mm;
  return dd == d;  // a day outside the month wraps into the next or previous month, to a different day number
}

// ------------------------------------------------------------------------------------------------------------------------------
// Series of sun positions: every date from the first to the last date inclusive, and on each date the local times startMinute,
// startMinute + intervalMinutes, ... up to and including endMinute when it falls on a step (minutes after local midnight, 0..1440).
struct SunSeriesSpec {
  double latDeg = 0, lonDeg = 0, tzHours = 0;
  int year0 = 2026, month0 = 6, day0 = 21;
  int year1 = 2026, month1 = 6, day1 = 21;
  int startMinute = 0, endMinute = 1440, intervalMinutes = 60;
};
struct SunFrame {
  int index = 0;  // 0-based position in the series
  int year = 0, month = 0, day = 0;
  int minute = 0;  // local minutes after midnight
  forma::SunPos sun;
};
struct SunSeries {
  bool ok = false;
  std::string error;
  std::vector<SunFrame> frames;
};

inline SunSeries BuildSunSeries(const SunSeriesSpec& s) {
  SunSeries out;
  if (!ValidDate(s.year0, s.month0, s.day0) || !ValidDate(s.year1, s.month1, s.day1)) {
    out.error = "invalid date";
    return out;
  }
  const long d0 = forma::DaysFromCivil(s.year0, s.month0, s.day0), d1 = forma::DaysFromCivil(s.year1, s.month1, s.day1);
  if (d1 < d0) {
    out.error = "last date before first date";
    return out;
  }
  if (s.intervalMinutes <= 0) {
    out.error = "interval must be positive";
    return out;
  }
  if (s.startMinute < 0 || s.endMinute > 1440 || s.endMinute < s.startMinute) {
    out.error = "bad time window";
    return out;
  }
  for (long d = d0; d <= d1; ++d) {
    int y, m, dd;
    forma::CivilFromDays(d, y, m, dd);
    for (int t = s.startMinute; t <= s.endMinute; t += s.intervalMinutes) {
      SunFrame f;
      f.index = static_cast<int>(out.frames.size());
      f.year = y;
      f.month = m;
      f.day = dd;
      f.minute = t;
      f.sun = forma::SunPositionLocal(s.latDeg, s.lonDeg, s.tzHours, y, m, dd, t / 60.0);
      out.frames.push_back(f);
    }
  }
  out.ok = true;
  return out;
}

// ------------------------------------------------------------------------------------------------------------------------------
// Sun path diagram of one date. The plot is the azimuthal equidistant chart seen from above, north up, east right: the zenith is the
// centre, the horizon is the unit circle, radius (90 - elevation) / 90, x = r sin(azimuth), y = r cos(azimuth).
inline void PolarPlot(double azimuthDeg, double elevationDeg, double& x, double& y) {
  const double r = (90.0 - elevationDeg) / 90.0;
  x = r * std::sin(forma::Rad(azimuthDeg));
  y = r * std::cos(forma::Rad(azimuthDeg));
}

struct PathPoint {
  double hour = 0;  // local clock hour
  double azimuthDeg = 0, elevationDeg = 0;
  double x = 0, y = 0;  // PolarPlot
  bool above = false;   // elevation > 0
};
struct SunPathDiagram {
  bool ok = false;
  std::vector<PathPoint> hourly;  // local hours 0, 1, ..., 23
  PathPoint marker;               // the chosen time
  double sunriseHour = std::numeric_limits<double>::quiet_NaN();  // first crossing of elevation 0 upwards, local hours
  double sunsetHour = std::numeric_limits<double>::quiet_NaN();   // last crossing downwards
  bool polarDay = false, polarNight = false;
};

inline PathPoint PathPointAt(double lat, double lon, double tz, int y, int m, int d, double hour) {
  const forma::SunPos p = forma::SunPositionLocal(lat, lon, tz, y, m, d, hour);
  PathPoint q;
  q.hour = hour;
  q.azimuthDeg = p.azimuthDeg;
  q.elevationDeg = p.elevationDeg;
  PolarPlot(p.azimuthDeg, p.elevationDeg, q.x, q.y);
  q.above = p.elevationDeg > 0;
  return q;
}

inline SunPathDiagram BuildSunPath(double lat, double lon, double tz, int y, int m, int d, double markerHour) {
  SunPathDiagram g;
  if (!ValidDate(y, m, d) || !(markerHour >= 0.0 && markerHour <= 24.0) || !(std::fabs(lat) <= 90.0)) return g;
  for (int h = 0; h < 24; ++h) g.hourly.push_back(PathPointAt(lat, lon, tz, y, m, d, h));
  g.marker = PathPointAt(lat, lon, tz, y, m, d, markerHour);
  auto elev = [&](double hour) { return forma::SunPositionLocal(lat, lon, tz, y, m, d, hour).elevationDeg; };
  auto cross = [&](double a, double b) {  // bisection of the sign change of the elevation between a and b (hours)
    const bool up = elev(b) > 0;
    for (int i = 0; i < 40; ++i) {
      const double mid = 0.5 * (a + b);
      if ((elev(mid) > 0) == up) b = mid;
      else a = mid;
    }
    return 0.5 * (a + b);
  };
  bool any_up = false, any_down = false;
  double prev = elev(0.0);
  (prev > 0 ? any_up : any_down) = true;
  for (int k = 1; k <= 1440; ++k) {  // one-minute scan
    const double e = elev(k / 60.0);
    (e > 0 ? any_up : any_down) = true;
    if (prev <= 0 && e > 0 && std::isnan(g.sunriseHour)) g.sunriseHour = cross((k - 1) / 60.0, k / 60.0);
    if (prev > 0 && e <= 0) g.sunsetHour = cross((k - 1) / 60.0, k / 60.0);
    prev = e;
  }
  g.polarDay = any_up && !any_down;
  g.polarNight = any_down && !any_up;
  g.ok = true;
  return g;
}

// ------------------------------------------------------------------------------------------------------------------------------
// Shadow of a vertical pole of the given height standing at the origin: the tip of the shadow on level ground. The shadow points away
// from the sun, length = height / tan(elevation). No shadow (valid = false) when the sun is not above the horizon or the height is not > 0.
struct ShadowTip {
  bool valid = false;
  double x = 0, y = 0;
  double length = 0;
  double azimuthDeg = 0;  // direction the shadow points to, from north clockwise
};

inline ShadowTip PoleShadow(double height, const forma::SunPos& sun) {
  ShadowTip t;
  if (!(height > 0) || !(sun.elevationDeg > 0) || !(sun.dir.z > 0)) return t;
  const double k = height / sun.dir.z;
  t.valid = true;
  t.x = -sun.dir.x * k;
  t.y = -sun.dir.y * k;
  t.length = std::hypot(t.x, t.y);
  t.azimuthDeg = std::fmod(sun.azimuthDeg + 180.0, 360.0);
  return t;
}

// The shadow tips of a pole for every frame of a sun series (one entry per frame, in frame order).
inline std::vector<ShadowTip> PoleShadowSeries(double height, const SunSeries& series) {
  std::vector<ShadowTip> out;
  for (const SunFrame& f : series.frames) out.push_back(PoleShadow(height, f.sun));
  return out;
}

}  // namespace bim10
}  // namespace kernel
}  // namespace dino8
