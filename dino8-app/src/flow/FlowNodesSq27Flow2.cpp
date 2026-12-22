// Register-row nodes (squad "flow", wave 27, second file): the Dynamo-style vector, point, circle, arc, curve, surface and sphere components Vector.Add, Vector.Subtract, Vector.Cross,
// Vector.Normalize, Vector.ZAxis, Vector.ByTwoPoints, Point.X, Point.Y, Point.Z, Point.Origin, Plane.YZ, Circle.ByCenterPointRadius, Circle.ByThreePoints, Arc.ByThreePoints,
// Curve.EndPoint, Curve.TangentAtParameter, Surface.PointAtParameter, Sphere.ByCenterPointRadius, Point.PruneDuplicates, Geometry.Translate and Geometry.Mirror.
// Every behaviour has a headless oracle in dino8-kernel/tests/extra/sq27_flow_*.cpp (a closed form, a hand-worked frame or a separate re-derivation written in the test), never read back from this
// file. Where a description leaves a corner open, the choice made is stated in the node's description text.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "flow/FlowGraph.h"

namespace dino8::flow {

namespace {

PortDef In(std::string name, Kind k, Access acc = Access::Item, Value def = Value::Null(), bool optional = false) {
  PortDef p; p.name = name; p.nick = name; p.kind = k; p.access = acc; p.def = std::move(def); p.optional = optional; return p;
}
PortDef Out(std::string name, Kind k) { PortDef p; p.name = name; p.nick = name; p.kind = k; return p; }

bool FiniteXyz(double x, double y, double z) { return std::isfinite(x) && std::isfinite(y) && std::isfinite(z); }
// A vector or a point value with finite parts (a point is the vector from the origin to it); anything else (text, a number, geometry) is refused.
bool XyzIn(const EvalContext& c, int i, Vector3d& out) {
  const Value& v = c.In(i);
  if (v.kind != Kind::Vector && v.kind != Kind::Point) return false;
  out = Vector3d(v.point.x, v.point.y, v.point.z);
  return FiniteXyz(out.x, out.y, out.z);
}
bool PtIn(const EvalContext& c, int i, Point3d& out) {
  Vector3d v;
  if (!XyzIn(c, i, v)) return false;
  out = Point3d(v.x, v.y, v.z);
  return true;
}
double Dot3(const Vector3d& a, const Vector3d& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vector3d Cross3(const Vector3d& a, const Vector3d& b) { return Vector3d(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
double Len3(const Vector3d& a) { return std::sqrt(Dot3(a, a)); }

// A two-vector node: Vector.Add, Vector.Subtract and Vector.Cross differ only in the combination.
void AddVectorPair(Registry& r, const char* name, const char* nick, const char* description, Vector3d (*op)(const Vector3d&, const Vector3d&)) {
  NodeDef d; d.name = name; d.nick = nick; d.category = "Vector"; d.subcategory = "Vector";
  d.description = description;
  d.inputs = {In("A", Kind::Vector, Access::Item, Value::Vector(Vector3d(0, 0, 0))), In("B", Kind::Vector, Access::Item, Value::Vector(Vector3d(0, 0, 0)))};
  d.outputs = {Out("Vector", Kind::Vector)};
  d.eval = [op](EvalContext& c) {
    Vector3d a, b;
    if (!XyzIn(c, 0, a) || !XyzIn(c, 1, b)) { c.Fail("A and B must be vectors with finite parts"); return; }
    c.Out(0, Value::Vector(op(a, b)));
  };
  r.Add(d);
}

// The circle through three points (the circumcircle) of the triangle p1 p2 p3: centre, radius and the unit normal n of (p2 - p1) x (p3 - p1); false for points that coincide or lie on one line.
bool Circumcircle(const Point3d& p1, const Point3d& p2, const Point3d& p3, Point3d& centre, double& radius, Vector3d& normal) {
  const Vector3d a = p2 - p1, b = p3 - p1;
  const Vector3d n = Cross3(a, b);
  const double la = Len3(a), lb = Len3(b), ln = Len3(n);
  if (!(la > 0) || !(lb > 0) || !(ln > 1e-9 * la * lb)) return false;
  // centre = p1 + ((|a|^2 b - |b|^2 a) x n) / (2 |n|^2), radius = |a| |b| |a - b| / (2 |n|)
  const Vector3d w = Cross3(b * Dot3(a, a) - a * Dot3(b, b), n);
  const Vector3d off = w / (2.0 * Dot3(n, n));
  centre = p1 + off;
  radius = la * lb * Len3(a - b) / (2.0 * ln);
  normal = n / ln;
  return std::isfinite(radius) && radius > 0;
}

}  // namespace

void RegisterSq27FlowNodes2() {
  Registry& r = Registry::Get();
  AddVectorPair(r, "Vector.Add", "V+V", "The sum of two vectors, part by part: (A.x + B.x, A.y + B.y, A.z + B.z). A or B that is not a vector (a point counts as the vector from the origin to it) or has a part that is not finite is flagged and gives no output.",
                [](const Vector3d& a, const Vector3d& b) { return Vector3d(a.x + b.x, a.y + b.y, a.z + b.z); });
  AddVectorPair(r, "Vector.Subtract", "V-V", "The difference of two vectors, part by part: (A.x - B.x, A.y - B.y, A.z - B.z). A or B that is not a vector (a point counts as the vector from the origin to it) or has a part that is not finite is flagged and gives no output.",
                [](const Vector3d& a, const Vector3d& b) { return Vector3d(a.x - b.x, a.y - b.y, a.z - b.z); });
  AddVectorPair(r, "Vector.Cross", "VxV", "The cross product A x B = (A.y B.z - A.z B.y, A.z B.x - A.x B.z, A.x B.y - A.y B.x): it is at right angles to both, its length is |A| |B| sin(angle), and X x Y = Z. "
                "A or B that is not a vector (a point counts as the vector from the origin to it) or has a part that is not finite is flagged and gives no output.",
                [](const Vector3d& a, const Vector3d& b) { return Cross3(a, b); });
  {
    NodeDef d; d.name = "Vector.Normalize"; d.nick = "Unit"; d.category = "Vector"; d.subcategory = "Vector";
    d.description = "The vector scaled to length 1 in the same direction (also for vectors with parts as small as 1e-200 or as large as 1e200). A vector of length 0 has no direction, and a value that is not a vector or has a part that is not finite is flagged and gives no output.";
    d.inputs = {In("Vector", Kind::Vector, Access::Item, Value::Vector(Vector3d(0, 0, 1)))};
    d.outputs = {Out("Vector", Kind::Vector)};
    d.eval = [](EvalContext& c) {
      Vector3d v;
      if (!XyzIn(c, 0, v)) { c.Fail("The input must be a vector with finite parts"); return; }
      const double big = std::max({std::fabs(v.x), std::fabs(v.y), std::fabs(v.z)});  // scaled first so a very small or very large vector keeps its direction
      if (!(big > 0)) { c.Fail("A vector of length 0 has no direction"); return; }
      const Vector3d w = v / big;
      c.Out(0, Value::Vector(w / Len3(w)));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Vector.ZAxis"; d.nick = "ZAxis"; d.category = "Vector"; d.subcategory = "Vector";
    d.description = "The unit vector along the world Z axis, (0, 0, 1).";
    d.outputs = {Out("Vector", Kind::Vector)};
    d.eval = [](EvalContext& c) { c.Out(0, Value::Vector(Vector3d(0, 0, 1))); };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Vector.ByTwoPoints"; d.nick = "VecPts"; d.category = "Vector"; d.subcategory = "Vector";
    d.description = "The vector from Start to End: End - Start, part by part (a vector counts as the point at its tip). A value that is not a point or has a part that is not finite is flagged and gives no output.";
    d.inputs = {In("Start", Kind::Point, Access::Item, Value::Point(Point3d(0, 0, 0))), In("End", Kind::Point, Access::Item, Value::Point(Point3d(0, 0, 0)))};
    d.outputs = {Out("Vector", Kind::Vector)};
    d.eval = [](EvalContext& c) {
      Point3d a, b;
      if (!PtIn(c, 0, a) || !PtIn(c, 1, b)) { c.Fail("Start and End must be points with finite parts"); return; }
      c.Out(0, Value::Vector(Vector3d(b.x - a.x, b.y - a.y, b.z - a.z)));
    };
    r.Add(d);
  }
  {
    static const char* const axis[3] = {"X", "Y", "Z"};
    for (int k = 0; k < 3; ++k) {
      NodeDef d; d.name = std::string("Point.") + axis[k]; d.nick = std::string("Pt") + axis[k]; d.category = "Vector"; d.subcategory = "Point";
      d.description = std::string("The ") + axis[k] + " coordinate of a point (a vector counts as the point at its tip). A value that is not a point, or has a part that is not finite, is flagged and gives no output.";
      d.inputs = {In("Point", Kind::Point, Access::Item, Value::Point(Point3d(0, 0, 0)))};
      d.outputs = {Out(axis[k], Kind::Number)};
      d.eval = [k](EvalContext& c) {
        Point3d p;
        if (!PtIn(c, 0, p)) { c.Fail("The input must be a point with finite parts"); return; }
        c.Out(0, Value::Number(k == 0 ? p.x : k == 1 ? p.y : p.z));
      };
      r.Add(d);
    }
  }
  {
    NodeDef d; d.name = "Point.Origin"; d.nick = "Origin"; d.category = "Vector"; d.subcategory = "Point";
    d.description = "The origin of the world, the point (0, 0, 0).";
    d.outputs = {Out("Point", Kind::Point)};
    d.eval = [](EvalContext& c) { c.Out(0, Value::Point(Point3d(0, 0, 0))); };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Plane.YZ"; d.nick = "PlYZ"; d.category = "Vector"; d.subcategory = "Plane";
    d.description = "The world YZ plane: origin (0, 0, 0), X axis along world Y, Y axis along world Z, so the normal X x Y points along world X.";
    d.outputs = {Out("Plane", Kind::Plane)};
    d.eval = [](EvalContext& c) {
      Plane p;
      p.origin = Point3d(0, 0, 0);
      p.x = Vector3d(0, 1, 0);
      p.y = Vector3d(0, 0, 1);
      c.Out(0, Value::PlaneV(p));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Circle.ByCenterPointRadius"; d.nick = "CirCR"; d.category = "Curve"; d.subcategory = "Primitive";
    d.description = "The circle with the given centre and radius in the plane through the centre parallel to the world XY plane, counter-clockwise seen from +Z, starting at the point (centre.x + radius, centre.y, centre.z). "
                    "A radius that is 0 or less or not finite, and a centre that is not a point with finite parts, are flagged and give no circle.";
    d.inputs = {In("Center", Kind::Point, Access::Item, Value::Point(Point3d(0, 0, 0))), In("Radius", Kind::Number, Access::Item, Value::Number(1))};
    d.outputs = {Out("Circle", Kind::Curve)};
    d.eval = [](EvalContext& c) {
      Point3d p;
      double rad = 0;
      if (!PtIn(c, 0, p)) { c.Fail("Center must be a point with finite parts"); return; }
      if (!c.In(1).AsNumber(rad) || !std::isfinite(rad) || !(rad > 0)) { c.Fail("Radius must be a finite number above 0"); return; }
      Plane pl;
      pl.origin = p;
      ON_NurbsCurve nc;
      ON_Circle(pl.ToON(), rad).GetNurbForm(nc);
      kernel::NurbsCurve k;
      k.raw() = nc;
      c.Out(0, Value::Curve(std::move(k)));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Circle.ByThreePoints"; d.nick = "Cir3"; d.category = "Curve"; d.subcategory = "Primitive";
    d.description = "The one circle through three points. It starts at the first point and runs through the second to the third, counter-clockwise seen from the tip of (P2 - P1) x (P3 - P1), and closes at the first point. "
                    "Points that coincide, points on one straight line (the sine of the angle at the first point below 1e-9) and a value that is not a point with finite parts are flagged and give no circle.";
    d.inputs = {In("Point 1", Kind::Point, Access::Item, Value::Point(Point3d(0, 0, 0))), In("Point 2", Kind::Point, Access::Item, Value::Point(Point3d(1, 0, 0))), In("Point 3", Kind::Point, Access::Item, Value::Point(Point3d(0, 1, 0)))};
    d.outputs = {Out("Circle", Kind::Curve)};
    d.eval = [](EvalContext& c) {
      Point3d p[3];
      for (int i = 0; i < 3; ++i) if (!PtIn(c, i, p[i])) { c.Fail("All three inputs must be points with finite parts"); return; }
      Point3d centre;
      double rad = 0;
      Vector3d n;
      if (!Circumcircle(p[0], p[1], p[2], centre, rad, n)) { c.Fail("The three points coincide or lie on one line"); return; }
      Plane pl;
      pl.origin = centre;
      pl.x = (p[0] - centre) / rad;
      pl.y = Cross3(n, pl.x);
      ON_NurbsCurve nc;
      ON_Circle(pl.ToON(), rad).GetNurbForm(nc);
      kernel::NurbsCurve k;
      k.raw() = nc;
      c.Out(0, Value::Curve(std::move(k)));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Arc.ByThreePoints"; d.nick = "Arc3"; d.category = "Curve"; d.subcategory = "Primitive";
    d.description = "The arc that starts at the first point, passes through the second and ends at the third (on the circle through the three points; it may be longer than half a circle). "
                    "Points that coincide, points on one straight line (the sine of the angle at the first point below 1e-9) and a value that is not a point with finite parts are flagged and give no arc.";
    d.inputs = {In("Start", Kind::Point, Access::Item, Value::Point(Point3d(1, 0, 0))), In("Middle", Kind::Point, Access::Item, Value::Point(Point3d(0, 1, 0))), In("End", Kind::Point, Access::Item, Value::Point(Point3d(-1, 0, 0)))};
    d.outputs = {Out("Arc", Kind::Curve)};
    d.eval = [](EvalContext& c) {
      Point3d p[3];
      for (int i = 0; i < 3; ++i) if (!PtIn(c, i, p[i])) { c.Fail("All three inputs must be points with finite parts"); return; }
      Point3d centre;
      double rad = 0;
      Vector3d n;
      if (!Circumcircle(p[0], p[1], p[2], centre, rad, n)) { c.Fail("The three points coincide or lie on one line"); return; }
      Plane pl;
      pl.origin = centre;
      pl.x = (p[0] - centre) / rad;
      pl.y = Cross3(n, pl.x);
      // The three points run counter-clockwise about n, so the end point sits at an angle in (0, 2 pi) from the start.
      const Vector3d e = p[2] - centre;
      double sweep = std::atan2(Dot3(e, pl.y), Dot3(e, pl.x));
      if (sweep <= 0) sweep += 2.0 * 3.14159265358979323846;
      ON_NurbsCurve nc;
      ON_Arc(ON_Circle(pl.ToON(), rad), ON_Interval(0.0, sweep)).GetNurbForm(nc);
      kernel::NurbsCurve k;
      k.raw() = nc;
      c.Out(0, Value::Curve(std::move(k)));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Curve.EndPoint"; d.nick = "CrvEnd"; d.category = "Curve"; d.subcategory = "Analysis";
    d.description = "The point at the end of a curve (its last parameter). A closed curve ends where it starts. Something that is not a curve is flagged and gives no output.";
    d.inputs = {In("Curve", Kind::Curve)};
    d.outputs = {Out("Point", Kind::Point)};
    d.eval = [](EvalContext& c) {
      if (!c.In(0).curve) { c.Fail("Curve.EndPoint needs a curve"); return; }
      c.Out(0, Value::Point(c.In(0).curve->raw().PointAtEnd()));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Curve.TangentAtParameter"; d.nick = "CrvTan"; d.category = "Curve"; d.subcategory = "Analysis";
    d.description = "The unit tangent of a curve, pointing the way the curve runs, at a parameter from 0 (start) to 1 (end) spread evenly over the curve's own parameter domain (not over its length). "
                    "A parameter outside 0 to 1 or not finite, something that is not a curve, and a place where the curve has no direction (zero speed) are flagged and give no output.";
    d.inputs = {In("Curve", Kind::Curve), In("Parameter", Kind::Number, Access::Item, Value::Number(0))};
    d.outputs = {Out("Tangent", Kind::Vector)};
    d.eval = [](EvalContext& c) {
      if (!c.In(0).curve) { c.Fail("Curve.TangentAtParameter needs a curve"); return; }
      double t = 0;
      if (!c.In(1).AsNumber(t) || !(t >= 0 && t <= 1)) { c.Fail("Parameter must be a number from 0 to 1"); return; }
      const ON_NurbsCurve& nc = c.In(0).curve->raw();
      ON_3dVector v = nc.TangentAt(nc.Domain().ParameterAt(t));
      if (!v.Unitize()) { c.Fail("The curve has no direction at that parameter"); return; }
      c.Out(0, Value::Vector(Vector3d(v.x, v.y, v.z)));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Surface.PointAtParameter"; d.nick = "SrfPt"; d.category = "Surface"; d.subcategory = "Analysis";
    d.description = "The point of a surface at U and V from 0 to 1, each spread evenly over the surface's own parameter domain in that direction ((0, 0) is the corner at the start of both domains, (1, 1) the far corner). "
                    "A U or V outside 0 to 1 or not finite, and something that is not a surface, are flagged and give no output.";
    d.inputs = {In("Surface", Kind::Surface), In("U", Kind::Number, Access::Item, Value::Number(0)), In("V", Kind::Number, Access::Item, Value::Number(0))};
    d.outputs = {Out("Point", Kind::Point)};
    d.eval = [](EvalContext& c) {
      if (!c.In(0).surface) { c.Fail("Surface.PointAtParameter needs a surface"); return; }
      double u = 0, v = 0;
      if (!c.In(1).AsNumber(u) || !c.In(2).AsNumber(v) || !(u >= 0 && u <= 1) || !(v >= 0 && v <= 1)) { c.Fail("U and V must be numbers from 0 to 1"); return; }
      const kernel::NurbsSurface& s = *c.In(0).surface;
      const kernel::Interval du = s.Domain(0), dv = s.Domain(1);
      c.Out(0, Value::Point(s.PointAt(du.min + (du.max - du.min) * u, dv.min + (dv.max - dv.min) * v)));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Sphere.ByCenterPointRadius"; d.nick = "SphCR"; d.category = "Surface"; d.subcategory = "Primitive";
    d.description = "The solid sphere with the given centre and radius. A radius that is 0 or less or not finite, and a centre that is not a point with finite parts, are flagged and give no sphere.";
    d.inputs = {In("Center", Kind::Point, Access::Item, Value::Point(Point3d(0, 0, 0))), In("Radius", Kind::Number, Access::Item, Value::Number(1))};
    d.outputs = {Out("Sphere", Kind::Brep)};
    d.eval = [](EvalContext& c) {
      Point3d p;
      double rad = 0;
      if (!PtIn(c, 0, p)) { c.Fail("Center must be a point with finite parts"); return; }
      if (!c.In(1).AsNumber(rad) || !std::isfinite(rad) || !(rad > 0)) { c.Fail("Radius must be a finite number above 0"); return; }
      c.Out(0, Value::BrepV(kernel::Brep::Sphere(p, rad)));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Point.PruneDuplicates"; d.nick = "Prune"; d.category = "Vector"; d.subcategory = "Point";
    d.description = "Removes duplicate points from a list. The points are visited in order and a point is dropped when it lies within Tolerance (inclusive) of a point that was already kept; "
                    "the kept points keep their order. A dropped point is not kept, so it hides nothing: every point is compared with the kept points only (A, B, C in a row, 0.8 apart with Tolerance 1, keeps A and C). "
                    "A value in the list that is not a point with finite parts, and a Tolerance that is negative or not finite, are flagged and give no output.";
    d.inputs = {In("Points", Kind::Point, Access::List), In("Tolerance", Kind::Number, Access::Item, Value::Number(0.001))};
    d.outputs = {Out("Points", Kind::Point)};
    d.eval = [](EvalContext& c) {
      double tol = 0;
      if (!c.In(1).AsNumber(tol) || !std::isfinite(tol) || tol < 0) { c.Fail("Tolerance must be a finite number, 0 or more"); return; }
      std::vector<Point3d> kept;
      for (const Value& v : c.List(0)) {
        if (v.kind != Kind::Point || !FiniteXyz(v.point.x, v.point.y, v.point.z)) { c.Fail("Every item must be a point with finite parts"); return; }
        bool dup = false;
        for (const Point3d& k : kept) if (k.DistanceTo(v.point) <= tol) { dup = true; break; }
        if (!dup) kept.push_back(v.point);
      }
      std::vector<Value> out;
      for (const Point3d& k : kept) out.push_back(Value::Point(k));
      c.OutList(0, out);
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Geometry.Translate"; d.nick = "GeoMove"; d.category = "Transform"; d.subcategory = "Euclidean";
    d.description = "Moves geometry by a vector: every point of a point, plane, curve, surface, solid or mesh is moved by Vector (its length is the distance), nothing else changes. "
                    "A vector has no position and comes out as it went in. Text, numbers and nothing at all as Geometry, and a Vector that is not a vector with finite parts, are flagged and give no output.";
    d.inputs = {In("Geometry", Kind::Any), In("Vector", Kind::Vector, Access::Item, Value::Vector(Vector3d(0, 0, 0)))};
    d.outputs = {Out("Geometry", Kind::Any)};
    d.eval = [](EvalContext& c) {
      Vector3d v;
      if (!c.In(0).IsGeometry()) { c.Fail("Geometry must be a point, vector, plane, curve, surface, solid or mesh"); return; }
      if (!XyzIn(c, 1, v)) { c.Fail("Vector must be a vector with finite parts"); return; }
      c.Out(0, c.In(0).Transformed(ON_Xform::TranslationTransformation(v)));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Geometry.Mirror"; d.nick = "GeoMirror"; d.category = "Transform"; d.subcategory = "Euclidean";
    d.description = "Reflects geometry across a plane: a point p goes to p - 2 ((p - origin) . n) n with n the unit normal of the plane (X x Y). Points, planes, curves, surfaces, solids and meshes are reflected, "
                    "a vector is reflected as a direction (its part along the normal is reversed). Text, numbers and nothing at all as Geometry, and a Plane that is not a plane or whose axes do not span a plane, are flagged and give no output.";
    d.inputs = {In("Geometry", Kind::Any), In("Plane", Kind::Plane, Access::Item, Value::PlaneV(Plane{}))};
    d.outputs = {Out("Geometry", Kind::Any)};
    d.eval = [](EvalContext& c) {
      if (!c.In(0).IsGeometry()) { c.Fail("Geometry must be a point, vector, plane, curve, surface, solid or mesh"); return; }
      if (c.In(1).kind != Kind::Plane) { c.Fail("Plane must be a plane"); return; }
      const Plane pl = c.In(1).plane;
      Vector3d n = pl.Normal();
      if (!n.Unitize() || !FiniteXyz(pl.origin.x, pl.origin.y, pl.origin.z)) { c.Fail("The plane has no normal"); return; }
      ON_Xform x;
      x.Mirror(pl.origin, n);
      c.Out(0, c.In(0).Transformed(x));
    };
    r.Add(d);
  }
}

}  // namespace dino8::flow
