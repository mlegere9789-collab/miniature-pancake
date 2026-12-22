// SQ27 outscape: the scene walkthrough with the option to loop back to the first scene. Functions under test: dino8/kernel/outscape_sq27_anim.h. Row: D8-SKETCHUP-CENSUS-0635 (return the animation to the first scene).
// Oracles: the timeline of three scenes at x = 0, 10, 20 with holds of 2 s and moves of 4 s worked out by hand (holds [0, 2], [6, 8], [12, 14]; moves [2, 6], [8, 12], and with the loop [14, 18] from 20 back to 0), the straight-line
// interpolation x = x0 + (x1 - x0) (t - t0) / (t1 - t0), and the frame count floor(duration fps) + 1.
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/outscape_sq27_anim.h"
#include "test_registry.h"

namespace {

namespace os = dino8::kernel::outscape;
using os::Pt3;
using os::SceneAnimation;

void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }
bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }
bool At(const Pt3& p, double x, double y, double z) { return Near(p.x, x, 1e-12) && Near(p.y, y, 1e-12) && Near(p.z, z, 1e-12); }
SceneAnimation Three(bool loop) {
  SceneAnimation a;
  a.scenes = {{0, 0, 1.5}, {10, 5, 1.5}, {20, 0, 3.0}};
  a.holdSeconds = 2.0; a.transitionSeconds = 4.0; a.loopToStart = loop;
  return a;
}

}  // namespace

