// Text of a dimension measurement from a dimension style (header only, namespace dino8::kernel::bim8).
// Written from the published meaning of the dimension variables (DIMLUNIT, DIMDEC, DIMRND, DIMLFAC, DIMZIN, DIMPOST, DIMAUNIT, DIMADEC and
// the alternate-unit counterparts DIMALT, DIMALTU, DIMALTD, DIMALTF, DIMALTRND, DIMALTZ): nothing here is taken from a vendor binary or help text.
//
// Linear text: measured value x DIMLFAC, rounded to the nearest multiple of DIMRND (0 = no rounding), written in the primary format with
// DIMDEC decimals, zero suppression, then the prefix and suffix. Decimal zero suppression: DIMZIN bit 4 drops the leading zero before the
// decimal point, bit 8 drops trailing zeros (and a bare point). For engineering and architectural text the low two bits of DIMZIN (values 0 to 3) pick
// which zero parts of the feet-and-inches text are written: 0 neither a zero feet part nor a zero inches part, 1 both, 2 the zero feet part only, 3 the zero
// inches part only; if nothing is left the text is "0". DIMFRAC (0 horizontal stack, 1 diagonal stack, 2 not stacked) writes the fraction of architectural
// and fractional text as the stacked-fraction code of the multiline text format (\Snum/den; or \Snum#den;) or as plain n/d.
// Angular text uses DIMAUNIT and DIMADEC only: DIMLFAC, DIMRND, the prefix and suffix and the alternate units do not apply to angles.
// Alternate units: the raw measurement x DIMALTF in the alternate format, with its own decimals, rounding, zero suppression, prefix and
// suffix, written after the primary text (one space) or below it (new line).
#pragma once

#include <cmath>
#include <cstdio>
#include <string>

#include "dino8/kernel/cad2d_units_calc.h"

