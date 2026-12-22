// SQ27 mesh squad: Rotate Edge, the flip of the edge shared by two triangles (SwapDiagonal of dino8/kernel/mesh_sq24.h). Expected faces, areas and orientation are worked out by hand on a
// kite of two triangles (0,0), (2,0), (1,1), (1,-1) and on quadrilaterals that cannot be flipped.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>
#include <vector>

#include "dino8/kernel/mesh_sq24.h"
#include "sq27_mesh_support.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel;
using sq27::Euler;
using sq27::Near;
using sq27::P;

// Kite: a = 0 at (0,0), b = 1 at (2,0), c = 2 at (1,1) above the edge a-b, d = 3 at (1,-1) below it; faces (a,b,c) and (b,a,d), both counter-clockwise seen from +z.
FaceMesh Kite(const Point3d& c, const Point3d& d) {
  FaceMesh m;
  m.vertices = {P(0, 0, 0), P(2, 0, 0), c, d};
  m.faces = {{0, 1, 2}, {1, 0, 3}};
  return m;
}

// Twice the signed area of a face in the xy plane (positive = counter-clockwise seen from +z).
double SignedArea2(const FaceMesh& m, const std::vector<int>& f) {
  double s = 0.0;
  for (size_t i = 0; i < f.size(); ++i) {
    const Point3d& p = m.vertices[static_cast<size_t>(f[i])];
    const Point3d& q = m.vertices[static_cast<size_t>(f[(i + 1) % f.size()])];
    s += p.x * q.y - q.x * p.y;
  }
  return s;
}
}  // namespace

