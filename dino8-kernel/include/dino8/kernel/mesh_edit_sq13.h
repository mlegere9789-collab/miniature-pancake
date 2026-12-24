#pragma once

// Wave 13 mesh squad: small edit-mode operators on the triangle/quad Mesh whose definitions are closed forms on the mesh topology or
// geometry. Same conventions as mesh_edit.h: the input is never changed, selections are sorted vertex / face ids, a vertex out of range
// throws std::invalid_argument, vertex positions are stored as floats.

#include <utility>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_edit.h"
#include "dino8/kernel/types.h"

namespace dino8::kernel {

// Select By Pole Count: the vertices whose number of distinct incident edges (valence) compares to `pole_count` as `compare` says
// (Less: valence < pole_count, Equal, Greater, NotEqual). A vertex that no face uses has valence 0. With `exclude_nonmanifold` a vertex is
// skipped when any of its edges is not shared by exactly two faces (a boundary edge or an edge of three or more faces). With `extend` the
// vertices of `current_selection` stay selected; without it the result holds only the matches. Sorted, without duplicates. Throws
// std::invalid_argument for a negative pole_count or a selected vertex out of range.
std::vector<int> SelectVerticesByPoleCount(const Mesh& mesh, int pole_count, SidesCompare compare, bool exclude_nonmanifold = true,
                                           const std::vector<int>& current_selection = {}, bool extend = true);

// Select Linked All: every vertex that is joined by a chain of edges to any of `seeds` (the seeds included), sorted. Faces that touch each
// other only at a vertex are linked through that shared vertex. An empty seed list gives an empty result. Throws std::invalid_argument for a
// vertex out of range.
std::vector<int> LinkedVerticesOf(const Mesh& mesh, const std::vector<int>& seeds);

// Select Linked All for faces: every face whose corners lie in the vertex set LinkedVerticesOf gives for the corners of `seed_faces`; sorted.
// Throws std::invalid_argument for a face out of range.
std::vector<int> LinkedFacesOf(const Mesh& mesh, const std::vector<int>& seed_faces);

// Checker Deselect on vertices: the vertex graph distance d of every vertex from `active` (edges between vertices, through the whole mesh)
// is counted; the pattern repeats with period kept + deselected: a vertex stays selected when (d + offset) mod (kept + deselected) < kept and
// is removed from the selection otherwise. Vertices of `selected` that cannot be reached from `active` stay. Vertices that were not selected
// are never added. The result is the new selection, sorted. Throws std::invalid_argument for kept < 1, deselected < 1, a vertex out of
// range, or an active vertex that is not in `selected`.
std::vector<int> CheckerDeselectVertices(const Mesh& mesh, const std::vector<int>& selected, int active, int deselected = 1, int kept = 1,
                                         int offset = 0);

// Add Cone: a ring of `vertices` points of radius `radius1` at z = -depth / 2 and one of radius `radius2` at z = +depth / 2 (the first point of
// each ring at angle 0 on the +x axis, then counter-clockwise), joined by outward quads (triangles when radius2 is 0, where the top ring
// collapses to one apex vertex at z = +depth / 2). `end_fill` closes the bottom ring and, when radius2 > 0, the top ring (NGon: one polygon
// stored as triangles, TriFan: triangles around one new centre vertex, Nothing: left open). Outward windings. Throws std::invalid_argument for
// fewer than 3 vertices, radius1 <= 0, a negative radius2, a depth <= 0 or a non-finite argument.
Mesh MakeConeMesh(int vertices = 32, double radius1 = 1.0, double radius2 = 0.0, double depth = 2.0, CapFill end_fill = CapFill::NGon);

// Add Grid: x_cells * y_cells quads in the plane z = 0 centred on the origin, spanning `size` in x and in y, wound counter-clockwise seen from
// +z. Vertex (i, j) has id j * (x_cells + 1) + i and lies at ((i / x_cells - 1/2) size, (j / y_cells - 1/2) size, 0); face (i, j) has id
// j * x_cells + i. Throws std::invalid_argument for a cell count below 1 or a size that is not finite and positive.
Mesh MakeGridMesh(int x_cells = 10, int y_cells = 10, double size = 2.0);

// Flip Quad Tessellation: every listed quad (corners a b c d) is rewritten as (b c d a): it is the same polygon with the same winding, but the
// triangle split diagonal a-c becomes b-d. Triangles, unlisted faces, vertices and the face order are unchanged; a face listed twice is turned
// once. Cached face and vertex normals of the result are dropped. Throws std::invalid_argument for a face out of range.
Mesh FlipQuadTessellation(const Mesh& mesh, const std::vector<int>& faces);

// Select More / Select Less on an edge selection (sorted edge keys in and out; an edge key lists the smaller vertex id first). Without
// `face_step`, More adds every edge that shares a vertex with a selected edge, and Less removes every selected edge that has a vertex shared with an unselected edge. With
// `face_step` (the Blender default) More adds every edge of every face that touches a vertex of a selected edge, and Less removes every
// selected edge having a vertex at which some face has an unselected edge. Throws std::invalid_argument for an edge that is not in the mesh.
std::vector<MeshEdgeKey> GrowEdgeSelection(const Mesh& mesh, const std::vector<MeshEdgeKey>& selected, bool face_step = true);
std::vector<MeshEdgeKey> ShrinkEdgeSelection(const Mesh& mesh, const std::vector<MeshEdgeKey>& selected, bool face_step = true);

// Merge by Distance with a selection. Vertices take part when they are in `selected` (an empty list means every vertex takes part). Taking the
// participating vertices in index order, the first one not yet merged becomes the survivor of a cluster and absorbs every later participating
// vertex whose distance to the survivor is at most `distance`; the survivor keeps its position. With `unselected` the vertices that do not take
// part are survivors that never move: a participating vertex within `distance` of one merges into the lowest-numbered such vertex first. Faces
// whose neighbouring corners merge lose the repeated corner (a quad becomes a triangle); a face left with fewer than three corners, or that
// still names a vertex twice apart from its neighbours, is removed; vertices that no face uses are dropped. Throws std::invalid_argument for a negative or non-finite distance or a vertex out of range.
Mesh MergeVerticesByDistance(const Mesh& mesh, double distance, const std::vector<int>& selected = {}, bool unselected = false);

}  // namespace dino8::kernel
