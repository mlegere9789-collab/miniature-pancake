#include "dino8/kernel/cad2d_draft2d.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>

namespace dino8::kernel::cad2d::draft2d {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kTouch = 1e-9;       // a gap of at most this counts as touching
constexpr double kShort = 1e-12;      // a length below this counts as zero
constexpr double kBend = 1e-9;        // a turn of at most this many radians counts as straight
constexpr int kMaxPoints = 1000000;   // most points one measure or divide may create

[[noreturn]] void Refuse(const char* what) { throw std::invalid_argument(what); }

double Rad(double deg) { return deg * kPi / 180.0; }
double Deg(double rad) { return rad * 180.0 / kPi; }
bool Finite(double v) { return std::isfinite(v); }
double Len(double x, double y) { return std::sqrt(x * x + y * y); }

ArcShape MakeArc(double cx, double cy, double r, double start_deg, double end_deg, bool clockwise) {
  ArcShape a;
  a.cx = cx;
  a.cy = cy;
  a.r = r;
  a.start_deg = NormalizeDegrees(start_deg);
  a.end_deg = NormalizeDegrees(end_deg);
  double sweep = NormalizeDegrees(end_deg - start_deg);
  a.sweep_deg = sweep;
  const double from = clockwise ? a.end_deg : a.start_deg;
  const double to = clockwise ? a.start_deg : a.end_deg;
  a.sx = cx + r * std::cos(Rad(from));
  a.sy = cy + r * std::sin(Rad(from));
  a.ex = cx + r * std::cos(Rad(to));
  a.ey = cy + r * std::sin(Rad(to));
  return a;
}

double SweepOf(double r, double start_deg, double end_deg) {
  if (!(r > 0) || !Finite(r) || !Finite(start_deg) || !Finite(end_deg)) Refuse("the arc needs a positive radius and finite angles");
  const double sweep = NormalizeDegrees(end_deg - start_deg);
  if (sweep < 1e-9 || sweep > 360.0 - 1e-9) Refuse("the arc has no sweep");
  return sweep;
}

// The point at path length t along the chain, the chain closed when `closed`.
struct Chain {
  std::vector<Pt> p;
  std::vector<double> cum;  // cum[i] = length from p[0] to p[i]
  double total = 0;
};
Chain MakeChain(const std::vector<Pt>& pts, bool closed) {
  if (pts.size() < 2) Refuse("a polyline needs two vertices");
  Chain c;
  c.p = pts;
  if (closed && pts.size() < 3) Refuse("a closed polyline needs three vertices");
  if (closed) c.p.push_back(pts.front());
  c.cum.push_back(0);
  for (std::size_t i = 1; i < c.p.size(); ++i) {
    if (!Finite(c.p[i].x) || !Finite(c.p[i].y)) Refuse("a vertex is not finite");
    c.cum.push_back(c.cum.back() + Len(c.p[i].x - c.p[i - 1].x, c.p[i].y - c.p[i - 1].y));
  }
  c.total = c.cum.back();
  if (!(c.total > kShort)) Refuse("the polyline has no length");
  return c;
}
Pt AtLength(const Chain& c, double t) {
  for (std::size_t i = 0; i + 1 < c.p.size(); ++i) {
    const double seg = c.cum[i + 1] - c.cum[i];
    if (!(seg > 0)) continue;
    if (t <= c.cum[i + 1] || i + 2 == c.p.size()) {
      const double f = (t - c.cum[i]) / seg;
      return {c.p[i].x + f * (c.p[i + 1].x - c.p[i].x), c.p[i].y + f * (c.p[i + 1].y - c.p[i].y)};
    }
  }
  return c.p.back();
}

bool PointLess(const Pt& a, const Pt& b) {
  if (std::fabs(a.x - b.x) > kTouch) return a.x < b.x;
  return a.y < b.y;
}
std::vector<Pt> SortedUnique(std::vector<Pt> v) {
  std::sort(v.begin(), v.end(), PointLess);
  std::vector<Pt> out;
  for (const Pt& p : v)
    if (out.empty() || std::fabs(p.x - out.back().x) > kTouch || std::fabs(p.y - out.back().y) > kTouch) out.push_back(p);
  return out;
}

// The points common to the circles (a, ra) and (b, rb) with touching circles giving one point.
void CircleCircle(Pt a, double ra, Pt b, double rb, std::vector<Pt>* out) {
  const double dx = b.x - a.x, dy = b.y - a.y;
  const double d = Len(dx, dy);
  const double ux = dx / d, uy = dy / d;
  if (d > ra + rb + kTouch || d < std::fabs(ra - rb) - kTouch) return;
  if (d >= ra + rb - kTouch) {
    out->push_back({a.x + ra * ux, a.y + ra * uy});
    return;
  }
  if (d <= std::fabs(ra - rb) + kTouch) {
    const double s = ra >= rb ? 1.0 : -1.0;
    out->push_back({a.x + s * ra * ux, a.y + s * ra * uy});
    return;
  }
  const double along = (d * d + ra * ra - rb * rb) / (2.0 * d);
  const double h = std::sqrt(std::max(0.0, ra * ra - along * along));
  const double mx = a.x + along * ux, my = a.y + along * uy;
  out->push_back({mx - h * uy, my + h * ux});
  out->push_back({mx + h * uy, my - h * ux});
}

}  // namespace

