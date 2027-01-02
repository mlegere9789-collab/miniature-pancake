// SQ20 r4 test repair, mesh rows. Every expected value is derived in the comment above its check from the definition of the operation (connectivity of faces across shared edges),
// never from an output of the code under test.
#include <set>
#include <stdexcept>
#include <vector>

#include "dino8/kernel/geom_ops.h"
#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_sq15b.h"
#include "sq10_mesh_support.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;
using namespace sq10;

using V = std::vector<int>;

}  // namespace

// D8-BLENDER-SPLIT-7202 (Select Linked with delimit options): "the seed is always in the result" also when every edge of the seed is delimited, and faces that touch the seed only
// at a corner are not linked. Definition: a face is linked to the seed when a chain of faces joins them, each pair sharing an EDGE that is not delimited; a seed whose four edges are all
// delimited has no such chain, so the answer is the seed alone. Fixture one: the 3 x 3 sheet (face id 3 j + i, vertex id 4 j + i), centre face 4 = vertices 5, 6, 10, 9, its edges
// 5-6, 6-10, 9-10, 5-9. All four marked as seams (or as sharp edges) -> {4} with the matching flag; a material list 0 everywhere except 1 at the centre -> {4} with the material flag;
// and the same four marks without the flag change nothing (all 9 faces).
D8_EXTRA_TEST(Sq20R4SelectLinkedKeepsTheSeedWhenEveryEdgeIsDelimited) {
  const Mesh sheet = FlatSheet(3, 1.0);
  const std::set<MeshEdgeKey> ring = {{5, 6}, {6, 10}, {9, 10}, {5, 9}};
  V all(9);
  for (int i = 0; i < 9; ++i) all[static_cast<size_t>(i)] = i;
  LinkedDelimit s, h, m, none;
  s.seam = true;
  h.sharp = true;
  m.material = true;
  V mat(9, 0);
  mat[4] = 1;
  d8test::Check(LinkedFacesDelimited(sheet, 4, s, ring, {}, {}) == V({4}), "seed ringed by seams with the seam flag: the result is the seed alone");
  d8test::Check(LinkedFacesDelimited(sheet, 4, h, {}, ring, {}) == V({4}), "seed ringed by sharp edges with the sharp flag: the result is the seed alone");
  d8test::Check(LinkedFacesDelimited(sheet, 4, m, {}, {}, mat) == V({4}), "seed of another material than all its neighbours with the material flag: the result is the seed alone");
  d8test::Check(LinkedFacesDelimited(sheet, 4, none, ring, ring, mat) == all, "the same marks with no flag set: all 9 faces");
  // one marked edge of the ring missing: the seed leaks through the open edge 9-10 into face 7 and from there into everything the seam ring does not shield: all 9 faces.
  d8test::Check(LinkedFacesDelimited(sheet, 4, s, {{5, 6}, {6, 10}, {5, 9}}, {}, {}) == all, "a ring with one edge missing leaks: all 9 faces");
  // a single quad with its four edges delimited: the corner vertices 0, 1, 2, 3 of FlatSheet(1) give the edges 0-1, 1-3, 2-3, 0-2.
  const Mesh one = FlatSheet(1, 1.0);
  d8test::Check(LinkedFacesDelimited(one, 0, s, {{0, 1}, {1, 3}, {2, 3}, {0, 2}}, {}, {}) == V({0}), "a single quad with every edge a seam: the seed alone");
}

