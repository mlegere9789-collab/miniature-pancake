#include "dino8/kernel/rigmath_sq31.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <initializer_list>
#include <stdexcept>
#include <string>
#include <vector>

namespace dino8::kernel::rigmath31 {

namespace {

[[noreturn]] void Refuse(const char* why) { throw std::invalid_argument(why); }

double Pi() { return std::acos(-1.0); }
double MinLength() { return 1e-9; }
double PoleLimit() { return 1e-12; }
double GimbalLimit() { return 1.0 - 1e-9; }
double AxisLimit() { return 1e-12; }
double SideLimit() { return 1e-6; }
double ShearLimit() { return 1e-6; }

bool AllFinite(std::initializer_list<double> values) {
  for (double v : values) {
    if (!std::isfinite(v)) return false;
  }
  return true;
}
bool Finite(double v) { return AllFinite({v}); }
template <typename Array>
bool FiniteArray(const Array& values) {
  for (double v : values) {
    if (!std::isfinite(v)) return false;
  }
  return true;
}
bool Finite3(const V3& v) { return FiniteArray(v); }
bool FiniteQ(const Quat& q) { return FiniteArray(q); }

double Dot(const V3& a, const V3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
V3 Sub(const V3& a, const V3& b) { return V3{{a[0] - b[0], a[1] - b[1], a[2] - b[2]}}; }
double Norm(const V3& a) { return std::sqrt(Dot(a, a)); }

Quat QuatMul(const Quat& a, const Quat& b) {
  return Quat{{a[0] * b[0] - a[1] * b[1] - a[2] * b[2] - a[3] * b[3], a[0] * b[1] + a[1] * b[0] + a[2] * b[3] - a[3] * b[2],
               a[0] * b[2] - a[1] * b[3] + a[2] * b[0] + a[3] * b[1], a[0] * b[3] + a[1] * b[2] - a[2] * b[1] + a[3] * b[0]}};
}

// Unit quaternion with w >= 0 (a negative w flips the whole quaternion).
Quat CanonicalQuat(const Quat& q) {
  if (!FiniteQ(q)) Refuse("quaternion not finite");
  const double n = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
  if (!(n > 0.0)) Refuse("zero quaternion");
  const double sign = q[0] < 0.0 ? -1.0 : 1.0;
  return Quat{{sign * q[0] / n, sign * q[1] / n, sign * q[2] / n, sign * q[3] / n}};
}

M3 QuatToMatrix(const Quat& q) {
  const double w = q[0], x = q[1], y = q[2], z = q[3];
  return M3{{1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w), 2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w),
             2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)}};
}

// The three axes of an Euler order, first rotated about first.
std::array<int, 3> OrderAxes(int mode) {
  switch (mode) {
    case 1: return {{0, 1, 2}};
    case 2: return {{0, 2, 1}};
    case 3: return {{1, 0, 2}};
    case 4: return {{1, 2, 0}};
    case 5: return {{2, 0, 1}};
    case 6: return {{2, 1, 0}};
    default: Refuse("Euler order out of range");
  }
}

Quat AxisQuat(int axis, double angle) {
  const double half = angle / 2;
  Quat q{{std::cos(half), 0, 0, 0}};
  q[static_cast<std::size_t>(axis) + 1] = std::sin(half);
  return q;
}

Quat EulerToQuat(const V3& e, int mode) {
  if (!Finite3(e)) Refuse("Euler angle not finite");
  const std::array<int, 3> ax = OrderAxes(mode);
  const Quat a = AxisQuat(ax[0], e[static_cast<std::size_t>(ax[0])]);
  const Quat b = AxisQuat(ax[1], e[static_cast<std::size_t>(ax[1])]);
  const Quat c = AxisQuat(ax[2], e[static_cast<std::size_t>(ax[2])]);
  return QuatMul(c, QuatMul(b, a));
}

