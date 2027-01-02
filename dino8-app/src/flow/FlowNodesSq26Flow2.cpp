// Register-row nodes (squad "flow", wave 26, second file): Solid.Faces, Topology.Edges, Edge.AdjacentFaces, Ellipse.ByPlaneRadii and Ellipse.ByOriginRadii.
// Every behaviour has a headless oracle in dino8-kernel/tests/extra/sq26_flow_topology_tests.cpp (box and cylinder faces, edges and areas in closed form, the ellipse equation),
// never read back from this file. Where a description leaves a corner open, the choice made is stated in the node's description text.
#include <algorithm>
#include <cmath>
#include <memory>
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
double NumOrNaN(const EvalContext& c, int i) { double v = std::nan(""); return c.In(i).AsNumber(v) ? v : std::nan(""); }
// The brep with only face `fi` of `b` (a one-face brep with the face's own edges and vertices).
bool FaceBrep(const kernel::Brep& b, int fi, kernel::Brep& out) {
  std::unique_ptr<ON_Brep> one(b.raw().DuplicateFace(fi, true));
  if (!one) return false;
  out.raw() = *one;
  return true;
}

// The faces on the two sides of an edge, by face index (a boundary edge has one, a non-manifold edge more than two).
std::vector<int> FacesOfEdge(const ON_Brep& b, int ei) {
  std::vector<int> faces;
  const ON_BrepEdge& e = b.m_E[ei];
  for (int k = 0; k < e.m_ti.Count(); ++k) {
    const int ti = e.m_ti[k];
    if (ti < 0 || ti >= b.m_T.Count()) continue;
    const int li = b.m_T[ti].m_li;
    if (li < 0 || li >= b.m_L.Count()) continue;
    const int fi = b.m_L[li].m_fi;
    if (std::find(faces.begin(), faces.end(), fi) == faces.end()) faces.push_back(fi);
  }
  return faces;
}

// An ellipse with semi-axes rx along the plane's X and ry along its Y, as an exact rational NURBS curve.
bool EllipseCurve(const Plane& pl, double rx, double ry, kernel::NurbsCurve& out) {
  ON_Ellipse el(pl.ToON(), rx, ry);
  ON_NurbsCurve nc;
  if (el.GetNurbForm(nc) == 0) return false;
  out.raw() = nc;
  return true;
}

}  // namespace

