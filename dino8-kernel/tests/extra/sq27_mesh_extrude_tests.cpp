// SQ27 mesh squad: Extrude Individual Faces and Extrude Edges (ExtrudeIndividualFaces, ExtrudeMeshEdges of dino8/kernel/mesh_edit.h). Expected areas, volumes, counts and
// positions are closed forms of a box, a flat sheet and a triangle extruded by a known distance, never taken from the code under test.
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
using sq27::Euler;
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

Point3d Centroid(const FaceMesh& m, const std::vector<int>& f) {
  double x = 0, y = 0, z = 0;
  for (const int v : f) {
    x += m.vertices[static_cast<size_t>(v)].x;
    y += m.vertices[static_cast<size_t>(v)].y;
    z += m.vertices[static_cast<size_t>(v)].z;
  }
  const double n = static_cast<double>(f.size());
  return P(x / n, y / n, z / n);
}

// Unit normal of a polygon by the Newell vector.
Point3d NormalOf(const FaceMesh& m, const std::vector<int>& f) {
  double nx = 0, ny = 0, nz = 0;
  for (size_t i = 0; i < f.size(); ++i) {
    const Point3d& p = m.vertices[static_cast<size_t>(f[i])];
    const Point3d& q = m.vertices[static_cast<size_t>(f[(i + 1) % f.size()])];
    nx += (p.y - q.y) * (p.z + q.z);
    ny += (p.z - q.z) * (p.x + q.x);
    nz += (p.x - q.x) * (p.y + q.y);
  }
  const double l = std::sqrt(nx * nx + ny * ny + nz * nz);
  return P(nx / l, ny / l, nz / l);
}

// Index of the face with the given centroid, or -1.
int FaceAt(const FaceMesh& m, double x, double y, double z, double tol) {
  for (size_t f = 0; f < m.faces.size(); ++f) {
    const Point3d c = Centroid(m, m.faces[f]);
    if (Near(c.x, x, tol) && Near(c.y, y, tol) && Near(c.z, z, tol)) return static_cast<int>(f);
  }
  return -1;
}

int CountFacesAt(const FaceMesh& m, double x, double y, double z, double tol) {
  int n = 0;
  for (const auto& f : m.faces) {
    const Point3d c = Centroid(m, f);
    if (Near(c.x, x, tol) && Near(c.y, y, tol) && Near(c.z, z, tol)) n += 1;
  }
  return n;
}
}  // namespace

