#pragma once

// Two small typed models of the census83 family (everything here is chosen in this project's own words).
//
// 1. Doc: a canvas document of named objects on a plane. A command line (words separated by blanks) is run by Doc::Exec, which answers "ok" or
//    "error: <reason>" and leaves the document unchanged on an error. Objects are plain nodes, script components, remote-function components,
//    value lists and clusters; they can be selected, cut, pasted, deleted, wired, grouped, clustered, given typed parameters, listed with
//    items; the view can be fitted to the objects, the selection or a dragged region and kept under a name; the solution counter can be
//    advanced; Undo and Redo walk the content changes; Save writes the document as lines and Load reads them back.
// 2. OptionSet: an ordered set of typed options (switch, whole number, decimal number, colour, word of a list) with the same style of
//    command lines, a record of the last picked option, undo and redo, and named presets of options.
//
// Conventions. A name is a lower-case letter followed by up to 15 lower-case letters, digits or underscores. A number is an optional sign,
// digits, an optional point with digits and an optional exponent (e or E, optional sign, digits) of at most 24 characters and absolute value
// at most 1e9. Numbers are written with the C format %.10g (minus zero as 0). The viewport is 800 by 600 units; a fit leaves a margin of
// 20 percent (the fitted span is 1.2 times the box).

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace dino8::kernel::censuseightythree {

inline std::vector<std::string> Words(const std::string& line) {
  std::vector<std::string> out;
  std::string cur;
  for (char c : line) {
    if (c == ' ' || c == '\t' || c == '\r') {
      if (!cur.empty()) out.push_back(cur);
      cur.clear();
    } else {
      cur += c;
    }
  }
  if (!cur.empty()) out.push_back(cur);
  return out;
}

inline bool IsLower(char c) { return c >= 'a' && c <= 'z'; }
inline bool IsDigit(char c) { return c >= '0' && c <= '9'; }

inline bool ValidName(const std::string& s) {
  if (s.empty() || s.size() > 16 || !IsLower(s[0])) return false;
  for (char c : s)
    if (!IsLower(c) && !IsDigit(c) && c != '_') return false;
  return true;
}

inline bool ParseNumber(const std::string& s, double& v) {
  if (s.empty() || s.size() > 24) return false;
  size_t i = 0;
  if (s[i] == '+' || s[i] == '-') ++i;
  size_t digits = 0;
  while (i < s.size() && IsDigit(s[i])) { ++i; ++digits; }
  if (digits == 0) return false;
  if (i < s.size() && s[i] == '.') {
    ++i;
    size_t frac = 0;
    while (i < s.size() && IsDigit(s[i])) { ++i; ++frac; }
    if (frac == 0) return false;
  }
  if (i < s.size() && (s[i] == 'e' || s[i] == 'E')) {
    ++i;
    if (i < s.size() && (s[i] == '+' || s[i] == '-')) ++i;
    size_t ex = 0;
    while (i < s.size() && IsDigit(s[i])) { ++i; ++ex; }
    if (ex == 0) return false;
  }
  if (i != s.size()) return false;
  v = std::strtod(s.c_str(), nullptr);
  return std::isfinite(v) && std::fabs(v) <= 1e9;
}

inline std::string NumText(double v) {
  if (v == 0) v = 0;  // no minus zero
  char b[64];
  std::snprintf(b, sizeof b, "%.10g", v);
  return b;
}

inline bool ParseIndex(const std::string& s, size_t& v) {
  if (s.empty() || s.size() > 6) return false;
  v = 0;
  for (char c : s) {
    if (!IsDigit(c)) return false;
    v = v * 10 + static_cast<size_t>(c - '0');
  }
  return true;
}

inline std::string Err(const std::string& m) { return "error: " + m; }

inline std::string Join(const std::vector<std::string>& v, const char* sep) {
  std::string out;
  for (size_t i = 0; i < v.size(); ++i) out += (i ? sep : "") + v[i];
  return out;
}

inline bool OneOf(const std::string& w, const char* list) {
  if (w.empty() || w.find('|') != std::string::npos) return false;
  const std::string l = std::string("|") + list + "|";
  return l.find("|" + w + "|") != std::string::npos;
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// Doc

struct Param {
  std::string name, type, access;
};
struct Item {
  std::string label, value;
};
struct Inner {
  std::string name;
  double x = 0, y = 0;
};
struct Obj {
  std::string name, kind;
  double x = 0, y = 0;
  std::string group;
  long run = 0;
  std::vector<Param> in, out;
  std::vector<Item> items;
  std::vector<Inner> inner;
};
struct View {
  double cx = 0, cy = 0, scale = 1;
};
struct State {
  std::vector<Obj> objs;
  std::vector<std::pair<std::string, std::string>> wires;
  std::map<std::string, View> views;
};

inline const char* const kParamTypes = "generic|number|integer|text|point|curve|boolean";
inline const char* const kAccessWords = "item|list|tree";
inline const char* const kFormats = "text|compact";
inline const char* const kKinds = "node|script|hops|vlist|cluster";
constexpr double kViewW = 800, kViewH = 600, kMargin = 1.2;
constexpr size_t kMaxParams = 8, kMaxItems = 12, kMaxViews = 8;

class Doc {
 public:
  Doc() {}

  // The command words the document understands, in declaration order.
  static std::vector<std::string> Commands() {
    return {"new", "saveas", "add", "script", "hops", "vlist", "select", "select-all", "delete", "cut", "paste", "wire", "unwire", "group",
            "ungroup", "cluster", "explode", "script-input", "script-output", "hops-input", "hops-output", "vlist-item", "vlist-edit",
            "zoom-extents", "zoom-selected", "zoom-region", "view-save", "view-recall", "view-delete", "recompute", "undo", "redo"};
  }

  std::string Exec(const std::string& line) {
    const std::vector<std::string> w = Words(line);
    if (w.empty()) return Err("empty command");
    const std::string& c = w[0];
    const size_t n = w.size() - 1;
    if (c == "new") {
      if (n != 0) return Err("wrong number of arguments");
      *this = Doc();
      return "ok";
    }
    if (c == "saveas") {
      if (n != 2) return Err("wrong number of arguments");
      if (!ValidName(w[1])) return Err("invalid name");
      if (!OneOf(w[2], kFormats)) return Err("unknown format");
      name_ = w[1];
      format_ = w[2];
      return "ok";
    }
    if (c == "add" || c == "script" || c == "hops" || c == "vlist") return Create(c == "add" ? "node" : c, w);
    if (c == "select") return Select(w);
    if (c == "select-all") {
      if (n != 0) return Err("wrong number of arguments");
      sel_.clear();
      for (const Obj& o : st_.objs) sel_.push_back(o.name);
      return "ok";
    }
    if (c == "delete" || c == "cut") return Remove(c == "cut", n);
    if (c == "paste") return Paste(n);
    if (c == "wire" || c == "unwire") return Wire(c == "wire", w);
    if (c == "group") return Group(w);
    if (c == "ungroup") return Ungroup(w);
    if (c == "cluster") return Cluster(w);
    if (c == "explode") return Explode(w);
    if (c == "script-input" || c == "script-output") return AddParam(true, c == "script-input", w);
    if (c == "hops-input" || c == "hops-output") return AddParam(false, c == "hops-input", w);
    if (c == "vlist-item") return VlistItem(w);
    if (c == "vlist-edit") return VlistEdit(w);
    if (c == "zoom-extents") return ZoomExtents(n);
    if (c == "zoom-selected") return ZoomSelected(n);
    if (c == "zoom-region") return ZoomRegion(w);
    if (c == "view-save" || c == "view-recall" || c == "view-delete") return ViewCmd(c, w);
    if (c == "recompute") {
      if (n != 0) return Err("wrong number of arguments");
      ++solution_;
      for (Obj& o : st_.objs) o.run = solution_;
      return "ok";
    }
    if (c == "undo" || c == "redo") {
      if (n != 0) return Err("wrong number of arguments");
      std::vector<State>& from = c == "undo" ? undo_ : redo_;
      std::vector<State>& to = c == "undo" ? redo_ : undo_;
      if (from.empty()) return Err(c == "undo" ? "nothing to undo" : "nothing to redo");
      to.push_back(st_);
      st_ = from.back();
      from.pop_back();
      DropMissingSelection();
      return "ok";
    }
    return Err("unknown command");
  }

  size_t ObjectCount() const { return st_.objs.size(); }
  const View& CurrentView() const { return view_; }

  // The document as lines (what Load reads back).
  std::string Save() const {
    std::string o = "doc " + name_ + " " + format_ + " " + std::to_string(solution_) + "\n";
    o += "view " + NumText(view_.cx) + " " + NumText(view_.cy) + " " + NumText(view_.scale) + "\n";
    for (const auto& kv : st_.views)
      o += "nview " + kv.first + " " + NumText(kv.second.cx) + " " + NumText(kv.second.cy) + " " + NumText(kv.second.scale) + "\n";
    for (const Obj& ob : st_.objs) {
      o += "obj " + ob.name + " " + ob.kind + " " + NumText(ob.x) + " " + NumText(ob.y) + " " + (ob.group.empty() ? "-" : ob.group) + " " +
           std::to_string(ob.run) + "\n";
      for (const Param& p : ob.in) o += "in " + p.name + " " + p.type + " " + p.access + "\n";
      for (const Param& p : ob.out) o += "out " + p.name + " " + p.type + " " + p.access + "\n";
      for (const Item& it : ob.items) o += "item " + it.label + " " + it.value + "\n";
      for (const Inner& in : ob.inner) o += "inner " + in.name + " " + NumText(in.x) + " " + NumText(in.y) + "\n";
    }
    for (const auto& wr : st_.wires) o += "wire " + wr.first + " " + wr.second + "\n";
    return o;
  }

  // Save plus the selection and the clipboard (what a person would see of the whole session state).
  std::string Dump() const {
    std::string o = Save() + "selected " + Join(sel_, ",") + "\nclipboard";
    for (const Obj& ob : clip_) o += " " + ob.name + "@" + NumText(ob.x) + "," + NumText(ob.y);
    return o + "\n";
  }

  // Replaces the document with the lines read; returns how many lines were refused. When any line is refused the document stays as it was.
  int Load(const std::string& text) {
    Doc d;
    int bad = 0;
    size_t pos = 0;
    Obj* last = nullptr;
    while (pos < text.size()) {
      size_t nl = text.find('\n', pos);
      if (nl == std::string::npos) nl = text.size();
      const std::vector<std::string> w = Words(text.substr(pos, nl - pos));
      pos = nl + 1;
      if (w.empty()) continue;
      if (!d.LoadLine(w, last)) ++bad;
    }
    if (bad == 0) *this = d;
    return bad;
  }

 private:
  bool LoadLine(const std::vector<std::string>& w, Obj*& last) {
    const std::string& k = w[0];
    double a = 0, b = 0, s = 0;
    if (k == "doc") {
      if (w.size() != 4 || !ValidName(w[1]) || !OneOf(w[2], kFormats)) return false;
      size_t sol = 0;
      if (!ParseIndex(w[3], sol)) return false;
      name_ = w[1];
      format_ = w[2];
      solution_ = static_cast<long>(sol);
      return true;
    }
    if (k == "view") {
      if (w.size() != 4 || !ParseNumber(w[1], a) || !ParseNumber(w[2], b) || !ParseNumber(w[3], s)) return false;
      view_ = {a, b, s};
      return true;
    }
    if (k == "nview") {
      if (w.size() != 5 || !ValidName(w[1]) || !ParseNumber(w[2], a) || !ParseNumber(w[3], b) || !ParseNumber(w[4], s)) return false;
      st_.views[w[1]] = {a, b, s};
      return true;
    }
    if (k == "obj") {
      size_t run = 0;
      if (w.size() != 7 || !ValidName(w[1]) || !OneOf(w[2], kKinds) || !ParseNumber(w[3], a) || !ParseNumber(w[4], b) ||
          (w[5] != "-" && !ValidName(w[5])) || !ParseIndex(w[6], run) || NameTaken(w[1]))
        return false;
      Obj o;
      o.name = w[1];
      o.kind = w[2];
      o.x = a;
      o.y = b;
      o.group = w[5] == "-" ? "" : w[5];
      o.run = static_cast<long>(run);
      st_.objs.push_back(o);
      last = &st_.objs.back();
      return true;
    }
    if (k == "in" || k == "out") {
      if (last == nullptr || w.size() != 4 || !ValidName(w[1]) || !OneOf(w[2], kParamTypes) || !OneOf(w[3], kAccessWords)) return false;
      (k == "in" ? last->in : last->out).push_back({w[1], w[2], w[3]});
      return true;
    }
    if (k == "item") {
      if (last == nullptr || w.size() != 3 || !ValidName(w[1]) || !ParseNumber(w[2], a)) return false;
      last->items.push_back({w[1], w[2]});
      return true;
    }
    if (k == "inner") {
      if (last == nullptr || w.size() != 4 || !ValidName(w[1]) || !ParseNumber(w[2], a) || !ParseNumber(w[3], b)) return false;
      last->inner.push_back({w[1], a, b});
      return true;
    }
    if (k == "wire") {
      if (w.size() != 3 || Find(w[1]) == nullptr || Find(w[2]) == nullptr || w[1] == w[2]) return false;
      const std::pair<std::string, std::string> key(w[1], w[2]);
      if (std::find(st_.wires.begin(), st_.wires.end(), key) != st_.wires.end()) return false;
      st_.wires.push_back(key);
      return true;
    }
    return false;
  }

  bool NameTaken(const std::string& n) const {
    for (const Obj& o : st_.objs) {
      if (o.name == n) return true;
      for (const Inner& in : o.inner)
        if (in.name == n) return true;
    }
    return false;
  }
  Obj* Find(const std::string& n) {
    for (Obj& o : st_.objs)
      if (o.name == n) return &o;
    return nullptr;
  }
  void Journal() {
    undo_.push_back(st_);
    redo_.clear();
  }
  void DropMissingSelection() {
    std::vector<std::string> keep;
    for (const std::string& s : sel_)
      if (Find(s) != nullptr) keep.push_back(s);
    sel_ = keep;
  }

  std::string Create(const std::string& kind, const std::vector<std::string>& w) {
    if (w.size() != 4) return Err("wrong number of arguments");
    if (!ValidName(w[1])) return Err("invalid name");
    if (NameTaken(w[1])) return Err("name in use");
    double x = 0, y = 0;
    if (!ParseNumber(w[2], x) || !ParseNumber(w[3], y)) return Err("bad coordinate");
    Journal();
    Obj o;
    o.name = w[1];
    o.kind = kind;
    o.x = x;
    o.y = y;
    st_.objs.push_back(o);
    return "ok";
  }

  std::string Select(const std::vector<std::string>& w) {
    if (w.size() < 2) return Err("wrong number of arguments");
    std::vector<std::string> pick;
    for (size_t i = 1; i < w.size(); ++i) {
      if (Find(w[i]) == nullptr) return Err("no such object");
      if (std::find(pick.begin(), pick.end(), w[i]) == pick.end()) pick.push_back(w[i]);
    }
    sel_ = pick;
    return "ok";
  }

  std::string Remove(bool cut, size_t n) {
    if (n != 0) return Err("wrong number of arguments");
    if (sel_.empty()) return Err("nothing selected");
    Journal();
    std::vector<Obj> keep, gone;
    for (const Obj& o : st_.objs) (std::find(sel_.begin(), sel_.end(), o.name) != sel_.end() ? gone : keep).push_back(o);
    std::vector<std::pair<std::string, std::string>> wires;
    for (const auto& wr : st_.wires) {
      bool dead = false;
      for (const Obj& g : gone)
        if (g.name == wr.first || g.name == wr.second) dead = true;
      if (!dead) wires.push_back(wr);
    }
    st_.objs = keep;
    st_.wires = wires;
    if (cut) clip_ = gone;
    sel_.clear();
    return "ok";
  }

  std::string Paste(size_t n) {
    if (n != 0) return Err("wrong number of arguments");
    if (clip_.empty()) return Err("clipboard is empty");
    for (const Obj& o : clip_)
      if (NameTaken(o.name)) return Err("name in use");
    Journal();
    sel_.clear();
    for (Obj o : clip_) {
      o.group.clear();
      o.run = 0;
      sel_.push_back(o.name);
      st_.objs.push_back(o);
    }
    return "ok";
  }

  std::string Wire(bool add, const std::vector<std::string>& w) {
    if (w.size() != 3) return Err("wrong number of arguments");
    const std::pair<std::string, std::string> key(w[1], w[2]);
    const auto it = std::find(st_.wires.begin(), st_.wires.end(), key);
    if (!add) {
      if (it == st_.wires.end()) return Err("no such wire");
      Journal();
      st_.wires.erase(std::find(st_.wires.begin(), st_.wires.end(), key));
      return "ok";
    }
    if (Find(w[1]) == nullptr || Find(w[2]) == nullptr) return Err("no such object");
    if (w[1] == w[2]) return Err("a wire needs two different objects");
    if (it != st_.wires.end()) return Err("wire exists");
    Journal();
    st_.wires.push_back(key);
    return "ok";
  }

  std::string Group(const std::vector<std::string>& w) {
    if (w.size() < 3) return Err("wrong number of arguments");
    if (!ValidName(w[1])) return Err("invalid name");
    for (const Obj& o : st_.objs)
      if (o.group == w[1]) return Err("group exists");
    for (size_t i = 2; i < w.size(); ++i) {
      const Obj* o = Find(w[i]);
      if (o == nullptr) return Err("no such object");
      if (!o->group.empty()) return Err("already grouped");
      for (size_t j = 2; j < i; ++j)
        if (w[j] == w[i]) return Err("repeated member");
    }
    Journal();
    for (size_t i = 2; i < w.size(); ++i) Find(w[i])->group = w[1];
    return "ok";
  }

  std::string Ungroup(const std::vector<std::string>& w) {
    if (w.size() != 2) return Err("wrong number of arguments");
    bool any = false;
    for (const Obj& o : st_.objs)
      if (o.group == w[1]) any = true;
    if (!any) return Err("no such group");
    Journal();
    for (Obj& o : st_.objs)
      if (o.group == w[1]) o.group.clear();
    return "ok";
  }

  std::string Cluster(const std::vector<std::string>& w) {
    if (w.size() < 3) return Err("wrong number of arguments");
    if (!ValidName(w[1])) return Err("invalid name");
    if (NameTaken(w[1])) return Err("name in use");
    for (size_t i = 2; i < w.size(); ++i) {
      const Obj* o = Find(w[i]);
      if (o == nullptr) return Err("no such object");
      if (o->kind != "node") return Err("only plain nodes can be clustered");
      if (!o->group.empty()) return Err("already grouped");
      for (size_t j = 2; j < i; ++j)
        if (w[j] == w[i]) return Err("repeated member");
    }
    Journal();
    Obj cl;
    cl.name = w[1];
    cl.kind = "cluster";
    double sx = 0, sy = 0;
    size_t at = st_.objs.size();
    std::vector<Obj> keep;
    for (size_t i = 0; i < st_.objs.size(); ++i) {
      const Obj& o = st_.objs[i];
      bool listed = false;
      for (size_t j = 2; j < w.size(); ++j)
        if (w.at(j) == o.name) listed = true;
      if (listed) {
        if (at == st_.objs.size()) at = keep.size();
        continue;
      }
      keep.push_back(o);
    }
    for (size_t j = 2; j < w.size(); ++j) {
      const Obj* o = Find(w[j]);
      cl.inner.push_back({o->name, o->x, o->y});
      sx += o->x;
      sy += o->y;
    }
    cl.x = sx / static_cast<double>(cl.inner.size());
    cl.y = sy / static_cast<double>(cl.inner.size());
    keep.insert(keep.begin() + static_cast<std::ptrdiff_t>(at), cl);
    st_.objs = keep;
    sel_.clear();
    return "ok";
  }

  std::string Explode(const std::vector<std::string>& w) {
    if (w.size() != 2) return Err("wrong number of arguments");
    const Obj* o = Find(w[1]);
    if (o == nullptr) return Err("no such object");
    if (o->kind != "cluster") return Err("not a cluster");
    Journal();
    std::vector<Obj> next;
    sel_.clear();
    for (const Obj& e : st_.objs) {
      if (e.name != w[1]) {
        next.push_back(e);
        continue;
      }
      for (const Inner& in : e.inner) {
        Obj m;
        m.name = in.name;
        m.kind = "node";
        m.x = in.x;
        m.y = in.y;
        next.push_back(m);
        sel_.push_back(in.name);
      }
    }
    st_.objs = next;
    return "ok";
  }

  std::string AddParam(bool script, bool input, const std::vector<std::string>& w) {
    if (w.size() < 3 || w.size() > (script ? 4u : 5u)) return Err("wrong number of arguments");
    Obj* o = Find(w[1]);
    if (o == nullptr) return Err("no such object");
    if (o->kind != (script ? "script" : "hops")) return Err(script ? "not a script component" : "not a hops component");
    if (!ValidName(w[2])) return Err("invalid parameter name");
    const std::string type = w.size() > 3 ? w[3] : "generic";
    const std::string access = w.size() > 4 ? w[4] : "item";
    if (!OneOf(type, kParamTypes)) return Err("unknown type");
    if (!OneOf(access, kAccessWords)) return Err("unknown access");
    for (const Param& p : o->in)
      if (p.name == w[2]) return Err("parameter name in use");
    for (const Param& p : o->out)
      if (p.name == w[2]) return Err("parameter name in use");
    std::vector<Param>& side = input ? o->in : o->out;
    if (side.size() >= kMaxParams) return Err("too many parameters");
    Journal();
    (input ? Find(w[1])->in : Find(w[1])->out).push_back({w[2], type, access});
    return "ok";
  }

  std::string VlistItem(const std::vector<std::string>& w) {
    if (w.size() != 4) return Err("wrong number of arguments");
    Obj* o = Find(w[1]);
    if (o == nullptr) return Err("no such object");
    if (o->kind != "vlist") return Err("not a value list");
    double v = 0;
    if (!ValidName(w[2])) return Err("invalid label");
    if (!ParseNumber(w[3], v)) return Err("bad value");
    for (const Item& it : o->items)
      if (it.label == w[2]) return Err("label in use");
    if (o->items.size() >= kMaxItems) return Err("too many items");
    Journal();
    Find(w[1])->items.push_back({w[2], NumText(v)});
    return "ok";
  }

  std::string VlistEdit(const std::vector<std::string>& w) {
    if (w.size() != 5) return Err("wrong number of arguments");
    Obj* o = Find(w[1]);
    if (o == nullptr) return Err("no such object");
    if (o->kind != "vlist") return Err("not a value list");
    size_t idx = 0;
    if (!ParseIndex(w[2], idx) || idx >= o->items.size()) return Err("no such item");
    double v = 0;
    if (!ValidName(w[3])) return Err("invalid label");
    if (!ParseNumber(w[4], v)) return Err("bad value");
    size_t at = 0;
    for (const Item& it : o->items) {
      if (at != idx && it.label == w[3]) return Err("label in use");
      ++at;
    }
    Journal();
    Item& it = Find(w[1])->items[idx];
    it.label = w[3];
    it.value = NumText(v);
    return "ok";
  }

  std::string Fit(const std::vector<const Obj*>& pts) {
    double x0 = pts[0]->x, x1 = pts[0]->x, y0 = pts[0]->y, y1 = pts[0]->y;
    for (const Obj* p : pts) {
      x0 = std::min(x0, p->x);
      x1 = std::max(x1, p->x);
      y0 = std::min(y0, p->y);
      y1 = std::max(y1, p->y);
    }
    const double w = x1 - x0, h = y1 - y0;
    double scale = 1;
    if (w > 0 || h > 0) {
      scale = 1e300;
      if (w > 0) scale = std::min(scale, kViewW / (w * kMargin));
      if (h > 0) scale = std::min(scale, kViewH / (h * kMargin));
    }
    view_ = {(x0 + x1) / 2, (y0 + y1) / 2, scale};
    return "ok";
  }

  std::string ZoomExtents(size_t n) {
    if (n != 0) return Err("wrong number of arguments");
    if (st_.objs.empty()) return Err("nothing to fit");
    std::vector<const Obj*> pts;
    for (const Obj& o : st_.objs) pts.push_back(&o);
    return Fit(pts);
  }

  std::string ZoomSelected(size_t n) {
    if (n != 0) return Err("wrong number of arguments");
    if (sel_.empty()) return Err("nothing selected");
    std::vector<const Obj*> pts;
    for (const std::string& s : sel_) pts.push_back(Find(s));
    return Fit(pts);
  }

  std::string ZoomRegion(const std::vector<std::string>& w) {
    if (w.size() != 5) return Err("wrong number of arguments");
    double v[4];
    for (int i = 0; i < 4; ++i)
      if (!ParseNumber(w[static_cast<size_t>(i) + 1], v[i])) return Err("bad coordinate");
    const double dx = std::fabs(v[2] - v[0]), dy = std::fabs(v[3] - v[1]);
    if (dx == 0 || dy == 0) return Err("empty region");
    view_ = {(v[0] + v[2]) / 2, (v[1] + v[3]) / 2, std::min(kViewW / dx, kViewH / dy)};
    return "ok";
  }

  std::string ViewCmd(const std::string& c, const std::vector<std::string>& w) {
    if (w.size() != 2) return Err("wrong number of arguments");
    if (!ValidName(w[1])) return Err("invalid name");
    const auto it = st_.views.find(w[1]);
    if (c == "view-save") {
      if (it == st_.views.end() && st_.views.size() >= kMaxViews) return Err("too many named views");
      Journal();
      st_.views[w[1]] = view_;
      return "ok";
    }
    if (it == st_.views.end()) return Err("no such view");
    if (c == "view-recall") {
      view_ = it->second;
      return "ok";
    }
    Journal();
    st_.views.erase(w[1]);
    return "ok";
  }

  State st_;
  View view_;
  std::vector<std::string> sel_;
  std::vector<Obj> clip_;
  long solution_ = 0;
  std::string name_ = "untitled", format_ = "text";
  std::vector<State> undo_, redo_;
};

// ---------------------------------------------------------------------------------------------------------------------------------------
// OptionSet

struct Opt {
  std::string name, kind, def, value, words;  // words: list for a choice
  double lo = 0, hi = 0;
};

inline bool ValidOptionName(const std::string& s) {
  if (s.empty() || s.size() > 24 || s[0] < 'A' || s[0] > 'Z') return false;
  for (char c : s)
    if (!(c >= 'A' && c <= 'Z') && !IsLower(c) && !IsDigit(c)) return false;
  return true;
}

inline std::string LowerAscii(std::string s) {
  for (char& c : s)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return s;
}

inline bool ParseWhole(const std::string& s, long& v) {
  size_t i = 0;
  if (!s.empty() && (s[0] == '+' || s[0] == '-')) i = 1;
  if (s.size() - i < 1 || s.size() - i > 9) return false;
  long m = 0;
  for (size_t k = i; k < s.size(); ++k) {
    if (!IsDigit(s[k])) return false;
    m = m * 10 + (s[k] - '0');
  }
  v = s[0] == '-' ? -m : m;
  return true;
}

// The canonical text of a value of this option, or "" with the reason in why.
inline bool CanonOption(const Opt& o, const std::string& raw, std::string& out, std::string& why) {
  if (o.kind == "toggle") {
    const std::string w = LowerAscii(raw);
    if (w == "on" || w == "true" || w == "1") { out = "on"; return true; }
    if (w == "off" || w == "false" || w == "0") { out = "off"; return true; }
    why = o.name + ": expected on or off";
    return false;
  }
  if (o.kind == "integer") {
    long v = 0;
    if (!ParseWhole(raw, v)) { why = o.name + ": not a whole number"; return false; }
    if (v < o.lo || v > o.hi) { why = o.name + ": outside " + NumText(o.lo) + " to " + NumText(o.hi); return false; }
    out = std::to_string(v);
    return true;
  }
  if (o.kind == "number") {
    double v = 0;
    if (!ParseNumber(raw, v)) { why = o.name + ": not a number"; return false; }
    if (v < o.lo || v > o.hi) { why = o.name + ": outside " + NumText(o.lo) + " to " + NumText(o.hi); return false; }
    out = NumText(v);
    return true;
  }
  if (o.kind == "colour") {
    std::string h = raw;
    if (!h.empty() && h[0] == '#') h = h.substr(1);
    if (h.size() != 6) { why = o.name + ": expected six hexadecimal digits"; return false; }
    for (char& c : h) {
      if (c >= 'a' && c <= 'f') c = static_cast<char>(c - 'a' + 'A');
      if (!IsDigit(c) && !(c >= 'A' && c <= 'F')) { why = o.name + ": expected six hexadecimal digits"; return false; }
    }
    out = "#" + h;
    return true;
  }
  if (!OneOf(raw, o.words.c_str())) { why = o.name + ": not one of the listed words"; return false; }
  out = raw;
  return true;
}

class OptionSet {
 public:
  static std::vector<std::string> Commands() { return {"toggle", "integer", "number", "colour", "choice", "set", "pick", "reset", "preset", "undo", "redo"}; }

  // The presets: each is a list of option definition lines.
  static std::vector<std::string> PresetLines(const std::string& p) {
    if (p == "meshing")
      return {"number Density 0.5 0 1", "number MinimumEdgeLength 0.0001 0 1000000", "number MaximumAngle 20 0 180", "toggle RefineMesh on",
              "toggle SimplePlanes off", "integer GridAspectRatio 6 0 100"};
    if (p == "subd") return {"integer Level 2 0 6", "toggle Smooth on", "toggle ShowControlNet off", "choice Style shaded shaded|wire|ghosted"};
    if (p == "application")
      return {"integer AutosaveMinutes 20 1 1440", "integer UndoSteps 100 0 500", "choice Language en en|de|fr|es", "toggle ShowGrid on",
              "colour BackgroundColour #808080"};
    if (p == "write3d") return {"integer Version 8 2 8", "toggle SaveSmall off", "toggle SaveTextures on", "toggle SaveNotes on"};
    if (p == "read") return {"choice ImportMode merge merge|replace|layers", "toggle UpdateLayers on", "toggle ReadViews on", "number UnitScale 1 0.000001 1000000"};
    if (p == "write") return {"toggle SelectedOnly off", "toggle Compress on", "integer Precision 10 1 15", "choice Format text text|binary"};
    return {};
  }

  std::string Exec(const std::string& line) {
    const std::vector<std::string> w = Words(line);
    if (w.empty()) return Err("empty command");
    const std::string& c = w[0];
    const size_t n = w.size() - 1;
    if (c == "toggle" || c == "integer" || c == "number" || c == "colour" || c == "choice") return Define(c, w);
    if (c == "set") {
      if (n != 2) return Err("wrong number of arguments");
      return Assign(w[1], w[2]);
    }
    if (c == "pick") {
      if (n != 1 && n != 2) return Err("wrong number of arguments");
      Opt* o = Find(w[1]);
      if (o == nullptr) return Err("no such option");
      std::string r;
      if (n == 2) r = Assign(w[1], w[2]);
      else if (o->kind == "toggle") r = Assign(w[1], o->value == "on" ? "off" : "on");
      else return Err(o->name + ": a value is required");
      if (r == "ok") picked_ = o->name;
      return r;
    }
    if (c == "reset") {
      if (n != 0) return Err("wrong number of arguments");
      bool any = false;
      for (const Opt& o : opts_)
        if (o.value != o.def) any = true;
      if (any) {
        Journal();
        for (Opt& o : opts_) o.value = o.def;
      }
      return "ok";
    }
    if (c == "preset") {
      if (n != 1) return Err("wrong number of arguments");
      const std::vector<std::string> lines = PresetLines(w[1]);
      if (lines.empty()) return Err("no such preset");
      if (!opts_.empty()) return Err("set is not empty");
      for (const std::string& l : lines) Exec(l);
      return "ok";
    }
    if (c == "undo" || c == "redo") {
      if (n != 0) return Err("wrong number of arguments");
      std::vector<std::vector<std::string>>& from = c == "undo" ? undo_ : redo_;
      std::vector<std::vector<std::string>>& to = c == "undo" ? redo_ : undo_;
      if (from.empty()) return Err(c == "undo" ? "nothing to undo" : "nothing to redo");
      to.push_back(Values());
      for (size_t i = 0; i < opts_.size(); ++i) opts_[i].value = from.back()[i];
      from.pop_back();
      return "ok";
    }
    return Err("unknown command");
  }

  std::string Value(const std::string& name) const {
    for (const Opt& o : opts_)
      if (o.name == name) return o.value;
    return "";
  }
  size_t Count() const { return opts_.size(); }

  // Definitions then the values that differ from the defaults, as command lines.
  std::string Save() const {
    std::string out;
    for (const Opt& o : opts_) {
      out += o.kind + " " + o.name + " " + o.def;
      if (o.kind == "integer" || o.kind == "number") out += " " + NumText(o.lo) + " " + NumText(o.hi);
      if (o.kind == "choice") out += " " + o.words;
      out += "\n";
    }
    for (const Opt& o : opts_)
      if (o.value != o.def) out += "set " + o.name + " " + o.value + "\n";
    return out;
  }

  std::string Dump() const { return Save() + "picked " + (picked_.empty() ? "-" : picked_) + "\n"; }

  // Rebuilds the set from command lines (definitions and set lines only); returns the number of refused lines; on any refusal the set stays as it was.
  int Load(const std::string& text) {
    OptionSet d;
    int bad = 0;
    size_t pos = 0;
    while (pos < text.size()) {
      size_t nl = text.find('\n', pos);
      if (nl == std::string::npos) nl = text.size();
      const std::string line = text.substr(pos, nl - pos);
      pos = nl + 1;
      const std::vector<std::string> w = Words(line);
      if (w.empty()) continue;
      const bool allowed = w[0] == "toggle" || w[0] == "integer" || w[0] == "number" || w[0] == "colour" || w[0] == "choice" || w[0] == "set";
      if (!allowed || d.Exec(line) != "ok") ++bad;
    }
    if (bad == 0) {
      d.undo_.clear();
      *this = d;
    }
    return bad;
  }

 private:
  Opt* Find(const std::string& n) {
    for (Opt& o : opts_)
      if (o.name == n) return &o;
    return nullptr;
  }
  std::vector<std::string> Values() const {
    std::vector<std::string> v;
    for (const Opt& o : opts_) v.push_back(o.value);
    return v;
  }
  void Journal() {
    undo_.push_back(Values());
    redo_.clear();
  }

  std::string Assign(const std::string& name, const std::string& raw) {
    Opt* o = Find(name);
    if (o == nullptr) return Err("no such option");
    std::string canon, why;
    if (!CanonOption(*o, raw, canon, why)) return Err(why);
    if (canon != o->value) {
      Journal();
      Find(name)->value = canon;
    }
    return "ok";
  }

  std::string Define(const std::string& kind, const std::vector<std::string>& w) {
    const bool ranged = kind == "integer" || kind == "number";
    const size_t need = kind == "choice" ? 4 : (ranged ? 5 : 3);
    if (w.size() != need) return Err("wrong number of arguments");
    if (!ValidOptionName(w[1])) return Err("invalid option name");
    for (const Opt& o : opts_)
      if (LowerAscii(o.name) == LowerAscii(w[1])) return Err("option name in use");
    if (opts_.size() >= 12) return Err("too many options");
    Opt o;
    o.name = w[1];
    o.kind = kind;
    if (ranged) {
      long lo = 0, hi = 0;
      double dl = 0, dh = 0;
      if (kind == "integer") {
        if (!ParseWhole(w[3], lo) || !ParseWhole(w[4], hi)) return Err("bad limit");
        dl = static_cast<double>(lo);
        dh = static_cast<double>(hi);
      } else if (!ParseNumber(w[3], dl) || !ParseNumber(w[4], dh)) {
        return Err("bad limit");
      }
      if (dl > dh) return Err("empty range");
      o.lo = dl;
      o.hi = dh;
    }
    if (kind == "choice") {
      const std::vector<std::string> list = SplitWords(w[3]);
      if (list.size() < 2 || list.size() > 8) return Err("a list needs 2 to 8 words");
      for (const std::string& x : list)
        if (!ValidName(x)) return Err("bad word in list");
      o.words = w[3];
    }
    std::string canon, why;
    if (!CanonOption(o, w[2], canon, why)) return Err("bad default");
    o.def = canon;
    o.value = canon;
    opts_.push_back(o);
    undo_.clear();
    redo_.clear();
    return "ok";
  }

  static std::vector<std::string> SplitWords(const std::string& s) {
    std::vector<std::string> out;
    std::string cur;
    for (char c : s) {
      if (c == '|') {
        out.push_back(cur);
        cur.clear();
      } else {
        cur += c;
      }
    }
    out.push_back(cur);
    return out;
  }

  std::vector<Opt> opts_;
  std::string picked_;
  std::vector<std::vector<std::string>> undo_, redo_;
};

}  // namespace dino8::kernel::censuseightythree
