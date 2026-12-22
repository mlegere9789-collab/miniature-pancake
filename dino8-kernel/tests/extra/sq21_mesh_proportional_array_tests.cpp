// SQ21 mesh squad: proportional editing of a mesh (D8-RHINO-REQ-0030, ProportionalMove / FalloffWeight) and the legacy rectangular and polar 3D arrays
// (D8-AUTOCAD-SOLID3D-0052, RectangularArray3D / PolarArray3D), all in mesh_sq21.h.
//
// Falloff oracle (worked by hand): with t = 1 - d / r the weights are Linear t, Smooth 3 t^2 - 2 t^3, Sharp t^2, Root sqrt t, Sphere sqrt(2 t - t^2), Constant 1.
//   r = 4: d = 1 (t = 0.75): linear 0.75, smooth 3 x 0.5625 - 2 x 0.421875 = 0.84375, sharp 0.5625, root 0.8660254, sphere sqrt(1.5 - 0.5625) = 0.9682458;
//          d = 2 (t = 0.5): 0.5, 0.5, 0.25, 0.7071068, sqrt(0.75) = 0.8660254;  d = 3 (t = 0.25): 0.25, 3/16 - 2/64 = 0.15625, 0.0625, 0.5, sqrt(0.4375) = 0.6614378.
// Grid oracle: on a sheet of unit quads the straight distance of the vertex (i, j) from the vertex (a, b) is sqrt((i - a)^2 + (j - b)^2) and the distance
// along the edges is |i - a| + |j - b| (the quad diagonals are not edges).
// Array oracle: rectangular copy (level l, row r, column c) is translated by (c dx, r dy, l dz) and has index (l rows + r) columns + c; polar copy k is the
// point turned about the axis by k step (right-hand rule about the direction centre -> second point), step = fill / count for a full circle and
// fill / (count - 1) for a partial one; without rotation the copy is the translation that takes the base point to its turned image.
#include <cmath>
#include <stdexcept>
#include <string>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_sq21.h"
#include "sq10_mesh_support.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel;
using P = Point3d;

template <class F>
bool Throws(F&& f) {
  try {
    f();
  } catch (const std::invalid_argument&) {
    return true;
  }
  return false;
}

// the vertex (i, j) of an n x n quad sheet of pitch 1 has id j (n + 1) + i and lies at (3 + i, 5 + j, 7), away from the origin
Mesh Grid(int n) {
  Mesh m;
  sq10::Append(m, sq10::FlatSheet(n, 1.0), 3.0, 5.0, 7.0);
  return m;
}

// an n x n sheet of triangles, pitch p, every cell cut along the diagonal from (i, j) to (i + 1, j + 1); vertex id j (n + 1) + i at (3 + p i, 5 + p j, 7)
Mesh TriGrid(int n, double p) {
  Mesh m;
  for (int j = 0; j <= n; ++j)
    for (int i = 0; i <= n; ++i) m.raw().m_V.Append(ON_3fPoint(float(3 + p * i), float(5 + p * j), 7.0f));
  const auto id = [n](int i, int j) { return j * (n + 1) + i; };
  for (int j = 0; j < n; ++j)
    for (int i = 0; i < n; ++i) {
      sq10::AddTri(m, id(i, j), id(i + 1, j), id(i + 1, j + 1));
      sq10::AddTri(m, id(i, j), id(i + 1, j + 1), id(i, j + 1));
    }
  return m;
}

}  // namespace

