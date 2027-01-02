#include "dino8/kernel/mesh_sq15.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>
#include <stdexcept>
#include <tuple>

namespace dino8::kernel {
namespace {

[[noreturn]] void Bad(const char* fn, const char* why) {
  throw std::invalid_argument(std::string("dino8::kernel::") + fn + ": " + why);
}

}  // namespace

Mesh MakeQuadSphereMesh(int cuts, double radius) {
  if (cuts < 1 || cuts > 256) Bad("MakeQuadSphereMesh", "cuts must be between 1 and 256");
  if (!std::isfinite(radius) || !(radius > 0.0)) Bad("MakeQuadSphereMesh", "radius must be finite and positive");
  Mesh out;
  ON_Mesh& m = out.raw();
  const int n = cuts;
  std::map<std::tuple<int, int, int>, int> id;
  for (int z = 0; z <= n; ++z)
    for (int y = 0; y <= n; ++y)
      for (int x = 0; x <= n; ++x) {
        if (x != 0 && x != n && y != 0 && y != n && z != 0 && z != n) continue;
        const double px = 2.0 * x / n - 1.0, py = 2.0 * y / n - 1.0, pz = 2.0 * z / n - 1.0;
        const double s = radius / std::sqrt(px * px + py * py + pz * pz);
        id[{x, y, z}] = m.m_V.Count();
        m.m_V.Append(ON_3fPoint(static_cast<float>(px * s), static_cast<float>(py * s), static_cast<float>(pz * s)));
      }
  const auto at = [&](int axis, int a, int u, int v) {
    int c[3];
    c[axis] = a;
    c[(axis + 1) % 3] = u;
    c[(axis + 2) % 3] = v;
    return id.at({c[0], c[1], c[2]});
  };
  for (int side = 0; side < 6; ++side) {
    const int axis = side % 3;
    const bool positive = side < 3;
    const int a = positive ? n : 0;
    for (int v = 0; v < n; ++v)
      for (int u = 0; u < n; ++u) {
        int q[4] = {at(axis, a, u, v), at(axis, a, u + 1, v), at(axis, a, u + 1, v + 1), at(axis, a, u, v + 1)};
        if (!positive) std::swap(q[1], q[3]);
        ON_MeshFace f;
        for (int k = 0; k < 4; ++k) f.vi[k] = q[k];
        m.m_F.Append(f);
      }
  }
  return out;
}

std::vector<std::vector<Vector3d>> AutoSmoothCornerNormals(const Mesh& mesh, double angle_degrees) {
  if (!std::isfinite(angle_degrees) || angle_degrees < 0.0 || angle_degrees > 180.0) Bad("AutoSmoothCornerNormals", "angle must be between 0 and 180 degrees");
  const ON_Mesh& raw = mesh.raw();
  const int nf = raw.m_F.Count();
  std::vector<std::vector<int>> ring(static_cast<size_t>(nf));
  std::vector<Vector3d> normal(static_cast<size_t>(nf));
  for (int f = 0; f < nf; ++f) {
    const ON_MeshFace& mf = raw.m_F[f];
    const int k = mf.IsQuad() ? 4 : 3;
    for (int i = 0; i < k; ++i) ring[static_cast<size_t>(f)].push_back(mf.vi[i]);
    Vector3d nsum(0, 0, 0);
    for (int i = 0; i < k; ++i) {
      const ON_3dPoint a(raw.m_V[ring[static_cast<size_t>(f)][static_cast<size_t>(i)]]), b(raw.m_V[ring[static_cast<size_t>(f)][static_cast<size_t>((i + 1) % k)]]);
      nsum.x += (a.y - b.y) * (a.z + b.z);
      nsum.y += (a.z - b.z) * (a.x + b.x);
      nsum.z += (a.x - b.x) * (a.y + b.y);
    }
    normal[static_cast<size_t>(f)] = nsum.Unitize() ? nsum : Vector3d(0, 0, 0);
  }
  // Faces of every edge.
  std::map<std::pair<int, int>, std::vector<int>> edge_faces;
  for (int f = 0; f < nf; ++f) {
    const std::vector<int>& r = ring[static_cast<size_t>(f)];
    for (size_t i = 0; i < r.size(); ++i) edge_faces[{std::min(r[i], r[(i + 1) % r.size()]), std::max(r[i], r[(i + 1) % r.size()])}].push_back(f);
  }
  // Faces around each vertex.
  std::map<int, std::vector<int>> vertex_faces;
  for (int f = 0; f < nf; ++f)
    for (int v : ring[static_cast<size_t>(f)]) vertex_faces[v].push_back(f);
  const double cos_limit = std::cos(angle_degrees * ON_PI / 180.0);
  const auto corner_angle = [&](int f, int v) {
    const std::vector<int>& r = ring[static_cast<size_t>(f)];
    const size_t k = r.size();
    size_t i = 0;
    while (r[i] != v) ++i;
    const ON_3dPoint p(raw.m_V[v]), prev(raw.m_V[r[(i + k - 1) % k]]), next(raw.m_V[r[(i + 1) % k]]);
    Vector3d a = prev - p, b = next - p;
    if (!a.Unitize() || !b.Unitize()) return 0.0;
    return std::acos(std::max(-1.0, std::min(1.0, a * b)));
  };
  std::vector<std::vector<Vector3d>> out(static_cast<size_t>(nf));
  for (int f = 0; f < nf; ++f) {
    for (int v : ring[static_cast<size_t>(f)]) {
      // Faces reachable from f around v through smooth two-face edges that contain v.
      std::vector<int> group{f};
      for (size_t head = 0; head < group.size(); ++head) {
        const int cur = group[head];
        for (int g : vertex_faces[v]) {
          if (std::find(group.begin(), group.end(), g) != group.end()) continue;
          // g and cur must share an edge through v that has exactly these two faces.
          const std::vector<int>& rc = ring[static_cast<size_t>(cur)];
          const std::vector<int>& rg = ring[static_cast<size_t>(g)];
          bool joined = false;
          for (size_t i = 0; i < rc.size() && !joined; ++i) {
            const int a = rc[i], b = rc[(i + 1) % rc.size()];
            if (a != v && b != v) continue;
            const auto it = edge_faces.find({std::min(a, b), std::max(a, b)});
            if (it == edge_faces.end() || it->second.size() != 2) continue;
            if (std::find(it->second.begin(), it->second.end(), g) == it->second.end()) continue;
            if (std::find(rg.begin(), rg.end(), a) == rg.end() || std::find(rg.begin(), rg.end(), b) == rg.end()) continue;
            joined = normal[static_cast<size_t>(cur)] * normal[static_cast<size_t>(g)] >= cos_limit - 1e-12;
          }
          if (joined) group.push_back(g);
        }
      }
      Vector3d sum(0, 0, 0);
      for (int g : group) sum += normal[static_cast<size_t>(g)] * corner_angle(g, v);
      out[static_cast<size_t>(f)].push_back(sum.Unitize() ? sum : Vector3d(0, 0, 0));
    }
  }
  return out;
}

bool ParseSlopeEntry(const std::string& text, double* angle) {
  const size_t colon = text.find(':');
  if (colon == std::string::npos || text.find(':', colon + 1) != std::string::npos) return false;
  const auto number = [](const std::string& s, bool allow_sign, double* v) {
    size_t b = 0, e = s.size();
    while (b < e && (s[b] == ' ' || s[b] == '\t')) ++b;
    while (e > b && (s[e - 1] == ' ' || s[e - 1] == '\t')) --e;
    if (b == e) return false;
    const std::string t = s.substr(b, e - b);
    size_t i = 0;
    if (t[i] == '+' || t[i] == '-') {
      if (!allow_sign) return false;
      ++i;
    }
    bool digits = false, dot = false;
    for (; i < t.size(); ++i) {
      if (t[i] >= '0' && t[i] <= '9') digits = true;
      else if (t[i] == '.' && !dot) dot = true;
      else return false;
    }
    if (!digits) return false;
    *v = std::strtod(t.c_str(), nullptr);
    return true;
  };
  double rise = 0, run = 0;
  if (!number(text.substr(0, colon), true, &rise) || !number(text.substr(colon + 1), false, &run)) return false;
  if (rise == 0.0 && run == 0.0) return false;
  if (angle) *angle = std::atan2(rise, run);
  return true;
}

Point3d RotateBySlopeEntry(const Point3d& p, const Point3d& center, const Vector3d& axis, const std::string& entry) {
  double a = 0;
  if (!ParseSlopeEntry(entry, &a)) Bad("RotateBySlopeEntry", "not a rise:run slope entry");
  Vector3d ax = axis;
  if (!ax.Unitize()) Bad("RotateBySlopeEntry", "axis must not be zero");
  Point3d q = p;
  q.Rotate(a, ax, center);
  return q;
}

Brep ExtrudeWithThickness(const NurbsCurve& curve, const ON_Plane& ucs, double thickness) {
  if (!std::isfinite(thickness) || thickness == 0.0) Bad("ExtrudeWithThickness", "thickness must be finite and not zero");
  Vector3d z = ucs.zaxis;
  if (!z.Unitize()) Bad("ExtrudeWithThickness", "the coordinate frame has no Z axis");
  return Brep::Extrude(curve, z * thickness, false);
}

std::vector<Point3d> EvaluateRelativeShapeKeys(const std::vector<Point3d>& basis, const std::vector<RelativeShapeKey>& keys) {
  const size_t n = basis.size();
  for (size_t k = 0; k < keys.size(); ++k) {
    const RelativeShapeKey& key = keys[k];
    if (key.points.size() != n) Bad("EvaluateRelativeShapeKeys", "a key has a different point count than the basis");
    if (!key.vertex_weights.empty() && key.vertex_weights.size() != n) Bad("EvaluateRelativeShapeKeys", "a key has a different weight count than the basis");
    if (key.relative_to < -1 || key.relative_to >= static_cast<int>(keys.size())) Bad("EvaluateRelativeShapeKeys", "relative_to is not -1 or a key index");
    if (!(key.slider_min <= key.slider_max)) Bad("EvaluateRelativeShapeKeys", "the slider range is empty");
  }
  std::vector<Point3d> out = basis;
  for (const RelativeShapeKey& key : keys) {
    if (key.mute) continue;
    const double value = std::min(std::max(key.value, key.slider_min), key.slider_max);
    const std::vector<Point3d>& ref = key.relative_to < 0 ? basis : keys[static_cast<size_t>(key.relative_to)].points;
    for (size_t v = 0; v < n; ++v) {
      const double w = value * (key.vertex_weights.empty() ? 1.0 : key.vertex_weights[v]);
      out[v] += (key.points[v] - ref[v]) * w;
    }
  }
  return out;
}

std::vector<Point3d> EvaluateAbsoluteShapeKeys(const std::vector<std::vector<Point3d>>& keys, double time, KeyInterpolation mode) {
  if (keys.empty()) Bad("EvaluateAbsoluteShapeKeys", "there are no keys");
  if (!std::isfinite(time)) Bad("EvaluateAbsoluteShapeKeys", "the time must be finite");
  const size_t n = keys[0].size();
  for (const auto& k : keys)
    if (k.size() != n) Bad("EvaluateAbsoluteShapeKeys", "the keys have different point counts");
  const int last = static_cast<int>(keys.size()) - 1;
  const double t = std::min(std::max(time, 0.0), static_cast<double>(last));
  int i = static_cast<int>(std::floor(t));
  if (i >= last) i = std::max(last - 1, 0);
  const double f = last == 0 ? 0.0 : t - i;
  const auto key = [&](int j) -> const std::vector<Point3d>& { return keys[static_cast<size_t>(std::min(std::max(j, 0), last))]; };
  std::vector<Point3d> out(n);
  for (size_t v = 0; v < n; ++v) {
    const Point3d &p0 = key(i - 1)[v], &p1 = key(i)[v], &p2 = key(i + 1)[v], &p3 = key(i + 2)[v];
    double c0, c1, c2, c3;  // weights of p0..p3
    if (mode == KeyInterpolation::Linear) {
      c0 = 0.0;
      c1 = 1.0 - f;
      c2 = f;
      c3 = 0.0;
    } else if (mode == KeyInterpolation::CatmullRom) {
      c0 = 0.5 * (-f + 2.0 * f * f - f * f * f);
      c1 = 0.5 * (2.0 - 5.0 * f * f + 3.0 * f * f * f);
      c2 = 0.5 * (f + 4.0 * f * f - 3.0 * f * f * f);
      c3 = 0.5 * (-f * f + f * f * f);
    } else {
      c0 = (1.0 - f) * (1.0 - f) * (1.0 - f) / 6.0;
      c1 = (3.0 * f * f * f - 6.0 * f * f + 4.0) / 6.0;
      c2 = (-3.0 * f * f * f + 3.0 * f * f + 3.0 * f + 1.0) / 6.0;
      c3 = f * f * f / 6.0;
    }
    out[v] = Point3d(c0 * p0.x + c1 * p1.x + c2 * p2.x + c3 * p3.x, c0 * p0.y + c1 * p1.y + c2 * p2.y + c3 * p3.y, c0 * p0.z + c1 * p1.z + c2 * p2.z + c3 * p3.z);
  }
  return out;
}

namespace {

// Closest point of triangle (a, b, c) to p (the regions of the triangle: vertex, edge or interior).
Point3d ClosestOnTriangle(const Point3d& p, const Point3d& a, const Point3d& b, const Point3d& c) {
  const Vector3d ab = b - a, ac = c - a, ap = p - a;
  const double d1 = ab * ap, d2 = ac * ap;
  if (d1 <= 0.0 && d2 <= 0.0) return a;
  const Vector3d bp = p - b;
  const double d3 = ab * bp, d4 = ac * bp;
  if (d3 >= 0.0 && d4 <= d3) return b;
  const double vc = d1 * d4 - d3 * d2;
  if (vc <= 0.0 && d1 >= 0.0 && d3 <= 0.0) return a + ab * (d1 / (d1 - d3));
  const Vector3d cp = p - c;
  const double d5 = ab * cp, d6 = ac * cp;
  if (d6 >= 0.0 && d5 <= d6) return c;
  const double vb = d5 * d2 - d1 * d6;
  if (vb <= 0.0 && d2 >= 0.0 && d6 <= 0.0) return a + ac * (d2 / (d2 - d6));
  const double va = d3 * d6 - d5 * d4;
  if (va <= 0.0 && (d4 - d3) >= 0.0 && (d5 - d6) >= 0.0) return b + (c - b) * ((d4 - d3) / ((d4 - d3) + (d5 - d6)));
  const double denom = 1.0 / (va + vb + vc);
  return a + ab * (vb * denom) + ac * (vc * denom);
}

}  // namespace

std::optional<MeshFaceSnap> SnapToNearestOnMeshFaces(const Mesh& mesh, const Point3d& cursor, double radius) {
  if (!(radius >= 0.0)) return std::nullopt;
  const ON_Mesh& m = mesh.raw();
  std::optional<MeshFaceSnap> best;
  for (int f = 0; f < m.m_F.Count(); ++f) {
    const ON_MeshFace& face = m.m_F[f];
    const int tris = face.IsQuad() ? 2 : 1;
    for (int t = 0; t < tris; ++t) {
      const Point3d a(m.m_V[face.vi[0]]), b(m.m_V[face.vi[t == 0 ? 1 : 2]]), c(m.m_V[face.vi[t == 0 ? 2 : 3]]);
      const Point3d q = ClosestOnTriangle(cursor, a, b, c);
      const double d = q.DistanceTo(cursor);
      if (d > radius) continue;
      if (!best || d < best->distance) best = MeshFaceSnap{q, d, f};
    }
  }
  return best;
}

Point3d SnapToWorldGrid(const Point3d& p, double spacing) {
  if (!std::isfinite(spacing) || !(spacing > 0.0)) Bad("SnapToWorldGrid", "spacing must be finite and positive");
  if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) Bad("SnapToWorldGrid", "the point must be finite");
  return Point3d(std::floor(p.x / spacing + 0.5) * spacing, std::floor(p.y / spacing + 0.5) * spacing, std::floor(p.z / spacing + 0.5) * spacing);
}

