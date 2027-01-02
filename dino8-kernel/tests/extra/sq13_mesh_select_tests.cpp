// SQ13 mesh squad, file select: edit-mode selection operators whose results are closed forms on a mesh topology.
//  * Select By Pole Count: valences of grids, a cube, an icosphere and a three-page book come from counting neighbours on the lattice,
//    from the cube graph and from the icosahedron (12 poles of valence 5, the other vertices of valence 6).
//  * Select Linked All: components are built by construction (two cubes, a sheet, a bow tie, a loose vertex).
//  * Checker Deselect: on a lattice the graph distance from the active vertex is the Manhattan distance.
//  * Select More / Less on edges and Less on vertices at the mesh boundary: hand-counted edge sets on a 3 x 3 sheet.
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

bool Is(const std::vector<int>& got, std::vector<int> want) {
  std::sort(want.begin(), want.end());
  return got == want;
}

std::vector<int> Range(int a, int b) {
  std::vector<int> r;
  for (int i = a; i <= b; ++i) r.push_back(i);
  return r;
}

// Vertex (i, j) of FlatSheet(n, ...) has id j * (n + 1) + i.
int Id(int n, int i, int j) { return j * (n + 1) + i; }

}  // namespace

// Select By Pole Count (D8-BLENDER-MESH-0122).
// Clause list: (1) valence = number of distinct incident edges; (2) Less / Equal / Greater / NotEqual compare it to the count;
// (3) exclude_nonmanifold skips vertices with an edge that is not shared by exactly two faces; (4) extend keeps the current selection,
// without it only matches; (5) a vertex no face uses has valence 0; (6) a negative count or an out-of-range vertex is refused.
// Oracle: on the 4 x 4 vertex lattice the valence of vertex (i, j) is the number of lattice neighbours: corners 2, other boundary
// vertices 3, the four inner vertices 4. The cube graph is 3-regular. The icosahedron graph is 5-regular; one midpoint subdivision
// (42 vertices, E = 120) leaves the 12 old vertices at valence 5 and puts the 30 edge midpoints at valence 6 (5 * 12 + 6 * 30 = 240 = 2 E).
D8_EXTRA_TEST(Sq13MeshSelectByPoleCountComparesTheEdgeValence) {
  const Mesh grid = FlatSheet(3, 1.0);
  const std::vector<int> corners{0, 3, 12, 15}, inner{5, 6, 9, 10};
  const std::vector<int> sides{1, 2, 4, 7, 8, 11, 13, 14};
  const auto sel = [&](const Mesh& m, int n, SidesCompare c, bool excl) { return SelectVerticesByPoleCount(m, n, c, excl, {}, false); };
  d8test::Check(Is(sel(grid, 3, SidesCompare::Less, false), corners), "grid: valence < 3 is the 4 corners");
  d8test::Check(Is(sel(grid, 3, SidesCompare::Equal, false), sides), "grid: valence == 3 is the 8 side vertices");
  d8test::Check(Is(sel(grid, 3, SidesCompare::Greater, false), inner), "grid: valence > 3 is the 4 inner vertices");
  std::vector<int> not3 = corners;
  not3.insert(not3.end(), inner.begin(), inner.end());
  d8test::Check(Is(sel(grid, 3, SidesCompare::NotEqual, false), not3), "grid: valence != 3 is corners and inner vertices");
  d8test::Check(Is(sel(grid, 4, SidesCompare::Equal, false), inner), "grid: valence == 4 is the inner vertices");
  d8test::Check(sel(grid, 4, SidesCompare::Greater, false).empty() && sel(grid, 2, SidesCompare::Less, false).empty(), "grid: nothing above 4 or below 2");
  d8test::Check(Is(sel(grid, 2, SidesCompare::Equal, false), corners), "grid: valence == 2 is the corners (the count boundary is exact)");
  // exclude_nonmanifold: every side vertex of the open sheet has a boundary edge, only the inner four stay candidates.
  d8test::Check(sel(grid, 3, SidesCompare::Less, true).empty() && sel(grid, 3, SidesCompare::Equal, true).empty(), "grid, exclude non-manifold: corners and sides are skipped");
  d8test::Check(Is(sel(grid, 3, SidesCompare::NotEqual, true), inner) && Is(sel(grid, 3, SidesCompare::Greater, true), inner), "grid, exclude non-manifold: the inner vertices remain");
  // extend keeps the current selection.
  d8test::Check(Is(SelectVerticesByPoleCount(grid, 4, SidesCompare::Equal, false, {0, 5}, true), {0, 5, 6, 9, 10}), "extend: current selection {0, 5} joins the matches");
  d8test::Check(Is(SelectVerticesByPoleCount(grid, 4, SidesCompare::Equal, false, {0, 5}, false), inner), "no extend: only the matches");

  // Cube: every vertex has 3 edges; the closed cube has no non-manifold edge.
  const Mesh cube = QuadBox(0, 0, 0, 1, 1, 1);
  d8test::Check(Is(SelectVerticesByPoleCount(cube, 3, SidesCompare::Equal, true, {}, false), Range(0, 7)), "cube: all 8 vertices have valence 3");
  d8test::Check(SelectVerticesByPoleCount(cube, 3, SidesCompare::NotEqual, true, {}, false).empty() && SelectVerticesByPoleCount(cube, 4, SidesCompare::Equal, true, {}, false).empty(),
                "cube: none with valence != 3 or == 4");
  d8test::Check(Is(SelectVerticesByPoleCount(cube, 2, SidesCompare::Greater, true, {}, false), Range(0, 7)), "cube: valence > 2 is all");

  // Icosphere, one subdivision: the 12 poles (old icosahedron vertices) are those whose sorted absolute coordinates are (0, 1, t) / sqrt(1 + t^2).
  const Mesh ico = MakeIcoSphereMesh(2, 1.0);
  const double t = (1.0 + std::sqrt(5.0)) / 2.0, nrm = std::sqrt(1.0 + t * t);
  std::vector<int> poles, others;
  for (int v = 0; v < ico.raw().m_V.Count(); ++v) {
    double a[3] = {std::abs(double(ico.raw().m_V[v].x)), std::abs(double(ico.raw().m_V[v].y)), std::abs(double(ico.raw().m_V[v].z))};
    std::sort(a, a + 3);
    const bool pole = Near(a[0], 0.0, 1e-6) && Near(a[1], 1.0 / nrm, 1e-6) && Near(a[2], t / nrm, 1e-6);
    (pole ? poles : others).push_back(v);
  }
  d8test::Check(ico.raw().m_V.Count() == 42 && poles.size() == 12 && others.size() == 30, "icosphere fixture: 42 vertices = 12 icosahedron vertices + 30 edge midpoints");
  d8test::Check(Is(SelectVerticesByPoleCount(ico, 5, SidesCompare::Equal, true, {}, false), poles), "icosphere: valence == 5 are exactly the 12 poles");
  d8test::Check(Is(SelectVerticesByPoleCount(ico, 5, SidesCompare::Greater, true, {}, false), others) && Is(SelectVerticesByPoleCount(ico, 5, SidesCompare::NotEqual, true, {}, false), others),
                "icosphere: valence > 5 and != 5 are the 30 midpoints");
  d8test::Check(Is(SelectVerticesByPoleCount(ico, 6, SidesCompare::Less, true, {}, false), poles) && Is(SelectVerticesByPoleCount(ico, 6, SidesCompare::Equal, true, {}, false), others),
                "icosphere: valence < 6 are the poles, == 6 the midpoints");

  // Three triangles sharing the edge A B (vertices 0, 1) with apexes 2, 3, 4: A and B have 4 edges, each apex 2; edge A B has three faces, the
  // other four edges one face each, so every vertex touches a non-manifold edge.
  Mesh book;
  for (int i = 0; i < 5; ++i) book.raw().m_V.Append(ON_3fPoint(float(i), float(i * i), 0.0f));
  AddTri(book, 0, 1, 2);
  AddTri(book, 0, 1, 3);
  AddTri(book, 0, 1, 4);
  d8test::Check(Is(SelectVerticesByPoleCount(book, 4, SidesCompare::Equal, false, {}, false), {0, 1}), "book: the two spine vertices have valence 4");
  d8test::Check(SelectVerticesByPoleCount(book, 4, SidesCompare::Equal, true, {}, false).empty(), "book: excluded as non-manifold (an edge with three faces)");
  d8test::Check(Is(SelectVerticesByPoleCount(book, 2, SidesCompare::Equal, false, {}, false), {2, 3, 4}), "book: apexes have valence 2");
  d8test::Check(SelectVerticesByPoleCount(book, 2, SidesCompare::Equal, true, {}, false).empty(), "book: apexes are on boundary edges, excluded");

  // Three tetrahedra on the common edge A B (vertices 0, 1; tetrahedron k has the apexes 2 + 2k and 3 + 2k): the edge A B lies on 6 faces, every other edge
  // on exactly 2, so only A and B touch a non-manifold edge (valence 1 + 2 * 3 = 7); the six apexes have valence 3 and are manifold.
  Mesh fins;
  for (int i = 0; i < 8; ++i) fins.raw().m_V.Append(ON_3fPoint(float(i), float(i % 3), float(i % 5)));
  for (int k = 0; k < 3; ++k) {
    const int c = 2 + 2 * k, d = 3 + 2 * k;
    AddTri(fins, 0, 1, c);
    AddTri(fins, 0, c, d);
    AddTri(fins, 0, d, 1);
    AddTri(fins, 1, d, c);
  }
  d8test::Check(Is(SelectVerticesByPoleCount(fins, 7, SidesCompare::Equal, false, {}, false), {0, 1}), "three tetrahedra: the shared edge's ends have valence 7");
  d8test::Check(SelectVerticesByPoleCount(fins, 7, SidesCompare::Equal, true, {}, false).empty(), "three tetrahedra: the ends of the 6-face edge are excluded as non-manifold");
  d8test::Check(Is(SelectVerticesByPoleCount(fins, 3, SidesCompare::Equal, true, {}, false), Range(2, 7)), "three tetrahedra: the six manifold apexes (valence 3) stay candidates");

  // A vertex no face uses has valence 0 and no non-manifold edge.
  Mesh loose = FlatSheet(1, 1.0);
  loose.raw().m_V.Append(ON_3fPoint(9, 9, 9));
  d8test::Check(Is(SelectVerticesByPoleCount(loose, 1, SidesCompare::Less, false, {}, false), {4}), "loose vertex: valence 0 < 1");
  d8test::Check(Is(SelectVerticesByPoleCount(loose, 0, SidesCompare::Equal, true, {}, false), {4}), "loose vertex: valence == 0 and not excluded");
  d8test::Check(Is(SelectVerticesByPoleCount(loose, 0, SidesCompare::Greater, false, {}, false), {0, 1, 2, 3}), "loose vertex: the quad corners have valence 2 > 0");

  d8test::Check(Throws([&] { SelectVerticesByPoleCount(grid, -1, SidesCompare::Equal); }), "negative pole count is refused");
  d8test::Check(Throws([&] { SelectVerticesByPoleCount(grid, 3, SidesCompare::Equal, true, {16}, true); }) && Throws([&] { SelectVerticesByPoleCount(grid, 3, SidesCompare::Equal, true, {-1}, true); }),
                "a selected vertex out of range is refused");
  d8test::Check(!Throws([&] { SelectVerticesByPoleCount(grid, 0, SidesCompare::Equal); }), "pole count 0 is allowed");
}

