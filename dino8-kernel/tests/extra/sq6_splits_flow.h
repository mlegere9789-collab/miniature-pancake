// Helpers of the sq6_splits_*flow*.cpp tests: build a small Dino Flow graph around the component under test, solve it with the same
// solver the app uses (headless), save it to .dflow text, load that text into a new graph, and undo a settings change with the
// graph's own undo. The flow engine (dino8-app/src/flow without the editor) is compiled into the kernel test binary when the app
// sources sit next to the kernel (tests/CMakeLists.txt defines DINO8_TEST_HAS_FLOW_ENGINE).
//
// Oracle rule of these tests: every expected value is a literal or closed form written in the test (a count from a lattice
// formula, a Bezier point from the Bernstein form, a divergence-theorem volume from the mesh triangles, ...). Nothing is read back
// from the component to say what it should give. The settings a test types into ports are literals too, and what the reloaded graph
// holds is compared against those literals (not against the original graph).
#pragma once

#ifdef DINO8_TEST_HAS_FLOW_ENGINE

#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

#include "flow/FlowGraph.h"
#include "test_registry.h"

namespace sq6s {

using namespace dino8::flow;

inline void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }
inline bool Near(double a, double b, double tol = 1e-12) { return std::fabs(a - b) <= tol; }

inline Value N(double v) { return Value::Number(v); }
inline Value I(long long v) { return Value::Integer(v); }
inline Value B(bool v) { return Value::Boolean(v); }
inline Value P(double x, double y, double z) { return Value::Point(Point3d(x, y, z)); }
inline Value V(double x, double y, double z) { return Value::Vector(Vector3d(x, y, z)); }

// The first node of a graph with this component name, or null.
inline Node* FindType(Graph& g, const std::string& type) {
  for (auto& n : g.Nodes()) if (n->type == type) return n.get();
  return nullptr;
}

// A typed value on an unwired input (what the user types into the component).
inline void Type(Node* n, int port, const Value& v) {
  n->inputs[static_cast<size_t>(port)].user_value = v;
  n->inputs[static_cast<size_t>(port)].has_user_value = true;
}

// The wires the test asked for, as literals (component names and port numbers typed at each Link call), so that a reloaded graph can be checked against what the
// test wrote and not against the graph that was saved.
struct WireSpec {
  std::string from_type;
  int from_port;
  std::string to_type;
  int to_port;
};
inline std::vector<WireSpec>& WireLog() {
  static std::vector<WireSpec> log;
  return log;
}

inline void Link(Graph& g, Node* from, int fp, Node* to, int tp) {
  WireLog().push_back({from->type, fp, to->type, tp});
  const bool ok = g.Connect(from->id, fp, to->id, tp);
  Chk(ok, "the wire " + from->type + "[" + std::to_string(fp) + "] -> " + to->type + "[" + std::to_string(tp) + "] can be made");
}

inline void Solve(Graph& g) {
  g.MarkAllDirty();
  g.Solve(nullptr);
}

inline std::vector<Value> Items(const Node& n, int out) { return n.outputs[static_cast<size_t>(out)].data.AllItems(); }
inline double Num(const Node& n, int out, size_t k = 0) {
  const std::vector<Value> v = Items(n, out);
  double x = 0;
  return (k < v.size() && v[k].AsNumber(x)) ? x : std::nan("");
}
inline Value Item(const Node& n, int out, size_t k = 0) {
  const std::vector<Value> v = Items(n, out);
  return k < v.size() ? v[k] : Value::Null();
}

// The control points of a degree-1 (poly spline) curve value, and whether it is closed (the first point repeated at the end).
struct PolyPts {
  std::vector<Point3d> pts;
  bool closed = false;
  bool ok = false;
};
inline PolyPts ReadPoly(const Value& v) {
  PolyPts r;
  if (v.kind != Kind::Curve || !v.curve) return r;
  const ON_NurbsCurve& nc = v.curve->raw();
  if (nc.Degree() != 1) return r;
  for (int i = 0; i < nc.CVCount(); ++i) {
    ON_3dPoint p;
    nc.GetCV(i, p);
    r.pts.push_back(Point3d(p.x, p.y, p.z));
  }
  if (r.pts.size() >= 3 && r.pts.front().DistanceTo(r.pts.back()) < 1e-12) {
    r.pts.pop_back();
    r.closed = true;
  }
  r.ok = true;
  return r;
}

// Signed volume of a closed mesh by the divergence theorem, written out over the raw triangles and quads (a quad as two triangles).
inline double MeshVolume(const dino8::kernel::Mesh& m) {
  const ON_Mesh& raw = m.raw();
  double vol = 0;
  auto tet = [&](int a, int b, int c) {
    const ON_3fPoint &p = raw.m_V[a], &q = raw.m_V[b], &r = raw.m_V[c];
    vol += (p.x * (q.y * r.z - q.z * r.y) - p.y * (q.x * r.z - q.z * r.x) + p.z * (q.x * r.y - q.y * r.x)) / 6.0;
  };
  for (int i = 0; i < raw.FaceCount(); ++i) {
    const ON_MeshFace& f = raw.m_F[i];
    tet(f.vi[0], f.vi[1], f.vi[2]);
    if (f.IsQuad()) tet(f.vi[0], f.vi[2], f.vi[3]);
  }
  return vol;
}

