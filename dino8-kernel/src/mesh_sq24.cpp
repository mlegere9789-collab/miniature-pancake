#include "dino8/kernel/mesh_sq24.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <numeric>
#include <set>
#include <stdexcept>

namespace dino8::kernel {

namespace {

constexpr double kPi = 3.14159265358979323846;

using EdgeKey = std::pair<int, int>;

EdgeKey KeyOf(int a, int b) { return EdgeKey(std::min(a, b), std::max(a, b)); }

Point3d Mean(const std::vector<Point3d>& pts) {
  Point3d sum(0, 0, 0);
  for (const Point3d& p : pts) sum += p;
  return Point3d(sum.x / pts.size(), sum.y / pts.size(), sum.z / pts.size());
}

Point3d Mid(const Point3d& a, const Point3d& b) { return Point3d((a.x + b.x) / 2, (a.y + b.y) / 2, (a.z + b.z) / 2); }

Point3d Combine(double wa, const Point3d& a, double wb, const Point3d& b) {
  return Point3d(wa * a.x + wb * b.x, wa * a.y + wb * b.y, wa * a.z + wb * b.z);
}

void Validate(const FaceMesh& mesh) {
  const int vcount = static_cast<int>(mesh.vertices.size());
  for (const std::vector<int>& f : mesh.faces) {
    if (f.size() < 3) throw std::invalid_argument("a face needs at least 3 corners");
    std::set<int> seen;
    for (const int v : f) {
      if (v < 0 || v >= vcount) throw std::invalid_argument("face corner index out of range");
      if (!seen.insert(v).second) throw std::invalid_argument("a face repeats a vertex");
    }
  }
}

// Edges in order of first use over the faces (face by face, corner by corner), with the faces that use each.
struct EdgeTable {
  std::vector<EdgeKey> edges;
  std::vector<std::vector<int>> faces;  // per edge
  std::map<EdgeKey, int> index;