D8_EXTRA_TEST(Sq21MeshProportionalFalloffWeightsFollowTheClosedForms) {
  const double r = 4.0;
  const struct {
    Falloff f;
    double w1, w2, w3;
  } table[] = {{Falloff::Linear, 0.75, 0.5, 0.25},
               {Falloff::Smooth, 0.84375, 0.5, 0.15625},
               {Falloff::Sharp, 0.5625, 0.25, 0.0625},
               {Falloff::Root, 0.8660254037844386, 0.7071067811865476, 0.5},
               {Falloff::Sphere, 0.9682458365518543, 0.8660254037844386, 0.6614378277661477},
               {Falloff::Constant, 1.0, 1.0, 1.0}};
  bool ok = true;
  for (const auto& row : table)
    ok = ok && std::fabs(FalloffWeight(row.f, 1.0, r) - row.w1) < 1e-12 && std::fabs(FalloffWeight(row.f, 2.0, r) - row.w2) < 1e-12 && std::fabs(FalloffWeight(row.f, 3.0, r) - row.w3) < 1e-12;
  d8test::Check(ok, "weights at 1, 2 and 3 of radius 4 equal the hand-worked values for all six falloffs");
  bool centre = true, rim = true, outside = true;
  for (const auto& row : table) {
    centre = centre && FalloffWeight(row.f, 0.0, r) == 1.0;
    rim = rim && FalloffWeight(row.f, r, r) == (row.f == Falloff::Constant ? 1.0 : 0.0);
    outside = outside && FalloffWeight(row.f, r + 1e-9, r) == 0.0;
  }
  d8test::Check(centre, "at the selection (distance 0) every falloff has weight 1");
  d8test::Check(rim, "at the radius every falloff but Constant is 0 and Constant is still 1");
  d8test::Check(outside, "beyond the radius the weight is 0 for every falloff, Constant included");
  d8test::Check(FalloffWeight(Falloff::Smooth, 1.0, 4.0) > FalloffWeight(Falloff::Linear, 1.0, 4.0) && FalloffWeight(Falloff::Sharp, 1.0, 4.0) < FalloffWeight(Falloff::Linear, 1.0, 4.0), "near the selection smooth is above linear and sharp below it (the falloffs differ)");
  d8test::Check(Throws([] { (void)FalloffWeight(Falloff::Linear, -0.1, 4.0); }) && Throws([] { (void)FalloffWeight(Falloff::Linear, std::nan(""), 4.0); }) && Throws([] { (void)FalloffWeight(Falloff::Linear, 1.0, 0.0); }) &&
                    Throws([] { (void)FalloffWeight(Falloff::Linear, 1.0, -2.0); }) && Throws([] { (void)FalloffWeight(Falloff::Linear, 1.0, INFINITY); }),
                "a negative or NaN distance and a zero, negative or infinite radius are refused");
}

D8_EXTRA_TEST(Sq21MeshProportionalMoveFollowsTheFalloffOnAGrid) {
  using namespace sq10;
  const int n = 9, w = n + 1;  // 10 x 10 vertices
  const Mesh g = Grid(n);
  const int a = 4, b = 4;
  const Mesh moved = ProportionalMove(g, {b * w + a}, Vector3d(0, 0, 1), 3.0, Falloff::Linear);
  double worst = 0.0;
  bool xy_kept = true;
  for (int j = 0; j < w; ++j)
    for (int i = 0; i < w; ++i) {
      const double d = std::sqrt(double((i - a) * (i - a) + (j - b) * (j - b)));
      const double want = std::max(0.0, 1.0 - d / 3.0);
      worst = std::max(worst, std::fabs(moved.raw().m_V[j * w + i].z - (7.0 + want)));
      xy_kept = xy_kept && moved.raw().m_V[j * w + i].x == float(3 + i) && moved.raw().m_V[j * w + i].y == float(5 + j);
    }
  d8test::Check(worst < 1e-6 && xy_kept, W("linear falloff of radius 3: vertex (i, j) rises by max(0, 1 - distance / 3) (worst gap %.2e), x and y untouched", worst));
  d8test::Check(moved.raw().m_V[b * w + a].z == 8.0f && moved.raw().m_V[(b + 3) * w + a].z == 7.0f && moved.raw().m_V[(b + 1) * w + a + 3].z == 7.0f, "the selected vertex moves by the whole offset; vertices at the radius (distance 3) and beyond (distance sqrt 10) stay");
  d8test::Check(moved.raw().m_F.Count() == g.raw().m_F.Count() && moved.raw().m_V.Count() == g.raw().m_V.Count(), "faces and vertices keep their number");
  // smooth falloff with a general offset on two selected vertices: the nearest selected vertex decides
  const Mesh two = ProportionalMove(g, {1 * w + 1, 7 * w + 7}, Vector3d(2, 0, 0), 4.0, Falloff::Smooth);
  double worst2 = 0.0;
  for (int j = 0; j < w; ++j)
    for (int i = 0; i < w; ++i) {
      const double d = std::min(std::sqrt(double((i - 1) * (i - 1) + (j - 1) * (j - 1))), std::sqrt(double((i - 7) * (i - 7) + (j - 7) * (j - 7))));
      const double t = std::max(0.0, 1.0 - d / 4.0);
      const double want = d > 4.0 ? 0.0 : 2.0 * (3 * t * t - 2 * t * t * t);
      worst2 = std::max(worst2, std::fabs(two.raw().m_V[j * w + i].x - (3 + i + want)));
    }
  d8test::Check(worst2 < 1e-5, W("two selected vertices, smooth falloff of radius 4, offset 2: each vertex follows the nearer one (worst gap %.2e)", worst2));
  // a constant falloff moves everything inside the radius by the whole offset
  const Mesh cst = ProportionalMove(g, {b * w + a}, Vector3d(0, 0, 1), 2.0, Falloff::Constant);
  int up = 0;
  for (int i = 0; i < cst.raw().m_V.Count(); ++i) up += cst.raw().m_V[i].z == 8.0f ? 1 : 0;
  d8test::Check(up == 13, "constant falloff, radius 2: the 13 vertices within distance 2 of the selection (the lattice points of a disc of radius 2) all move by the whole offset");
  // an empty selection moves nothing
  const Mesh none = ProportionalMove(g, {}, Vector3d(0, 0, 1), 3.0, Falloff::Linear);
  bool same = true;
  for (int i = 0; i < none.raw().m_V.Count(); ++i) same = same && none.raw().m_V[i].z == 7.0f;
  d8test::Check(same, "an empty selection moves nothing");
}

