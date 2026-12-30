// A typed data-model registry: declared types with typed properties, a datablock bank with unique names, user counts and copies, and a text save format.
// Header only.  The type table itself is generated (datamodel_census30_table.h) from a spec written in tools/xo/family_harness/gen_datamodel_census30.py.
#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace dino8::kernel::datamodel_census30 {

enum class Kind { Bool, Int, Float, Enum, Text };

struct PropSpec {
  std::string name;
  Kind kind;
  double lo;
  double hi;
  std::string def;    // canonical default text
  std::string items;  // comma separated items of an enum
  int max_len;        // longest text value
};

struct TypeSpec {
  std::string name;
  std::string base;  // empty for a root
  bool is_id;        // a datablock type
  bool abstract;     // cannot be created in a bank
  std::vector<PropSpec> props;
};

struct ManagerSpec {
  std::string name;
  std::string element;
};

}  // namespace dino8::kernel::datamodel_census30

#include "dino8/kernel/datamodel_census30_table.h"

namespace dino8::kernel::datamodel_census30 {

struct Result {
  bool ok = true;
  std::string message;
};

inline Result Fail(const std::string& m) {
  Result r;
  r.ok = false;
  r.message = m;
  return r;
}

inline const TypeSpec* FindType(const std::string& name) {
  for (const TypeSpec& t : TypeTable())
    if (t.name == name) return &t;
  return nullptr;
}

inline const ManagerSpec* FindManager(const std::string& name) {
  for (const ManagerSpec& m : ManagerTable())
    if (m.name == name) return &m;
  return nullptr;
}

// The type followed by its bases, nearest first.
inline std::vector<const TypeSpec*> Chain(const std::string& name) {
  std::vector<const TypeSpec*> out;
  const TypeSpec* t = FindType(name);
  while (t != nullptr) {
    out.push_back(t);
    t = t->base.empty() ? nullptr : FindType(t->base);
  }
  return out;
}

inline bool DerivesFrom(const std::string& type, const std::string& base) {
  for (const TypeSpec* t : Chain(type))
    if (t->name == base) return true;
  return false;
}

// All properties, the ones of the root first.
inline std::vector<const PropSpec*> AllProps(const std::string& type) {
  std::vector<const PropSpec*> out;
  const std::vector<const TypeSpec*> chain = Chain(type);
  for (std::size_t i = chain.size(); i-- > 0;)
    for (const PropSpec& p : chain[i]->props) out.push_back(&p);
  return out;
}

// The datablock family that shares one name space: the topmost type below the root datablock type (the type itself when it has no base or only the root as base).
inline std::string NameScope(const std::string& type) {
  std::string scope = type;
  for (const TypeSpec* t : Chain(type))
    if (!t->base.empty()) scope = t->name;
  return scope;
}

inline const char* KindName(Kind k) {
  switch (k) {
    case Kind::Bool: return "bool";
    case Kind::Int: return "int";
    case Kind::Float: return "float";
    case Kind::Enum: return "enum";
    case Kind::Text: return "text";
  }
  return "";
}

inline bool AllDigits(const std::string& s, std::size_t from, std::size_t to) {
  if (from >= to) return false;
  for (std::size_t i = from; i < to; ++i)
    if (s[i] < '0' || s[i] > '9') return false;
  return true;
}

// A whole number without sign plus, leading zeros or spaces: 0, or an optional minus and 1 to 15 digits that start with 1..9.
inline bool IsWholeNumber(const std::string& s) {
  if (s == "0") return true;
  const std::size_t from = (!s.empty() && s[0] == '-') ? 1 : 0;
  if (!AllDigits(s, from, s.size())) return false;
  if (s[from] == '0') return false;
  return s.size() - from <= 15;
}

// A decimal number: whole number part as above (or minus zero), then optionally a point and 1 to 8 digits.
inline bool IsDecimalNumber(const std::string& s) {
  const std::size_t point = s.find('.');
  const std::string whole = s.substr(0, point);
  if (point != std::string::npos) {
    if (!AllDigits(s, point + 1, s.size()) || s.size() - point - 1 > 8) return false;
  }
  if (whole == "-0") return true;
  return IsWholeNumber(whole);
}

inline std::vector<std::string> SplitItems(const std::string& items) {
  std::vector<std::string> out;
  std::size_t from = 0;
  while (true) {
    const std::size_t comma = items.find(',', from);
    if (comma == std::string::npos) {
      out.push_back(items.substr(from));
      return out;
    }
    out.push_back(items.substr(from, comma - from));
    from = comma + 1;
  }
}

// Turns the text into the canonical stored text; returns an empty string when it is accepted, else the reason.  Whole numbers outside the range are refused, decimals are limited to the range
// and rounded to four places.
inline std::string Canonical(const PropSpec& p, const std::string& text, std::string* out) {
  switch (p.kind) {
    case Kind::Bool:
      if (text != "true" && text != "false") return "not a boolean (true or false)";
      *out = text;
      return "";
    case Kind::Int: {
      if (!IsWholeNumber(text)) return "not an integer";
      const double v = static_cast<double>(std::strtoll(text.c_str(), nullptr, 10));
      if (v < p.lo || v > p.hi) return "out of range";
      *out = text;
      return "";
    }
    case Kind::Float: {
      if (!IsDecimalNumber(text)) return "not a number";
      double v = std::strtod(text.c_str(), nullptr);
      if (v < p.lo) v = p.lo;
      if (v > p.hi) v = p.hi;
      char buf[64];
      std::snprintf(buf, sizeof buf, "%.4f", v);
      *out = std::string(buf) == "-0.0000" ? "0.0000" : buf;
      return "";
    }
    case Kind::Enum: {
      const std::vector<std::string> items = SplitItems(p.items);
      if (std::find(items.begin(), items.end(), text) == items.end()) return "not one of the items";
      *out = text;
      return "";
    }
    case Kind::Text:
      for (char c : text)
        if (c < 0x20 || c > 0x7e) return "character outside printable ASCII";
      if (text.size() > static_cast<std::size_t>(p.max_len)) return "too long";
      *out = text;
      return "";
  }
  return "";
}

inline std::vector<std::string> SplitLines(const std::string& text) {
  std::vector<std::string> lines;
  std::size_t from = 0;
  while (from < text.size()) {
    const std::size_t nl = text.find('\n', from);
    if (nl == std::string::npos) {
      lines.push_back(text.substr(from));
      break;
    }
    lines.push_back(text.substr(from, nl - from));
    from = nl + 1;
  }
  return lines;
}

// One typed record: every property of a declared type holds a canonical value.
class Instance {
 public:
  explicit Instance(const std::string& type) : type_(type) {
    for (const PropSpec* p : AllProps(type)) values_[p->name] = p->def;
  }
  const std::string& Type() const { return type_; }
  bool Has(const std::string& prop) const { return values_.count(prop) != 0; }
  std::string Get(const std::string& prop) const {
    const auto it = values_.find(prop);
    return it == values_.end() ? std::string() : it->second;
  }
  Result Set(const std::string& prop, const std::string& text) {
    const PropSpec* spec = Find(prop);
    if (spec == nullptr) return Fail(type_ + " has no property '" + prop + "'");
    std::string canon;
    const std::string why = Canonical(*spec, text, &canon);
    if (!why.empty()) return Fail(type_ + "." + prop + ": " + why);
    values_[prop] = canon;
    return Result();
  }
  Result Reset(const std::string& prop) {
    const PropSpec* spec = Find(prop);
    if (spec == nullptr) return Fail(type_ + " has no property '" + prop + "'");
    values_[prop] = spec->def;
    return Result();
  }
  // The property lines, in declaration order.
  std::string PropLines() const {
    std::string out;
    for (const PropSpec* p : AllProps(type_)) out += "prop " + p->name + " " + values_.at(p->name) + "\n";
    return out;
  }
  // A property line "prop <name> <value>" applied to this record; the empty string means accepted.
  std::string ApplyLine(const std::string& line) {
    const std::size_t sp = line.find(' ', 5);
    if (line.compare(0, 5, "prop ") != 0 || sp == std::string::npos) return "bad prop line";
    const std::string name = line.substr(5, sp - 5);
    const Result r = Set(name, line.substr(sp + 1));
    return r.ok ? std::string() : r.message;
  }
  std::string Save() const { return "instance " + type_ + "\n" + PropLines() + "end\n"; }
  // Replaces every value; on an error nothing changes.
  Result Load(const std::string& text) {
    const std::vector<std::string> lines = SplitLines(text);
    Instance next(type_);
    std::vector<std::string> seen;
    bool ended = false;
    for (std::size_t i = 0; i < lines.size(); ++i) {
      const std::string where = "line " + std::to_string(i + 1) + ": ";
      if (i == 0) {
        if (lines[0] != "instance " + type_) return Fail(where + "expected 'instance " + type_ + "'");
        continue;
      }
      if (ended) return Fail(where + "unexpected text after end");
      if (lines[i] == "end") {
        ended = true;
        continue;
      }
      if (lines[i].compare(0, 5, "prop ") != 0) return Fail(where + "unknown line");
      const std::string why = next.ApplyLine(lines[i]);
      if (!why.empty()) return Fail(where + why);
      const std::string name = lines[i].substr(5, lines[i].find(' ', 5) - 5);
      if (std::find(seen.begin(), seen.end(), name) != seen.end()) return Fail(where + "property '" + name + "' given twice");
      seen.push_back(name);
    }
    if (!ended) return Fail("line " + std::to_string(lines.size() + 1) + ": missing end");
    *this = next;
    return Result();
  }

