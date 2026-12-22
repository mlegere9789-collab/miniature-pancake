// Register-row nodes (squad "flow", wave 27, first file): Smaller Than, Vector Compare, Boolean Math, Boolean, Vector, Reroute, Rotation to Quaternion, Text Fragment,
// Stream Gate and Split Tree. Every behaviour has a headless oracle in dino8-kernel/tests/extra/sq27_flow_*.cpp (a truth table, a closed form, a published formula or a
// separate re-derivation written in the test), never read back from this file. Where a description leaves a corner open, the choice made is stated in the node's description text.
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstddef>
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
bool NumIn(const EvalContext& c, int i, double& out) { return c.In(i).AsNumber(out); }
// A truth value: a Boolean, or a number (any non-zero number is true). Text, geometry and nothing at all are not truth values.
bool TruthIn(const EvalContext& c, int i, bool& out) {
  const Value& v = c.In(i);
  if (v.kind != Kind::Boolean && v.kind != Kind::Number && v.kind != Kind::Integer) return false;
  double x = 0;
  if (!v.AsNumber(x) || std::isnan(x)) return false;
  out = x != 0;
  return true;
}

void EmitAt(EvalContext& c, int port, const std::vector<int>& path, const Value& v) {
  if (static_cast<int>(c.outputs.size()) <= port) c.outputs.resize(static_cast<size_t>(port) + 1);
  c.outputs[static_cast<size_t>(port)].push_back({path, v});
}

// ---- Boolean Math ---------------------------------------------------------------------------------------------------------------------
bool BooleanMathResult(int op, bool a, bool b) {
  switch (op) {
    case 0: return a && b;
    case 1: return a || b;
    case 2: return !a;
    case 3: return !(a && b);
    case 4: return !(a || b);
    case 5: return a == b;
    case 6: return a != b;
    case 7: return !a || b;
    default: return a && !b;
  }
}

// ---- Rotation to Quaternion -----------------------------------------------------------------------------------------------------------
// The Euler rotation (x, y, z radians; the rotation about X is applied first, then Y, then Z) as the product qz qy qx of three axis quaternions, each built from half angles.
void EulerXyzToQuaternion(double ax, double ay, double az, double q[4]) {
  const double cx = std::cos(ax / 2), sx = std::sin(ax / 2), cy = std::cos(ay / 2), sy = std::sin(ay / 2), cz = std::cos(az / 2), sz = std::sin(az / 2);
  q[0] = cx * cy * cz + sx * sy * sz;
  q[1] = sx * cy * cz - cx * sy * sz;
  q[2] = cx * sy * cz + sx * cy * sz;
  q[3] = cx * cy * sz - sx * sy * cz;
}

// ---- Text Fragment --------------------------------------------------------------------------------------------------------------------
// Byte offsets of the start of every UTF-8 character of `s` (a continuation byte 10xxxxxx belongs to the character before it), then the end offset.
std::vector<size_t> CharStarts(const std::string& s) {
  std::vector<size_t> r;
  for (size_t i = 0; i < s.size(); ++i)
    if ((static_cast<unsigned char>(s[i]) & 0xC0) != 0x80 || r.empty()) r.push_back(i);
  r.push_back(s.size());
  return r;
}

// ---- Split Tree -----------------------------------------------------------------------------------------------------------------------
// A path mask {a;b;c}: every element is a whole number (that index), * (any one index) or ** (any run of indices, none included).
struct MaskElem { int kind = 0; int value = 0; };  // 0 index, 1 any one index, 2 any run

