// SQ14 ux squad: number slider modes and slider animation (ux_slider.h).
//
// Oracles: the expected values are worked out by hand in the comments from the plain definition of the mode (nearest whole / even / odd number,
// halves away from zero) and, for sweeps, by a separate brute-force search over the candidate numbers written in this file (no code of the slider).
// The animation is checked against the closed form of a ramp, a sawtooth and a triangle wave computed here with fmod.
#include <cmath>
#include <string>

#include "dino8/kernel/ux_slider.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel::ux;

bool Is(std::optional<double> v, double want) { return v.has_value() && *v == want; }

// Reference: the number of the lattice {offset + step k} nearest to v, by searching k; a tie goes to the larger absolute value, and exactly zero to the
// larger number.
double BruteNearest(double v, double offset, double step) {
  double best = 0, bestd = 1e300;
  for (int k = -200; k <= 200; ++k) {
    const double c = offset + step * k;
    const double d = std::fabs(c - v);
    const bool better = d < bestd || (d == bestd && (std::fabs(c) > std::fabs(best) || (v == 0.0 && c > best)));
    if (better) { best = c; bestd = d; }
  }
  return best;
}

// D8-GH-CENSUS-0095: the slider's integer mode returns whole numbers only.
D8_EXTRA_TEST(Sq14UxSliderIntegerMode) {
  // Nearest whole number: 2.4 -> 2, 2.6 -> 3, -2.4 -> -2, -2.6 -> -3.
  const SliderKind I = SliderKind::Integer;
  d8test::Check(Is(SnapSliderValue(2.4, I, -100, 100), 2) && Is(SnapSliderValue(2.6, I, -100, 100), 3) && Is(SnapSliderValue(-2.4, I, -100, 100), -2) && Is(SnapSliderValue(-2.6, I, -100, 100), -3), "integer mode: 2.4 -> 2, 2.6 -> 3, -2.4 -> -2, -2.6 -> -3");
  // Halves go away from zero.
  d8test::Check(Is(SnapSliderValue(2.5, I, -100, 100), 3) && Is(SnapSliderValue(-2.5, I, -100, 100), -3) && Is(SnapSliderValue(0.5, I, -100, 100), 1) && Is(SnapSliderValue(-0.5, I, -100, 100), -1) && Is(SnapSliderValue(0.0, I, -100, 100), 0), "integer mode: halves go away from zero (2.5 -> 3, -2.5 -> -3, 0.5 -> 1, -0.5 -> -1), 0 stays 0");
  // A sweep against std::round (halves away from zero) over -12 .. 12 in steps of 1/8 (exact in binary).
  bool sweep = true;
  for (int i = -96; i <= 96; ++i) {
    const double v = i / 8.0;
    const auto r = SnapSliderValue(v, I, -100, 100);
    if (!r || *r != std::round(v) || *r != BruteNearest(v, 0, 1)) sweep = false;
  }
  d8test::Check(sweep, "integer mode: 193 values from -12 to 12 in steps of 0.125 all give the nearest whole number (halves away from zero)");
  // Range: held inside; a range with fractional ends gives the nearest whole number inside it.
  d8test::Check(Is(SnapSliderValue(15.2, I, 0, 10), 10) && Is(SnapSliderValue(-3.7, I, 0, 10), 0) && Is(SnapSliderValue(10.0, I, 0, 10), 10) && Is(SnapSliderValue(0.0, I, 0, 10), 0), "integer mode: 15.2 in 0..10 gives 10, -3.7 gives 0, the ends 0 and 10 are allowed");
  d8test::Check(Is(SnapSliderValue(0.4, I, 0.5, 9.5), 1) && Is(SnapSliderValue(9.9, I, 0.5, 9.5), 9) && Is(SnapSliderValue(5.0, I, 0.5, 9.5), 5), "integer mode: in the range 0.5 .. 9.5, 0.4 gives 1 (smallest whole number inside) and 9.9 gives 9 (largest)");
  // Refusals.
  d8test::Check(!SnapSliderValue(0.5, I, 0.2, 0.8) && !SnapSliderValue(std::nan(""), I, 0, 10) && !SnapSliderValue(INFINITY, I, 0, 10) && !SnapSliderValue(5, I, 10, 0) && !SnapSliderValue(1e16, I, -1e17, 1e17) && !SnapSliderValue(5, I, 0, INFINITY), "integer mode: a range 0.2 .. 0.8 holds no whole number, NaN, infinity, an inverted range, 1e16 and an infinite range are refused");
  d8test::Check(Is(SnapSliderValue(3.0, I, 3, 3), 3) && Is(SnapSliderValue(7.0, I, 3, 3), 3), "integer mode: the one-number range 3 .. 3 gives 3");
  // The size limit: 1e15 itself is allowed, anything above it is refused (the whole numbers are then no longer exact enough to snap).
  d8test::Check(Is(SnapSliderValue(1e15, I, -2e15, 2e15), 1e15) && Is(SnapSliderValue(-1e15, I, -2e15, 2e15), -1e15) && !SnapSliderValue(1e15 + 0.5, I, -2e15, 2e15) && !SnapSliderValue(-1e15 - 0.5, I, -2e15, 2e15), "integer mode: 1e15 and -1e15 are accepted; 1e15 + 0.5 and -1e15 - 0.5 are refused");
  // Negative control: the float mode keeps the fraction.
  d8test::Check(Is(SnapSliderValue(2.6, SliderKind::Float, 0, 10), 2.6) && Is(SnapSliderValue(12.0, SliderKind::Float, 0, 10), 10), "float mode (control): 2.6 stays 2.6, 12 is held to 10");
  // Steps are 1 per step; the value is made whole first; stops at the ends.
  d8test::Check(Is(StepSliderValue(3, I, 4, 0.5, 0, 10), 7) && Is(StepSliderValue(3, I, -5, 0.5, 0, 10), 0) && Is(StepSliderValue(3, I, 20, 0.5, 0, 10), 10) && Is(StepSliderValue(3.4, I, 1, 0.5, 0, 10), 4) && Is(StepSliderValue(3.6, I, 0, 0.5, 0, 10), 4), "integer steps: 3 + 4 -> 7, 3 - 5 -> 0 (stops), 3 + 20 -> 10 (stops), 3.4 + 1 -> 4, 3.6 + 0 -> 4");
  // The mode name.
  SliderKind k = SliderKind::Float;
  d8test::Check(ParseSliderKind("integer", k) && k == SliderKind::Integer && ParseSliderKind("  INTEGER ", k) && std::string(SliderKindName(SliderKind::Integer)) == "integer" && !ParseSliderKind("whole", k) && !ParseSliderKind("", k) && k == SliderKind::Integer, "the mode is named integer, read in any letter case with blanks around; unknown names leave it as it was");
}

