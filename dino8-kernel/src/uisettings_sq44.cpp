#include "dino8/kernel/uisettings_sq44.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace dino8 {
namespace kernel {
namespace uisettings {

namespace {

Outcome Fail(const std::string& message) {
  Outcome o;
  o.message = message;
  return o;
}

Outcome Done(const std::string& detail = std::string()) {
  Outcome o;
  o.ok = true;
  o.detail = detail;
  return o;
}

bool NameChar(char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '.'; }

bool ValidName(const std::string& s) {
  if (s.empty()) return false;
  for (char c : s)
    if (!NameChar(c)) return false;
  return true;
}

const char* KindWord(Kind k) {
  switch (k) {
    case Kind::Boolean: return "boolean";
    case Kind::Integer: return "integer";
    case Kind::Float: return "float";
    case Kind::String: return "string";
    default: return "enum";
  }
}

std::string FloatText(double v) {
  char buf[40];
  std::snprintf(buf, sizeof buf, "%.12g", v);
  return buf;
}

std::string ValueText(const Decl& d, const Value& v) {
  switch (d.kind) {
    case Kind::Boolean: return v.i != 0 ? "true" : "false";
    case Kind::Integer: return std::to_string(v.i);
    case Kind::Float: return FloatText(v.d);
    case Kind::String: return "\"" + v.s + "\"";
    default: return d.items[static_cast<std::size_t>(v.i)];
  }
}

bool ValidKey(const std::string& key) {
  static const char* const kFixed[] = {"SPACE", "TAB", "RET", "ESC"};
  if (key.size() == 1) return (key[0] >= 'A' && key[0] <= 'Z') || (key[0] >= '0' && key[0] <= '9');
  for (const char* f : kFixed)
    if (key == f) return true;
  if (key.size() >= 2 && key[0] == 'F' && key[1] != '0') {
    int n = 0;
    for (std::size_t i = 1; i < key.size(); ++i) {
      if (key[i] < '0' || key[i] > '9') return false;
      n = n * 10 + (key[i] - '0');
      if (n > 12) return false;
    }
    return true;
  }
  return false;
}

// "-" or any arrangement of c, s, a without repeats; the canonical form orders them c, s, a.
bool CanonMods(const std::string& in, std::string& out) {
  if (in == "-") {
    out = "-";
    return true;
  }
  if (in.empty()) return false;
  const std::string order = "csa";
  for (char c : in)
    if (order.find(c) == std::string::npos || in.find(c) != in.rfind(c)) return false;
  std::string ordered;
  for (char c : order)
    if (in.find(c) != std::string::npos) ordered += c;
  out = ordered;
  return true;
}

Outcome CheckKeySpec(const std::string& op, const std::string& key, const std::string& mods, std::string& canon) {
  if (!ValidName(op)) return Fail("invalid operator name: " + op);
  if (!ValidKey(key)) return Fail("invalid key: " + key);
  if (!CanonMods(mods, canon)) return Fail("invalid modifiers: " + mods);
  return Done();
}

KeyMap* FindMap(State& s, const std::string& name) {
  for (KeyMap& m : s.keymaps)
    if (m.name == name) return &m;
  return nullptr;
}

const KeyMap* FindMap(const State& s, const std::string& name) {
  for (const KeyMap& m : s.keymaps)
    if (m.name == name) return &m;
  return nullptr;
}

KeyItem* FindItem(KeyMap& m, int id) {
  for (KeyItem& it : m.items)
    if (it.id == id) return &it;
  return nullptr;
}

std::size_t FindWorkspace(const State& s, const std::string& name) {
  for (std::size_t i = 0; i < s.workspaces.size(); ++i)
    if (s.workspaces[i].name == name) return i;
  return s.workspaces.size();
}

std::size_t Step(std::size_t i, std::size_t n, bool forward) { return forward ? (i + 1) % n : (i + n - 1) % n; }

struct ParsedItem {
  std::string op, key, mods;
};
struct ParsedMap {
  std::string name;
  std::vector<ParsedItem> items;
};

std::vector<std::string> SplitSpaces(const std::string& line) {
  std::vector<std::string> out;
  std::size_t from = 0;
  for (;;) {
    const std::size_t at = line.find(' ', from);
    if (at == std::string::npos) {
      out.push_back(line.substr(from));
      return out;
    }
    out.push_back(line.substr(from, at - from));
    from = at + 1;
  }
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// history and lookup

void Model::ClearHistory() {
  undo_.clear();
  redo_.clear();
}

Outcome Model::Commit(const State& next, const std::string& detail) {
  undo_.push_back(state_);
  redo_.clear();
  state_ = next;
  return Done(detail);
}

Outcome Model::Undo() {
  if (undo_.empty()) return Fail("nothing to undo");
  redo_.push_back(state_);
  state_ = undo_.back();
  undo_.pop_back();
  return Done();
}

Outcome Model::Redo() {
  if (redo_.empty()) return Fail("nothing to redo");
  undo_.push_back(state_);
  state_ = redo_.back();
  redo_.pop_back();
  return Done();
}

// Index of the declared property, or decl_names_.size() with `fail` filled in when the name or its type is wrong.
std::size_t Model::Lookup(const std::string& name, Kind kind, Outcome& fail) const {
  const auto it = std::find(decl_names_.begin(), decl_names_.end(), name);
  if (it == decl_names_.end()) {
    fail = Fail("unknown property: " + name);
    return decl_names_.size();
  }
  const std::size_t index = static_cast<std::size_t>(it - decl_names_.begin());
  if (decls_[index].kind != kind) {
    fail = Fail("property " + name + " is not " + KindWord(kind));
    return decl_names_.size();
  }
  return index;
}

// ---------------------------------------------------------------------------------------------------------------------
// declarations

Outcome Model::AddDecl(const std::string& name, const Decl& d, const Value& def) {
  if (!ValidName(name)) return Fail("invalid declaration: " + name);
  if (std::find(decl_names_.begin(), decl_names_.end(), name) != decl_names_.end()) return Fail("already declared: " + name);
  decl_names_.push_back(name);
  decls_.push_back(d);
  defaults_.push_back(def);
  state_.values.push_back(def);
  state_.is_set.push_back(false);
  ClearHistory();
  return Done();
}

Outcome Model::DeclareBool(const std::string& name, bool def) {
  Decl d;  // a default Decl is a boolean
  Value v;
  v.i = def;
  return AddDecl(name, d, v);
}

Outcome Model::DeclareInt(const std::string& name, long long lo, long long hi, long long def) {
  if (lo > hi || def < lo || def > hi) return Fail("invalid declaration: " + name);
  Decl d;
  d.kind = Kind::Integer;
  d.lo = lo;
  d.hi = hi;
  Value v;
  v.i = def;
  return AddDecl(name, d, v);
}

Outcome Model::DeclareFloat(const std::string& name, double lo, double hi, double def) {
  if (!(lo <= hi) || !(def >= lo) || !(def <= hi)) return Fail("invalid declaration: " + name);
  Decl d;
  d.kind = Kind::Float;
  d.flo = lo;
  d.fhi = hi;
  Value v;
  v.d = def;
  return AddDecl(name, d, v);
}

Outcome Model::DeclareString(const std::string& name, std::size_t max_len, const std::string& def) {
  if (def.size() > max_len) return Fail("invalid declaration: " + name);
  Decl d;
  d.kind = Kind::String;
  d.max_len = max_len;
  Value v;
  v.s = def;
  return AddDecl(name, d, v);
}

Outcome Model::DeclareEnum(const std::string& name, const std::vector<std::string>& items, std::size_t def_index) {
  if (items.empty() || def_index >= items.size()) return Fail("invalid declaration: " + name);
  for (std::size_t i = 0; i < items.size(); ++i) {
    if (!ValidName(items[i])) return Fail("invalid declaration: " + name);
    if (std::find(items.begin(), items.begin() + static_cast<std::ptrdiff_t>(i), items[i]) != items.begin() + static_cast<std::ptrdiff_t>(i))
      return Fail("invalid declaration: " + name);
  }
  Decl d;
  d.kind = Kind::Enum;
  d.hi = static_cast<long long>(items.size()) - 1;
  d.items = items;
  Value v;
  v.i = static_cast<long long>(def_index);
  return AddDecl(name, d, v);
}

// ---------------------------------------------------------------------------------------------------------------------
// property commands

Outcome Model::WriteValue(const std::string& name, Kind kind, const Value& v, bool mark_set) {
  Outcome fail;
  const std::size_t at = Lookup(name, kind, fail);
  if (at == decl_names_.size()) return fail;
  State next = state_;
  next.values[at] = v;
  if (mark_set) next.is_set[at] = true;
  return Commit(next);
}

Outcome Model::SetBool(const std::string& name, bool v) {
  Value x;
  x.i = v;
  return WriteValue(name, Kind::Boolean, x, true);
}

Outcome Model::SetInt(const std::string& name, long long v) {
  Outcome fail;
  const std::size_t at = Lookup(name, Kind::Integer, fail);
  if (at == decl_names_.size()) return fail;
  const Decl* d = &decls_[at];
  if (v < d->lo || v > d->hi) return Fail("value out of range for " + name);
  Value x;
  x.i = v;
  return WriteValue(name, Kind::Integer, x, true);
}

Outcome Model::SetFloat(const std::string& name, double v) {
  Outcome fail;
  const std::size_t at = Lookup(name, Kind::Float, fail);
  if (at == decl_names_.size()) return fail;
  const Decl* d = &decls_[at];
  if (!std::isfinite(v)) return Fail("value is not finite");
  if (v < d->flo || v > d->fhi) return Fail("value out of range for " + name);
  Value x;
  x.d = v;
  return WriteValue(name, Kind::Float, x, true);
}

Outcome Model::SetString(const std::string& name, const std::string& v) {
  Outcome fail;
  const std::size_t at = Lookup(name, Kind::String, fail);
  if (at == decl_names_.size()) return fail;
  const Decl* d = &decls_[at];
  if (v.size() > d->max_len) return Fail("text too long for " + name);
  Value x;
  x.s = v;
  return WriteValue(name, Kind::String, x, true);
}

Outcome Model::SetEnum(const std::string& name, const std::string& item) {
  Outcome fail;
  const std::size_t at = Lookup(name, Kind::Enum, fail);
  if (at == decl_names_.size()) return fail;
  const Decl* d = &decls_[at];
  const auto it = std::find(d->items.begin(), d->items.end(), item);
  if (it == d->items.end()) return Fail("not a declared item of " + name + ": " + item);
  Value x;
  x.i = it - d->items.begin();
  return WriteValue(name, Kind::Enum, x, true);
}

Outcome Model::Toggle(const std::string& name) {
  Outcome fail;
  const std::size_t at = Lookup(name, Kind::Boolean, fail);
  if (at == decl_names_.size()) return fail;
  Value x;
  x.i = state_.values[at].i == 0;
  return WriteValue(name, Kind::Boolean, x, true);
}

Outcome Model::CycleInt(const std::string& name, bool forward, bool wrap) {
  Outcome fail;
  const std::size_t at = Lookup(name, Kind::Integer, fail);
  if (at == decl_names_.size()) return fail;
  const Decl* d = &decls_[at];
  Value x;
  const long long cur = state_.values[at].i;
  if (forward ? cur >= d->hi : cur <= d->lo) {
    if (!wrap) return Fail("at the end of the range: " + name);
    x.i = forward ? d->lo : d->hi;
  } else {
    x.i = forward ? cur + 1 : cur - 1;
  }
  return WriteValue(name, Kind::Integer, x, true);
}

Outcome Model::CycleEnum(const std::string& name, bool forward, bool wrap) {
  Outcome fail;
  const std::size_t at = Lookup(name, Kind::Enum, fail);
  if (at == decl_names_.size()) return fail;
  const Decl* d = &decls_[at];
  Value x;
  x.i = state_.values[at].i + (forward ? 1 : -1);
  if (x.i > d->hi || x.i < d->lo) {
    if (!wrap) return Fail("at the end of the range: " + name);
    x.i = forward ? d->lo : d->hi;
  }
  return WriteValue(name, Kind::Enum, x, true);
}

Outcome Model::ScaleInt(const std::string& name, double factor) {
  Outcome fail;
  const std::size_t at = Lookup(name, Kind::Integer, fail);
  if (at == decl_names_.size()) return fail;
  const Decl* d = &decls_[at];
  if (!std::isfinite(factor)) return Fail("factor is not finite");
  double r = std::round(static_cast<double>(state_.values[at].i) * factor);
  Value x;
  if (!(r < 9223372036854775808.0)) {
    x.i = d->hi;
  } else if (r <= -9223372036854775808.0) {
    x.i = d->lo;
  } else {
    x.i = std::min(std::max(static_cast<long long>(r), d->lo), d->hi);
  }
  return WriteValue(name, Kind::Integer, x, true);
}

Outcome Model::ScaleFloat(const std::string& name, double factor) {
  Outcome fail;
  const std::size_t at = Lookup(name, Kind::Float, fail);
  if (at == decl_names_.size()) return fail;
  const Decl* d = &decls_[at];
  if (!std::isfinite(factor)) return Fail("factor is not finite");
  Value x;
  x.d = std::min(std::max(state_.values[at].d * factor, d->flo), d->fhi);
  return WriteValue(name, Kind::Float, x, true);
}

Outcome Model::ResetToDefault(const std::string& name) {
  const auto it = std::find(decl_names_.begin(), decl_names_.end(), name);
  if (it == decl_names_.end()) return Fail("unknown property: " + name);
  const std::size_t at = static_cast<std::size_t>(it - decl_names_.begin());
  State next = state_;
  next.values[at] = defaults_[at];
  return Commit(next);
}

Outcome Model::Unset(const std::string& name) {
  const auto it = std::find(decl_names_.begin(), decl_names_.end(), name);
  if (it == decl_names_.end()) return Fail("unknown property: " + name);
  const std::size_t at = static_cast<std::size_t>(it - decl_names_.begin());
  State next = state_;
  next.values[at] = defaults_[at];
  next.is_set[at] = false;
  return Commit(next);
}

Outcome Model::OperatorDefaults(const std::string& prefix) {
  if (prefix.empty()) return Fail("empty prefix");
  State next = state_;
  std::size_t hits = 0;
  for (std::size_t i = 0; i < decl_names_.size(); ++i) {
    if (decl_names_.at(i).compare(0, prefix.size() + 1, prefix + ".") != 0) continue;
    next.values[i] = defaults_[i];
    next.is_set[i] = false;
    ++hits;
  }
  if (hits == 0) return Fail("no properties under prefix: " + prefix);
  return Commit(next, std::to_string(hits));
}

Outcome Model::Describe(const std::string& name) const {
  const auto it = std::find(decl_names_.begin(), decl_names_.end(), name);
  if (it == decl_names_.end()) return Fail("unknown property: " + name);
  const std::size_t at = static_cast<std::size_t>(it - decl_names_.begin());
  return Done(ValueText(decls_[at], state_.values[at]));
}

Outcome Model::IsSet(const std::string& name) const {
  const auto it = std::find(decl_names_.begin(), decl_names_.end(), name);
  if (it == decl_names_.end()) return Fail("unknown property: " + name);
  return Done(state_.is_set[static_cast<std::size_t>(it - decl_names_.begin())] ? "true" : "false");
}

// ---------------------------------------------------------------------------------------------------------------------
// keymaps

Outcome Model::DefineKeymap(const std::string& name) {
  if (!ValidName(name)) return Fail("invalid keymap name: " + name);
  if (FindMap(state_, name)) return Fail("already defined: " + name);
  KeyMap m;
  m.name = name;
  state_.keymaps.push_back(m);
  ClearHistory();
  return Done();
}

Outcome Model::DefineFactoryItem(const std::string& map, const std::string& op, const std::string& key, const std::string& mods) {
  KeyMap* m = FindMap(state_, map);
  if (!m) return Fail("unknown keymap: " + map);
  std::string canon;
  const Outcome check = CheckKeySpec(op, key, mods, canon);
  if (!check.ok) return check;
  KeyItem it;
  it.id = state_.next_id++;
  it.op = op;
  it.key = it.fkey = key;
  it.mods = it.fmods = canon;
  it.factory = true;
  m->items.push_back(it);
  ClearHistory();
  return Done(std::to_string(it.id));
}

Outcome Model::KeyitemAdd(const std::string& map, const std::string& op, const std::string& key, const std::string& mods) {
  if (!FindMap(state_, map)) return Fail("unknown keymap: " + map);
  std::string canon;
  const Outcome check = CheckKeySpec(op, key, mods, canon);
  if (!check.ok) return check;
  State next = state_;
  KeyItem it;
  it.id = next.next_id++;
  it.op = op;
  it.key = key;
  it.mods = canon;
  FindMap(next, map)->items.push_back(it);
  return Commit(next, std::to_string(it.id));
}

Outcome Model::KeyitemRemove(const std::string& map, int id) {
  if (!FindMap(state_, map)) return Fail("unknown keymap: " + map);
  State next = state_;
  KeyMap& m = *FindMap(next, map);
  KeyItem* it = FindItem(m, id);
  if (!it || it->removed) return Fail("no such item: " + std::to_string(id));
  if (it->factory)
    it->removed = true;
  else
    m.items.erase(m.items.begin() + (it - m.items.data()));
  return Commit(next);
}

Outcome Model::KeyitemEdit(const std::string& map, int id, const std::string& key, const std::string& mods) {
  if (!FindMap(state_, map)) return Fail("unknown keymap: " + map);
  std::string canon;
  if (!ValidKey(key)) return Fail("invalid key: " + key);
  if (!CanonMods(mods, canon)) return Fail("invalid modifiers: " + mods);
  State next = state_;
  KeyItem* it = FindItem(*FindMap(next, map), id);
  if (!it || it->removed) return Fail("no such item: " + std::to_string(id));
  it->key = key;
  it->mods = canon;
  return Commit(next);
}

Outcome Model::KeyitemRestore(const std::string& map, int id) {
  if (!FindMap(state_, map)) return Fail("unknown keymap: " + map);
  State next = state_;
  KeyItem* it = FindItem(*FindMap(next, map), id);
  if (!it) return Fail("no such item: " + std::to_string(id));
  if (!it->factory) return Fail("not a factory item: " + std::to_string(id));
  it->key = it->fkey;
  it->mods = it->fmods;
  it->removed = false;
  return Commit(next);
}

Outcome Model::KeymapRestore(const std::string& map) {
  if (!FindMap(state_, map)) return Fail("unknown keymap: " + map);
  State next = state_;
  KeyMap& m = *FindMap(next, map);
  m.items.erase(std::remove_if(m.items.begin(), m.items.end(), [](const KeyItem& k) { return !k.factory; }), m.items.end());
  for (KeyItem& it : m.items) {
    it.key = it.fkey;
    it.mods = it.fmods;
    it.removed = false;
  }
  return Commit(next);
}

Outcome Model::Conflicts(const std::string& map) const {
  const KeyMap* m = FindMap(state_, map);
  if (!m) return Fail("unknown keymap: " + map);
  std::string out;
  for (const KeyItem& a : m->items) {
    if (a.removed) continue;
    bool clash = false;
    for (const KeyItem& b : m->items)
      if (&a != &b && !b.removed && a.key == b.key && a.mods == b.mods) clash = true;
    if (!clash) continue;
    if (!out.empty()) out += ",";
    out += std::to_string(a.id);
  }
  return Done(out.empty() ? "none" : out);
}

Outcome Model::ListKeymap(const std::string& map) const {
  const KeyMap* m = FindMap(state_, map);
  if (!m) return Fail("unknown keymap: " + map);
  std::string out;
  for (const KeyItem& it : m->items) {
    if (it.removed) continue;
    if (!out.empty()) out += " ";
    out += std::to_string(it.id) + ":" + it.op + ":" + it.key + ":" + it.mods + ":" + (it.factory ? "f" : "u");
  }
  return Done(out.empty() ? "empty" : out);
}

std::string Model::ExportKeymaps() const {
  std::string out;
  for (const KeyMap& m : state_.keymaps) {
    out += "map " + m.name + "\n";
    for (const KeyItem& it : m.items)
      if (!it.removed) out += "item " + it.op + " " + it.key + " " + it.mods + "\n";
  }
  return out;
}

Outcome Model::ImportKeymaps(const std::string& text) {
  std::vector<ParsedMap> maps;
  std::size_t pos = 0;
  int line_no = 0;
  while (pos < text.size()) {
    ++line_no;
    const std::size_t end = text.find('\n', pos);
    const std::string where = "line " + std::to_string(line_no) + ": ";
    if (end == std::string::npos) return Fail(where + "missing line end");
    const std::string line = text.substr(pos, end - pos);
    pos = end + 1;
    if (line.empty()) return Fail(where + "empty line");
    const std::vector<std::string> w = SplitSpaces(line);
    if (w[0] == "map" && w.size() == 2) {
      if (!FindMap(state_, w[1])) return Fail(where + "unknown keymap: " + w[1]);
      ParsedMap pm;
      pm.name = w[1];
      maps.push_back(pm);
    } else if (w[0] == "item" && w.size() == 4) {
      if (maps.empty()) return Fail(where + "item before any map");
      ParsedItem pi;
      std::string canon;
      const Outcome check = CheckKeySpec(w[1], w[2], w[3], canon);
      if (!check.ok) return Fail(where + check.message);
      pi.op = w[1];
      pi.key = w[2];
      pi.mods = canon;
      maps.back().items.push_back(pi);
    } else {
      return Fail(where + "bad line");
    }
  }
  State next = state_;
  std::vector<std::string> cleared;
  for (const ParsedMap& pm : maps) {
    KeyMap& m = *FindMap(next, pm.name);
    if (std::find(cleared.begin(), cleared.end(), pm.name) == cleared.end()) {
      cleared.push_back(pm.name);
      m.items.erase(std::remove_if(m.items.begin(), m.items.end(), [](const KeyItem& k) { return !k.factory; }), m.items.end());
      for (KeyItem& it : m.items) it.removed = true;
    }
    for (const ParsedItem& pi : pm.items) {
      KeyItem it;
      it.id = next.next_id++;
      it.op = pi.op;
      it.key = pi.key;
      it.mods = pi.mods;
      m.items.push_back(it);
    }
  }
  return Commit(next);
}

// ---------------------------------------------------------------------------------------------------------------------
// workspaces

Outcome Model::DefineWorkspace(const std::string& name) {
  if (name.empty()) return Fail("empty workspace name");
  if (name.size() > 63) return Fail("name too long");
  if (FindWorkspace(state_, name) != state_.workspaces.size()) return Fail("duplicate workspace: " + name);
  Workspace w;
  w.name = name;
  state_.workspaces.push_back(w);
  ClearHistory();
  return Done();
}

Outcome Model::WorkspaceDuplicate(const std::string& name) {
  const std::size_t at = FindWorkspace(state_, name);
  if (at == state_.workspaces.size()) return Fail("unknown workspace: " + name);
  std::string base = name;
  const std::size_t dot = base.rfind('.');
  if (dot != std::string::npos && dot + 4 == base.size() &&
      std::all_of(base.begin() + static_cast<std::ptrdiff_t>(dot) + 1, base.end(), [](char c) { return c >= '0' && c <= '9'; }))
    base.resize(dot);
  std::string fresh;
  for (int k = 1;; ++k) {
    char suffix[16];
    std::snprintf(suffix, sizeof suffix, ".%03d", k);
    fresh = base + suffix;
    if (FindWorkspace(state_, fresh) == state_.workspaces.size()) break;
  }
  if (fresh.size() > 63) return Fail("name too long");
  State next = state_;
  Workspace w;
  w.name = fresh;
  w.pinned = state_.workspaces[at].pinned;
  next.workspaces.insert(next.workspaces.begin() + static_cast<std::ptrdiff_t>(at) + 1, w);
  if (next.active > at) ++next.active;
  return Commit(next, fresh);
}

Outcome Model::WorkspaceDelete(const std::string& name) {
  const std::size_t at = FindWorkspace(state_, name);
  if (at == state_.workspaces.size()) return Fail("unknown workspace: " + name);
  if (state_.workspaces.size() == 1) return Fail("cannot delete the last workspace");
  State next = state_;
  next.workspaces.erase(next.workspaces.begin() + static_cast<std::ptrdiff_t>(at));
  if (next.active > at) --next.active;
  if (next.active >= next.workspaces.size()) next.active = next.workspaces.size() - 1;
  return Commit(next);
}

Outcome Model::WorkspaceToFront(const std::string& name) {
  const std::size_t at = FindWorkspace(state_, name);
  if (at == state_.workspaces.size()) return Fail("unknown workspace: " + name);
  State next = state_;
  const std::string active_name = state_.workspaces[state_.active].name;
  std::rotate(next.workspaces.begin(), next.workspaces.begin() + static_cast<std::ptrdiff_t>(at), next.workspaces.begin() + static_cast<std::ptrdiff_t>(at) + 1);
  next.active = FindWorkspace(next, active_name);
  return Commit(next);
}

Outcome Model::WorkspaceToBack(const std::string& name) {
  const std::size_t at = FindWorkspace(state_, name);
  if (at == state_.workspaces.size()) return Fail("unknown workspace: " + name);
  State next = state_;
  const std::string active_name = state_.workspaces[state_.active].name;
  std::rotate(next.workspaces.begin() + static_cast<std::ptrdiff_t>(at), next.workspaces.begin() + static_cast<std::ptrdiff_t>(at) + 1, next.workspaces.end());
  next.active = FindWorkspace(next, active_name);
  return Commit(next);
}

Outcome Model::WorkspaceCycle(bool forward) {
  if (state_.workspaces.empty()) return Fail("no workspaces");
  State next = state_;
  next.active = Step(state_.active, state_.workspaces.size(), forward);
  return Commit(next);
}

Outcome Model::ScreenSet(const std::string& name) {
  const std::size_t at = FindWorkspace(state_, name);
  if (at == state_.workspaces.size()) return Fail("unknown workspace: " + name);
  State next = state_;
  next.active = at;
  return Commit(next);
}

Outcome Model::ScenePinToggle(const std::string& name) {
  const std::size_t at = FindWorkspace(state_, name);
  if (at == state_.workspaces.size()) return Fail("unknown workspace: " + name);
  State next = state_;
  next.workspaces[at].pinned = !next.workspaces[at].pinned;
  return Commit(next);
}

Outcome Model::StatusTextSet(const std::string& text) {
  if (text.size() > 120) return Fail("status text too long");
  State next = state_;
  next.status_text = text;
  return Commit(next);
}

std::string Model::ListWorkspaces() const {
  std::string out;
  for (std::size_t i = 0; i < state_.workspaces.size(); ++i) {
    if (i) out += " ";
    out += state_.workspaces[i].name;
    if (i == state_.active) out += "*";
    if (state_.workspaces[i].pinned) out += "^";
  }
  return out.empty() ? "none" : out;
}

// ---------------------------------------------------------------------------------------------------------------------
// properties editor

Outcome Model::DefineContexts(const std::vector<std::string>& names) {
  if (names.empty()) return Fail("no contexts");
  for (std::size_t i = 0; i < names.size(); ++i) {
    if (!ValidName(names[i])) return Fail("invalid context name: " + names[i]);
    if (std::find(names.begin(), names.begin() + static_cast<std::ptrdiff_t>(i), names[i]) != names.begin() + static_cast<std::ptrdiff_t>(i))
      return Fail("duplicate context: " + names[i]);
  }
  state_.contexts = names;
  state_.context = 0;
  state_.context_pinned = false;
  state_.filter.clear();
  ClearHistory();
  return Done();
}

Outcome Model::TogglePin() {
  if (state_.contexts.empty()) return Fail("no contexts");
  State next = state_;
  next.context_pinned = !next.context_pinned;
  return Commit(next);
}

Outcome Model::SpaceContextCycle(bool forward) {
  if (state_.contexts.empty()) return Fail("no contexts");
  if (state_.context_pinned) return Fail("properties context is pinned");
  State next = state_;
  next.context = Step(state_.context, state_.contexts.size(), forward);
  return Commit(next);
}

Outcome Model::ContextChange(const std::string& name) {
  const auto it = std::find(state_.contexts.begin(), state_.contexts.end(), name);
  if (it == state_.contexts.end()) return Fail("unknown context: " + name);
  if (state_.context_pinned) return Fail("properties context is pinned");
  State next = state_;
  next.context = static_cast<std::size_t>(it - state_.contexts.begin());
  return Commit(next);
}

Outcome Model::StartFilter(const std::string& text) {
  if (text.empty()) return Fail("empty filter");
  if (text.size() > 64) return Fail("filter too long");
  State next = state_;
  next.filter = text;
  return Commit(next);
}

Outcome Model::ClearFilter() {
  if (state_.filter.empty()) return Fail("no filter to clear");
  State next = state_;
  next.filter.clear();
  return Commit(next);
}

std::string Model::DescribeEditor() const {
  if (state_.contexts.empty()) return "none";
  return "ctx=" + state_.contexts[state_.context] + " pinned=" + (state_.context_pinned ? "1" : "0") + " filter=" + state_.filter;
}

}  // namespace uisettings
}  // namespace kernel
}  // namespace dino8
