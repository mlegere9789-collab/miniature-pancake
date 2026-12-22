// Register-row nodes (squad "flow", wave 24): Sphere 4Pt, Convex Hull 3D, Length Parameter, Rotate 3D, Colour HSV, Colour LCH,
// Rectangular Grid, Proximity 2D, Proximity 3D, Convert Units and Power of E. Every behaviour has a headless oracle in
// dino8-kernel/tests/extra/sq24_flow_*.cpp (a closed form, a published standard or a separate re-derivation written in the test),
// never read back from this file. Where a description leaves a corner open, the choice made is stated in the node's description.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "dino8/kernel/boolean.h"
#include "flow/FlowBlenderCommon.h"
#include "flow/FlowGraph.h"

namespace dino8::flow {

namespace {

PortDef In(std::string name, Kind k, Access acc = Access::Item, Value def = Value::Null(), bool optional = false) {
  PortDef p; p.name = name; p.nick = name; p.kind = k; p.access = acc; p.def = std::move(def); p.optional = optional; return p;
}
PortDef Out(std::string name, Kind k) { PortDef p; p.name = name; p.nick = name; p.kind = k; return p; }

bool FinitePt(const Point3d& p) { return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z); }

// ---- Sphere 4Pt ----------------------------------------------------------------------------------------------------------------------
// The sphere through four points that are not in one plane. Taking A as origin with u = B - A, v = C - A, w = D - A, the centre x (from A)
// satisfies 2 u.x = |u|^2, 2 v.x = |v|^2, 2 w.x = |w|^2. The 3 x 3 system is solved by Gaussian elimination with partial pivoting, which keeps its
// accuracy for long thin tetrahedra where Cramer's rule loses every digit; the planarity test uses the signed volume u.(v x w).
bool Circumsphere(const Point3d& a, const Point3d& b, const Point3d& c, const Point3d& d, Point3d& centre, double& radius) {
  const Vector3d u = b - a, v = c - a, w = d - a;
  const double det = u * ON_CrossProduct(v, w);  // six times the signed volume of the tetrahedron
  const double scale = std::max(u.Length(), std::max(v.Length(), w.Length()));
  if (!(std::fabs(det) > 1e-6 * scale * scale * scale)) return false;
  double m[3][4] = {{u.x, u.y, u.z, 0.5 * u.LengthSquared()}, {v.x, v.y, v.z, 0.5 * v.LengthSquared()}, {w.x, w.y, w.z, 0.5 * w.LengthSquared()}};
  for (int col = 0; col < 3; ++col) {
    int piv = col;
    for (int r = col + 1; r < 3; ++r) if (std::fabs(m[r][col]) > std::fabs(m[piv][col])) piv = r;
    if (!(std::fabs(m[piv][col]) > 0.0)) return false;
    for (int k = 0; k < 4; ++k) std::swap(m[col][k], m[piv][k]);
    for (int r = col + 1; r < 3; ++r) {
      const double f = m[r][col] / m[col][col];
      for (int k = col; k < 4; ++k) m[r][k] -= f * m[col][k];
    }
  }
  double x[3];
  for (int r = 2; r >= 0; --r) {
    double acc = m[r][3];
    for (int k = r + 1; k < 3; ++k) acc -= m[r][k] * x[k];
    x[r] = acc / m[r][r];
  }
  const Vector3d off(x[0], x[1], x[2]);
  centre = a + off;
  radius = off.Length();
  return true;
}

// ---- Rotate 3D -----------------------------------------------------------------------------------------------------------------------
// Rodrigues' rotation formula: for a unit axis k and angle t, R = c I + s [k]x + (1 - c) k k^T with c = cos t, s = sin t.
ON_Xform RotationAbout(double angle, Vector3d k, const Point3d& centre) {
  k.Unitize();
  const double c = std::cos(angle), s = std::sin(angle), t = 1.0 - c;
  const double m[3][3] = {{t * k.x * k.x + c, t * k.x * k.y - s * k.z, t * k.x * k.z + s * k.y},
                          {t * k.x * k.y + s * k.z, t * k.y * k.y + c, t * k.y * k.z - s * k.x},
                          {t * k.x * k.z - s * k.y, t * k.y * k.z + s * k.x, t * k.z * k.z + c}};
  ON_Xform x = ON_Xform::IdentityTransformation;
  const double o[3] = {centre.x, centre.y, centre.z};
  for (int i = 0; i < 3; ++i) {
    for (int j = 0; j < 3; ++j) x[i][j] = m[i][j];
    x[i][3] = o[i] - (m[i][0] * o[0] + m[i][1] * o[1] + m[i][2] * o[2]);  // the centre stays where it is
  }
  return x;
}

// ---- colours -------------------------------------------------------------------------------------------------------------------------
void HsvToRgb(double hue, double sat, double val, double& r, double& g, double& b) {
  const double h = (hue - std::floor(hue)) * 6.0;  // hue is a fraction of the turn and wraps
  const int sector = static_cast<int>(h);
  const double f = h - sector;
  const double p = val * (1.0 - sat), q = val * (1.0 - sat * f), t = val * (1.0 - sat * (1.0 - f));
  switch (sector % 6) {
    case 0: r = val; g = t; b = p; break;
    case 1: r = q; g = val; b = p; break;
    case 2: r = p; g = val; b = t; break;
    case 3: r = p; g = q; b = val; break;
    case 4: r = t; g = p; b = val; break;
    default: r = val; g = p; b = q; break;
  }
}

// sRGB (IEC 61966-2-1, D65): CIE XYZ to linear RGB, then the transfer curve.
double EncodeSrgb(double lin) { return lin <= 0.0031308 ? 12.92 * lin : 1.055 * std::pow(lin, 1.0 / 2.4) - 0.055; }

double LabInverse(double t) {
  const double eps = 216.0 / 24389.0, kappa = 24389.0 / 27.0;
  return t * t * t > eps ? t * t * t : (116.0 * t - 16.0) / kappa;
}

// The linear-sRGB matrix for CIE XYZ, built from the sRGB primaries (x, y) = (0.64, 0.33), (0.30, 0.60), (0.15, 0.06) and the D65 white (0.3127, 0.3290):
// with P the matrix of the primaries' XYZ at Y = 1 and w the white's XYZ at Y = 1, the primaries are scaled by s = P^-1 w and the matrix is (P diag(s))^-1.
// Built from the chromaticities (not from the rounded published matrix), so that white maps to exactly (1, 1, 1).
struct Mat3d { double m[3][3]; };
Mat3d Invert3(const Mat3d& a) {
  const double (*m)[3] = a.m;
  const double det = m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
  Mat3d r;
  r.m[0][0] = (m[1][1] * m[2][2] - m[1][2] * m[2][1]) / det; r.m[0][1] = (m[0][2] * m[2][1] - m[0][1] * m[2][2]) / det; r.m[0][2] = (m[0][1] * m[1][2] - m[0][2] * m[1][1]) / det;
  r.m[1][0] = (m[1][2] * m[2][0] - m[1][0] * m[2][2]) / det; r.m[1][1] = (m[0][0] * m[2][2] - m[0][2] * m[2][0]) / det; r.m[1][2] = (m[0][2] * m[1][0] - m[0][0] * m[1][2]) / det;
  r.m[2][0] = (m[1][0] * m[2][1] - m[1][1] * m[2][0]) / det; r.m[2][1] = (m[0][1] * m[2][0] - m[0][0] * m[2][1]) / det; r.m[2][2] = (m[0][0] * m[1][1] - m[0][1] * m[1][0]) / det;
  return r;
}
const Mat3d& XyzToLinearSrgb() {
  static const Mat3d mat = [] {
    const double xy[3][2] = {{0.64, 0.33}, {0.30, 0.60}, {0.15, 0.06}};
    Mat3d p;
    for (int i = 0; i < 3; ++i) { p.m[0][i] = xy[i][0] / xy[i][1]; p.m[1][i] = 1.0; p.m[2][i] = (1.0 - xy[i][0] - xy[i][1]) / xy[i][1]; }
    const double w[3] = {0.3127 / 0.3290, 1.0, (1.0 - 0.3127 - 0.3290) / 0.3290};
    const Mat3d pi = Invert3(p);
    double sc[3];
    for (int i = 0; i < 3; ++i) sc[i] = pi.m[i][0] * w[0] + pi.m[i][1] * w[1] + pi.m[i][2] * w[2];
    Mat3d q;
    for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) q.m[i][j] = p.m[i][j] * sc[j];
    return Invert3(q);
  }();
  return mat;
}