// D8-GH-CENSUS-0098: the slider's odd mode returns odd whole numbers only.
D8_EXTRA_TEST(Sq14UxSliderOddMode) {
  const SliderKind O = SliderKind::Odd;
  // Nearest odd: 2.9 -> 3, 3.1 -> 3, 3.9 -> 3 (|3.9 - 3| = 0.9, |3.9 - 5| = 1.1), 4.1 -> 5, -2.9 -> -3, -4.1 -> -5, 1 -> 1, -1 -> -1.
  d8test::Check(Is(SnapSliderValue(2.9, O, -100, 100), 3) && Is(SnapSliderValue(3.1, O, -100, 100), 3) && Is(SnapSliderValue(3.9, O, -100, 100), 3) && Is(SnapSliderValue(4.1, O, -100, 100), 5) && Is(SnapSliderValue(-2.9, O, -100, 100), -3) && Is(SnapSliderValue(-4.1, O, -100, 100), -5) && Is(SnapSliderValue(1, O, -100, 100), 1) && Is(SnapSliderValue(-1, O, -100, 100), -1), "odd mode: 2.9 -> 3, 3.1 -> 3, 3.9 -> 3, 4.1 -> 5, -2.9 -> -3, -4.1 -> -5, 1 and -1 stay");
  // Halfway between two odd numbers is an even number: it goes away from zero; 0 goes to 1.
  d8test::Check(Is(SnapSliderValue(4, O, -100, 100), 5) && Is(SnapSliderValue(-4, O, -100, 100), -5) && Is(SnapSliderValue(2, O, -100, 100), 3) && Is(SnapSliderValue(-2, O, -100, 100), -3) && Is(SnapSliderValue(0, O, -100, 100), 1), "odd mode: the even numbers 4, -4, 2, -2 go away from zero (5, -5, 3, -3) and 0 goes to 1");
  // A sweep against a brute-force search over the odd numbers -199 .. 201: -12 .. 12 in steps of 1/8.
  bool sweep = true, all_odd = true;
  for (int i = -96; i <= 96; ++i) {
    const double v = i / 8.0;
    const auto r = SnapSliderValue(v, O, -100, 100);
    if (!r || *r != BruteNearest(v, 1, 2)) sweep = false;
    if (r && std::fmod(std::fabs(*r), 2.0) != 1.0) all_odd = false;
  }
  d8test::Check(sweep && all_odd, "odd mode: 193 values from -12 to 12 give exactly the nearest odd number found by brute force, and every result is odd");
  // Range: the largest odd number <= max, the smallest >= min.
  d8test::Check(Is(SnapSliderValue(11.7, O, 0, 10), 9) && Is(SnapSliderValue(-3, O, 0, 10), 1) && Is(SnapSliderValue(10, O, 0, 10), 9) && Is(SnapSliderValue(0, O, 0, 10), 1) && Is(SnapSliderValue(4.4, O, 4, 6), 5) && Is(SnapSliderValue(4, O, 4, 6), 5) && Is(SnapSliderValue(6, O, 4, 6), 5), "odd mode: in 0..10 the value 11.7 gives 9, -3 gives 1, 10 gives 9, 0 gives 1; in 4..6 the only odd number 5 is the result for 4.4, 4 and 6");
  d8test::Check(Is(SnapSliderValue(3, O, 3, 3), 3) && Is(SnapSliderValue(100, O, 3, 3), 3), "odd mode: the range 3 .. 3 gives 3");
  d8test::Check(!SnapSliderValue(4, O, 4, 4) && !SnapSliderValue(4.5, O, 4.2, 4.8) && !SnapSliderValue(std::nan(""), O, 0, 10) && !SnapSliderValue(5, O, 10, 0), "odd mode: ranges 4 .. 4 and 4.2 .. 4.8 hold no odd number; NaN and an inverted range are refused");
  // Negative control: even mode returns the even numbers for the same inputs.
  const SliderKind E = SliderKind::Even;
  d8test::Check(Is(SnapSliderValue(3.2, E, -100, 100), 4) && Is(SnapSliderValue(3.2, O, -100, 100), 3) && Is(SnapSliderValue(3, E, -100, 100), 4) && Is(SnapSliderValue(2.9, E, -100, 100), 2) && Is(SnapSliderValue(-3, E, -100, 100), -4) && Is(SnapSliderValue(0, E, -100, 100), 0), "even mode (control): 3.2 -> 4 where odd gives 3; 3 and -3 are halfway between even numbers and go away from zero (4, -4); 0 stays 0");
  // Steps are 2 per step from the odd number the value is first moved to.
  d8test::Check(Is(StepSliderValue(3, O, 1, 0.5, 0, 10), 5) && Is(StepSliderValue(3, O, 3, 0.5, 0, 10), 9) && Is(StepSliderValue(3, O, -2, 0.5, -10, 10), -1) && Is(StepSliderValue(4, O, 1, 0.5, 0, 10), 7) && Is(StepSliderValue(7, O, 10, 0.5, 1, 9), 9) && Is(StepSliderValue(7, O, -10, 0.5, 1, 9), 1) && Is(StepSliderValue(3.2, O, 0, 0.5, 0, 10), 3), "odd steps of 2: 3 + 1 -> 5, 3 + 3 -> 9, 3 - 2 -> -1, 4 (moved to 5) + 1 -> 7, stops at 9 and 1, 3.2 + 0 -> 3");
  d8test::Check(Is(StepSliderValue(3, E, 1, 0.5, 0, 10), 6) && Is(StepSliderValue(3.5, SliderKind::Float, 2, 0.25, 0, 10), 4.0) && !StepSliderValue(3.5, SliderKind::Float, 2, 0.0, 0, 10) && !StepSliderValue(4, O, 1, 0.5, 4, 4), "steps: even 3 (moved to 4) + 1 -> 6; float steps use the given step (3.5 + 2 x 0.25 = 4); a zero float step and an empty odd range are refused");
  SliderKind k = SliderKind::Float;
  d8test::Check(ParseSliderKind("Odd", k) && k == SliderKind::Odd && ParseSliderKind(" even", k) && k == SliderKind::Even && ParseSliderKind("odd \t", k) && k == SliderKind::Odd && ParseSliderKind("\n Even\n", k) && k == SliderKind::Even && !ParseSliderKind("   ", k) && !ParseSliderKind("o dd", k) && std::string(SliderKindName(SliderKind::Odd)) == "odd" && std::string(SliderKindName(SliderKind::Even)) == "even" && std::string(SliderKindName(SliderKind::Float)) == "float" && !ParseSliderKind("odds", k) && !ParseSliderKind("oddly", k) && !ParseSliderKind("ev", k) && !ParseSliderKind("floats", k) && !ParseSliderKind("integers", k) && k == SliderKind::Even, "the mode names are odd, even and float, read in any letter case; longer or shorter words (odds, ev, floats, integers) are not names");
}

