#pragma once

// Freehand sketching (header only, namespace dino8::kernel::cad2d): the pen records a point whenever the cursor has moved at least SKETCHINC from the last recorded point, and a finished stroke becomes
// line segments (SKPOLY 0), one polyline (1) or one spline (2) that stays within SKTOLERANCE of every recorded point (a tolerance of 0 makes it pass through all of them).

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <vector>

#include "dino8/kernel/cad2d_units_calc.h"

namespace dino8::kernel::cad2d {

struct SketchSettings {
  double inc = 0.1;          // SKETCHINC: the recording increment
  int skpoly = 0;            // SKPOLY: 0 lines, 1 polyline, 2 spline
  double sktolerance = 0.5;  // SKTOLERANCE: how far a spline may stray from the recorded points
};

class SketchRecorder {
 public:
  explicit SketchRecorder(double inc) : inc_(inc) {}
  void PenDown(P2 p) { PenUp(); cur_.push_back(p); down_ = true; }
  // Records the cursor position when it is at least the increment away from the last recorded point.
  void Move(P2 p) {
    if (!down_ || cur_.empty()) return;
    if (Dist(p, cur_.back()) >= inc_) cur_.push_back(p);
  }
  // Ends the stroke; a stroke that never left its first point is dropped.
  void PenUp() {
    if (down_ && cur_.size() >= 2) strokes_.push_back(cur_);
    cur_.clear();
    down_ = false;
  }
  const std::vector<std::vector<P2>>& strokes() const { return strokes_; }

 private:
  double inc_;
  bool down_ = false;
  std::vector<P2> cur_;
  std::vector<std::vector<P2>> strokes_;
};

using Bezier3 = std::array<P2, 4>;

namespace sketch_detail {
constexpr int kSamplesPerPiece = 800;  // samples per cubic piece when the distance of a point to the spline is measured
constexpr int kMaxHalvings = 40;       // the Douglas-Peucker tolerance is halved at most this often while fitting
inline double DistToSegment(P2 p, P2 a, P2 b) {
  const double dx = b.x - a.x, dy = b.y - a.y, l2 = dx * dx + dy * dy;
  double t = l2 > 0 ? ((p.x - a.x) * dx + (p.y - a.y) * dy) / l2 : 0;
  t = std::max(0.0, std::min(1.0, t));
  return std::hypot(a.x + t * dx - p.x, a.y + t * dy - p.y);
}
// Indices of the points kept by Douglas-Peucker simplification with the given tolerance (both ends always kept).
inline std::vector<size_t> Simplify(const std::vector<P2>& p, double tol) {
  std::vector<char> keep(p.size(), 0);
  keep.front() = keep.back() = 1;
  std::vector<std::pair<size_t, size_t>> todo = {{0, p.size() - 1}};
  while (!todo.empty()) {
    const auto [a, b] = todo.back();
    todo.pop_back();
    double worst = -1;
    size_t at = a;
    for (size_t i = a + 1; i < b; ++i) {
      const double d = DistToSegment(p[i], p[a], p[b]);
      if (d > worst) { worst = d; at = i; }
    }
    if (worst > tol) { keep[at] = 1; todo.push_back({a, at}); todo.push_back({at, b}); }
  }
  std::vector<size_t> out;
  for (size_t i = 0; i < p.size(); ++i) if (keep[i]) out.push_back(i);
  return out;
}
// Cubic Bezier pieces of the Catmull-Rom spline through the points (end points repeated).
inline std::vector<Bezier3> CatmullRom(const std::vector<P2>& q) {
  std::vector<Bezier3> out;
  const size_t n = q.size();
  for (size_t i = 0; i + 1 < n; ++i) {
    const P2 p0 = q[i == 0 ? 0 : i - 1], p1 = q[i], p2 = q[i + 1], p3 = q[i + 2 < n ? i + 2 : n - 1];
    out.push_back({p1, P2{p1.x + (p2.x - p0.x) / 6.0, p1.y + (p2.y - p0.y) / 6.0}, P2{p2.x - (p3.x - p1.x) / 6.0, p2.y - (p3.y - p1.y) / 6.0}, p2});
  }
  return out;
}
inline P2 BezierPoint(const Bezier3& b, double t) {
  const double u = 1 - t, a = u * u * u, c = 3 * u * u * t, d = 3 * u * t * t, e = t * t * t;
  return {a * b[0].x + c * b[1].x + d * b[2].x + e * b[3].x, a * b[0].y + c * b[1].y + d * b[2].y + e * b[3].y};
}
inline double MaxDeviation(const std::vector<Bezier3>& curve, const std::vector<P2>& pts) {
  std::vector<P2> poly;
  for (const Bezier3& b : curve) for (int k = 0; k <= kSamplesPerPiece; ++k) poly.push_back(BezierPoint(b, static_cast<double>(k) / kSamplesPerPiece));
  double worst = 0;
  for (const P2& p : pts) {
    double best = std::numeric_limits<double>::infinity();
    for (size_t i = 0; i + 1 < poly.size(); ++i) best = std::min(best, DistToSegment(p, poly[i], poly[i + 1]));
    worst = std::max(worst, best);
  }
  return worst;
}
}  // namespace sketch_detail

struct SketchObject {
  enum Kind { Line, Polyline, Spline } kind = Line;
  std::vector<P2> pts;          // Line: two points; Polyline: the vertices; Spline: the fit points
  std::vector<Bezier3> pieces;  // Spline: the cubic pieces through the fit points
};
// Turns the recorded strokes into objects: SKPOLY 0 one line per recorded segment, 1 one polyline per stroke, 2 one spline per stroke that stays within `tolerance` of all recorded points.
inline std::vector<SketchObject> ConvertSketch(const std::vector<std::vector<P2>>& strokes, const SketchSettings& s) {
  using namespace sketch_detail;
  std::vector<SketchObject> out;
  for (const auto& st : strokes) {
    if (st.size() < 2) continue;
    if (s.skpoly == 0) {
      for (size_t i = 0; i + 1 < st.size(); ++i) { SketchObject o; o.kind = SketchObject::Line; o.pts = {st[i], st[i + 1]}; out.push_back(o); }
    } else if (s.skpoly == 1) {
      SketchObject o;
      o.kind = SketchObject::Polyline;
      o.pts = st;
      out.push_back(o);
    } else {
      SketchObject o;
      o.kind = SketchObject::Spline;
      double tol = std::max(0.0, s.sktolerance);
      std::vector<P2> fit = st;
      if (tol > 0) {
        double dp = tol;
        for (int iter = 0; iter < kMaxHalvings; ++iter) {
          const std::vector<size_t> idx = Simplify(st, dp);
          std::vector<P2> q;
          for (size_t i : idx) q.push_back(st[i]);
          const std::vector<Bezier3> pieces = CatmullRom(q);
          if (q.size() == st.size() || MaxDeviation(pieces, st) <= tol) { fit = q; break; }
          dp /= 2;
        }
      }
      o.pts = fit;
      o.pieces = CatmullRom(fit);
      out.push_back(o);
    }
  }
  return out;
}

}  // namespace dino8::kernel::cad2d
