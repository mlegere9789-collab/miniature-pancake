// SQ15 mesh squad: Delete Edge Loop on a CLOSED loop (D8-BLENDER-SPLIT-0111, narrowed). The fixture is an open prism tube: S side quads per ring of
// R rings, ring k at height k * h, built here from its own formulas. For such a tube the closed forms are:
//  * V = S R, E = S R (ring edges) + S (R - 1) (vertical edges), F = S (R - 1), Euler characteristic V - E + F = 0 (a cylinder), two boundary loops;
//  * deleting the interior ring k removes its S vertices, its S ring edges, and joins the quad rows k - 1 and k into one row of S quads whose two
//    rectangles are coplanar, so the area (S * w * (R - 1) h with w = 2 sin(pi / S) r) and both outer boundary rings stay exactly as they were.
#include <algorithm>
#include <cmath>
#include <set>
#include <stdexcept>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_edit.h"
#include "sq10_mesh_support.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;
using namespace sq10;

// Tube: ring k vertex i has id k * s + i at (r cos(2 pi i / s), r sin(2 pi i / s), k h); quad (k, i) is ring k i, ring k i + 1, ring k + 1 i + 1,
// ring k + 1 i (outward).
Mesh Tube(int s, int rings, double r, double h) {
  Mesh m;
  for (int k = 0; k < rings; ++k)
    for (int i = 0; i < s; ++i) m.raw().m_V.Append(ON_3fPoint(float(r * std::cos(2 * kPi * i / s)), float(r * std::sin(2 * kPi * i / s)), float(k * h)));
  for (int k = 0; k + 1 < rings; ++k)
    for (int i = 0; i < s; ++i) AddQuad(m, k * s + i, k * s + (i + 1) % s, (k + 1) * s + (i + 1) % s, (k + 1) * s + i);
  return m;
}

int BoundaryEdges(const Mesh& m) {
  int n = 0;
  for (const auto& kv : EdgeUses(m)) n += (kv.second.forward + kv.second.backward == 1) ? 1 : 0;
  return n;
}

double BoundaryLength(const Mesh& m) {
  double len = 0;
  for (const auto& kv : EdgeUses(m))
    if (kv.second.forward + kv.second.backward == 1) len += Vtx(m, kv.first.first).DistanceTo(Vtx(m, kv.first.second));
  return len;
}

bool HasVertexAt(const Mesh& m, double x, double y, double z) {
  for (int i = 0; i < m.raw().m_V.Count(); ++i)
    if (Vtx(m, i).DistanceTo(Point3d(x, y, z)) < 1e-5) return true;
  return false;
}

}  // namespace

