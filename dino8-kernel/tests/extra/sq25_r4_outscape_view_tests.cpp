// SQ25 r4 test-repair squad: Outscape row D8-ENSCAPE-PANO-0002 (a panorama is twice as wide as it is tall). The earlier test checks four heights; these add the whole
// range of heights: the width is exactly twice the height for every positive height (a sweep, and the largest height whose double fits a 32-bit int), and a height that is
// not positive or whose double would not fit is refused with a size of 0 x 0 instead of a wrapped negative width.
#include <climits>
#include <cstdint>
#include <initializer_list>

#include "dino8/kernel/outscape_view.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::outscape;
}

// Oracle: arithmetic. 2 x 1073741823 = 2147483646 = INT_MAX - 1 fits a signed 32-bit int and 2 x 1073741824 = 2^31 does not (so 1073741824 and above are refused); the 360 by 180
// degree coverage gives a ratio of exactly 2 for every height, so a sweep over 1..5000 and a set of large heights must give width == 2 * height with the height unchanged; zero and
// negative heights (also the smallest int) give 0 x 0.
D8_EXTRA_TEST(Sq25R4PanoramaSizeIsTwiceTheHeightForEveryHeightThatFits) {
  bool sweep = true;
  for (int h = 1; h <= 5000; ++h) {
    const PanoSize s = PanoramaSizeForHeight(h);
    if (s.height != h || s.width != 2 * h) sweep = false;
  }
  d8test::Check(sweep, "panorama size: width 2 h and height h for every height 1 to 5000");
  for (int h : {8192, 16384, 100000, 1000000, 536870912, 1073741822, 1073741823}) {
    const PanoSize s = PanoramaSizeForHeight(h);
    d8test::Check(s.height == h && static_cast<int64_t>(s.width) == 2 * static_cast<int64_t>(h), "panorama size: large heights keep the ratio of 2");
  }
  d8test::Check(PanoramaSizeForHeight(1073741823).width == 2147483646, "panorama size: 1073741823 gives 2147483646 x 1073741823");
  for (int h : {1073741824, 1073741825, 2000000000, INT_MAX}) {
    const PanoSize s = PanoramaSizeForHeight(h);
    d8test::Check(s.width == 0 && s.height == 0, "panorama size: a height whose double does not fit an int is refused with 0 x 0");
  }
  for (int h : {0, -1, -1024, INT_MIN}) {
    const PanoSize s = PanoramaSizeForHeight(h);
    d8test::Check(s.width == 0 && s.height == 0, "panorama size: a height of zero or below is refused with 0 x 0");
  }
}
