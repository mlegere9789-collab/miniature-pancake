// Register-row nodes (lane "ghgeom", wave 30): vector products and constructions, projection and orientation transforms, triangle centres, polyline
// measurements, knot vectors and the line-plane crossing. Every behaviour has a table with a closed-form Python oracle in
// tools/xo/family_harness/gen_ghgeom.py, run by dino8-kernel/tests/extra/fam_ghgeom_tests.cpp, never read back from this file.
// Where the public description of a component leaves a corner open, the choice made is stated in the node's description text.
#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "flow/FlowGraph.h"

namespace dino8::flow {

namespace {

PortDef In(std::string name, Kind k, Access acc = Access::Item, Value def = Value::Null()) {
  PortDef p; p.name = name; p.nick = name; p.kind = k; p.access = acc; p.def = std::move(def); return p;
}
PortDef Out(std::string name, Kind k) { PortDef p; p.name = name; p.nick = name; p.kind = k; return p; }

constexpr double kTiny = 1e-12;   // lengths at or below this have no direction
constexpr double kSlim = 1e-9;    // a sine, cosine or distance at or below this counts as zero (parallel, collinear, on the line)

double Dot(const Vector3d& a, const Vector3d& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vector3d Cross(const Vector3d& a, const Vector3d& b) { return Vector3d(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
double Len(const Vector3d& a) { return std::sqrt(Dot(a, a)); }
Vector3d Between(const Point3d& a, const Point3d& b) { return Vector3d(b.x - a.x, b.y - a.y, b.z - a.z); }
bool Fin(const Vector3d& v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }
bool FinP(const Point3d& p) { return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z); }
// The unit vector along v, or false when v is no longer than kTiny.
bool Unit(Vector3d& v) {
  const double n = Len(v);
  if (!(n > kTiny)) return false;
  v = Vector3d(v.x / n, v.y / n, v.z / n);
  return true;
}
Vector3d Plus(const Vector3d& a, const Vector3d& b) { return Vector3d(a.x + b.x, a.y + b.y, a.z + b.z); }
Vector3d Times(const Vector3d& a, double f) { return Vector3d(a.x * f, a.y * f, a.z * f); }
Point3d Shift(const Point3d& p, const Vector3d& v) { return Point3d(p.x + v.x, p.y + v.y, p.z + v.z); }

// The orthonormal frame of a plane value: x unit, normal = unit(x cross y), y = normal cross x (so a sheared plane gives its Gram-Schmidt frame).
bool Frame(const Plane& pl, Vector3d& x, Vector3d& y, Vector3d& n) {
  x = pl.x;
  n = Cross(pl.x, pl.y);
  if (!Fin(n) || !FinP(pl.origin) || !Unit(x) || !Unit(n)) return false;  // an infinite or NaN x axis makes n not finite
  y = Cross(n, x);
  return true;
}

// The vertices of a polyline value (a curve of degree 1 with at least two control points).
bool Vertices(const Value& v, std::vector<Point3d>& pts) {
  if (v.kind != Kind::Curve || !v.curve || v.curve->Degree() != 1 || v.curve->ControlPointCount() < 2) return false;
  for (int i = 0; i < v.curve->ControlPointCount(); ++i) {
    const Point3d p = v.curve->ControlPointAt(i);
    if (!FinP(p)) return false;
    pts.push_back(p);
  }
  return true;
}
// A line value: a polyline with exactly two vertices, its start and its (non-zero) direction.
bool LineOf(const Value& v, Point3d& start, Vector3d& dir) {
  std::vector<Point3d> pts;
  if (!Vertices(v, pts) || pts.size() != 2) return false;
  start = pts[0];
  dir = Between(pts[0], pts[1]);
  return Len(dir) > kTiny;
}
// Three points of a non-degenerate triangle (a corner that is not finite makes the test below false, because every comparison with NaN is false): a = B - A and b = C - A, with |a x b| above kSlim times |a||b| (the angle at A is not 0 or pi).
bool Triangle(EvalContext& c, Point3d& pa, Point3d& pb, Point3d& pc, Vector3d& a, Vector3d& b) {
  if (!c.In(0).AsPoint(pa) || !c.In(1).AsPoint(pb) || !c.In(2).AsPoint(pc)) { c.Fail("A, B and C must be points"); return false; }
  a = Between(pa, pb);
  b = Between(pa, pc);
  if (!(Len(Cross(a, b)) > kSlim * Len(a) * Len(b))) { c.Fail("A, B and C are on one line"); return false; }
  return true;
}

std::vector<PortDef> Abc() {
  return {In("A", Kind::Point, Access::Item, Value::Point(Point3d(0, 0, 0))), In("B", Kind::Point, Access::Item, Value::Point(Point3d(1, 0, 0))),
          In("C", Kind::Point, Access::Item, Value::Point(Point3d(0, 1, 0)))};
}

}  // namespace

void RegisterGhGeomFlowNodes() {
  Registry& r = Registry::Get();
  // ---- Multiply and Divide (vector by number) ----
  for (const bool div : {false, true}) {
    NodeDef d; d.name = div ? "Divide" : "Multiply"; d.nick = div ? "Div" : "Mul"; d.category = "Vector"; d.subcategory = "Vector";
    d.description = div ? "The vector divided by the factor, component by component, and the length of the result. A factor of exactly 0, a vector or factor that is not finite and a result that overflows are flagged and give no output. Unwired, the vector is (0,0,0) and the factor 1."
                        : "The vector multiplied by the factor, component by component, and the length of the result. A vector or factor that is not finite and a result that overflows are flagged and give no output. Unwired, the vector is (0,0,0) and the factor 1.";
    d.inputs = {In("Vector", Kind::Vector, Access::Item, Value::Vector(Vector3d(0, 0, 0))), In("Factor", Kind::Number, Access::Item, Value::Number(1))};
    d.outputs = {Out("Vector", Kind::Vector), Out("Length", Kind::Number)};
    d.eval = [div](EvalContext& c) {
      Vector3d v;
      double f;
      if (!c.In(0).AsVector(v) || !c.In(1).AsNumber(f)) { c.Fail("The vector and the factor must be a vector and a number"); return; }
      if (!Fin(v) || !std::isfinite(f)) { c.Fail("The vector and the factor must be finite"); return; }
      if (div && f == 0.0) { c.Fail("Cannot divide by a factor of 0"); return; }
      const Vector3d out = div ? Vector3d(v.x / f, v.y / f, v.z / f) : Times(v, f);
      if (!Fin(out)) { c.Fail("The result is too large"); return; }
      c.Out(0, Value::Vector(out));
      c.Out(1, Value::Number(Len(out)));
    };
    r.Add(d);
  }
  // ---- To Polar ----
  {
    NodeDef d; d.name = "To Polar"; d.nick = "Polar"; d.category = "Vector"; d.subcategory = "Point";
    d.description = "The spherical coordinates of a point in a plane's frame (the frame is the plane's X axis, the unit normal X cross Y, and their cross product as Y). Azimuth is the angle from the frame's X axis to the point's projection on the frame's XY plane, "
                    "counter-clockwise seen from the normal, in (-pi, pi] (0 for a point on the normal axis); Elevation is the angle of the point above that plane, in [-pi/2, pi/2]; Radius is the distance from the plane's origin. "
                    "A plane whose X is no longer than 1e-12 or whose axes are parallel, and a point or plane that is not finite, are flagged and give no output. Unwired, the plane is the world XY plane.";
    d.inputs = {In("Point", Kind::Point, Access::Item, Value::Point(Point3d(0, 0, 0))), In("Plane", Kind::Plane, Access::Item, Value::PlaneV(Plane{}))};
    d.outputs = {Out("Azimuth", Kind::Number), Out("Elevation", Kind::Number), Out("Radius", Kind::Number)};
    d.eval = [](EvalContext& c) {
      Point3d p;
      Plane pl;
      if (!c.In(0).AsPoint(p) || !c.In(1).AsPlane(pl)) { c.Fail("The input must be a point and a plane"); return; }
      Vector3d x, y, n;
      if (!FinP(p) || !Frame(pl, x, y, n)) { c.Fail("The point must be finite and the plane must have two independent finite axes"); return; }
      const Vector3d w = Between(pl.origin, p);
      const double lx = Dot(w, x), ly = Dot(w, y), lz = Dot(w, n);
      c.Out(0, Value::Number(std::atan2(ly, lx)));
      c.Out(1, Value::Number(std::atan2(lz, std::sqrt(lx * lx + ly * ly))));
      c.Out(2, Value::Number(std::sqrt(lx * lx + ly * ly + lz * lz)));
    };
    r.Add(d);
  }
  // ---- Points to Numbers ----
  {
    NodeDef d; d.name = "Points to Numbers"; d.nick = "Pt2Num"; d.category = "Vector"; d.subcategory = "Point";
    d.description = "The X, Y and Z coordinates of a list of points, as three lists of numbers in the order of the points. A list with an item that is not a finite point is flagged and gives no output.";
    d.inputs = {In("Points", Kind::Point, Access::List)};
    d.outputs = {Out("X", Kind::Number), Out("Y", Kind::Number), Out("Z", Kind::Number)};
    d.eval = [](EvalContext& c) {
      std::vector<Value> xs, ys, zs;
      for (const Value& v : c.List(0)) {
        Point3d p;
        if (!v.AsPoint(p) || !FinP(p)) { c.Fail("Every item must be a finite point"); return; }
        xs.push_back(Value::Number(p.x)); ys.push_back(Value::Number(p.y)); zs.push_back(Value::Number(p.z));
      }
      c.OutList(0, xs); c.OutList(1, ys); c.OutList(2, zs);
    };
    r.Add(d);
  }
  // ---- Numbers to Points ----
  {
    NodeDef d; d.name = "Numbers to Points"; d.nick = "Num2Pt"; d.category = "Vector"; d.subcategory = "Point";
    d.description = "Points from a list of numbers taken in groups of Size (2 or 3, default 3): a group of three is X, Y, Z and a group of two is X, Y with Z = 0. Numbers left over after the last whole group are dropped. "
                    "A Size other than 2 or 3 and a number that is not finite are flagged and give no output.";
    d.inputs = {In("Numbers", Kind::Number, Access::List), In("Size", Kind::Integer, Access::Item, Value::Integer(3))};
    d.outputs = {Out("Points", Kind::Point)};
    d.eval = [](EvalContext& c) {
      const int size = c.Int(1, 3);
      if (size != 2 && size != 3) { c.Fail("Size must be 2 or 3"); return; }
      std::vector<double> nums;
      for (const Value& v : c.List(0)) {
        double x;
        if (!v.AsNumber(x) || !std::isfinite(x)) { c.Fail("Every item must be a finite number"); return; }
        nums.push_back(x);
      }
      std::vector<Value> pts;
      for (size_t i = 0; i + size <= nums.size(); i += size) pts.push_back(Value::Point(Point3d(nums[i], nums[i + 1], size == 3 ? nums[i + 2] : 0.0)));
      c.OutList(0, pts);
    };
    r.Add(d);
  }
  // ---- Line + Pt ----
  {
    NodeDef d; d.name = "Line + Pt"; d.nick = "Ln+Pt"; d.category = "Vector"; d.subcategory = "Plane";
    d.description = "The plane through a line and a point: origin at the line's start, X along the line, Y towards the point (the part of start-to-point that is square to the line, made a unit vector). "
                    "The line is a straight curve of two control points longer than 1e-12; a point no further than 1e-9 from the line's infinite line, a line that is not such a curve and a point that is not finite are flagged and give no output.";
    d.inputs = {In("Line", Kind::Curve), In("Point", Kind::Point, Access::Item, Value::Point(Point3d::Origin + Vector3d::YAxis))};
    d.outputs = {Out("Plane", Kind::Plane)};
    d.eval = [](EvalContext& c) {
      Point3d s, p;
      Vector3d x;
      if (!LineOf(c.In(0), s, x) || !c.In(1).AsPoint(p)) { c.Fail("The input must be a line and a point"); return; }
      Unit(x);
      Vector3d w = Between(s, p);
      w = Plus(w, Times(x, -Dot(w, x)));
      Vector3d y = w;
      if (!(Len(w) > kSlim) || !Unit(y)) { c.Fail("The point is on the line"); return; }
      Plane out; out.origin = s; out.x = x; out.y = y;
      c.Out(0, Value::PlaneV(out));
    };
    r.Add(d);
  }
  // ---- Line + Line ----
  {
    NodeDef d; d.name = "Line + Line"; d.nick = "Ln+Ln"; d.category = "Vector"; d.subcategory = "Plane";
    d.description = "The plane through two lines: origin at the first line's start, X along the first line, Y along the part of the second line's direction that is square to the first (made a unit vector). "
                    "Each line is a straight curve of two control points longer than 1e-12; lines whose unit directions are within 1e-9 of parallel (the square part no longer than 1e-9), and inputs that are not such lines, are flagged and give no output.";
    d.inputs = {In("Line A", Kind::Curve), In("Line B", Kind::Curve)};
    d.outputs = {Out("Plane", Kind::Plane)};
    d.eval = [](EvalContext& c) {
      Point3d s, t;
      Vector3d x, u;
      if (!LineOf(c.In(0), s, x) || !LineOf(c.In(1), t, u)) { c.Fail("Both inputs must be lines"); return; }
      Unit(x);
      Unit(u);
      u = Plus(u, Times(x, -Dot(u, x)));
      Vector3d y = u;
      if (!(Len(u) > kSlim) || !Unit(y)) { c.Fail("The lines are parallel"); return; }
      Plane out; out.origin = s; out.x = x; out.y = y;
      c.Out(0, Value::PlaneV(out));
    };
    r.Add(d);
  }
  // ---- Project Along ----
  {
    NodeDef d; d.name = "Project Along"; d.nick = "ProjAlong"; d.category = "Transform"; d.subcategory = "Affine";
    d.description = "Moves geometry along Direction onto Plane: a point P goes to P - d * (n.(P - O)) / (n.d) where n is the plane's unit normal (X cross Y), O its origin and d the unit direction. Vectors and other geometry are transformed by the same linear map. "
                    "A direction no longer than 1e-12, a plane with parallel axes or a direction whose unit vector is within 1e-9 of square to the normal (|n.d| at most 1e-9) are flagged and give no output. Unwired, the direction is Z and the plane the world XY plane.";
    d.inputs = {In("Geometry", Kind::Any), In("Direction", Kind::Vector, Access::Item, Value::Vector(Vector3d::ZAxis)), In("Plane", Kind::Plane, Access::Item, Value::PlaneV(Plane{}))};
    d.outputs = {Out("Geometry", Kind::Any)};
    d.eval = [](EvalContext& c) {
      Vector3d dir;
      Plane pl;
      if (!c.In(1).AsVector(dir) || !c.In(2).AsPlane(pl)) { c.Fail("Direction must be a vector and Plane a plane"); return; }
      Vector3d x, y, n;
      if (!Fin(dir) || !Unit(dir) || !Frame(pl, x, y, n)) { c.Fail("The direction and the plane axes must be finite and not zero or parallel"); return; }
      const double den = Dot(n, dir);
      if (!(std::fabs(den) > kSlim)) { c.Fail("The direction runs along the plane"); return; }
      const double no = Dot(n, Vector3d(pl.origin.x, pl.origin.y, pl.origin.z));
      const double fx = dir.x / den, fy = dir.y / den, fz = dir.z / den;
      ON_Xform m = ON_Xform::IdentityTransformation;
      m.m_xform[0][0] -= fx * n.x; m.m_xform[0][1] = -fx * n.y; m.m_xform[0][2] = -fx * n.z; m.m_xform[0][3] = fx * no;
      m.m_xform[1][0] = -fy * n.x; m.m_xform[1][1] -= fy * n.y; m.m_xform[1][2] = -fy * n.z; m.m_xform[1][3] = fy * no;
      m.m_xform[2][0] = -fz * n.x; m.m_xform[2][1] = -fz * n.y; m.m_xform[2][2] -= fz * n.z; m.m_xform[2][3] = fz * no;
      c.Out(0, c.In(0).Transformed(m));
    };
    r.Add(d);
  }
  // ---- Orient Direction ----
  {
    NodeDef d; d.name = "Orient Direction"; d.nick = "OrientDir"; d.category = "Transform"; d.subcategory = "Affine";
    d.description = "Moves geometry so that the point From goes to the point To and the direction From Direction turns onto the direction To Direction by the smallest rotation, about the target point (axis = from x to, angle between 0 and pi). "
                    "Directions with a cross product no longer than 1e-12 and pointing the same way leave the orientation as it is (translation only); directions that opposite turn half a turn about the axis from x e, "
                    "where e is the world axis (X, Y or Z, first on ties) with the smallest absolute component of the From Direction. Lengths of the directions do not matter. A zero direction and values that are not finite are flagged and give no output.";
    d.inputs = {In("Geometry", Kind::Any), In("From", Kind::Point, Access::Item, Value::Point(Point3d(0, 0, 0))), In("From Direction", Kind::Vector, Access::Item, Value::Vector(Vector3d::XAxis)),
                In("To", Kind::Point, Access::Item, Value::Point(Point3d(0, 0, 0))), In("To Direction", Kind::Vector, Access::Item, Value::Vector(Vector3d::YAxis))};
    d.outputs = {Out("Geometry", Kind::Any)};
    d.eval = [](EvalContext& c) {
      Point3d from, to;
      Vector3d a, b;
      if (!c.In(1).AsPoint(from) || !c.In(2).AsVector(a) || !c.In(3).AsPoint(to) || !c.In(4).AsVector(b)) { c.Fail("The points must be points and the directions vectors"); return; }
      if (!FinP(from) || !FinP(to) || !Fin(a) || !Fin(b) || !Unit(a) || !Unit(b)) { c.Fail("The points must be finite and the directions finite and not zero"); return; }
      Vector3d axis = Cross(a, b);
      const double sine = Len(axis), cosine = Dot(a, b);
      ON_Xform m = ON_Xform::IdentityTransformation;
      if (!(sine < kTiny && cosine > 0)) {  // equal directions need no turn
        double angle = std::atan2(sine, cosine);
        if (sine < kTiny) {
          angle = 3.14159265358979323846;
          const double ax = std::fabs(a.x), ay = std::fabs(a.y), az = std::fabs(a.z);
          const Vector3d e = (ax <= ay && ax <= az) ? Vector3d::XAxis : (ay <= az ? Vector3d::YAxis : Vector3d::ZAxis);
          axis = Cross(a, e);
          Unit(axis);
        } else {
          axis = Times(axis, 1.0 / sine);
        }
        const double co = std::cos(angle), si = std::sin(angle), om = 1.0 - co;
        m.m_xform[0][0] = co + om * axis.x * axis.x; m.m_xform[0][1] = om * axis.x * axis.y - si * axis.z; m.m_xform[0][2] = om * axis.x * axis.z + si * axis.y;
        m.m_xform[1][0] = om * axis.y * axis.x + si * axis.z; m.m_xform[1][1] = co + om * axis.y * axis.y; m.m_xform[1][2] = om * axis.y * axis.z - si * axis.x;
        m.m_xform[2][0] = om * axis.z * axis.x - si * axis.y; m.m_xform[2][1] = om * axis.z * axis.y + si * axis.x; m.m_xform[2][2] = co + om * axis.z * axis.z;
      }
      m.m_xform[0][3] = to.x - (m.m_xform[0][0] * from.x + m.m_xform[0][1] * from.y + m.m_xform[0][2] * from.z);
      m.m_xform[1][3] = to.y - (m.m_xform[1][0] * from.x + m.m_xform[1][1] * from.y + m.m_xform[1][2] * from.z);
      m.m_xform[2][3] = to.z - (m.m_xform[2][0] * from.x + m.m_xform[2][1] * from.y + m.m_xform[2][2] * from.z);
      c.Out(0, c.In(0).Transformed(m));
    };
    r.Add(d);
  }
  // ---- One Over X ----
  {
    NodeDef d; d.name = "One Over X"; d.nick = "1/x"; d.category = "Maths"; d.subcategory = "Polynomials";
    d.description = "One divided by the number. A number of exactly 0, a number that is not finite and a result that overflows are flagged and give no output. Unwired, the number is 1.";
    d.inputs = {In("Value", Kind::Number, Access::Item, Value::Number(1))};
    d.outputs = {Out("Result", Kind::Number)};
    d.eval = [](EvalContext& c) {
      double x;
      if (!c.In(0).AsNumber(x) || !std::isfinite(x) || x == 0.0) { c.Fail("The value must be a finite number other than 0"); return; }
      const double y = 1.0 / x;
      if (!std::isfinite(y)) { c.Fail("The result is too large"); return; }
      c.Out(0, Value::Number(y));
    };
    r.Add(d);
  }
  // ---- Circumcentre ----
  {
    NodeDef d; d.name = "Circumcentre"; d.nick = "Circum"; d.category = "Maths"; d.subcategory = "Trig";
    d.description = "The centre and radius of the circle through the triangle A, B, C (in the triangle's own plane in space). Points on one line (the sine of the angle at A at most 1e-9) and values that are not finite points are flagged and give no output. Unwired, A, B, C are (0,0,0), (1,0,0), (0,1,0).";
    d.inputs = Abc();
    d.outputs = {Out("Centre", Kind::Point), Out("Radius", Kind::Number)};
    d.eval = [](EvalContext& c) {
      Point3d pa, pb, pc;
      Vector3d a, b;
      if (!Triangle(c, pa, pb, pc, a, b)) return;
      const Vector3d n = Cross(a, b);
      const double nn = Dot(n, n);
      const Vector3d num = Cross(Plus(Times(b, Dot(a, a)), Times(a, -Dot(b, b))), n);
      c.Out(0, Value::Point(Shift(pa, Times(num, 1.0 / (2.0 * nn)))));
      c.Out(1, Value::Number(Len(a) * Len(b) * Len(Between(pb, pc)) / (2.0 * std::sqrt(nn))));
    };
    r.Add(d);
  }
  // ---- Incentre ----
  {
    NodeDef d; d.name = "Incentre"; d.nick = "Incen"; d.category = "Maths"; d.subcategory = "Trig";
    d.description = "The centre and radius of the circle inside the triangle A, B, C touching all three sides: the centre is the average of the corners weighted by the lengths of the opposite sides, the radius is twice the area over the perimeter. "
                    "Points on one line (the sine of the angle at A at most 1e-9) and values that are not finite points are flagged and give no output. Unwired, A, B, C are (0,0,0), (1,0,0), (0,1,0).";
    d.inputs = Abc();
    d.outputs = {Out("Centre", Kind::Point), Out("Radius", Kind::Number)};
    d.eval = [](EvalContext& c) {
      Point3d pa, pb, pc;
      Vector3d a, b;
      if (!Triangle(c, pa, pb, pc, a, b)) return;
      const double la = Len(Between(pb, pc)), lb = Len(b), lc = Len(a), sum = la + lb + lc;
      c.Out(0, Value::Point(Point3d((la * pa.x + lb * pb.x + lc * pc.x) / sum, (la * pa.y + lb * pb.y + lc * pc.y) / sum, (la * pa.z + lb * pb.z + lc * pc.z) / sum)));
      c.Out(1, Value::Number(Len(Cross(a, b)) / sum));
    };
    r.Add(d);
  }
  // ---- Orthocentre ----
  {
    NodeDef d; d.name = "Orthocentre"; d.nick = "Ortho"; d.category = "Maths"; d.subcategory = "Trig";
    d.description = "The point where the three altitudes of the triangle A, B, C meet (the triangle's own plane in space): the sum of the corners minus twice the circumcentre. Points on one line (the sine of the angle at A at most 1e-9) and values that are not finite points are flagged and give no output. "
                    "Unwired, A, B, C are (0,0,0), (1,0,0), (0,1,0).";
    d.inputs = Abc();
    d.outputs = {Out("Orthocentre", Kind::Point)};
    d.eval = [](EvalContext& c) {
      Point3d pa, pb, pc;
      Vector3d a, b;
      if (!Triangle(c, pa, pb, pc, a, b)) return;
      const Vector3d n = Cross(a, b);
      const Vector3d num = Cross(Plus(Times(b, Dot(a, a)), Times(a, -Dot(b, b))), n);
      const Vector3d o = Times(num, 1.0 / (2.0 * Dot(n, n)));  // circumcentre minus A
      c.Out(0, Value::Point(Point3d(pb.x + pc.x - pa.x - 2.0 * o.x, pb.y + pc.y - pa.y - 2.0 * o.y, pb.z + pc.z - pa.z - 2.0 * o.z)));
    };
    r.Add(d);
  }
  // ---- Centroid ----
  {
    NodeDef d; d.name = "Centroid"; d.nick = "Cen"; d.category = "Maths"; d.subcategory = "Trig";
    d.description = "The centroid of the triangle A, B, C: the average of the three corners (also for corners on one line). Values that are not finite points are flagged and give no output. Unwired, A, B, C are (0,0,0), (1,0,0), (0,1,0).";
    d.inputs = Abc();
    d.outputs = {Out("Centroid", Kind::Point)};
    d.eval = [](EvalContext& c) {
      Point3d pa, pb, pc;
      if (!c.In(0).AsPoint(pa) || !c.In(1).AsPoint(pb) || !c.In(2).AsPoint(pc) || !FinP(pa) || !FinP(pb) || !FinP(pc)) { c.Fail("A, B and C must be finite points"); return; }
      c.Out(0, Value::Point(Point3d((pa.x + pb.x + pc.x) / 3.0, (pa.y + pb.y + pc.y) / 3.0, (pa.z + pb.z + pc.z) / 3.0)));
    };
    r.Add(d);
  }
  // ---- Segment Lengths ----
  {
    NodeDef d; d.name = "Segment Lengths"; d.nick = "SegLen"; d.category = "Curve"; d.subcategory = "Analysis";
    d.description = "The lengths of the segments of a polyline (a curve of degree 1), in order, with the shortest and the longest. A curve that is not a polyline and a polyline with a vertex that is not finite are flagged and give no output.";
    d.inputs = {In("Curve", Kind::Curve)};
    d.outputs = {Out("Lengths", Kind::Number), Out("Shortest", Kind::Number), Out("Longest", Kind::Number)};
    d.eval = [](EvalContext& c) {
      std::vector<Point3d> pts;
      if (!Vertices(c.In(0), pts)) { c.Fail("The input must be a polyline"); return; }
      std::vector<double> ls;
      for (size_t i = 0; i + 1 < pts.size(); ++i) ls.push_back(Len(Between(pts[i], pts[i + 1])));
      std::vector<Value> lens;
      for (const double l : ls) lens.push_back(Value::Number(l));
      c.OutList(0, lens);
      c.Out(1, Value::Number(*std::min_element(ls.begin(), ls.end())));
      c.Out(2, Value::Number(*std::max_element(ls.begin(), ls.end())));
    };
    r.Add(d);
  }
  // ---- Polygon Center ----
  {
    NodeDef d; d.name = "Polygon Center"; d.nick = "PolyCen"; d.category = "Curve"; d.subcategory = "Analysis";
    d.description = "Three centres of a closed planar polyline (first and last vertex within 1e-12, at least three different corners): the average of the corners, the average of the edge midpoints weighted by the edge lengths, and the centre of the enclosed area. "
                    "An open polyline, one with area no larger than 1e-12, and a curve that is not a polyline are flagged and give no output. The area centre assumes the polyline lies in one plane.";
    d.inputs = {In("Polyline", Kind::Curve)};
    d.outputs = {Out("Vertex centre", Kind::Point), Out("Edge centre", Kind::Point), Out("Area centre", Kind::Point)};
    d.eval = [](EvalContext& c) {
      std::vector<Point3d> pts;
      if (!Vertices(c.In(0), pts)) { c.Fail("The input must be a polyline"); return; }
      if (!(Len(Between(pts.front(), pts.back())) <= kTiny)) { c.Fail("The polyline must be closed"); return; }
      pts.pop_back();
      const size_t n = pts.size();
      const Point3d o = pts.front();
      struct Triangle3 { Vector3d cross, centre; };
      std::vector<Triangle3> tris;
      Vector3d vs(0, 0, 0), es(0, 0, 0), normal(0, 0, 0);
      double total = 0;
      for (size_t i = 0; i < n; ++i) {
        const Point3d& p = pts[i];
        const Point3d& q = pts[(i + 1) % n];
        vs = Plus(vs, Vector3d(p.x, p.y, p.z));
        const double l = Len(Between(p, q));
        es = Plus(es, Vector3d(l * (p.x + q.x) / 2.0, l * (p.y + q.y) / 2.0, l * (p.z + q.z) / 2.0));
        total += l;
        const Vector3d cr = Cross(Between(o, p), Between(o, q));
        normal = Plus(normal, cr);
        tris.push_back({cr, Vector3d((o.x + p.x + q.x) / 3.0, (o.y + p.y + q.y) / 3.0, (o.z + p.z + q.z) / 3.0)});
      }
      Vector3d unit = normal;
      if (!(Len(normal) / 2.0 > kTiny) || !Unit(unit)) { c.Fail("The polyline has no area"); return; }
      Vector3d as(0, 0, 0);
      double area = 0;
      for (const Triangle3& t : tris) {
        const double w = Dot(t.cross, unit);  // twice the area; the factor cancels in the centre
        as = Plus(as, Times(t.centre, w));
        area += w;
      }
      c.Out(0, Value::Point(Point3d(vs.x / n, vs.y / n, vs.z / n)));
      c.Out(1, Value::Point(Point3d(es.x / total, es.y / total, es.z / total)));
      c.Out(2, Value::Point(Point3d(as.x / area, as.y / area, as.z / area)));
    };
    r.Add(d);
  }
  // ---- Curve Middle ----
  {
    NodeDef d; d.name = "Curve Middle"; d.nick = "Mid"; d.category = "Curve"; d.subcategory = "Analysis";
    d.description = "The point half way along a polyline (a curve of degree 1) measured along its length, and the total length. A polyline of total length no larger than 1e-12 and a curve that is not a polyline are flagged and give no output.";
    d.inputs = {In("Curve", Kind::Curve)};
    d.outputs = {Out("Middle", Kind::Point), Out("Length", Kind::Number)};
    d.eval = [](EvalContext& c) {
      std::vector<Point3d> pts;
      if (!Vertices(c.In(0), pts)) { c.Fail("The input must be a polyline"); return; }
      std::vector<double> len;
      double total = 0;
      for (size_t i = 0; i + 1 < pts.size(); ++i) { len.push_back(Len(Between(pts[i], pts[i + 1]))); total += len.back(); }
      if (!(total > kTiny)) { c.Fail("The polyline has no length"); return; }
      const double half = total / 2.0;
      double before = 0;
      size_t i = 0;
      while (before + len[i] < half) { before += len[i]; ++i; }
      const double t = (half - before) / len[i];
      c.Out(0, Value::Point(Point3d(pts[i].x + t * (pts[i + 1].x - pts[i].x), pts[i].y + t * (pts[i + 1].y - pts[i].y), pts[i].z + t * (pts[i + 1].z - pts[i].z))));
      c.Out(1, Value::Number(total));
    };
    r.Add(d);
  }
  // ---- Knot Vector ----
  {
    NodeDef d; d.name = "Knot Vector"; d.nick = "Knots"; d.category = "Curve"; d.subcategory = "Spline";
    d.description = "The clamped uniform knot vector of a curve of the given Degree (default 3) with Count control points (default 4): Degree + 1 zeros, the whole numbers 1 to Count - Degree - 1, then Degree + 1 copies of Count - Degree "
                    "(Count + Degree + 1 numbers in all). A Degree below 1 and a Count not above the Degree are flagged and give no output.";
    d.inputs = {In("Degree", Kind::Integer, Access::Item, Value::Integer(3)), In("Count", Kind::Integer, Access::Item, Value::Integer(4))};
    d.outputs = {Out("Knots", Kind::Number)};
    d.eval = [](EvalContext& c) {
      const int degree = c.Int(0, 3), count = c.Int(1, 4);
      if (degree < 1 || count <= degree) { c.Fail("Degree must be at least 1 and Count above the Degree"); return; }
      std::vector<Value> knots;
      for (int i = 0; i < count + degree + 1; ++i) {
        const int k = i <= degree ? 0 : (i >= count ? count - degree : i - degree);
        knots.push_back(Value::Number(static_cast<double>(k)));
      }
      c.OutList(0, knots);
    };
    r.Add(d);
  }
  // ---- Line | Plane ----
  {
    NodeDef d; d.name = "Line | Plane"; d.nick = "LxPl"; d.category = "Intersect"; d.subcategory = "Mathematical";
    d.description = "Where the infinite line through a line's start and end meets a plane: the point, and the parameter t on the line (0 at the start, 1 at the end, outside 0 to 1 beyond the ends). "
                    "A line whose unit direction has |n.d| of at most 1e-9 with the plane's unit normal n (parallel to the plane), a line that is not a straight curve of two control points longer than 1e-12 and a plane with parallel axes are flagged and give no output. Unwired, the plane is the world XY plane.";
    d.inputs = {In("Line", Kind::Curve), In("Plane", Kind::Plane, Access::Item, Value::PlaneV(Plane{}))};
    d.outputs = {Out("Point", Kind::Point), Out("Parameter", Kind::Number)};
    d.eval = [](EvalContext& c) {
      Point3d s;
      Vector3d dir;
      Plane pl;
      if (!LineOf(c.In(0), s, dir) || !c.In(1).AsPlane(pl)) { c.Fail("The input must be a line and a plane"); return; }
      Vector3d x, y, n, u = dir;
      if (!Frame(pl, x, y, n)) { c.Fail("The plane must have two independent finite axes"); return; }
      Unit(u);
      if (!(std::fabs(Dot(n, u)) > kSlim)) { c.Fail("The line runs along the plane"); return; }
      const double t = Dot(n, Between(s, pl.origin)) / Dot(n, dir);
      c.Out(0, Value::Point(Shift(s, Times(dir, t))));
      c.Out(1, Value::Number(t));
    };
    r.Add(d);
  }
}

}  // namespace dino8::flow
