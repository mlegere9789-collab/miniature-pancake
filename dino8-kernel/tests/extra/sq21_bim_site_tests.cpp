// SQ21 bim, site, grid, snap, story and mark rows. Expected values are hand-derived in the comment above each test or come from a separate
// reference written in the test.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "dino8/kernel/sq21_bim_site.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel::sq21;

bool Near(double a, double b, double tol = 1e-12) { return std::fabs(a - b) <= tol; }
bool NearVec(const std::vector<double>& a, const std::vector<double>& b, double tol = 1e-12) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); ++i)
    if (!Near(a[i], b[i], tol)) return false;
  return true;
}

// a triangle as a sorted index triple, so that rotations and listing order do not matter
std::set<int> Key(const Tri3& t) { return {t.a, t.b, t.c}; }
// counter-clockwise reading of the triangle starting at its smallest index
std::vector<int> Cyclic(const Tri3& t) {
  std::vector<int> v = {t.a, t.b, t.c};
  std::rotate(v.begin(), std::min_element(v.begin(), v.end()), v.end());
  return v;
}
double Area(const std::vector<TerrainPt>& p, const Tri3& t) { return 0.5 * ((p[t.b].x - p[t.a].x) * (p[t.c].y - p[t.a].y) - (p[t.b].y - p[t.a].y) * (p[t.c].x - p[t.a].x)); }
// height of the plane through the triangle at (x, y), by areal coordinates
double HeightIn(const std::vector<TerrainPt>& p, const Tri3& t, double x, double y) {
  const TerrainPt q{x, y, 0};
  auto ar = [&](const TerrainPt& a, const TerrainPt& b, const TerrainPt& c) { return 0.5 * ((b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x)); };
  const double A = ar(p[t.a], p[t.b], p[t.c]);
  const double wa = ar(q, p[t.b], p[t.c]) / A, wb = ar(p[t.a], q, p[t.c]) / A, wc = ar(p[t.a], p[t.b], q) / A;
  return wa * p[t.a].z + wb * p[t.b].z + wc * p[t.c].z;
}
bool Flat(const std::vector<TerrainPt>& p, const Tri3& t) { return p[t.a].z == p[t.b].z && p[t.b].z == p[t.c].z; }

}  // namespace