V3 QuatToEuler(const Quat& q, int mode) {
  const std::array<int, 3> ax = OrderAxes(mode);
  const std::size_t a = static_cast<std::size_t>(ax[0]), b = static_cast<std::size_t>(ax[1]), c = static_cast<std::size_t>(ax[2]);
  const double s = (b == (a + 1) % 3) ? 1.0 : -1.0;
  const M3 r = QuatToMatrix(q);
  auto R = [&r](std::size_t i, std::size_t j) { return r[3 * i + j]; };
  const double sb = -s * R(c, a);
  V3 e{};  // the third angle of the gimbal case stays zero
  if (std::fabs(sb) > GimbalLimit()) {
    e[b] = std::copysign(Pi() / 2, sb);
    e[a] = std::atan2(-s * R(b, c), R(b, b));
    return e;
  }
  e[b] = std::asin(sb);
  e[a] = std::atan2(s * R(c, b), R(c, c));
  e[c] = std::atan2(s * R(b, a), R(a, a));
  return e;
}

Quat RotationToQuat(const Rotation& in) {
  if (in.mode < 0 || in.mode > 7) Refuse("rotation mode out of range");
  const std::array<double, 4>& v = in.v;
  if (in.mode == 0) return CanonicalQuat(Quat{{v[0], v[1], v[2], v[3]}});
  if (in.mode <= 6) return CanonicalQuat(EulerToQuat(V3{{v[0], v[1], v[2]}}, in.mode));
  const V3 axis{{v[1], v[2], v[3]}};
  if (!FiniteArray(v)) Refuse("axis-angle not finite");
  const double n = Norm(axis);
  if (n == 0.0) return Quat{{1, 0, 0, 0}};
  const double half = v[0] / 2;
  const double h = std::sin(half) / n;
  return CanonicalQuat(Quat{{std::cos(half), axis[0] * h, axis[1] * h, axis[2] * h}});
}

}  // namespace

