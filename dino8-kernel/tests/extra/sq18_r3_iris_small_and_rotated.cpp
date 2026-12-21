// SQ18 r3 test repair: the iris aperture for a radius of one pixel or less, the boundary of a disc, and a rotated polygon.
//  * a radius below 1 is still a radius: radius 0.5 contains the centre and the point (0.4, 0), not (0.6, 0), for a disc (fewer than 3 blades) and for a hexagon;
//  * the disc is closed: a point exactly at the radius is inside ((3, 4) at radius 5, 3^2 + 4^2 = 5^2), one a hair beyond is outside;
//  * a regular n-gon with its first corner at angle rot has its corners at rot + 2 pi k / n at the radius R and the middle of each edge at the apothem R cos(pi / n) in the direction
//    rot + pi / n + 2 pi k / n: a point 0.1 percent inside is inside, 0.1 percent outside is outside.
#include <cmath>
#include <string>

#include "dino8/kernel/outscape_lens.h"
#include "test_registry.h"

namespace os = dino8::kernel::outscape;

D8_EXTRA_TEST(Sq18R3IrisHasSmallRadiiClosedDiscAndRotatedCorners) {
  const double kPi = 3.14159265358979323846;
  for (int blades : {0, 1, 2, 3, 6}) {
    d8test::Check(os::InsideAperture(0.0, 0.0, 0.5, blades, 0.0) && os::InsideAperture(0.4, 0.0, 0.5, blades, 0.0) && !os::InsideAperture(0.6, 0.0, 0.5, blades, 0.0),
                  "radius 0.5: the centre and (0.4, 0) are inside, (0.6, 0) is outside");
  }
  d8test::Check(os::InsideAperture(3.0, 4.0, 5.0, 0, 0.0) && os::InsideAperture(5.0, 0.0, 5.0, 2, 0.7) && !os::InsideAperture(3.01, 4.01, 5.0, 0, 0.0), "the disc includes its circle: (3, 4) at radius 5 is inside, (3.01, 4.01) outside");
  d8test::Check(!os::InsideAperture(0.0, 0.0, 0.0, 6, 0.0) && !os::InsideAperture(0.0, 0.0, -1.0, 0, 0.0), "a radius that is not positive has no aperture");
  const double R = 20.0, rot = 0.3;
  for (int n : {3, 5, 6, 8}) {
    bool ok = true;
    for (int k = 0; k < n; ++k) {
      const double corner = rot + 2.0 * kPi * k / n, edge = rot + kPi / n + 2.0 * kPi * k / n, apothem = R * std::cos(kPi / n);
      ok = ok && os::InsideAperture(0.999 * R * std::cos(corner), 0.999 * R * std::sin(corner), R, n, rot) && !os::InsideAperture(1.001 * R * std::cos(corner), 1.001 * R * std::sin(corner), R, n, rot);
      ok = ok && os::InsideAperture(0.999 * apothem * std::cos(edge), 0.999 * apothem * std::sin(edge), R, n, rot) && !os::InsideAperture(1.001 * apothem * std::cos(edge), 1.001 * apothem * std::sin(edge), R, n, rot);
    }
    d8test::Check(ok, ("the " + std::to_string(n) + "-gon turned by 0.3 rad has its corners at R and its edge middles at the apothem, in the turned directions").c_str());
  }
}
