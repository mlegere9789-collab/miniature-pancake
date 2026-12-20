// SQ10 mesh squad, file D: mass properties of closed solid meshes (Mesh::VolumeMassProperties) against the textbook closed forms.
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_edit.h"
#include "sq10_mesh_support.h"
#include "test_registry.h"

// ---- D8-AUTOCAD-SOLID3D-0054: mass properties of a solid (volume, unit-density mass, bounding box, centroid, moments and products of inertia, radii of gyration) and its surface area
// Box a x b x c = 2 x 3 x 4 with its low corner at (1, -2, 5): V = 24, mass at unit density 24, box [1,3] x [-2,1] x [5,9], centroid (2, -0.5, 7), surface area
// 2 (ab + bc + ca) = 52. About the centroid Ixx = V (b^2 + c^2)/12 = 50, Iyy = V (a^2 + c^2)/12 = 40, Izz = V (a^2 + b^2)/12 = 26, products 0; about the origin (parallel
// axes) Ixx = 50 + 24 (0.25 + 49) = 1232, Iyy = 40 + 24 (4 + 49) = 1312, Izz = 26 + 24 (4 + 0.25) = 128 and the products of inertia integral(xy dV) = V cx cy = -24,
// integral(xz dV) = 336, integral(yz dV) = -84 (not negated). Principal moments 26, 40, 50 (ascending) about the z, y, x axes, radii of gyration sqrt(I / V) =
// 1.04083, 1.29099, 1.44338. Hexagonal prism (circumradius R = 2, depth h = 3, axis z, centred): area (n/2) R^2 sin(2 pi/n) = 10.3923, V = 31.1769; the polar moment of
// the regular n-gon is A (R^2/2)(1 - (2/3) sin^2(pi/n)), so Izz = V x 1.666667 = 51.9615 and Ixx = Iyy = V (1.666667/2 + h^2/12) = V x 1.583333 = 49.3636, radii
// 1.25830 (twice) and 1.29099. An inside-out box is refused.
D8_EXTRA_TEST(Sq10MeshSolidMassPropertiesFollowTheTextbookClosedForms) {
  using namespace dino8::kernel;
  using namespace sq10;
  const Mesh box = QuadBox(1, -2, 5, 3, 1, 9);
  const MassProperties p = box.VolumeMassProperties();
  d8test::Check(Near(p.volume, 24.0, 1e-4) && Near(box.Volume(), 24.0, 1e-4), "box: volume 24, which is also the mass at unit density");
  const BoundingBox bb = box.GetBoundingBox();
  d8test::Check(Near(bb.min.x, 1, 1e-6) && Near(bb.min.y, -2, 1e-6) && Near(bb.min.z, 5, 1e-6) && Near(bb.max.x, 3, 1e-6) && Near(bb.max.y, 1, 1e-6) && Near(bb.max.z, 9, 1e-6), "box: bounding box [1,3] x [-2,1] x [5,9]");
  d8test::Check(Near(p.centroid.x, 2.0, 1e-5) && Near(p.centroid.y, -0.5, 1e-5) && Near(p.centroid.z, 7.0, 1e-5), "box: centroid (2, -0.5, 7)");
  d8test::Check(Near(box.Area(), 52.0, 1e-4), "box: surface area 2 (ab + bc + ca) = 52");
  d8test::Check(Near(p.ixx, 50.0, 1e-3) && Near(p.iyy, 40.0, 1e-3) && Near(p.izz, 26.0, 1e-3), "box: moments about the centroid 50, 40, 26");
  d8test::Check(Near(p.ixy, 0.0, 1e-3) && Near(p.ixz, 0.0, 1e-3) && Near(p.iyz, 0.0, 1e-3), "box: products of inertia about the centroid vanish");
  d8test::Check(Near(p.ixx_origin, 1232.0, 0.01) && Near(p.iyy_origin, 1312.0, 0.01) && Near(p.izz_origin, 128.0, 0.01), "box: moments about the origin 1232, 1312, 128");
  d8test::Check(Near(p.ixy_origin, -24.0, 1e-2) && Near(p.ixz_origin, 336.0, 1e-2) && Near(p.iyz_origin, -84.0, 1e-2), "box: products of inertia about the origin -24, 336, -84");
  d8test::Check(Near(p.principal_moments[0], 26.0, 1e-3) && Near(p.principal_moments[1], 40.0, 1e-3) && Near(p.principal_moments[2], 50.0, 1e-3), "box: principal moments 26, 40, 50 in ascending order");
  d8test::Check(Near(std::abs(p.principal_axes[0].z), 1.0, 1e-6) && Near(std::abs(p.principal_axes[1].y), 1.0, 1e-6) && Near(std::abs(p.principal_axes[2].x), 1.0, 1e-6), "box: the principal axes are z, y, x");
  d8test::Check(Near(p.radii_of_gyration[0], std::sqrt(26.0 / 24.0), 1e-5) && Near(p.radii_of_gyration[1], std::sqrt(40.0 / 24.0), 1e-5) && Near(p.radii_of_gyration[2], std::sqrt(50.0 / 24.0), 1e-5), "box: radii of gyration 1.04083, 1.29099, 1.44338");
  const Mesh hex = MakeCylinderMesh(6, 2.0, 3.0, CapFill::NGon);
  const MassProperties h = hex.VolumeMassProperties();
  const double area = 3.0 * 4.0 * std::sin(kPi / 3.0), vol = area * 3.0;
  const double j = 2.0 * (1.0 - 2.0 / 3.0 * std::pow(std::sin(kPi / 6.0), 2.0));
  d8test::Check(Near(h.volume, vol, 1e-4) && Near(vol, 31.1769, 1e-4), "hexagonal prism: volume 31.1769");
  d8test::Check(Near(h.centroid.x, 0, 1e-5) && Near(h.centroid.y, 0, 1e-5) && Near(h.centroid.z, 0, 1e-5), "hexagonal prism: centroid at the origin");
  d8test::Check(Near(h.izz, vol * j, 1e-3) && Near(vol * j, 51.9615, 1e-3), "hexagonal prism: Izz = V x 1.666667 = 51.9615");
  d8test::Check(Near(h.ixx, vol * (j / 2.0 + 9.0 / 12.0), 1e-3) && Near(h.iyy, h.ixx, 1e-3) && Near(h.ixx, 49.3636, 1e-3), "hexagonal prism: Ixx = Iyy = V x 1.583333 = 49.3636");
  d8test::Check(Near(h.radii_of_gyration[0], std::sqrt(j / 2.0 + 0.75), 1e-5) && Near(h.radii_of_gyration[1], std::sqrt(j / 2.0 + 0.75), 1e-5) && Near(h.radii_of_gyration[2], std::sqrt(j), 1e-5), "hexagonal prism: radii of gyration 1.2583, 1.2583, 1.29099");
  bool inside_out = false;
  try { (void)box.FlipNormals().VolumeMassProperties(); } catch (const std::invalid_argument&) { inside_out = true; }
  d8test::Check(inside_out, "an inside-out solid is refused (every moment would be negated)");
}
