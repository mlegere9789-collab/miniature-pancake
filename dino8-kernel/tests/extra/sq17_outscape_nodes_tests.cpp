// SQ17 outscape: shader node maths (dino8/kernel/render_nodes_sq17.h). Every expected value is worked by hand in the comments: clamp limits, the HSV and HSL
// conversions of primary colours, rotations by quarter turns and by the 120 degree turn about (1,1,1), unit normals of 3-4-5 vectors, linear blends, and the
// white-furnace integral of a Lambert surface (a surface of albedo C under a uniform sky of radiance 1 has radiance C).
//
// Rows: D8-BLENDER-SHDNODE-0023 (Clamp), -0025 (Combine XYZ), -0070 (Separate XYZ), -0024 (Combine Color), -0069 (Separate Color), -0097 (Vector Rotate),
// -0027 (Displacement), -0053 (Normal), -0051 (Mix Shader), -0001 (Add Shader), -0009 (Diffuse BSDF), -0029 (Emission), -0020 (Transparent BSDF).
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/render_nodes_sq17.h"
#include "test_registry.h"

namespace {

namespace rm = dino8::kernel::rendermath;
constexpr double kPi = 3.14159265358979323846;

bool Near(double a, double b, double tol = 1e-12) { return std::fabs(a - b) <= tol; }
bool NearRgb(const rm::Rgb& c, double r, double g, double b, double tol = 1e-12) { return Near(c.r, r, tol) && Near(c.g, g, tol) && Near(c.b, b, tol); }
bool NearVec(const rm::Vec3& v, double x, double y, double z, double tol = 1e-12) { return Near(v.x, x, tol) && Near(v.y, y, tol) && Near(v.z, z, tol); }
void Chk(bool ok, const std::string& what) { d8test::Check(ok, what.c_str()); }

}  // namespace

// Clauses: Min Max gives min(max(v, lo), hi): inside unchanged (limits included), below lo -> lo, above hi -> hi; with the limits the wrong way round
// (lo 3, hi 1) every value gives hi; Range puts the limits in order first, so lo 3, hi 1 clamps to [1, 3].
D8_EXTRA_TEST(Sq17OutscapeNodeClampLimitsAValue) {
  using M = rm::ClampMode;
  Chk(Near(rm::ClampNode(M::MinMax, 1.5, 0.0, 3.0), 1.5), "Min Max: 1.5 inside [0, 3] is unchanged");
  Chk(Near(rm::ClampNode(M::MinMax, 5.0, 0.0, 3.0), 3.0), "Min Max: 5 above the upper limit gives 3");
  Chk(Near(rm::ClampNode(M::MinMax, -2.0, 0.0, 3.0), 0.0), "Min Max: -2 below the lower limit gives 0");
  Chk(Near(rm::ClampNode(M::MinMax, 0.0, 0.0, 3.0), 0.0) && Near(rm::ClampNode(M::MinMax, 3.0, 0.0, 3.0), 3.0), "Min Max: the limits themselves pass");
  Chk(Near(rm::ClampNode(M::MinMax, 2.0, 3.0, 1.0), 1.0), "Min Max with lo 3 and hi 1: 2 gives the upper limit 1");
  Chk(Near(rm::ClampNode(M::MinMax, 0.0, 3.0, 1.0), 1.0), "Min Max with lo 3 and hi 1: 0 gives 1 too");
  Chk(Near(rm::ClampNode(M::Range, 2.0, 3.0, 1.0), 2.0), "Range with lo 3 and hi 1: 2 lies in [1, 3] and is unchanged");
  Chk(Near(rm::ClampNode(M::Range, 5.0, 3.0, 1.0), 3.0), "Range with lo 3 and hi 1: 5 gives 3");
  Chk(Near(rm::ClampNode(M::Range, -1.0, 3.0, 1.0), 1.0), "Range with lo 3 and hi 1: -1 gives 1");
  Chk(Near(rm::ClampNode(M::Range, 5.0, 0.0, 3.0), 3.0) && Near(rm::ClampNode(M::Range, -5.0, 0.0, 3.0), 0.0), "Range with ordered limits behaves like Min Max");
  Chk(Near(rm::ClampNode(M::MinMax, -0.5, -1.0, -0.25), -0.5) && Near(rm::ClampNode(M::MinMax, 4.0, -1.0, -0.25), -0.25), "negative limits work");
  Chk(!Near(rm::ClampNode(M::MinMax, 2.0, 3.0, 1.0), rm::ClampNode(M::Range, 2.0, 3.0, 1.0)), "the two modes differ for inverted limits");
}

