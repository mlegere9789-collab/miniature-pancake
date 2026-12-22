// Params, Maths, Sets/Lists node categories.
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <random>

#include "flow/FlowGraph.h"

namespace dino8::flow {

// Defined in FlowNodesRows3.cpp: parses a path written as text, such as {0;1;3}.
bool ParseFlowPathText(const std::string& text, std::vector<int>& out);

namespace {

PortDef In(std::string name, Kind k, Access acc = Access::Item, Value def = Value::Null(), bool optional = false) {
  PortDef p; p.name = name; p.nick = name; p.kind = k; p.access = acc; p.def = std::move(def); p.optional = optional; return p;
}
PortDef Out(std::string name, Kind k) { PortDef p; p.name = name; p.nick = name; p.kind = k; return p; }

void AddParams() {
  Registry& r = Registry::Get();
  {
    NodeDef d; d.name = "Number Slider"; d.nick = "Slider"; d.category = "Params"; d.subcategory = "Input";
    d.description = "A draggable numeric value.";
    d.outputs = {Out("N", Kind::Number)};
    d.special = NodeDef::Special::Slider;
    d.body_width = 180;
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Panel"; d.nick = "Panel"; d.category = "Params"; d.subcategory = "Input";
    d.description = "Displays or supplies a block of text.";
    d.outputs = {Out("Text", Kind::Text)};
    d.special = NodeDef::Special::Panel;
    d.body_width = 160;
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Boolean Toggle"; d.nick = "Toggle"; d.category = "Params"; d.subcategory = "Input";
    d.description = "A True/False value.";
    d.outputs = {Out("B", Kind::Boolean)};
    d.special = NodeDef::Special::Toggle;
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Colour Swatch"; d.nick = "Colour"; d.category = "Params"; d.subcategory = "Input";
    d.description = "An RGB colour.";
    d.outputs = {Out("Colour", Kind::Colour)};
    d.special = NodeDef::Special::Colour;
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Construct Point"; d.nick = "Pt"; d.category = "Vector"; d.subcategory = "Point";
    d.inputs = {In("X", Kind::Number, Access::Item, Value::Number(0)), In("Y", Kind::Number, Access::Item, Value::Number(0)), In("Z", Kind::Number, Access::Item, Value::Number(0))};
    d.outputs = {Out("Pt", Kind::Point)};
    d.eval = [](EvalContext& c) { c.Out(0, Value::Point(Point3d(c.Num(0), c.Num(1), c.Num(2)))); };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Referenced Point"; d.nick = "RefPt"; d.category = "Params"; d.subcategory = "Geometry";
    d.description = "References a Point object in the document by id.";
    d.outputs = {Out("Pt", Kind::Point)};
    d.special = NodeDef::Special::Reference;
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Referenced Curve"; d.nick = "RefCrv"; d.category = "Params"; d.subcategory = "Geometry";
    d.description = "References a Curve object in the document by id.";
    d.outputs = {Out("Crv", Kind::Curve)};
    d.special = NodeDef::Special::Reference;
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Referenced Surface"; d.nick = "RefSrf"; d.category = "Params"; d.subcategory = "Geometry";
    d.description = "References a Surface/Brep object in the document by id.";
    d.outputs = {Out("Srf", Kind::Surface)};
    d.special = NodeDef::Special::Reference;
    r.Add(d);
  }
}

void AddMaths() {
  Registry& r = Registry::Get();
  auto binop = [&](const char* name, const char* nick, std::function<double(double, double)> f) {
    NodeDef d; d.name = name; d.nick = nick; d.category = "Maths"; d.subcategory = "Operators";
    d.inputs = {In("A", Kind::Number, Access::Item, Value::Number(0)), In("B", Kind::Number, Access::Item, Value::Number(0))};
    d.outputs = {Out("Result", Kind::Number)};
    d.eval = [f](EvalContext& c) { c.Out(0, Value::Number(f(c.Num(0), c.Num(1)))); };
    r.Add(d);
  };
  binop("Addition", "A+B", [](double a, double b) { return a + b; });
  binop("Subtraction", "A-B", [](double a, double b) { return a - b; });
  binop("Multiplication", "A*B", [](double a, double b) { return a * b; });
  binop("Division", "A/B", [](double a, double b) { return b != 0 ? a / b : 0.0; });
  binop("Power", "A^B", [](double a, double b) { return std::pow(a, b); });
  binop("Modulus", "A%B", [](double a, double b) { return b != 0 ? std::fmod(a, b) : 0.0; });
  binop("Minimum", "Min", [](double a, double b) { return std::min(a, b); });
  binop("Maximum", "Max", [](double a, double b) { return std::max(a, b); });

  auto unary = [&](const char* name, const char* nick, std::function<double(double)> f) {
    NodeDef d; d.name = name; d.nick = nick; d.category = "Maths"; d.subcategory = "Trig";
    d.inputs = {In("X", Kind::Number, Access::Item, Value::Number(0))};
    d.outputs = {Out("Result", Kind::Number)};
    d.eval = [f](EvalContext& c) { c.Out(0, Value::Number(f(c.Num(0)))); };
    r.Add(d);
  };
  unary("Sine", "Sin", [](double x) { return std::sin(x); });
  unary("Cosine", "Cos", [](double x) { return std::cos(x); });
  unary("Tangent", "Tan", [](double x) { return std::tan(x); });
  unary("Absolute", "Abs", [](double x) { return std::fabs(x); });
  unary("Negate", "Neg", [](double x) { return -x; });
  unary("Sqrt", "Sqrt", [](double x) { return x >= 0 ? std::sqrt(x) : 0.0; });
  unary("Radians", "Rad", [](double x) { return x * ON_PI / 180.0; });
  unary("Degrees", "Deg", [](double x) { return x * 180.0 / ON_PI; });

  {
    NodeDef d; d.name = "Range"; d.nick = "Range"; d.category = "Maths"; d.subcategory = "Sequence";
    d.description = "Divides a numeric domain into Steps equal segments and returns the Steps + 1 numbers that bound them, both Domain Start and Domain End included.";
    d.inputs = {In("Domain Start", Kind::Number, Access::Item, Value::Number(0)), In("Domain End", Kind::Number, Access::Item, Value::Number(10)), In("Steps", Kind::Integer, Access::Item, Value::Integer(10))};
    d.outputs = {Out("Range", Kind::Number)};
    d.eval = [](EvalContext& c) {
      const double a = c.Num(0), b = c.Num(1);
      // Grasshopper's Range returns Steps + 1 numbers (the Steps segments' end points plus the start), so
      // Range(0, 1, 10) is 0, 0.1, ... 1: eleven values. Steps is clamped to [1, 99999] so the list never
      // exceeds 100000 items: it can come straight from a .dflow file's JSON, and an unbounded count would force
      // unbounded allocation/looping here, the same bug class already fixed for RunSolverNode's
      // gene_count/Population/Generations.
      const int n = std::clamp(c.Int(2), 1, 99999);
      std::vector<Value> out;
      for (int i = 0; i <= n; ++i) out.push_back(Value::Number(i == n ? b : a + (b - a) * i / n));
      c.OutList(0, out);
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Series"; d.nick = "Series"; d.category = "Maths"; d.subcategory = "Sequence";
    d.description = "Count numbers Start, Start + Step, Start + 2 Step, ... (each worked out as Start + Step x index, so no error builds up along the list). A Count of 0 or less gives an empty list; Count is limited to 100000.";
    d.inputs = {In("Start", Kind::Number, Access::Item, Value::Number(0)), In("Step", Kind::Number, Access::Item, Value::Number(1)), In("Count", Kind::Integer, Access::Item, Value::Integer(10))};
    d.outputs = {Out("Series", Kind::Number)};
    d.eval = [](EvalContext& c) {
      const double a = c.Num(0), s = c.Num(1);
      const int n = std::clamp(c.Int(2), 0, 100000);
      std::vector<Value> out;
      for (int i = 0; i < n; ++i) out.push_back(Value::Number(a + s * i));
      c.OutList(0, out);
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Random"; d.nick = "Rand"; d.category = "Maths"; d.subcategory = "Sequence";
    d.inputs = {In("Domain Start", Kind::Number, Access::Item, Value::Number(0)), In("Domain End", Kind::Number, Access::Item, Value::Number(1)),
                In("Count", Kind::Integer, Access::Item, Value::Integer(10)), In("Seed", Kind::Integer, Access::Item, Value::Integer(1))};
    d.outputs = {Out("Random", Kind::Number)};
    d.eval = [](EvalContext& c) {
      std::mt19937 rng(static_cast<unsigned>(c.Int(3)));
      std::uniform_real_distribution<double> dist(c.Num(0), c.Num(1));
      const int n = std::clamp(c.Int(2), 0, 100000);
      std::vector<Value> out;
      for (int i = 0; i < n; ++i) out.push_back(Value::Number(dist(rng)));
      c.OutList(0, out);
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Remap Numbers"; d.nick = "ReMap"; d.category = "Maths"; d.subcategory = "Domain";
    d.description = "Maps Value linearly from the source domain (Source Min to Source Max) to the target domain (Target Min to Target Max): Source Min gives Target Min and Source Max gives Target Max. Either domain may run backwards. "
                    "A Value outside the source domain is extrapolated, not clamped. A source domain of zero width gives Target Min.";
    d.inputs = {In("Value", Kind::Number, Access::Item, Value::Number(0)), In("Source Min", Kind::Number, Access::Item, Value::Number(0)),
                In("Source Max", Kind::Number, Access::Item, Value::Number(1)), In("Target Min", Kind::Number, Access::Item, Value::Number(0)),
                In("Target Max", Kind::Number, Access::Item, Value::Number(1))};
    d.outputs = {Out("Mapped", Kind::Number)};
    d.eval = [](EvalContext& c) {
      const double v = c.Num(0), s0 = c.Num(1), s1 = c.Num(2), t0 = c.Num(3), t1 = c.Num(4);
      const double t = (s1 != s0) ? (v - s0) / (s1 - s0) : 0.0;
      c.Out(0, Value::Number(t0 + t * (t1 - t0)));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Expression"; d.nick = "Expr"; d.category = "Maths"; d.subcategory = "Script";
    d.description = "Evaluates an arithmetic expression; x, y, z refer to A, B, C.";
    d.inputs = {In("x", Kind::Number, Access::Item, Value::Number(0)), In("y", Kind::Number, Access::Item, Value::Number(0)), In("z", Kind::Number, Access::Item, Value::Number(0))};
    d.outputs = {Out("Result", Kind::Number)};
    d.special = NodeDef::Special::Expression;
    r.Add(d);
  }
}

void AddSets() {
  Registry& r = Registry::Get();
  {
    NodeDef d; d.name = "List Item"; d.nick = "Item"; d.category = "Sets"; d.subcategory = "List";
    d.description = "The item at position Index of a list (counting from 0). An Index that is not a whole number is rounded to the nearest whole number (halves away from zero). With Wrap on (the default) the index wraps round the list: "
                    "-1 is the last item, the length of the list is the first item again (index modulo the length, never negative). With Wrap off an Index outside 0 to length - 1 gives no item and a warning. An empty list gives no item. "
                    "A list of indices gives the matching list of items, in order.";
    d.inputs = {In("List", Kind::Any, Access::List), In("Index", Kind::Integer, Access::Item, Value::Integer(0)), In("Wrap", Kind::Boolean, Access::Item, Value::Boolean(true))};
    d.outputs = {Out("Item", Kind::Any)};
    d.eval = [](EvalContext& c) {
      const std::vector<Value>& l = c.List(0);
      if (l.empty()) return;
      int i = c.Int(1);
      const bool wrap = c.Bool(2, true);
      if (wrap) { i %= static_cast<int>(l.size()); if (i < 0) i += static_cast<int>(l.size()); }
      else if (i < 0 || i >= static_cast<int>(l.size())) { c.Warn("The index is outside the list"); return; }
      c.Out(0, l[static_cast<size_t>(i)]);
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "List Length"; d.nick = "Len"; d.category = "Sets"; d.subcategory = "List";
    d.description = "The number of items in a list. Every item counts, whatever its kind and also when it repeats an earlier one. A tree gives one length per branch, at the path of that branch, in the order of its branches; "
                    "a plain list is the single branch {0}, and nothing wired in gives the single length 0.";
    d.inputs = {In("List", Kind::Any, Access::Tree)};
    d.outputs = {Out("Length", Kind::Integer)};
    d.eval = [](EvalContext& c) {
      const Tree* t = c.TreeIn(0);
      if (!t || t->branches.empty()) { c.Out(0, Value::Integer(0)); return; }
      c.outputs.resize(1);
      for (const Branch& b : t->branches) c.outputs[0].push_back({b.path, Value::Integer(static_cast<long long>(b.items.size()))});
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Reverse List"; d.nick = "Rev"; d.category = "Sets"; d.subcategory = "List";
    d.description = "Puts the items of the list in the opposite order (last first). The list is the one in branch {0}; the result goes to branch {0}.";
    d.inputs = {In("List", Kind::Any, Access::List)};
    d.outputs = {Out("Reversed", Kind::Any)};
    d.eval = [](EvalContext& c) { std::vector<Value> l = c.List(0); std::reverse(l.begin(), l.end()); c.OutList(0, l); };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Shift List"; d.nick = "Shift"; d.category = "Sets"; d.subcategory = "List";
    d.inputs = {In("List", Kind::Any, Access::List), In("Shift", Kind::Integer, Access::Item, Value::Integer(1)), In("Wrap", Kind::Boolean, Access::Item, Value::Boolean(true))};
    d.outputs = {Out("List", Kind::Any)};
    d.eval = [](EvalContext& c) {
      std::vector<Value> l = c.List(0);
      if (l.empty()) { c.OutList(0, l); return; }
      int s = c.Int(1) % static_cast<int>(l.size());
      if (s < 0) s += static_cast<int>(l.size());
      if (!c.Bool(2, true) && s == 0) { c.OutList(0, l); return; }
      std::rotate(l.begin(), l.begin() + (static_cast<long>(l.size()) - s), l.end());
      c.OutList(0, l);
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Sort List"; d.nick = "Sort"; d.category = "Sets"; d.subcategory = "List";
    d.description = "Orders the Keys from the smallest to the largest and carries the optional Values along: Sorted Values holds, in the same order, the value that sat at each key's position (a Values list shorter than Keys "
                    "gives a shorter list, a longer one has its extra items ignored). Keys that are equal keep their input order. A key that is not a number, or not-a-number, is flagged and gives no output.";
    d.inputs = {In("Keys", Kind::Number, Access::List), In("Values", Kind::Any, Access::List, Value::Null(), true)};
    d.outputs = {Out("Sorted Keys", Kind::Number), Out("Sorted Values", Kind::Any)};
    d.eval = [](EvalContext& c) {
      std::vector<Value> keys = c.List(0);
      std::vector<Value> vals = c.List(1);
      std::vector<double> kd(keys.size(), 0.0);
      for (size_t i = 0; i < keys.size(); ++i) {
        if (!keys[i].AsNumber(kd[i]) || std::isnan(kd[i])) { c.Fail("Every key must be a number (not-a-number cannot be ordered)"); return; }
      }
      std::vector<size_t> idx(keys.size());
      for (size_t i = 0; i < idx.size(); ++i) idx[i] = i;
      // Stable: keys that are equal keep their input order, so the values that travel with them come out in input order too.
      std::stable_sort(idx.begin(), idx.end(), [&](size_t a, size_t b) { return kd[a] < kd[b]; });
      std::vector<Value> sk, sv;
      for (size_t i : idx) { sk.push_back(keys[i]); if (i < vals.size()) sv.push_back(vals[i]); }
      c.OutList(0, sk);
      c.OutList(1, sv);
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Cull Pattern"; d.nick = "Cull"; d.category = "Sets"; d.subcategory = "List";
    d.inputs = {In("List", Kind::Any, Access::List), In("Pattern", Kind::Boolean, Access::List)};
    d.outputs = {Out("List", Kind::Any)};
    d.eval = [](EvalContext& c) {
      const std::vector<Value>& l = c.List(0);
      const std::vector<Value>& pat = c.List(1);
      std::vector<Value> out;
      if (pat.empty()) { c.OutList(0, l); return; }
      for (size_t i = 0; i < l.size(); ++i) { bool keep; pat[i % pat.size()].AsBool(keep); if (keep) out.push_back(l[i]); }
      c.OutList(0, out);
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Partition List"; d.nick = "Partition"; d.category = "Sets"; d.subcategory = "List";
    d.description = "Cuts the list in branch {0} into consecutive chunks of Size items, one branch per chunk: {0;0}, {0;1}, ... and the last one holds what is left over. "
                    "A Size of 0 or less counts as 1. An empty list gives no branches.";
    d.inputs = {In("List", Kind::Any, Access::List), In("Size", Kind::Integer, Access::Item, Value::Integer(3))};
    d.outputs = {Out("Chunk", Kind::Any)};
    d.eval = [](EvalContext& c) {
      const std::vector<Value>& l = c.List(0);
      const int size = std::max(1, c.Int(1));
      int branch = 0;
      for (size_t i = 0; i < l.size(); i += static_cast<size_t>(size)) {
        for (size_t k = i; k < l.size() && k < i + static_cast<size_t>(size); ++k) {
          std::vector<int> p = c.path; p.push_back(branch);
          c.outputs.resize(1);
          c.outputs[0].push_back({p, l[k]});
        }
        ++branch;
      }
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Flatten Tree"; d.nick = "Flatten"; d.category = "Sets"; d.subcategory = "Tree";
    d.description = "Moves every item of a tree into one branch, keeping their order. The branch is {0}, or the path given as text such as {2;1}.";
    d.inputs = {In("Tree", Kind::Any, Access::Tree), In("Path", Kind::Text, Access::Item, Value::Null(), true)};
    d.outputs = {Out("List", Kind::Any)};
    d.eval = [](EvalContext& c) {
      const Tree* t = c.TreeIn(0);
      if (!t) return;
      std::vector<int> path = {0};
      if (c.Has(1)) {
        std::vector<int> parsed;
        if (!ParseFlowPathText(c.Text(1), parsed)) { c.Fail("Not a path: expected indices between braces such as {0;1;3}"); return; }
        path = parsed;
      }
      c.outputs.resize(1);
      for (const Value& v : t->AllItems()) c.outputs[0].push_back({path, v});
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Graft Tree"; d.nick = "Graft"; d.category = "Sets"; d.subcategory = "Tree";
    d.inputs = {In("Tree", Kind::Any, Access::Tree)};
    d.outputs = {Out("Tree", Kind::Any)};
    d.eval = [](EvalContext& c) {
      if (!c.TreeIn(0)) return;
      Tree g = c.TreeIn(0)->Grafted();
      c.outputs.resize(1);
      for (const Branch& b : g.branches) for (const Value& v : b.items) c.outputs[0].push_back({b.path, v});
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Simplify Tree"; d.nick = "Simplify"; d.category = "Sets"; d.subcategory = "Tree";
    d.description = "Removes the leading path indices that every branch shares ({0;0;0} and {0;0;1} become {0} and {1}); the items and their order are not changed. "
                    "A tree with a single branch gets the path {0}. Branches that have nothing in common keep their paths, a branch whose whole path is the shared prefix keeps its path, and a branch with an empty path gets {0}.";
    d.inputs = {In("Tree", Kind::Any, Access::Tree)};
    d.outputs = {Out("Tree", Kind::Any)};
    d.eval = [](EvalContext& c) {
      if (!c.TreeIn(0)) return;
      Tree g = c.TreeIn(0)->Simplified();
      c.outputs.resize(1);
      for (const Branch& b : g.branches) for (const Value& v : b.items) c.outputs[0].push_back({b.path, v});
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Merge"; d.nick = "Merge"; d.category = "Sets"; d.subcategory = "List";
    d.inputs = {In("A", Kind::Any, Access::List), In("B", Kind::Any, Access::List)};
    d.outputs = {Out("Result", Kind::Any)};
    d.eval = [](EvalContext& c) {
      std::vector<Value> out = c.List(0);
      const std::vector<Value>& b = c.List(1);
      out.insert(out.end(), b.begin(), b.end());
      c.OutList(0, out);
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Entwine"; d.nick = "Entwine"; d.category = "Sets"; d.subcategory = "Tree";
    d.inputs = {In("A", Kind::Any, Access::List), In("B", Kind::Any, Access::List, Value::Null(), true)};
    d.outputs = {Out("Result", Kind::Any)};
    d.eval = [](EvalContext& c) {
      c.outputs.resize(1);
      const std::vector<Value>& a = c.List(0);
      const std::vector<Value>& b = c.List(1);
      std::vector<int> pa = c.path; pa.push_back(0);
      std::vector<int> pb = c.path; pb.push_back(1);
      for (const Value& v : a) c.outputs[0].push_back({pa, v});
      for (const Value& v : b) c.outputs[0].push_back({pb, v});
    };
    r.Add(d);
  }
}

}  // namespace

void RegisterCoreNodes() {
  AddParams();
  AddMaths();
  AddSets();
}

}  // namespace dino8::flow
