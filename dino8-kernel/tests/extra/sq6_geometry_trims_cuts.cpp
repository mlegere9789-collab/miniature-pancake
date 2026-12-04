// Register rows of the kernel-geometry factory (trims, sections, wrapping and set operations), squad 6 geometry. Every oracle is written in
// the comment above its test before the code under test is looked at: closed-form areas of a trimmed plate, the Bernstein form of a Bezier
// span, circle/sphere/box/cylinder sections worked out by Pythagoras and perimeters, bilinear interpolation of a patch, and
// crossings of lines with a circle.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/brep.h"
#include "dino8/kernel/curve.h"
#include "dino8/kernel/geom_ops.h"
#include "dino8/kernel/mesh.h"
#include "dino8/kernel/surface.h"
#include "dino8/kernel/surface_intersect.h"
#include "test_registry.h"

namespace {

using dino8::kernel::Brep;
using dino8::kernel::NurbsCurve;
using dino8::kernel::NurbsSurface;
using dino8::kernel::Point2d;
using dino8::kernel::Point3d;
using dino8::kernel::Result;
using dino8::kernel::Vector3d;

const double kPi = 3.14159265358979323846;

Point3d P(double x, double y, double z) { return Point3d(x, y, z); }
std::string Msg(const std::string& what, double v) { return what + " (" + std::to_string(v) + ")"; }
double At(const NurbsCurve& k, double f) { return k.Domain().min + f * (k.Domain().max - k.Domain().min); }

// A 10 x 10 plane trimmed to an octagon of circumradius 0.2 in uv (2 in model units, area 2 sqrt 2 R^2 = 8 sqrt 2), with square holes given in uv.
// Hole sizes in model units are the uv sizes times 10.
Brep OctagonPlate(const std::vector<std::vector<Point2d>>& holes) {
  NurbsSurface plane = NurbsSurface::FromControlGrid({P(0, 0, 0), P(0, 10, 0), P(10, 0, 0), P(10, 10, 0)}, 2, 2, 1, 1);
  std::vector<Point2d> octagon;
  for (int k = 0; k < 8; ++k) octagon.push_back(Point2d(0.5 + 0.2 * std::cos(k * kPi / 4.0), 0.5 + 0.2 * std::sin(k * kPi / 4.0)));
  return Brep::TrimmedPlanarFaceWelded(plane, octagon, holes);
}
std::vector<Point2d> Hole(double u0, double u1, double v0, double v1) { return {Point2d(u1, v0), Point2d(u1, v1), Point2d(u0, v1), Point2d(u0, v0)}; }

const double kOctagon = 8.0 * 1.4142135623730951;

// The area of the whole clip surface of the plate's single face, from its corner points.
double WholeSurfaceArea(const Brep& b) {
  const ON_Surface* s = b.raw().m_F[0].SurfaceOf();
  const ON_3dPoint c00 = s->PointAt(s->Domain(0).Min(), s->Domain(1).Min()), c10 = s->PointAt(s->Domain(0).Max(), s->Domain(1).Min()), c01 = s->PointAt(s->Domain(0).Min(), s->Domain(1).Max());
  return c00.DistanceTo(c10) * c00.DistanceTo(c01);
}

}  // namespace

// SURF-0107 UntrimAll: "Remove all interior and exterior trims from surfaces in one step." Oracle: the octagon plate with a 1 x 1 hole (area
// 8 sqrt 2 - 1) and a second plate with two holes of areas 0.5 and 1 (8 sqrt 2 - 1.5): one call removes the exterior trim and every hole, reports
// the number of loops removed (2 and 3), and leaves a valid face whose area is the whole clip surface (width x height from its corner points).
// Negative control: an untrimmed face loses nothing (0 removed, area unchanged).
D8_EXTRA_TEST(Sq6GeoUntrimAllRemovesTheExteriorAndEveryHoleInOneCall) {
  using dino8::kernel::UntrimAll;
  Brep one = OctagonPlate({Hole(0.45, 0.55, 0.45, 0.55)});
  const double whole1 = WholeSurfaceArea(one);
  d8test::Check(std::fabs(one.Area() - (kOctagon - 1.0)) < 1e-6, "the plate with one hole has the area 8 sqrt 2 - 1");
  d8test::Check(UntrimAll(one) == 2, "one call removes the exterior trim and the hole (2 loops)");
  d8test::Check(one.raw().IsValid() && std::fabs(one.Area() - whole1) < 1e-6 && whole1 > kOctagon, Msg("the face is the whole surface, valid", one.Area() - whole1).c_str());
  Brep two = OctagonPlate({Hole(0.42, 0.47, 0.45, 0.55), Hole(0.53, 0.58, 0.40, 0.60)});
  const double whole2 = WholeSurfaceArea(two);
  d8test::Check(std::fabs(two.Area() - (kOctagon - 1.5)) < 1e-6, "the plate with two holes has the area 8 sqrt 2 - 1.5");
  d8test::Check(UntrimAll(two) == 3 && two.raw().IsValid() && std::fabs(two.Area() - whole2) < 1e-6, "one call removes the exterior and both holes (3 loops)");
  Brep clean = Brep::FromSurface(NurbsSurface::FromControlGrid({P(0, 0, 0), P(0, 3, 0), P(2, 0, 0), P(2, 3, 0)}, 2, 2, 1, 1));
  d8test::Check(UntrimAll(clean) == 0 && std::fabs(clean.Area() - 6.0) < 1e-9, "an untrimmed face loses nothing and keeps its area 6");
}

