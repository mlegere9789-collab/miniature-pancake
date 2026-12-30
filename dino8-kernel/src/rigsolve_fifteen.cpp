#include "dino8/kernel/rigsolve_fifteen.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <vector>

namespace dino8::kernel::rigsolvefifteen {

namespace {

[[noreturn]] void Refuse(const char* why) { throw std::invalid_argument(why); }

bool Finite3(const V3& v) { return std::isfinite(v[0]) && std::isfinite(v[1]) && std::isfinite(v[2]); }
double Dot(const V3& a, const V3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
V3 Sub(const V3& a, const V3& b) { return V3{{a[0] - b[0], a[1] - b[1], a[2] - b[2]}}; }
V3 Add(const V3& a, const V3& b) { return V3{{a[0] + b[0], a[1] + b[1], a[2] + b[2]}}; }
V3 Mul(const V3& a, double s) { return V3{{a[0] * s, a[1] * s, a[2] * s}}; }
V3 Cross(const V3& a, const V3& b) { return V3{{a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}}; }
double Norm(const V3& a) { return std::sqrt(Dot(a, a)); }

}  // namespace

IkResult SolveTwoBoneIk(const V3& root, double l1, double l2, const V3& target, const V3& pole, double pole_angle) {
  if (!std::isfinite(l1) || !std::isfinite(l2) || !std::isfinite(pole_angle)) Refuse("input not finite");
  if (!(l1 > 0.0) || !(l2 > 0.0)) Refuse("bone length not positive");
  const V3 to = Sub(target, root);
  const double dist = Norm(to);  // not a number or infinite when the root or the target is not finite
  if (!(dist >= 1e-9) || !std::isfinite(dist)) Refuse("target on the root or not finite");
  const V3 dir = Mul(to, 1.0 / dist);
  const V3 up = Sub(pole, root);
  const V3 side = Sub(up, Mul(dir, Dot(up, dir)));
  const double side_len = Norm(side);  // not a number or infinite when the pole is not finite
  if (!(side_len >= 1e-9) || !std::isfinite(side_len)) Refuse("pole on the root-target line or not finite");
  const V3 u0 = Mul(side, 1.0 / side_len);
  const V3 u = Add(Mul(u0, std::cos(pole_angle)), Mul(Cross(dir, u0), std::sin(pole_angle)));
  IkResult r;
  const double lo = std::fabs(l1 - l2), hi = l1 + l2;
  r.reached = dist >= lo && dist <= hi;
  const double d = std::min(std::max(dist, lo), hi);
  double a = l1;  // fully extended: the middle joint is on the line at the first bone's length
  double h = 0.0;
  if (d < hi) {
    if (d <= lo) {
      a = std::copysign(l1, l1 - l2);  // fully folded: on the line, behind the root when the second bone is longer
    } else {
      a = (d * d + l1 * l1 - l2 * l2) / (2.0 * d);
      h = std::sqrt(std::max(0.0, l1 * l1 - a * a));
    }
  }
  r.mid = Add(Add(root, Mul(dir, a)), Mul(u, h));
  r.end = Add(root, Mul(dir, d));
  return r;
}

std::vector<int> IkChain(const std::vector<int>& parents, int tip, int length) {
  const int n = static_cast<int>(parents.size());
  if (tip < 0 || tip >= n) Refuse("tip out of range");
  if (length < 0) Refuse("negative chain length");
  for (int i = 0; i < n; ++i) {
    if (parents[static_cast<std::size_t>(i)] < -1 || parents[static_cast<std::size_t>(i)] >= i) Refuse("parent must come before its child");
  }
  std::vector<int> out;
  int cur = tip;
  while (cur >= 0 && (length == 0 || static_cast<int>(out.size()) < length)) {
    out.push_back(cur);
    cur = parents[static_cast<std::size_t>(cur)];
  }
  std::reverse(out.begin(), out.end());
  return out;
}

namespace {

std::array<double, 9> QuatMatrix(const Quat& q0) {
  const double n = std::sqrt(q0.at(0) * q0.at(0) + q0.at(1) * q0.at(1) + q0.at(2) * q0.at(2) + q0.at(3) * q0.at(3));
  if (!std::isfinite(n) || !(n > 0.0)) Refuse("rotation unusable");
  const double w = q0.at(0) / n, x = q0.at(1) / n, y = q0.at(2) / n, z = q0.at(3) / n;
  return {{1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w), 2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w),
           2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)}};
}
std::array<double, 9> MatMul(const std::array<double, 9>& a, const std::array<double, 9>& b) {
  std::array<double, 9> r{};
  for (std::size_t i = 0; i < 3; ++i) {
    for (std::size_t j = 0; j < 3; ++j) r.at(3 * i + j) = a.at(3 * i) * b.at(j) + a.at(3 * i + 1) * b.at(3 + j) + a.at(3 * i + 2) * b.at(6 + j);
  }
  return r;
}
V3 MatVec(const std::array<double, 9>& m, const V3& v) {
  return V3{{m.at(0) * v.at(0) + m.at(1) * v.at(1) + m.at(2) * v.at(2), m.at(3) * v.at(0) + m.at(4) * v.at(1) + m.at(5) * v.at(2), m.at(6) * v.at(0) + m.at(7) * v.at(1) + m.at(8) * v.at(2)}};
}

}  // namespace