D8_EXTRA_TEST(Sq21MeshProportionalMoveConnectedOnlyMeasuresAlongEdges) {
  using namespace sq10;
  const int n = 6, w = n + 1;
  const double pitch = 0.5;  // edges are 0.5 long: the distance along edges of (i, j) from (a, b) is 0.5 (|i - a| + |j - b|)
  Mesh m;
  Append(m, FlatSheet(n, pitch), 3.0, 5.0, 7.0);
  // a second, separate sheet BEFORE the first one in the vertex list, whose corner is straight above the selected vertex (4.5, 6.5, 7) at height 1 above it
  Mesh two;
  Append(two, FlatSheet(2, 1.0), 4.5, 6.5, 8.0);
  const int first = two.raw().m_V.Count();  // vertex ids of the main sheet start here
  Append(two, m, 0.0, 0.0, 0.0);
  const int a = 3, b = 3;
  const int sel = first + b * w + a;
  const Mesh straight = ProportionalMove(two, {sel}, Vector3d(0, 0, 5), 1.5, Falloff::Linear, false);
  const Mesh along = ProportionalMove(two, {sel}, Vector3d(0, 0, 5), 1.5, Falloff::Linear, true);
  // the corner of the second sheet is 1 above the selection: straight weight 1 - 1/1.5 = 1/3, unreachable along edges
  d8test::Check(std::fabs(straight.raw().m_V[0].z - (8.0 + 5.0 / 3.0)) < 1e-5, "straight distance: the corner of a separate sheet 1 above the selection follows with weight 1/3");
  d8test::Check(along.raw().m_V[0].z == 8.0f, "along the edges the separate sheet (listed first) is unreachable and does not move");
  // the diagonal neighbour (a + 1, b + 1): straight 0.5 sqrt 2 -> weight 1 - sqrt2 / 3, along the edges 2 x 0.5 = 1 -> weight 1/3
  const int diag = first + (b + 1) * w + a + 1;
  d8test::Check(std::fabs(straight.raw().m_V[diag].z - (7.0 + 5.0 * (1.0 - std::sqrt(2.0) / 3.0))) < 1e-5, "straight distance of a diagonal neighbour is 0.5 sqrt 2");
  d8test::Check(std::fabs(along.raw().m_V[diag].z - (7.0 + 5.0 / 3.0)) < 1e-5, "distance along the edges of a diagonal neighbour is 1 (two edges of 0.5)");
  double worst = 0.0;
  for (int j = 0; j < w; ++j)
    for (int i = 0; i < w; ++i) {
      const double want = std::max(0.0, 1.0 - pitch * (std::abs(i - a) + std::abs(j - b)) / 1.5) * 5.0;
      worst = std::max(worst, std::fabs(along.raw().m_V[first + j * w + i].z - (7.0 + want)));
    }
  d8test::Check(worst < 1e-5, W("connected only: every vertex of the sheet follows with weight 1 - 0.5 (|i - a| + |j - b|) / 1.5 (worst gap %.2e)", worst));
  // selecting the corner vertex 0 of the sheet: its neighbours are reached through the boundary edges of the first face only
  const Mesh corner = ProportionalMove(m, {0}, Vector3d(0, 0, 5), 1.0, Falloff::Linear, true);
  double worst_c = 0.0;
  for (int j = 0; j < w; ++j)
    for (int i = 0; i < w; ++i) worst_c = std::max(worst_c, std::fabs(corner.raw().m_V[j * w + i].z - (7.0 + 5.0 * std::max(0.0, 1.0 - pitch * (i + j)))));
  d8test::Check(worst_c < 1e-5 && corner.raw().m_V[0].z == 12.0f, W("selecting vertex 0 (a corner): vertex (i, j) follows with weight max(0, 1 - 0.5 (i + j)) (worst gap %.2e)", worst_c));
}

