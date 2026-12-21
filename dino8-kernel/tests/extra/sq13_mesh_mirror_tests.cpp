// SQ13 mesh squad, file mirror: Select Mirror in edge and face mode, and Symmetrize of a plain mesh.
//  * A centred 4 x 4 cell sheet has vertex (i, j) at (i - 2, j - 2, 0); its mirror in the plane x = 0 sends (i, j) to (4 - i, j), cell (i, j)
//    to cell (3 - i, j), and so on, so every image is a lattice formula.
//  * Half of a 5 x 10 x 10 box, mirrored into the whole 10 x 10 x 10 box: V 12, E 20, F 10, volume 1000, area 600.
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_edit.h"
#include "dino8/kernel/mesh_edit_sq13b.h"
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

Mesh CenteredSheet(int n) {
  Mesh m;
  for (int j = 0; j <= n; ++j)
    for (int i = 0; i <= n; ++i) m.raw().m_V.Append(ON_3fPoint(float(i - n / 2), float(j - n / 2), 0.0f));
  for (int j = 0; j < n; ++j)
    for (int i = 0; i < n; ++i) AddQuad(m, j * (n + 1) + i, j * (n + 1) + i + 1, (j + 1) * (n + 1) + i + 1, (j + 1) * (n + 1) + i);
  return m;
}

MeshEdgeKey E(int a, int b) { return {std::min(a, b), std::max(a, b)}; }
using Edges = std::vector<MeshEdgeKey>;

int CountAt(const Mesh& m, double x, double y, double z, double tol) {
  int n = 0;
  for (int i = 0; i < m.raw().m_V.Count(); ++i)
    if (Vtx(m, i).DistanceTo(Point3d(x, y, z)) <= tol) ++n;
  return n;
}

// Half of the 10-box on one side of the plane through the origin normal to `axis`: local coordinates (u0, u1, u2) in [0, 5] x [0, 10] x [0, 10]
// map to world[axis] = sign * u0, world[axis + 1] = u1, world[axis + 2] = u2 (cyclic, so a positive sign keeps the handedness; a negative sign reverses
// the corner order of every face). `drift` moves the four vertices with u0 = 0 by that much along the axis (towards the source side).
Mesh HalfBox(int axis, int sign, bool with_cap, double drift = 0.0) {
  const Mesh local = QuadBox(0, 0, 0, 5, 10, 10);
  Mesh m;
  for (int v = 0; v < 8; ++v) {
    double u[3] = {double(local.raw().m_V[v].x), double(local.raw().m_V[v].y), double(local.raw().m_V[v].z)};
    if (u[0] == 0.0) u[0] = drift;
    double w[3];
    w[axis] = sign * u[0];
    w[(axis + 1) % 3] = u[1];
    w[(axis + 2) % 3] = u[2];
    m.raw().m_V.Append(ON_3fPoint(float(w[0]), float(w[1]), float(w[2])));
  }
  for (int f = 0; f < 6; ++f) {
    if (f == 3 && !with_cap) continue;  // local face 3 lies in u0 = 0
    std::vector<int> r = Ring(local, f);
    if (sign < 0) std::reverse(r.begin(), r.end());
    AddQuad(m, r[0], r[1], r[2], r[3]);
  }
  return m;
}

}  // namespace

