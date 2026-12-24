// CENSUS4: census rows of the Blender render-anim factory rewritten into measurable clauses (D8-BLENDER-CENSUS-*).
// Kernel code under test: render_census4.h (ScaledSize, ValidAspect, PixelAspectRatio, DisplayAspect, ValidFrameRange, FrameCount, FrameList, ValidFrameRate, FrameSeconds, FrameAtSeconds,
// DisplayGamma, MapValue, ValidMist, MistValue, ShutterInterval, ShutterSamples, ClampSample, ClampedLight) and render_math.h (Clamp, Lerp, Exposure, RgbToBw, InvertColor, Gamma, RgbToHsv, HsvToRgb,
// HueSaturationValue, MixChannel, MixColors, MapRange, MathNode, Dot, Length, ColorRamp, GradientTexture).
// Oracle: data/fam_blender_census4_data.h from tools/xo/family_harness/gen_blender_census4.py (exact rationals, python math and colorsys, closed forms written in the generator), computed outside the C++.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <limits>
#include <string>
#include <vector>

#include "data/fam_blender_census4_data.h"
#include "dino8/kernel/render_census4.h"
#include "dino8/kernel/render_math.h"
#include "test_registry.h"

namespace fam_blender_census4 {
namespace rc = dino8::kernel::rendercensus4;
namespace rm = dino8::kernel::rendermath;

bool Near(double got, double want, double tol) {
  if (got == want) return true;
  if (std::isinf(got) || std::isinf(want) || std::isnan(got) || std::isnan(want)) return false;  // an infinite or undefined value must match exactly
  return std::fabs(got - want) <= tol * std::max(1.0, std::fabs(want));
}
std::string Num(double v) {
  char b[64];
  std::snprintf(b, sizeof b, "%.17g", v);
  return b;
}
void Report(const char* group, const std::string& label, bool ok, const std::string& why = std::string()) {
  const std::string what = std::string(group) + ": " + label + (ok ? "" : " - " + why);
  d8test::Check(ok, what.c_str());
}
bool SameRgb(const rm::Rgb& got, double r, double g, double b, double tol) { return Near(got.r, r, tol) && Near(got.g, g, tol) && Near(got.b, b, tol); }
std::string RgbText(const rm::Rgb& c) { return Num(c.r) + "," + Num(c.g) + "," + Num(c.b); }
}  // namespace fam_blender_census4

// D8-BLENDER-CENSUS-0828, 0829, 0830 (rewritten): output pixels along an axis scaled by a percentage.
D8_EXTRA_TEST(BlenderCensus4ResolutionScale) {
  using namespace fam_blender_census4;
  const std::size_t n = sizeof(kSizes) / sizeof(kSizes[0]);
  for (std::size_t i = 0; i < n; ++i) {
    const SizeCase& c = kSizes[i];
    const SizeCase& other = kSizes[(i + 7) % n];
    // clause: D8-BLENDER-CENSUS-0828 1
    // clause: D8-BLENDER-CENSUS-0828 2
    // clause: D8-BLENDER-CENSUS-0828 3
    // clause: D8-BLENDER-CENSUS-0830 1
    // clause: D8-BLENDER-CENSUS-0830 2
    // clause: D8-BLENDER-CENSUS-0830 3
    const int width = rc::ScaledSize(c.base, c.percent);
    Report("width at percentage", c.label, width == c.want, "got " + std::to_string(width) + " wanted " + std::to_string(c.want));
    // clause: D8-BLENDER-CENSUS-0829 1
    // clause: D8-BLENDER-CENSUS-0829 2
    // clause: D8-BLENDER-CENSUS-0829 3
    const int height = rc::ScaledSize(other.base, other.percent);
    Report("height at percentage", other.label, height == other.want, "got " + std::to_string(height) + " wanted " + std::to_string(other.want));
  }
}