double NormalizeDegrees(double deg) {
  double v = std::fmod(deg, 360.0);
  if (v < 0) v += 360.0;
  if (v >= 360.0) v = 0.0;
  return v + 0.0;
}

// ---------------------------------------------------------------------------------------------------------------------------------- measure, divide
std::vector<Pt> DivideArc(double cx, double cy, double r, double start_deg, double end_deg, int parts) {
  const double sweep = SweepOf(r, start_deg, end_deg);
  if (parts < 2 || parts > kMaxPoints) Refuse("the number of parts must be from 2 up");
  std::vector<Pt> out;
  for (int k = 1; k < parts; ++k) {
    const double a = Rad(start_deg + sweep * k / parts);
    out.push_back({cx + r * std::cos(a), cy + r * std::sin(a)});
  }
  return out;
}

std::vector<Pt> MeasureArc(double cx, double cy, double r, double start_deg, double end_deg, double step) {
  const double sweep = SweepOf(r, start_deg, end_deg);
  if (!(step > 0) || !Finite(step)) Refuse("the step must be positive");
  const double length = r * Rad(sweep);
  if (length / step > kMaxPoints) Refuse("too many points");
  std::vector<Pt> out;
  for (int k = 1; k * step <= length - kTouch; ++k) {
    const double a = Rad(start_deg) + k * step / r;
    out.push_back({cx + r * std::cos(a), cy + r * std::sin(a)});
  }
  return out;
}

std::vector<Pt> DividePolyline(const std::vector<Pt>& pts, bool closed, int parts) {
  const Chain c = MakeChain(pts, closed);
  if (parts < 2 || parts > kMaxPoints) Refuse("the number of parts must be from 2 up");
  std::vector<Pt> out;
  for (int k = 1; k < parts; ++k) out.push_back(AtLength(c, c.total * k / parts));
  return out;
}

std::vector<Pt> MeasurePolyline(const std::vector<Pt>& pts, bool closed, double step) {
  const Chain c = MakeChain(pts, closed);
  if (!(step > 0) || !Finite(step)) Refuse("the step must be positive");
  if (c.total / step > kMaxPoints) Refuse("too many points");
  std::vector<Pt> out;
  for (int k = 1; k * step <= c.total - kTouch; ++k) out.push_back(AtLength(c, k * step));
  return out;
}

// ---------------------------------------------------------------------------------------------------------------------------------- tangent circles
std::vector<Pt> TangentCirclesToTwoCircles(Pt c1, double r1, Pt c2, double r2, double r) {
  if (!(r > 0) || !(r1 > 0) || !(r2 > 0) || !Finite(r) || !Finite(r1) || !Finite(r2)) Refuse("radii must be positive");
  if (Len(c2.x - c1.x, c2.y - c1.y) < kShort) Refuse("the circles have the same centre");
  std::vector<Pt> found;
  const double near1[2] = {r + r1, std::fabs(r - r1)};
  const double near2[2] = {r + r2, std::fabs(r - r2)};
  for (int i = 0; i < 2; ++i) {
    if (i == 1 && std::fabs(r - r1) < kTouch) continue;
    for (int j = 0; j < 2; ++j) {
      if (j == 1 && std::fabs(r - r2) < kTouch) continue;
      CircleCircle(c1, near1[i], c2, near2[j], &found);
    }
  }
  return SortedUnique(found);
}

