#pragma once

// Wave 21 mesh squad: a polygonal pyramid / frustum solid with 3 to 32 sides, and the mesh of a surface spanned by four edge curves
// (a Coons patch sampled on a SURFTAB1 x SURFTAB2 grid). Headless logic only; nothing here changes its input.

#include <vector>

#include "dino8/kernel/curve.h"
#include "dino8/kernel/mesh.h"
#include "dino8/kernel/types.h"

namespace dino8::kernel {

// How a regular polygon relates to the circle whose radius is given: Inscribed puts the polygon corners on the circle, Circumscribed puts the
// middle of every polygon side on the circle (the corners lie at radius / cos(pi / sides)).
enum class PolygonFit { Inscribed, Circumscribed };

// What `base_size` of PyramidOptions measures: the radius of the circle (read through `fit`) or the length of one base edge.
enum class PyramidBaseBy { Radius, EdgeLength };

struct PyramidOptions {
  int sides = 4;                              // 3 to 32
  double base_size = 1.0;                     // > 0, a radius or an edge length (see base_by)
  PyramidBaseBy base_by = PyramidBaseBy::Radius;
  PolygonFit fit = PolygonFit::Inscribed;     // applies to the base when base_by is Radius, and always to the top
  double top_radius = 0.0;                    // 0: a pointed pyramid; > 0: a frustum whose flat top is a regular polygon of this radius
};

// A closed solid mesh standing on a regular polygon in the plane through `base_center` perpendicular to the axis base_center -> axis_end. The
// apex (or the centre of the top polygon) is exactly `axis_end`, so the height is the distance base_center -> axis_end and the solid may lean
// in any direction. The first base corner lies in the direction of the world z axis crossed with the axis (the world x axis for a vertical
// axis); corners follow counter-clockwise seen from `axis_end`. Faces face outward (positive Volume()): the base and the top are triangle fans
// around their centre, every side is a triangle (pointed) or a quad (frustum). Throws std::invalid_argument for sides outside [3, 32], a
// base_size that is not finite and positive, a negative or non-finite top_radius, a non-finite point, or axis_end equal to base_center.
Mesh MakePyramidMesh(const Point3d& base_center, const Point3d& axis_end, const PyramidOptions& options);

// The mesh of the surface spanned by four boundary curves given in any order and either direction. The first curve runs along the first mesh
// direction; the curve that starts or ends where it starts and the one that starts or ends where it ends are the two side curves, and the
// remaining curve closes the loop. The surface is the bilinearly blended Coons patch, sampled at `surftab1` x `surftab2` vertices (the vertex
// (i, j) lies at parameter i / (surftab1 - 1) along the first curve and j / (surftab2 - 1) along the side curves), so a mesh of s1 x s2
// vertices has (s1 - 1)(s2 - 1) quads, wound so that the normal is the first-direction tangent crossed with the second-direction tangent. Vertex
// id = j * surftab1 + i. `tolerance` is how far two curve ends may be apart to count as touching. Throws std::invalid_argument when there are
// not exactly four curves, a surftab is below 2 or above 256, the curves do not form one closed loop, or the patch cannot be built.
Mesh EdgeSurfaceMesh(const std::vector<NurbsCurve>& edges, int surftab1, int surftab2, double tolerance = 1e-6);

// ---- Wedge ----

// A closed wedge solid: the rectangle with opposite corners `corner_a` and `corner_b` (their x and y values; the z value of `corner_a` is the base
// level) is the base, `height` is the height of the tall end and may be negative (the wedge hangs down). The tall end is the face at the smaller x:
// the top slopes down to the base along the larger x edge, "tapering toward positive x". Six vertices, five faces (base, tall end, slope and two
// triangular sides), outward faces. Throws std::invalid_argument for a zero height, a zero length or width, or a non-finite value.
Mesh MakeWedgeMesh(const Point3d& corner_a, const Point3d& corner_b, double height);

// The two base corners of a wedge given by the centre of its base and its length (along x), width (along y): centre -/+ half of each.
// Throws std::invalid_argument for a length or width that is not finite and positive.
void WedgeCornersFromCenter(const Point3d& base_center, double length, double width, Point3d* corner_a, Point3d* corner_b);

// ---- Polysolid ----

// Which side of the traced path the wall of a polysolid lies on, looking down the world z axis along the direction of travel.
enum class PolysolidJustify { Left, Center, Right };

// A wall-like solid traced along a path in a horizontal plane: the polyline through `path` (all points at one z level) is thickened by `width`
// (to the left, to both sides or to the right of the direction of travel) and extruded upward by `height` (a negative height extrudes down). At a
// corner of the path the two offset lines are joined at their intersection (a mitre). With `closed` the last point joins the first and the wall is
// a ring; otherwise the two ends are closed with flat end faces. Outward faces, closed mesh. Throws std::invalid_argument for fewer than two
// points (three for a closed path), a point that repeats its neighbour, a path that doubles back on itself (a turn of 180 degrees), points at
// different z levels, a height or width that is not finite and non-zero positive width, or a non-finite point.
Mesh MakePolysolidMesh(const std::vector<Point3d>& path, double height, double width, PolysolidJustify justify, bool closed = false);

// ---- Mesh smoothness level ----

// A mesh object with a smoothness level: `cage` is the control mesh and the object is displayed as the cage after `level` rounds of Catmull-Clark
// subdivision (level 0: the cage itself). A refined object has already had its smoothing baked into `cage` (the cage is the displayed mesh at its level
// and is not subdivided again).
struct SmoothMeshObject {
  Mesh cage;
  int level = 0;
  bool refined = false;
};

// The mesh to display for an object: the cage for level 0 or a refined object, else the cage after `level` Catmull-Clark rounds (all quads from level 1
// on). Throws std::invalid_argument for a negative level.
Mesh SmoothMeshDisplay(const SmoothMeshObject& object);

struct SmoothLessReport {
  int lowered = 0;            // objects whose level went down by one
  std::vector<int> skipped;   // selected objects left unchanged, in the order of the selection
};

// Lowers the smoothness level of every selected object by one, but only for an object at level 1 or higher that is not refined; the other selected
// objects are skipped and listed in `skipped`. Objects that are not selected are never changed. An index selected twice is handled once. Throws
// std::invalid_argument for an index outside the list.
SmoothLessReport LowerMeshSmoothness(std::vector<SmoothMeshObject>& objects, const std::vector<int>& selection);

// ---- Proportional editing ----

// How strongly a vertex at distance d from the selection follows it, inside the influence radius r (t = 1 - d / r, in [0, 1]):
// Constant 1; Linear t; Smooth 3 t^2 - 2 t^3; Sharp t^2; Root sqrt(t); Sphere sqrt(2 t - t^2). Beyond the radius the weight is 0 for every falloff.
enum class Falloff { Constant, Linear, Smooth, Sharp, Root, Sphere };

// The weight above for a distance `distance` >= 0 and a radius > 0. Throws std::invalid_argument for a negative or non-finite distance or a radius
// that is not finite and positive.
double FalloffWeight(Falloff falloff, double distance, double radius);

// Moves the `selected` vertices by `offset` and every other vertex by offset times FalloffWeight of its distance to the nearest selected vertex. The
// distance is the straight distance, or with `connected_only` the length of the shortest path along mesh edges (a vertex that no chain of edges
// connects to the selection does not move). Faces and vertex order are kept; positions are stored as floats; cached normals of the result are dropped. Throws std::invalid_argument for a
// vertex index out of range, a radius that is not finite and positive, or a non-finite offset.
Mesh ProportionalMove(const Mesh& mesh, const std::vector<int>& selected, const Vector3d& offset, double radius, Falloff falloff, bool connected_only = false);

// ---- Legacy 3D arrays ----

// Rectangular 3D array of rows x columns x levels copies. Copy index = (level * rows + row) * columns + column; its translation is
// (column * column_distance, row * row_distance, level * level_distance) (a negative distance runs the other way); copy 0 is the identity. Throws
// std::invalid_argument for a count below 1 or a non-finite distance.
std::vector<ON_Xform> RectangularArray3D(int rows, int columns, int levels, double row_distance, double column_distance, double level_distance);

// Polar 3D array of `count` (at least 2) copies about the axis through `center` and `axis_point`. The copies are `fill_angle` radians (positive turns
// counter-clockwise looking against the axis direction, i.e. by the right-hand rule about the direction centre -> axis_point; |fill_angle| at most 2 pi
// and not 0) apart in total: a full circle (|fill_angle| = 2 pi) spaces them fill_angle / count, a partial one fill_angle / (count - 1), so the last copy
// is at the end of the angle. Copy k is turned by k times the step. With `rotate_items` the copy is that rotation of the object about the axis;
// without it the copy is only moved, by the displacement the rotation gives to `base_point` (the object keeps its orientation). Throws
// std::invalid_argument for a count below 2, a fill angle that is zero, non-finite or beyond a full circle, a zero axis or a non-finite point.
std::vector<ON_Xform> PolarArray3D(int count, double fill_angle, const Point3d& center, const Point3d& axis_point, bool rotate_items, const Point3d& base_point);

// ---- SubD control cages of cones and cylinders ----

enum class SubDPrimitiveKind { Cylinder, Cone, TruncatedCone };

// The control mesh of a SubD cylinder, cone or truncated cone standing on the plane z = 0 with its axis along +z: `sides` corners round (3 or more) and
// `vertical_faces` (1 or more; 1 is allowed) rows of faces up the side. Ring k (k = 0 at the base) has radius bottom_radius + (top_radius - bottom_radius) k /
// vertical_faces and height `height` k / vertical_faces; a cylinder uses top_radius = bottom_radius, a cone has top_radius 0 and its last ring is a single apex
// vertex, a truncated cone needs 0 < top_radius != bottom_radius. The side faces are quads (triangles in the last row of a cone), the base and the flat top
// are triangle fans round a centre vertex; the cage is closed with outward faces. Corner i of every ring lies at the angle 2 pi i / sides. Throws
// std::invalid_argument for fewer than 3 sides, fewer than 1 vertical face, a radius or height that is not finite and positive, or a top radius that does
// not fit the kind.
Mesh MakeSubDPrimitiveCage(SubDPrimitiveKind kind, int sides, int vertical_faces, double bottom_radius, double top_radius, double height);

}  // namespace dino8::kernel