// Clause list: (1) the closed ring through an interior ring edge of a tube is deleted: V - S, E - 2 S, F - S, Euler 0, every remaining face a quad, still a
// consistently wound tube with the same two boundary loops; (2) the area and the vertex rings of the two ends are unchanged, the ring's own vertices are
// gone, and the merged quads span the ring's two neighbours; (3) the answer does not depend on which edge of the ring starts the walk, including the edge
// that closes the ring (last vertex to first); (4) with five rings deleting one interior ring leaves the other interior rings alone; (5) a loop walk on the
// ring reports closed and visits all S vertices once; (6) an edge that is not in the mesh is refused with std::invalid_argument; (7) the walk: an open column found from any of its edges, the boundary ring followed edge by edge (closed, deleting it changes nothing), a stop where the continuation is not unique; (8) the interior row and column loops of a 5 x 5 grid; (9) negative control: the open vertical loop of the tube keeps all 32 vertices.
D8_EXTRA_TEST(Sq15MeshDeleteEdgeLoopRemovesAClosedRing) {
  for (const int s : {8, 6}) {
    const double r = 2.0, h = 0.75;
    const int rings = 4;
    const Mesh tube = Tube(s, rings, r, h);
    const double w = 2.0 * r * std::sin(kPi / s), area = s * w * (rings - 1) * h;
    const Counts c0 = CountsOf(tube);
    d8test::Check(c0.v == s * rings && c0.e == s * rings + s * (rings - 1) && c0.f == s * (rings - 1) && c0.Euler() == 0 && Near(TotalArea(tube), area, 1e-4),
                  W("fixture tube S = %.0f: V S R, E S R + S (R - 1), F S (R - 1), Euler 0, area closed form (area %.4f)", s, TotalArea(tube)));
    // The ring k = 1: start from the edge (1,i)-(1,i+1) for i = 0, 3 and the closing edge (1,s-1)-(1,0).
    const int starts[3][2] = {{1 * s + 0, 1 * s + 1}, {1 * s + 3, 1 * s + 4}, {1 * s + s - 1, 1 * s + 0}};
    for (const auto& st : starts) {
      const MeshEdgeLoop loop = EdgeLoopThrough(tube, st[0], st[1]);
      std::set<int> seen(loop.vertices.begin(), loop.vertices.end());
      bool ring_ok = loop.closed && static_cast<int>(loop.vertices.size()) == s && static_cast<int>(seen.size()) == s;
      for (int v : loop.vertices) ring_ok = ring_ok && v >= s && v < 2 * s;
      d8test::Check(ring_ok, W("ring loop from edge %.0f-%.0f: closed, S distinct vertices, all of ring 1", st[0], st[1]));
      const Mesh out = DeleteEdgeLoop(tube, st[0], st[1]);
      const Counts c = CountsOf(out);
      bool quads = out.raw().m_F.Count() == s * (rings - 2);
      for (int f = 0; quads && f < out.raw().m_F.Count(); ++f) quads = out.raw().m_F[f].IsQuad();
      d8test::Check(c.v == s * (rings - 1) && c.e == c0.e - 2 * s && c.f == c0.f - s && c.Euler() == 0 && quads,
                    W("delete ring from edge %.0f-%.0f: V - S, E - 2 S, F - S, all quads (got V %.0f)", st[0], 0 + st[1], c.v));
      d8test::Check(Consistent(out) && BoundaryEdges(out) == 2 * s && NakedLoopCount(out) == 2, "the result is a consistently wound tube with the same two boundary rings");
      d8test::Check(Near(TotalArea(out), area, 1e-4), W("the area is unchanged (%.5f against %.5f)", TotalArea(out), area));
      bool ends = true, gone = true;
      for (int i = 0; i < s; ++i) {
        const double x = r * std::cos(2 * kPi * i / s), y = r * std::sin(2 * kPi * i / s);
        ends = ends && HasVertexAt(out, x, y, 0.0) && HasVertexAt(out, x, y, 2 * h) && HasVertexAt(out, x, y, 3 * h);
        gone = gone && !HasVertexAt(out, x, y, h);
      }
      d8test::Check(ends && gone, "ring 0, ring 2 and ring 3 vertices remain, ring 1 vertices are gone");
      // merged quads: every quad spans z 0 .. 2 h or 2 h .. 3 h (the rows are [0, 2h] and [2h, 3h]).
      int tall = 0, short_rows = 0;
      for (int f = 0; f < out.raw().m_F.Count(); ++f) {
        double zmin = 1e9, zmax = -1e9;
        for (int v : Ring(out, f)) {
          zmin = std::min(zmin, Vtx(out, v).z);
          zmax = std::max(zmax, Vtx(out, v).z);
        }
        if (Near(zmin, 0.0, 1e-5) && Near(zmax, 2 * h, 1e-5)) ++tall;
        if (Near(zmin, 2 * h, 1e-5) && Near(zmax, 3 * h, 1e-5)) ++short_rows;
      }
      d8test::Check(tall == s && short_rows == s, W("S merged quads span ring 0 to ring 2 and S quads stay between rings 2 and 3 (got %.0f and %.0f)", tall, short_rows));
    }
  }
  // (4) five rings: delete ring 2 (the middle one); rings 1 and 3 stay.
  {
    const int s = 6, rings = 5;
    const Mesh tube = Tube(s, rings, 1.0, 1.0);
    const Mesh out = DeleteEdgeLoop(tube, 2 * s + 1, 2 * s + 2);
    const Counts c = CountsOf(out);
    d8test::Check(c.v == s * 4 && c.f == s * 3 && c.e == s * 4 + s * 3 && c.Euler() == 0, "five rings, middle one deleted: V 24, F 18, E 24 + 18, Euler 0");
    bool keep = true, drop = true;
    for (int i = 0; i < s; ++i) {
      const double x = std::cos(2 * kPi * i / s), y = std::sin(2 * kPi * i / s);
      keep = keep && HasVertexAt(out, x, y, 0.0) && HasVertexAt(out, x, y, 1.0) && HasVertexAt(out, x, y, 3.0) && HasVertexAt(out, x, y, 4.0);
      drop = drop && !HasVertexAt(out, x, y, 2.0);
    }
    d8test::Check(keep && drop, "five rings: rings 0, 1, 3, 4 remain and ring 2 is gone");
  }
  // (6) refusals.
  {
    const Mesh tube = Tube(8, 4, 1.0, 1.0);
    bool refused = false;
    try {
      DeleteEdgeLoop(tube, 0, 2);  // vertices 0 and 2 of the same ring are not joined by an edge
    } catch (const std::invalid_argument&) {
      refused = true;
    }
    bool refused2 = false;
    try {
      EdgeLoopThrough(tube, 0, 99);
    } catch (const std::invalid_argument&) {
      refused2 = true;
    }
    d8test::Check(refused && refused2, "an edge that is not in the mesh is refused by DeleteEdgeLoop and by EdgeLoopThrough");
  }
  // (7) the walk. A vertex with four edges continues along the edge that shares no face with the incoming one; along a boundary it follows the next boundary edge; where
  // no single such edge exists it stops.
  {
    const Mesh tube = Tube(8, 4, 1.0, 1.0);
    // the column through vertex 0 (ids 0, 8, 16, 24), started from its middle edge, is found in both directions.
    const MeshEdgeLoop mid = EdgeLoopThrough(tube, 8, 16);
    const std::vector<int> col = {0, 8, 16, 24}, rev = {24, 16, 8, 0};
    d8test::Check(!mid.closed && (mid.vertices == col || mid.vertices == rev), "the column through vertex 0 started from its middle edge: the open loop 0, 8, 16, 24 (either direction)");
    const MeshEdgeLoop end = EdgeLoopThrough(tube, 0, 8);
    d8test::Check(!end.closed && (end.vertices == col || end.vertices == rev), "the same column started from its first edge");
    // the boundary ring of ring 0: a closed loop of the 8 boundary vertices.
    const MeshEdgeLoop rim = EdgeLoopThrough(tube, 0, 1);
    std::set<int> rimset(rim.vertices.begin(), rim.vertices.end());
    d8test::Check(rim.closed && rim.vertices.size() == 8 && rimset == std::set<int>({0, 1, 2, 3, 4, 5, 6, 7}), "the boundary ring of the tube is a closed loop of its 8 vertices (the walk follows the boundary edges)");
    const Mesh same = DeleteEdgeLoop(tube, 0, 1);
    d8test::Check(CountsOf(same).v == 32 && CountsOf(same).f == 24 && Near(TotalArea(same), TotalArea(tube), 1e-9), "deleting the boundary ring merges nothing (every boundary edge has one face): the tube is unchanged");
    // three triangles around a boundary vertex c of valence four (vertices 0 and 1 are unused points, so that a stray vertex id of 1 would be visible): c = 4 at the origin,
    // a = 2, b = 3, d = 5, e = 6 along y = 1, faces (c a b), (c b d), (c d e). Started on the edge a-c, the walk reaches c and stops there (of the three other edges of c, the
    // one to b shares a face with a-c and the other two, to d and e, do not: no unique continuation); the other way it follows the boundary a, b, d, e and stops at c again.
    Mesh fan;
    const double q[7][3] = {{9, 9, 9}, {8, 8, 8}, {-2, 1, 0}, {-1, 1, 0}, {0, 0, 0}, {1, 1, 0}, {2, 1, 0}};
    for (const auto& p : q) fan.raw().m_V.Append(ON_3fPoint(float(p[0]), float(p[1]), float(p[2])));
    AddTri(fan, 4, 2, 3);
    AddTri(fan, 4, 3, 5);
    AddTri(fan, 4, 5, 6);
    const MeshEdgeLoop stop = EdgeLoopThrough(fan, 2, 4);
    const std::vector<int> want = {6, 5, 3, 2, 4}, wantr = {4, 2, 3, 5, 6};
    d8test::Check(!stop.closed && (stop.vertices == want || stop.vertices == wantr),
                  "boundary vertex of valence four with no unique continuation: the walk stops at it (c) and the other way follows the boundary a, b, d, e: the loop e d b a c");
  }
  // (8) a flat grid: the interior row loop of a 5 x 5 vertex grid (16 quads) through its two boundary end vertices: V 25 - 5, F 12 quads, E 16 + 15, Euler 1, area 16 and the same
  // outer boundary outline (its two straight end vertices go: 14 boundary edges of total length 16); the same for a column.
  for (const bool column : {false, true}) {
    const Mesh grid = FlatSheet(4, 1.0);
    const Mesh out = column ? DeleteEdgeLoop(grid, 2, 7) : DeleteEdgeLoop(grid, 10, 11);
    const Counts c = CountsOf(out);
    bool quads = out.raw().m_F.Count() == 12;
    for (int f = 0; quads && f < out.raw().m_F.Count(); ++f) quads = out.raw().m_F[f].IsQuad();
    d8test::Check(c.v == 20 && c.f == 12 && c.e == 31 && c.Euler() == 1 && quads && Near(TotalArea(out), 16.0, 1e-9) && BoundaryEdges(out) == 14 && Near(BoundaryLength(out), 16.0, 1e-9) && Consistent(out),
                  column ? "5 x 5 grid, interior column loop deleted: V 20, F 12 quads, E 31, Euler 1, area 16, boundary of 14 edges (the 2 straight end vertices go) still of length 16" : "5 x 5 grid, interior row loop deleted: V 20, F 12 quads, E 31, Euler 1, area 16, boundary of 14 edges (the 2 straight end vertices go) still of length 16");
  }
  // (9) the vertical loop on a tube is an open loop through non-straight vertices: deleting it keeps all 32 vertices and drops its 3 edges.
  {
    const Mesh tube = Tube(8, 4, 1.0, 1.0);
    const Mesh del = DeleteEdgeLoop(tube, 3, 11);
    const auto uses = EdgeUses(del);
    const bool no_loop_edges = uses.count({3, 11}) == 0 && uses.count({11, 19}) == 0 && uses.count({19, 27}) == 0;
    d8test::Check(no_loop_edges && CountsOf(del).v == 32, "deleting the open vertical loop removes its 3 edges and keeps all 32 vertices (the corners are not straight)");
  }
}
