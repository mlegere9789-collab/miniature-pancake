// SQ18 r3 test repair for the mesh boolean (boolean.cpp): operands whose faces are QUADS. The earlier box tests feed triangle meshes only, so the quad branch of the
// conversion to the boolean engine (a quad is two triangles 0-1-2 and 0-2-3) was never exercised by a result that depends on it.
//
// Oracle: the boxes are axis-aligned, so every piece is a box and its volume is the product of its side lengths (the intersection of intervals is an interval):
// A = [0,10]^3 (1000), B = [5,20] x [5,15] x [5,15] (1500), A and B overlap in [5,10]^3 (125): a_only = 875, common = 125, b_only = 1375. Volumes are taken with the
// divergence theorem written here (sum of p0 . (p1 x p2) / 6 over the fan triangles of every face), not with the code under test.
#include <cmath>
#include <vector>

#include "dino8/kernel/geom_ops.h"
#include "dino8/kernel/mesh.h"
#include "test_registry.h"

namespace {
using dino8::kernel::Mesh;

// An axis-aligned box of six outward-facing QUAD faces (vertex index = bit0 x + bit1 y + bit2 z, faces counter-clockwise seen from outside).
Mesh QuadBox(double x0, double y0, double z0, double x1, double y1, double z1) {
  Mesh m;
  for (int k = 0; k < 8; ++k)
    m.raw().m_V.Append(ON_3fPoint(static_cast<float>((k & 1) ? x1 : x0), static_cast<float>((k & 2) ? y1 : y0), static_cast<float>((k & 4) ? z1 : z0)));
  const int q[6][4] = {{0, 2, 3, 1}, {4, 5, 7, 6}, {0, 1, 5, 4}, {2, 6, 7, 3}, {0, 4, 6, 2}, {1, 3, 7, 5}};
  for (const auto& f : q) {
    ON_MeshFace face;
    for (int k = 0; k < 4; ++k) face.vi[k] = f[k];
    m.raw().m_F.Append(face);
  }
  return m;
}

// Signed volume by the divergence theorem over a triangle fan of every face (quads as 0-1-2 and 0-2-3, triangles as 0-1-2).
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

// MeshBooleanSplitOfMeshes with two quad-faced boxes: pieces 875, 125 and 1375, each closed, a box A split by a quad-faced B gives the same as the triangle case.
D8_EXTRA_TEST(Sq18R3BooleanSplitOfQuadFacedBoxes) {
  const Mesh a = QuadBox(0, 0, 0, 10, 10, 10), b = QuadBox(5, 5, 5, 20, 15, 15);
  d8test::Check(std::fabs(Volume(a) - 1000.0) < 1e-6 && std::fabs(Volume(b) - 1500.0) < 1e-6, "the quad boxes have the volumes 1000 and 1500 (fixture check)");
  const auto p = dino8::kernel::MeshBooleanSplitOfMeshes(a, b);
  d8test::Check(p.a_only.IsClosedManifold() && p.common.IsClosedManifold() && p.b_only.IsClosedManifold(), "quad operands: all three pieces are closed manifold meshes");
  d8test::Check(std::fabs(Volume(p.a_only) - 875.0) < 1e-3 && std::fabs(Volume(p.common) - 125.0) < 1e-3 && std::fabs(Volume(p.b_only) - 1375.0) < 1e-3,
                "quad operands: the pieces have the volumes 875, 125 and 1375");
  const ON_BoundingBox cb = p.common.raw().BoundingBox();
  d8test::Check(std::fabs(cb.Min().x - 5.0) < 1e-4 && std::fabs(cb.Max().x - 10.0) < 1e-4 && std::fabs(cb.Min().y - 5.0) < 1e-4 && std::fabs(cb.Max().y - 10.0) < 1e-4 &&
                    std::fabs(cb.Min().z - 5.0) < 1e-4 && std::fabs(cb.Max().z - 10.0) < 1e-4,
                "quad operands: the common piece is the box [5,10]^3");
}

// MeshSplitByMesh with a quad-faced target and cutter: A = [0,10]^3 cut by B = [5,15] x [-5,15] x [-5,15] gives outside [0,5] x [0,10]^2 (500) and inside [5,10] x [0,10]^2 (500).
D8_EXTRA_TEST(Sq18R3MeshSplitOfQuadFacedBoxes) {
  const Mesh a = QuadBox(0, 0, 0, 10, 10, 10), b = QuadBox(5, -5, -5, 15, 15, 15);
  const auto parts = dino8::kernel::MeshSplitByMesh(a, b);
  d8test::Check(parts.outside.IsClosedManifold() && parts.inside.IsClosedManifold(), "quad operands: both parts are closed manifold meshes");
  d8test::Check(std::fabs(Volume(parts.outside) - 500.0) < 1e-3 && std::fabs(Volume(parts.inside) - 500.0) < 1e-3, "quad operands: both parts have the volume 500");
  const ON_BoundingBox bo = parts.outside.raw().BoundingBox(), bi = parts.inside.raw().BoundingBox();
  d8test::Check(std::fabs(bo.Min().x) < 1e-4 && std::fabs(bo.Max().x - 5.0) < 1e-4 && std::fabs(bi.Min().x - 5.0) < 1e-4 && std::fabs(bi.Max().x - 10.0) < 1e-4,
                "quad operands: the outside part is x in [0,5], the inside part x in [5,10]");
  // a quad-faced cutter that contains the target leaves nothing outside; one that misses leaves the whole target outside
  const auto swallowed = dino8::kernel::MeshSplitByMesh(a, QuadBox(-5, -5, -5, 15, 15, 15));
  const auto away = dino8::kernel::MeshSplitByMesh(a, QuadBox(20, 20, 20, 30, 30, 30));
  d8test::Check(swallowed.outside.FaceCount() == 0 && std::fabs(Volume(swallowed.inside) - 1000.0) < 1e-3 && away.inside.FaceCount() == 0 && std::fabs(Volume(away.outside) - 1000.0) < 1e-3,
                "quad operands: a cutter that contains the target leaves nothing outside, one that misses leaves everything outside");
}