// Clause list for Extrude Individual Faces (row D8-BLENDER-MESH-0042): each listed face moves along its own unit normal by `distance` (negative = inward) and one quad per edge joins it to the
// edges it left. (1) Extruding one face of the box [-1,1]^3 by 0.5 gives 12 vertices, 10 faces, area 24 + 4 x (2 x 0.5) = 28, volume 8 + 2 x 2 x 0.5 = 10, the moved face centred at (0, 0, 1.5)
// with normal +z and four walls at (+-1, 0, 1.25), (0, +-1, 1.25), a closed consistent surface with V - E + F = 2; (2) by -0.5 (inward) the volume is 8 - 2 = 6 and the moved face is centred at
// z = 0.5; with distance 0 the area stays 24 and the walls have no area; (3) extruding all six faces by 0.5 gives 32 vertices, 30 faces, area 24 + 48 x 0.5 = 48, the six moved faces at
// (+-1.5, 0, 0) and permutations, 24 wall quads of area 1 (edge 2 x 0.5) and the open surface's flux volume 8 + 24 x 0.5 = 20; (4) in a flat 2 x 2 sheet extruding two neighbouring faces by 1
// gives walls on the shared edge that coincide (two quads at the same place with opposite normals), 12 faces, area 4 + 8 = 12, the two faces lifted to z = 1 and the others left at z = 0;
// (5) a triangle (0,0,0),(2,0,0),(0,2,0) extruded by 3 moves to z = 3 and has walls of areas 6, 6 and 6 sqrt(2), the three corners reappear at z = 3; (6) unlisted faces keep their corner
// positions in order, and an empty list changes nothing; (7) a face index outside the mesh (6 or -1) is refused with std::invalid_argument.
D8_EXTRA_TEST(Sq27ExtrudeIndividualFacesMovesAlongTheOwnNormalWithWalls) {
  const Mesh box = sq10::QuadBox(-1, -1, -1, 1, 1, 1);
  const FaceMesh bf = FaceMeshFromMesh(box);
  const int top = FaceAt(bf, 0, 0, 1, 1e-9);
  const int bottom = FaceAt(bf, 0, 0, -1, 1e-9);
  d8test::Check(top >= 0 && bottom >= 0 && top != bottom && bf.faces.size() == 6, "box fixture: six quads, the top and bottom found by their centres");
  {
    const FaceMesh m = FaceMeshFromMesh(ExtrudeIndividualFaces(box, {top}, 0.5));
    d8test::Check(m.vertices.size() == 12 && m.faces.size() == 10, "one face extruded by 0.5: 8 + 4 vertices, 6 + 4 faces");
    d8test::Check(Near(sq27::TotalAreaOf(m), 28.0, 1e-9) && Near(sq27::SignedVolume(m), 10.0, 1e-9) && sq27::ClosedAndConsistent(m) && Euler(m) == 2, "area 24 + 4 x 1 = 28, volume 8 + 2, closed, consistent, V - E + F = 2");
    const int moved = FaceAt(m, 0, 0, 1.5, 1e-9);
    d8test::Check(moved >= 0 && Near(NormalOf(m, m.faces[static_cast<size_t>(moved)]).z, 1.0, 1e-12), "the moved face is centred at (0, 0, 1.5) and still faces +z");
    d8test::Check(CountFacesAt(m, 0, 0, 1.0, 1e-9) == 0, "the original top face is gone from z = 1");
    int walls = 0;
    for (const double c : {-1.0, 1.0}) {
      if (CountFacesAt(m, c, 0, 1.25, 1e-9) == 1) walls += 1;
      if (CountFacesAt(m, 0, c, 1.25, 1e-9) == 1) walls += 1;
    }
    d8test::Check(walls == 4, "four walls centred at (+-1, 0, 1.25) and (0, +-1, 1.25)");
    bool bottom_same = false;
    for (const auto& f : m.faces) {
      if (f.size() == 4 && Near(Centroid(m, f).z, -1.0, 1e-9)) bottom_same = true;
    }
    d8test::Check(bottom_same, "unlisted faces stay where they were (the bottom face)");
  }
  {
    const FaceMesh m = FaceMeshFromMesh(ExtrudeIndividualFaces(box, {top}, -0.5));
    d8test::Check(Near(sq27::SignedVolume(m), 6.0, 1e-9) && FaceAt(m, 0, 0, 0.5, 1e-9) >= 0 && sq27::ClosedAndConsistent(m) && Near(sq27::TotalAreaOf(m), 28.0, 1e-9), "inward by 0.5: volume 8 - 2 = 6, moved face at z = 0.5, area 28, closed");
    const FaceMesh z = FaceMeshFromMesh(ExtrudeIndividualFaces(box, {top}, 0.0));
    d8test::Check(Near(sq27::TotalAreaOf(z), 24.0, 1e-9) && Near(sq27::SignedVolume(z), 8.0, 1e-9) && z.faces.size() == 10, "distance 0: area 24 and volume 8 stay (the walls have no area)");
  }
  {
    const FaceMesh m = FaceMeshFromMesh(ExtrudeIndividualFaces(box, {0, 1, 2, 3, 4, 5}, 0.5));
    d8test::Check(m.vertices.size() == 32 && m.faces.size() == 30, "all six faces by 0.5: 8 + 24 vertices, 6 + 24 faces");
    d8test::Check(Near(sq27::TotalAreaOf(m), 48.0, 1e-9) && Near(sq27::SignedVolume(m), 20.0, 1e-9), "area 24 + 48 x 0.5 = 48 and flux volume 8 + 24 x 0.5 = 20");
    bool six = true;
    for (const double s : {-1.5, 1.5}) {
      if (CountFacesAt(m, s, 0, 0, 1e-9) != 1 || CountFacesAt(m, 0, s, 0, 1e-9) != 1 || CountFacesAt(m, 0, 0, s, 1e-9) != 1) six = false;
    }
    d8test::Check(six, "the six moved faces are centred at (+-1.5, 0, 0), (0, +-1.5, 0), (0, 0, +-1.5)");
    int unit_walls = 0;
    for (const auto& f : m.faces) {
      if (Near(sq27::FaceAreaOf(m, f), 1.0, 1e-9)) unit_walls += 1;
    }
    d8test::Check(unit_walls == 24, "24 walls of area 2 x 0.5 = 1");
  }
  {
    const Mesh sheet = sq10::FlatSheet(2, 1.0);
    const FaceMesh m = FaceMeshFromMesh(ExtrudeIndividualFaces(sheet, {0, 1}, 1.0));
    d8test::Check(m.faces.size() == 12 && Near(sq27::TotalAreaOf(m), 12.0, 1e-9), "two neighbouring sheet faces by 1: 4 + 8 faces, area 4 + 8 x 1 = 12");
    // the shared edge runs from (1,0,0) to (1,1,0): two walls are centred at (1, 0.5, 0.5) with opposite normals
    int at_shared = 0;
    double nx_sum = 0.0;
    for (const auto& f : m.faces) {
      const Point3d c = Centroid(m, f);
      if (Near(c.x, 1.0, 1e-9) && Near(c.y, 0.5, 1e-9) && Near(c.z, 0.5, 1e-9)) {
        at_shared += 1;
        nx_sum += NormalOf(m, f).x;
      }
    }
    d8test::Check(at_shared == 2 && Near(nx_sum, 0.0, 1e-9), "the walls on the shared edge coincide: two quads at (1, 0.5, 0.5) with opposite normals");
    d8test::Check(CountFacesAt(m, 0.5, 0.5, 1.0, 1e-9) == 1 && CountFacesAt(m, 1.5, 0.5, 1.0, 1e-9) == 1 && CountFacesAt(m, 0.5, 1.5, 0.0, 1e-9) == 1, "the two listed faces are lifted to z = 1, the others stay at z = 0");
  }
  {
    Mesh tri;
    tri.raw().m_V.Append(ON_3fPoint(0, 0, 0));
    tri.raw().m_V.Append(ON_3fPoint(2, 0, 0));
    tri.raw().m_V.Append(ON_3fPoint(0, 2, 0));
    sq10::AddTri(tri, 0, 1, 2);
    const FaceMesh m = FaceMeshFromMesh(ExtrudeIndividualFaces(tri, {0}, 3.0));
    d8test::Check(m.vertices.size() == 6 && m.faces.size() == 4, "a triangle extruded: 3 + 3 vertices, 1 + 3 faces");
    std::vector<double> areas;
    for (size_t f = 0; f < m.faces.size(); ++f) areas.push_back(sq27::FaceAreaOf(m, m.faces[f]));
    std::sort(areas.begin(), areas.end());
    d8test::Check(Near(areas[0], 2.0, 1e-9) && Near(areas[1], 6.0, 1e-9) && Near(areas[2], 6.0, 1e-9) && Near(areas[3], 6.0 * std::sqrt(2.0), 1e-9), "areas: the triangle 2 and the walls 6, 6, 6 sqrt(2)");
    int top_corners = 0;
    for (const Point3d& p : m.vertices) {
      if (Near(p.z, 3.0, 1e-9)) top_corners += 1;
    }
    d8test::Check(top_corners == 3, "the three corners reappear at z = 3");
  }
  {
    const FaceMesh same = FaceMeshFromMesh(ExtrudeIndividualFaces(box, {}, 0.5));
    d8test::Check(same.faces == bf.faces && same.vertices.size() == 8, "an empty face list changes nothing");
    d8test::Check(Throws([&] { ExtrudeIndividualFaces(box, {6}, 0.5); }) && Throws([&] { ExtrudeIndividualFaces(box, {-1}, 0.5); }), "a face index outside the mesh is refused");
  }
}

