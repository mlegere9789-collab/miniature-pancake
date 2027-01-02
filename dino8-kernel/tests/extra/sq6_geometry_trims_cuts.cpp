// Register rows of the kernel-geometry factory (trims, sections, wrapping and set operations), squad 6 geometry. Every oracle is written in
// the comment above its test before the code under test is looked at: closed-form areas of a trimmed plate, the Bernstein form of a Bezier
// span, circle/sphere/box/cylinder sections worked out by Pythagoras and perimeters, bilinear interpolation of a patch, and
// crossings of lines with a circle.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/boolean.h"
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

// Live face / loop / trim / edge / vertex counts of a Brep, and the box of the end points of the edges of its inner (hole) loops.
struct LiveCounts {
  int faces = 0, loops = 0, outer = 0, inner = 0, trims = 0, edges = 0, vertices = 0;
};
LiveCounts CountLive(const Brep& b) {
  const ON_Brep& r = b.raw();
  LiveCounts c;
  for (int i = 0; i < r.m_F.Count(); ++i) c.faces += r.m_F[i].m_face_index >= 0 ? 1 : 0;
  for (int i = 0; i < r.m_L.Count(); ++i)
    if (r.m_L[i].m_loop_index >= 0) {
      ++c.loops;
      c.outer += r.m_L[i].m_type == ON_BrepLoop::outer ? 1 : 0;
      c.inner += r.m_L[i].m_type == ON_BrepLoop::inner ? 1 : 0;
    }
  for (int i = 0; i < r.m_T.Count(); ++i) c.trims += r.m_T[i].m_trim_index >= 0 ? 1 : 0;
  for (int i = 0; i < r.m_E.Count(); ++i) c.edges += r.m_E[i].m_edge_index >= 0 ? 1 : 0;
  for (int i = 0; i < r.m_V.Count(); ++i) c.vertices += r.m_V[i].m_vertex_index >= 0 ? 1 : 0;
  return c;
}
ON_BoundingBox InnerLoopBox(const Brep& b) {
  const ON_Brep& r = b.raw();
  ON_BoundingBox box;
  for (int i = 0; i < r.m_L.Count(); ++i) {
    if (r.m_L[i].m_loop_index < 0 || r.m_L[i].m_type != ON_BrepLoop::inner) continue;
    for (int t = 0; t < r.m_L[i].TrimCount(); ++t) {
      const ON_BrepEdge* e = r.m_L[i].Trim(t)->Edge();
      if (!e) continue;
      box.Set(e->PointAtStart(), true);
      box.Set(e->PointAtEnd(), true);
    }
  }
  return box;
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
  // H7 hardening. Structure after the call: one face with ONE outer loop, no inner loop, and the 4 trims / 4 edges / 4 vertices of the natural boundary of its surface (a rectangle).
  const LiveCounts after_one = CountLive(one), after_two = CountLive(two), after_clean = CountLive(clean);
  d8test::Check(after_one.faces == 1 && after_one.outer == 1 && after_one.inner == 0 && after_one.trims == 4 && after_one.edges == 4 && after_one.vertices == 4, Msg("H7: after UntrimAll of the one-hole plate: 1 face, 1 outer loop, 4 trims, 4 edges, 4 vertices", after_one.edges).c_str());
  d8test::Check(after_two.faces == 1 && after_two.outer == 1 && after_two.inner == 0 && after_two.trims == 4 && after_two.edges == 4 && after_two.vertices == 4, Msg("H7: after UntrimAll of the two-hole plate: the same four edges", after_two.edges).c_str());
  d8test::Check(after_clean.faces == 1 && after_clean.loops == 1 && after_clean.trims == 4 && after_clean.edges == 4 && after_clean.vertices == 4, "H7: an untrimmed face is left exactly as it was (1 loop, 4 trims, 4 edges, 4 vertices)");
  // Two calls give the same: the second removes nothing.
  d8test::Check(UntrimAll(one) == 0 && UntrimAll(two) == 0 && std::fabs(one.Area() - whole1) < 1e-6 && std::fabs(two.Area() - whole2) < 1e-6, "H7: a second call removes nothing");
  // Every face of a polysurface is untrimmed: two plates side by side are not available as a polysurface here, but a closed box has natural boundaries only: nothing is removed and it stays a solid.
  Brep solid = Brep::BoxWelded(0, 0, 0, 4, 2, 2);
  d8test::Check(UntrimAll(solid) == 0 && solid.raw().IsSolid() && std::fabs(solid.Volume() - 16.0) < 1e-9, "H7: a closed box has nothing to untrim and stays a solid of volume 16");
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
  // H7 hardening. Structure by hand: the octagon plate is 8 trims / 8 edges / 8 vertices on the outer loop plus 4 per hole. Removing one hole leaves outer + 1 inner loop with 12 trims, 12 edges, 12 vertices;
  // removing both leaves the outer loop alone (8); removing only the exterior leaves the two holes on the 4-edge natural boundary: 4 + 8 = 12 each. And the hole that stays is the OTHER one: its edges
  // span the u of the hole that was not selected.
  Brep face_all = plate;
  d8test::Check(face_all.RemoveAllHoleLoops(0) == 2 && face_all.raw().IsValid() && std::fabs(face_all.Area() - kOctagon) < 1e-6 && CountLive(face_all).inner == 0 && CountLive(face_all).edges == 8, "H7: removing the holes of one face removes both and leaves the octagon (8 edges)");
  d8test::Check(a.raw().m_F[0].m_li.Count() == 2 && b.raw().m_F[0].m_li.Count() == 2 && both.raw().m_F[0].m_li.Count() == 1 && outer.raw().m_F[0].m_li.Count() == 3 && plate.raw().m_F[0].m_li.Count() == 3, "H7: the face lists outer + one hole after one removal, the outer alone after both, and three loops after the exterior removal");
  const LiveCounts c0 = CountLive(plate), ca = CountLive(a), cb = CountLive(b), cboth = CountLive(both), cout = CountLive(outer);
  d8test::Check(c0.outer == 1 && c0.inner == 2 && c0.trims == 16 && c0.edges == 16 && c0.vertices == 16, Msg("H7: the plate has 16 trims, edges and vertices", c0.edges).c_str());
  d8test::Check(ca.outer == 1 && ca.inner == 1 && ca.trims == 12 && ca.edges == 12 && ca.vertices == 12 && cb.outer == 1 && cb.inner == 1 && cb.trims == 12 && cb.edges == 12 && cb.vertices == 12, "H7: removing one hole leaves one outer and one inner loop, 12 trims, edges and vertices");
  d8test::Check(cboth.outer == 1 && cboth.inner == 0 && cboth.trims == 8 && cboth.edges == 8 && cboth.vertices == 8, "H7: removing both holes leaves the octagon loop alone (8)");
  d8test::Check(cout.outer == 1 && cout.inner == 2 && cout.trims == 12 && cout.edges == 12 && cout.vertices == 12, "H7: removing the exterior leaves the two holes on the 4-edge natural boundary (12)");
  const ON_BoundingBox kept_after_a = InnerLoopBox(a), kept_after_b = InnerLoopBox(b);
  // Hole A is u in [0.42, 0.47] (x in [4.2, 4.7]) and hole B u in [0.53, 0.58] (x in [5.3, 5.8]) on the 10 x 10 plane: the one that stays is the other.
  d8test::Check(std::fabs(kept_after_a.Min().x - 5.3) < 1e-6 && std::fabs(kept_after_a.Max().x - 5.8) < 1e-6 && std::fabs(kept_after_b.Min().x - 4.2) < 1e-6 && std::fabs(kept_after_b.Max().x - 4.7) < 1e-6,
                Msg("H7: the hole that stays is the unselected one", kept_after_a.Min().x).c_str());
  // The selected loop index is what counts: a loop that is not a hole of the face is refused and nothing changes.
  Brep refuse = plate;
  int outer_loop = -1;
  for (int k = 0; k < face.m_li.Count(); ++k)
    if (plate.raw().m_L[face.m_li[k]].m_type == ON_BrepLoop::outer) outer_loop = face.m_li[k];
  d8test::Check(outer_loop >= 0 && refuse.RemoveHoleLoop(outer_loop) == Result::Failed, "H7: asking to remove the outer loop as a hole is refused");

  d8test::Check(refuse.raw().IsValid() && std::fabs(refuse.Area() - (kOctagon - 1.5)) < 1e-6, "H7: the plate is intact after that request");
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
  d8test::Check(DecomposeCurveToBeziers(NurbsCurve()).empty(), "H7: an invalid (default) curve has no Bezier pieces");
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
  // H7 hardening. The planes are the base plane moved by 0, 1, 2, ... times the spacing: the reported offsets are exactly k * spacing (not a drifting or shifted value), the plane at offset 3 on the
  // box is x = 3.5, and a base plane that faces the other way (normal -x at x = 3.5) numbers the planes the other way.
  const auto offsets_are = [](const auto& sections, const std::vector<double>& want) {
    if (sections.size() != want.size()) return false;
    for (size_t i = 0; i < want.size(); ++i)
      if (std::fabs(sections[i].offset - want[i]) > 1e-12) return false;
    return true;
  };
  d8test::Check(offsets_are(s1, {0, 1, 2, 3, 4, 5}) && offsets_are(s2, {0, 1, 2, 3}) && offsets_are(s2b, {0, 3}), "H7: the section offsets are exactly 0, 1, 2, ... times the spacing (box 3: 0 and 3)");
  const auto flipped = dino8::kernel::ContourBrep(box.raw(), ON_Plane(ON_3dPoint(3.5, 0, 0), ON_3dVector(-1, 0, 0)), 1.0, opt);
  bool flipped_ok = offsets_are(flipped, {0, 1, 2, 3});
  for (const auto& sec : flipped)
    for (const auto& hit : sec.hits)
      for (const Point3d& p : hit.curve.points) flipped_ok = flipped_ok && std::fabs(p.x - (3.5 - sec.offset)) < 1e-6;
  d8test::Check(flipped_ok, "H7: a base plane with the normal -x at x = 3.5 gives sections at x = 3.5, 2.5, 1.5, 0.5 with offsets 0 .. 3");
  // The row's tolerance for the sphere is 0.3 percent of the circle length 2 pi sqrt(9 - d^2) (the polyline is inscribed, so it is a little short): every section within 0.3 percent.
  bool tight = s1.size() == 6;
  for (const auto& sec : s1) {
    const double dd = -2.5 + sec.offset, rr = std::sqrt(9.0 - dd * dd);
    double len = 0.0;
    for (const auto& hit : sec.hits) len += hit.curve.Length();
    tight = tight && std::fabs(len / (2.0 * kPi * rr) - 1.0) < 0.003;
  }
  d8test::Check(tight, "H7: every sphere section length is within 0.3 percent of 2 pi sqrt(9 - d^2)");
  d8test::Check(dino8::kernel::ContourBrep(box.raw(), ON_Plane(ON_3dPoint(0.0, 0, 0), ON_3dVector(1, 0, 0)), -1.0, opt).empty() && dino8::kernel::ContourBrep(box.raw(), ON_Plane(ON_3dPoint(0.0, 0, 0), ON_3dVector(1, 0, 0)), -0.0, opt).empty(), "H7: a negative spacing with a base plane on the box gives no sections");
  d8test::Check(dino8::kernel::ContourBrep(box.raw(), ON_Plane(ON_3dPoint(0.5, 0, 0), ON_3dVector(1, 0, 0)), 0.0, opt).empty() && dino8::kernel::ContourBrep(box.raw(), ON_Plane(ON_3dPoint(0.5, 0, 0), ON_3dVector(1, 0, 0)), -1.0, opt).empty(), "H7: a zero or negative spacing gives no sections");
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
  // H7: a mesh of a single 3-4-5 triangle has ONE border, the closed loop of its three vertices, of length 3 + 4 + 5 = 12 (a loop of three vertices is a loop).
  dino8::kernel::Mesh one_tri;
  one_tri.raw().m_V.Append(ON_3fPoint(0.0f, 0.0f, 0.0f));
  one_tri.raw().m_V.Append(ON_3fPoint(4.0f, 0.0f, 0.0f));
  one_tri.raw().m_V.Append(ON_3fPoint(0.0f, 3.0f, 0.0f));
  ON_MeshFace tface;
  tface.vi[0] = 0; tface.vi[1] = 1; tface.vi[2] = 2; tface.vi[3] = 2;
  one_tri.raw().m_F.Append(tface);
  const auto tri_border = DuplicateBorder(one_tri);
  d8test::Check(tri_border.size() == 1 && tri_border[0].IsClosed() && std::fabs(tri_border[0].LengthToTolerance(1e-9) - 12.0) < 1e-9, "H7: a single triangle has one closed border of length 12");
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

  // H7 hardening. (1) Leaving the rectangle in y, or below zero, is refused as well as leaving it in x; an empty rectangle in y and a zero tolerance are refused.
  d8test::Check(ApplyCurveToSurface(NurbsCurve::FromControlPoints({P(0, 0, 0), P(2, 3, 0)}, 1), xy, 0, 0, 4, 2, patch, unused) == Result::Failed, "H7: a curve leaving the rectangle above in y is refused");
  d8test::Check(ApplyCurveToSurface(NurbsCurve::FromControlPoints({P(1, 1, 0), P(2, -0.5, 0)}, 1), xy, 0, 0, 4, 2, patch, unused) == Result::Failed && ApplyCurveToSurface(NurbsCurve::FromControlPoints({P(1, 1, 0), P(-0.5, 1, 0)}, 1), xy, 0, 0, 4, 2, patch, unused) == Result::Failed, "H7: leaving below zero in y or in x is refused");
  d8test::Check(ApplyCurveToSurface(diagonal, xy, 0, 0, 4, 0, patch, unused) == Result::Failed && ApplyCurveToSurface(diagonal, xy, 0, 0, 4, 2, patch, unused, 0.0) == Result::Failed, "H7: an empty rectangle in y and a zero tolerance are refused");
  // (2) The rectangle need not start at the origin and the reference plane need not be the world plane: the plane with the origin (1,2,3), x axis +Y and y axis -X (normal +Z) reads the
  // world point (X, Y, Z) as plane coordinates (Y - 2, 1 - X). The segment from (1,2,3) to (-1,6,3) is the plane segment (0,0) -> (4,2), so it is wrapped like the diagonal above: S(s, s).
  ON_Plane turned(ON_3dPoint(1, 2, 3), ON_3dVector(0, 1, 0), ON_3dVector(-1, 0, 0));
  NurbsCurve wrapped_turned;
  d8test::Check(ApplyCurveToSurface(NurbsCurve::FromControlPoints({P(1, 2, 3), P(-1, 6, 3)}, 1), turned, 0, 0, 4, 2, patch, wrapped_turned) == Result::Ok, "H7: a curve read in a turned reference plane wraps");
  worst = 0.0;
  for (int i = 0; i <= 50; ++i) worst = std::max(worst, wrapped_turned.ClosestPoint(S(i / 50.0, i / 50.0)).DistanceTo(S(i / 50.0, i / 50.0)));
  d8test::Check(worst < 1e-4, Msg("H7: the segment through the turned plane goes through S(s, s)", worst).c_str());
  // A rectangle that does not start at the origin: x in [2,6], y in [1,3]: the plane point (2,1) is the surface corner S(0,0) and (6,3) is S(1,1): the segment from (2,1,0) to (6,3,0) wraps like the diagonal.
  NurbsCurve wrapped_shifted;
  d8test::Check(ApplyCurveToSurface(NurbsCurve::FromControlPoints({P(2, 1, 0), P(6, 3, 0)}, 1), xy, 2, 1, 6, 3, patch, wrapped_shifted) == Result::Ok, "H7: a rectangle that starts at (2,1) wraps");
  worst = 0.0;
  for (int i = 0; i <= 50; ++i) worst = std::max(worst, wrapped_shifted.ClosestPoint(S(i / 50.0, i / 50.0)).DistanceTo(S(i / 50.0, i / 50.0)));
  d8test::Check(worst < 1e-4, Msg("H7: the shifted rectangle maps (2,1) to S(0,0) and (6,3) to S(1,1)", worst).c_str());
  // A curve that leaves the rectangle by 0.05 only (x up to 4.05) is refused too (the limit is 1e-9, not a tenth of a unit).
  d8test::Check(ApplyCurveToSurface(NurbsCurve::FromControlPoints({P(0, 0, 0), P(4.05, 2, 0)}, 1), xy, 0, 0, 4, 2, patch, unused) == Result::Failed && ApplyCurveToSurface(NurbsCurve::FromControlPoints({P(0, 0, 0), P(4, 2.05, 0)}, 1), xy, 0, 0, 4, 2, patch, unused) == Result::Failed,
                "H7: a curve that leaves the rectangle by 0.05 in x or in y is refused");
  // (3) The ends of the wrapped curve are the images of the ends of the drawn curve.
  d8test::Check(wrapped.PointAt(wrapped.Domain().min).DistanceTo(S(0, 0)) < 1e-6 && wrapped.PointAt(wrapped.Domain().max).DistanceTo(S(1, 1)) < 1e-6, "H7: the wrapped diagonal runs from S(0,0) to S(1,1)");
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

  // H7 hardening. (1) All directions are measured on the net BEFORE any point moves: on the bent net (i, j, i^2) moving (1,1) and (2,1) along U by 1 sends (1,1,1) to (1,1,1) + (2,0,4)/sqrt 20
  // (central difference of (0,1,0) and (2,1,4)) and (2,1,4) to (2,1,4) + (2,0,8)/sqrt 68 (central difference of (1,1,1) and (3,1,9) on the OLD net, not on the moved point).
  NurbsSurface pair = net([](int i, int) { return double(i * i); });
  d8test::Check(MoveSurfaceControlPointsUVN(pair, {{1, 1}, {2, 1}}, 1.0, 0.0, 0.0) == Result::Ok, "H7: two points can be moved at once");
  const Vector3d u1 = Vector3d(2, 0, 4) / std::sqrt(20.0), u2 = Vector3d(2, 0, 8) / std::sqrt(68.0);
  d8test::Check(pair.ControlPointAt(1, 1).DistanceTo(P(1, 1, 1) + u1) < 1e-12 && pair.ControlPointAt(2, 1).DistanceTo(P(2, 1, 4) + u2) < 1e-12, "H7: both points use the directions of the net before the move");
  // (2) V, and all three components at once: on the sloped net (i, j, i): V = (0,1,0), U = (1,0,1)/sqrt 2, N = (-1,0,1)/sqrt 2; du = 1, dv = 2, dn = 3 from (1,2,1) gives
  // (1,2,1) + (1,0,1)/sqrt 2 + (0,2,0) + 3 (-1,0,1)/sqrt 2 = (1 - 2/sqrt 2, 4, 1 + 4/sqrt 2).
  NurbsSurface all3 = net([](int i, int) { return double(i); });
  MoveSurfaceControlPointsUVN(all3, {{1, 2}}, 1.0, 2.0, 3.0);
  d8test::Check(all3.ControlPointAt(1, 2).DistanceTo(P(1.0 - 2.0 * r, 4.0, 1.0 + 4.0 * r)) < 1e-12, "H7: du = 1, dv = 2, dn = 3 together from (1,2,1) give (1 - sqrt 2, 4, 1 + 2 sqrt 2)");
  // V at the far edge is one-sided: control point (1,3) of the net (i, j, 0.5 j) has V = (0,1,0.5)/sqrt 1.25.
  NurbsSurface far_edge = net([](int, int j) { return 0.5 * double(j); });
  MoveSurfaceControlPointsUVN(far_edge, {{1, 3}}, 0.0, 1.0, 0.0);
  d8test::Check(far_edge.ControlPointAt(1, 3).DistanceTo(P(1, 3, 1.5) + Vector3d(0, 1, 0.5) / std::sqrt(1.25)) < 1e-12, "H7: at the far edge V is the one-sided difference");
  // (3) Argument handling: an empty list changes nothing and reports it; every index bound is checked (4 is out of a 4 x 4 net, -1 too, in i and in j) and a failure leaves the surface untouched.
  NurbsSurface guard = net([](int, int) { return 0.0; });
  d8test::Check(MoveSurfaceControlPointsUVN(guard, {}, 1, 1, 1) == Result::NoOpAlreadySatisfied, "H7: an empty list is a no-op");
  int refused = 0;
  for (const std::pair<int, int> ij : std::vector<std::pair<int, int>>{{4, 0}, {0, 4}, {-1, 0}, {0, -1}}) refused += MoveSurfaceControlPointsUVN(guard, {ij}, 1, 1, 1) == Result::Failed ? 1 : 0;
  d8test::Check(refused == 4 && guard.ControlPointAt(1, 1).DistanceTo(P(1, 1, 0)) == 0.0 && guard.ControlPointAt(0, 0).DistanceTo(P(0, 0, 0)) == 0.0, "H7: an index of 4 or -1 in i or j is refused and nothing moves");
  // A bad point after a good one: the whole call fails and the good point does not move either.
  d8test::Check(MoveSurfaceControlPointsUVN(guard, {{1, 1}, {9, 9}}, 1, 1, 1) == Result::Failed && guard.ControlPointAt(1, 1).DistanceTo(P(1, 1, 0)) == 0.0, "H7: a bad index anywhere fails the call before anything moves");
  // (4) A rational net keeps its weights and moves the Euclidean control point.
  NurbsSurface weighted = net([](int, int) { return 0.0; });
  weighted.SetWeightKeepingPositionAt(1, 1, 2.0);
  d8test::Check(MoveSurfaceControlPointsUVN(weighted, {{1, 1}}, 0.3, -0.2, 0.5) == Result::Ok && weighted.ControlPointAt(1, 1).DistanceTo(P(1.3, 0.8, 0.5)) < 1e-12 && std::fabs(weighted.WeightAt(1, 1) - 2.0) < 1e-15, "H7: a weighted control point moves by the same vector and keeps its weight");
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
  // H7 hardening. Where the rectangle is: the section of the box with x = 1.5 is the square y in [0,2], z in [0,2]; the rectangle covers it exactly (no margin) or grows by 0.5 on every side.
  const ON_BoundingBox r0 = CutPlane(box, x15).raw().BoundingBox(), r1 = CutPlane(box, x15, 0.5).raw().BoundingBox();
  d8test::Check(std::fabs(r0.Min().x - 1.5) < 1e-9 && std::fabs(r0.Max().x - 1.5) < 1e-9 && std::fabs(r0.Min().y) < 1e-6 && std::fabs(r0.Max().y - 2.0) < 1e-6 && std::fabs(r0.Min().z) < 1e-6 && std::fabs(r0.Max().z - 2.0) < 1e-6, "H7: with no margin the rectangle is exactly y in [0,2], z in [0,2] at x = 1.5");
  d8test::Check(std::fabs(r1.Min().y + 0.5) < 1e-6 && std::fabs(r1.Max().y - 2.5) < 1e-6 && std::fabs(r1.Min().z + 0.5) < 1e-6 && std::fabs(r1.Max().z - 2.5) < 1e-6, "H7: with margin 0.5 it is y in [-0.5, 2.5], z in [-0.5, 2.5]");
  // A plane that cuts only a corner region: z = 1 through the sphere gives a rectangle centred on the axis (bounding box symmetric about x = 0 and y = 0), and a plane offset from the origin keeps its position.
  const ON_BoundingBox rs = cut.raw().BoundingBox();
  d8test::Check(std::fabs(rs.Min().x + std::sqrt(8.0)) < 2e-3 && std::fabs(rs.Max().x - std::sqrt(8.0)) < 2e-3 && std::fabs(rs.Min().y + std::sqrt(8.0)) < 2e-3 && std::fabs(rs.Max().y - std::sqrt(8.0)) < 2e-3, "H7: the sphere section at z = 1 is bounded by +-sqrt 8 in x and y");
  // A section that is not a square: the box cut by y = 1 is the rectangle x in [0,4] (4 long) and z in [0,2] (2 high), so its cutting rectangle spans exactly x in [0,4], z in [0,2] at y = 1 (a swap of the
  // plane's own axes would give a 2 x 4 rectangle on the other side), and with margin 0.5 x in [-0.5, 4.5], z in [-0.5, 2.5].
  const ON_Plane y1(ON_3dPoint(0, 1, 0), ON_3dVector(0, 1, 0));
  const ON_BoundingBox ry = CutPlane(box, y1).raw().BoundingBox(), rym = CutPlane(box, y1, 0.5).raw().BoundingBox();
  d8test::Check(std::fabs(ry.Min().x) < 1e-6 && std::fabs(ry.Max().x - 4.0) < 1e-6 && std::fabs(ry.Min().z) < 1e-6 && std::fabs(ry.Max().z - 2.0) < 1e-6 && std::fabs(ry.Min().y - 1.0) < 1e-9 && std::fabs(ry.Max().y - 1.0) < 1e-9, "H7: the section of the box at y = 1 gets the rectangle x in [0,4], z in [0,2]");
  d8test::Check(std::fabs(rym.Min().x + 0.5) < 1e-6 && std::fabs(rym.Max().x - 4.5) < 1e-6 && std::fabs(rym.Min().z + 0.5) < 1e-6 && std::fabs(rym.Max().z - 2.5) < 1e-6 && std::fabs(CutPlane(box, y1, 0.5).Area() - 5.0 * 3.0) < 1e-6, "H7: with margin 0.5 it is 5 x 3 = 15");
  // A section whose plane coordinates are all negative: the box [-5,-1]^3 cut by x = -3 is the square y in [-5,-1], z in [-5,-1] (area 16), and the rectangle covers exactly it (not the part up to 0).
  const Brep neg_box = Brep::Box(-5, -5, -5, -1, -1, -1);
  const Brep neg_cut = CutPlane(neg_box, ON_Plane(ON_3dPoint(-3, 0, 0), ON_3dVector(1, 0, 0)));
  const ON_BoundingBox nb = neg_cut.raw().BoundingBox();
  d8test::Check(std::fabs(neg_cut.Area() - 16.0) < 1e-6 && std::fabs(nb.Min().y + 5.0) < 1e-6 && std::fabs(nb.Max().y + 1.0) < 1e-6 && std::fabs(nb.Min().z + 5.0) < 1e-6 && std::fabs(nb.Max().z + 1.0) < 1e-6, Msg("H7: the section of a box at negative coordinates gets exactly its own 4 x 4 rectangle", neg_cut.Area() - 16.0).c_str());
  const ON_Plane x3(ON_3dPoint(3, 0, 0), ON_3dVector(1, 0, 0));
  const ON_BoundingBox r3 = CutPlane(box, x3, 0.25).raw().BoundingBox();
  d8test::Check(std::fabs(r3.Min().x - 3.0) < 1e-9 && std::fabs(r3.Max().x - 3.0) < 1e-9 && std::fabs(CutPlane(box, x3, 0.25).Area() - 2.5 * 2.5) < 1e-6, "H7: a cutting plane at x = 3 keeps its position and sizes the rectangle 2.5 x 2.5 with margin 0.25");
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

  // H7 hardening. (1) Where the section is, not only how long: every point of the box section lies on the plane x + y = 3 (to 1e-6, the row says 1e-4) and on the surface of the box (some coordinate at
  // 0 or 4 for x, 0 or 2 for y or z, all inside the box), and the four corners (3,0,0), (3,0,2), (1,2,2), (1,2,0) of the rectangle (the plane meets y = 0 at x = 3 and y = 2 at x = 1) are on the curve.
  double off_plane = 0.0, off_box = 0.0;
  bool corners[4] = {false, false, false, false};
  const Point3d rect[4] = {P(3, 0, 0), P(3, 0, 2), P(1, 2, 2), P(1, 2, 0)};
  for (const auto& sec : c2) {
    for (int i = 0; i <= 400; ++i) {
      const Point3d p = sec.curve.PointAt(At(sec.curve, i / 400.0));
      off_plane = std::max(off_plane, std::fabs(p.x + p.y - 3.0));
      const double inside = std::max({-p.x, p.x - 4.0, -p.y, p.y - 2.0, -p.z, p.z - 2.0});
      const double to_surface = std::min({std::fabs(p.x), std::fabs(p.x - 4.0), std::fabs(p.y), std::fabs(p.y - 2.0), std::fabs(p.z), std::fabs(p.z - 2.0)});
      off_box = std::max(off_box, std::max(inside, to_surface));
    }
    for (int k = 0; k < 4; ++k) corners[k] = corners[k] || sec.curve.ClosestPoint(rect[k]).DistanceTo(rect[k]) < 1e-4;
  }
  d8test::Check(off_plane < 1e-6 && off_box < 1e-6, Msg("H7: every box section point lies on the plane x + y = 3 and on the surface of the box", std::max(off_plane, off_box)).c_str());
  d8test::Check(corners[0] && corners[1] && corners[2] && corners[3], "H7: the corners (3,0,0), (3,0,2), (1,2,2) and (1,2,0) of the box section are on the curve");
  // The patch section is the segment from (2,0,0) to (2,4,0) (its ends are those points) lying in the plane x = 2.
  bool ends_ok = c3.size() == 1;
  if (ends_ok) {
    const Point3d s0 = c3[0].curve.PointAt(c3[0].curve.Domain().min), s1 = c3[0].curve.PointAt(c3[0].curve.Domain().max);
    ends_ok = (s0.DistanceTo(P(2, 0, 0)) < 1e-6 && s1.DistanceTo(P(2, 4, 0)) < 1e-6) || (s0.DistanceTo(P(2, 4, 0)) < 1e-6 && s1.DistanceTo(P(2, 0, 0)) < 1e-6);
  }
  d8test::Check(ends_ok, "H7: the flat patch section runs from (2,0,0) to (2,4,0)");
  // (1b) The welded box (shared straight edges): the same oblique plane gives the same rectangle, now exactly: on the plane and on the box to 1e-9, with its four corners, perimeter 2 (2 sqrt 2 + 2).
  const Brep wbox = Brep::BoxWelded(0, 0, 0, 4, 2, 2);
  const auto cw = dino8::kernel::SectionBrepByPlaneJoined(wbox.raw(), ON_Plane(ON_3dPoint(2, 1, 1), ON_3dVector(1, 1, 0)), opt);
  double w_plane = 0.0, w_perimeter = 0.0;
  bool w_corners[4] = {false, false, false, false};
  for (const auto& sec : cw) {
    w_perimeter += sec.curve.LengthToTolerance(1e-9);
    for (int i = 0; i <= 400; ++i) {
      const Point3d p = sec.curve.PointAt(At(sec.curve, i / 400.0));
      w_plane = std::max(w_plane, std::fabs(p.x + p.y - 3.0));
    }
    for (int k = 0; k < 4; ++k) w_corners[k] = w_corners[k] || sec.curve.ClosestPoint(rect[k]).DistanceTo(rect[k]) < 1e-9;
  }
  d8test::Check(!cw.empty() && w_plane < 1e-9 && std::fabs(w_perimeter - 2.0 * (2.0 * std::sqrt(2.0) + 2.0)) < 1e-9 && w_corners[0] && w_corners[1] && w_corners[2] && w_corners[3],
                Msg("H7: the welded box is cut exactly: on the plane x + y = 3 to 1e-9, perimeter 2 (2 sqrt 2 + 2) and the four corners", w_perimeter - 2.0 * (2.0 * std::sqrt(2.0) + 2.0)).c_str());
  // (1c) A solid with a through hole: the cube [0,10]^3 minus the square prism [4,6] x [4,6] x [-1,11] (a Boolean difference, whose top and bottom faces carry the hole as a stitched loop). The plane x = 5 runs through
  // the hole and cuts the block in two rectangles y in [0,4] and y in [6,10], each 10 high: two closed curves of perimeter 2 (4 + 10) = 28 each, 56 in all, all points on the plane x = 5.
  const Brep holed = dino8::kernel::BooleanCombinePlanar(Brep::BoxWelded(0, 0, 0, 10, 10, 10), Brep::BoxWelded(4, 4, -1, 6, 6, 11), dino8::kernel::BooleanOp::Difference);
  const auto ch = dino8::kernel::SectionBrepByPlaneJoined(holed.raw(), ON_Plane(ON_3dPoint(5, 5, 5), ON_3dVector(1, 0, 0)), opt);
  double h_perimeter = 0.0, h_plane = 0.0;
  int h_closed = 0;
  for (const auto& sec : ch) {
    h_perimeter += sec.curve.LengthToTolerance(1e-9);
    h_closed += sec.closed ? 1 : 0;
    for (int i = 0; i <= 200; ++i) h_plane = std::max(h_plane, std::fabs(sec.curve.PointAt(At(sec.curve, i / 200.0)).x - 5.0));
  }
  d8test::Check(ch.size() == 2 && h_closed == 2 && std::fabs(h_perimeter - 56.0) < 1e-6 && h_plane < 1e-9, Msg("H7: the plane through the hole of a block gives two closed rectangles, perimeter 28 each", h_perimeter - 56.0).c_str());
  d8test::Check(cw.size() == 1 && cw[0].closed, "H7: the welded box is cut in ONE closed curve");
  // (2) A plane through an end point of a curve meets it there: the segment (1,0,0)-(3,0,0) and (0,0,0)-(2,0,0) with the plane x = 1 (the start, and the middle at a sample) give one point each, (1,0,0); the
  // end point (3,0,0) on the plane x = 3 counts as well.
  const NurbsCurve seg_a = NurbsCurve::FromControlPoints({P(1, 0, 0), P(3, 0, 0)}, 1), seg_b = NurbsCurve::FromControlPoints({P(0, 0, 0), P(2, 0, 0)}, 1);
  const auto at_start = dino8::kernel::IntersectCurvePlane(seg_a.raw(), x1, opt);
  const auto at_mid = dino8::kernel::IntersectCurvePlane(seg_b.raw(), x1, opt);
  const auto at_end = dino8::kernel::IntersectCurvePlane(seg_a.raw(), ON_Plane(ON_3dPoint(3, 0, 0), ON_3dVector(1, 0, 0)), opt);
  d8test::Check(at_start.size() == 1 && at_start[0].point.DistanceTo(P(1, 0, 0)) < 1e-6 && at_mid.size() == 1 && at_mid[0].point.DistanceTo(P(1, 0, 0)) < 1e-6 && at_end.size() == 1 && at_end[0].point.DistanceTo(P(3, 0, 0)) < 1e-6,
                "H7: a plane through the start, the middle (a sample) or the end of a segment gives exactly one point");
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
  // H7: the list is exactly in the order of want[] (a index, b index, then the parameter along the curve of A): position by position, each crossing has its pair and its point, and the reported
  // parameters are the parameters of that point on each curve.
  bool exact_order = hits.size() == 6;
  for (size_t i = 0; i < hits.size() && exact_order; ++i)
    exact_order = hits[i].a_index == want[i].ia && hits[i].b_index == want[i].ib && hits[i].point.DistanceTo(P(want[i].x, want[i].y, 0)) < 1e-5;
  d8test::Check(exact_order, "H7: crossings come out in the order (0,0) x = -1, (0,0) x = 1, (0,1), (1,0) x = -0.8, (1,0) x = 0.8, (1,1)");
  bool params = hits.size() == 6;
  for (size_t i = 0; i < hits.size() && params; ++i)
    params = a[static_cast<size_t>(hits[i].a_index)].PointAt(hits[i].ta).DistanceTo(hits[i].point) < 1e-5 && b[static_cast<size_t>(hits[i].b_index)].PointAt(hits[i].tb).DistanceTo(hits[i].point) < 1e-5;
  d8test::Check(params, "H7: ta is the parameter on the curve of the first set and tb the one on the second set");
  d8test::Check(IntersectTwoSets(b, a).size() == 6 && IntersectTwoSets(b, a)[0].a_index == 0 && IntersectTwoSets(b, a)[0].b_index == 0, "H7: swapping the sets gives the same six crossings with the roles of the indices exchanged");
  std::vector<NurbsCurve> far_set = {NurbsCurve::FromControlPoints({P(5, 5, 0), P(6, 5, 0)}, 1)};
  d8test::Check(IntersectTwoSets(a, far_set).empty(), "H7: sets whose curves do not meet give no crossing");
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
  // H7: a triangle (three points) is a legal outline: a triangular hole of area 0.5.
  Brep tri_plate = OctagonPlate({});
  d8test::Check(PlaceHole(tri_plate, 0, {P(4.5, 4.5, 5), P(5.5, 4.5, 5), P(5.5, 5.5, 5)}, Vector3d(0, 0, -1)) == Result::Ok && std::fabs(tri_plate.Area() - (kOctagon - 0.5)) < 1e-6, "H7: three points make a triangular hole of area 0.5");
  bool threw = false;
  try { PlaceHole(keep, 3, square, Vector3d(0, 0, -1)); } catch (const std::out_of_range&) { threw = true; }
  d8test::Check(threw, "a face index out of range is rejected");

  // H7 hardening. (1) Where the hole is, not only its area: an asymmetric 1.2 x 0.5 outline at x in [4.2, 5.4], y in [4.0, 4.5] (height 7) projected straight down punches the hole at
  // exactly that x and y (a swap of x and y, or a shift, would move or reshape it); obliquely along (0.1, 0, -1) from height 7 the hole is shifted by +0.7 in x.
  const std::vector<Point3d> slab = {P(4.2, 4.0, 7), P(5.4, 4.0, 7), P(5.4, 4.5, 7), P(4.2, 4.5, 7)};
  Brep down = OctagonPlate({});
  d8test::Check(PlaceHole(down, 0, slab, Vector3d(0, 0, -1)) == Result::Ok && std::fabs(down.Area() - (kOctagon - 0.6)) < 1e-6, "H7: the 1.2 x 0.5 hole removes the area 0.6");
  const ON_BoundingBox hb = InnerLoopBox(down);
  d8test::Check(std::fabs(hb.Min().x - 4.2) < 1e-6 && std::fabs(hb.Max().x - 5.4) < 1e-6 && std::fabs(hb.Min().y - 4.0) < 1e-6 && std::fabs(hb.Max().y - 4.5) < 1e-6 && std::fabs(hb.Min().z) < 1e-9 && std::fabs(hb.Max().z) < 1e-9, Msg("H7: the hole is exactly x in [4.2, 5.4], y in [4, 4.5] in the plane z = 0", hb.Min().x).c_str());
  Brep slanted = OctagonPlate({});
  d8test::Check(PlaceHole(slanted, 0, slab, Vector3d(0.1, 0, -1)) == Result::Ok, "H7: the oblique projection places the slab hole");
  const ON_BoundingBox sb = InnerLoopBox(slanted);
  d8test::Check(std::fabs(sb.Min().x - 4.9) < 1e-6 && std::fabs(sb.Max().x - 6.1) < 1e-6 && std::fabs(sb.Min().y - 4.0) < 1e-6 && std::fabs(sb.Max().y - 4.5) < 1e-6, Msg("H7: along (0.1, 0, -1) from z = 7 the hole shifts by 0.7 in x and not in y", sb.Min().x).c_str());
  Brep upward = OctagonPlate({});
  d8test::Check(PlaceHole(upward, 0, {P(4.5, 4.5, -3), P(5.5, 4.5, -3), P(5.5, 5.5, -3), P(4.5, 5.5, -3)}, Vector3d(0, 0, 1)) == Result::Ok && std::fabs(upward.Area() - (kOctagon - 1.0)) < 1e-6, "H7: an outline below the plate projects up along +z just as well");
  // (2) A closed polyline with its first point repeated at the end is the same outline; a repeated point inside the list, an outline that is only partly inside the plate and an outline that
  // crosses an existing hole are refused and leave the plate as it was.
  Brep closed_outline = OctagonPlate({});
  std::vector<Point3d> repeated = square;
  repeated.push_back(square.front());
  d8test::Check(PlaceHole(closed_outline, 0, repeated, Vector3d(0, 0, -1)) == Result::Ok && std::fabs(closed_outline.Area() - (kOctagon - 1.0)) < 1e-6, "H7: a repeated first point at the end closes the outline");
  Brep guard = OctagonPlate({});
  const std::vector<Point3d> stutter = {P(4.5, 4.5, 5), P(5.5, 4.5, 5), P(5.5, 4.5, 5), P(5.5, 5.5, 5), P(4.5, 5.5, 5)};
  d8test::Check(PlaceHole(guard, 0, stutter, Vector3d(0, 0, -1)) == Result::Failed && std::fabs(guard.Area() - kOctagon) < 1e-6, "H7: a repeated point inside the outline is refused");
  d8test::Check(PlaceHole(guard, 0, {P(6.5, 4.5, 5), P(7.5, 4.5, 5), P(7.5, 5.5, 5), P(6.5, 5.5, 5)}, Vector3d(0, 0, -1)) == Result::Failed && std::fabs(guard.Area() - kOctagon) < 1e-6 && guard.raw().IsValid(), "H7: an outline that sticks out of the octagon is refused and the plate is unchanged");
  d8test::Check(PlaceHole(guard, 0, square, Vector3d(0, 0, -1)) == Result::Ok && PlaceHole(guard, 0, {P(5.2, 4.8, 5), P(6.2, 4.8, 5), P(6.2, 5.8, 5), P(5.2, 5.8, 5)}, Vector3d(0, 0, -1)) == Result::Failed && std::fabs(guard.Area() - (kOctagon - 1.0)) < 1e-6,
                "H7: an outline that overlaps an existing hole is refused and the first hole stays");
  // (3) A plane that is not z = 0: a plate in the plane z = 2 and a plate in the plane z = x / 5. Straight down onto z = 2 the area is the same; onto the tilted plane (x, y, x / 5) the hole of
  // footprint 1 has the area sqrt(1 + 0.04) (a projection along z of a planar region of area A has the area A / cos(tilt) = A sqrt(1.04)) and the plate area is (8 sqrt 2 - 1) sqrt 1.04.
  const auto plate_in = [](const Point3d& c00, const Point3d& c01, const Point3d& c10, const Point3d& c11) {
    NurbsSurface plane = NurbsSurface::FromControlGrid({c00, c01, c10, c11}, 2, 2, 1, 1);
    std::vector<Point2d> octagon;
    for (int k = 0; k < 8; ++k) octagon.push_back(Point2d(0.5 + 0.2 * std::cos(k * kPi / 4.0), 0.5 + 0.2 * std::sin(k * kPi / 4.0)));
    return Brep::TrimmedPlanarFaceWelded(plane, octagon, {});
  };
  Brep high = plate_in(P(0, 0, 2), P(0, 10, 2), P(10, 0, 2), P(10, 10, 2));
  d8test::Check(PlaceHole(high, 0, square, Vector3d(0, 0, -1)) == Result::Ok && std::fabs(high.Area() - (kOctagon - 1.0)) < 1e-6 && std::fabs(InnerLoopBox(high).Min().z - 2.0) < 1e-9 && std::fabs(InnerLoopBox(high).Max().z - 2.0) < 1e-9, "H7: on the plate at z = 2 the hole lies in the plane z = 2");
  const double tilt = std::sqrt(1.04);
  Brep tilted = plate_in(P(0, 0, 0), P(0, 10, 0), P(10, 0, 2), P(10, 10, 2));
  d8test::Check(std::fabs(tilted.Area() - kOctagon * tilt) < 1e-6, "H7: the tilted plate has the area 8 sqrt 2 sqrt 1.04");
  d8test::Check(PlaceHole(tilted, 0, {P(4.5, 4.5, 20), P(5.5, 4.5, 20), P(5.5, 5.5, 20), P(4.5, 5.5, 20)}, Vector3d(0, 0, -1)) == Result::Ok && std::fabs(tilted.Area() - (kOctagon - 1.0) * tilt) < 1e-6 && tilted.raw().IsValid(), Msg("H7: a straight-down hole of footprint 1 in the tilted plate removes sqrt 1.04", tilted.Area() - (kOctagon - 1.0) * tilt).c_str());
  const ON_BoundingBox tb = InnerLoopBox(tilted);
  d8test::Check(std::fabs(tb.Min().x - 4.5) < 1e-6 && std::fabs(tb.Max().x - 5.5) < 1e-6 && std::fabs(tb.Min().z - 0.9) < 1e-6 && std::fabs(tb.Max().z - 1.1) < 1e-6, "H7: the tilted hole is at x in [4.5, 5.5] and z = x / 5 in [0.9, 1.1]");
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

  // H7 hardening. (1) Order: by plane offset, and within a plane by curve parameter: the circle starts at (2,0) and runs counter-clockwise, so on each plane the point with y > 0 (angle below pi)
  // comes before the one with y < 0.
  bool ordered = pts.size() == 16;
  for (size_t i = 0; i + 1 < pts.size() && ordered; ++i) ordered = pts[i].offset <= pts[i + 1].offset + 1e-12 && (pts[i].offset < pts[i + 1].offset - 1e-12 || pts[i].t < pts[i + 1].t);
  for (size_t k = 0; k + 1 < pts.size() && ordered; k += 2) ordered = pts[k].point.y > 0.0 && pts[k + 1].point.y < 0.0 && std::fabs(pts[k].offset - 0.5 * double(k / 2)) < 1e-9;
  d8test::Check(ordered, "H7: points are ordered by plane offset 0, 0.5, ... and on each plane by the curve parameter (y > 0 before y < 0)");
  // (2) A plane that touches an end point counts: the line (0,0,0)-(10,5,0) from the base x = 0 with the spacing 2.5 has the planes x = 0, 2.5, 5, 7.5, 10 and five points, both ends included.
  const auto ends = ContourCurvePoints(line, ON_Plane(ON_3dPoint(0, 0, 0), ON_3dVector(1, 0, 0)), 2.5);
  bool end_ok = ends.size() == 5;
  for (size_t i = 0; i < ends.size() && end_ok; ++i) end_ok = ends[i].point.DistanceTo(P(2.5 * double(i), 1.25 * double(i), 0)) < 1e-6 && std::fabs(ends[i].offset - 2.5 * double(i)) < 1e-9;
  d8test::Check(end_ok, "H7: planes through the two end points count: five points (0,0) (2.5,1.25) (5,2.5) (7.5,3.75) (10,5)");
  // (3) The curve parameter reported with a point is the parameter of that point on the curve; a plane normal pointing the other way numbers the planes the other way.
  bool param_ok = true;
  for (const auto& hit : pts) param_ok = param_ok && circle.PointAt(hit.t).DistanceTo(hit.point) < 1e-6;
  const auto reversed = ContourCurvePoints(line, ON_Plane(ON_3dPoint(10, 0, 0), ON_3dVector(-1, 0, 0)), 2.5);
  bool rev_ok = reversed.size() == 5;
  for (size_t i = 0; i < reversed.size() && rev_ok; ++i) rev_ok = std::fabs(reversed[i].point.x - (10.0 - 2.5 * double(i))) < 1e-6 && std::fabs(reversed[i].offset - 2.5 * double(i)) < 1e-9;
  d8test::Check(param_ok && rev_ok, "H7: each point carries its curve parameter, and the base normal -x at x = 10 gives x = 10, 7.5, ... with offsets 0, 2.5, ...");
  bool nan_threw = false, tol_threw = false;
  try { ContourCurvePoints(line, base, std::nan("")); } catch (const std::invalid_argument&) { nan_threw = true; }
  try { ContourCurvePoints(line, base, 1.0, 0.0); } catch (const std::invalid_argument&) { tol_threw = true; }
  d8test::Check(nan_threw && tol_threw, "H7: a NaN spacing and a zero tolerance are rejected");
}

