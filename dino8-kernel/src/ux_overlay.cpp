#include "dino8/kernel/ux_overlay.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <utility>

namespace dino8::kernel::ux {

namespace {

const double kPi = 3.14159265358979323846;
const double kTiny = 1e-12;

// The Newell vector of a polygon: its normal times twice its area.
Vector3d NewellVector(const OverlayMesh& m, const std::vector<int>& f) {
  Vector3d n(0, 0, 0);
  const size_t k = f.size();
  for (size_t i = 0; i < k; ++i) {
    const Point3d& a = m.vertices[static_cast<size_t>(f[i])];
    const Point3d& b = m.vertices[static_cast<size_t>(f[(i + 1) % k])];
    n.x += (a.y - b.y) * (a.z + b.z);
    n.y += (a.z - b.z) * (a.x + b.x);
    n.z += (a.x - b.x) * (a.y + b.y);
  }
  return n;
}

double AngleBetweenDegrees(const Vector3d& a, const Vector3d& b) {
  double c = (a * b) / (a.Length() * b.Length());
  c = std::max(-1.0, std::min(1.0, c));
  return std::acos(c) * 180.0 / kPi;
}

}  // namespace

bool IsValidOverlayMesh(const OverlayMesh& m) {
  for (const Point3d& p : m.vertices) if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) return false;
  for (const std::vector<int>& f : m.faces) {
    if (f.size() < 3) return false;
    for (int i : f) if (i < 0 || static_cast<size_t>(i) >= m.vertices.size()) return false;
  }
  return true;
}

std::optional<std::vector<EdgeLabel>> EdgeLengthLabels(const OverlayMesh& m, double scale, int decimals) {
  if (!IsValidOverlayMesh(m) || !(scale > 0.0) || !std::isfinite(scale) || decimals < 0 || decimals > 8) return std::nullopt;
  std::map<std::pair<int, int>, int> edges;
  for (const std::vector<int>& f : m.faces) {
    for (size_t i = 0; i < f.size(); ++i) {
      const int a = f[i], b = f[(i + 1) % f.size()];
      if (a == b) continue;
      edges[{std::min(a, b), std::max(a, b)}] = 1;
    }
  }
  std::vector<EdgeLabel> out;
  for (const auto& e : edges) {
    const Point3d& p = m.vertices[static_cast<size_t>(e.first.first)];
    const Point3d& q = m.vertices[static_cast<size_t>(e.first.second)];
    EdgeLabel l;
    l.a = e.first.first;
    l.b = e.first.second;
    l.at = Point3d(0.5 * (p.x + q.x), 0.5 * (p.y + q.y), 0.5 * (p.z + q.z));
    l.length = p.DistanceTo(q) * scale;
    char buf[64];
    std::snprintf(buf, sizeof buf, "%.*f", decimals, l.length);
    l.text = buf;
    out.push_back(l);
  }
  return out;
}

std::optional<std::vector<NormalLine>> NormalLines(const OverlayMesh& m, NormalKind kind, double length) {
  if (!IsValidOverlayMesh(m) || !(length > 0.0) || !std::isfinite(length)) return std::nullopt;
  std::vector<NormalLine> out;
  if (kind == NormalKind::Face) {
    for (size_t fi = 0; fi < m.faces.size(); ++fi) {
      const std::vector<int>& f = m.faces[fi];
      const Vector3d n = NewellVector(m, f);
      const double len = n.Length();
      if (!(len > kTiny)) continue;
      Vector3d centre(0, 0, 0);
      for (int i : f) centre += Vector3d(m.vertices[static_cast<size_t>(i)]);
      centre /= static_cast<double>(f.size());
      NormalLine l;
      l.source = static_cast<int>(fi);
      l.from = Point3d(centre.x, centre.y, centre.z);
      l.to = l.from + n * (length / len);
      out.push_back(l);
    }
  } else {
    std::vector<Vector3d> sum(m.vertices.size(), Vector3d(0, 0, 0));
    for (const std::vector<int>& f : m.faces) {
      const Vector3d n = NewellVector(m, f);
      for (int i : f) sum[static_cast<size_t>(i)] += n;
    }
    for (size_t vi = 0; vi < m.vertices.size(); ++vi) {
      const double len = sum[vi].Length();
      if (!(len > kTiny)) continue;
      NormalLine l;
      l.source = static_cast<int>(vi);
      l.from = m.vertices[vi];
      l.to = l.from + sum[vi] * (length / len);
      out.push_back(l);
    }
  }
  return out;
}

