#pragma once

// Two small expression languages of 2D drafting (header only, namespace dino8::kernel::cad2d):
//  * the inline geometry calculator (CAL): numeric and vector expressions with + - * / ^, parentheses, the usual functions and the geometric
//    functions dist, ang, ill, ilp, mee, nor, pld, plt, vec, vec1, rot, cur and rad;
//  * the status-line macro language ($(function,arg1,arg2,...)) that MODEMACRO is made of.
// Written from the published meaning of each function and plain mathematics; no vendor text or code.

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <vector>

namespace dino8::kernel::cad2d {

// ===========================================================================================================================
// Calculator.
struct V3 {
  double x = 0, y = 0, z = 0;
};
inline V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V3 operator*(double k, V3 a) { return {k * a.x, k * a.y, k * a.z}; }
inline double Dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 Cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline double Len(V3 a) { return std::sqrt(Dot(a, a)); }

struct CalValue {
  bool is_vec = false;
  double n = 0;
  V3 v;
};
// What the calculator asks the application for: `cur` takes a point from the cursor, `rad` the radius of a picked circle or arc.
struct CalHost {
  std::function<bool(V3&)> cur;
  std::function<bool(double&)> rad;
};
struct CalResult {
  bool ok = false;
  CalValue value;
  std::string error;
};

namespace calc_detail {

struct Parser {
  const std::string& s;
  const CalHost* host;
  size_t i = 0;
  std::string err;

  Parser(const std::string& text, const CalHost* h) : s(text), host(h) {}

  void Ws() { while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) ++i; }
  bool Fail(const std::string& m) { if (err.empty()) err = m; return false; }
  bool Eat(char c) { Ws(); if (i < s.size() && s[i] == c) { ++i; return true; } return false; }

  static CalValue Num(double d) { CalValue v; v.n = d; return v; }
  static CalValue Vec(V3 p) { CalValue v; v.is_vec = true; v.v = p; return v; }