// SURF-0008 ConvertToBeziers (rational, multi-knot surface; unclamped and polyline curves): "Convert a NURBS curve or surface into Bezier spans without changing its shape." Oracle: the surface with the 7 x 4
// control net of degree 3 x 2, three weights different from 1 and the knots u = (0,0,0,1,1,3,4,4,4) (the knot 1 doubled, spans [0,1] [1,3] [3,4]) and v = (0,0,1,2,2) (spans [0,1] [1,2]) falls into 3 x 2 = 6
// single-span 4 x 3 patches, vi outer / ui inner, each on its own span. A patch is the rational Bernstein tensor S = sum B3_i(s) B2_j(t) w_ij P_ij / sum B3_i(s) B2_j(t) w_ij with B3 = ((1-s)^3, 3 s (1-s)^2, 3 s^2 (1-s), s^3) and
// B2 = ((1-t)^2, 2 t (1-t), t^2) written out here; it equals the original surface at the same parameters (1e-9). A single-span surface is already a Bezier patch (nothing to do). For curves: a polyline of four
// segments gives four two-point pieces, each the straight chord (1 - s) P0 + s P1 (1e-12) and chained end to start, and an UNCLAMPED uniform cubic B-spline with knots 0 .. 8 (domain [2,6], 7 control points) gives 4
// cubic pieces on [2,3] [3,4] [4,5] [5,6] that equal the curve (1e-12).
D8_EXTRA_TEST(Sq6GeoConvertSurfaceToBeziersKeepsRationalMultiKnotSurfacesAndUnclampedCurves) {
  using dino8::kernel::DecomposeCurveToBeziers;
  std::vector<Point3d> grid;
  for (int i = 0; i < 7; ++i)
    for (int j = 0; j < 4; ++j) grid.push_back(P(i, j, double((i * j) % 3) + 0.3 * i - 0.2 * j + double((i + j) % 2)));
  NurbsSurface surf = NurbsSurface::FromControlGrid(grid, 7, 4, 3, 2);
  surf.SetWeightKeepingPositionAt(2, 1, 2.0);
  surf.SetWeightKeepingPositionAt(3, 2, 0.5);
  surf.SetWeightKeepingPositionAt(5, 3, 1.5);
  const double uk[9] = {0, 0, 0, 1, 1, 3, 4, 4, 4}, vk[5] = {0, 0, 1, 2, 2};
  for (int i = 0; i < 9; ++i) surf.raw().SetKnot(0, i, uk[i]);
  for (int i = 0; i < 5; ++i) surf.raw().SetKnot(1, i, vk[i]);
  std::vector<NurbsSurface> patches;
  d8test::Check(surf.DecomposeToBeziers(patches) == Result::Ok && patches.size() == 6, "H7: the multi-span rational surface gives 3 x 2 = 6 patches and reports a change");
  const double spans_u[3][2] = {{0, 1}, {1, 3}, {3, 4}}, spans_v[2][2] = {{0, 1}, {1, 2}};
  double bern = 0.0, orig = 0.0, dom = 0.0;
  bool shapes = patches.size() == 6;
  for (size_t k = 0; k < patches.size() && shapes; ++k) {
    const NurbsSurface& pt = patches[k];
    const size_t ui = k % 3, vi = k / 3;
    shapes = shapes && pt.DegreeU() == 3 && pt.DegreeV() == 2 && pt.CVCountU() == 4 && pt.CVCountV() == 3;
    dom = std::max(dom, std::fabs(pt.Domain(0).min - spans_u[ui][0]) + std::fabs(pt.Domain(0).max - spans_u[ui][1]) + std::fabs(pt.Domain(1).min - spans_v[vi][0]) + std::fabs(pt.Domain(1).max - spans_v[vi][1]));
    for (int a = 0; a <= 4; ++a)
      for (int b = 0; b <= 4; ++b) {
        const double sv = a / 4.0, tv = b / 4.0;
        const double bu[4] = {(1 - sv) * (1 - sv) * (1 - sv), 3 * sv * (1 - sv) * (1 - sv), 3 * sv * sv * (1 - sv), sv * sv * sv};
        const double bv[3] = {(1 - tv) * (1 - tv), 2 * tv * (1 - tv), tv * tv};
        Vector3d num(0, 0, 0);
        double den = 0.0;
        for (int i = 0; i < 4; ++i)
          for (int j = 0; j < 3; ++j) {
            const double wgt = bu[i] * bv[j] * pt.WeightAt(i, j);
            num += wgt * Vector3d(pt.ControlPointAt(i, j));
            den += wgt;
          }
        const Point3d q(num.x / den, num.y / den, num.z / den);
        const double uu = spans_u[ui][0] + sv * (spans_u[ui][1] - spans_u[ui][0]), vv = spans_v[vi][0] + tv * (spans_v[vi][1] - spans_v[vi][0]);
        bern = std::max(bern, q.DistanceTo(pt.PointAt(uu, vv)));
        orig = std::max(orig, surf.PointAt(uu, vv).DistanceTo(pt.PointAt(uu, vv)));
      }
  }
  d8test::Check(shapes && dom < 1e-12, Msg("H7: every patch is 4 x 3 of degree 3 x 2 on its own span (u spans [0,1] [1,3] [3,4], v spans [0,1] [1,2])", dom).c_str());
  d8test::Check(bern < 1e-9 && orig < 1e-9, Msg("H7: every patch equals its rational Bernstein form and the original surface", std::max(bern, orig)).c_str());
  NurbsSurface single = NurbsSurface::FromControlGrid({P(0, 0, 0), P(0, 1, 1), P(0, 2, 0), P(1, 0, 1), P(1, 1, 3), P(1, 2, 0), P(2, 0, 0), P(2, 1, 1), P(2, 2, 2)}, 3, 3, 2, 2);
  std::vector<NurbsSurface> one;
  d8test::Check(single.DecomposeToBeziers(one) == Result::NoOpAlreadySatisfied && one.size() == 1 && one[0].PointAt(0.5, 0.5).DistanceTo(single.PointAt(0.5, 0.5)) < 1e-12 && one[0].CVCountU() == 3 && one[0].CVCountV() == 3, "H7: a single-span surface is already a Bezier patch: no change reported, one equal patch");
  // Curves.
  const auto segs = DecomposeCurveToBeziers(NurbsCurve::FromControlPoints({P(0, 0, 0), P(1, 1, 0), P(2, 0, 0), P(3, 1, 0), P(4, 0, 0)}, 1));
  const Point3d corners[5] = {P(0, 0, 0), P(1, 1, 0), P(2, 0, 0), P(3, 1, 0), P(4, 0, 0)};
  double chord = 0.0, chain = 0.0;
  for (size_t k = 0; k < segs.size(); ++k) {
    for (int i = 0; i <= 10; ++i) {
      const double sv = i / 10.0;
      const Point3d want = corners[k] + sv * (corners[k + 1] - corners[k]);
      chord = std::max(chord, segs[k].PointAt(segs[k].Domain().min + sv * (segs[k].Domain().max - segs[k].Domain().min)).DistanceTo(want));
    }
    if (k + 1 < segs.size()) chain = std::max(chain, segs[k].PointAt(segs[k].Domain().max).DistanceTo(segs[k + 1].PointAt(segs[k + 1].Domain().min)));
  }
  d8test::Check(segs.size() == 4 && chord < 1e-12 && chain < 1e-12, Msg("H7: the four polyline pieces are the straight chords and chain end to start", chord).c_str());
  // A rational curve keeps its homogeneous coordinates exactly: the circle with every homogeneous coordinate doubled (the same circle, end weights 2) gives four rational quadratic pieces whose end weights are
  // 2 and middle weights 2 * sqrt(2)/2 = sqrt 2, still on the circle.
  ON_NurbsCurve doubled;
  ON_ArcCurve(ON_Circle(ON_Plane::World_xy, 2.5)).GetNurbForm(doubled);
  for (int i = 0; i < doubled.CVCount(); ++i)
    for (int k = 0; k < doubled.CVSize(); ++k) doubled.CV(i)[k] *= 2.0;
  NurbsCurve doubled_curve;
  doubled_curve.raw() = doubled;
  const auto doubled_pieces = DecomposeCurveToBeziers(doubled_curve);
  bool weights_kept = doubled_pieces.size() == 4;
  double on_doubled = 0.0;
  for (const auto& piece : doubled_pieces) {
    weights_kept = weights_kept && std::fabs(piece.WeightAt(0) - 2.0) < 1e-12 && std::fabs(piece.WeightAt(2) - 2.0) < 1e-12 && std::fabs(piece.WeightAt(1) - std::sqrt(2.0)) < 1e-12;
    for (int i = 0; i <= 10; ++i) {
      const Point3d q = piece.PointAt(piece.Domain().min + (piece.Domain().max - piece.Domain().min) * i / 10.0);
      on_doubled = std::max(on_doubled, std::fabs(std::hypot(q.x, q.y) - 2.5));
    }
  }
  d8test::Check(weights_kept && on_doubled < 1e-12, Msg("H7: the pieces of the circle with doubled homogeneous coordinates keep the weights 2, sqrt 2, 2 and stay on the circle", on_doubled).c_str());
  ON_NurbsCurve open_raw;
  open_raw.Create(3, false, 4, 7);
  for (int i = 0; i < 9; ++i) open_raw.SetKnot(i, double(i));
  for (int i = 0; i < 7; ++i) open_raw.SetCV(i, ON_3dPoint(double(i), double((i * 7) % 5), double((i * 3) % 4)));
  NurbsCurve open_curve;
  open_curve.raw() = open_raw;
  const auto open_pieces = DecomposeCurveToBeziers(open_curve);
  double open_dev = 0.0, open_dom = 0.0;
  for (size_t k = 0; k < open_pieces.size(); ++k) {
    open_dom = std::max(open_dom, std::fabs(open_pieces[k].Domain().min - (2.0 + double(k))) + std::fabs(open_pieces[k].Domain().max - (3.0 + double(k))));
    for (int i = 0; i <= 10; ++i) {
      const double t = 2.0 + double(k) + i / 10.0;
      open_dev = std::max(open_dev, open_pieces[k].PointAt(t).DistanceTo(open_curve.PointAt(t)));
    }
  }
  d8test::Check(open_pieces.size() == 4 && open_dom < 1e-12 && open_dev < 1e-12 && open_curve.Domain().min == 2.0 && open_curve.Domain().max == 6.0, Msg("H7: an unclamped cubic gives 4 pieces on [2,3] .. [5,6] equal to the curve", open_dev).c_str());
}

