// SQ22 r4 repair of D8-BLENDER-SPLIT-0111 (Delete Edge Loop). The fixtures are flat strips drawn here from coordinates, so the expected
// numbers are plane geometry only.
//  Strip:  D(0,1) E(1,1) F(2,1) over A(0,0) B(1,0) C(2,0), quads [A B E D] and [B C F E] (counter-clockwise), area 2.
//  The loop through the interior edge B-E is the two-vertex open loop; deleting it merges both quads into the hexagon A B C F E D in which
//  B (between A and C on y = 0) and E (between D and F on y = 1) lie on straight lines, so neither is a corner of the merged face.
//  Expected: the merged face is the rectangle A C F D of area 2 and corners 4 (V 4 for a lone strip).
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

// The strip is drawn in the plane through (0.5, 0.5, 0.5) with the unit normal n = (1, 2, 2) / 3, on the orthonormal axes e1 = (2, 1, -2) / 3 and e2 = (-2, 2, -1) / 3
// (e1 . e2 = (-4 + 2 + 2) / 9 = 0, e1 . n = (2 + 2 - 4) / 9 = 0, e2 . n = (-2 + 4 - 2) / 9 = 0, e1 x e2 = n), so that every component of a face normal is non-zero.
Point3d At(double x, double y) {
  return Point3d(0.5 + x * 2.0 / 3 + y * -2.0 / 3, 0.5 + x * 1.0 / 3 + y * 2.0 / 3, 0.5 + x * -2.0 / 3 + y * -1.0 / 3);
}

Mesh Strip() {
  Mesh m;
  const double p[6][2] = {{0, 0}, {1, 0}, {2, 0}, {0, 1}, {1, 1}, {2, 1}};  // A B C D E F
  for (const auto& q : p) {
    const Point3d w = At(q[0], q[1]);
    m.raw().m_V.Append(ON_3fPoint(float(w.x), float(w.y), float(w.z)));
  }
  AddQuad(m, 0, 1, 4, 3);
  AddQuad(m, 1, 2, 5, 4);
  return m;
}

bool HasVertex2(const Mesh& m, double x, double y) {
  for (int i = 0; i < m.raw().m_V.Count(); ++i)
    if (Vtx(m, i).DistanceTo(At(x, y)) < 1e-5) return true;
  return false;
}

// Every face wound counter-clockwise seen from the tip of n: twice the area of each fan triangle along n is positive (here: sum of the signed areas along n).
bool AllFacesCounterClockwise(const Mesh& m, double* signed_area) {
  const Vector3d n(1.0 / 3, 2.0 / 3, 2.0 / 3);
  bool ok = true;
  double total = 0;
  for (int f = 0; f < m.raw().m_F.Count(); ++f) {
    const std::vector<int> r = Ring(m, f);
    double a = 0;
    for (size_t k = 1; k + 1 < r.size(); ++k) a += 0.5 * (ON_CrossProduct(Vtx(m, r[k]) - Vtx(m, r[0]), Vtx(m, r[k + 1]) - Vtx(m, r[0])) * n);
    ok = ok && a > 1e-9;
    total += a;
  }
  if (signed_area) *signed_area = total;
  return ok;
}

// number of vertices that some face names
int UsedVertices(const Mesh& m) {
  std::set<int> used;
  for (int f = 0; f < m.raw().m_F.Count(); ++f)
    for (int v : Ring(m, f)) used.insert(v);
  return static_cast<int>(used.size());
}

}  // namespace

