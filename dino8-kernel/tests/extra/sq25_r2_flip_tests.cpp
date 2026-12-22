// SQ25 r2 test repair, the transform behind Flip, Rotate and Scale (kernel Brep::Transform). Every expected value is a closed form worked out in the comment above its check (the image of
// each box corner, the volume as a product of the scale factors, the determinant as a product of the diagonal); nothing is read back from the code under test.
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

#include "dino8/kernel/brep.h"
#include "test_registry.h"

namespace {

using dino8::kernel::Brep;
using dino8::kernel::Point3d;

std::vector<Point3d> Corners(const Brep& b) {
  std::vector<Point3d> out;
  for (const Brep::PlanarFace& f : b.PlanarFaces()) {
    for (const Point3d& p : f.loop) {
      bool dup = false;
      for (const Point3d& q : out) if (q.DistanceTo(p) < 1e-12) dup = true;
      if (!dup) out.push_back(p);
    }
  }
  return out;
}

double SetDistance(const std::vector<Point3d>& expected, const std::vector<Point3d>& actual) {
  double worst = 0.0;
  for (const Point3d& e : expected) {
    double best = 1e300;
    for (const Point3d& a : actual) best = std::min(best, e.DistanceTo(a));
    worst = std::max(worst, best);
  }
  for (const Point3d& a : actual) {
    double best = 1e300;
    for (const Point3d& e : expected) best = std::min(best, e.DistanceTo(a));
    worst = std::max(worst, best);
  }
  return worst;
}

// Volume by the divergence theorem over the planar faces (a fan of triangles from the first corner of each loop).
double SignedVolume(const Brep& b) {
  double v = 0.0;
  for (const Brep::PlanarFace& f : b.PlanarFaces()) {
    for (size_t i = 1; i + 1 < f.loop.size(); ++i) {
      const Point3d& a = f.loop[0];
      const Point3d& p = f.loop[i];
      const Point3d& q = f.loop[i + 1];
      v += (a.x * (p.y * q.z - p.z * q.y) - a.y * (p.x * q.z - p.z * q.x) + a.z * (p.x * q.y - p.y * q.x)) / 6.0;
    }
  }
  return v;
}

int InwardFaces(const Brep& b, const Point3d& centre) {
  const ON_Brep& r = b.raw();
  int inward = 0;
  for (int i = 0; i < r.m_F.Count(); ++i) {
    if (r.m_F[i].m_face_index < 0) continue;
    const ON_BrepFace& f = r.m_F[i];
    const double u = f.Domain(0).ParameterAt(0.5), w = f.Domain(1).ParameterAt(0.5);
    ON_3dPoint p;
    if (!f.EvPoint(u, w, p)) continue;
    ON_3dVector n = f.NormalAt(u, w);
    if (f.m_bRev) n = -n;
    if (n.x * (p.x - centre.x) + n.y * (p.y - centre.y) + n.z * (p.z - centre.z) < 0) ++inward;
  }
  return inward;
}

std::vector<Point3d> BoxCorners(double x0, double y0, double z0, double x1, double y1, double z1) {
  std::vector<Point3d> c;
  for (double x : {x0, x1}) for (double y : {y0, y1}) for (double z : {z0, z1}) c.push_back(Point3d(x, y, z));
  return c;
}

bool TransformThrows(const Brep& b, const ON_Xform& x) {
  try {
    (void)b.Transform(x);
  } catch (const std::invalid_argument&) {
    return true;
  } catch (...) {
    return false;
  }
  return false;
}

}  // namespace

