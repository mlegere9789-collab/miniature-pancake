// SQ13 outscape: second-angle tests for the node maths of dino8/kernel/render_math.h (the first tests are in
// render_row_node_math.cpp). Every expected value is written by hand from the closed form named in the comment of the row
// it belongs to, or comes from the Python standard library (colorsys for RGB <-> HSV, math for the elementary functions) run
// before the C++ was read; none is read back from the code under test. Inputs use a factor, base and second colour that
// differ from the first tests, so a swapped operand or a symmetric-at-0.5 slip changes the result.
#include <cmath>
#include <vector>

#include "dino8/kernel/render_math.h"
#include "test_registry.h"

namespace {

namespace rm = dino8::kernel::rendermath;
constexpr double kPi = 3.14159265358979323846;
bool Near(double a, double b, double tol = 1e-12) { return std::fabs(a - b) <= tol; }
bool NearRgb(const rm::Rgb& c, double r, double g, double b, double tol = 1e-12) { return Near(c.r, r, tol) && Near(c.g, g, tol) && Near(c.b, b, tol); }
bool NearVec(const rm::Vec3& v, double x, double y, double z, double tol = 1e-12) { return Near(v.x, x, tol) && Near(v.y, y, tol) && Near(v.z, z, tol); }
void Chk(bool ok, const char* what) { d8test::Check(ok, what); }

}  // namespace

// Mix at factor 0.25, base 0.8, second 0.4 (facm = 0.75). Hand values: Mix 0.6 + 0.1 = 0.7; Multiply 0.6 + 0.25 * 0.32 = 0.68;
// Screen 1 - (0.75 + 0.25 * 0.6) * 0.2 = 0.82; Overlay (bright base) 1 - (0.75 + 0.5 * 0.6) * 0.2 = 0.79; Overlay (dark base 0.2)
// 0.2 * (0.75 + 0.5 * 0.4) = 0.19; Add 0.9; Subtract 0.7; Difference 0.6 + 0.25 * 0.4 = 0.7; Divide 0.6 + 0.25 * 2 = 1.1;
// Darken min(0.8, 0.1) = 0.1; Lighten max(0.8, 0.1) = 0.8.
D8_EXTRA_TEST(Sq13OutscapeMixBlendAtAFactorOffCentre) {
  using B = rm::MixBlend;
  auto one = [](B m, double fac, double a, double b) { return rm::MixChannel(m, fac, a, b); };
  Chk(Near(one(B::Mix, 0.25, 0.8, 0.4), 0.7), "mix at 0.25: 0.7");
  Chk(Near(one(B::Multiply, 0.25, 0.8, 0.4), 0.68), "multiply at 0.25: 0.68");
  Chk(Near(one(B::Screen, 0.25, 0.8, 0.4), 0.82), "screen at 0.25: 0.82");
  Chk(Near(one(B::Overlay, 0.25, 0.8, 0.4), 0.79), "overlay bright base at 0.25: 0.79");
  Chk(Near(one(B::Overlay, 0.25, 0.2, 0.4), 0.19), "overlay dark base at 0.25: 0.19");
  Chk(Near(one(B::Add, 0.25, 0.8, 0.4), 0.9), "add at 0.25: 0.9");
  Chk(Near(one(B::Subtract, 0.25, 0.8, 0.4), 0.7), "subtract at 0.25: 0.7");
  Chk(Near(one(B::Difference, 0.25, 0.8, 0.4), 0.7), "difference at 0.25: 0.7");
  Chk(Near(one(B::Divide, 0.25, 0.8, 0.4), 1.1), "divide at 0.25: 1.1");
  Chk(Near(one(B::Darken, 0.25, 0.8, 0.4), 0.1), "darken at 0.25 takes the scaled second colour: 0.1");
  Chk(Near(one(B::Lighten, 0.25, 0.8, 0.4), 0.8), "lighten at 0.25 keeps the base: 0.8");
  Chk(Near(one(B::Difference, 0.5, 0.2, 0.9), 0.45) && Near(one(B::Difference, 1.0, 0.2, 0.9), 0.7), "difference uses the absolute value: base below the second colour gives 0.45 at 0.5 and 0.7 at factor 1");
  Chk(Near(one(B::Darken, 0.5, 0.05, 0.9), 0.05), "darken keeps a base darker than the scaled second colour (0.05 against 0.45)");
  Chk(Near(one(B::Lighten, 0.5, 0.05, 0.9), 0.45), "lighten takes the scaled second colour when it is brighter (0.45 against 0.05)");
  Chk(Near(one(B::Overlay, 0.5, 0.5, 0.4), 0.5 * (0.5 + 0.4)) && Near(one(B::Overlay, 0.5, 0.5, 0.4), 1.0 - (0.5 + 1.0 * 0.6) * 0.5), "overlay is continuous at base 0.5: both branches give 0.45");
  Chk(Near(one(B::Overlay, 1.0, 0.3, 0.8), 0.48) && Near(one(B::Overlay, 1.0, 0.7, 0.2), 1.0 - 1.6 * 0.3), "overlay at factor 1: 2ab for a dark base (0.48), 1 - 2(1-a)(1-b) for a bright one (0.52)");
  Chk(Near(one(B::Divide, 1.0, 0.6, 0.3), 2.0) && Near(one(B::Divide, 0.25, 0.6, 0.0), 0.6), "divide at factor 1: a / b = 2; by zero the base stays");
  // Whole colours: each channel is blended by itself.
  const rm::Rgb o = rm::MixColors(B::Multiply, 0.25, {0.8, 0.2, 1.0}, {0.4, 0.5, 0.0});
  Chk(NearRgb(o, 0.68, 0.15 + 0.25 * 0.1, 0.75), "multiply per channel: (0.68, 0.175, 0.75)");
  const rm::Rgb c = rm::MixColors(B::Subtract, 1.0, {0.2, 0.5, 1.5}, {0.6, 0.1, 0.2}, true);
  Chk(NearRgb(c, 0.0, 0.4, 1.0), "clamped subtract: (-0.4, 0.4, 1.3) -> (0, 0.4, 1)");
  const rm::Rgb u = rm::MixColors(B::Subtract, 1.0, {0.2, 0.5, 1.5}, {0.6, 0.1, 0.2});
  Chk(NearRgb(u, -0.4, 0.4, 1.3), "unclamped subtract keeps -0.4 and 1.3");
}