// D8-BLENDER-CENSUS-0831, 0832 (rewritten): the two pixel aspect numbers.
D8_EXTRA_TEST(BlenderCensus4PixelAspect) {
  using namespace fam_blender_census4;
  for (const AspectCase& c : kAspectX) {
    // clause: D8-BLENDER-CENSUS-0831 1
    // clause: D8-BLENDER-CENSUS-0831 2
    const double got = rc::PixelAspectRatio(c.ax, c.ay);
    Report("pixel aspect from x", c.label, Near(got, c.want, 1e-13) && (c.want != 0.0 || got == 0.0), "got " + Num(got) + " wanted " + Num(c.want));
  }
  for (const AspectCase& c : kAspectY) {
    // clause: D8-BLENDER-CENSUS-0832 1
    // clause: D8-BLENDER-CENSUS-0832 2
    const double got = rc::PixelAspectRatio(c.ax, c.ay);
    Report("pixel aspect from y", c.label, Near(got, c.want, 1e-13) && (c.want != 0.0 || got == 0.0), "got " + Num(got) + " wanted " + Num(c.want));
  }
  for (const DisplayCase& c : kDisplay) {
    // clause: D8-BLENDER-CENSUS-0831 3
    // clause: D8-BLENDER-CENSUS-0832 3
    const double got = rc::DisplayAspect(c.w, c.h, c.ax, c.ay);
    Report("display aspect", c.label, Near(got, c.want, 1e-13) && (c.want != 0.0 || got == 0.0), "got " + Num(got) + " wanted " + Num(c.want));
  }
}

// D8-BLENDER-CENSUS-0835, 0836, 0837 (rewritten): the frames of a range stepped from the start.
D8_EXTRA_TEST(BlenderCensus4FrameRangeStepping) {
  using namespace fam_blender_census4;
  for (const FrameCase& c : kFrames) {
    // clause: D8-BLENDER-CENSUS-0835 1
    // clause: D8-BLENDER-CENSUS-0835 2
    // clause: D8-BLENDER-CENSUS-0836 1
    // clause: D8-BLENDER-CENSUS-0836 2
    // clause: D8-BLENDER-CENSUS-0837 1
    // clause: D8-BLENDER-CENSUS-0837 2
    const long long count = rc::FrameCount(c.start, c.end, c.step);
    bool ok = count == c.count;
    std::string why = "count " + std::to_string(count) + " wanted " + std::to_string(c.count);
    if (ok && c.check_list) {
      // clause: D8-BLENDER-CENSUS-0835 3
      // clause: D8-BLENDER-CENSUS-0836 3
      // clause: D8-BLENDER-CENSUS-0837 3
      const std::vector<int> list = rc::FrameList(c.start, c.end, c.step);
      ok = list == c.list;
      why = "frame list differs (" + std::to_string(list.size()) + " frames, wanted " + std::to_string(c.list.size()) + ")";
    }
    Report("frame range", c.label, ok, why);
  }
}

// D8-BLENDER-CENSUS-0838 (rewritten): frame number to seconds and back at a frame rate given as a rate and a base.
D8_EXTRA_TEST(BlenderCensus4FrameRateTime) {
  using namespace fam_blender_census4;
  for (const FpsCase& c : kFrameSeconds) {
    // clause: D8-BLENDER-CENSUS-0838 1
    // clause: D8-BLENDER-CENSUS-0838 3
    const double got = rc::FrameSeconds(c.frame, c.fps, c.base);
    const bool ok = c.ok ? Near(got, c.want, 1e-13) : std::isnan(got);
    Report("frame to seconds", c.label, ok, "got " + Num(got) + " wanted " + Num(c.want));
  }
  for (const AtCase& c : kFrameAt) {
    // clause: D8-BLENDER-CENSUS-0838 2
    // clause: D8-BLENDER-CENSUS-0838 3
    const rc::FrameAt got = rc::FrameAtSeconds(c.seconds, c.fps, c.base);
    Report("seconds to frame", c.label, got.ok == c.ok && (!c.ok || got.frame == c.frame), "got " + std::to_string(got.frame) + (got.ok ? "" : " (refused)") + " wanted " + std::to_string(c.frame));
  }
  const double rates[4][2] = {{24.0, 1.0}, {25.0, 1.0}, {30.0, 1.001}, {60.0, 1.0}};
  for (const auto& r : rates) {
    bool ok = true;
    int first_bad = 0;
    for (int f = -2000; f <= 2000 && ok; ++f) {
      const rc::FrameAt back = rc::FrameAtSeconds(rc::FrameSeconds(f, r[0], r[1]), r[0], r[1]);
      if (!back.ok || back.frame != f) { ok = false; first_bad = f; }
    }
    // clause: D8-BLENDER-CENSUS-0838 2
    Report("frame round trip", "rate " + Num(r[0]) + " base " + Num(r[1]), ok, "frame " + std::to_string(first_bad) + " does not come back");
  }
}