std::vector<Pt> TangentCirclesToLineAndCircle(Pt l0, Pt l1, Pt c, double rc, double r) {
  if (!(r > 0) || !(rc > 0) || !Finite(r) || !Finite(rc)) Refuse("radii must be positive");
  const double dx = l1.x - l0.x, dy = l1.y - l0.y;
  const double len = Len(dx, dy);
  if (len < kShort) Refuse("the line has no direction");
  const double ux = dx / len, uy = dy / len;
  const double nx = -uy, ny = ux;
  std::vector<Pt> found;
  const double dist[2] = {r + rc, std::fabs(r - rc)};
  for (int side = -1; side <= 1; side += 2) {
    const double ox = l0.x + side * r * nx, oy = l0.y + side * r * ny;
    const double e = (c.x - ox) * nx + (c.y - oy) * ny;  // signed distance of the circle centre from the offset line
    for (int i = 0; i < 2; ++i) {
      if (i == 1 && std::fabs(r - rc) < kTouch) continue;
      const double d = dist[i];
      if (std::fabs(e) > d + kTouch) continue;
      const double fx = c.x - e * nx, fy = c.y - e * ny;
      if (std::fabs(e) >= d - kTouch) {
        found.push_back({fx, fy});
      } else {
        const double h = std::sqrt(d * d - e * e);
        found.push_back({fx - h * ux, fy - h * uy});
        found.push_back({fx + h * ux, fy + h * uy});
      }
    }
  }
  return SortedUnique(found);
}

// ---------------------------------------------------------------------------------------------------------------------------------- arcs
ArcShape ArcFromStartCentreAngle(Pt start, Pt centre, double included_deg) {
  const double r = Len(start.x - centre.x, start.y - centre.y);
  if (!(r > kShort) || !Finite(r)) Refuse("the start point is at the centre");
  if (!Finite(included_deg) || std::fabs(included_deg) < 1e-9 || std::fabs(included_deg) >= 360.0 - 1e-9) Refuse("the included angle must be nonzero and under 360");
  const double a0 = Deg(std::atan2(start.y - centre.y, start.x - centre.x));
  if (included_deg > 0) return MakeArc(centre.x, centre.y, r, a0, a0 + included_deg, false);
  return MakeArc(centre.x, centre.y, r, a0 + included_deg, a0, true);
}

ArcShape ArcFromCentreStartChord(Pt centre, Pt start, double chord) {
  const double r = Len(start.x - centre.x, start.y - centre.y);
  if (!(r > kShort) || !Finite(r)) Refuse("the start point is at the centre");
  if (!(chord > 0) || !Finite(chord) || chord > 2.0 * r + kTouch) Refuse("the chord must be above 0 and at most the diameter");
  const double included = Deg(2.0 * std::asin(std::min(1.0, chord / (2.0 * r))));
  return ArcFromStartCentreAngle(start, centre, included);
}

ArcShape ArcFromStartEndRadius(Pt start, Pt end, double signed_radius) {
  const double dx = end.x - start.x, dy = end.y - start.y;
  const double c = Len(dx, dy);
  if (!(c > kShort) || !Finite(c)) Refuse("start and end coincide");
  const double r = std::fabs(signed_radius);
  if (!Finite(r) || r < c / 2.0 - kTouch) Refuse("the radius is shorter than half the chord");
  const double h = std::sqrt(std::max(0.0, r * r - c * c / 4.0));
  const double side = signed_radius > 0 ? 1.0 : -1.0;  // minor arc: centre on the left of start to end
  const double cx = (start.x + end.x) / 2.0 + side * h * (-dy / c);
  const double cy = (start.y + end.y) / 2.0 + side * h * (dx / c);
  const double a0 = Deg(std::atan2(start.y - cy, start.x - cx));
  const double a1 = Deg(std::atan2(end.y - cy, end.x - cx));
  return MakeArc(cx, cy, r, a0, a1, false);
}

