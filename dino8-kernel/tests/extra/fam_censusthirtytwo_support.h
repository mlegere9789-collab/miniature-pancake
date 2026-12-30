// Shared checks of the census32 family (Dino 8 core nodes): one function that runs the cases of one clause group of one Register row.
// Expected values are in data/fam_censusthirtytwo_data.h (Python oracle); nothing here computes an expectation from the code under test.
// The small JSON reader below is only a test helper for turning the table text into values; it is not part of the claimed code.
#pragma once

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "dino8/kernel/corenode_library.h"
#include "fam_censusthirtytwo_types.h"
#include "fam_harness.h"
#include "test_registry.h"

namespace fam_censusthirtytwo {

namespace cn = dino8::kernel::corenodes;

// the reader fills the fields itself: the expected values must not pass through the constructors of the code under test
inline cn::Value Plain(cn::Kind k) {
  cn::Value v;
  v.kind = k;
  return v;
}

struct Reader {
  const std::string& s;
  std::size_t i = 0;
  bool bad = false;
  explicit Reader(const std::string& text) : s(text) {}

  void Space() {
    while (i < s.size() && (s[i] == ' ' || s[i] == '\n' || s[i] == '\t' || s[i] == '\r')) ++i;
  }
  bool Word(const char* w) {
    const std::size_t n = std::string(w).size();
    if (s.compare(i, n, w) == 0) {
      i += n;
      return true;
    }
    return false;
  }
  void Utf8(unsigned cp, std::string& out) {
    if (cp < 0x80) out += static_cast<char>(cp);
    else if (cp < 0x800) {
      out += static_cast<char>(0xC0 | (cp >> 6));
      out += static_cast<char>(0x80 | (cp & 0x3F));
    } else {
      out += static_cast<char>(0xE0 | (cp >> 12));
      out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
      out += static_cast<char>(0x80 | (cp & 0x3F));
    }
  }
  std::string Str() {
    std::string out;
    ++i;  // opening quote
    while (i < s.size() && s[i] != '"') {
      if (s[i] != '\\') {
        out += s[i++];
        continue;
      }
      ++i;
      const char c = i < s.size() ? s[i++] : '?';
      if (c == 'n') out += '\n';
      else if (c == 't') out += '\t';
      else if (c == 'r') out += '\r';
      else if (c == 'b') out += '\b';
      else if (c == 'f') out += '\f';
      else if (c == 'u') {
        const unsigned cp = static_cast<unsigned>(std::strtoul(s.substr(i, 4).c_str(), nullptr, 16));
        i += 4;
        if (cp >= 0xD800 && cp < 0xE000) bad = true;
        Utf8(cp, out);
      } else out += c;
    }
    if (i >= s.size()) bad = true;
    ++i;
    return out;
  }
  cn::Value Val() {
    Space();
    if (i >= s.size()) {
      bad = true;
      return Plain(cn::Kind::Null);
    }
    if (Word("null")) return Plain(cn::Kind::Null);
    if (Word("true")) { cn::Value v = Plain(cn::Kind::Bool); v.flag = true; return v; }
    if (Word("false")) return Plain(cn::Kind::Bool);
    if (Word("NaN")) { cn::Value v = Plain(cn::Kind::Number); v.number = std::nan(""); return v; }
    if (Word("Infinity")) { cn::Value v = Plain(cn::Kind::Number); v.number = HUGE_VAL; return v; }
    if (Word("-Infinity")) { cn::Value v = Plain(cn::Kind::Number); v.number = -HUGE_VAL; return v; }
    if (s[i] == '"') { cn::Value v = Plain(cn::Kind::String); v.text = Str(); return v; }
    if (s[i] == '[') {
      ++i;
      std::vector<cn::Value> items;
      Space();
      if (i < s.size() && s[i] == ']') {
        ++i;
        { cn::Value v = Plain(cn::Kind::List); v.items = items; return v; }
      }
      while (!bad) {
        items.push_back(Val());
        Space();
        if (i < s.size() && s[i] == ',') {
          ++i;
          continue;
        }
        if (i < s.size() && s[i] == ']') {
          ++i;
          break;
        }
        bad = true;
      }
      { cn::Value v = Plain(cn::Kind::List); v.items = items; return v; }
    }
    if (s[i] == '{') {
      ++i;
      std::vector<std::string> keys;
      std::vector<cn::Value> items;
      Space();
      if (i < s.size() && s[i] == '}') {
        ++i;
        { cn::Value v = Plain(cn::Kind::Dictionary); v.keys = keys; v.items = items; return v; }
      }
      while (!bad) {
        Space();
        if (i >= s.size() || s[i] != '"') {
          bad = true;
          break;
        }
        keys.push_back(Str());
        Space();
        if (i >= s.size() || s[i] != ':') {
          bad = true;
          break;
        }
        ++i;
        items.push_back(Val());
        Space();
        if (i < s.size() && s[i] == ',') {
          ++i;
          continue;
        }
        if (i < s.size() && s[i] == '}') {
          ++i;
          break;
        }
        bad = true;
      }
      { cn::Value v = Plain(cn::Kind::Dictionary); v.keys = keys; v.items = items; return v; }
    }
    char* end = nullptr;
    const double d = std::strtod(s.c_str() + i, &end);
    if (end == s.c_str() + i) bad = true;
    i = static_cast<std::size_t>(end - s.c_str());
    cn::Value v = Plain(cn::Kind::Number);
    v.number = d;
    return v;
  }
};

inline void Ck(bool ok, const char* row, const std::string& label, const std::string& what) { d8test::Check(ok, famh::Where(row, label.c_str(), what.c_str()).c_str()); }

inline cn::Value Parse(const char* row, const char* label, const char* text) {
  const std::string t = text;
  Reader r(t);
  cn::Value v = r.Val();
  r.Space();
  Ck(!r.bad && r.i == t.size(), row, label, std::string("the case text parses: ") + text);
  return v;
}

inline bool Near(const cn::Value& got, const cn::Value& want, double tol) {
  if (got.kind != want.kind) return false;
  switch (got.kind) {
    case cn::Kind::Null: return true;
    case cn::Kind::Bool: return got.flag == want.flag;
    case cn::Kind::Number: return std::fabs(got.number - want.number) <= tol;
    case cn::Kind::String: return got.text == want.text;
    case cn::Kind::List:
    case cn::Kind::Dictionary:
      if (got.items.size() != want.items.size() || got.keys != want.keys) return false;
      for (std::size_t i = 0; i < got.items.size(); ++i)
        if (!Near(got.items[i], want.items[i], tol)) return false;
      return true;
  }
  return false;
}

inline std::string Show(const cn::Value& v) {
  switch (v.kind) {
    case cn::Kind::Null: return "null";
    case cn::Kind::Bool: return v.flag ? "true" : "false";
    case cn::Kind::Number: {
      char b[64];
      std::snprintf(b, sizeof b, "%.17g", v.number);
      return b;
    }
    case cn::Kind::String: return "\"" + v.text + "\"";
    default: {
      std::string out = v.kind == cn::Kind::List ? "[" : "{";
      for (std::size_t i = 0; i < v.items.size(); ++i) out += (i ? "," : "") + Show(v.items[i]);
      return out + (v.kind == cn::Kind::List ? "]" : "}");
    }
  }
}

// true when two values have the same shape and every number in them has the same sign bit (so +0 and -0 differ)
inline bool SameSigns(const cn::Value& a, const cn::Value& b) {
  if (a.kind != b.kind || a.items.size() != b.items.size()) return false;
  if (a.kind == cn::Kind::Number) return std::signbit(a.number) == std::signbit(b.number);
  for (std::size_t i = 0; i < a.items.size(); ++i)
    if (!SameSigns(a.items[i], b.items[i])) return false;
  return true;
}

inline cn::Lacing ModeOf(int m) {
  return m == 0 ? cn::Lacing::Auto : (m == 1 ? cn::Lacing::Shortest : (m == 2 ? cn::Lacing::Longest : cn::Lacing::CrossProduct));
}

inline void RunCase(const char* row, const Case& c) {
  const std::string label = c.label;
  const std::string kind = c.kind;
  if (kind == "describe") {
    const cn::NodeSpec* spec = cn::FindSpec(c.node);
    Ck(spec != nullptr, row, label, "the node is in the table");
    if (spec != nullptr) Ck(cn::Describe(*spec) == c.expect, row, label, "declared ports: got " + cn::Describe(*spec) + ", want " + c.expect);
    return;
  }
  const cn::Value args = Parse(row, c.label, c.args);
  if (kind == "tuples") {
    std::vector<std::size_t> lens;
    for (const cn::Value& v : args.items) lens.push_back(static_cast<std::size_t>(v.number));
    const std::vector<std::vector<std::size_t>> got = cn::LaceTuples(ModeOf(c.mode), lens);
    cn::Value all = Plain(cn::Kind::List);
    for (const std::vector<std::size_t>& t : got) {
      cn::Value one = Plain(cn::Kind::List);
      for (std::size_t x : t) {
        cn::Value n = Plain(cn::Kind::Number);
        n.number = static_cast<double>(x);
        one.items.push_back(n);
      }
      all.items.push_back(one);
    }
    const cn::Value want = Parse(row, c.label, c.expect);
    Ck(Near(all, want, 0.0), row, label, "index tuples: got " + Show(all) + ", want " + c.expect);
    return;
  }
  const cn::Result r = c.mode < 0 ? cn::Evaluate(c.node, args.items) : cn::EvaluateLaced(c.node, args.items, ModeOf(c.mode));
  if (kind == "err") {
    Ck(!r.ok, row, label, "the call is refused");
    Ck(r.message == c.expect, row, label, "message: got '" + r.message + "', want '" + c.expect + "'");
    return;
  }
  Ck(r.ok, row, label, "the call is accepted, message '" + r.message + "'");
  if (!r.ok) return;
  const cn::Value want = Parse(row, c.label, c.expect);
  if (kind == "len") {
    Ck(r.value.kind == cn::Kind::List && static_cast<double>(r.value.items.size()) == want.number, row, label, "list length: got " + Show(r.value).substr(0, 40) + ", want " + c.expect);
    return;
  }
  Ck(Near(r.value, want, c.tol), row, label, "value: got " + Show(r.value) + ", want " + c.expect);
  if (kind == "okbits") Ck(SameSigns(r.value, want), row, label, "signs of zeros: got " + Show(r.value) + ", want " + c.expect);
}

// runs every case of one node (key) and clause group of the generated table; the group must not be empty
inline void CheckClause(const char* row, const char* key, const char* clause, const Case* cases, int count) {
  int n = 0;
  for (int i = 0; i < count; ++i) {
    const Case& c = cases[i];
    if (std::string(c.key) != key || std::string(c.clause) != clause) continue;
    ++n;
    RunCase(row, c);
  }
  Ck(n > 0, row, clause, "the clause group has cases");
}

}  // namespace fam_censusthirtytwo