  bool Expr(CalValue& out) {
    if (!Term(out)) return false;
    for (;;) {
      Ws();
      if (i < s.size() && (s[i] == '+' || s[i] == '-')) {
        const char op = s[i++];
        CalValue r;
        if (!Term(r)) return false;
        if (out.is_vec != r.is_vec) return Fail("cannot add a number and a vector");
        if (out.is_vec) out.v = op == '+' ? out.v + r.v : out.v - r.v; else out.n = op == '+' ? out.n + r.n : out.n - r.n;
      } else return true;
    }
  }
  bool Term(CalValue& out) {
    if (!Unary(out)) return false;
    for (;;) {
      Ws();
      if (i < s.size() && (s[i] == '*' || s[i] == '/')) {
        const char op = s[i++];
        CalValue r;
        if (!Unary(r)) return false;
        if (op == '*') {
          if (!out.is_vec && !r.is_vec) out.n *= r.n;
          else if (out.is_vec && r.is_vec) out = Num(Dot(out.v, r.v));  // vector * vector is the dot product
          else if (out.is_vec) out.v = r.n * out.v;
          else out = Vec(out.n * r.v);
        } else {
          if (r.is_vec) return Fail("cannot divide by a vector");
          if (r.n == 0) return Fail("division by zero");
          if (out.is_vec) out.v = (1.0 / r.n) * out.v; else out.n /= r.n;
        }
      } else return true;
    }
  }
  bool Unary(CalValue& out) {
    Ws();
    if (i < s.size() && (s[i] == '-' || s[i] == '+')) {
      const char op = s[i++];
      if (!Unary(out)) return false;
      if (op == '-') { if (out.is_vec) out.v = -1.0 * out.v; else out.n = -out.n; }
      return true;
    }
    return Power(out);
  }
  bool Power(CalValue& out) {
    if (!Primary(out)) return false;
    Ws();
    if (i < s.size() && s[i] == '^') {
      ++i;
      CalValue r;
      if (!Unary(r)) return false;  // right associative
      if (out.is_vec && r.is_vec) { out = Vec(Cross(out.v, r.v)); return true; }  // vector ^ vector is the cross product
      if (out.is_vec || r.is_vec) return Fail("a power needs two numbers");
      out.n = std::pow(out.n, r.n);
      if (!std::isfinite(out.n)) return Fail("the power is not a number");
    }
    return true;
  }
  bool Primary(CalValue& out) {
    Ws();
    if (i >= s.size()) return Fail("the expression ends too early");
    const char c = s[i];
    if (c == '(') {
      ++i;
      if (!Expr(out)) return false;
      if (!Eat(')')) return Fail("missing )");
      return true;
    }
    if (c == '[') {
      ++i;
      std::vector<double> el;
      CalValue e;
      if (!Expr(e)) return false;
      if (e.is_vec) return Fail("a vector element must be a number");
      Ws();
      if (i < s.size() && s[i] == '<') {  // [distance<angle]: polar, angle in degrees
        ++i;
        CalValue a;
        if (!Expr(a)) return false;
        if (a.is_vec) return Fail("a polar angle must be a number");
        if (!Eat(']')) return Fail("missing ]");
        const double rad = a.n * 3.14159265358979323846 / 180.0;
        out = Vec({e.n * std::cos(rad), e.n * std::sin(rad), 0});
        return true;
      }
      el.push_back(e.n);
      while (Eat(',')) {
        if (!Expr(e)) return false;
        if (e.is_vec) return Fail("a vector element must be a number");
        el.push_back(e.n);
      }
      if (!Eat(']')) return Fail("missing ]");
      if (el.size() < 2 || el.size() > 3) return Fail("a vector has two or three elements");
      out = Vec({el[0], el[1], el.size() == 3 ? el[2] : 0.0});
      return true;
    }
    if (std::isdigit(static_cast<unsigned char>(c)) || c == '.') {
      char* end = nullptr;
      const double d = std::strtod(s.c_str() + i, &end);
      if (end == s.c_str() + i) return Fail("bad number");
      i = static_cast<size_t>(end - s.c_str());
      out = Num(d);
      return true;
    }
    if (std::isalpha(static_cast<unsigned char>(c))) {
      std::string name;
      while (i < s.size() && (std::isalnum(static_cast<unsigned char>(s[i])) || s[i] == '_')) name += static_cast<char>(std::tolower(static_cast<unsigned char>(s[i++])));
      std::vector<CalValue> args;
      Ws();
      if (i < s.size() && s[i] == '(') {
        ++i;
        Ws();
        if (!Eat(')')) {
          for (;;) {
            CalValue a;
            if (!Expr(a)) return false;
            args.push_back(a);
            if (Eat(',')) continue;
            if (Eat(')')) break;
            return Fail("missing ) after the arguments of " + name);
          }
        }
      }
      return Call(name, args, out);
    }
    return Fail(std::string("unexpected character '") + c + "'");
  }

  bool NeedNums(const std::string& f, const std::vector<CalValue>& a, size_t n) {
    if (a.size() != n) return Fail(f + " takes " + std::to_string(n) + " argument(s)");
    for (const CalValue& v : a) if (v.is_vec) return Fail(f + " takes numbers");
    return true;
  }
  bool NeedPts(const std::string& f, const std::vector<CalValue>& a, size_t n, size_t extra_nums = 0) {
    if (a.size() != n + extra_nums) return Fail(f + " takes " + std::to_string(n + extra_nums) + " argument(s)");
    for (size_t k = 0; k < n; ++k) if (!a[k].is_vec) return Fail(f + " takes points as arguments");
    for (size_t k = n; k < a.size(); ++k) if (a[k].is_vec) return Fail(f + " takes a number as its last argument");
    return true;
  }

