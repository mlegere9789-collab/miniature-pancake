// SQ22 repair squad r1: extra assertions for the mesh-edit rows D8-BLENDER-SPLIT-0198 (Shade Smooth by Angle), D8-BLENDER-SPLIT-0124 (Select Linked Flat Faces with a
// seed or neighbour reference) and D8-BLENDER-SPLIT-0153 (Select Shortest Path with Face Stepping). Oracles are written from the geometry before the code is read.
//
// (A) A hinge of two triangles that share an edge along a unit axis a, the second one turned about the edge so that the normals differ by exactly theta. For faces
//     (P, Q, R1) and (Q, P, R2) with Q - P = 2a, R1 - P = w1 (a unit vector perpendicular to a) and R2 - P = w2 = cos(phi) w1 + sin(phi) (a x w1): the normals are
//     n1 = 2 a x w1 and n2 = -2 a x w2, and a x w2 is a x w1 turned about a by phi, so the angle between n1 and n2 is pi - phi. Choosing phi = pi - theta makes the
//     normal angle theta by construction, for ANY axis: along x, y, z and three oblique axes. An edge between faces whose normals differ by theta is sharp when the
//     threshold is below theta and not sharp when it is above. The measure is the angle between the normals, so a rotation of the whole hinge does not change it.
// (B) Flat selection on triangles: a square of 2 x 2 cells with every cell cut into two triangles is one plane, so every triangle is flat-linked to every other at any
//     angle from 1 degree; a neighbour that is reached only across the FIRST edge of the seed polygon is still reached; a face index outside the mesh is refused.
// (C) Shortest paths on a lattice of 4 x 3 quads with spacing h: along edges only the corner-to-corner path takes 7 steps of length 7h; with face stepping 3 diagonals and
//     one step along x, 3 sqrt(2) h + h, and a vertex index equal to the vertex count or below zero is refused as `from` and as `to`.
#include <cmath>
#include <limits>
#include <stdexcept>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_edit.h"
#include "test_registry.h"

namespace {
using dino8::kernel::Mesh;
using dino8::kernel::MeshEdgeKey;

constexpr double kPiR1 = 3.14159265358979323846;

struct V3 { double x, y, z; };
V3 Cross3(const V3& a, const V3& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
V3 Unit3(const V3& a) { const double n = std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z); return {a.x / n, a.y / n, a.z / n}; }

Mesh BuildR1(const std::vector<V3>& v, const std::vector<std::vector<int>>& faces) {
  Mesh m;
  for (const V3& p : v) m.raw().m_V.Append(ON_3fPoint(static_cast<float>(p.x), static_cast<float>(p.y), static_cast<float>(p.z)));
  for (const auto& f : faces) {
    ON_MeshFace face;
    face.vi[0] = f[0];
    face.vi[1] = f[1];
    face.vi[2] = f[2];
    face.vi[3] = f.size() == 4 ? f[3] : f[2];
    m.raw().m_F.Append(face);
  }
  return m;
}

template <class F>
bool ThrowsInvalid(F f) {
  try {
    f();
  } catch (const std::invalid_argument&) {
    return true;
  }
  return false;
}

// Two triangles hinged on an edge along the unit axis `a`, normals differing by `theta` radians (see (A)).
Mesh Hinge(const V3& axis, double theta) {
  const V3 a = Unit3(axis);
  const V3 helper = std::fabs(a.x) < 0.9 ? V3{1, 0, 0} : V3{0, 1, 0};
  const V3 w1 = Unit3(Cross3(a, helper));  // perpendicular to a
  const V3 aw1 = Cross3(a, w1);
  const double phi = kPiR1 - theta;
  const V3 w2 = {std::cos(phi) * w1.x + std::sin(phi) * aw1.x, std::cos(phi) * w1.y + std::sin(phi) * aw1.y, std::cos(phi) * w1.z + std::sin(phi) * aw1.z};
  const V3 P = {0, 0, 0}, Q = {2 * a.x, 2 * a.y, 2 * a.z};
  const V3 R1 = w1, R2 = w2;
  return BuildR1({P, Q, R1, R2}, {{0, 1, 2}, {1, 0, 3}});
}

}  // namespace

