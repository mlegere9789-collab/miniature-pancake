// SQ13 mesh squad, file edit: Flip Quad Tessellation, Merge by Distance with a selection, Merge at a point / first / last, Shrink/Fatten on
// irregular meshes. Expected values are worked out by hand in the comments before the checks.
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

int CountAt(const Mesh& m, double x, double y, double z, double tol) {
  int n = 0;
  for (int i = 0; i < m.raw().m_V.Count(); ++i)
    if (Vtx(m, i).DistanceTo(Point3d(x, y, z)) <= tol) ++n;
  return n;
}

int QuadsIn(const Mesh& m) {
  int q = 0;
  for (int i = 0; i < m.raw().m_F.Count(); ++i)
    if (m.raw().m_F[i].IsQuad()) ++q;
  return q;
}

Mesh SeamPair() {
  Mesh m;
  const float xs[2][2] = {{0.0f, 1.0f}, {1.0004f, 2.0004f}};
  for (int q = 0; q < 2; ++q) {
    m.raw().m_V.Append(ON_3fPoint(xs[q][0], 0, 0));
    m.raw().m_V.Append(ON_3fPoint(xs[q][1], 0, 0));
    m.raw().m_V.Append(ON_3fPoint(xs[q][1], 1, 0));
    m.raw().m_V.Append(ON_3fPoint(xs[q][0], 1, 0));
    AddQuad(m, 4 * q, 4 * q + 1, 4 * q + 2, 4 * q + 3);
  }
  return m;
}

}  // namespace

