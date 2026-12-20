#include "dino8/kernel/ux_snap.h"

#include <cmath>

namespace dino8::kernel::ux {

namespace {

struct Cand {
  Point3d point;
  double distance;
  int source;
  int detail;
};

double Dist(Point3d a, Point3d b) { return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z)); }

// The nearest candidate within the radius; the first of equals.
std::optional<SnapHit> Best(SnapKind kind, const std::vector<Cand>& cands, double radius) {
  if (radius < 0.0) return std::nullopt;
  const Cand* best = nullptr;
  for (const Cand& c : cands) {
    if (c.distance <= radius && (best == nullptr || c.distance < best->distance)) best = &c;
  }
  if (best == nullptr) return std::nullopt;
  SnapHit h;
  h.kind = kind;
  h.point = best->point;
  h.distance = best->distance;
  h.source = best->source;
  h.detail = best->detail;
  return h;
}

}  // namespace

std::optional<SnapHit> SnapToPoints(const std::vector<Point3d>& points, Point3d cursor, double radius) {
  std::vector<Cand> c;
  for (size_t i = 0; i < points.size(); ++i) c.push_back({points[i], Dist(points[i], cursor), static_cast<int>(i), -1});
  return Best(SnapKind::Point, c, radius);
}

std::optional<SnapHit> SnapToMeshVertices(const Mesh& mesh, Point3d cursor, double radius) {
  std::vector<Cand> c;
  const ON_Mesh& m = mesh.raw();
  for (int i = 0; i < m.m_V.Count(); ++i) {
    const Point3d p(m.m_V[i].x, m.m_V[i].y, m.m_V[i].z);
    c.push_back({p, Dist(p, cursor), 0, i});
  }
  return Best(SnapKind::Vertex, c, radius);
}

std::optional<SnapHit> SnapToCurveEnds(const std::vector<NurbsCurve>& curves, Point3d cursor, double radius) {
  std::vector<Cand> c;
  for (size_t i = 0; i < curves.size(); ++i) {
    const Interval d = curves[i].Domain();
    const Point3d a = curves[i].PointAt(d.min);
    c.push_back({a, Dist(a, cursor), static_cast<int>(i), 0});
    if (!curves[i].IsClosed()) {
      const Point3d b = curves[i].PointAt(d.max);
      c.push_back({b, Dist(b, cursor), static_cast<int>(i), 1});
    }
  }
  return Best(SnapKind::End, c, radius);
}

std::optional<SnapHit> SnapToCurveKnots(const std::vector<NurbsCurve>& curves, Point3d cursor, double radius) {
  std::vector<Cand> c;
  for (size_t i = 0; i < curves.size(); ++i) {
    const Interval d = curves[i].Domain();
    int index = 0;
    double last = 0.0;
    bool have = false;
    for (int k = 0; k < curves[i].KnotCount(); ++k) {
      const double t = curves[i].KnotAt(k);
      if (t < d.min || t > d.max) continue;
      if (have && t == last) continue;
      have = true;
      last = t;
      const Point3d p = curves[i].PointAt(t);
      c.push_back({p, Dist(p, cursor), static_cast<int>(i), index++});
    }
  }
  return Best(SnapKind::Knot, c, radius);
}

std::optional<SnapHit> SnapToNearestOnCurves(const std::vector<NurbsCurve>& curves, Point3d cursor, double radius) {
  std::vector<Cand> c;
  for (size_t i = 0; i < curves.size(); ++i) {
    const Point3d p = curves[i].ClosestPoint(cursor);
    c.push_back({p, Dist(p, cursor), static_cast<int>(i), -1});
  }
  return Best(SnapKind::Near, c, radius);
}

std::optional<SnapHit> SnapToCurveCentres(const std::vector<NurbsCurve>& curves, Point3d cursor, double radius) {
  std::vector<Cand> c;
  for (size_t i = 0; i < curves.size(); ++i) {
    const CurveClassification k = curves[i].Classify();
    if (k.kind != CurveKind::Arc && k.kind != CurveKind::Circle) continue;
    const Point3d on_curve = curves[i].ClosestPoint(cursor);
    c.push_back({k.arc.Center(), Dist(on_curve, cursor), static_cast<int>(i), -1});
  }
  return Best(SnapKind::Center, c, radius);
}

Point3d SnapBetween(Point3d a, Point3d b) { return Point3d(0.5 * (a.x + b.x), 0.5 * (a.y + b.y), 0.5 * (a.z + b.z)); }

}  // namespace dino8::kernel::ux