std::vector<ChainWorld> EvaluateChain(const std::vector<ChainBone>& bones) {
  std::vector<ChainWorld> out;
  std::vector<std::array<double, 9>> rot;
  for (std::size_t i = 0; i < bones.size(); ++i) {
    const ChainBone& b = bones[i];
    if (b.parent < -1 || b.parent >= static_cast<int>(i)) Refuse("parent must come before its child");
    if (!Finite3(b.offset) || !std::isfinite(b.length) || !std::isfinite(b.scale)) Refuse("bone not finite");
    const std::array<double, 9> local = QuatMatrix(b.rot);
    ChainWorld w;
    std::array<double, 9> r = local;
    if (b.parent < 0) {
      w.head = b.offset;
      w.scale = b.scale;
    } else {
      const std::size_t p = static_cast<std::size_t>(b.parent);
      w.head = Add(out[p].head, MatVec(rot[p], Mul(b.offset, out[p].scale)));
      if (b.inherit_rotation) r = MatMul(rot[p], local);
      w.scale = b.inherit_scale ? out[p].scale * b.scale : b.scale;
    }
    w.tail = Add(w.head, MatVec(r, V3{{0, b.length * w.scale, 0}}));
    w.x_axis = MatVec(r, V3{{1, 0, 0}});
    rot.push_back(r);
    out.push_back(w);
  }
  return out;
}

std::vector<V3> BendyBonePoints(const V3& head, const V3& tail, const V3& handle_out, const V3& handle_in, double ease_out, double ease_in, int segments) {
  if (!Finite3(head) || !Finite3(tail) || !Finite3(handle_out) || !Finite3(handle_in) || !std::isfinite(ease_out) || !std::isfinite(ease_in)) Refuse("input not finite");
  if (ease_out < 0.0 || ease_in < 0.0) Refuse("negative ease");
  if (segments < 1 || segments > 32) Refuse("segment count outside 1 to 32");
  const V3 p1 = Add(head, Mul(handle_out, ease_out));
  const V3 p2 = Add(tail, Mul(handle_in, ease_in));
  std::vector<V3> pts;
  for (int i = 0; i <= segments; ++i) {
    const double t = static_cast<double>(i) / static_cast<double>(segments);
    const double s = 1.0 - t;
    const double b0 = s * s * s, b1 = 3.0 * s * s * t, b2 = 3.0 * s * t * t, b3 = t * t * t;
    V3 p{};
    for (std::size_t k = 0; k < 3; ++k) p[k] = b0 * head[k] + b1 * p1[k] + b2 * p2[k] + b3 * tail[k];
    pts.push_back(p);
  }
  return pts;
}

