// SQ13 mesh squad, file more: Select Axis, Select Interior Faces, Select Boundary of Selected and Add UV Sphere against closed forms.
#include <algorithm>
#include <cmath>
#include <set>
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

MeshEdgeKey E(int a, int b) { return {std::min(a, b), std::max(a, b)}; }
using Edges = std::vector<MeshEdgeKey>;

bool Is(const std::vector<int>& got, std::vector<int> want) {
  std::sort(want.begin(), want.end());
  return got == want;
}

}  // namespace

// Select Axis (D8-BLENDER-MESH-0119).
// Clause list: (1) Positive: vertices whose coordinate on the axis is greater than the active vertex's by MORE than the threshold; (2) Negative: smaller by
// more than the threshold; (3) Aligned: within the threshold (inclusive), the active vertex included, nothing else includes it; (4) each of the three axes;
// (5) an axis outside 0..2 or an active vertex out of range is refused.
// Oracle: a 3 x 3 x 3 lattice of vertices at spacing 0.5 (id = x + 3 y + 9 z, coordinates 0, 0.5, 1 are exact floats); the active vertex 13 is the centre (0.5, 0.5, 0.5):
// 9 vertices lie at each coordinate value. With threshold 0.5 the neighbours at exactly +-0.5 are inside the threshold (Aligned) and not strictly beyond it.
D8_EXTRA_TEST(Sq13MeshSelectAxisPicksTheSidesOfTheActiveVertex) {
  Mesh m;
  for (int z = 0; z < 3; ++z)
    for (int y = 0; y < 3; ++y)
      for (int x = 0; x < 3; ++x) m.raw().m_V.Append(ON_3fPoint(0.5f * x, 0.5f * y, 0.5f * z));
  const auto layer = [](int axis, int value) {
    std::vector<int> r;
    for (int id = 0; id < 27; ++id) {
      const int c[3] = {id % 3, (id / 3) % 3, id / 9};
      if (c[axis] == value) r.push_back(id);
    }
    return r;
  };
  for (int axis = 0; axis < 3; ++axis) {
    d8test::Check(Is(VerticesByAxis(m, 13, axis, AxisSide::Positive), layer(axis, 2)), W("axis %.0f Positive: the 9 vertices at coordinate 1", axis));
    d8test::Check(Is(VerticesByAxis(m, 13, axis, AxisSide::Negative), layer(axis, 0)), W("axis %.0f Negative: the 9 vertices at coordinate 0", axis));
    d8test::Check(Is(VerticesByAxis(m, 13, axis, AxisSide::Aligned), layer(axis, 1)), W("axis %.0f Aligned: the 9 vertices at coordinate 0.5, the active one included", axis));
  }
  // Positive / Negative never list the active vertex; Aligned always does.
  const std::vector<int> pos = VerticesByAxis(m, 13, 0, AxisSide::Positive), al = VerticesByAxis(m, 13, 0, AxisSide::Aligned);
  d8test::Check(std::find(pos.begin(), pos.end(), 13) == pos.end() && std::find(al.begin(), al.end(), 13) != al.end(), "the active vertex is listed only for Aligned");
  // Threshold 0.5: the layers at exactly +-0.5 are not strictly beyond it; Aligned takes them in (inclusive).
  d8test::Check(VerticesByAxis(m, 13, 0, AxisSide::Positive, 0.5).empty() && VerticesByAxis(m, 13, 0, AxisSide::Negative, 0.5).empty(), "threshold 0.5: nothing is strictly more than 0.5 away");
  d8test::Check(VerticesByAxis(m, 13, 0, AxisSide::Aligned, 0.5).size() == 27, "threshold 0.5: Aligned reaches the layers at exactly 0.5 (inclusive): all 27");
  d8test::Check(VerticesByAxis(m, 13, 1, AxisSide::Positive, 0.25).size() == 9 && VerticesByAxis(m, 13, 1, AxisSide::Aligned, 0.25).size() == 9, "threshold 0.25: positive layer 9, aligned layer 9");
  // An active vertex whose three coordinates differ: id 11 = (2, 0, 1) in lattice steps, i.e. (1, 0, 0.5). Each axis uses its own coordinate.
  const auto layers_from = [&](int axis, int lo, int hi) {
    std::vector<int> r;
    for (int id = 0; id < 27; ++id) {
      const int c[3] = {id % 3, (id / 3) % 3, id / 9};
      if (c[axis] >= lo && c[axis] <= hi) r.push_back(id);
    }
    return r;
  };
  d8test::Check(VerticesByAxis(m, 11, 0, AxisSide::Positive).empty() && Is(VerticesByAxis(m, 11, 0, AxisSide::Negative), layers_from(0, 0, 1)) && Is(VerticesByAxis(m, 11, 0, AxisSide::Aligned), layers_from(0, 2, 2)),
                "active (1, 0, 0.5), x: nothing above, 18 below, 9 aligned");
  d8test::Check(Is(VerticesByAxis(m, 11, 1, AxisSide::Positive), layers_from(1, 1, 2)) && VerticesByAxis(m, 11, 1, AxisSide::Negative).empty() && Is(VerticesByAxis(m, 11, 1, AxisSide::Aligned), layers_from(1, 0, 0)),
                "active (1, 0, 0.5), y: 18 above, nothing below, 9 aligned");
  d8test::Check(Is(VerticesByAxis(m, 11, 2, AxisSide::Positive), layers_from(2, 2, 2)) && Is(VerticesByAxis(m, 11, 2, AxisSide::Negative), layers_from(2, 0, 0)) && Is(VerticesByAxis(m, 11, 2, AxisSide::Aligned), layers_from(2, 1, 1)),
                "active (1, 0, 0.5), z: 9 above, 9 below, 9 aligned");
  // From a corner vertex (0, 0, 0) = id 0: everything else is positive on each axis except its own layer.
  d8test::Check(VerticesByAxis(m, 0, 2, AxisSide::Positive).size() == 18 && VerticesByAxis(m, 0, 2, AxisSide::Negative).empty() && VerticesByAxis(m, 0, 2, AxisSide::Aligned).size() == 9, "from the corner: 18 above, none below, 9 aligned");
  d8test::Check(Throws([&] { VerticesByAxis(m, 13, 3, AxisSide::Positive); }) && Throws([&] { VerticesByAxis(m, 13, -1, AxisSide::Aligned); }), "an axis outside 0..2 is refused");
  d8test::Check(Throws([&] { VerticesByAxis(m, 27, 0, AxisSide::Aligned); }) && Throws([&] { VerticesByAxis(m, -1, 0, AxisSide::Aligned); }), "an active vertex out of range is refused");
}