// Select Linked All (D8-BLENDER-MESH-0128).
// Clause list: (1) vertices reached from any seed along edges, seeds included; (2) all seeds are used (union of components); (3) faces linked
// through a shared vertex are one component; (4) faces version returns every face of the components of the seed faces; (5) empty seeds give
// nothing; (6) a loose vertex links only itself; (7) out-of-range vertex or face is refused.
// Oracle: components are built by construction: cube A = vertices 0..7 / faces 0..5, cube B = 8..15 / 6..11, a 2 x 2 sheet C = 16..24 /
// faces 12..15, a bow tie D of two triangles sharing only vertex 27 = vertices 25..29 / faces 16, 17, and the loose vertex 30.
D8_EXTRA_TEST(Sq13MeshSelectLinkedAllCollectsEveryComponentOfTheSeeds) {
  Mesh m = QuadBox(0, 0, 0, 1, 1, 1);
  Append(m, QuadBox(0, 0, 0, 1, 1, 1), 5, 0, 0);
  Append(m, FlatSheet(2, 1.0), 0, 5, 0);
  for (int i = 0; i < 5; ++i) m.raw().m_V.Append(ON_3fPoint(float(10 + i), float(i % 2), 3.0f));
  AddTri(m, 25, 26, 27);
  AddTri(m, 27, 28, 29);
  m.raw().m_V.Append(ON_3fPoint(-4, -4, -4));
  d8test::Check(m.raw().m_V.Count() == 31 && m.raw().m_F.Count() == 18, "fixture: 31 vertices, 18 faces");
  d8test::Check(Is(LinkedVerticesOf(m, {3}), Range(0, 7)), "seed in cube A: exactly vertices 0..7");
  d8test::Check(Is(LinkedVerticesOf(m, {12}), Range(8, 15)), "seed in cube B: exactly vertices 8..15");
  d8test::Check(Is(LinkedVerticesOf(m, {3, 12}), Range(0, 15)), "seeds in A and B: both cubes");
  d8test::Check(Is(LinkedVerticesOf(m, {0, 1, 7}), Range(0, 7)), "several seeds of one component: that component once");
  d8test::Check(Is(LinkedVerticesOf(m, {20}), Range(16, 24)), "seed in the sheet: vertices 16..24");
  d8test::Check(Is(LinkedVerticesOf(m, {25}), Range(25, 29)) && Is(LinkedVerticesOf(m, {29}), Range(25, 29)), "bow tie: linked through the shared vertex from either end");
  d8test::Check(Is(LinkedVerticesOf(m, {30}), {30}), "a loose vertex links only itself");
  d8test::Check(LinkedVerticesOf(m, {}).empty(), "no seed, no selection");
  std::vector<int> all = Range(0, 30);
  d8test::Check(Is(LinkedVerticesOf(m, {0, 8, 16, 25, 30}), all), "one seed per component selects everything");
  d8test::Check(Is(LinkedFacesOf(m, {0}), Range(0, 5)) && Is(LinkedFacesOf(m, {5}), Range(0, 5)), "face seed in A: faces 0..5");
  d8test::Check(Is(LinkedFacesOf(m, {0, 13}), {0, 1, 2, 3, 4, 5, 12, 13, 14, 15}), "face seeds in A and the sheet: both components");
  d8test::Check(Is(LinkedFacesOf(m, {16}), {16, 17}) && Is(LinkedFacesOf(m, {17}), {16, 17}), "bow tie faces are one component");
  d8test::Check(Is(LinkedFacesOf(m, {7}), Range(6, 11)), "face seed in B: faces 6..11");
  d8test::Check(LinkedFacesOf(m, {}).empty(), "no face seed, no faces");
  d8test::Check(Throws([&] { LinkedVerticesOf(m, {31}); }) && Throws([&] { LinkedVerticesOf(m, {-1}); }), "vertex out of range is refused");
  d8test::Check(Throws([&] { LinkedFacesOf(m, {18}); }) && Throws([&] { LinkedFacesOf(m, {-1}); }), "face out of range is refused");
}