// Clauses: Combine XYZ builds the vector (x, y, z) with each input on its own axis; Separate XYZ returns the three components in that order; the two undo each other.
D8_EXTRA_TEST(Sq17OutscapeNodeCombineXyzBuildsAVector) {
  Chk(NearVec(rm::CombineXyz(1.0, 2.0, 3.0), 1.0, 2.0, 3.0), "Combine XYZ (1, 2, 3) is the vector (1, 2, 3)");
  Chk(NearVec(rm::CombineXyz(-0.5, 0.0, 1e6), -0.5, 0.0, 1e6), "negative, zero and large components are kept");
  Chk(NearVec(rm::CombineXyz(1.0, 0.0, 0.0), 1.0, 0.0, 0.0) && NearVec(rm::CombineXyz(0.0, 1.0, 0.0), 0.0, 1.0, 0.0) && NearVec(rm::CombineXyz(0.0, 0.0, 1.0), 0.0, 0.0, 1.0),
      "each input drives only its own axis");
}
D8_EXTRA_TEST(Sq17OutscapeNodeSeparateXyzSplitsAVector) {
  double x = 0, y = 0, z = 0;
  rm::SeparateXyz({4.0, -5.0, 6.5}, &x, &y, &z);
  Chk(Near(x, 4.0) && Near(y, -5.0) && Near(z, 6.5), "Separate XYZ of (4, -5, 6.5) gives 4, -5, 6.5 in that order");
  rm::SeparateXyz({0.0, 7.0, 0.0}, &x, &y, &z);
  Chk(Near(x, 0.0) && Near(y, 7.0) && Near(z, 0.0), "(0, 7, 0) gives x 0, y 7, z 0");
  double a, b, c;
  rm::SeparateXyz(rm::CombineXyz(1.25, -2.5, 3.75), &a, &b, &c);
  Chk(Near(a, 1.25) && Near(b, -2.5) && Near(c, 3.75), "Separate undoes Combine");
}