// D8-BLENDER-CENSUS-0760 (rewritten): the display gamma raises colours to the power 1 / gamma.
D8_EXTRA_TEST(BlenderCensus4DisplayGamma) {
  using namespace fam_blender_census4;
  for (const ColCase& c : kDgamma) {
    // clause: D8-BLENDER-CENSUS-0760 1
    // clause: D8-BLENDER-CENSUS-0760 2
    // clause: D8-BLENDER-CENSUS-0760 3
    const rm::Rgb got = rc::DisplayGamma({c.r, c.g, c.b}, c.p);
    Report("display gamma", c.label, SameRgb(got, c.wr, c.wg, c.wb, 1e-12), "got " + RgbText(got));
  }
}

// D8-BLENDER-CENSUS-0759 (rewritten): exposure in stops multiplies colours by two to the power of the stops.
D8_EXTRA_TEST(BlenderCensus4ExposureStops) {
  using namespace fam_blender_census4;
  for (const ColCase& c : kExposure) {
    // clause: D8-BLENDER-CENSUS-0759 1
    // clause: D8-BLENDER-CENSUS-0759 2
    const rm::Rgb got = rm::Exposure({c.r, c.g, c.b}, c.p);
    Report("exposure in stops", c.label, SameRgb(got, c.wr, c.wg, c.wb, 1e-12), "got " + RgbText(got));
  }
}

// D8-BLENDER-CENSUS-0461 (rewritten): the gamma node raises each positive channel to the gamma.
D8_EXTRA_TEST(BlenderCensus4GammaNode) {
  using namespace fam_blender_census4;
  for (const ColCase& c : kGamma) {
    // clause: D8-BLENDER-CENSUS-0461 1
    // clause: D8-BLENDER-CENSUS-0461 2
    // clause: D8-BLENDER-CENSUS-0461 3
    const rm::Rgb got = rm::Gamma({c.r, c.g, c.b}, c.p);
    Report("gamma node", c.label, SameRgb(got, c.wr, c.wg, c.wb, 1e-12), "got " + RgbText(got));
  }
}

// D8-BLENDER-CENSUS-0480 (rewritten): invert blends a colour with its complement.
D8_EXTRA_TEST(BlenderCensus4InvertColour) {
  using namespace fam_blender_census4;
  for (const ColCase& c : kInvert) {
    // clause: D8-BLENDER-CENSUS-0480 1
    // clause: D8-BLENDER-CENSUS-0480 2
    const rm::Rgb got = rm::InvertColor({c.r, c.g, c.b}, c.p);
    Report("invert", c.label, SameRgb(got, c.wr, c.wg, c.wb, 1e-12), "got " + RgbText(got));
  }
}

// D8-BLENDER-CENSUS-0499 (rewritten): colour to grey with the luminance weights of the Rec. 709 primaries.
D8_EXTRA_TEST(BlenderCensus4RgbToBw) {
  using namespace fam_blender_census4;
  for (const BwCase& c : kBw) {
    // clause: D8-BLENDER-CENSUS-0499 1
    // clause: D8-BLENDER-CENSUS-0499 2
    const double got = rm::RgbToBw({c.r, c.g, c.b});
    Report("rgb to bw", c.label, Near(got, c.want, 1e-13), "got " + Num(got) + " wanted " + Num(c.want));
  }
}

