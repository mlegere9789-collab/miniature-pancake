#include "dino8/kernel/mesh_sq17.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <queue>
#include <random>
#include <set>
#include <stdexcept>

namespace dino8::kernel {

namespace {

using EdgeKey = std::pair<int, int>;

int Corners(const ON_MeshFace& f) { return f.IsQuad() ? 4 : 3; }

EdgeKey Key(int a, int b) { return a < b ? EdgeKey(a, b) : EdgeKey(b, a); }

// every edge of the mesh with the faces that use it (a face listed once per edge)
std::map<EdgeKey, std::vector<int>> EdgeFaces(const ON_Mesh& raw) {
  std::map<EdgeKey, std::vector<int>> out;
  for (int f = 0; f < raw.m_F.Count(); ++f) {
    const ON_MeshFace& face = raw.m_F[f];
    const int k = Corners(face);
    for (int i = 0; i < k; ++i) {
      const int a = face.vi[i], b = face.vi[(i + 1) % k];
      if (a == b) continue;
      std::vector<int>& list = out[Key(a, b)];
      if (list.empty() || list.back() != f) list.push_back(f);
    }
  }
  return out;
}

void NeedFinite(const Point3d& p, const char* what) {
  if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) throw std::invalid_argument(what);
}

std::vector<int> SortedUnique(std::vector<int> v) {
  std::sort(v.begin(), v.end());
  v.erase(std::unique(v.begin(), v.end()), v.end());
  return v;
}

}  // namespace

std::vector<bool> SelectAllAction(const std::vector<bool>& selection, SelectAction action) {
  std::vector<bool> out(selection.size());
  const bool any = std::find(selection.begin(), selection.end(), true) != selection.end();
  for (size_t i = 0; i < selection.size(); ++i) {
    switch (action) {
      case SelectAction::Toggle: out[i] = !any; break;
      case SelectAction::Select: out[i] = true; break;
      case SelectAction::Deselect: out[i] = false; break;
      case SelectAction::Invert: out[i] = !selection[i]; break;
    }
  }
  return out;
}

LooseSelection SelectLoose(const Mesh& mesh, const std::vector<int>& selected_vertices, const std::vector<int>& selected_faces, bool extend) {
  const ON_Mesh& raw = mesh.raw();
  const int nv = raw.m_V.Count(), nf = raw.m_F.Count();
  for (const int v : selected_vertices)
    if (v < 0 || v >= nv) throw std::invalid_argument("dino8::kernel::SelectLoose: vertex index out of range");
  for (const int f : selected_faces)
    if (f < 0 || f >= nf) throw std::invalid_argument("dino8::kernel::SelectLoose: face index out of range");
  std::vector<bool> used(static_cast<size_t>(nv), false);
  for (int f = 0; f < nf; ++f)
    for (int i = 0; i < Corners(raw.m_F[f]); ++i) used[static_cast<size_t>(raw.m_F[f].vi[i])] = true;
  LooseSelection out;
  if (extend) {
    out.vertices = selected_vertices;
    out.faces = selected_faces;
  }
  for (int v = 0; v < nv; ++v)
    if (!used[static_cast<size_t>(v)]) out.vertices.push_back(v);
  const auto edges = EdgeFaces(raw);
  for (int f = 0; f < nf; ++f) {
    const ON_MeshFace& face = raw.m_F[f];
    const int k = Corners(face);
    bool alone = true;
    for (int i = 0; i < k; ++i) {
      const int a = face.vi[i], b = face.vi[(i + 1) % k];
      if (a != b && edges.at(Key(a, b)).size() > 1) alone = false;
    }
    if (alone) out.faces.push_back(f);
  }
  out.vertices = SortedUnique(out.vertices);
  out.faces = SortedUnique(out.faces);
  return out;
}