// Separate Color clauses: RGB is the identity; HSV gives (hue as a fraction of a turn, chroma / max, max); HSL gives (hue, chroma / (1 - |2 L - 1|), (max + min) / 2);
// greys have hue 0 and saturation 0. Hand values: red (0, 1, 1) / (0, 1, 0.5); green hue 1/3; blue hue 2/3; yellow hue 1/6; (0.5, 0.25, 0.75) has the blue
// maximum: hue (4 + (0.5 - 0.25) / 0.5) / 6 = 0.75, HSV saturation 0.5 / 0.75 = 2/3, value 0.75, HSL lightness 0.5, saturation 0.5 / (1 - 0) = 0.5.
D8_EXTRA_TEST(Sq17OutscapeNodeSeparateColorGivesRgbHsvAndHsl) {
  using CM = rm::ColorModel;
  Chk(NearRgb(rm::SeparateColor(CM::Rgb, {0.2, 0.4, 0.6}), 0.2, 0.4, 0.6), "RGB separates to itself");
  Chk(NearRgb(rm::SeparateColor(CM::Hsv, {1, 0, 0}), 0.0, 1.0, 1.0), "HSV of red is (0, 1, 1)");
  Chk(NearRgb(rm::SeparateColor(CM::Hsv, {0, 1, 0}), 1.0 / 3.0, 1.0, 1.0), "HSV of green has hue 1/3");
  Chk(NearRgb(rm::SeparateColor(CM::Hsv, {0, 0, 1}), 2.0 / 3.0, 1.0, 1.0), "HSV of blue has hue 2/3");
  Chk(NearRgb(rm::SeparateColor(CM::Hsv, {1, 1, 0}), 1.0 / 6.0, 1.0, 1.0), "HSV of yellow has hue 1/6");
  Chk(NearRgb(rm::SeparateColor(CM::Hsv, {0.5, 0.25, 0.75}), 0.75, 2.0 / 3.0, 0.75), "HSV of (0.5, 0.25, 0.75) is (0.75, 2/3, 0.75)");
  Chk(NearRgb(rm::SeparateColor(CM::Hsv, {0.4, 0.4, 0.4}), 0.0, 0.0, 0.4), "HSV of a grey has hue 0, saturation 0, value 0.4");
  Chk(NearRgb(rm::SeparateColor(CM::Hsv, {0, 0, 0}), 0.0, 0.0, 0.0), "HSV of black is all 0");
  Chk(NearRgb(rm::SeparateColor(CM::Hsv, {1.0, 0.0, 0.5}), 11.0 / 12.0, 1.0, 1.0), "HSV of (1, 0, 0.5): negative hue part wraps to 11/12");
  Chk(NearRgb(rm::SeparateColor(CM::Hsl, {1, 0, 0}), 0.0, 1.0, 0.5), "HSL of red is (0, 1, 0.5)");
  Chk(NearRgb(rm::SeparateColor(CM::Hsl, {1.0, 0.0, 0.5}), 11.0 / 12.0, 1.0, 0.5), "HSL of (1, 0, 0.5): the negative hue part wraps to 11/12");
  Chk(NearRgb(rm::SeparateColor(CM::Hsl, {0.5, 0.25, 0.75}), 0.75, 0.5, 0.5), "HSL of (0.5, 0.25, 0.75) is (0.75, 0.5, 0.5)");
  // chroma 0.5 (not 1): the hue is (g - b) / d / 6 for a red maximum and (2 + (b - r) / d) / 6 for a green maximum; lightness 0.5, saturation 0.5 / (1 - 0) = 0.5
  Chk(NearRgb(rm::SeparateColor(CM::Hsl, {0.75, 0.5, 0.25}), 1.0 / 12.0, 0.5, 0.5), "HSL of (0.75, 0.5, 0.25) is (1/12, 0.5, 0.5)");
  Chk(NearRgb(rm::SeparateColor(CM::Hsl, {0.25, 0.75, 0.5}), 5.0 / 12.0, 0.5, 0.5), "HSL of (0.25, 0.75, 0.5) is (5/12, 0.5, 0.5)");
  Chk(NearRgb(rm::SeparateColor(CM::Hsl, {0.5, 0.25, 0.75}), 0.75, 0.5, 0.5), "HSL of (0.5, 0.25, 0.75) is (0.75, 0.5, 0.5) again, a blue maximum with chroma 0.5");
  Chk(NearRgb(rm::SeparateColor(CM::Hsl, {0.4, 0.4, 0.4}), 0.0, 0.0, 0.4), "HSL of a grey is (0, 0, 0.4)");
  Chk(NearRgb(rm::SeparateColor(CM::Hsl, {1, 1, 1}), 0.0, 0.0, 1.0), "HSL of white is (0, 0, 1)");
  Chk(NearRgb(rm::SeparateColor(CM::Hsl, {0.8, 0.6, 0.6}), 0.0, 1.0 / 3.0, 0.7), "HSL of (0.8, 0.6, 0.6) is (0, 1/3, 0.7)");
  Chk(NearRgb(rm::SeparateColor(CM::Hsl, {0.0, 0.5, 0.0}), 1.0 / 3.0, 1.0, 0.25), "HSL of (0, 0.5, 0) is (1/3, 1, 0.25)");
}

