#pragma once

// Small closed-form editing operations of the modeller and its page-layout tool (header only, namespace dino8::kernel::layouteditopsonehundredtwo).
// Every operation takes a flat list of numbers and gives a flat list of numbers, so one table can describe them all:
//   rectangles are x, y, w, h with y pointing up; identifier lists are whole numbers; points are x, y, z.
// Run(op, in, out, msg) returns false and fills msg with a text that starts with the operation's name when the input is not valid; out is then empty.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numeric>
#include <string>
#include <utility>
#include <vector>

namespace dino8::kernel::layouteditopsonehundredtwo {

using Nums = std::vector<double>;

constexpr double kPi = 3.14159265358979323846;
constexpr double kHalfCircleSnap = 0.015625;  // a sweep this close to half a turn (or closer) snaps to exactly half a turn

inline bool Whole(double v) { return std::isfinite(v) && v == std::floor(v) && std::fabs(v) < 1e9; }

// Reads whole numbers and counts from a flat list one at a time; every read reports false when the list has run out.
class Reader {
 public:
  explicit Reader(const Nums& v) : v_(v) {}
  bool Take(double& x) {
    if (at_ >= v_.size()) return false;
    x = v_[at_++];
    return true;
  }
  bool Id(double& x) { return Take(x) && Whole(x); }
  bool Count(size_t& n, double least) {
    double x;
    if (!Id(x) || x < least) return false;
    n = static_cast<size_t>(x);
    return true;
  }
  bool Done() const { return at_ == v_.size(); }