// SURF-0106 Untrim: "Remove selected trim curves from trimmed surfaces." Oracle: the octagon plate with two holes A (0.5 x 1, area 0.5, the
// lower u) and B (0.5 x 2, area 1): the area is 8 sqrt 2 - 1.5. Removing only hole A gives 8 sqrt 2 - 1, only hole B gives 8 sqrt 2 - 0.5, both give
// 8 sqrt 2; removing only the exterior trim leaves both holes: whole surface - 1.5; each result is valid. The selected loop is the one chosen by index.
D8_EXTRA_TEST(Sq6GeoUntrimRemovesExactlyTheSelectedTrimLoops) {
  const Brep plate = OctagonPlate({Hole(0.42, 0.47, 0.45, 0.55), Hole(0.53, 0.58, 0.40, 0.60)});
  const double whole = WholeSurfaceArea(plate);
  // Identify the two hole loops by the mean u of their trims (hole A is left of hole B).
  std::vector<std::pair<double, int>> holes;
  const ON_BrepFace& face = plate.raw().m_F[0];
  for (int k = 0; k < face.m_li.Count(); ++k) {
    const ON_BrepLoop& loop = plate.raw().m_L[face.m_li[k]];
    if (loop.m_type != ON_BrepLoop::inner) continue;
    double mean_u = 0.0;
    for (int t = 0; t < loop.TrimCount(); ++t) mean_u += loop.Trim(t)->PointAt(loop.Trim(t)->Domain().Mid()).x / loop.TrimCount();
    holes.push_back({mean_u, face.m_li[k]});
  }
  std::sort(holes.begin(), holes.end());
  d8test::Check(holes.size() == 2, "two inner loops");
  Brep a = plate, b = plate, both = plate, outer = plate;
  d8test::Check(a.RemoveHoleLoop(holes[0].second) == Result::Ok && a.raw().IsValid() && std::fabs(a.Area() - (kOctagon - 1.0)) < 1e-6, Msg("removing hole A leaves the area 8 sqrt 2 - 1", a.Area() - (kOctagon - 1.0)).c_str());
  d8test::Check(b.RemoveHoleLoop(holes[1].second) == Result::Ok && b.raw().IsValid() && std::fabs(b.Area() - (kOctagon - 0.5)) < 1e-6, Msg("removing hole B leaves the area 8 sqrt 2 - 0.5", b.Area() - (kOctagon - 0.5)).c_str());
  d8test::Check(both.RemoveAllHoleLoopsInBrep() == 2 && both.raw().IsValid() && std::fabs(both.Area() - kOctagon) < 1e-6, "removing both holes leaves the octagon, area 8 sqrt 2");
  d8test::Check(outer.RemoveOuterTrim(0) == Result::Ok && outer.raw().IsValid() && std::fabs(outer.Area() - (whole - 1.5)) < 1e-6, "removing only the exterior trim keeps both holes: whole - 1.5");
  d8test::Check(std::fabs(plate.Area() - (kOctagon - 1.5)) < 1e-6, "the original plate is unchanged by the copies");
}

// SURF-0008 ConvertToBeziers (curve part, with the existing surface test): "Convert a NURBS curve or surface into Bezier spans without changing
// its shape." Oracle: (1) a cubic with 7 control points on [0,4] has 4 spans; every piece has degree 3 and 4 control points and equals the
// Bernstein form (1-s)^3 P0 + 3 s (1-s)^2 P1 + 3 s^2 (1-s) P2 + s^3 P3 of its own control points at s = (t - t0) / (t1 - t0), and equals the
// original at the same parameter. (2) The full rational circle (9 control points, 4 spans) gives 4 rational quadratic Bezier pieces whose hand-written
// rational form sum B_i w_i P_i / sum B_i w_i lies on the circle (|p| = r) and has length pi r / 2. (3) A degree-1 polyline of 4 segments gives 4 two-point pieces.
D8_EXTRA_TEST(Sq6GeoConvertCurveToBeziersGivesSpansThatReproduceTheCurve) {
  using dino8::kernel::DecomposeCurveToBeziers;
  const NurbsCurve cubic = NurbsCurve::FromControlPoints({P(0, 0, 0), P(1, 3, 1), P(2, -1, 2), P(3, 2, 0), P(4, -2, 1), P(5, 1, 3), P(6, 0, 0)}, 3);
  const auto pieces = DecomposeCurveToBeziers(cubic);
  d8test::Check(pieces.size() == 4, "seven control points of a cubic make 4 spans");
  double dev = 0.0, bern = 0.0;
  bool tiles = true, shape = true;
  for (size_t k = 0; k < pieces.size(); ++k) {
    shape = shape && pieces[k].Degree() == 3 && pieces[k].ControlPointCount() == 4;
    const auto d = pieces[k].Domain();
    tiles = tiles && std::fabs(d.min - (cubic.Domain().min + double(k))) < 1e-12 && std::fabs(d.max - (cubic.Domain().min + double(k) + 1.0)) < 1e-12;
    for (int i = 0; i <= 10; ++i) {
      const double s = i / 10.0, t = d.min + s * (d.max - d.min);
      const double b0 = (1 - s) * (1 - s) * (1 - s), b1 = 3 * s * (1 - s) * (1 - s), b2 = 3 * s * s * (1 - s), b3 = s * s * s;
      Point3d q(0, 0, 0);
      const double bw[4] = {b0, b1, b2, b3};
      for (int j = 0; j < 4; ++j) q += bw[j] * Vector3d(pieces[k].ControlPointAt(j));
      bern = std::max(bern, q.DistanceTo(pieces[k].PointAt(t)));
      dev = std::max(dev, cubic.PointAt(t).DistanceTo(pieces[k].PointAt(t)));
    }
  }
  d8test::Check(shape && tiles, "each piece is a cubic with 4 control points and the domains tile [0,4]");
  d8test::Check(bern < 1e-12 && dev < 1e-12, Msg("each piece equals its Bernstein form and the original curve", std::max(bern, dev)).c_str());
  ON_NurbsCurve circle_nurbs;
  ON_ArcCurve(ON_Circle(ON_Plane::World_xy, 2.5)).GetNurbForm(circle_nurbs);
  NurbsCurve circle;
  circle.raw() = circle_nurbs;
  const auto arcs = DecomposeCurveToBeziers(circle);
  d8test::Check(arcs.size() == 4, "the circle has 4 spans");
  double on_circle = 0.0, len = 0.0, same = 0.0;
  for (const auto& arc : arcs) {
    d8test::Check(arc.Degree() == 2 && arc.ControlPointCount() == 3 && arc.IsRational(), "a rational quadratic Bezier arc");
    const auto d = arc.Domain();
    for (int i = 0; i <= 10; ++i) {
      const double s = i / 10.0;
      const double b[3] = {(1 - s) * (1 - s), 2 * s * (1 - s), s * s};
      Vector3d num(0, 0, 0);
      double den = 0.0;
      for (int j = 0; j < 3; ++j) {
        num += b[j] * arc.WeightAt(j) * Vector3d(arc.ControlPointAt(j));
        den += b[j] * arc.WeightAt(j);
      }
      const Point3d q(num.x / den, num.y / den, num.z / den);
      on_circle = std::max(on_circle, std::fabs(std::hypot(q.x, q.y) - 2.5));
      same = std::max(same, circle.PointAt(d.min + s * (d.max - d.min)).DistanceTo(arc.PointAt(d.min + s * (d.max - d.min))));
    }
    len += arc.LengthToTolerance(1e-9);
  }
  d8test::Check(on_circle < 1e-12 && same < 1e-12, Msg("the rational Bernstein form of every arc lies on the circle and equals the original", std::max(on_circle, same)).c_str());
  d8test::Check(std::fabs(len - 2.0 * kPi * 2.5) < 1e-6, "the four arcs add up to 2 pi r");
  const auto segs = DecomposeCurveToBeziers(NurbsCurve::FromControlPoints({P(0, 0, 0), P(1, 1, 0), P(2, 0, 0), P(3, 1, 0), P(4, 0, 0)}, 1));
  d8test::Check(segs.size() == 4 && segs[0].Degree() == 1 && segs[0].ControlPointCount() == 2, "a 4-segment polyline gives 4 two-point pieces");
  const auto single = DecomposeCurveToBeziers(NurbsCurve::FromControlPoints({P(0, 0, 0), P(1, 2, 0), P(3, 2, 1), P(4, 0, 1)}, 3));
  d8test::Check(single.size() == 1 && single[0].ControlPointCount() == 4, "a single Bezier span stays one piece");
}

