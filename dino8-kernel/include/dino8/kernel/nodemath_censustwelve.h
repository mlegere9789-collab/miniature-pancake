#pragma once

// Closed-form node and modifier maths for sixteen census rows of the Blender catalogue: logic and comparison of values, bitwise integer operations,
// rotations as unit quaternions (from an axis and an angle, from three turns about the axes, inverse, composition, turning a vector, aligning an axis to a
// vector), the product of two 4x4 matrices, the split of a transform into translation, rotation and scale, the sharp edges of a mesh by the angle between
// neighbouring faces, and four edits of a drawn stroke (add points, repeat with an offset, smooth, simplify). Plain numbers; angles in radians.
// A quaternion is stored as w, x, y, z; a 4x4 matrix is 16 numbers row by row and is applied to a column vector (the translation is the last column).
// Every function returns false and leaves its result untouched when the input cannot give a defined answer; none throws.
//
// Limits fixed here: a length at or below 1e-12 counts as zero; a transform whose columns are not square to each other within 1e-9 of the product of
// their lengths, or whose last row is not 0 0 0 1 within 1e-12, cannot be split; a stroke edit works on at most 1000 copies, 100 cuts and 1000 steps.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <utility>
#include <vector>

namespace dino8::kernel::nodemath_censustwelve {

struct V3 {
  double x = 0;
  double y = 0;
  double z = 0;
};

struct Quat {
  double w = 1;
  double x = 0;
  double y = 0;
  double z = 0;
};

using M4 = std::array<double, 16>;

struct Edge {
  int a = 0;
  int b = 0;
};

inline bool IsFinite3(V3 v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }

inline V3 Sub3(V3 a, V3 b) { return V3{a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V3 Add3(V3 a, V3 b) { return V3{a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V3 Mul3(V3 a, double k) { return V3{a.x * k, a.y * k, a.z * k}; }
inline double Dot3(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 Cross3(V3 a, V3 b) { return V3{a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline double Len3(V3 a) { return std::sqrt(Dot3(a, a)); }

// The logic node: operation 0 and, 1 or, 2 not a (b is ignored), 3 nand, 4 nor, 5 xnor (equal), 6 xor (different), 7 a implies b, 8 a and not b.
// False for any other operation.
inline bool BooleanMath(int op, bool a, bool b, bool& out) {
  switch (op) {
    case 0: out = a && b; return true;
    case 1: out = a || b; return true;
    case 2: out = !a; return true;
    case 3: out = !(a && b); return true;
    case 4: out = !(a || b); return true;
    case 5: out = (a == b); return true;
    case 6: out = (a != b); return true;
    case 7: out = !a || b; return true;
    case 8: out = a && !b; return true;
    default: return false;
  }
}

// The comparison of two numbers: operation 0 a < b, 1 a <= b, 2 a > b, 3 a >= b, 4 equal (the distance of a and b is at most eps), 5 not equal (the
// distance is more than eps). False for another operation, a number that is not finite or a negative eps (eps is checked for every operation).
inline bool CompareNumbers(int op, double a, double b, double eps, bool& out) {
  if (!std::isfinite(a) || !std::isfinite(b) || !std::isfinite(eps) || eps < 0) return false;
  switch (op) {
    case 0: out = a < b; return true;
    case 1: out = a <= b; return true;
    case 2: out = a > b; return true;
    case 3: out = a >= b; return true;
    case 4: out = std::fabs(a - b) <= eps; return true;
    case 5: out = std::fabs(a - b) > eps; return true;
    default: return false;
  }
}

// Bitwise operations on 32-bit signed whole numbers (two's complement): operation 0 and, 1 or, 2 xor, 3 not a (b is ignored), 4 shift a left by b places
// (bits that leave the word are lost), 5 shift a right by b places keeping the sign (an arithmetic shift). A shift of b outside 0..31 and any other
// operation give false.
inline bool BitMath(int op, std::int32_t a, std::int32_t b, std::int32_t& out) {
  switch (op) {
    case 0: out = a & b; return true;
    case 1: out = a | b; return true;
    case 2: out = a ^ b; return true;
    case 3: out = ~a; return true;
    case 4:
      if (b < 0 || b > 31) return false;
      out = static_cast<std::int32_t>(static_cast<std::uint32_t>(a) << b);
      return true;
    case 5:
      if (b < 0 || b > 31) return false;
      out = a >> b;  // arithmetic on every supported compiler (fixed by the standard from C++20)
      return true;
    default: return false;
  }
}

inline Quat Hamilton(const Quat& a, const Quat& b) {
  return Quat{a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z, a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
              a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x, a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w};
}

// The same rotation with a fixed sign: w not negative; when w is exactly 0 the first of x, y, z that is not 0 is positive.
inline Quat Canonical(const Quat& q) {
  bool flip = q.w < 0;
  if (!flip && q.w == 0) {
    const double first = q.x != 0 ? q.x : (q.y != 0 ? q.y : q.z);
    flip = first < 0;
  }
  return flip ? Quat{-q.w, -q.x, -q.y, -q.z} : q;
}

// The rotation about the direction `axis` (turned to a unit vector) by `angle`: w = cos(angle/2), the vector part is sin(angle/2) times the unit axis.
// False for an axis of length 1e-12 or less or a number that is not finite.
inline bool AxisAngleToRotation(V3 axis, double angle, Quat& out) {
  if (!IsFinite3(axis) || !std::isfinite(angle)) return false;
  const double len = Len3(axis);
  if (!(len > 1e-12)) return false;
  const double half = angle / 2;
  const double s = std::sin(half) / len;
  out = Quat{std::cos(half), axis.x * s, axis.y * s, axis.z * s};
  return true;
}

// The rotation that turns by e.x about the x axis, then by e.y about the y axis, then by e.z about the z axis (all about the fixed axes), with w not
// negative. False for a turn that is not finite.
inline bool EulerToRotation(V3 e, Quat& out) {
  if (!IsFinite3(e)) return false;
  const double hx = e.x / 2, hy = e.y / 2, hz = e.z / 2;
  const double cx = std::cos(hx), sx = std::sin(hx);
  const double cy = std::cos(hy), sy = std::sin(hy);
  const double cz = std::cos(hz), sz = std::sin(hz);
  out = Canonical(Quat{cx * cy * cz + sx * sy * sz, sx * cy * cz - cx * sy * sz, cx * sy * cz + sx * cy * sz, cx * cy * sz - sx * sy * cz});
  return true;
}

inline bool Normalised(const Quat& q, Quat& unit) {
  if (!std::isfinite(q.w) || !std::isfinite(q.x) || !std::isfinite(q.y) || !std::isfinite(q.z)) return false;
  const double n = std::sqrt(q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z);
  if (!(n > 1e-12)) return false;
  unit = Quat{q.w / n, q.x / n, q.y / n, q.z / n};
  return true;
}

// The opposite rotation: the quaternion is first turned to unit length, then its vector part changes sign. False for a quaternion of length 1e-12 or
// less or one that is not finite.
inline bool InvertRotation(const Quat& q, Quat& out) {
  Quat u;
  if (!Normalised(q, u)) return false;
  out = Quat{u.w, -u.x, -u.y, -u.z};
  return true;
}

// Rotating the rotation a by the rotation b: in the fixed frame (local false) b is applied after a, the product b * a; in the frame of a (local true)
// the product a * b. Both are first turned to unit length and the result has the sign of Canonical. False when either has length 1e-12 or less or is not finite.
inline bool RotateRotation(const Quat& a, const Quat& b, bool local, Quat& out) {
  Quat ua, ub;
  if (!Normalised(a, ua) || !Normalised(b, ub)) return false;
  out = Canonical(local ? Hamilton(ua, ub) : Hamilton(ub, ua));
  return true;
}

// The vector v turned by the rotation q (first turned to unit length): v + w t + u x t with u the vector part and t = 2 u x v. False for a quaternion of
// length 1e-12 or less or any number that is not finite.
inline bool RotateVector(const Quat& q, V3 v, V3& out) {
  Quat n;
  if (!Normalised(q, n) || !IsFinite3(v)) return false;
  const V3 u{n.x, n.y, n.z};
  const V3 t = Mul3(Cross3(u, v), 2.0);
  out = Add3(Add3(v, Mul3(t, n.w)), Cross3(u, t));
  return true;
}

// The shortest rotation that turns the coordinate axis `axis` (0 x, 1 y, 2 z) onto the direction `target`. When the target points almost exactly against
// the axis (1 + cosine of the angle below 1e-9) the rotation is a half turn about the next axis (axis + 1 modulo 3). False for an axis outside 0..2, a target
// of length 1e-12 or less or one that is not finite.
inline bool AlignRotationToVector(int axis, V3 target, Quat& out) {
  if (axis < 0 || axis > 2 || !IsFinite3(target)) return false;
  const double len = Len3(target);
  if (!(len > 1e-12)) return false;
  const V3 d = Mul3(target, 1.0 / len);
  const V3 a{axis == 0 ? 1.0 : 0.0, axis == 1 ? 1.0 : 0.0, axis == 2 ? 1.0 : 0.0};
  const double c = Dot3(a, d);
  if (1.0 + c < 1e-9) {
    const int h = (axis + 1) % 3;
    out = Quat{0, h == 0 ? 1.0 : 0.0, h == 1 ? 1.0 : 0.0, h == 2 ? 1.0 : 0.0};
    return true;
  }
  const V3 k = Cross3(a, d);
  Quat q{1.0 + c, k.x, k.y, k.z};
  return Normalised(q, out);
}

// The product a * b of two 4x4 matrices (apply b first, then a). False when an entry is not finite.
inline bool MultiplyMatrices(const M4& a, const M4& b, M4& out) {
  for (double v : a) if (!std::isfinite(v)) return false;
  for (double v : b) if (!std::isfinite(v)) return false;
  M4 r{};
  for (int i = 0; i < 4; ++i)
    for (int j = 0; j < 4; ++j) {
      double sum = 0;
      for (int k = 0; k < 4; ++k) sum += a.at(i * 4 + k) * b.at(k * 4 + j);
      r.at(i * 4 + j) = sum;
    }
  out = r;
  return true;
}

struct Parts {
  V3 translation;
  Quat rotation;
  V3 scale;
};

// Splits a transform made of a scale, then a rotation, then a translation (the matrix is T R S): the translation is the last column, each scale is the
// length of the matching column of the upper 3x3 block, and the rotation is that block with the columns turned to unit length, as a quaternion with the
// sign of Canonical. False when the last row is not exactly 0 0 0 1, a scale is 1e-12 or less, two columns are not square to each other (the dot
// product of two columns above 1e-9 times the product of their lengths), the rotation would be a mirror image (negative determinant) or an entry is not finite.
inline bool SeparateTransform(const M4& m, Parts& out) {
  for (double v : m) if (!std::isfinite(v)) return false;
  if (m[12] != 0 || m[13] != 0 || m[14] != 0 || m[15] != 1) return false;
  const V3 c0{m[0], m[4], m[8]}, c1{m[1], m[5], m[9]}, c2{m[2], m[6], m[10]};
  const double l0 = Len3(c0), l1 = Len3(c1), l2 = Len3(c2);
  if (!(l0 > 1e-12) || !(l1 > 1e-12) || !(l2 > 1e-12)) return false;
  const auto square = [](V3 a, double la, V3 b, double lb) { return std::fabs(Dot3(a, b)) <= 1e-9 * la * lb; };
  if (!square(c0, l0, c1, l1) || !square(c1, l1, c2, l2) || !square(c0, l0, c2, l2)) return false;
  const V3 u0 = Mul3(c0, 1.0 / l0), u1 = Mul3(c1, 1.0 / l1), u2 = Mul3(c2, 1.0 / l2);
  if (Dot3(u0, Cross3(u1, u2)) < 0) return false;
  // rotation matrix entries r<row><column>: column j of the matrix is u<j>
  const double r00 = u0.x, r01 = u1.x, r02 = u2.x, r10 = u0.y, r11 = u1.y, r12 = u2.y, r20 = u0.z, r21 = u1.z, r22 = u2.z;
  // 4 w^2, 4 x^2, 4 y^2, 4 z^2 are these four numbers (each is 4 times the square of the component named); the largest gives the best-conditioned route
  const std::array<double, 4> pivot{1 + r00 + r11 + r22, 1 + r00 - r11 - r22, 1 - r00 + r11 - r22, 1 - r00 - r11 + r22};
  int best = 0;
  for (int k = 1; k < 4; ++k)
    if (pivot.at(k) > pivot.at(best)) best = k;
  const double s = std::sqrt(pivot.at(best)) * 2;
  Quat q;
  switch (best) {
    case 0: q = Quat{s / 4, (r21 - r12) / s, (r02 - r20) / s, (r10 - r01) / s}; break;
    case 1: q = Quat{(r21 - r12) / s, s / 4, (r01 + r10) / s, (r02 + r20) / s}; break;
    case 2: q = Quat{(r02 - r20) / s, (r01 + r10) / s, s / 4, (r12 + r21) / s}; break;
    default: q = Quat{(r10 - r01) / s, (r02 + r20) / s, (r12 + r21) / s, s / 4}; break;
  }
  out.translation = V3{m[3], m[7], m[11]};
  out.rotation = Canonical(q);
  out.scale = V3{l0, l1, l2};
  return true;
}

// The edges of a mesh that are sharp for a threshold angle: for an edge shared by exactly two faces, the angle between the two unit face normals
// (atan2 of the length of their cross product and their dot product, from the winding of each face, which is assumed consistent) is more than `angle`;
// an edge shared by three or more faces is always sharp; an edge of one face only (a boundary) never is. Each edge is listed once as a pair of vertex
// numbers with the smaller first, in ascending order. False for an angle outside 0..pi or not a number, a face with fewer than 3 corners, a vertex number out
// of range, a vertex that is not finite or a face whose normal has length 1e-12 or less.
inline bool SharpEdgesByAngle(const std::vector<V3>& verts, const std::vector<std::vector<int>>& faces, double angle, std::vector<Edge>& out) {
  if (!std::isfinite(angle) || angle < 0 || angle > 3.14159265358979323846) return false;
  for (const V3& v : verts) if (!IsFinite3(v)) return false;
  const int count = static_cast<int>(verts.size());
  std::vector<V3> normals;
  std::map<std::pair<int, int>, std::vector<int>> edge_faces;
  for (std::size_t f = 0; f < faces.size(); ++f) {
    const std::vector<int>& fc = faces.at(f);
    V3 n{0, 0, 0};
    for (std::size_t i = 0; i < fc.size(); ++i) {
      const int i0 = fc.at(i), i1 = fc.at((i + 1) % fc.size());
      if (i0 < 0 || i1 < 0 || i0 >= count || i1 >= count) return false;
      const V3 p = verts.at(static_cast<std::size_t>(i0)), q = verts.at(static_cast<std::size_t>(i1));
      n.x += (p.y - q.y) * (p.z + q.z);
      n.y += (p.z - q.z) * (p.x + q.x);
      n.z += (p.x - q.x) * (p.y + q.y);
      edge_faces[std::make_pair(std::min(i0, i1), std::max(i0, i1))].push_back(static_cast<int>(f));
    }
    if (!(Len3(n) > 1e-12)) return false;
    normals.push_back(n);  // the angle below does not depend on the length of the normals
  }
  std::vector<Edge> res;
  for (const auto& entry : edge_faces) {
    const std::vector<int>& fs = entry.second;
    bool sharp = false;
    if (fs.size() >= 3) {
      sharp = true;
    } else if (fs.size() == 2) {
      const V3 n1 = normals.at(static_cast<std::size_t>(fs[0])), n2 = normals.at(static_cast<std::size_t>(fs[1]));
      sharp = std::atan2(Len3(Cross3(n1, n2)), Dot3(n1, n2)) > angle;
    }
    if (sharp) res.push_back(Edge{entry.first.first, entry.first.second});
  }
  out = res;
  return true;
}

// Adds `cuts` equally spaced points inside every segment of a stroke (the points stay where they were). A closed stroke also gets them between its last
// and its first point, and its first point is not repeated. The result has (n - 1) (cuts + 1) + 1 points for n points of an open stroke and n (cuts + 1)
// for a closed one. False for no points, a closed stroke of one point, cuts outside 0..100 or a point that is not finite.
inline bool SubdivideStroke(const std::vector<V3>& pts, int cuts, bool closed, std::vector<V3>& out) {
  if (pts.empty() || (closed && pts.size() < 2) || cuts < 0 || cuts > 100) return false;
  for (const V3& p : pts) if (!IsFinite3(p)) return false;
  std::vector<V3> r;
  const std::size_t n = pts.size();
  const std::size_t segs = closed ? n : n - 1;
  for (std::size_t i = 0; i < segs; ++i) {
    const V3 a = pts[i], b = pts[(i + 1) % n];
    r.push_back(a);
    for (int k = 1; k <= cuts; ++k) {
      const double t = static_cast<double>(k) / (cuts + 1);
      r.push_back(V3{a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t});
    }
  }
  if (!closed) r.push_back(pts[n - 1]);
  out = r;
  return true;
}

// Repeats a stroke `count` times (the first copy is the stroke itself): copy k is the stroke moved by k times the offset, where with `relative` the offset
// is first multiplied, axis by axis, by the size of the box around the stroke. False for count outside 1..1000, no points or a number that is not finite.
inline bool ArrayStroke(const std::vector<V3>& pts, int count, V3 offset, bool relative, std::vector<std::vector<V3>>& out) {
  if (pts.empty() || count < 1 || count > 1000 || !IsFinite3(offset)) return false;
  for (const V3& p : pts) if (!IsFinite3(p)) return false;
  V3 lo = pts.front(), hi = pts.front();
  for (const V3& p : pts) {
    lo = V3{std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)};
    hi = V3{std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)};
  }
  const V3 step = relative ? V3{offset.x * (hi.x - lo.x), offset.y * (hi.y - lo.y), offset.z * (hi.z - lo.z)} : offset;
  std::vector<std::vector<V3>> r;
  for (int k = 0; k < count; ++k) {
    std::vector<V3> copy;
    for (const V3& p : pts) copy.push_back(Add3(p, Mul3(step, static_cast<double>(k))));
    r.push_back(copy);
  }
  out = r;
  return true;
}

// Smooths a stroke: in each of `steps` passes every point that may move goes the fraction `factor` of the way towards the average of its two neighbours,
// all points moving together from the positions of the previous pass. The end points of an open stroke stay; in a closed stroke the neighbours of the
// last point are the one before and the first. A stroke with fewer than 3 points is unchanged. False for a factor outside 0..1, steps outside 0..1000, no
// points or a point that is not finite.
inline bool SmoothStroke(const std::vector<V3>& pts, double factor, int steps, bool closed, std::vector<V3>& out) {
  if (pts.empty() || !(factor >= 0 && factor <= 1) || steps < 0 || steps > 1000) return false;
  for (const V3& p : pts) if (!IsFinite3(p)) return false;
  std::vector<V3> cur = pts;
  const std::size_t n = cur.size();
  if (n >= 3) {
    for (int s = 0; s < steps; ++s) {
      std::vector<V3> next = cur;
      for (std::size_t i = 0; i < n; ++i) {
        if (!closed && (i == 0 || i == n - 1)) continue;
        const V3 a = cur[(i + n - 1) % n], b = cur[(i + 1) % n];
        const V3 avg = Mul3(Add3(a, b), 0.5);
        next[i] = Add3(cur[i], Mul3(Sub3(avg, cur[i]), factor));
      }
      cur = next;
    }
  }
  out = cur;
  return true;
}

inline double DistanceSquaredToSegment(V3 p, V3 a, V3 b) {
  const V3 ab = Sub3(b, a);
  const double l2 = Dot3(ab, ab);
  if (!(l2 > 0)) return Dot3(Sub3(p, a), Sub3(p, a));
  const double t = std::min(1.0, std::max(0.0, Dot3(Sub3(p, a), ab) / l2));
  const V3 d = Sub3(p, Add3(a, Mul3(ab, t)));
  return Dot3(d, d);
}

// Removes points from a stroke while no removed point is farther than `tolerance` from the line the kept points make: the first and last point are kept;
// between two kept points the point farthest from the segment joining them (the first one when equally far) is kept when its distance is more than the
// tolerance, and the two halves are treated the same way. Order is kept. False for a negative or non-finite tolerance, no points or a point that is not finite.
inline bool SimplifyStroke(const std::vector<V3>& pts, double tolerance, std::vector<V3>& out) {
  if (pts.empty() || !std::isfinite(tolerance) || tolerance < 0) return false;
  for (const V3& p : pts) if (!IsFinite3(p)) return false;
  const std::size_t n = pts.size();
  std::vector<char> keep(n, false);
  keep.at(0) = true;
  keep.at(n - 1) = true;
  std::vector<std::pair<std::size_t, std::size_t>> stack;
  stack.push_back({0, n - 1});
  while (!stack.empty()) {
    const auto [lo, hi] = stack.back();
    stack.pop_back();
    double best = -1;
    std::size_t at = lo;
    for (std::size_t i = lo + 1; i < hi; ++i) {
      const double d = DistanceSquaredToSegment(pts.at(i), pts.at(lo), pts.at(hi));
      if (d > best) {
        best = d;
        at = i;
      }
    }
    if (best > tolerance * tolerance) {
      keep.at(at) = true;
      stack.push_back({lo, at});
      stack.push_back({at, hi});
    }
  }
  std::vector<V3> r;
  for (std::size_t i = 0; i < n; ++i) if (keep.at(i)) r.push_back(pts.at(i));
  out = r;
  return true;
}

}  // namespace dino8::kernel::nodemath_censustwelve
