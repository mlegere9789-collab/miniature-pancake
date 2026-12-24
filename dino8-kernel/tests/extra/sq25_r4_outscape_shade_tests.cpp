// SQ25 r4 test-repair squad: Outscape rows D8-ENSCAPE-GLASS-0006 (lateral shift of a line seen through a glass slab) and D8-ENSCAPE-MATERIAL-0029 (the highlight width grows with
// roughness). Every expected value is derived in the comment above its test from Snell's law, the GGX definition or a standard formula written in another form than the code.
#include <cmath>
#include <limits>

#include "dino8/kernel/outscape_shade.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::outscape;
const double kPi25 = 3.14159265358979323846;
bool Near25(double a, double b, double tol) { return std::fabs(a - b) <= tol; }
}  // namespace

// D8-ENSCAPE-GLASS-0006. Statement: a line seen through a solid glass slab at an angle is displaced sideways by thickness times sin(i - r) over cos r (Snell: sin i = n sin r).
// Oracle: the standard plate-shift formula written in the other usual form d = t sin i (1 - cos i / sqrt(n^2 - sin^2 i)) (expand sin(i - r) = sin i cos r - cos i sin r with sin r =
// sin i / n and divide by cos r), compared with the code for thickness 0.5, 10 and 25, incidence 5, 30, 45, 60 and 80 degrees and index 1.33, 1.5 and 2.4; hand value 10, 45 deg, 1.5:
// sin r = 0.4714045, cos r = 0.8819171, i - r = 16.87 deg, d = 10 * 0.2903 / 0.88192 = 3.29 (by the formula: 7.0710678 (1 - 0.7071068 / 1.3228757) = 7.0710678 * 0.4654775 = 3.2914). Properties: the
// shift is zero at normal incidence, for an index of 1 (nothing refracts), for a zero thickness; it is odd in the angle and proportional to the thickness; a thin sheet (not solid) does
// not bend the view and always gives exactly 0 (also beyond the angle where a solid would have no refracted ray); a negative thickness, a zero, negative or NaN index and a refracted
// ray that does not exist (index 0.5 at 45 degrees: sin r = 1.41) give NaN, also for a thin sheet when the thickness or the index are invalid.
D8_EXTRA_TEST(Sq25R4GlassLateralShiftFollowsTheSlabFormulaAndItsGuards) {
  bool all = true;
  for (double t : {0.5, 10.0, 25.0})
    for (double deg : {5.0, 30.0, 45.0, 60.0, 80.0})
      for (double n : {1.33, 1.5, 2.4}) {
        const double i = deg * kPi25 / 180.0;
        const double want = t * std::sin(i) * (1.0 - std::cos(i) / std::sqrt(n * n - std::sin(i) * std::sin(i)));
        if (!Near25(GlassLateralShift(t, i, n, true), want, 1e-12 * (1.0 + t))) all = false;
      }
  d8test::Check(all, "glass shift: the code equals t sin i (1 - cos i / sqrt(n^2 - sin^2 i)) over the grid");
  d8test::Check(Near25(GlassLateralShift(10.0, 45.0 * kPi25 / 180.0, 1.5, true), 3.2914, 5e-4), "glass shift: 10 mm of index 1.5 at 45 degrees shifts a line by 3.2914 mm");
  d8test::Check(GlassLateralShift(10.0, 0.0, 1.5, true) == 0.0 && Near25(GlassLateralShift(10.0, 0.7, 1.0, true), 0.0, 1e-15) && GlassLateralShift(0.0, 0.7, 1.5, true) == 0.0, "glass shift: zero at normal incidence, for index 1 and for zero thickness");
  d8test::Check(Near25(GlassLateralShift(10.0, -0.7, 1.5, true), -GlassLateralShift(10.0, 0.7, 1.5, true), 1e-12) && GlassLateralShift(10.0, 0.7, 1.5, true) > 0.0, "glass shift: odd in the angle, positive for a positive angle");
  d8test::Check(Near25(GlassLateralShift(20.0, 0.7, 1.5, true), 2.0 * GlassLateralShift(10.0, 0.7, 1.5, true), 1e-12), "glass shift: proportional to the thickness");
  d8test::Check(GlassLateralShift(10.0, 0.7, 1.5, false) == 0.0 && GlassLateralShift(10.0, 1.5, 0.5, false) == 0.0 && GlassLateralShift(0.0, 0.7, 1.5, false) == 0.0, "glass shift: a thin sheet gives exactly 0, even where a solid would have no ray");
  const double nan = std::numeric_limits<double>::quiet_NaN();
  d8test::Check(std::isnan(GlassLateralShift(-1.0, 0.7, 1.5, true)) && std::isnan(GlassLateralShift(-1.0, 0.7, 1.5, false)), "glass shift: a negative thickness gives NaN for a solid and a thin sheet");
  d8test::Check(std::isnan(GlassLateralShift(10.0, 0.7, 0.0, true)) && std::isnan(GlassLateralShift(10.0, 0.7, -1.5, true)) && std::isnan(GlassLateralShift(10.0, 0.7, nan, true)) && std::isnan(GlassLateralShift(10.0, 0.7, 0.0, false)) && std::isnan(GlassLateralShift(10.0, 0.7, nan, false)), "glass shift: a zero, negative or NaN index gives NaN");
  d8test::Check(std::isnan(GlassLateralShift(10.0, 45.0 * kPi25 / 180.0, 0.5, true)) && std::isnan(GlassLateralShift(10.0, -45.0 * kPi25 / 180.0, 0.5, true)), "glass shift: no refracted ray (index 0.5 at 45 degrees) gives NaN for either sign of the angle");
  d8test::Check(!std::isnan(GlassLateralShift(10.0, 20.0 * kPi25 / 180.0, 0.5, true)) && Near25(GlassLateralShift(0.0, 0.0, 1.5, true), 0.0, 0.0), "glass shift: index 0.5 still refracts at 20 degrees (sin r = 0.684)");
}

