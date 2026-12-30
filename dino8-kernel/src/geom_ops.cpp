#include "dino8/kernel/geom_ops.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <map>
#include <set>
#include <stdexcept>
#include <string>

#include "dino8/kernel/boolean.h"
#include "dino8/kernel/curve_interpolate.h"
#include "dino8/kernel/delaunay.h"
#include "dino8/kernel/mesh_edit.h"
#include "dino8/kernel/subd.h"
#include "dino8/kernel/surface_intersect.h"

namespace dino8::kernel {

namespace {

[[noreturn]] void Bad(const std::string& fn, const std::string& what) {
  throw std::invalid_argument("dino8::kernel::" + fn + ": " + what);
}

bool Finite(double v) { return std::isfinite(v); }

// A face as 3 or 4 vertex indices.
using Poly = std::vector<int>;

struct Soup {
  std::vector<Point3d> p;
  std::vector<Poly> f;
};

Soup ToSoup(const Mesh& mesh) {
  Soup s;
  const ON_Mesh& r = mesh.raw();
  s.p.reserve(static_cast<size_t>(r.m_V.Count()));
  for (int i = 0; i < r.m_V.Count(); ++i) s.p.emplace_back(r.m_V[i].x, r.m_V[i].y, r.m_V[i].z);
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
  ON_Mesh& r = m.raw();
  for (const Point3d& p : s.p) r.m_V.Append(ON_3fPoint(static_cast<float>(p.x), static_cast<float>(p.y), static_cast<float>(p.z)));
  for (const Poly& f : s.f) {
    ON_MeshFace face;
    face.vi[0] = f[0];
    face.vi[1] = f[1];
    face.vi[2] = f[2];
    face.vi[3] = f.size() == 4 ? f[3] : f[2];
    r.m_F.Append(face);
  }
  return m;
}

// Drops the vertices no face uses (keeps the order of the rest) and renumbers.
Soup Compact(const Soup& s) {
  std::vector<int> map(s.p.size(), -1);
  Soup out;
  for (const Poly& f : s.f) {
    Poly g;
    for (int v : f) {
      if (map[static_cast<size_t>(v)] < 0) {
        map[static_cast<size_t>(v)] = static_cast<int>(out.p.size());
        out.p.push_back(s.p[static_cast<size_t>(v)]);
      }
      g.push_back(map[static_cast<size_t>(v)]);
    }
    out.f.push_back(g);
  }
  return out;
}

// Longest and shortest edge of a face.
void EdgeExtremes(const Soup& s, const Poly& f, double& longest, double& shortest) {
  longest = 0.0;
  shortest = std::numeric_limits<double>::infinity();
  for (size_t i = 0; i < f.size(); ++i) {
    const double d = s.p[static_cast<size_t>(f[i])].DistanceTo(s.p[static_cast<size_t>(f[(i + 1) % f.size()])]);
    longest = std::max(longest, d);
    shortest = std::min(shortest, d);
  }
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------------------
// Meshes
// ---------------------------------------------------------------------------------------------------------------------------------

Mesh MakeConeMeshByCounts(int vertical, int radial, double radius, double height, bool cap_base) {
  if (vertical < 1) Bad("MakeConeMeshByCounts", "vertical must be at least 1");
  if (radial < 3) Bad("MakeConeMeshByCounts", "radial must be at least 3");
  if (!(radius > 0.0) || !Finite(radius) || !(height > 0.0) || !Finite(height)) Bad("MakeConeMeshByCounts", "radius and height must be positive and finite");
  Soup s;
  for (int k = 0; k < vertical; ++k) {
    const double r = radius * (1.0 - static_cast<double>(k) / vertical);
    const double z = height * static_cast<double>(k) / vertical;
    for (int i = 0; i < radial; ++i) {
      const double a = 2.0 * ON_PI * i / radial;
      s.p.emplace_back(r * std::cos(a), r * std::sin(a), z);
    }
  }
  const int apex = static_cast<int>(s.p.size());
  s.p.emplace_back(0.0, 0.0, height);
  const auto ring = [radial](int k, int i) { return k * radial + (i % radial); };
  for (int k = 0; k + 1 < vertical; ++k)
    for (int i = 0; i < radial; ++i) s.f.push_back({ring(k, i), ring(k, i + 1), ring(k + 1, i + 1), ring(k + 1, i)});
  for (int i = 0; i < radial; ++i) s.f.push_back({ring(vertical - 1, i), ring(vertical - 1, i + 1), apex});
  if (cap_base) {
    const int centre = static_cast<int>(s.p.size());
    s.p.emplace_back(0.0, 0.0, 0.0);
    for (int i = 0; i < radial; ++i) s.f.push_back({centre, ring(0, i + 1), ring(0, i)});
  }
  return FromSoup(s);
}

Mesh MeshFromClosedPolyline(const std::vector<Point3d>& corners_in, double planarity_tolerance) {
  std::vector<Point3d> c = corners_in;
  if (c.size() >= 2 && c.front().DistanceTo(c.back()) <= 1e-12) c.pop_back();
  if (c.size() < 3) Bad("MeshFromClosedPolyline", "at least three distinct corners are required");
  for (const Point3d& p : c)
    if (!Finite(p.x) || !Finite(p.y) || !Finite(p.z)) Bad("MeshFromClosedPolyline", "a corner is not finite");
  Vector3d n(0, 0, 0);
  Point3d centroid(0, 0, 0);
  for (size_t i = 0; i < c.size(); ++i) {
    const Point3d& a = c[i];
    const Point3d& b = c[(i + 1) % c.size()];
    n.x += (a.y - b.y) * (a.z + b.z);
    n.y += (a.z - b.z) * (a.x + b.x);
    n.z += (a.x - b.x) * (a.y + b.y);
    centroid += a;
  }
  centroid /= static_cast<double>(c.size());
  const double area2 = n.Length();
  if (!(area2 > 1e-12)) Bad("MeshFromClosedPolyline", "the polygon has no area");
  n /= area2;
  for (const Point3d& p : c)
    if (std::fabs((p - centroid) * n) > planarity_tolerance) Bad("MeshFromClosedPolyline", "the polyline is not planar within the tolerance");
  Vector3d xa = std::fabs(n.x) < 0.9 ? Vector3d(1, 0, 0) : Vector3d(0, 1, 0);
  xa -= (xa * n) * n;
  xa.Unitize();
  const Vector3d ya = ON_CrossProduct(n, xa);
  std::vector<Point2d> flat;
  for (const Point3d& p : c) flat.emplace_back((p - centroid) * xa, (p - centroid) * ya);
  const Triangulation2D tri = TriangulateConstrainedDelaunay(flat);  // throws for a self-crossing outline
  Soup s;
  s.p = c;
  for (const auto& t : tri.triangles) s.f.push_back({t[0], t[1], t[2]});
  return FromSoup(s);
}

namespace {

struct Tri {
  int a, b, c;
  bool alive = true;
};

long double Orient(const long double ax, const long double ay, const long double bx, const long double by, const long double cx, const long double cy) {
  return (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
}

// > 0 when d is strictly inside the circle through the counter-clockwise triangle abc.
long double InCircle(const long double ax, const long double ay, const long double bx, const long double by, const long double cx, const long double cy,
                     const long double dx, const long double dy) {
  const long double adx = ax - dx, ady = ay - dy, bdx = bx - dx, bdy = by - dy, cdx = cx - dx, cdy = cy - dy;
  const long double ad = adx * adx + ady * ady, bd = bdx * bdx + bdy * bdy, cd = cdx * cdx + cdy * cdy;
  return adx * (bdy * cd - bd * cdy) - ady * (bdx * cd - bd * cdx) + ad * (bdx * cdy - bdy * cdx);
}

}  // namespace

Mesh MeshFromPoints(const std::vector<Point3d>& points) {
  const size_t n = points.size();
  if (n < 3) Bad("MeshFromPoints", "at least three points are required");
  double minx = points[0].x, maxx = minx, miny = points[0].y, maxy = miny;
  for (const Point3d& p : points) {
    if (!Finite(p.x) || !Finite(p.y) || !Finite(p.z)) Bad("MeshFromPoints", "a point is not finite");
    minx = std::min(minx, p.x);
    maxx = std::max(maxx, p.x);
    miny = std::min(miny, p.y);
    maxy = std::max(maxy, p.y);
  }
  const double extent = std::max(maxx - minx, maxy - miny);
  if (!(extent > 0.0)) Bad("MeshFromPoints", "all points coincide in (x, y)");
  const double merge = 1e-12 * extent;
  // Work coordinates relative to the box centre; the three super vertices follow the points.
  const double cx = 0.5 * (minx + maxx), cy = 0.5 * (miny + maxy);
  std::vector<long double> X(n + 3), Y(n + 3);
  for (size_t i = 0; i < n; ++i) {
    X[i] = points[i].x - cx;
    Y[i] = points[i].y - cy;
  }
  const long double big = 1e6L * extent;
  const int s0 = static_cast<int>(n);
  X[n] = -big;
  Y[n] = -big;
  X[n + 1] = big;
  Y[n + 1] = -big;
  X[n + 2] = 0;
  Y[n + 2] = big;
  std::vector<Tri> tris;
  tris.push_back({s0, s0 + 1, s0 + 2, true});
  std::vector<int> rep(n);  // the index a duplicate point is merged into
  for (size_t i = 0; i < n; ++i) {
    rep[i] = static_cast<int>(i);
    for (size_t j = 0; j < i; ++j)
      if (rep[j] == static_cast<int>(j) && std::fabs(points[i].x - points[j].x) <= merge && std::fabs(points[i].y - points[j].y) <= merge) {
        rep[i] = static_cast<int>(j);
        break;
      }
    if (rep[i] != static_cast<int>(i)) continue;
    // Bowyer-Watson: remove every triangle whose circumcircle holds the point, re-triangulate the cavity from the point.
    std::vector<size_t> bad;
    for (size_t t = 0; t < tris.size(); ++t) {
      if (!tris[t].alive) continue;
      const Tri& T = tris[t];
      if (InCircle(X[T.a], Y[T.a], X[T.b], Y[T.b], X[T.c], Y[T.c], X[i], Y[i]) > 0) bad.push_back(t);
    }
    std::map<std::pair<int, int>, int> edges;  // undirected edge -> how many bad triangles use it
    for (size_t t : bad) {
      const Tri& T = tris[t];
      const int v[3] = {T.a, T.b, T.c};
      for (int e = 0; e < 3; ++e) {
        const int u = v[e], w = v[(e + 1) % 3];
        ++edges[{std::min(u, w), std::max(u, w)}];
      }
    }
    std::vector<std::pair<int, int>> boundary;  // directed boundary edges of the cavity
    for (size_t t : bad) {
      const Tri& T = tris[t];
      const int v[3] = {T.a, T.b, T.c};
      for (int e = 0; e < 3; ++e) {
        const int u = v[e], w = v[(e + 1) % 3];
        if (edges[{std::min(u, w), std::max(u, w)}] == 1) boundary.push_back({u, w});
      }
      tris[t].alive = false;
    }
    for (const auto& e : boundary) tris.push_back({e.first, e.second, static_cast<int>(i), true});
  }
  // The vertices are the distinct input points in input order (a merged duplicate is dropped).
  std::vector<int> renumber(n, -1);
  Soup s;
  for (size_t i = 0; i < n; ++i)
    if (rep[i] == static_cast<int>(i)) {
      renumber[i] = static_cast<int>(s.p.size());
      s.p.push_back(points[i]);
    }
  for (const Tri& T : tris) {
    if (!T.alive || T.a >= s0 || T.b >= s0 || T.c >= s0) continue;
    if (Orient(X[T.a], Y[T.a], X[T.b], Y[T.b], X[T.c], Y[T.c]) <= 0) continue;  // a sliver of zero area on a straight hull edge
    s.f.push_back({renumber[static_cast<size_t>(T.a)], renumber[static_cast<size_t>(T.b)], renumber[static_cast<size_t>(T.c)]});
  }
  if (s.f.empty()) Bad("MeshFromPoints", "the points are collinear in (x, y)");
  // Self-check: the triangles must tile the convex hull exactly (area of the triangles = area of the hull by Andrew's monotone chain). A hull edge lost to
  // near-collinear input would leave a gap, which is reported instead of returned.
  {
    std::vector<std::pair<double, double>> pts;
    // Centred on the box centre: the shoelace sum of absolute coordinates loses its digits to cancellation for points far from the origin (a cluster 1e8 away
    // gave a false "does not tile" report), the differences to the centre are exact enough.
    for (const Point3d& p : s.p) pts.push_back({p.x - cx, p.y - cy});
    std::sort(pts.begin(), pts.end());
    const auto cross = [](const std::pair<double, double>& o, const std::pair<double, double>& a, const std::pair<double, double>& b) {
      return (a.first - o.first) * (b.second - o.second) - (a.second - o.second) * (b.first - o.first);
    };
    std::vector<std::pair<double, double>> hull(2 * pts.size());
    size_t k = 0;
    for (size_t i = 0; i < pts.size(); ++i) {
      while (k >= 2 && cross(hull[k - 2], hull[k - 1], pts[i]) <= 0) --k;
      hull[k++] = pts[i];
    }
    for (size_t i = pts.size() - 1, t = k + 1; i > 0; --i) {
      while (k >= t && cross(hull[k - 2], hull[k - 1], pts[i - 1]) <= 0) --k;
      hull[k++] = pts[i - 1];
    }
    hull.resize(k - 1);
    double hull_area = 0.0, tri_area = 0.0;
    for (size_t i = 0; i < hull.size(); ++i) {
      const auto& a = hull[i];
      const auto& b = hull[(i + 1) % hull.size()];
      hull_area += 0.5 * (a.first * b.second - b.first * a.second);
    }
    for (const Poly& f : s.f) {
      const Point3d &a = s.p[static_cast<size_t>(f[0])], &b = s.p[static_cast<size_t>(f[1])], &c = s.p[static_cast<size_t>(f[2])];
      tri_area += 0.5 * ((b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x));
    }
    if (std::fabs(tri_area - hull_area) > 1e-9 * std::max(1.0, std::fabs(hull_area))) Bad("MeshFromPoints", "the triangulation does not tile the convex hull (points too close to collinear along a hull edge)");
  }
  return FromSoup(s);
}

Mesh MeshFromPoints(const PointCloud& cloud) {
  std::vector<Point3d> pts;
  for (int i = 0; i < cloud.PointCount(); ++i) pts.push_back(cloud.PointAt(i));
  return MeshFromPoints(pts);
}

std::vector<int> FacesByEdgeLength(const Mesh& mesh, double length, EdgeLengthTest test) {
  if (!(length > 0.0) || !Finite(length)) Bad("FacesByEdgeLength", "length must be positive and finite");
  const Soup s = ToSoup(mesh);
  std::vector<int> out;
  for (size_t i = 0; i < s.f.size(); ++i) {
    double lo, sh;
    EdgeExtremes(s, s.f[i], lo, sh);
    if (test == EdgeLengthTest::LongerThan ? lo > length : sh < length) out.push_back(static_cast<int>(i));
  }
  return out;
}

std::vector<int> FacesByAspectRatio(const Mesh& mesh, double ratio, AspectTest test) {
  if (!(ratio >= 1.0) || !Finite(ratio)) Bad("FacesByAspectRatio", "ratio must be finite and at least 1");
  const Soup s = ToSoup(mesh);
  std::vector<int> out;
  for (size_t i = 0; i < s.f.size(); ++i) {
    double lo, sh;
    EdgeExtremes(s, s.f[i], lo, sh);
    const double aspect = sh > 0.0 ? lo / sh : std::numeric_limits<double>::infinity();
    if (test == AspectTest::LargerThan ? aspect > ratio : aspect < ratio) out.push_back(static_cast<int>(i));
  }
  return out;
}

MeshSeparation SeparateFaces(const Mesh& mesh, const std::vector<int>& faces) {
  const Soup s = ToSoup(mesh);
  std::set<int> sel;
  for (int f : faces) {
    if (f < 0 || f >= static_cast<int>(s.f.size())) Bad("SeparateFaces", "face index out of range");
    sel.insert(f);
  }
  Soup a, b;
  a.p = s.p;
  b.p = s.p;
  for (size_t i = 0; i < s.f.size(); ++i) (sel.count(static_cast<int>(i)) ? a : b).f.push_back(s.f[i]);
  MeshSeparation out;
  out.extracted = FromSoup(Compact(a));
  out.remaining = FromSoup(Compact(b));
  out.faces.assign(sel.begin(), sel.end());
  return out;
}

Mesh UnweldVertices(const Mesh& mesh, const std::vector<int>& vertices) {
  Soup s = ToSoup(mesh);
  std::set<int> sel;
  for (int v : vertices) {
    if (v < 0 || v >= static_cast<int>(s.p.size())) Bad("UnweldVertices", "vertex index out of range");
    sel.insert(v);
  }
  std::set<int> seen;  // selected vertices whose original index is already taken by one face
  for (Poly& f : s.f)
    for (int& v : f) {
      if (!sel.count(v)) continue;
      if (seen.insert(v).second) continue;  // the first face keeps the original vertex
      const Point3d p = s.p[static_cast<size_t>(v)];
      v = static_cast<int>(s.p.size());
      s.p.push_back(p);
    }
  return FromSoup(s);
}

// ---------------------------------------------------------------------------------------------------------------------------------
// Curves
// ---------------------------------------------------------------------------------------------------------------------------------

Result SmoothCurveControlPoints(NurbsCurve& curve, double factor, bool x, bool y, bool z, bool keep_ends) {
  if (!(factor >= 0.0 && factor <= 1.0)) Bad("SmoothCurveControlPoints", "factor must lie in [0, 1]");
  ON_NurbsCurve& c = curve.raw();
  const int n = c.CVCount();
  if (n < 1) return Result::Failed;
  if (factor == 0.0 || (!x && !y && !z) || n < 2 || (keep_ends && n < 3)) return Result::NoOpAlreadySatisfied;
  std::vector<Point3d> old(static_cast<size_t>(n));
  for (int i = 0; i < n; ++i) c.GetCV(i, old[static_cast<size_t>(i)]);
  const bool rational = c.IsRational();
  for (int i = 0; i < n; ++i) {
    const bool is_end = (i == 0 || i == n - 1);
    if (keep_ends && is_end) continue;
    Point3d mean(0, 0, 0);
    int count = 0;
    if (i > 0) {
      mean += old[static_cast<size_t>(i - 1)];
      ++count;
    }
    if (i + 1 < n) {
      mean += old[static_cast<size_t>(i + 1)];
      ++count;
    }
    mean /= static_cast<double>(count);
    Point3d p = old[static_cast<size_t>(i)];
    const Point3d q((1.0 - factor) * p.x + factor * mean.x, (1.0 - factor) * p.y + factor * mean.y, (1.0 - factor) * p.z + factor * mean.z);
    if (x) p.x = q.x;
    if (y) p.y = q.y;
    if (z) p.z = q.z;
    double* cv = c.CV(i);
    const double w = rational ? cv[3] : 1.0;
    cv[0] = w * p.x;
    cv[1] = w * p.y;
    cv[2] = w * p.z;
  }
  return Result::Ok;
}

bool BestFitLine(const std::vector<Point3d>& points, ON_Line& line, double* rms) {
  const size_t n = points.size();
  if (n < 2) return false;
  Point3d m(0, 0, 0);
  for (const Point3d& p : points) {
    if (!Finite(p.x) || !Finite(p.y) || !Finite(p.z)) return false;
    m += p;
  }
  m /= static_cast<double>(n);
  double a[3][3] = {{0, 0, 0}, {0, 0, 0}, {0, 0, 0}};
  for (const Point3d& p : points) {
    const double d[3] = {p.x - m.x, p.y - m.y, p.z - m.z};
    for (int i = 0; i < 3; ++i)
      for (int j = 0; j < 3; ++j) a[i][j] += d[i] * d[j];
  }
  // Jacobi rotations on the symmetric 3 x 3 covariance matrix: v holds the eigenvectors as columns.
  double v[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
  for (int sweep = 0; sweep < 60; ++sweep) {
    double off = std::fabs(a[0][1]) + std::fabs(a[0][2]) + std::fabs(a[1][2]);
    if (off < 1e-300) break;
    for (int p = 0; p < 2; ++p)
      for (int q = p + 1; q < 3; ++q) {
        if (std::fabs(a[p][q]) < 1e-300) continue;
        const double theta = (a[q][q] - a[p][p]) / (2.0 * a[p][q]);
        const double t = (theta >= 0 ? 1.0 : -1.0) / (std::fabs(theta) + std::sqrt(theta * theta + 1.0));
        const double c = 1.0 / std::sqrt(t * t + 1.0), s = t * c;
        for (int k = 0; k < 3; ++k) {
          const double akp = a[k][p], akq = a[k][q];
          a[k][p] = c * akp - s * akq;
          a[k][q] = s * akp + c * akq;
        }
        for (int k = 0; k < 3; ++k) {
          const double apk = a[p][k], aqk = a[q][k];
          a[p][k] = c * apk - s * aqk;
          a[q][k] = s * apk + c * aqk;
        }
        for (int k = 0; k < 3; ++k) {
          const double vkp = v[k][p], vkq = v[k][q];
          v[k][p] = c * vkp - s * vkq;
          v[k][q] = s * vkp + c * vkq;
        }
      }
  }
  double ev[3] = {a[0][0], a[1][1], a[2][2]};
  int order[3] = {0, 1, 2};
  std::sort(order, order + 3, [&ev](int i, int j) { return ev[i] > ev[j]; });
  const double top = ev[order[0]], second = ev[order[1]];
  if (!(top > 1e-300)) return false;
  if (!(top - second > 1e-12 * top)) return false;
  Vector3d dir(v[0][order[0]], v[1][order[0]], v[2][order[0]]);
  dir.Unitize();
  double tmin = std::numeric_limits<double>::infinity(), tmax = -tmin, sq = 0.0;
  for (const Point3d& p : points) {
    const Vector3d d = p - m;
    const double t = d * dir;
    tmin = std::min(tmin, t);
    tmax = std::max(tmax, t);
    sq += d * d - t * t;
  }
  line = ON_Line(m + tmin * dir, m + tmax * dir);
  if (rms) *rms = std::sqrt(std::max(0.0, sq) / static_cast<double>(n));
  return true;
}

bool BestFitLineThroughControlPoints(const NurbsCurve& curve, ON_Line& line, double* rms) {
  std::vector<Point3d> pts;
  for (int i = 0; i < curve.ControlPointCount(); ++i) pts.push_back(curve.ControlPointAt(i));
  return BestFitLine(pts, line, rms);
}

bool BestFitLineThroughPointCloud(const PointCloud& cloud, ON_Line& line, double* rms) {
  std::vector<Point3d> pts;
  for (int i = 0; i < cloud.PointCount(); ++i) pts.push_back(cloud.PointAt(i));
  return BestFitLine(pts, line, rms);
}

Result InsertLineIntoCurve(const NurbsCurve& curve, double t0, double t1, NurbsCurve& out) {
  if (curve.IsClosed()) return Result::Failed;
  const Interval dom = curve.Domain();
  if (!Finite(t0) || !Finite(t1) || t0 < dom.min || t1 > dom.max || t1 < dom.min || t0 > dom.max) return Result::Failed;
  if (t0 > t1) std::swap(t0, t1);
  const double span = dom.max - dom.min;
  if (!(t1 - t0 > 1e-12 * span)) return Result::Failed;
  const Point3d p0 = curve.PointAt(t0), p1 = curve.PointAt(t1);
  NurbsCurve line = NurbsCurve::FromControlPoints({p0, p1}, 1);
  if (curve.Degree() > 1 && line.ElevateDegree(curve.Degree()) == Result::Failed) return Result::Failed;
  if (curve.IsRational() && line.MakeRational() == Result::Failed) return Result::Failed;
  NurbsCurve result;
  bool have = false;
  if (t0 - dom.min > 1e-12 * span) {
    result = curve;
    if (result.Trim(dom.min, t0) != Result::Ok) return Result::Failed;
    have = true;
  }
  if (!have) {
    result = line;
  } else if (result.Join(line, 1e-9) != Result::Ok) {
    return Result::Failed;
  }
  if (dom.max - t1 > 1e-12 * span) {
    NurbsCurve tail = curve;
    if (tail.Trim(t1, dom.max) != Result::Ok) return Result::Failed;
    if (result.Join(tail, 1e-9) != Result::Ok) return Result::Failed;
  }
  out = result;
  return Result::Ok;
}

NurbsCurve HandleCurve(const std::vector<BezierAnchor>& anchors) {
  const int n = static_cast<int>(anchors.size());
  if (n < 2) Bad("HandleCurve", "at least two anchors are required");
  const int cvs = 3 * (n - 1) + 1;
  NurbsCurve out;
  ON_NurbsCurve& c = out.raw();
  c.Create(3, false, 4, cvs);
  for (int a = 0; a < n; ++a) {
    const BezierAnchor& an = anchors[static_cast<size_t>(a)];
    c.SetCV(3 * a, an.point);
    if (a > 0) c.SetCV(3 * a - 1, an.point + an.in_handle);
    if (a + 1 < n) c.SetCV(3 * a + 1, an.point + an.out_handle);
  }
  for (int g = 0; g < n; ++g)
    for (int k = 0; k < 3; ++k) c.SetKnot(3 * g + k, static_cast<double>(g));
  return out;
}

Result StretchCurve(NurbsCurve& curve, const Point3d& lo, const Point3d& hi, const Vector3d& offset, int* moved) {
  if (lo.x > hi.x || lo.y > hi.y || lo.z > hi.z) Bad("StretchCurve", "the window has lo > hi on some axis");
  ON_NurbsCurve& c = curve.raw();
  const bool rational = c.IsRational();
  int count = 0;
  for (int i = 0; i < c.CVCount(); ++i) {
    Point3d p;
    c.GetCV(i, p);
    if (p.x < lo.x || p.x > hi.x || p.y < lo.y || p.y > hi.y || p.z < lo.z || p.z > hi.z) continue;
    double* cv = c.CV(i);
    const double w = rational ? cv[3] : 1.0;
    cv[0] = w * (p.x + offset.x);
    cv[1] = w * (p.y + offset.y);
    cv[2] = w * (p.z + offset.z);
    ++count;
  }
  if (moved) *moved = count;
  return count > 0 ? Result::Ok : Result::NoOpAlreadySatisfied;
}

std::vector<NurbsCurve> CurvesThroughSurfaceControlPoints(const NurbsSurface& surface, bool along_u, int degree) {
  std::vector<NurbsCurve> out;
  const int nu = surface.CVCountU(), nv = surface.CVCountV();
  const int along = along_u ? nu : nv, across = along_u ? nv : nu;
  if (along < 2) return out;
  CurveInterpolationOptions opt;
  opt.degree = std::max(1, std::min(degree, along - 1));
  for (int k = 0; k < across; ++k) {
    std::vector<Point3d> pts;
    for (int i = 0; i < along; ++i) pts.push_back(along_u ? surface.ControlPointAt(i, k) : surface.ControlPointAt(k, i));
    NurbsCurve c;
    if (InterpolateCurve(pts, opt, c) != Result::Ok) Bad("CurvesThroughSurfaceControlPoints", "two consecutive control points coincide");
    out.push_back(c);
  }
  return out;
}

NurbsCurve SketchToCurve(const std::vector<Point3d>& samples, bool smooth) {
  if (samples.size() < 2) Bad("SketchToCurve", "at least two samples are required");
  for (size_t i = 0; i + 1 < samples.size(); ++i)
    if (samples[i].DistanceTo(samples[i + 1]) <= 0.0) Bad("SketchToCurve", "two consecutive samples are equal");
  if (!smooth || samples.size() == 2) return NurbsCurve::FromControlPoints(samples, 1);
  CurveInterpolationOptions opt;
  opt.degree = std::min<int>(3, static_cast<int>(samples.size()) - 1);
  NurbsCurve c;
  if (InterpolateCurve(samples, opt, c) != Result::Ok) Bad("SketchToCurve", "the samples cannot be interpolated");
  return c;
}

// ---------------------------------------------------------------------------------------------------------------------------------
// Surfaces and solids
// ---------------------------------------------------------------------------------------------------------------------------------

Brep MakeParaboloid(const Point3d& focus, const Vector3d& direction, double focal_length, double depth, bool solid) {
  if (!(direction.Length() > 0.0) || !Finite(direction.Length())) Bad("MakeParaboloid", "the direction must be a non-zero vector");
  if (!(focal_length > 0.0) || !Finite(focal_length) || !(depth > 0.0) || !Finite(depth)) Bad("MakeParaboloid", "focal length and depth must be positive and finite");
  Vector3d d = direction;
  d.Unitize();
  Vector3d u = std::fabs(d.x) < 0.9 ? Vector3d(1, 0, 0) : Vector3d(0, 1, 0);
  u -= (u * d) * d;
  u.Unitize();
  const double R = std::sqrt(4.0 * focal_length * depth);
  const Point3d vertex = focus - focal_length * d;
  // y = h (x / R)^2 is the quadratic Bezier with control points (0, 0), (R / 2, 0), (R, h): x(s) = R s, y(s) = h s^2.
  NurbsCurve profile = NurbsCurve::FromControlPoints({vertex, vertex + 0.5 * R * u, vertex + R * u + depth * d}, 2);
  return Brep::Revolve(profile, vertex, d, 2.0 * ON_PI, solid);
}

std::vector<TangentSphere> SpheresTangentToThreePlanes(const ON_Plane& a, const ON_Plane& b, const ON_Plane& c, double radius) {
  if (!(radius > 0.0) || !Finite(radius)) Bad("SpheresTangentToThreePlanes", "radius must be positive and finite");
  const ON_Plane* pl[3] = {&a, &b, &c};
  Vector3d n[3];
  double d[3];
  for (int i = 0; i < 3; ++i) {
    n[i] = pl[i]->zaxis;
    n[i].Unitize();
    d[i] = n[i] * Vector3d(pl[i]->origin);
  }
  const double det = n[0] * ON_CrossProduct(n[1], n[2]);
  std::vector<TangentSphere> out;
  if (std::fabs(det) < 1e-12) return out;
  const Vector3d c12 = ON_CrossProduct(n[1], n[2]), c20 = ON_CrossProduct(n[2], n[0]), c01 = ON_CrossProduct(n[0], n[1]);
  for (int mask = 0; mask < 8; ++mask) {
    TangentSphere t;
    double rhs[3];
    for (int i = 0; i < 3; ++i) {
      t.sides[i] = (mask >> i) & 1 ? -1 : 1;
      rhs[i] = d[i] + t.sides[i] * radius;
    }
    // Solve n_i . x = rhs_i by Cramer's rule through the cross products of the rows.
    const Vector3d x = (rhs[0] * c12 + rhs[1] * c20 + rhs[2] * c01) / det;
    t.sphere = ON_Sphere(Point3d(x.x, x.y, x.z), radius);
    out.push_back(t);
  }
  return out;
}

bool SphereTangentToThreePlanesNear(const ON_Plane& a, const ON_Plane& b, const ON_Plane& c, double radius, const Point3d& near_point, ON_Sphere& out) {
  const ON_Plane* pl[3] = {&a, &b, &c};
  int want[3];
  for (int i = 0; i < 3; ++i) {
    Vector3d n = pl[i]->zaxis;
    n.Unitize();
    want[i] = (near_point - pl[i]->origin) * n >= 0.0 ? 1 : -1;
  }
  for (const TangentSphere& t : SpheresTangentToThreePlanes(a, b, c, radius))
    if (t.sides[0] == want[0] && t.sides[1] == want[1] && t.sides[2] == want[2]) {
      out = t.sphere;
      return true;
    }
  return false;
}

// ---------------------------------------------------------------------------------------------------------------------------------
// Batch 2
// ---------------------------------------------------------------------------------------------------------------------------------

namespace {

// True when every trim of the face's outer loop is an edge of the surface's own parameter rectangle (the face is not trimmed outside).
bool OuterLoopIsTheNaturalBoundary(const ON_Brep& b, const ON_BrepFace& face) {
  for (int k = 0; k < face.m_li.Count(); ++k) {
    const ON_BrepLoop& loop = b.m_L[face.m_li[k]];
    if (loop.m_type != ON_BrepLoop::outer) continue;
    for (int t = 0; t < loop.TrimCount(); ++t) {
      const ON_Surface::ISO iso = loop.Trim(t)->m_iso;
      if (iso != ON_Surface::S_iso && iso != ON_Surface::E_iso && iso != ON_Surface::W_iso && iso != ON_Surface::N_iso) return false;
    }
    return true;
  }
  return false;
}

}  // namespace

int UntrimAll(Brep& brep) {
  int removed = 0;
  const int faces = brep.raw().m_F.Count();
  for (int fi = 0; fi < faces; ++fi) {
    if (brep.raw().m_F[fi].m_face_index < 0) continue;
    if (OuterLoopIsTheNaturalBoundary(brep.raw(), brep.raw().m_F[fi])) continue;
    if (brep.RemoveOuterTrim(fi) == Result::Ok) ++removed;
  }
  removed += brep.RemoveAllHoleLoopsInBrep();
  return removed;
}

std::vector<NurbsCurve> DecomposeCurveToBeziers(const NurbsCurve& curve) {
  std::vector<NurbsCurve> out;
  ON_NurbsCurve w = curve.raw();
  if (!w.IsValid() || w.CVCount() < w.Order()) return out;
  if (!w.MakePiecewiseBezier(false)) return out;
  const int deg = w.Degree(), order = w.Order();
  const int spans = (w.CVCount() - 1) / deg;
  const int stride = w.CVSize();
  for (int k = 0; k < spans; ++k) {
    NurbsCurve piece;
    ON_NurbsCurve& bz = piece.raw();
    bz.Create(w.Dimension(), w.IsRational(), order, order);
    for (int j = 0; j < order; ++j) std::copy(w.CV(k * deg + j), w.CV(k * deg + j) + stride, bz.CV(j));
    const double t0 = w.Knot(k * deg), t1 = w.Knot((k + 1) * deg);
    for (int j = 0; j < deg; ++j) {
      bz.SetKnot(j, t0);
      bz.SetKnot(deg + j, t1);
    }
    out.push_back(piece);
  }
  return out;
}

namespace {

// Joins `piece` onto the end of `chain` (reversing it when its far end is the one that meets); false when neither end meets.
bool AppendPiece(NurbsCurve& chain, const NurbsCurve& piece, double tolerance) {
  const Point3d end = chain.raw().PointAtEnd();
  if (end.DistanceTo(piece.raw().PointAtStart()) > tolerance && end.DistanceTo(piece.raw().PointAtEnd()) > tolerance) return false;
  NurbsCurve other = piece;
  const int degree = std::max(chain.Degree(), other.Degree());
  if (chain.Degree() < degree && chain.ElevateDegree(degree) == Result::Failed) return false;
  if (other.Degree() < degree && other.ElevateDegree(degree) == Result::Failed) return false;
  if (chain.IsRational() != other.IsRational()) {
    if (!chain.IsRational()) chain.MakeRational();
    if (!other.IsRational()) other.MakeRational();
  }
  return chain.Join(other, tolerance) == Result::Ok;
}

}  // namespace

std::vector<NurbsCurve> DuplicateBorder(const Brep& brep, double tolerance) {
  const ON_Brep& b = brep.raw();
  std::vector<NurbsCurve> pieces;
  for (int ei = 0; ei < b.m_E.Count(); ++ei) {
    const ON_BrepEdge& e = b.m_E[ei];
    if (e.m_edge_index < 0 || e.TrimCount() != 1) continue;
    const ON_Curve* c = e.EdgeCurveOf();
    if (!c) continue;
    NurbsCurve piece;
    if (!c->GetNurbForm(piece.raw())) continue;
    pieces.push_back(piece);
  }
  std::vector<bool> used(pieces.size(), false);
  std::vector<NurbsCurve> out;
  for (size_t i = 0; i < pieces.size(); ++i) {
    if (used[i]) continue;
    used[i] = true;
    NurbsCurve chain = pieces[i];
    bool reversed_once = false;
    while (chain.raw().PointAtStart().DistanceTo(chain.raw().PointAtEnd()) > tolerance) {
      bool grew = false;
      for (size_t j = 0; j < pieces.size() && !grew; ++j) {
        if (used[j]) continue;
        NurbsCurve trial = chain;
        if (AppendPiece(trial, pieces[j], tolerance)) {
          chain = trial;
          used[j] = true;
          grew = true;
        }
      }
      if (grew) continue;
      if (reversed_once) break;
      chain.Reverse();
      reversed_once = true;
    }
    out.push_back(chain);
  }
  return out;
}

std::vector<NurbsCurve> DuplicateBorder(const Mesh& mesh) {
  std::vector<NurbsCurve> out;
  for (const std::vector<int>& loop : mesh.NakedEdgeLoops()) {
    std::vector<Point3d> pts;
    for (int v : loop) {
      const ON_3fPoint& p = mesh.raw().m_V[v];
      pts.emplace_back(p.x, p.y, p.z);
    }
    if (pts.size() < 3) continue;
    pts.push_back(pts.front());
    out.push_back(NurbsCurve::FromControlPoints(pts, 1));
  }
  return out;
}

Result ApplyCurveToSurface(const NurbsCurve& curve, const ON_Plane& reference, double x0, double y0, double x1, double y1,
                           const NurbsSurface& surface, NurbsCurve& out, double tolerance) {
  if (!(x1 > x0) || !(y1 > y0) || !(tolerance > 0.0)) return Result::Failed;
  const Interval ct = curve.Domain();
  const Interval du = surface.Domain(0), dv = surface.Domain(1);
  const auto map = [&](double t, Point3d& image) {
    double x = 0.0, y = 0.0;
    if (!reference.ClosestPointTo(curve.PointAt(t), &x, &y)) return false;
    const double fx = (x - x0) / (x1 - x0), fy = (y - y0) / (y1 - y0);
    const double eps = 1e-9 / std::max(x1 - x0, y1 - y0);
    if (fx < -eps || fx > 1.0 + eps || fy < -eps || fy > 1.0 + eps) return false;
    image = surface.PointAt(du.min + std::min(1.0, std::max(0.0, fx)) * (du.max - du.min), dv.min + std::min(1.0, std::max(0.0, fy)) * (dv.max - dv.min));
    return true;
  };
  for (int count = 32; count <= 4096; count *= 2) {
    std::vector<Point3d> pts;
    std::vector<double> ts;
    for (int i = 0; i <= count; ++i) {
      Point3d q;
      const double t = ct.min + (ct.max - ct.min) * i / count;
      if (!map(t, q)) return Result::Failed;
      if (!pts.empty() && pts.back().DistanceTo(q) <= 0.0) continue;
      pts.push_back(q);
      ts.push_back(t);
    }
    if (pts.size() < 4) return Result::Failed;
    CurveInterpolationOptions opt;
    opt.degree = 3;
    NurbsCurve fit;
    if (InterpolateCurve(pts, opt, fit) != Result::Ok) return Result::Failed;
    double worst = 0.0;
    for (size_t i = 0; i + 1 < ts.size(); ++i) {
      Point3d q;
      if (!map(0.5 * (ts[i] + ts[i + 1]), q)) return Result::Failed;
      worst = std::max(worst, fit.ClosestPoint(q).DistanceTo(q));
    }
    if (worst <= tolerance) {
      out = fit;
      return Result::Ok;
    }
  }
  return Result::Failed;
}

Result MoveSurfaceControlPointsUVN(NurbsSurface& surface, const std::vector<std::pair<int, int>>& points, double du, double dv, double dn) {
  if (points.empty()) return Result::NoOpAlreadySatisfied;
  const int nu = surface.CVCountU(), nv = surface.CVCountV();
  std::vector<Point3d> target;
  for (const auto& ij : points) {
    const int i = ij.first, j = ij.second;
    if (i < 0 || i >= nu || j < 0 || j >= nv) return Result::Failed;
    Vector3d u(0, 0, 0), v(0, 0, 0);
    if (nu > 1) u = surface.ControlPointAt(std::min(i + 1, nu - 1), j) - surface.ControlPointAt(std::max(i - 1, 0), j);
    if (nv > 1) v = surface.ControlPointAt(i, std::min(j + 1, nv - 1)) - surface.ControlPointAt(i, std::max(j - 1, 0));
    Vector3d n = ON_CrossProduct(u, v);
    if (!u.Unitize() || !v.Unitize() || !n.Unitize()) return Result::Failed;
    target.push_back(surface.ControlPointAt(i, j) + du * u + dv * v + dn * n);
  }
  ON_NurbsSurface& raw = surface.raw();
  const bool rational = raw.IsRational();
  for (size_t k = 0; k < points.size(); ++k) {
    double* cv = raw.CV(points[k].first, points[k].second);
    const double w = rational ? cv[3] : 1.0;
    cv[0] = w * target[k].x;
    cv[1] = w * target[k].y;
    cv[2] = w * target[k].z;
  }
  return Result::Ok;
}

Brep CutPlane(const Brep& object, const ON_Plane& plane, double margin) {
  IntersectOptions opt;
  opt.tolerance = 1e-6;
  opt.mesh_tolerance = 0.01;
  const auto sections = SectionBrepByPlaneJoined(object.raw(), plane, opt);
  double xmin = 1e300, xmax = -1e300, ymin = 1e300, ymax = -1e300;
  for (const auto& sec : sections) {
    const int samples = 4000;
    const Interval d = sec.curve.Domain();
    for (int i = 0; i <= samples; ++i) {
      double x = 0.0, y = 0.0;
      plane.ClosestPointTo(sec.curve.PointAt(d.min + (d.max - d.min) * i / samples), &x, &y);
      xmin = std::min(xmin, x);
      xmax = std::max(xmax, x);
      ymin = std::min(ymin, y);
      ymax = std::max(ymax, y);
    }
  }
  if (!(xmax >= xmin) || sections.empty()) Bad("CutPlane", "the plane does not cut the object");
  xmin -= margin;
  ymin -= margin;
  xmax += margin;
  ymax += margin;
  if (!(xmax > xmin) || !(ymax > ymin)) Bad("CutPlane", "the section has no extent");
  const auto at = [&plane](double x, double y) { return Point3d(plane.PointAt(x, y)); };
  const NurbsSurface rect = NurbsSurface::FromControlGrid({at(xmin, ymin), at(xmin, ymax), at(xmax, ymin), at(xmax, ymax)}, 2, 2, 1, 1);
  return Brep::FromSurface(rect);
}

std::vector<SetIntersection> IntersectTwoSets(const std::vector<NurbsCurve>& a, const std::vector<NurbsCurve>& b, double tolerance) {
  if (!(tolerance > 0.0)) Bad("IntersectTwoSets", "tolerance must be positive");
  IntersectOptions opt;
  opt.tolerance = tolerance;
  std::vector<SetIntersection> out;
  for (size_t i = 0; i < a.size(); ++i)
    for (size_t j = 0; j < b.size(); ++j)
      for (const CurveCurveHit& h : IntersectCurves(a[i].raw(), b[j].raw(), opt)) {
        SetIntersection s;
        s.a_index = static_cast<int>(i);
        s.b_index = static_cast<int>(j);
        s.point = h.point;
        s.ta = h.ta;
        s.tb = h.tb;
        out.push_back(s);
      }
  std::sort(out.begin(), out.end(), [](const SetIntersection& x, const SetIntersection& y) {
    if (x.a_index != y.a_index) return x.a_index < y.a_index;
    if (x.b_index != y.b_index) return x.b_index < y.b_index;
    return x.ta < y.ta;
  });
  return out;
}

// ---------------------------------------------------------------------------------------------------------------------------------
// Batch 3
// ---------------------------------------------------------------------------------------------------------------------------------

Mesh ExtractUvMesh(const Mesh& mesh) {
  if (!mesh.HasTextureCoordinates()) Bad("ExtractUvMesh", "the mesh has no texture coordinates");
  Soup s = ToSoup(mesh);
  for (size_t i = 0; i < s.p.size(); ++i) {
    const Point2d uv = mesh.TextureCoordinateAt(static_cast<int>(i));
    s.p[i] = Point3d(uv.x, uv.y, 0.0);
  }
  return FromSoup(s);
}

MeshSplitPieces MeshSplitByMesh(const Mesh& target, const Mesh& cutter) {
  MeshSplitPieces out;
  out.outside = BooleanCombine(target, cutter, BooleanOp::Difference);
  out.inside = BooleanCombine(target, cutter, BooleanOp::Intersection);
  return out;
}

MeshBooleanSplitPieces MeshBooleanSplitOfMeshes(const Mesh& a, const Mesh& b) {
  MeshBooleanSplitPieces out;
  out.a_only = BooleanCombine(a, b, BooleanOp::Difference);
  out.common = BooleanCombine(a, b, BooleanOp::Intersection);
  out.b_only = BooleanCombine(b, a, BooleanOp::Difference);
  return out;
}

SubD MakeSubDCone(int vertical, int radial, double radius, double height, bool cap_base) {
  return SubD::FromControlMesh(MakeConeMeshByCounts(vertical, radial, radius, height, cap_base));
}

ON_Line LineFromAngle(const Point3d& start, const Vector3d& reference, double angle, double length, const Vector3d& plane_normal) {
  Vector3d r = reference, n = plane_normal;
  if (!r.Unitize() || !n.Unitize() || !Finite(angle) || !Finite(length)) Bad("LineFromAngle", "reference, plane normal, angle and length must be finite and non-zero vectors");
  const Vector3d d = std::cos(angle) * r + std::sin(angle) * ON_CrossProduct(n, r) + (1.0 - std::cos(angle)) * (n * r) * n;
  return ON_Line(start, start + length * d);
}

bool LineBisector(const Point3d& vertex, const Point3d& a, const Point3d& b, double length, ON_Line& out) {
  Vector3d u = a - vertex, v = b - vertex;
  if (!u.Unitize() || !v.Unitize()) return false;
  Vector3d d = u + v;
  if (!d.Unitize() || d.Length() < 0.5) return false;
  out = ON_Line(vertex, vertex + length * d);
  return true;
}

bool LinePerpendicularToCurve(const Point3d& from, const NurbsCurve& curve, ON_Line& out) {
  const double t = curve.ClosestPointParameter(from);
  const Point3d foot = curve.PointAt(t);
  const Vector3d v = foot - from;
  if (v.Length() <= 1e-12) return false;
  Vector3d u = v;
  u.Unitize();
  if (std::fabs(u * curve.TangentAt(t)) > 1e-6) return false;
  out = ON_Line(from, foot);
  return true;
}

std::vector<ON_Line> LinesTangentFromPoint(const Point3d& from, const NurbsCurve& curve, const Vector3d& plane_normal) {
  std::vector<ON_Line> out;
  Vector3d n = plane_normal;
  if (!n.Unitize()) return out;
  // A point on the curve has only the degenerate tangent through itself (a zero-length line): no tangent line. (Without this guard the sign-change search below
  // treats g = 0 at a sample as a root and returns a spurious short line to a point about one sample step away.)
  if (curve.PointAt(curve.ClosestPointParameter(from)).DistanceTo(from) <= 1e-9) return out;
  const Interval d = curve.Domain();
  const auto g = [&](double t) { return ON_CrossProduct(curve.PointAt(t) - from, curve.TangentAt(t)) * n; };
  const int samples = 720;
  double t0 = d.min, g0 = g(t0);
  for (int i = 1; i <= samples; ++i) {
    const double t1 = d.min + (d.max - d.min) * i / samples, g1 = g(t1);
    if (g0 == 0.0 || (g0 < 0.0) != (g1 < 0.0)) {
      double lo = t0, hi = t1, glo = g0;
      for (int k = 0; k < 80; ++k) {
        const double mid = 0.5 * (lo + hi), gm = g(mid);
        if ((gm < 0.0) == (glo < 0.0)) {
          lo = mid;
          glo = gm;
        } else {
          hi = mid;
        }
      }
      const double t = 0.5 * (lo + hi);
      const Point3d touch = curve.PointAt(t);
      if (touch.DistanceTo(from) > 1e-9) {
        bool duplicate = false;
        for (const ON_Line& l : out) duplicate = duplicate || l.to.DistanceTo(touch) < 1e-7;
        if (!duplicate) out.push_back(ON_Line(from, touch));
      }
    }
    t0 = t1;
    g0 = g1;
  }
  return out;
}

ON_Line LineVertical(const Point3d& start, double length, const Vector3d& up) {
  Vector3d u = up;
  if (!u.Unitize() || !Finite(length)) Bad("LineVertical", "up must be a non-zero vector and length finite");
  return ON_Line(start, start + length * u);
}

ON_Line LineFromMidpoint(const Point3d& mid, const Point3d& end) { return ON_Line(mid + (mid - end), end); }

// ---------------------------------------------------------------------------------------------------------------------------------
// Batch 4
// ---------------------------------------------------------------------------------------------------------------------------------

Result ArcBlend(const Point3d& p0, const Vector3d& t0_in, const Point3d& p1, const Vector3d& t1_in, NurbsCurve& out) {
  Vector3d t0 = t0_in, t1 = t1_in;
  if (!t0.Unitize() || !t1.Unitize()) return Result::Failed;
  const Vector3d v = p1 - p0;
  const double vv = v * v;
  if (!(vv > 0.0) || !Finite(vv)) return Result::Failed;
  const Vector3d t = t0 + t1;
  const double vt = v * t;
  const Vector3d dt01 = t0 - t1;
  const double a = dt01 * dt01;  // 2 (1 - t0.t1), taken from the difference so that tangents a hair apart do not round it to nothing
  double d;
  if (a < 1e-12) {
    if (!(vt > 0.0)) return Result::Failed;
    d = vv / (2.0 * vt);
  } else if (vt >= 0.0) {
    d = vv / (vt + std::sqrt(vt * vt + a * vv));  // the same positive root as below, without the cancellation of -vt + sqrt(..) when a is small
  } else {
    d = (-vt + std::sqrt(vt * vt + a * vv)) / a;
  }
  if (!(d > 0.0) || !Finite(d)) return Result::Failed;
  const Point3d q0 = p0 + d * t0, q1 = p1 - d * t1;
  const Point3d joint = Point3d(0.5 * (q0.x + q1.x), 0.5 * (q0.y + q1.y), 0.5 * (q0.z + q1.z));
  Vector3d tj = q1 - q0;
  if (!tj.Unitize()) return Result::Failed;
  const auto weight = [](const Vector3d& from, const Vector3d& to) {
    const double dot = std::max(-1.0, std::min(1.0, from * to));
    return std::cos(0.5 * std::acos(dot));
  };
  const double w1 = weight(t0, tj), w2 = weight(tj, t1);
  if (!(w1 > 1e-9) || !(w2 > 1e-9)) return Result::Failed;  // an arc sweeping a half turn or more is not a quadratic
  ON_NurbsCurve c3;
  c3.Create(3, true, 3, 5);
  const Point3d cps[5] = {p0, q0, joint, q1, p1};
  const double ws[5] = {1.0, w1, 1.0, w2, 1.0};
  for (int i = 0; i < 5; ++i) c3.SetCV(i, ON_4dPoint(ws[i] * cps[i].x, ws[i] * cps[i].y, ws[i] * cps[i].z, ws[i]));
  const double knots[6] = {0, 0, 1, 1, 2, 2};
  for (int i = 0; i < 6; ++i) c3.SetKnot(i, knots[i]);
  out.raw() = c3;
  return Result::Ok;
}

Result ArcBlendCurves(const NurbsCurve& a, bool a_at_end, const NurbsCurve& b, bool b_at_end, NurbsCurve& out) {
  const Interval da = a.Domain(), db = b.Domain();
  const double ta = a_at_end ? da.max : da.min, tb = b_at_end ? db.max : db.min;
  Vector3d t0 = a.TangentAt(ta), t1 = b.TangentAt(tb);
  if (!a_at_end) t0 = -t0;  // leave the start of `a` backwards along the curve
  if (b_at_end) t1 = -t1;   // arrive at the end of `b` against its direction
  return ArcBlend(a.PointAt(ta), t0, b.PointAt(tb), t1, out);
}

// ---------------------------------------------------------------------------------------------------------------------------------
// Batch 5
// ---------------------------------------------------------------------------------------------------------------------------------

Result PlaceHole(Brep& brep, int face_index, const std::vector<Point3d>& outline_in, const Vector3d& direction, double tolerance) {
  if (face_index < 0 || face_index >= brep.raw().m_F.Count()) throw std::out_of_range("dino8::kernel::PlaceHole: face_index out of range");
  std::vector<Point3d> outline = outline_in;
  if (outline.size() >= 2 && outline.front().DistanceTo(outline.back()) <= tolerance) outline.pop_back();
  if (outline.size() < 3) return Result::Failed;
  const ON_Surface* surface = brep.raw().m_F[face_index].SurfaceOf();
  ON_Plane plane;
  if (!surface || !surface->IsPlanar(&plane, tolerance)) return Result::Failed;
  Vector3d d = direction;
  if (!d.Unitize()) return Result::Failed;
  const double denom = d * plane.zaxis;
  if (std::fabs(denom) < 1e-9) return Result::Failed;
  std::vector<Point3d> projected;
  for (const Point3d& p : outline) projected.push_back(p + (((plane.origin - p) * plane.zaxis) / denom) * d);
  std::vector<NurbsCurve> edges;
  for (size_t i = 0; i < projected.size(); ++i) {
    const Point3d& a = projected[i];
    const Point3d& b = projected[(i + 1) % projected.size()];
    if (a.DistanceTo(b) <= tolerance) return Result::Failed;
    edges.push_back(NurbsCurve::FromControlPoints({a, b}, 1));
  }
  Brep copy = brep;
  const Brep wire = Brep::WireBody(edges, tolerance);
  if (copy.AddHoleLoop(face_index, wire, tolerance).result != Result::Ok) return Result::Failed;
  brep = copy;
  return Result::Ok;
}

Mesh MatchVertexPositions(const Mesh& mesh, int a, int b, MatchMode mode) {
  Soup s = ToSoup(mesh);
  const int n = static_cast<int>(s.p.size());
  if (a < 0 || b < 0 || a >= n || b >= n) Bad("MatchVertexPositions", "vertex index out of range");
  if (a == b) Bad("MatchVertexPositions", "the two vertices are the same");
  const Point3d pa = s.p[static_cast<size_t>(a)], pb = s.p[static_cast<size_t>(b)];
  const Point3d mid(0.5 * (pa.x + pb.x), 0.5 * (pa.y + pb.y), 0.5 * (pa.z + pb.z));
  if (mode == MatchMode::ToSecond) {
    s.p[static_cast<size_t>(a)] = pb;
  } else if (mode == MatchMode::ToFirst) {
    s.p[static_cast<size_t>(b)] = pa;
  } else {
    s.p[static_cast<size_t>(a)] = mid;
    s.p[static_cast<size_t>(b)] = mid;
  }
  return FromSoup(s);
}

Mesh ExtractRenderMesh(const Brep& brep, double chord_tolerance) {
  if (!(chord_tolerance > 0.0) || !Finite(chord_tolerance)) Bad("ExtractRenderMesh", "chord_tolerance must be positive and finite");
  return brep.TessellateToClosedMeshAdaptive(chord_tolerance);
}

// ---------------------------------------------------------------------------------------------------------------------------------
// Batch 6
// ---------------------------------------------------------------------------------------------------------------------------------

std::vector<ContourPoint> ContourCurvePoints(const NurbsCurve& curve, const ON_Plane& base_plane, double spacing, double tolerance) {
  if (!(spacing > 0.0) || !Finite(spacing) || !(tolerance > 0.0) || !Finite(tolerance)) Bad("ContourCurvePoints", "spacing and tolerance must be positive and finite");
  std::vector<ContourPoint> out;
  Vector3d n = base_plane.zaxis;
  if (!n.Unitize() || curve.ControlPointCount() == 0) return {};
  double lo = std::numeric_limits<double>::infinity(), hi = -std::numeric_limits<double>::infinity();
  for (int i = 0; i < curve.ControlPointCount(); ++i) {
    const double h = (curve.ControlPointAt(i) - base_plane.origin) * n;
    lo = std::min(lo, h);
    hi = std::max(hi, h);
  }
  IntersectOptions opt;
  opt.tolerance = tolerance;
  const long first = static_cast<long>(std::ceil(lo / spacing - 1e-9)), last = static_cast<long>(std::floor(hi / spacing + 1e-9));
  if (last - first > 100000) Bad("ContourCurvePoints", "the spacing is too small for the extent of the curve");
  for (long k = first; k <= last; ++k) {
    const double offset = static_cast<double>(k) * spacing;
    ON_Plane plane = base_plane;
    plane.origin = base_plane.origin + offset * n;
    plane.UpdateEquation();
    std::vector<CurvePlaneHit> hits = IntersectCurvePlane(curve.raw(), plane, opt);
    std::sort(hits.begin(), hits.end(), [](const CurvePlaneHit& a, const CurvePlaneHit& b) { return a.t < b.t; });
    for (const CurvePlaneHit& h : hits) {
      ContourPoint cp;
      cp.offset = offset;
      cp.point = h.point;
      cp.t = h.t;
      out.push_back(cp);
    }
  }
  return out;
}

// ---------------------------------------------------------------------------------------------------------------------------------
// Batch 7
// ---------------------------------------------------------------------------------------------------------------------------------

std::vector<int> InitFaceSets(const Mesh& mesh, FaceSetInit mode, double angle_degrees) {
  if (!(angle_degrees >= 0.0) || !Finite(angle_degrees)) Bad("InitFaceSets", "the angle must be finite and not negative");
  const int faces = mesh.FaceCount();
  std::vector<int> ids(static_cast<size_t>(faces), 0);
  int next = 1;
  for (int f = 0; f < faces; ++f) {
    if (ids[static_cast<size_t>(f)] != 0) continue;
    // LooseParts is the same flood fill with a angle large enough to cross every manifold edge.
    const std::vector<int> region = mode == FaceSetInit::LooseParts ? FlatLinkedFaces(mesh, f, 180.0) : FlatLinkedFaces(mesh, f, angle_degrees);
    for (int r : region)
      if (ids[static_cast<size_t>(r)] == 0) ids[static_cast<size_t>(r)] = next;
    ++next;
  }
  return ids;
}

}  // namespace dino8::kernel
