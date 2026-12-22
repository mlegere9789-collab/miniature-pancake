// Shared helpers of the SQ27 mesh tests (sq27_mesh_*.cpp). Everything here is written independently of the code under test: solids are built from closed-form
// coordinates, volumes and areas come from triple and cross products over the face lists, and edge and vertex counts come from sets built in the helper itself.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <map>
#include <set>
#include <utility>
#include <vector>

#include "dino8/kernel/mesh_sq24.h"
#include "dino8/kernel/types.h"

namespace sq27 {

using dino8::kernel::FaceMesh;
using dino8::kernel::Point3d;

constexpr double kPi = 3.14159265358979323846;

inline bool Near(double a, double b, double tol) { return std::abs(a - b) <= tol; }

inline Point3d P(double x, double y, double z) { return Point3d(x, y, z); }

// Signed volume of a closed polygon mesh: sum over the faces of the fan triangles (v0, vi, vi+1) of det / 6. Positive when the faces are counter-clockwise seen from outside.
inline double SignedVolume(const FaceMesh& m) {
  double v = 0.0;
  for (const auto& f : m.faces) {
    const Point3d& a = m.vertices[static_cast<size_t>(f[0])];
    for (size_t i = 1; i + 1 < f.size(); ++i) {
      const Point3d& b = m.vertices[static_cast<size_t>(f[i])];
      const Point3d& c = m.vertices[static_cast<size_t>(f[i + 1])];
      v += (a.x * (b.y * c.z - b.z * c.y) - a.y * (b.x * c.z - b.z * c.x) + a.z * (b.x * c.y - b.y * c.x)) / 6.0;
    }
  }
  return v;
}

// Area of a face by the fan of cross products.
inline double FaceAreaOf(const FaceMesh& m, const std::vector<int>& f) {
  double nx = 0, ny = 0, nz = 0;
  const Point3d& a = m.vertices[static_cast<size_t>(f[0])];
  for (size_t i = 1; i + 1 < f.size(); ++i) {
    const Point3d& b = m.vertices[static_cast<size_t>(f[i])];
    const Point3d& c = m.vertices[static_cast<size_t>(f[i + 1])];
    const double ux = b.x - a.x, uy = b.y - a.y, uz = b.z - a.z, wx = c.x - a.x, wy = c.y - a.y, wz = c.z - a.z;
    nx += uy * wz - uz * wy;
    ny += uz * wx - ux * wz;
    nz += ux * wy - uy * wx;
  }
  return 0.5 * std::sqrt(nx * nx + ny * ny + nz * nz);
}

inline double TotalAreaOf(const FaceMesh& m) {
  double s = 0.0;
  for (const auto& f : m.faces) s += FaceAreaOf(m, f);
  return s;
}

inline std::set<std::pair<int, int>> EdgeSet(const FaceMesh& m) {
  std::set<std::pair<int, int>> e;
  for (const auto& f : m.faces) {
    for (size_t i = 0; i < f.size(); ++i) {
      const int a = f[i], b = f[(i + 1) % f.size()];
      e.insert(std::make_pair(std::min(a, b), std::max(a, b)));
    }
  }
  return e;
}

inline int UsedVertices(const FaceMesh& m) {
  std::set<int> s;
  for (const auto& f : m.faces) s.insert(f.begin(), f.end());
  return static_cast<int>(s.size());
}

// V - E + F over the vertices that a face uses.
inline int Euler(const FaceMesh& m) { return UsedVertices(m) - static_cast<int>(EdgeSet(m).size()) + static_cast<int>(m.faces.size()); }

// Directed edge multiset check: every directed edge a->b of a closed mesh appears exactly once and its reverse exactly once.
inline bool ClosedAndConsistent(const FaceMesh& m) {
  std::map<std::pair<int, int>, int> d;
  for (const auto& f : m.faces) {
    for (size_t i = 0; i < f.size(); ++i) d[std::make_pair(f[i], f[(i + 1) % f.size()])] += 1;
  }
  for (const auto& kv : d) {
    if (kv.second != 1) return false;
    const auto r = d.find(std::make_pair(kv.first.second, kv.first.first));
    if (r == d.end() || r->second != 1) return false;
  }
  return true;
}

inline double Dist(const Point3d& a, const Point3d& b) { return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z)); }

// The cube [-1, 1]^3: vertex id = (x high) + 2 (y high) + 4 (z high); faces bottom, top, y-, y+, x-, x+ (outward, counter-clockwise seen from outside).
inline FaceMesh Cube() {
  FaceMesh m;
  for (int z = 0; z < 2; ++z)
    for (int y = 0; y < 2; ++y)
      for (int x = 0; x < 2; ++x) m.vertices.push_back(P(x ? 1 : -1, y ? 1 : -1, z ? 1 : -1));
  m.faces = {{0, 2, 3, 1}, {4, 5, 7, 6}, {0, 1, 5, 4}, {2, 6, 7, 3}, {0, 4, 6, 2}, {1, 3, 7, 5}};
  return m;
}

// The regular octahedron with corners +-e_x (0, 1), +-e_y (2, 3), +-e_z (4, 5), faces outward.
inline FaceMesh Octahedron() {
  FaceMesh m;
  m.vertices = {P(1, 0, 0), P(-1, 0, 0), P(0, 1, 0), P(0, -1, 0), P(0, 0, 1), P(0, 0, -1)};
  m.faces = {{0, 2, 4}, {2, 1, 4}, {1, 3, 4}, {3, 0, 4}, {2, 0, 5}, {1, 2, 5}, {3, 1, 5}, {0, 3, 5}};
  return m;
}

// The tetrahedron with corners (1,1,1), (1,-1,-1), (-1,1,-1), (-1,-1,1), faces outward.
inline FaceMesh Tetrahedron() {
  FaceMesh m;
  m.vertices = {P(1, 1, 1), P(1, -1, -1), P(-1, 1, -1), P(-1, -1, 1)};
  m.faces = {{1, 3, 2}, {0, 2, 3}, {0, 3, 1}, {0, 1, 2}};
  return m;
}

// A pentagonal prism: bottom corners 0..4 at angle 72 i degrees, radius 1, z = 0; top corners 5..9 above them at z = 1. Faces: bottom pentagon (outward = -z), top pentagon, five side quads.
inline FaceMesh PentagonalPrism() {
  FaceMesh m;
  for (int z = 0; z < 2; ++z)
    for (int i = 0; i < 5; ++i) m.vertices.push_back(P(std::cos(2 * kPi * i / 5), std::sin(2 * kPi * i / 5), z));
  m.faces.push_back({4, 3, 2, 1, 0});
  m.faces.push_back({5, 6, 7, 8, 9});
  for (int i = 0; i < 5; ++i) m.faces.push_back({i, (i + 1) % 5, 5 + (i + 1) % 5, 5 + i});
  return m;
}

// n x n unit quads in the plane z = 0 facing +z; vertex id = j (n + 1) + i.
inline FaceMesh Grid(int n) {
  FaceMesh m;
  for (int j = 0; j <= n; ++j)
    for (int i = 0; i <= n; ++i) m.vertices.push_back(P(i, j, 0));
  for (int j = 0; j < n; ++j)
    for (int i = 0; i < n; ++i) {
      const int a = j * (n + 1) + i;
      m.faces.push_back({a, a + 1, a + n + 2, a + n + 1});
    }
  return m;
}

}  // namespace sq27
