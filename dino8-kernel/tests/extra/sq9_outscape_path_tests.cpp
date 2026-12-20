// SQ9 outscape: fly-through path tests for the Register rows D8-ENSCAPE-VIDEO-0003 (constant speed), -0004 (smoothing passes through
// every key), -0005 (shot values per key), -0007 (frames = duration x rate), -0011 (numbered image sequence), -0013 (smoothstep
// ease) and -0020 (clip limited to part of the path). Functions under test: dino8/kernel/outscape_anim.h (FlyPath, FlyPathPoint,
// RigShot, ClipFrameTimes, FrameCount, FrameFileName). Expected values are hand-worked closed forms (polyline arc lengths, the
// smoothstep polynomial, quadratic reproduction of the smooth curve) or independent measurements made here (chord sums of the path
// sampled at a tiny time step; a P6 reader written from the Netpbm description).
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <set>
#include <string>
#include <vector>

#include "dino8/kernel/outscape_anim.h"
#include "test_registry.h"

#ifdef DINO8_TEST_HAS_IMAGEIO
#include "render/ImageIO.h"
#endif

namespace {

namespace os = dino8::kernel::outscape;
namespace fs = std::filesystem;

bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }
bool NearP(const os::Pt3& p, double x, double y, double z, double tol) { return Near(p.x, x, tol) && Near(p.y, y, tol) && Near(p.z, z, tol); }
void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }

// Path length travelled between two times, measured by summing chords of the path sampled every `dt` seconds.
double MeasuredLength(const os::FlyPath& p, double t0, double t1, double dt) {
  double len = 0.0;
  os::Pt3 prev = os::FlyPathPoint(p, t0);
  const int n = static_cast<int>(std::lround((t1 - t0) / dt));
  for (int i = 1; i <= n; ++i) {
    const os::Pt3 cur = os::FlyPathPoint(p, t0 + (t1 - t0) * i / n);
    len += os::Norm(cur - prev);
    prev = cur;
  }
  return len;
}

os::FlyPath Polyline() {
  os::FlyPath p;
  p.keys = {{0, 0, 0}, {3, 0, 0}, {3, 4, 0}, {3, 4, 12}};
  p.times = {0.0, 1.0, 2.0, 10.0};
  return p;
}

}  // namespace

