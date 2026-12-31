#pragma once

// Element document with edit commands (header only, namespace dino8::kernel::elementedit).
// A document holds elements; an element is a named kind with points, numbers, a name and references to other elements.
// Create takes the text of each argument, checks it against the kind's declared argument list and refuses everything else with a
// message that names the kind and the argument. Edit commands (move, copy, rotate, mirror, scale, align, offset, array, delete,
// pin, group, displace, paste, project north and base point) each build the complete result first and apply it as one step, or
// refuse with a message and change nothing. Every step that changes the document is one undo entry; a command that leaves the
// document as it was adds none. Save writes the whole document as text and Load reads such text back.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace dino8::kernel::elementedit {

struct V3 {
  double x = 0, y = 0, z = 0;
};
inline V3 Add(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V3 Sub(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V3 Mul(V3 a, double f) { return {a.x * f, a.y * f, a.z * f}; }
inline double Dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 Cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline double Len(V3 a) { return std::sqrt(Dot(a, a)); }

constexpr double kMaxCoord = 1e9;
constexpr double kTiny = 1e-9;
constexpr double kPi = 3.14159265358979323846;

struct KindSpec {
  const char* name;
  const char* args;  // blank separated role:name; roles P point, Q point list (at least the count after the last colon), R real, L positive length, N whole number (lo:hi), T text, E level
  int dim;           // power of the scale factor the measure follows: 0 none, 1 length, 2 area, 3 volume
};

inline const std::vector<KindSpec>& Kinds() {
  static const std::vector<KindSpec> k = {
      {"level", "R:elevation", 0},
      {"level_named", "R:elevation T:name", 0},
      {"grid_line", "P:a P:b", 1},
      {"grid_plan", "P:a P:b", 1},
      {"wall_height", "P:a P:b L:height", 2},
      {"wall_levels", "P:a P:b E:base E:top", 2},
      {"floor_outline", "Q:outline:3 L:thickness", 2},
      {"model_curve", "P:a P:b", 1},
      {"beam", "P:a P:b", 1},
      {"brace", "P:a P:b", 1},
      {"column", "P:a P:b", 1},
      {"cuboid", "P:origin L:lx L:ly L:lz", 3},
      {"cuboid_corners", "P:a P:b", 3},
      {"cylinder", "P:base L:radius L:height", 3},
      {"sphere", "P:centre L:radius", 3},
      {"circle", "P:centre L:radius", 1},
      {"circle_three", "P:a P:b P:c", 1},
      {"arc_sweep", "P:centre L:radius R:start R:sweep", 1},
      {"polygon_regular", "P:centre L:radius N:count:3:1000", 2},
      {"rectangle", "P:a P:b", 2},
      {"polycurve", "Q:points:2", 1},
      {"line", "P:a P:b", 1},
      {"point", "P:at", 0},
      {"vector_xyz", "R:x R:y R:z", 0},
      {"vector_two", "P:a P:b", 1},
      {"bbox", "P:a P:b", 3},
      {"uv", "R:u R:v", 0},
      {"color_argb", "N:a:0:255 N:r:0:255 N:g:0:255 N:b:0:255", 0},
  };
  return k;
}

inline const KindSpec* FindKind(const std::string& name) {
  for (const KindSpec& k : Kinds())
    if (name == k.name) return &k;
  return nullptr;
}

struct Element {
  int id = 0;
  std::string kind;
  std::vector<V3> pts;
  std::vector<double> vals;  // the numbers of the R, L and N arguments in argument order
  std::string name;
  std::vector<int> refs;
  bool pinned = false;
  int group = 0;
  V3 disp;
  double m = 0;  // the measure of the kind: length, area or volume, or the number the kind is about
};

struct Project {
  double true_north = 0;
  double project_north = 0;
  V3 base;
  bool base_pinned = false;
};

struct State {
  std::map<int, Element> els;
  int next_id = 1;
  int next_group = 1;
  std::map<int, std::string> groups;
  Project proj;
};

inline bool ParseReal(const std::string& t, double& v, double limit = kMaxCoord) {
  if (t.empty()) return false;
  for (char c : t)
    if (!((c >= '0' && c <= '9') || c == '+' || c == '-' || c == '.' || c == 'e' || c == 'E')) return false;
  char* end = nullptr;
  double d = std::strtod(t.c_str(), &end);
  if (end != t.c_str() + t.size()) return false;
  if (!std::isfinite(d) || std::fabs(d) > limit) return false;
  v = d;
  return true;
}

inline bool ParseWhole(const std::string& t, long long& v) {
  if (t.empty() || t.size() > 9) return false;
  size_t i = (t[0] == '-' || t[0] == '+') ? 1 : 0;
  if (i == t.size()) return false;
  long long r = 0;
  for (; i < t.size(); ++i) {
    if (t[i] < '0' || t[i] > '9') return false;
    r = r * 10 + (t[i] - '0');
  }
  v = (t[0] == '-') ? -r : r;
  return true;
}

inline bool ParsePoint(const std::string& t, V3& p) {
  size_t a = t.find(',');
  if (a == std::string::npos) return false;
  size_t b = t.find(',', a + 1);
  if (b == std::string::npos) return false;
  if (t.find(',', b + 1) != std::string::npos) return false;
  return ParseReal(t.substr(0, a), p.x) && ParseReal(t.substr(a + 1, b - a - 1), p.y) && ParseReal(t.substr(b + 1), p.z);
}

inline std::vector<std::string> Split(const std::string& s, char sep) {
  std::vector<std::string> out;
  std::string cur;
  for (char c : s) {
    if (c == sep) {
      out.push_back(cur);
      cur.clear();
    } else {
      cur.push_back(c);
    }
  }
  out.push_back(cur);
  return out;
}

inline std::string Num(double v) {
  if (v == 0) v = 0;  // negative zero is written as 0 so that equal documents have equal text
  char b[64];
  std::snprintf(b, sizeof b, "%.17g", v);
  return b;
}

inline bool Within(V3 p) { return std::fabs(p.x) <= kMaxCoord && std::fabs(p.y) <= kMaxCoord && std::fabs(p.z) <= kMaxCoord; }
inline bool SameZ(V3 a, V3 b) { return std::fabs(a.z - b.z) <= kTiny; }
inline bool Distinct(V3 a, V3 b) { return Len(Sub(b, a)) > kTiny; }

// Text of the whole document in a fixed order: the same document always gives the same text.
inline std::string Dump(const State& s) {
  std::string o = "dino8-elementdoc 1\n";
  o += "next_id " + std::to_string(s.next_id) + "\n";
  o += "next_group " + std::to_string(s.next_group) + "\n";
  o += "project " + Num(s.proj.true_north) + " " + Num(s.proj.project_north) + " " + Num(s.proj.base.x) + " " + Num(s.proj.base.y) + " " +
       Num(s.proj.base.z) + " " + (s.proj.base_pinned ? "1" : "0") + "\n";
  for (const auto& g : s.groups) o += "group " + std::to_string(g.first) + " " + g.second + "\n";
  for (const auto& kv : s.els) {
    const Element& e = kv.second;
    o += "element " + std::to_string(e.id) + " " + e.kind + " " + (e.pinned ? "1" : "0") + " " + std::to_string(e.group) + " " + Num(e.disp.x) + " " +
         Num(e.disp.y) + " " + Num(e.disp.z) + " " + Num(e.m);
    o += " vals " + std::to_string(e.vals.size());
    for (double v : e.vals) o += " " + Num(v);
    o += " pts " + std::to_string(e.pts.size());
    for (V3 p : e.pts) o += " " + Num(p.x) + " " + Num(p.y) + " " + Num(p.z);
    o += " refs " + std::to_string(e.refs.size());
    for (int r : e.refs) o += " " + std::to_string(r);
    o += " name " + e.name + "\n";
  }
  return o;
}

class Doc {
 public:
  const State& Cur() const { return cur_; }
  const Element* Find(int id) const {
    auto it = cur_.els.find(id);
    return it == cur_.els.end() ? nullptr : &it->second;
  }
  size_t Count() const { return cur_.els.size(); }
  size_t UndoDepth() const { return undo_.size(); }
  size_t RedoDepth() const { return redo_.size(); }
  V3 DisplayPoint(int id, size_t i) const {
    const Element* e = Find(id);
    return Add(e->pts[i], e->disp);
  }
  std::string GroupName(int gid) const {
    auto it = cur_.groups.find(gid);
    return it == cur_.groups.end() ? std::string() : it->second;
  }
  size_t ClipboardSize() const { return clip_.size(); }
  std::string Save() const { return Dump(cur_); }

  bool Undo() {
    if (undo_.empty()) return false;
    redo_.push_back(cur_);
    cur_ = undo_.back();
    undo_.pop_back();
    return true;
  }
  bool Redo() {
    if (redo_.empty()) return false;
    undo_.push_back(cur_);
    cur_ = redo_.back();
    redo_.pop_back();
    return true;
  }

  // ---- creation ----
  int Create(const std::string& kind, const std::vector<std::string>& args, std::string& msg) {
    const KindSpec* ks = FindKind(kind);
    if (!ks) return Fail(msg, "unknown kind '" + kind + "'");
    std::vector<std::string> spec = Split(ks->args, ' ');
    if (args.size() != spec.size())
      return Fail(msg, kind + ": expected " + std::to_string(spec.size()) + " arguments, got " + std::to_string(args.size()));
    State n = cur_;
    Element e;
    e.kind = kind;
    for (size_t i = 0; i < spec.size(); ++i) {
      std::vector<std::string> f = Split(spec[i], ':');
      const std::string& aname = f[1];
      const std::string& tx = args[i];
      std::string bad = kind + ": argument '" + aname + "' ";
      char role = f[0][0];
      if (role == 'P') {
        V3 p;
        if (!ParsePoint(tx, p)) return Fail(msg, bad + "is not a point x,y,z of finite numbers within the model limit");
        e.pts.push_back(p);
      } else if (role == 'Q') {
        size_t need = static_cast<size_t>(std::atoi(f[2].c_str()));
        std::vector<std::string> parts = Split(tx, ';');
        if (parts.size() < need) return Fail(msg, bad + "needs at least " + f[2] + " points");
        for (const std::string& part : parts) {
          V3 p;
          if (!ParsePoint(part, p)) return Fail(msg, bad + "has a point that is not x,y,z of finite numbers within the model limit");
          e.pts.push_back(p);
        }
      } else if (role == 'R') {
        double v;
        if (!ParseReal(tx, v)) return Fail(msg, bad + "is not a finite number within the model limit");
        e.vals.push_back(v);
      } else if (role == 'L') {
        double v;
        if (!ParseReal(tx, v) || v <= 0) return Fail(msg, bad + "must be a number above zero within the model limit");
        e.vals.push_back(v);
      } else if (role == 'N') {
        long long w;
        long long lo = std::atoll(f[2].c_str()), hi = std::atoll(f[3].c_str());
        if (!ParseWhole(tx, w) || w < lo || w > hi)
          return Fail(msg, bad + "must be a whole number from " + f[2] + " to " + f[3]);
        e.vals.push_back(static_cast<double>(w));
      } else if (role == 'T') {
        if (tx.empty() || tx.size() > 40) return Fail(msg, bad + "must be 1 to 40 characters");
        for (char c : tx)
          if (static_cast<unsigned char>(c) < 0x20 || c == 0x7f) return Fail(msg, bad + "must not hold control characters");
        e.name = tx;
      } else {  // E
        long long w;
        const Element* r = nullptr;
        if (ParseWhole(tx, w) && w >= 1 && w <= 999999999) r = FindIn(n, static_cast<int>(w));
        if (!r || (r->kind != "level" && r->kind != "level_named")) return Fail(msg, bad + "must be the id of an existing level");
        e.refs.push_back(r->id);
      }
    }
    if (!Check(ks, e, n, msg)) return 0;
    e.id = n.next_id++;
    int id = e.id;
    n.els[id] = e;
    Commit(n);
    return id;
  }

  // ---- selection helpers ----
  bool Pick(const State& s, const std::vector<int>& ids, bool need_pts, bool not_pinned, std::vector<int>& out, std::string& msg) const {
    out = ids;
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    if (out.empty()) return Fail(msg, "nothing is selected") != 0;
    for (int id : out) {
      const Element* e = FindIn(s, id);
      if (!e) return Fail(msg, "no element with id " + std::to_string(id)) != 0;
      if (need_pts && e->pts.empty()) return Fail(msg, "element " + std::to_string(id) + " (" + e->kind + ") has no position") != 0;
      if (not_pinned && e->pinned) return Fail(msg, "element " + std::to_string(id) + " is pinned") != 0;
    }
    return true;
  }

  // ---- edit commands ----
  bool Move(const std::vector<int>& ids, V3 d, bool constrain, std::string& msg) {
    if (!Vec(d, "move vector", msg)) return false;
    if (constrain) d = Constrained(d);
    return Transform(ids, [d](V3 p) { return Add(p, d); }, 1.0, false, nullptr, msg);
  }
  bool Copy(const std::vector<int>& ids, V3 d, int count, bool constrain, std::vector<int>& made, std::string& msg) {
    if (count < 1 || count > 100) return Fail(msg, "copy count must be 1 to 100") != 0;
    if (!Vec(d, "copy vector", msg)) return false;
    if (constrain) d = Constrained(d);
    State n = cur_;
    std::vector<int> sel;
    if (!Pick(n, ids, true, false, sel, msg)) return false;
    made.clear();
    for (int k = 1; k <= count; ++k) {
      V3 dk = Mul(d, k);
      for (int id : sel)
        if (!Duplicate(n, id, [dk](V3 p) { return Add(p, dk); }, 1.0, made, msg)) return false;
    }
    Commit(n);
    return true;
  }
  bool Rotate(const std::vector<int>& ids, V3 origin, V3 axis, double deg, bool copy, std::vector<int>& made, std::string& msg) {
    if (!Vec(origin, "rotation origin", msg) || !Vec(axis, "rotation axis", msg)) return false;
    if (!std::isfinite(deg) || std::fabs(deg) > 360) return Fail(msg, "rotation angle must be from -360 to 360 degrees") != 0;
    if (Len(axis) < kTiny) return Fail(msg, "rotation axis must not be zero") != 0;
    V3 k = Mul(axis, 1.0 / Len(axis));
    double c = std::cos(deg * kPi / 180.0), sn = std::sin(deg * kPi / 180.0);
    auto f = [=](V3 p) {
      V3 v = Sub(p, origin);
      V3 r = Add(Add(Mul(v, c), Mul(Cross(k, v), sn)), Mul(k, Dot(k, v) * (1 - c)));
      return Add(origin, r);
    };
    return Transform(ids, f, 1.0, copy, &made, msg);
  }
  bool Mirror(const std::vector<int>& ids, V3 origin, V3 normal, bool copy, std::vector<int>& made, std::string& msg) {
    if (!Vec(origin, "mirror plane point", msg) || !Vec(normal, "mirror plane normal", msg)) return false;
    if (Len(normal) < kTiny) return Fail(msg, "mirror plane normal must not be zero") != 0;
    V3 u = Mul(normal, 1.0 / Len(normal));
    auto f = [=](V3 p) { return Sub(p, Mul(u, 2 * Dot(Sub(p, origin), u))); };
    return Transform(ids, f, 1.0, copy, &made, msg);
  }
  bool Scale(const std::vector<int>& ids, V3 origin, double factor, std::string& msg) {
    if (!Vec(origin, "scale origin", msg)) return false;
    if (!(factor > 0) || factor > 1e6) return Fail(msg, "scale factor must be above 0 and at most 1000000") != 0;
    auto f = [=](V3 p) { return Add(origin, Mul(Sub(p, origin), factor)); };
    return Transform(ids, f, factor, false, nullptr, msg);
  }
  bool ScaleByPicks(const std::vector<int>& ids, V3 origin, V3 ref, V3 target, std::string& msg) {
    if (!Vec(origin, "scale origin", msg) || !Vec(ref, "reference point", msg) || !Vec(target, "target point", msg)) return false;
    double a = Len(Sub(ref, origin)), b = Len(Sub(target, origin));
    if (a < kTiny) return Fail(msg, "reference point must differ from the scale origin") != 0;
    if (b < kTiny) return Fail(msg, "target point must differ from the scale origin") != 0;
    return Scale(ids, origin, b / a, msg);
  }
  // Moves the elements from the frame (o1, x1, y1) into the frame (o2, x2, y2); the frame z axis is x cross y.
  bool ChangeFrame(const std::vector<int>& ids, V3 o1, V3 x1, V3 y1, V3 o2, V3 x2, V3 y2, std::string& msg) {
    V3 a[3], b[3];
    if (!Frame(o1, x1, y1, "source frame", a, msg) || !Frame(o2, x2, y2, "target frame", b, msg)) return false;
    auto f = [=](V3 p) {
      V3 v = Sub(p, o1);
      double c0 = Dot(v, a[0]), c1 = Dot(v, a[1]), c2 = Dot(v, a[2]);
      return Add(o2, Add(Add(Mul(b[0], c0), Mul(b[1], c1)), Mul(b[2], c2)));
    };
    return Transform(ids, f, 1.0, false, nullptr, msg);
  }
  // Aligns each selected element on its own so that its lowest coordinate along axis (0 x, 1 y, 2 z) equals target.
  bool Align(const std::vector<int>& ids, int axis, double target, std::string& msg) {
    if (axis < 0 || axis > 2) return Fail(msg, "axis must be 0, 1 or 2") != 0;
    if (!std::isfinite(target) || std::fabs(target) > kMaxCoord) return Fail(msg, "alignment target is outside the model limit") != 0;
    State n = cur_;
    std::vector<int> sel;
    if (!Pick(n, ids, true, true, sel, msg)) return false;
    for (int id : sel) {
      Element& e = n.els[id];
      double lo = Comp(e.pts[0], axis);
      for (V3 p : e.pts) lo = std::min(lo, Comp(p, axis));
      double d = target - lo;
      for (V3& p : e.pts) {
        if (axis == 0) p.x += d;
        else if (axis == 1) p.y += d;
        else p.z += d;
        if (!Within(p)) return Fail(msg, "result is outside the model limit") != 0;
      }
    }
    Commit(n);
    return true;
  }
  // Offsets a straight element (two points, not vertical) sideways in the plan by dist; positive is to the left of a to b.
  bool Offset(int id, double dist, bool copy, std::vector<int>& made, std::string& msg) {
    if (!std::isfinite(dist) || dist == 0 || std::fabs(dist) > kMaxCoord) return Fail(msg, "offset distance must be a nonzero number within the model limit") != 0;
    return OffsetBy(id, copy, made, msg, [dist](V3, V3, double) { return dist; });
  }
  // Offsets so that the element passes through the picked point.
  bool OffsetPicked(int id, V3 pick, bool copy, std::vector<int>& made, std::string& msg) {
    if (!Vec(pick, "picked point", msg)) return false;
    return OffsetBy(id, copy, made, msg, [pick](V3 a, V3 b, double len) { return ((b.x - a.x) * (pick.y - a.y) - (b.y - a.y) * (pick.x - a.x)) / len; });
  }
  // Array of count members (the original and count-1 copies) at multiples of d; group makes the members one group.
  bool Array(const std::vector<int>& ids, int count, V3 d, bool constrain, bool group, std::vector<int>& made, std::string& msg) {
    if (count < 2 || count > 1000) return Fail(msg, "array count must be 2 to 1000") != 0;
    if (!Vec(d, "array vector", msg)) return false;
    if (constrain) d = Constrained(d);
    State n = cur_;
    std::vector<int> sel;
    if (!Pick(n, ids, true, false, sel, msg)) return false;
    if (group)
      for (int id : sel)
        if (n.els[id].group != 0) return Fail(msg, "element " + std::to_string(id) + " is already in a group") != 0;
    made.clear();
    for (int k = 1; k < count; ++k) {
      V3 dk = Mul(d, k);
      for (int id : sel)
        if (!Duplicate(n, id, [dk](V3 p) { return Add(p, dk); }, 1.0, made, msg)) return false;
    }
    if (group) {
      int gid = n.next_group++;
      n.groups[gid] = "array-" + std::to_string(gid);
      for (int id : sel) n.els[id].group = gid;
      for (int id : made) n.els[id].group = gid;
    }
    Commit(n);
    return true;
  }
  bool Delete(const std::vector<int>& ids, std::string& msg) {
    State n = cur_;
    std::vector<int> sel;
    if (!Pick(n, ids, false, true, sel, msg)) return false;
    std::set<int> gone(sel.begin(), sel.end());
    for (const auto& kv : n.els) {
      if (gone.count(kv.first)) continue;
      for (int r : kv.second.refs)
        if (gone.count(r)) return Fail(msg, "element " + std::to_string(r) + " is used by element " + std::to_string(kv.first)) != 0;
    }
    for (int id : sel) n.els.erase(id);
    Prune(n);
    Commit(n);
    return true;
  }
  bool SetPinned(const std::vector<int>& ids, bool on, std::string& msg) {
    State n = cur_;
    std::vector<int> sel;
    if (!Pick(n, ids, false, false, sel, msg)) return false;
    for (int id : sel) n.els[id].pinned = on;
    Commit(n);
    return true;
  }
  bool Group(const std::vector<int>& ids, const std::string& name, int& gid, std::string& msg) {
    State n = cur_;
    std::vector<int> sel;
    if (!Pick(n, ids, false, false, sel, msg)) return false;
    if (sel.size() < 2) return Fail(msg, "a group needs at least two elements") != 0;
    if (name.empty() || name.size() > 40) return Fail(msg, "group name must be 1 to 40 characters") != 0;
    for (char c : name)
      if (static_cast<unsigned char>(c) < 0x20 || c == 0x7f) return Fail(msg, "group name must not hold control characters") != 0;
    for (const auto& g : n.groups)
      if (g.second == name) return Fail(msg, "group name '" + name + "' is already used") != 0;
    for (int id : sel)
      if (n.els[id].group != 0) return Fail(msg, "element " + std::to_string(id) + " is already in a group") != 0;
    gid = n.next_group++;
    n.groups[gid] = name;
    for (int id : sel) n.els[id].group = gid;
    Commit(n);
    return true;
  }
  // Display displacement: shows the elements shifted by v without changing their model points (zero clears it).
  bool Displace(const std::vector<int>& ids, V3 v, std::string& msg) {
    if (!Vec(v, "displacement", msg)) return false;
    State n = cur_;
    std::vector<int> sel;
    if (!Pick(n, ids, true, false, sel, msg)) return false;
    for (int id : sel) n.els[id].disp = v;
    Commit(n);
    return true;
  }

  // ---- clipboard (not part of the undo history) ----
  bool CopyToClipboard(const std::vector<int>& ids, std::string& msg) {
    std::vector<int> sel;
    if (!Pick(cur_, ids, true, false, sel, msg)) return false;
    clip_.clear();
    for (int id : sel) clip_.push_back(cur_.els[id]);
    return true;
  }
  bool PasteSamePlace(std::vector<int>& made, std::string& msg) {
    return PasteMoved(V3(), made, msg);
  }
  // Pastes so that the lowest corner of the pasted points lands on target.
  bool PastePicked(V3 target, std::vector<int>& made, std::string& msg) {
    if (!Vec(target, "paste target", msg)) return false;
    if (clip_.empty()) return Fail(msg, "the clipboard is empty") != 0;
    V3 lo = clip_[0].pts[0];
    for (const Element& e : clip_)
      for (V3 p : e.pts) lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)};
    return PasteMoved(Sub(target, lo), made, msg);
  }

  // ---- project ----
  static double Wrap(double deg) {
    double r = std::fmod(deg, 360.0);
    if (r > 180) r -= 360;
    if (r <= -180) r += 360;
    return r;
  }
  bool RotateTrueNorth(double deg, std::string& msg) {
    if (!std::isfinite(deg) || std::fabs(deg) > 360) return Fail(msg, "angle must be from -360 to 360 degrees") != 0;
    State n = cur_;
    n.proj.true_north = Wrap(n.proj.true_north + deg);
    Commit(n);
    return true;
  }
  // Turns the whole model, pinned elements too, about the vertical line through the project base point.
  bool RotateProjectNorth(double deg, std::string& msg) {
    if (!std::isfinite(deg) || std::fabs(deg) > 360) return Fail(msg, "angle must be from -360 to 360 degrees") != 0;
    State n = cur_;
    double c = std::cos(deg * kPi / 180.0), sn = std::sin(deg * kPi / 180.0);
    V3 b = n.proj.base;
    for (auto& kv : n.els)
      for (V3& p : kv.second.pts) {
        double dx = p.x - b.x, dy = p.y - b.y;
        p.x = b.x + dx * c - dy * sn;
        p.y = b.y + dx * sn + dy * c;
        if (!Within(p)) return Fail(msg, "result is outside the model limit") != 0;
      }
    n.proj.project_north = Wrap(n.proj.project_north + deg);
    Commit(n);
    return true;
  }
  // Moves the whole model and the base point with it; refused while the base point is pinned.
  bool RelocateProject(V3 d, std::string& msg) {
    if (!Vec(d, "relocation vector", msg)) return false;
    if (cur_.proj.base_pinned) return Fail(msg, "the project base point is pinned") != 0;
    State n = cur_;
    for (auto& kv : n.els)
      for (V3& p : kv.second.pts) {
        p = Add(p, d);
        if (!Within(p)) return Fail(msg, "result is outside the model limit") != 0;
      }
    n.proj.base = Add(n.proj.base, d);
    if (!Within(n.proj.base)) return Fail(msg, "result is outside the model limit") != 0;
    Commit(n);
    return true;
  }
  bool SetBasePoint(V3 p, std::string& msg) {
    if (!Vec(p, "base point", msg)) return false;
    if (cur_.proj.base_pinned) return Fail(msg, "the project base point is pinned") != 0;
    State n = cur_;
    n.proj.base = p;
    Commit(n);
    return true;
  }
  bool PinBasePoint(bool on) {
    State n = cur_;
    n.proj.base_pinned = on;
    Commit(n);
    return true;
  }

  // ---- load ----
  bool Load(const std::string& text, std::string& msg) {
    State s;
    std::vector<std::string> lines = Split(text, '\n');
    if (lines.empty() || lines[0] != "dino8-elementdoc 1") return Fail(msg, "line 1: not a document text") != 0;
    int next_id = -1, next_group = -1;
    bool have_proj = false;
    std::vector<Element> read;
    for (size_t i = 1; i < lines.size(); ++i) {
      const std::string& ln = lines[i];
      if (ln.empty()) continue;
      std::string where = "line " + std::to_string(i + 1) + ": ";
      std::vector<std::string> t = Split(ln, ' ');
      long long w;
      if (t[0] == "next_id" || t[0] == "next_group") {
        if (t.size() != 2 || !ParseWhole(t[1], w) || w < 1) return Fail(msg, where + "bad counter") != 0;
        (t[0] == "next_id" ? next_id : next_group) = static_cast<int>(w);
      } else if (t[0] == "project") {
        if (t.size() != 7) return Fail(msg, where + "bad project line") != 0;
        double v[5];
        for (int k = 0; k < 5; ++k)
          if (!ParseReal(t[1 + k], v[k])) return Fail(msg, where + "bad number") != 0;
        if (t[6] != "0" && t[6] != "1") return Fail(msg, where + "bad flag") != 0;
        s.proj.true_north = v[0];
        s.proj.project_north = v[1];
        s.proj.base = {v[2], v[3], v[4]};
        s.proj.base_pinned = t[6] == "1";
        have_proj = true;
      } else if (t[0] == "group") {
        if (t.size() < 3 || !ParseWhole(t[1], w) || w < 1) return Fail(msg, where + "bad group line") != 0;
        std::string nm = ln.substr(ln.find(' ', 6) + 1);
        if (s.groups.count(static_cast<int>(w))) return Fail(msg, where + "group id repeated") != 0;
        s.groups[static_cast<int>(w)] = nm;
      } else if (t[0] == "element") {
        Element e;
        if (!ReadElement(ln, t, e, where, msg)) return false;
        read.push_back(e);
      } else {
        return Fail(msg, where + "unknown line") != 0;
      }
    }
    if (next_id < 0 || next_group < 0 || !have_proj) return Fail(msg, "a counter or the project line is missing") != 0;
    for (const Element& e : read) {
      if (e.id >= next_id) return Fail(msg, "element id " + std::to_string(e.id) + " is not below next_id") != 0;
      if (s.els.count(e.id)) return Fail(msg, "element id " + std::to_string(e.id) + " repeated") != 0;
      if (e.group != 0 && !s.groups.count(e.group)) return Fail(msg, "element " + std::to_string(e.id) + " names a missing group") != 0;
      s.els[e.id] = e;
    }
    for (const auto& g : s.groups)
      if (g.first >= next_group) return Fail(msg, "group id is not below next_group") != 0;
    for (const auto& kv : s.els)
      for (int r : kv.second.refs)
        if (!s.els.count(r)) return Fail(msg, "element " + std::to_string(kv.first) + " refers to a missing element") != 0;
    s.next_id = next_id;
    s.next_group = next_group;
    cur_ = s;
    undo_.clear();
    redo_.clear();
    return true;
  }

 private:
  State cur_;
  std::vector<State> undo_, redo_;
  std::vector<Element> clip_;

  static int Fail(std::string& msg, const std::string& why) {
    msg = why;
    return 0;
  }
  static const Element* FindIn(const State& s, int id) {
    auto it = s.els.find(id);
    return it == s.els.end() ? nullptr : &it->second;
  }
  static double Comp(V3 p, int axis) { return axis == 0 ? p.x : (axis == 1 ? p.y : p.z); }
  static bool Vec(V3 v, const char* what, std::string& msg) {
    if (!std::isfinite(v.x) || !std::isfinite(v.y) || !std::isfinite(v.z) || !Within(v)) {
      msg = std::string(what) + " is outside the model limit";
      return false;
    }
    return true;
  }
  // Keeps the largest component (the first of equal ones) and zeroes the others.
  static V3 Constrained(V3 d) {
    double ax = std::fabs(d.x), ay = std::fabs(d.y), az = std::fabs(d.z);
    if (ax >= ay && ax >= az) return {d.x, 0, 0};
    if (ay >= az) return {0, d.y, 0};
    return {0, 0, d.z};
  }
  static void Prune(State& n) {
    std::set<int> used;
    for (const auto& kv : n.els)
      if (kv.second.group != 0) used.insert(kv.second.group);
    for (auto it = n.groups.begin(); it != n.groups.end();) {
      if (!used.count(it->first)) it = n.groups.erase(it);
      else ++it;
    }
  }
  // Applies the step if it changes the document; a step that changes nothing adds no undo entry.
  void Commit(State& n) {
    if (Dump(n) == Dump(cur_)) return;
    undo_.push_back(cur_);
    redo_.clear();
    cur_ = n;
  }
  // Copies element id into n with the point map f; the copy is new, unpinned and in no group; measure follows the scale step.
  bool Duplicate(State& n, int id, const std::function<V3(V3)>& f, double lenmul, std::vector<int>& made, std::string& msg) const {
    Element e = n.els[id];
    for (V3& p : e.pts) {
      p = f(p);
      if (!Within(p)) return Fail(msg, "result is outside the model limit") != 0;
    }
    ScaleLengths(e, lenmul);
    e.id = n.next_id++;
    e.pinned = false;
    e.group = 0;
    n.els[e.id] = e;
    made.push_back(e.id);
    return true;
  }
  static void ScaleLengths(Element& e, double f) {
    if (f == 1.0) return;
    const KindSpec* ks = FindKind(e.kind);
    std::vector<std::string> spec = Split(ks->args, ' ');
    size_t vi = 0;
    for (const std::string& a : spec) {
      char role = a[0];
      if (role == 'L') e.vals[vi] *= f;
      if (role == 'R' || role == 'L' || role == 'N') ++vi;
    }
    double mul = 1;
    for (int k = 0; k < ks->dim; ++k) mul *= f;
    e.m *= mul;
  }
  bool Transform(const std::vector<int>& ids, const std::function<V3(V3)>& f, double lenmul, bool copy, std::vector<int>* made, std::string& msg) {
    State n = cur_;
    std::vector<int> sel;
    if (!Pick(n, ids, true, !copy, sel, msg)) return false;
    std::vector<int> fresh;
    for (int id : sel) {
      if (copy) {
        if (!Duplicate(n, id, f, lenmul, fresh, msg)) return false;
      } else {
        Element& e = n.els[id];
        for (V3& p : e.pts) {
          p = f(p);
          if (!Within(p)) return Fail(msg, "result is outside the model limit") != 0;
        }
        ScaleLengths(e, lenmul);
      }
    }
    if (made) *made = fresh;
    Commit(n);
    return true;
  }
  bool OffsetBy(int id, bool copy, std::vector<int>& made, std::string& msg, const std::function<double(V3, V3, double)>& dist_of) {
    State n = cur_;
    std::vector<int> sel;
    if (!Pick(n, {id}, true, !copy, sel, msg)) return false;
    Element& e = n.els[id];
    if (e.pts.size() != 2) return Fail(msg, "element " + std::to_string(id) + " (" + e.kind + ") is not a straight element with two points") != 0;
    V3 a = e.pts[0], b = e.pts[1];
    double len = std::hypot(b.x - a.x, b.y - a.y);
    if (len < kTiny) return Fail(msg, "element " + std::to_string(id) + " has no direction in the plan") != 0;
    double d = dist_of(a, b, len);
    if (std::fabs(d) < kTiny) return Fail(msg, "offset distance must not be zero") != 0;
    V3 off = {-(b.y - a.y) / len * d, (b.x - a.x) / len * d, 0};
    auto f = [off](V3 p) { return Add(p, off); };
    made.clear();
    if (copy) {
      if (!Duplicate(n, id, f, 1.0, made, msg)) return false;
    } else {
      for (V3& p : e.pts) {
        p = f(p);
        if (!Within(p)) return Fail(msg, "result is outside the model limit") != 0;
      }
    }
    Commit(n);
    return true;
  }
  bool PasteMoved(V3 d, std::vector<int>& made, std::string& msg) {
    if (clip_.empty()) return Fail(msg, "the clipboard is empty") != 0;
    State n = cur_;
    for (const Element& c : clip_)
      for (int r : c.refs)
        if (!FindIn(n, r)) return Fail(msg, "element " + std::to_string(r) + " used by the clipboard no longer exists") != 0;
    made.clear();
    for (const Element& c : clip_) {
      Element e = c;
      for (V3& p : e.pts) {
        p = Add(p, d);
        if (!Within(p)) return Fail(msg, "result is outside the model limit") != 0;
      }
      e.id = n.next_id++;
      e.pinned = false;
      e.group = 0;
      n.els[e.id] = e;
      made.push_back(e.id);
    }
    Commit(n);
    return true;
  }
  static bool Frame(V3 o, V3 x, V3 y, const char* what, V3 out[3], std::string& msg) {
    if (!Vec(o, what, msg)) return false;
    double lx = Len(x), ly = Len(y);
    if (lx < kTiny || ly < kTiny) {
      msg = std::string(what) + " axes must not be zero";
      return false;
    }
    if (std::fabs(Dot(x, y)) > kTiny * lx * ly) {
      msg = std::string(what) + " axes must be perpendicular";
      return false;
    }
    out[0] = Mul(x, 1.0 / lx);
    out[1] = Mul(y, 1.0 / ly);
    out[2] = Cross(out[0], out[1]);
    return true;
  }
  // Rules of each kind beyond the argument types; computes the measure.
  static bool Check(const KindSpec* ks, Element& e, const State& n, std::string& msg) {
    std::string k = ks->name;
    std::string bad = k + ": ";
    const std::vector<V3>& p = e.pts;
    auto no = [&](const std::string& why) {
      msg = bad + why;
      return false;
    };
    if (k == "level") {
      e.m = e.vals[0];
    } else if (k == "level_named") {
      for (const auto& kv : n.els)
        if (kv.second.kind == "level_named" && kv.second.name == e.name) return no("argument 'name' is already used by another level");
      e.m = e.vals[0];
    } else if (k == "grid_line" || k == "model_curve" || k == "line" || k == "vector_two") {
      if (!Distinct(p[0], p[1])) return no("the two points must differ");
      e.m = Len(Sub(p[1], p[0]));
    } else if (k == "grid_plan" || k == "beam") {
      if (!Distinct(p[0], p[1])) return no("the two points must differ");
      if (!SameZ(p[0], p[1])) return no("both points must be at the same height");
      e.m = Len(Sub(p[1], p[0]));
    } else if (k == "brace") {
      if (SameZ(p[0], p[1])) return no("the points must be at different heights");
      if (std::hypot(p[1].x - p[0].x, p[1].y - p[0].y) <= kTiny) return no("the points must differ in the plan");
      e.m = Len(Sub(p[1], p[0]));
    } else if (k == "column") {
      if (SameZ(p[0], p[1])) return no("the points must be at different heights");
      if (std::hypot(p[1].x - p[0].x, p[1].y - p[0].y) > kTiny) return no("the points must be one above the other");
      e.m = Len(Sub(p[1], p[0]));
    } else if (k == "wall_height") {
      if (!Distinct(p[0], p[1])) return no("the two points must differ");
      if (!SameZ(p[0], p[1])) return no("the base curve must be level");
      e.m = Len(Sub(p[1], p[0])) * e.vals[0];
    } else if (k == "wall_levels") {
      if (!Distinct(p[0], p[1])) return no("the two points must differ");
      if (!SameZ(p[0], p[1])) return no("the base curve must be level");
      double zb = FindIn(n, e.refs[0])->vals[0], zt = FindIn(n, e.refs[1])->vals[0];
      if (!(zt > zb)) return no("the top level must be higher than the base level");
      e.m = Len(Sub(p[1], p[0])) * (zt - zb);
    } else if (k == "floor_outline") {
      double a = 0;
      for (size_t i = 0; i < p.size(); ++i) {
        if (!SameZ(p[i], p[0])) return no("all outline points must be at the same height");
        V3 q = p[(i + 1) % p.size()];
        a += p[i].x * q.y - q.x * p[i].y;
      }
      a = std::fabs(a) / 2;
      if (a < kTiny) return no("the outline must enclose an area");
      e.m = a;
    } else if (k == "cuboid") {
      e.m = e.vals[0] * e.vals[1] * e.vals[2];
    } else if (k == "cuboid_corners") {
      double dx = std::fabs(p[1].x - p[0].x), dy = std::fabs(p[1].y - p[0].y), dz = std::fabs(p[1].z - p[0].z);
      if (dx <= kTiny || dy <= kTiny || dz <= kTiny) return no("the corners must differ in all three coordinates");
      e.m = dx * dy * dz;
    } else if (k == "cylinder") {
      e.m = kPi * e.vals[0] * e.vals[0] * e.vals[1];
    } else if (k == "sphere") {
      e.m = 4.0 / 3.0 * kPi * e.vals[0] * e.vals[0] * e.vals[0];
    } else if (k == "circle") {
      e.m = 2 * kPi * e.vals[0];
    } else if (k == "circle_three") {
      V3 c = Cross(Sub(p[1], p[0]), Sub(p[2], p[0]));
      if (Len(c) <= kTiny) return no("the three points must not lie on one line");
      e.m = Len(Sub(p[1], p[0])) * Len(Sub(p[2], p[1])) * Len(Sub(p[0], p[2])) / (2 * Len(c));
    } else if (k == "arc_sweep") {
      double sw = e.vals[2];
      if (sw == 0 || std::fabs(sw) > 360) return no("argument 'sweep' must be nonzero and at most 360 degrees either way");
      if (std::fabs(e.vals[1]) > 360) return no("argument 'start' must be from -360 to 360 degrees");
      e.m = e.vals[0] * std::fabs(sw) * kPi / 180.0;
    } else if (k == "polygon_regular") {
      double nn = e.vals[1];
      e.m = nn / 2 * e.vals[0] * e.vals[0] * std::sin(2 * kPi / nn);
    } else if (k == "rectangle") {
      if (!SameZ(p[0], p[1])) return no("both corners must be at the same height");
      double dx = std::fabs(p[1].x - p[0].x), dy = std::fabs(p[1].y - p[0].y);
      if (dx <= kTiny || dy <= kTiny) return no("the corners must differ in both plan coordinates");
      e.m = dx * dy;
    } else if (k == "polycurve") {
      double t = 0;
      for (size_t i = 1; i < p.size(); ++i) {
        if (!Distinct(p[i - 1], p[i])) return no("neighbouring points must differ");
        t += Len(Sub(p[i], p[i - 1]));
      }
      e.m = t;
    } else if (k == "point") {
      e.m = 0;
    } else if (k == "vector_xyz") {
      e.m = std::sqrt(e.vals[0] * e.vals[0] + e.vals[1] * e.vals[1] + e.vals[2] * e.vals[2]);
      if (e.m <= kTiny) return no("the vector must not be zero");
    } else if (k == "bbox") {
      V3 lo = {std::min(p[0].x, p[1].x), std::min(p[0].y, p[1].y), std::min(p[0].z, p[1].z)};
      V3 hi = {std::max(p[0].x, p[1].x), std::max(p[0].y, p[1].y), std::max(p[0].z, p[1].z)};
      e.pts[0] = lo;
      e.pts[1] = hi;
      e.m = (hi.x - lo.x) * (hi.y - lo.y) * (hi.z - lo.z);
    } else if (k == "uv") {
      e.m = std::hypot(e.vals[0], e.vals[1]);
    } else if (k == "color_argb") {
      e.m = e.vals[0] * 16777216.0 + e.vals[1] * 65536.0 + e.vals[2] * 256.0 + e.vals[3];
    }
    return true;
  }
  static bool ReadElement(const std::string& ln, const std::vector<std::string>& t, Element& e, const std::string& where, std::string& msg) {
    // element id kind pinned group dx dy dz m vals n.. pts n.. refs n.. name <rest>
    size_t pos = 0;
    long long w;
    if (t.size() < 12 || !ParseWhole(t[1], w) || w < 1) return Fail(msg, where + "bad element line") != 0;
    e.id = static_cast<int>(w);
    const KindSpec* ks = FindKind(t[2]);
    if (!ks) return Fail(msg, where + "unknown kind") != 0;
    e.kind = t[2];
    if ((t[3] != "0" && t[3] != "1") || !ParseWhole(t[4], w) || w < 0) return Fail(msg, where + "bad flag or group") != 0;
    e.pinned = t[3] == "1";
    e.group = static_cast<int>(w);
    if (!ParseReal(t[5], e.disp.x) || !ParseReal(t[6], e.disp.y) || !ParseReal(t[7], e.disp.z) || !ParseReal(t[8], e.m, 1e300))
      return Fail(msg, where + "bad number") != 0;
    pos = 9;
    auto count = [&](const char* tag, long long& n) {
      if (pos + 1 >= t.size() || t[pos] != tag || !ParseWhole(t[pos + 1], n) || n < 0 || n > 100000) return false;
      pos += 2;
      return true;
    };
    long long n;
    if (!count("vals", n) || pos + static_cast<size_t>(n) > t.size()) return Fail(msg, where + "bad vals") != 0;
    for (long long i = 0; i < n; ++i) {
      double v;
      if (!ParseReal(t[pos++], v, 1e300)) return Fail(msg, where + "bad number") != 0;
      e.vals.push_back(v);
    }
    if (!count("pts", n) || pos + 3 * static_cast<size_t>(n) > t.size()) return Fail(msg, where + "bad pts") != 0;
    for (long long i = 0; i < n; ++i) {
      V3 p;
      if (!ParseReal(t[pos], p.x) || !ParseReal(t[pos + 1], p.y) || !ParseReal(t[pos + 2], p.z)) return Fail(msg, where + "bad number") != 0;
      pos += 3;
      e.pts.push_back(p);
    }
    if (!count("refs", n) || pos + static_cast<size_t>(n) > t.size()) return Fail(msg, where + "bad refs") != 0;
    for (long long i = 0; i < n; ++i) {
      if (!ParseWhole(t[pos++], w) || w < 1) return Fail(msg, where + "bad ref") != 0;
      e.refs.push_back(static_cast<int>(w));
    }
    if (pos >= t.size() || t[pos] != "name") return Fail(msg, where + "missing name") != 0;
    size_t at = ln.find(" name ");
    if (at == std::string::npos) at = ln.size() - 5;
    size_t pre = 0;
    // the name is everything after the first " name " that follows the refs; the numbers cannot hold the word
    pre = at + 6;
    e.name = pre <= ln.size() ? ln.substr(pre) : std::string();
    std::vector<std::string> sp = Split(ks->args, ' ');
    size_t nv = 0, np = 0, nr = 0;
    bool listed = false;
    for (const std::string& a : sp) {
      if (a[0] == 'R' || a[0] == 'L' || a[0] == 'N') ++nv;
      else if (a[0] == 'P') ++np;
      else if (a[0] == 'Q') listed = true;
      else if (a[0] == 'E') ++nr;
    }
    if (e.vals.size() != nv || e.refs.size() != nr || (listed ? e.pts.size() < 2 : e.pts.size() != np)) return Fail(msg, where + "counts do not fit the kind") != 0;
    return true;
  }
};

}  // namespace dino8::kernel::elementedit