Rotation ConvertRotation(const Rotation& in, int to_mode) {
  if (to_mode < 0 || to_mode > 7) Refuse("target rotation mode out of range");
  const Quat q = RotationToQuat(in);
  Rotation out;
  out.mode = to_mode;
  if (to_mode == 0) {
    out.v = q;
  } else if (to_mode <= 6) {
    const V3 e = QuatToEuler(q, to_mode);
    out.v = {{e[0], e[1], e[2], 0.0}};
  } else {
    const double s = std::sqrt(q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
    if (s <= AxisLimit()) {
      out.v = {{0.0, 0.0, 1.0, 0.0}};
    } else {
      out.v = {{2 * std::atan2(s, q[0]), q[1] / s, q[2] / s, q[3] / s}};
    }
  }
  return out;
}

// ---------------------------------------------------------------- bones

M3 BoneFrame(const V3& head, const V3& tail, double roll) {
  if (!AllFinite({head[0], head[1], head[2], tail[0], tail[1], tail[2], roll})) Refuse("bone not finite");
  const V3 d = Sub(tail, head);
  const double len = Norm(d);
  if (!(len >= MinLength())) Refuse("bone too short");
  const V3 y{{d[0] / len, d[1] / len, d[2] / len}};
  const double c = y[1];
  const double n2 = y[0] * y[0] + y[2] * y[2];
  M3 r0;
  if (c < 0.0 && n2 < PoleLimit()) {
    r0 = M3{{-1, 0, 0, 0, -1, 0, 0, 0, 1}};
  } else {
    const double k = c >= 0.0 ? 1.0 / (1.0 + c) : (1.0 - c) / n2;
    const double a0 = y[2], a2 = -y[0];  // the turn axis (a0, 0, a2) has no y part
    const double d0 = 1.0 - k * n2;
    r0 = M3{{d0 + k * a0 * a0, -a2, k * a0 * a2, a2, d0, -a0, k * a0 * a2, a0, d0 + k * a2 * a2}};
  }
  const double cs = std::cos(roll), sn = std::sin(roll), oc = 1.0 - cs;
  const M3 rot{{cs + oc * y[0] * y[0], oc * y[0] * y[1] - sn * y[2], oc * y[0] * y[2] + sn * y[1], oc * y[1] * y[0] + sn * y[2],
                cs + oc * y[1] * y[1], oc * y[1] * y[2] - sn * y[0], oc * y[2] * y[0] - sn * y[1], oc * y[2] * y[1] + sn * y[0],
                cs + oc * y[2] * y[2]}};
  M3 f;
  for (std::size_t i = 0; i < 3; ++i) {
    for (std::size_t j = 0; j < 3; ++j) f[3 * i + j] = rot[3 * i] * r0[j] + rot[3 * i + 1] * r0[3 + j] + rot[3 * i + 2] * r0[6 + j];
  }
  return f;
}

double CalculateRoll(const V3& head, const V3& tail, const V3& target) {
  if (!Finite3(target)) Refuse("target not finite");
  const M3 f = BoneFrame(head, tail, 0.0);
  const V3 x{{f[0], f[3], f[6]}}, y{{f[1], f[4], f[7]}}, z{{f[2], f[5], f[8]}};
  const double along = Dot(target, y);
  const V3 t{{target[0] - along * y[0], target[1] - along * y[1], target[2] - along * y[2]}};
  if (!(Norm(t) >= MinLength())) Refuse("target is along the bone");
  return std::atan2(Dot(t, x), Dot(t, z));
}

std::vector<Bone> ClearRoll(const std::vector<Bone>& bones, double roll) {
  if (!Finite(roll)) Refuse("roll not finite");
  const double wrapped = roll - 2 * Pi() * std::ceil((roll - Pi()) / (2 * Pi()));
  std::vector<Bone> out = bones;
  for (Bone& b : out) {
    if (b.selected) b.roll = wrapped;
  }
  return out;
}

std::vector<Bone> SubdivideBone(const Bone& bone, int cuts) {
  if (cuts < 1) Refuse("cuts below one");
  if (!AllFinite({bone.head[0], bone.head[1], bone.head[2], bone.tail[0], bone.tail[1], bone.tail[2], bone.roll})) Refuse("bone not finite");
  const double n = static_cast<double>(cuts) + 1.0;
  std::vector<Bone> out;
  for (int i = 0; i <= cuts; ++i) {
    Bone b = bone;
    for (std::size_t k = 0; k < 3; ++k) {
      const double d = bone.tail[k] - bone.head[k];
      b.head[k] = bone.head[k] + d * static_cast<double>(i) / n;
      b.tail[k] = bone.head[k] + d * static_cast<double>(i + 1) / n;
    }
    out.push_back(b);
  }
  return out;
}

Bone SwitchDirection(const Bone& bone) {
  const M3 f = BoneFrame(bone.head, bone.tail, bone.roll);
  Bone out = bone;
  out.head = bone.tail;
  out.tail = bone.head;
  out.roll = CalculateRoll(out.head, out.tail, V3{{-f[2], -f[5], -f[8]}});
  return out;
}

Bone SymmetrizeBone(const Bone& bone) {
  const M3 f = BoneFrame(bone.head, bone.tail, bone.roll);
  Bone out = bone;
  out.head[0] = -bone.head[0];
  out.tail[0] = -bone.tail[0];
  out.roll = CalculateRoll(out.head, out.tail, V3{{-f[2], f[5], f[8]}});
  return out;
}

Bone ConnectChild(const Bone& child, const Bone& parent, bool connect) {
  if (!AllFinite({child.head[0], child.head[1], child.head[2], child.tail[0], child.tail[1], child.tail[2], parent.tail[0], parent.tail[1], parent.tail[2]}))
    Refuse("bone not finite");
  Bone out = child;
  if (!connect) return out;
  out.head = parent.tail;
  if (!(Norm(Sub(out.tail, out.head)) >= MinLength())) Refuse("connecting would leave no length");
  return out;
}

Bone FillBetween(const V3& a, const V3& b) {
  if (!AllFinite({a[0], a[1], a[2], b[0], b[1], b[2]})) Refuse("joint not finite");
  if (!(Norm(Sub(b, a)) >= MinLength())) Refuse("joints coincide");
  Bone out;
  out.head = a;
  out.tail = b;
  out.selected = true;
  return out;
}

std::string AutoSideName(const std::string& name, double head_x) {
  if (name.empty() || !Finite(head_x)) Refuse("name empty or position not finite");
  if (std::fabs(head_x) <= SideLimit()) return name;
  std::string base = name;
  if (base.size() > 2) {
    const std::string end = base.substr(base.size() - 2);
    if (end == ".L" || end == ".R") base.resize(base.size() - 2);
  }
  return base + (std::signbit(head_x) ? ".R" : ".L");
}

// ---------------------------------------------------------------- pose

namespace {

Channels CleanChannels(const Channels& c) {
  if (!Finite3(c.loc) || !Finite3(c.scale)) Refuse("channels not finite");
  Channels out = c;
  const double n = std::sqrt(c.rot[0] * c.rot[0] + c.rot[1] * c.rot[1] + c.rot[2] * c.rot[2] + c.rot[3] * c.rot[3]);
  if (!FiniteQ(c.rot) || !(n > 0.0)) Refuse("rotation unusable");
  for (double& v : out.rot) v /= n;
  return out;
}

V3 Lerp3(const V3& a, const V3& b, double t) { return V3{{a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t}}; }

// Spherical interpolation along the shorter arc; t outside 0..1 extrapolates along the same great circle.
Quat Slerp(const Quat& a, const Quat& b0, double t) {
  double d = a[0] * b0[0] + a[1] * b0[1] + a[2] * b0[2] + a[3] * b0[3];
  Quat b = b0;
  if (d < 0.0) {
    d = -d;
    for (double& v : b) v = -v;
  }
  if (d >= 1.0) return a;
  const double om = std::acos(d);
  const double so = std::sin(om);
  const double wa = std::sin((1.0 - t) * om) / so, wb = std::sin(t * om) / so;
  return Quat{{wa * a[0] + wb * b[0], wa * a[1] + wb * b[1], wa * a[2] + wb * b[2], wa * a[3] + wb * b[3]}};
}

Channels Mix(const Channels& a, const Channels& b, double t) {
  Channels out;
  out.loc = Lerp3(a.loc, b.loc, t);
  out.scale = Lerp3(a.scale, b.scale, t);
  out.rot = Slerp(a.rot, b.rot, t);
  return out;
}

double Unit01(double f) {
  if (!(f >= 0.0 && f <= 1.0)) Refuse("factor outside 0 to 1");
  return f;
}

Channels Reference(const Channels& prev, const Channels& next, double fprev, double fcur, double fnext) {
  if (!Finite(fprev) || !Finite(fcur) || !Finite(fnext)) Refuse("frame not finite");
  if (!(fprev < fnext) || fcur < fprev || fcur > fnext) Refuse("frames not ordered");
  return Mix(CleanChannels(prev), CleanChannels(next), (fcur - fprev) / (fnext - fprev));
}

M4 Mul4(const M4& a, const M4& b) {
  M4 r;
  for (std::size_t i = 0; i < 4; ++i) {
    for (std::size_t j = 0; j < 4; ++j) {
      double s = 0.0;
      for (std::size_t k = 0; k < 4; ++k) s += a.at(4 * i + k) * b.at(4 * k + j);
      r.at(4 * i + j) = s;
    }
  }
  return r;
}

M4 RestMatrix(const RestBone& b) {
  const M3 f = BoneFrame(b.head, b.tail, b.roll);
  return M4{{f[0], f[1], f[2], b.head[0], f[3], f[4], f[5], b.head[1], f[6], f[7], f[8], b.head[2], 0, 0, 0, 1}};
}

M4 LocalMatrix(const Channels& ch) {
  const Channels c = CleanChannels(ch);
  const M3 r = QuatToMatrix(c.rot);
  return M4{{r[0] * c.scale[0], r[1] * c.scale[1], r[2] * c.scale[2], c.loc[0], r[3] * c.scale[0], r[4] * c.scale[1], r[5] * c.scale[2], c.loc[1],
             r[6] * c.scale[0], r[7] * c.scale[1], r[8] * c.scale[2], c.loc[2], 0, 0, 0, 1}};
}

M4 InvertAffine(const M4& m) {
  const double a = m[0], b = m[1], c = m[2], d = m[4], e = m[5], f = m[6], g = m[8], h = m[9], i = m[10];
  const double det = a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g);
  const double r00 = (e * i - f * h) / det, r01 = (c * h - b * i) / det, r02 = (b * f - c * e) / det;
  const double r10 = (f * g - d * i) / det, r11 = (a * i - c * g) / det, r12 = (c * d - a * f) / det;
  const double r20 = (d * h - e * g) / det, r21 = (b * g - a * h) / det, r22 = (a * e - b * d) / det;
  const double tx = m[3], ty = m[7], tz = m[11];
  return M4{{r00, r01, r02, -(r00 * tx + r01 * ty + r02 * tz), r10, r11, r12, -(r10 * tx + r11 * ty + r12 * tz), r20, r21, r22,
             -(r20 * tx + r21 * ty + r22 * tz), 0, 0, 0, 1}};
}

// Pose matrices of bones 0..index; every parent index must be smaller than its child's.
M4 ChainBase(const std::vector<RestBone>& rest, const std::vector<M4>& world, std::size_t i) {
  const M4 b = RestMatrix(rest[i]);
  if (rest[i].parent < 0) return b;
  const std::size_t p = static_cast<std::size_t>(rest[i].parent);
  return Mul4(Mul4(world[p], InvertAffine(RestMatrix(rest[p]))), b);
}

void CheckChain(const std::vector<RestBone>& rest, std::size_t count, std::size_t index) {
  if (rest.size() != count || index >= count) Refuse("bone index or channel count mismatch");
  for (std::size_t i = 0; i < count; ++i) {
    if (rest[i].parent < -1 || rest[i].parent >= static_cast<int>(i)) Refuse("parent must come before its child");
  }
}

}  // namespace