// D8-SKETCHUP-SITE-0005: flip edge swaps the shared diagonal of two triangles to remove flat areas.
// Corners a(0,0,0) b(1,0,0) c(1,1,0) d(0,1,1) (indexes 0..3); triangles (a,b,c) and (a,c,d) share a-c. (a,b,c) is flat (all heights 0).
// After the flip the diagonal is b-d: triangles (b,c,d) and (b,d,a), heights (0,0,1) and (0,1,0): neither is flat. The height at the centre
// (0.5, 0.5) was (z_a + z_c) / 2 = 0 on the diagonal a-c and is (z_b + z_d) / 2 = 0.5 on the diagonal b-d. The plan area stays 1.
// A reflex quadrilateral a(0,0) b(4,0) c(1,1) d(0,4) has no flip (the new diagonal b-d leaves the quad); neither has a(0,0) b(2,0) c(1,1)
// d(0,2), where c lies exactly on b-d (the flipped triangle would be degenerate). Flipping twice restores the original two triangles.
D8_EXTRA_TEST(Sq21FlipEdgeSwapsTheSharedDiagonal) {
  const std::vector<TerrainPt> pts = {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 1}};
  const Tri3 t0{0, 1, 2}, t1{0, 2, 3};
  d8test::Check(Flat(pts, t0) && !Flat(pts, t1), "before: the triangle (a,b,c) is flat");
  d8test::Check(Near(HeightIn(pts, t0, 0.5, 0.5), 0.0) || Near(HeightIn(pts, t1, 0.5, 0.5), 0.0), "before: the surface at the centre is (0 + 0) / 2 = 0");
  FlipResult f = FlipEdge(pts, t0, t1);
  d8test::Check(f.ok, "the unit quad flips");
  d8test::Check(Cyclic(f.first) == std::vector<int>({1, 2, 3}) && Cyclic(f.second) == std::vector<int>({0, 1, 3}), "new triangles (b,c,d) and (a,b,d), the diagonal is b-d");
  d8test::Check(!Flat(pts, f.first) && !Flat(pts, f.second), "after: no flat triangle remains");
  d8test::Check(Near(Area(pts, f.first), 0.5) && Near(Area(pts, f.second), 0.5) && Near(Area(pts, f.first) + Area(pts, f.second), 1.0), "both new triangles are counter-clockwise, each of area 0.5, the plan area is unchanged");
  const Tri3 into = Key(f.first).count(1) && Key(f.first).count(2) && Key(f.first).count(3) ? f.first : f.second;
  d8test::Check(Near(HeightIn(pts, into, 0.5, 0.5), 0.5), "after: the surface at the centre is (z_b + z_d) / 2 = 0.5");
  FlipResult back = FlipEdge(pts, f.first, f.second);
  d8test::Check(back.ok && ((Cyclic(back.first) == Cyclic(t0) && Cyclic(back.second) == Cyclic(t1)) || (Cyclic(back.first) == Cyclic(t1) && Cyclic(back.second) == Cyclic(t0))), "flipping twice gives back the first two triangles");
  FlipResult sw = FlipEdge(pts, t1, t0);
  d8test::Check(sw.ok && Key(sw.first) != Key(sw.second) && ((Key(sw.first) == std::set<int>({1, 2, 3}) && Key(sw.second) == std::set<int>({0, 1, 3})) || (Key(sw.first) == std::set<int>({0, 1, 3}) && Key(sw.second) == std::set<int>({1, 2, 3}))), "listing the triangles the other way round gives the same two triangles");
  d8test::Check(Area(pts, sw.first) > 0 && Area(pts, sw.second) > 0, "and they are counter-clockwise");

  const std::vector<TerrainPt> reflex = {{0, 0, 0}, {4, 0, 0}, {1, 1, 0}, {0, 4, 0}};
  d8test::Check(!FlipEdge(reflex, {0, 1, 2}, {0, 2, 3}).ok, "reflex quadrilateral: no flip");
  const std::vector<TerrainPt> line = {{0, 0, 0}, {2, 0, 0}, {1, 1, 0}, {0, 2, 0}};
  d8test::Check(!FlipEdge(line, {0, 1, 2}, {0, 2, 3}).ok, "the shared vertex on the new diagonal: no flip");
  const std::vector<TerrainPt> two = {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}, {2, 0, 0}, {2, 1, 0}};
  d8test::Check(!FlipEdge(two, {0, 1, 2}, {1, 4, 5}).ok, "triangles with one common vertex only: no flip");
  d8test::Check(!FlipEdge(pts, t0, t0).ok, "the same triangle twice: no flip");
  d8test::Check(!FlipEdge(pts, {0, 2, 1}, {0, 2, 3}).ok, "a clockwise triangle: no flip");
  d8test::Check(!FlipEdge(pts, {0, 1, 2}, {0, 2, 4}).ok && !FlipEdge(pts, {0, 1, -1}, {0, 2, 3}).ok, "an index outside the point list: no flip");
  d8test::Check(!FlipEdge(pts, {4, 1, 2}, {0, 2, 3}).ok && !FlipEdge(pts, {0, 1, 4}, {0, 2, 3}).ok && !FlipEdge(pts, {0, 4, 2}, {0, 2, 3}).ok && !FlipEdge(pts, {-1, 1, 2}, {0, 2, 3}).ok, "an index outside the list in any place of the first triangle: no flip");
  d8test::Check(!FlipEdge(pts, {0, 1, 2}, {-1, 2, 3}).ok && !FlipEdge(pts, {0, 1, 2}, {0, -1, 3}).ok && !FlipEdge(pts, {0, 1, 2}, {0, 2, -1}).ok && !FlipEdge(pts, {0, 1, 2}, {4, 2, 3}).ok && !FlipEdge(pts, {0, 1, 2}, {0, 4, 3}).ok, "an index outside the list in any place of the second triangle: no flip");
  d8test::Check(!FlipEdge(pts, {0, 1, 2}, {1, 3, 2}).ok, "a clockwise second triangle: no flip");

  // reference over many convex quadrilaterals: four points on a circle in counter-clockwise order, split on the diagonal 0-2
  uint32_t seed = 7;
  auto unit = [&]() { seed = seed * 1664525u + 1013904223u; return (seed >> 8) / 16777216.0; };
  int bad = 0;
  for (int trial = 0; trial < 400; ++trial) {
    std::vector<TerrainPt> q;
    const double r = 1.0 + 3.0 * unit(), cx = 10.0 * unit(), cy = 10.0 * unit();
    for (int k = 0; k < 4; ++k) {
      const double ang = (90.0 * k + 50.0 * (unit() - 0.5)) * 3.14159265358979323846 / 180.0;
      q.push_back({cx + r * std::cos(ang), cy + r * std::sin(ang), 5.0 * unit()});
    }
    const FlipResult g = FlipEdge(q, {0, 1, 2}, {0, 2, 3});
    if (!g.ok) { ++bad; continue; }
    const bool sets = (Key(g.first) == std::set<int>({0, 1, 3}) && Key(g.second) == std::set<int>({1, 2, 3})) || (Key(g.first) == std::set<int>({1, 2, 3}) && Key(g.second) == std::set<int>({0, 1, 3}));
    const double before = Area(q, {0, 1, 2}) + Area(q, {0, 2, 3}), after = Area(q, g.first) + Area(q, g.second);
    if (!sets || Area(q, g.first) <= 0 || Area(q, g.second) <= 0 || !Near(before, after, 1e-9)) ++bad;
    const FlipResult h = FlipEdge(q, g.first, g.second);
    if (!h.ok || !((Key(h.first) == std::set<int>({0, 1, 2}) && Key(h.second) == std::set<int>({0, 2, 3})) || (Key(h.first) == std::set<int>({0, 2, 3}) && Key(h.second) == std::set<int>({0, 1, 2})))) ++bad;
  }
  // exhaustive reference on a 4 x 4 grid of plan positions: every quadrilateral a b c d (counter-clockwise triangles (a,b,c) and (a,c,d)) is
  // split on a-c; a flip exists exactly when the quadrilateral a b c d is strictly convex (all four corner turns positive); the result is
  // the triangles (b,c,d) and (a,b,d) as sets
  int quads = 0, convex = 0, wrong = 0;
  std::vector<TerrainPt> g4(4);
  for (int ia = 0; ia < 16; ++ia)
    for (int ib = 0; ib < 16; ++ib)
      for (int ic = 0; ic < 16; ++ic)
        for (int id = 0; id < 16; ++id) {
          const int ix[4] = {ia, ib, ic, id};
          for (int k = 0; k < 4; ++k) g4[static_cast<size_t>(k)] = {static_cast<double>(ix[k] % 4), static_cast<double>(ix[k] / 4), 0.0};
          auto turn = [&](int p, int q, int w) { return Cross2(g4[static_cast<size_t>(p)], g4[static_cast<size_t>(q)], g4[static_cast<size_t>(w)]); };
          if (!(turn(0, 1, 2) > 0 && turn(0, 2, 3) > 0)) continue;
          ++quads;
          const bool strictly_convex = turn(0, 1, 2) > 0 && turn(1, 2, 3) > 0 && turn(2, 3, 0) > 0 && turn(3, 0, 1) > 0;
          // every cyclic rotation of the vertex order of each triangle describes the same triangle
          const Tri3 rot0[3] = {{0, 1, 2}, {1, 2, 0}, {2, 0, 1}}, rot1[3] = {{0, 2, 3}, {2, 3, 0}, {3, 0, 2}};
          for (int q0 = 0; q0 < 3; ++q0)
            for (int q1 = 0; q1 < 3; ++q1) {
              const FlipResult fr = FlipEdge(g4, rot0[q0], rot1[q1]);
              if (fr.ok != strictly_convex) { ++wrong; continue; }
              if (!fr.ok) continue;
              ++convex;
              const bool sets = (Key(fr.first) == std::set<int>({1, 2, 3}) && Key(fr.second) == std::set<int>({0, 1, 3})) || (Key(fr.first) == std::set<int>({0, 1, 3}) && Key(fr.second) == std::set<int>({1, 2, 3}));
              if (!sets || Area(g4, fr.first) <= 0 || Area(g4, fr.second) <= 0) ++wrong;
            }
        }
  d8test::Check(quads > 5000 && convex > 1000 && wrong == 0, "every counter-clockwise split quadrilateral on a 4 x 4 grid: the flip exists exactly for strictly convex ones and gives (b,c,d), (a,b,d)");
  d8test::Check(bad == 0, "400 convex quadrilaterals: the diagonal 1-3 results, areas are kept, a second flip returns to the diagonal 0-2");

  // a 5 x 5 grid of terrain points (4 x 4 cells, two triangles each, diagonal from the lower left to the upper right): flip an interior edge;
  // the result must still be a triangulation of the same square: same triangle count, plan area 16, every interior edge in exactly two
  // triangles and the boundary edges (in one triangle) unchanged.
  std::vector<TerrainPt> g;
  for (int j = 0; j < 5; ++j)
    for (int i = 0; i < 5; ++i) g.push_back({static_cast<double>(i), static_cast<double>(j), 0.3 * ((i * 7 + j * 3) % 5)});
  std::vector<Tri3> tris;
  for (int j = 0; j < 4; ++j)
    for (int i = 0; i < 4; ++i) {
      const int p00 = j * 5 + i, p10 = p00 + 1, p01 = p00 + 5, p11 = p01 + 1;
      tris.push_back({p00, p10, p11});
      tris.push_back({p00, p11, p01});
    }
  auto edge_use = [&](const std::vector<Tri3>& t) {
    std::map<std::pair<int, int>, int> m;
    for (const Tri3& q : t) {
      const int v[3] = {q.a, q.b, q.c};
      for (int k = 0; k < 3; ++k) { int x = v[k], y = v[(k + 1) % 3]; if (x > y) std::swap(x, y); ++m[{x, y}]; }
    }
    return m;
  };
  const auto before_use = edge_use(tris);
  // triangles 10 and 11 are the cell (i=1, j=1) pair: (6,7,12) and (6,12,11); their shared edge is 6-12
  const FlipResult tf = FlipEdge(g, tris[10], tris[11]);
  d8test::Check(tf.ok, "interior edge 6-12 of the 5 x 5 terrain flips");
  std::vector<Tri3> flipped = tris;
  flipped[10] = tf.first; flipped[11] = tf.second;
  double plan = 0;
  for (const Tri3& q : flipped) plan += Area(g, q);
  const auto after_use = edge_use(flipped);
  bool boundary_same = true, interior_two = true;
  for (const auto& kv : before_use)
    if (kv.second == 1) boundary_same = boundary_same && after_use.count(kv.first) && after_use.at(kv.first) == 1;
  for (const auto& kv : after_use) {
    if (kv.second == 1) boundary_same = boundary_same && before_use.count(kv.first) && before_use.at(kv.first) == 1;
    else interior_two = interior_two && kv.second == 2;
  }
  d8test::Check(flipped.size() == 32 && Near(plan, 16.0, 1e-12) && boundary_same && interior_two && after_use.count({6, 12}) == 0 && after_use.count({7, 11}) == 1, "5 x 5 terrain after the flip: 32 triangles, plan area 16, same boundary, every interior edge in two triangles, edge 6-12 replaced by 7-11");
  bool all_ccw = true;
  for (const Tri3& q : flipped) all_ccw = all_ccw && Area(g, q) > 0;
  d8test::Check(all_ccw, "all triangles of the flipped terrain are still counter-clockwise (no overlap)");
  d8test::Check(!FlipEdge(g, tris[0], tris[1]).ok == false && !FlipEdge(g, tris[0], tris[2]).ok, "triangles of the same cell flip; the neighbouring triangles 0 and 2 share no edge: refused");
}

