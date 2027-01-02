// SQ18 r3 test repair: PlaceHole refusals that leave the solid unchanged: a projection direction of zero length (no direction to project along), a face that is not planar,
// and a face index outside the solid (std::out_of_range). Oracle: the box 4 x 3 x 2 has the surface area 2 (12 + 8 + 6) = 52 before and after every refused call; its faces are
// planar; the sphere's faces are not.
#include <cmath>
#include <stdexcept>
#include <vector>

#include "dino8/kernel/brep.h"
#include "dino8/kernel/geom_ops.h"
#include "test_registry.h"

D8_EXTRA_TEST(Sq18R3PlaceHoleRefusesZeroDirectionNonPlanarFaceAndBadIndex) {
  using dino8::kernel::Brep;
  using dino8::kernel::PlaceHole;
  using dino8::kernel::Point3d;
  using dino8::kernel::Result;
  using dino8::kernel::Vector3d;
  const std::vector<Point3d> tri = {Point3d(1, 1, 5), Point3d(2, 1, 5), Point3d(2, 2, 5)};
  Brep box = Brep::BoxWelded(0, 0, 0, 4, 3, 2);
  d8test::Check(std::fabs(box.Area() - 52.0) < 1e-9, "fixture: the box has the area 52");
  d8test::Check(PlaceHole(box, 0, tri, Vector3d(0, 0, 0)) == Result::Failed && std::fabs(box.Area() - 52.0) < 1e-9, "a projection direction of zero length is refused and the box is unchanged");
  Brep sphere = Brep::SphereWelded(Point3d(0, 0, 0), 2.0);
  const double area = sphere.Area();
  d8test::Check(PlaceHole(sphere, 0, tri, Vector3d(0, 0, -1)) == Result::Failed && std::fabs(sphere.Area() - area) < 1e-9, "a face of a sphere is not planar: refused, the sphere is unchanged");
  bool low = false, high = false;
  try { PlaceHole(box, -1, tri, Vector3d(0, 0, -1)); } catch (const std::out_of_range&) { low = true; }
  try { PlaceHole(box, box.raw().m_F.Count(), tri, Vector3d(0, 0, -1)); } catch (const std::out_of_range&) { high = true; }
  d8test::Check(low && high, "face index -1 and a face index equal to the face count raise std::out_of_range");
}
