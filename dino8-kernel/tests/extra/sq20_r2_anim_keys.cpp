// SQ20 repair squad r2: extra assertions for D8-ENSCAPE-VIDEO-0005 (field of view, exposure and time of day have their own value at each keyframe and are interpolated between keys).
// Oracle: a key inserted at exactly the time of an existing key REPLACES it, taking the new value AND the new interpolation mode; the mode of a key governs the segment that starts at it:
// Constant holds its value until the next key, Linear is the straight line, Smooth is the cubic Hermite curve with the one-sided / central finite-difference tangents
// m_i = (v_next - v_prev) / (t_next - t_prev) (the one-sided difference at the ends). Three keys at t = 0, 2, 4 with values 0, 10, 0: at t = 1 the first segment gives Constant 0, Linear 5 and
// Smooth 0.5 * 0 + 0.125 * (5 * 2) + 0.5 * 10 + (-0.125) * (0 * 2) = 6.25 (Hermite basis h00 = 0.5, h10 = 0.125, h01 = 0.5, h11 = -0.125 at u = 1/2, tangent of key 0 = 5, tangent of key 1 = 0).
// By symmetry the second segment at t = 3 with Smooth on key 1 gives 6.25 as well (tangent of key 1 = 0, tangent of key 2 = -5).
#include <cmath>

#include "dino8/kernel/outscape_anim.h"
#include "test_registry.h"

namespace {
namespace os = dino8::kernel::outscape;
bool NearA(double a, double b, double tol) { return std::fabs(a - b) <= tol; }
}  // namespace

D8_EXTRA_TEST(Sq20R2ReplacingAKeyTakesTheNewValueAndTheNewInterpolationMode) {
  os::Channel ch;
  os::InsertKey(ch, 0.0, 0.0, os::KeyInterp::Linear);
  os::InsertKey(ch, 4.0, 0.0, os::KeyInterp::Linear);
  os::InsertKey(ch, 2.0, 10.0, os::KeyInterp::Linear);  // inserted out of order: the channel stays sorted
  d8test::Check(ch.keys.size() == 3 && ch.keys[0].time == 0.0 && ch.keys[1].time == 2.0 && ch.keys[2].time == 4.0, "keys are kept in time order");
  d8test::Check(NearA(os::EvaluateChannel(ch, 1.0), 5.0, 1e-12) && NearA(os::EvaluateChannel(ch, 3.0), 5.0, 1e-12), "linear keys 0, 10, 0 give 5 at t = 1 and t = 3");
  os::InsertKey(ch, 0.0, 0.0, os::KeyInterp::Constant);
  d8test::Check(ch.keys.size() == 3 && ch.keys[0].interp == os::KeyInterp::Constant && os::EvaluateChannel(ch, 1.0) == 0.0 && os::EvaluateChannel(ch, 1.999) == 0.0 && os::EvaluateChannel(ch, 2.0) == 10.0, "a key replaced with the Constant mode holds 0 until the next key");
  os::InsertKey(ch, 0.0, 0.0, os::KeyInterp::Smooth);
  d8test::Check(ch.keys.size() == 3 && NearA(os::EvaluateChannel(ch, 1.0), 6.25, 1e-12), "a key replaced with the Smooth mode gives the Hermite value 6.25 at t = 1");
  os::InsertKey(ch, 0.0, 2.0, os::KeyInterp::Linear);
  d8test::Check(ch.keys.size() == 3 && ch.keys[0].value == 2.0 && NearA(os::EvaluateChannel(ch, 1.0), 6.0, 1e-12), "a key replaced with a new value and the Linear mode gives (2 + 10) / 2 = 6 at t = 1");
  os::InsertKey(ch, 0.0, 0.0, os::KeyInterp::Linear);
  os::InsertKey(ch, 2.0, 10.0, os::KeyInterp::Smooth);
  d8test::Check(NearA(os::EvaluateChannel(ch, 3.0), 6.25, 1e-12) && NearA(os::EvaluateChannel(ch, 1.0), 5.0, 1e-12), "the mode of the middle key governs only the segment that starts at it");
  d8test::Check(os::EvaluateChannel(ch, -1.0) == 0.0 && os::EvaluateChannel(ch, 4.0) == 0.0 && os::EvaluateChannel(ch, 99.0) == 0.0 && os::EvaluateChannel(ch, 2.0) == 10.0, "values are held outside the key range and exact at a key");
}

D8_EXTRA_TEST(Sq20R2ShotTracksUseTheModeOfTheirOwnKeys) {
  os::CameraRig rig;
  os::InsertKey(rig.fovDeg, 0.0, 40.0, os::KeyInterp::Constant);
  os::InsertKey(rig.fovDeg, 2.0, 80.0, os::KeyInterp::Linear);
  os::InsertKey(rig.exposureEv100, 0.0, 0.0, os::KeyInterp::Smooth);
  os::InsertKey(rig.exposureEv100, 2.0, 10.0, os::KeyInterp::Linear);
  os::InsertKey(rig.exposureEv100, 4.0, 0.0, os::KeyInterp::Linear);
  os::InsertKey(rig.timeOfDayHours, 0.0, 6.0, os::KeyInterp::Linear);
  os::InsertKey(rig.timeOfDayHours, 4.0, 18.0, os::KeyInterp::Linear);
  const os::ShotValues a = os::RigShot(rig, 1.0), b = os::RigShot(rig, 3.0);
  d8test::Check(a.fovDeg == 40.0 && NearA(b.fovDeg, 80.0, 1e-12), "the field of view holds 40 under a Constant key and stays at its last key 80");
  d8test::Check(NearA(a.exposureEv100, 6.25, 1e-12) && NearA(b.exposureEv100, 5.0, 1e-12), "the exposure track follows its Smooth then Linear keys: 6.25 at t = 1 and 5 at t = 3");
  d8test::Check(NearA(a.timeOfDayHours, 9.0, 1e-12) && NearA(b.timeOfDayHours, 15.0, 1e-12), "the time of day is linear between 6 and 18 hours: 9 and 15");
}
