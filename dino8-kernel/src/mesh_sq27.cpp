#include "dino8/kernel/mesh_sq27.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace dino8::kernel {

namespace {

using EdgeKey = std::pair<int, int>;

EdgeKey Key(int a, int b) { return a < b ? EdgeKey(a, b) : EdgeKey(b, a); }

void CheckFaceList(const FaceMesh& mesh) {
  const int nv = static_cast<int>(mesh.vertices.size());
  for (const std::vector<int>& f : mesh.faces) {
    if (f.size() < 3) throw std::invalid_argument("a face has fewer than 3 corners");
    for (const int v : f) {
      if (v < 0 || v >= nv) throw std::invalid_argument("a face refers to a vertex that does not exist");
    }
  }
}

bool RepeatsCorner(const std::vector<int>& f) {
  std::set<int> seen(f.begin(), f.end());
  return seen.size() != f.size();
}

// Edge numbering shared by the Conway operators: edges numbered in order of first appearance, walking the faces in order and the corners of each face in order.
struct EdgeTable {
  std::map<EdgeKey, int> id;
  std::vector<int> first_from;  // the vertex an edge was first walked from
  std::vector<EdgeKey> ends;
  int Of(int a, int b) const { return id.at(Key(a, b)); }
};

EdgeTable NumberEdges(const FaceMesh& mesh) {
  EdgeTable t;
  for (const std::vector<int>& f : mesh.faces) {
    const size_t n = f.size();
    for (size_t i = 0; i < n; ++i) {
      const int a = f[i];
      const int b = f[(i + 1) % n];
      const EdgeKey k = Key(a, b);
      if (t.id.find(k) == t.id.end()) {
        t.id[k] = static_cast<int>(t.ends.size());
        t.first_from.push_back(a);
        t.ends.push_back(k);
      }
    }
  }
  return t;
}

Point3d Lerp(const Point3d& a, const Point3d& b, double t) { return Point3d(a.x + t * (b.x - a.x), a.y + t * (b.y - a.y), a.z + t * (b.z - a.z)); }

}  // namespace

ManifoldReport ValidateManifold(const FaceMesh& mesh) {
  CheckFaceList(mesh);
  ManifoldReport rep;
  const int nv = static_cast<int>(mesh.vertices.size());
  std::map<EdgeKey, std::pair<int, int>> uses;  // key -> (walked low->high, walked high->low)
  for (size_t fi = 0; fi < mesh.faces.size(); ++fi) {
    const std::vector<int>& f = mesh.faces[fi];
    if (RepeatsCorner(f)) {
      rep.degenerate_faces.push_back(static_cast<int>(fi));
      continue;
    }
    const size_t n = f.size();
    for (size_t i = 0; i < n; ++i) {
      const int a = f[i];
      const int b = f[(i + 1) % n];
      if (a < b) uses[EdgeKey(a, b)].first += 1;
      else uses[EdgeKey(b, a)].second += 1;
    }
  }
  for (const auto& kv : uses) {
    const int total = kv.second.first + kv.second.second;
    if (total == 1) {
      rep.boundary_edges += 1;
    } else if (total > 2) {
      ProblemEdge p;
      p.a = kv.first.first;
      p.b = kv.first.second;
      p.uses = total;
      p.kind = EdgeProblemKind::MoreThanTwoFaces;
      rep.edges.push_back(p);
    } else if (kv.second.first == 2 || kv.second.second == 2) {
      ProblemEdge p;
      p.a = kv.first.first;
      p.b = kv.first.second;
      p.uses = total;
      p.kind = EdgeProblemKind::SameDirectionTwice;
      rep.edges.push_back(p);
    }
  }
  // Pinched vertices: the faces at a vertex must be connected through the edges at that vertex.
  std::vector<std::vector<std::pair<int, int>>> corners(static_cast<size_t>(nv));  // vertex -> (previous, next) neighbour of every corner
  for (const std::vector<int>& f : mesh.faces) {
    if (RepeatsCorner(f)) continue;
    const size_t n = f.size();
    for (size_t i = 0; i < n; ++i) corners[static_cast<size_t>(f[i])].push_back(std::make_pair(f[(i + n - 1) % n], f[(i + 1) % n]));
  }
  for (int v = 0; v < nv; ++v) {
    const std::vector<std::pair<int, int>>& cs = corners[static_cast<size_t>(v)];
    if (cs.size() < 2) continue;
    std::vector<int> parent(cs.size());
    for (size_t i = 0; i < cs.size(); ++i) parent[i] = static_cast<int>(i);
    const auto find = [&parent](int x) {
      while (parent[static_cast<size_t>(x)] != x) x = parent[static_cast<size_t>(x)];
      return x;
    };
    std::map<int, int> first_corner_at_neighbour;
    for (size_t i = 0; i < cs.size(); ++i) {
      const int nb[2] = {cs[i].first, cs[i].second};
      for (const int w : nb) {
        const auto it = first_corner_at_neighbour.find(w);
        if (it == first_corner_at_neighbour.end()) {
          first_corner_at_neighbour[w] = static_cast<int>(i);
        } else {
          const int ra = find(it->second);
          const int rb = find(static_cast<int>(i));
          if (ra != rb) parent[static_cast<size_t>(ra)] = rb;
        }
      }
    }
    std::set<int> roots;
    for (size_t i = 0; i < cs.size(); ++i) roots.insert(find(static_cast<int>(i)));
    if (roots.size() > 1) rep.pinched_vertices.push_back(v);
  }
  return rep;
}

