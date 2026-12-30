// Case types of the census13 family (slab rectangle outlines, composite skins, camera field of view, sun setting and wall inclination).
// Namespace fam_censusthirteen only; the generated tables in data/fam_censusthirteen_data.h use these types.
#pragma once

#include <vector>

namespace fam_censusthirteen {

struct Pt {
  double x;
  double y;
};

// RectangleOutline(a[0], a[1], a[2], a[3]) (kind 0) or RotatedRectangleOutline(a[0..4]) (kind 1) and the four expected vertices in order.
struct OutlineCase {
  const char* label;
  const char* clause;
  int kind;
  double a[5];
  Pt want[4];
  double tol;
};

// A slab from an outline of the same two kinds: thickness, reference plane (0 top, 1 bottom, 2 middle) and its elevation.
struct SlabCase {
  const char* label;
  const char* clause;
  int kind;
  double a[5];
  double thickness;
  int ref;
  double ref_z;
  bool refuse;
  double area;
  double perimeter;
  double volume;
  double top_z;
  double bottom_z;
  double tol;
};

// One step of a composite script: kind 0 add (type -1 = leave the default type), 1 remove, 2 set skin type, 3 set separator line, 4 add a skin whose thickness is left at its default.
struct SkinOp {
  int kind;
  const char* material;
  double thickness;
  int type;
  int index;
  const char* line_type;
  int pen;
  bool want;
};
struct SkinState {
  const char* material;
  double thickness;
  int type;
};
struct LineState {
  const char* line_type;
  int pen;
};
struct CompositeCase {
  const char* label;
  const char* clause;
  std::vector<SkinOp> ops;
  std::vector<SkinState> skins;
  std::vector<LineState> lines;
  double total;
};

// kind 0 HorizontalFov(focal, sensor), 1 VerticalFov(focal, sensor, aspect), 2 VerticalFovFromHorizontal(angle, aspect), 3 HorizontalFovFromVertical(angle, aspect).
struct FovCase {
  const char* label;
  const char* clause;
  int kind;
  double focal;
  double sensor;
  double aspect;
  double angle;
  double want;
  double tol;
};

// A sun setting and the position (declination, equation of time in minutes, hour angle, elevation, azimuth from north clockwise) and the unit
// direction in the model (x, y, z) from the independent Python implementation of the published series, and the elevation and azimuth of a second,
// lower-precision model (the Astronomical Almanac formulas) for a physical cross-check.
struct SunCase {
  const char* label;
  const char* clause;
  int year, month, day;
  double clock, utc_offset;
  bool dst;
  double lat, lon, north;
  double dec, eot, ha, el, az;
  double alm_el, alm_az;
  double dir[3];
  double tol_deg;
  double tol_eot;
  double tol_dir;
  double tol_alm;
};

// DoubleSlantedWall(length, height, bottom, outside, inside) and the expected result.
struct SlantCase {
  const char* label;
  const char* clause;
  double length, height, bottom, outside, inside;
  bool refuse;
  double top, area, volume;
  bool converges;
  double apex;
  double perpendicular;
  double tol;
};

}  // namespace fam_censusthirteen
