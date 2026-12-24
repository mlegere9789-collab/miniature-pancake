#include "dino8/kernel/geonodes_more_sq29.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <iterator>
#include <map>
#include <numeric>
#include <stdexcept>
#include <utility>

namespace dino8::kernel::geonodes_more {
namespace {

constexpr double kGimbalCos = 1e-9;     // a rotation whose y-turn leaves a cosine below this is treated as gimbal-locked
constexpr double kInsideSlack = 1e-12;  // a barycentric weight this far below 0 still counts as inside

V3 Plus(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
V3 Minus(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
V3 Scaled(V3 a, double s) { return {a.x * s, a.y * s, a.z * s}; }
double Dot3(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
V3 Cross3(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }

bool Picked(const std::vector<char>& mask, std::size_t i) { return mask.empty() || mask[i] != 0; }
void CheckMask(const std::vector<char>& mask, std::size_t n) {
  if (!mask.empty() && mask.size() != n) throw std::invalid_argument("mask size does not match the element count");
}
void CheckSize(std::size_t got, std::size_t want, const char* what) {
  if (got != want) throw std::invalid_argument(what);
}

void CheckTriangles(const Mesh& m) {
  const int nv = static_cast<int>(m.v.size());
  for (const auto& f : m.f) {
    if (f.size() != 3) throw std::invalid_argument("every face must be a triangle");
    for (int i : f)
      if (i < 0 || i >= nv) throw std::invalid_argument("face corner index out of range");
  }
}

std::pair<int, int> EdgeKey(int a, int b) { return {std::min(a, b), std::max(a, b)}; }

int Find(const std::vector<int>& parent, int x) {
  while (parent[static_cast<std::size_t>(x)] != x) x = parent[static_cast<std::size_t>(x)];
  return x;
}

// Calls fn(a, b) for each side of a face: corner k to corner k + 1, the last corner back to the first.
template <typename Fn>
void ForEachSide(const std::vector<int>& face, Fn fn) {
  for (std::size_t k = 0; k < face.size(); ++k) fn(face.at(k), face.at(k + 1 < face.size() ? k + 1 : 0));
}

V3 TransformPoint(const Mat4& m, V3 p) {
  return {m[0] * p.x + m[1] * p.y + m[2] * p.z + m[3], m[4] * p.x + m[5] * p.y + m[6] * p.z + m[7], m[8] * p.x + m[9] * p.y + m[10] * p.z + m[11]};
}

Mat4 Multiply(const Mat4& a, const Mat4& b) {
  Mat4 r{};
  for (int i = 0; i < 4; ++i)
    for (int j = 0; j < 4; ++j) {
      double s = 0;
      for (int k = 0; k < 4; ++k) s += a.at(static_cast<std::size_t>(4 * i + k)) * b.at(static_cast<std::size_t>(4 * k + j));
      r.at(static_cast<std::size_t>(4 * i + j)) = s;
    }
  return r;
}

void CheckInstanceCounts(const Instances& inst) {
  if (inst.xf.size() != inst.ref.size()) throw std::invalid_argument("instances need one reference per transform");
}

double Length3(double a, double b, double c) { return std::sqrt(a * a + b * b + c * c); }

// The point of the segment a-b closest to p.
V3 ClosestOnSegment(V3 p, V3 a, V3 b) {
  const V3 ab = Minus(b, a);
  const double t = std::min(std::max(Dot3(Minus(p, a), ab) / Dot3(ab, ab), 0.0), 1.0);
  return Plus(a, Scaled(ab, t));
}

// The point of the (non-degenerate) triangle abc closest to p: the projection onto its plane when that lies inside, else the best of the
// three edge points.
V3 ClosestOnTriangle(V3 p, V3 a, V3 b, V3 c) {
  const V3 n = Cross3(Minus(b, a), Minus(c, a));
  const double nn = Dot3(n, n);
  const V3 q = Minus(p, Scaled(n, Dot3(Minus(p, a), n) / nn));
  // the signs of these three are the signs of the barycentric weights of q (nn is positive)
  const double wa = Dot3(Cross3(Minus(c, b), Minus(q, b)), n);
  const double wb = Dot3(Cross3(Minus(a, c), Minus(q, c)), n);
  const double wc = Dot3(Cross3(Minus(b, a), Minus(q, a)), n);
  if (wa >= 0.0 && wb >= 0.0 && wc >= 0.0) return q;
  const V3 cand[3] = {ClosestOnSegment(p, a, b), ClosestOnSegment(p, b, c), ClosestOnSegment(p, c, a)};
  return *std::min_element(std::begin(cand), std::end(cand), [&p](V3 x, V3 y) { return Dot3(Minus(p, x), Minus(p, x)) < Dot3(Minus(p, y), Minus(p, y)); });
}

}  // namespace

// Two faces belong to one group when they share an edge that is not selected (edge_selected has one entry per edge, in the numbering of
// geonodes::MeshEdges); the groups are numbered 0, 1, 2 ... by their lowest face. A selection of another length is refused.
std::vector<int> FaceGroupsByEdges(const Mesh& m, const std::vector<char>& edge_selected) {
  const std::vector<geonodes::Edge> edges = geonodes::MeshEdges(m);
  CheckSize(edge_selected.size(), edges.size(), "one selection flag per edge");
  std::map<std::pair<int, int>, std::size_t> number;
  for (std::size_t i = 0; i < edges.size(); ++i) number[EdgeKey(edges[i].a, edges[i].b)] = i;
  std::vector<int> parent(m.f.size());
  std::iota(parent.begin(), parent.end(), 0);
  std::map<std::pair<int, int>, int> first_face;
  for (std::size_t fi = 0; fi < m.f.size(); ++fi) {
    ForEachSide(m.f[fi], [&](int a, int b) {
      const std::pair<int, int> key = EdgeKey(a, b);
      const auto it = first_face.find(key);
      if (it == first_face.end())
        first_face[key] = static_cast<int>(fi);
      else if (edge_selected[number.at(key)] == 0)
        parent[static_cast<std::size_t>(Find(parent, static_cast<int>(fi)))] = Find(parent, it->second);
    });
  }
  std::map<int, int> label;
  std::vector<int> out;
  for (std::size_t i = 0; i < m.f.size(); ++i) {
    const int root = Find(parent, static_cast<int>(i));
    auto it = label.find(root);
    if (it == label.end()) it = label.emplace(root, static_cast<int>(label.size())).first;
    out.push_back(it->second);
  }
  return out;
}

// One flag per edge (the numbering of geonodes::MeshEdges): 1 when the edge is used by at least two faces and those faces do not all carry the
// same group number, else 0 (an edge of one face never differs from itself). A group list of another length than the face list is refused.
std::vector<char> FaceGroupBoundaries(const Mesh& m, const std::vector<int>& face_group) {
  const std::vector<geonodes::Edge> edges = geonodes::MeshEdges(m);
  CheckSize(face_group.size(), m.f.size(), "one group number per face");
  struct Use {
    int first = 0;
    bool seen = false, differs = false;
  };
  std::map<std::pair<int, int>, Use> uses;
  for (std::size_t fi = 0; fi < m.f.size(); ++fi) {
    const int group = face_group[fi];
    ForEachSide(m.f[fi], [&](int a, int b) {
      Use& u = uses[EdgeKey(a, b)];
      if (!u.seen) {
        u.seen = true;
        u.first = group;
      } else if (group != u.first) {
        u.differs = true;
      }
    });
  }
  std::vector<char> out;
  for (const geonodes::Edge& e : edges) out.push_back(uses.at(EdgeKey(e.a, e.b)).differs ? 1 : 0);
  return out;
}

// Per instance, the box of the vertices of its reference mesh (all vertices, used or not): the reference as it is, or with the instance's
// transform applied to each vertex first. A reference without vertices gives the zero box. One reference per transform, every reference
// number inside the list, else refused.
std::vector<Bounds> InstanceBounds(const Instances& inst, const std::vector<Mesh>& refs, bool apply_transform) {
  CheckInstanceCounts(inst);
  std::vector<Bounds> out;
  for (std::size_t i = 0; i < inst.xf.size(); ++i) {
    if (inst.ref[i] < 0 || static_cast<std::size_t>(inst.ref[i]) >= refs.size()) throw std::invalid_argument("reference number out of range");
    Bounds b;
    bool first = true;
    for (V3 p : refs[static_cast<std::size_t>(inst.ref[i])].v) {
      if (apply_transform) p = TransformPoint(inst.xf[i], p);
      if (first) {
        b.lo = b.hi = p;
        first = false;
      } else {
        b.lo = {std::min(b.lo.x, p.x), std::min(b.lo.y, p.y), std::min(b.lo.z, p.z)};
        b.hi = {std::max(b.hi.x, p.x), std::max(b.hi.y, p.y), std::max(b.hi.z, p.z)};
      }
    }
    out.push_back(b);
  }
  return out;
}

// The Euler angles (x, y, z in radians) of each instance's rotation, such that Rz Ry Rx of them is the rotation of the matrix with its column
// lengths divided out (a mirrored matrix keeps its mirror in the angles). y is in [-pi/2, pi/2]. When the cosine of y is below 1e-9 the
// matrix is gimbal-locked: z is 0 and x carries the whole turn about the common axis. A matrix with a zero-length column is refused.
std::vector<V3> InstanceRotations(const Instances& inst) {
  std::vector<V3> out;
  for (const Mat4& m : inst.xf) {
    const double l0 = Length3(m[0], m[4], m[8]), l1 = Length3(m[1], m[5], m[9]), l2 = Length3(m[2], m[6], m[10]);
    if (l0 <= 0.0 || l1 <= 0.0 || l2 <= 0.0) throw std::invalid_argument("a matrix with a zero-length axis has no rotation");
    const double r00 = m[0] / l0, r10 = m[4] / l0, r20 = m[8] / l0, r01 = m[1] / l1, r11 = m[5] / l1, r21 = m[9] / l1, r22 = m[10] / l2;
    const double cy = std::sqrt(r00 * r00 + r10 * r10);
    V3 e;  // z stays 0 when gimbal-locked
    e.y = std::atan2(-r20, cy);
    if (cy > kGimbalCos) {
      e.x = std::atan2(r21, r22);
      e.z = std::atan2(r10, r00);
    } else {
      e.x = std::atan2(std::signbit(r20) ? r01 : -r01, r11);  // r20 is -1 or 1 here: r01 is sin(x) for y = +pi/2 and -sin(x) for y = -pi/2
    }
    out.push_back(e);
  }
  return out;
}

// The length of each of the three axis columns of each instance's matrix (x, y, z).
std::vector<V3> InstanceScales(const Instances& inst) {
  std::vector<V3> out;
  for (const Mat4& m : inst.xf) out.push_back({Length3(m[0], m[4], m[8]), Length3(m[1], m[5], m[9]), Length3(m[2], m[6], m[10])});
  return out;
}

// Each selected instance gets the matrix N from `value` (one per instance): mode 0 sets it to N, mode 1 composes it after the old matrix M in
// world space (N M), mode 2 in local space (M N). Unselected instances and the references stay; an empty selection means every instance.
// A selection or value list of another length than the instance list and a mode other than 0, 1, 2 are refused.
Instances SetInstanceTransform(const Instances& inst, const std::vector<char>& mask, const std::vector<Mat4>& value, int mode) {
  CheckInstanceCounts(inst);
  CheckMask(mask, inst.xf.size());
  CheckSize(value.size(), inst.xf.size(), "one new transform per instance");
  if (mode < 0 || mode > 2) throw std::invalid_argument("mode must be 0, 1 or 2");
  Instances out = inst;
  for (std::size_t i = 0; i < inst.xf.size(); ++i) {
    if (!Picked(mask, i)) continue;
    if (mode == 0)
      out.xf[i] = value[i];
    else if (mode == 1)
      out.xf[i] = Multiply(value[i], inst.xf[i]);
    else
      out.xf[i] = Multiply(inst.xf[i], value[i]);
  }
  return out;
}

// The selected elements (an empty selection means all) gathered by their group id: ids ascending, and per id the element numbers ascending.
// A selection of another length than the id list is refused.
SplitGroups SplitToGroups(const std::vector<char>& mask, const std::vector<int>& group_ids) {
  CheckMask(mask, group_ids.size());
  std::map<int, std::vector<int>> groups;
  for (std::size_t i = 0; i < group_ids.size(); ++i)
    if (Picked(mask, i)) groups[group_ids[i]].push_back(static_cast<int>(i));
  SplitGroups out;
  for (const auto& g : groups) {
    out.ids.push_back(g.first);
    out.members.push_back(g.second);
  }
  return out;
}

// The value at each requested index; an index outside the list is invalid with value 0, or with clamp on it is moved to the nearest end
// (still invalid when the list is empty).
std::vector<Sampled> SampleIndex(const std::vector<double>& values, const std::vector<long long>& index, bool clamp) {
  std::vector<Sampled> out;
  const long long n = static_cast<long long>(values.size());
  for (long long i : index) {
    Sampled s;
    if (clamp) i = std::min(std::max(i, 0LL), n - 1);
    if (i >= 0 && i < n) {
      s.value = values[static_cast<std::size_t>(i)];
      s.valid = true;
    }
    out.push_back(s);
  }
  return out;
}

// 0, 1, ... count - 1; a negative count is refused.
std::vector<int> IndexField(int count) {
  if (count < 0) throw std::invalid_argument("count must not be negative");
  std::vector<int> out;
  for (int i = 0; i < count; ++i) out.push_back(i);
  return out;
}

// A selected point's handle becomes position + offset; the others keep their handle. An empty selection means every point; every list must
// have one entry per point (the selection may be empty), else refused.
std::vector<V3> SetHandlePositions(const std::vector<V3>& old_handles, const std::vector<char>& mask, const std::vector<V3>& position, const std::vector<V3>& offset) {
  CheckMask(mask, old_handles.size());
  CheckSize(position.size(), old_handles.size(), "one position per point");
  CheckSize(offset.size(), old_handles.size(), "one offset per point");
  std::vector<V3> out = old_handles;
  for (std::size_t i = 0; i < out.size(); ++i)
    if (Picked(mask, i)) out[i] = Plus(position[i], offset[i]);
  return out;
}

// The handle of each point: its position, or with relative on its vector from the control point. Lists of different lengths are refused.
std::vector<V3> HandlePositions(const std::vector<V3>& points, const std::vector<V3>& handles, bool relative) {
  CheckSize(handles.size(), points.size(), "one handle per point");
  std::vector<V3> out;
  for (std::size_t i = 0; i < points.size(); ++i) out.push_back(relative ? Minus(handles[i], points[i]) : handles[i]);
  return out;
}

// A selected point's radius becomes its value, floored at 0 (a not-a-number value of a selected point is refused); the others keep theirs.
std::vector<double> SetPointRadius(const std::vector<double>& old_radius, const std::vector<char>& mask, const std::vector<double>& value) {
  CheckMask(mask, old_radius.size());
  CheckSize(value.size(), old_radius.size(), "one value per point");
  std::vector<double> out = old_radius;
  for (std::size_t i = 0; i < out.size(); ++i) {
    if (!Picked(mask, i)) continue;
    if (std::isnan(value[i])) throw std::invalid_argument("radius must be a number");
    out[i] = std::max(value[i], 0.0);
  }
  return out;
}

// A selected spline's resolution becomes its value, raised to at least 1; the others keep theirs.
std::vector<int> SetSplineResolution(const std::vector<int>& old_resolution, const std::vector<char>& mask, const std::vector<int>& value) {
  CheckMask(mask, old_resolution.size());
  CheckSize(value.size(), old_resolution.size(), "one value per spline");
  std::vector<int> out = old_resolution;
  for (std::size_t i = 0; i < out.size(); ++i)
    if (Picked(mask, i)) out[i] = std::max(value[i], 1);
  return out;
}

// A selected spline's order becomes its value limited to 2 .. 6; the others keep theirs.
std::vector<int> SetNurbsOrder(const std::vector<int>& old_order, const std::vector<char>& mask, const std::vector<int>& value) {
  CheckMask(mask, old_order.size());
  CheckSize(value.size(), old_order.size(), "one value per spline");
  std::vector<int> out = old_order;
  for (std::size_t i = 0; i < out.size(); ++i)
    if (Picked(mask, i)) out[i] = std::min(std::max(value[i], 2), 6);
  return out;
}

// For each query point the closest point of the surface of a triangle mesh: its face (the lowest-numbered face wins an exact tie), the point
// and the squared distance. Every face must be a triangle, the mesh needs at least one face and no triangle may have zero area, else refused.
std::vector<SurfaceHit> SampleNearestSurface(const Mesh& m, const std::vector<V3>& queries) {
  CheckTriangles(m);
  if (m.f.empty()) throw std::invalid_argument("the mesh has no face");
  for (const auto& f : m.f) {
    const V3 a = m.v[static_cast<std::size_t>(f[0])];
    const V3 n = Cross3(Minus(m.v[static_cast<std::size_t>(f[1])], a), Minus(m.v[static_cast<std::size_t>(f[2])], a));
    if (Dot3(n, n) == 0.0) throw std::invalid_argument("a triangle has zero area");
  }
  std::vector<SurfaceHit> out;
  for (const V3 q : queries) {
    SurfaceHit best;
    for (std::size_t fi = 0; fi < m.f.size(); ++fi) {
      const auto& f = m.f[fi];
      const V3 c = ClosestOnTriangle(q, m.v[static_cast<std::size_t>(f[0])], m.v[static_cast<std::size_t>(f[1])], m.v[static_cast<std::size_t>(f[2])]);
      const double d = Dot3(Minus(q, c), Minus(q, c));
      if (best.face < 0 || d < best.distance_squared) {
        best.face = static_cast<int>(fi);
        best.point = c;
        best.distance_squared = d;
      }
    }
    out.push_back(best);
  }
  return out;
}

// For each (u, v) query the first face (lowest number) of a triangle mesh whose triangle in UV space (corner_uv: u, v of each corner, face after
// face) contains it, edges and corners included up to 1e-12 of barycentric slack: the barycentric weights of the query in that triangle and
// the point they give on the face. Triangles of zero UV area contain nothing; a query in no triangle is invalid. Every face must be a
// triangle and corner_uv must hold six numbers per face, else refused.
std::vector<UvHit> SampleUvSurface(const Mesh& m, const std::vector<double>& corner_uv, const std::vector<std::array<double, 2>>& queries) {
  CheckTriangles(m);
  CheckSize(corner_uv.size(), 6 * m.f.size(), "six uv numbers per face");
  std::vector<UvHit> out;
  for (const auto& q : queries) {
    UvHit hit;
    for (std::size_t fi = 0; fi < m.f.size() && !hit.valid; ++fi) {
      const double* uv = &corner_uv[6 * fi];
      const double det = (uv[2] - uv[0]) * (uv[5] - uv[1]) - (uv[4] - uv[0]) * (uv[3] - uv[1]);
      if (det == 0.0) continue;
      const double b1 = ((q[0] - uv[0]) * (uv[5] - uv[1]) - (uv[4] - uv[0]) * (q[1] - uv[1])) / det;
      const double b2 = ((uv[2] - uv[0]) * (q[1] - uv[1]) - (q[0] - uv[0]) * (uv[3] - uv[1])) / det;
      const double b0 = 1.0 - b1 - b2;
      if (std::min({b0, b1, b2}) < -kInsideSlack) continue;
      const auto& f = m.f[fi];
      hit.valid = true;
      hit.face = static_cast<int>(fi);
      hit.bary = {b0, b1, b2};
      hit.point = Plus(Plus(Scaled(m.v[static_cast<std::size_t>(f[0])], b0), Scaled(m.v[static_cast<std::size_t>(f[1])], b1)), Scaled(m.v[static_cast<std::size_t>(f[2])], b2));
    }
    out.push_back(hit);
  }
  return out;
}

// Scanning the points in order, a selected point that is not yet merged is kept, and every later selected, not yet merged point within distance
// of it (inclusive, straight-line) is merged into it (kept points are not moved or averaged). Unselected points are always kept as they are.
// A negative or not-a-number distance and a selection of another length than the points are refused; an empty selection means every point.
Merged MergePoints(const std::vector<V3>& pts, const std::vector<char>& mask, double distance) {
  CheckMask(mask, pts.size());
  if (!(distance >= 0.0)) throw std::invalid_argument("distance must not be negative");
  Merged out;
  out.map.resize(pts.size());
  std::vector<bool> merged(pts.size(), false);
  const double limit = distance * distance;
  for (std::size_t i = 0; i < pts.size(); ++i) {
    if (merged.at(i)) continue;
    const int id = static_cast<int>(out.points.size());
    out.points.push_back(pts[i]);
    out.map[i] = id;
    if (!Picked(mask, i)) continue;
    for (std::size_t j = i; ++j < pts.size();) {
      if (merged.at(j) || !Picked(mask, j)) continue;
      const V3 d = Minus(pts[j], pts[i]);
      if (Dot3(d, d) <= limit) {
        out.map[j] = id;
        merged[j] = true;
      }
    }
  }
  return out;
}

}  // namespace dino8::kernel::geonodes_more
