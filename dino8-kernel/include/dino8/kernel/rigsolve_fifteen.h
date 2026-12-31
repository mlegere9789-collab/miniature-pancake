#pragma once

// Small rigging solvers of the kernel's own rig model (census15): a two-bone inverse kinematics solver with a pole, the bones of an IK chain, bone
// chains with the rotation and scale inheritance flags, the points of a bendy bone, the envelope weight of a bone, envelope scaling, skinning that
// skips bones not marked as deforming, and the vertex mask of selected bones.
// Conventions: vectors are (x, y, z); quaternions (w, x, y, z), normalised on input; a bone points along its local y axis. Anything outside a documented
// range, a non-finite number or an unusable input throws std::invalid_argument.

#include <array>
#include <cstddef>
#include <vector>

#include "dino8/kernel/vertex_weights.h"

namespace dino8::kernel::rigsolvefifteen {

using V3 = std::array<double, 3>;
using Quat = std::array<double, 4>;

struct IkResult {
  V3 mid{{0, 0, 0}};
  V3 end{{0, 0, 0}};
  bool reached = false;
};
// Two bones of lengths l1 and l2 from `root`; the end goes toward `target`, clamped to the reach interval [|l1 - l2|, l1 + l2] along the same direction.
// The middle joint lies in the plane of root, target and `pole`, on the pole's side, then turned about the root-target line by `pole_angle` radians.
IkResult SolveTwoBoneIk(const V3& root, double l1, double l2, const V3& target, const V3& pole, double pole_angle);

// The bones of an IK chain ending at `tip`: `length` bones counted from the tip up its parents (0 = up to the root bone), root side first.
std::vector<int> IkChain(const std::vector<int>& parents, int tip, int length);

struct ChainBone {
  int parent = -1;
  V3 offset{{0, 0, 0}};  // head relative to the parent's head, in the parent's world frame scaled by the parent's world scale
  double length = 1.0;
  Quat rot{{1, 0, 0, 0}};
  double scale = 1.0;
  bool inherit_rotation = true;
  bool inherit_scale = true;
};
struct ChainWorld {
  V3 head{{0, 0, 0}};
  V3 tail{{0, 0, 0}};
  V3 x_axis{{1, 0, 0}};
  double scale = 1.0;
};
// World placement of every bone; a parent index must be smaller than the bone's own.
std::vector<ChainWorld> EvaluateChain(const std::vector<ChainBone>& bones);

// Points i / segments of the cubic through head, head + ease_out * handle_out, tail + ease_in * handle_in, tail (i = 0..segments, 1 <= segments <= 32).
std::vector<V3> BendyBonePoints(const V3& head, const V3& tail, const V3& handle_out, const V3& handle_in, double ease_out, double ease_in, int segments);

struct Envelope {
  V3 head{{0, 0, 0}};
  V3 tail{{0, 1, 0}};
  double head_radius = 0.1;
  double tail_radius = 0.1;
  double falloff = 0.1;
};
// 1 inside the envelope (radius linear from head to tail along the nearest point of the bone), 0 at falloff or more outside it, between them
// 1 - s * s * (3 - 2 s) with s the part of the falloff passed.
double EnvelopeWeight(const Envelope& e, const V3& point);
Envelope ScaleEnvelopeRadii(const Envelope& e, double factor);
Envelope ScaleEnvelopeFalloff(const Envelope& e, double factor);

struct SkinBone {
  std::array<double, 12> matrix{{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0}};  // 3x4 row-major: rotation part then translation column
  bool deform = true;
};
// Weighted blend of the point moved by each deforming bone, weights of bones that do not deform dropped and the rest scaled to add up to 1; a point
// whose deforming weights add up to 0 stays where it is.
V3 SkinPoint(const V3& point, const std::vector<SkinBone>& bones, const std::vector<double>& weights);

// The vertices (ascending) with a weight above 0 in at least one of the selected groups.
std::vector<int> MaskedVertices(const VertexGroupSet& set, const std::vector<int>& selected_groups);

}  // namespace dino8::kernel::rigsolvefifteen
