// SQ23 ux squad: the float and even modes of the number slider (ux_slider.h).
//   D8-GH-CENSUS-0096 float mode, D8-GH-CENSUS-0097 even mode.
//
// Oracle: the plain definition of each mode, written out here without any code of the slider.
//   Float: the slider returns the number it is given, unchanged, held to the ends of its range.
//   Even:  the even number (an integer multiple of 2) nearest to the number; an odd whole number is exactly halfway between two even ones and goes to
//          the one farther from zero; the result is held to the even numbers inside the range.
// The even-mode sweeps compare against a brute force that scans every even number from -400 to 400 and keeps the nearest (written in this file).
#include <cmath>
#include <limits>
#include <optional>
#include <string>

#include "dino8/kernel/ux_slider.h"
#include "test_registry.h"

namespace {

using namespace dino8::kernel::ux;

bool Is(std::optional<double> v, double want) { return v.has_value() && *v == want; }

// Nearest even number to v by scanning; on a tie the one with the larger absolute value.
double BruteEven(double v) {
  double best = 0, bestd = 1e300;
  for (int k = -200; k <= 200; ++k) {
    const double c = 2.0 * k;
    const double d = std::fabs(c - v);
    if (d < bestd || (d == bestd && std::fabs(c) > std::fabs(best))) { best = c; bestd = d; }
  }
  return best;
}

// Largest even number <= max and smallest even number >= min by scanning (the allowed ends of a range).
double BruteTopEven(double max) {
  double best = -1e300;
  for (int k = -300; k <= 300; ++k) if (2.0 * k <= max) best = 2.0 * k;
  return best;
}

}  // namespace

