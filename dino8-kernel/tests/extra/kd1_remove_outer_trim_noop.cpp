// KD1 defect 7a: Brep::RemoveOuterTrim() on a face whose outer loop already is the surface's natural boundary reports the no-op status of the rest
// of the API (Result::NoOpAlreadySatisfied, as NurbsCurve::Extend() and NurbsSurface::Extend() do for "already satisfied"), not Result::Ok.
//
// Oracle: the bilinear patch over the square (0,0)-(1,1) has the domain [0,1]^2. A face whose outer loop runs along the four sides of that domain has
// the natural boundary: removing the outer trim has nothing to do, so the answer is "already satisfied" and the loop, edge, vertex and trim counts
// and the point containment do not change. The same patch with an outer loop on the inner square (0.25,0.25)-(0.75,0.75) has trimmed material away:
// removal does change it, so Ok, and the point (0.9, 0.9) (inside the domain, outside the old trim) is inside the face afterwards.
#include <vector>

#include "dino8/kernel/brep.h"
#include "dino8/kernel/surface.h"
#include "dino8/kernel/surface_intersect.h"
#include "test_registry.h"

using dino8::kernel::Brep;
using dino8::kernel::NurbsSurface;
using dino8::kernel::Point2d;
using dino8::kernel::Point3d;
using dino8::kernel::Result;

namespace {
// One planar face over the unit-square patch whose outer loop runs round the square (lo, lo)-(hi, hi) of the parameter domain.
Brep PatchWithOuterLoop(double lo, double hi) {
  Brep brep;
  ON_Brep& b = brep.raw();
  const std::vector<Point3d> grid = {Point3d(0, 0, 0), Point3d(0, 1, 0), Point3d(1, 0, 0), Point3d(1, 1, 0)};
  const NurbsSurface surface = NurbsSurface::FromControlGrid(grid, 2, 2, 1, 1);
  const int si = b.AddSurface(new ON_NurbsSurface(surface.raw()));
  const int fi = b.NewFace(si).m_face_index;
  const std::vector<Point3d> pts = {Point3d(lo, lo, 0), Point3d(hi, lo, 0), Point3d(hi, hi, 0), Point3d(lo, hi, 0)};
  std::vector<int> vids;
  for (const Point3d& p : pts) vids.push_back(b.NewVertex(p, 0.0).m_vertex_index);
  const int li = b.NewLoop(ON_BrepLoop::outer, b.m_F[fi]).m_loop_index;
  for (int k = 0; k < 4; ++k) {
    const int k1 = (k + 1) % 4;
    const int va = vids[static_cast<size_t>(k)], vb = vids[static_cast<size_t>(k1)];
    const int c3 = b.AddEdgeCurve(new ON_LineCurve(b.m_V[va].point, b.m_V[vb].point));
    const int ei = b.NewEdge(b.m_V[va], b.m_V[vb], c3).m_edge_index;
    b.m_E[ei].m_tolerance = 0.0;
    const int c2 = b.AddTrimCurve(new ON_LineCurve(Point2d(pts[static_cast<size_t>(k)].x, pts[static_cast<size_t>(k)].y), Point2d(pts[static_cast<size_t>(k1)].x, pts[static_cast<size_t>(k1)].y)));
    ON_BrepTrim& t = b.NewTrim(b.m_E[ei], false, b.m_L[li], c2);
    t.m_tolerance[0] = t.m_tolerance[1] = 0.0;
  }
  b.SetTrimIsoFlags();
  b.SetTolerancesBoxesAndFlags();
  return brep;
}
}  // namespace

D8_EXTRA_TEST(Kd1RemoveOuterTrimOnTheNaturalBoundaryIsAReportedNoOp) {
  Brep brep = PatchWithOuterLoop(0.0, 1.0);
  ON_Brep& b = brep.raw();
  d8test::Check(b.m_F.Count() == 1 && b.m_F[0].LoopCount() == 1, "setup: one face with its one outer loop on the four sides of the domain");
  const int loops = b.m_L.Count(), edges = b.m_E.Count(), verts = b.m_V.Count(), trims = b.m_T.Count();
  const Result r = brep.RemoveOuterTrim(0);
  d8test::Check(r == Result::NoOpAlreadySatisfied, "RemoveOuterTrim() on the natural boundary returns NoOpAlreadySatisfied");
  d8test::Check(b.m_L.Count() == loops && b.m_E.Count() == edges && b.m_V.Count() == verts && b.m_T.Count() == trims,
                "and leaves the loop, edge, vertex and trim counts exactly as they were");
  d8test::Check(dino8::kernel::FaceContainsUV(b.m_F[0], 0.9, 0.9) && dino8::kernel::FaceContainsUV(b.m_F[0], 0.1, 0.1), "and the face still covers the whole domain");
  d8test::Check(brep.RemoveOuterTrim(0) == Result::NoOpAlreadySatisfied, "a second call gives the same answer");
}

D8_EXTRA_TEST(Kd1RemoveOuterTrimOnATrimmedFaceStillChangesIt) {
  Brep brep = PatchWithOuterLoop(0.25, 0.75);
  ON_Brep& b = brep.raw();
  d8test::Check(!dino8::kernel::FaceContainsUV(b.m_F[0], 0.9, 0.9) && dino8::kernel::FaceContainsUV(b.m_F[0], 0.5, 0.5), "setup: the face is trimmed to the inner square");
  const Result r = brep.RemoveOuterTrim(0);
  d8test::Check(r == Result::Ok, "RemoveOuterTrim() on a trimmed face returns Ok");
  d8test::Check(dino8::kernel::FaceContainsUV(b.m_F[0], 0.9, 0.9) && dino8::kernel::FaceContainsUV(b.m_F[0], 0.1, 0.1), "and the face now covers the whole domain");
  d8test::Check(brep.RemoveOuterTrim(0) == Result::NoOpAlreadySatisfied, "and removing again is now the reported no-op");
}
