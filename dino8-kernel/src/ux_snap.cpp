#include "dino8/kernel/ux_snap.h"

#include <algorithm>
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

namespace {

const double kTwoPi = 6.283185307179586476925286766559;
const double kHalfPi = 1.5707963267948966192313216916398;
const double kEps = 1e-9;

// A circle or arc as plane axes (unit, perpendicular, right-handed with the direction of travel), centre, radius, start angle and sweep.
struct ArcShape {
  ON_3dPoint c;
  ON_3dVector x, y, n;
  double r = 0.0;
  double a0 = 0.0;
  double sweep = 0.0;
  bool full = false;
};

bool ToArc(const CurveClassification& k, ArcShape& a) {
  if (k.kind != CurveKind::Arc && k.kind != CurveKind::Circle) return false;
  a.c = k.arc.Center();
  a.x = k.arc.Plane().xaxis;
  a.y = k.arc.Plane().yaxis;
  a.n = k.arc.Plane().zaxis;
  a.r = k.arc.Radius();
  a.full = k.kind == CurveKind::Circle;
  a.a0 = k.arc.Domain()[0];
  a.sweep = a.full ? kTwoPi : k.arc.AngleRadians();
  return a.r > 0.0;
}

// True if the angle `theta` (in the arc's own plane angles) lies on the arc, its end points included.
bool OnArc(const ArcShape& a, double theta) {
  if (a.full) return true;
  double d = std::fmod(theta - a.a0, kTwoPi);
  if (d < 0.0) d += kTwoPi;
  if (d > kTwoPi - kEps) d = 0.0;
  return d <= a.sweep + kEps;
}

ON_3dPoint OnCircle(const ArcShape& a, double theta) { return a.c + (std::cos(theta) * a.r) * a.x + (std::sin(theta) * a.r) * a.y; }

// The angle of a point of the plane of the circle, from the centre.
double AngleOf(const ArcShape& a, ON_3dVector v) { return std::atan2(v * a.y, v * a.x); }

ON_3dVector ToVec(Point3d p) { return ON_3dVector(p.x, p.y, p.z); }

}  // namespace

std::optional<SnapHit> SnapToQuadrants(const std::vector<NurbsCurve>& curves, Point3d cursor, double radius, ON_3dVector ref_x) {
  std::vector<Cand> c;
  for (size_t i = 0; i < curves.size(); ++i) {
    for (const CurveSegment& seg : curves[i].Segments()) {
      ArcShape a;
      if (!ToArc(seg.shape, a)) continue;
      ON_3dVector u = ref_x - (ref_x * a.n) * a.n;
      if (u.Length() < kEps) {
        const ON_3dVector wy(0, 1, 0);
        u = wy - (wy * a.n) * a.n;
      }
      if (!u.Unitize()) continue;
      const ON_3dVector v = ON_CrossProduct(a.n, u);
      for (int k = 0; k < 4; ++k) {
        const double theta = AngleOf(a, u) + k * kHalfPi;
        if (!OnArc(a, theta)) continue;
        const ON_3dPoint p = a.c + ((k == 0 ? 1.0 : k == 2 ? -1.0 : 0.0) * a.r) * u + ((k == 1 ? 1.0 : k == 3 ? -1.0 : 0.0) * a.r) * v;
        c.push_back({p, Dist(p, cursor), static_cast<int>(i), k});
      }
    }
  }
  return Best(SnapKind::Quadrant, c, radius);
}

std::optional<SnapHit> SnapToMidpoints(const std::vector<NurbsCurve>& curves, Point3d cursor, double radius) {
  std::vector<Cand> c;
  for (size_t i = 0; i < curves.size(); ++i) {
    const std::vector<CurveSegment> segs = curves[i].Segments();
    for (size_t s = 0; s < segs.size(); ++s) {
      const CurveSegment& seg = segs[s];
      ON_3dPoint p;
      ArcShape a;
      if (seg.shape.kind == CurveKind::Line) {
        p = 0.5 * (seg.shape.line.from + seg.shape.line.to);
      } else if (ToArc(seg.shape, a)) {
        p = OnCircle(a, a.a0 + 0.5 * a.sweep);
      } else {
        // Halfway along the length: chord lengths over 2000 equal parameter steps, then the parameter interpolated at half the total.
        const int steps = 2000;
        std::vector<double> acc(steps + 1, 0.0);
        Point3d prev = curves[i].PointAt(seg.t0);
        for (int n = 1; n <= steps; ++n) {
          const Point3d cur = curves[i].PointAt(seg.t0 + (seg.t1 - seg.t0) * n / steps);
          acc[n] = acc[n - 1] + Dist(prev, cur);
          prev = cur;
        }
        const double half = 0.5 * acc[steps];
        int n = 1;
        while (n < steps && acc[n] < half) ++n;
        const double span = acc[n] - acc[n - 1];
        const double frac = span > 0.0 ? (half - acc[n - 1]) / span : 0.0;
        p = curves[i].PointAt(seg.t0 + (seg.t1 - seg.t0) * (n - 1 + frac) / steps);
      }
      c.push_back({p, Dist(p, cursor), static_cast<int>(i), static_cast<int>(s)});
    }
  }
  return Best(SnapKind::Mid, c, radius);
}

