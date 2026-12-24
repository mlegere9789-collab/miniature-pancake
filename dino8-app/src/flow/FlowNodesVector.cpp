// Vector and Transform node categories.
#include <algorithm>
#include <cmath>

#include "flow/FlowGraph.h"

namespace dino8::flow {

namespace {

PortDef In(std::string name, Kind k, Access acc = Access::Item, Value def = Value::Null(), bool optional = false) {
  PortDef p; p.name = name; p.nick = name; p.kind = k; p.access = acc; p.def = std::move(def); p.optional = optional; return p;
}
PortDef Out(std::string name, Kind k) { PortDef p; p.name = name; p.nick = name; p.kind = k; return p; }

ON_Xform MoveXform(Vector3d v) { return ON_Xform::TranslationTransformation(v); }
ON_Xform ScaleXform(Point3d c, double s) { return ON_Xform::ScaleTransformation(c, s); }
// Angles of the Grasshopper components (Rotate, Polar Array) are in radians, like every other angle port of the Maths and
// Vector nodes (Sine, Pi, Angle, Vector Rotate, ...). Blender-style nodes (FlowNodesBlender*.cpp) keep their own units.
ON_Xform RotateXform(double angle_rad, Vector3d axis, Point3d center) { ON_Xform x; x.Rotation(angle_rad, axis, center); return x; }

void AddVector() {
  Registry& r = Registry::Get();
  {
    NodeDef d; d.name = "Vector XYZ"; d.nick = "Vec"; d.category = "Vector"; d.subcategory = "Vector";
    d.inputs = {In("X", Kind::Number, Access::Item, Value::Number(0)), In("Y", Kind::Number, Access::Item, Value::Number(0)), In("Z", Kind::Number, Access::Item, Value::Number(1))};
    d.description = "A vector from its X, Y, Z components, and its length.";
    d.outputs = {Out("V", Kind::Vector), Out("Length", Kind::Number)};
    d.eval = [](EvalContext& c) {
      const Vector3d v(c.Num(0), c.Num(1), c.Num(2));
      c.Out(0, Value::Vector(v));
      c.Out(1, Value::Number(v.Length()));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Deconstruct Point"; d.nick = "pDecon"; d.category = "Vector"; d.subcategory = "Point";
    d.inputs = {In("Point", Kind::Point)};
    d.outputs = {Out("X", Kind::Number), Out("Y", Kind::Number), Out("Z", Kind::Number)};
    d.eval = [](EvalContext& c) { Point3d p = c.Pt(0); c.Out(0, Value::Number(p.x)); c.Out(1, Value::Number(p.y)); c.Out(2, Value::Number(p.z)); };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Distance"; d.nick = "Dist"; d.category = "Vector"; d.subcategory = "Point";
    d.inputs = {In("A", Kind::Point), In("B", Kind::Point)};
    d.outputs = {Out("Distance", Kind::Number)};
    d.eval = [](EvalContext& c) { c.Out(0, Value::Number((c.Pt(0) - c.Pt(1)).Length())); };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Vector Length"; d.nick = "Len"; d.category = "Vector"; d.subcategory = "Vector";
    d.description = "The length of a vector, sqrt(x^2 + y^2 + z^2), in the units of its components. A point is read as the vector from the origin; the zero vector has length 0.";
    d.inputs = {In("Vector", Kind::Vector)};
    d.outputs = {Out("Length", Kind::Number)};
    d.eval = [](EvalContext& c) { c.Out(0, Value::Number(c.Vec(0).Length())); };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Unit Vector"; d.nick = "Unit"; d.category = "Vector"; d.subcategory = "Vector";
    d.description = "The vector scaled to length 1, keeping its direction. A zero-length vector has no direction: the node is flagged and gives nothing.";
    d.inputs = {In("Vector", Kind::Vector)};
    d.outputs = {Out("Vector", Kind::Vector)};
    d.eval = [](EvalContext& c) {
      Vector3d v = c.Vec(0);
      if (!(v.Length() > 1e-12)) { c.Fail("A zero-length vector cannot be unitized"); return; }
      v.Unitize();
      c.Out(0, Value::Vector(v));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Vector Addition"; d.nick = "V+V"; d.category = "Vector"; d.subcategory = "Vector";
    d.inputs = {In("A", Kind::Vector), In("B", Kind::Vector)};
    d.outputs = {Out("Result", Kind::Vector)};
    d.eval = [](EvalContext& c) { c.Out(0, Value::Vector(c.Vec(0) + c.Vec(1))); };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Vector Scale"; d.nick = "V*S"; d.category = "Vector"; d.subcategory = "Vector";
    d.inputs = {In("Vector", Kind::Vector), In("Factor", Kind::Number, Access::Item, Value::Number(1))};
    d.outputs = {Out("Result", Kind::Vector)};
    d.eval = [](EvalContext& c) { c.Out(0, Value::Vector(c.Vec(0) * c.Num(1))); };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Cross Product"; d.nick = "Cross"; d.category = "Vector"; d.subcategory = "Vector";
    d.description = "The cross product A x B (right-hand rule, perpendicular to both) and its length before unitizing. With Unitize on, the result has length 1; parallel vectors give the zero vector, which cannot be unitized and stays zero.";
    d.inputs = {In("A", Kind::Vector), In("B", Kind::Vector), In("Unitize", Kind::Boolean, Access::Item, Value::Boolean(false), true)};
    d.outputs = {Out("Result", Kind::Vector), Out("Length", Kind::Number)};
    d.eval = [](EvalContext& c) {
      Vector3d v = ON_CrossProduct(c.Vec(0), c.Vec(1));
      const double len = v.Length();
      if (c.Bool(2, false)) {
        if (len > 1e-12) v.Unitize();
        else c.Warn("Parallel vectors: the cross product is zero and cannot be unitized");
      }
      c.Out(0, Value::Vector(v));
      c.Out(1, Value::Number(len));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Dot Product"; d.nick = "Dot"; d.category = "Vector"; d.subcategory = "Vector";
    d.inputs = {In("A", Kind::Vector), In("B", Kind::Vector)};
    d.outputs = {Out("Result", Kind::Number)};
    d.eval = [](EvalContext& c) { c.Out(0, Value::Number(ON_DotProduct(c.Vec(0), c.Vec(1)))); };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Plane Origin"; d.nick = "Pl"; d.category = "Vector"; d.subcategory = "Plane";
    d.inputs = {In("Origin", Kind::Point, Access::Item, Value::Point(Point3d(0, 0, 0))), In("X-Axis", Kind::Vector, Access::Item, Value::Vector(Vector3d(1, 0, 0))), In("Y-Axis", Kind::Vector, Access::Item, Value::Vector(Vector3d(0, 1, 0)))};
    d.outputs = {Out("Plane", Kind::Plane)};
    d.eval = [](EvalContext& c) { Plane p; p.origin = c.Pt(0); p.x = c.Vec(1, Vector3d(1, 0, 0)); p.y = c.Vec(2, Vector3d(0, 1, 0)); c.Out(0, Value::PlaneV(p)); };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Plane Normal"; d.nick = "PlN"; d.category = "Vector"; d.subcategory = "Plane";
    d.description = "A plane from an origin and a normal: the plane passes through Origin and its normal is the unit vector of Normal, whatever the length of Normal. Its X and Y axes are unit vectors at right angles to each other and to the normal, "
                    "with X crossed with Y equal to the normal; which way round they lie in the plane is not fixed. A zero Normal (no longer than 1e-12) and an input of the wrong kind have no plane and are flagged.";
    d.inputs = {In("Origin", Kind::Point, Access::Item, Value::Point(Point3d(0, 0, 0))), In("Normal", Kind::Vector, Access::Item, Value::Vector(Vector3d(0, 0, 1)))};
    d.outputs = {Out("Plane", Kind::Plane)};
    d.eval = [](EvalContext& c) {
      Point3d org;
      Vector3d nrm;
      if (!c.In(0).AsPoint(org) || !c.In(1).AsVector(nrm)) { c.Fail("Origin must be a point and Normal a vector"); return; }
      if (!(nrm.Length() > 1e-12)) { c.Fail("The normal must not be the zero vector"); return; }
      ON_Plane pl(org, nrm);
      c.Out(0, Value::PlaneV(Plane::FromON(pl)));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Plane 3Pt"; d.nick = "Pl3Pt"; d.category = "Vector"; d.subcategory = "Plane";
    d.description = "The plane through three points A (Origin), B (X Point) and C (Y Point): the origin is A, the X axis is the unit vector from A toward B, the Y axis is the unit vector in the plane perpendicular to X on the side of C, "
                    "and the normal is X cross Y (the direction of (B - A) x (C - A)). Three points on one line, a repeated point, or a third point so close to the line AB that sin of the angle at A is 1e-12 or less, "
                    "give no plane: the node is flagged.";
    d.inputs = {In("Origin", Kind::Point), In("X Point", Kind::Point), In("Y Point", Kind::Point)};
    d.outputs = {Out("Plane", Kind::Plane)};
    d.eval = [](EvalContext& c) {
      const Point3d a = c.Pt(0), b = c.Pt(1), q = c.Pt(2);
      Vector3d u = b - a, w = q - a;
      const double lu = u.Length(), lw = w.Length();
      if (!(lu > 0) || !(lw > 0) || !(ON_CrossProduct(u, w).Length() > 1e-12 * lu * lw)) { c.Fail("The three points are on one line (or coincide): no plane"); return; }
      u.Unitize();
      Vector3d y = w - u * ON_DotProduct(w, u);
      y.Unitize();
      Plane pl; pl.origin = a; pl.x = u; pl.y = y;
      c.Out(0, Value::PlaneV(pl));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "XY Plane"; d.nick = "XY"; d.category = "Vector"; d.subcategory = "Plane";
    d.inputs = {In("Origin", Kind::Point, Access::Item, Value::Point(Point3d(0, 0, 0)))};
    d.outputs = {Out("Plane", Kind::Plane)};
    d.eval = [](EvalContext& c) { Plane p; p.origin = c.Pt(0); p.x = Vector3d(1, 0, 0); p.y = Vector3d(0, 1, 0); c.Out(0, Value::PlaneV(p)); };
    r.Add(d);
  }
}

void AddTransform() {
  Registry& r = Registry::Get();
  {
    NodeDef d; d.name = "Move"; d.nick = "Move"; d.category = "Transform"; d.subcategory = "Euclidean";
    d.inputs = {In("Geometry", Kind::Any), In("Motion", Kind::Vector, Access::Item, Value::Vector(Vector3d(0, 0, 0)))};
    d.outputs = {Out("Geometry", Kind::Any)};
    d.eval = [](EvalContext& c) { c.Out(0, c.In(0).Transformed(MoveXform(c.Vec(1)))); };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Rotate"; d.nick = "Rotate"; d.category = "Transform"; d.subcategory = "Euclidean";
    d.description = "Rotates geometry about the normal of a plane through the plane's origin. Angle is in radians, counter-clockwise seen from the tip of the normal (right-hand rule).";
    d.inputs = {In("Geometry", Kind::Any), In("Angle", Kind::Number, Access::Item, Value::Number(ON_PI / 4)), In("Plane", Kind::Plane, Access::Item, Value::PlaneV(Plane{}))};
    d.outputs = {Out("Geometry", Kind::Any)};
    d.eval = [](EvalContext& c) { Plane pl = c.PlaneIn(2); c.Out(0, c.In(0).Transformed(RotateXform(c.Num(1), pl.Normal(), pl.origin))); };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Scale"; d.nick = "Scale"; d.category = "Transform"; d.subcategory = "Euclidean";
    d.inputs = {In("Geometry", Kind::Any), In("Center", Kind::Point, Access::Item, Value::Point(Point3d(0, 0, 0))), In("Factor", Kind::Number, Access::Item, Value::Number(2))};
    d.outputs = {Out("Geometry", Kind::Any)};
    d.description = "Scales geometry (points, vectors, curves, surfaces, breps and meshes) uniformly about Center by Factor: a point p goes to Center + Factor x (p - Center), so every distance, curve length, area and volume is multiplied by |Factor|, "
                    "|Factor| squared and |Factor| cubed. A negative Factor also turns the geometry round Center (a point reflection). A vector is scaled but not moved. A Factor of 0 or one that is not a finite number is flagged and gives no output.";
    d.eval = [](EvalContext& c) {
      const double f = c.Num(2, 2);
      if (!std::isfinite(f) || f == 0) { c.Fail("The factor must be a finite number other than 0"); return; }
      c.Out(0, c.In(0).Transformed(ScaleXform(c.Pt(1), f)));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Mirror"; d.nick = "Mirror"; d.category = "Transform"; d.subcategory = "Euclidean";
    d.inputs = {In("Geometry", Kind::Any), In("Plane", Kind::Plane, Access::Item, Value::PlaneV(Plane{}))};
    d.outputs = {Out("Geometry", Kind::Any)};
    d.eval = [](EvalContext& c) {
      Plane pl = c.PlaneIn(1);
      ON_Xform x; x.Mirror(pl.origin, pl.Normal());
      c.Out(0, c.In(0).Transformed(x));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Linear Array"; d.nick = "ArrLin"; d.category = "Transform"; d.subcategory = "Array";
    d.description = "Copies the geometry Count times along a vector: copy i is moved by i times the Direction vector, so the length of Direction is the spacing between copies. "
                    "The optional Distance replaces that spacing: when it is given the direction is unitized and copy i moves by i * Distance (a negative Distance runs against the direction).";
    d.inputs = {In("Geometry", Kind::Any), In("Direction", Kind::Vector, Access::Item, Value::Vector(Vector3d(1, 0, 0))),
                In("Distance", Kind::Number, Access::Item, Value::Null(), true), In("Count", Kind::Integer, Access::Item, Value::Integer(5))};
    d.outputs = {Out("Geometry", Kind::Any)};
    d.eval = [](EvalContext& c) {
      // Clamped, not just floored: Count can come straight from a .dflow
      // file's JSON, and each copy here is a full Transformed() clone of
      // whatever geometry is wired in (a Brep or Mesh included), so an
      // unbounded untrusted-file count would force unbounded
      // allocation/looping here, the same bug class already fixed for
      // RunSolverNode's gene_count/Population/Generations. Kept to the same
      // 10000 ceiling as Population/Generations there (not Range/Series'
      // 100000): each copy is a full geometry clone, not a single push_back.
      const int n = std::clamp(c.Int(3), 1, 10000);
      Vector3d step = c.Vec(1);
      if (c.Has(2)) { if (step.Length() > 1e-12) step.Unitize(); step = step * c.Num(2); }
      std::vector<Value> out;
      for (int i = 0; i < n; ++i) out.push_back(c.In(0).Transformed(MoveXform(step * static_cast<double>(i))));
      c.OutList(0, out);
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Polar Array"; d.nick = "ArrPolar"; d.category = "Transform"; d.subcategory = "Array";
    d.description = "Copies the geometry Count times about the normal of a plane through its origin, copy i turned by Angle * i / Count. Angle is in radians (the default 2 pi is a full circle), counter-clockwise by the right-hand rule.";
    d.inputs = {In("Geometry", Kind::Any), In("Plane", Kind::Plane, Access::Item, Value::PlaneV(Plane{})), In("Count", Kind::Integer, Access::Item, Value::Integer(6)), In("Angle", Kind::Number, Access::Item, Value::Number(2.0 * ON_PI))};
    d.outputs = {Out("Geometry", Kind::Any)};
    d.eval = [](EvalContext& c) {
      // Same untrusted-file allocation hazard as Linear Array's Count, above,
      // and the same 10000 ceiling for the same reason.
      const int n = std::clamp(c.Int(2), 1, 10000);
      Plane pl = c.PlaneIn(1);
      const double total = c.Num(3);
      std::vector<Value> out;
      for (int i = 0; i < n; ++i) out.push_back(c.In(0).Transformed(RotateXform(total * i / n, pl.Normal(), pl.origin)));
      c.OutList(0, out);
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Orient"; d.nick = "Orient"; d.category = "Transform"; d.subcategory = "Euclidean";
    d.inputs = {In("Geometry", Kind::Any), In("Source", Kind::Plane, Access::Item, Value::PlaneV(Plane{})), In("Target", Kind::Plane, Access::Item, Value::PlaneV(Plane{}))};
    d.outputs = {Out("Geometry", Kind::Any)};
    d.eval = [](EvalContext& c) {
      Plane a = c.PlaneIn(1), b = c.PlaneIn(2);
      ON_Xform x;
      x.Rotation(a.ToON(), b.ToON());
      c.Out(0, c.In(0).Transformed(x));
    };
    r.Add(d);
  }
}

}  // namespace

void RegisterVectorNodes() {
  AddVector();
  AddTransform();
}

}  // namespace dino8::flow
