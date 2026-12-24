#pragma once

// Closed-form plane geometry behind the model-editing commands of the building-model tools: reflect across a line, turn about a pivot
// (with or without keeping the original), linear and radial arrays, scaling about an origin, offsetting a segment, arcs from a centre
// and ends or from ends and a radius, regular polygons inside or around a circle, the corner of two lines, and snapping a typed length
// or angle to an increment. Plain numbers in one consistent unit system (lengths in model units, angles in degrees, counter-clockwise
// positive). Every function returns false and leaves its result empty when the input cannot give a defined answer; none throws.
//
// Limits fixed here: a length, chord, radius or step shorter than or equal to 1e-9 counts as zero; an array or polygon has at most
// 10000 items; the sine of the angle between two lines must exceed 1e-12 for them to meet in one corner.
#include <cmath>
#include <vector>

#include "dino8/kernel/sq15_bim_calc.h"

namespace dino8::kernel::bim_modify2d {

struct Pt {
  double x = 0;
  double y = 0;
};
struct Seg {
  Pt a;
  Pt b;
};

// The mirror image of p across the straight line through a and b (the order of a and b does not matter). False when a and b are 1e-9 apart or
// less, or any coordinate is not finite.
inline bool MirrorAcrossLine(Pt p, Pt a, Pt b, Pt& out) {
  const double dx = b.x - a.x, dy = b.y - a.y;
  const double len = std::hypot(dx, dy);
  if (!(len > 1e-9) || !std::isfinite(len) || !std::isfinite(p.x) || !std::isfinite(p.y)) return false;
  const double ux = dx / len, uy = dy / len;
  const double t = (p.x - a.x) * ux + (p.y - a.y) * uy;
  out.x = 2.0 * (a.x + t * ux) - p.x;
  out.y = 2.0 * (a.y + t * uy) - p.y;
  return true;
}

// p turned about the pivot c by deg degrees (counter-clockwise positive; any finite angle, a full turn changes nothing).
inline bool RotateAbout(Pt p, Pt c, double deg, Pt& out) {
  if (!std::isfinite(deg)) return false;
  const double r = deg * 3.14159265358979323846 / 180.0;
  const double cs = std::cos(r), sn = std::sin(r);
  const double dx = p.x - c.x, dy = p.y - c.y;
  out.x = c.x + dx * cs - dy * sn;
  out.y = c.y + dx * sn + dy * cs;
  return true;
}

// The points turned about the pivot. With copy the result is the original points followed by their turned copies; without, only the turned points.
inline bool RotateSet(const std::vector<Pt>& pts, Pt c, double deg, bool copy, std::vector<Pt>& out) {
  out.clear();
  if (pts.empty()) return false;
  std::vector<Pt> turned;
  for (const Pt& p : pts) {
    Pt q;
    if (!RotateAbout(p, c, deg, q)) return false;
    turned.push_back(q);
  }
  if (copy) out = pts;
  out.insert(out.end(), turned.begin(), turned.end());
  return true;
}

enum class ArrayAnchor { SecondItem, LastItem };
// Positions of count items (the original first) spaced evenly along the way from `from` to `to`: with SecondItem `to` is where the second item
// goes, with LastItem it is where the last one goes. False for fewer than 2 or more than 10000 items, a non-finite point, or a distance from `from`
// to `to` of 1e-9 or less.
inline bool LinearArray(Pt from, Pt to, int count, ArrayAnchor anchor, std::vector<Pt>& out) {
  out.clear();
  if (count < 2 || count > 10000) return false;
  if (!std::isfinite(from.x) || !std::isfinite(from.y) || !std::isfinite(to.x) || !std::isfinite(to.y)) return false;
  if (!(std::hypot(to.x - from.x, to.y - from.y) > 1e-9)) return false;
  const double div = anchor == ArrayAnchor::LastItem ? static_cast<double>(count - 1) : 1.0;
  const double sx = (to.x - from.x) / div, sy = (to.y - from.y) / div;
  for (int k = 0; k < count; ++k) out.push_back(Pt{from.x + k * sx, from.y + k * sy});
  return true;
}

// count copies of p (the original first) about the centre c. A total angle of magnitude 360 spreads them round the full circle (step total / count);
// any smaller magnitude puts the first at p and the last at p turned by the total (step total / (count - 1)). The sign of the total gives the direction.
// False for fewer than 2 or more than 10000 items, a total of 0, non-finite or beyond 360 in magnitude, or p within 1e-9 of the centre.
inline bool RadialArray(Pt p, Pt c, int count, double total_deg, std::vector<Pt>& out) {
  out.clear();
  if (count < 2 || count > 10000 || !std::isfinite(total_deg)) return false;
  const double mag = std::fabs(total_deg);
  if (!(mag > 0.0) || mag > 360.0) return false;
  if (!(std::hypot(p.x - c.x, p.y - c.y) > 1e-9)) return false;
  const double step = mag == 360.0 ? total_deg / count : total_deg / (count - 1);
  for (int k = 0; k < count; ++k) {
    Pt q;
    RotateAbout(p, c, k * step, q);
    out.push_back(q);
  }
  return true;
}

// Every point scaled about the origin by the factor (a point at the origin stays). False unless the factor is finite and greater than 0.
inline bool ScalePoints(const std::vector<Pt>& pts, Pt origin, double factor, std::vector<Pt>& out) {
  out.clear();
  if (!(factor > 0.0) || !std::isfinite(factor)) return false;
  for (const Pt& p : pts) out.push_back(Pt{origin.x + factor * (p.x - origin.x), origin.y + factor * (p.y - origin.y)});
  return true;
}

// The segment a-b moved parallel to itself by dist, to its left (side 1, looking from a to b) or its right (side -1). With copy the result lists the
// original first, then the offset one. False for a segment of 1e-9 or less, a distance that is not finite and greater than 0, or a side other than 1 and -1.
inline bool OffsetSegments(Pt a, Pt b, double dist, int side, bool copy, std::vector<Seg>& out) {
  out.clear();
  const double dx = b.x - a.x, dy = b.y - a.y;
  const double len = std::hypot(dx, dy);
  if (!(len > 1e-9) || !(dist > 0.0) || !std::isfinite(dist) || (side != 1 && side != -1)) return false;
  const double nx = -dy / len * side * dist, ny = dx / len * side * dist;
  if (copy) out.push_back(Seg{a, b});
  out.push_back(Seg{Pt{a.x + nx, a.y + ny}, Pt{b.x + nx, b.y + ny}});
  return true;
}

struct ArcFromCentre {
  double radius = 0;
  double start_deg = 0;  // direction of the start point from the centre, in (-180, 180]
  double end_deg = 0;    // start_deg + sweep_deg
  double sweep_deg = 0;  // counter-clockwise from the start direction to the end direction, in (0, 360)
  double length = 0;     // radius * sweep in radians
  Pt end_point;          // the point on the circle in the end direction
};
// The counter-clockwise arc about c from the start point s to the direction of e (the radius is the distance c to s; e only gives the end direction).
// False when s or e lies within 1e-9 of the centre, or the two directions are the same (a sweep of 0).
inline bool ArcFromCentreAndEnds(Pt c, Pt s, Pt e, ArcFromCentre& out) {
  const double r = std::hypot(s.x - c.x, s.y - c.y);
  const double re = std::hypot(e.x - c.x, e.y - c.y);
  if (!(r > 1e-9) || !(re > 1e-9)) return false;
  const double k = 180.0 / 3.14159265358979323846;
  const double a0 = std::atan2(s.y - c.y, s.x - c.x) * k;
  const double a1 = std::atan2(e.y - c.y, e.x - c.x) * k;
  double sweep = std::fmod(a1 - a0, 360.0);
  if (sweep < 0.0) sweep += 360.0;
  if (!(sweep > 1e-9)) return false;
  out.radius = r;
  out.start_deg = a0;
  out.end_deg = a0 + sweep;
  out.sweep_deg = sweep;
  out.length = r * sweep / k;
  out.end_point = Pt{c.x + r * std::cos(out.end_deg / k), c.y + r * std::sin(out.end_deg / k)};
  return true;
}

struct ArcFromChord {
  Pt centre;
  double sweep_deg = 0;  // the angle of the shorter arc, in (0, 180]
  double length = 0;
  Pt middle;             // the point of the arc halfway along it
};
// The shorter arc of radius r through s and e that bulges to the left (bulge 1) or the right (bulge -1) of the way from s to e. False for a chord of 1e-9
// or less, a radius that is not finite and greater than 0 or whose diameter is shorter than the chord, or a bulge other than 1 and -1.
inline bool ArcFromEndsAndRadius(Pt s, Pt e, double r, int bulge, ArcFromChord& out) {
  const double dx = e.x - s.x, dy = e.y - s.y;
  const double chord = std::hypot(dx, dy);
  if (!(chord > 1e-9) || !(r > 0.0) || !std::isfinite(r) || (bulge != 1 && bulge != -1)) return false;
  if (2.0 * r < chord) return false;
  const double half = chord / 2.0;
  const double h = std::sqrt(r * r - half * half);
  const double lx = -dy / chord, ly = dx / chord;
  const double mx = (s.x + e.x) / 2.0, my = (s.y + e.y) / 2.0;
  out.centre = Pt{mx - bulge * h * lx, my - bulge * h * ly};
  out.middle = Pt{mx + bulge * (r - h) * lx, my + bulge * (r - h) * ly};
  out.sweep_deg = 2.0 * std::asin(half / r) * 180.0 / 3.14159265358979323846;  // half <= r here (2 r >= chord), so the quotient is at most 1
  out.length = r * out.sweep_deg * 3.14159265358979323846 / 180.0;
  return true;
}

// The corners of the regular n-gon whose corners lie on the circle of radius r about c, the first at direction rot_deg, going counter-clockwise.
// False for n below 3 or above 10000, or a radius or angle that is not finite (radius also greater than 0).
inline bool PolygonInscribed(Pt c, double r, int n, double rot_deg, std::vector<Pt>& out) {
  out.clear();
  if (n < 3 || n > 10000 || !(r > 0.0) || !std::isfinite(r) || !std::isfinite(rot_deg)) return false;
  for (int k = 0; k < n; ++k) {
    const double a = (rot_deg + 360.0 * k / n) * 3.14159265358979323846 / 180.0;
    out.push_back(Pt{c.x + r * std::cos(a), c.y + r * std::sin(a)});
  }
  return true;
}

// The corners of the regular n-gon whose sides all touch the circle of radius r about c, the first side touching it at direction rot_deg; the
// corners follow counter-clockwise, the first lying half a step before that touch direction. Same refusals as PolygonInscribed.
inline bool PolygonCircumscribed(Pt c, double r, int n, double rot_deg, std::vector<Pt>& out) {
  out.clear();
  if (n < 3 || n > 10000 || !(r > 0.0) || !std::isfinite(r) || !std::isfinite(rot_deg)) return false;
  const double rr = r / std::cos(3.14159265358979323846 / n);
  for (int k = 0; k < n; ++k) {
    const double a = (rot_deg - 180.0 / n + 360.0 * k / n) * 3.14159265358979323846 / 180.0;
    out.push_back(Pt{c.x + rr * std::cos(a), c.y + rr * std::sin(a)});
  }
  return true;
}

struct Corner {
  Pt point;
  double ta = 0;  // where the corner lies along the first segment: 0 at a0, 1 at a1 (outside 0..1: that segment has to be extended)
  double tb = 0;  // the same along the second segment
};
// The point where the lines through a0-a1 and b0-b1 meet. False when either segment is 1e-9 long or less, or the sine of the angle between the lines
// is 1e-12 or less (parallel or the same line).
inline bool CornerOfSegments(Pt a0, Pt a1, Pt b0, Pt b1, Corner& out) {
  const double ax = a1.x - a0.x, ay = a1.y - a0.y, bx = b1.x - b0.x, by = b1.y - b0.y;
  const double la = std::hypot(ax, ay), lb = std::hypot(bx, by);
  if (!(la > 1e-9) || !(lb > 1e-9)) return false;
  const double cr = ax * by - ay * bx;
  if (!(std::fabs(cr) > 1e-12 * la * lb)) return false;
  const double wx = b0.x - a0.x, wy = b0.y - a0.y;
  out.ta = (wx * by - wy * bx) / cr;
  out.tb = (wx * ay - wy * ax) / cr;
  out.point = Pt{a0.x + out.ta * ax, a0.y + out.ta * ay};
  return true;
}

// The multiple of inc nearest to v (a tie goes to the larger magnitude). False unless inc is finite and greater than 0 and v is finite.
inline bool SnapLength(double v, double inc, double& out) {
  if (!(inc > 0.0) || !std::isfinite(inc) || !std::isfinite(v)) return false;
  out = std::round(v / inc) * inc;
  return true;
}

// The multiple of inc degrees nearest to the angle (a tie goes to the larger magnitude), brought into [0, 360). False unless inc is in (0, 360] and the angle finite.
inline bool SnapAngle(double deg, double inc, double& out) {
  if (!(inc > 0.0) || inc > 360.0 || !std::isfinite(deg)) return false;
  double s = std::fmod(std::round(deg / inc) * inc, 360.0);
  if (s < 0.0) s += 360.0;
  out = s;
  return true;
}

// A curtain-grid layout whose panels are as many as fit with each panel at least min_spacing wide (never fewer than one panel), all of equal width.
// A quotient length / min_spacing within 1e-9 (relative to max(1, quotient)) of a whole number counts as that number. The result is CurtainGridLines
// of that many equal panels, so its refusals apply too, and a min_spacing that is not above 0 or gives more than a million panels is refused.
inline sq15::GridResult CurtainGridMinSpacing(double length, double height, double min_spacing, double angle_deg) {
  sq15::GridSpec spec;
  spec.rule = sq15::GridRule::FixedNumber;
  spec.angle_deg = angle_deg;
  if (!(min_spacing > 0.0) || !(length / min_spacing <= 1e6)) {
    sq15::GridResult bad;
    bad.error = "the minimum spacing must be positive";
    return bad;
  }
  double q = length / min_spacing;
  const double rq = std::round(q);
  if (std::fabs(q - rq) <= 1e-9 * (q > 1.0 ? q : 1.0)) q = rq;
  const double n = std::floor(q);
  spec.value = n < 1.0 ? 1.0 : n;
  return sq15::CurtainGridLines(length, height, spec);
}

}  // namespace dino8::kernel::bim_modify2d