// ---------------------------------------------------------------------------------------------------------------------------------- rectangle
std::vector<Vertex> RectangleOutline(Pt first, Pt opposite, double rotation_deg, CornerKind kind, double a, double b) {
  if (!Finite(first.x) || !Finite(first.y) || !Finite(opposite.x) || !Finite(opposite.y) || !Finite(rotation_deg) || !Finite(a) || !Finite(b)) Refuse("input is not finite");
  const double cs = std::cos(Rad(rotation_deg)), sn = std::sin(Rad(rotation_deg));
  const double wx = opposite.x - first.x, wy = opposite.y - first.y;
  const double w = cs * wx + sn * wy, h = -sn * wx + cs * wy;  // the opposite corner in the turned frame
  if (std::fabs(w) < kShort || std::fabs(h) < kShort) Refuse("the rectangle has no area");
  const double sx = w > 0 ? 1.0 : -1.0, sy = h > 0 ? 1.0 : -1.0;
  double cut_x = 0, cut_y = 0;
  if (kind == CornerKind::Chamfer) {
    if (a < 0 || b < 0) Refuse("a chamfer distance must not be negative");
    if ((a == 0) != (b == 0)) Refuse("both chamfer distances are zero or both are above zero");
    cut_x = a;
    cut_y = b;
  } else if (kind == CornerKind::Fillet) {
    if (a < 0) Refuse("the fillet radius must not be negative");
    cut_x = a;
    cut_y = a;
  }
  if (2.0 * cut_x >= std::fabs(w) || 2.0 * cut_y >= std::fabs(h)) Refuse("the corner cuts leave no straight edge");
  const double lx[4] = {0, w, w, 0}, ly[4] = {0, 0, h, h};
  const double ex[4] = {sx, 0, -sx, 0}, ey[4] = {0, sy, 0, -sy};
  const double cuts[4] = {cut_x, cut_y, cut_x, cut_y};
  auto world = [&](double px, double py, double bulge) { return Vertex{first.x + cs * px - sn * py, first.y + sn * px + cs * py, bulge}; };
  std::vector<Vertex> out;
  if (cut_x == 0 && cut_y == 0) {
    for (int i = 0; i < 4; ++i) out.push_back(world(lx[i], ly[i], 0));
    return out;
  }
  const double arc = kind == CornerKind::Fillet ? std::tan(kPi / 8.0) * sx * sy : 0.0;
  for (int i = 0; i < 4; ++i) {
    const int n = (i + 1) % 4;
    out.push_back(world(lx[i] + ex[i] * cuts[i], ly[i] + ey[i] * cuts[i], 0));
    out.push_back(world(lx[n] - ex[i] * cuts[i], ly[n] - ey[i] * cuts[i], arc));
  }
  return out;
}

// ---------------------------------------------------------------------------------------------------------------------------------- polylines
std::vector<Vertex> ReversePolyline(const std::vector<Vertex>& v, bool closed) {
  const std::size_t n = v.size();
  if (n < 2 || (closed && n < 3)) Refuse("too few vertices");
  std::vector<Vertex> out;
  if (!closed) {
    for (std::size_t j = 0; j < n; ++j) {
      const Vertex& src = v[n - 1 - j];
      out.push_back({src.x, src.y, j + 1 < n ? -v[n - 2 - j].bulge + 0.0 : 0.0});
    }
    return out;
  }
  // vertex 0 stays first; the segment that ran from vertex k to k + 1 now runs from k + 1 to k
  for (std::size_t j = 0; j < n; ++j) {
    const std::size_t k = (n - j) % n;
    const std::size_t seg = (k + n - 1) % n;  // the old segment that now starts at vertex k
    out.push_back({v[k].x, v[k].y, -v[seg].bulge + 0.0});
  }
  return out;
}

