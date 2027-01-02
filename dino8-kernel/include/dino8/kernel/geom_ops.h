#pragma once

// Construction, extraction and editing operators on meshes, curves, surfaces and solids that the Parity Register asks for and that
// the older headers do not have yet. Every function is a plain value operation (inputs are never changed unless the name says so),
// every closed form the operator must reproduce is stated in its comment, and every failure is std::invalid_argument or a
// Result::Failed, never a silent wrong answer. Kept in its own header so that adding one does not recompile the big ones.

#include <vector>

#include <opennurbs.h>

#include "dino8/kernel/brep.h"
#include "dino8/kernel/curve.h"
#include "dino8/kernel/mesh.h"
#include "dino8/kernel/point_cloud.h"
#include "dino8/kernel/surface.h"
#include "dino8/kernel/types.h"

namespace dino8::kernel {

// ---------------------------------------------------------------------------------------------------------------------------------
// Meshes
// ---------------------------------------------------------------------------------------------------------------------------------

// A mesh cone with `vertical` rows of faces along its height and `radial` faces around it. The base ring is at z = 0 with
// the given radius, the apex at (0, 0, height); ring k (k = 0 .. vertical - 1) has radius radius * (1 - k / vertical) at height
// height * k / vertical, so every row between two rings is a ring of `radial` planar trapezoids (quads) and the top row is a fan of
// `radial` triangles to the apex. With `cap_base` the base is a fan of `radial` triangles around a centre vertex (normal -z). Faces
// are wound outward. Vertex count radial * vertical + 1 (+ 1 with the cap); face count radial * (vertical - 1) quads + radial
// triangles (+ radial cap triangles). Because every horizontal section is the regular radial-gon scaled linearly to zero, the volume
// is exactly (1/3) * (radial / 2) * radius^2 * sin(2 pi / radial) * height. Throws std::invalid_argument for vertical < 1,
// radial < 3 or a radius or height that is not positive and finite.
Mesh MakeConeMeshByCounts(int vertical, int radial, double radius, double height, bool cap_base = true);

// A mesh of the planar region bounded by the closed polyline `corners` (the closing edge is implied; a repeated first corner at the
// end is dropped). The mesh uses exactly the polyline's corners as vertices and n - 2 triangles whose normals follow the right-hand
// rule of the polyline's direction (the Newell normal), so its area equals the polygon area for convex and concave outlines alike.
// Throws std::invalid_argument for fewer than three distinct corners, a corner farther than `planarity_tolerance` from the plane of
// the polygon, a zero-area polygon or a self-crossing outline.
Mesh MeshFromClosedPolyline(const std::vector<Point3d>& corners, double planarity_tolerance = 1e-6);

// The Delaunay triangulation of `points` seen from +z: the triangles are counter-clockwise in the (x, y) plane, no input point lies
// strictly inside the circumcircle of a triangle, the triangles tile the convex hull of the points, and the vertices are the input
// points in input order (z is kept). Duplicate (x, y) locations within 1e-12 of the extent are merged into the first one. For n distinct
// points of which h lie on the boundary of the hull (corners and points on hull edges) there are exactly 2 n - 2 - h triangles.
// Throws std::invalid_argument for fewer than three points or points that are all collinear in (x, y), and std::invalid_argument also when the finished
// triangles do not tile the convex hull within 1e-9 relative (a hull edge lost to points that are almost, but not exactly, collinear along it).
Mesh MeshFromPoints(const std::vector<Point3d>& points);
Mesh MeshFromPoints(const PointCloud& cloud);

// Faces selected by edge length. LongerThan: the face's longest edge is greater than `length`; ShorterThan: its shortest edge is
// less than `length`. Sorted face indices. Throws std::invalid_argument for a length that is not positive and finite.
enum class EdgeLengthTest { LongerThan, ShorterThan };
std::vector<int> FacesByEdgeLength(const Mesh& mesh, double length, EdgeLengthTest test);

// Faces selected by aspect ratio, the longest edge divided by the shortest edge of the face (1 for an equilateral triangle or a
// square; the same measure as MeshQuadQuality::max_aspect). LargerThan: ratio greater than `ratio`; SmallerThan: ratio less than
// `ratio`. Faces with a zero-length edge have an infinite ratio. Sorted. Throws std::invalid_argument for a ratio below 1.
enum class AspectTest { LargerThan, SmallerThan };
std::vector<int> FacesByAspectRatio(const Mesh& mesh, double ratio, AspectTest test);

// Separates the listed faces from a mesh into their own mesh: `extracted` holds those faces (with only the vertices they use) and
// `remaining` all the others; nothing moves, so the areas of the two add up to the area of the input. `faces` lists the original
// indices, sorted and without repeats. Either side may be empty (a mesh with no faces). Throws std::invalid_argument for an index
// out of range.
struct MeshSeparation {
  Mesh extracted;
  Mesh remaining;
  std::vector<int> faces;
};
MeshSeparation SeparateFaces(const Mesh& mesh, const std::vector<int>& faces);

// Unweld: every listed vertex is split so that each face around it owns its own copy at the same position (the first face keeps the
// original index). Vertices that are not listed, and the faces themselves, are unchanged; the vertex count grows by the sum over the
// listed vertices of (faces around it - 1). Throws std::invalid_argument for an index out of range.
Mesh UnweldVertices(const Mesh& mesh, const std::vector<int>& vertices);

// ---------------------------------------------------------------------------------------------------------------------------------
// Curves
// ---------------------------------------------------------------------------------------------------------------------------------

// Smooth the control points of a curve in place: every control point that is not held fixed moves to
// (1 - factor) * p + factor * (mean of its neighbours along the control polygon), simultaneously (every point reads the old
// positions). An inner control point has two neighbours, an end control point one. The displacement is limited to the enabled axes
// (a disabled axis keeps its old coordinate). With `keep_ends` the first and last control point do not move. The knots, the degree and the
// weights are untouched; a rational curve keeps its weights and moves its Euclidean control points. `factor` must lie in [0, 1]
// (throws std::invalid_argument otherwise). Result::NoOpAlreadySatisfied when nothing can move (factor 0, no axis, or
// fewer control points than the rule needs), Result::Failed for a curve without control points.
Result SmoothCurveControlPoints(NurbsCurve& curve, double factor, bool x = true, bool y = true, bool z = true, bool keep_ends = true);

// The least-squares line through points (total least squares: it minimises the sum of squared distances of the points to the line, so it passes
// through the centroid along the principal axis of the covariance matrix). `line` is the segment between the projections of the
// outermost points onto that axis; `rms` (if given) is the root-mean-square distance of the points from the line. Returns false
// for fewer than two points, non-finite input, or points that all coincide (no direction); points whose two largest covariance
// eigenvalues are equal (a round scatter) have no unique line and are refused as well (relative gap below 1e-12).
bool BestFitLine(const std::vector<Point3d>& points, ON_Line& line, double* rms = nullptr);
bool BestFitLineThroughControlPoints(const NurbsCurve& curve, ON_Line& line, double* rms = nullptr);
bool BestFitLineThroughPointCloud(const PointCloud& cloud, ON_Line& line, double* rms = nullptr);

// Replaces the part of `curve` between the parameters t0 and t1 (either order, strictly inside the domain's ends or at them) by the
// straight segment from C(t0) to C(t1): the result is curve[min, t0], then the line, then curve[t1, max]; its length is
// L(curve) - L(curve[t0, t1]) + |C(t0) - C(t1)|. Returns Result::Failed (out untouched) for t0 == t1 within 1e-12 of the domain, a
// parameter outside the domain, a closed curve, or a join that fails.
Result InsertLineIntoCurve(const NurbsCurve& curve, double t0, double t1, NurbsCurve& out);

// One anchor of a chained cubic Bezier curve: the anchor point and its two handles as offsets from the anchor (the control points
// of the neighbouring spans are anchor + in_handle on the span that arrives and anchor + out_handle on the span that leaves).
struct BezierAnchor {
  Point3d point;
  Vector3d in_handle;   // ignored on the first anchor
  Vector3d out_handle;  // ignored on the last anchor
};

// The chained cubic Bezier curve through `anchors`: degree 3, 3 * (n - 1) + 1 control points
// (a0, a0 + out0, a1 + in1, a1, a1 + out1, ...), interior anchors with knot multiplicity 3, domain [0, n - 1] so that span k is
// the Bezier cubic of its four control points over [k, k + 1]. At an anchor the curve is G1 when in_handle and out_handle are
// antiparallel, C1 when in_handle = -out_handle, and has a corner otherwise. Throws std::invalid_argument for fewer than two anchors.
NurbsCurve HandleCurve(const std::vector<BezierAnchor>& anchors);

// Moves the control points of `curve` that lie inside the axis-aligned window [lo, hi] (inclusive, a point on the window boundary
// is inside) by `offset`; every other control point and the knots stay. Returns the number of control points moved through
// `moved` and Result::Ok, or Result::NoOpAlreadySatisfied (curve unchanged) when the window holds none. Throws std::invalid_argument for
// a window with lo > hi on some axis. Weights are kept.
Result StretchCurve(NurbsCurve& curve, const Point3d& lo, const Point3d& hi, const Vector3d& offset, int* moved = nullptr);

// The curves through the rows (`along_u` true: one curve per v index, through the CVCountU() control points of that row) or columns of
// the control net of `surface`: each is the clamped interpolating curve of the given degree (default 3, reduced to
// points - 1 for short rows) through the control points in net order, chord-length parameterised. Returns the curves in
// index order; empty when the surface has fewer than two control points along the chosen direction.
std::vector<NurbsCurve> CurvesThroughSurfaceControlPoints(const NurbsSurface& surface, bool along_u, int degree = 3);

// A freehand stroke as a curve: with `smooth` the cubic interpolating the samples (chord-length parameterised, through every sample), without it
// the degree-1 polyline through the samples (its control points are the samples). Throws std::invalid_argument for fewer than two samples
// or two equal consecutive samples.
NurbsCurve SketchToCurve(const std::vector<Point3d>& samples, bool smooth);

// ---------------------------------------------------------------------------------------------------------------------------------
// Surfaces and solids
// ---------------------------------------------------------------------------------------------------------------------------------

// A paraboloid of revolution: the surface z = r^2 / (4 f) about the axis through `focus` along `direction`, with the vertex a distance
// `focal_length` f behind the focus (vertex = focus - f * d) and the depth `depth` h measured from the vertex along d, so the opening
// has radius R = sqrt(4 f h). The profile is the exact quadratic Bezier parabola, revolved exactly. Closed forms: every surface point
// is as far from the focus as from the directrix plane through focus - 2 f d (the focus property); the capped solid has volume
// (1/2) pi R^2 h = 2 pi f h^2 and the sheet (without cap) the area (pi R / (6 h^2)) ((R^2 + 4 h^2)^(3/2) - R^3). With `solid` the
// opening is closed by a flat disc. Throws std::invalid_argument for a zero direction or a focal length or depth that is not
// positive and finite.
Brep MakeParaboloid(const Point3d& focus, const Vector3d& direction, double focal_length, double depth, bool solid);

// The spheres of the given radius tangent to three planes (plane i has a unit normal n_i and the points x with n_i . x = d_i). A
// sphere centre x is on the side s_i = +1 or -1 of plane i at distance r when n_i . x = d_i + s_i r, so three planes with linearly
// independent normals have exactly eight such spheres, one per choice of the three sides. `sides` holds each sphere's choice
// (+1 on the side the plane's normal points to). The result is empty for planes whose normals are dependent (within 1e-12) and
// throws std::invalid_argument for a radius that is not positive and finite.
struct TangentSphere {
  ON_Sphere sphere;
  int sides[3] = {1, 1, 1};
};
std::vector<TangentSphere> SpheresTangentToThreePlanes(const ON_Plane& a, const ON_Plane& b, const ON_Plane& c, double radius);

// Of the eight spheres of SpheresTangentToThreePlanes the one that lies on the same side of each plane as `near_point`
// (a point exactly on a plane counts as the positive side). Returns false when the planes have no such sphere.
bool SphereTangentToThreePlanesNear(const ON_Plane& a, const ON_Plane& b, const ON_Plane& c, double radius, const Point3d& near_point, ON_Sphere& out);

// ---------------------------------------------------------------------------------------------------------------------------------
// Batch 2: trims, borders, Bezier spans, wrapping, control-point moves, cutting planes, set intersections
// ---------------------------------------------------------------------------------------------------------------------------------

// Removes every exterior trim and every hole trim of every face in one call (the face becomes its whole untrimmed surface) and returns
// how many trim loops were removed. Faces without trims are untouched; the result stays valid.
int UntrimAll(Brep& brep);

// The curves of the Bezier spans of `curve`: the knot vector is raised to full multiplicity (exact knot insertion) and every span
// becomes its own curve of the same degree with degree + 1 control points, defined on the span's own parameter interval. Rational
// weights are carried exactly (the weights of the span are the homogeneous coordinates of the inserted form). The pieces join end to
// end, their domains tile the original domain, and each equals the original curve on its interval. Empty for an invalid curve.
std::vector<NurbsCurve> DecomposeCurveToBeziers(const NurbsCurve& curve);

// The border of a surface or polysurface as joined curves: every edge used by exactly one face (outer and inner borders alike, a plate with a
// hole gives two), chained end to end within `tolerance` into closed curves where they close. A closed solid has no border (empty).
// For a mesh the naked-edge loops become closed degree-1 curves through the loop vertices.
std::vector<NurbsCurve> DuplicateBorder(const Brep& brep, double tolerance = 1e-6);
std::vector<NurbsCurve> DuplicateBorder(const Mesh& mesh);

// Wraps `curve` onto `surface` following the surface's own (u, v) parameters (Apply Curve): the curve is read in the plane `reference`
// as (x, y) plane coordinates inside the rectangle [x0, x1] x [y0, y1]; the point at the fraction (fx, fy) = ((x - x0) / (x1 - x0), (y - y0) / (y1 - y0)) is sent to
// S(u0 + fx (u1 - u0), v0 + fy (v1 - v0)) with [u0, u1] x [v0, v1] the surface domain. The result is the interpolating cubic through
// enough mapped samples that its distance from the exact image is within `tolerance` at the sample midpoints (the sampling doubles
// from 32 up to 4096). Returns Result::Failed when a sample falls outside the rectangle by more than 1e-9, the rectangle is empty
// or the tolerance is not reached.
Result ApplyCurveToSurface(const NurbsCurve& curve, const ON_Plane& reference, double x0, double y0, double x1, double y1,
                           const NurbsSurface& surface, NurbsCurve& out, double tolerance = 1e-4);

// Moves the listed control points (i, j) of `surface` along their own directions: U is the unit vector from control point
// (i - 1, j) to (i + 1, j) (one-sided at the net's edge), V the same along j, and N the unit normal U x V; each point moves by
// du * U + dv * V + dn * N, all directions measured on the net before any point moves. Weights are kept. Returns Result::Failed (surface
// untouched) for an index out of range or a point whose U and V are parallel or zero; Result::NoOpAlreadySatisfied for an empty list.
Result MoveSurfaceControlPointsUVN(NurbsSurface& surface, const std::vector<std::pair<int, int>>& points, double du, double dv, double dn);

// A planar rectangle that cuts through `object` on `plane`: the section of the solid or surface with the plane is measured in plane
// coordinates and the rectangle is its bounding rectangle grown by `margin` on every side (area (w + 2 margin) (h + 2 margin)). Throws
// std::invalid_argument when the plane misses the object.
Brep CutPlane(const Brep& object, const ON_Plane& plane, double margin = 0.0);

// One crossing found by IntersectTwoSets: index into the first set, index into the second set, the point and the parameters.
struct SetIntersection {
  int a_index = -1;
  int b_index = -1;
  Point3d point;
  double ta = 0.0;
  double tb = 0.0;
};

// Intersects every curve of `a` with every curve of `b` in one call (curves inside one set are never intersected with each other) and
// returns the crossings ordered by (a_index, b_index, ta).
std::vector<SetIntersection> IntersectTwoSets(const std::vector<NurbsCurve>& a, const std::vector<NurbsCurve>& b, double tolerance = 1e-6);

// ---------------------------------------------------------------------------------------------------------------------------------
// Batch 3: UV mesh, mesh splitting, SubD cone, line construction options
// ---------------------------------------------------------------------------------------------------------------------------------

// The UV mesh of a mesh: the same faces (same indices) on vertices moved to (u, v, 0) from the mesh's per-vertex texture coordinates, so
// its area is the area in texture space. Throws std::invalid_argument for a mesh without texture coordinates.
Mesh ExtractUvMesh(const Mesh& mesh);

// Pieces of mesh `target` split by the closed mesh `cutter`: `outside` is the part of the target outside the cutter (target minus cutter) and
// `inside` the part inside it (target intersect cutter), both closed meshes; a part with no volume is left empty (FaceCount 0). Their volumes
// add up to the target's. Throws std::runtime_error for an input that is not a closed manifold (as BooleanCombine does).
struct MeshSplitPieces {
  Mesh outside;
  Mesh inside;
};
MeshSplitPieces MeshSplitByMesh(const Mesh& target, const Mesh& cutter);

// Split and close two closed meshes at their intersection: three closed pieces, `a_only` (a minus b), `common` (a intersect b) and `b_only`
// (b minus a); an empty piece has FaceCount 0. a_only + common is a, common + b_only is b, and the three together are the union.
struct MeshBooleanSplitPieces {
  Mesh a_only;
  Mesh common;
  Mesh b_only;
};
MeshBooleanSplitPieces MeshBooleanSplitOfMeshes(const Mesh& a, const Mesh& b);

// A SubD cone: the Catmull-Clark control cage is the cone mesh of MakeConeMeshByCounts (`radial` faces around, `vertical` rows, apex on +z, a base
// fan of triangles when `cap_base`). Same argument checks as MakeConeMeshByCounts.
class SubD;  // declared in subd.h
SubD MakeSubDCone(int vertical, int radial, double radius, double height, bool cap_base = true);

// Line options. All angles are in radians and lengths are model units; the result runs from the start to the end.
// LineFromAngle: from `start` along `reference` turned by `angle` about the axis `plane_normal` (right-hand rule), `length` long.
ON_Line LineFromAngle(const Point3d& start, const Vector3d& reference, double angle, double length, const Vector3d& plane_normal = Vector3d(0, 0, 1));
// LineBisector: from `vertex` along the bisector of the angle between the rays to `a` and `b`, `length` long; false when the rays are
// opposite (no unique bisector) or degenerate.
bool LineBisector(const Point3d& vertex, const Point3d& a, const Point3d& b, double length, ON_Line& out);
// LinePerpendicularToCurve: from `from` to the foot of the perpendicular on `curve` (the closest point, which must be perpendicular: a closest
// point at an end of the curve whose tangent is not perpendicular to the line gives false), and false when `from` lies on the curve.
bool LinePerpendicularToCurve(const Point3d& from, const NurbsCurve& curve, ON_Line& out);
// LinesTangentFromPoint: every line from `from` to a point of the planar `curve` where it touches the curve (the line is tangent there), found by sign
// changes of ((C(t) - P) x T(t)) . plane_normal on 720 samples and refined to 1e-12 in t.
std::vector<ON_Line> LinesTangentFromPoint(const Point3d& from, const NurbsCurve& curve, const Vector3d& plane_normal = Vector3d(0, 0, 1));
// LineVertical: straight up (along `up`) from `start`.
ON_Line LineVertical(const Point3d& start, double length, const Vector3d& up = Vector3d(0, 0, 1));
// LineFromMidpoint: the line whose midpoint is `mid` and which ends in `end` (the other end is 2 mid - end).
ON_Line LineFromMidpoint(const Point3d& mid, const Point3d& end);

// ---------------------------------------------------------------------------------------------------------------------------------
// Batch 4: arc blend
// ---------------------------------------------------------------------------------------------------------------------------------

// The curve of two circular arcs (a biarc) from `p0` leaving along the unit tangent `t0` to `p1` arriving along the unit tangent `t1`, as one degree-2
// rational curve with a double knot at the joint (G1 there). With c = t0 . t1, V = p1 - p0 and t = t0 + t1, the arcs are the ones whose tangent lines meet
// at Q0 = p0 + d t0 and Q1 = p1 - d t1 with the SAME length d, the joint being the midpoint of Q0 Q1 and d the positive root of
// 2 (1 - c) d^2 + 2 (V . t) d - V . V = 0 (equal tangent lengths, which gives |Q0 Q1| = 2 d and so two isosceles tangent triangles, hence true circular arcs). Each arc is the
// rational quadratic with weights (1, cos(sweep / 2), 1). Returns Result::Failed when the data have no such blend: coincident end points, a zero tangent,
// or the degenerate case t0 = t1 with V . t <= 0 (an S-curve needs the end point ahead of the start).
Result ArcBlend(const Point3d& p0, const Vector3d& t0, const Point3d& p1, const Vector3d& t1, NurbsCurve& out);

// The arc blend that joins two curves: from the end of `a` (or its start when `a_at_end` is false, leaving backwards along the curve) to the start of `b` (or its end when
// `b_at_end` is true, arriving against the curve's direction). The end tangents are those of the curves.
Result ArcBlendCurves(const NurbsCurve& a, bool a_at_end, const NurbsCurve& b, bool b_at_end, NurbsCurve& out);

// ---------------------------------------------------------------------------------------------------------------------------------
// Batch 5: hole placement, vertex matching, render mesh
// ---------------------------------------------------------------------------------------------------------------------------------

// Places a hole in face `face_index` of `brep`: the closed polyline `outline` (a repeated first point is dropped) is projected along `direction` onto the
// face's plane and punched out as a new inner loop (Brep::AddHoleLoop). The face must be planar; the projected outline must lie inside the face and
// cross no existing hole. Returns Result::Failed (brep untouched) for a face that is not planar, a direction parallel to the plane, fewer than three distinct points or
// any refusal of AddHoleLoop; throws std::out_of_range for a face index out of range. Straight-edged outlines only.
Result PlaceHole(Brep& brep, int face_index, const std::vector<Point3d>& outline, const Vector3d& direction, double tolerance = 1e-6);

// Matches the positions of the vertex pair (a, b) of a mesh: `ToSecond` puts a on b, `ToFirst` puts b on a, `Midpoint` puts both at the midpoint. The faces
// (indices) and every other vertex stay. Throws std::invalid_argument for a == b or an index out of range.
enum class MatchMode { ToSecond, ToFirst, Midpoint };
Mesh MatchVertexPositions(const Mesh& mesh, int a, int b, MatchMode mode);

// The render mesh of a solid as a separate mesh: its surface tessellated so that every face is within `chord_tolerance` of the surface (adaptive per face) and welded
// into one closed mesh that shares nothing with the Brep (editing the mesh leaves the Brep alone). Throws std::invalid_argument for a tolerance that is not positive
// and finite.
Mesh ExtractRenderMesh(const Brep& brep, double chord_tolerance);

// ---------------------------------------------------------------------------------------------------------------------------------
// Batch 6: contour points
// ---------------------------------------------------------------------------------------------------------------------------------

// One contour point of a curve: the plane's signed distance from the base plane (`offset`, a multiple of the spacing), the point, and the curve parameter.
struct ContourPoint {
  double offset = 0.0;
  Point3d point;
  double t = 0.0;
};

// The points where evenly spaced parallel planes cut a curve: the planes are the base plane moved along its normal by k * spacing for every integer k whose plane can meet the
// curve (the control polygon's extent along the normal bounds the curve), and each crossing is a point of the curve on the plane (to within `tolerance`). Ordered by offset, then parameter.
// A plane that touches the curve at an end point counts when the end point lies on it. Throws std::invalid_argument for a spacing or tolerance that is not positive and finite.
std::vector<ContourPoint> ContourCurvePoints(const NurbsCurve& curve, const ON_Plane& base_plane, double spacing, double tolerance = 1e-9);

// ---------------------------------------------------------------------------------------------------------------------------------
// Batch 7: face sets
// ---------------------------------------------------------------------------------------------------------------------------------

// Initialise sculpt face sets: one id per face, numbered 1, 2, ... in the order of the first face of each set. LooseParts: faces connected across shared edges
// (edges used by more than two faces are not crossed, as FlatLinkedFaces) share an id, so every separate piece is one set. FlatRegions: faces connected across edges whose
// two faces have normals at most `angle_degrees` apart share an id, so the flat patches of a faceted body are sets. Throws std::invalid_argument for a negative or non-finite angle.
enum class FaceSetInit { LooseParts, FlatRegions };
std::vector<int> InitFaceSets(const Mesh& mesh, FaceSetInit mode, double angle_degrees = 30.0);

}  // namespace dino8::kernel
