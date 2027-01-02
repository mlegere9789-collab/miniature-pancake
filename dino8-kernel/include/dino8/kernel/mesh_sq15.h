#pragma once

// Wave 15 mesh squad: Add Quad Sphere, normal smoothing by angle (corner normals), and the rise:run slope entry.

#include <optional>
#include <string>
#include <vector>

#include "dino8/kernel/brep.h"
#include "dino8/kernel/curve.h"
#include "dino8/kernel/mesh.h"
#include "dino8/kernel/types.h"

namespace dino8::kernel {

// Add Quad Sphere: the six faces of the cube [-1, 1]^3, each cut into `cuts` x `cuts` quads on a regular grid (spacing 2 / cuts), with every grid
// point of the cube surface pushed radially onto the sphere of `radius` about the origin. The vertices are the 6 cuts^2 + 2 points of the cube surface
// grid (a corner is shared by three faces, an edge point by two), listed with z slowest, then y, then x; the faces are the 6 cuts^2 quads, wound outward
// (+x, +y, +z sides before the -x, -y, -z sides, each side row by row). Throws std::invalid_argument for fewer than 1 cut, more than 256, or a radius that
// is not finite and positive.
Mesh MakeQuadSphereMesh(int cuts = 4, double radius = 1.0);

// Normal smoothing by angle (the legacy Auto Smooth rule): the normal of corner `c` of face `f` is the unit sum, over the faces around that corner's
// vertex that can be reached from `f` by stepping across edges at the vertex shared by exactly two faces whose face normals differ by at most
// `angle_degrees` (an edge exactly at the angle is smooth), of the face normal weighted by that face's interior angle at the vertex. The result has one
// entry per face with one normal per corner (3 for a triangle, 4 for a quad). Boundary edges and edges of three or more faces never connect faces. A
// degenerate face (zero area) has the zero normal and is ignored by its neighbours. Throws std::invalid_argument for an angle that is negative, above
// 180 or not finite.
std::vector<std::vector<Vector3d>> AutoSmoothCornerNormals(const Mesh& mesh, double angle_degrees);

// The rotation angle (radians) of a rise:run slope entry such as "8:12": atan2(rise, run), so 8:12 is 33.69 degrees, 1:1 is 45 degrees and a run of 0
// is 90 degrees. Rise and run are decimal numbers (a leading sign is allowed on the rise, the run must not be negative), the two are separated by one
// colon and surrounding blanks are ignored. Returns false (and leaves `angle` alone) for anything else, including a missing part and 0:0.
bool ParseSlopeEntry(const std::string& text, double* angle);

// Rotates `p` about the line through `center` along the unit-length-normalised `axis` by the angle of the slope entry (counter-clockwise looking against
// the axis). Throws std::invalid_argument for an entry ParseSlopeEntry refuses or a zero axis.
Point3d RotateBySlopeEntry(const Point3d& p, const Point3d& center, const Vector3d& axis, const std::string& entry);

// The thickness property of a 2D object: the curve (line, arc, circle, polyline, any NURBS) is swept by `thickness` along the +Z axis of the user coordinate
// frame `ucs` it was created in, upward for a positive thickness and downward for a negative one, and the result is the open wall of that sweep (no end
// caps, so a circle gives a hollow cylinder wall). Throws std::invalid_argument for a thickness that is zero or not finite or a frame without a usable Z axis.
Brep ExtrudeWithThickness(const NurbsCurve& curve, const ON_Plane& ucs, double thickness);

// ---- Shape keys ----

// One relative shape key: positions for every vertex, a slider `value`, the key it is measured from (`relative_to`, an index into the key list, or -1 for the
// basis), per-vertex weights (empty = 1 everywhere, a vertex group) and the slider range the value is clamped to.
struct RelativeShapeKey {
  std::vector<Point3d> points;
  double value = 0.0;
  int relative_to = -1;
  std::vector<double> vertex_weights;
  double slider_min = 0.0, slider_max = 1.0;
  bool mute = false;
};

// Relative shape key blending: vertex v of the result is basis[v] + sum over the keys k that are not muted of clamp(value_k, slider_min_k, slider_max_k) *
// weight_k[v] * (key_k[v] - reference_k[v]), where the reference is the basis, or the points of key `relative_to` (itself unaffected by any slider). Throws
// std::invalid_argument when a key's point count (or non-empty weight count) differs from the basis, when `relative_to` is not -1 or another key's index,
// or when the slider range is empty (min > max).
std::vector<Point3d> EvaluateRelativeShapeKeys(const std::vector<Point3d>& basis, const std::vector<RelativeShapeKey>& keys);

// How absolute shape keys (key i sits at evaluation time i) are interpolated: Linear between the two neighbouring keys; CatmullRom, the cubic that passes
// through every key with the tangent (next - previous) / 2; BSpline, the uniform cubic B-spline whose curve does not pass through the keys. The first
// and last key are repeated beyond the ends for the cubic modes.
enum class KeyInterpolation { Linear, CatmullRom, BSpline };

// Position of every vertex at evaluation time `time` (clamped to [0, keys.size() - 1]) of the absolute keys. Throws std::invalid_argument for no keys, keys with
// differing point counts or a time that is not finite.
std::vector<Point3d> EvaluateAbsoluteShapeKeys(const std::vector<std::vector<Point3d>>& keys, double time, KeyInterpolation mode);

// ---- Snapping ----

struct MeshFaceSnap {
  Point3d point;
  double distance = 0.0;
  int face = -1;
};

// Snap to the nearest point of the faces of a mesh: the point of any face (a quad counts as the triangles (0, 1, 2) and (0, 2, 3)) nearest to `cursor`, hit when
// its distance is at most `radius` (the edge is included); a tie goes to the lower face index; a negative or NaN radius hits nothing. Empty when no face is within
// the radius.
std::optional<MeshFaceSnap> SnapToNearestOnMeshFaces(const Mesh& mesh, const Point3d& cursor, double radius);

// Snap to the world grid: every coordinate of `p` goes to the nearest multiple of `spacing` (a coordinate exactly half way between two multiples goes to the larger
// one). Throws std::invalid_argument for a spacing that is not finite and positive or a point with a non-finite coordinate.
Point3d SnapToWorldGrid(const Point3d& p, double spacing);

// Where the 3D cursor goes for a selection: the mean of the selected points (the median point), or with `bounds_centre` the centre of their bounding box. Throws
// std::invalid_argument for an empty selection.
Point3d CursorPositionForSelection(const std::vector<Point3d>& selected, bool bounds_centre);

// The transform orientation "Normal" at `origin`: Z along the unit normal, X horizontal (the unit vector along (0, 0, 1) x normal, so x . z = 0 and X has no Z
// component), Y = Z x X (it points up along the surface); for a vertical normal (horizontal part below 1e-9) X is the world X axis. Right-handed and orthonormal.
// Throws std::invalid_argument for a zero or non-finite normal.
ON_Plane NormalOrientation(const Vector3d& normal, const Point3d& origin = Point3d::Origin);

}  // namespace dino8::kernel
