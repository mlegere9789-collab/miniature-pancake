// SQ22 repair squad r1: extra assertions for D8-RHINO-CURVE-0004 (two-arc blend between end positions and end tangents) and D8-RHINO-SURF-0066 (hole placed by projecting an
// outline onto a planar face).
//
// ArcBlend oracle (derived from the geometry, before the code is read). The S blend between the line that ends at the origin heading +x and the line that starts at (4,2,0) heading +x
// has the end-to-end vector V = (4,2,0), V.t = 8 with t = t0 + t1 = (2,0,0) (V.t = 8), V.V = 20, so d = V.V / (2 V.t) = 1.25, the joint is the midpoint (2,1,0), the joint tangent is
// (0.6, 0.8, 0), each arc has the radius 2.5 and the sweep atan2(0.8, 0.6), so the blend is 5 atan2(0.8, 0.6) = 4.6365 long. Scaling the whole drawing by s scales the joint to
// (2s, s, 0), the radius to 2.5 s and the length to 4.6365 s: a blend does not stop existing because the two end points are closer than one unit.
//
// PlaceHole oracle: projecting a point that already lies in the face plane along ANY direction that is not parallel to the plane leaves it where it is (the point is its own
// projection), so a triangle drawn in the plane z = 0 and projected along (1, 0, 1e-7), a direction 1e-7 off the plane, punches the triangular hole of area 1/2 exactly where it was drawn;
// a direction exactly in the plane (1, 0, 0) has no projection and is refused.
#include <algorithm>
#include <cmath>
#include <vector>

#include "dino8/kernel/brep.h"
#include "dino8/kernel/curve.h"
#include "dino8/kernel/geom_ops.h"
#include "dino8/kernel/surface.h"
#include "test_registry.h"

namespace {
using dino8::kernel::Brep;
using dino8::kernel::NurbsCurve;
using dino8::kernel::NurbsSurface;
using dino8::kernel::Point2d;
using dino8::kernel::Point3d;
using dino8::kernel::Result;
using dino8::kernel::Vector3d;
Point3d Pt(double x, double y, double z) { return Point3d(x, y, z); }
}  // namespace

D8_EXTRA_TEST(Sq22R1ArcBlendExistsAtEveryScaleWithTheScaledClosedFormJointRadiusAndLength) {
  using dino8::kernel::ArcBlend;
  const double arc_len = 2.5 * std::atan2(0.8, 0.6);
  for (double s : {1.0, 0.5, 0.1, 0.01, 1e-3, 3.0}) {
    NurbsCurve blend;
    d8test::Check(ArcBlend(Pt(0, 0, 0), Vector3d(1, 0, 0), Pt(4 * s, 2 * s, 0), Vector3d(1, 0, 0), blend) == Result::Ok, "the S blend exists at every scale, also when the end points are closer than one unit");
    if (blend.ControlPointCount() != 5) continue;
    d8test::Check(blend.PointAt(blend.Domain().min).DistanceTo(Pt(0, 0, 0)) < 1e-12 * (1.0 + s) && blend.PointAt(blend.Domain().max).DistanceTo(Pt(4 * s, 2 * s, 0)) < 1e-12 * (1.0 + s) &&
                      blend.PointAt(1.0).DistanceTo(Pt(2 * s, s, 0)) < 1e-9 * (1.0 + s),
                  "the scaled blend runs from the first end point to the second through the scaled joint (2s, s, 0)");
    const Vector3d t0 = blend.TangentAt(blend.Domain().min), t1 = blend.TangentAt(blend.Domain().max);
    d8test::Check((t0 - Vector3d(1, 0, 0)).Length() < 1e-9 && (t1 - Vector3d(1, 0, 0)).Length() < 1e-9, "the scaled blend keeps both end tangents");
    d8test::Check(std::fabs(blend.LengthToTolerance(1e-9 * (1.0 + s)) - 2.0 * arc_len * s) < 1e-7 * (1.0 + s), "the scaled blend is two arcs of radius 2.5 s and sweep atan2(0.8, 0.6)");
  }
}

D8_EXTRA_TEST(Sq22R1PlaceHoleAcceptsADirectionJustOffTheFacePlaneAndRefusesOneInIt) {
  using dino8::kernel::PlaceHole;
  NurbsSurface plane = NurbsSurface::FromControlGrid({Pt(0, 0, 0), Pt(0, 10, 0), Pt(10, 0, 0), Pt(10, 10, 0)}, 2, 2, 1, 1);
  std::vector<Point2d> octagon;
  const double kPiH = 3.14159265358979323846;
  for (int k = 0; k < 8; ++k) octagon.push_back(Point2d(0.5 + 0.2 * std::cos(k * kPiH / 4.0), 0.5 + 0.2 * std::sin(k * kPiH / 4.0)));
  const double plate_area = 8.0 * std::sqrt(2.0);  // regular octagon of circumradius 2: 2 sqrt(2) R^2
  Brep plate = Brep::TrimmedPlanarFaceWelded(plane, octagon, {});
  d8test::Check(std::fabs(plate.Area() - plate_area) < 1e-6, "fixture: the octagon plate has the area 8 sqrt 2");
  const std::vector<Point3d> tri = {Pt(4.5, 4.5, 0), Pt(5.5, 4.5, 0), Pt(5.5, 5.5, 0)};
  Brep refused = plate;
  d8test::Check(PlaceHole(refused, 0, tri, Vector3d(1, 0, 0)) == Result::Failed && std::fabs(refused.Area() - plate_area) < 1e-6, "a direction lying in the face plane is refused and the plate is unchanged");
  for (double lift : {1e-7, 2e-8, -1e-7}) {
    Brep hole = plate;
    d8test::Check(PlaceHole(hole, 0, tri, Vector3d(1, 0, lift)) == Result::Ok, "a direction 1e-7 off the plane still projects the in-plane outline onto itself");
    d8test::Check(std::fabs(hole.Area() - (plate_area - 0.5)) < 1e-6, "the triangular hole of area 1/2 is punched where the outline was drawn");
  }
}
