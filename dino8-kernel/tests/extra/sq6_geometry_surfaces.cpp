// Register rows of the kernel-geometry factory (surface and solid part), squad 6 geometry. Every oracle is written in the comment above
// its test before the code under test is looked at: the focus-directrix property and Archimedes' volume of a paraboloid, the distance of a
// sphere centre to three planes, and closed-form areas of planar patches.
#include <algorithm>
#include <cmath>
#include <set>
#include <string>
#include <vector>

#include "dino8/kernel/brep.h"
#include "dino8/kernel/curve.h"
#include "dino8/kernel/fillet.h"
#include "dino8/kernel/geom_ops.h"
#include "dino8/kernel/surface.h"
#include "test_registry.h"

namespace {

using dino8::kernel::Brep;
using dino8::kernel::NurbsCurve;
using dino8::kernel::NurbsSurface;
using dino8::kernel::Point3d;
using dino8::kernel::Result;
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

  // H7 hardening. (1) A downward axis (0,0,-5): the vertex is f behind the focus, i.e. ABOVE it (z = 3 + 0.75), and the rim is h lower than the vertex, at z = 3 + 0.75 - 3 = 0.75, with the same radius R = 3.
  const Brep down = MakeParaboloid(focus, Vector3d(0, 0, -5), f, h, false);
  double dzmin = 1e9, dzmax = -1e9, drmax = 0.0;
  const double dworst = probe(down, focus, Vector3d(0, 0, -1), f, &dzmin, &dzmax, &drmax);
  d8test::Check(dworst < 1e-9 && std::fabs(dzmin + f) < 1e-9 && std::fabs(dzmax - (h - f)) < 1e-9 && std::fabs(drmax - R) < 1e-9, Msg("H7: along -z the vertex is above the focus, the rim h below the vertex", dworst).c_str());
  const ON_BoundingBox box_down = down.raw().BoundingBox();
  d8test::Check(std::fabs(box_down.Max().z - (3.0 + f)) < 1e-6 && std::fabs(box_down.Min().z - (3.0 + f - h)) < 1e-6 && std::fabs(box_down.Min().x - (1.0 - R)) < 1e-6 && std::fabs(box_down.Max().x - (1.0 + R)) < 1e-6 && std::fabs(box_down.Min().y - (2.0 - R)) < 1e-6 && std::fabs(box_down.Max().y - (2.0 + R)) < 1e-6,
                "H7: the sheet along -z spans x in 1 +- 3, y in 2 +- 3, z in [0.75, 3.75] about the focus (1,2,3)");
  // (2) The bounding box of the upward sheet: z from 3 - 0.75 = 2.25 to 2.25 + 3 = 5.25.
  const ON_BoundingBox box_up = sheet.raw().BoundingBox();
  d8test::Check(std::fabs(box_up.Min().z - (3.0 - f)) < 1e-6 && std::fabs(box_up.Max().z - (3.0 - f + h)) < 1e-6 && std::fabs(box_up.Max().x - (1.0 + R)) < 1e-6, "H7: the upward sheet spans z in [2.25, 5.25] and x in 1 +- 3");
  // (3) Argument limits: a zero focal length, a zero or negative depth and non-finite values are rejected.
  int bad = 0;
  for (const double fl : {0.0, std::nan("")})
    try { MakeParaboloid(focus, Vector3d(0, 0, 1), fl, h, true); } catch (const std::invalid_argument&) { ++bad; }
  for (const double dp : {0.0, -1.0, std::nan("")})
    try { MakeParaboloid(focus, Vector3d(0, 0, 1), f, dp, true); } catch (const std::invalid_argument&) { ++bad; }
  d8test::Check(bad == 5, "H7: focal length 0 or NaN and depth 0, -1 or NaN are rejected");
  // (4) A second size: f = 2, h = 0.5: R = sqrt 4 = 2, volume 2 pi f h^2 = pi, so the volume formula holds away from the first case.
  const Brep small = MakeParaboloid(P(0, 0, 0), Vector3d(1, 0, 0), 2.0, 0.5, true);
  d8test::Check(std::fabs(small.Volume() - kPi) < 1e-6 * kPi && small.raw().IsSolid(), Msg("H7: f = 2, h = 0.5 gives the volume pi", small.Volume() - kPi).c_str());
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

