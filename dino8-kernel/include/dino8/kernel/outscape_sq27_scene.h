#pragma once

// Outscape wave 27, scene: the illuminance of many lights on a surface (and the image of it), the colour variation of grass blades, and the atmosphere stored with each saved view. Header-only and free of
// the document model, like outscape_calc.h. Lengths in metres.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <string>
#include <vector>

#include "dino8/kernel/outscape_anim.h"
#include "dino8/kernel/outscape_scatter.h"
#include "dino8/kernel/outscape_shade.h"

namespace dino8::kernel::outscape {

// ---- Many lights ------------------------------------------------------------------------------------------------------------------------
// A point light of `candela` (equal in all directions). The illuminance in lux that a set of them makes at the point p of a surface with the normal n (any length, not zero) is the sum of the single-light values
// candela cos(theta) / d^2, where d is the distance to the light and theta the angle between n and the direction to the light; a light behind the surface (cos below 0), a light at the point itself (d = 0), a light
// with negative or not-a-number candela, and a normal of length 0 give nothing. Light is additive: the set gives the sum of its single lights, in the same order of magnitude whatever their number.
struct PointLight { Pt3 position; double candela = 0.0; };
inline double LightsIlluminance(const std::vector<PointLight>& lights, const Pt3& p, const Pt3& n) {
  const double nl = Norm(n);
  double e = 0.0;
  for (const PointLight& l : lights) {
    if (!(l.candela > 0.0)) continue;
    const Pt3 d = l.position - p;
    const double dist2 = Dot(d, d);
    // A normal of length 0 or a light at the point itself makes this 0 / 0, a number that is not a number: it is not above 0, so such a light adds nothing.
    const double cosTheta = Dot(d, n) / (std::sqrt(dist2) * nl);
    if (cosTheta > 0.0) e += l.candela * cosTheta / dist2;
  }
  return e;
}
// The illuminance image of a horizontal plane z = 0 facing up: pixel (i, j) (row j from the top, row-major, width x height pixels, `pitch` metres apart) lies at x = (i + 1/2) pitch, y = (j + 1/2) pitch.
// A size or pitch that is not positive gives an empty image.
inline std::vector<double> LightsIlluminanceImage(const std::vector<PointLight>& lights, int width, int height, double pitch) {
  if (!(pitch > 0.0)) return {};
  const int w = std::max(width, 0), h = std::max(height, 0);
  std::vector<double> img(static_cast<size_t>(w) * static_cast<size_t>(h));
  for (int j = 0; j < h; ++j)
    for (int i = 0; i < w; ++i) img[static_cast<size_t>(j) * static_cast<size_t>(w) + static_cast<size_t>(i)] = LightsIlluminance(lights, {(i + 0.5) * pitch, (j + 0.5) * pitch, 0.0}, {0.0, 0.0, 1.0});
  return img;
}

// ---- Blade colour variation -------------------------------------------------------------------------------------------------------------
// Blade `index` of a field with the random `seed` gets its own colour around the base colour: the SplitMix64 generator (outscape_scatter.h) is started at the state seed xor (index x 0xD1B54A32D192ED03)
// (not seed + index x gamma, which would make blade i + 1 repeat the numbers of blade i shifted by one), its first output is dropped and the next three give u_r, u_g, u_b in [-1, 1) as 2 x UnitFromBits - 1; each channel is the base channel plus variation x u, limited to 0 .. 1. A variation of 0 (or below, or not a number) gives the base colour for every
// blade; the same seed and index always give the same colour; the variation is the largest deviation of any channel that is not limited.
inline Rgb3 BladeColour(const Rgb3& base, double variation, uint64_t seed, uint64_t index) {
  const double v = std::isnan(variation) || variation < 0.0 ? 0.0 : variation;
  uint64_t state = seed ^ (index * 0xD1B54A32D192ED03ull);
  (void)SplitMix64Next(&state);
  auto channel = [&](double c) {
    const double u = 2.0 * UnitFromBits(SplitMix64Next(&state)) - 1.0;
    return std::min(std::max(c + v * u, 0.0), 1.0);
  };
  const double r = channel(base.r), g = channel(base.g), b = channel(base.b);
  return {r, g, b};
}

// ---- Atmosphere of a saved view -------------------------------------------------------------------------------------------------------------
// Each saved view keeps its own date, time of day, cloud cover and fog: a name, the date (year 1 .. 9999, month, day of that month), the clock time in decimal hours (0 up to, not including, 24), the cloud cover
// 0 .. 1 and the fog density 0 .. 1. Text form, one view per line, in order:
//   view "<name>" date=YYYY-MM-DD time=<hours, 6 decimals> clouds=<6 decimals> fog=<6 decimals>
// with the name written between double quotes, a backslash, a double quote, a line feed and a carriage return in it escaped as \\, \", \n and \r. Reading refuses a line that is not of this form, a field that is
// missing, doubled or out of range (month 13, 30 February, hour 24, clouds 1.5, an empty name is allowed) and a name that is not closed, with a message that names the line; the output is left as it was.
struct SavedViewAtmosphere {
  std::string name;
  int year = 2026, month = 6, day = 21;
  double hours = 12.0, clouds = 0.0, fog = 0.0;
};
inline bool ViewDateValid(int year, int month, int day) {
  if (year < 1 || year > 9999 || month < 1 || month > 12 || day < 1) return false;
  static const int dim[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  const bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
  return day <= dim[month - 1] + ((month == 2 && leap) ? 1 : 0);
}
inline std::string SerializeViewAtmospheres(const std::vector<SavedViewAtmosphere>& views) {
  std::string out;
  for (const SavedViewAtmosphere& v : views) {
    std::string name;
    for (char c : v.name) {
      if (c == '\\') name += "\\\\";
      else if (c == '"') name += "\\\"";
      else if (c == '\n') name += "\\n";
      else if (c == '\r') name += "\\r";
      else name.push_back(c);
    }
    char buf[160];
    std::snprintf(buf, sizeof buf, " date=%04d-%02d-%02d time=%.6f clouds=%.6f fog=%.6f\n", v.year, v.month, v.day, v.hours, v.clouds, v.fog);
    out += "view \"" + name + "\"" + buf;
  }
  return out;
}
inline bool ParseViewAtmospheres(const std::string& text, std::vector<SavedViewAtmosphere>* out, std::string* error) {
  std::vector<SavedViewAtmosphere> views;
  auto fail = [&](int line, const char* why) {
    if (error) *error = "line " + std::to_string(line) + ": " + why;
    return false;
  };
  size_t pos = 0;
  int lineNo = 0;
  while (pos < text.size()) {
    size_t eol = text.find('\n', pos);
    if (eol == std::string::npos) eol = text.size();
    const std::string line = text.substr(pos, eol - pos);
    pos = eol + 1;
    ++lineNo;
    if (line.empty()) continue;
    if (line.compare(0, 6, "view \"") != 0) return fail(lineNo, "a view line starts with view and a quoted name");
    SavedViewAtmosphere v;
    size_t i = 6;
    bool closed = false;
    while (i < line.size()) {
      const char c = line[i++];
      if (c == '"') { closed = true; break; }
      if (c == '\\') {
        if (i >= line.size()) return fail(lineNo, "the name is not closed");
        const char e = line[i++];
        if (e == '\\' || e == '"') v.name.push_back(e);
        else if (e == 'n') v.name.push_back('\n');
        else if (e == 'r') v.name.push_back('\r');
        else return fail(lineNo, "unknown escape in the name");
      } else {
        v.name.push_back(c);
      }
    }
    if (!closed) return fail(lineNo, "the name is not closed");
    std::istringstream rest(line.substr(i));
    std::string field;
    bool haveDate = false, haveTime = false, haveClouds = false, haveFog = false;
    while (rest >> field) {
      const size_t eq = field.find('=');
      if (eq == std::string::npos) return fail(lineNo, "a field is not of the form key=value");
      const std::string key = field.substr(0, eq), val = field.substr(eq + 1);
      if (key == "date") {
        int y = 0, m = 0, d = 0;
        char tail = 0;
        if (haveDate || std::sscanf(val.c_str(), "%4d-%2d-%2d%c", &y, &m, &d, &tail) != 3 || val.size() != 10 || val[4] != '-' || val[7] != '-') return fail(lineNo, "bad or doubled date");
        if (!ViewDateValid(y, m, d)) return fail(lineNo, "the date does not exist");
        v.year = y; v.month = m; v.day = d;
        haveDate = true;
      } else if (key == "time" || key == "clouds" || key == "fog") {
        char* endp = nullptr;
        const double x = std::strtod(val.c_str(), &endp);
        if (val.empty() || *endp != '\0' || !std::isfinite(x)) return fail(lineNo, "a number is not valid");
        if (key == "time") {
          if (haveTime || x < 0.0 || !(x < 24.0)) return fail(lineNo, "the time is out of range or doubled");
          v.hours = x; haveTime = true;
        } else if (key == "clouds") {
          if (haveClouds || x < 0.0 || x > 1.0) return fail(lineNo, "the cloud cover is out of range or doubled");
          v.clouds = x; haveClouds = true;
        } else {
          if (haveFog || x < 0.0 || x > 1.0) return fail(lineNo, "the fog is out of range or doubled");
          v.fog = x; haveFog = true;
        }
      } else {
        return fail(lineNo, "unknown field");
      }
    }
    if (!(haveDate && haveTime && haveClouds && haveFog)) return fail(lineNo, "a field is missing");
    views.push_back(v);
  }
  *out = views;
  return true;
}

}  // namespace dino8::kernel::outscape
