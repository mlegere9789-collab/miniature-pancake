// SQ10 mesh squad: the quadric-error decimator of the app (dino8-app/src/geom/Remesh.cpp, behind ReduceMesh) at reduction ratios other than one half.
// Oracle: the unit sphere is analytic. A triangulated sphere of radius 10 (the 1280-face ico sphere) reduced to a fraction of its faces must stay a closed
// consistently wound surface of Euler characteristic 2, every vertex must stay within 10 percent of the radius from the centre, and the volume must stay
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
    d8test::Check(std::abs(got - target) <= 2, W("ratio %.2f: %.0f faces reached the target within one collapse", ratio, got));
    const Counts c = CountsOf(out);
    d8test::Check(ClosedAndConsistent(out), W("ratio %.2f: closed, every edge once forward once backward", ratio));
    d8test::Check(c.Euler() == 2, W("ratio %.2f: Euler characteristic 2 (V %.0f)", ratio, c.v));
    double rmin = 1e9, rmax = 0.0;
    for (int i = 0; i < out.raw().m_V.Count(); ++i) {
      const double d = (Vtx(out, i) - Point3d::Origin).Length();
      rmin = std::min(rmin, d);
      rmax = std::max(rmax, d);
    }
    d8test::Check(rmin >= 0.9 * r && rmax <= 1.1 * r, W("ratio %.2f: every vertex within 10 percent of the radius (%.3f to %.3f)", ratio, rmin, rmax));
    const double v = SignedVolume(out);
    d8test::Check(v >= 0.9 * v0 && v <= ball * 1.02, W("ratio %.2f: volume %.1f between 90 percent of the volume before and the ball plus 2 percent", ratio, v));
  }
  const Mesh same = dino8::app::remesh::Decimate(sphere, faces + 100, false);
  d8test::Check(same.raw().m_F.Count() == faces && Near(SignedVolume(same), v0, 1e-3), "a target above the face count changes nothing");
}
#endif