D8_EXTRA_TEST(Sq21MeshProportionalMoveConnectedOnlyFollowsTriangleEdgesAndDiagonals) {
  using namespace sq10;
  const int n = 4, w = n + 1;
  const double p = 1.0;
  const Mesh t = TriGrid(n, p);
  const Mesh moved = ProportionalMove(t, {0}, Vector3d(0, 0, 10), 3.0, Falloff::Linear, true);
  // the cells are cut from (i, j) to (i + 1, j + 1): the shortest way from the corner (0, 0) to (i, j) runs min(i, j) diagonals (sqrt 2 each) and |i - j| edges
  double worst = 0.0;
  for (int j = 0; j < w; ++j)
    for (int i = 0; i < w; ++i) {
      const double d = std::min(i, j) * std::sqrt(2.0) * p + std::abs(i - j) * p;
      worst = std::max(worst, std::fabs(moved.raw().m_V[j * w + i].z - (7.0 + 10.0 * std::max(0.0, 1.0 - d / 3.0))));
    }
  d8test::Check(worst < 1e-4, W("triangle sheet, connected only from the corner: weight 1 - (min(i, j) sqrt 2 + |i - j|) / 3 (worst gap %.2e)", worst));
  // from the middle vertex (2, 2) the anti-diagonal neighbour (3, 1) is two edges away (2), not one diagonal (the cut runs the other way)
  const Mesh mid = ProportionalMove(t, {2 * w + 2}, Vector3d(0, 0, 10), 3.0, Falloff::Linear, true);
  d8test::Check(std::fabs(mid.raw().m_V[1 * w + 3].z - (7.0 + 10.0 * (1.0 - 2.0 / 3.0))) < 1e-4 && std::fabs(mid.raw().m_V[3 * w + 3].z - (7.0 + 10.0 * (1.0 - std::sqrt(2.0) / 3.0))) < 1e-4,
                "from the middle: the vertex on the cut diagonal (3, 3) is sqrt 2 away, the one across it (3, 1) is 2 away");
  // cached normals are dropped from the result
  Mesh withn = Grid(3);
  withn.raw().ComputeVertexNormals();
  withn.raw().ComputeFaceNormals();
  const Mesh out = ProportionalMove(withn, {5}, Vector3d(0, 0, 1), 2.0, Falloff::Smooth);
  d8test::Check(withn.raw().HasVertexNormals() && !out.raw().HasVertexNormals() && !out.raw().HasFaceNormals(), "cached vertex and face normals of the input are not carried over to the moved mesh");
}

