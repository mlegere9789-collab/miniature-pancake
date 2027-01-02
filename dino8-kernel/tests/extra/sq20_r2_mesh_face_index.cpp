// SQ20 repair squad r2: extra assertions for D8-RHINO-MESH-0036 (merge a connected set of mesh faces whose outline has four corners into one face).
// Oracle (derived from the row statement, not from the code): a mesh with F faces has the valid face indices 0 .. F - 1, so the index F (one past the last face) and -1
// are out of range and the call is refused (std::invalid_argument) whatever else the listing holds; a listing that is entirely valid is accepted. For the unit square
// split into two triangles (F = 2) the faces {0, 1} merge into one quad of area 1; {1, 2}, {2}, {-1} and {0, 1, 2} are refused.
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_edit.h"
#include "test_registry.h"

namespace {
using dino8::kernel::Mesh;

Mesh TwoTriangleSquare() {
  Mesh m;
  const float pts[4][3] = {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}};
  for (const auto& p : pts) m.raw().m_V.Append(ON_3fPoint(p[0], p[1], p[2]));
  const int t[2][3] = {{0, 1, 2}, {0, 2, 3}};
  for (const auto& f : t) {
    ON_MeshFace face;
    face.vi[0] = f[0];
    face.vi[1] = f[1];
    face.vi[2] = f[2];
    face.vi[3] = f[2];
    m.raw().m_F.Append(face);
  }
  return m;
}

template <class Fn>
bool Refused(Fn&& fn) {
  try {
    fn();
  } catch (const std::invalid_argument&) {
    return true;
  }
  return false;
}
}  // namespace

D8_EXTRA_TEST(Sq20R2DissolveFacesRefusesTheIndexOnePastTheLastFace) {
  const Mesh two = TwoTriangleSquare();
  d8test::Check(Refused([&] { dino8::kernel::DissolveFaces(two, {2}); }), "face index 2 of a two-face mesh (one past the last face) is refused");
  d8test::Check(Refused([&] { dino8::kernel::DissolveFaces(two, {1, 2}); }), "a listing with the valid face 1 and the invalid face 2 is refused");
  d8test::Check(Refused([&] { dino8::kernel::DissolveFaces(two, {-1}); }), "face index -1 is refused");
  d8test::Check(Refused([&] { dino8::kernel::DissolveFaces(two, {0, 1, 2}); }), "the listing {0, 1, 2} is refused");
  bool accepted = true;
  try {
    const Mesh one = dino8::kernel::DissolveFaces(two, {0, 1});
    accepted = one.FaceCount() == 1 && one.VertexCount() == 4;
  } catch (const std::exception&) {
    accepted = false;
  }
  d8test::Check(accepted, "the valid listing {0, 1} merges the two triangles into one four-corner face");
}

namespace {
double FaceAreaSum(const Mesh& m) {
  double total = 0.0;
  const ON_Mesh& r = m.raw();
  for (int i = 0; i < r.m_F.Count(); ++i) {
    const ON_MeshFace& f = r.m_F[i];
    const int tri[2][3] = {{f.vi[0], f.vi[1], f.vi[2]}, {f.vi[0], f.vi[2], f.vi[3]}};
    for (int t = 0; t < (f.IsQuad() ? 2 : 1); ++t) {
      const ON_3dPoint a(r.m_V[tri[t][0]]), b(r.m_V[tri[t][1]]), c(r.m_V[tri[t][2]]);
      total += 0.5 * ON_CrossProduct(b - a, c - a).Length();
    }
  }
  return total;
}
}  // namespace

