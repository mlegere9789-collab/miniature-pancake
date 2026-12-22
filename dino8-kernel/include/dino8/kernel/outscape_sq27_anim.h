#pragma once

// Outscape wave 27, scene animation: a walkthrough that moves the camera from saved scene to saved scene, with the option to return to the first scene at the end. Header-only and free of the document model,
// like outscape_calc.h. Lengths in metres, times in seconds.

#include <algorithm>
#include <cmath>
#include <vector>

#include "dino8/kernel/outscape_anim.h"

namespace dino8::kernel::outscape {

// The scenes are visited in order. The camera stays `holdSeconds` at each scene and moves in a straight line, at constant speed, to the next one in `transitionSeconds` (a negative or not-a-number time counts as
// 0: the camera jumps). With `loopToStart` the camera also moves from the last scene back to the first one after the last hold, so that the animation ends where it began. The first scene is reached at time 0 and
// held until holdSeconds. Duration = n holds + (n - 1) transitions, plus one more transition when the animation loops back. A time before 0 gives the first scene, a time after the end the last position reached.
struct SceneAnimation {
  std::vector<Pt3> scenes;
  double holdSeconds = 2.0, transitionSeconds = 3.0;
  bool loopToStart = false;
};
inline double SceneAnimationClean(double seconds) { return std::isnan(seconds) || seconds < 0.0 ? 0.0 : seconds; }
inline double SceneAnimationDuration(const SceneAnimation& a) {
  const int n = static_cast<int>(a.scenes.size());
  if (n == 0) return 0.0;
  const double hold = SceneAnimationClean(a.holdSeconds), move = SceneAnimationClean(a.transitionSeconds);
  return n * hold + (n - 1 + (a.loopToStart ? 1 : 0)) * move;
}
// The number of frames at `fps` frames per second: the frames at the times k / fps up to and including the end of the animation (a tiny allowance of 1e-9 frames absorbs rounding): floor(duration fps + 1e-9) + 1.
// Zero for no scenes or an fps that is not positive.
inline int SceneAnimationFrameCount(const SceneAnimation& a, double fps) {
  if (a.scenes.empty() || !(fps > 0.0) || !std::isfinite(fps)) return 0;
  return static_cast<int>(std::floor(SceneAnimationDuration(a) * fps + 1e-9)) + 1;
}
inline Pt3 SceneAnimationPosition(const SceneAnimation& a, double t) {
  const int n = static_cast<int>(a.scenes.size());
  if (n == 0) return {};
  const double hold = SceneAnimationClean(a.holdSeconds), move = SceneAnimationClean(a.transitionSeconds);
  const int legs = n - 1 + (a.loopToStart ? 1 : 0);
  if (!(t > 0.0)) return a.scenes[0];
  double start = 0.0;
  for (int i = 0; i <= legs; ++i) {
    const Pt3& from = a.scenes[static_cast<size_t>(i % n)];
    if (t < start + hold) return from;
    start += hold;
    if (i == legs) return from;
    if (t < start + move) {
      const Pt3& to = a.scenes[static_cast<size_t>((i + 1) % n)];
      const double f = (t - start) / move;
      return {from.x + (to.x - from.x) * f, from.y + (to.y - from.y) * f, from.z + (to.z - from.z) * f};
    }
    start += move;
  }
  return a.scenes[static_cast<size_t>(legs % n)];
}

}  // namespace dino8::kernel::outscape