D8_EXTRA_TEST(Sq21MeshProportionalMoveConnectedOnlyMatchesTheEdgeDistancesOfAnIrregularMesh) {
  using namespace sq10;
  // a jittered 9 x 9 vertex grid with randomly chosen diagonals (a fixed linear congruential generator): edge lengths all differ, so a vertex is often first reached
  // by a longer way and then by a shorter one
  unsigned state = 12345u;
  const auto rnd = [&state]() {
    state = state * 1664525u + 1013904223u;
    return double((state >> 8) & 0xFFFF) / 65535.0;
  };
  const int n = 8, w = n + 1;
  Mesh m;
  for (int j = 0; j <= n; ++j)
    for (int i = 0; i <= n; ++i) m.raw().m_V.Append(ON_3fPoint(float(i + 0.7 * (rnd() - 0.5)), float(j + 0.7 * (rnd() - 0.5)), float(0.3 * rnd())));
  const auto id = [w](int i, int j) { return j * w + i; };
  for (int j = 0; j < n; ++j)
    for (int i = 0; i < n; ++i) {
      if (rnd() < 0.5) {
        AddTri(m, id(i, j), id(i + 1, j), id(i + 1, j + 1));
        AddTri(m, id(i, j), id(i + 1, j + 1), id(i, j + 1));
      } else {
        AddTri(m, id(i, j), id(i + 1, j), id(i, j + 1));
        AddTri(m, id(i + 1, j), id(i + 1, j + 1), id(i, j + 1));
      }
    }
  // reference: all the edges of the faces with their straight lengths, shortest distances by repeated relaxation (Bellman-Ford) from the selected vertices
  struct E {
    int a, b;
    double len;
  };
  std::vector<E> edges;
  for (int f = 0; f < m.raw().m_F.Count(); ++f) {
    const std::vector<int> r = Ring(m, f);
    for (size_t k = 0; k < r.size(); ++k) edges.push_back({r[k], r[(k + 1) % r.size()], (Vtx(m, r[k]) - Vtx(m, r[(k + 1) % r.size()])).Length()});
  }
  const std::vector<int> sel = {id(0, 0), id(5, 3)};
  std::vector<double> d(m.raw().m_V.Count(), 1e30);
  for (int s : sel) d[s] = 0.0;
  for (bool changed = true; changed;) {
    changed = false;
    for (const E& e : edges) {
      if (d[e.a] + e.len < d[e.b] - 1e-12) { d[e.b] = d[e.a] + e.len; changed = true; }
      if (d[e.b] + e.len < d[e.a] - 1e-12) { d[e.a] = d[e.b] + e.len; changed = true; }
    }
  }
  const Mesh moved = ProportionalMove(m, sel, Vector3d(0, 0, 10), 100.0, Falloff::Linear, true);
  double worst = 0.0;
  for (int v = 0; v < m.raw().m_V.Count(); ++v) worst = std::max(worst, std::fabs(double(moved.raw().m_V[v].z) - (double(m.raw().m_V[v].z) + 10.0 * (1.0 - d[v] / 100.0))));
  d8test::Check(worst < 1e-3, W("irregular mesh, connected only: every vertex follows with the weight of its Bellman-Ford edge distance (worst gap %.2e)", worst));
  double far = 0.0;
  for (double x : d) far = std::max(far, x);
  d8test::Check(far > 4.0, "the fixture is big enough: its farthest vertex is more than 4 units of edge length from the selection");
}

D8_EXTRA_TEST(Sq21MeshProportionalMoveRefusesBadArguments) {
  const Mesh g = Grid(3);
  d8test::Check(Throws([&] { (void)ProportionalMove(g, {16}, Vector3d(0, 0, 1), 1.0, Falloff::Linear); }) && Throws([&] { (void)ProportionalMove(g, {-1}, Vector3d(0, 0, 1), 1.0, Falloff::Linear); }), "a selected vertex outside the mesh is refused");
  d8test::Check(Throws([&] { (void)ProportionalMove(g, {0}, Vector3d(0, 0, 1), 0.0, Falloff::Linear); }) && Throws([&] { (void)ProportionalMove(g, {0}, Vector3d(0, 0, 1), std::nan(""), Falloff::Linear); }), "a zero or NaN radius is refused");
  d8test::Check(Throws([&] { (void)ProportionalMove(g, {0}, Vector3d(0, std::nan(""), 1), 1.0, Falloff::Linear); }) && Throws([&] { (void)ProportionalMove(g, {0}, Vector3d(INFINITY, 0, 1), 1.0, Falloff::Linear); }), "a non-finite offset is refused");
  d8test::Check(!Throws([&] { (void)ProportionalMove(g, {15}, Vector3d(0, 0, 1), 1.0, Falloff::Linear); }) && !Throws([&] { (void)ProportionalMove(g, {0}, Vector3d(0, 0, 1), 1.0, Falloff::Linear); }), "the first and the last vertex are accepted");
}