D8_EXTRA_TEST(Sq22R1ShadeSmoothMeasuresTheNormalAngleOfAHingeAboutAnyAxis) {
  using dino8::kernel::ShadeSmoothByAngle;
  using dino8::kernel::SharpMeshEdges;
  const V3 axes[] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {1, 1, 1}, {1, 2, 2}, {-2, 1, -2}, {0, 1, 1}, {3, -1, 0.5}};
  const double thetas[] = {25.0, 40.0, 75.0, 130.0};
  const std::vector<MeshEdgeKey> hinge_edge = {{0, 1}};
  for (const V3& axis : axes)
    for (double theta : thetas) {
      const Mesh m = Hinge(axis, theta * kPiR1 / 180.0);
      const bool below = SharpMeshEdges(m, theta - 1.0) == hinge_edge;
      const bool above = SharpMeshEdges(m, theta + 1.0).empty();
      d8test::Check(below, "the shared edge of a hinge whose normals differ by theta is sharp for a threshold 1 degree below theta, for every axis of the hinge");
      d8test::Check(above, "the shared edge of a hinge whose normals differ by theta is not sharp for a threshold 1 degree above theta, for every axis of the hinge");
      const auto r = ShadeSmoothByAngle(m, theta - 1.0, false, {});
      d8test::Check(r.smooth && r.sharp_edges == hinge_edge, "Shade Smooth by Angle sets the smooth flag and marks the hinge edge below theta");
      const auto r2 = ShadeSmoothByAngle(m, theta + 1.0, false, {});
      d8test::Check(r2.smooth && r2.sharp_edges.empty(), "Shade Smooth by Angle sets the smooth flag and marks nothing above theta");
      // keep-sharp: an old mark on the hinge edge (given in the other vertex order) stays above theta, an old mark on a non-edge is dropped
      const auto r3 = ShadeSmoothByAngle(m, theta + 1.0, true, {{1, 0}, {2, 3}});
      d8test::Check(r3.sharp_edges == hinge_edge, "with Keep Sharp Edges the earlier mark on the hinge edge stays and the mark on a non-edge is dropped");
    }
  // A hinge folded flat back on itself (the two normals are exactly opposite, 180 degrees apart) is sharp at any threshold below 180: the angle between opposite unit normals
  // is pi however the rounding of their dot product falls (a dot of -1.0000000000000002 is -1). Many axes, so that the dot product lands on both sides of -1.
  int folded_ok = 0, folded_all = 0;
  for (int k = 0; k < 64; ++k) {
    const V3 axis = {std::cos(0.7 * k) + 0.05, std::sin(1.3 * k), std::cos(2.9 * k) + 0.1};
    const Mesh m = Hinge(axis, kPiR1);
    ++folded_all;
    if (SharpMeshEdges(m, 179.0) == hinge_edge && ShadeSmoothByAngle(m, 179.0, false, {}).sharp_edges == hinge_edge && SharpMeshEdges(m, 180.0).empty()) ++folded_ok;
  }
  d8test::Check(folded_ok == folded_all, "a hinge folded back by 180 degrees is sharp at 179 and not sharp at 180, for 64 different axes");
}

