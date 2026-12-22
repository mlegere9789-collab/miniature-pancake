// SQ27 mesh squad: half-edge adjacency of polygon meshes (HalfEdgeMesh), manifold validation (ValidateManifold) and the Euler operators (CollapseEdge, SplitFace, SplitEdge)
// of dino8/kernel/mesh_sq27.h. Expected numbers come from the closed-form solids of sq27_mesh_support.h and from hand-worked fixtures, never from the code under test.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <initializer_list>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "dino8/kernel/mesh_sq27.h"
#include "sq27_mesh_support.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel;
using sq27::Cube;
using sq27::Euler;
using sq27::Grid;
using sq27::Near;
using sq27::Octahedron;
using sq27::P;
using sq27::PentagonalPrism;
using sq27::Tetrahedron;

bool SameCycle(const std::vector<int>& got, const std::vector<int>& want) {
  if (got.size() != want.size()) return false;
  if (want.empty()) return true;
  for (size_t s = 0; s < got.size(); ++s) {
    bool ok = true;
    for (size_t i = 0; i < want.size(); ++i) {
      if (got[(s + i) % got.size()] != want[i]) ok = false;
    }
    if (ok) return true;
  }
  return false;
}

bool SameSet(const std::vector<int>& got, std::initializer_list<int> want) {
  const std::set<int> a(got.begin(), got.end());
  const std::set<int> b(want);
  return a == b && got.size() == want.size();
}

template <class F>
bool Throws(F&& f) {
  try {
    f();
  } catch (const std::invalid_argument&) {
    return true;
  } catch (...) {
    return false;
  }
  return false;
}
}  // namespace

