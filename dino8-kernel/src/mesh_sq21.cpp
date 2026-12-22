#include "dino8/kernel/mesh_sq21.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <queue>
#include <stdexcept>

#include "dino8/kernel/subd.h"
#include "dino8/kernel/surface.h"

namespace dino8::kernel {

namespace {

constexpr double kPi = 3.14159265358979323846;

bool Finite(const Point3d& p) { return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z); }

double CornerRadius(double radius, PolygonFit fit, int sides) {
  return fit == PolygonFit::Circumscribed ? radius / std::cos(kPi / sides) : radius;
}

int AddVertex(Mesh& m, const Point3d& p) {
  m.raw().m_V.Append(ON_3fPoint(static_cast<float>(p.x), static_cast<float>(p.y), static_cast<float>(p.z)));
  return m.raw().m_V.Count() - 1;
}

void AddTriangle(Mesh& m, int a, int b, int c) {
  ON_MeshFace f;
  f.vi[0] = a;
  f.vi[1] = b;
  f.vi[2] = c;
  f.vi[3] = c;
  m.raw().m_F.Append(f);
}

void AddQuad(Mesh& m, int a, int b, int c, int d) {
  ON_MeshFace f;
  f.vi[0] = a;
  f.vi[1] = b;
  f.vi[2] = c;
  f.vi[3] = d;
  m.raw().m_F.Append(f);
}

}  // namespace

Mesh MakePyramidMesh(const Point3d& base_center, const Point3d& axis_end, const PyramidOptions& options) {
  const int n = options.sides;
  if (n < 3 || n > 32) throw std::invalid_argument("a pyramid needs 3 to 32 sides");
  if (!std::isfinite(options.base_size) || options.base_size <= 0.0) throw std::invalid_argument("the base size must be finite and positive");
  if (!std::isfinite(options.top_radius) || options.top_radius < 0.0) throw std::invalid_argument("the top radius must be finite and not negative");
  if (!Finite(base_center) || !Finite(axis_end)) throw std::invalid_argument("the points must be finite");
  Vector3d axis = axis_end - base_center;
  const double height = axis.Length();
  if (!(height > 0.0)) throw std::invalid_argument("the axis end must differ from the base centre");
  axis = axis / height;

  Vector3d u = std::fabs(axis.z) > 0.99 ? Vector3d(1, 0, 0) : ON_CrossProduct(Vector3d(0, 0, 1), axis);
  u = u - axis * (u * axis);
  u = u / u.Length();
  const Vector3d v = ON_CrossProduct(axis, u);

  const double base_corner = options.base_by == PyramidBaseBy::EdgeLength ? options.base_size / (2.0 * std::sin(kPi / n))
                                                                          : CornerRadius(options.base_size, options.fit, n);
  const double top_corner = CornerRadius(options.top_radius, options.fit, n);

  Mesh m;
  std::vector<int> base(n), top(n);
  for (int k = 0; k < n; ++k) {
    const double a = 2.0 * kPi * k / n;
    base[k] = AddVertex(m, base_center + u * (base_corner * std::cos(a)) + v * (base_corner * std::sin(a)));
  }
  const int base_mid = AddVertex(m, base_center);
  for (int k = 0; k < n; ++k) AddTriangle(m, base_mid, base[(k + 1) % n], base[k]);
  if (options.top_radius > 0.0) {
    for (int k = 0; k < n; ++k) {
      const double a = 2.0 * kPi * k / n;
      top[k] = AddVertex(m, axis_end + u * (top_corner * std::cos(a)) + v * (top_corner * std::sin(a)));
    }
    const int top_mid = AddVertex(m, axis_end);
    for (int k = 0; k < n; ++k) {
      AddTriangle(m, top_mid, top[k], top[(k + 1) % n]);
      AddQuad(m, base[k], base[(k + 1) % n], top[(k + 1) % n], top[k]);
    }
  } else {
    const int apex = AddVertex(m, axis_end);
    for (int k = 0; k < n; ++k) AddTriangle(m, base[k], base[(k + 1) % n], apex);
  }
  return m;
}

