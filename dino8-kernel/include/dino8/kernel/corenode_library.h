// Dino 8 core nodes: pure list, math and text functions over the value model of corenode_values.h, a table that declares every
// node (name, ordered typed inputs, output type) and the lacing rule that applies a node over lists. Header only, pure C++17.
// Every node returns a Result; a refusal carries a message of the form "<node>: <reason>".
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

#include "dino8/kernel/corenode_values.h"

namespace dino8 {
namespace kernel {
namespace corenodes {

struct Port {
  std::string name;
  std::string type;  // any, bool, number, int, string, list, dictionary
};

struct NodeSpec {
  std::string name;
  std::vector<Port> ports;  // when variadic the last port repeats zero or more times
  bool variadic = false;
  std::string output;
};

struct Result {
  bool ok = false;
  Value value;
  std::string message;
};

using Args = std::vector<Value>;

namespace detail {

inline Result Good(Value v) {
  Result r;
  r.ok = true;
  r.value = std::move(v);
  return r;
}

inline Result Bad(const std::string& why) {
  Result r;
  r.message = why;
  return r;
}

inline bool IsWhole(double d) { return std::isfinite(d) && std::floor(d) == d && std::fabs(d) <= 1e15; }

inline long long Whole(const Value& v) { return static_cast<long long>(v.number); }

inline bool TypeAccepts(const std::string& type, const Value& v) {
  if (type == "any") return true;
  if (type == "number") return v.kind == Kind::Number && std::isfinite(v.number);
  if (type == "int") return v.kind == Kind::Number && IsWhole(v.number);
  if (type == "string") return v.kind == Kind::String;
  if (type == "list") return v.kind == Kind::List;
  return v.kind == Kind::Dictionary;
}

inline Value Numbers(const std::vector<double>& xs) {
  std::vector<Value> out;
  for (double x : xs) out.push_back(MakeNumber(x));
  return MakeList(out);
}

// true when some item equals `item` structurally
inline bool Has(const std::vector<Value>& items, const Value& item) {
  for (const Value& x : items)
    if (DeepEqual(x, item)) return true;
  return false;
}

inline void Flatten(const std::vector<Value>& in, long long depth, std::vector<Value>& out) {
  for (const Value& v : in) {
    if (v.kind == Kind::List && depth != 0) Flatten(v.items, depth - 1, out);
    else out.push_back(v);
  }
}

inline Result NumberList(const Value& list, std::vector<double>& xs) {
  for (std::size_t i = 0; i < list.items.size(); ++i) {
    if (list.items[i].kind != Kind::Number || !std::isfinite(list.items[i].number)) return Bad("item " + std::to_string(i) + " is not a number");
    xs.push_back(list.items[i].number);
  }
  return Good(MakeNull());
}

inline Result Finite(double d) {
  if (!std::isfinite(d)) return Bad("the result is not finite");
  return Good(MakeNumber(d));
}

inline Result Shifted(const Args& a) {
  const std::vector<Value>& src = a[0].items;
  const long long n = static_cast<long long>(src.size());
  if (n == 0) return Good(MakeList({}));
  const long long k = (Whole(a[1]) % n + n) % n;
  std::vector<Value> out(src.size());
  for (long long i = 0; i < n; ++i) out[static_cast<std::size_t>((i + k) % n)] = src[static_cast<std::size_t>(i)];
  return Good(MakeList(out));
}

inline std::vector<Value> Unique(const std::vector<Value>& in) {
  std::vector<Value> out;
  for (const Value& v : in)
    if (!Has(out, v)) out.push_back(v);
  return out;
}

inline Result Sliced(const Args& a) {
  const long long n = static_cast<long long>(a[0].items.size());
  const long long step = Whole(a[3]);
  if (step < 1) return Bad("the step must be at least 1");
  long long from = Whole(a[1]);
  long long to = Whole(a[2]);
  if (from < 0) from += n;
  if (to < 0) to += n;
  from = std::min(std::max(from, 0LL), n);
  to = std::min(std::max(to, 0LL), n);
  std::vector<Value> out;
  for (long long i = from; i < to; i += step) out.push_back(a[0].items[static_cast<std::size_t>(i)]);
  return Good(MakeList(out));
}

inline Result Chopped(const Args& a) {
  const std::vector<Value>& lens = a[1].items;
  if (lens.empty()) return Bad("lengths must not be empty");
  for (const Value& l : lens)
    if (l.kind != Kind::Number || !IsWhole(l.number) || l.number < 1) return Bad("every length must be a whole number of at least 1");
  std::vector<Value> out;
  std::size_t pos = 0;
  std::size_t which = 0;
  while (pos < a[0].items.size()) {
    const std::size_t len = static_cast<std::size_t>(lens[which % lens.size()].number);
    const std::size_t stop = std::min(pos + len, a[0].items.size());
    out.push_back(MakeList(std::vector<Value>(a[0].items.begin() + static_cast<std::ptrdiff_t>(pos), a[0].items.begin() + static_cast<std::ptrdiff_t>(stop))));
    pos = stop;
    ++which;
  }
  return Good(MakeList(out));
}

inline Result Sorted(const Args& a) {
  std::vector<Value> v = a[0].items;
  if (v.empty()) return Good(MakeList(v));
  const Kind k = v[0].kind;
  for (const Value& x : v)
    if (x.kind != k || (k != Kind::Number && k != Kind::String) || (k == Kind::Number && !std::isfinite(x.number))) return Bad("the items must all be numbers or all be strings");
  std::stable_sort(v.begin(), v.end(), [k](const Value& p, const Value& q) { return k == Kind::Number ? p.number < q.number : p.text < q.text; });
  return Good(MakeList(v));
}

inline Result Extreme(const Args& a, bool largest) {
  if (a[0].items.empty()) return Bad("the list is empty");
  std::vector<double> xs;
  const Result r = NumberList(a[0], xs);
  if (!r.ok) return r;
  double best = xs[0];
  for (double x : xs) best = largest ? std::max(best, x) : std::min(best, x);
  return Good(MakeNumber(best));
}

inline Result RangeOf(const Args& a) {
  const double start = a[0].number;
  const double stop = a[1].number;
  const double step = a[2].number;
  if (step == 0.0) return Bad("the step must not be zero");
  const double span = std::floor((stop - start) / step);
  if (span < 0.0) return Good(MakeList({}));
  if (span >= 100000.0) return Bad("more than 100000 numbers were asked for");
  std::vector<Value> out;
  for (long long i = 0; i <= static_cast<long long>(span); ++i) out.push_back(MakeNumber(start + static_cast<double>(i) * step));
  return Good(MakeList(out));
}

inline Result Rounded(const Args& a) {
  const long long d = Whole(a[1]);
  if (d < 0 || d > 15) return Bad("digits must be from 0 to 15");
  // The scaled value is judged on the exact product of the input and the power of ten: the double product and its exact
  // error (fused multiply-add) together tell whether the true value lies below, on or above the half.
  double q = 1.0;
  for (long long i = 0; i < d; ++i) q *= 10.0;
  const double mag = std::fabs(a[0].number);
  const double scaled = mag * q;
  const double error = std::fma(mag, q, -scaled);
  const double whole = std::floor(scaled);
  const double above_half = (scaled - whole - 0.5) + error;
  const double units = whole + (above_half >= 0.0 ? 1.0 : 0.0);
  return Finite(std::copysign(units / q, a[0].number));
}

inline Result Replaced(const Args& a) {
  const std::string& from = a[1].text;
  if (from.empty()) return Bad("the text to replace must not be empty");
  std::string out;
  std::size_t pos = 0;
  while (true) {
    const std::size_t hit = a[0].text.find(from, pos);
    if (hit == std::string::npos) break;
    out.append(a[0].text, pos, hit - pos);
    out += a[2].text;
    pos = hit + from.size();
  }
  out.append(a[0].text, pos, std::string::npos);
  return Good(MakeString(out));
}

inline Result Split(const Args& a) {
  const std::string& sep = a[1].text;
  if (sep.empty()) return Bad("the separator must not be empty");
  std::vector<Value> out;
  std::size_t pos = 0;
  while (true) {
    const std::size_t hit = a[0].text.find(sep, pos);
    if (hit == std::string::npos) break;
    out.push_back(MakeString(a[0].text.substr(pos, hit - pos)));
    pos = hit + sep.size();
  }
  out.push_back(MakeString(a[0].text.substr(pos)));
  return Good(MakeList(out));
}

inline Result Joined(const Args& a) {
  std::string out;
  for (std::size_t i = 0; i < a[1].items.size(); ++i) {
    if (a[1].items[i].kind != Kind::String) return Bad("item " + std::to_string(i) + " is not a string");
    if (i > 0) out += a[0].text;
    out += a[1].items[i].text;
  }
  return Good(MakeString(out));
}

inline Result SetOp(const Args& a, int which) {  // 0 difference, 1 intersection, 2 union
  if (which == 2) {
    std::vector<Value> all = a[0].items;
    all.insert(all.end(), a[1].items.begin(), a[1].items.end());
    return Good(MakeList(Unique(all)));
  }
  std::vector<Value> out;
  for (const Value& v : Unique(a[0].items))
    if (Has(a[1].items, v) == (which == 1)) out.push_back(v);
  return Good(MakeList(out));
}

using Fn = Result (*)(const Args&);

struct Entry {
  NodeSpec spec;
  Fn fn;
};

inline Entry E(const char* name, std::vector<Port> ports, bool variadic, const char* output, Fn fn) {
  Entry e;
  e.spec.name = name;
  e.spec.ports = std::move(ports);
  e.spec.variadic = variadic;
  e.spec.output = output;
  e.fn = fn;
  return e;
}

inline const std::vector<Entry>& Entries() {
  static const std::vector<Entry> table = {
      E("List.Create", {{"item", "any"}}, true, "list", [](const Args& a) { return Good(MakeList(a)); }),
      E("List.AddItemToEnd", {{"list", "list"}, {"item", "any"}}, false, "list", [](const Args& a) {
        std::vector<Value> v = a[0].items;
        v.push_back(a[1]);
        return Good(MakeList(v));
      }),
      E("List.AddItemToFront", {{"item", "any"}, {"list", "list"}}, false, "list", [](const Args& a) {
        std::vector<Value> v = a[1].items;
        v.insert(v.begin(), a[0]);
        return Good(MakeList(v));
      }),
      E("List.AllIndicesOf", {{"list", "list"}, {"item", "any"}}, false, "list", [](const Args& a) {
        std::vector<double> idx;
        for (std::size_t i = 0; i < a[0].items.size(); ++i)
          if (DeepEqual(a[0].items[i], a[1])) idx.push_back(static_cast<double>(i));
        return Good(Numbers(idx));
      }),
      E("List.AllTrue", {{"list", "list"}}, false, "bool", [](const Args& a) {
        bool all = true;
        for (std::size_t i = 0; i < a[0].items.size(); ++i) {
          if (a[0].items[i].kind != Kind::Bool) return Bad("item " + std::to_string(i) + " is not a bool");
          all = all && a[0].items[i].flag;
        }
        return Good(MakeBool(all));
      }),
      E("List.AnyTrue", {{"list", "list"}}, false, "bool", [](const Args& a) {
        bool any = false;
        for (std::size_t i = 0; i < a[0].items.size(); ++i) {
          if (a[0].items[i].kind != Kind::Bool) return Bad("item " + std::to_string(i) + " is not a bool");
          any = any || a[0].items[i].flag;
        }
        return Good(MakeBool(any));
      }),
      E("List.Chop", {{"list", "list"}, {"lengths", "list"}}, false, "list", Chopped),
      E("List.Contains", {{"list", "list"}, {"item", "any"}}, false, "bool", [](const Args& a) { return Good(MakeBool(Has(a[0].items, a[1]))); }),
      E("List.Count", {{"list", "list"}}, false, "int", [](const Args& a) { return Good(MakeNumber(static_cast<double>(a[0].items.size()))); }),
      E("List.DropItems", {{"list", "list"}, {"amount", "int"}}, false, "list", [](const Args& a) {
        const std::vector<Value>& v = a[0].items;
        const long long n = static_cast<long long>(v.size());
        const long long k = Whole(a[1]);
        const long long drop = std::min(k < 0 ? -k : k, n);
        if (k >= 0) return Good(MakeList(std::vector<Value>(v.begin() + drop, v.end())));
        return Good(MakeList(std::vector<Value>(v.begin(), v.end() - drop)));
      }),
      E("List.Equals", {{"a", "any"}, {"b", "any"}}, false, "bool", [](const Args& a) { return Good(MakeBool(DeepEqual(a[0], a[1]))); }),
      E("List.FirstItem", {{"list", "list"}}, false, "any", [](const Args& a) {
        if (a[0].items.empty()) return Bad("the list is empty");
        return Good(a[0].items.front());
      }),
      E("List.Flatten", {{"list", "list"}, {"amount", "int"}}, false, "list", [](const Args& a) {
        const long long depth = Whole(a[1]);
        if (depth < -1) return Bad("amount must be -1 or more");
        std::vector<Value> out;
        Flatten(a[0].items, depth, out);
        return Good(MakeList(out));
      }),
      E("List.GetItemAtIndex", {{"list", "list"}, {"index", "int"}}, false, "any", [](const Args& a) {
        const long long n = static_cast<long long>(a[0].items.size());
        long long i = Whole(a[1]);
        if (i < -n || i >= n) return Bad("the index is out of range");
        if (i < 0) i += n;
        return Good(a[0].items[static_cast<std::size_t>(i)]);
      }),
      E("List.Insert", {{"list", "list"}, {"item", "any"}, {"index", "int"}}, false, "list", [](const Args& a) {
        const long long i = Whole(a[2]);
        if (i < 0 || i > static_cast<long long>(a[0].items.size())) return Bad("the index is out of range");
        std::vector<Value> v = a[0].items;
        v.insert(v.begin() + i, a[1]);
        return Good(MakeList(v));
      }),
      E("List.Join", {{"lists", "list"}}, false, "list", [](const Args& a) {
        std::vector<Value> out;
        for (std::size_t i = 0; i < a[0].items.size(); ++i) {
          if (a[0].items[i].kind != Kind::List) return Bad("item " + std::to_string(i) + " is not a list");
          out.insert(out.end(), a[0].items[i].items.begin(), a[0].items[i].items.end());
        }
        return Good(MakeList(out));
      }),
      E("List.LastItem", {{"list", "list"}}, false, "any", [](const Args& a) {
        if (a[0].items.empty()) return Bad("the list is empty");
        return Good(a[0].items.back());
      }),
      E("List.MaximumItem", {{"list", "list"}}, false, "number", [](const Args& a) { return Extreme(a, true); }),
      E("List.MinimumItem", {{"list", "list"}}, false, "number", [](const Args& a) { return Extreme(a, false); }),
      E("List.RemoveItemAtIndex", {{"list", "list"}, {"indices", "list"}}, false, "list", [](const Args& a) {
        const long long n = static_cast<long long>(a[0].items.size());
        std::vector<bool> gone(a[0].items.size(), false);
        for (const Value& x : a[1].items) {
          if (x.kind != Kind::Number || !IsWhole(x.number) || x.number < 0 || x.number >= static_cast<double>(n)) return Bad("an index is not a whole number inside the list");
          gone[static_cast<std::size_t>(x.number)] = true;
        }
        std::vector<Value> out;
        for (std::size_t i = 0; i < gone.size(); ++i)
          if (!gone[i]) out.push_back(a[0].items[i]);
        return Good(MakeList(out));
      }),
      E("List.Reverse", {{"list", "list"}}, false, "list", [](const Args& a) {
        std::vector<Value> v = a[0].items;
        std::reverse(v.begin(), v.end());
        return Good(MakeList(v));
      }),
      E("List.SetDifference", {{"a", "list"}, {"b", "list"}}, false, "list", [](const Args& a) { return SetOp(a, 0); }),
      E("List.SetIntersection", {{"a", "list"}, {"b", "list"}}, false, "list", [](const Args& a) { return SetOp(a, 1); }),
      E("List.SetUnion", {{"a", "list"}, {"b", "list"}}, false, "list", [](const Args& a) { return SetOp(a, 2); }),
      E("List.ShiftIndices", {{"list", "list"}, {"amount", "int"}}, false, "list", Shifted),
      E("List.Sort", {{"list", "list"}}, false, "list", Sorted),
      E("List.UniqueItems", {{"list", "list"}}, false, "list", [](const Args& a) { return Good(MakeList(Unique(a[0].items))); }),
      E("List.Slice", {{"list", "list"}, {"start", "int"}, {"end", "int"}, {"step", "int"}}, false, "list", Sliced),
      E("Math.Acos", {{"number", "number"}}, false, "number", [](const Args& a) {
        if (std::fabs(a[0].number) > 1.0) return Bad("the input must be from -1 to 1");
        return Good(MakeNumber(std::acos(a[0].number) * 180.0 / 3.14159265358979323846));
      }),
      E("Math.Asin", {{"number", "number"}}, false, "number", [](const Args& a) {
        if (std::fabs(a[0].number) > 1.0) return Bad("the input must be from -1 to 1");
        return Good(MakeNumber(std::asin(a[0].number) * 180.0 / 3.14159265358979323846));
      }),
      E("Math.Atan", {{"number", "number"}}, false, "number", [](const Args& a) { return Good(MakeNumber(std::atan(a[0].number) * 180.0 / 3.14159265358979323846)); }),
      E("Math.Atan2", {{"y", "number"}, {"x", "number"}}, false, "number", [](const Args& a) {
        return Good(MakeNumber(std::atan2(a[0].number, a[1].number) * 180.0 / 3.14159265358979323846));
      }),
      E("Math.Average", {{"numbers", "list"}}, false, "number", [](const Args& a) {
        if (a[0].items.empty()) return Bad("the list is empty");
        std::vector<double> xs;
        const Result r = NumberList(a[0], xs);
        if (!r.ok) return r;
        double sum = 0.0;
        for (double x : xs) sum += x;
        return Finite(sum / static_cast<double>(xs.size()));
      }),
      E("Math.Ceiling", {{"number", "number"}}, false, "number", [](const Args& a) { return Good(MakeNumber(std::ceil(a[0].number))); }),
      E("Math.Floor", {{"number", "number"}}, false, "number", [](const Args& a) { return Good(MakeNumber(std::floor(a[0].number))); }),
      E("Math.Exp", {{"number", "number"}}, false, "number", [](const Args& a) { return Finite(std::exp(a[0].number)); }),
      E("Math.Log", {{"number", "number"}}, false, "number", [](const Args& a) {
        if (!(a[0].number > 0.0)) return Bad("the input must be greater than 0");
        return Good(MakeNumber(std::log(a[0].number)));
      }),
      E("Math.Log10", {{"number", "number"}}, false, "number", [](const Args& a) {
        if (!(a[0].number > 0.0)) return Bad("the input must be greater than 0");
        return Good(MakeNumber(std::log10(a[0].number)));
      }),
      E("Math.Round", {{"number", "number"}, {"digits", "int"}}, false, "number", Rounded),
      E("Math.Sign", {{"number", "number"}}, false, "number", [](const Args& a) { return Good(MakeNumber(a[0].number > 0.0 ? 1.0 : (a[0].number < 0.0 ? -1.0 : 0.0))); }),
      E("Math.Clamp", {{"number", "number"}, {"low", "number"}, {"high", "number"}}, false, "number", [](const Args& a) {
        if (a[1].number > a[2].number) return Bad("low must not exceed high");
        return Good(MakeNumber(std::min(std::max(a[0].number, a[1].number), a[2].number)));
      }),
      E("Math.Pi", {}, false, "number", [](const Args&) { return Good(MakeNumber(3.14159265358979323846)); }),
      E("Math.E", {}, false, "number", [](const Args&) { return Good(MakeNumber(2.71828182845904523536)); }),
      E("Math.GoldenRatio", {}, false, "number", [](const Args&) { return Good(MakeNumber(1.61803398874989484820)); }),
      E("Math.Cosh", {{"number", "number"}}, false, "number", [](const Args& a) { return Finite(std::cosh(a[0].number)); }),
      E("Math.Sinh", {{"number", "number"}}, false, "number", [](const Args& a) { return Finite(std::sinh(a[0].number)); }),
      E("Math.Tanh", {{"number", "number"}}, false, "number", [](const Args& a) { return Good(MakeNumber(std::tanh(a[0].number))); }),
      E("Math.Range", {{"start", "number"}, {"end", "number"}, {"step", "number"}}, false, "list", RangeOf),
      E("String.Concat", {{"text", "string"}}, true, "string", [](const Args& a) {
        std::string s;
        for (const Value& v : a) s += v.text;
        return Good(MakeString(s));
      }),
      E("String.Contains", {{"text", "string"}, {"part", "string"}}, false, "bool", [](const Args& a) { return Good(MakeBool(a[0].text.find(a[1].text) != std::string::npos)); }),
      E("String.EndsWith", {{"text", "string"}, {"part", "string"}}, false, "bool", [](const Args& a) {
        const std::string& t = a[0].text;
        const std::string& p = a[1].text;
        return Good(MakeBool(t.size() >= p.size() && t.compare(t.size() - p.size(), p.size(), p) == 0));
      }),
      E("String.StartsWith", {{"text", "string"}, {"part", "string"}}, false, "bool", [](const Args& a) { return Good(MakeBool(a[0].text.compare(0, a[1].text.size(), a[1].text) == 0)); }),
      E("String.Join", {{"separator", "string"}, {"strings", "list"}}, false, "string", Joined),
      E("String.Length", {{"text", "string"}}, false, "int", [](const Args& a) { return Good(MakeNumber(static_cast<double>(a[0].text.size()))); }),
      E("String.Replace", {{"text", "string"}, {"from", "string"}, {"to", "string"}}, false, "string", Replaced),
      E("String.Split", {{"text", "string"}, {"separator", "string"}}, false, "list", Split),
  };
  return table;
}

}  // namespace detail

inline const NodeSpec* FindSpec(const std::string& name) {
  for (const detail::Entry& e : detail::Entries())
    if (e.spec.name == name) return &e.spec;
  return nullptr;
}

// the port that input number i is checked against: a variadic node has one port, which every input uses
inline const Port& PortFor(const NodeSpec& s, std::size_t i) { return s.variadic ? s.ports[0] : s.ports[i]; }

// "Name(port:type,port:type...)->output" ("..." after the last port of a variadic node)
inline std::string Describe(const NodeSpec& s) {
  std::string out = s.name + "(";
  for (std::size_t i = 0; i < s.ports.size(); ++i) {
    if (i > 0) out += ",";
    out += s.ports[i].name + ":" + s.ports[i].type;
  }
  if (s.variadic) out += "...";
  return out + ")->" + s.output;
}

// Checks the number and types of the inputs, then runs the node. A refusal reads "<node>: ...".
inline Result Evaluate(const std::string& node, const Args& args) {
  for (const detail::Entry& e : detail::Entries()) {
    if (e.spec.name != node) continue;
    if (!e.spec.variadic && args.size() != e.spec.ports.size())
      return detail::Bad(node + ": expects " + std::to_string(e.spec.ports.size()) + " inputs, got " + std::to_string(args.size()));
    for (std::size_t i = 0; i < args.size(); ++i) {
      const Port& p = PortFor(e.spec, i);
      if (!detail::TypeAccepts(p.type, args[i])) return detail::Bad(node + ": input '" + p.name + "' expects " + p.type);
    }
    Result r = e.fn(args);
    if (!r.ok) r.message = node + ": " + r.message;
    return r;
  }
  return detail::Bad(node + ": no such node");
}

enum class Lacing { Auto, Shortest, Longest, CrossProduct };

// The index tuples a lacing mode pairs up for lists of the given lengths (one index per list, in list order).
//  Shortest: min length tuples (i,i,..). Longest: max length tuples, a list shorter than that repeats its last item.
//  CrossProduct: every combination, the first list changing slowest. Auto: lists of length 1 repeat their one item, the others pair as Shortest.
//  Any empty list gives no tuples.
inline std::vector<std::vector<std::size_t>> LaceTuples(Lacing mode, const std::vector<std::size_t>& lengths) {
  std::vector<std::vector<std::size_t>> out;
  const std::size_t k = lengths.size();
  for (std::size_t len : lengths)
    if (len == 0) return out;
  if (mode == Lacing::CrossProduct) {
    std::size_t total = 1;
    for (std::size_t len : lengths) total *= len;
    for (std::size_t n = 0; n < total; ++n) {
      std::vector<std::size_t> t(k);
      std::size_t rest = n;
      for (std::size_t j = k; j-- > 0;) {
        t[j] = rest % lengths[j];
        rest /= lengths[j];
      }
      out.push_back(t);
    }
    return out;
  }
  std::vector<std::size_t> paired;
  for (std::size_t len : lengths)
    if (mode != Lacing::Auto || len != 1) paired.push_back(len);
  std::size_t count = 1;
  if (!paired.empty()) count = mode == Lacing::Longest ? *std::max_element(paired.begin(), paired.end()) : *std::min_element(paired.begin(), paired.end());
  for (std::size_t i = 0; i < count; ++i) {
    std::vector<std::size_t> t(k);
    for (std::size_t j = 0; j < k; ++j) t[j] = std::min(i, lengths[j] - 1);
    out.push_back(t);
  }
  return out;
}

// Runs a node over lists: an input whose declared type is neither list nor any, given a list, is laced (the list's items are fed one by one);
// other inputs and non-list values repeat. Shortest, Longest and Auto give a flat list of results, CrossProduct a list nested once per laced input.
inline Result EvaluateLaced(const std::string& node, const Args& args, Lacing mode) {
  const NodeSpec* spec = FindSpec(node);
  if (spec == nullptr) return detail::Bad(node + ": no such node");
  if (!spec->variadic && args.size() != spec->ports.size()) return Evaluate(node, args);  // the count refusal
  std::vector<std::size_t> laced;
  std::vector<std::size_t> lengths;
  for (std::size_t i = 0; i < args.size(); ++i) {
    const std::string& type = PortFor(*spec, i).type;
    if (args[i].kind == Kind::List && type != "list" && type != "any") {
      laced.push_back(i);
      lengths.push_back(args[i].items.size());
    }
  }
  if (laced.empty()) return Evaluate(node, args);
  const std::vector<std::vector<std::size_t>> tuples = LaceTuples(mode, lengths);
  if (tuples.empty()) return detail::Good(MakeList({}));
  std::vector<Value> flat;
  for (const std::vector<std::size_t>& t : tuples) {
    Args call = args;
    for (std::size_t j = 0; j < laced.size(); ++j) call[laced[j]] = args[laced[j]].items[t[j]];
    const Result r = Evaluate(node, call);
    if (!r.ok) return r;
    flat.push_back(r.value);
  }
  if (mode != Lacing::CrossProduct) return detail::Good(MakeList(flat));
  // nest the row-major results by the lengths of the laced lists
  std::vector<Value> level = flat;
  for (std::size_t d = laced.size(); d-- > 1;) {
    std::vector<Value> up;
    const std::size_t width = lengths[d];
    for (std::size_t s = 0; s + width <= level.size(); s += width)
      up.push_back(MakeList(std::vector<Value>(level.begin() + static_cast<std::ptrdiff_t>(s), level.begin() + static_cast<std::ptrdiff_t>(s + width))));
    level = up;
  }
  return detail::Good(MakeList(level));
}

}  // namespace corenodes
}  // namespace kernel
}  // namespace dino8