HalfEdgeMesh::HalfEdgeMesh(const FaceMesh& mesh) {
  const ManifoldReport rep = ValidateManifold(mesh);
  if (!rep.edges.empty()) {
    const ProblemEdge& p = rep.edges.front();
    throw std::invalid_argument(std::string("the mesh is not a manifold: edge ") + std::to_string(p.a) + "-" + std::to_string(p.b) +
                                (p.kind == EdgeProblemKind::MoreThanTwoFaces ? " has more than two faces" : " is walked the same way twice"));
  }
  if (!rep.pinched_vertices.empty()) throw std::invalid_argument("the mesh is not a manifold: vertex " + std::to_string(rep.pinched_vertices.front()) + " is pinched");
  if (!rep.degenerate_faces.empty()) throw std::invalid_argument("the mesh has a face that repeats a corner");
  const size_t nv = mesh.vertices.size();
  vertex_halfedge_.assign(nv, -1);
  std::map<std::pair<int, int>, int> directed;
  for (const std::vector<int>& f : mesh.faces) {
    face_first_.push_back(static_cast<int>(origin_.size()));
    const int first = static_cast<int>(origin_.size());
    const int n = static_cast<int>(f.size());
    for (int i = 0; i < n; ++i) {
      const int h = first + i;
      origin_.push_back(f[static_cast<size_t>(i)]);
      face_of_.push_back(static_cast<int>(face_first_.size()) - 1);
      next_.push_back(first + (i + 1) % n);
      prev_.push_back(first + (i + n - 1) % n);
      directed[std::make_pair(f[static_cast<size_t>(i)], f[static_cast<size_t>((i + 1) % n)])] = h;
    }
  }
  twin_.assign(origin_.size(), -1);
  for (size_t h = 0; h < origin_.size(); ++h) {
    const auto it = directed.find(std::make_pair(origin_[static_cast<size_t>(next_[h])], origin_[h]));
    if (it != directed.end()) twin_[h] = it->second;
    else boundary_halfedges_ += 1;
  }
  for (size_t h = 0; h < origin_.size(); ++h) {
    const size_t v = static_cast<size_t>(origin_[h]);
    if (twin_[h] == -1) vertex_halfedge_[v] = static_cast<int>(h);
    else if (vertex_halfedge_[v] == -1) vertex_halfedge_[v] = static_cast<int>(h);
  }
}

int HalfEdgeMesh::EdgeCount() const { return (HalfedgeCount() + boundary_halfedges_) / 2; }
int HalfEdgeMesh::BoundaryEdgeCount() const { return boundary_halfedges_; }

int HalfEdgeMesh::EulerCharacteristic() const {
  int used = 0;
  for (const int h : vertex_halfedge_) {
    if (h != -1) used += 1;
  }
  return used - EdgeCount() + FaceCount();
}

int HalfEdgeMesh::Origin(int h) const { return origin_.at(static_cast<size_t>(h)); }
int HalfEdgeMesh::Face(int h) const { return face_of_.at(static_cast<size_t>(h)); }
int HalfEdgeMesh::Next(int h) const { return next_.at(static_cast<size_t>(h)); }
int HalfEdgeMesh::Prev(int h) const { return prev_.at(static_cast<size_t>(h)); }
int HalfEdgeMesh::Twin(int h) const { return twin_.at(static_cast<size_t>(h)); }
int HalfEdgeMesh::FirstHalfedge(int face) const { return face_first_.at(static_cast<size_t>(face)); }

std::vector<int> HalfEdgeMesh::FaceVertices(int face) const {
  const int first = FirstHalfedge(face);
  const int end = (static_cast<size_t>(face) + 1 < face_first_.size()) ? face_first_[static_cast<size_t>(face) + 1] : HalfedgeCount();
  std::vector<int> out;
  for (int h = first; h < end; ++h) out.push_back(origin_[static_cast<size_t>(h)]);
  return out;
}

