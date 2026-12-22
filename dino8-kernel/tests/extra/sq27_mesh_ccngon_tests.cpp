// SQ27 mesh squad: Catmull-Clark subdivision of polygon meshes with faces of any number of sides (CatmullClark of dino8/kernel/mesh_sq24.h). Expected positions are worked out by hand
// from the published rules on the cube [-1,1]^3, a regular pentagonal prism, a tetrahedron and a single quad, never taken from the code under test.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <vector>

#include "dino8/kernel/mesh_sq24.h"
#include "sq27_mesh_support.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel;
using sq27::Cube;
using sq27::Euler;
using sq27::Near;
using sq27::P;
using sq27::PentagonalPrism;
using sq27::Tetrahedron;

bool HasPoint(const FaceMesh& m, double x, double y, double z, double tol) {
  for (const Point3d& p : m.vertices) {
    if (Near(p.x, x, tol) && Near(p.y, y, tol) && Near(p.z, z, tol)) return true;
  }
  return false;
}

int CountPoints(const FaceMesh& m, double x, double y, double z, double tol) {
  int n = 0;
  for (const Point3d& p : m.vertices) {
    if (Near(p.x, x, tol) && Near(p.y, y, tol) && Near(p.z, z, tol)) n += 1;
  }
  return n;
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
}  // namespace

