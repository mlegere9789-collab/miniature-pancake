#pragma once

// SQ16 drafting: the text of a dimension (header only, namespace dino8::kernel::cad2d::sq16).
//  * the number text of a measurement: decimal places, the decimal separator DIMDSEP and the zero suppression bits of DIMZIN for decimal units (bit 4 leaves
//    out the zero before the separator, bit 8 the zeros after the last non-zero place);
//  * the angular number with DIMADEC places (-1 means: as many as DIMDEC);
//  * the alternate-unit number: the measurement times DIMALTF;
//  * the dimension text with the style's prefix and suffix and the user's text, in which "<>" stands for the generated measurement and "[]" for the
//    alternate units;
//  * the creation time in universal time as a Julian date (TDUCREATE).
// Reading used where the rule is not fixed by a plain formula: the separator also applies to the alternate number; the angular number uses a full stop.

#include <cmath>
#include <cstdio>
#include <string>

#include "dino8/kernel/cad2d_sysvars.h"
#include "dino8/kernel/cad2d_units_calc.h"

namespace dino8::kernel::cad2d::sq16 {

// The decimal number `value` with `decimals` places (0 to 8) as dimension text. `dsep` replaces the decimal point; `zin` holds DIMZIN bits 4 and 8 (other bits
// belong to feet-and-inches units and do nothing here). Never "-0": a value that rounds to zero has no sign. Whole-number results have no separator.
inline std::string DimNumber(double value, int decimals, const std::string& dsep, int zin) {
  if (decimals < 0) decimals = 0;
  if (decimals > 8) decimals = 8;
  char b[96];
  std::snprintf(b, sizeof b, "%.*f", decimals, value);
  std::string s = b;
  bool neg = !s.empty() && s[0] == '-';
  if (neg) s.erase(0, 1);
  if (s.find_first_not_of("0.") == std::string::npos) neg = false;
  if ((zin & 8) != 0 && s.find('.') != std::string::npos) {
    while (!s.empty() && s.back() == '0') s.pop_back();
    if (!s.empty() && s.back() == '.') s.pop_back();
  }
  if ((zin & 4) != 0 && s.size() > 1 && s[0] == '0' && s[1] == '.') s.erase(0, 1);
  const size_t dot = s.find('.');
  if (dot != std::string::npos && dsep != ".") s.replace(dot, 1, dsep);
  return neg ? "-" + s : s;
}

// The primary measurement of a dimension: the measured length times DIMLFAC, with `dec` places (DIMDEC), the separator DIMDSEP and the suppression DIMZIN.
// DIMRND (when above 0) rounds the scaled value to the nearest multiple of the increment first (SQ23); angular values are never rounded.
inline double RoundDimensionValue(const sv::Store& s, double value) {
  const double inc = s.Num("DIMRND");
  if (!(inc > 0)) return value;
  return std::round(value / inc) * inc;
}
inline std::string PrimaryMeasurementText(const sv::Store& s, double measured, double lfac, int dec) {
  return DimNumber(RoundDimensionValue(s, measured * lfac), dec, s.Str("DIMDSEP"), static_cast<int>(s.Num("DIMZIN")));
}
// The alternate-unit measurement: the measured length times DIMALTF with `alt_dec` places, the same separator.
inline std::string AlternateMeasurementText(const sv::Store& s, double measured, int alt_dec) {
  return DimNumber(measured * s.Num("DIMALTF"), alt_dec, s.Str("DIMDSEP"), 0);
}
// The angular measurement in degrees with the degree sign: DIMADEC places, or `dimdec` places when DIMADEC is -1.
inline std::string AngularMeasurementText(const sv::Store& s, double degrees, int dimdec) {
  const int adec = static_cast<int>(s.Num("DIMADEC"));
  return DimNumber(degrees, adec < 0 ? dimdec : adec, ".", 0) + "\xC2\xB0";
}

// The style's text around the measurements.
struct DimTextStyle {
  std::string prefix, suffix;          // around the primary measurement
  std::string alt_prefix, alt_suffix;  // around the alternate measurement
};
// The text a dimension shows. No user text: the generated text, prefix + primary + suffix. User text: every "<>" stands for the generated text and every "[]" for the
// alternate measurement (with its prefix and suffix) in square brackets; any other character is kept; user text without a marker replaces the generated text.
inline std::string ComposeDimensionText(const std::string& user_text, const std::string& primary, const std::string& alternate, const DimTextStyle& st) {
  const std::string generated = st.prefix + primary + st.suffix;
  if (user_text.empty()) return generated;
  const std::string alt = "[" + st.alt_prefix + alternate + st.alt_suffix + "]";
  std::string out;
  for (size_t i = 0; i < user_text.size();) {
    if (user_text.compare(i, 2, "<>") == 0) { out += generated; i += 2; }
    else if (user_text.compare(i, 2, "[]") == 0) { out += alt; i += 2; }
    else out += user_text[i++];
  }
  return out;
}

// The values a new dimension style starts with: the thirteen of DimDefaults and the later variables (DIMTFAC, DIMFXLON, DIMFXL) at their starting values.
inline DimVars DimDefaultsAll(bool metric) {
  DimVars v = DimDefaults(metric);
  for (const DimVarDef& d : ExtraDimVarTable()) v[d.name] = metric ? d.metric : d.imperial;
  return v;
}

// Julian date of a Unix time in seconds: the Unix epoch, 1970-01-01 00:00 UT, is Julian date 2440587.5, and a day has 86400 seconds.
inline double JulianDateFromUnix(double unix_seconds) { return 2440587.5 + unix_seconds / 86400.0; }
// The application records the creation time of a new drawing in universal time; the user cannot set TDUCREATE.
inline bool RecordCreationUniversal(sv::Store& s, double unix_seconds) {
  char b[64];
  std::snprintf(b, sizeof b, "%.17g", JulianDateFromUnix(unix_seconds));
  return s.SetInternal("TDUCREATE", b) == sv::Res::Ok;
}

}  // namespace dino8::kernel::cad2d::sq16