// Checker Deselect on vertices (D8-BLENDER-MESH-0136).
// Clause list: (1) distance is the number of edges from the active vertex through the whole mesh; (2) a vertex stays when
// (d + offset) mod (kept + deselected) < kept; (3) defaults 1 / 1 / 0 alternate keep and remove starting with the active vertex kept;
// (4) deselected and kept runs; (5) a negative offset wraps; (6) only selected vertices can stay, none is added; (7) vertices unreachable
// from the active vertex stay; (8) active not selected, runs below 1, vertex out of range are refused.
// Oracle: on the 5 x 5 vertex lattice with the active vertex in the middle (2, 2) the edge distance of (i, j) is |i - 2| + |j - 2|; the
// number of vertices at distance 0..4 is 1, 4, 8, 8, 4.
D8_EXTRA_TEST(Sq13MeshCheckerDeselectKeepsTheDistancePattern) {
  const int n = 4;
  const Mesh grid = FlatSheet(n, 1.0);
  const std::vector<int> all = Range(0, 24);
  const int active = Id(n, 2, 2);
  const auto ref = [&](int deselected, int kept, int offset) {
    std::vector<int> r;
    for (int j = 0; j <= n; ++j)
      for (int i = 0; i <= n; ++i) {
        const int d = std::abs(i - 2) + std::abs(j - 2);
        const int p = ((d + offset) % (kept + deselected) + (kept + deselected)) % (kept + deselected);
        if (p < kept) r.push_back(Id(n, i, j));
      }
    return r;
  };
  const std::vector<int> d11 = CheckerDeselectVertices(grid, all, active);
  d8test::Check(d11.size() == 13 && Is(d11, ref(1, 1, 0)), "defaults: the 13 even-distance vertices stay (checkerboard through the active vertex)");
  d8test::Check(std::find(d11.begin(), d11.end(), active) != d11.end() && std::find(d11.begin(), d11.end(), Id(n, 2, 1)) == d11.end(), "the active vertex stays, its neighbour goes");
  const std::vector<int> d21 = CheckerDeselectVertices(grid, all, active, 2, 1, 0);
  d8test::Check(d21.size() == 9 && Is(d21, ref(2, 1, 0)), "2 deselected, 1 kept: distances 0 and 3 stay (1 + 8 vertices)");
  const std::vector<int> d12 = CheckerDeselectVertices(grid, all, active, 1, 2, 0);
  d8test::Check(d12.size() == 17 && Is(d12, ref(1, 2, 0)), "1 deselected, 2 kept: distances 0, 1, 3, 4 stay (1 + 4 + 8 + 4 vertices)");
  const std::vector<int> o1 = CheckerDeselectVertices(grid, all, active, 1, 1, 1);
  d8test::Check(o1.size() == 12 && Is(o1, ref(1, 1, 1)) && std::find(o1.begin(), o1.end(), active) == o1.end(), "offset 1: the odd distances stay (4 + 8), the active vertex goes");
  const std::vector<int> om1 = CheckerDeselectVertices(grid, all, active, 2, 1, -1);
  d8test::Check(om1.size() == 8 && Is(om1, ref(2, 1, -1)), "offset -1 with period 3: distances 1 and 4 stay (4 + 4), the negative offset wraps");
  const std::vector<int> om5 = CheckerDeselectVertices(grid, all, active, 2, 1, -5);
  d8test::Check(om5.size() == 8 && Is(om5, ref(2, 1, -5)), "offset -5 with period 3: (d - 5) mod 3 == 0 holds for d = 2 only (8 vertices), d = 5 does not exist");
  // Partial selection: the middle row only. Distances still count through the whole mesh: (i, 2) is |i - 2| away.
  const std::vector<int> row{10, 11, 12, 13, 14};
  d8test::Check(Is(CheckerDeselectVertices(grid, row, active), {10, 12, 14}), "selected row: distances 2, 1, 0, 1, 2 keep 10, 12, 14");
  // Not selected vertices are never added: vertex 10 at distance 2 (even) is not in the selection.
  d8test::Check(Is(CheckerDeselectVertices(grid, {12, 13}, active), {12}), "selected {12, 13}: 13 goes, nothing is added");
  d8test::Check(Is(CheckerDeselectVertices(grid, {12}, active), {12}), "a lone active vertex stays");
  // The distance runs through the whole mesh, not only through selected vertices: 12 = (2,2) and 19 = (4,3) are 3 edges apart over unselected vertices.
  d8test::Check(Is(CheckerDeselectVertices(grid, {12, 19}, active), {12}), "selected {12, 19}: 19 is 3 edges away (odd) through unselected vertices, so it goes");
  d8test::Check(Is(CheckerDeselectVertices(grid, {12, 18}, active), {12, 18}), "selected {12, 18}: 18 = (3,3) is 2 edges away (even), it stays");
  // Vertices unreachable from the active vertex stay: two disjoint sheets.
  Mesh two = FlatSheet(1, 1.0);
  Append(two, FlatSheet(1, 1.0), 10, 0, 0);
  const std::vector<int> all8 = Range(0, 7);
  d8test::Check(Is(CheckerDeselectVertices(two, all8, 0), {0, 3, 4, 5, 6, 7}), "second sheet unreachable: stays; first sheet keeps distance 0 and 2 (vertices 0 and 3)");
  // A single triangle: both other corners are one edge from the active vertex 0 (the edge 2-0 is the closing edge of the face), so only 0 stays.
  Mesh tri;
  for (int i = 0; i < 3; ++i) tri.raw().m_V.Append(ON_3fPoint(float(i), float(i * i), 0.0f));
  AddTri(tri, 0, 1, 2);
  d8test::Check(Is(CheckerDeselectVertices(tri, {0, 1, 2}, 0), {0}), "triangle: both neighbours are 1 edge away through the edges 0-1 and 2-0, only the active vertex stays");
  d8test::Check(Is(CheckerDeselectVertices(tri, {0, 1, 2}, 1), {1}) && Is(CheckerDeselectVertices(tri, {0, 1, 2}, 2), {2}), "triangle: from vertex 1 or 2 likewise");
  d8test::Check(Throws([&] { CheckerDeselectVertices(grid, {1, 2}, active); }), "active vertex not selected is refused");
  d8test::Check(Throws([&] { CheckerDeselectVertices(grid, all, active, 0, 1, 0); }) && Throws([&] { CheckerDeselectVertices(grid, all, active, 1, 0, 0); }), "runs below 1 are refused");
  d8test::Check(Throws([&] { CheckerDeselectVertices(grid, {12, 25}, 12); }) && Throws([&] { CheckerDeselectVertices(grid, {12}, 25); }), "vertex out of range is refused");
}