// D8-BLENDER-CENSUS-0481 (rewritten): the colour mix blend modes with a factor and the optional clamp.
D8_EXTRA_TEST(BlenderCensus4MixColours) {
  using namespace fam_blender_census4;
  for (const MixCase& c : kMix) {
    // clause: D8-BLENDER-CENSUS-0481 1
    // clause: D8-BLENDER-CENSUS-0481 2
    // clause: D8-BLENDER-CENSUS-0481 3
    const rm::Rgb got = rm::MixColors(static_cast<rm::MixBlend>(c.mode), c.fac, {c.a[0], c.a[1], c.a[2]}, {c.b[0], c.b[1], c.b[2]}, c.clamp);
    // the clamp is off when the argument is left out
    const bool by_default = c.clamp || SameRgb(rm::MixColors(static_cast<rm::MixBlend>(c.mode), c.fac, {c.a[0], c.a[1], c.a[2]}, {c.b[0], c.b[1], c.b[2]}), c.want[0], c.want[1], c.want[2], 1e-12);
    Report("mix colours", c.label, SameRgb(got, c.want[0], c.want[1], c.want[2], 1e-12) && by_default, "got " + RgbText(got));
  }
}

// D8-BLENDER-CENSUS-0479 (rewritten): hue, saturation and value shifts through the hue/saturation/value conversion.
D8_EXTRA_TEST(BlenderCensus4HueSaturation) {
  using namespace fam_blender_census4;
  for (const Rgb2Case& c : kRgbToHsv) {
    // clause: D8-BLENDER-CENSUS-0479 1
    const rm::Rgb got = rm::RgbToHsv({c.r, c.g, c.b});
    Report("rgb to hsv", c.label, SameRgb(got, c.wr, c.wg, c.wb, 1e-12), "got " + RgbText(got));
  }
  for (const Rgb2Case& c : kHsvToRgb) {
    // clause: D8-BLENDER-CENSUS-0479 2
    const rm::Rgb got = rm::HsvToRgb({c.r, c.g, c.b});
    Report("hsv to rgb", c.label, SameRgb(got, c.wr, c.wg, c.wb, 1e-12), "got " + RgbText(got));
  }
  for (const HsvCase& c : kHueSat) {
    // clause: D8-BLENDER-CENSUS-0479 3
    // clause: D8-BLENDER-CENSUS-0479 4
    const rm::Rgb got = rm::HueSaturationValue({c.r, c.g, c.b}, c.hue, c.saturation, c.value, c.fac);
    Report("hue saturation value", c.label, SameRgb(got, c.wr, c.wg, c.wb, 1e-12), "got " + RgbText(got));
  }
}

// D8-BLENDER-CENSUS-0467 (rewritten): remap a number from a source range to a target range.
D8_EXTRA_TEST(BlenderCensus4MapRange) {
  using namespace fam_blender_census4;
  for (const MapRangeCase& c : kMapRange) {
    // clause: D8-BLENDER-CENSUS-0467 1
    // clause: D8-BLENDER-CENSUS-0467 2
    // clause: D8-BLENDER-CENSUS-0467 3
    // clause: D8-BLENDER-CENSUS-0467 4
    const double got = rm::MapRange(c.v, c.fmin, c.fmax, c.tmin, c.tmax, static_cast<rm::MapRangeMode>(c.mode), c.steps, c.clamp);
    Report("map range", c.label, Near(got, c.want, 1e-12), "got " + Num(got) + " wanted " + Num(c.want));
  }
}

