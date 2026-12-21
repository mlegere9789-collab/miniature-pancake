// SQ18 r3 test repair: the absolute-level half of the daylight guidance check (GuidanceCheck in forma_solar.h), which the two-part BRE criterion
// (level OR a ratio of the former value) is built next to. A value passes when it is at least the level; the report counts the passes and fails, lists the
// failing indices in order and gives the passing share.
//
// Oracle: counted by hand from the numbers written in the test; the share is pass / total written out as a fraction.
#include <cmath>
#include <vector>

#include "dino8/kernel/forma_solar.h"
#include "test_registry.h"

D8_EXTRA_TEST(Sq18R3FormaGuidanceCheckAbsoluteLevel) {
  using namespace dino8::kernel::forma;
  // values 30, 27 (exactly the level), 26.99, 0, 50 against level 27: pass 0, 1, 4 (3 of 5), fail 2 and 3.
  GuidanceReport r = GuidanceCheck({30.0, 27.0, 26.99, 0.0, 50.0}, 27.0);
  d8test::Check(r.pass == 3 && r.fail == 2 && r.failing == std::vector<int>({2, 3}) && std::fabs(r.passShare - 0.6) < 1e-12, "level 27: 30, 27 and 50 pass (a value at the level passes), 26.99 and 0 fail, share 3/5");
  // the first value is read: 1 fails against level 5 and 30 passes: fail at index 0, share 1/2.
  r = GuidanceCheck({1.0, 30.0}, 5.0);
  d8test::Check(r.pass == 1 && r.fail == 1 && r.failing == std::vector<int>({0}) && std::fabs(r.passShare - 0.5) < 1e-12, "the first value counts: {1, 30} at level 5 fails index 0 only, share 1/2");
  // the last value is read: {30, 1} fails index 1.
  r = GuidanceCheck({30.0, 1.0}, 5.0);
  d8test::Check(r.pass == 1 && r.fail == 1 && r.failing == std::vector<int>({1}) && std::fabs(r.passShare - 0.5) < 1e-12, "the last value counts: {30, 1} at level 5 fails index 1 only");
  // everything passes: 4 of 4 and no failing index; everything fails: 0 of 3, failing 0 1 2, share 0.
  r = GuidanceCheck({5.0, 6.0, 7.0, 8.0}, 5.0);
  d8test::Check(r.pass == 4 && r.fail == 0 && r.failing.empty() && std::fabs(r.passShare - 1.0) < 1e-12, "all four values are at least 5: 4 pass, none fail, share 1");
  r = GuidanceCheck({1.0, 2.0, 3.0}, 5.0);
  d8test::Check(r.pass == 0 && r.fail == 3 && r.failing == std::vector<int>({0, 1, 2}) && r.passShare == 0.0, "all three values are below 5: 0 pass, 3 fail, share 0");
  // share is pass / total, not pass * total or fail / total: 1 pass of 4 gives 0.25 (a ratio below 1).
  r = GuidanceCheck({9.0, 1.0, 1.0, 1.0}, 5.0);
  d8test::Check(r.pass == 1 && r.fail == 3 && std::fabs(r.passShare - 0.25) < 1e-12, "1 pass of 4: share 0.25");
  // no values: nothing passes or fails and the share is 0.
  r = GuidanceCheck({}, 5.0);
  d8test::Check(r.pass == 0 && r.fail == 0 && r.failing.empty() && r.passShare == 0.0, "no values: 0 pass, 0 fail, share 0");
  // a default report is empty.
  GuidanceReport blank;
  d8test::Check(blank.pass == 0 && blank.fail == 0 && blank.passShare == 0.0 && blank.failing.empty(), "a fresh report is empty");
}
