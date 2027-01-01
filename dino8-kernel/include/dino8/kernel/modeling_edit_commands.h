#pragma once

// Modelling edit commands with undo (namespace dino8::kernel::modelingedit): a small model document of horizontal faces (3 to 8 nodes, whole numbers) and
// solids made from them, with layers, trays, components, a cursor, drawing axes and a selection, changed by one-line text commands. Every command either
// succeeds or is refused with a message that starts with the command name; a refused command changes nothing and records nothing. Commands that change
// the document (not the selection) are one undo step each. All coordinates are whole numbers with an absolute value of at most 99999.

#include <algorithm>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace dino8::kernel::modelingedit {

struct Reply {
  bool ok = false;
  std::string message;   // for a refusal: "<command>: <reason>"
};

using Pt = std::pair<long long, long long>;
using P3 = std::vector<long long>;   // x y z

struct Ent {
  int id = 0;
  bool solid = false;
  std::vector<Pt> v;     // outline nodes (a solid: counter-clockwise)
  long long z0 = 0, z1 = 0;   // a face has z0 == z1
  std::string layer = "Layer0";
  bool hidden = false;
  std::string comp;      // component name, empty = none
  P3 org{0, 0, 0};
};
struct State {
  std::vector<Ent> ents;
  std::vector<std::string> layers{"Layer0"};
  std::vector<std::string> trays;
  P3 axes{0, 0, 0};
  P3 cursor{0, 0, 0};
  long long last_pp = 0;
  int next_id = 1;
};

constexpr long long kLimit = 99999;
constexpr size_t kMaxTrays = 8;
constexpr size_t kMaxLayers = 8;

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
inline bool GoodName(const std::string& n) {
  if (n.empty() || n.size() > 32) return false;
  for (char c : n)
    if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '-')) return false;
  return true;
}
inline bool Has(const std::vector<std::string>& v, const std::string& s) { return std::find(v.begin(), v.end(), s) != v.end(); }

inline long long Area2(const std::vector<Pt>& v) {
  long long s = 0;
  for (size_t i = 0; i < v.size(); ++i) {
    const Pt& a = v[i];
    const Pt& b = v[(i + 1) % v.size()];
    s += a.first * b.second - b.first * a.second;
  }
  return s;
}
inline long long Abs(long long a) { return a < 0 ? -a : a; }

// One quarter-turn step counter-clockwise (seen from above) about (px, py), repeated q times.
inline Pt Turn(Pt p, long long q, long long px, long long py) {
  for (long long k = 0; k < q; ++k) p = Pt{px - (p.second - py), py + (p.first - px)};
  return p;
}
// Scale about c by n/d; false when a coordinate does not stay a whole number.
inline bool ScaleOne(long long p, long long c, long long n, long long d, long long& out) {
  const long long t = (p - c) * n;
  if (t % d != 0) return false;
  out = c + t / d;
  return true;
}

inline std::string PtList(const std::vector<Pt>& v) {
  std::string o;
  for (size_t i = 0; i < v.size(); ++i) o += (i ? ";" : "") + std::to_string(v[i].first) + "," + std::to_string(v[i].second);
  return o;
}
inline std::string P3Text(const P3& p) { return std::to_string(p[0]) + "," + std::to_string(p[1]) + "," + std::to_string(p[2]); }
inline std::string Join(const std::vector<std::string>& v, const std::string& sep) {
  std::string o;
  for (size_t i = 0; i < v.size(); ++i) o += (i ? sep : std::string()) + v[i];
  return o.empty() ? std::string("-") : o;
}
inline long long Volume2(const Ent& e) { return Abs(Area2(e.v)) * (e.z1 - e.z0); }

inline std::string DumpState(const State& s) {
  std::string o;
  for (const Ent& e : s.ents) {
    o += std::string(e.solid ? "solid " : "face ") + std::to_string(e.id) + " layer=" + e.layer + " hidden=" + (e.hidden ? "1" : "0") + " comp=" + (e.comp.empty() ? "-" : e.comp);
    if (e.solid) o += " z=" + std::to_string(e.z0) + "," + std::to_string(e.z1);
    else o += " z=" + std::to_string(e.z0);
    o += " v=" + PtList(e.v) + " origin=" + P3Text(e.org) + " area2=" + std::to_string(Area2(e.v));
    if (e.solid) o += " vol2=" + std::to_string(Volume2(e));
    o += "\n";
  }
  o += "layers " + Join(s.layers, ",") + "\n";
  o += "trays " + Join(s.trays, ",") + "\n";
  o += "axes " + P3Text(s.axes) + "\n";
  o += "cursor " + P3Text(s.cursor) + "\n";
  o += "last_pp " + std::to_string(s.last_pp) + "\n";
  return o;
}