namespace {
struct Corner {
  double ux_in = 0, uy_in = 0, ux_out = 0, uy_out = 0, turn = 0;
  bool bends = false;
};
std::vector<double> SegmentLengths(const std::vector<Pt>& p, bool closed) {
  const std::size_t n = p.size();
  if (n < 2 || (closed && n < 3)) Refuse("too few vertices");
  std::vector<double> len;
  for (std::size_t i = 0; i < (closed ? n : n - 1); ++i) {
    const Pt& a = p[i];
    const Pt& b = p[(i + 1) % n];
    if (!Finite(a.x) || !Finite(a.y) || !Finite(b.x) || !Finite(b.y)) Refuse("a vertex is not finite");
    len.push_back(Len(b.x - a.x, b.y - a.y));
    if (!(len.back() > kShort)) Refuse("a segment has no length");
  }
  return len;
}
// Corner data at every vertex: for an open polyline the end vertices have none.
std::vector<Corner> Corners(const std::vector<Pt>& p, bool closed, const std::vector<double>& len) {
  const std::size_t n = p.size();
  std::vector<Corner> out(n);
  for (std::size_t i = 0; i < n; ++i) {
    if (!closed && (i == 0 || i + 1 == n)) continue;
    const std::size_t prev = (i + n - 1) % n;
    const std::size_t next = (i + 1) % n;
    Corner& c = out[i];
    c.ux_in = (p[i].x - p[prev].x) / len[prev];
    c.uy_in = (p[i].y - p[prev].y) / len[prev];
    c.ux_out = (p[next].x - p[i].x) / len[i];
    c.uy_out = (p[next].y - p[i].y) / len[i];
    c.turn = std::atan2(c.ux_in * c.uy_out - c.uy_in * c.ux_out, c.ux_in * c.ux_out + c.uy_in * c.uy_out);
    c.bends = std::fabs(c.turn) > kBend;
  }
  return out;
}
// The lengths that the corners take from each segment must leave a gap.
void CheckRoom(const std::vector<double>& len, bool closed, const std::vector<double>& back, const std::vector<double>& forward) {
  const std::size_t n = back.size();
  for (std::size_t i = 0; i < len.size(); ++i) {
    const std::size_t next = (i + 1) % n;
    if (forward[i] + back[next] > len[i] - kTouch) Refuse("the corners are too large for the segments");
  }
  (void)closed;
}
}  // namespace

std::vector<Vertex> FilletPolylineCorners(const std::vector<Pt>& pts, bool closed, double radius) {
  if (!(radius >= 0) || !Finite(radius)) Refuse("the radius must not be negative");
  const std::vector<double> len = SegmentLengths(pts, closed);
  const std::size_t n = pts.size();
  if (radius == 0) {
    std::vector<Vertex> same;
    for (const Pt& p : pts) same.push_back({p.x, p.y, 0});
    return same;
  }
  const std::vector<Corner> cor = Corners(pts, closed, len);
  std::vector<double> t(n, 0.0);
  for (std::size_t i = 0; i < n; ++i) {
    if (!cor[i].bends) continue;
    if (std::fabs(cor[i].turn) > kPi - kBend) Refuse("a segment doubles back on the previous one");
    t[i] = radius * std::tan(std::fabs(cor[i].turn) / 2.0);
  }
  CheckRoom(len, closed, t, t);
  std::vector<Vertex> out;
  for (std::size_t i = 0; i < n; ++i) {
    const Corner& c = cor[i];
    if (!c.bends) {
      out.push_back({pts[i].x, pts[i].y, 0});
      continue;
    }
    out.push_back({pts[i].x - c.ux_in * t[i], pts[i].y - c.uy_in * t[i], std::tan(c.turn / 4.0)});
    out.push_back({pts[i].x + c.ux_out * t[i], pts[i].y + c.uy_out * t[i], 0});
  }
  return out;
}

std::vector<Pt> ChamferPolylineCorners(const std::vector<Pt>& pts, bool closed, double back, double forward) {
  if (!(back >= 0) || !(forward >= 0) || !Finite(back) || !Finite(forward)) Refuse("a distance must not be negative");
  if ((back == 0) != (forward == 0)) Refuse("both distances are zero or both are above zero");
  const std::vector<double> len = SegmentLengths(pts, closed);
  const std::size_t n = pts.size();
  if (back == 0) return pts;
  const std::vector<Corner> cor = Corners(pts, closed, len);
  std::vector<double> bk(n, 0.0), fw(n, 0.0);
  for (std::size_t i = 0; i < n; ++i)
    if (cor[i].bends) {
      bk[i] = back;
      fw[i] = forward;
    }
  CheckRoom(len, closed, bk, fw);
  std::vector<Pt> out;
  for (std::size_t i = 0; i < n; ++i) {
    const Corner& c = cor[i];
    if (!c.bends) {
      out.push_back(pts[i]);
      continue;
    }
    out.push_back({pts[i].x - c.ux_in * back, pts[i].y - c.uy_in * back});
    out.push_back({pts[i].x + c.ux_out * forward, pts[i].y + c.uy_out * forward});
  }
  return out;
}