// CURVE-0014 Contour (curves): "Slice objects with evenly spaced parallel planes to create planar contour curves from a base point and
// direction." Oracle: (1) the sphere of radius 3 sliced along the oblique direction n = (1,2,2)/3 from the base point -2.5 n with spacing 1: six
// planes at signed distance d = -2.5 ... 2.5 from the centre, each section the circle of radius sqrt(9 - d^2) (Pythagoras): points with |p| = 3 and
// n . p = d, length 2 pi sqrt(9 - d^2). (2) The box [0,4] x [0,2] x [0,2] sliced from x = 0.5 along +x with spacing 1: four sections at x = 0.5, 1.5, 2.5,
// 3.5, each a 2 x 2 square of perimeter 8. (3) The cylinder of radius 2 and height 4 sliced from z = 0.5 along +z with spacing 1: four circles of radius 2,
// length 4 pi. Negative control: spacing 3 on the box gives two sections only.
D8_EXTRA_TEST(Sq6GeoContourSlicesSphereBoxAndCylinderAlongTheChosenBasePointAndDirection) {
  dino8::kernel::IntersectOptions opt;
  opt.tolerance = 1e-6;
  opt.mesh_tolerance = 0.05;
  const Vector3d n(1.0 / 3, 2.0 / 3, 2.0 / 3);
  const Brep sphere = Brep::Sphere(P(0, 0, 0), 3.0);
  const auto s1 = dino8::kernel::ContourBrep(sphere.raw(), ON_Plane(ON_3dPoint(-2.5 * n.x, -2.5 * n.y, -2.5 * n.z), ON_3dVector(n)), 1.0, opt);
  d8test::Check(s1.size() == 6, Msg("six oblique sections of the sphere", double(s1.size())).c_str());
  for (const auto& sec : s1) {
    const double d = -2.5 + sec.offset, r = std::sqrt(9.0 - d * d);
    double worst = 0.0, length = 0.0;
    for (const auto& hit : sec.hits) {
      for (const Point3d& p : hit.curve.points) worst = std::max(worst, std::max(std::fabs(Vector3d(p).Length() - 3.0), std::fabs(Vector3d(p) * n - d)));
      length += hit.curve.Length();
    }
    d8test::Check(worst < 1e-4, Msg("section points lie on the sphere and on the plane at distance d", worst).c_str());
    d8test::Check(length > 0.97 * 2 * kPi * r && length < 1.001 * 2 * kPi * r, Msg("section length is 2 pi sqrt(9 - d^2)", length - 2 * kPi * r).c_str());
  }
  const Brep box = Brep::Box(0, 0, 0, 4, 2, 2);
  const auto s2 = dino8::kernel::ContourBrep(box.raw(), ON_Plane(ON_3dPoint(0.5, 0, 0), ON_3dVector(1, 0, 0)), 1.0, opt);
  d8test::Check(s2.size() == 4, Msg("four sections of the box", double(s2.size())).c_str());
  for (const auto& sec : s2) {
    double length = 0.0, worst = 0.0;
    for (const auto& hit : sec.hits) {
      length += hit.curve.Length();
      for (const Point3d& p : hit.curve.points) worst = std::max(worst, std::fabs(p.x - (0.5 + sec.offset)));
    }
    d8test::Check(std::fabs(length - 8.0) < 1e-6 && worst < 1e-6, Msg("each box section is a square of perimeter 8 in its plane", length - 8.0).c_str());
  }
  const auto s2b = dino8::kernel::ContourBrep(box.raw(), ON_Plane(ON_3dPoint(0.5, 0, 0), ON_3dVector(1, 0, 0)), 3.0, opt);
  d8test::Check(s2b.size() == 2, "spacing 3 from x = 0.5 gives the two sections at x = 0.5 and 3.5");
  const Brep cyl = Brep::CylinderWelded(P(0, 0, 0), Vector3d(0, 0, 1), 2.0, 4.0);
  const auto s3 = dino8::kernel::ContourBrep(cyl.raw(), ON_Plane(ON_3dPoint(0, 0, 0.5), ON_3dVector(0, 0, 1)), 1.0, opt);
  d8test::Check(s3.size() == 4, Msg("four sections of the cylinder", double(s3.size())).c_str());
  for (const auto& sec : s3) {
    double length = 0.0, worst = 0.0;
    for (const auto& hit : sec.hits) {
      length += hit.curve.Length();
      for (const Point3d& p : hit.curve.points) worst = std::max(worst, std::fabs(std::hypot(p.x, p.y) - 2.0));
    }
    d8test::Check(worst < 1e-4 && length > 0.99 * 4 * kPi && length < 1.001 * 4 * kPi, Msg("each cylinder section is a circle of radius 2", length - 4 * kPi).c_str());
  }
}

