// SQ21 mesh squad: selection helpers on a mesh (D8-SKETCHUP-EXT-0041) and Set Sharpness by Angle (D8-BLENDER-MESH-0144).
//
// Selection oracle: on an n x n grid of quads (face id = j n + i, vertex id = j (n + 1) + i) two faces share an edge when their grid positions differ by one step in i or in j
// (Manhattan distance 1) and touch when they differ by at most one step in both (Chebyshev distance 1). Growing a selection by one ring adds every face at that distance,
// shrinking it removes every selected face that has an unselected face at that distance (a face at the border of the grid has fewer neighbours; missing ones do not count).
// These are computed here by two plain loops over the (i, j) pairs. The edge loop of a regular grid runs straight through every four-edge vertex and stops at a boundary vertex
// of three edges; on a cylinder without caps both the boundary rings and the middle ring of a three-ring tube close up.
//
// Sharpness oracle: a fold of quads whose normals differ by exactly the angle between their planes: the strip A (the plane z = 0), B (tilted up 30 degrees about the line y = 1),
// C (tilted 70 degrees from A about the line y = 2, i.e. 40 degrees from B... see Fold) gives the angle between neighbours as the angle between the plane normals, worked out
// below in Fold from n = (cos t sin... ) by hand. A cube has twelve edges at 90 degrees.
#include <algorithm>
#include <cmath>
#include <set>
#include <stdexcept>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_edit.h"
#include "dino8/kernel/mesh_edit_sq13.h"
#include "sq10_mesh_support.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;

std::vector<int> RefGrow(int n, const std::vector<int>& sel, bool vertex_step) {
  std::set<int> s(sel.begin(), sel.end());
  std::vector<int> out;
  for (int j = 0; j < n; ++j)
    for (int i = 0; i < n; ++i) {
      bool in = s.count(j * n + i) > 0;
      for (int dj = -1; dj <= 1 && !in; ++dj)
        for (int di = -1; di <= 1 && !in; ++di) {
          if (!vertex_step && std::abs(di) + std::abs(dj) != 1) continue;
          const int a = i + di, b = j + dj;
          if (a >= 0 && a < n && b >= 0 && b < n && s.count(b * n + a) > 0) in = true;
        }
      if (in) out.push_back(j * n + i);
    }
  return out;
}

std::vector<int> RefShrink(int n, const std::vector<int>& sel, bool vertex_step) {
  std::set<int> s(sel.begin(), sel.end());
  std::vector<int> out;
  for (int f : sel) {
    const int i = f % n, j = f / n;
    bool keep = true;
    for (int dj = -1; dj <= 1; ++dj)
      for (int di = -1; di <= 1; ++di) {
        if (di == 0 && dj == 0) continue;
        if (!vertex_step && std::abs(di) + std::abs(dj) != 1) continue;
        const int a = i + di, b = j + dj;
        if (a >= 0 && a < n && b >= 0 && b < n && s.count(b * n + a) == 0) keep = false;
      }
    if (keep) out.push_back(f);
  }
  std::sort(out.begin(), out.end());
  return out;
}

// a tube without caps: `rings` rings of n vertices, quads between consecutive rings
Mesh Tube(int n, int rings) {
  Mesh m;
  for (int r = 0; r < rings; ++r)
    for (int i = 0; i < n; ++i) {
      const double a = 6.283185307179586 * i / n;
      m.raw().m_V.Append(ON_3fPoint(float(std::cos(a)), float(std::sin(a)), float(r)));
    }
  for (int r = 0; r + 1 < rings; ++r)
    for (int i = 0; i < n; ++i) sq10::AddQuad(m, r * n + i, r * n + (i + 1) % n, (r + 1) * n + (i + 1) % n, (r + 1) * n + i);
  return m;
}

std::vector<int> Sorted(std::vector<int> v) {
  std::sort(v.begin(), v.end());
  return v;
}

}  // namespace

