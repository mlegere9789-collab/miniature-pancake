// Shared helpers of the sq6_nodes_*.cpp tests: a small rig that builds a real Dino Flow graph around ONE node under test,
// feeds prepared data trees into its inputs through wires, solves the graph headlessly (the same solver the app runs),
// saves it to .dflow text, reloads that text into a fresh graph and solves again.
//
// The flow engine (dino8-app/src/flow) is compiled into the kernel test binary when the app sources are checked out next to
// the kernel (see tests/CMakeLists.txt, DINO8_TEST_HAS_FLOW_ENGINE). Every expected value in the sq6_nodes tests is a closed
// form, a hand-worked example or a separate re-derivation written in the test; nothing is read back from the node it checks.
#pragma once

#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <cmath>
#include <cstdio>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "flow/FlowGraph.h"
#include "test_registry.h"

namespace sq6n {

using namespace dino8::flow;

inline void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }
inline bool Near(double a, double b, double tol = 1e-12) { return std::fabs(a - b) <= tol; }

inline Value N(double v) { return Value::Number(v); }
inline Value I(long long v) { return Value::Integer(v); }
inline Value B(bool v) { return Value::Boolean(v); }
inline Value T(const std::string& s) { return Value::Text(s); }
inline Value P(double x, double y, double z) { return Value::Point(Point3d(x, y, z)); }
inline Value V(double x, double y, double z) { return Value::Vector(Vector3d(x, y, z)); }

inline Tree L(const std::vector<Value>& items, const std::vector<int>& path = {0}) { return Tree::FromList(items, path); }
inline Tree Nums(const std::vector<double>& xs, const std::vector<int>& path = {0}) {
  std::vector<Value> v;
  for (double x : xs) v.push_back(N(x));
  return Tree::FromList(v, path);
}

// ---------------------------------------------------------------------------------------------------- test source node
// A palette-independent node that outputs a prepared tree (keyed by the node's text, which the .dflow file saves), so a
// reloaded graph finds its data again. It exists only inside the test binary.
inline std::map<std::string, Tree>& Sources() {
  static std::map<std::string, Tree> m;
  return m;
}

inline const char* SourceName() { return "SQ6 Test Source"; }

inline void EnsureSource() {
  static bool done = false;
  if (done) return;
  done = true;
  NodeDef d;
  d.name = SourceName();
  d.nick = "Src";
  d.category = "Test";
  d.subcategory = "Test";
  PortDef o;
  o.name = "Data";
  o.nick = "Data";
  o.kind = Kind::Any;
  d.outputs = {o};
  d.eval = [](EvalContext& c) {
    auto it = Sources().find(c.node.text);
    if (it == Sources().end()) return;
    if (c.outputs.empty()) c.outputs.resize(1);
    for (const Branch& b : it->second.branches)
      for (const Value& v : b.items) c.outputs[0].push_back({b.path, v});
  };
  Registry::Get().Add(d);
}

inline int NextKey() {
  static int k = 0;
  return ++k;
}

// ------------------------------------------------------------------------------------------------------------------ rig
struct Rig {
  Graph g;
  Node* node = nullptr;
  std::string type;

  Rig() { EnsureSource(); }
  explicit Rig(const std::string& t) : type(t) {
    EnsureSource();
    node = g.Add(t, 0, 0);
  }

  // Feeds a data tree into input `port` through a wire from a test source node.
  Node* Feed(int port, const Tree& t) {
    Node* s = g.Add(SourceName(), -220.f, 60.f * static_cast<float>(port));
    s->text = "k" + std::to_string(NextKey());
    Sources()[s->text] = t;
    g.Connect(s->id, 0, node->id, port);
    return s;
  }
  Node* FeedList(int port, const std::vector<Value>& items) { return Feed(port, Tree::FromList(items)); }
  Node* FeedNums(int port, const std::vector<double>& xs) { return Feed(port, Nums(xs)); }

  // A typed value on an unwired input (what the user types into the node).
  void Set(int port, const Value& v) {
    node->inputs[static_cast<size_t>(port)].user_value = v;
    node->inputs[static_cast<size_t>(port)].has_user_value = true;
  }

  void Solve() {
    g.MarkAllDirty();
    g.Solve(nullptr);
  }

