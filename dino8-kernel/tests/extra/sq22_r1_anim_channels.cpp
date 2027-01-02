// SQ22 repair squad r1: extra assertions for the keyframed channels and the camera rig of outscape_anim.h, for the rows D8-RHINO-REQ-0027 (camera tracks and automatic banking)
// and D8-ENSCAPE-VIDEO-0005 (field of view, exposure and time of day keyed and interpolated between keys). Oracles are worked by hand from the interpolation rules written in the
// header's own contract (before reading the code): Constant holds the key value until the next key; Linear is the straight line; Smooth is the cubic Hermite segment
// h00 = 2u^3 - 3u^2 + 1, h10 = u^3 - 2u^2 + u, h01 = -2u^3 + 3u^2, h11 = u^3 - u^2 with tangents (v[i+1] - v[i-1]) / (t[i+1] - t[i-1]) (one-sided at the ends) times the segment length;
// before the first key the first value is held, after the last key the last value; an empty channel is 0; a key inserted at an existing time replaces that key.
#include <cmath>
#include <vector>

#include "dino8/kernel/outscape_anim.h"
#include "test_registry.h"

namespace {
namespace os = dino8::kernel::outscape;
bool NearC(double a, double b, double tol = 1e-12) { return std::fabs(a - b) <= tol; }
}  // namespace

D8_EXTRA_TEST(Sq22R1ChannelsHoldReplaceAndInterpolateByTheStatedRules) {
  using os::KeyInterp;
  // empty and single-key channels
  os::Channel empty;
  d8test::Check(os::EvaluateChannel(empty, -3.0) == 0.0 && os::EvaluateChannel(empty, 0.0) == 0.0 && os::EvaluateChannel(empty, 7.5) == 0.0, "an empty channel is 0 at every time");
  os::Channel one;
  os::InsertKey(one, 2.0, 5.5);
  d8test::Check(one.keys.size() == 1 && NearC(os::EvaluateChannel(one, -4.0), 5.5) && NearC(os::EvaluateChannel(one, 2.0), 5.5) && NearC(os::EvaluateChannel(one, 9.0), 5.5), "a one-key channel is that key's value at every time");

  // insertion keeps the keys sorted and a key at an existing time replaces the value and the mode (the count stays)
  os::Channel c;
  os::InsertKey(c, 3.0, 30.0, KeyInterp::Linear);
  os::InsertKey(c, 1.0, 10.0, KeyInterp::Linear);
  os::InsertKey(c, 2.0, 20.0, KeyInterp::Linear);
  d8test::Check(c.keys.size() == 3 && c.keys[0].time == 1.0 && c.keys[1].time == 2.0 && c.keys[2].time == 3.0 && c.keys[0].value == 10.0 && c.keys[1].value == 20.0 && c.keys[2].value == 30.0,
                "keys inserted out of order end up sorted by time with their own values");
  os::InsertKey(c, 2.0, 99.0, KeyInterp::Constant);
  d8test::Check(c.keys.size() == 3 && c.keys[1].time == 2.0 && c.keys[1].value == 99.0 && c.keys[1].interp == KeyInterp::Constant && c.keys[0].value == 10.0 && c.keys[2].value == 30.0,
                "a key inserted at an existing time replaces that key's value and mode and adds no key");
  d8test::Check(NearC(os::EvaluateChannel(c, 2.0), 99.0) && NearC(os::EvaluateChannel(c, 2.5), 99.0) && NearC(os::EvaluateChannel(c, 1.5), 10.0 * 0.5 + 99.0 * 0.5),
                "the replaced key is read back at its time, held by its Constant mode up to the next key, and is the Linear target of the key before it");

  // hold before the first and after the last key; exact key times return the key value, also for the Constant mode
  os::Channel m;
  os::InsertKey(m, 0.0, 0.0, KeyInterp::Linear);
  os::InsertKey(m, 1.0, 10.0, KeyInterp::Constant);
  os::InsertKey(m, 2.0, 20.0, KeyInterp::Linear);
  d8test::Check(NearC(os::EvaluateChannel(m, -5.0), 0.0) && NearC(os::EvaluateChannel(m, 0.0), 0.0) && NearC(os::EvaluateChannel(m, 2.0), 20.0) && NearC(os::EvaluateChannel(m, 8.0), 20.0),
                "before the first key the first value is held, after the last key the last value, and a key time gives the key value");
  d8test::Check(NearC(os::EvaluateChannel(m, 0.5), 5.0) && NearC(os::EvaluateChannel(m, 0.25), 2.5) && NearC(os::EvaluateChannel(m, 1.0), 10.0) && NearC(os::EvaluateChannel(m, 1.5), 10.0) && NearC(os::EvaluateChannel(m, 1.999), 10.0),
                "a Linear segment is the straight line to the next key (5 at the middle of 0..10), a Constant segment holds the key value up to the next key, and the key time itself gives the key value");

  // Linear with unequal spacing: keys (0, 0) and (10, 100): 25 at 2.5, 70 at 7
  os::Channel lin;
  os::InsertKey(lin, 0.0, 0.0);
  os::InsertKey(lin, 10.0, 100.0);
  d8test::Check(NearC(os::EvaluateChannel(lin, 2.5), 25.0) && NearC(os::EvaluateChannel(lin, 7.0), 70.0), "a Linear channel interpolates in proportion to time");

  // Smooth: hand-worked Hermite values. Keys (0,0) (1,1) (2,0): tangents 1 (one-sided), 0 (centred: (0 - 0) / 2) and -1 (one-sided). At 0.5: 0.5*0 + 0.125*1 + 0.5*1 + (-0.125)*0 = 0.625;
  // at 1.5: 0.5*1 + 0.125*0 + 0.5*0 + (-0.125)*(-1) = 0.625; at the keys 0, 1, 0.
  os::Channel hump;
  os::InsertKey(hump, 0.0, 0.0, KeyInterp::Smooth);
  os::InsertKey(hump, 1.0, 1.0, KeyInterp::Smooth);
  os::InsertKey(hump, 2.0, 0.0, KeyInterp::Smooth);
  d8test::Check(NearC(os::EvaluateChannel(hump, 0.5), 0.625) && NearC(os::EvaluateChannel(hump, 1.5), 0.625) && NearC(os::EvaluateChannel(hump, 1.0), 1.0) && NearC(os::EvaluateChannel(hump, 0.0), 0.0) && NearC(os::EvaluateChannel(hump, 2.0), 0.0),
                "a Smooth channel through (0,0) (1,1) (2,0) is 0.625 at 0.5 and 1.5 (cubic Hermite with finite-difference tangents)");
  // Unequal spacing: keys (0,0) (1,2) (4,2): tangents 2, (2 - 0)/4 = 0.5, 0. Segment 1 (dt 1): m0 = 2, m1 = 0.5; at 0.5: 0.125*2 + 0.5*2 - 0.125*0.5 = 1.1875.
  // Segment 2 (dt 3): m0 = 0.5*3 = 1.5, m1 = 0; at 2.5 (u = 0.5): 0.5*2 + 0.125*1.5 + 0.5*2 = 2.1875.
  os::Channel uneven;
  os::InsertKey(uneven, 0.0, 0.0, KeyInterp::Smooth);
  os::InsertKey(uneven, 1.0, 2.0, KeyInterp::Smooth);
  os::InsertKey(uneven, 4.0, 2.0, KeyInterp::Smooth);
  d8test::Check(NearC(os::EvaluateChannel(uneven, 0.5), 1.1875) && NearC(os::EvaluateChannel(uneven, 2.5), 2.1875), "a Smooth channel with unequal key spacing follows the hand-worked Hermite values 1.1875 and 2.1875");
  // Collinear keys on v = 3 t + 1 (unequal times): every tangent is 3, so the Hermite segment is the line itself.
  os::Channel line;
  for (double t : {0.0, 2.0, 5.0, 6.0}) os::InsertKey(line, t, 3.0 * t + 1.0, KeyInterp::Smooth);
  bool exact_line = true;
  for (double t : {0.3, 1.9, 2.5, 4.4, 5.5}) exact_line = exact_line && NearC(os::EvaluateChannel(line, t), 3.0 * t + 1.0, 1e-12);
  d8test::Check(exact_line, "a Smooth channel through collinear keys is that line at every time");
}

