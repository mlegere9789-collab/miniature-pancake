// SQ9 outscape: clip tests for the Register rows D8-ENSCAPE-VIDEO-0002 (keyframes can be added, moved, deleted and re-timed), -0006 (time of day runs over
// the clip so the sun moves), -0014 (the camera looks at a target that has its own path) and -0016 (automatic exposure is smoothed over time in a clip).
// Functions under test: InsertKey, SetKeyValue, RemoveKey, MoveKeyTime, RigTarget, RigPose, RigShot (outscape_anim.h), SunPositionOf (outscape_sunpath.h) and
// NextExposureScale (outscape_refine.h). Expected values are hand-worked closed forms (linear interpolation, forward vectors from offsets, the hour angle
// advancing 15 degrees per hour, and the steady two-cycle of an exponential filter fed by an alternating input).
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "dino8/kernel/outscape_anim.h"
#include "dino8/kernel/outscape_refine.h"
#include "dino8/kernel/outscape_sunpath.h"
#include "test_registry.h"

namespace {

namespace os = dino8::kernel::outscape;
constexpr double kPi = 3.14159265358979323846;

bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }
bool NearV(const os::Pt3& v, double x, double y, double z, double tol) { return Near(v.x, x, tol) && Near(v.y, y, tol) && Near(v.z, z, tol); }
void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }

}  // namespace