// D8-GH-CENSUS-0096: the slider's floating point mode returns decimals.
D8_EXTRA_TEST(Sq23UxSliderFloatMode) {
  const SliderKind F = SliderKind::Float;
  // The number comes back as given, fractions and all (binary-exact and ordinary decimals alike: the same double goes in and comes out).
  d8test::Check(Is(SnapSliderValue(0.1, F, -10, 10), 0.1) && Is(SnapSliderValue(-2.75, F, -10, 10), -2.75) && Is(SnapSliderValue(3.999999, F, -10, 10), 3.999999) && Is(SnapSliderValue(1e-9, F, -10, 10), 1e-9) && Is(SnapSliderValue(0.0, F, -10, 10), 0.0), "float mode: 0.1, -2.75, 3.999999 and 1e-9 come back unchanged, 0 stays 0");
  // Not rounded to a whole number or an even one: 2.5 stays 2.5 (a halfway value is not moved away from zero) and -2.5 stays.
  d8test::Check(Is(SnapSliderValue(2.5, F, -10, 10), 2.5) && Is(SnapSliderValue(-2.5, F, -10, 10), -2.5) && Is(SnapSliderValue(3.2, F, -10, 10), 3.2) && Is(SnapSliderValue(7.0, F, -10, 10), 7.0), "float mode: 2.5, -2.5, 3.2 and 7 are not rounded");
  // A sweep of 401 values from -25 to 25 in steps of 1/8 (exact in binary): every one comes back as itself.
  bool same = true;
  for (int i = -200; i <= 200; ++i) {
    const double v = i / 8.0;
    const auto r = SnapSliderValue(v, F, -100, 100);
    if (!r || *r != v) same = false;
  }
  d8test::Check(same, "float mode: 401 values from -25 to 25 in steps of 0.125 all come back as themselves");
  // Held to the ends of the range: above the maximum gives the maximum, below the minimum gives the minimum, the ends themselves are allowed.
  d8test::Check(Is(SnapSliderValue(12.5, F, 0, 10), 10) && Is(SnapSliderValue(-0.01, F, 0, 10), 0) && Is(SnapSliderValue(10.0, F, 0, 10), 10) && Is(SnapSliderValue(0.0, F, 0, 10), 0) && Is(SnapSliderValue(9.99, F, 0, 10), 9.99) && Is(SnapSliderValue(0.01, F, 0, 10), 0.01), "float mode: 12.5 in 0..10 gives 10, -0.01 gives 0; 10 and 0 stay; 9.99 and 0.01 stay");
  // Fractional range ends are the limits (no rounding of the ends to whole or even numbers).
  d8test::Check(Is(SnapSliderValue(4.0, F, 0.5, 2.25), 2.25) && Is(SnapSliderValue(0.0, F, 0.5, 2.25), 0.5) && Is(SnapSliderValue(1.3, F, 0.5, 2.25), 1.3) && Is(SnapSliderValue(3, F, 4.2, 4.8), 4.2) && Is(SnapSliderValue(4.5, F, 4.2, 4.8), 4.5), "float mode: the range 0.5 .. 2.25 holds 4 to 2.25 and 0 to 0.5; 4.2 .. 4.8 (no whole number inside) is a fine range");
  // A range of one number, and a negative range.
  d8test::Check(Is(SnapSliderValue(7.7, F, 3.5, 3.5), 3.5) && Is(SnapSliderValue(-1.5, F, -3.5, -2.5), -2.5) && Is(SnapSliderValue(-9, F, -3.5, -2.5), -3.5), "float mode: the one-number range 3.5 .. 3.5 gives 3.5; in -3.5 .. -2.5 the value -1.5 gives -2.5 and -9 gives -3.5");
  // The size limit: 1e15 itself is allowed, a larger size is refused, and so are NaN and infinity and every bad range.
  d8test::Check(Is(SnapSliderValue(1e15, F, -2e15, 2e15), 1e15) && Is(SnapSliderValue(-1e15, F, -2e15, 2e15), -1e15) && !SnapSliderValue(1.0000001e15, F, -2e15, 2e15) && !SnapSliderValue(-1.0000001e15, F, -2e15, 2e15), "float mode: 1e15 and -1e15 are accepted, 1.0000001e15 and its negative are refused");
  const double nan = std::numeric_limits<double>::quiet_NaN(), inf = std::numeric_limits<double>::infinity();
  d8test::Check(!SnapSliderValue(nan, F, 0, 10) && !SnapSliderValue(inf, F, 0, 10) && !SnapSliderValue(-inf, F, 0, 10) && !SnapSliderValue(5, F, 10, 0) && !SnapSliderValue(5, F, 0, inf) && !SnapSliderValue(5, F, -inf, 10) && !SnapSliderValue(5, F, nan, 10) && !SnapSliderValue(5, F, 0, nan), "float mode: NaN, infinities, an inverted range and a range with an infinite or NaN end are refused");
  // Negative controls: the other modes do round the same input.
  d8test::Check(Is(SnapSliderValue(2.6, SliderKind::Integer, -10, 10), 3) && Is(SnapSliderValue(2.6, SliderKind::Even, -10, 10), 2) && Is(SnapSliderValue(2.6, SliderKind::Odd, -10, 10), 3) && Is(SnapSliderValue(2.6, F, -10, 10), 2.6), "control: 2.6 becomes 3, 2 and 3 in integer, even and odd mode but stays 2.6 in float mode");
  // More controls: the other modes round halves away from zero and to the nearer number, and hold to their own lattice inside the range; float does none of it.
  d8test::Check(Is(SnapSliderValue(2.5, SliderKind::Integer, -10, 10), 3) && Is(SnapSliderValue(-2.5, SliderKind::Integer, -10, 10), -3) && Is(SnapSliderValue(2.4, SliderKind::Integer, -10, 10), 2) && Is(SnapSliderValue(-2.4, SliderKind::Integer, -10, 10), -2) && Is(SnapSliderValue(0.0, SliderKind::Even, 1, 9), 2) && Is(SnapSliderValue(0.0, SliderKind::Odd, 1, 9), 1) && Is(SnapSliderValue(0.0, SliderKind::Odd, -10, 10), 1) && Is(SnapSliderValue(2.5, F, -10, 10), 2.5) && Is(SnapSliderValue(-2.4, F, -10, 10), -2.4) && Is(SnapSliderValue(0.0, F, 1, 9), 1), "control: 2.5 and -2.5 go to 3 and -3, 2.4 and -2.4 to 2 and -2 in integer mode; in even mode 0 in 1..9 gives 2, in odd mode 1 (and 0 in -10..10 gives 1, the larger of the two odd neighbours); float mode keeps 2.5 and -2.4 and holds 0 to 1 in 1..9");
  // Steps: a float slider steps by the given step (it is not a whole or even step), the value is not rounded first, and it stops at the ends.
  d8test::Check(Is(StepSliderValue(3.5, F, 2, 0.25, 0, 10), 4.0) && Is(StepSliderValue(3.5, F, -2, 0.25, 0, 10), 3.0) && Is(StepSliderValue(3.5, F, 0, 0.25, 0, 10), 3.5) && Is(StepSliderValue(3.5, F, 1, 2.0, 0, 10), 5.5) && Is(StepSliderValue(9.5, F, 4, 0.25, 0, 10), 10) && Is(StepSliderValue(0.5, F, -4, 0.25, 0, 10), 0), "float steps: 3.5 + 2 x 0.25 = 4, 3.5 - 2 x 0.25 = 3, 3.5 + 0 stays, 3.5 + 2 = 5.5; 9.5 + 4 x 0.25 stops at 10, 0.5 - 4 x 0.25 stops at 0");
  // Ten steps of 0.1 reach 1 (to within floating point noise: the float slider does not hold exact decimals).
  double v = 0;
  for (int i = 0; i < 10; ++i) v = *StepSliderValue(v, F, 1, 0.1, 0, 10);
  const auto ten = StepSliderValue(0, F, 10, 0.1, 0, 10);
  d8test::Check(std::fabs(v - 1.0) < 1e-12 && ten && std::fabs(*ten - 1.0) < 1e-12, "float steps: ten steps of 0.1 (one at a time, or ten at once) reach 1 within 1e-12");
  // A step that is not above zero, or not a number, is refused (even for zero steps); a bad current value or range is refused too.
  d8test::Check(!StepSliderValue(3.5, F, 2, 0.0, 0, 10) && !StepSliderValue(3.5, F, 0, -0.25, 0, 10) && !StepSliderValue(3.5, F, 2, nan, 0, 10) && !StepSliderValue(nan, F, 1, 0.25, 0, 10) && !StepSliderValue(3.5, F, 1, 0.25, 10, 0), "float steps: a step of 0, a negative step and a NaN step are refused; so are a NaN start value and an inverted range");
  // The mode name.
  SliderKind k = SliderKind::Even;
  d8test::Check(ParseSliderKind("float", k) && k == SliderKind::Float && ParseSliderKind("  FLOAT\t", k) && k == SliderKind::Float && std::string(SliderKindName(SliderKind::Float)) == "float", "the mode is named float, read in any letter case with blanks around");
  k = SliderKind::Odd;
  d8test::Check(!ParseSliderKind("floating", k) && !ParseSliderKind("", k) && !ParseSliderKind("flo at", k) && !ParseSliderKind("decimal", k) && k == SliderKind::Odd, "unknown names (floating, decimal, empty) are refused and leave the mode as it was");
}

