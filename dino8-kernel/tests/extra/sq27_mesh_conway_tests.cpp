// SQ27 mesh squad: Conway operators (dual, ambo, kis, truncate) of dino8/kernel/mesh_sq27.h. Expected counts are the closed-form ones of the named polyhedra (cuboctahedron,
// truncated cube, tetrakis hexahedron, octahedron, ...), expected volumes come from cutting or adding simple pieces to a cube of known size, never from the code under test.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <map>
#include <set>
#include <stdexcept>
#include <vector>

#include "dino8/kernel/mesh_sq27.h"
#include "sq27_mesh_support.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel;
using sq27::Cube;
using sq27::Dist;
using sq27::Euler;
using sq27::Grid;
using sq27::Near;
using sq27::Octahedron;
using sq27::P;
using sq27::PentagonalPrism;
using sq27::Tetrahedron;

struct Counts {
  int v, e, f;
};

Counts CountsOf(const FaceMesh& m) { return Counts{sq27::UsedVertices(m), static_cast<int>(sq27::EdgeSet(m).size()), static_cast<int>(m.faces.size())}; }

std::map<size_t, int> SizeHistogram(const FaceMesh& m) {
  std::map<size_t, int> h;
  for (const auto& f : m.faces) h[f.size()] += 1;
  return h;
}

bool HasPoint(const FaceMesh& m, double x, double y, double z, double tol) {
  for (const Point3d& p : m.vertices) {
    if (Near(p.x, x, tol) && Near(p.y, y, tol) && Near(p.z, z, tol)) return true;
  }
  return false;
}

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

// Every face is a closed ring of a closed mesh whose directed edges pair up, with positive volume: counter-clockwise seen from outside.
bool ClosedOutward(const FaceMesh& m) { return sq27::ClosedAndConsistent(m) && sq27::SignedVolume(m) > 0.0 && ValidateManifold(m).Manifold(); }
}  // namespace