std::vector<bool> SelectRandom(const std::vector<bool>& selection, double ratio, unsigned seed, bool select) {
  if (!(ratio >= 0.0 && ratio <= 1.0)) throw std::invalid_argument("dino8::kernel::SelectRandom: the ratio must be in [0, 1]");
  const size_t n = selection.size();
  const size_t count = static_cast<size_t>(std::floor(ratio * static_cast<double>(n) + 0.5));
  std::vector<size_t> order(n);
  for (size_t i = 0; i < n; ++i) order[i] = i;
  std::mt19937 rng(seed);
  for (size_t i = 0; i < count; ++i) std::swap(order[i], order[i + rng() % (n - i)]);
  std::vector<bool> out = selection;
  for (size_t i = 0; i < count; ++i) out[order[i]] = select;
  return out;
}

namespace {

// Fills u (unwrapped across the seam) for the corners of one face; `axis[i]` marks corners on the axis
void Unwrap(std::vector<double>& u, const std::vector<bool>& axis) {
  double lo = 2.0, hi = -1.0;
  for (size_t i = 0; i < u.size(); ++i) {
    if (axis[i]) continue;
    lo = std::min(lo, u[i]);
    hi = std::max(hi, u[i]);
  }
  if (hi - lo > 0.5)
    for (size_t i = 0; i < u.size(); ++i)
      if (!axis[i] && u[i] < 0.5) u[i] += 1.0;
  double sum = 0.0;
  int n = 0;
  for (size_t i = 0; i < u.size(); ++i)
    if (!axis[i]) {
      sum += u[i];
      ++n;
    }
  for (size_t i = 0; i < u.size(); ++i)
    if (axis[i]) u[i] = n > 0 ? sum / n : 0.5;
}

}  // namespace

std::vector<std::vector<Point2d>> CylinderProjectCornerUVs(const Mesh& mesh, const Point3d& center, double radius) {
  NeedFinite(center, "dino8::kernel::CylinderProjectCornerUVs: the centre must be finite");
  if (!(std::isfinite(radius) && radius > 0.0)) throw std::invalid_argument("dino8::kernel::CylinderProjectCornerUVs: the radius must be finite and positive");
  const ON_Mesh& raw = mesh.raw();
  const double two_pi = 2.0 * ON_PI;
  std::vector<std::vector<Point2d>> out;
  for (int f = 0; f < raw.m_F.Count(); ++f) {
    const ON_MeshFace& face = raw.m_F[f];
    const int k = Corners(face);
    std::vector<double> u(static_cast<size_t>(k)), v(static_cast<size_t>(k));
    std::vector<bool> axis(static_cast<size_t>(k), false);
    for (int i = 0; i < k; ++i) {
      const double dx = raw.m_V[face.vi[i]].x - center.x, dy = raw.m_V[face.vi[i]].y - center.y, dz = raw.m_V[face.vi[i]].z - center.z;
      v[static_cast<size_t>(i)] = dz / (two_pi * radius) + 0.5;
      if (std::hypot(dx, dy) < 1e-12) {
        axis[static_cast<size_t>(i)] = true;
        u[static_cast<size_t>(i)] = 0.5;
      } else {
        const double lon = (dy == 0.0 && dx < 0.0) ? ON_PI : std::atan2(dy, dx);
        u[static_cast<size_t>(i)] = lon / two_pi + 0.5;
      }
    }
    Unwrap(u, axis);
    std::vector<Point2d> corners;
    for (int i = 0; i < k; ++i) corners.push_back(Point2d(u[static_cast<size_t>(i)], v[static_cast<size_t>(i)]));
    out.push_back(corners);
  }
  return out;
}