std::vector<int> HalfEdgeMesh::FaceNeighbours(int face) const {
  const int first = FirstHalfedge(face);
  const int end = (static_cast<size_t>(face) + 1 < face_first_.size()) ? face_first_[static_cast<size_t>(face) + 1] : HalfedgeCount();
  std::vector<int> out;
  for (int h = first; h < end; ++h) {
    const int t = twin_[static_cast<size_t>(h)];
    if (t != -1) out.push_back(face_of_[static_cast<size_t>(t)]);
  }
  return out;
}

std::vector<int> HalfEdgeMesh::VertexFaces(int vertex) const {
  std::vector<int> out;
  const int start = vertex_halfedge_.at(static_cast<size_t>(vertex));
  if (start == -1) return out;
  int h = start;
  do {
    out.push_back(face_of_[static_cast<size_t>(h)]);
    h = twin_[static_cast<size_t>(prev_[static_cast<size_t>(h)])];
  } while (h != -1 && h != start);
  return out;
}

std::vector<int> HalfEdgeMesh::VertexNeighbours(int vertex) const {
  std::vector<int> out;
  const int start = vertex_halfedge_.at(static_cast<size_t>(vertex));
  if (start == -1) return out;
  int h = start;
  int last = start;
  do {
    out.push_back(origin_[static_cast<size_t>(next_[static_cast<size_t>(h)])]);
    last = h;
    h = twin_[static_cast<size_t>(prev_[static_cast<size_t>(h)])];
  } while (h != -1 && h != start);
  if (h == -1) out.push_back(origin_[static_cast<size_t>(prev_[static_cast<size_t>(last)])]);
  return out;
}

int HalfEdgeMesh::Valence(int vertex) const { return static_cast<int>(VertexNeighbours(vertex).size()); }

bool HalfEdgeMesh::IsBoundaryVertex(int vertex) const {
  const int start = vertex_halfedge_.at(static_cast<size_t>(vertex));
  return start != -1 && twin_[static_cast<size_t>(start)] == -1;
}

bool CollapseEdge(FaceMesh* mesh, int a, int b) {
  if (mesh == nullptr) return false;
  const int nv = static_cast<int>(mesh->vertices.size());
  if (a == b || a < 0 || b < 0 || a >= nv || b >= nv) return false;
  if (!ValidateManifold(*mesh).Manifold()) return false;
  const HalfEdgeMesh he(*mesh);
  const std::vector<int> na = he.VertexNeighbours(a);
  const std::vector<int> nb = he.VertexNeighbours(b);
  if (std::find(na.begin(), na.end(), b) == na.end()) return false;
  // The faces on the edge a-b and the vertices they have (other than a and b).
  std::set<int> on_edge_faces_vertices;
  bool edge_is_interior = false;
  for (size_t fi = 0; fi < mesh->faces.size(); ++fi) {
    const std::vector<int>& f = mesh->faces[fi];
    const bool has_a = std::find(f.begin(), f.end(), a) != f.end();
    const bool has_b = std::find(f.begin(), f.end(), b) != f.end();
    if (has_a && has_b) {
      for (const int v : f) on_edge_faces_vertices.insert(v);
    }
  }
  // Link condition: a vertex adjacent to both ends must belong to a face that has both ends.
  for (const int c : na) {
    if (c == b) continue;
    if (std::find(nb.begin(), nb.end(), c) != nb.end() && on_edge_faces_vertices.find(c) == on_edge_faces_vertices.end()) return false;
  }
  // The edge is interior when two faces walk it; both ends on the boundary then would pinch the surface.
  {
    int count = 0;
    for (const std::vector<int>& f : mesh->faces) {
      const size_t n = f.size();
      for (size_t i = 0; i < n; ++i) {
        const int x = f[i];
        const int y = f[(i + 1) % n];
        if ((x == a && y == b) || (x == b && y == a)) count += 1;
      }
    }
    edge_is_interior = count == 2;
  }
  if (edge_is_interior && he.IsBoundaryVertex(a) && he.IsBoundaryVertex(b)) return false;
  std::vector<std::vector<int>> faces;
  for (const std::vector<int>& f : mesh->faces) {
    std::vector<int> g;
    for (const int v : f) g.push_back(v == b ? a : v);
    std::vector<int> h;
    for (size_t i = 0; i < g.size(); ++i) {
      if (g[i] == g[(i + 1) % g.size()]) continue;  // an edge that collapsed to a point
      h.push_back(g[i]);
    }
    if (h.size() < 3) continue;
    faces.push_back(h);
  }
  FaceMesh result;
  result.vertices = mesh->vertices;
  result.faces = faces;
  result.vertices[static_cast<size_t>(a)] = Lerp(mesh->vertices[static_cast<size_t>(a)], mesh->vertices[static_cast<size_t>(b)], 0.5);
  if (!ValidateManifold(result).Manifold()) return false;
  // Two faces on the same vertices (a pillow) mean the collapse flattened a piece of the surface onto itself.
  std::set<std::vector<int>> vertex_sets;
  for (const std::vector<int>& f : result.faces) {
    std::vector<int> sorted = f;
    std::sort(sorted.begin(), sorted.end());
    if (!vertex_sets.insert(sorted).second) return false;
  }
  *mesh = result;
  return true;
}