// (1) Plain strip: the open loop B-E merges the two quads into the rectangle A C F D: both loop vertices are on straight lines and are dropped, so the
// result has 4 vertices, one quad of area 2, and no vertex at (1, 0) or (1, 1) any more (the outer corners stay).
// (2) The same strip with a flat sliver triangle [B A C] (A, B, C collinear, area 0) glued to the bottom: dropping B from the sliver leaves two corners, which is no
// face, so the sliver disappears and the output is again the rectangle (1 face, 4 corners, area 2).
// (3) The same strip with a triangle [B A P] below A-B and a triangle [C B P2] below B-C: B now has the five neighbours A, C, E, P, P2, so the loop through
// B-E stops at B (the open two-vertex loop [B, E]); B stays, and E, still between D and F on y = 1, is dropped: V 7 (A B C D F P P2), the faces cover
// area 2 (pentagon A B C F D) + 0.25 + 0.25 = 2.5, and no vertex stays at E = (1, 1).
D8_EXTRA_TEST(Sq22R4MeshDeleteEdgeLoopDropsStraightVerticesAndSlivers) {
  {
    const Mesh m = Strip();
    d8test::Check(Near(TotalArea(m), 2.0, 1e-6), "fixture strip: area 2");
    const MeshEdgeLoop loop = EdgeLoopThrough(m, 1, 4);
    d8test::Check(!loop.closed && loop.vertices.size() == 2, "the loop through the interior edge B-E is the open two-vertex loop");
    const Mesh out = DeleteEdgeLoop(m, 1, 4);
    d8test::Check(out.raw().m_F.Count() == 1 && CornerCount(out.raw().m_F[0]) == 4 && UsedVertices(out) == 4, "plain strip: one quad with 4 corners remains");
    d8test::Check(Near(TotalArea(out), 2.0, 1e-5), "plain strip: area 2 unchanged");
    double signed_plain = 0;
    d8test::Check(AllFacesCounterClockwise(out, &signed_plain) && Near(signed_plain, 2.0, 1e-5), "plain strip: the merged quad keeps the winding (signed area 2 along n)");
    d8test::Check(!HasVertex2(out, 1, 0) && !HasVertex2(out, 1, 1) && HasVertex2(out, 0, 0) && HasVertex2(out, 2, 0) && HasVertex2(out, 2, 1) && HasVertex2(out, 0, 1),
                  "plain strip: B and E are gone, the four outer corners remain");
    // the same loop started from the other end gives the same answer
    const Mesh out2 = DeleteEdgeLoop(m, 4, 1);
    d8test::Check(out2.raw().m_F.Count() == 1 && UsedVertices(out2) == 4 && !HasVertex2(out2, 1, 0) && !HasVertex2(out2, 1, 1), "plain strip from E to B: same rectangle");
  }
  {
    Mesh m = Strip();
    AddTri(m, 1, 0, 2);  // [B A C], collinear, winds B->A and C->B against the quads' A->B and B->C
    const Mesh out = DeleteEdgeLoop(m, 1, 4);
    d8test::Check(out.raw().m_F.Count() == 1, "sliver strip: the two-corner remnant of the sliver is not a face (1 face remains)");
    bool all_ok = true;
    for (int f = 0; f < out.raw().m_F.Count(); ++f) {
      const std::vector<int> r = Ring(out, f);
      all_ok = all_ok && r.size() >= 3;
    }
    d8test::Check(all_ok && UsedVertices(out) == 4 && Near(TotalArea(out), 2.0, 1e-5), "sliver strip: every face has at least 3 corners, 4 vertices, area 2");
    d8test::Check(!HasVertex2(out, 1, 0) && !HasVertex2(out, 1, 1), "sliver strip: B and E are gone");
  }
  {
    Mesh m = Strip();
    const Point3d wp = At(0.5, -0.5), wp2 = At(1.5, -0.5);  // plane coordinates, like every other vertex of the strip
    m.raw().m_V.Append(ON_3fPoint(float(wp.x), float(wp.y), float(wp.z)));    // P = 6
    m.raw().m_V.Append(ON_3fPoint(float(wp2.x), float(wp2.y), float(wp2.z)));  // P2 = 7
    AddTri(m, 1, 0, 6);  // [B A P]
    AddTri(m, 2, 1, 7);  // [C B P2]
    d8test::Check(Near(TotalArea(m), 2.5, 1e-6), "fixture with two triangles: area 2.5");
    const MeshEdgeLoop loop = EdgeLoopThrough(m, 1, 4);
    d8test::Check(!loop.closed && loop.vertices.size() == 2 && loop.vertices.front() == 1 && loop.vertices.back() == 4, "the loop stops at the vertex of valence five: [B, E]");
    const Mesh out = DeleteEdgeLoop(m, 1, 4);
    d8test::Check(UsedVertices(out) == 7, "five-neighbour fixture: V 7 (E dropped, B kept)");
    d8test::Check(!HasVertex2(out, 1, 1) && HasVertex2(out, 1, 0) && HasVertex2(out, 0, 0) && HasVertex2(out, 2, 0) && HasVertex2(out, 0, 1) && HasVertex2(out, 2, 1) &&
                      HasVertex2(out, 0.5, -0.5) && HasVertex2(out, 1.5, -0.5),
                  "five-neighbour fixture: E is gone, the other seven vertices remain");
    d8test::Check(Near(TotalArea(out), 2.5, 1e-5), "five-neighbour fixture: area 2.5 unchanged");
    double signed_total = 0;
    d8test::Check(AllFacesCounterClockwise(out, &signed_total) && Near(signed_total, 2.5, 1e-5), "five-neighbour fixture: the triangulated pentagon keeps the winding of the input (every face counter-clockwise seen from n, signed area 2.5)");
    bool corners_ok = true;
    for (int f = 0; f < out.raw().m_F.Count(); ++f) corners_ok = corners_ok && Ring(out, f).size() >= 3;
    d8test::Check(corners_ok, "five-neighbour fixture: every face has at least 3 corners");
  }
}