// Combine Color clauses: RGB passes the three numbers; HSV and HSL build the colour whose Separate gives them back; the hue wraps (1.25 is 0.25, -0.25 is
// 0.75). Hand values: HSV (0.5, 1, 1) is cyan (0, 1, 1); HSV hue 0.25 at full saturation and value is (0.5, 1, 0); HSV hue 0.75 is (0.5, 0, 1); HSL (0, 1, 0.5) red;
// HSL (1/3, 1, 0.5) green; HSL (0, 1, 0.25) is (0.5, 0, 0); HSL (0.5, 0.5, 0.5) is (0.25, 0.75, 0.75); lightness 1 is white for every hue and saturation.
D8_EXTRA_TEST(Sq17OutscapeNodeCombineColorBuildsRgbHsvAndHsl) {
  using CM = rm::ColorModel;
  Chk(NearRgb(rm::CombineColor(CM::Rgb, 0.1, 0.2, 0.3), 0.1, 0.2, 0.3), "RGB passes its inputs through");
  Chk(NearRgb(rm::CombineColor(CM::Hsv, 0.5, 1.0, 1.0), 0.0, 1.0, 1.0), "HSV (0.5, 1, 1) is cyan");
  Chk(NearRgb(rm::CombineColor(CM::Hsv, 0.25, 1.0, 1.0), 0.5, 1.0, 0.0), "HSV hue 0.25 is (0.5, 1, 0)");
  Chk(NearRgb(rm::CombineColor(CM::Hsv, 0.75, 1.0, 1.0), 0.5, 0.0, 1.0), "HSV hue 0.75 is (0.5, 0, 1)");
  Chk(NearRgb(rm::CombineColor(CM::Hsv, 1.25, 1.0, 1.0), 0.5, 1.0, 0.0), "HSV hue 1.25 wraps to 0.25");
  Chk(NearRgb(rm::CombineColor(CM::Hsv, -0.25, 1.0, 1.0), 0.5, 0.0, 1.0), "HSV hue -0.25 wraps to 0.75");
  Chk(NearRgb(rm::CombineColor(CM::Hsv, 0.3, 0.0, 0.6), 0.6, 0.6, 0.6), "HSV with saturation 0 is a grey of the value");
  Chk(NearRgb(rm::CombineColor(CM::Hsv, 0.0, 0.5, 0.8), 0.8, 0.4, 0.4), "HSV (0, 0.5, 0.8) is (0.8, 0.4, 0.4)");
  Chk(NearRgb(rm::CombineColor(CM::Hsl, 0.0, 1.0, 0.5), 1.0, 0.0, 0.0), "HSL (0, 1, 0.5) is red");
  Chk(NearRgb(rm::CombineColor(CM::Hsl, 1.0 / 3.0, 1.0, 0.5), 0.0, 1.0, 0.0), "HSL (1/3, 1, 0.5) is green");
  Chk(NearRgb(rm::CombineColor(CM::Hsl, 0.0, 1.0, 0.25), 0.5, 0.0, 0.0), "HSL (0, 1, 0.25) is (0.5, 0, 0)");
  Chk(NearRgb(rm::CombineColor(CM::Hsl, 11.0 / 12.0, 1.0, 0.5), 1.0, 0.0, 0.5), "HSL hue 11/12 (the last sixth) is (1, 0, 0.5)");
  Chk(NearRgb(rm::CombineColor(CM::Hsl, 1.0 / 12.0, 1.0, 0.5), 1.0, 0.5, 0.0), "HSL hue 1/12 (the first sixth) is (1, 0.5, 0)");
  Chk(NearRgb(rm::CombineColor(CM::Hsl, 0.5, 0.5, 0.5), 0.25, 0.75, 0.75), "HSL (0.5, 0.5, 0.5) is (0.25, 0.75, 0.75)");
  Chk(NearRgb(rm::CombineColor(CM::Hsl, 0.7, 0.9, 1.0), 1.0, 1.0, 1.0), "HSL lightness 1 is white");
  Chk(NearRgb(rm::CombineColor(CM::Hsl, 0.2, 0.0, 0.3), 0.3, 0.3, 0.3), "HSL saturation 0 is a grey of the lightness");
  Chk(NearRgb(rm::CombineColor(CM::Hsl, 1.75, 0.5, 0.5), 0.5, 0.25, 0.75), "HSL hue 1.75 wraps to 0.75: (0.5, 0.25, 0.75)");
  Chk(NearRgb(rm::CombineColor(CM::Hsl, -0.25, 0.5, 0.5), 0.5, 0.25, 0.75), "HSL hue -0.25 wraps to 0.75: (0.5, 0.25, 0.75)");
  // round trips of six colours in both models
  const rm::Rgb cols[6] = {{1, 0, 0}, {0.2, 0.9, 0.4}, {0.5, 0.25, 0.75}, {0.9, 0.9, 0.1}, {0.3, 0.3, 0.3}, {0.1, 0.6, 0.95}};
  for (const rm::Rgb& c : cols)
    for (CM m : {CM::Hsv, CM::Hsl}) {
      const rm::Rgb s = rm::SeparateColor(m, c);
      Chk(NearRgb(rm::CombineColor(m, s.r, s.g, s.b), c.r, c.g, c.b, 1e-12), "Combine undoes Separate in model " + std::to_string(static_cast<int>(m)));
    }
}