// Select Mirror in edge and face mode (D8-BLENDER-SPLIT-5808).
// Clause list: (1) the image of an edge / face is the edge / face on the counterpart vertices; (2) a counterpart is the vertex within the threshold of
// the mirror image of the vertex; (3) an edge or face with no image contributes nothing (a missing counterpart, or counterparts that are not joined by
// an edge / that are not the corners of a face); (4) an edge or face on the plane is its own image; (5) Extend keeps the selection; (6) the axis picks
// the plane x, y or z; (7) an axis outside 0..2, a bad threshold, an edge not in the mesh or a face out of range is refused.
// Oracle: the centred 4 x 4 cell sheet, vertex id 5 j + i at (i - 2, j - 2), cell id 4 j + i. In x: vertex (i, j) -> (4 - i, j), cell (i, j) -> (3 - i, j).
D8_EXTRA_TEST(Sq13MeshSelectMirrorEdgesAndFacesFollowTheCounterparts) {
  const Mesh sheet = CenteredSheet(4);
  // x plane. The horizontal edge (0,1)-(1,1) = ids 5-6 has the image (4,1)-(3,1) = ids 9-8.
  d8test::Check(MirroredEdges(sheet, {E(5, 6)}, 0) == Edges{E(8, 9)}, "x: edge 5-6 mirrors to 8-9");
  d8test::Check(MirroredEdges(sheet, {E(6, 5)}, 0) == Edges{E(8, 9)}, "an edge key with the larger id first is the same edge");
  d8test::Check(MirroredEdges(sheet, {E(5, 6)}, 0, 1e-4, true) == (Edges{E(5, 6), E(8, 9)}), "extend keeps the selected edge");
  d8test::Check(MirroredEdges(sheet, {E(1, 6)}, 0) == Edges{E(3, 8)}, "x: the vertical edge (1,0)-(1,1) = 1-6 mirrors to (3,0)-(3,1) = 3-8");
  d8test::Check(MirroredEdges(sheet, {E(2, 7)}, 0) == Edges{E(2, 7)} && MirroredEdges(sheet, {E(2, 7)}, 0, 1e-4, true) == Edges{E(2, 7)}, "an edge on the plane (ids 2-7) is its own image");
  d8test::Check(MirroredEdges(sheet, {E(5, 6), E(1, 6)}, 0) == (Edges{E(3, 8), E(8, 9)}), "two edges give their two images, sorted");
  d8test::Check(MirroredEdges(sheet, {E(6, 7)}, 0) == Edges{E(7, 8)}, "an edge across the plane: (1,1)-(2,1) mirrors to (3,1)-(2,1)");
  d8test::Check(MirroredEdges(sheet, {E(5, 6)}, 1) == Edges{E(15, 16)}, "y plane: (0,1)-(1,1) mirrors to (0,3)-(1,3) = 15-16");
  d8test::Check(MirroredEdges(sheet, {E(5, 6)}, 2) == Edges{E(5, 6)}, "z plane: every vertex is on it, the edge is its own image");
  d8test::Check(MirroredEdges(sheet, {}, 0).empty(), "empty selection, empty result");
  // A counterpart 0.3 off is missed at the default threshold and found at 0.5.
  Mesh skew = CenteredSheet(4);
  skew.raw().m_V[9].x += 0.3f;
  d8test::Check(MirroredEdges(skew, {E(5, 6)}, 0).empty(), "counterpart 0.3 off: no image at the default threshold");
  d8test::Check(MirroredEdges(skew, {E(5, 6)}, 0, 1e-4, true) == Edges{E(5, 6)}, "with extend only the selection remains");
  d8test::Check(MirroredEdges(skew, {E(5, 6)}, 0, 0.5) == Edges{E(8, 9)}, "threshold 0.5 finds it");
  // A vertex without a counterpart must not borrow one: vertex 0 (-2,-2) moved 0.3 in x leaves the vertices 0 and 4 (2,-2) without a mirror partner in x. The edges and
  // cells that use vertex 4 or 0 have no image, whatever the vertices 0 and 1 around the missing one are joined to; the others still map.
  Mesh skew0 = CenteredSheet(4);
  skew0.raw().m_V[0].x += 0.3f;
  d8test::Check(MirroredEdges(skew0, {E(3, 4)}, 0).empty() && MirroredEdges(skew0, {E(4, 9)}, 0).empty(), "edges 3-4 and 4-9 touch the vertex 4 without a counterpart: no image");
  d8test::Check(MirroredEdges(skew0, {E(4, 9), E(5, 6)}, 0) == Edges{E(8, 9)}, "a missing image in the list does not stop the others: 5-6 still maps to 8-9");
  d8test::Check(MirroredFaces(skew0, {3}, 0).empty(), "cell 3 has the corner 4 without a counterpart: no image");
  d8test::Check(MirroredFaces(skew0, {3, 1}, 0) == std::vector<int>{2}, "a cell without an image does not stop the next one: cell 1 still maps to cell 2");
  d8test::Check(MirroredFaces(skew0, {3}, 0, 0.5) == std::vector<int>{0}, "threshold 0.5 finds the counterpart of 4: cell 3 maps to cell 0");
  // The same with vertex 3 (1,-2) moved 0.3 in y: it has no counterpart, and the edge 3-4 has no image (4 itself mirrors to the vertex 0, which is joined to 1).
  Mesh skew3 = CenteredSheet(4);
  skew3.raw().m_V[3].y += 0.3f;
  d8test::Check(MirroredEdges(skew3, {E(3, 4)}, 0).empty() && MirroredEdges(skew3, {E(3, 4)}, 0, 1e-4, true) == Edges{E(3, 4)}, "vertex 3 moved: the edge 3-4 has no image (with extend only itself)");
  // Counterparts that are not joined by an edge: the diagonal A-D of two triangles (A, B, D) (A, D, C) maps to B-C, which is not an edge.
  Mesh tri;
  const float pts[4][2] = {{-1, 0}, {1, 0}, {-1, 1}, {1, 1}};
  for (const auto& p : pts) tri.raw().m_V.Append(ON_3fPoint(p[0], p[1], 0.0f));
  AddTri(tri, 0, 1, 3);
  AddTri(tri, 0, 3, 2);
  d8test::Check(MirroredEdges(tri, {E(0, 3)}, 0).empty(), "diagonal A-D: the counterparts B and C are not joined by an edge");
  d8test::Check(MirroredEdges(tri, {E(0, 2)}, 0) == Edges{E(1, 3)}, "left side A-C mirrors to the right side B-D");
  d8test::Check(MirroredEdges(tri, {E(0, 1)}, 0) == Edges{E(0, 1)}, "the bottom edge A-B is its own image");
  d8test::Check(MirroredFaces(tri, {0}, 0).empty() && MirroredFaces(tri, {1}, 0).empty(), "triangles whose mirrored corners are not a face have no image");
  Mesh quad;
  for (const auto& p : pts) quad.raw().m_V.Append(ON_3fPoint(p[0], p[1], 0.0f));
  AddQuad(quad, 0, 1, 3, 2);
  d8test::Check(MirroredFaces(quad, {0}, 0) == std::vector<int>{0}, "a face symmetric about the plane is its own image");
  // Faces: cell (i, j) = id 4 j + i, x: cell (i, j) -> (3 - i, j).
  d8test::Check(MirroredFaces(sheet, {0, 1, 5}, 0) == (std::vector<int>{2, 3, 6}), "x: cells 0, 1, 5 mirror to 3, 2, 6");
  d8test::Check(MirroredFaces(sheet, {0, 1, 5}, 0, 1e-4, true) == (std::vector<int>{0, 1, 2, 3, 5, 6}), "extend keeps the selected cells");
  d8test::Check(MirroredFaces(sheet, {0, 5}, 1) == (std::vector<int>{9, 12}), "y: cell (0,0) -> (0,3) = 12 and (1,1) -> (1,2) = 9");
  d8test::Check(MirroredFaces(sheet, {7}, 2) == std::vector<int>{7}, "z: each cell is its own image");
  d8test::Check(MirroredFaces(skew, {0}, 0).empty() && MirroredFaces(skew, {0}, 0, 0.5) == std::vector<int>{3}, "counterpart 0.3 off: cell 0 has an image only with threshold 0.5 (cell 3)");
  d8test::Check(Throws([&] { MirroredEdges(sheet, {E(5, 6)}, 3); }) && Throws([&] { MirroredEdges(sheet, {E(5, 6)}, -1); }) && Throws([&] { MirroredFaces(sheet, {0}, 3); }), "an axis outside 0..2 is refused");
  d8test::Check(Throws([&] { MirroredEdges(sheet, {E(5, 6)}, 0, -1.0); }) && Throws([&] { MirroredFaces(sheet, {0}, 0, std::nan("")); }), "a negative or NaN threshold is refused");
  d8test::Check(Throws([&] { MirroredEdges(sheet, {E(0, 6)}, 0); }) && Throws([&] { MirroredFaces(sheet, {16}, 0); }) && Throws([&] { MirroredFaces(sheet, {-1}, 0); }), "an edge not in the mesh or a face out of range is refused");
}

