// SQ24 outscape: edge cases of the automatic exposure for the Register row D8-ENSCAPE-EXPOSURE-0025, added beside Sq24OutscapeAutoExposureBringsANightRoomToDaylitBrightness.
// Functions under test: LogAverageLuminance and AutoExposureScale of dino8/kernel/outscape_calc.h. Oracles: the geometric mean of 2 and 8 is 4, of 1, 10 and 100 is 10
// (the cube root of 1000), the key rule scale = key / average.
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "dino8/kernel/outscape_calc.h"
#include "test_registry.h"

namespace {
namespace os = dino8::kernel::outscape;
void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }
bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }
}  // namespace

// Clauses: a frame without pixels has the log average 0 and so the scale 1; with the offset set to 0 the log average is the geometric mean (2 and 8 give 4, 1, 10 and 100 give 10, a
// single value gives itself, 1e-12 relative); the default offset 1e-4 changes a single value v to v + 1e-4 exactly (the exponential of the log of v + 1e-4); a negative luminance counts as 0, so a
// frame of -5 and -1 has the log average 1e-4 (the offset alone) and the scale 0.18 / 1e-4 = 1800; the key can be set: the scale of the average 2 at the key 0.5 is 0.25 and at the
// default key 0.09; the scale of an average of 0.18 is 1 (the middle grey frame is left alone) and of 0.36 is 0.5.
D8_EXTRA_TEST(Sq24OutscapeAutoExposureEdgeCasesAndKeyValue) {
  Chk(os::LogAverageLuminance(std::vector<double>()) == 0.0 && os::AutoExposureScale(os::LogAverageLuminance(std::vector<double>())) == 1.0, "a frame without pixels has the log average 0 and the scale 1");
  Chk(Near(os::LogAverageLuminance(std::vector<double>{2.0, 8.0}, 0.0), 4.0, 4e-12) && Near(os::LogAverageLuminance(std::vector<double>{1.0, 10.0, 100.0}, 0.0), 10.0, 1e-11) && Near(os::LogAverageLuminance(std::vector<double>{7.0}, 0.0), 7.0, 7e-12), "with no offset the log average is the geometric mean: 4, 10 and 7");
  Chk(Near(os::LogAverageLuminance(std::vector<double>{3.0}), 3.0001, 1e-9) && Near(os::LogAverageLuminance(std::vector<double>{3.0, 3.0, 3.0}), 3.0001, 1e-9), "the default offset 1e-4 turns the value 3 into 3.0001");
  const double black = os::LogAverageLuminance(std::vector<double>{-5.0, -1.0});
  Chk(Near(black, 1e-4, 1e-12) && Near(os::AutoExposureScale(black), 1800.0, 1e-6), "negative luminances count as 0: log average 1e-4 and scale 1800");
  Chk(Near(os::AutoExposureScale(2.0, 0.5), 0.25, 1e-15) && Near(os::AutoExposureScale(2.0), 0.09, 1e-15), "the key can be set: 0.25 at key 0.5, 0.09 at the default key 0.18");
  Chk(Near(os::AutoExposureScale(0.18), 1.0, 1e-15) && Near(os::AutoExposureScale(0.36), 0.5, 1e-15), "an average of middle grey 0.18 keeps the scale 1 and 0.36 halves it");
  Chk(!Near(os::AutoExposureScale(2.0, 0.5), os::AutoExposureScale(2.0), 0.1), "negative control: the key changes the scale");
}