// CURVE-0029 DupBorder: "Copy the outer and inner border of a surface, polysurface or mesh as joined curves." Oracle: (1) the octagon plate with a
// 1 x 1 hole has two borders, the octagon of perimeter 8 * 2 R sin(pi / 8) = 32 sin(pi / 8) = 12.2459 and the hole of perimeter 4; both closed. (2) The
// open four-wall tube (the square [0,2]^2 extruded by 2 without caps, a polysurface) has two borders, its rims, closed squares of perimeter 8 each, and the square sheet itself one border of perimeter 8. (3) A mesh grid of
// 3 x 3 unit quads with the centre quad removed has an outer border of length 12 and an inner border of length 4. Negative controls: a closed
// box and a closed mesh cube have no border.
D8_EXTRA_TEST(Sq6GeoDupBorderGivesTheOuterAndInnerBordersOfSurfacesPolysurfacesAndMeshes) {
  using dino8::kernel::DuplicateBorder;
  const Brep plate = OctagonPlate({Hole(0.45, 0.55, 0.45, 0.55)});
  auto loops = DuplicateBorder(plate);
  d8test::Check(loops.size() == 2, Msg("the plate has two borders", double(loops.size())).c_str());
  std::vector<double> lens;
  bool closed = true;
  for (const auto& c : loops) {
    lens.push_back(c.LengthToTolerance(1e-9));
    closed = closed && c.IsClosed();
  }
  std::sort(lens.begin(), lens.end());
  d8test::Check(closed && lens.size() == 2 && std::fabs(lens[0] - 4.0) < 1e-6 && std::fabs(lens[1] - 32.0 * std::sin(kPi / 8.0)) < 1e-6, "one closed hole border of length 4 and one octagon border of length 32 sin(pi/8)");
  const Brep square = Brep::FromSurfaceWelded(NurbsSurface::FromControlGrid({P(0, 0, 0), P(0, 2, 0), P(2, 0, 0), P(2, 2, 0)}, 2, 2, 1, 1));
  const Brep tube = Brep::ExtrudeFaceWelded(square, 0, Vector3d(0, 0, 2), false);
  const auto rims = DuplicateBorder(tube);
  d8test::Check(rims.size() == 2 && rims[0].IsClosed() && rims[1].IsClosed() && std::fabs(rims[0].LengthToTolerance(1e-9) - 8.0) < 1e-6 && std::fabs(rims[1].LengthToTolerance(1e-9) - 8.0) < 1e-6,
                "the open four-wall tube has two closed borders, the top and bottom rims of perimeter 8");
  const auto sheet = DuplicateBorder(square);
  d8test::Check(sheet.size() == 1 && sheet[0].IsClosed() && std::fabs(sheet[0].LengthToTolerance(1e-9) - 8.0) < 1e-6, "a square sheet has one border of perimeter 8");
  d8test::Check(DuplicateBorder(Brep::Box(0, 0, 0, 2, 2, 2)).empty(), "a closed box has no border");
  dino8::kernel::Mesh grid;
  for (int j = 0; j < 4; ++j)
    for (int i = 0; i < 4; ++i) grid.raw().m_V.Append(ON_3fPoint(float(i), float(j), 0.0f));
  for (int j = 0; j < 3; ++j)
    for (int i = 0; i < 3; ++i) {
      if (i == 1 && j == 1) continue;
      ON_MeshFace f;
      f.vi[0] = j * 4 + i;
      f.vi[1] = j * 4 + i + 1;
      f.vi[2] = (j + 1) * 4 + i + 1;
      f.vi[3] = (j + 1) * 4 + i;
      grid.raw().m_F.Append(f);
    }
  const auto mb = DuplicateBorder(grid);
  std::vector<double> ml;
  for (const auto& c : mb) ml.push_back(c.LengthToTolerance(1e-9));
  std::sort(ml.begin(), ml.end());
  d8test::Check(mb.size() == 2 && std::fabs(ml[0] - 4.0) < 1e-9 && std::fabs(ml[1] - 12.0) < 1e-9, "the mesh has an inner border of length 4 and an outer border of length 12");
  dino8::kernel::Mesh cube;
  for (int z = 0; z < 2; ++z)
    for (int y = 0; y < 2; ++y)
      for (int x = 0; x < 2; ++x) cube.raw().m_V.Append(ON_3fPoint(float(x), float(y), float(z)));
  const int q[6][4] = {{0, 2, 3, 1}, {4, 5, 7, 6}, {0, 1, 5, 4}, {2, 6, 7, 3}, {0, 4, 6, 2}, {1, 3, 7, 5}};
  for (const auto& f : q) {
    ON_MeshFace face;
    for (int k = 0; k < 4; ++k) face.vi[k] = f[k];
    cube.raw().m_F.Append(face);
  }
  d8test::Check(DuplicateBorder(cube).empty(), "a closed mesh has no border");
}

// SURF-0001 ApplyCrv: "Wrap a curve onto a surface so it follows the surface's parametrization." Oracle: the bilinear patch with the corners
// S00 = (0,0,0), S01 = (0,6,1), S10 = (8,0,2), S11 = (8,6,5) on [0,1]^2 is S(fx, fy) = (1-fx)(1-fy) S00 + (1-fx) fy S01 + fx (1-fy) S10 + fx fy S11
// (written out here). A curve drawn in the plane z = 0 inside the rectangle [0,4] x [0,2] is sent point by point to S(x / 4, y / 2): (1) the diagonal from (0,0) to
// (4,2) goes to S(s, s), a parabola-like arc, not the straight chord; (2) a circle arc of radius 0.8 around (2,1) goes to the image of each of its
// points. The result passes within 1e-4 of the image of every sample. Negative controls: a curve leaving the rectangle and an empty
// rectangle are refused.
D8_EXTRA_TEST(Sq6GeoApplyCrvSendsEachPointOfTheCurveThroughTheSurfaceParameters) {
  using dino8::kernel::ApplyCurveToSurface;
  const Point3d s00 = P(0, 0, 0), s01 = P(0, 6, 1), s10 = P(8, 0, 2), s11 = P(8, 6, 5);
  const NurbsSurface patch = NurbsSurface::FromControlGrid({s00, s01, s10, s11}, 2, 2, 1, 1);
  const auto S = [&](double fx, double fy) {
    return Point3d((1 - fx) * (1 - fy) * Vector3d(s00).x + (1 - fx) * fy * Vector3d(s01).x + fx * (1 - fy) * Vector3d(s10).x + fx * fy * Vector3d(s11).x,
                   (1 - fx) * (1 - fy) * Vector3d(s00).y + (1 - fx) * fy * Vector3d(s01).y + fx * (1 - fy) * Vector3d(s10).y + fx * fy * Vector3d(s11).y,
                   (1 - fx) * (1 - fy) * Vector3d(s00).z + (1 - fx) * fy * Vector3d(s01).z + fx * (1 - fy) * Vector3d(s10).z + fx * fy * Vector3d(s11).z);
  };
  d8test::Check(patch.PointAt(0.5, 0.25).DistanceTo(S(0.5, 0.25)) < 1e-12, "the test's bilinear formula matches the patch");
  const ON_Plane xy = ON_Plane::World_xy;
  const NurbsCurve diagonal = NurbsCurve::FromControlPoints({P(0, 0, 0), P(4, 2, 0)}, 1);
  NurbsCurve wrapped;
  d8test::Check(ApplyCurveToSurface(diagonal, xy, 0, 0, 4, 2, patch, wrapped) == Result::Ok, "the diagonal wraps onto the patch");
  double worst = 0.0;
  for (int i = 0; i <= 50; ++i) {
    const double s = i / 50.0;
    worst = std::max(worst, wrapped.ClosestPoint(S(s, s)).DistanceTo(S(s, s)));
  }
  d8test::Check(worst < 1e-4, Msg("the wrapped diagonal passes through S(s, s)", worst).c_str());
  double bow = 0.0;
  for (int i = 0; i <= 50; ++i) bow = std::max(bow, Point3d(S(i / 50.0, i / 50.0)).DistanceTo(Point3d(S(0, 0)) + (i / 50.0) * (S(1, 1) - S(0, 0))));
  d8test::Check(bow > 0.05, Msg("the image is not the straight chord (the wrap follows the parametrization)", bow).c_str());
  ON_NurbsCurve arc_nurbs;
  ON_ArcCurve(ON_Arc(ON_Circle(ON_Plane(ON_3dPoint(2, 1, 0), ON_3dVector(0, 0, 1)), 0.8), ON_Interval(0.0, 1.5 * kPi))).GetNurbForm(arc_nurbs);
  NurbsCurve arc;
  arc.raw() = arc_nurbs;
  NurbsCurve wrapped_arc;
  d8test::Check(ApplyCurveToSurface(arc, xy, 0, 0, 4, 2, patch, wrapped_arc) == Result::Ok, "the circle arc wraps onto the patch");
  worst = 0.0;
  for (int i = 0; i <= 60; ++i) {
    const double a = 1.5 * kPi * i / 60.0;
    const Point3d image = S((2 + 0.8 * std::cos(a)) / 4.0, (1 + 0.8 * std::sin(a)) / 2.0);
    worst = std::max(worst, wrapped_arc.ClosestPoint(image).DistanceTo(image));
  }
  d8test::Check(worst < 1e-4, Msg("the wrapped arc passes through the image of every sampled point", worst).c_str());
  NurbsCurve unused;
  d8test::Check(ApplyCurveToSurface(NurbsCurve::FromControlPoints({P(0, 0, 0), P(5, 1, 0)}, 1), xy, 0, 0, 4, 2, patch, unused) == Result::Failed, "a curve leaving the rectangle is refused");
  d8test::Check(ApplyCurveToSurface(diagonal, xy, 0, 0, 0, 2, patch, unused) == Result::Failed, "an empty rectangle is refused");
}