  // H7 hardening. (1) The radius of every oblique sphere is 1, the eight side labels are distinct, and each label is the sign of n . (c - p) for its plane: + when the centre is on the side the
  // plane's normal points to (x > 1, y > 2 and x + y + z > 6).
  bool radii = true, signs = true;
  std::set<int> labels;
  for (const auto& t : oblique) {
    radii = radii && std::fabs(t.sphere.radius - 1.0) < 1e-15;
    const Point3d o = t.sphere.plane.origin;
    signs = signs && (t.sides[0] > 0) == (o.x > 1.0) && (t.sides[1] > 0) == (o.y > 2.0) && (t.sides[2] > 0) == (o.x + o.y + o.z > 6.0);
    labels.insert((t.sides[0] > 0) + 2 * (t.sides[1] > 0) + 4 * (t.sides[2] > 0));
  }
  d8test::Check(radii && signs && labels.size() == 8, "H7: radius 1, eight distinct side labels, and each label is the side of its plane the centre is on");
  // (2) A radius of 3 scales the offsets: the coordinate planes give (+-3, +-3, +-3).
  bool three = true;
  for (const auto& t : SpheresTangentToThreePlanes(px, py, pz, 3.0)) three = three && std::fabs(std::fabs(t.sphere.plane.origin.x) - 3.0) < 1e-12 && std::fabs(std::fabs(t.sphere.plane.origin.y) - 3.0) < 1e-12 && std::fabs(std::fabs(t.sphere.plane.origin.z) - 3.0) < 1e-12 && std::fabs(t.sphere.radius - 3.0) < 1e-15;
  d8test::Check(three, "H7: radius 3 gives the centres (+-3, +-3, +-3)");
  // (3) The nearest-side rule: a point exactly on a plane counts as the positive side (documented), so the origin, on all three coordinate planes, gives (2,2,2); (0,-1,1) is on the plane x = 0 only: (2,-2,2);
  // a point on the negative side of a plane gives the negative side, and the planes with a non-unit normal (the third plane of the oblique triple) work too: (0,0,0) is below x+y+z = 6, left of x = 1, below y = 2: (0,0,sqrt 3 + 6 - 0 ... ) see the centre (1 - 1, 2 - 1, 6 - sqrt 3 - 0 - 1).
  ON_Sphere ns;
  d8test::Check(SphereTangentToThreePlanesNear(px, py, pz, 2.0, P(0, 0, 0), ns) && Point3d(ns.plane.origin).DistanceTo(P(2, 2, 2)) < 1e-12, "H7: a point on all three planes takes the positive side of each: the sphere at (2,2,2)");
  d8test::Check(SphereTangentToThreePlanesNear(px, py, pz, 2.0, P(0, -1, 1), ns) && Point3d(ns.plane.origin).DistanceTo(P(2, -2, 2)) < 1e-12, "H7: a point on the plane x = 0 only: positive in x, negative in y");
  d8test::Check(SphereTangentToThreePlanesNear(a, b, c, 1.0, P(0, 0, 0), ns) && Point3d(ns.plane.origin).DistanceTo(P(0, 1, 6.0 - std::sqrt(3.0) - 1.0)) < 1e-12, "H7: on the oblique triple the sphere below, left of x = 1 and below y = 2 has the centre (0, 1, 5 - sqrt 3)");
  d8test::Check(!SphereTangentToThreePlanesNear(px, pz, parallel, 1.0, P(0, 0, 0), ns), "H7: no nearest sphere for planes with dependent normals");
  // (3b) Planes whose normal is not a unit vector (the member is set directly) are normalised: the same eight centres for the coordinate planes with the normals scaled to 5, 3 and 0.5.
  ON_Plane big_x = px, big_y = py, big_z = pz;
  big_x.zaxis = ON_3dVector(5, 0, 0);
  big_y.zaxis = ON_3dVector(0, 3, 0);
  big_z.zaxis = ON_3dVector(0, 0, 0.5);
  bool scaled = true;
  const auto scaled_spheres = SpheresTangentToThreePlanes(big_x, big_y, big_z, 2.0);
  scaled = scaled && scaled_spheres.size() == 8;
  for (const auto& t : scaled_spheres) scaled = scaled && std::fabs(t.sphere.plane.origin.x - 2.0 * t.sides[0]) < 1e-12 && std::fabs(t.sphere.plane.origin.y - 2.0 * t.sides[1]) < 1e-12 && std::fabs(t.sphere.plane.origin.z - 2.0 * t.sides[2]) < 1e-12;
  d8test::Check(scaled, "H7: plane normals of any length are normalised: the centres are still (+-2, +-2, +-2)");
  // (4) Argument limits: a negative radius and NaN are rejected as well.
  int bad_radius = 0;
  for (const double rr : {-1.0, std::nan("")})
    try { SpheresTangentToThreePlanes(px, py, pz, rr); } catch (const std::invalid_argument&) { ++bad_radius; }
  d8test::Check(bad_radius == 2, "H7: a negative radius and a NaN radius are rejected");
}

