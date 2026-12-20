// SQ9 ux squad: object snaps as queries (ux_snap.h): point, vertex, end, knot, nearest, centre and between.
//
// Oracles: every expected snap point and distance is worked out from a literal construction in the comments (3-4-5 triangles, circles with a
// known centre, radius and x axis, a quadratic B-spline evaluated by a separate Cox-de Boor routine in this file, orthogonal projection onto a
// segment).  Nothing is computed with the functions under test.
#include <cmath>
#include <optional>
#include <vector>

#include "opennurbs.h"
#include "dino8/kernel/curve.h"
#include "dino8/kernel/mesh.h"
#include "dino8/kernel/ux_snap.h"
#include "test_registry.h"

namespace {

using dino8::kernel::Mesh;
using dino8::kernel::NurbsCurve;
using dino8::kernel::Point3d;
using namespace dino8::kernel::ux;

bool Near(double a, double b, double tol = 1e-9) { return std::fabs(a - b) <= tol; }
bool NearP(Point3d p, double x, double y, double z, double tol = 1e-9) { return Near(p.x, x, tol) && Near(p.y, y, tol) && Near(p.z, z, tol); }

NurbsCurve Line(Point3d a, Point3d b) { return NurbsCurve::FromControlPoints({a, b}, 1); }

// A circle or arc as an exact rational NURBS: centre c, x axis x, y axis y, radius r, sweep `angle` (2 pi for the full circle).
NurbsCurve Arc(Point3d c, ON_3dVector x, ON_3dVector y, double r, double angle) {
  NurbsCurve out;
  const ON_Arc arc(ON_Plane(c, x, y), r, angle);
  arc.GetNurbForm(out.raw());
  return out;
}

const double kPi = std::acos(-1.0);

// D8-RHINO-CENSUS-0389: snap to point objects.
D8_EXTRA_TEST(Sq9UxSnapPoint) {
  const std::vector<Point3d> pts = {Point3d(0, 0, 0), Point3d(10, 0, 0), Point3d(10, 10, 5), Point3d(3, 4, 0)};
  auto h = SnapToPoints(pts, Point3d(0.1, 0.1, 0.0), 1.0);
  d8test::Check(h && h->kind == SnapKind::Point && h->source == 0 && h->detail == -1 && NearP(h->point, 0, 0, 0) && Near(h->distance, std::sqrt(0.02)), "cursor (0.1, 0.1, 0) with radius 1 snaps to point 0 at distance sqrt(0.02)");
  // Cursor (6, 8, 0): point 3 at (3, 4, 0) is 5 away (3-4-5); point 0 is 10 away.
  h = SnapToPoints(pts, Point3d(6, 8, 0), 5.0);
  d8test::Check(h && h->source == 3 && Near(h->distance, 5.0), "a point exactly at the radius (5) is hit: the edge is included");
  d8test::Check(!SnapToPoints(pts, Point3d(6, 8, 0), 4.999), "radius 4.999 hits nothing");
  // Nearest wins, not the first: cursor (6, 0, 0): point 0 at 6, point 1 at 4.
  h = SnapToPoints(pts, Point3d(6, 0, 0), 7.0);
  d8test::Check(h && h->source == 1 && Near(h->distance, 4.0), "of two points in range the nearer (4, point 1) wins over the first (6, point 0)");
  // Tie: two points (0, 0, 0) and (10, 0, 0) are both 5 from the cursor (5, 0, 0): the earlier point wins.
  h = SnapToPoints({Point3d(0, 0, 0), Point3d(10, 0, 0)}, Point3d(5, 0, 0), 5.0);
  d8test::Check(h && h->source == 0, "equal distances go to the earlier point");
  h = SnapToPoints({Point3d(10, 0, 0), Point3d(0, 0, 0)}, Point3d(5, 0, 0), 5.0);
  d8test::Check(h && h->source == 0 && NearP(h->point, 10, 0, 0), "the earlier point wins whichever it is");
  // z counts: cursor (10, 10, 0) is 5 below point 2.
  d8test::Check(!SnapToPoints(pts, Point3d(10, 10, 0), 4.9) && SnapToPoints(pts, Point3d(10, 10, 0), 5.0) && SnapToPoints(pts, Point3d(10, 10, 0), 5.0)->source == 2, "the height counts: 5 below point 2 is out at 4.9 and in at 5");
  d8test::Check(!SnapToPoints({}, Point3d(0, 0, 0), 100.0) && !SnapToPoints(pts, Point3d(0, 0, 0), -1.0), "no points, or a negative radius, hit nothing");
  h = SnapToPoints(pts, Point3d(10, 0, 0), 0.0);
  d8test::Check(h && h->source == 1 && h->distance == 0.0, "radius 0 hits a point the cursor is exactly on");
  d8test::Check(!SnapToPoints(pts, Point3d(50, 50, 50), 10.0), "a cursor far from every point hits nothing");
}

// A unit-spaced cube of side 2 as a mesh: vertices 0..7 are (0,0,0) (2,0,0) (2,2,0) (0,2,0) (0,0,2) (2,0,2) (2,2,2) (0,2,2); one quad face.
Mesh CubeCorners() {
  Mesh m;
  ON_Mesh& r = m.raw();
  const float v[8][3] = {{0, 0, 0}, {2, 0, 0}, {2, 2, 0}, {0, 2, 0}, {0, 0, 2}, {2, 0, 2}, {2, 2, 2}, {0, 2, 2}};
  for (const auto& p : v) r.m_V.Append(ON_3fPoint(p[0], p[1], p[2]));
  ON_MeshFace f;
  f.vi[0] = 0; f.vi[1] = 1; f.vi[2] = 2; f.vi[3] = 3;
  r.m_F.Append(f);
  return m;
}

// D8-RHINO-CENSUS-0397: snap to mesh vertices.
D8_EXTRA_TEST(Sq9UxSnapMeshVertex) {
  const Mesh m = CubeCorners();
  auto h = SnapToMeshVertices(m, Point3d(2.1, -0.1, 0.05), 0.5);
  d8test::Check(h && h->kind == SnapKind::Vertex && h->detail == 1 && h->source == 0 && NearP(h->point, 2, 0, 0, 1e-6) && Near(h->distance, 0.15, 1e-6), "cursor (2.1, -0.1, 0.05) snaps to vertex 1 at (2, 0, 0), 0.15 away");
  h = SnapToMeshVertices(m, Point3d(2.0, 2.0, 2.3), 0.5);
  d8test::Check(h && h->detail == 6 && NearP(h->point, 2, 2, 2, 1e-6) && Near(h->distance, 0.3, 1e-6), "above the corner (2, 2, 2) it snaps to vertex 6, 0.3 away");
  // The middle of an edge is 1 from both of its vertices: not a vertex snap with a smaller radius.
  d8test::Check(!SnapToMeshVertices(m, Point3d(1, 0, 0), 0.9) && !SnapToMeshVertices(m, Point3d(1, 1, 0), 1.2), "the middle of an edge (1 away) and the middle of the face (1.414 away) are not vertices");
  h = SnapToMeshVertices(m, Point3d(1, 0, 0), 1.0);
  d8test::Check(h && h->detail == 0 && Near(h->distance, 1.0, 1e-6), "at radius 1 the middle of the edge reaches vertices 0 and 1 (tie) and the lower index wins");
  d8test::Check(!SnapToMeshVertices(m, Point3d(0, 0, 0), -0.1) && !SnapToMeshVertices(Mesh(), Point3d(0, 0, 0), 5.0), "a negative radius or a mesh with no vertices hits nothing");
  h = SnapToMeshVertices(m, Point3d(0.5, 1.9, 1.9), 0.8);
  // vertex 7 (0,2,2): offset (0.5, -0.1, -0.1): 0.5196; vertex 3 (0,2,0): offset (0.5,-0.1,1.9): too far.
  d8test::Check(h && h->detail == 7 && Near(h->distance, std::sqrt(0.27), 1e-6), "(0.5, 1.9, 1.9) snaps to vertex 7 (0, 2, 2) at sqrt(0.27)");
}

// D8-RHINO-CENSUS-0387: snap to curve ends.
D8_EXTRA_TEST(Sq9UxSnapCurveEnd) {
  const NurbsCurve a = Line(Point3d(0, 0, 0), Point3d(10, 0, 0));
  const NurbsCurve circle = Arc(Point3d(0, 10, 0), ON_3dVector(1, 0, 0), ON_3dVector(0, 1, 0), 3.0, 2 * kPi);
  const NurbsCurve quarter = Arc(Point3d(20, 0, 0), ON_3dVector(1, 0, 0), ON_3dVector(0, 1, 0), 4.0, kPi / 2);   // ends (24, 0, 0) and (20, 4, 0)
  const std::vector<NurbsCurve> all = {a, circle, quarter};
  auto h = SnapToCurveEnds(all, Point3d(9.8, 0.1, 0), 0.5);
  d8test::Check(h && h->kind == SnapKind::End && h->source == 0 && h->detail == 1 && NearP(h->point, 10, 0, 0) && Near(h->distance, std::sqrt(0.05), 1e-9), "near (10, 0, 0) the line's end (detail 1) is hit");
  h = SnapToCurveEnds(all, Point3d(0.2, -0.1, 0), 0.5);
  d8test::Check(h && h->source == 0 && h->detail == 0 && NearP(h->point, 0, 0, 0), "near the origin the line's start (detail 0) is hit");
  // On the middle of the line the cursor is 5 from both ends: not an end snap below 5, a tie at 5 (start wins).
  d8test::Check(!SnapToCurveEnds(all, Point3d(5, 0, 0), 4.9), "on the line itself 5 from each end nothing is hit at radius 4.9: a point on the curve is not an end");
  h = SnapToCurveEnds(all, Point3d(5, 0, 0), 5.0);
  d8test::Check(h && h->source == 0 && h->detail == 0, "at radius 5 the tie between start and end goes to the start");
  // The circle (centre (0,10,0), radius 3, x axis along +x): one seam point (3, 10, 0), no second end.
  h = SnapToCurveEnds({circle}, Point3d(3.1, 10.1, 0), 0.5);
  d8test::Check(h && h->detail == 0 && NearP(h->point, 3, 10, 0, 1e-9), "a closed circle has its single end at the seam (3, 10, 0)");
  d8test::Check(!SnapToCurveEnds({circle}, Point3d(-3, 10, 0), 0.5) && !SnapToCurveEnds({circle}, Point3d(0, 13, 0), 0.5), "the opposite point (-3, 10, 0) and the top (0, 13, 0) of the circle are not ends");
  // The quarter arc: ends (24, 0, 0) and (20, 4, 0).
  h = SnapToCurveEnds({quarter}, Point3d(20.1, 4.1, 0), 0.5);
  d8test::Check(h && h->detail == 1 && NearP(h->point, 20, 4, 0, 1e-9), "the quarter arc's end (20, 4, 0) is hit");
  h = SnapToCurveEnds({quarter}, Point3d(24.1, -0.1, 0), 0.5);
  d8test::Check(h && h->detail == 0 && NearP(h->point, 24, 0, 0, 1e-9), "the quarter arc's start (24, 0, 0) is hit");
  d8test::Check(!SnapToCurveEnds({quarter}, Point3d(20 + 4 * std::sqrt(0.5), 4 * std::sqrt(0.5), 0), 0.5), "the middle of the arc, (22.83, 2.83, 0), is not an end");
  // Nearest across curves: cursor (11, 0.5, 0): end of the line (10, 0, 0) at 1.118; nothing else near.
  h = SnapToCurveEnds(all, Point3d(11, 0.5, 0), 2.0);
  d8test::Check(h && h->source == 0 && h->detail == 1 && Near(h->distance, std::sqrt(1.25), 1e-9), "the nearest end among several curves wins");
  h = SnapToCurveEnds(all, Point3d(10, 0, 0), 0.0);
  d8test::Check(h && h->distance == 0.0 && !SnapToCurveEnds(all, Point3d(10, 0, 0), -0.5) && !SnapToCurveEnds({}, Point3d(0, 0, 0), 9.0), "radius 0 on the end hits; a negative radius or no curves hit nothing");
}

// Cox - de Boor: the point of the B-spline with control points P, degree p and the knot vector U (n + p + 1 values) at t.
Point3d DeBoor(const std::vector<Point3d>& P, int p, const std::vector<double>& U, double t) {
  const int n = static_cast<int>(P.size());
  // The span index with U[k] <= t < U[k + 1]; at the end of the domain the last non-empty span.
  int k = p;
  for (int i = p; i < n; ++i) if (U[static_cast<size_t>(i)] <= t && t < U[static_cast<size_t>(i) + 1]) k = i;
  if (t >= U[static_cast<size_t>(n)]) k = n - 1;
  std::vector<Point3d> d(static_cast<size_t>(p) + 1);
  for (int j = 0; j <= p; ++j) d[static_cast<size_t>(j)] = P[static_cast<size_t>(j + k - p)];
  for (int r = 1; r <= p; ++r) {
    for (int j = p; j >= r; --j) {
      const double den = U[static_cast<size_t>(j + 1 + k - r)] - U[static_cast<size_t>(j + k - p)];
      const double a = den == 0.0 ? 0.0 : (t - U[static_cast<size_t>(j + k - p)]) / den;
      d[static_cast<size_t>(j)] = Point3d((1 - a) * d[static_cast<size_t>(j) - 1].x + a * d[static_cast<size_t>(j)].x, (1 - a) * d[static_cast<size_t>(j) - 1].y + a * d[static_cast<size_t>(j)].y,
                                          (1 - a) * d[static_cast<size_t>(j) - 1].z + a * d[static_cast<size_t>(j)].z);
    }
  }
  return d[static_cast<size_t>(p)];
}

// D8-RHINO-CENSUS-0396: snap to curve knots.
D8_EXTRA_TEST(Sq9UxSnapCurveKnot) {
  // A quadratic B-spline with 4 control points: the knot points are worked out below with Cox - de Boor on the curve's own knots.
  const std::vector<Point3d> cp = {Point3d(0, 0, 0), Point3d(2, 4, 0), Point3d(6, 4, 0), Point3d(8, 0, 0)};
  const NurbsCurve q = NurbsCurve::FromControlPoints(cp, 2);
  std::vector<double> u;
  u.push_back(q.KnotAt(0));
  for (int i = 0; i < q.KnotCount(); ++i) u.push_back(q.KnotAt(i));
  u.push_back(q.KnotAt(q.KnotCount() - 1));
  d8test::Check(u.size() == cp.size() + 3 && !q.IsRational(), "setup: the quadratic curve has 4 control points and a knot vector of 7 values once the two end repeats are added");
  std::vector<double> distinct;
  for (double t : u) if (t >= q.Domain().min && t <= q.Domain().max && (distinct.empty() || t != distinct.back())) distinct.push_back(t);
  d8test::Check(distinct.size() >= 3, "setup: at least the two ends and one interior knot value");
  bool all_hit = true;
  for (size_t i = 0; i < distinct.size(); ++i) {
    const Point3d ref = DeBoor(cp, 2, u, distinct[i]);
    const auto h = SnapToCurveKnots({q}, Point3d(ref.x + 0.02, ref.y - 0.01, ref.z), 0.1);
    all_hit = all_hit && h && h->kind == SnapKind::Knot && h->detail == static_cast<int>(i) && Near(h->point.x, ref.x, 1e-9) && Near(h->point.y, ref.y, 1e-9) && Near(h->point.z, ref.z, 1e-9);
  }
  d8test::Check(all_hit, "near the curve point at each distinct knot value (computed by Cox - de Boor) that knot is hit, with its index");
  // A control point off the curve, and a curve point between two knots (found with Cox - de Boor), are not knots.
  const Point3d between = DeBoor(cp, 2, u, 0.5 * (distinct[0] + distinct[1]));
  d8test::Check(!SnapToCurveKnots({q}, Point3d(2, 4, 0), 0.5) && !SnapToCurveKnots({q}, between, 0.1), "a control point off the curve and a curve point between two knots are not knots");
  // A degree 1 curve has its knots at its vertices.
  const NurbsCurve poly = NurbsCurve::FromControlPoints({Point3d(0, 0, 0), Point3d(4, 0, 0), Point3d(4, 3, 0), Point3d(8, 3, 0)}, 1);
  auto h = SnapToCurveKnots({poly}, Point3d(4.1, 2.9, 0), 0.5);
  d8test::Check(h && h->detail == 2 && NearP(h->point, 4, 3, 0, 1e-9) && Near(h->distance, std::sqrt(0.02), 1e-9), "the knot of a polyline at vertex 2 is hit");
  h = SnapToCurveKnots({poly}, Point3d(0.1, 0.1, 0), 0.5);
  d8test::Check(h && h->detail == 0 && NearP(h->point, 0, 0, 0, 1e-9), "the first knot is the start");
  d8test::Check(!SnapToCurveKnots({poly}, Point3d(2, 0, 0), 1.5) && !SnapToCurveKnots({poly}, Point3d(4, 1.5, 0), 1.4), "the middle of a segment is not a knot");
  h = SnapToCurveKnots({poly}, Point3d(4, 1.5, 0), 1.5);
  d8test::Check(h && h->detail == 1 && NearP(h->point, 4, 0, 0, 1e-9), "radius 1.5 from (4, 1.5, 0) reaches vertices 1 and 2 (tie, 1.5 each): the earlier one wins");
  d8test::Check(!SnapToCurveKnots({poly}, Point3d(0, 0, 0), -1.0) && !SnapToCurveKnots({}, Point3d(0, 0, 0), 5.0), "a negative radius or no curves hit nothing");
  // An unclamped uniform quadratic (knots 0 1 2 3 4, domain 1..3): only the knots inside the domain are snap knots, details 0, 1, 2 for t = 1, 2, 3.
  NurbsCurve open;
  {
    const std::vector<Point3d> ocp = {Point3d(0, 0, 0), Point3d(3, 6, 0), Point3d(7, 6, 0), Point3d(10, 0, 0)};
    ON_NurbsCurve& r = open.raw();
    r.Create(3, false, 3, 4);
    for (int i = 0; i < 4; ++i) r.SetCV(i, ocp[static_cast<size_t>(i)]);
    for (int i = 0; i < 5; ++i) r.SetKnot(i, static_cast<double>(i));
    const std::vector<double> ou = {0, 0, 1, 2, 3, 4, 4};
    d8test::Check(open.Domain().min == 1.0 && open.Domain().max == 3.0, "setup: the unclamped curve has the domain 1 .. 3");
    bool open_ok = true;
    for (int i = 0; i < 3; ++i) {
      const Point3d ref = DeBoor(ocp, 2, ou, 1.0 + i);
      const auto hit = SnapToCurveKnots({open}, Point3d(ref.x + 0.02, ref.y + 0.01, 0), 0.1);
      open_ok = open_ok && hit && hit->detail == i && Near(hit->point.x, ref.x, 1e-9) && Near(hit->point.y, ref.y, 1e-9);
    }
    d8test::Check(open_ok, "an unclamped curve: the knots 1, 2, 3 inside its domain are hit with details 0, 1, 2; the knots 0 and 4 outside it are not part of the curve");
    const Point3d outside = open.PointAt(1.0);
    d8test::Check(!SnapToCurveKnots({open}, Point3d(outside.x + 5, outside.y + 5, 0), 0.5), "far from every knot point nothing is hit");
  }
  // A double interior knot of a quadratic (5 control points, knots 0 0 .5 .5 1 1) is a corner point at a control point: P2. Distinct knots 0, 0.5, 1 have details 0, 1, 2.
  {
    const std::vector<Point3d> dcp = {Point3d(0, 0, 0), Point3d(2, 4, 0), Point3d(5, 5, 0), Point3d(8, 1, 0), Point3d(10, 0, 0)};
    NurbsCurve dbl;
    ON_NurbsCurve& r = dbl.raw();
    r.Create(3, false, 3, 5);
    for (int i = 0; i < 5; ++i) r.SetCV(i, dcp[static_cast<size_t>(i)]);
    const double dk[6] = {0, 0, 0.5, 0.5, 1, 1};
    for (int i = 0; i < 6; ++i) r.SetKnot(i, dk[i]);
    const std::vector<double> du = {0, 0, 0, 0.5, 0.5, 1, 1, 1};
    const Point3d mid = DeBoor(dcp, 2, du, 0.5);
    d8test::Check(Near(mid.x, 5.0, 1e-12) && Near(mid.y, 5.0, 1e-12), "setup: a double interior knot of a quadratic puts the curve at the control point (5, 5, 0)");
    auto hit = SnapToCurveKnots({dbl}, Point3d(5.1, 4.9, 0), 0.5);
    d8test::Check(hit && hit->detail == 1 && NearP(hit->point, 5, 5, 0, 1e-9), "the repeated interior knot is one snap knot (detail 1) at (5, 5, 0)");
    hit = SnapToCurveKnots({dbl}, Point3d(10.1, 0.1, 0), 0.5);
    d8test::Check(hit && hit->detail == 2 && NearP(hit->point, 10, 0, 0, 1e-9), "the knot after it has detail 2, not 3 or 4: repeated knots count once");
  }
  // Across two curves the nearest knot wins and `source` says which curve.
  h = SnapToCurveKnots({q, poly}, Point3d(7.9, 3.1, 0), 0.5);
  d8test::Check(h && h->source == 1 && h->detail == 3 && NearP(h->point, 8, 3, 0, 1e-9), "with two curves the last polyline vertex (8, 3, 0) is hit and the source is the second curve");
}

// D8-RHINO-CENSUS-0388: snap to the nearest point on a curve.
D8_EXTRA_TEST(Sq9UxSnapNearOnCurve) {
  const NurbsCurve a = Line(Point3d(0, 0, 0), Point3d(10, 0, 0));
  auto h = SnapToNearestOnCurves({a}, Point3d(4, 0.3, 0), 0.5);
  d8test::Check(h && h->kind == SnapKind::Near && h->detail == -1 && h->source == 0 && NearP(h->point, 4, 0, 0, 1e-6) && Near(h->distance, 0.3, 1e-6), "above the line at x = 4 the nearest point is (4, 0, 0), 0.3 away");
  d8test::Check(!SnapToNearestOnCurves({a}, Point3d(4, 0.6, 0), 0.5), "0.6 above the line is out of a 0.5 radius");
  // Beyond the end the nearest point is the end: cursor (11, 0.2, 0) is sqrt(1 + 0.04) = 1.0198 from (10, 0, 0).
  d8test::Check(!SnapToNearestOnCurves({a}, Point3d(11, 0.2, 0), 1.0), "past the end of the line the nearest point is the end, 1.0198 away: out at 1.0");
  h = SnapToNearestOnCurves({a}, Point3d(11, 0.2, 0), 1.03);
  d8test::Check(h && NearP(h->point, 10, 0, 0, 1e-6), "and in at 1.03, at the end point itself (the line is not extended)");
  // A line in 3D: from (0, 0, 0) to (0, 0, 10): cursor (0.5, 0, 4) -> (0, 0, 4).
  const NurbsCurve v = Line(Point3d(0, 0, 0), Point3d(0, 0, 10));
  h = SnapToNearestOnCurves({v}, Point3d(0.5, 0, 4), 0.6);
  d8test::Check(h && NearP(h->point, 0, 0, 4, 1e-6) && Near(h->distance, 0.5, 1e-6), "a vertical line: (0.5, 0, 4) projects to (0, 0, 4)");
  // A slanted segment (4, 0, 0) -> (4, 3, 0) in a polyline, and a circle: cursor (4.2, 1.5, 0) projects to (4, 1.5, 0), 0.2 away.
  const NurbsCurve s = Line(Point3d(4, 0, 0), Point3d(4, 3, 0));
  h = SnapToNearestOnCurves({s}, Point3d(4.2, 1.5, 0), 0.25);
  d8test::Check(h && NearP(h->point, 4, 1.5, 0, 1e-6) && Near(h->distance, 0.2, 1e-6), "(4.2, 1.5, 0) projects to (4, 1.5, 0) on the segment");
  // The circle of radius 3 about (0, 10, 0): the nearest point to (0, 14, 0) is (0, 13, 0), 1 away.
  const NurbsCurve circle = Arc(Point3d(0, 10, 0), ON_3dVector(1, 0, 0), ON_3dVector(0, 1, 0), 3.0, 2 * kPi);
  d8test::Check(!SnapToNearestOnCurves({circle}, Point3d(0, 14, 0), 0.99), "the circle is 1 away from (0, 14, 0): out at 0.99");
  h = SnapToNearestOnCurves({circle}, Point3d(0, 14, 0), 1.01);
  d8test::Check(h && NearP(h->point, 0, 13, 0, 1e-6) && Near(h->distance, 1.0, 1e-6), "and in at 1.01, at the point (0, 13, 0)");
  // Across curves the nearer wins: (0, 5, 0) is 5 from the line y = 0 (segment 0..10) and 2 from the circle.
  h = SnapToNearestOnCurves({a, circle}, Point3d(0, 5, 0), 6.0);
  d8test::Check(h && h->source == 1 && NearP(h->point, 0, 7, 0, 1e-6) && Near(h->distance, 2.0, 1e-6), "of a line 5 away and a circle 2 away the circle wins, at (0, 7, 0)");
  d8test::Check(!SnapToNearestOnCurves({a}, Point3d(4, 0, 0), -1.0) && !SnapToNearestOnCurves({}, Point3d(4, 0, 0), 5.0), "a negative radius or no curves hit nothing");
}

// D8-RHINO-CENSUS-0391: snap to the centre of circles and arcs.
D8_EXTRA_TEST(Sq9UxSnapCentre) {
  const NurbsCurve circle = Arc(Point3d(0, 10, 0), ON_3dVector(1, 0, 0), ON_3dVector(0, 1, 0), 3.0, 2 * kPi);
  // Cursor (3.1, 10.2, 0): 3.1064 from the centre, so 0.1064 outside the circle.
  auto h = SnapToCurveCentres({circle}, Point3d(3.1, 10.2, 0), 0.2);
  d8test::Check(h && h->kind == SnapKind::Center && h->detail == -1 && h->source == 0 && NearP(h->point, 0, 10, 0, 1e-9) && Near(h->distance, std::sqrt(3.1 * 3.1 + 0.2 * 0.2) - 3.0, 1e-6), "near the circle the snap point is its centre (0, 10, 0); the pick distance is the cursor's distance to the circle");
  d8test::Check(!SnapToCurveCentres({circle}, Point3d(3.1, 10.2, 0), 0.1), "0.1064 from the circle is out of a 0.1 radius");
  d8test::Check(!SnapToCurveCentres({circle}, Point3d(0, 10, 0), 0.5), "with the cursor on the centre itself, 3 from the circle, nothing is hit");
  // A quarter arc about (20, 0, 0), radius 4, from angle 0 to 90 degrees: the centre is hit near the arc, not near the missing part.
  const NurbsCurve quarter = Arc(Point3d(20, 0, 0), ON_3dVector(1, 0, 0), ON_3dVector(0, 1, 0), 4.0, kPi / 2);
  h = SnapToCurveCentres({quarter}, Point3d(20 + 4 * std::sqrt(0.5) + 0.05, 4 * std::sqrt(0.5) + 0.05, 0), 0.2);
  d8test::Check(h && NearP(h->point, 20, 0, 0, 1e-9) && h->source == 0, "near the quarter arc the centre (20, 0, 0) is hit");
  d8test::Check(!SnapToCurveCentres({quarter}, Point3d(20 - 4, 0, 0), 0.5), "at (16, 0, 0), on the full circle but not on the arc, nothing is hit");
  // A line has no centre.
  const NurbsCurve line = Line(Point3d(0, 0, 0), Point3d(10, 0, 0));
  d8test::Check(!SnapToCurveCentres({line}, Point3d(5, 0, 0), 1.0), "a line has no centre");
  // A circle standing in the plane x = 4: centre (4, 1, 1), x axis +y, y axis +z, radius 2; the point (4, 3, 1) is on it.
  const NurbsCurve upright = Arc(Point3d(4, 1, 1), ON_3dVector(0, 1, 0), ON_3dVector(0, 0, 1), 2.0, 2 * kPi);
  h = SnapToCurveCentres({upright}, Point3d(4.05, 3.05, 1.0), 0.1);
  d8test::Check(h && NearP(h->point, 4, 1, 1, 1e-9) && Near(h->distance, std::sqrt(0.05 * 0.05 + 0.05 * 0.05), 1e-6), "a circle standing in the plane x = 4 gives its centre (4, 1, 1)");
  d8test::Check(!SnapToCurveCentres({upright}, Point3d(4.05, 3.05, 1.0), 0.05), "0.0707 from that circle is out at 0.05");
  // Two circles: the one the cursor is nearer to gives its centre.
  h = SnapToCurveCentres({circle, upright}, Point3d(4.0, 3.05, 1.0), 0.2);
  d8test::Check(h && h->source == 1 && NearP(h->point, 4, 1, 1, 1e-9), "with two circles the centre of the nearer one is hit");
  const NurbsCurve line2 = Line(Point3d(0, 0, 0), Point3d(10, 0, 0));
  h = SnapToCurveCentres({line2, circle}, Point3d(3.1, 10.2, 0), 0.2);
  d8test::Check(h && h->source == 1 && NearP(h->point, 0, 10, 0, 1e-9), "a line before the circle in the list does not stop the search: the circle (source 1) gives its centre");
  d8test::Check(!SnapToCurveCentres({circle}, Point3d(3, 10, 0), -0.1) && !SnapToCurveCentres({}, Point3d(0, 0, 0), 10.0), "a negative radius or no curves hit nothing");
}

// D8-RHINO-CENSUS-0399: snap midway between two picked points.
D8_EXTRA_TEST(Sq9UxSnapBetween) {
  const Point3d m = SnapBetween(Point3d(1, 2, 3), Point3d(5, -2, 9));
  d8test::Check(NearP(m, 3, 0, 6, 1e-15), "midway between (1, 2, 3) and (5, -2, 9) is (3, 0, 6)");
  const Point3d r = SnapBetween(Point3d(5, -2, 9), Point3d(1, 2, 3));
  d8test::Check(NearP(r, 3, 0, 6, 1e-15), "the order of the two points does not matter");
  const Point3d s = SnapBetween(Point3d(7.5, 7.5, 7.5), Point3d(7.5, 7.5, 7.5));
  d8test::Check(NearP(s, 7.5, 7.5, 7.5, 1e-15), "two equal points give that point");
  const Point3d big = SnapBetween(Point3d(1e9, -1e9, 0), Point3d(3e9, 1e9, 2e9));
  d8test::Check(NearP(big, 2e9, 0, 1e9, 1e-6), "large coordinates: (2e9, 0, 1e9)");
  const Point3d axis = SnapBetween(Point3d(0, 0, 0), Point3d(0, 0, 10));
  d8test::Check(NearP(axis, 0, 0, 5, 1e-15) && !NearP(axis, 0, 0, 3.3333, 1e-3), "the middle (0, 0, 5), not a third (0, 0, 3.33)");
}

}  // namespace
