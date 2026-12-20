// SQ10 mesh squad, file B: merge collapse, non-manifold vertices and interior faces, Select Mirror on Z with Extend, SubD symmetrize options.
// Oracles: hand-worked lattices (a 3 x 3 vertex sheet, a 2 x 2 x 3 vertex stack, the 26 points of a subdivided cube), and the closed
// forms of a 10-box mirrored from a half (V 12, E 20, F 10, volume 1000, area 600).
#include <algorithm>
#include <cmath>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_edit.h"
#include "dino8/kernel/subd.h"
#include "sq10_mesh_support.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;
using namespace sq10;

template <typename F>
bool Throws(F&& f) {
  try {
    f();
  } catch (const std::invalid_argument&) {
    return true;
  }
  return false;
}

int IdAt(const Mesh& m, double x, double y, double z) {
  for (int i = 0; i < m.raw().m_V.Count(); ++i)
    if (Vtx(m, i).DistanceTo(Point3d(x, y, z)) < 1e-6) return i;
  return -1;
}

}  // namespace

// ---- D8-BLENDER-SPLIT-0132: Merge > Collapse (one vertex per connected group) --------------------------------------------------------------------------
// 3 x 3 vertex sheet, pitch 1 (ids j * 3 + i, quads (0 1 4 3) (1 2 5 4) (3 4 7 6) (4 5 8 7)). Select {0, 1, 7, 8}: edges 0-1 and 7-8 join them into two
// groups; they collapse to (0.5, 0) and (1.5, 2). Result: 7 vertices, 4 faces: triangle (0.5,0) (1,1) (0,1) area 0.5, quad (0.5,0) (2,0) (2,1) (1,1)
// area 1.25, quad (0,1) (1,1) (1.5,2) (0,2) area 1.25, triangle (1,1) (2,1) (1.5,2) area 0.5, total 3.5. Select {0, 1, 2}: one chain, one vertex at
// (1, 0), 7 vertices, two triangles. Select {0, 4} (joined by a diagonal only) or {0, 2} (no edge): nothing collapses. The order of the list does not matter.
// Merging all four of {0, 1, 7, 8} at their centre instead gives ONE vertex (1, 1, 0): 6 vertices, so the groups are not the same as one merge.
D8_EXTRA_TEST(Sq10MeshMergeCollapseMergesEachConnectedGroupToItsOwnCentre) {
  const Mesh sheet = FlatSheet(2, 1.0);
  const Mesh two = MergeVerticesCollapse(sheet, {0, 1, 7, 8});
  d8test::Check(CountsOf(two).v == 7 && two.raw().m_F.Count() == 4, "two groups: 7 vertices, 4 faces");
  d8test::Check(IdAt(two, 0.5, 0, 0) >= 0 && IdAt(two, 1.5, 2, 0) >= 0, "the groups collapse to their means (0.5, 0) and (1.5, 2)");
  d8test::Check(IdAt(two, 0, 0, 0) < 0 && IdAt(two, 1, 0, 0) < 0 && IdAt(two, 1, 2, 0) < 0 && IdAt(two, 2, 2, 0) < 0, "the four listed vertices themselves are gone");
  int tris = 0, quads = 0;
  for (int f = 0; f < two.raw().m_F.Count(); ++f) (two.raw().m_F[f].IsQuad() ? quads : tris)++;
  d8test::Check(tris == 2 && quads == 2, "two quads lost a corner: 2 triangles and 2 quads");
  d8test::Check(Near(TotalArea(two), 3.5, 1e-5) && Consistent(two), "total area 3.5, windings consistent");
  const Mesh rev = MergeVerticesCollapse(sheet, {8, 7, 1, 0});
  d8test::Check(CountsOf(rev).v == 7 && Near(TotalArea(rev), 3.5, 1e-5) && IdAt(rev, 0.5, 0, 0) >= 0 && IdAt(rev, 1.5, 2, 0) >= 0, "the order of the list does not matter");
  const Mesh chain = MergeVerticesCollapse(sheet, {0, 1, 2});
  d8test::Check(CountsOf(chain).v == 7 && IdAt(chain, 1, 0, 0) >= 0 && chain.raw().m_F.Count() == 4, "a chain of three collapses to its mean (1, 0): 7 vertices");
  int chain_tris = 0;
  for (int f = 0; f < chain.raw().m_F.Count(); ++f) chain_tris += chain.raw().m_F[f].IsQuad() ? 0 : 1;
  d8test::Check(chain_tris == 2, "the two quads along the chain became triangles");
  d8test::Check(CountsOf(MergeVerticesCollapse(sheet, {0, 4})).v == 9 && CountsOf(MergeVerticesCollapse(sheet, {0, 2})).v == 9, "vertices not joined by an edge are not merged (diagonal 0-4, gap 0-2)");
  d8test::Check(CountsOf(MergeVerticesCollapse(sheet, {3})).v == 9, "a single vertex stays");
  const Mesh one = MergeVerticesAt(sheet, {0, 1, 7, 8}, MergeTarget::Center);
  d8test::Check(CountsOf(one).v == 6 && IdAt(one, 1, 1, 0) >= 0 && CountsOf(one).v != CountsOf(two).v, "contrast: MergeVerticesAt Center makes one vertex at (1, 1, 0)");
  {
    // the closing edge of a face (last corner back to the first) joins vertices too: a single triangle with {0, 2} listed collapses to nothing (its face degenerates)
    Mesh tri;
    for (int i = 0; i < 3; ++i) tri.raw().m_V.Append(ON_3fPoint(float(i), float(i * i), 0.0f));
    AddTri(tri, 0, 1, 2);
    d8test::Check(MergeVerticesCollapse(tri, {0, 2}).raw().m_F.Count() == 0 && MergeVerticesCollapse(tri, {0, 1}).raw().m_F.Count() == 0 && MergeVerticesCollapse(tri, {0}).raw().m_F.Count() == 1, "a triangle with two joined corners listed (0-2 is its closing edge, 0-1 its first) loses its face; one corner alone changes nothing");
  }
  d8test::Check(Throws([&] { (void)MergeVerticesCollapse(sheet, {}); }) && Throws([&] { (void)MergeVerticesCollapse(sheet, {9}); }) && Throws([&] { (void)MergeVerticesCollapse(sheet, {-1}); }), "an empty list or an index out of range is refused");
}

