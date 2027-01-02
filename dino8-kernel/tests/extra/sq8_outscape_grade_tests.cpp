// SQ8 outscape: tests of include/dino8/kernel/outscape_grade.h (eye adaptation, metering, exposure limits, saturation, contrast, .cube lookup tables, dither
// and output encoding) for the Register rows D8-ENSCAPE-EXPOSURE-0009/0011/0012/0016/0017/0021/0022/0024/0026. Every expected value comes from a derivation in the
// comment above the test (closed forms, the file-format specification, rotation of weights, statistics of a triangular distribution), never from the code under test,
// and each test carries a negative control.
#include <cmath>
#include <cstdio>
#include <limits>
#include <string>
#include <vector>

#include "dino8/kernel/outscape_grade.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::outscape;

bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

// D8-ENSCAPE-EXPOSURE-0009. Statement: when automatic exposure meets a sudden brightness change the scale approaches its new value exponentially with a settable time constant tau:
// s(dt) = target + (current - target) exp(-dt/tau); a non-positive tau adapts at once, a non-positive step changes nothing. Hand values: current 1, target 3, tau 0.5 s: after 0.5 s
// 3 - 2 e^-1 = 2.2642411177; after tau ln 2 = 0.3465736 s exactly halfway (2.0); after 3 tau 3 - 2 e^-3 = 2.9004258633; falling from 8 to 2 with tau 1 s after 1 s: 2 + 6 e^-1 = 4.2072766470.
// A larger time constant is slower (tau 2 s after 0.5 s from 1 to 3: 3 - 2 e^-0.25 = 1.4423... ). Frame-rate independence: 60 steps of 1/60 s equal one step of 1 s (the exponential is a
// semigroup) to 1e-12; the value moves monotonically and never overshoots the target. tau = 0 gives the target (also at dt = 0); dt = 0 or negative with tau > 0 gives the current value.
// Negative control: a linear ramp reaches the target after tau (3.0), unlike the exponential's 2.264 at tau.
D8_EXTRA_TEST(Sq8OutscapeExposureAdaptsExponentially) {
  d8test::Check(Near(AdaptExposureScale(1.0, 3.0, 0.5, 0.5), 2.2642411176571153, 1e-12), "adaptation: after one time constant the gap is 1/e (3 - 2/e = 2.264241)");
  d8test::Check(Near(AdaptExposureScale(1.0, 3.0, 0.5 * std::log(2.0), 0.5), 2.0, 1e-12) && Near(AdaptExposureScale(1.0, 3.0, 1.5, 0.5), 2.9004258632642723, 1e-12), "adaptation: halfway after tau ln 2, 3 - 2 e^-3 after three time constants");
  d8test::Check(Near(AdaptExposureScale(8.0, 2.0, 1.0, 1.0), 4.207276647028654, 1e-12), "adaptation: a fall from 8 to 2 with tau 1 s leaves 2 + 6/e after one second");
  d8test::Check(Near(AdaptExposureScale(1.0, 3.0, 0.5, 2.0), 3.0 - 2.0 * std::exp(-0.25), 1e-12) && AdaptExposureScale(1.0, 3.0, 0.5, 2.0) < AdaptExposureScale(1.0, 3.0, 0.5, 0.5), "adaptation: a larger time constant is slower");
  double v = 1.0;
  bool monotone = true;
  for (int i = 0; i < 60; ++i) {
    const double next = AdaptExposureScale(v, 3.0, 1.0 / 60.0, 0.5);
    if (!(next > v) || next > 3.0) monotone = false;
    v = next;
  }
  d8test::Check(Near(v, AdaptExposureScale(1.0, 3.0, 1.0, 0.5), 1e-12) && monotone, "adaptation: sixty 1/60 s steps equal one 1 s step, rising monotonically below the target");
  d8test::Check(AdaptExposureScale(1.0, 3.0, 0.0, 0.0) == 3.0 && AdaptExposureScale(1.0, 3.0, 0.2, -1.0) == 3.0, "adaptation: a time constant of zero (or less) adapts at once, even for a zero step");
  d8test::Check(AdaptExposureScale(1.0, 3.0, 0.0, 0.5) == 1.0 && AdaptExposureScale(1.0, 3.0, -0.3, 0.5) == 1.0, "adaptation: a zero or negative step changes nothing");
  d8test::Check(!Near(AdaptExposureScale(1.0, 3.0, 0.5, 0.5), 3.0, 0.5), "adaptation negative control: it does not reach the target after one time constant");
}