// D8-BLENDER-CENSUS-0469 (rewritten): the arithmetic, power, root and comparison operations of the number-math node.
D8_EXTRA_TEST(BlenderCensus4MathArithmetic) {
  using namespace fam_blender_census4;
  for (const MathCase& c : kMathArith) {
    // clause: D8-BLENDER-CENSUS-0469 1
    // clause: D8-BLENDER-CENSUS-0469 2
    // clause: D8-BLENDER-CENSUS-0469 3
    // clause: D8-BLENDER-CENSUS-0469 4
    const rm::MathOp op = static_cast<rm::MathOp>(c.op);
    const double got = rm::MathNode(op, c.a, c.b, c.c);
    // inputs left out are 0: the same answer with the last one or two arguments omitted
    const bool left_out = (c.c != 0.0 || Near(rm::MathNode(op, c.a, c.b), c.want, 1e-12)) && (c.b != 0.0 || c.c != 0.0 || Near(rm::MathNode(op, c.a), c.want, 1e-12));
    Report("math arithmetic", c.label, Near(got, c.want, 1e-12) && left_out, "got " + Num(got) + " wanted " + Num(c.want));
  }
}

// D8-BLENDER-CENSUS-0498 (rewritten): the rounding, modulo, wrapping, snapping and angle operations of the number-math node.
D8_EXTRA_TEST(BlenderCensus4MathRounding) {
  using namespace fam_blender_census4;
  for (const MathCase& c : kMathRound) {
    // clause: D8-BLENDER-CENSUS-0498 1
    // clause: D8-BLENDER-CENSUS-0498 2
    // clause: D8-BLENDER-CENSUS-0498 3
    // clause: D8-BLENDER-CENSUS-0498 4
    const rm::MathOp op = static_cast<rm::MathOp>(c.op);
    const double got = rm::MathNode(op, c.a, c.b, c.c);
    // inputs left out are 0: the same answer with the last one or two arguments omitted
    const bool left_out = (c.c != 0.0 || Near(rm::MathNode(op, c.a, c.b), c.want, 1e-12)) && (c.b != 0.0 || c.c != 0.0 || Near(rm::MathNode(op, c.a), c.want, 1e-12));
    Report("math rounding", c.label, Near(got, c.want, 1e-12) && left_out, "got " + Num(got) + " wanted " + Num(c.want));
  }
}

namespace fam_blender_census4 {
void RampCases(bool linear, const char* group, const char* label_prefix, bool* any) {
  (void)label_prefix;
  for (const RampCase& c : kRamp) {
    if ((c.interp == 0) != linear) continue;
    std::vector<rm::RampStop> stops;
    stops.reserve(c.stops.size() + 1);
    for (const auto& s : c.stops) stops.push_back({s[0], {s[1], s[2], s[3]}});
    // the slot just after the last stop holds not-a-number, so that a read past the end of the list shows in the result
    const double nan = std::numeric_limits<double>::quiet_NaN();
    *(stops.data() + c.stops.size()) = rm::RampStop{nan, {nan, nan, nan}};
    const rm::Rgb got = rm::ColorRamp(stops, static_cast<rm::RampInterp>(c.interp), c.fac);
    Report(group, c.label, SameRgb(got, c.want[0], c.want[1], c.want[2], 1e-12), "got " + RgbText(got));
    *any = true;
  }
}
}  // namespace fam_blender_census4

// D8-BLENDER-CENSUS-0465 (rewritten): a colour ramp with linear interpolation.
D8_EXTRA_TEST(BlenderCensus4ColorRampLinear) {
  using namespace fam_blender_census4;
  bool any = false;
  // clause: D8-BLENDER-CENSUS-0465 1
  // clause: D8-BLENDER-CENSUS-0465 2
  // clause: D8-BLENDER-CENSUS-0465 3
  RampCases(true, "colour ramp linear", "", &any);
  d8test::Check(any, "colour ramp linear: the table has cases");
}