// Constant speed. Clauses: with the option on, the camera covers the same distance each second over the whole path whatever the key
// times and the spacing of the keys; with it off the camera follows the key times (so distances per second differ); before the first key
// time the first key is held and after the last the last.
D8_EXTRA_TEST(Sq9OutscapeFlyPathConstantSpeedAdvancesEqualDistancePerSecond) {
  // Polyline (0,0,0) -> (3,0,0) -> (3,4,0) -> (3,4,12): segment lengths 3, 4, 12; total 19. Key times 0, 1, 2, 10 (very unequal).
  os::FlyPath p = Polyline();
  p.constantSpeed = true;
  // Speed 19 / 10 = 1.9 per second. t=1: s=1.9 -> (1.9,0,0). t=2: s=3.8 -> 0.8 up the second segment -> (3,0.8,0).
  // t=5: s=9.5 -> 9.5 - 7 = 2.5 up the third segment -> (3,4,2.5). t=10: s=19 -> the last key.
  Chk(NearP(os::FlyPathPoint(p, 0.0), 0, 0, 0, 1e-12), "constant speed, t=0: the first key");
  Chk(NearP(os::FlyPathPoint(p, 1.0), 1.9, 0, 0, 1e-12), "constant speed, t=1: (1.9, 0, 0) although a key time is at t=1");
  Chk(NearP(os::FlyPathPoint(p, 2.0), 3.0, 0.8, 0, 1e-12), "constant speed, t=2: (3, 0.8, 0)");
  Chk(NearP(os::FlyPathPoint(p, 5.0), 3.0, 4.0, 2.5, 1e-12), "constant speed, t=5: (3, 4, 2.5)");
  Chk(NearP(os::FlyPathPoint(p, 10.0), 3, 4, 12, 1e-12), "constant speed, t=10: the last key");
  Chk(NearP(os::FlyPathPoint(p, -3.0), 0, 0, 0, 1e-12) && NearP(os::FlyPathPoint(p, 17.0), 3, 4, 12, 1e-12), "before the first key time the first key is held, after the last the last");
  // Every second of the clip covers 1.9 units of path (measured by summing tiny chords).
  bool equal = true;
  for (int s = 0; s < 10; ++s)
    if (!Near(MeasuredLength(p, s, s + 1, 1e-4), 1.9, 2e-3)) equal = false;
  Chk(equal, "every one of the 10 seconds covers 1.9 units of path, corners included");
  // Without constant speed the camera follows the key times: it is at the keys at t = 0, 1, 2, 10 and moves 3, 4 and 12 units in 1, 1 and 8 s.
  os::FlyPath q = Polyline();
  Chk(NearP(os::FlyPathPoint(q, 1.0), 3, 0, 0, 1e-12) && NearP(os::FlyPathPoint(q, 2.0), 3, 4, 0, 1e-12), "keyed time: the camera is at the keys at their key times");
  // t=6 is halfway through the last segment (times 2..10): (3,4,6).
  Chk(NearP(os::FlyPathPoint(q, 6.0), 3, 4, 6, 1e-12), "keyed time: halfway through the last key interval is halfway along it (3,4,6)");
  Chk(!Near(MeasuredLength(q, 0, 1, 1e-4), MeasuredLength(q, 1, 2, 1e-4), 0.5), "keyed time: the first two seconds cover 3 and 4 units, so distances per second differ");
  // A smooth curve at constant speed also covers equal distance per second (measured by chords of the actual positions).
  os::FlyPath s;
  s.keys = {{0, 0, 0}, {10, 0, 0}, {10, 2, 0}, {0, 6, 3}, {-5, 6, 3}};
  s.times = {0.0, 1.0, 2.0, 9.0, 10.0};
  s.smooth = true;
  s.constantSpeed = true;
  const double total = os::FlyPathLength(s, 512);
  const double measuredTotal = MeasuredLength(s, 0.0, 10.0, 1e-3);  // an independent measurement: the chords of the positions actually produced
  Chk(Near(total, measuredTotal, 5e-3 * measuredTotal), "the curve length agrees with the chords of the positions the camera takes (within 0.5 percent)");
  bool smoothEqual = true;
  for (int k = 0; k < 10; ++k)
    if (!Near(MeasuredLength(s, k, k + 1, 1e-3), measuredTotal / 10.0, 5e-3 * measuredTotal / 10.0)) smoothEqual = false;
  Chk(smoothEqual, "smooth curve at constant speed: all 10 seconds cover a tenth of the curve length");
  Chk(total > 10.0 + 2.0 + 8.0 + 5.0, "the smooth curve is longer than the straight-line distance between the keys' ends (sanity)");
  // Length of the curve: the polyline is 3 + 4 + 12 = 19 exactly; a single key or no key has no length; the curve point at key index g = i is key i.
  Chk(Near(os::FlyPathLength(Polyline(), 1), 19.0, 1e-12) && Near(os::FlyPathLength(Polyline()), 19.0, 1e-9), "the polyline is 19 long");
  {
    os::FlyPath single;
    single.keys = {{2, 3, 4}};
    single.times = {0.0};
    Chk(os::FlyPathLength(single) == 0.0 && os::FlyPathLength(os::FlyPath{}) == 0.0, "a single key or no key has length 0");
    Chk(NearP(os::FlyCurvePoint(single, 0.7), 2, 3, 4, 0.0) && NearP(os::FlyCurvePoint(os::FlyPath{}, 0.7), 0, 0, 0, 0.0), "the curve point of a single key is that key, of no key the origin");
    const os::FlyPath poly = Polyline();
    Chk(NearP(os::FlyCurvePoint(poly, 0.0), 0, 0, 0, 0.0) && NearP(os::FlyCurvePoint(poly, 1.0), 3, 0, 0, 1e-12) && NearP(os::FlyCurvePoint(poly, 2.5), 3, 4, 6, 1e-12),
        "the curve point at key index 1 is key 1 and at 2.5 is halfway along the last segment (3,4,6)");
  }
  // The number of chords per segment is at least 1 whatever is asked, the default (256) is what is used when nothing is asked, and a path of exactly two keys has the
  // length of its one segment (3-4-5: 5).
  {
    Chk(Near(os::FlyPathLength(Polyline(), 0), 19.0, 1e-12) && Near(os::FlyPathLength(Polyline(), -5), 19.0, 1e-12), "zero or negative chord counts still measure the polyline (19)");
    os::FlyPath two;
    two.keys = {{0, 0, 0}, {3, 4, 0}};
    two.times = {0.0, 2.0};
    Chk(Near(os::FlyPathLength(two, 1), 5.0, 1e-12) && Near(os::FlyPathLength(two), 5.0, 1e-12), "a two-key path has the length of its segment (5)");
    two.smooth = true;
    two.constantSpeed = true;
    Chk(NearP(os::FlyPathPoint(two, 1.0), 1.5, 2.0, 0, 1e-9), "a two-key constant-speed path is at the middle of its segment halfway through");
    os::FlyPath smoothPath;
    smoothPath.keys = {{0, 0, 0}, {10, 0, 0}, {10, 5, 0}, {0, 9, 2}};
    smoothPath.times = {0, 1, 2, 3};
    smoothPath.smooth = true;
    Chk(os::FlyPathLength(smoothPath) == os::FlyPathLength(smoothPath, 256) && os::FlyPathLength(smoothPath) != os::FlyPathLength(smoothPath, 1), "the default chord count is 256 per segment");
    // A very short path (0.5 s) is followed too.
    os::FlyPath brief;
    brief.keys = {{0, 0, 0}, {1, 0, 0}};
    brief.times = {0.0, 0.5};
    Chk(NearP(os::FlyPathPoint(brief, 0.25), 0.5, 0, 0, 1e-12), "a path that lasts half a second is followed (halfway at 0.25 s)");
    brief.constantSpeed = true;
    Chk(NearP(os::FlyPathPoint(brief, 0.25), 0.5, 0, 0, 1e-12), "also at constant speed");
  }
  // A single key and a path without matching times hold the first key.
  os::FlyPath one;
  one.keys = {{1, 2, 3}};
  one.times = {0.0};
  one.constantSpeed = true;
  Chk(NearP(os::FlyPathPoint(one, 5.0), 1, 2, 3, 0.0), "a single key holds still");
  Chk(NearP(os::FlyPathPoint(os::FlyPath{}, 1.0), 0, 0, 0, 0.0), "an empty path gives the origin");
  // Keys and times of different counts, or all key times equal (no time span), cannot be followed: the first key is held.
  os::FlyPath mismatch;
  mismatch.keys = {{1, 2, 3}, {4, 5, 6}, {7, 8, 9}};
  mismatch.times = {0.0, 1.0};
  Chk(NearP(os::FlyPathPoint(mismatch, 0.5), 1, 2, 3, 0.0), "three keys with two times hold the first key");
  os::FlyPath flat;
  flat.keys = {{1, 1, 1}, {9, 9, 9}};
  flat.times = {5.0, 5.0};
  Chk(NearP(os::FlyPathPoint(flat, 5.0), 1, 1, 1, 0.0) && NearP(os::FlyPathPoint(flat, 7.0), 1, 1, 1, 0.0) && NearP(os::FlyPathPoint(flat, 3.0), 1, 1, 1, 0.0), "equal key times (no span) hold the first key at any time");
  flat.constantSpeed = true;
  Chk(NearP(os::FlyPathPoint(flat, 7.0), 1, 1, 1, 0.0), "also at constant speed");
}