// Lightness, chroma and hue angle (degrees) to sRGB channels in 0..1; `excess` is how far any linear channel left 0..1.
void LchToSrgb(double l, double chroma, double hue_deg, double& r, double& g, double& b, double& excess) {
  const double h = hue_deg * 3.14159265358979323846 / 180.0;
  const double a = chroma * std::cos(h), bb = chroma * std::sin(h);
  const double fy = (l + 16.0) / 116.0, fx = fy + a / 500.0, fz = fy - bb / 200.0;
  const double eps = 216.0 / 24389.0, kappa = 24389.0 / 27.0;
  const double yr = l > kappa * eps ? fy * fy * fy : l / kappa;
  const double x = 0.3127 / 0.3290 * LabInverse(fx), y = yr, z = (1.0 - 0.3127 - 0.3290) / 0.3290 * LabInverse(fz);
  const Mat3d& mat = XyzToLinearSrgb();
  double lin[3];
  for (int i = 0; i < 3; ++i) lin[i] = mat.m[i][0] * x + mat.m[i][1] * y + mat.m[i][2] * z;
  excess = 0;
  double out[3];
  for (int i = 0; i < 3; ++i) {
    excess = std::max(excess, std::max(-lin[i], lin[i] - 1.0));
    out[i] = EncodeSrgb(std::clamp(lin[i], 0.0, 1.0));
  }
  r = out[0]; g = out[1]; b = out[2];
}

