#pragma once

// Outscape sun setting: where the sun is for a place, a date, a clock time and a model orientation, and how a camera keeps its
// sun setting in a gallery file. Header-only, built on ComputeSunPosition (Meeus, outscape_calc.h) and the point type of
// outscape_anim.h. Model space: x and y horizontal, z up; the north direction is given as the angle, clockwise seen from above,
// from the model +y axis to true north (0 means +y is north, 90 means north is +x and east is -y). So every sun azimuth, measured
// clockwise from the model +y axis, is the true azimuth plus the north angle.

#include <cmath>
#include <cstdio>
#include <sstream>
#include <string>
#include <vector>

#include "dino8/kernel/outscape_anim.h"
#include "dino8/kernel/outscape_calc.h"

namespace dino8::kernel::outscape {

struct SunSetting {
  int year = 2026, month = 6, day = 21;
  double clockHours = 12.0;       // local clock time, decimal hours
  double utcOffsetHours = 0.0;    // zone offset from UTC, east positive, standard time
  bool daylightSaving = false;    // the clock runs one hour ahead of standard time
  double latDeg = 0.0, lonDeg = 0.0;  // east positive
  double northAngleDeg = 0.0;     // see the file comment
};

inline SunPosition SunPositionOf(const SunSetting& s) {
  return ComputeSunPosition(s.year, s.month, s.day, s.clockHours, s.utcOffsetHours + (s.daylightSaving ? 1.0 : 0.0), s.latDeg, s.lonDeg);
}

// Unit vector from the origin toward the sun in model space. With azimuth A (from north, clockwise) and elevation E the sun is at
// east = sin A cos E, north = cos A cos E, up = sin E in the true frame; the horizontal part is turned clockwise by the north angle
// a (seen from above): x = east cos a + north sin a, y = north cos a - east sin a.
inline Pt3 SunDirection(const SunSetting& s) {
  const SunPosition p = SunPositionOf(s);
  const double az = p.azimuthDeg * kDegToRad, el = p.elevationDeg * kDegToRad, a = s.northAngleDeg * kDegToRad;
  const double east = std::sin(az) * std::cos(el), north = std::cos(az) * std::cos(el);
  return {east * std::cos(a) + north * std::sin(a), north * std::cos(a) - east * std::sin(a), std::sin(el)};
}

// A camera of the gallery: a name, a position and target, and its own sun setting.
struct GalleryCamera {
  std::string name;
  Pt3 position, target;
  SunSetting sun;
};

// Text form, one camera per line (names escaped as in the timeline file, numbers with 17 significant digits):
//   dino8-gallery 1
//   camera <name> <px> <py> <pz> <tx> <ty> <tz> <year> <month> <day> <clock> <utc> <dst 0|1> <lat> <lon> <north>
inline std::string SerializeGallery(const std::vector<GalleryCamera>& cams) {
  std::ostringstream o;
  o << "dino8-gallery 1\n";
  char buf[512];
  for (const GalleryCamera& c : cams) {
    std::snprintf(buf, sizeof buf, " %.17g %.17g %.17g %.17g %.17g %.17g %d %d %d %.17g %.17g %d %.17g %.17g %.17g\n", c.position.x, c.position.y,
                  c.position.z, c.target.x, c.target.y, c.target.z, c.sun.year, c.sun.month, c.sun.day, c.sun.clockHours, c.sun.utcOffsetHours,
                  c.sun.daylightSaving ? 1 : 0, c.sun.latDeg, c.sun.lonDeg, c.sun.northAngleDeg);
    o << "camera " << EscapeToken(c.name) << buf;
  }
  return o.str();
}

inline bool ParseGallery(const std::string& text, std::vector<GalleryCamera>* out, std::string* error) {
  auto fail = [&](const char* why) {
    if (error) *error = why;
    return false;
  };
  std::istringstream in(text);
  std::string line;
  if (!std::getline(in, line) || line != "dino8-gallery 1") return fail("bad header");
  std::vector<GalleryCamera> cams;
  while (std::getline(in, line)) {
    if (line.empty()) continue;
    std::istringstream l(line);
    std::string tag, name;
    GalleryCamera c;
    int dst = 0;
    if (!(l >> tag >> name) || tag != "camera") return fail("bad camera line");
    if (!UnescapeToken(name, &c.name)) return fail("bad name escape");
    if (!(l >> c.position.x >> c.position.y >> c.position.z >> c.target.x >> c.target.y >> c.target.z >> c.sun.year >> c.sun.month >> c.sun.day >>
          c.sun.clockHours >> c.sun.utcOffsetHours >> dst >> c.sun.latDeg >> c.sun.lonDeg >> c.sun.northAngleDeg))
      return fail("bad camera values");
    if (dst != 0 && dst != 1) return fail("bad daylight saving flag");
    if (c.sun.month < 1 || c.sun.month > 12 || c.sun.day < 1 || c.sun.day > 31) return fail("bad date");
    c.sun.daylightSaving = dst == 1;
    cams.push_back(c);
  }
  *out = std::move(cams);
  return true;
}

}  // namespace dino8::kernel::outscape