std::vector<std::vector<Point2d>> CubeProjectCornerUVs(const Mesh& mesh, const Point3d& center, double size) {
  NeedFinite(center, "dino8::kernel::CubeProjectCornerUVs: the centre must be finite");
  if (!(std::isfinite(size) && size > 0.0)) throw std::invalid_argument("dino8::kernel::CubeProjectCornerUVs: the size must be finite and positive");
  const ON_Mesh& raw = mesh.raw();
  std::vector<std::vector<Point2d>> out;
  for (int f = 0; f < raw.m_F.Count(); ++f) {
    const ON_MeshFace& face = raw.m_F[f];
    const int k = Corners(face);
    ON_3dVector normal(0, 0, 0);
    const ON_3dPoint p0(raw.m_V[face.vi[0]]);
    for (int i = 1; i + 1 < k; ++i) normal += ON_CrossProduct(ON_3dPoint(raw.m_V[face.vi[i]]) - p0, ON_3dPoint(raw.m_V[face.vi[i + 1]]) - p0);
    const double ax = std::fabs(normal.x), ay = std::fabs(normal.y), az = std::fabs(normal.z);
    int axis = 2;
    if (ax > 0.0 || ay > 0.0 || az > 0.0) {
      axis = 0;
      double best = ax;
      if (ay > best) {
        axis = 1;
        best = ay;
      }
      if (az > best) axis = 2;
    }
    const double sign = (axis == 0 ? normal.x : axis == 1 ? normal.y : normal.z) < 0.0 ? -1.0 : 1.0;
    std::vector<Point2d> corners;
    for (int i = 0; i < k; ++i) {
      const double x = (raw.m_V[face.vi[i]].x - center.x) / size, y = (raw.m_V[face.vi[i]].y - center.y) / size, z = (raw.m_V[face.vi[i]].z - center.z) / size;
      double u, v;
      if (axis == 0) {
        u = sign * y;
        v = z;
      } else if (axis == 1) {
        u = -sign * x;
        v = z;
      } else {
        u = sign * x;
        v = y;
      }
      corners.push_back(Point2d(u + 0.5, v + 0.5));
    }
    out.push_back(corners);
  }
  return out;
}

Mesh SpaceEdgeLoopEvenly(const Mesh& mesh, const std::vector<int>& loop, bool closed, double factor) {
  const int nv = mesh.raw().m_V.Count();
  if (!(factor >= 0.0 && factor <= 1.0)) throw std::invalid_argument("dino8::kernel::SpaceEdgeLoopEvenly: the factor must be in [0, 1]");
  std::set<int> seen;
  for (const int v : loop) {
    if (v < 0 || v >= nv) throw std::invalid_argument("dino8::kernel::SpaceEdgeLoopEvenly: vertex index out of range");
    if (!seen.insert(v).second) throw std::invalid_argument("dino8::kernel::SpaceEdgeLoopEvenly: repeated vertex index");
  }
  Mesh out = mesh;
  const size_t n = loop.size();
  if (n < 3) return out;
  std::vector<ON_3dPoint> pts;
  for (const int v : loop) pts.push_back(ON_3dPoint(mesh.raw().m_V[v]));
  const size_t segs = closed ? n : n - 1;
  std::vector<double> cum(segs + 1, 0.0);
  for (size_t i = 0; i < segs; ++i) cum[i + 1] = cum[i] + pts[i].DistanceTo(pts[(i + 1) % n]);
  const double total = cum[segs];
  if (!(total > 0.0)) return out;
  for (size_t i = 1; i < (closed ? n : n - 1); ++i) {
    const double target = total * static_cast<double>(i) / static_cast<double>(closed ? n : n - 1);
    size_t s = 0;
    while (s + 1 < segs && cum[s + 1] < target) ++s;
    const double len = cum[s + 1] - cum[s];
    const double t = len > 0.0 ? (target - cum[s]) / len : 0.0;
    const ON_3dPoint even = pts[s] + (pts[(s + 1) % n] - pts[s]) * t;
    const ON_3dPoint now = pts[i] + (even - pts[i]) * factor;
    out.raw().m_V[loop[i]] = ON_3fPoint(static_cast<float>(now.x), static_cast<float>(now.y), static_cast<float>(now.z));
  }
  return out;
}