Mesh EdgeSurfaceMesh(const std::vector<NurbsCurve>& edges, int surftab1, int surftab2, double tolerance) {
  if (edges.size() != 4) throw std::invalid_argument("four edge curves are needed");
  if (surftab1 < 2 || surftab1 > 256 || surftab2 < 2 || surftab2 > 256) throw std::invalid_argument("the surface tabulations must be between 2 and 256");
  if (!(tolerance > 0.0) || !std::isfinite(tolerance)) throw std::invalid_argument("the tolerance must be finite and positive");
  Point3d start[4], end[4];
  for (int i = 0; i < 4; ++i) {
    const ON_NurbsCurve& c = edges[i].raw();
    if (!c.IsValid()) throw std::invalid_argument("an edge curve is not valid");
    const ON_3dPoint s = c.PointAtStart(), e = c.PointAtEnd();
    start[i] = Point3d(s.x, s.y, s.z);
    end[i] = Point3d(e.x, e.y, e.z);
  }
  auto touch = [&](const Point3d& a, const Point3d& b) { return (a - b).Length() <= tolerance; };
  // role finding: edge 0 is the bottom; the side at its start is the "left", the side at its end is the "right"; the remaining one is the top
  int left = -1, right = -1, top = -1;
  for (int i = 1; i < 4; ++i) {
    const bool at_start = touch(start[i], start[0]) || touch(end[i], start[0]);
    const bool at_end = touch(start[i], end[0]) || touch(end[i], end[0]);
    if (at_start && !at_end && left < 0) left = i;
    else if (at_end && !at_start && right < 0) right = i;
  }
  if (left < 0 || right < 0) throw std::invalid_argument("the edge curves do not form a closed loop");
  for (int i = 1; i < 4; ++i)
    if (i != left && i != right) top = i;
  NurbsSurface patch;
  if (NurbsSurface::CoonsPatch(edges[0], edges[top], edges[left], edges[right], patch, tolerance) != Result::Ok)
    throw std::invalid_argument("the edge curves do not form a closed loop");
  const ON_NurbsSurface& s = patch.raw();
  const ON_Interval du = s.Domain(0), dv = s.Domain(1);
  Mesh m;
  for (int j = 0; j < surftab2; ++j)
    for (int i = 0; i < surftab1; ++i) {
      const ON_3dPoint p = s.PointAt(du.ParameterAt(double(i) / (surftab1 - 1)), dv.ParameterAt(double(j) / (surftab2 - 1)));
      AddVertex(m, Point3d(p.x, p.y, p.z));
    }
  for (int j = 0; j + 1 < surftab2; ++j)
    for (int i = 0; i + 1 < surftab1; ++i) AddQuad(m, j * surftab1 + i, j * surftab1 + i + 1, (j + 1) * surftab1 + i + 1, (j + 1) * surftab1 + i);
  return m;
}

Mesh MakeWedgeMesh(const Point3d& corner_a, const Point3d& corner_b, double height) {
  if (!Finite(corner_a) || !Finite(corner_b) || !std::isfinite(height) || height == 0.0) throw std::invalid_argument("the wedge corners and height must be finite and the height non-zero");
  const double x0 = std::min(corner_a.x, corner_b.x), x1 = std::max(corner_a.x, corner_b.x);
  const double y0 = std::min(corner_a.y, corner_b.y), y1 = std::max(corner_a.y, corner_b.y);
  if (!(x1 > x0) || !(y1 > y0)) throw std::invalid_argument("the wedge base must have a length and a width");
  const double z = corner_a.z;
  Mesh m;
  const int a0 = AddVertex(m, Point3d(x0, y0, z)), a1 = AddVertex(m, Point3d(x1, y0, z)), a2 = AddVertex(m, Point3d(x1, y1, z)), a3 = AddVertex(m, Point3d(x0, y1, z));
  const int t0 = AddVertex(m, Point3d(x0, y0, z + height)), t3 = AddVertex(m, Point3d(x0, y1, z + height));
  if (height > 0.0) {
    AddQuad(m, a0, a3, a2, a1);       // base, faces down
    AddQuad(m, a0, t0, t3, a3);       // tall end at x0, faces -x
    AddQuad(m, a1, a2, t3, t0);       // slope
    AddTriangle(m, a0, a1, t0);       // side at y0, faces -y
    AddTriangle(m, a3, t3, a2);       // side at y1, faces +y
  } else {
    AddQuad(m, a0, a1, a2, a3);       // base, faces up
    AddQuad(m, a0, a3, t3, t0);
    AddQuad(m, a1, t0, t3, a2);
    AddTriangle(m, a0, t0, a1);
    AddTriangle(m, a3, a2, t3);
  }
  return m;
}