// Smooth interpolation. Clauses: the smoothed path passes through every key at its key time; between keys it follows the C1 curve
// (hand-worked: keys on t^2 give t^2 exactly) while the unsmoothed path is the straight chord; the slope is continuous at interior keys;
// with constant speed the smoothed path still passes through every key position.
D8_EXTRA_TEST(Sq9OutscapeFlyPathSmoothingPassesThroughEveryKey) {
  // Keys on (t^2, t, 0) at t = 0, 1, 2, 3 (uniform): finite-difference tangents of t^2 are exact at the interior keys so t = 1.5 gives (2.25, 1.5, 0);
  // the straight chord between keys 1 and 2 has its midpoint at (2.5, 1.5, 0).
  os::FlyPath p;
  p.keys = {{0, 0, 0}, {1, 1, 0}, {4, 2, 0}, {9, 3, 0}};
  p.times = {0, 1, 2, 3};
  os::FlyPath lin = p;
  p.smooth = true;
  Chk(NearP(os::FlyPathPoint(p, 1.5), 2.25, 1.5, 0, 1e-12), "smooth: halfway between keys 1 and 2 is (2.25, 1.5, 0)");
  Chk(NearP(os::FlyPathPoint(lin, 1.5), 2.5, 1.5, 0, 1e-12), "straight: the same time gives the chord midpoint (2.5, 1.5, 0)");
  // Six keys, uneven times: passes through each exactly at its time.
  os::FlyPath q;
  q.keys = {{0, 0, 0}, {5, 2, 1}, {9, -3, 2}, {4, -6, 5}, {-2, -1, 4}, {-7, 3, 0}};
  q.times = {0, 2, 3, 7, 8, 12};
  q.smooth = true;
  bool through = true;
  for (size_t i = 0; i < q.keys.size(); ++i) {
    const os::Pt3 a = os::FlyPathPoint(q, q.times[i]);
    if (a.x != q.keys[i].x || a.y != q.keys[i].y || a.z != q.keys[i].z) through = false;
  }
  Chk(through, "the smoothed path is exactly at every one of the 6 keys at its key time");
  // C1 at interior keys: the slope on both sides equals the neighbour finite difference (v[i+1] - v[i-1]) / (t[i+1] - t[i-1]).
  bool c1 = true;
  for (size_t i = 1; i + 1 < q.keys.size(); ++i) {
    const double dt = q.times[i + 1] - q.times[i - 1];
    const double wantX = (q.keys[i + 1].x - q.keys[i - 1].x) / dt, wantY = (q.keys[i + 1].y - q.keys[i - 1].y) / dt, wantZ = (q.keys[i + 1].z - q.keys[i - 1].z) / dt;
    const double e = 1e-6;
    const os::Pt3 a = os::FlyPathPoint(q, q.times[i] - e), b = os::FlyPathPoint(q, q.times[i]), c = os::FlyPathPoint(q, q.times[i] + e);
    if (!Near((b.x - a.x) / e, wantX, 1e-3) || !Near((c.x - b.x) / e, wantX, 1e-3)) c1 = false;
    if (!Near((b.y - a.y) / e, wantY, 1e-3) || !Near((c.y - b.y) / e, wantY, 1e-3)) c1 = false;
    if (!Near((b.z - a.z) / e, wantZ, 1e-3) || !Near((c.z - b.z) / e, wantZ, 1e-3)) c1 = false;
  }
  Chk(c1, "the smoothed path has no corner at the 4 interior keys");
  // The unsmoothed path has corners there (negative control).
  os::FlyPath r = q;
  r.smooth = false;
  {
    const double e = 1e-6;
    const os::Pt3 a = os::FlyPathPoint(r, q.times[2] - e), b = os::FlyPathPoint(r, q.times[2]), c = os::FlyPathPoint(r, q.times[2] + e);
    Chk(std::fabs((b.x - a.x) / e - (c.x - b.x) / e) > 0.5, "the straight path has a corner at key 2 (slopes differ)");
  }
  // Constant speed on a smooth curve: the curve still goes through all key positions (distance from each key to the nearest sample of the path is tiny).
  os::FlyPath cs = q;
  cs.constantSpeed = true;
  bool near = true;
  for (const os::Pt3& k : q.keys) {
    double best = 1e9;
    for (int i = 0; i <= 4000; ++i) best = std::min(best, os::Norm(os::FlyPathPoint(cs, 12.0 * i / 4000) - k));
    if (best > 0.02) near = false;
  }
  Chk(near, "with constant speed the smoothed path still passes through every key position (within 0.02)");
  // The smoothed path is a different curve from the straight one (the path really changes shape).
  Chk(os::Norm(os::FlyPathPoint(q, 5.0) - os::FlyPathPoint(r, 5.0)) > 0.1, "smoothing changes the shape between keys");
}

