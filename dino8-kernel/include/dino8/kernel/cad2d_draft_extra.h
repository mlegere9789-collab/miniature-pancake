#pragma once

// Drafting helpers of the 2D kernel (header only, namespace dino8::kernel::cad2d::dx), written from public standards and mathematics:
//  * text control codes (%%d, %%p, %%c), the \U+XXXX escape and the named symbols, expanded to UTF-8 (code points from the Unicode charts);
//  * calendar <-> Julian date conversions on the proleptic Gregorian calendar and the weekday of a Julian day;
//  * the 2D isometric planes: their axes, the cycling order, the isocircle direction and the cursor constraint;
//  * snap points on a rotated grid with its own origin;
//  * linetype (LIN) files: parsing definitions "*NAME,description" + "A,dash,space,dot,..." and writing a new one.

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_sysvars.h"

namespace dino8::kernel::cad2d::dx {

// ===========================================================================================================================
// Text control codes.
inline void AppendUtf8(std::string& out, unsigned cp) {
  if (cp < 0x80) {
    out += static_cast<char>(cp);
  } else if (cp < 0x800) {
    out += static_cast<char>(0xC0 | (cp >> 6));
    out += static_cast<char>(0x80 | (cp & 0x3F));
  } else if (cp < 0x10000) {
    out += static_cast<char>(0xE0 | (cp >> 12));
    out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
    out += static_cast<char>(0x80 | (cp & 0x3F));
  } else {
    out += static_cast<char>(0xF0 | (cp >> 18));
    out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
    out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
    out += static_cast<char>(0x80 | (cp & 0x3F));
  }
}
inline int HexDigit(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}
// %%d degree, %%p plus-minus, %%c diameter (letter in either case) and \U+ followed by four hexadecimal digits become the symbol (UTF-8);
// anything else, including a \U+ with fewer than four hex digits, is kept as written.
inline std::string ExpandTextCodes(const std::string& in) {
  std::string out;
  size_t i = 0;
  while (i < in.size()) {
    if (in[i] == '%' && i + 2 < in.size() && in[i + 1] == '%') {
      const char c = static_cast<char>(std::tolower(static_cast<unsigned char>(in[i + 2])));
      if (c == 'd') { AppendUtf8(out, 0x00B0); i += 3; continue; }
      if (c == 'p') { AppendUtf8(out, 0x00B1); i += 3; continue; }
      if (c == 'c') { AppendUtf8(out, 0x2300); i += 3; continue; }
    }
    if (in[i] == '\\' && i + 6 < in.size() && in[i + 1] == 'U' && in[i + 2] == '+') {
      unsigned cp = 0;
      bool ok = true;
      for (int k = 0; k < 4; ++k) {
        const int h = HexDigit(in[i + 3 + k]);
        if (h < 0) { ok = false; break; }
        cp = cp * 16 + static_cast<unsigned>(h);
      }
      if (ok) { AppendUtf8(out, cp); i += 7; continue; }
    }
    out += in[i++];
  }
  return out;
}
// The code point of a named symbol of the text editor's symbol menu (names compared without regard to case); 0 when unknown.
inline unsigned SymbolCodePoint(const std::string& name) {
  struct S { const char* n; unsigned cp; };
  static const S table[] = {{"degrees", 0x00B0}, {"plus/minus", 0x00B1}, {"diameter", 0x2300}, {"almost equal", 0x2248}, {"angle", 0x2220}, {"centerline", 0x2104},
                            {"delta", 0x0394}, {"electrical phase", 0x0278}, {"identity", 0x2261}, {"not equal", 0x2260}, {"ohm", 0x2126}, {"omega", 0x03A9},
                            {"property line", 0x214A}, {"subscript 2", 0x2082}, {"squared", 0x00B2}, {"cubed", 0x00B3}};
  std::string l = name;
  for (char& c : l) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  for (const S& s : table)
    if (l == s.n) return s.cp;
  return 0;
}

// ===========================================================================================================================
// Julian dates (proleptic Gregorian calendar). Day number counted from 1970-01-01 by the standard civil-date algorithm.
namespace detail {
inline long long DaysFromCivil(long long y, int m, int d) {
  y -= m <= 2;
  const long long era = (y >= 0 ? y : y - 399) / 400;
  const long long yoe = y - era * 400;
  const long long doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const long long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + doe - 719468;
}
inline void CivilFromDays(long long z, long long& y, int& m, int& d) {
  z += 719468;
  const long long era = (z >= 0 ? z : z - 146096) / 146097;
  const long long doe = z - era * 146097;
  const long long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  y = yoe + era * 400;
  const long long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const long long mp = (5 * doy + 2) / 153;
  d = static_cast<int>(doy - (153 * mp + 2) / 5 + 1);
  m = static_cast<int>(mp < 10 ? mp + 3 : mp - 9);
  y += m <= 2;
}
}  // namespace detail
inline double CalendarToJulian(int year, int month, int day, int hour, int minute, double second) {
  const double days = static_cast<double>(detail::DaysFromCivil(year, month, day));
  return 2440587.5 + days + (hour * 3600.0 + minute * 60.0 + second) / 86400.0;
}
inline void JulianToCalendar(double jd, int& year, int& month, int& day, int& hour, int& minute, double& second) {
  const double shifted = jd - 2440587.5;
  long long days = static_cast<long long>(std::floor(shifted));
  double sod = std::round((shifted - static_cast<double>(days)) * 86400.0 * 1000.0) / 1000.0;  // seconds of the day, to the millisecond
  if (sod >= 86400.0) { sod -= 86400.0; ++days; }
  long long y = 0;
  detail::CivilFromDays(days, y, month, day);
  year = static_cast<int>(y);
  hour = static_cast<int>(sod / 3600.0);
  sod -= hour * 3600.0;
  minute = static_cast<int>(sod / 60.0);
  second = sod - minute * 60.0;
}
// Day of the week of a Julian day: 0 Sunday, 1 Monday, ... 6 Saturday.
inline int JulianWeekday(double jd) {
  const long long n = static_cast<long long>(std::floor(jd + 0.5));
  return static_cast<int>(((n + 1) % 7 + 7) % 7);
}

// ===========================================================================================================================
// 2D isometric planes.
enum class IsoPlane { Left, Top, Right };
inline IsoPlane NextIsoPlane(IsoPlane p) {
  if (p == IsoPlane::Left) return IsoPlane::Top;
  if (p == IsoPlane::Top) return IsoPlane::Right;
  return IsoPlane::Left;
}
// Ctrl+E and F5 advance the plane.
inline bool IsIsoPlaneKey(const std::string& key) {
  std::string k = key;
  for (char& c : k) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return k == "ctrl+e" || k == "f5";
}
// The two directions (degrees) that the cursor, snap and grid follow: with isometric snap the axes of the plane, otherwise 0 and 90.
inline void CursorAxesDeg(bool isometric, IsoPlane p, double& a1, double& a2) {
  if (!isometric) { a1 = 0; a2 = 90; return; }
  if (p == IsoPlane::Top) { a1 = 30; a2 = 150; }
  else if (p == IsoPlane::Left) { a1 = 90; a2 = 150; }
  else { a1 = 30; a2 = 90; }
}
// Polar tracking directions: both senses of both axes, in increasing order.
inline std::vector<double> PolarAnglesDeg(bool isometric, IsoPlane p) {
  double a1 = 0, a2 = 0;
  CursorAxesDeg(isometric, p, a1, a2);
  // a1 < a2 < a1 + 180 < a2 + 180 for every plane, so the list is already in increasing order
  return {a1, a2, a1 + 180.0, a2 + 180.0};
}
// Direction (degrees, 0 up to but not including 180) of the major axis of an isocircle drawn in the plane.
inline double IsocircleMajorAxisDeg(IsoPlane p) {
  if (p == IsoPlane::Top) return 0;
  if (p == IsoPlane::Right) return 60;
  return 120;
}
// Orthogonal constraint: the cursor offset from `base` is projected onto whichever axis of the plane it lies closer to (the first on a tie).
inline void IsoConstrain(bool isometric, IsoPlane p, double bx, double by, double cx, double cy, double& ox, double& oy) {
  double a1 = 0, a2 = 0;
  CursorAxesDeg(isometric, p, a1, a2);
  const double r = 3.14159265358979323846 / 180.0;
  const double dx = cx - bx, dy = cy - by;
  const double d1 = dx * std::cos(a1 * r) + dy * std::sin(a1 * r), d2 = dx * std::cos(a2 * r) + dy * std::sin(a2 * r);
  if (std::fabs(d1) >= std::fabs(d2)) { ox = bx + d1 * std::cos(a1 * r); oy = by + d1 * std::sin(a1 * r); }
  else { ox = bx + d2 * std::cos(a2 * r); oy = by + d2 * std::sin(a2 * r); }
}

// ===========================================================================================================================
// Snap on a rotated grid: nodes at base + i x sx x u + j x sy x v with u = (cos a, sin a), v = (-sin a, cos a). False for a spacing <= 0.
inline bool SnapToRotatedGrid(double cx, double cy, double bx, double by, double sx, double sy, double angle_deg, double& ox, double& oy) {
  if (!(sx > 0) || !(sy > 0)) return false;
  const double a = angle_deg * 3.14159265358979323846 / 180.0;
  const double ux = std::cos(a), uy = std::sin(a), vx = -std::sin(a), vy = std::cos(a);
  const double dx = cx - bx, dy = cy - by;
  const double i = std::round((dx * ux + dy * uy) / sx), j = std::round((dx * vx + dy * vy) / sy);
  ox = bx + i * sx * ux + j * sy * vx;
  oy = by + i * sx * uy + j * sy * vy;
  return true;
}

// ===========================================================================================================================
// Linetype (LIN) files. A definition is "*NAME,description" followed by "A,e1,e2,..." where a positive length is a dash, a negative one a
// space and 0 a dot; lines starting with ';' are comments. A definition without a pattern line, or with a pattern that is not alignment A
// or has a non-number, is skipped.
struct Linetype {
  std::string name, description;
  std::vector<double> pattern;
};
inline std::string TrimLin(const std::string& s) {
  size_t a = 0, b = s.size();
  while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
  while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
  return s.substr(a, b - a);
}
inline std::vector<Linetype> ParseLin(const std::string& text) {
  std::vector<Linetype> out;
  std::istringstream in(text);
  std::string line;
  Linetype cur;
  bool open = false;
  while (std::getline(in, line)) {
    line = TrimLin(line);
    if (line.empty() || line[0] == ';') continue;
    if (line[0] == '*') {
      const size_t comma = line.find(',');
      cur = Linetype();
      cur.name = TrimLin(line.substr(1, comma == std::string::npos ? std::string::npos : comma - 1));
      cur.description = comma == std::string::npos ? "" : TrimLin(line.substr(comma + 1));
      open = !cur.name.empty();
      continue;
    }
    if (!open) continue;
    open = false;
    if (line.size() < 2 || (line[0] != 'A' && line[0] != 'a') || line[1] != ',') continue;
    std::vector<double> pat;
    bool ok = true;
    size_t pos = 2;
    while (pos <= line.size()) {
      const size_t comma = line.find(',', pos);
      const std::string part = TrimLin(line.substr(pos, comma == std::string::npos ? std::string::npos : comma - pos));
      char* end = nullptr;
      const double v = std::strtod(part.c_str(), &end);
      if (part.empty() || end == part.c_str() || *end != '\0' || !std::isfinite(v)) { ok = false; break; }
      pat.push_back(v);
      if (comma == std::string::npos) break;
      pos = comma + 1;
    }
    if (!ok || pat.empty()) continue;
    cur.pattern = pat;
    out.push_back(cur);
  }
  return out;
}
// One repeat of the pattern: the sum of the absolute lengths.
inline double LinPatternLength(const std::vector<double>& pattern) {
  double s = 0;
  for (double e : pattern) s += std::fabs(e);
  return s;
}
inline const Linetype* FindLinetype(const std::vector<Linetype>& list, const std::string& name) {
  auto up = [](std::string s) { for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c))); return s; };
  for (const Linetype& l : list)
    if (up(l.name) == up(name)) return &l;
  return nullptr;
}
// The two lines of a new simple linetype. Refused (empty text) for a name that is empty or has a comma or a line break, a description
// longer than 47 characters (or with a line break), or an empty pattern.
inline std::string FormatLinDefinition(const std::string& name, const std::string& description, const std::vector<double>& pattern) {
  if (name.empty() || name.find_first_of(",\r\n") != std::string::npos) return "";
  if (description.size() > 47 || description.find_first_of("\r\n") != std::string::npos) return "";
  if (pattern.empty()) return "";
  std::string s = "*" + name + "," + description + "\nA";
  for (double e : pattern) {
    char b[48];
    std::snprintf(b, sizeof b, ",%.10g", e);
    s += b;
  }
  return s + "\n";
}
// Appends a new definition to the text of a LIN file; false (text unchanged) when the definition is refused or the name already exists.
inline bool AppendLinetype(std::string& file_text, const std::string& name, const std::string& description, const std::vector<double>& pattern) {
  const std::string def = FormatLinDefinition(name, description, pattern);
  if (def.empty()) return false;
  if (FindLinetype(ParseLin(file_text), name)) return false;
  if (!file_text.empty() && file_text.back() != '\n') file_text += "\n";
  file_text += def;
  return true;
}

// Makes a linetype the current one (CELTYPE): BYLAYER, BYBLOCK and CONTINUOUS are always there, any other name must be among the loaded
// definitions; the name is stored as written in the file. A name that is not loaded is refused and CELTYPE is unchanged.
inline bool SetCurrentLinetype(sv::Store& s, const std::vector<Linetype>& loaded, const std::string& name) {
  std::string u = name;
  for (char& c : u) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  if (u == "BYLAYER" || u == "BYBLOCK" || u == "CONTINUOUS") return s.SetText("CELTYPE", u) == sv::Res::Ok;
  const Linetype* l = FindLinetype(loaded, name);
  return l && s.SetText("CELTYPE", l->name) == sv::Res::Ok;
}

}  // namespace dino8::kernel::cad2d::dx
