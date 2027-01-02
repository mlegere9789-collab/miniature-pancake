// SQ20 r3 test repair (row D8-REVIT-CENSUS-0063, a boundary line that defines the slope): the side is read by its sign. Line (0,0) -> (10,0) at 3 m with slope 0.5: a point 2 m to the
// left (+y) is at 3 + 0.5 x 2 = 4.0 and 2 m to the right at 2.0 for a positive side (+1, +5); a negative side (-1, -5) mirrors it. A side of 0 (no side chosen) takes the left, like a
// positive side: 4.0 at 2 m left.
#include <cmath>
#include <string>

#include "dino8/kernel/bim3_calc.h"
#include "test_registry.h"

D8_EXTRA_TEST(Sq20R3DefiningLineSideIsReadBySignAndZeroIsTheLeft) {
  namespace b3 = dino8::kernel::bim3;
  const int sides[] = {1, 5, 0, -1, -5};
  const double left[] = {4.0, 4.0, 4.0, 2.0, 2.0};
  for (int i = 0; i < 5; ++i) {
    b3::SlopePlane p;
    const bool ok = b3::SlopeFromDefiningLine({0, 0}, {10, 0}, 3.0, 0.5, sides[i], p);
    const bool good = ok && std::fabs(p.ZAt(5, 2) - left[i]) < 1e-12 && std::fabs(p.ZAt(5, -2) - (6.0 - left[i])) < 1e-12 && std::fabs(p.ZAt(5, 0) - 3.0) < 1e-12;
    d8test::Check(good, (std::string("defining line: side ") + std::to_string(sides[i]) + " puts " + std::to_string(left[i]) + " m 2 m to the left and " + std::to_string(6.0 - left[i]) + " m 2 m to the right").c_str());
  }
}
