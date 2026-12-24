#pragma once

// Object constraints as closed-form transform maths (the "world-pose constraint model"). Each function takes the owner's pose and, where the constraint
// has one, the target's pose, and returns the owner's pose after the constraint, blended with the unconstrained pose by the influence. Everything is a pure
// function of its arguments: no document, no scene graph, no evaluation order.
//
// Conventions of the model.
//  * A pose is a location, Euler angles about X, Y and Z in radians and a scale, all in world space. The rotation matrix of the angles (a, b, c) is
//    Rz(c) * Ry(b) * Rx(a): the rotation about X is applied first, matrices are row-major and act on column vectors. Pose angles are stored values;
//    nothing here converts a matrix back to angles.
//  * The solved pose carries its rotation as a 3 x 3 row-major matrix whose columns are the owner's local axes in world space.
//  * Influence w in [0, 1] blends the unconstrained pose and the fully constrained one: locations and scales linearly, rotations by the shortest-arc
//    interpolation of the relative rotation. A disabled constraint returns the unconstrained pose. Influence outside [0, 1] or not finite, a pose
//    with a non-finite number, and every option outside its documented range throw std::invalid_argument (also when the constraint is disabled).
//  * A signed axis is 0..5 for +X, +Y, +Z, -X, -Y, -Z.
//  * Degenerate geometry (the target at the owner's location, a track direction parallel to the lock axis) leaves the owner unchanged.
//  * Shear is outside the model: a matrix with non-orthogonal columns is refused.

#include <vector>

namespace dino8::kernel::cons29 {

struct Vec3 {
  double x = 0.0, y = 0.0, z = 0.0;
};

struct Pose {
  Vec3 loc;
  Vec3 euler;
  Vec3 scale{1.0, 1.0, 1.0};
};

struct Rot3 {
  double m[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1};
};

struct Solved {
  Vec3 loc;
  Rot3 rot;
  Vec3 scale{1.0, 1.0, 1.0};
};

// 4 x 4 row-major affine matrix (last row 0 0 0 1) acting on column points.
struct Mat4 {
  double m[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
};

struct Gate {
  double influence = 1.0;
  bool enabled = true;
};

Rot3 EulerToMatrix(const Vec3& euler);
// The pose as it stands without any constraint: its own location and scale and the matrix of its angles.
Solved Unconstrained(const Pose& pose);
// T * R * S of a pose.
Mat4 PoseToMatrix(const Pose& pose);

struct CopyLocationOptions {
  bool use[3] = {true, true, true};
  bool invert[3] = {false, false, false};
  bool offset = false;  // add the owner's own location to the copied one
};
Solved CopyLocation(const Pose& owner, const Pose& target, const CopyLocationOptions& o, const Gate& g);

struct CopyRotationOptions {
  bool use[3] = {true, true, true};
  bool invert[3] = {false, false, false};
  int mode = 0;  // 0 replace the owner's angle, 1 add the target's angle to the owner's
};
Solved CopyRotation(const Pose& owner, const Pose& target, const CopyRotationOptions& o, const Gate& g);

struct CopyScaleOptions {
  bool use[3] = {true, true, true};
  double power = 1.0;     // the copied scale is the target's scale raised to this power (used target scales must be positive)
  bool multiply = false;  // multiply the owner's own scale by the copied one
};
Solved CopyScale(const Pose& owner, const Pose& target, const CopyScaleOptions& o, const Gate& g);

Solved CopyTransforms(const Pose& owner, const Pose& target, const Gate& g);

struct Limits {
  bool use_min[3] = {false, false, false};
  bool use_max[3] = {false, false, false};
  Vec3 lo;
  Vec3 hi;
};
Solved LimitLocation(const Pose& owner, const Limits& l, const Gate& g);
Solved LimitRotation(const Pose& owner, const Limits& l, const Gate& g);
Solved LimitScale(const Pose& owner, const Limits& l, const Gate& g);

struct LimitDistanceOptions {
  double distance = 1.0;
  int mode = 0;  // 0 stay inside the distance, 1 stay outside it, 2 stay on the sphere of that radius
};
Solved LimitDistance(const Pose& owner, const Pose& target, const LimitDistanceOptions& o, const Gate& g);

struct TrackToOptions {
  int track = 1;  // signed axis of the owner that points at the target
  int up = 2;     // axis 0..2 of the owner turned toward world +Z (toward +Y when the track direction is parallel to Z)
};
Solved TrackTo(const Pose& owner, const Pose& target, const TrackToOptions& o, const Gate& g);

Solved DampedTrack(const Pose& owner, const Pose& target, int track, const Gate& g);

struct LockedTrackOptions {
  int track = 1;  // signed axis that points at the target as closely as the lock allows
  int lock = 2;   // axis 0..2 of the owner that keeps its world direction
};
Solved LockedTrack(const Pose& owner, const Pose& target, const LockedTrackOptions& o, const Gate& g);

struct FloorOptions {
  int axis = 2;         // signed axis of the target that is the plane normal
  double offset = 0.0;  // least signed distance of the owner above the plane
};
Solved Floor(const Pose& owner, const Pose& target, const FloorOptions& o, const Gate& g);

struct StretchToOptions {
  double rest_length = 1.0;  // distance at which the owner's Y scale is unchanged (> 0)
  int volume = 0;            // 0 none, 1 X and Z each by f^-1/2, 2 X by 1/f, 3 Z by 1/f (f = distance / rest length)
};
Solved StretchTo(const Pose& owner, const Pose& target, const StretchToOptions& o, const Gate& g);

struct MaintainVolumeOptions {
  int free_axis = 1;     // axis 0..2 whose scale is kept
  double volume = 1.0;   // product of the three scales after the constraint (> 0)
};
Solved MaintainVolume(const Pose& owner, const MaintainVolumeOptions& o, const Gate& g);

// The inverse an owner stores when "set inverse" is used: the inverse of the target's world matrix at that moment. Throws for a singular matrix.
Mat4 SetInverse(const Mat4& target_world);
// Child Of: the owner's world matrix becomes target_world * stored_inverse * owner_world, then is split into location, rotation and scale.
// Throws when that product has sheared columns or a non-positive determinant.
Solved ChildOf(const Pose& owner, const Mat4& target_world, const Mat4& stored_inverse, const Gate& g);

struct TransformationOptions {
  int source = 0;  // channel of the target read: 0 location, 1 angles, 2 scale
  int dest = 0;    // channel of the owner written
  bool map[3] = {true, true, true};   // destination axes that are written
  int from_axis[3] = {0, 1, 2};       // for each destination axis the source axis read
  double from_lo[3] = {0, 0, 0};
  double from_hi[3] = {1, 1, 1};
  double to_lo[3] = {0, 0, 0};
  double to_hi[3] = {1, 1, 1};
  int mode = 0;  // 0 replace, 1 add to the owner's value
};
Solved Transformation(const Pose& owner, const Pose& target, const TransformationOptions& o, const Gate& g);

struct ClampToOptions {
  int axis = 0;         // axis 0..2 of the owner's location that selects the position along the polyline
  bool cyclic = false;  // wrap the fraction instead of clamping it
};
Solved ClampTo(const Pose& owner, const std::vector<Vec3>& polyline, const ClampToOptions& o, const Gate& g);

}  // namespace dino8::kernel::cons29
