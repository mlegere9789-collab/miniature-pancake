#include "dino8/kernel/ux_perf.h"

#include <algorithm>
#include <cstdio>
#include <cmath>
#include <cstdlib>
#include <sstream>

namespace dino8::kernel::ux {

namespace {

// The shortest decimal text that reads back as exactly `v` (floating-point std::to_chars is not in every standard library the project builds with).
std::string ShortestDouble(double v) {
  char buf[40];
  for (int p = 1; p <= 17; ++p) {
    std::snprintf(buf, sizeof buf, "%.*g", p, v);
    if (std::strtod(buf, nullptr) == v) break;
  }
  return buf;
}
}  // namespace

double MedianSeconds(std::vector<double> v) {
  if (v.empty()) return 0.0;
  std::sort(v.begin(), v.end());
  const size_t n = v.size();
  return n % 2 == 1 ? v[n / 2] : 0.5 * (v[n / 2 - 1] + v[n / 2]);
}

GateReport CheckRegression(const std::vector<BenchTiming>& baseline, const std::vector<BenchTiming>& run, double max_slowdown) {
  GateReport r;
  for (const BenchTiming& b : baseline) {
    const BenchTiming* now = nullptr;
    for (const BenchTiming& t : run) if (t.name == b.name) { now = &t; break; }
    if (now == nullptr || now->seconds.empty()) { r.missing.push_back(b.name); continue; }
    const double base = MedianSeconds(b.seconds);
    if (!(base > 0.0)) { r.unusable.push_back(b.name); continue; }
    const double cur = MedianSeconds(now->seconds);
    const double slow = cur / base - 1.0;
    if (slow > max_slowdown + 1e-12) r.slower.push_back({b.name, base, cur, slow});
  }
  for (const BenchTiming& t : run) {
    bool known = false;
    for (const BenchTiming& b : baseline) if (b.name == t.name) { known = true; break; }
    if (!known) r.added.push_back(t.name);
  }
  r.pass = r.slower.empty() && r.missing.empty() && r.unusable.empty();
  return r;
}

std::string BaselineToText(const std::vector<BenchTiming>& b) {
  std::string s;
  for (const BenchTiming& t : b) {
    s += t.name + "=";
    for (size_t i = 0; i < t.seconds.size(); ++i) {
      if (i > 0) s += " ";
      s += ShortestDouble(t.seconds[i]);
    }
    s += "\n";
  }
  return s;
}

bool BaselineFromText(const std::string& text, std::vector<BenchTiming>& out) {
  std::vector<BenchTiming> v;
  std::istringstream in(text);
  std::string line;
  while (std::getline(in, line)) {
    if (line.empty()) continue;
    const size_t eq = line.find('=');
    if (eq == std::string::npos || eq == 0) return false;
    BenchTiming t;
    t.name = line.substr(0, eq);
    for (const BenchTiming& o : v) if (o.name == t.name) return false;
    std::istringstream vals(line.substr(eq + 1));
    std::string tok;
    while (vals >> tok) {
      char* end = nullptr;
      const double d = std::strtod(tok.c_str(), &end);
      if (end == tok.c_str() || *end != '\0' || !std::isfinite(d)) return false;
      t.seconds.push_back(d);
    }
    v.push_back(t);
  }
  out = v;
  return true;
}

}  // namespace dino8::kernel::ux