// D8-REVIT-MASS-0010 (planar rectangular face): the grid lines along one side of the face by a fixed number of divisions or a fixed distance
// with a justification.
// Number: side 6 in 3 divisions -> 0 2 4 6; side 5 in 4 -> 0 1.25 2.5 3.75 5; 1 division -> the two borders only.
// Distance 3 on a side of 10: Beginning 0 3 6 9 (the last cell 9..10 is the remainder, no line on the border); End 1 4 7 10; Center 2 5 8
// (a line on the middle, then every 3 on both sides). Side 12, distance 3, centre: middle 6, then 3 9 0 12 -> 0 3 6 9 12. Side 7, distance
// 2, centre: 3.5, 1.5, 5.5. Distance 2.5 on 10: 0 2.5 5 7.5 10 (a line exactly on the border is kept). 0.1 on 1.0 gives 11 lines and 0.1 on
// 0.3 gives 4, in spite of binary rounding. A distance longer than the side leaves one line: 0 (Beginning), the side (End), the middle (Center).
D8_EXTRA_TEST(Sq21FaceDivisionByNumberOrDistance) {
  AxisDivision n3; n3.mode = DivideMode::Number; n3.value = 3;
  d8test::Check(NearVec(GridLines(6.0, n3), {0, 2, 4, 6}), "6 in 3 divisions: 0 2 4 6");
  AxisDivision n4 = n3; n4.value = 4;
  d8test::Check(NearVec(GridLines(5.0, n4), {0, 1.25, 2.5, 3.75, 5}), "5 in 4 divisions: 0 1.25 2.5 3.75 5");
  AxisDivision n1 = n3; n1.value = 1;
  d8test::Check(NearVec(GridLines(5.0, n1), {0, 5}), "one division: the two borders");
  n1.justify = Justify::End;
  d8test::Check(NearVec(GridLines(5.0, n1), {0, 5}) && NearVec(GridLines(5.0, n3), {0, 2, 4, 6}) == false, "the justification does not matter for a number of divisions");
  AxisDivision bad = n3;
  bad.value = 0; d8test::Check(GridLines(6.0, bad).empty(), "0 divisions: none");
  bad.value = 2.5; d8test::Check(GridLines(6.0, bad).empty(), "2.5 divisions: none");
  bad.value = -2; d8test::Check(GridLines(6.0, bad).empty(), "-2 divisions: none");
  d8test::Check(GridLines(0.0, n3).empty() && GridLines(-6.0, n3).empty(), "a side of no length: none");

  AxisDivision d; d.mode = DivideMode::Distance; d.value = 3; d.justify = Justify::Beginning;
  d8test::Check(NearVec(GridLines(10.0, d), {0, 3, 6, 9}), "Beginning, 3 on 10: 0 3 6 9");
  d.justify = Justify::End;
  d8test::Check(NearVec(GridLines(10.0, d), {1, 4, 7, 10}), "End, 3 on 10: 1 4 7 10");
  d.justify = Justify::Center;
  d8test::Check(NearVec(GridLines(10.0, d), {2, 5, 8}), "Center, 3 on 10: 2 5 8");
  d8test::Check(NearVec(GridLines(12.0, d), {0, 3, 6, 9, 12}), "Center, 3 on 12: 0 3 6 9 12 (borders hit exactly)");
  d.value = 2;
  d8test::Check(NearVec(GridLines(7.0, d), {1.5, 3.5, 5.5}), "Center, 2 on 7: 1.5 3.5 5.5");
  d.value = 2.5; d.justify = Justify::Beginning;
  d8test::Check(NearVec(GridLines(10.0, d), {0, 2.5, 5, 7.5, 10}), "Beginning, 2.5 on 10: 0 2.5 5 7.5 10");
  d.justify = Justify::End;
  d8test::Check(NearVec(GridLines(10.0, d), {0, 2.5, 5, 7.5, 10}), "End, 2.5 on 10: the same five lines");
  d.value = 0.1; d.justify = Justify::Beginning;
  d8test::Check(GridLines(1.0, d).size() == 11 && Near(GridLines(1.0, d).back(), 1.0, 0.0), "Beginning, 0.1 on 1.0: eleven lines, the last exactly on the border");
  d8test::Check(GridLines(0.3, d).size() == 4, "Beginning, 0.1 on 0.3: four lines");
  d.justify = Justify::End;
  d8test::Check(GridLines(0.3, d).size() == 4 && Near(GridLines(0.3, d).front(), 0.0, 0.0), "End, 0.1 on 0.3: four lines, the first exactly on the border");
  d.value = 20; d.justify = Justify::Beginning;
  d8test::Check(NearVec(GridLines(10.0, d), {0}), "Beginning, a distance of 20 on 10: the single line 0");
  d.justify = Justify::End;
  d8test::Check(NearVec(GridLines(10.0, d), {10}), "End: the single line 10");
  d.justify = Justify::Center;
  d8test::Check(NearVec(GridLines(10.0, d), {5}), "Center: the single line 5");
  d.value = 0;
  d8test::Check(GridLines(10.0, d).empty(), "distance 0: none");
  d.value = -1;
  d8test::Check(GridLines(10.0, d).empty() && GridLines(0.0, d).empty(), "negative distance: none");
  // reference: positions k d from the chosen origin that fall inside the side, found by scanning integer multiples
  int badc = 0;
  for (double ext : {7.0, 10.0, 12.5, 13.0})
    for (double step : {0.5, 1.0, 2.0, 3.0, 4.0})
      for (Justify j : {Justify::Beginning, Justify::End, Justify::Center}) {
        AxisDivision g; g.mode = DivideMode::Distance; g.value = step; g.justify = j;
        std::vector<double> ref;
        const double origin = j == Justify::Beginning ? 0.0 : j == Justify::End ? ext : ext / 2.0;
        for (int k = -60; k <= 60; ++k) {
          const double x = origin + k * step;
          if (j == Justify::Beginning && k < 0) continue;
          if (j == Justify::End && k > 0) continue;
          if (x >= -1e-9 && x <= ext + 1e-9) ref.push_back(x);
        }
        std::sort(ref.begin(), ref.end());
        if (!NearVec(GridLines(ext, g), ref, 1e-9)) ++badc;
      }
  d8test::Check(badc == 0, "60 side, spacing and justification combinations agree with the multiples of the spacing from the chosen origin");
}