// ---------------------------------------------------------------------------------------------------------------------------------- blocks and arrays
Affine BlockInsertMatrix(Pt base, Pt insert, double sx, double sy, double rotation_deg) {
  if (!Finite(sx) || !Finite(sy) || !Finite(rotation_deg) || sx == 0 || sy == 0) Refuse("a scale factor must be finite and not zero");
  const double cs = std::cos(Rad(rotation_deg)), sn = std::sin(Rad(rotation_deg));
  const double m00 = cs * sx, m01 = -sn * sy, m10 = sn * sx, m11 = cs * sy;
  return {m00, m01, insert.x - (m00 * base.x + m01 * base.y), m10, m11, insert.y - (m10 * base.x + m11 * base.y)};
}

std::vector<Affine> RectangularArrayOfBlock(const Affine& m, int rows, int cols, double row_step, double col_step, double axis_deg) {
  if (rows < 1 || cols < 1 || static_cast<long long>(rows) * cols > kMaxPoints) Refuse("rows and columns must be at least 1");
  const double cs = std::cos(Rad(axis_deg)), sn = std::sin(Rad(axis_deg));
  std::vector<Affine> out;
  for (int r = 0; r < rows; ++r)
    for (int c = 0; c < cols; ++c) {
      const double ox = c * col_step, oy = r * row_step;
      Affine item = m;
      item[2] += cs * ox - sn * oy;
      item[5] += sn * ox + cs * oy;
      out.push_back(item);
    }
  return out;
}

std::vector<Affine> PolarArrayOfBlock(const Affine& m, Pt insert, Pt centre, int count, double fill_deg, bool rotate_items) {
  if (count < 1 || count > kMaxPoints) Refuse("the item count must be at least 1");
  double step = 0;
  if (count > 1) {
    if (!Finite(fill_deg) || fill_deg == 0) Refuse("the fill angle is zero");
    step = std::fabs(std::fabs(fill_deg) - 360.0) < kTouch ? fill_deg / count : fill_deg / (count - 1);
  }
  std::vector<Affine> out;
  for (int k = 0; k < count; ++k) {
    const double cs = std::cos(Rad(k * step)), sn = std::sin(Rad(k * step));
    Affine item = m;
    if (rotate_items) {
      item = {cs * m[0] - sn * m[3], cs * m[1] - sn * m[4], cs * (m[2] - centre.x) - sn * (m[5] - centre.y) + centre.x,
              sn * m[0] + cs * m[3], sn * m[1] + cs * m[4], sn * (m[2] - centre.x) + cs * (m[5] - centre.y) + centre.y};
    } else {
      const double moved_x = cs * (insert.x - centre.x) - sn * (insert.y - centre.y) + centre.x;
      const double moved_y = sn * (insert.x - centre.x) + cs * (insert.y - centre.y) + centre.y;
      item[2] += moved_x - insert.x;
      item[5] += moved_y - insert.y;
    }
    out.push_back(item);
  }
  return out;
}

// ---------------------------------------------------------------------------------------------------------------------------------- offsets
double OffsetCircleRadius(double r, double distance, bool outside) {
  if (!(r > 0) || !(distance > 0) || !Finite(r) || !Finite(distance)) Refuse("radius and distance must be positive");
  const double out = outside ? r + distance : r - distance;
  if (!(out > kShort)) Refuse("the offset circle collapses");
  return out;
}

ArcShape OffsetArc(double cx, double cy, double r, double start_deg, double end_deg, double distance, bool outside) {
  SweepOf(r, start_deg, end_deg);
  return MakeArc(cx, cy, OffsetCircleRadius(r, distance, outside), start_deg, end_deg, false);
}

ArcShape OffsetArcThroughPoint(double cx, double cy, double r, double start_deg, double end_deg, Pt through) {
  SweepOf(r, start_deg, end_deg);
  const double nr = Len(through.x - cx, through.y - cy);
  if (!(nr > kShort) || !Finite(nr)) Refuse("the point is at the centre");
  return MakeArc(cx, cy, nr, start_deg, end_deg, false);
}

}  // namespace dino8::kernel::cad2d::draft2d
