// Instance and face edit commands with undo (namespace dino8::kernel::editops_censushundredfive): a small model board of 3D group and component
// instances (each a local box and a 3 x 4 placement matrix) and horizontal rectangular faces, changed by one-line text commands: flips of an instance along
// one of its own local axes, move and quarter-turn rotation of instances, push-pull of a face into a box (keeping the face or not), offset of a face, and the
// repeat of the last distance. Every command either succeeds or is refused with a message that starts with the command name; a refused command changes
// nothing and records nothing. Commands that change the board are one undo step each; select is not. Numbers are whole numbers of at most 9 digits with an
// optional leading '-'; every stored number is a multiple of 1/64 of magnitude at most 1e10, so all arithmetic is exact in double precision.
#pragma once

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace dino8::kernel::editops_censushundredfive {

struct Reply {
  bool ok{};
  std::string message;
};

struct Item {
  int id{};
  std::string kind;   // group, component, face, solid
  double box[6]{};    // x0 y0 z0 x1 y1 z1 (a face uses x0 y0 x1 y1 and keeps its elevation in z0)
  double m[12]{};     // group and component: 3 x 4 matrix, row major, last column is the translation (identity when created)
};

struct Data {
  std::vector<Item> items;
  std::vector<int> selection;   // ascending ids
  int next_id{};
  bool has_pp{}, has_off{};
  long long last_pp{}, last_off{};
};

inline bool ParseInt(const std::string& t, long long& out) {
  size_t i = (!t.empty() && t[0] == '-') ? 1 : 0;
  if (t.size() - i < 1 || t.size() - i > 9) return false;
  long long v = 0;
  for (size_t k = i; k < t.size(); ++k) {
    if (t[k] < '0' || t[k] > '9') return false;
    v = v * 10 + (t[k] - '0');
  }
  out = i ? -v : v;
  return true;
}

// Number text: whole numbers plainly, other multiples of 1/64 as the exact decimal without trailing zeros.
inline std::string NumText(double v) {
  const long long n = std::llround(v * 64.0);
  const long long a = n < 0 ? -n : n;
  std::string s = n < 0 ? "-" : "";
  s += std::to_string(a / 64);
  if (a % 64) {
    std::string f = std::to_string(1000000 + (a % 64) * 15625).substr(1);   // six digits of the fraction
    while (f.back() == '0') f.pop_back();
    s += "." + f;
  }
  return s;
}

inline bool Fine(double v) { return std::fabs(v) <= 1e10 && v * 64.0 == std::floor(v * 64.0); }

class Board {
 public:
  Board() { d_.next_id = 1; }

  Reply Run(const std::string& line) {
    std::vector<std::string> w;
    size_t pos = 0;
    for (;;) {
      const size_t sp = line.find(' ', pos);
      w.push_back(line.substr(pos, sp == std::string::npos ? std::string::npos : sp - pos));
      if (sp == std::string::npos) break;
      pos = sp + 1;
    }
    for (const std::string& t : w)
      if (t.empty()) return {false, "malformed line: words must be separated by single spaces"};
    const std::string cmd = w[0];
    if (cmd == "undo" || cmd == "redo") {
      if (w.size() != 1) return Refuse(cmd, "expects 0 arguments");
      std::vector<Data>& from = cmd == "undo" ? undo_ : redo_;
      std::vector<Data>& to = cmd == "undo" ? redo_ : undo_;
      if (from.empty()) return Refuse(cmd, std::string("nothing to ") + cmd);
      to.push_back(d_);
      d_ = from.back();
      from.pop_back();
      return {true, cmd + ": done"};
    }
    int amin{}, amax{};
    bool rec{};
    if (!Lookup(cmd, amin, amax, rec)) return Refuse(cmd, "unknown command");
    const int n = static_cast<int>(w.size()) - 1;
    if (n < amin || (amax >= 0 && n > amax)) {
      if (amax < 0) return Refuse(cmd, "expects at least " + std::to_string(amin) + " arguments");
      return Refuse(cmd, "expects " + std::to_string(amin) + " arguments");
    }
    const Data before = d_;
    Reply r = Exec(cmd, w);   // every command checks all its arguments and the board before it writes anything, so a refusal has changed nothing
    if (r.ok && rec) {
      undo_.push_back(before);
      redo_.clear();
    }
    return r;
  }

  size_t UndoDepth() const { return undo_.size(); }
  size_t RedoDepth() const { return redo_.size(); }

  // One line per fact, in a fixed order; two boards with equal text are equal in every field.
  std::string Dump() const {
    std::string s = "items " + std::to_string(d_.items.size()) + "\n";
    for (const Item& it : d_.items) {
      s += std::to_string(it.id) + " " + it.kind;
      if (it.kind == "group" || it.kind == "component") {
        s += " box";
        for (double v : it.box) s += " " + N(v);
        s += " m";
        for (double v : it.m) s += " " + N(v);
      }
      if (it.kind == "face") s += " " + N(it.box[0]) + " " + N(it.box[1]) + " " + N(it.box[3]) + " " + N(it.box[4]) + " z " + N(it.box[2]);
      if (it.kind == "solid") {
        s += " box";
        for (double v : it.box) s += " " + N(v);
        s += " vol " + N((it.box[3] - it.box[0]) * (it.box[4] - it.box[1]) * (it.box[5] - it.box[2]));
      }
      s += "\n";
    }
    s += "selection";
    for (int i : d_.selection) s += " " + std::to_string(i);
    s += std::string("\nlast pushpull ") + (d_.has_pp ? std::to_string(d_.last_pp) : "none") + " offset " + (d_.has_off ? std::to_string(d_.last_off) : "none");
    return s + "\n";
  }

 private:
  Data d_;
  std::vector<Data> undo_, redo_;

  static std::string N(double v) { return NumText(v); }
  static Reply Refuse(const std::string& cmd, const std::string& why) { return {false, cmd + ": " + why}; }
  static Reply Done(const std::string& cmd) { return {true, cmd + ": done"}; }

  template <size_t N>
  static bool OneOf(const std::string& c, const char* const (&names)[N]) {
    for (const char* n : names)
      if (c == n) return true;
    return false;
  }
  // Argument counts and whether the command is an undo step: amin..amax arguments (amax -1 = any number), rec true for an undo step.
  static bool Lookup(const std::string& c, int& amin, int& amax, bool& rec) {
    static const char* const rec0[] = {"flip_group_red", "flip_group_green", "flip_group_blue", "flip_component_red", "flip_component_green", "flip_component_blue"};
    static const char* const rec1[] = {"pushpull_repeat", "offset_repeat"};
    static const char* const rec2[] = {"pushpull", "pushpull_keep", "offset"};
    static const char* const rec3[] = {"move", "rotate_z"};
    static const char* const rec6[] = {"add_group", "add_component"};
    rec = true;
    if (OneOf(c, rec0)) amin = amax = 0;
    else if (OneOf(c, rec1)) amin = amax = 1;
    else if (OneOf(c, rec2)) amin = amax = 2;
    else if (OneOf(c, rec3)) amin = amax = 3;
    else if (c == "add_face") amin = amax = 5;
    else if (OneOf(c, rec6)) amin = amax = 6;
    else if (c == "select") rec = false, amin = 1, amax = -1;
    else return false;
    return true;
  }

  Item* Find(int id) {
    for (Item& it : d_.items)
      if (it.id == id) return &it;
    return nullptr;
  }
  void PruneSelection() {
    std::vector<int> keep;
    for (int i : d_.selection)
      if (Find(i)) keep.push_back(i);
    d_.selection = keep;
  }

  // Parses arguments w[from..] as whole numbers into out (the first bad one is reported with its 1-based position).
  static bool Ints(const std::string& cmd, const std::vector<std::string>& w, size_t from, size_t count, long long* out, Reply& bad) {
    for (size_t k = 0; k < count; ++k)
      if (!ParseInt(w[from + k], out[k])) {
        bad = Refuse(cmd, "argument " + std::to_string(from + k) + " is not a whole number of at most 9 digits");
        return false;
      }
    return true;
  }
  // The item with this number (numbers below 1 name no item), of the required kind when one is given.
  bool Existing(const std::string& cmd, long long id, const char* kind, Item*& it, Reply& bad) {
    it = Find(static_cast<int>(id));
    if (!it) {
      bad = Refuse(cmd, "no item with number " + std::to_string(id));
      return false;
    }
    if (kind && it->kind != kind) {
      bad = Refuse(cmd, "item " + std::to_string(id) + " is not a " + kind);
      return false;
    }
    return true;
  }
  Item& Add(const std::string& kind) {
    Item it;
    it.id = d_.next_id++;
    it.kind = kind;
    for (int i = 0; i < 12; ++i) it.m[i] = i % 5 == 0 ? 1 : 0;
    d_.items.push_back(it);
    return d_.items.back();
  }
  static bool MatrixFine(const Item& it) {
    for (double v : it.m)
      if (!Fine(v)) return false;
    return true;
  }

  Reply Exec(const std::string& cmd, const std::vector<std::string>& w) {
    Reply bad;
    long long v[6] = {};
    if (cmd == "add_group" || cmd == "add_component") {
      if (!Ints(cmd, w, 1, 6, v, bad)) return bad;
      if (!(v[0] < v[3] && v[1] < v[4] && v[2] < v[5])) return Refuse(cmd, "the corner values must satisfy first < second on every axis");
      Item& it = Add(cmd == "add_group" ? "group" : "component");
      for (int i = 0; i < 6; ++i) it.box[i] = static_cast<double>(v[i]);
      return Done(cmd);
    }
    if (cmd == "add_face") {
      if (!Ints(cmd, w, 1, 5, v, bad)) return bad;
      if (!(v[0] < v[2] && v[1] < v[3])) return Refuse(cmd, "the corner values must satisfy first < second on every axis");
      Item& it = Add("face");
      it.box[0] = static_cast<double>(v[0]), it.box[1] = static_cast<double>(v[1]), it.box[3] = static_cast<double>(v[2]), it.box[4] = static_cast<double>(v[3]), it.box[2] = static_cast<double>(v[4]);
      return Done(cmd);
    }
    if (cmd == "select") {
      std::vector<int> ids;
      for (size_t k = 1; k < w.size(); ++k) {
        long long x;
        Item* it;
        if (!Ints(cmd, w, k, 1, &x, bad) || !Existing(cmd, x, nullptr, it, bad)) return bad;
        ids.push_back(static_cast<int>(x));
      }
      std::sort(ids.begin(), ids.end());
      ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
      d_.selection = ids;
      return Done(cmd);
    }
    if (cmd == "move" || cmd == "rotate_z" || cmd.compare(0, 5, "flip_") == 0) {
      const bool flip = cmd[0] == 'f';
      const bool group = cmd.compare(0, 10, "flip_group") == 0;
      if (!flip && !Ints(cmd, w, 1, 3, v, bad)) return bad;
      if (d_.selection.empty()) return Refuse(cmd, "nothing is selected");
      for (int id : d_.selection) {
        const std::string& kind = Find(id)->kind;
        if (flip && kind != (group ? "group" : "component"))
          return Refuse(cmd, std::string("the selection holds an item that is not a ") + (group ? "group" : "component"));
        if (!flip && kind != "group" && kind != "component") return Refuse(cmd, "the selection holds an item that is not a group or a component");
      }
      std::vector<Item> out;
      for (int id : d_.selection) {
        Item it = *Find(id);
        if (cmd == "move") {
          if (v[0] == 0 && v[1] == 0 && v[2] == 0) return Refuse(cmd, "nothing would change");
          for (int r = 0; r < 3; ++r) it.m[r * 4 + 3] += static_cast<double>(v[r]);
        } else if (cmd == "rotate_z") {
          const long long k = ((v[0] % 4) + 4) % 4;   // quarter turns
          if (k == 0) return Refuse(cmd, "nothing would change");
          const double px = static_cast<double>(v[1]), py = static_cast<double>(v[2]);
          for (int c = 0; c < 4; ++c) {
            double a = it.m[c], b = it.m[4 + c];
            if (c == 3) a -= px, b -= py;
            double na = a, nb = b;
            if (k == 1) na = -b, nb = a;
            else if (k == 2) na = -a, nb = -b;
            else na = b, nb = -a;
            if (c == 3) na += px, nb += py;
            it.m[c] = na, it.m[4 + c] = nb;
          }
        } else {
          const int axis = cmd.back() == 'd' ? 0 : (cmd.back() == 'n' ? 1 : 2);   // red, green, blue
          const double c = (it.box[axis] + it.box[axis + 3]) / 2;
          for (int r = 0; r < 3; ++r) {
            it.m[r * 4 + 3] += 2 * c * it.m[r * 4 + axis];
            it.m[r * 4 + axis] = -it.m[r * 4 + axis];
          }
        }
        if (!MatrixFine(it)) return Refuse(cmd, "the result is out of range");
        out.push_back(it);
      }
      for (const Item& it : out) *Find(it.id) = it;
      return Done(cmd);
    }
    // ---- faces: pushpull, pushpull_keep, pushpull_repeat, offset, offset_repeat
    const bool repeat = cmd.find("_repeat") != std::string::npos;
    const bool push = cmd[0] == 'p';
    if (!Ints(cmd, w, 1, repeat ? 1 : 2, v, bad)) return bad;
    Item* face;
    if (!Existing(cmd, v[0], "face", face, bad)) return bad;
    long long dist = v[1];
    if (repeat) {
      if (!(push ? d_.has_pp : d_.has_off)) return Refuse(cmd, "no distance has been used yet");
      dist = push ? d_.last_pp : d_.last_off;
    }
    if (dist == 0) return Refuse(cmd, "the distance is zero");
    const Item f = *face;
    const double dd = static_cast<double>(dist);
    if (push) {
      Item& s = Add("solid");
      s.box[0] = f.box[0], s.box[1] = f.box[1], s.box[3] = f.box[3], s.box[4] = f.box[4];
      s.box[2] = std::min(f.box[2], f.box[2] + dd), s.box[5] = std::max(f.box[2], f.box[2] + dd);
      if (cmd != "pushpull_keep") {
        d_.items.erase(std::remove_if(d_.items.begin(), d_.items.end(), [&](const Item& it) { return it.id == f.id; }), d_.items.end());
        PruneSelection();
      }
      d_.has_pp = true, d_.last_pp = dist;
    } else {
      if (f.box[0] - dd >= f.box[3] + dd || f.box[1] - dd >= f.box[4] + dd) return Refuse(cmd, "the offset face would have no area");
      Item& o = Add("face");
      o.box[0] = f.box[0] - dd, o.box[1] = f.box[1] - dd, o.box[3] = f.box[3] + dd, o.box[4] = f.box[4] + dd, o.box[2] = f.box[2];
      d_.has_off = true, d_.last_off = dist;
    }
    return Done(cmd);
  }
};

}  // namespace dino8::kernel::editops_censushundredfive
