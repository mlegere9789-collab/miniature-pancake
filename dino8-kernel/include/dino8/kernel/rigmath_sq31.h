#pragma once

// Rig mathematics as closed forms (the "rig mathematics model"): rotation-mode conversion, bone frames and roll, bone editing operations, pose-chain
// evaluation, pose sliding, key blending, baking and strip placement. Every function is pure: it takes data and returns the changed data.
//
// Conventions of the model.
//  * Vectors are (x, y, z); quaternions are (w, x, y, z); a 3x3 matrix is row-major and acts on column vectors; a 4x4 matrix is row-major with the
//    translation in the last column.
//  * Rotation modes: 0 quaternion, 1..6 Euler angles in the orders XYZ, XZY, YXZ, YZX, ZXY, ZYX (the first named axis is rotated about first, so XYZ
//    is R = Rz * Ry * Rx), 7 axis-angle stored as (angle, ax, ay, az). Every conversion goes through the unit quaternion with w >= 0.
//  * A bone is a head, a tail and a roll angle in radians. Its frame has the columns X, Y, Z with Y along tail - head; the roll-0 frame is the shortest
//    rotation taking (0,1,0) to Y (a half turn about Z when Y points straight down), and the roll turns the frame about Y by the roll angle.
//  * Anything outside a documented range, a non-finite number or an unusable input throws std::invalid_argument.

#include <array>
#include <cstddef>
#include <string>
#include <vector>

namespace dino8::kernel::rigmath31 {

using V3 = std::array<double, 3>;
using Quat = std::array<double, 4>;
using M3 = std::array<double, 9>;
using M4 = std::array<double, 16>;

struct Rotation {
  int mode = 0;
  std::array<double, 4> v{{1, 0, 0, 0}};
};
Rotation ConvertRotation(const Rotation& in, int to_mode);

struct Bone {
  V3 head{{0, 0, 0}};
  V3 tail{{0, 1, 0}};
  double roll = 0.0;
  bool selected = false;
};
M3 BoneFrame(const V3& head, const V3& tail, double roll);
double CalculateRoll(const V3& head, const V3& tail, const V3& target);
std::vector<Bone> ClearRoll(const std::vector<Bone>& bones, double roll);
std::vector<Bone> SubdivideBone(const Bone& bone, int cuts);
Bone SwitchDirection(const Bone& bone);
Bone SymmetrizeBone(const Bone& bone);
Bone ConnectChild(const Bone& child, const Bone& parent, bool connect);
Bone FillBetween(const V3& a, const V3& b);
std::string AutoSideName(const std::string& name, double head_x);

struct Channels {
  V3 loc{{0, 0, 0}};
  Quat rot{{1, 0, 0, 0}};
  V3 scale{{1, 1, 1}};
};
struct PoseBone {
  Channels c;
  bool selected = false;
};
struct RestBone {
  V3 head{{0, 0, 0}};
  V3 tail{{0, 1, 0}};
  double roll = 0.0;
  int parent = -1;
};
std::vector<PoseBone> ClearPoseTransforms(const std::vector<PoseBone>& bones);
Channels PoseBreakdown(const Channels& prev, const Channels& next, double factor);
Channels BlendWithRest(const Channels& cur, double factor);
Channels BlendToNeighbor(const Channels& cur, const Channels& prev, const Channels& next, double factor);
Channels PushPose(const Channels& cur, const Channels& prev, const Channels& next, double fprev, double fcur, double fnext, double factor);
Channels RelaxPose(const Channels& cur, const Channels& prev, const Channels& next, double fprev, double fcur, double fnext, double factor);
M4 PoseMatrix(const std::vector<RestBone>& rest, const std::vector<Channels>& pose, std::size_t index);
Channels ApplyVisualTransform(const std::vector<RestBone>& rest, const std::vector<Channels>& pose, std::size_t index, const M4& world);

struct KeyPoint {
  double x = 0.0;
  double y = 0.0;
  bool selected = false;
};
std::vector<KeyPoint> BlendKeysToNeighbor(const std::vector<KeyPoint>& keys, double factor);
std::vector<KeyPoint> SmoothKeys(const std::vector<KeyPoint>& keys, double factor);
std::vector<KeyPoint> BakeKeys(const std::vector<KeyPoint>& keys, double start, double end, double step);

struct StripPlacement {
  std::size_t track = 0;
  double start = 0.0;
  double end = 0.0;
};
struct Span {
  double start = 0.0;
  double end = 0.0;
};
StripPlacement PlaceActionStrip(const std::vector<std::vector<Span>>& tracks, double frame, double action_start, double action_end);
Span TransitionBetween(const Span& first, const Span& second);

}  // namespace dino8::kernel::rigmath31
