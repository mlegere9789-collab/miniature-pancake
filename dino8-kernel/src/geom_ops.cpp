#include "dino8/kernel/geom_ops.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <map>
#include <set>
#include <stdexcept>
#include <string>

#include "dino8/kernel/curve_interpolate.h"
#include "dino8/kernel/delaunay.h"
#include "dino8/kernel/mesh_edit.h"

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

}  // namespace dino8::kernel
