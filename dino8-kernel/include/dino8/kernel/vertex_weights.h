#pragma once

#include <map>
#include <string>
#include <vector>

#include "dino8/kernel/mesh.h"
#include "dino8/kernel/mesh_edit.h"
#include "dino8/kernel/types.h"

namespace dino8::kernel {

// Named vertex groups of a mesh: for each vertex the groups it belongs to and its weight in each. A vertex belongs to a group when it has
// an entry for it, whatever the weight (a weight of 0 is still membership). Weights are floats.
struct VertexGroupSet {
  std::vector<std::string> names;
  std::vector<std::map<int, float>> weights;  // per vertex: group index -> weight
  int active = 0;                             // index into names, or -1 when there is no group

  explicit VertexGroupSet(int vertex_count = 0) : weights(static_cast<size_t>(vertex_count)) {}
  int VertexCount() const { return static_cast<int>(weights.size()); }
  int GroupCount() const { return static_cast<int>(names.size()); }
  // false when the vertex is not in the group (or an index is out of range)
  bool Weight(int vertex, int group, float& weight) const;
};

// Adds an empty group and returns its index (it becomes the active group when it is the first).
int AddVertexGroup(VertexGroupSet& set, const std::string& name);

// Assign to Vertex Group: the listed vertices get `weight` (0..1) in `group`, replacing a previous weight. Throws
// std::invalid_argument for an index out of range or a weight outside [0, 1].
void AssignToGroup(VertexGroupSet& set, int group, const std::vector<int>& vertices, float weight);

// Remove from Vertex Group / Delete Weight: the listed vertices leave `group`.
void RemoveFromGroup(VertexGroupSet& set, int group, const std::vector<int>& vertices);

// Paste Weight to Selected: the weight that `from_vertex` has in `group` is given to every listed vertex (which joins the group); when
// `from_vertex` is not in the group the call throws std::invalid_argument.
void PasteWeightToVertices(VertexGroupSet& set, int group, int from_vertex, const std::vector<int>& to_vertices);

// Invert Vertex Group: every member's weight w becomes 1 - w. `add_missing` first gives the vertices that are not in the group the
// weight 0 (so they come out as 1); `remove_zero` afterwards drops the members whose weight is 0.
void InvertGroup(VertexGroupSet& set, int group, bool add_missing = true, bool remove_zero = true);

// Normalize Vertex Group: the weights of `group` are divided by the largest one so that the highest becomes 1 (a group whose weights are
// all 0 is left unchanged).
void NormalizeGroup(VertexGroupSet& set, int group);

// Quantize Vertex Weights: every weight of `group` becomes round(w * steps) / steps. Throws std::invalid_argument for steps < 1.
void QuantizeGroup(VertexGroupSet& set, int group, int steps);

// Limit Number of Weights per Vertex: every vertex keeps only its `limit` largest weights (over all groups); the others are removed
// and nothing is renormalised. Equal weights keep the group with the lower index. Throws std::invalid_argument for limit < 0.
void LimitGroupsPerVertex(VertexGroupSet& set, int limit);

// Clean Vertex Group Weights: the members of `group` whose weight is at most `limit` leave it; with `keep_single` a vertex that
// would end up in no group at all keeps its largest weight instead.
void CleanGroup(VertexGroupSet& set, int group, float limit, bool keep_single);

// Sort Vertex Groups by name, case-insensitively with digit runs compared as numbers; weights and the active group follow their group.
void SortGroupsByName(VertexGroupSet& set);

// Select Ungrouped: the vertices that are in no group, sorted.
std::vector<int> UngroupedVertices(const VertexGroupSet& set);

// Normalize All: for every vertex the weights over all its groups are scaled so that they add up to 1. The groups listed in `locked` keep their weights; the other
// weights of the vertex are scaled so that locked and unlocked weights together add up to 1 (a vertex whose locked weights already add up to 1 or more gets 0 for
// its unlocked ones, and one whose unlocked weights are all 0 while the locked ones add up to less than 1 is left as it is). A vertex in no group, or whose
// weights are all 0, is unchanged; membership never changes. With nothing locked a vertex in one group ends with weight 1. Throws std::invalid_argument for a
// locked group index out of range.
void NormalizeAllGroups(VertexGroupSet& set, const std::vector<int>& locked = {});

// ---- operator options -------------------------------------------------------------------------------------------------------------

// Remove from Vertex Group with the operator's two options. The listed vertices leave the ACTIVE group; `all_groups` makes them leave every group
// instead; `all_vertices` ignores the list and applies to every vertex (so the active group, or every group, is emptied). Throws
// std::invalid_argument for a vertex index out of range, and when the active group is needed but there is none (active < 0 or out of range).
void RemoveFromGroups(VertexGroupSet& set, const std::vector<int>& vertices, bool all_groups, bool all_vertices);

// Assign to Vertex Group in edit mode: the SELECTED vertices (`selected` holds one flag per vertex) are assigned to the ACTIVE group with `weight`
// (the tool weight, default 1). Unselected vertices and other groups are unchanged. Throws std::invalid_argument for a flag list of the wrong
// length, a weight outside [0, 1], or no active group.
void AssignSelectedToActiveGroup(VertexGroupSet& set, const std::vector<bool>& selected, float weight = 1.0f);

// Clean Vertex Group Weights over more than one group: `ActiveGroup` the active group only, `AllGroups` every group, `Subset` the listed groups.
// For every vertex each in-scope membership whose weight is AT MOST `limit` (the comparison is inclusive) is removed. With `keep_single` a vertex
// that would then be in no group at all (counting groups outside the scope too) keeps its largest removed weight (the lowest group index on a tie).
// For a one-group scope this is CleanGroup. Throws std::invalid_argument for a group index out of range, a Subset list that is empty, or no
// active group for ActiveGroup.
enum class CleanScope { ActiveGroup, AllGroups, Subset };
void CleanGroups(VertexGroupSet& set, CleanScope scope, const std::vector<int>& subset, float limit, bool keep_single);

// Select Ungrouped with its Extend option and the three select modes. The vertices that are in no group are selected; without `extend` the selection
// held before is cleared first, with `extend` the vertices of `previous` stay selected. Then the selection is flushed to the select mode, as in an
// edit-mode mesh: Vertex mode keeps the selected vertices and selects every edge whose two vertices are selected and every face whose corners all
// are; Edge mode keeps only the vertices that belong to a selected (complete) edge, with those edges and the faces whose edges are all selected;
// Face mode keeps only the faces whose corners are all selected, with their edges and corners. Every list is sorted, edges are (smaller, larger).
// Throws std::invalid_argument when the set does not have one entry per mesh vertex or `previous` names a vertex out of range.
enum class SelectMode { Vertex, Edge, Face };
struct MeshSelection {
  std::vector<int> vertices;
  std::vector<MeshEdgeKey> edges;
  std::vector<int> faces;
};
MeshSelection SelectUngrouped(const Mesh& mesh, const VertexGroupSet& set, SelectMode mode, bool extend, const std::vector<int>& previous);

// WeightVG Edit falloff curves applied to a weight (0..1): Linear w, Sharp w^2, Smooth 3w^2 - 2w^3, Root sqrt(w), Sphere sqrt(2w - w^2),
// Invert 1 - w, Step (w >= 0.5 ? 1 : 0).
enum class WeightFalloff { Linear, Sharp, Smooth, Root, Sphere, Invert, Step };
float MapWeight(WeightFalloff falloff, float weight);

// WeightVG Proximity: for every vertex the weight (d - min_distance) / (max_distance - min_distance) clamped to [0, 1], d being the
// distance to `target` (a point), so min_distance maps to 0 and max_distance to 1 (min above max inverts the ramp). Throws
// std::invalid_argument when the two distances are equal.
std::vector<float> ProximityWeightsToPoint(const Mesh& mesh, Point3d target, double min_distance, double max_distance);
// The same with d the distance to the closest point of `target_surface`.
std::vector<float> ProximityWeightsToMesh(const Mesh& mesh, const Mesh& target_surface, double min_distance, double max_distance);

// Weight Gradient: linear (the projection of the vertex on start -> end, as a fraction clamped to [0, 1]) or radial (the distance
// from `start` divided by |end - start|, clamped to [0, 1]) interpolation from `start_weight` at the start to `end_weight` at the end.
// Throws std::invalid_argument when start and end coincide.
enum class GradientKind { Linear, Radial };
std::vector<float> GradientWeights(const Mesh& mesh, Point3d start, Point3d end, float start_weight, float end_weight, GradientKind kind);

// Sculpt mask operators on one value (0..1) per vertex.
// Mask Flood Fill: Value sets every vertex to `value`, ValueInverse to 1 - value, Invert replaces m by 1 - m.
enum class MaskFill { Value, ValueInverse, Invert };
std::vector<float> FloodFillMask(const std::vector<float>& mask, MaskFill mode, float value = 1.0f);

// Mask Filter over the edge neighbours of `mesh`: Grow gives every vertex the largest value among itself and its neighbours (dilation),
// Shrink the smallest (erosion), Smooth the mean of its neighbours' values. Repeated `iterations` times, each reading the previous
// result. Throws std::invalid_argument for a wrong mask size or iterations < 0.
enum class MaskFilterKind { Grow, Shrink, Smooth };
std::vector<float> FilterMask(const Mesh& mesh, const std::vector<float>& mask, MaskFilterKind kind, int iterations = 1);

}  // namespace dino8::kernel
