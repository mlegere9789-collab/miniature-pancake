// Register rows of the kernel-geometry factory (surface and solid part), squad 6 geometry. Every oracle is written in the comment above
// its test before the code under test is looked at: the focus-directrix property and Archimedes' volume of a paraboloid, the distance of a
// sphere centre to three planes, and closed-form areas of planar patches.
#include <algorithm>
#include <cmath>
#include <set>
#include <string>
#include <vector>

#include "dino8/kernel/brep.h"
#include "dino8/kernel/geom_ops.h"
#include "dino8/kernel/surface.h"
#include "test_registry.h"

namespace {

using dino8::kernel::Brep;
using dino8::kernel::Point3d;
using dino8::kernel::Vector3d;

const double kPi = 3.14159265358979323846;

Point3d P(double x, double y, double z) { return Point3d(x, y, z); }
std::string Msg(const std::string& what, double v) { return what + " (" + std::to_string(v) + ")"; }

}  // namespace

// SURF-0058 Paraboloid: "Draw a parabolic surface or capped solid from focus and direction." Oracle (a paraboloid z = r^2 / (4 f) about
// the axis through the focus F along d, vertex F - f d): every surface point P is as far from F as from the directrix plane through
// F - 2 f d (the focus property, written out with the axial coordinate (P - F) . d + 2 f); the opening radius is R = sqrt(4 f h) for depth
// h; Archimedes: the capped solid has volume (1/2) pi R^2 h = 2 pi f h^2, and the open sheet has the area
// (pi R / (6 h^2)) ((R^2 + 4 h^2)^(3/2) - R^3). Focus (1,2,3), direction (0,0,2), f = 3/4, h = 3 gives R = 3, volume 13.5 pi.
D8_EXTRA_TEST(Sq6GeoParaboloidHasTheFocusPropertyArchimedesVolumeAndTheSheetArea) {
  using dino8::kernel::MakeParaboloid;
  const Point3d focus = P(1, 2, 3);
  const double f = 0.75, h = 3.0, R = std::sqrt(4.0 * f * h);
  const Brep sheet = MakeParaboloid(focus, Vector3d(0, 0, 2), f, h, false);
  const Brep solid = MakeParaboloid(focus, Vector3d(0, 0, 2), f, h, true);
  d8test::Check(sheet.raw().IsValid() && solid.raw().IsValid() && solid.raw().IsSolid(), "the sheet and the capped solid are valid and the capped one is a closed solid");
  const double expected_volume = 0.5 * kPi * R * R * h;
  d8test::Check(std::fabs(solid.Volume() - expected_volume) < 1e-6 * expected_volume, Msg("capped volume is (1/2) pi R^2 h", solid.Volume() - expected_volume).c_str());
  const double lateral = kPi * R / (6.0 * h * h) * (std::pow(R * R + 4.0 * h * h, 1.5) - R * R * R);
  d8test::Check(std::fabs(sheet.Area() - lateral) < 1e-5 * lateral, Msg("sheet area equals the closed form", sheet.Area() - lateral).c_str());
  d8test::Check(std::fabs(solid.Area() - (lateral + kPi * R * R)) < 1e-5 * lateral, Msg("capped area adds the disc pi R^2", solid.Area() - lateral - kPi * R * R).c_str());
  // Focus property and bounds on the wall surface, for the axis (0,0,1) and for a tilted axis (1,1,0)/sqrt 2.
  const auto probe = [](const Brep& b, const Point3d& focus_pt, const Vector3d& axis, double fl, double* zmin, double* zmax, double* rmax) {
    const ON_Surface* wall = nullptr;
    for (int i = 0; i < b.raw().m_F.Count() && !wall; ++i) wall = b.raw().m_F[i].SurfaceOf();
    double worst = 1e9;
    if (!wall) return worst;
    worst = 0.0;
    const ON_Interval du = wall->Domain(0), dv = wall->Domain(1);
    for (int i = 0; i <= 24; ++i)
      for (int j = 0; j <= 24; ++j) {
        const Point3d q = wall->PointAt(du.ParameterAt(i / 24.0), dv.ParameterAt(j / 24.0));
        const double axial = (q - focus_pt) * axis + 2.0 * fl;  // distance from the directrix plane through F - 2 f d
        worst = std::max(worst, std::fabs(q.DistanceTo(focus_pt) - axial));
        if (zmin) *zmin = std::min(*zmin, (q - focus_pt) * axis);
        if (zmax) *zmax = std::max(*zmax, (q - focus_pt) * axis);
        if (rmax) *rmax = std::max(*rmax, ((q - focus_pt) - ((q - focus_pt) * axis) * axis).Length());
      }
    return worst;
  };
  double zmin = 1e9, zmax = -1e9, rmax = 0.0;
  const double worst = probe(sheet, focus, Vector3d(0, 0, 1), f, &zmin, &zmax, &rmax);
  d8test::Check(worst < 1e-9, Msg("every surface point is as far from the focus as from the directrix", worst).c_str());
  d8test::Check(std::fabs(zmin + f) < 1e-9 && std::fabs(zmax - (h - f)) < 1e-9 && std::fabs(rmax - R) < 1e-9, "the vertex is f behind the focus, the rim is h higher with radius R");
  // A tilted direction rotates the same solid: same volume, same focus property about the tilted axis.
  const Vector3d tilt(1.0 / std::sqrt(2.0), 1.0 / std::sqrt(2.0), 0.0);
  const Brep tilted = MakeParaboloid(P(0, 0, 0), Vector3d(3, 3, 0), f, h, true);
  d8test::Check(std::fabs(tilted.Volume() - expected_volume) < 1e-6 * expected_volume, "a tilted axis gives the same volume");
  const double tworst = probe(tilted, P(0, 0, 0), tilt, f, nullptr, nullptr, nullptr);
  d8test::Check(tworst < 1e-9, Msg("the focus property holds about the tilted axis", tworst).c_str());
  d8test::Check(solid.Volume() > kPi * R * R * h / 3.0 * 1.4, "the paraboloid holds 3/2 of the cone with the same rim and depth (more than 1.4 times)");
  // Negative controls.
  bool threw = false, threw2 = false;
  try { MakeParaboloid(focus, Vector3d(0, 0, 0), f, h, true); } catch (const std::invalid_argument&) { threw = true; }
  try { MakeParaboloid(focus, Vector3d(0, 0, 1), -1.0, h, true); } catch (const std::invalid_argument&) { threw2 = true; }
  d8test::Check(threw && threw2, "a zero direction and a negative focal length are rejected");
}