  const Tree& Out(int i) const { return node->outputs[static_cast<size_t>(i)].data; }
  std::vector<Value> Items(int i) const { return Out(i).AllItems(); }
  std::vector<double> Numbers(int i) const {
    std::vector<double> r;
    for (const Value& v : Items(i)) {
      double x = 0;
      r.push_back(v.AsNumber(x) ? x : std::nan(""));
    }
    return r;
  }
  // The k-th item of an output, or a Null value / NaN when the output is shorter (a test must fail, not crash, when a component gives nothing).
  Value Item(int i, size_t k = 0) const {
    const std::vector<Value> v = Items(i);
    return k < v.size() ? v[k] : Value::Null();
  }
  double Num(int i, size_t k = 0) const {
    const std::vector<double> v = Numbers(i);
    return k < v.size() ? v[k] : std::nan("");
  }
  std::vector<std::string> Texts(int i) const {
    std::vector<std::string> r;
    for (const Value& v : Items(i)) r.push_back(v.AsText());
    return r;
  }

  // Saves the graph to .dflow text and loads it into a fresh graph; returns the rig around the reloaded node of the same type.
  std::unique_ptr<Rig> Reload(std::string* json_out = nullptr) const {
    std::unique_ptr<Rig> r(new Rig());
    r->type = type;
    const std::string json = g.ToJson();
    if (json_out) *json_out = json;
    std::string err;
    const bool ok = r->g.FromJson(json, err, false);
    if (!ok) return r;
    for (auto& n : r->g.Nodes()) if (n->type == type) { r->node = n.get(); break; }
    return r;
  }
};

// The palette is filled when the first graph exists (Graph's constructor registers the built-in components); do that here too.
inline const NodeDef* Palette(const std::string& type) {
  RegisterBuiltinNodes();
  return Registry::Get().Find(type);
}
inline bool InPalette(const std::string& type, const char* category, const char* subcategory) {
  const NodeDef* d = Palette(type);
  return d && d->category == category && d->subcategory == subcategory;
}
// The ports of a component by name, in order: "Name:kind:item|list|tree" for inputs.
inline std::string PortSignature(const std::vector<PortDef>& ports) {
  std::string s;
  for (const PortDef& p : ports) {
    if (!s.empty()) s += ", ";
    s += p.name + ":" + KindName(p.kind) + ":" + (p.access == Access::Item ? "item" : p.access == Access::List ? "list" : "tree");
  }
  return s;
}

// A tree as text for comparison: every branch path with its items, e.g. "{0}[1,5,9];{1}[2,6,10]".
inline std::string Dump(const Tree& t) {
  std::string s;
  for (const Branch& b : t.branches) {
    if (!s.empty()) s += ";";
    s += PathString(b.path) + "[";
    for (size_t i = 0; i < b.items.size(); ++i) s += (i ? "," : "") + b.items[i].AsText();
    s += "]";
  }
  return s;
}

// Runs `verify` on the rig and on the rig reloaded from its own .dflow text (the saved graph must hold the node again).
template <class F>
void BothWays(Rig& r, const std::string& what, F verify) {
  r.Solve();
  verify(r, what + " [solved]");
  std::string json;
  std::unique_ptr<Rig> again = r.Reload(&json);
  Chk(again->node != nullptr, what + ": the saved graph reloads and still holds the node");
  if (!again->node) return;
  again->Solve();
  verify(*again, what + " [after save and reload]");
}

inline bool SameNums(const std::vector<double>& got, const std::vector<double>& want, double tol = 1e-12) {
  if (got.size() != want.size()) return false;
  for (size_t i = 0; i < got.size(); ++i) if (!(std::fabs(got[i] - want[i]) <= tol)) return false;
  return true;
}

inline std::string Join(const std::vector<double>& xs) {
  std::string s = "[";
  char b[48];
  for (size_t i = 0; i < xs.size(); ++i) { std::snprintf(b, sizeof b, "%s%.12g", i ? ", " : "", xs[i]); s += b; }
  return s + "]";
}

inline bool PointIs(const Value& v, double x, double y, double z, double tol = 1e-12) {
  return v.kind == Kind::Point && Near(v.point.x, x, tol) && Near(v.point.y, y, tol) && Near(v.point.z, z, tol);
}

}  // namespace sq6n

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
