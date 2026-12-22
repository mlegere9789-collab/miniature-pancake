// SQ27 mesh squad: Disjoint Mesh (Mesh::SplitDisjointPieces). The fixture is built from closed-form pieces (a cube, a tetrahedron, a triangle, two triangles that only touch at a
// corner, an unused vertex); the expected piece counts, vertex counts, face counts and positions are worked out by hand from it.
#include <algorithm>
#include <cmath>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "sq10_mesh_support.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel;
using sq10::AddQuad;
using sq10::AddTri;
using sq10::Near;

struct Pos {
  float x, y, z;
};

Pos At(const Mesh& m, int i) {
  const ON_3fPoint& p = m.raw().m_V[i];
  return Pos{p.x, p.y, p.z};
}

bool SamePos(const Pos& a, const Pos& b) { return a.x == b.x && a.y == b.y && a.z == b.z; }

// Positions of the corners of face f, in corner order.
std::vector<Pos> Corners(const Mesh& m, int f) {
  const ON_MeshFace& q = m.raw().m_F[f];
  std::vector<Pos> out;
  const int n = q.IsQuad() ? 4 : 3;
  for (int k = 0; k < n; ++k) out.push_back(At(m, q.vi[k]));
  return out;
}

bool SameFace(const Mesh& a, int fa, const Mesh& b, int fb) {
  const std::vector<Pos> ca = Corners(a, fa), cb = Corners(b, fb);
  if (ca.size() != cb.size()) return false;
  for (size_t k = 0; k < ca.size(); ++k) {
    if (!SamePos(ca[k], cb[k])) return false;
  }
  return true;
}

// Cube [0,2]^3 with six outward quads on vertices base .. base + 7 (vertex id = base + x + 2 y + 4 z).
void AddCube(Mesh& m, float x0, float y0, float z0) {
  const int base = m.raw().m_V.Count();
  for (int z = 0; z < 2; ++z)
    for (int y = 0; y < 2; ++y)
      for (int x = 0; x < 2; ++x) m.raw().m_V.Append(ON_3fPoint(x0 + 2.0f * x, y0 + 2.0f * y, z0 + 2.0f * z));
  AddQuad(m, base + 0, base + 2, base + 3, base + 1);
  AddQuad(m, base + 4, base + 5, base + 7, base + 6);
  AddQuad(m, base + 0, base + 1, base + 5, base + 4);
  AddQuad(m, base + 2, base + 6, base + 7, base + 3);
  AddQuad(m, base + 0, base + 4, base + 6, base + 2);
  AddQuad(m, base + 1, base + 3, base + 7, base + 5);
}
}  // namespace