// colorsys values (python): (0.2,0.8,0.4) -> h 0.388889 s 0.75 v 0.8; (0.2,0.4,0.8) -> 0.611111; (0.8,0.2,0.4) -> 0.944444;
// (0.9,0.5,0.1) -> 0.083333, 0.888889, 0.9; grey 0.3 -> h 0, s 0, v 0.3; (0.1,0.7,0.7) -> 0.5, 0.857143, 0.7;
// (0.6,0.1,0.9) -> 0.770833, 0.888889, 0.9; hsv_to_rgb(h, 0.6, 0.8) for h = 0, 1/6, 1/3, 1/2, 2/3, 5/6 and 0.05, 0.2, 0.4, 0.55, 0.7, 0.9.
D8_EXTRA_TEST(Sq13OutscapeHsvConversionAllSectors) {
  Chk(NearRgb(rm::RgbToHsv({0.2, 0.8, 0.4}), 0.388888888889, 0.75, 0.8, 1e-9), "green is the largest channel: hue 0.3889");
  Chk(NearRgb(rm::RgbToHsv({0.2, 0.4, 0.8}), 0.611111111111, 0.75, 0.8, 1e-9), "blue is the largest channel: hue 0.6111");
  Chk(NearRgb(rm::RgbToHsv({0.8, 0.2, 0.4}), 0.944444444444, 0.75, 0.8, 1e-9), "red largest with blue above green: negative hue wraps to 0.9444");
  Chk(NearRgb(rm::RgbToHsv({0.9, 0.5, 0.1}), 0.083333333333, 0.888888888889, 0.9, 1e-9), "orange: hue 0.0833, saturation 0.8889");
  Chk(NearRgb(rm::RgbToHsv({0.3, 0.3, 0.3}), 0.0, 0.0, 0.3), "a grey has hue 0 and saturation 0");
  Chk(NearRgb(rm::RgbToHsv({0.0, 0.0, 0.0}), 0.0, 0.0, 0.0), "black is all zero");
  Chk(NearRgb(rm::RgbToHsv({0.1, 0.7, 0.7}), 0.5, 0.857142857143, 0.7, 1e-9), "green and blue tied: the green branch gives hue 0.5");
  Chk(NearRgb(rm::RgbToHsv({0.6, 0.1, 0.9}), 0.770833333333, 0.888888888889, 0.9, 1e-9), "blue largest, red above green: hue 0.7708");
  Chk(NearRgb(rm::RgbToHsv({1.0, 0.0, 0.5}), 0.916666666667, 1.0, 1.0, 1e-9), "rose: hue 0.9167");
  struct S { double h, r, g, b; };
  const S sectors[] = {{0.0, 0.8, 0.32, 0.32}, {1.0 / 6, 0.8, 0.8, 0.32}, {1.0 / 3, 0.32, 0.8, 0.32}, {0.5, 0.32, 0.8, 0.8}, {2.0 / 3, 0.32, 0.32, 0.8}, {5.0 / 6, 0.8, 0.32, 0.8},
                       {0.05, 0.8, 0.464, 0.32}, {0.2, 0.704, 0.8, 0.32}, {0.4, 0.32, 0.8, 0.512}, {0.55, 0.32, 0.656, 0.8}, {0.7, 0.416, 0.32, 0.8}, {0.9, 0.8, 0.32, 0.608}};
  for (const S& s : sectors) Chk(NearRgb(rm::HsvToRgb({s.h, 0.6, 0.8}), s.r, s.g, s.b, 1e-9), "hsv to rgb at s 0.6, v 0.8 in each of the six hue sectors");
  // a hue outside 0..1 wraps by whole turns: 1.05 is 0.05
  Chk(NearRgb(rm::HsvToRgb({1.05, 0.6, 0.8}), 0.8, 0.464, 0.32, 1e-9) && NearRgb(rm::HsvToRgb({-0.1, 0.6, 0.8}), 0.8, 0.32, 0.608, 1e-9), "a hue outside 0..1 wraps by whole turns");
  // A negative hue of -0.3 is 0.7 (colorsys: (0.416, 0.32, 0.8)); a hair below 0 is red (0.8, 0.32, 0.32), not the magenta of hue 5/6 + a sector.
  Chk(NearRgb(rm::HsvToRgb({-0.3, 0.6, 0.8}), 0.416, 0.32, 0.8, 1e-9), "a hue of -0.3 wraps to 0.7");
  Chk(NearRgb(rm::HsvToRgb({-1e-17, 0.6, 0.8}), 0.8, 0.32, 0.32, 1e-9), "a hue a hair below zero wraps to red, the start of sector 0");
  Chk(NearRgb(rm::HsvToRgb({1.0, 0.6, 0.8}), 0.8, 0.32, 0.32, 1e-9) && NearRgb(rm::HsvToRgb({6.0 / 6.0 + 1.0 / 3.0, 0.6, 0.8}), 0.32, 0.8, 0.32, 1e-9), "hue 1 is red again and hue 1 + 1/3 is green");
}

