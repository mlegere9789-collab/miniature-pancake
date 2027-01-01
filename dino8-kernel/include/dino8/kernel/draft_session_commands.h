#pragma once

// Draft session commands with undo (namespace dino8::kernel::draftsession): a small own document of drawn elements (lines, rectangles, circles, ellipses),
// groups, saved selections, element types, a schedule table and a zoom history, changed by one-line text commands. Every command either succeeds or is
// refused with a message that starts with the command name; a refused command changes nothing and records nothing. Commands that change the stored
// document are one undo step each; selections, the temporary hide state, the clipboard and the zoom are not part of the document and no undo step.
// Coordinates and sizes are whole numbers of at most 9 digits with an absolute value of at most 99999, so every product stays far from overflow.

#include <algorithm>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace dino8::kernel::draftsession {

struct Reply {
  bool ok = false;
  std::string message;   // "<command>: <answer or reason>"
};

struct Element {
  int id = 0;
  int kind = 0;   // 0 line, 1 rectangle, 2 circle, 3 ellipse
  long long a = 0, b = 0, c = 0, d = 0;
  bool hidden = false;
  int group = 0;
};
struct Group {
  int id = 0;
  std::string kind;   // "model" or "detail"
  std::vector<int> members;
};
struct Saved {
  std::string name;
  std::vector<int> ids;
};
struct State {
  std::vector<Element> els;
  std::vector<Group> groups;
  std::vector<Saved> saved;
  std::vector<std::string> types{"Default"};
  std::vector<std::string> cols{"Mark", "Count"};
  std::vector<char> col_hidden{0, 0};
  std::vector<std::vector<std::string>> rows;
  int next_el = 1, next_grp = 1;
};
using Zoom = std::pair<long long, long long>;   // numerator, denominator of the zoom factor

constexpr long long kLimit = 99999;
constexpr int kMaxTypes = 10, kMaxColumns = 8, kMaxRows = 20, kMaxSaved = 8;
constexpr long long kViewW = 1000, kViewH = 600, kZoomFloorDen = 1024;

// On failure the value of 'out' is not set; every caller reads it only after a success.
inline bool ParseInt(const std::string& t, long long& out) {
  size_t i = (!t.empty() && t[0] == '-') ? 1 : 0;
  if (i >= t.size() || t.size() - i > 9) return false;
  for (size_t k = i; k < t.size(); ++k)
    if (t[k] < '0' || t[k] > '9') return false;
  out = std::atoll(t.c_str());
  return true;
}
inline bool InRange(long long a) { return a >= -kLimit && a <= kLimit; }
inline long long Gcd(long long a, long long b) {
  while (b != 0) {
    const long long t = a % b;
    a = b;
    b = t;
  }
  return a;
}
inline std::string Lower(std::string s) {
  for (char& c : s)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return s;
}
inline bool GoodName(const std::string& n) {
  if (n.empty() || n.size() > 32) return false;
  for (char c : n)
    if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '-')) return false;
  return true;
}
inline bool GoodCellText(const std::string& n) {
  if (n.empty() || n.size() > 16) return false;
  for (char c : n)
    if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '-' || c == '.')) return false;
  return true;
}
inline std::string Join(const std::vector<std::string>& v, const char* sep) {
  std::string o;
  for (size_t i = 0; i < v.size(); ++i) o += (i ? sep : "") + v[i];
  return o;
}
inline std::string IdList(const std::vector<int>& v) {
  if (v.empty()) return "-";
  std::string o;
  for (size_t i = 0; i < v.size(); ++i) o += (i ? "," : "") + std::to_string(v[i]);
  return o;
}
inline std::string ZoomText(const Zoom& z) { return z.second == 1 ? std::to_string(z.first) : std::to_string(z.first) + "/" + std::to_string(z.second); }

class Session {
 public:
  Reply Run(const std::string& line) {
    std::vector<std::string> w;
    size_t pos = 0;
    for (;;) {
      const size_t sp = line.find(' ', pos);
      if (sp == std::string::npos) {
        w.push_back(line.substr(pos));
        break;
      }
      w.push_back(line.substr(pos, sp - pos));
      pos = sp + 1;
    }
    const std::string cmd = w[0];
    if (cmd.empty()) return Fail("(empty)", "empty command");
    for (const std::string& t : w)
      if (t.empty()) return Fail(cmd, "empty word");
    w.erase(w.begin());
    return Dispatch(cmd, w);
  }