// D8-ARCHICAD-EDIT-0046: snap points on an edge at halves, a set number of divisions, a percentage or a fixed distance measured from an endpoint
// or the midpoint (the intervals repeat along the edge; the ends themselves are not offered).
// Edge (0,0,0)-(10,0,0): halves 5; 4 divisions 2.5 5 7.5; 2 divisions just 5; 100 divisions give 99 points; 101 or 1 give none. 30 percent from the
// start 3 6 9, from the end 7 4 1, from the middle 5 -/+ 3 = 2 and 8 (5 -/+ 6 is outside); 25 percent from the start 2.5 5 7.5. 49 percent from the
// middle 0.1 and 9.9; 50 percent from the middle reaches the ends: none; 60 outside. Distance 3: from the start 3 6 9, from the end 7 4 1, from the
// middle 2 8; distance 2.5 from the start 2.5 5 7.5; 4.9 from the middle 0.1 9.9; 5 from the middle reaches the ends; 10 from the start is the end
// point; 12 is outside. More than 1000 points from one reference (0.005 on 10 m) are refused, 0.02 (499 points) is fine.
// Edge (0,0,0)-(3,4,12), length 13: halves (1.5, 2, 6); 6.5 from the start: the same point only; 4 from the end at t = 1/13, 5/13, 9/13.
D8_EXTRA_TEST(Sq21EdgeSnapPointsHalvesDivisionsPercentDistance) {
  const SnapPt a{0, 0, 0}, b{10, 0, 0};
  auto xs = [](const std::vector<SnapPt>& v) { std::vector<double> o; for (const SnapPt& p : v) o.push_back(p.x); return o; };
  EdgeSnapRule r;
  r.kind = EdgeSnapKind::Halves;
  d8test::Check(NearVec(xs(EdgeSnapPoints(a, b, r)), {5}), "halves: the midpoint");
  r.kind = EdgeSnapKind::Divisions; r.value = 4;
  d8test::Check(NearVec(xs(EdgeSnapPoints(a, b, r)), {2.5, 5, 7.5}), "4 divisions: 2.5 5 7.5");
  r.value = 2;
  d8test::Check(NearVec(xs(EdgeSnapPoints(a, b, r)), {5}), "2 divisions: the midpoint");
  r.value = 5;
  d8test::Check(NearVec(xs(EdgeSnapPoints(a, b, r)), {2, 4, 6, 8}), "5 divisions: 2 4 6 8");
  r.value = 100; d8test::Check(EdgeSnapPoints(a, b, r).size() == 99 && Near(EdgeSnapPoints(a, b, r)[0].x, 0.1) && Near(EdgeSnapPoints(a, b, r)[98].x, 9.9), "100 divisions: 99 points from 0.1 to 9.9");
  r.value = 101; d8test::Check(EdgeSnapPoints(a, b, r).empty(), "101 divisions: none");
  r.value = 1; d8test::Check(EdgeSnapPoints(a, b, r).empty(), "1 division: none");
  r.value = 0; d8test::Check(EdgeSnapPoints(a, b, r).empty(), "0 divisions: none");
  r.value = 3.5; d8test::Check(EdgeSnapPoints(a, b, r).empty(), "3.5 divisions: none");
  r.value = -3; d8test::Check(EdgeSnapPoints(a, b, r).empty(), "-3 divisions: none");

  EdgeSnapRule p;
  p.kind = EdgeSnapKind::Percentage; p.value = 30;
  p.from = EdgeRef::Start; d8test::Check(NearVec(xs(EdgeSnapPoints(a, b, p)), {3, 6, 9}), "30 percent from the start: 3 6 9");
  p.from = EdgeRef::End; d8test::Check(NearVec(xs(EdgeSnapPoints(a, b, p)), {1, 4, 7}), "30 percent from the end: 7 4 1, ordered from the first point");
  p.from = EdgeRef::Mid; d8test::Check(NearVec(xs(EdgeSnapPoints(a, b, p)), {2, 8}), "30 percent from the middle: 2 and 8");
  p.value = 25; p.from = EdgeRef::Start; d8test::Check(NearVec(xs(EdgeSnapPoints(a, b, p)), {2.5, 5, 7.5}), "25 percent from the start: 2.5 5 7.5 (100 percent is the end)");
  p.value = 49; p.from = EdgeRef::Mid; d8test::Check(NearVec(xs(EdgeSnapPoints(a, b, p)), {0.1, 9.9}), "49 percent from the middle: 0.1 and 9.9");
  p.value = 50; d8test::Check(EdgeSnapPoints(a, b, p).empty(), "50 percent from the middle reaches the ends: none");
  p.value = 60; d8test::Check(EdgeSnapPoints(a, b, p).empty(), "60 percent from the middle falls outside: none");
  p.value = 60; p.from = EdgeRef::Start; d8test::Check(NearVec(xs(EdgeSnapPoints(a, b, p)), {6}), "60 percent from the start: 6");
  p.value = 0; d8test::Check(EdgeSnapPoints(a, b, p).empty(), "0 percent: none");
  p.value = 100; d8test::Check(EdgeSnapPoints(a, b, p).empty(), "100 percent: none");
  p.value = -5; d8test::Check(EdgeSnapPoints(a, b, p).empty(), "-5 percent: none");
  p.value = 150; d8test::Check(EdgeSnapPoints(a, b, p).empty(), "150 percent: none");

  EdgeSnapRule d;
  d.kind = EdgeSnapKind::Distance; d.value = 3;
  d.from = EdgeRef::Start; d8test::Check(NearVec(xs(EdgeSnapPoints(a, b, d)), {3, 6, 9}), "3 from the start: 3 6 9");
  d.from = EdgeRef::End; d8test::Check(NearVec(xs(EdgeSnapPoints(a, b, d)), {1, 4, 7}), "3 from the end: 1 4 7");
  d.from = EdgeRef::Mid; d8test::Check(NearVec(xs(EdgeSnapPoints(a, b, d)), {2, 8}), "3 from the middle: 2 and 8");
  d.value = 2.5; d.from = EdgeRef::Start; d8test::Check(NearVec(xs(EdgeSnapPoints(a, b, d)), {2.5, 5, 7.5}), "2.5 from the start: 2.5 5 7.5, not the end point 10");
  d.from = EdgeRef::Mid; d8test::Check(NearVec(xs(EdgeSnapPoints(a, b, d)), {2.5, 7.5}), "2.5 from the middle: 2.5 and 7.5, the next pair 0 and 10 are the ends");
  d.value = 4.9; d8test::Check(NearVec(xs(EdgeSnapPoints(a, b, d)), {0.1, 9.9}, 1e-9), "4.9 from the middle: 0.1 and 9.9");
  d.value = 5; d8test::Check(EdgeSnapPoints(a, b, d).empty(), "5 from the middle reaches both ends: none");
  d.from = EdgeRef::Start; d.value = 10; d8test::Check(EdgeSnapPoints(a, b, d).empty(), "10 from the start is the end point: none");
  d.value = 12; d8test::Check(EdgeSnapPoints(a, b, d).empty(), "12 from the start is outside: none");
  d.value = 9.9; d8test::Check(NearVec(xs(EdgeSnapPoints(a, b, d)), {9.9}, 1e-9), "9.9 from the start: 9.9");
  d.value = 0; d8test::Check(EdgeSnapPoints(a, b, d).empty(), "distance 0: none");
  d.value = -2; d8test::Check(EdgeSnapPoints(a, b, d).empty(), "negative distance: none");
  d.value = 0.02; d.from = EdgeRef::Start; d8test::Check(EdgeSnapPoints(a, b, d).size() == 499, "0.02 on 10 m: 499 points");
  d.from = EdgeRef::Mid; d8test::Check(EdgeSnapPoints(a, b, d).size() == 498, "0.02 on 10 m from the middle: 249 on each side");
  d.value = 0.005; d.from = EdgeRef::Start; d8test::Check(EdgeSnapPoints(a, b, d).empty(), "0.005 on 10 m would give 1999 points: refused");
  d.from = EdgeRef::End; d8test::Check(EdgeSnapPoints(a, b, d).empty(), "likewise from the end");
  d.value = 2.5; d.from = EdgeRef::Start;
  std::vector<SnapPt> rv = EdgeSnapPoints(b, a, d);
  d8test::Check(rv.size() == 3 && Near(rv[0].x, 7.5) && Near(rv[1].x, 5.0) && Near(rv[2].x, 2.5), "the order follows the edge direction: 7.5, 5, 2.5");
  EdgeSnapRule hz, dv;
  hz.kind = EdgeSnapKind::Halves;
  dv.kind = EdgeSnapKind::Divisions; dv.value = 4;
  d8test::Check(EdgeSnapPoints(a, a, hz).empty() && EdgeSnapPoints(a, a, dv).empty() && EdgeSnapPoints(a, a, d).empty(), "an edge of no length: none for halves, divisions and distances");

  // an edge that does not start at the origin: (1,2,3)-(4,6,15), direction (3,4,12), length 13
  const SnapPt sa{1, 2, 3}, sb{4, 6, 15};
  EdgeSnapRule so;
  so.kind = EdgeSnapKind::Halves;
  std::vector<SnapPt> sp = EdgeSnapPoints(sa, sb, so);
  d8test::Check(sp.size() == 1 && Near(sp[0].x, 2.5) && Near(sp[0].y, 4.0) && Near(sp[0].z, 9.0), "edge (1,2,3)-(4,6,15): the midpoint is (2.5, 4, 9)");
  so.kind = EdgeSnapKind::Divisions; so.value = 13;
  sp = EdgeSnapPoints(sa, sb, so);
  d8test::Check(sp.size() == 12 && Near(sp[0].x, 1.0 + 3.0 / 13.0) && Near(sp[0].y, 2.0 + 4.0 / 13.0) && Near(sp[0].z, 3.0 + 12.0 / 13.0) && Near(sp[11].x, 1.0 + 36.0 / 13.0) && Near(sp[11].y, 2.0 + 48.0 / 13.0) && Near(sp[11].z, 3.0 + 144.0 / 13.0), "13 divisions of the shifted edge: first (1 + 3/13, 2 + 4/13, 3 + 12/13), last 12/13 of the way");
  so.kind = EdgeSnapKind::Distance; so.value = 6.5; so.from = EdgeRef::End;
  sp = EdgeSnapPoints(sa, sb, so);
  d8test::Check(sp.size() == 1 && Near(sp[0].x, 2.5) && Near(sp[0].y, 4.0) && Near(sp[0].z, 9.0), "6.5 from the end of the shifted edge is the midpoint");
  // short edges: length 1 and length 0.5
  const SnapPt ua{0, 0, 0}, ub{1, 0, 0}, uc{0.5, 0, 0};
  EdgeSnapRule us;
  us.kind = EdgeSnapKind::Halves;
  d8test::Check(EdgeSnapPoints(ua, ub, us).size() == 1 && Near(EdgeSnapPoints(ua, ub, us)[0].x, 0.5) && EdgeSnapPoints(ua, uc, us).size() == 1 && Near(EdgeSnapPoints(ua, uc, us)[0].x, 0.25), "edges of length 1 and 0.5 have a midpoint: 0.5 and 0.25");
  us.kind = EdgeSnapKind::Distance; us.value = 0.25; us.from = EdgeRef::Start;
  d8test::Check(EdgeSnapPoints(ua, ub, us).size() == 3 && Near(EdgeSnapPoints(ua, ub, us)[1].x, 0.5), "0.25 from the start of a 1 m edge: 0.25 0.5 0.75");
  EdgeSnapRule u99;
  u99.kind = EdgeSnapKind::Percentage; u99.value = 99; u99.from = EdgeRef::Start;
  d8test::Check(NearVec(xs(EdgeSnapPoints(a, b, u99)), {9.9}, 1e-9), "99 percent from the start: 9.9");

  const SnapPt c{0, 0, 0}, e{3, 4, 12};
  EdgeSnapRule h;
  h.kind = EdgeSnapKind::Halves;
  std::vector<SnapPt> hp = EdgeSnapPoints(c, e, h);
  d8test::Check(hp.size() == 1 && Near(hp[0].x, 1.5) && Near(hp[0].y, 2.0) && Near(hp[0].z, 6.0), "3D edge of length 13: the midpoint (1.5, 2, 6)");
  EdgeSnapRule s;
  s.kind = EdgeSnapKind::Distance; s.value = 6.5; s.from = EdgeRef::Start;
  hp = EdgeSnapPoints(c, e, s);
  d8test::Check(hp.size() == 1 && Near(hp[0].x, 1.5) && Near(hp[0].y, 2.0) && Near(hp[0].z, 6.0), "6.5 from the start of the 3D edge is the same point only");
  s.value = 4; s.from = EdgeRef::End;
  hp = EdgeSnapPoints(c, e, s);
  d8test::Check(hp.size() == 3 && Near(hp[0].x, 3.0 / 13.0) && Near(hp[0].y, 4.0 / 13.0) && Near(hp[0].z, 12.0 / 13.0) && Near(hp[1].x, 15.0 / 13.0) && Near(hp[1].z, 60.0 / 13.0) && Near(hp[2].x, 27.0 / 13.0) && Near(hp[2].y, 36.0 / 13.0) && Near(hp[2].z, 108.0 / 13.0), "4 from the end of the 3D edge: t = 1/13, 5/13, 9/13");
  s.kind = EdgeSnapKind::Divisions; s.value = 13;
  hp = EdgeSnapPoints(c, e, s);
  bool ok13 = hp.size() == 12;
  for (size_t k = 0; ok13 && k < hp.size(); ++k) ok13 = Near(hp[k].x, 3.0 * (k + 1) / 13.0) && Near(hp[k].y, 4.0 * (k + 1) / 13.0) && Near(hp[k].z, 12.0 * (k + 1) / 13.0);
  d8test::Check(ok13, "13 divisions of the 3D edge: 12 points every unit of length");
}

