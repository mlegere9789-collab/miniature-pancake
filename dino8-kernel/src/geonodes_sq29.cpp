#include "dino8/kernel/geonodes_sq29.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <numeric>
#include <set>
#include <stdexcept>
#include <utility>

namespace dino8::kernel::geonodes {
namespace {

constexpr double kPi = 3.14159265358979323846;

V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
V3 operator*(V3 a, double s) { return {a.x * s, a.y * s, a.z * s}; }
double Dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
V3 Cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
double Len(V3 a) { return std::sqrt(Dot(a, a)); }
V3 Unit(V3 a) {
  const double l = Len(a);
  // divided, not multiplied by a reciprocal, so a and -a give exactly opposite vectors even where the compiler fuses a multiply with the add that follows
  return l > 0.0 ? V3{a.x / l, a.y / l, a.z / l} : V3{};
}

void CheckMesh(const Mesh& m) {
  const int nv = static_cast<int>(m.v.size());
  for (const auto& f : m.f) {
    if (f.size() < 3) throw std::invalid_argument("a face needs at least 3 corners");
    for (int i : f)
      if (i < 0 || i >= nv) throw std::invalid_argument("face corner index out of range");
  }
}

// The unnormalised area vector of a face (Newell's sum): its direction is the face normal, its length twice the area of a planar face.
V3 FaceVector(const Mesh& m, const std::vector<int>& f) {
  V3 n;
  for (std::size_t k = 0; k < f.size(); ++k) {
    const V3 a = m.v[static_cast<std::size_t>(f[k])], b = m.v[static_cast<std::size_t>(f[(k + 1) % f.size()])];
    n.x += (a.y - b.y) * (a.z + b.z);
    n.y += (a.z - b.z) * (a.x + b.x);
    n.z += (a.x - b.x) * (a.y + b.y);
  }
  return n;
}

std::pair<int, int> Key(int a, int b) { return {std::min(a, b), std::max(a, b)}; }

// Edge key -> edge number, in the order of MeshEdges.
std::map<std::pair<int, int>, int> EdgeNumbers(const std::vector<Edge>& edges) {
  std::map<std::pair<int, int>, int> num;
  for (std::size_t i = 0; i < edges.size(); ++i) num[Key(edges[i].a, edges[i].b)] = static_cast<int>(i);
  return num;
}

void CheckMask(const std::vector<char>& mask, std::size_t n, bool allow_empty) {
  if (mask.empty() && allow_empty) return;
  if (mask.size() != n) throw std::invalid_argument("mask size does not match the element count");
}
bool Picked(const std::vector<char>& mask, std::size_t i) { return mask.empty() || mask[i] != 0; }

long long WrapIndex(long long i, long long n) { return ((i % n) + n) % n; }

Mat4 Identity() {
  Mat4 m{};
  m[0] = m[5] = m[10] = m[15] = 1.0;
  return m;
}
Mat4 Mul(const Mat4& a, const Mat4& b) {
  Mat4 r{};
  for (int i = 0; i < 4; ++i)
    for (int j = 0; j < 4; ++j) {
      double s = 0;
      for (int k = 0; k < 4; ++k) s += a.at(static_cast<std::size_t>(i * 4 + k)) * b.at(static_cast<std::size_t>(k * 4 + j));
      r.at(static_cast<std::size_t>(i * 4 + j)) = s;
    }
  return r;
}
Mat4 Translation(V3 t) {
  Mat4 m = Identity();
  m[3] = t.x;
  m[7] = t.y;
  m[11] = t.z;
  return m;
}
Mat4 Scaling(V3 s) {
  Mat4 m = Identity();
  m[0] = s.x;
  m[5] = s.y;
  m[10] = s.z;
  return m;
}
V3 Apply(const Mat4& m, V3 p) {
  return {m[0] * p.x + m[1] * p.y + m[2] * p.z + m[3], m[4] * p.x + m[5] * p.y + m[6] * p.z + m[7], m[8] * p.x + m[9] * p.y + m[10] * p.z + m[11]};
}
V3 Position(const Mat4& m) { return {m[3], m[7], m[11]}; }

void CheckInstances(const Instances& inst) {
  if (inst.xf.size() != inst.ref.size()) throw std::invalid_argument("instances need one reference per transform");
}

}  // namespace

// Point numbers run curve after curve. A point outside every curve (negative or past the last) has curve -1 and index -1.
CurvePos CurveOfPoint(const std::vector<int>& sizes, int point) {
  for (int s : sizes)
    if (s < 1) throw std::invalid_argument("a curve needs at least 1 point");
  if (point < 0) return {};
  long long start = 0;
  for (std::size_t c = 0; c < sizes.size(); ++c) {
    if (point < start + sizes[c]) return {static_cast<int>(c), static_cast<int>(point - start)};
    start += sizes[c];
  }
  return {};
}

// The points of one curve are ordered by weight (ties keep point order; no weights = point order) and the sort index picks one of them, counted
// modulo the number of points (negative from the end). A curve number outside the list gives point -1 and total 0.
PointPick PointsOfCurve(const std::vector<int>& sizes, const std::vector<double>& weights, int curve, int sort_index) {
  long long total = 0;
  for (int s : sizes) {
    if (s < 1) throw std::invalid_argument("a curve needs at least 1 point");
    total += s;
  }
  if (!weights.empty() && static_cast<long long>(weights.size()) != total) throw std::invalid_argument("weights need one value per point");
  if (curve < 0 || curve >= static_cast<int>(sizes.size())) return {};
  int start = 0;
  for (int c = 0; c < curve; ++c) start += sizes[static_cast<std::size_t>(c)];
  const int n = sizes[static_cast<std::size_t>(curve)];
  std::vector<int> pts(static_cast<std::size_t>(n));
  std::iota(pts.begin(), pts.end(), start);
  if (!weights.empty()) std::stable_sort(pts.begin(), pts.end(), [&](int a, int b) { return weights[static_cast<std::size_t>(a)] < weights[static_cast<std::size_t>(b)]; });
  return {pts[static_cast<std::size_t>(WrapIndex(sort_index, n))], n};
}

// Moves a point along its curve by `offset` points: a cyclic curve wraps, an open curve gives "not valid" (point -1) when the move leaves it.
OffsetPick OffsetPointInCurve(const std::vector<int>& sizes, const std::vector<int>& cyclic, int point, long long offset) {
  if (cyclic.size() != sizes.size()) throw std::invalid_argument("one cyclic flag per curve");
  const CurvePos at = CurveOfPoint(sizes, point);
  if (at.curve < 0) return {};
  const long long n = sizes[static_cast<std::size_t>(at.curve)];
  long long i = at.index + offset;
  if (cyclic[static_cast<std::size_t>(at.curve)] != 0) {
    i = WrapIndex(i, n);
  } else if (i < 0 || i >= n) {
    return {};
  }
  return {true, static_cast<int>(point - at.index + i)};
}

std::vector<Edge> MeshEdges(const Mesh& m) {
  CheckMesh(m);
  std::vector<Edge> out;
  std::set<std::pair<int, int>> seen;
  for (const auto& f : m.f)
    for (std::size_t k = 0; k < f.size(); ++k) {
      const int a = f[k], b = f[(k + 1) % f.size()];
      if (seen.insert(Key(a, b)).second) out.push_back({a, b});
    }
  return out;
}

// Corner numbers run face after face; the next corner of a corner is the following one of its face, the last wrapping to the first.
// A corner number outside the mesh gives -1.
int OffsetCornerInFace(const std::vector<int>& face_sizes, int corner, long long offset) {
  for (int s : face_sizes)
    if (s < 3) throw std::invalid_argument("a face needs at least 3 corners");
  if (corner < 0) return -1;
  long long start = 0;
  for (int s : face_sizes) {
    if (corner < start + s) return static_cast<int>(start + WrapIndex(corner - start + offset, s));
    start += s;
  }
  return -1;
}

// The corners that walk an edge (corner k of a face walks the edge from its vertex k to vertex k + 1), in corner order; the sort index picks one
// of them modulo their number. An edge number outside the list gives corner -1 and total 0.
CornerPick CornersOfEdge(const Mesh& m, int edge, int sort_index) {
  const std::vector<Edge> edges = MeshEdges(m);
  if (edge < 0 || edge >= static_cast<int>(edges.size())) return {};
  const std::pair<int, int> want = Key(edges[static_cast<std::size_t>(edge)].a, edges[static_cast<std::size_t>(edge)].b);
  std::vector<int> corners;
  int base = 0;
  for (const auto& f : m.f) {
    for (std::size_t k = 0; k < f.size(); ++k)
      if (Key(f[k], f[(k + 1) % f.size()]) == want) corners.push_back(base + static_cast<int>(k));
    base += static_cast<int>(f.size());
  }
  const int n = static_cast<int>(corners.size());
  return {corners[static_cast<std::size_t>(WrapIndex(sort_index, n))], n};
}

// The edge a corner walks to the next corner, and the edge the previous corner walks to it; -1 for a corner number outside the mesh.
CornerEdges EdgesOfCorner(const Mesh& m, int corner) {
  const std::vector<Edge> edges = MeshEdges(m);
  const std::map<std::pair<int, int>, int> num = EdgeNumbers(edges);
  int base = 0;
  for (const auto& f : m.f) {
    const int n = static_cast<int>(f.size());
    if (corner >= 0 && corner < base + n) {
      const int k = corner - base;
      return {num.at(Key(f[static_cast<std::size_t>(k)], f[static_cast<std::size_t>((k + 1) % n)])), num.at(Key(f[static_cast<std::size_t>((k + n - 1) % n)], f[static_cast<std::size_t>(k)]))};
    }
    base += n;
  }
  return {};
}

// How many face corners walk each edge (2 for an interior edge of a closed mesh, 1 on a boundary).
std::vector<int> EdgeNeighbors(const Mesh& m) {
  const std::vector<Edge> edges = MeshEdges(m);
  const std::map<std::pair<int, int>, int> num = EdgeNumbers(edges);
  std::vector<int> count(edges.size(), 0);
  for (const auto& f : m.f)
    for (std::size_t k = 0; k < f.size(); ++k) ++count[static_cast<std::size_t>(num.at(Key(f[k], f[(k + 1) % f.size()])))];
  return count;
}

std::vector<EdgeVerts> EdgeVertices(const Mesh& m) {
  std::vector<EdgeVerts> out;
  for (const Edge& e : MeshEdges(m)) out.push_back({e.a, e.b, m.v[static_cast<std::size_t>(e.a)], m.v[static_cast<std::size_t>(e.b)]});
  return out;
}

// Per face: its number of vertices and the number of OTHER faces that share an edge with it.
std::vector<FaceNeighbor> FaceNeighbors(const Mesh& m) {
  const std::vector<Edge> edges = MeshEdges(m);
  const std::map<std::pair<int, int>, int> num = EdgeNumbers(edges);
  std::vector<std::set<int>> users(edges.size());
  for (std::size_t i = 0; i < m.f.size(); ++i) {
    const auto& f = m.f[i];
    for (std::size_t k = 0; k < f.size(); ++k) users[static_cast<std::size_t>(num.at(Key(f[k], f[(k + 1) % f.size()])))].insert(static_cast<int>(i));
  }
  std::vector<FaceNeighbor> out;
  for (std::size_t i = 0; i < m.f.size(); ++i) {
    std::set<int> others;
    const auto& f = m.f[i];
    for (std::size_t k = 0; k < f.size(); ++k)
      for (int u : users[static_cast<std::size_t>(num.at(Key(f[k], f[(k + 1) % f.size()])))])
        if (u != static_cast<int>(i)) others.insert(u);
    out.push_back({static_cast<int>(f.size()), static_cast<int>(others.size())});
  }
  return out;
}

// For an edge walked by exactly two faces: the angle between their unit normals (0 to pi), and the same angle signed, positive where the surface
// is convex there (the first face walks the edge from a to b; positive when (n1 x n2) . (b - a) > 0, which holds for the outside of a cube whose
// faces are wound counter-clockwise seen from outside; two faces folded flat onto each other, pi, count as not convex). Any other edge, and an
// edge of a face without an area (its unit normal is the zero vector, so the angle is atan2(0, 0) = 0), gives 0 and 0.
std::vector<EdgeAngle> EdgeAngles(const Mesh& m) {
  const std::vector<Edge> edges = MeshEdges(m);
  const std::map<std::pair<int, int>, int> num = EdgeNumbers(edges);
  std::vector<std::vector<int>> users(edges.size());
  for (std::size_t i = 0; i < m.f.size(); ++i) {
    const auto& f = m.f[i];
    for (std::size_t k = 0; k < f.size(); ++k) users[static_cast<std::size_t>(num.at(Key(f[k], f[(k + 1) % f.size()])))].push_back(static_cast<int>(i));
  }
  std::vector<EdgeAngle> out(edges.size());
  for (std::size_t e = 0; e < edges.size(); ++e) {
    if (users[e].size() != 2) continue;
    const V3 n1 = Unit(FaceVector(m, m.f[static_cast<std::size_t>(users[e][0])])), n2 = Unit(FaceVector(m, m.f[static_cast<std::size_t>(users[e][1])]));
    const double ang = std::atan2(Len(Cross(n1, n2)), Dot(n1, n2));
    const V3 along = m.v[static_cast<std::size_t>(edges[e].b)] - m.v[static_cast<std::size_t>(edges[e].a)];
    out[e] = {ang, Dot(Cross(n1, n2), along) > 0.0 ? ang : -ang};
  }
  return out;
}

// A face is planar when every corner lies within `threshold` (inclusive) of the plane through the corner average with the face's Newell normal.
// A face whose Newell vector is zero counts as planar. A negative threshold is refused.
std::vector<char> FacePlanar(const Mesh& m, double threshold) {
  CheckMesh(m);
  if (threshold < 0.0) throw std::invalid_argument("threshold must not be negative");
  std::vector<char> out;
  for (const auto& f : m.f) {
    const V3 n = Unit(FaceVector(m, f));
    V3 c;
    for (int i : f) c = c + m.v[static_cast<std::size_t>(i)];
    c = c * (1.0 / static_cast<double>(f.size()));
    double worst = 0.0;
    for (int i : f) worst = std::max(worst, std::fabs(Dot(m.v[static_cast<std::size_t>(i)] - c, n)));
    out.push_back(worst <= threshold ? 1 : 0);
  }
  return out;
}

// Vertex domain: the selected vertices go, with every face that uses one; the unselected vertices all stay (even when no face uses them any more).
// Face domain: the selected faces go, and so does every vertex that only they used; vertices no face used before stay. Order is kept.
Mesh DeleteGeometry(const Mesh& m, int domain, const std::vector<char>& mask) {
  CheckMesh(m);
  if (domain != 0 && domain != 1) throw std::invalid_argument("domain must be 0 (vertices) or 1 (faces)");
  CheckMask(mask, domain == 0 ? m.v.size() : m.f.size(), false);
  std::vector<bool> keep_face(m.f.size(), true), keep_vert(m.v.size());
  if (domain == 0) {
    for (std::size_t i = 0; i < m.v.size(); ++i) keep_vert.at(i) = mask.at(i) == 0;
    for (std::size_t i = 0; i < m.f.size(); ++i)
      for (int c : m.f.at(i))
        if (!keep_vert.at(static_cast<std::size_t>(c))) keep_face.at(i) = false;
  } else {
    std::vector<bool> used(m.v.size()), still(m.v.size());
    for (std::size_t i = 0; i < m.f.size(); ++i) {
      keep_face.at(i) = mask.at(i) == 0;
      for (int c : m.f.at(i)) {
        used.at(static_cast<std::size_t>(c)) = true;
        if (keep_face.at(i)) still.at(static_cast<std::size_t>(c)) = true;
      }
    }
    for (std::size_t i = 0; i < m.v.size(); ++i) keep_vert.at(i) = !used.at(i) || still.at(i);
  }
  std::vector<int> remap(m.v.size());
  Mesh out;
  for (std::size_t i = 0; i < m.v.size(); ++i)
    if (keep_vert.at(i)) {
      remap.at(i) = static_cast<int>(out.v.size());
      out.v.push_back(m.v.at(i));
    }
  for (std::size_t i = 0; i < m.f.size(); ++i) {
    if (!keep_face.at(i)) continue;
    std::vector<int> f;
    for (int c : m.f.at(i)) f.push_back(remap.at(static_cast<std::size_t>(c)));
    out.f.push_back(f);
  }
  return out;
}

// Each selected face is pushed out along its own unit normal by `distance` as a separate cap with its own copy of the corners (new vertices after
// the old ones, in face order); the cap takes the face's place in the face list and one quad per edge, wound outward, is appended after all
// faces (selected faces in order, edge k of a face after edge k - 1). The old vertices stay.
Mesh ExtrudeFacesIndividual(const Mesh& m, const std::vector<char>& mask, double distance) {
  CheckMesh(m);
  CheckMask(mask, m.f.size(), false);
  Mesh out = m;
  std::vector<std::vector<int>> sides;
  for (std::size_t i = 0; i < m.f.size(); ++i) {
    if (!mask[i]) continue;
    const std::vector<int>& f = m.f[i];
    const V3 off = Unit(FaceVector(m, f)) * distance;
    std::vector<int> cap;
    for (int c : f) {
      cap.push_back(static_cast<int>(out.v.size()));
      out.v.push_back(m.v[static_cast<std::size_t>(c)] + off);
    }
    for (std::size_t k = 0; k < f.size(); ++k) {
      const std::size_t j = (k + 1) % f.size();
      sides.push_back({f[k], f[j], cap[j], cap[k]});
    }
    out.f[i] = cap;
  }
  for (const auto& s : sides) out.f.push_back(s);
  return out;
}

// The selected faces and the others as two meshes, each keeping only the vertices its faces use (original order) and the face order.
MeshPair SeparateFaces(const Mesh& m, const std::vector<char>& mask) {
  CheckMesh(m);
  CheckMask(mask, m.f.size(), false);
  MeshPair out;
  for (int part = 0; part < 2; ++part) {
    Mesh& dst = part == 0 ? out.selected : out.rest;
    std::vector<int> remap(m.v.size());
    std::vector<bool> used(m.v.size());
    for (std::size_t i = 0; i < m.f.size(); ++i)
      if ((mask.at(i) != 0) == (part == 0))
        for (int c : m.f.at(i)) used.at(static_cast<std::size_t>(c)) = true;
    for (std::size_t i = 0; i < m.v.size(); ++i)
      if (used.at(i)) {
        remap.at(i) = static_cast<int>(dst.v.size());
        dst.v.push_back(m.v.at(i));
      }
    for (std::size_t i = 0; i < m.f.size(); ++i) {
      if ((mask.at(i) != 0) != (part == 0)) continue;
      std::vector<int> f;
      for (int c : m.f.at(i)) f.push_back(remap.at(static_cast<std::size_t>(c)));
      dst.f.push_back(f);
    }
  }
  return out;
}

// Selected faces that share a vertex form an island; every vertex of an island moves to centre + factor (p - centre), the centre being the average
// of the island's distinct vertices. Faces keep their topology (unselected faces on the island's vertices follow).
Mesh ScaleFaceIslands(const Mesh& m, const std::vector<char>& mask, double factor) {
  CheckMesh(m);
  CheckMask(mask, m.f.size(), false);
  std::vector<int> owner(m.v.size(), -1);  // island label of each vertex, merged through the labels of the faces
  std::vector<int> parent;
  auto find = [&](int x) {
    while (parent.at(static_cast<std::size_t>(x)) != x) x = parent.at(static_cast<std::size_t>(x));
    return x;
  };
  for (std::size_t i = 0; i < m.f.size(); ++i) {
    if (!mask.at(i)) continue;
    const int label = static_cast<int>(parent.size());
    parent.push_back(label);
    for (int c : m.f.at(i)) {
      int& o = owner.at(static_cast<std::size_t>(c));
      if (o == -1) {
        o = label;
      } else {
        parent.at(static_cast<std::size_t>(find(o))) = label;  // the new label is a root until the face is done
      }
    }
  }
  std::map<int, std::set<int>> islands;
  for (std::size_t v = 0; v < m.v.size(); ++v)
    if (owner.at(v) != -1) islands[find(owner.at(v))].insert(static_cast<int>(v));
  Mesh out = m;
  for (const auto& is : islands) {
    V3 c;
    for (int v : is.second) c = c + m.v[static_cast<std::size_t>(v)];
    c = c * (1.0 / static_cast<double>(is.second.size()));
    for (int v : is.second) out.v[static_cast<std::size_t>(v)] = c + (m.v[static_cast<std::size_t>(v)] - c) * factor;
  }
  return out;
}

// Every corner of the polyline (all points of a closed one, the inner points of an open one) is replaced by a circular arc of the given radius
// tangent to both segments, as count chords (count + 1 points, the two tangent points included). The tangent length r / tan(theta / 2) is limited
// to half the shorter adjacent segment (the radius shrinks to fit). A corner that is straight or doubles back (sine of its angle at most 1e-9,
// which includes a zero-length segment) and a zero radius leave the point as it is. Fewer than 2 points, a negative radius or a count below 1 are refused.
std::vector<V3> FilletPolyline(const std::vector<V3>& pts, bool closed, double radius, int count) {
  if (pts.size() < 2) throw std::invalid_argument("a polyline needs at least 2 points");
  if (radius < 0.0) throw std::invalid_argument("radius must not be negative");
  if (count < 1) throw std::invalid_argument("count must be at least 1");
  const std::size_t n = pts.size();
  std::vector<V3> out;
  for (std::size_t i = 0; i < n; ++i) {
    const V3 p = pts[i];
    if (!closed && (i == 0 || i + 1 == n)) {
      out.push_back(p);
      continue;
    }
    const V3 prev = pts[(i + n - 1) % n], next = pts[(i + 1) % n];
    const double lp = Len(prev - p), ln = Len(next - p);
    const V3 u = Unit(prev - p), w = Unit(next - p);
    const double sin_t = Len(Cross(u, w));
    if (radius == 0.0 || sin_t <= 1e-9) {
      out.push_back(p);
      continue;
    }
    const double theta = std::atan2(sin_t, Dot(u, w));
    const double half = 0.5 * theta;
    const double t = std::min(radius / std::tan(half), 0.5 * std::min(lp, ln));
    const double r = t * std::tan(half);
    const V3 a = p + u * t, b = p + w * t;
    const V3 centre = p + Unit(u + w) * (r / std::sin(half));
    const V3 da = a - centre, db = b - centre;
    const double phi = kPi - theta;
    for (int j = 0; j <= count; ++j) {
      const double s = static_cast<double>(j) / count;
      out.push_back(centre + (da * std::sin((1.0 - s) * phi) + db * std::sin(s * phi)) * (1.0 / std::sin(phi)));
    }
  }
  return out;
}

// At an inner point (or any point of a closed polyline) the unit vector along the sum of the unit directions of the segment arriving and the
// segment leaving (zero where they cancel); the first and last point of an open polyline take the direction of their only segment. A zero-length
// segment has direction 0. One point (or none) gives the zero vector.
std::vector<V3> CurveTangents(const std::vector<V3>& pts, bool closed) {
  const std::size_t n = pts.size();
  std::vector<V3> out(n);
  for (std::size_t i = 0; i < n; ++i) {
    const bool has_in = closed || i > 0, has_out = closed || i + 1 < n;
    V3 sum;
    if (has_in) sum = sum + Unit(pts[i] - pts[(i + n - 1) % n]);
    if (has_out) sum = sum + Unit(pts[(i + 1) % n] - pts[i]);
    out[i] = Unit(sum);
  }
  return out;
}

// For each point, the other point of its own group at the least distance (the lower index on a tie) and whether there is one; a point alone in
// its group names itself and has no neighbour.
std::vector<Nearest> IndexOfNearest(const std::vector<V3>& pts, const std::vector<int>& groups) {
  if (groups.size() != pts.size()) throw std::invalid_argument("one group per point");
  std::vector<Nearest> out;
  for (std::size_t i = 0; i < pts.size(); ++i) {
    Nearest best{static_cast<int>(i), false};
    double best_d = std::numeric_limits<double>::max();
    for (std::size_t j = 0; j < pts.size(); ++j) {
      if (j == i || groups[j] != groups[i]) continue;
      const V3 d = pts[j] - pts[i];
      const double dd = Dot(d, d);
      if (!best.has || dd < best_d) {
        best = {static_cast<int>(j), true};
        best_d = dd;
      }
    }
    out.push_back(best);
  }
  return out;
}

// The element numbers ordered by group ascending, then key ascending, then number ascending. A NaN key is refused.
std::vector<int> SortOrder(const std::vector<double>& keys, const std::vector<int>& groups) {
  if (groups.size() != keys.size()) throw std::invalid_argument("one group per key");
  for (double k : keys)
    if (std::isnan(k)) throw std::invalid_argument("keys must not be NaN");
  std::vector<int> order(keys.size());
  std::iota(order.begin(), order.end(), 0);
  std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
    const int ga = groups[static_cast<std::size_t>(a)], gb = groups[static_cast<std::size_t>(b)];
    if (ga < gb) return true;
    if (ga > gb) return false;
    return keys[static_cast<std::size_t>(a)] < keys[static_cast<std::size_t>(b)];
  });
  return order;
}