D8_EXTRA_TEST(Sq22R1FlatLinkedFacesOnTrianglesAcrossTheFirstEdgeAndWithBadSeeds) {
  using dino8::kernel::FlatLinkedFaces;
  using dino8::kernel::FlatLinkedFacesFrom;
  using dino8::kernel::FlatReference;
  // A 3 x 3 vertex square (spacing 1) cut into 8 triangles, all in the plane z = 0.
  std::vector<V3> v;
  for (int j = 0; j < 3; ++j)
    for (int i = 0; i < 3; ++i) v.push_back({static_cast<double>(i), static_cast<double>(j), 0.0});
  std::vector<std::vector<int>> tris;
  for (int j = 0; j < 2; ++j)
    for (int i = 0; i < 2; ++i) {
      const int a = 3 * j + i, b = a + 1, c = a + 4, d = a + 3;
      tris.push_back({a, b, c});
      tris.push_back({a, c, d});
    }
  const Mesh sheet = BuildR1(v, tris);
  const std::vector<int> all = {0, 1, 2, 3, 4, 5, 6, 7};
  for (int seed = 0; seed < 8; ++seed) {
    d8test::Check(FlatLinkedFaces(sheet, seed, 1.0) == all, "every triangle of a flat triangulated square is flat-linked to every other (neighbour reference)");
    d8test::Check(FlatLinkedFacesFrom(sheet, seed, 1.0, FlatReference::Seed) == all, "every triangle of a flat triangulated square is flat-linked to every other (seed reference)");
  }
  // The neighbour is reached across the first edge (k = 0) of the seed polygon only: T0 = (P Q R) and T1 = (Q P S) share the edge P-Q, the first edge of T0; both are
  // in the plane z = 0 with the normal +z (T1 = (Q-P)... listed as Q P S, so its normal is (P-Q) x (S-Q) = +z too).
  const Mesh pair = BuildR1({{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, -1, 0}}, {{0, 1, 2}, {1, 0, 3}});
  d8test::Check(FlatLinkedFacesFrom(pair, 0, 5.0, FlatReference::Seed) == std::vector<int>({0, 1}), "a coplanar neighbour across the first edge of the seed face is linked (seed reference)");
  d8test::Check(FlatLinkedFacesFrom(pair, 0, 5.0, FlatReference::Neighbour) == std::vector<int>({0, 1}), "a coplanar neighbour across the first edge of the seed face is linked (neighbour reference)");
  d8test::Check(FlatLinkedFaces(pair, 1, 5.0) == std::vector<int>({0, 1}), "the same from the other seed");
  // Bad seeds are refused by every entry point, also a seed equal to the face count.
  d8test::Check(ThrowsInvalid([&] { FlatLinkedFaces(pair, -1, 5.0); }) && ThrowsInvalid([&] { FlatLinkedFaces(pair, 2, 5.0); }),
                "FlatLinkedFaces refuses a seed face of -1 and a seed equal to the face count");
  d8test::Check(ThrowsInvalid([&] { FlatLinkedFacesFrom(pair, -1, 5.0, FlatReference::Neighbour); }) && ThrowsInvalid([&] { FlatLinkedFacesFrom(pair, 2, 5.0, FlatReference::Neighbour); }),
                "the neighbour reference refuses the same seeds");
  d8test::Check(ThrowsInvalid([&] { FlatLinkedFacesFrom(pair, -1, 5.0, FlatReference::Seed); }) && ThrowsInvalid([&] { FlatLinkedFacesFrom(pair, 2, 5.0, FlatReference::Seed); }),
                "the seed reference refuses the same seeds");
  // A fold of 40 degrees between the two triangles: not linked at 30, linked at 50, in either reference (the angle is between the normals, here exactly 40).
  const Mesh fold = Hinge({0, 1, 0}, 40.0 * kPiR1 / 180.0);
  // A hinge folded back on itself by 180 degrees is linked only when the limit is 180 (opposite unit normals are exactly pi apart whatever the rounding of their dot product),
  // for 64 different axes, in both references.
  int back_ok = 0;
  for (int k = 0; k < 64; ++k) {
    const V3 axis = {std::cos(0.7 * k) + 0.05, std::sin(1.3 * k), std::cos(2.9 * k) + 0.1};
    const Mesh m = Hinge(axis, kPiR1);
    if (FlatLinkedFaces(m, 0, 179.0) == std::vector<int>({0}) && FlatLinkedFaces(m, 0, 180.0) == std::vector<int>({0, 1}) && FlatLinkedFacesFrom(m, 1, 179.0, FlatReference::Seed) == std::vector<int>({1}) &&
        FlatLinkedFacesFrom(m, 1, 180.0, FlatReference::Seed) == std::vector<int>({0, 1}))
      ++back_ok;
  }
  d8test::Check(back_ok == 64, "a hinge folded back by 180 degrees is linked at the limit 180 and not at 179, for 64 different axes and both references");
  d8test::Check(FlatLinkedFaces(fold, 0, 30.0) == std::vector<int>({0}) && FlatLinkedFaces(fold, 0, 50.0) == std::vector<int>({0, 1}) &&
                    FlatLinkedFacesFrom(fold, 1, 30.0, FlatReference::Seed) == std::vector<int>({1}) && FlatLinkedFacesFrom(fold, 1, 50.0, FlatReference::Seed) == std::vector<int>({0, 1}),
                "a 40 degree fold between two triangles separates them at 30 and links them at 50");
}

namespace {
// A lattice of 4 x 3 quads, spacing h, vertex (i, j) = 5 j + i.
Mesh Lattice(double h) {
  std::vector<V3> v;
  for (int j = 0; j <= 3; ++j)
    for (int i = 0; i <= 4; ++i) v.push_back({h * i, h * j, 0.0});
  std::vector<std::vector<int>> faces;
  for (int j = 0; j < 3; ++j)
    for (int i = 0; i < 4; ++i) faces.push_back({j * 5 + i, j * 5 + i + 1, (j + 1) * 5 + i + 1, (j + 1) * 5 + i});
  return BuildR1(v, faces);
}
double PathLength(const std::vector<int>& path, double h) {
  double len = 0.0;
  for (size_t k = 1; k < path.size(); ++k) {
    const double dx = h * (path[k] % 5 - path[k - 1] % 5), dy = h * (path[k] / 5 - path[k - 1] / 5);
    len += std::sqrt(dx * dx + dy * dy);
  }
  return len;
}
}  // namespace

