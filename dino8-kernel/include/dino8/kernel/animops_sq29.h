#pragma once

// Animation data operations as closed-form maths (the "animation operations model"): F-curve evaluation with the interpolation and easing modes,
// handle types, extrapolation, a set of key editing operations on curves, pose-bone reset and rest-pose operations, bone-name flipping and channel list
// operations. Every function is a pure function of its arguments: it takes the data and returns the changed data, never touching a document.
//
// Conventions of the model.
//  * A curve is a list of keys with strictly increasing frames x. A key has a value y, a left and a right handle (points in frame/value space), an
//    interpolation mode for the segment that starts at it, an easing for the easing interpolations, a handle type per side and a selected flag.
//    A curve also carries an extrapolation mode (before the first and after the last key) and a selected flag. A curve with no keys cannot be evaluated.
//  * Operations that change keys act on the selected keys only. When a key's value or frame is moved its handles move with it (their offset from the key
//    is kept), then RecalcHandles gives the automatic and vector handles their formula positions again (free and aligned handles keep theirs).
//  * Interpolation. Constant holds the value of the key to the left; Linear is the straight line to the next key; Bezier is the cubic curve through the two
//    keys with the right handle of the left key and the left handle of the right key as inner control points: the control point frames are limited to the
//    segment and scaled together when their reach is more than the segment length, and the cubic is evaluated at the parameter whose frame equals the
//    asked frame. The easing interpolations (sine, quad, cubic, quart, quint, expo, circ) move from the left key's value to the right key's value along
//    the standard easing function of the segment fraction (in, out, or in-out).
//  * Extrapolation. Constant continues the end value. Linear continues along the slope of the end key's outer handle when the end key is Bezier, else
//    along the line through the two end keys (a curve with one key stays constant).
//  * Handle types: 0 free, 1 aligned, 2 vector, 3 auto, 4 auto-clamped. Vector puts a handle a third of the way to the neighbouring key (an end key
//    mirrors the handle of its other side). Auto puts both handles on the line through the key with the slope between its neighbours, a third of the
//    frame distance to each neighbour; the slope of an end key is 0. Auto-clamped is auto with slope 0 at a key whose value is at least the value of both
//    neighbours or at most the value of both neighbours (a local extreme, ties included). Aligned turns its handle to point away from the opposite handle (the left follows the right when both are aligned),
//    keeping its own length.
//  * Interpolation modes: 0 constant, 1 linear, 2 bezier, 3 sine, 4 quad, 5 cubic, 6 quart, 7 quint, 8 expo, 9 circ. Easing: 0 in, 1 out, 2 in-out.
//    Extrapolation: 0 constant, 1 linear.
//  * Anything outside a documented range, a non-finite number, an unsorted curve or an empty selection target the operation needs throws
//    std::invalid_argument.

#include <array>
#include <cstddef>
#include <string>
#include <vector>

namespace dino8::kernel::animops29 {

struct Key {
  double x = 0.0, y = 0.0;
  double lx = 0.0, ly = 0.0;  // left handle
  double rx = 0.0, ry = 0.0;  // right handle
  int interp = 2;
  int easing = 0;
  int left_type = 4;
  int right_type = 4;
  bool selected = false;
};

struct Curve {
  std::vector<Key> keys;
  int extrapolation = 0;
  bool selected = false;
};

// ---- evaluation
double Ease(int interp, int easing, double t);  // interp 3..9, t in [0, 1]
double EvaluateCurve(const Curve& curve, double frame);
void RecalcHandles(Curve& curve);

// ---- settings of the selected keys / curves
Curve SetInterpolation(const Curve& curve, int interp);
Curve SetEasing(const Curve& curve, int easing);
std::vector<Curve> SetExtrapolation(const std::vector<Curve>& curves, int extrapolation);
Curve SetHandleType(const Curve& curve, int type, int side);  // side 0 left, 1 right, 2 both

// ---- key editing
Curve CleanKeys(const Curve& curve, double threshold);
Curve DecimateKeys(const Curve& curve, double margin);
Curve GaussianSmooth(const Curve& curve, double sigma, int radius);
std::vector<double> KeysToSamples(const Curve& curve, int first_frame, int last_frame);
Curve SamplesToKeys(int first_frame, const std::vector<double>& values);
Curve EqualizeHandles(const Curve& curve, int side, double length);
Curve MirrorKeys(const Curve& curve, int axis, double center);  // axis 0 mirrors frames, 1 values
Curve TimeOffsetKeys(const Curve& curve, double current_frame);
Curve PushPullKeys(const Curve& curve, double factor);
Curve ScaleKeysAboutAverage(const Curve& curve, double factor);
Curve ScaleKeysFromNeighbor(const Curve& curve, double factor, int side);  // side 0 left reference, 1 right
Curve BreakdownKeys(const Curve& curve, double factor);
Curve BlendKeysToDefault(const Curve& curve, double factor, double default_value);
std::vector<Curve> DeleteSelectedKeys(const std::vector<Curve>& curves);
std::vector<Curve> InsertKeysAtFrame(const std::vector<Curve>& curves, double frame);
std::vector<Key> CopySelectedKeys(const Curve& curve);
// offset_mode 0: the first copied key lands on the frame, 1: the last one does, 2: no offset. merge_mode 0: pasted keys replace keys at the same
// frame, 1: existing keys inside the pasted frame range are removed first.
Curve PasteKeys(const Curve& curve, const std::vector<Key>& buffer, double frame, int offset_mode, int merge_mode);
Curve EulerDiscontinuityFilter(const Curve& curve);

// ---- pose bones
struct PoseBone {
  int parent = -1;
  std::array<double, 16> rest{{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}};  // row-major, relative to the parent's rest
  std::array<double, 3> loc{{0, 0, 0}};
  std::array<double, 4> quat{{1, 0, 0, 0}};   // w x y z
  std::array<double, 3> euler{{0, 0, 0}};     // XYZ order: R = Rz * Ry * Rx
  std::array<double, 4> axis_angle{{0, 0, 1, 0}};  // angle, axis x y z
  int rotation_mode = 0;                       // 0 quaternion, 1 euler, 2 axis-angle
  std::array<double, 3> scale{{1, 1, 1}};
  bool selected = false;
  std::array<bool, 3> lock_loc{{false, false, false}};
  std::array<bool, 4> lock_rot{{false, false, false, false}};  // w x y z (euler: the x y z entries 1..3)
  std::array<bool, 3> lock_scale{{false, false, false}};
};

std::array<double, 16> PoseMatrix(const PoseBone& bone);  // translation * rotation * scale
std::vector<PoseBone> ClearPoseLocation(const std::vector<PoseBone>& bones);
std::vector<PoseBone> ClearPoseRotation(const std::vector<PoseBone>& bones);
std::vector<PoseBone> ClearPoseScale(const std::vector<PoseBone>& bones);
std::vector<PoseBone> FlipQuaternions(const std::vector<PoseBone>& bones);
// Every bone's rest becomes rest * pose matrix and its pose channels return to identity (parents come before children).
std::vector<PoseBone> ApplyPoseAsRest(const std::vector<PoseBone>& bones);
std::string FlipName(const std::string& name);

// ---- channel lists
struct Channel {
  int id = 0;
  int kind = 0;    // 0 curve channel, 1 group
  int group = -1;  // id of the group a curve channel belongs to, or -1
  bool selected = false;
};
std::vector<Channel> MoveChannels(const std::vector<Channel>& channels, int direction);  // 0 up, 1 down, 2 to top, 3 to bottom
std::vector<Channel> DeleteChannels(const std::vector<Channel>& channels);

}  // namespace dino8::kernel::animops29