  bool Call(const std::string& f, const std::vector<CalValue>& a, CalValue& out) {
    const double kPi = 3.14159265358979323846;
    static const char* const one[] = {"sin", "cos", "tan", "asin", "acos", "atan", "abs", "sqr", "sqrt", "ln", "log", "exp", "exp10", "r2d", "d2r", "trunc", "round"};
    for (const char* n : one) {
      if (f != n) continue;
      if (!NeedNums(f, a, 1)) return false;
      const double x = a[0].n;
      double r = 0;
      if (f == "sin") r = std::sin(x * kPi / 180.0);
      else if (f == "cos") r = std::cos(x * kPi / 180.0);
      else if (f == "tan") r = std::tan(x * kPi / 180.0);
      else if (f == "asin") { if (x < -1 || x > 1) return Fail("asin needs a value from -1 to 1"); r = std::asin(x) * 180.0 / kPi; }
      else if (f == "acos") { if (x < -1 || x > 1) return Fail("acos needs a value from -1 to 1"); r = std::acos(x) * 180.0 / kPi; }
      else if (f == "atan") r = std::atan(x) * 180.0 / kPi;
      else if (f == "abs") r = std::fabs(x);
      else if (f == "sqr") r = x * x;
      else if (f == "sqrt") { if (x < 0) return Fail("sqrt of a negative number"); r = std::sqrt(x); }
      else if (f == "ln") { if (x <= 0) return Fail("ln needs a positive number"); r = std::log(x); }
      else if (f == "log") { if (x <= 0) return Fail("log needs a positive number"); r = std::log10(x); }
      else if (f == "exp") r = std::exp(x);
      else if (f == "exp10") r = std::pow(10.0, x);
      else if (f == "r2d") r = x * 180.0 / kPi;
      else if (f == "d2r") r = x * kPi / 180.0;
      else if (f == "trunc") r = std::trunc(x);
      else r = std::round(x);
      out = Num(r);
      return true;
    }
    if (f == "dist") { if (!NeedPts(f, a, 2)) return false; out = Num(Len(a[0].v - a[1].v)); return true; }
    if (f == "ang") {
      if (a.size() == 2) {  // angle of the line p1 p2 from the X axis, in the XY plane, 0 to 360 degrees
        if (!NeedPts(f, a, 2)) return false;
        const V3 d = a[1].v - a[0].v;
        if (std::hypot(d.x, d.y) < 1e-14) return Fail("ang needs two points that differ in the XY plane");
        double deg = std::atan2(d.y, d.x) * 180.0 / kPi;
        if (deg < 0) deg += 360.0;
        out = Num(deg);
        return true;
      }
      if (!NeedPts(f, a, 3)) return false;  // angle at the apex between the lines to p1 and p2, 0 to 180 degrees
      const V3 u = a[1].v - a[0].v, w = a[2].v - a[0].v;
      const double lu = Len(u), lw = Len(w);
      if (lu < 1e-14 || lw < 1e-14) return Fail("ang needs points that differ from the apex");
      out = Num(std::acos(std::max(-1.0, std::min(1.0, Dot(u, w) / (lu * lw)))) * 180.0 / kPi);
      return true;
    }
    if (f == "ill") {
      if (!NeedPts(f, a, 4)) return false;
      const V3 d1 = a[1].v - a[0].v, d2 = a[3].v - a[2].v, w = a[2].v - a[0].v;
      const V3 n = Cross(d1, d2);
      const double nn = Dot(n, n);
      const double scale = std::max({Len(d1), Len(d2), Len(w), 1.0});
      if (nn < 1e-24 * scale * scale * scale * scale) return Fail("ill: the lines are parallel");
      if (std::fabs(Dot(w, n)) > 1e-9 * Len(n) * scale) return Fail("ill: the lines are not in one plane");
      const double t = Dot(Cross(w, d2), n) / nn;
      out = Vec(a[0].v + t * d1);
      return true;
    }
    if (f == "ilp") {
      if (!NeedPts(f, a, 5)) return false;
      const V3 n = Cross(a[3].v - a[2].v, a[4].v - a[2].v);
      if (Len(n) < 1e-12) return Fail("ilp: the three plane points are on one line");
      const V3 d = a[1].v - a[0].v;
      const double den = Dot(n, d);
      if (std::fabs(den) < 1e-12 * Len(n) * std::max(Len(d), 1e-300)) return Fail("ilp: the line is parallel to the plane");
      const double t = Dot(n, a[2].v - a[0].v) / den;
      out = Vec(a[0].v + t * d);
      return true;
    }
    if (f == "mee") { if (!NeedPts(f, a, 2)) return false; out = Vec(0.5 * (a[0].v + a[1].v)); return true; }
    if (f == "nor") {
      if (a.size() == 1) {  // the unit normal of a vector in the XY plane (a quarter turn counter-clockwise)
        if (!NeedPts(f, a, 1)) return false;
        const double l = std::hypot(a[0].v.x, a[0].v.y);
        if (l < 1e-14) return Fail("nor: the vector has no XY direction");
        out = Vec({-a[0].v.y / l, a[0].v.x / l, 0});
        return true;
      }
      if (!NeedPts(f, a, 3)) return false;  // the unit normal of the plane through three points
      const V3 n = Cross(a[1].v - a[0].v, a[2].v - a[0].v);
      const double l = Len(n);
      if (l < 1e-12) return Fail("nor: the three points are on one line");
      out = Vec((1.0 / l) * n);
      return true;
    }
    if (f == "pld") {
      if (!NeedPts(f, a, 2, 1)) return false;
      const V3 d = a[1].v - a[0].v;
      const double l = Len(d);
      if (l < 1e-14) return Fail("pld: the two points coincide");
      out = Vec(a[0].v + (a[2].n / l) * d);
      return true;
    }
    if (f == "plt") { if (!NeedPts(f, a, 2, 1)) return false; out = Vec(a[0].v + a[2].n * (a[1].v - a[0].v)); return true; }
    if (f == "vec") { if (!NeedPts(f, a, 2)) return false; out = Vec(a[1].v - a[0].v); return true; }
    if (f == "vec1") {
      if (!NeedPts(f, a, 2)) return false;
      const V3 d = a[1].v - a[0].v;
      const double l = Len(d);
      if (l < 1e-14) return Fail("vec1: the two points coincide");
      out = Vec((1.0 / l) * d);
      return true;
    }
    if (f == "rot") {
      if (a.size() == 3) {  // about a point, in the XY plane
        if (!NeedPts(f, a, 2, 1)) return false;
        const double t = a[2].n * kPi / 180.0, c = std::cos(t), sn = std::sin(t);
        const V3 d = a[0].v - a[1].v;
        out = Vec(a[1].v + V3{d.x * c - d.y * sn, d.x * sn + d.y * c, d.z});
        return true;
      }
      if (!NeedPts(f, a, 3, 1)) return false;  // about the axis through two points
      V3 k = a[2].v - a[1].v;
      const double l = Len(k);
      if (l < 1e-14) return Fail("rot: the two axis points coincide");
      k = (1.0 / l) * k;
      const double t = a[3].n * kPi / 180.0, c = std::cos(t), sn = std::sin(t);
      const V3 p = a[0].v - a[1].v;
      const V3 r = c * p + sn * Cross(k, p) + (Dot(k, p) * (1 - c)) * k;  // Rodrigues' rotation formula
      out = Vec(a[1].v + r);
      return true;
    }
    if (f == "cur") {
      if (!a.empty()) return Fail("cur takes no argument");
      V3 p;
      if (!host || !host->cur || !host->cur(p)) return Fail("cur: no point was picked");
      out = Vec(p);
      return true;
    }
    if (f == "rad") {
      if (!a.empty()) return Fail("rad takes no argument");
      double r = 0;
      if (!host || !host->rad || !host->rad(r)) return Fail("rad: no circle or arc was picked");
      out = Num(r);
      return true;
    }
    return Fail("unknown function " + f);
  }
};

}  // namespace calc_detail