// D8-SKETCHUP-EDIT-0017 and -0018 (flip) and the rotate and scale rows that share Brep::Transform. The box is [2,4] x [0,2] x [0,3] (volume 12, centre (3,1,1.5)). By hand:
// (1) A flip with unequal factors: diag(-1, 1, 2) has determinant -2 (a mirror combined with a stretch): the corners go to (-x, y, 2z), the box becomes [-4,-2] x [0,2] x [0,6] of volume
//     2 x 2 x 6 = 24, and the faces still point outward (the centre is (-3, 1, 3)).
// (2) A half turn about the vertical axis, diag(-1, -1, 1), has determinant +1: the corners go to (-x, -y, z), the volume stays 12 and the body stays outward (the centre (-3,-1,1.5)).
//     A quarter turn about the vertical axis through the origin sends (x, y, z) to (-y, x, z): the box becomes [-2,0] x [2,4] x [0,3], volume 12.
// (3) A uniform scale by 1e-6 is a genuine map, not a collapse: the corners go to 1e-6 times the corners, no refusal. A scale by 0 on one axis collapses the body onto a plane and is refused;
//     so is the zero map; so is a map with a not-a-number coefficient or an unset coefficient.
// (4) A shear x' = x + y, y' = e y has columns (1,0,0), (1,e,0), (0,0,1): determinant e, product of column lengths sqrt(1 + e^2), about 1. The relative size of the determinant is e: with
//     e = 1e-10 the map is a collapse in all but name (refused); with e = 1e-8 the body is thin but real (accepted).
D8_EXTRA_TEST(Sq25R2BoxTransformFlipHalfTurnQuarterTurnAndRefusedCollapses) {
  const Brep box = Brep::BoxWelded(2, 0, 0, 4, 2, 3);
  const ON_Xform flip = ON_Xform::DiagonalTransformation(-1.0, 1.0, 2.0);
  const Brep f = box.Transform(flip);
  std::vector<Point3d> want;
  for (const Point3d& p : BoxCorners(2, 0, 0, 4, 2, 3)) want.push_back(Point3d(-p.x, p.y, 2 * p.z));
  d8test::Check(SetDistance(want, Corners(f)) < 1e-12 && std::fabs(SignedVolume(f) - 24.0) < 1e-12 && InwardFaces(f, Point3d(-3, 1, 3)) == 0 && f.raw().IsSolid(), "flip with a stretch: corners (-x, y, 2z), volume 24, outward, closed");
  const Brep h = box.Transform(ON_Xform::DiagonalTransformation(-1.0, -1.0, 1.0));
  std::vector<Point3d> half;
  for (const Point3d& p : BoxCorners(2, 0, 0, 4, 2, 3)) half.push_back(Point3d(-p.x, -p.y, p.z));
  d8test::Check(SetDistance(half, Corners(h)) < 1e-12 && std::fabs(SignedVolume(h) - 12.0) < 1e-12 && InwardFaces(h, Point3d(-3, -1, 1.5)) == 0 && h.raw().IsSolid(), "half turn about the vertical axis: corners (-x, -y, z), volume 12, outward");
  ON_Xform quarter;
  quarter.Rotation(1.5707963267948966, ON_3dVector(0, 0, 1), ON_3dPoint(0, 0, 0));
  const Brep q = box.Transform(quarter);
  std::vector<Point3d> qc;
  for (const Point3d& p : BoxCorners(2, 0, 0, 4, 2, 3)) qc.push_back(Point3d(-p.y, p.x, p.z));
  d8test::Check(SetDistance(qc, Corners(q)) < 1e-12 && std::fabs(SignedVolume(q) - 12.0) < 1e-12 && InwardFaces(q, Point3d(-1, 3, 1.5)) == 0 && q.raw().IsSolid(), "quarter turn: corners (-y, x, z), volume 12, outward");
  const Brep tiny = box.Transform(ON_Xform::ScaleTransformation(ON_3dPoint(0, 0, 0), 1e-6, 1e-6, 1e-6));
  std::vector<Point3d> tc;
  for (const Point3d& p : BoxCorners(2, 0, 0, 4, 2, 3)) tc.push_back(Point3d(1e-6 * p.x, 1e-6 * p.y, 1e-6 * p.z));
  d8test::Check(SetDistance(tc, Corners(tiny)) < 1e-15, "a uniform scale by 1e-6 is accepted: the corners are 1e-6 times the corners");
  d8test::Check(TransformThrows(box, ON_Xform::DiagonalTransformation(1.0, 1.0, 0.0)) && TransformThrows(box, ON_Xform::DiagonalTransformation(0.0, 0.0, 0.0)), "a map that collapses the body onto a plane, or to a point, is refused");
  ON_Xform nan_map = ON_Xform::IdentityTransformation;
  nan_map.m_xform[1][2] = std::numeric_limits<double>::quiet_NaN();
  ON_Xform unset_map = ON_Xform::IdentityTransformation;
  unset_map.m_xform[0][3] = ON_UNSET_VALUE;
  d8test::Check(TransformThrows(box, nan_map) && TransformThrows(box, unset_map), "a map with a not-a-number or an unset coefficient is refused");
  ON_Xform thin = ON_Xform::IdentityTransformation;
  thin.m_xform[0][1] = 1.0;
  ON_Xform nearly = thin, real = thin;
  nearly.m_xform[1][1] = 1e-10;
  real.m_xform[1][1] = 1e-8;
  bool real_ok = true;
  try {
    (void)box.Transform(real);
  } catch (...) {
    real_ok = false;
  }
  d8test::Check(TransformThrows(box, nearly) && real_ok, "a shear whose determinant is 1e-10 of its axis lengths is refused, one of 1e-8 is accepted");
}
