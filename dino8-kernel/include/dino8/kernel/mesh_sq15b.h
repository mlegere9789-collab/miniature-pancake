#pragma once

// Wave 15 mesh squad, second file: Point Normals to Target.

#include <set>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_edit.h"
#include "dino8/kernel/types.h"

namespace dino8::kernel {

// Point Normals to Target: the custom normal of each listed vertex, as a unit vector, in the order of `vertices`. By default the normal at vertex v is
// (target - v) / |target - v|, the direction from the vertex to the target; with `invert` it is the opposite direction (away from the target). With `align` all listed
// vertices get the one direction from the centre of the listed vertices (their mean) to the target (reversed by `invert`) instead. A vertex that sits at the
// target (or, with `align`, a centre that sits at the target) gets the zero vector. An empty list gives an empty result. Throws std::invalid_argument for a vertex index
// out of range or a target that is not finite.
std::vector<Vector3d> PointNormalsToTarget(const Mesh& mesh, const std::vector<int>& vertices, const Point3d& target, bool invert = false, bool align = false);

// Select Linked with delimit options: the faces reachable from `seed` by stepping across shared edges, where a step across an edge is not taken when `delimit_seam`
// and the edge is in `seams`, when `delimit_sharp` and the edge is in `sharp`, or when `delimit_material` and the two faces have different `materials`. The edges
// of a mesh are the unordered vertex pairs of the faces; listed edges that are not in the mesh are ignored; an edge shared by more than two faces connects all of them
// (unless delimited). The result is sorted and always contains the seed. Throws std::invalid_argument for a seed out of range, and, when `delimit_material`, for a material
// list whose size is not the face count.
struct LinkedDelimit {
  bool seam = false, sharp = false, material = false;
};
std::vector<int> LinkedFacesDelimited(const Mesh& mesh, int seed, const LinkedDelimit& delimit, const std::set<MeshEdgeKey>& seams, const std::set<MeshEdgeKey>& sharp,
                                      const std::vector<int>& materials);

// Sphere Projection of UVs about `center` with the polar axis +z: for a point p with d = p - center, the longitude is atan2(d.y, d.x) and the latitude
// atan2(d.z, hypot(d.x, d.y)); u = longitude / (2 pi) + 0.5 (so +x is 0.5, +y is 0.75, -y is 0.25 and -x is 1, never 0) and v = latitude / pi + 0.5 (the south pole 0, the equator 0.5,
// the north pole 1). The result has one list of UVs per face, one per corner. Across the seam at -x a face is unwrapped: when the u values of its corners (poles
// excluded) differ by more than 0.5, those below 0.5 get 1 added, so a face never spans the sheet; a corner at a pole (or at the centre) takes the mean u of the other
// corners of its face (0.5 when all are poles). Throws std::invalid_argument for a centre that is not finite.
std::vector<std::vector<Point2d>> SphereProjectCornerUVs(const Mesh& mesh, const Point3d& center);

}  // namespace dino8::kernel
