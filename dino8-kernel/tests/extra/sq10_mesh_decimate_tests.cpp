// SQ10 mesh squad: the quadric-error decimator of the app (dino8-app/src/geom/Remesh.cpp, behind ReduceMesh) at reduction ratios other than one half.
// Oracle: the unit sphere is analytic. A triangulated sphere of radius 10 (the 1280-face ico sphere) reduced to a fraction of its faces must stay a closed
// consistently wound surface of Euler characteristic 2, with exactly the target number of faces (each collapse of a closed triangle mesh removes two faces and
// the targets 128, 320 and 960 have the parity of 1280), every vertex must stay within 5 percent of the radius from the centre, and the volume must stay
// between 90 percent of the volume before and the ball volume 4 pi r^3 / 3 plus 2 percent.
#include <cmath>
#include <set>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_edit.h"
#include "sq10_mesh_support.h"
#include "test_registry.h"

#ifdef DINO8_TEST_HAS_APP_REMESH
#include "geom/Remesh.h"

D8_EXTRA_TEST(Sq10MeshDecimateToQuarterAndThreeQuartersKeepsTheSphere) {
  using namespace dino8::kernel;
  using namespace sq10;
  const double r = 10.0;
  const Mesh sphere = MakeIcoSphereMesh(4, r);
  const int faces = sphere.raw().m_F.Count();
  const double v0 = SignedVolume(sphere);
  const double ball = 4.0 / 3.0 * kPi * r * r * r;
  d8test::Check(faces == 1280 && v0 > 0.9 * ball && v0 < ball, "fixture: 1280 faces, volume below the ball volume");
  for (double ratio : {0.1, 0.25, 0.75}) {
    const int target = static_cast<int>(std::lround(ratio * faces));
    const Mesh out = dino8::app::remesh::Decimate(sphere, target, false);
    const int got = out.raw().m_F.Count();
    d8test::Check(got == target, W("ratio %.2f: %.0f faces, exactly the target (every collapse of a closed mesh removes two faces)", ratio, got));
    const Counts c = CountsOf(out);
    d8test::Check(ClosedAndConsistent(out), W("ratio %.2f: closed, every edge once forward once backward", ratio));
    d8test::Check(c.Euler() == 2, W("ratio %.2f: Euler characteristic 2 (V %.0f)", ratio, c.v));
    double rmin = 1e9, rmax = 0.0;
    for (int i = 0; i < out.raw().m_V.Count(); ++i) {
      const double d = (Vtx(out, i) - Point3d::Origin).Length();
      rmin = std::min(rmin, d);
      rmax = std::max(rmax, d);
    }
    d8test::Check(rmin >= 0.95 * r && rmax <= 1.05 * r, W("ratio %.2f: every vertex within 5 percent of the radius (%.3f to %.3f)", ratio, rmin, rmax));
    const double v = SignedVolume(out);
    d8test::Check(v >= 0.9 * v0 && v <= ball * 1.02, W("ratio %.2f: volume %.1f between 90 percent of the volume before and the ball plus 2 percent", ratio, v));
  }
  {
    // quad input is triangulated first: a 10-box cut 3 times per edge (96 quads) with a target of 192 triangles keeps its shape exactly
    const Mesh quads = SubdivideMeshEdges(QuadBox(0, 0, 0, 10, 10, 10), 3);
    const Mesh tri = dino8::app::remesh::Decimate(quads, 192, false);
    d8test::Check(quads.raw().m_F.Count() == 96 && tri.raw().m_F.Count() == 192 && ClosedAndConsistent(tri), "a 96-quad box becomes 192 triangles, closed and consistent");
    d8test::Check(Near(SignedVolume(tri), 1000.0, 1e-3) && Near(TotalArea(tri), 600.0, 1e-3), "... of volume 1000 and area 600");
    for (int target : {150, 100, 60, 24}) {
      const Mesh half = dino8::app::remesh::Decimate(quads, target, false);
      d8test::Check(half.raw().m_F.Count() == target && ClosedAndConsistent(half) && CountsOf(half).Euler() == 2, W("the same box reduced to %.0f triangles: exactly the target, closed, Euler characteristic 2", target));
      d8test::Check(Near(SignedVolume(half), 1000.0, 1e-2) && Near(TotalArea(half), 600.0, 1e-2), W("... and still the exact box (volume 1000, area 600): collapses inside a flat face cost nothing (%.0f triangles)", target));
    }
  }
  {
    // an open flat 8 x 8 sheet (128 triangles) with the boundary kept: reduced to 100 and to 40 triangles it is still flat with area 64 (no triangle folded over)
    // and every one of its 32 boundary lattice vertices is still there, forming one outline loop
    const Mesh sheet = FlatSheet(8, 1.0);
    for (int target : {100, 40}) {
      const Mesh out = dino8::app::remesh::Decimate(sheet, target, true);
      bool flat = true;
      int boundary_found = 0;
      for (int i = 0; i < out.raw().m_V.Count(); ++i) {
        const Point3d p = Vtx(out, i);
        flat = flat && Near(p.z, 0.0, 1e-6);
        if (p.x < 1e-6 || p.y < 1e-6 || p.x > 8 - 1e-6 || p.y > 8 - 1e-6) ++boundary_found;
      }
      d8test::Check(out.raw().m_F.Count() == target && flat && Near(TotalArea(out), 64.0, 1e-3), W("flat sheet to %.0f triangles with the boundary kept: exactly the target, still flat, area 64", target));
      d8test::Check(boundary_found == 32 && NakedLoopCount(out) == 1, W("... all 32 boundary vertices still there, one outline loop (%.0f triangles)", target));
    }
    const Mesh loose = dino8::app::remesh::Decimate(sheet, 40, false);
    d8test::Check(loose.raw().m_F.Count() <= 42 && loose.raw().m_F.Count() >= 40 && TotalArea(loose) <= 64.0 + 1e-3, "without the boundary constraint the sheet also reaches the target (its outline may move in, area stays below 64)");
  }
  d8test::Check(dino8::app::remesh::Decimate(sphere, 321, false).raw().m_F.Count() == 320, "an odd target 321 stops at 320 (the first even count at or below it: each collapse removes two faces)");
  const Mesh same = dino8::app::remesh::Decimate(sphere, faces + 100, false);
  d8test::Check(same.raw().m_F.Count() == faces && Near(SignedVolume(same), v0, 1e-3), "a target above the face count changes nothing");
}
#endif
