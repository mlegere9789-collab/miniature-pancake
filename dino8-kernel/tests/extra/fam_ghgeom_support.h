// Runner of the ghgeom family: creates one component in a real Dino Flow graph, feeds it the table's items, runs its own evaluation function
// and compares every output with the table (Python oracle in tools/xo/family_harness/gen_ghgeom.py). Nothing here computes an expectation from
// the component under test. Compiled only when the flow engine is part of the test binary.
#pragma once

#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <initializer_list>
#include <stdexcept>
#include <string>
#include <vector>

#include "flow/FlowGraph.h"
#include "fam_ghgeom_types.h"
#include "test_registry.h"

namespace fam_ghgeom {

namespace fl = dino8::flow;

inline fl::Value ToValue(const GhItem& d) {
  switch (d.k) {
    case 'n': return fl::Value::Number(d.x);
    case 'i': return fl::Value::Integer(static_cast<long long>(d.x));
    case 't': return fl::Value::Text(d.s);
    case 'p': return fl::Value::Point(dino8::kernel::Point3d(d.x, d.y, d.z));
    case 'v': return fl::Value::Vector(dino8::kernel::Vector3d(d.x, d.y, d.z));
    case 'l': {
      fl::Plane pl;
      pl.origin = dino8::kernel::Point3d(d.v[0], d.v[1], d.v[2]);
      pl.x = dino8::kernel::Vector3d(d.v[3], d.v[4], d.v[5]);
      pl.y = dino8::kernel::Vector3d(d.v[6], d.v[7], d.v[8]);
      return fl::Value::PlaneV(pl);
    }
    default: {
      std::vector<dino8::kernel::Point3d> pts;
      for (std::size_t i = 0; i + 2 < d.v.size(); i += 3) pts.push_back(dino8::kernel::Point3d(d.v[i], d.v[i + 1], d.v[i + 2]));
      return fl::Value::Curve(dino8::kernel::NurbsCurve::FromControlPoints(pts, d.k == 'q' ? 2 : 1));
    }
  }
}

inline bool NumEq(double a, double b, double tol) {
  if (std::isnan(a) || std::isnan(b)) return std::isnan(a) && std::isnan(b);
  if (std::isinf(a) || std::isinf(b)) return a == b;
  return std::fabs(a - b) <= tol;
}

inline bool Near3(const dino8::kernel::Point3d& p, double x, double y, double z, double tol) { return NumEq(p.x, x, tol) && NumEq(p.y, y, tol) && NumEq(p.z, z, tol); }

// True when the value has the kind and content of the expected datum (numbers within tol).
inline bool SameItem(const fl::Value& v, const GhItem& e, double tol) {
  switch (e.k) {
    case 'n': return v.kind == fl::Kind::Number && NumEq(v.num, e.x, tol);
    case 'i': return v.kind == fl::Kind::Integer && v.num == e.x;
    case 'p': return v.kind == fl::Kind::Point && Near3(v.point, e.x, e.y, e.z, tol);
    case 'v': return v.kind == fl::Kind::Vector && Near3(v.point, e.x, e.y, e.z, tol);
    case 'l':
      return v.kind == fl::Kind::Plane && Near3(v.plane.origin, e.v[0], e.v[1], e.v[2], tol) && Near3(v.plane.x, e.v[3], e.v[4], e.v[5], tol) && Near3(v.plane.y, e.v[6], e.v[7], e.v[8], tol);
    default: return false;
  }
}

inline std::string Show(const fl::Value& v) {
  char buf[400];
  switch (v.kind) {
    case fl::Kind::Number: case fl::Kind::Integer: std::snprintf(buf, sizeof buf, "number %.17g", v.num); return buf;
    case fl::Kind::Point: case fl::Kind::Vector: std::snprintf(buf, sizeof buf, "xyz %.17g %.17g %.17g", v.point.x, v.point.y, v.point.z); return buf;
    case fl::Kind::Plane:
      std::snprintf(buf, sizeof buf, "plane o %.17g %.17g %.17g x %.17g %.17g %.17g y %.17g %.17g %.17g", v.plane.origin.x, v.plane.origin.y, v.plane.origin.z, v.plane.x.x, v.plane.x.y, v.plane.x.z, v.plane.y.x, v.plane.y.y, v.plane.y.z);
      return buf;
    default: return std::string("kind ") + fl::KindName(v.kind);
  }
}

// Runs the component's own evaluation function on the table's items, without the graph solver. A node is created in a graph (so the unwired default of
// every input is the one the palette gives it), every input is turned into the list of its items (an unwired input holds its default, a wired input with
// no items holds nothing), and the evaluation function is called once, or once per item index when an item input holds several items (list inputs get the
// whole list; an item input with fewer items repeats its last item). The matching of lists and trees is the graph solver's work and is not exercised here.
inline void RunCase(const char* row, const GhCase& c) {
  const std::string what = std::string(row) + " " + c.node + ": " + c.label;
  fl::Graph g;
  fl::Node* node = g.Add(c.node, 0, 0);
  if (!node || !node->def) {
    d8test::Check(false, (what + ": the component exists in the palette").c_str());
    return;
  }
  d8test::Check(g.Find(node->id) == node, (what + ": the node is kept in the graph").c_str());
  const fl::NodeDef& def = *node->def;
  const std::size_t nin = def.inputs.size();
  d8test::Check(nin == static_cast<std::size_t>(c.nin), (what + ": the component has the expected number of inputs").c_str());
  d8test::Check(!def.description.empty(), (what + ": the component carries help text").c_str());
  d8test::Check(def.outputs.size() == static_cast<std::size_t>(c.nout), (what + ": the component has the expected number of outputs").c_str());
  std::vector<std::vector<fl::Value>> data(nin);
  for (std::size_t i = 0; i < nin; ++i) {
    bool fed = false;
    for (const GhPort& p : c.in)
      if (static_cast<std::size_t>(p.port) == i) {
        fed = true;
        for (const GhItem& it : p.items) data[i].push_back(ToValue(it));
      }
    if (!fed && !node->inputs[i].user_value.IsNull()) data[i].push_back(node->inputs[i].user_value);
  }
  std::size_t evaluations = 1;
  for (std::size_t i = 0; i < nin; ++i)
    if (def.inputs[i].access == fl::Access::Item && data[i].size() > evaluations) evaluations = data[i].size();
  std::vector<std::vector<fl::Value>> got(def.outputs.size());
  std::string error;
  for (std::size_t k = 0; k < evaluations; ++k) {
    fl::EvalContext ectx(g, *node, nullptr);
    ectx.items.resize(nin);
    ectx.lists.resize(nin);
    ectx.trees.resize(nin);
    for (std::size_t i = 0; i < nin; ++i) {
      if (def.inputs[i].access == fl::Access::List) ectx.lists[i] = data[i];
      else if (!data[i].empty()) ectx.items[i] = data[i][k < data[i].size() ? k : data[i].size() - 1];
    }
    def.eval(ectx);
    if (!ectx.error.empty() && error.empty()) error = ectx.error;
    for (std::size_t o = 0; o < got.size() && o < ectx.outputs.size(); ++o)
      for (const auto& pv : ectx.outputs[o]) got[o].push_back(pv.second);
  }
  if (c.refuse) {
    std::size_t total = 0;
    for (const std::vector<fl::Value>& o : got) total += o.size();
    d8test::Check(!error.empty(), (what + ": the input is refused with an error").c_str());
    d8test::Check(total == 0, (what + ": a refused input gives no output").c_str());
    return;
  }
  d8test::Check(error.empty(), (what + ": no error is flagged (" + error + ")").c_str());
  for (const GhPort& o : c.out) {
    if (static_cast<std::size_t>(o.port) >= got.size()) {
      d8test::Check(false, (what + ": output port exists").c_str());
      continue;
    }
    const std::vector<fl::Value>& have = got[static_cast<std::size_t>(o.port)];
    std::string diff;
    if (have.size() != o.items.size()) diff = "has " + std::to_string(have.size()) + " items, expected " + std::to_string(o.items.size());
    for (std::size_t i = 0; diff.empty() && i < have.size(); ++i)
      if (!SameItem(have[i], o.items[i], c.tol)) diff = "item " + std::to_string(i) + " is " + Show(have[i]) + " and does not match the table";
    d8test::Check(diff.empty(), (what + ": output " + std::to_string(o.port) + " " + diff).c_str());
  }
}

// The collection of a component's outputs by the evaluation context: values written with Out and OutList land on their own output port, in the
// order written, whichever port is written first.
inline void CheckOutputCollection(const char* row) {
  fl::Graph g;
  fl::Node* node = g.Add("Points to Numbers", 0, 0);
  if (!node) {
    d8test::Check(false, (std::string(row) + ": the Points to Numbers component exists in the palette").c_str());
    return;
  }
  const std::string what = std::string(row) + " output collection: ";
  {
    fl::EvalContext e(g, *node, nullptr);
    e.Out(1, fl::Value::Number(10));
    e.Out(0, fl::Value::Number(20));
    e.Out(1, fl::Value::Number(30));
    e.OutList(0, {fl::Value::Number(40), fl::Value::Number(50)});
    d8test::Check(e.outputs.size() == 2, (what + "two ports hold values").c_str());
    d8test::Check(e.outputs.size() == 2 && e.outputs[0].size() == 3 && e.outputs[1].size() == 2, (what + "port 0 holds 3 values and port 1 holds 2").c_str());
    d8test::Check(e.outputs.size() == 2 && e.outputs[0].size() == 3 && e.outputs[0][0].second.num == 20 && e.outputs[0][1].second.num == 40 && e.outputs[0][2].second.num == 50,
                  (what + "port 0 holds 20, 40, 50 in the order written").c_str());
    d8test::Check(e.outputs.size() == 2 && e.outputs[1].size() == 2 && e.outputs[1][0].second.num == 10 && e.outputs[1][1].second.num == 30,
                  (what + "port 1 holds 10, 30 in the order written").c_str());
  }
  {
    fl::EvalContext e(g, *node, nullptr);
    e.OutList(1, {fl::Value::Number(1), fl::Value::Number(2)});
    e.OutList(0, {fl::Value::Number(3)});
    e.Out(1, fl::Value::Number(4));
    d8test::Check(e.outputs.size() == 2, (what + "a list written to port 1 first still leaves two ports").c_str());
    d8test::Check(e.outputs.size() == 2 && e.outputs[1].size() == 3 && e.outputs[0].size() == 1 && e.outputs[1][2].second.num == 4 && e.outputs[0][0].second.num == 3,
                  (what + "port 1 holds 1, 2, 4 and port 0 holds 3").c_str());
  }
}

// The vertex accessors of a curve value: degree, control point count and control points of polylines and of a degree-2 curve, and the refusal of an index
// outside the list (the nodes of the family read their vertices through these).
inline void CheckCurveAccessors(const char* row) {
  const std::string what = std::string(row) + " curve accessors: ";
  const std::vector<dino8::kernel::Point3d> pts = {dino8::kernel::Point3d(1, 2, 3), dino8::kernel::Point3d(4, 5, 6), dino8::kernel::Point3d(7, 8, 10)};
  const dino8::kernel::NurbsCurve line = dino8::kernel::NurbsCurve::FromControlPoints(pts, 1);
  const dino8::kernel::NurbsCurve quad = dino8::kernel::NurbsCurve::FromControlPoints(pts, 2);
  d8test::Check(line.Degree() == 1 && quad.Degree() == 2, (what + "degrees 1 and 2").c_str());
  d8test::Check(line.ControlPointCount() == 3 && quad.ControlPointCount() == 3, (what + "three control points").c_str());
  for (int i = 0; i < 3; ++i) {
    const dino8::kernel::Point3d p = line.ControlPointAt(i);
    d8test::Check(p.x == pts[static_cast<std::size_t>(i)].x && p.y == pts[static_cast<std::size_t>(i)].y && p.z == pts[static_cast<std::size_t>(i)].z, (what + "control point " + std::to_string(i) + " is the vertex").c_str());
  }
  int thrown = 0;
  try { line.ControlPointAt(-1); } catch (const std::out_of_range&) { ++thrown; }
  try { line.ControlPointAt(3); } catch (const std::out_of_range&) { ++thrown; }
  d8test::Check(thrown == 2, (what + "an index below 0 or equal to the count is refused").c_str());
}

// Runs the cases of one clause group whose component is one of `nodes`; at least one case must run.
inline void CheckGroup(const char* row, const std::vector<GhCase>& cases, int group, std::initializer_list<const char*> nodes) {
  int ran = 0;
  for (const GhCase& c : cases) {
    if (c.group != group) continue;
    bool wanted = false;
    for (const char* n : nodes)
      if (std::string(n) == c.node) wanted = true;
    if (!wanted) continue;
    RunCase(row, c);
    ++ran;
  }
  d8test::Check(ran > 0, (std::string(row) + ": clause group " + std::to_string(group) + " has cases").c_str());
}

}  // namespace fam_ghgeom

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