D8_EXTRA_TEST(Sq21MeshSelectionGrowAndShrinkByOneRing) {
  using namespace sq10;
  const int n = 6;
  const Mesh sheet = FlatSheet(n, 1.0);
  // fixtures chosen to exercise the interior, a corner of the grid and the border
  const std::vector<std::vector<int>> picks = {{14}, {0}, {5}, {2}, {14, 15, 20, 21}, {7, 8, 9, 13, 14, 15, 19, 20, 21}, {0, 1, 6, 7}, {14, 21}};
  for (const auto& sel : picks) {
    for (const bool vertex_step : {true, false}) {
      d8test::Check(GrowFaceSelection(sheet, sel, vertex_step) == RefGrow(n, sel, vertex_step), "grow by one ring equals the ring on the grid");
      d8test::Check(ShrinkFaceSelection(sheet, sel, vertex_step) == RefShrink(n, sel, vertex_step), "shrink by one ring equals the erosion on the grid");
    }
  }
  // hand worked values: one face in the middle (14 = i 2, j 2)
  d8test::Check(GrowFaceSelection(sheet, {14}, true) == std::vector<int>({7, 8, 9, 13, 14, 15, 19, 20, 21}), "one face grows to its 3 x 3 block through its vertices");
  d8test::Check(GrowFaceSelection(sheet, {14}, false) == std::vector<int>({8, 13, 14, 15, 20}), "or to the plus shape through its edges");
  d8test::Check(ShrinkFaceSelection(sheet, {7, 8, 9, 13, 14, 15, 19, 20, 21}, true) == std::vector<int>({14}), "the 3 x 3 block shrinks to its centre");
  d8test::Check(ShrinkFaceSelection(sheet, {14}, true).empty() && ShrinkFaceSelection(sheet, {14}, false).empty(), "a single interior face shrinks to nothing");
  // the whole sheet has no unselected neighbour at all: it does not shrink at the border of the mesh
  std::vector<int> all;
  for (int i = 0; i < n * n; ++i) all.push_back(i);
  d8test::Check(ShrinkFaceSelection(sheet, all, true) == all && GrowFaceSelection(sheet, all, true) == all, "the whole sheet neither grows nor shrinks");
  // grow then shrink is not the identity on two apart faces (negative control for a no-op)
  d8test::Check(GrowFaceSelection(sheet, {14, 21}, true) != std::vector<int>({14, 21}), "growing really adds faces");
  bool threw = false;
  try { (void)GrowFaceSelection(sheet, {36}, true); } catch (const std::invalid_argument&) { threw = true; }
  d8test::Check(threw, "a face outside the mesh is refused");
}

D8_EXTRA_TEST(Sq21MeshSelectionLoopsAndLinkedFaces) {
  using namespace sq10;
  const int n = 5;
  const Mesh sheet = FlatSheet(n, 1.0);
  // the edge (13, 14) lies on the grid row j = 2 (vertex ids 12..17) and the loop through it runs along that whole row
  const MeshEdgeLoop row = EdgeLoopThrough(sheet, 13, 14);
  d8test::Check(!row.closed && Sorted(row.vertices) == std::vector<int>({12, 13, 14, 15, 16, 17}), "the loop through an interior horizontal edge is the whole row of six vertices, open");
  const MeshEdgeLoop col = EdgeLoopThrough(sheet, 8, 14);
  d8test::Check(!col.closed && Sorted(col.vertices) == std::vector<int>({2, 8, 14, 20, 26, 32}), "and through a vertical edge the whole column");
  const MeshEdgeLoop rim = EdgeLoopThrough(sheet, 0, 1);
  std::vector<int> boundary;  // the 20 vertices of the outer ring of the 6 x 6 vertex grid
  for (int j = 0; j <= n; ++j)
    for (int i = 0; i <= n; ++i)
      if (i == 0 || j == 0 || i == n || j == n) boundary.push_back(j * (n + 1) + i);
  d8test::Check(rim.closed && Sorted(rim.vertices) == boundary, "an edge on the boundary of a sheet gives the whole boundary ring of 20 vertices, closed");
  const Mesh tube = Tube(8, 3);
  const MeshEdgeLoop mid = EdgeLoopThrough(tube, 8, 9);
  d8test::Check(mid.closed && Sorted(mid.vertices) == std::vector<int>({8, 9, 10, 11, 12, 13, 14, 15}), "the middle ring of a tube is a closed loop of its 8 vertices");
  const MeshEdgeLoop bot = EdgeLoopThrough(tube, 0, 1);
  d8test::Check(bot.closed && Sorted(bot.vertices) == std::vector<int>({0, 1, 2, 3, 4, 5, 6, 7}), "the boundary ring of a tube is a closed loop of its 8 vertices");
  for (const int ring : {3, 4}) {
    const Mesh small = Tube(ring, 3);
    const MeshEdgeLoop sl = EdgeLoopThrough(small, ring, ring + 1);
    std::vector<int> want;
    for (int i = 0; i < ring; ++i) want.push_back(ring + i);
    d8test::Check(sl.closed && Sorted(sl.vertices) == want, "the middle ring of a tube with only 3 or 4 sides is still a closed loop of exactly its vertices");
  }
  bool threw = false;
  try { (void)EdgeLoopThrough(sheet, 0, 14); } catch (const std::invalid_argument&) { threw = true; }
  d8test::Check(threw, "a pair of vertices that is not an edge is refused");
  // linked faces: patch A (a 2 x 2 grid), patch B (a separate quad), and a quad C that touches A at one corner vertex only
  Mesh m;
  for (int j = 0; j <= 2; ++j)
    for (int i = 0; i <= 2; ++i) m.raw().m_V.Append(ON_3fPoint(float(i), float(j), 0.0f));  // 0..8
  AddQuad(m, 0, 1, 4, 3); AddQuad(m, 1, 2, 5, 4); AddQuad(m, 3, 4, 7, 6); AddQuad(m, 4, 5, 8, 7);  // faces 0..3
  const int b0 = m.raw().m_V.Count();
  m.raw().m_V.Append(ON_3fPoint(10, 0, 0)); m.raw().m_V.Append(ON_3fPoint(11, 0, 0)); m.raw().m_V.Append(ON_3fPoint(11, 1, 0)); m.raw().m_V.Append(ON_3fPoint(10, 1, 0));
  AddQuad(m, b0, b0 + 1, b0 + 2, b0 + 3);  // face 4
  const int c0 = m.raw().m_V.Count();
  m.raw().m_V.Append(ON_3fPoint(3, 2, 0)); m.raw().m_V.Append(ON_3fPoint(3, 3, 0)); m.raw().m_V.Append(ON_3fPoint(2, 3, 0));
  AddQuad(m, 8, c0, c0 + 1, c0 + 2);  // face 5 shares vertex 8 with face 3 only
  d8test::Check(LinkedFaces(m, 0) == std::vector<int>({0, 1, 2, 3}) && LinkedFaces(m, 3) == std::vector<int>({0, 1, 2, 3}), "linked faces of a patch: the patch, crossing edges only (not the corner-touching quad, not the separate one)");
  d8test::Check(LinkedFaces(m, 4) == std::vector<int>({4}) && LinkedFaces(m, 5) == std::vector<int>({5}), "a separate quad and a corner-touching quad are linked to nothing");
  bool threw2 = false;
  try { (void)LinkedFaces(m, 6); } catch (const std::invalid_argument&) { threw2 = true; }
  d8test::Check(threw2, "a seed outside the mesh is refused");
}