// ---- D8-BLENDER-SPLIT-0149: Select Non-Manifold, Vertices and Interior Faces -------------------------------------------------------------------------------
// Vertices: a vertex whose faces form several fans (two faces at the vertex are one fan when they share an edge of exactly two faces that contains the vertex).
// Two unit cubes touching only at the corner (1,1,1) give exactly that vertex; two cubes sharing the edge x = 1, y = 1 give its two end vertices (the four faces on
// that edge do not join the cubes' fans); a cube with a fin glued to one edge gives that edge's two end vertices; two boxes stacked on one middle quad give the four
// corners of that quad (its edges have three faces); a single cube and an open sheet give none. Interior faces: faces all of whose edges are shared by three or
// more faces. The stacked boxes (11 faces on a 2 x 2 x 3 lattice) give exactly the middle quad; a cube, a sheet, and the edge- and corner-sharing cubes give none;
// removing one wall of the lower box leaves the middle quad with an edge of only two faces: no longer interior.
namespace {
Mesh Cube(double x, double y, double z) { return QuadBox(x, y, z, x + 1, y + 1, z + 1); }

// Union of meshes where vertices at the same position are one vertex.
Mesh Weld(const std::vector<Mesh>& parts) {
  Mesh out;
  for (const Mesh& p : parts) {
    std::vector<int> map(static_cast<size_t>(p.raw().m_V.Count()));
    for (int i = 0; i < p.raw().m_V.Count(); ++i) {
      int id = IdAt(out, Vtx(p, i).x, Vtx(p, i).y, Vtx(p, i).z);
      if (id < 0) {
        out.raw().m_V.Append(p.raw().m_V[i]);
        id = out.raw().m_V.Count() - 1;
      }
      map[static_cast<size_t>(i)] = id;
    }
    for (int f = 0; f < p.raw().m_F.Count(); ++f) {
      const std::vector<int> r = Ring(p, f);
      if (r.size() == 4) AddQuad(out, map[static_cast<size_t>(r[0])], map[static_cast<size_t>(r[1])], map[static_cast<size_t>(r[2])], map[static_cast<size_t>(r[3])]);
      else AddTri(out, map[static_cast<size_t>(r[0])], map[static_cast<size_t>(r[1])], map[static_cast<size_t>(r[2])]);
    }
  }
  return out;
}
}  // namespace

