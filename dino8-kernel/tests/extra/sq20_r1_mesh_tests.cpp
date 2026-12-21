// SQ20 repair squad r1: added assertions for mesh rows put on QC hold by the mutation gate (selection and shading operators of dino8-kernel/src/mesh_edit.cpp).
// Oracles are closed forms written in the comments (the angle between two faces that leave a shared edge, a lattice with given spacing); nothing is read back from the code under test.
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_edit.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel;

template <class F>
bool Throws20(F f) {
  try {
    f();
  } catch (const std::invalid_argument&) {
    return true;
  }
  return false;
}

Mesh Build20(const std::vector<std::vector<double>>& v, const std::vector<std::vector<int>>& faces) {
  Mesh m;
  for (const auto& p : v) m.raw().m_V.Append(ON_3fPoint(static_cast<float>(p[0]), static_cast<float>(p[1]), static_cast<float>(p[2])));
  for (const auto& f : faces) {
    ON_MeshFace face;
    face.vi[0] = f[0]; face.vi[1] = f[1]; face.vi[2] = f[2]; face.vi[3] = f.size() == 4 ? f[3] : f[2];
    m.raw().m_F.Append(face);
  }
  return m;
}

// A tent: face A in the plane z = 0 and face B rising from the shared edge (2, 3) at 60 degrees from A's plane, written for a ridge along x; `turn` = 0, 1, 2 rotates the
// whole thing about (1,1,1) by 0, 120, 240 degrees (the coordinate permutations x y z -> y z x -> z x y), which keeps every angle and every winding, so the ridge lies along
// x, y or z. Vertices 0 (0,0,0) 1 (1,0,0) 2 (1,1,0) 3 (0,1,0); 4 (1,1+cos60,sin60) 5 (0,1+cos60,sin60). With A = (0,1,2,3) the normal of A is +z and the normal of B = (3,2,4,5)
// is (2-3) x (4-3) = (1,0,0) x (1,cos60,sin60) = (0,-sin60,cos60); the dot product of the normals is cos60 = 0.5, the angle between the faces is 60 degrees.
Mesh Tent(int turn, bool triangles) {
  std::vector<std::vector<double>> v = {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}, {1, 1.5, std::sqrt(3.0) / 2}, {0, 1.5, std::sqrt(3.0) / 2}};
  for (auto& p : v) {
    for (int t = 0; t < turn; ++t) p = {p[2], p[0], p[1]};
  }
  if (triangles) return Build20(v, {{0, 1, 2}, {0, 2, 3}, {3, 2, 4}, {3, 4, 5}});
  return Build20(v, {{0, 1, 2, 3}, {3, 2, 4, 5}});
}
}  // namespace

// D8-BLENDER-SPLIT-0198 (Shade Smooth by Angle) and D8-BLENDER-SPLIT-0124 (Select Linked Flat Faces): the angle between two faces is the angle between their normals whatever
// the direction of the shared edge (along x, y or z) and whatever the corner count of the faces (quads or triangles). The tent above has 60 degrees between its two parts:
// edge (2,3) is sharp at 59 degrees and not at 61; the coplanar halves of the triangle version (edges (0,2), (3,4)) are never sharp; the flat region of a triangle seed is its
// own two triangles at 59 degrees and the whole tent at 61.
D8_EXTRA_TEST(Sq20R1TentAngleIsTheSameForEveryRidgeDirectionAndFaceShape) {
  for (int turn = 0; turn < 3; ++turn) {
    for (int tri = 0; tri < 2; ++tri) {
      const Mesh tent = Tent(turn, tri != 0);
      const std::vector<MeshEdgeKey> only = {{2, 3}};
      d8test::Check(SharpMeshEdges(tent, 59.0) == only && SharpMeshEdges(tent, 61.0).empty(), "tent: edge (2,3) is sharp at 59, not at 61 (ridge along x, y or z; quads or triangles)");
      ShadeSmoothResult r = ShadeSmoothByAngle(tent, 59.0, false, {});
      d8test::Check(r.smooth && r.sharp_edges == only, "tent: shade smooth by angle 59 marks the ridge edge only");
      r = ShadeSmoothByAngle(tent, 61.0, false, {});
      d8test::Check(r.smooth && r.sharp_edges.empty(), "tent: shade smooth by angle 61 marks nothing");
      const std::vector<int> half = tri != 0 ? std::vector<int>({0, 1}) : std::vector<int>({0});
      const std::vector<int> all = tri != 0 ? std::vector<int>({0, 1, 2, 3}) : std::vector<int>({0, 1});
      d8test::Check(FlatLinkedFaces(tent, 0, 59.0) == half && FlatLinkedFaces(tent, 0, 61.0) == all, "tent: the flat region of face 0 is its own plane at 59 degrees and the whole tent at 61 (neighbour reference)");
      d8test::Check(FlatLinkedFacesFrom(tent, 0, 59.0, FlatReference::Seed) == half && FlatLinkedFacesFrom(tent, 0, 61.0, FlatReference::Seed) == all, "tent: the same with the seed reference");
      const int last = tri != 0 ? 3 : 1;
      d8test::Check(FlatLinkedFaces(tent, last, 59.0) == (tri != 0 ? std::vector<int>({2, 3}) : std::vector<int>({1})) && FlatLinkedFacesFrom(tent, last, 59.0, FlatReference::Seed) == (tri != 0 ? std::vector<int>({2, 3}) : std::vector<int>({1})),
                    "tent: seeding from the raised part keeps to the raised part at 59 degrees");
    }
  }
}