 private:
  const PropSpec* Find(const std::string& prop) const {
    for (const PropSpec* p : AllProps(type_))
      if (p->name == prop) return p;
    return nullptr;
  }
  std::string type_;
  std::map<std::string, std::string> values_;
};

inline std::string CheckName(const std::string& name) {
  if (name.empty()) return "name is empty";
  if (name.size() > 63) return "name is longer than 63 characters";
  for (char c : name)
    if (c < 0x20 || c > 0x7e) return "name has a character outside printable ASCII";
  return "";
}

// Handles are written as 1 to 9 digits that start with 1..9.
inline bool ParseHandle(const std::string& text, int* out) {
  if (text.empty() || text.size() > 9 || text[0] == '0' || !AllDigits(text, 0, text.size())) return false;
  *out = std::atoi(text.c_str());
  return true;
}

// The datablock store: every datablock has a handle that is never reused, a type, a name that is unique inside its family of types, typed properties, a fake-user flag and references to other datablocks.
class Bank {
 public:
  struct Block {
    std::string type;
    std::string name;
    bool fake = false;
    Instance props;
    std::vector<int> links;
    explicit Block(const std::string& t) : type(t), props(t) {}
  };

  Result New(const std::string& type, const std::string& name, int* handle) {
    const TypeSpec* t = FindType(type);
    if (t == nullptr) return Fail("unknown type '" + type + "'");
    if (!t->is_id || t->abstract) return Fail("'" + type + "' is not a datablock type");
    const std::string why = CheckName(name);
    if (!why.empty()) return Fail(why);
    Block b(type);
    b.name = Unique(NameScope(type), name, 0);
    *handle = next_;
    blocks_.insert(std::make_pair(next_++, b));
    return Result();
  }
  Result NewIn(const std::string& manager, const std::string& type, const std::string& name, int* handle) {
    const ManagerSpec* m = FindManager(manager);
    if (m == nullptr) return Fail("collection '" + manager + "' does not exist");
    if (FindType(type) == nullptr) return Fail("unknown type '" + type + "'");
    if (!DerivesFrom(type, m->element)) return Fail("collection '" + manager + "' does not accept type '" + type + "'");
    return New(type, name, handle);
  }
  Result Rename(const std::string& handle, const std::string& name) {
    int h = 0;
    Result r = Resolve(handle, &h);
    if (!r.ok) return r;
    const std::string why = CheckName(name);
    if (!why.empty()) return Fail(why);
    Block& b = blocks_.at(h);
    b.name = Unique(NameScope(b.type), name, h);
    return Result();
  }
  Result Set(const std::string& handle, const std::string& prop, const std::string& value) {
    int h = 0;
    Result r = Resolve(handle, &h);
    if (!r.ok) return r;
    return blocks_.at(h).props.Set(prop, value);
  }
  Result SetFake(const std::string& handle, const std::string& value) {
    int h = 0;
    Result r = Resolve(handle, &h);
    if (!r.ok) return r;
    if (value != "true" && value != "false") return Fail("fake user flag must be true or false");
    blocks_.at(h).fake = value == "true";
    return Result();
  }
  Result Link(const std::string& from, const std::string& to) {
    int a = 0, b = 0;
    Result r = Resolve(from, &a);
    if (!r.ok) return r;
    r = Resolve(to, &b);
    if (!r.ok) return r;
    if (a == b) return Fail("a datablock cannot refer to itself");
    blocks_.at(a).links.push_back(b);
    return Result();
  }
  Result Unlink(const std::string& from, const std::string& to) {
    int a = 0, b = 0;
    Result r = Resolve(from, &a);
    if (!r.ok) return r;
    r = Resolve(to, &b);
    if (!r.ok) return r;
    std::vector<int>& links = blocks_.at(a).links;
    const auto it = std::find(links.begin(), links.end(), b);
    if (it == links.end()) return Fail("no such reference");
    links.erase(it);
    return Result();
  }
  Result Copy(const std::string& handle, int* out) {
    int h = 0;
    Result r = Resolve(handle, &h);
    if (!r.ok) return r;
    Block c = blocks_.at(h);
    c.fake = false;
    c.name = Unique(NameScope(c.type), c.name, 0);
    *out = next_;
    blocks_.insert(std::make_pair(next_++, c));
    return Result();
  }
  Result Remove(const std::string& handle) {
    int h = 0;
    Result r = Resolve(handle, &h);
    if (!r.ok) return r;
    const int users = Users(h);
    if (users > 0) return Fail("datablock '" + blocks_.at(h).name + "' is still used by " + std::to_string(users) + " users");
    blocks_.erase(h);
    return Result();
  }

