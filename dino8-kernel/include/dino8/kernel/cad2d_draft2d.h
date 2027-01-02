#pragma once

// Closed-form 2D drafting models (header; implementation in src/cad2d_draft2d.cpp, namespace dino8::kernel::cad2d::draft2d).
// All functions take plain numbers and return plain numbers; an input that has no result throws std::invalid_argument.
//  * measure and divide on arcs and on straight-sided polylines;
//  * circles of a given radius tangent to two circles, or to a line and a circle;
//  * arcs from start, centre and included angle, from centre, start and chord length, and from start, end and radius;
//  * the outline of a rectangle with chamfered or rounded corners, turned about its first corner;
//  * reversing a polyline that has arc segments (bulges), rounding and chamfering the corners of a polyline;
//  * the matrix of a block insertion and the matrices of the items of rectangular and polar arrays of a block;
//  * offsetting circles and arcs.
// Angles are in degrees, counter-clockwise from the +X axis. A bulge is tan(sweep / 4), positive when the arc turns counter-clockwise.

#include <array>
#include <vector>

namespace dino8::kernel::cad2d::draft2d {

struct Pt {
  double x = 0, y = 0;
};
struct Vertex {
  double x = 0, y = 0, bulge = 0;  // bulge of the segment that starts at this vertex
};
// A counter-clockwise arc from start_deg to end_deg (both in [0, 360)) of the circle (cx, cy, r); (sx, sy) and (ex, ey) are the points where it is
// drawn from and to, which are swapped with respect to the counter-clockwise start and end when it is drawn clockwise.
struct ArcShape {
  double cx = 0, cy = 0, r = 0, start_deg = 0, end_deg = 0, sweep_deg = 0;
  double sx = 0, sy = 0, ex = 0, ey = 0;
};
// x' = m[0] x + m[1] y + m[2], y' = m[3] x + m[4] y + m[5].
using Affine = std::array<double, 6>;

double NormalizeDegrees(double deg);

std::vector<Pt> DivideArc(double cx, double cy, double r, double start_deg, double end_deg, int parts);
std::vector<Pt> MeasureArc(double cx, double cy, double r, double start_deg, double end_deg, double step);
std::vector<Pt> DividePolyline(const std::vector<Pt>& pts, bool closed, int parts);
std::vector<Pt> MeasurePolyline(const std::vector<Pt>& pts, bool closed, double step);

std::vector<Pt> TangentCirclesToTwoCircles(Pt c1, double r1, Pt c2, double r2, double r);
std::vector<Pt> TangentCirclesToLineAndCircle(Pt l0, Pt l1, Pt c, double rc, double r);

ArcShape ArcFromStartCentreAngle(Pt start, Pt centre, double included_deg);
ArcShape ArcFromCentreStartChord(Pt centre, Pt start, double chord);
ArcShape ArcFromStartEndRadius(Pt start, Pt end, double signed_radius);

enum class CornerKind { Square = 0, Chamfer = 1, Fillet = 2 };
std::vector<Vertex> RectangleOutline(Pt first, Pt opposite, double rotation_deg, CornerKind kind, double a, double b);

std::vector<Vertex> ReversePolyline(const std::vector<Vertex>& v, bool closed);
std::vector<Vertex> FilletPolylineCorners(const std::vector<Pt>& pts, bool closed, double radius);
std::vector<Pt> ChamferPolylineCorners(const std::vector<Pt>& pts, bool closed, double back, double forward);

Affine BlockInsertMatrix(Pt base, Pt insert, double sx, double sy, double rotation_deg);
std::vector<Affine> RectangularArrayOfBlock(const Affine& m, int rows, int cols, double row_step, double col_step, double axis_deg);
std::vector<Affine> PolarArrayOfBlock(const Affine& m, Pt insert, Pt centre, int count, double fill_deg, bool rotate_items);

double OffsetCircleRadius(double r, double distance, bool outside);
ArcShape OffsetArc(double cx, double cy, double r, double start_deg, double end_deg, double distance, bool outside);
ArcShape OffsetArcThroughPoint(double cx, double cy, double r, double start_deg, double end_deg, Pt through);

}  // namespace dino8::kernel::cad2d::draft2d
