// SQ20 repair squad r2: extra assertions for D8-BLENDER-CENSUS-1787 (snap to edge centres) and D8-BLENDER-CENSUS-1788 (snap to the foot of a perpendicular on an edge).
// Oracle (from the row statements, derived before reading the implementation):
//  * the midpoint of an edge between P and Q is (P + Q) / 2 whatever its length: an edge of length 0.6 is not "a zero length edge" (only coincident ends are ignored), so a
//    triangle (0,0), (0.6,0), (0,0.6) has the edge midpoints (0.3, 0), (0.3, 0.3), (0, 0.3), and a cursor 0.01 off one of them hits it at the 3D distance sqrt(0.01^2 + 0.01^2).
//  * a face that lists the same vertex twice in a row (here the triangle 0, 0, 1) has one collapsed edge (0-0) and the real edge 0-1: the collapsed edge is ignored, the real edge
//    is still an edge of the mesh and a candidate (midpoint (2, 0) of the edge from (0,0) to (4,0); the foot of the perpendicular from (2, 1) is (2, 0)).
#include <cmath>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_sq17.h"
#include "sq10_mesh_support.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;
using namespace sq10;

Mesh SmallTriangle() {
  Mesh m;
  m.raw().m_V.Append(ON_3fPoint(0.0f, 0.0f, 0.0f));
  m.raw().m_V.Append(ON_3fPoint(0.6f, 0.0f, 0.0f));
  m.raw().m_V.Append(ON_3fPoint(0.0f, 0.6f, 0.0f));
  AddTri(m, 0, 1, 2);
  return m;
}

// one face (0, 0, 1) with a collapsed first edge; vertices (0,0,0), (4,0,0), (0,4,0) (vertex 2 is not used by the face)
Mesh CollapsedEdgeFace() {
  Mesh m;
  m.raw().m_V.Append(ON_3fPoint(0.0f, 0.0f, 0.0f));
  m.raw().m_V.Append(ON_3fPoint(4.0f, 0.0f, 0.0f));
  m.raw().m_V.Append(ON_3fPoint(0.0f, 4.0f, 0.0f));
  AddTri(m, 0, 0, 1);
  return m;
}

bool At(const Point3d& p, double x, double y, double z, double tol) { return std::fabs(p.x - x) <= tol && std::fabs(p.y - y) <= tol && std::fabs(p.z - z) <= tol; }

}  // namespace

D8_EXTRA_TEST(Sq20R2SnapToEdgeCentresWorksOnEdgesShorterThanOneUnitAndOnFacesWithACollapsedEdge) {
  const Mesh m = SmallTriangle();
  const auto a = SnapToMeshEdgeCentres(m, Point3d(0.31, 0.01, 0), 0.05);
  d8test::Check(a && At(a->point, 0.3, 0, 0, 1e-6) && a->edge == MeshEdgeKey(0, 1) && std::fabs(a->distance - std::sqrt(2e-4)) < 1e-6, "edges of length 0.6 are not ignored: the midpoint (0.3, 0) of edge 0-1 is hit at distance sqrt(2e-4)");
  const auto b = SnapToMeshEdgeCentres(m, Point3d(0.3, 0.31, 0), 0.05);
  d8test::Check(b && At(b->point, 0.3, 0.3, 0, 1e-6) && b->edge == MeshEdgeKey(1, 2) && std::fabs(b->distance - 0.01) < 1e-6, "the hypotenuse midpoint (0.3, 0.3) of edge 1-2 is hit at distance 0.01");
  const auto c = SnapToMeshEdgeCentres(m, Point3d(0.01, 0.3, 0), 0.05);
  d8test::Check(c && At(c->point, 0, 0.3, 0, 1e-6) && c->edge == MeshEdgeKey(0, 2), "the midpoint (0, 0.3) of edge 0-2 is hit");
  d8test::Check(!SnapToMeshEdgeCentres(m, Point3d(0.3, 0.1, 0), 0.05), "a cursor 0.1 from the nearest midpoint finds none at radius 0.05");
  const Mesh d = CollapsedEdgeFace();
  const auto e = SnapToMeshEdgeCentres(d, Point3d(2.05, 0.05, 0), 0.2);
  d8test::Check(e && At(e->point, 2, 0, 0, 1e-9) && e->edge == MeshEdgeKey(0, 1) && std::fabs(e->distance - std::sqrt(0.005)) < 1e-9, "a face (0, 0, 1) still offers its real edge 0-1: the midpoint (2, 0) is hit at distance sqrt(0.005)");
  d8test::Check(!SnapToMeshEdgeCentres(d, Point3d(0, 0, 0), 0.5), "the collapsed edge 0-0 has no midpoint candidate: nothing within 0.5 of (0, 0)");
}

D8_EXTRA_TEST(Sq20R2SnapToEdgePerpendicularWorksOnSmallEdgesAndOnFacesWithACollapsedEdge) {
  const Mesh m = SmallTriangle();
  // from (0.2, 0.3) the foot on edge 0-1 (y = 0) is (0.2, 0), parameter 1/3 inside the edge; on edge 0-2 (x = 0) it is (0, 0.3)
  const auto a = SnapToMeshEdgePerpendicular(m, Point3d(0.2, 0.3, 0), Point3d(0.2, 0.02, 0), 0.05);
  d8test::Check(a && At(a->point, 0.2, 0, 0, 1e-6) && a->edge == MeshEdgeKey(0, 1) && std::fabs(a->distance - 0.02) < 1e-6, "from (0.2, 0.3) the foot (0.2, 0) on edge 0-1 (length 0.6) is hit at distance 0.02");
  const auto b = SnapToMeshEdgePerpendicular(m, Point3d(0.2, 0.3, 0), Point3d(0.02, 0.3, 0), 0.05);
  d8test::Check(b && At(b->point, 0, 0.3, 0, 1e-6) && b->edge == MeshEdgeKey(0, 2), "the foot (0, 0.3) on edge 0-2 is hit");
  const Mesh d = CollapsedEdgeFace();
  const auto e = SnapToMeshEdgePerpendicular(d, Point3d(2, 1, 0), Point3d(2, 0.05, 0), 0.1);
  d8test::Check(e && At(e->point, 2, 0, 0, 1e-9) && e->edge == MeshEdgeKey(0, 1) && std::fabs(e->distance - 0.05) < 1e-9, "a face (0, 0, 1) still offers its real edge 0-1: the foot (2, 0) from (2, 1) is hit at distance 0.05");
  d8test::Check(!SnapToMeshEdgePerpendicular(d, Point3d(-1, 1, 0), Point3d(-1, 0, 0), 0.5), "from (-1, 1) the foot (-1, 0) lies outside the edge 0-1 (parameter -0.25): not a candidate");
}