// D8-ENSCAPE-MATERIAL-0029. Statement: the highlight width is the half-vector angle at which the GGX distribution falls to half its peak, and grows monotonically with roughness.
// Oracle: the definition itself: with D(c) = a^2 / (pi (c^2 (a^2 - 1) + 1)^2) the value of D at the returned angle w must be half of D(1) = 1/(pi a^2) (a relative 1e-9), the value just
// inside (w - 0.001) is above half of the peak and the value just outside (w + 0.001, while w + 0.001 < pi/2) is below it, for alpha = 0.001, 0.01, 0.04, 0.1, 0.25, 0.5, 0.7, 0.8; for a tiny
// alpha the width is about a sqrt(sqrt2 - 1) = 0.6436 a (small-angle form of sin^2 theta = (sqrt2 - 1) a^2 / (1 - a^2)); alpha 0.83 (a^4 = 0.4746 < 1/2) is still inside the hemisphere and gives
// less than 90 degrees, alpha 0.8409 and above give exactly pi/2, a mirror (alpha 0 or less, NaN) gives 0.
D8_EXTRA_TEST(Sq25R4HighlightWidthIsWhereTheDistributionFallsToHalf) {
  for (double a : {0.001, 0.01, 0.04, 0.1, 0.25, 0.5, 0.7, 0.8}) {
    const double w = GgxHighlightHalfWidth(a);
    const double peak = GgxD(1.0, a);
    d8test::Check(Near25(GgxD(std::cos(w), a), 0.5 * peak, 1e-9 * peak), "highlight: D at the returned angle is half the peak");
    d8test::Check(GgxD(std::cos(w - 1e-4 * (1.0 + a)), a) > 0.5 * peak && GgxD(std::cos(w + 1e-4 * (1.0 + a)), a) < 0.5 * peak, "highlight: D is above half the peak just inside and below it just outside");
  }
  d8test::Check(Near25(GgxHighlightHalfWidth(1e-6) / 1e-6, 0.6435942529055827, 1e-6) && Near25(GgxHighlightHalfWidth(1e-3) / 1e-3, 0.6435942529055827, 1e-3), "highlight: a tiny alpha gives 0.6436 alpha (sqrt(sqrt2 - 1))");
  d8test::Check(GgxHighlightHalfWidth(0.83) < kPi25 / 2.0 && GgxHighlightHalfWidth(0.83) > 1.2 && GgxHighlightHalfWidth(0.8409) == kPi25 / 2.0 && GgxHighlightHalfWidth(0.9) == kPi25 / 2.0, "highlight: just under alpha^4 = 1/2 the width is inside the hemisphere, from there on pi/2");
  d8test::Check(GgxHighlightHalfWidth(0.0) == 0.0 && GgxHighlightHalfWidth(-0.2) == 0.0 && GgxHighlightHalfWidth(std::numeric_limits<double>::quiet_NaN()) == 0.0, "highlight: a mirror (alpha 0, negative or NaN) has no width");
  d8test::Check(Near25(GgxD(1.0, 0.5), 1.0 / (kPi25 * 0.25), 1e-12) && Near25(GgxD(0.0, 0.5), 0.25 / kPi25, 1e-12), "GGX: the peak is 1/(pi a^2) and D at 90 degrees is a^2/pi");
}