void RegisterSq26FlowNodes2() {
  Registry& r = Registry::Get();
  // ---- Solid.Faces ----
  {
    NodeDef d; d.name = "Solid.Faces"; d.nick = "SolidFaces"; d.category = "Surface"; d.subcategory = "Analysis";
    d.description = "The faces of a solid (or of any brep), in the order of the brep's own face list, each as a one-face brep with the face's own surface, trims, edges and vertices. "
                    "Count is the number of faces. A value that is not a brep and a brep without faces are flagged and give no output.";
    d.inputs = {In("Solid", Kind::Brep)};
    d.outputs = {Out("Faces", Kind::Brep), Out("Count", Kind::Integer)};
    d.eval = [](EvalContext& c) {
      if (!c.In(0).brep) { c.Fail("Solid.Faces needs a brep"); return; }
      const kernel::Brep& b = *c.In(0).brep;
      const int n = b.raw().m_F.Count();
      if (n == 0) { c.Fail("The brep has no faces"); return; }
      std::vector<Value> faces;
      for (int i = 0; i < n; ++i) {
        kernel::Brep f;
        if (!FaceBrep(b, i, f)) { c.Fail("Face " + std::to_string(i) + " could not be extracted"); return; }
        faces.push_back(Value::BrepV(std::move(f)));
      }
      c.OutList(0, faces);
      c.Out(1, Value::Integer(n));
    };
    r.Add(d);
  }
  // ---- Topology.Edges ----
  {
    NodeDef d; d.name = "Topology.Edges"; d.nick = "TopoEdges"; d.category = "Surface"; d.subcategory = "Analysis";
    d.description = "The edges of a brep, in the order of the brep's own edge list, each as a curve running from the edge's start vertex to its end vertex; Lengths gives the length of every edge in the same order (to 1e-9 of the edge) "
                    "and Count their number. A shared edge appears once. A value that is not a brep and a brep without edges are flagged and give no output.";
    d.inputs = {In("Brep", Kind::Brep)};
    d.outputs = {Out("Edges", Kind::Curve), Out("Lengths", Kind::Number), Out("Count", Kind::Integer)};
    d.eval = [](EvalContext& c) {
      if (!c.In(0).brep) { c.Fail("Topology.Edges needs a brep"); return; }
      const ON_Brep& b = c.In(0).brep->raw();
      const int n = b.m_E.Count();
      if (n == 0) { c.Fail("The brep has no edges"); return; }
      std::vector<Value> edges, lengths;
      for (int i = 0; i < n; ++i) {
        const ON_BrepEdge& e = b.m_E[i];
        ON_NurbsCurve nc;
        if (e.NurbsCurve(&nc) == 0) { c.Fail("Edge " + std::to_string(i) + " has no curve"); return; }
        kernel::NurbsCurve k;
        k.raw() = nc;
        const double len = k.LengthToTolerance(1e-9);
        edges.push_back(Value::Curve(std::move(k)));
        lengths.push_back(Value::Number(len));
      }
      c.OutList(0, edges);
      c.OutList(1, lengths);
      c.Out(2, Value::Integer(n));
    };
    r.Add(d);
  }
  // ---- Edge.AdjacentFaces ----
  {
    NodeDef d; d.name = "Edge.AdjacentFaces"; d.nick = "EdgeFaces"; d.category = "Surface"; d.subcategory = "Analysis";
    d.description = "The faces that meet at one edge of a brep. Edge is the position of the edge in the brep's edge list (as in Topology.Edges, counted from 0). Indices are the face positions (as in Solid.Faces, counted from 0), "
                    "each face once, in the order the edge's trims are stored, and Faces are the faces themselves as one-face breps. An interior edge of a solid has two faces, an open boundary edge one. "
                    "An edge number that is not a whole number inside the edge list and a value that is not a brep are flagged and give no output.";
    d.inputs = {In("Brep", Kind::Brep), In("Edge", Kind::Integer, Access::Item, Value::Integer(0))};
    d.outputs = {Out("Indices", Kind::Integer), Out("Faces", Kind::Brep)};
    d.eval = [](EvalContext& c) {
      if (!c.In(0).brep) { c.Fail("Edge.AdjacentFaces needs a brep"); return; }
      const kernel::Brep& b = *c.In(0).brep;
      const double e = NumOrNaN(c, 1);
      if (!(e >= 0 && e < b.raw().m_E.Count() && e == std::floor(e))) { c.Fail("Edge must be a whole number from 0 to " + std::to_string(b.raw().m_E.Count() - 1)); return; }
      std::vector<Value> idx, faces;
      for (int fi : FacesOfEdge(b.raw(), static_cast<int>(e))) {
        kernel::Brep f;
        if (!FaceBrep(b, fi, f)) { c.Fail("Face " + std::to_string(fi) + " could not be extracted"); return; }
        idx.push_back(Value::Integer(fi));
        faces.push_back(Value::BrepV(std::move(f)));
      }
      c.OutList(0, idx);
      c.OutList(1, faces);
    };
    r.Add(d);
  }
  // ---- Ellipse.ByPlaneRadii and Ellipse.ByOriginRadii ----
  {
    NodeDef d; d.name = "Ellipse.ByPlaneRadii"; d.nick = "EllPlane"; d.category = "Curve"; d.subcategory = "Primitive";
    d.description = "A closed ellipse in a plane: centre at the plane origin, semi-axis X Radius along the plane's X axis and Y Radius along its Y axis (the longer one may be either). It is an exact rational curve: "
                    "every point (x, y) in plane coordinates satisfies (x / X Radius)^2 + (y / Y Radius)^2 = 1 and the curve encloses the area pi x X Radius x Y Radius. Equal radii give a circle. "
                    "A radius that is not positive or not finite, and a plane that is not finite, are flagged and give no curve.";
    d.inputs = {In("Plane", Kind::Plane, Access::Item, Value::PlaneV(Plane{})), In("X Radius", Kind::Number, Access::Item, Value::Number(2)), In("Y Radius", Kind::Number, Access::Item, Value::Number(1))};
    d.outputs = {Out("Ellipse", Kind::Curve)};
    d.eval = [](EvalContext& c) {
      Plane pl;
      const double rx = NumOrNaN(c, 1), ry = NumOrNaN(c, 2);
      kernel::NurbsCurve k;
      if (!c.In(0).AsPlane(pl) || !std::isfinite(pl.origin.x + pl.origin.y + pl.origin.z + pl.x.x + pl.x.y + pl.x.z + pl.y.x + pl.y.y + pl.y.z)) { c.Fail("The plane must be a finite plane"); return; }
      if (!(rx > 0) || !std::isfinite(rx)) { c.Fail("X Radius must be a positive finite number"); return; }
      if (!(ry > 0) || !std::isfinite(ry)) { c.Fail("Y Radius must be a positive finite number"); return; }
      if (!EllipseCurve(pl, rx, ry, k)) { c.Fail("The ellipse could not be built"); return; }
      c.Out(0, Value::Curve(std::move(k)));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Ellipse.ByOriginRadii"; d.nick = "EllOrigin"; d.category = "Curve"; d.subcategory = "Primitive";
    d.description = "A closed ellipse in the world XY plane (or any plane parallel to it) centred on Origin: semi-axis X Radius along the world X axis and Y Radius along the world Y axis. It is the same exact rational curve as Ellipse.ByPlaneRadii "
                    "on the plane through Origin with the world axes. A radius that is not positive or not finite and an origin that is not finite are flagged and give no curve.";
    d.inputs = {In("Origin", Kind::Point, Access::Item, Value::Point(Point3d(0, 0, 0))), In("X Radius", Kind::Number, Access::Item, Value::Number(2)), In("Y Radius", Kind::Number, Access::Item, Value::Number(1))};
    d.outputs = {Out("Ellipse", Kind::Curve)};
    d.eval = [](EvalContext& c) {
      Point3d o;
      const double rx = NumOrNaN(c, 1), ry = NumOrNaN(c, 2);
      Plane pl;
      kernel::NurbsCurve k;
      if (!c.In(0).AsPoint(o) || !std::isfinite(o.x + o.y + o.z)) { c.Fail("The origin must be a finite point"); return; }
      pl.origin = o;
      if (!(rx > 0) || !std::isfinite(rx)) { c.Fail("X Radius must be a positive finite number"); return; }
      if (!(ry > 0) || !std::isfinite(ry)) { c.Fail("Y Radius must be a positive finite number"); return; }
      if (!EllipseCurve(pl, rx, ry, k)) { c.Fail("The ellipse could not be built"); return; }
      c.Out(0, Value::Curve(std::move(k)));
    };
    r.Add(d);
  }
}

}  // namespace dino8::flow