// D8-ARCHICAD-ATTRIB-0035 (story stack): stories have a name, an elevation and a height to the story above; changing a height shifts all
// stories above, changing an elevation moves one story only.
// Ground 0 (height 3.0), First 3.0 (3.2), Second 6.2 (3.0), Roof 9.2 (2.0, top).
// Height of First 3.5: +0.3 for Second and Roof -> 6.5 and 9.5, First and Ground stay. Height of Ground 2.5: -0.5 -> 2.5 / 5.7 / 8.7 for
// First / Second / Roof. Height of Roof 4.0: nothing above, only its height. Elevation of Second 6.0: only Second moves; First's
// height becomes 6.0 - 3.0 = 3.0, Second's 9.2 - 6.0 = 3.2; Ground and Roof keep their elevations. Elevation of Ground -1.0: its
// height 3.0 - (-1) = 4.0. Elevation of Roof 12: Second's height 12 - 6.2 = 5.8. After every change elevation(i + 1) = elevation(i) + height(i).
D8_EXTRA_TEST(Sq21StoryStackHeightShiftsAboveElevationMovesOne) {
  auto fresh = [](StoryStack& s) { return s.Build({"Ground", "First", "Second", "Roof"}, 0.0, {3.0, 3.2, 3.0, 2.0}); };
  auto chained = [](const StoryStack& s) {
    bool ok = true;
    const auto& v = s.Stories();
    for (size_t i = 0; i + 1 < v.size(); ++i) ok = ok && Near(v[i + 1].elevation, v[i].elevation + v[i].height);
    return ok;
  };
  auto elev = [](const StoryStack& s) { std::vector<double> o; for (const Story& t : s.Stories()) o.push_back(t.elevation); return o; };
  auto hgt = [](const StoryStack& s) { std::vector<double> o; for (const Story& t : s.Stories()) o.push_back(t.height); return o; };
  StoryStack s;
  d8test::Check(fresh(s) && NearVec(elev(s), {0.0, 3.0, 6.2, 9.2}) && NearVec(hgt(s), {3.0, 3.2, 3.0, 2.0}) && chained(s), "built stack: elevations 0 3.0 6.2 9.2");
  d8test::Check(s.Index("Second") == 2 && s.Index("Nowhere") == -1, "stories are found by name");
  d8test::Check(s.SetHeight("First", 3.5) && NearVec(elev(s), {0.0, 3.0, 6.5, 9.5}) && NearVec(hgt(s), {3.0, 3.5, 3.0, 2.0}) && chained(s), "height of First 3.5: Second and Roof move up by 0.3");
  fresh(s);
  d8test::Check(s.SetHeight("Ground", 2.5) && NearVec(elev(s), {0.0, 2.5, 5.7, 8.7}) && chained(s), "height of Ground 2.5: everything above moves down by 0.5");
  fresh(s);
  d8test::Check(s.SetHeight("Roof", 4.0) && NearVec(elev(s), {0.0, 3.0, 6.2, 9.2}) && NearVec(hgt(s), {3.0, 3.2, 3.0, 4.0}), "height of the top story: nothing above moves");
  d8test::Check(!s.SetHeight("Roof", 0.0) && !s.SetHeight("Roof", -1.0) && !s.SetHeight("Nowhere", 3.0) && NearVec(hgt(s), {3.0, 3.2, 3.0, 4.0}), "height 0, a negative height or an unknown story: refused, nothing changes");
  fresh(s);
  d8test::Check(s.SetElevation("Second", 6.0) && NearVec(elev(s), {0.0, 3.0, 6.0, 9.2}) && NearVec(hgt(s), {3.0, 3.0, 3.2, 2.0}) && chained(s), "elevation of Second 6.0: only Second moves, the heights of First and Second follow");
  fresh(s);
  d8test::Check(s.SetElevation("Ground", -1.0) && NearVec(elev(s), {-1.0, 3.0, 6.2, 9.2}) && NearVec(hgt(s), {4.0, 3.2, 3.0, 2.0}) && chained(s), "elevation of Ground -1.0: its height becomes 4.0");
  fresh(s);
  d8test::Check(s.SetElevation("Roof", 12.0) && NearVec(elev(s), {0.0, 3.0, 6.2, 12.0}) && NearVec(hgt(s), {3.0, 3.2, 5.8, 2.0}) && chained(s), "elevation of Roof 12: the height of Second becomes 5.8");
  fresh(s);
  d8test::Check(!s.SetElevation("Second", 3.0) && !s.SetElevation("Second", 2.0) && !s.SetElevation("Second", 9.2) && !s.SetElevation("Second", 9.3), "a story may not reach or pass its neighbours");
  d8test::Check(!s.SetElevation("Ground", 3.0) && !s.SetElevation("Roof", 6.2) && !s.SetElevation("Roof", 5.0) && !s.SetElevation("Nowhere", 1.0), "bottom and top story limits, unknown story");
  d8test::Check(NearVec(elev(s), {0.0, 3.0, 6.2, 9.2}) && NearVec(hgt(s), {3.0, 3.2, 3.0, 2.0}), "refused changes leave the stack as it was");
  d8test::Check(s.SetElevation("Second", 3.0001) && s.SetElevation("Second", 9.1999), "just inside the neighbours is allowed");
  fresh(s);
  d8test::Check(s.Rename("Ground", "Level 0") && s.Index("Level 0") == 0 && s.Index("Ground") == -1 && NearVec(elev(s), {0.0, 3.0, 6.2, 9.2}), "renaming keeps the elevations");
  d8test::Check(!s.Rename("Roof", "Level 0") && !s.Rename("Roof", "Second") && s.Index("Roof") == 3, "renaming Roof to the name of the first or the third story is refused");
  d8test::Check(!s.Rename("Level 0", "First") && !s.Rename("Level 0", "") && !s.Rename("Nowhere", "X") && s.Rename("Level 0", "Level 0"), "a name already used, an empty name, an unknown story are refused; the same name is fine");
  StoryStack t;
  d8test::Check(!t.Build({}, 0, {}) && !t.Build({"A", "B"}, 0, {3.0}) && !t.Build({"A", "A"}, 0, {3.0, 3.0}) && !t.Build({"", "B"}, 0, {3.0, 3.0}) && !t.Build({"A", "B"}, 0, {3.0, 0.0}), "empty, mismatched, duplicated or empty names, zero height: refused");
  d8test::Check(t.Build({"B1", "G"}, -3.5, {3.5, 3.0}) && NearVec(elev(t), {-3.5, 0.0}) && chained(t), "a stack starting below zero: -3.5 and 0.0");
  d8test::Check(t.Build({"A", "B", "C"}, 0.0, {0.5, 0.75, 1.0}) && NearVec(elev(t), {0.0, 0.5, 1.25}) && t.SetHeight("A", 0.25) && NearVec(elev(t), {0.0, 0.25, 1.0}), "heights below 1 are fine: 0.5 0.75 1.0, then A to 0.25 moves B and C down by 0.25");
}