// Clause list for the half-edge structure (row D8-GH-PLANKTON-7401): (1) a mesh with faces of any number of sides (triangles, quads, pentagons) is held with one half-edge per face
// corner, so the counts are the closed-form ones of the solid (cube 8 vertices, 12 edges, 6 faces, 24 half-edges; pentagonal prism 10, 15, 7, 30; 2 x 2 grid 9, 12, 4, 16) and
// V - E + F is 2 for the closed solids and 1 for the disc; (2) every half-edge of a closed mesh has a twin that runs the other way, twin of twin is the half-edge, Next and Prev
// walk the face; boundary half-edges of the grid (8 of them) have no twin; (3) FaceVertices returns the corners in face order, FaceNeighbours one face per interior edge in
// edge order; (4) VertexFaces and VertexNeighbours list the fan counter-clockwise seen from outside (checked by a cross-product predicate against the outward direction and, for
// the hand-worked fixtures, by the exact list starting at the lowest-numbered outgoing half-edge), valence is the number of neighbours (3 on a cube, 4 at the grid centre,
// 2 at a grid corner, 3 at a grid edge vertex); (5) boundary vertices are reported as such and their fan runs from the boundary edge they start to the one they end;
// (6) a vertex no face uses has valence 0, is not on the boundary and does not count for V - E + F; (7) a mesh with an edge of three faces, an edge walked the same way twice, or
// a vertex where two fans meet is refused with std::invalid_argument; out-of-range ids throw std::out_of_range.
D8_EXTRA_TEST(Sq27HalfEdgeAdjacencyOnPolygonMeshes) {
  {
    const FaceMesh cube = Cube();
    const HalfEdgeMesh h(cube);
    d8test::Check(h.VertexCount() == 8 && h.FaceCount() == 6 && h.EdgeCount() == 12 && h.HalfedgeCount() == 24, "cube: 8 vertices, 6 faces, 12 edges, 24 half-edges");
    d8test::Check(h.BoundaryEdgeCount() == 0 && h.EulerCharacteristic() == 2, "cube: closed, V - E + F = 2");
    bool twins = true, walks = true;
    for (int e = 0; e < h.HalfedgeCount(); ++e) {
      const int t = h.Twin(e);
      if (t < 0 || h.Twin(t) != e || h.Origin(t) != h.Destination(e) || h.Destination(t) != h.Origin(e) || h.Face(t) == h.Face(e)) twins = false;
      if (h.Prev(h.Next(e)) != e || h.Face(h.Next(e)) != h.Face(e) || h.Origin(h.Next(e)) != h.Destination(e)) walks = false;
    }
    d8test::Check(twins, "cube: every half-edge has a twin that runs the other way, in the other face");
    d8test::Check(walks, "cube: Next and Prev walk the face and Destination is the Origin of Next");
    d8test::Check(h.FirstHalfedge(0) == 0 && h.FirstHalfedge(3) == 12 && h.FirstHalfedge(5) == 20, "cube: face f owns the half-edges from 4 f");
    d8test::Check(SameCycle(h.FaceVertices(1), {4, 5, 7, 6}) && SameCycle(h.FaceVertices(4), {0, 4, 6, 2}) && h.FaceVertices(0) == std::vector<int>({0, 2, 3, 1}),
                  "cube: FaceVertices lists the corners in face order");
    // bottom face {0,2,3,1}: edge 0-2 is shared with x-, edge 2-3 with y+, edge 3-1 with x+, edge 1-0 with y-
    d8test::Check(h.FaceNeighbours(0) == std::vector<int>({4, 3, 5, 2}), "cube: the bottom face's neighbours in edge order are x-, y+, x+, y-");
    for (int v = 0; v < 8; ++v) {
      const std::vector<int> nb = h.VertexNeighbours(v);
      const std::vector<int> fs = h.VertexFaces(v);
      bool ccw = nb.size() == 3 && fs.size() == 3 && h.Valence(v) == 3 && !h.IsBoundaryVertex(v);
      const Point3d& pv = cube.vertices[static_cast<size_t>(v)];
      for (size_t i = 0; i < nb.size() && ccw; ++i) {
        const Point3d& a = cube.vertices[static_cast<size_t>(nb[i])];
        const Point3d& b = cube.vertices[static_cast<size_t>(nb[(i + 1) % nb.size()])];
        const double ux = a.x - pv.x, uy = a.y - pv.y, uz = a.z - pv.z, wx = b.x - pv.x, wy = b.y - pv.y, wz = b.z - pv.z;
        const double cross_dot_outward = pv.x * (uy * wz - uz * wy) + pv.y * (uz * wx - ux * wz) + pv.z * (ux * wy - uy * wx);
        if (!(cross_dot_outward > 0.0)) ccw = false;  // the position vector of a cube corner points outward
      }
      d8test::Check(ccw, "cube: every corner has valence 3 and its neighbours run counter-clockwise seen from outside");
    }
    d8test::Check(h.VertexNeighbours(7) == std::vector<int>({6, 5, 3}), "cube: the neighbours of corner 7 start at the lowest outgoing half-edge (7 to 6) and turn counter-clockwise");
    d8test::Check(h.VertexFaces(7) == std::vector<int>({1, 5, 3}), "cube: the faces of corner 7 counter-clockwise are top (1), x+ (5), y+ (3)");
  }
  {
    const FaceMesh prism = PentagonalPrism();
    const HalfEdgeMesh h(prism);
    d8test::Check(h.VertexCount() == 10 && h.FaceCount() == 7 && h.EdgeCount() == 15 && h.HalfedgeCount() == 30, "pentagonal prism: 10 vertices, 7 faces, 15 edges, 30 half-edges (pentagons and quads)");
    d8test::Check(h.EulerCharacteristic() == 2 && h.BoundaryEdgeCount() == 0, "pentagonal prism: V - E + F = 2");
    d8test::Check(h.FaceVertices(0).size() == 5 && h.FaceVertices(1).size() == 5 && h.FaceVertices(4).size() == 4, "pentagonal prism: faces keep 5, 5 and 4 corners");
    d8test::Check(h.FaceNeighbours(0).size() == 5 && h.FaceNeighbours(1).size() == 5 && h.FaceNeighbours(2).size() == 4, "pentagonal prism: a pentagon has 5 neighbours, a side quad 4");
    // side quad 2 is {0,1,6,5}: its neighbours are the bottom (edge 0-1), side 3 (edge 1-6), the top (6-5) and side 6 (edge 5-0)
    d8test::Check(h.FaceNeighbours(2) == std::vector<int>({0, 3, 1, 6}), "pentagonal prism: side quad 2 touches the bottom, side 3, the top and side 6 in edge order");
    bool valence3 = true;
    for (int v = 0; v < 10; ++v) {
      if (h.Valence(v) != 3 || h.IsBoundaryVertex(v)) valence3 = false;
    }
    d8test::Check(valence3, "pentagonal prism: every corner has valence 3");
    // corner 0 at (1,0,0), z = 0: neighbours 1 (72 deg), 4 (-72 deg) and 5 (above); counter-clockwise seen from outside (+x side): 4, 1, 5 is wrong, 1 then 5 then 4 turns the right way.
    d8test::Check(SameCycle(h.VertexNeighbours(0), {1, 5, 4}), "pentagonal prism: corner 0's neighbours run 1, 5, 4 counter-clockwise seen from outside");
  }
  {
    const FaceMesh grid = Grid(2);
    const HalfEdgeMesh h(grid);
    d8test::Check(h.VertexCount() == 9 && h.FaceCount() == 4 && h.EdgeCount() == 12 && h.HalfedgeCount() == 16, "2 x 2 grid: 9 vertices, 4 faces, 12 edges, 16 half-edges");
    d8test::Check(h.BoundaryEdgeCount() == 8 && h.EulerCharacteristic() == 1, "2 x 2 grid: 8 boundary edges, V - E + F = 1");
    int no_twin = 0;
    for (int e = 0; e < h.HalfedgeCount(); ++e) {
      if (h.Twin(e) == -1) no_twin += 1;
    }
    d8test::Check(no_twin == 8, "2 x 2 grid: exactly the 8 boundary half-edges have no twin");
    d8test::Check(h.Valence(4) == 4 && !h.IsBoundaryVertex(4) && h.VertexNeighbours(4) == std::vector<int>({3, 1, 5, 7}), "grid centre: valence 4, interior, neighbours 3, 1, 5, 7 counter-clockwise from the lowest outgoing half-edge");
    d8test::Check(h.VertexFaces(4) == std::vector<int>({0, 1, 3, 2}), "grid centre: the faces around it counter-clockwise are 0, 1, 3, 2");
    d8test::Check(h.Valence(0) == 2 && h.IsBoundaryVertex(0) && h.VertexNeighbours(0) == std::vector<int>({1, 3}) && h.VertexFaces(0) == std::vector<int>({0}), "grid corner 0: boundary, valence 2, neighbours 1 then 3, one face");
    d8test::Check(h.Valence(1) == 3 && h.IsBoundaryVertex(1) && h.VertexNeighbours(1) == std::vector<int>({2, 4, 0}) && h.VertexFaces(1) == std::vector<int>({1, 0}),
                  "grid edge vertex 1: boundary, valence 3, neighbours 2, 4, 0 counter-clockwise from the boundary edge it starts, faces 1 then 0");
    d8test::Check(h.FaceNeighbours(0) == std::vector<int>({1, 2}), "grid face 0 {0,1,4,3}: edge 1-4 is shared with face 1 and edge 4-3 with face 2, in edge order");
  }
  {
    FaceMesh m = Cube();
    m.vertices.push_back(P(5, 5, 5));  // vertex 8 is used by no face
    const HalfEdgeMesh h(m);
    d8test::Check(h.VertexCount() == 9 && h.Valence(8) == 0 && !h.IsBoundaryVertex(8) && h.VertexFaces(8).empty() && h.VertexNeighbours(8).empty(), "an unused vertex has valence 0 and no fan");
    d8test::Check(h.EulerCharacteristic() == 2, "an unused vertex does not count for V - E + F");
  }
  {
    bool all_throw = true;
    FaceMesh fin = Cube();
    fin.vertices.push_back(P(0, -2, 0));
    fin.faces.push_back({0, 1, 8});  // a third face on the edge 0-1
    all_throw = all_throw && Throws([&] { HalfEdgeMesh h(fin); });
    FaceMesh flipped = Cube();
    std::reverse(flipped.faces[1].begin(), flipped.faces[1].end());
    all_throw = all_throw && Throws([&] { HalfEdgeMesh h(flipped); });
    FaceMesh bow;
    bow.vertices = {P(0, 0, 0), P(1, 0, 0), P(0, 1, 0), P(-1, 0, 0), P(0, -1, 0)};
    bow.faces = {{0, 1, 2}, {0, 3, 4}};
    all_throw = all_throw && Throws([&] { HalfEdgeMesh h(bow); });
    FaceMesh two;
    two.vertices = {P(0, 0, 0), P(1, 0, 0)};
    two.faces = {{0, 1}};
    all_throw = all_throw && Throws([&] { HalfEdgeMesh h(two); });
    FaceMesh deg = Cube();
    deg.faces.push_back({0, 1, 1});
    all_throw = all_throw && Throws([&] { HalfEdgeMesh h(deg); });
    d8test::Check(all_throw, "a three-face edge, an edge walked the same way twice, a pinched vertex, a face with two corners and a face that repeats a corner are all refused");
    const HalfEdgeMesh h(Cube());
    bool range = false;
    try {
      h.Origin(24);
    } catch (const std::out_of_range&) {
      range = true;
    }
    bool range2 = false;
    try {
      h.FaceVertices(6);
    } catch (const std::out_of_range&) {
      range2 = true;
    }
    d8test::Check(range && range2, "a half-edge or face id out of range throws std::out_of_range");
  }
}

