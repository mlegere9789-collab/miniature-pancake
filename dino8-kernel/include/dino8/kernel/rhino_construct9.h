#pragma once

// Closed-form plane constructions behind the curve drawing options of the Rhino-style tools: a star by two radii, an ellipse by one axis and the end
// of the other, an ellipse by its two foci and a point, a circle and a rectangle standing upright on the construction plane, and a circle fitted
// to a cloud of points. Plain numbers in one consistent unit system (lengths in model units, angles in degrees, counter-clockwise positive).
// Every function returns false and leaves its result empty when the input cannot give a defined answer; none throws.
//
// Limits fixed here: a length shorter than or equal to 1e-9 counts as zero; a star has at most 10000 points; a fitted circle needs at least
// three points whose scatter about their mean is not (nearly) a straight line (determinant at most 1e-12 of the squared spread).
#include <cmath>
#include <vector>

namespace dino8::kernel::rhino_construct {

struct Q2 {
  double x = 0;
  double y = 0;
};

struct Q3 {
  double x = 0;
  double y = 0;
  double z = 0;
};

// The 2 n corners of a star with n points: the outer corners lie on the circle of radius r_outer about c, the first in the direction rot_deg, the
// others every 360 / n degrees counter-clockwise; between two outer corners, half a step further round, lies an inner corner on the circle of radius
// r_inner. The list runs outer, inner, outer, inner and so on. False for n below 3 or above 10000, a radius that is not finite and greater than 0, or
// an angle or centre that is not finite.
inline bool StarCorners(Q2 c, double r_outer, double r_inner, int n, double rot_deg, std::vector<Q2>& out) {
  out.clear();
  if (n < 3 || n > 10000 || !(r_outer > 0.0) || !std::isfinite(r_outer) || !(r_inner > 0.0) || !std::isfinite(r_inner)) return false;
  if (!std::isfinite(rot_deg) || !std::isfinite(c.x) || !std::isfinite(c.y)) return false;
  for (int k = 0; k < n; ++k) {
    const double a0 = (rot_deg + 360.0 * k / n) * 3.14159265358979323846 / 180.0;
    const double a1 = (rot_deg + 360.0 * (k + 0.5) / n) * 3.14159265358979323846 / 180.0;
    out.push_back(Q2{c.x + r_outer * std::cos(a0), c.y + r_outer * std::sin(a0)});
    out.push_back(Q2{c.x + r_inner * std::cos(a1), c.y + r_inner * std::sin(a1)});
  }
  return true;
}

struct EllipseFrame {
  Q2 centre;
  double semi_first = 0;   // half the length along the first direction
  double semi_second = 0;  // half the length along the second direction
  Q2 first_dir;            // unit direction of the first axis
  Q2 second_dir;           // unit direction of the second axis, square to the first, on the side of the second axis end point
};

// The ellipse whose first axis runs from a to b and whose second axis reaches the point q: the centre is the middle of a and b, the first half axis is
// half the distance a to b, the second half axis is the distance of q from the straight line through a and b, and the second direction points from
// that line towards q. False when a and b are 1e-9 apart or less, or q is 1e-9 from the line or nearer, or a coordinate is not finite.
inline bool EllipseFromAxisAndSide(Q2 a, Q2 b, Q2 q, EllipseFrame& out) {
  out = EllipseFrame{};
  const double dx = b.x - a.x, dy = b.y - a.y;
  const double len = std::hypot(dx, dy);
  if (!(len > 1e-9)) return false;
  const double ex = dx / len, ey = dy / len;
  const double side = (q.x - a.x) * -ey + (q.y - a.y) * ex;
  // A coordinate that is not a number makes len or side not a number, and an infinite one makes side infinite or not a number: both fail here.
  if (!(std::fabs(side) > 1e-9) || !std::isfinite(side)) return false;
  const double sgn = std::copysign(1.0, side);
  out.centre = Q2{(a.x + b.x) / 2.0, (a.y + b.y) / 2.0};
  out.semi_first = len / 2.0;
  out.semi_second = std::fabs(side);
  out.first_dir = Q2{ex, ey};
  out.second_dir = Q2{-ey * sgn, ex * sgn};
  return true;
}

struct FociEllipse {
  Q2 centre;
  double semi_major = 0;
  double semi_minor = 0;
  Q2 major_dir;  // unit direction from the first focus to the second (the world x axis when the two foci coincide)
};

// The ellipse with foci f1 and f2 that passes through p: the major half axis is half the sum of the distances from p to the foci, the focal half
// distance is half the distance f1 to f2, and the minor half axis is the square root of the difference of their squares. False when the major half axis does not exceed the
// focal half distance by more than 1e-9 (p on the segment between the foci or between them and the ellipse of no width), or a coordinate is not finite.
inline bool EllipseFromFoci(Q2 f1, Q2 f2, Q2 p, FociEllipse& out) {
  out = FociEllipse{};
  const double c = std::hypot(f2.x - f1.x, f2.y - f1.y) / 2.0;
  const double a = (std::hypot(p.x - f1.x, p.y - f1.y) + std::hypot(p.x - f2.x, p.y - f2.y)) / 2.0;
  // A coordinate that is not a number makes a or c not a number (the comparison fails); an infinite point gives an infinite a.
  if (!std::isfinite(a) || !(a - c > 1e-9)) return false;
  out.centre = Q2{(f1.x + f2.x) / 2.0, (f1.y + f2.y) / 2.0};
  out.semi_major = a;
  out.semi_minor = std::sqrt((a - c) * (a + c));
  out.major_dir = c > 1e-12 ? Q2{(f2.x - f1.x) / (2.0 * c), (f2.y - f1.y) / (2.0 * c)} : Q2{1.0, 0.0};
  return true;
}

struct UprightFrame {
  Q3 across;  // unit direction along the plane of the shape, square to up
  Q3 up;      // unit up direction
  Q3 normal;  // across x up, the unit normal of the plane that the shape lies in
};

// The plane that stands upright on a construction plane with the up direction `up`, running along `direction`: `across` is the part of `direction`
// square to up (turned to a unit vector), `up` the unit up vector, `normal` their cross product (across x up). False for a zero or non-finite up vector or
// direction, or a direction along up (its part square to up shorter than 1e-9 of its length).
inline bool UprightFrameOf(Q3 direction, Q3 up, UprightFrame& out) {
  const double ul = std::sqrt(up.x * up.x + up.y * up.y + up.z * up.z);
  const double dl = std::sqrt(direction.x * direction.x + direction.y * direction.y + direction.z * direction.z);
  const Q3 u{up.x / ul, up.y / ul, up.z / ul};
  const double along = direction.x * u.x + direction.y * u.y + direction.z * u.z;
  const Q3 s{direction.x - along * u.x, direction.y - along * u.y, direction.z - along * u.z};
  const double sl = std::sqrt(s.x * s.x + s.y * s.y + s.z * s.z);
  // A zero up vector gives u = 0/0, a component that is not a number or infinite makes u or s not a number, and a zero direction gives sl = 0: every one of
  // these fails the comparison below (a comparison with a NaN is false).
  if (!(sl > 1e-9 * dl)) return false;
  out.across = Q3{s.x / sl, s.y / sl, s.z / sl};
  out.up = u;
  out.normal = Q3{out.across.y * u.z - out.across.z * u.y, out.across.z * u.x - out.across.x * u.z, out.across.x * u.y - out.across.y * u.x};
  return true;
}

// The circle of the given radius about c that stands upright and runs along `direction`: its plane is the one of UprightFrameOf(direction, up); the
// circle's lowest and highest points are c -/+ radius * up and its two ends along the plane are c -/+ radius * across. False for a radius that is not finite
// and greater than 0, a non-finite centre, or whatever UprightFrameOf refuses.
inline bool UprightCircle(Q3 c, double radius, Q3 direction, Q3 up, UprightFrame& frame, Q3& highest, Q3& far_end) {
  frame = UprightFrame{};
  highest = Q3{};
  far_end = Q3{};
  if (!(radius > 0.0) || !std::isfinite(radius) || !std::isfinite(c.x + c.y + c.z)) return false;
  if (!UprightFrameOf(direction, up, frame)) return false;
  highest = Q3{c.x + radius * frame.up.x, c.y + radius * frame.up.y, c.z + radius * frame.up.z};
  far_end = Q3{c.x + radius * frame.across.x, c.y + radius * frame.across.y, c.z + radius * frame.across.z};
  return true;
}

// The four corners, in order, of the rectangle that stands on the segment a to b: a, b, then b and a moved by `height` along the part of `up` that
// is square to the segment (so the figure is a true rectangle; a negative height goes the other way). False for a segment of 1e-9 or less, an up vector
// that is zero or along the segment (its part square to the segment shorter than 1e-9 of its length), or a height that is zero or not finite.
inline bool UprightRectangle(Q3 a, Q3 b, double height, Q3 up, std::vector<Q3>& out) {
  out.clear();
  const double dx = b.x - a.x, dy = b.y - a.y, dz = b.z - a.z;
  const double len = std::sqrt(dx * dx + dy * dy + dz * dz);
  const double ul = std::sqrt(up.x * up.x + up.y * up.y + up.z * up.z);
  if (!(len > 1e-9) || !std::isfinite(height) || height == 0.0) return false;
  const Q3 e{dx / len, dy / len, dz / len};
  const double along = (up.x * e.x + up.y * e.y + up.z * e.z);
  const Q3 s{up.x - along * e.x, up.y - along * e.y, up.z - along * e.z};
  const double sl = std::sqrt(s.x * s.x + s.y * s.y + s.z * s.z);
  // A zero up vector gives sl = 0, and a component of a, b or up that is not a number or infinite makes len or sl not a number: all fail this comparison.
  if (!(sl > 1e-9 * ul)) return false;
  const Q3 w{height * s.x / sl, height * s.y / sl, height * s.z / sl};
  out.push_back(a);
  out.push_back(b);
  out.push_back(Q3{b.x + w.x, b.y + w.y, b.z + w.z});
  out.push_back(Q3{a.x + w.x, a.y + w.y, a.z + w.z});
  return true;
}

// The circle that best fits the points in the algebraic least-squares sense (minimising the sum over the points of (|p - centre|^2 - r^2)^2): the
// centre and radius solve the two normal equations of the points taken relative to their mean. False for fewer than three points, a coordinate that is not
// finite (it makes the sums, and so the determinant, not a number, and the comparison below fails), or points that lie (nearly) on one straight line, where the determinant of the normal equations is at most 1e-12 of the squared spread.
inline bool FitCircle(const std::vector<Q2>& pts, Q2& centre, double& radius) {
  centre = Q2{};
  radius = 0.0;
  const size_t n = pts.size();
  if (n < 3) return false;
  double mx = 0.0, my = 0.0;
  for (const Q2& p : pts) {
    mx += p.x;
    my += p.y;
  }
  mx /= static_cast<double>(n);
  my /= static_cast<double>(n);
  double suu = 0, suv = 0, svv = 0, suuu = 0, svvv = 0, suvv = 0, svuu = 0;
  for (const Q2& p : pts) {
    const double u = p.x - mx, v = p.y - my;
    suu += u * u;
    suv += u * v;
    svv += v * v;
    suuu += u * u * u;
    svvv += v * v * v;
    suvv += u * v * v;
    svuu += v * u * u;
  }
  const double det = suu * svv - suv * suv;
  const double spread = suu + svv;
  if (!(std::fabs(det) > 1e-12 * spread * spread)) return false;
  const double rx = 0.5 * (suuu + suvv), ry = 0.5 * (svvv + svuu);
  const double uc = (rx * svv - ry * suv) / det;
  const double vc = (ry * suu - rx * suv) / det;
  const double r2 = uc * uc + vc * vc + spread / static_cast<double>(n);
  centre = Q2{mx + uc, my + vc};
  radius = std::sqrt(r2);
  return true;
}

}  // namespace dino8::kernel::rhino_construct
