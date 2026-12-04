// Squad "nodes", Grasshopper Vector / Curve / Mesh / Transform / Display components. One test per Register row. Each test builds a real
// Flow graph around the component, solves it headlessly, saves it to .dflow text, reloads the text into a fresh graph, solves again and
// compares BOTH results with values worked out by hand (or by a second formula) in the comment above the test.
#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <cmath>
#include <string>
#include <vector>

#include "flow/FlowBlenderCommon.h"
#include "sq6_nodes_support.h"

namespace {
using namespace sq6n;

constexpr double kPiDigits = 3.14159265358979323846;

bool VecIs(const Value& v, double x, double y, double z, double tol = 1e-12) {
  return v.kind == Kind::Vector && Near(v.point.x, x, tol) && Near(v.point.y, y, tol) && Near(v.point.z, z, tol);
}
bool PtNear(const Point3d& p, double x, double y, double z, double tol = 1e-9) { return Near(p.x, x, tol) && Near(p.y, y, tol) && Near(p.z, z, tol); }
double Dot3(const Vector3d& a, const Vector3d& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vector3d Cross3(const Vector3d& a, const Vector3d& b) { return Vector3d(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
double Len3(const Vector3d& a) { return std::sqrt(Dot3(a, a)); }
// The NURBS curve inside a curve value, or nullptr when the value is not a curve (a test then fails instead of crashing).
const ON_NurbsCurve* RawCurve(const Value& v) { return v.kind == Kind::Curve && v.curve ? &v.curve->raw() : nullptr; }

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-VECTOR-0012 Vector Mass Addition (Vector > Vector): Sum a list of vectors with partial sums.
// Oracle: component-wise sums. (1,2,3) + (4,5,6) + (7,8,9): partial sums (1,2,3), (5,7,9), (12,15,18); total (12,15,18).
// (1,0,0) + (-1,0,0): partials (1,0,0), (0,0,0); total 0 (cancelling vectors are not dropped). Empty list: total (0,0,0), no partials.
D8_EXTRA_TEST(Sq6NodesVectorMassAddition) {
  Chk(InPalette("Vector Mass Addition", "Vector", "Vector"), "Vector Mass Addition is in the palette under Vector > Vector");
  Rig r("Vector Mass Addition");
  r.FeedList(0, {V(1, 2, 3), V(4, 5, 6), V(7, 8, 9)});
  BothWays(r, "Vector Mass Addition", [&](Rig& x, const std::string& w) {
    Chk(x.Items(0).size() == 1 && VecIs(x.Items(0)[0], 12, 15, 18), w + ": total (12,15,18)");
    const std::vector<Value> part = x.Items(1);
    Chk(part.size() == 3 && VecIs(part[0], 1, 2, 3) && VecIs(part[1], 5, 7, 9) && VecIs(part[2], 12, 15, 18), w + ": partial sums (1,2,3) (5,7,9) (12,15,18)");
  });
  Rig c("Vector Mass Addition");
  c.FeedList(0, {V(1, 0, 0), V(-1, 0, 0)});
  c.Solve();
  Chk(c.Items(1).size() == 2 && VecIs(c.Items(1)[0], 1, 0, 0) && VecIs(c.Items(1)[1], 0, 0, 0) && VecIs(c.Item(0), 0, 0, 0), "cancelling vectors: partials (1,0,0) then (0,0,0)");
  Rig e("Vector Mass Addition");
  e.Solve();
  Chk(e.Items(0).size() == 1 && VecIs(e.Items(0)[0], 0, 0, 0) && e.Items(1).empty(), "an empty list sums to the zero vector with no partial sums");
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-VECTOR-0028 Barycentric (Vector > Point): Point from barycentric coordinates.
// Oracle: P = (U*A + V*B + W*C) / (U + V + W). Triangle A (0,0,0), B (4,0,0), C (0,4,0):
//   (1/3,1/3,1/3) -> centroid (4/3,4/3,0);  (1,0,0) -> A;  (0,1,0) -> B;  (0,0,1) -> C;  (0.5,0.5,0) -> (2,0,0);
//   (2,2,0) -> the same (2,0,0) (weights are normalised);  (-1,1,1) -> -A + B + C = (4,4,0) (outside the triangle).
// Triangle A (1,2,3), B (5,2,3), C (1,6,7) with (0.2,0.3,0.5): x = 0.2*1 + 0.3*5 + 0.5*1 = 2.2, y = 0.2*2 + 0.3*2 + 0.5*6 = 4, z = 0.2*3 + 0.3*3 + 0.5*7 = 5.
// Weights summing to zero (1,-1,0) have no point: flagged, no output.
D8_EXTRA_TEST(Sq6NodesBarycentricPoint) {
  Chk(InPalette("Barycentric", "Vector", "Point"), "Barycentric is in the palette under Vector > Point");
  Rig r("Barycentric");
  r.Set(0, P(0, 0, 0)); r.Set(1, P(4, 0, 0)); r.Set(2, P(0, 4, 0));
  r.FeedNums(3, {1.0 / 3, 1, 0, 0, 0.5, 2, -1});
  r.FeedNums(4, {1.0 / 3, 0, 1, 0, 0.5, 2, 1});
  r.FeedNums(5, {1.0 / 3, 0, 0, 1, 0, 0, 1});
  BothWays(r, "Barycentric", [&](Rig& x, const std::string& w) {
    const std::vector<Value> p = x.Items(0);
    Chk(p.size() == 7, w + ": one point per weight triple");
    if (p.size() != 7) return;
    Chk(PointIs(p[0], 4.0 / 3, 4.0 / 3, 0), w + ": centroid");
    Chk(PointIs(p[1], 0, 0, 0) && PointIs(p[2], 4, 0, 0) && PointIs(p[3], 0, 4, 0), w + ": the three corners");
    Chk(PointIs(p[4], 2, 0, 0) && PointIs(p[5], 2, 0, 0), w + ": (0.5,0.5,0) and (2,2,0) both give (2,0,0)");
    Chk(PointIs(p[6], 4, 4, 0), w + ": weights (-1,1,1) give (4,4,0)");
  });
  Rig s("Barycentric");
  s.Set(0, P(1, 2, 3)); s.Set(1, P(5, 2, 3)); s.Set(2, P(1, 6, 7));
  s.Set(3, N(0.2)); s.Set(4, N(0.3)); s.Set(5, N(0.5));
  s.Solve();
  Chk(s.Items(0).size() == 1 && PointIs(s.Items(0)[0], 2.2, 4, 5), "a skew triangle in 3D: (2.2, 4, 5)");
  Rig z("Barycentric");
  z.Set(3, N(1)); z.Set(4, N(-1)); z.Set(5, N(0));
  z.Solve();
  Chk(!z.node->error.empty() && z.Out(0).ItemCount() == 0, "weights that sum to zero are flagged and give no output");
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-VECTOR-0058 Align Plane (Vector > Plane): Align plane axes to a direction.
// Oracle: new X axis = unit vector of the direction with its normal component removed; Y = normal x X; origin and normal unchanged;
// Angle = signed turn from the old X to the new X about the normal.
//  XY plane at (1,2,3), direction (0,1,5): projection (0,1,0) -> X (0,1,0), Y (-1,0,0), angle +pi/2.
//  XY plane, direction (1,1,0): X (s,s,0), s = sqrt(1/2), angle +pi/4.   Direction (-1,0,0): X (-1,0,0), Y (0,-1,0), angle pi (either sign).
//  Tilted plane: origin 0, x (1,0,0), y (0,s,s) with s = sqrt(1/2) (normal (0,-s,s)); direction (0,0,1): projection (0,1/2,1/2) -> X (0,s,s),
//  Y = normal x X = (-1,0,0), angle +pi/2.
// A direction along the normal, or a zero direction, has no projection: flagged, no output.
D8_EXTRA_TEST(Sq6NodesAlignPlaneToDirection) {
  Chk(InPalette("Align Plane", "Vector", "Plane"), "Align Plane is in the palette under Vector > Plane");
  const double s = std::sqrt(0.5);
  Plane xy;
  xy.origin = Point3d(1, 2, 3);
  Rig r("Align Plane");
  r.Set(0, Value::PlaneV(xy));
  r.Set(1, V(0, 1, 5));
  BothWays(r, "Align Plane (0,1,5)", [&](Rig& x, const std::string& w) {
    const std::vector<Value> pl = x.Items(0);
    Chk(pl.size() == 1 && pl[0].kind == Kind::Plane, w + ": a plane comes out");
    if (pl.size() != 1) return;
    const Plane& p = pl[0].plane;
    Chk(PtNear(p.origin, 1, 2, 3, 1e-12) && PtNear(p.x, 0, 1, 0, 1e-12) && PtNear(p.y, -1, 0, 0, 1e-12), w + ": origin kept, X (0,1,0), Y (-1,0,0)");
    Chk(Near(x.Num(1), kPiDigits / 2, 1e-12), w + ": angle +pi/2");
  });
  {
    Rig q("Align Plane");
    q.Set(0, Value::PlaneV(xy));
    q.Set(1, V(1, 1, 0));
    q.Solve();
    const Value out_item = q.Item(0);
    const Plane& p = out_item.plane;
    Chk(PtNear(p.x, s, s, 0, 1e-12) && Near(q.Num(1), kPiDigits / 4, 1e-12), "direction (1,1,0): X (s,s,0) and angle pi/4");
    Rig b("Align Plane");
    b.Set(0, Value::PlaneV(xy));
    b.Set(1, V(-1, 0, 0));
    b.Solve();
    const Value b_item = b.Item(0);
    const Plane& pb = b_item.plane;
    Chk(PtNear(pb.x, -1, 0, 0, 1e-12) && PtNear(pb.y, 0, -1, 0, 1e-12) && Near(std::fabs(b.Num(1)), kPiDigits, 1e-12), "direction (-1,0,0): X (-1,0,0), Y (0,-1,0), |angle| pi");
  }
  {
    Plane tilt;
    tilt.origin = Point3d(0, 0, 0);
    tilt.x = Vector3d(1, 0, 0);
    tilt.y = Vector3d(0, s, s);
    Rig q("Align Plane");
    q.Set(0, Value::PlaneV(tilt));
    q.Set(1, V(0, 0, 1));
    q.Solve();
    const Value out_item = q.Item(0);
    const Plane& p = out_item.plane;
    Chk(PtNear(p.x, 0, s, s, 1e-12) && PtNear(p.y, -1, 0, 0, 1e-12) && Near(q.Num(1), kPiDigits / 2, 1e-12), "tilted plane: X (0,s,s), Y (-1,0,0), angle +pi/2");
    const Vector3d n0 = Cross3(tilt.x, tilt.y), n1 = Cross3(p.x, p.y);
    Chk(Near(n0.x, n1.x, 1e-12) && Near(n0.y, n1.y, 1e-12) && Near(n0.z, n1.z, 1e-12), "the normal of the plane is unchanged");
  }
  {
    Plane tilt;
    tilt.x = Vector3d(1, 0, 0);
    tilt.y = Vector3d(0, 1, 0);
    Rig q("Align Plane");
    q.Set(0, Value::PlaneV(tilt));
    q.Set(1, V(0, 0, 7));
    q.Solve();
    Chk(!q.node->error.empty() && q.Out(0).ItemCount() == 0, "a direction along the normal is flagged and gives no output");
    Rig z("Align Plane");
    z.Set(0, Value::PlaneV(tilt));
    z.Set(1, V(0, 0, 0));
    z.Solve();
    Chk(!z.node->error.empty() && z.Out(0).ItemCount() == 0, "a zero direction is flagged and gives no output");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-VECTOR-0051 Plane Fit (Vector > Plane): Best-fit plane through points with deviation.
// Oracle 1: six points that satisfy 2x + 3y + 6z = 12 exactly: (6,0,0) (0,4,0) (0,0,2) (3,2,0) (0,2,1) (3,0,1). The fit is that plane:
//   normal (2,3,6)/7 (z component positive), origin = the average (2, 4/3, 2/3) (it satisfies the equation: 4 + 4 + 4), deviation 0.
// Oracle 2 (saddle): (1,1,h) (-1,-1,h) (1,-1,-h) (-1,1,-h), h = 0.25. The coordinates have zero mean and covariance diag(4, 4, 4h^2)
//   (the mixed sums cancel: sum xy = sum xz = sum yz = 0), so the least-squares plane is z = 0, normal +z, and the largest distance is h.
//   With h = 0.5 the deviation is 0.5 (it is not a constant).
// Fewer than three points, points on one line and coincident points fix no plane: flagged, no output.
D8_EXTRA_TEST(Sq6NodesPlaneFitLeastSquares) {
  Chk(InPalette("Plane Fit", "Vector", "Plane"), "Plane Fit is in the palette under Vector > Plane");
  Rig r("Plane Fit");
  r.FeedList(0, {P(6, 0, 0), P(0, 4, 0), P(0, 0, 2), P(3, 2, 0), P(0, 2, 1), P(3, 0, 1)});
  BothWays(r, "Plane Fit exact plane", [&](Rig& x, const std::string& w) {
    const std::vector<Value> pl = x.Items(0);
    Chk(pl.size() == 1 && pl[0].kind == Kind::Plane, w + ": a plane comes out");
    if (pl.size() != 1) return;
    const Plane& p = pl[0].plane;
    const Vector3d n = Cross3(p.x, p.y);
    Chk(PtNear(p.origin, 2, 4.0 / 3, 2.0 / 3, 1e-12), w + ": origin is the average of the points (2, 4/3, 2/3)");
    Chk(Near(n.x, 2.0 / 7, 1e-12) && Near(n.y, 3.0 / 7, 1e-12) && Near(n.z, 6.0 / 7, 1e-12), w + ": normal (2,3,6)/7");
    Chk(Near(Len3(p.x), 1, 1e-12) && Near(Len3(p.y), 1, 1e-12) && Near(Dot3(p.x, p.y), 0, 1e-12), w + ": X and Y are perpendicular unit vectors");
    Chk(x.Numbers(1).size() == 1 && Near(x.Numbers(1)[0], 0, 1e-12), w + ": deviation 0 for coplanar points");
  });
  for (double h : {0.25, 0.5}) {
    Rig q("Plane Fit");
    q.FeedList(0, {P(1, 1, h), P(-1, -1, h), P(1, -1, -h), P(-1, 1, -h)});
    q.Solve();
    const std::vector<Value> pl = q.Items(0);
    Chk(pl.size() == 1, "saddle h = " + std::to_string(h) + ": a plane comes out");
    if (pl.size() != 1) continue;
    const Vector3d n = Cross3(pl[0].plane.x, pl[0].plane.y);
    Chk(PtNear(pl[0].plane.origin, 0, 0, 0, 1e-12) && Near(n.x, 0, 1e-12) && Near(n.y, 0, 1e-12) && Near(n.z, 1, 1e-12),
        "saddle h = " + std::to_string(h) + ": plane z = 0 with normal +z through the origin");
    Chk(Near(q.Num(1), h, 1e-12), "saddle h = " + std::to_string(h) + ": deviation is h");
  }
  Rig two("Plane Fit");
  two.FeedList(0, {P(0, 0, 0), P(1, 0, 0)});
  two.Solve();
  Chk(!two.node->error.empty() && two.Out(0).ItemCount() == 0, "two points: flagged, no plane");
  Rig line("Plane Fit");
  line.FeedList(0, {P(0, 0, 0), P(1, 1, 1), P(2, 2, 2), P(3, 3, 3)});
  line.Solve();
  Chk(!line.node->error.empty() && line.Out(0).ItemCount() == 0, "points on one line: flagged, no plane");
  Rig same("Plane Fit");
  same.FeedList(0, {P(1, 1, 1), P(1, 1, 1), P(1, 1, 1)});
  same.Solve();
  Chk(!same.node->error.empty() && same.Out(0).ItemCount() == 0, "coincident points: flagged, no plane");
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-VECTOR-0061 Rectangular (Vector > Grid): Rectangular grid of cells and points.
// Oracle: a grid centred on the plane origin (10,20,30), cells 2 by 3, Extent X = 2 and Extent Y = 1 cells on each side of the origin:
//   (2*2) x (2*1) = 8 cells, (2*2+1) x (2*1+1) = 15 points; point (i,j) = (10 + 2i, 20 + 3j, 30) for i = -2..2, j = -1..1, listed row by row.
//   Cell (i,j) for i = -2..1, j = -1..0 has the corners (i,j) (i+1,j) (i+1,j+1) (i,j+1) (grid units), perimeter 2*(2+3) = 10, area 6,
//   centre (10 + 2(i+1/2), 20 + 3(j+1/2), 30).
// In a plane turned a quarter (X (0,1,0), Y (-1,0,0)) the point (1,0) is the origin + size X * X axis. Extent 0 gives one point per row and no
// cells. A zero cell size is flagged.
D8_EXTRA_TEST(Sq6NodesRectangularGridCellsAndPoints) {
  Chk(InPalette("Rectangular", "Vector", "Grid"), "Rectangular is in the palette under Vector > Grid");
  Plane pl;
  pl.origin = Point3d(10, 20, 30);
  Rig r("Rectangular");
  r.Set(0, Value::PlaneV(pl));
  r.Set(1, N(2)); r.Set(2, N(3)); r.Set(3, I(2)); r.Set(4, I(1));
  BothWays(r, "Rectangular", [&](Rig& x, const std::string& w) {
    const Tree& pts = x.Out(1);
    const Tree& cells = x.Out(0);
    Chk(pts.ItemCount() == 15 && pts.branches.size() == 3, w + ": 15 points in 3 rows");
    Chk(cells.ItemCount() == 8 && cells.branches.size() == 2, w + ": 8 cells in 2 rows");
    bool pts_ok = pts.branches.size() == 3;
    for (size_t row = 0; pts_ok && row < 3; ++row) {
      const Branch& b = pts.branches[row];
      pts_ok = b.items.size() == 5;
      for (size_t col = 0; pts_ok && col < 5; ++col)
        pts_ok = PointIs(b.items[col], 10 + 2.0 * (static_cast<int>(col) - 2), 20 + 3.0 * (static_cast<int>(row) - 1), 30);
    }
    Chk(pts_ok, w + ": point (i,j) = (10 + 2i, 20 + 3j, 30), row by row");
    bool cells_ok = cells.branches.size() == 2;
    for (size_t row = 0; cells_ok && row < 2; ++row) {
      const Branch& b = cells.branches[row];
      cells_ok = b.items.size() == 4;
      for (size_t col = 0; cells_ok && col < 4; ++col) {
        bl::Poly poly;
        cells_ok = bl::CurvePoly(b.items[col], poly) && poly.pts.size() == 4 && poly.closed && Near(bl::PolyLength(poly), 10.0, 1e-12);
        if (!cells_ok) break;
        double cx = 0, cy = 0, area2 = 0;
        for (size_t k = 0; k < 4; ++k) {
          const Point3d& a = poly.pts[k];
          const Point3d& bq = poly.pts[(k + 1) % 4];
          cx += a.x / 4; cy += a.y / 4;
          area2 += a.x * bq.y - bq.x * a.y;
        }
        const double i = static_cast<int>(col) - 2, j = static_cast<int>(row) - 1;
        cells_ok = Near(cx, 10 + 2 * (i + 0.5), 1e-12) && Near(cy, 20 + 3 * (j + 0.5), 1e-12) && Near(std::fabs(area2) / 2, 6.0, 1e-12);
      }
    }
    Chk(cells_ok, w + ": every cell is a closed 4-corner rectangle of perimeter 10 and area 6 at the expected centre");
  });
  {
    Plane turned;
    turned.x = Vector3d(0, 1, 0);
    turned.y = Vector3d(-1, 0, 0);
    Rig q("Rectangular");
    q.Set(0, Value::PlaneV(turned));
    q.Set(1, N(2)); q.Set(2, N(3)); q.Set(3, I(1)); q.Set(4, I(0));
    q.Solve();
    const std::vector<Value> pts = q.Items(1);
    Chk(pts.size() == 3 && PointIs(pts[0], 0, -2, 0) && PointIs(pts[1], 0, 0, 0) && PointIs(pts[2], 0, 2, 0), "a quarter-turned plane: points run along the plane's X axis (0,1,0)");
    Chk(q.Out(0).ItemCount() == 0 && q.node->error.empty(), "Extent Y 0: one row of points (3 here) and no cells");
  }
  {
    Rig z("Rectangular");
    z.Set(1, N(0));
    z.Solve();
    Chk(!z.node->error.empty() && z.Out(0).ItemCount() == 0, "a zero cell size is flagged and gives no output");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-DISPLAY-0003 Colour HSL (Display > Colour): Colour from hue, saturation, lightness.
// Oracle 1, hand-worked primaries and greys (H, S, L in 0..1): (0,1,0.5) red (1,0,0); (1/3,1,0.5) green (0,1,0); (2/3,1,0.5) blue (0,0,1);
//   (1/6,1,0.5) yellow (1,1,0); (0.5,1,0.5) cyan (0,1,1); (5/6,1,0.5) magenta (1,0,1); (0,0,0.5) grey 0.5; (0,0,1) white; (0,0,0) black;
//   (0,1,0.25) dark red (0.5,0,0); hue 1 = hue 0 (wraps); hue -1/3 = hue 2/3 (blue). (0.1,0.5,0.7): chroma (1 - |1.4 - 1|)*0.5 = 0.3 -> (0.85, 0.73, 0.55).
// Oracle 2, a different route (the CSS Color 3 hue-to-rgb algorithm) for a 5 x 4 x 3 lattice of hues, saturations and lightnesses.
// Alpha 0.5 comes out as opacity 0.5.
D8_EXTRA_TEST(Sq6NodesColourHslToRgb) {
  Chk(InPalette("Colour HSL", "Display", "Colour"), "Colour HSL is in the palette under Display > Colour");
  struct Row { double h, s, l, r, g, b; };
  const Row rows[] = {
      {0, 1, 0.5, 1, 0, 0}, {1.0 / 3, 1, 0.5, 0, 1, 0}, {2.0 / 3, 1, 0.5, 0, 0, 1}, {1.0 / 6, 1, 0.5, 1, 1, 0}, {0.5, 1, 0.5, 0, 1, 1},
      {5.0 / 6, 1, 0.5, 1, 0, 1}, {0, 0, 0.5, 0.5, 0.5, 0.5}, {0, 0, 1, 1, 1, 1}, {0, 0, 0, 0, 0, 0}, {0, 1, 0.25, 0.5, 0, 0},
      {1, 1, 0.5, 1, 0, 0}, {-1.0 / 3, 1, 0.5, 0, 0, 1}, {0.1, 0.5, 0.7, 0.85, 0.73, 0.55}};
  std::vector<double> hs, ss, ls;
  for (const Row& row : rows) { hs.push_back(row.h); ss.push_back(row.s); ls.push_back(row.l); }
  Rig r("Colour HSL");
  r.FeedNums(0, hs); r.FeedNums(1, ss); r.FeedNums(2, ls);
  BothWays(r, "Colour HSL", [&](Rig& x, const std::string& w) {
    const std::vector<Value> c = x.Items(0);
    bool ok = c.size() == sizeof rows / sizeof rows[0];
    for (size_t i = 0; ok && i < c.size(); ++i)
      ok = c[i].kind == Kind::Colour && Near(c[i].colour.r, rows[i].r, 1e-6) && Near(c[i].colour.g, rows[i].g, 1e-6) && Near(c[i].colour.b, rows[i].b, 1e-6);
    Chk(ok, w + ": primaries, greys, wrapped hues and the (0.1,0.5,0.7) example match the hand-worked colours");
  });
  auto hue2rgb = [](double t1, double t2, double h) {  // CSS Color Module Level 3, section 4.2.4
    if (h < 0) h += 1;
    if (h > 1) h -= 1;
    if (h * 6 < 1) return t1 + (t2 - t1) * h * 6;
    if (h * 2 < 1) return t2;
    if (h * 3 < 2) return t1 + (t2 - t1) * (2.0 / 3 - h) * 6;
    return t1;
  };
  bool lattice = true;
  int n = 0;
  for (double h : {0.0, 0.13, 0.4, 0.77, 0.95})
    for (double s : {0.0, 0.3, 0.8, 1.0})
      for (double l : {0.1, 0.5, 0.9}) {
        Rig q("Colour HSL");
        q.Set(0, N(h)); q.Set(1, N(s)); q.Set(2, N(l));
        q.Solve();
        const double t2 = l <= 0.5 ? l * (s + 1) : l + s - l * s, t1 = l * 2 - t2;
        const double er = hue2rgb(t1, t2, h + 1.0 / 3), eg = hue2rgb(t1, t2, h), eb = hue2rgb(t1, t2, h - 1.0 / 3);
        const std::vector<Value> c = q.Items(0);
        if (c.size() != 1 || !(Near(c[0].colour.r, er, 1e-6) && Near(c[0].colour.g, eg, 1e-6) && Near(c[0].colour.b, eb, 1e-6))) lattice = false;
        ++n;
      }
  Chk(lattice && n == 60, "60 hue/saturation/lightness combinations agree with the CSS hue-to-rgb algorithm");
  Rig a("Colour HSL");
  a.Set(3, N(0.5));
  a.Solve();
  Chk(a.Items(0).size() == 1 && Near(a.Items(0)[0].colour.a, 0.5, 1e-6), "Alpha 0.5 gives opacity 0.5");
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-XFORM-0016 Rectangular Array (Transform > Array): Rectangular array in X,Y,Z counts.
// Oracle: copy (i,j,k) = geometry moved by i*UX + j*UY + k*UZ, listed with i fastest, then j, then k (index n = i + Cx*j + Cx*Cy*k).
//  Point (1,1,1), UX (2,0,0), UY (0,3,0), UZ (0,0,5), counts (2,3,2): 12 points, copy n is at (1 + 2i, 1 + 3j, 1 + 5k).
//  Slanted units UX (1,1,0), UY (0,1,1): copy (i=1,j=2,k=0) of the origin is (1,1,0) + 2*(0,1,1) = (1,3,2).
//  A count of 0 or less gives an empty list. A line moves rigidly (its length does not change), and a count above the limit is flagged.
D8_EXTRA_TEST(Sq6NodesRectangularArrayLattice) {
  Chk(InPalette("Rectangular Array", "Transform", "Array"), "Rectangular Array is in the palette under Transform > Array");
  Rig r("Rectangular Array");
  r.Set(0, P(1, 1, 1));
  r.Set(1, V(2, 0, 0)); r.Set(2, V(0, 3, 0)); r.Set(3, V(0, 0, 5));
  r.Set(4, I(2)); r.Set(5, I(3)); r.Set(6, I(2));
  BothWays(r, "Rectangular Array 2x3x2", [&](Rig& x, const std::string& w) {
    const std::vector<Value> g = x.Items(0);
    bool ok = g.size() == 12;
    for (int k = 0; ok && k < 2; ++k)
      for (int j = 0; ok && j < 3; ++j)
        for (int i = 0; ok && i < 2; ++i) ok = PointIs(g[static_cast<size_t>(i + 2 * j + 6 * k)], 1 + 2.0 * i, 1 + 3.0 * j, 1 + 5.0 * k);
    Chk(ok, w + ": 12 copies at (1 + 2i, 1 + 3j, 1 + 5k), i fastest");
  });
  {
    Rig q("Rectangular Array");
    q.Set(0, P(0, 0, 0));
    q.Set(1, V(1, 1, 0)); q.Set(2, V(0, 1, 1)); q.Set(3, V(0, 0, 1));
    q.Set(4, I(2)); q.Set(5, I(3)); q.Set(6, I(1));
    q.Solve();
    const std::vector<Value> g = q.Items(0);
    Chk(g.size() == 6 && PointIs(g[1 + 2 * 2], 1, 3, 2), "slanted units: copy (1,2,0) of the origin is (1,3,2)");
  }
  {
    Rig q("Rectangular Array");
    q.Set(0, P(0, 0, 0));
    q.Set(4, I(0));
    q.Solve();
    Chk(q.Items(0).empty() && q.node->error.empty(), "Count X 0 gives an empty list");
    q.Set(4, I(3)); q.Set(5, I(-2));
    q.Solve();
    Chk(q.Items(0).empty(), "a negative count gives an empty list");
    Rig big("Rectangular Array");
    big.Set(0, P(0, 0, 0));
    big.Set(4, I(100)); big.Set(5, I(100)); big.Set(6, I(2));
    big.Solve();
    Chk(!big.node->error.empty() && big.Items(0).empty(), "20000 copies are over the limit: flagged, no output");
  }
  {
    Rig q("Rectangular Array");
    dino8::kernel::NurbsCurve ln;
    ON_LineCurve lc(ON_3dPoint(0, 0, 0), ON_3dPoint(3, 4, 0));
    ON_NurbsCurve nc;
    lc.GetNurbForm(nc);
    ln.raw() = nc;
    q.Feed(0, L({Value::Curve(ln)}));
    q.Set(1, V(10, 0, 0)); q.Set(4, I(3)); q.Set(5, I(1)); q.Set(6, I(1));
    q.Solve();
    const std::vector<Value> g = q.Items(0);
    bool ok = g.size() == 3;
    for (size_t i = 0; ok && i < 3; ++i) {
      bl::Poly poly;
      ok = bl::CurvePoly(g[i], poly) && poly.pts.size() == 2 && PtNear(poly.pts[0], 10.0 * static_cast<double>(i), 0, 0, 1e-12) &&
           PtNear(poly.pts[1], 3 + 10.0 * static_cast<double>(i), 4, 0, 1e-12) && Near(bl::PolyLength(poly), 5.0, 1e-12);
    }
    Chk(ok, "a line is copied rigidly: three copies of length 5 shifted by 10 along X");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-CURVE-0051 Rectangle 3Pt (Curve > Primitive): Rectangle from 3 points.
// Oracle: side AB, and the perpendicular distance of C from the line AB gives the other side, on C's side. A (0,0,0), B (4,0,0), C (1,3,0):
//   corners (0,0,0) (4,0,0) (4,3,0) (0,3,0): area 12, perimeter 14.  C (1,-3,0) puts the rectangle below: (0,0,0) (4,0,0) (4,-3,0) (0,-3,0).
// Skew in 3D: A (1,1,1), B (1,1,5), C (3,0,2): AB = (0,0,4), AC = (2,-1,1), component of AC along AB (0,0,1) -> h = (2,-1,0), |h| = sqrt 5:
//   corners (1,1,1) (1,1,5) (3,0,5) (3,0,1), perimeter 2*(4 + sqrt 5).
// C on the line AB, or A equal to B, has no rectangle: flagged, no output.
D8_EXTRA_TEST(Sq6NodesRectangle3PtFromThreePoints) {
  Chk(InPalette("Rectangle 3Pt", "Curve", "Primitive"), "Rectangle 3Pt is in the palette under Curve > Primitive");
  auto corners = [](const Value& v, bl::Poly& poly) { return bl::CurvePoly(v, poly) && poly.closed && poly.pts.size() == 4; };
  Rig r("Rectangle 3Pt");
  r.Set(0, P(0, 0, 0)); r.Set(1, P(4, 0, 0)); r.Set(2, P(1, 3, 0));
  BothWays(r, "Rectangle 3Pt", [&](Rig& x, const std::string& w) {
    bl::Poly poly;
    const bool ok = x.Items(0).size() == 1 && corners(x.Items(0)[0], poly);
    Chk(ok, w + ": a closed 4-corner curve comes out");
    if (!ok) return;
    Chk(PtNear(poly.pts[0], 0, 0, 0) && PtNear(poly.pts[1], 4, 0, 0) && PtNear(poly.pts[2], 4, 3, 0) && PtNear(poly.pts[3], 0, 3, 0), w + ": corners (0,0,0) (4,0,0) (4,3,0) (0,3,0)");
    Chk(Near(x.Num(1), 14.0, 1e-9) && Near(bl::PolyLength(poly), 14.0, 1e-9), w + ": perimeter 14");
  });
  {
    Rig q("Rectangle 3Pt");
    q.Set(0, P(0, 0, 0)); q.Set(1, P(4, 0, 0)); q.Set(2, P(1, -3, 0));
    q.Solve();
    bl::Poly poly;
    Chk(corners(q.Item(0), poly) && PtNear(poly.pts[2], 4, -3, 0) && PtNear(poly.pts[3], 0, -3, 0), "C below the line puts the rectangle below it");
  }
  {
    Rig q("Rectangle 3Pt");
    q.Set(0, P(1, 1, 1)); q.Set(1, P(1, 1, 5)); q.Set(2, P(3, 0, 2));
    q.Solve();
    bl::Poly poly;
    Chk(q.Items(0).size() == 1 && corners(q.Item(0), poly) && PtNear(poly.pts[2], 3, 0, 5) && PtNear(poly.pts[3], 3, 0, 1) &&
            Near(q.Num(1), 2 * (4 + std::sqrt(5.0)), 1e-9),
        "skew rectangle in 3D: corners (3,0,5) (3,0,1), perimeter 2*(4 + sqrt 5)");
  }
  {
    Rig q("Rectangle 3Pt");
    q.Set(0, P(0, 0, 0)); q.Set(1, P(4, 0, 0)); q.Set(2, P(2, 0, 0));
    q.Solve();
    Chk(!q.node->error.empty() && q.Out(0).ItemCount() == 0, "C on the line AB: flagged, no output");
    Rig same("Rectangle 3Pt");
    same.Set(0, P(1, 1, 1)); same.Set(1, P(1, 1, 1)); same.Set(2, P(5, 5, 5));
    same.Solve();
    Chk(!same.node->error.empty() && same.Out(0).ItemCount() == 0, "A equal to B: flagged, no output");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-CURVE-0047 Arc SED (Curve > Primitive): Arc from start, end, direction.
// Oracle: the circle tangent to the direction d at S through E has its centre at S + r*n, n = unit part of (E - S) perpendicular to d,
// r = |E - S|^2 / (2 (E - S).n). Worked cases:
//  S (0,0,0), E (1,1,0), d (1,0,0): n (0,1,0), r = 2/(2*1) = 1, centre (0,1,0), quarter turn pi/2; the middle of the arc is (sqrt(1/2), 1 - sqrt(1/2), 0).
//  S (0,0,0), E (2,0,0), d (0,1,0): the chord (2,0) is already perpendicular to d, so n (1,0,0) and r = 4/(2*2) = 1, centre (1,0,0), a half turn pi.
//  S (0,0,0), E (3,1,0), d (1,0,0): n (0,1,0), r = 10/(2*1) = 5, centre (0,5,0), angle acos(0.8) = 0.6435011087932844.
//  S (0,0,0), E (1,-1,0), d (1,0,0): the arc bends the other way: r = 1, centre (0,-1,0), angle pi/2.
// The curve starts at S heading along d (unit tangent = d / |d|) and ends at E. A direction along the chord (a line), a zero direction and
// S equal to E have no arc: flagged, no output.
D8_EXTRA_TEST(Sq6NodesArcSedTangentCircle) {
  Chk(InPalette("Arc SED", "Curve", "Primitive"), "Arc SED is in the palette under Curve > Primitive");
  struct Case { Point3d s, e; Vector3d d; double r, ang, cx, cy; };
  const Case cases[] = {
      {Point3d(0, 0, 0), Point3d(1, 1, 0), Vector3d(1, 0, 0), 1.0, kPiDigits / 2, 0, 1},
      {Point3d(0, 0, 0), Point3d(2, 0, 0), Vector3d(0, 1, 0), 1.0, kPiDigits, 1, 0},
      {Point3d(0, 0, 0), Point3d(3, 1, 0), Vector3d(1, 0, 0), 5.0, 0.6435011087932844, 0, 5},
      {Point3d(0, 0, 0), Point3d(1, -1, 0), Vector3d(1, 0, 0), 1.0, kPiDigits / 2, 0, -1},
  };
  for (const Case& cs : cases) {
    Rig r("Arc SED");
    r.Set(0, Value::Point(cs.s)); r.Set(1, Value::Point(cs.e)); r.Set(2, Value::Vector(cs.d));
    BothWays(r, "Arc SED to (" + std::to_string(cs.e.x) + "," + std::to_string(cs.e.y) + ")", [&](Rig& x, const std::string& w) {
      const std::vector<Value> a = x.Items(0);
      Chk(a.size() == 1 && a[0].kind == Kind::Curve && a[0].curve, w + ": an arc comes out");
      if (a.size() != 1 || !a[0].curve) return;
      const ON_NurbsCurve& nc = a[0].curve->raw();
      const ON_Interval dm = nc.Domain();
      ON_3dPoint p0 = nc.PointAt(dm.Min()), p1 = nc.PointAt(dm.Max());
      ON_3dVector t0 = nc.TangentAt(dm.Min());
      Chk(PtNear(p0, cs.s.x, cs.s.y, cs.s.z, 1e-9) && PtNear(p1, cs.e.x, cs.e.y, cs.e.z, 1e-9), w + ": starts at S and ends at E");
      const double dl = Len3(cs.d);
      Chk(Near(t0.x, cs.d.x / dl, 1e-9) && Near(t0.y, cs.d.y / dl, 1e-9) && Near(t0.z, cs.d.z / dl, 1e-9), w + ": leaves S along the direction");
      Chk(x.Numbers(2).size() == 1 && Near(x.Numbers(2)[0], cs.r, 1e-9) && Near(x.Numbers(3)[0], cs.ang, 1e-9), w + ": radius and angle as worked by hand");
      const std::vector<Value> pl = x.Items(1);
      Chk(pl.size() == 1 && PtNear(pl[0].plane.origin, cs.cx, cs.cy, 0, 1e-9), w + ": the plane's origin is the centre of the circle");
      // every point of the arc is one radius from the centre
      double worst = 0;
      for (int k = 0; k <= 16; ++k) {
        const ON_3dPoint p = nc.PointAt(dm.ParameterAt(k / 16.0));
        worst = std::max(worst, std::fabs(std::sqrt((p.x - cs.cx) * (p.x - cs.cx) + (p.y - cs.cy) * (p.y - cs.cy) + p.z * p.z) - cs.r));
      }
      Chk(worst < 1e-9, w + ": 17 sample points are all one radius from the centre");
    });
  }
  {
    Rig r("Arc SED");
    r.Set(0, P(0, 0, 0)); r.Set(1, P(1, 1, 0)); r.Set(2, V(1, 0, 0));
    r.Solve();
    const Value item = r.Item(0);
    const ON_NurbsCurve* nc = RawCurve(item);
    Chk(nc != nullptr, "the quarter arc comes out as a curve");
    if (nc) {
      const ON_3dPoint mid = nc->PointAt(nc->Domain().ParameterAt(0.5));
      Chk(PtNear(mid, std::sqrt(0.5), 1 - std::sqrt(0.5), 0, 1e-9), "the middle of the quarter arc is (sqrt(1/2), 1 - sqrt(1/2), 0)");
    }
  }
  const struct { Point3d s, e; Vector3d d; const char* why; } bad[] = {
      {Point3d(0, 0, 0), Point3d(1, 1, 0), Vector3d(1, 1, 0), "a direction along the chord"},
      {Point3d(0, 0, 0), Point3d(1, 1, 0), Vector3d(0, 0, 0), "a zero direction"},
      {Point3d(2, 2, 2), Point3d(2, 2, 2), Vector3d(1, 0, 0), "Start equal to End"}};
  for (const auto& b : bad) {
    Rig r("Arc SED");
    r.Set(0, Value::Point(b.s)); r.Set(1, Value::Point(b.e)); r.Set(2, Value::Vector(b.d));
    r.Solve();
    Chk(!r.node->error.empty() && r.Out(0).ItemCount() == 0, std::string("Arc SED flags ") + b.why + " and gives no arc");
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-CURVE-0063 Bezier Span (Curve > Spline): Bezier span from end points and tangents.
// Oracle: cubic Hermite interpolation, B(t) = h00 P0 + h10 T0 + h01 P1 + h11 T1 on t in [0,1] with
//   h00 = 2t^3 - 3t^2 + 1, h10 = t^3 - 2t^2 + t, h01 = -2t^3 + 3t^2, h11 = t^3 - t^2 (T = derivative vectors at the ends).
// P0 (0,0,0), P1 (4,0,0), T0 (0,6,0), T1 (0,-6,0): B(0.25) = (0.625, 1.125, 0) (h = 0.84375, 0.140625, 0.15625, -0.046875), B(0.5) = (2, 1.5, 0).
// A second span in 3D: P0 (1,2,3), P1 (-2,5,0), T0 (3,0,-3), T1 (0,6,2), compared at t = 0, 0.2, 0.5, 0.8, 1 with the same basis.
// The derivative at t = 0 is T0 and at t = 1 is T1 (exact first derivative of the curve). Zero tangents give the straight chord (negative control: the curved span differs).
D8_EXTRA_TEST(Sq6NodesBezierSpanHermite) {
  Chk(InPalette("Bezier Span", "Curve", "Spline"), "Bezier Span is in the palette under Curve > Spline");
  auto hermite = [](double t, const Point3d& p0, const Vector3d& t0, const Vector3d& t1, const Point3d& p1) {
    const double h00 = 2 * t * t * t - 3 * t * t + 1, h10 = t * t * t - 2 * t * t + t, h01 = -2 * t * t * t + 3 * t * t, h11 = t * t * t - t * t;
    return Point3d(h00 * p0.x + h10 * t0.x + h01 * p1.x + h11 * t1.x, h00 * p0.y + h10 * t0.y + h01 * p1.y + h11 * t1.y,
                   h00 * p0.z + h10 * t0.z + h01 * p1.z + h11 * t1.z);
  };
  struct Case { Point3d p0, p1; Vector3d t0, t1; };
  const Case cases[] = {{Point3d(0, 0, 0), Point3d(4, 0, 0), Vector3d(0, 6, 0), Vector3d(0, -6, 0)},
                        {Point3d(1, 2, 3), Point3d(-2, 5, 0), Vector3d(3, 0, -3), Vector3d(0, 6, 2)}};
  for (const Case& cs : cases) {
    Rig r("Bezier Span");
    r.Set(0, Value::Point(cs.p0)); r.Set(1, Value::Vector(cs.t0)); r.Set(2, Value::Vector(cs.t1)); r.Set(3, Value::Point(cs.p1));
    BothWays(r, "Bezier Span", [&](Rig& x, const std::string& w) {
      const std::vector<Value> c = x.Items(0);
      Chk(c.size() == 1 && c[0].kind == Kind::Curve && c[0].curve, w + ": a curve comes out");
      if (c.size() != 1 || !c[0].curve) return;
      const ON_NurbsCurve& nc = c[0].curve->raw();
      const ON_Interval dm = nc.Domain();
      bool ok = true;
      for (double t : {0.0, 0.2, 0.25, 0.5, 0.8, 1.0}) {
        const ON_3dPoint p = nc.PointAt(dm.ParameterAt(t));
        const Point3d e = hermite(t, cs.p0, cs.t0, cs.t1, cs.p1);
        if (!PtNear(p, e.x, e.y, e.z, 1e-9)) ok = false;
      }
      Chk(ok, w + ": the curve matches the Hermite form at t = 0, 0.2, 0.25, 0.5, 0.8, 1");
      ON_3dPoint pe;
      ON_3dVector d0, d1;
      const bool e0 = nc.Ev1Der(dm.ParameterAt(0.0), pe, d0), e1 = nc.Ev1Der(dm.ParameterAt(1.0), pe, d1);
      const double span = dm.Length();
      Chk(e0 && Near(span, 1.0, 1e-12) && Near(d0.x, cs.t0.x, 1e-9) && Near(d0.y, cs.t0.y, 1e-9) && Near(d0.z, cs.t0.z, 1e-9), w + ": the velocity at the start is the start tangent");
      Chk(e1 && Near(d1.x, cs.t1.x, 1e-9) && Near(d1.y, cs.t1.y, 1e-9) && Near(d1.z, cs.t1.z, 1e-9), w + ": the velocity at the end is the end tangent");
    });
  }
  {
    Rig r("Bezier Span");
    r.Set(0, P(0, 0, 0)); r.Set(1, V(0, 6, 0)); r.Set(2, V(0, -6, 0)); r.Set(3, P(4, 0, 0));
    r.Solve();
    const Value item = r.Item(0);
    const ON_NurbsCurve* nc = RawCurve(item);
    Rig z("Bezier Span");
    z.Set(0, P(0, 0, 0)); z.Set(1, V(0, 0, 0)); z.Set(2, V(0, 0, 0)); z.Set(3, P(4, 0, 0));
    z.Solve();
    const Value zitem = z.Item(0);
    const ON_NurbsCurve* zc = RawCurve(zitem);
    Chk(nc != nullptr && zc != nullptr, "both spans come out as curves");
    if (nc && zc) {
      const ON_3dPoint m = nc->PointAt(nc->Domain().ParameterAt(0.5));
      Chk(PtNear(m, 2, 1.5, 0, 1e-9), "B(0.5) = (2, 1.5, 0) for the first worked span");
      const ON_3dPoint zm = zc->PointAt(zc->Domain().ParameterAt(0.5));
      Chk(PtNear(zm, 2, 0, 0, 1e-9) && !PtNear(zm, m.x, m.y, m.z, 1e-3), "zero tangents give the straight chord: its middle (2,0,0) differs from the curved span's");
    }
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-MESH-0009 Mesh Area (Mesh > Analysis): Area of mesh.
// Oracle: sum of the face areas. Rectangle 2 x 3 as two triangles: 6. Cube of side 1 as six quads: 6; side 2: 24 (scales with the square).
// Tetrahedron (0,0,0) (1,0,0) (0,1,0) (0,0,1): three right triangles of 1/2 and one equilateral triangle of side sqrt 2 (area sqrt(3)/4 * 2):
// 3/2 + sqrt(3)/2 = 2.3660254037844386. A mesh without faces has area 0.
D8_EXTRA_TEST(Sq6NodesMeshAreaSumsFaces) {
  Chk(InPalette("Mesh Area", "Mesh", "Analysis"), "Mesh Area is in the palette under Mesh > Analysis");
  auto cube = [](double s) {
    bl::MB mb;
    for (int k = 0; k < 8; ++k) mb.V((k & 1) ? s : 0, (k & 2) ? s : 0, (k & 4) ? s : 0);
    mb.Quad(0, 2, 3, 1); mb.Quad(4, 5, 7, 6); mb.Quad(0, 1, 5, 4); mb.Quad(2, 6, 7, 3); mb.Quad(0, 4, 6, 2); mb.Quad(1, 3, 7, 5);
    return mb.Build();
  };
  auto area_of = [](const dino8::kernel::Mesh& m, double want, const std::string& what) {
    Rig r("Mesh Area");
    r.Feed(0, L({Value::MeshV(m)}));
    BothWays(r, what, [&](Rig& x, const std::string& w) {
      Chk(x.Numbers(0).size() == 1 && Near(x.Numbers(0)[0], want, 1e-9), w + ": area " + Join(x.Numbers(0)) + " expected " + std::to_string(want));
    });
  };
  {
    bl::MB mb;
    mb.V(0, 0, 0); mb.V(2, 0, 0); mb.V(2, 3, 0); mb.V(0, 3, 0);
    mb.Tri(0, 1, 2); mb.Tri(0, 2, 3);
    area_of(mb.Build(), 6.0, "Mesh Area 2x3 rectangle");
  }
  area_of(cube(1), 6.0, "Mesh Area unit cube");
  area_of(cube(2), 24.0, "Mesh Area cube of side 2");
  {
    bl::MB mb;
    mb.V(0, 0, 0); mb.V(1, 0, 0); mb.V(0, 1, 0); mb.V(0, 0, 1);
    mb.Tri(0, 2, 1); mb.Tri(0, 1, 3); mb.Tri(0, 3, 2); mb.Tri(1, 2, 3);
    area_of(mb.Build(), 1.5 + std::sqrt(3.0) / 2, "Mesh Area tetrahedron");
  }
  {
    bl::MB mb;
    mb.V(0, 0, 0); mb.V(1, 0, 0);
    area_of(mb.Build(), 0.0, "Mesh Area of vertices only");
  }
  Rig bad("Mesh Area");
  bad.Set(0, N(5));
  bad.Solve();
  Chk(!bad.node->error.empty() && bad.Out(0).ItemCount() == 0, "Mesh Area flags an input that is not a mesh and gives no area");
}

// ---------------------------------------------------------------------------------------------------------------------
// D8-GH-MESH-0003 Face Normals (Mesh > Analysis): Face normals and centres.
// Oracle: for a face the unit normal follows the right-hand rule along the vertex order; the centre is the average of its corners.
//  Triangle (0,0,0) (1,0,0) (0,1,0): normal (0,0,1), centre (1/3,1/3,0).  The same corners in reverse order: normal (0,0,-1).
//  Quad (0,0,1) (2,0,1) (2,2,1) (0,2,1): normal (0,0,1), centre (1,1,1).
//  Tilted triangle (0,0,0) (1,0,0) (0,1,1): (1,0,0) x (0,1,1) = (0,-1,1) -> normal (0,-s,s), s = sqrt(1/2); centre (1/3,1/3,1/3).
// A mesh of several faces answers one normal and one centre per face in face order.
D8_EXTRA_TEST(Sq6NodesFaceNormalsAndCentres) {
  Chk(InPalette("Face Normals", "Mesh", "Analysis"), "Face Normals is in the palette under Mesh > Analysis");
  const double s = std::sqrt(0.5);
  bl::MB mb;
  mb.V(0, 0, 0); mb.V(1, 0, 0); mb.V(0, 1, 0);          // 0 1 2
  mb.V(0, 0, 1); mb.V(2, 0, 1); mb.V(2, 2, 1); mb.V(0, 2, 1);  // 3 4 5 6
  mb.V(0, 1, 1);                                        // 7
  mb.Tri(0, 1, 2);        // face 0 counter-clockwise from +z
  mb.Tri(0, 2, 1);        // face 1 reversed
  mb.Quad(3, 4, 5, 6);    // face 2
  mb.Tri(0, 1, 7);        // face 3 tilted: (0,0,0) (1,0,0) (0,1,1)
  Rig r("Face Normals");
  r.Feed(0, L({Value::MeshV(mb.Build())}));
  BothWays(r, "Face Normals", [&](Rig& x, const std::string& w) {
    const std::vector<Value> n = x.Items(0), c = x.Items(1);
    Chk(n.size() == 4 && c.size() == 4, w + ": one normal and one centre per face");
    if (n.size() != 4 || c.size() != 4) return;
    Chk(VecIs(n[0], 0, 0, 1) && VecIs(n[1], 0, 0, -1), w + ": counter-clockwise triangle +z, reversed -z");
    Chk(VecIs(n[2], 0, 0, 1) && PointIs(c[2], 1, 1, 1), w + ": quad normal +z, centre (1,1,1)");
    Chk(VecIs(n[3], 0, -s, s, 1e-12), w + ": tilted triangle normal (0,-s,s)");
    Chk(PointIs(c[0], 1.0 / 3, 1.0 / 3, 0) && PointIs(c[1], 1.0 / 3, 1.0 / 3, 0) && PointIs(c[3], 1.0 / 3, 1.0 / 3, 1.0 / 3), w + ": triangle centres are the average of the corners");
  });
  Rig bad("Face Normals");
  bad.Set(0, T("not a mesh"));
  bad.Solve();
  Chk(!bad.node->error.empty() && bad.Out(0).ItemCount() == 0, "Face Normals flags an input that is not a mesh");
}

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