// SURF-0126 MoveUVN: "Rhino 9: move control points along their own U, V or normal directions." Oracle: U at a control point is the unit vector from its
// previous to its next neighbour along u (central difference, one-sided at the edge), V the same along v, N = U x V normalised. (1) A flat 4 x 4 net
// z = 0: control point (1,1) moved by (0.3, -0.2, 0.5) goes to (1.3, 0.8, 0.5) and no other point moves. (2) The sloped net (i, j, i): U = (1,0,1)/sqrt 2, V = (0,1,0),
// N = (-1,0,1)/sqrt 2, so du = 1 moves (1,1,1) to (1 + 1/sqrt 2, 1, 1 + 1/sqrt 2) and dn = 1 to (1 - 1/sqrt 2, 1, 1 + 1/sqrt 2). (3) On the bent net (i, j, i^2) the
// point (2,1,4) has U = (3-1, 0, 9-1) / |.| = (2,0,8)/sqrt 68. Negative controls: an index out of range and a collinear net are refused and leave the surface alone.
D8_EXTRA_TEST(Sq6GeoMoveUvnMovesControlPointsAlongTheirOwnNetDirections) {
  using dino8::kernel::MoveSurfaceControlPointsUVN;
  const auto net = [](double (*z)(int, int)) {
    std::vector<Point3d> g;
    for (int i = 0; i < 4; ++i)
      for (int j = 0; j < 4; ++j) g.push_back(P(i, j, z(i, j)));
    return NurbsSurface::FromControlGrid(g, 4, 4, 3, 3);
  };
  NurbsSurface flat = net([](int, int) { return 0.0; });
  d8test::Check(MoveSurfaceControlPointsUVN(flat, {{1, 1}}, 0.3, -0.2, 0.5) == Result::Ok, "the flat net accepts the move");
  d8test::Check(flat.ControlPointAt(1, 1).DistanceTo(P(1.3, 0.8, 0.5)) < 1e-12, "(1,1) moves to (1.3, 0.8, 0.5)");
  bool others = true;
  for (int i = 0; i < 4; ++i)
    for (int j = 0; j < 4; ++j)
      if (!(i == 1 && j == 1)) others = others && flat.ControlPointAt(i, j).DistanceTo(P(i, j, 0)) == 0.0;
  d8test::Check(others, "no other control point moves");
  const double r = 1.0 / std::sqrt(2.0);
  NurbsSurface slope = net([](int i, int) { return double(i); });
  MoveSurfaceControlPointsUVN(slope, {{1, 1}}, 1.0, 0.0, 0.0);
  d8test::Check(slope.ControlPointAt(1, 1).DistanceTo(P(1 + r, 1, 1 + r)) < 1e-12, "along U the sloped net moves (1,1,1) to (1 + 1/sqrt 2, 1, 1 + 1/sqrt 2)");
  NurbsSurface slope2 = net([](int i, int) { return double(i); });
  MoveSurfaceControlPointsUVN(slope2, {{1, 1}}, 0.0, 0.0, 1.0);
  d8test::Check(slope2.ControlPointAt(1, 1).DistanceTo(P(1 - r, 1, 1 + r)) < 1e-12, "along N it moves to (1 - 1/sqrt 2, 1, 1 + 1/sqrt 2)");
  NurbsSurface bent = net([](int i, int) { return double(i * i); });
  MoveSurfaceControlPointsUVN(bent, {{2, 1}}, 1.0, 0.0, 0.0);
  const Vector3d u = Vector3d(2, 0, 8) / std::sqrt(68.0);
  d8test::Check(bent.ControlPointAt(2, 1).DistanceTo(P(2, 1, 4) + u) < 1e-12, "on the bent net U is the central difference (2,0,8)/sqrt 68");
  NurbsSurface edge = net([](int i, int) { return double(i); });
  MoveSurfaceControlPointsUVN(edge, {{0, 0}}, 1.0, 0.0, 0.0);
  d8test::Check(edge.ControlPointAt(0, 0).DistanceTo(P(r, 0, r)) < 1e-12, "at the edge U is the one-sided difference");
  NurbsSurface keep = net([](int, int) { return 0.0; });
  d8test::Check(MoveSurfaceControlPointsUVN(keep, {{9, 1}}, 1, 1, 1) == Result::Failed && keep.ControlPointAt(1, 1).DistanceTo(P(1, 1, 0)) == 0.0, "an index out of range is refused");
  std::vector<Point3d> line;
  for (int i = 0; i < 4; ++i)
    for (int j = 0; j < 4; ++j) line.push_back(P(i, i, 0.5 * i));  // every row of the net lies on one line: V is zero
  NurbsSurface degenerate = NurbsSurface::FromControlGrid(line, 4, 4, 3, 3);
  d8test::Check(MoveSurfaceControlPointsUVN(degenerate, {{1, 1}}, 1, 1, 1) == Result::Failed, "a net without a V direction is refused");
}