// ---- Convert Units -------------------------------------------------------------------------------------------------------------------
struct UnitRow { const char* name; double metres; };
// Every factor is the exact legal definition in metres: the international inch is 0.0254 m (1959 agreement), the foot is 12 inches, the yard 3 feet,
// the mile 5280 feet, the mil one thousandth of an inch, the nautical mile 1852 m (1929 conference), the micron 1e-6 m.
const UnitRow kUnits[] = {{"millimetre", 0.001}, {"millimeter", 0.001}, {"mm", 0.001}, {"centimetre", 0.01}, {"centimeter", 0.01}, {"cm", 0.01},
                          {"metre", 1.0}, {"meter", 1.0}, {"m", 1.0}, {"kilometre", 1000.0}, {"kilometer", 1000.0}, {"km", 1000.0},
                          {"micron", 1e-6}, {"mil", 0.0000254}, {"inch", 0.0254}, {"in", 0.0254}, {"foot", 0.3048}, {"feet", 0.3048}, {"ft", 0.3048},
                          {"yard", 0.9144}, {"yd", 0.9144}, {"mile", 1609.344}, {"mi", 1609.344}, {"nautical mile", 1852.0}, {"nmi", 1852.0}};

std::string LowerTrim(const std::string& s) {
  size_t a = 0, b = s.size();
  while (a < b && s[a] == ' ') ++a;
  while (b > a && s[b - 1] == ' ') --b;
  std::string r;
  for (size_t i = a; i < b; ++i) r += static_cast<char>(std::tolower(static_cast<unsigned char>(s[i])));
  return r;
}

bool UnitFactor(const std::string& raw, double& metres) {
  const std::string name = LowerTrim(raw);
  auto find = [&](const std::string& n) {
    for (const UnitRow& u : kUnits) if (n == u.name) { metres = u.metres; return true; }
    return false;
  };
  if (find(name)) return true;
  if (name.size() >= 4 && name.back() == 's' && find(name.substr(0, name.size() - 1))) return true;  // metres, miles, yards
  if (name.size() >= 5 && name.compare(name.size() - 2, 2, "es") == 0 && find(name.substr(0, name.size() - 2))) return true;  // inches
  return false;
}

// ---- Proximity -----------------------------------------------------------------------------------------------------------------------
// Joins every point to its `count` nearest other points. Distances are measured between the coordinate rows given (x, y, z; z = 0 for a plane
// projection); on equal distances the lower index comes first. A pair found from both ends is listed once, as (lower index, higher index), in ascending order.
std::vector<std::pair<int, int>> NearestPairs(const std::vector<Point3d>& m, int count) {
  const int n = static_cast<int>(m.size());
  std::vector<std::pair<int, int>> pairs;
  for (int i = 0; i < n; ++i) {
    std::vector<std::pair<double, int>> order;
    for (int j = 0; j < n; ++j) if (j != i) order.push_back({m[static_cast<size_t>(i)].DistanceTo(m[static_cast<size_t>(j)]), j});
    std::stable_sort(order.begin(), order.end(), [](const std::pair<double, int>& p, const std::pair<double, int>& q) { return p.first < q.first; });
    for (int k = 0; k < count && k < static_cast<int>(order.size()); ++k) pairs.push_back({std::min(i, order[static_cast<size_t>(k)].second), std::max(i, order[static_cast<size_t>(k)].second)});
  }
  std::sort(pairs.begin(), pairs.end());
  pairs.erase(std::unique(pairs.begin(), pairs.end()), pairs.end());
  return pairs;
}

void ProximityEval(EvalContext& c, bool planar) {
  const std::vector<Value>& in = c.List(0);
  std::vector<Point3d> pts, flat;
  const Plane pl = planar ? c.PlaneIn(2) : Plane{};
  for (const Value& v : in) {
    Point3d p;
    if (!v.AsPoint(p) || !FinitePt(p)) { c.Fail("Every item must be a finite point"); return; }
    pts.push_back(p);
    flat.push_back(planar ? Point3d((p - pl.origin) * pl.x, (p - pl.origin) * pl.y, 0.0) : p);
  }
  if (pts.size() < 2) { c.Fail("At least two points are needed"); return; }
  const double cnt = c.Num(1, 1);
  if (!(cnt >= 1 && cnt <= 1000) || cnt != std::floor(cnt)) { c.Fail("Count must be a whole number from 1 to 1000"); return; }
  const std::vector<std::pair<int, int>> pairs = NearestPairs(flat, static_cast<int>(cnt));
  std::vector<Value> lines, ia, ib;
  for (const auto& pr : pairs) {
    lines.push_back(Value::Curve(bl::PolyCurve({pts[static_cast<size_t>(pr.first)], pts[static_cast<size_t>(pr.second)]}, false)));
    ia.push_back(Value::Integer(pr.first));
    ib.push_back(Value::Integer(pr.second));
  }
  c.OutList(0, lines);
  c.OutList(1, ia);
  c.OutList(2, ib);
}

