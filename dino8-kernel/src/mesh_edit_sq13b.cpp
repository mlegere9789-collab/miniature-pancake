#include "dino8/kernel/mesh_edit_sq13b.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <stdexcept>
#include <string>

namespace dino8::kernel {
namespace {

[[noreturn]] void Bad(const char* fn, const char* why) {
  throw std::invalid_argument(std::string("dino8::kernel::") + fn + ": " + why);
}

void CheckMirrorArgs(int axis, double threshold, const char* fn) {
  if (axis < 0 || axis > 2) Bad(fn, "axis must be 0, 1 or 2");
  if (!std::isfinite(threshold) || threshold < 0.0) Bad(fn, "threshold must be finite and not negative");
}

std::vector<std::vector<int>> Rings(const Mesh& mesh) {
  std::vector<std::vector<int>> rings;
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

// The counterpart vertex of every vertex (-1 when there is none).
std::vector<int> Counterparts(const Mesh& mesh, int axis, double threshold) {
  const int nv = mesh.raw().m_V.Count();
  std::vector<int> out(static_cast<size_t>(nv), -1);
  for (int v = 0; v < nv; ++v) {
    const std::vector<int> m = MirroredVertices(mesh, {v}, axis, threshold, false);
    if (!m.empty()) out[static_cast<size_t>(v)] = m[0];
  }
  return out;
}

void AddFace(ON_Mesh& m, const std::vector<int>& r) {
  ON_MeshFace f;
  f.vi[0] = r[0];
  f.vi[1] = r[1];
  f.vi[2] = r[2];
  f.vi[3] = r.size() == 4 ? r[3] : r[2];
  m.m_F.Append(f);
}

}  // namespace

std::vector<MeshEdgeKey> MirroredEdges(const Mesh& mesh, const std::vector<MeshEdgeKey>& selected, int axis, double threshold, bool extend) {
  CheckMirrorArgs(axis, threshold, "MirroredEdges");
  std::set<MeshEdgeKey> edges;
  for (const auto& ring : Rings(mesh))
    for (size_t k = 0; k < ring.size(); ++k) edges.insert(Key(ring[k], ring[(k + 1) % ring.size()]));
  const std::vector<int> counter = Counterparts(mesh, axis, threshold);
  std::set<MeshEdgeKey> out;
  for (const MeshEdgeKey& e : selected) {
    const MeshEdgeKey k = Key(e.first, e.second);
    if (!edges.count(k)) Bad("MirroredEdges", "edge is not in the mesh");
    if (extend) out.insert(k);
    const int a = counter[static_cast<size_t>(k.first)], b = counter[static_cast<size_t>(k.second)];
    if (a >= 0 && b >= 0 && edges.count(Key(a, b))) out.insert(Key(a, b));
  }
  return std::vector<MeshEdgeKey>(out.begin(), out.end());
}

std::vector<int> MirroredFaces(const Mesh& mesh, const std::vector<int>& selected, int axis, double threshold, bool extend) {
  CheckMirrorArgs(axis, threshold, "MirroredFaces");
  const std::vector<std::vector<int>> rings = Rings(mesh);
  std::map<std::vector<int>, int> by_corners;
  for (size_t f = 0; f < rings.size(); ++f) {
    std::vector<int> key = rings[f];
    std::sort(key.begin(), key.end());
    by_corners.emplace(key, static_cast<int>(f));
  }
  const std::vector<int> counter = Counterparts(mesh, axis, threshold);
  std::set<int> out;
  for (int f : selected) {
    if (f < 0 || f >= static_cast<int>(rings.size())) Bad("MirroredFaces", "face index out of range");
    if (extend) out.insert(f);
    std::vector<int> key;
    bool all = true;
    for (int v : rings[static_cast<size_t>(f)]) {
      const int c = counter[static_cast<size_t>(v)];
      if (c < 0) all = false;
      key.push_back(c);
    }
    if (!all) continue;
    std::sort(key.begin(), key.end());
    const auto it = by_corners.find(key);
    if (it != by_corners.end()) out.insert(it->second);
  }
  return std::vector<int>(out.begin(), out.end());
}

Mesh SymmetrizeMesh(const Mesh& mesh, int axis, bool from_positive, double threshold) {
  CheckMirrorArgs(axis, threshold, "SymmetrizeMesh");
  const ON_Mesh& src = mesh.raw();
  const int nv = src.m_V.Count();
  const double sign = from_positive ? 1.0 : -1.0;
  const auto coord = [&](int v) {
    const ON_3fPoint& p = src.m_V[v];
    return axis == 0 ? double(p.x) : axis == 1 ? double(p.y) : double(p.z);
  };
  const auto on_plane = [&](int v) { return std::abs(coord(v)) <= threshold; };
  const auto on_source = [&](int v) { return sign * coord(v) >= -threshold; };
  std::vector<std::vector<int>> kept;
  for (const auto& ring : Rings(mesh)) {
    bool all_source = true, all_plane = true;
    for (int v : ring) {
      all_source = all_source && on_source(v);
      all_plane = all_plane && on_plane(v);
    }
    if (all_source && !all_plane) kept.push_back(ring);
  }
  std::vector<char> used(static_cast<size_t>(nv), 0);
  for (const auto& ring : kept)
    for (int v : ring) used[static_cast<size_t>(v)] = 1;
  Mesh out;
  ON_Mesh& m = out.raw();
  std::vector<int> id(static_cast<size_t>(nv), -1), mirror(static_cast<size_t>(nv), -1);
  for (int v = 0; v < nv; ++v) {
    if (!used[static_cast<size_t>(v)]) continue;
    ON_3fPoint p = src.m_V[v];
    if (on_plane(v)) {
      if (axis == 0) p.x = 0.0f;
      if (axis == 1) p.y = 0.0f;
      if (axis == 2) p.z = 0.0f;
    }
    id[static_cast<size_t>(v)] = m.m_V.Count();
    m.m_V.Append(p);
    if (on_plane(v)) mirror[static_cast<size_t>(v)] = id[static_cast<size_t>(v)];
  }
  for (int v = 0; v < nv; ++v) {
    if (!used[static_cast<size_t>(v)] || on_plane(v)) continue;
    ON_3fPoint p = src.m_V[v];
    if (axis == 0) p.x = -p.x;
    if (axis == 1) p.y = -p.y;
    if (axis == 2) p.z = -p.z;
    mirror[static_cast<size_t>(v)] = m.m_V.Count();
    m.m_V.Append(p);
  }
  for (const auto& ring : kept) {
    std::vector<int> r;
    for (int v : ring) r.push_back(id[static_cast<size_t>(v)]);
    AddFace(m, r);
  }
  for (const auto& ring : kept) {
    std::vector<int> r;
    for (auto it = ring.rbegin(); it != ring.rend(); ++it) r.push_back(mirror[static_cast<size_t>(*it)]);
    AddFace(m, r);
  }
  return out;
}

std::vector<MeshEdgeKey> RegionBoundaryEdges(const Mesh& mesh, const std::vector<int>& selected_faces) {
  const std::vector<std::vector<int>> rings = Rings(mesh);
  std::vector<char> chosen(rings.size(), 0);
  for (int f : selected_faces) {
    if (f < 0 || f >= static_cast<int>(rings.size())) Bad("RegionBoundaryEdges", "face index out of range");
    chosen[static_cast<size_t>(f)] = 1;
  }
  std::map<MeshEdgeKey, std::pair<int, int>> use;  // edge -> (faces, selected faces)
  for (size_t f = 0; f < rings.size(); ++f)
    for (size_t k = 0; k < rings[f].size(); ++k) {
      std::pair<int, int>& u = use[Key(rings[f][k], rings[f][(k + 1) % rings[f].size()])];
      ++u.first;
      if (chosen[f]) ++u.second;
    }
  std::vector<MeshEdgeKey> out;
  for (const auto& e : use)
    if (e.second.second >= 1 && (e.second.first == 1 || e.second.second < e.second.first)) out.push_back(e.first);
  return out;
}

Mesh MakeUvSphereMesh(int segments, int rings, double radius) {
  if (segments < 3 || rings < 2) Bad("MakeUvSphereMesh", "at least 3 segments and 2 rings");
  if (!std::isfinite(radius) || !(radius > 0.0)) Bad("MakeUvSphereMesh", "radius must be finite and positive");
  Mesh out;
  ON_Mesh& m = out.raw();
  const auto point = [&](double x, double y, double z) { m.m_V.Append(ON_3fPoint(static_cast<float>(x), static_cast<float>(y), static_cast<float>(z))); };
  point(0, 0, radius);
  for (int k = 1; k < rings; ++k) {
    const double theta = ON_PI * k / rings;
    for (int i = 0; i < segments; ++i) {
      const double phi = 2.0 * ON_PI * i / segments;
      point(radius * std::sin(theta) * std::cos(phi), radius * std::sin(theta) * std::sin(phi), radius * std::cos(theta));
    }
  }
  point(0, 0, -radius);
  const int south = m.m_V.Count() - 1;
  const auto ring_id = [&](int k, int i) { return 1 + (k - 1) * segments + (i % segments); };
  for (int i = 0; i < segments; ++i) AddFace(m, {0, ring_id(1, i), ring_id(1, i + 1)});
  for (int k = 1; k + 1 < rings; ++k)
    for (int i = 0; i < segments; ++i) AddFace(m, {ring_id(k, i), ring_id(k + 1, i), ring_id(k + 1, i + 1), ring_id(k, i + 1)});
  for (int i = 0; i < segments; ++i) AddFace(m, {south, ring_id(rings - 1, i + 1), ring_id(rings - 1, i)});
  return out;
}

MeshEdgeRing EdgeRingThrough(const Mesh& mesh, int a, int b) {
  const std::vector<std::vector<int>> rings = Rings(mesh);
  std::map<MeshEdgeKey, std::vector<int>> faces_of;
  for (size_t f = 0; f < rings.size(); ++f)
    for (size_t k = 0; k < rings[f].size(); ++k) faces_of[Key(rings[f][k], rings[f][(k + 1) % rings[f].size()])].push_back(static_cast<int>(f));
  const MeshEdgeKey start = Key(a, b);
  if (!faces_of.count(start)) Bad("EdgeRingThrough", "edge is not in the mesh");
  // The edge of quad f opposite the edge `e` (which must be one of its edges).
  const auto opposite = [&](int f, const MeshEdgeKey& e) {
    const std::vector<int>& r = rings[static_cast<size_t>(f)];
    for (size_t k = 0; k < 4; ++k)
      if (Key(r[k], r[(k + 1) % 4]) == e) return Key(r[(k + 2) % 4], r[(k + 3) % 4]);
    return e;
  };
  MeshEdgeRing out;
  std::set<MeshEdgeKey> seen{start};
  // Walk away from the start edge across each of its faces in turn.
  for (int first : faces_of[start]) {
    int f = first;
    MeshEdgeKey e = start;
    while (true) {
      if (rings[static_cast<size_t>(f)].size() != 4) break;
      const MeshEdgeKey next = opposite(f, e);
      if (next == start) {
        out.closed = true;
        break;
      }
      if (!seen.insert(next).second) break;
      const std::vector<int>& fl = faces_of[next];
      if (fl.size() != 2) break;
      f = fl[0] == f ? fl[1] : fl[0];
      e = next;
    }
  }
  out.edges.assign(seen.begin(), seen.end());
  return out;
}

}  // namespace dino8::kernel