std::optional<std::vector<std::vector<double>>> FaceAngles(const OverlayMesh& m) {
  if (!IsValidOverlayMesh(m)) return std::nullopt;
  std::vector<std::vector<double>> out;
  for (const std::vector<int>& f : m.faces) {
    std::vector<double> angles;
    const size_t k = f.size();
    for (size_t i = 0; i < k; ++i) {
      const Point3d& cur = m.vertices[static_cast<size_t>(f[i])];
      const Vector3d u = m.vertices[static_cast<size_t>(f[(i + k - 1) % k])] - cur;
      const Vector3d w = m.vertices[static_cast<size_t>(f[(i + 1) % k])] - cur;
      angles.push_back(u.Length() > 0.0 && w.Length() > 0.0 ? AngleBetweenDegrees(u, w) : 0.0);
    }
    out.push_back(angles);
  }
  return out;
}

std::optional<std::vector<SharpEdge>> SharpEdges(const OverlayMesh& m, double threshold_degrees) {
  if (!IsValidOverlayMesh(m) || !(threshold_degrees >= 0.0 && threshold_degrees <= 180.0)) return std::nullopt;
  struct Use { int face; int dir; };   // dir +1: the face goes from the smaller to the larger index
  std::map<std::pair<int, int>, std::vector<Use>> edges;
  for (size_t fi = 0; fi < m.faces.size(); ++fi) {
    const std::vector<int>& f = m.faces[fi];
    for (size_t i = 0; i < f.size(); ++i) {
      const int a = f[i], b = f[(i + 1) % f.size()];
      if (a == b) continue;
      edges[{std::min(a, b), std::max(a, b)}].push_back(Use{static_cast<int>(fi), a < b ? 1 : -1});
    }
  }
  std::vector<SharpEdge> out;
  for (const auto& e : edges) {
    if (e.second.size() != 2 || e.second[0].face == e.second[1].face) continue;
    Vector3d n1 = NewellVector(m, m.faces[static_cast<size_t>(e.second[0].face)]);
    Vector3d n2 = NewellVector(m, m.faces[static_cast<size_t>(e.second[1].face)]);
    if (!(n1.Length() > kTiny) || !(n2.Length() > kTiny)) continue;
    if (e.second[0].dir == e.second[1].dir) n2 = -n2;
    const double angle = AngleBetweenDegrees(n1, n2);
    if (angle > threshold_degrees) out.push_back(SharpEdge{e.first.first, e.first.second, angle});
  }
  return out;
}

std::optional<std::vector<FaceDistortionResult>> FaceDistortion(const OverlayMesh& m, double threshold_degrees) {
  if (!IsValidOverlayMesh(m) || !(threshold_degrees >= 0.0 && threshold_degrees <= 180.0)) return std::nullopt;
  std::vector<FaceDistortionResult> out;
  for (size_t fi = 0; fi < m.faces.size(); ++fi) {
    const std::vector<int>& f = m.faces[fi];
    const Point3d& p0 = m.vertices[static_cast<size_t>(f[0])];
    std::vector<Vector3d> normals;
    for (size_t i = 1; i + 1 < f.size(); ++i) {
      const Vector3d n = ON_CrossProduct(m.vertices[static_cast<size_t>(f[i])] - p0, m.vertices[static_cast<size_t>(f[i + 1])] - p0);
      if (n.Length() > kTiny) normals.push_back(n);
    }
    double worst = 0.0;
    for (size_t i = 0; i < normals.size(); ++i) {
      for (size_t j = i + 1; j < normals.size(); ++j) worst = std::max(worst, AngleBetweenDegrees(normals[i], normals[j]));
    }
    out.push_back(FaceDistortionResult{static_cast<int>(fi), worst, worst > threshold_degrees});
  }
  return out;
}

}  // namespace dino8::kernel::ux