D8_EXTRA_TEST(Sq10MeshNonManifoldVerticesAndInteriorFaces) {
  const Mesh corner = Weld({Cube(0, 0, 0), Cube(1, 1, 1)});
  d8test::Check(corner.raw().m_V.Count() == 15 && corner.raw().m_F.Count() == 12, "fixture: two cubes sharing one corner: 15 vertices, 12 faces");
  const std::vector<int> nv = NonManifoldMeshVertices(corner);
  d8test::Check(nv.size() == 1 && nv[0] == IdAt(corner, 1, 1, 1), "two cubes touching at a corner: exactly that corner vertex");
  const Mesh edge = Weld({Cube(0, 0, 0), Cube(1, 1, 0)});
  const std::vector<int> ne = NonManifoldMeshVertices(edge);
  const std::set<int> want{IdAt(edge, 1, 1, 0), IdAt(edge, 1, 1, 1)};
  d8test::Check(edge.raw().m_V.Count() == 14 && std::set<int>(ne.begin(), ne.end()) == want && ne.size() == 2, "two cubes sharing an edge: its two end vertices");
  d8test::Check(NonManifoldMeshVertices(Cube(0, 0, 0)).empty(), "a single cube has no non-manifold vertex");
  {
    // the corner vertex can be vertex 0, and a vertex that no face uses (here vertex 0 of a padded copy) is never listed and does not end the search
    const Mesh first = Weld({Cube(1, 1, 1), Cube(0, 0, 0)});
    d8test::Check(NonManifoldMeshVertices(first) == std::vector<int>{0} && IdAt(first, 1, 1, 1) == 0, "two cubes touching at a corner that is vertex 0: exactly vertex 0");
    Mesh pad;
    pad.raw().m_V.Append(ON_3fPoint(50.0f, 50.0f, 50.0f));
    Append(pad, corner, 0, 0, 0);
    d8test::Check(NonManifoldMeshVertices(pad) == std::vector<int>{IdAt(corner, 1, 1, 1) + 1} && InteriorMeshFaces(pad).empty(), "with an unused vertex 0 in front the corner is still found (index shifted by one)");
  }
  d8test::Check(NonManifoldMeshVertices(FlatSheet(3, 1.0)).empty(), "an open sheet (boundary vertices, one fan each) has none");
  {
    // a fin written first (face 0): its own fan at the edge's end vertices (3 and 7) is found; two triangles meeting only at vertex 0 (a bow tie, two faces and two fans) list it
    Mesh fin_first;
    const Mesh c0 = Cube(0, 0, 0);
    for (int i = 0; i < 8; ++i) fin_first.raw().m_V.Append(c0.raw().m_V[i]);
    fin_first.raw().m_V.Append(ON_3fPoint(2.0f, 2.0f, 0.0f));
    fin_first.raw().m_V.Append(ON_3fPoint(2.0f, 2.0f, 1.0f));
    AddQuad(fin_first, 3, 8, 9, 7);
    for (int f = 0; f < 6; ++f) { const std::vector<int> r = Ring(c0, f); AddQuad(fin_first, r[0], r[1], r[2], r[3]); }
    const std::vector<int> ff = NonManifoldMeshVertices(fin_first);
    d8test::Check(ff == std::vector<int>({3, 7}), "a fin that is face 0: the two end vertices of the edge it is glued to");
    Mesh bow;
    const float bv[5][3] = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {-1, 0, 0}, {0, -1, 0}};
    for (const auto& q : bv) bow.raw().m_V.Append(ON_3fPoint(q[0], q[1], q[2]));
    AddTri(bow, 0, 1, 2);
    AddTri(bow, 0, 3, 4);
    d8test::Check(NonManifoldMeshVertices(bow) == std::vector<int>{0}, "two triangles meeting only at vertex 0: a vertex with two faces and two fans is listed");
  }
  {
    // triangle fans: a tetrahedron has none; two tetrahedra touching at a corner give that corner
    Mesh tet;
    const float tv[4][3] = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    for (const auto& q : tv) tet.raw().m_V.Append(ON_3fPoint(q[0], q[1], q[2]));
    AddTri(tet, 0, 2, 1); AddTri(tet, 0, 1, 3); AddTri(tet, 0, 3, 2); AddTri(tet, 1, 2, 3);
    d8test::Check(NonManifoldMeshVertices(tet).empty() && InteriorMeshFaces(tet).empty(), "a tetrahedron (four triangles around each vertex) has no non-manifold vertex");
    // the mirror image of the tetrahedron through the origin shares only its corner (0,0,0)
    const Mesh touching = Weld({tet, [&] { Mesh t2; for (const auto& q : tv) t2.raw().m_V.Append(ON_3fPoint(-q[0], -q[1], -q[2])); AddTri(t2, 0, 1, 2); AddTri(t2, 0, 3, 1); AddTri(t2, 0, 2, 3); AddTri(t2, 1, 3, 2); return t2; }()});
    d8test::Check(touching.raw().m_V.Count() == 7 && NonManifoldMeshVertices(touching) == std::vector<int>{0}, "two tetrahedra touching at the corner (0,0,0): exactly that vertex");
  }
  {
    // a quad glued to the cube edge (1,1,0)-(1,1,1) (ids 3 and 7)
    Mesh fin2 = Cube(0, 0, 0);
    fin2.raw().m_V.Append(ON_3fPoint(2.0f, 2.0f, 0.0f));
    fin2.raw().m_V.Append(ON_3fPoint(2.0f, 2.0f, 1.0f));
    AddQuad(fin2, 3, 8, 9, 7);
    const std::vector<int> nf = NonManifoldMeshVertices(fin2);
    d8test::Check(nf.size() == 2 && std::set<int>(nf.begin(), nf.end()) == std::set<int>({3, 7}), "a fin glued to one edge: the edge's two end vertices (the fin is its own fan there)");
    d8test::Check(NonManifoldMeshEdges(fin2, false, true, false).size() == 1, "(the shared edge itself is the three-face edge)");
  }
  d8test::Check(InteriorMeshFaces(Cube(0, 0, 0)).empty() && InteriorMeshFaces(FlatSheet(3, 1.0)).empty() && InteriorMeshFaces(edge).empty() && InteriorMeshFaces(corner).empty(), "a cube, a sheet, edge- and corner-sharing cubes have no interior face");
  Mesh stack;
  for (int z = 0; z < 3; ++z)
    for (int y = 0; y < 2; ++y)
      for (int x = 0; x < 2; ++x) stack.raw().m_V.Append(ON_3fPoint(float(x), float(y), float(z)));
  const auto id = [](int x, int y, int z) { return z * 4 + y * 2 + x; };
  AddQuad(stack, id(0, 0, 0), id(0, 1, 0), id(1, 1, 0), id(1, 0, 0));  // 0 bottom
  const int middle = AddQuad(stack, id(0, 0, 1), id(1, 0, 1), id(1, 1, 1), id(0, 1, 1));
  AddQuad(stack, id(0, 0, 2), id(1, 0, 2), id(1, 1, 2), id(0, 1, 2));  // top
  for (int z = 0; z < 2; ++z) {
    AddQuad(stack, id(0, 0, z), id(1, 0, z), id(1, 0, z + 1), id(0, 0, z + 1));
    AddQuad(stack, id(1, 0, z), id(1, 1, z), id(1, 1, z + 1), id(1, 0, z + 1));
    AddQuad(stack, id(1, 1, z), id(0, 1, z), id(0, 1, z + 1), id(1, 1, z + 1));
    AddQuad(stack, id(0, 1, z), id(0, 0, z), id(0, 0, z + 1), id(0, 1, z + 1));
  }
  d8test::Check(stack.raw().m_F.Count() == 11, "fixture: two stacked boxes, 11 faces");
  const std::vector<int> inner = InteriorMeshFaces(stack);
  d8test::Check(inner.size() == 1 && inner[0] == middle, "stacked boxes: the shared middle quad is the only interior face");
  const std::vector<int> ring = NonManifoldMeshVertices(stack);
  d8test::Check(ring.size() == 4 && std::set<int>(ring.begin(), ring.end()) == std::set<int>({id(0, 0, 1), id(1, 0, 1), id(1, 1, 1), id(0, 1, 1)}), "stacked boxes: the four corners of the middle quad (lower walls, upper walls and the quad are three fans)");
  Mesh partial = stack;
  partial.raw().m_F.Remove(3);  // one wall face of the lower box removed: the middle quad keeps its other edges at 3 faces but one edge at 2
  const std::vector<int> inner2 = InteriorMeshFaces(partial);
  d8test::Check(inner2.empty(), "with one wall removed the middle quad has an edge with only two faces: no longer interior");
}

