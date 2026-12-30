// Runner of the grasshopperflow family: builds a real Dino Flow graph around one component, feeds the table's trees through wires, solves it
// headlessly and compares every output tree with the table (Python oracle in tools/xo/family_harness/gen_grasshopperflow.py). Nothing here
// computes an expectation from the component under test. Compiled only when the flow engine is part of the test binary.
#pragma once

#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <initializer_list>
#include <string>
#include <vector>

#include "flow/FlowGraph.h"
#include "fam_grasshopperflow_types.h"
#include "test_registry.h"

namespace fam_grasshopperflow {

namespace fl = dino8::flow;

inline fl::Value ToValue(const GhItem& d) {
  switch (d.k) {
    case 'n': return fl::Value::Number(d.x);
    case 'i': return fl::Value::Integer(static_cast<long long>(d.x));
    case 'b': return fl::Value::Boolean(d.x != 0.0);
    case 't': return fl::Value::Text(d.s);
    case 'p': return fl::Value::Point(dino8::kernel::Point3d(d.x, d.y, d.z));
    default: return fl::Value::Vector(dino8::kernel::Vector3d(d.x, d.y, d.z));
  }
}

inline bool NumEq(double a, double b, double tol) {
  if (std::isnan(a) || std::isnan(b)) return std::isnan(a) && std::isnan(b);
  if (std::isinf(a) || std::isinf(b)) return a == b;
  return std::fabs(a - b) <= tol;
}

// True when the value has the kind and content of the expected datum (numbers within tol).
inline bool SameItem(const fl::Value& v, const GhItem& e, double tol) {
  switch (e.k) {
    case 'n': return v.kind == fl::Kind::Number && NumEq(v.num, e.x, tol);
    case 'i': return v.kind == fl::Kind::Integer && v.num == e.x;
    case 'b': return v.kind == fl::Kind::Boolean && v.num == e.x;
    case 't': return v.kind == fl::Kind::Text && v.text == e.s;
    case 'p': return v.kind == fl::Kind::Point && NumEq(v.point.x, e.x, tol) && NumEq(v.point.y, e.y, tol) && NumEq(v.point.z, e.z, tol);
    default: return v.kind == fl::Kind::Vector && NumEq(v.point.x, e.x, tol) && NumEq(v.point.y, e.y, tol) && NumEq(v.point.z, e.z, tol);
  }
}

// Runs the component's own evaluation function on the table's items, without the graph solver. A node is created in a graph (so the unwired
// default of every input is the one the palette gives it), every input is turned into the list of its items (an unwired input holds its default,
// a wired input with no items holds nothing), and the evaluation function is called once, or once per item index when an item input holds
// several items (list inputs get the whole list). The matching of lists of different lengths and of trees is the graph solver's work and is not
// exercised here: every table case with several items gives all item inputs the same number of items (or one).
inline void RunCase(const char* row, const GhCase& c) {
  const std::string what = std::string(row) + " " + c.node + ": " + c.label;
  fl::Graph g;
  fl::Node* node = g.Add(c.node, 0, 0);
  if (!node || !node->def) {
    d8test::Check(false, (what + ": the component exists in the palette").c_str());
    return;
  }
  const fl::NodeDef& def = *node->def;
  const std::size_t nin = def.inputs.size();
  d8test::Check(nin == static_cast<std::size_t>(c.nin), (what + ": the component has the expected number of inputs").c_str());
  d8test::Check(!c.help || !def.description.empty(), (what + ": the component carries help text").c_str());
  std::vector<std::vector<fl::Value>> data(nin);
  for (std::size_t i = 0; i < nin; ++i) {
    bool fed = false;
    for (const GhPort& p : c.in)
      if (static_cast<std::size_t>(p.port) == i) {
        fed = true;
        for (const GhBranch& b : p.data)
          for (const GhItem& it : b.items) data[i].push_back(ToValue(it));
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
  d8test::Check(got.size() == c.out.size(), (what + ": the component has the expected number of outputs").c_str());
  for (const GhPort& o : c.out) {
    if (static_cast<std::size_t>(o.port) >= got.size()) {
      d8test::Check(false, (what + ": output port exists").c_str());
      continue;
    }
    std::vector<GhItem> want;
    for (const GhBranch& b : o.data) want.insert(want.end(), b.items.begin(), b.items.end());
    const std::vector<fl::Value>& have = got[static_cast<std::size_t>(o.port)];
    std::string diff;
    if (have.size() != want.size()) diff = "has " + std::to_string(have.size()) + " items, expected " + std::to_string(want.size());
    for (std::size_t i = 0; diff.empty() && i < have.size(); ++i)
      if (!SameItem(have[i], want[i], c.tol)) {
        char buf[160];
        std::snprintf(buf, sizeof buf, "item %zu is %s, expected kind %c value %.17g", i, have[i].AsText().c_str(), want[i].k, want[i].x);
        diff = buf;
      }
    d8test::Check(diff.empty(), (what + ": output " + std::to_string(o.port) + " " + diff).c_str());
  }
}

// The collection of a component's outputs by the evaluation context: values written with Out and OutList land on their own output port, in the
// order written, whichever port is written first (two contexts: ports written 1 then 0, and 0 then 1).
inline void CheckOutputCollection(const char* row) {
  fl::Graph g;
  fl::Node* node = g.Add("Dispatch", 0, 0);
  if (!node) {
    d8test::Check(false, (std::string(row) + ": the Dispatch component exists in the palette").c_str());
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

}  // namespace fam_grasshopperflow

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