// Oracle: the unit square (0,0)-(1,1) given as two triangles (0,1,2), (0,2,3) and a quad (1,4,5,2) on its right side, (1,0), (2,0), (2,1), (1,1), listed but for the quad: DissolveFaces({0, 1})
// merges the two triangles into one four-corner face and leaves the quad as it was, so the result has two faces of area 1 each (total 2) and six vertices, one of the faces on the vertex
// positions {(0,0), (1,0), (1,1), (0,1)} and the other on {(1,0), (2,0), (2,1), (1,1)}. A quad face outside the listing must survive (dropping it would leave one face of area 1).
// A closed surface (all six faces of a cube) has no outline at all, so it has no four-corner outline and the listing of all six faces is refused; one face of the cube alone is merely left as it is.
D8_EXTRA_TEST(Sq20R2DissolveFacesTakesQuadFacesAndRefusesAClosedSurfaceWithoutAnOutline) {
  Mesh m;
  const float pts[6][3] = {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}, {2, 0, 0}, {2, 1, 0}};
  for (const auto& p : pts) m.raw().m_V.Append(ON_3fPoint(p[0], p[1], p[2]));
  const int tris[2][3] = {{0, 1, 2}, {0, 2, 3}};
  for (const auto& t : tris) {
    ON_MeshFace tri;
    tri.vi[0] = t[0]; tri.vi[1] = t[1]; tri.vi[2] = t[2]; tri.vi[3] = t[2];
    m.raw().m_F.Append(tri);
  }
  ON_MeshFace quad;
  quad.vi[0] = 1; quad.vi[1] = 4; quad.vi[2] = 5; quad.vi[3] = 2;
  m.raw().m_F.Append(quad);
  d8test::Check(std::fabs(FaceAreaSum(m) - 2.0) < 1e-6, "fixture: two triangles of area 0.5 and a quad of area 1 have the total area 2");
  const Mesh merged = dino8::kernel::DissolveFaces(m, {0, 1});
  d8test::Check(merged.FaceCount() == 2 && merged.VertexCount() == 6 && std::fabs(FaceAreaSum(merged) - 2.0) < 1e-6, "the merge leaves two faces on six vertices with the total area 2: the unlisted quad is kept");
  // each face as the sorted list of its corner positions (x + 10 y), compared with the two squares
  std::vector<std::vector<int>> shapes;
  const ON_Mesh& r = merged.raw();
  for (int i = 0; i < r.m_F.Count(); ++i) {
    const ON_MeshFace& f = r.m_F[i];
    std::vector<int> key;
    for (int k = 0; k < (f.IsQuad() ? 4 : 3); ++k) key.push_back(static_cast<int>(std::lround(r.m_V[f.vi[k]].x + 10.0 * r.m_V[f.vi[k]].y)));
    std::sort(key.begin(), key.end());
    shapes.push_back(key);
  }
  std::sort(shapes.begin(), shapes.end());
  // squares: (0,0),(1,0),(0,1),(1,1) -> {0, 1, 10, 11}; (1,0),(2,0),(1,1),(2,1) -> {1, 2, 11, 12}
  const std::vector<std::vector<int>> want = {{0, 1, 10, 11}, {1, 2, 11, 12}};
  d8test::Check(shapes == want, "one face on the unit square (0,0)-(1,1) and one on the kept square (1,0)-(2,1)");

  Mesh cube;
  for (int i = 0; i < 8; ++i) cube.raw().m_V.Append(ON_3fPoint(float(i & 1), float((i >> 1) & 1), float((i >> 2) & 1)));
  const int q[6][4] = {{0, 2, 3, 1}, {0, 1, 5, 4}, {2, 6, 7, 3}, {0, 4, 6, 2}, {1, 3, 7, 5}, {4, 5, 7, 6}};
  for (const auto& f : q) {
    ON_MeshFace face;
    face.vi[0] = f[0]; face.vi[1] = f[1]; face.vi[2] = f[2]; face.vi[3] = f[3];
    cube.raw().m_F.Append(face);
  }
  d8test::Check(Refused([&] { dino8::kernel::DissolveFaces(cube, {0, 1, 2, 3, 4, 5}); }), "all six faces of a closed cube have no outline: refused");
  d8test::Check(!Refused([&] { dino8::kernel::DissolveFaces(cube, {0}); }), "a single face of the cube is left as it is, not refused");
}