class Document {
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

  std::string Dump() const {
    std::string ids;
    for (int id : sel_) ids += (ids.empty() ? "" : ",") + std::to_string(id);
    return DumpState(s_) + "selection " + (ids.empty() ? std::string("-") : ids) + "\n";
  }

 private:
  struct Step {
    State before;
    std::string label;
  };
  State s_;
  std::vector<int> sel_;
  std::vector<Step> undo_, redo_;

  static Reply Fail(const std::string& cmd, const std::string& why) { return {false, cmd + ": " + why}; }
  static Reply Done(const std::string& cmd, const std::string& text) { return {true, cmd + ": " + text}; }

  void Record(const std::string& label) {
    undo_.push_back(Step{s_, label});
    redo_.clear();
  }
  Ent* Find(long long id) {
    const auto it = std::find_if(s_.ents.begin(), s_.ents.end(), [id](const Ent& e) { return e.id == id; });
    return it == s_.ents.end() ? nullptr : &*it;
  }
  void PruneSelection() {
    std::vector<int> keep;
    for (int id : sel_)
      if (Find(id)) keep.push_back(id);
    sel_ = keep;
  }
  static bool Nums(const std::vector<std::string>& w, size_t from, std::vector<long long>& out) {
    out.clear();
    for (size_t i = from; i < w.size(); ++i) {
      long long a;
      if (!ParseInt(w[i], a)) return false;
      out.push_back(a);
    }
    return true;
  }
  static bool EntInRange(const Ent& e) {
    for (const Pt& p : e.v)
      if (!InRange(p.first) || !InRange(p.second)) return false;
    return InRange(e.z0) && InRange(e.z1) && InRange(e.org[0]) && InRange(e.org[1]) && InRange(e.org[2]);
  }

  Reply Dispatch(const std::string& cmd, const std::vector<std::string>& w) {
    if (cmd == "face_new") return FaceNew(cmd, w);
    if (cmd == "select") return Select(cmd, w);
    if (cmd == "move" || cmd == "rotate" || cmd == "scale" || cmd == "transform" || cmd == "mirror") return Xform(cmd, w);
    if (cmd == "extrude_closed" || cmd == "extrude_normal" || cmd == "push_pull" || cmd == "push_pull_copy" || cmd == "push_pull_repeat") return Extrude(cmd, w);
    if (cmd == "delete" || cmd == "erase_hide") return Remove(cmd, w);
    if (cmd == "set_origin" || cmd == "cursor_set" || cmd == "cursor_world" || cmd == "cursor_active" || cmd == "axes_move") return Points(cmd, w);
    if (cmd == "tray_new" || cmd == "tray_rename" || cmd == "tray_delete") return Trays(cmd, w);
    if (cmd == "layer_new" || cmd == "layer_delete" || cmd == "move_layer") return Layers(cmd, w);
    if (cmd == "make_component" || cmd == "entity_label") return Comps(cmd, w);
    if (cmd == "history") return History(cmd, w);
    if (cmd == "undo" || cmd == "redo") return Walk(cmd, w);
    return Fail(cmd, "unknown command");
  }

  Reply FaceNew(const std::string& cmd, const std::vector<std::string>& w) {
    if (w.size() < 7 || w.size() > 17 || w.size() % 2 == 0) return Fail(cmd, "needs a height and 3 to 8 nodes");
    std::vector<long long> n;
    if (!Nums(w, 0, n)) return Fail(cmd, "bad number");
    for (long long a : n)
      if (!InRange(a)) return Fail(cmd, "coordinate out of range");
    Ent e;
    e.z0 = e.z1 = n[0];
    for (size_t i = 1; i + 1 < n.size(); i += 2) e.v.push_back(Pt{n[i], n[i + 1]});
    if (Area2(e.v) == 0) return Fail(cmd, "the face has no area");
    long long mx = e.v[0].first, my = e.v[0].second;
    for (const Pt& p : e.v) {
      mx = std::min(mx, p.first);
      my = std::min(my, p.second);
    }
    e.org = P3{mx, my, n[0]};
    e.id = s_.next_id;
    Record(cmd);
    ++s_.next_id;
    s_.ents.push_back(e);
    return Done(cmd, "face " + std::to_string(e.id) + " area2 " + std::to_string(Area2(e.v)));
  }