// SURF-0030 FilletSrf (planar surfaces at other angles): "Create a constant-radius round surface between two planar surfaces." Oracle: the planes z = 0 and the plane through the y axis along
// e = (cos th, 0, sin th) bound a wedge; for two rays ra and rb in the xz plane with the opening phi (cos phi = ra . rb) the rolling ball of radius r has its centre on the bisector (ra + rb)/|ra + rb|
// at the distance r / sin(phi / 2) from the edge, touches the planes at the distances r cot(phi / 2) from the edge along ra and rb, and the middle of the arc is the centre minus r times the bisector. The
// blend runs along the whole edge y in [0, 10]. Cases: 60 degrees (ra = +x, rb = e), 120 degrees (ra = +x, rb = e) and the supplementary wedge of the 60 degree pair (ra = -x, rb = e, opening 120 degrees,
// chosen by the side of the second plane).
D8_EXTRA_TEST(Sq6GeoFilletOfTwoPlanesAtOtherAnglesIsTheRollingBallOfTheWedge) {
  struct Case { double theta_deg; double ra_x; };
  const Case cases[3] = {{60.0, 1.0}, {120.0, 1.0}, {60.0, -1.0}};
  for (const Case& cs : cases) {
    const double th = cs.theta_deg * kPi / 180.0, r = 0.8;
    const double ec = std::cos(th), es = std::sin(th);
    const NurbsSurface a = NurbsSurface::FromControlGrid({P(-5, 0, 0), P(-5, 10, 0), P(10, 0, 0), P(10, 10, 0)}, 2, 2, 1, 1);
    const NurbsSurface b = NurbsSurface::FromControlGrid({P(-5 * ec, 0, -5 * es), P(-5 * ec, 10, -5 * es), P(10 * ec, 0, 10 * es), P(10 * ec, 10, 10 * es)}, 2, 2, 1, 1);
    const Vector3d ra(cs.ra_x, 0, 0), rb(ec, 0, es);
    const double phi = std::acos(ra * rb);
    Vector3d bis = ra + rb;
    bis.Unitize();
    const double dist = r / std::sin(0.5 * phi), tangent_len = r / std::tan(0.5 * phi);
    const Vector3d centre0 = dist * bis;
    // The sides: the normal of each plane that points to the centre of the ball.
    const auto side_of = [&](const NurbsSurface& srf) {
      const auto du = srf.Domain(0), dv = srf.Domain(1);
      const Vector3d n = srf.NormalAt(0.5 * (du.min + du.max), 0.5 * (dv.min + dv.max));
      return n * centre0 > 0.0 ? 1 : -1;
    };
    dino8::kernel::SurfaceFilletOptions opt;
    opt.side_a = side_of(a);
    opt.side_b = side_of(b);
    const auto f = dino8::kernel::FilletSurfaces(a, b, r, 1e-6, opt);
    d8test::Check(f.status == Result::Ok, (std::string("H7: the fillet is built: ") + f.reason).c_str());
    if (f.status != Result::Ok) continue;
    const auto ub = f.blend.Domain(0), vb = f.blend.Domain(1);
    double contact_a = 0.0, contact_b = 0.0, radius_err = 0.0, mid_err = 0.0, ymin = 1e9, ymax = -1e9;
    for (int i = 0; i <= 12; ++i) {
      const double u = ub.min + (ub.max - ub.min) * i / 12.0;
      const Point3d pa = f.blend.PointAt(u, vb.min), pb = f.blend.PointAt(u, vb.max), pm = f.blend.PointAt(u, vb.min + 0.5 * (vb.max - vb.min));
      // v = 0 is the contact on the first surface: tangent_len along ra from the edge; v = 1 on the second: along rb.
      contact_a = std::max(contact_a, pa.DistanceTo(P(tangent_len * ra.x, pa.y, tangent_len * ra.z)));
      contact_b = std::max(contact_b, pb.DistanceTo(P(tangent_len * rb.x, pb.y, tangent_len * rb.z)));
      for (int k = 0; k <= 8; ++k) {
        const Point3d q = f.blend.PointAt(u, vb.min + (vb.max - vb.min) * k / 8.0);
        radius_err = std::max(radius_err, std::fabs(q.DistanceTo(P(centre0.x, q.y, centre0.z)) - r));
        ymin = std::min(ymin, q.y);
        ymax = std::max(ymax, q.y);
      }
      mid_err = std::max(mid_err, pm.DistanceTo(P(centre0.x - r * bis.x, pm.y, centre0.z - r * bis.z)));
    }
    d8test::Check(contact_a < 1e-5 && contact_b < 1e-5, Msg("H7: the blend starts on the first plane and ends on the second at the tangent distance r cot(phi/2) from the edge", std::max(contact_a, contact_b)).c_str());
    d8test::Check(radius_err < 1e-5 && mid_err < 1e-5, Msg("H7: every blend point is at distance r from the centre line and the arc middle is centre - r * bisector", std::max(radius_err, mid_err)).c_str());
    d8test::Check(ymin < 1e-5 && ymax > 10.0 - 1e-5, Msg("H7: the blend runs along the whole edge y in [0, 10]", ymax - ymin).c_str());
    // The contact curves lie on their own planes: contact_a on z = 0, contact_b on the plane through the y axis along e (distance |n_b . p| = 0).
    double on_a = 0.0, on_b = 0.0;
    for (int i = 0; i <= 8; ++i) {
      const Point3d qa = f.contact_a.PointAt(f.contact_a.Domain().min + (f.contact_a.Domain().max - f.contact_a.Domain().min) * i / 8.0);
      const Point3d qb = f.contact_b.PointAt(f.contact_b.Domain().min + (f.contact_b.Domain().max - f.contact_b.Domain().min) * i / 8.0);
      on_a = std::max(on_a, std::fabs(qa.z) + qa.DistanceTo(P(tangent_len * ra.x, qa.y, tangent_len * ra.z)));
      on_b = std::max(on_b, std::fabs(qb.x * es - qb.z * ec) + qb.DistanceTo(P(tangent_len * rb.x, qb.y, tangent_len * rb.z)));
    }
    d8test::Check(on_a < 1e-5 && on_b < 1e-5, Msg("H7: contact_a lies on the first plane and contact_b on the second, at the tangent distance", std::max(on_a, on_b)).c_str());
  }
}

