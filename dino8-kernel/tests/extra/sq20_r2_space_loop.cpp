// SQ20 repair squad r2: extra assertions for D8-BLENDER-MESH-0151 (space the vertices of an edge loop evenly by arc length). Oracle: a reference walker written here from the
// definition: the polyline through the loop vertices (closed: with the closing segment) has total length L; vertex i of an open chain of n vertices goes to arc length i L / (n - 1),
// of a closed loop to i L / n, and the point at arc length s is found by walking the segments. The loops here are SMALL (total length below 1: a length threshold of one unit
// would wrongly treat them as zero length) and one has a zero-length segment (two vertices at the same place). A loop of total length 0 and a loop of two vertices stay as they are.
#include <cmath>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_sq17.h"
#include "test_registry.h"

namespace {
using dino8::kernel::Mesh;
using dino8::kernel::SpaceEdgeLoopEvenly;
struct P3 { double x, y, z; };

Mesh MeshOf(const std::vector<P3>& pts) {
  Mesh m;
  for (const P3& p : pts) m.raw().m_V.Append(ON_3fPoint(static_cast<float>(p.x), static_cast<float>(p.y), static_cast<float>(p.z)));
  return m;
}
double Dist(const P3& a, const P3& b) { return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z)); }
// the vertex positions after spacing, by walking the polyline (reference)
std::vector<P3> Reference(const std::vector<P3>& pts, bool closed) {
  const size_t n = pts.size();
  const size_t segs = closed ? n : n - 1;
  std::vector<double> cum(segs + 1, 0.0);
  for (size_t i = 0; i < segs; ++i) cum[i + 1] = cum[i] + Dist(pts[i], pts[(i + 1) % n]);
  std::vector<P3> out = pts;
  for (size_t i = 1; i < (closed ? n : n - 1); ++i) {
    const double s = cum[segs] * static_cast<double>(i) / static_cast<double>(closed ? n : n - 1);
    size_t k = 0;
    while (k + 1 < segs && cum[k + 1] <= s) ++k;
    const double len = cum[k + 1] - cum[k], t = len > 0 ? (s - cum[k]) / len : 0.0;
    const P3 a = pts[k], b = pts[(k + 1) % n];
    out[i] = {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t};
  }
  return out;
}
bool Matches(const Mesh& m, const std::vector<P3>& want, double tol) {
  for (size_t i = 0; i < want.size(); ++i) {
    const ON_3fPoint p = m.raw().m_V[static_cast<int>(i)];
    if (std::fabs(p.x - want[i].x) > tol || std::fabs(p.y - want[i].y) > tol || std::fabs(p.z - want[i].z) > tol) return false;
  }
  return true;
}
}  // namespace

D8_EXTRA_TEST(Sq20R2SpaceEdgeLoopHandlesLoopsShorterThanOneUnit) {
  // open chain of total length 0.5 on the x axis: 0, 0.1, 0.5 -> middle vertex at 0.25
  {
    const std::vector<P3> pts = {{0, 0, 0}, {0.1, 0, 0}, {0.5, 0, 0}};
    const Mesh r = SpaceEdgeLoopEvenly(MeshOf(pts), {0, 1, 2}, false);
    d8test::Check(Matches(r, Reference(pts, false), 1e-6) && std::fabs(r.raw().m_V[1].x - 0.25f) < 1e-6f, "open chain 0, 0.1, 0.5 (length 0.5) puts the middle vertex at 0.25");
  }
  // open bent chain of total length 0.9: (0,0,0) (0.2,0,0) (0.2,0.1,0) (0.2,0.1,0.3) (0.5,0.1,0.3)... checked against the reference walker
  {
    const std::vector<P3> pts = {{0, 0, 0}, {0.2, 0, 0}, {0.2, 0.1, 0}, {0.2, 0.1, 0.3}, {0.5, 0.1, 0.3}};
    const Mesh r = SpaceEdgeLoopEvenly(MeshOf(pts), {0, 1, 2, 3, 4}, false);
    d8test::Check(Matches(r, Reference(pts, false), 1e-6), "a bent 3D chain of total length 0.9 follows the reference walker");
    const Mesh h = SpaceEdgeLoopEvenly(MeshOf(pts), {0, 1, 2, 3, 4}, false, 0.5);
    std::vector<P3> half = pts, full = Reference(pts, false);
    for (size_t i = 1; i + 1 < pts.size(); ++i) half[i] = {(pts[i].x + full[i].x) / 2, (pts[i].y + full[i].y) / 2, (pts[i].z + full[i].z) / 2};
    d8test::Check(Matches(h, half, 1e-6), "factor 0.5 moves each inner vertex half way to its even position (small chain)");
  }
  // closed triangle of perimeter about 0.52, vertex ids in loop order
  {
    const std::vector<P3> pts = {{0, 0, 0}, {0.1, 0, 0}, {0.1, 0.2, 0}};
    const Mesh r = SpaceEdgeLoopEvenly(MeshOf(pts), {0, 1, 2}, true);
    d8test::Check(Matches(r, Reference(pts, true), 1e-6), "closed small triangle (perimeter 0.52) spaces its vertices at thirds of the perimeter, closing segment included");
  }
  // a zero-length segment in the middle (two vertices at the same place) of a chain of length 0.6: reference positions
  {
    const std::vector<P3> pts = {{0, 0, 0}, {0.2, 0, 0}, {0.2, 0, 0}, {0.6, 0, 0}};
    const Mesh r = SpaceEdgeLoopEvenly(MeshOf(pts), {0, 1, 2, 3}, false);
    d8test::Check(Matches(r, Reference(pts, false), 1e-6) && std::fabs(r.raw().m_V[1].x - 0.2f) < 1e-6f && std::fabs(r.raw().m_V[2].x - 0.4f) < 1e-6f, "chain with a doubled vertex (0, 0.2, 0.2, 0.6) is spaced to 0, 0.2, 0.4, 0.6");
  }
  // zero total length and two-vertex loops stay as they are
  {
    const std::vector<P3> same = {{1, 2, 3}, {1, 2, 3}, {1, 2, 3}};
    const Mesh r = SpaceEdgeLoopEvenly(MeshOf(same), {0, 1, 2}, false);
    d8test::Check(Matches(r, same, 1e-6), "a loop of zero length stays as it is");
    const std::vector<P3> two = {{0, 0, 0}, {0.3, 0.4, 0}};
    d8test::Check(Matches(SpaceEdgeLoopEvenly(MeshOf(two), {0, 1}, false), two, 1e-6) && Matches(SpaceEdgeLoopEvenly(MeshOf(two), {0, 1}, true), two, 1e-6), "a loop of two vertices stays as it is, open or closed");
  }
}