// Rz(z) Ry(y) Rx(x): the X rotation is applied first (angles in radians, right-handed).
Mat4 EulerMatrix(V3 e) {
  const double cx = std::cos(e.x), sx = std::sin(e.x), cy = std::cos(e.y), sy = std::sin(e.y), cz = std::cos(e.z), sz = std::sin(e.z);
  Mat4 rx = Identity(), ry = Identity(), rz = Identity();
  rx[5] = cx;
  rx[6] = -sx;
  rx[9] = sx;
  rx[10] = cx;
  ry[0] = cy;
  ry[2] = sy;
  ry[8] = -sy;
  ry[10] = cy;
  rz[0] = cz;
  rz[1] = -sz;
  rz[4] = sz;
  rz[5] = cz;
  return Mul(rz, Mul(ry, rx));
}

// One instance per selected point with the transform T(point) Rz Ry Rx S(scale) (rotation and scale default to none; give none or one per
// point). The reference is 0, or with pick_instance the point's number modulo ref_count. ref_count below 1 is refused.
Instances InstanceOnPoints(const std::vector<V3>& pts, const std::vector<char>& mask, const std::vector<V3>& rotations, const std::vector<V3>& scales,
                           int ref_count, bool pick_instance) {
  if (ref_count < 1) throw std::invalid_argument("need at least one reference");
  CheckMask(mask, pts.size(), true);
  if (!rotations.empty() && rotations.size() != pts.size()) throw std::invalid_argument("one rotation per point");
  if (!scales.empty() && scales.size() != pts.size()) throw std::invalid_argument("one scale per point");
  Instances out;
  for (std::size_t i = 0; i < pts.size(); ++i) {
    if (!Picked(mask, i)) continue;
    const V3 rot = rotations.empty() ? V3{} : rotations[i];
    const V3 sc = scales.empty() ? V3{1, 1, 1} : scales[i];
    out.xf.push_back(Mul(Translation(pts[i]), Mul(EulerMatrix(rot), Scaling(sc))));
    out.ref.push_back(pick_instance ? static_cast<int>(i % static_cast<std::size_t>(ref_count)) : 0);
  }
  return out;
}