// Ease in and out. Clauses: with easing the progress along the path follows 3u^2 - 2u^3 (slow at both ends, 0.5 at the middle), without it the
// progress is linear; the end points are reached exactly at the end times.
D8_EXTRA_TEST(Sq9OutscapeFlyPathEasesInAndOutWithSmoothstep) {
  // One segment (0,0,0) -> (10,0,0) over 4 s. u = t / 4: u=0.25 -> 3/16 - 2/64 = 0.15625 -> 1.5625; u=0.5 -> 0.5 -> 5; u=0.75 -> 27/16 - 54/64 = 0.84375 -> 8.4375.
  for (int constant = 0; constant < 2; ++constant) {
    os::FlyPath p;
    p.keys = {{0, 0, 0}, {10, 0, 0}};
    p.times = {0.0, 4.0};
    p.constantSpeed = constant == 1;
    p.easeInOut = true;
    const std::string mode = constant ? " (constant speed)" : " (keyed time)";
    Chk(NearP(os::FlyPathPoint(p, 1.0), 1.5625, 0, 0, 1e-12) && NearP(os::FlyPathPoint(p, 2.0), 5.0, 0, 0, 1e-12) && NearP(os::FlyPathPoint(p, 3.0), 8.4375, 0, 0, 1e-12),
        "eased: x(1)=1.5625, x(2)=5, x(3)=8.4375" + mode);
    Chk(NearP(os::FlyPathPoint(p, 0.0), 0, 0, 0, 0.0) && NearP(os::FlyPathPoint(p, 4.0), 10, 0, 0, 1e-12), "eased: the end points are reached at the end times" + mode);
    // zero slope at the ends: at u = 0.0025 (t = 0.01) x = 10 (3 u^2 - 2 u^3) = 1.8719e-4, far below the linear 0.025.
    Chk(Near(os::FlyPathPoint(p, 0.01).x, 10.0 * (3 * 0.0025 * 0.0025 - 2 * 0.0025 * 0.0025 * 0.0025), 1e-12), "eased: starts slowly, x(0.01) = 1.8719e-4" + mode);
    Chk(Near(os::FlyPathPoint(p, 3.99).x, 10.0 - 10.0 * (3 * 0.0025 * 0.0025 - 2 * 0.0025 * 0.0025 * 0.0025), 1e-12), "eased: ends slowly, x(3.99) = 10 - 1.8719e-4" + mode);
    p.easeInOut = false;
    Chk(NearP(os::FlyPathPoint(p, 1.0), 2.5, 0, 0, 1e-12) && NearP(os::FlyPathPoint(p, 3.0), 7.5, 0, 0, 1e-12), "without easing the motion is linear: 2.5 and 7.5" + mode);
  }
  // A path that starts at 10 s: u = (t - 10) / 4, the same eased values: t=11 -> 1.5625, t=12 -> 5, t=13 -> 8.4375.
  for (int constant = 0; constant < 2; ++constant) {
    os::FlyPath late;
    late.keys = {{0, 0, 0}, {10, 0, 0}};
    late.times = {10.0, 14.0};
    late.constantSpeed = constant == 1;
    late.easeInOut = true;
    Chk(NearP(os::FlyPathPoint(late, 11.0), 1.5625, 0, 0, 1e-12) && NearP(os::FlyPathPoint(late, 12.0), 5.0, 0, 0, 1e-12) && NearP(os::FlyPathPoint(late, 13.0), 8.4375, 0, 0, 1e-12) && NearP(os::FlyPathPoint(late, 9.0), 0, 0, 0, 0.0),
        std::string("eased path starting at 10 s: 1.5625, 5, 8.4375 at 11, 12, 13 s and held before the start") + (constant ? " (constant speed)" : " (keyed time)"));
  }
  // Easing in front of a constant-speed polyline: Polyline() has length 19 over 10 s; u = 0.25 -> progress 0.15625 -> s = 2.96875 on the first segment.
  os::FlyPath poly = Polyline();
  poly.constantSpeed = true;
  poly.easeInOut = true;
  Chk(NearP(os::FlyPathPoint(poly, 2.5), 2.96875, 0, 0, 1e-12), "eased constant speed on the polyline: t=2.5 is 2.96875 along the first segment");
  Chk(NearP(os::FlyPathPoint(poly, 5.0), 3.0, 4.0, 2.5, 1e-12), "the middle of the eased constant-speed path is the middle of the path (s = 9.5)");
  // Smoothstep itself: 0, 1, 0.5 at the middle, clamped outside.
  Chk(os::Smoothstep01(0.0) == 0.0 && os::Smoothstep01(1.0) == 1.0 && Near(os::Smoothstep01(0.5), 0.5, 1e-15) && os::Smoothstep01(-2.0) == 0.0 && os::Smoothstep01(7.0) == 1.0,
      "smoothstep: 0 at 0, 1 at 1, 0.5 at the middle, clamped outside");
  Chk(os::Smoothstep01(1.5) == 1.0 && os::Smoothstep01(-0.5) == 0.0 && os::Smoothstep01(1.0000001) == 1.0 && os::Smoothstep01(-1e-9) == 0.0, "smoothstep is clamped just outside the interval too: 1.5 -> 1, -0.5 -> 0");
  Chk(Near(os::Smoothstep01(0.1), 0.028, 1e-15) && Near(os::Smoothstep01(0.9), 0.972, 1e-15), "smoothstep: 3(0.01) - 2(0.001) = 0.028 and the mirror value 0.972");
}

