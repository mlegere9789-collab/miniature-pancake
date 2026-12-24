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
// 1.25830 (twice) and 1.29099. The same box turned by 45 degrees about z (centre (1,-2,5)) has centroidal Ixx = Iyy = 45, Izz = 26, Ixy = -5 and origin products -53, 120, -240, moments 741, 669, 146. An inside-out box is refused.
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
  {
    // the 2 x 3 x 4 box turned by 45 degrees about z with its centre at (1, -2, 5): centroidal products Ixy = V (a^2 - b^2)/24 = -5 (Ixz = Iyz = 0), Ixx = Iyy =
    // V ((a^2 + b^2)/24 + c^2/12) = 45, Izz = V (a^2 + b^2)/12 = 26; about the origin Ixy = -5 + 24 x 1 x (-2) = -53, Ixz = 24 x 1 x 5 = 120, Iyz = 24 x (-2) x 5 = -240,
    // Ixx = 45 + 24 (4 + 25) = 741, Iyy = 45 + 24 (1 + 25) = 669, Izz = 26 + 24 (1 + 4) = 146; the principal moments are still 26, 40, 50 (45 -+ 5 and 26)
    Mesh turned = QuadBox(-1, -1.5, -2, 1, 1.5, 2);
    const double c45 = std::cos(kPi / 4.0), s45 = std::sin(kPi / 4.0);
    for (int i = 0; i < turned.raw().m_V.Count(); ++i) {
      const ON_3fPoint q = turned.raw().m_V[i];
      turned.raw().m_V[i] = ON_3fPoint(float(1.0 + q.x * c45 - q.y * s45), float(-2.0 + q.x * s45 + q.y * c45), float(5.0 + q.z));
    }
    const MassProperties t = turned.VolumeMassProperties();
    d8test::Check(Near(t.volume, 24.0, 1e-4) && Near(t.centroid.x, 1.0, 1e-5) && Near(t.centroid.y, -2.0, 1e-5) && Near(t.centroid.z, 5.0, 1e-5), "turned box: volume 24, centroid (1, -2, 5)");
    d8test::Check(Near(t.ixx, 45.0, 1e-3) && Near(t.iyy, 45.0, 1e-3) && Near(t.izz, 26.0, 1e-3), "turned box: moments about the centroid 45, 45, 26");
    d8test::Check(Near(t.ixy, -5.0, 1e-3) && Near(t.ixz, 0.0, 1e-3) && Near(t.iyz, 0.0, 1e-3), "turned box: product of inertia about the centroid Ixy = -5");
    d8test::Check(Near(t.ixy_origin, -53.0, 1e-2) && Near(t.ixz_origin, 120.0, 1e-2) && Near(t.iyz_origin, -240.0, 1e-2), "turned box: products about the origin -53, 120, -240");
    d8test::Check(Near(t.ixx_origin, 741.0, 1e-2) && Near(t.iyy_origin, 669.0, 1e-2) && Near(t.izz_origin, 146.0, 1e-2), "turned box: moments about the origin 741, 669, 146");
    d8test::Check(Near(t.principal_moments[0], 26.0, 1e-3) && Near(t.principal_moments[1], 40.0, 1e-3) && Near(t.principal_moments[2], 50.0, 1e-3), "turned box: principal moments 26, 40, 50");
    d8test::Check(Near(t.radii_of_gyration[2], std::sqrt(50.0 / 24.0), 1e-5), "turned box: largest radius of gyration sqrt(50/24)");
  }
  for (int about = 0; about < 2; ++about) {
    // the same box turned by 45 degrees about x (then centroidal Ixy = Ixz = 0, Iyz = V (b^2 - c^2)/24 = -7, Ixx 50, Iyy = Izz = 33; origin products Ixy -48, Ixz 120,
    // Iyz -7 - 240 = -247, origin moments 746, 657, 153) or about y (Ixz = V (c^2 - a^2)/24 = +12, Ixx = Izz = 38, Iyy 40; origin products Ixy -48, Ixz 12 + 120 = 132,
    // Iyz -240, origin moments 734, 664, 158); both keep the principal moments 26, 40, 50
    Mesh turned = QuadBox(-1, -1.5, -2, 1, 1.5, 2);
    const double c45 = std::cos(kPi / 4.0), s45 = std::sin(kPi / 4.0);
    for (int i = 0; i < turned.raw().m_V.Count(); ++i) {
      const ON_3fPoint q = turned.raw().m_V[i];
      if (about == 0) turned.raw().m_V[i] = ON_3fPoint(float(1.0 + q.x), float(-2.0 + q.y * c45 - q.z * s45), float(5.0 + q.y * s45 + q.z * c45));
      else turned.raw().m_V[i] = ON_3fPoint(float(1.0 + q.x * c45 + q.z * s45), float(-2.0 + q.y), float(5.0 - q.x * s45 + q.z * c45));
    }
    const MassProperties t = turned.VolumeMassProperties();
    const double want_c[2][6] = {{50, 33, 33, 0, 0, -7}, {38, 40, 38, 0, 12, 0}};         // ixx iyy izz ixy ixz iyz about the centroid
    const double want_o[2][6] = {{746, 657, 153, -48, 120, -247}, {734, 664, 158, -48, 132, -240}};
    const double got_c[6] = {t.ixx, t.iyy, t.izz, t.ixy, t.ixz, t.iyz}, got_o[6] = {t.ixx_origin, t.iyy_origin, t.izz_origin, t.ixy_origin, t.ixz_origin, t.iyz_origin};
    bool ok_c = true, ok_o = true;
    for (int k = 0; k < 6; ++k) {
      ok_c = ok_c && Near(got_c[k], want_c[about][k], 2e-3);
      ok_o = ok_o && Near(got_o[k], want_o[about][k], 2e-2);
    }
    d8test::Check(ok_c, about == 0 ? "box turned about x: centroidal moments 50, 33, 33 and products 0, 0, -7" : "box turned about y: centroidal moments 38, 40, 38 and products 0, 12, 0");
    d8test::Check(ok_o, about == 0 ? "box turned about x: origin moments 746, 657, 153 and products -48, 120, -247" : "box turned about y: origin moments 734, 664, 158 and products -48, 132, -240");
    d8test::Check(Near(t.principal_moments[0], 26.0, 1e-3) && Near(t.principal_moments[1], 40.0, 1e-3) && Near(t.principal_moments[2], 50.0, 1e-3), "turned box: principal moments 26, 40, 50");
  }
  bool inside_out = false;
  try { (void)box.FlipNormals().VolumeMassProperties(); } catch (const std::invalid_argument&) { inside_out = true; }
  d8test::Check(inside_out, "an inside-out solid is refused (every moment would be negated)");
}