// D8-SKETCHUP-CENSUS-0635 (loop to the starting scene). Clauses (scenes (0, 0, 1.5), (10, 5, 1.5), (20, 0, 3), hold 2 s, move 4 s): the duration is 3 x 2 + 2 x 4 = 14 s without the loop and 18 s with it; 10 frames per second give 141
// and 181 frames, 24 per second 337 and 433; the camera is at the first scene from 0 to 2 s, half way to the second at 4 s ((5, 2.5, 1.5)), at the second from 6 to 8 s, three quarters of the way from the second to the third scene at 11 s ((17.5, 1.25, 2.625)), at the third from 12 to 14 s; without the loop it stays at the third scene after 14 s (also at 18 and 100 s); with the loop it moves back: at 16 s halfway ((10, 0, 2.25)) and
// at 18 s (and later) it is exactly at the first scene again (0, 0, 1.5), the last frame equals the first frame; a time before 0 or not positive gives the first scene; a transition of 0 jumps (hold 1, move 0, scenes at x = 0 and 5: x = 0 at 0.5 s and 5
// at 1.5 s, duration 2 s); a single scene stays put, with or without the loop (with the loop and a move of 3 s the duration is hold + 3 s); no scenes give duration 0, frame count 0 and the origin; negative or not-a-number hold and move
// count as 0; an fps that is not positive gives 0 frames; the loop changes the duration and the last position (negative control).
D8_EXTRA_TEST(Sq27OutscapeLoopToTheStartingSceneEndsWhereTheWalkthroughBegan) {
  const SceneAnimation open = Three(false), loop = Three(true);
  Chk(Near(os::SceneAnimationDuration(open), 14.0, 1e-12) && Near(os::SceneAnimationDuration(loop), 18.0, 1e-12), "the duration is 14 s without the loop and 18 s with it");
  Chk(os::SceneAnimationFrameCount(open, 10.0) == 141 && os::SceneAnimationFrameCount(loop, 10.0) == 181 && os::SceneAnimationFrameCount(open, 24.0) == 337 && os::SceneAnimationFrameCount(loop, 24.0) == 433, "the frame counts are 141 and 181 at 10 fps and 337 and 433 at 24 fps");
  Chk(At(os::SceneAnimationPosition(open, 0.0), 0, 0, 1.5) && At(os::SceneAnimationPosition(open, 1.0), 0, 0, 1.5) && At(os::SceneAnimationPosition(open, 1.999), 0, 0, 1.5), "the camera holds at the first scene from 0 to 2 s");
  Chk(At(os::SceneAnimationPosition(open, 4.0), 5, 2.5, 1.5) && At(os::SceneAnimationPosition(open, 3.0), 2.5, 1.25, 1.5) && At(os::SceneAnimationPosition(open, 2.0), 0, 0, 1.5), "the first move is straight and steady: x = 2.5 at 3 s, 5 at 4 s");
  Chk(At(os::SceneAnimationPosition(open, 6.0), 10, 5, 1.5) && At(os::SceneAnimationPosition(open, 7.5), 10, 5, 1.5), "the second scene is held from 6 to 8 s");
  Chk(At(os::SceneAnimationPosition(open, 11.0), 17.5, 1.25, 2.625) && At(os::SceneAnimationPosition(open, 9.0), 12.5, 3.75, 1.875) && At(os::SceneAnimationPosition(open, 12.0), 20, 0, 3) && At(os::SceneAnimationPosition(open, 13.9), 20, 0, 3), "the second move reaches (17.5, 1.25, 2.625) at 11 s and the third scene at 12 s");
  Chk(At(os::SceneAnimationPosition(open, 14.0), 20, 0, 3) && At(os::SceneAnimationPosition(open, 18.0), 20, 0, 3) && At(os::SceneAnimationPosition(open, 100.0), 20, 0, 3), "without the loop the camera stays at the last scene");
  Chk(At(os::SceneAnimationPosition(loop, 14.0), 20, 0, 3) && At(os::SceneAnimationPosition(loop, 16.0), 10, 0, 2.25) && At(os::SceneAnimationPosition(loop, 17.0), 5, 0, 1.875) && At(os::SceneAnimationPosition(loop, 15.0), 15, 0, 2.625), "with the loop the camera moves back from the last scene: (10, 0, 2.25) at 16 s");
  Chk(At(os::SceneAnimationPosition(loop, 18.0), 0, 0, 1.5) && At(os::SceneAnimationPosition(loop, 18.5), 0, 0, 1.5) && At(os::SceneAnimationPosition(loop, 1000.0), 0, 0, 1.5), "with the loop the camera is back at the first scene at 18 s and stays");
  const Pt3 first = os::SceneAnimationPosition(loop, 0.0), last = os::SceneAnimationPosition(loop, os::SceneAnimationFrameCount(loop, 10.0) / 10.0 - 0.1);
  Chk(At(first, 0, 0, 1.5) && At(last, 0, 0, 1.5), "the last frame equals the first frame (at 10 fps the 181st frame is at 18 s)");
  Chk(At(os::SceneAnimationPosition(open, -3.0), 0, 0, 1.5) && At(os::SceneAnimationPosition(open, std::nan("")), 0, 0, 1.5) && At(os::SceneAnimationPosition(loop, -0.1), 0, 0, 1.5), "a time before 0 or not a number gives the first scene");
  SceneAnimation jump;
  jump.scenes = {{0, 0, 0}, {5, 0, 0}}; jump.holdSeconds = 1.0; jump.transitionSeconds = 0.0;
  Chk(At(os::SceneAnimationPosition(jump, 0.5), 0, 0, 0) && At(os::SceneAnimationPosition(jump, 1.5), 5, 0, 0) && Near(os::SceneAnimationDuration(jump), 2.0, 1e-12) && os::SceneAnimationFrameCount(jump, 10.0) == 21, "a transition of 0 jumps from scene to scene");
  SceneAnimation one;
  one.scenes = {{3, 4, 5}}; one.holdSeconds = 2.0; one.transitionSeconds = 3.0;
  Chk(At(os::SceneAnimationPosition(one, 0.0), 3, 4, 5) && At(os::SceneAnimationPosition(one, 9.0), 3, 4, 5) && Near(os::SceneAnimationDuration(one), 2.0, 1e-12), "a single scene stays put and lasts one hold");
  one.loopToStart = true;
  Chk(Near(os::SceneAnimationDuration(one), 5.0, 1e-12) && At(os::SceneAnimationPosition(one, 3.5), 3, 4, 5) && At(os::SceneAnimationPosition(one, 5.0), 3, 4, 5), "a single scene with the loop adds a move to itself (duration 5 s) and stays put");
  const SceneAnimation none;
  Chk(os::SceneAnimationDuration(none) == 0.0 && os::SceneAnimationFrameCount(none, 24.0) == 0 && At(os::SceneAnimationPosition(none, 5.0), 0, 0, 0), "no scenes: duration 0, no frames, the origin");
  SceneAnimation neg = Three(false);
  neg.holdSeconds = -2.0; neg.transitionSeconds = std::nan("");
  Chk(Near(os::SceneAnimationDuration(neg), 0.0, 1e-12) && At(os::SceneAnimationPosition(neg, 0.5), 20, 0, 3) && os::SceneAnimationFrameCount(neg, 10.0) == 1, "a negative or not-a-number hold and move count as 0");
  Chk(os::SceneAnimationFrameCount(open, 0.0) == 0 && os::SceneAnimationFrameCount(open, -24.0) == 0 && os::SceneAnimationFrameCount(open, std::nan("")) == 0 && os::SceneAnimationFrameCount(open, INFINITY) == 0 && os::SceneAnimationFrameCount(open, 1.0) == 15, "an fps that is not positive gives 0 frames, 1 fps gives 15");
  Chk(!At(os::SceneAnimationPosition(open, 18.0), 0, 0, 1.5) && At(os::SceneAnimationPosition(loop, 18.0), 0, 0, 1.5) && os::SceneAnimationDuration(open) != os::SceneAnimationDuration(loop), "negative control: the loop changes the duration and the last position");
}