std::optional<SnapHit> SnapPerpendicular(const std::vector<NurbsCurve>& curves, Point3d base, Point3d cursor, double radius) {
  std::vector<Cand> c;
  for (size_t i = 0; i < curves.size(); ++i) {
    const std::vector<CurveSegment> segs = curves[i].Segments();
    for (size_t s = 0; s < segs.size(); ++s) {
      const CurveClassification& k = segs[s].shape;
      ArcShape a;
      if (k.kind == CurveKind::Line) {
        const ON_3dVector d = k.line.to - k.line.from;
        const double len2 = d * d;
        if (len2 <= 0.0) continue;
        const double t = ((base - k.line.from) * d) / len2;
        if (t < -kEps || t > 1.0 + kEps) continue;
        const ON_3dPoint p = k.line.from + t * d;
        c.push_back({p, Dist(p, cursor), static_cast<int>(i), static_cast<int>(s)});
      } else if (ToArc(k, a)) {
        const ON_3dVector q = ToVec(base) - ToVec(a.c);
        const ON_3dVector in_plane = q - (q * a.n) * a.n;
        if (in_plane.Length() < kEps) continue;
        const double phi = AngleOf(a, in_plane);
        for (int side = 0; side < 2; ++side) {
          const double theta = phi + side * 0.5 * kTwoPi;
          if (!OnArc(a, theta)) continue;
          const ON_3dPoint p = OnCircle(a, theta);
          c.push_back({p, Dist(p, cursor), static_cast<int>(i), static_cast<int>(s)});
        }
      }
    }
  }
  return Best(SnapKind::Perpendicular, c, radius);
}

std::optional<SnapHit> SnapTangent(const std::vector<NurbsCurve>& curves, Point3d base, Point3d cursor, double radius) {
  std::vector<Cand> c;
  for (size_t i = 0; i < curves.size(); ++i) {
    const std::vector<CurveSegment> segs = curves[i].Segments();
    for (size_t s = 0; s < segs.size(); ++s) {
      ArcShape a;
      if (!ToArc(segs[s].shape, a)) continue;
      const ON_3dVector q = ToVec(base) - ToVec(a.c);
      const ON_3dVector in_plane = q - (q * a.n) * a.n;
      const double d = in_plane.Length();
      if (d < a.r - kEps * std::max(1.0, a.r)) continue;
      const double phi = AngleOf(a, in_plane);
      const double alpha = d <= a.r ? 0.0 : std::acos(a.r / d);
      for (int side = 0; side < (alpha == 0.0 ? 1 : 2); ++side) {
        const double theta = phi + (side == 0 ? alpha : -alpha);
        if (!OnArc(a, theta)) continue;
        const ON_3dPoint p = OnCircle(a, theta);
        c.push_back({p, Dist(p, cursor), static_cast<int>(i), static_cast<int>(s)});
      }
    }
  }
  return Best(SnapKind::Tangent, c, radius);
}