// One mesh holding every instance's reference geometry transformed by the instance's matrix, instance after instance (vertices and faces in order).
Mesh RealizeInstances(const Instances& inst, const std::vector<Mesh>& refs) {
  CheckInstances(inst);
  Mesh out;
  for (std::size_t i = 0; i < inst.xf.size(); ++i) {
    if (inst.ref[i] < 0 || inst.ref[i] >= static_cast<int>(refs.size())) throw std::invalid_argument("reference index out of range");
    const Mesh& r = refs[static_cast<std::size_t>(inst.ref[i])];
    CheckMesh(r);
    const int base = static_cast<int>(out.v.size());
    for (const V3& p : r.v) out.v.push_back(Apply(inst.xf[i], p));
    for (const auto& f : r.f) {
      std::vector<int> g;
      for (int c : f) g.push_back(base + c);
      out.f.push_back(g);
    }
  }
  return out;
}

// The origin of each selected instance (the translation of its matrix), in order.
std::vector<V3> InstancesToPoints(const Instances& inst, const std::vector<char>& mask) {
  CheckInstances(inst);
  CheckMask(mask, inst.xf.size(), true);
  std::vector<V3> out;
  for (std::size_t i = 0; i < inst.xf.size(); ++i)
    if (Picked(mask, i)) out.push_back(Position(inst.xf[i]));
  return out;
}