// Clause list for the manifold report (row D8-GH-PLANKTON-7405): (1) a closed cube and a closed pair of disjoint cubes are manifold with no problem edge and no boundary edge; a 2 x 2
// grid is manifold with 8 boundary edges (boundary is allowed); (2) a third face on an edge (2-3) is reported as that edge (a, b with a < b) with kind MoreThanTwoFaces and uses 3, and the
// other two edges of the extra triangle count as boundary edges; (3) a face with reversed orientation makes the four edges of that face problem edges of kind SameDirectionTwice with
// uses 2, sorted by (a, b); (4) two faces that meet only at a vertex give a pinched vertex (and no problem edge), and so do two cubes that share one corner vertex; (5) a face that
// repeats a corner is listed as degenerate (its edges are not counted and its corners do not make a vertex pinched); (6) a face with fewer than 3 corners or an index outside the vertex list throws std::invalid_argument; (7) Manifold() is true exactly when
// all three lists are empty.
D8_EXTRA_TEST(Sq27ManifoldReportNamesTheProblemEdgesAndVertices) {
  {
    const ManifoldReport r = ValidateManifold(Cube());
    d8test::Check(r.Manifold() && r.edges.empty() && r.pinched_vertices.empty() && r.degenerate_faces.empty() && r.boundary_edges == 0, "closed cube: manifold, nothing to report");
  }
  {
    FaceMesh two = Cube();
    const FaceMesh b = Cube();
    for (const Point3d& p : b.vertices) two.vertices.push_back(P(p.x + 10, p.y, p.z));
    for (const auto& f : b.faces) two.faces.push_back({f[0] + 8, f[1] + 8, f[2] + 8, f[3] + 8});
    const ManifoldReport r = ValidateManifold(two);
    d8test::Check(r.Manifold() && r.boundary_edges == 0, "two separate cubes: manifold (more than one component is allowed)");
  }
  {
    const ManifoldReport r = ValidateManifold(Grid(2));
    d8test::Check(r.Manifold() && r.boundary_edges == 8 && r.edges.empty(), "2 x 2 grid: manifold with 8 boundary edges");
  }
  {
    FaceMesh fin = Cube();
    fin.vertices.push_back(P(0, -2, 0));
    fin.faces.push_back({2, 3, 8});  // a third face on the edge 2-3 (same direction as the bottom face)
    const ManifoldReport r = ValidateManifold(fin);
    d8test::Check(!r.Manifold() && r.edges.size() == 1, "cube with a fin: exactly one problem edge");
    d8test::Check(r.edges.size() == 1 && r.edges[0].a == 2 && r.edges[0].b == 3 && r.edges[0].uses == 3 && r.edges[0].kind == EdgeProblemKind::MoreThanTwoFaces, "cube with a fin: the edge is 2-3 with 3 uses, MoreThanTwoFaces");
    d8test::Check(r.boundary_edges == 2 && r.pinched_vertices.empty(), "cube with a fin: the fin's other two edges are boundary edges and nothing is pinched");
  }
  {
    FaceMesh fin4 = Cube();
    fin4.vertices.push_back(P(0, -2, 0));
    fin4.vertices.push_back(P(0, -2, -2));
    fin4.faces.push_back({6, 7, 8});
    fin4.faces.push_back({7, 6, 9});  // two extra faces on the edge 6-7, one walking each way
    const ManifoldReport r = ValidateManifold(fin4);
    d8test::Check(r.edges.size() == 1 && r.edges[0].a == 6 && r.edges[0].b == 7 && r.edges[0].uses == 4 && r.edges[0].kind == EdgeProblemKind::MoreThanTwoFaces && r.boundary_edges == 4, "cube with two fins on one edge: the edge 6-7 has 4 uses and the fins' other four edges are boundary edges");
  }
  {
    FaceMesh flipped = Cube();
    std::reverse(flipped.faces[1].begin(), flipped.faces[1].end());  // top face {4,5,7,6} -> {6,7,5,4}
    const ManifoldReport r = ValidateManifold(flipped);
    d8test::Check(!r.Manifold() && r.edges.size() == 4, "cube with a flipped top face: four problem edges");
    const int want[4][2] = {{4, 5}, {4, 6}, {5, 7}, {6, 7}};
    bool ok = r.edges.size() == 4;
    for (size_t i = 0; i < r.edges.size() && ok; ++i) {
      if (r.edges[i].a != want[i][0] || r.edges[i].b != want[i][1] || r.edges[i].uses != 2 || r.edges[i].kind != EdgeProblemKind::SameDirectionTwice) ok = false;
    }
    d8test::Check(ok, "cube with a flipped top face: the edges 4-5, 4-6, 5-7, 6-7 in that order, 2 uses each, SameDirectionTwice");
  }
  {
    FaceMesh bow;
    bow.vertices = {P(0, 0, 0), P(1, 0, 0), P(0, 1, 0), P(-1, 0, 0), P(0, -1, 0)};
    bow.faces = {{0, 1, 2}, {0, 3, 4}};
    const ManifoldReport r = ValidateManifold(bow);
    d8test::Check(!r.Manifold() && r.edges.empty() && r.pinched_vertices == std::vector<int>({0}) && r.boundary_edges == 6, "bow tie: vertex 0 is pinched, no problem edge, 6 boundary edges");
    FaceMesh strip;
    strip.vertices = {P(0, 0, 0), P(1, 0, 0), P(1, 1, 0), P(0, 1, 0)};
    strip.faces = {{0, 1, 2}, {0, 2, 3}};
    d8test::Check(ValidateManifold(strip).Manifold(), "two triangles sharing an edge are not pinched");
  }
  {
    FaceMesh two = Cube();
    const FaceMesh b = Cube();
    // the second cube is moved so that its corner 0 (-1,-1,-1) lands on the first cube's corner 7 (1,1,1) and shares that vertex id
    std::vector<int> map(8);
    for (int i = 0; i < 8; ++i) {
      if (i == 0) {
        map[0] = 7;
      } else {
        map[static_cast<size_t>(i)] = static_cast<int>(two.vertices.size());
        two.vertices.push_back(P(b.vertices[static_cast<size_t>(i)].x + 2, b.vertices[static_cast<size_t>(i)].y + 2, b.vertices[static_cast<size_t>(i)].z + 2));
      }
    }
    for (const auto& f : b.faces) two.faces.push_back({map[static_cast<size_t>(f[0])], map[static_cast<size_t>(f[1])], map[static_cast<size_t>(f[2])], map[static_cast<size_t>(f[3])]});
    const ManifoldReport r = ValidateManifold(two);
    d8test::Check(!r.Manifold() && r.edges.empty() && r.pinched_vertices == std::vector<int>({7}), "two cubes sharing one corner vertex: only that vertex is pinched");
  }
  {
    FaceMesh m = Cube();
    m.faces.push_back({0, 1, 1});
    const ManifoldReport r = ValidateManifold(m);
    d8test::Check(!r.Manifold() && r.degenerate_faces == std::vector<int>({6}) && r.edges.empty(), "a face that repeats a corner is degenerate (face 6) and its edges do not count");
  }
  {
    FaceMesh m = Cube();
    m.faces.insert(m.faces.begin(), {0, 1, 1});  // a degenerate face in front of the others: the others are still counted
    const ManifoldReport r = ValidateManifold(m);
    d8test::Check(r.degenerate_faces == std::vector<int>({0}) && r.edges.empty() && r.pinched_vertices.empty() && r.boundary_edges == 0, "a degenerate face first in the list: the faces after it are still checked (face 0 degenerate, nothing else reported)");
  }
  {
    FaceMesh m = Cube();
    m.vertices.push_back(P(5, 5, 5));
    m.faces.push_back({7, 8, 8});  // a degenerate face on cube corner 7 and a new vertex
    const ManifoldReport r = ValidateManifold(m);
    d8test::Check(r.degenerate_faces == std::vector<int>({6}) && r.pinched_vertices.empty() && r.edges.empty() && r.boundary_edges == 0, "a degenerate face on a cube corner does not make that corner pinched, and its edges are not counted");
  }
  {
    FaceMesh bad;
    bad.vertices = {P(0, 0, 0), P(1, 0, 0), P(0, 1, 0)};
    bad.faces = {{0, 1}};
    FaceMesh range;
    range.vertices = bad.vertices;
    range.faces = {{0, 1, 3}};
    FaceMesh neg;
    neg.vertices = bad.vertices;
    neg.faces = {{0, 1, -1}};
    d8test::Check(Throws([&] { ValidateManifold(bad); }) && Throws([&] { ValidateManifold(range); }) && Throws([&] { ValidateManifold(neg); }), "a face with two corners or an index outside the vertex list throws std::invalid_argument");
  }
}