 private:
  const Nums& v_;
  size_t at_ = 0;
};

// ---------------------------------------------------------------- rectangles of the layout tool
inline bool RectsValid(const Nums& in) {
  if (in.empty() || in.size() % 4 != 0) return false;
  for (size_t i = 0; i + 4 <= in.size(); i += 4)
    if (in[i + 2] < 0 || in[i + 3] < 0) return false;
  return true;
}

struct Box {
  double left, bottom, right, top;
};

inline Box Extent(const Nums& r) {
  Box b = {r[0], r[1], r[0] + r[2], r[1] + r[3]};
  for (size_t k = 1; k < r.size() / 4; ++k) {
    b.left = std::min(b.left, r[4 * k]);
    b.bottom = std::min(b.bottom, r[4 * k + 1]);
    b.right = std::max(b.right, r[4 * k] + r[4 * k + 2]);
    b.top = std::max(b.top, r[4 * k + 1] + r[4 * k + 3]);
  }
  return b;
}

// kinds: 0 left, 1 right, 2 top, 3 bottom, 4 horizontal centres, 5 vertical centres, 6 flip left to right, 7 flip top to bottom
inline Nums AlignOrFlip(const Nums& r, int kind) {
  const Box b = Extent(r);
  Nums o = r;
  for (size_t k = 0; k < r.size() / 4; ++k) {
    double& x = o[4 * k];
    double& y = o[4 * k + 1];
    const double w = r[4 * k + 2], h = r[4 * k + 3];
    if (kind == 0) x = b.left;
    else if (kind == 1) x = b.right - w;
    else if (kind == 2) y = b.top - h;
    else if (kind == 3) y = b.bottom;
    else if (kind == 4) x = (b.left + b.right) / 2 - w / 2;
    else if (kind == 5) y = (b.bottom + b.top) / 2 - h / 2;
    else if (kind == 6) x = b.left + b.right - (x + w);
    else if (kind == 7) y = b.bottom + b.top - (y + h);
  }
  return o;
}

// Equal gaps between the rectangles along one axis (0 across, 1 up); the two outermost keep their places.
inline Nums Distribute(const Nums& r, int axis) {
  const size_t n = r.size() / 4;
  const size_t a = static_cast<size_t>(axis);
  std::vector<size_t> order(n);
  std::iota(order.begin(), order.end(), size_t{0});
  std::stable_sort(order.begin(), order.end(), [&](size_t p, size_t q) { return r[4 * p + a] < r[4 * q + a]; });
  double total = 0;
  for (size_t k = 0; k < n; ++k) total += r[4 * k + 2 + a];
  const size_t first = order[0], last = order[n - 1];
  const double span = r[4 * last + a] + r[4 * last + 2 + a] - r[4 * first + a];
  const double gap = (span - total) / static_cast<double>(n - 1);  // n = 1: not used below
  Nums o = r;
  double at = r[4 * first + a] + r[4 * first + 2 + a] + gap;
  for (size_t k = 1; k + 1 < n; ++k) {
    o[4 * order[k] + a] = at;
    at += r[4 * order[k] + 2 + a] + gap;
  }
  return o;
}

// ---------------------------------------------------------------- stacking order: in = n, n identifiers (back to front), m, m identifiers to move
struct StackInput {
  Nums ids;
  std::vector<char> sel;  // true for a moved identifier
};

inline bool ReadStack(const Nums& in, StackInput& s, std::string& why) {
  Reader rd(in);
  size_t n = 0, m = 0;
  if (!rd.Count(n, 1)) { why = "the list length must be a whole number of at least 1"; return false; }
  for (size_t i = 0; i < n; ++i) {
    double id;
    if (!rd.Id(id)) { why = "the list is shorter than its length says or holds an identifier that is not a whole number"; return false; }
    if (std::find(s.ids.begin(), s.ids.end(), id) != s.ids.end()) { why = "identifiers must be distinct"; return false; }
    s.ids.push_back(id);
  }
  if (!rd.Count(m, 0)) { why = "the count of moved identifiers is missing or not a whole number"; return false; }
  s.sel.assign(n, false);
  for (size_t k = 0; k < m; ++k) {
    double id;
    if (!rd.Id(id)) { why = "fewer moved identifiers than the count says"; return false; }
    const auto at = std::find(s.ids.begin(), s.ids.end(), id);
    if (at == s.ids.end()) { why = "a moved identifier is not in the list"; return false; }
    s.sel[static_cast<size_t>(at - s.ids.begin())] = true;
  }
  if (!rd.Done()) { why = "numbers are left over after the moved identifiers"; return false; }
  return true;
}

inline Nums MoveToEnd(const StackInput& s, bool front) {
  Nums moved, kept;
  for (size_t i = 0; i < s.ids.size(); ++i) (s.sel[i] ? moved : kept).push_back(s.ids[i]);
  Nums out = front ? kept : moved;
  const Nums& tail = front ? moved : kept;
  out.insert(out.end(), tail.begin(), tail.end());
  return out;
}

inline Nums OnePlaceForward(StackInput s) {
  for (size_t i = s.ids.size() - 1; i > 0; --i) {
    if (s.sel[i - 1] && !s.sel[i]) {
      std::swap(s.ids[i], s.ids[i - 1]);
      std::swap(s.sel[i], s.sel[i - 1]);
    }
  }
  return s.ids;
}

inline Nums OnePlaceBackward(StackInput s) {
  for (size_t i = 1; i < s.ids.size(); ++i) {
    if (s.sel[i] && !s.sel[i - 1]) {
      std::swap(s.ids[i], s.ids[i - 1]);
      std::swap(s.sel[i], s.sel[i - 1]);
    }
  }
  return s.ids;
}

// ---------------------------------------------------------------- selection by click: in = clicked, then the current selection
inline Nums SortedUnique(Nums v) {
  std::sort(v.begin(), v.end());
  v.erase(std::unique(v.begin(), v.end()), v.end());
  return v;
}

inline bool ClickSelect(const Nums& in, Nums& cur, double& clicked, std::string& why) {
  if (in.empty()) { why = "the clicked identifier is missing"; return false; }
  for (double x : in)
    if (!Whole(x)) { why = "identifiers must be whole numbers"; return false; }
  clicked = in[0];
  cur = SortedUnique(Nums(in.begin() + 1, in.end()));
  return true;
}

inline Nums Without(const Nums& cur, double id) {
  Nums o;
  for (double x : cur)
    if (x != id) o.push_back(x);
  return o;
}

// ---------------------------------------------------------------- points and lines
inline bool Finite(const Nums& v) {
  for (double x : v)
    if (!std::isfinite(x)) return false;
  return true;
}

using V3 = std::array<double, 3>;

inline V3 PointAt(const Nums& in, size_t k) { return {in[3 * k], in[3 * k + 1], in[3 * k + 2]}; }
inline V3 Sub(const V3& a, const V3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
inline double Dot3(const V3& a, const V3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
inline V3 Cross3(const V3& u, const V3& v) { return {u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]}; }
inline Nums Along(const V3& from, const V3& dir, double t) { return {from[0] + t * dir[0], from[1] + t * dir[1], from[2] + t * dir[2]}; }

// in = anchor (3), point (3): the point moved onto the line through the anchor along the axis (0 red = x, 1 green = y, 2 blue = z)
inline Nums AxisLock(const Nums& in, size_t axis) {
  Nums o = {in[0], in[1], in[2]};
  o[axis] = in[3 + axis];
  return o;
}

// in = edge start (3), edge end (3), point (3): the nearest point of the infinite line through the edge
inline bool EdgeLock(const Nums& in, Nums& out, std::string& why) {
  const V3 a = PointAt(in, 0), d = Sub(PointAt(in, 1), a);
  const double len2 = Dot3(d, d);
  if (len2 == 0) { why = "the edge has no length"; return false; }
  out = Along(a, d, Dot3(Sub(PointAt(in, 2), a), d) / len2);
  return true;
}

// in = three points of the face (3 each), point (3): the nearest point of the plane of the face
inline bool FaceLock(const Nums& in, Nums& out, std::string& why) {
  const V3 a = PointAt(in, 0), p = PointAt(in, 3);
  const V3 n = Cross3(Sub(PointAt(in, 1), a), Sub(PointAt(in, 2), a));
  const double len2 = Dot3(n, n);
  if (len2 == 0) { why = "the three points of the face are on one line"; return false; }
  out = Along(p, n, -Dot3(Sub(p, a), n) / len2);
  return true;
}

// ---------------------------------------------------------------- colour pickers: whole channel values 0 to 255
inline double Channel(double v) { return std::floor(v * 255 + 0.5); }

// Red, green, blue from a hue in degrees (0 to 360), the chroma and the lightest-dark offset, by the six sectors of the colour wheel.
inline Nums WheelColour(double hue, double chroma, double offset) {
  const double h6 = hue / 60;
  const double x = chroma * (1 - std::fabs(std::fmod(h6, 2) - 1));
  const int sector = static_cast<int>(std::floor(h6));
  double r, g, b;
  switch (sector) {
    case 0: r = chroma; g = x; b = 0; break;
    case 1: r = x; g = chroma; b = 0; break;
    case 2: r = 0; g = chroma; b = x; break;
    case 3: r = 0; g = x; b = chroma; break;
    case 4: r = x; g = 0; b = chroma; break;
    default: r = chroma; g = 0; b = x; break;  // sector 5, and 360 degrees (sector 6) which is the same colour as 0
  }
  return {Channel(r + offset), Channel(g + offset), Channel(b + offset)};
}

// ---------------------------------------------------------------- the table of operations
inline const std::vector<std::string>& Names() {
  static const std::vector<std::string> n = {
      "arrange.align_left", "arrange.align_right", "arrange.align_top", "arrange.align_bottom", "arrange.align_centres_across",
      "arrange.align_centres_up", "arrange.distribute_across", "arrange.distribute_up", "arrange.flip_left_right", "arrange.flip_top_bottom",
      "stack.to_front", "stack.forward", "stack.backward", "stack.to_back",
      "select.add", "select.toggle", "select.remove",
      "lock.axis_red", "lock.axis_green", "lock.axis_blue", "lock.edge", "lock.face", "lock.arrow_key", "snap.half_circle",
      "draw.rectangle_from_centre", "draw.ellipse_from_centre", "draw.square_from_corner",
      "colour.from_hls", "colour.from_hsb", "colour.pack_rgb", "snap.grid", "view.fit_page", "measure.area_sum", "select.window",
      "section.reverse", "texture.rotate_quarter"};
  return n;
}

inline bool Has(const std::string& op) {
  for (const std::string& n : Names())
    if (n == op) return true;
  return false;
}

inline size_t Arity(const std::string& op) {  // exact input length of the fixed-size operations, 0 for the list operations
  size_t n = 0;
  if (op == "lock.axis_red" || op == "lock.axis_green" || op == "lock.axis_blue") n = 6;
  else if (op == "lock.edge") n = 9;
  else if (op == "lock.face") n = 12;
  else if (op == "lock.arrow_key" || op == "snap.half_circle") n = 1;
  else if (op == "draw.rectangle_from_centre" || op == "draw.ellipse_from_centre" || op == "draw.square_from_corner") n = 4;
  else if (op == "colour.from_hls" || op == "colour.from_hsb" || op == "colour.pack_rgb" || op == "snap.grid" || op == "texture.rotate_quarter") n = 3;
  else if (op == "view.fit_page" || op == "section.reverse") n = 4;
  return n;
}

inline bool InUnit(double v) { return v >= 0 && v <= 1; }

inline Nums ArrangeRun(const std::string& op, const Nums& in) {
  if (op == "arrange.align_left") return AlignOrFlip(in, 0);
  if (op == "arrange.align_right") return AlignOrFlip(in, 1);
  if (op == "arrange.align_top") return AlignOrFlip(in, 2);
  if (op == "arrange.align_bottom") return AlignOrFlip(in, 3);
  if (op == "arrange.align_centres_across") return AlignOrFlip(in, 4);
  if (op == "arrange.align_centres_up") return AlignOrFlip(in, 5);
  if (op == "arrange.distribute_across") return Distribute(in, 0);
  if (op == "arrange.distribute_up") return Distribute(in, 1);
  if (op == "arrange.flip_left_right") return AlignOrFlip(in, 6);
  return AlignOrFlip(in, 7);  // arrange.flip_top_bottom
}

// polygons: in = number of polygons, then for each its corner count (3 or more) and the x, y of every corner
inline bool AreaSum(const Nums& in, Nums& out, std::string& why) {
  Reader rd(in);
  size_t polygons = 0;
  double sum = 0;
  bool ok = rd.Count(polygons, 1);
  for (size_t p = 0; ok && p < polygons; ++p) {
    size_t corners = 0;
    ok = rd.Count(corners, 3);
    std::vector<double> xs, ys;
    for (size_t i = 0; ok && i < corners; ++i) {
      double x = 0, y = 0;
      ok = rd.Take(x) && rd.Take(y);
      xs.push_back(x);
      ys.push_back(y);
    }
    double twice = 0;
    for (size_t i = 0; ok && i < corners; ++i) {
      const size_t j = (i + 1) % corners;
      twice += xs[i] * ys[j] - xs[j] * ys[i];
    }
    sum += std::fabs(twice) / 2;
  }
  if (!ok || !rd.Done()) { why = "expected a polygon count, then for each polygon 3 or more corners as x, y pairs and nothing more"; return false; }
  out = {sum};
  return true;
}

// in = two corners of the box, the entity count, then id, x, y, w, h of each entity: the entities fully inside the box (touching the edges counts)
inline bool WindowSelect(const Nums& in, Nums& out, std::string& why) {
  Reader rd(in);
  double ax = 0, ay = 0, bx = 0, by = 0;
  size_t n = 0;
  bool ok = rd.Take(ax) && rd.Take(ay) && rd.Take(bx) && rd.Take(by) && rd.Count(n, 0);
  for (size_t i = 0; ok && i < n; ++i) {
    double id = 0, x = 0, y = 0, w = 0, h = 0;
    ok = rd.Id(id) && rd.Take(x) && rd.Take(y) && rd.Take(w) && rd.Take(h) && w >= 0 && h >= 0;
    if (ok && x >= std::min(ax, bx) && x + w <= std::max(ax, bx) && y >= std::min(ay, by) && y + h <= std::max(ay, by)) out.push_back(id);
  }
  if (!ok || !rd.Done()) { why = "expected the box corners, an entity count and a whole id with x, y, w, h (w and h not below 0) for each entity"; return false; }
  return true;
}

inline bool Run(const std::string& op, const Nums& in, Nums& out, std::string& msg) {
  out.clear();
  msg.clear();
  std::string why;
  bool ok = true;
  if (!Has(op)) {
    msg = op + ": no such operation";
    return false;
  }
  if (!Finite(in)) {
    msg = op + ": every number must be finite";
    return false;
  }
  const size_t arity = Arity(op);
  if (arity != 0 && in.size() != arity) {
    msg = op + ": expected " + std::to_string(arity) + " numbers";
    return false;
  }
  StackInput st;
  Nums cur;
  double clicked = 0;
  if (op.compare(0, 8, "arrange.") == 0) {
    ok = RectsValid(in);
    if (ok) out = ArrangeRun(op, in);
    else why = "expected whole rectangles x, y, w, h with w and h not below 0";
  } else if (op.compare(0, 6, "stack.") == 0) {
    ok = ReadStack(in, st, why);
    if (ok && op == "stack.to_front") out = MoveToEnd(st, true);
    else if (ok && op == "stack.to_back") out = MoveToEnd(st, false);
    else if (ok && op == "stack.forward") out = OnePlaceForward(st);
    else if (ok) out = OnePlaceBackward(st);
  } else if (op == "select.add" || op == "select.toggle" || op == "select.remove") {
    ok = ClickSelect(in, cur, clicked, why);
    const bool present = std::find(cur.begin(), cur.end(), clicked) != cur.end();
    if (ok && op == "select.remove") out = Without(cur, clicked);
    else if (ok && op == "select.toggle" && present) out = Without(cur, clicked);
    else if (ok) {  // add, or toggle of an identifier that is not selected yet
      cur.push_back(clicked);
      out = SortedUnique(cur);
    }
  } else if (op == "lock.axis_red") {
    out = AxisLock(in, 0);
  } else if (op == "lock.axis_green") {
    out = AxisLock(in, 1);
  } else if (op == "lock.axis_blue") {
    out = AxisLock(in, 2);
  } else if (op == "lock.edge") {
    ok = EdgeLock(in, out, why);
  } else if (op == "lock.face") {
    ok = FaceLock(in, out, why);
  } else if (op == "lock.arrow_key") {
    const double k = in[0];
    if (k == 0) out = {2};        // up: blue
    else if (k == 1) out = {1};   // left: green
    else if (k == 2) out = {0};   // right: red
    else if (k == 3) out = {3};   // down: parallel to the edge under the cursor
    else { why = "the key must be 0 up, 1 left, 2 right or 3 down"; ok = false; }
  } else if (op == "snap.half_circle") {
    out = {std::fabs(in[0] - kPi) <= kHalfCircleSnap ? kPi : in[0]};
  } else if (op == "draw.rectangle_from_centre") {
    const double dx = std::fabs(in[2] - in[0]), dy = std::fabs(in[3] - in[1]);
    out = {in[0] - dx, in[1] - dy, 2 * dx, 2 * dy};
  } else if (op == "draw.ellipse_from_centre") {
    out = {in[0], in[1], std::fabs(in[2] - in[0]), std::fabs(in[3] - in[1])};
  } else if (op == "draw.square_from_corner") {
    const double dx = in[2] - in[0], dy = in[3] - in[1];
    const double side = std::max(std::fabs(dx), std::fabs(dy));
    out = {in[0], in[1], in[0] + (dx < 0 ? -side : side), in[1] + (dy < 0 ? -side : side)};
  } else if (op == "colour.from_hls" || op == "colour.from_hsb") {
    ok = in[0] >= 0 && in[0] <= 360 && InUnit(in[1]) && InUnit(in[2]);
    if (!ok) why = "the hue must be from 0 to 360 and the other two from 0 to 1";
    else if (op == "colour.from_hls") {
      const double chroma = (1 - std::fabs(2 * in[1] - 1)) * in[2];
      out = WheelColour(in[0], chroma, in[1] - chroma / 2);
    } else {
      const double chroma = in[1] * in[2];
      out = WheelColour(in[0], chroma, in[2] - chroma);
    }
  } else if (op == "colour.pack_rgb") {
    for (double c : in) ok = ok && Whole(c) && c >= 0 && c <= 255;
    if (ok) out = {in[0] * 65536 + in[1] * 256 + in[2]};
    else why = "each channel must be a whole number from 0 to 255";
  } else if (op == "snap.grid") {
    ok = in[0] > 0;
    if (ok) out = {std::floor(in[1] / in[0] + 0.5) * in[0], std::floor(in[2] / in[0] + 0.5) * in[0]};
    else why = "the grid spacing must be above 0";
  } else if (op == "view.fit_page") {
    ok = in[0] > 0 && in[1] > 0 && in[2] > 0 && in[3] > 0;
    if (ok) {
      const double s = std::min(in[2] / in[0], in[3] / in[1]);
      out = {s, (in[2] - in[0] * s) / 2, (in[3] - in[1] * s) / 2};
    } else {
      why = "page and window sizes must be above 0";
    }
  } else if (op == "measure.area_sum") {
    ok = AreaSum(in, out, why);
  } else if (op == "select.window") {
    ok = WindowSelect(in, out, why);
  } else if (op == "section.reverse") {
    ok = in[0] != 0 || in[1] != 0 || in[2] != 0;
    if (ok) out = {-in[0], -in[1], -in[2], -in[3]};
    else why = "the plane needs a normal that is not zero";
  } else {  // texture.rotate_quarter: turn (u, v) a quarter, half or three quarters of a turn anticlockwise about (0.5, 0.5)
    const double u = in[1], v = in[2];
    if (in[0] == 90) out = {1 - v, u};
    else if (in[0] == 180) out = {1 - u, 1 - v};
    else if (in[0] == 270) out = {v, 1 - u};
    else { why = "the angle must be 90, 180 or 270"; ok = false; }
  }
  if (!ok) {
    out.clear();
    msg = op + ": " + why;
  }
  return ok;
}

}  // namespace dino8::kernel::layouteditopsonehundredtwo
