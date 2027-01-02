#pragma once

// Object snaps as queries (namespace dino8::kernel::ux): given the cursor position in world coordinates and the snap radius (the aperture
// converted to world units), find the snap point of one kind among the objects given. Written from the geometry of each snap, headless.
//
// Common rule: a candidate is hit when its pick distance is <= radius (the edge is included); the nearest candidate wins and a tie goes to the
// earlier object (then the earlier feature); a negative radius hits nothing. `distance` is the pick distance: cursor to the snap point for
// points, vertices, ends, knots and nearest points, and cursor to the curve for centre snaps (the centre itself may be far from the cursor).

#include <optional>
#include <vector>

#include "dino8/kernel/curve.h"
#include "dino8/kernel/mesh.h"
#include "dino8/kernel/types.h"

namespace dino8::kernel::ux {

enum class SnapKind { Point, Vertex, End, Knot, Near, Center, Between, Quadrant, Mid, Perpendicular, Tangent, Intersection };

struct SnapHit {
  SnapKind kind = SnapKind::Point;
  Point3d point;
  double distance = 0.0;
  int source = -1;   // index of the object in the list given (0 for a single mesh)
  int detail = -1;   // Vertex: vertex index; End: 0 start, 1 end; Knot: index among the distinct knot values; Quadrant: 0 to 3 (see below);
                     // Mid, Perpendicular, Tangent: index of the segment of the curve (Curve::Segments(): a polyline has one per edge);
                     // Intersection: index in the list of the second curve (source is the first); otherwise -1
};

// Snap to point objects.
std::optional<SnapHit> SnapToPoints(const std::vector<Point3d>& points, Point3d cursor, double radius);
// Snap to the vertices of a mesh.
std::optional<SnapHit> SnapToMeshVertices(const Mesh& mesh, Point3d cursor, double radius);
// Snap to curve ends: start and end of an open curve; a closed curve has the one seam point (detail 0).
std::optional<SnapHit> SnapToCurveEnds(const std::vector<NurbsCurve>& curves, Point3d cursor, double radius);
// Snap to curve knots: the point of the curve at each distinct knot value inside its domain (both ends included).
std::optional<SnapHit> SnapToCurveKnots(const std::vector<NurbsCurve>& curves, Point3d cursor, double radius);
// Snap to the nearest point on a curve, when that point is within the radius.
std::optional<SnapHit> SnapToNearestOnCurves(const std::vector<NurbsCurve>& curves, Point3d cursor, double radius);
// Snap to the centre of a circle or an arc when the cursor is within the radius of the curve.
std::optional<SnapHit> SnapToCurveCentres(const std::vector<NurbsCurve>& curves, Point3d cursor, double radius);
// Snap to quadrant points: on every circle and arc (a segment of a curve) the points at 0, 90, 180 and 270 degrees measured from `ref_x`, the
// reference x direction (the construction plane's x axis; default world x) projected into the plane of the circle. detail k is the point at
// k x 90 degrees, counter-clockwise about the circle's own normal as the curve is traced. A circle has all four; an arc only those that lie on it
// (its end points included). If `ref_x` is perpendicular to the plane of a circle, the circle's own x axis (towards its start) is used instead.
std::optional<SnapHit> SnapToQuadrants(const std::vector<NurbsCurve>& curves, Point3d cursor, double radius, ON_3dVector ref_x = ON_3dVector(1, 0, 0));
// Snap to midpoints: the middle of every segment of every curve (a line or one edge of a polyline: halfway between its ends; an arc: half the
// sweep; a circle: the point opposite its start; other segments: halfway along their length).
std::optional<SnapHit> SnapToMidpoints(const std::vector<NurbsCurve>& curves, Point3d cursor, double radius);
// Snap perpendicular to curves from `base`: the foot of the perpendicular from the base point on every line segment (only where it falls on the
// segment), polyline edge, arc and circle. On a circle the feet are the two points on the line from the centre through the base point projected
// into the circle's plane (nothing if that projection is the centre); on an arc those of them that lie on the arc. Free-form segments give none.
std::optional<SnapHit> SnapPerpendicular(const std::vector<NurbsCurve>& curves, Point3d base, Point3d cursor, double radius);
// Snap tangent to curves from `base`: the points of every circle and arc where the line from the base point (projected into the circle's plane)
// touches the circle: two for a base point outside it (the one counter-clockwise from the direction of the base point first), the base point
// itself on it, none inside; arcs keep those on the arc. Lines and free-form segments give none.
std::optional<SnapHit> SnapTangent(const std::vector<NurbsCurve>& curves, Point3d base, Point3d cursor, double radius);
// Snap to intersections of two different curves, for line segments (polyline edges), arcs and circles: a line with a line, with an arc or circle
// (any plane: where the line meets the plane on the circle, or two points in the plane of the circle), an arc or circle with another in the same
// plane. Touching counts (end to end, tangent). Parallel lines give none, even when they overlap.
std::optional<SnapHit> SnapToIntersections(const std::vector<NurbsCurve>& curves, Point3d cursor, double radius);
// The point midway between two picked points.
Point3d SnapBetween(Point3d a, Point3d b);

}  // namespace dino8::kernel::ux