  size_t UndoDepth() const { return undo_.size(); }
  size_t RedoDepth() const { return redo_.size(); }

  // The text of the whole session: the stored document, then the selections, the temporary state, the clipboard and the zoom.
  std::string Dump() const {
    std::string o;
    for (const Element& e : s_.els) {
      static const char* const names[] = {"line", "rect", "circle", "ellipse"};
      o += "element " + std::to_string(e.id) + " " + names[e.kind] + " " + std::to_string(e.a) + " " + std::to_string(e.b) + " " + std::to_string(e.c) + " " +
           std::to_string(e.d) + " hidden=" + (e.hidden ? "1" : "0") + " group=" + std::to_string(e.group) + "\n";
    }
    for (const Group& g : s_.groups) o += "group " + std::to_string(g.id) + " " + g.kind + " " + IdList(g.members) + "\n";
    for (const Saved& v : s_.saved) o += "saved " + v.name + " " + IdList(v.ids) + "\n";
    o += "types " + Join(s_.types, ",") + "\n";
    std::string hid;
    for (size_t i = 0; i < s_.col_hidden.size(); ++i) hid += s_.col_hidden[i] ? "1" : "0";
    o += "columns " + Join(s_.cols, ",") + " hidden=" + hid + "\n";
    for (const std::vector<std::string>& r : s_.rows) o += "row " + Join(r, "|") + "\n";
    o += "selection " + IdList(Live(sel_)) + "\n";
    o += "previous " + IdList(Live(prev_)) + "\n";
    static const char* const modes[] = {"none", "hide", "isolate"};
    o += std::string("temporary ") + modes[temp_mode_] + " " + IdList(Live(temp_ids_)) + "\n";
    o += "visible " + std::to_string(Visible().size()) + "\n";
    o += "clipboard " + std::to_string(clip_.size()) + "\n";
    o += "view " + ZoomText(zoom_) + " back=" + std::to_string(back_.size()) + " forward=" + std::to_string(fwd_.size()) + "\n";
    return o;
  }

 private:
  State s_;
  std::vector<int> sel_, prev_, temp_ids_;
  int temp_mode_ = 0;   // 0 none, 1 hide, 2 isolate
  std::vector<Element> clip_;
  Zoom zoom_{1, 1};
  std::vector<Zoom> back_, fwd_;
  std::vector<State> undo_, redo_;

  static Reply Fail(const std::string& cmd, const std::string& why) { return {false, cmd + ": " + why}; }
  static Reply Done(const std::string& cmd, const std::string& text) { return {true, cmd + ": " + text}; }

  void Record(const State& before) {
    undo_.push_back(before);
    redo_.clear();
  }
  const Element* Find(int id) const {
    const auto it = std::find_if(s_.els.begin(), s_.els.end(), [id](const Element& e) { return e.id == id; });
    return it == s_.els.end() ? nullptr : &*it;
  }
  Element* Find(int id) {
    const auto it = std::find_if(s_.els.begin(), s_.els.end(), [id](const Element& e) { return e.id == id; });
    return it == s_.els.end() ? nullptr : &*it;
  }
  std::vector<int> Live(const std::vector<int>& v) const {
    std::vector<int> o;
    for (int id : v)
      if (Find(id) != nullptr) o.push_back(id);
    return o;
  }
  // The ids of the elements that are neither hidden nor hidden or left out by the temporary state.
  std::vector<int> Visible() const {
    std::vector<int> o;
    const std::vector<int> t = Live(temp_ids_);
    for (const Element& e : s_.els) {
      if (e.hidden) continue;
      const bool in = std::find(t.begin(), t.end(), e.id) != t.end();
      if (temp_mode_ == 1 && in) continue;
      if (temp_mode_ == 2 && !in) continue;
      o.push_back(e.id);
    }
    return o;
  }
  void SetSelection(const std::vector<int>& now) {
    prev_ = Live(sel_);
    sel_ = now;
  }
  static bool Ints(const std::vector<std::string>& w, size_t from, std::vector<long long>& out) {
    for (size_t i = from; i < w.size(); ++i) {
      long long v;
      if (!ParseInt(w[i], v)) return false;
      out.push_back(v);
    }
    return true;
  }
  // Checks arity and whole numbers; on failure the refusal is returned through 'bad'.
  static bool Args(const std::string& cmd, const std::vector<std::string>& w, size_t n, const char* usage, std::vector<long long>& v, Reply& bad) {
    if (w.size() != n) {
      bad = Fail(cmd, std::string("expects ") + usage);
      return false;
    }
    if (!Ints(w, 0, v)) {
      bad = Fail(cmd, "the arguments must be whole numbers of at most 9 digits");
      return false;
    }
    return true;
  }
  int NewElement(int kind, long long a, long long b, long long c, long long d) {
    Element e;
    e.id = s_.next_el++;
    e.kind = kind;
    e.a = a;
    e.b = b;
    e.c = c;
    e.d = d;
    s_.els.push_back(e);
    return e.id;
  }
  static bool NameTaken(const std::vector<std::string>& list, const std::string& n, size_t skip) {
    for (size_t i = 0; i < list.size(); ++i)
      if (i != skip && Lower(list[i]) == Lower(n)) return true;
    return false;
  }