// ---- Plane.ByOriginNormal ------------------------------------------------------------------------------------------------------------
// The plane through `origin` whose normal is the unit of `normal`. The X axis is the unit of (world Z) x normal, which runs horizontally for any tilted plane
// (for a normal along world Z, up or down, it is world X), and the Y axis is normal x X, so X x Y = normal.
bool PlaneFromOriginNormal(const Point3d& origin, Vector3d normal, Plane& out) {
  if (!FinitePt(origin) || !std::isfinite(normal.x) || !std::isfinite(normal.y) || !std::isfinite(normal.z) || !normal.Unitize()) return false;
  Vector3d x = ON_CrossProduct(Vector3d(0, 0, 1), normal);
  if (!(x.Length() > 1e-9) || !x.Unitize()) x = Vector3d(1, 0, 0);
  out.origin = origin;
  out.x = x;
  out.y = ON_CrossProduct(normal, x);
  return true;
}

// ---- Curve.PointAtChordLength --------------------------------------------------------------------------------------------------------
// Walks the curve from parameter t0 in 4096 equal parameter steps and finds the first step across which the straight-line distance from the point at t0
// reaches `chord`, then bisects that step to 60 halvings. Returns false when the distance never reaches `chord`.
bool FirstChordCrossing(const ON_NurbsCurve& nc, double t0, double chord, double& t_out) {
  const ON_Interval dom = nc.Domain();
  const Point3d p0 = nc.PointAt(t0);
  if (chord == 0.0) { t_out = t0; return true; }
  const int steps = 4096;
  double prev = t0;
  for (int i = 1; i <= steps; ++i) {
    const double t = t0 + (dom.Max() - t0) * static_cast<double>(i) / steps;
    if (nc.PointAt(t).DistanceTo(p0) >= chord) {
      double lo = prev, hi = t;
      for (int k = 0; k < 60; ++k) {
        const double mid = 0.5 * (lo + hi);
        if (nc.PointAt(mid).DistanceTo(p0) >= chord) hi = mid; else lo = mid;
      }
      t_out = 0.5 * (lo + hi);
      return true;
    }
    prev = t;
  }
  return false;
}

}  // namespace

