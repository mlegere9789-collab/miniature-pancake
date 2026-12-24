#pragma once

// Drafting geometry of the 2D kernel (header only, namespace dino8::kernel::cad2d::sq11), written from the mathematics of each operation:
//  * a spiral or helix from a base and a top radius (a point on a circle whose radius changes linearly with the height);
//  * 3D rectangular and polar arrays of a whole selection (translations along the UCS axes, rotation about an axis, Rodrigues' formula);
//  * offsetting an open polyline by a distance on one side with extended, filleted or chamfered corners (OFFSETGAPTYPE), the default
//    distance variable OFFSETDIST and the distance and side of a through point;
//  * mirroring text with the MIRRTEXT switch (reflection of the text frame);
//  * the objects a new linear dimension produces under DIMASSOC, and whether they follow their geometry;
//  * regular polygons with the default side count POLYSIDES;
//  * angles typed at an angle prompt (units, DMS, bearings, ANGBASE and ANGDIR), the angle of a dragged cursor and rotating points;
//  * rotating the coordinate system about one of its axes by the default angle UCSAXISANG.

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

#include "dino8/kernel/cad2d_geom.h"
#include "dino8/kernel/cad2d_sysvars.h"

namespace dino8::kernel::cad2d::sq11 {

// ===========================================================================================================================
// Spiral and helix.
constexpr int kMaxHelixTurns = 500;
constexpr int kHelixSamplesPerTurn = 32;

struct HelixSpec {
  V3 centre;                       // centre of the base circle
  double base_size = 1, top_size = 1;  // radius, or diameter when sizes_are_diameters
  bool sizes_are_diameters = false;
  bool has_axis_end = false;       // the axis runs from the centre to axis_end; otherwise it is the Z axis and `height` is signed along it
  V3 axis_end;
  double height = 0;
  bool by_turn_height = false;     // the number of turns is height / turn_height instead of `turns`
  double turns = 1;
  double turn_height = 1;
  bool clockwise = false;          // twist seen from the top of the axis looking back at the base
};

// The curve as points at equal steps of the parameter t in 0..1: radius r0 + (r1 - r0) t, angle +-2 pi turns t about the axis, height h t
// along it. Empty (with err) for a size that is not positive, a number of turns that is not positive or above 500, a turn height that is
// not positive or a height of zero when the turns are to come from the turn height.
inline std::vector<V3> HelixPoints(const HelixSpec& h, std::string* err = nullptr) {
  std::vector<V3> out;
  auto fail = [&](const char* m) { if (err) *err = m; return out; };
  const double k = h.sizes_are_diameters ? 0.5 : 1.0;
  const double r0 = k * h.base_size, r1 = k * h.top_size;
  if (!(r0 > 0) || !(r1 > 0)) return fail("the base and top size must be positive");
  V3 w{0, 0, 1};
  double height = h.height;
  if (h.has_axis_end) {
    const V3 d = h.axis_end - h.centre;
    height = Len(d);
    if (height > 1e-12) w = (1.0 / height) * d;
  }
  double turns = h.turns;
  if (h.by_turn_height) {
    if (!(h.turn_height > 0)) return fail("the turn height must be positive");
    if (std::fabs(height) < 1e-12) return fail("a turn height needs a height");
    turns = std::fabs(height) / h.turn_height;
  }
  if (!(turns > 0) || turns > kMaxHelixTurns) return fail("the number of turns must be above 0 and at most 500");
  V3 u = V3{1, 0, 0} - Dot(V3{1, 0, 0}, w) * w;
  if (Len(u) < 1e-9) u = V3{0, 1, 0} - Dot(V3{0, 1, 0}, w) * w;
  u = (1.0 / Len(u)) * u;
  const V3 v = Cross(w, u);
  const int n = static_cast<int>(std::ceil(turns * kHelixSamplesPerTurn)) + 1;
  const double sign = h.clockwise ? -1.0 : 1.0;
  for (int i = 0; i < n; ++i) {
    const double t = static_cast<double>(i) / (n - 1);
    const double r = r0 + (r1 - r0) * t;
    const double th = sign * 2.0 * kPi * turns * t;
    out.push_back(h.centre + (r * std::cos(th)) * u + (r * std::sin(th)) * v + (height * t) * w);
  }
  return out;
}

// ===========================================================================================================================
// 3D arrays of a selection treated as one element.
struct ArrayRect3dSpec {
  int rows = 1, cols = 1, levels = 1;               // rows along the UCS Y axis, columns along X, levels along Z
  double row_distance = 0, col_distance = 0, level_distance = 0;  // signed spacing
  Ucs ucs;
};
using Selection = std::vector<V3>;

// The copies, level by level, row by row, column by column: copy (level l, row r, column c) is the whole selection moved by
// c x col_distance along X, r x row_distance along Y and l x level_distance along Z. The first copy is the original.
inline std::vector<Selection> ArrayRect3d(const Selection& sel, const ArrayRect3dSpec& sp, std::string* err = nullptr) {
  std::vector<Selection> out;
  auto fail = [&](const char* m) { if (err) *err = m; return out; };
  if (sel.empty()) return fail("nothing selected");
  if (sp.rows < 1 || sp.cols < 1 || sp.levels < 1) return fail("rows, columns and levels must be at least 1");
  for (int l = 0; l < sp.levels; ++l)
    for (int r = 0; r < sp.rows; ++r)
      for (int c = 0; c < sp.cols; ++c) {
        const V3 shift = (c * sp.col_distance) * sp.ucs.x + (r * sp.row_distance) * sp.ucs.y + (l * sp.level_distance) * sp.ucs.z;
        Selection copy;
        for (const V3& p : sel) copy.push_back(p + shift);
        out.push_back(copy);
      }
  return out;
}

struct ArrayPolar3dSpec {
  int count = 2;           // items including the original
  double angle_deg = 360;  // spread over this angle (signed: positive counter-clockwise about the axis direction a to b)
  bool rotate = true;      // the items turn with the array; otherwise each is only moved, keeping its orientation
  V3 a, b;                 // two points of the axis
};

// Item k is the selection rotated by k x step about the axis a to b, with step = angle / count for a full circle and angle / (count - 1)
// otherwise. Without rotation each item is the selection moved by the displacement of the centre of its bounding box.
inline std::vector<Selection> ArrayPolar3d(const Selection& sel, const ArrayPolar3dSpec& sp, std::string* err = nullptr) {
  std::vector<Selection> out;
  auto fail = [&](const char* m) { if (err) *err = m; return out; };
  if (sel.empty()) return fail("nothing selected");
  if (sp.count < 1) return fail("the item count must be at least 1");
  const V3 d = sp.b - sp.a;
  if (Len(d) < 1e-12) return fail("the two axis points coincide");
  const V3 au = (1.0 / Len(d)) * d;
  double step = 0;
  if (sp.count > 1) {
    if (sp.angle_deg == 0) return fail("the angle is zero");
    step = std::fabs(std::fabs(sp.angle_deg) - 360.0) < 1e-9 ? sp.angle_deg / sp.count : sp.angle_deg / (sp.count - 1);
  }
  V3 lo = sel[0], hi = sel[0];
  for (const V3& p : sel) {
    lo = {std::min(lo.x, p.x), std::min(lo.y, p.y), std::min(lo.z, p.z)};
    hi = {std::max(hi.x, p.x), std::max(hi.y, p.y), std::max(hi.z, p.z)};
  }
  const V3 ref = 0.5 * (lo + hi);
  for (int k = 0; k < sp.count; ++k) {
    Selection item;
    const V3 shift = RotateAbout(ref, sp.a, au, k * step) - ref;
    for (const V3& p : sel) item.push_back(sp.rotate ? RotateAbout(p, sp.a, au, k * step) : p + shift);
    out.push_back(item);
  }
  return out;
}

// ===========================================================================================================================
// Offset of an open polyline.

// The default distance: OFFSETDIST when it is 0 or more, otherwise (any negative value) the distance of the through point.
inline double ResolveOffsetDistance(const sv::Store& s, double through_point_distance) {
  const double d = s.Num("OFFSETDIST");
  return d >= 0 ? d : through_point_distance;
}

// The distance from q to the nearest segment of the polyline and the side of that segment it lies on (+1 left of the direction of travel,
// -1 right, 0 on its line). False for fewer than two points.
inline bool NearestSegmentOffset(const std::vector<P2>& pts, P2 q, double& dist, int& side) {
  if (pts.size() < 2) return false;
  double best = 1e300;
  for (size_t i = 0; i + 1 < pts.size(); ++i) {
    const P2 a = pts[i], b = pts[i + 1];
    const double dx = b.x - a.x, dy = b.y - a.y, l2 = dx * dx + dy * dy;
    double t = l2 > 0 ? ((q.x - a.x) * dx + (q.y - a.y) * dy) / l2 : 0.0;
    t = std::max(0.0, std::min(1.0, t));
    const double d = std::hypot(q.x - (a.x + t * dx), q.y - (a.y + t * dy));
    if (d < best) {
      best = d;
      const double cr = dx * (q.y - a.y) - dy * (q.x - a.x);
      side = cr > 1e-12 ? 1 : (cr < -1e-12 ? -1 : 0);
    }
  }
  dist = best;
  return true;
}

// Offsets the polyline `pts` (two or more points, no reversal of direction) by `dist` (0 or more) to the left (side +1) or right (side -1)
// of its direction. Where the offset segments of a corner meet they are cut at the crossing point (refused when the crossing lies off an
// offset segment, i.e. the distance is too large for the corner). Where they leave a gap (the outside of a turn) `gap_type` closes it:
// 0 extends both to their crossing point, 1 joins them by an arc of radius `dist` about the corner (a bulge on the first end), 2 by a
// straight chamfer line between the two ends.
inline bool OffsetOpenPolyline(const std::vector<P2>& pts, double dist, int side, int gap_type, std::vector<PlineVertex>& out) {
  if (pts.size() < 2 || !(dist >= 0) || (side != 1 && side != -1) || gap_type < 0 || gap_type > 2) return false;
  const size_t ns = pts.size() - 1;
  std::vector<P2> d(ns), a(ns), b(ns);
  std::vector<double> len(ns);
  for (size_t i = 0; i < ns; ++i) {
    const double dx = pts[i + 1].x - pts[i].x, dy = pts[i + 1].y - pts[i].y;
    len[i] = std::hypot(dx, dy);
    if (len[i] < 1e-12) return false;
    d[i] = {dx / len[i], dy / len[i]};
    const P2 off{-d[i].y * side * dist, d[i].x * side * dist};
    a[i] = {pts[i].x + off.x, pts[i].y + off.y};
    b[i] = {pts[i + 1].x + off.x, pts[i + 1].y + off.y};
  }
  std::vector<PlineVertex> r;
  r.push_back({a[0], 0.0});
  for (size_t j = 1; j < ns; ++j) {
    const P2 d0 = d[j - 1], d1 = d[j];
    const double cross = d0.x * d1.y - d0.y * d1.x, dot = d0.x * d1.x + d0.y * d1.y;
    if (std::fabs(cross) < 1e-12) {
      if (dot < 0) return false;
      r.push_back({b[j - 1], 0.0});
      continue;
    }
    // crossing of the two offset lines: a[j-1] + t d0 = a[j] + s d1
    const double rx = a[j].x - a[j - 1].x, ry = a[j].y - a[j - 1].y;
    const double t = (rx * d1.y - ry * d1.x) / cross;
    const double s = (rx * d0.y - ry * d0.x) / cross;
    const P2 x{a[j - 1].x + t * d0.x, a[j - 1].y + t * d0.y};
    if (side * cross > 0) {  // inside of the turn: the offset segments cross
      if (t < -1e-9 || t > len[j - 1] + 1e-9 || s < -1e-9 || s > len[j] + 1e-9) return false;
      r.push_back({x, 0.0});
    } else if (gap_type == 0) {
      r.push_back({x, 0.0});
    } else if (gap_type == 1) {
      const double turn = std::atan2(std::fabs(cross), dot);
      r.push_back({b[j - 1], (cross > 0 ? 1.0 : -1.0) * std::tan(turn / 4.0)});
      r.push_back({a[j], 0.0});
    } else {
      r.push_back({b[j - 1], 0.0});
      r.push_back({a[j], 0.0});
    }
  }
  r.push_back({b[ns - 1], 0.0});
  out = r;
  return true;
}

// ===========================================================================================================================
// Mirroring text.
struct TextFrame {
  P2 pos;            // insertion point
  double angle_deg;  // direction of the baseline, 0 up to but not including 360
  bool mirrored;     // the frame is a mirror image of the normal one (reads backward or upside down)
};
inline double Wrap360(double a) {
  a = std::fmod(a, 360.0);
  if (a < 0) a += 360.0;
  return a;
}
// MIRROR about the line a to b. The insertion point is always reflected. With MIRRTEXT 0 the text keeps its direction and its reading
// (it stays readable); with 1 the whole text frame is reflected: the baseline direction becomes 2 phi - angle (phi the direction of the
// mirror line) and the frame turns into its mirror image (or back to normal).
inline TextFrame MirrorText(const TextFrame& t, P2 a, P2 b, int mirrtext) {
  const double phi = std::atan2(b.y - a.y, b.x - a.x);
  const double c = std::cos(2 * phi), s = std::sin(2 * phi);
  const double dx = t.pos.x - a.x, dy = t.pos.y - a.y;
  TextFrame o = t;
  o.pos = {a.x + c * dx + s * dy, a.y + s * dx - c * dy};
  if (mirrtext != 0) {
    o.angle_deg = Wrap360(2.0 * phi * 180.0 / kPi - t.angle_deg);
    o.mirrored = !t.mirrored;
  }
  return o;
}

// ===========================================================================================================================
// New dimensions and DIMASSOC: a horizontal linear dimension between two points of the drawing, with its dimension line at height line_y.
enum class DimPart { ExtensionLine, DimensionLine, Arrowhead, Text, DimensionObject };
struct DimDoc {
  std::vector<P2> points;
  struct Dim {
    int i0 = 0, i1 = 0;      // the geometry points it is tied to (associative only)
    bool associative = false;
    double line_y = 0;
    double measured = 0;
  };
  std::vector<Dim> dims;
};
// Creates the dimension of points i0 and i1 per DIMASSOC (0 separate objects, 1 one plain object, 2 one object tied to the geometry) and
// returns what was drawn: six separate parts for 0 (two extension lines, the dimension line, two arrowheads, the text), a single dimension
// object otherwise. Only the single objects are kept in `doc.dims`.
inline std::vector<DimPart> CreateLinearDimension(const sv::Store& s, DimDoc& doc, int i0, int i1, double line_y) {
  const int mode = static_cast<int>(s.Num("DIMASSOC"));
  if (mode == 0)
    return {DimPart::ExtensionLine, DimPart::ExtensionLine, DimPart::DimensionLine, DimPart::Arrowhead, DimPart::Arrowhead, DimPart::Text};
  DimDoc::Dim d;
  d.i0 = i0;
  d.i1 = i1;
  d.associative = mode == 2;
  d.line_y = line_y;
  d.measured = std::fabs(doc.points[i1].x - doc.points[i0].x);
  doc.dims.push_back(d);
  return {DimPart::DimensionObject};
}
// Moves a geometry point; the associative dimensions tied to it follow (their measured value is recomputed), the others keep theirs.
inline void MoveDocPoint(DimDoc& doc, int index, P2 to) {
  doc.points[index] = to;
  for (DimDoc::Dim& d : doc.dims)
    if (d.associative && (d.i0 == index || d.i1 == index)) d.measured = std::fabs(doc.points[d.i1].x - doc.points[d.i0].x);
}

// ===========================================================================================================================
// Regular polygons.
// The vertices of a regular polygon with `sides` sides (0 = the current POLYSIDES) about `centre`, counter-clockwise. Inscribed: the
// first vertex is at distance `radius` in direction `start_deg`. Circumscribed: `radius` is the distance to the sides and the side between
// the last and the first vertex is touched in direction `start_deg`, so the vertices lie at distance radius / cos(pi / sides) in the directions start + 180/sides + k 360/sides.
inline std::vector<P2> RegularPolygon(const sv::Store& s, int sides, P2 centre, double radius, bool inscribed, double start_deg) {
  if (sides == 0) sides = static_cast<int>(s.Num("POLYSIDES"));
  std::vector<P2> out;
  if (sides < 3 || sides > 1024 || !(radius > 0)) return out;
  const double step = 2.0 * kPi / sides;
  const double r = inscribed ? radius : radius / std::cos(kPi / sides);
  const double a0 = start_deg * kPi / 180.0 + (inscribed ? 0.0 : kPi / sides);
  for (int k = 0; k < sides; ++k) out.push_back({centre.x + r * std::cos(a0 + k * step), centre.y + r * std::sin(a0 + k * step)});
  return out;
}

// ===========================================================================================================================
// Angles typed at a prompt. A number alone is read in the unit of AUNITS (grads for 2, radians for 3, degrees otherwise); a suffix d, g or r
// (any case) picks degrees, grads (400 to the circle) or radians; degrees may carry minutes and seconds: 45d30'15.5". A bearing is N or S, an
// angle 0 to 90 (as above) and E or W: N a E is 90 - a degrees counter-clockwise from the X axis, N a W 90 + a, S a W 270 - a, S a E 270 + a.
// The result is the direction counter-clockwise from the world X axis in radians: the angle (a bearing is first turned into its angle counter-clockwise from
// east) is measured from ANGBASE in the direction ANGDIR (counter-clockwise 0, clockwise 1), the inverse of FormatAngle. False for anything else.
inline bool ParseAngleInput(const std::string& text, const DrawingUnits& u, double& radians) {
  std::string t;
  for (char c : text)
    if (!std::isspace(static_cast<unsigned char>(c))) t.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
  if (t.empty()) return false;
  size_t i = 0;
  char ns = 0, ew = 0;
  if (t[0] == 'N' || t[0] == 'S') {
    ns = t[0];
    ++i;
    if (t.size() < 3 || (t.back() != 'E' && t.back() != 'W')) return false;
    ew = t.back();
    t.pop_back();
  }
  auto number = [&](double& v) {
    const char* b = t.c_str() + i;
    char* e = nullptr;
    v = std::strtod(b, &e);
    if (e == b) return false;
    i += static_cast<size_t>(e - b);
    return true;
  };
  double a = 0;
  bool plain = false;
  if (!number(a)) return false;
  double deg = 0;
  if (i == t.size()) {
    plain = true;
    deg = a;
  } else if (t[i] == 'R' && i + 1 == t.size()) {
    deg = a * 180.0 / kPi;
  } else if (t[i] == 'G' && i + 1 == t.size()) {
    deg = a * 360.0 / 400.0;
  } else if (t[i] == 'D') {
    ++i;
    deg = a;
    if (i < t.size()) {
      double m = 0;
      if (!number(m) || i >= t.size() || t[i] != '\'') return false;
      ++i;
      deg += (std::signbit(a) ? -m : m) / 60.0;
      if (i < t.size()) {
        double sec = 0;
        if (!number(sec) || i + 1 != t.size() || t[i] != '"') return false;
        deg += (std::signbit(a) ? -sec : sec) / 3600.0;
      }
    }
  } else {
    return false;
  }
  if (ns) {
    if (!(deg >= 0 && deg <= 90)) return false;
    const double base = ns == 'N' ? 90.0 : 270.0;
    const bool toward_west = ew == 'W';
    deg = ns == 'N' ? (toward_west ? base + deg : base - deg) : (toward_west ? base - deg : base + deg);
  } else if (plain) {
    if (u.aunits == 2) deg = a * 360.0 / 400.0;
    else if (u.aunits == 3) deg = a * 180.0 / kPi;
  }
  const double rel = deg * kPi / 180.0;
  radians = u.angbase + (u.angdir == 1 ? -rel : rel);
  return true;
}

// The direction of a dragged cursor from the base point, counter-clockwise from the world X axis in radians (0 for a cursor on the base).
inline double DragAngle(P2 base, P2 cursor) { return std::atan2(cursor.y - base.y, cursor.x - base.x); }

// ROTATE: the points turned counter-clockwise by `radians` about `base`; with `copy` the original is kept as the first list.
inline std::vector<std::vector<P2>> RotatePoints(const std::vector<P2>& pts, P2 base, double radians, bool copy) {
  std::vector<P2> r;
  const double c = std::cos(radians), s = std::sin(radians);
  for (const P2& p : pts) r.push_back({base.x + c * (p.x - base.x) - s * (p.y - base.y), base.y + s * (p.x - base.x) + c * (p.y - base.y)});
  if (copy) return {pts, r};
  return {r};
}
// The turn that carries a reference direction onto a new one: new - reference, in degrees.
inline double ReferenceRotation(double reference_deg, double new_deg) { return new_deg - reference_deg; }

// ===========================================================================================================================
// Rotating the coordinate system about one of its own axes ('X', 'Y' or 'Z', any case) by `angle_deg` (the right-hand rule about that axis;
// the origin stays). The angle may be left out (NaN): UCSAXISANG is used.
inline bool RotateUcs(const sv::Store& s, Ucs& u, char axis, double angle_deg) {
  if (std::isnan(angle_deg)) angle_deg = s.Num("UCSAXISANG");
  if (!std::isfinite(angle_deg)) return false;
  const V3 o{0, 0, 0};
  const char a = static_cast<char>(std::toupper(static_cast<unsigned char>(axis)));
  const Ucs old = u;
  if (a == 'X') { u.y = RotateAbout(old.y, o, old.x, angle_deg); u.z = RotateAbout(old.z, o, old.x, angle_deg); }
  else if (a == 'Y') { u.z = RotateAbout(old.z, o, old.y, angle_deg); u.x = RotateAbout(old.x, o, old.y, angle_deg); }
  else if (a == 'Z') { u.x = RotateAbout(old.x, o, old.z, angle_deg); u.y = RotateAbout(old.y, o, old.z, angle_deg); }
  else return false;
  return true;
}

}  // namespace dino8::kernel::cad2d::sq11
