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
    // Shape of the result: one degree 2 rational curve in 3-space on the parameter range 0..2 with the joint at 1; the weights of the two arcs are cos(sweep / 2) = sqrt((1 + 0.6) / 2) = sqrt(0.8)
    // (the sweep of each arc has the cosine 0.6) and 1 at the three points on the curve.
    const double w_arc = std::sqrt(0.8);
    d8test::Check(blend.Degree() == 2 && blend.IsRational() && blend.raw().Dimension() == 3 && blend.Domain().min == 0.0 && blend.Domain().max == 2.0, "the blend is a degree 2 rational curve in 3-space over the parameters 0 to 2");
    d8test::Check(std::fabs(blend.WeightAt(0) - 1.0) < 1e-15 && std::fabs(blend.WeightAt(1) - w_arc) < 1e-12 && std::fabs(blend.WeightAt(2) - 1.0) < 1e-15 && std::fabs(blend.WeightAt(3) - w_arc) < 1e-12 && std::fabs(blend.WeightAt(4) - 1.0) < 1e-15,
                  "the weights are 1, sqrt(0.8), 1, sqrt(0.8), 1 (the cosine of half the sweep of each arc)");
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

// Tangent directions that differ by a very small angle theta. Oracle (derived first, long double): the two arcs of the S blend are circular when each control triangle is isosceles, which
// puts both end legs at the length d with a d^2 + 2 (v.t) d - v.v = 0, v = p1 - p0, t = t0 + t1, a = |t0 - t1|^2 = 4 sin^2(theta / 2) (written without the cancellation of 2 - 2 cos theta),
// whose positive root is d = v.v / (v.t + sqrt((v.t)^2 + a v.v)) (the same root without the cancellation of -v.t + sqrt(...)). The legs 0-1 and 3-4 of the control polygon have the length d, and the
// two middle legs are each |q1 - q0| / 2 = d as well. The unit vectors are rounded to doubles before the blend is made, so the reference takes the rounded numbers as its input.
D8_EXTRA_TEST(Sq22R1ArcBlendLegsAreEqualToTheClosedFormForNearlyParallelTangents) {
  using dino8::kernel::ArcBlend;
  for (double scale : {0.05, 1.0, 30.0})
  for (double theta : {3e-2, 1e-3, 1e-4, 1e-5, 3e-6}) {
    const double cx = std::cos(theta), sx = std::sin(theta);
    const Vector3d t0(1, 0, 0), t1(cx, sx, 0);
    const Point3d p0 = Pt(0, 0, 0), p1 = Pt(6 * scale, 1 * scale, 0);
    NurbsCurve blend;
    d8test::Check(ArcBlend(p0, t0, p1, t1, blend) == Result::Ok && blend.ControlPointCount() == 5, "the blend between nearly parallel tangents exists");
    if (blend.ControlPointCount() != 5) continue;
    const long double len1 = std::sqrt(static_cast<long double>(cx) * cx + static_cast<long double>(sx) * sx);
    const long double u1x = cx / len1, u1y = sx / len1;
    const long double a = (1.0L - u1x) * (1.0L - u1x) + u1y * u1y;                // |t0 - t1|^2
    const long double vt = scale * (6.0L * (1.0L + u1x) + 1.0L * u1y), vv = 37.0L * scale * scale;  // v = scale (6, 1, 0), t = t0 + t1
    const long double d = vv / (vt + std::sqrt(vt * vt + a * vv));
    const auto leg = [&](int i, int j) { return static_cast<long double>(blend.ControlPointAt(i).DistanceTo(blend.ControlPointAt(j))); };
    const long double rel0 = std::fabs(leg(0, 1) - d) / d, rel3 = std::fabs(leg(3, 4) - d) / d, rel1 = std::fabs(leg(1, 2) - d) / d, rel2 = std::fabs(leg(2, 3) - d) / d;
    d8test::Check(rel0 < 5e-14L && rel3 < 5e-14L, "the end legs of the blend are the closed-form length d for tangents theta apart");
    d8test::Check(rel1 < 1e-9L && rel2 < 1e-9L, "the middle legs equal d as well: both arcs are circular");
  }
}

// A blend whose end points and tangents are nearly in line makes a joint tangent that is almost the end tangent: the dot product of two unit vectors that are nearly equal can round to a
// hair above 1, and the half-angle weight must still be a number. Three hundred spacings of the same configuration (p1 = (5 s, 1e-9), both tangents +x, the case of the straight S
// stretched a little sideways) must all give a blend that starts and ends where it was asked to and is as long as the chord within 1e-9 (the arcs are tiny deviations from the chord).
D8_EXTRA_TEST(Sq22R1ArcBlendOfNearlyStraightConfigurationsIsAlwaysAValidBlend) {
  using dino8::kernel::ArcBlend;
  int ok = 0, all = 0;
  for (int k = 0; k < 300; ++k) {
    const double s = 1.0 + 0.0137 * k;
    const Point3d p1 = Pt(5.0 * s, 1e-9, 0);
    NurbsCurve blend;
    ++all;
    if (ArcBlend(Pt(0, 0, 0), Vector3d(1, 0, 0), p1, Vector3d(1, 0, 0), blend) != Result::Ok || blend.ControlPointCount() != 5) continue;
    const double chord = std::sqrt(25.0 * s * s + 1e-18);
    if (blend.PointAt(blend.Domain().min).DistanceTo(Pt(0, 0, 0)) < 1e-12 && blend.PointAt(blend.Domain().max).DistanceTo(p1) < 1e-12 * s &&
        std::fabs(blend.LengthToTolerance(1e-10) - chord) < 1e-9 * chord)
      ++ok;
  }
  d8test::Check(ok == all, "every nearly straight S configuration gives a blend that joins the two end points and is as long as the chord");
}

// A blend promised as Ok has to be there: whatever the answer for the degenerate straight configuration (the end point straight ahead of the start along the shared tangent, where the
// two tangent points meet and no joint tangent exists), a result of Ok comes with the five-point curve that runs from the first end point to the second.
D8_EXTRA_TEST(Sq22R1ArcBlendOkAlwaysComesWithTheBlendCurve) {
  using dino8::kernel::ArcBlend;
  const Vector3d x(1, 0, 0);
  for (double len : {5.0, 0.5, 1e-3, 120.0}) {
    NurbsCurve blend;
    const Result r = ArcBlend(Pt(0, 0, 0), x, Pt(len, 0, 0), x, blend);
    const bool good = r != Result::Ok || (blend.ControlPointCount() == 5 && blend.PointAt(blend.Domain().min).DistanceTo(Pt(0, 0, 0)) < 1e-12 && blend.PointAt(blend.Domain().max).DistanceTo(Pt(len, 0, 0)) < 1e-12 * (1.0 + len));
    d8test::Check(good, "a collinear same-direction configuration is either refused or gives the curve between the two end points");
  }
}