// Editing keyframes. Clauses: a key can be added (sorted into the channel), its value moved, deleted, or its time changed (value and mode kept, order restored,
// a key already at the new time replaced); an index past the end or a non-finite time changes nothing and reports failure; the evaluated curve follows each edit.
D8_EXTRA_TEST(Sq9OutscapeKeyframesCanBeAddedMovedDeletedAndRetimed) {
  using os::KeyInterp;
  os::Channel ch;
  os::InsertKey(ch, 0.0, 0.0);
  os::InsertKey(ch, 2.0, 4.0, KeyInterp::Smooth);
  os::InsertKey(ch, 4.0, 0.0);
  os::InsertKey(ch, 6.0, 6.0);
  // Linear between keys: t=1 -> 2 (between 0 and 4), t=3 -> 2 (the 2 -> 4 smooth segment has its own shape, so test linear parts only), t=5 -> 3.
  Chk(Near(os::EvaluateChannel(ch, 1.0), 2.0, 1e-12) && Near(os::EvaluateChannel(ch, 5.0), 3.0, 1e-12), "start: linear values 2 at t=1 and 3 at t=5");
  // A key added at a time that already has one replaces it, with the new value and mode.
  os::InsertKey(ch, 2.0, 5.0, KeyInterp::Constant);
  Chk(ch.keys.size() == 4 && ch.keys[1].time == 2.0 && ch.keys[1].value == 5.0 && ch.keys[1].interp == KeyInterp::Constant, "adding a key where one exists replaces it (value 5, constant mode)");
  os::InsertKey(ch, 2.0, 4.0, KeyInterp::Smooth);
  // Add a key at t=5 with value 10: the segment 4 -> 5 rises from 0 to 10: t=4.5 -> 5; 5 -> 6 falls from 10 to 6: t=5.5 -> 8.
  os::InsertKey(ch, 5.0, 10.0);
  Chk(ch.keys.size() == 5 && ch.keys[3].time == 5.0 && ch.keys[4].time == 6.0, "adding a key at t=5 keeps the keys sorted (5 keys)");
  Chk(Near(os::EvaluateChannel(ch, 4.5), 5.0, 1e-12) && Near(os::EvaluateChannel(ch, 5.5), 8.0, 1e-12) && os::EvaluateChannel(ch, 5.0) == 10.0, "the curve follows the added key: 5 at t=4.5, 10 at t=5, 8 at t=5.5");
  // Move the key at t=4 (index 2) up from 0 to 8: t=3 -> between (2, 4) smooth and (4, 8): check the exact key value and the linear part 4 -> 5: t=4.5 -> 9.
  Chk(os::SetKeyValue(ch, 2, 8.0) && ch.keys[2].time == 4.0 && ch.keys[2].value == 8.0, "moving the key at t=4 to value 8 keeps its time");
  Chk(os::EvaluateChannel(ch, 4.0) == 8.0 && Near(os::EvaluateChannel(ch, 4.5), 9.0, 1e-12), "the curve follows the moved key: 8 at t=4 and 9 at t=4.5");
  Chk(os::EvaluateChannel(ch, 5.0) == 10.0 && os::EvaluateChannel(ch, 0.0) == 0.0, "other keys keep their values");
  // Delete the key at t=5 (index 3): 4 -> 6 is now one linear segment from 8 to 6: t=5 -> 7.
  Chk(os::RemoveKey(ch, 3) && ch.keys.size() == 4, "deleting the key at t=5 leaves 4 keys");
  Chk(Near(os::EvaluateChannel(ch, 5.0), 7.0, 1e-12) && os::EvaluateChannel(ch, 5.0) != 10.0, "the curve no longer passes through the deleted key: 7 at t=5");
  // Change the time of the key at t=2 (index 1, smooth, value 4) to t=5: it keeps value 4 and the smooth mode and sorts behind the key at t=4.
  Chk(os::MoveKeyTime(ch, 1, 5.0), "changing the time of the key at t=2 to t=5");
  Chk(ch.keys.size() == 4 && ch.keys[0].time == 0.0 && ch.keys[1].time == 4.0 && ch.keys[2].time == 5.0 && ch.keys[3].time == 6.0, "the keys are sorted again: times 0, 4, 5, 6");
  Chk(ch.keys[2].value == 4.0 && ch.keys[2].interp == KeyInterp::Smooth && ch.keys[1].value == 8.0, "the re-timed key keeps its value 4 and its smooth mode");
  Chk(os::EvaluateChannel(ch, 5.0) == 4.0 && Near(os::EvaluateChannel(ch, 2.0), 4.0, 1e-12), "the curve follows: 4 at t=5, and 4 at t=2 (linear from 0 at t=0 to 8 at t=4)");
  // Moving a key onto the time of another key replaces that key.
  Chk(os::MoveKeyTime(ch, 0, 4.0), "moving the first key onto t=4");
  Chk(ch.keys.size() == 3 && ch.keys[0].time == 4.0 && ch.keys[0].value == 0.0 && ch.keys[1].time == 5.0, "the key at t=4 is replaced by the moved key (value 0), 3 keys remain");
  // Invalid edits change nothing.
  const os::Channel before = ch;
  Chk(!os::RemoveKey(ch, 3) && !os::RemoveKey(ch, 99) && !os::SetKeyValue(ch, 3, 1.0) && !os::MoveKeyTime(ch, 3, 1.0) && !os::MoveKeyTime(ch, 0, std::nan("")) && !os::MoveKeyTime(ch, 0, INFINITY),
      "an index past the end or a non-finite time is refused");
  bool same = ch.keys.size() == before.keys.size();
  for (size_t i = 0; same && i < ch.keys.size(); ++i) same = ch.keys[i].time == before.keys[i].time && ch.keys[i].value == before.keys[i].value && ch.keys[i].interp == before.keys[i].interp;
  Chk(same, "and leave the channel exactly as it was");
  Chk(os::RemoveKey(ch, 0) && os::RemoveKey(ch, 0) && os::RemoveKey(ch, 0) && ch.keys.empty() && os::EvaluateChannel(ch, 4.0) == 0.0 && !os::RemoveKey(ch, 0), "deleting every key leaves an empty channel that evaluates to 0");
}