// Clause list for the dual and ambo operators (row D8-GH-PLANKTON-7406, first half): (1) the dual of a closed mesh has one vertex per face at the mean of the face's corners and
// one face per vertex through the faces around it counter-clockwise, so counts swap (V, E, F) -> (F, E, V): cube -> octahedron (6, 12, 8; vertices (+-1,0,0)... exactly; all
// faces triangles; volume 4/3), octahedron -> cube of half-edge 1/3 (8, 12, 6; volume 8/27), tetrahedron -> tetrahedron (4, 6, 4) with corners at -1/3 of the originals, pentagonal
// prism -> pentagonal bipyramid (7, 15, 10, ten triangles) with its apexes at the pentagon centres; every result closed, consistent and outward;
// (2) the dual of a mesh with a boundary has a face only for its interior vertices (2 x 2 grid: 4 vertices, 1 face of 4 corners, the 4 face centres counter-clockwise);
// (3) ambo puts a vertex on every edge midpoint and gives V' = E, F' = V + F, E' = 2 E: cube -> cuboctahedron (12, 24, 14; the vertices are the permutations of (+-1, +-1, 0); 6
// squares of area 2 and 8 equilateral triangles of area sqrt(3)/2; volume 8 - 8/6 = 20/3 as the cube less eight corner tetrahedra of leg 1); tetrahedron -> octahedron (6, 12, 8);
// (4) ambo of a mesh with a boundary gives a face for every input face and only for the interior vertices (2 x 2 grid: 12 vertices, 4 + 1 faces); (5) a mesh that is not manifold
// is refused with std::invalid_argument.
D8_EXTRA_TEST(Sq27ConwayDualAndAmboHaveTheClosedFormCounts) {
  {
    const FaceMesh d = ConwayDual(Cube());
    const Counts c = CountsOf(d);
    d8test::Check(c.v == 6 && c.e == 12 && c.f == 8, "dual of the cube: 6 vertices, 12 edges, 8 faces (the octahedron)");
    d8test::Check(SizeHistogram(d) == std::map<size_t, int>({{3, 8}}), "dual of the cube: eight triangles");
    d8test::Check(d.vertices.size() == 6 && Near(d.vertices[0].z, -1, 1e-15) && Near(d.vertices[0].x, 0, 1e-15) && Near(d.vertices[1].z, 1, 1e-15) && Near(d.vertices[2].y, -1, 1e-15) && Near(d.vertices[3].y, 1, 1e-15) && Near(d.vertices[4].x, -1, 1e-15) && Near(d.vertices[5].x, 1, 1e-15),
                  "dual of the cube: vertex i is the centre of face i (bottom, top, y-, y+, x-, x+)");
    d8test::Check(ClosedOutward(d) && Near(sq27::SignedVolume(d), 4.0 / 3.0, 1e-12), "dual of the cube: closed, outward, volume 4/3 of the octahedron");
    // the face of cube corner 7 (1,1,1) runs through the centres of the top, x+ and y+ faces: ids 1, 5, 3 in counter-clockwise order
    bool found = false;
    for (const auto& f : d.faces) {
      if (f == std::vector<int>({1, 5, 3})) found = true;
    }
    d8test::Check(found, "dual of the cube: the face for corner 7 is {1, 5, 3} (top, x+, y+ counter-clockwise)");
  }
  {
    const FaceMesh dd = ConwayDual(ConwayDual(Cube()));
    const Counts c = CountsOf(dd);
    d8test::Check(c.v == 8 && c.e == 12 && c.f == 6 && SizeHistogram(dd) == std::map<size_t, int>({{4, 6}}), "dual of the dual of the cube: 8 vertices, 12 edges, six quads");
    bool corners = true;
    for (const Point3d& p : dd.vertices) {
      if (!(Near(std::abs(p.x), 1.0 / 3.0, 1e-14) && Near(std::abs(p.y), 1.0 / 3.0, 1e-14) && Near(std::abs(p.z), 1.0 / 3.0, 1e-14))) corners = false;
    }
    d8test::Check(corners && ClosedOutward(dd) && Near(sq27::SignedVolume(dd), 8.0 / 27.0, 1e-13), "dual of the dual: a cube with corners (+-1/3, +-1/3, +-1/3), volume 8/27");
  }
  {
    const FaceMesh d = ConwayDual(Octahedron());
    d8test::Check(CountsOf(d).v == 8 && CountsOf(d).e == 12 && CountsOf(d).f == 6 && SizeHistogram(d) == std::map<size_t, int>({{4, 6}}) && ClosedOutward(d), "dual of the octahedron: 8 vertices, 12 edges, 6 quads, outward");
    d8test::Check(HasPoint(d, 1.0 / 3, 1.0 / 3, 1.0 / 3, 1e-14) && HasPoint(d, -1.0 / 3, 1.0 / 3, -1.0 / 3, 1e-14), "dual of the octahedron: the vertices are the face centres (+-1/3, +-1/3, +-1/3)");
  }
  {
    const FaceMesh d = ConwayDual(Tetrahedron());
    d8test::Check(CountsOf(d).v == 4 && CountsOf(d).e == 6 && CountsOf(d).f == 4 && ClosedOutward(d), "dual of the tetrahedron: 4, 6, 4, outward");
    // face {1,2,3} (opposite corner 0 = (1,1,1)) has centre (-1/3, -1/3, -1/3)
    d8test::Check(Near(d.vertices[0].x, -1.0 / 3, 1e-15) && Near(d.vertices[0].y, -1.0 / 3, 1e-15) && Near(d.vertices[0].z, -1.0 / 3, 1e-15), "dual of the tetrahedron: vertex 0 is the centre of face {1,2,3}, (-1/3, -1/3, -1/3)");
  }
  {
    const FaceMesh d = ConwayDual(PentagonalPrism());
    d8test::Check(CountsOf(d).v == 7 && CountsOf(d).e == 15 && CountsOf(d).f == 10 && SizeHistogram(d) == std::map<size_t, int>({{3, 10}}) && ClosedOutward(d), "dual of the pentagonal prism: 7 vertices, 15 edges, 10 triangles (a pentagonal bipyramid), outward");
    d8test::Check(Near(d.vertices[0].z, 0.0, 1e-15) && Near(d.vertices[0].x, 0.0, 1e-14) && Near(d.vertices[1].z, 1.0, 1e-15) && Near(d.vertices[2].z, 0.5, 1e-15), "dual of the pentagonal prism: the pentagon centres are on the axis at z = 0 and 1, the side centres at z = 1/2");
  }
  {
    const FaceMesh d = ConwayDual(Grid(2));
    d8test::Check(d.vertices.size() == 4 && d.faces.size() == 1 && d.faces[0] == std::vector<int>({0, 1, 3, 2}), "dual of the 2 x 2 grid: 4 face centres and one face for the interior vertex, counter-clockwise {0,1,3,2}");
    d8test::Check(Near(d.vertices[3].x, 1.5, 1e-15) && Near(d.vertices[3].y, 1.5, 1e-15) && Near(sq27::TotalAreaOf(d), 1.0, 1e-14), "dual of the 2 x 2 grid: the face is the unit square through the centres (0.5,0.5) .. (1.5,1.5)");
  }
  {
    const FaceMesh a = ConwayAmbo(Cube());
    const Counts c = CountsOf(a);
    d8test::Check(c.v == 12 && c.e == 24 && c.f == 14, "ambo of the cube: 12 vertices, 24 edges, 14 faces (the cuboctahedron)");
    d8test::Check(SizeHistogram(a) == std::map<size_t, int>({{3, 8}, {4, 6}}), "ambo of the cube: 8 triangles and 6 squares");
    bool all_perm = a.vertices.size() == 12;
    for (const Point3d& p : a.vertices) {
      const double q[3] = {std::abs(p.x), std::abs(p.y), std::abs(p.z)};
      int ones = 0, zeros = 0;
      for (const double w : q) {
        if (Near(w, 1.0, 1e-15)) ones += 1;
        if (Near(w, 0.0, 1e-15)) zeros += 1;
      }
      if (ones != 2 || zeros != 1) all_perm = false;
    }
    d8test::Check(all_perm, "ambo of the cube: every vertex is a permutation of (+-1, +-1, 0)");
    d8test::Check(ClosedOutward(a) && Near(sq27::SignedVolume(a), 20.0 / 3.0, 1e-12), "ambo of the cube: closed, outward, volume 8 - 8 x 1/6 = 20/3");
    int sq = 0, tri = 0;
    bool areas = true;
    for (const auto& f : a.faces) {
      const double ar = sq27::FaceAreaOf(a, f);
      if (f.size() == 4) {
        sq += 1;
        if (!Near(ar, 2.0, 1e-13)) areas = false;
      } else {
        tri += 1;
        if (!Near(ar, std::sqrt(3.0) / 2.0, 1e-13)) areas = false;
      }
    }
    d8test::Check(sq == 6 && tri == 8 && areas, "ambo of the cube: the squares have area 2 and the triangles sqrt(3)/2");
    // The first edge met walking the faces is 0 -> 2 of the bottom face: midpoint (-1, 0, -1).
    d8test::Check(Near(a.vertices[0].x, -1.0, 1e-15) && Near(a.vertices[0].y, 0.0, 1e-15) && Near(a.vertices[0].z, -1.0, 1e-15), "ambo of the cube: edges are numbered by first use, edge 0 is 0-2 with midpoint (-1, 0, -1)");
    d8test::Check(a.faces[0] == std::vector<int>({0, 1, 2, 3}), "ambo of the cube: the bottom face becomes the square through its four edge midpoints, edges 0, 1, 2, 3");
  }
  {
    const FaceMesh a = ConwayAmbo(Tetrahedron());
    d8test::Check(CountsOf(a).v == 6 && CountsOf(a).e == 12 && CountsOf(a).f == 8 && SizeHistogram(a) == std::map<size_t, int>({{3, 8}}) && ClosedOutward(a), "ambo of the tetrahedron: the octahedron (6, 12, 8), outward");
    // the edge midpoints of the tetrahedron are (+-1, 0, 0), (0, +-1, 0), (0, 0, +-1): volume 4/3
    d8test::Check(Near(sq27::SignedVolume(a), 4.0 / 3.0, 1e-12) && HasPoint(a, 1, 0, 0, 1e-15) && HasPoint(a, 0, 0, -1, 1e-15), "ambo of the tetrahedron: the vertices are +-e_x, +-e_y, +-e_z, volume 4/3");
  }
  {
    const FaceMesh a = ConwayAmbo(Grid(2));
    d8test::Check(a.vertices.size() == 12 && a.faces.size() == 5, "ambo of the 2 x 2 grid: 12 edge midpoints, 4 faces plus one for the interior vertex");
    d8test::Check(SizeHistogram(a) == std::map<size_t, int>({{4, 5}}) && Near(sq27::TotalAreaOf(a), 4 * 0.5 + 0.5, 1e-14), "ambo of the 2 x 2 grid: five quads, each of the four old faces gives a diamond of area 1/2 and the vertex face a diamond of area 1/2");
  }
  {
    FaceMesh fin = Cube();
    fin.vertices.push_back(P(0, -2, 0));
    fin.faces.push_back({0, 1, 8});
    d8test::Check(Throws([&] { ConwayDual(fin); }) && Throws([&] { ConwayAmbo(fin); }), "dual and ambo refuse a mesh that is not manifold");
  }
}