D8_EXTRA_TEST(Sq21MeshRectangularArrayPlacesRowsColumnsAndLevels) {
  const std::vector<ON_Xform> a = RectangularArray3D(2, 3, 2, 10.0, 5.0, 7.0);
  d8test::Check(a.size() == 12, "2 rows x 3 columns x 2 levels give 12 copies");
  const P origin(0, 0, 0);
  const auto at = [&](size_t k) { return a[k] * origin; };
  d8test::Check(at(0).DistanceTo(origin) < 1e-12 && at(1).DistanceTo(P(5, 0, 0)) < 1e-12 && at(2).DistanceTo(P(10, 0, 0)) < 1e-12, "copy 0 is in place and the next ones step along x by the column distance");
  d8test::Check(at(3).DistanceTo(P(0, 10, 0)) < 1e-12 && at(5).DistanceTo(P(10, 10, 0)) < 1e-12, "the next row steps along y by the row distance");
  d8test::Check(at(6).DistanceTo(P(0, 0, 7)) < 1e-12 && at(11).DistanceTo(P(10, 10, 7)) < 1e-12 && at(4).DistanceTo(P(5, 10, 0)) < 1e-12, "the second level is 7 above the first; the last copy is (10, 10, 7)");
  const std::vector<ON_Xform> neg = RectangularArray3D(2, 2, 2, -3.0, -4.0, -5.0);
  d8test::Check((neg[7] * origin).DistanceTo(P(-4, -3, -5)) < 1e-12, "negative distances run the other way");
  const std::vector<ON_Xform> single = RectangularArray3D(1, 1, 1, 9.0, 9.0, 9.0);
  d8test::Check(single.size() == 1 && (single[0] * P(1, 2, 3)).DistanceTo(P(1, 2, 3)) < 1e-12, "a 1 x 1 x 1 array is the object itself");
  d8test::Check(RectangularArray3D(1, 4, 1, 0.0, 2.0, 0.0).size() == 4 && (RectangularArray3D(1, 4, 1, 0.0, 2.0, 0.0)[3] * origin).DistanceTo(P(6, 0, 0)) < 1e-12, "a single row of 4 columns at distance 2: the last copy is at x = 6");
  d8test::Check(Throws([] { (void)RectangularArray3D(0, 2, 2, 1, 1, 1); }) && Throws([] { (void)RectangularArray3D(2, 0, 2, 1, 1, 1); }) && Throws([] { (void)RectangularArray3D(2, 2, 0, 1, 1, 1); }) && Throws([] { (void)RectangularArray3D(2, 2, -1, 1, 1, 1); }), "a row, column or level count below 1 is refused");
  d8test::Check(Throws([] { (void)RectangularArray3D(2, 2, 2, std::nan(""), 1, 1); }) && Throws([] { (void)RectangularArray3D(2, 2, 2, 1, INFINITY, 1); }) && Throws([] { (void)RectangularArray3D(2, 2, 2, 1, 1, std::nan("")); }), "a non-finite distance is refused");
}