D8_EXTRA_TEST(Sq13OutscapeHueSaturationValueSaturationValueAndFactor) {
  // colorsys: (0.8,0.4,0.2) -> h 1/18, s 0.75, v 0.8. Saturation x2 clamps at 1 -> (0.8, 0.26667, 0); x0.5 -> (0.8, 0.6, 0.5);
  // value x1.5 -> (1.2, 0.6, 0.3); hue parameter 0.75 (a quarter turn forward) -> (0.3, 0.8, 0.2); hue 0.25 -> (0.7, 0.2, 0.8);
  // hue + 1/3 turn mixed at Fac 0.5 with the input -> (0.5, 0.6, 0.3).
  const rm::Rgb c{0.8, 0.4, 0.2};
  Chk(NearRgb(rm::HueSaturationValue(c, 0.5, 2.0, 1.0, 1.0), 0.8, 0.26666666666666666, 0.0, 1e-9), "saturation x2 is limited to 1");
  Chk(NearRgb(rm::HueSaturationValue(c, 0.5, 0.5, 1.0, 1.0), 0.8, 0.6, 0.5, 1e-9), "saturation x0.5");
  Chk(NearRgb(rm::HueSaturationValue(c, 0.5, 1.0, 1.5, 1.0), 1.2, 0.6, 0.3, 1e-9), "value x1.5 keeps values above 1");
  Chk(NearRgb(rm::HueSaturationValue(c, 0.75, 1.0, 1.0, 1.0), 0.3, 0.8, 0.2, 1e-9), "hue 0.75 turns forward a quarter turn");
  Chk(NearRgb(rm::HueSaturationValue(c, 0.25, 1.0, 1.0, 1.0), 0.7, 0.2, 0.8, 1e-9), "hue 0.25 turns back a quarter turn (wraps below 0)");
  Chk(NearRgb(rm::HueSaturationValue(c, 0.5 + 1.0 / 3.0, 1.0, 1.0, 0.5), 0.5, 0.6, 0.3, 1e-9), "Fac 0.5 mixes the result and the input half and half");
  Chk(NearRgb(rm::HueSaturationValue({0.2, 0.2, 0.2}, 0.9, 5.0, 1.0, 1.0), 0.2, 0.2, 0.2, 1e-12), "a grey stays grey whatever the hue and saturation");
  Chk(NearRgb(rm::HueSaturationValue({0.8, 0.4, 0.2}, 0.5, 1.0, -1.0, 1.0), 0.0, 0.0, 0.0, 1e-12), "a negative value floors every channel at 0");
}