// Clause list for Catmull-Clark on n-gon meshes (row D8-GH-PLANKTON-7407): (1) one level on a closed mesh of V vertices, E edges and F faces with corner counts n_f gives V + E + F
// vertices, 2 E + sum n_f edges and sum n_f quads (cube 26 / 48 / 24; pentagonal prism 32 / 60 / 30 whose pentagons give five quads each; tetrahedron 14 / 24 / 12), closed, consistent,
// outward; (2) the cube's corners go to (+-5/9, +-5/9, +-5/9) = (F + 2 R + 0 P) / 3, its edge points to the permutations of (+-3/4, +-3/4, 0) and its face points to (+-1, 0, 0) and
// permutations, in the id order old vertices, edge points (order of first use), face points; (3) the pentagonal prism's corner 0 goes to ((5 + 3 cos 72)/9, 0, 2/9) and corner 5 to
// the same x and 7/9, the bottom edge 0-1 point to (3/8 (1 + cos 72), 3/8 sin 72, 1/8), the vertical edge 0-5 point to ((3 + cos 72)/4, 0, 1/2), and the pentagon face points to
// (0,0,0) and (0,0,1) (the mean of five corners); (4) the tetrahedron's corners go to (7/27, 7/27, 7/27) and its sign pattern; (5) two levels on the cube give 98 vertices, 192 edges, 96
// quads (V1 + E1 + F1); level 0 returns the mesh unchanged; (6) a single quad (naked edges): edge points are the midpoints, each corner goes to (6 P + p1 + p2) / 8 = (1/8, 1/8, 0)
// and its mirror images, the face point (1/2, 1/2, 0), and `fix_naked_edges` leaves the corners where they were; (7) levels outside [0, 8], a face with two corners, an index out of range,
// a face that repeats a corner and an edge of three faces are refused with std::invalid_argument.
D8_EXTRA_TEST(Sq27CatmullClarkNGonClosedFormPositionsAndCounts) {
  {
    const FaceMesh c1 = CatmullClark(Cube(), 1);
    d8test::Check(c1.vertices.size() == 26 && c1.faces.size() == 24 && sq27::EdgeSet(c1).size() == 48 && Euler(c1) == 2, "cube level 1: 26 vertices, 48 edges, 24 quads");
    bool quads = true;
    for (const auto& f : c1.faces) {
      if (f.size() != 4) quads = false;
    }
    d8test::Check(quads && sq27::ClosedAndConsistent(c1) && sq27::SignedVolume(c1) > 0.0, "cube level 1: all quads, closed, consistent, outward");
    int corners = 0, edges34 = 0, centres = 0;
    for (size_t i = 0; i < c1.vertices.size(); ++i) {
      const Point3d& p = c1.vertices[i];
      const double ax = std::abs(p.x), ay = std::abs(p.y), az = std::abs(p.z);
      if (i < 8 && Near(ax, 5.0 / 9, 1e-14) && Near(ay, 5.0 / 9, 1e-14) && Near(az, 5.0 / 9, 1e-14)) corners += 1;
      if (i >= 8 && i < 20) {
        int a34 = 0, a0 = 0;
        for (const double w : {ax, ay, az}) {
          if (Near(w, 0.75, 1e-14)) a34 += 1;
          if (Near(w, 0.0, 1e-14)) a0 += 1;
        }
        if (a34 == 2 && a0 == 1) edges34 += 1;
      }
      if (i >= 20) {
        int a1 = 0, a0 = 0;
        for (const double w : {ax, ay, az}) {
          if (Near(w, 1.0, 1e-14)) a1 += 1;
          if (Near(w, 0.0, 1e-14)) a0 += 1;
        }
        if (a1 == 1 && a0 == 2) centres += 1;
      }
    }
    d8test::Check(corners == 8 && edges34 == 12 && centres == 6, "cube level 1: ids 0-7 are the corners at (+-5/9)^3, ids 8-19 the edge points (+-3/4, +-3/4, 0), ids 20-25 the face centres");
    d8test::Check(Near(c1.vertices[0].x, -5.0 / 9, 1e-14) && Near(c1.vertices[0].y, -5.0 / 9, 1e-14) && Near(c1.vertices[7].z, 5.0 / 9, 1e-14), "cube level 1: corner 0 stays corner 0 (-5/9, -5/9, -5/9), corner 7 (5/9, 5/9, 5/9)");
    // edge 0 is 0-2 of the bottom face: ends (-1,-1,-1), (-1,1,-1); the faces on it are bottom (0,0,-1) and x- (-1,0,0): (0 + 2 ... ) = ((-2,0,-2) + (0,0,-1) + (-1,0,0)) / 4
    d8test::Check(Near(c1.vertices[8].x, -0.75, 1e-15) && Near(c1.vertices[8].y, 0.0, 1e-15) && Near(c1.vertices[8].z, -0.75, 1e-15), "cube level 1: edge point 0 (edge 0-2) is (-3/4, 0, -3/4)");
    d8test::Check(Near(c1.vertices[20].z, -1.0, 1e-15) && Near(c1.vertices[21].z, 1.0, 1e-15) && Near(c1.vertices[25].x, 1.0, 1e-15), "cube level 1: face point 0 is the bottom centre, 1 the top centre, 5 the x+ centre");
  }
  {
    const FaceMesh c2 = CatmullClark(Cube(), 2);
    d8test::Check(c2.vertices.size() == 98 && c2.faces.size() == 96 && sq27::EdgeSet(c2).size() == 192 && Euler(c2) == 2 && sq27::ClosedAndConsistent(c2), "cube level 2: 98 vertices, 192 edges, 96 quads (V + E + F of level 1)");
    const FaceMesh c0 = CatmullClark(Cube(), 0);
    d8test::Check(c0.faces == Cube().faces && c0.vertices.size() == 8 && Near(c0.vertices[3].x, 1.0, 0), "level 0 returns the mesh unchanged");
  }
  {
    const FaceMesh pr = PentagonalPrism();
    const FaceMesh p1 = CatmullClark(pr, 1);
    d8test::Check(p1.vertices.size() == 32 && p1.faces.size() == 30 && sq27::EdgeSet(p1).size() == 60 && Euler(p1) == 2, "pentagonal prism level 1: 32 vertices, 60 edges, 30 quads (two pentagons give 5 each, five quads 4 each)");
    bool quads = true;
    for (const auto& f : p1.faces) {
      if (f.size() != 4) quads = false;
    }
    d8test::Check(quads && sq27::ClosedAndConsistent(p1) && sq27::SignedVolume(p1) > 0.0, "pentagonal prism level 1: all quads, closed, consistent, outward");
    const double c = std::cos(2 * sq27::kPi / 5), s = std::sin(2 * sq27::kPi / 5);
    d8test::Check(Near(p1.vertices[0].x, (5 + 3 * c) / 9, 1e-14) && Near(p1.vertices[0].y, 0.0, 1e-14) && Near(p1.vertices[0].z, 2.0 / 9, 1e-14), "pentagonal prism: corner 0 goes to ((5 + 3 cos 72)/9, 0, 2/9)");
    d8test::Check(Near(p1.vertices[5].x, (5 + 3 * c) / 9, 1e-14) && Near(p1.vertices[5].y, 0.0, 1e-14) && Near(p1.vertices[5].z, 7.0 / 9, 1e-14), "pentagonal prism: corner 5 goes to the same x and z = 7/9");
    d8test::Check(HasPoint(p1, 3.0 / 8 * (1 + c), 3.0 / 8 * s, 1.0 / 8, 1e-14), "pentagonal prism: the point of the bottom edge 0-1 is (3/8 (1 + cos 72), 3/8 sin 72, 1/8)");
    d8test::Check(HasPoint(p1, (3 + c) / 4, 0.0, 0.5, 1e-14), "pentagonal prism: the point of the vertical edge 0-5 is ((3 + cos 72)/4, 0, 1/2)");
    d8test::Check(CountPoints(p1, 0, 0, 0, 1e-14) == 1 && CountPoints(p1, 0, 0, 1, 1e-14) == 1, "pentagonal prism: the pentagon face points are the means of five corners, (0,0,0) and (0,0,1)");
  }
  {
    const FaceMesh t1 = CatmullClark(Tetrahedron(), 1);
    d8test::Check(t1.vertices.size() == 14 && t1.faces.size() == 12 && sq27::EdgeSet(t1).size() == 24 && Euler(t1) == 2 && sq27::SignedVolume(t1) > 0.0, "tetrahedron level 1: 14 vertices, 24 edges, 12 quads, outward");
    d8test::Check(Near(t1.vertices[0].x, 7.0 / 27, 1e-14) && Near(t1.vertices[0].y, 7.0 / 27, 1e-14) && Near(t1.vertices[0].z, 7.0 / 27, 1e-14), "tetrahedron: corner 0 (1,1,1) goes to (7/27, 7/27, 7/27)");
    d8test::Check(Near(t1.vertices[1].x, 7.0 / 27, 1e-14) && Near(t1.vertices[1].y, -7.0 / 27, 1e-14) && Near(t1.vertices[1].z, -7.0 / 27, 1e-14), "tetrahedron: corner 1 (1,-1,-1) goes to (7/27, -7/27, -7/27)");
  }
  {
    FaceMesh quad;
    quad.vertices = {P(0, 0, 0), P(1, 0, 0), P(1, 1, 0), P(0, 1, 0)};
    quad.faces = {{0, 1, 2, 3}};
    const FaceMesh q = CatmullClark(quad, 1);
    d8test::Check(q.vertices.size() == 9 && q.faces.size() == 4, "single quad: 4 + 4 + 1 vertices and 4 quads");
    d8test::Check(Near(q.vertices[0].x, 0.125, 1e-15) && Near(q.vertices[0].y, 0.125, 1e-15) && Near(q.vertices[1].x, 0.875, 1e-15) && Near(q.vertices[1].y, 0.125, 1e-15) && Near(q.vertices[2].x, 0.875, 1e-15) && Near(q.vertices[2].y, 0.875, 1e-15) && Near(q.vertices[3].x, 0.125, 1e-15) && Near(q.vertices[3].y, 0.875, 1e-15),
                  "single quad: every corner with two naked edges goes to (6 P + p1 + p2) / 8, i.e. 1/8 from the corner on both axes");
    d8test::Check(Near(q.vertices[4].x, 0.5, 1e-15) && Near(q.vertices[4].y, 0.0, 1e-15) && Near(q.vertices[5].x, 1.0, 1e-15) && Near(q.vertices[5].y, 0.5, 1e-15) && Near(q.vertices[8].x, 0.5, 1e-15) && Near(q.vertices[8].y, 0.5, 1e-15), "single quad: naked edge points are the midpoints, the face point (1/2, 1/2)");
    const FaceMesh fixed = CatmullClark(quad, 1, true);
    d8test::Check(Near(fixed.vertices[0].x, 0.0, 0) && Near(fixed.vertices[1].x, 1.0, 0) && Near(fixed.vertices[2].y, 1.0, 0) && Near(fixed.vertices[4].x, 0.5, 1e-15), "fix_naked_edges leaves the corners where they were and keeps the midpoints");
  }
  {
    FaceMesh two = Cube();
    two.faces[0] = {0, 2};
    FaceMesh range = Cube();
    range.faces[0] = {0, 2, 9, 1};
    FaceMesh repeat = Cube();
    repeat.faces[0] = {0, 2, 2, 1};
    FaceMesh fin = Cube();
    fin.vertices.push_back(P(0, -2, 0));
    fin.faces.push_back({0, 1, 8});
    fin.faces.push_back({0, 1, 8});
    d8test::Check(Throws([&] { CatmullClark(Cube(), -1); }) && Throws([&] { CatmullClark(Cube(), 9); }) && !Throws([&] { CatmullClark(Cube(), 0); }), "levels outside [0, 8] are refused");
    d8test::Check(Throws([&] { CatmullClark(two, 1); }) && Throws([&] { CatmullClark(range, 1); }) && Throws([&] { CatmullClark(repeat, 1); }) && Throws([&] { CatmullClark(fin, 1); }), "a face with two corners, an index out of range, a repeated corner and an edge of more than two faces are refused");
  }
}