  int Id(int a, int b) const { return index.at(KeyOf(a, b)); }
};

EdgeTable BuildEdges(const FaceMesh& mesh) {
  EdgeTable t;
  for (int fi = 0; fi < static_cast<int>(mesh.faces.size()); ++fi) {
    const std::vector<int>& f = mesh.faces[fi];
    for (size_t i = 0; i < f.size(); ++i) {
      const EdgeKey key = KeyOf(f[i], f[(i + 1) % f.size()]);
      auto it = t.index.find(key);
      if (it == t.index.end()) {
        it = t.index.emplace(key, static_cast<int>(t.edges.size())).first;
        t.edges.push_back(key);
        t.faces.emplace_back();
      }
      t.faces[it->second].push_back(fi);
    }
  }
  for (const auto& users : t.faces) {
    if (users.size() > 2) throw std::invalid_argument("an edge is used by more than two faces");
  }
  return t;
}

void CheckLevels(int levels) {
  if (levels < 0 || levels > 8) throw std::invalid_argument("levels must be in [0, 8]");
}

// Newell vector of a corner loop: twice the area vector.
Vector3d NewellVector(const std::vector<Point3d>& p) {
  Vector3d n(0, 0, 0);
  for (size_t i = 0; i < p.size(); ++i) {
    const Point3d& a = p[i];
    const Point3d& b = p[(i + 1) % p.size()];
    n.x += (a.y - b.y) * (a.z + b.z);
    n.y += (a.z - b.z) * (a.x + b.x);
    n.z += (a.x - b.x) * (a.y + b.y);
  }
  return n;
}

std::vector<Point3d> CornersOf(const FaceMesh& mesh, const std::vector<int>& face) {
  std::vector<Point3d> p;
  for (const int v : face) p.push_back(mesh.vertices[v]);
  return p;
}

// ---- Catmull-Clark -------------------------------------------------------------------------------------------------------------------------

FaceMesh CatmullClarkOnce(const FaceMesh& mesh, bool fix_naked_edges) {
  Validate(mesh);
  const EdgeTable table = BuildEdges(mesh);
  const int vcount = static_cast<int>(mesh.vertices.size());
  const int ecount = static_cast<int>(table.edges.size());
  const int fcount = static_cast<int>(mesh.faces.size());

  std::vector<Point3d> face_points(fcount);
  for (int f = 0; f < fcount; ++f) face_points[f] = Mean(CornersOf(mesh, mesh.faces[f]));

  FaceMesh out;
  out.vertices.resize(static_cast<size_t>(vcount + ecount + fcount));
  for (int e = 0; e < ecount; ++e) {
    const Point3d& a = mesh.vertices[table.edges[e].first];
    const Point3d& b = mesh.vertices[table.edges[e].second];
    if (table.faces[e].size() == 2) {
      const Point3d& f1 = face_points[table.faces[e][0]];
      const Point3d& f2 = face_points[table.faces[e][1]];
      out.vertices[vcount + e] = Point3d((a.x + b.x + f1.x + f2.x) / 4, (a.y + b.y + f1.y + f2.y) / 4, (a.z + b.z + f1.z + f2.z) / 4);
    } else {
      out.vertices[vcount + e] = Mid(a, b);
    }
  }
  for (int f = 0; f < fcount; ++f) out.vertices[vcount + ecount + f] = face_points[f];

  std::vector<std::vector<int>> vertex_edges(vcount);
  std::vector<std::vector<int>> vertex_faces(vcount);
  for (int e = 0; e < ecount; ++e) {
    vertex_edges[table.edges[e].first].push_back(e);
    vertex_edges[table.edges[e].second].push_back(e);
  }
  for (int f = 0; f < fcount; ++f) {
    for (const int v : mesh.faces[f]) vertex_faces[v].push_back(f);
  }
  for (int v = 0; v < vcount; ++v) {
    const Point3d& p = mesh.vertices[v];
    std::vector<int> naked;
    for (const int e : vertex_edges[v]) {
      if (table.faces[e].size() == 1) naked.push_back(e);
    }
    if (vertex_edges[v].empty()) {
      out.vertices[v] = p;
    } else if (!naked.empty()) {
      if (naked.size() == 2 && !fix_naked_edges) {
        const auto other = [&](int e) { return table.edges[e].first == v ? table.edges[e].second : table.edges[e].first; };
        const Point3d& p1 = mesh.vertices[other(naked[0])];
        const Point3d& p2 = mesh.vertices[other(naked[1])];
        out.vertices[v] = Point3d((6 * p.x + p1.x + p2.x) / 8, (6 * p.y + p1.y + p2.y) / 8, (6 * p.z + p1.z + p2.z) / 8);
      } else {
        out.vertices[v] = p;
      }
    } else {
      const double n = static_cast<double>(vertex_edges[v].size());
      std::vector<Point3d> qs;
      for (const int f : vertex_faces[v]) qs.push_back(face_points[f]);
      std::vector<Point3d> rs;
      for (const int e : vertex_edges[v]) rs.push_back(Mid(mesh.vertices[table.edges[e].first], mesh.vertices[table.edges[e].second]));
      const Point3d q = Mean(qs);
      const Point3d r = Mean(rs);
      out.vertices[v] = Point3d((q.x + 2 * r.x + (n - 3) * p.x) / n, (q.y + 2 * r.y + (n - 3) * p.y) / n, (q.z + 2 * r.z + (n - 3) * p.z) / n);
    }
  }

  for (int f = 0; f < fcount; ++f) {
    const std::vector<int>& c = mesh.faces[f];
    const size_t k = c.size();
    for (size_t i = 0; i < k; ++i) {
      const int next = c[(i + 1) % k];
      const int prev = c[(i + k - 1) % k];
      out.faces.push_back({c[i], vcount + table.Id(c[i], next), vcount + ecount + f, vcount + table.Id(prev, c[i])});
    }
  }
  return out;
}

// ---- Loop ------------------------------------------------------------------------------------------------------------------------------------

FaceMesh LoopOnce(const FaceMesh& mesh, bool fix_naked_edges) {
  Validate(mesh);
  for (const std::vector<int>& f : mesh.faces) {
    if (f.size() != 3) throw std::invalid_argument("Loop subdivision needs triangles");
  }
  const EdgeTable table = BuildEdges(mesh);
  const int vcount = static_cast<int>(mesh.vertices.size());
  const int ecount = static_cast<int>(table.edges.size());
  const int fcount = static_cast<int>(mesh.faces.size());

  const auto opposite = [&](int face, int e) {
    for (const int v : mesh.faces[face]) {
      if (v != table.edges[e].first && v != table.edges[e].second) return v;
    }
    return -1;
  };

  FaceMesh out;
  out.vertices.resize(static_cast<size_t>(vcount + ecount));
  for (int e = 0; e < ecount; ++e) {
    const Point3d& a = mesh.vertices[table.edges[e].first];
    const Point3d& b = mesh.vertices[table.edges[e].second];
    if (table.faces[e].size() == 2) {
      const Point3d& c = mesh.vertices[opposite(table.faces[e][0], e)];
      const Point3d& d = mesh.vertices[opposite(table.faces[e][1], e)];
      out.vertices[vcount + e] = Point3d(3.0 / 8 * (a.x + b.x) + (c.x + d.x) / 8, 3.0 / 8 * (a.y + b.y) + (c.y + d.y) / 8,
                                         3.0 / 8 * (a.z + b.z) + (c.z + d.z) / 8);
    } else {
      out.vertices[vcount + e] = Mid(a, b);
    }
  }

  std::vector<std::vector<int>> vertex_edges(vcount);
  for (int e = 0; e < ecount; ++e) {
    vertex_edges[table.edges[e].first].push_back(e);
    vertex_edges[table.edges[e].second].push_back(e);
  }
  for (int v = 0; v < vcount; ++v) {
    const Point3d& p = mesh.vertices[v];
    const auto other = [&](int e) { return table.edges[e].first == v ? table.edges[e].second : table.edges[e].first; };
    std::vector<int> naked;
    for (const int e : vertex_edges[v]) {
      if (table.faces[e].size() == 1) naked.push_back(e);
    }
    if (vertex_edges[v].empty()) {
      out.vertices[v] = p;
    } else if (!naked.empty()) {
      if (naked.size() == 2 && !fix_naked_edges) {
        const Point3d& p1 = mesh.vertices[other(naked[0])];
        const Point3d& p2 = mesh.vertices[other(naked[1])];
        out.vertices[v] = Point3d(0.75 * p.x + (p1.x + p2.x) / 8, 0.75 * p.y + (p1.y + p2.y) / 8, 0.75 * p.z + (p1.z + p2.z) / 8);
      } else {
        out.vertices[v] = p;
      }
    } else {
      const double n = static_cast<double>(vertex_edges[v].size());
      const double c = 0.375 + 0.25 * std::cos(2 * kPi / n);
      const double beta = (0.625 - c * c) / n;
      Point3d sum(0, 0, 0);
      for (const int e : vertex_edges[v]) sum += mesh.vertices[other(e)];
      out.vertices[v] = Point3d((1 - n * beta) * p.x + beta * sum.x, (1 - n * beta) * p.y + beta * sum.y, (1 - n * beta) * p.z + beta * sum.z);
    }
  }

  for (int f = 0; f < fcount; ++f) {
    const std::vector<int>& c = mesh.faces[f];
    const int e01 = vcount + table.Id(c[0], c[1]);
    const int e12 = vcount + table.Id(c[1], c[2]);
    const int e20 = vcount + table.Id(c[2], c[0]);
    out.faces.push_back({c[0], e01, e20});
    out.faces.push_back({c[1], e12, e01});
    out.faces.push_back({c[2], e20, e12});
    out.faces.push_back({e01, e12, e20});
  }
  return out;
}

// ---- Topological splits ----------------------------------------------------------------------------------------------------------------------

FaceMesh SplitOnce(const FaceMesh& mesh, SplitPattern pattern) {
  Validate(mesh);
  if (pattern == SplitPattern::Sierpinski) {
    for (const std::vector<int>& f : mesh.faces) {
      if (f.size() != 3) throw std::invalid_argument("the Sierpinski pattern needs triangles");
    }
  }
  const EdgeTable table = BuildEdges(mesh);
  const int vcount = static_cast<int>(mesh.vertices.size());
  const int ecount = static_cast<int>(table.edges.size());
  FaceMesh out;
  out.vertices = mesh.vertices;
  for (int e = 0; e < ecount; ++e) out.vertices.push_back(Mid(mesh.vertices[table.edges[e].first], mesh.vertices[table.edges[e].second]));
  const int fcount = static_cast<int>(mesh.faces.size());
  for (int f = 0; f < fcount; ++f) {
    const std::vector<int>& c = mesh.faces[f];
    const size_t k = c.size();
    const auto mid = [&](size_t i, size_t j) { return vcount + table.Id(c[i % k], c[j % k]); };
    if (pattern == SplitPattern::Quad) {
      const int centre = static_cast<int>(out.vertices.size());
      out.vertices.push_back(Mean(CornersOf(mesh, c)));
      for (size_t i = 0; i < k; ++i) out.faces.push_back({c[i], mid(i, i + 1), centre, mid(i + k - 1, i)});
    } else {
      for (size_t i = 0; i < k; ++i) out.faces.push_back({c[i], mid(i, i + 1), mid(i + k - 1, i)});
      if (pattern == SplitPattern::InnerFace) {
        std::vector<int> inner;
        for (size_t i = 0; i < k; ++i) inner.push_back(mid(i, i + 1));
        out.faces.push_back(inner);
      }
    }
  }
  return out;
}

// ---- Insets ----------------------------------------------------------------------------------------------------------------------------------

// Replaces every face by a ring of quads around the given inner corners (appended face by face); optionally adds the inner polygon.
FaceMesh RingFaces(const FaceMesh& mesh, const std::vector<std::vector<Point3d>>& inner, bool keep_inner) {
  FaceMesh out;
  out.vertices = mesh.vertices;
  for (size_t f = 0; f < mesh.faces.size(); ++f) {
    const std::vector<int>& c = mesh.faces[f];
    const size_t k = c.size();
    const int base = static_cast<int>(out.vertices.size());
    for (const Point3d& p : inner[f]) out.vertices.push_back(p);
    for (size_t i = 0; i < k; ++i) {
      const size_t j = (i + 1) % k;
      out.faces.push_back({c[i], c[j], base + static_cast<int>(j), base + static_cast<int>(i)});
    }
    if (keep_inner) {
      std::vector<int> poly;
      for (size_t i = 0; i < k; ++i) poly.push_back(base + static_cast<int>(i));
      out.faces.push_back(poly);
    }
  }
  return out;
}

// One value per face, or a single value for all.
std::vector<double> PerFace(const std::vector<double>& values, size_t faces, const char* what) {
  if (values.size() == 1) return std::vector<double>(faces, values[0]);
  if (values.size() != faces) throw std::invalid_argument(what);
  return values;
}

bool QuadStrictlyConvex(const Point3d& p0, const Point3d& p1, const Point3d& p2, const Point3d& p3) {
  const std::vector<Point3d> p = {p0, p1, p2, p3};
  const Vector3d n = NewellVector(p);  // twice the area vector: only its direction matters; the zero vector (no area) makes every test below fail
  const size_t k = p.size();
  for (size_t i = 0; i < k; ++i) {
    const Vector3d e1 = p[i] - p[(i + k - 1) % k];
    const Vector3d e2 = p[(i + 1) % k] - p[i];
    if (!(ON_CrossProduct(e1, e2) * n > 0.0)) return false;
  }
  return true;
}

// The shared edge of two triangles walked in opposite directions: fills a, b, c (a, b, c) and d of (b, a, d).
bool SharedEdgeOfTriangles(const FaceMesh& mesh, int fa, int fb, int* a, int* b, int* c, int* d) {
  const int n = static_cast<int>(mesh.faces.size());
  if (fa < 0 || fb < 0 || fa >= n || fb >= n) return false;  // the same face twice has no reversed shared edge and is refused below
  const std::vector<int>& A = mesh.faces[fa];
  const std::vector<int>& B = mesh.faces[fb];
  if (A.size() != 3 || B.size() != 3) return false;
  const int ea[3][2] = {{A[0], A[1]}, {A[1], A[2]}, {A[2], A[0]}};
  const int eb[3][2] = {{B[0], B[1]}, {B[1], B[2]}, {B[2], B[0]}};
  for (int i = 0; i < 3; ++i) {
    for (int j = 0; j < 3; ++j) {
      if (ea[i][0] == eb[j][1] && ea[i][1] == eb[j][0]) {
        *a = ea[i][0];
        *b = ea[i][1];
        *c = A[0] + A[1] + A[2] - *a - *b;  // the corner of A off the shared edge
        *d = B[0] + B[1] + B[2] - *a - *b;  // the corner of B off the shared edge
        return true;
      }
    }
  }
  return false;
}

}  // namespace

FaceMesh FaceMeshFromMesh(const Mesh& mesh) {
  FaceMesh out;
  const ON_Mesh& m = mesh.raw();
  for (int i = 0; i < m.m_V.Count(); ++i) out.vertices.push_back(Point3d(m.m_V[i].x, m.m_V[i].y, m.m_V[i].z));
  for (int i = 0; i < m.m_F.Count(); ++i) {
    const ON_MeshFace& f = m.m_F[i];
    if (f.IsQuad()) out.faces.push_back({f.vi[0], f.vi[1], f.vi[2], f.vi[3]});
    else out.faces.push_back({f.vi[0], f.vi[1], f.vi[2]});
  }
  return out;
}

Mesh MeshFromFaceMesh(const FaceMesh& mesh) {
  Validate(mesh);
  Mesh out;
  for (const Point3d& p : mesh.vertices) {
    out.raw().m_V.Append(ON_3fPoint(static_cast<float>(p.x), static_cast<float>(p.y), static_cast<float>(p.z)));
  }
  const auto add = [&](int a, int b, int c, int d) {
    ON_MeshFace f;
    f.vi[0] = a;
    f.vi[1] = b;
    f.vi[2] = c;
    f.vi[3] = d;
    out.raw().m_F.Append(f);
  };
  for (const std::vector<int>& f : mesh.faces) {
    if (f.size() == 3) {
      add(f[0], f[1], f[2], f[2]);
    } else if (f.size() == 4) {
      add(f[0], f[1], f[2], f[3]);
    } else {
      for (size_t i = 1; i + 1 < f.size(); ++i) add(f[0], f[i], f[i + 1], f[i + 1]);
    }
  }
  return out;
}

double FaceArea(const FaceMesh& mesh, int face) {
  if (face < 0 || face >= static_cast<int>(mesh.faces.size())) throw std::out_of_range("no such face");
  return 0.5 * NewellVector(CornersOf(mesh, mesh.faces[face])).Length();
}

double TotalArea(const FaceMesh& mesh) {
  double sum = 0;
  for (int f = 0; f < static_cast<int>(mesh.faces.size()); ++f) sum += FaceArea(mesh, f);
  return sum;
}

FaceMesh CatmullClark(const FaceMesh& mesh, int levels, bool fix_naked_edges) {
  CheckLevels(levels);
  FaceMesh current = mesh;
  for (int i = 0; i < levels; ++i) current = CatmullClarkOnce(current, fix_naked_edges);
  return current;
}

FaceMesh LoopSubdivide(const FaceMesh& mesh, int levels, bool fix_naked_edges) {
  CheckLevels(levels);
  FaceMesh current = mesh;
  for (int i = 0; i < levels; ++i) current = LoopOnce(current, fix_naked_edges);
  return current;
}

FaceMesh SplitFaces(const FaceMesh& mesh, SplitPattern pattern, int levels) {
  CheckLevels(levels);
  FaceMesh current = mesh;
  for (int i = 0; i < levels; ++i) current = SplitOnce(current, pattern);
  return current;
}

FaceMesh LaplacianSmooth(const FaceMesh& mesh, int iterations, double lambda, const std::vector<int>& fixed) {
  if (iterations < 0) throw std::invalid_argument("iterations must not be negative");
  if (!(lambda >= 0.0 && lambda <= 1.0)) throw std::invalid_argument("lambda must be in [0, 1]");
  Validate(mesh);
  const int n = static_cast<int>(mesh.vertices.size());
  std::vector<bool> pinned(n, false);
  for (const int v : fixed) {
    if (v < 0 || v >= n) throw std::invalid_argument("fixed vertex out of range");
    pinned[v] = true;
  }
  std::vector<std::set<int>> neighbours(n);  // the corners before and after each corner of each face
  for (const std::vector<int>& f : mesh.faces) {
    const size_t k = f.size();
    for (size_t i = 0; i < k; ++i) {
      neighbours[f[i]].insert(f[(i + 1) % k]);
      neighbours[f[i]].insert(f[(i + k - 1) % k]);
    }
  }
  FaceMesh current = mesh;
  for (int it = 0; it < iterations; ++it) {
    std::vector<Point3d> next = current.vertices;
    for (int v = 0; v < n; ++v) {
      if (pinned[v] || neighbours[v].empty()) continue;
      Point3d sum(0, 0, 0);
      for (const int w : neighbours[v]) sum += current.vertices[w];
      const double k = static_cast<double>(neighbours[v].size());
      const Point3d& p = current.vertices[v];
      next[v] = Point3d(p.x + lambda * (sum.x / k - p.x), p.y + lambda * (sum.y / k - p.y), p.z + lambda * (sum.z / k - p.z));
    }
    current.vertices = next;
  }
  return current;
}

FaceMesh PictureFrame(const FaceMesh& mesh, const std::vector<double>& widths, bool keep_inner) {
  Validate(mesh);
  const std::vector<double> w = PerFace(widths, mesh.faces.size(), "one width per face, or a single width");
  std::vector<std::vector<Point3d>> inner(mesh.faces.size());
  for (size_t f = 0; f < mesh.faces.size(); ++f) {
    if (!(std::isfinite(w[f]) && w[f] > 0.0)) throw std::invalid_argument("a frame width must be finite and positive");
    const std::vector<Point3d> p = CornersOf(mesh, mesh.faces[f]);
    const size_t k = p.size();
    Vector3d n = NewellVector(p);
    const double len = n.Length();
    if (!(len > 0.0)) throw std::invalid_argument("a face has no area");
    n = Vector3d(n.x / len, n.y / len, n.z / len);
    std::vector<Vector3d> t(k), m(k);
    for (size_t i = 0; i < k; ++i) {
      Vector3d e = p[(i + 1) % k] - p[i];
      const double el = e.Length();
      if (!(el > 0.0)) throw std::invalid_argument("a face has a zero-length edge");
      t[i] = Vector3d(e.x / el, e.y / el, e.z / el);
      m[i] = ON_CrossProduct(n, t[i]);
    }
    for (size_t i = 0; i < k; ++i) {
      const Vector3d& mp = m[(i + k - 1) % k];
      const Vector3d& mn = m[i];
      const double denom = 1.0 + mp * mn;  // 0 for a corner that turns back on itself: the offset is then not finite and the check below refuses it
      const Vector3d off((mp.x + mn.x) * w[f] / denom, (mp.y + mn.y) * w[f] / denom, (mp.z + mn.z) * w[f] / denom);
      inner[f].push_back(p[i] + off);
    }
    for (size_t i = 0; i < k; ++i) {
      if (!((inner[f][(i + 1) % k] - inner[f][i]) * t[i] > 0.0)) throw std::invalid_argument("the frame width is too large for the face");
    }
  }
  return RingFaces(mesh, inner, keep_inner);
}

FaceMesh WindowFaces(const FaceMesh& mesh, const std::vector<double>& scales, bool keep_openings) {
  Validate(mesh);
  const std::vector<double> s = PerFace(scales, mesh.faces.size(), "one scale per face, or a single scale");
  std::vector<std::vector<Point3d>> inner(mesh.faces.size());
  for (size_t f = 0; f < mesh.faces.size(); ++f) {
    if (!(s[f] > 0.0 && s[f] < 1.0)) throw std::invalid_argument("a window scale must be in (0, 1)");
    const std::vector<Point3d> p = CornersOf(mesh, mesh.faces[f]);
    const Point3d c = Mean(p);
    for (const Point3d& q : p) inner[f].push_back(Point3d(c.x + s[f] * (q.x - c.x), c.y + s[f] * (q.y - c.y), c.z + s[f] * (q.z - c.z)));
  }
  return RingFaces(mesh, inner, keep_openings);
}

std::vector<int> FacesByArea(const FaceMesh& mesh, double min_area, double max_area) {
  if (!std::isfinite(min_area) || !std::isfinite(max_area) || min_area < 0.0 || max_area < 0.0 || min_area > max_area) {
    throw std::invalid_argument("area limits must be finite, not negative, and min <= max");
  }
  std::vector<int> ids;
  for (int f = 0; f < static_cast<int>(mesh.faces.size()); ++f) {
    const double a = FaceArea(mesh, f);
    if (a >= min_area && a <= max_area) ids.push_back(f);
  }
  return ids;
}

std::vector<int> FacesSmallerThanArea(const FaceMesh& mesh, double limit) {
  if (!std::isfinite(limit)) throw std::invalid_argument("the area limit must be finite");
  std::vector<int> ids;
  for (int f = 0; f < static_cast<int>(mesh.faces.size()); ++f) {
    if (FaceArea(mesh, f) < limit) ids.push_back(f);
  }
  return ids;
}

std::vector<int> FacesWithEdgeShorterThan(const FaceMesh& mesh, double limit) {
  if (!std::isfinite(limit)) throw std::invalid_argument("the edge length limit must be finite");
  std::vector<int> ids;
  for (int f = 0; f < static_cast<int>(mesh.faces.size()); ++f) {
    const std::vector<int>& c = mesh.faces[f];
    for (size_t i = 0; i < c.size(); ++i) {
      if (mesh.vertices[c[i]].DistanceTo(mesh.vertices[c[(i + 1) % c.size()]]) < limit) {
        ids.push_back(f);
        break;
      }
    }
  }
  return ids;
}

std::vector<int> DuplicateFaces(const FaceMesh& mesh) {
  std::set<std::vector<int>> seen;
  std::vector<int> ids;
  for (int f = 0; f < static_cast<int>(mesh.faces.size()); ++f) {
    std::vector<int> v = mesh.faces[f];
    std::vector<int> best = v;
    for (int dir = 0; dir < 2; ++dir) {
      for (size_t s = 0; s < v.size(); ++s) {
        std::vector<int> cand;
        for (size_t k = 0; k < v.size(); ++k) cand.push_back(v[(s + k) % v.size()]);
        best = std::min(best, cand);
      }
      std::reverse(v.begin(), v.end());
    }
    if (!seen.insert(best).second) ids.push_back(f);
  }
  return ids;
}

namespace {

// Drops vertices no face uses; ids closed up in the original order.
FaceMesh DropUnusedVertices(const FaceMesh& mesh) {
  std::vector<bool> used(mesh.vertices.size(), false);
  for (const std::vector<int>& f : mesh.faces) {
    for (const int v : f) used[v] = true;
  }
  std::vector<int> new_id(mesh.vertices.size());  // read for used vertices only
  FaceMesh out;
  for (size_t v = 0; v < mesh.vertices.size(); ++v) {
    if (!used[v]) continue;
    new_id[v] = static_cast<int>(out.vertices.size());
    out.vertices.push_back(mesh.vertices[v]);
  }
  for (const std::vector<int>& f : mesh.faces) {
    std::vector<int> g;
    for (const int v : f) g.push_back(new_id[v]);
    out.faces.push_back(g);
  }
  return out;
}

}  // namespace

FaceMesh CollapseFaces(const FaceMesh& mesh, const std::vector<int>& faces) {
  const int fcount = static_cast<int>(mesh.faces.size());
  std::vector<int> parent(mesh.vertices.size());
  std::iota(parent.begin(), parent.end(), 0);
  const std::function<int(int)> find = [&](int v) {
    while (parent[v] != v) v = parent[v] = parent[parent[v]];
    return v;
  };
  for (const int f : faces) {
    if (f < 0 || f >= fcount) throw std::out_of_range("no such face");
    for (const int v : mesh.faces[f]) {
      const int a = find(mesh.faces[f][0]);
      const int b = find(v);
      parent[std::max(a, b)] = std::min(a, b);
    }
  }
  std::vector<Point3d> sum(mesh.vertices.size(), Point3d(0, 0, 0));
  std::vector<int> count(mesh.vertices.size(), 0);
  for (size_t v = 0; v < mesh.vertices.size(); ++v) {
    const int r = find(static_cast<int>(v));
    sum[r] += mesh.vertices[v];
    ++count[r];
  }
  FaceMesh work;
  work.vertices.resize(mesh.vertices.size());
  for (size_t v = 0; v < mesh.vertices.size(); ++v) {
    const int r = find(static_cast<int>(v));  // every vertex takes the mean of its group (only the lowest id of a group is used by the faces below)
    work.vertices[v] = Point3d(sum[r].x / count[r], sum[r].y / count[r], sum[r].z / count[r]);
  }
  for (int f = 0; f < fcount; ++f) {
    std::vector<int> g;
    for (const int v : mesh.faces[f]) {
      const int r = find(v);
      if (g.empty() || g.back() != r) g.push_back(r);
    }
    while (!g.empty() && g.front() == g.back()) g.pop_back();
    if (g.size() < 3) continue;
    if (std::set<int>(g.begin(), g.end()).size() != g.size()) continue;
    work.faces.push_back(g);
  }
  return DropUnusedVertices(work);
}

std::pair<FaceMesh, FaceMesh> SeparateFaces(const FaceMesh& mesh, const std::vector<int>& faces) {
  const int fcount = static_cast<int>(mesh.faces.size());
  std::vector<char> listed(fcount, 0);
  for (const int f : faces) {
    if (f < 0 || f >= fcount) throw std::out_of_range("no such face");
    listed[f] = 1;
  }
  FaceMesh in, rest;
  in.vertices = mesh.vertices;
  rest.vertices = mesh.vertices;
  for (int f = 0; f < fcount; ++f) (listed[f] ? in : rest).faces.push_back(mesh.faces[f]);
  return {DropUnusedVertices(in), DropUnusedVertices(rest)};
}

bool SwapDiagonal(FaceMesh* mesh, int face_a, int face_b) {
  int a, b, c, d;
  if (!SharedEdgeOfTriangles(*mesh, face_a, face_b, &a, &b, &c, &d)) return false;
  for (const std::vector<int>& f : mesh->faces) {
    for (size_t i = 0; i < f.size(); ++i) {
      if (KeyOf(f[i], f[(i + 1) % f.size()]) == KeyOf(c, d)) return false;
    }
  }
  if (!QuadStrictlyConvex(mesh->vertices[a], mesh->vertices[d], mesh->vertices[b], mesh->vertices[c])) return false;
  mesh->faces[face_a] = {a, d, c};
  mesh->faces[face_b] = {d, b, c};
  return true;
}

bool MergeTrianglesToQuad(FaceMesh* mesh, int face_a, int face_b) {
  int a, b, c, d;
  if (!SharedEdgeOfTriangles(*mesh, face_a, face_b, &a, &b, &c, &d)) return false;
  if (!QuadStrictlyConvex(mesh->vertices[a], mesh->vertices[d], mesh->vertices[b], mesh->vertices[c])) return false;
  mesh->faces[face_a] = {a, d, b, c};
  mesh->faces.erase(mesh->faces.begin() + face_b);
  return true;
}

Mesh RemoveUnreferencedVertices(const Mesh& mesh, int* removed) {
  const ON_Mesh& m = mesh.raw();
  std::vector<bool> used(static_cast<size_t>(m.m_V.Count()), false);
  for (int i = 0; i < m.m_F.Count(); ++i) {
    for (int k = 0; k < 4; ++k) used[m.m_F[i].vi[k]] = true;
  }
  std::vector<int> new_id(static_cast<size_t>(m.m_V.Count()));  // read for used vertices only
  Mesh out;
  int dropped = 0;
  for (int v = 0; v < m.m_V.Count(); ++v) {
    if (!used[v]) {
      ++dropped;
      continue;
    }
    new_id[v] = out.raw().m_V.Count();
    out.raw().m_V.Append(m.m_V[v]);
  }
  for (int i = 0; i < m.m_F.Count(); ++i) {
    ON_MeshFace f = m.m_F[i];
    for (int k = 0; k < 4; ++k) f.vi[k] = new_id[f.vi[k]];
    out.raw().m_F.Append(f);
  }
  if (removed) *removed = dropped;
  return out;
}

Mesh CleanUpMesh(const Mesh& mesh, double tolerance, CleanUpReport* report) {
  if (!std::isfinite(tolerance) || tolerance < 0.0) throw std::invalid_argument("the tolerance must be finite and not negative");
  CleanUpReport r;
  Mesh work = RemoveUnreferencedVertices(mesh, &r.unreferenced_vertices);
  const int faces_before = work.FaceCount();
  r.welded_vertices = work.MergeDuplicateVertices(tolerance);
  work.RemoveDegenerateFaces(tolerance);
  work.RemoveDuplicateFaces();
  r.removed_faces = faces_before - work.FaceCount();
  if (report) *report = r;
  return work;
}

}  // namespace dino8::kernel
