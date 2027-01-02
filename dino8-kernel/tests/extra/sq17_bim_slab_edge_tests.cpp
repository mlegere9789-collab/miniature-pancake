// SQ17 bim: which side of an inclined slab edge the interior is on (D8-ARCHICAD-TOOLBOX-0023, together with extra::Sq17SlabSlopeEdgeAngleAndAxisPitch).
#include <cmath>

#include "dino8/kernel/sq17_bim_arch.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::sq17;
bool Near(double a, double b, double tol = 1e-12) { return std::fabs(a - b) <= tol; }
}  // namespace

// Edge (2,1)-(7,4) has direction (5,3); its left normal is (-3,5)/sqrt34. A slab sloping 15 degrees from it rises tan15 = 0.2679492 per metre of distance into the interior.
// Interior (12,9): signed distance ((12-2)(-3) + (9-1)(5))/sqrt34 = 10/5.830952 = 1.714986 to the left, height 3 + 1.714986 tan15 = 3.459529. Interior (6,2): distance
// ((6-2)(-3) + (2-1)(5))/sqrt34 = -7/5.830952 = -1.200490 (right of the edge), the slab rises towards it: 3 + 1.200490 tan15 = 3.321670. The gradient points to the left of the edge in the
// first case (a < 0, b > 0) and to its right in the second (a > 0, b < 0).
D8_EXTRA_TEST(Sq17SlabEdgeSideFarAndNear) {
  SlopePlane far = SlopeFromEdgeAngle({2, 1}, {7, 4}, 3.0, 15.0, {12, 9});
  d8test::Check(far.ok && Near(far.HeightAt(12, 9), 3.459529073920154) && far.a < 0 && far.b > 0 && Near(far.HeightAt(2, 1), 3.0) && Near(far.HeightAt(7, 4), 3.0), "slab edge side: an interior point (12,9) far along the inclined edge is on its left, the slab rises there to 3.4595");
  SlopePlane rgt = SlopeFromEdgeAngle({2, 1}, {7, 4}, 3.0, 15.0, {6, 2});
  d8test::Check(rgt.ok && Near(rgt.HeightAt(6, 2), 3.3216703517441077) && rgt.a > 0 && rgt.b < 0 && Near(rgt.HeightAt(2, 1), 3.0) && Near(rgt.HeightAt(7, 4), 3.0), "slab edge side: an interior point (6,2) near the start of the edge but on its right, the slab rises there to 3.3217");
  SlopePlane rev = SlopeFromEdgeAngle({7, 4}, {2, 1}, 3.0, 15.0, {6, 2});
  d8test::Check(rev.ok && Near(rev.HeightAt(6, 2), 3.3216703517441077) && Near(rev.a, rgt.a) && Near(rev.b, rgt.b), "slab edge side: reversing the edge direction gives the same slab for the same interior point");
}
