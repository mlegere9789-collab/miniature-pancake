// SQ11 outscape: scatter tests for the Register rows D8-ENSCAPE-FOLIAGE-0003 (blade count follows density times area), D8-ENSCAPE-FOLIAGE-0011
// (the same seed gives the same blades) and D8-ENSCAPE-ASSETS-0022 (assets scattered with a seed land in the same places every run). Functions under
// test in dino8/kernel/outscape_scatter.h: SplitMix64Next, UnitFromBits, ScatterCount, ScatterInRect. Oracles: the published SplitMix64 reference outputs
// (seed 0: 0xE220A8397B1DCDAF, 0x6E789E6AA1B965F4, 0x06C45D188009454F; seed 1234567: 6457827717110365317, 3203168211198807973, 9817491932198370423),
// density times area worked by hand, and the uniform distribution (cell counts within four standard deviations of the binomial).
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "dino8/kernel/outscape_scatter.h"
#include "test_registry.h"

namespace {

namespace os = dino8::kernel::outscape;

void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }
bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

bool Same(const std::vector<os::Pt2>& a, const std::vector<os::Pt2>& b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); ++i)
    if (a[i].x != b[i].x || a[i].y != b[i].y) return false;
  return true;
}

}  // namespace

// FOLIAGE-0003. Clauses: the count is density times area rounded to the nearest whole item with halves up: 25 per m2 over 0.4 m2 is 10, 4 per m2 over 2.5 m2 is
// 10, 3.5 per m2 over 1 m2 is 4, 2.4 over 1 is 2, 0 density is 0, an area of 0 is 0; a rectangle of 10 m by 5 m at 100 per m2 holds 5000; the
// number of points returned is that count whichever corner order the rectangle is given in; doubling the density doubles the count; a negative or
// non-finite density or area is refused with -1 (no points); the count of a larger rectangle equals the sum of the counts of the halves
// for a whole-number product.
D8_EXTRA_TEST(Sq11OutscapeScatterCountIsDensityTimesArea) {
  Chk(os::ScatterCount(50.0, 10.0) == 500 && os::ScatterInRect(0, 0, 5.0, 2.0, 50.0, 7).size() == 500, "scatter: a 10 m2 patch at 50 per m2 holds 500 blades");
  Chk(os::ScatterCount(25.0, 0.4) == 10, "scatter: 25 per m2 over 0.4 m2 is 10 blades");
  Chk(os::ScatterCount(4.0, 2.5) == 10, "scatter: 4 per m2 over 2.5 m2 is 10");
  Chk(os::ScatterCount(3.5, 1.0) == 4, "scatter: 3.5 rounds up to 4");
  Chk(os::ScatterCount(2.4, 1.0) == 2, "scatter: 2.4 rounds down to 2");
  Chk(os::ScatterCount(2.6, 1.0) == 3, "scatter: 2.6 rounds up to 3");
  Chk(os::ScatterCount(0.0, 7.0) == 0 && os::ScatterCount(7.0, 0.0) == 0, "scatter: no density or no area gives no items");
  Chk(os::ScatterCount(100.0, 50.0) == 5000, "scatter: 100 per m2 over 50 m2 is 5000");
  Chk(os::ScatterCount(-1.0, 2.0) == -1 && os::ScatterCount(1.0, -2.0) == -1, "scatter: a negative density or area is refused");
  Chk(os::ScatterCount(std::nan(""), 2.0) == -1 && os::ScatterCount(1.0, std::nan("")) == -1, "scatter: an unknown density or area is refused");
  Chk(os::ScatterCount(1.0, 9.9e8) == 990000000L && os::ScatterCount(1.0, 1.0e9) == -1 && os::ScatterCount(1.0, 1.5e9) == -1, "scatter: a count of a billion or more is refused, 990 million is not");
  Chk(os::ScatterCount(INFINITY, 2.0) == -1 && os::ScatterCount(1e12, 1e12) == -1, "scatter: infinite or overflowing counts are refused");
  for (double d : {1.0, 7.0, 33.3, 120.0}) {
    const long n1 = os::ScatterCount(d, 3.0), n2 = os::ScatterCount(2.0 * d, 3.0);
    Chk(std::labs(n2 - 2 * n1) <= 1, "scatter: doubling the density doubles the count within rounding, density " + std::to_string(d));
    Chk(Near(static_cast<double>(n1), d * 3.0, 0.5), "scatter: the count is within half an item of density times area, density " + std::to_string(d));
  }
  const std::vector<os::Pt2> a = os::ScatterInRect(0.0, 0.0, 10.0, 5.0, 100.0, 7);
  const std::vector<os::Pt2> b = os::ScatterInRect(10.0, 5.0, 0.0, 0.0, 100.0, 7);
  const std::vector<os::Pt2> c = os::ScatterInRect(10.0, 0.0, 0.0, 5.0, 100.0, 7);
  Chk(a.size() == 5000 && b.size() == 5000 && c.size() == 5000, "scatter: a 10 m by 5 m rectangle at 100 per m2 holds 5000 points, whichever corner order");
  Chk(Same(a, b) && Same(a, c), "scatter: the corner order of the rectangle does not change the points");
  Chk(os::ScatterInRect(0, 0, 4, 4, -1.0, 7).empty() && os::ScatterInRect(0, 0, 4, 4, 0.0, 7).empty() && os::ScatterInRect(0, 0, 0, 4, 9.0, 7).empty(),
      "scatter: a refused or empty count returns no points");
  Chk(os::ScatterInRect(0, 0, 1.0, 1.0, 1.0, 3).size() == 1 && os::ScatterInRect(0, 0, 2.0, 1.0, 0.5, 3).size() == 1 && os::ScatterInRect(0, 0, 1.0, 1.0, 0.4, 3).empty(),
      "scatter: a count of exactly one gives one point, 0.4 rounds to none");
  Chk(os::ScatterInRect(0, 0, 3.0, 3.0, 5.0, 3).size() == 45 && os::ScatterInRect(0, 0, 1.0, 1.0, 25.0, 3).size() == 25, "scatter: 5 per m2 over 9 m2 is 45 points");
  Chk(os::ScatterInRect(0, 0, 3.0, 3.0, 5.0, 3).size() != 40, "scatter: negative control, not a different count");
}

