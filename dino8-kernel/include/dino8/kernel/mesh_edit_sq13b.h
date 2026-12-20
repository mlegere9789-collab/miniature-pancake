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

}  // namespace dino8::kernel