// D8-BLENDER-SPLIT-7202, pieces that meet in one vertex only. Quad 0 = vertices 0, 1, 2, 3 and triangle 1 = vertices 4, 1, 5: they share the vertex 1 but no edge (the edges of the quad
// are 0-1, 1-2, 2-3, 3-0 and those of the triangle 4-1, 1-5, 5-4; no pair is equal), so a walk across shared edges from either one never reaches the other: {0} and {1}. The same
// holds with the triangle first and the quad second, and for a fan of two quads that share only the vertex 1.
D8_EXTRA_TEST(Sq20R4SelectLinkedDoesNotJoinFacesThatShareOnlyAVertex) {
  Mesh a;
  for (int i = 0; i < 6; ++i) a.raw().m_V.Append(ON_3fPoint(float(i), float(i * i % 5), 0.0f));
  AddQuad(a, 0, 1, 2, 3);
  AddTri(a, 4, 1, 5);
  LinkedDelimit none, s;
  s.seam = true;
  d8test::Check(LinkedFacesDelimited(a, 0, none, {}, {}, {}) == V({0}) && LinkedFacesDelimited(a, 1, none, {}, {}, {}) == V({1}), "quad and triangle sharing only a vertex are two separate pieces");
  d8test::Check(LinkedFacesDelimited(a, 0, s, {{0, 1}}, {}, {}) == V({0}), "with a delimit flag set the pieces stay separate as well");
  Mesh b;
  for (int i = 0; i < 6; ++i) b.raw().m_V.Append(ON_3fPoint(float(i), float(i * i % 5), 0.0f));
  AddTri(b, 4, 1, 5);
  AddQuad(b, 0, 1, 2, 3);
  d8test::Check(LinkedFacesDelimited(b, 0, none, {}, {}, {}) == V({0}) && LinkedFacesDelimited(b, 1, none, {}, {}, {}) == V({1}), "triangle then quad sharing only a vertex: separate pieces");
  Mesh c;
  for (int i = 0; i < 7; ++i) c.raw().m_V.Append(ON_3fPoint(float(i), float(i * i % 5), 0.0f));
  AddQuad(c, 0, 1, 2, 3);
  AddQuad(c, 4, 5, 1, 6);
  d8test::Check(LinkedFacesDelimited(c, 0, none, {}, {}, {}) == V({0}) && LinkedFacesDelimited(c, 1, none, {}, {}, {}) == V({1}), "two quads sharing only a vertex: separate pieces");
}

// D8-AUTOCAD-SOLID3D-0053 (planar outlines to a mesh). The outline is accepted when every corner lies within the planarity tolerance of the best plane, "within" including the equal case:
// the unit square in the plane z = 0 has every corner at distance exactly 0 from that plane (the z coordinates are all 0), so a tolerance of exactly 0 accepts it: two triangles of area
// 1/2 each, total area 1, all facing +z (right-hand rule of the counter-clockwise outline). The same tolerance 0 refuses the square with one corner lifted by 0.25: the plane through
// the four corners cannot contain all of them (a lifted corner of a square is off the mean plane), so some corner is at a positive distance.
D8_EXTRA_TEST(Sq20R4ClosedPolylineAcceptsAnExactlyPlanarOutlineAtZeroTolerance) {
  const std::vector<Point3d> sq = {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(1, 1, 0), Point3d(0, 1, 0)};
  const Mesh m = MeshFromClosedPolyline(sq, 0.0);
  bool up = m.raw().m_F.Count() == 2;
  for (int f = 0; f < m.raw().m_F.Count(); ++f) {
    const std::vector<int> rr = Ring(m, f);
    const Vector3d nrm = ON_CrossProduct(Vtx(m, rr[1]) - Vtx(m, rr[0]), Vtx(m, rr[2]) - Vtx(m, rr[0]));
    up = up && nrm.z > 0 && Near(0.5 * nrm.Length(), 0.5, 1e-9);
  }
  d8test::Check(up && Near(TotalArea(m), 1.0, 1e-9), "a square in z = 0 at planarity tolerance 0: two upward triangles of area 1/2");
  std::vector<Point3d> lifted = sq;
  lifted[2] = Point3d(1, 1, 0.25);
  bool refused = false;
  try {
    MeshFromClosedPolyline(lifted, 0.0);
  } catch (const std::invalid_argument&) {
    refused = true;
  }
  d8test::Check(refused, "a square with one corner lifted 0.25 is refused at planarity tolerance 0");
}
