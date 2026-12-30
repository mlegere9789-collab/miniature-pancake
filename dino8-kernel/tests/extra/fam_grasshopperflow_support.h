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

#include "fam_grasshopperflow_types.h"
#include "sq6_nodes_support.h"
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

inline std::string PathText(const std::vector<int>& p) {
  std::string s = "{";
  for (std::size_t i = 0; i < p.size(); ++i) s += (i ? ";" : "") + std::to_string(p[i]);
  return s + "}";
}

// The non-empty branches of a tree (an empty branch is no data).
inline std::vector<const fl::Branch*> Filled(const fl::Tree& t) {
  std::vector<const fl::Branch*> r;
  for (const fl::Branch& b : t.branches)
    if (!b.items.empty()) r.push_back(&b);
  return r;
}

// Compares one output tree with the expected branches; returns "" when equal, else what differs.
inline std::string CompareTree(const fl::Tree& got, const std::vector<GhBranch>& want, double tol) {
  const std::vector<const fl::Branch*> g = Filled(got);
  if (g.size() != want.size()) return "expected " + std::to_string(want.size()) + " branches, got " + std::to_string(g.size());
  for (std::size_t b = 0; b < g.size(); ++b) {
    if (g[b]->path != want[b].path) return "branch " + std::to_string(b) + " has path " + PathText(g[b]->path) + ", expected " + PathText(want[b].path);
    if (g[b]->items.size() != want[b].items.size())
      return "branch " + PathText(want[b].path) + " has " + std::to_string(g[b]->items.size()) + " items, expected " + std::to_string(want[b].items.size());
    for (std::size_t i = 0; i < g[b]->items.size(); ++i)
      if (!SameItem(g[b]->items[i], want[b].items[i], tol)) {
        char buf[160];
        std::snprintf(buf, sizeof buf, "item %zu of branch %s is %s, expected kind %c value %.17g", i, PathText(want[b].path).c_str(),
                      g[b]->items[i].AsText().c_str(), want[b].items[i].k, want[b].items[i].x);
        return buf;
      }
  }
  return "";
}

inline void RunCase(const char* row, const GhCase& c) {
  const std::string what = std::string(row) + " " + c.node + ": " + c.label;
  sq6n::Rig r(c.node);
  if (!r.node) {
    d8test::Check(false, (what + ": the component exists in the palette").c_str());
    return;
  }
  d8test::Check(r.node->inputs.size() == static_cast<std::size_t>(c.nin), (what + ": the component has the expected number of inputs").c_str());
  d8test::Check(!c.help || (r.node->def && !r.node->def->description.empty()), (what + ": the component carries help text").c_str());
  for (const GhPort& p : c.in) {
    fl::Tree t;
    for (const GhBranch& b : p.data)
      for (const GhItem& it : b.items) t.Add(ToValue(it), b.path);
    r.Feed(p.port, t);
  }
  r.Solve();
  if (c.refuse) {
    std::size_t total = 0;
    for (const fl::Port& o : r.node->outputs) total += o.data.ItemCount();
    d8test::Check(!r.node->error.empty(), (what + ": the input is refused with an error").c_str());
    d8test::Check(total == 0, (what + ": a refused input gives no output").c_str());
    return;
  }
  d8test::Check(r.node->error.empty(), (what + ": no error is flagged (" + r.node->error + ")").c_str());
  d8test::Check(r.node->outputs.size() == c.out.size(), (what + ": the component has the expected number of outputs").c_str());
  for (const GhPort& o : c.out) {
    if (static_cast<std::size_t>(o.port) >= r.node->outputs.size()) {
      d8test::Check(false, (what + ": output port exists").c_str());
      continue;
    }
    const std::string diff = CompareTree(r.node->outputs[static_cast<std::size_t>(o.port)].data, o.data, c.tol);
    d8test::Check(diff.empty(), (what + ": output " + std::to_string(o.port) + " " + diff).c_str());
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