// D8-GH-CENSUS-0097: the slider's even mode returns only even numbers.
D8_EXTRA_TEST(Sq23UxSliderEvenMode) {
  const SliderKind E = SliderKind::Even;
  // Nearest even number: 2.9 -> 2 (0.9 away, 4 is 1.1 away), 3.1 -> 4, 4.4 -> 4, 4.6 -> 4, 5.1 -> 6, and the mirror images.
  d8test::Check(Is(SnapSliderValue(2.9, E, -100, 100), 2) && Is(SnapSliderValue(3.1, E, -100, 100), 4) && Is(SnapSliderValue(4.4, E, -100, 100), 4) && Is(SnapSliderValue(4.6, E, -100, 100), 4) && Is(SnapSliderValue(5.1, E, -100, 100), 6) && Is(SnapSliderValue(-2.9, E, -100, 100), -2) && Is(SnapSliderValue(-3.1, E, -100, 100), -4) && Is(SnapSliderValue(-5.1, E, -100, 100), -6), "even mode: 2.9 -> 2, 3.1 -> 4, 4.4 -> 4, 4.6 -> 4, 5.1 -> 6, -2.9 -> -2, -3.1 -> -4, -5.1 -> -6");
  // Even numbers stay; zero stays zero; a fraction near zero goes to zero.
  d8test::Check(Is(SnapSliderValue(0, E, -100, 100), 0) && Is(SnapSliderValue(2, E, -100, 100), 2) && Is(SnapSliderValue(-8, E, -100, 100), -8) && Is(SnapSliderValue(100, E, -100, 100), 100) && Is(SnapSliderValue(0.9, E, -100, 100), 0) && Is(SnapSliderValue(-0.9, E, -100, 100), 0) && Is(SnapSliderValue(1.0000001, E, -100, 100), 2) && Is(SnapSliderValue(-1.0000001, E, -100, 100), -2), "even mode: 0, 2, -8 and 100 stay; 0.9 and -0.9 go to 0; just above 1 goes to 2, just below -1 to -2");
  // The odd whole numbers are halfway between two even ones and go away from zero: 1 -> 2, 3 -> 4, 5 -> 6, -1 -> -2, -3 -> -4, -5 -> -6.
  d8test::Check(Is(SnapSliderValue(1, E, -100, 100), 2) && Is(SnapSliderValue(3, E, -100, 100), 4) && Is(SnapSliderValue(5, E, -100, 100), 6) && Is(SnapSliderValue(99, E, -100, 100), 100) && Is(SnapSliderValue(-1, E, -100, 100), -2) && Is(SnapSliderValue(-3, E, -100, 100), -4) && Is(SnapSliderValue(-5, E, -100, 100), -6) && Is(SnapSliderValue(-99, E, -100, 100), -100), "even mode: the halfway values 1, 3, 5, 99 go up to 2, 4, 6, 100 and -1, -3, -5, -99 go down to -2, -4, -6, -100 (away from zero)");
  // A sweep of 801 values from -50 to 50 in steps of 1/8 against the brute force; every result is even.
  bool sweep = true, all_even = true;
  for (int i = -400; i <= 400; ++i) {
    const double v = i / 8.0;
    const auto r = SnapSliderValue(v, E, -100, 100);
    if (!r || *r != BruteEven(v)) sweep = false;
    if (r && std::fmod(*r, 2.0) != 0.0) all_even = false;
  }
  d8test::Check(sweep && all_even, "even mode: 801 values from -50 to 50 give exactly the nearest even number found by brute force, and every result is even");
  // Range: the largest even number <= max and the smallest even number >= min.
  d8test::Check(Is(SnapSliderValue(11.7, E, 0, 10), 10) && Is(SnapSliderValue(-3, E, 0, 10), 0) && Is(SnapSliderValue(9.2, E, 0, 9.5), 8) && Is(SnapSliderValue(100, E, 0, 9), 8) && Is(SnapSliderValue(0, E, 1, 9), 2) && Is(SnapSliderValue(1.2, E, 1, 9), 2) && Is(SnapSliderValue(-100, E, -5, 5), -4) && Is(SnapSliderValue(100, E, -5, 5), 4), "even mode: in 0..10 the value 11.7 gives 10 and -3 gives 0; in 0..9.5 the value 9.2 gives 8; in 0..9 the value 100 gives 8; in 1..9 the values 0 and 1.2 give 2; in -5..5 the values -100 and 100 give -4 and 4");
  d8test::Check(Is(SnapSliderValue(3, E, 2, 2), 2) && Is(SnapSliderValue(2, E, 1.5, 2.5), 2) && Is(SnapSliderValue(7, E, 1.5, 2.5), 2) && Is(SnapSliderValue(-7, E, 1.5, 2.5), 2), "even mode: the one-even-number ranges 2 .. 2 and 1.5 .. 2.5 give 2");
  // A range that holds no even number is refused, as are NaN, infinity, an inverted range and a value beyond 1e15.
  const double nan = std::numeric_limits<double>::quiet_NaN(), inf = std::numeric_limits<double>::infinity();
  d8test::Check(!SnapSliderValue(3, E, 3, 3) && !SnapSliderValue(3, E, 2.2, 3.8) && !SnapSliderValue(1, E, 1, 1) && !SnapSliderValue(2.5, E, 2.1, 2.9) && !SnapSliderValue(nan, E, 0, 10) && !SnapSliderValue(inf, E, 0, 10) && !SnapSliderValue(5, E, 10, 0) && !SnapSliderValue(5, E, 0, inf), "even mode: the ranges 3..3, 2.2..3.8, 1..1 and 2.1..2.9 hold no even number; NaN, infinity, an inverted range and an infinite end are refused");
  d8test::Check(Is(SnapSliderValue(1e15, E, -2e15, 2e15), 1e15) && Is(SnapSliderValue(-1e15, E, -2e15, 2e15), -1e15) && !SnapSliderValue(1.0000002e15, E, -2e15, 2e15) && !SnapSliderValue(-1.0000002e15, E, -2e15, 2e15), "even mode: 1e15 and -1e15 (both even) are accepted, 1.0000002e15 and its negative are refused");
  // Negative controls: the same inputs in the other modes.
  d8test::Check(Is(SnapSliderValue(3, SliderKind::Odd, -100, 100), 3) && Is(SnapSliderValue(3, SliderKind::Integer, -100, 100), 3) && Is(SnapSliderValue(3, SliderKind::Float, -100, 100), 3) && Is(SnapSliderValue(3, E, -100, 100), 4) && Is(SnapSliderValue(4.4, SliderKind::Integer, -100, 100), 4) && Is(SnapSliderValue(2.9, SliderKind::Integer, -100, 100), 3) && Is(SnapSliderValue(2.9, E, -100, 100), 2), "control: 3 stays 3 in odd, integer and float mode but goes to 4 in even mode; 2.9 is 3 in integer mode and 2 in even mode");
  // The range ends from the brute force (the largest even number not above the maximum).
  bool tops = true;
  for (int i = -20; i <= 40; ++i) {
    const double max = i / 4.0;                  // -5 .. 10 in quarters
    const auto r = SnapSliderValue(1000, E, -50, max);
    if (!r || *r != BruteTopEven(max)) tops = false;
  }
  d8test::Check(tops, "even mode: a value far above the range gives the largest even number not above the maximum, for 61 maxima from -5 to 10");
  // Steps are 2: the value is first moved to an even number, then stepped; stops at the ends.
  d8test::Check(Is(StepSliderValue(4, E, 1, 0.5, 0, 10), 6) && Is(StepSliderValue(4, E, 3, 0.5, 0, 10), 10) && Is(StepSliderValue(4, E, -2, 0.5, 0, 10), 0) && Is(StepSliderValue(4, E, 20, 0.5, 0, 10), 10) && Is(StepSliderValue(4, E, -20, 0.5, 0, 10), 0) && Is(StepSliderValue(3, E, 1, 0.5, 0, 10), 6) && Is(StepSliderValue(2.9, E, 1, 0.5, 0, 10), 4) && Is(StepSliderValue(3.1, E, 0, 0.5, 0, 10), 4), "even steps: 4 + 1 -> 6, 4 + 3 -> 10, 4 - 2 -> 0, 4 + 20 stops at 10, 4 - 20 stops at 0; 3 is moved to 4 first so 3 + 1 -> 6; 2.9 + 1 -> 4; 3.1 + 0 -> 4");
  d8test::Check(Is(StepSliderValue(8, E, 1, 0.5, 0, 9), 8) && Is(StepSliderValue(0, E, -1, 0.5, 1, 9), 2) && !StepSliderValue(3, E, 1, 0.5, 3, 3) && !StepSliderValue(nan, E, 1, 0.5, 0, 10) && Is(StepSliderValue(4, E, 1, -7.0, 0, 10), 6), "even steps: in 0..9 the top is 8 so 8 + 1 stays 8; in 1..9 the value 0 is moved to 2 and stays there going down; the range 3..3 and a NaN start are refused; the float step is ignored");
  // The mode name.
  SliderKind k = SliderKind::Float;
  d8test::Check(ParseSliderKind("even", k) && k == SliderKind::Even && ParseSliderKind(" EVEN ", k) && k == SliderKind::Even && ParseSliderKind("Even\n", k) && k == SliderKind::Even && std::string(SliderKindName(SliderKind::Even)) == "even", "the mode is named even, read in any letter case with blanks around");
  k = SliderKind::Odd;
  d8test::Check(!ParseSliderKind("evens", k) && !ParseSliderKind("ev en", k) && !ParseSliderKind("", k) && k == SliderKind::Odd, "unknown names (evens, 'ev en', empty) are refused and leave the mode as it was");
}
