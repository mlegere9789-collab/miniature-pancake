// SQ17 mesh squad: the meshing settings of the region tessellator (maximum edge length, maximum angle between neighbouring faces, maximum distance of an edge
// from the surface, minimum initial grid). The oracles are closed forms of a flat rectangle and of a sphere of radius 2, measured on the output mesh with code
// written here: edge lengths from the vertex coordinates, the turn between two faces from their cross products, the distance of an edge midpoint from the sphere
// as r - |midpoint|, the grid from the distinct vertex coordinates.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <stdexcept>
#include <utility>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/surface.h"
#include "dino8/kernel/tessellation_refine.h"
#include "test_registry.h"

namespace {

using dino8::kernel::Mesh;
using dino8::kernel::NurbsSurface;
using dino8::kernel::Point3d;
using dino8::kernel::RegionRefineOptions;
using dino8::kernel::TessellateSurfaceRegionAdaptive;

const char* W(const char* fmt, double a = 0, double b = 0, double c = 0, double d = 0) {
  static char buf[8][300];
  static int slot = 0;
  slot = (slot + 1) % 8;
  std::snprintf(buf[slot], sizeof buf[slot], fmt, a, b, c, d);
  return buf[slot];
}

template <typename F>
bool Throws(F&& f) {
  try {
    f();
  } catch (const std::invalid_argument&) {
    return true;
  }
  return false;
}

struct V {
  double x, y, z;
};
V Sub(V a, V b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
V Cross(V a, V b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
double Dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
double Len(V a) { return std::sqrt(Dot(a, a)); }

V P(const Mesh& m, int i) { return {m.raw().m_V[i].x, m.raw().m_V[i].y, m.raw().m_V[i].z}; }

// every triangle of the mesh as vertex indices (a quad is split along 0-2)
std::vector<std::array<int, 3>> Tris(const Mesh& m) {
  std::vector<std::array<int, 3>> out;
  for (int f = 0; f < m.raw().m_F.Count(); ++f) {
    const ON_MeshFace& face = m.raw().m_F[f];
    out.push_back({face.vi[0], face.vi[1], face.vi[2]});
    if (face.IsQuad()) out.push_back({face.vi[0], face.vi[2], face.vi[3]});
  }
  return out;
}

double LongestEdge(const Mesh& m) {
  double longest = 0;
  for (const auto& t : Tris(m))
    for (int k = 0; k < 3; ++k) longest = std::max(longest, Len(Sub(P(m, t[k]), P(m, t[(k + 1) % 3]))));
  return longest;
}

double MeshArea(const Mesh& m) {
  double a = 0;
  for (const auto& t : Tris(m)) a += 0.5 * Len(Cross(Sub(P(m, t[1]), P(m, t[0])), Sub(P(m, t[2]), P(m, t[0]))));
  return a;
}

// largest angle between the unit normals of two triangles that share an edge (same vertex indices)
double LargestTurn(const Mesh& m) {
  const auto tris = Tris(m);
  std::map<std::pair<int, int>, std::vector<V>> byEdge;
  for (const auto& t : tris) {
    V n = Cross(Sub(P(m, t[1]), P(m, t[0])), Sub(P(m, t[2]), P(m, t[0])));
    const double l = Len(n);
    if (l < 1e-14) continue;
    n = {n.x / l, n.y / l, n.z / l};
    for (int k = 0; k < 3; ++k) {
      int a = t[k], b = t[(k + 1) % 3];
      if (a > b) std::swap(a, b);
      byEdge[{a, b}].push_back(n);
    }
  }
  double worst = 0;
  for (const auto& e : byEdge)
    for (size_t i = 0; i < e.second.size(); ++i)
      for (size_t j = i + 1; j < e.second.size(); ++j) worst = std::max(worst, std::acos(std::max(-1.0, std::min(1.0, Dot(e.second[i], e.second[j])))));
  return worst;
}

// distance of the midpoint of every triangle edge from the sphere of radius r about the origin
double WorstEdgeMidpointDistance(const Mesh& m, double r) {
  double worst = 0;
  for (const auto& t : Tris(m))
    for (int k = 0; k < 3; ++k) {
      const V a = P(m, t[k]), b = P(m, t[(k + 1) % 3]);
      worst = std::max(worst, std::abs(r - Len({(a.x + b.x) / 2, (a.y + b.y) / 2, (a.z + b.z) / 2})));
    }
  return worst;
}

NurbsSurface Rect(double w, double h) {
  std::vector<Point3d> g = {Point3d(0, 0, 0), Point3d(0, h, 0), Point3d(w, 0, 0), Point3d(w, h, 0)};
  return NurbsSurface::FromControlGrid(g, 2, 2, 1, 1);
}

NurbsSurface Sphere(double r) {
  ON_Sphere sph(ON_3dPoint(0, 0, 0), r);
  ON_NurbsSurface ns;
  sph.GetNurbForm(ns);
  NurbsSurface s;
  s.raw() = ns;
  return s;
}

Mesh Tess(const NurbsSurface& s, const RegionRefineOptions& o) { return TessellateSurfaceRegionAdaptive(s, o); }

bool AllOnSphere(const Mesh& m, double r) {
  for (int i = 0; i < m.raw().m_V.Count(); ++i)
    if (std::abs(Len(P(m, i)) - r) > 1e-5) return false;
  return true;
}

}  // namespace

// Clause list for Mesh maximum edge length (the max_edge_length setting): (1) with a setting L > 0 no edge of any triangle is longer than L: a flat 12 x 8 rectangle
// with L = 1.5 and a sphere of radius 2 with L = 1.0 are checked from the vertex coordinates; (2) the surface is still covered exactly: the flat mesh has area 96, lies in z = 0 and every
// triangle faces +z, and the sphere mesh has every vertex on the sphere; (3) the limit really works: with the setting 0 (off) the same rectangle has an edge longer than L (the
// starting grid cells are 3 x 2); (4) the triangle count is at least mesh area / (sqrt 3 / 4 L^2), because an equilateral triangle is the largest one whose edges are all at most L
// (flat: 99 or more); (5) a smaller L gives more triangles (L = 0.5 over L = 1.0 on the sphere: at least twice as many); (6) a negative, NaN or infinite setting is refused and 0 is
// accepted.
D8_EXTRA_TEST(Sq17MeshMaxEdgeLengthBoundsEveryEdge) {
  const double kSqrt3Over4 = std::sqrt(3.0) / 4.0;
  {
    RegionRefineOptions o;
    o.chord_tolerance = 10.0;
    const Mesh off = Tess(Rect(12, 8), o);
    d8test::Check(LongestEdge(off) > 1.5, W("setting off: the longest edge of the 12 x 8 rectangle is %.3f, more than 1.5", LongestEdge(off)));
    o.max_edge_length = 1.5;
    const Mesh m = Tess(Rect(12, 8), o);
    const double longest = LongestEdge(m);
    d8test::Check(longest <= 1.5 * (1 + 1e-9) && longest > 0.5, W("flat 12 x 8, L = 1.5: the longest edge is %.4f, at most 1.5", longest));
    bool flat = true, facing = true;
    for (int i = 0; i < m.raw().m_V.Count(); ++i) flat = flat && std::abs(m.raw().m_V[i].z) < 1e-9;
    for (const auto& t : Tris(m)) facing = facing && Cross(Sub(P(m, t[1]), P(m, t[0])), Sub(P(m, t[2]), P(m, t[0]))).z > 0;
    d8test::Check(std::abs(MeshArea(m) - 96.0) < 1e-6 && flat && facing, W("flat 12 x 8, L = 1.5: area %.6f = 96, all in z = 0, all triangles face +z", MeshArea(m)));
    const double bound = MeshArea(m) / (kSqrt3Over4 * 1.5 * 1.5);
    d8test::Check(double(Tris(m).size()) >= bound && Tris(m).size() >= 99, W("flat 12 x 8, L = 1.5: %.0f triangles, at least area / (sqrt 3 / 4 L^2) = %.1f", double(Tris(m).size()), bound));
  }
  {
    RegionRefineOptions o;
    o.chord_tolerance = 10.0;
    o.max_edge_length = 1.0;
    const Mesh m = Tess(Sphere(2.0), o);
    d8test::Check(LongestEdge(m) <= 1.0 * (1 + 1e-9), W("sphere r = 2, L = 1: the longest edge is %.4f, at most 1", LongestEdge(m)));
    d8test::Check(AllOnSphere(m, 2.0), "sphere r = 2, L = 1: every vertex is on the sphere");
    const double bound = MeshArea(m) / (kSqrt3Over4 * 1.0);
    d8test::Check(double(Tris(m).size()) >= bound, W("sphere r = 2, L = 1: %.0f triangles, at least the area bound %.1f", double(Tris(m).size()), bound));
    o.max_edge_length = 0.5;
    const Mesh fine = Tess(Sphere(2.0), o);
    d8test::Check(LongestEdge(fine) <= 0.5 * (1 + 1e-9) && fine.FaceCount() >= 2 * m.FaceCount(), W("L = 0.5: longest edge %.4f, and %.0f faces (L = 1 gave %.0f): at least twice as many", LongestEdge(fine), double(fine.FaceCount()), double(m.FaceCount())));
    o.max_edge_length = 0.0;
    d8test::Check(LongestEdge(Tess(Sphere(2.0), o)) > 1.0, "setting 0 (off): the sphere keeps edges longer than 1");
  }
  {
    RegionRefineOptions neg, nan, inf, zero;
    neg.max_edge_length = -0.5;
    nan.max_edge_length = std::nan("");
    inf.max_edge_length = INFINITY;
    zero.max_edge_length = 0.0;
    d8test::Check(Throws([&] { Tess(Rect(2, 2), neg); }) && Throws([&] { Tess(Rect(2, 2), nan); }) && Throws([&] { Tess(Rect(2, 2), inf); }) && !Throws([&] { Tess(Rect(2, 2), zero); }), "a setting of -0.5, NaN or infinity is refused; 0 is accepted");
  }
}

// Clause list for Mesh maximum angle (the angle_tolerance setting, in radians, 0 = off): (1) with a setting a no two triangles that share an edge have normals more than a apart
// (sphere of radius 2 at 0.6, 0.3 and 0.15 rad, the turn measured from the cross products of the output triangles); (2) the limit is what refines: the same sphere with the
// setting off (and a loose chord tolerance) has a turn above 0.6; (3) halving the angle roughly quadruples the faces of the sphere (a turn of a on a sphere of radius r goes
// with an edge of r a, so the count goes with 1 / a^2): between 3 and 5.5 times as many; (4) a flat rectangle needs no refinement: with 0.1 rad the mesh is the same
// as with the setting off, its turn is 0; (5) the vertices stay on the sphere; (6) a setting below 0, above pi or not a number is refused; 0 and pi are accepted.
D8_EXTRA_TEST(Sq17MeshMaxAngleBoundsTheTurnBetweenNeighbours) {
  RegionRefineOptions base;
  base.chord_tolerance = 10.0;
  const Mesh off = Tess(Sphere(2.0), base);
  d8test::Check(LargestTurn(off) > 0.6, W("setting off: the coarse sphere has a turn of %.3f rad, above 0.6", LargestTurn(off)));
  int count[3] = {0, 0, 0};
  int idx = 0;
  for (const double a : {0.6, 0.3, 0.15}) {
    RegionRefineOptions o = base;
    o.angle_tolerance = a;
    const Mesh m = Tess(Sphere(2.0), o);
    const double turn = LargestTurn(m);
    d8test::Check(turn <= a + 1e-6 && turn > 0.0, W("sphere, limit %.2f rad: the largest turn between neighbours is %.4f rad", a, turn));
    d8test::Check(AllOnSphere(m, 2.0), "the vertices stay on the sphere");
    count[idx++] = m.FaceCount();
  }
  {
    const double r1 = double(count[1]) / count[0], r2 = double(count[2]) / count[1];
    d8test::Check(r1 > 3.0 && r1 < 5.5 && r2 > 3.0 && r2 < 5.5, W("halving the angle: %.2f then %.2f times the faces (about 4)", r1, r2));
  }
  {
    RegionRefineOptions o = base;
    const Mesh a = Tess(Rect(6, 6), o);
    o.angle_tolerance = 0.1;
    const Mesh b = Tess(Rect(6, 6), o);
    d8test::Check(a.FaceCount() == b.FaceCount() && a.raw().m_V.Count() == b.raw().m_V.Count() && LargestTurn(b) < 1e-9, W("a flat rectangle with 0.1 rad: the same %.0f faces as with the setting off, turn 0", double(b.FaceCount())));
  }
  {
    RegionRefineOptions neg, big, nan, zero, pi;
    neg.angle_tolerance = -0.1;
    big.angle_tolerance = 3.2;
    nan.angle_tolerance = std::nan("");
    zero.angle_tolerance = 0.0;
    pi.angle_tolerance = ON_PI;
    d8test::Check(Throws([&] { Tess(Rect(2, 2), neg); }) && Throws([&] { Tess(Rect(2, 2), big); }) && Throws([&] { Tess(Rect(2, 2), nan); }) && !Throws([&] { Tess(Rect(2, 2), zero); }) && !Throws([&] { Tess(Rect(2, 2), pi); }),
                  "a setting of -0.1, 3.2 or NaN is refused; 0 and pi are accepted");
  }
}

// Clause list for Mesh maximum distance, edge to surface (the chord_tolerance setting): (1) every edge of the mesh of a sphere of radius 2 stays within the setting of the
// surface: the midpoint of every triangle edge is 2 - |midpoint| from the sphere and that is at most the setting (0.1, 0.025); (2) the vertices are on the sphere; (3) with the
// setting very loose the coarse mesh has an edge that is further than 0.1 from the sphere; (4) a quarter of the distance gives about four times the faces (the sag of an edge
// of length l is l^2 / (8 r), so the count goes with 1 / tolerance): between 3 and 5.5 times as many; (5) a flat surface has no deviation and keeps its starting grid whatever
// the setting (a 6 x 6 square with 1e-6 has the same faces as with 10); (6) a setting of 0, below 0, NaN or infinity is refused.
D8_EXTRA_TEST(Sq17MeshMaxDistanceEdgeToSurfaceBoundsTheSag) {
  RegionRefineOptions loose;
  loose.chord_tolerance = 10.0;
  d8test::Check(WorstEdgeMidpointDistance(Tess(Sphere(2.0), loose), 2.0) > 0.1, W("setting 10 (loose): the coarse sphere has an edge midpoint %.3f from the surface", WorstEdgeMidpointDistance(Tess(Sphere(2.0), loose), 2.0)));
  int faces[2] = {0, 0};
  int i = 0;
  for (const double tol : {0.1, 0.025}) {
    RegionRefineOptions o;
    o.chord_tolerance = tol;
    const Mesh m = Tess(Sphere(2.0), o);
    const double worst = WorstEdgeMidpointDistance(m, 2.0);
    d8test::Check(worst <= tol + 1e-9 && worst > tol / 20, W("sphere r = 2, tolerance %.3f: the worst edge midpoint is %.4f from the surface", tol, worst));
    d8test::Check(AllOnSphere(m, 2.0), "the vertices are on the sphere");
    faces[i++] = m.FaceCount();
  }
  {
    const double ratio = double(faces[1]) / faces[0];
    d8test::Check(ratio > 3.0 && ratio < 5.5, W("a quarter of the distance gives %.2f times the faces (about 4)", ratio));
  }
  {
    RegionRefineOptions a, b;
    a.chord_tolerance = 1e-6;
    b.chord_tolerance = 10.0;
    d8test::Check(Tess(Rect(6, 6), a).FaceCount() == Tess(Rect(6, 6), b).FaceCount(), "a flat square has no deviation: the same faces for 1e-6 and 10");
  }
  {
    RegionRefineOptions zero, neg, nan, inf;
    zero.chord_tolerance = 0.0;
    neg.chord_tolerance = -0.1;
    nan.chord_tolerance = std::nan("");
    inf.chord_tolerance = INFINITY;
    d8test::Check(Throws([&] { Tess(Rect(2, 2), zero); }) && Throws([&] { Tess(Rect(2, 2), neg); }) && Throws([&] { Tess(Rect(2, 2), nan); }) && Throws([&] { Tess(Rect(2, 2), inf); }), "a tolerance of 0, -0.1, NaN or infinity is refused");
  }
}

// Clause list for Mesh minimum initial grid (the min_divisions setting): (1) the starting grid of a flat square has n x n cells for the setting n, each cut into 2 triangles, so
// 2 n^2 faces and (n + 1)^2 vertices for n = 1, 2, 3, 5 (the cells are the distinct vertex coordinates along x and y, spaced 8 / n); (2) the grid is not refined further on a flat
// surface (the faces are exactly 2 n^2); (3) a rectangle 8 x 4 with a limit of 2.5 on the cell aspect (a cell is 2:1) keeps n x n cells; (4) a setting below 1 is refused.
D8_EXTRA_TEST(Sq17MeshMinInitialGridGivesTheCellCount) {
  for (const int n : {1, 2, 3, 5}) {
    RegionRefineOptions o;
    o.chord_tolerance = 10.0;
    o.min_divisions = n;
    const Mesh m = Tess(Rect(8, 8), o);
    std::set<long long> xs, ys;
    for (int i = 0; i < m.raw().m_V.Count(); ++i) {
      xs.insert(std::llround(m.raw().m_V[i].x * 1e5));
      ys.insert(std::llround(m.raw().m_V[i].y * 1e5));
    }
    bool spaced = int(xs.size()) == n + 1;
    int k = 0;
    for (const long long x : xs) spaced = spaced && std::abs(double(x) / 1e5 - 8.0 * k++ / n) < 1e-4;
    d8test::Check(m.FaceCount() == 2 * n * n && m.raw().m_V.Count() == (n + 1) * (n + 1) && spaced && int(ys.size()) == n + 1, W("min_divisions %.0f on a square: %.0f faces, %.0f vertices, columns evenly spaced", n, double(m.FaceCount()), double(m.raw().m_V.Count())));
  }
  {
    RegionRefineOptions o;
    o.chord_tolerance = 10.0;
    o.max_aspect_ratio = 2.5;
    o.min_divisions = 3;
    const Mesh m = Tess(Rect(8, 4), o);
    d8test::Check(m.FaceCount() == 18 && m.raw().m_V.Count() == 16, W("8 x 4 with aspect limit 2.5 and min_divisions 3: %.0f faces (3 x 3 cells), %.0f vertices", double(m.FaceCount()), double(m.raw().m_V.Count())));
  }
  {
    RegionRefineOptions zero, neg;
    zero.min_divisions = 0;
    neg.min_divisions = -2;
    d8test::Check(Throws([&] { Tess(Rect(2, 2), zero); }) && Throws([&] { Tess(Rect(2, 2), neg); }), "a setting of 0 or -2 is refused");
  }
}
