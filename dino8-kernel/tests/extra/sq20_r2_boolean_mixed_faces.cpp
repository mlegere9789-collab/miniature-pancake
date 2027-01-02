// SQ20 repair squad r2: extra assertions for D8-RHINO-MESH-0057 (divide a mesh into the parts outside and inside another closed mesh). The earlier test feeds triangle boxes
// only; here the target and the cutter are every mix of a quad-faced and a triangle-faced box. Oracle: all boxes are axis-aligned, so each part is a box and its volume is the
// product of the side lengths: A = [0,10]^3 cut by B = [5,15] x [-5,15] x [-5,15] leaves the outside [0,5] x [0,10]^2 (volume 500) and the inside [5,10] x [0,10]^2 (500); a cutter
// that contains A leaves nothing outside and A inside (1000); a cutter that misses A leaves A outside (1000) and nothing inside. Volumes come from the divergence theorem written here.
#include <cmath>
#include <vector>

#include "dino8/kernel/boolean.h"
#include "dino8/kernel/geom_ops.h"
#include "dino8/kernel/mesh.h"
#include "test_registry.h"

namespace {
using dino8::kernel::Mesh;

// A box of outward faces: quads, or two triangles per face (0-1-2 and 0-2-3 of the quad).
Mesh Box(bool quads, double x0, double y0, double z0, double x1, double y1, double z1) {
  Mesh m;
  for (int k = 0; k < 8; ++k)
    m.raw().m_V.Append(ON_3fPoint(static_cast<float>((k & 1) ? x1 : x0), static_cast<float>((k & 2) ? y1 : y0), static_cast<float>((k & 4) ? z1 : z0)));
  const int q[6][4] = {{0, 2, 3, 1}, {4, 5, 7, 6}, {0, 1, 5, 4}, {2, 6, 7, 3}, {0, 4, 6, 2}, {1, 3, 7, 5}};
  for (const auto& f : q) {
    if (quads) {
      ON_MeshFace face;
      for (int k = 0; k < 4; ++k) face.vi[k] = f[k];
      m.raw().m_F.Append(face);
    } else {
      const int t[2][3] = {{f[0], f[1], f[2]}, {f[0], f[2], f[3]}};
      for (const auto& tr : t) {
        ON_MeshFace face;
        face.vi[0] = tr[0]; face.vi[1] = tr[1]; face.vi[2] = tr[2]; face.vi[3] = tr[2];
        m.raw().m_F.Append(face);
      }
    }
  }
  return m;
}

double Volume(const Mesh& m) {
  const ON_Mesh& r = m.raw();
  double v = 0.0;
  auto tri = [&](int a, int b, int c) {
    const ON_3fPoint &p = r.m_V[a], &q = r.m_V[b], &s = r.m_V[c];
    v += (static_cast<double>(p.x) * (static_cast<double>(q.y) * s.z - static_cast<double>(q.z) * s.y) - static_cast<double>(p.y) * (static_cast<double>(q.x) * s.z - static_cast<double>(q.z) * s.x) +
          static_cast<double>(p.z) * (static_cast<double>(q.x) * s.y - static_cast<double>(q.y) * s.x)) / 6.0;
  };
  for (int i = 0; i < r.m_F.Count(); ++i) {
    const ON_MeshFace& f = r.m_F[i];
    tri(f.vi[0], f.vi[1], f.vi[2]);
    if (f.IsQuad()) tri(f.vi[0], f.vi[2], f.vi[3]);
  }
  return v;
}
}  // namespace

D8_EXTRA_TEST(Sq20R2MeshSplitByMeshForEveryMixOfQuadAndTriangleOperands) {
  for (int mix = 0; mix < 4; ++mix) {
    const bool targetQuads = (mix & 1) != 0, cutterQuads = (mix & 2) != 0;
    const std::string label = std::string(targetQuads ? "quad" : "triangle") + " target with a " + (cutterQuads ? "quad" : "triangle") + " cutter";
    const Mesh a = Box(targetQuads, 0, 0, 0, 10, 10, 10);
    const auto parts = dino8::kernel::MeshSplitByMesh(a, Box(cutterQuads, 5, -5, -5, 15, 15, 15));
    d8test::Check(parts.outside.IsClosedManifold() && parts.inside.IsClosedManifold(), (label + ": both parts are closed manifold meshes").c_str());
    d8test::Check(std::fabs(Volume(parts.outside) - 500.0) < 1e-3 && std::fabs(Volume(parts.inside) - 500.0) < 1e-3, (label + ": both parts have the volume 500").c_str());
    const ON_BoundingBox bo = parts.outside.raw().BoundingBox(), bi = parts.inside.raw().BoundingBox();
    d8test::Check(std::fabs(bo.Min().x) < 1e-4 && std::fabs(bo.Max().x - 5.0) < 1e-4 && std::fabs(bi.Min().x - 5.0) < 1e-4 && std::fabs(bi.Max().x - 10.0) < 1e-4 &&
                      std::fabs(bo.Max().y - 10.0) < 1e-4 && std::fabs(bi.Max().z - 10.0) < 1e-4,
                  (label + ": the outside part is x in [0,5] and the inside part x in [5,10]").c_str());
    const auto swallowed = dino8::kernel::MeshSplitByMesh(a, Box(cutterQuads, -5, -5, -5, 15, 15, 15));
    const auto away = dino8::kernel::MeshSplitByMesh(a, Box(cutterQuads, 20, 20, 20, 30, 30, 30));
    d8test::Check(swallowed.outside.FaceCount() == 0 && std::fabs(Volume(swallowed.inside) - 1000.0) < 1e-3 && away.inside.FaceCount() == 0 && std::fabs(Volume(away.outside) - 1000.0) < 1e-3,
                  (label + ": a cutter that contains the target leaves nothing outside, one that misses leaves everything outside").c_str());
  }
}