// Clause list for Disjoint Mesh (row D8-GH-CENSUS-0036): (1) a mesh whose faces form several islands, where faces belong to the same island when they are joined through shared edges, is
// split into one mesh per island: the fixture (a cube 8 vertices 6 quads; a tetrahedron 4 vertices 4 triangles; a lone triangle; two triangles that meet only at one corner point; and one
// vertex no face uses) gives 5 pieces with (8, 6), (4, 4), (3, 1), (3, 1), (3, 1) vertices and faces; (2) faces that touch only at a corner are separate islands (the two triangles of the
// bow tie); (3) the pieces come in the order of their first face; (4) every piece keeps its faces in the original order with the original corner order and the exact positions of the
// corners, its vertices are the ones its faces use renumbered from 0 in original order (so the piece's vertex k is the k-th used vertex), and the unused vertex appears in no piece;
// (5) the vertex that no face uses is in no piece (the pieces hold 8 + 4 + 3 + 3 + 3 = 21 vertices: the 20 used source vertices plus the shared bow-tie corner, copied into both of its pieces);
// (6) a mesh that is a single island, and the empty mesh, come back as one piece equal to the source; (7) the source is not changed.
D8_EXTRA_TEST(Sq27DisjointMeshSplitsTheIslandsOfAMesh) {
  Mesh m;
  AddCube(m, 0, 0, 0);  // vertices 0..7, faces 0..5
  const int tet = m.raw().m_V.Count();  // 8
  m.raw().m_V.Append(ON_3fPoint(10, 0, 0));
  m.raw().m_V.Append(ON_3fPoint(12, 0, 0));
  m.raw().m_V.Append(ON_3fPoint(10, 2, 0));
  m.raw().m_V.Append(ON_3fPoint(10, 0, 2));
  AddTri(m, tet + 0, tet + 2, tet + 1);  // faces 6..9
  AddTri(m, tet + 0, tet + 1, tet + 3);
  AddTri(m, tet + 1, tet + 2, tet + 3);
  AddTri(m, tet + 0, tet + 3, tet + 2);
  const int unused = m.raw().m_V.Count();  // 12, a vertex no face uses
  m.raw().m_V.Append(ON_3fPoint(99, 99, 99));
  const int tri = m.raw().m_V.Count();  // 13..15, a lone triangle
  m.raw().m_V.Append(ON_3fPoint(20, 0, 0));
  m.raw().m_V.Append(ON_3fPoint(21, 0, 0));
  m.raw().m_V.Append(ON_3fPoint(20, 1, 0));
  AddTri(m, tri, tri + 1, tri + 2);  // face 10
  const int bow = m.raw().m_V.Count();  // 16..20: a bow tie, corner vertex 16
  m.raw().m_V.Append(ON_3fPoint(30, 0, 0));
  m.raw().m_V.Append(ON_3fPoint(31, 0, 0));
  m.raw().m_V.Append(ON_3fPoint(30, 1, 0));
  m.raw().m_V.Append(ON_3fPoint(29, 0, 0));
  m.raw().m_V.Append(ON_3fPoint(30, -1, 0));
  AddTri(m, bow, bow + 1, bow + 2);  // face 11
  AddTri(m, bow, bow + 3, bow + 4);  // face 12
  d8test::Check(m.raw().m_V.Count() == 21 && m.raw().m_F.Count() == 13 && unused == 12, "fixture: 21 vertices, 13 faces");
  const std::vector<Mesh> pieces = m.SplitDisjointPieces();
  d8test::Check(pieces.size() == 5, "five islands: cube, tetrahedron, lone triangle and the two triangles of the bow tie");
  if (pieces.size() != 5) return;
  const int want_v[5] = {8, 4, 3, 3, 3};
  const int want_f[5] = {6, 4, 1, 1, 1};
  bool counts = true;
  for (int i = 0; i < 5; ++i) {
    if (pieces[static_cast<size_t>(i)].raw().m_V.Count() != want_v[i] || pieces[static_cast<size_t>(i)].raw().m_F.Count() != want_f[i]) counts = false;
  }
  d8test::Check(counts, "pieces in order of their first face have (vertices, faces) (8,6), (4,4), (3,1), (3,1), (3,1)");
  // each piece's faces equal the source faces of its island, same order, same corner positions
  const int first_face[5] = {0, 6, 10, 11, 12};
  bool faces_same = true;
  for (int i = 0; i < 5; ++i) {
    for (int f = 0; f < want_f[i]; ++f) {
      if (!SameFace(pieces[static_cast<size_t>(i)], f, m, first_face[i] + f)) faces_same = false;
    }
  }
  d8test::Check(faces_same, "every piece keeps its faces in the source order with the source corner order and exact positions");
  // vertex renumbering: the cube keeps ids 0..7, the tetrahedron's vertices 8..11 become 0..3, the lone triangle's 13..15 become 0..2, the bow tie's pieces use (16,17,18) and (16,19,20) -> (0,1,2) each
  bool ids = true;
  for (int v = 0; v < 8; ++v) {
    if (!SamePos(At(pieces[0], v), At(m, v))) ids = false;
  }
  for (int v = 0; v < 4; ++v) {
    if (!SamePos(At(pieces[1], v), At(m, tet + v))) ids = false;
  }
  for (int v = 0; v < 3; ++v) {
    if (!SamePos(At(pieces[2], v), At(m, tri + v))) ids = false;
  }
  if (!(SamePos(At(pieces[3], 0), At(m, bow)) && SamePos(At(pieces[3], 1), At(m, bow + 1)) && SamePos(At(pieces[3], 2), At(m, bow + 2)))) ids = false;
  if (!(SamePos(At(pieces[4], 0), At(m, bow)) && SamePos(At(pieces[4], 1), At(m, bow + 3)) && SamePos(At(pieces[4], 2), At(m, bow + 4)))) ids = false;
  d8test::Check(ids, "pieces renumber their vertices from 0 in the original order (the cube 0..7, the tetrahedron 8..11 -> 0..3, the bow-tie corner is copied into both triangles' pieces)");
  const ON_MeshFace& t0 = pieces[1].raw().m_F[0];
  d8test::Check(t0.vi[0] == 0 && t0.vi[1] == 2 && t0.vi[2] == 1 && !t0.IsQuad(), "the tetrahedron's first face {8,10,9} becomes {0,2,1}, still a triangle");
  const ON_MeshFace& q0 = pieces[0].raw().m_F[1];
  d8test::Check(q0.IsQuad() && q0.vi[0] == 4 && q0.vi[1] == 5 && q0.vi[2] == 7 && q0.vi[3] == 6, "the cube's second face stays the quad {4,5,7,6}");
  bool no_unused = true;
  for (const Mesh& p : pieces) {
    for (int v = 0; v < p.raw().m_V.Count(); ++v) {
      const Pos q = At(p, v);
      if (q.x == 99.0f) no_unused = false;
    }
  }
  d8test::Check(no_unused, "the vertex that no face uses is in no piece");
  const double vol = pieces[0].Volume();
  d8test::Check(Near(std::abs(vol), 8.0, 1e-9), "the cube piece has the volume 8 of the cube [0,2]^3");
  d8test::Check(m.raw().m_V.Count() == 21 && m.raw().m_F.Count() == 13, "the source mesh is unchanged");
  {
    Mesh one;
    AddCube(one, 0, 0, 0);
    const std::vector<Mesh> p1 = one.SplitDisjointPieces();
    d8test::Check(p1.size() == 1 && p1[0].raw().m_V.Count() == 8 && p1[0].raw().m_F.Count() == 6, "a single island comes back as one piece equal to the source");
    bool same = p1.size() == 1;
    for (int f = 0; same && f < 6; ++f) {
      if (!SameFace(p1[0], f, one, f)) same = false;
    }
    d8test::Check(same, "the single piece has the source faces");
    const Mesh empty;
    const std::vector<Mesh> p0 = empty.SplitDisjointPieces();
    d8test::Check(p0.size() == 1 && p0[0].raw().m_F.Count() == 0 && p0[0].raw().m_V.Count() == 0, "the empty mesh comes back as one empty piece");
  }
  {
    // two quads that share an edge are one island, two that share only a corner are two: a strip 0-1-2-3 / 4-5-6-7 and a diagonal neighbour
    Mesh s;
    for (int j = 0; j < 3; ++j)
      for (int i = 0; i < 3; ++i) s.raw().m_V.Append(ON_3fPoint(float(i), float(j), 0.0f));
    AddQuad(s, 0, 1, 4, 3);  // lower left
    AddQuad(s, 1, 2, 5, 4);  // lower right shares the edge 1-4
    d8test::Check(s.SplitDisjointPieces().size() == 1, "two quads that share an edge are one island");
    Mesh d;
    for (int j = 0; j < 3; ++j)
      for (int i = 0; i < 3; ++i) d.raw().m_V.Append(ON_3fPoint(float(i), float(j), 0.0f));
    AddQuad(d, 0, 1, 4, 3);  // lower left
    AddQuad(d, 4, 5, 8, 7);  // upper right touches only at the vertex 4
    const std::vector<Mesh> pd = d.SplitDisjointPieces();
    d8test::Check(pd.size() == 2 && pd[0].raw().m_V.Count() == 4 && pd[1].raw().m_V.Count() == 4, "two quads that touch only at a corner are two islands of 4 vertices each");
  }
}