void WedgeCornersFromCenter(const Point3d& base_center, double length, double width, Point3d* corner_a, Point3d* corner_b) {
  if (!Finite(base_center) || !std::isfinite(length) || !std::isfinite(width) || length <= 0.0 || width <= 0.0) throw std::invalid_argument("the wedge needs a finite centre and a positive length and width");
  *corner_a = Point3d(base_center.x - length / 2, base_center.y - width / 2, base_center.z);
  *corner_b = Point3d(base_center.x + length / 2, base_center.y + width / 2, base_center.z);
}

Mesh MakePolysolidMesh(const std::vector<Point3d>& path, double height, double width, PolysolidJustify justify, bool closed) {
  const int n = static_cast<int>(path.size());
  if (n < (closed ? 3 : 2)) throw std::invalid_argument("the path needs more points");
  if (!std::isfinite(height) || height == 0.0 || !std::isfinite(width) || width <= 0.0) throw std::invalid_argument("the height must be finite and non-zero, the width finite and positive");
  for (const Point3d& p : path) {
    if (!Finite(p)) throw std::invalid_argument("the path points must be finite");
    if (std::fabs(p.z - path[0].z) > 1e-9) throw std::invalid_argument("the path must lie in one horizontal plane");
  }
  const int segs = closed ? n : n - 1;
  std::vector<Vector3d> dir(segs), nrm(segs);  // unit direction and left normal of every segment
  for (int i = 0; i < segs; ++i) {
    Vector3d d = path[(i + 1) % n] - path[i];
    d.z = 0.0;
    const double len = d.Length();
    if (!(len > 1e-12)) throw std::invalid_argument("two consecutive path points coincide");
    dir[i] = d / len;
    nrm[i] = Vector3d(-dir[i].y, dir[i].x, 0.0);
  }
  const double s0 = justify == PolysolidJustify::Left ? 0.0 : justify == PolysolidJustify::Center ? -width / 2 : -width;
  const double s1 = s0 + width;
  // offset position of path point i at signed distance s to the left: end points use the one segment, inner points the mitre
  auto offset = [&](int i, double s) {
    Vector3d m;
    if (!closed && i == 0) m = nrm[0] * s;
    else if (!closed && i == n - 1) m = nrm[segs - 1] * s;
    else {
      const Vector3d& a = nrm[(i + segs - 1) % segs];
      const Vector3d& b = nrm[i % segs];
      const double denom = 1.0 + a * b;
      if (denom < 1e-9) throw std::invalid_argument("the path doubles back on itself");
      m = (a + b) * (s / denom);
    }
    return path[i] + m;
  };
  Mesh m;
  std::vector<int> a_bot(n), a_top(n), b_bot(n), b_top(n);  // a: offset s0 (right side of the strip), b: offset s1 (left side)
  for (int i = 0; i < n; ++i) {
    const Point3d pa = offset(i, s0), pb = offset(i, s1);
    a_bot[i] = AddVertex(m, pa);
    b_bot[i] = AddVertex(m, pb);
    a_top[i] = AddVertex(m, Point3d(pa.x, pa.y, pa.z + height));
    b_top[i] = AddVertex(m, Point3d(pb.x, pb.y, pb.z + height));
  }
  const bool up = height > 0.0;
  for (int i = 0; i < segs; ++i) {
    const int j = (i + 1) % n;
    if (up) {
      AddQuad(m, a_top[i], a_top[j], b_top[j], b_top[i]);
      AddQuad(m, a_bot[i], b_bot[i], b_bot[j], a_bot[j]);
      AddQuad(m, b_bot[i], b_top[i], b_top[j], b_bot[j]);
      AddQuad(m, a_bot[i], a_bot[j], a_top[j], a_top[i]);
    } else {
      AddQuad(m, a_top[i], b_top[i], b_top[j], a_top[j]);
      AddQuad(m, a_bot[i], a_bot[j], b_bot[j], b_bot[i]);
      AddQuad(m, b_bot[i], b_bot[j], b_top[j], b_top[i]);
      AddQuad(m, a_bot[i], a_top[i], a_top[j], a_bot[j]);
    }
  }
  if (!closed) {
    const int e = n - 1;
    if (up) {
      AddQuad(m, a_bot[0], a_top[0], b_top[0], b_bot[0]);
      AddQuad(m, a_bot[e], b_bot[e], b_top[e], a_top[e]);
    } else {
      AddQuad(m, a_bot[0], b_bot[0], b_top[0], a_top[0]);
      AddQuad(m, a_bot[e], a_top[e], b_top[e], b_bot[e]);
    }
  }
  return m;
}