bool ParseMask(const std::string& text, std::vector<MaskElem>& out) {
  out.clear();
  size_t b = 0, e = text.size();
  while (b < e && std::isspace(static_cast<unsigned char>(text[b]))) ++b;
  while (e > b && std::isspace(static_cast<unsigned char>(text[e - 1]))) --e;
  if (e - b < 2 || text[b] != '{' || text[e - 1] != '}') return false;
  std::string body = text.substr(b + 1, e - b - 2);
  size_t pos = 0;
  while (true) {
    const size_t semi = body.find(';', pos);
    std::string tok = body.substr(pos, semi == std::string::npos ? std::string::npos : semi - pos);
    size_t tb = 0, te = tok.size();
    while (tb < te && std::isspace(static_cast<unsigned char>(tok[tb]))) ++tb;
    while (te > tb && std::isspace(static_cast<unsigned char>(tok[te - 1]))) --te;
    tok = tok.substr(tb, te - tb);
    MaskElem m;
    if (tok == "*") m.kind = 1;
    else if (tok == "**") m.kind = 2;
    else {
      if (tok.empty() || tok.size() > 9) return false;
      for (char ch : tok) if (ch < '0' || ch > '9') return false;
      m.value = std::stoi(tok);
    }
    out.push_back(m);
    if (semi == std::string::npos) break;
    pos = semi + 1;
  }
  return true;
}

bool MaskMatches(const std::vector<MaskElem>& mask, size_t mi, const std::vector<int>& path, size_t pi) {
  if (mi == mask.size()) return pi == path.size();
  const MaskElem& m = mask[mi];
  if (m.kind == 2) {
    for (size_t skip = pi; skip <= path.size(); ++skip)
      if (MaskMatches(mask, mi + 1, path, skip)) return true;
    return false;
  }
  if (pi == path.size()) return false;
  if (m.kind == 0 && path[pi] != m.value) return false;
  return MaskMatches(mask, mi + 1, path, pi + 1);
}

}  // namespace

