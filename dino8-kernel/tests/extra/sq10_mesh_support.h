// Shared helpers of the SQ10 mesh tests (sq10_mesh_*.cpp). Everything here is written independently of the code under test: volumes are
// summed from triple products, orientation is checked from directed edge counts, counts come from the face lists themselves.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <utility>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/types.h"

namespace sq10 {

using dino8::kernel::Mesh;
using dino8::kernel::Point3d;
using dino8::kernel::Vector3d;

constexpr double kPi = 3.14159265358979323846;

inline bool Near(double a, double b, double tol) { return std::abs(a - b) <= tol; }

inline const char* W(const char* fmt, double a = 0, double b = 0, double c = 0, double d = 0) {
  static char buf[8][300];
  static int slot = 0;
  slot = (slot + 1) % 8;
  std::snprintf(buf[slot], sizeof buf[slot], fmt, a, b, c, d);
  return buf[slot];
}

inline int CornerCount(const ON_MeshFace& f) { return f.IsQuad() ? 4 : 3; }

inline Point3d Vtx(const Mesh& m, int i) {
  const ON_3fPoint& p = m.raw().m_V[i];
  return Point3d(p.x, p.y, p.z);
}

inline int AddQuad(Mesh& m, int a, int b, int c, int d) {
  ON_MeshFace f;
  f.vi[0] = a; f.vi[1] = b; f.vi[2] = c; f.vi[3] = d;
  m.raw().m_F.Append(f);
  return m.raw().m_F.Count() - 1;
}

inline int AddTri(Mesh& m, int a, int b, int c) {
  ON_MeshFace f;
  f.vi[0] = a; f.vi[1] = b; f.vi[2] = c; f.vi[3] = c;
  m.raw().m_F.Append(f);
  return m.raw().m_F.Count() - 1;
}

// Axis-aligned box of six outward quads (vertex id = x + 2 y + 4 z with x, y, z in {low, high}).
inline Mesh QuadBox(double x0, double y0, double z0, double x1, double y1, double z1) {
  Mesh m;
  for (int z = 0; z < 2; ++z)
    for (int y = 0; y < 2; ++y)
      for (int x = 0; x < 2; ++x) m.raw().m_V.Append(ON_3fPoint(float(x ? x1 : x0), float(y ? y1 : y0), float(z ? z1 : z0)));
  AddQuad(m, 0, 2, 3, 1); AddQuad(m, 0, 1, 5, 4); AddQuad(m, 2, 6, 7, 3); AddQuad(m, 0, 4, 6, 2); AddQuad(m, 1, 3, 7, 5); AddQuad(m, 4, 5, 7, 6);
  return m;
}

// n x n quads of side `pitch` in the plane z = 0, facing +z; vertex id = j * (n + 1) + i.
inline Mesh FlatSheet(int n, double pitch) {
  Mesh m;
  for (int j = 0; j <= n; ++j)
    for (int i = 0; i <= n; ++i) m.raw().m_V.Append(ON_3fPoint(float(i * pitch), float(j * pitch), 0.0f));
  const auto id = [n](int i, int j) { return j * (n + 1) + i; };
  for (int j = 0; j < n; ++j)
    for (int i = 0; i < n; ++i) AddQuad(m, id(i, j), id(i + 1, j), id(i + 1, j + 1), id(i, j + 1));
  return m;
}

// Appends `src` to `dst` moved by (dx, dy, dz); returns the index of the first appended vertex.
inline int Append(Mesh& dst, const Mesh& src, double dx, double dy, double dz) {
  const int base = dst.raw().m_V.Count();
  for (int i = 0; i < src.raw().m_V.Count(); ++i) {
    const ON_3fPoint& p = src.raw().m_V[i];
    dst.raw().m_V.Append(ON_3fPoint(float(p.x + dx), float(p.y + dy), float(p.z + dz)));
  }
  for (int i = 0; i < src.raw().m_F.Count(); ++i) {
    ON_MeshFace f = src.raw().m_F[i];
    for (int k = 0; k < 4; ++k) f.vi[k] += base;
    dst.raw().m_F.Append(f);
  }
  return base;
}

// The corner ring of face i (3 or 4 vertex ids).
inline std::vector<int> Ring(const Mesh& m, int i) {
  const ON_MeshFace& f = m.raw().m_F[i];
  std::vector<int> r;
  for (int k = 0; k < CornerCount(f); ++k) r.push_back(f.vi[k]);
  return r;
}

// Signed volume from triple products of the fan triangles of every face (quads as 0 1 2 and 0 2 3).
inline double SignedVolume(const Mesh& m) {
  double v = 0.0;
  for (int i = 0; i < m.raw().m_F.Count(); ++i) {
    const std::vector<int> r = Ring(m, i);
    const Vector3d a = Vtx(m, r[0]) - Point3d::Origin;
    for (size_t k = 1; k + 1 < r.size(); ++k) {
      const Vector3d b = Vtx(m, r[k]) - Point3d::Origin, c = Vtx(m, r[k + 1]) - Point3d::Origin;
      v += (a * ON_CrossProduct(b, c)) / 6.0;
    }
  }
  return v;
}

// Total area of the fan triangles of every face.
inline double TotalArea(const Mesh& m) {
  double s = 0.0;
  for (int i = 0; i < m.raw().m_F.Count(); ++i) {
    const std::vector<int> r = Ring(m, i);
    const Vector3d a = Vtx(m, r[0]) - Point3d::Origin;
    for (size_t k = 1; k + 1 < r.size(); ++k) s += 0.5 * ON_CrossProduct(Vtx(m, r[k]) - Point3d::Origin - a, Vtx(m, r[k + 1]) - Point3d::Origin - a).Length();
  }
  return s;
}

// Directed-edge bookkeeping: every undirected edge of the mesh with the number of faces that walk it forwards and backwards.
struct EdgeUse {
  int forward = 0, backward = 0;  // relative to (smaller id -> larger id)
};
inline std::map<std::pair<int, int>, EdgeUse> EdgeUses(const Mesh& m) {
  std::map<std::pair<int, int>, EdgeUse> e;
  for (int i = 0; i < m.raw().m_F.Count(); ++i) {
    const std::vector<int> r = Ring(m, i);
    for (size_t k = 0; k < r.size(); ++k) {
      const int a = r[k], b = r[(k + 1) % r.size()];
      EdgeUse& u = e[{std::min(a, b), std::max(a, b)}];
      (a < b ? u.forward : u.backward)++;
    }
  }
  return e;
}

// True when every edge that two faces share is walked once in each direction (a consistent winding), whatever the boundary does.
inline bool Consistent(const Mesh& m) {
  for (const auto& [edge, u] : EdgeUses(m)) {
    (void)edge;
    if (u.forward + u.backward == 2 && !(u.forward == 1 && u.backward == 1)) return false;
  }
  return true;
}

// True when every edge has exactly one forward and one backward use: a closed consistently wound surface.
inline bool ClosedAndConsistent(const Mesh& m) {
  for (const auto& [edge, u] : EdgeUses(m)) {
    (void)edge;
    if (!(u.forward == 1 && u.backward == 1)) return false;
  }
  return m.raw().m_F.Count() > 0;
}

struct Counts {
  int v = 0, e = 0, f = 0;
  int Euler() const { return v - e + f; }
};
inline Counts CountsOf(const Mesh& m) {
  Counts c;
  std::set<int> used;
  c.f = m.raw().m_F.Count();
  for (int i = 0; i < c.f; ++i)
    for (int v : Ring(m, i)) used.insert(v);
  c.v = int(used.size());
  c.e = int(EdgeUses(m).size());
  return c;
}

// Number of boundary loops: the edges used by exactly one face, grouped into connected chains by their shared vertices.
inline int NakedLoopCount(const Mesh& m) {
  std::map<int, std::vector<int>> adj;
  for (const auto& [edge, u] : EdgeUses(m))
    if (u.forward + u.backward == 1) {
      adj[edge.first].push_back(edge.second);
      adj[edge.second].push_back(edge.first);
    }
  std::set<int> seen;
  int loops = 0;
  for (const auto& [v, nb] : adj) {
    (void)nb;
    if (seen.count(v) != 0) continue;
    ++loops;
    std::vector<int> stack{v};
    seen.insert(v);
    while (!stack.empty()) {
      const int x = stack.back();
      stack.pop_back();
      for (int y : adj[x])
        if (seen.insert(y).second) stack.push_back(y);
    }
  }
  return loops;
}

}  // namespace sq10