D8_EXTRA_TEST(Sq22R1ShortestPathOnAFineLatticeAndWithOutOfRangeVertices) {
  using dino8::kernel::ShortestEdgePath;
  using dino8::kernel::ShortestVertexPathAcrossFaces;
  for (double h : {1.0, 0.01, 0.2, 30.0}) {
    const Mesh grid = Lattice(h);
    const std::vector<int> along = ShortestEdgePath(grid, 0, 19, false);
    d8test::Check(along.size() == 8 && along.front() == 0 && along.back() == 19 && std::fabs(PathLength(along, h) - 7.0 * h) < 1e-9 * (1.0 + h),
                  "along edges the corner-to-corner path takes 7 steps of total length 7 h, for every spacing h");
    const std::vector<int> hops = ShortestEdgePath(grid, 0, 19, true);
    d8test::Check(hops.size() == 8 && hops.front() == 0 && hops.back() == 19, "by hop count the edge path takes 7 steps whatever the spacing");
    const std::vector<int> faces = ShortestVertexPathAcrossFaces(grid, 0, 19, false);
    d8test::Check(faces.size() == 5 && faces.front() == 0 && faces.back() == 19 && std::fabs(PathLength(faces, h) - (3.0 * std::sqrt(2.0) + 1.0) * h) < 1e-9 * (1.0 + h),
                  "with face stepping the path takes 4 steps of total length 3 sqrt(2) h + h, for every spacing h");
    const std::vector<int> fhops = ShortestVertexPathAcrossFaces(grid, 0, 19, true);
    d8test::Check(fhops.size() == 5 && fhops.front() == 0 && fhops.back() == 19, "by hop count the face-stepping path takes 4 steps whatever the spacing");
    // a one-step path and the path of a vertex to itself
    d8test::Check(ShortestVertexPathAcrossFaces(grid, 0, 6, false) == std::vector<int>({0, 6}) && ShortestVertexPathAcrossFaces(grid, 7, 7, false) == std::vector<int>({7}),
                  "the diagonal of one quad is one step; a vertex to itself is that vertex");
  }
  const Mesh grid = Lattice(1.0);
  const int n = 20;
  for (const bool topo : {false, true}) {
    d8test::Check(ThrowsInvalid([&] { ShortestEdgePath(grid, 0, n, topo); }) && ThrowsInvalid([&] { ShortestEdgePath(grid, 0, -1, topo); }) &&
                      ThrowsInvalid([&] { ShortestEdgePath(grid, n, 0, topo); }) && ThrowsInvalid([&] { ShortestEdgePath(grid, -1, 0, topo); }),
                  "ShortestEdgePath refuses a start or an end that is -1 or equal to the vertex count");
    d8test::Check(ThrowsInvalid([&] { ShortestVertexPathAcrossFaces(grid, 0, n, topo); }) && ThrowsInvalid([&] { ShortestVertexPathAcrossFaces(grid, 0, -1, topo); }) &&
                      ThrowsInvalid([&] { ShortestVertexPathAcrossFaces(grid, n, 0, topo); }) && ThrowsInvalid([&] { ShortestVertexPathAcrossFaces(grid, -1, 0, topo); }),
                  "ShortestVertexPathAcrossFaces refuses a start or an end that is -1 or equal to the vertex count");
    d8test::Check(!ThrowsInvalid([&] { ShortestEdgePath(grid, 0, n - 1, topo); }) && !ThrowsInvalid([&] { ShortestVertexPathAcrossFaces(grid, n - 1, 0, topo); }),
                  "the last vertex index is valid");
  }
  // Two disjoint squares have no path between them, in either function.
  const Mesh two = BuildR1({{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}, {5, 0, 0}, {6, 0, 0}, {6, 1, 0}, {5, 1, 0}}, {{0, 1, 2, 3}, {4, 5, 6, 7}});
  d8test::Check(ShortestEdgePath(two, 0, 5, false).empty() && ShortestVertexPathAcrossFaces(two, 0, 5, true).empty(), "vertices of two disjoint squares have no path");
}