// SURF-0011 CutPlane: "Create planar surfaces cutting through objects at specified locations." Oracle: the section of the sphere of radius 3 with
// the plane z = 1 is the circle of radius sqrt 8, so its bounding rectangle in the plane is 2 sqrt 8 square: area 32; the plane through the centre with
// the normal (1,2,2)/3 gives the great circle, rectangle 6 x 6, area 36; the box [0,4] x [0,2] x [0,2] cut by x = 1.5 gives the 2 x 2 square, area 4, or 3 x 3 = 9 with margin
// 0.5; the rectangle lies in the plane. A plane that misses the object is refused.
D8_EXTRA_TEST(Sq6GeoCutPlaneIsTheBoundingRectangleOfTheSectionInThePlane) {
  using dino8::kernel::CutPlane;
  const Brep sphere = Brep::Sphere(P(0, 0, 0), 3.0);
  const Brep cut = CutPlane(sphere, ON_Plane(ON_3dPoint(0, 0, 1), ON_3dVector(0, 0, 1)));
  d8test::Check(std::fabs(cut.Area() - 32.0) < 1e-3, Msg("the cut plane of the sphere at z = 1 has the area 32", cut.Area() - 32.0).c_str());
  const ON_BoundingBox bb = cut.raw().BoundingBox();
  d8test::Check(std::fabs(bb.Min().z - 1.0) < 1e-9 && std::fabs(bb.Max().z - 1.0) < 1e-9, "it lies in the plane z = 1");
  const ON_Plane oblique(ON_3dPoint(0, 0, 0), ON_3dVector(1, 2, 2));
  d8test::Check(std::fabs(CutPlane(sphere, oblique).Area() - 36.0) < 1e-3, "the oblique plane through the centre gives the 6 x 6 rectangle, area 36");
  const Brep box = Brep::Box(0, 0, 0, 4, 2, 2);
  const ON_Plane x15(ON_3dPoint(1.5, 0, 0), ON_3dVector(1, 0, 0));
  d8test::Check(std::fabs(CutPlane(box, x15).Area() - 4.0) < 1e-6, "the box at x = 1.5 gives the 2 x 2 square, area 4");
  d8test::Check(std::fabs(CutPlane(box, x15, 0.5).Area() - 9.0) < 1e-6, "with margin 0.5 the rectangle is 3 x 3, area 9");
  bool threw = false;
  try { CutPlane(box, ON_Plane(ON_3dPoint(10, 0, 0), ON_3dVector(1, 0, 0))); } catch (const std::invalid_argument&) { threw = true; }
  d8test::Check(threw, "a plane that misses the object is refused");
}

// SURF-0039 InfinitePlane: "Intersect an infinite plane with objects to get curves or points." Oracle: (1) the sphere of radius 3 and the plane z = 1 give one
// closed curve, the circle of radius sqrt 8 with length 2 pi sqrt 8 (points at |p| = 3, z = 1); (2) the box [0,4] x [0,2] x [0,2] and the oblique plane x + y = 3 (normal
// (1,1,0)/sqrt 2 through (2,1,1)) give the rectangle with sides 2 sqrt 2 (from (1,2) to (3,0)) and 2: perimeter 2 (2 sqrt 2 + 2); (3) the flat 4 x 4 patch and the plane x = 2 give the line
// segment of length 4; (4) the circle of radius 2 in the xy plane and the plane x = 1 give the two points (1, +-sqrt 3, 0); a line parallel to the plane gives none and
// a polyline crossing it once gives the one point. A plane far from a solid gives nothing.
D8_EXTRA_TEST(Sq6GeoInfinitePlaneGivesCurvesForSolidsAndSurfacesAndPointsForCurves) {
  dino8::kernel::IntersectOptions opt;
  opt.tolerance = 1e-6;
  opt.mesh_tolerance = 0.01;
  const Brep sphere = Brep::Sphere(P(0, 0, 0), 3.0);
  const auto c1 = dino8::kernel::SectionBrepByPlaneJoined(sphere.raw(), ON_Plane(ON_3dPoint(0, 0, 1), ON_3dVector(0, 0, 1)), opt);
  d8test::Check(c1.size() == 1 && c1[0].closed, "the sphere gives one closed section curve");
  double worst = 0.0;
  for (int i = 0; i <= 200 && !c1.empty(); ++i) {
    const Point3d p = c1[0].curve.PointAt(At(c1[0].curve, i / 200.0));
    worst = std::max(worst, std::max(std::fabs(Vector3d(p).Length() - 3.0), std::fabs(p.z - 1.0)));
  }
  d8test::Check(worst < 1e-4, Msg("section points lie on the sphere and the plane", worst).c_str());
  d8test::Check(!c1.empty() && std::fabs(c1[0].curve.LengthToTolerance(1e-6) - 2.0 * kPi * std::sqrt(8.0)) < 2e-3, "its length is 2 pi sqrt 8");
  const Brep box = Brep::Box(0, 0, 0, 4, 2, 2);
  const auto c2 = dino8::kernel::SectionBrepByPlaneJoined(box.raw(), ON_Plane(ON_3dPoint(2, 1, 1), ON_3dVector(1, 1, 0)), opt);
  double perimeter = 0.0;
  for (const auto& c : c2) perimeter += c.curve.LengthToTolerance(1e-6);
  d8test::Check(!c2.empty() && std::fabs(perimeter - 2.0 * (2.0 * std::sqrt(2.0) + 2.0)) < 1e-4, Msg("the oblique plane cuts the box in the rectangle of perimeter 2 (2 sqrt 2 + 2)", perimeter - 2.0 * (2.0 * std::sqrt(2.0) + 2.0)).c_str());
  const Brep patch = Brep::FromSurface(NurbsSurface::FromControlGrid({P(0, 0, 0), P(0, 4, 0), P(4, 0, 0), P(4, 4, 0)}, 2, 2, 1, 1));
  const auto c3 = dino8::kernel::SectionBrepByPlaneJoined(patch.raw(), ON_Plane(ON_3dPoint(2, 0, 0), ON_3dVector(1, 0, 0)), opt);
  d8test::Check(c3.size() == 1 && std::fabs(c3[0].curve.LengthToTolerance(1e-6) - 4.0) < 1e-4, "a flat patch gives a segment of length 4");
  d8test::Check(dino8::kernel::SectionBrepByPlaneJoined(box.raw(), ON_Plane(ON_3dPoint(10, 0, 0), ON_3dVector(1, 0, 0)), opt).empty(), "a plane far from the solid gives nothing");
  ON_NurbsCurve circle_nurbs;
  ON_ArcCurve(ON_Circle(ON_Plane::World_xy, 2.0)).GetNurbForm(circle_nurbs);
  const ON_Plane x1(ON_3dPoint(1, 0, 0), ON_3dVector(1, 0, 0));
  const auto hits = dino8::kernel::IntersectCurvePlane(circle_nurbs, x1, opt);
  bool plus = false, minus = false;
  for (const auto& h : hits) {
    plus = plus || h.point.DistanceTo(P(1, std::sqrt(3.0), 0)) < 1e-5;
    minus = minus || h.point.DistanceTo(P(1, -std::sqrt(3.0), 0)) < 1e-5;
  }
  d8test::Check(hits.size() == 2 && plus && minus, "the circle and the plane x = 1 meet in (1, +-sqrt 3, 0)");
  const NurbsCurve parallel = NurbsCurve::FromControlPoints({P(2, -1, 0), P(2, 3, 1)}, 1);
  d8test::Check(dino8::kernel::IntersectCurvePlane(parallel.raw(), x1, opt).empty(), "a line parallel to the plane gives no point");
  const NurbsCurve crossing = NurbsCurve::FromControlPoints({P(0, 0, 0), P(2, 2, 0), P(3, 0, 1)}, 1);
  const auto one = dino8::kernel::IntersectCurvePlane(crossing.raw(), x1, opt);
  d8test::Check(one.size() == 1 && one[0].point.DistanceTo(P(1, 1, 0)) < 1e-6, "a polyline crossing the plane once gives that point (1,1,0)");
}

