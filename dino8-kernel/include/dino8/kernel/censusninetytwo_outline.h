#pragma once

// Instance tree with an outliner view (namespace dino8::kernel::censusninetytwo_outline): groups, components and plain geometry arranged in a tree,
// each with a name, a 3 x 4 placement (three local axes and an origin, in the space of the parent), local points, and the outliner flags
// expanded, hidden, locked and glued. One-line text commands change it; every command either succeeds or is refused with a message that starts
// with the command name; a refused command changes nothing and records nothing. Commands that change the model are recorded as one undo step
// each; view commands (edit context, expand, collapse, rows, filter) are not.
//
//   add <kind> <name> <parent>         kind group|component|edge|face; parent 0 or the id of a group or a component; ids count from 1
//   point <id> <x> <y> <z>             a local point on a group or component
//   linear <id> <9 reals>              the three local axes, one after the other, of a group or component
//   place <id> <x> <y> <z>             the origin
//   flip_group <id> <red|green|blue>   mirror a group along its own x, y or z axis (the axis vector is negated, the origin stays)
//   flip_component <id> <red|green|blue>   the same for a component
//   change_axes <id> <x> <y> <z>       move the origin of a group or component, local points change so the geometry stays where it is
//   glue <id> / unglue <id>            set or clear the glued flag of a component
//   toggle_hidden <id> / toggle_locked <id>
//   edit_component <id> / close        enter a component for editing (a locked one is refused), leave the innermost edit context
//   collapse_all / expand_all          fold or open every node that has children
//   rows                               the rows the outliner shows: "id:depth" pairs, depth-first
//   filter <text>                      the rows of the nodes whose name contains the text (any case) and of their ancestors
//   undo / redo

#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace dino8::kernel::censusninetytwo_outline {

struct Reply {
  bool ok = false;
  std::string message;
};

struct Node {
  int id = 0;
  std::string kind;
  std::string name;
  int parent = 0;
  bool expanded = true, hidden = false, locked = false, glued = false;
  std::array<double, 12> m{{1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0}};   // axes x, y, z, then origin
  std::vector<std::array<double, 3>> pts;
};

inline bool HoldsChildren(const std::string& k) { return k == "group" || k == "component"; }

inline bool GoodName(const std::string& n) {
  if (n.empty() || n.size() > 32) return false;
  for (char c : n)
    if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '-')) return false;
  return true;
}

inline std::string LowerAscii(std::string s) {
  for (char& c : s)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return s;
}

// A real number of plain decimal text with at most 20 characters and an absolute value of at most 1e9.
inline bool ParseReal(const std::string& t, double& out) {
  out = 0.0;
  if (t.empty() || t.size() > 20) return false;
  for (char c : t)
    if (!(std::isdigit(static_cast<unsigned char>(c)) || c == '-' || c == '+' || c == '.' || c == 'e' || c == 'E')) return false;
  char* end = nullptr;
  const double v = std::strtod(t.c_str(), &end);
  if (end != t.c_str() + t.size() || !std::isfinite(v) || std::fabs(v) > 1e9) return false;
  out = v;
  return true;
}

inline bool ParseId(const std::string& t, int& out) {
  out = 0;
  if (t.empty() || t.size() > 6) return false;
  for (char c : t)
    if (c < '0' || c > '9') return false;
  out = std::atoi(t.c_str());
  return true;
}

// A real as text: nine significant digits, a value below 5e-10 in size written as 0.
inline std::string Num(double v) {
  if (std::fabs(v) < 5e-10) return "0";
  char b[40];
  std::snprintf(b, sizeof b, "%.9g", v);
  return b;
}

class Model {
 public:
  Reply Run(const std::string& line) {
    const std::vector<std::string> w = Words(line);
    if (w.empty()) return {false, "empty command"};
    const std::vector<Node> before = nodes_;
    const Reply r = Dispatch(w);
    if (r.ok && IsRecorded(w[0])) {
      undo_.push_back(before);
      redo_.clear();
    }
    return r;
  }

  size_t UndoDepth() const { return undo_.size(); }
  size_t RedoDepth() const { return redo_.size(); }

