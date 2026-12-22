// SQ24 mesh squad: Catmull-Clark, Loop and topological subdivision of dino8/kernel/mesh_sq24.h. Every expected value is a closed form worked out here
// from the published masks (Catmull and Clark 1978, Loop 1987) or from counting, never read back from the code under test. The unit cube, the
// octahedron, the icosahedron and flat grids are small enough that every vertex of level 1 can be written down by hand.
#include <cmath>
#include <set>
#include <vector>

#include "dino8/kernel/mesh_edit.h"
#include "dino8/kernel/mesh_sq24.h"
#include "sq24_mesh_support.h"
#include "test_registry.h"

namespace {
using namespace sq24;
using dino8::kernel::CatmullClark;
using dino8::kernel::FaceMesh;
using dino8::kernel::FaceMeshFromMesh;
using dino8::kernel::LoopSubdivide;
using dino8::kernel::MeshFromFaceMesh;
using dino8::kernel::SplitFaces;
using dino8::kernel::SplitPattern;

// How many of the given points are found as a vertex of m, each vertex at most once.
int MatchPoints(const FaceMesh& m, const std::vector<Point3d>& pts, double tol) {
  std::set<int> used;
  int found = 0;
  for (const Point3d& p : pts) {
    const int id = FindVertex(m, p.x, p.y, p.z, tol);
    if (id >= 0 && used.insert(id).second) ++found;
  }
  return found;
}

// D8-GH-WEAVER-6901: Catmull-Clark subdivision.
// Cube [-1,1]^3 (V 8, E 12, F 6, every vertex has n = 3 edges). Face point = corner mean: (+-1,0,0) and permutations. Edge point (a + b + f1 + f2) / 4
// for the edge from (1,1,1) to (1,1,-1) between the faces x = 1 (point (1,0,0)) and y = 1 (point (0,1,0)): ((2,2,0) + (1,1,0)) / 4 = (3/4,3/4,0).
// Vertex point (Q + 2R + (n-3)P) / n at (1,1,1): Q = mean of the three face points = (1/3,1/3,1/3); R = mean of the midpoints (1,1,0),(1,0,1),(0,1,1)
// = (2/3,2/3,2/3); n - 3 = 0, so ((1/3) + 2 (2/3)) / 3 = 5/9 per axis. Octahedron (n = 4, triangles): the vertex (0,0,1) has face points
// (+-1/3,+-1/3,1/3), Q = (0,0,1/3); edge midpoints (+-1/2,0,1/2),(0,+-1/2,1/2), R = (0,0,1/2); ((0,0,1/3) + (0,0,1) + 1 P) / 4 = (0,0,7/12); the edge point
// of (1,0,0)-(0,1,0) between face points (1/3,1/3,+-1/3): ((1,1,0) + (2/3,2/3,0)) / 4 = (5/12,5/12,0). Counts by Euler: V' = V + E + F, F' = sum of face
// corners, E' = 2 E + sum of face corners.
D8_EXTRA_TEST(Sq24MeshCatmullClarkMatchesTheClassicMasksAndCounts) {
  const double t = 1e-12;
  {
    const FaceMesh c = Cube();
    const FaceMesh s = CatmullClark(c, 1);
    d8test::Check(s.vertices.size() == 26 && s.faces.size() == 24, "cube level 1: 26 vertices (8 + 12 + 6) and 24 quads");
    bool quads = true;
    for (const auto& f : s.faces) quads = quads && f.size() == 4;
    d8test::Check(quads, "cube level 1: every face is a quad");
    std::vector<Point3d> expected;
    for (int sx = -1; sx <= 1; sx += 2)
      for (int sy = -1; sy <= 1; sy += 2)
        for (int sz = -1; sz <= 1; sz += 2) expected.push_back(Point3d(sx * 5.0 / 9, sy * 5.0 / 9, sz * 5.0 / 9));
    for (int a = -1; a <= 1; a += 2) {
      for (int b = -1; b <= 1; b += 2) {
        expected.push_back(Point3d(a * 0.75, b * 0.75, 0));
        expected.push_back(Point3d(a * 0.75, 0, b * 0.75));
        expected.push_back(Point3d(0, a * 0.75, b * 0.75));
      }
      expected.push_back(Point3d(a, 0, 0));
      expected.push_back(Point3d(0, a, 0));
      expected.push_back(Point3d(0, 0, a));
    }
    d8test::Check(expected.size() == 26 && MatchPoints(s, expected, t) == 26, "cube level 1: the 26 points are the 8 vertex points (5/9), 12 edge points (3/4, 3/4, 0) and 6 face points, each to 1e-12");
    d8test::Check(NearPt(s.vertices[7], 5.0 / 9, 5.0 / 9, 5.0 / 9, t) && NearPt(s.vertices[0], -5.0 / 9, -5.0 / 9, -5.0 / 9, t),
                  "cube level 1: the old vertices keep their ids (vertex 7 = (1,1,1) moves to (5/9,5/9,5/9))");
    d8test::Check(NearPt(s.vertices[8], -0.75, 0, -0.75, t), "cube level 1: id 8 is the point of the first edge used (vertices 0 and 2) = (-3/4, 0, -3/4)");
    d8test::Check(NearPt(s.vertices[20], 0, 0, -1, t) && NearPt(s.vertices[25], 1, 0, 0, t), "cube level 1: face points come last in face order (face 0 at (0,0,-1), face 5 at (1,0,0))");
    d8test::Check(AllFacesOutward(s) && SignedVolume(s) > 0, "cube level 1: every quad still faces outward");
    d8test::Check(EdgeCount(s) == 48 && 26 - 48 + 24 == 2, "cube level 1: 48 edges (2 x 12 + 24), Euler characteristic 2");
    const auto nb = Neighbours(s);
    bool valences = true;
    for (int v = 0; v < 8; ++v) valences = valences && nb[v].size() == 3;
    for (int v = 8; v < 26; ++v) valences = valences && nb[v].size() == 4;
    d8test::Check(valences, "cube level 1: old vertices keep valence 3, edge and face points have valence 4");
    const FaceMesh s2 = CatmullClark(c, 2);
    d8test::Check(s2.vertices.size() == 98 && s2.faces.size() == 96 && EdgeCount(s2) == 192, "cube level 2: V 26 + 48 + 24 = 98, F 96, E 2 x 48 + 96 = 192");
    d8test::Check(CatmullClark(c, 0).vertices.size() == 8 && CatmullClark(c, 0).faces == c.faces, "level 0 returns the mesh unchanged");
  }
  {
    const FaceMesh o = Octahedron();
    const FaceMesh s = CatmullClark(o, 1);
    std::vector<Point3d> expected;
    for (int a = -1; a <= 1; a += 2) {
      expected.push_back(Point3d(a * 7.0 / 12, 0, 0));
      expected.push_back(Point3d(0, a * 7.0 / 12, 0));
      expected.push_back(Point3d(0, 0, a * 7.0 / 12));
      for (int b = -1; b <= 1; b += 2) {
        expected.push_back(Point3d(a * 5.0 / 12, b * 5.0 / 12, 0));
        expected.push_back(Point3d(a * 5.0 / 12, 0, b * 5.0 / 12));
        expected.push_back(Point3d(0, a * 5.0 / 12, b * 5.0 / 12));
        for (int c = -1; c <= 1; c += 2) expected.push_back(Point3d(a / 3.0, b / 3.0, c / 3.0));
      }
    }
    d8test::Check(s.vertices.size() == 26 && s.faces.size() == 24 && MatchPoints(s, expected, t) == 26,
                  "octahedron level 1: valence-4 vertex points (0,0,7/12), edge points (5/12,5/12,0), face points (1/3,1/3,1/3), all to 1e-12");
    d8test::Check(AllFacesOutward(s), "octahedron level 1: triangles become outward quads");
  }
  {
    // Open meshes. One quad (0,0)-(1,1): V 4 + 4 + 1 = 9, F 4. Each corner lies on two naked edges: (6 P + p1 + p2) / 8, so (0,0) -> (1/8,1/8).
    FaceMesh q;
    q.vertices = {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(1, 1, 0), Point3d(0, 1, 0)};
    q.faces = {{0, 1, 2, 3}};
    const FaceMesh s = CatmullClark(q, 1);
    d8test::Check(s.vertices.size() == 9 && s.faces.size() == 4, "one quad level 1: 9 vertices and 4 quads");
    d8test::Check(NearPt(s.vertices[0], 0.125, 0.125, 0, t) && NearPt(s.vertices[2], 0.875, 0.875, 0, t), "one quad: corners move by the boundary rule (6P + p1 + p2) / 8");
    d8test::Check(NearPt(s.vertices[4], 0.5, 0, 0, t) && NearPt(s.vertices[8], 0.5, 0.5, 0, t), "one quad: a naked edge point is its midpoint and the face point the centre");
    const FaceMesh f = CatmullClark(q, 1, true);
    d8test::Check(NearPt(f.vertices[0], 0, 0, 0, t) && NearPt(f.vertices[2], 1, 1, 0, t) && NearPt(f.vertices[4], 0.5, 0, 0, t),
                  "one quad with naked edges fixed: corners stay, the edge point stays the midpoint");
    // 2 x 2 grid: the centre (1,1) has n = 4 and Q = R = (1,1): (Q + 2R + P) / 4 = (1,1); the side vertex (1,0) is (6 (1,0) + (0,0) + (2,0)) / 8 = (1,0);
    // the interior edge (1,0)-(1,1) between face points (1/2,1/2) and (3/2,1/2): ((2,1) + (2,1)) / 4 = (1,1/2).
    const FaceMesh g = Grid(2, 2);
    const FaceMesh gs = CatmullClark(g, 1);
    d8test::Check(NearPt(gs.vertices[4], 1, 1, 0, t) && NearPt(gs.vertices[1], 1, 0, 0, t) && NearPt(gs.vertices[0], 0.125, 0.125, 0, t), "2 x 2 grid level 1: centre and side vertices stay, the corner moves to (1/8,1/8)");
    d8test::Check(FindVertex(gs, 1, 0.5, 0, t) >= 0 && gs.vertices.size() == 25 && gs.faces.size() == 16, "2 x 2 grid level 1: interior edge point (1,1/2), 9 + 12 + 4 = 25 vertices, 16 quads");
    const FaceMesh g2 = CatmullClark(g, 2);
    d8test::Check(g2.vertices.size() == 81 && g2.faces.size() == 64, "2 x 2 grid level 2: 25 + 40 + 16 = 81 vertices, 64 quads");
    // Two quads that touch only at the vertex (1,1) (it has four naked edges and stays), and an unused vertex 7 at (9,9,9) (no edge, stays); 8 vertices + 8 edges + 2 faces = 18.
    // Corner (1,0) lies on the two naked edges to (0,0) and (1,1): (6 (1,0) + (0,0) + (1,1)) / 8 = (7/8, 1/8).
    FaceMesh bt;
    bt.vertices = {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(1, 1, 0), Point3d(0, 1, 0), Point3d(2, 1, 0), Point3d(2, 2, 0), Point3d(1, 2, 0), Point3d(9, 9, 9)};
    bt.faces = {{0, 1, 2, 3}, {2, 4, 5, 6}};
    const FaceMesh bs = CatmullClark(bt, 1);
    d8test::Check(bs.vertices.size() == 18 && bs.faces.size() == 8 && NearPt(bs.vertices[2], 1, 1, 0, t) && NearPt(bs.vertices[7], 9, 9, 9, 0.0) && NearPt(bs.vertices[1], 0.875, 0.125, 0, t),
                  "two quads touching at one vertex (four naked edges) and an unused vertex: the pinch vertex (1,1) and the unused (9,9,9) stay, (1,0) goes to (7/8,1/8), 18 vertices, 8 quads");
  }
  {
    // The Mesh bridge: a cube read from a Mesh, subdivided and turned back into a closed Mesh.
    const FaceMesh c = Cube();
    const dino8::kernel::Mesh back = MeshFromFaceMesh(CatmullClark(c, 1));
    d8test::Check(back.VertexCount() == 26 && back.FaceCount() == 24 && back.IsClosedManifold() && back.Volume() > 0, "cube level 1 as a Mesh: 26 vertices, 24 faces, closed, positive volume");
    const FaceMesh round = FaceMeshFromMesh(MeshFromFaceMesh(c));
    d8test::Check(round.faces == c.faces && round.vertices.size() == 8 && NearPt(round.vertices[5], 1, -1, 1, 1e-7), "FaceMesh -> Mesh -> FaceMesh keeps the faces and vertices");
    FaceMesh pent;
    for (int i = 0; i < 5; ++i) pent.vertices.push_back(Point3d(std::cos(2 * 3.14159265358979 * i / 5), std::sin(2 * 3.14159265358979 * i / 5), 0));
    pent.faces = {{0, 1, 2, 3, 4}};
    const dino8::kernel::Mesh pm = MeshFromFaceMesh(pent);
    d8test::Check(pm.FaceCount() == 3 && Near(pm.Area(), 2.5 * std::sin(2 * 3.14159265358979 / 5), 1e-5), "a pentagon becomes the fan of 3 triangles with the area 5/2 sin(72 deg)");
  }
  {
    FaceMesh bad;
    bad.vertices = {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(0, 1, 0), Point3d(0, 0, 1), Point3d(1, 1, 1)};
    bad.faces = {{0, 1, 2}, {0, 1, 3}, {0, 1, 4}};
    d8test::Check(Throws<std::invalid_argument>([&] { CatmullClark(bad, 1); }), "an edge shared by three faces is refused");
    FaceMesh rep = bad;
    rep.faces = {{0, 1, 1}};
    d8test::Check(Throws<std::invalid_argument>([&] { CatmullClark(rep, 1); }), "a face that repeats a vertex is refused");
    FaceMesh oor = bad;
    oor.faces = {{0, 1, 5}};
    d8test::Check(Throws<std::invalid_argument>([&] { CatmullClark(oor, 1); }), "a vertex index out of range is refused");
    FaceMesh two = bad;
    two.faces = {{0, 1}};
    d8test::Check(Throws<std::invalid_argument>([&] { CatmullClark(two, 1); }), "a face with two corners is refused");
    d8test::Check(RefusesBrokenFaces(bad, [](const FaceMesh& m) { CatmullClark(m, 1); }) && RefusesBrokenFaces(bad, [](const FaceMesh& m) { CatmullClark(m, 1, true); }),
                  "broken faces (two corners, index equal to the vertex count, index -1, repeated corner) are refused");
    // Level 8 is the last accepted level: one quad gives 4^8 = 65 536 quads on (2^8 + 1)^2 = 66 049 vertices.
    FaceMesh oq;
    oq.vertices = {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(1, 1, 0), Point3d(0, 1, 0)};
    oq.faces = {{0, 1, 2, 3}};
    const FaceMesh c8 = CatmullClark(oq, 8);
    d8test::Check(c8.faces.size() == 65536 && c8.vertices.size() == 66049, "Catmull-Clark level 8 of one quad: 65536 quads on 66049 vertices");
    d8test::Check(Throws<std::invalid_argument>([&] { CatmullClark(Cube(), -1); }) && Throws<std::invalid_argument>([&] { CatmullClark(Cube(), 9); }), "levels outside 0..8 are refused");
  }
}

// D8-GH-WEAVER-6902: Loop subdivision.
// Regular icosahedron with the vertices (0,+-1,+-phi), (+-1,+-phi,0), (+-phi,0,+-1), phi = (1 + sqrt 5) / 2, edge length 2, radius r with r^2 = phi + 2.
// Its 12 vertices have valence 5; the five neighbours of a vertex P lie at cos = 1/sqrt 5 from it and are 5-fold symmetric, so they sum to sqrt 5 P.
// beta(5) = (1/5)(5/8 - (3/8 + cos(72 deg)/4)^2) with cos 72 = (sqrt 5 - 1)/4, so the moved vertex is (1 - 5 beta + sqrt 5 beta) P. The edge from
// A = (0,1,phi) to B = (0,-1,phi) has the opposite corners c = (phi,0,1) and d = (-phi,0,1) (both at distance 2 from A and B): its point is
// 3/8 (A + B) + 1/8 (c + d) = (0, 0, (6 phi + 2)/8) = (0,0,(3 phi + 1)/4). Counts: V' = V + E = 12 + 30 = 42, F' = 4 F = 80; every new vertex has
// valence 6 (the two ends, the two opposite corners, and the two edge points next to it) and the old ones keep 5.
// Octahedron: beta(4) = (1/4)(5/8 - (3/8)^2) = 31/256, the four neighbours of (0,0,1) sum to 0, so it moves to (1 - 31/64) (0,0,1) = (0,0,33/64); the edge
// (1,0,0)-(0,1,0) has opposite corners (0,0,+-1) that cancel in sum: 3/8 (1,1,0) = (3/8,3/8,0).
// Hexagon fan (centre O, rim at k 60 degrees): the centre has valence 6, beta = (1/6)(5/8 - (1/2)^2) = 1/16, neighbours' mean O, so it stays; the spoke edge
// to the rim (1,0) has opposite corners at 60 and -60 degrees: 3/8 (1,0) + 1/8 (1,0) = (1/2,0); the rim vertex (1,0) lies on two naked edges: 3/4 (1,0) +
// 1/8 ((1/2, +-sqrt3/2) summed = (1,0)) = (7/8,0).
D8_EXTRA_TEST(Sq24MeshLoopSubdivisionMatchesLoopsWeights) {
  const double t = 1e-12;
  const double phi = (1 + std::sqrt(5.0)) / 2;
  FaceMesh ico;
  for (int a = -1; a <= 1; a += 2)
    for (int b = -1; b <= 1; b += 2) {
      ico.vertices.push_back(Point3d(0, a, b * phi));
      ico.vertices.push_back(Point3d(a, b * phi, 0));
      ico.vertices.push_back(Point3d(b * phi, 0, a));
    }
  for (int i = 0; i < 12; ++i)
    for (int j = i + 1; j < 12; ++j)
      for (int k = j + 1; k < 12; ++k) {
        const double ij = ico.vertices[i].DistanceTo(ico.vertices[j]), jk = ico.vertices[j].DistanceTo(ico.vertices[k]), ki = ico.vertices[k].DistanceTo(ico.vertices[i]);
        if (Near(ij, 2, 1e-9) && Near(jk, 2, 1e-9) && Near(ki, 2, 1e-9)) {
          std::vector<int> f = {i, j, k};
          const Point3d &a = ico.vertices[i], &b = ico.vertices[j], &c = ico.vertices[k];
          const dino8::kernel::Vector3d n = ON_CrossProduct(b - a, c - b);
          if (n.x * a.x + n.y * a.y + n.z * a.z < 0) f = {i, k, j};
          ico.faces.push_back(f);
        }
      }
  d8test::Check(ico.faces.size() == 20 && AllFacesOutward(ico), "test fixture: the icosahedron has 20 outward triangles");
  const FaceMesh s = LoopSubdivide(ico, 1);
  d8test::Check(s.vertices.size() == 42 && s.faces.size() == 80 && EdgeCount(s) == 120, "icosahedron level 1: 42 vertices, 80 triangles, 120 edges");
  const auto nb = Neighbours(s);
  bool valences = true;
  for (int v = 0; v < 12; ++v) valences = valences && nb[v].size() == 5;
  for (int v = 12; v < 42; ++v) valences = valences && nb[v].size() == 6;
  d8test::Check(valences, "icosahedron level 1: old vertices keep valence 5, the 30 new vertices have valence 6");
  const double cos72 = (std::sqrt(5.0) - 1) / 4;
  const double beta = (0.625 - (0.375 + 0.25 * cos72) * (0.375 + 0.25 * cos72)) / 5;
  const double k = 1 - 5 * beta + std::sqrt(5.0) * beta;
  bool moved = true;
  for (int v = 0; v < 12; ++v) moved = moved && NearPt(s.vertices[v], k * ico.vertices[v].x, k * ico.vertices[v].y, k * ico.vertices[v].z, t);
  d8test::Check(moved, "icosahedron level 1: every old vertex moves to (1 - 5 beta + sqrt 5 beta) P, beta from Loop's formula, to 1e-12");
  d8test::Check(FindVertex(s, 0, 0, (3 * phi + 1) / 4, t) >= 12, "icosahedron level 1: the point of the edge (0,1,phi)-(0,-1,phi) is (0,0,(3 phi + 1)/4), a new vertex");
  {
    // All 30 edge points from a reference written here: for every pair of vertices at distance 2 (an edge) the two other vertices at distance 2 from both are c and d.
    std::vector<Point3d> expected;
    for (int i = 0; i < 12; ++i)
      for (int j = i + 1; j < 12; ++j) {
        if (!Near(ico.vertices[i].DistanceTo(ico.vertices[j]), 2, 1e-9)) continue;
        Point3d cd(0, 0, 0);
        int found = 0;
        for (int k = 0; k < 12; ++k) {
          if (k == i || k == j || !Near(ico.vertices[i].DistanceTo(ico.vertices[k]), 2, 1e-9) || !Near(ico.vertices[j].DistanceTo(ico.vertices[k]), 2, 1e-9)) continue;
          cd += ico.vertices[k];
          ++found;
        }
        const Point3d& a = ico.vertices[i];
        const Point3d& b = ico.vertices[j];
        if (found == 2) expected.push_back(Point3d(3.0 / 8 * (a.x + b.x) + cd.x / 8, 3.0 / 8 * (a.y + b.y) + cd.y / 8, 3.0 / 8 * (a.z + b.z) + cd.z / 8));
      }
    d8test::Check(expected.size() == 30 && MatchPoints(s, expected, t) == 30, "icosahedron level 1: all 30 edge points equal 3/8 (a + b) + 1/8 (c + d) from the brute-force neighbour search, to 1e-12");
  }
  d8test::Check(AllFacesOutward(s) && SignedVolume(s) > 0, "icosahedron level 1: the triangles keep facing outward");
  const FaceMesh s2 = LoopSubdivide(ico, 2);
  d8test::Check(s2.vertices.size() == 162 && s2.faces.size() == 320, "icosahedron level 2: 42 + 120 = 162 vertices, 320 triangles");
  {
    // Counts by recurrence V' = V + E, F' = 4 F, E' = 2 E + 3 F from (12, 30, 20): level 3 (642, 1920, 1280), level 4 (2562, 7680, 5120); Euler characteristic 2 each time.
    const FaceMesh s3 = LoopSubdivide(ico, 3);
    const FaceMesh s4 = LoopSubdivide(ico, 4);
    d8test::Check(s3.vertices.size() == 642 && s3.faces.size() == 1280 && EdgeCount(s3) == 1920, "icosahedron level 3: 642 vertices, 1280 triangles, 1920 edges");
    d8test::Check(s4.vertices.size() == 2562 && s4.faces.size() == 5120 && EdgeCount(s4) == 7680, "icosahedron level 4: 2562 vertices, 5120 triangles, 7680 edges");
    d8test::Check(AllFacesOutward(s4) && SignedVolume(s4) > 0 && SignedVolume(s4) < SignedVolume(ico), "icosahedron level 4: outward triangles, volume shrinking (Loop surfaces lie inside the control mesh)");
  }
  {
    // A 10 082-triangle plane: 71 x 71 vertices at the integer lattice, each unit square cut along its (i,j)-(i+1,j+1) diagonal, heights z = 2 x + 3 y.
    // Edges 70*71 + 70*71 + 70*70 = 14 840, so level 1 has 5 041 + 14 840 = 19 881 vertices, 4 x 9 800 = 39 200 triangles and 2 x 14 840 + 3 x 9 800 = 59 080 edges.
    // Every interior vertex has the six neighbours (+-1,0), (0,+-1), (1,1), (-1,-1): their mean is the vertex itself, so it stays; every new point is an affine
    // combination (weights sum to 1) of points of the plane, so all points stay on z = 2 x + 3 y.
    FaceMesh pl;
    for (int j = 0; j <= 70; ++j)
      for (int i = 0; i <= 70; ++i) pl.vertices.push_back(Point3d(i, j, 2.0 * i + 3.0 * j));
    for (int j = 0; j < 70; ++j)
      for (int i = 0; i < 70; ++i) {
        const int a = j * 71 + i;
        pl.faces.push_back({a, a + 1, a + 72});
        pl.faces.push_back({a, a + 72, a + 71});
      }
    const FaceMesh lp = LoopSubdivide(pl, 1);
    d8test::Check(pl.faces.size() == 9800 && lp.vertices.size() == 19881 && lp.faces.size() == 39200 && EdgeCount(lp) == 59080, "71 x 71 triangulated plane level 1: 19881 vertices, 39200 triangles, 59080 edges");
    bool stay = true, on_plane = true;
    for (int j = 1; j < 70; ++j)
      for (int i = 1; i < 70; ++i) stay = stay && NearPt(lp.vertices[j * 71 + i], i, j, 2.0 * i + 3.0 * j, t);
    for (const Point3d& p : lp.vertices) on_plane = on_plane && Near(p.z, 2 * p.x + 3 * p.y, 1e-9);
    d8test::Check(stay, "plane level 1: all 69 x 69 interior vertices (valence 6, symmetric neighbours) stay where they are");
    d8test::Check(on_plane, "plane level 1: every new point and every moved boundary point stays on the plane z = 2 x + 3 y");
    d8test::Check(FindVertex(lp, 35.5, 35, 2 * 35.5 + 3 * 35, t) >= 5041 && FindVertex(lp, 35.5, 35.5, 2 * 35.5 + 3 * 35.5, t) >= 5041, "plane level 1: the interior edge points are the edge midpoints (35.5,35) and (35.5,35.5)");
  }
  {
    const FaceMesh o = Octahedron();
    const FaceMesh so = LoopSubdivide(o, 1);
    d8test::Check(NearPt(so.vertices[4], 0, 0, 33.0 / 64, t) && NearPt(so.vertices[5], 0, 0, -33.0 / 64, t) && NearPt(so.vertices[0], 33.0 / 64, 0, 0, t),
                  "octahedron level 1: the valence-4 vertex (0,0,1) moves to (0,0,33/64)");
    d8test::Check(FindVertex(so, 0.375, 0.375, 0, t) >= 6 && FindVertex(so, -0.375, 0.375, 0, t) >= 6 && so.vertices.size() == 18 && so.faces.size() == 32,
                  "octahedron level 1: edge points (3/8,3/8,0), 6 + 12 vertices, 32 triangles");
  }
  {
    FaceMesh hex;
    hex.vertices.push_back(Point3d(0, 0, 0));
    for (int i = 0; i < 6; ++i) hex.vertices.push_back(Point3d(std::cos(i * 3.14159265358979323846 / 3), std::sin(i * 3.14159265358979323846 / 3), 0));
    for (int i = 0; i < 6; ++i) hex.faces.push_back({0, 1 + i, 1 + (i + 1) % 6});
    const FaceMesh s6 = LoopSubdivide(hex, 1);
    d8test::Check(s6.vertices.size() == 19 && s6.faces.size() == 24, "hexagon fan level 1: 7 + 12 = 19 vertices, 24 triangles");
    d8test::Check(NearPt(s6.vertices[0], 0, 0, 0, t), "hexagon fan: the valence-6 centre stays (beta = 1/16)");
    d8test::Check(NearPt(s6.vertices[1], 0.875, 0, 0, t), "hexagon fan: the rim vertex (1,0) moves to (7/8,0) by the boundary rule 3/4 P + 1/8 (p1 + p2)");
    d8test::Check(FindVertex(s6, 0.5, 0, 0, t) >= 7 && FindVertex(s6, 0.75, std::sqrt(3.0) / 4, 0, t) >= 7, "hexagon fan: the spoke point is (1/2,0), the rim edge point is its midpoint (3/4, sqrt3/4)");
    const FaceMesh fx = LoopSubdivide(hex, 1, true);
    d8test::Check(NearPt(fx.vertices[1], 1, 0, 0, t) && NearPt(fx.vertices[0], 0, 0, 0, t), "hexagon fan with naked edges fixed: the rim stays");
    bool flat = true;
    for (const Point3d& p : s6.vertices) flat = flat && p.z == 0;
    d8test::Check(flat && Shoelace(s6, s6.faces[0]) > 0, "hexagon fan level 1: a flat mesh stays flat and keeps counter-clockwise triangles");
  }
  {
    // Two triangles (0,1,2) and (0,3,4) touching only at vertex 0 (four naked edges: it stays) and an unused vertex 5 (stays). Vertex 1 = (1,0) lies on the naked edges to (0,0) and
    // (0,1): 3/4 (1,0) + 1/8 ((0,0) + (0,1)) = (3/4, 1/8). 6 vertices + 6 edges = 12, 8 triangles.
    FaceMesh bt;
    bt.vertices = {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(0, 1, 0), Point3d(-1, 0, 0), Point3d(0, -1, 0), Point3d(9, 9, 9)};
    bt.faces = {{0, 1, 2}, {0, 3, 4}};
    const FaceMesh bs = LoopSubdivide(bt, 1);
    d8test::Check(bs.vertices.size() == 12 && bs.faces.size() == 8 && NearPt(bs.vertices[0], 0, 0, 0, t) && NearPt(bs.vertices[5], 9, 9, 9, 0.0) && NearPt(bs.vertices[1], 0.75, 0.125, 0, t),
                  "two triangles touching at one vertex and an unused vertex: the pinch vertex and the unused vertex stay, (1,0) goes to (3/4,1/8), 12 vertices, 8 triangles");
    FaceMesh three;
    three.vertices = {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(0, 1, 0), Point3d(0, 0, 1), Point3d(1, 1, 1)};
    three.faces = {{0, 1, 2}, {0, 1, 3}, {0, 1, 4}};
    d8test::Check(Throws<std::invalid_argument>([&] { LoopSubdivide(three, 1); }), "Loop subdivision refuses an edge shared by three faces");
    d8test::Check(RefusesBrokenFaces(bt, [](const FaceMesh& m) { LoopSubdivide(m, 1); }), "Loop subdivision refuses broken faces (two corners, index equal to the vertex count, index -1, repeated corner)");
    d8test::Check(Throws<std::invalid_argument>([&] { LoopSubdivide(Grid(1, 1), 1); }), "Loop subdivision refuses a quad");
    FaceMesh ot;
    ot.vertices = {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(0, 1, 0)};
    ot.faces = {{0, 1, 2}};
    d8test::Check(LoopSubdivide(ot, 8).faces.size() == 65536, "Loop level 8 (the last accepted level) of one triangle: 4^8 = 65536 triangles");
    d8test::Check(Throws<std::invalid_argument>([&] { LoopSubdivide(Octahedron(), 9); }) && Throws<std::invalid_argument>([&] { LoopSubdivide(Octahedron(), -1); }), "levels outside 0..8 are refused");
    d8test::Check(LoopSubdivide(Octahedron(), 0).faces == Octahedron().faces, "level 0 returns the mesh unchanged");
  }
}

// D8-GH-WEAVER-6903: topological splits. 4 x 4 grid of unit quads (25 vertices, 16 faces, area 16). Quad split level n: every quad gives 4, so
// 16 x 4^n faces on the grid of pitch 1/2^n: (4 x 2^n + 1)^2 vertices, every vertex coordinate a multiple of 1/2^n, area still 16. Triangle fan of 8 around the
// centre of the unit circle: area 8 (1/2) sin 45 deg = 2 sqrt 2; Sierpinski keeps 3 corner triangles of 4 (each a quarter of the area): 8 x 3^n triangles
// and area 2 sqrt 2 (3/4)^n. Inner face split of the unit square: 4 corner triangles (area 1/8 each) and the midpoint diamond (area 1/2), 8 + 4 + ... = 5 faces.
// One triangle: Quad split gives 3 quads of area A/3; the inner split gives 3 corner triangles and the middle triangle, each A/4.
D8_EXTRA_TEST(Sq24MeshTopologicalSplitsGiveTheAnalyticFaceCounts) {
  const double t = 1e-12;
  const FaceMesh g = Grid(4, 4);
  for (int n = 1; n <= 3; ++n) {
    const FaceMesh s = SplitFaces(g, SplitPattern::Quad, n);
    const int pow2 = 1 << n;
    const int side = 4 * pow2 + 1;
    d8test::Check(static_cast<int>(s.faces.size()) == 16 * pow2 * pow2 && static_cast<int>(s.vertices.size()) == side * side, Msg("quad split: faces 16 x 4^n and (4 x 2^n + 1)^2 vertices, level", n).c_str());
    bool lattice = true;
    for (const Point3d& p : s.vertices) {
      lattice = lattice && Near(p.x * pow2, std::round(p.x * pow2), 1e-9) && Near(p.y * pow2, std::round(p.y * pow2), 1e-9) && p.z == 0;
    }
    d8test::Check(lattice && Near(ShoelaceTotal(s), 16, 1e-9), Msg("quad split: every vertex on the lattice of pitch 1/2^n, area 16 kept, level", n).c_str());
    bool quads = true;
    for (const auto& f : s.faces) quads = quads && f.size() == 4 && Shoelace(s, f) > 0 && Near(Shoelace(s, f), 1.0 / (pow2 * pow2), 1e-12);
    d8test::Check(quads, Msg("quad split: every face is a counter-clockwise quad of area 1/4^n, level", n).c_str());
  }
  FaceMesh fan;
  fan.vertices.push_back(Point3d(0, 0, 0));
  for (int i = 0; i < 8; ++i) fan.vertices.push_back(Point3d(std::cos(i * 3.14159265358979323846 / 4), std::sin(i * 3.14159265358979323846 / 4), 0));
  for (int i = 0; i < 8; ++i) fan.faces.push_back({0, 1 + i, 1 + (i + 1) % 8});
  d8test::Check(Near(ShoelaceTotal(fan), 2 * std::sqrt(2.0), 1e-12), "fixture: the 8-triangle fan has area 2 sqrt 2");
  double expect = 2 * std::sqrt(2.0);
  int faces = 8;
  for (int n = 1; n <= 3; ++n) {
    const FaceMesh s = SplitFaces(fan, SplitPattern::Sierpinski, n);
    faces *= 3;
    expect *= 0.75;
    bool tris = true;
    for (const auto& f : s.faces) tris = tris && f.size() == 3 && Shoelace(s, f) > 0;
    d8test::Check(static_cast<int>(s.faces.size()) == faces && tris, Msg("Sierpinski: 8 x 3^n counter-clockwise triangles, level", n).c_str());
    d8test::Check(Near(ShoelaceTotal(s), expect, 1e-12), Msg("Sierpinski: area 2 sqrt 2 (3/4)^n, level", n).c_str());
  }
  {
    const FaceMesh s = SplitFaces(fan, SplitPattern::Sierpinski, 1);
    d8test::Check(s.vertices.size() == 9 + 16 && UsedVertexCount(s) == 25, "Sierpinski level 1 on the fan: 9 vertices + 16 shared midpoints (8 spokes and 8 rim edges), all used");
    d8test::Check(Throws<std::invalid_argument>([&] { SplitFaces(g, SplitPattern::Sierpinski, 1); }), "Sierpinski refuses quads");
  }
  {
    FaceMesh sq = Grid(1, 1);
    const FaceMesh s = SplitFaces(sq, SplitPattern::InnerFace, 1);
    d8test::Check(s.faces.size() == 5 && s.vertices.size() == 8, "inner split of a unit square: 4 corner triangles and the inner quad, 4 + 4 vertices");
    int tri = 0, quad = 0;
    for (const auto& f : s.faces) (f.size() == 3 ? tri : quad) += 1;
    d8test::Check(tri == 4 && quad == 1 && s.faces[4].size() == 4 && Near(Shoelace(s, s.faces[4]), 0.5, 1e-12) && Near(Shoelace(s, s.faces[0]), 0.125, 1e-12), "inner split of a unit square: the inner quad (last) is the diamond of area 1/2, each corner triangle 1/8");
    d8test::Check(Near(ShoelaceTotal(s), 1, 1e-12), "inner split: area kept");
    FaceMesh tri3;
    tri3.vertices = {Point3d(0, 0, 0), Point3d(4, 0, 0), Point3d(0, 2, 0)};
    tri3.faces = {{0, 1, 2}};
    const FaceMesh qs = SplitFaces(tri3, SplitPattern::Quad, 1);
    bool thirds = qs.faces.size() == 3 && qs.vertices.size() == 7;
    for (const auto& f : qs.faces) thirds = thirds && f.size() == 4 && Near(Shoelace(qs, f), 4.0 / 3, 1e-12);
    d8test::Check(thirds && FindVertex(qs, 4.0 / 3, 2.0 / 3, 0, t) == 6, "quad split of a triangle (area 4): 3 quads of area 4/3 around the centroid (4/3, 2/3), the centroid is the last vertex");
    const FaceMesh is = SplitFaces(tri3, SplitPattern::InnerFace, 1);
    bool quarter = is.faces.size() == 4;
    for (const auto& f : is.faces) quarter = quarter && f.size() == 3 && Near(Shoelace(is, f), 1.0, 1e-12);
    d8test::Check(quarter, "inner split of a triangle (area 4): four triangles of area 1");
  }
  {
    d8test::Check(SplitFaces(g, SplitPattern::Quad, 0).faces == g.faces, "level 0 returns the mesh unchanged");
    {
      // Corner triangles by position: the triangle (0,0), (4,0), (0,4) splits into (c, midpoint of the next edge, midpoint of the previous edge) at each corner c in order:
      // (0,0),(2,0),(0,2); (4,0),(2,2),(2,0); (0,4),(0,2),(2,2); the inner split adds the midpoint triangle (2,0),(2,2),(0,2); the Sierpinski pattern leaves that one out.
      FaceMesh big;
      big.vertices = {Point3d(0, 0, 0), Point3d(4, 0, 0), Point3d(0, 4, 0)};
      big.faces = {{0, 1, 2}};
      const double want[4][3][2] = {{{0, 0}, {2, 0}, {0, 2}}, {{4, 0}, {2, 2}, {2, 0}}, {{0, 4}, {0, 2}, {2, 2}}, {{2, 0}, {2, 2}, {0, 2}}};
      const FaceMesh sp = SplitFaces(big, SplitPattern::Sierpinski, 1);
      const FaceMesh inn = SplitFaces(big, SplitPattern::InnerFace, 1);
      bool ok = sp.faces.size() == 3 && inn.faces.size() == 4;
      for (int f = 0; f < 4; ++f) {
        for (int c = 0; c < 3; ++c) {
          if (f < 3) ok = ok && NearPt(sp.vertices[sp.faces[f][c]], want[f][c][0], want[f][c][1], 0, 1e-12);
          ok = ok && NearPt(inn.vertices[inn.faces[f][c]], want[f][c][0], want[f][c][1], 0, 1e-12);
        }
      }
      d8test::Check(ok, "triangle (0,0),(4,0),(0,4): Sierpinski gives the three corner triangles and the inner split adds the midpoint triangle, every corner at its hand-computed position");
    }
    FaceMesh st;
    st.vertices = {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(0, 1, 0)};
    st.faces = {{0, 1, 2}};
    d8test::Check(SplitFaces(st, SplitPattern::Sierpinski, 8).faces.size() == 6561 && SplitFaces(st, SplitPattern::InnerFace, 8).faces.size() == 65536, "level 8 (the last accepted level) of one triangle: Sierpinski 3^8 = 6561 triangles, inner split 4^8 = 65536 faces");
    d8test::Check(Throws<std::invalid_argument>([&] { SplitFaces(g, SplitPattern::Quad, 9); }) && Throws<std::invalid_argument>([&] { SplitFaces(g, SplitPattern::Quad, -1); }), "levels outside 0..8 are refused");
    FaceMesh bad = g;
    bad.faces[0] = {0, 1, 99, 5};
    d8test::Check(Throws<std::invalid_argument>([&] { SplitFaces(bad, SplitPattern::Quad, 1); }), "an out-of-range corner is refused");
    FaceMesh three;
    three.vertices = {Point3d(0, 0, 0), Point3d(1, 0, 0), Point3d(0, 1, 0), Point3d(0, 0, 1), Point3d(1, 1, 1)};
    three.faces = {{0, 1, 2}, {0, 1, 3}, {0, 1, 4}};
    d8test::Check(Throws<std::invalid_argument>([&] { SplitFaces(three, SplitPattern::Quad, 1); }) && Throws<std::invalid_argument>([&] { SplitFaces(three, SplitPattern::Sierpinski, 1); }), "an edge shared by three faces is refused by the splits");
    d8test::Check(RefusesBrokenFaces(g, [](const FaceMesh& m) { SplitFaces(m, SplitPattern::Quad, 1); }) && RefusesBrokenFaces(g, [](const FaceMesh& m) { SplitFaces(m, SplitPattern::InnerFace, 1); }),
                  "broken faces (two corners, index equal to the vertex count, index -1, repeated corner) are refused by every split pattern");
  }
}

}  // namespace