std::vector<float> MaskFromBoundary(const Mesh& mesh, BoundaryMode mode, const std::vector<int>& face_sets, int steps) {
  if (steps < 0) throw std::invalid_argument("dino8::kernel::MaskFromBoundary: steps must not be negative");
  const ON_Mesh& raw = mesh.raw();
  if (mode == BoundaryMode::FaceSets && static_cast<int>(face_sets.size()) != raw.m_F.Count()) throw std::invalid_argument("dino8::kernel::MaskFromBoundary: one face set id per face is needed");
  const int nv = raw.m_V.Count();
  std::vector<std::vector<int>> adj(static_cast<size_t>(nv));
  std::vector<int> dist(static_cast<size_t>(nv), -1);
  std::queue<int> todo;
  for (const auto& e : EdgeFaces(raw)) {
    adj[static_cast<size_t>(e.first.first)].push_back(e.first.second);
    adj[static_cast<size_t>(e.first.second)].push_back(e.first.first);
    bool boundary = false;
    if (mode == BoundaryMode::Mesh) {
      boundary = e.second.size() == 1;
    } else {
      for (const int f : e.second)
        if (face_sets[static_cast<size_t>(f)] != face_sets[static_cast<size_t>(e.second[0])]) boundary = true;
    }
    if (!boundary) continue;
    for (const int v : {e.first.first, e.first.second})
      if (dist[static_cast<size_t>(v)] < 0) {
        dist[static_cast<size_t>(v)] = 0;
        todo.push(v);
      }
  }
  while (!todo.empty()) {
    const int v = todo.front();
    todo.pop();
    for (const int w : adj[static_cast<size_t>(v)])
      if (dist[static_cast<size_t>(w)] < 0) {
        dist[static_cast<size_t>(w)] = dist[static_cast<size_t>(v)] + 1;
        todo.push(w);
      }
  }
  std::vector<float> mask(static_cast<size_t>(nv), 0.0f);
  for (int v = 0; v < nv; ++v) {
    const int d = dist[static_cast<size_t>(v)];
    if (d >= 0 && d <= steps) mask[static_cast<size_t>(v)] = static_cast<float>(1.0 - static_cast<double>(d) / (steps + 1));
  }
  return mask;
}

std::vector<float> MaskFromCavity(const Mesh& mesh, double gain) {
  if (!(std::isfinite(gain) && gain > 0.0)) throw std::invalid_argument("dino8::kernel::MaskFromCavity: the gain must be finite and positive");
  const ON_Mesh& raw = mesh.raw();
  const int nv = raw.m_V.Count();
  std::vector<ON_3dVector> normal(static_cast<size_t>(nv), ON_3dVector(0, 0, 0));
  std::vector<std::set<int>> nbr(static_cast<size_t>(nv));
  for (int f = 0; f < raw.m_F.Count(); ++f) {
    const ON_MeshFace& face = raw.m_F[f];
    const int k = Corners(face);
    const ON_3dPoint p0(raw.m_V[face.vi[0]]);
    ON_3dVector n(0, 0, 0);
    for (int i = 1; i + 1 < k; ++i) n += ON_CrossProduct(ON_3dPoint(raw.m_V[face.vi[i]]) - p0, ON_3dPoint(raw.m_V[face.vi[i + 1]]) - p0);
    for (int i = 0; i < k; ++i) {
      normal[static_cast<size_t>(face.vi[i])] += n;
      nbr[static_cast<size_t>(face.vi[i])].insert(face.vi[(i + 1) % k]);
      nbr[static_cast<size_t>(face.vi[(i + 1) % k])].insert(face.vi[i]);
    }
  }
  std::vector<float> mask(static_cast<size_t>(nv), 0.0f);
  for (int v = 0; v < nv; ++v) {
    ON_3dVector n = normal[static_cast<size_t>(v)];
    if (nbr[static_cast<size_t>(v)].empty() || !n.Unitize()) continue;
    ON_3dVector mean(0, 0, 0);
    const ON_3dPoint here(raw.m_V[v]);
    for (const int w : nbr[static_cast<size_t>(v)]) mean += ON_3dPoint(raw.m_V[w]) - here;
    mean /= static_cast<double>(nbr[static_cast<size_t>(v)].size());
    mask[static_cast<size_t>(v)] = static_cast<float>(std::min(1.0, std::max(0.0, gain * (n * mean))));
  }
  return mask;
}

std::optional<MeshEdgeSnap> SnapToMeshEdgeCentres(const Mesh& mesh, const Point3d& cursor, double radius) {
  NeedFinite(cursor, "dino8::kernel::SnapToMeshEdgeCentres: the cursor must be finite");
  const ON_Mesh& raw = mesh.raw();
  std::optional<MeshEdgeSnap> best;
  if (!(radius >= 0.0)) return best;
  for (const auto& e : EdgeFaces(raw)) {
    const ON_3dPoint a(raw.m_V[e.first.first]), b(raw.m_V[e.first.second]);
    if (a.DistanceTo(b) <= 0.0) continue;
    const Point3d mid(0.5 * (a.x + b.x), 0.5 * (a.y + b.y), 0.5 * (a.z + b.z));
    const double d = (mid - cursor).Length();
    if (d <= radius && (!best || d < best->distance)) best = MeshEdgeSnap{mid, d, e.first};
  }
  return best;
}

