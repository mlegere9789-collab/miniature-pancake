// Closed-form kernel geometry used by the Rhino-lane rows of the rhinogeom batch (curve and surface drawing helpers, measured
// dimension values). Every function here is small public mathematics: hyperbola construction and its exact rational quadratic arcs,
// extending or trimming two straight curves to their common point, Greville edit points of a NURBS curve, orthogonal projection of
// a NURBS curve onto a plane, end-to-end chains of segments, the length of a polyline curve and the area and centroid of a
// planar polygon.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

#include <opennurbs.h>

#include "dino8/kernel/curve.h"
#include "dino8/kernel/types.h"

namespace dino8::kernel::rhinogeom_calc {

// ---- hyperbola -------------------------------------------------------------------------------------------------------------------
// x^2/a^2 - y^2/b^2 = 1 in the frame (center; transverse, conjugate unit axes).
struct Hyperbola {
  Point3d center;
  Vector3d transverse;  // unit, from the center towards the vertex of branch +1
  Vector3d conjugate;   // unit, perpendicular to the transverse axis, in the plane of the curve
  double a = 0.0;       // distance from the center to a vertex
  double b = 0.0;       // semi conjugate length
};

inline bool UnitFrom(Vector3d v, Vector3d& out) {
  const double len = v.Length();
  if (!(len > 0.0) || !std::isfinite(len)) return false;
  out = v / len;
  return true;
}

// From the two foci and one point of the curve: 2a is the absolute difference of the point's distances to the foci. The plane is the
// one through the foci and the point; the conjugate axis is the in-plane perpendicular of the focal axis, pointing to the point's side.
inline bool HyperbolaFromFociAndPoint(Point3d f1, Point3d f2, Point3d p, Hyperbola& out) {
  Vector3d axis;
  if (!UnitFrom(f2 - f1, axis)) return false;
  const double c = f1.DistanceTo(f2) / 2.0;
  const double a = std::fabs(p.DistanceTo(f1) - p.DistanceTo(f2)) / 2.0;
  if (!(a > 0.0) || !(a < c)) return false;
  const Point3d center = f1 + (f2 - f1) / 2.0;
  Vector3d off = p - center;
  Vector3d perp = off - axis * (off * axis);
  Vector3d conj;
  if (!UnitFrom(perp, conj)) return false;
  out.center = center;
  out.transverse = axis;
  out.conjugate = conj;
  out.a = a;
  out.b = std::sqrt(c * c - a * a);
  return true;
}

// From the two vertices and one focus lying on the line through the vertices (the focus must lie beyond the vertex on its side).
// The conjugate axis is `side_hint` made perpendicular to the transverse axis.
inline bool HyperbolaFromVerticesAndFocus(Point3d v1, Point3d v2, Point3d focus, Vector3d side_hint, Hyperbola& out) {
  Vector3d axis;
  if (!UnitFrom(v2 - v1, axis)) return false;
  const Point3d center = v1 + (v2 - v1) / 2.0;
  const double a = v1.DistanceTo(v2) / 2.0;
  const double c = focus.DistanceTo(center);
  if (!(c > a)) return false;
  Vector3d off = focus - center;
  const Vector3d along = axis * (off * axis);
  if ((off - along).Length() > 1e-9 * c) return false;
  Vector3d perp = side_hint - axis * (side_hint * axis);
  Vector3d conj;
  if (!UnitFrom(perp, conj)) return false;
  out.center = center;
  out.transverse = axis;
  out.conjugate = conj;
  out.a = a;
  out.b = std::sqrt(c * c - a * a);
  return true;
}

// From the coefficients of x^2/A - y^2/B = 1 (A = a^2, B = b^2, both positive) in the frame given by a center and the transverse and in-plane directions.
inline bool HyperbolaFromCoefficients(Point3d center, Vector3d transverse_dir, Vector3d in_plane_hint, double coeff_a, double coeff_b,
                                      Hyperbola& out) {
  if (!(coeff_a > 0.0) || !(coeff_b > 0.0)) return false;
  Vector3d axis;
  if (!UnitFrom(transverse_dir, axis)) return false;
  Vector3d perp = in_plane_hint - axis * (in_plane_hint * axis);
  Vector3d conj;
  if (!UnitFrom(perp, conj)) return false;
  out.center = center;
  out.transverse = axis;
  out.conjugate = conj;
  out.a = std::sqrt(coeff_a);
  out.b = std::sqrt(coeff_b);
  return true;
}

// The arc of branch `branch` (+1 or -1) between the parameters -r and r of (+-a cosh r, b sinh r): an exact rational quadratic
// Bezier (weights 1, cosh r, 1; middle point on the transverse axis at a / cosh r), domain [0, 1].
inline bool HyperbolaArc(const Hyperbola& h, int branch, double r, NurbsCurve& out) {
  if (branch != 1 && branch != -1) return false;
  if (!(r > 0.0) || !std::isfinite(r) || r > 50.0) return false;
  const double ch = std::cosh(r), sh = std::sinh(r);
  const double s = static_cast<double>(branch);
  const Point3d p0 = h.center + h.transverse * (s * h.a * ch) - h.conjugate * (h.b * sh);
  const Point3d p1 = h.center + h.transverse * (s * h.a / ch);
  const Point3d p2 = h.center + h.transverse * (s * h.a * ch) + h.conjugate * (h.b * sh);
  ON_NurbsCurve nurbs(3, true, 3, 3);
  nurbs.SetCV(0, ON_4dPoint(p0.x, p0.y, p0.z, 1.0));
  nurbs.SetCV(1, ON_4dPoint(p1.x * ch, p1.y * ch, p1.z * ch, ch));
  nurbs.SetCV(2, ON_4dPoint(p2.x, p2.y, p2.z, 1.0));
  nurbs.SetKnot(0, 0.0);
  nurbs.SetKnot(1, 0.0);
  nurbs.SetKnot(2, 1.0);
  nurbs.SetKnot(3, 1.0);
  out.raw() = nurbs;
  return true;
}

// ---- extending or trimming two straight curves to meet -----------------------------------------------------------------------------
struct MeetResult {
  bool ok = false;
  Point3d point;           // the common point
  Point3d a0, a1, b0, b1;  // the new end points of the two lines (one end of each moved to `point`, the other unchanged)
  int moved_a = -1;        // which end of the first line moved (0 or 1)
  int moved_b = -1;
};

// The end nearer to `point` moves (a tie moves end 0). Lines that are parallel (cross product of the directions <= 1e-12 of their
// lengths) or farther apart than `tolerance` do not meet and are refused.
inline MeetResult MeetLines(Point3d a0, Point3d a1, Point3d b0, Point3d b1, double tolerance) {
  MeetResult r;
  const Vector3d da = a1 - a0, db = b1 - b0;
  const Vector3d w = a0 - b0;
  const double aa = da * da, bb = db * db, ab = da * db, aw = da * w, bw = db * w;
  const double denom = aa * bb - ab * ab;
  if (!(aa > 0.0) || !(bb > 0.0)) return r;
  if (!(denom > 1e-24 * aa * bb)) return r;
  const double s = (ab * bw - bb * aw) / denom;
  const double t = (aa * bw - ab * aw) / denom;
  const Point3d pa = a0 + da * s;
  const Point3d pb = b0 + db * t;
  if (pa.DistanceTo(pb) > tolerance) return r;
  r.point = pa + (pb - pa) / 2.0;
  r.moved_a = a0.DistanceTo(r.point) <= a1.DistanceTo(r.point) ? 0 : 1;
  r.moved_b = b0.DistanceTo(r.point) <= b1.DistanceTo(r.point) ? 0 : 1;
  r.a0 = r.moved_a == 0 ? r.point : a0;
  r.a1 = r.moved_a == 1 ? r.point : a1;
  r.b0 = r.moved_b == 0 ? r.point : b0;
  r.b1 = r.moved_b == 1 ? r.point : b1;
  r.ok = true;
  return r;
}

// ---- edit points and projection of NURBS curves ------------------------------------------------------------------------------------
// The edit points of a NURBS curve whose Greville abscissae all lie in its domain (a clamped curve): the curve at its Greville abscissae g_i = (K_i + ... + K_(i+p-1)) / p over the
// knot vector as stored (p = degree, p - 1 + cv_count knots).
inline bool GrevilleEditPoints(const NurbsCurve& curve, std::vector<Point3d>& out) {
  out.clear();
  const int p = curve.Degree();
  const int n = curve.ControlPointCount();
  if (p < 1 || n < p + 1) return false;
  for (int i = 0; i < n; ++i) {
    double g = 0.0;
    for (int j = 0; j < p; ++j) g += curve.KnotAt(i + j);
    g /= static_cast<double>(p);
    if (g < curve.Domain().min || g > curve.Domain().max) {
      out.clear();
      return false;
    }
    out.push_back(curve.PointAt(g));
  }
  return true;
}

// The control points as points, in order (the Euclidean position of each, weights ignored).
inline std::vector<Point3d> ControlPointsAsPoints(const NurbsCurve& curve) {
  std::vector<Point3d> out;
  for (int i = 0; i < curve.ControlPointCount(); ++i) out.push_back(curve.ControlPointAt(i));
  return out;
}

// Orthogonal projection of the curve onto the plane through `origin` with normal `normal`: every control point moves along the
// normal onto the plane; weights, knots and degree are kept (an affine map of the control polygon is exact for a NURBS curve).
inline bool ProjectCurveToPlane(const NurbsCurve& curve, Point3d origin, Vector3d normal, NurbsCurve& out) {
  Vector3d n;
  if (!UnitFrom(normal, n)) return false;
  ON_NurbsCurve nurbs = curve.raw();
  for (int i = 0; i < nurbs.CVCount(); ++i) {
    ON_3dPoint p;
    nurbs.GetCV(i, p);
    const double dist = (p - origin) * n;
    const ON_3dPoint moved = p - n * dist;
    if (nurbs.IsRational()) {
      const double w = nurbs.Weight(i);
      nurbs.SetCV(i, ON_4dPoint(moved.x * w, moved.y * w, moved.z * w, w));
    } else {
      nurbs.SetCV(i, moved);
    }
  }
  out.raw() = nurbs;
  return true;
}

// ---- chains of segments -----------------------------------------------------------------------------------------------------------
struct EndPair {
  Point3d start, end;
};

// Groups curves into chains: two curves are linked when an end of one is within `tolerance` (inclusive) of an end of the other;
// a chain is a connected set. Chains list their members in increasing index and are ordered by their smallest member.
inline std::vector<std::vector<int>> ChainCurves(const std::vector<EndPair>& ends, double tolerance) {
  const int n = static_cast<int>(ends.size());
  std::vector<int> group(static_cast<std::size_t>(n));
  for (int i = 0; i < n; ++i) group[static_cast<std::size_t>(i)] = i;
  for (int i = 0; i < n; ++i) {
    for (int j = i + 1; j < n; ++j) {
      const EndPair& x = ends[static_cast<std::size_t>(i)];
      const EndPair& y = ends[static_cast<std::size_t>(j)];
      const bool touch = x.start.DistanceTo(y.start) <= tolerance || x.start.DistanceTo(y.end) <= tolerance ||
                         x.end.DistanceTo(y.start) <= tolerance || x.end.DistanceTo(y.end) <= tolerance;
      if (!touch) continue;
      const int gi = group[static_cast<std::size_t>(i)], gj = group[static_cast<std::size_t>(j)];
      if (gi == gj) continue;
      for (int k = 0; k < n; ++k)
        if (group[static_cast<std::size_t>(k)] == gj) group[static_cast<std::size_t>(k)] = gi;
    }
  }
  std::vector<std::vector<int>> chains;
  std::vector<int> seen;
  for (int i = 0; i < n; ++i) {
    const int g = group[static_cast<std::size_t>(i)];
    if (std::find(seen.begin(), seen.end(), g) != seen.end()) continue;
    seen.push_back(g);
    std::vector<int> members;
    for (int k = 0; k < n; ++k)
      if (group[static_cast<std::size_t>(k)] == g) members.push_back(k);
    chains.push_back(members);
  }
  return chains;
}

// ---- measured values --------------------------------------------------------------------------------------------------------------
// The length of a curve of degree 1: the sum of the lengths of its straight pieces between control points.
inline bool PolylineCurveLength(const NurbsCurve& curve, double& out) {
  out = 0.0;
  if (curve.Degree() != 1) return false;
  for (int i = 0; i + 1 < curve.ControlPointCount(); ++i) out += curve.ControlPointAt(i).DistanceTo(curve.ControlPointAt(i + 1));
  return true;
}

struct PolygonProperties {
  double area = 0.0;
  Point3d centroid;
};

// Area and centroid of a closed planar polygon (vertices in order, the closing edge implied; a repeated last vertex is dropped) in
// space: the area is half the length of the sum of the cross products of consecutive vertices, taken about the first vertex; the
// centroid is the area-weighted mean of the fan triangles. Refused when fewer than 3 vertices remain, when a vertex is farther than
// `tolerance` from the plane through the vertices, or when the area is 0.
inline bool PlanarPolygonProperties(std::vector<Point3d> pts, double tolerance, PolygonProperties& out) {
  if (pts.size() >= 2 && pts.front().DistanceTo(pts.back()) == 0.0) pts.pop_back();
  const std::size_t n = pts.size();
  if (n < 3) return false;
  Vector3d normal(0, 0, 0);
  for (std::size_t i = 1; i + 1 < n; ++i) normal = normal + ON_CrossProduct(pts[i] - pts[0], pts[i + 1] - pts[0]) / 2.0;
  const double area = normal.Length();
  if (!(area > 0.0)) return false;
  const Vector3d unit = normal / area;
  for (std::size_t i = 0; i < n; ++i)
    if (std::fabs((pts[i] - pts[0]) * unit) > tolerance) return false;
  Vector3d weighted(0, 0, 0);
  for (std::size_t i = 1; i + 1 < n; ++i) {
    const Vector3d u = pts[i] - pts[0], v = pts[i + 1] - pts[0];
    const double s = (ON_CrossProduct(u, v) / 2.0) * unit;
    weighted = weighted + (u + v) * (s / 3.0);
  }
  out.area = area;
  out.centroid = pts[0] + weighted / area;
  return true;
}

}  // namespace dino8::kernel::rhinogeom_calc