// SOLID-0021 SphereTangentToThreeSurfaces (planar surfaces): "Create a sphere of a given radius that is tangent to three surfaces." Oracle:
// a sphere of radius r is tangent to a plane (unit normal n, offset d) when its centre c has |n . c - d| = r, so for three planes with
// independent normals each choice of the three sides s_i = +-1 gives n_i . c = d_i + s_i r, 8 spheres. (1) Coordinate planes, r = 2: the
// centres are (+-2, +-2, +-2). (2) The planes x = 1, y = 2 and x + y + z = 6, r = 1: the centre is (1 + s1, 2 + s2, 6 + s3 sqrt 3 - x - y).
// Negative controls: two parallel planes have no sphere, and a non-positive radius is rejected.
D8_EXTRA_TEST(Sq6GeoSphereTangentToThreePlanesHasTheEightClosedFormCentres) {
  using dino8::kernel::SpheresTangentToThreePlanes;
  using dino8::kernel::SphereTangentToThreePlanesNear;
  const ON_Plane px(ON_3dPoint(0, 0, 0), ON_3dVector(1, 0, 0)), py(ON_3dPoint(0, 0, 0), ON_3dVector(0, 1, 0)), pz(ON_3dPoint(0, 0, 0), ON_3dVector(0, 0, 1));
  const auto spheres = SpheresTangentToThreePlanes(px, py, pz, 2.0);
  d8test::Check(spheres.size() == 8, "eight spheres tangent to the three coordinate planes");
  bool centres = true, radius = true;
  std::set<int> codes;
  for (const auto& t : spheres) {
    centres = centres && std::fabs(t.sphere.plane.origin.x - 2.0 * t.sides[0]) < 1e-12 && std::fabs(t.sphere.plane.origin.y - 2.0 * t.sides[1]) < 1e-12 &&
              std::fabs(t.sphere.plane.origin.z - 2.0 * t.sides[2]) < 1e-12;
    radius = radius && std::fabs(t.sphere.radius - 2.0) < 1e-15;
    codes.insert((t.sides[0] > 0) + 2 * (t.sides[1] > 0) + 4 * (t.sides[2] > 0));
  }
  d8test::Check(centres && radius && codes.size() == 8, "the centres are (+-2, +-2, +-2), all eight sign choices, radius 2");
  ON_Sphere near_one;
  d8test::Check(SphereTangentToThreePlanesNear(px, py, pz, 2.0, P(1, -1, 1), near_one) && Point3d(near_one.plane.origin).DistanceTo(P(2, -2, 2)) < 1e-12, "the sphere on the side of the point (1,-1,1) has the centre (2,-2,2)");

  const ON_Plane a(ON_3dPoint(1, 0, 0), ON_3dVector(1, 0, 0)), b(ON_3dPoint(0, 2, 0), ON_3dVector(0, 1, 0)), c(ON_3dPoint(2, 2, 2), ON_3dVector(1, 1, 1));
  const auto oblique = SpheresTangentToThreePlanes(a, b, c, 1.0);
  d8test::Check(oblique.size() == 8, "eight spheres for the oblique triple");
  double worst = 0.0, dist = 0.0;
  for (const auto& t : oblique) {
    const double x = 1.0 + t.sides[0], y = 2.0 + t.sides[1], z = 6.0 + t.sides[2] * std::sqrt(3.0) - x - y;
    worst = std::max(worst, Point3d(t.sphere.plane.origin).DistanceTo(P(x, y, z)));
    const Point3d o = t.sphere.plane.origin;
    // Distance to each plane, from the plane equations written out: |x - 1|, |y - 2| and |x + y + z - 6| / sqrt 3.
    dist = std::max(dist, std::max(std::fabs(std::fabs(o.x - 1.0) - 1.0), std::max(std::fabs(std::fabs(o.y - 2.0) - 1.0), std::fabs(std::fabs(o.x + o.y + o.z - 6.0) / std::sqrt(3.0) - 1.0))));
  }
  d8test::Check(worst < 1e-12 && dist < 1e-12, Msg("centres equal the closed form and are at distance 1 from each plane", std::max(worst, dist)).c_str());
  const ON_Plane parallel(ON_3dPoint(0, 0, 5), ON_3dVector(0, 0, 1));
  d8test::Check(SpheresTangentToThreePlanes(px, pz, parallel, 1.0).empty(), "two parallel planes give no sphere");
  bool threw = false;
  try { SpheresTangentToThreePlanes(px, py, pz, 0.0); } catch (const std::invalid_argument&) { threw = true; }
  d8test::Check(threw, "a zero radius is rejected");
}
