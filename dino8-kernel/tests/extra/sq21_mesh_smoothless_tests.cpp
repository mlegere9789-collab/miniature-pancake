// SQ21 mesh squad: lowering the smoothness level of mesh objects by one (D8-AUTOCAD-SOLID3D-0097), LowerMeshSmoothness / SmoothMeshDisplay in mesh_sq21.h.
//
// Oracle: Catmull-Clark on the cube with corners (+-1, +-1, +-1), worked out by hand from the rules (face point = mean of the face corners; edge
// point = mean of the two end points and the two neighbouring face points; vertex point (n edges) = (F + 2 R + (n - 3) P) / n with F the mean of the
// n surrounding face points, R the mean of the n edge midpoints, P the old point):
//   * face points (0, 0, +-1) and permutations: 6 points of norm 1;
//   * edge points: for the edge from (1, 1, 1) to (1, -1, 1), end points sum (2, 0, 2), face points (0, 0, 1) and (1, 0, 0): (3, 0, 3) / 4 = (0.75, 0, 0.75):
//     12 points, of the form (+-0.75, +-0.75, 0) and permutations;
//   * corner (1, 1, 1), n = 3: F = (1/3, 1/3, 1/3), R = mean of the midpoints (1, 1, 0), (1, 0, 1), (0, 1, 1) = (2/3, 2/3, 2/3), P = (1, 1, 1):
//     (F + 2 R + 0) / 3 = (5/3) / 3 = 5/9 on each axis: 8 points (+-5/9, +-5/9, +-5/9).
// So level 1 has 6 + 12 + 8 = 26 vertices and 24 quads; the counts follow V' = V + E + F, E' = 2 E + (sum of face sides), F' = sum of face sides:
// level 0: 8 / 12 / 6; level 1: 26 / 48 / 24; level 2: 98 / 192 / 96.
#include <cmath>
#include <set>
#include <stdexcept>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_sq21.h"
#include "sq10_mesh_support.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;

SmoothMeshObject Cube(int level, bool refined = false) {
  SmoothMeshObject o;
  o.cage = sq10::QuadBox(-1, -1, -1, 1, 1, 1);
  o.level = level;
  o.refined = refined;
  return o;
}

// is there a vertex within 1e-5 of (x, y, z)?
bool Has(const Mesh& m, double x, double y, double z) {
  for (int i = 0; i < m.raw().m_V.Count(); ++i) {
    const ON_3fPoint& p = m.raw().m_V[i];
    if (std::fabs(p.x - x) < 1e-5 && std::fabs(p.y - y) < 1e-5 && std::fabs(p.z - z) < 1e-5) return true;
  }
  return false;
}

}  // namespace

D8_EXTRA_TEST(Sq21MeshSmoothnessLevelDisplaysTheCatmullClarkCube) {
  using namespace sq10;
  const Mesh l0 = SmoothMeshDisplay(Cube(0));
  d8test::Check(CountsOf(l0).v == 8 && CountsOf(l0).f == 6, "level 0 is the cage: 8 vertices, 6 faces");
  const Mesh l1 = SmoothMeshDisplay(Cube(1));
  const Counts c1 = CountsOf(l1);
  d8test::Check(c1.v == 26 && c1.e == 48 && c1.f == 24 && c1.Euler() == 2 && ClosedAndConsistent(l1), "level 1: 26 vertices, 48 edges, 24 quads, closed");
  d8test::Check(Has(l1, 0, 0, 1) && Has(l1, -1, 0, 0) && Has(l1, 0.75, 0.75, 0) && Has(l1, -0.75, 0, 0.75) && Has(l1, 5.0 / 9, 5.0 / 9, 5.0 / 9) && Has(l1, -5.0 / 9, 5.0 / 9, -5.0 / 9), "level 1 holds the hand-computed face, edge and corner points");
  bool no_cage_corner = true;
  for (int i = 0; i < l1.raw().m_V.Count(); ++i) no_cage_corner = no_cage_corner && !(std::fabs(std::fabs(l1.raw().m_V[i].x) - 1.0) < 1e-5 && std::fabs(std::fabs(l1.raw().m_V[i].y) - 1.0) < 1e-5 && std::fabs(std::fabs(l1.raw().m_V[i].z) - 1.0) < 1e-5);
  d8test::Check(no_cage_corner, "the corner points moved inward from (+-1, +-1, +-1)");
  const Mesh l2 = SmoothMeshDisplay(Cube(2));
  const Counts c2 = CountsOf(l2);
  d8test::Check(c2.v == 98 && c2.e == 192 && c2.f == 96 && c2.Euler() == 2, "level 2: 98 vertices, 192 edges, 96 quads");
  d8test::Check(SignedVolume(l2) < SignedVolume(l1) && SignedVolume(l1) < SignedVolume(l0) && SignedVolume(l2) > 0, "the volume shrinks level by level and stays positive");
  const Mesh refined = SmoothMeshDisplay(Cube(2, true));
  d8test::Check(CountsOf(refined).f == 6, "a refined object shows its cage as it is");
  bool threw = false;
  try { (void)SmoothMeshDisplay(Cube(-1)); } catch (const std::invalid_argument&) { threw = true; }
  d8test::Check(threw, "a negative level is refused");
}

D8_EXTRA_TEST(Sq21MeshSmoothLessLowersEligibleObjectsByOne) {
  using namespace sq10;
  std::vector<SmoothMeshObject> objs = {Cube(2), Cube(0), Cube(1, true), Cube(1), Cube(3)};
  const SmoothLessReport r = LowerMeshSmoothness(objs, {0, 1, 2, 3});
  d8test::Check(r.lowered == 2 && r.skipped == std::vector<int>({1, 2}), "of four selected objects the level-2 and the level-1 plain ones are lowered; the level-0 and the refined one are skipped");
  d8test::Check(objs[0].level == 1 && objs[1].level == 0 && objs[2].level == 1 && objs[3].level == 0, "levels now 1, 0, 1 (refined, unchanged), 0");
  d8test::Check(objs[4].level == 3, "an object that was not selected keeps its level");
  d8test::Check(CountsOf(SmoothMeshDisplay(objs[0])).f == 24 && CountsOf(SmoothMeshDisplay(objs[3])).f == 6, "after lowering the display is the cage subdivided to the new level: 24 quads at level 1, the 6-face cage at level 0");
  // run again: the object at level 1 goes to 0, the others are skipped
  const SmoothLessReport r2 = LowerMeshSmoothness(objs, {0, 3});
  d8test::Check(r2.lowered == 1 && r2.skipped == std::vector<int>({3}) && objs[0].level == 0, "a second run lowers the remaining level-1 object to 0 and skips the one already at 0");
  // an index selected twice is handled once
  const SmoothLessReport r3 = LowerMeshSmoothness(objs, {4, 4, 0, 4});
  d8test::Check(r3.lowered == 1 && r3.skipped == std::vector<int>({0}) && objs[4].level == 2, "an object selected twice is lowered by one only, and the selection goes on after the repeat (the level-0 object behind it is skipped)");
  bool threw = false;
  try { (void)LowerMeshSmoothness(objs, {5}); } catch (const std::invalid_argument&) { threw = true; }
  bool threw2 = false;
  try { (void)LowerMeshSmoothness(objs, {-1}); } catch (const std::invalid_argument&) { threw2 = true; }
  d8test::Check(threw && threw2 && LowerMeshSmoothness(objs, {}).lowered == 0, "an index outside the list is refused, an empty selection changes nothing");
}