D8_EXTRA_TEST(Sq13OutscapeMapRangeSteppedAndSmootherSteps) {
  using M = rm::MapRangeMode;
  // Stepped: f = floor(t (steps + 1)) / steps.  t = 0.3, 4 steps: floor(1.5) / 4 = 0.25 -> 12.5 on [10, 20].
  Chk(Near(rm::MapRange(0.3, 0, 1, 10, 20, M::Stepped, 4, false), 12.5), "stepped: 0.3 of [0,1] in 4 steps onto [10,20] is 12.5");
  // From [2, 6], 2 steps: v = 3 -> t = 0.25 -> floor(0.75) / 2 = 0; v = 5 -> t = 0.75 -> floor(2.25) / 2 = 1 -> 10.
  Chk(Near(rm::MapRange(3, 2, 6, 0, 10, M::Stepped, 2, false), 0.0) && Near(rm::MapRange(5, 2, 6, 0, 10, M::Stepped, 2, false), 10.0), "stepped over [2,6] in 2 steps: 3 -> 0 and 5 -> 10");
  // Smootherstep 6t^5 - 15t^4 + 10t^3: 0.5 -> 0.5, 0.75 -> 0.896484375.
  Chk(Near(rm::MapRange(0.5, 0, 1, 0, 1, M::SmootherStep, 4, false), 0.5) && Near(rm::MapRange(0.75, 0, 1, 0, 1, M::SmootherStep, 4, false), 0.896484375), "smootherstep: 0.5 -> 0.5, 0.75 -> 0.896484375");
  Chk(Near(rm::MapRange(-1.0, 0, 1, 5, 7, M::SmootherStep, 4, false), 5.0) && Near(rm::MapRange(3.0, 0, 1, 5, 7, M::SmoothStep, 4, false), 7.0), "smooth steps saturate below and above the source range");
  // Linear with offsets: 7 in [5, 9] onto [-1, 1] is 0; 8 -> 0.5; reversed source [9, 5]: 7 -> 0, 8 -> -0.5.
  Chk(Near(rm::MapRange(7, 5, 9, -1, 1, M::Linear, 4, false), 0.0) && Near(rm::MapRange(8, 5, 9, -1, 1, M::Linear, 4, false), 0.5), "linear onto an offset range");
  Chk(Near(rm::MapRange(8, 9, 5, -1, 1, M::Linear, 4, false), -0.5), "a reversed source range reverses the result");
  Chk(Near(rm::MapRange(12, 5, 9, -1, 1, M::Linear, 4, true), 1.0) && Near(rm::MapRange(12, 5, 9, -1, 1, M::Linear, 4, false), 2.5), "clamp limits to the target range; unclamped extrapolates to 2.5");
  Chk(Near(rm::MapRange(1.5, 0, 1, 5, 7, M::SmootherStep, 4, false), 7.0) && Near(rm::MapRange(3.0, 0, 1, 5, 7, M::SmootherStep, 4, false), 7.0) && Near(rm::MapRange(1.5, 0, 1, 5, 7, M::SmoothStep, 4, false), 7.0),
      "smooth and smoother step limit f to 1 above the source range (1.5 and 3 of [0,1] onto [5,7] give 7)");
  // an empty source range gives 0 whatever an earlier call left behind
  for (int i = 0; i < 4; ++i) {
    Chk(Near(rm::MapRange(5.0 + i, 0, 10, 100, 200, M::Linear, 4, false), 150.0 + 10.0 * i), "linear value just before the empty-range call");
    Chk(Near(rm::MapRange(5.0, 3, 3, 100, 200, M::Linear, 4, false), 0.0) && Near(rm::MapRange(9.0, 2, 2, -5, 5, M::Stepped, 3, false), 0.0), "an empty source range gives 0 unclamped, for linear and stepped");
  }
  Chk(Near(rm::MapRange(4, 3, 3, 7, 9, M::Linear, 4, true), 7.0), "an empty source range gives 0 on the target side (here the clamped 7 of [7, 9])");
  Chk(Near(rm::MapRange(2, 3, 3, -4, -2, M::SmoothStep, 4, true), -2.0), "an empty source range, clamped into [-4, -2], gives 0 limited to -2");
}