// Vector Rotate clauses (right-handed turns): about Z by 90 degrees (1,0,0) -> (0,1,0); about X (0,1,0) -> (0,0,1); about Y (0,0,1) -> (1,0,0); an axis-angle turn of
// 120 degrees about (1,1,1) sends x to y to z to x, and 180 degrees about (1,1,0) swaps x and y; the centre is kept fixed (v (2,0,0) about centre (1,0,0) turned
// 90 degrees about Z gives (1,1,0)); invert turns back (negated angle; inverse Euler rotation); angle 0 is the identity; a zero axis leaves the vector alone; the
// Euler XYZ turn applies X first, then Y, then Z.
D8_EXTRA_TEST(Sq17OutscapeNodeVectorRotateTurnsAboutAnAxisAndACentre) {
  using T = rm::RotateType;
  const rm::Vec3 o{0, 0, 0}, none{0, 0, 0};
  const double q = kPi / 2.0;
  Chk(NearVec(rm::VectorRotate(T::AxisZ, {1, 0, 0}, o, none, q, none, false), 0.0, 1.0, 0.0, 1e-12), "Z axis, 90 degrees: x goes to y");
  Chk(NearVec(rm::VectorRotate(T::AxisX, {0, 1, 0}, o, none, q, none, false), 0.0, 0.0, 1.0, 1e-12), "X axis, 90 degrees: y goes to z");
  Chk(NearVec(rm::VectorRotate(T::AxisY, {0, 0, 1}, o, none, q, none, false), 1.0, 0.0, 0.0, 1e-12), "Y axis, 90 degrees: z goes to x");
  Chk(NearVec(rm::VectorRotate(T::AxisZ, {0, 0, 5}, o, none, q, none, false), 0.0, 0.0, 5.0, 1e-12), "the axis itself does not move");
  Chk(NearVec(rm::VectorRotate(T::AxisZ, {1, 0, 0}, o, none, kPi, none, false), -1.0, 0.0, 0.0, 1e-12), "Z axis, 180 degrees: x goes to -x");
  Chk(NearVec(rm::VectorRotate(T::AxisZ, {1, 0, 0}, o, none, q, none, true), 0.0, -1.0, 0.0, 1e-12), "Z axis, 90 degrees inverted: x goes to -y");
  const rm::Vec3 diag{1, 1, 1};
  Chk(NearVec(rm::VectorRotate(T::AxisAngle, {1, 0, 0}, o, diag, 2.0 * kPi / 3.0, none, false), 0.0, 1.0, 0.0, 1e-12), "120 degrees about (1,1,1): x -> y");
  Chk(NearVec(rm::VectorRotate(T::AxisAngle, {0, 1, 0}, o, diag, 2.0 * kPi / 3.0, none, false), 0.0, 0.0, 1.0, 1e-12), "120 degrees about (1,1,1): y -> z");
  Chk(NearVec(rm::VectorRotate(T::AxisAngle, {0, 0, 1}, o, diag, 2.0 * kPi / 3.0, none, false), 1.0, 0.0, 0.0, 1e-12), "120 degrees about (1,1,1): z -> x");
  Chk(NearVec(rm::VectorRotate(T::AxisAngle, {1, 0, 0}, o, diag, 2.0 * kPi / 3.0, none, true), 0.0, 0.0, 1.0, 1e-12), "inverted 120 degrees about (1,1,1): x -> z");
  Chk(NearVec(rm::VectorRotate(T::AxisAngle, {1, 0, 0}, o, {1, 1, 0}, kPi, none, false), 0.0, 1.0, 0.0, 1e-12), "180 degrees about (1,1,0): x -> y (axis is normalised)");
  Chk(NearVec(rm::VectorRotate(T::AxisAngle, {3, 4, 5}, o, {0, 0, 7}, q, none, false), -4.0, 3.0, 5.0, 1e-12), "axis (0,0,7) is normalised: (3,4,5) turned 90 degrees is (-4,3,5)");
  Chk(NearVec(rm::VectorRotate(T::AxisAngle, {3, 4, 5}, o, {0, 0, 0}, q, none, false), 3.0, 4.0, 5.0), "a zero axis leaves the vector alone");
  Chk(NearVec(rm::VectorRotate(T::AxisZ, {3, 4, 5}, o, none, 0.0, none, false), 3.0, 4.0, 5.0), "angle 0 is the identity");
  // centre
  const rm::Vec3 c{1, 0, 0};
  Chk(NearVec(rm::VectorRotate(T::AxisZ, {2, 0, 0}, c, none, q, none, false), 1.0, 1.0, 0.0, 1e-12), "about the centre (1,0,0): (2,0,0) goes to (1,1,0)");
  Chk(NearVec(rm::VectorRotate(T::AxisZ, {2, 0, 0}, c, none, q, none, true), 1.0, -1.0, 0.0, 1e-12), "inverted about the centre: (2,0,0) goes to (1,-1,0)");
  Chk(NearVec(rm::VectorRotate(T::AxisZ, c, c, none, 1.234, none, false), 1.0, 0.0, 0.0), "the centre itself stays");
  // Euler XYZ: X first, then Y, then Z
  const rm::Vec3 e1{q, 0, q};
  Chk(NearVec(rm::VectorRotate(T::EulerXyz, {1, 0, 0}, o, none, 0.0, e1, false), 0.0, 1.0, 0.0, 1e-12), "Euler (90, 0, 90): x stays under the X turn, then goes to y");
  Chk(NearVec(rm::VectorRotate(T::EulerXyz, {0, 1, 0}, o, none, 0.0, e1, false), 0.0, 0.0, 1.0, 1e-12), "Euler (90, 0, 90): y goes to z under X and stays under Z");
  Chk(NearVec(rm::VectorRotate(T::EulerXyz, {0, 1, 0}, o, none, 0.0, e1, true), 1.0, 0.0, 0.0, 1e-12), "inverted Euler (90, 0, 90): y goes to x (Z first, then X)");
  const rm::Vec3 e2{0.3, -0.7, 1.9}, v{0.4, -1.2, 2.5};
  const rm::Vec3 there = rm::VectorRotate(T::EulerXyz, v, c, none, 0.0, e2, false);
  Chk(NearVec(rm::VectorRotate(T::EulerXyz, there, c, none, 0.0, e2, true), v.x, v.y, v.z, 1e-12), "inverted Euler undoes the Euler turn about a centre");
  Chk(!NearVec(there, v.x, v.y, v.z, 1e-3), "the Euler turn does move the vector");
  const rm::Vec3 t2 = rm::VectorRotate(T::AxisAngle, v, c, {0.2, -1.0, 0.5}, 2.2, none, false);
  Chk(NearVec(rm::VectorRotate(T::AxisAngle, t2, c, {0.2, -1.0, 0.5}, 2.2, none, true), v.x, v.y, v.z, 1e-12), "inverted axis-angle undoes the turn about a centre");
  Chk(Near(rm::Length(t2 - c), rm::Length(v - c), 1e-12), "a turn keeps the distance to the centre");
}

