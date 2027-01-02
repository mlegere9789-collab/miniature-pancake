// SQ26 outscape: the default side limit and the refusals of the largest-image calculation (second test of D8-ENSCAPE-EXPORT-0016, with Sq26OutscapeLargestImageFollowsTheMemoryBudget).
// Functions under test: dino8/kernel/outscape_sq26_cam.h (LargestImageForMemory). Oracles: the side limit 16384 of the statement, worked by hand, and the linear-scan reference of the first test.
#include <cmath>
#include <limits>
#include <string>

#include "dino8/kernel/outscape_sq26_cam.h"
#include "test_registry.h"

namespace os = dino8::kernel::outscape;

// Clauses: without a side limit argument the limit is 16384 (plenty of memory at 1:1 gives 16384 x 16384, at 16:9 16384 x 9216, at 0.5 the height limit 8192 x 16384); a budget of 0 or below, not a number or
// infinite is refused whatever the other values, and so is a budget of exactly 0 bytes; a budget of exactly one pixel (16 bytes at 16 bytes a pixel) gives 1 x 1 while one byte less is refused; a side
// limit of 0 or below is refused whatever the budget.
D8_EXTRA_TEST(Sq26OutscapeLargestImageDefaultSideLimitAndRefusals) {
  auto s = os::LargestImageForMemory(1e18, 16.0, 1.0);
  d8test::Check(s.ok && s.width == 16384 && s.height == 16384, "without a side limit argument the limit is 16384: 1:1 gives 16384 x 16384");
  s = os::LargestImageForMemory(1e18, 16.0, 16.0 / 9.0);
  d8test::Check(s.ok && s.width == 16384 && s.height == 9216, "16:9 gives 16384 x 9216 with the default limit");
  s = os::LargestImageForMemory(1e18, 16.0, 0.5);
  d8test::Check(s.ok && s.width == 8192 && s.height == 16384, "aspect 0.5 gives 8192 x 16384 with the default limit");
  const double nan = std::numeric_limits<double>::quiet_NaN(), inf = std::numeric_limits<double>::infinity();
  d8test::Check(!os::LargestImageForMemory(0.0, 16.0, 1.0).ok && !os::LargestImageForMemory(-1e9, 16.0, 1.0).ok && !os::LargestImageForMemory(nan, 16.0, 1.0).ok && !os::LargestImageForMemory(inf, 16.0, 1.0).ok, "a budget of 0, below 0, not a number or infinite is refused");
  s = os::LargestImageForMemory(16.0, 16.0, 1.0);
  d8test::Check(s.ok && s.width == 1 && s.height == 1 && !os::LargestImageForMemory(15.99, 16.0, 1.0).ok, "a budget of exactly one pixel gives 1 x 1 and one byte less is refused");
  d8test::Check(!os::LargestImageForMemory(1e18, 16.0, 1.0, 0).ok && !os::LargestImageForMemory(1e18, 16.0, 1.0, -5).ok && os::LargestImageForMemory(1e18, 16.0, 1.0, 1).ok, "a side limit of 0 or below is refused and a limit of 1 gives one pixel");
  d8test::Check(os::LargestImageForMemory(1e18, 16.0, 1.0, 1).width == 1 && os::LargestImageForMemory(1e18, 16.0, 1.0, 1).height == 1, "with the side limit 1 the image is 1 x 1");
}