// One instance of each of `geometry_count` pieces: identity transforms, reference i for piece i.
Instances GeometryToInstance(std::size_t geometry_count) {
  Instances out;
  for (std::size_t i = 0; i < geometry_count; ++i) {
    out.xf.push_back(Identity());
    out.ref.push_back(static_cast<int>(i));
  }
  return out;
}

// World space: the instance moves by `offset` (T(offset) M). Local space: the offset is along the instance's own axes (M T(offset)).
Instances TranslateInstances(const Instances& inst, const std::vector<char>& mask, V3 offset, bool local) {
  CheckInstances(inst);
  CheckMask(mask, inst.xf.size(), true);
  Instances out = inst;
  for (std::size_t i = 0; i < out.xf.size(); ++i)
    if (Picked(mask, i)) out.xf.at(i) = local ? Mul(inst.xf.at(i), Translation(offset)) : Mul(Translation(offset), inst.xf.at(i));
  return out;
}

// World space: the instance turns about a pivot (its own origin unless use_pivot) by the Euler angles (T(c) R T(-c) M). Local space: it turns
// about its own origin in its own axes (M R); the pivot is not used there.
Instances RotateInstances(const Instances& inst, const std::vector<char>& mask, V3 euler, bool use_pivot, V3 pivot, bool local) {
  CheckInstances(inst);
  CheckMask(mask, inst.xf.size(), true);
  Instances out = inst;
  const Mat4 r = EulerMatrix(euler);
  for (std::size_t i = 0; i < out.xf.size(); ++i) {
    if (!Picked(mask, i)) continue;
    if (local) {
      out.xf.at(i) = Mul(inst.xf.at(i), r);
    } else {
      const V3 c = use_pivot ? pivot : Position(inst.xf.at(i));
      out.xf.at(i) = Mul(Translation(c), Mul(r, Mul(Translation(c * -1.0), inst.xf.at(i))));
    }
  }
  return out;
}

// World space: scaling about a centre (the instance's own origin unless use_center), T(c) S T(-c) M. Local space: M S, the centre unused.
Instances ScaleInstances(const Instances& inst, const std::vector<char>& mask, V3 scale, bool use_center, V3 center, bool local) {
  CheckInstances(inst);
  CheckMask(mask, inst.xf.size(), true);
  Instances out = inst;
  const Mat4 s = Scaling(scale);
  for (std::size_t i = 0; i < out.xf.size(); ++i) {
    if (!Picked(mask, i)) continue;
    if (local) {
      out.xf.at(i) = Mul(inst.xf.at(i), s);
    } else {
      const V3 c = use_center ? center : Position(inst.xf.at(i));
      out.xf.at(i) = Mul(Translation(c), Mul(s, Mul(Translation(c * -1.0), inst.xf.at(i))));
    }
  }
  return out;
}

}  // namespace dino8::kernel::geonodes
