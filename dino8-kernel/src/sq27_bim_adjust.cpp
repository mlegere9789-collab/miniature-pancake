#include "dino8/kernel/sq27_bim_adjust.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace dino8::kernel::sq27 {

namespace {

constexpr double kTol = 1e-9;

AV Sub(const AV& p, const AV& q) { return {p.x - q.x, p.y - q.y, p.z - q.z}; }
AV Add(const AV& p, const AV& q) { return {p.x + q.x, p.y + q.y, p.z + q.z}; }
AV Mul(const AV& p, double s) { return {p.x * s, p.y * s, p.z * s}; }
double Dot(const AV& p, const AV& q) { return p.x * q.x + p.y * q.y + p.z * q.z; }
double Len(const AV& p) { return std::sqrt(Dot(p, p)); }
bool Finite(const AV& p) { return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z); }

// Closest point of the segment [q0, q1] to p.
AV ClosestOnSegment(const AV& p, const AV& q0, const AV& q1) {
  const AV e = Sub(q1, q0);
  const double c = Dot(e, e);
  double s = c > 0 ? Dot(Sub(p, q0), e) / c : 0.0;
  s = std::min(1.0, std::max(0.0, s));
  return Add(q0, Mul(e, s));
}

// Where the line p0 + t u (u a unit vector) meets the segment [q0, q1]: true with t and the meeting point; false when the line is parallel to the segment or misses it
// by more than the tolerance.
bool LineMeetsSegment(const AV& p0, const AV& u, const AV& q0, const AV& q1, double& t, AV& hit) {
  const AV v = Sub(q1, q0), w0 = Sub(p0, q0);
  const double b = Dot(u, v), c = Dot(v, v), d = Dot(u, w0), e = Dot(v, w0);
  const double denom = c - b * b;       // a = u . u = 1
  if (!(c > 0) || denom < 1e-12 * c) return false;
  double s = (e - b * d) / denom;
  s = std::min(1.0, std::max(0.0, s));
  const AV qs = Add(q0, Mul(v, s));
  t = Dot(u, Sub(qs, p0));
  const AV pt = Add(p0, Mul(u, t));
  if (Len(Sub(pt, qs)) > kTol) return false;
  hit = qs;
  return true;
}

}  // namespace

AdjustResult AdjustMembers(const std::vector<AxisMember>& moving, const std::vector<AxisMember>& targets, const std::vector<AdjustRule>& rules) {
  AdjustResult r;
  for (const AdjustRule& rule : rules)
    if (!(rule.max_distance >= 0.0)) {
      r.error = "a rule has a negative or undefined maximum distance";
      return r;
    }
  for (const AxisMember& m : moving)
    if (!Finite(m.a) || !Finite(m.b) || !(Len(Sub(m.b, m.a)) > 0.0)) {
      r.error = "a moving member has a non-finite coordinate or no length";
      return r;
    }
  for (const AxisMember& t : targets)
    if (!Finite(t.a) || !Finite(t.b)) {
      r.error = "a target has a non-finite coordinate";
      return r;
    }
  r.adjusted = moving;
  r.ends.assign(moving.size(), {EndAdjustment(), EndAdjustment()});
  for (size_t mi = 0; mi < moving.size(); ++mi) {
    AxisMember& m = r.adjusted[mi];
    for (int e = 0; e < 2; ++e) {
      AV& end = e == 0 ? m.a : m.b;
      const AV& other = e == 0 ? m.b : m.a;
      EndAdjustment& adj = r.ends[mi][static_cast<size_t>(e)];
      // already on a target axis?
      for (size_t ti = 0; ti < targets.size(); ++ti)
        if (Len(Sub(ClosestOnSegment(end, targets[ti].a, targets[ti].b), end)) <= kTol) {
          adj.connected = true;
          adj.target = static_cast<int>(ti);
          break;
        }
      if (adj.connected) {
        ++r.connected_ends;
        continue;
      }
      const double len = Len(Sub(end, other));
      const AV u = Mul(Sub(end, other), 1.0 / len);   // pointing away from the other end
      for (size_t ri = 0; ri < rules.size() && !adj.connected; ++ri) {
        const AdjustRule& rule = rules[ri];
        double best = 0;
        int best_target = -1;
        AV best_point;
        for (size_t ti = 0; ti < targets.size(); ++ti) {
          const AV& q0 = targets[ti].a;
          const AV& q1 = targets[ti].b;
          double dist = 0;
          AV point;
          bool usable = false;
          if (rule.kind == AdjustKind::Stretch || rule.kind == AdjustKind::Cutback) {
            double t = 0;
            AV hit;
            if (LineMeetsSegment(end, u, q0, q1, t, hit)) {
              if (rule.kind == AdjustKind::Stretch && t > 0.0) {
                usable = true;
                dist = t;
              } else if (rule.kind == AdjustKind::Cutback && t < 0.0 && -t < len) {
                usable = true;
                dist = -t;
              }
              point = hit;
            }
          } else {
            point = ClosestOnSegment(end, q0, q1);
            dist = Len(Sub(point, end));
            usable = true;
          }
          if (!usable || dist > rule.max_distance) continue;
          if (best_target < 0 || dist < best) {
            best = dist;
            best_target = static_cast<int>(ti);
            best_point = point;
          }
        }
        if (best_target < 0) continue;
        if (rule.kind == AdjustKind::Offset) {
          const AV shift = Sub(best_point, end);
          m.a = Add(m.a, shift);
          m.b = Add(m.b, shift);
        } else {
          end = best_point;
        }
        adj.connected = true;
        adj.rule = static_cast<int>(ri);
        adj.target = best_target;
        adj.distance = best;
        ++r.connected_ends;
      }
    }
  }
  r.ok = true;
  return r;
}

}  // namespace dino8::kernel::sq27
