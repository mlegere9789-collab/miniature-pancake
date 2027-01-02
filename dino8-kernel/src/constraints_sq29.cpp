#include "dino8/kernel/constraints_sq29.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <stdexcept>

namespace dino8::kernel::cons29 {

namespace {

constexpr double kTiny = 1e-12;
constexpr double kMaxBlendAngle = 3.0;

Vec3 Add(const Vec3& a, const Vec3& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec3 Sub(const Vec3& a, const Vec3& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec3 Mul(const Vec3& a, double s) { return {a.x * s, a.y * s, a.z * s}; }
double Dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec3 Cross(const Vec3& a, const Vec3& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
double Len(const Vec3& a) { return std::sqrt(Dot(a, a)); }
Vec3 Unit(const Vec3& v) { return Mul(v, 1.0 / Len(v)); }

double Comp(const Vec3& v, int i) {
  switch (i) {
    case 0: return v.x;
    case 1: return v.y;
    case 2: return v.z;
  }
  throw std::logic_error("constraint: axis index out of range");
}
void SetComp(Vec3& v, int i, double value) {
  switch (i) {
    case 0: v.x = value; return;
    case 1: v.y = value; return;
    case 2: v.z = value; return;
  }
  throw std::logic_error("constraint: axis index out of range");
}

bool Finite(const Vec3& v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }
bool Finite(const Mat4& m) {
  for (double x : m.m)
    if (!std::isfinite(x)) return false;
  return true;
}
void CheckPose(const Pose& p) {
  if (!Finite(p.loc) || !Finite(p.euler) || !Finite(p.scale)) throw std::invalid_argument("constraint: pose has a non-finite number");
}
void CheckGate(const Gate& g) {
  if (!(g.influence >= 0.0 && g.influence <= 1.0)) throw std::invalid_argument("constraint: influence must be in [0, 1]");
}
void CheckAxis(int a, int count) {
  if (a < 0 || a >= count) throw std::invalid_argument("constraint: axis out of range");
}

// Column j of a row-major 3 x 3 matrix.
Vec3 Col(const Rot3& r, int j) { return {r.m.at(j), r.m.at(3 + j), r.m.at(6 + j)}; }
Rot3 FromCols(const Vec3& c0, const Vec3& c1, const Vec3& c2) {
  Rot3 r;
  const std::array<Vec3, 3> c{{c0, c1, c2}};
  for (int j = 0; j < 3; ++j) {
    r.m.at(j) = c.at(j).x;
    r.m.at(3 + j) = c.at(j).y;
    r.m.at(6 + j) = c.at(j).z;
  }
  return r;
}
Rot3 Mul3(const Rot3& a, const Rot3& b) {
  Rot3 r;
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j) r.m.at(3 * i + j) = a.m.at(3 * i) * b.m.at(j) + a.m.at(3 * i + 1) * b.m.at(3 + j) + a.m.at(3 * i + 2) * b.m.at(6 + j);
  return r;
}
Rot3 Transposed(const Rot3& a) { return FromCols({a.m.at(0), a.m.at(1), a.m.at(2)}, {a.m.at(3), a.m.at(4), a.m.at(5)}, {a.m.at(6), a.m.at(7), a.m.at(8)}); }

// Rotation by `angle` about the unit vector `axis` (Rodrigues).
Rot3 AxisAngle(const Vec3& axis, double angle) {
  const double c = std::cos(angle), s = std::sin(angle), t = 1.0 - c;
  Rot3 r;
  r.m.at(0) = t * axis.x * axis.x + c;
  r.m.at(1) = t * axis.x * axis.y - s * axis.z;
  r.m.at(2) = t * axis.x * axis.z + s * axis.y;
  r.m.at(3) = t * axis.x * axis.y + s * axis.z;
  r.m.at(4) = t * axis.y * axis.y + c;
  r.m.at(5) = t * axis.y * axis.z - s * axis.x;
  r.m.at(6) = t * axis.x * axis.z - s * axis.y;
  r.m.at(7) = t * axis.y * axis.z + s * axis.x;
  r.m.at(8) = t * axis.z * axis.z + c;
  return r;
}

// Shortest-arc blend from rotation a to rotation b: a * AxisAngle(axis, t * angle) where (axis, angle) is the rotation a^T b.
Rot3 BlendRot(const Rot3& a, const Rot3& b, double t) {
  if (t == 0.0) return a;
  if (t == 1.0) return b;
  const Rot3 rel = Mul3(Transposed(a), b);
  const double c = (rel.m.at(0) + rel.m.at(4) + rel.m.at(8) - 1.0) / 2.0;
  const Vec3 v = {(rel.m.at(7) - rel.m.at(5)) / 2.0, (rel.m.at(2) - rel.m.at(6)) / 2.0, (rel.m.at(3) - rel.m.at(1)) / 2.0};
  const double s = Len(v);
  const double angle = std::atan2(s, c);
  if (angle > kMaxBlendAngle) throw std::invalid_argument("constraint: orientations too far apart to blend");
  if (s == 0.0) return a;
  return Mul3(a, AxisAngle(Mul(v, 1.0 / s), t * angle));
}

Solved Blend(const Solved& owner, const Solved& full, const Gate& g) {
  if (!g.enabled) return owner;
  const double t = g.influence;
  Solved r;
  r.loc = Add(owner.loc, Mul(Sub(full.loc, owner.loc), t));
  r.scale = Add(owner.scale, Mul(Sub(full.scale, owner.scale), t));
  r.rot = BlendRot(owner.rot, full.rot, t);
  return r;
}

// Signed axis: index and sign.
int AxisIndex(int signed_axis) { return signed_axis < 3 ? signed_axis : signed_axis - 3; }
double AxisSign(int signed_axis) { return signed_axis < 3 ? 1.0 : -1.0; }

// A right-handed frame whose columns kt and ku are ct and cu (orthonormal); the third column follows from the right-hand rule.
Rot3 Frame(int kt, const Vec3& ct, int ku, const Vec3& cu) {
  const int kc = 3 - kt - ku;
  const int step = ku - kt;  // +1 or -2: (kt, ku, kc) is an even permutation of (0, 1, 2)
  const double parity = (step == 1 || step == -2) ? 1.0 : -1.0;
  std::array<Vec3, 3> col;
  col.at(kt) = ct;
  col.at(ku) = cu;
  col.at(kc) = Mul(Cross(ct, cu), parity);
  return FromCols(col.at(0), col.at(1), col.at(2));
}

Solved Raw(const Pose& pose) {
  Solved s;
  s.loc = pose.loc;
  s.rot = EulerToMatrix(pose.euler);
  s.scale = pose.scale;
  return s;
}

Solved WithRot(const Pose& owner, const Rot3& r) {
  Solved s = Raw(owner);
  s.rot = r;
  return s;
}

// The frame whose signed track axis points along `dir` (unit) and whose up axis lies in the plane of `dir` and world +Z, on the +Z side.
Rot3 TrackFrame(const Vec3& dir, int track, int up) {
  // The part of the reference direction perpendicular to dir, as (dir x ref) x dir: unlike ref - (ref . dir) dir it does not lose digits when dir is near ref.
  Vec3 b = Cross(Cross(dir, Vec3{0.0, 0.0, 1.0}), dir);
  if (Len(b) < kTiny) b = Cross(Cross(dir, Vec3{0.0, 1.0, 0.0}), dir);
  return Frame(AxisIndex(track), Mul(dir, AxisSign(track)), up, Unit(b));
}

Solved LimitCommon(const Pose& owner, const Limits& l, Vec3 Pose::*channel, const Gate& g) {
  CheckPose(owner);
  CheckGate(g);
  for (int i = 0; i < 3; ++i) {
    if (l.use_min.at(i) && l.use_max.at(i) && Comp(l.lo, i) > Comp(l.hi, i)) throw std::invalid_argument("constraint: lower limit above upper limit");
    if (!std::isfinite(Comp(l.lo, i)) || !std::isfinite(Comp(l.hi, i))) throw std::invalid_argument("constraint: limit is not finite");
  }
  Pose p = owner;
  Vec3& v = p.*channel;
  for (int i = 0; i < 3; ++i) {
    double x = Comp(v, i);
    if (l.use_max.at(i) && x > Comp(l.hi, i)) x = Comp(l.hi, i);
    if (l.use_min.at(i) && x < Comp(l.lo, i)) x = Comp(l.lo, i);
    SetComp(v, i, x);
  }
  return Blend(Raw(owner), Raw(p), g);
}

// T * R * S of a solved pose.
Mat4 MatrixOf(const Solved& s) {
  Mat4 m;
  const std::array<double, 3> sc{{s.scale.x, s.scale.y, s.scale.z}};
  const std::array<double, 3> t{{s.loc.x, s.loc.y, s.loc.z}};
  for (int i = 0; i < 3; ++i) {
    for (int j = 0; j < 3; ++j) m.m.at(4 * i + j) = s.rot.m.at(3 * i + j) * sc.at(j);
    m.m.at(4 * i + 3) = t.at(i);
  }
  return m;
}

// a * b * c, the top three rows (the bottom row stays 0 0 0 1: every matrix here is affine).
Mat4 Chain(const Mat4& a, const Mat4& b, const Mat4& c) {
  Mat4 r;
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 4; ++j) {
      double s = 0.0;
      for (int k = 0; k < 4; ++k)
        for (int l = 0; l < 4; ++l) s += a.m.at(4 * i + k) * b.m.at(4 * k + l) * c.m.at(4 * l + j);
      r.m.at(4 * i + j) = s;
    }
  return r;
}

}  // namespace

Rot3 EulerToMatrix(const Vec3& e) {
  const double ca = std::cos(e.x), sa = std::sin(e.x), cb = std::cos(e.y), sb = std::sin(e.y), cc = std::cos(e.z), sc = std::sin(e.z);
  Rot3 r;
  r.m.at(0) = cc * cb;
  r.m.at(1) = cc * sb * sa - sc * ca;
  r.m.at(2) = cc * sb * ca + sc * sa;
  r.m.at(3) = sc * cb;
  r.m.at(4) = sc * sb * sa + cc * ca;
  r.m.at(5) = sc * sb * ca - cc * sa;
  r.m.at(6) = -sb;
  r.m.at(7) = cb * sa;
  r.m.at(8) = cb * ca;
  return r;
}

Solved CopyLocation(const Pose& owner, const Pose& target, const CopyLocationOptions& o, const Gate& g) {
  CheckPose(owner);
  CheckPose(target);
  CheckGate(g);
  Pose p = owner;
  for (int i = 0; i < 3; ++i) {
    if (!o.use.at(i)) continue;
    double v = Comp(target.loc, i);
    if (o.invert.at(i)) v = -v;
    if (o.offset) v += Comp(owner.loc, i);
    SetComp(p.loc, i, v);
  }
  return Blend(Raw(owner), Raw(p), g);
}

Solved CopyRotation(const Pose& owner, const Pose& target, const CopyRotationOptions& o, const Gate& g) {
  CheckPose(owner);
  CheckPose(target);
  CheckGate(g);
  if (o.mode != 0 && o.mode != 1) throw std::invalid_argument("copy rotation: mode must be 0 or 1");
  Pose p = owner;
  for (int i = 0; i < 3; ++i) {
    if (!o.use.at(i)) continue;
    double v = Comp(target.euler, i);
    if (o.invert.at(i)) v = -v;
    if (o.mode == 1) v += Comp(owner.euler, i);
    SetComp(p.euler, i, v);
  }
  return Blend(Raw(owner), Raw(p), g);
}

Solved CopyScale(const Pose& owner, const Pose& target, const CopyScaleOptions& o, const Gate& g) {
  CheckPose(owner);
  CheckPose(target);
  CheckGate(g);
  if (!std::isfinite(o.power)) throw std::invalid_argument("copy scale: power is not finite");
  Pose p = owner;
  for (int i = 0; i < 3; ++i) {
    if (!o.use.at(i)) continue;
    const double t = Comp(target.scale, i);
    if (!(t > 0.0)) throw std::invalid_argument("copy scale: the target scale must be positive");
    double v = std::pow(t, o.power);
    if (o.multiply) v *= Comp(owner.scale, i);
    SetComp(p.scale, i, v);
  }
  return Blend(Raw(owner), Raw(p), g);
}

Solved CopyTransforms(const Pose& owner, const Pose& target, const Gate& g) {
  CheckPose(owner);
  CheckPose(target);
  CheckGate(g);
  return Blend(Raw(owner), Raw(target), g);
}

Solved LimitLocation(const Pose& owner, const Limits& l, const Gate& g) { return LimitCommon(owner, l, &Pose::loc, g); }
Solved LimitRotation(const Pose& owner, const Limits& l, const Gate& g) { return LimitCommon(owner, l, &Pose::euler, g); }
Solved LimitScale(const Pose& owner, const Limits& l, const Gate& g) { return LimitCommon(owner, l, &Pose::scale, g); }

Solved LimitDistance(const Pose& owner, const Pose& target, const LimitDistanceOptions& o, const Gate& g) {
  CheckPose(owner);
  CheckPose(target);
  CheckGate(g);
  if (!(o.distance >= 0.0) || !std::isfinite(o.distance)) throw std::invalid_argument("limit distance: distance must be finite and not negative");
  if (o.mode < 0 || o.mode > 2) throw std::invalid_argument("limit distance: mode must be 0, 1 or 2");
  Pose p = owner;
  const Vec3 d = Sub(owner.loc, target.loc);
  const double dist = Len(d);
  if (dist >= kTiny) {
    const bool move = o.mode == 0 ? dist > o.distance : (o.mode == 1 ? dist < o.distance : dist != o.distance);
    if (move) p.loc = Add(owner.loc, Mul(d, o.distance / dist - 1.0));  // target + d * D / dist, written so that dist == D moves nothing
  }
  return Blend(Raw(owner), Raw(p), g);
}

Solved TrackTo(const Pose& owner, const Pose& target, const TrackToOptions& o, const Gate& g) {
  CheckPose(owner);
  CheckPose(target);
  CheckGate(g);
  CheckAxis(o.track, 6);
  CheckAxis(o.up, 3);
  if (AxisIndex(o.track) == o.up) throw std::invalid_argument("track to: track and up axes must differ");
  const Vec3 d = Sub(target.loc, owner.loc);
  if (Len(d) < kTiny) return Blend(Raw(owner), Raw(owner), g);
  return Blend(Raw(owner), WithRot(owner, TrackFrame(Unit(d), o.track, o.up)), g);
}

Solved DampedTrack(const Pose& owner, const Pose& target, int track, const Gate& g) {
  CheckPose(owner);
  CheckPose(target);
  CheckGate(g);
  CheckAxis(track, 6);
  const Vec3 d = Sub(target.loc, owner.loc);
  const Solved own = Raw(owner);
  if (Len(d) < kTiny) return Blend(own, own, g);
  const Vec3 a = Unit(d);
  const Vec3 a0 = Mul(Col(own.rot, AxisIndex(track)), AxisSign(track));
  const Vec3 axis = Cross(a0, a);
  const double s = Len(axis);
  if (s < kTiny) return Blend(own, own, g);
  const Rot3 turn = AxisAngle(Mul(axis, 1.0 / s), std::atan2(s, Dot(a0, a)));
  return Blend(own, WithRot(owner, Mul3(turn, own.rot)), g);
}

Solved LockedTrack(const Pose& owner, const Pose& target, const LockedTrackOptions& o, const Gate& g) {
  CheckPose(owner);
  CheckPose(target);
  CheckGate(g);
  CheckAxis(o.track, 6);
  CheckAxis(o.lock, 3);
  if (AxisIndex(o.track) == o.lock) throw std::invalid_argument("locked track: track and lock axes must differ");
  const Vec3 d = Sub(target.loc, owner.loc);
  const Solved own = Raw(owner);
  if (Len(d) < kTiny) return Blend(own, own, g);
  const Vec3 l = Col(own.rot, o.lock);
  const Vec3 p = Cross(Cross(l, Unit(d)), l);  // the part of the direction perpendicular to the lock axis
  if (Len(p) < kTiny) return Blend(own, own, g);
  return Blend(own, WithRot(owner, Frame(AxisIndex(o.track), Mul(Unit(p), AxisSign(o.track)), o.lock, l)), g);
}

Solved Floor(const Pose& owner, const Pose& target, const FloorOptions& o, const Gate& g) {
  CheckPose(owner);
  CheckPose(target);
  CheckGate(g);
  CheckAxis(o.axis, 6);
  if (!std::isfinite(o.offset)) throw std::invalid_argument("floor: offset is not finite");
  const Vec3 n = Mul(Col(EulerToMatrix(target.euler), AxisIndex(o.axis)), AxisSign(o.axis));
  const double h = Dot(Sub(owner.loc, target.loc), n);
  Pose p = owner;
  if (h < o.offset) p.loc = Add(owner.loc, Mul(n, o.offset - h));
  return Blend(Raw(owner), Raw(p), g);
}

Solved StretchTo(const Pose& owner, const Pose& target, const StretchToOptions& o, const Gate& g) {
  CheckPose(owner);
  CheckPose(target);
  CheckGate(g);
  if (!(o.rest_length > 0.0) || !std::isfinite(o.rest_length)) throw std::invalid_argument("stretch to: rest length must be positive");
  if (o.volume < 0 || o.volume > 3) throw std::invalid_argument("stretch to: volume mode must be 0..3");
  const Vec3 d = Sub(target.loc, owner.loc);
  const double dist = Len(d);
  const Solved own = Raw(owner);
  if (dist < kTiny) return Blend(own, own, g);
  const double f = dist / o.rest_length;
  Solved full = WithRot(owner, TrackFrame(Mul(d, 1.0 / dist), 1, 2));
  full.scale.y = owner.scale.y * f;
  if (o.volume == 1) {
    full.scale.x = owner.scale.x / std::sqrt(f);
    full.scale.z = owner.scale.z / std::sqrt(f);
  } else if (o.volume == 2) {
    full.scale.x = owner.scale.x / f;
  } else if (o.volume == 3) {
    full.scale.z = owner.scale.z / f;
  }
  return Blend(own, full, g);
}

Solved MaintainVolume(const Pose& owner, const MaintainVolumeOptions& o, const Gate& g) {
  CheckPose(owner);
  CheckGate(g);
  CheckAxis(o.free_axis, 3);
  if (!(o.volume > 0.0) || !std::isfinite(o.volume)) throw std::invalid_argument("maintain volume: volume must be positive");
  const double product = owner.scale.x * owner.scale.y * owner.scale.z;
  Pose p = owner;
  if (product > 0.0) {
    const double k = std::sqrt(o.volume / product);
    for (int i = 0; i < 3; ++i)
      if (i != o.free_axis) SetComp(p.scale, i, Comp(owner.scale, i) * k);
  }
  return Blend(Raw(owner), Raw(p), g);
}

Mat4 SetInverse(const Mat4& w) {
  if (!Finite(w)) throw std::invalid_argument("set inverse: matrix has a non-finite number");
  const std::array<double, 16>& m = w.m;
  const double det = m.at(0) * (m.at(5) * m.at(10) - m.at(6) * m.at(9)) - m.at(1) * (m.at(4) * m.at(10) - m.at(6) * m.at(8)) +
                     m.at(2) * (m.at(4) * m.at(9) - m.at(5) * m.at(8));
  if (!(std::fabs(det) > kTiny)) throw std::invalid_argument("set inverse: matrix is singular");
  std::array<double, 9> a;
  a.at(0) = (m.at(5) * m.at(10) - m.at(6) * m.at(9)) / det;
  a.at(1) = (m.at(2) * m.at(9) - m.at(1) * m.at(10)) / det;
  a.at(2) = (m.at(1) * m.at(6) - m.at(2) * m.at(5)) / det;
  a.at(3) = (m.at(6) * m.at(8) - m.at(4) * m.at(10)) / det;
  a.at(4) = (m.at(0) * m.at(10) - m.at(2) * m.at(8)) / det;
  a.at(5) = (m.at(2) * m.at(4) - m.at(0) * m.at(6)) / det;
  a.at(6) = (m.at(4) * m.at(9) - m.at(5) * m.at(8)) / det;
  a.at(7) = (m.at(1) * m.at(8) - m.at(0) * m.at(9)) / det;
  a.at(8) = (m.at(0) * m.at(5) - m.at(1) * m.at(4)) / det;
  Mat4 r;
  const std::array<double, 3> t{{m.at(3), m.at(7), m.at(11)}};
  for (int i = 0; i < 3; ++i) {
    for (int j = 0; j < 3; ++j) r.m.at(4 * i + j) = a.at(3 * i + j);
    r.m.at(4 * i + 3) = -(a.at(3 * i) * t.at(0) + a.at(3 * i + 1) * t.at(1) + a.at(3 * i + 2) * t.at(2));
  }
  return r;
}

Solved ChildOf(const Pose& owner, const Mat4& target_world, const Mat4& stored_inverse, const Gate& g) {
  CheckPose(owner);
  CheckGate(g);
  if (!Finite(target_world) || !Finite(stored_inverse)) throw std::invalid_argument("child of: matrix has a non-finite number");
  const Mat4 w = Chain(target_world, stored_inverse, MatrixOf(Raw(owner)));
  std::array<Vec3, 3> c;
  for (int j = 0; j < 3; ++j) c.at(j) = {w.m.at(j), w.m.at(4 + j), w.m.at(8 + j)};
  const std::array<double, 3> len{{Len(c.at(0)), Len(c.at(1)), Len(c.at(2))}};
  for (int j = 0; j < 3; ++j)
    if (!(len.at(j) > kTiny)) throw std::invalid_argument("child of: result has a collapsed axis");
  const std::array<Vec3, 3> u{{Mul(c.at(0), 1.0 / len.at(0)), Mul(c.at(1), 1.0 / len.at(1)), Mul(c.at(2), 1.0 / len.at(2))}};
  if (std::fabs(Dot(u.at(0), u.at(1))) > kTiny || std::fabs(Dot(u.at(0), u.at(2))) > kTiny || std::fabs(Dot(u.at(1), u.at(2))) > kTiny)
    throw std::invalid_argument("child of: result is sheared");
  if (!(Dot(Cross(u.at(0), u.at(1)), u.at(2)) > 0.0)) throw std::invalid_argument("child of: result is a mirror");
  Solved full;
  full.loc = {w.m.at(3), w.m.at(7), w.m.at(11)};
  full.rot = FromCols(u.at(0), u.at(1), u.at(2));
  full.scale = {len.at(0), len.at(1), len.at(2)};
  return Blend(Raw(owner), full, g);
}

Solved Transformation(const Pose& owner, const Pose& target, const TransformationOptions& o, const Gate& g) {
  CheckPose(owner);
  CheckPose(target);
  CheckGate(g);
  CheckAxis(o.source, 3);
  CheckAxis(o.dest, 3);
  if (o.mode != 0 && o.mode != 1) throw std::invalid_argument("transformation: mode must be 0 or 1");
  const Vec3& src = o.source == 0 ? target.loc : (o.source == 1 ? target.euler : target.scale);
  Pose p = owner;
  Vec3& dst = o.dest == 0 ? p.loc : (o.dest == 1 ? p.euler : p.scale);
  for (int i = 0; i < 3; ++i) {
    CheckAxis(o.from_axis.at(i), 3);
    if (!(o.from_lo.at(i) <= o.from_hi.at(i))) throw std::invalid_argument("transformation: source range is reversed");
    if (!std::isfinite(o.to_lo.at(i)) || !std::isfinite(o.to_hi.at(i))) throw std::invalid_argument("transformation: destination range is not finite");
    if (!o.map.at(i)) continue;
    double v = Comp(src, o.from_axis.at(i));
    if (v < o.from_lo.at(i)) v = o.from_lo.at(i);
    if (v > o.from_hi.at(i)) v = o.from_hi.at(i);
    double out = o.to_lo.at(i);
    if (o.from_hi.at(i) > o.from_lo.at(i)) out += (v - o.from_lo.at(i)) / (o.from_hi.at(i) - o.from_lo.at(i)) * (o.to_hi.at(i) - o.to_lo.at(i));
    if (o.mode == 1) out += Comp(dst, i);
    SetComp(dst, i, out);
  }
  return Blend(Raw(owner), Raw(p), g);
}

Solved ClampTo(const Pose& owner, const std::vector<Vec3>& polyline, const ClampToOptions& o, const Gate& g) {
  CheckPose(owner);
  CheckGate(g);
  CheckAxis(o.axis, 3);
  if (polyline.size() < 2) throw std::invalid_argument("clamp to: the polyline needs at least two points");
  for (const Vec3& q : polyline)
    if (!Finite(q)) throw std::invalid_argument("clamp to: polyline has a non-finite number");
  double lo = Comp(polyline.at(0), o.axis), hi = lo, total = 0.0;
  for (std::size_t i = 1; i < polyline.size(); ++i) {
    const double c = Comp(polyline.at(i), o.axis);
    if (c < lo) lo = c;
    if (c > hi) hi = c;
    total += Len(Sub(polyline.at(i), polyline.at(i - 1)));
  }
  double t = 0.0;
  if (hi > lo) {
    t = (Comp(owner.loc, o.axis) - lo) / (hi - lo);
    if (o.cyclic) t -= std::floor(t);
    else if (t < 0.0) t = 0.0;
  }
  // The segment holding arc length t * total (the last one for anything beyond the end) and the fraction along it.
  double want = t * total;
  std::size_t i = 1;
  while (i + 1 < polyline.size() && want > Len(Sub(polyline.at(i), polyline.at(i - 1)))) {
    want -= Len(Sub(polyline.at(i), polyline.at(i - 1)));
    ++i;
  }
  const Vec3 from = polyline.at(i - 1);
  const double seg = Len(Sub(polyline.at(i), from));
  double f = seg > 0.0 ? want / seg : 0.0;
  if (f > 1.0) f = 1.0;
  Pose p = owner;
  p.loc = Add(Mul(from, 1.0 - f), Mul(polyline.at(i), f));
  return Blend(Raw(owner), Raw(p), g);
}

}  // namespace dino8::kernel::cons29
