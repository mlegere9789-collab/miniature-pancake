#include "dino8/kernel/gh_censustwentyfour.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>

namespace dino8::kernel::gh_censustwentyfour {

namespace {
double SubOp(double x, double y) { return x - y; }
double MulOp(double x, double y) { return x * y; }
double DivOp(double x, double y) { return x / y; }
double PowOp(double x, double y) { return std::pow(x, y); }
bool Broadcast(const Numbers& a, const Numbers& b, double (*op)(double, double), Numbers& out) {
  if (a.empty() || b.empty()) return false;
  const size_t n = std::max(a.size(), b.size());
  Numbers res;
  for (size_t i = 0; i < n; ++i) res.push_back(op(a[std::min(i, a.size() - 1)], b[std::min(i, b.size() - 1)]));
  out = res;
  return true;
}
bool Finite(double x) { return std::isfinite(x); }
}  // namespace

bool Subtract(const Numbers& a, const Numbers& b, Numbers& out) { return Broadcast(a, b, SubOp, out); }
bool Multiply(const Numbers& a, const Numbers& b, Numbers& out) { return Broadcast(a, b, MulOp, out); }
bool Divide(const Numbers& a, const Numbers& b, Numbers& out) { return Broadcast(a, b, DivOp, out); }
bool Power(const Numbers& a, const Numbers& b, Numbers& out) { return Broadcast(a, b, PowOp, out); }

bool Negative(const Numbers& a, Numbers& out) {
  Numbers res;
  for (double x : a) res.push_back(-x);
  out = res;
  return true;
}

bool Majority3(bool a, bool b, bool c) { return (a ? 1 : 0) + (b ? 1 : 0) + (c ? 1 : 0) >= 2; }

bool Sinc(double x, double& out) {
  if (!Finite(x)) return false;
  out = x == 0 ? 1.0 : std::sin(x) / x;
  return true;
}

bool ArcCosine(double x, double& out) {
  if (!(x >= -1.0 && x <= 1.0)) return false;
  out = std::acos(x);
  return true;
}

bool ArcTangent(double x, double& out) {
  if (std::isnan(x)) return false;
  out = std::atan(x);
  return true;
}

bool Secant(double x, double& out) {
  if (!Finite(x)) return false;
  out = 1.0 / std::cos(x);
  return true;
}

bool CoTangent(double x, double& out) {
  if (!Finite(x)) return false;
  const double s = std::sin(x);
  if (s == 0) return false;
  out = std::cos(x) / s;
  return true;
}

bool Cube(double x, double& out) {
  if (std::isnan(x)) return false;
  const double r = x * x * x;
  if (!Finite(r)) return false;
  out = r;
  return true;
}

bool Clamp(double x, double lo, double hi, double& out) {
  if (std::isnan(x) || std::isnan(lo) || std::isnan(hi)) return false;
  if (lo > hi) std::swap(lo, hi);
  out = x < lo ? lo : (x > hi ? hi : x);
  return true;
}

bool Extremes(const Numbers& v, double& lo, double& hi) {
  if (v.empty()) return false;
  double l = std::numeric_limits<double>::infinity(), h = -l;
  for (double x : v) {
    if (std::isnan(x)) return false;
    if (x < l) l = x;
    if (x > h) h = x;
  }
  lo = l;
  hi = h;
  return true;
}

bool WeightedAverage(const Numbers& v, const Numbers& w, double& out) {
  if (v.empty() || v.size() != w.size()) return false;
  double num = 0, den = 0;
  for (size_t i = 0; i < v.size(); ++i) {
    num += v.at(i) * w.at(i);
    den += w.at(i);
  }
  if (den == 0) return false;
  const double r = num / den;
  if (!Finite(r)) return false;
  out = r;
  return true;
}

bool ComplexArgument(double re, double im, double& arg, double& modulus) {
  if (!Finite(re) || !Finite(im) || (re == 0 && im == 0)) return false;
  arg = std::atan2(im, re);
  modulus = std::hypot(re, im);
  return true;
}

bool TriangleAngles(double a, double b, double c, double& angle_a, double& angle_b, double& angle_c) {
  if (!(a > 0 && b > 0 && c > 0)) return false;  // also catches NaN; a side of 0 or below and infinite sides fail the inequalities below
  if (a >= b + c || b >= a + c || c >= a + b) return false;
  auto ang = [](double x, double y, double z) { return std::acos(std::max(-1.0, std::min(1.0, (y * y + z * z - x * x) / (2 * y * z)))); };
  angle_a = ang(a, b, c);
  angle_b = ang(b, a, c);
  angle_c = ang(c, a, b);
  return true;
}

bool DivideDomain2(const Domain2& d, int nu, int nv, std::vector<Domain2>& out) {
  if (nu < 1 || nv < 1 || !Finite(d.u0) || !Finite(d.u1) || !Finite(d.v0) || !Finite(d.v1)) return false;
  if (static_cast<long long>(nu) * nv > 1000000) return false;
  auto edge = [](double s, double e, int i, int n) { return i == n ? e : s + (e - s) * i / n; };
  std::vector<Domain2> res;
  for (int j = 0; j < nv; ++j)
    for (int i = 0; i < nu; ++i) res.push_back({edge(d.u0, d.u1, i, nu), edge(d.u0, d.u1, i + 1, nu), edge(d.v0, d.v1, j, nv), edge(d.v0, d.v1, j + 1, nv)});
  out = res;
  return true;
}

bool FindDomain(const std::vector<Interval>& list, double x, int& index) {
  if (std::isnan(x)) return false;
  for (size_t i = 0; i < list.size(); ++i) {
    const double lo = std::min(list[i].a, list[i].b), hi = std::max(list[i].a, list[i].b);
    if (x >= lo && x <= hi) {
      index = static_cast<int>(i);
      return true;
    }
  }
  return false;
}

Items SetDifference(const Items& a, const Items& b) {
  Items out;
  for (const std::string& s : a)
    if (std::find(b.begin(), b.end(), s) == b.end() && std::find(out.begin(), out.end(), s) == out.end()) out.push_back(s);
  return out;
}

bool Disjoint(const Items& a, const Items& b) {
  for (const std::string& s : a)
    if (std::find(b.begin(), b.end(), s) != b.end()) return false;
  return true;
}

bool FindSimilar(const Numbers& list, double target, int& index, double& value) {
  if (list.empty() || !Finite(target)) return false;
  for (double x : list)
    if (!Finite(x)) return false;
  size_t best = 0;
  for (size_t i = 0; i < list.size(); ++i) {
    double di = std::fabs(list[i] - target), db = std::fabs(list[best] - target);
    if (std::isinf(di) || std::isinf(db)) {  // a distance beyond the double range: compare half distances, which cannot overflow for finite numbers
      di = std::fabs(list[i] * 0.5 - target * 0.5);
      db = std::fabs(list[best] * 0.5 - target * 0.5);
    }
    if (di < db) best = i;
  }
  index = static_cast<int>(best);
  value = list[best];
  return true;
}

Items SortText(const Items& in) {
  Items out = in;
  std::stable_sort(out.begin(), out.end());
  return out;
}

bool StreamFilter(const std::vector<Items>& streams, int gate, Items& out) {
  if (gate < 0 || static_cast<size_t>(gate) >= streams.size()) return false;
  out = streams[static_cast<size_t>(gate)];
  return true;
}

bool RotateDirection(const V3& p, const V3& centre, const V3& from, const V3& to, V3& out) {
  const double vals[] = {p.x, p.y, p.z, centre.x, centre.y, centre.z, from.x, from.y, from.z, to.x, to.y, to.z};
  for (double v : vals)
    if (!Finite(v)) return false;
  const double lf = std::sqrt(from.x * from.x + from.y * from.y + from.z * from.z);
  const double lt = std::sqrt(to.x * to.x + to.y * to.y + to.z * to.z);
  if (lf == 0 || lt == 0) return false;
  const V3 f{from.x / lf, from.y / lf, from.z / lf}, t{to.x / lt, to.y / lt, to.z / lt};
  const V3 k{f.y * t.z - f.z * t.y, f.z * t.x - f.x * t.z, f.x * t.y - f.y * t.x};
  const double s = std::sqrt(k.x * k.x + k.y * k.y + k.z * k.z);
  const double c = f.x * t.x + f.y * t.y + f.z * t.z;
  if (s < 1e-12) {
    if (std::signbit(c)) return false;
    out = p;
    return true;
  }
  const V3 u{k.x / s, k.y / s, k.z / s};
  const V3 r{p.x - centre.x, p.y - centre.y, p.z - centre.z};
  const double d = u.x * r.x + u.y * r.y + u.z * r.z;
  const V3 cr{u.y * r.z - u.z * r.y, u.z * r.x - u.x * r.z, u.x * r.y - u.y * r.x};
  out = {centre.x + r.x * c + cr.x * s + u.x * d * (1 - c), centre.y + r.y * c + cr.y * s + u.y * d * (1 - c), centre.z + r.z * c + cr.z * s + u.z * d * (1 - c)};
  return true;
}

}  // namespace dino8::kernel::gh_censustwentyfour