D8_EXTRA_TEST(Sq13OutscapeMathNodeSecondOperandsAndEdges) {
  using O = rm::MathOp;
  auto m = [](O op, double a, double b = 0, double c = 0) { return rm::MathNode(op, a, b, c); };
  Chk(Near(m(O::Subtract, 5, 2), 3) && Near(m(O::Divide, 9, 3), 3) && Near(m(O::Divide, 3, 9), 1.0 / 3.0), "subtract and divide are not commutative: 3, 3, 1/3");
  Chk(Near(m(O::MultiplyAdd, 1, 2, 3), 5) && Near(m(O::MultiplyAdd, 3, 0, 4), 4), "multiply add: 1 * 2 + 3 = 5 and 3 * 0 + 4 = 4");
  Chk(Near(m(O::Power, 3, 2), 9) && Near(m(O::Power, 2, 0.5), std::sqrt(2.0), 1e-12) && Near(m(O::Power, -2, 2), 4) && Near(m(O::Power, 0, 0), 1), "power: 3^2 = 9, 2^0.5, (-2)^2 = 4, 0^0 = 1");
  Chk(Near(m(O::Logarithm, 100, 10), 2, 1e-12) && Near(m(O::Logarithm, 8, 0), 0) && Near(m(O::Logarithm, 0, 2), 0) && Near(m(O::Logarithm, 2, -2), 0), "log: log10(100) = 2; a non-positive argument or base gives 0");
  Chk(Near(m(O::SquareRoot, 0), 0) && Near(m(O::InverseSquareRoot, 16), 0.25) && Near(m(O::InverseSquareRoot, 0), 0) && Near(m(O::InverseSquareRoot, -4), 0), "root edge cases");
  Chk(Near(m(O::Exponent, 0), 1) && Near(m(O::Exponent, -1), std::exp(-1.0)) && Near(m(O::Absolute, 0), 0), "exp(0) = 1, exp(-1), |0| = 0");
  Chk(Near(m(O::Minimum, 5, 3), 3) && Near(m(O::Maximum, 3, 5), 5) && Near(m(O::Maximum, 5, 3), 5) && Near(m(O::Minimum, 3, 5), 3), "min and max in both operand orders");
  Chk(Near(m(O::LessThan, 2, 2), 0) && Near(m(O::GreaterThan, 2, 2), 0), "less and greater than are strict");
  Chk(Near(m(O::Compare, 1, 1.000005, 0), 1) && Near(m(O::Compare, 1, 1.00005, 0), 0), "compare with epsilon 0 still allows 1e-5");
  Chk(Near(m(O::Compare, 1, 1.5, 0.5), 1) && Near(m(O::Compare, 1, 1.6, 0.5), 0) && Near(m(O::Compare, 1.5, 1, 0.5), 1), "compare: a difference equal to epsilon is equal, beyond is not, both orders");
  Chk(Near(m(O::Round, -0.5), 0) && Near(m(O::Round, 0.5), 1) && Near(m(O::Round, -1.5), -1) && Near(m(O::Round, 0.49), 0), "round is floor(a + 0.5)");
  Chk(Near(m(O::Floor, 2.9), 2) && Near(m(O::Ceil, 2.1), 3) && Near(m(O::Truncate, 2.7), 2) && Near(m(O::Truncate, -2.7), -2) && Near(m(O::Fraction, 2.75), 0.75), "floor, ceil, truncate, fraction of positive values");
  Chk(Near(m(O::Modulo, 7, 3), 1) && Near(m(O::Modulo, -7, -3), -1) && Near(m(O::Modulo, 7.5, 2), 1.5), "truncated modulo");
  Chk(Near(m(O::FlooredModulo, 7, 3), 1) && Near(m(O::FlooredModulo, -7, -3), -1) && Near(m(O::FlooredModulo, 7.5, 2), 1.5) && Near(m(O::FlooredModulo, -7.5, 2), 0.5), "floored modulo");
  Chk(Near(m(O::Wrap, 7, 5, 2), 4) && Near(m(O::Wrap, 2, 5, 2), 2) && Near(m(O::Wrap, 5, 5, 2), 2) && Near(m(O::Wrap, 3, 1, 1), 1), "wrap into [2, 5): 7 -> 4, 2 -> 2, 5 -> 2; an empty range gives its start");
  Chk(Near(m(O::Snap, -5.3, 2), -6) && Near(m(O::Snap, 6, 2), 6) && Near(m(O::Snap, 5.3, 2), 4), "snap rounds down to a multiple");
  Chk(Near(m(O::PingPong, 4.5, 3), 1.5) && Near(m(O::PingPong, -1.5, 3), 1.5) && Near(m(O::PingPong, 6, 3), 0) && Near(m(O::PingPong, 3, 3), 3) && Near(m(O::PingPong, 4, 0), 0), "ping-pong of scale 3: 4.5 -> 1.5, -1.5 -> 1.5, 6 -> 0, 3 -> 3; scale 0 gives 0");
  Chk(Near(m(O::Sine, 0), 0) && Near(m(O::Cosine, 0), 1) && Near(m(O::Tangent, 0), 0) && Near(m(O::Sine, kPi / 6), 0.5, 1e-12) && Near(m(O::Cosine, kPi / 3), 0.5, 1e-12), "trigonometry at 0, 30 and 60 degrees");
  Chk(Near(rm::MathNode(O::MultiplyAdd, 2, 3), 6) && Near(rm::MathNode(O::Divide, 5), 0) && Near(rm::MathNode(O::Add, 5), 5) && Near(rm::MathNode(O::Compare, 1.0, 1.5), 0) && Near(rm::MathNode(O::Compare, 1.0, 1.000001), 1),
      "omitted operands are 0: multiply-add 2 x 3 + 0, divide by an omitted 0 gives 0, add keeps a, compare uses the 1e-5 floor");
  Chk(Near(m(O::Arctan2, 1, 0), kPi / 2) && Near(m(O::Arctan2, 0, -1), kPi) && Near(m(O::Arctan2, 0, 1), 0), "arctan2(y, x): the first argument is y");
  Chk(Near(m(O::ToRadians, 90), kPi / 2) && Near(m(O::ToDegrees, kPi / 2), 90), "90 degrees and half pi");
}

