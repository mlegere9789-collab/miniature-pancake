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

enum class SnapKind { Point, Vertex, End, Knot, Near, Center, Between };

struct SnapHit {
  SnapKind kind = SnapKind::Point;
  Point3d point;
  double distance = 0.0;
  int source = -1;   // index of the object in the list given (0 for a single mesh)
  int detail = -1;   // Vertex: vertex index; End: 0 start, 1 end; Knot: index among the distinct knot values; otherwise -1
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
// The point midway between two picked points.
Point3d SnapBetween(Point3d a, Point3d b);

}  // namespace dino8::kernel::ux