// D8-ENSCAPE-EXPOSURE-0011. Statement: automatic exposure can meter the whole frame, a centre-weighted region (the middle half of the frame in each direction, pixel centres with 0.25 <= x/w <= 0.75
// and the same for y, boundaries included) or a small spot (pixel centres within 0.1 min(w,h) of the frame centre), and a bright window in the corner affects the result only in the whole-frame mode.
// The meter is the log average exp(mean ln(delta + L)) (delta 0 here). Image A is 20 x 20: base 0.18, a 4 x 4 corner window of 100 at the top left, and a 4 x 4 patch at x, y = 8 .. 11 whose 2 x 2 middle (offsets +-0.5 from the frame centre) is 2.0, whose ring of 8 pixels (offsets (+-0.5, +-1.5) and (+-1.5, +-0.5)) is 4.0 and whose 4 corner pixels (offsets (+-1.5, +-1.5)) are 8.0. Whole frame:
// exp((16 ln 100 + 4 ln 2 + 8 ln 4 + 4 ln 8 + 368 ln 0.18)/400) = 0.2623814358; centre region (x, y = 5 .. 14: 100 pixels containing the whole patch and none of the window): exp((4 ln 2 + 8 ln 4 + 4 ln 8 + 84 ln 0.18)/100) = 0.2956368069;
// spot (radius 2: the 12 pixels at squared distance 0.5 and 2.5, but not the corners at 4.5): exp((4 ln 2 + 8 ln 4)/12) = 2^(5/3) = 3.1748021039. Image B is the same base with only the corner window: whole frame
// exp((16 ln 100 + 384 ln 0.18)/400) = 0.2317723397, centre region 0.18 and spot 0.18 (the window does not matter). Boundary image C, 18 x 18 (boundary pixel centres exact at 4.5/18 = 0.25 and 13.5/18 = 0.75):
// base 1, pixel (4, 9) = 4 and (13, 9) = 9 inside the region, (3, 9) = 16 and (14, 9) = 81 just outside: centre region exp((ln 4 + ln 9)/100) = 36^0.01 = 1.0364850087. A 4 x 4 image has no pixel within the spot
// radius 0.4: the pixel nearest the centre, (2, 2), is used. A 40 x 20 frame uses the radius 0.1 x 20 = 2 (the shorter side): its patch has a 5.0 middle, a 10.0 ring and 90.0 corners, so the spot (12 pixels) reads 5^(1/3) 10^(2/3) = 7.9370; a radius from the longer side would reach the corners. A buffer that does not match the size is refused with -1.
D8_EXTRA_TEST(Sq8OutscapeMeteringModes) {
  auto fill = [](int w, int h, double v) { return std::vector<double>(static_cast<size_t>(w) * h, v); };
  std::vector<double> a = fill(20, 20, 0.18);
  for (int y = 0; y < 4; ++y) for (int x = 0; x < 4; ++x) a[y * 20 + x] = 100.0;
  for (int y = 8; y < 12; ++y)
    for (int x = 8; x < 12; ++x) {
      const bool midX = (x == 9 || x == 10), midY = (y == 9 || y == 10), cornerX = (x == 8 || x == 11), cornerY = (y == 8 || y == 11);
      a[y * 20 + x] = (midX && midY) ? 2.0 : ((cornerX && cornerY) ? 8.0 : 4.0);
    }
  d8test::Check(Near(MeteredLogAverage(a, 20, 20, MeteringMode::WholeFrame, 0.0), 0.26238143584410684, 1e-12), "metering: whole frame sees the corner window and the patch (0.262381)");
  d8test::Check(Near(MeteredLogAverage(a, 20, 20, MeteringMode::CentreRegion, 0.0), 0.2956368068827499, 1e-12), "metering: the centre region sees the patch but not the corner window (0.295637)");
  d8test::Check(Near(MeteredLogAverage(a, 20, 20, MeteringMode::Spot, 0.0), 3.1748021039363987, 1e-12), "metering: the spot sees the 12 pixels within the radius of the patch, not its corner pixels (2^(5/3) = 3.1748)");
  std::vector<double> b = fill(20, 20, 0.18);
  for (int y = 0; y < 4; ++y) for (int x = 0; x < 4; ++x) b[y * 20 + x] = 100.0;
  d8test::Check(Near(MeteredLogAverage(b, 20, 20, MeteringMode::WholeFrame, 0.0), 0.2317723396926312, 1e-12) && Near(MeteredLogAverage(b, 20, 20, MeteringMode::CentreRegion, 0.0), 0.18, 1e-12) && Near(MeteredLogAverage(b, 20, 20, MeteringMode::Spot, 0.0), 0.18, 1e-12),
                "metering: a corner window changes only the whole-frame result");
  std::vector<double> c = fill(18, 18, 1.0);
  c[9 * 18 + 4] = 4.0; c[9 * 18 + 13] = 9.0; c[9 * 18 + 3] = 16.0; c[9 * 18 + 14] = 81.0;
  d8test::Check(Near(MeteredLogAverage(c, 18, 18, MeteringMode::CentreRegion, 0.0), 1.0364850086811943, 1e-12), "metering: pixels exactly on the 0.25 and 0.75 lines are inside the region, the next ones out");
  std::vector<double> t = fill(4, 4, 1.0);
  t[2 * 4 + 2] = 5.0;
  d8test::Check(Near(MeteredLogAverage(t, 4, 4, MeteringMode::Spot, 0.0), 5.0, 1e-12), "metering: a frame too small for the spot uses the pixel nearest the centre");
  // a non-square 40 x 20 frame: the spot radius follows the SHORTER side (0.1 x 20 = 2), so only the 12 pixels around the centre (20, 10) count; they all lie in the 4 x 4 patch of 5.0 at x = 18 .. 21, y = 8 .. 11
  std::vector<double> wide = fill(40, 20, 1.0);
  for (int y = 8; y < 12; ++y)
    for (int x = 18; x < 22; ++x) {
      const bool midX = (x == 19 || x == 20), midY = (y == 9 || y == 10), cornerX = (x == 18 || x == 21), cornerY = (y == 8 || y == 11);
      wide[y * 40 + x] = (midX && midY) ? 5.0 : ((cornerX && cornerY) ? 90.0 : 10.0);
    }
  d8test::Check(Near(MeteredLogAverage(wide, 40, 20, MeteringMode::Spot, 0.0), 7.937005259840998, 1e-12), "metering: on a 40 x 20 frame the spot radius is 0.1 of the shorter side (2): 12 pixels, 5^(1/3) 10^(2/3) = 7.9370");
  // tiny frames: 2 x 2 has no pixel within the spot radius 0.2, so the pixel (1, 1) nearest the centre is used; 1 x 1 is the pixel itself; empty or non-positive sizes are refused
  d8test::Check(Near(MeteredLogAverage({1.0, 2.0, 3.0, 4.0}, 2, 2, MeteringMode::Spot, 0.0), 4.0, 1e-12) && Near(MeteredLogAverage({7.0}, 1, 1, MeteringMode::Spot, 0.0), 7.0, 1e-12) && Near(MeteredLogAverage({2.0}, 1, 1, MeteringMode::WholeFrame, 0.0), 2.0, 1e-12) &&
                    MeteredLogAverage({}, 0, 5, MeteringMode::WholeFrame) == -1.0 && MeteredLogAverage({}, 5, 0, MeteringMode::WholeFrame) == -1.0 && MeteredLogAverage({}, 0, 0, MeteringMode::Spot) == -1.0 && MeteredLogAverage({1.0, 2.0}, -1, -2, MeteringMode::WholeFrame) == -1.0,
                "metering: 2 x 2 falls back to the pixel nearest the centre, 1 x 1 is itself, empty and negative sizes are refused");
  // the offset delta enters as ln(delta + L): a uniform 0.5 image with delta 0.5 gives exp(ln 1) = 1.0, a black and a white pixel with delta 1 give sqrt(1 x 2) = 1.4142136; the one-pixel fallback of the 4 x 4 frame with delta 1 gives 5 + 1 = 6
  d8test::Check(Near(MeteredLogAverage(fill(6, 6, 0.5), 6, 6, MeteringMode::WholeFrame, 0.5), 1.0, 1e-12) && Near(MeteredLogAverage({0.0, 1.0}, 2, 1, MeteringMode::WholeFrame, 1.0), 1.4142135623730951, 1e-12) && Near(MeteredLogAverage(t, 4, 4, MeteringMode::Spot, 1.0), 6.0, 1e-12),
                "metering: the offset delta is added to every luminance before the logarithm (also for the one-pixel fallback)");
  d8test::Check(MeteredLogAverage(a, 21, 20, MeteringMode::WholeFrame) == -1.0 && MeteredLogAverage(a, 0, 20, MeteringMode::Spot) == -1.0, "metering: a buffer that does not match the size is refused");
  d8test::Check(!Near(MeteredLogAverage(b, 20, 20, MeteringMode::WholeFrame, 0.0), 0.18, 0.02), "metering negative control: the whole-frame meter does notice the corner window");
}

