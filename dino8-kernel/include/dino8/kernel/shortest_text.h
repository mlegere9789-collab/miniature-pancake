// Shortest decimal text that reads back as exactly the given double, written like std::to_chars does it
// (fixed notation unless the exponent form is strictly shorter). Floating-point std::to_chars is missing from
// the macOS standard library before 13.3, so this uses snprintf and strtod, which every platform has.
#pragma once
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <type_traits>

namespace dino8::kernel {

template <typename T>
inline std::string ShortestFloatingText(T v) {
  static_assert(std::is_same_v<T, float> || std::is_same_v<T, double>, "float or double");
  const int max_digits = std::is_same_v<T, float> ? 9 : 17;
  if (std::isnan(v)) return "nan";
  if (std::isinf(v)) return v < 0 ? "-inf" : "inf";
  if (v == 0.0) return std::signbit(v) ? "-0" : "0";
  char sci[64];
  int digits = 1;
  for (; digits <= max_digits; ++digits) {
    std::snprintf(sci, sizeof sci, "%.*e", digits - 1, static_cast<double>(v));
    const T back = std::is_same_v<T, float> ? static_cast<T>(std::strtof(sci, nullptr)) : static_cast<T>(std::strtod(sci, nullptr));
    if (back == v) break;
  }
  if (digits > max_digits) std::snprintf(sci, sizeof sci, "%.*e", max_digits - 1, static_cast<double>(v));
  // exponent of the scientific form
  const char* e = std::strchr(sci, 'e');
  const int exp10 = e ? std::atoi(e + 1) : 0;
  // scientific text as to_chars writes it: mantissa, 'e', sign, at least two exponent digits
  std::string mant(sci, e ? static_cast<size_t>(e - sci) : std::char_traits<char>::length(sci));
  char expbuf[16];
  std::snprintf(expbuf, sizeof expbuf, "e%c%02d", exp10 < 0 ? '-' : '+', exp10 < 0 ? -exp10 : exp10);
  const std::string sci_text = mant + expbuf;
  // fixed text with just enough decimals
  const int decimals = digits - 1 - exp10 > 0 ? digits - 1 - exp10 : 0;
  char fix[400];
  std::snprintf(fix, sizeof fix, "%.*f", decimals, static_cast<double>(v));
  const std::string fixed_text = fix;
  return fixed_text.size() <= sci_text.size() ? fixed_text : sci_text;
}

inline std::string ShortestDoubleText(double v) { return ShortestFloatingText<double>(v); }
inline std::string ShortestFloatText(float v) { return ShortestFloatingText<float>(v); }

}  // namespace dino8::kernel
