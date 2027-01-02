#include "dino8/kernel/mesh_edit_sq13.h"

#include <algorithm>
#include <cmath>
#include <deque>
#include <map>
#include <numeric>
#include <set>
#include <stdexcept>
#include <string>

namespace dino8::kernel {
namespace {

using Ring = std::vector<int>;

[[noreturn]] void Bad(const char* fn, const char* why) {
  throw std::invalid_argument(std::string("dino8::kernel::") + fn + ": " + why);
}

std::vector<Ring> FaceRings(const Mesh& mesh) {
  std::vector<Ring> rings;
  const ON_Mesh& r = mesh.raw();
  for (int i = 0; i < r.m_F.Count(); ++i) {
    const ON_MeshFace& f = r.m_F[i];
    if (f.IsQuad())
      rings.push_back({f.vi[0], f.vi[1], f.vi[2], f.vi[3]});
    else
      rings.push_back({f.vi[0], f.vi[1], f.vi[2]});
  }
  return rings;
}

MeshEdgeKey Key(int a, int b) { return {std::min(a, b), std::max(a, b)}; }

std::map<MeshEdgeKey, int> EdgeFaceCounts(const std::vector<Ring>& rings) {
  std::map<MeshEdgeKey, int> m;
  for (const Ring& ring : rings)
    for (size_t k = 0; k < ring.size(); ++k) ++m[Key(ring[k], ring[(k + 1) % ring.size()])];
  return m;
}

void CheckVertices(const Mesh& mesh, const std::vector<int>& ids, const char* fn) {
  const int n = mesh.raw().m_V.Count();
  for (int v : ids)
    if (v < 0 || v >= n) Bad(fn, "vertex index out of range");
}

std::vector<int> Sorted(const std::set<int>& s) { return std::vector<int>(s.begin(), s.end()); }

int Find(std::vector<int>& p, int x) {
  while (p[static_cast<size_t>(x)] != x) {
    p[static_cast<size_t>(x)] = p[static_cast<size_t>(p[static_cast<size_t>(x)])];
    x = p[static_cast<size_t>(x)];
  }
  return x;
}

void AddFace(ON_Mesh& m, int a, int b, int c, int d) {
  ON_MeshFace f;
  f.vi[0] = a;
  f.vi[1] = b;
  f.vi[2] = c;
  f.vi[3] = d;
  m.m_F.Append(f);
}

void AddPoint(ON_Mesh& m, double x, double y, double z) {
  m.m_V.Append(ON_3fPoint(static_cast<float>(x), static_cast<float>(y), static_cast<float>(z)));
}

// Closes the ring of vertex ids first .. first + n - 1 (counter-clockwise seen from +z when `up`, the reverse otherwise) at height z.
void AddCap(ON_Mesh& m, int first, int n, double z, CapFill fill, bool up) {
  if (fill == CapFill::Nothing) return;
  std::vector<int> ring(static_cast<size_t>(n));
  std::iota(ring.begin(), ring.end(), first);
  if (!up) std::reverse(ring.begin(), ring.end());
  if (fill == CapFill::NGon) {
    // Fan of triangles from the first corner: the ring is convex.
    for (int i = 1; i + 1 < n; ++i) AddFace(m, ring[0], ring[static_cast<size_t>(i)], ring[static_cast<size_t>(i + 1)], ring[static_cast<size_t>(i + 1)]);
  } else {
    const int centre = m.m_V.Count();
    AddPoint(m, 0, 0, z);
    for (int i = 0; i < n; ++i) AddFace(m, centre, ring[static_cast<size_t>(i)], ring[static_cast<size_t>((i + 1) % n)], ring[static_cast<size_t>((i + 1) % n)]);
  }
}

}  // namespace

std::vector<int> SelectVerticesByPoleCount(const Mesh& mesh, int pole_count, SidesCompare compare, bool exclude_nonmanifold,
                                           const std::vector<int>& current_selection, bool extend) {
  if (pole_count < 0) Bad("SelectVerticesByPoleCount", "pole_count must not be negative");
  CheckVertices(mesh, current_selection, "SelectVerticesByPoleCount");
  const size_t nv = static_cast<size_t>(mesh.raw().m_V.Count());
  const std::vector<Ring> rings = FaceRings(mesh);
  const std::map<MeshEdgeKey, int> edges = EdgeFaceCounts(rings);
  std::vector<int> valence(nv, 0);
  std::vector<char> nonmanifold(nv, 0);
  for (const auto& e : edges) {
    ++valence[static_cast<size_t>(e.first.first)];
    ++valence[static_cast<size_t>(e.first.second)];
    if (e.second != 2) {
      nonmanifold[static_cast<size_t>(e.first.first)] = 1;
      nonmanifold[static_cast<size_t>(e.first.second)] = 1;
    }
  }
  std::set<int> out;
  if (extend) out.insert(current_selection.begin(), current_selection.end());
  for (size_t v = 0; v < nv; ++v) {
    if (exclude_nonmanifold && nonmanifold[v]) continue;
    const int n = valence[v];
    const bool hit = compare == SidesCompare::Less      ? n < pole_count
                     : compare == SidesCompare::Equal   ? n == pole_count
                     : compare == SidesCompare::Greater ? n > pole_count
                                                        : n != pole_count;
    if (hit) out.insert(static_cast<int>(v));
  }
  return Sorted(out);
}

std::vector<int> LinkedVerticesOf(const Mesh& mesh, const std::vector<int>& seeds) {
  CheckVertices(mesh, seeds, "LinkedVerticesOf");
  const int nv = mesh.raw().m_V.Count();
  std::vector<int> parent(static_cast<size_t>(nv));
  std::iota(parent.begin(), parent.end(), 0);
  for (const Ring& ring : FaceRings(mesh))
    for (size_t k = 0; k < ring.size(); ++k) parent[static_cast<size_t>(Find(parent, ring[k]))] = Find(parent, ring[(k + 1) % ring.size()]);
  std::set<int> roots;
  for (int s : seeds) roots.insert(Find(parent, s));
  std::set<int> out;
  for (int v = 0; v < nv; ++v)
    if (roots.count(Find(parent, v))) out.insert(v);
  return Sorted(out);
}

std::vector<int> LinkedFacesOf(const Mesh& mesh, const std::vector<int>& seed_faces) {
  const std::vector<Ring> rings = FaceRings(mesh);
  std::vector<int> seeds;
  for (int f : seed_faces) {
    if (f < 0 || f >= static_cast<int>(rings.size())) Bad("LinkedFacesOf", "face index out of range");
    seeds.push_back(rings[static_cast<size_t>(f)][0]);
  }
  const std::vector<int> linked = LinkedVerticesOf(mesh, seeds);
  const std::set<int> in(linked.begin(), linked.end());
  std::vector<int> out;
  for (size_t f = 0; f < rings.size(); ++f)
    if (in.count(rings[f][0])) out.push_back(static_cast<int>(f));
  return out;
}

std::vector<int> CheckerDeselectVertices(const Mesh& mesh, const std::vector<int>& selected, int active, int deselected, int kept, int offset) {
  if (kept < 1 || deselected < 1) Bad("CheckerDeselectVertices", "kept and deselected must be at least 1");
  CheckVertices(mesh, selected, "CheckerDeselectVertices");
  if (std::find(selected.begin(), selected.end(), active) == selected.end()) Bad("CheckerDeselectVertices", "the active vertex must be selected");
  const size_t nv = static_cast<size_t>(mesh.raw().m_V.Count());
  std::vector<std::vector<int>> nb(nv);
  for (const Ring& ring : FaceRings(mesh))
    for (size_t k = 0; k < ring.size(); ++k) {
      const int a = ring[k], b = ring[(k + 1) % ring.size()];
      nb[static_cast<size_t>(a)].push_back(b);
      nb[static_cast<size_t>(b)].push_back(a);
    }
  std::vector<int> dist(nv, -1);
  std::deque<int> queue{active};
  dist[static_cast<size_t>(active)] = 0;
  while (!queue.empty()) {
    const int v = queue.front();
    queue.pop_front();
    for (int w : nb[static_cast<size_t>(v)])
      if (dist[static_cast<size_t>(w)] < 0) {
        dist[static_cast<size_t>(w)] = dist[static_cast<size_t>(v)] + 1;
        queue.push_back(w);
      }
  }
  const int period = kept + deselected;
  std::set<int> out;
  for (int v : selected) {
    const int d = dist[static_cast<size_t>(v)];
    const int phase = d < 0 ? 0 : (((d + offset) % period) + period) % period;
    if (phase < kept) out.insert(v);
  }
  return Sorted(out);
}

Mesh MakeConeMesh(int vertices, double radius1, double radius2, double depth, CapFill end_fill) {
  if (vertices < 3) Bad("MakeConeMesh", "at least 3 vertices");
  if (!std::isfinite(radius1) || !std::isfinite(radius2) || !std::isfinite(depth)) Bad("MakeConeMesh", "arguments must be finite");
  if (!(radius1 > 0.0) || radius2 < 0.0 || !(depth > 0.0)) Bad("MakeConeMesh", "radius1 and depth must be positive, radius2 not negative");
  Mesh out;
  ON_Mesh& m = out.raw();
  const double z0 = -depth / 2.0, z1 = depth / 2.0;
  for (int i = 0; i < vertices; ++i) {
    const double a = 2.0 * ON_PI * i / vertices;
    AddPoint(m, radius1 * std::cos(a), radius1 * std::sin(a), z0);
  }
  if (radius2 > 0.0) {
    for (int i = 0; i < vertices; ++i) {
      const double a = 2.0 * ON_PI * i / vertices;
      AddPoint(m, radius2 * std::cos(a), radius2 * std::sin(a), z1);
    }
    for (int i = 0; i < vertices; ++i) {
      const int j = (i + 1) % vertices;
      AddFace(m, i, j, vertices + j, vertices + i);
    }
    AddCap(m, vertices, vertices, z1, end_fill, true);
  } else {
    AddPoint(m, 0, 0, z1);
    for (int i = 0; i < vertices; ++i) {
      const int j = (i + 1) % vertices;
      AddFace(m, i, j, vertices, vertices);
    }
  }
  AddCap(m, 0, vertices, z0, end_fill, false);
  return out;
}

Mesh MakeGridMesh(int x_cells, int y_cells, double size) {
  if (x_cells < 1 || y_cells < 1) Bad("MakeGridMesh", "at least one cell in each direction");
  if (!std::isfinite(size) || !(size > 0.0)) Bad("MakeGridMesh", "size must be finite and positive");
  Mesh out;
  ON_Mesh& m = out.raw();
  for (int j = 0; j <= y_cells; ++j)
    for (int i = 0; i <= x_cells; ++i) AddPoint(m, (static_cast<double>(i) / x_cells - 0.5) * size, (static_cast<double>(j) / y_cells - 0.5) * size, 0.0);
  const int w = x_cells + 1;
  for (int j = 0; j < y_cells; ++j)
    for (int i = 0; i < x_cells; ++i) AddFace(m, j * w + i, j * w + i + 1, (j + 1) * w + i + 1, (j + 1) * w + i);
  return out;
}

Mesh FlipQuadTessellation(const Mesh& mesh, const std::vector<int>& faces) {
  Mesh out = mesh;
  const int n = out.raw().m_F.Count();
  std::set<int> unique;
  for (int fi : faces) {
    if (fi < 0 || fi >= n) Bad("FlipQuadTessellation", "face index out of range");
    unique.insert(fi);
  }
  for (int fi : unique) {
    ON_MeshFace& f = out.raw().m_F[fi];
    if (!f.IsQuad()) continue;
    const int a = f.vi[0];
    f.vi[0] = f.vi[1];
    f.vi[1] = f.vi[2];
    f.vi[2] = f.vi[3];
    f.vi[3] = a;
  }
  out.raw().m_N.Destroy();
  out.raw().m_FN.Destroy();
  return out;
}

namespace {

struct EdgeTopology {
  std::vector<Ring> rings;
  std::set<MeshEdgeKey> edges;
  std::vector<std::vector<int>> faces_at_vertex;
};

EdgeTopology BuildEdgeTopology(const Mesh& mesh) {
  EdgeTopology t;
  t.rings = FaceRings(mesh);
  t.faces_at_vertex.assign(static_cast<size_t>(mesh.raw().m_V.Count()), {});
  for (size_t f = 0; f < t.rings.size(); ++f)
    for (size_t k = 0; k < t.rings[f].size(); ++k) {
      t.edges.insert(Key(t.rings[f][k], t.rings[f][(k + 1) % t.rings[f].size()]));
      t.faces_at_vertex[static_cast<size_t>(t.rings[f][k])].push_back(static_cast<int>(f));
    }
  return t;
}

// Edges that belong to something "around" vertex v: without face stepping the edges that contain v, with it every edge of every face at v.
std::set<MeshEdgeKey> EdgesAround(const EdgeTopology& t, int v, bool face_step) {
  std::set<MeshEdgeKey> out;
  for (const MeshEdgeKey& e : t.edges)
    if (e.first == v || e.second == v) out.insert(e);
  if (face_step)
    for (int f : t.faces_at_vertex[static_cast<size_t>(v)]) {
      const Ring& r = t.rings[static_cast<size_t>(f)];
      for (size_t k = 0; k < r.size(); ++k) out.insert(Key(r[k], r[(k + 1) % r.size()]));
    }
  return out;
}

std::set<MeshEdgeKey> CheckedEdgeSet(const EdgeTopology& t, const std::vector<MeshEdgeKey>& selected, const char* fn) {
  std::set<MeshEdgeKey> out;
  for (const MeshEdgeKey& e : selected) {
    const MeshEdgeKey k = Key(e.first, e.second);
    if (!t.edges.count(k)) Bad(fn, "edge is not in the mesh");
    out.insert(k);
  }
  return out;
}

}  // namespace

std::vector<MeshEdgeKey> GrowEdgeSelection(const Mesh& mesh, const std::vector<MeshEdgeKey>& selected, bool face_step) {
  const EdgeTopology t = BuildEdgeTopology(mesh);
  std::set<MeshEdgeKey> out = CheckedEdgeSet(t, selected, "GrowEdgeSelection");
  const std::set<MeshEdgeKey> before = out;
  for (const MeshEdgeKey& e : before)
    for (int v : {e.first, e.second}) {
      const std::set<MeshEdgeKey> around = EdgesAround(t, v, face_step);
      out.insert(around.begin(), around.end());
    }
  return std::vector<MeshEdgeKey>(out.begin(), out.end());
}

std::vector<MeshEdgeKey> ShrinkEdgeSelection(const Mesh& mesh, const std::vector<MeshEdgeKey>& selected, bool face_step) {
  const EdgeTopology t = BuildEdgeTopology(mesh);
  const std::set<MeshEdgeKey> sel = CheckedEdgeSet(t, selected, "ShrinkEdgeSelection");
  std::vector<MeshEdgeKey> out;
  for (const MeshEdgeKey& e : sel) {
    bool keep = true;
    for (int v : {e.first, e.second})
      for (const MeshEdgeKey& around : EdgesAround(t, v, face_step))
        if (!sel.count(around)) keep = false;
    if (keep) out.push_back(e);
  }
  return out;
}

Mesh MergeVerticesByDistance(const Mesh& mesh, double distance, const std::vector<int>& selected, bool unselected) {
  if (!std::isfinite(distance) || distance < 0.0) Bad("MergeVerticesByDistance", "distance must be finite and not negative");
  CheckVertices(mesh, selected, "MergeVerticesByDistance");
  const ON_Mesh& src = mesh.raw();
  const int nv = src.m_V.Count();
  std::vector<char> takes_part(static_cast<size_t>(nv), selected.empty() ? 1 : 0);
  for (int v : selected) takes_part[static_cast<size_t>(v)] = 1;
  auto dist = [&](int a, int b) {
    const ON_3fPoint& p = src.m_V[a];
    const ON_3fPoint& q = src.m_V[b];
    const double dx = double(p.x) - double(q.x), dy = double(p.y) - double(q.y), dz = double(p.z) - double(q.z);
    return std::sqrt(dx * dx + dy * dy + dz * dz);
  };
  std::vector<int> target(static_cast<size_t>(nv));
  std::iota(target.begin(), target.end(), 0);
  std::vector<char> merged(static_cast<size_t>(nv), 0);
  if (unselected)
    for (int v = 0; v < nv; ++v) {
      if (!takes_part[static_cast<size_t>(v)]) continue;
      for (int u = 0; u < nv; ++u)
        if (!takes_part[static_cast<size_t>(u)] && dist(u, v) <= distance) {
          target[static_cast<size_t>(v)] = u;
          merged[static_cast<size_t>(v)] = 1;
          break;
        }
    }
  for (int v = 0; v < nv; ++v) {
    if (!takes_part[static_cast<size_t>(v)] || merged[static_cast<size_t>(v)]) continue;
    for (int w = v + 1; w < nv; ++w)
      if (takes_part[static_cast<size_t>(w)] && !merged[static_cast<size_t>(w)] && dist(v, w) <= distance) {
        target[static_cast<size_t>(w)] = v;
        merged[static_cast<size_t>(w)] = 1;
      }
  }
  // New faces: corners mapped to their survivors, repeated corners dropped (first occurrence kept).
  std::vector<Ring> faces;
  for (const Ring& ring : FaceRings(mesh)) {
    Ring r;
    for (int c : ring) {
      const int t = target[static_cast<size_t>(c)];
      if (r.empty() || r.back() != t) r.push_back(t);
    }
    while (r.size() > 1 && r.front() == r.back()) r.pop_back();
    // A corner that is still repeated (the merged vertices were not neighbours) would pinch the face to zero area: the face goes.
    if (r.size() >= 3 && std::set<int>(r.begin(), r.end()).size() == r.size()) faces.push_back(r);
  }
  Mesh out;
  ON_Mesh& m = out.raw();
  std::vector<int> remap(static_cast<size_t>(nv), -1);
  std::vector<char> used(static_cast<size_t>(nv), 0);
  for (const Ring& r : faces)
    for (int c : r) used[static_cast<size_t>(c)] = 1;
  for (int v = 0; v < nv; ++v)
    if (used[static_cast<size_t>(v)]) {
      remap[static_cast<size_t>(v)] = m.m_V.Count();
      m.m_V.Append(src.m_V[v]);
    }
  for (const Ring& r : faces) {
    if (r.size() == 3)
      AddFace(m, remap[static_cast<size_t>(r[0])], remap[static_cast<size_t>(r[1])], remap[static_cast<size_t>(r[2])], remap[static_cast<size_t>(r[2])]);
    else
      AddFace(m, remap[static_cast<size_t>(r[0])], remap[static_cast<size_t>(r[1])], remap[static_cast<size_t>(r[2])], remap[static_cast<size_t>(r[3])]);
  }
  return out;
}

}  // namespace dino8::kernel
