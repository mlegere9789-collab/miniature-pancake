#include "dino8/kernel/matrixnodes_sq30.h"

#include <cmath>
#include <array>
#include <cstddef>
#include <stdexcept>

namespace dino8::kernel::matrixnodes {
namespace {

constexpr double kRotationSlack = 1e-9;  // largest deviation of R * R^T from the identity that still counts as a rotation

void CheckFinite(double v) {
  if (!std::isfinite(v)) throw std::invalid_argument("number is not finite");
}
void CheckMat(const Mat4& m) {
  for (double v : m) CheckFinite(v);
}
void CheckVec(V3 p) {
  CheckFinite(p.x);
  CheckFinite(p.y);
  CheckFinite(p.z);
}

// The six 2x2 minors of rows 0 and 1 (s) and of rows 2 and 3 (c); det = s0 c5 - s1 c4 + s2 c3 + s3 c2 - s4 c1 + s5 c0.
struct Minors {
  double s[6], c[6];
};
Minors MinorsOf(const Mat4& m) {
  Minors k;
  k.s[0] = m[0] * m[5] - m[4] * m[1];
  k.s[1] = m[0] * m[6] - m[4] * m[2];
  k.s[2] = m[0] * m[7] - m[4] * m[3];
  k.s[3] = m[1] * m[6] - m[5] * m[2];
  k.s[4] = m[1] * m[7] - m[5] * m[3];
  k.s[5] = m[2] * m[7] - m[6] * m[3];
  k.c[0] = m[8] * m[13] - m[12] * m[9];
  k.c[1] = m[8] * m[14] - m[12] * m[10];
  k.c[2] = m[8] * m[15] - m[12] * m[11];
  k.c[3] = m[9] * m[14] - m[13] * m[10];
  k.c[4] = m[9] * m[15] - m[13] * m[11];
  k.c[5] = m[10] * m[15] - m[14] * m[11];
  return k;
}
double DetOf(const Minors& k) {
  return k.s[0] * k.c[5] - k.s[1] * k.c[4] + k.s[2] * k.c[3] + k.s[3] * k.c[2] - k.s[4] * k.c[1] + k.s[5] * k.c[0];
}

Mat4 Transposed(const Mat4& m) {
  return {m[0], m[4], m[8], m[12], m[1], m[5], m[9], m[13], m[2], m[6], m[10], m[14], m[3], m[7], m[11], m[15]};
}

double RowDot(const std::array<double, 9>& r, std::size_t a, std::size_t b) {
  return r[a * 3] * r[b * 3] + r[a * 3 + 1] * r[b * 3 + 1] + r[a * 3 + 2] * r[b * 3 + 2];
}

}  // namespace

Mat4 CombineMatrix(const Mat4& listed_by_column) {
  CheckMat(listed_by_column);
  return Transposed(listed_by_column);
}

Mat4 SeparateMatrix(const Mat4& m) {
  CheckMat(m);
  return Transposed(m);
}

Mat4 TransposeMatrix(const Mat4& m) {
  CheckMat(m);
  return Transposed(m);
}

double MatrixDeterminant(const Mat4& m) {
  const double d = DetOf(MinorsOf(m));
  CheckFinite(d);
  return d;
}

Inverse InvertMatrix(const Mat4& m) {
  const Minors k = MinorsOf(m);
  const double det = DetOf(k);
  CheckFinite(det);
  Inverse out;
  if (det == 0.0) {
    out.m = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    return out;
  }
  const double f = 1.0 / det;
  const double* s = k.s;
  const double* c = k.c;
  out.m[0] = (m[5] * c[5] - m[6] * c[4] + m[7] * c[3]) * f;
  out.m[1] = (-m[1] * c[5] + m[2] * c[4] - m[3] * c[3]) * f;
  out.m[2] = (m[13] * s[5] - m[14] * s[4] + m[15] * s[3]) * f;
  out.m[3] = (-m[9] * s[5] + m[10] * s[4] - m[11] * s[3]) * f;
  out.m[4] = (-m[4] * c[5] + m[6] * c[2] - m[7] * c[1]) * f;
  out.m[5] = (m[0] * c[5] - m[2] * c[2] + m[3] * c[1]) * f;
  out.m[6] = (-m[12] * s[5] + m[14] * s[2] - m[15] * s[1]) * f;
  out.m[7] = (m[8] * s[5] - m[10] * s[2] + m[11] * s[1]) * f;
  out.m[8] = (m[4] * c[4] - m[5] * c[2] + m[7] * c[0]) * f;
  out.m[9] = (-m[0] * c[4] + m[1] * c[2] - m[3] * c[0]) * f;
  out.m[10] = (m[12] * s[4] - m[13] * s[2] + m[15] * s[0]) * f;
  out.m[11] = (-m[8] * s[4] + m[9] * s[2] - m[11] * s[0]) * f;
  out.m[12] = (-m[4] * c[3] + m[5] * c[1] - m[6] * c[0]) * f;
  out.m[13] = (m[0] * c[3] - m[1] * c[1] + m[2] * c[0]) * f;
  out.m[14] = (-m[12] * s[3] + m[13] * s[1] - m[14] * s[0]) * f;
  out.m[15] = (m[8] * s[3] - m[9] * s[1] + m[10] * s[0]) * f;
  out.invertible = true;
  return out;
}

V3 TransformPoint(const Mat4& m, V3 p) {
  CheckMat(m);
  CheckVec(p);
  return {m[0] * p.x + m[1] * p.y + m[2] * p.z + m[3], m[4] * p.x + m[5] * p.y + m[6] * p.z + m[7], m[8] * p.x + m[9] * p.y + m[10] * p.z + m[11]};
}

V3 TransformDirection(const Mat4& m, V3 d) {
  CheckMat(m);
  CheckVec(d);
  return {m[0] * d.x + m[1] * d.y + m[2] * d.z, m[4] * d.x + m[5] * d.y + m[6] * d.z, m[8] * d.x + m[9] * d.y + m[10] * d.z};
}

V3 ProjectPoint(const Mat4& m, V3 p) {
  CheckMat(m);
  CheckVec(p);
  const double w = m[12] * p.x + m[13] * p.y + m[14] * p.z + m[15];
  if (w == 0.0) throw std::invalid_argument("projected point has w == 0");
  return {(m[0] * p.x + m[1] * p.y + m[2] * p.z + m[3]) / w, (m[4] * p.x + m[5] * p.y + m[6] * p.z + m[7]) / w,
          (m[8] * p.x + m[9] * p.y + m[10] * p.z + m[11]) / w};
}

Mat4 CombineTransform(V3 translation, Quat rotation, V3 scale) {
  CheckVec(translation);
  CheckVec(scale);
  CheckFinite(rotation.w);
  CheckFinite(rotation.x);
  CheckFinite(rotation.y);
  CheckFinite(rotation.z);
  const double len = std::sqrt(rotation.w * rotation.w + rotation.x * rotation.x + rotation.y * rotation.y + rotation.z * rotation.z);
  if (len == 0.0) throw std::invalid_argument("quaternion of length 0");
  const double w = rotation.w / len, x = rotation.x / len, y = rotation.y / len, z = rotation.z / len;
  const double r[9] = {1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w),
                       2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w),
                       2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)};
  return {r[0] * scale.x, r[1] * scale.y, r[2] * scale.z, translation.x,
          r[3] * scale.x, r[4] * scale.y, r[5] * scale.z, translation.y,
          r[6] * scale.x, r[7] * scale.y, r[8] * scale.z, translation.z,
          0.0, 0.0, 0.0, 1.0};
}