// Clauses: displacement = (height - midlevel) * scale * unit normal: height above the midlevel pushes along the normal, below pulls against it; scale multiplies
// (a negative scale flips); the normal is normalised first ((3,4,0) acts as (0.6,0.8,0)); a zero normal or a zero scale gives the zero vector.
D8_EXTRA_TEST(Sq17OutscapeNodeDisplacementMovesAlongTheNormal) {
  Chk(NearVec(rm::DisplacementNode(0.75, 0.5, 2.0, {0, 0, 3}), 0.0, 0.0, 0.5), "height 0.75, midlevel 0.5, scale 2 along (0,0,3): 0.5 up");
  Chk(NearVec(rm::DisplacementNode(0.25, 0.5, 2.0, {0, 0, 3}), 0.0, 0.0, -0.5), "height 0.25 pulls against the normal: -0.5");
  Chk(NearVec(rm::DisplacementNode(0.5, 0.5, 2.0, {0, 0, 3}), 0.0, 0.0, 0.0), "height at the midlevel does not move the surface");
  Chk(NearVec(rm::DisplacementNode(1.5, 0.5, 0.5, {3, 4, 0}), 0.3, 0.4, 0.0), "the normal (3,4,0) is normalised: 0.5 times (0.6, 0.8, 0)");
  Chk(NearVec(rm::DisplacementNode(1.5, 0.5, -0.5, {3, 4, 0}), -0.3, -0.4, 0.0), "a negative scale flips the direction");
  Chk(NearVec(rm::DisplacementNode(2.0, 0.0, 0.0, {1, 0, 0}), 0.0, 0.0, 0.0), "scale 0 gives no displacement");
  Chk(NearVec(rm::DisplacementNode(2.0, 0.0, 1.0, {0, 0, 0}), 0.0, 0.0, 0.0), "a zero normal gives no displacement");
  Chk(NearVec(rm::DisplacementNode(3.0, 1.0, 1.0, {0, -2, 0}), 0.0, -2.0, 0.0), "height 3, midlevel 1: 2 along the unit normal (0,-1,0)");
}

