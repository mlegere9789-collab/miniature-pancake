// SQ18 r3 test repair: support behaviour of the mesh editing operators of mesh_edit.cpp that the operator tests (sharp-edge marking, collapse, face merge) only touch
// with quad meshes or with valid arguments:
//  * the face normal used by the sharp-edge test is the same for triangles as for quads (so a mesh made of triangles marks the same edges);
//  * a face index equal to the face count is refused (not only a negative one);
//  * a merge that brings two non-adjacent corners of one face together removes that face (a face pinched into two lobes is not kept).
//
// Oracle (written before looking at the code): the angle between the planes of two faces is the angle between their normals, computed in the test as
// acos(n1 . n2 / |n1||n2|) with n = (b - a) x (c - a).
#include <cmath>
#include <stdexcept>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_edit.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel;

Mesh Build(const std::vector<std::vector<double>>& v, const std::vector<std::vector<int>>& faces) {
  Mesh m;
  for (const auto& p : v) m.raw().m_V.Append(ON_3fPoint(static_cast<float>(p[0]), static_cast<float>(p[1]), static_cast<float>(p[2])));
  for (const auto& f : faces) {
    ON_MeshFace face;
    face.vi[0] = f[0]; face.vi[1] = f[1]; face.vi[2] = f[2]; face.vi[3] = f.size() == 4 ? f[3] : f[2];
    m.raw().m_F.Append(face);
  }
  return m;
}

// Two triangles on the shared edge (0,1) from (0,0,0) to (4,0,0): face A = (0, 1, 2) with the apex (0,2,0) in the plane z = 0 (normal (0,0,16)/2 -> +z),
// face B = (1, 0, 3) with the apex (1, 1.2, 1.6): n_B = (p0 - p1) x (apex - p1) = (-4,0,0) x (-3,1.2,1.6) = (0*1.6 - 0*1.2, 0*(-3) - (-4)*1.6, -4*1.2 - 0) = (0, 6.4, -4.8),
// |n_B| = 8, so cos(angle) = n_A . n_B / (|n_A||n_B|) = (0,0,8).(0,6.4,-4.8) / (8 * 8) = -38.4 / 64 = -0.6: the angle between the faces' normals is acos(-0.6) = 126.8699 degrees.
Mesh Roof() { return Build({{0, 0, 0}, {4, 0, 0}, {0, 2, 0}, {1, 1.2, 1.6}}, {{0, 1, 2}, {1, 0, 3}}); }
}  // namespace

D8_EXTRA_TEST(Sq18R3SharpEdgeAngleOfTwoTriangles) {
  const Mesh roof = Roof();
  const std::vector<MeshEdgeKey> shared = {{0, 1}};
  d8test::Check(SharpMeshEdges(roof, 120.0) == shared, "two triangles whose normals differ by 126.87 degrees: the shared edge is sharp at the angle 120");
  d8test::Check(SharpMeshEdges(roof, 126.0) == shared, "sharp at 126 (below 126.87)");
  d8test::Check(SharpMeshEdges(roof, 127.5).empty(), "not sharp at 127.5 (above 126.87)");
  d8test::Check(SharpMeshEdges(roof, 130.0).empty(), "not sharp at 130");
  const ShadeSmoothResult r = ShadeSmoothByAngle(roof, 120.0, false, {});
  d8test::Check(r.smooth && r.sharp_edges == shared, "Shade Smooth by Angle 120 on the triangle roof marks the shared edge only (the four boundary edges have one face)");
  const ShadeSmoothResult q = ShadeSmoothByAngle(roof, 127.5, false, {});
  d8test::Check(q.smooth && q.sharp_edges.empty(), "Shade Smooth by Angle 127.5 marks nothing");
  // the same fold made of one quad and one triangle: quad (0,1,2',2'') in z = 0 ((0,0,0),(4,0,0),(4,2,0),(0,2,0), normal +z), triangle (1,0,apex) as above: the same 126.87 degrees
  const Mesh mixed = Build({{0, 0, 0}, {4, 0, 0}, {4, 2, 0}, {0, 2, 0}, {1, 1.2, 1.6}}, {{0, 1, 2, 3}, {1, 0, 4}});
  d8test::Check(SharpMeshEdges(mixed, 120.0) == shared && SharpMeshEdges(mixed, 127.5).empty(), "a quad and a triangle on the shared edge: sharp at 120, not at 127.5");
}

