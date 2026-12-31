// Layout and modelling edit commands with undo (namespace dino8::kernel::editops_censushundredfive): a small model board of sheet rectangles on layers
// (stacking order, alignment, flipping, layer moves), 3D group and component instances (flip along their own axes, move and rotate with an optional copy
// mode, grip scaling with an optional uniform mode), faces (push-pull with and without keeping the face, offset, texture angle), edges (soften), section planes
// (reverse the cut side) and an edit context, changed by one-line text commands. Every command either succeeds or is refused with a message that starts with
// the command name; a refused command changes nothing and records nothing. Commands that change the document are one undo step each; selection, mode,
// query and context commands are not. Numbers are whole numbers of at most 9 digits with an optional leading '-'; every stored number is a multiple of 1/64 of
// magnitude at most 1e12, so all arithmetic is exact in double precision.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace dino8::kernel::editops_censushundredfive {

struct Reply {
  bool ok = false;
  std::string message;
};

struct Item {
  int id = 0;
  std::string kind;    // rect, group, component, face, solid, edge, section
  std::string layer;   // rect only
  double box[6] = {0, 0, 0, 0, 0, 0};                // x0 y0 z0 x1 y1 z1 (rect and face use x0 y0 x1 y1 and for a face z0)
  double m[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};   // group and component: 3 x 4 matrix, row major, last column is the translation
  bool fh = false, fv = false, hidden = false, soft = false;
  double plane[4] = {0, 0, 0, 0};   // section: normal and offset
  int side = 1;                     // section: +1 or -1
  int tex = 0;                      // face: texture angle in degrees
  double tx = 0, ty = 0;            // face: texture offset
};

struct Data {
  std::vector<Item> items;
  std::vector<std::string> layers;
  std::vector<int> selection;   // ascending ids
  int next_id = 1;
  double axes[3] = {0, 0, 0};
  bool has_pp = false, has_off = false;
  long long last_pp = 0, last_off = 0;
};

inline bool GoodName(const std::string& n) {
  if (n.empty() || n.size() > 32) return false;
  for (char c : n) {
    const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
    if (!ok) return false;
  }
  return true;
}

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
    char buf[16];
    std::snprintf(buf, sizeof buf, "%06lld", (a % 64) * 15625);
    std::string f = buf;
    while (f.back() == '0') f.pop_back();
    s += "." + f;
  }
  return s;
}

inline bool Fine(double v) { return std::fabs(v) <= 1e12 && v * 64.0 == std::floor(v * 64.0); }

