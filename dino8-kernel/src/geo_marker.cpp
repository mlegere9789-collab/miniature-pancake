#include "dino8/kernel/geo_marker.h"

#include <cmath>
#include <cctype>
#include <cstdlib>

namespace dino8::kernel {

namespace {

bool Fail(std::string* error, const std::string& message) {
  if (error) *error = message;
  return false;
}

bool IsSpace(char c) { return c == ' ' || c == '\t'; }
bool IsDigit(char c) { return c >= '0' && c <= '9'; }

struct Scanner {
  const std::string& s;
  size_t i = 0;
  explicit Scanner(const std::string& text) : s(text) {}
  void SkipSpace() {
    while (i < s.size() && IsSpace(s[i])) ++i;
  }
  bool End() const { return i >= s.size(); }
  // digits [. digits] or . digits; returns false when there is no number at the cursor.
  bool Number(double& v, bool& has_point) {
    const size_t start = i;
    size_t k = i;
    size_t digits = 0;
    has_point = false;
    while (k < s.size() && IsDigit(s[k])) { ++k; ++digits; }
    if (k < s.size() && s[k] == '.') {
      has_point = true;
      ++k;
      while (k < s.size() && IsDigit(s[k])) { ++k; ++digits; }
    }
    if (digits == 0) return false;
    v = std::strtod(s.substr(start, k - start).c_str(), nullptr);
    i = k;
    return true;
  }
};

}  // namespace

bool ParseGeoAngle(const std::string& text, GeoAxis axis, double& out_degrees, std::string* error) {
  const bool lat = axis == GeoAxis::Latitude;
  const char* name = lat ? "latitude" : "longitude";
  Scanner sc(text);
  sc.SkipSpace();
  double sign = 1.0;
  bool signed_entry = false;
  if (!sc.End() && (text[sc.i] == '+' || text[sc.i] == '-')) {
    signed_entry = true;
    if (text[sc.i] == '-') sign = -1.0;
    ++sc.i;
    sc.SkipSpace();
  }
  double first = 0;
  bool has_point = false;
  if (!sc.Number(first, has_point)) return Fail(error, std::string("no number in the ") + name);
  double degrees = first, minutes = 0, seconds = 0;
  bool dms = false;
  sc.SkipSpace();
  const char c = sc.End() ? '\0' : text[sc.i];
  const bool deg_mark = c == 'd' || c == 'D' || (static_cast<unsigned char>(c) == 0xC2 && sc.i + 1 < text.size() && static_cast<unsigned char>(text[sc.i + 1]) == 0xB0);
  if (deg_mark) {
    dms = true;
    if (has_point) return Fail(error, std::string("the degrees of a ") + name + " in degrees, minutes, seconds are a whole number");
    sc.i += (c == 'd' || c == 'D') ? 1 : 2;
    sc.SkipSpace();
    double m = 0;
    bool point = false;
    const size_t before = sc.i;
    if (sc.Number(m, point)) {
      sc.SkipSpace();
      if (sc.End() || text[sc.i] != '\'' || point) {
        // a number here must be minutes ending in ' and whole
        return Fail(error, std::string("the minutes of the ") + name + " need a whole number and the mark '");
      }
      if (m >= 60) return Fail(error, std::string("the minutes of the ") + name + " are 0 to 59");
      minutes = m;
      ++sc.i;
      sc.SkipSpace();
      double sec = 0;
      bool spoint = false;
      if (sc.Number(sec, spoint)) {
        sc.SkipSpace();
        if (sc.End() || text[sc.i] != '"') return Fail(error, std::string("the seconds of the ") + name + " need the mark \"");
        if (sec >= 60) return Fail(error, std::string("the seconds of the ") + name + " are below 60");
        seconds = sec;
        ++sc.i;
      }
    } else {
      sc.i = before;
    }
  }
  sc.SkipSpace();
  // hemisphere letter
  bool negative_letter = false, letter = false;
  if (!sc.End()) {
    const char h = static_cast<char>(std::toupper(static_cast<unsigned char>(text[sc.i])));
    const bool ok_letter = lat ? (h == 'N' || h == 'S') : (h == 'E' || h == 'W');
    if (!ok_letter) return Fail(error, std::string("unexpected text in the ") + name);
    letter = true;
    negative_letter = (h == 'S' || h == 'W');
    ++sc.i;
    sc.SkipSpace();
    if (!sc.End()) return Fail(error, std::string("text after the hemisphere letter of the ") + name);
  }
  if (letter && signed_entry) return Fail(error, std::string("a sign and a hemisphere letter together in the ") + name);
  double value = degrees + minutes / 60.0 + seconds / 3600.0;
  if (negative_letter) sign = -1.0;
  value *= sign;
  const double limit = lat ? 90.0 : 180.0;
  if (!(std::fabs(value) <= limit)) return Fail(error, std::string("the ") + name + " is outside -" + (lat ? "90" : "180") + " to +" + (lat ? "90" : "180"));
  (void)dms;
  out_degrees = value;
  return true;
}

bool MakeGeoPosition(const std::string& latitude_text, const std::string& longitude_text, bool drawing_has_location, GeoPosition& out, std::string* error) {
  if (!drawing_has_location) return Fail(error, "the drawing has no geographic location data");
  double lat = 0, lon = 0;
  if (!ParseGeoAngle(latitude_text, GeoAxis::Latitude, lat, error)) return false;
  if (!ParseGeoAngle(longitude_text, GeoAxis::Longitude, lon, error)) return false;
  out.latitude = lat;
  out.longitude = lon;
  return true;
}

}  // namespace dino8::kernel
