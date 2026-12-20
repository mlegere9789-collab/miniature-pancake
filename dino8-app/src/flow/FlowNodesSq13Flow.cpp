// Register-row nodes (squad "flow", thirteenth wave): colour construction in explicit colour spaces (RGB, CIE XYZ, CIE Lab, and
// the Combine / Separate Color pair with RGB, HSV and HSL modes), two text utilities (Find in String, Slice String) and the date
// and time components (Construct Date, Construct Time, Interpolate Date, Date). Every behaviour here has a headless oracle in
// dino8-kernel/tests/extra/sq13_flow_*.cpp: a hand-worked table, a published standard or a separate derivation written in the
// test, never read back from this code. Where a description leaves a corner open, the choice made is stated in the node's
// description text.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "flow/FlowBlenderCommon.h"
#include "flow/FlowGraph.h"

namespace dino8::flow {

namespace {

PortDef In(std::string name, Kind k, Access acc = Access::Item, Value def = Value::Null(), bool optional = false) {
  PortDef p; p.name = name; p.nick = name; p.kind = k; p.access = acc; p.def = std::move(def); p.optional = optional; return p;
}
PortDef Out(std::string name, Kind k) { PortDef p; p.name = name; p.nick = name; p.kind = k; return p; }

// ------------------------------------------------------------------------------------------------------------ sRGB / CIE
// The sRGB colour space of IEC 61966-2-1: primaries R (0.64, 0.33), G (0.30, 0.60), B (0.15, 0.06) and white point D65
// (x = 0.3127, y = 0.3290) in CIE xy. The matrix from linear RGB to XYZ is solved from these chromaticities, so white (1,1,1)
// maps to the white point exactly and Y is relative luminance (white = 1).
struct Mat3 { double m[3][3]; };

Mat3 Inverse3(const Mat3& a) {
  const double (*m)[3] = a.m;
  const double c00 = m[1][1] * m[2][2] - m[1][2] * m[2][1];
  const double c01 = m[1][2] * m[2][0] - m[1][0] * m[2][2];
  const double c02 = m[1][0] * m[2][1] - m[1][1] * m[2][0];
  const double det = m[0][0] * c00 + m[0][1] * c01 + m[0][2] * c02;
  Mat3 r;
  r.m[0][0] = c00 / det;
  r.m[1][0] = c01 / det;
  r.m[2][0] = c02 / det;
  r.m[0][1] = (m[0][2] * m[2][1] - m[0][1] * m[2][2]) / det;
  r.m[1][1] = (m[0][0] * m[2][2] - m[0][2] * m[2][0]) / det;
  r.m[2][1] = (m[0][1] * m[2][0] - m[0][0] * m[2][1]) / det;
  r.m[0][2] = (m[0][1] * m[1][2] - m[0][2] * m[1][1]) / det;
  r.m[1][2] = (m[0][2] * m[1][0] - m[0][0] * m[1][2]) / det;
  r.m[2][2] = (m[0][0] * m[1][1] - m[0][1] * m[1][0]) / det;
  return r;
}

struct SrgbSpace {
  Mat3 to_xyz, from_xyz;
  double white[3];
  SrgbSpace() {
    const double px[3] = {0.64, 0.30, 0.15}, py[3] = {0.33, 0.60, 0.06};
    const double wx = 0.3127, wy = 0.3290;
    white[0] = wx / wy; white[1] = 1.0; white[2] = (1.0 - wx - wy) / wy;
    Mat3 p;
    for (int j = 0; j < 3; ++j) { p.m[0][j] = px[j] / py[j]; p.m[1][j] = 1.0; p.m[2][j] = (1.0 - px[j] - py[j]) / py[j]; }
    const Mat3 pi = Inverse3(p);
    double s[3];
    for (int i = 0; i < 3; ++i) s[i] = pi.m[i][0] * white[0] + pi.m[i][1] * white[1] + pi.m[i][2] * white[2];
    for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) to_xyz.m[i][j] = p.m[i][j] * s[j];
    from_xyz = Inverse3(to_xyz);
  }
};
const SrgbSpace& Srgb() { static const SrgbSpace s; return s; }

double SrgbEncode(double lin) { return lin <= 0.0031308 ? 12.92 * lin : 1.055 * std::pow(lin, 1.0 / 2.4) - 0.055; }

// Linear RGB (any real values) to a display colour: each channel is clamped to [0,1] and encoded; `clipped` (false on entry) is set when a clamp was needed.
Colour LinearToColour(const double* lin, double alpha, bool& clipped) {
  const double eps = 1e-9;
  double e[3];
  for (int i = 0; i < 3; ++i) {
    double v = lin[i];
    if (v < -eps || v > 1.0 + eps) clipped = true;
    v = std::clamp(v, 0.0, 1.0);
    e[i] = SrgbEncode(v);
  }
  return Colour{static_cast<float>(e[0]), static_cast<float>(e[1]), static_cast<float>(e[2]), static_cast<float>(std::clamp(alpha, 0.0, 1.0))};
}

Colour XyzToColour(double x, double y, double z, double alpha, bool& clipped) {
  const Mat3& m = Srgb().from_xyz;
  double lin[3];
  for (int i = 0; i < 3; ++i) lin[i] = m.m[i][0] * x + m.m[i][1] * y + m.m[i][2] * z;
  return LinearToColour(lin, alpha, clipped);
}

// CIE 1976 L*a*b* to XYZ against the white point of the space, with the exact constants epsilon = 216/24389 and kappa = 24389/27.
void LabToXyz(double L, double a, double b, double& x, double& y, double& z) {
  const double eps = 216.0 / 24389.0, kappa = 24389.0 / 27.0;
  L = std::clamp(L, 0.0, 100.0);
  const double fy = (L + 16.0) / 116.0;
  const double fx = fy + a / 500.0;
  const double fz = fy - b / 200.0;
  auto finv = [&](double f) { const double f3 = f * f * f; return f3 > eps ? f3 : (116.0 * f - 16.0) / kappa; };
  const double yr = L > kappa * eps ? fy * fy * fy : L / kappa;
  const SrgbSpace& s = Srgb();
  x = finv(fx) * s.white[0];
  y = yr * s.white[1];
  z = finv(fz) * s.white[2];
}

// ----------------------------------------------------------------------------------------------------- HSV / HSL helpers
double WrapUnit(double h) {
  if (!std::isfinite(h)) return 0.0;
  h -= std::floor(h);
  return h >= 1.0 ? 0.0 : h;
}

// RGB from hue (0..1), the chroma, and the minimum channel: the usual hexcone construction.
void HueChroma(double h, double chroma, double m, double& r, double& g, double& b) {
  const double h6 = WrapUnit(h) * 6.0;
  const int sector = static_cast<int>(std::floor(h6));
  const double f = h6 - sector;
  const double up = chroma * f, down = chroma * (1.0 - f);
  double rr = 0, gg = 0, bb = 0;
  switch (sector) {
    case 0: rr = chroma; gg = up; break;
    case 1: rr = down; gg = chroma; break;
    case 2: gg = chroma; bb = up; break;
    case 3: gg = down; bb = chroma; break;
    case 4: rr = up; bb = chroma; break;
    default: rr = chroma; bb = down; break;
  }
  r = rr + m; g = gg + m; b = bb + m;
}

void HsvToRgb(double h, double s, double v, double& r, double& g, double& b) {
  s = std::clamp(s, 0.0, 1.0);
  HueChroma(h, v * s, v - v * s, r, g, b);
}

void HslToRgbLocal(double h, double s, double l, double& r, double& g, double& b) {
  s = std::clamp(s, 0.0, 1.0);
  l = std::clamp(l, 0.0, 1.0);
  const double chroma = (1.0 - std::fabs(2.0 * l - 1.0)) * s;
  HueChroma(h, chroma, l - chroma / 2.0, r, g, b);
}

// Hue in 0..1 of an RGB triple (0 for greys).
double HueOf(double r, double g, double b) {
  const double mx = std::max({r, g, b}), mn = std::min({r, g, b});
  const double d = mx - mn;
  if (!(d > 0)) return 0.0;
  double h;
  if (mx == r) h = (g - b) / d;
  else if (mx == g) h = 2.0 + (b - r) / d;
  else h = 4.0 + (r - g) / d;
  return WrapUnit(h / 6.0);
}

// ------------------------------------------------------------------------------------------------------------ text helpers
// Code point starts of a UTF-8 string: the byte offset of every character, and the end offset as the last element.
std::vector<size_t> Utf8Starts(const std::string& s) {
  std::vector<size_t> v;
  for (size_t i = 0; i < s.size(); ++i) if ((static_cast<unsigned char>(s[i]) & 0xC0) != 0x80) v.push_back(i);
  v.push_back(s.size());
  return v;
}


// ------------------------------------------------------------------------------------------------------------ Unicode case
// Simple (one code point to one code point) case mapping of Latin-1, Latin Extended-A, Greek and Cyrillic letters, UnicodeData.txt values.
constexpr unsigned kRawByte = 0x200000;  // a byte that is not valid UTF-8 travels as kRawByte | byte

std::vector<unsigned> DecodeUtf8(const std::string& s) {
  std::vector<unsigned> out;
  for (size_t i = 0; i < s.size();) {
    const unsigned char b = static_cast<unsigned char>(s[i]);
    int n = b < 0x80 ? 1 : (b >> 5) == 6 ? 2 : (b >> 4) == 14 ? 3 : (b >> 3) == 30 ? 4 : 0;
    unsigned cp = n == 1 ? b : n == 2 ? (b & 0x1Fu) : n == 3 ? (b & 0x0Fu) : (b & 0x07u);
    bool ok = n > 0 && i + static_cast<size_t>(n) <= s.size();
    for (int k = 1; ok && k < n; ++k) {
      const unsigned char cb = static_cast<unsigned char>(s[i + static_cast<size_t>(k)]);
      if ((cb & 0xC0) != 0x80) ok = false; else cp = (cp << 6) | (cb & 0x3Fu);
    }
    if (!ok) { out.push_back(kRawByte | b); ++i; continue; }
    out.push_back(cp);
    i += static_cast<size_t>(n);
  }
  return out;
}

void AppendUtf8(std::string& s, unsigned cp) {
  if (cp >= kRawByte) { s += static_cast<char>(cp & 0xFF); return; }
  if (cp < 0x80) s += static_cast<char>(cp);
  else if (cp < 0x800) { s += static_cast<char>(0xC0 | (cp >> 6)); s += static_cast<char>(0x80 | (cp & 0x3F)); }
  else if (cp < 0x10000) { s += static_cast<char>(0xE0 | (cp >> 12)); s += static_cast<char>(0x80 | ((cp >> 6) & 0x3F)); s += static_cast<char>(0x80 | (cp & 0x3F)); }
  else { s += static_cast<char>(0xF0 | (cp >> 18)); s += static_cast<char>(0x80 | ((cp >> 12) & 0x3F)); s += static_cast<char>(0x80 | ((cp >> 6) & 0x3F)); s += static_cast<char>(0x80 | (cp & 0x3F)); }
}

// Latin Extended-A letters come in upper / lower pairs that alternate; in these blocks the lower letter is at an odd code point (even-first blocks) or an even one.
bool LatinExtAEvenIsUpper(unsigned c) { return (c >= 0x100 && c <= 0x137) || (c >= 0x14A && c <= 0x177); }
bool LatinExtAPaired(unsigned c) { return (c >= 0x100 && c <= 0x137 && c != 0x130 && c != 0x131) || (c >= 0x139 && c <= 0x148) || (c >= 0x14A && c <= 0x177) || (c >= 0x179 && c <= 0x17E); }

unsigned SimpleUpper(unsigned c, bool turkish) {
  if (turkish && c == 'i') return 0x130;
  if (c < 0x80) return c >= 'a' && c <= 'z' ? c - 32 : c;
  if (c >= 0xE0 && c <= 0xFE) return c == 0xF7 ? c : c - 32;
  if (c == 0xFF) return 0x178;
  if (c >= 0x100 && c <= 0x17F) {
    if (c == 0x131) return 'I';
    if (c == 0x17F) return 'S';
    if (!LatinExtAPaired(c)) return c;
    const bool is_lower = LatinExtAEvenIsUpper(c) ? (c % 2 == 1) : (c % 2 == 0);
    return is_lower ? c - 1 : c;
  }
  if (c == 0x3AC) return 0x386;
  if (c >= 0x3AD && c <= 0x3AF) return c - 37;
  if (c == 0x3CC) return 0x38C;
  if (c == 0x3CD || c == 0x3CE) return c - 63;
  if (c == 0x3C2) return 0x3A3;
  if ((c >= 0x3B1 && c <= 0x3C1) || (c >= 0x3C3 && c <= 0x3CB)) return c - 32;
  if (c >= 0x430 && c <= 0x44F) return c - 32;
  if (c >= 0x450 && c <= 0x45F) return c - 80;
  return c;
}

unsigned SimpleLower(unsigned c, bool turkish) {
  if (turkish && c == 'I') return 0x131;
  if (c < 0x80) return c >= 'A' && c <= 'Z' ? c + 32 : c;
  if (c >= 0xC0 && c <= 0xDE) return c == 0xD7 ? c : c + 32;
  if (c == 0x178) return 0xFF;
  if (c >= 0x100 && c <= 0x17F) {
    if (c == 0x130) return 'i';
    if (!LatinExtAPaired(c)) return c;
    const bool is_upper = LatinExtAEvenIsUpper(c) ? (c % 2 == 0) : (c % 2 == 1);
    return is_upper ? c + 1 : c;
  }
  if (c == 0x386) return 0x3AC;
  if (c >= 0x388 && c <= 0x38A) return c + 37;
  if (c == 0x38C) return 0x3CC;
  if (c == 0x38E || c == 0x38F) return c + 63;
  if ((c >= 0x391 && c <= 0x3A1) || (c >= 0x3A3 && c <= 0x3AB)) return c + 32;
  if (c >= 0x400 && c <= 0x40F) return c + 80;
  if (c >= 0x410 && c <= 0x42F) return c + 32;
  return c;
}

bool IsCasedLetter(unsigned c) {
  if (c < 0x80) return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
  return c == 0xDF || c == 0x138 || c == 0x149 || SimpleUpper(c, false) != c || SimpleLower(c, false) != c;
}

// ------------------------------------------------------------------------------------------------------------ date helpers
// Days since 1970-01-01 of a proleptic Gregorian civil date, and the inverse (the algorithms of H. Hinnant, public domain).
long long DaysFromCivil(long long y, int m, int d) {
  y -= m <= 2;  // year 1 is the smallest valid year, so y stays at 0 or above and the era is plain division
  const long long era = y / 400;
  const long long yoe = y - era * 400;
  const long long doy = (153LL * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const long long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + doe - 719468;
}

void CivilFromDays(long long z, long long& y, int& m, int& d) {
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

bool IsLeapYear(long long y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }

int DaysInMonth(long long y, int m) {
  static const int dm[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  return m == 2 && IsLeapYear(y) ? 29 : dm[m - 1];
}

bool CivilValid(long long y, long long m, long long d) {
  return y >= 1 && y <= 9999 && m >= 1 && m <= 12 && d >= 1 && d <= DaysInMonth(y, static_cast<int>(m));
}

// Seconds since 1970-01-01T00:00:00 of a valid civil date and time.
long long SecondsOf(long long y, int m, int d, int hh, int mm, int ss) { return DaysFromCivil(y, m, d) * 86400LL + hh * 3600LL + mm * 60LL + ss; }

std::string DateText(long long seconds) {
  long long days = seconds / 86400;
  long long rem = seconds % 86400;
  if (rem < 0) { rem += 86400; --days; }
  long long y; int m, d;
  CivilFromDays(days, y, m, d);
  char b[64];
  std::snprintf(b, sizeof b, "%04lld-%02d-%02dT%02d:%02d:%02d", y, m, d, static_cast<int>(rem / 3600), static_cast<int>(rem % 3600 / 60), static_cast<int>(rem % 60));
  return b;
}

bool Digits(const std::string& s, size_t pos, size_t n, int& out) {
  if (pos + n > s.size()) return false;
  int v = 0;
  for (size_t i = 0; i < n; ++i) {
    const char ch = s[pos + i];
    if (ch < '0' || ch > '9') return false;
    v = v * 10 + (ch - '0');
  }
  out = v;
  return true;
}

// Reads YYYY-MM-DD or YYYY-MM-DDThh:mm:ss (ISO 8601, no zone). Every field must be a valid calendar value.
bool ParseDate(const std::string& s, long long& seconds) {
  int y, mo, d, hh = 0, mi = 0, ss = 0;
  if (s.size() != 10 && s.size() != 19) return false;
  if (!Digits(s, 0, 4, y) || s[4] != '-' || !Digits(s, 5, 2, mo) || s[7] != '-' || !Digits(s, 8, 2, d)) return false;
  if (s.size() == 19) {
    if (s[10] != 'T' || !Digits(s, 11, 2, hh) || s[13] != ':' || !Digits(s, 14, 2, mi) || s[16] != ':' || !Digits(s, 17, 2, ss)) return false;
    if (hh > 23 || mi > 59 || ss > 59) return false;
  }
  if (!CivilValid(y, mo, d)) return false;
  seconds = SecondsOf(y, mo, d, hh, mi, ss);
  return true;
}

// ------------------------------------------------------------------------------------------------------------------ nodes
void AddColours() {
  Registry& r = Registry::Get();
  {
    NodeDef d; d.name = "Colour RGB"; d.nick = "RGB"; d.category = "Display"; d.subcategory = "Colour";
    d.description = "A colour from red, green, blue and alpha channels, each from 0 to 255 (values outside are clamped); the colour keeps channel / 255 as its stored fraction. "
                    "Defaults are black, fully opaque (alpha 255).";
    d.inputs = {In("Red", Kind::Number, Access::Item, Value::Number(0)), In("Green", Kind::Number, Access::Item, Value::Number(0)),
                In("Blue", Kind::Number, Access::Item, Value::Number(0)), In("Alpha", Kind::Number, Access::Item, Value::Number(255))};
    d.outputs = {Out("Colour", Kind::Colour)};
    d.eval = [](EvalContext& c) {
      auto ch = [&](int i, double fb) { return static_cast<float>(std::clamp(c.Num(i, fb), 0.0, 255.0) / 255.0); };
      c.Out(0, Value::ColourV(Colour{ch(0, 0), ch(1, 0), ch(2, 0), ch(3, 255)}));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Colour XYZ"; d.nick = "XYZ"; d.category = "Display"; d.subcategory = "Colour";
    d.description = "A colour from CIE 1931 XYZ tristimulus values with Y = 1 for white, in the sRGB space (IEC 61966-2-1: primaries 0.64,0.33 / 0.30,0.60 / 0.15,0.06 and the D65 white point x 0.3127, y 0.3290; "
                    "the white point therefore is X 0.95046, Y 1, Z 1.08906). XYZ becomes linear RGB through the matrix of the primaries, each channel is clamped to 0..1 and encoded with the sRGB curve. "
                    "A colour outside the gamut is clamped and the node carries a warning. Alpha is the opacity from 0 to 1.";
    d.inputs = {In("X", Kind::Number, Access::Item, Value::Number(0)), In("Y", Kind::Number, Access::Item, Value::Number(0)),
                In("Z", Kind::Number, Access::Item, Value::Number(0)), In("Alpha", Kind::Number, Access::Item, Value::Number(1))};
    d.outputs = {Out("Colour", Kind::Colour)};
    d.eval = [](EvalContext& c) {
      bool clipped = false;
      c.Out(0, Value::ColourV(XyzToColour(c.Num(0), c.Num(1), c.Num(2), c.Num(3, 1), clipped)));
      if (clipped) c.Warn("The colour lies outside the sRGB gamut and was clamped");
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Colour LAB"; d.nick = "LAB"; d.category = "Display"; d.subcategory = "Colour";
    d.description = "A colour from CIE 1976 L*a*b* (lightness L 0..100, clamped; a and b unbounded) relative to the D65 white point of sRGB (X 0.95046, Y 1, Z 1.08906). "
                    "Lab becomes XYZ with epsilon 216/24389 and kappa 24389/27, then linear RGB through the matrix of the sRGB primaries, and each channel is clamped to 0..1 and encoded with the sRGB curve. "
                    "A colour outside the gamut is clamped and the node carries a warning. Alpha is the opacity from 0 to 1.";
    d.inputs = {In("L", Kind::Number, Access::Item, Value::Number(0)), In("a", Kind::Number, Access::Item, Value::Number(0)),
                In("b", Kind::Number, Access::Item, Value::Number(0)), In("Alpha", Kind::Number, Access::Item, Value::Number(1))};
    d.outputs = {Out("Colour", Kind::Colour)};
    d.eval = [](EvalContext& c) {
      double x, y, z;
      LabToXyz(c.Num(0), c.Num(1), c.Num(2), x, y, z);
      bool clipped = false;
      c.Out(0, Value::ColourV(XyzToColour(x, y, z, c.Num(3, 1), clipped)));
      if (clipped) c.Warn("The colour lies outside the sRGB gamut and was clamped");
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Combine Color"; d.nick = "CombCol"; d.category = bl::kCat; d.subcategory = "Utilities";
    d.description = "Makes a colour from channels. Mode 0 is RGB (Red, Green, Blue as fractions, passed on without clamping), mode 1 is HSV (Red = hue, Green = saturation, Blue = value) and mode 2 is HSL "
                    "(Red = hue, Green = saturation, Blue = lightness). Hue is a fraction of the turn and wraps (1.25 is 0.25; 0 and 1 are red, 1/3 green, 2/3 blue); saturation is clamped to 0..1, "
                    "and in HSL lightness is clamped to 0..1 while an HSV value is not. Alpha is passed on. Any other mode is flagged.";
    d.inputs = {In("Mode", Kind::Integer, Access::Item, Value::Integer(0)), In("Red", Kind::Number, Access::Item, Value::Number(0)), In("Green", Kind::Number, Access::Item, Value::Number(0)),
                In("Blue", Kind::Number, Access::Item, Value::Number(0)), In("Alpha", Kind::Number, Access::Item, Value::Number(1))};
    d.outputs = {Out("Colour", Kind::Colour)};
    d.eval = [](EvalContext& c) {
      const int mode = c.Int(0, 0);
      const double a = c.Num(1), b = c.Num(2), cc = c.Num(3);
      double r_ = a, g_ = b, b_ = cc;
      if (mode == 1) HsvToRgb(a, b, cc, r_, g_, b_);
      else if (mode == 2) HslToRgbLocal(a, b, cc, r_, g_, b_);
      else if (mode != 0) { c.Fail("Mode must be 0 (RGB), 1 (HSV) or 2 (HSL)"); return; }
      c.Out(0, Value::ColourV(Colour{static_cast<float>(r_), static_cast<float>(g_), static_cast<float>(b_), static_cast<float>(c.Num(4, 1))}));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Separate Color"; d.nick = "SepCol"; d.category = bl::kCat; d.subcategory = "Utilities";
    d.description = "Splits a colour into channels. Mode 0 gives Red, Green, Blue; mode 1 gives hue, saturation and value (value is the largest channel, saturation is (max - min) / max, 0 for black); "
                    "mode 2 gives hue, saturation and lightness (lightness is (max + min) / 2, saturation is (max - min) / (1 - |2 L - 1|), 0 for black, white and greys). "
                    "Hue is in [0,1) and 0 for greys. The first three outputs are named Red, Green and Blue and carry the hue, saturation and value / lightness in the other modes. Alpha is passed on. Any other mode is flagged.";
    d.inputs = {In("Colour", Kind::Colour, Access::Item, Value::ColourV(Colour{0.f, 0.f, 0.f, 1.f})), In("Mode", Kind::Integer, Access::Item, Value::Integer(0))};
    d.outputs = {Out("Red", Kind::Number), Out("Green", Kind::Number), Out("Blue", Kind::Number), Out("Alpha", Kind::Number)};
    d.eval = [](EvalContext& c) {
      Colour col;
      if (!c.In(0).AsColour(col)) { c.Fail("The input is not a colour"); return; }
      const int mode = c.Int(1, 0);
      const double r_ = col.r, g_ = col.g, b_ = col.b;
      double o0 = r_, o1 = g_, o2 = b_;
      if (mode == 1 || mode == 2) {
        const double mx = std::max({r_, g_, b_}), mn = std::min({r_, g_, b_});
        const double d_ = mx - mn;
        o0 = HueOf(r_, g_, b_);
        if (mode == 1) {
          o1 = mx > 0 ? d_ / mx : 0.0;
          o2 = mx;
        } else {
          const double l = 0.5 * (mx + mn);
          const double den = 1.0 - std::fabs(2.0 * l - 1.0);
          o1 = den > 0 ? d_ / den : 0.0;
          o2 = l;
        }
      } else if (mode != 0) {
        c.Fail("Mode must be 0 (RGB), 1 (HSV) or 2 (HSL)");
        return;
      }
      c.Out(0, Value::Number(o0)); c.Out(1, Value::Number(o1)); c.Out(2, Value::Number(o2)); c.Out(3, Value::Number(col.a));
    };
    r.Add(d);
  }
}

void AddText() {
  Registry& r = Registry::Get();
  {
    NodeDef d; d.name = "Find in String"; d.nick = "FindStr"; d.category = bl::kCat; d.subcategory = "Text";
    d.description = "Locates text in a string. First Found is the character index (a character is a Unicode code point, counting from 0) of the first place where Search occurs, or -1 when it does not occur; "
                    "Count is the number of non-overlapping occurrences found from left to right (searching aaaa for aa gives 2). The search is case sensitive. An empty Search occurs nowhere: -1 and 0.";
    d.inputs = {In("String", Kind::Text, Access::Item, Value::Text("")), In("Search", Kind::Text, Access::Item, Value::Text(""))};
    d.outputs = {Out("First Found", Kind::Integer), Out("Count", Kind::Integer)};
    d.eval = [](EvalContext& c) {
      const std::string s = c.Text(0), q = c.Text(1);
      long long first = -1, count = 0;
      if (!q.empty()) {
        size_t pos = s.find(q);
        if (pos != std::string::npos) {
          long long chars = 0;
          for (size_t i = 0; i < pos; ++i) if ((static_cast<unsigned char>(s[i]) & 0xC0) != 0x80) ++chars;
          first = chars;
        }
        while (pos != std::string::npos) { ++count; pos = s.find(q, pos + q.size()); }
      }
      c.Out(0, Value::Integer(first));
      c.Out(1, Value::Integer(count));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Slice String"; d.nick = "Slice"; d.category = bl::kCat; d.subcategory = "Text";
    d.description = "Takes part of a string: Length characters starting at character Position (a character is a Unicode code point, counting from 0). A Position below 0 is taken as 0 and a Position past the end gives the empty string; "
                    "the part stops at the end of the string, and a Length of 0 or less gives the empty string. Defaults: Position 0, Length 10.";
    d.inputs = {In("String", Kind::Text, Access::Item, Value::Text("")), In("Position", Kind::Integer, Access::Item, Value::Integer(0)), In("Length", Kind::Integer, Access::Item, Value::Integer(10))};
    d.outputs = {Out("String", Kind::Text)};
    d.eval = [](EvalContext& c) {
      const std::string s = c.Text(0);
      const std::vector<size_t> st = Utf8Starts(s);
      const long long n = static_cast<long long>(st.size()) - 1;
      long long pos = std::max<long long>(c.Int(1, 0), 0);
      const long long len = c.Int(2, 10);
      if (len <= 0 || pos >= n) { c.Out(0, Value::Text("")); return; }
      const long long end = std::min(n, pos + len);
      c.Out(0, Value::Text(s.substr(st[static_cast<size_t>(pos)], st[static_cast<size_t>(end)] - st[static_cast<size_t>(pos)])));
    };
    r.Add(d);
  }
}

void AddTime() {
  Registry& r = Registry::Get();
  {
    NodeDef d; d.name = "Construct Date"; d.nick = "Date"; d.category = "Maths"; d.subcategory = "Time";
    d.description = "A date from year, month and day in the proleptic Gregorian calendar (leap years: divisible by 4, except centuries that are not divisible by 400). Year 1 to 9999, month 1 to 12, day 1 to the length of the month; "
                    "anything else is flagged and gives no output. A date is carried as ISO 8601 text YYYY-MM-DDThh:mm:ss (time 00:00:00 here); Days is the number of days since 1970-01-01 (negative before it).";
    d.inputs = {In("Year", Kind::Integer, Access::Item, Value::Integer(1970)), In("Month", Kind::Integer, Access::Item, Value::Integer(1)), In("Day", Kind::Integer, Access::Item, Value::Integer(1))};
    d.outputs = {Out("Date", Kind::Text), Out("Days", Kind::Integer)};
    d.eval = [](EvalContext& c) {
      const double yd = c.Num(0, 1970), md = c.Num(1, 1), dd = c.Num(2, 1);
      if (!std::isfinite(yd) || !std::isfinite(md) || !std::isfinite(dd) || yd != std::floor(yd) || md != std::floor(md) || dd != std::floor(dd) || !CivilValid(static_cast<long long>(yd), static_cast<long long>(md), static_cast<long long>(dd))) {
        c.Fail("Not a calendar date: year 1 to 9999, month 1 to 12 and a day that exists in that month");
        return;
      }
      const long long days = DaysFromCivil(static_cast<long long>(yd), static_cast<int>(md), static_cast<int>(dd));
      c.Out(0, Value::Text(DateText(days * 86400LL)));
      c.Out(1, Value::Integer(days));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Construct Time"; d.nick = "Time"; d.category = "Maths"; d.subcategory = "Time";
    d.description = "A time of day from hour (0 to 23), minute (0 to 59) and second (0 to 59); anything else is flagged and gives no output. Time is the text hh:mm:ss and Seconds the number of seconds since midnight (hour x 3600 + minute x 60 + second).";
    d.inputs = {In("Hour", Kind::Integer, Access::Item, Value::Integer(0)), In("Minute", Kind::Integer, Access::Item, Value::Integer(0)), In("Second", Kind::Integer, Access::Item, Value::Integer(0))};
    d.outputs = {Out("Time", Kind::Text), Out("Seconds", Kind::Integer)};
    d.eval = [](EvalContext& c) {
      const double h = c.Num(0), m = c.Num(1), s = c.Num(2);
      if (!std::isfinite(h) || !std::isfinite(m) || !std::isfinite(s) || h != std::floor(h) || m != std::floor(m) || s != std::floor(s) || h < 0 || h > 23 || m < 0 || m > 59 || s < 0 || s > 59) {
        c.Fail("Not a time of day: hour 0 to 23, minute 0 to 59, second 0 to 59");
        return;
      }
      char b[32];
      std::snprintf(b, sizeof b, "%02d:%02d:%02d", static_cast<int>(h), static_cast<int>(m), static_cast<int>(s));
      c.Out(0, Value::Text(b));
      c.Out(1, Value::Integer(static_cast<long long>(h) * 3600 + static_cast<long long>(m) * 60 + static_cast<long long>(s)));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Interpolate Date"; d.nick = "DateLerp"; d.category = "Maths"; d.subcategory = "Time";
    d.description = "The date between two dates: A + t (B - A) counted in seconds, with t clamped to 0..1 (0 gives A, 1 gives B) and the result rounded to the nearest whole second (halves round up). "
                    "A and B are ISO 8601 text, YYYY-MM-DD or YYYY-MM-DDThh:mm:ss; anything that is not a valid calendar date is flagged. The result is YYYY-MM-DDThh:mm:ss.";
    d.inputs = {In("A", Kind::Text, Access::Item, Value::Text("1970-01-01")), In("B", Kind::Text, Access::Item, Value::Text("1970-01-02")), In("t", Kind::Number, Access::Item, Value::Number(0.5))};
    d.outputs = {Out("Date", Kind::Text)};
    d.eval = [](EvalContext& c) {
      long long a, b;
      if (!ParseDate(c.Text(0), a) || !ParseDate(c.Text(1), b)) { c.Fail("A and B must be dates written YYYY-MM-DD or YYYY-MM-DDThh:mm:ss"); return; }
      const double t = std::clamp(c.Num(2, 0.5), 0.0, 1.0);
      const double s = static_cast<double>(a) + t * static_cast<double>(b - a);
      c.Out(0, Value::Text(DateText(static_cast<long long>(std::floor(s + 0.5)))));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Date"; d.nick = "Date"; d.category = "Params"; d.subcategory = "Primitive";
    d.description = "A date and time parameter. It reads ISO 8601 text, YYYY-MM-DD (time 00:00:00) or YYYY-MM-DDThh:mm:ss, rejects anything that is not a real calendar date and time (month 13, 30 February, hour 24 ...), "
                    "and passes on the normal form YYYY-MM-DDThh:mm:ss as text, so that the text can be read back to the same date. Seconds is the number of seconds since 1970-01-01T00:00:00 (negative before it).";
    d.inputs = {In("Date", Kind::Text, Access::Item, Value::Text("1970-01-01T00:00:00"))};
    d.outputs = {Out("Date", Kind::Text), Out("Seconds", Kind::Integer)};
    d.eval = [](EvalContext& c) {
      long long s;
      if (!ParseDate(c.Text(0), s)) { c.Fail("Not a date: write YYYY-MM-DD or YYYY-MM-DDThh:mm:ss with a real calendar date and time"); return; }
      c.Out(0, Value::Text(DateText(s)));
      c.Out(1, Value::Integer(s));
    };
    r.Add(d);
  }
}

void AddGeometry() {
  Registry& r = Registry::Get();
  {
    NodeDef d; d.name = "Plane.Normal"; d.nick = "PlNrm"; d.category = "Vector"; d.subcategory = "Plane";
    d.description = "The normal of a plane: the unit vector along the cross product of the plane's X and Y axes (so it points to the side from which the X axis turns counter-clockwise into the Y axis), "
                    "whatever the lengths of the axes. A plane whose axes are parallel has no normal and is flagged.";
    d.inputs = {In("Plane", Kind::Plane, Access::Item, Value::PlaneV(Plane{}))};
    d.outputs = {Out("Normal", Kind::Vector)};
    d.eval = [](EvalContext& c) {
      Vector3d n = c.PlaneIn(0).Normal();
      if (!(n.Length() > 1e-12)) { c.Fail("The plane has parallel axes and no normal"); return; }
      n.Unitize();
      c.Out(0, Value::Vector(n));
    };
    r.Add(d);
  }
}

}  // namespace

bool UnicodeTextCase(const std::string& s, const std::string& culture, std::string& up, std::string& lo, std::string& title) {
  const bool turkish = culture == "tr" || culture == "az";
  if (!turkish && culture != "invariant") return false;
  const std::vector<unsigned> cps = DecodeUtf8(s);
  up.clear(); lo.clear(); title.clear();
  for (size_t i = 0; i < cps.size(); ++i) {
    const unsigned c = cps[i];
    AppendUtf8(up, SimpleUpper(c, turkish));
    AppendUtf8(lo, SimpleLower(c, turkish));
    bool starts = i == 0;
    if (i > 0) {
      const unsigned p = cps[i - 1];
      starts = !(IsCasedLetter(p) || (p >= '0' && p <= '9') || p == '\'');
    }
    AppendUtf8(title, IsCasedLetter(c) ? (starts ? SimpleUpper(c, turkish) : SimpleLower(c, turkish)) : c);
  }
  return true;
}

void RegisterSq13FlowNodes() {
  AddColours();
  AddText();
  AddTime();
  AddGeometry();
}

}  // namespace dino8::flow