class Board {
 public:
  Board() { d_.layers.push_back("Default"); }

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
      DropGoneContext();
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
    Reply r = Exec(cmd, w);
    if (!r.ok) {
      d_ = before;
    } else if (rec) {
      undo_.push_back(before);
      redo_.clear();
    }
    DropGoneContext();
    return r;
  }

  size_t UndoDepth() const { return undo_.size(); }
  size_t RedoDepth() const { return redo_.size(); }

  // One line per fact, in a fixed order; two boards with equal text are equal in every field.
  std::string Dump() const {
    std::string s = "items " + std::to_string(d_.items.size()) + "\n";
    for (const Item& it : d_.items) {
      s += std::to_string(it.id) + " " + it.kind;
      if (it.kind == "rect") s += " " + it.layer + " " + N(it.box[0]) + " " + N(it.box[1]) + " " + N(it.box[3]) + " " + N(it.box[4]) + " fh=" + B(it.fh) + " fv=" + B(it.fv);
      if (it.kind == "group" || it.kind == "component") {
        s += " box";
        for (double v : it.box) s += " " + N(v);
        s += " m";
        for (double v : it.m) s += " " + N(v);
      }
      if (it.kind == "face") s += " " + N(it.box[0]) + " " + N(it.box[1]) + " " + N(it.box[3]) + " " + N(it.box[4]) + " z " + N(it.box[2]) + " tex " + std::to_string(it.tex) + " " + N(it.tx) + " " + N(it.ty);
      if (it.kind == "solid") {
        s += " box";
        for (double v : it.box) s += " " + N(v);
        s += " vol " + N((it.box[3] - it.box[0]) * (it.box[4] - it.box[1]) * (it.box[5] - it.box[2]));
      }
      if (it.kind == "edge") {
        for (double v : it.box) s += " " + N(v);
        s += " soft=" + B(it.soft);
      }
      if (it.kind == "section") s += " " + N(it.plane[0]) + " " + N(it.plane[1]) + " " + N(it.plane[2]) + " " + N(it.plane[3]) + " side " + std::to_string(it.side);
      s += " hidden=" + B(it.hidden) + "\n";
    }
    s += "layers";
    for (const std::string& l : d_.layers) s += " " + l;
    s += "\nselection";
    for (int i : d_.selection) s += " " + std::to_string(i);
    s += "\naxes " + N(d_.axes[0]) + " " + N(d_.axes[1]) + " " + N(d_.axes[2]);
    s += std::string("\nlast pushpull ") + (d_.has_pp ? std::to_string(d_.last_pp) : "none") + " offset " + (d_.has_off ? std::to_string(d_.last_off) : "none");
    s += "\nmodes copy=" + B(copy_) + " uniform=" + B(uniform_);
    s += "\ncontext";
    if (ctx_.empty()) s += " root";
    for (int i : ctx_) s += " " + std::to_string(i);
    return s + "\n";
  }

 private:
  Data d_;
  std::vector<Data> undo_, redo_;
  bool copy_ = false, uniform_ = false;
  std::vector<int> ctx_;

  void DropGoneContext() {
    std::vector<int> keep;
    for (int i : ctx_)
      if (Find(i)) keep.push_back(i);
    ctx_ = keep;
  }
  static std::string N(double v) { return NumText(v); }
  static std::string B(bool b) { return b ? "1" : "0"; }
  static Reply Refuse(const std::string& cmd, const std::string& why) { return {false, cmd + ": " + why}; }
  static Reply Done(const std::string& cmd) { return {true, cmd + ": done"}; }

  static bool OneOf(const std::string& c, const char* const* names, size_t count) {
    for (size_t i = 0; i < count; ++i)
      if (c == names[i]) return true;
    return false;
  }
  // Argument counts and whether the command is an undo step: amin..amax arguments (amax -1 = any number), rec true for an undo step.
  static bool Lookup(const std::string& c, int& amin, int& amax, bool& rec) {
    static const char* const rec0[] = {"bring_to_front", "bring_forward", "send_backward", "send_to_back", "flip_h", "flip_v", "align_left", "align_right", "align_top", "align_bottom",
                                       "align_hcenter", "align_vcenter", "erase", "flip_group_red", "flip_group_green", "flip_group_blue", "flip_component_red", "flip_component_green", "flip_component_blue"};
    static const char* const rec1[] = {"layer_add", "layer_delete", "move_to_layer", "pushpull_repeat", "offset_repeat", "erase_hide", "erase_soften", "section_reverse", "texture_reset"};
    static const char* const rec2[] = {"pushpull", "pushpull_keep", "offset", "texture_rotate", "scale_grip"};
    static const char* const rec3[] = {"move", "rotate_z", "axes_move", "texture_move"};
    static const char* const rec5[] = {"add_rect", "add_face"};
    static const char* const rec6[] = {"add_group", "add_component", "add_edge"};
    static const char* const free0[] = {"copy_toggle", "uniform_toggle", "edit_close"};
    rec = true;
    if (OneOf(c, rec0, sizeof rec0 / sizeof rec0[0])) amin = amax = 0;
    else if (OneOf(c, rec1, sizeof rec1 / sizeof rec1[0])) amin = amax = 1;
    else if (OneOf(c, rec2, sizeof rec2 / sizeof rec2[0])) amin = amax = 2;
    else if (OneOf(c, rec3, sizeof rec3 / sizeof rec3[0])) amin = amax = 3;
    else if (c == "add_section") amin = amax = 4;
    else if (OneOf(c, rec5, sizeof rec5 / sizeof rec5[0])) amin = amax = 5;
    else if (OneOf(c, rec6, sizeof rec6 / sizeof rec6[0])) amin = amax = 6;
    else {
      rec = false;
      if (OneOf(c, free0, sizeof free0 / sizeof free0[0])) amin = amax = 0;
      else if (c == "edit_open") amin = amax = 1;
      else if (c == "section_side") amin = amax = 4;
      else if (c == "select" || c == "select_toggle") amin = 1, amax = -1;
      else return false;
    }
    return true;
  }

  Item* Find(int id) {
    for (Item& it : d_.items)
      if (it.id == id) return &it;
    return nullptr;
  }
  bool IsSel(int id) const { return std::binary_search(d_.selection.begin(), d_.selection.end(), id); }
  bool HasLayer(const std::string& n) const { return std::find(d_.layers.begin(), d_.layers.end(), n) != d_.layers.end(); }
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
  static bool Name(const std::string& cmd, const std::vector<std::string>& w, size_t k, Reply& bad) {
    if (GoodName(w[k])) return true;
    bad = Refuse(cmd, "argument " + std::to_string(k) + " is not a name of 1 to 32 characters from letters, digits, '_' and '-'");
    return false;
  }
  static bool Axis(const std::string& cmd, const std::vector<std::string>& w, size_t k, int& axis, Reply& bad) {
    if (w[k] == "x" || w[k] == "y" || w[k] == "z") {
      axis = w[k][0] - 'x';
      return true;
    }
    bad = Refuse(cmd, "argument " + std::to_string(k) + " is not x, y or z");
    return false;
  }
  // A factor n or n/d with n from 1 to 999 and d one of 1, 2, 4, 8, as a double.
  static bool Factor(const std::string& cmd, const std::vector<std::string>& w, size_t k, double& f, Reply& bad) {
    const size_t slash = w[k].find('/');
    long long num = 0, den = 1;
    bool ok = ParseInt(w[k].substr(0, slash), num) && num >= 1 && num <= 999;
    if (ok && slash != std::string::npos) ok = ParseInt(w[k].substr(slash + 1), den) && (den == 1 || den == 2 || den == 4 || den == 8);
    if (!ok) {
      bad = Refuse(cmd, "argument " + std::to_string(k) + " is not a factor n or n/d with n from 1 to 999 and d one of 1, 2, 4, 8");
      return false;
    }
    f = static_cast<double>(num) / static_cast<double>(den);
    return true;
  }

  // The selected items, all of one required kind (kind2 may equal kind); empty selection or a stranger is a refusal.
  bool Selected(const std::string& cmd, const char* kind, const char* kind2, const char* what, std::vector<Item*>& out, Reply& bad) {
    if (d_.selection.empty()) {
      bad = Refuse(cmd, "nothing is selected");
      return false;
    }
    for (int i : d_.selection) {
      Item* it = Find(i);
      if (it->kind != kind && it->kind != kind2) {
        bad = Refuse(cmd, std::string("the selection holds an item that is not ") + what);
        return false;
      }
      out.push_back(it);
    }
    return true;
  }
  bool Existing(const std::string& cmd, long long id, const char* kind, const char* what, Item*& it, Reply& bad) {
    it = id >= 1 && id <= 999999999 ? Find(static_cast<int>(id)) : nullptr;
    if (!it) {
      bad = Refuse(cmd, "no item with number " + std::to_string(id));
      return false;
    }
    if (kind && it->kind != kind) {
      bad = Refuse(cmd, "item " + std::to_string(id) + " is not " + what);
      return false;
    }
    return true;
  }
  Item& Add(const std::string& kind) {
    Item it;
    it.id = d_.next_id++;
    it.kind = kind;
    d_.items.push_back(it);
    return d_.items.back();
  }
  static bool Ordered(const long long* v, int pairs) {
    for (int i = 0; i < pairs; ++i)
      if (!(v[i] < v[i + pairs])) return false;
    return true;
  }
  static bool MatrixFine(const Item& it) {
    for (double v : it.m)
      if (!Fine(v)) return false;
    return true;
  }

  Reply Exec(const std::string& cmd, const std::vector<std::string>& w) {
    Reply bad;
    long long v[6] = {};
    // ---- creation
    if (cmd == "layer_add") {
      if (!Name(cmd, w, 1, bad)) return bad;
      if (HasLayer(w[1])) return Refuse(cmd, "a layer named " + w[1] + " exists");
      d_.layers.push_back(w[1]);
      return Done(cmd);
    }
    if (cmd == "add_rect") {
      if (!Name(cmd, w, 1, bad) || !Ints(cmd, w, 2, 4, v, bad)) return bad;
      if (!HasLayer(w[1])) return Refuse(cmd, "no layer named " + w[1]);
      const long long o[4] = {v[0], v[1], v[2], v[3]};
      if (!Ordered(o, 2)) return Refuse(cmd, "the corner values must satisfy first < second on every axis");
      Item& it = Add("rect");
      it.layer = w[1];
      it.box[0] = static_cast<double>(v[0]), it.box[1] = static_cast<double>(v[1]), it.box[3] = static_cast<double>(v[2]), it.box[4] = static_cast<double>(v[3]);
      return Done(cmd);
    }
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
    if (cmd == "add_edge") {
      if (!Ints(cmd, w, 1, 6, v, bad)) return bad;
      if (v[0] == v[3] && v[1] == v[4] && v[2] == v[5]) return Refuse(cmd, "the two points are the same");
      Item& it = Add("edge");
      for (int i = 0; i < 6; ++i) it.box[i] = static_cast<double>(v[i]);
      return Done(cmd);
    }
    if (cmd == "add_section") {
      if (!Ints(cmd, w, 1, 4, v, bad)) return bad;
      if (v[0] == 0 && v[1] == 0 && v[2] == 0) return Refuse(cmd, "the plane normal is the zero vector");
      Item& it = Add("section");
      for (int i = 0; i < 4; ++i) it.plane[i] = static_cast<double>(v[i]);
      return Done(cmd);
    }
    // ---- selection
    if (cmd == "select" || cmd == "select_toggle") {
      std::vector<int> ids;
      for (size_t k = 1; k < w.size(); ++k) {
        long long x;
        if (!Ints(cmd, w, k, 1, &x, bad)) return bad;
        Item* it;
        if (!Existing(cmd, x, nullptr, "", it, bad)) return bad;
        ids.push_back(static_cast<int>(x));
      }
      std::sort(ids.begin(), ids.end());
      ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
      if (cmd == "select") {
        d_.selection = ids;
      } else {
        std::vector<int> now;
        for (int i : d_.selection)
          if (!std::binary_search(ids.begin(), ids.end(), i)) now.push_back(i);
        for (int i : ids)
          if (!IsSel(i)) now.push_back(i);
        std::sort(now.begin(), now.end());
        d_.selection = now;
      }
      return Done(cmd);
    }
    // ---- sheet rectangles: stacking
    if (cmd == "bring_to_front" || cmd == "bring_forward" || cmd == "send_backward" || cmd == "send_to_back") {
      std::vector<Item*> sel;
      if (!Selected(cmd, "rect", "rect", "a rectangle", sel, bad)) return bad;
      const std::vector<Item> old = d_.items;
      for (const std::string& layer : d_.layers) {
        std::vector<size_t> slots;
        for (size_t i = 0; i < d_.items.size(); ++i)
          if (d_.items[i].kind == "rect" && d_.items[i].layer == layer) slots.push_back(i);
        std::vector<Item> seq;
        for (size_t s : slots) seq.push_back(d_.items[s]);
        const size_t m = seq.size();
        if (cmd == "bring_to_front" || cmd == "send_to_back") {
          std::vector<Item> a, b;
          for (const Item& it : seq) (IsSel(it.id) ? b : a).push_back(it);
          seq.clear();
          const bool front = cmd == "bring_to_front";
          for (const Item& it : front ? a : b) seq.push_back(it);
          for (const Item& it : front ? b : a) seq.push_back(it);
        } else if (cmd == "bring_forward") {
          for (size_t i = m; i-- > 1;) {   // i is the upper place of the pair (i-1, i), top pair first
            if (IsSel(seq[i - 1].id) && !IsSel(seq[i].id)) std::swap(seq[i - 1], seq[i]);
          }
        } else {
          for (size_t i = 1; i < m; ++i)
            if (IsSel(seq[i].id) && !IsSel(seq[i - 1].id)) std::swap(seq[i - 1], seq[i]);
        }
        for (size_t k = 0; k < slots.size(); ++k) d_.items[slots[k]] = seq[k];
      }
      for (size_t i = 0; i < old.size(); ++i)
        if (old[i].id != d_.items[i].id) return Done(cmd);
      return Refuse(cmd, "nothing would change");
    }
    // ---- sheet rectangles: align and flip
    if (cmd.compare(0, 6, "align_") == 0 || cmd == "flip_h" || cmd == "flip_v") {
      std::vector<Item*> sel;
      if (!Selected(cmd, "rect", "rect", "a rectangle", sel, bad)) return bad;
      const bool flip = cmd[0] == 'f';
      if (!flip && sel.size() < 2) return Refuse(cmd, "at least two items must be selected");
      const bool horizontal = cmd == "flip_h" || cmd == "align_left" || cmd == "align_right" || cmd == "align_hcenter";
      const int lo = horizontal ? 0 : 1, hi = horizontal ? 3 : 4;
      double mn = sel[0]->box[lo], mx = sel[0]->box[hi];
      for (const Item* it : sel) mn = std::min(mn, it->box[lo]), mx = std::max(mx, it->box[hi]);
      bool moved = false;
      for (Item* it : sel) {
        double shift = 0;
        if (flip) {
          const double a = mn + mx - it->box[hi], b = mn + mx - it->box[lo];
          it->box[lo] = a, it->box[hi] = b;
          (horizontal ? it->fh : it->fv) = !(horizontal ? it->fh : it->fv);
          moved = true;
          continue;
        }
        if (cmd == "align_left" || cmd == "align_bottom") shift = mn - it->box[lo];
        else if (cmd == "align_right" || cmd == "align_top") shift = mx - it->box[hi];
        else shift = (mn + mx - it->box[lo] - it->box[hi]) / 2;
        if (shift != 0) moved = true;
        it->box[lo] += shift, it->box[hi] += shift;
      }
      return moved ? Done(cmd) : Refuse(cmd, "nothing would change");
    }
    if (cmd == "move_to_layer") {
      if (!Name(cmd, w, 1, bad)) return bad;
      std::vector<Item*> sel;
      if (!Selected(cmd, "rect", "rect", "a rectangle", sel, bad)) return bad;
      if (!HasLayer(w[1])) return Refuse(cmd, "no layer named " + w[1]);
      bool any = false;
      for (const Item* it : sel) any = any || it->layer != w[1];
      if (!any) return Refuse(cmd, "nothing would change");
      std::vector<Item> moved, rest;
      for (const Item& it : d_.items) {
        if (IsSel(it.id)) {
          moved.push_back(it);
          moved.back().layer = w[1];
        } else {
          rest.push_back(it);
        }
      }
      size_t at = rest.size();
      for (size_t i = rest.size(); i-- > 0;)
        if (rest[i].kind == "rect" && rest[i].layer == w[1]) {
          at = i + 1;
          break;
        }
      rest.insert(rest.begin() + static_cast<long>(at), moved.begin(), moved.end());
      d_.items = rest;
      return Done(cmd);
    }
    if (cmd == "layer_delete") {
      if (!Name(cmd, w, 1, bad)) return bad;
      if (!HasLayer(w[1])) return Refuse(cmd, "no layer named " + w[1]);
      if (d_.layers.size() == 1) return Refuse(cmd, "the only layer cannot be deleted");
      d_.layers.erase(std::find(d_.layers.begin(), d_.layers.end(), w[1]));
      std::vector<Item> keep;
      for (const Item& it : d_.items)
        if (!(it.kind == "rect" && it.layer == w[1])) keep.push_back(it);
      d_.items = keep;
      PruneSelection();
      return Done(cmd);
    }
    if (cmd == "erase") {
      if (d_.selection.empty()) return Refuse(cmd, "nothing is selected");
      std::vector<Item> keep;
      for (const Item& it : d_.items)
        if (!IsSel(it.id)) keep.push_back(it);
      d_.items = keep;
      d_.selection.clear();
      return Done(cmd);
    }
    // ---- instances
    if (cmd.compare(0, 5, "flip_") == 0) {   // flip_group_red and the like
      const bool group = cmd.compare(0, 10, "flip_group") == 0;
      const int axis = cmd.back() == 'd' ? 0 : (cmd.back() == 'n' ? 1 : 2);
      std::vector<Item*> sel;
      if (!Selected(cmd, group ? "group" : "component", group ? "group" : "component", group ? "a group" : "a component", sel, bad)) return bad;
      for (Item* it : sel) {
        const double c = (it->box[axis] + it->box[axis + 3]) / 2;
        for (int r = 0; r < 3; ++r) {
          it->m[r * 4 + 3] += 2 * c * it->m[r * 4 + axis];
          it->m[r * 4 + axis] = -it->m[r * 4 + axis];
        }
        if (!MatrixFine(*it)) return Refuse(cmd, "the result is out of range");
      }
      return Done(cmd);
    }
    if (cmd == "copy_toggle" || cmd == "uniform_toggle") {
      (cmd == "copy_toggle" ? copy_ : uniform_) = !(cmd == "copy_toggle" ? copy_ : uniform_);
      return Done(cmd);
    }
    if (cmd == "move" || cmd == "rotate_z" || cmd == "scale_grip") {
      long long k = 0;
      double f = 1;
      int axis = 0;
      if (cmd == "scale_grip") {
        if (!Axis(cmd, w, 1, axis, bad) || !Factor(cmd, w, 2, f, bad)) return bad;
      } else if (!Ints(cmd, w, 1, 3, v, bad)) {
        return bad;
      }
      std::vector<Item*> sel;
      if (!Selected(cmd, "group", "component", "a group or a component", sel, bad)) return bad;
      std::vector<Item> out;
      for (const Item* src : sel) {
        Item it = *src;
        if (cmd == "move") {
          if (v[0] == 0 && v[1] == 0 && v[2] == 0) return Refuse(cmd, "nothing would change");
          for (int r = 0; r < 3; ++r) it.m[r * 4 + 3] += static_cast<double>(v[r]);
        } else if (cmd == "rotate_z") {
          k = ((v[0] % 4) + 4) % 4;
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
          if (f == 1) return Refuse(cmd, "nothing would change");
          for (int j = 0; j < 3; ++j) {
            if (!uniform_ && j != axis) continue;
            const double c = (it.box[j] + it.box[j + 3]) / 2;
            for (int r = 0; r < 3; ++r) {
              it.m[r * 4 + 3] += it.m[r * 4 + j] * c * (1 - f);
              it.m[r * 4 + j] *= f;
            }
          }
        }
        if (!MatrixFine(it)) return Refuse(cmd, "the result is out of range");
        out.push_back(it);
      }
      if (cmd != "scale_grip" && copy_) {
        d_.selection.clear();
        for (Item& it : out) {
          it.id = d_.next_id++;
          d_.items.push_back(it);
          d_.selection.push_back(it.id);
        }
      } else {
        for (const Item& it : out) *Find(it.id) = it;
      }
      return Done(cmd);
    }
    // ---- faces
    if (cmd == "pushpull" || cmd == "pushpull_keep" || cmd == "pushpull_repeat" || cmd == "offset" || cmd == "offset_repeat") {
      const bool repeat = cmd.size() > 7 && cmd.compare(cmd.size() - 7, 7, "_repeat") == 0;
      const bool push = cmd[0] == 'p';
      if (!Ints(cmd, w, 1, repeat ? 1 : 2, v, bad)) return bad;
      Item* face;
      if (!Existing(cmd, v[0], "face", "a face", face, bad)) return bad;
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
    if (cmd == "texture_rotate" || cmd == "texture_move" || cmd == "texture_reset") {
      const size_t cnt = cmd == "texture_reset" ? 1 : (cmd == "texture_rotate" ? 2 : 3);
      if (!Ints(cmd, w, 1, cnt, v, bad)) return bad;
      Item* face;
      if (!Existing(cmd, v[0], "face", "a face", face, bad)) return bad;
      if (cmd == "texture_rotate") {
        if (v[1] != 90 && v[1] != 180 && v[1] != 270) return Refuse(cmd, "the angle must be 90, 180 or 270");
        face->tex = static_cast<int>((face->tex + v[1]) % 360);
      } else if (cmd == "texture_move") {
        face->tx += static_cast<double>(v[1]), face->ty += static_cast<double>(v[2]);
        if (!Fine(face->tx) || !Fine(face->ty)) return Refuse(cmd, "the result is out of range");
      } else {
        if (face->tex == 0 && face->tx == 0 && face->ty == 0) return Refuse(cmd, "nothing would change");
        face->tex = 0, face->tx = 0, face->ty = 0;
      }
      return Done(cmd);
    }
    // ---- eraser, section planes, axes, edit context
    if (cmd == "erase_hide" || cmd == "erase_soften") {
      if (!Ints(cmd, w, 1, 1, v, bad)) return bad;
      Item* it;
      if (!Existing(cmd, v[0], cmd == "erase_soften" ? "edge" : nullptr, "an edge", it, bad)) return bad;
      bool& flag = cmd == "erase_soften" ? it->soft : it->hidden;
      if (flag) return Refuse(cmd, "item " + std::to_string(v[0]) + (cmd == "erase_soften" ? " is already soft" : " is already hidden"));
      flag = true;
      return Done(cmd);
    }
    if (cmd == "section_reverse" || cmd == "section_side") {
      if (!Ints(cmd, w, 1, cmd == "section_side" ? 4 : 1, v, bad)) return bad;
      Item* it;
      if (!Existing(cmd, v[0], "section", "a section plane", it, bad)) return bad;
      if (cmd == "section_reverse") {
        it->side = -it->side;
        return Done(cmd);
      }
      const double s = it->side * (it->plane[0] * static_cast<double>(v[1]) + it->plane[1] * static_cast<double>(v[2]) + it->plane[2] * static_cast<double>(v[3]) - it->plane[3]);
      return {true, cmd + ": " + (s > 0 ? "cut" : (s < 0 ? "kept" : "on"))};
    }
    if (cmd == "axes_move") {
      if (!Ints(cmd, w, 1, 3, v, bad)) return bad;
      if (v[0] == 0 && v[1] == 0 && v[2] == 0) return Refuse(cmd, "nothing would change");
      for (int i = 0; i < 3; ++i) d_.axes[i] += static_cast<double>(v[i]);
      return Done(cmd);
    }
    if (cmd == "edit_open") {
      if (!Ints(cmd, w, 1, 1, v, bad)) return bad;
      Item* it = v[0] >= 1 && v[0] <= 999999999 ? Find(static_cast<int>(v[0])) : nullptr;
      if (!it) return Refuse(cmd, "no item with number " + std::to_string(v[0]));
      if (it->kind != "group" && it->kind != "component") return Refuse(cmd, "item " + std::to_string(v[0]) + " is not a group or a component");
      if (std::find(ctx_.begin(), ctx_.end(), it->id) != ctx_.end()) return Refuse(cmd, "item " + std::to_string(v[0]) + " is already open");
      ctx_.push_back(it->id);
      return Done(cmd);
    }
    if (ctx_.empty()) return Refuse(cmd, "no group or component is open");   // edit_close
    ctx_.pop_back();
    return Done(cmd);
  }
};

}  // namespace dino8::kernel::editops_censushundredfive
