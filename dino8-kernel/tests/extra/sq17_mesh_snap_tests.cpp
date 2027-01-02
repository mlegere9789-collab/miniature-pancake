// SQ17 mesh squad: snapping to mesh edge centres, to the foot of a perpendicular on a mesh edge, and to an increment relative to the start of a move.
// Fixture and expected values are worked out by hand on a sheet of two 2 x 2 quads.
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_sq17.h"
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

// vertices 0..5 = (0,0), (2,0), (4,0), (0,2), (2,2), (4,2); quads (0,1,4,3) and (1,2,5,4)
Mesh TwoQuads() {
  Mesh m;
  const double p[6][2] = {{0, 0}, {2, 0}, {4, 0}, {0, 2}, {2, 2}, {4, 2}};
  for (const auto& q : p) m.raw().m_V.Append(ON_3fPoint(float(q[0]), float(q[1]), 0.0f));
  AddQuad(m, 0, 1, 4, 3);
  AddQuad(m, 1, 2, 5, 4);
  return m;
}

bool At(const Point3d& p, double x, double y, double z) { return std::abs(p.x - x) <= 1e-9 && std::abs(p.y - y) <= 1e-9 && std::abs(p.z - z) <= 1e-9; }

}  // namespace

// Clause list for Snap to Edge Center: (1) the candidates are the midpoints of the edges: 0-1 (1,0), 1-2 (3,0), 0-3 (0,1), 1-4 (2,1), 2-5 (4,1), 3-4 (1,2), 4-5 (3,2);
// (2) the nearest midpoint within the radius is hit, with the edge it belongs to and the 3D distance to it; (3) a distance exactly at the radius is a hit and just
// beyond it is not; (4) a tie goes to the lower edge (smaller index first); (5) a negative or NaN radius hits nothing, radius 0 hits a cursor exactly on a midpoint;
// (6) triangles contribute their three edges; (7) a mesh without faces and a degenerate edge give no hit; (8) a cursor that is not finite is refused.
D8_EXTRA_TEST(Sq17SnapToMeshEdgeCentresHitsTheNearestMidpoint) {
  const Mesh m = TwoQuads();
  {
    const auto h = SnapToMeshEdgeCentres(m, Point3d(1.2, 0.1, 0), 0.3);
    d8test::Check(h && At(h->point, 1, 0, 0) && h->edge == MeshEdgeKey(0, 1) && std::abs(h->distance - std::sqrt(0.05)) < 1e-9, "cursor (1.2, 0.1): the midpoint (1, 0) of edge 0-1 at distance sqrt(0.05)");
    d8test::Check(!SnapToMeshEdgeCentres(m, Point3d(1.2, 0.1, 0), 0.2), "radius 0.2 is below the distance 0.2236: no hit");
    const auto far = SnapToMeshEdgeCentres(m, Point3d(3.9, 1.1, 0), 0.2);
    d8test::Check(far && At(far->point, 4, 1, 0) && far->edge == MeshEdgeKey(2, 5), "cursor (3.9, 1.1): the midpoint (4, 1) of edge 2-5");
    const auto top = SnapToMeshEdgeCentres(m, Point3d(3, 2.4, 0), 1.0);
    d8test::Check(top && At(top->point, 3, 2, 0) && top->edge == MeshEdgeKey(4, 5), "cursor (3, 2.4): the midpoint (3, 2) of edge 4-5");
  }
  {
    const auto edge = SnapToMeshEdgeCentres(m, Point3d(1, 0.5, 0), 0.5);
    d8test::Check(edge && std::abs(edge->distance - 0.5) < 1e-12, "a midpoint exactly at the radius is a hit (cursor (1, 0.5), radius 0.5)");
    d8test::Check(!SnapToMeshEdgeCentres(m, Point3d(1, 0.5, 0), 0.4999), "radius 0.4999: no hit");
    const auto z = SnapToMeshEdgeCentres(m, Point3d(1, 0, 0.4), 0.5);
    d8test::Check(z && At(z->point, 1, 0, 0) && std::abs(z->distance - 0.4) < 1e-12, "the distance is 3D: cursor (1, 0, 0.4) is 0.4 from (1, 0, 0)");
    d8test::Check(!SnapToMeshEdgeCentres(m, Point3d(1, 0, 0.6), 0.5), "cursor (1, 0, 0.6) is 0.6 away: no hit at radius 0.5");
  }
  {
    // (2,0) is 1 from (1,0), (3,0) and (2,1): the lowest edge key (0,1) wins
    const auto t = SnapToMeshEdgeCentres(m, Point3d(2, 0, 0), 1.0);
    d8test::Check(t && t->edge == MeshEdgeKey(0, 1) && At(t->point, 1, 0, 0), "a three-way tie at (2, 0) goes to edge 0-1");
    // (3, 1): 1 from (3,0), (2,1), (4,1) and (3,2): edges 1-2, 1-4, 2-5, 4-5 -> 1-2
    const auto u = SnapToMeshEdgeCentres(m, Point3d(3, 1, 0), 1.0);
    d8test::Check(u && u->edge == MeshEdgeKey(1, 2) && At(u->point, 3, 0, 0), "a four-way tie at (3, 1) goes to edge 1-2");
  }
  {
    const auto r0 = SnapToMeshEdgeCentres(m, Point3d(0, 1, 0), 0.0);
    d8test::Check(r0 && r0->distance == 0.0 && r0->edge == MeshEdgeKey(0, 3), "radius 0 hits a cursor exactly on the midpoint (0, 1) of edge 0-3");
    d8test::Check(!SnapToMeshEdgeCentres(m, Point3d(0, 1, 0), -1.0) && !SnapToMeshEdgeCentres(m, Point3d(0, 1, 0), std::nan("")), "a negative or NaN radius hits nothing, even on a midpoint");
  }
  {
    Mesh t;
    t.raw().m_V.Append(ON_3fPoint(0, 0, 0));
    t.raw().m_V.Append(ON_3fPoint(4, 0, 0));
    t.raw().m_V.Append(ON_3fPoint(0, 4, 0));
    AddTri(t, 0, 1, 2);
    const auto h = SnapToMeshEdgeCentres(t, Point3d(2.1, 2.1, 0), 0.5);
    d8test::Check(h && At(h->point, 2, 2, 0) && h->edge == MeshEdgeKey(1, 2), "a triangle: the hypotenuse midpoint (2, 2) of edge 1-2");
    // 3D edges: the midpoint of 0-2 is (0,0,2), of 1-2 (2,0,2) and of 0-1 (2,0,0)
    Mesh u;
    u.raw().m_V.Append(ON_3fPoint(0, 0, 0));
    u.raw().m_V.Append(ON_3fPoint(4, 0, 0));
    u.raw().m_V.Append(ON_3fPoint(0, 0, 4));
    AddTri(u, 0, 1, 2);
    const auto kv = SnapToMeshEdgeCentres(u, Point3d(0.1, 0, 2.1), 0.3);
    d8test::Check(kv && At(kv->point, 0, 0, 2) && kv->edge == MeshEdgeKey(0, 2), "a vertical edge: the midpoint (0, 0, 2) of edge 0-2");
    const auto q = SnapToMeshEdgeCentres(u, Point3d(2.1, 0, 1.9), 0.3);
    d8test::Check(q && At(q->point, 2, 0, 2) && q->edge == MeshEdgeKey(1, 2), "a slanted edge: the midpoint (2, 0, 2) of edge 1-2");
    d8test::Check(!SnapToMeshEdgeCentres(Mesh(), Point3d(0, 0, 0), 5.0), "a mesh without faces has no edges");
    Mesh d;
    d.raw().m_V.Append(ON_3fPoint(1, 1, 1));
    d.raw().m_V.Append(ON_3fPoint(1, 1, 1));
    d.raw().m_V.Append(ON_3fPoint(3, 1, 1));
    AddTri(d, 0, 1, 2);
    const auto g = SnapToMeshEdgeCentres(d, Point3d(1, 1, 1), 0.5);
    d8test::Check(!g, "the zero length edge 0-1 would put a midpoint at the cursor (1,1,1); it is ignored and the others are 1 away");
    const auto k = SnapToMeshEdgeCentres(d, Point3d(1, 1, 1), 1.0);
    d8test::Check(k && At(k->point, 2, 1, 1) && k->edge == MeshEdgeKey(0, 2), "the midpoints (2,1,1) of edges 0-2 and 1-2 tie at distance 1: the lower edge 0-2");
  }
  d8test::Check(Throws([&] { SnapToMeshEdgeCentres(m, Point3d(std::nan(""), 0, 0), 1.0); }) && Throws([&] { SnapToMeshEdgeCentres(m, Point3d(0, INFINITY, 0), 1.0); }), "a cursor that is NaN or infinite is refused");
}

