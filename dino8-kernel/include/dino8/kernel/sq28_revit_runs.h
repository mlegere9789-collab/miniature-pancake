// Small closed-form helpers for duct and pipe runs and beam placement (header only, namespace dino8::kernel::revit_runs): the elevations of a
// duct from any one of them, the end elevation of a run that is sloped up or down, and the offset of a beam section from its placement line for
// the justification choices. Plain numbers in one consistent length unit; nothing here reads a model, a file or a clock.
#pragma once

#include <cmath>

namespace dino8::kernel::revit_runs {

// ---------------------------------------------------------------------------------------------------------------------------
// Duct elevations. A duct of the given section height has a bottom, a middle and a top elevation; middle = bottom + height / 2,
// top = bottom + height. For a round duct the height is its diameter. Any one of the three, given with the height, fixes the others.
enum class ElevationRef { Bottom, Middle, Top };
struct DuctElevations {
  bool ok = false;
  double bottom = 0, middle = 0, top = 0;
};
// Refused (ok = false, all zeros): a height that is not positive or not finite, an elevation that is not finite.
inline DuctElevations ElevationsFromReference(ElevationRef ref, double value, double height) {
  DuctElevations e;
  if (!std::isfinite(value) || !std::isfinite(height) || !(height > 0.0)) return e;
  if (ref == ElevationRef::Bottom) e.bottom = value;
  else if (ref == ElevationRef::Middle) e.bottom = value - height / 2.0;
  else e.bottom = value - height;
  e.middle = e.bottom + height / 2.0;
  e.top = e.bottom + height;
  e.ok = true;
  return e;
}

// ---------------------------------------------------------------------------------------------------------------------------
// A run sloped up or down from its start. The slope is a non-negative rise (or fall) per unit of plan length; sloping up raises the far end by
// slope x plan length, sloping down lowers it by the same. Refused: a plan length that is not positive, a slope that is negative or not finite,
// a start elevation that is not finite.
enum class SlopeDirection { Up, Down };
struct SlopedRun {
  bool ok = false;
  double end_elevation = 0;
  double signed_slope = 0;  // rise over run: positive up, negative down
};
inline SlopedRun SlopeRun(double start_elevation, double plan_length, double slope, SlopeDirection direction) {
  SlopedRun r;
  if (!std::isfinite(start_elevation) || !std::isfinite(plan_length) || !(plan_length > 0.0) || !std::isfinite(slope) || slope < 0.0) return r;
  r.signed_slope = direction == SlopeDirection::Up ? slope : -slope;
  r.end_elevation = start_elevation + r.signed_slope * plan_length;
  r.ok = true;
  return r;
}

// ---------------------------------------------------------------------------------------------------------------------------
// Beam justification: where the section sits relative to the placement line. The section has a width w (horizontal, measured to the right as
// drawn) and a depth d (vertical, up). The result is the position of the section centre relative to the placement line, plus an extra offset.
//   z (vertical): Top = the line runs along the top face (centre at -d/2), Bottom = along the bottom face (centre at +d/2), Center = through the
//                 centre (0), Origin = through the section's own origin, which lies `origin` above the bottom face (centre at d/2 - origin).
//   y (horizontal): Left = the line runs along the left face (centre at +w/2), Right = along the right face (centre at -w/2), Center = 0,
//                 Origin = through the section's own origin, which lies `origin` from the left face (centre at w/2 - origin).
enum class ZJustification { Top, Center, Origin, Bottom };
enum class YJustification { Left, Center, Origin, Right };
struct JustifiedShift {
  bool ok = false;
  double shift = 0;
};
// Refused: a size that is not positive or not finite, an origin or extra offset that is not finite.
inline JustifiedShift ZShift(ZJustification j, double depth, double origin, double extra) {
  JustifiedShift s;
  if (!std::isfinite(depth) || !(depth > 0.0) || !std::isfinite(origin) || !std::isfinite(extra)) return s;
  double base = 0.0;
  if (j == ZJustification::Top) base = -depth / 2.0;
  else if (j == ZJustification::Bottom) base = depth / 2.0;
  else if (j == ZJustification::Origin) base = depth / 2.0 - origin;
  s.shift = base + extra;
  s.ok = true;
  return s;
}
inline JustifiedShift YShift(YJustification j, double width, double origin, double extra) {
  JustifiedShift s;
  if (!std::isfinite(width) || !(width > 0.0) || !std::isfinite(origin) || !std::isfinite(extra)) return s;
  double base = 0.0;
  if (j == YJustification::Left) base = width / 2.0;
  else if (j == YJustification::Right) base = -width / 2.0;
  else if (j == YJustification::Origin) base = width / 2.0 - origin;
  s.shift = base + extra;
  s.ok = true;
  return s;
}
// Both axes at once: the section centre as (dy, dz); the two axes are independent, and either refusal refuses the pair.
struct SectionPlacement {
  bool ok = false;
  double dy = 0, dz = 0;
};
inline SectionPlacement PlaceSection(YJustification yj, ZJustification zj, double width, double depth, double y_origin, double z_origin, double y_extra,
                                     double z_extra) {
  SectionPlacement p;
  const JustifiedShift y = YShift(yj, width, y_origin, y_extra);
  const JustifiedShift z = ZShift(zj, depth, z_origin, z_extra);
  if (!y.ok || !z.ok) return p;
  p.dy = y.shift;
  p.dz = z.shift;
  p.ok = true;
  return p;
}

}  // namespace dino8::kernel::revit_runs