// CURVE-0070 IntersectTwoSets: "Find intersections of one set of objects against another set in one operation." Oracle (curves): set A holds the lines y = 0 and
// y = 0.6 (x from -2 to 2); set B holds the unit circle and the line x = 0.5 (y from -2 to 2). The crossings are A0 x circle (+-1, 0), A0 x line (0.5, 0), A1 x
// circle (+-0.8, 0.6) (0.8^2 + 0.6^2 = 1) and A1 x line (0.5, 0.6): six in all, with the right index pairs. The circle and the line of set B also cross (at (0.5, +-sqrt 0.75)) and
// the two lines of A are parallel; crossings inside one set are NOT reported.
D8_EXTRA_TEST(Sq6GeoIntersectTwoSetsReportsTheCrossingsBetweenTheSetsOnly) {
  using dino8::kernel::IntersectTwoSets;
  std::vector<NurbsCurve> a = {NurbsCurve::FromControlPoints({P(-2, 0, 0), P(2, 0, 0)}, 1), NurbsCurve::FromControlPoints({P(-2, 0.6, 0), P(2, 0.6, 0)}, 1)};
  ON_NurbsCurve circle_nurbs;
  ON_ArcCurve(ON_Circle(ON_Plane::World_xy, 1.0)).GetNurbForm(circle_nurbs);
  NurbsCurve circle;
  circle.raw() = circle_nurbs;
  std::vector<NurbsCurve> b = {circle, NurbsCurve::FromControlPoints({P(0.5, -2, 0), P(0.5, 2, 0)}, 1)};
  const auto hits = IntersectTwoSets(a, b);
  d8test::Check(hits.size() == 6, Msg("six crossings between the sets", double(hits.size())).c_str());
  struct Want { int ia, ib; double x, y; };
  const Want want[6] = {{0, 0, -1, 0}, {0, 0, 1, 0}, {0, 1, 0.5, 0}, {1, 0, -0.8, 0.6}, {1, 0, 0.8, 0.6}, {1, 1, 0.5, 0.6}};
  int matched = 0;
  for (const Want& w : want)
    for (const auto& h : hits)
      if (h.a_index == w.ia && h.b_index == w.ib && h.point.DistanceTo(P(w.x, w.y, 0)) < 1e-5) {
        ++matched;
        break;
      }
  d8test::Check(matched == 6, "each expected crossing is reported with its pair of set indices");
  bool ordered = true;
  for (size_t i = 1; i < hits.size(); ++i) ordered = ordered && (hits[i - 1].a_index < hits[i].a_index || (hits[i - 1].a_index == hits[i].a_index && hits[i - 1].b_index <= hits[i].b_index));
  d8test::Check(ordered, "the crossings are ordered by set indices");
  d8test::Check(IntersectTwoSets(a, {}).empty() && IntersectTwoSets({}, b).empty(), "an empty set gives no crossing");
  bool threw = false;
  try { IntersectTwoSets(a, b, 0.0); } catch (const std::invalid_argument&) { threw = true; }
  d8test::Check(threw, "a non-positive tolerance is rejected");
}

