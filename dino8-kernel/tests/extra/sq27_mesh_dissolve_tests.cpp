// SQ27 mesh squad: Dissolve Edges and Dissolve Vertices (DissolveEdges, DissolveVertices of dino8/kernel/mesh_edit.h). Expected areas, corner sets and counts come from a flat
// 2 x 2 sheet of unit quads, a two-triangle square and a box, worked out by hand; a polygon of more than four corners is stored as the triangles of its ear-clipping triangulation, so the
// checks use the total area, the corner set and the triangle count (corners - 2) rather than a particular triangulation.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <set>
#include <stdexcept>
#include <vector>

#include "dino8/kernel/mesh_edit.h"
#include "dino8/kernel/mesh_sq24.h"
#include "sq10_mesh_support.h"
#include "sq27_mesh_support.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel;
using sq27::Near;
using sq27::P;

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

// The set of positions used by the faces of m (rounded to 1e-6), as a set of triples.
std::set<std::vector<long long>> UsedPositions(const FaceMesh& m) {
  std::set<std::vector<long long>> out;
  for (const auto& f : m.faces) {
    for (const int v : f) {
      const Point3d& p = m.vertices[static_cast<size_t>(v)];
      out.insert({std::llround(p.x * 1e6), std::llround(p.y * 1e6), std::llround(p.z * 1e6)});
    }
  }
  return out;
}

std::vector<long long> Pt(double x, double y, double z) { return {std::llround(x * 1e6), std::llround(y * 1e6), std::llround(z * 1e6)}; }

int CountSize(const FaceMesh& m, size_t n) {
  int c = 0;
  for (const auto& f : m.faces) {
    if (f.size() == n) c += 1;
  }
  return c;
}

bool AllNormalsUp(const FaceMesh& m) {
  for (const auto& f : m.faces) {
    double nz = 0;
    for (size_t i = 0; i < f.size(); ++i) {
      const Point3d& p = m.vertices[static_cast<size_t>(f[i])];
      const Point3d& q = m.vertices[static_cast<size_t>(f[(i + 1) % f.size()])];
      nz += (p.x - q.x) * (p.y + q.y);
    }
    if (!(nz > 0.0)) return false;
  }
  return true;
}
}  // namespace

