// Time, marker, key-list and strip arithmetic of the kernel's own render and animation settings model (closed forms; no vendor code).
// Frames are numbers on a timeline; every operation takes plain values and returns new values.
// Invalid arguments throw std::invalid_argument.
#pragma once

#include <vector>

namespace dino8 {
namespace kernel {
namespace renderanim2 {

// ---- current frame and frame range -------------------------------------------------------------------------------
struct FrameRange {
  int start;
  int end;
  int current;
};
struct PreviewRange {
  int start;
  int end;
  bool on;
};
struct StepResult {
  int frame;
  bool playing;
};
struct SubFrame {
  int frame;
  double sub;
};

int FrameOffset(int current, int delta);
// seconds of timeline time, converted with frames per second = fps / fps_base and rounded half away from zero.
int JumpTimeByDelta(int current, double seconds, int fps, double fps_base);
// First or last frame of the preview range when it is on, else of the scene range.
int JumpToEndpoint(int start, int end, const PreviewRange& preview, bool to_end);
StepResult AnimationStep(int current, int start, int end, int step, bool loop);
SubFrame ChangeFrame(double frame, bool subframes);
FrameRange SetEndFrame(const FrameRange& r);
FrameRange SetStartFrame(const FrameRange& r);
PreviewRange SetPreviewRange(int a, int b);
PreviewRange ClearPreviewRange(int scene_start, int scene_end);

// ---- keyframe and marker navigation ------------------------------------------------------------------------------
// Next key frame strictly after (forward) or before (backward) current; current is returned when there is none.
double JumpToKeyframe(double current, const std::vector<double>& frames, bool forward);
int JumpToMarker(int current, const std::vector<int>& frames, bool forward);
// Mean of the selected key frames, rounded half away from zero.
int JumpToSelectedMean(const std::vector<double>& selected_frames);

struct Marker {
  int frame;
  bool selected;
};
std::vector<Marker> SelectMarkersAround(const std::vector<Marker>& markers, int current, bool after, bool extend);
std::vector<Marker> MoveSelectedMarkers(const std::vector<Marker>& markers, int delta);
std::vector<Marker> DuplicateSelectedMarkers(const std::vector<Marker>& markers);

// ---- key lists ----------------------------------------------------------------------------------------------------
struct Key {
  double frame;
  double value;
  int interpolation;  // 0 constant, 1 linear, 2 bezier, 3..12 easing curves
  int easing;         // 0 automatic, 1 in, 2 out, 3 in-out
  int type;           // 0..5
  bool selected;
};
std::vector<Key> SetSelectedInterpolation(const std::vector<Key>& keys, int mode);
std::vector<Key> SetSelectedEasing(const std::vector<Key>& keys, int mode);
std::vector<Key> SetSelectedType(const std::vector<Key>& keys, int type);
// mode 0: frames about pivot, 1: values about pivot. The result is ordered by frame (stable).
std::vector<Key> MirrorSelectedKeys(const std::vector<Key>& keys, int mode, double pivot);
std::vector<Key> DeleteSelectedKeys(const std::vector<Key>& keys);
// Copies of the selected keys are placed after their originals; originals are deselected, copies selected.
std::vector<Key> DuplicateSelectedKeys(const std::vector<Key>& keys);
// floor(lowest selected frame), ceil(highest selected frame), on.
PreviewRange PreviewRangeFromKeys(const std::vector<Key>& keys);

// ---- strips ---------------------------------------------------------------------------------------------------------
struct Strip {
  double start;
  double end;
  double action_start;
  double action_end;
  double scale;
  double repeat;
  bool selected;
};
// end = start + (action_end - action_start) * scale * repeat
double StripEnd(const Strip& s);
Strip SyncActionLength(const Strip& s, double action_start, double action_end);
Strip ApplyScale(const Strip& s);
Strip ClearScale(const Strip& s);
std::vector<Strip> SnapStrips(const std::vector<Strip>& strips);
std::vector<Strip> SplitStrip(const Strip& s, double frame);
std::vector<Strip> SwapStrips(const Strip& first, const Strip& second);
PreviewRange PreviewRangeFromStrips(const std::vector<Strip>& strips);

// ---- output size ----------------------------------------------------------------------------------------------------
struct Dimensions {
  int x;
  int y;
  double aspect_x;
  double aspect_y;
};
Dimensions SwapDimensions(const Dimensions& d);

}  // namespace renderanim2
}  // namespace kernel
}  // namespace dino8