  Reply Select(const std::string& cmd, const std::vector<std::string>& w) {
    if (w.empty()) return Fail(cmd, "needs entity numbers or none");
    if (w.size() == 1 && w[0] == "none") {
      sel_.clear();
      return Done(cmd, "0");
    }
    std::vector<long long> n;
    if (!Nums(w, 0, n)) return Fail(cmd, "bad number");
    for (size_t i = 0; i < n.size(); ++i) {
      if (!Find(n[i])) return Fail(cmd, "no such entity");
      for (size_t j = 0; j < i; ++j)
        if (n[j] == n[i]) return Fail(cmd, "entity listed twice");
    }
    sel_.clear();
    for (long long a : n) sel_.push_back(static_cast<int>(a));
    return Done(cmd, std::to_string(sel_.size()));
  }

  // move dx dy dz | rotate q px py | scale n d cx cy cz | transform n d q dx dy dz | mirror axis c   (all act on the selection)
  Reply Xform(const std::string& cmd, const std::vector<std::string>& w) {
    const size_t want = cmd == "move" ? 3 : cmd == "rotate" ? 3 : cmd == "scale" ? 5 : cmd == "transform" ? 6 : 2;
    if (w.size() != want) return Fail(cmd, "needs " + std::to_string(want) + " words");
    std::vector<long long> n;
    int axis = 0;
    if (cmd == "mirror") {
      if (w[0] != "x" && w[0] != "y" && w[0] != "z") return Fail(cmd, "the axis must be x, y or z");
      axis = w[0] == "x" ? 0 : (w[0] == "y" ? 1 : 2);
      if (!Nums(w, 1, n)) return Fail(cmd, "bad number");
    } else if (!Nums(w, 0, n)) {
      return Fail(cmd, "bad number");
    }
    if (sel_.empty()) return Fail(cmd, "nothing is selected");
    long long sn = 1, sd = 1, q = 0, mx = 0, my = 0, mz = 0, cx = 0, cy = 0, cz = 0, px = 0, py = 0;
    if (cmd == "move") {
      mx = n[0]; my = n[1]; mz = n[2];
      if (mx == 0 && my == 0 && mz == 0) return Fail(cmd, "no movement");
    } else if (cmd == "rotate") {
      q = n[0]; px = n[1]; py = n[2];
      if (q < 1 || q > 3) return Fail(cmd, "the turn must be 1, 2 or 3 quarter turns");
    } else if (cmd == "scale") {
      sn = n[0]; sd = n[1]; cx = n[2]; cy = n[3]; cz = n[4];
      if (sn < 1 || sn > 9999 || sd < 1 || sd > 9999) return Fail(cmd, "the factor parts must be 1 to 9999");
      if (sn == sd) return Fail(cmd, "no change of size");
    } else if (cmd == "transform") {
      sn = n[0]; sd = n[1]; q = n[2]; mx = n[3]; my = n[4]; mz = n[5];
      if (sn < 1 || sn > 9999 || sd < 1 || sd > 9999) return Fail(cmd, "the factor parts must be 1 to 9999");
      if (q < 0 || q > 3) return Fail(cmd, "the turn must be 0 to 3 quarter turns");
      if (sn == sd && q == 0 && mx == 0 && my == 0 && mz == 0) return Fail(cmd, "no change");
    } else {
      if (!InRange(n[0])) return Fail(cmd, "coordinate out of range");
    }
    State r = s_;
    for (int id : sel_) {
      Ent* e = nullptr;
      for (Ent& x : r.ents)
        if (x.id == id) e = &x;
      if (cmd == "mirror") {
        const long long c2 = 2 * n[0];
        if (axis == 0) {
          for (Pt& p : e->v) p.first = c2 - p.first;
          e->org[0] = c2 - e->org[0];
          if (e->solid) std::reverse(e->v.begin(), e->v.end());
        } else if (axis == 1) {
          for (Pt& p : e->v) p.second = c2 - p.second;
          e->org[1] = c2 - e->org[1];
          if (e->solid) std::reverse(e->v.begin(), e->v.end());
        } else {
          const long long a = c2 - e->z1, b = c2 - e->z0;
          e->z0 = a;
          e->z1 = b;
          e->org[2] = c2 - e->org[2];
        }
        continue;
      }
      // scale first, then turn, then move (each command uses the steps it names)
      for (Pt& p : e->v) {
        if (!ScaleOne(p.first, cx, sn, sd, p.first) || !ScaleOne(p.second, cy, sn, sd, p.second)) return Fail(cmd, "a coordinate would not stay a whole number");
      }
      if (!ScaleOne(e->z0, cz, sn, sd, e->z0) || !ScaleOne(e->z1, cz, sn, sd, e->z1) || !ScaleOne(e->org[0], cx, sn, sd, e->org[0]) ||
          !ScaleOne(e->org[1], cy, sn, sd, e->org[1]) || !ScaleOne(e->org[2], cz, sn, sd, e->org[2]))
        return Fail(cmd, "a coordinate would not stay a whole number");
      if (q != 0) {
        for (Pt& p : e->v) p = Turn(p, q, px, py);
        const Pt o = Turn(Pt{e->org[0], e->org[1]}, q, px, py);
        e->org[0] = o.first;
        e->org[1] = o.second;
      }
      for (Pt& p : e->v) {
        p.first += mx;
        p.second += my;
      }
      e->z0 += mz;
      e->z1 += mz;
      e->org[0] += mx;
      e->org[1] += my;
      e->org[2] += mz;
    }
    for (int id : sel_)
      for (const Ent& x : r.ents)
        if (x.id == id && !EntInRange(x)) return Fail(cmd, "coordinate out of range");
    Record(cmd);
    s_ = r;
    return Done(cmd, std::to_string(sel_.size()) + (cmd == "mirror" ? " mirrored" : " changed"));
  }