// Select More / Select Less for edges, and Select Less for vertices on the mesh boundary (D8-BLENDER-SPLIT-0148, D8-BLENDER-SPLIT-5815).
// Clause list: (1) More without face step adds the edges sharing a vertex with a selected edge; (2) More with face step adds every edge of every
// face touching a vertex of a selected edge; (3) Less without face step removes selected edges with a vertex shared with an unselected edge;
// (4) Less with face step removes selected edges having a vertex at which a face has an unselected edge; (5) boundary edges of an open sheet
// count like any other (the outline is not 'unselected'); (6) selecting everything changes nothing, an empty selection stays empty; (7) an edge key
// given larger vertex first is the same edge, an edge that is not in the mesh is refused; (8) vertex mode Less on a mesh boundary: selecting
// every vertex changes nothing, and with one corner unselected only the vertices sharing a face (or an edge) with it go.
// Oracle: 3 x 3 cell sheet, 4 x 4 lattice vertices id = 4 j + i, 24 edges. The edge (5, 6) is the middle-row edge from (1,1) to (2,1).
D8_EXTRA_TEST(Sq13MeshSelectMoreLessOnEdgesFollowsTheVertexAndFaceStep) {
  const Mesh sheet = FlatSheet(3, 1.0);
  const auto E = [](int a, int b) { return MeshEdgeKey{std::min(a, b), std::max(a, b)}; };
  std::vector<MeshEdgeKey> all;
  for (int j = 0; j < 4; ++j)
    for (int i = 0; i < 4; ++i) {
      if (i < 3) all.push_back(E(Id(3, i, j), Id(3, i + 1, j)));
      if (j < 3) all.push_back(E(Id(3, i, j), Id(3, i, j + 1)));
    }
  std::sort(all.begin(), all.end());
  d8test::Check(all.size() == 24, "fixture: 24 lattice edges");
  const std::vector<MeshEdgeKey> e56{E(5, 6)};
  // More, vertex step: the four edges at vertex 5 and the four at vertex 6, the edge 5-6 counted once: 7.
  std::vector<MeshEdgeKey> want7{E(4, 5), E(5, 6), E(6, 7), E(1, 5), E(5, 9), E(2, 6), E(6, 10)};
  std::sort(want7.begin(), want7.end());
  const std::vector<MeshEdgeKey> more7 = GrowEdgeSelection(sheet, e56, false);
  d8test::Check(more7 == want7, "More without face step: the 7 edges touching vertex 5 or 6");
  // More, face step: faces at vertex 5 are the cells (0..1, 0..1), at vertex 6 the cells (1..2, 0..1): a 3 x 2 block of cells, i.e. every
  // edge whose two endpoints lie in lattice rows 0..2: 9 horizontal + 8 vertical = 17.
  std::vector<MeshEdgeKey> want17;
  for (const MeshEdgeKey& e : all)
    if (e.second / 4 <= 2) want17.push_back(e);
  d8test::Check(want17.size() == 17, "reference block has 17 edges");
  const std::vector<MeshEdgeKey> more17 = GrowEdgeSelection(sheet, e56, true);
  d8test::Check(more17 == want17, "More with face step: the 17 edges of the 3 x 2 cell block");
  d8test::Check(GrowEdgeSelection(sheet, e56) == more17, "face step is the default");
  // Less on the 7-edge ring: only the edge whose both vertices have all edges selected stays.
  d8test::Check(ShrinkEdgeSelection(sheet, more7, false) == e56, "Less without face step on the 7 edges leaves the edge 5-6");
  // Less with face step on the 17-edge block: an edge stays when both endpoints have every edge of every face selected, i.e. both endpoints
  // are in lattice rows 0 and 1 (their faces lie in cell rows 0..1 inside the block): 6 horizontal + 4 vertical = 10.
  std::vector<MeshEdgeKey> want10;
  for (const MeshEdgeKey& e : all)
    if (e.second / 4 <= 1) want10.push_back(e);
  d8test::Check(want10.size() == 10, "reference has 10 edges");
  const std::vector<MeshEdgeKey> less10 = ShrinkEdgeSelection(sheet, more17, true);
  d8test::Check(less10 == want10, "Less with face step on the block leaves the 10 edges of rows 0 and 1");
  d8test::Check(ShrinkEdgeSelection(sheet, more17) == less10, "face step is the default for Less");
  // The two steps differ when only the edge 5-6 is unselected: without the face step the 6 other edges at vertices 5 and 6 go (17 stay); with the
  // face step every edge at a vertex of the two cells that hold the edge 5-6 (vertices 1, 2, 5, 6, 9, 10: 15 edges, 14 of them selected) goes (9 stay).
  std::vector<MeshEdgeKey> but56, want17b, want9;
  const std::set<int> taint{1, 2, 5, 6, 9, 10};
  for (const MeshEdgeKey& e : all) {
    if (e == E(5, 6)) continue;
    but56.push_back(e);
    if (e.first != 5 && e.first != 6 && e.second != 5 && e.second != 6) want17b.push_back(e);
    if (!taint.count(e.first) && !taint.count(e.second)) want9.push_back(e);
  }
  d8test::Check(but56.size() == 23 && want17b.size() == 17 && want9.size() == 9, "reference sets: 23 selected, 17 and 9 survive");
  d8test::Check(ShrinkEdgeSelection(sheet, but56, false) == want17b, "Less without face step, edge 5-6 unselected: 17 stay");
  d8test::Check(ShrinkEdgeSelection(sheet, but56, true) == want9, "Less with face step, edge 5-6 unselected: 9 stay");
  // Boundary edges are not penalised: whole lattice selected, nothing changes; empty stays empty.
  d8test::Check(ShrinkEdgeSelection(sheet, all, true) == all && ShrinkEdgeSelection(sheet, all, false) == all, "Less on everything changes nothing, boundary included");
  d8test::Check(GrowEdgeSelection(sheet, all, true) == all && GrowEdgeSelection(sheet, all, false) == all, "More on everything changes nothing");
  d8test::Check(GrowEdgeSelection(sheet, {}).empty() && ShrinkEdgeSelection(sheet, {}).empty(), "empty selection stays empty");
  // A corner edge: More without the face step touches vertices 0 and 1: edges (0,1), (0,4), (1,2), (1,5) = 4; with the face step the cells
  // (0,0) and (1,0): 7 edges.
  const std::vector<MeshEdgeKey> corner{E(0, 1)};
  std::vector<MeshEdgeKey> c4{E(0, 1), E(0, 4), E(1, 2), E(1, 5)};
  std::sort(c4.begin(), c4.end());
  d8test::Check(GrowEdgeSelection(sheet, corner, false) == c4, "corner edge, More without face step: 4 edges");
  d8test::Check(GrowEdgeSelection(sheet, corner, true).size() == 7, "corner edge, More with face step: the edges of 2 cells, 7");
  // Less on a boundary row: bottom row selected; every edge of the row has a vertex with an unselected edge at it, so nothing survives.
  d8test::Check(ShrinkEdgeSelection(sheet, {E(0, 1), E(1, 2), E(2, 3)}, false).empty(), "Less on the bottom row selection leaves nothing");
  // The key may be given larger vertex first; an edge not in the mesh (the diagonal 0-5) is refused.
  d8test::Check(GrowEdgeSelection(sheet, {{6, 5}}, false) == want7, "edge key (6, 5) is the edge 5-6");
  d8test::Check(Throws([&] { GrowEdgeSelection(sheet, {{0, 5}}); }) && Throws([&] { ShrinkEdgeSelection(sheet, {{0, 5}}); }), "an edge that is not in the mesh is refused");

  // A single triangle: every pair of its three edges shares a vertex, so More from one edge gives all three edges (with or without face step) and Less from
  // two of them gives nothing (each of their vertices also touches the unselected third edge).
  Mesh one_tri;
  for (int i = 0; i < 3; ++i) one_tri.raw().m_V.Append(ON_3fPoint(float(i), float(i * i), 0.0f));
  AddTri(one_tri, 0, 1, 2);
  const std::vector<MeshEdgeKey> three{E(0, 1), E(0, 2), E(1, 2)};
  d8test::Check(GrowEdgeSelection(one_tri, {E(0, 1)}, false) == three && GrowEdgeSelection(one_tri, {E(0, 1)}, true) == three, "triangle: More from the edge 0-1 gives all three edges");
  d8test::Check(ShrinkEdgeSelection(one_tri, three, false) == three && ShrinkEdgeSelection(one_tri, three, true) == three, "triangle: Less on all three edges keeps them");
  d8test::Check(ShrinkEdgeSelection(one_tri, {E(0, 1), E(1, 2)}, false).empty() && ShrinkEdgeSelection(one_tri, {E(0, 1), E(1, 2)}, true).empty(), "triangle: Less on two of the edges leaves none");

  // Vertex mode More from the corner 0: face step adds the corners of the cell around it (0, 1, 4, 5), edge step only its two neighbours (0, 1, 4).
  d8test::Check(Is(GrowVertexSelection(sheet, {0}, true), {0, 1, 4, 5}) && Is(GrowVertexSelection(sheet, {0}, false), {0, 1, 4}), "vertex More from corner 0: 4 vertices with face step, 3 with edge step");
  d8test::Check(Is(GrowVertexSelection(sheet, {5}, true), {0, 1, 2, 4, 5, 6, 8, 9, 10}) && Is(GrowVertexSelection(sheet, {5}, false), {1, 4, 5, 6, 9}), "vertex More from the inner vertex 5: the 3 x 3 block with face step, the cross of 5 without");

  // Vertex mode Less on the boundary: all 16 vertices selected stay; with the corner 0 unselected, face step removes 1, 4, 5 (the other corners of
  // its cell), edge step removes 1 and 4 (its two neighbours).
  const std::vector<int> v16 = Range(0, 15), no0 = Range(1, 15);
  d8test::Check(Is(ShrinkVertexSelection(sheet, v16, true), v16) && Is(ShrinkVertexSelection(sheet, v16, false), v16), "vertex Less on all vertices keeps the boundary vertices");
  std::vector<int> want12 = no0;
  want12.erase(std::remove_if(want12.begin(), want12.end(), [](int v) { return v == 1 || v == 4 || v == 5; }), want12.end());
  d8test::Check(want12.size() == 12 && Is(ShrinkVertexSelection(sheet, no0, true), want12), "vertex Less, face step, corner 0 unselected: 1, 4, 5 go, 12 stay");
  std::vector<int> want13 = no0;
  want13.erase(std::remove_if(want13.begin(), want13.end(), [](int v) { return v == 1 || v == 4; }), want13.end());
  d8test::Check(want13.size() == 13 && Is(ShrinkVertexSelection(sheet, no0, false), want13), "vertex Less, edge step, corner 0 unselected: 1 and 4 go, 13 stay");
}