// Select Interior Faces (D8-BLENDER-MESH-0126).
// Clause list: (1) a face is interior when every one of its edges is shared by three or more faces; (2) a face with one edge on two faces only is not;
// (3) a mesh without such a face selects nothing; (4) the result is sorted.
// Oracle: two unit cubes side by side sharing the wall x = 1 as two coincident faces (one per cube, opposite windings): every edge of a wall face lies on the
// wall face of the other cube and on one side face of its own cube: 3 faces, hence both wall faces are interior. A single cube has none.
D8_EXTRA_TEST(Sq13MeshSelectInteriorFacesFindsTheInnerWalls) {
  Mesh joined;
  // Shared wall vertices: cube 0 spans x = 0 .. 1, cube 1 spans x = 1 .. 2 and reuses the x = 1 vertices; vertex id = x + 3 y + 6 z.
  for (int z = 0; z < 2; ++z)
    for (int y = 0; y < 2; ++y)
      for (int x = 0; x < 3; ++x) joined.raw().m_V.Append(ON_3fPoint(float(x), float(y), float(z)));
  const auto id = [](int x, int y, int z) { return x + 3 * y + 6 * z; };
  // each cube: six outward quads; cube c spans x = c .. c + 1.
  for (int c = 0; c < 2; ++c) {
    AddQuad(joined, id(c, 0, 0), id(c, 1, 0), id(c + 1, 1, 0), id(c + 1, 0, 0));      // z = 0, outward -z
    AddQuad(joined, id(c, 0, 0), id(c + 1, 0, 0), id(c + 1, 0, 1), id(c, 0, 1));      // y = 0
    AddQuad(joined, id(c, 1, 0), id(c, 1, 1), id(c + 1, 1, 1), id(c + 1, 1, 0));      // y = 1
    AddQuad(joined, id(c, 0, 0), id(c, 0, 1), id(c, 1, 1), id(c, 1, 0));              // x = c (outward -x)
    AddQuad(joined, id(c + 1, 0, 0), id(c + 1, 1, 0), id(c + 1, 1, 1), id(c + 1, 0, 1));  // x = c + 1 (outward +x)
    AddQuad(joined, id(c, 0, 1), id(c + 1, 0, 1), id(c + 1, 1, 1), id(c, 1, 1));      // z = 1
  }
  d8test::Check(joined.raw().m_F.Count() == 12 && Near(SignedVolume(joined), 2.0, 1e-6), "fixture: two outward unit cubes, 12 faces, volume 2");
  // Faces 3 + 6 * c and 4 + 6 * c are x = c and x = c + 1: the wall x = 1 is face 4 (cube 0, +x) and face 9 (cube 1, -x).
  const std::vector<int> inner = InteriorMeshFaces(joined);
  d8test::Check(Is(inner, {4, 9}), "the two coincident wall faces 4 and 9 are interior");
  // A single wall in a box: the same vertices, the two coincident wall faces replaced by ONE wall quad. Each of its edges lies on the wall and on the two
  // side faces that meet there: exactly 3 faces (the threshold is 3, not 4). The side half-faces have only one such edge each.
  Mesh tee;
  for (int v = 0; v < joined.raw().m_V.Count(); ++v) tee.raw().m_V.Append(joined.raw().m_V[v]);
  for (int f = 0; f < joined.raw().m_F.Count(); ++f) {
    if (f == 4 || f == 9) continue;
    const std::vector<int> r = Ring(joined, f);
    AddQuad(tee, r[0], r[1], r[2], r[3]);
  }
  AddQuad(tee, id(1, 0, 0), id(1, 1, 0), id(1, 1, 1), id(1, 0, 1));
  d8test::Check(tee.raw().m_F.Count() == 11 && Is(InteriorMeshFaces(tee), {10}), "one wall in a box: only the wall (edges of exactly 3 faces) is interior");
  // The same with the side face y = 0 of the first cube left out: the wall's last edge (1,0,1)-(1,0,0) is then on 2 faces only, so the wall is no longer interior.
  Mesh tee_open;
  for (int v = 0; v < joined.raw().m_V.Count(); ++v) tee_open.raw().m_V.Append(joined.raw().m_V[v]);
  for (int f = 0; f < joined.raw().m_F.Count(); ++f) {
    if (f == 1 || f == 4 || f == 9) continue;
    const std::vector<int> r = Ring(joined, f);
    AddQuad(tee_open, r[0], r[1], r[2], r[3]);
  }
  AddQuad(tee_open, id(1, 0, 0), id(1, 1, 0), id(1, 1, 1), id(1, 0, 1));
  d8test::Check(tee_open.raw().m_F.Count() == 10 && InteriorMeshFaces(tee_open).empty(), "one edge of the wall on only two faces: the wall is not interior (every edge counts, the last one too)");
  const Mesh one = QuadBox(0, 0, 0, 1, 1, 1);
  d8test::Check(InteriorMeshFaces(one).empty(), "a single cube has no interior face");
  d8test::Check(InteriorMeshFaces(FlatSheet(3, 1.0)).empty(), "an open sheet has no interior face");
  // Three pages on one spine edge: the spine is shared by three faces, but the other edges are not: no page is interior.
  Mesh book;
  for (int i = 0; i < 5; ++i) book.raw().m_V.Append(ON_3fPoint(float(i), float(i * i), 0.0f));
  AddTri(book, 0, 1, 2);
  AddTri(book, 0, 1, 3);
  AddTri(book, 0, 1, 4);
  d8test::Check(InteriorMeshFaces(book).empty(), "a face with only one edge of three faces is not interior");
}