// Part of the path. Clauses: a clip [start, end) of a path covers only that part; its frames start at the clip start, are 1/fps apart,
// number round((end - start) * fps); the clip is clamped to the path; an empty or reversed range has no frames.
D8_EXTRA_TEST(Sq9OutscapeClipRangeLimitsTheFramesToPartOfThePath) {
  // Path 0..20 s at 24 fps. Clip [4, 9): 5 s -> 120 frames from t = 4 to 4 + 119/24 = 8.958333.
  {
    const std::vector<double> t = os::ClipFrameTimes(0.0, 20.0, 4.0, 9.0, 24.0);
    Chk(t.size() == 120, "clip [4,9) at 24 fps has 120 frames");
    Chk(!t.empty() && t.front() == 4.0 && Near(t.back(), 4.0 + 119.0 / 24.0, 1e-12) && Near(t[1] - t[0], 1.0 / 24.0, 1e-12), "the first frame is at the clip start, the last one frame short of the end");
  }
  // Clamped: [-5, 3) -> [0, 3): 72 frames; [18, 30) -> [18, 20): 48 frames.
  Chk(os::ClipFrameTimes(0, 20, -5.0, 3.0, 24.0).size() == 72 && os::ClipFrameTimes(0, 20, -5.0, 3.0, 24.0).front() == 0.0, "a clip starting before the path starts at the path start: 72 frames");
  Chk(os::ClipFrameTimes(0, 20, 18.0, 30.0, 24.0).size() == 48 && os::ClipFrameTimes(0, 20, 18.0, 30.0, 24.0).front() == 18.0, "a clip ending after the path ends at the path end: 48 frames");
  Chk(os::ClipFrameTimes(0, 20, 9.0, 4.0, 24.0).empty() && os::ClipFrameTimes(0, 20, 5.0, 5.0, 24.0).empty() && os::ClipFrameTimes(0, 20, 25.0, 30.0, 24.0).empty() && os::ClipFrameTimes(0, 20, 4.0, 9.0, 0.0).empty(),
      "reversed, empty, outside or zero-rate clips have no frames");
  {
    const std::vector<double> slow = os::ClipFrameTimes(0, 20, 2.0, 8.0, 0.5);  // 6 s at half a frame per second: frames at 2, 4, 6
    Chk(slow.size() == 3 && slow[0] == 2.0 && slow[1] == 4.0 && slow[2] == 6.0, "a clip at 0.5 fps has its frames 2 s apart: 2, 4, 6");
  }
  // Whole path: 20 s at 25 fps = 500 frames; a path starting at 10 s works from its own start.
  Chk(os::ClipFrameTimes(0, 20, -1e9, 1e9, 25.0).size() == 500 && os::ClipFrameTimes(10, 12, 0, 100, 30.0).size() == 60 && Near(os::ClipFrameTimes(10, 12, 0, 100, 30.0).front(), 10.0, 0.0),
      "an unlimited clip covers the whole path: 500 frames, and a path that starts at 10 s starts there");
  // The positions of the clip frames are those of the path at those times: first frame of [4, 9) is the constant-speed point at t=4.
  os::FlyPath p = Polyline();
  p.constantSpeed = true;
  const std::vector<double> t = os::ClipFrameTimes(0.0, 10.0, 4.0, 6.0, 10.0);
  // Speed 1.9: t=4 -> s=7.6 -> (3,4,0.6), t=5 -> s=9.5 -> (3,4,2.5), t=5.5 -> s = 10.45 -> (3,4,3.45).
  Chk(t.size() == 20 && NearP(os::FlyPathPoint(p, t[0]), 3, 4, 0.6, 1e-12) && NearP(os::FlyPathPoint(p, t[10]), 3, 4, 2.5, 1e-12) && NearP(os::FlyPathPoint(p, t[15]), 3, 4, 3.45, 1e-12),
      "frames of a limited clip sit at the path positions of their own times (3,4,0.6), (3,4,2.5), (3,4,3.45)");
}

