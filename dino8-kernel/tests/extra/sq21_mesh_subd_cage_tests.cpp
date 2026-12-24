// SQ21 mesh squad: SubD cone, cylinder and truncated cone control cages with one (or more) vertical faces (D8-RHINO-SUBD-0040), MakeSubDPrimitiveCage in
// mesh_sq21.h and the SubD built from it.
//
// Oracle (worked by hand): a cage with n sides and v vertical rows.
//   Cylinder / truncated cone: vertices n (v + 1) + 2 (rings plus the two fan centres), faces n v quads + 2 n triangles = n (v + 2), edges = (4 n v + 6 n) / 2
//   = 2 n v + 3 n, so V - E + F = n v + n + 2 - 2 n v - 3 n + n v + 2 n = 2.
//   Cone: rings v (the last row of side faces are triangles to the tip), vertices n v + 2, faces n (v - 1) quads + n side triangles + n base triangles = n (v + 1),
//   edges = (4 n (v - 1) + 6 n) / 2 = 2 n v + n, Euler characteristic 2.
// Volume is that of the polyhedron: the profile is straight, so for any v the cage is the prism (n / 2) r^2 sin(2 pi / n) h, the frustum
// h / 3 (A0 + A1 + sqrt(A0 A1)) or the pyramid A0 h / 3 over the regular n-gon of corner radius r.
// A Catmull-Clark round turns every k-gon into k quads: the first level has as many faces as the cage has face corners.
#include <cmath>
#include <stdexcept>
#include <string>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_sq21.h"
#include "dino8/kernel/subd.h"
#include "sq10_mesh_support.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;

double NGon(double r, int n) { return 0.5 * n * r * r * std::sin(2.0 * 3.14159265358979323846 / n); }

template <class F>
bool Throws(F&& f) {
  try {
    f();
  } catch (const std::invalid_argument&) {
    return true;
  }
  return false;
}

}  // namespace

D8_EXTRA_TEST(Sq21MeshSubDCageCylinderWithOneVerticalFaceIsAValidClosedCage) {
  using namespace sq10;
  for (const int n : {3, 4, 8, 12}) {
    for (const int v : {1, 2, 3}) {
      const Mesh cage = MakeSubDPrimitiveCage(SubDPrimitiveKind::Cylinder, n, v, 2.0, 0.0, 5.0);
      const Counts c = CountsOf(cage);
      const std::string tag = "cylinder " + std::to_string(n) + " sides, " + std::to_string(v) + " vertical faces";
      d8test::Check(ClosedAndConsistent(cage) && c.Euler() == 2 && c.v == n * (v + 1) + 2 && c.f == n * (v + 2) && c.e == 2 * n * v + 3 * n, (tag + ": closed, Euler characteristic 2, counts from the closed forms").c_str());
      d8test::Check(Near(SignedVolume(cage), NGon(2.0, n) * 5.0, 1e-4), (tag + ": volume of the prism (n / 2) r^2 sin(2 pi / n) h").c_str());
      SubD subd = SubD::FromControlMesh(cage);
      d8test::Check(subd.IsValid() && subd.FaceCount() == c.f && subd.VertexCount() == c.v && subd.EdgeCount() == c.e, (tag + ": the SubD is valid and has the cage's faces, vertices and edges").c_str());
      subd.Subdivide(1);
      d8test::Check(subd.IsValid() && subd.FaceCount() == 4 * n * v + 6 * n, (tag + ": the first subdivision has 4 n v + 3 x 2 n faces (a quad gives 4, a triangle 3)").c_str());
    }
  }
}