namespace {
// A fold of three quads side by side along y, each 2 wide (x from 0 to 2) and 1 deep: A in the plane z = 0 over y in [0, 1]; B continues from the edge y = 1 rising at
// `ab` degrees (its normal is the normal of A turned by `ab` about the x axis); C continues from B's far edge, turned a further `bc` degrees. The angle between the normals of
// two neighbours is then exactly the turn between them: ab for the edge A|B and bc for the edge B|C.
Mesh Fold(double ab, double bc) {
  const double a1 = ab * 3.14159265358979323846 / 180.0, a2 = (ab + bc) * 3.14159265358979323846 / 180.0;
  Mesh m;
  const double y1 = 1.0, z1 = 0.0;
  const double y2 = y1 + std::cos(a1), z2 = z1 + std::sin(a1);
  const double y3 = y2 + std::cos(a2), z3 = z2 + std::sin(a2);
  const double ys[4] = {0.0, y1, y2, y3}, zs[4] = {0.0, z1, z2, z3};
  for (int r = 0; r < 4; ++r) {
    m.raw().m_V.Append(ON_3fPoint(0.0f, float(ys[r]), float(zs[r])));
    m.raw().m_V.Append(ON_3fPoint(2.0f, float(ys[r]), float(zs[r])));
  }
  for (int r = 0; r < 3; ++r) sq10::AddQuad(m, 2 * r, 2 * r + 1, 2 * r + 3, 2 * r + 2);
  return m;
}
}  // namespace

