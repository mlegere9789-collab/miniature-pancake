#include "dino8/kernel/sq17_bim_marks.h"

#include <algorithm>
#include <cmath>

namespace dino8::kernel::sq17 {

namespace {
struct Kind {
  std::string partition, shape;
  double diameter, length;
  int number;
};
}  // namespace

MarkResult NumberBars(const std::vector<BarKind>& bars, const std::map<std::string, NumberScheme>& schemes) {
  MarkResult r;
  for (const auto& s : schemes)
    if (s.second.start < 1) { r.error = "a scheme must start at 1 or above"; return r; }
  for (const BarKind& b : bars)
    if (!(b.diameter > 0.0) || !(b.length > 0.0)) { r.error = "every bar needs a positive diameter and length"; return r; }
  std::vector<Kind> kinds;
  std::map<std::string, int> last_used;  // prefix -> highest number given so far
  for (const BarKind& b : bars) {
    NumberScheme sc;
    auto it = schemes.find(b.partition);
    if (it != schemes.end()) sc = it->second;
    int number = -1;
    for (const Kind& k : kinds)
      if (k.partition == b.partition && k.shape == b.shape && std::fabs(k.diameter - b.diameter) <= 1e-9 && std::fabs(k.length - b.length) <= 1e-6) {
        number = k.number;
        break;
      }
    if (number < 0) {
      auto lu = last_used.find(sc.prefix);
      number = lu == last_used.end() ? sc.start : std::max(sc.start, lu->second + 1);
      last_used[sc.prefix] = number;
      kinds.push_back({b.partition, b.shape, b.diameter, b.length, number});
      ++r.distinct;
    }
    r.numbers.push_back(number);
    r.marks.push_back(sc.prefix + std::to_string(number));
  }
  r.ok = true;
  return r;
}

}  // namespace dino8::kernel::sq17
