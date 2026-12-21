// SQ18 r3 test repair: Vertex Slide chooses the neighbour edge of the smallest angle to the mouse direction. Two edges whose angles to the mouse differ by only 1e-10 radian
// are NOT a tie: the smaller angle wins whatever the order in the list (a tie is two directions equal up to rounding noise, 1e-12 in the cosine, and goes to the lower index).
//
// Oracle: the neighbour directions are written as (cos t, sin t, 0) for angles t chosen here, the mouse points along +x, so the angle between a neighbour and the mouse is exactly
// t: the neighbour with the smaller t is the answer. The cosines differ by sin(t) dt = sin(0.5) x 1e-10 = 4.8e-11, far above the rounding noise of the dot product (1e-16)
// and above the 1e-12 of the tie rule.
#include <cmath>
#include <vector>

#include "dino8/kernel/object_transform.h"
#include "test_registry.h"

D8_EXTRA_TEST(Sq18R3VertexSlideSmallerAngleWinsEvenWhenTheDifferenceIsTiny) {
  using dino8::kernel::ChooseSlideNeighbour;
  using dino8::kernel::Point3d;
  using dino8::kernel::Vector3d;
  const Point3d p(2.0, -1.0, 3.0);
  const double ta = 0.5, tb = 0.5 + 1e-10;  // angle of neighbour A and of neighbour B from the mouse direction
  const Point3d a = p + Vector3d(std::cos(ta), std::sin(ta), 0.0) * 3.0, b = p + Vector3d(std::cos(tb), std::sin(tb), 0.0) * 5.0;
  const Vector3d mouse(1.0, 0.0, 0.0);
  d8test::Check(ChooseSlideNeighbour(p, {a, b}, mouse) == 0, "A (angle 0.5) listed first, B (0.5 + 1e-10) second: A, the smaller angle");
  d8test::Check(ChooseSlideNeighbour(p, {b, a}, mouse) == 1, "B listed first, A second: A again (index 1), the smaller angle wins although it comes later");
  // below the noise level of the cosine (angle difference 1e-14, cosine difference 5e-15): a tie, the lowest index wins
  const Point3d c = p + Vector3d(std::cos(0.5 + 1e-14), std::sin(0.5 + 1e-14), 0.0) * 4.0;
  d8test::Check(ChooseSlideNeighbour(p, {c, a}, mouse) == 0 && ChooseSlideNeighbour(p, {a, c}, mouse) == 0, "angles 1e-14 apart are a tie: the lower index, whichever order");
}
