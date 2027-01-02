// SQ24 mesh squad: collapsing, separating and re-diagonalising faces of a FaceMesh (dino8/kernel/mesh_sq24.h). Every expected value is a shoelace area, a
// mean of listed corner positions, a hand-counted vertex or face number or an exact comparison written out below.
#include <cmath>
#include <vector>

#include "dino8/kernel/mesh_sq24.h"
#include "sq24_mesh_support.h"
#include "test_registry.h"

namespace {
using namespace sq24;
using dino8::kernel::CollapseFaces;
using dino8::kernel::DuplicateFaces;
using dino8::kernel::FaceMesh;
using dino8::kernel::FacesByArea;
using dino8::kernel::FacesSmallerThanArea;
using dino8::kernel::FacesWithEdgeShorterThan;
using dino8::kernel::MergeTrianglesToQuad;
using dino8::kernel::SeparateFaces;
using dino8::kernel::SwapDiagonal;

// Rectilinear grid with the given x and y coordinates, vertex id j * (nx + 1) + i, face id j * nx + i with the corners (i,j),(i+1,j),(i+1,j+1),(i,j+1).
FaceMesh Rect(const std::vector<double>& xs, const std::vector<double>& ys) {
  FaceMesh m;
  for (double y : ys)
    for (double x : xs) m.vertices.push_back(Point3d(x, y, 0));
  const int nx = static_cast<int>(xs.size()) - 1;
  const int ny = static_cast<int>(ys.size()) - 1;
  for (int j = 0; j < ny; ++j)
    for (int i = 0; i < nx; ++i) m.faces.push_back({j * (nx + 1) + i, j * (nx + 1) + i + 1, (j + 1) * (nx + 1) + i + 1, (j + 1) * (nx + 1) + i});
  return m;
}

// Total area of planar faces in space: each face as a fan from its first corner, half the length of the cross product of two edge vectors.
double FanArea(const FaceMesh& m) {
  double total = 0;
  for (const auto& f : m.faces) {
    const Point3d& a = m.vertices[f[0]];
    for (size_t i = 1; i + 1 < f.size(); ++i) {
      const Point3d& b = m.vertices[f[i]];
      const Point3d& c = m.vertices[f[i + 1]];
      const double ux = b.x - a.x, uy = b.y - a.y, uz = b.z - a.z, vx = c.x - a.x, vy = c.y - a.y, vz = c.z - a.z;
      const double cx = uy * vz - uz * vy, cy = uz * vx - ux * vz, cz = ux * vy - uy * vx;
      total += 0.5 * std::sqrt(cx * cx + cy * cy + cz * cz);
    }
  }
  return total;
}

int CountSides(const FaceMesh& m, size_t sides) {
  int n = 0;
  for (const auto& f : m.faces) n += f.size() == sides ? 1 : 0;
  return n;
}

// Square pyramid: base (+-1,+-1,-1) (area 4, one quad facing down) and apex (0,0,1); each of the four side triangles has base 2 and slant height sqrt (1 + 4), area sqrt 5 = 2.2360679775.
FaceMesh Pyramid() {
  FaceMesh m;
  m.vertices = {Point3d(-1, -1, -1), Point3d(1, -1, -1), Point3d(-1, 1, -1), Point3d(1, 1, -1), Point3d(0, 0, 1)};
  m.faces = {{0, 2, 3, 1}, {0, 1, 4}, {1, 3, 4}, {3, 2, 4}, {2, 0, 4}};
  return m;
}

// A 4 x 4 square Q = (0,1,2,3) at (0,0), (4,0), (4,4), (0,4) with two small triangles T1 = (0,1,4) (apex (1/10,1/10): edge 0-4 is 0.141 long, the other edges 4 and 3.9) and T2 = (2,3,5) (apex
// (3.9,3.9): edge 2-5 is 0.141 long). Collapsing T1 merges the corners 0, 1, 4 and collapsing T2 the corners 2, 3, 5, so the untouched quad Q is left with two corners (g = two groups) and goes.
FaceMesh TwoGroups() {
  FaceMesh m;
  m.vertices = {Point3d(0, 0, 0), Point3d(4, 0, 0), Point3d(4, 4, 0), Point3d(0, 4, 0), Point3d(0.1, 0.1, 0), Point3d(3.9, 3.9, 0)};
  m.faces = {{0, 1, 2, 3}, {0, 1, 4}, {2, 3, 5}};
  return m;
}

// The unit-square pair A = (0,1,2), B = (0,2,3), the dart (0,0),(2,0),(1/2,1/2),(0,2) with the same two faces, and the straight-corner pair a = (0,0) on the segment c = (-1,1) to d = (1,-1)
// with b = (2,0) (faces (0,1,2) and (1,0,3)), each mapped into one of four planes by the affine maps (u, v) -> (u, v, 0), (0, u, v), (v, 0, u) and u (1,0,1) + v (0,1,2) (normal (-1,-2,1): all
// three components differ from 0) and scaled by `scale`. An affine map keeps convexity and the order of the corners, so the answers do not depend on the plane or the size.
struct Embedded {
  FaceMesh sq, dart, straight;
};
Embedded MakeEmbedded(int e, double scale) {
  static const double emb[4][6] = {{1, 0, 0, 0, 1, 0}, {0, 1, 0, 0, 0, 1}, {0, 0, 1, 1, 0, 0}, {1, 0, 1, 0, 1, 2}};
  const auto map = [&](double u, double v) { return Point3d(scale * (emb[e][0] * u + emb[e][3] * v), scale * (emb[e][1] * u + emb[e][4] * v), scale * (emb[e][2] * u + emb[e][5] * v)); };
  Embedded r;
  r.sq.vertices = {map(0, 0), map(1, 0), map(1, 1), map(0, 1)};
  r.sq.faces = {{0, 1, 2}, {0, 2, 3}};
  r.dart.vertices = {map(0, 0), map(2, 0), map(0.5, 0.5), map(0, 2)};
  r.dart.faces = {{0, 1, 2}, {0, 2, 3}};
  r.straight.vertices = {map(0, 0), map(2, 0), map(-1, 1), map(1, -1)};
  r.straight.faces = {{0, 1, 2}, {1, 0, 3}};
  return r;
}

// D8-RHINO-MESH-0100: collapse a mesh face to a single vertex.
// 3 x 3 unit grid (16 vertices 0..15, vertex id = 4 j + i, 9 quads, area 9), face 4 = (5,6,10,9) with corners (1,1),(2,1),(2,2),(1,2). Collapsing it merges its four corners into one
// vertex at their mean (3/2,3/2) in the slot of the lowest id (5); 13 vertices, 8 faces (the face itself is gone). The four quads that share an edge with it lose two corners and
// become triangles, the four corner quads lose one corner to the merged vertex and stay quads: for the corner quad (0,0),(1,0),(3/2,3/2),(0,1) the shoelace sum is
// 0 + 3/2 + 3/2 + 0 = 3, area 3/2; for the edge triangle (1,0),(2,0),(3/2,3/2) the area is 1/2 x 1 x 3/2 = 3/4: 4 x 3/2 + 4 x 3/4 = 9, so the area of the whole is kept. Two adjacent
// faces 3 and 4 merge their six corners (0,1),(1,1),(2,1),(0,2),(1,2),(2,2) into their mean (1, 3/2). A quad whose opposite corners both join the group (the quad (0,1,2,3) when the triangle
// (0,4,2) collapses) would become a bow tie and is dropped; a face that falls to two corners is dropped.
D8_EXTRA_TEST(Sq24MeshCollapseFaceMergesTheCornersIntoTheirMean) {
  const double t = 1e-12;
  const FaceMesh g = Grid(3, 3);
  const FaceMesh c = CollapseFaces(g, {4});
  d8test::Check(c.vertices.size() == 13 && c.faces.size() == 8, "collapse of the middle quad of a 3 x 3 grid: 13 vertices (16 - 3) and 8 faces");
  d8test::Check(NearPt(c.vertices[5], 1.5, 1.5, 0, t) && NearPt(c.vertices[4], 0, 1, 0, t), "the merged vertex sits at (3/2,3/2) in the slot of id 5; ids below keep their positions");
  d8test::Check(CountSides(c, 3) == 4 && CountSides(c, 4) == 4, "four edge neighbours become triangles, four corner quads stay quads");
  d8test::Check(c.faces[0] == std::vector<int>({0, 1, 5, 4}) && c.faces[1] == std::vector<int>({1, 2, 5}), "faces keep their order and the corners their ids: face 0 (0,1,5,4), face 1 (1,2,5)");
  d8test::Check(Near(Shoelace(c, c.faces[0]), 1.5, t) && Near(Shoelace(c, c.faces[1]), 0.75, t) && Near(ShoelaceTotal(c), 9.0, t), "the corner quad has area 3/2, the edge triangle 3/4 and the whole mesh still 9");
  // the vertices after the group slide down by three, in the original order
  d8test::Check(NearPt(c.vertices[6], 3, 1, 0, t) && NearPt(c.vertices[12], 3, 3, 0, t), "vertices after the removed ones keep their order: old 7 (3,1) is now 6, old 15 (3,3) is now 12");
  const FaceMesh two = CollapseFaces(g, {3, 4});
  d8test::Check(two.vertices.size() == 11 && two.faces.size() == 7 && FindVertex(two, 1.0, 1.5, 0, t) >= 0, "faces 3 and 4 collapsed together: 6 corners become one vertex at (1, 3/2): 11 vertices, 7 faces");
  d8test::Check(CollapseFaces(g, {4, 4, 4}).faces == c.faces && CollapseFaces(g, {4, 4, 4}).vertices.size() == 13, "a face listed several times counts once");
  d8test::Check(CollapseFaces(g, {}).faces == g.faces && CollapseFaces(g, {}).vertices.size() == 16 && NearPt(CollapseFaces(g, {}).vertices[10], 2, 2, 0, 0.0), "an empty list leaves the mesh as it was");
  {
    // Group containing the first and the last vertex: face 0 (0,1,5,4) merges into (1/2,1/2) in slot 0; face 8 (10,11,15,14) merges into (5/2,5/2) in slot 10.
    const FaceMesh first = CollapseFaces(g, {0});
    d8test::Check(first.vertices.size() == 13 && NearPt(first.vertices[0], 0.5, 0.5, 0, t) && first.faces.size() == 8, "collapsing face 0 (corner 0 included): its mean (1/2,1/2) sits in slot 0, 13 vertices, 8 faces");
    const FaceMesh last = CollapseFaces(g, {8});
    d8test::Check(last.vertices.size() == 13 && NearPt(last.vertices[10], 2.5, 2.5, 0, t) && NearPt(last.vertices[11], 0, 3, 0, t) && NearPt(last.vertices[12], 1, 3, 0, t) && last.faces.size() == 8,
                  "collapsing face 8 (last vertex included): its mean (5/2,5/2) sits in slot 10, the vertices 12 (0,3) and 13 (1,3) close up to 11 and 12, 13 vertices, 8 faces");
    // Cube [-1,1]^3 (vertex id x + 2 y + 4 z, faces 0 z=-1, 1 z=+1, 2 y=-1, 3 y=+1, 4 x=-1, 5 x=+1): collapsing the top face 1 (4,5,7,6) merges its corners into (0,0,1) at slot 4 and
    // leaves the square pyramid of base 4 and height 2: five vertices (0,1,2,3,4), the base quad plus four triangles (0,1,4), (2,4,3), (0,4,2), (1,3,4), volume 4 x 2 / 3 = 8/3, and
    // every side triangle has area sqrt 5 (base 2, slant height sqrt (1 + 4)).
    const FaceMesh pyr = CollapseFaces(Cube(), {1});
    d8test::Check(pyr.vertices.size() == 5 && pyr.faces.size() == 5 && NearPt(pyr.vertices[4], 0, 0, 1, t) && CountSides(pyr, 3) == 4 && CountSides(pyr, 4) == 1, "cube: the top face collapsed gives a pyramid: 5 vertices, apex (0,0,1), 1 quad and 4 triangles");
    d8test::Check(Near(SignedVolume(pyr), 8.0 / 3, t) && Near(FanArea(pyr), 4 + 4 * std::sqrt(5.0), t), "cube: the pyramid has volume 8/3 and area 4 + 4 sqrt 5 (z coordinates are averaged too)");
    d8test::Check(pyr.faces[1] == std::vector<int>({0, 1, 4}) && pyr.faces[4] == std::vector<int>({1, 3, 4}), "cube: side faces keep their order and corner ids, (0,1,4) and (1,3,4)");
  }
  {
    FaceMesh bow;
    bow.vertices = {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(1, 1, 0), Point3d(0, 1, 0), Point3d(0.5, -1, 0)};
    bow.faces = {{0, 1, 2, 3}, {0, 4, 2}, {1, 2, 3}};
    const FaceMesh b = CollapseFaces(bow, {1});
    d8test::Check(b.faces.size() == 1 && b.vertices.size() == 3 && NearPt(b.vertices[0], 0.5, 0, 0, t) && b.faces[0] == std::vector<int>({1, 0, 2}),
                  "a quad whose opposite corners join one group would be a bow tie and is dropped; the later face (1,2,3) survives as (1,0,3) on the closed-up ids (1,0,2) with the merged vertex (1/2,0) in slot 0");
    d8test::Check(CollapseFaces(TwoGroups(), {1, 2}).faces.empty() && CollapseFaces(TwoGroups(), {1, 2}).vertices.empty(), "a quad whose four corners fall into two groups is left with two corners and goes (nothing else left)");
    const FaceMesh one = CollapseFaces(TwoGroups(), {1});
    d8test::Check(one.faces.size() == 2 && one.vertices.size() == 4 && one.faces[0] == std::vector<int>({0, 1, 2}) && one.faces[1] == std::vector<int>({1, 2, 3}) && NearPt(one.vertices[0], 4.1 / 3, 0.1 / 3, 0, t),
                  "collapsing only T1: the quad becomes the triangle (0,2,3) = (0,1,2) on the closed-up ids, T2 becomes (1,2,3), the merged vertex is (4.1/3, 0.1/3)");
    FaceMesh sink;
    sink.vertices = {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(1, 1, 0), Point3d(0, 1, 0)};
    sink.faces = {{0, 1, 2, 3}, {0, 1, 2}};
    d8test::Check(CollapseFaces(sink, {1}).faces.empty(), "a face that is left with two corners is dropped");
  }
  d8test::Check(Throws<std::out_of_range>([&] { CollapseFaces(g, {9}); }) && Throws<std::out_of_range>([&] { CollapseFaces(g, {-1}); }), "a face id that does not exist is refused");
}

// D8-RHINO-MESH-0101: collapse faces smaller than a given area. Four separate faces: quads of area 1, 4 and 9 and a triangle of area 2 ((30,0),(34,0),(30,1)): the selection is strict
// (limit 4 takes the faces of area 1 and 2, not the 4), limit 1 takes none; collapsing faces 0 and 3 leaves the faces 1 and 2 on their 8 vertices (the merged vertices are used by nothing and go). A non-uniform 3 x 3 grid with the column and row
// widths 1, 1/2, 3/2 has the cell areas w_i h_j = 1, 1/2, 3/2 / 1/2, 1/4, 3/4 / 3/2, 3/4, 9/4: a limit of 0.5001 selects the cells 1, 3 and 4 (areas 1/2, 1/2, 1/4), which form an L around vertex 5;
// they merge the vertices 1,2,4,5,6,8,9,10 at (1,0),(3/2,0),(0,1),(1,1),(3/2,1),(0,3/2),(1,3/2),(3/2,3/2) into their mean (15/16,15/16). Of the other cells face 0 loses 1,4,5 and is dropped
// (two corners are left), faces 2, 5, 6, 7 become triangles, face 8 stays a quad: 5 faces and 8 vertices.
D8_EXTRA_TEST(Sq24MeshCollapseFacesSmallerThanAnAreaIsStrictAndMergesClusters) {
  const double t = 1e-12;
  FaceMesh m;
  const auto quad = [&](double x, double y, double w, double h) {
    const int b = static_cast<int>(m.vertices.size());
    m.vertices.push_back(Point3d(x, y, 0));
    m.vertices.push_back(Point3d(x + w, y, 0));
    m.vertices.push_back(Point3d(x + w, y + h, 0));
    m.vertices.push_back(Point3d(x, y + h, 0));
    m.faces.push_back({b, b + 1, b + 2, b + 3});
  };
  quad(0, 0, 1, 1);
  quad(10, 0, 2, 2);
  quad(20, 0, 3, 3);
  m.vertices.push_back(Point3d(30, 0, 0));
  m.vertices.push_back(Point3d(34, 0, 0));
  m.vertices.push_back(Point3d(30, 1, 0));
  m.faces.push_back({12, 13, 14});
  d8test::Check(FacesSmallerThanArea(m, 4.0) == std::vector<int>({0, 3}), "limit 4: the faces of area 1 and 2 are selected, the face of area exactly 4 is not (strict)");
  d8test::Check(FacesSmallerThanArea(m, 1.0).empty() && FacesSmallerThanArea(m, 0.0).empty() && FacesSmallerThanArea(m, -1.0).empty(), "limit 1 (equal to the smallest area), 0 and below select nothing");
  d8test::Check(FacesSmallerThanArea(m, 4.0000001) == std::vector<int>({0, 1, 3}) && FacesSmallerThanArea(m, 100.0).size() == 4, "a limit just above 4 adds the 4; a large limit selects all");
  d8test::Check(Throws<std::invalid_argument>([&] { FacesSmallerThanArea(m, std::nan("")); }) && Throws<std::invalid_argument>([&] { FacesSmallerThanArea(m, INFINITY); }), "a limit that is not finite is refused");
  const FaceMesh c = CollapseFaces(m, FacesSmallerThanArea(m, 4.0));
  d8test::Check(c.vertices.size() == 8 && c.faces.size() == 2 && Near(ShoelaceTotal(c), 13.0, t), "collapsing them leaves the faces of area 4 and 9 on 8 vertices");
  {
    const FaceMesh p = Pyramid();
    d8test::Check(FacesSmallerThanArea(p, 2.236) .empty() && FacesSmallerThanArea(p, 2.2361) == std::vector<int>({1, 2, 3, 4}) && FacesSmallerThanArea(p, 4.0).size() == 4 && FacesSmallerThanArea(p, 4.0001).size() == 5,
                  "pyramid in space: the four side triangles have area sqrt 5 = 2.23607 (selected from the limit 2.2361 on, not at 2.236), the base quad 4 (strict at 4)");
  }
  const FaceMesh g = Rect({0, 1, 1.5, 3}, {0, 1, 1.5, 3});
  d8test::Check(FacesSmallerThanArea(g, 0.3) == std::vector<int>({4}) && FacesSmallerThanArea(g, 0.5) == std::vector<int>({4}) && FacesSmallerThanArea(g, 0.5001) == std::vector<int>({1, 3, 4}),
                "non-uniform grid: limit 0.3 and 0.5 select the cell of area 1/4, 0.5001 also the two cells of area exactly 1/2");
  const FaceMesh cg = CollapseFaces(g, {1, 3, 4});
  d8test::Check(cg.vertices.size() == 8 && cg.faces.size() == 5 && CountSides(cg, 3) == 4 && CountSides(cg, 4) == 1, "L-shaped cluster collapsed: 8 vertices, 5 faces (4 triangles, 1 quad)");
  d8test::Check(FindVertex(cg, 0.9375, 0.9375, 0, t) >= 0, "the cluster's eight vertices merge into their mean (15/16,15/16)");
}

// D8-RHINO-MESH-0008: collapse faces whose edges are shorter than a limit. Faces with hand-known edges: unit square (min edge 1), rectangle 3 x 1/4 (1/4), 3-4-5 triangle (3), rectangle 2 x 1/2 (1/2).
// Selection is strict: limit 1/4 selects none, 1/2 selects the 3 x 1/4 rectangle only, 1 selects both thin rectangles (the unit square's edges are not shorter than 1), above 1 the square too.
// Two stacked quads (0,0)-(3,1/4) and (0,1/4)-(3,5/4): collapsing the thin one merges its corners into (3/2,1/8); the upper quad shares the edge y = 1/4, keeps three corners
// (that vertex and (3,5/4),(0,5/4)) and becomes a triangle of area 1/2 x 3 x 9/8 = 27/16.
D8_EXTRA_TEST(Sq24MeshCollapseFacesWithAnEdgeShorterThanTheLimit) {
  const double t = 1e-12;
  FaceMesh m;
  const auto add = [&](std::vector<Point3d> p) {
    const int b = static_cast<int>(m.vertices.size());
    std::vector<int> f;
    for (size_t i = 0; i < p.size(); ++i) {
      m.vertices.push_back(p[i]);
      f.push_back(b + static_cast<int>(i));
    }
    m.faces.push_back(f);
  };
  add({Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(1, 1, 0), Point3d(0, 1, 0)});
  add({Point3d(5, 0, 0), Point3d(8, 0, 0), Point3d(8, 0.25, 0), Point3d(5, 0.25, 0)});
  add({Point3d(10, 0, 0), Point3d(14, 0, 0), Point3d(10, 3, 0)});
  add({Point3d(20, 0, 0), Point3d(22, 0, 0), Point3d(22, 0.5, 0), Point3d(20, 0.5, 0)});
  d8test::Check(FacesWithEdgeShorterThan(m, 0.25).empty(), "limit 1/4: nothing is shorter (the thin rectangle's short edge equals the limit)");
  d8test::Check(FacesWithEdgeShorterThan(m, 0.5) == std::vector<int>({1}), "limit 1/2: only the 3 x 1/4 rectangle");
  d8test::Check(FacesWithEdgeShorterThan(m, 1.0) == std::vector<int>({1, 3}), "limit 1: both thin rectangles, not the unit square or the triangle");
  d8test::Check(FacesWithEdgeShorterThan(m, 1.0000001) == std::vector<int>({0, 1, 3}) && FacesWithEdgeShorterThan(m, 3.0000001) == std::vector<int>({0, 1, 2, 3}) && FacesWithEdgeShorterThan(m, 3.0) == std::vector<int>({0, 1, 3}),
                "limits just above 1 and 3 add the unit square and the 3-4-5 triangle; the limit 3 itself does not select the triangle");
  d8test::Check(Throws<std::invalid_argument>([&] { FacesWithEdgeShorterThan(m, std::nan("")); }), "a limit that is not finite is refused");
  {
    // A skew triangle (0,0,0), (1,2,2), (0,5,0): edges sqrt (1 + 4 + 4) = 3, sqrt (1 + 9 + 4) = sqrt 14 = 3.742, 5.
    FaceMesh sk;
    sk.vertices = {Point3d(0, 0, 0), Point3d(1, 2, 2), Point3d(0, 5, 0)};
    sk.faces = {{0, 1, 2}};
    d8test::Check(FacesWithEdgeShorterThan(sk, 3.0).empty() && FacesWithEdgeShorterThan(sk, 3.0001) == std::vector<int>({0}) && FacesWithEdgeShorterThan(sk, 2.9999).empty(),
                  "skew triangle: the shortest edge sqrt (1 + 4 + 4) = 3 uses all three coordinates, strict at 3");
    sk.vertices[1] = Point3d(2, 1, 2);
    d8test::Check(FacesWithEdgeShorterThan(sk, 3.0).empty() && FacesWithEdgeShorterThan(sk, 3.0001) == std::vector<int>({0}), "the same with the x and y offsets exchanged (edge sqrt (4 + 1 + 4) = 3 from the origin)");
    sk.vertices[1] = Point3d(2, 2, 1);
    d8test::Check(FacesWithEdgeShorterThan(sk, 3.0).empty() && FacesWithEdgeShorterThan(sk, 3.0001) == std::vector<int>({0}), "and with z and x exchanged (edge sqrt (4 + 4 + 1) = 3)");
  }
  {
    const FaceMesh tg = TwoGroups();
    d8test::Check(FacesWithEdgeShorterThan(tg, 0.15) == std::vector<int>({1, 2}) && FacesWithEdgeShorterThan(tg, 0.14).empty(), "two small triangles with an edge of length 0.1414 are selected by the limit 0.15 (not 0.14), the 4 x 4 quad is not");
    const FaceMesh both = CollapseFaces(tg, FacesWithEdgeShorterThan(tg, 0.15));
    d8test::Check(both.faces.empty() && both.vertices.empty(), "collapsing both leaves the quad with two corners (two groups): it goes too, nothing is left");
  }
  const FaceMesh s = Rect({0, 3}, {0, 0.25, 1.25});
  const std::vector<int> sel = FacesWithEdgeShorterThan(s, 0.5);
  d8test::Check(sel == std::vector<int>({0}), "stacked quads: the thin lower quad is selected, the upper one (edges 3 and 1) is not");
  const FaceMesh c = CollapseFaces(s, sel);
  d8test::Check(c.vertices.size() == 3 && c.faces.size() == 1 && c.faces[0].size() == 3, "collapsing it leaves 3 vertices and one triangle");
  d8test::Check(FindVertex(c, 1.5, 0.125, 0, t) >= 0 && Near(Shoelace(c, c.faces[0]), 27.0 / 16, t), "the merged vertex is (3/2,1/8) and the triangle above has area 27/16");
  const FaceMesh all = CollapseFaces(m, FacesWithEdgeShorterThan(m, 1.0));
  d8test::Check(all.faces.size() == 2 && all.vertices.size() == 7 && Near(ShoelaceTotal(all), 1.0 + 6.0, t), "separate thin rectangles collapse away: the unit square and the triangle remain on 7 vertices");
}

// D8-RHINO-MESH-0020: separate mesh faces by area range. The non-uniform 3 x 3 grid above has the cell areas (face id j * 3 + i) 1, 1/2, 3/2 / 1/2, 1/4, 3/4 / 3/2, 3/4, 9/4. The range [1/2, 3/4] with both
// limits inclusive selects the cells 1, 3 (area 1/2) and 5, 7 (area 3/4); [0.5001, 3/4] only 5 and 7, [1/2, 0.7499] only 1 and 3. The separated mesh has those four faces (area 5/2) on the 12 vertices
// they use, the rest the other five faces (area 13/2) on all 16; both keep the original order and the positions. The first mesh's first face (old face 1 = (1,2,6,5)) becomes (0,1,4,3) and its second (old face 3 = (4,5,9,8)) becomes (2,3,7,6), because ids close up in order.
D8_EXTRA_TEST(Sq24MeshSeparateFacesByAreaRangeIncludesBothLimits) {
  const double t = 1e-12;
  const FaceMesh g = Rect({0, 1, 1.5, 3}, {0, 1, 1.5, 3});
  d8test::Check(FacesByArea(g, 0.5, 0.75) == std::vector<int>({1, 3, 5, 7}), "range [1/2, 3/4]: cells 1, 3, 5, 7 (both limits inclusive)");
  d8test::Check(FacesByArea(g, 0.5001, 0.75) == std::vector<int>({5, 7}) && FacesByArea(g, 0.5, 0.7499) == std::vector<int>({1, 3}), "range [0.5001, 3/4] gives 5 and 7, [1/2, 0.7499] gives 1 and 3");
  d8test::Check(FacesByArea(g, 0.0, 0.0).empty() && FacesByArea(g, 2.25, 2.25) == std::vector<int>({8}) && FacesByArea(g, 0.25, 0.25) == std::vector<int>({4}), "a degenerate range [a, a] selects the faces of exactly that area");
  d8test::Check(FacesByArea(g, 0, 100).size() == 9, "a wide range selects everything");
  {
    const FaceMesh p = Pyramid();
    d8test::Check(FacesByArea(p, 2.2360, 2.2361) == std::vector<int>({1, 2, 3, 4}) && FacesByArea(p, 2.2361, 3.0).empty() && FacesByArea(p, 0.0, 2.2360).empty() && FacesByArea(p, 3.0, 4.0) == std::vector<int>({0}),
                  "pyramid in space: the side triangles (area 2.23607) lie in [2.2360, 2.2361] only, the base (area 4) in [3, 4]");
  }
  d8test::Check(Throws<std::invalid_argument>([&] { FacesByArea(g, 1.0, 0.5); }) && Throws<std::invalid_argument>([&] { FacesByArea(g, -1.0, 1.0); }) && Throws<std::invalid_argument>([&] { FacesByArea(g, 0.0, std::nan("")); }) &&
                    Throws<std::invalid_argument>([&] { FacesByArea(g, 0.0, INFINITY); }) && Throws<std::invalid_argument>([&] { FacesByArea(g, 0.0, -1.0); }),
                "a reversed range, a negative or a non-finite limit is refused");
  const std::vector<int> sel = FacesByArea(g, 0.5, 0.75);
  const auto parts = SeparateFaces(g, sel);
  d8test::Check(parts.first.faces.size() == 4 && parts.first.vertices.size() == 12 && Near(ShoelaceTotal(parts.first), 2.5, t), "the separated mesh has 4 faces on 12 vertices and area 5/2");
  d8test::Check(parts.second.faces.size() == 5 && parts.second.vertices.size() == 16 && Near(ShoelaceTotal(parts.second), 6.5, t), "the rest has 5 faces on all 16 vertices and area 13/2");
  d8test::Check(parts.first.faces[0] == std::vector<int>({0, 1, 4, 3}) && parts.first.faces[1] == std::vector<int>({2, 3, 7, 6}), "the first mesh keeps the face order and closes the ids up in order: (0,1,4,3) and (2,3,7,6)");
  d8test::Check(NearPt(parts.first.vertices[0], 1, 0, 0, t) && NearPt(parts.first.vertices[11], 1.5, 3, 0, t) && NearPt(parts.second.vertices[15], 3, 3, 0, t), "vertex positions are unchanged (first mesh vertex 0 is old 1 = (1,0), vertex 11 old 14 = (3/2,3))");
  d8test::Check(SeparateFaces(g, {}).first.faces.empty() && SeparateFaces(g, {}).second.faces == g.faces && SeparateFaces(g, {4, 4}).first.faces.size() == 1, "an empty list separates nothing; a face listed twice counts once");
  d8test::Check(Throws<std::out_of_range>([&] { SeparateFaces(g, {9}); }) && Throws<std::out_of_range>([&] { SeparateFaces(g, {-1}); }), "a face id that does not exist is refused");
}

// D8-RHINO-MESH-0018: separate duplicated faces. A face repeats an earlier one when its corner ids are the same cycle in the same or the reverse order (not merely at the same place in space).
// Faces: 0 (0,1,2); 1 (0,1,3); 2 (2,0,1) = rotation of 0; 3 (2,1,0) = reverse of 0; 4 quad (0,1,2,3); 5 (1,2,3,0) rotation of 4; 6 (3,2,1,0) reverse of 4; 7 (0,1,3,2) a different cycle (not a
// duplicate); 8 (0,2,3); 9 (0,3,2) reverse of 8; 10 (5,6,7) on the same positions as face 0 but other ids (not a duplicate). Duplicates: 2, 3, 5, 6, 9, in that order; the first occurrences are not listed.
D8_EXTRA_TEST(Sq24MeshDuplicateFacesAreSeparatedByCornerIds) {
  FaceMesh m;
  m.vertices = {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(1, 1, 0), Point3d(0, 1, 0), Point3d(9, 9, 9), Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(1, 1, 0)};
  m.faces = {{0, 1, 2}, {0, 1, 3}, {2, 0, 1}, {2, 1, 0}, {0, 1, 2, 3}, {1, 2, 3, 0}, {3, 2, 1, 0}, {0, 1, 3, 2}, {0, 2, 3}, {0, 3, 2}, {5, 6, 7}};
  const std::vector<int> d = DuplicateFaces(m);
  d8test::Check(d == std::vector<int>({2, 3, 5, 6, 9}), "duplicates are 2, 3 (rotation and reverse of triangle 0), 5, 6 (quad 4), 9 (triangle 8 reversed)");
  const auto parts = SeparateFaces(m, d);
  d8test::Check(parts.first.faces.size() == 5 && parts.second.faces.size() == 6, "the duplicates form a mesh of 5 faces, the remaining mesh has 6");
  d8test::Check(DuplicateFaces(parts.second).empty(), "the remaining mesh has no duplicate left");
  d8test::Check(Throws<std::out_of_range>([&] { SeparateFaces(m, {11}); }) && Throws<std::out_of_range>([&] { SeparateFaces(m, {-1}); }) && !Throws<std::out_of_range>([&] { SeparateFaces(m, {10}); }), "the mesh has 11 faces: the id 11 and -1 are refused, 10 is fine");
  d8test::Check(parts.first.vertices.size() == 4 && parts.second.vertices.size() == 7, "vertices are kept per mesh as the faces use them: 4 for the duplicates; 7 for the rest (0..3 and 5..7, the unused 4 is dropped)");
  FaceMesh clean;
  clean.vertices = {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(0, 1, 0), Point3d(1, 1, 0)};
  clean.faces = {{0, 1, 2}, {1, 3, 2}};
  d8test::Check(DuplicateFaces(clean).empty() && DuplicateFaces(FaceMesh()).empty(), "a mesh without repeated faces (and the empty mesh) has no duplicates");
  clean.faces.push_back({3, 2, 1});
  d8test::Check(DuplicateFaces(clean) == std::vector<int>({2}), "a third face that reverses the second is a duplicate");
}

// D8-RHINO-MESH-0084: flip the diagonal of two triangles. Unit square corners 0 (0,0), 1 (1,0), 2 (1,1), 3 (0,1) split along 0-2: A = (0,1,2), B = (0,2,3). They share the edge 2 -> 0 in A and 0 -> 2 in B, so
// with (a,b,c) = (2,0,1) and d = 3 the faces become A = (a,d,c) = (2,3,1) and B = (d,b,c) = (3,0,1) (new diagonal 3-1, both counter-clockwise, area 1/2 each). Called with the faces the other way round
// the roles of the two slots swap: B = (0,1,3) and A = (1,2,3). The dart (0,0),(2,0),(1/2,1/2),(0,2) with the reflex corner at (1/2,1/2) cannot be flipped (the new diagonal lies outside); two triangles
// that walk the shared edge in the same direction, a tetrahedron whose new edge already exists, a quad, equal or missing ids are all refused without a change.
D8_EXTRA_TEST(Sq24MeshSwapDiagonalFlipsTheSharedEdgeOfTwoTriangles) {
  const double t = 1e-12;
  FaceMesh m;
  m.vertices = {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(1, 1, 0), Point3d(0, 1, 0)};
  m.faces = {{0, 1, 2}, {0, 2, 3}};
  FaceMesh a = m;
  d8test::Check(SwapDiagonal(&a, 0, 1), "two triangles of a convex quad: the swap succeeds");
  d8test::Check(a.faces[0] == std::vector<int>({2, 3, 1}) && a.faces[1] == std::vector<int>({3, 0, 1}), "faces become (2,3,1) and (3,0,1)");
  d8test::Check(Near(Shoelace(a, a.faces[0]), 0.5, t) && Near(Shoelace(a, a.faces[1]), 0.5, t) && a.vertices.size() == 4, "both new triangles are counter-clockwise with area 1/2, the vertices are untouched");
  FaceMesh b = m;
  d8test::Check(SwapDiagonal(&b, 1, 0) && b.faces[1] == std::vector<int>({0, 1, 3}) && b.faces[0] == std::vector<int>({1, 2, 3}), "the faces given the other way round: B (0,1,3), A (1,2,3)");
  d8test::Check(SwapDiagonal(&a, 0, 1) && a.faces[0] == std::vector<int>({3, 0, 2}) && a.faces[1] == std::vector<int>({0, 1, 2}), "swapping again returns the diagonal 0-2: faces (3,0,2) and (0,1,2)");
  for (int e = 0; e < 8; ++e) {  // four planes at size 1, then the same four at size 1/1000 (the zero-vector start of a normal sum must not tilt a tiny face)
    Embedded em = MakeEmbedded(e % 4, e < 4 ? 1.0 : 1e-3);
    const bool swapped = SwapDiagonal(&em.sq, 0, 1) && em.sq.faces[0] == std::vector<int>({2, 3, 1}) && em.sq.faces[1] == std::vector<int>({3, 0, 1});
    const bool refused = !SwapDiagonal(&em.dart, 0, 1) && !SwapDiagonal(&em.straight, 0, 1) && em.dart.faces[1] == std::vector<int>({0, 2, 3}) && em.straight.faces[1] == std::vector<int>({1, 0, 3});
    d8test::Check(swapped && refused, Msg("in space (plane z=0, x=0, y=0, tilted): the square pair swaps to (2,3,1),(3,0,1); the dart and the straight corner are refused unchanged, embedding", e).c_str());
  }
  {
    // A planar convex pair whose new diagonal 1-3 already is an edge of a third triangle (1,3,4): refused; a triangle paired with a quad (the quad's first three corners hold the
    // reversed shared edge) is refused in both orders.
    FaceMesh ex;
    ex.vertices = {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(1, 1, 0), Point3d(0, 1, 0), Point3d(5, 5, 0)};
    ex.faces = {{0, 1, 2}, {0, 2, 3}, {1, 4, 3}};
    const FaceMesh before = ex;
    d8test::Check(!SwapDiagonal(&ex, 0, 1) && ex.faces == before.faces, "a convex pair whose new diagonal is already an edge of another face is refused unchanged");
    FaceMesh tq;
    tq.vertices = {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(1, 1, 0), Point3d(0, 1, 0), Point3d(-1, 0.5, 0)};
    tq.faces = {{0, 1, 2}, {0, 2, 3, 4}};
    const FaceMesh tq_before = tq;
    d8test::Check(!SwapDiagonal(&tq, 0, 1) && !SwapDiagonal(&tq, 1, 0) && tq.faces == tq_before.faces, "a triangle with a quad that shares the edge is refused in both orders");
  }
  {
    FaceMesh dart;
    dart.vertices = {Point3d(0, 0, 0), Point3d(2, 0, 0), Point3d(0.5, 0.5, 0), Point3d(0, 2, 0)};
    dart.faces = {{0, 1, 2}, {0, 2, 3}};
    const FaceMesh before = dart;
    d8test::Check(!SwapDiagonal(&dart, 0, 1) && dart.faces == before.faces, "a reflex quad (dart) is refused and unchanged");
    d8test::Check(!MergeTrianglesToQuad(&dart, 0, 1) && dart.faces == before.faces, "the dart cannot be merged into a quad either");
  }
  {
    FaceMesh tet;
    tet.vertices = {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(0, 1, 0), Point3d(0, 0, 1)};
    tet.faces = {{0, 2, 1}, {0, 1, 3}, {3, 1, 2}, {2, 0, 3}};  // the edge 2-3 is only the closing edge of the faces (3,1,2) and (2,0,3)
    const FaceMesh before = tet;
    d8test::Check(!SwapDiagonal(&tet, 0, 1) && tet.faces == before.faces, "tetrahedron: the new edge 2-3 already exists, the swap is refused");
  }
  {
    FaceMesh same = m;
    same.faces = {{0, 1, 2}, {0, 1, 3}};
    d8test::Check(!SwapDiagonal(&same, 0, 1) && same.faces[1] == std::vector<int>({0, 1, 3}), "triangles that walk the shared edge in the same direction are refused");
    FaceMesh q = Grid(1, 1);
    q.faces.push_back({0, 2, 3});
    d8test::Check(!SwapDiagonal(&q, 0, 1) && !SwapDiagonal(&m, 0, 0) && !SwapDiagonal(&m, 0, 2) && !SwapDiagonal(&m, -1, 1), "a quad, the same face twice and ids out of range are refused");
    FaceMesh corner;
    corner.vertices = {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(0, 1, 0), Point3d(-1, 0, 0), Point3d(0, -1, 0)};
    corner.faces = {{0, 1, 2}, {0, 3, 4}};
    d8test::Check(!SwapDiagonal(&corner, 0, 1) && !MergeTrianglesToQuad(&corner, 0, 1), "two triangles that only touch at a corner are refused");
    // Straight corner: a = (0,0) lies on the segment from c = (-1,1) to d = (1,-1), b = (2,0): the four corners (a, d, b, c) are not strictly convex, so nothing changes. With
    // c moved to (-1/2,1) the corner at a turns by a positive angle (cross product 1/2) and every other corner is positive too (2, 7/2, 2): the swap gives (a,d,c) and (d,b,c).
    FaceMesh flat;
    flat.vertices = {Point3d(0, 0, 0), Point3d(2, 0, 0), Point3d(-1, 1, 0), Point3d(1, -1, 0)};
    flat.faces = {{0, 1, 2}, {1, 0, 3}};
    const FaceMesh flat_before = flat;
    d8test::Check(!SwapDiagonal(&flat, 0, 1) && flat.faces == flat_before.faces && !MergeTrianglesToQuad(&flat, 0, 1) && flat.faces == flat_before.faces, "a straight corner (three collinear corners) is not strictly convex: refused, nothing changes");
    flat.vertices[2] = Point3d(-0.5, 1, 0);
    FaceMesh merged = flat;
    d8test::Check(SwapDiagonal(&flat, 0, 1) && flat.faces[0] == std::vector<int>({0, 3, 2}) && flat.faces[1] == std::vector<int>({3, 1, 2}), "the corner opened to a positive turn: the swap is allowed and gives (0,3,2) and (3,1,2)");
    d8test::Check(MergeTrianglesToQuad(&merged, 0, 1) && merged.faces == std::vector<std::vector<int>>({{0, 3, 1, 2}}), "and the merge gives the single quad (0,3,1,2)");
  }
}

// D8-RHINO-MESH-0035: merge two triangles into a quadrangle. Same unit-square pair A = (0,1,2), B = (0,2,3): with (a,b,c) = (2,0,1), d = 3 the quad is (a,d,b,c) = (2,3,0,1), area 1 and counter-clockwise; it takes
// the first face's slot and the second face is removed (the next face moves down). Nothing changes for the dart, two triangles walking the shared edge the same way, a quad, or ids that do not exist.
D8_EXTRA_TEST(Sq24MeshMergeTrianglesToQuadMakesTheConvexQuad) {
  const double t = 1e-12;
  FaceMesh m;
  m.vertices = {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(1, 1, 0), Point3d(0, 1, 0), Point3d(2, 0, 0)};
  m.faces = {{0, 1, 2}, {0, 2, 3}, {1, 4, 2}};
  FaceMesh a = m;
  d8test::Check(MergeTrianglesToQuad(&a, 0, 1), "two triangles of a convex quad merge");
  d8test::Check(a.faces.size() == 2 && a.faces[0] == std::vector<int>({2, 3, 0, 1}) && a.faces[1] == std::vector<int>({1, 4, 2}), "the quad (2,3,0,1) takes the first slot, the third face moves down to slot 1");
  d8test::Check(Near(Shoelace(a, a.faces[0]), 1.0, t) && Near(ShoelaceTotal(a), 1.5, t), "the quad is counter-clockwise with area 1 (the whole mesh 3/2)");
  FaceMesh b = m;
  d8test::Check(MergeTrianglesToQuad(&b, 1, 0) && b.faces == std::vector<std::vector<int>>({{0, 1, 2, 3}, {1, 4, 2}}), "with the faces named the other way round the quad (0,1,2,3) takes the slot of the first-named face (1) and face 0 is removed");
  for (int e = 0; e < 8; ++e) {  // four planes at size 1, then the same four at size 1/1000 (the zero-vector start of a normal sum must not tilt a tiny face)
    Embedded em = MakeEmbedded(e % 4, e < 4 ? 1.0 : 1e-3);
    const bool merged = MergeTrianglesToQuad(&em.sq, 0, 1) && em.sq.faces == std::vector<std::vector<int>>({{2, 3, 0, 1}});
    const bool refused = !MergeTrianglesToQuad(&em.dart, 0, 1) && !MergeTrianglesToQuad(&em.straight, 0, 1) && em.dart.faces.size() == 2 && em.straight.faces.size() == 2;
    d8test::Check(merged && refused, Msg("in space (plane z=0, x=0, y=0, tilted): the square pair merges to (2,3,0,1); the dart and the straight corner are refused unchanged, embedding", e).c_str());
  }
  {
    FaceMesh tq;
    tq.vertices = {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(1, 1, 0), Point3d(0, 1, 0), Point3d(-1, 0.5, 0)};
    tq.faces = {{0, 1, 2}, {0, 2, 3, 4}};
    const FaceMesh tq_before = tq;
    d8test::Check(!MergeTrianglesToQuad(&tq, 0, 1) && !MergeTrianglesToQuad(&tq, 1, 0) && tq.faces == tq_before.faces, "a triangle with a quad that shares the edge is refused in both orders");
  }
  FaceMesh same = m;
  same.faces = {{0, 1, 2}, {0, 1, 3}};
  d8test::Check(!MergeTrianglesToQuad(&same, 0, 1) && same.faces.size() == 2, "triangles walking the shared edge the same way are not merged");
  FaceMesh q = Grid(1, 1);
  q.faces.push_back({0, 2, 3});
  d8test::Check(!MergeTrianglesToQuad(&q, 0, 1) && !MergeTrianglesToQuad(&m, 1, 1) && !MergeTrianglesToQuad(&m, 0, 7) && m.faces.size() == 3, "a quad, the same face twice and a missing id are refused without a change");
}

}  // namespace