// ---- D8-BLENDER-SPLIT-0147: Select Mirror about the Z plane, and the Extend option ---------------------------------------------------------------------------
// The 26 points of a cube of size 2 cut once per edge ((x, y, z) with x, y, z in {-1, 0, 1} except the centre). Mirror about z = 0 sends (x, y, z) to (x, y, -z):
// {(1,1,1)} gives {(1,1,-1)}; with Extend {(1,1,-1), (1,1,1)}; a vertex on z = 0 such as (1,0,0) gives itself (Extend changes nothing); the X axis gives
// (-1,1,1) instead. A counterpart 0.3 off the exact place is missed at the default 1e-4 (the result is empty, with Extend just the selection) and found at 0.5.
D8_EXTRA_TEST(Sq10MeshSelectMirrorZAxisAndExtend) {
  const Mesh m = SubdivideMeshEdges(MakeCubeMesh(2.0), 1);
  d8test::Check(m.raw().m_V.Count() == 26, "fixture: 26 lattice points");
  const int p111 = IdAt(m, 1, 1, 1), p11m = IdAt(m, 1, 1, -1), p100 = IdAt(m, 1, 0, 0), p001 = IdAt(m, 0, 0, 1), p00m = IdAt(m, 0, 0, -1), pm11 = IdAt(m, -1, 1, 1);
  d8test::Check(p111 >= 0 && p11m >= 0 && p100 >= 0 && p001 >= 0 && p00m >= 0 && pm11 >= 0, "fixture: all lattice points found");
  d8test::Check(MirroredVertices(m, {p111}, 2) == std::vector<int>{p11m}, "Z mirror of (1,1,1) is (1,1,-1) only");
  d8test::Check(MirroredVertices(m, {p111}, 2, 1e-4, true) == std::vector<int>({std::min(p111, p11m), std::max(p111, p11m)}), "with Extend the selection stays: both vertices, sorted");
  d8test::Check(MirroredVertices(m, {p100}, 2) == std::vector<int>{p100} && MirroredVertices(m, {p100}, 2, 1e-4, true) == std::vector<int>{p100}, "a vertex on the mirror plane z = 0 matches itself, with or without Extend");
  const std::vector<int> two = MirroredVertices(m, {p111, p001}, 2);
  d8test::Check(std::set<int>(two.begin(), two.end()) == std::set<int>({p11m, p00m}) && two.size() == 2, "two selected vertices give their two counterparts");
  const std::vector<int> ext = MirroredVertices(m, {p111, p001}, 2, 1e-4, true);
  d8test::Check(std::set<int>(ext.begin(), ext.end()) == std::set<int>({p111, p001, p11m, p00m}) && ext.size() == 4, "with Extend: the four vertices");
  d8test::Check(MirroredVertices(m, {p111}, 0) == std::vector<int>{pm11}, "the X axis sends (1,1,1) to (-1,1,1): the axis argument selects the plane");
  d8test::Check(MirroredVertices(m, {p111, p111}, 2) == std::vector<int>{p11m}, "a repeated vertex gives one entry");
  Mesh loose;
  loose.raw().m_V.Append(ON_3fPoint(1.0f, 1.0f, 2.0f));
  loose.raw().m_V.Append(ON_3fPoint(1.0f, 1.0f, -1.7f));
  d8test::Check(MirroredVertices(loose, {0}, 2).empty(), "a counterpart 0.3 off is missed at the default threshold");
  d8test::Check(MirroredVertices(loose, {0}, 2, 1e-4, true) == std::vector<int>{0}, "... and with Extend only the selection remains");
  d8test::Check(MirroredVertices(loose, {0}, 2, 0.5) == std::vector<int>{1}, "... and found at threshold 0.5");
  {
    // two vertices within the threshold of the mirror point: the closest one is the counterpart, whichever has the higher index
    Mesh two_near;
    for (const float z : {2.0f, -2.0f, -1.9f}) two_near.raw().m_V.Append(ON_3fPoint(1.0f, 1.0f, z));
    Mesh two_near_b;
    for (const float z : {2.0f, -1.9f, -2.0f}) two_near_b.raw().m_V.Append(ON_3fPoint(1.0f, 1.0f, z));
    d8test::Check(MirroredVertices(two_near, {0}, 2, 0.5) == std::vector<int>{1} && MirroredVertices(two_near_b, {0}, 2, 0.5) == std::vector<int>{2}, "of two vertices inside the threshold the closest to the mirror point is the counterpart (2.0 beats 1.9 at either index)");
  }
  {
    // the counterpart can be vertex 0 (and the selected vertex can have any index)
    Mesh zero;
    for (const float z : {-2.0f, 2.0f}) zero.raw().m_V.Append(ON_3fPoint(1.0f, 1.0f, z));
    d8test::Check(MirroredVertices(zero, {1}, 2) == std::vector<int>{0} && MirroredVertices(zero, {0}, 2) == std::vector<int>{1} && MirroredVertices(zero, {1}, 2, 1e-4, true) == std::vector<int>({0, 1}), "the counterpart may be vertex 0: {1} gives {0}, {0} gives {1}, with Extend {0, 1}");
  }
  d8test::Check(Throws([&] { (void)MirroredVertices(m, {p111}, 3); }) && Throws([&] { (void)MirroredVertices(m, {99}, 2); }), "axis 3 and a vertex out of range are refused");
}