D8_EXTRA_TEST(Sq22R1FlatLinkedFacesRefuseAnAngleThatIsNegativeOrNotFinite) {
  using dino8::kernel::FlatLinkedFaces;
  using dino8::kernel::FlatLinkedFacesFrom;
  using dino8::kernel::FlatReference;
  // The limit is an angle between 0 and 180 degrees: a negative or a non-finite one names no limit and is refused by every entry point (NaN, +inf, -inf and -0.5 are each
  // refused on their own, so a guard that asks for both conditions at once does not pass).
  const Mesh pair = BuildR1({{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, -1, 0}}, {{0, 1, 2}, {1, 0, 3}});
  const double bad[] = {-0.5, -1e-9, std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity(), -std::numeric_limits<double>::infinity()};
  for (double a : bad) {
    d8test::Check(ThrowsInvalid([&] { FlatLinkedFaces(pair, 0, a); }), "FlatLinkedFaces refuses a negative or non-finite angle");
    d8test::Check(ThrowsInvalid([&] { FlatLinkedFacesFrom(pair, 0, a, FlatReference::Seed); }), "the seed reference refuses a negative or non-finite angle");
    d8test::Check(ThrowsInvalid([&] { FlatLinkedFacesFrom(pair, 0, a, FlatReference::Neighbour); }), "the neighbour reference refuses a negative or non-finite angle");
  }
  d8test::Check(!ThrowsInvalid([&] { FlatLinkedFaces(pair, 0, 0.0); }) && FlatLinkedFaces(pair, 0, 0.0) == std::vector<int>({0, 1}), "an angle of exactly 0 is a limit: the two coplanar triangles are linked");
}

D8_EXTRA_TEST(Sq22R1ShortestPathHopCountsOnABandOfQuadsAndOnASingleQuad) {
  using dino8::kernel::ShortestEdgePath;
  using dino8::kernel::ShortestVertexPathAcrossFaces;
  // A single unit quad 0 1 2 3: vertices 0 and 3 are joined by the last edge of the face (3 -> 0), so the edge path is the one step {0, 3}, 1 hop and length 1 (and not the three
  // steps round the other way).
  const Mesh quad = BuildR1({{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}}, {{0, 1, 2, 3}});
  d8test::Check(ShortestEdgePath(quad, 0, 3, false) == std::vector<int>({0, 3}) && ShortestEdgePath(quad, 0, 3, true) == std::vector<int>({0, 3}) && ShortestEdgePath(quad, 3, 0, false) == std::vector<int>({3, 0}),
                "on one quad the last edge joins vertices 0 and 3 in a single step");
  d8test::Check(ShortestVertexPathAcrossFaces(quad, 1, 3, true) == std::vector<int>({1, 3}) && ShortestVertexPathAcrossFaces(quad, 0, 2, false) == std::vector<int>({0, 2}), "face stepping crosses a quad's diagonal in one step");
  // A closed band of 8 quads: outer ring 0..7 on a circle of radius 3 in z = 0, inner ring 8..15 above it at z = 1, faces (i, i+1, 8+i+1, 8+i) with indices mod 8. Going round the
  // ring the way that is shorter is the only shortest way: from 0 to 5 that is 0 7 6 5 (3 hops of one chord 2 R sin(pi/8) each, the 5-hop way round the other side is longer).
  const double pi = kPiR1;
  std::vector<V3> v;
  for (int level = 0; level < 2; ++level)
    for (int i = 0; i < 8; ++i) v.push_back({3.0 * std::cos(i * pi / 4.0), 3.0 * std::sin(i * pi / 4.0), static_cast<double>(level)});
  std::vector<std::vector<int>> faces;
  for (int i = 0; i < 8; ++i) faces.push_back({i, (i + 1) % 8, 8 + (i + 1) % 8, 8 + i});
  const Mesh band = BuildR1(v, faces);
  const std::vector<int> expected = {0, 7, 6, 5};
  d8test::Check(ShortestEdgePath(band, 0, 5, true) == expected, "by hop count the edge path round the short side of a ring of quads takes 3 steps");
  d8test::Check(ShortestEdgePath(band, 0, 5, false) == expected, "by distance the edge path round the short side of a ring of quads is the 3 chords 0 7 6 5");
  d8test::Check(ShortestEdgePath(band, 5, 0, true) == std::vector<int>({5, 6, 7, 0}), "the reverse path is the same chain");
  const std::vector<int> stepping = ShortestVertexPathAcrossFaces(band, 0, 5, true);
  d8test::Check(stepping.size() == 4 && stepping.front() == 0 && stepping.back() == 5, "by hop count the face-stepping path takes 3 steps (a quad spans two neighbours of the ring)");
  const std::vector<int> opposite = ShortestVertexPathAcrossFaces(band, 0, 4, true);
  d8test::Check(opposite.size() == 5 && opposite.front() == 0 && opposite.back() == 4, "to the vertex opposite on the ring face stepping needs 4 steps, whichever side is taken");
}
