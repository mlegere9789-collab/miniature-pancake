#pragma once

// Closed-form building arithmetic of the bimarch2 batch: wall height links, opening placement, column core and veneer, wall reference line,
// slab reference plane, double-slanted wall, pattern division along a length, grid intersections, zone area from wall faces, circle through
// three points, beam holes, roof pitch levels and level lines, adjusting members to slabs, distribute and align of boxes, and fitting loss by
// loss coefficient. Plain numbers (metres, square metres, cubic metres, degrees where named), no geometry kernel. Every function refuses
// impossible input with ok == false and leaves the other fields at zero.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <numeric>
#include <utility>
#include <vector>

namespace dino8::kernel::bimarch2 {

constexpr double kPi = 3.14159265358979323846;
inline double Rad(double deg) { return deg * kPi / 180.0; }

// ---------------------------------------------------------------------------------------------------------------------------
// Wall height from links: the bottom sits at the home story elevation plus the bottom offset; the top is the elevation of a linked
// story plus the top offset, or the bottom plus a fixed height.
enum class TopLink { Story, Fixed };
struct WallLinkInput {
  double home_elevation = 0, bottom_offset = 0;
  TopLink top = TopLink::Story;
  double linked_story_elevation = 0, top_offset = 0;  // Story
  double fixed_height = 0;                            // Fixed, must be positive
};
struct WallLinkResult {
  bool ok = false;
  double bottom = 0, top = 0, height = 0;
};
inline WallLinkResult WallFromLinks(const WallLinkInput& in) {
  WallLinkResult r;
  const double bottom = in.home_elevation + in.bottom_offset;
  const double top = in.top == TopLink::Story ? in.linked_story_elevation + in.top_offset : bottom + in.fixed_height;
  if (!(top > bottom)) return {};
  r.ok = true;
  r.bottom = bottom;
  r.top = top;
  r.height = top - bottom;
  return r;
}

// ---------------------------------------------------------------------------------------------------------------------------
// Opening placement in a wall: the opening vertical extent from a sill or header height measured from the wall base, the wall top
// (downwards) or a story elevation, and the plan extent from an anchor point (left jamb, centre, right jamb) at a station along the wall;
// the reveal depth runs from the outside face or from the outside face of the core.
enum class HeightRef { WallBase, WallTop, Story };
enum class HeightGiven { Sill, Header };
enum class JambAnchor { Left, Centre, Right };
enum class RevealFrom { Face, Core };
struct OpeningInput {
  double wall_length = 0, wall_thickness = 0, core_outside_skin = 0;  // thickness of the skins outside the core
  double base = 0, top = 0, story_elevation = 0;
  double opening_width = 0, opening_height = 0;
  HeightGiven given = HeightGiven::Sill;
  HeightRef ref = HeightRef::WallBase;
  double height_value = 0;
  JambAnchor anchor = JambAnchor::Left;
  double station = 0;
  RevealFrom reveal_from = RevealFrom::Face;
  double reveal_depth = 0;
};
struct OpeningResult {
  bool ok = false;
  double sill = 0, header = 0;
  double left = 0, right = 0;
  double frame_depth = 0;  // distance of the frame plane from the outside face
};
inline OpeningResult PlaceOpening(const OpeningInput& in) {
  OpeningResult r;
  if (!(in.wall_thickness > 0) || !(in.opening_width > 0) || !(in.opening_height > 0)) return {};
  if (in.core_outside_skin < 0 || in.core_outside_skin > in.wall_thickness || in.reveal_depth < 0) return {};
  const double z = in.ref == HeightRef::WallBase ? in.base + in.height_value
                   : in.ref == HeightRef::WallTop ? in.top - in.height_value
                                                  : in.story_elevation + in.height_value;
  const bool from_header = in.given == HeightGiven::Header;
  const double sill = from_header ? z - in.opening_height : z;
  const double header = from_header ? z : z + in.opening_height;
  if (sill < in.base || header > in.top) return {};
  const double left = in.anchor == JambAnchor::Left ? in.station
                      : in.anchor == JambAnchor::Centre ? in.station - in.opening_width / 2.0
                                                         : in.station - in.opening_width;
  const double right = left + in.opening_width;
  if (left < 0 || right > in.wall_length) return {};
  const double depth = (in.reveal_from == RevealFrom::Core ? in.core_outside_skin : 0.0) + in.reveal_depth;
  if (depth > in.wall_thickness) return {};
  r.ok = true;
  r.sill = sill;
  r.header = header;
  r.left = left;
  r.right = right;
  r.frame_depth = depth;
  return r;
}

// ---------------------------------------------------------------------------------------------------------------------------
// Rectangular column with a core and a uniform veneer; the nine reference points sit on the outer rectangle (column 0..2 left to right,
// row 0..2 bottom to top); the column turns by the axis rotation about the chosen reference point.
struct ColumnVeneer {
  bool ok = false;
  double outer_width = 0, outer_depth = 0;
  double core_area = 0, veneer_area = 0, gross_area = 0;
  double core_volume = 0, veneer_volume = 0;
};
inline ColumnVeneer ColumnWithVeneer(double core_width, double core_depth, double veneer, double height) {
  ColumnVeneer r;
  if (!(core_width > 0) || !(core_depth > 0) || veneer < 0 || !(height > 0)) return {};
  r.ok = true;
  r.outer_width = core_width + 2.0 * veneer;
  r.outer_depth = core_depth + 2.0 * veneer;
  r.core_area = core_width * core_depth;
  r.gross_area = r.outer_width * r.outer_depth;
  r.veneer_area = r.gross_area - r.core_area;
  r.core_volume = r.core_area * height;
  r.veneer_volume = r.veneer_area * height;
  return r;
}
struct ColumnCentre {
  bool ok = false;
  double x = 0, y = 0;
};
// The column centre when the chosen reference point lies at (ref_x, ref_y) and the axes are rotated by rotation_deg (counter-clockwise).
inline ColumnCentre ColumnCentreFromReference(double outer_width, double outer_depth, int column, int row, double rotation_deg, double ref_x, double ref_y) {
  ColumnCentre r;
  if (!(outer_width > 0) || !(outer_depth > 0) || column < 0 || column > 2 || row < 0 || row > 2) return {};
  const double lx = (column - 1) * outer_width / 2.0;
  const double ly = (row - 1) * outer_depth / 2.0;
  const double c = std::cos(Rad(rotation_deg)), s = std::sin(Rad(rotation_deg));
  r.ok = true;
  r.x = ref_x - (c * lx - s * ly);
  r.y = ref_y - (s * lx + c * ly);
  return r;
}

// ---------------------------------------------------------------------------------------------------------------------------
// Wall reference line. Skins run from the outside face to the inside face; the core is skins [core_first, core_last] (or none, -1).
// Coordinates are measured from the reference line along the wall normal towards the inside; the signed offset moves the whole body.
enum class RefLine { Outside, Centre, Inside, CoreOutside, CoreCentre, CoreInside };
struct WallRef {
  bool ok = false;
  double outside_face = 0, inside_face = 0, core_outside = 0, core_inside = 0;
  double thickness = 0;
};
inline WallRef WallReference(const std::vector<double>& skins, int core_first, int core_last, RefLine line, double offset) {
  WallRef r;
  if (skins.empty()) return {};
  double t = 0;
  for (double s : skins) {
    if (!(s > 0)) return {};
    t += s;
  }
  double c0 = 0, c1 = t;
  if (core_first >= 0) {
    if (core_last < core_first || core_last >= static_cast<int>(skins.size())) return {};
    c0 = std::accumulate(skins.begin(), skins.begin() + core_first, 0.0);
    c1 = std::accumulate(skins.begin() + core_first, skins.begin() + core_last + 1, c0);
  } else if (line == RefLine::CoreOutside || line == RefLine::CoreCentre || line == RefLine::CoreInside) {
    return {};
  }
  // distance from the outside face to the chosen line
  const double a = line == RefLine::Outside ? 0.0
                   : line == RefLine::Centre ? t / 2.0
                   : line == RefLine::Inside ? t
                   : line == RefLine::CoreOutside ? c0
                   : line == RefLine::CoreCentre ? (c0 + c1) / 2.0
                                                  : c1;
  r.ok = true;
  r.thickness = t;
  r.outside_face = offset - a;
  r.inside_face = offset - a + t;
  r.core_outside = offset - a + c0;
  r.core_inside = offset - a + c1;
  return r;
}

// ---------------------------------------------------------------------------------------------------------------------------
// Slab skins from top to bottom with an optional core range and a reference plane at a given elevation.
enum class SlabPlane { Top, Bottom, CoreTop, CoreBottom };
struct SlabStack {
  bool ok = false;
  double thickness = 0;
  double top = 0, bottom = 0, core_top = 0, core_bottom = 0;
  std::vector<double> skin_top, skin_bottom;
};
inline SlabStack SlabFromReference(const std::vector<double>& skins, int core_first, int core_last, SlabPlane plane, double elevation) {
  SlabStack r;
  if (skins.empty()) return {};
  double t = 0;
  for (double s : skins) {
    if (!(s > 0)) return {};
    t += s;
  }
  double d0 = 0, d1 = t;  // depth of the core top and bottom below the slab top
  if (core_first >= 0) {
    if (core_last < core_first || core_last >= static_cast<int>(skins.size())) return {};
    d0 = std::accumulate(skins.begin(), skins.begin() + core_first, 0.0);
    d1 = std::accumulate(skins.begin() + core_first, skins.begin() + core_last + 1, d0);
  } else if (plane == SlabPlane::CoreTop || plane == SlabPlane::CoreBottom) {
    return {};
  }
  const double depth = plane == SlabPlane::Top ? 0.0 : plane == SlabPlane::Bottom ? t : plane == SlabPlane::CoreTop ? d0 : d1;
  r.ok = true;
  r.thickness = t;
  r.top = elevation + depth;
  r.bottom = r.top - t;
  r.core_top = r.top - d0;
  r.core_bottom = r.top - d1;
  double z = r.top;
  for (double s : skins) {
    r.skin_top.push_back(z);
    z -= s;
    r.skin_bottom.push_back(z);
  }
  return r;
}
// Changing the reference plane: Move keeps the reference elevation and moves the slab body (the new plane takes the old elevation); Keep
// leaves the body where it is and reports the elevation of the new plane.
enum class ReferenceChange { Move, Keep };
inline SlabStack SlabChangeReference(const std::vector<double>& skins, int core_first, int core_last, SlabPlane from, double elevation, SlabPlane to,
                                     ReferenceChange how, double* new_reference_elevation) {
  const SlabStack old_stack = SlabFromReference(skins, core_first, core_last, from, elevation);
  if (!old_stack.ok) return {};
  if (how == ReferenceChange::Move) {
    const SlabStack moved = SlabFromReference(skins, core_first, core_last, to, elevation);
    if (moved.ok && new_reference_elevation) *new_reference_elevation = elevation;
    return moved;
  }
  // Keep: the body stays; the new plane's elevation follows from the old body.
  if (core_first < 0 && (to == SlabPlane::CoreTop || to == SlabPlane::CoreBottom)) return {};
  if (new_reference_elevation)
    *new_reference_elevation = to == SlabPlane::Top ? old_stack.top
                               : to == SlabPlane::Bottom ? old_stack.bottom
                               : to == SlabPlane::CoreTop ? old_stack.core_top
                                                           : old_stack.core_bottom;
  return old_stack;
}

// ---------------------------------------------------------------------------------------------------------------------------
// Wall whose faces tilt independently from the vertical (positive = towards the inside); the plan thickness at the bottom is given.
struct DoubleSlant {
  bool ok = false;
  double top_thickness = 0;     // plan thickness at the top
  double section_area = 0;      // trapezoid area of the cross section
  double volume = 0;
  bool converges = false;       // the faces meet at some height
  double apex_height = 0;       // height above the foot where they meet (when converges)
  double perpendicular_bottom = 0;  // thickness of the bottom measured at right angles to the outside face
};
inline DoubleSlant DoubleSlantedWall(double length, double height, double bottom_thickness, double outside_deg, double inside_deg) {
  DoubleSlant r;
  if (!(length > 0) || !(height > 0) || !(bottom_thickness > 0)) return {};
  if (!(outside_deg > -90.0 && outside_deg < 90.0) || !(inside_deg > -90.0 && inside_deg < 90.0)) return {};
  const double to = std::tan(Rad(outside_deg)), ti = std::tan(Rad(inside_deg));
  const double top = bottom_thickness + height * (ti - to);
  if (top < 0) return {};
  r.ok = true;
  r.top_thickness = top;
  r.section_area = height * (bottom_thickness + top) / 2.0;
  r.volume = length * r.section_area;
  if (to > ti) {
    r.converges = true;
    r.apex_height = bottom_thickness / (to - ti);
  }
  r.perpendicular_bottom = bottom_thickness * std::cos(Rad(outside_deg));
  return r;
}

// ---------------------------------------------------------------------------------------------------------------------------
// Pattern division of a length: a pattern origin at a station, then cells by fixed size, best division or a number of divisions; what is
// left over (before the origin, and a remainder that is not a whole module) is placed by the infill rule.
enum class DivideMode { FixedSize, BestDivision, Count };
enum class Infill { AtEnd, AtStart, Split };
struct DivideResult {
  bool ok = false;
  std::vector<double> cells;  // widths in order from the start; they sum to the length
  int modules = 0;            // number of full cells
};
inline DivideResult DividePattern(double length, DivideMode mode, double value, double origin, Infill infill) {
  DivideResult r;
  if (!(value > 0) || origin < 0 || !(origin < length)) return {};
  const double span = length - origin;
  const int count_value = static_cast<int>(std::floor(value + 0.5));
  if (mode == DivideMode::Count && (count_value < 1 || std::fabs(value - count_value) > 1e-9)) return {};
  const int n = mode == DivideMode::FixedSize ? static_cast<int>(std::floor(span / value + 1e-9))
                : mode == DivideMode::BestDivision ? std::max(1, static_cast<int>(std::floor(span / value + 0.5)))
                                                    : count_value;
  const double module = mode == DivideMode::FixedSize ? value : span / n;
  const double rem = span - n * module < 1e-9 ? 0.0 : span - n * module;
  if (origin > 0) r.cells.push_back(origin);
  if (rem > 0 && infill == Infill::AtStart) r.cells.push_back(rem);
  if (rem > 0 && infill == Infill::Split) r.cells.push_back(rem / 2.0);
  for (int i = 0; i < n; ++i) r.cells.push_back(module);
  if (rem > 0 && infill == Infill::AtEnd) r.cells.push_back(rem);
  if (rem > 0 && infill == Infill::Split) r.cells.push_back(rem / 2.0);
  r.modules = n;
  r.ok = true;
  return r;
}

// ---------------------------------------------------------------------------------------------------------------------------
// Grid system: lines at stations 0, d1, d1+d2 ... in x and in y from an origin, turned about the origin; the intersections are listed
// row by row (y outer, x inner).
struct GridPoint {
  double x = 0, y = 0;
};
struct GridSystem {
  bool ok = false;
  std::vector<GridPoint> points;
  std::size_t columns = 0, rows = 0;
};
inline GridSystem GridIntersections(double origin_x, double origin_y, double rotation_deg, const std::vector<double>& x_spacings,
                                    const std::vector<double>& y_spacings) {
  GridSystem r;
  for (double s : x_spacings)
    if (!(s > 0)) return {};
  for (double s : y_spacings)
    if (!(s > 0)) return {};
  std::vector<double> xs{0.0}, ys{0.0};
  for (double s : x_spacings) xs.push_back(xs.back() + s);
  for (double s : y_spacings) ys.push_back(ys.back() + s);
  const double c = std::cos(Rad(rotation_deg)), sn = std::sin(Rad(rotation_deg));
  for (double y : ys)
    for (double x : xs) r.points.push_back({origin_x + c * x - sn * y, origin_y + sn * x + c * y});
  r.columns = xs.size();
  r.rows = ys.size();
  r.ok = true;
  return r;
}

// ---------------------------------------------------------------------------------------------------------------------------
// Zone from a closed ring of walls: a convex polygon of wall reference lines (either orientation); bounded at the reference lines, or at
// the inner faces of walls whose reference line is the centre (each edge moves in by half its wall thickness).
enum class ZoneBound { RefLine, InnerFace };
struct Pt2 {
  double x = 0, y = 0;
};
struct ZoneResult {
  bool ok = false;
  double area = 0, volume = 0, net_area = 0;
};
inline double PolygonArea2(const std::vector<Pt2>& p) {
  double a = 0;
  for (std::size_t i = 0; i < p.size(); ++i) {
    const Pt2& u = p[i];
    const Pt2& v = p[(i + 1) % p.size()];
    a += u.x * v.y - v.x * u.y;
  }
  return a / 2.0;
}
inline ZoneResult ZoneFromWalls(std::vector<Pt2> ring, const std::vector<double>& wall_thickness, ZoneBound bound, double height, double reductions) {
  const std::size_t n = ring.size();
  if (wall_thickness.size() != n || !(height > 0) || reductions < 0) return {};
  for (double t : wall_thickness)
    if (t < 0) return {};
  std::vector<double> wt = wall_thickness;
  if (PolygonArea2(ring) < 0) {  // make it counter-clockwise; edge i runs from vertex i to i+1, so reverse and re-map the edge data
    std::reverse(ring.begin(), ring.end());
    std::reverse(wt.begin(), wt.end());
    std::rotate(wt.begin(), wt.begin() + 1, wt.end());  // edge j of the reversed ring is edge n-2-j of the original
  }
  // Clip the ring against the inward-shifted half-plane of every edge.
  std::vector<Pt2> poly = ring;
  for (std::size_t i = 0; i < n; ++i) {
    const double d = bound == ZoneBound::InnerFace ? wt[i] / 2.0 : 0.0;
    const Pt2 a = ring[i], b = ring[(i + 1) % n];
    const double ex = b.x - a.x, ey = b.y - a.y;
    const double len = std::sqrt(ex * ex + ey * ey);
    if (len <= 0) return {};
    const double nx = -ey / len, ny = ex / len;  // inward normal of a counter-clockwise ring
    std::vector<Pt2> out;
    for (std::size_t k = 0; k < poly.size(); ++k) {
      const Pt2 p = poly[k], q = poly[(k + 1) % poly.size()];
      const double sp = (p.x - a.x) * nx + (p.y - a.y) * ny - d;
      const double sq = (q.x - a.x) * nx + (q.y - a.y) * ny - d;
      if (sp >= 0) out.push_back(p);
      if ((sp >= 0) != (sq >= 0)) {
        const double u = sp / (sp - sq);
        out.push_back({p.x + u * (q.x - p.x), p.y + u * (q.y - p.y)});
      }
    }
    if (out.empty()) return {};
    poly = out;
  }
  const double area = PolygonArea2(poly);
  if (!(area > 0) || reductions > area) return {};
  ZoneResult r;
  r.ok = true;
  r.area = area;
  r.volume = area * height;
  r.net_area = area - reductions;
  return r;
}

// ---------------------------------------------------------------------------------------------------------------------------
// Curved wall through three points on the circumference, in the order given: centre, radius, the swept angle of the arc that runs from
// the first point through the second to the third, and the arc lengths of concentric skins (offsets from the reference arc, positive
// away from the centre).
struct ThreePointArc {
  bool ok = false;
  double cx = 0, cy = 0, radius = 0;
  double sweep = 0;                       // radians, 0 < sweep < 2 pi
  bool counter_clockwise = false;
  double length = 0;                      // reference arc length
  std::vector<double> skin_lengths;       // one per offset
};
inline ThreePointArc ArcThroughThreePoints(Pt2 p1, Pt2 p2, Pt2 p3, const std::vector<double>& skin_offsets) {
  const double ax = p2.x - p1.x, ay = p2.y - p1.y, bx = p3.x - p1.x, by = p3.y - p1.y;
  const double cross = ax * by - ay * bx;  // twice the signed area of the triangle: positive when p1, p2, p3 turn counter-clockwise
  if (std::fabs(cross) <= 1e-12 * std::hypot(ax, ay) * std::hypot(bx, by)) return {};
  const double aa = ax * ax + ay * ay, bb = bx * bx + by * by;
  ThreePointArc r;
  const double ux = (by * aa - ay * bb) / (2.0 * cross), uy = (ax * bb - bx * aa) / (2.0 * cross);  // centre relative to the first point
  r.cx = p1.x + ux;
  r.cy = p1.y + uy;
  r.radius = std::hypot(ux, uy);
  r.counter_clockwise = cross > 0;
  // Half the angle the chord from the first to the third point subtends at the centre: the chord half length against the distance from the
  // centre to the chord midpoint (well conditioned at every angle, including a half turn). The arc through the second point is the major
  // one exactly when the centre and the second point lie on the same side of the chord.
  const double half = std::atan2(std::hypot(bx, by) / 2.0, std::hypot(ux - bx / 2.0, uy - by / 2.0));
  const bool major = (bx * ay - by * ax) * (bx * uy - by * ux) > 0;
  const double sweep = major ? 2.0 * kPi - 2.0 * half : 2.0 * half;
  r.sweep = sweep;
  r.length = r.radius * sweep;
  for (double o : skin_offsets) {
    if (!(r.radius + o > 0)) return {};
    r.skin_lengths.push_back((r.radius + o) * sweep);
  }
  r.ok = true;
  return r;
}

// ---------------------------------------------------------------------------------------------------------------------------
// Through holes in a beam of rectangular section (holes pass through the width). The hole position is the distance from the top surface
// to the top edge of the hole; the station is the hole centre along the beam.
enum class HoleShape { Rectangle, Circle };
struct BeamHole {
  HoleShape shape = HoleShape::Rectangle;
  double station = 0;   // along the beam
  double from_top = 0;  // top surface to the hole's top edge
  double size_a = 0;    // Rectangle: length along the beam; Circle: diameter
  double size_b = 0;    // Rectangle: height; Circle: unused
};
struct BeamNet {
  bool ok = false;
  double gross_volume = 0, hole_volume = 0, net_volume = 0;
};
inline BeamNet BeamWithHoles(double length, double width, double depth, const std::vector<BeamHole>& holes) {
  BeamNet r;
  if (!(length > 0) || !(width > 0) || !(depth > 0)) return {};
  double hv = 0;
  std::vector<std::pair<double, double>> spans;
  for (const BeamHole& h : holes) {
    const double along = h.size_a;
    const double vertical = h.shape == HoleShape::Circle ? h.size_a : h.size_b;
    if (!(along > 0) || !(vertical > 0)) return {};
    const double lo = h.station - along / 2.0, hi = h.station + along / 2.0;
    if (lo < 0 || hi > length || h.from_top < 0 || h.from_top + vertical > depth) return {};
    for (const auto& s : spans)
      if (lo < s.second && s.first < hi) return {};
    spans.emplace_back(lo, hi);
    const double area = h.shape == HoleShape::Circle ? kPi * h.size_a * h.size_a / 4.0 : h.size_a * h.size_b;
    hv += area * width;
  }
  r.ok = true;
  r.gross_volume = length * width * depth;
  r.hole_volume = hv;
  r.net_volume = r.gross_volume - hv;
  return r;
}

// ---------------------------------------------------------------------------------------------------------------------------
// Roof profile across the rising direction: the pivot line is at the home story elevation plus the pivot offset; from it the roof rises
// at the first pitch until the elevation of the first level, then at the next pitch, and so on. d is the horizontal distance from the
// pivot line.
struct RoofLevel {
  double elevation = 0;  // absolute elevation where this level's pitch starts (above the pivot)
  double pitch_deg = 0;
};
struct RoofProfile {
  bool ok = false;
  double pivot = 0;
  std::vector<RoofLevel> levels;  // levels[0].elevation == pivot
};
inline RoofProfile MakeRoofProfile(double home_elevation, double pivot_offset, double first_pitch_deg, std::vector<RoofLevel> upper) {
  RoofProfile p;
  p.pivot = home_elevation + pivot_offset;
  if (!(first_pitch_deg >= 0 && first_pitch_deg < 90)) return {};
  p.levels.push_back({p.pivot, first_pitch_deg});
  for (const RoofLevel& l : upper) {
    if (!(l.elevation > p.levels.back().elevation) || !(l.pitch_deg >= 0 && l.pitch_deg < 90)) return {};
    p.levels.push_back(l);
  }
  p.ok = true;
  return p;
}
// Roof surface elevation at horizontal distance d >= 0 from the pivot line (false for a negative distance or an invalid profile). A flat segment
// never reaches the next level, so it continues to infinity.
inline bool RoofElevationAt(const RoofProfile& p, double d, double* z) {
  if (!p.ok || !(d >= 0)) return false;
  double start_d = 0, start_z = p.levels[0].elevation;
  for (std::size_t i = 0; i < p.levels.size(); ++i) {
    const double slope = std::tan(Rad(p.levels[i].pitch_deg));
    const bool last = i + 1 == p.levels.size();
    const double end_d = last || !(slope > 0) ? std::numeric_limits<double>::infinity() : start_d + (p.levels[i + 1].elevation - start_z) / slope;
    if (d <= end_d) {
      *z = start_z + (d - start_d) * slope;
      return true;
    }
    start_d = end_d;
    start_z = p.levels[i + 1].elevation;
  }
  return false;
}
// Level line of a single-plane roof: the horizontal distance from the pivot line at which the top surface (or the bottom surface of a roof of
// thickness t measured at right angles) reaches the elevation h; an option drops lines beyond the plane's horizontal extent.
struct LevelLine {
  bool ok = false;
  bool exists = false;
  double distance = 0;
};
inline LevelLine RoofLevelLine(double pivot, double pitch_deg, double thickness, bool bottom_surface, double h, double extent, bool omit_outside) {
  LevelLine r;
  if (!(pitch_deg > 0 && pitch_deg < 90) || thickness < 0 || !(extent > 0)) return {};
  const double slope = std::tan(Rad(pitch_deg));
  const double drop = bottom_surface ? thickness / std::cos(Rad(pitch_deg)) : 0.0;
  const double d = (h - (pivot - drop)) / slope;
  r.ok = true;
  r.distance = d;
  r.exists = !(omit_outside && (d < 0 || d > extent));
  return r;
}

// ---------------------------------------------------------------------------------------------------------------------------
// Adjusting a member to slabs: the top moves to the bottom (or core bottom) plane of the slab above, the bottom to the top (or core top)
// plane of the slab below; an opening keeps its absolute sill and header, so its offsets from the member are recomputed.
struct AdjustInput {
  double base = 0, top = 0;
  bool adjust_top = false, adjust_base = false;
  double slab_above_plane = 0, slab_below_plane = 0;  // elevations of the chosen planes
  bool has_opening = false;                            // an opening is optional
  double sill = 0, header = 0;                         // absolute, of one opening (used only when has_opening)
};
struct AdjustResult {
  bool ok = false;
  double base = 0, top = 0;
  double sill_from_base = 0, header_below_top = 0;
};
inline AdjustResult AdjustToSlabs(const AdjustInput& in) {
  AdjustResult r;
  double base = in.base, top = in.top;
  if (in.adjust_top) top = in.slab_above_plane;
  if (in.adjust_base) base = in.slab_below_plane;
  if (!(top > base)) return {};
  if (in.has_opening && (in.sill < base || in.header > top || !(in.header > in.sill))) return {};
  r.ok = true;
  r.base = base;
  r.top = top;
  r.sill_from_base = in.has_opening ? in.sill - base : 0.0;
  r.header_below_top = in.has_opening ? top - in.header : 0.0;
  return r;
}

// ---------------------------------------------------------------------------------------------------------------------------
// Distribute and align boxes. A box is its extent; the anchor of a box is its low corner, centre or high corner.
struct Box {
  double min_x = 0, min_y = 0, max_x = 0, max_y = 0;
};
enum class DistAxis { X, Y, Diagonal };
enum class AnchorKind { Low, Centre, High };
struct Move {
  double dx = 0, dy = 0;
};
inline Pt2 BoxAnchor(const Box& b, AnchorKind k) {
  return k == AnchorKind::Low ? Pt2{b.min_x, b.min_y} : k == AnchorKind::Centre ? Pt2{(b.min_x + b.max_x) / 2.0, (b.min_y + b.max_y) / 2.0} : Pt2{b.max_x, b.max_y};
}
// Translations (one per box, in the order given) that spread the anchors evenly between the two outermost anchors; the outermost stay.
// X and Y move only along their axis; Diagonal orders the anchors by x, puts them on the line between the outermost two and moves both.
inline std::vector<Move> DistributeBoxes(const std::vector<Box>& boxes, DistAxis axis, AnchorKind kind, bool* ok) {
  std::vector<Move> mv(boxes.size());
  *ok = false;
  const std::size_t n = boxes.size();
  if (n < 2) return {};
  std::vector<Pt2> a(n);
  for (std::size_t i = 0; i < n; ++i) a[i] = BoxAnchor(boxes[i], kind);
  std::vector<std::size_t> order(n);
  std::iota(order.begin(), order.end(), std::size_t(0));
  std::stable_sort(order.begin(), order.end(), [&](std::size_t u, std::size_t v) {
    return axis == DistAxis::Y ? a[u].y < a[v].y : a[u].x < a[v].x;
  });
  const Pt2 lo = a[order.front()], hi = a[order.back()];
  for (std::size_t k = 1; k + 1 < n; ++k) {
    const double u = static_cast<double>(k) / static_cast<double>(n - 1);
    const std::size_t i = order[k];
    if (axis == DistAxis::X || axis == DistAxis::Diagonal) mv[i].dx = lo.x + u * (hi.x - lo.x) - a[i].x;
    if (axis == DistAxis::Y || axis == DistAxis::Diagonal) mv[i].dy = lo.y + u * (hi.y - lo.y) - a[i].y;
  }
  *ok = true;
  return mv;
}
enum class AlignSide { Left, Right, Bottom, Top, CentreX, CentreY };
// Translations that bring every box to the extreme of the selection on that side (centre lines: the middle of the overall extent).
inline std::vector<Move> AlignBoxes(const std::vector<Box>& boxes, AlignSide side, bool* ok) {
  std::vector<Move> mv(boxes.size());
  *ok = false;
  if (boxes.size() < 2) return {};
  double lo_x = std::numeric_limits<double>::max(), hi_x = std::numeric_limits<double>::lowest();
  double lo_y = lo_x, hi_y = hi_x;
  for (const Box& b : boxes) {
    lo_x = std::min(lo_x, b.min_x);
    hi_x = std::max(hi_x, b.max_x);
    lo_y = std::min(lo_y, b.min_y);
    hi_y = std::max(hi_y, b.max_y);
  }
  for (std::size_t i = 0; i < boxes.size(); ++i) {
    const Box& b = boxes[i];
    if (side == AlignSide::Left) mv[i].dx = lo_x - b.min_x;
    else if (side == AlignSide::Right) mv[i].dx = hi_x - b.max_x;
    else if (side == AlignSide::Bottom) mv[i].dy = lo_y - b.min_y;
    else if (side == AlignSide::Top) mv[i].dy = hi_y - b.max_y;
    else if (side == AlignSide::CentreX) mv[i].dx = (lo_x + hi_x) / 2.0 - (b.min_x + b.max_x) / 2.0;
    else mv[i].dy = (lo_y + hi_y) / 2.0 - (b.min_y + b.max_y) / 2.0;
  }
  *ok = true;
  return mv;
}

// ---------------------------------------------------------------------------------------------------------------------------
// Pressure loss of fittings by loss coefficient: dp = K * rho * v^2 / 2 with v = flow / area; the total is the sum over the fittings.
struct FittingLoss {
  bool ok = false;
  double velocity = 0, dynamic_pressure = 0;
  std::vector<double> losses;
  double total = 0;
};
inline FittingLoss LossByCoefficient(const std::vector<double>& k, double density, double flow, double area) {
  FittingLoss r;
  if (!(density > 0) || !(area > 0) || flow < 0) return {};
  for (double c : k)
    if (c < 0) return {};
  r.velocity = flow / area;
  r.dynamic_pressure = density * r.velocity * r.velocity / 2.0;
  for (double c : k) {
    r.losses.push_back(c * r.dynamic_pressure);
    r.total += r.losses.back();
  }
  r.ok = true;
  return r;
}

}  // namespace dino8::kernel::bimarch2
