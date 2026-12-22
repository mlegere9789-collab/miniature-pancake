// Shared helpers of the SQ26 mesh tests (sq26_mesh_*.cpp). Written independently of the code under test: a deterministic random sequence, an icosphere and a
// UV sphere built from closed forms, and a reference Loop subdivision written from the published masks with its own edge table.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <utility>
#include <vector>

#include <set>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_sq24.h"
#include "sq24_mesh_support.h"

namespace sq26 {

using dino8::kernel::FaceMesh;
using dino8::kernel::Point3d;

constexpr double kPi = 3.14159265358979323846;

// 64-bit linear congruential sequence (Knuth MMIX constants); next() is uniform in [0, 1).
struct Lcg {
  std::uint64_t s;
  explicit Lcg(std::uint64_t seed) : s(seed) {}
  double next() {
    s = s * 6364136223846793005ULL + 1442695040888963407ULL;
    return static_cast<double>(s >> 11) / 9007199254740992.0;
  }
  double signed_unit() { return 2.0 * next() - 1.0; }
};

// Unit icosphere: the icosahedron with corners (0, +-1, +-phi) and cyclic permutations, each triangle split in four `level` times with the new corners
// pushed out to the unit sphere. 10 4^level + 2 vertices, 20 4^level triangles, outward.
inline FaceMesh Icosphere(int level) {
  const double phi = (1.0 + std::sqrt(5.0)) / 2.0;
  FaceMesh m;
  const double raw[12][3] = {{-1, phi, 0}, {1, phi, 0}, {-1, -phi, 0}, {1, -phi, 0}, {0, -1, phi}, {0, 1, phi}, {0, -1, -phi}, {0, 1, -phi}, {phi, 0, -1}, {phi, 0, 1}, {-phi, 0, -1}, {-phi, 0, 1}};
  for (const auto& r : raw) {
    const double n = std::sqrt(r[0] * r[0] + r[1] * r[1] + r[2] * r[2]);
    m.vertices.push_back(Point3d(r[0] / n, r[1] / n, r[2] / n));
  }
  m.faces = {{0, 11, 5}, {0, 5, 1}, {0, 1, 7}, {0, 7, 10}, {0, 10, 11}, {1, 5, 9}, {5, 11, 4}, {11, 10, 2}, {10, 7, 6}, {7, 1, 8},
             {3, 9, 4}, {3, 4, 2}, {3, 2, 6}, {3, 6, 8}, {3, 8, 9}, {4, 9, 5}, {2, 4, 11}, {6, 2, 10}, {8, 6, 7}, {9, 8, 1}};
  for (int l = 0; l < level; ++l) {
    std::unordered_map<std::uint64_t, int> mid;
    std::vector<std::vector<int>> nf;
    const auto midpoint = [&](int a, int b) {
      const std::uint64_t key = (static_cast<std::uint64_t>(std::min(a, b)) << 32) | static_cast<std::uint64_t>(std::max(a, b));
      const auto it = mid.find(key);
      if (it != mid.end()) return it->second;
      const Point3d& p = m.vertices[a];
      const Point3d& q = m.vertices[b];
      const double x = (p.x + q.x) / 2, y = (p.y + q.y) / 2, z = (p.z + q.z) / 2;
      const double n = std::sqrt(x * x + y * y + z * z);
      m.vertices.push_back(Point3d(x / n, y / n, z / n));
      return mid[key] = static_cast<int>(m.vertices.size()) - 1;
    };
    for (const auto& f : m.faces) {
      const int a = f[0], b = f[1], c = f[2];
      const int ab = midpoint(a, b), bc = midpoint(b, c), ca = midpoint(c, a);
      nf.push_back({a, ab, ca});
      nf.push_back({b, bc, ab});
      nf.push_back({c, ca, bc});
      nf.push_back({ab, bc, ca});
    }
    m.faces = nf;
  }
  return m;
}

// Triangulated unit UV sphere: `slices` meridians, `stacks` latitude bands. The two poles are single vertices (valence `slices`), every other vertex has six
// neighbours. Vertices 2 + slices (stacks - 1), triangles 2 slices (stacks - 1), outward. With slices 100 and stacks 51 that is 5002 vertices and 10 000 triangles.
inline FaceMesh UvSphere(int slices, int stacks) {
  FaceMesh m;
  m.vertices.push_back(Point3d(0, 0, 1));
  for (int j = 1; j < stacks; ++j) {
    const double th = kPi * j / stacks;
    for (int i = 0; i < slices; ++i) {
      const double ph = 2 * kPi * i / slices;
      m.vertices.push_back(Point3d(std::sin(th) * std::cos(ph), std::sin(th) * std::sin(ph), std::cos(th)));
    }
  }
  m.vertices.push_back(Point3d(0, 0, -1));
  const auto v = [&](int j, int i) { return 1 + (j - 1) * slices + ((i % slices) + slices) % slices; };
  const int last = static_cast<int>(m.vertices.size()) - 1;
  for (int i = 0; i < slices; ++i) m.faces.push_back({0, v(1, i), v(1, i + 1)});
  for (int j = 1; j < stacks - 1; ++j) {
    for (int i = 0; i < slices; ++i) {
      m.faces.push_back({v(j, i), v(j + 1, i), v(j + 1, i + 1)});
      m.faces.push_back({v(j, i), v(j + 1, i + 1), v(j, i + 1)});
    }
  }
  for (int i = 0; i < slices; ++i) m.faces.push_back({last, v(stacks - 1, i + 1), v(stacks - 1, i)});
  return m;
}

// Triangulated rectangle of nx x ny cells, each cut along the diagonal (0,0)-(1,1): 2 nx ny triangles, vertex id j (nx + 1) + i at (i, j, plane(i, j)) with the
// plane z = a x + b y + c. Counter-clockwise seen from +z.
inline FaceMesh TriGrid(int nx, int ny, double a, double b, double c) {
  FaceMesh m;
  for (int j = 0; j <= ny; ++j)
    for (int i = 0; i <= nx; ++i) m.vertices.push_back(Point3d(i, j, a * i + b * j + c));
  const auto id = [nx](int i, int j) { return j * (nx + 1) + i; };
  for (int j = 0; j < ny; ++j) {
    for (int i = 0; i < nx; ++i) {
      m.faces.push_back({id(i, j), id(i + 1, j), id(i + 1, j + 1)});
      m.faces.push_back({id(i, j), id(i + 1, j + 1), id(i, j + 1)});
    }
  }
  return m;
}

// ---- reference Loop subdivision (one level), written from the published masks ----

struct RefEdge {
  int id = -1;
  int count = 0;
  int opp[2] = {-1, -1};
};

inline std::uint64_t EdgeKey(int a, int b) { return (static_cast<std::uint64_t>(std::min(a, b)) << 32) | static_cast<std::uint64_t>(std::max(a, b)); }

// One Loop step of a triangle mesh: old vertices keep their ids, then one new vertex per edge in order of first use (faces in order, corner i to corner i + 1).
// Interior edge point 3/8 (a + b) + 1/8 (c + d); naked edge point = midpoint; interior vertex with n neighbours (1 - n beta) P + beta (sum), beta = (5/8 - (3/8 + 1/4 cos(2 pi / n))^2) / n;
// a vertex on exactly two naked edges 3/4 P + 1/8 (p1 + p2) (or P when `fix_naked`); any other vertex on a naked edge stays. Triangles (a, ab, ca), (b, bc, ab), (c, ca, bc), (ab, bc, ca).
inline FaceMesh RefLoopStep(const FaceMesh& in, bool fix_naked = false) {
  std::unordered_map<std::uint64_t, RefEdge> edges;
  edges.reserve(in.faces.size() * 2);
  std::vector<std::uint64_t> order;
  int next_id = static_cast<int>(in.vertices.size());
  for (const auto& f : in.faces) {
    for (int k = 0; k < 3; ++k) {
      const int a = f[k], b = f[(k + 1) % 3], c = f[(k + 2) % 3];
      RefEdge& e = edges[EdgeKey(a, b)];
      if (e.id < 0) {
        e.id = next_id++;
        order.push_back(EdgeKey(a, b));
      }
      if (e.count < 2) e.opp[e.count] = c;
      ++e.count;
    }
  }
  const size_t nv = in.vertices.size();
  std::vector<double> sx(nv, 0.0), sy(nv, 0.0), sz(nv, 0.0);
  std::vector<int> valence(nv, 0), naked(nv, 0);
  std::vector<std::array<int, 2>> naked_nb(nv, {-1, -1});
  for (const std::uint64_t key : order) {
    const int a = static_cast<int>(key >> 32), b = static_cast<int>(key & 0xffffffffu);
    const RefEdge& e = edges[key];
    const int ends[2] = {a, b};
    for (int s = 0; s < 2; ++s) {
      const int v = ends[s], o = ends[1 - s];
      const Point3d& p = in.vertices[o];
      sx[v] += p.x;
      sy[v] += p.y;
      sz[v] += p.z;
      ++valence[v];
      if (e.count == 1) {
        if (naked[v] < 2) naked_nb[v][naked[v]] = o;
        ++naked[v];
      }
    }
  }
  FaceMesh out;
  out.vertices.resize(nv + order.size());
  for (size_t v = 0; v < nv; ++v) {
    const Point3d& p = in.vertices[v];
    if (naked[v] == 0 && valence[v] > 0) {
      const double n = valence[v];
      const double cs = 0.375 + 0.25 * std::cos(2 * kPi / n);
      const double beta = (0.625 - cs * cs) / n;
      out.vertices[v] = Point3d((1 - n * beta) * p.x + beta * sx[v], (1 - n * beta) * p.y + beta * sy[v], (1 - n * beta) * p.z + beta * sz[v]);
    } else if (naked[v] == 2 && !fix_naked) {
      const Point3d& q1 = in.vertices[naked_nb[v][0]];
      const Point3d& q2 = in.vertices[naked_nb[v][1]];
      out.vertices[v] = Point3d(0.75 * p.x + 0.125 * (q1.x + q2.x), 0.75 * p.y + 0.125 * (q1.y + q2.y), 0.75 * p.z + 0.125 * (q1.z + q2.z));
    } else {
      out.vertices[v] = p;
    }
  }
  for (const std::uint64_t key : order) {
    const int a = static_cast<int>(key >> 32), b = static_cast<int>(key & 0xffffffffu);
    const RefEdge& e = edges[key];
    const Point3d& pa = in.vertices[a];
    const Point3d& pb = in.vertices[b];
    if (e.count == 2) {
      const Point3d& pc = in.vertices[e.opp[0]];
      const Point3d& pd = in.vertices[e.opp[1]];
      out.vertices[e.id] = Point3d(0.375 * (pa.x + pb.x) + 0.125 * (pc.x + pd.x), 0.375 * (pa.y + pb.y) + 0.125 * (pc.y + pd.y), 0.375 * (pa.z + pb.z) + 0.125 * (pc.z + pd.z));
    } else {
      out.vertices[e.id] = Point3d((pa.x + pb.x) / 2, (pa.y + pb.y) / 2, (pa.z + pb.z) / 2);
    }
  }
  out.faces.reserve(in.faces.size() * 4);
  for (const auto& f : in.faces) {
    const int a = f[0], b = f[1], c = f[2];
    const int ab = edges[EdgeKey(a, b)].id, bc = edges[EdgeKey(b, c)].id, ca = edges[EdgeKey(c, a)].id;
    out.faces.push_back({a, ab, ca});
    out.faces.push_back({b, bc, ab});
    out.faces.push_back({c, ca, bc});
    out.faces.push_back({ab, bc, ca});
  }
  return out;
}

// The faces of a triangle mesh as a sorted list of corner triples, each rotated so that its smallest id comes first (orientation is kept).
inline std::vector<std::array<int, 3>> CanonicalTriangles(const FaceMesh& m) {
  std::vector<std::array<int, 3>> t;
  t.reserve(m.faces.size());
  for (const auto& f : m.faces) {
    int s = 0;
    for (int k = 1; k < 3; ++k)
      if (f[k] < f[s]) s = k;
    t.push_back({f[s], f[(s + 1) % 3], f[(s + 2) % 3]});
  }
  std::sort(t.begin(), t.end());
  return t;
}

// Number of distinct undirected edges of a triangle mesh (sort of 64-bit keys, so it also works for millions of faces).
inline long long FastEdgeCount(const FaceMesh& m) {
  std::vector<std::uint64_t> keys;
  keys.reserve(m.faces.size() * 3);
  for (const auto& f : m.faces) {
    for (size_t k = 0; k < f.size(); ++k) keys.push_back(EdgeKey(f[k], f[(k + 1) % f.size()]));
  }
  std::sort(keys.begin(), keys.end());
  return static_cast<long long>(std::unique(keys.begin(), keys.end()) - keys.begin());
}

// Number of faces that use each vertex (the valence of a vertex of a closed triangle mesh).
inline std::vector<int> FaceIncidence(const FaceMesh& m) {
  std::vector<int> n(m.vertices.size(), 0);
  for (const auto& f : m.faces)
    for (const int v : f) ++n[v];
  return n;
}

// Order-independent fingerprint of the oriented triangles of a mesh: the sum of a 64-bit mix of each triangle's corner triple rotated so that the smallest id is first.
inline std::uint64_t TriangleSetHash(const FaceMesh& m) {
  const auto mix = [](std::uint64_t x) {
    x += 0x9e3779b97f4a7c15ULL;
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    return x ^ (x >> 31);
  };
  std::uint64_t h = 0;
  for (const auto& f : m.faces) {
    int s = 0;
    for (int k = 1; k < 3; ++k)
      if (f[k] < f[s]) s = k;
    const std::uint64_t a = static_cast<std::uint64_t>(f[s]), b = static_cast<std::uint64_t>(f[(s + 1) % 3]), c = static_cast<std::uint64_t>(f[(s + 2) % 3]);
    h += mix(mix(a) ^ (mix(b) * 3) ^ (mix(c) * 5));
  }
  return h;
}

// ---- measures of a Mesh (triangles and quads) written from triple products and cross products, independent of Mesh::Volume / Mesh::Area ----

inline double TripleVolume(const dino8::kernel::Mesh& m) {
  double v = 0;
  const ON_Mesh& r = m.raw();
  for (int f = 0; f < r.m_F.Count(); ++f) {
    const ON_MeshFace& q = r.m_F[f];
    const int n = q.IsQuad() ? 4 : 3;
    const ON_3fPoint& a = r.m_V[q.vi[0]];
    for (int i = 1; i + 1 < n; ++i) {
      const ON_3fPoint& b = r.m_V[q.vi[i]];
      const ON_3fPoint& c = r.m_V[q.vi[i + 1]];
      v += (double(a.x) * (double(b.y) * c.z - double(b.z) * c.y) - double(a.y) * (double(b.x) * c.z - double(b.z) * c.x) + double(a.z) * (double(b.x) * c.y - double(b.y) * c.x)) / 6.0;
    }
  }
  return v;
}

inline double TripleArea(const dino8::kernel::Mesh& m) {
  double s = 0;
  const ON_Mesh& r = m.raw();
  for (int f = 0; f < r.m_F.Count(); ++f) {
    const ON_MeshFace& q = r.m_F[f];
    const int n = q.IsQuad() ? 4 : 3;
    const ON_3fPoint& a = r.m_V[q.vi[0]];
    for (int i = 1; i + 1 < n; ++i) {
      const ON_3fPoint& b = r.m_V[q.vi[i]];
      const ON_3fPoint& c = r.m_V[q.vi[i + 1]];
      const double ux = double(b.x) - a.x, uy = double(b.y) - a.y, uz = double(b.z) - a.z, vx = double(c.x) - a.x, vy = double(c.y) - a.y, vz = double(c.z) - a.z;
      const double cx = uy * vz - uz * vy, cy = uz * vx - ux * vz, cz = ux * vy - uy * vx;
      s += 0.5 * std::sqrt(cx * cx + cy * cy + cz * cz);
    }
  }
  return s;
}

// Distinct undirected edges of a Mesh from its face corners.
inline int MeshEdgeCount(const dino8::kernel::Mesh& m) {
  std::set<std::pair<int, int>> e;
  const ON_Mesh& r = m.raw();
  for (int f = 0; f < r.m_F.Count(); ++f) {
    const ON_MeshFace& q = r.m_F[f];
    const int n = q.IsQuad() ? 4 : 3;
    for (int i = 0; i < n; ++i) {
      const int a = q.vi[i], b = q.vi[(i + 1) % n];
      e.insert({std::min(a, b), std::max(a, b)});
    }
  }
  return static_cast<int>(e.size());
}

inline int MeshQuadCount(const dino8::kernel::Mesh& m) {
  int c = 0;
  for (int f = 0; f < m.raw().m_F.Count(); ++f)
    if (m.raw().m_F[f].IsQuad()) ++c;
  return c;
}

// Exact volume and area of the polyhedron that turns the polyline (x_i, y_i) (x = distance from the axis, y = position along it) about the axis in `steps` equal steps with
// chords between the steps. A wedge of angle alpha = 2 pi / steps of a frustum between two profile points has the volume sin(alpha)/2 x |dy| (x1^2 + x1 x2 + x2^2) / 3 and the
// planar trapezoid of the wall the area (x1 + x2) sin(alpha / 2) sqrt(dx^2 cos^2(alpha / 2) + dy^2); both are summed over the profile and over the steps.
inline void PolyhedronOfRevolution(const std::vector<std::pair<double, double>>& pr, int steps, bool closed_loop, double* volume, double* area) {
  const double alpha = 2 * kPi / steps;
  double vol = 0, ar = 0;
  const size_t n = pr.size();
  const size_t edges = closed_loop ? n : n - 1;
  for (size_t i = 0; i < edges; ++i) {
    const auto& p = pr[i];
    const auto& q = pr[(i + 1) % n];
    const double dy = q.second - p.second, dx = q.first - p.first;
    vol += steps * 0.5 * std::sin(alpha) * dy * (p.first * p.first + p.first * q.first + q.first * q.first) / 3.0;
    ar += steps * (p.first + q.first) * std::sin(alpha / 2) * std::sqrt(dx * dx * std::cos(alpha / 2) * std::cos(alpha / 2) + dy * dy);
  }
  *volume = std::fabs(vol);
  *area = ar;
}

}  // namespace sq26