D8_EXTRA_TEST(Sq21MeshSubDCageConeAndTruncatedConeWithOneVerticalFace) {
  using namespace sq10;
  for (const int n : {3, 5, 8}) {
    for (const int v : {1, 2, 4}) {
      const Mesh cone = MakeSubDPrimitiveCage(SubDPrimitiveKind::Cone, n, v, 3.0, 0.0, 6.0);
      const Counts c = CountsOf(cone);
      const std::string tag = std::to_string(n) + " sides, " + std::to_string(v) + " vertical faces";
      d8test::Check(ClosedAndConsistent(cone) && c.Euler() == 2 && c.v == n * v + 2 && c.f == n * (v + 1) && c.e == 2 * n * v + n, ("cone " + tag + ": closed, Euler characteristic 2, counts from the closed forms").c_str());
      d8test::Check(Near(SignedVolume(cone), NGon(3.0, n) * 6.0 / 3.0, 1e-4), ("cone " + tag + ": volume of the pyramid A h / 3").c_str());
      SubD sc = SubD::FromControlMesh(cone);
      d8test::Check(sc.IsValid() && sc.FaceCount() == c.f, ("cone " + tag + ": a valid SubD with the cage's faces").c_str());
      sc.Subdivide(1);
      d8test::Check(sc.IsValid() && sc.FaceCount() == 4 * n * (v - 1) + 3 * n + 3 * n, ("cone " + tag + ": first subdivision 4 n (v - 1) + 3 n + 3 n faces").c_str());
      const Mesh frustum = MakeSubDPrimitiveCage(SubDPrimitiveKind::TruncatedCone, n, v, 3.0, 1.5, 6.0);
      const Counts f = CountsOf(frustum);
      const double a0 = NGon(3.0, n), a1 = NGon(1.5, n);
      d8test::Check(ClosedAndConsistent(frustum) && f.Euler() == 2 && f.v == n * (v + 1) + 2 && f.f == n * (v + 2), ("truncated cone " + tag + ": closed, Euler characteristic 2, n (v + 1) + 2 vertices, n (v + 2) faces").c_str());
      d8test::Check(Near(SignedVolume(frustum), 6.0 / 3.0 * (a0 + a1 + std::sqrt(a0 * a1)), 1e-4), ("truncated cone " + tag + ": volume h / 3 (A0 + A1 + sqrt(A0 A1))").c_str());
      SubD sf = SubD::FromControlMesh(frustum);
      d8test::Check(sf.IsValid() && sf.FaceCount() == f.f, ("truncated cone " + tag + ": a valid SubD with the cage's faces").c_str());
    }
  }
  // the fan centres lie on the axis: the base centre at the origin, the apex or top centre at height 6 (exactly one vertex each)
  {
    const auto count_at = [](const Mesh& m, double z) {
      int c = 0;
      for (int i = 0; i < m.raw().m_V.Count(); ++i) c += (m.raw().m_V[i].x == 0.0f && m.raw().m_V[i].y == 0.0f && Near(m.raw().m_V[i].z, z, 1e-6)) ? 1 : 0;
      return c;
    };
    const Mesh cone = MakeSubDPrimitiveCage(SubDPrimitiveKind::Cone, 5, 2, 3.0, 0.0, 6.0);
    const Mesh cyl = MakeSubDPrimitiveCage(SubDPrimitiveKind::Cylinder, 5, 2, 3.0, 0.0, 6.0);
    const Mesh tc = MakeSubDPrimitiveCage(SubDPrimitiveKind::TruncatedCone, 5, 1, 3.0, 1.0, 6.0);
    d8test::Check(count_at(cone, 0.0) == 1 && count_at(cone, 6.0) == 1 && count_at(cyl, 0.0) == 1 && count_at(cyl, 6.0) == 1 && count_at(tc, 0.0) == 1 && count_at(tc, 6.0) == 1,
                  "the base centre (0, 0, 0) and the apex or top centre (0, 0, 6) are single vertices on the axis");
  }
  // the top radius argument is ignored by a cylinder and a cone (only a truncated cone reads it)
  const Mesh cone_ignored = MakeSubDPrimitiveCage(SubDPrimitiveKind::Cone, 6, 2, 3.0, 1.0, 6.0);
  const Mesh cyl_ignored = MakeSubDPrimitiveCage(SubDPrimitiveKind::Cylinder, 6, 2, 3.0, 1.0, 6.0);
  d8test::Check(Near(SignedVolume(cone_ignored), NGon(3.0, 6) * 6.0 / 3.0, 1e-4) && CountsOf(cone_ignored).v == 6 * 2 + 2, "a cone ignores a top radius argument: it still ends in a point");
  d8test::Check(Near(SignedVolume(cyl_ignored), NGon(3.0, 6) * 6.0, 1e-4), "a cylinder ignores a top radius argument: it stays a prism");
  // the ring radii follow the straight profile: the middle ring of a 2-row truncated cone has radius (3 + 1.5) / 2
  const Mesh two = MakeSubDPrimitiveCage(SubDPrimitiveKind::TruncatedCone, 6, 2, 3.0, 1.5, 6.0);
  bool mid = true;
  for (int i = 0; i < 6; ++i) {
    const Point3d p = Vtx(two, 6 + i);
    mid = mid && Near(p.z, 3.0, 1e-5) && Near(std::sqrt(p.x * p.x + p.y * p.y), 2.25, 1e-5);
  }
  d8test::Check(mid, "the middle ring of a two-row truncated cone is at half height with the mean radius 2.25");
  const Mesh tcone = MakeSubDPrimitiveCage(SubDPrimitiveKind::TruncatedCone, 4, 1, 2.0, 1.0, 3.0);
  d8test::Check(Near(Vtx(tcone, 0).x, 2.0, 1e-6) && Near(Vtx(tcone, 4).x, 1.0, 1e-6) && Near(Vtx(tcone, 4).z, 3.0, 1e-6) && Near(Vtx(tcone, 1).y, 2.0, 1e-6), "corner 0 of the base is on +x, corner 0 of the top is at x = 1, z = 3, corner 1 is a quarter turn round");
}