namespace {

// Intersection points of two segments (line / arc / circle shapes only); empty for anything else.
void IntersectShapes(const CurveClassification& p, const CurveClassification& q, std::vector<ON_3dPoint>& out) {
  ArcShape a, b;
  const bool pl = p.kind == CurveKind::Line, ql = q.kind == CurveKind::Line;
  const bool pa = ToArc(p, a), qa = ToArc(q, b);
  if (pl && ql) {
    const ON_3dVector d1 = p.line.to - p.line.from, d2 = q.line.to - q.line.from;
    const ON_3dVector n = ON_CrossProduct(d1, d2);
    const double n2 = n * n;
    if (n2 <= 1e-18 * std::max(1.0, (d1 * d1) * (d2 * d2))) return;
    const ON_3dVector w = q.line.from - p.line.from;
    const double t = ON_CrossProduct(w, d2) * n / n2;
    const double u = ON_CrossProduct(w, d1) * n / n2;
    if (t < -kEps || t > 1.0 + kEps || u < -kEps || u > 1.0 + kEps) return;
    const ON_3dPoint p1 = p.line.from + t * d1, p2 = q.line.from + u * d2;
    if (p1.DistanceTo(p2) > 1e-7) return;
    out.push_back(0.5 * (p1 + p2));
  } else if ((pl && qa) || (pa && ql)) {
    const CurveClassification& lc = pl ? p : q;
    const ArcShape& ar = pl ? b : a;
    const ON_3dVector d = lc.line.to - lc.line.from;
    const double len2 = d * d;
    if (len2 <= 0.0) return;
    const double dn = d * ar.n;
    const double h0 = (lc.line.from - ar.c) * ar.n;   // height of the line's start above the plane of the circle
    if (std::fabs(dn) > kEps * std::sqrt(len2)) {
      const double t = -h0 / dn;
      if (t < -kEps || t > 1.0 + kEps) return;
      const ON_3dPoint pt = lc.line.from + t * d;
      if (std::fabs((pt - ar.c).Length() - ar.r) > 1e-7 * std::max(1.0, ar.r)) return;
      if (!OnArc(ar, AngleOf(ar, pt - ar.c))) return;
      out.push_back(pt);
    } else {
      if (std::fabs(h0) > 1e-7) return;
      const ON_3dVector f = lc.line.from - ar.c;
      const double qa2 = len2, qb = 2.0 * (d * f), qc = f * f - ar.r * ar.r;
      double disc = qb * qb - 4.0 * qa2 * qc;
      if (disc < -1e-9 * std::max(1.0, qb * qb)) return;
      if (disc < 0.0) disc = 0.0;
      const double root = std::sqrt(disc);
      const int roots = root <= 1e-9 * std::max(1.0, std::fabs(qb)) ? 1 : 2;
      for (int k = 0; k < roots; ++k) {
        const double t = (-qb + (k == 0 ? 1.0 : -1.0) * root) / (2.0 * qa2);
        if (t < -kEps || t > 1.0 + kEps) continue;
        const ON_3dPoint pt = lc.line.from + t * d;
        if (OnArc(ar, AngleOf(ar, pt - ar.c))) out.push_back(pt);
      }
    }
  } else if (pa && qa) {
    if (ON_CrossProduct(a.n, b.n).Length() > 1e-7) return;
    const ON_3dVector cc = b.c - a.c;
    if (std::fabs(cc * a.n) > 1e-7) return;
    const double d = cc.Length();
    if (d < kEps) return;
    if (d > a.r + b.r + 1e-9 * std::max(1.0, a.r + b.r) || d < std::fabs(a.r - b.r) - 1e-9 * std::max(1.0, a.r + b.r)) return;
    const double along = (a.r * a.r - b.r * b.r + d * d) / (2.0 * d);
    double h2 = a.r * a.r - along * along;
    if (h2 < 0.0) h2 = 0.0;
    const double h = std::sqrt(h2);
    const ON_3dVector e = cc / d;
    const ON_3dVector perp = ON_CrossProduct(a.n, e);
    const int pts = h <= 1e-9 * std::max(1.0, a.r) ? 1 : 2;
    for (int k = 0; k < pts; ++k) {
      const ON_3dPoint pt = a.c + along * e + (k == 0 ? h : -h) * perp;
      if (OnArc(a, AngleOf(a, pt - a.c)) && OnArc(b, AngleOf(b, pt - b.c))) out.push_back(pt);
    }
  }
}

}  // namespace

std::optional<SnapHit> SnapToIntersections(const std::vector<NurbsCurve>& curves, Point3d cursor, double radius) {
  std::vector<Cand> c;
  std::vector<std::vector<CurveSegment>> segs;
  for (const NurbsCurve& k : curves) segs.push_back(k.Segments());
  for (size_t i = 0; i < curves.size(); ++i) {
    for (size_t j = i + 1; j < curves.size(); ++j) {
      for (const CurveSegment& sa : segs[i]) {
        for (const CurveSegment& sb : segs[j]) {
          std::vector<ON_3dPoint> pts;
          IntersectShapes(sa.shape, sb.shape, pts);
          for (const ON_3dPoint& p : pts) c.push_back({p, Dist(p, cursor), static_cast<int>(i), static_cast<int>(j)});
        }
      }
    }
  }
  return Best(SnapKind::Intersection, c, radius);
}

Point3d SnapBetween(Point3d a, Point3d b) { return Point3d(0.5 * (a.x + b.x), 0.5 * (a.y + b.y), 0.5 * (a.z + b.z)); }

}  // namespace dino8::kernel::ux
