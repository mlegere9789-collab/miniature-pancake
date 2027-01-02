// SQ12 interop squad: vector, placement and frame helpers shared by the IFC geometry tests (extrusion bodies and mesh bodies). Written for the tests from the IFC
// placement definitions (IfcAxis2Placement3D: z = Axis, x = RefDirection made orthogonal to z, y = z cross x; IfcLocalPlacement composes with its parent); nothing
// here is taken from src/ifc_writer.cpp.
#pragma once

#include <array>
#include <cmath>
#include <string>
#include <vector>

#include "sq12_interop_ifc_support.h"

namespace sq12g {

using namespace sq12i;
using sq8i::SplitArgs;

using V3 = std::array<double, 3>;

V3 Sub(V3 a, V3 b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
V3 Add(V3 a, V3 b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }
V3 Mul(V3 a, double s) { return {a[0] * s, a[1] * s, a[2] * s}; }
double Dot(V3 a, V3 b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
V3 Cross(V3 a, V3 b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
double Len(V3 a) { return std::sqrt(Dot(a, a)); }
V3 Unit(V3 a) { return Mul(a, 1.0 / Len(a)); }

struct Frame {
  V3 o{0, 0, 0}, x{1, 0, 0}, y{0, 1, 0}, z{0, 0, 1};
  V3 Apply(V3 p) const { return Add(o, Add(Mul(x, p[0]), Add(Mul(y, p[1]), Mul(z, p[2])))); }
};
Frame Compose(const Frame& parent, const Frame& rel) {
  Frame f;
  f.o = parent.Apply(rel.o);
  f.x = Sub(parent.Apply(rel.x), parent.o);
  f.y = Sub(parent.Apply(rel.y), parent.o);
  f.z = Sub(parent.Apply(rel.z), parent.o);
  return f;
}

V3 Point(const Ents& e, int id) {
  const std::string& a = e.at(id).args[0];
  const std::vector<std::string> p = SplitArgs(a.substr(1, a.size() - 2));
  return {Real(p[0]), Real(p[1]), p.size() > 2 ? Real(p[2]) : 0.0};
}

// An IfcAxis2Placement3D as a frame; "$" directions are the global axes.
bool Axis3(const Ents& e, int id, Frame& f, double* raw_dot = nullptr) {
  const auto it = e.find(id);
  if (it == e.end() || it->second.name != "IFCAXIS2PLACEMENT3D" || it->second.args.size() != 3) return false;
  f.o = Point(e, RefId(it->second.args[0]));
  V3 z{0, 0, 1}, x{1, 0, 0};
  if (it->second.args[1] != "$") z = Point(e, RefId(it->second.args[1]));
  if (it->second.args[2] != "$") x = Point(e, RefId(it->second.args[2]));
  z = Unit(z);
  if (raw_dot) *raw_dot = Dot(z, Unit(x));  // the written reference direction against the written axis, before the consumer's orthogonalisation
  x = Unit(Sub(x, Mul(z, Dot(x, z))));
  f.z = z;
  f.x = x;
  f.y = Cross(z, x);
  return true;
}

bool PlacementWorld(const Ents& e, int id, Frame& f, int depth = 0) {
  const auto it = e.find(id);
  if (depth > 10 || it == e.end() || it->second.name != "IFCLOCALPLACEMENT" || it->second.args.size() != 2) return false;
  Frame rel;
  if (!Axis3(e, RefId(it->second.args[1]), rel)) return false;
  if (it->second.args[0] == "$") {
    f = rel;
    return true;
  }
  Frame parent;
  if (!PlacementWorld(e, RefId(it->second.args[0]), parent, depth + 1)) return false;
  f = Compose(parent, rel);
  return true;
}


}  // namespace sq12g
