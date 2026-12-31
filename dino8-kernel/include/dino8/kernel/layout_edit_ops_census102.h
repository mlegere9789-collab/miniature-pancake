#pragma once

// Small closed-form editing operations of the modeller and its page-layout tool (header only, namespace dino8::kernel::layouteditopsonehundredtwo).
// Every operation takes a flat list of numbers and gives a flat list of numbers, so one table can describe them all:
//   rectangles are x, y, w, h with y pointing up; identifier lists are whole numbers; points are x, y, z.
// Run(op, in, out, msg) returns false and fills msg with a text that starts with the operation's name when the input is not valid; out is then empty.

#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

namespace dino8::kernel::layouteditopsonehundredtwo {

using Nums = std::vector<double>;

constexpr double kPi = 3.14159265358979323846;
constexpr double kHalfCircleSnap = 0.015625;  // a sweep this close to half a turn (or closer) snaps to exactly half a turn

inline bool Whole(double v) { return std::isfinite(v) && v == std::floor(v) && std::fabs(v) < 1e9; }

// ---------------------------------------------------------------- rectangles of the layout tool
inline bool RectsValid(const Nums& in) {
  if (in.empty() || in.size() % 4 != 0) return false;
  for (size_t i = 0; i < in.size(); ++i) {
    if (!std::isfinite(in[i])) return false;
    if (i % 4 >= 2 && in[i] < 0) return false;
  }
  return true;
}

inline void Extent(const Nums& r, double& left, double& bottom, double& right, double& top) {
  left = r[0];
  bottom = r[1];
  right = r[0] + r[2];
  top = r[1] + r[3];
  for (size_t i = 4; i < r.size(); i += 4) {
    if (r[i] < left) left = r[i];
    if (r[i + 1] < bottom) bottom = r[i + 1];
    if (r[i] + r[i + 2] > right) right = r[i] + r[i + 2];
    if (r[i + 1] + r[i + 3] > top) top = r[i + 1] + r[i + 3];
  }
}

// kinds: 0 left, 1 right, 2 top, 3 bottom, 4 horizontal centres, 5 vertical centres, 6 flip left to right, 7 flip top to bottom
inline Nums AlignOrFlip(const Nums& r, int kind) {
  double left, bottom, right, top;
  Extent(r, left, bottom, right, top);
  Nums o = r;
  for (size_t i = 0; i < r.size(); i += 4) {
    switch (kind) {
      case 0: o[i] = left; break;
      case 1: o[i] = right - r[i + 2]; break;
      case 2: o[i + 1] = top - r[i + 3]; break;
      case 3: o[i + 1] = bottom; break;
      case 4: o[i] = (left + right) / 2 - r[i + 2] / 2; break;
      case 5: o[i + 1] = (bottom + top) / 2 - r[i + 3] / 2; break;
      case 6: o[i] = left + right - (r[i] + r[i + 2]); break;
      default: o[i + 1] = bottom + top - (r[i + 1] + r[i + 3]); break;
    }
  }
  return o;
}

// Equal gaps between the rectangles along one axis (0 across, 1 up); the two outermost keep their places.
inline Nums Distribute(const Nums& r, int axis) {
  const size_t n = r.size() / 4;
  Nums o = r;
  if (n < 3) return o;
  std::vector<size_t> order(n);
  for (size_t i = 0; i < n; ++i) order[i] = i;
  for (size_t i = 1; i < n; ++i) {  // insertion sort, equal starts keep the input order
    size_t j = i;
    while (j > 0 && r[order[j - 1] * 4 + axis] > r[order[j] * 4 + axis]) {
      const size_t t = order[j];
      order[j] = order[j - 1];
      order[j - 1] = t;
      --j;
    }
  }
  double total = 0;
  for (size_t i = 0; i < n; ++i) total += r[i * 4 + 2 + axis];
  const size_t first = order[0], last = order[n - 1];
  const double span = r[last * 4 + axis] + r[last * 4 + 2 + axis] - r[first * 4 + axis];
  const double gap = (span - total) / static_cast<double>(n - 1);
  double at = r[first * 4 + axis] + r[first * 4 + 2 + axis] + gap;
  for (size_t k = 1; k + 1 < n; ++k) {
    o[order[k] * 4 + axis] = at;
    at += r[order[k] * 4 + 2 + axis] + gap;
  }
  return o;
}

// ---------------------------------------------------------------- stacking order: in = n, n identifiers (back to front), m, m identifiers to move
inline bool Stack(const Nums& in, int kind, Nums& out, std::string& why) {
  if (in.empty() || !Whole(in[0]) || in[0] < 1) { why = "the list length must be a whole number of at least 1"; return false; }
  const size_t n = static_cast<size_t>(in[0]);
  if (in.size() < n + 2 || !Whole(in[n + 1]) || in[n + 1] < 0) { why = "the list is shorter than its length says"; return false; }
  const size_t m = static_cast<size_t>(in[n + 1]);
  if (in.size() != n + 2 + m) { why = "the list length and the moved count do not match the numbers given"; return false; }
  std::vector<double> ids(in.begin() + 1, in.begin() + 1 + n);
  for (size_t i = 0; i < n; ++i) {
    if (!Whole(ids[i])) { why = "identifiers must be whole numbers"; return false; }
    for (size_t j = 0; j < i; ++j)
      if (ids[j] == ids[i]) { why = "identifiers must be distinct"; return false; }
  }
  std::vector<bool> sel(n, false);
  for (size_t k = 0; k < m; ++k) {
    bool found = false;
    for (size_t i = 0; i < n; ++i)
      if (ids[i] == in[n + 2 + k]) { sel[i] = true; found = true; }
    if (!found) { why = "a moved identifier is not in the list"; return false; }
  }
  if (kind == 0 || kind == 3) {  // to the front, to the back
    Nums moved, kept;
    for (size_t i = 0; i < n; ++i) (sel[i] ? moved : kept).push_back(ids[i]);
    out = (kind == 0) ? kept : moved;
    const Nums& tail = (kind == 0) ? moved : kept;
    out.insert(out.end(), tail.begin(), tail.end());
  } else if (kind == 1) {  // forward by one place
    for (size_t i = n; i-- > 1;) {
      if (sel[i - 1] && !sel[i]) {
        const double t = ids[i];
        ids[i] = ids[i - 1];
        ids[i - 1] = t;
        sel[i - 1] = false;
        sel[i] = true;
      }
    }
    out = ids;
  } else {  // backward by one place
    for (size_t i = 1; i < n; ++i) {
      if (sel[i] && !sel[i - 1]) {
        const double t = ids[i];
        ids[i] = ids[i - 1];
        ids[i - 1] = t;
        sel[i] = false;
        sel[i - 1] = true;
      }
    }
    out = ids;
  }
  return true;
}

// ---------------------------------------------------------------- selection by click: in = clicked, then the current selection
inline Nums SortedUnique(Nums v) {
  Nums o;
  for (double x : v) {
    size_t at = 0;
    while (at < o.size() && o[at] < x) ++at;
    if (at < o.size() && o[at] == x) continue;
    o.insert(o.begin() + static_cast<std::ptrdiff_t>(at), x);
  }
  return o;
}

inline bool ClickSelect(const Nums& in, int kind, Nums& out, std::string& why) {
  if (in.empty()) { why = "the clicked identifier is missing"; return false; }
  for (double x : in)
    if (!Whole(x)) { why = "identifiers must be whole numbers"; return false; }
  const Nums cur = SortedUnique(Nums(in.begin() + 1, in.end()));
  const double c = in[0];
  bool had = false;
  for (double x : cur) had = had || x == c;
  Nums o;
  for (double x : cur)
    if (x != c) o.push_back(x);
  if (kind == 0 || (kind == 1 && !had)) o.push_back(c);  // add; toggle adds when absent; remove (kind 2) and toggle of a member drop it
  out = SortedUnique(o);
  return true;
}

// ---------------------------------------------------------------- points and lines
inline bool Finite(const Nums& v) {
  for (double x : v)
    if (!std::isfinite(x)) return false;
  return true;
}

inline double Dot3(const double* a, const double* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

// in = anchor (3), point (3); the point is moved onto the line through the anchor along the axis (0 red = x, 1 green = y, 2 blue = z)
inline Nums AxisLock(const Nums& in, int axis) {
  Nums o(in.begin() + 3, in.begin() + 6);
  for (int i = 0; i < 3; ++i)
    if (i != axis) o[static_cast<size_t>(i)] = in[static_cast<size_t>(i)];
  return o;
}

// in = edge start (3), edge end (3), point (3): the nearest point of the infinite line through the edge
inline bool EdgeLock(const Nums& in, Nums& out, std::string& why) {
  double d[3], w[3];
  for (int i = 0; i < 3; ++i) {
    d[i] = in[static_cast<size_t>(3 + i)] - in[static_cast<size_t>(i)];
    w[i] = in[static_cast<size_t>(6 + i)] - in[static_cast<size_t>(i)];
  }
  const double len2 = Dot3(d, d);
  if (len2 == 0) { why = "the edge has no length"; return false; }
  const double t = Dot3(w, d) / len2;
  out.assign(3, 0.0);
  for (int i = 0; i < 3; ++i) out[static_cast<size_t>(i)] = in[static_cast<size_t>(i)] + t * d[i];
  return true;
}

// in = three points of the face (3 each), point (3): the nearest point of the plane of the face
inline bool FaceLock(const Nums& in, Nums& out, std::string& why) {
  double u[3], v[3], w[3], n[3];
  for (int i = 0; i < 3; ++i) {
    u[i] = in[static_cast<size_t>(3 + i)] - in[static_cast<size_t>(i)];
    v[i] = in[static_cast<size_t>(6 + i)] - in[static_cast<size_t>(i)];
    w[i] = in[static_cast<size_t>(9 + i)] - in[static_cast<size_t>(i)];
  }
  n[0] = u[1] * v[2] - u[2] * v[1];
  n[1] = u[2] * v[0] - u[0] * v[2];
  n[2] = u[0] * v[1] - u[1] * v[0];
  const double len2 = Dot3(n, n);
  if (len2 == 0) { why = "the three points of the face are on one line"; return false; }
  const double t = Dot3(w, n) / len2;
  out.assign(3, 0.0);
  for (int i = 0; i < 3; ++i) out[static_cast<size_t>(i)] = in[static_cast<size_t>(9 + i)] - t * n[i];
  return true;
}

// ---------------------------------------------------------------- colour pickers: whole channel values 0 to 255
inline double Channel(double v) { return std::floor(v * 255 + 0.5); }

inline double HueChannel(double p, double q, double t) {
  if (t < 0) t += 1;
  if (t > 1) t -= 1;
  if (t < 1.0 / 6) return p + (q - p) * 6 * t;
  if (t < 0.5) return q;
  if (t < 2.0 / 3) return p + (q - p) * (2.0 / 3 - t) * 6;
  return p;
}

inline Nums FromHls(double h, double l, double s) {
  const double hue = h / 360;
  const double q = l < 0.5 ? l * (1 + s) : l + s - l * s;
  const double p = 2 * l - q;
  return {Channel(HueChannel(p, q, hue + 1.0 / 3)), Channel(HueChannel(p, q, hue)), Channel(HueChannel(p, q, hue - 1.0 / 3))};
}

inline Nums FromHsb(double h, double s, double b) {
  double hh = h / 60;
  if (hh >= 6) hh = 0;
  const int sector = static_cast<int>(std::floor(hh));
  const double f = hh - sector;
  const double p = b * (1 - s), q = b * (1 - s * f), t = b * (1 - s * (1 - f));
  switch (sector) {
    case 0: return {Channel(b), Channel(t), Channel(p)};
    case 1: return {Channel(q), Channel(b), Channel(p)};
    case 2: return {Channel(p), Channel(b), Channel(t)};
    case 3: return {Channel(p), Channel(q), Channel(b)};
    case 4: return {Channel(t), Channel(p), Channel(b)};
    default: return {Channel(b), Channel(p), Channel(q)};
  }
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
  if (op.compare(0, 5, "lock.") == 0) return op == "lock.edge" ? 9 : op == "lock.face" ? 12 : op == "lock.arrow_key" ? 1 : 6;
  if (op == "snap.half_circle") return 1;
  if (op.compare(0, 5, "draw.") == 0) return 4;
  if (op.compare(0, 7, "colour.") == 0) return 3;
  if (op == "snap.grid") return 3;
  if (op == "view.fit_page") return 4;
  if (op == "section.reverse") return 4;
  if (op == "texture.rotate_quarter") return 3;
  return 0;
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
  if (op.compare(0, 8, "arrange.") == 0) {
    if (!RectsValid(in)) { msg = op + ": expected whole rectangles x, y, w, h with w and h not below 0"; return false; }
    if (op == "arrange.distribute_across") out = Distribute(in, 0);
    else if (op == "arrange.distribute_up") out = Distribute(in, 1);
    else {
      const char* const kinds[8] = {"arrange.align_left", "arrange.align_right", "arrange.align_top", "arrange.align_bottom", "arrange.align_centres_across",
                                    "arrange.align_centres_up", "arrange.flip_left_right", "arrange.flip_top_bottom"};
      int kind = 0;
      while (kind < 7 && op != kinds[kind]) ++kind;
      out = AlignOrFlip(in, kind);
    }
  } else if (op.compare(0, 6, "stack.") == 0) {
    ok = Stack(in, op == "stack.to_front" ? 0 : op == "stack.forward" ? 1 : op == "stack.backward" ? 2 : 3, out, why);
  } else if (op == "select.add" || op == "select.toggle" || op == "select.remove") {
    ok = ClickSelect(in, op == "select.add" ? 0 : op == "select.toggle" ? 1 : 2, out, why);
  } else if (op == "lock.axis_red" || op == "lock.axis_green" || op == "lock.axis_blue") {
    out = AxisLock(in, op == "lock.axis_red" ? 0 : op == "lock.axis_green" ? 1 : 2);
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
    const double side = std::fabs(dx) > std::fabs(dy) ? std::fabs(dx) : std::fabs(dy);
    out = {in[0], in[1], in[0] + (dx < 0 ? -side : side), in[1] + (dy < 0 ? -side : side)};
  } else if (op == "colour.from_hls" || op == "colour.from_hsb") {
    if (in[0] < 0 || in[0] > 360 || in[1] < 0 || in[1] > 1 || in[2] < 0 || in[2] > 1) {
      why = "the hue must be from 0 to 360 and the other two from 0 to 1";
      ok = false;
    } else {
      out = (op == "colour.from_hls") ? FromHls(in[0], in[1], in[2]) : FromHsb(in[0], in[1], in[2]);
    }
  } else if (op == "colour.pack_rgb") {
    for (double c : in)
      if (!Whole(c) || c < 0 || c > 255) { why = "each channel must be a whole number from 0 to 255"; ok = false; }
    if (ok) out = {in[0] * 65536 + in[1] * 256 + in[2]};
  } else if (op == "snap.grid") {
    if (!(in[0] > 0)) { why = "the grid spacing must be above 0"; ok = false; }
    else out = {std::floor(in[1] / in[0] + 0.5) * in[0], std::floor(in[2] / in[0] + 0.5) * in[0]};
  } else if (op == "view.fit_page") {
    if (!(in[0] > 0 && in[1] > 0 && in[2] > 0 && in[3] > 0)) { why = "page and window sizes must be above 0"; ok = false; }
    else {
      const double across = in[2] / in[0], up = in[3] / in[1];
      const double s = across < up ? across : up;
      out = {s, (in[2] - in[0] * s) / 2, (in[3] - in[1] * s) / 2};
    }
  } else if (op == "measure.area_sum") {
    // in = number of polygons, then for each: its corner count (3 or more) and the x, y of every corner
    size_t at = 1;
    double sum = 0;
    if (in.empty() || !Whole(in[0]) || in[0] < 1) { why = "the polygon count must be a whole number of at least 1"; ok = false; }
    for (size_t p = 0; ok && p < static_cast<size_t>(in[0]); ++p) {
      if (at >= in.size() || !Whole(in[at]) || in[at] < 3 || at + 1 + 2 * static_cast<size_t>(in[at]) > in.size()) {
        why = "a polygon needs a corner count of 3 or more and that many x, y pairs";
        ok = false;
        break;
      }
      const size_t k = static_cast<size_t>(in[at]);
      const double* c = &in[at + 1];
      double twice = 0;
      for (size_t i = 0; i < k; ++i) {
        const size_t j = (i + 1) % k;
        twice += c[2 * i] * c[2 * j + 1] - c[2 * j] * c[2 * i + 1];
      }
      sum += std::fabs(twice) / 2;
      at += 1 + 2 * k;
    }
    if (ok && at != in.size()) { why = "numbers are left over after the last polygon"; ok = false; }
    if (ok) out = {sum};
  } else if (op == "select.window") {
    // in = two corners of the box, the count, then id, x, y, w, h of each entity; the entities fully inside the box (edges may touch)
    if (in.size() < 5 || !Whole(in[4]) || in[4] < 0 || in.size() != 5 + 5 * static_cast<size_t>(in[4])) { why = "expected the box, a count and five numbers per entity"; ok = false; }
    const double bx0 = ok ? (in[0] < in[2] ? in[0] : in[2]) : 0, bx1 = ok ? (in[0] < in[2] ? in[2] : in[0]) : 0;
    const double by0 = ok ? (in[1] < in[3] ? in[1] : in[3]) : 0, by1 = ok ? (in[1] < in[3] ? in[3] : in[1]) : 0;
    for (size_t i = 0; ok && i < static_cast<size_t>(in[4]); ++i) {
      const double* e = &in[5 + 5 * i];
      if (!Whole(e[0]) || e[3] < 0 || e[4] < 0) { why = "an entity needs a whole identifier and sizes not below 0"; ok = false; break; }
      if (e[1] >= bx0 && e[1] + e[3] <= bx1 && e[2] >= by0 && e[2] + e[4] <= by1) out.push_back(e[0]);
    }
  } else if (op == "section.reverse") {
    if (in[0] == 0 && in[1] == 0 && in[2] == 0) { why = "the plane needs a normal that is not zero"; ok = false; }
    else out = {-in[0], -in[1], -in[2], -in[3]};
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
