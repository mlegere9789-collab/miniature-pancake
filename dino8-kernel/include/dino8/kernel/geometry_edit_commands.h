#pragma once

// Geometry edit commands with undo (namespace dino8::kernel::geomedit): a small model document of plan polygons (whole-number nodes, optional edge
// bulge), prisms made from a polygon (morphs), point meshes, windows in axis-aligned walls, profiles, an input origin, a tracker origin and a
// view, changed by one-line text commands. Every command either succeeds or is refused with a message that starts with the command name; a refused
// command changes nothing and records nothing. Commands that change the document are one undo step each; selection and view commands are not.
// All coordinates are whole numbers with an absolute value of at most 99999, so every area and volume stays far from overflow.

#include <algorithm>
#include <array>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace dino8::kernel::geomedit {

struct Reply {
  bool ok = false;
  std::string message;   // for a refusal: "<command>: <reason>"
};

using Pt = std::pair<long long, long long>;

struct Poly {
  int id = 0;
  std::vector<Pt> v;
  std::vector<long long> bulge;   // one per edge (edge i runs from node i to node i+1), 0 = straight
};
struct Morph {
  int id = 0;
  std::vector<Pt> v;
  long long z0 = 0, z1 = 0;
  bool top_flip = false, bottom_flip = false;
  std::vector<int> side_flip;
};
struct Mesh {
  int id = 0;
  std::vector<std::array<long long, 3>> p;   // x y z per point
};
struct Window {
  int id = 0;
  Pt a, b, at;
  int flipped = 0;
};
struct Profile {
  std::string name;
  std::vector<Pt> v;
  std::vector<long long> bulge;
};
struct State {
  std::vector<Poly> polys;
  std::vector<Morph> morphs;
  std::vector<Mesh> meshes;
  std::vector<Window> windows;
  std::vector<Profile> profiles;
  Pt origin{0, 0}, cursor{0, 0}, tracker{0, 0};
  int next_poly = 1, next_morph = 1, next_mesh = 1, next_window = 1;
};
struct View {
  long long cx2 = 0, cy2 = 0, num = 1, den = 1;
};

constexpr long long kLimit = 99999;
constexpr int kMaxNodes = 12;
constexpr long long kViewW = 1000, kViewH = 600;

// On failure the value of 'out' is not set; every caller reads it only after a success.
inline bool ParseInt(const std::string& t, long long& out) {
  size_t i = (!t.empty() && t[0] == '-') ? 1 : 0;
  if (i >= t.size() || t.size() - i > 9) return false;
  for (size_t k = i; k < t.size(); ++k)
    if (t[k] < '0' || t[k] > '9') return false;
  out = std::atoll(t.c_str());
  return true;
}

inline long long Area2(const std::vector<Pt>& v) {
  long long s = 0;
  for (size_t i = 0; i < v.size(); ++i) {
    const Pt& a = v[i];
    const Pt& b = v[(i + 1) % v.size()];
    s += a.first * b.second - b.first * a.second;
  }
  return s;
}
inline bool InRange(long long a) { return a >= -kLimit && a <= kLimit; }
inline int Sign(long long a) { return a > 0 ? 1 : (a < 0 ? -1 : 0); }
inline long long Gcd(long long a, long long b) {
  while (b != 0) {
    const long long t = a % b;
    a = b;
    b = t;
  }
  return a;
}
inline std::string Fraction(long long n, long long d) {
  const long long g = Gcd(n, d);
  n /= g;
  d /= g;
  return d == 1 ? std::to_string(n) : std::to_string(n) + "/" + std::to_string(d);
}
inline bool GoodName(const std::string& n) {
  if (n.empty() || n.size() > 32) return false;
  for (char c : n)
    if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '-')) return false;
  return true;
}
inline std::string Lower(std::string s) {
  for (char& c : s)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return s;
}

inline std::string PtList(const std::vector<Pt>& v) {
  std::string o;
  for (size_t i = 0; i < v.size(); ++i) o += (i ? ";" : "") + std::to_string(v[i].first) + "," + std::to_string(v[i].second);
  return o;
}
inline std::string NumList(const std::vector<long long>& v) {
  std::string o;
  for (size_t i = 0; i < v.size(); ++i) o += (i ? "," : "") + std::to_string(v[i]);
  return o;
}