// Clause list for Extrude Edges (row D8-BLENDER-MESH-0040): every listed edge gets a quad joining it to its copy moved by `offset`, the faces stay, vertices shared by several listed edges
// are copied once: (1) one edge of the box [-1,1]^3 (the edge between corners 0 and 1, from (-1,-1,-1) to (1,-1,-1)) extruded by (0, 0, -1) adds 2 vertices and 1 quad of area 2, centred
// at (0, -1, -1.5), and the six box faces are unchanged (same corner positions); (2) the edge may be given as (a, b) or (b, a), the quad is the same; (3) two edges that meet at
// corner 0 (0-1 and 0-2) add 3 vertices (the shared corner is copied once) and 2 quads; the four edges of the bottom face add 4 vertices (every corner copied once) and 4 quads whose
// areas are 2 each, so the open box with the bottom ring extruded down by 1.5 has the area 24 + 4 x 3 = 36; (4) the quad's normal is the edge direction (from the lower to the higher corner
// id) crossed with the offset: the edge 0-1 along +x with offset (0,0,-1) has normal (1,0,0) x (0,0,-1) = (0,1,0); the same edge with offset (0,1,0) has normal (0,0,1); (5) a zero offset gives quads with no area; (6) an edge that is not in the mesh (0-7, the box diagonal) is refused with std::invalid_argument and nothing is
// returned; an empty list changes nothing.
D8_EXTRA_TEST(Sq27ExtrudeEdgesJoinsEachEdgeToItsMovedCopy) {
  const Mesh box = sq10::QuadBox(-1, -1, -1, 1, 1, 1);
  const FaceMesh bf = FaceMeshFromMesh(box);
  {
    const FaceMesh m = FaceMeshFromMesh(ExtrudeMeshEdges(box, {{0, 1}}, Vector3d(0, 0, -1)));
    d8test::Check(m.vertices.size() == 10 && m.faces.size() == 7, "one edge: 8 + 2 vertices, 6 + 1 faces");
    bool faces_same = true;
    for (size_t f = 0; f < 6; ++f) {
      if (m.faces[f] != bf.faces[f]) faces_same = false;
    }
    d8test::Check(faces_same, "the six box faces are unchanged");
    d8test::Check(Near(sq27::FaceAreaOf(m, m.faces[6]), 2.0, 1e-9) && m.faces[6].size() == 4, "the new quad has area 2 x 1 = 2");
    const Point3d c = Centroid(m, m.faces[6]);
    d8test::Check(Near(c.x, 0.0, 1e-9) && Near(c.y, -1.0, 1e-9) && Near(c.z, -1.5, 1e-9), "the new quad is centred at (0, -1, -1.5)");
    const Point3d n = NormalOf(m, m.faces[6]);
    d8test::Check(Near(n.x, 0.0, 1e-9) && Near(n.y, 1.0, 1e-9) && Near(n.z, 0.0, 1e-9), "its normal is (1,0,0) x (0,0,-1) = (0,1,0)");
    d8test::Check(Near(m.vertices[8].x, 1.0, 1e-9) && Near(m.vertices[8].z, -2.0, 1e-9) && Near(m.vertices[9].x, -1.0, 1e-9) && Near(m.vertices[9].z, -2.0, 1e-9), "the copies of the second and first corner are appended: (1,-1,-2) then (-1,-1,-2)");
    const FaceMesh up = FaceMeshFromMesh(ExtrudeMeshEdges(box, {{0, 1}}, Vector3d(0, 1, 0)));
    const Point3d nu = NormalOf(up, up.faces[6]);
    d8test::Check(Near(nu.z, 1.0, 1e-9) && Near(nu.x, 0.0, 1e-9) && Near(nu.y, 0.0, 1e-9), "with the offset (0,1,0) the normal is (1,0,0) x (0,1,0) = (0,0,1)");
    const FaceMesh swapped = FaceMeshFromMesh(ExtrudeMeshEdges(box, {{1, 0}}, Vector3d(0, 0, -1)));
    d8test::Check(swapped.faces[6] == m.faces[6] && swapped.vertices.size() == 10, "the edge given as (1, 0) gives the same quad");
  }
  {
    const FaceMesh m = FaceMeshFromMesh(ExtrudeMeshEdges(box, {{0, 1}, {0, 2}}, Vector3d(0, 0, -1)));
    d8test::Check(m.vertices.size() == 11 && m.faces.size() == 8, "two edges at corner 0: 3 new vertices (the shared corner copied once), 2 new quads");
    const FaceMesh ring = FaceMeshFromMesh(ExtrudeMeshEdges(box, {{0, 1}, {1, 3}, {2, 3}, {0, 2}}, Vector3d(0, 0, -1.5)));
    d8test::Check(ring.vertices.size() == 12 && ring.faces.size() == 10, "the four edges of the bottom face: 4 new vertices, 4 new quads");
    d8test::Check(Near(sq27::TotalAreaOf(ring), 24.0 + 4 * 2.0 * 1.5, 1e-9), "area 24 + 4 x (2 x 1.5) = 36");
    const FaceMesh zero = FaceMeshFromMesh(ExtrudeMeshEdges(box, {{0, 1}}, Vector3d(0, 0, 0)));
    d8test::Check(zero.faces.size() == 7 && Near(sq27::TotalAreaOf(zero), 24.0, 1e-9), "a zero offset adds a quad with no area");
  }
  {
    const FaceMesh none = FaceMeshFromMesh(ExtrudeMeshEdges(box, {}, Vector3d(0, 0, 1)));
    d8test::Check(none.faces == bf.faces && none.vertices.size() == 8, "an empty edge list changes nothing");
    d8test::Check(Throws([&] { ExtrudeMeshEdges(box, {{0, 7}}, Vector3d(0, 0, 1)); }) && Throws([&] { ExtrudeMeshEdges(box, {{0, 1}, {1, 6}}, Vector3d(0, 0, 1)); }), "an edge that is not in the mesh (the diagonal 0-7, or 1-6) is refused");
  }
}