std::vector<PoseBone> ClearPoseTransforms(const std::vector<PoseBone>& bones) {
  std::vector<PoseBone> out = bones;
  for (PoseBone& b : out) {
    if (b.selected) b.c = Channels();
  }
  return out;
}

Channels PoseBreakdown(const Channels& prev, const Channels& next, double factor) { return Mix(CleanChannels(prev), CleanChannels(next), Unit01(factor)); }

Channels BlendWithRest(const Channels& cur, double factor) { return Mix(CleanChannels(cur), Channels(), Unit01(factor)); }

Channels BlendToNeighbor(const Channels& cur, const Channels& prev, const Channels& next, double factor) {
  if (!(factor >= -1.0 && factor <= 1.0)) Refuse("factor outside -1 to 1");
  const Channels c = CleanChannels(cur);
  if (factor == 0.0) return c;
  return Mix(c, CleanChannels(factor < 0.0 ? prev : next), std::fabs(factor));
}

Channels PushPose(const Channels& cur, const Channels& prev, const Channels& next, double fprev, double fcur, double fnext, double factor) {
  const double f = Unit01(factor);
  const Channels ref = Reference(prev, next, fprev, fcur, fnext);
  const Channels c = CleanChannels(cur);
  Channels out;
  out.loc = Lerp3(ref.loc, c.loc, 1.0 + f);
  out.scale = Lerp3(ref.scale, c.scale, 1.0 + f);
  out.rot = Slerp(ref.rot, c.rot, 1.0 + f);
  return out;
}