bool SplitFace(FaceMesh* mesh, int face, int corner_i, int corner_j) {
  if (mesh == nullptr || face < 0 || face >= static_cast<int>(mesh->faces.size())) return false;
  const std::vector<int> f = mesh->faces[static_cast<size_t>(face)];
  const int n = static_cast<int>(f.size());
  if (corner_i < 0 || corner_j < 0 || corner_i >= n || corner_j >= n || corner_i == corner_j) return false;
  if ((corner_i + 1) % n == corner_j || (corner_j + 1) % n == corner_i) return false;
  const int vi = f[static_cast<size_t>(corner_i)];
  const int vj = f[static_cast<size_t>(corner_j)];
  for (const std::vector<int>& g : mesh->faces) {
    const size_t m = g.size();
    for (size_t k = 0; k < m; ++k) {
      const int x = g[k];
      const int y = g[(k + 1) % m];
      if ((x == vi && y == vj) || (x == vj && y == vi)) return false;
    }
  }
  std::vector<int> first;
  std::vector<int> second;
  for (int k = corner_i;; k = (k + 1) % n) {
    first.push_back(f[static_cast<size_t>(k)]);
    if (k == corner_j) break;
  }
  for (int k = corner_j;; k = (k + 1) % n) {
    second.push_back(f[static_cast<size_t>(k)]);
    if (k == corner_i) break;
  }
  mesh->faces[static_cast<size_t>(face)] = first;
  mesh->faces.push_back(second);
  return true;
}

int SplitEdge(FaceMesh* mesh, int a, int b, double t) {
  if (mesh == nullptr) return -1;
  const int nv = static_cast<int>(mesh->vertices.size());
  if (a == b || a < 0 || b < 0 || a >= nv || b >= nv) return -1;
  if (!(t > 0.0 && t < 1.0)) return -1;
  bool found = false;
  for (const std::vector<int>& f : mesh->faces) {
    const size_t n = f.size();
    for (size_t i = 0; i < n; ++i) {
      const int x = f[i];
      const int y = f[(i + 1) % n];
      if ((x == a && y == b) || (x == b && y == a)) found = true;
    }
  }
  if (!found) return -1;
  const int id = nv;
  mesh->vertices.push_back(Lerp(mesh->vertices[static_cast<size_t>(a)], mesh->vertices[static_cast<size_t>(b)], t));
  for (std::vector<int>& f : mesh->faces) {
    const size_t n = f.size();
    for (size_t i = 0; i < n; ++i) {
      const int x = f[i];
      const int y = f[(i + 1) % n];
      if ((x == a && y == b) || (x == b && y == a)) {
        f.insert(f.begin() + static_cast<std::ptrdiff_t>(i) + 1, id);
        break;
      }
    }
  }
  return id;
}

FaceMesh ConwayDual(const FaceMesh& mesh) {
  const HalfEdgeMesh he(mesh);
  FaceMesh out;
  for (const std::vector<int>& f : mesh.faces) {
    double x = 0, y = 0, z = 0;
    for (const int v : f) {
      x += mesh.vertices[static_cast<size_t>(v)].x;
      y += mesh.vertices[static_cast<size_t>(v)].y;
      z += mesh.vertices[static_cast<size_t>(v)].z;
    }
    const double n = static_cast<double>(f.size());
    out.vertices.push_back(Point3d(x / n, y / n, z / n));
  }
  for (int v = 0; v < he.VertexCount(); ++v) {
    if (he.Valence(v) == 0 || he.IsBoundaryVertex(v)) continue;
    out.faces.push_back(he.VertexFaces(v));
  }
  return out;
}

