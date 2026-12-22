// Register-row nodes (squad "nodes", sixth wave): Grasshopper Maths / Sets / Vector / Curve / Mesh components that were still
// open Register rows. Every node here has a headless oracle in dino8-kernel/tests/extra/sq6_nodes_*.cpp: a closed form or a
// hand-worked example written in the test, never read back from this code. Behaviour follows the public component descriptions;
// where a description leaves a corner open, the choice made is stated in the node's description text.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "dino8/kernel/boolean_general.h"
#include "dino8/kernel/surface_intersect.h"
#include "flow/FlowBlenderCommon.h"
#include "flow/FlowGraph.h"

namespace dino8::flow {

// Unicode case mapping of the Text Case node (FlowNodesSq13Flow.cpp); false when the culture is not known.
bool UnicodeTextCase(const std::string& s, const std::string& culture, std::string& up, std::string& lo, std::string& title);


namespace {

PortDef In(std::string name, Kind k, Access acc = Access::Item, Value def = Value::Null(), bool optional = false) {
  PortDef p; p.name = name; p.nick = name; p.kind = k; p.access = acc; p.def = std::move(def); p.optional = optional; return p;
}
PortDef Out(std::string name, Kind k) { PortDef p; p.name = name; p.nick = name; p.kind = k; return p; }

// Emits one value to output `port` on an explicit branch path (EvalContext::Out always uses the current branch's path).
void EmitAt(EvalContext& c, int port, const std::vector<int>& path, const Value& v) {
  if (static_cast<int>(c.outputs.size()) <= port) c.outputs.resize(static_cast<size_t>(port) + 1);
  c.outputs[static_cast<size_t>(port)].push_back({path, v});
}

// Equality of two items: numbers by value, text by content, points and vectors by coordinates.
bool SameItem(const Value& a, const Value& b) {
  auto numeric = [](Kind k) { return k == Kind::Number || k == Kind::Integer || k == Kind::Boolean; };
  if (numeric(a.kind) && numeric(b.kind)) return a.num == b.num;
  if (a.kind != b.kind) return false;
  switch (a.kind) {
    case Kind::Text: return a.text == b.text;
    case Kind::Point: case Kind::Vector: return a.point.x == b.point.x && a.point.y == b.point.y && a.point.z == b.point.z;
    default: return false;
  }
}

// An item as text for Concatenate: whole numbers without decimals, other numbers with up to 15 significant digits.
std::string ItemText(const Value& v) {
  if (v.kind == Kind::Number || v.kind == Kind::Integer) {
    char buf[64];
    if (std::fabs(v.num - std::round(v.num)) == 0 && std::fabs(v.num) < 1e15) std::snprintf(buf, sizeof buf, "%.0f", v.num);
    else std::snprintf(buf, sizeof buf, "%.15g", v.num);
    return buf;
  }
  return v.AsText();
}

// ------------------------------------------------------------------------------------------------------------------ Maths

void AddMaths() {
  Registry& r = Registry::Get();
  {
    NodeDef d; d.name = "Number Clamp"; d.nick = "Clamp"; d.category = "Maths"; d.subcategory = "Util";
    d.description = "Clamps a number into a domain: numbers below the domain become its lower bound, numbers above it its upper bound, "
                    "numbers inside (bounds included) pass unchanged. A reversed domain (start above end) is read as the same interval.";
    d.inputs = {In("Number", Kind::Number, Access::Item, Value::Number(0)), In("Domain Start", Kind::Number, Access::Item, Value::Number(0)),
                In("Domain End", Kind::Number, Access::Item, Value::Number(1))};
    d.outputs = {Out("Result", Kind::Number)};
    d.eval = [](EvalContext& c) {
      const double x = c.Num(0), a = c.Num(1), b = c.Num(2);
      if (std::isnan(x) || std::isnan(a) || std::isnan(b)) { c.Fail("Number Clamp needs numbers, not NaN"); return; }
      const double lo = std::min(a, b), hi = std::max(a, b);
      c.Out(0, Value::Number(std::min(std::max(x, lo), hi)));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Closest Number"; d.nick = "Closest"; d.category = "Maths"; d.subcategory = "Util";
    d.description = "The number of a set that lies nearest to a target number, and its index in the set. When two numbers are equally near, the first one in the set wins.";
    d.inputs = {In("Number", Kind::Number, Access::Item, Value::Number(0)), In("Set", Kind::Number, Access::List)};
    d.outputs = {Out("Closest", Kind::Number), Out("Index", Kind::Integer)};
    d.eval = [](EvalContext& c) {
      const double target = c.Num(0);
      long long best = -1;
      double best_dist = std::nan(""), best_val = std::nan("");  // set by the first usable number
      const std::vector<Value>& set = c.List(1);
      for (size_t i = 0; i < set.size(); ++i) {
        double v;
        if (!set[i].AsNumber(v) || std::isnan(v)) continue;
        const double dist = std::fabs(v - target);
        if (best < 0 || dist < best_dist) { best = static_cast<long long>(i); best_dist = dist; best_val = v; }
      }
      if (best < 0) { c.Fail("Closest Number needs a set with at least one number"); return; }
      c.Out(0, Value::Number(best_val));
      c.Out(1, Value::Integer(best));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Prime Test"; d.nick = "Prime"; d.category = "Maths"; d.subcategory = "Util";
    d.description = "True when the integer is a prime number (a whole number above 1 whose only divisors are 1 and itself). 0, 1 and negative numbers are not prime. "
                    "A number with a fraction is rounded to the nearest whole number first; the limit is 9e15.";
    d.inputs = {In("Number", Kind::Integer, Access::Item, Value::Integer(2))};
    d.outputs = {Out("Is Prime", Kind::Boolean)};
    d.eval = [](EvalContext& c) {
      const double v = c.Num(0);
      if (!std::isfinite(v) || std::fabs(v) > 9e15) { c.Fail("Prime Test needs a whole number of at most 9e15"); return; }
      const long long n = std::llround(v);
      bool prime = n >= 2;
      if (prime && n > 3 && (n % 2 == 0 || n % 3 == 0)) prime = false;
      for (long long k = 5; prime && k * k <= n; k += 6) if (n % k == 0 || n % (k + 2) == 0) prime = false;
      c.Out(0, Value::Boolean(prime));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Bounds 2D"; d.nick = "Bnd2D"; d.category = "Maths"; d.subcategory = "Domain";
    d.description = "The smallest rectangle (a 2D domain: a range along U = x and a range along V = y) that encloses a set of points; the z coordinate is ignored. "
                    "A single point gives a domain of zero width and height.";
    d.inputs = {In("Points", Kind::Point, Access::List)};
    d.outputs = {Out("U Min", Kind::Number), Out("U Max", Kind::Number), Out("V Min", Kind::Number), Out("V Max", Kind::Number)};
    d.eval = [](EvalContext& c) {
      bool any = false;
      double u0 = std::nan(""), u1 = u0, v0 = u0, v1 = u0;  // set by the first point
      for (const Value& v : c.List(0)) {
        Point3d p;
        if (!v.AsPoint(p)) continue;
        if (!any) { u0 = u1 = p.x; v0 = v1 = p.y; any = true; continue; }
        u0 = std::min(u0, p.x); u1 = std::max(u1, p.x); v0 = std::min(v0, p.y); v1 = std::max(v1, p.y);
      }
      if (!any) { c.Fail("Bounds 2D needs at least one point"); return; }
      c.Out(0, Value::Number(u0)); c.Out(1, Value::Number(u1)); c.Out(2, Value::Number(v0)); c.Out(3, Value::Number(v1));
    };
    r.Add(d);
  }
}

// ------------------------------------------------------------------------------------------------------------------- Sets

// Splits a format string into literal text and {n} placeholders; false (with a message) for a malformed format.
bool FormatText(const std::string& fmt, const std::vector<const Value*>& args, std::string& out, std::string& why) {
  // `out` is empty on entry (its only caller passes a fresh string).
  for (size_t i = 0; i < fmt.size(); ++i) {
    const char ch = fmt[i];
    if (ch == '{') {
      if (i + 1 < fmt.size() && fmt[i + 1] == '{') { out += '{'; ++i; continue; }
      size_t j = i + 1;
      int n = 0;
      bool digits = false;
      while (j < fmt.size() && fmt[j] >= '0' && fmt[j] <= '9' && n < 1000) { n = n * 10 + (fmt[j] - '0'); ++j; digits = true; }
      if (!digits || j >= fmt.size() || fmt[j] != '}') { why = "The format has a '{' that is not a placeholder like {0}"; return false; }
      if (n >= static_cast<int>(args.size()) || !args[static_cast<size_t>(n)] || args[static_cast<size_t>(n)]->IsNull()) {
        why = "The format uses {" + std::to_string(n) + "} but that input has no value";
        return false;
      }
      out += ItemText(*args[static_cast<size_t>(n)]);
      i = j;
    } else if (ch == '}') {
      if (i + 1 < fmt.size() && fmt[i + 1] == '}') { out += '}'; ++i; continue; }
      why = "The format has a '}' with no matching '{'";
      return false;
    } else {
      out += ch;
    }
  }
  return true;
}

bool IsAsciiLetter(char ch) { return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z'); }
bool IsAsciiDigit(char ch) { return ch >= '0' && ch <= '9'; }

void AddSets() {
  Registry& r = Registry::Get();
  {
    NodeDef d; d.name = "Longest List"; d.nick = "Longest"; d.category = "Sets"; d.subcategory = "List";
    d.description = "Matches the lengths of two lists to the longer one by repeating the last item of the shorter list. "
                    "A list that is empty cannot be extended and stays empty (the other list is returned unchanged, with a warning).";
    d.inputs = {In("List A", Kind::Any, Access::List), In("List B", Kind::Any, Access::List)};
    d.outputs = {Out("List A", Kind::Any), Out("List B", Kind::Any)};
    d.eval = [](EvalContext& c) {
      std::vector<Value> a = c.List(0), b = c.List(1);
      if (a.empty() || b.empty()) {
        if (a.size() != b.size()) c.Warn("An empty list cannot be lengthened by repeating its last item");
      } else {
        const size_t n = std::max(a.size(), b.size());
        while (a.size() < n) a.push_back(a.back());
        while (b.size() < n) b.push_back(b.back());
      }
      c.OutList(0, a);
      c.OutList(1, b);
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Weave"; d.nick = "Weave"; d.category = "Sets"; d.subcategory = "List";
    d.description = "Weaves up to three streams into one list with a pattern. The pattern is a list of stream numbers (0, 1 or 2) that repeats over and over: "
                    "each entry takes the next unused item of that stream. A stream that has run out is skipped; weaving ends when every stream the pattern names is used up.";
    d.inputs = {In("Pattern", Kind::Integer, Access::List), In("Stream 0", Kind::Any, Access::List), In("Stream 1", Kind::Any, Access::List),
                In("Stream 2", Kind::Any, Access::List, Value::Null(), true)};
    d.outputs = {Out("Result", Kind::Any)};
    d.eval = [](EvalContext& c) {
      std::vector<int> pattern;
      for (const Value& v : c.List(0)) { double x; if (v.AsNumber(x)) pattern.push_back(static_cast<int>(std::llround(std::clamp(x, -1e6, 1e6)))); }
      if (pattern.empty()) { c.Fail("Weave needs a pattern of stream numbers"); return; }
      for (int p : pattern) if (p < 0 || p > 2) { c.Fail("The pattern names stream " + std::to_string(p) + "; only streams 0, 1 and 2 exist"); return; }
      const std::vector<Value>* streams[3] = {&c.List(1), &c.List(2), &c.List(3)};
      size_t used[3] = {0, 0, 0};
      std::vector<Value> out;
      // Weaving ends after one whole turn of the pattern in which every stream the pattern names was already used up (idle counts the entries of the turn that took nothing).
      size_t idle = 0, k = 0;
      while (idle < pattern.size()) {
        const int s = pattern[k % pattern.size()];
        ++k;
        if (used[s] < streams[s]->size()) { out.push_back((*streams[s])[used[s]++]); idle = 0; }
        else ++idle;
      }
      c.OutList(0, out);
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Repeat Data"; d.nick = "Repeat"; d.category = "Sets"; d.subcategory = "Sequence";
    d.description = "Repeats a list over and over (first item to last, then the first again) until the result has the requested length. "
                    "A length of 0 gives an empty list; a negative length, or a length above 1000000, is flagged.";
    d.inputs = {In("Data", Kind::Any, Access::List), In("Length", Kind::Integer, Access::Item, Value::Integer(1))};
    d.outputs = {Out("Data", Kind::Any)};
    d.eval = [](EvalContext& c) {
      const long long n = c.Int(1);
      if (n < 0) { c.Fail("Repeat Data needs a length of 0 or more"); return; }
      if (n > 1000000) { c.Fail("Repeat Data is limited to 1000000 items"); return; }
      const std::vector<Value>& src = c.List(0);
      if (n > 0 && src.empty()) { c.Fail("Repeat Data has no data to repeat"); return; }
      std::vector<Value> out;
      for (long long i = 0; i < n; ++i) out.push_back(src[static_cast<size_t>(i) % src.size()]);
      c.OutList(0, out);
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Set Intersection"; d.nick = "SetInt"; d.category = "Sets"; d.subcategory = "Sets";
    d.description = "The items that are in both sets, each listed once, in the order they first appear in Set A. Numbers compare by value, text by content, points by coordinates.";
    d.inputs = {In("Set A", Kind::Any, Access::List), In("Set B", Kind::Any, Access::List)};
    d.outputs = {Out("Intersection", Kind::Any)};
    d.eval = [](EvalContext& c) {
      std::vector<Value> out;
      for (const Value& a : c.List(0)) {
        bool in_b = false, seen = false;
        for (const Value& b : c.List(1)) if (SameItem(a, b)) { in_b = true; break; }
        for (const Value& o : out) if (SameItem(a, o)) { seen = true; break; }
        if (in_b && !seen) out.push_back(a);
      }
      c.OutList(0, out);
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Delete Duplicate Points"; d.nick = "CullPt"; d.category = "Sets"; d.subcategory = "Sets";
    d.description = "Removes points that lie within a tolerance (distance less than or equal to Tolerance) of a point that is already kept; the first point of each cluster is the one kept. "
                    "Index gives, for every input point, the position of the kept point it became; Valence gives how many input points each kept point stands for.";
    d.inputs = {In("Points", Kind::Point, Access::List), In("Tolerance", Kind::Number, Access::Item, Value::Number(0.001))};
    d.outputs = {Out("Points", Kind::Point), Out("Index", Kind::Integer), Out("Valence", Kind::Integer)};
    d.eval = [](EvalContext& c) {
      const double tol = std::max(0.0, c.Num(1, 0.001));
      const double cell = tol > 0 ? tol : 1.0;
      using Cell = std::array<long long, 3>;
      auto cell_of = [&](const Point3d& p) {
        auto f = [&](double v) { return static_cast<long long>(std::floor(std::clamp(v / cell, -4e18, 4e18))); };
        return Cell{f(p.x), f(p.y), f(p.z)};
      };
      std::map<Cell, std::vector<int>> grid;  // kept point numbers per cell
      std::vector<Point3d> kept;
      std::vector<long long> valence, index;
      for (const Value& v : c.List(0)) {
        Point3d p;
        if (!v.AsPoint(p)) continue;
        const Cell cc = cell_of(p);
        // The point joins the FIRST kept point (lowest number) within the tolerance, whichever grid cell that one sits in, so mirroring the input does not change the grouping.
        int hit = -1;
        for (long long dx = -1; dx <= 1; ++dx)
          for (long long dy = -1; dy <= 1; ++dy)
            for (long long dz = -1; dz <= 1; ++dz) {
              auto it = grid.find(Cell{cc[0] + dx, cc[1] + dy, cc[2] + dz});
              if (it == grid.end()) continue;
              for (int k : it->second) {
                if (hit >= 0 && k > hit) continue;
                const Point3d& q = kept[static_cast<size_t>(k)];
                const double dist = std::sqrt((p.x - q.x) * (p.x - q.x) + (p.y - q.y) * (p.y - q.y) + (p.z - q.z) * (p.z - q.z));
                if (dist <= tol) hit = k;
              }
            }
        if (hit < 0) {
          hit = static_cast<int>(kept.size());
          kept.push_back(p);
          valence.push_back(0);
          grid[cc].push_back(hit);
        }
        ++valence[static_cast<size_t>(hit)];
        index.push_back(hit);
      }
      std::vector<Value> pts, idx, val;
      for (const Point3d& p : kept) pts.push_back(Value::Point(p));
      for (long long i : index) idx.push_back(Value::Integer(i));
      for (long long n : valence) val.push_back(Value::Integer(n));
      c.OutList(0, pts); c.OutList(1, idx); c.OutList(2, val);
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Concatenate"; d.nick = "Concat"; d.category = "Sets"; d.subcategory = "Text";
    d.description = "Builds text from a format with numbered placeholders: {0} is replaced by input A, {1} by B and {2} by C. Whole numbers print without decimals, other numbers with up to 15 significant digits. "
                    "Write {{ and }} for a literal brace. A placeholder whose input has no value, or a malformed format, is flagged.";
    d.inputs = {In("Format", Kind::Text, Access::Item, Value::Text("{0}")), In("A", Kind::Any, Access::Item, Value::Null(), true),
                In("B", Kind::Any, Access::Item, Value::Null(), true), In("C", Kind::Any, Access::Item, Value::Null(), true)};
    d.outputs = {Out("Result", Kind::Text)};
    d.eval = [](EvalContext& c) {
      std::string out, why;
      const std::vector<const Value*> args = {&c.In(1), &c.In(2), &c.In(3)};
      if (!FormatText(c.Text(0), args, out, why)) { c.Fail(why); return; }
      c.Out(0, Value::Text(out));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Text Case"; d.nick = "Case"; d.category = "Sets"; d.subcategory = "Text";
    d.description = "The text in upper case, in lower case and in title case. With the Culture left empty only the ASCII letters A-Z change; other characters are kept. "
                    "In title case a letter is capital when it is the first character or follows a character that is not a letter, a digit or an apostrophe; every other letter is lower case. "
                    "Culture \"invariant\" applies the simple one-to-one Unicode case mapping to the letters of Latin-1 (U+00C0-U+00FF), Latin Extended-A (U+0100-U+017F), Greek (U+0386-U+03CE) and Cyrillic (U+0400-U+045F) as well "
                    "(sharp s, U+0138 and U+0149 have no simple capital and are kept; the final sigma capitalises to Sigma); \"tr\" and \"az\" do the same with the Turkish dotted and dotless i (i to capital I with dot, capital I to dotless i). "
                    "Any other Culture is flagged. Letters outside the ranges above are kept.";
    d.inputs = {In("Text", Kind::Text, Access::Item, Value::Text("")), In("Culture", Kind::Text, Access::Item, Value::Text(""))};
    d.outputs = {Out("Upper", Kind::Text), Out("Lower", Kind::Text), Out("Title", Kind::Text)};
    d.eval = [](EvalContext& c) {
      const std::string s = c.Text(0);
      if (!c.Text(1).empty()) {
        std::string u2, l2, t2;
        if (!UnicodeTextCase(s, c.Text(1), u2, l2, t2)) { c.Fail("Culture must be empty, invariant, tr or az"); return; }
        c.Out(0, Value::Text(u2)); c.Out(1, Value::Text(l2)); c.Out(2, Value::Text(t2));
        return;
      }
      std::string up = s, lo = s, ti = s;
      for (size_t i = 0; i < s.size(); ++i) {
        const char ch = s[i];
        if (ch >= 'a' && ch <= 'z') up[i] = static_cast<char>(ch - 32);
        if (ch >= 'A' && ch <= 'Z') lo[i] = static_cast<char>(ch + 32);
        const bool starts = i == 0 || !(IsAsciiLetter(s[i - 1]) || IsAsciiDigit(s[i - 1]) || s[i - 1] == '\'');
        if (IsAsciiLetter(ch)) ti[i] = starts ? up[i] : lo[i];
      }
      c.Out(0, Value::Text(up)); c.Out(1, Value::Text(lo)); c.Out(2, Value::Text(ti));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Flip Matrix"; d.nick = "Flip"; d.category = "Sets"; d.subcategory = "Tree";
    d.description = "Transposes a tree whose branches all have the same length: item j of branch i becomes item i of the new branch {j}. "
                    "A tree whose branches differ in length is flagged.";
    d.inputs = {In("Tree", Kind::Any, Access::Tree)};
    d.outputs = {Out("Tree", Kind::Any)};
    d.eval = [](EvalContext& c) {
      const Tree* t = c.TreeIn(0);
      if (!t || t->branches.empty()) return;
      const size_t n = t->branches.front().items.size();
      for (const Branch& b : t->branches) if (b.items.size() != n) { c.Fail("Flip Matrix needs branches of equal length"); return; }
      for (size_t j = 0; j < n; ++j)
        for (const Branch& b : t->branches) EmitAt(c, 0, {static_cast<int>(j)}, b.items[j]);
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Shift Paths"; d.nick = "ShiftP"; d.category = "Sets"; d.subcategory = "Tree";
    d.description = "Adds an offset to every index of every branch path of a tree: with Offset 2 the branch {0;1} becomes {2;3}. The items are not changed. "
                    "A shift that would make an index negative is flagged.";
    d.inputs = {In("Tree", Kind::Any, Access::Tree), In("Offset", Kind::Integer, Access::Item, Value::Integer(0))};
    d.outputs = {Out("Tree", Kind::Any)};
    d.eval = [](EvalContext& c) {
      const Tree* t = c.TreeIn(0);
      if (!t) return;
      const long long off = c.Int(1);
      for (const Branch& b : t->branches) {
        std::vector<int> p = b.path;
        for (int& idx : p) {
          const long long v = static_cast<long long>(idx) + off;
          if (v < 0 || v > 2000000000LL) { c.Fail("The shift moves a path index below 0"); return; }
          idx = static_cast<int>(v);
        }
        for (const Value& v : b.items) EmitAt(c, 0, p, v);
      }
    };
    r.Add(d);
  }
}

// ----------------------------------------------------------------------------------------------------------------- Vector

Vector3d Cross(const Vector3d& a, const Vector3d& b) { return Vector3d(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
double Dot(const Vector3d& a, const Vector3d& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
double Len(const Vector3d& a) { return std::sqrt(Dot(a, a)); }

// Eigen decomposition of a symmetric 3x3 matrix by cyclic Jacobi rotations: eigenvalues ascending, eigenvectors as columns of v.
void Eigen3(double a[3][3], double w[3], double v[3][3]) {
  for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) v[i][j] = i == j ? 1.0 : 0.0;
  for (int sweep = 0; sweep < 60; ++sweep) {
    const double off = std::fabs(a[0][1]) + std::fabs(a[0][2]) + std::fabs(a[1][2]);
    if (off < 1e-300) break;
    for (int p = 0; p < 2; ++p)
      for (int q = p + 1; q < 3; ++q) {
        if (std::fabs(a[p][q]) < 1e-300) continue;
        const double theta = (a[q][q] - a[p][p]) / (2 * a[p][q]);
        const double t = (theta >= 0 ? 1.0 : -1.0) / (std::fabs(theta) + std::sqrt(theta * theta + 1));
        const double cs = 1 / std::sqrt(t * t + 1), sn = t * cs;
        for (int k = 0; k < 3; ++k) { const double akp = a[k][p], akq = a[k][q]; a[k][p] = cs * akp - sn * akq; a[k][q] = sn * akp + cs * akq; }
        for (int k = 0; k < 3; ++k) { const double apk = a[p][k], aqk = a[q][k]; a[p][k] = cs * apk - sn * aqk; a[q][k] = sn * apk + cs * aqk; }
        for (int k = 0; k < 3; ++k) { const double vkp = v[k][p], vkq = v[k][q]; v[k][p] = cs * vkp - sn * vkq; v[k][q] = sn * vkp + cs * vkq; }
      }
  }
  int order[3] = {0, 1, 2};
  std::sort(order, order + 3, [&](int x, int y) { return a[x][x] < a[y][y]; });
  double v2[3][3];
  for (int k = 0; k < 3; ++k) { w[k] = a[order[k]][order[k]]; for (int i = 0; i < 3; ++i) v2[i][k] = v[i][order[k]]; }
  for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) v[i][j] = v2[i][j];
}

void AddVector() {
  Registry& r = Registry::Get();
  {
    NodeDef d; d.name = "Vector Mass Addition"; d.nick = "VMassAdd"; d.category = "Vector"; d.subcategory = "Vector";
    d.description = "The sum of a list of vectors, and the running (partial) sums after each vector. An empty list sums to the zero vector.";
    d.inputs = {In("Vectors", Kind::Vector, Access::List)};
    d.outputs = {Out("Result", Kind::Vector), Out("Partial Results", Kind::Vector)};
    d.eval = [](EvalContext& c) {
      Vector3d sum(0, 0, 0);
      std::vector<Value> partial;
      for (const Value& v : c.List(0)) {
        Vector3d x;
        if (!v.AsVector(x)) continue;
        sum = Vector3d(sum.x + x.x, sum.y + x.y, sum.z + x.z);
        partial.push_back(Value::Vector(sum));
      }
      c.Out(0, Value::Vector(sum));
      c.OutList(1, partial);
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Barycentric"; d.nick = "Bary"; d.category = "Vector"; d.subcategory = "Point";
    d.description = "The point with barycentric coordinates (U, V, W) in the triangle A, B, C: P = (U*A + V*B + W*C) / (U + V + W). "
                    "The weights are divided by their sum, so (1, 1, 2) and (0.25, 0.25, 0.5) give the same point; weights that sum to zero are flagged.";
    d.inputs = {In("A", Kind::Point, Access::Item, Value::Point(Point3d(0, 0, 0))), In("B", Kind::Point, Access::Item, Value::Point(Point3d(1, 0, 0))),
                In("C", Kind::Point, Access::Item, Value::Point(Point3d(0, 1, 0))), In("U", Kind::Number, Access::Item, Value::Number(1.0 / 3.0)),
                In("V", Kind::Number, Access::Item, Value::Number(1.0 / 3.0)), In("W", Kind::Number, Access::Item, Value::Number(1.0 / 3.0))};
    d.outputs = {Out("Point", Kind::Point)};
    d.eval = [](EvalContext& c) {
      const Point3d a = c.Pt(0), b = c.Pt(1), p = c.Pt(2);
      const double u = c.Num(3), v = c.Num(4), w = c.Num(5), s = u + v + w;
      if (!(std::fabs(s) > 1e-300)) { c.Fail("The barycentric weights sum to zero"); return; }
      c.Out(0, Value::Point(Point3d((u * a.x + v * b.x + w * p.x) / s, (u * a.y + v * b.y + w * p.y) / s, (u * a.z + v * b.z + w * p.z) / s)));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Align Plane"; d.nick = "AlignPl"; d.category = "Vector"; d.subcategory = "Plane";
    d.description = "Turns a plane about its own normal (its origin and normal stay) so that its X axis points along the Direction projected into the plane. "
                    "Angle is the signed turn in radians (positive counter-clockwise seen from the normal). A direction parallel to the normal has no projection and is flagged.";
    d.inputs = {In("Plane", Kind::Plane, Access::Item, Value::PlaneV(Plane{})), In("Direction", Kind::Vector, Access::Item, Value::Vector(Vector3d(1, 0, 0)))};
    d.outputs = {Out("Plane", Kind::Plane), Out("Angle", Kind::Number)};
    d.eval = [](EvalContext& c) {
      const Plane pl = c.PlaneIn(0);
      const Vector3d dir = c.Vec(1, Vector3d(1, 0, 0));
      Vector3d n = Cross(pl.x, pl.y);
      const double nl = Len(n);
      if (!(nl > 0)) { c.Fail("The plane is degenerate"); return; }
      n = Vector3d(n.x / nl, n.y / nl, n.z / nl);
      const double along = Dot(dir, n);
      Vector3d proj(dir.x - along * n.x, dir.y - along * n.y, dir.z - along * n.z);
      const double pn = Len(proj), dn = Len(dir);
      if (!(pn > 1e-12 * std::max(dn, 1e-300)) || !(dn > 0)) { c.Fail("The direction is parallel to the plane normal, so it has no projection into the plane"); return; }
      const Vector3d nx(proj.x / pn, proj.y / pn, proj.z / pn);
      const Vector3d ny = Cross(n, nx);
      // atan2 does not depend on the length of the old X axis (both arguments scale with it), and a plane with an X axis of length 0 was refused above.
      const Vector3d ox = pl.x;
      const double angle = std::atan2(Dot(Cross(ox, nx), n), Dot(ox, nx));
      Plane out;
      out.origin = pl.origin; out.x = nx; out.y = ny;
      c.Out(0, Value::PlaneV(out));
      c.Out(1, Value::Number(angle));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Plane Fit"; d.nick = "PlFit"; d.category = "Vector"; d.subcategory = "Plane";
    d.description = "The least-squares plane through a set of points: its origin is the average of the points and its normal is the direction in which the points vary least "
                    "(the eigenvector of the smallest eigenvalue of their covariance). The normal is turned, if needed, so that its first non-zero component among Z, Y, X is positive. "
                    "Deviation is the largest distance from any point to the plane. Fewer than three points, or points on one line, are flagged.";
    d.inputs = {In("Points", Kind::Point, Access::List)};
    d.outputs = {Out("Plane", Kind::Plane), Out("Deviation", Kind::Number)};
    d.eval = [](EvalContext& c) {
      std::vector<Point3d> pts;
      for (const Value& v : c.List(0)) { Point3d p; if (v.AsPoint(p)) pts.push_back(p); }
      if (pts.size() < 3) { c.Fail("Plane Fit needs at least three points"); return; }
      Point3d cen(0, 0, 0);
      for (const Point3d& p : pts) { cen.x += p.x; cen.y += p.y; cen.z += p.z; }
      const double cnt = static_cast<double>(pts.size());
      cen = Point3d(cen.x / cnt, cen.y / cnt, cen.z / cnt);
      double m[3][3] = {{0, 0, 0}, {0, 0, 0}, {0, 0, 0}};
      for (const Point3d& p : pts) {
        const double q[3] = {p.x - cen.x, p.y - cen.y, p.z - cen.z};
        for (size_t i = 0; i < std::size(q); ++i) for (size_t j = 0; j < std::size(q); ++j) m[i][j] += q[i] * q[j];
      }
      double w[3], e[3][3];
      Eigen3(m, w, e);
      // w[2] is the largest eigenvalue: a middle eigenvalue above 1e-12 times it is above 0, so one test covers coincident points (w[2] = 0) as well as points on a line.
      if (!(w[1] > 1e-12 * w[2])) { c.Fail("The points are on one line (or coincide), so they do not fix a plane"); return; }
      Vector3d n(e[0][0], e[1][0], e[2][0]), x(e[0][2], e[1][2], e[2][2]);
      const double eps = 1e-9;
      const double lead = std::fabs(n.z) > eps ? n.z : std::fabs(n.y) > eps ? n.y : n.x;
      if (lead < 0) n = Vector3d(-n.x, -n.y, -n.z);
      const Vector3d y = Cross(n, x);
      Plane out;
      out.origin = cen; out.x = x; out.y = y;
      double dev = 0;
      for (const Point3d& p : pts) dev = std::max(dev, std::fabs((p.x - cen.x) * n.x + (p.y - cen.y) * n.y + (p.z - cen.z) * n.z));
      c.Out(0, Value::PlaneV(out));
      c.Out(1, Value::Number(dev));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Rectangular"; d.nick = "Grid"; d.category = "Vector"; d.subcategory = "Grid";
    d.description = "A rectangular grid centred on the origin of a plane: Extent X and Extent Y count the cells on EACH side of the origin, so the grid has 2*Extent X by 2*Extent Y cells "
                    "of Size X by Size Y and (2*Extent X + 1) by (2*Extent Y + 1) points. Cells are closed 4-corner polylines wound counter-clockwise seen from the plane's normal, starting at the corner with the lowest indices; points and cells are returned row by row "
                    "(one branch {j} per row along the plane's Y axis, items running along X). Extents are limited to 100.";
    d.inputs = {In("Plane", Kind::Plane, Access::Item, Value::PlaneV(Plane{})), In("Size X", Kind::Number, Access::Item, Value::Number(1)),
                In("Size Y", Kind::Number, Access::Item, Value::Number(1)), In("Extent X", Kind::Integer, Access::Item, Value::Integer(2)),
                In("Extent Y", Kind::Integer, Access::Item, Value::Integer(2))};
    d.outputs = {Out("Cells", Kind::Curve), Out("Points", Kind::Point)};
    d.eval = [](EvalContext& c) {
      const Plane pl = c.PlaneIn(0);
      const double sx = c.Num(1, 1), sy = c.Num(2, 1);
      const int ex = c.Int(3, 2), ey = c.Int(4, 2);
      if (!(sx > 0) || !(sy > 0)) { c.Fail("The cell sizes must be positive"); return; }
      if (ex < 0 || ey < 0 || ex > 100 || ey > 100) { c.Fail("The extents must be between 0 and 100"); return; }
      auto at = [&](int i, int j) { return pl.At(i * sx, j * sy); };
      for (int j = -ey; j <= ey; ++j)
        for (int i = -ex; i <= ex; ++i) EmitAt(c, 1, {j + ey}, Value::Point(at(i, j)));
      for (int j = -ey; j < ey; ++j)
        for (int i = -ex; i < ex; ++i)
          EmitAt(c, 0, {j + ey}, Value::Curve(bl::PolyCurve({at(i, j), at(i + 1, j), at(i + 1, j + 1), at(i, j + 1)}, true)));
    };
    r.Add(d);
  }
}

// ----------------------------------------------------------------------------------------- Display, Params, Transform, Curve

// Hue/saturation/lightness to red/green/blue by the standard sextant formula (each in 0..1).
void HslToRgb(double h, double s, double l, double& r, double& g, double& b) {
  h = h - std::floor(h);
  s = std::clamp(s, 0.0, 1.0);
  l = std::clamp(l, 0.0, 1.0);
  const double chroma = (1 - std::fabs(2 * l - 1)) * s;
  const double hp = h * 6.0;
  const double x = chroma * (1 - std::fabs(std::fmod(hp, 2.0) - 1));
  double r1 = 0, g1 = 0, b1 = 0;
  if (hp < 1) { r1 = chroma; g1 = x; }
  else if (hp < 2) { r1 = x; g1 = chroma; }
  else if (hp < 3) { g1 = chroma; b1 = x; }
  else if (hp < 4) { g1 = x; b1 = chroma; }
  else if (hp < 5) { r1 = x; b1 = chroma; }
  else { r1 = chroma; b1 = x; }
  const double m = l - chroma / 2;
  r = r1 + m; g = g1 + m; b = b1 + m;
}

void AddMisc() {
  Registry& r = Registry::Get();
  {
    NodeDef d; d.name = "Colour HSL"; d.nick = "HSL"; d.category = "Display"; d.subcategory = "Colour";
    d.description = "A colour from hue, saturation and lightness, each from 0 to 1 (hue 0 and 1 are red, 1/3 green, 2/3 blue); hue wraps around, saturation and lightness are clamped to 0..1. "
                    "Alpha is the opacity from 0 to 1.";
    d.inputs = {In("Hue", Kind::Number, Access::Item, Value::Number(0)), In("Saturation", Kind::Number, Access::Item, Value::Number(1)),
                In("Lightness", Kind::Number, Access::Item, Value::Number(0.5)), In("Alpha", Kind::Number, Access::Item, Value::Number(1))};
    d.outputs = {Out("Colour", Kind::Colour)};
    d.eval = [](EvalContext& c) {
      double r_, g_, b_;
      HslToRgb(c.Num(0), c.Num(1, 1), c.Num(2, 0.5), r_, g_, b_);
      c.Out(0, Value::ColourV(Colour{static_cast<float>(r_), static_cast<float>(g_), static_cast<float>(b_), static_cast<float>(std::clamp(c.Num(3, 1), 0.0, 1.0))}));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Text"; d.nick = "Text"; d.category = "Params"; d.subcategory = "Primitive";
    d.description = "A text string parameter: the text typed into the node (or wired in) is passed on unchanged, including quotes, backslashes, tabs, line breaks and non-ASCII characters.";
    d.inputs = {In("Text", Kind::Text, Access::Item, Value::Text(""))};
    d.outputs = {Out("Text", Kind::Text)};
    d.eval = [](EvalContext& c) { c.Out(0, Value::Text(c.Text(0))); };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Rectangular Array"; d.nick = "ArrRect"; d.category = "Transform"; d.subcategory = "Array";
    d.description = "Copies the geometry in a 3D lattice: copy (i, j, k) is moved by i * Unit X + j * Unit Y + k * Unit Z, for i < Count X, j < Count Y, k < Count Z. "
                    "The unit vectors carry the spacing (their lengths); copies are listed with i running fastest, then j, then k. A count of 0 or less gives an empty list; counts are limited to 100 each and 10000 copies in all.";
    d.inputs = {In("Geometry", Kind::Any), In("Unit X", Kind::Vector, Access::Item, Value::Vector(Vector3d(1, 0, 0))),
                In("Unit Y", Kind::Vector, Access::Item, Value::Vector(Vector3d(0, 1, 0))), In("Unit Z", Kind::Vector, Access::Item, Value::Vector(Vector3d(0, 0, 1))),
                In("Count X", Kind::Integer, Access::Item, Value::Integer(3)), In("Count Y", Kind::Integer, Access::Item, Value::Integer(3)),
                In("Count Z", Kind::Integer, Access::Item, Value::Integer(1))};
    d.outputs = {Out("Geometry", Kind::Any)};
    d.eval = [](EvalContext& c) {
      const long long nx = c.Int(4, 3), ny = c.Int(5, 3), nz = c.Int(6, 1);
      std::vector<Value> out;
      if (nx <= 0 || ny <= 0 || nz <= 0) { c.OutList(0, out); return; }
      if (nx > 100 || ny > 100 || nz > 100 || nx * ny * nz > 10000) { c.Fail("Rectangular Array is limited to 100 copies per direction and 10000 in all"); return; }
      const Vector3d ux = c.Vec(1, Vector3d(1, 0, 0)), uy = c.Vec(2, Vector3d(0, 1, 0)), uz = c.Vec(3, Vector3d(0, 0, 1));
      for (long long k = 0; k < nz; ++k)
        for (long long j = 0; j < ny; ++j)
          for (long long i = 0; i < nx; ++i) {
            const Vector3d s(i * ux.x + j * uy.x + k * uz.x, i * ux.y + j * uy.y + k * uz.y, i * ux.z + j * uy.z + k * uz.z);
            out.push_back(c.In(0).Transformed(ON_Xform::TranslationTransformation(s)));
          }
      c.OutList(0, out);
    };
    r.Add(d);
  }

  {
    NodeDef d; d.name = "Offset Curve Loose"; d.nick = "OffLoose"; d.category = "Curve"; d.subcategory = "Util";
    d.description = "Offsets a curve by moving its control points: every control point of the control polygon moves sideways so that the polygon's edges shift by Distance "
                    "(mitred at the corners: a point moves along the bisector of its two edges' normals). The curve keeps its degree, knots and number of control points. "
                    "Sideways is the left of the direction of travel, seen from the tip of the plane's normal (a negative Distance goes right); a closed curve's polygon is closed. "
                    "The result is a loose offset, not an exact one. Rational curves, a polygon that doubles back on itself, and an edge parallel to the plane normal are flagged.";
    d.inputs = {In("Curve", Kind::Curve), In("Distance", Kind::Number, Access::Item, Value::Number(1)), In("Plane", Kind::Plane, Access::Item, Value::PlaneV(Plane{}))};
    d.outputs = {Out("Curve", Kind::Curve)};
    d.eval = [](EvalContext& c) {
      if (!c.In(0).curve) { c.Fail("Offset Curve Loose needs a curve"); return; }
      ON_NurbsCurve nc = c.In(0).curve->raw();
      if (nc.IsRational()) { c.Fail("Offset Curve Loose does not offset rational curves (move the control points of a curve without weights)"); return; }
      const double dist = c.Num(1, 1);
      const Plane pl = c.PlaneIn(2);
      Vector3d n = Cross(pl.x, pl.y);
      const double nl = Len(n);
      if (!(nl > 0)) { c.Fail("The plane is degenerate"); return; }
      n = Vector3d(n.x / nl, n.y / nl, n.z / nl);
      const int cnt = nc.CVCount();
      if (cnt < 2) { c.Fail("The curve has too few control points"); return; }
      std::vector<Point3d> p(static_cast<size_t>(cnt));
      for (int i = 0; i < cnt; ++i) { ON_3dPoint q; nc.GetCV(i, q); p[static_cast<size_t>(i)] = Point3d(q.x, q.y, q.z); }
      const bool closed = cnt > 2 && p.front().DistanceTo(p.back()) < 1e-12;
      // unit left normals of the polygon's edges (edges of zero length are skipped)
      std::vector<Vector3d> left;
      std::vector<int> edge_from(static_cast<size_t>(cnt), -1);  // index in `left` of the edge starting at each point (-1 if none)
      std::vector<int> edge_to(static_cast<size_t>(cnt), -1);    // index in `left` of the edge ending at each point
      for (int i = 0; i + 1 < cnt; ++i) {
        const Vector3d e(p[static_cast<size_t>(i + 1)].x - p[static_cast<size_t>(i)].x, p[static_cast<size_t>(i + 1)].y - p[static_cast<size_t>(i)].y, p[static_cast<size_t>(i + 1)].z - p[static_cast<size_t>(i)].z);
        const double el = Len(e);
        if (!(el > 1e-12)) continue;
        Vector3d ln = Cross(n, Vector3d(e.x / el, e.y / el, e.z / el));
        const double ll = Len(ln);
        if (!(ll > 1e-9)) { c.Fail("A control polygon edge is parallel to the plane normal"); return; }
        left.push_back(Vector3d(ln.x / ll, ln.y / ll, ln.z / ll));
        edge_from[static_cast<size_t>(i)] = static_cast<int>(left.size()) - 1;
        edge_to[static_cast<size_t>(i + 1)] = static_cast<int>(left.size()) - 1;
      }
      if (left.empty()) { c.Fail("The control polygon has no length"); return; }
      // a point with no edge of its own on one side (a repeated control point) takes the nearest edge on that side
      for (int i = 1; i < cnt; ++i) if (edge_to[static_cast<size_t>(i)] < 0) edge_to[static_cast<size_t>(i)] = edge_to[static_cast<size_t>(i - 1)];
      for (int i = cnt - 2; i >= 0; --i) if (edge_from[static_cast<size_t>(i)] < 0) edge_from[static_cast<size_t>(i)] = edge_from[static_cast<size_t>(i + 1)];
      std::vector<Point3d> q = p;
      for (int i = 0; i < cnt; ++i) {
        int a = edge_to[static_cast<size_t>(i)], b = edge_from[static_cast<size_t>(i)];
        if (closed && (i == 0 || i == cnt - 1)) { a = edge_to[static_cast<size_t>(cnt - 1)]; b = edge_from[0]; }
        Vector3d shift;
        if (a < 0 && b < 0) continue;
        if (a < 0 || b < 0) { const Vector3d& l = left[static_cast<size_t>(a < 0 ? b : a)]; shift = l; }
        else {
          const Vector3d& l0 = left[static_cast<size_t>(a)];
          const Vector3d& l1 = left[static_cast<size_t>(b)];
          const double den = 1 + Dot(l0, l1);
          if (!(den > 1e-9)) { c.Fail("The control polygon doubles back on itself at control point " + std::to_string(i)); return; }
          shift = Vector3d((l0.x + l1.x) / den, (l0.y + l1.y) / den, (l0.z + l1.z) / den);
        }
        q[static_cast<size_t>(i)] = Point3d(p[static_cast<size_t>(i)].x + dist * shift.x, p[static_cast<size_t>(i)].y + dist * shift.y, p[static_cast<size_t>(i)].z + dist * shift.z);
      }
      for (int i = 0; i < cnt; ++i) nc.SetCV(i, ON_3dPoint(q[static_cast<size_t>(i)]));
      kernel::NurbsCurve out; out.raw() = nc;
      c.Out(0, Value::Curve(out));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Rectangle 3Pt"; d.nick = "Rec3Pt"; d.category = "Curve"; d.subcategory = "Primitive";
    d.description = "The rectangle with one side from point A to point B; its other sides extend from A and B perpendicular to AB, as far as point C lies from the line AB (on C's side). "
                    "Corners run A, B, B + h, A + h. Length is the perimeter; a C on the line AB, or A equal to B, is flagged.";
    d.inputs = {In("Point A", Kind::Point, Access::Item, Value::Point(Point3d(0, 0, 0))), In("Point B", Kind::Point, Access::Item, Value::Point(Point3d(10, 0, 0))),
                In("Point C", Kind::Point, Access::Item, Value::Point(Point3d(0, 5, 0)))};
    d.outputs = {Out("Rectangle", Kind::Curve), Out("Length", Kind::Number)};
    d.eval = [](EvalContext& c) {
      const Point3d a = c.Pt(0), b = c.Pt(1), p = c.Pt(2);
      const Vector3d ab(b.x - a.x, b.y - a.y, b.z - a.z), ac(p.x - a.x, p.y - a.y, p.z - a.z);
      const double abl = Len(ab);
      if (!(abl > 1e-12)) { c.Fail("Points A and B coincide"); return; }
      const double t = Dot(ac, ab) / (abl * abl);
      const Vector3d h(ac.x - t * ab.x, ac.y - t * ab.y, ac.z - t * ab.z);
      const double hl = Len(h);
      if (!(hl > 1e-12 * std::max(abl, 1e-300))) { c.Fail("Point C is on the line through A and B"); return; }
      const Point3d a2(a.x + h.x, a.y + h.y, a.z + h.z), b2(b.x + h.x, b.y + h.y, b.z + h.z);
      c.Out(0, Value::Curve(bl::PolyCurve({a, b, b2, a2}, true)));
      c.Out(1, Value::Number(2 * (abl + hl)));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Arc SED"; d.nick = "ArcSED"; d.category = "Curve"; d.subcategory = "Primitive";
    d.description = "The circular arc that starts at Start, leaves it heading along Direction (the tangent at the start) and ends at End. "
                    "With the plane of the arc, its radius and its angle in radians. A direction along the chord (a straight line), a zero direction, or Start equal to End is flagged.";
    d.inputs = {In("Start", Kind::Point, Access::Item, Value::Point(Point3d(0, 0, 0))), In("End", Kind::Point, Access::Item, Value::Point(Point3d(10, 10, 0))),
                In("Direction", Kind::Vector, Access::Item, Value::Vector(Vector3d(1, 0, 0)))};
    d.outputs = {Out("Arc", Kind::Curve), Out("Plane", Kind::Plane), Out("Radius", Kind::Number), Out("Angle", Kind::Number)};
    d.eval = [](EvalContext& c) {
      const Point3d s = c.Pt(0), e = c.Pt(1);
      const Vector3d dir = c.Vec(2, Vector3d(1, 0, 0));
      ON_Arc arc;
      if (Len(dir) < 1e-12 || !arc.Create(ON_3dPoint(s), ON_3dVector(dir), ON_3dPoint(e)) || !arc.IsValid()) {
        c.Fail("No arc starts at Start with that direction and ends at End (the direction is zero or along the chord, or the points coincide)");
        return;
      }
      ON_NurbsCurve nc;
      arc.GetNurbForm(nc);
      kernel::NurbsCurve out; out.raw() = nc;
      c.Out(0, Value::Curve(out));
      c.Out(1, Value::PlaneV(Plane::FromON(arc.plane)));
      c.Out(2, Value::Number(arc.radius));
      c.Out(3, Value::Number(arc.AngleRadians()));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Bezier Span"; d.nick = "BezSpan"; d.category = "Curve"; d.subcategory = "Spline";
    d.description = "The cubic Bezier span from Start to End whose derivative (velocity vector) at its two ends is the given tangent vectors: "
                    "control points Start, Start + Start Tangent / 3, End - End Tangent / 3, End. Parameter domain 0 to 1.";
    d.inputs = {In("Start", Kind::Point, Access::Item, Value::Point(Point3d(0, 0, 0))), In("Start Tangent", Kind::Vector, Access::Item, Value::Vector(Vector3d(3, 0, 0))),
                In("End Tangent", Kind::Vector, Access::Item, Value::Vector(Vector3d(3, 0, 0))), In("End", Kind::Point, Access::Item, Value::Point(Point3d(10, 0, 0)))};
    d.outputs = {Out("Span", Kind::Curve)};
    d.eval = [](EvalContext& c) {
      const Point3d p0 = c.Pt(0), p3 = c.Pt(3);
      const Vector3d t0 = c.Vec(1, Vector3d(3, 0, 0)), t1 = c.Vec(2, Vector3d(3, 0, 0));
      ON_NurbsCurve nc(3, false, 4, 4);
      nc.MakeClampedUniformKnotVector();
      nc.SetCV(0, ON_3dPoint(p0));
      nc.SetCV(1, ON_3dPoint(p0.x + t0.x / 3, p0.y + t0.y / 3, p0.z + t0.z / 3));
      nc.SetCV(2, ON_3dPoint(p3.x - t1.x / 3, p3.y - t1.y / 3, p3.z - t1.z / 3));
      nc.SetCV(3, ON_3dPoint(p3));
      if (!nc.IsValid()) { c.Fail("The Bezier span could not be built"); return; }
      kernel::NurbsCurve out; out.raw() = nc;
      c.Out(0, Value::Curve(out));
    };
    r.Add(d);
  }
}

// ---------------------------------------------------------------------------------------------- Surface, Curve (dash, boxes)

// The right-hand normal of a closed polygon's point order (Newell), unit length; false for a degenerate polygon.
bool PolygonNormal(const std::vector<Point3d>& pts, Vector3d& n) {
  Vector3d s(0, 0, 0);
  for (size_t i = 0; i < pts.size(); ++i) {
    const Point3d& a = pts[i];
    const Point3d& b = pts[(i + 1) % pts.size()];
    s.x += (a.y - b.y) * (a.z + b.z); s.y += (a.z - b.z) * (a.x + b.x); s.z += (a.x - b.x) * (a.y + b.y);
  }
  const double l = Len(s);
  if (!(l > 1e-300)) return false;
  n = Vector3d(s.x / l, s.y / l, s.z / l);
  return true;
}

void AddGeometryExtras() {
  Registry& r = Registry::Get();
  {
    NodeDef d; d.name = "Is Planar"; d.nick = "IsPlanar"; d.category = "Surface"; d.subcategory = "Analysis";
    d.description = "True when every point of a surface lies within the tolerance of one plane; Plane is that plane (through a point of the surface, normal along the surface normal). "
                    "A surface that is not planar gives False and no plane.";
    d.inputs = {In("Surface", Kind::Surface), In("Tolerance", Kind::Number, Access::Item, Value::Number(1e-6))};
    d.outputs = {Out("Planar", Kind::Boolean), Out("Plane", Kind::Plane)};
    d.eval = [](EvalContext& c) {
      if (!c.In(0).surface) { c.Fail("Is Planar needs a surface"); return; }
      const double tol = std::max(1e-12, c.Num(1, 1e-6));
      ON_Plane plane;
      const bool planar = c.In(0).surface->raw().IsPlanar(&plane, tol);
      c.Out(0, Value::Boolean(planar));
      if (planar) c.Out(1, Value::PlaneV(Plane::FromON(plane)));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Dash Pattern"; d.nick = "Dash"; d.category = "Curve"; d.subcategory = "Division";
    d.description = "Cuts a curve into dashes along its length. Pattern lists the lengths dash, gap, dash, gap, ... and repeats; a pattern with an odd count repeats twice over, "
                    "so [2] means dash 2, gap 2. The last dash is cut off where the curve ends. A negative length, a pattern whose dashes all have length 0, or more than 20000 dashes is flagged. "
                    "Seam is a curve parameter of a closed curve where the pattern starts (the first dash begins there and the last is cut off where the curve comes back to it); empty means the curve's own start, and a seam on an open curve or outside the curve's domain is flagged. "
                    "Several curves in one list are dashed one after the other, each with its own branch: the dashes of the k-th curve of a branch go to the sub-branch {branch; k}, while a branch that holds a single curve keeps its dashes in that branch itself.";
    d.inputs = {In("Curve", Kind::Curve), In("Pattern", Kind::Number, Access::List), In("Seam", Kind::Number, Access::Item, Value::Null(), true)};
    d.outputs = {Out("Dashes", Kind::Curve)};
    d.eval = [](EvalContext& c) {
      if (!c.In(0).curve) { c.Fail("Dash Pattern needs a curve"); return; }
      std::vector<double> pat;
      for (const Value& v : c.List(1)) { double x; if (v.AsNumber(x)) pat.push_back(x); }
      if (pat.empty()) { c.Fail("Dash Pattern needs a pattern of lengths"); return; }
      double dash_sum = 0;
      for (size_t i = 0; i < pat.size(); ++i) {
        if (!(pat[i] >= 0) || !std::isfinite(pat[i])) { c.Fail("Dash Pattern lengths must be 0 or more"); return; }
        if (i % 2 == 0 || pat.size() % 2 == 1) dash_sum += pat[i];
      }
      if (!(dash_sum > 0)) { c.Fail("Dash Pattern: every dash of the pattern has length 0"); return; }
      kernel::NurbsCurve crv = *c.In(0).curve;
      if (c.Has(2)) {
        const double seam = c.Num(2, std::nan(""));
        const kernel::Interval d0 = crv.Domain();
        if (!crv.raw().IsClosed()) { c.Fail("Dash Pattern: a seam needs a closed curve"); return; }
        if (!(seam >= d0.min && seam <= d0.max)) { c.Fail("Dash Pattern: the seam is outside the domain of the curve"); return; }
        if (seam > d0.min && seam < d0.max && !crv.raw().ChangeClosedCurveSeam(seam)) { c.Fail("Dash Pattern: the seam of the curve could not be moved"); return; }
      }
      const double total = crv.LengthToTolerance(1e-12);
      if (!(total > 0) || !std::isfinite(total)) { c.Fail("Dash Pattern: the curve has no length"); return; }
      const kernel::Interval dm = crv.Domain();
      auto param_at = [&](double s) {
        if (s <= 0) return dm.min;
        if (s >= total) return dm.max;
        return crv.ParameterAtArcLength(s, 1e-12);
      };
      std::vector<Value> dashes;
      double pos = 0;
      for (size_t k = 0; pos < total; ++k) {
        const double len = pat[k % pat.size()];
        const bool is_dash = k % 2 == 0;
        if (is_dash && len > 0) {
          if (dashes.size() >= 20000) { c.Fail("Dash Pattern is limited to 20000 dashes"); return; }
          const double t0 = param_at(pos), t1 = param_at(std::min(pos + len, total));
          kernel::NurbsCurve piece = crv;
          if (t1 > t0 && piece.Trim(t0, t1) != kernel::Result::Failed) dashes.push_back(Value::Curve(piece));
        }
        pos += len;
      }
      if (c.count > 1) c.path.push_back(c.index);
      c.OutList(0, dashes);
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Box Rectangle"; d.nick = "BoxRec"; d.category = "Surface"; d.subcategory = "Primitive";
    d.description = "A closed solid box from a rectangle and a height: the rectangle is pushed by Height along its right-hand normal (the rectangle's corners counter-clockwise seen from the normal; "
                    "a negative Height pushes the other way). Any closed planar curve gives the prism over it. An open or non-planar curve and a zero height are flagged.";
    d.inputs = {In("Rectangle", Kind::Curve), In("Height", Kind::Number, Access::Item, Value::Number(10))};
    d.outputs = {Out("Box", Kind::Brep)};
    d.eval = [](EvalContext& c) {
      bl::Poly poly;
      if (!c.In(0).curve || !bl::CurvePoly(c.In(0), poly)) { c.Fail("Box Rectangle needs a rectangle curve"); return; }
      const double h = c.Num(1, 10);
      if (!(std::fabs(h) > 1e-12)) { c.Fail("Box Rectangle needs a height other than 0"); return; }
      ON_Plane plane;
      Vector3d n;
      if (!c.In(0).curve->raw().IsClosed() || !c.In(0).curve->raw().IsPlanar(&plane, 1e-6) || !PolygonNormal(poly.pts, n)) {
        c.Fail("Box Rectangle needs a closed planar curve");
        return;
      }
      try {
        c.Out(0, Value::BrepV(kernel::Brep::Extrude(*c.In(0).curve, Vector3d(n.x * h, n.y * h, n.z * h), true)));
      } catch (const std::exception& e) {
        c.Fail(std::string("Box Rectangle could not build the box: ") + e.what());
      }
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Center Box"; d.nick = "CBox"; d.category = "Surface"; d.subcategory = "Primitive";
    d.description = "A closed solid box centred on the origin of a plane: X Size along the plane's X axis, Y Size along its Y axis and Z Size along its normal, each measured across the whole box "
                    "(half on each side of the origin). The plane's axes are taken as perpendicular unit directions. A size of 0 or less is flagged.";
    d.inputs = {In("Plane", Kind::Plane, Access::Item, Value::PlaneV(Plane{})), In("X Size", Kind::Number, Access::Item, Value::Number(10)),
                In("Y Size", Kind::Number, Access::Item, Value::Number(10)), In("Z Size", Kind::Number, Access::Item, Value::Number(10))};
    d.outputs = {Out("Box", Kind::Brep)};
    d.eval = [](EvalContext& c) {
      const Plane pl = c.PlaneIn(0);
      const double sx = c.Num(1, 10), sy = c.Num(2, 10), sz = c.Num(3, 10);
      if (!(sx > 0) || !(sy > 0) || !(sz > 0)) { c.Fail("Center Box needs sizes above 0"); return; }
      const Vector3d ux = pl.x, uy = pl.y;
      const double lx = Len(ux), ly = Len(uy);
      if (!(lx > 0) || !(ly > 0)) { c.Fail("The plane is degenerate"); return; }
      const Vector3d ex(ux.x / lx, ux.y / lx, ux.z / lx), ey(uy.x / ly, uy.y / ly, uy.z / ly);
      Vector3d n = Cross(ex, ey);
      const double nl = Len(n);
      if (!(nl > 1e-12)) { c.Fail("The plane is degenerate"); return; }
      n = Vector3d(n.x / nl, n.y / nl, n.z / nl);
      const double hx = sx / 2, hy = sy / 2, hz = sz / 2;
      auto at = [&](double u, double v, double w) {
        return Point3d(pl.origin.x + ex.x * u + ey.x * v + n.x * w, pl.origin.y + ex.y * u + ey.y * v + n.y * w, pl.origin.z + ex.z * u + ey.z * v + n.z * w);
      };
      const kernel::NurbsCurve rect = bl::PolyCurve({at(-hx, -hy, -hz), at(hx, -hy, -hz), at(hx, hy, -hz), at(-hx, hy, -hz)}, true);
      try {
        c.Out(0, Value::BrepV(kernel::Brep::Extrude(rect, Vector3d(n.x * sz, n.y * sz, n.z * sz), true)));
      } catch (const std::exception& e) {
        c.Fail(std::string("Center Box could not build the box: ") + e.what());
      }
    };
    r.Add(d);
  }
}

// ------------------------------------------------------------------------------------------- Brep components (second batch)

// A component that already exists under another name, registered again under the Grasshopper name, tab and sub-tab.
void AliasNode(const char* from, const char* name, const char* nick, const char* category, const char* sub) {
  Registry& r = Registry::Get();
  const NodeDef* src = r.Find(from);
  if (!src) return;
  NodeDef d = *src;
  d.name = name; d.nick = nick; d.category = category; d.subcategory = sub;
  r.Add(d);
}

void AddBrepComponents() {
  Registry& r = Registry::Get();
  AliasNode("Subdivision Surface", "Mesh Subdivide", "MSubd", "Mesh", "Util");
  AliasNode("Boolean Union", "Solid Union", "SUnion", "Intersect", "Shape");
  {
    NodeDef d; d.name = "Brep Wireframe"; d.nick = "Wire"; d.category = "Surface"; d.subcategory = "Util";
    d.description = "The edge curves of a Brep, one curve per edge (an edge shared by two faces is listed once); a single surface gives its four boundary edges. "
                    "Edges of zero length (the collapsed edge at a pole) are left out.";
    d.inputs = {In("Brep", Kind::Brep)};
    d.outputs = {Out("Edges", Kind::Curve)};
    d.eval = [](EvalContext& c) {
      const Value& v = c.In(0);
      kernel::Brep local;
      const kernel::Brep* br = v.brep.get();
      if (!br && v.surface) {
        try { local = kernel::Brep::FromSurface(*v.surface); br = &local; } catch (const std::exception&) { br = nullptr; }
      }
      if (!br) { c.Fail("Brep Wireframe needs a Brep or a surface"); return; }
      const ON_Brep& b = br->raw();
      std::vector<kernel::NurbsCurve> found;
      for (int i = 0; i < b.m_E.Count(); ++i) {
        ON_NurbsCurve nc;
        if (b.m_E[i].GetNurbForm(nc) <= 0 || !nc.IsValid()) continue;
        kernel::NurbsCurve out; out.raw() = nc;
        found.push_back(out);
      }
      if (found.empty()) {
        // A Brep made of separate untrimmed faces (the Box component's kind) has no edge objects: its edges are the boundaries of its faces.
        for (int f = 0; f < b.m_F.Count(); ++f) {
          const ON_Surface* srf = b.m_F[f].SurfaceOf();
          if (!srf) continue;
          for (int dir = 0; dir < 2; ++dir) {
            const ON_Interval across = srf->Domain(1 - dir);
            for (double cst : {across.Min(), across.Max()}) {
              ON_Curve* iso = srf->IsoCurve(dir, cst);
              if (!iso) continue;
              ON_NurbsCurve nc;
              if (iso->GetNurbForm(nc) > 0 && nc.IsValid()) { kernel::NurbsCurve out; out.raw() = nc; found.push_back(out); }
              delete iso;
            }
          }
        }
      }
      std::vector<Value> edges;
      std::vector<std::array<Point3d, 3>> keep;  // start, end, middle of each curve listed so far
      for (const kernel::NurbsCurve& cv : found) {
        if (!(cv.Length(64) > 1e-12)) continue;  // collapsed edge at a pole
        const kernel::Interval dm = cv.Domain();
        const Point3d a = cv.PointAt(dm.min), e = cv.PointAt(dm.max), m = cv.PointAt(0.5 * (dm.min + dm.max));
        bool dup = false;
        for (const auto& k : keep) {
          const bool same_dir = a.DistanceTo(k[0]) < 1e-7 && e.DistanceTo(k[1]) < 1e-7;
          const bool flipped = a.DistanceTo(k[1]) < 1e-7 && e.DistanceTo(k[0]) < 1e-7;
          if ((same_dir || flipped) && m.DistanceTo(k[2]) < 1e-7) { dup = true; break; }
        }
        if (dup) continue;
        keep.push_back({a, e, m});
        edges.push_back(Value::Curve(cv));
      }
      c.OutList(0, edges);
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Brep x Curve"; d.nick = "BxC"; d.category = "Intersect"; d.subcategory = "Mathematical";
    d.description = "The points where a curve passes through the faces of a Brep (trimmed faces only), in order along the curve, with the curve parameter of each. "
                    "A point where the curve meets two faces at once (an edge or corner) is listed once.";
    d.inputs = {In("Brep", Kind::Brep), In("Curve", Kind::Curve)};
    d.outputs = {Out("Points", Kind::Point), Out("Parameters", Kind::Number)};
    d.eval = [](EvalContext& c) {
      if (!c.In(0).brep || !c.In(1).curve) { c.Fail("Brep x Curve needs a Brep and a curve"); return; }
      kernel::IntersectOptions opt;
      opt.tolerance = 1e-11;
      opt.mesh_tolerance = 1e-3;
      std::vector<kernel::CurveBrepHit> hits = kernel::IntersectCurveBrep(c.In(1).curve->raw(), c.In(0).brep->raw(), opt);
      std::sort(hits.begin(), hits.end(), [](const kernel::CurveBrepHit& a, const kernel::CurveBrepHit& b) { return a.hit.t < b.hit.t; });
      std::vector<Value> pts, ts;
      Point3d last(0, 0, 0);
      for (const kernel::CurveBrepHit& h : hits) {
        if (!pts.empty() && last.DistanceTo(h.hit.point) < 1e-7) continue;
        last = h.hit.point;
        pts.push_back(Value::Point(h.hit.point));
        ts.push_back(Value::Number(h.hit.t));
      }
      c.OutList(0, pts);
      c.OutList(1, ts);
    };
    r.Add(d);
  }

  {
    NodeDef d; d.name = "Split Brep"; d.nick = "SplitB"; d.category = "Intersect"; d.subcategory = "Shape";
    d.description = "Cuts a solid Brep with cutters, one cutter after the other: a plane splits every piece into the part on each side of the plane (the part on the side its normal points to comes first, the part on the other side second), "
                    "a closed solid cutter splits every piece into the part outside it and the part inside it. A cutter that misses a piece leaves it whole. Parts that fall apart into separate bodies are listed as separate pieces. "
                    "Together the pieces fill the original solid (cuts by planes that cross each other are as exact as the kernel's repeated plane split, about 2e-6 in volume). Cutters must be planes or Breps.";
    d.inputs = {In("Brep", Kind::Brep), In("Cutters", Kind::Any, Access::List)};
    d.outputs = {Out("Pieces", Kind::Brep)};
    d.eval = [](EvalContext& c) {
      if (!c.In(0).brep) { c.Fail("Split Brep needs a Brep"); return; }
      std::vector<kernel::Brep> pieces = {*c.In(0).brep};
      try {
        for (const Value& cut : c.List(1)) {
          std::vector<kernel::Brep> next;
          for (const kernel::Brep& piece : pieces) {
            std::vector<kernel::Brep> parts;
            if (cut.kind == Kind::Plane) {
              Vector3d n = cut.plane.Normal();
              const double nl = Len(n);
              if (!(nl > 0)) { c.Fail("A cutter plane is degenerate"); return; }
              n = Vector3d(n.x / nl, n.y / nl, n.z / nl);
              const double offset = n.x * cut.plane.origin.x + n.y * cut.plane.origin.y + n.z * cut.plane.origin.z;
              auto halves = kernel::SplitBrepByPlane(piece, n, offset);
              parts = {halves.first, halves.second};
            } else if (cut.kind == Kind::Brep && cut.brep) {
              auto halves = kernel::SplitBrepBySolid(piece, *cut.brep);
              parts = {halves.first, halves.second};
            } else {
              c.Fail("Split Brep cutters must be planes or Breps");
              return;
            }
            int kept = 0;
            for (kernel::Brep& part : parts) if (part.FaceCount() > 0) { next.push_back(part); ++kept; }
            if (kept == 0) next.push_back(piece);
          }
          pieces = next;
        }
        std::vector<Value> out;
        for (const kernel::Brep& piece : pieces) {
          std::vector<kernel::Brep> bodies = piece.SplitDisjointPieces();
          if (bodies.size() > 1) for (const kernel::Brep& b : bodies) out.push_back(Value::BrepV(b));
          else out.push_back(Value::BrepV(piece));
        }
        c.OutList(0, out);
      } catch (const std::exception& e) {
        c.Fail(std::string("Split Brep failed: ") + e.what());
      }
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Merge Faces"; d.nick = "MergeF"; d.category = "Surface"; d.subcategory = "Primitive";
    d.description = "Joins faces of a Brep that lie in the same plane and share an edge into one face, repeatedly, until no such pair is left. "
                    "Merged is the number of joins made (the face count drops by that many). Faces further out of plane than the tolerance are not joined.";
    d.inputs = {In("Brep", Kind::Brep), In("Tolerance", Kind::Number, Access::Item, Value::Number(1e-6))};
    d.outputs = {Out("Brep", Kind::Brep), Out("Merged", Kind::Integer)};
    d.eval = [](EvalContext& c) {
      if (!c.In(0).brep) { c.Fail("Merge Faces needs a Brep"); return; }
      const double tol = c.Num(1, 1e-6);
      if (!(tol > 0) || !std::isfinite(tol)) { c.Fail("Merge Faces needs a tolerance above 0"); return; }
      kernel::Brep copy = *c.In(0).brep;
      int merged = 0;
      try { merged = copy.MergeCoplanarFaces(tol); } catch (const std::exception& e) { c.Fail(std::string("Merge Faces failed: ") + e.what()); return; }
      c.Out(0, Value::BrepV(copy));
      c.Out(1, Value::Integer(merged));
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Rebuild Surface"; d.nick = "RebuildS"; d.category = "Surface"; d.subcategory = "Util";
    d.description = "Refits a surface as a non-rational NURBS surface with exactly U Count by V Count control points of degree U Degree by V Degree over the same parameter domain "
                    "(least squares through a 64 by 64 grid of samples, corners interpolated). A surface the new net can represent comes back unchanged in shape; Deviation is the largest distance between the "
                    "old and the new surface found on a finer grid. A count that is not above its degree, or a degree below 1, is flagged.";
    d.inputs = {In("Surface", Kind::Surface), In("U Count", Kind::Integer, Access::Item, Value::Integer(4)), In("V Count", Kind::Integer, Access::Item, Value::Integer(4)),
                In("U Degree", Kind::Integer, Access::Item, Value::Integer(3)), In("V Degree", Kind::Integer, Access::Item, Value::Integer(3))};
    d.outputs = {Out("Surface", Kind::Surface), Out("Deviation", Kind::Number)};
    d.eval = [](EvalContext& c) {
      if (!c.In(0).surface) { c.Fail("Rebuild Surface needs a surface"); return; }
      const int uc = c.Int(1, 4), vc = c.Int(2, 4), ud = c.Int(3, 3), vd = c.Int(4, 3);
      if (ud < 1 || vd < 1 || uc <= ud || vc <= vd) { c.Fail("Rebuild Surface needs degrees of 1 or more and more control points than the degree in each direction"); return; }
      if (uc > 200 || vc > 200 || ud > 11 || vd > 11) { c.Fail("Rebuild Surface is limited to 200 control points and degree 11 per direction"); return; }
      kernel::NurbsSurface out;
      double dev = std::nan("");  // set by the refit
      try {
        if (c.In(0).surface->Rebuild(uc, vc, ud, vd, out, &dev, std::max(64, uc + 1), std::max(64, vc + 1)) == kernel::Result::Failed) { c.Fail("The refit failed (singular system)"); return; }
      } catch (const std::exception& e) { c.Fail(std::string("Rebuild Surface failed: ") + e.what()); return; }
      c.Out(0, Value::Surface(out));
      c.Out(1, Value::Number(dev));
    };
    r.Add(d);
  }
}

// ------------------------------------------------------------------------------------------------------------------ Mesh

void AddMesh() {
  Registry& r = Registry::Get();
  {
    NodeDef d; d.name = "Mesh Area"; d.nick = "MArea"; d.category = "Mesh"; d.subcategory = "Analysis";
    d.description = "The total area of the faces of a mesh. Every face is measured as a polygon (the area of its Newell normal vector), which is exact for flat faces; an n-gon counts once.";
    d.inputs = {In("Mesh", Kind::Mesh)};
    d.outputs = {Out("Area", Kind::Number)};
    d.eval = [](EvalContext& c) {
      const kernel::Mesh* m = bl::MeshOf(c.In(0));
      if (!m) { c.Fail("Mesh Area needs a mesh"); return; }
      const bl::MD md = bl::ReadMesh(m->raw());
      std::vector<std::vector<int>> rings;
      bool wire = false;
      if (!bl::PolygonRings(md, rings, wire)) { c.Fail("Mesh Area could not read the faces of the mesh"); return; }
      double area = 0;
      for (const auto& ring : rings) {
        Vector3d n(0, 0, 0);
        for (size_t i = 0; i < ring.size(); ++i) {
          const Point3d& a = md.v[static_cast<size_t>(ring[i])];
          const Point3d& b = md.v[static_cast<size_t>(ring[(i + 1) % ring.size()])];
          n.x += (a.y - b.y) * (a.z + b.z); n.y += (a.z - b.z) * (a.x + b.x); n.z += (a.x - b.x) * (a.y + b.y);
        }
        area += 0.5 * Len(n);
      }
      c.Out(0, Value::Number(area));
    };
    r.Add(d);
  }

  {
    NodeDef d; d.name = "Mesh Curvature"; d.nick = "MCurv"; d.category = "Mesh"; d.subcategory = "Analysis";
    d.description = "Discrete curvature at every vertex of a closed, consistently wound mesh. Gaussian = angle defect / vertex area, the defect being 2*pi minus the sum of the face angles at the vertex; "
                    "Mean = (1/4 of the sum over its edges of edge length * signed dihedral angle) / vertex area, positive where the surface is convex (normals pointing out); "
                    "Area = one share of every face around the vertex (a face of k corners gives 1/k of its area to each corner). Vertices on a boundary edge are not measured and give 0 (the node warns). "
                    "Faces may have any number of corners; an edge shared by more than two faces, or faces wound against each other, is flagged.";
    d.inputs = {In("Mesh", Kind::Mesh)};
    d.outputs = {Out("Gaussian", Kind::Number), Out("Mean", Kind::Number), Out("Area", Kind::Number)};
    d.eval = [](EvalContext& c) {
      const kernel::Mesh* m = bl::MeshOf(c.In(0));
      if (!m) { c.Fail("Mesh Curvature needs a mesh"); return; }
      const bl::MD md = bl::ReadMesh(m->raw());
      std::vector<std::vector<int>> rings;
      bool wire = false;
      if (!bl::PolygonRings(md, rings, wire) || rings.empty()) { c.Fail("Mesh Curvature could not read the faces of the mesh"); return; }
      const size_t nv = md.v.size();
      std::vector<double> angle_sum(nv, 0.0), area(nv, 0.0), mean_acc(nv, 0.0);
      std::vector<bool> boundary(nv, false), used(nv, false);
      std::vector<Vector3d> normal(rings.size());
      struct Use { size_t ring; int a, b; };
      std::map<std::pair<int, int>, std::vector<Use>> edges;
      auto sub = [](const Point3d& a, const Point3d& b) { return Vector3d(a.x - b.x, a.y - b.y, a.z - b.z); };
      for (size_t r = 0; r < rings.size(); ++r) {
        const std::vector<int>& ring = rings[r];
        Vector3d nsum(0, 0, 0);
        for (size_t i = 0; i < ring.size(); ++i) {
          const Point3d& a = md.v[static_cast<size_t>(ring[i])];
          const Point3d& b = md.v[static_cast<size_t>(ring[(i + 1) % ring.size()])];
          nsum.x += (a.y - b.y) * (a.z + b.z); nsum.y += (a.z - b.z) * (a.x + b.x); nsum.z += (a.x - b.x) * (a.y + b.y);
        }
        const double nl = Len(nsum);
        if (!(nl > 1e-300)) { c.Fail("Mesh Curvature found a face of zero area"); return; }
        normal[r] = Vector3d(nsum.x / nl, nsum.y / nl, nsum.z / nl);
        for (size_t i = 0; i < ring.size(); ++i) {
          const int cur = ring[i], prev = ring[(i + ring.size() - 1) % ring.size()], next = ring[(i + 1) % ring.size()];
          used[static_cast<size_t>(cur)] = true;
          const Vector3d vn = sub(md.v[static_cast<size_t>(next)], md.v[static_cast<size_t>(cur)]), vp = sub(md.v[static_cast<size_t>(prev)], md.v[static_cast<size_t>(cur)]);
          double ang = std::atan2(Dot(Cross(vn, vp), normal[r]), Dot(vn, vp));  // interior angle, turning from the next edge to the previous one
          if (ang < 0) ang += 2 * 3.14159265358979323846;
          angle_sum[static_cast<size_t>(cur)] += ang;
          area[static_cast<size_t>(cur)] += 0.5 * nl / static_cast<double>(ring.size());
          edges[{std::min(cur, next), std::max(cur, next)}].push_back({r, cur, next});
        }
      }
      for (const auto& kv : edges) {
        const std::vector<Use>& u = kv.second;
        if (u.size() == 1) { boundary[static_cast<size_t>(kv.first.first)] = boundary[static_cast<size_t>(kv.first.second)] = true; continue; }
        if (u.size() != 2) { c.Fail("Mesh Curvature found an edge shared by " + std::to_string(u.size()) + " faces"); return; }
        if (u[0].a != u[1].b || u[0].b != u[1].a) { c.Fail("Mesh Curvature found two faces wound against each other"); return; }
        const Point3d& pa = md.v[static_cast<size_t>(u[0].a)];
        const Point3d& pb = md.v[static_cast<size_t>(u[0].b)];
        const Vector3d e = sub(pb, pa);
        const double len = Len(e);
        const Vector3d eh(e.x / len, e.y / len, e.z / len);
        const double theta = std::atan2(Dot(Cross(normal[u[0].ring], normal[u[1].ring]), eh), Dot(normal[u[0].ring], normal[u[1].ring]));
        mean_acc[static_cast<size_t>(kv.first.first)] += 0.25 * len * theta;
        mean_acc[static_cast<size_t>(kv.first.second)] += 0.25 * len * theta;
      }
      std::vector<Value> gauss, mean, areas;
      bool skipped = false;
      for (size_t i = 0; i < nv; ++i) {
        if (!used[i]) { gauss.push_back(Value::Number(0)); mean.push_back(Value::Number(0)); areas.push_back(Value::Number(0)); continue; }
        areas.push_back(Value::Number(area[i]));
        if (boundary[i] || !(area[i] > 0)) { skipped = true; gauss.push_back(Value::Number(0)); mean.push_back(Value::Number(0)); continue; }
        gauss.push_back(Value::Number((2 * 3.14159265358979323846 - angle_sum[i]) / area[i]));
        mean.push_back(Value::Number(mean_acc[i] / area[i]));
      }
      if (skipped) c.Warn("Vertices on a boundary edge are not measured and give 0");
      c.OutList(0, gauss); c.OutList(1, mean); c.OutList(2, areas);
    };
    r.Add(d);
  }
  {
    NodeDef d; d.name = "Face Normals"; d.nick = "FNorm"; d.category = "Mesh"; d.subcategory = "Analysis";
    d.description = "The unit normal of every face of a mesh (right-hand rule along the face's vertex order) and the centre of every face (the average of its corner points). "
                    "A face of zero area has a zero normal. An n-gon counts once.";
    d.inputs = {In("Mesh", Kind::Mesh)};
    d.outputs = {Out("Normals", Kind::Vector), Out("Centres", Kind::Point)};
    d.eval = [](EvalContext& c) {
      const kernel::Mesh* m = bl::MeshOf(c.In(0));
      if (!m) { c.Fail("Face Normals needs a mesh"); return; }
      const bl::MD md = bl::ReadMesh(m->raw());
      std::vector<std::vector<int>> rings;
      bool wire = false;
      if (!bl::PolygonRings(md, rings, wire)) { c.Fail("Face Normals could not read the faces of the mesh"); return; }
      std::vector<Value> normals, centres;
      for (const auto& ring : rings) {
        Vector3d n(0, 0, 0);
        Point3d cen(0, 0, 0);
        for (size_t i = 0; i < ring.size(); ++i) {
          const Point3d& a = md.v[static_cast<size_t>(ring[i])];
          const Point3d& b = md.v[static_cast<size_t>(ring[(i + 1) % ring.size()])];
          n.x += (a.y - b.y) * (a.z + b.z); n.y += (a.z - b.z) * (a.x + b.x); n.z += (a.x - b.x) * (a.y + b.y);
          cen.x += a.x; cen.y += a.y; cen.z += a.z;
        }
        const double len = Len(n), k = static_cast<double>(ring.size());
        normals.push_back(Value::Vector(len > 0 ? Vector3d(n.x / len, n.y / len, n.z / len) : Vector3d(0, 0, 0)));
        centres.push_back(Value::Point(Point3d(cen.x / k, cen.y / k, cen.z / k)));
      }
      c.OutList(0, normals);
      c.OutList(1, centres);
    };
    r.Add(d);
  }
}

}  // namespace

void RegisterSq6Nodes() {
  AddMaths();
  AddSets();
  AddVector();
  AddMisc();
  AddGeometryExtras();
  AddMesh();
  AddBrepComponents();
}

}  // namespace dino8::flow