D8_EXTRA_TEST(Sq13OutscapeVectorMathSecondOperands) {
  using O = rm::VecOp;
  Chk(NearVec(rm::VectorMath(O::Add, {1, -2, 3}, {-4, 5, -6}), -3, 3, -3) && NearVec(rm::VectorMath(O::Subtract, {4, 5, 6}, {1, 2, 3}), 3, 3, 3) && NearVec(rm::VectorMath(O::Subtract, {1, 2, 3}, {4, 5, 6}), -3, -3, -3), "add and subtract keep the operand order");
  Chk(NearVec(rm::VectorMath(O::Divide, {6, -8, 9}, {3, 2, -3}), 2, -4, -3), "component divide with negative components");
  Chk(NearVec(rm::VectorMath(O::Scale, {1, 2, 3}), 1, 2, 3), "the scale defaults to 1");
  Chk(NearVec(rm::VectorMath(O::Scale, {1, 2, 3}, {}, -2.0), -2, -4, -6) && NearVec(rm::VectorMath(O::Scale, {1, 2, 3}, {}, 0.0), 0, 0, 0), "scale by -2 and by 0");
  const double r = 1.0 / std::sqrt(2.0);
  Chk(NearVec(rm::VectorMath(O::Reflect, {1, 0, 0}, {1, 1, 0}), 0, -1, 0, 1e-12), "reflect (1,0,0) about the diagonal normal (1,1,0): (0,-1,0)");
  Chk(NearVec(rm::VectorMath(O::Reflect, {1, 2, 3}, {0, 0, 5}), 1, 2, -3, 1e-12), "reflect about +z flips z only");
  Chk(NearVec(rm::VectorMath(O::Project, {3, 4, 0}, {1, 1, 0}), 3.5, 3.5, 0) && NearVec(rm::VectorMath(O::Project, {3, 4, 0}, {0, 2, 0}), 0, 4, 0), "project (3,4,0) onto (1,1,0) gives (3.5,3.5,0), onto (0,2,0) gives (0,4,0)");
  Chk(NearVec(rm::VectorMath(O::Normalize, {1, 2, 2}), 1.0 / 3, 2.0 / 3, 2.0 / 3), "normalise (1,2,2) by its length 3");
  Chk(NearVec(rm::VectorMath(O::Modulo, {7.5, -7.5, 7.5}, {2, 2, -2}), 1.5, -1.5, 1.5), "modulo is truncated per component");
  Chk(NearVec(rm::VectorMath(O::Snap, {-5.3, 6.0, 0.1}, {2, 2, 0.25}), -6, 6, 0), "snap per component with negative and exact inputs");
  Chk(NearVec(rm::VectorMath(O::Fraction, {2.75, -0.25, -3}), 0.75, 0.75, 0) && NearVec(rm::VectorMath(O::Floor, {-0.5, 0.5, 3}), -1, 0, 3) && NearVec(rm::VectorMath(O::Ceil, {-0.5, 0.5, 3}), 0, 1, 3), "fraction, floor, ceil with mixed signs");
  Chk(NearVec(rm::VectorMath(O::Minimum, {5, 1, 3}, {2, 4, 3}), 2, 1, 3) && NearVec(rm::VectorMath(O::Maximum, {5, 1, 3}, {2, 4, 3}), 5, 4, 3), "min and max with mixed ordering");
  Chk(NearVec(rm::VectorMath(O::Cross, {2, 3, 4}, {5, 6, 7}), -3, 6, -3) && NearVec(rm::VectorMath(O::Cross, {1, 2, 3}, {1, 2, 3}), 0, 0, 0), "cross of (2,3,4) and (5,6,7) = (-3,6,-3); a vector crossed with itself is zero");
  Chk(Near(rm::Length({0, 0, 0}), 0) && Near(rm::Dot({1, 0, 0}, {0, 1, 0}), 0) && Near(rm::Length({r, r, 0}), 1.0, 1e-12), "length and dot edge cases");
}

D8_EXTRA_TEST(Sq13OutscapeMappingZeroScaleAndNormals) {
  using T = rm::MappingType;
  // Texture and Normal divide by the scale; a zero scale component gives 0 for that component instead of infinity.
  Chk(NearVec(rm::MappingNode(T::Texture, {5, 6, 7}, {1, 2, 3}, {}, {0, 2, 4}), 0, 2, 1), "texture: (5,6,7) - (1,2,3) = (4,4,4), divided by scale (0,2,4) gives (0,2,1)");
  Chk(NearVec(rm::MappingNode(T::Normal, {1, 1, 0}, {}, {}, {0, 1, 1}), 0, 1, 0), "normal with a zero scale component drops that component");
  // Z 90 degrees takes +Y to -X, so the rotated normal (0,1,0) is (-1,0,0); the location never enters a normal.
  Chk(NearVec(rm::MappingNode(T::Normal, {0, 1, 0}, {9, 9, 9}, {0, 0, kPi / 2}, {1, 1, 1}), -1, 0, 0, 1e-12), "normal: rotated by Z 90 degrees, location ignored");
  Chk(NearVec(rm::MappingNode(T::Vector, {1, 2, 3}, {9, 9, 9}, {}, {2, 3, 4}), 2, 6, 12), "vector scales per component and ignores the location");
  Chk(NearVec(rm::MappingNode(T::Point, {1, 2, 3}, {10, 20, 30}, {}, {2, 3, 4}), 12, 26, 42), "point: scale then location");
  // Order of scale and rotation in Point: scale first. (1,0,0) with scale (2,1,1) and Z 90: (2,0,0) -> (0,2,0); rotating first would give (0,1,0) -> scaled (0,1,0).
  Chk(NearVec(rm::MappingNode(T::Point, {1, 0, 0}, {}, {0, 0, kPi / 2}, {2, 1, 1}), 0, 2, 0, 1e-12), "point: the scale is applied before the rotation");
  Chk(NearVec(rm::MappingNode(T::Texture, {0, 2, 0}, {}, {0, 0, kPi / 2}, {2, 1, 1}), 1, 0, 0, 1e-12), "texture undoes the rotation, then the scale");
  // Rotation order for the inverse: the Euler (X 30, Y 40, Z 50 degrees) point -> texture -> point round trip at other positions.
  const rm::Vec3 e{0.52359877559829887, 0.69813170079773183, 0.87266462599716477}, loc{-1, 0.5, 2}, scl{0.5, 3, 1.5};
  for (rm::Vec3 p : {rm::Vec3{1, 2, 3}, rm::Vec3{-2, 0, 0.5}}) {
    const rm::Vec3 w = rm::MappingNode(T::Point, p, loc, e, scl);
    const rm::Vec3 b = rm::MappingNode(T::Texture, w, loc, e, scl);
    Chk(NearVec(b, p.x, p.y, p.z, 1e-12), "point then texture returns the input for X 30, Y 40, Z 50 degrees");
  }
}

