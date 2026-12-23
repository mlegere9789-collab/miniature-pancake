#pragma once

// Wave 29 mesh-edit family: shading and normals data, edge-ring cuts, face splitting, edge-loop relaxing and per-corner value rotation.
// Headless logic on triangle/quad Meshes; nothing here changes its input (every function returns a new value). The models are the
// plain-maths readings named on each function; they do not claim to reproduce any other application's operator output.

#include <stdexcept>
#include <utility>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_edit.h"

namespace dino8::kernel {

// One normal per face corner, in face order and corner order (3 or 4 entries per face).
using CornerNormals = std::vector<std::vector<Vector3d>>;

// How the face normals around a vertex are weighted when they are averaged: by face area, by the interior angle of the face at the
// vertex, or equally.
enum class NormalWeight { Area, Angle, Equal };

// Shade Flat, selection form: a copy of `face_smooth` (one flag per face, true = smooth shaded) in which every listed face is flat
// (false); unlisted faces keep their flag. Throws std::invalid_argument when `face_smooth` does not have one entry per face or a face
// index is out of range.
std::vector<bool> ShadeFlatFaces(const Mesh& mesh, const std::vector<bool>& face_smooth, const std::vector<int>& faces);

// Shade Flat, whole-object form: one flag per face of the mesh, all false.
std::vector<bool> ShadeFlatAllFaces(const Mesh& mesh);

// The normals a renderer would use at the corners: a corner of a flat face carries the unit normal of its face (the vector area of
// the polygon, normalised); a corner of a smooth face carries the normalised weighted sum of the unit normals of ALL smooth faces that
// use the same vertex (flat faces do not take part). A face of zero area has a zero normal and adds nothing; a smooth corner whose sum
// is zero falls back to the unit normal of its own face. Throws std::invalid_argument when `face_smooth` is not one flag per face.
CornerNormals ShadedCornerNormals(const Mesh& mesh, const std::vector<bool>& face_smooth, NormalWeight weight);

// Split Normals: a copy of `current` in which every corner of every listed face carries that face's unit normal (a zero vector for a
// face of zero area). Throws std::invalid_argument for a `current` that does not match the mesh (face count, corner counts) or a face
// index out of range.
CornerNormals SplitNormals(const Mesh& mesh, const CornerNormals& current, const std::vector<int>& faces);

// Average Normals: a copy of `current` in which every corner at a listed vertex carries one shared normal, the normalised weighted
// sum of the unit normals of ALL faces that use the vertex (smooth or not). A corner whose sum is zero keeps its current normal.
// Same errors as SplitNormals, with a vertex index out of range in place of the face index.
CornerNormals AverageNormals(const Mesh& mesh, const CornerNormals& current, const std::vector<int>& vertices, NormalWeight weight);

// Merge Normals: a copy of `current` in which every corner at a listed vertex carries the normalised plain sum of the current normals
// of all corners at that vertex (they then all agree); a vertex whose sum is zero keeps its corners as they were. Same errors as
// AverageNormals.
CornerNormals MergeNormals(const Mesh& mesh, const CornerNormals& current, const std::vector<int>& vertices);

// Smooth Normal Vectors: `repeat` rounds, each replacing the normal of every vertex that has edge neighbours by the normalisation of
// (1 - factor) * its own + factor * (mean of the neighbours' normals of the previous round); a vertex without neighbours, or whose
// result would be zero, keeps its normal. `vertex_normals` has one entry per vertex. Throws std::invalid_argument for a factor outside
// [0, 1], a negative repeat, a size mismatch or a non-finite component.
std::vector<Vector3d> SmoothNormalVectors(const Mesh& mesh, const std::vector<Vector3d>& vertex_normals, double factor, int repeat);

// Subdivide Edge-Ring: the ring of quads that `start_edge` crosses (each quad is entered through one edge and left through its
// opposite edge, in both directions from the start edge until the ring closes or reaches a boundary edge) is cut by `cuts` new
// edge loops, each crossed edge getting `cuts` new vertices at the fractions k / (cuts + 1) of its length measured from the end that
// lies on the side of `start_edge.first` (the side is carried along the ring). Every ring quad becomes `cuts + 1` quads with the
// winding of the original; vertices keep their indices and the new ones are appended; faces outside the ring are unchanged. Throws
// std::invalid_argument for cuts < 1, an edge that is not in the mesh, an edge used by more than two faces, a ring that meets a
// triangle, revisits a face or closes with a twist.
Mesh SubdivideEdgeRing(const Mesh& mesh, MeshEdgeKey start_edge, int cuts);

// Loop Cut: one cut through the same ring, the new vertices at `fraction` (0 < fraction < 1, measured as above) of each crossed edge.
// Same errors as SubdivideEdgeRing, plus a fraction outside the open interval (0, 1) or not finite.
Mesh LoopCutAt(const Mesh& mesh, MeshEdgeKey start_edge, double fraction);

// Split Concave Faces: every listed quad that has a reflex corner (the turn at the corner, measured as the sine of the turning angle
// about the face normal, is below -tolerance) is replaced by two triangles that share the diagonal from its first reflex corner;
// other faces are unchanged. Throws std::invalid_argument for a negative or non-finite tolerance or a face index out of range.
Mesh SplitConcaveFaces(const Mesh& mesh, const std::vector<int>& faces, double tolerance = 1e-6);

// Split Non-Planar Faces: every listed quad whose two triangles (c0, c1, c2) and (c0, c2, c3) have unit normals more than
// `limit_degrees` apart is replaced by those two triangles; an angle exactly at the limit is kept. Triangles and degenerate quads are
// unchanged. Throws std::invalid_argument for a limit outside [0, 180], not finite, or a face index out of range.
Mesh SplitNonPlanarFaces(const Mesh& mesh, const std::vector<int>& faces, double limit_degrees);

// Relax Edge Loops: the vertices of `loop` (distinct vertex ids, in loop order) are moved toward equal spacing along the polyline they
// form, measured by arc length of the ORIGINAL polyline (open: end vertices stay and vertex i of n goes to arc length L * i / (n - 1);
// `closed`: the closing segment from the last to the first vertex counts, the first vertex stays and vertex i goes to L * i / n).
// With `factor` below 1 a vertex only moves that fraction of the way. Faces are unchanged. Throws std::invalid_argument for a factor
// outside [0, 1], fewer than 2 vertices (3 when closed), a repeated or out-of-range vertex, or a polyline of zero length.
Mesh RelaxEdgeLoop(const Mesh& mesh, const std::vector<int>& loop, bool closed, double factor = 1.0);

// Values stored per face corner (UV pairs: 2 numbers, colours: 4 numbers, or any width): face -> corner -> components.
using CornerValues = std::vector<std::vector<std::vector<double>>>;

// Reverse (UVs or colours): in every listed face the values of the corners are written in the opposite order, new[k] = old[n - 1 - k].
// Unlisted faces are unchanged. Throws std::invalid_argument when `values` does not have the mesh's face and corner counts or a face
// index is out of range.
CornerValues ReverseCornerValues(const Mesh& mesh, const CornerValues& values, const std::vector<int>& faces);

// Rotate (UVs or colours): in every listed face of n corners new[k] = old[(k + steps) mod n] (steps may be negative or larger than n).
// Same errors as ReverseCornerValues.
CornerValues RotateCornerValues(const Mesh& mesh, const CornerValues& values, const std::vector<int>& faces, int steps);

}  // namespace dino8::kernel
