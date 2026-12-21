// Register-row nodes (squad "flow", wave 17): colour splitting, tree merging and a signed angle about an axis. Every behaviour has a headless oracle
// in dino8-kernel/tests/extra/sq17_flow_*.cpp (a closed form, the published sRGB/HSL conversion, or a hand-worked example), never read back from
// this file. Where a description leaves a corner open, the choice made is stated in the node's description.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "flow/FlowGraph.h"

namespace dino8::flow {

namespace {

PortDef In(std::string name, Kind k, Access acc = Access::Item, Value def = Value::Null(), bool optional = false) {
  PortDef p; p.name = name; p.nick = name; p.kind = k; p.access = acc; p.def = std::move(def); p.optional = optional; return p;
}
PortDef Out(std::string name, Kind k) { PortDef p; p.name = name; p.nick = name; p.kind = k; return p; }

constexpr double kPi = 3.14159265358979323846;

// One output tree from several input trees: the items of every branch of input 0, then input 1, ..., appended to the output branch of the same path
// (created when the path is met first); branches come out in the order their paths first appear.
void MergeTrees(EvalContext& c, int n_inputs) {
  c.outputs.resize(1);
  std::vector<std::vector<int>> order;
  std::vector<std::vector<Value>> items;
  for (int i = 0; i < n_inputs; ++i) {
    const Tree* t = c.TreeIn(i);
    if (!t) continue;
    for (const Branch& b : t->branches) {
      if (b.items.empty()) continue;
      size_t at = 0;
      while (at < order.size() && order[at] != b.path) ++at;
      if (at == order.size()) { order.push_back(b.path); items.emplace_back(); }
      items[at].insert(items[at].end(), b.items.begin(), b.items.end());
    }
  }
  for (size_t k = 0; k < order.size(); ++k)
    for (const Value& v : items[k]) c.outputs[0].push_back({order[k], v});
}

void AddMerge(const char* name, const char* nick, int n, const char* what) {
  NodeDef d; d.name = name; d.nick = nick; d.category = "Sets"; d.subcategory = "Tree";
  d.description = std::string("Merges ") + what + " into one list or tree. Every branch of every input is carried over with its path: the items of the first input come first, then those of the second, and so on, and branches "
                  "with the same path are joined into one branch in that order. Branches come out in the order their paths first appear; an input with nothing in it adds nothing. "
                  "Lists (one branch, path {0}) therefore give one list of all the items in input order.";
  static const char* kNames[] = {"A", "B", "C", "D", "E", "F", "G", "H"};
  for (int i = 0; i < n; ++i) d.inputs.push_back(In(kNames[i], Kind::Any, Access::Tree, Value::Null(), true));
  d.outputs = {Out("Result", Kind::Any)};
  d.eval = [n](EvalContext& c) { MergeTrees(c, n); };
  Registry::Get().Add(d);
}

}  // namespace

void RegisterSq17FlowNodes() {
  Registry& r = Registry::Get();
  AddMerge("Merge 3", "Merge3", 3, "three inputs");
  AddMerge("Merge 8", "Merge8", 8, "up to eight inputs");
  {
    NodeDef d; d.name = "Split ARGB"; d.nick = "ARGB"; d.category = "Display"; d.subcategory = "Colour";
    d.description = "Splits a colour into alpha, red, green and blue channels, each a whole number from 0 to 255: the stored fraction (clamped to 0..1) times 255, rounded to the nearest whole number, halves away from zero. "
                    "It undoes Colour ARGB: a colour made from whole channels splits back into the same channels. A channel that is not a number is flagged and gives no output.";
    d.inputs = {In("Colour", Kind::Colour, Access::Item, Value::ColourV(Colour{0.f, 0.f, 0.f, 1.f}))};
    d.outputs = {Out("Alpha", Kind::Number), Out("Red", Kind::Number), Out("Green", Kind::Number), Out("Blue", Kind::Number)};
    d.eval = [](EvalContext& c) {
      Colour col;
      if (!c.In(0).AsColour(col)) { c.Fail("The input is not a colour"); return; }
      if (std::isnan(col.r) || std::isnan(col.g) || std::isnan(col.b) || std::isnan(col.a)) { c.Fail("A channel of the colour is not a number"); return; }
      auto ch = [](float f) { return static_cast<double>(std::lround(std::clamp(static_cast<double>(f), 0.0, 1.0) * 255.0)); };
      c.Out(0, Value::Number(ch(col.a)));
      c.Out(1, Value::Number(ch(col.r)));
      c.Out(2, Value::Number(ch(col.g)));
      c.Out(3, Value::Number(ch(col.b)));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Split AHSL"; d.nick = "AHSL"; d.category = "Display"; d.subcategory = "Colour";
    d.description = "Splits a colour into alpha, hue, saturation and lightness, each from 0 to 1, by the standard HSL conversion of the clamped red, green and blue fractions: L = (max + min) / 2, "
                    "S = (max - min) / (1 - |2 L - 1|), and the hue is the position on the colour wheel as a fraction of a turn (red 0, yellow 1/6, green 1/3, cyan 1/2, blue 2/3, magenta 5/6). "
                    "A grey (max = min) has hue 0 and saturation 0; black and white have saturation 0. Alpha is the colour's opacity clamped to 0..1. It undoes Colour HSL. A channel that is not a number is flagged.";
    d.inputs = {In("Colour", Kind::Colour, Access::Item, Value::ColourV(Colour{0.f, 0.f, 0.f, 1.f}))};
    d.outputs = {Out("Alpha", Kind::Number), Out("Hue", Kind::Number), Out("Saturation", Kind::Number), Out("Lightness", Kind::Number)};
    d.eval = [](EvalContext& c) {
      Colour col;
      if (!c.In(0).AsColour(col)) { c.Fail("The input is not a colour"); return; }
      if (std::isnan(col.r) || std::isnan(col.g) || std::isnan(col.b) || std::isnan(col.a)) { c.Fail("A channel of the colour is not a number"); return; }
      const double rr = std::clamp(static_cast<double>(col.r), 0.0, 1.0), gg = std::clamp(static_cast<double>(col.g), 0.0, 1.0), bb = std::clamp(static_cast<double>(col.b), 0.0, 1.0);
      const double mx = std::max({rr, gg, bb}), mn = std::min({rr, gg, bb});
      const double l = (mx + mn) / 2.0, dl = mx - mn;
      double h = 0, s = 0;
      if (dl > 0) {
        s = dl / (1.0 - std::fabs(2.0 * l - 1.0));
        if (mx == rr) h = (gg - bb) / dl;  // in -1..1, a negative hue is brought back by the +1 below
        else if (mx == gg) h = (bb - rr) / dl + 2.0;
        else h = (rr - gg) / dl + 4.0;
        h /= 6.0;
        if (h < 0) h += 1.0;
      }
      c.Out(0, Value::Number(std::clamp(static_cast<double>(col.a), 0.0, 1.0)));
      c.Out(1, Value::Number(h));
      c.Out(2, Value::Number(s));
      c.Out(3, Value::Number(l));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Angle About Axis"; d.nick = "AngAxis"; d.category = "Vector"; d.subcategory = "Vector";
    d.description = "The signed angle from vector A to vector B about an axis: both vectors are first projected onto the plane through the origin perpendicular to the axis, and the angle is measured from A to B, "
                    "positive counter-clockwise seen from the tip of the axis (right-hand rule), in radians in the half-open range (-pi, pi]; a half turn is +pi. Degrees is the same angle in degrees. "
                    "A zero axis, or a vector along the axis (nothing left after the projection), has no direction in the plane and is flagged with no output.";
    d.inputs = {In("A", Kind::Vector, Access::Item, Value::Vector(Vector3d(1, 0, 0))), In("B", Kind::Vector, Access::Item, Value::Vector(Vector3d(0, 1, 0))),
                In("Axis", Kind::Vector, Access::Item, Value::Vector(Vector3d(0, 0, 1)))};
    d.outputs = {Out("Angle", Kind::Number), Out("Degrees", Kind::Number)};
    d.eval = [](EvalContext& c) {
      Vector3d a = c.Vec(0, Vector3d(1, 0, 0)), b = c.Vec(1, Vector3d(0, 1, 0)), n = c.Vec(2, Vector3d(0, 0, 1));
      if (!(n.Length() > 1e-12)) { c.Fail("The axis must not be the zero vector"); return; }
      n.Unitize();
      a = a - n * ON_DotProduct(a, n);
      b = b - n * ON_DotProduct(b, n);
      if (!(a.Length() > 1e-12) || !(b.Length() > 1e-12)) { c.Fail("A vector along the axis has no direction in the plane perpendicular to it"); return; }
      double sine = ON_DotProduct(n, ON_CrossProduct(a, b));
      if (sine == 0) sine = 0.0;  // -0 would turn a half turn into -pi
      const double ang = std::atan2(sine, ON_DotProduct(a, b));
      c.Out(0, Value::Number(ang));
      c.Out(1, Value::Number(ang * 180.0 / kPi));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "String"; d.nick = "String"; d.category = "Blender Geometry"; d.subcategory = "Input";
    d.description = "A constant text: the text typed into the node (or wired in) comes out exactly as it is, byte for byte, including spaces at either end, quotes, backslashes, tabs, line breaks and non-ASCII characters, "
                    "and stays text (\"12\" is not turned into a number). Nothing typed gives the empty text. A value that is not text (a number, a point, ...) is flagged and gives no output.";
    d.inputs = {In("String", Kind::Text, Access::Item, Value::Text(""))};
    d.outputs = {Out("String", Kind::Text)};
    d.eval = [](EvalContext& c) {
      if (c.In(0).kind != Kind::Text) { c.Fail("String needs text"); return; }
      c.Out(0, Value::Text(c.In(0).text));
    };
    r.Add(d);
  }
}

}  // namespace dino8::flow