// D8-ENSCAPE-EXPOSURE-0012. Statement: automatic exposure never chooses an exposure value outside a minimum and a maximum, so a pitch-dark or blown-out frame stays dark or bright instead of being
// normalised. The meter equation (reflected light, K = 12.5): EV100 = log2(100 L / 12.5) = log2(8 L). Hand values with limits -4 .. 16: L = 1e-4 -> log2(8e-4) = -10.2877124 -> -4; L = 1e5 ->
// log2(8e5) = 19.6096405 -> 16; L = 1 -> 3 (inside, unchanged); L = 0.0078125 -> exactly -4 (on the limit); the bounds given the other way round (16, -4) behave the same. The pixel brightness a dark
// frame then gets is L / (1.2 2^EV): 1e-4 at EV -4 -> 1.3333e-3 (still dark) while a normalised EV -10.2877 would give 0.1042. Negative control: without the limits the EV is -10.2877.
D8_EXTRA_TEST(Sq8OutscapeAutoExposureLimits) {
  d8test::Check(AutoExposureEv(1e-4, -4.0, 16.0) == -4.0 && AutoExposureEv(1e5, -4.0, 16.0) == 16.0, "EV limits: a pitch-dark and a blown-out average luminance are held at -4 and 16");
  d8test::Check(Near(AutoExposureEv(1.0, -4.0, 16.0), 3.0, 1e-12) && Near(AutoExposureEv(0.0078125, -4.0, 16.0), -4.0, 1e-12), "EV limits: inside the range the meter value is used (3), on the limit it is the limit");
  d8test::Check(AutoExposureEv(1e-4, 16.0, -4.0) == -4.0 && AutoExposureEv(1e5, 16.0, -4.0) == 16.0 && Near(ClampExposureValue(5.0, 2.0, 8.0), 5.0, 1e-15) && ClampExposureValue(1.0, 2.0, 8.0) == 2.0 && ClampExposureValue(9.0, 2.0, 8.0) == 8.0, "EV limits: the bounds work in either order");
  const double dark = 1e-4 / (1.2 * std::exp2(AutoExposureEv(1e-4, -4.0, 16.0))), normalised = 1e-4 / (1.2 * std::exp2(std::log2(8e-4)));
  d8test::Check(Near(dark, 1.0 / 750.0, 1e-12) && Near(normalised, 0.10416666666666667, 1e-12) && dark < 0.002, "EV limits: the dark frame stays dark (0.00133) instead of being normalised (0.104)");
  d8test::Check(Near(std::log2(8e-4), -10.287712379549449, 1e-9) && !Near(AutoExposureEv(1e-4, -4.0, 16.0), std::log2(8e-4), 1.0), "EV limits negative control: without the limit the dark frame would be metered at EV -10.29");
}

// D8-ENSCAPE-EXPOSURE-0017. Statement: a saturation control mixes between the Rec.709 luminance Y = 0.2126 R + 0.7152 G + 0.0722 B and the colour, c' = Y + s (c - Y): zero gives grey with the same luminance, one is the
// identity, and the luminance is the same at every setting (no clamping at this stage). Hand values: colour (0.8, 0.4, 0.2): Y = 0.17008 + 0.28608 + 0.01444 = 0.4706; s = 0 -> (0.4706, 0.4706, 0.4706); s = 0.5 ->
// (0.6353, 0.4353, 0.3353); s = 1 -> (0.8, 0.4, 0.2); s = 2 -> (1.1294, 0.3294, -0.0706); the luminance of each result is 0.4706 (checked with the same weights). The primaries separate Rec.709 from other weightings: pure
// red at s = 0 is the grey 0.2126, pure green 0.7152, pure blue 0.0722 (BT.601 would give 0.299, 0.587, 0.114). A grey is unchanged at every s. Negative control: the BT.601 grey of the red primary (0.299).
D8_EXTRA_TEST(Sq8OutscapeSaturationMixesWithRec709Luminance) {
  const Rgb3 c{0.8, 0.4, 0.2};
  const Rgb3 s0 = AdjustSaturation(c, 0.0), s5 = AdjustSaturation(c, 0.5), s1 = AdjustSaturation(c, 1.0), s2 = AdjustSaturation(c, 2.0);
  d8test::Check(Near(s0.r, 0.4706, 1e-12) && Near(s0.g, 0.4706, 1e-12) && Near(s0.b, 0.4706, 1e-12), "saturation: 0 gives the grey of equal luminance (0.4706)");
  d8test::Check(Near(s5.r, 0.6353, 1e-12) && Near(s5.g, 0.4353, 1e-12) && Near(s5.b, 0.3353, 1e-12), "saturation: 0.5 is halfway to the grey");
  d8test::Check(Near(s1.r, 0.8, 1e-15) && Near(s1.g, 0.4, 1e-15) && Near(s1.b, 0.2, 1e-15), "saturation: 1 is the identity");
  d8test::Check(Near(s2.r, 1.1294, 1e-12) && Near(s2.g, 0.3294, 1e-12) && Near(s2.b, -0.0706, 1e-12), "saturation: 2 exaggerates the colour without clamping");
  bool luma = true;
  for (double s : {0.0, 0.3, 0.5, 1.0, 1.7, 2.0, 3.0}) {
    const Rgb3 o = AdjustSaturation(c, s);
    if (!Near(0.2126 * o.r + 0.7152 * o.g + 0.0722 * o.b, 0.4706, 1e-12)) luma = false;
  }
  d8test::Check(luma, "saturation: the Rec.709 luminance is 0.4706 at every setting");
  d8test::Check(Near(AdjustSaturation({1, 0, 0}, 0.0).r, 0.2126, 1e-15) && Near(AdjustSaturation({0, 1, 0}, 0.0).g, 0.7152, 1e-15) && Near(AdjustSaturation({0, 0, 1}, 0.0).b, 0.0722, 1e-15), "saturation: the primaries go to the Rec.709 greys 0.2126, 0.7152, 0.0722");
  const Rgb3 grey = AdjustSaturation({0.3, 0.3, 0.3}, 4.0);
  d8test::Check(Near(grey.r, 0.3, 1e-12) && Near(grey.g, 0.3, 1e-12) && Near(grey.b, 0.3, 1e-12), "saturation: a grey is unchanged at any setting");
  d8test::Check(!Near(AdjustSaturation({1, 0, 0}, 0.0).r, 0.299, 0.05), "saturation negative control: the BT.601 weight 0.299 is not Rec.709");
}