Channels RelaxPose(const Channels& cur, const Channels& prev, const Channels& next, double fprev, double fcur, double fnext, double factor) {
  const double f = Unit01(factor);
  return Mix(CleanChannels(cur), Reference(prev, next, fprev, fcur, fnext), f);
}

M4 PoseMatrix(const std::vector<RestBone>& rest, const std::vector<Channels>& pose, std::size_t index) {
  CheckChain(rest, pose.size(), index);
  std::vector<M4> world;
  for (std::size_t i = 0; i <= index; ++i) world.push_back(Mul4(ChainBase(rest, world, i), LocalMatrix(pose[i])));
  return world[index];
}

Channels ApplyVisualTransform(const std::vector<RestBone>& rest, const std::vector<Channels>& pose, std::size_t index, const M4& world) {
  CheckChain(rest, pose.size(), index);
  for (double v : world) {
    if (!Finite(v)) Refuse("matrix not finite");
  }
  std::vector<M4> chain;
  for (std::size_t i = 0; i < index; ++i) chain.push_back(Mul4(ChainBase(rest, chain, i), LocalMatrix(pose[i])));
  const M4 local = Mul4(InvertAffine(ChainBase(rest, chain, index)), world);
  Channels out;
  out.loc = V3{{local[3], local[7], local[11]}};
  V3 col[3];
  for (std::size_t j = 0; j < 3; ++j) {
    const V3 c{{local[j], local[4 + j], local[8 + j]}};
    const double s = Norm(c);
    if (!(s >= 1e-12)) Refuse("scale is zero");
    out.scale[j] = s;
    col[j] = V3{{c[0] / s, c[1] / s, c[2] / s}};
  }
  if (std::fabs(Dot(col[0], col[1])) > ShearLimit() || std::fabs(Dot(col[0], col[2])) > ShearLimit() || std::fabs(Dot(col[1], col[2])) > ShearLimit()) Refuse("matrix has shear");
  const double r00 = col[0][0], r10 = col[0][1], r20 = col[0][2], r01 = col[1][0], r11 = col[1][1], r21 = col[1][2], r02 = col[2][0], r12 = col[2][1],
               r22 = col[2][2];
  const double det = r00 * (r11 * r22 - r12 * r21) - r01 * (r10 * r22 - r12 * r20) + r02 * (r10 * r21 - r11 * r20);
  if (det < 0.0) Refuse("matrix mirrors");
  Quat q;
  const double tr = r00 + r11 + r22;
  if (tr > 0.0) {
    const double s = std::sqrt(tr + 1.0) * 2.0;
    q = Quat{{s / 4, (r21 - r12) / s, (r02 - r20) / s, (r10 - r01) / s}};
  } else if (r00 > r11 && r00 > r22) {
    const double s = std::sqrt(1.0 + r00 - r11 - r22) * 2.0;
    q = Quat{{(r21 - r12) / s, s / 4, (r01 + r10) / s, (r02 + r20) / s}};
  } else if (r11 > r22) {
    const double s = std::sqrt(1.0 + r11 - r00 - r22) * 2.0;
    q = Quat{{(r02 - r20) / s, (r01 + r10) / s, s / 4, (r12 + r21) / s}};
  } else {
    const double s = std::sqrt(1.0 + r22 - r00 - r11) * 2.0;
    q = Quat{{(r10 - r01) / s, (r02 + r20) / s, (r12 + r21) / s, s / 4}};
  }
  out.rot = CanonicalQuat(q);
  return out;
}

