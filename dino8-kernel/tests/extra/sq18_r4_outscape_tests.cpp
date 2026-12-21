// SQ18 r4 test repair: added assertions for Outscape rows whose mutation gate left survivors. Expected values are derived from the definition of a running mean in the comments.
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/outscape_refine.h"
#include "test_registry.h"

namespace {

namespace os = dino8::kernel::outscape;

bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

}  // namespace

// D8-ENSCAPE-QUALITY-0012: "a limit below 1 behaves as 1". An image buffer that was sized for a frame of two values but has not had a frame averaged yet (samples 0, mean 0 0) is fed
// still frames with limits 0 and -3. A limit of 1 accepts exactly one frame (samples 0 < 1): the running mean after one frame is that frame, (4, 6), samples 1; the next frame, (8, 10),
// is ignored (samples 1 >= 1) so the image stays (4, 6). Limits 0, -1 and -3 must behave identically; with limit 2 the second frame is averaged in: (4+8)/2, (6+10)/2 = (6, 8).
D8_EXTRA_TEST(Sq18R4RefinementLimitBelowOneBehavesAsOneOnABufferWithNoFrameYet) {
  for (int limit : {0, -1, -3, 1}) {
    os::ProgressiveImage img;
    img.limit = limit;
    img.mean = {0.0, 0.0};
    img.samples = 0;
    const bool first = os::RefineProgressively(&img, false, {4.0, 6.0});
    d8test::Check(first && img.samples == 1 && Near(img.mean[0], 4.0, 1e-15) && Near(img.mean[1], 6.0, 1e-15), ("limit " + std::to_string(limit) + ": the first frame is accepted and is the image (4,6)").c_str());
    const bool second = os::RefineProgressively(&img, false, {8.0, 10.0});
    d8test::Check(!second && img.samples == 1 && Near(img.mean[0], 4.0, 1e-15) && Near(img.mean[1], 6.0, 1e-15), ("limit " + std::to_string(limit) + ": the second frame is ignored, the image stays (4,6)").c_str());
  }
  os::ProgressiveImage two;
  two.limit = 2;
  two.mean = {0.0, 0.0};
  const bool a = os::RefineProgressively(&two, false, {4.0, 6.0}), b = os::RefineProgressively(&two, false, {8.0, 10.0}), c = os::RefineProgressively(&two, false, {100.0, 100.0});
  d8test::Check(a && b && !c && two.samples == 2 && Near(two.mean[0], 6.0, 1e-15) && Near(two.mean[1], 8.0, 1e-15), "limit 2: two frames are averaged to (6,8) and the third is ignored");
}