  // extrude_closed id d | extrude_normal id d | push_pull id d | push_pull_copy id d | push_pull_repeat id
  Reply Extrude(const std::string& cmd, const std::vector<std::string>& w) {
    const size_t want = cmd == "push_pull_repeat" ? 1 : 2;
    if (w.size() != want) return Fail(cmd, "needs " + std::to_string(want) + " numbers");
    std::vector<long long> n;
    if (!Nums(w, 0, n)) return Fail(cmd, "bad number");
    Ent* e = Find(n[0]);
    if (!e) return Fail(cmd, "no such entity");
    long long d = 0;
    if (cmd == "push_pull_repeat") {
      if (s_.last_pp == 0) return Fail(cmd, "no earlier distance");
      d = s_.last_pp;
    } else {
      d = n[1];
    }
    const bool pp = cmd != "extrude_closed" && cmd != "extrude_normal";
    if (cmd == "extrude_closed" || cmd == "extrude_normal") {
      if (e->solid) return Fail(cmd, "the entity is not a face");
      if (d < 1) return Fail(cmd, "the distance must be positive");
    } else {
      if (d == 0) return Fail(cmd, "no movement");
      if (cmd == "push_pull_copy" && e->solid) return Fail(cmd, "the entity is not a face");
    }
    if (!InRange(d)) return Fail(cmd, "coordinate out of range");
    State r = s_;
    Ent* t = nullptr;
    for (Ent& x : r.ents)
      if (x.id == e->id) t = &x;
    std::string text;
    if (pp && t->solid) {
      t->z1 += d;
      if (!InRange(t->z1)) return Fail(cmd, "coordinate out of range");
      if (t->z1 <= t->z0) return Fail(cmd, "the solid would lose its height");
      r.last_pp = d;
      text = "solid " + std::to_string(t->id) + " volume2 " + std::to_string(Volume2(*t));
    } else {
      Ent s = *t;
      s.solid = true;
      const bool up = cmd == "extrude_closed" ? true : (cmd == "extrude_normal" ? Area2(s.v) > 0 : d > 0);
      const long long len = (cmd == "push_pull" || cmd == "push_pull_copy" || cmd == "push_pull_repeat") ? Abs(d) : d;
      if (Area2(s.v) < 0) std::reverse(s.v.begin(), s.v.end());
      if (up) s.z1 = s.z0 + len;
      else s.z0 = s.z1 - len;
      if (!InRange(s.z0) || !InRange(s.z1)) return Fail(cmd, "coordinate out of range");
      s.id = r.next_id++;
      if (cmd != "push_pull_copy") r.ents.erase(std::find_if(r.ents.begin(), r.ents.end(), [&](const Ent& x) { return x.id == e->id; }));
      r.ents.push_back(s);
      if (pp) r.last_pp = d;
      const long long v2 = Volume2(s);
      if (cmd == "extrude_closed") {
        const long long k = static_cast<long long>(s.v.size());
        text = "solid " + std::to_string(s.id) + " vertices " + std::to_string(2 * k) + " edges " + std::to_string(3 * k) + " faces " + std::to_string(k + 2) + " volume2 " + std::to_string(v2);
      } else if (cmd == "extrude_normal") {
        text = "solid " + std::to_string(s.id) + (up ? " up" : " down") + " volume2 " + std::to_string(v2);
      } else {
        text = "solid " + std::to_string(s.id) + (cmd == "push_pull_copy" ? " face kept" : "") + " volume2 " + std::to_string(v2);
      }
    }
    Record(cmd);
    s_ = r;
    PruneSelection();
    return Done(cmd, text);
  }

