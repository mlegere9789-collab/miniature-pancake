#include "dino8/kernel/mesh_sq29.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <string>

namespace dino8::kernel {
namespace {

struct V3 {
  double x = 0, y = 0, z = 0;
};
V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
V3 operator*(V3 a, double s) { return {a.x * s, a.y * s, a.z * s}; }
double Dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
V3 Cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
double Len(V3 a) { return std::sqrt(Dot(a, a)); }
V3 Unit(V3 a) {
  const double l = Len(a);
  return l > 0.0 ? a * (1.0 / l) : V3{};
}
Vector3d ToVec(V3 a) { return Vector3d(a.x, a.y, a.z); }
V3 FromVec(const Vector3d& a) { return {a.x, a.y, a.z}; }

// The faces as corner lists and the vertex positions in double precision.
struct Soup {
  std::vector<V3> p;
  std::vector<std::vector<int>> f;
};

Soup ToSoup(const Mesh& mesh) {
  Soup s;
  const ON_Mesh& r = mesh.raw();
  for (int i = 0; i < r.m_V.Count(); ++i) s.p.push_back({r.m_V[i].x, r.m_V[i].y, r.m_V[i].z});
  for (int i = 0; i < r.m_F.Count(); ++i) {
    const ON_MeshFace& face = r.m_F[i];
    if (face.IsQuad())
      s.f.push_back({face.vi[0], face.vi[1], face.vi[2], face.vi[3]});
    else
      s.f.push_back({face.vi[0], face.vi[1], face.vi[2]});
  }
  return s;
}

Mesh FromSoup(const Soup& s) {
  Mesh m;
  for (const V3& q : s.p)
    m.raw().m_V.Append(ON_3fPoint(static_cast<float>(q.x), static_cast<float>(q.y), static_cast<float>(q.z)));
  for (const auto& c : s.f) {
    ON_MeshFace face;
    face.vi[0] = c[0];
    face.vi[1] = c[1];
    face.vi[2] = c[2];
    face.vi[3] = c.size() > 3 ? c[3] : c[2];
    m.raw().m_F.Append(face);
  }
  return m;
}

// Vector area of a polygon: half the sum of the cross products of consecutive corner positions.
V3 VectorArea(const Soup& s, const std::vector<int>& c) {
  V3 sum;
  for (size_t k = 0; k < c.size(); ++k) {
    const V3 a = s.p[static_cast<size_t>(c[k])], b = s.p[static_cast<size_t>(c[(k + 1) % c.size()])];
    sum = sum + Cross(a, b);
  }
  return sum * 0.5;
}

double CornerAngle(const Soup& s, const std::vector<int>& c, size_t k) {
  const size_t n = c.size();
  const V3 here = s.p[static_cast<size_t>(c[k])];
  const V3 a = s.p[static_cast<size_t>(c[(k + n - 1) % n])] - here, b = s.p[static_cast<size_t>(c[(k + 1) % n])] - here;
  return std::atan2(Len(Cross(a, b)), Dot(a, b));
}

void CheckFaceIds(const Soup& s, const std::vector<int>& faces, const char* who) {
  for (int f : faces)
    if (f < 0 || f >= static_cast<int>(s.f.size())) throw std::invalid_argument(std::string("dino8::kernel::") + who + ": face index out of range");
}

void CheckVertexIds(const Soup& s, const std::vector<int>& vertices, const char* who) {
  for (int v : vertices)
    if (v < 0 || v >= static_cast<int>(s.p.size())) throw std::invalid_argument(std::string("dino8::kernel::") + who + ": vertex index out of range");
}

void CheckCorners(const Soup& s, const CornerNormals& cn, const char* who) {
  bool ok = cn.size() == s.f.size();
  for (size_t i = 0; ok && i < s.f.size(); ++i) ok = cn[i].size() == s.f[i].size();
  if (!ok) throw std::invalid_argument(std::string("dino8::kernel::") + who + ": corner normals do not match the mesh");
}

double Weight(const Soup& s, const std::vector<int>& c, size_t k, NormalWeight w) {
  switch (w) {
    case NormalWeight::Area: return Len(VectorArea(s, c));
    case NormalWeight::Angle: return CornerAngle(s, c, k);
    default: return 1.0;
  }
}

V3 FaceUnitNormal(const Soup& s, const std::vector<int>& c) { return Unit(VectorArea(s, c)); }

// Normalised weighted sum of the unit normals of the faces at `vertex` (restricted to smooth faces when `smooth` is given).
// `ok` is false when the sum is zero.
V3 VertexNormal(const Soup& s, int vertex, NormalWeight w, const std::vector<bool>* smooth, bool& ok) {
  V3 sum;
  for (size_t i = 0; i < s.f.size(); ++i) {
    if (smooth != nullptr && !(*smooth)[i]) continue;
    for (size_t k = 0; k < s.f[i].size(); ++k)
      if (s.f[i][k] == vertex) sum = sum + FaceUnitNormal(s, s.f[i]) * Weight(s, s.f[i], k, w);
  }
  const double l = Len(sum);
  ok = l > 0.0;
  return ok ? sum * (1.0 / l) : V3{};
}

}  // namespace

std::vector<bool> ShadeFlatFaces(const Mesh& mesh, const std::vector<bool>& face_smooth, const std::vector<int>& faces) {
  const Soup s = ToSoup(mesh);
  if (face_smooth.size() != s.f.size()) throw std::invalid_argument("dino8::kernel::ShadeFlatFaces: one flag per face is needed");
  CheckFaceIds(s, faces, "ShadeFlatFaces");
  std::vector<bool> out = face_smooth;
  for (int f : faces) out[static_cast<size_t>(f)] = false;
  return out;
}

std::vector<bool> ShadeFlatAllFaces(const Mesh& mesh) { return std::vector<bool>(static_cast<size_t>(mesh.FaceCount()), false); }

CornerNormals ShadedCornerNormals(const Mesh& mesh, const std::vector<bool>& face_smooth, NormalWeight weight) {
  const Soup s = ToSoup(mesh);
  if (face_smooth.size() != s.f.size()) throw std::invalid_argument("dino8::kernel::ShadedCornerNormals: one flag per face is needed");
  CornerNormals out(s.f.size());
  for (size_t i = 0; i < s.f.size(); ++i) {
    const V3 own = FaceUnitNormal(s, s.f[i]);
    for (size_t k = 0; k < s.f[i].size(); ++k) {
      V3 n = own;
      if (face_smooth[i]) {
        bool ok = false;
        const V3 avg = VertexNormal(s, s.f[i][k], weight, &face_smooth, ok);
        if (ok) n = avg;
      }
      out[i].push_back(ToVec(n));
    }
  }
  return out;
}

CornerNormals SplitNormals(const Mesh& mesh, const CornerNormals& current, const std::vector<int>& faces) {
  const Soup s = ToSoup(mesh);
  CheckCorners(s, current, "SplitNormals");
  CheckFaceIds(s, faces, "SplitNormals");
  CornerNormals out = current;
  for (int f : faces) {
    const V3 n = FaceUnitNormal(s, s.f[static_cast<size_t>(f)]);
    for (Vector3d& c : out[static_cast<size_t>(f)]) c = ToVec(n);
  }
  return out;
}

CornerNormals AverageNormals(const Mesh& mesh, const CornerNormals& current, const std::vector<int>& vertices, NormalWeight weight) {
  const Soup s = ToSoup(mesh);
  CheckCorners(s, current, "AverageNormals");
  CheckVertexIds(s, vertices, "AverageNormals");
  const std::set<int> wanted(vertices.begin(), vertices.end());
  CornerNormals out = current;
  for (int v : wanted) {
    bool ok = false;
    const V3 avg = VertexNormal(s, v, weight, nullptr, ok);
    if (!ok) continue;
    for (size_t i = 0; i < s.f.size(); ++i)
      for (size_t k = 0; k < s.f[i].size(); ++k)
        if (s.f[i][k] == v) out[i][k] = ToVec(avg);
  }
  return out;
}

CornerNormals MergeNormals(const Mesh& mesh, const CornerNormals& current, const std::vector<int>& vertices) {
  const Soup s = ToSoup(mesh);
  CheckCorners(s, current, "MergeNormals");
  CheckVertexIds(s, vertices, "MergeNormals");
  const std::set<int> wanted(vertices.begin(), vertices.end());
  CornerNormals out = current;
  for (int v : wanted) {
    V3 sum;
    for (size_t i = 0; i < s.f.size(); ++i)
      for (size_t k = 0; k < s.f[i].size(); ++k)
        if (s.f[i][k] == v) sum = sum + FromVec(current[i][k]);
    const double l = Len(sum);
    if (!(l > 0.0)) continue;
    const V3 n = sum * (1.0 / l);
    for (size_t i = 0; i < s.f.size(); ++i)
      for (size_t k = 0; k < s.f[i].size(); ++k)
        if (s.f[i][k] == v) out[i][k] = ToVec(n);
  }
  return out;
}

std::vector<Vector3d> SmoothNormalVectors(const Mesh& mesh, const std::vector<Vector3d>& vertex_normals, double factor, int repeat) {
  const Soup s = ToSoup(mesh);
  if (!(factor >= 0.0 && factor <= 1.0)) throw std::invalid_argument("dino8::kernel::SmoothNormalVectors: factor must lie in [0, 1]");
  if (repeat < 0) throw std::invalid_argument("dino8::kernel::SmoothNormalVectors: repeat must be >= 0");
  if (vertex_normals.size() != s.p.size()) throw std::invalid_argument("dino8::kernel::SmoothNormalVectors: one normal per vertex is needed");
  for (const Vector3d& n : vertex_normals)
    if (!std::isfinite(n.x) || !std::isfinite(n.y) || !std::isfinite(n.z))
      throw std::invalid_argument("dino8::kernel::SmoothNormalVectors: normals must be finite");
  std::vector<std::set<int>> nb(s.p.size());
  for (const auto& c : s.f)
    for (size_t k = 0; k < c.size(); ++k) {
      const int a = c[k], b = c[(k + 1) % c.size()];
      if (a == b) continue;
      nb[static_cast<size_t>(a)].insert(b);
      nb[static_cast<size_t>(b)].insert(a);
    }
  std::vector<V3> cur;
  for (const Vector3d& n : vertex_normals) cur.push_back(FromVec(n));
  for (int round = 0; round < repeat; ++round) {
    std::vector<V3> next = cur;
    for (size_t v = 0; v < cur.size(); ++v) {
      if (nb[v].empty()) continue;
      V3 mean;
      for (int w : nb[v]) mean = mean + cur[static_cast<size_t>(w)];
      mean = mean * (1.0 / static_cast<double>(nb[v].size()));
      const V3 blended = cur[v] * (1.0 - factor) + mean * factor;
      const double l = Len(blended);
      if (l > 0.0) next[v] = blended * (1.0 / l);
    }
    cur = next;
  }
  std::vector<Vector3d> out;
  for (const V3& n : cur) out.push_back(ToVec(n));
  return out;
}

namespace {

// An edge crossed by the ring, directed from the end on the start side (p) to the other end (q).
struct Crossing {
  int p = -1, q = -1;
};
// One ring face with the two crossing edges it is entered and left through (both directed from the start side).
struct RingFace {
  int face = -1;
  Crossing in, out;
};

std::pair<int, int> Key(int a, int b) { return {std::min(a, b), std::max(a, b)}; }

// The edge of quad `c` opposite to the crossing `e`, directed the same way (start side first).
Crossing Across(const std::vector<int>& c, const Crossing& e) {
  for (int i = 0; i < 4; ++i) {
    if (c[static_cast<size_t>(i)] != e.p) continue;
    if (c[static_cast<size_t>((i + 1) % 4)] == e.q) return {c[static_cast<size_t>((i + 3) % 4)], c[static_cast<size_t>((i + 2) % 4)]};
    if (c[static_cast<size_t>((i + 3) % 4)] == e.q) return {c[static_cast<size_t>((i + 1) % 4)], c[static_cast<size_t>((i + 2) % 4)]};
  }
  throw std::invalid_argument("dino8::kernel::RingCut: a ring face does not contain its crossing edge");
}

Mesh RingCut(const Mesh& mesh, MeshEdgeKey start_edge, const std::vector<double>& fractions) {
  const Soup s = ToSoup(mesh);
  std::map<std::pair<int, int>, std::vector<int>> edge_faces;
  for (size_t i = 0; i < s.f.size(); ++i) {
    const auto& c = s.f[i];
    for (size_t k = 0; k < c.size(); ++k) edge_faces[Key(c[k], c[(k + 1) % c.size()])].push_back(static_cast<int>(i));
  }
  const auto start_it = edge_faces.find(Key(start_edge.first, start_edge.second));
  if (start_it == edge_faces.end())
    throw std::invalid_argument("dino8::kernel::RingCut: the start edge is not an edge of the mesh");
  const Crossing start{start_edge.first, start_edge.second};
  std::set<int> seen;
  std::vector<RingFace> ring;
  // Walk from the start edge through its face `first_face` until the ring closes or ends on a boundary edge.
  auto walk = [&](int first_face) {
    Crossing cur = start;
    int face = first_face;
    for (;;) {
      if (s.f[static_cast<size_t>(face)].size() != 4) throw std::invalid_argument("dino8::kernel::RingCut: the ring meets a triangle");
      if (!seen.insert(face).second) throw std::invalid_argument("dino8::kernel::RingCut: the ring revisits a face");
      const Crossing next = Across(s.f[static_cast<size_t>(face)], cur);
      ring.push_back({face, cur, next});
      if (Key(next.p, next.q) == Key(start.p, start.q)) {
        if (next.p != start.p) throw std::invalid_argument("dino8::kernel::RingCut: the ring closes with a twist");
        return;
      }
      const std::vector<int>& around = edge_faces[Key(next.p, next.q)];
      if (around.size() > 2) throw std::invalid_argument("dino8::kernel::RingCut: an edge of the ring has more than two faces");
      if (around.size() == 1) return;
      face = around[0] == face ? around[1] : around[0];
      cur = next;
    }
  };
  if (start_it->second.size() > 2) throw std::invalid_argument("dino8::kernel::RingCut: the start edge has more than two faces");
  walk(start_it->second[0]);
  if (start_it->second.size() == 2 && seen.count(start_it->second[1]) == 0) walk(start_it->second[1]);

  // New vertices on every crossed edge, in order from the start side.
  Soup out = s;
  std::map<std::pair<int, int>, std::vector<int>> levels;  // keyed by the directed (p, q); value: ids from p to q inclusive
  auto cut_edge = [&](const Crossing& e) -> const std::vector<int>& {
    const std::pair<int, int> dir{e.p, e.q};
    auto it = levels.find(dir);
    if (it != levels.end()) return it->second;
    std::vector<int> ids{e.p};
    for (double t : fractions) {
      out.p.push_back(s.p[static_cast<size_t>(e.p)] + (s.p[static_cast<size_t>(e.q)] - s.p[static_cast<size_t>(e.p)]) * t);
      ids.push_back(static_cast<int>(out.p.size()) - 1);
    }
    ids.push_back(e.q);
    return levels.emplace(dir, ids).first->second;
  };
  std::map<int, std::vector<std::vector<int>>> replaced;
  for (const RingFace& rf : ring) {
    const std::vector<int> a = cut_edge(rf.in), b = cut_edge(rf.out);
    const std::vector<int>& c = s.f[static_cast<size_t>(rf.face)];
    bool forward = false;
    for (int i = 0; i < 4; ++i)
      if (c[static_cast<size_t>(i)] == rf.in.p && c[static_cast<size_t>((i + 1) % 4)] == rf.in.q) forward = true;
    std::vector<std::vector<int>> pieces;
    for (size_t k = 0; k + 1 < a.size(); ++k) {
      if (forward)
        pieces.push_back({a[k], a[k + 1], b[k + 1], b[k]});
      else
        pieces.push_back({a[k + 1], a[k], b[k], b[k + 1]});
    }
    replaced[rf.face] = pieces;
  }
  out.f.clear();
  for (size_t i = 0; i < s.f.size(); ++i) {
    const auto it = replaced.find(static_cast<int>(i));
    if (it == replaced.end())
      out.f.push_back(s.f[i]);
    else
      for (const auto& piece : it->second) out.f.push_back(piece);
  }
  return FromSoup(out);
}

}  // namespace

Mesh SubdivideEdgeRing(const Mesh& mesh, MeshEdgeKey start_edge, int cuts) {
  if (cuts < 1) throw std::invalid_argument("dino8::kernel::SubdivideEdgeRing: cuts must be >= 1");
  std::vector<double> fractions;
  for (int k = 1; k <= cuts; ++k) fractions.push_back(static_cast<double>(k) / static_cast<double>(cuts + 1));
  return RingCut(mesh, start_edge, fractions);
}

Mesh LoopCutAt(const Mesh& mesh, MeshEdgeKey start_edge, double fraction) {
  if (!(fraction > 0.0 && fraction < 1.0)) throw std::invalid_argument("dino8::kernel::LoopCutAt: fraction must lie in (0, 1)");
  return RingCut(mesh, start_edge, {fraction});
}

Mesh SplitConcaveFaces(const Mesh& mesh, const std::vector<int>& faces, double tolerance) {
  if (!std::isfinite(tolerance) || tolerance < 0.0) throw std::invalid_argument("dino8::kernel::SplitConcaveFaces: tolerance must be finite and >= 0");
  Soup s = ToSoup(mesh);
  CheckFaceIds(s, faces, "SplitConcaveFaces");
  const std::set<int> wanted(faces.begin(), faces.end());
  std::vector<std::vector<int>> out;
  for (size_t i = 0; i < s.f.size(); ++i) {
    const std::vector<int>& c = s.f[i];
    int reflex = -1;
    if (wanted.count(static_cast<int>(i)) != 0 && c.size() == 4) {
      const V3 normal = FaceUnitNormal(s, c);
      for (size_t k = 0; k < 4 && reflex < 0; ++k) {
        const V3 e1 = s.p[static_cast<size_t>(c[k])] - s.p[static_cast<size_t>(c[(k + 3) % 4])];
        const V3 e2 = s.p[static_cast<size_t>(c[(k + 1) % 4])] - s.p[static_cast<size_t>(c[k])];
        // the sine of the turn is below -tolerance (compared without dividing, so a zero-length edge never counts as a turn)
        if (Dot(Cross(e1, e2), normal) < -tolerance * Len(e1) * Len(e2)) reflex = static_cast<int>(k);
      }
    }
    if (reflex < 0) {
      out.push_back(c);
    } else {
      const size_t r = static_cast<size_t>(reflex);
      out.push_back({c[r], c[(r + 1) % 4], c[(r + 2) % 4]});
      out.push_back({c[r], c[(r + 2) % 4], c[(r + 3) % 4]});
    }
  }
  s.f = out;
  return FromSoup(s);
}

Mesh SplitNonPlanarFaces(const Mesh& mesh, const std::vector<int>& faces, double limit_degrees) {
  if (!std::isfinite(limit_degrees) || limit_degrees < 0.0 || limit_degrees > 180.0)
    throw std::invalid_argument("dino8::kernel::SplitNonPlanarFaces: the limit must lie in [0, 180] degrees");
  Soup s = ToSoup(mesh);
  CheckFaceIds(s, faces, "SplitNonPlanarFaces");
  const std::set<int> wanted(faces.begin(), faces.end());
  const double pi = 3.14159265358979323846;
  std::vector<std::vector<int>> out;
  for (size_t i = 0; i < s.f.size(); ++i) {
    const std::vector<int>& c = s.f[i];
    bool split = false;
    if (wanted.count(static_cast<int>(i)) != 0 && c.size() == 4) {
      const V3 p0 = s.p[static_cast<size_t>(c[0])], p1 = s.p[static_cast<size_t>(c[1])], p2 = s.p[static_cast<size_t>(c[2])],
               p3 = s.p[static_cast<size_t>(c[3])];
      const V3 n1 = Unit(Cross(p1 - p0, p2 - p0)), n2 = Unit(Cross(p2 - p0, p3 - p0));
      // a zero normal (collinear corners) gives angle 0, which never exceeds a limit of 0 or more
      split = std::atan2(Len(Cross(n1, n2)), Dot(n1, n2)) * 180.0 / pi > limit_degrees;
    }
    if (split) {
      out.push_back({c[0], c[1], c[2]});
      out.push_back({c[0], c[2], c[3]});
    } else {
      out.push_back(c);
    }
  }
  s.f = out;
  return FromSoup(s);
}

Mesh RelaxEdgeLoop(const Mesh& mesh, const std::vector<int>& loop, bool closed, double factor) {
  Soup s = ToSoup(mesh);
  if (!(factor >= 0.0 && factor <= 1.0)) throw std::invalid_argument("dino8::kernel::RelaxEdgeLoop: factor must lie in [0, 1]");
  const size_t n = loop.size();
  if (n < (closed ? 3u : 2u)) throw std::invalid_argument("dino8::kernel::RelaxEdgeLoop: too few vertices in the loop");
  CheckVertexIds(s, loop, "RelaxEdgeLoop");
  if (std::set<int>(loop.begin(), loop.end()).size() != n) throw std::invalid_argument("dino8::kernel::RelaxEdgeLoop: a vertex is repeated in the loop");
  std::vector<V3> pts;
  for (int v : loop) pts.push_back(s.p[static_cast<size_t>(v)]);
  if (closed) pts.push_back(pts[0]);
  std::vector<double> arc(pts.size(), 0.0);
  for (size_t i = 1; i < pts.size(); ++i) arc[i] = arc[i - 1] + Len(pts[i] - pts[i - 1]);
  const double total = arc.back();
  if (!(total > 0.0)) throw std::invalid_argument("dino8::kernel::RelaxEdgeLoop: the loop has zero length");
  const size_t spans = closed ? n : n - 1;
  for (size_t i = 1; i < (closed ? n : n - 1); ++i) {
    const double target = total * static_cast<double>(i) / static_cast<double>(spans);
    size_t seg = 1;
    // 0 < target < total, so the segment found has arc[seg - 1] < target <= arc[seg] and a positive length
    while (arc[seg] < target) ++seg;
    const double t = (target - arc[seg - 1]) / (arc[seg] - arc[seg - 1]);
    const V3 goal = pts[seg - 1] + (pts[seg] - pts[seg - 1]) * t;
    V3& cur = s.p[static_cast<size_t>(loop[i])];
    cur = cur + (goal - cur) * factor;
  }
  return FromSoup(s);
}

namespace {

void CheckValues(const Soup& s, const CornerValues& v, const std::vector<int>& faces, const char* who) {
  bool ok = v.size() == s.f.size();
  for (size_t i = 0; ok && i < s.f.size(); ++i) ok = v[i].size() == s.f[i].size();
  if (!ok) throw std::invalid_argument(std::string("dino8::kernel::") + who + ": corner values do not match the mesh");
  CheckFaceIds(s, faces, who);
}

}  // namespace

CornerValues ReverseCornerValues(const Mesh& mesh, const CornerValues& values, const std::vector<int>& faces) {
  const Soup s = ToSoup(mesh);
  CheckValues(s, values, faces, "ReverseCornerValues");
  CornerValues out = values;
  for (int f : std::set<int>(faces.begin(), faces.end())) std::reverse(out[static_cast<size_t>(f)].begin(), out[static_cast<size_t>(f)].end());
  return out;
}

CornerValues RotateCornerValues(const Mesh& mesh, const CornerValues& values, const std::vector<int>& faces, int steps) {
  const Soup s = ToSoup(mesh);
  CheckValues(s, values, faces, "RotateCornerValues");
  CornerValues out = values;
  for (int f : std::set<int>(faces.begin(), faces.end())) {
    const std::vector<std::vector<double>>& old = values[static_cast<size_t>(f)];
    const long long n = static_cast<long long>(old.size());
    for (long long k = 0; k < n; ++k) out[static_cast<size_t>(f)][static_cast<size_t>(k)] = old[static_cast<size_t>((((k + steps) % n) + n) % n)];
  }
  return out;
}

}  // namespace dino8::kernel