// D8-ENSCAPE-EXPOSURE-0016. Statement: a contrast control applies an S-shaped curve around middle grey (0.18) that keeps middle grey fixed and leaves the image unchanged at its neutral value 0. With k = 2^contrast the
// curve is 0.18 (x/0.18)^k below middle grey and 1 - 0.82 ((1 - x)/0.82)^k above. Hand values: contrast 1 (k = 2): x = 0.09 -> 0.18 * 0.25 = 0.045; x = 0.5 -> 1 - 0.82 (0.5/0.82)^2 = 0.6951219512; x = 0.9 ->
// 1 - 0.82 (0.1/0.82)^2 = 0.9878048780; contrast -1 (k = 0.5): x = 0.09 -> 0.18 sqrt(0.5) = 0.1272792206, x = 0.5 -> 1 - 0.82 sqrt(0.5/0.82) = 0.3596875762, x = 0.9 -> 0.7136435787. Middle grey (0.18) stays 0.18, 0 stays
// 0 and 1 stays 1 for every contrast; contrast 0 returns every x unchanged (to 1e-15); positive contrast lowers values below 0.18 and raises those above, negative does the opposite; the curve is strictly increasing;
// and for |contrast| <= 1 the curves for +c and -c are inverses of each other (f_-c(f_c(x)) = x to 1e-10). Negative control: a plain linear contrast 0.5 + 2 (x - 0.5) gives -0.5 for x = 0 and moves middle grey.
D8_EXTRA_TEST(Sq8OutscapeContrastCurveAroundMiddleGrey) {
  d8test::Check(Near(ContrastCurve(0.09, 1.0), 0.045, 1e-12) && Near(ContrastCurve(0.5, 1.0), 0.6951219512195121, 1e-12) && Near(ContrastCurve(0.9, 1.0), 0.9878048780487805, 1e-12), "contrast: +1 gives 0.045, 0.695122 and 0.987805 at 0.09, 0.5 and 0.9");
  d8test::Check(Near(ContrastCurve(0.09, -1.0), 0.12727922061357855, 1e-12) && Near(ContrastCurve(0.5, -1.0), 0.3596875762567151, 1e-12) && Near(ContrastCurve(0.9, -1.0), 0.7136435787344729, 1e-12), "contrast: -1 gives 0.127279, 0.359688 and 0.713644");
  bool fixed = true, identity = true, shape = true, monotone = true, inverse = true;
  for (double c : {-2.0, -1.0, -0.3, 0.0, 0.5, 1.0, 2.5}) {
    if (ContrastCurve(0.18, c) != 0.18 || ContrastCurve(0.0, c) != 0.0 || ContrastCurve(1.0, c) != 1.0) fixed = false;
    double prev = -1.0;
    for (int i = 0; i <= 200; ++i) {
      const double x = i / 200.0, y = ContrastCurve(x, c);
      if (c == 0.0 && !Near(y, x, 1e-15)) identity = false;
      if (c > 0.0 && ((x < 0.18 && !(y <= x)) || (x > 0.18 && x < 1.0 && !(y >= x)))) shape = false;
      if (c < 0.0 && ((x < 0.18 && x > 0.0 && !(y >= x)) || (x > 0.18 && !(y <= x)))) shape = false;
      if (!(y > prev)) monotone = false;
      prev = y;
      if (std::fabs(c) <= 1.0 && !Near(ContrastCurve(y, -c), x, 1e-10)) inverse = false;
    }
  }
  d8test::Check(fixed, "contrast: middle grey, black and white are fixed for every setting");
  d8test::Check(identity, "contrast: the neutral value 0 leaves every value unchanged");
  d8test::Check(shape, "contrast: positive contrast darkens below and brightens above middle grey, negative does the opposite");
  d8test::Check(monotone && inverse, "contrast: strictly increasing, and -c undoes +c");
  d8test::Check(ContrastCurve(-0.4, 1.0) == 0.0 && ContrastCurve(1.7, 1.0) == 1.0, "contrast: inputs outside 0..1 are clamped");
  d8test::Check(!Near(0.5 + 2.0 * (0.18 - 0.5), 0.18, 0.1) && !Near(0.5 + 2.0 * (0.0 - 0.5), 0.0, 0.1), "contrast negative control: a linear pivot at 0.5 moves middle grey and black");
}

