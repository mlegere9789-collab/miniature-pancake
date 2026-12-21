#pragma once

// Wave 13 mesh squad, second group: Select Mirror for edges and faces, and Symmetrize of a plain mesh. Same conventions as mesh_edit.h.

#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_edit.h"
#include "dino8/kernel/types.h"

namespace dino8::kernel {

// Select Mirror in edge mode: the plane through the origin normal to `axis` (0 x, 1 y, 2 z). For each selected edge the counterpart of each end
// vertex is the vertex nearest to its mirror image within `threshold` (as MirroredVertices finds it); the edge is mirrored when both counterparts
// exist and are joined by an edge of the mesh (an edge on the plane is its own image). Edges without such an image contribute nothing. With
// `extend` the selected edges stay in the result. Sorted. Throws std::invalid_argument for an axis outside 0..2, a negative or non-finite
// threshold, or an edge that is not in the mesh.
std::vector<MeshEdgeKey> MirroredEdges(const Mesh& mesh, const std::vector<MeshEdgeKey>& selected, int axis, double threshold = 1e-4, bool extend = false);

// Select Mirror in face mode: a selected face is mirrored when the counterparts of all its corners exist and are exactly the corners of a face of
// the mesh (a face on the plane is its own image). With `extend` the selected faces stay in the result. Sorted. Throws std::invalid_argument for an
// axis outside 0..2, a negative or non-finite threshold or a face out of range.
std::vector<int> MirroredFaces(const Mesh& mesh, const std::vector<int>& selected, int axis, double threshold = 1e-4, bool extend = false);

// Symmetrize of a plain mesh about the plane through the origin normal to `axis`. The source half is the positive side of the plane when
// `from_positive`, the negative side otherwise. A vertex is on the plane when its distance to it is at most `threshold`; plane vertices are moved
// onto the plane. Only the faces whose corners all lie on the source side or on the plane are kept, and the faces that lie entirely in the plane are
// dropped (they would become interior). The result is those faces plus their mirror images: the mirrored copy of every face with reversed corner order
// (a quad 0 1 2 3 becomes 3 2 1 0 on the mirrored vertices), where plane vertices are shared by the two halves and every other vertex is duplicated at its
// mirror position. The kept faces come first, then the mirrored ones in the same order; vertices that no face uses are dropped. Throws
// std::invalid_argument for an axis outside 0..2 or a negative or non-finite threshold.
Mesh SymmetrizeMesh(const Mesh& mesh, int axis, bool from_positive, double threshold = 1e-4);

// Select Boundary of Selected (region to loop): the edges that border the selected faces. An edge is listed when at least one of its faces is
// selected and it is either an edge of the mesh boundary (one face only) or also borders a face that is not selected. Edges between two
// selected faces, and edges of no selected face, are not listed. Sorted. Throws std::invalid_argument for a face out of range.
std::vector<MeshEdgeKey> RegionBoundaryEdges(const Mesh& mesh, const std::vector<int>& selected_faces);

// Add UV Sphere: `rings` bands between the poles and `segments` points around. The north pole is vertex 0 at (0, 0, radius), then ring k = 1 .. rings - 1
// (polar angle pi k / rings from +z, circle radius radius sin(pi k / rings) at height radius cos(pi k / rings)) follows with vertex i of the ring at the
// angle 2 pi i / segments from +x (id 1 + (k - 1) segments + i), and the south pole is the last vertex. The polar bands are triangles, the others
// quads, all wound outward. Throws std::invalid_argument for fewer than 3 segments, fewer than 2 rings or a radius that is not finite and positive.
Mesh MakeUvSphereMesh(int segments = 32, int rings = 16, double radius = 1.0);

// Edge Ring Select: the edges reached from the edge (a, b) by stepping across quads to the opposite edge, in both directions. The edge (p0 p1) of a quad
// (p0 p1 p2 p3) is opposite (p3 p2). The edge reached across a quad is listed; the walk goes on across it only when it has exactly two faces and stops at a boundary edge, at an edge of
// three or more faces and at a face that is not a quad. The start edge is left across every face it has. `closed` is true when the walk comes back to the start edge. The edges are returned sorted. Throws
// std::invalid_argument for an edge that is not in the mesh.
struct MeshEdgeRing {
  std::vector<MeshEdgeKey> edges;
  bool closed = false;
};
MeshEdgeRing EdgeRingThrough(const Mesh& mesh, int a, int b);

}  // namespace dino8::kernel