D8_EXTRA_TEST(Sq18R3DissolveFacesRefusesAFaceIndexEqualToTheCount) {
  const Mesh two = Build({{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}, {2, 0, 0}, {2, 1, 0}}, {{0, 1, 2, 3}, {1, 4, 5, 2}});
  auto refused = [&](const std::vector<int>& faces) {
    try {
      DissolveFaces(two, faces);
    } catch (const std::invalid_argument&) {
      return true;
    }
    return false;
  };
  d8test::Check(refused({2}) && refused({0, 2}) && refused({-1}) && refused({1, 5}), "face index 2 (the face count), 5 and -1 are refused");
  const Mesh one = DissolveFaces(two, {0, 1});
  d8test::Check(one.FaceCount() == 4 && one.VertexCount() == 6, "faces 0 and 1 (valid indices) dissolve into the hexagon outline, which is stored as n - 2 = 4 triangles on 6 vertices");
}

// MergeVerticesAt on a single quad (0,1,2,3): merging the opposite corners 0 and 2 leaves the face as 0, 1, 0, 3 - a corner repeated apart from its neighbours - which is
// removed; a face with all its corners distinct after the merge stays (a second quad on the far side of the other diagonal keeps its 4 corners: merging 0 and 4 changes a
// corner only).
D8_EXTRA_TEST(Sq18R3MergeRemovesAFacePinchedByNonAdjacentCorners) {
  const Mesh quad = Build({{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}}, {{0, 1, 2, 3}});
  const Mesh pinched = MergeVerticesAt(quad, {0, 2}, MergeTarget::Center);
  d8test::Check(pinched.FaceCount() == 0 && pinched.VertexCount() == 0, "quad with its opposite corners 0 and 2 merged: the pinched face is removed (no faces, no vertices left)");
  const Mesh pair = Build({{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}, {-1, 0, 0}, {-1, 1, 0}}, {{0, 1, 2, 3}, {4, 0, 3, 5}});
  const Mesh adjacent = MergeVerticesAt(pair, {0, 3}, MergeTarget::Center);
  d8test::Check(adjacent.FaceCount() == 2 && adjacent.VertexCount() == 5, "merging the adjacent corners 0 and 3 of a quad pair leaves two triangles (a quad with an edge collapsed has 3 distinct corners): 2 faces, 5 vertices");
  const Mesh diag = MergeVerticesAt(pair, {0, 2}, MergeTarget::Center);
  d8test::Check(diag.FaceCount() == 1 && diag.VertexCount() == 4, "merging the opposite corners 0 and 2 of the first quad removes it and keeps the second quad (4 vertices)");
}

// DissolveFaces groups the selected faces by adjacency: on a strip of four quads, faces 0 and 1 (adjacent) dissolve into one outline (stored as triangles) and face 3 (not adjacent to
// 1: face 2 lies between) is a group of its own and stays a quad, like the unselected face 2: exactly two quads remain, no face is lost between them and all 10 vertices are kept.
namespace {
int Quads(const Mesh& m) {
  int n = 0;
  for (int i = 0; i < m.raw().m_F.Count(); ++i) n += m.raw().m_F[i].IsQuad() ? 1 : 0;
  return n;
}
}  // namespace

D8_EXTRA_TEST(Sq18R3DissolveFacesGroupsOnlyAdjacentFaces) {
  std::vector<std::vector<double>> v;
  for (int y = 0; y < 2; ++y)
    for (int x = 0; x < 5; ++x) v.push_back({static_cast<double>(x), static_cast<double>(y), 0.0});
  const Mesh strip = Build(v, {{0, 1, 6, 5}, {1, 2, 7, 6}, {2, 3, 8, 7}, {3, 4, 9, 8}});
  d8test::Check(Quads(strip) == 4 && strip.VertexCount() == 10, "fixture: a strip of four quads on 10 vertices");
  const Mesh out = DissolveFaces(strip, {0, 1, 3});
  d8test::Check(Quads(out) == 2 && out.FaceCount() >= 2 && out.VertexCount() == 10, "faces 0, 1 and 3 selected: the pair 0-1 dissolves into triangles, face 3 stays a quad with the untouched quad 2: exactly two quads remain");
  const Mesh all = DissolveFaces(strip, {0, 1, 2, 3});
  d8test::Check(Quads(all) == 0 && all.VertexCount() == 10, "all four selected: one outline, no quad is left");
  const Mesh none = DissolveFaces(strip, {});
  d8test::Check(Quads(none) == 4 && none.FaceCount() == 4 && none.VertexCount() == 10, "no face selected: the strip is unchanged");
  const Mesh single = DissolveFaces(strip, {2});
  d8test::Check(Quads(single) == 4 && single.FaceCount() == 4 && single.VertexCount() == 10, "a single selected face has no neighbour to merge with: unchanged");
}