// D8-ENSCAPE-EXPOSURE-0021. Statement: a three-dimensional colour lookup table in the common cube text format (Adobe Cube LUT specification: # comments, TITLE, LUT_3D_SIZE N, DOMAIN_MIN/MAX, N^3 data lines with the
// RED index running fastest, then green, then blue) can be applied to the final image with trilinear interpolation, and an identity table leaves the image unchanged. Oracle: tables built in the test from analytic functions
// and the exact interpolation property that a trilinear lookup reproduces any function that is affine in each of r, g, b separately (multi-affine). F(r, g, b) = (b, 0.25 + 0.5 r, g r) is multi-affine, so for any table
// size >= 2 the lookup at ANY point must equal F there (checked at 300 pseudo-random points for sizes 2, 3 and 5); the asymmetry of F detects a wrong axis order (the same table written blue-fastest gives a
// different result for it). The identity table of size 5 returns every input within 1e-12. Domain: DOMAIN_MAX 2 2 2 with entries equal to the domain coordinate returns inputs up to 2 unchanged and clamps (3, -1, 2) to
// (2, 0, 2). Parsing: TITLE "Warm look" is read; comments, blank lines, CRLF line endings and tabs are accepted; rejected (false with an error): no LUT_3D_SIZE, size 1 or 257, LUT_1D_SIZE, a data line with two numbers, too few and too
// many data lines, non-numeric data, DOMAIN_MAX not above DOMAIN_MIN, an unknown keyword.
D8_EXTRA_TEST(Sq8OutscapeCubeLutFormatAndTrilinear) {
  auto tableText = [](int n, bool redFastest, double lo, double hi, bool identity) {
    std::string t = "# generated by the test\nTITLE \"Warm look\"\nLUT_3D_SIZE " + std::to_string(n) + "\n";
    if (lo != 0.0 || hi != 1.0) t += "DOMAIN_MIN " + std::to_string(lo) + " " + std::to_string(lo) + " " + std::to_string(lo) + "\nDOMAIN_MAX " + std::to_string(hi) + " " + std::to_string(hi) + " " + std::to_string(hi) + "\n";
    char buf[128];
    for (int i = 0; i < n * n * n; ++i) {
      int a = i % n, b = (i / n) % n, c = i / (n * n);  // fastest, middle, slowest
      const int ri = redFastest ? a : c, gi = b, bi = redFastest ? c : a;
      const double r = lo + (hi - lo) * ri / (n - 1), g = lo + (hi - lo) * gi / (n - 1), bl = lo + (hi - lo) * bi / (n - 1);
      if (identity) std::snprintf(buf, sizeof buf, "%.17g %.17g %.17g\n", r, g, bl);
      else std::snprintf(buf, sizeof buf, "%.17g %.17g %.17g\n", bl, 0.25 + 0.5 * r, g * r);
      t += buf;
    }
    return t;
  };
  Lut3D id;
  std::string err;
  d8test::Check(ParseCubeLut(tableText(5, true, 0.0, 1.0, true), &id, &err) && id.size == 5 && id.title == "Warm look", "cube: an identity table of size 5 parses and keeps its title");
  unsigned long long st = 123456789ULL;
  auto rnd = [&]() { st ^= st << 13; st ^= st >> 7; st ^= st << 17; return (st % 1000001ULL) / 1000000.0; };
  bool identityOk = true;
  for (int i = 0; i < 300; ++i) {
    const Rgb3 p{rnd(), rnd(), rnd()};
    const Rgb3 o = ApplyLut3D(id, p);
    if (!Near(o.r, p.r, 1e-12) || !Near(o.g, p.g, 1e-12) || !Near(o.b, p.b, 1e-12)) identityOk = false;
  }
  d8test::Check(identityOk, "cube: the identity table leaves 300 random colours unchanged");
  bool analytic = true;
  for (int n : {2, 3, 5}) {
    Lut3D l;
    if (!ParseCubeLut(tableText(n, true, 0.0, 1.0, false), &l, &err)) analytic = false;
    for (int i = 0; i < 300; ++i) {
      const Rgb3 p{rnd(), rnd(), rnd()};
      const Rgb3 o = ApplyLut3D(l, p);
      if (!Near(o.r, p.b, 1e-12) || !Near(o.g, 0.25 + 0.5 * p.r, 1e-12) || !Near(o.b, p.g * p.r, 1e-12)) analytic = false;
    }
  }
  d8test::Check(analytic, "cube: a multi-affine table (b, 0.25 + 0.5 r, g r) is reproduced exactly by trilinear lookup at random points for sizes 2, 3, 5");
  Lut3D wrong;
  d8test::Check(ParseCubeLut(tableText(3, false, 0.0, 1.0, false), &wrong, &err), "cube: the same table written with blue running fastest parses");
  const Rgb3 q{0.9, 0.2, 0.4}, ow = ApplyLut3D(wrong, q);
  d8test::Check(!Near(ow.r, q.b, 0.05) || !Near(ow.b, q.g * q.r, 0.05), "cube negative control: a blue-fastest table gives a different result, so the axis order is pinned by the test");
  Lut3D dom;
  d8test::Check(ParseCubeLut(tableText(3, true, 0.0, 2.0, true), &dom, &err) && dom.domainMax.r == 2.0, "cube: DOMAIN_MAX is read");
  const Rgb3 d1 = ApplyLut3D(dom, {1.0, 0.5, 2.0}), d2 = ApplyLut3D(dom, {3.0, -1.0, 2.0});
  d8test::Check(Near(d1.r, 1.0, 1e-12) && Near(d1.g, 0.5, 1e-12) && Near(d1.b, 2.0, 1e-12) && Near(d2.r, 2.0, 1e-12) && Near(d2.g, 0.0, 1e-12) && Near(d2.b, 2.0, 1e-12), "cube: an identity table over the domain 0..2 returns inputs in range and clamps those outside");
  Lut3D neg;
  d8test::Check(ParseCubeLut(tableText(3, true, -1.0, 1.0, true), &neg, &err) && neg.domainMin.r == -1.0, "cube: a negative DOMAIN_MIN is read");
  const Rgb3 n1 = ApplyLut3D(neg, {-1.0, 0.0, 1.0}), n2 = ApplyLut3D(neg, {0.5, -0.5, -0.9});
  d8test::Check(Near(n1.r, -1.0, 1e-12) && Near(n1.g, 0.0, 1e-12) && Near(n1.b, 1.0, 1e-12) && Near(n2.r, 0.5, 1e-12) && Near(n2.g, -0.5, 1e-12) && Near(n2.b, -0.9, 1e-12), "cube: with the domain -1 .. 1 an identity table returns inputs inside it unchanged");
  Lut3D tab;
  const std::string crlf = "# c\r\n\r\nTITLE \"T\"\r\nLUT_3D_SIZE 2\r\n\t0 0 0\r\n1 0 0\r\n0 1 0\r\n1 1 0\r\n0 0 1\r\n1 0 1\r\n0 1 1\r\n1 1 1 \r\n";
  d8test::Check(ParseCubeLut(crlf, &tab, &err) && tab.table.size() == 8, "cube: CRLF line endings, tabs, blank lines and comments are accepted");
  const Rgb3 mid = ApplyLut3D(tab, {0.25, 0.5, 0.75});
  d8test::Check(Near(mid.r, 0.25, 1e-12) && Near(mid.g, 0.5, 1e-12) && Near(mid.b, 0.75, 1e-12), "cube: a size-2 identity table interpolates linearly");
  const std::string body8 = "0 0 0\n1 0 0\n0 1 0\n1 1 0\n0 0 1\n1 0 1\n0 1 1\n1 1 1\n";
  Lut3D x;
  d8test::Check(!ParseCubeLut(body8, &x, &err) && !ParseCubeLut("LUT_3D_SIZE 1\n0 0 0\n", &x, &err) && !ParseCubeLut("LUT_3D_SIZE 257\n", &x, &err) && !ParseCubeLut("LUT_1D_SIZE 2\n0 0 0\n1 1 1\n", &x, &err), "cube: a missing size, size 1, size 257 and a 1D table are rejected");
  // the reasons are pinned too: the size limits and the 1D refusal are reported as such, not as a side effect of the missing data
  d8test::Check(!ParseCubeLut("LUT_3D_SIZE 257\n", &x, &err) && err.find("LUT_3D_SIZE must") != std::string::npos && !ParseCubeLut("LUT_3D_SIZE 1\n", &x, &err) && err.find("LUT_3D_SIZE must") != std::string::npos &&
                    !ParseCubeLut("LUT_1D_SIZE 2\n0 0 0\n1 1 1\n", &x, &err) && err.find("one-dimensional") != std::string::npos && !ParseCubeLut("LUT_3D_SIZE 256\n", &x, &err) && err.find("16777216") != std::string::npos, "cube: size 1 and 257 are refused as sizes, a 1D table as such, and size 256 is a legal size (only its data is missing)");
  d8test::Check(!ParseCubeLut(body8 + "LUT_3D_SIZE 2\n", &x, &err) && err.find("before LUT_3D_SIZE") != std::string::npos && !ParseCubeLut("# nothing but a comment\n", &x, &err) && err.find("is missing") != std::string::npos &&
                    !ParseCubeLut("LUT_3D_SIZE 2 3\n" + body8, &x, &err) && !ParseCubeLut("TITLE Warm look\nLUT_3D_SIZE 2\n" + body8, &x, &err) && !ParseCubeLut("TITLE \"Warm\nLUT_3D_SIZE 2\n" + body8, &x, &err), "cube: data before the size, a file with only comments, extra tokens after the size and an unquoted or half-quoted title are rejected");
  d8test::Check(ParseCubeLut("   # indented comment\n\t# tab comment\n  LUT_3D_SIZE 2\n" + body8, &x, &err) && x.size == 2 && !ParseCubeLut("LUT_3D_SIZE 2\nDOMAIN_MIN 1 0 0\nDOMAIN_MAX 1 2 2\n" + body8, &x, &err), "cube: indented comments and keywords are accepted; an empty red domain is rejected like the others");
  d8test::Check(!ParseCubeLut("LUT_3D_SIZE 2\nDOMAIN_MIN 0 1 0\nDOMAIN_MAX 2 1 2\n" + body8, &x, &err) && !ParseCubeLut("LUT_3D_SIZE 2\nDOMAIN_MIN 0 0 3\nDOMAIN_MAX 2 2 3\n" + body8, &x, &err) && !ParseCubeLut("LUT_3D_SIZE 2\nDOMAIN_MIN 0 0 0\nDOMAIN_MAX 1 0.5 -1\n" + body8, &x, &err), "cube: an empty or inverted domain on the green or blue axis is rejected too");
  d8test::Check(!ParseCubeLut("LUT_3D_SIZE 2\n0 0\n" + body8.substr(6), &x, &err) && !ParseCubeLut("LUT_3D_SIZE 2\n" + body8.substr(0, body8.size() - 6), &x, &err) && !ParseCubeLut("LUT_3D_SIZE 2\n" + body8 + "1 1 1\n", &x, &err), "cube: a two-number data line, too few and too many data lines are rejected");
  d8test::Check(!ParseCubeLut("LUT_3D_SIZE 2\n0 0 x\n" + body8.substr(6), &x, &err) && !ParseCubeLut("LUT_3D_SIZE 2\nDOMAIN_MIN 1 1 1\nDOMAIN_MAX 1 1 1\n" + body8, &x, &err) && !ParseCubeLut("LUT_3D_SIZE 2\nFROBNICATE 1\n" + body8, &x, &err) && ParseCubeLut("LUT_3D_SIZE 2\n" + body8, &x, &err), "cube: non-numeric data, an empty domain and an unknown keyword are rejected; the plain table is accepted");
}

