#pragma once

// Small closed-form list, matrix, time and corner-fillet functions behind ten Grasshopper census rows (matrix rows, list smoothing, repeated neighbours, member
// replacement, majority, subset test, gate routing, tree splitting by a path mask, time from fractional parts, fillet by tangent distance).
// Items are compared by their text content (case counts). Every function returns false and leaves its result untouched when the input cannot give a defined answer; none throws.
#include <cmath>
#include <cstddef>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace dino8::kernel::gh_censusfourteen {

using Items = std::vector<std::string>;
using Matrix = std::vector<std::vector<double>>;

// Exchange rows i and j (counted from 0) of a matrix; the same index twice leaves it as it is.
inline bool SwapRows(Matrix& m, int i, int j) {
  const int n = static_cast<int>(m.size());
  if (i < 0 || j < 0 || i >= n || j >= n) return false;
  std::swap(m[static_cast<size_t>(i)], m[static_cast<size_t>(j)]);
  return true;
}

// Each output number is the plain mean of the input numbers from `radius` places before to `radius` places after it; near the ends only the places that exist are used.
inline bool BlurNumbers(const std::vector<double>& v, int radius, std::vector<double>& out) {
  if (radius < 0) return false;
  const long n = static_cast<long>(v.size());
  std::vector<double> res;
  for (long i = 0; i < n; ++i) {
    const long lo = i - radius < 0 ? 0 : i - radius;
    const long hi = i + radius > n - 1 ? n - 1 : i + radius;
    double sum = 0;
    for (long k = lo; k <= hi; ++k) sum += v[static_cast<size_t>(k)];
    res.push_back(sum / static_cast<double>(hi - lo + 1));
  }
  out = res;
  return true;
}

// Drop every item equal to the item just before it. With `closed` the list is a ring: a last item equal to the first is dropped as well (the first stays).
inline Items DeleteConsecutive(const Items& in, bool closed) {
  Items out;
  for (const std::string& s : in)
    if (out.empty() || out.back() != s) out.push_back(s);
  if (closed && out.size() > 1 && out.back() == out.front()) out.pop_back();
  return out;
}

// Put repl[k] at place idx[k], in order, so a place named twice ends with the later item. Both lists must be the same length and every place must exist.
inline bool ReplaceMembers(Items& list, const std::vector<int>& idx, const Items& repl) {
  if (idx.size() != repl.size()) return false;
  const int n = static_cast<int>(list.size());
  for (int p : idx)
    if (p < 0 || p >= n) return false;
  for (size_t k = 0; k < idx.size(); ++k) list[static_cast<size_t>(idx[k])] = repl[k];
  return true;
}

// The item that occurs most often; on a tie the one that appears first in the list. An empty list has none.
inline bool SetMajority(const Items& in, std::string& out) {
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

// True when every item of a is also an item of b (an empty a is always inside).
inline bool IsSubSet(const Items& a, const Items& b) {
  for (const std::string& s : a) {
    bool found = false;
    for (const std::string& t : b)
      if (s == t) found = true;
    if (!found) return false;
  }
  return true;
}

// `outputs` lists exist; the whole input goes to list number `gate`, every other list is empty.
inline bool StreamGate(const Items& data, int gate, int outputs, std::vector<Items>& out) {
  if (outputs < 1 || gate < 0 || gate >= outputs) return false;
  std::vector<Items> res(static_cast<size_t>(outputs));
  res[static_cast<size_t>(gate)] = data;
  out = res;
  return true;
}

// A tree branch is its path (list of whole numbers) and the items on it.
struct Branch {
  std::vector<int> path;
  Items items;
};

// A mask is a list of whole numbers; the value -1 stands for any number at that place. A branch matches when its path has the same length as the mask and agrees at every place that is not -1.
// matched and rest keep the order of the input branches.
inline void SplitTree(const std::vector<Branch>& tree, const std::vector<int>& mask, std::vector<Branch>& matched, std::vector<Branch>& rest) {
  matched.clear();
  rest.clear();
  for (const Branch& b : tree) {
    bool ok = b.path.size() == mask.size();
    for (size_t k = 0; ok && k < mask.size(); ++k)
      if (mask[k] != -1 && mask[k] != b.path[k]) ok = false;
    (ok ? matched : rest).push_back(b);
  }
}

struct Clock {
  long days = 0;
  int hour = 0;
  int minute = 0;
  double second = 0;
};

// Hours, minutes and seconds may each be fractional or larger than their usual range; the total in seconds is split into whole days, hours below 24, minutes below 60 and seconds below 60.
// A negative or non-finite total has no answer.
inline bool SmoothTime(double hours, double minutes, double seconds, Clock& out) {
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

struct P2 {
  double x = 0;
  double y = 0;
};

struct Fillet {
  P2 t1;      // tangent point on the edge towards a
  P2 t2;      // tangent point on the edge towards c
  P2 centre;
  double radius = 0;
};

// Round the corner at b between the edges b-a and b-c with an arc that touches both edges at distance d from b. The edges must have length, must not be on one line,
// and d must be above 0 and at most the shorter edge.
inline bool FilletByDistance(P2 a, P2 b, P2 c, double d, Fillet& out) {
  const double ux = a.x - b.x, uy = a.y - b.y, vx = c.x - b.x, vy = c.y - b.y;
  const double lu = std::sqrt(ux * ux + uy * uy), lv = std::sqrt(vx * vx + vy * vy);
  if (!(lu > 1e-12) || !(lv > 1e-12) || !(d > 0) || d > lu || d > lv) return false;
  const double nux = ux / lu, nuy = uy / lu, nvx = vx / lv, nvy = vy / lv;
  const double cross = nux * nvy - nuy * nvx;
  const double dot = nux * nvx + nuy * nvy;
  if (std::fabs(cross) < 1e-9) return false;
  const double theta = std::atan2(std::fabs(cross), dot);  // angle between the two edges, in (0, pi)
  const double r = d * std::tan(theta / 2.0);
  const double bx = nux + nvx, by = nuy + nvy;
  const double lb = std::sqrt(bx * bx + by * by);
  const double reach = d / std::cos(theta / 2.0);
  Fillet f;
  f.t1 = P2{b.x + d * nux, b.y + d * nuy};
  f.t2 = P2{b.x + d * nvx, b.y + d * nvy};
  f.centre = P2{b.x + reach * bx / lb, b.y + reach * by / lb};
  f.radius = r;
  out = f;
  return true;
}

}  // namespace dino8::kernel::gh_censusfourteen