// Clause list for Snap to Edge Perpendicular: (1) from the start point, the candidate on an edge is the foot of the perpendicular, kept only when it lies on the
// edge (ends included, no clamping: from (0.5, 3) edges 0-1 and 3-4 have feet (0.5, 0) and (0.5, 2), edge 0-3 has none because its foot (0, 3) is off the edge); (2) the candidate nearest to the cursor within the radius is hit with its edge
// and 3D distance; (3) a foot exactly at an end of an edge is a candidate; (4) with feet on several edges the nearest to the cursor wins and a tie goes to the lower
// edge (from (1,1) the four feet (1,0), (0,1), (2,1), (1,2) are 1 from the cursor (1,1): edge 0-1); (5) the start point may be off the sheet (the foot is the
// projection); (6) radius rules as for the centres; (7) a start or cursor that is not finite is refused.
D8_EXTRA_TEST(Sq17SnapToMeshEdgePerpendicularUsesTheFootOnTheEdge) {
  const Mesh m = TwoQuads();
  {
    const auto h = SnapToMeshEdgePerpendicular(m, Point3d(0.5, 3, 0), Point3d(0.5, 2.1, 0), 0.2);
    d8test::Check(h && At(h->point, 0.5, 2, 0) && h->edge == MeshEdgeKey(3, 4) && std::abs(h->distance - 0.1) < 1e-12, "from (0.5, 3): the foot (0.5, 2) on edge 3-4 is hit near the cursor (0.5, 2.1)");
    const auto low = SnapToMeshEdgePerpendicular(m, Point3d(0.5, 3, 0), Point3d(0.5, 0.1, 0), 0.2);
    d8test::Check(low && At(low->point, 0.5, 0, 0) && low->edge == MeshEdgeKey(0, 1), "from (0.5, 3) the foot (0.5, 0) on edge 0-1 is also a candidate");
    d8test::Check(!SnapToMeshEdgePerpendicular(m, Point3d(0.5, 3, 0), Point3d(0.5, 2.5, 0), 0.2), "the cursor is 0.5 from the foot: no hit at radius 0.2");
    d8test::Check(!SnapToMeshEdgePerpendicular(m, Point3d(0.5, 3, 0), Point3d(0, 3, 0), 0.5), "the foot of (0.5, 3) on the line of edge 0-3 is (0, 3), outside the edge (parameter 1.5): not a candidate");
  }
  {
    const auto e = SnapToMeshEdgePerpendicular(m, Point3d(0, -1, 0), Point3d(0, 0, 0.05), 0.1);
    d8test::Check(e && At(e->point, 0, 0, 0) && e->edge == MeshEdgeKey(0, 1) && std::abs(e->distance - 0.05) < 1e-12, "from (0, -1) the foot on edge 0-1 is its end (0, 0): ends are candidates");
    const auto f = SnapToMeshEdgePerpendicular(m, Point3d(4, 3, 0), Point3d(4, 2, 0), 0.1);
    d8test::Check(f && At(f->point, 4, 2, 0) && f->edge == MeshEdgeKey(4, 5), "from (4, 3) the foot on edge 4-5 is its far end (4, 2); edge 2-5 gives (4, 3), outside");
  }
  {
    const auto n = SnapToMeshEdgePerpendicular(m, Point3d(1, 1, 0), Point3d(1.9, 1.1, 0), 0.5);
    d8test::Check(n && At(n->point, 2, 1, 0) && n->edge == MeshEdgeKey(1, 4) && std::abs(n->distance - std::sqrt(0.02)) < 1e-12, "from (1, 1) with the cursor at (1.9, 1.1): the foot (2, 1) on edge 1-4, distance sqrt(0.02)");
    const auto t = SnapToMeshEdgePerpendicular(m, Point3d(1, 1, 0), Point3d(1, 1, 0), 1.0);
    d8test::Check(t && t->edge == MeshEdgeKey(0, 1) && At(t->point, 1, 0, 0), "four feet at distance 1 from the cursor (1, 1): the lowest edge 0-1 wins");
    const auto z = SnapToMeshEdgePerpendicular(m, Point3d(1, 1, 5), Point3d(1, 0, 0.3), 0.5);
    d8test::Check(z && At(z->point, 1, 0, 0) && std::abs(z->distance - 0.3) < 1e-12, "a start point above the sheet: the foot is its projection (1, 0, 0), distance 0.3 from the cursor");
  }
  {
    d8test::Check(SnapToMeshEdgePerpendicular(m, Point3d(1, 1, 0), Point3d(1, 0, 0), 0.0).has_value(), "radius 0 hits a cursor exactly on a foot");
    d8test::Check(!SnapToMeshEdgePerpendicular(m, Point3d(1, 1, 0), Point3d(1, 0, 0), -0.5) && !SnapToMeshEdgePerpendicular(m, Point3d(1, 1, 0), Point3d(1, 0, 0), std::nan("")), "a negative or NaN radius hits nothing");
    Mesh d;
    d.raw().m_V.Append(ON_3fPoint(1, 1, 0));
    d.raw().m_V.Append(ON_3fPoint(1, 1, 0));
    d.raw().m_V.Append(ON_3fPoint(1, 3, 0));
    AddTri(d, 0, 1, 2);
    const auto g = SnapToMeshEdgePerpendicular(d, Point3d(0, 2, 0), Point3d(1, 2, 0), 0.1);
    d8test::Check(g && At(g->point, 1, 2, 0) && g->edge == MeshEdgeKey(0, 2), "edges 0-2 and 1-2 are the same segment: the foot (1, 2, 0) is found, and the lower edge 0-2 wins the tie (the zero length edge 0-1 has no foot)");
  }
  {
    // 3D edges of the triangle (0,0,0), (4,0,0), (0,0,4), seen from the start point (1, 0, 1): the feet are (1,0,0) on edge 0-1, (0,0,1) on edge 0-2 and (2,0,2) on edge 1-2
    Mesh u;
    u.raw().m_V.Append(ON_3fPoint(0, 0, 0));
    u.raw().m_V.Append(ON_3fPoint(4, 0, 0));
    u.raw().m_V.Append(ON_3fPoint(0, 0, 4));
    AddTri(u, 0, 1, 2);
    const auto a = SnapToMeshEdgePerpendicular(u, Point3d(1, 0, 1), Point3d(0.1, 0, 1.1), 0.3);
    d8test::Check(a && At(a->point, 0, 0, 1) && a->edge == MeshEdgeKey(0, 2), "a vertical edge: the foot (0, 0, 1) on edge 0-2");
    const auto b = SnapToMeshEdgePerpendicular(u, Point3d(1, 0, 1), Point3d(2.1, 0, 1.9), 0.3);
    d8test::Check(b && At(b->point, 2, 0, 2) && b->edge == MeshEdgeKey(1, 2), "a slanted edge: the foot (2, 0, 2) on edge 1-2 (z follows the edge)");
    const auto c = SnapToMeshEdgePerpendicular(u, Point3d(1, 0, 1), Point3d(1.0, 0, 0.2), 0.3);
    d8test::Check(c && At(c->point, 1, 0, 0) && c->edge == MeshEdgeKey(0, 1), "the foot (1, 0, 0) on the edge along x");
  }
  d8test::Check(Throws([&] { SnapToMeshEdgePerpendicular(m, Point3d(std::nan(""), 0, 0), Point3d(0, 0, 0), 1.0); }) && Throws([&] { SnapToMeshEdgePerpendicular(m, Point3d(0, 0, 0), Point3d(0, 0, INFINITY), 1.0); }), "a start or cursor that is not finite is refused");
}