D8_EXTRA_TEST(Sq21MeshPolarArrayTurnsCopiesAboutTheAxis) {
  const double pi = 3.14159265358979323846;
  const P o(0, 0, 0), z1(0, 0, 1);
  // full circle, 4 copies: 90 degrees apart
  const std::vector<ON_Xform> full = PolarArray3D(4, 2 * pi, o, z1, true, P(2, 0, 0));
  d8test::Check(full.size() == 4 && (full[0] * P(3, 0, 0)).DistanceTo(P(3, 0, 0)) < 1e-12 && (full[1] * P(3, 0, 0)).DistanceTo(P(0, 3, 0)) < 1e-12 && (full[2] * P(3, 0, 0)).DistanceTo(P(-3, 0, 0)) < 1e-12 && (full[3] * P(3, 0, 0)).DistanceTo(P(0, -3, 0)) < 1e-12,
                "a full circle of 4: the copies are 90 degrees apart (counter-clockwise), the last one is not back on the first");
  // partial angle: 4 copies over 90 degrees: 0, 30, 60, 90
  const std::vector<ON_Xform> part = PolarArray3D(4, pi / 2, o, z1, true, P(2, 0, 0));
  d8test::Check((part[3] * P(1, 0, 0)).DistanceTo(P(0, 1, 0)) < 1e-12 && (part[1] * P(1, 0, 0)).DistanceTo(P(std::cos(pi / 6), std::sin(pi / 6), 0)) < 1e-12 && (part[2] * P(1, 0, 0)).DistanceTo(P(std::cos(pi / 3), std::sin(pi / 3), 0)) < 1e-12,
                "a quarter circle of 4: the copies are at 0, 30, 60 and 90 degrees (the last one at the end of the angle)");
  const std::vector<ON_Xform> cw = PolarArray3D(3, -pi / 2, o, z1, true, P(2, 0, 0));
  d8test::Check((cw[2] * P(1, 0, 0)).DistanceTo(P(0, -1, 0)) < 1e-12 && (cw[1] * P(1, 0, 0)).DistanceTo(P(std::cos(pi / 4), -std::sin(pi / 4), 0)) < 1e-12, "a negative angle turns clockwise: 3 copies over -90 degrees end at (0, -1)");
  // axis not through the origin and not along z: through (1, 1, 0) and (1, 1, 2): the point (4, 1, 0) turned by 90 degrees about it is (1, 4, 0)
  const std::vector<ON_Xform> shifted = PolarArray3D(4, 2 * pi, P(1, 1, 0), P(1, 1, 2), true, P(4, 1, 0));
  d8test::Check((shifted[1] * P(4, 1, 0)).DistanceTo(P(1, 4, 0)) < 1e-12 && (shifted[2] * P(4, 1, 0)).DistanceTo(P(-2, 1, 0)) < 1e-12, "an axis through (1, 1, 0) along z: the point (4, 1, 0) goes to (1, 4, 0) and (-2, 1, 0)");
  // axis along x: (0, 1, 0) turned by 90 degrees (right-hand rule) is (0, 0, 1)
  const std::vector<ON_Xform> ax = PolarArray3D(4, 2 * pi, o, P(5, 0, 0), true, P(0, 1, 0));
  d8test::Check((ax[1] * P(0, 1, 0)).DistanceTo(P(0, 0, 1)) < 1e-12 && (ax[1] * P(7, 0, 0)).DistanceTo(P(7, 0, 0)) < 1e-12, "an axis along +x: (0, 1, 0) goes to (0, 0, 1) and points on the axis stay");
  // without rotating the items: the base point goes round the circle but the object keeps its orientation
  const std::vector<ON_Xform> still = PolarArray3D(4, 2 * pi, o, z1, false, P(2, 0, 0));
  d8test::Check((still[1] * P(2, 0, 0)).DistanceTo(P(0, 2, 0)) < 1e-12 && (still[1] * P(3, 0, 0)).DistanceTo(P(1, 2, 0)) < 1e-12 && (still[2] * P(2, 0, 0)).DistanceTo(P(-2, 0, 0)) < 1e-12,
                "not rotating the items: the base point (2, 0, 0) goes to (0, 2, 0) and the point (3, 0, 0) beside it only moves by the same step (1, 2, 0)");
  d8test::Check((still[0] * P(3, 4, 5)).DistanceTo(P(3, 4, 5)) < 1e-12, "copy 0 is the object itself");
  // refusals
  d8test::Check(Throws([&] { (void)PolarArray3D(1, 2 * pi, o, z1, true, o); }) && Throws([&] { (void)PolarArray3D(0, 2 * pi, o, z1, true, o); }), "fewer than two copies are refused");
  d8test::Check(Throws([&] { (void)PolarArray3D(4, 0.0, o, z1, true, o); }) && Throws([&] { (void)PolarArray3D(4, 7.0, o, z1, true, o); }) && Throws([&] { (void)PolarArray3D(4, -7.0, o, z1, true, o); }) && Throws([&] { (void)PolarArray3D(4, std::nan(""), o, z1, true, o); }), "a fill angle of 0, beyond a full circle or not a number is refused");
  d8test::Check(Throws([&] { (void)PolarArray3D(4, pi, o, o, true, o); }) && Throws([&] { (void)PolarArray3D(4, pi, P(std::nan(""), 0, 0), z1, true, o); }) && Throws([&] { (void)PolarArray3D(4, pi, o, z1, false, P(0, INFINITY, 0)); }), "a zero axis and a non-finite point are refused");
}