inline CalResult Calc(const std::string& expression, const CalHost* host = nullptr) {
  calc_detail::Parser p(expression, host);
  CalResult r;
  if (!p.Expr(r.value)) { r.error = p.err.empty() ? "syntax error" : p.err; return r; }
  p.Ws();
  if (p.i != expression.size()) { r.error = "unexpected text after the expression"; return r; }
  r.ok = true;
  return r;
}

inline std::string FormatCalValue(const CalValue& v) {
  char b[160];
  if (v.is_vec) {
    std::snprintf(b, sizeof b, "[%.10g,%.10g,%.10g]", v.v.x + 0.0, v.v.y + 0.0, v.v.z + 0.0);
  } else {
    std::snprintf(b, sizeof b, "%.10g", v.n + 0.0);
  }
  return b;
}

// ===========================================================================================================================
// Status-line macros: text with $(function,arg,...) calls; every call is evaluated afresh each time the text is produced.
struct DieselHost {
  std::function<bool(const std::string& name, std::string& value)> getvar;
};
struct DieselResult {
  std::string text;
  bool ok = true;
};

namespace diesel_detail {

inline std::string Trim(const std::string& s) {
  size_t a = 0, b = s.size();
  while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
  while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
  return s.substr(a, b - a);
}
inline bool ToNum(const std::string& s, double& d) {
  const std::string t = Trim(s);
  if (t.empty()) return false;
  char* end = nullptr;
  d = std::strtod(t.c_str(), &end);
  return end == t.c_str() + t.size() && std::isfinite(d);
}
inline std::string NumText(double d) {
  char b[64];
  if (d == std::floor(d) && std::fabs(d) < 1e15) std::snprintf(b, sizeof b, "%.0f", d + 0.0);
  else std::snprintf(b, sizeof b, "%.10g", d);
  return b;
}

struct Ev {
  const DieselHost& host;
  bool ok = true;
  int depth = 0;
  bool marked = false;   // embed the markers $(name,??) and $(name)?? for bad arguments and unknown functions
  std::vector<std::string> names;  // the calls being applied, as typed (for the markers)
  explicit Ev(const DieselHost& h) : host(h) {}