namespace dino8 {
namespace kernel {
namespace bim8 {

struct DimTextStyle {
  // primary units
  int dimlunit = 2;          // 1 scientific, 2 decimal, 3 engineering, 4 architectural, 5 fractional
  int dimdec = 2;            // 0..8
  double dimrnd = 0.0;       // rounding multiple, 0 = none
  double dimlfac = 1.0;      // measurement scale factor, never 0
  int dimzin = 0;            // 0..15
  int dimfrac = 2;           // 0 horizontal stacked, 1 diagonal stacked, 2 not stacked (architectural and fractional units)
  std::string prefix, suffix;
  // angular units
  int dimaunit = 0;          // 0 decimal degrees, 1 degrees-minutes-seconds, 2 gradians, 3 radians
  int dimadec = 0;           // 0..8
  // alternate units
  bool dimalt = false;
  int dimaltu = 2;           // same codes as dimlunit
  int dimaltd = 2;           // 0..8
  double dimaltf = 25.4;     // multiplier, positive
  double dimaltrnd = 0.0;
  int dimaltz = 0;           // 0..15
  std::string altprefix, altsuffix;
  bool alt_below = false;    // false: after the primary value, true: below it
};

inline bool StyleValid(const DimTextStyle& s) {
  return s.dimlunit >= 1 && s.dimlunit <= 5 && s.dimdec >= 0 && s.dimdec <= 8 && s.dimrnd >= 0.0 && std::isfinite(s.dimrnd) && s.dimlfac != 0.0 && std::isfinite(s.dimlfac) &&
         s.dimzin >= 0 && s.dimzin <= 15 && s.dimfrac >= 0 && s.dimfrac <= 2 && s.dimaunit >= 0 && s.dimaunit <= 3 && s.dimadec >= 0 && s.dimadec <= 8 && s.dimaltu >= 1 && s.dimaltu <= 5 && s.dimaltd >= 0 &&
         s.dimaltd <= 8 && s.dimaltf > 0.0 && std::isfinite(s.dimaltf) && s.dimaltrnd >= 0.0 && std::isfinite(s.dimaltrnd) && s.dimaltz >= 0 && s.dimaltz <= 15;
}

// Replaces `target` by `proposed` only when the proposed style is valid.
inline bool SetDimStyle(DimTextStyle& target, const DimTextStyle& proposed) {
  if (!StyleValid(proposed)) return false;
  target = proposed;
  return true;
}

namespace dimdetail {
inline double RoundToMultiple(double v, double m) {
  if (m <= 0.0) return v;
  const double q = v / m;
  return (q < 0 ? -std::floor(-q + 0.5) : std::floor(q + 0.5)) * m;
}

// Feet-and-inches zero suppression (DIMZIN 0 to 3) on text written as [-]F'-I" (engineering: I is decimal; architectural: I may end in " n/d").
inline std::string SuppressFeetInchesZeros(const std::string& text, int zin) {
  const size_t q = text.find('\'');
  if (q == std::string::npos || text.size() < q + 3 || text[q + 1] != '-' || text.back() != '"') return text;
  const std::string sign = text[0] == '-' ? "-" : "";
  const std::string feet = text.substr(sign.size(), q - sign.size());
  const std::string inches = text.substr(q + 2, text.size() - q - 3);
  const bool zero_feet = feet == "0";
  bool zero_inches = true;  // precisely zero: no digit 1 to 9 anywhere in the inches part
  for (char c : inches)
    if (c >= '1' && c <= '9') zero_inches = false;
  const int mode = zin & 3;
  const bool keep_feet = mode == 1 || mode == 2;
  const bool keep_inches = mode == 1 || mode == 3;
  const bool drop_feet = zero_feet && !keep_feet;
  const bool drop_inches = zero_inches && !keep_inches;
  if (drop_feet && drop_inches) return "0";
  if (drop_feet) return sign + inches + "\"";
  if (drop_inches) return sign + feet + "'";
  return text;
}

// The fraction n/d of architectural or fractional text as a stacked-fraction code (dimfrac 0 horizontal, 1 diagonal) or left plain (2).
inline std::string StackFraction(const std::string& text, int dimfrac) {
  if (dimfrac == 2) return text;
  const size_t slash = text.find('/');
  if (slash == std::string::npos) return text;
  size_t a = slash, b = slash + 1;
  while (a > 0 && text[a - 1] >= '0' && text[a - 1] <= '9') --a;
  while (b < text.size() && text[b] >= '0' && text[b] <= '9') ++b;
  return text.substr(0, a) + "\\S" + text.substr(a, slash - a) + (dimfrac == 0 ? "/" : "#") + text.substr(slash + 1, b - slash - 1) + ";" + text.substr(b);
}

inline std::string Number(double v, int unit_code, int dec, int zin, int frac = 2) {
  if (unit_code == 2) {
    char b[96];
    std::snprintf(b, sizeof b, "%.*f", dec, v);
    std::string s = b;
    if (s.find_first_not_of("-0.") == std::string::npos && !s.empty() && s[0] == '-') s.erase(0, 1);  // never "-0.00"
    if ((zin & 8) && s.find('.') != std::string::npos) {
      while (!s.empty() && s.back() == '0') s.pop_back();
      if (!s.empty() && s.back() == '.') s.pop_back();
    }
    if (zin & 4) {
      const size_t at = s[0] == '-' ? 1 : 0;
      if (s.compare(at, 2, "0.") == 0) s.erase(at, 1);
    }
    return s;
  }
  cad2d::DrawingUnits u;
  u.lunits = unit_code;
  u.luprec = dec;
  std::string t = cad2d::FormatLength(v, u);
  if (unit_code == 3 || unit_code == 4) t = SuppressFeetInchesZeros(t, zin);
  if (unit_code == 4 || unit_code == 5) t = StackFraction(t, frac);
  return t;
}
}  // namespace dimdetail

// The primary text of a linear measurement.
inline std::string LinearText(const DimTextStyle& s, double measured) {
  const double v = dimdetail::RoundToMultiple(measured * s.dimlfac, s.dimrnd);
  return s.prefix + dimdetail::Number(v, s.dimlunit, s.dimdec, s.dimzin, s.dimfrac) + s.suffix;
}

// The alternate text of a linear measurement (empty when alternate units are off).
inline std::string AlternateText(const DimTextStyle& s, double measured) {
  if (!s.dimalt) return std::string();
  const double v = dimdetail::RoundToMultiple(measured * s.dimaltf, s.dimaltrnd);
  return s.altprefix + dimdetail::Number(v, s.dimaltu, s.dimaltd, s.dimaltz, s.dimfrac) + s.altsuffix;
}

// The whole text of a linear dimension: primary, then the alternate after it (a space) or below it (a new line).
inline std::string DimensionText(const DimTextStyle& s, double measured) {
  const std::string p = LinearText(s, measured);
  if (!s.dimalt) return p;
  return p + (s.alt_below ? "\n" : " ") + AlternateText(s, measured);
}

// The text of an angle given in degrees. Decimal degrees "45.5" + degree sign, gradians "50.56g", radians "0.7941r". Degrees-minutes-seconds:
// DIMADEC 0 whole degrees, 1 or 2 minutes, 3 or 4 seconds, 5 and more seconds with DIMADEC - 4 decimals.
inline std::string AngularText(const DimTextStyle& s, double degrees) {
  const std::string sign = degrees < 0 ? "-" : "";
  const double a = std::fabs(degrees);
  char b[96];
  switch (s.dimaunit) {
    case 0:
      std::snprintf(b, sizeof b, "%.*f", s.dimadec, a);
      return sign + b + "\xC2\xB0";
    case 2:
      std::snprintf(b, sizeof b, "%.*f", s.dimadec, a * 400.0 / 360.0);
      return sign + b + "g";
    case 3:
      std::snprintf(b, sizeof b, "%.*f", s.dimadec, a * 3.14159265358979323846 / 180.0);
      return sign + b + "r";
    default: {
      const int p = s.dimadec;
      if (p <= 0) {
        std::snprintf(b, sizeof b, "%lld\xC2\xB0", static_cast<long long>(std::llround(a)));
        return sign + b;
      }
      if (p <= 2) {
        const long long tm = std::llround(a * 60.0);
        std::snprintf(b, sizeof b, "%lld\xC2\xB0%lld'", tm / 60, tm % 60);
        return sign + b;
      }
      const int q = p <= 4 ? 0 : p - 4;
      long long sc = 1;
      for (int i = 0; i < q; ++i) sc *= 10;
      const long long ts = std::llround(a * 3600.0 * static_cast<double>(sc));
      const long long per_min = 60 * sc, per_deg = 3600 * sc;
      const double secs = static_cast<double>(ts % per_min) / static_cast<double>(sc);
      std::snprintf(b, sizeof b, "%lld\xC2\xB0%lld'%.*f\"", ts / per_deg, (ts % per_deg) / per_min, q, secs);
      return sign + b;
    }
  }
}

}  // namespace bim8
}  // namespace kernel
}  // namespace dino8