// Clauses: the Normal node outputs its stored direction normalised and the dot product with the input normal; a zero stored direction gives the zero vector and dot 0.
D8_EXTRA_TEST(Sq17OutscapeNodeNormalOutputsDirectionAndDot) {
  rm::NormalNodeResult r = rm::NormalNode({0, 0, 2}, {0, 0.6, 0.8});
  Chk(NearVec(r.normal, 0.0, 0.0, 1.0) && Near(r.dot, 0.8), "stored (0,0,2) gives the unit normal (0,0,1) and the dot 0.8 with (0, 0.6, 0.8)");
  r = rm::NormalNode({3, 4, 0}, {1, 0, 0});
  Chk(NearVec(r.normal, 0.6, 0.8, 0.0) && Near(r.dot, 0.6), "stored (3,4,0) gives (0.6, 0.8, 0) and the dot 0.6 with (1,0,0)");
  r = rm::NormalNode({0, 0, 5}, {0, 0, -1});
  Chk(Near(r.dot, -1.0), "an opposite input normal gives the dot -1");
  r = rm::NormalNode({0, 3, 0}, {1, 0, 0});
  Chk(Near(r.dot, 0.0), "perpendicular directions give the dot 0");
  r = rm::NormalNode({0, 0, 0}, {0, 0, 1});
  Chk(NearVec(r.normal, 0.0, 0.0, 0.0) && Near(r.dot, 0.0), "a zero stored direction gives the zero vector and dot 0");
}

// Clauses: Mix Shader gives (1 - f) a + f b per channel with f clamped to 0..1 (f 0 is the first shader, 1 the second, outside the range acts as the nearest end);
// Add Shader gives the channel sums.
D8_EXTRA_TEST(Sq17OutscapeNodeMixShaderBlendsTwoShaders) {
  const rm::Rgb a{1.0, 0.5, 0.0}, b{0.0, 1.0, 0.8};
  Chk(NearRgb(rm::MixShader(0.25, a, b), 0.75, 0.625, 0.2), "factor 0.25: (0.75 a + 0.25 b) = (0.75, 0.625, 0.2)");
  Chk(NearRgb(rm::MixShader(0.5, a, b), 0.5, 0.75, 0.4), "factor 0.5: the average (0.5, 0.75, 0.4)");
  Chk(NearRgb(rm::MixShader(0.0, a, b), 1.0, 0.5, 0.0), "factor 0 is the first shader");
  Chk(NearRgb(rm::MixShader(1.0, a, b), 0.0, 1.0, 0.8), "factor 1 is the second shader");
  Chk(NearRgb(rm::MixShader(-3.0, a, b), 1.0, 0.5, 0.0), "a factor below 0 acts as 0");
  Chk(NearRgb(rm::MixShader(2.5, a, b), 0.0, 1.0, 0.8), "a factor above 1 acts as 1");
  Chk(NearRgb(rm::MixShader(0.3, {2.0, 4.0, 6.0}, {2.0, 4.0, 6.0}), 2.0, 4.0, 6.0), "mixing a shader with itself changes nothing (values above 1 stay)");
}
D8_EXTRA_TEST(Sq17OutscapeNodeAddShaderSumsTwoShaders) {
  Chk(NearRgb(rm::AddShader({1.0, 2.0, 3.0}, {0.5, 0.5, 0.5}), 1.5, 2.5, 3.5), "(1,2,3) + (0.5,0.5,0.5) = (1.5, 2.5, 3.5)");
  Chk(NearRgb(rm::AddShader({0.25, 0.0, 9.0}, {0.0, 0.75, 1.0}), 0.25, 0.75, 10.0), "each channel adds on its own; values above 1 are not clamped");
  Chk(NearRgb(rm::AddShader({0.0, 0.0, 0.0}, {0.3, 0.2, 0.1}), 0.3, 0.2, 0.1), "adding black changes nothing");
  Chk(NearRgb(rm::AddShader({0.3, 0.2, 0.1}, {1.0, 2.0, 3.0}), 1.3, 2.2, 3.1), "the order does not matter");
}