// Select Boundary of Selected (D8-BLENDER-MESH-0108).
// Clause list: (1) edges between a selected and an unselected face are listed; (2) mesh boundary edges of selected faces are listed; (3) edges between
// two selected faces are not; (4) an edge with three faces of which some are selected is listed while any is unselected, and not when all are selected;
// (5) no selection gives nothing; (6) a face out of range is refused; (7) sorted.
// Oracle: the 4 x 4 cell sheet (vertex id 5 j + i, cell id 4 j + i). A block of w x h selected cells has the perimeter 2 (w + h) of edges when it lies inside the sheet.
D8_EXTRA_TEST(Sq13MeshSelectBoundaryOfSelectedListsTheRegionOutline) {
  const Mesh sheet = FlatSheet(4, 1.0);
  const auto V = [](int i, int j) { return 5 * j + i; };
  // The 2 x 2 block of cells (1,1), (2,1), (1,2), (2,2) = ids 5, 6, 9, 10: outline of vertices [1..3] x [1..3]: 8 edges.
  Edges ring;
  for (int i = 1; i < 3; ++i) {
    ring.push_back(E(V(i, 1), V(i + 1, 1)));
    ring.push_back(E(V(i, 3), V(i + 1, 3)));
  }
  for (int j = 1; j < 3; ++j) {
    ring.push_back(E(V(1, j), V(1, j + 1)));
    ring.push_back(E(V(3, j), V(3, j + 1)));
  }
  std::sort(ring.begin(), ring.end());
  d8test::Check(ring.size() == 8 && RegionBoundaryEdges(sheet, {5, 6, 9, 10}) == ring, "2 x 2 block: its 8 outline edges, no inner edge");
  d8test::Check(RegionBoundaryEdges(sheet, {10, 9, 6, 5, 5}) == ring, "order and repeats of the selection do not matter");
  // One corner cell (0,0): its four edges, two on the mesh boundary and two shared with unselected cells.
  d8test::Check(RegionBoundaryEdges(sheet, {0}) == (Edges{E(0, 1), E(0, 5), E(1, 6), E(5, 6)}), "corner cell: its 4 edges");
  // A domino (cells 5 and 6): perimeter 6.
  d8test::Check(RegionBoundaryEdges(sheet, {5, 6}).size() == 6, "two adjacent cells: 6 outline edges");
  // Everything selected: the mesh boundary, 16 edges. Nothing selected: nothing.
  std::vector<int> all(16);
  for (int i = 0; i < 16; ++i) all[static_cast<size_t>(i)] = i;
  Edges rim;
  for (int i = 0; i < 4; ++i) {
    rim.push_back(E(V(i, 0), V(i + 1, 0)));
    rim.push_back(E(V(i, 4), V(i + 1, 4)));
    rim.push_back(E(V(0, i), V(0, i + 1)));
    rim.push_back(E(V(4, i), V(4, i + 1)));
  }
  std::sort(rim.begin(), rim.end());
  d8test::Check(rim.size() == 16 && RegionBoundaryEdges(sheet, all) == rim, "all cells: the 16 edges of the mesh boundary");
  d8test::Check(RegionBoundaryEdges(sheet, {}).empty(), "no selection, no boundary");
  // Closed cube: one face selected has 4 boundary edges, all faces selected none.
  const Mesh cube = QuadBox(0, 0, 0, 1, 1, 1);
  d8test::Check(RegionBoundaryEdges(cube, {0}).size() == 4 && RegionBoundaryEdges(cube, {0, 1, 2, 3, 4, 5}).empty(), "cube: one face has 4 boundary edges, all faces none");
  d8test::Check(RegionBoundaryEdges(cube, {0, 1}).size() == 6, "cube: two adjacent faces have 6 boundary edges");
  // Three pages on a spine edge (0, 1): a page alone borders the spine (selected 1 of 3) and its two outer edges; all three selected: only the outer edges.
  Mesh book;
  for (int i = 0; i < 5; ++i) book.raw().m_V.Append(ON_3fPoint(float(i), float(i * i), 0.0f));
  AddTri(book, 0, 1, 2);
  AddTri(book, 0, 1, 3);
  AddTri(book, 0, 1, 4);
  d8test::Check(RegionBoundaryEdges(book, {0}) == (Edges{E(0, 1), E(0, 2), E(1, 2)}), "one page: the spine (also on unselected pages) and its two outer edges");
  d8test::Check(RegionBoundaryEdges(book, {0, 1, 2}).size() == 6 && !std::binary_search(RegionBoundaryEdges(book, {0, 1, 2}).begin(), RegionBoundaryEdges(book, {0, 1, 2}).end(), E(0, 1)),
                "all three pages: six outer edges, the spine is interior");
  d8test::Check(RegionBoundaryEdges(book, {0, 1}).size() == 5, "two pages: the spine (the third page is unselected) and 4 outer edges");
  d8test::Check(Throws([&] { RegionBoundaryEdges(sheet, {16}); }) && Throws([&] { RegionBoundaryEdges(sheet, {-1}); }), "a face out of range is refused");
}