  // Evaluates `text`: plain characters are kept, every $( ... ) call is replaced by its value.
  std::string Eval(const std::string& text) {
    if (++depth > 64) { ok = false; --depth; return "$?"; }
    std::string out;
    size_t i = 0;
    while (i < text.size()) {
      if (text[i] == '$' && i + 1 < text.size() && text[i + 1] == '(') {
        size_t end = 0;
        std::string call = ParseCall(text, i + 2, end);
        if (end == 0) { ok = false; out += "$?"; break; }
        out += call;
        i = end;
      } else out += text[i++];
    }
    --depth;
    return out;
  }

  // Splits the call that starts after "$(" into the function name and its raw argument texts; `end` is one past the closing ')', 0 if unbalanced.
  std::string ParseCall(const std::string& t, size_t pos, size_t& end) {
    std::vector<std::string> parts;
    std::string cur;
    int depth_p = 0;
    bool quoted = false;
    size_t i = pos;
    for (; i < t.size(); ++i) {
      const char c = t[i];
      if (c == '"') { quoted = !quoted; cur += c; continue; }
      if (!quoted) {
        if (c == '$' && i + 1 < t.size() && t[i + 1] == '(') { ++depth_p; cur += "$("; ++i; continue; }
        if (c == '(') { ++depth_p; cur += c; continue; }
        if (c == ')') {
          if (depth_p == 0) { parts.push_back(cur); end = i + 1; return Apply(parts); }
          --depth_p; cur += c; continue;
        }
        if (c == ',' && depth_p == 0) { parts.push_back(cur); cur.clear(); continue; }
      }
      cur += c;
    }
    end = 0;
    return "$?";
  }

  static std::string Unquote(const std::string& s) {
    if (s.size() >= 2 && s.front() == '"' && s.back() == '"') return s.substr(1, s.size() - 2);
    return s;
  }
  std::string Arg(const std::vector<std::string>& p, size_t k) { return Unquote(Eval(p[k])); }
  bool Num(const std::vector<std::string>& p, size_t k, double& d) {
    if (k >= p.size() || !ToNum(Arg(p, k), d)) { ok = false; return false; }
    return true;
  }
  // A bad argument list: $? as ever, or in marked mode $(name,??) (a call without a name is a syntax error, $?).
  std::string Bad() {
    ok = false;
    if (!marked || names.empty() || names.back().empty()) return "$?";
    return "$(" + names.back() + ",?" + "?)";
  }
  // A function that does not exist: $? as ever, or in marked mode $(name)??.
  std::string Unknown() {
    ok = false;
    if (!marked || names.empty() || names.back().empty()) return "$?";
    return "$(" + names.back() + ")?" + "?";
  }