std::optional<MeshEdgeSnap> SnapToMeshEdgePerpendicular(const Mesh& mesh, const Point3d& from, const Point3d& cursor, double radius) {
  NeedFinite(from, "dino8::kernel::SnapToMeshEdgePerpendicular: the start point must be finite");
  NeedFinite(cursor, "dino8::kernel::SnapToMeshEdgePerpendicular: the cursor must be finite");
  const ON_Mesh& raw = mesh.raw();
  std::optional<MeshEdgeSnap> best;
  if (!(radius >= 0.0)) return best;
  for (const auto& e : EdgeFaces(raw)) {
    const ON_3dPoint a(raw.m_V[e.first.first]), b(raw.m_V[e.first.second]);
    const ON_3dVector ab = b - a;
    const double len2 = ab * ab;
    if (!(len2 > 0.0)) continue;
    const double t = (ON_3dVector(from.x - a.x, from.y - a.y, from.z - a.z) * ab) / len2;
    if (t < 0.0 || t > 1.0) continue;
    const Point3d foot(a.x + t * ab.x, a.y + t * ab.y, a.z + t * ab.z);
    const double d = (foot - cursor).Length();
    if (d <= radius && (!best || d < best->distance)) best = MeshEdgeSnap{foot, d, e.first};
  }
  return best;
}

Point3d SnapToIncrement(const Point3d& start, const Point3d& current, double increment) {
  NeedFinite(start, "dino8::kernel::SnapToIncrement: the start must be finite");
  NeedFinite(current, "dino8::kernel::SnapToIncrement: the point must be finite");
  if (!(std::isfinite(increment) && increment > 0.0)) throw std::invalid_argument("dino8::kernel::SnapToIncrement: the increment must be finite and positive");
  const auto snap = [&](double s, double c) { return s + std::floor((c - s) / increment + 0.5) * increment; };
  return Point3d(snap(start.x, current.x), snap(start.y, current.y), snap(start.z, current.z));
}

std::vector<MeshEdgeKey> SoftEdgesByAngle(const Mesh& mesh, double angle_degrees) {
  if (!(angle_degrees >= 0.0 && angle_degrees <= 180.0)) throw std::invalid_argument("dino8::kernel::SoftEdgesByAngle: the angle must be in [0, 180]");
  const ON_Mesh& raw = mesh.raw();
  std::vector<ON_3dVector> normal(static_cast<size_t>(raw.m_F.Count()), ON_3dVector(0, 0, 0));
  for (int f = 0; f < raw.m_F.Count(); ++f) {
    const ON_MeshFace& face = raw.m_F[f];
    const int k = Corners(face);
    const ON_3dPoint p0(raw.m_V[face.vi[0]]);
    ON_3dVector n(0, 0, 0);
    for (int i = 1; i + 1 < k; ++i) n += ON_CrossProduct(ON_3dPoint(raw.m_V[face.vi[i]]) - p0, ON_3dPoint(raw.m_V[face.vi[i + 1]]) - p0);
    if (n.Unitize()) normal[static_cast<size_t>(f)] = n;
  }
  std::vector<MeshEdgeKey> out;
  for (const auto& e : EdgeFaces(raw)) {
    if (e.second.size() != 2) continue;
    const ON_3dVector &a = normal[static_cast<size_t>(e.second[0])], &b = normal[static_cast<size_t>(e.second[1])];
    if (a.IsZero() || b.IsZero()) continue;
    const double angle = std::acos(std::max(-1.0, std::min(1.0, a * b))) * 180.0 / ON_PI;
    if (angle <= angle_degrees + 1e-9) out.push_back(e.first);
  }
  return out;
}

}  // namespace dino8::kernel