D8_EXTRA_TEST(Sq13OutscapeColorRampSeveralStopsAndGradientEdges) {
  using I = rm::RampInterp;
  const std::vector<rm::RampStop> r{{0.1, {1, 0, 0}}, {0.3, {0, 1, 0}}, {0.6, {0, 0, 1}}, {0.9, {1, 1, 1}}};
  Chk(NearRgb(rm::ColorRamp(r, I::Linear, 0.2), 0.5, 0.5, 0), "linear half way between the first two stops");
  Chk(NearRgb(rm::ColorRamp(r, I::Linear, 0.45), 0, 0.5, 0.5), "linear half way between the second and third stops");
  Chk(NearRgb(rm::ColorRamp(r, I::Linear, 0.75), 0.5, 0.5, 1.0), "linear half way between the third and fourth stops");
  Chk(NearRgb(rm::ColorRamp(r, I::Linear, 0.3), 0, 1, 0) && NearRgb(rm::ColorRamp(r, I::Linear, 0.6), 0, 0, 1), "linear on an inner stop returns that stop");
  Chk(NearRgb(rm::ColorRamp(r, I::Linear, 0.05), 1, 0, 0) && NearRgb(rm::ColorRamp(r, I::Linear, 0.1), 1, 0, 0) && NearRgb(rm::ColorRamp(r, I::Linear, 0.9), 1, 1, 1) && NearRgb(rm::ColorRamp(r, I::Linear, 5.0), 1, 1, 1), "outside the end stops and on them: the end colours");
  Chk(NearRgb(rm::ColorRamp(r, I::Constant, 0.2), 1, 0, 0) && NearRgb(rm::ColorRamp(r, I::Constant, 0.45), 0, 1, 0) && NearRgb(rm::ColorRamp(r, I::Constant, 0.75), 0, 0, 1) && NearRgb(rm::ColorRamp(r, I::Constant, 0.3), 0, 1, 0), "constant holds the colour of the stop at or below");
  Chk(NearRgb(rm::ColorRamp(r, I::Ease, 0.2), 0.5, 0.5, 0) && NearRgb(rm::ColorRamp(r, I::Ease, 0.15), 0.84375, 0.15625, 0), "ease: t = 0.5 gives 0.5 and t = 0.25 gives 0.15625 between the first two stops");
  Chk(NearRgb(rm::ColorRamp(r, I::Ease, 0.525), 0, 0.15625, 0.84375, 1e-12), "ease between the second and third stops at t = 0.75: 0.84375");
  // Gradient edge cases.
  using G = rm::GradientType;
  Chk(Near(rm::GradientTexture(G::Easing, {-1, 0, 0}), 0) && Near(rm::GradientTexture(G::Easing, {2, 0, 0}), 1) && Near(rm::GradientTexture(G::Easing, {0.5, 9, 9}), 0.5), "easing clamps its input to 0..1");
  Chk(Near(rm::GradientTexture(G::Quadratic, {2, 0, 0}), 1) && Near(rm::GradientTexture(G::Diagonal, {-1, 0, 0}), 0) && Near(rm::GradientTexture(G::Diagonal, {2, 2, 0}), 1), "quadratic and diagonal clamp to 1 and 0");
  Chk(Near(rm::GradientTexture(G::Spherical, {0, 0, 0}), 1) && Near(rm::GradientTexture(G::QuadraticSphere, {0, 0, 0}), 1) && Near(rm::GradientTexture(G::QuadraticSphere, {0, 0, 0.5}), 0.25), "spherical gradients are 1 at the centre; quadratic sphere at radius 0.5 is 0.25");
  Chk(Near(rm::GradientTexture(G::Radial, {0, 0.5, 3}), 0.75) && Near(rm::GradientTexture(G::Linear, {0.25, 9, 9}), 0.25), "radial ignores the radius and z");
}

// Fresnel node: an IOR at or below 1e-5 acts as 1e-5. At normal incidence R = ((eta - 1) / (eta + 1))^2: eta = 1e-5 gives
// 0.999960000799988 (python), and the floor 1e-2 would give 0.96079.
D8_EXTRA_TEST(Sq13OutscapeFresnelIorFloorAndSecondIndices) {
  Chk(Near(rm::FresnelNode(0.0, 1.0, false), 0.999960000799988, 1e-9) && Near(rm::FresnelNode(-3.0, 1.0, false), 0.999960000799988, 1e-9), "an IOR of 0 or below acts as 1e-5: reflectance 0.99996 at normal incidence (1e-9: g = eta^2 - 1 + c^2 cancels at this index)");
  Chk(Near(rm::FresnelNode(1e-5, 1.0, false), 0.999960000799988, 1e-9), "an IOR of exactly 1e-5 is taken as it is");
  // normal incidence is ((n - 1) / (n + 1))^2 for any index: 1.33 -> 0.0200593122, 2.4 -> 0.17 (= (1.4/3.4)^2 = 0.16955)
  Chk(Near(rm::FresnelNode(1.33, 1.0, false), 0.020059312199524768, 1e-12) && Near(rm::FresnelNode(2.4, 1.0, false), (1.4 / 3.4) * (1.4 / 3.4), 1e-12), "normal incidence on 1.33 and 2.4");
  Chk(Near(rm::FresnelNode(1.33, 1.0, true), 0.020059312199524768, 1e-12) && Near(rm::FresnelNode(0.5, 1.0, true), (0.5 / 1.5) * (0.5 / 1.5), 1e-12), "the back face turns IOR 0.5 into eta 2: normal incidence (1/3)^2 = 0.1111");
}