Point3d CursorPositionForSelection(const std::vector<Point3d>& selected, bool bounds_centre) {
  if (selected.empty()) Bad("CursorPositionForSelection", "nothing is selected");
  if (bounds_centre) {
    Point3d lo = selected[0], hi = selected[0];
    for (const Point3d& p : selected) {
      lo = Point3d(std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z));
      hi = Point3d(std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z));
    }
    return Point3d(0.5 * (lo.x + hi.x), 0.5 * (lo.y + hi.y), 0.5 * (lo.z + hi.z));
  }
  Vector3d sum(0, 0, 0);
  for (const Point3d& p : selected) sum += p - Point3d::Origin;
  sum /= static_cast<double>(selected.size());
  return Point3d::Origin + sum;
}

ON_Plane NormalOrientation(const Vector3d& normal, const Point3d& origin) {
  Vector3d z = normal;
  if (!std::isfinite(z.x) || !std::isfinite(z.y) || !std::isfinite(z.z) || !z.Unitize()) Bad("NormalOrientation", "the normal must be finite and not zero");
  Vector3d x(-z.y, z.x, 0.0);
  if (x.Length() < 1e-9) x = Vector3d(1, 0, 0);
  else x.Unitize();
  Vector3d y = ON_CrossProduct(z, x);
  y.Unitize();
  ON_Plane plane;
  plane.origin = origin;
  plane.xaxis = x;
  plane.yaxis = y;
  plane.zaxis = z;
  plane.UpdateEquation();
  return plane;
}

}  // namespace dino8::kernel