// D8-BLENDER-CENSUS-0496 (rewritten): a colour ramp with constant or ease interpolation.
D8_EXTRA_TEST(BlenderCensus4ColorRampConstantEase) {
  using namespace fam_blender_census4;
  bool any = false;
  // clause: D8-BLENDER-CENSUS-0496 1
  // clause: D8-BLENDER-CENSUS-0496 2
  // clause: D8-BLENDER-CENSUS-0496 3
  RampCases(false, "colour ramp constant and ease", "", &any);
  d8test::Check(any, "colour ramp constant and ease: the table has cases");
}

// D8-BLENDER-CENSUS-0486 (rewritten): the gradient types as a function of a position.
D8_EXTRA_TEST(BlenderCensus4GradientBlend) {
  using namespace fam_blender_census4;
  for (const GradCase& c : kGradient) {
    // clause: D8-BLENDER-CENSUS-0486 1
    // clause: D8-BLENDER-CENSUS-0486 2
    // clause: D8-BLENDER-CENSUS-0486 3
    const double got = rm::GradientTexture(static_cast<rm::GradientType>(c.type), {c.x, c.y, c.z});
    Report("gradient", c.label, Near(got, c.want, 1e-12), "got " + Num(got) + " wanted " + Num(c.want));
  }
}

// D8-BLENDER-CENSUS-0468 (rewritten): offset, scale and optional limits of a single value.
D8_EXTRA_TEST(BlenderCensus4MapValue) {
  using namespace fam_blender_census4;
  for (const MapValCase& c : kMapValue) {
    rc::MapValueSettings s;
    s.offset = c.offset;
    s.size = c.size;
    s.minimum = c.minimum;
    s.maximum = c.maximum;
    s.use_minimum = c.use_min;
    s.use_maximum = c.use_max;
    // clause: D8-BLENDER-CENSUS-0468 1
    // clause: D8-BLENDER-CENSUS-0468 2
    const double got = rc::MapValue(c.v, s);
    Report("map value", c.label, Near(got, c.want, 1e-13), "got " + Num(got) + " wanted " + Num(c.want));
  }
}

// D8-BLENDER-CENSUS-0891 (rewritten): the mist pass value with linear falloff.
D8_EXTRA_TEST(BlenderCensus4MistPassLinear) {
  using namespace fam_blender_census4;
  for (const MistCase& c : kMist) {
    if (c.falloff != 1) continue;
    // clause: D8-BLENDER-CENSUS-0891 1
    // clause: D8-BLENDER-CENSUS-0891 2
    const double got = rc::MistValue(c.z, c.start, c.depth, rc::MistFalloff::Linear);
    Report("mist pass linear", c.label, c.ok ? Near(got, c.want, 1e-13) : std::isnan(got), "got " + Num(got) + " wanted " + Num(c.want));
  }
}

// D8-BLENDER-CENSUS-0948 (rewritten): the world mist start, depth and falloff curve.
D8_EXTRA_TEST(BlenderCensus4MistWorldFalloff) {
  using namespace fam_blender_census4;
  for (const MistCase& c : kMist) {
    if (c.falloff == 1) continue;
    // clause: D8-BLENDER-CENSUS-0948 1
    // clause: D8-BLENDER-CENSUS-0948 2
    // clause: D8-BLENDER-CENSUS-0948 3
    const double got = rc::MistValue(c.z, c.start, c.depth, static_cast<rc::MistFalloff>(c.falloff));
    Report("mist world falloff", c.label, c.ok ? Near(got, c.want, 1e-13) : std::isnan(got), "got " + Num(got) + " wanted " + Num(c.want));
  }
  // clause: D8-BLENDER-CENSUS-0948 4
  d8test::Check(rc::ValidMist(0.0, 1e-300) && !rc::ValidMist(0.0, 0.0) && !rc::ValidMist(-1e-300, 1.0) && rc::ValidMist(1e300, 1.0), "mist settings: start 0 and a tiny depth are accepted, depth 0 and a negative start are not");
}

