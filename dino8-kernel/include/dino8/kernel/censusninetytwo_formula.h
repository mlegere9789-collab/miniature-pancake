#pragma once

// Formula functions of the Dino 8 parametric-component formula language (namespace dino8::kernel::censusninetytwo_formula).
// A call is a function name (letters in any case) and a list of values, each a real number or a piece of text. Angles are in degrees.
// A call either gives one value or is refused with a message that starts with the upper-case function name; nothing is changed.
//
//   SIN COS TAN  (angle)          sine, cosine, tangent; TAN is refused where the angle is an odd multiple of 90 degrees
//   ASIN ACOS    (x)              inverse sine and cosine in degrees, x from -1 to 1 inclusive
//   ATAN         (x)              inverse tangent in degrees, strictly between -90 and 90
//   ATAN2        (y, x)           angle of the point (x, y) in degrees from -180 to 180 inclusive (-180 is reached for a negative x and a negative y that is too small to keep); (0, 0) is refused
//   DEGREES RADIANS (x)           radian to degree and degree to radian
//   LOG          (x)              natural logarithm, x above 0
//   MAX MIN      (x1 ... xn)      largest and smallest of one or more numbers
//   TRUNC        (x)              the whole part of x, the fraction cut off towards zero
//   RIGHT        (text, n)        the last n characters of ASCII text, n a whole number from 0, the whole text when n is larger

#include <cmath>
#include <string>
#include <vector>

namespace dino8::kernel::censusninetytwo_formula {

struct Value {
  bool is_text = false;
  double number = 0.0;
  std::string text;
};

inline Value Num(double v) {
  Value x;
  x.number = v;
  return x;
}
inline Value Txt(const std::string& t) {
  Value x;
  x.is_text = true;
  x.text = t;
  return x;
}

struct Result {
  bool ok = false;
  Value value;
  std::string message;   // for a refusal: "<NAME>: <reason>"
};

inline std::string UpperAscii(std::string s) {
  for (char& c : s)
    if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
  return s;
}

// The names the language declares, in the order used by every listing.
inline const std::vector<std::string>& Names() {
  static const std::vector<std::string> n = {"ACOS", "ASIN", "ATAN", "ATAN2", "COS", "DEGREES", "LOG", "MAX", "MIN", "RADIANS", "RIGHT", "SIN", "TAN", "TRUNC"};
  return n;
}

inline bool Declared(const std::string& name) {
  const std::string u = UpperAscii(name);
  for (const std::string& n : Names())
    if (n == u) return true;
  return false;
}

inline double Pi() { return 3.14159265358979323846; }

inline Result Refuse(const std::string& name, const std::string& why) {
  Result r;
  r.message = name + ": " + why;
  return r;
}
inline Result Give(const Value& v) {
  Result r;
  r.ok = true;
  r.value = v;
  return r;
}

// the number of arguments each function takes: 0 stands for "one or more"
inline int Arity(const std::string& u) {
  if (u == "ATAN2" || u == "RIGHT") return 2;
  if (u == "MAX" || u == "MIN") return 0;
  return 1;
}

inline Result Call(const std::string& name, const std::vector<Value>& args) {
  const std::string u = UpperAscii(name);
  if (!Declared(u)) return Refuse(u, "unknown function");
  const int want = Arity(u);
  if (want == 0) {
    if (args.empty()) return Refuse(u, "needs at least one argument");
  } else if (static_cast<int>(args.size()) != want) {
    return Refuse(u, "needs " + std::to_string(want) + (want == 1 ? " argument" : " arguments"));
  }
  if (u == "RIGHT") {
    if (!args[0].is_text) return Refuse(u, "first argument must be text");
    if (args[1].is_text) return Refuse(u, "second argument must be a number");
    const double n = args[1].number;
    if (!std::isfinite(n) || n < 0.0 || n != std::floor(n)) return Refuse(u, "count must be a whole number from 0");
    for (char c : args[0].text)
      if (static_cast<unsigned char>(c) >= 0x80) return Refuse(u, "text must be ASCII");
    const std::string& t = args[0].text;
    const size_t k = n >= static_cast<double>(t.size()) ? t.size() : static_cast<size_t>(n);
    return Give(Txt(t.substr(t.size() - k)));
  }
  std::vector<double> x;
  for (const Value& a : args) {
    if (a.is_text) return Refuse(u, "arguments must be numbers");
    if (!std::isfinite(a.number)) return Refuse(u, "arguments must be finite");
    x.push_back(a.number);
  }
  const double rad = Pi() / 180.0;
  if (u == "SIN") return Give(Num(std::sin(x[0] * rad)));
  if (u == "COS") return Give(Num(std::cos(x[0] * rad)));
  if (u == "TAN") {
    if (std::fmod(std::fabs(x[0]), 180.0) == 90.0) return Refuse(u, "undefined at an odd multiple of 90 degrees");
    return Give(Num(std::tan(x[0] * rad)));
  }
  if (u == "ASIN" || u == "ACOS") {
    if (x[0] < -1.0 || x[0] > 1.0) return Refuse(u, "argument must be from -1 to 1");
    return Give(Num((u == "ASIN" ? std::asin(x[0]) : std::acos(x[0])) / rad));
  }
  if (u == "ATAN") return Give(Num(std::atan(x[0]) / rad));
  if (u == "ATAN2") {
    if (x[0] == 0.0 && x[1] == 0.0) return Refuse(u, "both arguments are zero");
    return Give(Num(std::atan2(x[0], x[1]) / rad));
  }
  if (u == "DEGREES") return Give(Num(x[0] / rad));
  if (u == "RADIANS") return Give(Num(x[0] * rad));
  if (u == "LOG") {
    if (!(x[0] > 0.0)) return Refuse(u, "argument must be above 0");
    return Give(Num(std::log(x[0])));
  }
  if (u == "MAX" || u == "MIN") {
    double best = x[0];
    for (double v : x)
      if (u == "MAX" ? v > best : v < best) best = v;
    return Give(Num(best));
  }
  return Give(Num(std::trunc(x[0])));   // TRUNC
}

}  // namespace dino8::kernel::censusninetytwo_formula