Mesh SmoothMeshDisplay(const SmoothMeshObject& object) {
  if (object.level < 0) throw std::invalid_argument("the smoothness level cannot be negative");
  if (object.level == 0 || object.refined) return object.cage;
  SubD subd = SubD::FromControlMesh(object.cage);
  subd.Subdivide(object.level);
  return subd.ToApproximateMesh();
}

SmoothLessReport LowerMeshSmoothness(std::vector<SmoothMeshObject>& objects, const std::vector<int>& selection) {
  SmoothLessReport report;
  std::vector<bool> seen(objects.size(), false);
  for (int i : selection) {
    if (i < 0 || i >= static_cast<int>(objects.size())) throw std::invalid_argument("a selected object does not exist");
    if (seen[i]) continue;
    seen[i] = true;
    SmoothMeshObject& o = objects[i];
    if (o.level >= 1 && !o.refined) {
      --o.level;
      ++report.lowered;
    } else {
      report.skipped.push_back(i);
    }
  }
  return report;
}

double FalloffWeight(Falloff falloff, double distance, double radius) {
  if (!std::isfinite(distance) || distance < 0.0) throw std::invalid_argument("the distance must be finite and not negative");
  if (!std::isfinite(radius) || radius <= 0.0) throw std::invalid_argument("the radius must be finite and positive");
  if (distance > radius) return 0.0;
  const double t = 1.0 - distance / radius;
  switch (falloff) {
    case Falloff::Constant: return 1.0;
    case Falloff::Linear: return t;
    case Falloff::Smooth: return 3.0 * t * t - 2.0 * t * t * t;
    case Falloff::Sharp: return t * t;
    case Falloff::Root: return std::sqrt(t);
    case Falloff::Sphere: return std::sqrt(std::max(0.0, 2.0 * t - t * t));
  }
  return 0.0;
}

Mesh ProportionalMove(const Mesh& mesh, const std::vector<int>& selected, const Vector3d& offset, double radius, Falloff falloff, bool connected_only) {
  const int n = mesh.raw().m_V.Count();
  if (!std::isfinite(radius) || radius <= 0.0) throw std::invalid_argument("the radius must be finite and positive");
  if (!std::isfinite(offset.x) || !std::isfinite(offset.y) || !std::isfinite(offset.z)) throw std::invalid_argument("the offset must be finite");
  for (int v : selected)
    if (v < 0 || v >= n) throw std::invalid_argument("a selected vertex does not exist");
  std::vector<Point3d> p(n);
  for (int i = 0; i < n; ++i) p[i] = Point3d(mesh.raw().m_V[i]);
  const double inf = std::numeric_limits<double>::infinity();
  std::vector<double> dist(n, inf);
  if (!connected_only) {
    for (int i = 0; i < n; ++i)
      for (int s : selected) dist[i] = std::min(dist[i], (p[i] - p[s]).Length());
  } else {
    std::vector<std::vector<int>> adj(n);
    for (int f = 0; f < mesh.raw().m_F.Count(); ++f) {
      const ON_MeshFace& face = mesh.raw().m_F[f];
      const int k = face.IsQuad() ? 4 : 3;
      for (int i = 0; i < k; ++i) {
        const int a = face.vi[i], b = face.vi[(i + 1) % k];
        adj[a].push_back(b);
        adj[b].push_back(a);
      }
    }
    std::priority_queue<std::pair<double, int>, std::vector<std::pair<double, int>>, std::greater<>> queue;
    for (int s : selected) {
      dist[s] = 0.0;
      queue.push({0.0, s});
    }
    while (!queue.empty()) {
      const auto [d, v] = queue.top();
      queue.pop();
      if (d > dist[v]) continue;
      for (int w : adj[v]) {
        const double nd = d + (p[v] - p[w]).Length();
        if (nd < dist[w]) {
          dist[w] = nd;
          queue.push({nd, w});
        }
      }
    }
  }
  Mesh out = mesh;
  for (int i = 0; i < n; ++i) {
    if (!std::isfinite(dist[i])) continue;
    const double w = FalloffWeight(falloff, dist[i], radius);
    if (w == 0.0) continue;
    const Point3d q = p[i] + offset * w;
    out.raw().m_V[i] = ON_3fPoint(static_cast<float>(q.x), static_cast<float>(q.y), static_cast<float>(q.z));
  }
  out.raw().m_N.Destroy();
  out.raw().m_FN.Destroy();
  return out;
}