  // One line per node in id order and one line for the edit context: two models with equal text are equal in every field.
  std::string Dump() const {
    std::string o;
    for (const Node& n : nodes_) {
      o += "node " + std::to_string(n.id) + " " + n.kind + " " + n.name + " parent=" + std::to_string(n.parent) + " expanded=" + (n.expanded ? "1" : "0") +
           " hidden=" + (n.hidden ? "1" : "0") + " locked=" + (n.locked ? "1" : "0") + " glued=" + (n.glued ? "1" : "0") + " m=";
      for (size_t i = 0; i < 12; ++i) o += (i ? "," : "") + Num(n.m.at(i));
      o += " pts=";
      if (n.pts.empty()) o += "-";
      for (size_t i = 0; i < n.pts.size(); ++i) o += (i ? ";" : "") + Num(n.pts[i][0]) + "," + Num(n.pts[i][1]) + "," + Num(n.pts[i][2]);
      o += "\n";
    }
    o += "context ";
    if (context_.empty()) o += "-";
    for (size_t i = 0; i < context_.size(); ++i) o += (i ? "," : "") + std::to_string(context_[i]);
    o += "\n";
    return o;
  }

  // Loads text written by Dump; false and no change when any line is malformed.
  bool Load(const std::string& text) {
    std::vector<Node> ns;
    std::vector<int> ctx;
    size_t pos = 0;
    while (pos < text.size()) {
      size_t nl = text.find('\n', pos);
      if (nl == std::string::npos) nl = text.size();
      const std::vector<std::string> w = Words(text.substr(pos, nl - pos));
      pos = nl + 1;
      if (w.empty()) continue;
      if (w[0] == "context" && w.size() == 2) {
        if (w[1] != "-")
          for (const std::string& s : Split(w[1], ',')) {
            int v;
            if (!ParseId(s, v)) return false;
            ctx.push_back(v);
          }
        continue;
      }
      if (w[0] != "node" || w.size() != 11) return false;
      Node n;
      if (!ParseId(w[1], n.id) || !ParseId(Tail(w[4], "parent="), n.parent)) return false;
      n.kind = w[2];
      n.name = w[3];
      if (!Flag(w[5], "expanded=", n.expanded) || !Flag(w[6], "hidden=", n.hidden) || !Flag(w[7], "locked=", n.locked) || !Flag(w[8], "glued=", n.glued)) return false;
      const std::vector<std::string> mv = Split(Tail(w[9], "m="), ',');
      if (mv.size() != 12) return false;
      for (size_t i = 0; i < 12; ++i)
        if (!ParseReal(mv[i], n.m.at(i))) return false;
      const std::string pv = Tail(w[10], "pts=");
      if (pv != "-")
        for (const std::string& p : Split(pv, ';')) {
          const std::vector<std::string> c = Split(p, ',');
          std::array<double, 3> a{};
          if (c.size() != 3 || !ParseReal(c[0], a[0]) || !ParseReal(c[1], a[1]) || !ParseReal(c[2], a[2])) return false;
          n.pts.push_back(a);
        }
      // ids grow from 1 and a parent is a node that came earlier (or 0), as in every model the commands build; text that says otherwise is refused
      if (n.id == 0 || (!ns.empty() && n.id <= ns.back().id)) return false;
      if (n.parent != 0 && !Holds(ns, n.parent)) return false;
      ns.push_back(n);
    }
    nodes_ = ns;
    context_ = ctx;
    return true;
  }

 private:
  std::vector<Node> nodes_;
  std::vector<int> context_;
  std::vector<std::vector<Node>> undo_, redo_;