void RegisterSq27FlowNodes() {
  Registry& r = Registry::Get();
  // ---- Smaller Than ----
  {
    NodeDef d; d.name = "Smaller Than"; d.nick = "Smaller"; d.category = "Maths"; d.subcategory = "Operators";
    d.description = "Compares two numbers with a tolerance. Smaller is true when B - A is greater than Tolerance (strictly); Smaller Or Equal is true when B - A is at least minus Tolerance. "
                    "With Tolerance 0 these are the plain A < B and A <= B. A or B or Tolerance that is not finite, and a negative Tolerance, are flagged and give no output.";
    d.inputs = {In("A", Kind::Number, Access::Item, Value::Number(0)), In("B", Kind::Number, Access::Item, Value::Number(0)), In("Tolerance", Kind::Number, Access::Item, Value::Number(0))};
    d.outputs = {Out("Smaller", Kind::Boolean), Out("Smaller Or Equal", Kind::Boolean)};
    d.eval = [](EvalContext& c) {
      double a = 0, b = 0, t = 0;
      if (!NumIn(c, 0, a) || !NumIn(c, 1, b) || !NumIn(c, 2, t) || !std::isfinite(a) || !std::isfinite(b) || !std::isfinite(t) || t < 0) { c.Fail("A and B must be finite numbers and Tolerance 0 or more"); return; }
      c.Out(0, Value::Boolean(b - a > t));
      c.Out(1, Value::Boolean(b - a >= -t));
    };
    r.Add(d);
  }
  // ---- Vector Compare ----
  {
    NodeDef d; d.name = "Vector Compare"; d.nick = "VecCmp"; d.category = "Vector"; d.subcategory = "Vector";
    d.description = "Compares two vectors with a tolerance. Equal is true when the length of A - B is no more than Tolerance. For Parallel and Anti-Parallel both vectors are first scaled to length 1: "
                    "Parallel is true when the length of (unit A - unit B) is no more than Tolerance (same direction), Anti-Parallel when the length of (unit A + unit B) is no more than Tolerance (opposite direction). "
                    "A vector of length 0 has no direction, so with it both are false (Equal still works). A vector that is not finite and a Tolerance that is negative or not finite are flagged and give no output.";
    d.inputs = {In("A", Kind::Vector, Access::Item, Value::Vector(Vector3d(0, 0, 0))), In("B", Kind::Vector, Access::Item, Value::Vector(Vector3d(0, 0, 0))), In("Tolerance", Kind::Number, Access::Item, Value::Number(1e-9))};
    d.outputs = {Out("Equal", Kind::Boolean), Out("Parallel", Kind::Boolean), Out("Anti-Parallel", Kind::Boolean)};
    d.eval = [](EvalContext& c) {
      Vector3d a, b;
      double t = 0;
      if (!c.In(0).AsVector(a) || !c.In(1).AsVector(b) || !FiniteVec(a) || !FiniteVec(b)) { c.Fail("A and B must be finite vectors"); return; }
      if (!NumIn(c, 2, t) || !std::isfinite(t) || t < 0) { c.Fail("Tolerance must be a finite number, 0 or more"); return; }
      const Vector3d diff = a - b;
      c.Out(0, Value::Boolean(diff.Length() <= t));
      const double la = a.Length(), lb = b.Length();
      bool par = false, anti = false;
      if (la > 0 && lb > 0) {
        const Vector3d ua = a / la, ub = b / lb;
        par = (ua - ub).Length() <= t;
        anti = (ua + ub).Length() <= t;
      }
      c.Out(1, Value::Boolean(par));
      c.Out(2, Value::Boolean(anti));
    };
    r.Add(d);
  }
  // ---- Boolean Math ----
  {
    NodeDef d; d.name = "Boolean Math"; d.nick = "BoolMath"; d.category = bl::kCat; d.subcategory = "Utilities";
    d.description = "A logic operation on two truth values (a Boolean, or a number where any non-zero number is true). Operation: 0 And, 1 Or, 2 Not (of A only; B is ignored), 3 Nand, 4 Nor, 5 Xnor (A equals B), 6 Xor (A differs from B), "
                    "7 Imply (not A, or B), 8 Not Imply (A and not B). An Operation that is not a whole number from 0 to 8, and an A or B (B is not needed for Not) that is not a Boolean or a number, are flagged and give no output.";
    d.inputs = {In("A", Kind::Boolean, Access::Item, Value::Boolean(false)), In("B", Kind::Boolean, Access::Item, Value::Boolean(false)), In("Operation", Kind::Integer, Access::Item, Value::Integer(0))};
    d.outputs = {Out("Boolean", Kind::Boolean)};
    d.eval = [](EvalContext& c) {
      double op = 0;
      bool a = false, b = false;
      if (!NumIn(c, 2, op) || !(op >= 0 && op <= 8 && op == std::floor(op))) { c.Fail("Operation must be a whole number from 0 to 8"); return; }
      if (!TruthIn(c, 0, a)) { c.Fail("A must be a Boolean or a number"); return; }
      if (static_cast<int>(op) != 2 && !TruthIn(c, 1, b)) { c.Fail("B must be a Boolean or a number"); return; }
      c.Out(0, Value::Boolean(BooleanMathResult(static_cast<int>(op), a, b)));
    };
    r.Add(d);
  }
  // ---- Boolean ----
  {
    NodeDef d; d.name = "Boolean"; d.nick = "Bool"; d.category = bl::kCat; d.subcategory = "Input";
    d.description = "A constant true or false: the Boolean value typed into the node is given out unchanged (default false). A number is true when it is not 0. A value that is not a Boolean or a number is flagged and gives no output.";
    d.inputs = {In("Boolean", Kind::Boolean, Access::Item, Value::Boolean(false))};
    d.outputs = {Out("Boolean", Kind::Boolean)};
    d.eval = [](EvalContext& c) {
      bool v = false;
      if (!TruthIn(c, 0, v)) { c.Fail("The value must be a Boolean or a number"); return; }
      c.Out(0, Value::Boolean(v));
    };
    r.Add(d);
  }
  // ---- Vector ----
  {
    NodeDef d; d.name = "Vector"; d.nick = "Vec"; d.category = bl::kCat; d.subcategory = "Input";
    d.description = "A constant vector: the vector typed into the node is given out unchanged (default 0, 0, 0). A point is taken as the vector from the origin to it. "
                    "A value that is not a vector or a point, and a vector with a component that is not finite, are flagged and give no output.";
    d.inputs = {In("Vector", Kind::Vector, Access::Item, Value::Vector(Vector3d(0, 0, 0)))};
    d.outputs = {Out("Vector", Kind::Vector)};
    d.eval = [](EvalContext& c) {
      const Kind k = c.In(0).kind;
      Vector3d v;
      if ((k != Kind::Vector && k != Kind::Point) || !c.In(0).AsVector(v) || !FiniteVec(v)) { c.Fail("The value must be a finite vector"); return; }
      c.Out(0, Value::Vector(v));
    };
    r.Add(d);
  }
  // ---- Reroute ----
  {
    NodeDef d; d.name = "Reroute"; d.nick = "Reroute"; d.category = bl::kCat; d.subcategory = "Layout";
    d.description = "A pass-through point for a link: every item arrives at the output exactly as it came in (same kind, same value, same branch path), so a link can be bent around other nodes without changing the data.";
    d.inputs = {In("Input", Kind::Any, Access::Tree, Value::Null(), true)};
    d.outputs = {Out("Output", Kind::Any)};
    d.eval = [](EvalContext& c) {
      const Tree* t = c.TreeIn(0);
      if (!t) return;
      for (const Branch& b : t->branches)
        for (const Value& v : b.items) EmitAt(c, 0, b.path, v);
    };
    r.Add(d);
  }
  // ---- Rotation to Quaternion ----
  {
    NodeDef d; d.name = "Rotation to Quaternion"; d.nick = "RotToQuat"; d.category = bl::kCat; d.subcategory = "Utilities";
    d.description = "The unit quaternion (W, X, Y, Z) of an Euler rotation given as a vector of angles in radians about X, Y and Z (the rotation about X is applied first, then Y, then Z): "
                    "the product qz qy qx of the three axis quaternions, with W = cx cy cz + sx sy sz, X = sx cy cz - cx sy sz, Y = cx sy cz + sx cy sz, Z = cx cy sz - sx sy cz, "
                    "where c and s are the cosine and sine of half the angle. The sign is not normalised, so a turn of 2 pi gives W = -1. "
                    "A value that is not a vector, and a vector with a component that is not finite, are flagged and give no output.";
    d.inputs = {In("Rotation", Kind::Vector, Access::Item, Value::Vector(Vector3d(0, 0, 0)))};
    d.outputs = {Out("W", Kind::Number), Out("X", Kind::Number), Out("Y", Kind::Number), Out("Z", Kind::Number)};
    d.eval = [](EvalContext& c) {
      const Kind k = c.In(0).kind;
      Vector3d e;
      if ((k != Kind::Vector && k != Kind::Point) || !c.In(0).AsVector(e) || !FiniteVec(e)) { c.Fail("Rotation must be a finite vector of angles in radians"); return; }
      double q[4];
      EulerXyzToQuaternion(e.x, e.y, e.z, q);
      for (int i = 0; i < 4; ++i) c.Out(i, Value::Number(q[i]));
    };
    r.Add(d);
  }
  // ---- Text Fragment ----
  {
    NodeDef d; d.name = "Text Fragment"; d.nick = "Fragment"; d.category = "Sets"; d.subcategory = "Text";
    d.description = "The piece of a text that starts at character index Start (0 is the first character) and has Length characters. A character is a Unicode character of the UTF-8 text, not a byte. "
                    "A fragment that runs past the end is cut off there; Start equal to the number of characters gives an empty text. A Start that is below 0 or beyond the number of characters, a negative Length, "
                    "and a Start or Length that is not a whole number are flagged and give no output.";
    d.inputs = {In("Text", Kind::Text, Access::Item, Value::Text("")), In("Start", Kind::Integer, Access::Item, Value::Integer(0)), In("Length", Kind::Integer, Access::Item, Value::Integer(1))};
    d.outputs = {Out("Fragment", Kind::Text)};
    d.eval = [](EvalContext& c) {
      if (c.In(0).kind != Kind::Text) { c.Fail("Text must be a text"); return; }
      double start = 0, len = 0;
      if (!NumIn(c, 1, start) || !NumIn(c, 2, len) || !std::isfinite(start) || !std::isfinite(len) || start != std::floor(start) || len != std::floor(len)) { c.Fail("Start and Length must be whole numbers"); return; }
      const std::string& s = c.In(0).text;
      const std::vector<size_t> starts = CharStarts(s);
      const double count = static_cast<double>(starts.size() - 1);
      if (start < 0 || start > count) { c.Fail("Start must be from 0 to the number of characters"); return; }
      if (len < 0) { c.Fail("Length must be 0 or more"); return; }
      const double stop = std::min(count, start + len);
      const size_t b = starts[static_cast<size_t>(start)], e = starts[static_cast<size_t>(stop)];
      c.Out(0, Value::Text(s.substr(b, e - b)));
    };
    r.Add(d);
  }
  // ---- Stream Gate ----
  {
    NodeDef d; d.name = "Stream Gate"; d.nick = "Gate"; d.category = "Sets"; d.subcategory = "Tree";
    d.description = "Routes a whole stream to one of four outputs, chosen by Gate (0 to 3): that output gets the tree with its branch paths and items unchanged, and the other three outputs stay empty. "
                    "A Gate that is not a whole number from 0 to 3 is flagged and gives no output.";
    d.inputs = {In("Stream", Kind::Any, Access::Tree, Value::Null(), true), In("Gate", Kind::Integer, Access::Item, Value::Integer(0))};
    d.outputs = {Out("Out 0", Kind::Any), Out("Out 1", Kind::Any), Out("Out 2", Kind::Any), Out("Out 3", Kind::Any)};
    d.eval = [](EvalContext& c) {
      double g = 0;
      if (!NumIn(c, 1, g)) { c.Fail("Gate must be a number"); return; }
      if (!(g >= 0 && g <= 3 && g == std::floor(g))) { c.Fail("Gate must be a whole number from 0 to 3"); return; }
      const Tree* t = c.TreeIn(0);
      if (!t) return;
      for (const Branch& b : t->branches)
        for (const Value& v : b.items) EmitAt(c, static_cast<int>(g), b.path, v);
    };
    r.Add(d);
  }
  // ---- Split Tree ----
  {
    NodeDef d; d.name = "Split Tree"; d.nick = "SplitTree"; d.category = "Sets"; d.subcategory = "Tree";
    d.description = "Splits a tree by a path mask. A mask is written {a;b;c} with one element per path index: a whole number (that index), * (any one index) or ** (any run of indices, none included). "
                    "Positive gets every branch whose whole path fits the mask, Negative gets all the others, each with its path and items unchanged. The default mask {**} matches every branch. "
                    "A mask that is not of this form (no braces, an empty or negative or non-numeric element) is flagged and gives no output.";
    d.inputs = {In("Tree", Kind::Any, Access::Tree, Value::Null(), true), In("Mask", Kind::Text, Access::Item, Value::Text("{**}"))};
    d.outputs = {Out("Positive", Kind::Any), Out("Negative", Kind::Any)};
    d.eval = [](EvalContext& c) {
      std::vector<MaskElem> mask;
      if (c.In(1).kind != Kind::Text || !ParseMask(c.In(1).text, mask)) { c.Fail("Mask must look like {0;*;**} with whole numbers, * or **"); return; }
      const Tree* t = c.TreeIn(0);
      if (!t) return;
      for (const Branch& b : t->branches) {
        const int port = MaskMatches(mask, 0, b.path, 0) ? 0 : 1;
        for (const Value& v : b.items) EmitAt(c, port, b.path, v);
      }
    };
    r.Add(d);
  }
}

}  // namespace dino8::flow