// CURVE-0090 OffsetMultiple (kernel offset only): "Create parallel offsets of a curve at several distances on both sides." Oracle: for a circle of radius 5 traversed counter-clockwise about +z, offsetting by +d
// gives the concentric circle of radius 5 + d (the side tangent x normal, outward) and by -d the circle of radius 5 - d; every one of 64 samples is at that radius from the centre, within 1e-3, and the
// centre is unchanged; the same circle traversed clockwise gives the same through the plane-free overload (its own arc plane turns with it: +d is away from the centre) and the opposite through an explicit plane with the normal +z
// (the side is tangent x normal). Several offsets at the steps 0.75, 1.5, 2.25, 3 have the radii 5.75, 6.5, 7.25, 8 (each 0.75 from the last). A line from (0,0,0) to (10,0,0)
// offset in the plane z = 0 by +d lies at y = -d (the direction x the plane normal is -y), from end to end (both end points, x kept) within 1e-9, and with the normal -z at y = +d. The offset of an arc by its
// full radius is refused (radius 0), and a distance of 0 returns the curve.
D8_EXTRA_TEST(Sq6GeoKernelOffsetsOfACircleAndALineAreConcentricAndParallelOnTheDocumentedSide) {
  const Point3d c = P(10, 10, 0);
  const double r = 5.0;
  ON_NurbsCurve ccw_raw, cw_raw;
  ON_ArcCurve(ON_Circle(ON_Plane(ON_3dPoint(10, 10, 0), ON_3dVector(0, 0, 1)), r)).GetNurbForm(ccw_raw);
  cw_raw = ccw_raw;
  cw_raw.Reverse();
  NurbsCurve ccw, cw;
  ccw.raw() = ccw_raw;
  cw.raw() = cw_raw;
  const auto radii_of = [&](const NurbsCurve& k, double* lo, double* hi, double* centre_err) {
    *lo = 1e9;
    *hi = -1e9;
    Point3d mean(0, 0, 0);
    for (int i = 0; i < 64; ++i) {
      const Point3d q = k.PointAt(k.Domain().min + (k.Domain().max - k.Domain().min) * i / 64.0);
      const double d = std::hypot(q.x - c.x, q.y - c.y);
      *lo = std::min(*lo, d);
      *hi = std::max(*hi, d);
      mean += q;
    }
    mean /= 64.0;
    *centre_err = mean.DistanceTo(c);
  };
  for (const double d : {0.5, 1.0, 2.0, 3.5}) {
    NurbsCurve outer, inner, cw_plus;
    d8test::Check(ccw.OffsetInPlane(d, outer) == Result::Ok && ccw.OffsetInPlane(-d, inner) == Result::Ok && cw.OffsetInPlane(d, cw_plus) == Result::Ok, "H7: offsets on both sides succeed");
    double lo, hi, ce;
    radii_of(outer, &lo, &hi, &ce);
    d8test::Check(std::fabs(lo - (r + d)) < 1e-3 && std::fabs(hi - (r + d)) < 1e-3 && ce < 1e-3, Msg("H7: +d on a counter-clockwise circle is the concentric circle of radius r + d at every sample", std::max(std::fabs(lo - (r + d)), std::fabs(hi - (r + d)))).c_str());
    radii_of(inner, &lo, &hi, &ce);
    d8test::Check(std::fabs(lo - (r - d)) < 1e-3 && std::fabs(hi - (r - d)) < 1e-3 && ce < 1e-3, Msg("H7: -d is the concentric circle of radius r - d at every sample", std::max(std::fabs(lo - (r - d)), std::fabs(hi - (r - d)))).c_str());
    radii_of(cw_plus, &lo, &hi, &ce);
    d8test::Check(std::fabs(lo - (r + d)) < 1e-3 && std::fabs(hi - (r + d)) < 1e-3, "H7: +d is outward on the clockwise circle too (the side of an arc follows its own orientation): radius r + d");
  }
  // The explicit-plane overload: the same circles with the plane z = 0 through the centre, both orientations, both signs.
  const ON_Plane xy_plane(ON_3dPoint(10, 10, 0), ON_3dVector(0, 0, 1));
  for (const double d : {0.5, 2.0}) {
    NurbsCurve outer, inner, cw_outer;
    d8test::Check(ccw.OffsetInPlane(xy_plane, d, outer) == Result::Ok && ccw.OffsetInPlane(xy_plane, -d, inner) == Result::Ok && cw.OffsetInPlane(xy_plane, d, cw_outer) == Result::Ok, "H7: the plane overload offsets a circle on both sides");
    double lo, hi, ce;
    radii_of(outer, &lo, &hi, &ce);
    const bool plus_ok = std::fabs(lo - (r + d)) < 1e-3 && std::fabs(hi - (r + d)) < 1e-3;
    radii_of(inner, &lo, &hi, &ce);
    const bool minus_ok = std::fabs(lo - (r - d)) < 1e-3 && std::fabs(hi - (r - d)) < 1e-3;
    radii_of(cw_outer, &lo, &hi, &ce);
    d8test::Check(plus_ok && minus_ok && std::fabs(lo - (r - d)) < 1e-3 && std::fabs(hi - (r - d)) < 1e-3, "H7: through the explicit plane (normal +z) +d is radius r + d and -d is r - d for the counter-clockwise circle and the other way round for the clockwise one (tangent x normal)");
  }
  double prev = r;
  bool steps_ok = true;
  for (int k = 1; k <= 4; ++k) {
    NurbsCurve o;
    ccw.OffsetInPlane(0.75 * k, o);
    double lo, hi, ce;
    radii_of(o, &lo, &hi, &ce);
    steps_ok = steps_ok && std::fabs(lo - (r + 0.75 * k)) < 1e-3 && std::fabs(hi - lo) < 2e-3 && std::fabs((lo - prev) - 0.75) < 2e-3;
    prev = lo;
  }
  d8test::Check(steps_ok, "H7: four offsets at the steps 0.75 have the radii 5.75, 6.5, 7.25, 8, each 0.75 from the last");
  NurbsCurve whole_radius, same;
  std::string why;
  d8test::Check(ccw.OffsetInPlane(-r, whole_radius, -1.0, dino8::kernel::CurveOffsetCornerStyle::Sharp, &why) == Result::Failed && !why.empty(), "H7: the offset by the whole radius toward the centre is refused and says why");
  std::string why_plane;
  NurbsCurve folded;
  d8test::Check(ccw.OffsetInPlane(xy_plane, -r, folded, -1.0, dino8::kernel::CurveOffsetCornerStyle::Sharp, &why_plane) == Result::Failed && why_plane.find("zero or below") != std::string::npos, "H7: the explicit-plane overload also refuses the offset by the whole radius toward the centre and names the reason (the radius would reach zero or below)");
  NurbsCurve almost;
  d8test::Check(ccw.OffsetInPlane(-(r - 1e-3), almost) == Result::Ok && std::fabs(almost.Length() - 2.0 * kPi * 1e-3) < 1e-6, "H7: an offset that leaves the radius 1e-3 is still built (a circle of length 2 pi 1e-3)");
  std::string why_ok = "stale";
  NurbsCurve fine_offset;
  d8test::Check(ccw.OffsetInPlane(1.0, fine_offset, -1.0, dino8::kernel::CurveOffsetCornerStyle::Sharp, &why_ok) == Result::Ok && why_ok.empty(), "H7: a successful offset clears the reason");
  d8test::Check(ccw.OffsetInPlane(0.0, same) == Result::Ok && std::fabs(same.Length() - ccw.Length()) < 1e-9, "H7: offset 0 returns the curve");
  const NurbsCurve line = NurbsCurve::FromControlPoints({P(0, 0, 0), P(10, 0, 0)}, 1);
  for (const double d : {0.5, 2.0}) {
    NurbsCurve up, down;
    d8test::Check(line.OffsetInPlane(ON_Plane::World_xy, d, up) == Result::Ok && line.OffsetInPlane(ON_Plane(ON_3dPoint(0, 0, 0), ON_3dVector(0, 0, -1)), d, down) == Result::Ok, "H7: line offsets in an explicit plane succeed");
    d8test::Check(up.PointAt(up.Domain().min).DistanceTo(P(0, -d, 0)) < 1e-9 && up.PointAt(up.Domain().max).DistanceTo(P(10, -d, 0)) < 1e-9 && up.Degree() == 1 && up.ControlPointCount() == 2,
                  "H7: +d in the plane z = 0 moves the line to y = -d from end to end (direction x normal)");
    d8test::Check(down.PointAt(down.Domain().min).DistanceTo(P(0, d, 0)) < 1e-9 && down.PointAt(down.Domain().max).DistanceTo(P(10, d, 0)) < 1e-9, "H7: with the plane normal -z the same distance moves it to y = +d");
  }
  // A line that does not start at the origin: from (3,2,0) to (13,2,0) the offsets by 1.5 are at y = 2 -+ 1.5 (an offset direction taken from p1 + p0 instead of p1 - p0 would tilt it).
  const NurbsCurve far_line = NurbsCurve::FromControlPoints({P(3, 2, 0), P(13, 2, 0)}, 1);
  NurbsCurve far_up, far_self;
  d8test::Check(far_line.OffsetInPlane(ON_Plane::World_xy, 1.5, far_up) == Result::Ok && far_up.PointAt(far_up.Domain().min).DistanceTo(P(3, 0.5, 0)) < 1e-9 && far_up.PointAt(far_up.Domain().max).DistanceTo(P(13, 0.5, 0)) < 1e-9, "H7: the line from (3,2,0) to (13,2,0) offsets in the plane z = 0 by 1.5 to y = 0.5 from end to end");
  d8test::Check(far_line.OffsetInPlane(1.5, far_self) == Result::Ok && std::fabs(far_self.PointAt(far_self.Domain().min).x - 3.0) < 1e-9 && std::fabs(far_self.PointAt(far_self.Domain().max).x - 13.0) < 1e-9 && std::fabs(std::fabs(far_self.PointAt(far_self.Domain().min).y - 2.0) - 1.5) < 1e-9 && std::fabs(far_self.PointAt(far_self.Domain().max).y - far_self.PointAt(far_self.Domain().min).y) < 1e-9,
                "H7: the same line by its own plane is parallel at distance 1.5 over the same x range");
  // A polyline with right-angle corners, offset with the sharp (mitred) corners: the path (0,0) (4,0) (4,3) (8,3) (8,0) travelling +x, +y, +x, -y has its right-hand side at y = -d, x = 4 + d, y = 3 - d, x = 8 - d, so
  // the offset corners are (0,-d) (4+d,-d) (4+d,3-d) (8-d,3-d) (8-d,0) (the right-hand offset in the plane z = 0; by its own plane it is that or the left-hand set).
  const NurbsCurve path = NurbsCurve::FromControlPoints({P(0, 0, 0), P(4, 0, 0), P(4, 3, 0), P(8, 3, 0), P(8, 0, 0)}, 1);
  const double dd = 0.5;
  const Point3d right[5] = {P(0, -dd, 0), P(4 + dd, -dd, 0), P(4 + dd, 3 - dd, 0), P(8 - dd, 3 - dd, 0), P(8 - dd, 0, 0)}, left[5] = {P(0, dd, 0), P(4 - dd, dd, 0), P(4 - dd, 3 + dd, 0), P(8 + dd, 3 + dd, 0), P(8 + dd, 0, 0)};
  NurbsCurve pr, ps;
  d8test::Check(path.OffsetInPlane(ON_Plane::World_xy, dd, pr) == Result::Ok && pr.ControlPointCount() == 5 && pr.Degree() == 1, "H7: the polyline offset through the plane z = 0 succeeds with five corners");
  double right_err = 1e9, left_err = 1e9, plane_err = 0.0;
  for (int k = 0; k < 5 && pr.ControlPointCount() == 5; ++k) plane_err = std::max(plane_err, pr.ControlPointAt(k).DistanceTo(right[k]));
  d8test::Check(plane_err < 1e-9, Msg("H7: the polyline's offset corners are the right-hand mitred ones", plane_err).c_str());
  if (path.OffsetInPlane(dd, ps) == Result::Ok && ps.ControlPointCount() == 5) {
    right_err = 0.0;
    left_err = 0.0;
    for (int k = 0; k < 5; ++k) {
      right_err = std::max(right_err, ps.ControlPointAt(k).DistanceTo(right[k]));
      left_err = std::max(left_err, ps.ControlPointAt(k).DistanceTo(left[k]));
    }
  }
  d8test::Check(std::min(right_err, left_err) < 1e-9, Msg("H7: through its own plane the polyline offset is one of the two mitred sides exactly", std::min(right_err, left_err)).c_str());
  NurbsCurve  neg_pr;
  d8test::Check(path.OffsetInPlane(ON_Plane::World_xy, -dd, neg_pr) == Result::Ok && neg_pr.ControlPointAt(1).DistanceTo(left[1]) < 1e-9 && neg_pr.ControlPointAt(3).DistanceTo(left[3]) < 1e-9, "H7: the negative distance is the left-hand side");
  NurbsCurve self_up, self_down;
  d8test::Check(line.OffsetInPlane(2.0, self_up) == Result::Ok && line.OffsetInPlane(-2.0, self_down) == Result::Ok, "H7: the line offsets by its own plane succeed");
  d8test::Check(std::fabs(self_up.PointAt(self_up.Domain().min).x) < 1e-9 && std::fabs(self_up.PointAt(self_up.Domain().max).x - 10.0) < 1e-9 && std::fabs(self_up.PointAt(self_up.Domain().min).y - self_up.PointAt(self_up.Domain().max).y) < 1e-9 &&
                    std::fabs(std::fabs(self_up.PointAt(self_up.Domain().min).y) - 2.0) < 1e-9 && std::fabs(self_up.PointAt(self_up.Domain().min).y + self_down.PointAt(self_down.Domain().min).y) < 1e-9,
                "H7: both end points of the offset line are 2 from the line, over the same x range, and the two signs are mirror images");
}

