#include "dino8/kernel/constraints_sq29.h"

#include <cmath>
#include <stdexcept>

namespace dino8::kernel::cons29 {

namespace {

struct Quat {
  double w, x, y, z;
};

constexpr double kTiny = 1e-12;

Vec3 Add(const Vec3& a, const Vec3& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec3 Sub(const Vec3& a, const Vec3& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec3 Mul(const Vec3& a, double s) { return {a.x * s, a.y * s, a.z * s}; }
double Dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec3 Cross(const Vec3& a, const Vec3& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
double Len(const Vec3& a) { return std::sqrt(Dot(a, a)); }

double Comp(const Vec3& v, int i) { return i == 0 ? v.x : (i == 1 ? v.y : v.z); }
void SetComp(Vec3& v, int i, double value) {
  if (i == 0) v.x = value;
  else if (i == 1) v.y = value;
  else v.z = value;
}

bool Finite(const Vec3& v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }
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
Vec3 Col(const Rot3& r, int j) { return {r.m[j], r.m[3 + j], r.m[6 + j]}; }
Rot3 FromCols(const Vec3& c0, const Vec3& c1, const Vec3& c2) {
  Rot3 r;
  const Vec3 c[3] = {c0, c1, c2};
  for (int j = 0; j < 3; ++j) {
    r.m[j] = c[j].x;
    r.m[3 + j] = c[j].y;
    r.m[6 + j] = c[j].z;
  }
  return r;
}
Vec3 Apply(const Rot3& r, const Vec3& v) {
  return {r.m[0] * v.x + r.m[1] * v.y + r.m[2] * v.z, r.m[3] * v.x + r.m[4] * v.y + r.m[5] * v.z, r.m[6] * v.x + r.m[7] * v.y + r.m[8] * v.z};
}
Rot3 Mul3(const Rot3& a, const Rot3& b) {
  Rot3 r;
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j) r.m[3 * i + j] = a.m[3 * i] * b.m[j] + a.m[3 * i + 1] * b.m[3 + j] + a.m[3 * i + 2] * b.m[6 + j];
  return r;
}

Quat QuatFromRot(const Rot3& r) {
  const double* m = r.m;
  const double tr = m[0] + m[4] + m[8];
  Quat q;
  if (tr > 0.0) {
    const double s = std::sqrt(tr + 1.0) * 2.0;
    q = {0.25 * s, (m[7] - m[5]) / s, (m[2] - m[6]) / s, (m[3] - m[1]) / s};
  } else if (m[0] > m[4] && m[0] > m[8]) {
    const double s = std::sqrt(1.0 + m[0] - m[4] - m[8]) * 2.0;
    q = {(m[7] - m[5]) / s, 0.25 * s, (m[1] + m[3]) / s, (m[2] + m[6]) / s};
  } else if (m[4] > m[8]) {
    const double s = std::sqrt(1.0 + m[4] - m[0] - m[8]) * 2.0;
    q = {(m[2] - m[6]) / s, (m[1] + m[3]) / s, 0.25 * s, (m[5] + m[7]) / s};
  } else {
    const double s = std::sqrt(1.0 + m[8] - m[0] - m[4]) * 2.0;
    q = {(m[3] - m[1]) / s, (m[2] + m[6]) / s, (m[5] + m[7]) / s, 0.25 * s};
  }
  return q;
}

// Matrix of a unit quaternion.
Rot3 RotFromQuat(const Quat& q) {
  const double w = q.w, x = q.x, y = q.y, z = q.z;
  Rot3 r;
  r.m[0] = 1.0 - 2.0 * (y * y + z * z);
  r.m[1] = 2.0 * (x * y - z * w);
  r.m[2] = 2.0 * (x * z + y * w);
  r.m[3] = 2.0 * (x * y + z * w);
  r.m[4] = 1.0 - 2.0 * (x * x + z * z);
  r.m[5] = 2.0 * (y * z - x * w);
  r.m[6] = 2.0 * (x * z - y * w);
  r.m[7] = 2.0 * (y * z + x * w);
  r.m[8] = 1.0 - 2.0 * (x * x + y * y);
  return r;
}

Quat QMul(const Quat& a, const Quat& b) {
  return {a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z, a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
          a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x, a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w};
}

// Rotation by `angle` about the unit vector `axis` (Rodrigues).
Rot3 AxisAngle(const Vec3& axis, double angle) {
  const double c = std::cos(angle), s = std::sin(angle), t = 1.0 - c;
  Rot3 r;
  r.m[0] = t * axis.x * axis.x + c;
  r.m[1] = t * axis.x * axis.y - s * axis.z;
  r.m[2] = t * axis.x * axis.z + s * axis.y;
  r.m[3] = t * axis.x * axis.y + s * axis.z;
  r.m[4] = t * axis.y * axis.y + c;
  r.m[5] = t * axis.y * axis.z - s * axis.x;
  r.m[6] = t * axis.x * axis.z - s * axis.y;
  r.m[7] = t * axis.y * axis.z + s * axis.x;
  r.m[8] = t * axis.z * axis.z + c;
  return r;
}

// Shortest-arc blend from rotation a to rotation b: a * exp(t * log(a^-1 b)) on quaternions.
Rot3 BlendRot(const Rot3& a, const Rot3& b, double t) {
  const Quat qa = QuatFromRot(a);
  const Quat qb = QuatFromRot(b);
  const Quat ca = {qa.w, -qa.x, -qa.y, -qa.z};
  Quat rel = QMul(ca, qb);
  if (rel.w < 0.0) rel = {-rel.w, -rel.x, -rel.y, -rel.z};
  const double s = std::sqrt(rel.x * rel.x + rel.y * rel.y + rel.z * rel.z);
  if (s == 0.0) return a;
  const double half = std::atan2(s, rel.w);
  const double k = std::sin(t * half) / s;
  const Quat step = {std::cos(t * half), rel.x * k, rel.y * k, rel.z * k};
  return RotFromQuat(QMul(qa, step));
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
int AxisIndex(int signed_axis) { return signed_axis % 3; }
double AxisSign(int signed_axis) { return signed_axis < 3 ? 1.0 : -1.0; }

// A right-handed frame whose columns kt and ku are ct and cu (orthonormal); the third column follows from the right-hand rule.
Rot3 Frame(int kt, const Vec3& ct, int ku, const Vec3& cu) {
  const int kc = 3 - kt - ku;
  const double parity = ((ku - kt + 3) % 3 == 1) ? 1.0 : -1.0;
  const Vec3 cc = Mul(Cross(ct, cu), parity);
  Vec3 col[3];
  col[kt] = ct;
  col[ku] = cu;
  col[kc] = cc;
  return FromCols(col[0], col[1], col[2]);
}

Vec3 Unit(const Vec3& v) { return Mul(v, 1.0 / Len(v)); }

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

Solved LimitCommon(const Pose& owner, const Limits& l, int channel, const Gate& g) {
  CheckPose(owner);
  CheckGate(g);
  for (int i = 0; i < 3; ++i) {
    if (l.use_min[i] && l.use_max[i] && Comp(l.lo, i) > Comp(l.hi, i)) throw std::invalid_argument("constraint: lower limit above upper limit");
    if (!std::isfinite(Comp(l.lo, i)) || !std::isfinite(Comp(l.hi, i))) throw std::invalid_argument("constraint: limit is not finite");
  }
  Pose p = owner;
  Vec3& v = channel == 0 ? p.loc : (channel == 1 ? p.euler : p.scale);
  for (int i = 0; i < 3; ++i) {
    double x = Comp(v, i);
    if (l.use_max[i] && x > Comp(l.hi, i)) x = Comp(l.hi, i);
    if (l.use_min[i] && x < Comp(l.lo, i)) x = Comp(l.lo, i);
    SetComp(v, i, x);
  }
  return Blend(Raw(owner), Raw(p), g);
}

}  // namespace

Rot3 EulerToMatrix(const Vec3& e) {
  const double ca = std::cos(e.x), sa = std::sin(e.x), cb = std::cos(e.y), sb = std::sin(e.y), cc = std::cos(e.z), sc = std::sin(e.z);
  Rot3 r;
  r.m[0] = cc * cb;
  r.m[1] = cc * sb * sa - sc * ca;
  r.m[2] = cc * sb * ca + sc * sa;
  r.m[3] = sc * cb;
  r.m[4] = sc * sb * sa + cc * ca;
  r.m[5] = sc * sb * ca - cc * sa;
  r.m[6] = -sb;
  r.m[7] = cb * sa;
  r.m[8] = cb * ca;
  return r;
}

Solved Unconstrained(const Pose& pose) {
  CheckPose(pose);
  return Raw(pose);
}

Mat4 PoseToMatrix(const Pose& pose) {
  CheckPose(pose);
  const Solved s = Raw(pose);
  Mat4 m;
  const double sc[3] = {s.scale.x, s.scale.y, s.scale.z};
  const double t[3] = {s.loc.x, s.loc.y, s.loc.z};
  for (int i = 0; i < 3; ++i) {
    for (int j = 0; j < 3; ++j) m.m[4 * i + j] = s.rot.m[3 * i + j] * sc[j];
    m.m[4 * i + 3] = t[i];
  }
  return m;
}

Solved CopyLocation(const Pose& owner, const Pose& target, const CopyLocationOptions& o, const Gate& g) {
  CheckPose(owner);
  CheckPose(target);
  CheckGate(g);
  Pose p = owner;
  for (int i = 0; i < 3; ++i) {
    if (!o.use[i]) continue;
    double v = Comp(target.loc, i);
    if (o.invert[i]) v = -v;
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
    if (!o.use[i]) continue;
    double v = Comp(target.euler, i);
    if (o.invert[i]) v = -v;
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
    if (!o.use[i]) continue;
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

Solved LimitLocation(const Pose& owner, const Limits& l, const Gate& g) { return LimitCommon(owner, l, 0, g); }
Solved LimitRotation(const Pose& owner, const Limits& l, const Gate& g) { return LimitCommon(owner, l, 1, g); }
Solved LimitScale(const Pose& owner, const Limits& l, const Gate& g) { return LimitCommon(owner, l, 2, g); }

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
    if (move) p.loc = Add(target.loc, Mul(d, o.distance / dist));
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
  const Vec3 a = Unit(d);
  const Vec3 p = Cross(Cross(l, a), l);  // the part of a perpendicular to l
  if (Len(p) < kTiny) return Blend(own, own, g);
  return Blend(own, WithRot(owner, Frame(AxisIndex(o.track), Mul(Unit(p), AxisSign(o.track)), o.lock, l)), g);
}

Solved Floor(const Pose& owner, const Pose& target, const FloorOptions& o, const Gate& g) {
  CheckPose(owner);
  CheckPose(target);
  CheckGate(g);
  CheckAxis(o.axis, 6);
  if (!std::isfinite(o.offset)) throw std::invalid_argument("floor: offset is not finite");
  const Rot3 rt = EulerToMatrix(target.euler);
  const Vec3 n = Mul(Col(rt, AxisIndex(o.axis)), AxisSign(o.axis));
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
  for (int i = 0; i < 16; ++i)
    if (!std::isfinite(w.m[i])) throw std::invalid_argument("set inverse: matrix has a non-finite number");
  const double* m = w.m;
  const double det = m[0] * (m[5] * m[10] - m[6] * m[9]) - m[1] * (m[4] * m[10] - m[6] * m[8]) + m[2] * (m[4] * m[9] - m[5] * m[8]);
  if (!(std::fabs(det) > kTiny)) throw std::invalid_argument("set inverse: matrix is singular");
  double a[9];
  a[0] = (m[5] * m[10] - m[6] * m[9]) / det;
  a[1] = (m[2] * m[9] - m[1] * m[10]) / det;
  a[2] = (m[1] * m[6] - m[2] * m[5]) / det;
  a[3] = (m[6] * m[8] - m[4] * m[10]) / det;
  a[4] = (m[0] * m[10] - m[2] * m[8]) / det;
  a[5] = (m[2] * m[4] - m[0] * m[6]) / det;
  a[6] = (m[4] * m[9] - m[5] * m[8]) / det;
  a[7] = (m[1] * m[8] - m[0] * m[9]) / det;
  a[8] = (m[0] * m[5] - m[1] * m[4]) / det;
  Mat4 r;
  const double t[3] = {m[3], m[7], m[11]};
  for (int i = 0; i < 3; ++i) {
    for (int j = 0; j < 3; ++j) r.m[4 * i + j] = a[3 * i + j];
    r.m[4 * i + 3] = -(a[3 * i] * t[0] + a[3 * i + 1] * t[1] + a[3 * i + 2] * t[2]);
  }
  return r;
}

namespace {
Mat4 MulM(const Mat4& a, const Mat4& b) {
  Mat4 r;
  for (int i = 0; i < 4; ++i)
    for (int j = 0; j < 4; ++j) {
      double s = 0.0;
      for (int k = 0; k < 4; ++k) s += a.m[4 * i + k] * b.m[4 * k + j];
      r.m[4 * i + j] = s;
    }
  return r;
}
}  // namespace

Solved ChildOf(const Pose& owner, const Mat4& target_world, const Mat4& stored_inverse, const Gate& g) {
  CheckPose(owner);
  CheckGate(g);
  for (int i = 0; i < 16; ++i)
    if (!std::isfinite(target_world.m[i]) || !std::isfinite(stored_inverse.m[i])) throw std::invalid_argument("child of: matrix has a non-finite number");
  const Mat4 w = MulM(MulM(target_world, stored_inverse), PoseToMatrix(owner));
  Vec3 c[3];
  for (int j = 0; j < 3; ++j) c[j] = {w.m[j], w.m[4 + j], w.m[8 + j]};
  const double len[3] = {Len(c[0]), Len(c[1]), Len(c[2])};
  for (int j = 0; j < 3; ++j)
    if (!(len[j] > kTiny)) throw std::invalid_argument("child of: result has a collapsed axis");
  const Vec3 u[3] = {Mul(c[0], 1.0 / len[0]), Mul(c[1], 1.0 / len[1]), Mul(c[2], 1.0 / len[2])};
  if (std::fabs(Dot(u[0], u[1])) > kTiny || std::fabs(Dot(u[0], u[2])) > kTiny || std::fabs(Dot(u[1], u[2])) > kTiny)
    throw std::invalid_argument("child of: result is sheared");
  if (!(Dot(Cross(u[0], u[1]), u[2]) > 0.0)) throw std::invalid_argument("child of: result is a mirror");
  Solved full;
  full.loc = {w.m[3], w.m[7], w.m[11]};
  full.rot = FromCols(u[0], u[1], u[2]);
  full.scale = {len[0], len[1], len[2]};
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
    CheckAxis(o.from_axis[i], 3);
    if (!(o.from_lo[i] <= o.from_hi[i])) throw std::invalid_argument("transformation: source range is reversed");
    if (!std::isfinite(o.to_lo[i]) || !std::isfinite(o.to_hi[i])) throw std::invalid_argument("transformation: destination range is not finite");
    if (!o.map[i]) continue;
    double v = Comp(src, o.from_axis[i]);
    if (v < o.from_lo[i]) v = o.from_lo[i];
    if (v > o.from_hi[i]) v = o.from_hi[i];
    double out = o.to_lo[i];
    if (o.from_hi[i] > o.from_lo[i]) out += (v - o.from_lo[i]) / (o.from_hi[i] - o.from_lo[i]) * (o.to_hi[i] - o.to_lo[i]);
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
  double lo = Comp(polyline[0], o.axis), hi = lo, total = 0.0;
  for (std::size_t i = 1; i < polyline.size(); ++i) {
    const double c = Comp(polyline[i], o.axis);
    if (c < lo) lo = c;
    if (c > hi) hi = c;
    total += Len(Sub(polyline[i], polyline[i - 1]));
  }
  double t = 0.0;
  if (hi > lo) {
    t = (Comp(owner.loc, o.axis) - lo) / (hi - lo);
    if (o.cyclic) t -= std::floor(t);
    else if (t < 0.0) t = 0.0;
    else if (t > 1.0) t = 1.0;
  }
  Pose p = owner;
  p.loc = polyline[0];
  double want = t * total;
  for (std::size_t i = 1; i < polyline.size(); ++i) {
    const double seg = Len(Sub(polyline[i], polyline[i - 1]));
    if (want <= seg || i + 1 == polyline.size()) {
      double f = seg > 0.0 ? want / seg : 0.0;
      if (f > 1.0) f = 1.0;
      p.loc = Add(polyline[i - 1], Mul(Sub(polyline[i], polyline[i - 1]), f));
      break;
    }
    want -= seg;
  }
  return Blend(Raw(owner), Raw(p), g);
}

}  // namespace dino8::kernel::cons29
