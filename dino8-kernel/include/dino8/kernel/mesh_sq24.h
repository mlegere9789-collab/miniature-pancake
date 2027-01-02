#pragma once

// Wave 24 mesh squad: polygon-mesh operations on a double-precision face list (FaceMesh): Catmull-Clark and Loop subdivision, topological face
// splits, Laplacian relaxation with fixed vertices, picture-frame and window insets, collapsing, separating and re-diagonalising faces, and
// a clean-up of a Mesh. Headless logic only; nothing here changes its input.

#include <utility>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/types.h"

namespace dino8::kernel {

// A polygon mesh with exact double vertices and faces of three or more corners (counter-clockwise seen from the outside). Unlike Mesh, whose
// vertices are single precision, the positions here are kept exactly as computed, so closed-form subdivision masks can be checked to 1e-12.
struct FaceMesh {
  std::vector<Point3d> vertices;
  std::vector<std::vector<int>> faces;
};

// Reads a Mesh (triangles and quads) into a FaceMesh with the same vertex ids and face order. A triangle keeps three corners, a quad four.
FaceMesh FaceMeshFromMesh(const Mesh& mesh);

// Builds a Mesh from a FaceMesh: triangles and quads are kept as they are, a face of n > 4 corners becomes the fan of n - 2 triangles around
// its first corner. Vertex positions are rounded to single precision. Throws std::invalid_argument for a face with fewer than 3 corners or an
// out-of-range vertex index.
Mesh MeshFromFaceMesh(const FaceMesh& mesh);

// Area of one face: half the length of the Newell vector of its corner loop (exact for planar faces). Throws std::out_of_range for a bad id.
double FaceArea(const FaceMesh& mesh, int face);

// The sum of FaceArea over all faces.
double TotalArea(const FaceMesh& mesh);

// Catmull-Clark subdivision applied `levels` times (0 gives a copy). Every level adds a point at the centre of each face and one on each
// edge and moves every old vertex, and replaces each face of n corners by n quads, so a closed mesh of V vertices, E edges and F faces
// becomes V + E + F vertices and as many quads as the faces have corners in all. Interior rules (n = number of edges at a vertex P):
// face point = mean of the face corners; edge point = (a + b + f1 + f2) / 4 with a and b the edge ends and f1, f2 the two face points;
// new vertex = (Q + 2 R + (n - 3) P) / n with Q the mean of the adjacent face points and R the mean of the midpoints of the n edges.
// Naked (one-face) edges: edge point = midpoint; a vertex on exactly two naked edges moves to (6 P + p1 + p2) / 8 (p1, p2 its two naked
// neighbours) unless `fix_naked_edges` keeps it where it is. A vertex on any other number of naked edges stays. Vertex ids of the result:
// the old vertices first (same ids), then one per edge in order of first use, then one per face. Throws std::invalid_argument for levels
// outside [0, 8], a face with fewer than 3 corners, an index out of range, a face that repeats a vertex, or an edge used by more than two
// faces.
FaceMesh CatmullClark(const FaceMesh& mesh, int levels, bool fix_naked_edges = false);

// Loop subdivision of a triangle mesh applied `levels` times. Every triangle becomes four. Interior edge point = 3/8 (a + b) + 1/8 (c + d)
// (c and d the two opposite corners); naked edge point = midpoint; interior vertex with n neighbours = (1 - n beta) P + beta (sum of the
// neighbours), beta = (1/n) (5/8 - (3/8 + 1/4 cos(2 pi / n))^2); a vertex on exactly two naked edges = 3/4 P + 1/8 (p1 + p2) unless
// `fix_naked_edges` keeps it where it is; other naked-edge vertices stay. Vertex ids as for CatmullClark (old vertices, edges, no face
// points). Throws std::invalid_argument for a face that is not a triangle, plus the CatmullClark input errors.
FaceMesh LoopSubdivide(const FaceMesh& mesh, int levels, bool fix_naked_edges = false);

// Subdivision without smoothing: every new point is a midpoint or a centroid, old vertices never move.
enum class SplitPattern {
  Quad,       // an n-gon becomes n quads around its centroid (corner, edge midpoint, centroid, previous edge midpoint): a quad gives 4
  InnerFace,  // an n-gon becomes n corner triangles (corner, next midpoint, previous midpoint; in corner order) then the polygon through its edge midpoints: a quad gives 4 triangles + 1 quad
  Sierpinski  // a triangle becomes its three corner triangles (the middle one is left out): 3 per triangle
};

// Applies the pattern `levels` times. The edge midpoints are shared between the two faces of an edge. Vertex ids of the result: old
// vertices (same ids), then midpoints in order of first use, then (Quad only) one centroid per face. Throws std::invalid_argument for levels
// outside [0, 8], a face with fewer than 3 corners, an index out of range, or (Sierpinski) a face that is not a triangle.
FaceMesh SplitFaces(const FaceMesh& mesh, SplitPattern pattern, int levels);

// Umbrella Laplacian relaxation: `iterations` times every vertex that is not fixed moves to P + lambda (mean of its edge neighbours - P),
// all vertices updated together from the positions of the previous iteration (Jacobi). A vertex with no edge neighbour stays. `fixed` lists
// vertex ids that never move. Throws std::invalid_argument for iterations < 0, lambda outside [0, 1], a fixed id out of range, or a face with fewer than 3
// corners, a repeated corner or an index out of range.
FaceMesh LaplacianSmooth(const FaceMesh& mesh, int iterations, double lambda, const std::vector<int>& fixed);

// Picture-frame inset: every face gets a flat border of the given width. `widths` holds one distance per face (or a single value used for
// every face). The inner polygon is the face moved inward along its own plane so that each inner edge lies `width` inside the matching outer
// edge (mitred corners, planar faces). The result keeps the old vertices (same ids), appends the inner corners face by face, replaces each
// face by one quad per edge (outer corner i, outer corner i + 1, inner corner i + 1, inner corner i) and, when `keep_inner` is true, adds
// the inner polygon after each face's ring. Throws std::invalid_argument for a width that is not finite and positive, a wrong widths size,
// a face with fewer than 3 corners or an index out of range, and when a width is so large that the inner polygon would turn over (an edge
// of it no longer points the way of the matching outer edge).
FaceMesh PictureFrame(const FaceMesh& mesh, const std::vector<double>& widths, bool keep_inner);

// Window inset: every face is scaled about the mean of its corners by its factor (`scales` holds one per face, or one for all, each in (0, 1))
// and the scaled polygon is the opening. The result keeps the old vertices, appends the opening corners face by face, replaces each face by
// one quad per edge as PictureFrame does and, when `keep_openings` is true, adds the opening polygon (so that the opening area is the square of
// the factor times the face area). Throws std::invalid_argument for a factor outside (0, 1), a wrong scales size, a face with fewer than 3
// corners or an index out of range.
FaceMesh WindowFaces(const FaceMesh& mesh, const std::vector<double>& scales, bool keep_openings);

// Ids of the faces whose area lies in [min_area, max_area] (both limits inclusive), ascending. Throws std::invalid_argument when a limit is
// negative or not finite, or min_area > max_area.
std::vector<int> FacesByArea(const FaceMesh& mesh, double min_area, double max_area);

// Ids of the faces whose area is strictly below `limit`, ascending. Throws std::invalid_argument for a limit that is not finite.
std::vector<int> FacesSmallerThanArea(const FaceMesh& mesh, double limit);

// Ids of the faces that have an edge strictly shorter than `limit`, ascending. Throws std::invalid_argument for a limit that is not finite.
std::vector<int> FacesWithEdgeShorterThan(const FaceMesh& mesh, double limit);

// Ids of the faces that repeat an earlier face: the same corner ids in the same cyclic order or in the exact reverse order. The first
// occurrence is not listed. Ascending.
std::vector<int> DuplicateFaces(const FaceMesh& mesh);

// Collapses every listed face to one vertex. The corner vertices of one face are merged; faces that share vertices merge into the same
// group. Each group is replaced by one vertex at the mean of the positions of its member vertices and keeps the lowest member id's slot;
// the collapsed faces are removed; any other face has its corners renamed to the group vertex, repeated neighbours dropped, and is removed
// when fewer than 3 corners are left (a quad that loses one corner becomes a triangle). Vertices no face uses any more are removed and the
// ids closed up in the original order. Throws std::out_of_range for a face id that does not exist.
FaceMesh CollapseFaces(const FaceMesh& mesh, const std::vector<int>& faces);

// Splits a mesh into the listed faces and the others. `first` is the mesh of the listed faces, `second` the mesh of the rest; each keeps its
// faces in the original order and only the vertices it uses (ids closed up in the original order, positions unchanged). A face listed twice
// counts once. Throws std::out_of_range for a face id that does not exist.
std::pair<FaceMesh, FaceMesh> SeparateFaces(const FaceMesh& mesh, const std::vector<int>& faces);

// Flips the shared edge of two triangles: with the triangles (a, b, c) and (b, a, d) the faces become (a, d, c) and (d, b, c) in the same
// two slots (the orientation is kept). Returns false and changes nothing when the two ids are equal or out of range, a face is not a
// triangle, the triangles do not share an edge walked in opposite directions, the new edge c-d already exists in the mesh, or the four
// corners are not a strictly convex quadrilateral (a planar fold would flip a triangle).
bool SwapDiagonal(FaceMesh* mesh, int face_a, int face_b);

// Merges two triangles that share an edge (walked in opposite directions) into the quadrilateral (a, d, b, c) for the triangles (a, b, c)
// and (b, a, d): the first slot becomes the quad and the second face is removed. Returns false and changes nothing for the same refusals as
// SwapDiagonal except the existing-edge rule.
bool MergeTrianglesToQuad(FaceMesh* mesh, int face_a, int face_b);

// What CleanUpMesh did.
struct CleanUpReport {
  int unreferenced_vertices = 0;  // vertices that no face used
  int welded_vertices = 0;        // vertices merged into another within the tolerance
  int removed_faces = 0;          // faces removed (collapsed by welding, degenerate or duplicate)
};

// Prepares a Mesh for subdivision or thickening: drops vertices no face uses, welds vertices that are at most `tolerance` apart (the lowest id
// survives), removes faces that are degenerate (a repeated corner, or a height - area over the longest edge - not above the tolerance) and faces
// that repeat another face (after the welding, so faces that became equal by it count). Face order is kept. Returns the cleaned mesh and what was removed. Throws std::invalid_argument for a negative or
// non-finite tolerance.
Mesh CleanUpMesh(const Mesh& mesh, double tolerance, CleanUpReport* report = nullptr);

// Drops the vertices that no face uses and closes up the vertex ids in the original order. Faces are unchanged except for their indices.
// `removed` (optional) gets the number dropped.
Mesh RemoveUnreferencedVertices(const Mesh& mesh, int* removed = nullptr);

}  // namespace dino8::kernel