// One setting typed into a port of one component of the graph: what the test typed (a literal) and where.
struct Typed {
  const char* type;
  int port;
  Value value;
};

inline bool SameValue(const Value& a, const Value& b) {
  if (a.kind != b.kind) return false;
  switch (a.kind) {
    case Kind::Number: case Kind::Integer: case Kind::Boolean: return a.num == b.num;
    case Kind::Point: case Kind::Vector: return a.point.x == b.point.x && a.point.y == b.point.y && a.point.z == b.point.z;
    case Kind::Text: return a.text == b.text;
    default: return false;
  }
}

// A graph built by the test. `settings_on` false builds the same graph with every typed setting left at its default (the
// negative control: the closed-form check must fail on that one).
using Builder = std::function<Node*(Graph& g, bool settings_on)>;
// Empty string when every closed-form check holds, else a description of the first deviation.
using Verifier = std::function<std::string(const Node& under_test)>;

// The common frame of the "node saves and reloads with its settings intact" rows:
//  1. the solved graph satisfies the closed form;
//  2. an editor state (position, preview flag) is set, the graph saved to .dflow text and loaded into a NEW graph: same node and
//     wire counts, every typed setting equal to the literal the test typed (exactly), the editor state kept;
//  3. the loaded graph solves to the closed form again;
//  4. negative control: the same graph with the settings at their defaults does NOT satisfy the closed form;
//  5. undo: Snapshot, change one typed setting, the closed form is lost; Undo restores the literal and the closed form; Redo
//     changes it again.
inline void SaveReloadRow(const std::string& label, const Builder& build, const Verifier& verify, const std::vector<Typed>& typed,
                          const Typed& changed_to) {
  Graph a;
  WireLog().clear();
  Node* under = build(a, true);
  Chk(under != nullptr, label + ": the component is in the palette");
  if (!under) return;
  // Three more components stand beside the graph, unwired, with typed settings that need all their digits (1/3, 0.1 + 0.2 = 0.30000000000000004, 2/3), an
  // integer, and a position that a short decimal text cannot hold (1234.5678 as a float needs 8 digits): they must all come back exactly.
  const double third = 1.0 / 3.0, tenth_sum = 0.1 + 0.2;
  Node* ring = a.Add("Curve Circle", 1234.5678f, -0.0123456789f);
  Node* spoke = a.Add("Curve Line", 900.f, 100.f);
  Node* flag = a.Add("Set Spline Cyclic", 900.f, 200.f);
  if (ring && spoke && flag) {
    Type(ring, 0, I(7));
    Type(ring, 1, N(third));
    Type(spoke, 0, I(1));
    Type(spoke, 1, P(third, 2.0 / 3.0, tenth_sum));
    Type(spoke, 3, V(2.0 / 3.0, third, tenth_sum));
    Type(spoke, 4, N(tenth_sum));
    Type(flag, 1, B(true));
  }
  Chk(ring && spoke && flag, label + ": the three probe components are in the palette");
  // A wire that does not run from output 0 to input 0 (all wires of the graphs the tests build do): Spline Parameter's third output (Index, an integer) into Subdivide Curve's
  // second input (Cuts, an integer): output 2 -> input 1. Loading must keep both port numbers.
  Node* indexer = a.Add("Spline Parameter", 1100.f, 0.f);
  Node* cutter = a.Add("Subdivide Curve", 1100.f, 100.f);
  Chk(indexer && cutter, label + ": the two probe components of the second wire are in the palette");
  if (indexer && cutter) Link(a, indexer, 2, cutter, 1);
  const std::vector<WireSpec> wanted = WireLog();
  Solve(a);
  const std::string before = verify(*under);
  Chk(before.empty(), label + ": closed form before saving" + (before.empty() ? "" : " (" + before + ")"));

  under->x = 123.5f;
  under->y = -45.25f;
  under->preview = false;
  const size_t node_count = a.Nodes().size(), wire_count = a.Wires().size();
  const std::string text = a.ToJson();

  Graph b;
  std::string err;
  const bool loaded = b.FromJson(text, err, false);
  Chk(loaded, label + ": the saved text loads into a new graph" + (err.empty() ? "" : " (" + err + ")"));
  Chk(b.Nodes().size() == node_count && b.Wires().size() == wire_count,
      label + ": the new graph holds " + std::to_string(node_count) + " nodes and " + std::to_string(wire_count) + " wires");
  Node* again = FindType(b, under->type);
  Chk(again != nullptr, label + ": the reloaded graph holds the component");
  if (!again) return;
  Chk(again->x == 123.5f && again->y == -45.25f && !again->preview && again->enabled, label + ": position (123.5, -45.25) and the preview flag survive");
  // the wires the test made, by component name and port numbers (typed in the test at each Link call)
  for (const WireSpec& w : wanted) {
    bool found = false;
    for (const Wire& x : b.Wires()) {
      const Node* f = b.Find(x.from);
      const Node* t = b.Find(x.to);
      found = found || (f && t && f->type == w.from_type && t->type == w.to_type && x.from_port == w.from_port && x.to_port == w.to_port);
    }
    Chk(found, label + ": the wire " + w.from_type + "[" + std::to_string(w.from_port) + "] -> " + w.to_type + "[" + std::to_string(w.to_port) + "] is in the reloaded graph with its ports");
  }
  // the probes: exact values and the awkward position
  Node* ring2 = nullptr;
  Node* spoke2 = nullptr;
  Node* flag2 = nullptr;
  for (auto& nn : b.Nodes()) {
    if (nn->type == "Curve Circle" && nn->x == 1234.5678f) ring2 = nn.get();
    if (nn->type == "Curve Line" && nn->x == 900.f && nn->y == 100.f) spoke2 = nn.get();
    if (nn->type == "Set Spline Cyclic" && nn->x == 900.f && nn->y == 200.f) flag2 = nn.get();
  }
  Chk(ring2 && ring2->y == -0.0123456789f, label + ": a position of 1234.5678 and -0.0123456789 (floats) comes back to the same floats");
  if (ring && spoke && flag) {
    Chk(ring2 && ring2->inputs[0].has_user_value && SameValue(ring2->inputs[0].user_value, I(7)) && SameValue(ring2->inputs[1].user_value, N(third)), label + ": an integer and the number 1/3 come back exactly");
    Chk(spoke2 && SameValue(spoke2->inputs[0].user_value, I(1)) && SameValue(spoke2->inputs[1].user_value, P(third, 2.0 / 3.0, tenth_sum)) && SameValue(spoke2->inputs[3].user_value, V(2.0 / 3.0, third, tenth_sum)) &&
            SameValue(spoke2->inputs[4].user_value, N(tenth_sum)),
        label + ": a point, a vector and numbers with 17 significant digits (1/3, 2/3, 0.1 + 0.2) come back exactly");
    Chk(flag2 && flag2->inputs[1].has_user_value && SameValue(flag2->inputs[1].user_value, B(true)), label + ": a typed true comes back");
  }
  for (const Typed& t : typed) {
    Node* n = FindType(b, t.type);
    const bool ok = n && n->inputs[static_cast<size_t>(t.port)].has_user_value && SameValue(n->inputs[static_cast<size_t>(t.port)].user_value, t.value);
    Chk(ok, label + ": typed setting " + t.type + " input " + std::to_string(t.port) + " is kept exactly");
  }
  Solve(b);
  const std::string after = verify(*again);
  Chk(after.empty(), label + ": closed form after save and reload" + (after.empty() ? "" : " (" + after + ")"));

  Graph c;
  Node* plain = build(c, false);
  Solve(c);
  Chk(plain && !verify(*plain).empty(), label + ": negative control, with the settings at their defaults the closed form is not met");

  b.Snapshot();
  Node* nb = FindType(b, changed_to.type);
  Type(nb, changed_to.port, changed_to.value);
  Solve(b);
  Chk(!verify(*FindType(b, under->type)).empty(), label + ": changing the setting after the snapshot changes the output");
  Chk(b.CanUndo() && b.Undo(), label + ": graph undo has a step");
  Solve(b);
  Node* restored = FindType(b, changed_to.type);
  const Typed* orig = nullptr;
  for (const Typed& t : typed) if (std::string(t.type) == changed_to.type && t.port == changed_to.port) orig = &t;
  Chk(orig && restored && SameValue(restored->inputs[static_cast<size_t>(changed_to.port)].user_value, orig->value),
      label + ": one undo restores the typed literal exactly");
  Chk(verify(*FindType(b, under->type)).empty(), label + ": one undo restores the closed-form output");
  Chk(b.CanRedo() && b.Redo(), label + ": graph redo has a step");
  Solve(b);
  Chk(!verify(*FindType(b, under->type)).empty(), label + ": redo applies the change again");
}

inline std::string Fmt(double x) {
  char buf[48];
  std::snprintf(buf, sizeof buf, "%.12g", x);
  return buf;
}

// Collects the first failure of a series of closed-form comparisons.
struct Why {
  std::string first;
  void Num(const char* what, double got, double want, double tol = 1e-12) {
    if (first.empty() && !(std::fabs(got - want) <= tol)) first = std::string(what) + " is " + Fmt(got) + ", expected " + Fmt(want);
  }
  void Is(const char* what, bool ok) {
    if (first.empty() && !ok) first = what;
  }
};

}  // namespace sq6s

#endif  // DINO8_TEST_HAS_FLOW_ENGINE