// Per-key shot values. Clauses: field of view, exposure and time of day are separate tracks, each interpolated linearly between its own keys and held beyond the ends;
// editing one track never changes another.
D8_EXTRA_TEST(Sq9OutscapeShotValuesInterpolateBetweenKeys) {
  os::CameraRig rig;
  os::InsertKey(rig.fovDeg, 0.0, 60.0);       os::InsertKey(rig.fovDeg, 4.0, 90.0);
  os::InsertKey(rig.exposureEv100, 0.0, 12.0); os::InsertKey(rig.exposureEv100, 2.0, 8.0); os::InsertKey(rig.exposureEv100, 4.0, 10.0);
  os::InsertKey(rig.timeOfDayHours, 0.0, 9.0); os::InsertKey(rig.timeOfDayHours, 4.0, 15.0);
  // t=1: fov 60 + 30/4 = 67.5; ev: 12 + (8-12)/2 = 10; tod 9 + 6/4 = 10.5. t=3: ev 8 + (10-8)/2 = 9; tod 13.5; fov 82.5.
  os::ShotValues a = os::RigShot(rig, 1.0), b = os::RigShot(rig, 3.0);
  Chk(Near(a.fovDeg, 67.5, 1e-12) && Near(a.exposureEv100, 10.0, 1e-12) && Near(a.timeOfDayHours, 10.5, 1e-12), "t=1: fov 67.5, EV 10, time of day 10.5");
  Chk(Near(b.fovDeg, 82.5, 1e-12) && Near(b.exposureEv100, 9.0, 1e-12) && Near(b.timeOfDayHours, 13.5, 1e-12), "t=3: fov 82.5, EV 9, time of day 13.5");
  os::ShotValues key = os::RigShot(rig, 2.0), early = os::RigShot(rig, -5.0), late = os::RigShot(rig, 9.0);
  Chk(key.exposureEv100 == 8.0 && Near(key.fovDeg, 75.0, 1e-12), "at the middle key EV is exactly 8 and fov 75");
  Chk(early.fovDeg == 60.0 && early.exposureEv100 == 12.0 && early.timeOfDayHours == 9.0 && late.fovDeg == 90.0 && late.exposureEv100 == 10.0 && late.timeOfDayHours == 15.0, "values are held before the first and after the last key");
  // Independence: moving an EV key changes EV only.
  os::CameraRig other = rig;
  os::InsertKey(other.exposureEv100, 2.0, 0.0);
  const os::ShotValues c = os::RigShot(other, 1.0);
  Chk(Near(c.exposureEv100, 6.0, 1e-12) && Near(c.fovDeg, 67.5, 0.0) && Near(c.timeOfDayHours, 10.5, 0.0), "editing the exposure track changes only exposure (EV 6 at t=1)");
  // Each track has its own key times: the field of view has no key at t=2 and the exposure track has one; adding a time-of-day key at t=2 leaves fov alone.
  os::InsertKey(other.timeOfDayHours, 2.0, 20.0);
  Chk(Near(os::RigShot(other, 1.0).timeOfDayHours, 14.5, 1e-12) && Near(os::RigShot(other, 1.0).fovDeg, 67.5, 0.0), "a key in the time-of-day track at t=2 (20 h) gives 14.5 at t=1 and leaves the fov alone");
}