// ---------------------------------------------------------------- keys

namespace {

void CheckKeys(const std::vector<KeyPoint>& keys) {
  for (std::size_t i = 0; i < keys.size(); ++i) {
    if (!Finite(keys[i].x) || !Finite(keys[i].y)) Refuse("key not finite");
    if (i > 0 && !(keys[i].x > keys[i - 1].x)) Refuse("key frames not increasing");
  }
}

}  // namespace

std::vector<KeyPoint> BlendKeysToNeighbor(const std::vector<KeyPoint>& keys, double factor) {
  if (!(factor >= -1.0 && factor <= 1.0)) Refuse("factor outside -1 to 1");
  CheckKeys(keys);
  std::vector<KeyPoint> out = keys;
  const std::size_t n = keys.size();
  for (std::size_t i = 0; i < n; ++i) {
    if (!keys[i].selected) continue;
    std::size_t j = i;  // a key with no unselected neighbour on the wanted side blends toward itself
    if (std::signbit(factor)) {
      for (std::size_t k = i; k-- > 0;) {
        if (!keys.at(k).selected) {
          j = k;
          break;
        }
      }
    } else {
      for (std::size_t k = i; k < n; ++k) {
        if (!keys.at(k).selected) {
          j = k;
          break;
        }
      }
    }
    out[i].y = keys[i].y + (keys[j].y - keys[i].y) * std::fabs(factor);
  }
  return out;
}