// Clause list for Dissolve Edges (row D8-BLENDER-MESH-0024): the two faces on each listed edge become one polygon. (1) In the 2 x 2 sheet (vertices j 3 + i, faces (0,1,4,3), (1,2,5,4),
// (3,4,7,6), (4,5,8,7)) dissolving the shared edge 1-4 gives one polygon with the six corners (0,0), (1,0), (2,0), (2,1), (1,1), (0,1) and area 2, stored as 4 triangles, next to the two
// untouched quads: 6 faces, total area 4 as before, every face still looking up (+z), all nine vertices still used; (2) dissolving the two edges 1-4 and 3-4 merges three faces into
// the L-shaped polygon with the 8 corners (0,0), (1,0), (2,0), (2,1), (1,1), (1,2), (0,2), (0,1) (6 triangles, area 3) next to the untouched fourth quad; (3) dissolving all four interior
// edges gives the square (0,0)-(2,2) with the 8 outline corners (6 triangles, area 4), the centre vertex (1,1) is no longer used and is removed (8 vertices); (4) two triangles
// (0,0),(1,0),(1,1) and (0,0),(1,1),(0,1) with their diagonal dissolved become one quad of area 1 on the four corners, looking up; (5) a boundary edge (one face) is ignored, alone or
// next to an interior edge that is dissolved; (6) an edge that is not in the mesh (0-8, 2-3) is refused with std::invalid_argument; (7) an empty list changes nothing.
D8_EXTRA_TEST(Sq27DissolveEdgesMergesTheTwoFacesOnTheEdge) {
  const Mesh sheet = sq10::FlatSheet(2, 1.0);
  {
    const FaceMesh m = FaceMeshFromMesh(DissolveEdges(sheet, {{1, 4}}));
    d8test::Check(m.faces.size() == 6 && CountSize(m, 4) == 2 && CountSize(m, 3) == 4, "sheet, edge 1-4 dissolved: two untouched quads and the hexagon as 4 triangles");
    d8test::Check(Near(sq27::TotalAreaOf(m), 4.0, 1e-6) && AllNormalsUp(m), "sheet, edge 1-4 dissolved: the total area is 4 and every face looks up");
    // area of the merged polygon: the triangles of the hexagon (the ones that touch x <= 2, y <= 1) add up to 2
    double merged = 0.0;
    for (const auto& f : m.faces) {
      if (f.size() == 3) merged += sq27::FaceAreaOf(m, f);
    }
    d8test::Check(Near(merged, 2.0, 1e-6), "sheet, edge 1-4 dissolved: the four triangles add up to the hexagon's area 2");
    std::set<std::vector<long long>> hex;
    for (const auto& f : m.faces) {
      if (f.size() != 3) continue;
      for (const int v : f) {
        const Point3d& p = m.vertices[static_cast<size_t>(v)];
        hex.insert({std::llround(p.x * 1e6), std::llround(p.y * 1e6), std::llround(p.z * 1e6)});
      }
    }
    const std::set<std::vector<long long>> want = {Pt(0, 0, 0), Pt(1, 0, 0), Pt(2, 0, 0), Pt(2, 1, 0), Pt(1, 1, 0), Pt(0, 1, 0)};
    d8test::Check(hex == want, "the hexagon's corners are (0,0), (1,0), (2,0), (2,1), (1,1), (0,1)");
    d8test::Check(UsedPositions(m).size() == 9, "all nine sheet vertices are still used (the outline keeps 1 and 4, the other faces the rest)");
  }
  {
    const FaceMesh m = FaceMeshFromMesh(DissolveEdges(sheet, {{1, 4}, {3, 4}}));
    d8test::Check(CountSize(m, 4) == 1 && CountSize(m, 3) == 6 && Near(sq27::TotalAreaOf(m), 4.0, 1e-6), "sheet, edges 1-4 and 3-4: the three faces around them become an 8-corner... L polygon (6 triangles) plus the untouched fourth quad");
    double merged = 0.0;
    for (const auto& f : m.faces) {
      if (f.size() == 3) merged += sq27::FaceAreaOf(m, f);
    }
    d8test::Check(Near(merged, 3.0, 1e-6) && AllNormalsUp(m), "the merged L-shaped polygon has area 3 and faces up");
  }
  {
    const FaceMesh m = FaceMeshFromMesh(DissolveEdges(sheet, {{1, 4}, {3, 4}, {4, 5}, {4, 7}}));
    d8test::Check(m.faces.size() == 6 && CountSize(m, 3) == 6 && Near(sq27::TotalAreaOf(m), 4.0, 1e-6) && AllNormalsUp(m), "all four interior edges: the square (0,0)-(2,2) as 6 triangles, area 4");
    std::set<std::vector<long long>> outline;
    for (const auto& f : m.faces) {
      for (const int v : f) {
        const Point3d& p = m.vertices[static_cast<size_t>(v)];
        outline.insert({std::llround(p.x * 1e6), std::llround(p.y * 1e6), std::llround(p.z * 1e6)});
      }
    }
    d8test::Check(outline.size() == 8 && outline.count(Pt(1, 1, 0)) == 0, "the centre vertex is gone: the 8 outline corners remain");
    d8test::Check(DissolveEdges(sheet, {{1, 4}, {3, 4}, {4, 5}, {4, 7}}).raw().m_V.Count() == 8, "the unused centre vertex is removed from the vertex list (8 vertices)");
  }
  {
    Mesh tri;
    for (int j = 0; j < 2; ++j)
      for (int i = 0; i < 2; ++i) tri.raw().m_V.Append(ON_3fPoint(float(i), float(j), 0.0f));
    sq10::AddTri(tri, 0, 1, 3);  // lower right
    sq10::AddTri(tri, 0, 3, 2);  // upper left, shares the diagonal 0-3
    const FaceMesh m = FaceMeshFromMesh(DissolveEdges(tri, {{0, 3}}));
    d8test::Check(m.faces.size() == 1 && m.faces[0].size() == 4 && Near(sq27::FaceAreaOf(m, m.faces[0]), 1.0, 1e-9) && AllNormalsUp(m), "two triangles with their diagonal dissolved: one quad of area 1 looking up");
    const std::vector<int> f = m.faces[0];
    const std::set<int> corners(f.begin(), f.end());
    d8test::Check(corners == std::set<int>({0, 1, 2, 3}), "the quad uses the four corners");
  }
  {
    const FaceMesh bnd = FaceMeshFromMesh(DissolveEdges(sheet, {{0, 1}}));
    const FaceMesh orig = FaceMeshFromMesh(sheet);
    d8test::Check(bnd.faces == orig.faces && bnd.vertices.size() == 9, "a boundary edge (one face) is ignored: the sheet is unchanged");
    const FaceMesh mixed = FaceMeshFromMesh(DissolveEdges(sheet, {{0, 1}, {1, 4}}));
    d8test::Check(mixed.faces.size() == 6 && CountSize(mixed, 3) == 4, "a boundary edge listed with an interior edge: only the interior edge is dissolved");
    const FaceMesh none = FaceMeshFromMesh(DissolveEdges(sheet, {}));
    d8test::Check(none.faces == orig.faces, "an empty list changes nothing");
    d8test::Check(Throws([&] { DissolveEdges(sheet, {{0, 8}}); }) && Throws([&] { DissolveEdges(sheet, {{1, 4}, {2, 3}}); }), "an edge that is not in the mesh (0-8, 2-3) is refused");
  }
}