  static bool Holds(const std::vector<Node>& ns, int id) {
    for (const Node& q : ns)
      if (q.id == id) return true;
    return false;
  }
  static std::vector<std::string> Words(const std::string& s) {
    std::vector<std::string> w;
    std::string cur;
    for (char c : s) {
      if (c == ' ' || c == '\t') {
        if (!cur.empty()) w.push_back(cur);
        cur.clear();
      } else {
        cur += c;
      }
    }
    if (!cur.empty()) w.push_back(cur);
    return w;
  }
  static std::vector<std::string> Split(const std::string& s, char sep) {
    std::vector<std::string> o;
    std::string cur;
    for (char c : s) {
      if (c == sep) {
        o.push_back(cur);
        cur.clear();
      } else {
        cur += c;
      }
    }
    o.push_back(cur);
    return o;
  }
  static bool Flag(const std::string& s, const std::string& prefix, bool& out) {
    const std::string v = Tail(s, prefix);
    if (v != "0" && v != "1") return false;
    out = v == "1";
    return true;
  }
  static std::string Tail(const std::string& s, const std::string& prefix) { return s.compare(0, prefix.size(), prefix) == 0 ? s.substr(prefix.size()) : "?"; }
  static bool IsRecorded(const std::string& c) {
    static const char* const names[] = {"add", "point", "linear", "place", "flip_group", "flip_component", "change_axes", "glue", "unglue", "toggle_hidden", "toggle_locked"};
    for (const char* s : names)
      if (c == s) return true;
    return false;
  }
  static Reply Refuse(const std::string& cmd, const std::string& why) { return {false, cmd + ": " + why}; }
  static Reply Done(const std::string& cmd) { return {true, cmd + ": done"}; }

  Node* Find(int id) {
    for (Node& n : nodes_)
      if (n.id == id) return &n;
    return nullptr;
  }
  const Node* FindC(int id) const {
    for (const Node& n : nodes_)
      if (n.id == id) return &n;
    return nullptr;
  }
  bool HasChildren(int id) const {
    for (const Node& n : nodes_)
      if (n.parent == id) return true;
    return false;
  }
  // Finds the node named by word 1 and checks the word count; sets the refusal otherwise.
  Node* Target(const std::vector<std::string>& w, size_t words, Reply& refusal) {
    if (w.size() != words) {
      refusal = Refuse(w[0], "wrong number of arguments");
      return nullptr;
    }
    int id;
    if (!ParseId(w[1], id)) {
      refusal = Refuse(w[0], "bad id " + w[1]);
      return nullptr;
    }
    Node* n = Find(id);
    if (!n) refusal = Refuse(w[0], "no node " + w[1]);
    return n;
  }

  Reply Dispatch(const std::vector<std::string>& w) {
    const std::string& c = w[0];
    if (c == "add") return Add(w);
    if (c == "point") return Point(w);
    if (c == "linear") return Linear(w);
    if (c == "place") return Place(w);
    if (c == "flip_group") return Flip(w, "group");
    if (c == "flip_component") return Flip(w, "component");
    if (c == "change_axes") return ChangeAxes(w);
    if (c == "glue" || c == "unglue") return Glue(w, c == "glue");
    if (c == "toggle_hidden" || c == "toggle_locked") return Toggle(w, c == "toggle_locked");
    if (c == "edit_component") return Edit(w);
    if (c == "close") return Close(w);
    if (c == "collapse_all" || c == "expand_all") return FoldAll(w, c == "expand_all");
    if (c == "rows") return Rows(w);
    if (c == "filter") return Filter(w);
    if (c == "undo" || c == "redo") return UndoRedo(w, c == "undo");
    return {false, "unknown command " + c};
  }