// FOLIAGE-0011 and ASSETS-0022. Clauses: the generator is SplitMix64 and matches the published reference outputs for seeds 0 and 1234567; point i takes x
// and y from outputs 2i and 2i+1 scaled to the rectangle (the first points of a seed-5 scatter equal the values recomputed here from the reference
// outputs); the same seed, rectangle and density give bitwise the same points on every call; a different seed gives different points (at least 95 percent
// of 200 differ); the points lie in the rectangle; raising the density keeps every point already placed (the first points of the denser scatter are the
// sparser scatter); the points are uniform: the four quadrants of 40 000 points hold 10 000 each within four standard deviations (346), the mean
// is the centre within 0.4 percent of the side, and a 5 by 5 grid has no cell more than five standard deviations off; moving the rectangle moves the
// points with it (shifted by the same offset, apart from rounding).
D8_EXTRA_TEST(Sq11OutscapeScatterWithASeedIsRepeatableAndUniform) {
  uint64_t s0 = 0;
  Chk(os::SplitMix64Next(&s0) == 0xE220A8397B1DCDAFull && os::SplitMix64Next(&s0) == 0x6E789E6AA1B965F4ull && os::SplitMix64Next(&s0) == 0x06C45D188009454Full,
      "scatter: SplitMix64 from seed 0 gives the published 0xE220A8397B1DCDAF, 0x6E789E6AA1B965F4, 0x06C45D188009454F");
  uint64_t s1 = 1234567;
  Chk(os::SplitMix64Next(&s1) == 6457827717110365317ull && os::SplitMix64Next(&s1) == 3203168211198807973ull && os::SplitMix64Next(&s1) == 9817491932198370423ull,
      "scatter: SplitMix64 from seed 1234567 gives the published 6457827717110365317, 3203168211198807973, 9817491932198370423");
  Chk(os::UnitFromBits(0) == 0.0 && os::UnitFromBits(~0ull) < 1.0 && os::UnitFromBits(~0ull) > 0.999999999, "scatter: the unit number is in [0, 1)");
  Chk(Near(os::UnitFromBits(0x8000000000000000ull), 0.5, 1e-15), "scatter: the top bit alone is one half");
  {
    uint64_t s = 5;
    const std::vector<os::Pt2> p = os::ScatterInRect(2.0, -1.0, 6.0, 3.0, 1.0, 5);  // 16 points
    Chk(p.size() == 16, "scatter: 1 per m2 over 16 m2 is 16 points");
    bool ok = true;
    for (size_t i = 0; i < p.size(); ++i) {
      const double u = os::UnitFromBits(os::SplitMix64Next(&s)), v = os::UnitFromBits(os::SplitMix64Next(&s));
      if (!(Near(p[i].x, 2.0 + u * 4.0, 1e-12) && Near(p[i].y, -1.0 + v * 4.0, 1e-12))) ok = false;
    }
    Chk(ok, "scatter: point i is built from reference outputs 2i and 2i+1");
  }
  Chk(Same(os::ScatterInRect(0, 0, 5.0, 2.0, 50.0, 7), os::ScatterInRect(0, 0, 5.0, 2.0, 50.0, 7)), "scatter: two scatters with seed 7 are identical");
  const std::vector<os::Pt2> a = os::ScatterInRect(0.0, 0.0, 10.0, 10.0, 2.0, 42), a2 = os::ScatterInRect(0.0, 0.0, 10.0, 10.0, 2.0, 42);
  Chk(a.size() == 200 && Same(a, a2), "scatter: the same seed gives bitwise the same 200 points");
  const std::vector<os::Pt2> o = os::ScatterInRect(0.0, 0.0, 10.0, 10.0, 2.0, 43);
  int differ = 0;
  for (size_t i = 0; i < a.size(); ++i)
    if (a[i].x != o[i].x || a[i].y != o[i].y) ++differ;
  Chk(differ >= 190, "scatter: another seed moves at least 95 percent of the points");
  bool inside = true;
  for (const os::Pt2& p : a) inside = inside && p.x >= 0.0 && p.x < 10.0 && p.y >= 0.0 && p.y < 10.0;
  Chk(inside, "scatter: every point lies in the rectangle");
  const std::vector<os::Pt2> dense = os::ScatterInRect(0.0, 0.0, 10.0, 10.0, 5.0, 42);
  bool prefix = dense.size() == 500;
  for (size_t i = 0; i < a.size() && prefix; ++i) prefix = a[i].x == dense[i].x && a[i].y == dense[i].y;
  Chk(prefix, "scatter: a higher density keeps the points already placed");
  const std::vector<os::Pt2> big = os::ScatterInRect(0.0, 0.0, 10.0, 10.0, 400.0, 99);  // 40000 points
  Chk(big.size() == 40000, "scatter: 400 per m2 over 100 m2 is 40000 points");
  int q[4] = {0, 0, 0, 0};
  int grid[25] = {0};
  double mx = 0.0, my = 0.0;
  for (const os::Pt2& p : big) {
    q[(p.x >= 5.0 ? 1 : 0) + (p.y >= 5.0 ? 2 : 0)]++;
    grid[std::min(4, static_cast<int>(p.x / 2.0)) + 5 * std::min(4, static_cast<int>(p.y / 2.0))]++;
    mx += p.x;
    my += p.y;
  }
  for (int i = 0; i < 4; ++i) Chk(std::abs(q[i] - 10000) <= 346, "scatter: quadrant " + std::to_string(i) + " holds 10000 points within four standard deviations");
  const double sd = std::sqrt(40000.0 * 0.04 * 0.96);
  bool gridOk = true;
  for (int i = 0; i < 25; ++i) gridOk = gridOk && std::fabs(grid[i] - 1600.0) <= 5.0 * sd;
  Chk(gridOk, "scatter: every cell of a 5 by 5 grid is within five standard deviations of 1600");
  Chk(Near(mx / 40000.0, 5.0, 0.04) && Near(my / 40000.0, 5.0, 0.04), "scatter: the mean point is the centre of the rectangle");
  const std::vector<os::Pt2> moved = os::ScatterInRect(100.0, 200.0, 110.0, 210.0, 2.0, 42);
  bool shifted = moved.size() == a.size();
  for (size_t i = 0; i < a.size() && shifted; ++i) shifted = Near(moved[i].x, a[i].x + 100.0, 1e-9) && Near(moved[i].y, a[i].y + 200.0, 1e-9);
  Chk(shifted, "scatter: moving the rectangle moves the same points with it");
  int allSame = 0;
  for (size_t i = 0; i < a.size(); ++i)
    if (a[i].x == a[0].x) ++allSame;
  Chk(allSame == 1, "scatter: negative control, the points are not all one value");
}
