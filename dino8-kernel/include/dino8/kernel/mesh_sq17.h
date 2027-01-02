#pragma once

// Wave 17 mesh squad: selection helpers (select all / loose / random), cylinder and cube UV projection, even spacing of an edge loop,
// and two sculpt masks (from the boundary, from the cavity). Everything is headless logic on a Mesh or on plain index lists; no
// function changes its input.

#include <optional>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_edit.h"
#include "dino8/kernel/types.h"

namespace dino8::kernel {

// ---- Selection ----

// What "(De)select All" does to a selection mask: Toggle selects everything when nothing is selected and otherwise deselects everything; Select selects
// everything; Deselect deselects everything; Invert flips every element.
enum class SelectAction { Toggle, Select, Deselect, Invert };
std::vector<bool> SelectAllAction(const std::vector<bool>& selection, SelectAction action);

// Select Loose Geometry: a vertex is loose when no face uses it; a face is loose when it shares no edge with any other face (each of its edges, an unordered
// pair of corner indices, belongs to this face alone; a face that only touches another one at a corner is loose). With `extend` (the default of the operator)
// the given selections are kept and the loose elements added; without it the result is exactly the loose elements. Both result lists are sorted and free of
// duplicates. Throws std::invalid_argument for an index out of range in the given selections.
struct LooseSelection {
  std::vector<int> vertices, faces;
};
LooseSelection SelectLoose(const Mesh& mesh, const std::vector<int>& selected_vertices, const std::vector<int>& selected_faces, bool extend = true);

// Select Random: picks exactly floor(ratio * n + 0.5) of the n elements of `selection` (the same choice for the same seed, drawn without replacement from all
// n elements, whether selected or not). With `select` the picked elements are added to the selection, otherwise they are removed from it. Throws
// std::invalid_argument for a ratio outside [0, 1] or not a number.
std::vector<bool> SelectRandom(const std::vector<bool>& selection, double ratio, unsigned seed, bool select = true);

// ---- UV projection ----

// Cylinder projection about the vertical axis through `center`: for a corner at d = p - center, u = atan2(d.y, d.x) / (2 pi) + 0.5 (so +x is 0.5, +y 0.75, -y
// 0.25, -x 1) and v = d.z / (2 pi radius) + 0.5, so one unit of u or v is the same length on a cylinder of that radius. A face that crosses the seam at -x
// is unwrapped (corner u values below 0.5 get 1 added when they differ by more than 0.5); a corner on the axis takes the mean u of the other corners of its
// face (0.5 if there are none). One list per face, one UV per corner. Throws std::invalid_argument for a centre that is not finite or a radius that is not
// finite and positive.
std::vector<std::vector<Point2d>> CylinderProjectCornerUVs(const Mesh& mesh, const Point3d& center, double radius);

// Cube projection with a cube of edge `size` about `center`: each face is projected along the axis where its normal (the sum of the cross products of its
// corner fan) is largest in magnitude (the lowest axis wins a tie; a zero normal counts as +z). Seen from outside, u grows to the right and v upwards: +x:
// (y, z); -x: (-y, z); +y: (-x, z); -y: (x, z); +z: (x, y); -z: (-x, y), each as (coordinate - centre) / size + 0.5. Throws std::invalid_argument for a centre that
// is not finite or a size that is not finite and positive.
std::vector<std::vector<Point2d>> CubeProjectCornerUVs(const Mesh& mesh, const Point3d& center, double size);

// ---- Edge loop spacing ----

// Space Edge Loops Evenly: the vertices of `loop` (indices in loop order, no repeats) are moved along the polyline through them so they are equally spaced
// by arc length: an open chain keeps its two end vertices and puts vertex i at arc length i / (n - 1) of the total; a closed one (the last vertex joins
// the first) keeps its first vertex and puts vertex i at i / n of the perimeter. `factor` in [0, 1] blends from the old position (0) to the even one (1). Other
// vertices and all faces are unchanged. A loop of fewer than 3 vertices, or of zero length, is returned unchanged. Throws std::invalid_argument for an index out
// of range, a repeated index or a factor outside [0, 1].
Mesh SpaceEdgeLoopEvenly(const Mesh& mesh, const std::vector<int>& loop, bool closed, double factor = 1.0);

// ---- Sculpt masks ----

// Mask from Boundary: 1 on the vertices of the boundary, falling off linearly with the number of edges from it: a vertex d edge steps away from the nearest
// boundary vertex gets 1 - d / (steps + 1) when d <= steps and 0 beyond (steps = 0 masks the boundary alone). The boundary of Mode::Mesh is every edge used by exactly one
// face; the boundary of Mode::FaceSets is every edge shared by faces of different set ids (`face_sets`, one id per face). Throws std::invalid_argument for steps < 0
// or, in face set mode, a face_sets list whose size is not the face count.
enum class BoundaryMode { Mesh, FaceSets };
std::vector<float> MaskFromBoundary(const Mesh& mesh, BoundaryMode mode, const std::vector<int>& face_sets, int steps);

// Mask from Cavity: per vertex, c = n . (mean of the edge neighbours - vertex) where n is the unit vertex normal (sum of the cross products of the faces around
// the vertex), and the mask is clamp(gain * c, 0, 1): a vertex at the bottom of a dent (neighbours above it along the normal) is masked, a crest or a flat vertex
// is not. A vertex without neighbours or with a zero normal gets 0. Throws std::invalid_argument for a gain that is not finite and positive.
std::vector<float> MaskFromCavity(const Mesh& mesh, double gain);

// ---- Snapping ----

// A snap hit on a mesh edge: the snap point, the distance from the cursor to it and the edge (smaller vertex index, larger vertex index).
struct MeshEdgeSnap {
  Point3d point;
  double distance = 0.0;
  MeshEdgeKey edge;
};

// Snap to Edge Center: the candidates are the midpoints of the edges of the mesh (every edge once, an edge shared by two faces is not doubled); the nearest
// one to `cursor` is hit when its distance is at most `radius` (the edge is included); a tie goes to the lower edge (compared by smaller index, then larger).
// A negative or NaN radius hits nothing; an edge whose ends coincide is ignored. Throws std::invalid_argument for a cursor that is not finite.
std::optional<MeshEdgeSnap> SnapToMeshEdgeCentres(const Mesh& mesh, const Point3d& cursor, double radius);

// Snap to Edge Perpendicular: from the point `from` (where the move started) a candidate is the foot of the perpendicular on an edge, kept only when it lies on
// the edge itself (parameter 0 to 1, the ends included; no clamping, so an edge the perpendicular misses has no candidate); the candidate nearest to `cursor` is
// hit when its distance is at most `radius`; ties and degenerate edges as for the edge centres. Throws std::invalid_argument for a `from` or a cursor that is not finite.
std::optional<MeshEdgeSnap> SnapToMeshEdgePerpendicular(const Mesh& mesh, const Point3d& from, const Point3d& cursor, double radius);

// Snap to Increment: the move from `start` to `current` is rounded on every axis to a whole number of `increment` steps (half way goes to the larger value), so
// the result is start + round((current - start) / increment) * increment and a point already on the start's grid stays; this is relative to the start, not to
// the world grid. Throws std::invalid_argument for an increment that is not finite and positive or a point that is not finite.
Point3d SnapToIncrement(const Point3d& start, const Point3d& current, double increment);

// ---- Soften edges ----

// Soften Edges by the angle between normals: the edges shared by exactly two faces whose unit normals (the cross product sum of the corner fan) differ by at most
// `angle_degrees` (an edge exactly at the angle is soft, with 1e-9 degree of slack for rounding) become soft; an edge of one face, of three or more faces, or one
// next to a face of zero area stays hard. The result is sorted. Throws std::invalid_argument for an angle outside [0, 180] or not a number.
std::vector<MeshEdgeKey> SoftEdgesByAngle(const Mesh& mesh, double angle_degrees);

}  // namespace dino8::kernel