  Reply Remove(const std::string& cmd, const std::vector<std::string>& w) {
    if (!w.empty()) return Fail(cmd, "takes no words");
    if (sel_.empty()) return Fail(cmd, "nothing is selected");
    State r = s_;
    size_t count = 0;
    if (cmd == "delete") {
      count = sel_.size();
      for (int id : sel_) r.ents.erase(std::find_if(r.ents.begin(), r.ents.end(), [id](const Ent& x) { return x.id == id; }));
    } else {
      for (int id : sel_)
        for (Ent& x : r.ents)
          if (x.id == id && !x.hidden) {
            x.hidden = true;
            ++count;
          }
      if (count == 0) return Fail(cmd, "everything selected is hidden already");
    }
    Record(cmd);
    s_ = r;
    PruneSelection();
    return Done(cmd, std::to_string(count) + (cmd == "delete" ? " deleted" : " hidden"));
  }

  // set_origin x y z | cursor_set x y z | cursor_world | cursor_active | axes_move dx dy dz
  Reply Points(const std::string& cmd, const std::vector<std::string>& w) {
    const size_t want = (cmd == "cursor_world" || cmd == "cursor_active") ? 0 : 3;
    if (w.size() != want) return Fail(cmd, "needs " + std::to_string(want) + " numbers");
    std::vector<long long> n;
    if (!Nums(w, 0, n)) return Fail(cmd, "bad number");
    State r = s_;
    if (cmd == "axes_move") {
      if (n[0] == 0 && n[1] == 0 && n[2] == 0) return Fail(cmd, "no movement");
      for (int i = 0; i < 3; ++i) r.axes[i] += n[i];
      for (long long a : r.axes)
        if (!InRange(a)) return Fail(cmd, "coordinate out of range");
      Record(cmd);
      s_ = r;
      return Done(cmd, "axes " + P3Text(s_.axes));
    }
    if (cmd == "set_origin" || cmd == "cursor_set") {
      for (long long a : n)
        if (!InRange(a)) return Fail(cmd, "coordinate out of range");
    }
    P3 target;
    if (cmd == "cursor_set") {
      target = P3{n[0], n[1], n[2]};
    } else if (cmd == "cursor_world") {
      target = P3{0, 0, 0};
    } else {
      if (sel_.empty()) return Fail(cmd, "nothing is selected");
      Ent* a = nullptr;
      for (Ent& x : r.ents)
        if (x.id == sel_.back()) a = &x;
      if (cmd == "set_origin") {
        if (a->org == P3{n[0], n[1], n[2]}) return Fail(cmd, "the origin is there already");
        a->org = P3{n[0], n[1], n[2]};
        Record(cmd);
        s_ = r;
        return Done(cmd, "entity " + std::to_string(a->id) + " origin " + P3Text(a->org));
      }
      target = a->org;
    }
    if (r.cursor == target) return Fail(cmd, "the cursor is there already");
    r.cursor = target;
    Record(cmd);
    s_ = r;
    return Done(cmd, "cursor " + P3Text(s_.cursor));
  }

  Reply Trays(const std::string& cmd, const std::vector<std::string>& w) {
    const size_t want = cmd == "tray_rename" ? 2 : 1;
    if (w.size() != want) return Fail(cmd, "needs " + std::to_string(want) + " names");
    for (const std::string& t : w)
      if (!GoodName(t)) return Fail(cmd, "bad name");
    State r = s_;
    if (cmd == "tray_new") {
      if (Has(r.trays, w[0])) return Fail(cmd, "a tray of that name exists");
      if (r.trays.size() >= kMaxTrays) return Fail(cmd, "too many trays");
      r.trays.push_back(w[0]);
    } else if (cmd == "tray_rename") {
      const auto it = std::find(r.trays.begin(), r.trays.end(), w[0]);
      if (it == r.trays.end()) return Fail(cmd, "no such tray");
      if (Has(r.trays, w[1])) return Fail(cmd, "a tray of that name exists");
      *it = w[1];
    } else {
      const auto it = std::find(r.trays.begin(), r.trays.end(), w[0]);
      if (it == r.trays.end()) return Fail(cmd, "no such tray");
      r.trays.erase(it);
    }
    Record(cmd);
    s_ = r;
    return Done(cmd, std::to_string(s_.trays.size()) + " trays");
  }