FaceMesh ConwayAmbo(const FaceMesh& mesh) {
  const HalfEdgeMesh he(mesh);
  const EdgeTable edges = NumberEdges(mesh);
  FaceMesh out;
  for (const EdgeKey& e : edges.ends) {
    out.vertices.push_back(Lerp(mesh.vertices[static_cast<size_t>(e.first)], mesh.vertices[static_cast<size_t>(e.second)], 0.5));
  }
  for (const std::vector<int>& f : mesh.faces) {
    std::vector<int> g;
    const size_t n = f.size();
    for (size_t i = 0; i < n; ++i) g.push_back(edges.Of(f[i], f[(i + 1) % n]));
    out.faces.push_back(g);
  }
  for (int v = 0; v < he.VertexCount(); ++v) {
    if (he.Valence(v) == 0 || he.IsBoundaryVertex(v)) continue;
    std::vector<int> g;
    for (const int w : he.VertexNeighbours(v)) g.push_back(edges.Of(v, w));
    out.faces.push_back(g);
  }
  return out;
}

FaceMesh ConwayKis(const FaceMesh& mesh, double height, int min_sides) {
  if (!std::isfinite(height)) throw std::invalid_argument("the apex height must be finite");
  if (min_sides < 3) throw std::invalid_argument("min_sides must be at least 3");
  CheckFaceList(mesh);
  FaceMesh out;
  out.vertices = mesh.vertices;
  for (const std::vector<int>& f : mesh.faces) {
    const size_t n = f.size();
    if (static_cast<int>(n) < min_sides) {
      out.faces.push_back(f);
      continue;
    }
    double cx = 0, cy = 0, cz = 0;
    double nx = 0, ny = 0, nz = 0;  // Newell vector
    for (size_t i = 0; i < n; ++i) {
      const Point3d& p = mesh.vertices[static_cast<size_t>(f[i])];
      const Point3d& q = mesh.vertices[static_cast<size_t>(f[(i + 1) % n])];
      cx += p.x;
      cy += p.y;
      cz += p.z;
      nx += (p.y - q.y) * (p.z + q.z);
      ny += (p.z - q.z) * (p.x + q.x);
      nz += (p.x - q.x) * (p.y + q.y);
    }
    const double len = std::sqrt(nx * nx + ny * ny + nz * nz);
    const double scale = len > 0.0 ? height / len : 0.0;
    const int apex = static_cast<int>(out.vertices.size());
    const double dn = static_cast<double>(n);
    out.vertices.push_back(Point3d(cx / dn + nx * scale, cy / dn + ny * scale, cz / dn + nz * scale));
    for (size_t i = 0; i < n; ++i) {
      std::vector<int> tri;
      tri.push_back(f[i]);
      tri.push_back(f[(i + 1) % n]);
      tri.push_back(apex);
      out.faces.push_back(tri);
    }
  }
  return out;
}

FaceMesh ConwayTruncate(const FaceMesh& mesh, double t) {
  if (!(t > 0.0 && t < 0.5)) throw std::invalid_argument("the truncation fraction must be strictly between 0 and 0.5");
  const HalfEdgeMesh he(mesh);
  const EdgeTable edges = NumberEdges(mesh);
  FaceMesh out;
  for (size_t e = 0; e < edges.ends.size(); ++e) {
    const int u = edges.first_from[e];
    const int w = edges.ends[e].first == u ? edges.ends[e].second : edges.ends[e].first;
    out.vertices.push_back(Lerp(mesh.vertices[static_cast<size_t>(u)], mesh.vertices[static_cast<size_t>(w)], t));
    out.vertices.push_back(Lerp(mesh.vertices[static_cast<size_t>(w)], mesh.vertices[static_cast<size_t>(u)], t));
  }
  // The new vertex on the edge between x and y that is nearer to x.
  const auto near_vertex = [&edges](int x, int y) {
    const int e = edges.Of(x, y);
    return edges.first_from[static_cast<size_t>(e)] == x ? 2 * e : 2 * e + 1;
  };
  for (const std::vector<int>& f : mesh.faces) {
    std::vector<int> g;
    const size_t n = f.size();
    for (size_t i = 0; i < n; ++i) {
      const int x = f[i];
      const int y = f[(i + 1) % n];
      g.push_back(near_vertex(x, y));
      g.push_back(near_vertex(y, x));
    }
    out.faces.push_back(g);
  }
  for (int v = 0; v < he.VertexCount(); ++v) {
    if (he.Valence(v) == 0 || he.IsBoundaryVertex(v)) continue;
    std::vector<int> g;
    for (const int w : he.VertexNeighbours(v)) g.push_back(near_vertex(v, w));
    out.faces.push_back(g);
  }
  return out;
}

}  // namespace dino8::kernel
