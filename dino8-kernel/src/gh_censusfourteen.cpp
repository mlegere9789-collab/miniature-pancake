#include "dino8/kernel/gh_censusfourteen.h"

#include <cmath>
#include <cstddef>
#include <map>
#include <utility>

namespace dino8::kernel::gh_censusfourteen {

bool SwapRows(Matrix& m, int i, int j) {
  const int n = static_cast<int>(m.size());
  if (i < 0 || j < 0 || i >= n || j >= n) return false;
  std::swap(m[static_cast<size_t>(i)], m[static_cast<size_t>(j)]);
  return true;
}

bool BlurNumbers(const std::vector<double>& v, int radius, std::vector<double>& out) {
  if (radius < 0) return false;
  const long long n = static_cast<long long>(v.size());
  const long long rad = radius;
  std::vector<double> res;
  for (long long i = 0; i < n; ++i) {
    const long long lo = i - rad < 0 ? 0 : i - rad;
    const long long hi = i + rad > n - 1 ? n - 1 : i + rad;
    double sum = 0;
    for (long long k = lo; k <= hi; ++k) sum += v[static_cast<size_t>(k)];
    res.push_back(sum / static_cast<double>(hi - lo + 1));
  }
  out = res;
  return true;
}

Items DeleteConsecutive(const Items& in, bool closed) {
  Items out;
  for (const std::string& s : in)
    if (out.empty() || out.back() != s) out.push_back(s);
  if (closed && out.size() > 1 && out.back() == out.front()) out.pop_back();
  return out;
}

bool ReplaceMembers(Items& list, const std::vector<int>& idx, const Items& repl) {
  if (idx.size() != repl.size()) return false;
  const int n = static_cast<int>(list.size());
  for (int p : idx)
    if (p < 0 || p >= n) return false;
  for (size_t k = 0; k < idx.size(); ++k) list[static_cast<size_t>(idx[k])] = repl[k];
  return true;
}

bool SetMajority(const Items& in, std::string& out) {
  if (in.empty()) return false;
  std::map<std::string, int> count;
  for (const std::string& s : in) ++count[s];
  int best = 0;
  std::string pick;
  for (const std::string& s : in)
    if (count[s] > best) {
      best = count[s];
      pick = s;
    }
  out = pick;
  return true;
}

bool IsSubSet(const Items& a, const Items& b) {
  for (const std::string& s : a) {
    bool found = false;
    for (const std::string& t : b)
      if (s == t) found = true;
    if (!found) return false;
  }
  return true;
}

bool StreamGate(const Items& data, int gate, int outputs, std::vector<Items>& out) {
  if (outputs < 1 || gate < 0 || gate >= outputs) return false;
  std::vector<Items> res(static_cast<size_t>(outputs));
  res[static_cast<size_t>(gate)] = data;
  out = res;
  return true;
}

void SplitTree(const std::vector<Branch>& tree, const std::vector<int>& mask, std::vector<Branch>& matched, std::vector<Branch>& rest) {
  matched.clear();
  rest.clear();
  for (const Branch& b : tree) {
    bool ok = b.path.size() == mask.size();
    for (size_t k = 0; ok && k < mask.size(); ++k)
      if (mask[k] != -1 && mask[k] != b.path[k]) ok = false;
    (ok ? matched : rest).push_back(b);
  }
}

bool SmoothTime(double hours, double minutes, double seconds, Clock& out) {
  const double total = hours * 3600.0 + minutes * 60.0 + seconds;
  if (!std::isfinite(total) || total < 0 || total > 1e12) return false;
  const double d = std::floor(total / 86400.0);
  double rest = total - d * 86400.0;
  const double h = std::floor(rest / 3600.0);
  rest -= h * 3600.0;
  const double m = std::floor(rest / 60.0);
  rest -= m * 60.0;
  out.days = static_cast<long>(d);
  out.hour = static_cast<int>(h);
  out.minute = static_cast<int>(m);
  out.second = rest;
  return true;
}

bool FilletByDistance(P2 a, P2 b, P2 c, double d, Fillet& out) {
  const double ux = a.x - b.x, uy = a.y - b.y, vx = c.x - b.x, vy = c.y - b.y;
  const double lu = std::sqrt(ux * ux + uy * uy), lv = std::sqrt(vx * vx + vy * vy);
  if (!(lu > 1e-12) || !(lv > 1e-12) || !(d > 0) || d > lu || d > lv) return false;
  const double nux = ux / lu, nuy = uy / lu, nvx = vx / lv, nvy = vy / lv;
  const double cross = nux * nvy - nuy * nvx;
  const double dot = nux * nvx + nuy * nvy;
  if (std::fabs(cross) < 1e-9) return false;
  // tan(theta / 2) written so that neither a blunt nor a nearly straight corner loses digits
  const double half_tan = dot < 0 ? (1.0 - dot) / std::fabs(cross) : std::fabs(cross) / (1.0 + dot);
  const double r = d * half_tan;
  const double side = cross > 0 ? 1.0 : -1.0;  // the second edge lies to the left (1) or right (-1) of the first
  Fillet f;
  f.t1 = P2{b.x + d * nux, b.y + d * nuy};
  f.t2 = P2{b.x + d * nvx, b.y + d * nvy};
  f.centre = P2{f.t1.x - side * r * nuy, f.t1.y + side * r * nux};  // the normal to the first edge at its tangent point, towards the second edge
  f.radius = r;
  out = f;
  return true;
}

}  // namespace dino8::kernel::gh_censusfourteen