// Look-at target with its own path. Clauses: the target is animated by its own tracks, with its own key times, independent of the camera path; the forward
// direction at any time is the unit offset from the camera position to the target position of that time; the camera position is not changed by moving the target.
D8_EXTRA_TEST(Sq9OutscapeCameraLooksAtATargetThatHasItsOwnPath) {
  namespace o = os;
  // Static camera at (0,0,1.6); the target walks (-10,20,1.6) -> (10,20,1.6) in 10 s (linear). At t=2.5 the target is at (-5,20,1.6): offset (-5,20,0), length sqrt(425).
  {
    o::CameraRig rig;
    for (int i = 0; i < 3; ++i) {
      o::InsertKey(rig.position[i], 0.0, i == 2 ? 1.6 : 0.0);
      o::InsertKey(rig.position[i], 10.0, i == 2 ? 1.6 : 0.0);
    }
    o::InsertKey(rig.target[0], 0.0, -10.0); o::InsertKey(rig.target[0], 10.0, 10.0);
    o::InsertKey(rig.target[1], 0.0, 20.0);  o::InsertKey(rig.target[1], 10.0, 20.0);
    o::InsertKey(rig.target[2], 0.0, 1.6);   o::InsertKey(rig.target[2], 10.0, 1.6);
    const double n = std::sqrt(425.0);
    Chk(NearV(o::RigPose(rig, 2.5).forward, -5 / n, 20 / n, 0, 1e-12), "t=2.5: the camera looks at (-5,20): forward (-5,20,0)/sqrt(425)");
    Chk(NearV(o::RigPose(rig, 5.0).forward, 0, 1, 0, 1e-12), "t=5: the target is straight ahead, forward (0,1,0)");
    Chk(NearV(o::RigPose(rig, 7.5).forward, 5 / n, 20 / n, 0, 1e-12), "t=7.5: forward (5,20,0)/sqrt(425)");
    Chk(NearV(o::RigPose(rig, 2.5).position, 0, 0, 1.6, 0.0) && NearV(o::RigPose(rig, 7.5).position, 0, 0, 1.6, 0.0), "the camera itself does not move while the target does");
    // Negative control: a target that does not move gives the same forward at every time.
    o::CameraRig fixed = rig;
    fixed.target[0] = o::Channel{};
    o::InsertKey(fixed.target[0], 0.0, 3.0);
    Chk(NearV(o::RigPose(fixed, 1.0).forward, o::RigPose(fixed, 9.0).forward.x, o::RigPose(fixed, 9.0).forward.y, o::RigPose(fixed, 9.0).forward.z, 0.0), "a target that stays put gives one forward direction at every time");
  }
  // The camera and the target have different key times: camera keys at t = 0, 4, 10 along x; target keys at t = 0, 2, 6, 10 along y; evaluated independently.
  {
    o::CameraRig rig;
    o::InsertKey(rig.position[0], 0.0, 0.0); o::InsertKey(rig.position[0], 4.0, 8.0); o::InsertKey(rig.position[0], 10.0, 8.0);
    o::InsertKey(rig.position[1], 0.0, 0.0); o::InsertKey(rig.position[2], 0.0, 0.0);
    o::InsertKey(rig.target[0], 0.0, 8.0);
    o::InsertKey(rig.target[1], 0.0, 0.0);  o::InsertKey(rig.target[1], 2.0, 10.0); o::InsertKey(rig.target[1], 6.0, 10.0); o::InsertKey(rig.target[1], 10.0, 0.0);
    o::InsertKey(rig.target[2], 0.0, 0.0);
    // t=3: camera x = 6 (between 0 and 8 over 0..4), target (8, y): y between keys (2:10) and (6:10) = 10 -> offset (2,10,0), length sqrt(104).
    const o::CameraPose p = o::RigPose(rig, 3.0);
    Chk(NearV(p.position, 6, 0, 0, 1e-12), "t=3: the camera is at x = 6 from its own keys");
    Chk(NearV(p.forward, 2 / std::sqrt(104.0), 10 / std::sqrt(104.0), 0, 1e-12), "t=3: the target is at (8,10) from its own keys: forward (2,10,0)/sqrt(104)");
    // t=8: camera x = 8 (held between 4 and 10), target y = 10 + (0 - 10) * (8 - 6) / 4 = 5 -> offset (0,5,0): forward (0,1,0).
    Chk(NearV(o::RigPose(rig, 8.0).forward, 0, 1, 0, 1e-12) && NearV(o::RigTarget(rig, 8.0), 8, 5, 0, 1e-12), "t=8: the target is at (8,5) and straight ahead of the camera at x = 8");
  }
  // A target on a circle (R = 10 around the camera at the origin, one turn in 12 s, Smooth keys each second, the turn passing through the key points exactly): at every key time the
  // forward direction is the unit target position, (cos, sin, 0) of the key angle.
  {
    o::CameraRig rig;
    for (int i = 0; i < 3; ++i) { o::InsertKey(rig.position[i], 0.0, 0.0); o::InsertKey(rig.position[i], 12.0, 0.0); }
    for (int k = 0; k <= 12; ++k) {
      const double th = 2.0 * kPi * k / 12.0;
      o::InsertKey(rig.target[0], k, 10.0 * std::cos(th), o::KeyInterp::Smooth);
      o::InsertKey(rig.target[1], k, 10.0 * std::sin(th), o::KeyInterp::Smooth);
      o::InsertKey(rig.target[2], k, 0.0, o::KeyInterp::Smooth);
    }
    bool ok = true;
    for (int k = 0; k <= 12; ++k) {
      const double th = 2.0 * kPi * k / 12.0;
      if (!NearV(o::RigPose(rig, k).forward, std::cos(th), std::sin(th), 0, 1e-12)) ok = false;
    }
    Chk(ok, "a target circling the camera: at all 13 key times the forward direction is (cos, sin, 0) of the key angle");
    // Halfway between keys the smooth path stays close to the circle: direction within 0.5 degrees of the true angle (k + 0.5) * 30 degrees.
    bool near = true;
    for (int k = 0; k < 12; ++k) {
      const double th = 2.0 * kPi * (k + 0.5) / 12.0;
      const o::Pt3 f = o::RigPose(rig, k + 0.5).forward;
      const double c = f.x * std::cos(th) + f.y * std::sin(th);
      if (std::acos(std::min(1.0, c)) * 180.0 / kPi > 0.5) near = false;
    }
    Chk(near, "halfway between keys the look direction is within 0.5 degrees of the true direction (30 degree steps)");
  }
}