// D8-BLENDER-SPLIT-0124: a face whose only shared edge is its first one still reaches its neighbour with the seed reference, and the seed and the angle are validated by the
// plain neighbour entry point as well. A = (0,1,2,3) and B = (1,0,4,5) share the edge 0-1, which is the first edge of both; they are coplanar.
D8_EXTRA_TEST(Sq20R1FlatLinkedFollowsTheFirstEdgeAndChecksItsArguments) {
  const Mesh two = Build20({{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}, {0, -1, 0}, {1, -1, 0}}, {{0, 1, 2, 3}, {1, 0, 4, 5}});
  d8test::Check(FlatLinkedFaces(two, 0, 1.0) == std::vector<int>({0, 1}) && FlatLinkedFaces(two, 1, 1.0) == std::vector<int>({0, 1}), "two coplanar quads sharing the first edge of each are one flat region");
  d8test::Check(FlatLinkedFacesFrom(two, 0, 1.0, FlatReference::Seed) == std::vector<int>({0, 1}) && FlatLinkedFacesFrom(two, 1, 1.0, FlatReference::Seed) == std::vector<int>({0, 1}), "the same with the seed reference");
  d8test::Check(Throws20([&] { FlatLinkedFaces(two, -1, 10.0); }) && Throws20([&] { FlatLinkedFaces(two, 2, 10.0); }) && Throws20([&] { FlatLinkedFaces(two, 0, -1.0); }) && Throws20([&] { FlatLinkedFaces(two, 0, std::nan("")); }) &&
                    !Throws20([&] { FlatLinkedFaces(two, 1, 0.0); }),
                "FlatLinkedFaces: seed -1 and seed 2 (the face count), a negative or NaN angle are refused; the last face with angle 0 is fine");
  const Mesh tri = Build20({{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {1, 1, 0}}, {{0, 1, 2}, {1, 3, 2}});
  d8test::Check(FlatLinkedFaces(tri, 1, 0.0) == std::vector<int>({0, 1}) && FlatLinkedFacesFrom(tri, 0, 0.0, FlatReference::Seed) == std::vector<int>({0, 1}), "two coplanar triangles are one flat region at angle 0 from either seed");
}

// D8-BLENDER-SPLIT-0153 (Select Shortest Path with Face Stepping): vertex indices are checked against the vertex count, for the start and the end, in both path functions
// (index -1 and the count itself are refused, the last vertex is fine).
D8_EXTRA_TEST(Sq20R1ShortestPathChecksBothVertexIndices) {
  const Mesh m = Build20({{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}}, {{0, 1, 2, 3}});
  const int n = m.raw().m_V.Count();
  d8test::Check(n == 4, "the quad has four vertices");
  d8test::Check(Throws20([&] { ShortestEdgePath(m, -1, 1); }) && Throws20([&] { ShortestEdgePath(m, 0, -1); }) && Throws20([&] { ShortestEdgePath(m, n, 1); }) && Throws20([&] { ShortestEdgePath(m, 0, n); }) &&
                    !Throws20([&] { ShortestEdgePath(m, n - 1, 0); }) && !Throws20([&] { ShortestEdgePath(m, 0, n - 1); }),
                "ShortestEdgePath: start or end -1 or equal to the vertex count is refused, the last vertex is fine");
  d8test::Check(Throws20([&] { ShortestVertexPathAcrossFaces(m, -1, 1); }) && Throws20([&] { ShortestVertexPathAcrossFaces(m, 0, -1); }) && Throws20([&] { ShortestVertexPathAcrossFaces(m, n, 1); }) &&
                    Throws20([&] { ShortestVertexPathAcrossFaces(m, 0, n); }) && !Throws20([&] { ShortestVertexPathAcrossFaces(m, n - 1, 0); }) && !Throws20([&] { ShortestVertexPathAcrossFaces(m, 0, n - 1); }),
                "ShortestVertexPathAcrossFaces: start or end -1 or equal to the vertex count is refused, the last vertex is fine");
  // across the quad the diagonal 0 -> 2 (sqrt 2) beats the two sides (2); with hop count the diagonal is one step, too
  d8test::Check(ShortestVertexPathAcrossFaces(m, 0, 2) == std::vector<int>({0, 2}) && ShortestVertexPathAcrossFaces(m, 0, 2, true) == std::vector<int>({0, 2}) && ShortestEdgePath(m, 0, 2).size() == 3, "the quad's diagonal is one step across the face and two steps along edges");
}

// D8-BLENDER-SPLIT-0133 (Recalculate Normals): a closed piece is judged as one piece even when the face numbering makes the walk over the shared edges go from a
// higher-numbered face to a lower-numbered neighbour that has not been met yet, and a piece that does not contain the origin is judged by its true signed volume
// (a lone face of such a piece would be judged by the pyramid it makes with the origin, which has the wrong sign for the faces that look at the origin).
// Box [20,30]^3 (volume 1000, centre (25,25,25)), faces listed top, bottom, front, right, back, left (numbers 0..5): the top touches only the four sides, so the
// bottom (1), whose outward normal (0,0,-1) looks toward the origin, is reached from a side (2..5) that has a larger number. Outward windings (seen from outside): bottom z = 20 (0,3,2,1), top z = 30 (4,5,6,7), front y = 20
// (0,1,5,4), right x = 30 (1,2,6,5), back y = 30 (2,3,7,6), left x = 20 (3,0,4,7); each normal is checked by hand: front (1,0,0) x (0,0,1) = (0,-1,0), top (1,0,0) x (0,1,0) =
// (0,0,1). The expectations below are computed here by the divergence theorem: volume = 1/3 sum (point on face . area vector), area vector of a quad = 1/2 (v2 - v0) x (v3 - v1),
// and a face looks outward when its area vector has a positive dot product with (face centre - box centre). Bottom, front and left are listed reversed.
D8_EXTRA_TEST(Sq20R1RecalculateNormalsJudgesAFarAwayBoxWithShuffledFacesAsOnePiece) {
  const std::vector<std::vector<double>> v = {{20, 20, 20}, {30, 20, 20}, {30, 30, 20}, {20, 30, 20}, {20, 20, 30}, {30, 20, 30}, {30, 30, 30}, {20, 30, 30}};
  const std::vector<std::vector<int>> good = {{4, 5, 6, 7}, {0, 3, 2, 1}, {0, 1, 5, 4}, {1, 2, 6, 5}, {2, 3, 7, 6}, {3, 0, 4, 7}};
  std::vector<std::vector<int>> bad = good;
  for (int f : {1, 2, 5}) std::reverse(bad[static_cast<size_t>(f)].begin(), bad[static_cast<size_t>(f)].end());
  struct Result { double volume; bool all_out; bool all_in; };
  auto measure = [&](const Mesh& m) {
    Result r{0.0, true, true};
    for (int fi = 0; fi < m.raw().m_F.Count(); ++fi) {
      const ON_MeshFace& f = m.raw().m_F[fi];
      double p[4][3];
      for (int k = 0; k < 4; ++k) {
        const ON_3fPoint q = m.raw().m_V[f.vi[k]];
        p[k][0] = q.x; p[k][1] = q.y; p[k][2] = q.z;
      }
      const double d1[3] = {p[2][0] - p[0][0], p[2][1] - p[0][1], p[2][2] - p[0][2]}, d2[3] = {p[3][0] - p[1][0], p[3][1] - p[1][1], p[3][2] - p[1][2]};
      const double av[3] = {0.5 * (d1[1] * d2[2] - d1[2] * d2[1]), 0.5 * (d1[2] * d2[0] - d1[0] * d2[2]), 0.5 * (d1[0] * d2[1] - d1[1] * d2[0])};
      r.volume += (p[0][0] * av[0] + p[0][1] * av[1] + p[0][2] * av[2]) / 3.0;
      double c[3] = {0, 0, 0};
      for (int k = 0; k < 4; ++k)
        for (int j = 0; j < 3; ++j) c[j] += p[k][j] / 4.0;
      const double out = av[0] * (c[0] - 25) + av[1] * (c[1] - 25) + av[2] * (c[2] - 25);
      r.all_out = r.all_out && out > 0;
      r.all_in = r.all_in && out < 0;
    }
    return r;
  };
  const Result in0 = measure(Build20(v, good)), in1 = measure(Build20(v, bad));
  d8test::Check(std::abs(in0.volume - 1000.0) < 1e-6 && in0.all_out, "fixture: the outward box has volume +1000 and every face looks out");
  d8test::Check(!in1.all_out && !in1.all_in, "fixture: with bottom, front and left reversed some faces look out and some look in");
  const Result o = measure(RecalculateNormals(Build20(v, bad), false));
  d8test::Check(o.all_out && std::abs(o.volume - 1000.0) < 1e-6, "outside: all six faces of the far away box look out and the volume is +1000");
  const Result i = measure(RecalculateNormals(Build20(v, bad), true));
  d8test::Check(i.all_in && std::abs(i.volume + 1000.0) < 1e-6, "inside: all six faces of the far away box look in and the volume is -1000");
}