// Clause list for the Euler operators (row D8-GH-PLANKTON-7404): (1) CollapseEdge on the octahedron edge (+x, +y) merges the ends at their midpoint (0.5, 0.5, 0): the two faces on
// the edge disappear, the other six keep three corners, V - E + F stays 2 (5 vertices, 9 edges, 6 faces) and the faces stay manifold; (2) it refuses the tetrahedron (a pillow), an
// edge that is not in the mesh, equal or out-of-range ends, two vertices that are not joined by an edge (+x and -x), and a mesh
// that is not manifold, each leaving the mesh unchanged; the octahedron without the face {+x,+y,+z} refuses the edge +x +y (collapsing it would seal the hole: the common neighbour +z is not
// on the edge's face) and accepts the edge -x -y (5 faces, 9 edges, 3 boundary edges, V - E + F = 1); (3) on a 3 x 1 strip of quads it refuses to collapse the interior edge 1-5 whose ends are both boundary vertices and
// accepts the boundary edge 0-1 (the first quad becomes a triangle); (4) SplitFace
// of the cube's top face along corners 0 and 2 gives two triangles, 8 vertices, 13 edges, 7 faces, the same total area and volume; the first slot keeps corners i..j; (5) SplitFace
// refuses adjacent corners, equal corners, a bad face id, and a chord whose ends are already joined by an edge; (6) SplitEdge inserts a vertex at a + t (b - a) into both faces on the
// edge (they gain a corner), returns the old vertex count, and keeps V - E + F; it refuses a missing edge, t = 0, t = 1 and NaN.
D8_EXTRA_TEST(Sq27EulerOperatorsKeepTheSurfaceManifoldAndCountsExact) {
  {
    FaceMesh m = Octahedron();
    const bool ok = CollapseEdge(&m, 0, 2);
    d8test::Check(ok, "octahedron: collapsing the edge (+x, +y) succeeds");
    d8test::Check(m.faces.size() == 6 && sq27::UsedVertices(m) == 5 && sq27::EdgeSet(m).size() == 9 && Euler(m) == 2, "octahedron collapse: 6 faces, 5 vertices in use, 9 edges, V - E + F = 2");
    d8test::Check(Near(m.vertices[0].x, 0.5, 1e-15) && Near(m.vertices[0].y, 0.5, 1e-15) && Near(m.vertices[0].z, 0.0, 1e-15), "octahedron collapse: the merged vertex is the midpoint (0.5, 0.5, 0)");
    d8test::Check(Near(m.vertices[2].x, 0.0, 0) && Near(m.vertices[2].y, 1.0, 0), "octahedron collapse: the other end keeps its position but is no longer used");
    bool three = true, unused = true;
    for (const auto& f : m.faces) {
      if (f.size() != 3) three = false;
      for (const int v : f) {
        if (v == 2) unused = false;
      }
    }
    d8test::Check(three && unused && ValidateManifold(m).Manifold() && sq27::ClosedAndConsistent(m), "octahedron collapse: all faces are triangles, none uses the merged-away vertex, still closed and consistent");
    // The result is two pyramids over the triangle M (0.5,0.5,0), -x, -y (area 1), apexes +-z at height 1: volume 2 (1 x 1 / 3) = 2/3.
    d8test::Check(Near(sq27::SignedVolume(m), 2.0 / 3.0, 1e-12), "octahedron collapse: the solid is two pyramids of base area 1 and height 1, volume 2/3, faces outward");
  }
  {
    FaceMesh t = Tetrahedron();
    const FaceMesh before = t;
    d8test::Check(!CollapseEdge(&t, 0, 1) && t.faces == before.faces, "tetrahedron: collapsing any edge would leave a pillow, refused and unchanged");
    FaceMesh o = Octahedron();
    const FaceMesh ob = o;
    d8test::Check(!CollapseEdge(&o, 0, 1) && o.faces == ob.faces, "octahedron: +x and -x are not joined by an edge, refused");
    d8test::Check(!CollapseEdge(&o, 2, 2) && !CollapseEdge(&o, -1, 2) && !CollapseEdge(&o, 2, 6) && o.faces == ob.faces, "equal ends or ends outside the vertex list are refused");
    d8test::Check(!CollapseEdge(nullptr, 0, 1), "a null mesh is refused");
    FaceMesh fin = Cube();
    fin.vertices.push_back(P(0, -2, 0));
    fin.faces.push_back({0, 1, 8});
    d8test::Check(!CollapseEdge(&fin, 4, 5), "a mesh that is not manifold is refused");
  }
  {
    // the octahedron without its face {0,2,4}: a triangular hole through +x, +y, +z. Collapsing the hole's edge +x +y would seal the hole (+z is next to both ends but the face between
    // them is missing), which is refused; collapsing -x -y, whose two faces both exist, is allowed and keeps the hole: 5 faces, 9 edges, 3 boundary edges, V - E + F = 1.
    FaceMesh h = Octahedron();
    h.faces.erase(h.faces.begin());
    const FaceMesh hb = h;
    d8test::Check(!CollapseEdge(&h, 0, 2) && h.faces == hb.faces, "an edge of a hole whose collapse would seal the hole (the link condition) is refused and nothing changes");
    d8test::Check(CollapseEdge(&h, 1, 3), "the opposite edge -x -y of the holed octahedron can be collapsed");
    d8test::Check(h.faces.size() == 5 && sq27::UsedVertices(h) == 5 && sq27::EdgeSet(h).size() == 9 && Euler(h) == 1 && ValidateManifold(h).boundary_edges == 3 && ValidateManifold(h).Manifold(), "holed octahedron after the collapse: 5 faces, 5 vertices, 9 edges, V - E + F = 1, still 3 boundary edges");
    d8test::Check(Near(h.vertices[1].x, -0.5, 1e-15) && Near(h.vertices[1].y, -0.5, 1e-15) && Near(h.vertices[1].z, 0.0, 1e-15), "the merged vertex is the midpoint (-0.5, -0.5, 0)");
  }
  {
    // A 3 x 1 strip of quads: vertices 0..3 along y = 0 and 4..7 along y = 1; the faces {0,1,5,4}, {1,2,6,5}, {2,3,7,6}. Edge 1-5 is interior and both its ends are boundary vertices.
    FaceMesh strip;
    for (int j = 0; j < 2; ++j)
      for (int i = 0; i < 4; ++i) strip.vertices.push_back(P(i, j, 0));
    strip.faces = {{0, 1, 5, 4}, {1, 2, 6, 5}, {2, 3, 7, 6}};
    FaceMesh a = strip;
    d8test::Check(!CollapseEdge(&a, 1, 5) && a.faces == strip.faces, "strip: collapsing the interior edge 1-5 between two boundary vertices would pinch the surface, refused");
    FaceMesh b = strip;
    d8test::Check(CollapseEdge(&b, 0, 1), "strip: collapsing the boundary edge 0-1 succeeds");
    d8test::Check(b.faces.size() == 3 && b.faces[0] == std::vector<int>({0, 5, 4}) && b.faces[1] == std::vector<int>({0, 2, 6, 5}), "strip collapse of 0-1: the first quad becomes the triangle {0,5,4}, the next quad {0,2,6,5}");
    d8test::Check(Near(b.vertices[0].x, 0.5, 1e-15) && Near(b.vertices[0].y, 0.0, 1e-15), "strip collapse of 0-1: the vertex moves to the midpoint (0.5, 0)");
  }
  {
    FaceMesh c = Cube();
    const double v0 = sq27::SignedVolume(c);
    const double a0 = sq27::TotalAreaOf(c);
    d8test::Check(SplitFace(&c, 1, 0, 2), "cube: SplitFace of the top face {4,5,7,6} along corners 0 and 2 succeeds");
    d8test::Check(c.faces.size() == 7 && c.faces[1] == std::vector<int>({4, 5, 7}) && c.faces[6] == std::vector<int>({7, 6, 4}), "cube split: the slot keeps {4,5,7}, the new face {7,6,4} is appended");
    d8test::Check(sq27::UsedVertices(c) == 8 && sq27::EdgeSet(c).size() == 13 && Euler(c) == 2, "cube split: 8 vertices, 13 edges, 7 faces, V - E + F = 2");
    d8test::Check(Near(sq27::TotalAreaOf(c), a0, 1e-12) && Near(sq27::SignedVolume(c), v0, 1e-12) && sq27::ClosedAndConsistent(c), "cube split: area, volume and orientation unchanged");
    FaceMesh d = Cube();
    d8test::Check(SplitFace(&d, 1, 3, 1), "cube: the corners may be given in either order");
    d8test::Check(d.faces[1] == std::vector<int>({6, 4, 5}) && d.faces[6] == std::vector<int>({5, 7, 6}), "reversed corners: the slot keeps corners 3 .. 1 wrapping ({6,4,5}), the new face {5,7,6}");
    FaceMesh e = Cube();
    const FaceMesh eb = e;
    d8test::Check(!SplitFace(&e, 1, 0, 1) && !SplitFace(&e, 1, 3, 0) && !SplitFace(&e, 1, 0, 3) && !SplitFace(&e, 1, 1, 0) && !SplitFace(&e, 1, 2, 2) && !SplitFace(&e, 6, 0, 2) && !SplitFace(&e, -1, 0, 2) && !SplitFace(&e, 1, 0, 4) && !SplitFace(&e, 1, -1, 2) && !SplitFace(nullptr, 1, 0, 2) && e.faces == eb.faces,
                  "adjacent corners (also across the wrap), equal corners, a bad face id and a corner position out of range are refused");
    // a pentagon {0,1,2,3,4} whose chord 0-2 already exists in the triangle {2,0,5}
    FaceMesh f;
    f.vertices = {P(0, 0, 0), P(2, 0, 0), P(3, 1, 0), P(1.5, 2.5, 0), P(-1, 1, 0), P(1, -1, 0)};
    f.faces = {{0, 1, 2, 3, 4}, {2, 0, 5}};
    const FaceMesh fb = f;
    d8test::Check(!SplitFace(&f, 0, 0, 2) && f.faces == fb.faces, "a chord whose ends are already joined by an edge elsewhere is refused");
    d8test::Check(SplitFace(&f, 0, 1, 3), "the pentagon can be split along a chord that does not exist yet (1-3)");
    d8test::Check(f.faces[0] == std::vector<int>({1, 2, 3}) && f.faces[2] == std::vector<int>({3, 4, 0, 1}), "pentagon split along 1-3: {1,2,3} stays in the slot and {3,4,0,1} is appended");
  }
  {
    FaceMesh o = Octahedron();
    const int id = SplitEdge(&o, 0, 2, 0.25);
    d8test::Check(id == 6 && o.vertices.size() == 7, "octahedron: SplitEdge returns the old vertex count and appends the vertex");
    d8test::Check(Near(o.vertices[6].x, 0.75, 1e-15) && Near(o.vertices[6].y, 0.25, 1e-15) && Near(o.vertices[6].z, 0.0, 1e-15), "octahedron: the new vertex is at a + t (b - a) = (0.75, 0.25, 0)");
    int quads = 0, tris = 0, with_new = 0;
    for (const auto& f : o.faces) {
      if (f.size() == 4) quads += 1;
      if (f.size() == 3) tris += 1;
      if (std::find(f.begin(), f.end(), 6) != f.end()) with_new += 1;
    }
    d8test::Check(quads == 2 && tris == 6 && with_new == 2, "octahedron: the two faces on the edge become quads, the other six stay triangles");
    d8test::Check(sq27::UsedVertices(o) == 7 && sq27::EdgeSet(o).size() == 13 && o.faces.size() == 8 && Euler(o) == 2 && ValidateManifold(o).Manifold(), "octahedron: 7 vertices, 13 edges, 8 faces, V - E + F = 2, manifold");
    d8test::Check(o.faces[0] == std::vector<int>({0, 6, 2, 4}), "octahedron: face {0,2,4} becomes {0,6,2,4}, the new vertex between its old ends");
    FaceMesh s = Octahedron();
    d8test::Check(SplitEdge(&s, 2, 0, 0.25) == 6 && Near(s.vertices[6].x, 0.25, 1e-15) && Near(s.vertices[6].y, 0.75, 1e-15), "the edge may be given in either order: (b, a, 0.25) is a point a quarter of the way from b");
    FaceMesh r = Octahedron();
    const FaceMesh rb = r;
    d8test::Check(SplitEdge(&r, 0, 1, 0.5) == -1 && SplitEdge(&r, 0, 2, 0.0) == -1 && SplitEdge(&r, 0, 2, 1.0) == -1 && SplitEdge(&r, 0, 2, std::nan("")) == -1 && SplitEdge(&r, 0, 0, 0.5) == -1 && SplitEdge(&r, 0, 9, 0.5) == -1 && SplitEdge(nullptr, 0, 2, 0.5) == -1 &&
                      r.faces == rb.faces && r.vertices.size() == 6,
                  "a missing edge, t = 0, t = 1, NaN, equal or out-of-range ends are refused and change nothing");
  }
}