// Flip Quad Tessellation (D8-BLENDER-MESH-0062).
// Clause list: (1) a listed quad (a b c d) becomes (b c d a): same outline and winding, the split diagonal a-c becomes b-d; (2) triangles
// and unlisted faces are unchanged, vertices and face order unchanged; (3) a face listed twice is turned once; (4) two flips restore the
// diagonal; (5) a face out of range is refused.
// Oracle: the skew quad A(0,0,0) B(2,0,0) C(2,1,1) D(0,1,0). Split on A-C its triangles are ABC with area |AB x AC| / 2 = |(0,-2,2)| / 2 =
// sqrt(8) / 2 and ACD with |AC x AD| / 2 = |(-1,0,2)| / 2 = sqrt(5) / 2: sum 2.53224. Split on B-D the triangles ABD (|(0,0,2)| / 2 = 1) and BCD
// (|BC x BD| / 2 = |(-1,-2,2)| / 2 = 3/2) sum to 2.5.
D8_EXTRA_TEST(Sq13MeshFlipQuadTessellationMovesTheDiagonalOnly) {
  Mesh m;
  const double pts[5][3] = {{0, 0, 0}, {2, 0, 0}, {2, 1, 1}, {0, 1, 0}, {5, 5, 5}};
  for (const auto& p : pts) m.raw().m_V.Append(ON_3fPoint(float(p[0]), float(p[1]), float(p[2])));
  AddQuad(m, 0, 1, 2, 3);
  AddTri(m, 1, 4, 2);
  AddQuad(m, 3, 2, 1, 0);  // the same outline reversed: stays when only face 0 is listed
  const double area_ac = std::sqrt(8.0) / 2.0 + std::sqrt(5.0) / 2.0, area_bd = 2.5;
  const auto tri_area = [&](const Mesh& mm) {  // test-local fan area, split of face i on corners 0 and 2
    double a = 0.0;
    for (int i = 0; i < mm.raw().m_F.Count(); ++i) {
      const std::vector<int> r = Ring(mm, i);
      for (size_t k = 1; k + 1 < r.size(); ++k) a += 0.5 * ON_CrossProduct(Vtx(mm, r[k]) - Vtx(mm, r[0]), Vtx(mm, r[k + 1]) - Vtx(mm, r[0])).Length();
    }
    return a;
  };
  const Mesh one = [&] {
    Mesh q;
    for (int i = 0; i < 4; ++i) q.raw().m_V.Append(ON_3fPoint(float(pts[i][0]), float(pts[i][1]), float(pts[i][2])));
    AddQuad(q, 0, 1, 2, 3);
    return q;
  }();
  d8test::Check(Near(tri_area(one), area_ac, 1e-5) && Near(one.Area(), area_ac, 1e-5), W("before the flip the split is on A-C: area %.5f", tri_area(one)));
  const Mesh flipped = FlipQuadTessellation(one, {0});
  d8test::Check(Ring(flipped, 0) == std::vector<int>({1, 2, 3, 0}), "the quad (0 1 2 3) becomes (1 2 3 0)");
  d8test::Check(Near(tri_area(flipped), area_bd, 1e-5) && Near(flipped.Area(), area_bd, 1e-5), W("after the flip the split is on B-D: area %.5f", tri_area(flipped)));
  d8test::Check(flipped.raw().m_V.Count() == 4 && flipped.raw().m_F.Count() == 1, "vertices and face count are unchanged");
  bool same_pts = true;
  for (int i = 0; i < 4; ++i) same_pts = same_pts && Vtx(flipped, i).DistanceTo(Vtx(one, i)) == 0.0;
  d8test::Check(same_pts, "vertex positions are untouched");
  // The winding: the direction of the area vector (Newell) is the same before and after.
  const auto newell = [&](const Mesh& mm) {
    const std::vector<int> r = Ring(mm, 0);
    Vector3d s(0, 0, 0);
    for (size_t k = 0; k < r.size(); ++k) {
      const Point3d a = Vtx(mm, r[k]), b = Vtx(mm, r[(k + 1) % r.size()]);
      s += Vector3d(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
    }
    return s;
  };
  const Vector3d n0 = newell(one), n1 = newell(flipped);
  d8test::Check(Near((n0 - n1).Length(), 0.0, 1e-5) && n0.z > 0.0, "the outline keeps its winding (same area vector, +z)");
  const Mesh back = FlipQuadTessellation(flipped, {0});
  d8test::Check(Ring(back, 0) == std::vector<int>({2, 3, 0, 1}) && Near(tri_area(back), area_ac, 1e-5), "a second flip restores the diagonal A-C (corners 2 3 0 1)");
  // Selection scoping on a mixed mesh.
  const Mesh sel = FlipQuadTessellation(m, {0});
  d8test::Check(Ring(sel, 0) == std::vector<int>({1, 2, 3, 0}) && Ring(sel, 1) == Ring(m, 1) && Ring(sel, 2) == Ring(m, 2), "only the listed quad changes; the triangle and the other quad stay");
  const Mesh tri_only = FlipQuadTessellation(m, {1});
  bool unchanged = true;
  for (int i = 0; i < 3; ++i) unchanged = unchanged && Ring(tri_only, i) == Ring(m, i);
  d8test::Check(unchanged, "listing a triangle changes nothing");
  const Mesh twice = FlipQuadTessellation(m, {2, 2, 2});
  d8test::Check(Ring(twice, 2) == std::vector<int>({2, 1, 0, 3}) && Ring(twice, 0) == Ring(m, 0), "a face listed three times in one call is turned once");
  d8test::Check(Ring(FlipQuadTessellation(m, {}), 0) == Ring(m, 0), "an empty list changes nothing");
  // A triangle in the middle of the list does not stop the quads after it.
  const Mesh mixed = FlipQuadTessellation(m, {0, 1, 2});
  d8test::Check(Ring(mixed, 0) == std::vector<int>({1, 2, 3, 0}) && Ring(mixed, 1) == Ring(m, 1) && Ring(mixed, 2) == std::vector<int>({2, 1, 0, 3}), "faces 0, 1, 2 listed: both quads turn, the triangle between them stays");
  // Cached normals of the result are dropped (they would describe the old corner order).
  Mesh cached = one;
  cached.raw().ComputeFaceNormals();
  cached.raw().ComputeVertexNormals();
  d8test::Check(cached.raw().m_FN.Count() == 1 && cached.raw().m_N.Count() == 4, "fixture: cached face and vertex normals exist");
  const Mesh dropped = FlipQuadTessellation(cached, {0});
  d8test::Check(dropped.raw().m_FN.Count() == 0 && dropped.raw().m_N.Count() == 0, "the result carries no cached normals");
  // A closed planar box: all six quads flipped keeps the solid.
  const Mesh box = QuadBox(0, 0, 0, 1, 2, 3);
  const Mesh fbox = FlipQuadTessellation(box, {0, 1, 2, 3, 4, 5});
  bool rot = true;
  for (int i = 0; i < 6; ++i) {
    std::vector<int> r = Ring(box, i);
    std::rotate(r.begin(), r.begin() + 1, r.end());
    rot = rot && Ring(fbox, i) == r;
  }
  d8test::Check(rot && ClosedAndConsistent(fbox) && Near(SignedVolume(fbox), 6.0, 1e-5) && Near(TotalArea(fbox), 22.0, 1e-5), "box: every quad rotated by one corner, still closed, volume 6, area 22");
  d8test::Check(Throws([&] { FlipQuadTessellation(m, {3}); }) && Throws([&] { FlipQuadTessellation(m, {-1}); }), "a face out of range is refused");
}

// Merge by Distance with a selection and the Unselected option (D8-BLENDER-SPLIT-0142).
// Clause list: (1) only selected vertices (all when the list is empty) merge among themselves; (2) the lowest-numbered unmerged vertex
// survives with its position and absorbs the later participating vertices within the distance, a cluster is measured from its survivor
// (not chained); (3) the distance is inclusive; (4) with Unselected a selected vertex within the distance of an unselected one merges into it and
// the unselected vertex does not move; (5) corners that merge next to each other turn a quad into a triangle, a face left with fewer than three
// corners or pinched is removed, unused vertices are dropped; (6) negative or non-finite distance, bad vertex are refused.
// Oracle: two quads side by side with a seam gap 0.0004: left corners 0..3 at x 0 and 1, right corners 4..7 at x 1.0004 and 2.0004. Seam
// pairs (1, 4) and (2, 7), 0.0004 apart; every other pair of vertices is at least 1 apart.
D8_EXTRA_TEST(Sq13MeshMergeByDistanceHonoursSelectionAndUnselected) {
  const Mesh seam = SeamPair();
  // All vertices, distance 0.001: both seam pairs merge into the left vertices (1 and 2), 6 vertices, 7 edges, 2 faces.
  const Mesh all = MergeVerticesByDistance(seam, 0.001);
  Counts c = CountsOf(all);
  d8test::Check(c.v == 6 && c.f == 2 && c.e == 7, "all vertices, 0.001: V 6, F 2, E 7");
  d8test::Check(CountAt(all, 1.0, 0, 0, 1e-6) == 1 && CountAt(all, 1.0, 1, 0, 1e-6) == 1 && CountAt(all, 1.0004, 0, 0, 1e-6) == 0 && CountAt(all, 1.0004, 1, 0, 1e-6) == 0,
                "the survivors are the lower-numbered left vertices at x = 1");
  d8test::Check(MergeVerticesByDistance(seam, 0.0001).raw().m_V.Count() == 8 && MergeVerticesByDistance(seam, 0.0001).raw().m_F.Count() == 2, "distance 0.0001 < gap: nothing merges");
  // Selected {1, 4} only: the pair 1-4 merges, the pair 2-7 does not.
  const Mesh one_pair = MergeVerticesByDistance(seam, 0.001, {1, 4});
  c = CountsOf(one_pair);
  d8test::Check(c.v == 7 && c.f == 2 && c.e == 8, "selected {1, 4}: V 7, F 2, E 8");
  d8test::Check(CountAt(one_pair, 1.0, 0, 0, 1e-6) == 1 && CountAt(one_pair, 1.0004, 0, 0, 1e-6) == 0 && CountAt(one_pair, 1.0, 1, 0, 1e-6) == 1 && CountAt(one_pair, 1.0004, 1, 0, 1e-6) == 1,
                "the unselected pair stays apart (vertex 2 at x 1, vertex 7 at x 1.0004), the selected pair merged onto vertex 1");
  d8test::Check(Ring(one_pair, 1).size() == 4, "the right quad keeps 4 corners");
  const Mesh swapped = MergeVerticesByDistance(seam, 0.001, {4, 1});
  d8test::Check(swapped.raw().m_V.Count() == 7 && CountAt(swapped, 1.0, 0, 0, 1e-6) == 1, "the order of the selected list does not matter: survivor is the lower index");
  // Without Unselected, a selection of the right seam vertices alone merges nothing (they are 1 apart).
  d8test::Check(MergeVerticesByDistance(seam, 0.001, {4, 7}, false).raw().m_V.Count() == 8, "selected {4, 7}, no Unselected: nothing merges");
  // With Unselected the right seam vertices merge into the unselected left ones (which do not move).
  const Mesh into_left = MergeVerticesByDistance(seam, 0.001, {4, 7}, true);
  c = CountsOf(into_left);
  d8test::Check(c.v == 6 && c.f == 2 && c.e == 7, "selected {4, 7}, Unselected: V 6, F 2, E 7");
  d8test::Check(CountAt(into_left, 1.0, 0, 0, 1e-6) == 1 && CountAt(into_left, 1.0, 1, 0, 1e-6) == 1 && CountAt(into_left, 1.0004, 0, 0, 1e-6) == 0, "the unselected left vertices stay at x = 1");
  // Selected left seam vertices {1, 2} merge into the higher-numbered unselected right ones, which keep x = 1.0004.
  const Mesh into_right = MergeVerticesByDistance(seam, 0.001, {1, 2}, true);
  c = CountsOf(into_right);
  d8test::Check(c.v == 6 && c.f == 2 && c.e == 7, "selected {1, 2}, Unselected: V 6, F 2, E 7");
  d8test::Check(CountAt(into_right, 1.0004, 0, 0, 1e-6) == 1 && CountAt(into_right, 1.0004, 1, 0, 1e-6) == 1 && CountAt(into_right, 1.0, 0, 0, 1e-6) == 0 && CountAt(into_right, 1.0, 1, 0, 1e-6) == 0,
                "the unselected survivor keeps its position although its index is higher");
  d8test::Check(MergeVerticesByDistance(seam, 0.001, {1, 2}, false).raw().m_V.Count() == 8, "selected {1, 2}, no Unselected: nothing merges");
  // Two unselected vertices within the distance of a selected one: it merges into the lower-numbered one, the other keeps its own faces.
  Mesh two;
  two.raw().m_V.Append(ON_3fPoint(0.0004f, 0, 0));   // 0 unselected
  two.raw().m_V.Append(ON_3fPoint(0, 0, 0));          // 1 selected
  two.raw().m_V.Append(ON_3fPoint(-0.0004f, 0, 0));  // 2 unselected
  two.raw().m_V.Append(ON_3fPoint(5, 0, 0));
  two.raw().m_V.Append(ON_3fPoint(5, 5, 0));
  AddTri(two, 0, 3, 4);
  AddTri(two, 1, 3, 4);
  AddTri(two, 2, 3, 4);
  const Mesh tm = MergeVerticesByDistance(two, 0.001, {1}, true);
  int faces_on_first = 0;
  for (int f = 0; f < tm.raw().m_F.Count(); ++f)
    for (int v : Ring(tm, f))
      if (Vtx(tm, v).DistanceTo(Point3d(0.0004, 0, 0)) < 1e-6) ++faces_on_first;
  d8test::Check(tm.raw().m_V.Count() == 4 && tm.raw().m_F.Count() == 3 && faces_on_first == 2, "selected 1 between unselected 0 and 2: it merges into the lower-numbered 0 (two faces on it), 2 stays with its own face");
  d8test::Check(CountAt(tm, -0.0004, 0, 0, 1e-6) == 1 && CountAt(tm, 0, 0, 0, 1e-6) == 0, "the selected vertex is gone, both unselected vertices keep their positions");
  // Unselected vertices are not merged among themselves: selecting only vertex 0 leaves the seam pairs apart even with the option.
  d8test::Check(MergeVerticesByDistance(seam, 0.001, {0}, true).raw().m_V.Count() == 8, "a selected vertex with no unselected vertex in range merges with nothing");

  // Cluster measured from the survivor: x = 0, 0.0006, 0.0012 with distance 0.001: the first absorbs the second only.
  Mesh row;
  const float xs[3] = {0.0f, 0.0006f, 0.0012f};
  for (float x : xs) row.raw().m_V.Append(ON_3fPoint(x, 0, 0));
  row.raw().m_V.Append(ON_3fPoint(5, 0, 0));
  row.raw().m_V.Append(ON_3fPoint(5, 5, 0));
  AddTri(row, 0, 3, 4);
  AddTri(row, 1, 4, 3);
  AddTri(row, 2, 3, 4);
  const Mesh chain = MergeVerticesByDistance(row, 0.001);
  d8test::Check(chain.raw().m_V.Count() == 4 && chain.raw().m_F.Count() == 3, "x = 0, 0.0006, 0.0012: two clusters, not one chain (4 vertices left)");
  d8test::Check(CountAt(chain, 0.0, 0, 0, 1e-7) == 1 && CountAt(chain, 0.0006, 0, 0, 1e-7) == 0 && CountAt(chain, 0.0012, 0, 0, 1e-7) == 1, "survivors at 0 and 0.0012");
  d8test::Check(MergeVerticesByDistance(row, 0.00125).raw().m_V.Count() == 3, "distance 0.00125 reaches the third point from the survivor: one cluster (3 vertices left)");
  // The distance is inclusive: exactly representable points 0.5 apart.
  Mesh half;
  half.raw().m_V.Append(ON_3fPoint(0, 0, 0));
  half.raw().m_V.Append(ON_3fPoint(0.5f, 0, 0));
  half.raw().m_V.Append(ON_3fPoint(5, 0, 0));
  half.raw().m_V.Append(ON_3fPoint(5, 5, 0));
  AddTri(half, 0, 2, 3);
  AddTri(half, 1, 3, 2);
  d8test::Check(MergeVerticesByDistance(half, 0.5).raw().m_V.Count() == 3, "points exactly 0.5 apart merge at distance 0.5 (inclusive)");
  d8test::Check(MergeVerticesByDistance(half, 0.4999).raw().m_V.Count() == 4, "and do not at 0.4999");
  // Quad to triangle, collapsed triangle removed, pinched quad removed.
  Mesh deg;
  deg.raw().m_V.Append(ON_3fPoint(0, 0, 0));
  deg.raw().m_V.Append(ON_3fPoint(0.0004f, 0, 0));
  deg.raw().m_V.Append(ON_3fPoint(1, 1, 0));
  deg.raw().m_V.Append(ON_3fPoint(0, 1, 0));
  deg.raw().m_V.Append(ON_3fPoint(7, 7, 7));
  AddQuad(deg, 0, 1, 2, 3);
  AddTri(deg, 0, 1, 4);
  const Mesh dm = MergeVerticesByDistance(deg, 0.001);
  d8test::Check(dm.raw().m_V.Count() == 3 && dm.raw().m_F.Count() == 1 && QuadsIn(dm) == 0, "neighbour corners merge: the quad becomes a triangle, the collapsed triangle goes, its apex is dropped");
  // The last and the first corner merge (the closing edge of the ring): the quad becomes a triangle as well.
  Mesh wrap;
  wrap.raw().m_V.Append(ON_3fPoint(0, 0, 0));
  wrap.raw().m_V.Append(ON_3fPoint(1, 0, 0));
  wrap.raw().m_V.Append(ON_3fPoint(1, 1, 0));
  wrap.raw().m_V.Append(ON_3fPoint(0.0004f, 0, 0));
  AddQuad(wrap, 0, 1, 2, 3);
  const Mesh wm = MergeVerticesByDistance(wrap, 0.001);
  d8test::Check(wm.raw().m_V.Count() == 3 && wm.raw().m_F.Count() == 1 && QuadsIn(wm) == 0 && Near(TotalArea(wm), 0.5, 1e-6), "last and first corner merge: the quad becomes the triangle (0,0) (1,0) (1,1) of area 1/2");
  Mesh pinch;
  pinch.raw().m_V.Append(ON_3fPoint(0, 0, 0));
  pinch.raw().m_V.Append(ON_3fPoint(1, 0, 0));
  pinch.raw().m_V.Append(ON_3fPoint(0.0004f, 0, 0));
  pinch.raw().m_V.Append(ON_3fPoint(0, 1, 0));
  AddQuad(pinch, 0, 1, 2, 3);
  const Mesh pm = MergeVerticesByDistance(pinch, 0.001);
  d8test::Check(pm.raw().m_F.Count() == 0 && pm.raw().m_V.Count() == 0, "opposite corners merge: the pinched quad is removed");
  d8test::Check(Throws([&] { MergeVerticesByDistance(seam, -0.1); }) && Throws([&] { MergeVerticesByDistance(seam, std::nan("")); }) && Throws([&] { MergeVerticesByDistance(seam, INFINITY); }),
                "a negative or non-finite distance is refused");
  d8test::Check(Throws([&] { MergeVerticesByDistance(seam, 0.1, {8}); }) && Throws([&] { MergeVerticesByDistance(seam, 0.1, {-1}); }), "a selected vertex out of range is refused");
  d8test::Check(!Throws([&] { MergeVerticesByDistance(seam, 0.0); }) && MergeVerticesByDistance(seam, 0.0).raw().m_V.Count() == 8, "distance 0 is allowed and merges only coincident vertices");
}

// Merge at a point / first / last (D8-BLENDER-SPLIT-5806, the position clauses).
// Clause list: (1) Point puts the merged vertex at the given point; (2) First / Last use the first / last vertex of the LIST (not the lowest id);
// (3) Center is the mean; (4) neighbouring merged corners turn a quad into a triangle; (5) a single listed vertex moves to the point; (6) an
// empty list or a vertex out of range is refused.
// Oracle: 2 x 2 cell sheet (vertex id = 3 j + i): merging 0 and 1 (neighbours) collapses the edge 0-1: V 8, E 12 - 1 = 11, F 4, the cell of
// 0, 1, 4, 3 becomes a triangle; merging the row 0, 1, 2 leaves cells 0 and 1 as triangles (corners P 4 3 and P 5 4) and cells 2, 3 as quads.
D8_EXTRA_TEST(Sq13MeshMergeAtPointFirstLastUsesTheListOrder) {
  const Mesh sheet = FlatSheet(2, 1.0);
  const Point3d P(7, 8, 9);
  const Mesh at = MergeVerticesAt(sheet, {0, 1}, MergeTarget::Point, P);
  Counts c = CountsOf(at);
  d8test::Check(c.v == 8 && c.e == 11 && c.f == 4 && c.Euler() == 1, "merge 0 and 1 at a point: V 8, E 11, F 4");
  d8test::Check(CountAt(at, 7, 8, 9, 1e-6) == 1 && CountAt(at, 0, 0, 0, 1e-6) == 0 && CountAt(at, 1, 0, 0, 1e-6) == 0, "the merged vertex is at the point, the old positions are gone");
  d8test::Check(QuadsIn(at) == 3, "one of the four cells became a triangle");
  const Mesh row = MergeVerticesAt(sheet, {0, 1, 2}, MergeTarget::Point, P);
  c = CountsOf(row);
  d8test::Check(c.v == 7 && c.f == 4 && QuadsIn(row) == 2 && CountAt(row, 7, 8, 9, 1e-6) == 1, "merge the row 0, 1, 2: V 7, two triangles and two quads");
  // First and Last follow the order of the list, not the vertex ids.
  const Mesh first = MergeVerticesAt(sheet, {1, 0}, MergeTarget::First);
  d8test::Check(CountAt(first, 1, 0, 0, 1e-6) == 1 && CountAt(first, 0, 0, 0, 1e-6) == 0, "list {1, 0}, First: at the position of vertex 1");
  const Mesh last = MergeVerticesAt(sheet, {1, 0}, MergeTarget::Last);
  d8test::Check(CountAt(last, 0, 0, 0, 1e-6) == 1 && CountAt(last, 1, 0, 0, 1e-6) == 0, "list {1, 0}, Last: at the position of vertex 0");
  const Mesh last3 = MergeVerticesAt(sheet, {2, 0, 1}, MergeTarget::Last);
  d8test::Check(CountAt(last3, 1, 0, 0, 1e-6) == 1 && CountAt(last3, 0, 0, 0, 1e-6) == 0 && CountAt(last3, 2, 0, 0, 1e-6) == 0, "list {2, 0, 1}, Last: at vertex 1");
  const Mesh first3 = MergeVerticesAt(sheet, {2, 0, 1}, MergeTarget::First);
  d8test::Check(CountAt(first3, 2, 0, 0, 1e-6) == 1 && CountAt(first3, 1, 0, 0, 1e-6) == 0, "list {2, 0, 1}, First: at vertex 2");
  const Mesh centre = MergeVerticesAt(sheet, {0, 1}, MergeTarget::Center);
  d8test::Check(CountAt(centre, 0.5, 0, 0, 1e-6) == 1 && CountAt(centre, 0, 0, 0, 1e-6) == 0, "Center: the mean (0.5, 0, 0)");
  // Opposite corners of a cell (0 and 4) merged: that cell would touch the merged vertex twice apart from itself, it is removed; the other three stay quads.
  const Mesh diag = MergeVerticesAt(sheet, {0, 4}, MergeTarget::Point, P);
  d8test::Check(diag.raw().m_V.Count() == 8 && diag.raw().m_F.Count() == 3 && QuadsIn(diag) == 3 && CountAt(diag, 7, 8, 9, 1e-6) == 1, "merging opposite corners 0 and 4 of a cell removes that cell (V 8, three quads)");
  const Mesh lone = MergeVerticesAt(sheet, {4}, MergeTarget::Point, P);
  d8test::Check(lone.raw().m_V.Count() == 9 && lone.raw().m_F.Count() == 4 && CountAt(lone, 7, 8, 9, 1e-6) == 1 && CountAt(lone, 1, 1, 0, 1e-6) == 0, "one listed vertex moves to the point");
  d8test::Check(Throws([&] { MergeVerticesAt(sheet, {}, MergeTarget::Point, P); }) && Throws([&] { MergeVerticesAt(sheet, {9}, MergeTarget::First); }) && Throws([&] { MergeVerticesAt(sheet, {-1}, MergeTarget::Last); }),
                "an empty list or a vertex out of range is refused");
}

// Shrink/Fatten vertex normals on an irregular mesh (D8-BLENDER-SPLIT-5814).
// Clause list: (1) the vertex normal is the unit sum of the area-weighted face normals; (2) a quad counts as one face; (3) every vertex moves
// by distance * weight along it; (4) with even thickness the step is multiplied by 1 / c, c the mean dot product of the vertex normal with the
// unit normals of its faces.
// Oracle: the corner tetrahedron A(0,0,0) B(4,0,0) C(0,3,0) D(0,0,2). Outward area vectors (half the cross products): ABC (0,0,-6), ABD
// (0,-4,0), ACD (-3,0,0), BCD (3,4,6). Vertex sums: A (-3,-4,-6), B (3,0,0), C (0,4,0), D (0,0,6), so the unit normals are -(3,4,6) / sqrt 61 at A
// and +x, +y, +z at B, C, D. Even thickness: the unit face normals are (0,0,-1), (0,-1,0), (-1,0,0) at A (dots 6, 4, 3 over sqrt 61, mean
// 13 / (3 sqrt 61)), and at B only BCD has a nonzero dot 3 / sqrt 61 (mean 1 / sqrt 61), at C 4 / sqrt 61 (mean 4 / (3 sqrt 61)), at D 6 / sqrt 61
// (mean 2 / sqrt 61). The skew quad A(0,0,0) B(2,0,0) C(2,1,1) D(0,1,0) has the area vector (AC x BD) / 2, direction (-1,-2,4) / sqrt 21, for all
// four corners when it counts as one face (as two triangles B would get the direction (0,-1,1)).
D8_EXTRA_TEST(Sq13MeshShrinkFattenIrregularMeshUsesTheAreaWeightedNormals) {
  Mesh tet;
  const double p[4][3] = {{0, 0, 0}, {4, 0, 0}, {0, 3, 0}, {0, 0, 2}};
  for (const auto& q : p) tet.raw().m_V.Append(ON_3fPoint(float(q[0]), float(q[1]), float(q[2])));
  AddTri(tet, 0, 2, 1);
  AddTri(tet, 0, 1, 3);
  AddTri(tet, 0, 3, 2);
  AddTri(tet, 1, 2, 3);
  d8test::Check(Near(SignedVolume(tet), 4.0, 1e-5), "fixture: outward tetrahedron of volume 4");
  const double d = 0.5, s61 = std::sqrt(61.0);
  const Mesh f = ShrinkFattenMesh(tet, d);
  d8test::Check(Vtx(f, 0).DistanceTo(Point3d(-d * 3.0 / s61, -d * 4.0 / s61, -d * 6.0 / s61)) < 1e-5, "A moves along -(3, 4, 6) / sqrt 61");
  d8test::Check(Vtx(f, 1).DistanceTo(Point3d(4 + d, 0, 0)) < 1e-5, "B moves along +x");
  d8test::Check(Vtx(f, 2).DistanceTo(Point3d(0, 3 + d, 0)) < 1e-5, "C moves along +y");
  d8test::Check(Vtx(f, 3).DistanceTo(Point3d(0, 0, 2 + d)) < 1e-5, "D moves along +z");
  const Mesh shrink = ShrinkFattenMesh(tet, -d);
  d8test::Check(Vtx(shrink, 1).DistanceTo(Point3d(4 - d, 0, 0)) < 1e-5 && Vtx(shrink, 0).DistanceTo(Point3d(d * 3.0 / s61, d * 4.0 / s61, d * 6.0 / s61)) < 1e-5, "a negative distance moves the other way");
  // Even thickness: A steps d * (3 sqrt 61 / 13) along its normal = d * (-9, -12, -18) / 13; B by d sqrt 61 in x; C by d 3 sqrt 61 / 4 in y; D by d sqrt 61 / 2 in z.
  const Mesh ev = ShrinkFattenMesh(tet, d, {}, true);
  d8test::Check(Vtx(ev, 0).DistanceTo(Point3d(-9.0 * d / 13.0, -12.0 * d / 13.0, -18.0 * d / 13.0)) < 1e-5, "even: A moves d (-9, -12, -18) / 13");
  d8test::Check(Vtx(ev, 1).DistanceTo(Point3d(4 + d * s61, 0, 0)) < 1e-4 && Vtx(ev, 2).DistanceTo(Point3d(0, 3 + d * 3.0 * s61 / 4.0, 0)) < 1e-4 && Vtx(ev, 3).DistanceTo(Point3d(0, 0, 2 + d * s61 / 2.0)) < 1e-4,
                "even: B, C, D move by d sqrt 61, d 3 sqrt 61 / 4 and d sqrt 61 / 2 along their axes");
  // Weights: 1, 0, -1, 2 scale each step.
  const Mesh w = ShrinkFattenMesh(tet, d, {1.0, 0.0, -1.0, 2.0});
  d8test::Check(Vtx(w, 0).DistanceTo(Vtx(f, 0)) < 1e-6 && Vtx(w, 1).DistanceTo(Point3d(4, 0, 0)) < 1e-6 && Vtx(w, 2).DistanceTo(Point3d(0, 3 - d, 0)) < 1e-5 && Vtx(w, 3).DistanceTo(Point3d(0, 0, 2 + 2 * d)) < 1e-5,
                "weights 1, 0, -1, 2: A as before, B stays, C goes the other way, D twice as far");
  // Weights and even thickness together: each step is d * weight / c.
  const Mesh we = ShrinkFattenMesh(tet, d, {1.0, 0.0, -1.0, 2.0}, true);
  d8test::Check(Vtx(we, 0).DistanceTo(Point3d(-9.0 * d / 13.0, -12.0 * d / 13.0, -18.0 * d / 13.0)) < 1e-5 && Vtx(we, 1).DistanceTo(Point3d(4, 0, 0)) < 1e-6 &&
                    Vtx(we, 2).DistanceTo(Point3d(0, 3 - d * 3.0 * s61 / 4.0, 0)) < 1e-4 && Vtx(we, 3).DistanceTo(Point3d(0, 0, 2 + d * s61)) < 1e-4,
                "weights 1, 0, -1, 2 with even thickness: A as before, B stays, C goes back by d 3 sqrt 61 / 4, D forward by d sqrt 61");
  // A zero-area face in front of the others (three collinear extra vertices) adds nothing to any vertex and does not stop the even-thickness pass over the rest.
  Mesh withflat;
  for (int i = 0; i < 3; ++i) withflat.raw().m_V.Append(ON_3fPoint(10.0f + i, 0, 0));
  for (int i = 0; i < 4; ++i) withflat.raw().m_V.Append(tet.raw().m_V[i]);
  AddTri(withflat, 0, 1, 2);
  AddTri(withflat, 3, 5, 4);
  AddTri(withflat, 3, 4, 6);
  AddTri(withflat, 3, 6, 5);
  AddTri(withflat, 4, 5, 6);
  const Mesh wf = ShrinkFattenMesh(withflat, d, {}, true);
  d8test::Check(Vtx(wf, 3).DistanceTo(Point3d(-9.0 * d / 13.0, -12.0 * d / 13.0, -18.0 * d / 13.0)) < 1e-5 && Vtx(wf, 4).DistanceTo(Point3d(4 + d * s61, 0, 0)) < 1e-4 &&
                    Vtx(wf, 0).DistanceTo(Point3d(10, 0, 0)) < 1e-9 && Vtx(wf, 2).DistanceTo(Point3d(12, 0, 0)) < 1e-9,
                "a zero-area face first: its vertices do not move and the tetrahedron moves as before (even thickness)");
  // Cached normals of the result are dropped.
  Mesh cached = tet;
  cached.raw().ComputeFaceNormals();
  cached.raw().ComputeVertexNormals();
  d8test::Check(cached.raw().m_FN.Count() == 4 && cached.raw().m_N.Count() == 4, "fixture: cached face and vertex normals exist");
  const Mesh nc = ShrinkFattenMesh(cached, d);
  d8test::Check(nc.raw().m_FN.Count() == 0 && nc.raw().m_N.Count() == 0, "the result carries no cached normals");
  // Faces and vertex count unchanged.
  d8test::Check(f.raw().m_V.Count() == 4 && f.raw().m_F.Count() == 4 && Ring(f, 3) == Ring(tet, 3), "faces and vertex order are kept");

  Mesh q;
  const double qp[4][3] = {{0, 0, 0}, {2, 0, 0}, {2, 1, 1}, {0, 1, 0}};
  for (const auto& v : qp) q.raw().m_V.Append(ON_3fPoint(float(v[0]), float(v[1]), float(v[2])));
  AddQuad(q, 0, 1, 2, 3);
  const Mesh qf = ShrinkFattenMesh(q, 0.7);
  const Vector3d dir = Vector3d(-1, -2, 4) / std::sqrt(21.0);
  bool all_same = true;
  for (int i = 0; i < 4; ++i) all_same = all_same && Vtx(qf, i).DistanceTo(Vtx(q, i) + 0.7 * dir) < 1e-5;
  d8test::Check(all_same, "a quad counts as one face: all four corners move 0.7 along (-1, -2, 4) / sqrt 21");
  d8test::Check(Throws([&] { ShrinkFattenMesh(tet, std::nan("")); }) && Throws([&] { ShrinkFattenMesh(tet, 1.0, {1.0, 1.0}); }), "a non-finite distance or a wrong weight count is refused");
}