namespace {

// Half of a 10-box: the box on the lattice with `axis` running from c0 to c1, with the face at the plane (the high end when `plane_high`, else the low end) left open.
SubD HalfBoxCage(int axis, double c0, double c1, bool plane_high) {
  double lo[3] = {0, 0, 0}, hi[3] = {10, 10, 10};
  lo[axis] = c0;
  hi[axis] = c1;
  Mesh m = QuadBox(lo[0], lo[1], lo[2], hi[0], hi[1], hi[2]);
  const int face_low[3] = {3, 1, 0}, face_high[3] = {4, 2, 5};  // QuadBox face ids of the low and high x, y, z faces
  m.raw().m_F.Remove(plane_high ? face_high[axis] : face_low[axis]);
  return SubD::FromControlMesh(m);
}

}  // namespace

// ---- D8-BLENDER-SPLIT-0157: SubD Symmetrize about every axis plane, either side, either normal sign, and the tolerances -------------------------------------
// A half of a 10-box (5 x 10 x 10 on the lattice, its face at the plane open) mirrored about the plane through 5 along x, y or z, the half on the low or the high side,
// the normal given as +axis with offset 5 or as -axis with offset -5 (the same plane): always the closed 10-box cage, V 12, E 20, F 10, Euler 2, one manifold
// body, control volume 1000, area 600, extents [0, 10] on every axis. Tolerances (x axis, seam vertices drifted to x = 5 + d): with d = 1e-4 a point tolerance of
// 1e-3 counts them as on the plane and welds the seam (V 12); the default 1e-9 does not: the halves stay two open shells (V 16, E 24, F 10, two bodies); with d = 1e-2
// even 1e-3 is too small (V 16). A weld tolerance of 1e-3 welds the drifted seams (the mirrored vertex lies 2 d = 2e-4 away) while 1e-5 does not.
D8_EXTRA_TEST(Sq10SubDSymmetrizeAnyAxisSideNormalSignAndTolerances) {
  for (int axis = 0; axis < 3; ++axis)
    for (int side = 0; side < 2; ++side)
      for (int sign = 0; sign < 2; ++sign) {
        if (sign == 1 && axis != 1) continue;
        const SubD half = side == 0 ? HalfBoxCage(axis, 0.0, 5.0, true) : HalfBoxCage(axis, 5.0, 10.0, false);
        Vector3d n(0, 0, 0);
        n[axis] = sign == 0 ? 1.0 : -1.0;
        const SubD full = half.Symmetrize(n, sign == 0 ? 5.0 : -5.0);
        const std::string tag = std::string("axis ") + char('x' + axis) + (side == 0 ? ", low half" : ", high half") + (sign == 0 ? ", +normal" : ", -normal");
        d8test::Check(half.VertexCount() == 8 && half.EdgeCount() == 12 && half.FaceCount() == 5, (tag + ": the half has V 8, E 12, F 5").c_str());
        d8test::Check(full.VertexCount() == 12 && full.EdgeCount() == 20 && full.FaceCount() == 10, (tag + ": symmetrized V 12, E 20, F 10").c_str());
        d8test::Check(full.Check().IsManifoldSingleBody(), (tag + ": one manifold body").c_str());
        const Mesh cage = full.ToApproximateMesh();
        d8test::Check(Near(SignedVolume(cage), 1000.0, 1e-3) && Near(TotalArea(cage), 600.0, 1e-3), (tag + ": volume 1000, area 600").c_str());
        d8test::Check(full.CreaseEdgeCount() == 0, (tag + ": no crease edge is left on the welded seam").c_str());
        d8test::Check(cage.IsClosedManifold(), (tag + ": the control net is a closed manifold mesh (the seam is welded, not two coincident boundaries)").c_str());
        double lo[3] = {1e9, 1e9, 1e9}, hi[3] = {-1e9, -1e9, -1e9};
        for (int i = 0; i < cage.raw().m_V.Count(); ++i)
          for (int a = 0; a < 3; ++a) {
            lo[a] = std::min(lo[a], Vtx(cage, i)[a]);
            hi[a] = std::max(hi[a], Vtx(cage, i)[a]);
          }
        d8test::Check(Near(lo[0], 0, 1e-4) && Near(lo[1], 0, 1e-4) && Near(lo[2], 0, 1e-4) && Near(hi[0], 10, 1e-4) && Near(hi[1], 10, 1e-4) && Near(hi[2], 10, 1e-4), (tag + ": extents [0, 10] on every axis").c_str());
      }
  {
    const auto drifted = [](double d) {
      Mesh m = QuadBox(0, 0, 0, 5.0 + d, 10, 10);
      m.raw().m_F.Remove(4);  // the open face at the plane
      return SubD::FromControlMesh(m);
    };
    const auto count = [](const SubD& s) { return std::make_pair(s.VertexCount(), s.EdgeCount()); };
    const Vector3d nx(1, 0, 0);
    d8test::Check(count(drifted(1e-4).Symmetrize(nx, 5.0, 1e-3)) == std::make_pair(12, 20), "drift 1e-4, point tolerance 1e-3: seam welded, V 12, E 20");
    d8test::Check(drifted(1e-4).Symmetrize(nx, 5.0, 1e-3).CreaseEdgeCount() == 0 && drifted(1e-4).Symmetrize(nx, 5.0, 1e-9, 1e-3).CreaseEdgeCount() == 0, "the welded drifted seams carry no crease edge");
    d8test::Check(drifted(1e-4).Symmetrize(nx, 5.0, 1e-3).ToApproximateMesh().IsClosedManifold() && drifted(1e-4).Symmetrize(nx, 5.0, 1e-9, 1e-3).ToApproximateMesh().IsClosedManifold(), "the welded drifted seam is a closed manifold control net (point tolerance 1e-3, and weld tolerance 1e-3)");
    const SubD apart = drifted(1e-4).Symmetrize(nx, 5.0);
    d8test::Check(count(apart) == std::make_pair(16, 24) && apart.FaceCount() == 10 && !apart.Check().IsManifoldSingleBody(), "drift 1e-4, default point tolerance 1e-9: not welded, V 16, E 24, two bodies");
    d8test::Check(count(drifted(1e-2).Symmetrize(nx, 5.0, 1e-3)) == std::make_pair(16, 24), "drift 1e-2 is beyond the point tolerance 1e-3: not welded");
    d8test::Check(count(drifted(1e-4).Symmetrize(nx, 5.0, 1.5e-4)) == std::make_pair(12, 20) && count(drifted(1e-4).Symmetrize(nx, 5.0, 0.9e-4)) == std::make_pair(16, 24), "drift 1e-4: a point tolerance of 1.5e-4 counts the seam as on the plane (welded although its mirror image is 2e-4 away), 0.9e-4 does not");
    d8test::Check(count(drifted(1e-4).Symmetrize(nx, 5.0, 1e-9, 1e-3)) == std::make_pair(12, 20), "drift 1e-4, weld tolerance 1e-3: the mirrored seam (2e-4 away) is welded");
    d8test::Check(count(drifted(1e-4).Symmetrize(nx, 5.0, 1e-9, 1e-5)) == std::make_pair(16, 24), "weld tolerance 1e-5 is too small for a 2e-4 gap: not welded");
  }
  d8test::Check(Throws([&] { (void)HalfBoxCage(0, 0.0, 5.0, true).Symmetrize(Vector3d(0, 0, 0), 5.0); }), "a zero plane normal is refused");
}