// Clip length. Clauses: a clip of a given duration and frame rate has duration times rate frames (the nearest whole number when the product is not whole, halves up),
// the first frame is at 0 and frame i at i / fps, no frame reaches the duration; no frames for a non-positive or non-finite duration or rate.
D8_EXTRA_TEST(Sq9OutscapeClipHasDurationTimesRateFrames) {
  int bad = 0, cases = 0;
  for (int d = 1; d <= 120; ++d)
    for (int fps : {24, 25, 30, 60}) {
      ++cases;
      if (os::FrameCount(d, fps) != d * fps) ++bad;
    }
  Chk(cases == 480 && bad == 0, "for whole seconds at 24, 25, 30 and 60 fps the frame count is exactly duration x rate (480 combinations)");
  Chk(os::FrameCount(2.5, 24.0) == 60 && os::FrameCount(0.25, 24.0) == 6 && os::FrameCount(1.0 / 3.0, 24.0) == 8, "fractional durations: 2.5 s x 24 = 60, 0.25 x 24 = 6, 1/3 x 24 = 8");
  Chk(os::FrameCount(10.0, 29.97) == 300 && os::FrameCount(0.5, 25.0) == 13 && os::FrameCount(0.4, 25.0) == 10 && os::FrameCount(0.01, 24.0) == 0, "rounding: 299.7 -> 300, 12.5 -> 13 (halves up), 10, 0.24 -> 0");
  Chk(os::FrameCount(4.0, 0.5) == 2 && os::FrameCount(1.0, 1.0) == 1 && os::FrameCount(3.0, 0.5) == 2 && os::FrameCount(1.0, 0.5) == 1 && os::FrameCount(0.5, 0.5) == 0,
      "slow rates: 4 s at 0.5 fps is 2 frames, 1 s at 1 fps is 1, 3 s at 0.5 fps is 1.5 -> 2, 1 s at 0.5 fps is 0.5 -> 1 (halves up), 0.5 s at 0.5 fps is 0.25 -> 0");
  Chk(os::FrameCount(0.0, 24.0) == 0 && os::FrameCount(-2.0, 24.0) == 0 && os::FrameCount(2.0, 0.0) == 0 && os::FrameCount(2.0, -30.0) == 0 &&
          os::FrameCount(std::nan(""), 24.0) == 0 && os::FrameCount(2.0, std::nan("")) == 0 && os::FrameCount(INFINITY, 24.0) == 0 && os::FrameCount(2.0, INFINITY) == 0,
      "no frames for a zero, negative or non-finite duration or rate");
  Chk(os::FrameTime(0, 25.0) == 0.0 && Near(os::FrameTime(100, 25.0), 4.0, 0.0) && Near(os::FrameTime(499, 25.0), 19.96, 1e-12), "frame times i / fps: 0, 4 s for frame 100 at 25 fps, 19.96 s for the last frame of 20 s");
  bool before = true;
  for (int fps : {24, 25, 30, 60}) before = before && os::FrameTime(os::FrameCount(7.0, fps) - 1, fps) < 7.0 && os::FrameTime(os::FrameCount(7.0, fps), fps) == 7.0;
  Chk(before, "the last frame is one frame interval short of the duration and the frame after it would be at the duration");
}