// Time of day over a clip. Clauses: the time-of-day track gives each frame its clock time; the sun follows the clock (hour angle 15 degrees per hour), climbs in the
// morning, peaks near solar noon and descends, moves from east to west and changes direction a lot over the clip; a constant time-of-day track keeps the sun still.
D8_EXTRA_TEST(Sq9OutscapeTimeOfDayRunsOverTheClipAndMovesTheSun) {
  os::CameraRig rig;
  os::InsertKey(rig.timeOfDayHours, 0.0, 9.0);
  os::InsertKey(rig.timeOfDayHours, 6.0, 15.0);
  const double fps = 10.0;
  const int frames = os::FrameCount(6.0, fps);  // 60 frames, 0.1 hour of sun time each
  Chk(frames == 60, "a 6 s clip at 10 fps has 60 frames");
  os::SunSetting site;
  site.year = 2026; site.month = 6; site.day = 21; site.utcOffsetHours = 1.0; site.latDeg = 48.2; site.lonDeg = 16.37;
  std::vector<os::SunPosition> sun;
  std::vector<double> clock;
  std::vector<os::Pt3> dir;
  for (int f = 0; f < frames; ++f) {
    site.clockHours = os::RigShot(rig, os::FrameTime(f, fps)).timeOfDayHours;
    clock.push_back(site.clockHours);
    sun.push_back(os::SunPositionOf(site));
    dir.push_back(os::SunDirection(site));
  }
  Chk(clock[0] == 9.0 && Near(clock[30], 12.0, 1e-12) && Near(clock[59], 14.9, 1e-12), "frame 0 is at 9:00, frame 30 at 12:00, the last frame at 14:54 (9 + 6 * 59 / 60)");
  // Hour angle: 15 degrees per hour of clock time, i.e. 1.5 degrees per frame (0.1 h), to 0.005 degrees.
  bool step = true;
  for (int f = 1; f < frames; ++f)
    if (!Near(sun[f].hourAngleDeg - sun[f - 1].hourAngleDeg, 1.5, 0.005)) step = false;
  Chk(step, "the hour angle advances 1.5 degrees every frame (15 degrees an hour)");
  // The highest sun is at the frame nearest solar noon: clock = 12 - lon/15 + tz - E/60; on 21 June at 16.37 E in zone +1 that is 11.93 h (E = -1.7 min) give or take 0.1 h.
  int best = 0;
  for (int f = 1; f < frames; ++f)
    if (sun[f].elevationDeg > sun[best].elevationDeg) best = f;
  Chk(clock[best] > 11.75 && clock[best] < 12.15, "the highest sun is at a frame whose clock time is within 11:45 to 12:09 (solar noon about 11:56)");
  bool climbs = true, falls = true, cw = true;
  for (int f = 1; f <= best; ++f) climbs = climbs && sun[f].elevationDeg > sun[f - 1].elevationDeg;
  for (int f = best + 1; f < frames; ++f) falls = falls && sun[f].elevationDeg < sun[f - 1].elevationDeg;
  for (int f = 1; f < frames; ++f) cw = cw && sun[f].azimuthDeg > sun[f - 1].azimuthDeg;
  Chk(climbs && falls && cw, "the elevation rises to the peak frame and falls after it, and the azimuth grows at every frame (east to west through south)");
  Chk(sun[0].azimuthDeg < 150.0 && sun[frames - 1].azimuthDeg > 210.0 && sun[0].elevationDeg > 20.0, "the clip starts with a high sun in the south-east and ends with it in the south-west");
  const double dot = dir[0].x * dir[frames - 1].x + dir[0].y * dir[frames - 1].y + dir[0].z * dir[frames - 1].z;
  Chk(std::acos(dot) * 180.0 / kPi > 70.0, "the sun direction of the first and the last frame are more than 70 degrees apart");
  // The direction vector of a frame is (sin A cos E, cos A cos E, sin E) for azimuth A (from north, clockwise) and elevation E, north along +y.
  {
    bool ok = true;
    for (int f : {0, 17, 30, 44, 59}) {
      const double az = sun[f].azimuthDeg * kPi / 180.0, el = sun[f].elevationDeg * kPi / 180.0;
      if (!NearV(dir[f], std::sin(az) * std::cos(el), std::cos(az) * std::cos(el), std::sin(el), 1e-12)) ok = false;
    }
    Chk(ok, "each frame's sun direction is (sin A cos E, cos A cos E, sin E)");
  }
  // A constant time of day keeps the sun still.
  os::CameraRig still;
  os::InsertKey(still.timeOfDayHours, 0.0, 10.0);
  os::InsertKey(still.timeOfDayHours, 6.0, 10.0);
  site.clockHours = os::RigShot(still, 0.0).timeOfDayHours;
  const os::Pt3 d0 = os::SunDirection(site);
  site.clockHours = os::RigShot(still, 5.9).timeOfDayHours;
  const os::Pt3 d1 = os::SunDirection(site);
  Chk(d0.x == d1.x && d0.y == d1.y && d0.z == d1.z, "with a constant time-of-day track the sun does not move");
}

