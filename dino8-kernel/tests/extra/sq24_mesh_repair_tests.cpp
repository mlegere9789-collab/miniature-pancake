// SQ24 mesh squad: clean-up, welding and orientation repairs of a Mesh (dino8/kernel/mesh_sq24.h and the Mesh repair methods). Coordinates are multiples of 1/16 so
// that the single-precision vertices are exact; every count and area is worked out by hand in the comments.
#include <cmath>
#include <vector>

#include "dino8/kernel/mesh_sq24.h"
#include "sq24_mesh_support.h"
#include "test_registry.h"

namespace {
using namespace sq24;
using dino8::kernel::CleanUpMesh;
using dino8::kernel::CleanUpReport;
using dino8::kernel::RemoveUnreferencedVertices;

// D8-GH-WEAVER-6908: clean up a mesh before subdivision. Fixture: vertices 0..3 the unit square corners (0,0),(1,0),(1,1),(0,1); faces T1 = (0,1,2) and T2 = (4,5,3) where vertices 4 = (0,0,0) and 5 = (1,1,0)
// are private copies of corners 0 and 2; vertices 6 (7,7,7) and 7 (8,8,8) belong to no face; vertices 8, 9, 10 at (3,0,0), (4,0,0), (5,0,0) carry the collinear face T3 (zero area); T4 = (2,1,0)
// repeats T1 reversed; vertices 11, 12, 13 are copies of 0, 1, 2 and T5 = (11,12,13) becomes T1 once they are welded. Hand count: 2 unreferenced vertices (6, 7), 5 welded vertices (4, 5, 11, 12, 13),
// faces before 6 (the last one a separate unit quad Q on the vertices 14..17 at (10,0),(11,0),(11,1),(10,1)), removed 3 (T3 degenerate, T4 and T5 duplicates of T1), left T1, T2 and Q in that order, T1 and T2 on the 4 corners, area 1 + 1. Statement limits: two vertices 1/4 apart weld at tolerance 1/4 but not 1/4
// - 1/16384; a triangle (0,0),(4,0),(2,1/2) has height 1/2 and goes at tolerance 1/2 (height not above it) but stays at 0.4999.
D8_EXTRA_TEST(Sq24MeshCleanUpRemovesOrphansDuplicatesAndDegenerateFaces) {
  Mesh m;
  AddV(m, 0, 0, 0);
  AddV(m, 1, 0, 0);
  AddV(m, 1, 1, 0);
  AddV(m, 0, 1, 0);
  AddV(m, 0, 0, 0);
  AddV(m, 1, 1, 0);
  AddV(m, 7, 7, 7);
  AddV(m, 8, 8, 8);
  AddV(m, 3, 0, 0);
  AddV(m, 4, 0, 0);
  AddV(m, 5, 0, 0);
  AddV(m, 0, 0, 0);
  AddV(m, 1, 0, 0);
  AddV(m, 1, 1, 0);
  AddTri(m, 0, 1, 2);
  AddTri(m, 4, 5, 3);
  AddTri(m, 8, 9, 10);
  AddTri(m, 2, 1, 0);
  AddTri(m, 11, 12, 13);
  AddV(m, 10, 0, 0);
  AddV(m, 11, 0, 0);
  AddV(m, 11, 1, 0);
  AddV(m, 10, 1, 0);
  AddQuad(m, 14, 15, 16, 17);
  CleanUpReport r;
  const Mesh c = CleanUpMesh(m, 0.0, &r);
  d8test::Check(r.unreferenced_vertices == 2 && r.welded_vertices == 5 && r.removed_faces == 3, "report: 2 unreferenced vertices, 5 welded vertices, 3 removed faces");
  d8test::Check(c.VertexCount() == 8 && c.FaceCount() == 3, "result: 8 vertices and 3 faces (the two triangles and the separate unit quad)");
  d8test::Check(FaceIds(c, 0) == std::vector<int>({0, 1, 2}) && FaceIds(c, 1) == std::vector<int>({0, 2, 3}) && FaceIds(c, 2) == std::vector<int>({4, 5, 6, 7}), "the faces keep their order and share the welded corners: (0,1,2), (0,2,3) and the quad (4,5,6,7)");
  d8test::Check(Near(c.Area(), 2.0, 1e-6) && Near(Vtx(c, 3).y, 1.0, 0.0) && Near(Vtx(c, 2).x, 1.0, 0.0) && Near(Vtx(c, 6).x, 11.0, 0.0) && Near(Vtx(c, 7).y, 1.0, 0.0), "the area is 2 (triangles 1, quad 1) and the corner positions are unchanged");
  d8test::Check(m.VertexCount() == 18 && m.FaceCount() == 6, "the input mesh is not changed");
  CleanUpReport r2;
  const Mesh again = CleanUpMesh(c, 0.0, &r2);
  d8test::Check(r2.unreferenced_vertices == 0 && r2.welded_vertices == 0 && r2.removed_faces == 0 && again.VertexCount() == 8 && again.FaceCount() == 3, "cleaning a clean mesh removes nothing");
  {
    // weld distance: two triangles whose touching corners are 1/4 apart
    Mesh w;
    AddV(w, 0, 0, 0);
    AddV(w, 1, 0, 0);
    AddV(w, 0, 1, 0);
    AddV(w, 0.25, 0, 0);  // 1/4 from vertex 0
    AddV(w, 0, -1, 0);
    AddV(w, 1, -1, 0);
    AddTri(w, 0, 1, 2);
    AddTri(w, 3, 4, 5);
    CleanUpReport a, b;
    const Mesh wa = CleanUpMesh(w, 0.25, &a);
    const Mesh wb = CleanUpMesh(w, 0.25 - 1.0 / 16384, &b);
    d8test::Check(a.welded_vertices == 1 && wa.VertexCount() == 5, "tolerance 1/4: two vertices exactly 1/4 apart are welded");
    d8test::Check(b.welded_vertices == 0 && wb.VertexCount() == 6, "tolerance just below 1/4: they stay apart");
    d8test::Check(Near(Vtx(wa, 0).x, 0.0, 0.0), "the lowest id survives at its own position (not averaged)");
  }
  {
    // degenerate faces: height 2 A / longest edge; (0,0),(4,0),(2,1/2): area 1, height 1/2
    Mesh d;
    AddV(d, 0, 0, 0);
    AddV(d, 4, 0, 0);
    AddV(d, 2, 0.5, 0);
    AddTri(d, 0, 1, 2);
    CleanUpReport a, b;
    const Mesh da = CleanUpMesh(d, 0.5, &a);
    const Mesh db = CleanUpMesh(d, 0.4999, &b);
    d8test::Check(a.removed_faces == 1 && da.FaceCount() == 0 && da.VertexCount() == 0, "tolerance 1/2: a triangle of height exactly 1/2 is degenerate and removed together with its vertices");
    d8test::Check(b.removed_faces == 0 && db.FaceCount() == 1, "tolerance 0.4999: it is kept");
  }
  {
    // Bulk case: a 21 x 21 lattice plane (441 vertices, 400 unit cells, 800 triangles of area 1/2, total 400); five triangles use a private copy of one of their lattice corners
    // (vertices 441..445, copies of the corners of the cells 11, 48, 85, 122, 159) and 50 collinear triangles of zero area sit apart at y = 100 (150 vertices of their own). Clean-up leaves the lattice:
    // 441 vertices, 800 triangles, area 400, 5 welded, 50 faces removed; no vertex is left that no face uses.
    Mesh b;
    for (int j = 0; j <= 20; ++j)
      for (int i = 0; i <= 20; ++i) AddV(b, i, j, 0);
    for (int c = 0; c < 5; ++c) {
      const int q = 37 * c + 11;  // the cell whose first triangle uses the copy: lattice corner (q % 20, q / 20)
      AddV(b, q % 20, q / 20, 0);
    }
    for (int j = 0; j < 20; ++j)
      for (int i = 0; i < 20; ++i) {
        const int a = j * 21 + i;
        int t1[3] = {a, a + 1, a + 22}, t2[3] = {a, a + 22, a + 21};
        for (int c = 0; c < 5; ++c) {
          if (j * 20 + i == 37 * c + 11) t1[0] = 441 + c;
        }
        AddTri(b, t1[0], t1[1], t1[2]);
        AddTri(b, t2[0], t2[1], t2[2]);
      }
    for (int k = 0; k < 50; ++k) {
      const int v0 = AddV(b, 100 + 3 * k, 100, 0);
      const int v1 = AddV(b, 101 + 3 * k, 100, 0);
      const int v2 = AddV(b, 102 + 3 * k, 100, 0);
      AddTri(b, v0, v1, v2);
    }
    CleanUpReport rep;
    const Mesh cb = CleanUpMesh(b, 0.0, &rep);
    d8test::Check(b.FaceCount() == 850 && b.VertexCount() == 446 + 150, "fixture: 800 lattice triangles + 50 degenerate ones, 446 + 150 vertices");
    d8test::Check(rep.welded_vertices == 5 && rep.removed_faces == 50, "bulk clean-up: the 5 copies are welded and the 50 zero-area faces removed");
    d8test::Check(cb.VertexCount() == 441 && cb.FaceCount() == 800, "bulk clean-up: 441 vertices and 800 faces remain (no orphan left)");
    d8test::Check(Near(cb.Area(), 400.0, 1e-9), "bulk clean-up: the area is still 400 (change below 1e-9)");
  }
  d8test::Check(Throws<std::invalid_argument>([&] { CleanUpMesh(m, -1.0); }) && Throws<std::invalid_argument>([&] { CleanUpMesh(m, std::nan("")); }) && Throws<std::invalid_argument>([&] { CleanUpMesh(m, INFINITY); }),
                "a negative, NaN or infinite tolerance is refused");
  {
    Mesh empty;
    CleanUpReport z;
    const Mesh ce = CleanUpMesh(empty, 0.0, &z);
    d8test::Check(ce.VertexCount() == 0 && ce.FaceCount() == 0 && z.removed_faces == 0, "the empty mesh stays empty");
  }
}

// D8-GH-MESHPLUS-7305: weld vertices closer than a tolerance. Two unit squares side by side, A = (0,0)-(1,1) on vertices 0..3 and B = (1,0)-(2,1) on its own vertices 4..7 whose shared-edge corners are displaced by
// 1/16 in x: 4 = (1.0625,0), 7 = (1.0625,1). Tolerance 1/16 welds them (distance exactly 1/16): 6 vertices, the two faces share vertices 1 and 2 as ids, and the survivor is the lower id at (1,0) and
// (1,1) (not averaged). Tolerance 1/16 - 1/4096 leaves 8 vertices. A chain of three vertices 0, 1/16, 1/8 apart (each pair of neighbours within 1/16, the ends 1/8 apart) welds into one group at
// tolerance 1/16. Six quads of a cube [0,2]^3 with private corners (24 vertices) weld to 8: closed manifold of volume 8 (originally open).
D8_EXTRA_TEST(Sq24MeshWeldMergesVerticesWithinTheToleranceSoFacesShareThem) {
  Mesh m;
  AddV(m, 0, 0, 0);
  AddV(m, 1, 0, 0);
  AddV(m, 1, 1, 0);
  AddV(m, 0, 1, 0);
  AddV(m, 1.0625, 0, 0);
  AddV(m, 2, 0, 0);
  AddV(m, 2, 1, 0);
  AddV(m, 1.0625, 1, 0);
  AddQuad(m, 0, 1, 2, 3);
  AddQuad(m, 4, 5, 6, 7);
  Mesh a = m;
  const int wa = a.MergeDuplicateVertices(0.0625);
  d8test::Check(wa == 2 && a.VertexCount() == 6 && a.FaceCount() == 2, "tolerance 1/16: 2 vertices welded, 6 vertices and 2 faces remain");
  d8test::Check(FaceIds(a, 0) == std::vector<int>({0, 1, 2, 3}) && FaceIds(a, 1) == std::vector<int>({1, 4, 5, 2}), "the faces now share the vertex ids 1 and 2 (B = (1,4,5,2))");
  d8test::Check(Near(Vtx(a, 1).x, 1.0, 0.0) && Near(Vtx(a, 2).x, 1.0, 0.0) && Near(Vtx(a, 4).x, 2.0, 0.0), "the lower id survives at its own position (1,0) and (1,1)");
  Mesh b = m;
  d8test::Check(b.MergeDuplicateVertices(0.0625 - 1.0 / 4096) == 0 && b.VertexCount() == 8, "tolerance just below 1/16: nothing welds");
  Mesh c;
  AddV(c, 0, 0, 0);
  AddV(c, 0.0625, 0, 0);
  AddV(c, 0.125, 0, 0);
  AddV(c, 0, 5, 0);
  AddV(c, 0.0625, 5, 1);
  AddV(c, 0.125, 5, -1);
  AddV(c, 5, 0, 0);
  AddV(c, 5, 5, 0);
  AddTri(c, 0, 3, 6);
  AddTri(c, 1, 4, 7);
  AddTri(c, 2, 5, 7);
  const int wc = c.MergeDuplicateVertices(0.0625);
  d8test::Check(wc == 2 && c.VertexCount() == 6, "a chain 0, 1/16, 1/8 welds into one vertex at tolerance 1/16 (neighbours within the tolerance link the ends)");
  d8test::Check(FaceIds(c, 1)[0] == 0 && FaceIds(c, 2)[0] == 0, "all three triangles now use the chain's lowest vertex");
  {
    // Two unit squares whose facing edges are 2^-13 (about 1.2e-4) apart, tolerance 2^-10 (about 1e-3): the seam welds, 6 vertices; no face loses area: the lower id stays so the
    // left square keeps area 1, the right one grows from 1 - 2^-13 to 1 (lost area would be a collapse by more than 1e-6). With a tolerance below the gap nothing welds.
    const double gap = 1.0 / 8192;
    Mesh s;
    AddV(s, 0, 0, 0);
    AddV(s, 1, 0, 0);
    AddV(s, 1, 1, 0);
    AddV(s, 0, 1, 0);
    AddV(s, 1 + gap, 0, 0);
    AddV(s, 2, 0, 0);
    AddV(s, 2, 1, 0);
    AddV(s, 1 + gap, 1, 0);
    AddQuad(s, 0, 1, 2, 3);
    AddQuad(s, 4, 5, 6, 7);
    Mesh keep = s;
    d8test::Check(keep.MergeDuplicateVertices(gap / 2) == 0 && keep.VertexCount() == 8, "seam of 2^-13 with a tolerance of half of it: nothing welds");
    const int w = s.MergeDuplicateVertices(1.0 / 1024);
    d8test::Check(w == 2 && s.VertexCount() == 6 && s.FaceCount() == 2, "seam of 2^-13 with tolerance 2^-10: 2 vertices welded, 6 vertices, 2 faces");
    d8test::Check(Near(MeshFaceArea(s, 0), 1.0, 1e-6) && MeshFaceArea(s, 1) >= (1.0 - gap) - 1e-6 && Near(MeshFaceArea(s, 1), 1.0, 1e-6), "no face has lost area by welding (left 1, right 1 after growing from 1 - 2^-13)");
  }
  {
    // A triangle with two vertices 1/32 apart collapses when they weld at tolerance 1/16 and goes; the neighbouring triangle (1,3,2) becomes (0,3,2): its corners are
    // (0,0), (5,0), (0,5) in that order (vertex 1 sat at (1/32,0) and the lower id 0 survives at (0,0)), whatever the new numbering.
    Mesh d;
    AddV(d, 0, 0, 0);
    AddV(d, 0.03125, 0, 0);
    AddV(d, 0, 5, 0);
    AddV(d, 5, 0, 0);
    AddTri(d, 0, 1, 2);
    AddTri(d, 1, 3, 2);
    const int wd = d.MergeDuplicateVertices(0.0625);
    const std::vector<int> fd = d.FaceCount() == 1 ? FaceIds(d, 0) : std::vector<int>();
    d8test::Check(wd == 1 && d.FaceCount() == 1 && d.VertexCount() == 3 && fd.size() == 3 && NearPt(Vtx(d, fd[0]), 0, 0, 0, 0.0) && NearPt(Vtx(d, fd[1]), 5, 0, 0, 0.0) && NearPt(Vtx(d, fd[2]), 0, 5, 0, 0.0),
                  "a face whose two corners weld is dropped: 1 weld, 1 face, 3 vertices, the other triangle keeps its corner order (0,0), (5,0), (0,5)");
    Mesh e;
    AddV(e, 0, 0, 0);
    AddV(e, 0.03125, 0, 0);
    AddV(e, 0, 5, 0);
    AddV(e, 5, 0, 0);
    AddTri(e, 0, 1, 2);
    AddTri(e, 1, 3, 2);
    d8test::Check(e.MergeDuplicateVertices(0.0312) == 0 && e.FaceCount() == 2 && e.VertexCount() == 4, "with a tolerance just below 1/32 nothing welds and both faces stay");
  }
  {
    // Pairs 1/16 apart along x, y and z with the HIGHER id on the low side (ids 0/1, 2/3, 4/5 at (10 1/16, 0, 0)/(10, 0, 0), (0, 20 1/16, 0)/(0, 20, 0), (0, 0, 30 1/16)/(0, 0, 30)),
    // each id used by one triangle with the far apart points 6 = (50,50,50) and 7 = (60,50,50): three welds, 5 vertices, 6 faces, and both triangles of a pair use the same vertex afterwards.
    Mesh a;
    AddV(a, 10.0625, 0, 0);
    AddV(a, 10, 0, 0);
    AddV(a, 0, 20.0625, 0);
    AddV(a, 0, 20, 0);
    AddV(a, 0, 0, 30.0625);
    AddV(a, 0, 0, 30);
    AddV(a, 50, 50, 50);
    AddV(a, 60, 50, 50);
    for (int v = 0; v < 6; ++v) AddTri(a, v, 6, 7);
    const int wa = a.MergeDuplicateVertices(0.0625);
    d8test::Check(wa == 3 && a.VertexCount() == 5 && a.FaceCount() == 6, "pairs 1/16 apart along x, y and z (higher id on the low side): 3 welds, 5 vertices, 6 faces");
    d8test::Check(FaceIds(a, 0)[0] == FaceIds(a, 1)[0] && FaceIds(a, 2)[0] == FaceIds(a, 3)[0] && FaceIds(a, 4)[0] == FaceIds(a, 5)[0] && FaceIds(a, 0)[0] != FaceIds(a, 2)[0] && FaceIds(a, 2)[0] != FaceIds(a, 4)[0],
                  "both triangles of each pair now use one shared vertex, different for the three pairs");
    d8test::Check(Near(Vtx(a, FaceIds(a, 0)[0]).x, 10.0625, 0.0) && Near(Vtx(a, FaceIds(a, 2)[0]).y, 20.0625, 0.0) && Near(Vtx(a, FaceIds(a, 4)[0]).z, 30.0625, 0.0), "the lower id survives at its own position in each pair (the one on the high side)");
  }
  Mesh cube;
  const double lo[2] = {0, 2};
  // six quads, each with private vertices; face k lies on the plane described below (outward winding)
  const int face[6][4][3] = {
      {{0, 0, 0}, {0, 1, 0}, {1, 1, 0}, {1, 0, 0}},  // z = 0, normal -z
      {{0, 0, 1}, {1, 0, 1}, {1, 1, 1}, {0, 1, 1}},  // z = 2, normal +z
      {{0, 0, 0}, {1, 0, 0}, {1, 0, 1}, {0, 0, 1}},  // y = 0, normal -y
      {{0, 1, 0}, {0, 1, 1}, {1, 1, 1}, {1, 1, 0}},  // y = 2, normal +y
      {{0, 0, 0}, {0, 0, 1}, {0, 1, 1}, {0, 1, 0}},  // x = 0, normal -x
      {{1, 0, 0}, {1, 1, 0}, {1, 1, 1}, {1, 0, 1}},  // x = 2, normal +x
  };
  for (int f = 0; f < 6; ++f) {
    int id[4];
    for (int k = 0; k < 4; ++k) id[k] = AddV(cube, lo[face[f][k][0]], lo[face[f][k][1]], lo[face[f][k][2]]);
    AddQuad(cube, id[0], id[1], id[2], id[3]);
  }
  d8test::Check(cube.VertexCount() == 24 && !cube.IsClosedManifold() && Near(MeshVolume(cube), 8.0, 1e-9), "fixture: six private quads of the cube [0,2]^3 (24 vertices) are not closed and enclose volume 8");
  const int wcube = cube.MergeDuplicateVertices(1e-6);
  d8test::Check(wcube == 16 && cube.VertexCount() == 8 && cube.FaceCount() == 6, "welded: 16 vertices removed, 8 vertices and 6 faces");
  d8test::Check(cube.IsClosedManifold() && Near(cube.Volume(), 8.0, 1e-5), "the welded cube is a closed manifold of volume 8");
}

// D8-GH-MESHPLUS-7304: remove unreferenced vertices, flip normals, make orientation consistent.
// RemoveUnreferencedVertices: vertices 0 (orphan), 1, 2, 3, 4 (orphan), 5, 6 (orphan) with the faces (1,2,3) and (3,2,5): the orphans 0, 4, 6 go and the ids close up in order: 1,2,3,5 -> 0,1,2,3, so the faces
// are (0,1,2) and (2,1,3); 3 removed. A box has volume +8 for the outward faces [0,2]^3; FlipNormals reverses every face: volume -8, twice gives +8 again. UnifyNormals on the box with faces 1, 3 and 4 reversed
// flips exactly those three (the seed face 0 is outward) and gives volume +8; with faces 0, 1, 2 reversed the winding is made consistent first (flipping the three outward ones to follow face 0) and the closed
// result is turned outward as a whole: volume +8 either way. An open strip of two quads with the second one reversed is made consistent by flipping that one (face 0 keeps its direction, its normal +z); a strip
// that is consistently reversed (both -z) is left alone, because an open mesh has no outside.
D8_EXTRA_TEST(Sq24MeshUnreferencedVerticesFlipAndConsistentOrientation) {
  {
    Mesh m;
    for (int i = 0; i < 8; ++i) AddV(m, i, i * 0.5, 0);
    AddTri(m, 1, 2, 3);
    AddTri(m, 3, 2, 5);
    AddQuad(m, 1, 3, 5, 7);  // vertex 7 is used only as the fourth corner of this quad
    int removed = -1;
    const Mesh r = RemoveUnreferencedVertices(m, &removed);
    d8test::Check(removed == 3 && r.VertexCount() == 5 && r.FaceCount() == 3, "3 unreferenced vertices removed: 5 vertices and 3 faces remain");
    d8test::Check(FaceIds(r, 0) == std::vector<int>({0, 1, 2}) && FaceIds(r, 1) == std::vector<int>({2, 1, 3}) && FaceIds(r, 2) == std::vector<int>({0, 2, 3, 4}), "the ids close up in order: faces (0,1,2), (2,1,3) and the quad (0,2,3,4)");
    d8test::Check(Near(Vtx(r, 3).x, 5.0, 0.0) && Near(Vtx(r, 0).x, 1.0, 0.0) && Near(Vtx(r, 3).y, 2.5, 0.0) && Near(Vtx(r, 4).x, 7.0, 0.0), "the remaining vertices keep their positions (old 5 = (5,2.5) is now 3, old 1 = (1,0.5) is now 0, old 7 is now 4)");
    int none = -1;
    const Mesh same = RemoveUnreferencedVertices(r, &none);
    d8test::Check(none == 0 && same.VertexCount() == 5 && FaceIds(same, 1) == std::vector<int>({2, 1, 3}) && FaceIds(same, 2) == std::vector<int>({0, 2, 3, 4}), "a mesh without orphans is returned as it was");
    d8test::Check(m.VertexCount() == 8, "the input mesh is not changed");
    // FlipNormals reverses every face: a triangle (a,b,c) becomes (c,b,a) and a quad (a,b,c,d) becomes (d,c,b,a); a flipped triangle is still a triangle.
    const Mesh fl = r.FlipNormals();
    d8test::Check(fl.FaceCount() == 3 && FaceIds(fl, 0) == std::vector<int>({2, 1, 0}) && FaceIds(fl, 1) == std::vector<int>({3, 1, 2}) && FaceIds(fl, 2) == std::vector<int>({4, 3, 2, 0}) && fl.VertexCount() == 5,
                  "FlipNormals on triangles and a quad: (0,1,2) -> (2,1,0), (2,1,3) -> (3,1,2), (0,2,3,4) -> (4,3,2,0)");
  }
  {
    // 1500 vertices at (i, 0, 0); those with i % 3 == 0 (500 of them) belong to no face, the other 1000 are the corners of the strip of triangles (u_k, u_k+1, u_k+2)
    // k = 0..997, u_k = 3 (k / 2) + 1 + k % 2 being the k-th used id. After the removal the used vertices are 0..999 in the old order, so the faces are (k, k+1, k+2).
    Mesh m;
    for (int i = 0; i < 1500; ++i) AddV(m, i, 0, 0);
    const auto used = [](int k) { return 3 * (k / 2) + 1 + k % 2; };
    for (int k = 0; k < 998; ++k) AddTri(m, used(k), used(k + 1), used(k + 2));
    int removed = -1;
    const Mesh r = RemoveUnreferencedVertices(m, &removed);
    d8test::Check(removed == 500 && r.VertexCount() == 1000 && r.FaceCount() == 998, "500 orphans among 1500 vertices: 500 removed, 1000 vertices and 998 faces remain");
    bool ok = true;
    for (int k = 0; k < 998 && ok; ++k) ok = FaceIds(r, k) == std::vector<int>({k, k + 1, k + 2});
    for (int k = 0; k < 1000 && ok; ++k) ok = Near(Vtx(r, k).x, static_cast<double>(used(k)), 0.0);
    d8test::Check(ok, "500 orphans: the used vertices keep their order and positions (new k is old 3 (k/2) + 1 + k%2) and the faces are renumbered to (k, k+1, k+2)");
  }
  {
    Mesh box = QuadBox(0, 0, 0, 2, 2, 2);
    d8test::Check(Near(MeshVolume(box), 8.0, 1e-9) && ConsistentWinding(box), "fixture: the box has volume +8 and consistent winding");
    const Mesh f1 = box.FlipNormals();
    d8test::Check(Near(MeshVolume(f1), -8.0, 1e-9) && f1.FaceCount() == 6 && f1.VertexCount() == 8 && ConsistentWinding(f1), "FlipNormals: volume -8, same 8 vertices and 6 faces, still consistent");
    const Mesh f2 = f1.FlipNormals();
    d8test::Check(Near(MeshVolume(f2), 8.0, 1e-9), "flipping twice restores +8");
  }
  {
    Mesh box = QuadBox(0, 0, 0, 2, 2, 2);
    for (const int f : {1, 3, 4}) {
      ON_MeshFace& face = box.raw().m_F[f];
      std::swap(face.vi[1], face.vi[3]);
    }
    d8test::Check(!ConsistentWinding(box), "fixture: three reversed faces break the winding");
    const int flips = box.UnifyNormals();
    d8test::Check(flips == 3 && ConsistentWinding(box) && Near(MeshVolume(box), 8.0, 1e-9), "faces 1, 3, 4 reversed: exactly 3 flips, consistent winding, volume +8");
    d8test::Check(box.UnifyNormals() == 0, "a second pass changes nothing");
    // Three triangles on the edge 0-1 (a non-manifold edge): (0,1,2) and (0,1,3) walk it the same way and (1,0,4) the other way, but an edge with three faces says nothing about
    // orientation, so nothing is flipped and the faces stay as they are.
    Mesh nm;
    AddV(nm, 0, 0, 0);
    AddV(nm, 1, 0, 0);
    AddV(nm, 0, 1, 0);
    AddV(nm, 0, 0, 1);
    AddV(nm, 0, -1, 0);
    AddTri(nm, 0, 1, 2);
    AddTri(nm, 0, 1, 3);
    AddTri(nm, 1, 0, 4);
    d8test::Check(nm.UnifyNormals() == 0 && FaceIds(nm, 1) == std::vector<int>({0, 1, 3}) && FaceIds(nm, 2) == std::vector<int>({1, 0, 4}), "faces around an edge shared by three faces are left alone: 0 flips");
    Mesh box2 = QuadBox(0, 0, 0, 2, 2, 2);
    for (const int f : {0, 1, 2}) {
      ON_MeshFace& face = box2.raw().m_F[f];
      std::swap(face.vi[1], face.vi[3]);
    }
    box2.UnifyNormals();
    d8test::Check(ConsistentWinding(box2) && Near(MeshVolume(box2), 8.0, 1e-9), "faces 0, 1, 2 reversed (the seed face is inward): the result is turned outward, volume +8");
  }
  {
    Mesh strip;
    AddV(strip, 0, 0, 0);
    AddV(strip, 1, 0, 0);
    AddV(strip, 2, 0, 0);
    AddV(strip, 0, 1, 0);
    AddV(strip, 1, 1, 0);
    AddV(strip, 2, 1, 0);
    AddQuad(strip, 0, 1, 4, 3);
    AddQuad(strip, 1, 4, 5, 2);  // the right quad wound clockwise seen from +z: it walks the shared edge 1 -> 4 like the left quad
    d8test::Check(!ConsistentWinding(strip), "fixture: the second quad is wound against the first");
    Mesh s = strip;
    d8test::Check(s.UnifyNormals() == 1 && ConsistentWinding(s) && FaceIds(s, 0) == std::vector<int>({0, 1, 4, 3}), "the open strip is made consistent by one flip and face 0 keeps its direction");
    Mesh rev;
    AddV(rev, 0, 0, 0);
    AddV(rev, 1, 0, 0);
    AddV(rev, 2, 0, 0);
    AddV(rev, 0, 1, 0);
    AddV(rev, 1, 1, 0);
    AddV(rev, 2, 1, 0);
    AddQuad(rev, 3, 4, 1, 0);
    AddQuad(rev, 4, 5, 2, 1);
    d8test::Check(ConsistentWinding(rev) && rev.UnifyNormals() == 0 && FaceIds(rev, 0) == std::vector<int>({3, 4, 1, 0}), "a consistently reversed open strip is left as it is (no outside to point to)");
  }
}

}  // namespace