// D8-ENSCAPE-EXPOSURE-0024. Statement: eight-bit output uses dithering so smooth gradients show no banding, and the dither has zero mean error (for values at least one code from either end; exactly 0 and 1 stay pure black
// and white). The noise is triangular on (-1, 1) (two uniform values of width 1 summed): mean 0 and variance 1/6 = 0.16667. A uniform noise of width 1 (variance 1/12) or 2 (1/3) would differ. Checks: noise over 1,000,000 pixels has
// mean within 0.003 of 0, variance within 0.003 of 1/6 and stays inside (-1, 1); the mean code of a constant field of 256 x 256 pixels equals 255 v within 0.02 for the codes 2.2, 50.5, 100.3, 127.9, 200.25 and
// 253.8 (plain rounding is off by 0.2, 0.5 (rounds up), 0.3, 0.1, 0.25, 0.2 -> the 100.3 and 127.9 cases are biased by 0.3 and 0.1 respectively, which the test shows); a smooth ramp from code 100 to 101 over 1024 columns x 64 rows has
// window means (128 columns) within 0.05 of the exact ramp average (plain rounding is off by 0.44 near the step); v = 0 gives code 0 and v = 1 gives 255 at every pixel of a 256 x 256 grid, NaN and negatives give 0, values above 1 give
// 255; the same pixel always gets the same code and both neighbouring codes (100 and 101) occur for 100.5.
D8_EXTRA_TEST(Sq8OutscapeDitherHasZeroMeanError) {
  double sum = 0.0, sum2 = 0.0;
  bool inRange = true;
  const int N = 1000;
  for (int y = 0; y < N; ++y)
    for (int x = 0; x < N; ++x) {
      const double n = DitherNoise(x, y);
      sum += n;
      sum2 += n * n;
      if (!(n > -1.0 && n < 1.0)) inRange = false;
    }
  const double mean = sum / (N * N), var = sum2 / (N * N) - mean * mean;
  d8test::Check(inRange && Near(mean, 0.0, 0.003) && Near(var, 1.0 / 6.0, 0.003), "dither: the noise is triangular on (-1, 1) with zero mean and variance 1/6");
  bool means = true, plainBiased = false;
  for (double code : {2.2, 50.5, 100.3, 127.9, 200.25, 253.8}) {
    double total = 0.0, plain = 0.0;
    for (int y = 0; y < 256; ++y)
      for (int x = 0; x < 256; ++x) {
        total += QuantizeDithered8(code / 255.0, x, y);
        plain += std::floor(code + 0.5);
      }
    if (!Near(total / 65536.0, code, 0.02)) means = false;
    if (std::fabs(plain / 65536.0 - code) > 0.09) plainBiased = true;
  }
  d8test::Check(means, "dither: the mean code of a constant field equals 255 v for six values (error under 0.02)");
  d8test::Check(plainBiased, "dither negative control: plain rounding is biased by more than 0.09 code on the same values");
  bool ramp = true, plainRampBad = false;
  for (int w = 0; w < 1024; w += 128) {
    double total = 0.0, expected = 0.0, plain = 0.0;
    for (int y = 0; y < 64; ++y)
      for (int x = w; x < w + 128; ++x) {
        const double code = 100.0 + x / 1023.0;
        total += QuantizeDithered8(code / 255.0, x, y);
        expected += code;
        plain += std::floor(code + 0.5);
      }
    if (!Near(total / (64.0 * 128.0), expected / (64.0 * 128.0), 0.05)) ramp = false;
    if (std::fabs(plain - expected) / (64.0 * 128.0) > 0.4) plainRampBad = true;
  }
  d8test::Check(ramp, "dither: every 128-column window of a one-code ramp has the exact average (no banding steps)");
  d8test::Check(plainRampBad, "dither negative control: plain rounding turns the same ramp into a 0.44 code step");
  bool ends = true;
  for (int y = 0; y < 256; ++y)
    for (int x = 0; x < 256; ++x)
      if (QuantizeDithered8(0.0, x, y) != 0 || QuantizeDithered8(1.0, x, y) != 255 || QuantizeDithered8(-0.5, x, y) != 0 || QuantizeDithered8(7.0, x, y) != 255 || QuantizeDithered8(std::nan(""), x, y) != 0) ends = false;
  d8test::Check(ends, "dither: 0 and 1 (and NaN, negatives, values above 1) give exact black and white codes");
  bool repeat = true, low = false, high = false;
  for (int y = 0; y < 32; ++y)
    for (int x = 0; x < 32; ++x) {
      const int c = QuantizeDithered8(100.5 / 255.0, x, y);
      if (c != QuantizeDithered8(100.5 / 255.0, x, y)) repeat = false;
      if (c == 100) low = true;
      if (c == 101) high = true;
    }
  d8test::Check(repeat && low && high, "dither: the same pixel always gets the same code; 100.5 uses both neighbouring codes");
}