// Clause list for Dissolve Vertices (row D8-BLENDER-MESH-0028): every listed interior vertex (all of its edges have two faces) disappears and the faces around it become one polygon.
// (1) The centre vertex 4 of the 2 x 2 sheet: the four quads become one square with the 8 outline corners (0,0), (1,0), (2,0), (2,1), (2,2), (1,2), (0,2), (0,1) (6 triangles, area 4,
// looking up) and vertex 4 is gone from the mesh (8 vertices); (2) in the 3 x 3 sheet of unit quads (4 x 4 vertices, interior vertices 5, 6, 9, 10) vertex 5 merges its four quads into one
// 8-corner polygon (6 triangles) while the other five quads stay: total area 9 and 15 vertices; (3) vertices 5 and 6, which share two quads, merge the six quads around them into one polygon
// with the 10 outline corners (8 triangles, area 6) next to the three untouched quads, 14 vertices; (4) all four interior vertices give the whole square (0,0)-(3,3) as one polygon of 12
// outline corners (10 triangles, area 9), 12 vertices; (5) a corner vertex (0), an edge vertex (1), a vertex on an edge of three faces, a vertex out of range (9 or -1) and a vertex that no face uses are refused with
// std::invalid_argument; (6) an empty list changes nothing.
D8_EXTRA_TEST(Sq27DissolveVerticesMergesTheFacesAroundThem) {
  const Mesh sheet = sq10::FlatSheet(2, 1.0);
  {
    const FaceMesh m = FaceMeshFromMesh(DissolveVertices(sheet, {4}));
    d8test::Check(m.faces.size() == 6 && CountSize(m, 3) == 6 && Near(sq27::TotalAreaOf(m), 4.0, 1e-6) && AllNormalsUp(m), "centre vertex of the 2 x 2 sheet: one square as 6 triangles, area 4, looking up");
    const std::set<std::vector<long long>> want = {Pt(0, 0, 0), Pt(1, 0, 0), Pt(2, 0, 0), Pt(2, 1, 0), Pt(2, 2, 0), Pt(1, 2, 0), Pt(0, 2, 0), Pt(0, 1, 0)};
    d8test::Check(UsedPositions(m) == want, "the 8 outline corners remain and the centre (1,1) is gone");
    d8test::Check(DissolveVertices(sheet, {4}).raw().m_V.Count() == 8, "the dissolved vertex is removed from the vertex list");
  }
  const Mesh big = sq10::FlatSheet(3, 1.0);  // 4 x 4 vertices, id j 4 + i; interior vertices 5 (1,1), 6 (2,1), 9 (1,2), 10 (2,2)
  {
    const FaceMesh m = FaceMeshFromMesh(DissolveVertices(big, {5}));
    d8test::Check(Near(sq27::TotalAreaOf(m), 9.0, 1e-6) && AllNormalsUp(m) && CountSize(m, 4) == 5 && CountSize(m, 3) == 6, "vertex 5 of the 3 x 3 sheet: the four quads around it become one 8-corner polygon (6 triangles), 5 quads stay");
    d8test::Check(DissolveVertices(big, {5}).raw().m_V.Count() == 15, "15 vertices remain");
    const FaceMesh adj = FaceMeshFromMesh(DissolveVertices(big, {5, 6}));
    d8test::Check(Near(sq27::TotalAreaOf(adj), 9.0, 1e-6) && AllNormalsUp(adj) && CountSize(adj, 3) == 8 && CountSize(adj, 4) == 3 && DissolveVertices(big, {5, 6}).raw().m_V.Count() == 14, "vertices 5 and 6: the six quads around them become one 10-corner polygon (8 triangles), 3 quads stay, 14 vertices");
    double merged = 0.0;
    std::set<std::vector<long long>> corners;
    for (const auto& f : adj.faces) {
      if (f.size() != 3) continue;
      merged += sq27::FaceAreaOf(adj, f);
      for (const int v : f) {
        const Point3d& p = adj.vertices[static_cast<size_t>(v)];
        corners.insert({std::llround(p.x * 1e6), std::llround(p.y * 1e6), std::llround(p.z * 1e6)});
      }
    }
    d8test::Check(Near(merged, 6.0, 1e-6) && corners.size() == 10 && corners.count(Pt(1, 1, 0)) == 0 && corners.count(Pt(2, 1, 0)) == 0, "the polygon has area 6 and the 10 outline corners; the dissolved vertices (1,1) and (2,1) are not corners");
    const FaceMesh all = FaceMeshFromMesh(DissolveVertices(big, {5, 6, 9, 10}));
    d8test::Check(Near(sq27::TotalAreaOf(all), 9.0, 1e-6) && CountSize(all, 3) == 10 && all.faces.size() == 10 && DissolveVertices(big, {5, 6, 9, 10}).raw().m_V.Count() == 12, "all four interior vertices: the whole square as one 12-corner polygon (10 triangles), 12 vertices");
    const FaceMesh none = FaceMeshFromMesh(DissolveVertices(big, {}));
    d8test::Check(none.faces == FaceMeshFromMesh(big).faces, "an empty list changes nothing");
  }
  {
    d8test::Check(Throws([&] { DissolveVertices(sheet, {0}); }) && Throws([&] { DissolveVertices(sheet, {1}); }), "a corner vertex (0) and an edge vertex (1) are boundary vertices and are refused");
    d8test::Check(Throws([&] { DissolveVertices(sheet, {9}); }) && Throws([&] { DissolveVertices(sheet, {-1}); }), "a vertex index out of range is refused");
    Mesh fin = sq10::QuadBox(-1, -1, -1, 1, 1, 1);
    fin.raw().m_V.Append(ON_3fPoint(0, -2, 0));
    sq10::AddTri(fin, 0, 1, 8);  // a third face on the box edge 0-1
    d8test::Check(Throws([&] { DissolveVertices(fin, {0}); }) && Throws([&] { DissolveVertices(fin, {1}); }), "a vertex on an edge with three faces (non-manifold) is refused");
    Mesh loose = sheet;
    loose.raw().m_V.Append(ON_3fPoint(7, 7, 7));
    d8test::Check(Throws([&] { DissolveVertices(loose, {9}); }), "a vertex that no face uses is refused");
  }
}