// Clause list for Snap to Increment: (1) the move from the start is rounded per axis to a whole number of steps, relative to the start, not the world grid; (2) half way
// goes to the larger value (also for a negative offset); (3) a point on the start's grid stays; (4) the axes are independent; (5) an increment that is zero, negative
// or not finite and a point that is not finite are refused.
// Hand values: start (1, 2, 3), increment 2: current (4.9, 2, 0) is offset (3.9, 0, -3) = (1.95, 0, -1.5) steps -> (2, 0, -1) steps -> (5, 2, 1).
D8_EXTRA_TEST(Sq17SnapToIncrementRoundsTheMoveFromTheStart) {
  const auto is = [](const Point3d& p, double x, double y, double z) { return std::abs(p.x - x) <= 1e-12 && std::abs(p.y - y) <= 1e-12 && std::abs(p.z - z) <= 1e-12; };
  d8test::Check(is(SnapToIncrement(Point3d(1, 2, 3), Point3d(4.9, 2, 0), 2.0), 5, 2, 1), "start (1,2,3) increment 2: (4.9, 2, 0) -> (5, 2, 1) (-1.5 steps rounds up to -1)");
  d8test::Check(is(SnapToIncrement(Point3d(1, 2, 3), Point3d(4.9, 2, 0), 2.0), 5, 2, 1) && !is(SnapToIncrement(Point3d(1, 2, 3), Point3d(4.9, 2, 0), 2.0), 4, 2, 0), "relative to the start: not the world grid result (4, 2, 0)");
  d8test::Check(is(SnapToIncrement(Point3d(0, 0, 0), Point3d(0.74, -0.74, 0.76), 0.5), 0.5, -0.5, 1.0), "start at the origin, increment 0.5: (0.74, -0.74, 0.76) -> (0.5, -0.5, 1)");
  d8test::Check(is(SnapToIncrement(Point3d(0, 0, 0), Point3d(0.25, 0.75, -0.25), 0.5), 0.5, 1.0, 0.0), "half way goes to the larger value: 0.25 -> 0.5, 0.75 -> 1, -0.25 -> 0");
  d8test::Check(is(SnapToIncrement(Point3d(1, 1, 1), Point3d(1, 1, 1), 3.0), 1, 1, 1) && is(SnapToIncrement(Point3d(1, 1, 1), Point3d(7, -5, 1), 3.0), 7, -5, 1), "no move, and a move of whole steps (6, -6, 0), stay as they are");
  d8test::Check(is(SnapToIncrement(Point3d(-2, 5, 0), Point3d(-2.4, 6.6, 0.1), 1.0), -2, 7, 0), "start (-2, 5, 0), increment 1: the offsets (-0.4, 1.6, 0.1) round to (0, 2, 0)");
  d8test::Check(Throws([&] { SnapToIncrement(Point3d(0, 0, 0), Point3d(1, 1, 1), 0.0); }) && Throws([&] { SnapToIncrement(Point3d(0, 0, 0), Point3d(1, 1, 1), -1.0); }) && Throws([&] { SnapToIncrement(Point3d(0, 0, 0), Point3d(1, 1, 1), std::nan("")); }) &&
                    Throws([&] { SnapToIncrement(Point3d(0, 0, 0), Point3d(1, 1, 1), INFINITY); }) && Throws([&] { SnapToIncrement(Point3d(std::nan(""), 0, 0), Point3d(1, 1, 1), 1.0); }) && Throws([&] { SnapToIncrement(Point3d(0, 0, 0), Point3d(1, INFINITY, 1), 1.0); }),
                "an increment of 0, -1, NaN or infinity, and a start or point that is not finite, are refused");
}