// Symmetrize of a plain mesh (D8-BLENDER-SPLIT-5809).
// Clause list: (1) the source half is the positive or the negative side of the axis plane through the origin; (2) kept faces plus their mirror images with
// reversed corner order give the closed whole; (3) plane vertices (within the threshold) are shared and moved onto the plane, all others duplicated;
// (4) faces with a corner beyond the source side are dropped, faces lying in the plane are dropped; (5) all six directions; (6) a triangle stays a
// triangle, a quad a quad; (7) an axis outside 0..2 or a bad threshold is refused.
// Oracle: the half of a 5 x 10 x 10 box (open at the plane) becomes the 10 x 10 x 10 box: V 12, E 20, F 10, volume 1000, area 600, the extent along the axis
// from -5 to 5 for a source on the positive side. Seam vertices drifted 1e-4 off the plane are welded at the threshold 1e-3 and not at 1e-9 (then V 16, E 24).
D8_EXTRA_TEST(Sq13MeshSymmetrizePlainMeshMirrorsTheSourceHalf) {
  for (int axis = 0; axis < 3; ++axis)
    for (int sign : {1, -1}) {
      const Mesh half = HalfBox(axis, sign, false);
      d8test::Check(half.raw().m_F.Count() == 5 && !ClosedAndConsistent(half) && NakedLoopCount(half) == 1, "half box fixture: 5 faces, open with one boundary loop");
      const Mesh whole = SymmetrizeMesh(half, axis, sign > 0);
      const Counts c = CountsOf(whole);
      d8test::Check(c.v == 12 && c.e == 20 && c.f == 10 && c.Euler() == 2, W("axis %.0f sign %.0f: V 12, E 20, F 10, Euler 2", axis, sign));
      d8test::Check(ClosedAndConsistent(whole) && Near(SignedVolume(whole), 1000.0, 1e-3) && Near(TotalArea(whole), 600.0, 1e-3), W("axis %.0f sign %.0f: closed, outward, volume 1000, area 600", axis, sign));
      double lo = 1e9, hi = -1e9;
      bool quads = true;
      for (int v = 0; v < whole.raw().m_V.Count(); ++v) {
        const double a = axis == 0 ? whole.raw().m_V[v].x : axis == 1 ? whole.raw().m_V[v].y : whole.raw().m_V[v].z;
        lo = std::min(lo, a);
        hi = std::max(hi, a);
      }
      for (int f = 0; f < whole.raw().m_F.Count(); ++f) quads = quads && whole.raw().m_F[f].IsQuad();
      d8test::Check(Near(lo, -5.0, 1e-5) && Near(hi, 5.0, 1e-5) && quads, W("axis %.0f sign %.0f: extent -5 to 5 along the axis, ten quads", axis, sign));
      // The seam vertices are exactly on the plane.
      int on_plane = 0;
      for (int v = 0; v < whole.raw().m_V.Count(); ++v) {
        const double a = axis == 0 ? whole.raw().m_V[v].x : axis == 1 ? whole.raw().m_V[v].y : whole.raw().m_V[v].z;
        if (a == 0.0) ++on_plane;
      }
      d8test::Check(on_plane == 4, "four vertices are on the plane, shared by the two halves");
      // The wrong source side keeps nothing: every vertex of the half is on the other side.
      const Mesh none = SymmetrizeMesh(half, axis, sign < 0);
      d8test::Check(none.raw().m_F.Count() == 0 && none.raw().m_V.Count() == 0, "the other side as the source: no face qualifies, the result is empty");
    }
  // A cap lying in the plane is dropped.
  const Mesh capped = HalfBox(0, 1, true);
  d8test::Check(capped.raw().m_F.Count() == 6, "fixture with its cap: 6 faces");
  const Counts cc = CountsOf(SymmetrizeMesh(capped, 0, true));
  d8test::Check(cc.v == 12 && cc.f == 10 && cc.e == 20, "the cap in the plane is dropped: V 12, F 10, E 20");
  // Drifted seam: 1e-4 welds at 1e-3 (V 12, E 20), not at 1e-9 (V 16, E 24), not at drift 1e-2 with threshold 1e-3.
  const Mesh drift = HalfBox(0, 1, false, 1e-4);
  Counts d = CountsOf(SymmetrizeMesh(drift, 0, true, 1e-3));
  d8test::Check(d.v == 12 && d.e == 20 && d.f == 10, "drift 1e-4, threshold 1e-3: welded (V 12, E 20)");
  d8test::Check(CountAt(SymmetrizeMesh(drift, 0, true, 1e-3), 0.0, 0.0, 0.0, 1e-9) == 1, "the welded seam vertex sits exactly on the plane");
  d = CountsOf(SymmetrizeMesh(drift, 0, true, 1e-9));
  d8test::Check(d.v == 16 && d.e == 24 && d.f == 10, "drift 1e-4, threshold 1e-9: not welded (V 16, E 24)");
  // The threshold is inclusive: a seam exactly 0.5 off the plane (exact in float) is on it at threshold 0.5, not at 0.4999.
  d = CountsOf(SymmetrizeMesh(HalfBox(0, 1, false, 0.5), 0, true, 0.5));
  d8test::Check(d.v == 12 && d.e == 20 && d.f == 10, "seam 0.5 off, threshold 0.5: on the plane (inclusive), welded");
  d = CountsOf(SymmetrizeMesh(HalfBox(0, 1, false, 0.5), 0, true, 0.4999));
  d8test::Check(d.v == 16 && d.e == 24 && d.f == 10, "seam 0.5 off, threshold 0.4999: not on the plane, V 16, E 24");
  d = CountsOf(SymmetrizeMesh(HalfBox(0, 1, false, 1e-2), 0, true, 1e-3));
  d8test::Check(d.v == 16 && d.e == 24, "drift 1e-2, threshold 1e-3: not welded");
  d = CountsOf(SymmetrizeMesh(HalfBox(0, 1, false, -1e-4), 0, true, 1e-3));
  d8test::Check(d.v == 12 && d.e == 20 && d.f == 10, "a seam vertex 1e-4 on the wrong side is still on the plane at threshold 1e-3");
  // The drifted seam is welded and put exactly on the plane for every axis and both source sides; a seam 0.5 beyond the plane on the wrong side is still on it
  // at threshold 0.5 (inclusive) and its faces are kept.
  for (int axis = 0; axis < 3; ++axis)
    for (int sign : {1, -1}) {
      const Mesh welded = SymmetrizeMesh(HalfBox(axis, sign, false, 1e-4), axis, sign > 0, 1e-3);
      int exact = 0;
      for (int v = 0; v < welded.raw().m_V.Count(); ++v) {
        const double a = axis == 0 ? welded.raw().m_V[v].x : axis == 1 ? welded.raw().m_V[v].y : welded.raw().m_V[v].z;
        if (a == 0.0) ++exact;
      }
      const Counts w = CountsOf(welded);
      d8test::Check(w.v == 12 && w.e == 20 && w.f == 10 && exact == 4, W("axis %.0f sign %.0f: drift 1e-4 welded, 4 vertices exactly on the plane", axis, sign));
      const Counts wrong = CountsOf(SymmetrizeMesh(HalfBox(axis, sign, false, -0.5), axis, sign > 0, 0.5));
      d8test::Check(wrong.v == 12 && wrong.f == 10, W("axis %.0f sign %.0f: seam 0.5 on the wrong side, threshold 0.5: kept and welded", axis, sign));
      const Counts wrong2 = CountsOf(SymmetrizeMesh(HalfBox(axis, sign, false, -0.5), axis, sign > 0, 0.4999));
      d8test::Check(wrong2.f == 2 && wrong2.v == 8, "seam 0.5 on the wrong side, threshold 0.4999: only the far face (4 vertices) qualifies, it and its image remain (V 8, F 2)");
    }
  // An unused vertex in front of the used ones does not stop the numbering of the rest.
  Mesh loose_first;
  loose_first.raw().m_V.Append(ON_3fPoint(9, 9, 9));
  loose_first.raw().m_V.Append(ON_3fPoint(0, 0, 0));
  loose_first.raw().m_V.Append(ON_3fPoint(1, 0, 0));
  loose_first.raw().m_V.Append(ON_3fPoint(1, 1, 0));
  AddTri(loose_first, 1, 2, 3);
  const Mesh lf = SymmetrizeMesh(loose_first, 0, true);
  d8test::Check(lf.raw().m_V.Count() == 5 && lf.raw().m_F.Count() == 2 && Near(TotalArea(lf), 1.0, 1e-6), "a loose vertex before the face vertices is dropped, the rest is kept: V 5, F 2");
  // A triangle with one vertex on the plane: A(0,0,0) B(1,0,0) C(1,1,0) -> two triangles sharing A, mirror B'(-1,0,0), C'(-1,1,0), both facing +z.
  Mesh tri;
  tri.raw().m_V.Append(ON_3fPoint(0, 0, 0));
  tri.raw().m_V.Append(ON_3fPoint(1, 0, 0));
  tri.raw().m_V.Append(ON_3fPoint(1, 1, 0));
  AddTri(tri, 0, 1, 2);
  const Mesh sym = SymmetrizeMesh(tri, 0, true);
  d8test::Check(sym.raw().m_V.Count() == 5 && sym.raw().m_F.Count() == 2 && !sym.raw().m_F[0].IsQuad() && !sym.raw().m_F[1].IsQuad(), "triangle: V 5, F 2, both triangles");
  d8test::Check(CountAt(sym, 0, 0, 0, 1e-9) == 1 && CountAt(sym, -1, 0, 0, 1e-6) == 1 && CountAt(sym, -1, 1, 0, 1e-6) == 1 && CountAt(sym, 1, 1, 0, 1e-6) == 1, "the plane vertex is shared; B' and C' are the mirror positions");
  d8test::Check(Near(TotalArea(sym), 1.0, 1e-6), "total area 1");
  const std::vector<Vector3d> nn = sym.ComputeFaceNormals();
  d8test::Check(nn.size() == 2 && Near(nn[0].z, 1.0, 1e-9) && Near(nn[1].z, 1.0, 1e-9), "the mirrored triangle has reversed corner order: both normals +z");
  // A sheet lying in the plane has no face outside it: nothing remains.
  Mesh flat;
  flat.raw().m_V.Append(ON_3fPoint(0, 0, 0));
  flat.raw().m_V.Append(ON_3fPoint(0, 1, 0));
  flat.raw().m_V.Append(ON_3fPoint(0, 1, 1));
  AddTri(flat, 0, 1, 2);
  d8test::Check(SymmetrizeMesh(flat, 0, true).raw().m_F.Count() == 0 && SymmetrizeMesh(flat, 0, false).raw().m_F.Count() == 0, "a face lying in the plane is dropped from either side");
  d8test::Check(Throws([&] { SymmetrizeMesh(tri, 3, true); }) && Throws([&] { SymmetrizeMesh(tri, -1, true); }), "an axis outside 0..2 is refused");
  d8test::Check(Throws([&] { SymmetrizeMesh(tri, 0, true, -1.0); }) && Throws([&] { SymmetrizeMesh(tri, 0, true, std::nan("")); }), "a negative or NaN threshold is refused");
}