// Clauses: Diffuse BSDF (roughness 0): radiance = C E / pi per channel; E = pi gives C back; linear in E; a negative colour channel and a negative irradiance count
// as 0; a Lambert surface of albedo C under a uniform sky of radiance 1 returns exactly C (white furnace: the hemisphere integral of cos(theta) / pi is 1).
D8_EXTRA_TEST(Sq17OutscapeNodeDiffuseBsdfIsLambert) {
  Chk(NearRgb(rm::DiffuseBsdfRadiance({0.8, 0.4, 0.2}, kPi), 0.8, 0.4, 0.2, 1e-12), "irradiance pi returns the colour");
  Chk(NearRgb(rm::DiffuseBsdfRadiance({0.8, 0.4, 0.2}, 1.0), 0.25464790894703254, 0.12732395447351627, 0.06366197723675814, 1e-12), "irradiance 1: colour / pi");
  Chk(NearRgb(rm::DiffuseBsdfRadiance({0.8, 0.4, 0.2}, 2.0), 2.0 * 0.25464790894703254, 2.0 * 0.12732395447351627, 2.0 * 0.06366197723675814, 1e-12), "twice the irradiance gives twice the radiance");
  Chk(NearRgb(rm::DiffuseBsdfRadiance({0.8, 0.4, 0.2}, 0.0), 0.0, 0.0, 0.0), "no irradiance, no radiance");
  Chk(NearRgb(rm::DiffuseBsdfRadiance({0.8, 0.4, 0.2}, -2.0), 0.0, 0.0, 0.0), "a negative irradiance counts as none");
  Chk(NearRgb(rm::DiffuseBsdfRadiance({-0.8, 0.4, 0.2}, kPi), 0.0, 0.4, 0.2, 1e-12), "a negative colour channel counts as 0");
  // white furnace: integrate over the hemisphere with the midpoint rule, 300 polar x 600 azimuth cells, radiance 1 from every direction
  const rm::Rgb albedo{0.8, 0.4, 0.2};
  const int nt = 300, np = 600;
  rm::Rgb sum{};
  for (int i = 0; i < nt; ++i) {
    const double theta = (i + 0.5) * (kPi / 2.0) / nt;
    const double dOmega = std::sin(theta) * ((kPi / 2.0) / nt) * (2.0 * kPi / np);
    for (int j = 0; j < np; ++j) {
      const rm::Rgb part = rm::DiffuseBsdfRadiance(albedo, std::cos(theta) * dOmega);
      sum.r += part.r;
      sum.g += part.g;
      sum.b += part.b;
    }
  }
  Chk(NearRgb(sum, albedo.r, albedo.g, albedo.b, 1e-4), "white furnace: a surface of albedo (0.8, 0.4, 0.2) returns (0.8, 0.4, 0.2)");
}

// Clauses: Emission radiance = colour * strength (per channel; values above 1 are kept); strength 0 gives black; a negative strength counts as 0; strength 1 returns the colour.
D8_EXTRA_TEST(Sq17OutscapeNodeEmissionScalesTheColour) {
  Chk(NearRgb(rm::EmissionNode({1.0, 0.5, 0.25}, 4.0), 4.0, 2.0, 1.0), "colour (1, 0.5, 0.25) at strength 4 emits (4, 2, 1)");
  Chk(NearRgb(rm::EmissionNode({0.2, 0.4, 0.6}, 1.0), 0.2, 0.4, 0.6), "strength 1 returns the colour");
  Chk(NearRgb(rm::EmissionNode({0.2, 0.4, 0.6}, 0.0), 0.0, 0.0, 0.0), "strength 0 gives black");
  Chk(NearRgb(rm::EmissionNode({0.2, 0.4, 0.6}, -3.0), 0.0, 0.0, 0.0), "a negative strength counts as 0");
  Chk(NearRgb(rm::EmissionNode({0.2, 0.4, 0.6}, 100.0), 20.0, 40.0, 60.0), "a strength of 100 emits far above 1 (not clamped)");
  Chk(NearRgb(rm::EmissionNode({0.0, 0.0, 0.0}, 10.0), 0.0, 0.0, 0.0), "black emits nothing at any strength");
}

// Clauses: Transparent BSDF passes what is behind, multiplied channel by channel by the colour; white passes everything; black blocks everything; a negative colour
// channel counts as 0.
D8_EXTRA_TEST(Sq17OutscapeNodeTransparentBsdfFiltersWhatIsBehind) {
  const rm::Rgb behind{0.8, 0.8, 0.4};
  Chk(NearRgb(rm::TransparentBsdf({1.0, 1.0, 1.0}, behind), 0.8, 0.8, 0.4), "a white transparent surface passes the background unchanged");
  Chk(NearRgb(rm::TransparentBsdf({0.5, 0.25, 1.0}, behind), 0.4, 0.2, 0.4), "colour (0.5, 0.25, 1) filters (0.8, 0.8, 0.4) to (0.4, 0.2, 0.4)");
  Chk(NearRgb(rm::TransparentBsdf({0.0, 0.0, 0.0}, behind), 0.0, 0.0, 0.0), "black blocks the background");
  Chk(NearRgb(rm::TransparentBsdf({-1.0, 1.0, 1.0}, behind), 0.0, 0.8, 0.4), "a negative colour channel counts as 0");
  Chk(NearRgb(rm::TransparentBsdf({1.0, 1.0, 1.0}, {5.0, 6.0, 7.0}), 5.0, 6.0, 7.0), "a background above 1 passes unclamped");
}
