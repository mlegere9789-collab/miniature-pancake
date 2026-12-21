// SQ16 drafting: BLEND between two curves with the Tangent (degree 3, G1) and the Smooth (degree 5, G2) continuity options (NurbsCurve::BlendCurves in curve.h). Every expected
// point and curvature is worked out on paper from the Bezier form of the blend curve and the closed form of a circle; none is read back from the code under test.
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/curve.h"
#include "test_registry.h"

namespace {
using dino8::kernel::NurbsCurve;
using dino8::kernel::Point3d;
using dino8::kernel::Result;
using dino8::kernel::Vector3d;

bool Near(double a, double b, double t = 1e-9) { return std::fabs(a - b) <= t; }
Point3d P(double x, double y, double z) { return Point3d(x, y, z); }
NurbsCurve Seg(Point3d a, Point3d b) { return NurbsCurve::FromControlPoints({a, b}, 1); }

// The derivatives of the curve at its parameter u: position, first and second derivative as numbers.
struct D3 { double p[3], d1[3], d2[3]; };
D3 Derivs(const NurbsCurve& c, double u) {
  double buf[9] = {0};
  c.raw().Evaluate(u, 2, 3, buf);
  D3 r;
  for (int i = 0; i < 3; ++i) { r.p[i] = buf[i]; r.d1[i] = buf[3 + i]; r.d2[i] = buf[6 + i]; }
  return r;
}
// The curvature of the curve at u and the unit tangent: |C' x C''| / |C'|^3 (a formula of plane differential geometry), C' / |C'|.
double Curvature(const NurbsCurve& c, double u) {
  const D3 d = Derivs(c, u);
  const double cx = d.d1[1] * d.d2[2] - d.d1[2] * d.d2[1], cy = d.d1[2] * d.d2[0] - d.d1[0] * d.d2[2], cz = d.d1[0] * d.d2[1] - d.d1[1] * d.d2[0];
  const double s = std::sqrt(d.d1[0] * d.d1[0] + d.d1[1] * d.d1[1] + d.d1[2] * d.d1[2]);
  return std::sqrt(cx * cx + cy * cy + cz * cz) / (s * s * s);
}
void UnitTangent(const NurbsCurve& c, double u, double t[3]) {
  const D3 d = Derivs(c, u);
  const double s = std::sqrt(d.d1[0] * d.d1[0] + d.d1[1] * d.d1[1] + d.d1[2] * d.d1[2]);
  for (int i = 0; i < 3; ++i) t[i] = d.d1[i] / s;
}

// D8-AUTOCAD-MODIFY-0011: "Create a spline across the gap between two lines or open curves, choosing Tangent continuity (degree 3, G1) or Smooth continuity (degree 5, G2), leaving the source lengths
// unchanged."
// Two lines A (0,0,0)-(10,0,0) and B (20,5,0)-(30,5,0), unit parameter domain, the blend from the end of A to the start of B. Tangent: a cubic (degree 3) from (10,0,0) to (20,5,0) whose control polygon is
// (10,0), (10 + 10/3, 0), (20 - 10/3, 5), (20,5) (the end derivatives of the lines, 10 per unit of parameter, divided by 3): at the parameter 1/4 the Bernstein weights (27, 27, 9, 1)/64 give
// x = 10 x 27/64 + 13.3333 x 27/64 + 16.6667 x 9/64 + 20/64 = 12.5, y = 5 x 10/64 = 0.78125; at 1/2 (15, 2.5); the tangent at both ends is (1,0,0); its curvature at the start is
// (2/3) |P1P0 x P1P2| / |P1P0|^3 = (2/3)(3.3333 x 5)/3.3333^3 = 0.3 (not zero). Smooth: a quintic (degree 5) with the control polygon (10,0), (12,0), (14,0), (16,5), (18,5), (20,5) (the second
// derivatives of a line are zero): at 1/4 x = 12.5 and y = 5 (87.890625 + 15 + 1) / 1024 -> 5 x (0.087890625 + 0.0146484375 + 0.0009765625) = 0.517578125; at 1/2 (15, 2.5); the curvature at both ends is
// zero. The sources are not changed: lengths 10 and 10 before and after. Open curves: the circle of radius 3 about the origin (counter-clockwise, parameter = angle) at the angle pi is at (-3,0,0) heading
// (0,-1,0) with curvature 1/3, and the line C (-8,-10,0)-(-8,-20,0); the Smooth blend from the circle there to the start of C starts at (-3,0,0) with the tangent (0,-1,0) and the curvature 1/3 (turning toward +X)
// and ends at (-8,-10,0) with the tangent (0,-1,0) and the curvature 0; the Tangent blend has the same positions and tangents. Ends that coincide give no blend (Failed, output untouched). A continuity
// that is not an option of the command is not tested here.
D8_EXTRA_TEST(Sq16BlendTangentAndSmoothContinuity) {
  const NurbsCurve a = Seg(P(0, 0, 0), P(10, 0, 0)), b = Seg(P(20, 5, 0), P(30, 5, 0));
  d8test::Check(Near(a.Domain().max - a.Domain().min, 1) && Near(b.Domain().max - b.Domain().min, 1), "the lines have the unit parameter domain the hand calculation assumes");
  const double la = a.Length(), lb = b.Length();
  NurbsCurve g1, g2;
  d8test::Check(NurbsCurve::BlendCurves(a, a.Domain().max, false, b, b.Domain().min, false, 1, g1) == Result::Ok, "the Tangent blend is made");
  d8test::Check(NurbsCurve::BlendCurves(a, a.Domain().max, false, b, b.Domain().min, false, 2, g2) == Result::Ok, "the Smooth blend is made");
  d8test::Check(g1.Degree() == 3 && g2.Degree() == 5, "Tangent is degree 3, Smooth degree 5");
  auto at = [&](const NurbsCurve& c, double u) { return c.PointAt(c.Domain().min + u * (c.Domain().max - c.Domain().min)); };
  const double lo1 = g1.Domain().min, hi1 = g1.Domain().max, lo2 = g2.Domain().min, hi2 = g2.Domain().max;
  d8test::Check(at(g1, 0).DistanceTo(Point3d(10, 0, 0)) < 1e-9 && at(g1, 1).DistanceTo(Point3d(20, 5, 0)) < 1e-9 && at(g2, 0).DistanceTo(Point3d(10, 0, 0)) < 1e-9 && at(g2, 1).DistanceTo(Point3d(20, 5, 0)) < 1e-9,
                "both blends run from the end of A to the start of B");
  d8test::Check(at(g1, 0.25).DistanceTo(Point3d(12.5, 0.78125, 0)) < 1e-9 && at(g1, 0.5).DistanceTo(Point3d(15, 2.5, 0)) < 1e-9, "Tangent: (12.5, 0.78125) at a quarter, (15, 2.5) in the middle");
  d8test::Check(at(g2, 0.25).DistanceTo(Point3d(12.5, 0.517578125, 0)) < 1e-9 && at(g2, 0.5).DistanceTo(Point3d(15, 2.5, 0)) < 1e-9, "Smooth: (12.5, 0.517578125) at a quarter, (15, 2.5) in the middle");
  double t0[3], t1[3], s0[3], s1[3];
  UnitTangent(g1, lo1, t0);
  UnitTangent(g1, hi1, t1);
  UnitTangent(g2, lo2, s0);
  UnitTangent(g2, hi2, s1);
  d8test::Check(Near(t0[0], 1) && Near(t0[1], 0) && Near(t1[0], 1) && Near(t1[1], 0) && Near(s0[0], 1) && Near(s0[1], 0) && Near(s1[0], 1) && Near(s1[1], 0), "the tangents at both ends are those of the lines, (1,0,0)");
  d8test::Check(Near(Curvature(g1, lo1), 0.3, 1e-9) && Near(Curvature(g1, hi1), 0.3, 1e-9), "Tangent: the curvature at the ends is 0.3, not zero");
  d8test::Check(Curvature(g2, lo2) < 1e-9 && Curvature(g2, hi2) < 1e-9, "Smooth: the curvature at both ends is zero, as on the lines");
  d8test::Check(Near(a.Length(), la) && Near(b.Length(), lb) && Near(la, 10, 1e-9) && Near(lb, 10, 1e-9), "the source lengths are unchanged: 10 and 10");
  // Which end of each line is meant: the blend from the START of A, leaving backwards (reverse), to the start of B2 (-20,5)-(-30,5) (not reversed) or to the END of B3 (-30,5)-(-20,5) (reversed) arrives and
  // leaves along -X. By hand (Tangent): control polygon (0,0), (-10/3,0), (-20 + 10/3,5), (-20,5): at 1/2 (-10, 2.5), at 1/4 x = (0 - 10/3 x 27 - 50/3 x 9 - 20)/64 = -4.0625 and y = 5 x 10/64 = 0.78125; the start tangent is
  // (-1,0,0). Smooth: control polygon (0,0), (-2,0), (-4,0), (-16,5), (-18,5), (-20,5): at 1/2 (-10,2.5).
  {
    const NurbsCurve b2 = Seg(P(-20, 5, 0), P(-30, 5, 0)), b3 = Seg(P(-30, 5, 0), P(-20, 5, 0));
    NurbsCurve r1, r2, r3;
    d8test::Check(NurbsCurve::BlendCurves(a, a.Domain().min, true, b2, b2.Domain().min, false, 1, r1) == Result::Ok && NurbsCurve::BlendCurves(a, a.Domain().min, true, b3, b3.Domain().max, true, 1, r2) == Result::Ok &&
                      NurbsCurve::BlendCurves(a, a.Domain().min, true, b2, b2.Domain().min, false, 2, r3) == Result::Ok,
                  "blends from the start of A, reversed, to the start of B2 and to the end of B3 (reversed)");
    d8test::Check(at(r1, 0.5).DistanceTo(Point3d(-10, 2.5, 0)) < 1e-9 && at(r1, 0.25).DistanceTo(Point3d(-4.0625, 0.78125, 0)) < 1e-9 && at(r2, 0.5).DistanceTo(Point3d(-10, 2.5, 0)) < 1e-9 &&
                      at(r2, 0.25).DistanceTo(Point3d(-4.0625, 0.78125, 0)) < 1e-9 && at(r3, 0.5).DistanceTo(Point3d(-10, 2.5, 0)) < 1e-9,
                  "the reversed ends give the curve that leaves and arrives along -X");
    double q0[3], q1[3];
    UnitTangent(r1, r1.Domain().min, q0);
    UnitTangent(r2, r2.Domain().max, q1);
    d8test::Check(Near(q0[0], -1) && Near(q0[1], 0) && Near(q1[0], -1) && Near(q1[1], 0), "the tangents at the reversed ends are (-1,0,0)");
    NurbsCurve w1;
    d8test::Check(NurbsCurve::BlendCurves(a, a.Domain().min, false, b2, b2.Domain().min, false, 1, w1) == Result::Ok && at(w1, 0.5).DistanceTo(Point3d(-10, 2.5, 0)) > 1.0, "without the reversal the blend leaves the other way and is a different curve");
  }
  // A curve that bends: the circle of radius 3 and a line below.
  const ON_Circle circle(ON_Plane(ON_3dPoint(0, 0, 0), ON_3dVector(0, 0, 1)), 3.0);
  ON_NurbsCurve nc;
  circle.GetNurbForm(nc);
  NurbsCurve ring;
  ring.raw() = nc;
  const NurbsCurve c = Seg(P(-8, -10, 0), P(-8, -20, 0));
  const double pi = 3.14159265358979323846;
  NurbsCurve h1, h2;
  d8test::Check(NurbsCurve::BlendCurves(ring, pi, false, c, c.Domain().min, false, 1, h1) == Result::Ok && NurbsCurve::BlendCurves(ring, pi, false, c, c.Domain().min, false, 2, h2) == Result::Ok, "blends from the circle to the line");
  d8test::Check(h1.Degree() == 3 && h2.Degree() == 5, "degrees 3 and 5 again");
  double u0[3], u1[3], w0[3], w1[3];
  UnitTangent(h2, h2.Domain().min, u0);
  UnitTangent(h2, h2.Domain().max, u1);
  UnitTangent(h1, h1.Domain().min, w0);
  UnitTangent(h1, h1.Domain().max, w1);
  d8test::Check(h2.PointAt(h2.Domain().min).DistanceTo(Point3d(-3, 0, 0)) < 1e-9 && h2.PointAt(h2.Domain().max).DistanceTo(Point3d(-8, -10, 0)) < 1e-9 && h1.PointAt(h1.Domain().min).DistanceTo(Point3d(-3, 0, 0)) < 1e-9 &&
                    h1.PointAt(h1.Domain().max).DistanceTo(Point3d(-8, -10, 0)) < 1e-9,
                "the blends start on the circle at (-3,0,0) and end at the start of the line");
  d8test::Check(Near(u0[0], 0) && Near(u0[1], -1) && Near(u1[0], 0) && Near(u1[1], -1) && Near(w0[0], 0) && Near(w0[1], -1) && Near(w1[0], 0) && Near(w1[1], -1), "the tangent is (0,-1,0) at both ends of both blends");
  d8test::Check(Near(Curvature(h2, h2.Domain().min), 1.0 / 3.0, 1e-9) && Curvature(h2, h2.Domain().max) < 1e-9, "Smooth: curvature 1/3 at the circle, 0 at the line");
  // The curvature vector at the start points toward the centre (+X from (-3,0,0)): the second derivative has a positive X part and no Y part of consequence along the tangent.
  const D3 cd = Derivs(h2, h2.Domain().min);
  const double sp = std::sqrt(cd.d1[0] * cd.d1[0] + cd.d1[1] * cd.d1[1]);
  d8test::Check((cd.d2[0] * 1.0) / (sp * sp) > 0.3, "Smooth: the curvature vector at the circle points toward its centre (+X)");
  d8test::Check(Curvature(h1, h1.Domain().min) > 0 && !Near(Curvature(h1, h1.Domain().min), 1.0 / 3.0, 1e-3), "Tangent: no promise on the curvature, it differs from the circle's 1/3");
  // The other way round: from the line (-8,10,0)-(-8,5,0) (leaving down from its end) to the circle at the angle pi (arriving at (-3,0,0) heading (0,-1,0) with curvature 1/3). The Smooth blend runs from (-8,5,0)
  // to (-3,0,0), has curvature 0 at its start and 1/3 at its end, and the tangent (0,-1,0) at both ends.
  {
    const NurbsCurve d = Seg(P(-8, 10, 0), P(-8, 5, 0));
    NurbsCurve k2;
    d8test::Check(NurbsCurve::BlendCurves(d, d.Domain().max, false, ring, pi, false, 2, k2) == Result::Ok && k2.Degree() == 5, "a Smooth blend from a line to the circle");
    double e0[3], e1[3];
    UnitTangent(k2, k2.Domain().min, e0);
    UnitTangent(k2, k2.Domain().max, e1);
    d8test::Check(k2.PointAt(k2.Domain().min).DistanceTo(Point3d(-8, 5, 0)) < 1e-9 && k2.PointAt(k2.Domain().max).DistanceTo(Point3d(-3, 0, 0)) < 1e-9 && Near(e0[0], 0) && Near(e0[1], -1) && Near(e1[0], 0) && Near(e1[1], -1),
                  "it runs from (-8,5,0) to (-3,0,0) heading (0,-1,0) at both ends");
    d8test::Check(Curvature(k2, k2.Domain().min) < 1e-9 && Near(Curvature(k2, k2.Domain().max), 1.0 / 3.0, 1e-9), "curvature 0 at the line and 1/3 at the circle");
  }
  NurbsCurve keep = Seg(P(1, 1, 0), P(2, 2, 0)), untouched = keep;
  d8test::Check(NurbsCurve::BlendCurves(a, a.Domain().max, false, Seg(P(10, 0, 0), P(10, 5, 0)), 0.0, false, 1, keep) == Result::Failed && keep.PointAt(keep.Domain().min).DistanceTo(untouched.PointAt(untouched.Domain().min)) < 1e-12 &&
                    keep.Degree() == untouched.Degree(),
                "ends that coincide: no blend, the output is left alone");
}

}  // namespace