// D8-GH-CENSUS-0101: animating a slider across its range.
D8_EXTRA_TEST(Sq14UxSliderAnimation) {
  const auto once = SliderAnimation::Make(0, 10, 4, AnimationMode::Once, SliderKind::Float);
  const auto loop = SliderAnimation::Make(0, 10, 4, AnimationMode::Loop, SliderKind::Float);
  const auto ping = SliderAnimation::Make(0, 10, 4, AnimationMode::PingPong, SliderKind::Float);
  d8test::Check(once && loop && ping, "setup: the three animations of 0..10 over 4 s are made");
  if (!once || !loop || !ping) return;
  // Once: a ramp 10 t / 4 held at 10; negative time is time 0.
  d8test::Check(once->ValueAt(0) == 0 && once->ValueAt(1) == 2.5 && once->ValueAt(2) == 5 && once->ValueAt(4) == 10 && once->ValueAt(6) == 10 && once->ValueAt(1e6) == 10 && once->ValueAt(-1) == 0, "once: 0 s -> 0, 1 s -> 2.5, 2 s -> 5, 4 s -> 10, then it stays at 10; before 0 s it is 0");
  // Loop: a sawtooth, back to 0 after each full run.
  d8test::Check(loop->ValueAt(0) == 0 && loop->ValueAt(1) == 2.5 && loop->ValueAt(4) == 0 && loop->ValueAt(5) == 2.5 && loop->ValueAt(7) == 7.5 && loop->ValueAt(8) == 0 && loop->ValueAt(11) == 7.5, "loop: 1 s -> 2.5, 4 s -> 0 again, 5 s -> 2.5, 7 s -> 7.5, 8 s -> 0, 11 s -> 7.5");
  // Ping-pong: a triangle wave of period 8 s.
  d8test::Check(ping->ValueAt(0) == 0 && ping->ValueAt(2) == 5 && ping->ValueAt(4) == 10 && ping->ValueAt(5) == 7.5 && ping->ValueAt(6) == 5 && ping->ValueAt(8) == 0 && ping->ValueAt(9) == 2.5 && ping->ValueAt(12) == 10, "ping-pong: 2 s -> 5, 4 s -> 10, 5 s -> 7.5, 6 s -> 5, 8 s -> 0, 9 s -> 2.5, 12 s -> 10");
  // A sweep over 0 .. 30 s in steps of 1/8 s against fmod forms of the same curves.
  bool sweep = true, inside = true;
  for (int i = 0; i <= 240; ++i) {
    const double t = i / 8.0;
    const double eo = 10.0 * std::fmin(t / 4.0, 1.0);
    const double el = 10.0 * std::fmod(t, 4.0) / 4.0;
    const double m = std::fmod(t, 8.0);
    const double ep = 10.0 * (m <= 4.0 ? m / 4.0 : (8.0 - m) / 4.0);
    if (std::fabs(once->ValueAt(t) - eo) > 1e-12 || std::fabs(loop->ValueAt(t) - el) > 1e-12 || std::fabs(ping->ValueAt(t) - ep) > 1e-12) sweep = false;
    for (double v : {once->ValueAt(t), loop->ValueAt(t), ping->ValueAt(t)}) if (v < 0 || v > 10) inside = false;
  }
  d8test::Check(sweep && inside, "all three modes agree with their closed forms at 241 times from 0 to 30 s and never leave 0..10");
  // A range that does not start at 0 and a negative one.
  const auto neg = SliderAnimation::Make(-5, 5, 10, AnimationMode::Once, SliderKind::Float);
  const auto off = SliderAnimation::Make(20, 30, 2, AnimationMode::PingPong, SliderKind::Float);
  d8test::Check(neg && off && neg->ValueAt(2.5) == -2.5 && neg->ValueAt(5) == 0 && off->ValueAt(0.5) == 22.5 && off->ValueAt(3) == 25 && off->ValueAt(4) == 20, "-5..5 over 10 s is -2.5 at 2.5 s and 0 at 5 s; 20..30 ping-pong over 2 s is 22.5 at 0.5 s, 25 at 3 s, 20 at 4 s");
  // The slider mode applies to every frame: whole numbers, odd numbers.
  const auto whole = SliderAnimation::Make(0, 10, 4, AnimationMode::Once, SliderKind::Integer);
  const auto odd = SliderAnimation::Make(0, 10, 4, AnimationMode::Once, SliderKind::Odd);
  d8test::Check(whole && odd && whole->ValueAt(0.5) == 1 && whole->ValueAt(0.7) == 2 && whole->ValueAt(1) == 3 && odd->ValueAt(0) == 1 && odd->ValueAt(1) == 3 && odd->ValueAt(2) == 5 && odd->ValueAt(4) == 9, "integer animation: 1.25 -> 1, 1.75 -> 2, 2.5 -> 3; odd animation: 0 -> 1, 2.5 -> 3, 5 -> 5, 10 -> 9 (the largest odd number inside 0..10)");
  bool whole_ok = true, odd_ok = true;
  for (int i = 0; i <= 160; ++i) {
    const double t = i / 32.0;
    if (whole->ValueAt(t) != std::round(whole->Position(t) * 10.0)) whole_ok = false;
    if (std::fmod(odd->ValueAt(t), 2.0) != 1.0) odd_ok = false;
  }
  d8test::Check(whole_ok && odd_ok, "integer animation gives the rounded ramp, odd animation only odd numbers, at 161 times");
  // A duration below one second is fine: 0..10 over 0.5 s is 5 at 0.25 s; at 10 fps that is round(5) + 1 = 6 frames.
  const auto brisk = SliderAnimation::Make(0, 10, 0.5, AnimationMode::Once, SliderKind::Float);
  d8test::Check(brisk && brisk->ValueAt(0.25) == 5 && brisk->ValueAt(0.5) == 10 && brisk->FrameCount(10) == 6, "a duration of 0.5 s is allowed: 5 at 0.25 s, 10 at 0.5 s, 6 frames at 10 fps");
  // Frame counts.
  d8test::Check(once->FrameCount(25) == 101 && loop->FrameCount(25) == 100 && ping->FrameCount(25) == 100 && once->FrameCount(0) == 0 && once->FrameCount(-5) == 0 && once->FrameCount(0.3) == 2, "frames at 25 fps over 4 s: 101 once, 100 loop and ping-pong; 0 frames for fps 0 or below; 0.3 fps gives round(1.2) + 1 = 2");
  // Refusals.
  d8test::Check(!SliderAnimation::Make(0, 10, 0, AnimationMode::Once, SliderKind::Float) && !SliderAnimation::Make(0, 10, -1, AnimationMode::Once, SliderKind::Float) && !SliderAnimation::Make(0, 10, std::nan(""), AnimationMode::Once, SliderKind::Float) && !SliderAnimation::Make(10, 0, 4, AnimationMode::Once, SliderKind::Float) && !SliderAnimation::Make(0, INFINITY, 4, AnimationMode::Once, SliderKind::Float) && !SliderAnimation::Make(4, 4, 4, AnimationMode::Once, SliderKind::Odd) && SliderAnimation::Make(3, 3, 4, AnimationMode::Once, SliderKind::Float), "refused: a duration of 0, a negative or NaN one, an inverted or infinite range, odd numbers in 4..4; a one-value range 3..3 is fine");
}

}  // namespace