D8_EXTRA_TEST(Sq21MeshSetSharpnessByAngleMarksOnlyEdgesAboveTheAngle) {
  using namespace sq10;
  const Mesh fold = Fold(30.0, 40.0);  // edge A|B turns 30, edge B|C turns 40
  const MeshEdgeKey ab(2, 3), bc(4, 5);
  d8test::Check(SharpMeshEdges(fold, 20.0) == std::vector<MeshEdgeKey>({ab, bc}), "angle 20: both folds (30 and 40 degrees) are sharp");
  d8test::Check(SharpMeshEdges(fold, 35.0) == std::vector<MeshEdgeKey>({bc}), "angle 35: only the 40 degree fold is sharp");
  d8test::Check(SharpMeshEdges(fold, 45.0).empty(), "angle 45: nothing is sharp (boundary edges, with one face, never are)");
  d8test::Check(SharpMeshEdges(fold, 29.9) == std::vector<MeshEdgeKey>({ab, bc}) && SharpMeshEdges(fold, 30.1) == std::vector<MeshEdgeKey>({bc}), "the 30 degree fold flips at 30");
  d8test::Check(SharpMeshEdges(fold, 39.9) == std::vector<MeshEdgeKey>({bc}) && SharpMeshEdges(fold, 40.1).empty(), "the 40 degree fold flips at 40");
  // stored marking: Shade Smooth by Angle replaces the old marking, or keeps the old edges of the mesh with the option
  const std::vector<MeshEdgeKey> old = {MeshEdgeKey(0, 2), MeshEdgeKey(90, 91)};  // (0, 2) is a boundary edge of the mesh, (90, 91) is not an edge at all
  const ShadeSmoothResult replace = ShadeSmoothByAngle(fold, 35.0, false, old);
  const ShadeSmoothResult keep = ShadeSmoothByAngle(fold, 35.0, true, old);
  d8test::Check(replace.smooth && replace.sharp_edges == std::vector<MeshEdgeKey>({bc}), "without keeping, the new marking replaces the old one");
  d8test::Check(keep.sharp_edges == std::vector<MeshEdgeKey>({MeshEdgeKey(0, 2), bc}), "with keeping, the old edge that exists stays marked, the one that is not an edge is dropped, and the new one is added");
  // dependent result: splitting the marked edges separates the faces there
  const Mesh both = SplitMeshEdges(fold, SharpMeshEdges(fold, 20.0));
  const Mesh one = SplitMeshEdges(fold, SharpMeshEdges(fold, 35.0));
  const Mesh none = SplitMeshEdges(fold, SharpMeshEdges(fold, 45.0));
  d8test::Check(CountsOf(both).v == 12 && CountsOf(one).v == 10 && CountsOf(none).v == 8, "splitting at the sharp edges: 12 vertices when both folds are marked, 10 for one, 8 for none (the fold of three quads has 8)");
  // a cube: all twelve edges sit at exactly 90 degrees
  const Mesh box = QuadBox(0, 0, 0, 1, 1, 1);
  d8test::Check(SharpMeshEdges(box, 89.0).size() == 12 && SharpMeshEdges(box, 91.0).empty(), "a cube: twelve sharp edges at angle 89, none at 91");
  d8test::Check(SharpMeshEdges(box, 90.0).empty() && ShadeSmoothByAngle(box, 90.0, false, {}).sharp_edges.empty(), "a cube at exactly 90 degrees: an edge exactly at the angle is not sharp");
  d8test::Check(SharpMeshEdges(box, 0.0).size() == 12, "angle 0 marks every edge that is not flat: the twelve cube edges");
  d8test::Check(SharpMeshEdges(Fold(0.0, 0.0), 0.0).empty(), "a flat strip has no sharp edge even at angle 0");
  // an edge shared by three faces (three quads fanned about the line y = 0, z = 0 at 0, 90 and 180 degrees) is never listed
  Mesh fin;
  fin.raw().m_V.Append(ON_3fPoint(0, 0, 0));
  fin.raw().m_V.Append(ON_3fPoint(2, 0, 0));
  fin.raw().m_V.Append(ON_3fPoint(2, 1, 0));
  fin.raw().m_V.Append(ON_3fPoint(0, 1, 0));
  fin.raw().m_V.Append(ON_3fPoint(2, 0, 1));
  fin.raw().m_V.Append(ON_3fPoint(0, 0, 1));
  fin.raw().m_V.Append(ON_3fPoint(2, -1, 0));
  fin.raw().m_V.Append(ON_3fPoint(0, -1, 0));
  AddQuad(fin, 0, 1, 2, 3);  // the plane z = 0 towards +y
  AddQuad(fin, 1, 0, 5, 4);  // the plane y = 0 towards +z
  AddQuad(fin, 0, 1, 6, 7);  // the plane z = 0 towards -y
  d8test::Check(SharpMeshEdges(fin, 10.0).empty(), "an edge shared by three faces is never marked sharp");
  bool neg = false, nan = false;
  try { (void)SharpMeshEdges(box, -1.0); } catch (const std::invalid_argument&) { neg = true; }
  try { (void)SharpMeshEdges(box, std::nan("")); } catch (const std::invalid_argument&) { nan = true; }
  d8test::Check(neg && nan, "a negative or non-finite angle is refused");
}