// Add UV Sphere (D8-BLENDER-MESH-0106).
// Clause list: (1) V = segments (rings - 1) + 2, F = segments rings, E = segments (2 rings - 1), Euler 2; (2) vertex 0 is the north pole (0, 0, R), the last
// vertex the south pole, ring k vertex i at polar angle pi k / rings and azimuth 2 pi i / segments; (3) polar bands are triangles, the others quads; (4)
// closed, outward, volume and area of the closed forms; (5) bounding box from the ring samples; (6) invalid arguments are refused.
// Oracle: the solid is a stack of frusta of regular n-gons (planar trapezoid sides), volume sum (n / 2) sin(2 pi / n) h_k / 3 (r_k^2 + r_k r_(k+1) + r_(k+1)^2) with
// r_k = R sin(pi k / rings), z_k = R cos(pi k / rings), h_k = z_k - z_(k+1); band area n (r_k + r_(k+1)) sin(pi / n) sqrt(h_k^2 + ((r_k - r_(k+1)) cos(pi / n))^2).
D8_EXTRA_TEST(Sq13MeshAddUvSphereHasTheClosedFormBands) {
  const int n = 8, rings = 5;
  const double R = 2.0;
  const Mesh s = MakeUvSphereMesh(n, rings, R);
  const Counts c = CountsOf(s);
  d8test::Check(c.v == n * (rings - 1) + 2 && c.f == n * rings && c.e == n * (2 * rings - 1) && c.Euler() == 2, "V 34, F 40, E 72, Euler 2");
  d8test::Check(ClosedAndConsistent(s), "closed and consistently wound");
  const double kn = 0.5 * n * std::sin(2.0 * kPi / n);
  double vol = 0.0, area = 0.0;
  for (int k = 0; k < rings; ++k) {
    const double r0 = R * std::sin(kPi * k / rings), r1 = R * std::sin(kPi * (k + 1) / rings);
    const double h = R * std::cos(kPi * k / rings) - R * std::cos(kPi * (k + 1) / rings);
    vol += kn * std::abs(h) / 3.0 * (r0 * r0 + r0 * r1 + r1 * r1);
    area += n * (r0 + r1) * std::sin(kPi / n) * std::sqrt(h * h + (r0 - r1) * (r0 - r1) * std::cos(kPi / n) * std::cos(kPi / n));
  }
  d8test::Check(Near(SignedVolume(s), vol, 1e-4), W("volume %.5f (closed form %.5f)", SignedVolume(s), vol));
  d8test::Check(Near(TotalArea(s), area, 1e-4), W("area %.5f (closed form %.5f)", TotalArea(s), area));
  d8test::Check(Vtx(s, 0).DistanceTo(Point3d(0, 0, R)) < 1e-6 && Vtx(s, c.v - 1).DistanceTo(Point3d(0, 0, -R)) < 1e-6, "vertex 0 is the north pole, the last vertex the south pole");
  bool pos_ok = true;
  for (int k = 1; k < rings; ++k)
    for (int i = 0; i < n; ++i) {
      const double th = kPi * k / rings, ph = 2.0 * kPi * i / n;
      pos_ok = pos_ok && Vtx(s, 1 + (k - 1) * n + i).DistanceTo(Point3d(R * std::sin(th) * std::cos(ph), R * std::sin(th) * std::sin(ph), R * std::cos(th))) < 1e-5;
    }
  d8test::Check(pos_ok, "ring k vertex i at polar angle pi k / 5 and azimuth 2 pi i / 8");
  int tris = 0, quads = 0;
  for (int f = 0; f < s.raw().m_F.Count(); ++f) (s.raw().m_F[f].IsQuad() ? quads : tris)++;
  d8test::Check(tris == 2 * n && quads == n * (rings - 2), "2 n triangles at the poles, n (rings - 2) quads");
  // Bounding box: the widest ring is at polar angle 72 degrees (k = 2), z reaches +-R at the poles.
  double lo[3] = {1e9, 1e9, 1e9}, hi[3] = {-1e9, -1e9, -1e9};
  for (int v = 0; v < c.v; ++v) {
    const double p[3] = {s.raw().m_V[v].x, s.raw().m_V[v].y, s.raw().m_V[v].z};
    for (int a = 0; a < 3; ++a) {
      lo[a] = std::min(lo[a], p[a]);
      hi[a] = std::max(hi[a], p[a]);
    }
  }
  const double wide = R * std::sin(kPi * 2 / rings);
  d8test::Check(Near(hi[0], wide, 1e-5) && Near(lo[0], -wide, 1e-5) && Near(hi[1], wide, 1e-5) && Near(lo[1], -wide, 1e-5) && Near(hi[2], R, 1e-6) && Near(lo[2], -R, 1e-6), "bounding box +-R sin(72 degrees) in x and y, +-R in z");
  // Defaults: 32 segments, 16 rings, radius 1.
  const Mesh d = MakeUvSphereMesh();
  d8test::Check(d.raw().m_V.Count() == 32 * 15 + 2 && d.raw().m_F.Count() == 32 * 16 && ClosedAndConsistent(d), "defaults: 482 vertices, 512 faces, closed");
  d8test::Check(Vtx(d, 0).DistanceTo(Point3d(0, 0, 1)) < 1e-6, "defaults: radius 1");
  // Two rings: a double cone (octahedron-like) with one ring at the equator: n = 4 gives the octahedron of volume 4/3 R^3.
  const Mesh oct = MakeUvSphereMesh(4, 2, 1.0);
  d8test::Check(oct.raw().m_V.Count() == 6 && oct.raw().m_F.Count() == 8 && Near(SignedVolume(oct), 4.0 / 3.0, 1e-5) && Near(TotalArea(oct), 4.0 * std::sqrt(3.0), 1e-5), "4 segments, 2 rings: the octahedron of volume 4/3 and area 4 sqrt 3");
  // The smallest allowed sphere: 3 segments, 2 rings = two triangular pyramids of height 1 on the triangle of circumradius 1 (area 3/2 sin 120 degrees): V 5, F 6, volume 2 * (1/3) * 1.29904 = 0.86603.
  const Mesh bipyramid = MakeUvSphereMesh(3, 2, 1.0);
  d8test::Check(bipyramid.raw().m_V.Count() == 5 && bipyramid.raw().m_F.Count() == 6 && ClosedAndConsistent(bipyramid) && Near(SignedVolume(bipyramid), 2.0 / 3.0 * 1.5 * std::sin(2.0 * kPi / 3.0), 1e-5), "3 segments, 2 rings: the bipyramid, V 5, F 6, volume 0.86603");
  d8test::Check(Throws([] { MakeUvSphereMesh(2, 4, 1.0); }) && Throws([] { MakeUvSphereMesh(8, 1, 1.0); }) && Throws([] { MakeUvSphereMesh(8, 4, 0.0); }) && Throws([] { MakeUvSphereMesh(8, 4, -1.0); }) && Throws([] { MakeUvSphereMesh(8, 4, std::nan("")); }),
                "fewer than 3 segments, fewer than 2 rings or a bad radius is refused");
}