Quat RotationToQuaternion(const std::array<double, 9>& r) {
  for (double v : r) CheckFinite(v);
  const double deviation[6] = {RowDot(r, 0, 0) - 1.0, RowDot(r, 1, 1) - 1.0, RowDot(r, 2, 2) - 1.0, RowDot(r, 0, 1), RowDot(r, 0, 2), RowDot(r, 1, 2)};
  for (double d : deviation)
    if (std::fabs(d) > kRotationSlack) throw std::invalid_argument("matrix is not a rotation");
  const double det = r[0] * (r[4] * r[8] - r[5] * r[7]) - r[1] * (r[3] * r[8] - r[5] * r[6]) + r[2] * (r[3] * r[7] - r[4] * r[6]);
  if (det < 0.0) throw std::invalid_argument("matrix is a reflection");
  const double rxx = r[0], ryy = r[4], rzz = r[8];
  const double trace = rxx + ryy + rzz;
  Quat q;
  if (trace >= rxx && trace >= ryy && trace >= rzz) {
    const double s = 2.0 * std::sqrt(1.0 + trace);
    q = {0.25 * s, (r[7] - r[5]) / s, (r[2] - r[6]) / s, (r[3] - r[1]) / s};
  } else if (rxx >= ryy && rxx >= rzz) {
    const double s = 2.0 * std::sqrt(1.0 + rxx - ryy - rzz);
    q = {(r[7] - r[5]) / s, 0.25 * s, (r[1] + r[3]) / s, (r[2] + r[6]) / s};
  } else if (ryy >= rzz) {
    const double s = 2.0 * std::sqrt(1.0 + ryy - rxx - rzz);
    q = {(r[2] - r[6]) / s, (r[1] + r[3]) / s, 0.25 * s, (r[5] + r[7]) / s};
  } else {
    const double s = 2.0 * std::sqrt(1.0 + rzz - rxx - ryy);
    q = {(r[3] - r[1]) / s, (r[2] + r[6]) / s, (r[5] + r[7]) / s, 0.25 * s};
  }
  // w is never negative; when it is exactly 0 the first non-zero axis component is made positive (for w = x = 0 the z-branch alone can have been
  // taken, which gives y or z positive, so no test of y and z beyond x == 0 is needed)
  const bool flip = q.w < 0.0 || (q.w == 0.0 && (q.x < 0.0 || (q.x == 0.0 && q.y < 0.0)));
  if (flip) q = {-q.w, -q.x, -q.y, -q.z};
  return q;
}

}  // namespace dino8::kernel::matrixnodes