// Clause list for Rotate Edge (row D8-BLENDER-MESH-0034): the edge shared by two triangles is flipped to the other diagonal of their quadrilateral. (1) With the triangles (a,b,c) and (b,a,d)
// of the kite a (0,0), b (2,0), c (1,1), d (1,-1) the faces become (a,d,c) in the first slot and (d,b,c) in the second: the edge a-b is gone and c-d is there, the vertices are unchanged, each
// new triangle has area 1 and faces +z, the total area 2 and V - E + F = 1 are unchanged; (2) given the two faces in the other order (1, 0) the new triangles are (b,c,d) in the first
// slot (the face that held (b,a,d)) and (c,a,d) in the second, both still facing +z; (3) flipping twice gives back the edge a-b with the same total area; (4) a quadrilateral that is not
// strictly convex is refused and nothing changes: c (3,1) with d (-5,-1), where the line c-d meets the line a-b outside the segment, and c (3,1) with d (-3,-1), where it runs through a; (5) a
// flip that would repeat an existing edge (a third face on c-d) is refused; (6) the same face twice, a face id outside the mesh (also negative), a face that is not a triangle, two triangles
// that share no edge, two that share only a corner, and two that walk the shared edge the same way are refused.
D8_EXTRA_TEST(Sq27RotateEdgeFlipsTheSharedDiagonalOfTwoTriangles) {
  {
    FaceMesh m = Kite(P(1, 1, 0), P(1, -1, 0));
    const FaceMesh before = m;
    d8test::Check(sq27::EdgeSet(m).count(std::make_pair(0, 1)) == 1 && sq27::EdgeSet(m).count(std::make_pair(2, 3)) == 0 && Euler(m) == 1, "kite: the edge a-b exists, c-d does not, V - E + F = 1");
    d8test::Check(SwapDiagonal(&m, 0, 1), "the kite's diagonal can be flipped");
    d8test::Check(m.faces[0] == std::vector<int>({0, 3, 2}) && m.faces[1] == std::vector<int>({3, 1, 2}), "the faces become (a,d,c) and (d,b,c) in the same two slots");
    d8test::Check(sq27::EdgeSet(m).count(std::make_pair(0, 1)) == 0 && sq27::EdgeSet(m).count(std::make_pair(2, 3)) == 1 && Euler(m) == 1, "the edge a-b is gone, c-d is there, V - E + F is still 1");
    d8test::Check(m.vertices.size() == 4 && Near(m.vertices[2].y, 1.0, 0) && Near(m.vertices[3].y, -1.0, 0) && Near(m.vertices[1].x, 2.0, 0), "the vertices are not moved");
    d8test::Check(Near(SignedArea2(m, m.faces[0]), 2.0, 1e-15) && Near(SignedArea2(m, m.faces[1]), 2.0, 1e-15) && Near(sq27::TotalAreaOf(m), 2.0, 1e-15) && Near(sq27::TotalAreaOf(before), 2.0, 1e-15), "both new triangles have area 1 and face +z; the total area stays 2");
    d8test::Check(SwapDiagonal(&m, 0, 1) && sq27::EdgeSet(m).count(std::make_pair(0, 1)) == 1 && sq27::EdgeSet(m).count(std::make_pair(2, 3)) == 0 && Near(sq27::TotalAreaOf(m), 2.0, 1e-15) && Near(SignedArea2(m, m.faces[0]), 2.0, 1e-15) && Near(SignedArea2(m, m.faces[1]), 2.0, 1e-15),
                  "flipping again brings the edge a-b back with the same area and orientation");
  }
  {
    FaceMesh m = Kite(P(1, 1, 0), P(1, -1, 0));
    d8test::Check(SwapDiagonal(&m, 1, 0), "the faces may be given in either order");
    d8test::Check(m.faces[1] == std::vector<int>({1, 2, 3}) && m.faces[0] == std::vector<int>({2, 0, 3}), "given as (1, 0) the slot of face 1 gets (b,c,d) and the slot of face 0 gets (c,a,d)");
    d8test::Check(Near(SignedArea2(m, m.faces[0]), 2.0, 1e-15) && Near(SignedArea2(m, m.faces[1]), 2.0, 1e-15), "both are still counter-clockwise");
  }
  {
    FaceMesh far_apart = Kite(P(3, 1, 0), P(-5, -1, 0));
    const FaceMesh fb = far_apart;
    d8test::Check(!SwapDiagonal(&far_apart, 0, 1) && far_apart.faces == fb.faces, "c-d meeting the line a-b outside the segment (a concave quadrilateral): refused, unchanged");
    FaceMesh through = Kite(P(3, 1, 0), P(-3, -1, 0));
    const FaceMesh tb = through;
    d8test::Check(!SwapDiagonal(&through, 0, 1) && through.faces == tb.faces, "c-d running through the corner a (not strictly convex): refused, unchanged");
    FaceMesh flat = Kite(P(1, 1, 0), P(1, -1, 0));
    flat.vertices[3] = P(1, 0, 0);
    const FaceMesh fl = flat;
    d8test::Check(!SwapDiagonal(&flat, 0, 1) && flat.faces == fl.faces, "d on the segment a-b (a flat quadrilateral): refused");
  }
  {
    FaceMesh m = Kite(P(1, 1, 0), P(1, -1, 0));
    m.vertices.push_back(P(5, 5, 0));
    m.faces.push_back({3, 2, 4});  // a third face that already uses the edge c-d
    const FaceMesh before = m;
    d8test::Check(!SwapDiagonal(&m, 0, 1) && m.faces == before.faces, "the edge c-d already exists in a third face: refused, unchanged");
  }
  {
    FaceMesh m = Kite(P(1, 1, 0), P(1, -1, 0));
    m.faces.push_back({0, 1, 2, 3});
    m.vertices.push_back(P(4, 4, 0));
    m.vertices.push_back(P(5, 4, 0));
    m.vertices.push_back(P(4, 5, 0));
    m.faces.push_back({4, 5, 6});
    m.faces.push_back({0, 1, 3});  // walks a -> b like face 0
    const FaceMesh before = m;
    d8test::Check(!SwapDiagonal(&m, 0, 0) && !SwapDiagonal(&m, 0, 9) && !SwapDiagonal(&m, -1, 1) && !SwapDiagonal(&m, 0, -1) && !SwapDiagonal(&m, 9, 1), "the same face twice, or a face id outside the mesh: refused");
    d8test::Check(!SwapDiagonal(&m, 0, 2) && !SwapDiagonal(&m, 2, 1), "a face that is not a triangle: refused");
    d8test::Check(!SwapDiagonal(&m, 0, 3), "two triangles that share no vertex: refused");
    d8test::Check(!SwapDiagonal(&m, 0, 4), "two triangles that walk the shared edge a-b the same way: refused");
    FaceMesh corner = Kite(P(1, 1, 0), P(1, -1, 0));
    corner.vertices.push_back(P(1, 3, 0));
    corner.faces.push_back({2, 4, 1});  // meets the face (b,a,d) only at the corner b
    d8test::Check(!SwapDiagonal(&corner, 1, 2), "two triangles that share only a corner: refused");
    d8test::Check(m.faces == before.faces && m.vertices.size() == before.vertices.size(), "every refusal left the mesh unchanged");
  }
}