// D8-BLENDER-CENSUS-0721 (rewritten): the shutter length is a fraction of a frame.
D8_EXTRA_TEST(BlenderCensus4ShutterLength) {
  using namespace fam_blender_census4;
  for (const ShutterCase& c : kShutter) {
    const rc::ShutterSpan s = rc::ShutterInterval(c.frame, c.shutter, static_cast<rc::ShutterPosition>(c.position));
    // clause: D8-BLENDER-CENSUS-0721 1
    // clause: D8-BLENDER-CENSUS-0721 2
    // clause: D8-BLENDER-CENSUS-0721 3
    const bool ok = s.ok == c.ok && (!c.ok || Near(s.t1 - s.t0, c.shutter, 1e-12));
    Report("shutter length", c.label, ok, "span " + Num(s.t0) + " to " + Num(s.t1));
  }
}

// D8-BLENDER-CENSUS-0720 (rewritten): where the open shutter sits around the frame.
D8_EXTRA_TEST(BlenderCensus4ShutterPlacement) {
  using namespace fam_blender_census4;
  for (const ShutterCase& c : kShutter) {
    const rc::ShutterSpan s = rc::ShutterInterval(c.frame, c.shutter, static_cast<rc::ShutterPosition>(c.position));
    // clause: D8-BLENDER-CENSUS-0720 1
    // clause: D8-BLENDER-CENSUS-0720 2
    const bool ok = s.ok == c.ok && (!c.ok || (Near(s.t0, c.t0, 1e-13) && Near(s.t1, c.t1, 1e-13)));
    Report("shutter placement", c.label, ok, "span " + Num(s.t0) + " to " + Num(s.t1) + " wanted " + Num(c.t0) + " to " + Num(c.t1));
  }
}

// D8-BLENDER-CENSUS-0725 (rewritten): sample times across the open shutter.
D8_EXTRA_TEST(BlenderCensus4ShutterSteps) {
  using namespace fam_blender_census4;
  for (const SampleCase& c : kShutterSamples) {
    const rc::ShutterSpan span = rc::ShutterInterval(c.frame, c.shutter, static_cast<rc::ShutterPosition>(c.position));
    // clause: D8-BLENDER-CENSUS-0725 1
    // clause: D8-BLENDER-CENSUS-0725 2
    // clause: D8-BLENDER-CENSUS-0725 3
    const std::vector<double> got = rc::ShutterSamples(span, c.steps);
    bool ok = got.size() == c.want.size();
    for (std::size_t i = 0; ok && i < got.size(); ++i) ok = Near(got[i], c.want[i], 1e-12);
    Report("shutter samples", c.label, ok, "got " + std::to_string(got.size()) + " samples, wanted " + std::to_string(c.want.size()));
  }
}

// D8-BLENDER-CENSUS-0696, 0697 (rewritten): the light clamps for direct and indirect light.
D8_EXTRA_TEST(BlenderCensus4ClampLight) {
  using namespace fam_blender_census4;
  for (const ClampCase& c : kClamp) {
    // clause: D8-BLENDER-CENSUS-0696 1
    // clause: D8-BLENDER-CENSUS-0696 2
    // clause: D8-BLENDER-CENSUS-0697 1
    // clause: D8-BLENDER-CENSUS-0697 2
    const rm::Rgb got = rc::ClampSample({c.r, c.g, c.b}, c.limit);
    Report("sample clamp", c.label, SameRgb(got, c.wr, c.wg, c.wb, 1e-13), "got " + RgbText(got));
  }
  for (const LightCase& c : kLight) {
    // clause: D8-BLENDER-CENSUS-0696 3
    // clause: D8-BLENDER-CENSUS-0697 3
    const rm::Rgb got = rc::ClampedLight({c.dr, c.dg, c.db}, c.dlimit, {c.ir, c.ig, c.ib}, c.ilimit);
    Report("clamped light", c.label, SameRgb(got, c.wr, c.wg, c.wb, 1e-13), "got " + RgbText(got));
  }
}