  std::string Apply(const std::vector<std::string>& p) {
    names.push_back(Trim(p.empty() ? "" : p[0]));
    const std::string r = ApplyBody(p);
    names.pop_back();
    return r;
  }
  std::string ApplyBody(const std::vector<std::string>& p) {
    std::string f = names.back();
    for (char& c : f) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    const size_t n = p.size() - 1;  // argument count
    if (f == "+" || f == "*" || f == "-" || f == "/") {
      if (n < 2 || n > 9) return Bad();
      double acc = 0, x = 0;
      if (!Num(p, 1, acc)) return Bad();
      for (size_t k = 2; k <= n; ++k) {
        if (!Num(p, k, x)) return Bad();
        if (f == "+") acc += x; else if (f == "-") acc -= x; else if (f == "*") acc *= x;
        else { if (x == 0) return Bad(); acc /= x; }
      }
      return NumText(acc);
    }
    if (f == "=" || f == "<" || f == ">" || f == "!=" || f == "<=" || f == ">=") {
      double a = 0, b = 0;
      if (n != 2 || !Num(p, 1, a) || !Num(p, 2, b)) return Bad();
      const bool r = f == "=" ? a == b : f == "<" ? a < b : f == ">" ? a > b : f == "!=" ? a != b : f == "<=" ? a <= b : a >= b;
      return r ? "1" : "0";
    }
    if (f == "and" || f == "or" || f == "xor") {
      if (n < 2 || n > 9) return Bad();
      double d = 0;
      if (!Num(p, 1, d)) return Bad();
      long long acc = static_cast<long long>(d);
      for (size_t k = 2; k <= n; ++k) {
        if (!Num(p, k, d)) return Bad();
        const long long v = static_cast<long long>(d);
        acc = f == "and" ? (acc & v) : f == "or" ? (acc | v) : (acc ^ v);
      }
      return std::to_string(acc);
    }
    if (f == "eq") { if (n != 2) return Bad(); return Arg(p, 1) == Arg(p, 2) ? "1" : "0"; }
    if (f == "if") {
      if (n < 2 || n > 3) return Bad();
      double c = 0;
      if (!Num(p, 1, c)) return Bad();
      if (c != 0) return Arg(p, 2);
      return n == 3 ? Arg(p, 3) : "";
    }
    if (f == "eval") { if (n != 1) return Bad(); return Eval(Arg(p, 1)); }
    if (f == "fix") { double d = 0; if (n != 1 || !Num(p, 1, d)) return Bad(); return NumText(std::trunc(d)); }
    if (f == "getvar") {
      if (n != 1 || !host.getvar) return Bad();
      std::string v;
      if (!host.getvar(Trim(Arg(p, 1)), v)) return Bad();
      return v;
    }
    if (f == "strlen") { if (n != 1) return Bad(); return std::to_string(Arg(p, 1).size()); }
    if (f == "upper" || f == "lower") {
      if (n != 1) return Bad();
      std::string s = Arg(p, 1);
      for (char& c : s) c = static_cast<char>(f == "upper" ? std::toupper(static_cast<unsigned char>(c)) : std::tolower(static_cast<unsigned char>(c)));
      return s;
    }
    if (f == "substr") {  // substr(string, start [, length]), start counts from 1
      if (n < 2 || n > 3) return Bad();
      double st = 0, len = 1e9;
      if (!Num(p, 2, st) || (n == 3 && !Num(p, 3, len))) return Bad();
      const std::string s = Arg(p, 1);
      if (st < 1 || len < 0) return Bad();
      const size_t b = static_cast<size_t>(st) - 1;
      if (b >= s.size()) return "";
      return s.substr(b, static_cast<size_t>(std::min(len, 1e9)));
    }
    return Unknown();
  }
};

}  // namespace diesel_detail

inline DieselResult DieselEval(const std::string& text, const DieselHost& host) {
  diesel_detail::Ev ev(host);
  DieselResult r;
  r.text = ev.Eval(text);
  r.ok = ev.ok;
  return r;
}

// DieselEval with the errors written into the text instead of the bare $?: a call with bad arguments (wrong number, not a number, division by zero, unknown variable) shows $(name,??), a call to a
// function that does not exist $(name)??, a call that is not closed or has no name $? (the rest of the text is dropped there), and an output longer than `max_length` characters is cut to the
// first max_length - 5 characters followed by $(++). Everything else in the text is evaluated as usual; `ok` is false when any marker is in the text.
inline DieselResult DieselEvalMarked(const std::string& text, const DieselHost& host, size_t max_length = 2048) {
  diesel_detail::Ev ev(host);
  ev.marked = true;
  DieselResult r;
  r.text = ev.Eval(text);
  r.ok = ev.ok;
  if (max_length >= 5 && r.text.size() > max_length) {
    r.text = r.text.substr(0, max_length - 5) + "$(++)";
    r.ok = false;
  }
  return r;
}

// The text MODEMACRO shows: constant text unchanged, every $() call evaluated from the current state; an empty value shows the default (empty here).
inline std::string ModemacroText(const std::string& modemacro, const DieselHost& host) { return DieselEval(modemacro, host).text; }

}  // namespace dino8::kernel::cad2d