// ---- D8-BLENDER-SPLIT-0145: Select More / Less in face mode, with and without the face step, and faces on the mesh boundary -----------------------------------
// 5 x 5 quad sheet (face id j * 5 + i). A face is "removed by Less" when it has an unselected neighbour: with the face step a neighbour is any face sharing a vertex,
// without it only faces sharing an edge; a face without a neighbour in some direction (the mesh boundary) is not removed for that reason. Selection = the 3 x 3 block
// i, j in 1..3 without its corner (1,1): with the face step the centre (2,2) touches the missing corner and everything else has an outside neighbour, so nothing stays;
// without it the centre keeps its four edge neighbours and stays: {12}. The full 3 x 3 block leaves {12} either way. The 3 x 3 block in the sheet's corner (i, j in
// 0..2) leaves the 2 x 2 block {0, 1, 5, 6} either way (its faces on the mesh boundary stay). More from the single face (2,2): the 3 x 3 block with the face step (9
// faces), the plus shape without (5); from the corner face (0,0): 4 faces and 3. Select-all stays select-all, an empty selection stays empty, More then Less of the
// centre face returns it. The result is sorted without repeats; an index out of range is refused.
D8_EXTRA_TEST(Sq10MeshSelectMoreLessInFaceModeFollowsTheFaceStepAndTheBoundary) {
  const Mesh sheet = FlatSheet(5, 1.0);
  const auto id = [](int i, int j) { return j * 5 + i; };
  std::vector<int> block;
  for (int j = 1; j <= 3; ++j)
    for (int i = 1; i <= 3; ++i) block.push_back(id(i, j));
  std::vector<int> notch;
  for (int f : block)
    if (f != id(1, 1)) notch.push_back(f);
  using V = std::vector<int>;
  d8test::Check(ShrinkFaceSelection(sheet, notch, true).empty(), "block without its corner, with the face step: nothing stays (the centre touches the missing corner)");
  d8test::Check(ShrinkFaceSelection(sheet, notch, false) == V{id(2, 2)}, "the same without the face step: the centre keeps its four edge neighbours and stays");
  d8test::Check(ShrinkFaceSelection(sheet, block, true) == V{12} && ShrinkFaceSelection(sheet, block, false) == V{12}, "the full 3 x 3 block leaves its centre either way");
  V corner;
  for (int j = 0; j <= 2; ++j)
    for (int i = 0; i <= 2; ++i) corner.push_back(id(i, j));
  const V keep{0, 1, 5, 6};
  d8test::Check(ShrinkFaceSelection(sheet, corner, true) == keep && ShrinkFaceSelection(sheet, corner, false) == keep, "the 3 x 3 block in the corner leaves the 2 x 2 block: faces on the mesh boundary are not removed for lacking a neighbour");
  const V plus{id(2, 1), id(1, 2), id(2, 2), id(3, 2), id(2, 3)};
  V around;
  for (int j = 1; j <= 3; ++j)
    for (int i = 1; i <= 3; ++i) around.push_back(id(i, j));
  d8test::Check(GrowFaceSelection(sheet, {12}, true) == around, "More from the centre face with the face step: the 3 x 3 block");
  d8test::Check(GrowFaceSelection(sheet, {12}, false) == plus, "More without the face step: the plus of five faces");
  d8test::Check(GrowFaceSelection(sheet, {0}, true) == V({0, 1, 5, 6}) && GrowFaceSelection(sheet, {0}, false) == V({0, 1, 5}), "More from the corner face: 4 faces with the face step, 3 without");
  d8test::Check(ShrinkFaceSelection(sheet, GrowFaceSelection(sheet, {12}, true), true) == V{12} && ShrinkFaceSelection(sheet, GrowFaceSelection(sheet, {12}, false), false) == V{12}, "More then Less of the centre face returns it (both steps)");
  V all(25);
  for (int f = 0; f < 25; ++f) all[static_cast<size_t>(f)] = f;
  d8test::Check(ShrinkFaceSelection(sheet, all, true) == all && ShrinkFaceSelection(sheet, all, false) == all && GrowFaceSelection(sheet, all, true) == all, "select-all stays select-all");
  d8test::Check(ShrinkFaceSelection(sheet, {}, true).empty() && GrowFaceSelection(sheet, {}, false).empty(), "an empty selection stays empty");
  d8test::Check(GrowFaceSelection(sheet, {12, 12, 0}, false) == V({0, 1, 5, 7, 11, 12, 13, 17}), "the result is sorted and has no repeats: from {12, 12, 0}");
  d8test::Check(Throws([&] { (void)GrowFaceSelection(sheet, {25}, true); }) && Throws([&] { (void)ShrinkFaceSelection(sheet, {-1}, false); }), "an index out of range is refused");
}