// Smoothed automatic exposure in a clip. Clauses: with a time constant the exposure scale follows a flickering scene much less than without; for a scene that
// alternates between two luminances each frame the steady two-cycle of the scale has peak-to-peak size a / (2 - a) times the swing of the targets and the sum
// of the two values equals the sum of the targets, where a = 1 - exp(-dt / tau); with tau = 0 the scale follows every frame.
D8_EXTRA_TEST(Sq9OutscapeAutomaticExposureIsSmoothedOverTheClip) {
  using os::ExposureMode;
  // Target scale for luminance L is 1 / (9.6 L): 1000 -> 1.0416667e-4, 250 -> 4.1666667e-4 (swing 3.125e-4). Frames at 24 fps, time constant 0.5 s: a = 1 - exp(-1/12).
  const double dt = 1.0 / 24.0, tau = 0.5;
  const double sA = 1.0 / (9.6 * 1000.0), sB = 1.0 / (9.6 * 250.0);
  const double alpha = 1.0 - std::exp(-dt / tau);
  double scale = sA;
  std::vector<double> trace;
  for (int f = 0; f < 600; ++f) {
    const double L = (f % 2 == 0) ? 1000.0 : 250.0;
    scale = os::NextExposureScale(ExposureMode::Automatic, 12.0, L, scale, dt, tau, -4.0, 20.0);
    trace.push_back(scale);
  }
  const double u = trace[598], v = trace[599];  // after frames of luminance 1000 (even) and 250 (odd)
  // Steady two-cycle: u = v + a (sA - v), v = u + a (sB - u)  =>  u + v = sA + sB and u - v = a (sA - sB) / (2 - a).
  Chk(Near(u + v, sA + sB, 1e-12), "the two steady values add up to the sum of the two target scales");
  Chk(Near(std::fabs(u - v), alpha * (sB - sA) / (2.0 - alpha), 1e-12), "the steady swing of the scale is a / (2 - a) times the swing of the targets (1.3e-5 against 3.1e-4)");
  Chk(u < v && std::fabs(u - v) < 0.05 * (sB - sA), "the smoothed scale swings by less than 5 percent of the unsmoothed swing, the brighter frame having the smaller scale");
  // Without a time constant the scale follows every frame exactly.
  double raw = sA;
  bool follows = true;
  for (int f = 0; f < 10; ++f) {
    const double L = (f % 2 == 0) ? 250.0 : 1000.0;
    raw = os::NextExposureScale(ExposureMode::Automatic, 12.0, L, raw, dt, 0.0, -4.0, 20.0);
    if (!Near(raw, 1.0 / (9.6 * L), 1e-15)) follows = false;
  }
  Chk(follows, "with a zero time constant the scale jumps to the target every frame");
  // A paused clock (dt = 0) holds the scale; manual exposure does not flicker at all.
  Chk(os::NextExposureScale(ExposureMode::Automatic, 12.0, 250.0, 7e-4, 0.0, tau, -4.0, 20.0) == 7e-4, "with dt = 0 the scale is held");
  double manualFirst = os::NextExposureScale(ExposureMode::Manual, 12.0, 1000.0, scale, dt, tau, -4.0, 20.0);
  double manualSecond = os::NextExposureScale(ExposureMode::Manual, 12.0, 250.0, manualFirst, dt, tau, -4.0, 20.0);
  Chk(manualFirst == manualSecond && Near(manualFirst, 1.0 / 4915.2, 1e-18), "manual exposure gives the same scale on bright and dark frames");
  // One step by hand: current 4e-4, target 1/(9.6 * 1000) = 1.0416667e-4, a = 0.0799556 -> 4e-4 + a (1.0416667e-4 - 4e-4) = 4e-4 - 0.0799556 * 2.9583333e-4 = 3.76347e-4.
  const double one = os::NextExposureScale(ExposureMode::Automatic, 12.0, 1000.0, 4e-4, dt, tau, -4.0, 20.0);
  Chk(Near(one, 4e-4 + alpha * (sA - 4e-4), 1e-15) && Near(alpha, 0.0799556, 1e-6) && Near(one, 3.76347e-4, 1e-9), "one step by hand: 4e-4 moves 8.0 percent of the way to 1.0417e-4, to 3.7634e-4");
}