// Numbered image sequence. Clauses: a clip of N frames is written as N files named <stem>_<number>.<ext>, numbers from the chosen first number, zero padded to the
// chosen width (wider numbers in full), one file per frame holding that frame's pixels, no other files.
D8_EXTRA_TEST(Sq9OutscapeImageSequenceHasOneNumberedFilePerFrame) {
  Chk(os::FrameFileName("clip", 0, 1, 4, "png") == "clip_0001.png" && os::FrameFileName("clip", 41, 1, 4, "png") == "clip_0042.png" && os::FrameFileName("clip", 0, 0, 4, "png") == "clip_0000.png",
      "names: clip_0001.png, clip_0042.png for frame index 41, clip_0000.png when numbering starts at 0");
  Chk(os::FrameFileName("v", 8, 1, 1, "ppm") == "v_9.ppm" && os::FrameFileName("v", 9, 1, 1, "ppm") == "v_10.ppm" && os::FrameFileName("v", 123, 1, 2, "ppm") == "v_124.ppm" && os::FrameFileName("v", 0, 500, 6, "exr") == "v_000500.exr",
      "names: numbers wider than the width are written in full, the first number is honoured, width 6 pads to six digits");
  Chk(os::FrameFileName("v", 4, 1, -3, "ppm") == "v_5.ppm" && os::FrameFileName("", 0, 1, 3, "tga") == "_001.tga", "a width below 1 means 1; an empty stem keeps the underscore");
  std::set<std::string> distinct;
  for (int i = 0; i < 1000; ++i) distinct.insert(os::FrameFileName("a", i, 1, 3, "x"));
  Chk(distinct.size() == 1000, "1000 frames give 1000 different names");
#ifdef DINO8_TEST_HAS_IMAGEIO
  const fs::path dir = fs::temp_directory_path() / "dino8_sq9_sequence";
  std::error_code ec;
  fs::remove_all(dir, ec);
  fs::create_directories(dir, ec);
  const int frames = os::FrameCount(1.25, 24.0);  // 30 frames
  bool wrote = frames == 30;
  for (int f = 0; f < frames; ++f) {
    std::vector<unsigned char> rgb(3 * 2 * 3, static_cast<unsigned char>(17));
    rgb[0] = static_cast<unsigned char>(f * 8);
    rgb[3] = static_cast<unsigned char>(255 - f);
    std::string err;
    if (!dino8::app::SaveImageRGB((dir / os::FrameFileName("shot", f, 1, 3, "ppm")).string(), 3, 2, rgb, err)) wrote = false;
  }
  Chk(wrote, "30 frames written");
  std::set<std::string> names;
  for (const auto& e : fs::directory_iterator(dir)) names.insert(e.path().filename().string());
  std::set<std::string> want;
  for (int n = 1; n <= 30; ++n) {
    char b[32];
    std::snprintf(b, sizeof b, "shot_%03d.ppm", n);
    want.insert(b);
  }
  Chk(names == want, "the folder holds exactly shot_001.ppm .. shot_030.ppm");
  bool ok = true;
  for (int f = 0; f < frames && ok; ++f) {
    char b[32];
    std::snprintf(b, sizeof b, "shot_%03d.ppm", f + 1);
    FILE* fp = std::fopen((dir / b).string().c_str(), "rb");
    if (!fp) { ok = false; break; }
    std::vector<unsigned char> d(64);
    const size_t n = std::fread(d.data(), 1, d.size(), fp);
    std::fclose(fp);
    d.resize(n);
    // P6 header "P6\n3 2\n255\n" is 11 bytes, then 18 raster bytes
    const std::string head(d.begin(), d.begin() + std::min<size_t>(d.size(), 11));
    if (head != "P6\n3 2\n255\n" || d.size() != 11 + 18) { ok = false; break; }
    if (d[11] != static_cast<unsigned char>(f * 8) || d[14] != static_cast<unsigned char>(255 - f) || d[12] != 17 || d[28] != 17) ok = false;
  }
  Chk(ok, "each file is a 3x2 P6 image holding its own frame's pixels");
  fs::remove_all(dir, ec);
#endif
}