// SURF-0066 PlaceHole (straight-edged outlines): "Project a closed curve onto a surface to define a hole at a picked location." Oracle: the octagon plate (area 8 sqrt 2, plane z = 0)
// with the unit square 1 x 1 at height 5, corners (4.5,4.5,5) .. (5.5,5.5,5), projected straight down gives a hole of area 1: the area is 8 sqrt 2 - 1 and the plate stays valid. Projected along
// the oblique direction (0.1, 0, -1) the square lands shifted by +0.5 in x (the offset 5 * 0.1) and is still a unit square: area 8 sqrt 2 - 1 and the hole is at x in [5, 6]. A second hole 0.8 x 0.5 (area 0.4) beside it
// gives 8 sqrt 2 - 1.4. Negative controls: an outline that projects outside the plate, a direction parallel to the plane and two points are refused and leave the plate unchanged.
D8_EXTRA_TEST(Sq6GeoPlaceHoleProjectsTheOutlineOntoTheFaceAndPunchesItOut) {
  using dino8::kernel::PlaceHole;
  const std::vector<Point3d> square = {P(4.5, 4.5, 5), P(5.5, 4.5, 5), P(5.5, 5.5, 5), P(4.5, 5.5, 5)};
  Brep plate = OctagonPlate({});
  d8test::Check(std::fabs(plate.Area() - kOctagon) < 1e-6, "the plate has the area 8 sqrt 2");
  d8test::Check(PlaceHole(plate, 0, square, Vector3d(0, 0, -1)) == Result::Ok, "the square is placed as a hole");
  d8test::Check(plate.raw().IsValid() && std::fabs(plate.Area() - (kOctagon - 1.0)) < 1e-6, Msg("the plate has the area 8 sqrt 2 - 1", plate.Area() - (kOctagon - 1.0)).c_str());
  Brep oblique = OctagonPlate({});
  d8test::Check(PlaceHole(oblique, 0, square, Vector3d(0.1, 0, -1)) == Result::Ok && oblique.raw().IsValid() && std::fabs(oblique.Area() - (kOctagon - 1.0)) < 1e-6, "an oblique projection direction punches a unit hole too");
  // Where the hole is: the plate's hole loop, in the plane z = 0, spans x in [5, 6] (shifted by 0.5) and y in [4.5, 5.5].
  double xmin = 1e9, xmax = -1e9;
  for (int ei = 0; ei < oblique.raw().m_E.Count(); ++ei) {
    const ON_BrepEdge& e = oblique.raw().m_E[ei];
    if (e.m_edge_index < 0 || e.PointAtStart().DistanceTo(e.PointAtEnd()) > 1.5 || e.PointAtStart().z != 0.0) continue;
    for (const ON_3dPoint& q : {e.PointAtStart(), e.PointAtEnd()}) {
      if (std::fabs(q.y - 4.5) < 0.6 && q.x > 4.9 && q.x < 6.1) {
        xmin = std::min(xmin, q.x);
        xmax = std::max(xmax, q.x);
      }
    }
  }
  d8test::Check(std::fabs(xmin - 5.0) < 1e-6 && std::fabs(xmax - 6.0) < 1e-6, Msg("the oblique hole spans x in [5, 6]", xmin).c_str());
  const std::vector<Point3d> bar = {P(3.6, 4.0, 2), P(4.4, 4.0, 2), P(4.4, 4.5, 2), P(3.6, 4.5, 2)};
  d8test::Check(PlaceHole(plate, 0, bar, Vector3d(0, 0, -1)) == Result::Ok && std::fabs(plate.Area() - (kOctagon - 1.4)) < 1e-6, "a second 0.8 x 0.5 hole gives the area 8 sqrt 2 - 1.4");
  Brep keep = OctagonPlate({});
  d8test::Check(PlaceHole(keep, 0, {P(20, 20, 5), P(21, 20, 5), P(21, 21, 5)}, Vector3d(0, 0, -1)) == Result::Failed && std::fabs(keep.Area() - kOctagon) < 1e-6, "an outline that projects outside the plate is refused");
  d8test::Check(PlaceHole(keep, 0, square, Vector3d(1, 0, 0)) == Result::Failed, "a direction parallel to the plane is refused");
  d8test::Check(PlaceHole(keep, 0, {P(4.5, 4.5, 5), P(5.5, 4.5, 5)}, Vector3d(0, 0, -1)) == Result::Failed, "two points are no outline");
  bool threw = false;
  try { PlaceHole(keep, 3, square, Vector3d(0, 0, -1)); } catch (const std::out_of_range&) { threw = true; }
  d8test::Check(threw, "a face index out of range is rejected");
}

// CURVE-0015 Contour (points): "Slice objects with evenly spaced planes and return contour points instead of curves." (curves; hatches are not covered) Oracle: the circle of radius 2 in the xy plane cut by
// planes x = a with the base at x = -1.75 and the spacing 0.5 (a = -1.75, -1.25, ..., 1.75, eight planes) gives two points (a, +-sqrt(4 - a^2), 0) on each plane: 16 points;
// the straight line from (0,0,0) to (10,5,0) cut by planes with the normal +x from x = 1.25 every 2.5 gives the four points (1.25, 0.625), (3.75, 1.875), (6.25, 3.125), (8.75, 4.375).
// Negative controls: a base plane whose planes all miss the curve (the line at z = 0 cut along +z at z = -1, 3, 7) gives none, and a non-positive spacing is rejected.
D8_EXTRA_TEST(Sq6GeoContourPointsOfACurveAreTheCrossingsWithTheEvenlySpacedPlanes) {
  using dino8::kernel::ContourCurvePoints;
  ON_NurbsCurve circle_nurbs;
  ON_ArcCurve(ON_Circle(ON_Plane::World_xy, 2.0)).GetNurbForm(circle_nurbs);
  NurbsCurve circle;
  circle.raw() = circle_nurbs;
  const ON_Plane base(ON_3dPoint(-1.75, 0, 0), ON_3dVector(1, 0, 0));
  const auto pts = ContourCurvePoints(circle, base, 0.5);
  d8test::Check(pts.size() == 16, Msg("two points on each of eight planes", double(pts.size())).c_str());
  int matched = 0;
  double worst = 0.0;
  for (int k = 0; k < 8; ++k) {
    const double a = -1.75 + 0.5 * k, y = std::sqrt(4.0 - a * a);
    for (const double sign : {1.0, -1.0}) {
      for (const auto& p : pts)
        if (std::fabs(p.offset - 0.5 * k) < 1e-9 && p.point.DistanceTo(P(a, sign * y, 0)) < 1e-6) {
          ++matched;
          worst = std::max(worst, p.point.DistanceTo(P(a, sign * y, 0)));
          break;
        }
    }
  }
  d8test::Check(matched == 16, Msg("each of the 16 expected points is found with its plane offset", worst).c_str());
  const NurbsCurve line = NurbsCurve::FromControlPoints({P(0, 0, 0), P(10, 5, 0)}, 1);
  const auto lp = ContourCurvePoints(line, ON_Plane(ON_3dPoint(1.25, 0, 0), ON_3dVector(1, 0, 0)), 2.5);
  d8test::Check(lp.size() == 4, Msg("four points on the line", double(lp.size())).c_str());
  bool on_line = lp.size() == 4;
  for (size_t i = 0; i < lp.size() && on_line; ++i) on_line = lp[i].point.DistanceTo(P(1.25 + 2.5 * double(i), 0.625 + 1.25 * double(i), 0)) < 1e-6;
  d8test::Check(on_line, "they are (1.25, 0.625), (3.75, 1.875), (6.25, 3.125), (8.75, 4.375)");
  d8test::Check(ContourCurvePoints(line, ON_Plane(ON_3dPoint(0, 0, 3), ON_3dVector(0, 0, 1)), 4.0).empty(), "planes along +z every 4 from z = 3 (z = -1, 3, ...) never meet the line at z = 0");
  bool threw = false;
  try { ContourCurvePoints(line, base, 0.0); } catch (const std::invalid_argument&) { threw = true; }
  d8test::Check(threw, "a non-positive spacing is rejected");
}