  Reply Layers(const std::string& cmd, const std::vector<std::string>& w) {
    if (w.size() != 1) return Fail(cmd, "needs 1 name");
    if (!GoodName(w[0])) return Fail(cmd, "bad name");
    State r = s_;
    std::string text;
    if (cmd == "layer_new") {
      if (Has(r.layers, w[0])) return Fail(cmd, "a layer of that name exists");
      if (r.layers.size() >= kMaxLayers) return Fail(cmd, "too many layers");
      r.layers.push_back(w[0]);
      text = std::to_string(r.layers.size()) + " layers";
    } else if (cmd == "layer_delete") {
      if (w[0] == "Layer0") return Fail(cmd, "the base layer stays");
      const auto it = std::find(r.layers.begin(), r.layers.end(), w[0]);
      if (it == r.layers.end()) return Fail(cmd, "no such layer");
      r.layers.erase(it);
      size_t moved = 0;
      for (Ent& x : r.ents)
        if (x.layer == w[0]) {
          x.layer = "Layer0";
          ++moved;
        }
      text = std::to_string(moved) + " entities moved to Layer0";
    } else {
      if (sel_.empty()) return Fail(cmd, "nothing is selected");
      if (!Has(r.layers, w[0])) return Fail(cmd, "no such layer");
      size_t moved = 0;
      for (int id : sel_)
        for (Ent& x : r.ents)
          if (x.id == id && x.layer != w[0]) {
            x.layer = w[0];
            ++moved;
          }
      if (moved == 0) return Fail(cmd, "everything selected is on that layer already");
      text = std::to_string(moved) + " moved";
    }
    Record(cmd);
    s_ = r;
    return Done(cmd, text);
  }

  Reply Comps(const std::string& cmd, const std::vector<std::string>& w) {
    const size_t want = cmd == "make_component" ? 2 : 1;
    if (w.size() != want) return Fail(cmd, "needs " + std::to_string(want) + " words");
    long long id;
    if (!ParseInt(w[0], id)) return Fail(cmd, "bad number");
    Ent* e = Find(id);
    if (!e) return Fail(cmd, "no such entity");
    if (cmd == "entity_label") {
      if (e->comp.empty()) return Done(cmd, e->solid ? "solid" : "face");
      return Done(cmd, e->solid ? "solid component" : "component");
    }
    if (!GoodName(w[1])) return Fail(cmd, "bad name");
    if (!e->comp.empty()) return Fail(cmd, "the entity is a component already");
    State r = s_;
    for (Ent& x : r.ents)
      if (x.id == id) x.comp = w[1];
    Record(cmd);
    s_ = r;
    return Done(cmd, "entity " + std::to_string(id) + " is " + w[1]);
  }

  Reply History(const std::string& cmd, const std::vector<std::string>& w) {
    if (!w.empty()) return Fail(cmd, "takes no words");
    std::vector<std::string> u, r;
    for (const Step& s : undo_) u.push_back(s.label);
    for (size_t i = redo_.size(); i > 0; --i) r.push_back(redo_[i - 1].label);
    return Done(cmd, "undo " + Join(u, ",") + " redo " + Join(r, ","));
  }

  Reply Walk(const std::string& cmd, const std::vector<std::string>& w) {
    if (!w.empty()) return Fail(cmd, "takes no words");
    std::vector<Step>& from = cmd == "undo" ? undo_ : redo_;
    std::vector<Step>& to = cmd == "undo" ? redo_ : undo_;
    if (from.empty()) return Fail(cmd, cmd == "undo" ? "nothing to undo" : "nothing to redo");
    Step st = from.back();
    from.pop_back();
    to.push_back(Step{s_, st.label});
    s_ = st.before;
    PruneSelection();
    return Done(cmd, std::string(cmd == "undo" ? "reverted " : "repeated ") + st.label);
  }
};

}  // namespace dino8::kernel::modelingedit