D8_EXTRA_TEST(Sq21MeshSubDCageRefusesBadArguments) {
  const auto cyl = [](int n, int v, double r, double top, double h) { (void)MakeSubDPrimitiveCage(SubDPrimitiveKind::Cylinder, n, v, r, top, h); };
  d8test::Check(!Throws([&] { cyl(3, 1, 1.0, 0.0, 1.0); }), "3 sides and 1 vertical face are accepted");
  d8test::Check(Throws([&] { cyl(2, 1, 1.0, 0.0, 1.0); }) && Throws([&] { cyl(4, 0, 1.0, 0.0, 1.0); }) && Throws([&] { cyl(4, -1, 1.0, 0.0, 1.0); }), "fewer than 3 sides or fewer than 1 vertical face are refused");
  d8test::Check(Throws([&] { cyl(4, 1, 0.0, 0.0, 1.0); }) && Throws([&] { cyl(4, 1, -1.0, 0.0, 1.0); }) && Throws([&] { cyl(4, 1, std::nan(""), 0.0, 1.0); }) && Throws([&] { cyl(4, 1, 1.0, 0.0, 0.0); }) && Throws([&] { cyl(4, 1, 1.0, 0.0, INFINITY); }), "a radius or height that is not finite and positive is refused");
  const auto tr = [](double bottom, double top) { (void)MakeSubDPrimitiveCage(SubDPrimitiveKind::TruncatedCone, 6, 1, bottom, top, 2.0); };
  d8test::Check(!Throws([&] { tr(2.0, 1.0); }) && !Throws([&] { tr(1.0, 2.0); }) && Throws([&] { tr(2.0, 2.0); }) && Throws([&] { tr(2.0, 0.0); }) && Throws([&] { tr(2.0, -1.0); }) && Throws([&] { tr(2.0, std::nan("")); }), "a truncated cone needs a positive top radius that differs from the base radius (either order)");
}