void RegisterSq24FlowNodes() {
  Registry& r = Registry::Get();
  {
    NodeDef d; d.name = "Sphere 4Pt"; d.nick = "Sph4"; d.category = "Surface"; d.subcategory = "Primitive";
    d.description = "The one sphere that passes through four points (the circumsphere of the tetrahedron they span). Outputs the sphere as a solid, its Centre and its Radius; "
                    "all four points lie on it. Four points in one plane (six times the volume of their tetrahedron below 1e-6 of the cube of its longest edge from A), "
                    "a point that is not a finite point, and points on a single line are flagged and give no sphere.";
    d.inputs = {In("A", Kind::Point), In("B", Kind::Point), In("C", Kind::Point), In("D", Kind::Point)};
    d.outputs = {Out("Sphere", Kind::Brep), Out("Centre", Kind::Point), Out("Radius", Kind::Number)};
    d.eval = [](EvalContext& c) {
      Point3d p[4];
      for (int i = 0; i < 4; ++i) if (!c.In(i).AsPoint(p[i]) || !FinitePt(p[i])) { c.Fail("All four inputs must be finite points"); return; }
      Point3d centre;
      double radius = 0;
      if (!Circumsphere(p[0], p[1], p[2], p[3], centre, radius)) { c.Fail("The four points lie in one plane, so no sphere passes through them"); return; }
      c.Out(0, Value::BrepV(kernel::Brep::Sphere(centre, radius)));
      c.Out(1, Value::Point(centre));
      c.Out(2, Value::Number(radius));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Convex Hull 3D"; d.nick = "Hull3D"; d.category = "Mesh"; d.subcategory = "Triangulation";
    d.description = "The smallest convex solid containing a list of points, as a closed triangle mesh whose faces point outwards. Points inside the hull or on its faces do not become corners. "
                    "Vertices lists the corners of the hull. Fewer than four points, a point that is not finite, or points that all lie in one plane (every point within 1e-9 of the largest extent from the plane "
                    "through the first three non-collinear points) are flagged and give no mesh.";
    d.inputs = {In("Points", Kind::Point, Access::List)};
    d.outputs = {Out("Hull", Kind::Mesh), Out("Vertices", Kind::Point)};
    d.eval = [](EvalContext& c) {
      std::vector<Point3d> pts;
      for (const Value& v : c.List(0)) {
        Point3d p;
        if (!v.AsPoint(p) || !FinitePt(p)) { c.Fail("Every item must be a finite point"); return; }
        pts.push_back(p);
      }
      if (pts.size() < 4) { c.Fail("A hull needs at least four points"); return; }
      // flatness test: the farthest point from the first, then the one farthest from that line, then the largest distance from their plane
      size_t i1 = 0, i2 = 0;
      for (size_t i = 1; i < pts.size(); ++i) if (pts[0].DistanceTo(pts[i]) > pts[0].DistanceTo(pts[i1])) i1 = i;
      const Vector3d e1 = pts[i1] - pts[0];
      double best = -1;
      for (size_t i = 0; i < pts.size(); ++i) {
        const double area = ON_CrossProduct(e1, pts[i] - pts[0]).Length();
        if (area > best) { best = area; i2 = i; }
      }
      Vector3d nrm = ON_CrossProduct(e1, pts[i2] - pts[0]);
      const double extent = e1.Length();
      if (!(extent > 0) || !(nrm.Unitize())) { c.Fail("The points lie on a line, so no hull exists"); return; }
      double off = 0;
      for (const Point3d& p : pts) off = std::max(off, std::fabs((p - pts[0]) * nrm));
      if (!(off > 1e-9 * extent)) { c.Fail("The points all lie in one plane, so no solid hull exists"); return; }
      try {
        const kernel::Mesh hull = kernel::ConvexHull(pts);
        std::vector<Value> verts;
        const ON_Mesh& om = hull.raw();
        for (int i = 0; i < om.VertexCount(); ++i) verts.push_back(Value::Point(Point3d(om.m_V[i].x, om.m_V[i].y, om.m_V[i].z)));
        c.Out(0, Value::MeshV(hull));
        c.OutList(1, verts);
      } catch (const std::exception& e) {
        c.Fail(std::string("Convex Hull 3D could not build the hull: ") + e.what());
      }
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Length Parameter"; d.nick = "LenParam"; d.category = "Curve"; d.subcategory = "Analysis";
    d.description = "The curve parameter at a given distance measured along the curve from its start. With Normalised on, Length is a fraction of the whole curve (0 is the start, 1 the end); "
                    "otherwise it is a length in model units. Point is the curve point at that parameter. A length below 0 or above the curve length (beyond 1e-9 of it), a fraction outside 0..1, "
                    "a value that is not finite, and a curve of no length are flagged and give no output. A closed curve is measured from its start only.";
    d.inputs = {In("Curve", Kind::Curve), In("Length", Kind::Number, Access::Item, Value::Number(0)), In("Normalised", Kind::Boolean, Access::Item, Value::Boolean(false))};
    d.outputs = {Out("Parameter", Kind::Number), Out("Point", Kind::Point)};
    d.eval = [](EvalContext& c) {
      if (!c.In(0).curve) { c.Fail("Length Parameter needs a curve"); return; }
      const kernel::NurbsCurve& kc = *c.In(0).curve;
      const ON_NurbsCurve& nc = kc.raw();
      double total = 0;
      try { total = kc.LengthToTolerance(1e-10); } catch (const std::exception&) { total = 0; }
      if (!(total > 0) || !std::isfinite(total)) { c.Fail("The curve has no length"); return; }
      const double s = c.Num(1, 0);
      if (!std::isfinite(s)) { c.Fail("Length must be a finite number"); return; }
      const double len = c.Bool(2, false) ? s * total : s;
      if (len < -1e-9 * total || len > total * (1.0 + 1e-9)) { c.Fail("The length lies outside the curve"); return; }
      double t = nc.Domain().Min();
      try { t = kc.ParameterAtArcLength(std::clamp(len, 0.0, total), 1e-10); } catch (const std::exception&) { c.Fail("The parameter could not be found"); return; }
      c.Out(0, Value::Number(t));
      c.Out(1, Value::Point(nc.PointAt(t)));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Rotate 3D"; d.nick = "Rot3D"; d.category = "Transform"; d.subcategory = "Euclidean";
    d.description = "Rotates geometry by Angle (radians, counter-clockwise looking against the axis direction: the right-hand rule) about the line through Center along Axis. Points on that line stay where they are, "
                    "every distance and angle is kept, and a vector is turned but not moved. The axis need not be a unit vector. A zero axis, or an angle or centre that is not finite, is flagged and gives no output.";
    d.inputs = {In("Geometry", Kind::Any), In("Angle", Kind::Number, Access::Item, Value::Number(ON_PI / 4)),
                In("Center", Kind::Point, Access::Item, Value::Point(Point3d(0, 0, 0))), In("Axis", Kind::Vector, Access::Item, Value::Vector(Vector3d(0, 0, 1)))};
    d.outputs = {Out("Geometry", Kind::Any)};
    d.eval = [](EvalContext& c) {
      const double angle = c.Num(1, ON_PI / 4);
      const Point3d centre = c.Pt(2);
      const Vector3d axis = c.Vec(3);
      if (!std::isfinite(angle) || !FinitePt(centre)) { c.Fail("Angle and Center must be finite"); return; }
      if (!std::isfinite(axis.x) || !std::isfinite(axis.y) || !std::isfinite(axis.z) || !(axis.Length() > 0)) { c.Fail("Axis must be a non-zero finite vector"); return; }
      c.Out(0, c.In(0).Transformed(RotationAbout(angle, axis, centre)));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Colour HSV"; d.nick = "HSV"; d.category = "Display"; d.subcategory = "Colour";
    d.description = "A colour from hue, saturation and value, each from 0 to 1. Hue is a fraction of the turn and wraps (0 and 1 are red, 1/6 yellow, 1/3 green, 1/2 cyan, 2/3 blue, 5/6 magenta); "
                    "saturation and value are clamped to 0..1; the largest colour channel equals the value and the smallest equals value x (1 - saturation). Alpha is the opacity, clamped to 0..1, default 1. "
                    "A channel that is not a finite number is flagged and gives no colour.";
    d.inputs = {In("Hue", Kind::Number, Access::Item, Value::Number(0)), In("Saturation", Kind::Number, Access::Item, Value::Number(1)),
                In("Value", Kind::Number, Access::Item, Value::Number(1)), In("Alpha", Kind::Number, Access::Item, Value::Number(1))};
    d.outputs = {Out("Colour", Kind::Colour)};
    d.eval = [](EvalContext& c) {
      const double h = c.Num(0, 0), s = c.Num(1, 1), v = c.Num(2, 1), a = c.Num(3, 1);
      if (!std::isfinite(h) || !std::isfinite(s) || !std::isfinite(v) || !std::isfinite(a)) { c.Fail("Hue, saturation, value and alpha must be finite numbers"); return; }
      double rr, gg, bb;
      HsvToRgb(h, std::clamp(s, 0.0, 1.0), std::clamp(v, 0.0, 1.0), rr, gg, bb);
      c.Out(0, Value::ColourV(Colour{static_cast<float>(rr), static_cast<float>(gg), static_cast<float>(bb), static_cast<float>(std::clamp(a, 0.0, 1.0))}));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Colour LCH"; d.nick = "LCH"; d.category = "Display"; d.subcategory = "Colour";
    d.description = "A colour from CIE lightness L (0 to 100, clamped), chroma C (0 or more) and hue angle H in degrees (any angle; 360 is a full turn), taken as CIE 1976 L*a*b* with a = C cos H and b = C sin H "
                    "against the D65 white of sRGB (x 0.3127, y 0.3290). The channels follow the sRGB standard (IEC 61966-2-1): XYZ to linear RGB, clamped to 0..1, then the sRGB curve. "
                    "A colour whose linear channels leave 0..1 by more than 0.001 is clamped and the node carries a warning. Alpha is the opacity from 0 to 1, default 1. "
                    "A negative chroma, or a value that is not a finite number, is flagged and gives no colour.";
    d.inputs = {In("L", Kind::Number, Access::Item, Value::Number(0)), In("C", Kind::Number, Access::Item, Value::Number(0)),
                In("H", Kind::Number, Access::Item, Value::Number(0)), In("Alpha", Kind::Number, Access::Item, Value::Number(1))};
    d.outputs = {Out("Colour", Kind::Colour)};
    d.eval = [](EvalContext& c) {
      const double l = c.Num(0, 0), ch = c.Num(1, 0), h = c.Num(2, 0), a = c.Num(3, 1);
      if (!std::isfinite(l) || !std::isfinite(ch) || !std::isfinite(h) || !std::isfinite(a)) { c.Fail("L, C, H and alpha must be finite numbers"); return; }
      if (ch < 0) { c.Fail("Chroma cannot be negative"); return; }
      double rr, gg, bb, excess;
      LchToSrgb(std::clamp(l, 0.0, 100.0), ch, h, rr, gg, bb, excess);
      if (excess > 1e-3) c.Warn("The colour lies outside the sRGB gamut and was clamped");
      c.Out(0, Value::ColourV(Colour{static_cast<float>(rr), static_cast<float>(gg), static_cast<float>(bb), static_cast<float>(std::clamp(a, 0.0, 1.0))}));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Rectangular Grid"; d.nick = "RectGrid"; d.category = "Surface"; d.subcategory = "Grid";
    d.description = "A grid of points on a surface, at equal steps of the surface's two parameters, with the corners of the surface domain included. U Cells and V Cells give the number of cells in each direction "
                    "(whole numbers from 1 to 1000, default 4), unless U Size or V Size is given: the cell count of that direction is then the length of the surface's middle iso-curve in that direction divided by the size, rounded up "
                    "(so the cells are never larger than the size). Points lists (U Cells + 1) x (V Cells + 1) points with V running fastest; U Count and V Count give the cells used. "
                    "A size of 0 or less, a count outside 1..1000 and a cell count above 1000 are flagged.";
    d.inputs = {In("Surface", Kind::Surface), In("U Cells", Kind::Integer, Access::Item, Value::Integer(4)), In("V Cells", Kind::Integer, Access::Item, Value::Integer(4)),
                In("U Size", Kind::Number, Access::Item, Value::Null(), true), In("V Size", Kind::Number, Access::Item, Value::Null(), true)};
    d.outputs = {Out("Points", Kind::Point), Out("U Count", Kind::Integer), Out("V Count", Kind::Integer)};
    d.eval = [](EvalContext& c) {
      if (!c.In(0).surface) { c.Fail("Rectangular Grid needs a surface"); return; }
      const ON_NurbsSurface& ns = c.In(0).surface->raw();
      const ON_Interval du = ns.Domain(0), dv = ns.Domain(1);
      long long cells[2] = {0, 0};
      for (int dir = 0; dir < 2; ++dir) {
        if (c.Has(3 + dir)) {
          const double size = c.Num(3 + dir, 0);
          if (!(size > 0) || !std::isfinite(size)) { c.Fail("A cell size must be a positive number"); return; }
          // the iso-curve through the middle of the other parameter runs in direction `dir`
          const ON_Interval other = dir == 0 ? dv : du;
          std::unique_ptr<ON_Curve> iso(ns.IsoCurve(dir, other.ParameterAt(0.5)));
          kernel::NurbsCurve ik;
          if (!iso || !iso->GetNurbForm(ik.raw())) { c.Fail("The surface has no length in that direction"); return; }
          double len = 0;
          try { len = ik.LengthToTolerance(1e-10); } catch (const std::exception&) { len = 0; }
          if (!(len > 0) || !std::isfinite(len)) { c.Fail("The surface has no length in that direction"); return; }
          const double q = len / size;
          if (q > 1000.0 + 1e-9) { c.Fail("The grid would have more than 1000 cells in one direction"); return; }
          cells[dir] = static_cast<long long>(std::ceil(q - 1e-9));
        } else {
          const double n = c.Num(1 + dir, 4);
          if (!(n >= 1 && n <= 1000) || n != std::floor(n)) { c.Fail("A cell count must be a whole number from 1 to 1000"); return; }
          cells[dir] = static_cast<long long>(n);
        }
        if (cells[dir] < 1) cells[dir] = 1;
      }
      std::vector<Value> pts;
      for (long long i = 0; i <= cells[0]; ++i)
        for (long long j = 0; j <= cells[1]; ++j)
          pts.push_back(Value::Point(ns.PointAt(du.ParameterAt(static_cast<double>(i) / cells[0]), dv.ParameterAt(static_cast<double>(j) / cells[1]))));
      c.OutList(0, pts);
      c.Out(1, Value::Integer(cells[0]));
      c.Out(2, Value::Integer(cells[1]));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Proximity 2D"; d.nick = "Prox2D"; d.category = "Mesh"; d.subcategory = "Triangulation";
    d.description = "Joins every point to its Count nearest other points, measuring distance inside Plane (the points are projected onto the plane along its normal; height above it is ignored). "
                    "Count is a whole number from 1 to 1000 (default 1). A pair found from both ends is made once. Lines joins the original points; A and B list the input indices of the two ends of each line "
                    "(A below B), ordered by A then B. Equal distances are resolved in favour of the lower index. Fewer than two points, an item that is not a finite point, or a bad Count are flagged.";
    d.inputs = {In("Points", Kind::Point, Access::List), In("Count", Kind::Integer, Access::Item, Value::Integer(1)), In("Plane", Kind::Plane, Access::Item, Value::PlaneV(Plane{}))};
    d.outputs = {Out("Lines", Kind::Curve), Out("A", Kind::Integer), Out("B", Kind::Integer)};
    d.eval = [](EvalContext& c) { ProximityEval(c, true); };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Proximity 3D"; d.nick = "Prox3D"; d.category = "Mesh"; d.subcategory = "Triangulation";
    d.description = "Joins every point to its Count nearest other points in space (straight-line distance). Count is a whole number from 1 to 1000 (default 1). A pair found from both ends is made once. "
                    "Lines joins the points; A and B list the input indices of the two ends of each line (A below B), ordered by A then B. Equal distances are resolved in favour of the lower index. "
                    "Fewer than two points, an item that is not a finite point, or a bad Count are flagged.";
    d.inputs = {In("Points", Kind::Point, Access::List), In("Count", Kind::Integer, Access::Item, Value::Integer(1))};
    d.outputs = {Out("Lines", Kind::Curve), Out("A", Kind::Integer), Out("B", Kind::Integer)};
    d.eval = [](EvalContext& c) { ProximityEval(c, false); };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Convert Units"; d.nick = "Units"; d.category = "Rhino"; d.subcategory = "Content";
    d.description = "Converts a length from one unit to another. From and To name the units (any case, singular or plural): millimetre, centimetre, metre, kilometre, micron, mil (a thousandth of an inch), inch, foot (or feet), yard, mile "
                    "and nautical mile, or their short forms mm, cm, m, km, in, ft, yd, mi, nmi. Each unit is the exact legal length in metres (inch 0.0254, foot 12 inches, yard 3 feet, mile 5280 feet, nautical mile 1852, "
                    "micron 1e-6). Result is Value x Factor, where Factor is metres per From unit divided by metres per To unit. Defaults: Metres to Millimetres. A unit name that is not on the list, or a Value that is not a number, is flagged.";
    d.inputs = {In("Value", Kind::Number, Access::Item, Value::Number(1)), In("From", Kind::Text, Access::Item, Value::Text("metre")), In("To", Kind::Text, Access::Item, Value::Text("millimetre"))};
    d.outputs = {Out("Result", Kind::Number), Out("Factor", Kind::Number)};
    d.eval = [](EvalContext& c) {
      double v = 0;
      if (!c.In(0).AsNumber(v)) { c.Fail("Value must be a number"); return; }
      double from = 0, to = 0;
      if (!UnitFactor(c.Text(1), from)) { c.Fail("Unknown unit: " + c.Text(1)); return; }
      if (!UnitFactor(c.Text(2), to)) { c.Fail("Unknown unit: " + c.Text(2)); return; }
      c.Out(0, Value::Number(v * (from / to)));
      c.Out(1, Value::Number(from / to));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Power of E"; d.nick = "e^x"; d.category = "Maths"; d.subcategory = "Polynomials";
    d.description = "e raised to the power Exponent (e^x, Euler's number 2.718281828...). Results below the smallest positive number are 0. An exponent above 709.782712893384 (the result would overflow a double), "
                    "or one that is not a finite number, is flagged and gives no output.";
    d.inputs = {In("Exponent", Kind::Number, Access::Item, Value::Number(1))};
    d.outputs = {Out("Result", Kind::Number)};
    d.eval = [](EvalContext& c) {
      const double x = c.Num(0, 1);
      if (!std::isfinite(x)) { c.Fail("The exponent must be a finite number"); return; }
      if (x > 709.782712893384) { c.Fail("e to that power is too large for a number"); return; }
      c.Out(0, Value::Number(std::exp(x)));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Plane.ByOriginNormal"; d.nick = "PlON"; d.category = "Vector"; d.subcategory = "Plane";
    d.description = "The plane through Origin whose normal is the direction of Normal (any length). The plane's X axis is the unit vector along (world Z) x Normal, which is horizontal for a tilted plane; "
                    "for a normal pointing straight up or down (along world Z) it is world X. The Y axis is Normal x X, so X, Y and the normal form a right-handed frame. "
                    "A Normal of zero length, or an origin or normal that is not finite, is flagged and gives no plane.";
    d.inputs = {In("Origin", Kind::Point, Access::Item, Value::Point(Point3d(0, 0, 0))), In("Normal", Kind::Vector, Access::Item, Value::Vector(Vector3d(0, 0, 1)))};
    d.outputs = {Out("Plane", Kind::Plane)};
    d.eval = [](EvalContext& c) {
      Plane pl;
      if (!PlaneFromOriginNormal(c.Pt(0), c.Vec(1), pl)) { c.Fail("The origin must be a finite point and the normal a non-zero finite vector"); return; }
      c.Out(0, Value::PlaneV(pl));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Surface.NormalAtPoint"; d.nick = "SrfNrm"; d.category = "Surface"; d.subcategory = "Analysis";
    d.description = "The unit normal of a surface at the surface point nearest to Point, and that nearest point. The normal points to the side the surface faces (the cross product of its U and V directions). "
                    "A Point beyond the edge of the surface gives the normal at the nearest point of the edge. A surface that is missing, a Point that is not finite, or a place where the surface has no normal (a degenerate pole) is flagged.";
    d.inputs = {In("Surface", Kind::Surface), In("Point", Kind::Point, Access::Item, Value::Point(Point3d(0, 0, 0)))};
    d.outputs = {Out("Normal", Kind::Vector), Out("Closest", Kind::Point)};
    d.eval = [](EvalContext& c) {
      if (!c.In(0).surface) { c.Fail("Surface.NormalAtPoint needs a surface"); return; }
      const Point3d q = c.Pt(1);
      if (!FinitePt(q)) { c.Fail("The point must be finite"); return; }
      const ON_NurbsSurface& ns = c.In(0).surface->raw();
      const kernel::Point2d uv = c.In(0).surface->ClosestPointParameter(q, 40, 40);
      Vector3d n = ns.NormalAt(uv.x, uv.y);
      if (!n.Unitize()) { c.Fail("The surface has no normal at its nearest point"); return; }
      c.Out(0, Value::Vector(n));
      c.Out(1, Value::Point(ns.PointAt(uv.x, uv.y)));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Curve.PointAtChordLength"; d.nick = "PtChord"; d.category = "Curve"; d.subcategory = "Analysis";
    d.description = "The point on a curve whose straight-line distance from the curve point at Start equals Chord, found by walking forward from Start (towards the end of the curve) and taking the first place where that distance "
                    "reaches Chord (the curve is checked at 4096 equal parameter steps, and the step where the distance is first reached is refined by bisection to well below 1e-9 of the curve's parameter span). "
                    "Start is a parameter on the curve (default: the start of the curve's domain). Chord 0 gives the start point itself. Outputs Point and Parameter. A Chord below 0, a Start outside the curve's domain, "
                    "a value that is not finite, a curve that never gets Chord away from the start point are flagged and give no output.";
    d.inputs = {In("Curve", Kind::Curve), In("Chord", Kind::Number, Access::Item, Value::Number(1)), In("Start", Kind::Number, Access::Item, Value::Null(), true)};
    d.outputs = {Out("Point", Kind::Point), Out("Parameter", Kind::Number)};
    d.eval = [](EvalContext& c) {
      if (!c.In(0).curve) { c.Fail("Curve.PointAtChordLength needs a curve"); return; }
      const ON_NurbsCurve& nc = c.In(0).curve->raw();
      const ON_Interval dom = nc.Domain();
      const double chord = c.Num(1, 1);
      const double t0 = c.Has(2) ? c.Num(2, dom.Min()) : dom.Min();
      if (!std::isfinite(chord) || !std::isfinite(t0)) { c.Fail("Chord and Start must be finite numbers"); return; }
      if (chord < 0) { c.Fail("Chord cannot be negative"); return; }
      if (t0 < dom.Min() || t0 > dom.Max()) { c.Fail("Start lies outside the curve's domain"); return; }
      double t = t0;
      if (!FirstChordCrossing(nc, t0, chord, t)) { c.Fail("The curve never gets that far from the start point"); return; }
      c.Out(0, Value::Point(nc.PointAt(t)));
      c.Out(1, Value::Number(t));
    };
    r.Add(d);
  }
}

}  // namespace dino8::flow