// sRGB transfer function at its knees (IEC 61966-2-1): the linear toe belongs to c <= 0.0031308 (linear to sRGB) and to
// c <= 0.04045 (sRGB to linear). The toe and the power segment differ by 2.85e-8 at 0.0031308, so the value pins the side:
// toe 12.92 * 0.0031308 = 0.040449936; just above the knee the power segment gives 0.04045117777859802 at 0.0031309 (python);
// sRGB 0.04046 gives linear 0.003131594552688991 (python); the toe at 0.04045 is 0.04045 / 12.92 = 0.0031308049535603713.
D8_EXTRA_TEST(Sq13OutscapeSrgbTransferKneesBelongToTheToe) {
  Chk(Near(rm::LinearToSrgb(0.0031308), 0.040449936, 1e-13), "linear 0.0031308 is on the toe: 12.92 x 0.0031308");
  Chk(Near(rm::LinearToSrgb(0.0031309), 0.04045117777859802, 1e-13), "linear 0.0031309 is on the power segment: 0.0404512");
  Chk(Near(rm::SrgbToLinear(0.04045), 0.0031308049535603713, 1e-15), "sRGB 0.04045 is on the toe: 0.04045 / 12.92");
  Chk(Near(rm::SrgbToLinear(0.04046), 0.003131594552688991, 1e-13), "sRGB 0.04046 is on the power segment: 0.0031316");
  // The colour versions apply the transfer to every channel: python 0.18 -> 0.46135612950044164, 0.0031308 -> 0.040449936, 1 -> 1;
  // sRGB (0.5, 0.2, 0.9) -> linear (0.21404114048223255, 0.033104766570885055, 0.7874122893956174).
  const rm::Rgb lin = rm::LinearToSrgb(rm::Rgb{0.18, 0.0031308, 1.0}), srg = rm::SrgbToLinear(rm::Rgb{0.5, 0.2, 0.9});
  Chk(Near(lin.r, 0.46135612950044164, 1e-12) && Near(lin.g, 0.040449936, 1e-13) && Near(lin.b, 1.0, 1e-12), "linear to sRGB on a colour acts on every channel");
  Chk(Near(srg.r, 0.21404114048223255, 1e-12) && Near(srg.g, 0.033104766570885055, 1e-12) && Near(srg.b, 0.7874122893956174, 1e-12), "sRGB to linear on a colour acts on every channel");
  Chk(Near(rm::SrgbToLinear(1.0), 1.0, 1e-12) && Near(rm::LinearToSrgb(1.0), 1.0, 1e-12) && Near(rm::LinearToSrgb(0.0), 0.0) && Near(rm::SrgbToLinear(0.0), 0.0), "the ends are fixed points");
}

// Invert with factor 1 on (0.3, 0.6, 0.9) -> (0.7, 0.4, 0.1) (a green of 0.5 would hide an uninverted channel); gamma above 1 is not clamped:
// (2, 3, 0.5)^2 = (4, 9, 0.25); gamma 3 of (1.5, 0.5, 2) = (3.375, 0.125, 8).
D8_EXTRA_TEST(Sq13OutscapeInvertAndGammaPerChannelValues) {
  Chk(NearRgb(rm::InvertColor({0.3, 0.6, 0.9}, 1.0), 0.7, 0.4, 0.1), "invert (0.3, 0.6, 0.9) -> (0.7, 0.4, 0.1)");
  Chk(NearRgb(rm::InvertColor({0.3, 0.6, 0.9}, 0.5), 0.5, 0.5, 0.5), "invert at factor 0.5 gives mid grey for 0.3 / 0.6 / 0.9 (the mean of c and 1 - c)");
  Chk(NearRgb(rm::InvertColor({1.5, -0.5, 0.0}, 1.0), -0.5, 1.5, 1.0), "values outside 0..1 invert without clamping: (-0.5, 1.5, 1)");
  Chk(NearRgb(rm::Gamma({2.0, 3.0, 0.5}, 2.0), 4.0, 9.0, 0.25), "gamma 2 of (2, 3, 0.5) = (4, 9, 0.25): values above 1 are not clamped");
  Chk(NearRgb(rm::Gamma({1.5, 0.5, 2.0}, 3.0), 3.375, 0.125, 8.0), "gamma 3 of (1.5, 0.5, 2) = (3.375, 0.125, 8)");
}