double EnvelopeWeight(const Envelope& e, const V3& point) {
  if (!Finite3(e.head) || !Finite3(e.tail) || !Finite3(point)) Refuse("input not finite");
  if (!(e.head_radius >= 0.0) || !(e.tail_radius >= 0.0) || !(e.falloff >= 0.0) || !std::isfinite(e.head_radius) || !std::isfinite(e.tail_radius) || !std::isfinite(e.falloff))
    Refuse("radius or falloff negative or not finite");
  const V3 axis = Sub(e.tail, e.head);
  const double len2 = Dot(axis, axis);
  double t = 0.0;
  if (len2 > 0.0) t = std::min(1.0, std::max(0.0, Dot(Sub(point, e.head), axis) / len2));
  const double radius = e.head_radius + (e.tail_radius - e.head_radius) * t;
  const double dist = Norm(Sub(point, Add(e.head, Mul(axis, t))));
  if (dist <= radius) return 1.0;
  if (dist >= radius + e.falloff) return 0.0;
  const double s = (dist - radius) / e.falloff;
  return 1.0 - s * s * (3.0 - 2.0 * s);
}

namespace {
double ScaleFactor(double f) {
  if (!std::isfinite(f) || f < 0.0) Refuse("factor negative or not finite");
  return f;
}
}  // namespace

Envelope ScaleEnvelopeRadii(const Envelope& e, double factor) {
  const double f = ScaleFactor(factor);
  Envelope out = e;
  out.head_radius = e.head_radius * f;
  out.tail_radius = e.tail_radius * f;
  return out;
}

Envelope ScaleEnvelopeFalloff(const Envelope& e, double factor) {
  Envelope out = e;
  out.falloff = e.falloff * ScaleFactor(factor);
  return out;
}

V3 SkinPoint(const V3& point, const std::vector<SkinBone>& bones, const std::vector<double>& weights) {
  if (!Finite3(point)) Refuse("point not finite");
  if (bones.size() != weights.size()) Refuse("weight count differs from bone count");
  double total = 0.0;
  V3 acc{{0, 0, 0}};
  for (std::size_t i = 0; i < bones.size(); ++i) {
    if (!std::isfinite(weights[i]) || weights[i] < 0.0) Refuse("weight negative or not finite");
    if (!bones[i].deform) continue;
    const std::array<double, 12>& m = bones[i].matrix;
    for (double v : m) {
      if (!std::isfinite(v)) Refuse("matrix not finite");
    }
    const V3 moved{{m.at(0) * point.at(0) + m.at(1) * point.at(1) + m.at(2) * point.at(2) + m.at(3), m.at(4) * point.at(0) + m.at(5) * point.at(1) + m.at(6) * point.at(2) + m.at(7),
                    m.at(8) * point.at(0) + m.at(9) * point.at(1) + m.at(10) * point.at(2) + m.at(11)}};
    acc = Add(acc, Mul(moved, weights[i]));
    total += weights[i];
  }
  if (!(total > 0.0)) return point;
  return Mul(acc, 1.0 / total);
}

std::vector<int> MaskedVertices(const VertexGroupSet& set, const std::vector<int>& selected_groups) {
  for (int g : selected_groups) {
    if (g < 0 || g >= set.GroupCount()) Refuse("group out of range");
  }
  std::vector<int> out;
  for (int v = 0; v < set.VertexCount(); ++v) {
    for (int g : selected_groups) {
      float w = 0.0f;
      if (set.Weight(v, g, w) && w > 0.0f) {
        out.push_back(v);
        break;
      }
    }
  }
  return out;
}

}  // namespace dino8::kernel::rigsolvefifteen