  Reply Dispatch(const std::string& cmd, const std::vector<std::string>& w) {
    std::vector<long long> v;
    Reply bad;
    if (cmd == "undo" || cmd == "u" || cmd == "redo") {
      if (!w.empty()) return Fail(cmd, "takes no arguments");
      const bool redoing = cmd == "redo";
      std::vector<State>& from = redoing ? redo_ : undo_;
      std::vector<State>& to = redoing ? undo_ : redo_;
      if (from.empty()) return Fail(cmd, redoing ? "nothing to redo" : "nothing to undo");
      to.push_back(s_);
      s_ = from.back();
      from.pop_back();
      return Done(cmd, std::string("step ") + std::to_string(redoing ? undo_.size() : undo_.size() + 1) + (redoing ? " redone" : " undone"));
    }
    if (cmd == "line" || cmd == "rect") {
      if (!Args(cmd, w, 4, "x1 y1 x2 y2", v, bad)) return bad;
      for (long long x : v)
        if (!InRange(x)) return Fail(cmd, "coordinate out of range");
      const long long dx = v[2] - v[0], dy = v[3] - v[1];
      if (cmd == "line") {
        if (dx == 0 && dy == 0) return Fail(cmd, "the end points coincide");
        const State before = s_;
        const int id = NewElement(0, v[0], v[1], v[2], v[3]);
        Record(before);
        return Done(cmd, "element " + std::to_string(id) + " length2 " + std::to_string(dx * dx + dy * dy));
      }
      if (dx == 0 || dy == 0) return Fail(cmd, "the corners must differ in both coordinates");
      const State before = s_;
      const int id = NewElement(1, v[0], v[1], v[2], v[3]);
      Record(before);
      return Done(cmd, "element " + std::to_string(id) + " area " + std::to_string(std::llabs(dx) * std::llabs(dy)) + " perimeter " +
                           std::to_string(2 * (std::llabs(dx) + std::llabs(dy))));
    }
    if (cmd == "circle") {
      if (!Args(cmd, w, 3, "x y r", v, bad)) return bad;
      if (!InRange(v[0]) || !InRange(v[1]) || !InRange(v[2])) return Fail(cmd, "coordinate out of range");
      if (v[2] <= 0) return Fail(cmd, "the radius must be positive");
      const State before = s_;
      const int id = NewElement(2, v[0], v[1], v[2], 0);
      Record(before);
      return Done(cmd, "element " + std::to_string(id) + " area_pi " + std::to_string(v[2] * v[2]));
    }
    if (cmd == "ellipse") {
      if (!Args(cmd, w, 4, "x y a b", v, bad)) return bad;
      for (long long x : v)
        if (!InRange(x)) return Fail(cmd, "coordinate out of range");
      if (v[2] <= 0 || v[3] <= 0) return Fail(cmd, "both semi-axes must be positive");
      const State before = s_;
      const int id = NewElement(3, v[0], v[1], v[2], v[3]);
      Record(before);
      return Done(cmd, "element " + std::to_string(id) + " area_pi " + std::to_string(v[2] * v[3]) + " major " + std::to_string(std::max(v[2], v[3])));
    }
    if (cmd == "select") {
      if (w.empty()) return Fail(cmd, "expects element numbers or none");
      std::vector<int> ids;
      if (!(w.size() == 1 && w[0] == "none")) {
        if (!Ints(w, 0, v)) return Fail(cmd, "the arguments must be whole numbers of at most 9 digits");
        for (long long x : v) {
          if (x < 1 || Find(static_cast<int>(x)) == nullptr) return Fail(cmd, "element " + std::to_string(x) + " does not exist");
          ids.push_back(static_cast<int>(x));
        }
        std::sort(ids.begin(), ids.end());
        ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
      }
      SetSelection(ids);
      return Done(cmd, std::to_string(ids.size()) + " elements selected");
    }
    if (cmd == "select_prev") {
      if (!w.empty()) return Fail(cmd, "takes no arguments");
      const std::vector<int> p = Live(prev_);
      if (p.empty()) return Fail(cmd, "no earlier selection");
      SetSelection(p);
      return Done(cmd, std::to_string(p.size()) + " elements selected");
    }
    if (cmd == "savesel" || cmd == "loadsel") {
      if (w.size() != 1) return Fail(cmd, "expects a name");
      if (!GoodName(w[0])) return Fail(cmd, "the name must be 1 to 32 letters, digits, underscore or minus");
      if (cmd == "savesel") {
        const std::vector<int> now = Live(sel_);
        if (now.empty()) return Fail(cmd, "nothing is selected");
        const auto it = std::find_if(s_.saved.begin(), s_.saved.end(), [&](const Saved& x) { return x.name == w[0]; });
        if (it == s_.saved.end() && static_cast<int>(s_.saved.size()) >= kMaxSaved) return Fail(cmd, "at most 8 saved selections");
        const State before = s_;
        if (it == s_.saved.end())
          s_.saved.push_back({w[0], now});
        else
          it->ids = now;
        Record(before);
        return Done(cmd, w[0] + " holds " + std::to_string(now.size()) + " elements");
      }
      const auto it = std::find_if(s_.saved.begin(), s_.saved.end(), [&](const Saved& x) { return x.name == w[0]; });
      if (it == s_.saved.end()) return Fail(cmd, "no saved selection " + w[0]);
      const std::vector<int> now = Live(it->ids);
      if (now.empty()) return Fail(cmd, "the saved selection has no elements left");
      SetSelection(now);
      return Done(cmd, std::to_string(now.size()) + " elements selected");
    }
    if (cmd == "model_group" || cmd == "detail_group") {
      if (w.size() < 2) return Fail(cmd, "expects at least two element numbers");
      if (!Ints(w, 0, v)) return Fail(cmd, "the arguments must be whole numbers of at most 9 digits");
      std::vector<int> ids;
      for (long long x : v) {
        const Element* e = x < 1 ? nullptr : Find(static_cast<int>(x));
        if (e == nullptr) return Fail(cmd, "element " + std::to_string(x) + " does not exist");
        if (std::find(ids.begin(), ids.end(), e->id) != ids.end()) return Fail(cmd, "element " + std::to_string(x) + " is listed twice");
        if (e->group != 0) return Fail(cmd, "element " + std::to_string(x) + " already belongs to a group");
        ids.push_back(e->id);
      }
      std::sort(ids.begin(), ids.end());
      const State before = s_;
      Group g;
      g.id = s_.next_grp++;
      g.kind = cmd == "model_group" ? "model" : "detail";
      g.members = ids;
      for (int id : ids) Find(id)->group = g.id;
      s_.groups.push_back(g);
      Record(before);
      return Done(cmd, "group " + std::to_string(g.id) + " of " + std::to_string(ids.size()) + " elements");
    }
    if (cmd == "ungroup") {
      if (!Args(cmd, w, 1, "a group number", v, bad)) return bad;
      const auto it = std::find_if(s_.groups.begin(), s_.groups.end(), [&](const Group& g) { return g.id == v[0]; });
      if (it == s_.groups.end()) return Fail(cmd, "group " + std::to_string(v[0]) + " does not exist");
      const State before = s_;
      const size_t n = it->members.size();
      for (int id : it->members) Find(id)->group = 0;
      s_.groups.erase(s_.groups.begin() + (it - s_.groups.begin()));
      Record(before);
      return Done(cmd, "group " + std::to_string(v[0]) + " released " + std::to_string(n) + " elements");
    }
    if (cmd == "hide") {
      if (!w.empty()) return Fail(cmd, "takes no arguments");
      const std::vector<int> now = Live(sel_);
      if (now.empty()) return Fail(cmd, "nothing is selected");
      for (int id : now)
        if (Find(id)->hidden) return Fail(cmd, "element " + std::to_string(id) + " is already hidden");
      const State before = s_;
      for (int id : now) Find(id)->hidden = true;
      Record(before);
      return Done(cmd, std::to_string(now.size()) + " elements hidden");
    }
    if (cmd == "temp_hide" || cmd == "temp_isolate") {
      if (!w.empty()) return Fail(cmd, "takes no arguments");
      const std::vector<int> now = Live(sel_);
      if (now.empty()) return Fail(cmd, "nothing is selected");
      temp_mode_ = cmd == "temp_hide" ? 1 : 2;
      temp_ids_ = now;
      return Done(cmd, std::to_string(now.size()) + (temp_mode_ == 1 ? " elements hidden for now" : " elements isolated for now"));
    }
    if (cmd == "temp_reset" || cmd == "temp_apply") {
      if (!w.empty()) return Fail(cmd, "takes no arguments");
      if (temp_mode_ == 0) return Fail(cmd, "no temporary hide or isolate is active");
      if (cmd == "temp_reset") {
        temp_mode_ = 0;
        temp_ids_.clear();
        return Done(cmd, "the temporary state is cleared");
      }
      const State before = s_;
      const std::vector<int> t = Live(temp_ids_);
      int count = 0;
      for (Element& e : s_.els) {
        const bool in = std::find(t.begin(), t.end(), e.id) != t.end();
        if (((temp_mode_ == 1 && in) || (temp_mode_ == 2 && !in)) && !e.hidden) {
          e.hidden = true;
          ++count;
        }
      }
      temp_mode_ = 0;
      temp_ids_.clear();
      Record(before);
      return Done(cmd, std::to_string(count) + " elements hidden");
    }
    if (cmd == "cut") {
      if (!w.empty()) return Fail(cmd, "takes no arguments");
      const std::vector<int> now = Live(sel_);
      if (now.empty()) return Fail(cmd, "nothing is selected");
      for (int id : now)
        if (Find(id)->group != 0) return Fail(cmd, "element " + std::to_string(id) + " belongs to a group");
      const State before = s_;
      clip_.clear();
      for (const Element& e : s_.els)
        if (std::find(now.begin(), now.end(), e.id) != now.end()) clip_.push_back(e);
      SetSelection({});
      s_.els.erase(std::remove_if(s_.els.begin(), s_.els.end(), [&](const Element& e) { return std::find(now.begin(), now.end(), e.id) != now.end(); }), s_.els.end());
      Record(before);
      return Done(cmd, std::to_string(now.size()) + " elements moved to the clipboard");
    }
    if (cmd == "paste") {
      if (!Args(cmd, w, 2, "dx dy", v, bad)) return bad;
      if (!InRange(v[0]) || !InRange(v[1])) return Fail(cmd, "offset out of range");
      if (clip_.empty()) return Fail(cmd, "the clipboard is empty");
      for (const Element& e : clip_) {
        // circles and ellipses keep their sizes; only the position (a, b) moves, for lines and rectangles both corners move
        const long long xs[2] = {e.a + v[0], e.kind <= 1 ? e.c + v[0] : e.a + v[0]};
        const long long ys[2] = {e.b + v[1], e.kind <= 1 ? e.d + v[1] : e.b + v[1]};
        for (int k = 0; k < 2; ++k)
          if (!InRange(xs[k]) || !InRange(ys[k])) return Fail(cmd, "coordinate out of range");
      }
      const State before = s_;
      std::vector<int> ids;
      for (const Element& e : clip_) {
        const bool corners = e.kind <= 1;
        ids.push_back(NewElement(e.kind, e.a + v[0], e.b + v[1], corners ? e.c + v[0] : e.c, corners ? e.d + v[1] : e.d));
      }
      SetSelection(ids);
      Record(before);
      return Done(cmd, std::to_string(ids.size()) + " elements from " + std::to_string(ids.front()));
    }
    if (cmd == "type_dup" || cmd == "type_rename") {
      if (w.size() != 2) return Fail(cmd, "expects the old and the new name");
      if (!GoodName(w[0]) || !GoodName(w[1])) return Fail(cmd, "a name must be 1 to 32 letters, digits, underscore or minus");
      const auto it = std::find(s_.types.begin(), s_.types.end(), w[0]);
      if (it == s_.types.end()) return Fail(cmd, "type " + w[0] + " does not exist");
      const size_t at = static_cast<size_t>(it - s_.types.begin());
      if (cmd == "type_dup") {
        if (NameTaken(s_.types, w[1], s_.types.size())) return Fail(cmd, "a type with that name exists");
        if (static_cast<int>(s_.types.size()) >= kMaxTypes) return Fail(cmd, "at most 10 types");
        const State before = s_;
        s_.types.push_back(w[1]);
        Record(before);
        return Done(cmd, w[1] + " from " + w[0]);
      }
      if (at == 0) return Fail(cmd, "the Default type cannot be renamed");
      if (w[0] == w[1]) return Fail(cmd, "the name is unchanged");
      if (NameTaken(s_.types, w[1], at)) return Fail(cmd, "a type with that name exists");
      const State before = s_;
      s_.types[at] = w[1];
      Record(before);
      return Done(cmd, w[0] + " is now " + w[1]);
    }
    if (cmd == "sched_row") {
      if (!w.empty()) return Fail(cmd, "takes no arguments");
      if (static_cast<int>(s_.rows.size()) >= kMaxRows) return Fail(cmd, "at most 20 rows");
      const State before = s_;
      s_.rows.push_back(std::vector<std::string>(s_.cols.size()));
      Record(before);
      return Done(cmd, "row " + std::to_string(s_.rows.size()));
    }
    if (cmd == "sched_col") {
      if (w.size() != 1) return Fail(cmd, "expects a name");
      if (!GoodName(w[0])) return Fail(cmd, "the name must be 1 to 32 letters, digits, underscore or minus");
      if (NameTaken(s_.cols, w[0], s_.cols.size())) return Fail(cmd, "a column with that name exists");
      if (static_cast<int>(s_.cols.size()) >= kMaxColumns) return Fail(cmd, "at most 8 columns");
      const State before = s_;
      s_.cols.push_back(w[0]);
      s_.col_hidden.push_back(0);
      for (std::vector<std::string>& r : s_.rows) r.push_back("");
      Record(before);
      return Done(cmd, "column " + std::to_string(s_.cols.size()) + " " + w[0]);
    }
    if (cmd == "sched_del_col" || cmd == "sched_hide") {
      if (!Args(cmd, w, 1, "a column number", v, bad)) return bad;
      if (v[0] < 1 || v[0] > static_cast<long long>(s_.cols.size())) return Fail(cmd, "no column " + std::to_string(v[0]));
      const size_t i = static_cast<size_t>(v[0] - 1);
      if (cmd == "sched_del_col") {
        if (s_.cols.size() == 1) return Fail(cmd, "the last column cannot be deleted");
        const State before = s_;
        const std::string name = s_.cols[i];
        s_.cols.erase(s_.cols.begin() + static_cast<long>(i));
        s_.col_hidden.erase(s_.col_hidden.begin() + static_cast<long>(i));
        for (std::vector<std::string>& r : s_.rows) r.erase(r.begin() + static_cast<long>(i));
        Record(before);
        return Done(cmd, "column " + std::to_string(v[0]) + " " + name + " removed");
      }
      if (s_.col_hidden[i]) return Fail(cmd, "column " + std::to_string(v[0]) + " is already hidden");
      int shown = 0;
      for (char h : s_.col_hidden) shown += h ? 0 : 1;
      if (shown == 1) return Fail(cmd, "a column must stay visible");
      const State before = s_;
      s_.col_hidden[i] = 1;
      Record(before);
      return Done(cmd, "column " + std::to_string(v[0]) + " hidden");
    }
    if (cmd == "sched_unhide") {
      if (!w.empty()) return Fail(cmd, "takes no arguments");
      int hidden = 0;
      for (char h : s_.col_hidden) hidden += h ? 1 : 0;
      if (hidden == 0) return Fail(cmd, "no column is hidden");
      const State before = s_;
      std::fill(s_.col_hidden.begin(), s_.col_hidden.end(), 0);
      Record(before);
      return Done(cmd, std::to_string(hidden) + " columns shown");
    }
    if (cmd == "sched_set" || cmd == "sched_clear") {
      const bool set = cmd == "sched_set";
      if (w.size() != (set ? 3u : 2u)) return Fail(cmd, set ? "expects row column text" : "expects row column");
      if (!ParseInt(w[0], v.emplace_back()) || !ParseInt(w[1], v.emplace_back())) return Fail(cmd, "the row and column must be whole numbers of at most 9 digits");
      if (v[0] < 1 || v[0] > static_cast<long long>(s_.rows.size())) return Fail(cmd, "no row " + std::to_string(v[0]));
      if (v[1] < 1 || v[1] > static_cast<long long>(s_.cols.size())) return Fail(cmd, "no column " + std::to_string(v[1]));
      std::string& cell = s_.rows[static_cast<size_t>(v[0] - 1)][static_cast<size_t>(v[1] - 1)];
      if (set && !GoodCellText(w[2])) return Fail(cmd, "the text must be 1 to 16 letters, digits, dot, underscore or minus");
      if (!set && cell.empty()) return Fail(cmd, "the cell is already empty");
      const State before = s_;
      cell = set ? w[2] : std::string();
      Record(before);
      return Done(cmd, "row " + std::to_string(v[0]) + " column " + std::to_string(v[1]));
    }
    if (cmd == "zoom_fit" || cmd == "zoom_out") {
      if (!w.empty()) return Fail(cmd, "takes no arguments");
      Zoom z = zoom_;
      if (cmd == "zoom_out") {
        const long long g = Gcd(zoom_.first, zoom_.second * 2);
        z = {zoom_.first / g, zoom_.second * 2 / g};
        if (z.first * kZoomFloorDen < z.second) return Fail(cmd, "the zoom cannot go below 1/1024");
      } else {
        const std::vector<int> vis = Visible();
        if (vis.empty()) return Fail(cmd, "nothing is visible");
        long long x0 = 0, x1 = 0, y0 = 0, y1 = 0;
        bool first = true;
        for (int id : vis) {
          const Element& e = *Find(id);
          long long lx, hx, ly, hy;
          if (e.kind <= 1) {
            lx = std::min(e.a, e.c);
            hx = std::max(e.a, e.c);
            ly = std::min(e.b, e.d);
            hy = std::max(e.b, e.d);
          } else {
            const long long rx = e.c, ry = e.kind == 2 ? e.c : e.d;
            lx = e.a - rx;
            hx = e.a + rx;
            ly = e.b - ry;
            hy = e.b + ry;
          }
          x0 = first ? lx : std::min(x0, lx);
          x1 = first ? hx : std::max(x1, hx);
          y0 = first ? ly : std::min(y0, ly);
          y1 = first ? hy : std::max(y1, hy);
          first = false;
        }
        const long long ew = x1 - x0, eh = y1 - y0;
        if (ew == 0 || eh == 0) return Fail(cmd, "the visible extent has no area");
        // zoom = min(1000 / width, 600 / height), compared without division
        long long n = kViewW, d = ew;
        if (kViewH * ew < kViewW * eh) {
          n = kViewH;
          d = eh;
        }
        const long long g = Gcd(n, d);
        z = {n / g, d / g};
      }
      back_.push_back(zoom_);
      fwd_.clear();
      zoom_ = z;
      return Done(cmd, "zoom " + ZoomText(zoom_));
    }
    if (cmd == "zoom_prev" || cmd == "zoom_next") {
      if (!w.empty()) return Fail(cmd, "takes no arguments");
      const bool prev = cmd == "zoom_prev";
      std::vector<Zoom>& from = prev ? back_ : fwd_;
      std::vector<Zoom>& to = prev ? fwd_ : back_;
      if (from.empty()) return Fail(cmd, prev ? "no earlier zoom" : "no later zoom");
      to.push_back(zoom_);
      zoom_ = from.back();
      from.pop_back();
      return Done(cmd, "zoom " + ZoomText(zoom_));
    }
    return Fail(cmd, "unknown command");
  }
};

}  // namespace dino8::kernel::draftsession