  int Users(int h) const {
    int n = blocks_.at(h).fake ? 1 : 0;
    for (const auto& kv : blocks_)
      for (int to : kv.second.links)
        if (to == h) ++n;
    return n;
  }
  int Count(const std::string& manager) const {
    const ManagerSpec* m = FindManager(manager);
    if (m == nullptr) return 0;
    int n = 0;
    for (const auto& kv : blocks_)
      if (DerivesFrom(kv.second.type, m->element)) ++n;
    return n;
  }
  const std::map<int, Block>& Blocks() const { return blocks_; }

  std::string Save() const {
    std::string out = "dino8 datamodel 1\nnext " + std::to_string(next_) + "\n";
    for (const auto& kv : blocks_) {
      const Block& b = kv.second;
      out += "block " + std::to_string(kv.first) + " " + b.type + " " + (b.fake ? "1" : "0") + " " + b.name + "\n";
      out += b.props.PropLines();
      for (int to : b.links) out += "link " + std::to_string(to) + "\n";
    }
    return out + "end\n";
  }

  // Replaces the whole bank from saved text; on an error the bank is unchanged.
  Result Load(const std::string& text) {
    const std::vector<std::string> lines = SplitLines(text);
    Bank next;
    int cur = 0;
    bool ended = false;
    std::vector<std::pair<std::size_t, std::pair<int, int>>> pending;  // line, from, to
    for (std::size_t i = 0; i < lines.size(); ++i) {
      const std::string& line = lines[i];
      const std::string where = "line " + std::to_string(i + 1) + ": ";
      if (i == 0) {
        if (line != "dino8 datamodel 1") return Fail(where + "expected 'dino8 datamodel 1'");
        continue;
      }
      if (i == 1) {
        int n = 0;
        if (line.compare(0, 5, "next ") != 0 || !ParseHandle(line.substr(5), &n)) return Fail(where + "expected 'next <number>'");
        next.next_ = n;
        continue;
      }
      if (ended) return Fail(where + "unexpected text after end");
      if (line == "end") {
        ended = true;
        continue;
      }
      if (line.compare(0, 6, "block ") == 0) {
        const std::vector<std::string> f = SplitFields(line.substr(6), 3);  // handle, type, fake flag, name
        int h = 0;
        if (f.size() != 4 || !ParseHandle(f[0], &h) || (f[2] != "0" && f[2] != "1")) return Fail(where + "bad block line");
        const TypeSpec* t = FindType(f[1]);
        if (t == nullptr) return Fail(where + "unknown type '" + f[1] + "'");
        if (!t->is_id || t->abstract) return Fail(where + "'" + f[1] + "' is not a datablock type");
        if (next.blocks_.count(h) != 0) return Fail(where + "duplicate handle");
        if (h >= next.next_) return Fail(where + "handle not below next");
        const std::string why = CheckName(f[3]);
        if (!why.empty()) return Fail(where + why);
        if (!next.NameFree(NameScope(f[1]), f[3])) return Fail(where + "name already used");
        Block b(f[1]);
        b.name = f[3];
        b.fake = f[2] == "1";
        next.blocks_.insert(std::make_pair(h, b));
        cur = h;
        continue;
      }
      if (line.compare(0, 5, "prop ") == 0) {
        if (cur == 0) return Fail(where + "prop before block");
        const std::string why = next.blocks_.at(cur).props.ApplyLine(line);
        if (!why.empty()) return Fail(where + why);
        continue;
      }
      if (line.compare(0, 5, "link ") == 0) {
        int to = 0;
        if (cur == 0) return Fail(where + "link before block");
        if (!ParseHandle(line.substr(5), &to)) return Fail(where + "bad link line");
        if (to == cur) return Fail(where + "a datablock cannot refer to itself");
        next.blocks_.at(cur).links.push_back(to);
        pending.push_back(std::make_pair(i, std::make_pair(cur, to)));
        continue;
      }
      return Fail(where + "unknown line");
    }
    if (!ended) return Fail("line " + std::to_string(lines.size() + 1) + ": missing end");
    for (const auto& p : pending)
      if (next.blocks_.count(p.second.second) == 0)
        return Fail("line " + std::to_string(p.first + 1) + ": link to missing handle " + std::to_string(p.second.second));
    *this = next;
    return Result();
  }