std::vector<ON_Xform> RectangularArray3D(int rows, int columns, int levels, double row_distance, double column_distance, double level_distance) {
  if (rows < 1 || columns < 1 || levels < 1) throw std::invalid_argument("the array needs at least one row, column and level");
  if (!std::isfinite(row_distance) || !std::isfinite(column_distance) || !std::isfinite(level_distance)) throw std::invalid_argument("the distances must be finite");
  std::vector<ON_Xform> out;
  for (int l = 0; l < levels; ++l)
    for (int r = 0; r < rows; ++r)
      for (int c = 0; c < columns; ++c) out.push_back(ON_Xform::TranslationTransformation(ON_3dVector(c * column_distance, r * row_distance, l * level_distance)));
  return out;
}

std::vector<ON_Xform> PolarArray3D(int count, double fill_angle, const Point3d& center, const Point3d& axis_point, bool rotate_items, const Point3d& base_point) {
  if (count < 2) throw std::invalid_argument("a polar array needs at least two copies");
  if (!std::isfinite(fill_angle) || fill_angle == 0.0 || std::fabs(fill_angle) > 2.0 * kPi + 1e-12) throw std::invalid_argument("the fill angle must be non-zero and at most a full circle");
  if (!Finite(center) || !Finite(axis_point) || !Finite(base_point)) throw std::invalid_argument("the points must be finite");
  Vector3d axis = axis_point - center;
  if (!axis.Unitize()) throw std::invalid_argument("the axis needs two different points");
  const bool full = std::fabs(fill_angle) >= 2.0 * kPi - 1e-12;
  const double step = full ? fill_angle / count : fill_angle / (count - 1);
  std::vector<ON_Xform> out;
  for (int k = 0; k < count; ++k) {
    ON_Xform rot;
    rot.Rotation(k * step, axis, center);
    if (rotate_items) {
      out.push_back(rot);
    } else {
      const Point3d moved = rot * base_point;
      out.push_back(ON_Xform::TranslationTransformation(moved - base_point));
    }
  }
  return out;
}

Mesh MakeSubDPrimitiveCage(SubDPrimitiveKind kind, int sides, int vertical_faces, double bottom_radius, double top_radius, double height) {
  if (sides < 3) throw std::invalid_argument("a cage needs at least 3 sides");
  if (vertical_faces < 1) throw std::invalid_argument("a cage needs at least 1 vertical face");
  if (!std::isfinite(bottom_radius) || bottom_radius <= 0.0 || !std::isfinite(height) || height <= 0.0) throw std::invalid_argument("the radius and height must be finite and positive");
  double top = top_radius;
  if (kind == SubDPrimitiveKind::Cylinder) top = bottom_radius;
  else if (kind == SubDPrimitiveKind::Cone) top = 0.0;
  else if (!std::isfinite(top_radius) || top_radius <= 0.0 || top_radius == bottom_radius) throw std::invalid_argument("a truncated cone needs a positive top radius that differs from the base radius");
  const bool apex = top == 0.0;
  Mesh m;
  const int rings = apex ? vertical_faces : vertical_faces + 1;  // rings with `sides` vertices
  std::vector<std::vector<int>> ring(rings, std::vector<int>(sides));
  for (int k = 0; k < rings; ++k) {
    const double radius = bottom_radius + (top - bottom_radius) * k / vertical_faces;
    const double z = height * k / vertical_faces;
    for (int i = 0; i < sides; ++i) {
      const double a = 2.0 * kPi * i / sides;
      ring[k][i] = AddVertex(m, Point3d(radius * std::cos(a), radius * std::sin(a), z));
    }
  }
  const int base_mid = AddVertex(m, Point3d(0, 0, 0));
  for (int i = 0; i < sides; ++i) AddTriangle(m, base_mid, ring[0][(i + 1) % sides], ring[0][i]);
  for (int k = 0; k + 1 < rings; ++k)
    for (int i = 0; i < sides; ++i) AddQuad(m, ring[k][i], ring[k][(i + 1) % sides], ring[k + 1][(i + 1) % sides], ring[k + 1][i]);
  if (apex) {
    const int tip = AddVertex(m, Point3d(0, 0, height));
    for (int i = 0; i < sides; ++i) AddTriangle(m, ring[rings - 1][i], ring[rings - 1][(i + 1) % sides], tip);
  } else {
    const int top_mid = AddVertex(m, Point3d(0, 0, height));
    for (int i = 0; i < sides; ++i) AddTriangle(m, top_mid, ring[rings - 1][i], ring[rings - 1][(i + 1) % sides]);
  }
  return m;
}

}  // namespace dino8::kernel
