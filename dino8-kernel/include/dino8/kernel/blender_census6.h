// Small colour, texture-coordinate and alignment functions behind the Blender census rows of the CENSUS6 batch.  Every function is a closed formula
// that the tests of tests/extra/fam_blender_census6_tests.cpp pin against an independent oracle (tools/xo/family_harness/gen_blender_census6.py).
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <vector>

#include "dino8/kernel/render_math.h"

namespace dino8::kernel::blendercensus6 {

using rendermath::Rgb;
using rendermath::Vec3;

// ---- Combine and separate a colour with an alpha channel ------------------------------------------------------------------------
// A colour with four channels.  Combining stores the four numbers as given (alpha 1 when it is left out) and separating returns them unchanged; neither limits a channel to 0..1.
struct Rgba {
  double r = 0.0, g = 0.0, b = 0.0, a = 1.0;
};
inline Rgba CombineRgba(double r, double g, double b, double a = 1.0) { return {r, g, b, a}; }
inline void SeparateRgba(const Rgba& c, double* r, double* g, double* b, double* a) {
  *r = c.r;
  *g = c.g;
  *b = c.b;
  *a = c.a;
}

// ---- Piecewise-linear curves -----------------------------------------------------------------------------------------------------
struct CurvePoint {
  double x = 0.0, y = 0.0;
};

// Value of the curve through the points (x strictly increasing) at x: straight lines between neighbouring points, the first y before the first point and the last y after the last
// point; a curve with no points is the identity (y = x).  Throws std::invalid_argument when a coordinate is not finite or the x values are not strictly increasing.
inline double CurveValue(const std::vector<CurvePoint>& pts, double x) {
  for (std::size_t i = 0; i < pts.size(); ++i) {
    if (!std::isfinite(pts[i].x) || !std::isfinite(pts[i].y)) throw std::invalid_argument("dino8::kernel::blendercensus6::CurveValue: a point is not finite");
    if (i > 0 && !(pts[i].x > pts[i - 1].x)) throw std::invalid_argument("dino8::kernel::blendercensus6::CurveValue: x values must be strictly increasing");
  }
  if (pts.empty()) return x;
  if (x <= pts.front().x) return pts.front().y;
  if (x >= pts.back().x) return pts.back().y;
  std::size_t hi = 1;
  while (pts[hi].x < x) ++hi;
  const CurvePoint& p = pts[hi - 1];
  const CurvePoint& q = pts[hi];
  return p.y + (q.y - p.y) * ((x - p.x) / (q.x - p.x));
}

// Colour curves: every channel goes through the combined curve first and then through its own curve; the result is mixed with the input colour by `fac` (0 the input, 1 the curved colour).
struct RgbCurves {
  std::vector<CurvePoint> combined, red, green, blue;
};
inline Rgb ApplyRgbCurves(const RgbCurves& c, const Rgb& in, double fac) {
  const Rgb curved{CurveValue(c.red, CurveValue(c.combined, in.r)), CurveValue(c.green, CurveValue(c.combined, in.g)), CurveValue(c.blue, CurveValue(c.combined, in.b))};
  return rendermath::Lerp(in, curved, fac);
}

// Vector curves: every component goes through its own curve; the result is mixed with the input vector by `fac`.
struct VectorCurves {
  std::vector<CurvePoint> x, y, z;
};
inline Vec3 ApplyVectorCurves(const VectorCurves& c, const Vec3& in, double fac) {
  const Vec3 curved{CurveValue(c.x, in.x), CurveValue(c.y, in.y), CurveValue(c.z, in.z)};
  return {rendermath::Lerp(in.x, curved.x, fac), rendermath::Lerp(in.y, curved.y, fac), rendermath::Lerp(in.z, curved.z, fac)};
}

// ---- Texture coordinate changes --------------------------------------------------------------------------------------------------
// The point a texture is read at after the coordinates were moved by `offset`, scaled component by component by `scale` about the origin, or turned by `angle` radians about the Z axis
// (counter-clockwise seen from +Z, Z unchanged).
inline Vec3 TranslateCoords(const Vec3& p, const Vec3& offset) { return {p.x + offset.x, p.y + offset.y, p.z + offset.z}; }
inline Vec3 ScaleCoords(const Vec3& p, const Vec3& scale) { return {p.x * scale.x, p.y * scale.y, p.z * scale.z}; }
inline Vec3 RotateCoordsZ(const Vec3& p, double angle) {
  const double c = std::cos(angle), s = std::sin(angle);
  return {c * p.x - s * p.y, s * p.x + c * p.y, p.z};
}

// ---- Align objects on one axis ---------------------------------------------------------------------------------------------------
// Each object is the interval [lo, hi] it covers along the axis.  AlignSide picks the part of an object that is moved: its low end, its middle or its high end.  AlignTarget picks the
// place it is moved to: the same part of the whole selection (the lowest low end, the middle of the whole extent, the highest high end), the same part of the active object, or the cursor.
// The result is the shift to add to every object.  Throws std::invalid_argument for an empty list, an interval with lo above hi or not finite, an active index past the end when the
// target is the active object, and a cursor that is not finite when the target is the cursor.
enum class AlignSide { Negative, Center, Positive };
enum class AlignTarget { Selection, Active, Cursor };
struct Interval {
  double lo = 0.0, hi = 0.0;
};
inline double SidePosition(const Interval& v, AlignSide side) {
  if (side == AlignSide::Negative) return v.lo;
  if (side == AlignSide::Positive) return v.hi;
  return 0.5 * (v.lo + v.hi);
}
inline std::vector<double> AlignShifts(const std::vector<Interval>& items, AlignSide side, AlignTarget target, std::size_t active, double cursor) {
  if (items.empty()) throw std::invalid_argument("dino8::kernel::blendercensus6::AlignShifts: no objects");
  double lowest = items[0].lo, highest = items[0].hi;
  for (const Interval& v : items) {
    if (!std::isfinite(v.lo) || !std::isfinite(v.hi) || !(v.lo <= v.hi)) throw std::invalid_argument("dino8::kernel::blendercensus6::AlignShifts: bad interval");
    lowest = std::min(lowest, v.lo);
    highest = std::max(highest, v.hi);
  }
  double place = 0.0;
  if (target == AlignTarget::Active) {
    if (active >= items.size()) throw std::invalid_argument("dino8::kernel::blendercensus6::AlignShifts: active index past the end");
    place = SidePosition(items[active], side);
  } else if (target == AlignTarget::Cursor) {
    if (!std::isfinite(cursor)) throw std::invalid_argument("dino8::kernel::blendercensus6::AlignShifts: cursor is not finite");
    place = cursor;
  } else {
    place = SidePosition(Interval{lowest, highest}, side);
  }
  std::vector<double> shifts;
  shifts.reserve(items.size());
  for (const Interval& v : items) shifts.push_back(place - SidePosition(v, side));
  return shifts;
}

}  // namespace dino8::kernel::blendercensus6
