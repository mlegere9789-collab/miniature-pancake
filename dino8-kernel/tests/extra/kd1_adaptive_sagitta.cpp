// KD1 defect 4: Brep::TessellateToClosedMeshAdaptive(chord_tolerance) must honour the bound it is named for.
//
// Oracle (closed forms, independent of the tessellator): the distance of a point p from
//   a sphere of centre c and radius r:                         | |p - c| - r |
//   a torus of centre c, unit axis a, major R, minor r:        | sqrt( (rho - R)^2 + h^2 ) - r |,  h = (p - c).a, rho = |(p - c) - h a|
// A triangle of the mesh is flat, so its deviation from the surface is the largest of these distances over ALL its points, not only its corners
// (which lie on the surface) nor its edge midpoints: the points sampled are the 28 barycentric points (i, j, k)/6 of every triangle.
// Before the fix a sphere of radius 2 at chord_tolerance 0.01 had triangles up to 0.0199 off the sphere, about twice the requested tolerance.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <exception>
#include <string>

#include "dino8/kernel/brep.h"
#include "dino8/kernel/mesh.h"
#include "test_registry.h"

namespace {
using dino8::kernel::Brep;
using dino8::kernel::Mesh;
using dino8::kernel::Point3d;
using dino8::kernel::Vector3d;

template <typename Dist>
double MaxDeviation(const Mesh& m, Dist&& dist) {
  const ON_Mesh& r = m.raw();
  double worst = 0.0;
  const int n = 6;
  for (int fi = 0; fi < r.m_F.Count(); ++fi) {
    const ON_MeshFace& f = r.m_F[fi];
    const int tri_count = f.IsQuad() ? 2 : 1;
    for (int t = 0; t < tri_count; ++t) {
      const int i0 = f.vi[0], i1 = f.vi[t == 0 ? 1 : 2], i2 = f.vi[t == 0 ? 2 : 3];
      const ON_3dPoint a(r.m_V[i0]), b(r.m_V[i1]), c(r.m_V[i2]);
      for (int i = 0; i <= n; ++i)
        for (int j = 0; i + j <= n; ++j) {
          const double wa = static_cast<double>(i) / n, wb = static_cast<double>(j) / n, wc = 1.0 - wa - wb;
          const ON_3dPoint p = a * wa + b * wb + c * wc;
          worst = std::max(worst, dist(p));
        }
    }
  }
  return worst;
}

std::string Msg(const char* what, double v, double tol) {
  char buf[300];
  std::snprintf(buf, sizeof buf, "%s: worst deviation %.6g against the requested chord tolerance %.6g", what, v, tol);
  return buf;
}
}  // namespace

D8_EXTRA_TEST(Kd1AdaptiveClosedMeshSagittaIsBoundedByTheTolerance) {
  const Point3d c(1.0, -2.0, 0.5);
  const double r = 2.0;
  const Brep sphere = Brep::Sphere(c, r);
  for (const double tol : {0.01, 0.003}) {
    const Mesh m = sphere.TessellateToClosedMeshAdaptive(tol);
    d8test::Check(m.FaceCount() > 0, "sphere: the adaptive mesh has faces");
    const double dev = MaxDeviation(m, [&](const ON_3dPoint& p) { return std::fabs((p - ON_3dPoint(c.x, c.y, c.z)).Length() - r); });
    // float vertices: 1e-6 of slack for the rounding of the stored coordinates, nothing for the tessellation itself
    d8test::Check(dev <= tol + 1e-6, Msg(tol == 0.01 ? "sphere r = 2, tolerance 0.01" : "sphere r = 2, tolerance 0.003", dev, tol).c_str());
    d8test::Check(m.IsClosedManifold(), "sphere: the adaptive mesh is still a closed manifold");
  }
  const double R = 3.0, rm = 1.0;
  const Vector3d axis(0.0, 0.0, 1.0);
  const Brep torus = Brep::Torus(Point3d(0, 0, 0), axis, R, rm);
  for (const double tol : {0.01, 0.003}) {
    const Mesh m = torus.TessellateToClosedMeshAdaptive(tol);
    d8test::Check(m.FaceCount() > 0, "torus: the adaptive mesh has faces");
    const double dev = MaxDeviation(m, [&](const ON_3dPoint& p) {
      const double rho = std::sqrt(p.x * p.x + p.y * p.y);
      return std::fabs(std::sqrt((rho - R) * (rho - R) + p.z * p.z) - rm);
    });
    d8test::Check(dev <= tol + 1e-6, Msg(tol == 0.01 ? "torus R = 3, r = 1, tolerance 0.01" : "torus R = 3, r = 1, tolerance 0.003", dev, tol).c_str());
    d8test::Check(m.IsClosedManifold(), "torus: the adaptive mesh is still a closed manifold");
  }
}

// The certified entry point keeps its (stronger) behaviour: same bound, measured the same way.
D8_EXTRA_TEST(Kd1CertifiedClosedMeshSagittaIsBoundedByTheTolerance) {
  const Point3d c(0, 0, 0);
  const Brep sphere = Brep::Sphere(c, 2.0);
  const Mesh m = sphere.TessellateToClosedMeshCertifiedAdaptive(0.01);
  const double dev = MaxDeviation(m, [&](const ON_3dPoint& p) { return std::fabs(p.DistanceTo(ON_3dPoint(0, 0, 0)) - 2.0); });
  d8test::Check(dev <= 0.01 + 1e-6, Msg("certified sphere r = 2, tolerance 0.01", dev, 0.01).c_str());
}
