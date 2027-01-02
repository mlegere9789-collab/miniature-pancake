// Shared helpers of the SQ24 mesh tests (sq24_mesh_*.cpp). Everything here is written independently of the code under test: areas are summed with the
// shoelace formula, edges and vertex valences are counted from the face lists, grids are built from closed forms.
#pragma once

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/mesh_sq24.h"

namespace sq24 {

using dino8::kernel::FaceMesh;
using dino8::kernel::Point3d;

inline bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

inline bool NearPt(const Point3d& p, double x, double y, double z, double tol) {
  return Near(p.x, x, tol) && Near(p.y, y, tol) && Near(p.z, z, tol);
}

inline std::string Msg(const std::string& what, double v) { return what + " (" + std::to_string(v) + ")"; }

// Signed area of a planar polygon lying in z = const (counter-clockwise seen from +z is positive), by the shoelace formula.
inline double Shoelace(const FaceMesh& m, const std::vector<int>& f) {
  double s = 0;
  for (size_t i = 0; i < f.size(); ++i) {
    const Point3d& a = m.vertices[f[i]];
    const Point3d& b = m.vertices[f[(i + 1) % f.size()]];
    s += a.x * b.y - b.x * a.y;
  }
  return s / 2;
}

inline double ShoelaceTotal(const FaceMesh& m) {
  double s = 0;
  for (const auto& f : m.faces) s += Shoelace(m, f);
  return s;
}

// Signed volume of a closed polygon mesh: sum of the tetrahedra (origin, p0, pi, pi+1) over a fan of every face, det / 6.
inline double SignedVolume(const FaceMesh& m) {
  double v = 0;
  for (const auto& f : m.faces) {
    const Point3d& a = m.vertices[f[0]];
    for (size_t i = 1; i + 1 < f.size(); ++i) {
      const Point3d& b = m.vertices[f[i]];
      const Point3d& c = m.vertices[f[i + 1]];
      v += (a.x * (b.y * c.z - b.z * c.y) - a.y * (b.x * c.z - b.z * c.x) + a.z * (b.x * c.y - b.y * c.x)) / 6;
    }
  }
  return v;
}

// Total area of planar faces in space: each face as a fan from its first corner, half the length of the cross product of two edge vectors (independent of FaceArea).
inline double SpaceArea(const FaceMesh& m) {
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

// Number of distinct undirected edges.
inline int EdgeCount(const FaceMesh& m) {
  std::set<std::pair<int, int>> e;
  for (const auto& f : m.faces) {
    for (size_t i = 0; i < f.size(); ++i) {
      const int a = f[i], b = f[(i + 1) % f.size()];
      e.insert({std::min(a, b), std::max(a, b)});
    }
  }
  return static_cast<int>(e.size());
}

// Number of distinct vertices used by at least one face.
inline int UsedVertexCount(const FaceMesh& m) {
  std::set<int> u;
  for (const auto& f : m.faces) u.insert(f.begin(), f.end());
  return static_cast<int>(u.size());
}

// Distinct edge neighbours of every vertex.
inline std::vector<std::set<int>> Neighbours(const FaceMesh& m) {
  std::vector<std::set<int>> n(m.vertices.size());
  for (const auto& f : m.faces) {
    for (size_t i = 0; i < f.size(); ++i) {
      const int a = f[i], b = f[(i + 1) % f.size()];
      n[a].insert(b);
      n[b].insert(a);
    }
  }
  return n;
}

// Index of a vertex within `tol` of the point, or -1.
inline int FindVertex(const FaceMesh& m, double x, double y, double z, double tol) {
  for (size_t i = 0; i < m.vertices.size(); ++i) {
    if (NearPt(m.vertices[i], x, y, z, tol)) return static_cast<int>(i);
  }
  return -1;
}

// n x n unit quads in the plane z = 0, counter-clockwise from +z; vertex id = j * (n + 1) + i at (i, j), face id = j * n + i.
inline FaceMesh Grid(int nx, int ny, double pitch = 1.0) {
  FaceMesh m;
  for (int j = 0; j <= ny; ++j)
    for (int i = 0; i <= nx; ++i) m.vertices.push_back(Point3d(i * pitch, j * pitch, 0));
  const auto id = [nx](int i, int j) { return j * (nx + 1) + i; };
  for (int j = 0; j < ny; ++j)
    for (int i = 0; i < nx; ++i) m.faces.push_back({id(i, j), id(i + 1, j), id(i + 1, j + 1), id(i, j + 1)});
  return m;
}

// Axis-aligned cube [-1, 1]^3 of six outward counter-clockwise quads.
inline FaceMesh Cube() {
  FaceMesh m;
  for (int z = 0; z < 2; ++z)
    for (int y = 0; y < 2; ++y)
      for (int x = 0; x < 2; ++x) m.vertices.push_back(Point3d(x ? 1 : -1, y ? 1 : -1, z ? 1 : -1));
  // vertex id = x + 2 y + 4 z
  m.faces = {{0, 2, 3, 1}, {4, 5, 7, 6}, {0, 1, 5, 4}, {2, 6, 7, 3}, {0, 4, 6, 2}, {1, 3, 7, 5}};
  return m;
}

// Octahedron with vertices (+-1, 0, 0), (0, +-1, 0), (0, 0, +-1) and eight outward triangles.
inline FaceMesh Octahedron() {
  FaceMesh m;
  m.vertices = {Point3d(1, 0, 0), Point3d(-1, 0, 0), Point3d(0, 1, 0), Point3d(0, -1, 0), Point3d(0, 0, 1), Point3d(0, 0, -1)};
  m.faces = {{0, 2, 4}, {2, 1, 4}, {1, 3, 4}, {3, 0, 4}, {2, 0, 5}, {1, 2, 5}, {3, 1, 5}, {0, 3, 5}};
  return m;
}

}  // namespace sq24

namespace sq24 {

template <class Ex, class F>
bool Throws(F f) {
  try {
    f();
  } catch (const Ex&) {
    return true;
  } catch (...) {
    return false;
  }
  return false;
}

// True when every face of a closed mesh around the origin faces away from it: the face normal (Newell vector) dotted with a point of the face is positive.
inline bool AllFacesOutward(const FaceMesh& m) {
  for (const auto& f : m.faces) {
    double nx = 0, ny = 0, nz = 0;
    for (size_t i = 0; i < f.size(); ++i) {
      const Point3d& a = m.vertices[f[i]];
      const Point3d& b = m.vertices[f[(i + 1) % f.size()]];
      nx += (a.y - b.y) * (a.z + b.z);
      ny += (a.z - b.z) * (a.x + b.x);
      nz += (a.x - b.x) * (a.y + b.y);
    }
    const Point3d& p = m.vertices[f[0]];
    if (!(nx * p.x + ny * p.y + nz * p.z > 0)) return false;
  }
  return true;
}

}  // namespace sq24

#include "dino8/kernel/mesh.h"

namespace sq24 {

using dino8::kernel::Mesh;

inline int AddV(Mesh& m, double x, double y, double z) {
  m.raw().m_V.Append(ON_3fPoint(static_cast<float>(x), static_cast<float>(y), static_cast<float>(z)));
  return m.raw().m_V.Count() - 1;
}

inline int AddTri(Mesh& m, int a, int b, int c) {
  ON_MeshFace f;
  f.vi[0] = a;
  f.vi[1] = b;
  f.vi[2] = c;
  f.vi[3] = c;
  m.raw().m_F.Append(f);
  return m.raw().m_F.Count() - 1;
}

inline int AddQuad(Mesh& m, int a, int b, int c, int d) {
  ON_MeshFace f;
  f.vi[0] = a;
  f.vi[1] = b;
  f.vi[2] = c;
  f.vi[3] = d;
  m.raw().m_F.Append(f);
  return m.raw().m_F.Count() - 1;
}

inline std::vector<int> FaceIds(const Mesh& m, int face) {
  const ON_MeshFace& f = m.raw().m_F[face];
  if (f.IsQuad()) return {f.vi[0], f.vi[1], f.vi[2], f.vi[3]};
  return {f.vi[0], f.vi[1], f.vi[2]};
}

inline Point3d Vtx(const Mesh& m, int v) { return Point3d(m.raw().m_V[v].x, m.raw().m_V[v].y, m.raw().m_V[v].z); }

// Area of one face lying in z = 0 (shoelace over its corner ids, absolute value).
inline double MeshFaceArea(const Mesh& m, int face) {
  const std::vector<int> f = FaceIds(m, face);
  double s = 0;
  for (size_t i = 0; i < f.size(); ++i) {
    const Point3d a = Vtx(m, f[i]);
    const Point3d b = Vtx(m, f[(i + 1) % f.size()]);
    s += a.x * b.y - b.x * a.y;
  }
  return std::fabs(s) / 2;
}

// Signed volume of a closed Mesh by the divergence theorem, summed here (triangles and quads split along the first diagonal).
inline double MeshVolume(const Mesh& m) {
  double v = 0;
  for (int i = 0; i < m.FaceCount(); ++i) {
    const std::vector<int> f = FaceIds(m, i);
    const Point3d a = Vtx(m, f[0]);
    for (size_t k = 1; k + 1 < f.size(); ++k) {
      const Point3d b = Vtx(m, f[k]);
      const Point3d c = Vtx(m, f[k + 1]);
      v += (a.x * (b.y * c.z - b.z * c.y) - a.y * (b.x * c.z - b.z * c.x) + a.z * (b.x * c.y - b.y * c.x)) / 6;
    }
  }
  return v;
}

// True when `op` throws std::invalid_argument for each of four broken faces put on the vertices of `base`: two corners (0,1), a corner index equal to the vertex count, a corner
// index of -1 and a repeated corner (0,1,1).
template <class Op>
bool RefusesBrokenFaces(const FaceMesh& base, Op op) {
  const int n = static_cast<int>(base.vertices.size());
  const std::vector<std::vector<int>> broken = {{0, 1}, {0, 1, n}, {0, 1, -1}, {0, 1, 1}};
  for (const std::vector<int>& f : broken) {
    FaceMesh m = base;
    m.faces = {f};
    if (!Throws<std::invalid_argument>([&] { op(m); })) return false;
  }
  return true;
}

// Axis-aligned box [x0,x1] x [y0,y1] x [z0,z1] of six outward quads on 8 shared vertices (id = x + 2 y + 4 z with x, y, z in {low, high}).
inline Mesh QuadBox(double x0, double y0, double z0, double x1, double y1, double z1) {
  Mesh m;
  for (int z = 0; z < 2; ++z)
    for (int y = 0; y < 2; ++y)
      for (int x = 0; x < 2; ++x) AddV(m, x ? x1 : x0, y ? y1 : y0, z ? z1 : z0);
  AddQuad(m, 0, 2, 3, 1);
  AddQuad(m, 0, 1, 5, 4);
  AddQuad(m, 2, 6, 7, 3);
  AddQuad(m, 0, 4, 6, 2);
  AddQuad(m, 1, 3, 7, 5);
  AddQuad(m, 4, 5, 7, 6);
  return m;
}

// True when every edge shared by exactly two faces is walked once in each direction (consistent winding).
inline bool ConsistentWinding(const Mesh& m) {
  std::map<std::pair<int, int>, std::vector<std::pair<int, int>>> uses;
  for (int i = 0; i < m.FaceCount(); ++i) {
    const std::vector<int> f = FaceIds(m, i);
    for (size_t k = 0; k < f.size(); ++k) {
      const int a = f[k], b = f[(k + 1) % f.size()];
      uses[{std::min(a, b), std::max(a, b)}].push_back({a, b});
    }
  }
  for (const auto& [e, u] : uses) {
    if (u.size() == 2 && u[0] == u[1]) return false;
  }
  return true;
}

}  // namespace sq24