// SURF-0108 UntrimBorder: "Remove only exterior trims from surfaces, keeping holes." Oracle: the octagon plate with one 1 x 1 hole has the area 8 sqrt 2 - 1; removing the exterior trim leaves the hole on the whole
// clip surface: area whole - 1 (whole = width x height from the corner points). Structure by hand: the face keeps ONE outer loop (the 4 natural boundary trims / edges / vertices of its surface rectangle) and
// every hole loop (4 trims / edges / vertices each), so one hole gives 8 / 8 / 8 and two holes 12 / 12 / 12, and the hole is where it was (x and y in [4.5, 5.5]). A face without holes ends as the plain rectangle
// (4 / 4 / 4, area whole), a second call changes nothing, an outer loop whose edges are shared with another face (a box face) is refused and the box stays a valid solid of volume 16, and a face index out of range is rejected.
D8_EXTRA_TEST(Sq6GeoUntrimBorderRemovesTheExteriorTrimAndKeepsEveryHole) {
  Brep one = OctagonPlate({Hole(0.45, 0.55, 0.45, 0.55)});
  const double whole = WholeSurfaceArea(one);
  const LiveCounts before = CountLive(one);
  d8test::Check(before.faces == 1 && before.outer == 1 && before.inner == 1 && before.trims == 12 && before.edges == 12 && before.vertices == 12, Msg("H7: the plate with one hole has 12 trims, edges and vertices", before.edges).c_str());
  d8test::Check(one.RemoveOuterTrim(0) == Result::Ok && one.raw().IsValid() && std::fabs(one.Area() - (whole - 1.0)) < 1e-6, Msg("H7: removing the exterior leaves whole - 1", one.Area() - (whole - 1.0)).c_str());
  // The new outer loop is the whole surface rectangle: its parameter box is the surface domain (set by the edit's final box update).
  {
    const ON_Surface* surf = one.raw().m_F[0].SurfaceOf();
    bool pbox_ok = false;
    for (int k = 0; k < one.raw().m_F[0].m_li.Count(); ++k) {
      const ON_BrepLoop& lp = one.raw().m_L[one.raw().m_F[0].m_li[k]];
      if (lp.m_type != ON_BrepLoop::outer) continue;
      pbox_ok = lp.m_pbox.IsValid() && std::fabs(lp.m_pbox.Min().x - surf->Domain(0).Min()) < 1e-9 && std::fabs(lp.m_pbox.Max().x - surf->Domain(0).Max()) < 1e-9 && std::fabs(lp.m_pbox.Min().y - surf->Domain(1).Min()) < 1e-9 && std::fabs(lp.m_pbox.Max().y - surf->Domain(1).Max()) < 1e-9;
    }
    d8test::Check(pbox_ok, "H7: the new outer loop has the parameter box of the whole surface");
    // Its four trims are the isoparametric sides of the surface (south, east, north, west): the flags the edit's final update sets, which UntrimAll relies on to see a natural boundary.
    int isos = 0;
    for (int k = 0; k < one.raw().m_F[0].m_li.Count(); ++k) {
      const ON_BrepLoop& lp = one.raw().m_L[one.raw().m_F[0].m_li[k]];
      if (lp.m_type != ON_BrepLoop::outer) continue;
      for (int t = 0; t < lp.TrimCount(); ++t) {
        const ON_Surface::ISO iso = lp.Trim(t)->m_iso;
        isos += (iso == ON_Surface::S_iso || iso == ON_Surface::E_iso || iso == ON_Surface::N_iso || iso == ON_Surface::W_iso) ? 1 : 0;
      }
    }
    d8test::Check(isos == 4, Msg("H7: the four trims of the new outer loop are flagged as the isoparametric sides of the surface", isos).c_str());
  }
  const LiveCounts after = CountLive(one);
  d8test::Check(after.faces == 1 && after.outer == 1 && after.inner == 1 && after.trims == 8 && after.edges == 8 && after.vertices == 8, Msg("H7: one outer loop (4 natural edges) and the hole (4 edges): 8 trims, 8 edges, 8 vertices", after.edges).c_str());
  const ON_BoundingBox hole_box = InnerLoopBox(one);
  d8test::Check(std::fabs(hole_box.Min().x - 4.5) < 1e-6 && std::fabs(hole_box.Max().x - 5.5) < 1e-6 && std::fabs(hole_box.Min().y - 4.5) < 1e-6 && std::fabs(hole_box.Max().y - 5.5) < 1e-6, "H7: the hole stays at x and y in [4.5, 5.5]");
  Brep two = OctagonPlate({Hole(0.42, 0.47, 0.45, 0.55), Hole(0.53, 0.58, 0.40, 0.60)});
  const double whole2 = WholeSurfaceArea(two);
  d8test::Check(two.RemoveOuterTrim(0) == Result::Ok && two.raw().IsValid() && std::fabs(two.Area() - (whole2 - 1.5)) < 1e-6, "H7: with two holes the area is whole - 1.5");
  const LiveCounts after2 = CountLive(two);
  d8test::Check(after2.outer == 1 && after2.inner == 2 && after2.trims == 12 && after2.edges == 12 && after2.vertices == 12, "H7: the two holes and the natural boundary: 12 trims, edges and vertices");
  Brep bare = OctagonPlate({});
  const double whole0 = WholeSurfaceArea(bare);
  d8test::Check(bare.RemoveOuterTrim(0) == Result::Ok && bare.raw().IsValid() && std::fabs(bare.Area() - whole0) < 1e-6, "H7: a face without a hole becomes the whole rectangle");
  const LiveCounts after0 = CountLive(bare);
  d8test::Check(after0.outer == 1 && after0.inner == 0 && after0.trims == 4 && after0.edges == 4 && after0.vertices == 4, "H7: and has 4 trims, 4 edges and 4 vertices");
  d8test::Check(one.RemoveOuterTrim(0) == Result::NoOpAlreadySatisfied && std::fabs(one.Area() - (whole - 1.0)) < 1e-6 && CountLive(one).edges == 8 && one.raw().IsValid(), "H7: a second call changes nothing and reports NoOpAlreadySatisfied (the outer loop already is the natural boundary)");
  Brep box = Brep::BoxWelded(0, 0, 0, 4, 2, 2);
  d8test::Check(box.RemoveOuterTrim(0) == Result::Failed && box.raw().IsValid() && box.raw().IsSolid() && std::fabs(box.Volume() - 16.0) < 1e-9, "H7: an outer loop shared with a neighbouring face is refused and the box is untouched");
  bool threw = false;
  try { one.RemoveOuterTrim(5); } catch (const std::out_of_range&) { threw = true; }
  bool threw_neg = false;
  try { one.RemoveOuterTrim(-1); } catch (const std::out_of_range&) { threw_neg = true; }
  d8test::Check(threw && threw_neg, "H7: a face index out of range is rejected");
}

// H7: ContourCurvePoints of a curve whose control points all sit at one height (the line from (0,0,2) to (4,0,2), base plane at z = 2, spacing 1): the only plane that meets it contains it, so there is no
// isolated crossing and the answer is the empty list (it must not throw and must not report points).
D8_EXTRA_TEST(Sq6GeoContourPointsOfACurveInsideOneContourPlaneAreNoCrossings) {
  using dino8::kernel::ContourCurvePoints;
  const NurbsCurve flat = NurbsCurve::FromControlPoints({P(0, 0, 2), P(4, 0, 2)}, 1);
  const auto pts = ContourCurvePoints(flat, ON_Plane(ON_3dPoint(0, 0, 2), ON_3dVector(0, 0, 1)), 1.0);
  d8test::Check(pts.empty(), Msg("H7: a curve lying in a contour plane has no crossings", double(pts.size())).c_str());
}