// D8-ENSCAPE-EXPOSURE-0022. Statement: the output can be encoded as display sRGB or as linear scene values, and the linear option applies neither tone mapping nor the transfer curve (exposure still applies). Hand values:
// display mode with Reinhard: scene 0.5, scale 1 -> exposed 0.5 -> tone 0.5/1.5 = 1/3 -> sRGB 1.055 (1/3)^(1/2.4) - 0.055 = 0.6125010248; scene 0.25 at scale 2 gives the same (exposure acts before the curve); with the ACES
// fit (x (2.51 x + 0.03)) / (x (2.43 x + 0.59) + 0.14) at 0.5 = 0.6163069544 -> sRGB 0.8073188997; scene 0 -> 0. Linear mode: scene 0.5 at scale 1 -> 0.5; scene 8 at scale 0.25 -> 2.0 (neither clamped nor tone mapped nor
// encoded; a Reinhard tone curve would give 0.667); scene 3.5 at scale 1 -> 3.5 for both tone curves (the curve choice does not matter in linear mode). Negative control: encoding 0.5 in display mode must not give 0.5.
D8_EXTRA_TEST(Sq8OutscapeOutputEncodingDisplayOrLinear) {
  d8test::Check(Near(EncodeOutputChannel(OutputEncoding::SrgbDisplay, ToneCurve::Reinhard, 0.5, 1.0), 0.61250102485184, 1e-9) && Near(EncodeOutputChannel(OutputEncoding::SrgbDisplay, ToneCurve::Reinhard, 0.25, 2.0), 0.61250102485184, 1e-9), "output: display mode tone maps then applies the sRGB curve (0.6125), with exposure applied first");
  d8test::Check(Near(EncodeOutputChannel(OutputEncoding::SrgbDisplay, ToneCurve::Aces, 0.5, 1.0), 0.807318899732381, 1e-9) && EncodeOutputChannel(OutputEncoding::SrgbDisplay, ToneCurve::Reinhard, 0.0, 1.0) == 0.0, "output: the ACES fit gives 0.80732 for 0.5, black stays black");
  d8test::Check(Near(EncodeOutputChannel(OutputEncoding::LinearScene, ToneCurve::Reinhard, 0.5, 1.0), 0.5, 1e-15) && Near(EncodeOutputChannel(OutputEncoding::LinearScene, ToneCurve::Reinhard, 8.0, 0.25), 2.0, 1e-15), "output: linear mode keeps the exposed scene value, unclamped (8 x 0.25 = 2)");
  d8test::Check(Near(EncodeOutputChannel(OutputEncoding::LinearScene, ToneCurve::Aces, 3.5, 1.0), 3.5, 1e-15) && Near(EncodeOutputChannel(OutputEncoding::LinearScene, ToneCurve::Reinhard, 3.5, 1.0), 3.5, 1e-15), "output: the tone curve choice has no effect in linear mode");
  d8test::Check(!Near(EncodeOutputChannel(OutputEncoding::SrgbDisplay, ToneCurve::Reinhard, 0.5, 1.0), 0.5, 0.05) && !Near(EncodeOutputChannel(OutputEncoding::LinearScene, ToneCurve::Reinhard, 8.0, 0.25), 2.0 / 3.0, 0.1), "output negative control: display mode is not the identity and linear mode is not Reinhard");
}