D8_EXTRA_TEST(Sq22R1RigRollOfAStraightStretchIsZeroEvenHalfASecondFromACorner) {
  // The position track runs (0,0,0) -> (10,0,0) during t in [0,1] and then (10,0,0) -> (10,40,0) during t in [1,3] (Linear keys): a polyline with a left corner at t = 1. At t = 1.5 the
  // camera is 0.5 s past the corner on a straight stretch, whose curvature is exactly 0: a straight path banks 0, so the roll is the manual roll alone. (Estimating the curvature with a
  // step as long as a second would reach back across the corner and report a lean.)
  os::CameraRig rig;
  os::InsertKey(rig.position[0], 0.0, 0.0);
  os::InsertKey(rig.position[0], 1.0, 10.0);
  os::InsertKey(rig.position[0], 3.0, 10.0);
  os::InsertKey(rig.position[1], 0.0, 0.0);
  os::InsertKey(rig.position[1], 1.0, 0.0);
  os::InsertKey(rig.position[1], 3.0, 40.0);
  os::InsertKey(rig.target[1], 0.0, 100.0);
  rig.autoBank = true;
  rig.bankSpeed = 25.0;
  for (double t : {1.5, 2.0, 2.5, 0.5}) {
    d8test::Check(std::fabs(os::RigRoll(rig, t)) < 1e-6, "a straight stretch of a keyed path has no automatic bank, also half a second from a corner");
  }
  os::InsertKey(rig.roll, 0.0, 0.2);
  d8test::Check(std::fabs(os::RigRoll(rig, 1.5) - 0.2) < 1e-6 && std::fabs(os::RigRoll(rig, 0.5) - 0.2) < 1e-6, "the roll of the rig is the manual roll track plus the automatic bank (0 on a straight stretch)");
  rig.autoBank = false;
  d8test::Check(std::fabs(os::RigRoll(rig, 1.5) - 0.2) < 1e-15, "without automatic banking the roll is the manual roll track alone");
}