// Edge Ring Select (D8-BLENDER-MESH-0036).
// Clause list: (1) the ring of an edge is the edges reached by stepping across quads to the opposite edge, in both directions from an interior edge and in the one
// direction from a boundary edge; (2) the start edge is included; (3) a ring that comes back to its start is closed; (4) the walk stops at a triangle, at a boundary
// edge and at an edge of three faces (that edge is listed but not crossed); (5) the key order of the edge does not matter; (6) an edge not in the mesh is refused.
// Oracle: on the 4 x 4 cell sheet (vertex id 5 j + i) the ring of the horizontal edge (1, j)-(2, j) is the column of 5 horizontal edges at i = 1 and the ring of the vertical edge
// (i, 1)-(i, 2) the row of 5 vertical edges at j = 1; an open 8-sided tube has the closed ring of 8 vertical edges and the open ring of 2 edges for a rim edge; the three edges parallel
// to an axis of a cube form a closed ring of 4.
D8_EXTRA_TEST(Sq13MeshEdgeRingSelectCrossesOppositeEdgesOfQuads) {
  const Mesh sheet = FlatSheet(4, 1.0);
  const auto V = [](int i, int j) { return 5 * j + i; };
  Edges column, row;
  for (int j = 0; j <= 4; ++j) column.push_back(E(V(1, j), V(2, j)));
  for (int i = 0; i <= 4; ++i) row.push_back(E(V(i, 1), V(i, 2)));
  std::sort(column.begin(), column.end());
  std::sort(row.begin(), row.end());
  const MeshEdgeRing bottom = EdgeRingThrough(sheet, V(1, 0), V(2, 0));
  d8test::Check(bottom.edges == column && !bottom.closed, "boundary edge (1,0)-(2,0): the 5 horizontal edges of the column i = 1, open");
  const MeshEdgeRing middle = EdgeRingThrough(sheet, V(1, 2), V(2, 2));
  d8test::Check(middle.edges == column && !middle.closed, "interior edge (1,2)-(2,2): the same column, both directions");
  d8test::Check(EdgeRingThrough(sheet, V(2, 2), V(1, 2)).edges == column, "the key order does not matter");
  const MeshEdgeRing vert = EdgeRingThrough(sheet, V(3, 1), V(3, 2));
  d8test::Check(vert.edges == row && !vert.closed, "vertical edge (3,1)-(3,2): the 5 vertical edges of the row j = 1");
  // Open 8-sided tube: bottom ring 0..7, top ring 8..15, quad i = (i, i + 1, 8 + i + 1, 8 + i).
  Mesh tube;
  for (int z = 0; z < 2; ++z)
    for (int i = 0; i < 8; ++i) tube.raw().m_V.Append(ON_3fPoint(float(std::cos(kPi * i / 4.0)), float(std::sin(kPi * i / 4.0)), float(z)));
  for (int i = 0; i < 8; ++i) AddQuad(tube, i, (i + 1) % 8, 8 + (i + 1) % 8, 8 + i);
  Edges verticals;
  for (int i = 0; i < 8; ++i) verticals.push_back(E(i, 8 + i));
  std::sort(verticals.begin(), verticals.end());
  const MeshEdgeRing around = EdgeRingThrough(tube, 0, 8);
  d8test::Check(around.edges == verticals && around.closed, "tube: the ring of a vertical edge is the 8 vertical edges, closed");
  const MeshEdgeRing rim = EdgeRingThrough(tube, 0, 1);
  d8test::Check(rim.edges == (Edges{E(0, 1), E(8, 9)}) && !rim.closed, "tube: a rim edge reaches the opposite rim edge and stops at the boundary");
  // Cube: the 4 edges parallel to x (ids x + 2 y + 4 z): 0-1, 2-3, 4-5, 6-7.
  const Mesh cube = QuadBox(0, 0, 0, 1, 1, 1);
  const MeshEdgeRing cr = EdgeRingThrough(cube, 0, 1);
  d8test::Check(cr.edges == (Edges{E(0, 1), E(2, 3), E(4, 5), E(6, 7)}) && cr.closed, "cube: the ring of the edge 0-1 is the 4 edges parallel to it, closed");
  // A triangle stops the walk: replace the cell (0,1) of the 2 x 2 sheet (vertex id 3 j + i) by two triangles.
  Mesh tri;
  for (int j = 0; j < 3; ++j)
    for (int i = 0; i < 3; ++i) tri.raw().m_V.Append(ON_3fPoint(float(i), float(j), 0.0f));
  AddQuad(tri, 0, 1, 4, 3);
  AddQuad(tri, 1, 2, 5, 4);
  AddTri(tri, 3, 4, 7);
  AddTri(tri, 3, 7, 6);
  AddQuad(tri, 4, 5, 8, 7);
  d8test::Check(EdgeRingThrough(tri, 0, 1).edges == (Edges{E(0, 1), E(3, 4)}), "triangle above: the ring from 0-1 reaches the edge 3-4 and stops at the triangle");
  d8test::Check(EdgeRingThrough(tri, 3, 4).edges == (Edges{E(0, 1), E(3, 4)}), "starting at 3-4 (a quad below and a triangle above) the ring is the same pair");
  d8test::Check(EdgeRingThrough(tri, 1, 2).edges == (Edges{E(1, 2), E(4, 5), E(7, 8)}), "the column on the right is not interrupted: 1-2, 4-5, 7-8");
  // An edge of three faces is listed but not crossed: glue an extra quad on the edge 3-4 of the plain 2 x 2 sheet.
  Mesh tee = FlatSheet(2, 1.0);
  tee.raw().m_V.Append(ON_3fPoint(0, 1, 1));
  tee.raw().m_V.Append(ON_3fPoint(1, 1, 1));
  AddQuad(tee, 3, 4, 10, 9);
  d8test::Check(EdgeRingThrough(tee, 0, 1).edges == (Edges{E(0, 1), E(3, 4)}), "an edge shared by three faces ends the ring (it is listed, not crossed)");
  // A triangle on the edge 3-4 as the third face (its closing edge 3-4 is the last of the corner list 4 9 3) also ends the ring there: without it the ring would go on to 6-7.
  Mesh tee2 = FlatSheet(2, 1.0);
  tee2.raw().m_V.Append(ON_3fPoint(0, 1, 1));
  AddTri(tee2, 4, 9, 3);
  d8test::Check(EdgeRingThrough(tee2, 0, 1).edges == (Edges{E(0, 1), E(3, 4)}), "a triangle as the third face on the edge 3-4: the ring ends there as well");
  // The same triangle written (3 4 9): the triple edge 3-4 is its first edge here.
  Mesh tee3 = FlatSheet(2, 1.0);
  tee3.raw().m_V.Append(ON_3fPoint(0, 1, 1));
  AddTri(tee3, 3, 4, 9);
  d8test::Check(EdgeRingThrough(tee3, 0, 1).edges == (Edges{E(0, 1), E(3, 4)}), "the triangle (3 4 9) on the edge 3-4: the ring ends there as well");
  d8test::Check(EdgeRingThrough(tee2, 6, 7).edges == (Edges{E(3, 4), E(6, 7)}), "from the other side the ring is the pair 6-7 and 3-4");
  d8test::Check(Throws([&] { EdgeRingThrough(sheet, 0, 6); }) && Throws([&] { EdgeRingThrough(sheet, 0, 99); }), "an edge that is not in the mesh is refused");
}