// D8-ENSCAPE-EXPOSURE-0026. Statement: after the tone curve no display value exceeds one or falls below zero, and not-a-number values never reach the saved image (NaN and negative scene values become 0, +infinity becomes full white).
// Checks in display mode for both tone curves on the scene values 0, 1e-9, 0.18, 1, 1e3, 1e9, 1e300, +inf, -inf, NaN, -5 at scales 1 and 1e6: every result lies in [0, 1] and is a number; NaN, -5 and -inf give exactly 0, +inf gives 1.0
// exactly (and 1e300 at scale 1e6 too); the values are non-decreasing in the scene value over the positive range. In linear mode NaN, negatives and -inf give 0 while a finite value passes (1e9 stays 1e9) and +inf becomes a huge finite number
// (never infinite or NaN). SanitizeDisplay clamps 1.7 to 1, -0.3 to 0, NaN to 0 and keeps 0 and 1. Negative control: a plain Reinhard of +inf is NaN (inf/(1+inf)), which would reach the file.
D8_EXTRA_TEST(Sq8OutscapeDisplayValuesStayInRangeNoNaN) {
  const double values[] = {0.0, 1e-9, 0.18, 1.0, 1e3, 1e9, 1e300, std::numeric_limits<double>::infinity(), -std::numeric_limits<double>::infinity(), std::nan(""), -5.0};
  bool inRange = true;
  for (ToneCurve c : {ToneCurve::Reinhard, ToneCurve::Aces})
    for (double scale : {1.0, 1e6})
      for (double v : values) {
        const double o = EncodeOutputChannel(OutputEncoding::SrgbDisplay, c, v, scale);
        if (!(o >= 0.0 && o <= 1.0)) inRange = false;  // false for NaN as well
      }
  d8test::Check(inRange, "display range: every tone-mapped result is a number within [0, 1] for both curves and both scales");
  bool exact = true;
  for (ToneCurve c : {ToneCurve::Reinhard, ToneCurve::Aces}) {
    if (EncodeOutputChannel(OutputEncoding::SrgbDisplay, c, std::nan(""), 1.0) != 0.0 || EncodeOutputChannel(OutputEncoding::SrgbDisplay, c, -5.0, 1.0) != 0.0 || EncodeOutputChannel(OutputEncoding::SrgbDisplay, c, -std::numeric_limits<double>::infinity(), 1.0) != 0.0) exact = false;
    if (EncodeOutputChannel(OutputEncoding::SrgbDisplay, c, std::numeric_limits<double>::infinity(), 1.0) != 1.0 || EncodeOutputChannel(OutputEncoding::SrgbDisplay, c, 1e300, 1e6) != 1.0) exact = false;
  }
  d8test::Check(exact, "display range: NaN, negatives and -inf give exact black, +inf gives exact white");
  bool monotone = true;
  double prev = -1.0;
  for (double v : {0.0, 1e-9, 0.01, 0.18, 1.0, 10.0, 1e3, 1e9}) {
    const double o = EncodeOutputChannel(OutputEncoding::SrgbDisplay, ToneCurve::Reinhard, v, 1.0);
    if (!(o >= prev)) monotone = false;
    prev = o;
  }
  d8test::Check(monotone, "display range: the display value never decreases with the scene value");
  d8test::Check(ToneAcesFit(1e200) == 1.0 && ToneAcesFit(1e31) == 1.0 && ToneAcesFit(1e300) <= 1.0, "display range: the ACES fit saturates at white for huge inputs instead of overflowing to NaN");
  const double inf = std::numeric_limits<double>::infinity();
  const double lin = EncodeOutputChannel(OutputEncoding::LinearScene, ToneCurve::Reinhard, inf, 1.0);
  d8test::Check(EncodeOutputChannel(OutputEncoding::LinearScene, ToneCurve::Reinhard, std::nan(""), 1.0) == 0.0 && EncodeOutputChannel(OutputEncoding::LinearScene, ToneCurve::Reinhard, -2.0, 1.0) == 0.0 && EncodeOutputChannel(OutputEncoding::LinearScene, ToneCurve::Reinhard, -inf, 1.0) == 0.0 &&
                    EncodeOutputChannel(OutputEncoding::LinearScene, ToneCurve::Reinhard, 1e9, 1.0) == 1e9 && std::isfinite(lin) && lin > 1e20, "display range: linear output removes NaN and negatives, keeps finite values and turns +inf into a huge finite number");
  d8test::Check(SanitizeDisplay(1.7) == 1.0 && SanitizeDisplay(-0.3) == 0.0 && SanitizeDisplay(std::nan("")) == 0.0 && SanitizeDisplay(0.0) == 0.0 && SanitizeDisplay(1.0) == 1.0 && SanitizeDisplay(0.25) == 0.25, "display range: SanitizeDisplay clamps to 0..1 and maps NaN to 0");
  d8test::Check(std::isnan(inf / (1.0 + inf)), "display range negative control: Reinhard of +inf is NaN without the guard");
}

}  // namespace