  Reply Add(const std::vector<std::string>& w) {
    if (w.size() != 4) return Refuse("add", "needs a kind, a name and a parent");
    if (w[1] != "group" && w[1] != "component" && w[1] != "edge" && w[1] != "face") return Refuse("add", "unknown kind " + w[1]);
    if (!GoodName(w[2])) return Refuse("add", "bad name " + w[2]);
    int parent;
    if (!ParseId(w[3], parent)) return Refuse("add", "bad parent " + w[3]);
    if (parent != 0) {
      const Node* p = FindC(parent);
      if (!p) return Refuse("add", "no node " + w[3]);
      if (!HoldsChildren(p->kind)) return Refuse("add", "parent " + w[3] + " cannot hold children");
    }
    Node n;
    n.id = nodes_.empty() ? 1 : nodes_.back().id + 1;
    n.kind = w[1];
    n.name = w[2];
    n.parent = parent;
    nodes_.push_back(n);
    return Done("add");
  }
  Reply Point(const std::vector<std::string>& w) {
    Reply r;
    Node* n = Target(w, 5, r);
    if (!n) return r;
    if (!HoldsChildren(n->kind)) return Refuse("point", "node " + w[1] + " is not a group or component");
    std::array<double, 3> p{};
    for (size_t i = 0; i < 3; ++i)
      if (!ParseReal(w[2 + i], p[i])) return Refuse("point", "bad number " + w[2 + i]);
    n->pts.push_back(p);
    return Done("point");
  }
  Reply Linear(const std::vector<std::string>& w) {
    Reply r;
    Node* n = Target(w, 11, r);
    if (!n) return r;
    if (!HoldsChildren(n->kind)) return Refuse("linear", "node " + w[1] + " is not a group or component");
    std::array<double, 9> v{};
    for (size_t i = 0; i < 9; ++i)
      if (!ParseReal(w[2 + i], v.at(i))) return Refuse("linear", "bad number " + w[2 + i]);
    for (size_t i = 0; i < 9; ++i) n->m.at(i) = v.at(i);
    return Done("linear");
  }
  Reply Place(const std::vector<std::string>& w) {
    Reply r;
    Node* n = Target(w, 5, r);
    if (!n) return r;
    if (!HoldsChildren(n->kind)) return Refuse("place", "node " + w[1] + " is not a group or component");
    std::array<double, 3> v{};
    for (size_t i = 0; i < 3; ++i)
      if (!ParseReal(w[2 + i], v.at(i))) return Refuse("place", "bad number " + w[2 + i]);
    for (size_t i = 0; i < 3; ++i) n->m.at(9 + i) = v.at(i);
    return Done("place");
  }
  Reply Flip(const std::vector<std::string>& w, const std::string& kind) {
    Reply r;
    Node* n = Target(w, 3, r);
    if (!n) return r;
    if (n->kind != kind) return Refuse(w[0], "node " + w[1] + " is not a " + kind);
    int axis = -1;
    if (w[2] == "red") axis = 0;
    if (w[2] == "green") axis = 1;
    if (w[2] == "blue") axis = 2;
    if (axis < 0) return Refuse(w[0], "unknown axis " + w[2]);
    if (n->locked) return Refuse(w[0], "node " + w[1] + " is locked");
    for (size_t i = 0; i < 3; ++i) n->m.at(3 * static_cast<size_t>(axis) + i) = -n->m.at(3 * static_cast<size_t>(axis) + i);
    return Done(w[0]);
  }
  Reply ChangeAxes(const std::vector<std::string>& w) {
    Reply r;
    Node* n = Target(w, 5, r);
    if (!n) return r;
    if (!HoldsChildren(n->kind)) return Refuse("change_axes", "node " + w[1] + " is not a group or component");
    std::array<double, 3> o{};
    for (size_t i = 0; i < 3; ++i)
      if (!ParseReal(w[2 + i], o.at(i))) return Refuse("change_axes", "bad number " + w[2 + i]);
    if (n->locked) return Refuse("change_axes", "node " + w[1] + " is locked");
    const double* a = n->m.data();   // columns a[0..2], a[3..5], a[6..8]
    // cofactors of the matrix with columns c0, c1, c2: the inverse has rows (c1 x c2, c2 x c0, c0 x c1) divided by the determinant
    const double r0[3] = {a[4] * a[8] - a[5] * a[7], a[5] * a[6] - a[3] * a[8], a[3] * a[7] - a[4] * a[6]};
    const double r1[3] = {a[7] * a[2] - a[8] * a[1], a[8] * a[0] - a[6] * a[2], a[6] * a[1] - a[7] * a[0]};
    const double r2[3] = {a[1] * a[5] - a[2] * a[4], a[2] * a[3] - a[0] * a[5], a[0] * a[4] - a[1] * a[3]};
    const double det = a[0] * r0[0] + a[1] * r0[1] + a[2] * r0[2];
    if (std::fabs(det) < 1e-9) return Refuse("change_axes", "the axes of node " + w[1] + " are flat");
    const double d[3] = {n->m[9] - o[0], n->m[10] - o[1], n->m[11] - o[2]};   // old origin minus new origin
    const double s[3] = {(r0[0] * d[0] + r0[1] * d[1] + r0[2] * d[2]) / det, (r1[0] * d[0] + r1[1] * d[1] + r1[2] * d[2]) / det,
                         (r2[0] * d[0] + r2[1] * d[1] + r2[2] * d[2]) / det};
    for (std::array<double, 3>& p : n->pts)
      for (size_t i = 0; i < 3; ++i) p.at(i) += s[i];
    for (size_t i = 0; i < 3; ++i) n->m.at(9 + i) = o.at(i);
    return Done("change_axes");
  }
  Reply Glue(const std::vector<std::string>& w, bool on) {
    Reply r;
    Node* n = Target(w, 2, r);
    if (!n) return r;
    if (n->kind != "component") return Refuse(w[0], "node " + w[1] + " is not a component");
    if (n->glued == on) return Refuse(w[0], std::string("node ") + w[1] + (on ? " is already glued" : " is not glued"));
    n->glued = on;
    return Done(w[0]);
  }
  Reply Toggle(const std::vector<std::string>& w, bool lock) {
    Reply r;
    Node* n = Target(w, 2, r);
    if (!n) return r;
    if (lock)
      n->locked = !n->locked;
    else
      n->hidden = !n->hidden;
    return Done(w[0]);
  }
  Reply Edit(const std::vector<std::string>& w) {
    Reply r;
    Node* n = Target(w, 2, r);
    if (!n) return r;
    if (n->kind != "component") return Refuse("edit_component", "node " + w[1] + " is not a component");
    if (n->locked) return Refuse("edit_component", "node " + w[1] + " is locked");
    const int want = context_.empty() ? 0 : context_.back();
    if (n->parent != want) return Refuse("edit_component", "node " + w[1] + " is not directly inside the current edit context");
    context_.push_back(n->id);
    return Done("edit_component");
  }
  Reply Close(const std::vector<std::string>& w) {
    if (w.size() != 1) return Refuse("close", "takes no arguments");
    if (context_.empty()) return Refuse("close", "no group or component is open");
    context_.pop_back();
    return Done("close");
  }
  Reply FoldAll(const std::vector<std::string>& w, bool open) {
    if (w.size() != 1) return Refuse(w[0], "takes no arguments");
    for (Node& n : nodes_)
      if (HasChildren(n.id)) n.expanded = open;
    return Done(w[0]);
  }
  // depth-first rows; a node is walked into only when requested by the callback
  void Walk(int parent, int depth, bool respect_fold, const std::vector<bool>* keep, std::string& out) const {
    for (const Node& n : nodes_) {
      if (n.parent != parent) continue;
      if (keep && !keep->at(static_cast<size_t>(n.id))) continue;
      out += (out.empty() ? "" : ",") + std::to_string(n.id) + ":" + std::to_string(depth);
      if (!respect_fold || n.expanded) Walk(n.id, depth + 1, respect_fold, keep, out);
    }
  }
  Reply Rows(const std::vector<std::string>& w) {
    if (w.size() != 1) return Refuse("rows", "takes no arguments");
    std::string out;
    Walk(0, 0, true, nullptr, out);
    return {true, "rows: " + (out.empty() ? std::string("-") : out)};
  }
  Reply Filter(const std::vector<std::string>& w) {
    if (w.size() != 2) return Refuse("filter", "needs one search text");
    const std::string key = LowerAscii(w[1]);
    int top = 0;
    for (const Node& n : nodes_) top = n.id > top ? n.id : top;
    std::vector<bool> keep(static_cast<size_t>(top) + 1, false);
    for (const Node& n : nodes_) {
      if (LowerAscii(n.name).find(key) == std::string::npos) continue;
      for (int id = n.id; id != 0; id = FindC(id)->parent) keep.at(static_cast<size_t>(id)) = true;
    }
    std::string out;
    Walk(0, 0, false, &keep, out);
    return {true, "filter: " + (out.empty() ? std::string("-") : out)};
  }
  Reply UndoRedo(const std::vector<std::string>& w, bool undo) {
    if (w.size() != 1) return Refuse(w[0], "takes no arguments");
    std::vector<std::vector<Node>>& from = undo ? undo_ : redo_;
    std::vector<std::vector<Node>>& to = undo ? redo_ : undo_;
    if (from.empty()) return Refuse(w[0], undo ? "nothing to undo" : "nothing to redo");
    to.push_back(nodes_);
    nodes_ = from.back();
    from.pop_back();
    return Done(w[0]);
  }
};

}  // namespace dino8::kernel::censusninetytwo_outline