 private:
  Result Resolve(const std::string& text, int* h) const {
    if (!ParseHandle(text, h)) return Fail("bad handle '" + text + "'");
    if (blocks_.count(*h) == 0) return Fail("no datablock with handle " + text);
    return Result();
  }
  // Cuts the line at the first `cuts` spaces; the last field is the rest of the line.
  static std::vector<std::string> SplitFields(const std::string& line, int cuts) {
    std::vector<std::string> out;
    std::size_t from = 0;
    std::size_t sp = 0;
    while (static_cast<int>(out.size()) < cuts && (sp = line.find(' ', from)) != std::string::npos) {
      out.push_back(line.substr(from, sp - from));
      from = sp + 1;
    }
    out.push_back(line.substr(from));
    return out;
  }
  bool NameFree(const std::string& scope, const std::string& name) const {
    for (const auto& kv : blocks_)
      if (NameScope(kv.second.type) == scope && kv.second.name == name) return false;
    return true;
  }
  // The name itself when it is free in its family (ignoring the datablock `skip`), else the name with the smallest free ".001", ".002", ... added; the base is cut so the result has at most 63 characters.
  std::string Unique(const std::string& scope, const std::string& name, int skip) const {
    bool taken = false;
    for (const auto& kv : blocks_)
      if (kv.first != skip && NameScope(kv.second.type) == scope && kv.second.name == name) taken = true;
    if (!taken) return name;
    for (int n = 1;; ++n) {
      char suffix[16];
      std::snprintf(suffix, sizeof suffix, ".%03d", n);
      const std::string tail = suffix;
      const std::string cand = name.substr(0, 63 - tail.size()) + tail;
      bool used = false;
      for (const auto& kv : blocks_)
        if (kv.first != skip && NameScope(kv.second.type) == scope && kv.second.name == cand) used = true;
      if (!used) return cand;
    }
  }
  std::map<int, Block> blocks_;
  int next_ = 1;
};

}  // namespace dino8::kernel::datamodel_census30
