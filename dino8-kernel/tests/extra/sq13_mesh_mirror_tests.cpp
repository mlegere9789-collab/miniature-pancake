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
  d = CountsOf(SymmetrizeMesh(HalfBox(0, 1, false, 1e-2), 0, true, 1e-3));
  d8test::Check(d.v == 16 && d.e == 24, "drift 1e-2, threshold 1e-3: not welded");
  d = CountsOf(SymmetrizeMesh(HalfBox(0, 1, false, -1e-4), 0, true, 1e-3));
  d8test::Check(d.v == 12 && d.e == 20 && d.f == 10, "a seam vertex 1e-4 on the wrong side is still on the plane at threshold 1e-3");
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