// The text of the document part of a state (everything an undo step restores).
inline std::string DumpState(const State& s) {
  std::string o;
  for (const Poly& p : s.polys) o += "poly " + std::to_string(p.id) + " v=" + PtList(p.v) + " b=" + NumList(p.bulge) + " area2=" + std::to_string(Area2(p.v)) + "\n";
  for (const Morph& m : s.morphs) {
    std::string sides;
    for (size_t i = 0; i < m.side_flip.size(); ++i) sides += (i ? "," : "") + std::to_string(m.side_flip[i]);
    o += "morph " + std::to_string(m.id) + " v=" + PtList(m.v) + " z=" + std::to_string(m.z0) + "," + std::to_string(m.z1) + " top=" + std::to_string(m.top_flip ? 1 : 0) +
         " bottom=" + std::to_string(m.bottom_flip ? 1 : 0) + " sides=" + sides + " vol2=" + std::to_string(Area2(m.v) * (m.z1 - m.z0)) + "\n";
  }
  for (const Mesh& m : s.meshes) {
    std::string pts;
    long long zsum = 0;
    for (const std::array<long long, 3>& q : m.p) {
      pts += (pts.empty() ? "" : ";") + std::to_string(q[0]) + "," + std::to_string(q[1]) + "," + std::to_string(q[2]);
      zsum += q[2];
    }
    o += "mesh " + std::to_string(m.id) + " pts=" + pts + " zsum=" + std::to_string(zsum) + "\n";
  }
  for (const Window& w : s.windows)
    o += "window " + std::to_string(w.id) + " wall=" + std::to_string(w.a.first) + "," + std::to_string(w.a.second) + "," + std::to_string(w.b.first) + "," +
         std::to_string(w.b.second) + " at=" + std::to_string(w.at.first) + "," + std::to_string(w.at.second) + " flipped=" + std::to_string(w.flipped) + "\n";
  for (const Profile& p : s.profiles) o += "profile " + p.name + " v=" + PtList(p.v) + " b=" + NumList(p.bulge) + " area2=" + std::to_string(Area2(p.v)) + "\n";
  o += "origin " + std::to_string(s.origin.first) + " " + std::to_string(s.origin.second) + "\n";
  o += "cursor " + std::to_string(s.cursor.first) + " " + std::to_string(s.cursor.second) + "\n";
  o += "tracker " + std::to_string(s.tracker.first) + " " + std::to_string(s.tracker.second) + "\n";
  o += "relative " + std::to_string(s.cursor.first - s.tracker.first) + " " + std::to_string(s.cursor.second - s.tracker.second) + "\n";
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
    std::string o = DumpState(s_);
    o += "selection " + (sel_ == 0 ? std::string("-") : std::to_string(sel_)) + "\n";
    o += "view " + std::to_string(view_.cx2) + " " + std::to_string(view_.cy2) + " " + Fraction(view_.num, view_.den) + " hist=" + std::to_string(hist_.size()) + "\n";
    return o;
  }

 private:
  State s_, saved_;
  int sel_ = 0;
  View view_;
  std::vector<View> hist_;
  std::vector<State> undo_, redo_;

  static Reply Fail(const std::string& cmd, const std::string& why) { return {false, cmd + ": " + why}; }
  static Reply Done(const std::string& cmd, const std::string& text) { return {true, cmd + ": " + text}; }

  void Record(const State& before) {
    undo_.push_back(before);
    redo_.clear();
  }
  Poly* FindPoly(long long id) {
    const auto it = std::find_if(s_.polys.begin(), s_.polys.end(), [id](const Poly& p) { return p.id == id; });
    return it == s_.polys.end() ? nullptr : &*it;
  }
  Morph* FindMorph(long long id) {
    const auto it = std::find_if(s_.morphs.begin(), s_.morphs.end(), [id](const Morph& m) { return m.id == id; });
    return it == s_.morphs.end() ? nullptr : &*it;
  }
  bool KeepSelection() const {
    return std::any_of(s_.polys.begin(), s_.polys.end(), [this](const Poly& p) { return p.id == sel_; });
  }
  // Numbers: all words from 'from' on must be whole numbers; 'out' must be empty.
  static bool Nums(const std::vector<std::string>& w, size_t from, std::vector<long long>& out) {
    for (size_t i = from; i < w.size(); ++i) {
      long long v;
      if (!ParseInt(w[i], v)) return false;
      out.push_back(v);
    }
    return true;
  }
  static bool EdgeAxis(const std::vector<Pt>& v, size_t i, long long& dx, long long& dy, long long& len) {
    const Pt& a = v[i];
    const Pt& b = v[(i + 1) % v.size()];
    dx = b.first - a.first;
    dy = b.second - a.second;
    if ((dx != 0) == (dy != 0)) return false;
    len = std::llabs(dx) + std::llabs(dy);
    return true;
  }
  // Moves edge i outward (to the right of its direction) by d; on failure 'why' says why and v is unchanged.
  static bool ShiftEdge(std::vector<Pt>& v, size_t i, long long d, std::string& why) {
    long long dx, dy, len;
    if (!EdgeAxis(v, i, dx, dy, len)) {
      why = "edge is not horizontal or vertical";
      return false;
    }
    std::vector<Pt> r = v;
    const long long nx = Sign(dy) * d, ny = -Sign(dx) * d;
    for (size_t k : {i, (i + 1) % v.size()}) {
      r[k].first += nx;
      r[k].second += ny;
      if (!InRange(r[k].first) || !InRange(r[k].second)) {
        why = "coordinate out of range";
        return false;
      }
    }
    if (Area2(r) <= 0) {
      why = "the polygon would lose its area";
      return false;
    }
    v = r;
    return true;
  }

  Reply Dispatch(const std::string& cmd, const std::vector<std::string>& w) {
    if (cmd == "undo" || cmd == "redo") {
      if (!w.empty()) return Fail(cmd, "takes no arguments");
      std::vector<State>& from = cmd == "undo" ? undo_ : redo_;
      std::vector<State>& to = cmd == "undo" ? redo_ : undo_;
      if (from.empty()) return Fail(cmd, "nothing to " + cmd);
      to.push_back(s_);
      s_ = from.back();
      from.pop_back();
      if (!KeepSelection()) sel_ = 0;
      return Done(cmd, "done");
    }
    if (cmd == "select") {
      if (w.size() != 1) return Fail(cmd, "needs one polygon number or none");
      if (w[0] == "none") {
        sel_ = 0;
        return Done(cmd, "none");
      }
      long long id;
      if (!ParseInt(w[0], id)) return Fail(cmd, "bad number");
      if (!FindPoly(id)) return Fail(cmd, "no such polygon");
      sel_ = static_cast<int>(id);
      return Done(cmd, std::to_string(sel_));
    }
    if (cmd == "save" || cmd == "revert" || cmd == "tracker_reset" || cmd == "fit_window" || cmd == "fit_selection" || cmd == "previous_zoom") {
      if (!w.empty()) return Fail(cmd, "takes no arguments");
      return NoArg(cmd);
    }
    if (cmd == "poly_new") return PolyNew(cmd, w);
    if (cmd == "mesh_new") return MeshNew(cmd, w);
    if (cmd == "window_new") return WindowNew(cmd, w);
    if (cmd == "profile_create") return ProfileCreate(cmd, w);
    if (cmd == "mesh_delete_points") return MeshDelete(cmd, w);
    if (cmd == "pull_face" || cmd == "offset_face" || cmd == "flip_face") return FaceCmd(cmd, w);
    if (cmd == "delete_node" || cmd == "move_node" || cmd == "move_edge" || cmd == "chamfer" || cmd == "curve_edge") return PolyEdit(cmd, w);
    if (cmd == "morph_new" || cmd == "divide_edge" || cmd == "split_morph") return MorphEdit(cmd, w);
    if (cmd == "window_flip") return WindowFlip(cmd, w);
    if (cmd == "local_origin" || cmd == "point") return OriginCmd(cmd, w);
    return Fail(cmd, "unknown command");
  }

  Reply NoArg(const std::string& cmd) {
    if (cmd == "save") {
      saved_ = s_;
      return Done(cmd, "saved");
    }
    if (cmd == "revert") {
      if (DumpState(s_) == DumpState(saved_)) return Fail(cmd, "nothing changed since the last save");
      Record(s_);
      s_ = saved_;
      if (!KeepSelection()) sel_ = 0;
      return Done(cmd, "restored");
    }
    if (cmd == "tracker_reset") {
      if (s_.tracker == s_.cursor) return Fail(cmd, "the tracker origin is already at the point");
      Record(s_);
      s_.tracker = s_.cursor;
      return Done(cmd, std::to_string(s_.tracker.first) + " " + std::to_string(s_.tracker.second));
    }
    if (cmd == "previous_zoom") {
      if (hist_.empty()) return Fail(cmd, "no earlier view");
      view_ = hist_.back();
      hist_.pop_back();
      return Done(cmd, ViewText());
    }
    // fit_window and fit_selection: the nodes of all polygons, or of the selected one
    std::vector<Pt> nodes;
    for (const Poly& p : s_.polys)
      if (cmd == "fit_window" || p.id == sel_) nodes.insert(nodes.end(), p.v.begin(), p.v.end());
    if (nodes.empty()) return Fail(cmd, cmd == "fit_selection" ? "nothing selected" : "nothing to fit");
    long long lo_x = nodes[0].first, hi_x = lo_x, lo_y = nodes[0].second, hi_y = lo_y;
    for (const Pt& q : nodes) {
      lo_x = std::min(lo_x, q.first);
      hi_x = std::max(hi_x, q.first);
      lo_y = std::min(lo_y, q.second);
      hi_y = std::max(hi_y, q.second);
    }
    const long long ww = hi_x - lo_x, hh = hi_y - lo_y;
    long long num = kViewW, den = ww;
    if (kViewH * ww < kViewW * hh) {
      num = kViewH;
      den = hh;
    }
    const long long g = Gcd(num, den);
    hist_.push_back(view_);
    view_ = {lo_x + hi_x, lo_y + hi_y, num / g, den / g};
    return Done(cmd, ViewText());
  }
  std::string ViewText() const { return "centre2 " + std::to_string(view_.cx2) + " " + std::to_string(view_.cy2) + " zoom " + Fraction(view_.num, view_.den); }

  Reply PolyNew(const std::string& cmd, const std::vector<std::string>& w) {
    const size_t count = w.size() / 2;
    if (w.size() % 2 != 0 || count < 3 || count > static_cast<size_t>(kMaxNodes)) return Fail(cmd, "needs 3 to 12 nodes as pairs of numbers");
    std::vector<long long> n;
    if (!Nums(w, 0, n)) return Fail(cmd, "bad number");
    Poly p;
    for (size_t i = 0; i < count; ++i) {
      if (!InRange(n[2 * i]) || !InRange(n[2 * i + 1])) return Fail(cmd, "coordinate out of range");
      p.v.push_back({n[2 * i], n[2 * i + 1]});
    }
    const long long a = Area2(p.v);
    if (a == 0) return Fail(cmd, "the polygon has no area");
    if (a < 0) std::reverse(p.v.begin(), p.v.end());
    p.bulge.assign(count, 0);
    p.id = s_.next_poly;
    Record(s_);
    ++s_.next_poly;
    s_.polys.push_back(p);
    return Done(cmd, "polygon " + std::to_string(p.id) + " area2 " + std::to_string(std::llabs(a)));
  }

  Reply MeshNew(const std::string& cmd, const std::vector<std::string>& w) {
    const size_t count = w.size() / 3;
    if (w.size() % 3 != 0 || count < 3 || count > static_cast<size_t>(kMaxNodes)) return Fail(cmd, "needs 3 to 12 points as triples of numbers");
    std::vector<long long> n;
    if (!Nums(w, 0, n)) return Fail(cmd, "bad number");
    for (long long a : n)
      if (!InRange(a)) return Fail(cmd, "coordinate out of range");
    Mesh m;
    m.id = s_.next_mesh;
    for (size_t i = 0; i < count; ++i) m.p.push_back({n[3 * i], n[3 * i + 1], n[3 * i + 2]});
    Record(s_);
    ++s_.next_mesh;
    s_.meshes.push_back(m);
    return Done(cmd, "mesh " + std::to_string(m.id) + " points " + std::to_string(count));
  }

  Reply WindowNew(const std::string& cmd, const std::vector<std::string>& w) {
    if (w.size() != 6) return Fail(cmd, "needs six numbers");
    std::vector<long long> n;
    if (!Nums(w, 0, n)) return Fail(cmd, "bad number");
    for (long long a : n)
      if (!InRange(a)) return Fail(cmd, "coordinate out of range");
    if ((n[0] == n[2]) == (n[1] == n[3])) return Fail(cmd, "the wall must be horizontal or vertical");
    const bool horizontal = n[1] == n[3];
    const long long along = horizontal ? n[4] : n[5];
    const long long lo = horizontal ? std::min(n[0], n[2]) : std::min(n[1], n[3]);
    const long long hi = horizontal ? std::max(n[0], n[2]) : std::max(n[1], n[3]);
    if (along < lo || along > hi) return Fail(cmd, "the window is outside the wall");
    Window k;
    k.id = s_.next_window;
    k.a = {n[0], n[1]};
    k.b = {n[2], n[3]};
    k.at = {n[4], n[5]};
    Record(s_);
    ++s_.next_window;
    s_.windows.push_back(k);
    return Done(cmd, "window " + std::to_string(k.id));
  }

  Reply WindowFlip(const std::string& cmd, const std::vector<std::string>& w) {
    if (w.size() != 1) return Fail(cmd, "needs one window number");
    long long id;
    if (!ParseInt(w[0], id)) return Fail(cmd, "bad number");
    const auto it = std::find_if(s_.windows.begin(), s_.windows.end(), [id](const Window& k) { return k.id == id; });
    if (it == s_.windows.end()) return Fail(cmd, "no such window");
    Pt r = it->at;
    if (it->a.second == it->b.second)
      r.second = 2 * it->a.second - it->at.second;
    else
      r.first = 2 * it->a.first - it->at.first;
    if (!InRange(r.first) || !InRange(r.second)) return Fail(cmd, "coordinate out of range");
    const size_t index = static_cast<size_t>(it - s_.windows.begin());
    Record(s_);
    Window& t = s_.windows[index];
    t.at = r;
    t.flipped ^= 1;
    return Done(cmd, "at " + std::to_string(r.first) + " " + std::to_string(r.second) + " flipped " + std::to_string(t.flipped));
  }

  Reply OriginCmd(const std::string& cmd, const std::vector<std::string>& w) {
    if (w.size() != 2) return Fail(cmd, "needs two numbers");
    std::vector<long long> n;
    if (!Nums(w, 0, n)) return Fail(cmd, "bad number");
    if (!InRange(n[0]) || !InRange(n[1])) return Fail(cmd, "coordinate out of range");
    if (cmd == "local_origin") {
      if (s_.origin == Pt(n[0], n[1])) return Fail(cmd, "the origin is already there");
      Record(s_);
      s_.origin = {n[0], n[1]};
      return Done(cmd, std::to_string(n[0]) + " " + std::to_string(n[1]));
    }
    const Pt r{s_.origin.first + n[0], s_.origin.second + n[1]};
    if (!InRange(r.first) || !InRange(r.second)) return Fail(cmd, "coordinate out of range");
    Record(s_);
    s_.cursor = r;
    return Done(cmd, std::to_string(r.first) + " " + std::to_string(r.second));
  }

  Reply ProfileCreate(const std::string& cmd, const std::vector<std::string>& w) {
    if (w.size() != 1) return Fail(cmd, "needs one name");
    if (sel_ == 0) return Fail(cmd, "nothing selected");
    if (!GoodName(w[0])) return Fail(cmd, "bad name");
    for (const Profile& p : s_.profiles)
      if (Lower(p.name) == Lower(w[0])) return Fail(cmd, "name already used");
    const Poly* src = FindPoly(sel_);
    Profile p;
    p.name = w[0];
    p.v = src->v;
    p.bulge = src->bulge;
    Record(s_);
    s_.profiles.push_back(p);
    return Done(cmd, p.name + " area2 " + std::to_string(Area2(p.v)));
  }

  Reply MeshDelete(const std::string& cmd, const std::vector<std::string>& w) {
    if (w.size() < 2) return Fail(cmd, "needs a mesh number and point numbers");
    std::vector<long long> n;
    if (!Nums(w, 0, n)) return Fail(cmd, "bad number");
    const auto it = std::find_if(s_.meshes.begin(), s_.meshes.end(), [&n](const Mesh& m) { return m.id == n[0]; });
    if (it == s_.meshes.end()) return Fail(cmd, "no such mesh");
    const size_t count = it->p.size();
    std::vector<bool> gone(count, false);
    for (size_t i = 1; i < n.size(); ++i) {
      if (n[i] < 1 || n[i] > static_cast<long long>(count)) return Fail(cmd, "no such point");
      gone[static_cast<size_t>(n[i] - 1)] = true;
    }
    std::vector<std::array<long long, 3>> kept;
    long long zsum = 0;
    for (size_t i = 0; i < count; ++i) {
      if (gone[i]) continue;
      kept.push_back(it->p[i]);
      zsum += it->p[i][2];
    }
    if (kept.size() < 3) return Fail(cmd, "a mesh keeps at least 3 points");
    const size_t index = static_cast<size_t>(it - s_.meshes.begin());
    Record(s_);
    s_.meshes[index].p = kept;
    return Done(cmd, std::to_string(kept.size()) + " points left, zsum " + std::to_string(zsum));
  }

  Reply PolyEdit(const std::string& cmd, const std::vector<std::string>& w) {
    const size_t want = cmd == "delete_node" ? 2 : (cmd == "move_node" ? 4 : 3);
    if (w.size() != want) return Fail(cmd, "needs " + std::to_string(want) + " numbers");
    std::vector<long long> n;
    if (!Nums(w, 0, n)) return Fail(cmd, "bad number");
    Poly* p = FindPoly(n[0]);
    if (!p) return Fail(cmd, "no such polygon");
    const size_t count = p->v.size();
    if (n[1] < 1 || n[1] > static_cast<long long>(count)) return Fail(cmd, cmd == "delete_node" || cmd == "move_node" || cmd == "chamfer" ? "no such node" : "no such edge");
    const size_t k = static_cast<size_t>(n[1] - 1);
    const size_t prev = k == 0 ? count - 1 : k - 1;
    Poly r = *p;
    std::string text;
    std::string why;
    if (cmd == "delete_node") {
      if (count == 3) return Fail(cmd, "a polygon keeps at least 3 nodes");
      r.v.clear();
      r.bulge.clear();
      for (size_t u = 0; u < count; ++u) {
        if (u == k) continue;
        r.v.push_back(p->v[u]);
        r.bulge.push_back(u == prev ? 0 : p->bulge[u]);
      }
    } else if (cmd == "move_node") {
      if (n[2] == 0 && n[3] == 0) return Fail(cmd, "no movement");
      r.v[k].first += n[2];
      r.v[k].second += n[3];
      if (!InRange(r.v[k].first) || !InRange(r.v[k].second)) return Fail(cmd, "coordinate out of range");
    } else if (cmd == "move_edge") {
      if (n[2] == 0) return Fail(cmd, "no movement");
      if (!ShiftEdge(r.v, k, n[2], why)) return Fail(cmd, why);
    } else if (cmd == "chamfer") {
      const size_t next = (k + 1) % count;
      if (p->bulge[prev] != 0 || p->bulge[k] != 0) return Fail(cmd, "an edge at the node is curved");
      const Pt a = p->v[prev], b = p->v[k], c = p->v[next];
      const long long ax = a.first - b.first, ay = a.second - b.second, cx = c.first - b.first, cy = c.second - b.second;
      const bool a_horizontal = ay == 0 && ax != 0, a_vertical = ax == 0 && ay != 0, c_horizontal = cy == 0 && cx != 0, c_vertical = cx == 0 && cy != 0;
      if (!((a_horizontal && c_vertical) || (a_vertical && c_horizontal))) return Fail(cmd, "the node is not a right-angle corner");
      if (n[2] < 1) return Fail(cmd, "the distance must be positive");
      if (n[2] >= std::llabs(ax) + std::llabs(ay) || n[2] >= std::llabs(cx) + std::llabs(cy)) return Fail(cmd, "the distance reaches the next node");
      if (count + 1 > static_cast<size_t>(kMaxNodes)) return Fail(cmd, "too many nodes");
      const Pt q1{b.first + Sign(ax) * n[2], b.second + Sign(ay) * n[2]};
      const Pt q2{b.first + Sign(cx) * n[2], b.second + Sign(cy) * n[2]};
      r.v[k] = q1;
      r.v.insert(r.v.begin() + static_cast<long>(k) + 1, q2);
      r.bulge.insert(r.bulge.begin() + static_cast<long>(k), 0);
    } else {   // curve_edge
      long long dx, dy, len;
      if (!EdgeAxis(p->v, k, dx, dy, len)) return Fail(cmd, "edge is not horizontal or vertical");
      if (2 * std::llabs(n[2]) > len) return Fail(cmd, "the bulge is more than a half circle");
      if (n[2] == p->bulge[k]) return Fail(cmd, "the edge already has this bulge");
      r.bulge[k] = n[2];
      const long long s = std::llabs(n[2]);
      text = n[2] == 0 ? "straight" : "radius " + Fraction(len * len + 4 * s * s, 8 * s);
    }
    if (Area2(r.v) <= 0) return Fail(cmd, "the polygon would lose its area");
    if (cmd != "curve_edge") text = "area2 " + std::to_string(Area2(r.v));
    const int id = p->id;
    Record(s_);
    *FindPoly(id) = r;
    return Done(cmd, text);
  }

  Reply MorphEdit(const std::string& cmd, const std::vector<std::string>& w) {
    const size_t want = cmd == "split_morph" ? 2 : 3;
    if (w.size() != want) return Fail(cmd, "needs " + std::to_string(want) + " numbers");
    std::vector<long long> n;
    if (!Nums(w, 0, n)) return Fail(cmd, "bad number");
    if (cmd == "morph_new") {
      const Poly* p = FindPoly(n[0]);
      if (!p) return Fail(cmd, "no such polygon");
      if (!InRange(n[1]) || !InRange(n[2])) return Fail(cmd, "coordinate out of range");
      if (n[1] >= n[2]) return Fail(cmd, "the bottom must be below the top");
      Morph m;
      m.id = s_.next_morph;
      m.v = p->v;
      m.z0 = n[1];
      m.z1 = n[2];
      m.side_flip.assign(m.v.size(), 0);
      Record(s_);
      ++s_.next_morph;
      s_.morphs.push_back(m);
      return Done(cmd, "morph " + std::to_string(m.id) + " volume2 " + std::to_string(Area2(m.v) * (m.z1 - m.z0)));
    }
    Morph* m = FindMorph(n[0]);
    if (!m) return Fail(cmd, "no such morph");
    if (cmd == "split_morph") {
      if (n[1] <= m->z0 || n[1] >= m->z1) return Fail(cmd, "the cut is not inside the morph");
      Morph upper = *m;
      upper.id = s_.next_morph;
      upper.z0 = n[1];
      const int low = m->id;
      Record(s_);
      ++s_.next_morph;
      Morph* lower = FindMorph(low);
      lower->z1 = n[1];
      const std::string lower_volume = std::to_string(Area2(lower->v) * (lower->z1 - lower->z0));
      s_.morphs.push_back(upper);   // may move the vector: 'lower' is not used after this line
      return Done(cmd, "morphs " + std::to_string(low) + " " + std::to_string(upper.id) + " volume2 " + lower_volume + " " + std::to_string(Area2(upper.v) * (upper.z1 - upper.z0)));
    }
    // divide_edge
    if (n[1] < 1 || n[1] > static_cast<long long>(m->v.size())) return Fail(cmd, "no such edge");
    const size_t k = static_cast<size_t>(n[1] - 1);
    long long dx, dy, len;
    if (!EdgeAxis(m->v, k, dx, dy, len)) return Fail(cmd, "edge is not horizontal or vertical");
    if (n[2] < 1 || n[2] >= len) return Fail(cmd, "the point is not inside the edge");
    if (m->v.size() + 1 > static_cast<size_t>(kMaxNodes)) return Fail(cmd, "too many nodes");
    const Pt q{m->v[k].first + Sign(dx) * n[2], m->v[k].second + Sign(dy) * n[2]};
    const int id = m->id;
    Record(s_);
    Morph* t = FindMorph(id);
    t->v.insert(t->v.begin() + static_cast<long>(k) + 1, q);
    t->side_flip.insert(t->side_flip.begin() + static_cast<long>(k), t->side_flip[k]);
    return Done(cmd, "nodes " + std::to_string(t->v.size()));
  }

  // A face word: top, bottom or s<N> (side N, an outline edge); 'face' is 0 for top, 1 for bottom and 1 + N for a side.
  static bool ParseFace(const std::string& t, size_t sides, int& face) {
    if (t == "top" || t == "bottom") {
      face = t == "top" ? 0 : 1;
      return true;
    }
    long long s;
    if (t[0] != 's' || !ParseInt(t.substr(1), s) || s < 1 || s > static_cast<long long>(sides)) return false;
    face = static_cast<int>(s) + 1;
    return true;
  }

  // pull_face and offset_face: <morph> <face> <distance>; flip_face: <morph> <face>.
  Reply FaceCmd(const std::string& cmd, const std::vector<std::string>& w) {
    const size_t want = cmd == "flip_face" ? 2 : 3;
    if (w.size() != want) return Fail(cmd, "needs " + std::to_string(want) + " words");
    long long id, d = 0;
    if (!ParseInt(w[0], id) || (want == 3 && !ParseInt(w[2], d))) return Fail(cmd, "bad number");
    Morph* m = FindMorph(id);
    if (!m) return Fail(cmd, "no such morph");
    int face;
    if (!ParseFace(w[1], m->v.size(), face)) return Fail(cmd, "no such face");
    Morph r = *m;
    if (cmd == "flip_face") {
      if (face == 0) r.top_flip = !r.top_flip;
      if (face == 1) r.bottom_flip = !r.bottom_flip;
      if (face >= 2) r.side_flip[static_cast<size_t>(face - 2)] ^= 1;
      const bool now = face == 0 ? r.top_flip : (face == 1 ? r.bottom_flip : r.side_flip[static_cast<size_t>(face - 2)] != 0);
      Record(s_);
      *FindMorph(id) = r;
      return Done(cmd, w[1] + " reversed " + std::to_string(now ? 1 : 0));
    }
    if (cmd == "pull_face" && d < 1) return Fail(cmd, "the distance must be positive");
    if (cmd == "offset_face" && d == 0) return Fail(cmd, "no movement");
    if (face == 0) r.z1 += d;
    if (face == 1) r.z0 -= d;
    std::string why;
    if (face >= 2 && !ShiftEdge(r.v, static_cast<size_t>(face - 2), d, why)) return Fail(cmd, why);
    if (!InRange(r.z0) || !InRange(r.z1)) return Fail(cmd, "coordinate out of range");
    if (r.z0 >= r.z1) return Fail(cmd, "the morph would lose its height");
    Record(s_);
    *FindMorph(id) = r;
    return Done(cmd, "volume2 " + std::to_string(Area2(r.v) * (r.z1 - r.z0)));
  }
};

}  // namespace dino8::kernel::geomedit
