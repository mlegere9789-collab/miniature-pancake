// Register-row nodes (squad "flow", wave 26): Map Range, Mix, Vector Math, Rotate Direction, Symmetric Difference, Stream Filter, Collinear, Similarity, Larger Than,
// Plane.ByLineAndPoint and Point.ByCylindricalCoordinates. Every behaviour has a headless oracle in dino8-kernel/tests/extra/sq26_flow_*.cpp (a closed form, a published
// formula or a separate re-derivation written in the test), never read back from this file. Where a description leaves a corner open, the choice made is stated in the
// node's description text.
#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "flow/FlowBlenderCommon.h"
#include "flow/FlowGraph.h"

namespace dino8::flow {

namespace {

PortDef In(std::string name, Kind k, Access acc = Access::Item, Value def = Value::Null(), bool optional = false) {
  PortDef p; p.name = name; p.nick = name; p.kind = k; p.access = acc; p.def = std::move(def); p.optional = optional; return p;
}
PortDef Out(std::string name, Kind k) { PortDef p; p.name = name; p.nick = name; p.kind = k; return p; }

bool FiniteVec(const Vector3d& v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }
bool FinitePt(const Point3d& p) { return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z); }
Vector3d CrossOf(const Vector3d& a, const Vector3d& b) { return Vector3d(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
double DotOf(const Vector3d& a, const Vector3d& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
// A number input: false when the wired value is not a number (the caller flags the node).
bool NumIn(const EvalContext& c, int i, double& out) { return c.In(i).AsNumber(out); }
bool BoolIn(const EvalContext& c, int i, bool& out) { return c.In(i).AsBool(out); }

// ---- Map Range ------------------------------------------------------------------------------------------------------------------------
// t = (v - FromMin) / (FromMax - FromMin); Stepped keeps floor(t (n + 1)) / n, Smooth step 3 t^2 - 2 t^3 and Smoother step 6 t^5 - 15 t^4 + 10 t^3 of t clamped to 0..1.
double MapRangeValue(double v, double from_min, double from_max, double to_min, double to_max, int mode, int steps, bool clamp) {
  if (from_min == from_max) return to_min;
  double t = (v - from_min) / (from_max - from_min);
  if (mode == 1) {
    t = steps > 0 ? std::floor(t * (steps + 1)) / steps : 0.0;
  } else if (mode == 2) {
    t = std::clamp(t, 0.0, 1.0);
    t = t * t * (3.0 - 2.0 * t);
  } else if (mode == 3) {
    t = std::clamp(t, 0.0, 1.0);
    t = t * t * t * (t * (t * 6.0 - 15.0) + 10.0);
  }
  double r = to_min + t * (to_max - to_min);
  if (clamp && mode < 2) r = std::clamp(r, std::min(to_min, to_max), std::max(to_min, to_max));
  return r;
}

// ---- Mix ------------------------------------------------------------------------------------------------------------------------------
// One colour channel of base a blended with b by the named mode (all channels 0..1 before blending).
double BlendChannel(int mode, double a, double b) {
  switch (mode) {
    case 1: return std::min(a, b);
    case 2: return a * b;
    case 3: return std::max(a, b);
    case 4: return 1.0 - (1.0 - a) * (1.0 - b);
    case 5: return a + b;
    case 6: return a - b;
    case 7: return std::fabs(a - b);
    case 8: return b != 0.0 ? a / b : a;
    case 9: return a < 0.5 ? 2.0 * a * b : 1.0 - 2.0 * (1.0 - a) * (1.0 - b);
    case 10: return a + b - 2.0 * a * b;
    default: return b;
  }
}

// ---- Vector Math ----------------------------------------------------------------------------------------------------------------------
constexpr int kVectorMathOps = 26;
double Fraction(double x) { return x - std::floor(x); }

// ---- Rotate Direction -----------------------------------------------------------------------------------------------------------------
// Rodrigues' rotation formula about a unit axis k by angle t: R = c I + s [k]x + (1 - c) k k^T; the centre stays where it is.
ON_Xform RotationAbout(double angle, Vector3d k, const Point3d& centre) {
  k.Unitize();
  const double c = std::cos(angle), s = std::sin(angle), t = 1.0 - c;
  const double m[3][3] = {{t * k.x * k.x + c, t * k.x * k.y - s * k.z, t * k.x * k.z + s * k.y},
                          {t * k.x * k.y + s * k.z, t * k.y * k.y + c, t * k.y * k.z - s * k.x},
                          {t * k.x * k.z - s * k.y, t * k.y * k.z + s * k.x, t * k.z * k.z + c}};
  ON_Xform x = ON_Xform::IdentityTransformation;
  const double o[3] = {centre.x, centre.y, centre.z};
  for (int i = 0; i < 3; ++i) {
    for (int j = 0; j < 3; ++j) x[i][j] = m[i][j];
    x[i][3] = o[i] - (m[i][0] * o[0] + m[i][1] * o[1] + m[i][2] * o[2]);
  }
  return x;
}

// ---- Symmetric Difference -------------------------------------------------------------------------------------------------------------
bool SetItemsEqual(const Value& a, const Value& b) {
  auto numeric = [](Kind k) { return k == Kind::Number || k == Kind::Integer || k == Kind::Boolean; };
  if (numeric(a.kind) && numeric(b.kind)) return a.num == b.num;
  if (a.kind != b.kind) return false;
  if (a.kind == Kind::Text) return a.text == b.text;
  return a.point.x == b.point.x && a.point.y == b.point.y && a.point.z == b.point.z;
}
bool SetItemKind(Kind k) { return k == Kind::Number || k == Kind::Integer || k == Kind::Boolean || k == Kind::Text || k == Kind::Point || k == Kind::Vector; }
bool ContainsItem(const std::vector<Value>& list, const Value& v) {
  for (const Value& x : list) if (SetItemsEqual(x, v)) return true;
  return false;
}

void EmitAt(EvalContext& c, int port, const std::vector<int>& path, const Value& v) {
  if (static_cast<int>(c.outputs.size()) <= port) c.outputs.resize(static_cast<size_t>(port) + 1);
  c.outputs[static_cast<size_t>(port)].push_back({path, v});
}

constexpr double kPi = 3.14159265358979323846;

}  // namespace

void RegisterSq26FlowNodes() {
  Registry& r = Registry::Get();
  // ---- Map Range ----
  {
    NodeDef d; d.name = "Map Range"; d.nick = "MapRange"; d.category = bl::kCat; d.subcategory = "Utilities";
    d.description = "Moves a number from the range From Min..From Max to the range To Min..To Max. With t = (Value - From Min) / (From Max - From Min) the result is To Min + f(t) x (To Max - To Min). "
                    "Mode 0 Linear: f(t) = t. Mode 1 Stepped: f(t) = floor(t x (Steps + 1)) / Steps (0 when Steps is 0), so the result moves in Steps equal jumps. "
                    "Mode 2 Smooth Step: f = 3 t^2 - 2 t^3 of t held to 0..1. Mode 3 Smoother Step: f = 6 t^5 - 15 t^4 + 10 t^3 of t held to 0..1. "
                    "With Clamp on, the Linear and Stepped results are held between To Min and To Max (either order). From Min equal to From Max gives To Min. "
                    "A value that is not a finite number, a negative or fractional Steps, or a Mode outside 0 to 3 is flagged and gives no output.";
    d.inputs = {In("Value", Kind::Number, Access::Item, Value::Number(1)), In("From Min", Kind::Number, Access::Item, Value::Number(0)), In("From Max", Kind::Number, Access::Item, Value::Number(1)),
                In("To Min", Kind::Number, Access::Item, Value::Number(0)), In("To Max", Kind::Number, Access::Item, Value::Number(1)), In("Steps", Kind::Integer, Access::Item, Value::Integer(4)),
                In("Mode", Kind::Integer, Access::Item, Value::Integer(0)), In("Clamp", Kind::Boolean, Access::Item, Value::Boolean(true))};
    d.outputs = {Out("Result", Kind::Number)};
    d.eval = [](EvalContext& c) {
      double v[5];
      for (int i = 0; i < 5; ++i) { if (!NumIn(c, i, v[i]) || !std::isfinite(v[i])) { c.Fail("Every range value must be a finite number"); return; } }
      double steps = 0, mode = 0;
      bool clamp = true;
      if (!NumIn(c, 5, steps) || !NumIn(c, 6, mode) || !BoolIn(c, 7, clamp)) { c.Fail("Steps and Mode must be numbers and Clamp a boolean"); return; }
      if (!std::isfinite(steps) || steps < 0 || steps != std::floor(steps) || steps > 1e9) { c.Fail("Steps must be a whole number of 0 or more"); return; }
      if (!(mode == 0 || mode == 1 || mode == 2 || mode == 3)) { c.Fail("Mode must be 0, 1, 2 or 3"); return; }
      c.Out(0, Value::Number(MapRangeValue(v[0], v[1], v[2], v[3], v[4], static_cast<int>(mode), static_cast<int>(steps), clamp)));
    };
    r.Add(d);
  }
  // ---- Mix ----
  {
    NodeDef d; d.name = "Mix"; d.nick = "Mix"; d.category = bl::kCat; d.subcategory = "Utilities";
    d.description = "Blends two values A and B by Factor: result = A x (1 - Factor) + B x Factor. A and B are both numbers, both vectors (blended per component) or both colours. "
                    "With Clamp Factor on (the default) Factor is held to 0..1 first. For colours the Mode picks what B is blended into A before the Factor is applied, per channel with a and b the channels of A and B: "
                    "0 Mix (b), 1 Darken (min), 2 Multiply (a b), 3 Lighten (max), 4 Screen (1 - (1 - a)(1 - b)), 5 Add (a + b), 6 Subtract (a - b), 7 Difference (|a - b|), "
                    "8 Divide (a / b, a when b is 0), 9 Overlay (2 a b below a = 0.5, otherwise 1 - 2 (1 - a)(1 - b)), 10 Exclusion (a + b - 2 a b); the alpha is mixed linearly. "
                    "Clamp Result holds every colour channel to 0..1 (off by default). Numbers and vectors take Mode 0 only. A and B of different kinds or of a kind other than number, vector or colour, "
                    "a Mode outside 0 to 10 and a Factor that is not finite are flagged and give no output.";
    d.inputs = {In("Factor", Kind::Number, Access::Item, Value::Number(0.5)), In("A", Kind::Any), In("B", Kind::Any), In("Mode", Kind::Integer, Access::Item, Value::Integer(0)),
                In("Clamp Factor", Kind::Boolean, Access::Item, Value::Boolean(true)), In("Clamp Result", Kind::Boolean, Access::Item, Value::Boolean(false))};
    d.outputs = {Out("Result", Kind::Any)};
    d.eval = [](EvalContext& c) {
      double f = 0, mode = 0;
      bool clamp_factor = true, clamp = false;
      if (!NumIn(c, 0, f) || !std::isfinite(f)) { c.Fail("Factor must be a finite number"); return; }
      if (!NumIn(c, 3, mode) || !BoolIn(c, 4, clamp_factor) || !BoolIn(c, 5, clamp)) { c.Fail("Mode must be a number and the clamps booleans"); return; }
      if (!(mode >= 0 && mode <= 10 && mode == std::floor(mode))) { c.Fail("Mode must be a whole number from 0 to 10"); return; }
      if (clamp_factor) f = std::clamp(f, 0.0, 1.0);
      const Value& a = c.In(1);
      const Value& b = c.In(2);
      if (a.kind != b.kind) { c.Fail("A and B must be of the same kind"); return; }
      if (a.kind == Kind::Number || a.kind == Kind::Integer) {
        if (mode != 0) { c.Fail("Numbers can only be mixed with Mode 0"); return; }
        c.Out(0, Value::Number(a.num * (1.0 - f) + b.num * f));
      } else if (a.kind == Kind::Vector) {
        if (mode != 0) { c.Fail("Vectors can only be mixed with Mode 0"); return; }
        c.Out(0, Value::Vector(Vector3d(a.point.x * (1.0 - f) + b.point.x * f, a.point.y * (1.0 - f) + b.point.y * f, a.point.z * (1.0 - f) + b.point.z * f)));
      } else if (a.kind == Kind::Colour) {
        const int m = static_cast<int>(mode);
        const double ca[3] = {a.colour.r, a.colour.g, a.colour.b}, cb[3] = {b.colour.r, b.colour.g, b.colour.b};
        double o[3];
        for (int i = 0; i < 3; ++i) {
          o[i] = ca[i] * (1.0 - f) + BlendChannel(m, ca[i], cb[i]) * f;
          if (clamp) o[i] = std::clamp(o[i], 0.0, 1.0);
        }
        const double alpha = a.colour.a * (1.0 - f) + b.colour.a * f;
        c.Out(0, Value::ColourV(Colour{static_cast<float>(o[0]), static_cast<float>(o[1]), static_cast<float>(o[2]), static_cast<float>(std::clamp(alpha, 0.0, 1.0))}));
      } else {
        c.Fail("Mix needs numbers, vectors or colours");
      }
    };
    r.Add(d);
  }
  // ---- Vector Math ----
  {
    NodeDef d; d.name = "Vector Math"; d.nick = "VecMath"; d.category = bl::kCat; d.subcategory = "Utilities";
    d.description = "Vector arithmetic selected by Operation; the operations that give a vector fill Vector, the others fill Value. "
                    "0 Add (A + B), 1 Subtract (A - B), 2 Multiply (per component), 3 Divide (per component, a component with a divisor of 0 gives 0), 4 Cross Product (A x B), "
                    "5 Project (A onto B: B (A.B) / (B.B), the zero vector when B is zero), 6 Reflect (A in the plane with unit normal B: A - 2 (A.n) n, A when B is zero), 7 Dot Product (Value), "
                    "8 Distance (Value, |A - B|), 9 Length (Value, |A|), 10 Scale (A x Scale), 11 Normalize (the zero vector for a zero A), 12 Absolute, 13 Minimum, 14 Maximum (per component), "
                    "15 Floor, 16 Ceiling, 17 Fraction (x - floor x), 18 Modulo (C-style fmod per component, 0 for a divisor of 0), "
                    "19 Wrap (A wrapped into [B, C) per component; a component of C below B is flagged, equal gives B), 20 Snap (floor(A / B) x B per component, 0 for a B of 0), "
                    "21 Sine, 22 Cosine, 23 Tangent (radians, per component), 24 Multiply Add (A x B + C per component), "
                    "25 Faceforward (A when the dot product of C and B is negative, otherwise -A). A vector that is not finite or an Operation outside 0 to 25 is flagged and gives no output.";
    d.inputs = {In("Operation", Kind::Integer, Access::Item, Value::Integer(0)), In("A", Kind::Vector, Access::Item, Value::Vector(Vector3d(0, 0, 0))),
                In("B", Kind::Vector, Access::Item, Value::Vector(Vector3d(0, 0, 0))), In("C", Kind::Vector, Access::Item, Value::Vector(Vector3d(0, 0, 0))),
                In("Scale", Kind::Number, Access::Item, Value::Number(1))};
    d.outputs = {Out("Vector", Kind::Vector), Out("Value", Kind::Number)};
    d.eval = [](EvalContext& c) {
      double opd = 0, sc = 1;
      if (!NumIn(c, 0, opd)) { c.Fail("Operation must be a number"); return; }
      if (!(opd >= 0 && opd < kVectorMathOps && opd == std::floor(opd))) { c.Fail("Operation must be a whole number from 0 to 25"); return; }
      const int op = static_cast<int>(opd);
      Vector3d a, b, cc;
      if (!c.In(1).AsVector(a) || !c.In(2).AsVector(b) || !c.In(3).AsVector(cc) || !NumIn(c, 4, sc)) { c.Fail("A, B and C must be vectors and Scale a number"); return; }
      if (!FiniteVec(a) || !FiniteVec(b) || !FiniteVec(cc) || !std::isfinite(sc)) { c.Fail("Every input must be finite"); return; }
      auto per = [&](auto f) { return Vector3d(f(a.x, b.x, cc.x), f(a.y, b.y, cc.y), f(a.z, b.z, cc.z)); };
      Vector3d v(0, 0, 0);
      double num = 0;
      bool scalar = false;
      switch (op) {
        case 0: v = Vector3d(a.x + b.x, a.y + b.y, a.z + b.z); break;
        case 1: v = Vector3d(a.x - b.x, a.y - b.y, a.z - b.z); break;
        case 2: v = Vector3d(a.x * b.x, a.y * b.y, a.z * b.z); break;
        case 3: v = per([](double x, double y, double) { return y != 0.0 ? x / y : 0.0; }); break;
        case 4: v = CrossOf(a, b); break;
        case 5: { const double bb = DotOf(b, b); if (bb > 0.0) { const double k = DotOf(a, b) / bb; v = Vector3d(b.x * k, b.y * k, b.z * k); } break; }
        case 6: {
          Vector3d n = b;
          if (n.Unitize()) { const double k = 2.0 * DotOf(a, n); v = Vector3d(a.x - k * n.x, a.y - k * n.y, a.z - k * n.z); } else { v = a; }
          break;
        }
        case 7: num = DotOf(a, b); scalar = true; break;
        case 8: num = std::sqrt(DotOf(Vector3d(a.x - b.x, a.y - b.y, a.z - b.z), Vector3d(a.x - b.x, a.y - b.y, a.z - b.z))); scalar = true; break;
        case 9: num = std::sqrt(DotOf(a, a)); scalar = true; break;
        case 10: v = Vector3d(a.x * sc, a.y * sc, a.z * sc); break;
        case 11: { v = a; if (!v.Unitize()) v = Vector3d(0, 0, 0); break; }
        case 12: v = per([](double x, double, double) { return std::fabs(x); }); break;
        case 13: v = per([](double x, double y, double) { return std::min(x, y); }); break;
        case 14: v = per([](double x, double y, double) { return std::max(x, y); }); break;
        case 15: v = per([](double x, double, double) { return std::floor(x); }); break;
        case 16: v = per([](double x, double, double) { return std::ceil(x); }); break;
        case 17: v = per([](double x, double, double) { return Fraction(x); }); break;
        case 18: v = per([](double x, double y, double) { return y != 0.0 ? std::fmod(x, y) : 0.0; }); break;
        case 19:
          if (cc.x < b.x || cc.y < b.y || cc.z < b.z) { c.Fail("Wrap needs C to be at least B in every component"); return; }
          v = per([](double x, double lo, double hi) { const double range = hi - lo; return range == 0.0 ? lo : lo + ((x - lo) - range * std::floor((x - lo) / range)); });
          break;
        case 20: v = per([](double x, double y, double) { return y != 0.0 ? std::floor(x / y) * y : 0.0; }); break;
        case 21: v = per([](double x, double, double) { return std::sin(x); }); break;
        case 22: v = per([](double x, double, double) { return std::cos(x); }); break;
        case 23: v = per([](double x, double, double) { return std::tan(x); }); break;
        case 24: v = per([](double x, double y, double z) { return x * y + z; }); break;
        default: v = DotOf(cc, b) < 0.0 ? a : Vector3d(-a.x, -a.y, -a.z); break;
      }
      if (scalar) c.Out(1, Value::Number(num)); else c.Out(0, Value::Vector(v));
    };
    r.Add(d);
  }
  // ---- Rotate Direction ----
  {
    NodeDef d; d.name = "Rotate Direction"; d.nick = "RotDir"; d.category = "Transform"; d.subcategory = "Euclidean";
    d.description = "Turns geometry about Centre by the smallest rotation that takes the direction From onto the direction To: the axis is From x To, the angle is the angle between them (0 to pi, also returned). "
                    "Directions that differ by less than 1e-12 radian count as equal and leave the geometry where it is (angle 0); directions that are that close to opposite turn it half a turn about the axis From x e, where e is the world axis (X, Y or Z, first on ties) with the smallest absolute component of From. "
                    "The lengths of From and To do not matter. A zero vector, a vector, centre or geometry that is not finite is flagged and gives no output.";
    d.inputs = {In("Geometry", Kind::Any), In("Center", Kind::Point, Access::Item, Value::Point(Point3d(0, 0, 0))), In("From", Kind::Vector, Access::Item, Value::Vector(Vector3d(1, 0, 0))),
                In("To", Kind::Vector, Access::Item, Value::Vector(Vector3d(0, 1, 0)))};
    d.outputs = {Out("Geometry", Kind::Any), Out("Angle", Kind::Number)};
    d.eval = [](EvalContext& c) {
      Point3d centre;
      Vector3d from, to;
      if (!c.In(1).AsPoint(centre) || !c.In(2).AsVector(from) || !c.In(3).AsVector(to)) { c.Fail("Center must be a point and From and To vectors"); return; }
      if (!FinitePt(centre) || !FiniteVec(from) || !FiniteVec(to)) { c.Fail("Center, From and To must be finite"); return; }
      if (!from.Unitize() || !to.Unitize()) { c.Fail("From and To must not be zero vectors"); return; }
      // the angle from atan2 of the cross and dot products stays exact for directions that are almost equal (acos of a dot product near 1 loses half its digits)
      Vector3d axis = CrossOf(from, to);
      const double sine = std::sqrt(DotOf(axis, axis)), cosine = DotOf(from, to);
      double angle = std::atan2(sine, cosine);
      if (sine < 1e-12 && cosine > 0) {
        c.Out(0, c.In(0)); c.Out(1, Value::Number(0.0));  // equal directions: nothing to turn, the angle is exactly 0
        return;
      } else if (sine < 1e-12) {
        angle = kPi;
        const double ax = std::fabs(from.x), ay = std::fabs(from.y), az = std::fabs(from.z);
        const Vector3d e = (ax <= ay && ax <= az) ? Vector3d(1, 0, 0) : (ay <= az ? Vector3d(0, 1, 0) : Vector3d(0, 0, 1));
        axis = CrossOf(from, e);
      }
      c.Out(0, c.In(0).Transformed(RotationAbout(angle, axis, centre)));
      c.Out(1, Value::Number(angle));
    };
    r.Add(d);
  }
  // ---- Symmetric Difference ----
  {
    NodeDef d; d.name = "Symmetric Difference"; d.nick = "SymDiff"; d.category = "Sets"; d.subcategory = "Sets";
    d.description = "The items that are in exactly one of two sets: first the items of Set A that are not in Set B, then the items of Set B that are not in Set A, each item listed once, in the order of first appearance. "
                    "Numbers compare by value, text by content, points and vectors by coordinates. An item of any other kind is flagged and gives no output.";
    d.inputs = {In("Set A", Kind::Any, Access::List), In("Set B", Kind::Any, Access::List)};
    d.outputs = {Out("Difference", Kind::Any)};
    d.eval = [](EvalContext& c) {
      for (int s = 0; s < 2; ++s) for (const Value& v : c.List(s)) if (!SetItemKind(v.kind)) { c.Fail("Sets can hold numbers, text, points and vectors only"); return; }
      std::vector<Value> out;
      for (int s = 0; s < 2; ++s)
        for (const Value& v : c.List(s))
          if (!ContainsItem(c.List(1 - s), v) && !ContainsItem(out, v)) out.push_back(v);
      c.OutList(0, out);
    };
    r.Add(d);
  }
  // ---- Stream Filter ----
  {
    NodeDef d; d.name = "Stream Filter"; d.nick = "Filter"; d.category = "Sets"; d.subcategory = "Tree";
    d.description = "Passes on one of four input streams, chosen by Gate (0 to 3): the whole tree of that stream, with its branch paths and items unchanged. The other streams are dropped. "
                    "A Gate that is not a whole number from 0 to 3 is flagged and gives no output; a chosen stream with no data gives an empty output.";
    d.inputs = {In("Gate", Kind::Integer, Access::Item, Value::Integer(0)), In("Stream 0", Kind::Any, Access::Tree, Value::Null(), true), In("Stream 1", Kind::Any, Access::Tree, Value::Null(), true),
                In("Stream 2", Kind::Any, Access::Tree, Value::Null(), true), In("Stream 3", Kind::Any, Access::Tree, Value::Null(), true)};
    d.outputs = {Out("Stream", Kind::Any)};
    d.eval = [](EvalContext& c) {
      double g = 0;
      if (!NumIn(c, 0, g)) { c.Fail("Gate must be a number"); return; }
      if (!(g >= 0 && g <= 3 && g == std::floor(g))) { c.Fail("Gate must be a whole number from 0 to 3"); return; }
      const Tree* t = c.TreeIn(1 + static_cast<int>(g));
      if (!t) return;
      for (const Branch& b : t->branches) for (const Value& v : b.items) EmitAt(c, 0, b.path, v);
    };
    r.Add(d);
  }
  // ---- Collinear ----
  {
    NodeDef d; d.name = "Collinear"; d.nick = "Collinear"; d.category = "Vector"; d.subcategory = "Point";
    d.description = "Tests whether points lie on one straight line within a tolerance. The line goes through the two points that are farthest apart (the first such pair in list order when several are equally far); "
                    "Deviation is the largest distance of any point from that line, and Collinear is true when Deviation is no more than Tolerance. One or two points, and points that all coincide, are collinear with Deviation 0. "
                    "A list with no point, a point that is not finite and a Tolerance that is negative or not finite are flagged and give no output.";
    d.inputs = {In("Points", Kind::Point, Access::List), In("Tolerance", Kind::Number, Access::Item, Value::Number(1e-6))};
    d.outputs = {Out("Collinear", Kind::Boolean), Out("Deviation", Kind::Number)};
    d.eval = [](EvalContext& c) {
      std::vector<Point3d> pts;
      for (const Value& v : c.List(0)) {
        Point3d p;
        if (!v.AsPoint(p) || !FinitePt(p)) { c.Fail("Every item must be a finite point"); return; }
        pts.push_back(p);
      }
      double tol = std::nan("");
      if (!NumIn(c, 1, tol)) { c.Fail("Tolerance must be a number"); return; }
      if (pts.empty()) { c.Fail("Collinear needs at least one point"); return; }
      if (!std::isfinite(tol) || tol < 0) { c.Fail("Tolerance must be 0 or more"); return; }
      size_t ia = pts.size(), ib = pts.size();  // set when two points differ; read only then
      double best = 0;
      for (size_t i = 0; i < pts.size(); ++i)
        for (size_t j = i + 1; j < pts.size(); ++j) {
          const double dd = pts[i].DistanceTo(pts[j]);
          if (dd > best) { best = dd; ia = i; ib = j; }
        }
      double dev = 0;
      if (best > 0) {
        const Vector3d dir = pts[ib] - pts[ia];
        for (const Point3d& p : pts) {
          const Vector3d cr = CrossOf(dir, p - pts[ia]);
          dev = std::max(dev, std::sqrt(DotOf(cr, cr)) / best);
        }
      }
      c.Out(0, Value::Boolean(dev <= tol));
      c.Out(1, Value::Number(dev));
    };
    r.Add(d);
  }
  // ---- Similarity ----
  {
    NodeDef d; d.name = "Similarity"; d.nick = "Similar"; d.category = "Maths"; d.subcategory = "Operators";
    d.description = "Fuzzy equality of two numbers by a percentage. Difference is |A - B| as a percentage of the larger of |A| and |B| (0 when both are 0), and Similar is true when Difference is no more than Threshold (a percentage, 0 or more). "
                    "A or B or Threshold that is not finite, and a negative Threshold, are flagged and give no output.";
    d.inputs = {In("A", Kind::Number, Access::Item, Value::Number(0)), In("B", Kind::Number, Access::Item, Value::Number(0)), In("Threshold", Kind::Number, Access::Item, Value::Number(1))};
    d.outputs = {Out("Similar", Kind::Boolean), Out("Difference", Kind::Number)};
    d.eval = [](EvalContext& c) {
      double a = 0, b = 0, t = 0;
      if (!NumIn(c, 0, a) || !NumIn(c, 1, b) || !NumIn(c, 2, t) || !std::isfinite(a) || !std::isfinite(b) || !std::isfinite(t) || t < 0) { c.Fail("A and B must be finite numbers and Threshold 0 or more"); return; }
      const double big = std::max(std::fabs(a), std::fabs(b));
      const double diff = big > 0 ? 100.0 * std::fabs(a - b) / big : 0.0;
      c.Out(0, Value::Boolean(diff <= t));
      c.Out(1, Value::Number(diff));
    };
    r.Add(d);
  }
  // ---- Larger Than ----
  {
    NodeDef d; d.name = "Larger Than"; d.nick = "Larger"; d.category = "Maths"; d.subcategory = "Operators";
    d.description = "Compares two numbers with a tolerance. Larger is true when A - B is greater than Tolerance (strictly); Larger Or Equal is true when A - B is at least minus Tolerance. "
                    "With Tolerance 0 these are the plain A > B and A >= B. A or B or Tolerance that is not finite, and a negative Tolerance, are flagged and give no output.";
    d.inputs = {In("A", Kind::Number, Access::Item, Value::Number(0)), In("B", Kind::Number, Access::Item, Value::Number(0)), In("Tolerance", Kind::Number, Access::Item, Value::Number(0))};
    d.outputs = {Out("Larger", Kind::Boolean), Out("Larger Or Equal", Kind::Boolean)};
    d.eval = [](EvalContext& c) {
      double a = 0, b = 0, t = 0;
      if (!NumIn(c, 0, a) || !NumIn(c, 1, b) || !NumIn(c, 2, t) || !std::isfinite(a) || !std::isfinite(b) || !std::isfinite(t) || t < 0) { c.Fail("A and B must be finite numbers and Tolerance 0 or more"); return; }
      c.Out(0, Value::Boolean(a - b > t));
      c.Out(1, Value::Boolean(a - b >= -t));
    };
    r.Add(d);
  }
  // ---- Plane.ByLineAndPoint ----
  {
    NodeDef d; d.name = "Plane.ByLineAndPoint"; d.nick = "PlLinePt"; d.category = "Vector"; d.subcategory = "Plane";
    d.description = "The plane that contains a straight line and a point. The origin is the start of the line, X runs along the line from its start to its end (unit length), the normal is the unit vector along "
                    "(line direction) x (Point - start), and Y is normal x X, so X, Y and the normal form a right-handed frame and the point has a non-negative Y coordinate. "
                    "A curve that is not a straight line, a line of no length, a point on the line (within 1e-9 of it) and values that are not finite are flagged and give no plane.";
    d.inputs = {In("Line", Kind::Curve), In("Point", Kind::Point)};
    d.outputs = {Out("Plane", Kind::Plane)};
    d.eval = [](EvalContext& c) {
      if (!c.In(0).curve) { c.Fail("Plane.ByLineAndPoint needs a line"); return; }
      const ON_NurbsCurve& nc = c.In(0).curve->raw();
      Point3d p;
      if (!c.In(1).AsPoint(p) || !FinitePt(p)) { c.Fail("Point must be a finite point"); return; }
      if (!nc.IsLinear(1e-9)) { c.Fail("The curve is not a straight line"); return; }
      const Point3d s = nc.PointAtStart(), e = nc.PointAtEnd();
      Vector3d dir = e - s;
      const double len = std::sqrt(DotOf(dir, dir));
      if (!(len > 0) || !FinitePt(s) || !FinitePt(e)) { c.Fail("The line has no length"); return; }
      Vector3d n = CrossOf(dir, p - s);
      if (!(std::sqrt(DotOf(n, n)) / len > 1e-9) || !n.Unitize()) { c.Fail("The point lies on the line, so the plane is not defined"); return; }
      dir.Unitize();
      Plane pl;
      pl.origin = s;
      pl.x = dir;
      pl.y = CrossOf(n, dir);
      c.Out(0, Value::PlaneV(pl));
    };
    r.Add(d);
  }
  // ---- Point.ByCylindricalCoordinates ----
  {
    NodeDef d; d.name = "Point.ByCylindricalCoordinates"; d.nick = "PtCyl"; d.category = "Vector"; d.subcategory = "Point";
    d.description = "The point at a radius, an angle and an elevation about the Z axis of a plane: origin + Radius cos(Angle) X + Radius sin(Angle) Y + Elevation N, with X, Y and N = X x Y the axes of the plane. "
                    "Angle is in degrees (counter-clockwise seen from the tip of N); a negative Radius puts the point on the opposite side. The default plane is the world XY plane. "
                    "A value that is not a finite number is flagged and gives no point.";
    d.inputs = {In("Plane", Kind::Plane, Access::Item, Value::PlaneV(Plane{})), In("Radius", Kind::Number, Access::Item, Value::Number(1)), In("Angle", Kind::Number, Access::Item, Value::Number(0)),
                In("Elevation", Kind::Number, Access::Item, Value::Number(0))};
    d.outputs = {Out("Point", Kind::Point)};
    d.eval = [](EvalContext& c) {
      Plane pl;
      if (!c.In(0).AsPlane(pl)) { c.Fail("Plane must be a plane"); return; }
      double rad = 0, ang = 0, el = 0;
      if (!NumIn(c, 1, rad) || !NumIn(c, 2, ang) || !NumIn(c, 3, el) || !std::isfinite(rad) || !std::isfinite(ang) || !std::isfinite(el) || !FinitePt(pl.origin)) { c.Fail("Every input must be a finite number"); return; }
      const double t = ang * kPi / 180.0;
      c.Out(0, Value::Point(pl.At(rad * std::cos(t), rad * std::sin(t), el)));
    };
    r.Add(d);
  }
}

}  // namespace dino8::flow