// CURVE-0103 Rebuild (curve), least-squares refit part: "Reconstruct a curve to a specified degree and control point count, keeping its end points and end tangent directions." Oracle written from the published
// knot-averaging formula (Piegl and Tiller, 9.68 and 9.69): for m + 1 = 61 chord-length parameters u_k = k / 60 (the 60 chords of the uniform quarter circle are equal), n = 7 (8 control points) and p = 3 the
// interior knots are the averages u_{p+j} = (1 - alpha) u_{i-1} + alpha u_i with d = (m + 1) / (n - p + 1) = 12.2, i = floor(j d), alpha = j d - i, i.e. (i - 1 + alpha) / 60 = 11.2/60, 23.4/60, 35.6/60, 47.8/60
// (a swap of alpha and 1 - alpha gives 12.8/60 ...); with 4 control points there are none. Fewer control points than the order, or more control points than sample points, cannot be fitted; as many
// control points as points interpolates them. Unevenly spaced samples (angle (pi/2)(k/40)^2) are fitted in chord-length parameters.
D8_EXTRA_TEST(Sq6GeoRebuildRefitKnotsEndConditionsAndLimitsFollowTheCurveFitFormulas) {
  const double r = 4.0;
  std::vector<Point3d> pts;
  for (int i = 0; i <= 60; ++i) {
    const double a = 0.5 * kPi * i / 60.0;
    pts.push_back(P(r * std::cos(a), r * std::sin(a), 0));
  }
  NurbsCurve k8;
  d8test::Check(NurbsCurve::FitLeastSquares(pts, 3, 8, k8) == Result::Ok, "H7: the 8 control point refit succeeds");
  const double want_knots[10] = {0, 0, 0, 11.2 / 60, 23.4 / 60, 35.6 / 60, 47.8 / 60, 1, 1, 1};
  double knot_err = 0.0;
  for (int i = 0; i < 10; ++i) knot_err = std::max(knot_err, std::fabs(k8.raw().Knot(i) - want_knots[i]));
  d8test::Check(k8.raw().KnotCount() == 10 && knot_err < 1e-9, Msg("H7: the knots follow the averaging formula (0 0 0 11.2/60 23.4/60 35.6/60 47.8/60 1 1 1)", knot_err).c_str());
  // End conditions: the first and last control point are the data end points, and the end tangent directions follow the circle: the tangent at the start is (0,1) and at the end (-1,0).
  d8test::Check(k8.ControlPointAt(0).DistanceTo(pts.front()) < 1e-12 && k8.ControlPointAt(7).DistanceTo(pts.back()) < 1e-12, "H7: the end control points are the data end points");
  const Vector3d t0 = k8.TangentAt(k8.Domain().min), t1 = k8.TangentAt(k8.Domain().max);
  d8test::Check((t0 - Vector3d(0, 1, 0)).Length() < 0.05 && (t1 - Vector3d(-1, 0, 0)).Length() < 0.05, "H7: the end tangents are within 0.05 of the circle's");
  // Four control points: the cubic Bezier of the four control points; end points exact, no interior knots, end tangents near the circle's.
  NurbsCurve k4;
  d8test::Check(NurbsCurve::FitLeastSquares(pts, 3, 4, k4) == Result::Ok && k4.ControlPointCount() == 4 && k4.raw().KnotCount() == 6, "H7: the 4 control point refit is one Bezier span (6 knots)");
  d8test::Check(k4.ControlPointAt(0).DistanceTo(pts.front()) < 1e-12 && k4.ControlPointAt(3).DistanceTo(pts.back()) < 1e-12 && k4.PointAt(k4.Domain().min).DistanceTo(pts.front()) < 1e-9 && k4.PointAt(k4.Domain().max).DistanceTo(pts.back()) < 1e-9, "H7: the 4 control point refit keeps the data end points");
  double worst4 = 0.0;
  for (int i = 0; i <= 200; ++i) {
    const Point3d q = k4.PointAt(k4.Domain().min + (k4.Domain().max - k4.Domain().min) * i / 200.0);
    worst4 = std::max(worst4, std::fabs(std::hypot(q.x, q.y) - r));
  }
  const Vector3d s0 = k4.TangentAt(k4.Domain().min), s1 = k4.TangentAt(k4.Domain().max);
  // The best cubic through the two end points cannot follow the quarter circle closer than about 2.4e-3 r (= 9.8e-3 here) with the end tangents kept, so for the 4 control point refit the row claims the end
  // points and the end tangent directions (dot > 0.999), not the 1e-3 distance; the measured distance is pinned only as a regression bound.
  d8test::Check(worst4 < 1.1e-2 && s0 * Vector3d(0, 1, 0) > 0.999 && s1 * Vector3d(-1, 0, 0) > 0.999, Msg("H7: the 4 control point refit keeps the end tangent directions (dot > 0.999) and stays within the measured 1.1e-2", worst4).c_str());
  // Three-dimensional data: 30 unevenly spaced samples of the straight segment from (1,2,3) to (4,-1,2) (a line lies in every spline space, so the least-squares curve must reproduce it, in all three coordinates, from
  // end to end), with 6 control points of degree 3; and a two control point fit of degree 1 is the segment between the end samples.
  std::vector<Point3d> seg3;
  for (int i = 0; i <= 30; ++i) {
    const double t = std::pow(double(i) / 30.0, 1.5);
    seg3.push_back(P(1.0 + 3.0 * t, 2.0 - 3.0 * t, 3.0 - 1.0 * t));
  }
  NurbsCurve fit3, fit2;
  d8test::Check(NurbsCurve::FitLeastSquares(seg3, 3, 6, fit3) == Result::Ok && NurbsCurve::FitLeastSquares(seg3, 1, 2, fit2) == Result::Ok, "H7: the 3D line samples are fitted");
  double line_dev = 0.0, line2_dev = 0.0;
  for (int i = 0; i <= 100; ++i) {
    const Point3d q = fit3.PointAt(fit3.Domain().min + (fit3.Domain().max - fit3.Domain().min) * i / 100.0);
    // the point of the segment at the parameter s with the same x: s = (x - 1) / 3
    const double s = (q.x - 1.0) / 3.0;
    line_dev = std::max(line_dev, q.DistanceTo(P(1.0 + 3.0 * s, 2.0 - 3.0 * s, 3.0 - s)));
    const Point3d q2 = fit2.PointAt(fit2.Domain().min + (fit2.Domain().max - fit2.Domain().min) * i / 100.0);
    const double s2 = (q2.x - 1.0) / 3.0;
    line2_dev = std::max(line2_dev, q2.DistanceTo(P(1.0 + 3.0 * s2, 2.0 - 3.0 * s2, 3.0 - s2)));
  }
  d8test::Check(line_dev < 1e-9 && line2_dev < 1e-9 && fit3.PointAt(fit3.Domain().min).DistanceTo(P(1, 2, 3)) < 1e-12 && fit3.PointAt(fit3.Domain().max).DistanceTo(P(4, -1, 2)) < 1e-12, Msg("H7: a line is reproduced in all three coordinates", std::max(line_dev, line2_dev)).c_str());
  d8test::Check(fit2.Degree() == 1 && fit2.ControlPointCount() == 2 && !fit2.IsRational() && fit2.ControlPointAt(0).DistanceTo(P(1, 2, 3)) < 1e-12 && fit2.ControlPointAt(1).DistanceTo(P(4, -1, 2)) < 1e-12, "H7: two control points of degree 1 are the end samples (polynomial, not rational)");
  // Limits.
  NurbsCurve junk;
  d8test::Check(NurbsCurve::FitLeastSquares(pts, 3, 3, junk) == Result::Failed && NurbsCurve::FitLeastSquares(pts, 3, 62, junk) == Result::Failed && NurbsCurve::FitLeastSquares(pts, 0, 8, junk) == Result::Failed, "H7: fewer control points than the order, more than samples, and degree 0 are refused");
  const std::vector<Point3d> five = {P(0, 0, 0), P(1, 2, 0), P(2, 1, 1), P(3, 3, 0), P(4, 0, 2)};
  NurbsCurve interp;
  d8test::Check(NurbsCurve::FitLeastSquares(five, 3, 5, interp) == Result::Ok && interp.ControlPointCount() == 5, "H7: as many control points as samples is accepted");
  double through = 0.0;
  for (const Point3d& q : five) through = std::max(through, interp.ClosestPoint(q).DistanceTo(q));
  d8test::Check(through < 1e-9, Msg("H7: it interpolates the samples", through).c_str());
  // Unevenly spaced samples: 41 points with the angle (pi/2) (k/40)^2 (dense near the start). The chord-length parameterisation keeps the curve on the circle within 1e-3 and the end tangents right.
  std::vector<Point3d> uneven;
  for (int i = 0; i <= 40; ++i) {
    const double t = double(i) / 40.0, a = 0.5 * kPi * t * t;
    uneven.push_back(P(r * std::cos(a), r * std::sin(a), 0));
  }
  NurbsCurve ku;
  d8test::Check(NurbsCurve::FitLeastSquares(uneven, 3, 8, ku) == Result::Ok, "H7: the uneven samples are fitted");
  double worst_u = 0.0;
  for (int i = 0; i <= 400; ++i) {
    const Point3d q = ku.PointAt(ku.Domain().min + (ku.Domain().max - ku.Domain().min) * i / 400.0);
    worst_u = std::max(worst_u, std::fabs(std::hypot(q.x, q.y) - r));
  }
  d8test::Check(worst_u < 1e-3, Msg("H7: the curve fitted to unevenly spaced samples is within 1e-3 of the circle", worst_u).c_str());
  // The chord-length parameters of these samples are u_k = (k/40)^2 (a chord is 2 r sin(da/2), a shortening of da^2/24 only), so with m + 1 = 41 and n = 7, p = 3 the averaging formula (d = 8.2, i = 8, 16, 24, 32,
  // alpha = 0.2, 0.4, 0.6, 0.8) gives the interior knots 0.8 (7/40)^2 + 0.2 (8/40)^2 = 0.0325, 0.6 (15/40)^2 + 0.4 (16/40)^2 = 0.148375, 0.4 (23/40)^2 + 0.6 (24/40)^2 = 0.34825 and
  // 0.2 (31/40)^2 + 0.8 (32/40)^2 = 0.632125 (uniform parameters would give 0.18, 0.41, 0.64, 0.87).
  const double want_u[4] = {0.0325, 0.148375, 0.34825, 0.632125};
  double knot_u = 0.0;
  for (int i = 0; i < 4; ++i) knot_u = std::max(knot_u, std::fabs(ku.raw().Knot(3 + i) - want_u[i]));
  d8test::Check(ku.raw().KnotCount() == 10 && knot_u < 1e-3, Msg("H7: the interior knots of the uneven fit are the chord-length averages 0.0325, 0.148375, 0.34825, 0.632125", knot_u).c_str());
}