// D8-REVIT-PARAM-0034: the instance Mark numbers each placed element within its category, increasing by one per placement, and the program
// warns but still permits a value already used by another element.
// Walls w1 w2 get 1 2, a door gets 1 (the counter is per category). Setting w2 to "1" is accepted with a warning (w1 has it); setting it
// to "7" is accepted without a warning; the third wall placed gets 3 (the counter only counts placements). With w1 set to "4", the
// next wall placed gets 4 and the warning. A door set to "3" gets no warning although the third wall holds "3": other category.
// A placement of an id that exists, or with an empty id or category, is refused and does not use up a number.
D8_EXTRA_TEST(Sq21MarksCountPerCategoryAndWarnOnDuplicate) {
  MarkRegistry m;
  MarkResult r = m.Place("w1", "Walls");
  d8test::Check(r.ok && r.mark == "1" && !r.duplicate, "first wall: mark 1");
  r = m.Place("w2", "Walls");
  d8test::Check(r.ok && r.mark == "2" && !r.duplicate, "second wall: mark 2");
  r = m.Place("d1", "Doors");
  d8test::Check(r.ok && r.mark == "1" && !r.duplicate, "first door: mark 1, the counter is per category");
  r = m.SetMark("w2", "1");
  d8test::Check(r.ok && r.duplicate && r.mark == "1" && m.Mark("w2") == "1", "w2 set to 1 while w1 has it: accepted with a warning, the answer carries the mark");
  r = m.SetMark("w2", "7");
  d8test::Check(r.ok && !r.duplicate && r.mark == "7" && m.Mark("w2") == "7", "w2 set to 7: accepted, no warning");
  r = m.SetMark("w2", "7");
  d8test::Check(r.ok && !r.duplicate, "setting a mark to the value the element already has is not a duplicate");
  r = m.Place("w3", "Walls");
  d8test::Check(r.ok && r.mark == "3" && !r.duplicate, "third wall: mark 3, manual edits do not move the counter");
  r = m.SetMark("d1", "3");
  d8test::Check(r.ok && !r.duplicate, "door set to 3: a wall holds 3, but in another category: no warning");
  r = m.SetMark("w1", "4");
  d8test::Check(r.ok && !r.duplicate, "w1 set to 4");
  r = m.Place("w4", "Walls");
  d8test::Check(r.ok && r.mark == "4" && r.duplicate && m.Mark("w4") == "4" && m.Mark("w1") == "4", "fourth wall gets 4 although w1 holds it: placed with a warning");
  r = m.Place("w4", "Walls");
  d8test::Check(!r.ok && m.Mark("w4") == "4", "placing an existing id again is refused");
  r = m.Place("w5", "Walls");
  d8test::Check(r.ok && r.mark == "5", "the refused placement did not use up a number: next wall 5");
  d8test::Check(!m.Place("", "Walls").ok && !m.Place("w6", "").ok, "an empty id or category is refused");
  r = m.Place("w6", "Walls");
  d8test::Check(r.ok && r.mark == "6", "and neither used up a number: next wall 6");
  d8test::Check(!m.SetMark("nobody", "1").ok && !m.SetMark("w1", "").ok && m.Mark("w1") == "4" && m.Mark("nobody").empty(), "an unknown element or an empty mark is refused");
  r = m.Place("d2", "Doors");
  d8test::Check(r.ok && r.mark == "2", "second door: mark 2");
  for (int k = 7; k <= 12; ++k) r = m.Place("w" + std::to_string(k), "Walls");
  d8test::Check(r.ok && r.mark == "12", "marks keep counting past 9: twelfth wall is 12");
}