std::vector<KeyPoint> SmoothKeys(const std::vector<KeyPoint>& keys, double factor) {
  const double f = Unit01(factor);
  CheckKeys(keys);
  std::vector<KeyPoint> out = keys;
  for (std::size_t i = 1; i + 1 < keys.size(); ++i) {
    if (!keys[i].selected) continue;
    const double avg = (keys[i - 1].y + 2.0 * keys[i].y + keys[i + 1].y) / 4.0;
    out[i].y = keys[i].y + f * (avg - keys[i].y);
  }
  return out;
}

std::vector<KeyPoint> BakeKeys(const std::vector<KeyPoint>& keys, double start, double end, double step) {
  CheckKeys(keys);
  if (keys.empty()) Refuse("no keys");
  if (!Finite(start) || !Finite(end) || !Finite(step)) Refuse("range not finite");
  if (!(step > 0.0) || end < start) Refuse("step or range unusable");
  const std::size_t n = static_cast<std::size_t>(std::floor((end - start) / step));
  std::vector<KeyPoint> out;
  for (std::size_t i = 0; i <= n; ++i) {
    const double x = start + static_cast<double>(i) * step;
    double y = keys.back().y;
    if (x <= keys.front().x) {
      y = keys.front().y;
    } else if (x < keys.back().x) {
      std::size_t k = 0;
      while (keys[k + 1].x <= x) ++k;
      y = keys[k].y + (keys[k + 1].y - keys[k].y) * (x - keys[k].x) / (keys[k + 1].x - keys[k].x);
    }
    out.push_back(KeyPoint{x, y, true});
  }
  return out;
}

// ---------------------------------------------------------------- strips

StripPlacement PlaceActionStrip(const std::vector<std::vector<Span>>& tracks, double frame, double action_start, double action_end) {
  if (!Finite(frame) || !Finite(action_start) || !Finite(action_end)) Refuse("frame not finite");
  if (!(action_end > action_start)) Refuse("action has no length");
  const double end = frame + (action_end - action_start);
  std::size_t t = 0;
  for (; t < tracks.size(); ++t) {
    bool clash = false;
    for (const Span& s : tracks[t]) {
      if (frame < s.end && s.start < end) clash = true;
    }
    if (!clash) break;
  }
  return StripPlacement{t, frame, end};
}

Span TransitionBetween(const Span& first, const Span& second) {
  if (!AllFinite({first.start, first.end, second.start, second.end})) Refuse("strip not finite");
  if (!(first.end > first.start) || !(second.end > second.start)) Refuse("strip has no length");
  if (!(first.end < second.start)) Refuse("strips touch or overlap");
  return Span{first.end, second.start};
}

}  // namespace dino8::kernel::rigmath31