// Clause list for the kis and truncate operators (row D8-GH-PLANKTON-7406, second half): (1) kis replaces every face with n >= min_sides corners by n triangles to an apex at the
// mean of the corners moved `height` along the unit normal: cube with height 0 -> 14 vertices, 36 edges, 24 triangles; with height h the volume is 8 + 6 (4 h / 3) = 8 + 8 h
// (h = 1/2 gives 12, h = -1/2 digs in and gives 4) and each triangle has the area of a pyramid face; the apex of the top face is (0, 0, 1 + h); the old vertices keep their ids;
// (2) min_sides leaves smaller faces alone: pentagonal prism with min_sides 5 splits only the two pentagons (12 vertices, 15 faces: 10 triangles + 5 quads), with 4 splits all seven
// faces (17 vertices, 30 triangles... 5 + 5 + 4 x 5 = 30), with 6 changes nothing; (3) kis refuses a height that is not finite and min_sides below 3; (4) truncate cuts every corner at
// the fraction t of each edge: cube with t = 1 - sqrt(2)/2 gives the Archimedean truncated cube (24, 36, 14: six octagons and eight triangles, all 36 edges of the same length
// 2 (sqrt(2) - 1)) and for any t the volume 8 - (4/3)(2 t)^3; the tetrahedron gives 12 vertices, 18 edges, 8 faces (4 hexagons and 4 triangles); the octahedron gives 24, 36, 14
// (six squares and eight octagons); (5) truncate of the 2 x 2 grid gives 24 vertices and 4 octagons plus one square for the interior vertex; (6) t at or below 0, at or above 0.5,
// or NaN is refused, as is a mesh that is not manifold.
D8_EXTRA_TEST(Sq27ConwayKisAndTruncateHaveTheClosedFormShapes) {
  {
    const FaceMesh k = ConwayKis(Cube());
    const Counts c = CountsOf(k);
    d8test::Check(c.v == 14 && c.e == 36 && c.f == 24 && SizeHistogram(k) == std::map<size_t, int>({{3, 24}}), "kis of the cube: 14 vertices, 36 edges, 24 triangles");
    d8test::Check(ClosedOutward(k) && Near(sq27::SignedVolume(k), 8.0, 1e-12) && Near(sq27::TotalAreaOf(k), 24.0, 1e-12), "kis with height 0: the same cube, volume 8, area 24, outward");
    d8test::Check(Near(k.vertices[0].x, -1.0, 0) && k.vertices.size() == 14 && Near(k.vertices[8].z, -1.0, 1e-15) && Near(k.vertices[9].z, 1.0, 1e-15) && Near(k.vertices[8].x, 0.0, 1e-15), "kis: the old vertices keep their ids and the apexes follow in face order (bottom centre first)");
    const FaceMesh up = ConwayKis(Cube(), 0.5);
    d8test::Check(Near(up.vertices[9].z, 1.5, 1e-15) && Near(up.vertices[8].z, -1.5, 1e-15) && Near(up.vertices[13].x, 1.5, 1e-15), "kis with height 1/2: the top apex is at (0, 0, 1.5), the bottom apex at z = -1.5, the x+ apex at x = 1.5");
    d8test::Check(ClosedOutward(up) && Near(sq27::SignedVolume(up), 12.0, 1e-12), "kis with height 1/2: volume 8 + 6 (4 x 0.5 / 3) = 12");
    // each triangle: base 2, slant height sqrt(1 + h^2) -> area sqrt(1 + 0.25); total 24 sqrt(1.25)
    d8test::Check(Near(sq27::TotalAreaOf(up), 24.0 * std::sqrt(1.25), 1e-12), "kis with height 1/2: 24 triangles of area sqrt(1.25)");
    const FaceMesh in = ConwayKis(Cube(), -0.5);
    d8test::Check(Near(sq27::SignedVolume(in), 4.0, 1e-12) && Near(in.vertices[9].z, 0.5, 1e-15), "kis with height -1/2: the apexes dig in, volume 8 - 4 = 4, top apex at z = 0.5");
  }
  {
    const FaceMesh t = ConwayKis(Tetrahedron(), 0.0);
    d8test::Check(CountsOf(t).v == 8 && CountsOf(t).e == 18 && CountsOf(t).f == 12 && ClosedOutward(t), "kis of the tetrahedron: 8, 18, 12");
    // the apex above face {1,2,3} moved out by h along the unit normal (-1,-1,-1)/sqrt(3) from the centre (-1/3,-1/3,-1/3)
    const FaceMesh t2 = ConwayKis(Tetrahedron(), std::sqrt(3.0));
    d8test::Check(Near(t2.vertices[4].x, -1.0 / 3 - 1.0, 1e-14) && Near(t2.vertices[4].y, -1.0 / 3 - 1.0, 1e-14) && Near(t2.vertices[4].z, -1.0 / 3 - 1.0, 1e-14), "kis of the tetrahedron: the apex is the face centre moved outward along the face normal by the height");
  }
  {
    const FaceMesh prism = PentagonalPrism();
    const FaceMesh five = ConwayKis(prism, 0.0, 5);
    d8test::Check(CountsOf(five).v == 12 && five.faces.size() == 15 && SizeHistogram(five) == std::map<size_t, int>({{3, 10}, {4, 5}}), "kis with min_sides 5: only the two pentagons are split (12 vertices, 10 triangles and 5 quads)");
    const FaceMesh four = ConwayKis(prism, 0.0, 4);
    d8test::Check(CountsOf(four).v == 17 && four.faces.size() == 30 && SizeHistogram(four) == std::map<size_t, int>({{3, 30}}), "kis with min_sides 4: all seven faces are split (17 vertices, 30 triangles)");
    const FaceMesh six = ConwayKis(prism, 0.0, 6);
    d8test::Check(six.faces == prism.faces && six.vertices.size() == 10, "kis with min_sides 6: nothing changes");
    d8test::Check(Throws([&] { ConwayKis(prism, std::nan("")); }) && Throws([&] { ConwayKis(prism, 0.0, 2); }) && Throws([&] { ConwayKis(prism, INFINITY); }), "kis refuses a height that is not finite and min_sides below 3");
  }
  {
    const double t = 1.0 - std::sqrt(2.0) / 2.0;
    const FaceMesh tr = ConwayTruncate(Cube(), t);
    const Counts c = CountsOf(tr);
    d8test::Check(c.v == 24 && c.e == 36 && c.f == 14 && SizeHistogram(tr) == std::map<size_t, int>({{3, 8}, {8, 6}}), "truncated cube: 24 vertices, 36 edges, 14 faces (6 octagons, 8 triangles)");
    d8test::Check(ClosedOutward(tr) && Near(sq27::SignedVolume(tr), 8.0 - (32.0 / 3.0) * t * t * t, 1e-12), "truncated cube: closed, outward, volume 8 - (32/3) t^3");
    const double a = 2.0 * (std::sqrt(2.0) - 1.0);
    bool equal_edges = true;
    for (const auto& e : sq27::EdgeSet(tr)) {
      if (!Near(Dist(tr.vertices[static_cast<size_t>(e.first)], tr.vertices[static_cast<size_t>(e.second)]), a, 1e-13)) equal_edges = false;
    }
    d8test::Check(equal_edges, "truncated cube at t = 1 - sqrt(2)/2: all 36 edges have length 2 (sqrt(2) - 1)");
    d8test::Check(Near(tr.vertices[0].x, -1.0, 1e-15) && Near(tr.vertices[0].z, -1.0, 1e-15) && Near(tr.vertices[0].y, -1.0 + 2.0 * t, 1e-15) && Near(tr.vertices[1].y, 1.0 - 2.0 * t, 1e-15),
                  "truncate: edge 0 is the bottom edge 0-2 from (-1,-1,-1) to (-1,1,-1); its vertex 0 is near the first end (y = -1 + 2t) and vertex 1 near the other (y = 1 - 2t)");
    const FaceMesh tenth = ConwayTruncate(Cube(), 0.1);
    d8test::Check(Near(sq27::SignedVolume(tenth), 8.0 - (32.0 / 3.0) * 0.001, 1e-12) && ClosedOutward(tenth), "truncate at t = 0.1: volume 8 - 0.010667");
    const FaceMesh third = ConwayTruncate(Cube());
    d8test::Check(Near(sq27::SignedVolume(third), 8.0 - (32.0 / 3.0) / 27.0, 1e-12), "truncate with the default t = 1/3: volume 8 - 32/81");
  }
  {
    const FaceMesh tr = ConwayTruncate(Tetrahedron(), 1.0 / 3.0);
    d8test::Check(CountsOf(tr).v == 12 && CountsOf(tr).e == 18 && CountsOf(tr).f == 8 && SizeHistogram(tr) == std::map<size_t, int>({{3, 4}, {6, 4}}) && ClosedOutward(tr), "truncated tetrahedron: 12, 18, 8 (4 hexagons and 4 triangles), outward");
    // the cut at 1/3 of the edge leaves the Archimedean solid: volume = 23/27 of the tetrahedron's 8/3
    d8test::Check(Near(sq27::SignedVolume(tr), (8.0 / 3.0) * (23.0 / 27.0), 1e-12), "truncated tetrahedron at 1/3: volume 8/3 x 23/27 (four corner tetrahedra of 1/27 each)");
    const FaceMesh o = ConwayTruncate(Octahedron(), 1.0 / 3.0);
    d8test::Check(CountsOf(o).v == 24 && CountsOf(o).e == 36 && CountsOf(o).f == 14 && SizeHistogram(o) == std::map<size_t, int>({{4, 6}, {6, 8}}) && ClosedOutward(o), "truncated octahedron: 24, 36, 14 (6 squares, 8 hexagons), outward");
  }
  {
    const FaceMesh g = ConwayTruncate(Grid(2), 0.25);
    d8test::Check(g.vertices.size() == 24 && g.faces.size() == 5 && SizeHistogram(g) == std::map<size_t, int>({{8, 4}, {4, 1}}), "truncated 2 x 2 grid: 24 vertices, four octagons and one square for the interior vertex");
    // the interior square joins the points 1/4 of the way from the centre (1,1) along its four edges: side sqrt(2)/4 x ... a diamond with diagonal 0.5: area 0.5 x 0.5 x 0.5 x 2 = 0.125
    double sq_area = 0.0;
    for (const auto& f : g.faces) {
      if (f.size() == 4) sq_area = sq27::FaceAreaOf(g, f);
    }
    d8test::Check(Near(sq_area, 0.125, 1e-14), "truncated 2 x 2 grid: the interior face is the diamond of diagonal 1/2 (area 1/8)");
  }
  {
    bool refused = Throws([&] { ConwayTruncate(Cube(), 0.0); }) && Throws([&] { ConwayTruncate(Cube(), 0.5); }) && Throws([&] { ConwayTruncate(Cube(), -0.1); }) && Throws([&] { ConwayTruncate(Cube(), std::nan("")); }) && Throws([&] { ConwayTruncate(Cube(), 0.6); });
    d8test::Check(refused, "truncate refuses t = 0, 0.5, -0.1, 0.6 and NaN");
    d8test::Check(!Throws([&] { ConwayTruncate(Cube(), 0.4999); }) && !Throws([&] { ConwayTruncate(Cube(), 0.001); }), "truncate accepts t just inside (0, 0.5)");
    FaceMesh fin = Cube();
    fin.vertices.push_back(P(0, -2, 0));
    fin.faces.push_back({0, 1, 8});
    d8test::Check(Throws([&] { ConwayTruncate(fin, 0.25); }), "truncate refuses a mesh that is not manifold");
  }
}
