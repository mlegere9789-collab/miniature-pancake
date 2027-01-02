// SQ18 r1: repair tests for Register rows whose own-mutant sweep (single-line operator flips written from the row clauses) found an input class the
// original SQ8 test never feeds in. Rows: D8-ENSCAPE-CAMERA-0019 (distortion on non-square frames), D8-ENSCAPE-FOG-0005 (no fog without extinction),
// D8-ENSCAPE-LIGHT-0013 (watts spread over a cone), D8-ENSCAPE-MATERIAL-0002 (every data channel read raw, every colour channel decoded) and
// D8-ENSCAPE-MATERIAL-0005 (the specular control range). Every expected value is derived in the comment above its test from geometry, the
// published sRGB transfer function or unit conversion; none is read from the code under test.
#include <cmath>

#include "dino8/kernel/outscape_shade.h"
#include "dino8/kernel/outscape_view.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::outscape;

bool Near18(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

// D8-ENSCAPE-CAMERA-0019 (radial distortion, frame corner at radius 1, purely radial). The radius is measured in half-height units on both axes, so on a frame of
// aspect a the ndc point (x, y) sits at (a x, y) half heights and the corner (1, 1) at (a, 1), at distance sqrt(a^2 + 1) = the half diagonal; r = |(a x, y)| / sqrt(a^2 + 1).
// Hand values (k1 = -0.2, k2 = 0 unless said otherwise):
//  * aspect 2 (half diagonal sqrt 5): the ndc point (0, 1) is at 1 half height, r^2 = 1/5 = 0.2, factor 1 - 0.2 * 0.2 = 0.96 -> (0, 0.96); with k2 = 0.5 the factor is 1 - 0.04 + 0.5 * 0.04 = 0.98.
//  * aspect 2, corner (1, 1): at (2, 1) half heights r^2 = 5 / 5 = 1, so the factor is 1 + k1 + k2 = 1 - 0.2 + 0.5 = 1.3 -> (1.3, 1.3) (the corner is radius 1 whatever the aspect).
//  * aspect 4/3 (half diagonal 5/3): (0, 1) is 1 half height, r = 3/5, r^2 = 0.36, factor 1 - 0.072 = 0.928 -> y = 0.928; (0.75, 0) is 0.75 * 4/3 = 1 half height, the same radius -> x = 0.75 * 0.928 = 0.696.
//  * portrait aspect 1/2 (half diagonal sqrt 1.25): (1, 0) is 0.5 half height, r^2 = 0.25 / 1.25 = 0.2, factor 0.96 -> x = 0.96; (0, 1) is 1 half height, r^2 = 1 / 1.25 = 0.8, factor 1 - 0.16 = 0.84 -> y = 0.84.
//  * an off-axis point on aspect 2: (0.5, 0.5) is (1, 0.5) half heights, r^2 = 1.25 / 5 = 0.25, factor 1 - 0.05 = 0.95 -> (0.475, 0.475), and the direction ratio y / x stays 1.
// Negative control: on a square frame (0, 1) is at r^2 = 1/2 (half diagonal sqrt 2), factor 1 - 0.1 = 0.9; the aspect-2 value 0.96 differs, so the frame shape matters.
D8_EXTRA_TEST(Sq18R1DistortionOnNonSquareFramesMeasuresRadiusToTheHalfDiagonal) {
  double x, y;
  DistortRadial(-0.2, 0.0, 2.0, 0.0, 1.0, &x, &y);
  d8test::Check(Near18(x, 0.0, 1e-15) && Near18(y, 0.96, 1e-12), "distortion 2:1: the point (0, 1) is 1 half height out, r^2 = 0.2, factor 0.96");
  DistortRadial(-0.2, 0.5, 2.0, 0.0, 1.0, &x, &y);
  d8test::Check(Near18(y, 0.98, 1e-12), "distortion 2:1: with k2 = 0.5 the factor at r^2 = 0.2 is 1 - 0.04 + 0.02 = 0.98");
  DistortRadial(-0.2, 0.5, 2.0, 1.0, 1.0, &x, &y);
  d8test::Check(Near18(x, 1.3, 1e-12) && Near18(y, 1.3, 1e-12), "distortion 2:1: the frame corner is radius 1, so it scales by 1 + k1 + k2 = 1.3");
  DistortRadial(-0.2, 0.0, 4.0 / 3.0, 0.0, 1.0, &x, &y);
  d8test::Check(Near18(y, 0.928, 1e-12), "distortion 4:3: the point (0, 1) is at r = 3/5, factor 0.928");
  DistortRadial(-0.2, 0.0, 4.0 / 3.0, 0.75, 0.0, &x, &y);
  d8test::Check(Near18(x, 0.696, 1e-12) && Near18(y, 0.0, 1e-15), "distortion 4:3: the point (0.75, 0) is the same radius, x = 0.75 * 0.928");
  DistortRadial(-0.2, 0.0, 0.5, 1.0, 0.0, &x, &y);
  const double px = x;
  DistortRadial(-0.2, 0.0, 0.5, 0.0, 1.0, &x, &y);
  d8test::Check(Near18(px, 0.96, 1e-12) && Near18(y, 0.84, 1e-12), "distortion portrait 1:2: (1, 0) is at r^2 = 0.2 (factor 0.96) and (0, 1) at r^2 = 0.8 (factor 0.84)");
  DistortRadial(-0.2, 0.0, 2.0, 0.5, 0.5, &x, &y);
  d8test::Check(Near18(x, 0.475, 1e-12) && Near18(y, 0.475, 1e-12) && Near18(y / x, 1.0, 1e-12), "distortion 2:1: the off-axis point (0.5, 0.5) at r^2 = 0.25 moves radially to (0.475, 0.475)");
  DistortRadial(-0.2, 0.0, 1.0, 0.0, 1.0, &x, &y);
  d8test::Check(Near18(y, 0.9, 1e-12) && !Near18(y, 0.96, 0.01), "distortion negative control: on a square frame (0, 1) is at r^2 = 0.5 (0.9), so the frame shape changes the result");
}

// D8-ENSCAPE-FOG-0005 (fog colour). Without extinction there is no fog: the opacity 1 - exp(-sigma d) is 0 for sigma = 0 (and for a clear-air negative setting), so a distant surface keeps its own colour
// instead of fading to the fog colour. Hand values: opacity 0 for sigma 0 at any distance (0, 1, 1e6 m); the composite of the surface (0.3, 0.6, 0.9) with the fog (1, 0, 0.5) at sigma 0 is exactly the surface;
// at sigma = ln 2 over 1 m the opacity is 1 - 1/2 = 0.5 and the colour is the midpoint (0.65, 0.3, 0.7); at distance 0 the opacity is 0 for any sigma. Negative control: full fog (opacity 1) at sigma 0 would
// give the fog colour (1, 0, 0.5).
D8_EXTRA_TEST(Sq18R1FogWithoutExtinctionLeavesTheSurfaceColour) {
  d8test::Check(FogOpacity(0.0, 0.0) == 0.0 && FogOpacity(0.0, 1.0) == 0.0 && FogOpacity(0.0, 1e6) == 0.0 && FogOpacity(-0.5, 10.0) == 0.0, "fog: no extinction (zero or negative sigma) gives opacity 0 at every distance");
  const Rgb3 surface{0.3, 0.6, 0.9}, fog{1.0, 0.0, 0.5};
  const Rgb3 clear = ApplyFog(surface, fog, 0.0, 100.0);
  d8test::Check(clear.r == 0.3 && clear.g == 0.6 && clear.b == 0.9, "fog: with sigma 0 a distant surface keeps its own colour exactly");
  const Rgb3 near0 = ApplyFog(surface, fog, 3.0, 0.0);
  d8test::Check(near0.r == 0.3 && near0.g == 0.6 && near0.b == 0.9, "fog: at distance 0 there is no fog whatever the density");
  const Rgb3 half = ApplyFog(surface, fog, std::log(2.0), 1.0);
  d8test::Check(Near18(half.r, 0.65, 1e-12) && Near18(half.g, 0.3, 1e-12) && Near18(half.b, 0.7, 1e-12), "fog: opacity 0.5 blends the surface and the fog colour to the midpoint (0.65, 0.3, 0.7)");
  d8test::Check(!(clear.r == fog.r && clear.g == fog.g && clear.b == fog.b), "fog negative control: zero extinction is not full fog");
}

// D8-ENSCAPE-LIGHT-0013 (strength units: watts times efficacy gives lumens, which a cone concentrates). Unit conversion: 60 W at 12 lm/W = 720 lm; a cone of full opening angle theta has the solid angle
// 2 pi (1 - cos(theta / 2)) steradian, for 60 degrees 2 pi (1 - sqrt(3) / 2) = 0.8417872 sr, so the intensity is 720 / 0.8417872 = 855.3 cd (computed here from sqrt 3, not from the code under test); 100 W at 10 lm/W
// = 1000 lm into a 180 degree cone (a hemisphere, 2 pi sr) is 1000 / (2 pi) = 159.1549 cd; the same watts without a cone use the whole sphere (4 pi sr): 1000 / (4 pi) = 79.57747 cd. Refusals: negative watts or a cone
// beyond 360 degrees stay -1 for watts too. Negative control: ignoring the cone would give the sphere value 57.2958 cd for the 60 W lamp.
D8_EXTRA_TEST(Sq18R1WattsInAConeUseTheConeSolidAngle) {
  const double pi = 3.14159265358979323846;
  const double omega60 = 2.0 * pi * (1.0 - std::sqrt(3.0) / 2.0);
  d8test::Check(Near18(IntensityCandela(StrengthUnit::Watts, 60.0, 12.0, pi / 3.0), 720.0 / omega60, 1e-9) && Near18(IntensityCandela(StrengthUnit::Watts, 60.0, 12.0, pi / 3.0), 855.3, 0.05), "units: 60 W at 12 lm/W in a 60 degree cone is 720 lm / 0.84179 sr = 855.3 cd");
  d8test::Check(Near18(IntensityCandela(StrengthUnit::Watts, 100.0, 10.0, pi), 1000.0 / (2.0 * pi), 1e-9), "units: 100 W at 10 lm/W in a hemisphere is 1000 / (2 pi) = 159.155 cd");
  d8test::Check(Near18(IntensityCandela(StrengthUnit::Watts, 100.0, 10.0), 1000.0 / (4.0 * pi), 1e-9), "units: the same watts without a cone use the whole sphere (79.577 cd)");
  d8test::Check(IntensityCandela(StrengthUnit::Watts, -5.0, 12.0, pi / 3.0) == -1.0 && IntensityCandela(StrengthUnit::Watts, 60.0, 12.0, 7.0) == -1.0 && IntensityCandela(StrengthUnit::Watts, 60.0, 0.0, pi / 3.0) == -1.0, "units: negative watts, a cone beyond 360 degrees and a zero efficacy are refused for watts too");
  d8test::Check(!Near18(IntensityCandela(StrengthUnit::Watts, 60.0, 12.0, pi / 3.0), 180.0 / pi, 100.0), "units negative control: the cone matters (855 cd, not the sphere's 57.3 cd)");
}

// D8-ENSCAPE-MATERIAL-0002 (colour textures decoded, data textures raw, per channel). The sRGB transfer function (IEC 61966-2-1) gives for code 128: ((128/255 + 0.055) / 1.055)^2.4 = 0.2158605001, code 200:
// 0.5775804404, code 10: (10/255) / 12.92 = 0.0030352698. A data texel keeps code / 255 in EVERY channel: (10, 128, 200) -> (0.0392157, 0.5019608, 0.7843137), including blue; a colour texel (200, 128, 10)
// decodes the three channels in the order given (0.5775804, 0.2158605, 0.0030353), so a channel read from the wrong source or decoded with the wrong kind is visible. Alpha is raw in both.
// Negative control: decoding the data texel would turn its blue 200 into 0.5776.
D8_EXTRA_TEST(Sq18R1TextureKindsApplyToEveryChannel) {
  const Texel d = DecodeTexel(10, 128, 200, 90, TextureKind::Data);
  d8test::Check(Near18(d.r, 10.0 / 255.0, 1e-15) && Near18(d.g, 128.0 / 255.0, 1e-15) && Near18(d.b, 200.0 / 255.0, 1e-15) && Near18(d.a, 90.0 / 255.0, 1e-15), "texture: a data texel (10, 128, 200, 90) is read as code / 255 in every channel, blue included");
  const Texel c = DecodeTexel(200, 128, 10, 90, TextureKind::Colour);
  d8test::Check(Near18(c.r, 0.5775804404296506, 1e-12) && Near18(c.g, 0.21586050011389926, 1e-12) && Near18(c.b, 0.003035269835488375, 1e-12) && Near18(c.a, 90.0 / 255.0, 1e-15), "texture: a colour texel (200, 128, 10, 90) decodes each channel in place and leaves alpha raw");
  d8test::Check(!Near18(d.b, 0.5775804404296506, 0.1), "texture negative control: the data blue 200 is 0.784, not the decoded 0.578");
}

// D8-ENSCAPE-MATERIAL-0005 (reflectance at normal incidence from the specular control). The specular control runs 0..1: a non-metal reflects 0.08 * specular (0.04 at 0.5, 0.08 at 1); a value above the range acts
// as 1 and one below as 0. Hand values for the base colour (0.9, 0.5, 0.2), metallic 0: specular 2 -> 0.08 in every channel; specular -0.5 -> 0; specular 0.25 -> 0.02; with metallic 0.5 and specular 1 the blend
// is 0.5 * 0.08 + 0.5 * base = (0.49, 0.29, 0.14). Negative control: an unclamped specular 2 would give 0.16.
D8_EXTRA_TEST(Sq18R1SpecularControlStaysInItsRange) {
  const Rgb3 base{0.9, 0.5, 0.2};
  const Rgb3 hi = MaterialF0(base, 0.0, 2.0), lo = MaterialF0(base, 0.0, -0.5), q = MaterialF0(base, 0.0, 0.25), mix = MaterialF0(base, 0.5, 1.0);
  d8test::Check(Near18(hi.r, 0.08, 1e-15) && Near18(hi.g, 0.08, 1e-15) && Near18(hi.b, 0.08, 1e-15), "specular: a value above 1 acts as 1 (0.08 for a non-metal)");
  d8test::Check(lo.r == 0.0 && lo.g == 0.0 && lo.b == 0.0, "specular: a negative value acts as 0 (no reflectance)");
  d8test::Check(Near18(q.r, 0.02, 1e-15) && Near18(q.g, 0.02, 1e-15) && Near18(q.b, 0.02, 1e-15), "specular: 0.25 gives 0.02 for a non-metal");
  d8test::Check(Near18(mix.r, 0.49, 1e-12) && Near18(mix.g, 0.29, 1e-12) && Near18(mix.b, 0.14, 1e-12), "specular: half metallic at specular 1 blends 0.08 and the base colour to (0.49, 0.29, 0.14)");
  d8test::Check(!Near18(hi.r, 0.16, 0.05), "specular negative control: the unclamped value 2 would give 0.16");
}

// D8-ENSCAPE-GLASS-0006 (grazing incidence). With i = 90 degrees, sin(i - r) = sin 90 cos r - cos 90 sin r = cos r, so d = t sin(i - r) / cos r = t EXACTLY for every index n > 1: a ray grazing the
// pane shifts by the whole thickness (10 mm slab: 10 mm for n = 1.5, 2 and 1.33). A slab of index 1 does not bend the ray at any angle, grazing included: no displacement (0, not NaN).
// Negative control: the 45 degree value of the SQ8 test (3.2914 mm) is not the grazing one.
D8_EXTRA_TEST(Sq18R1GrazingIncidenceShiftsByTheWholeThickness) {
  const double half_pi = 3.14159265358979323846 / 2.0;
  d8test::Check(Near18(GlassLateralShift(10.0, half_pi, 1.5, true), 10.0, 1e-9) && Near18(GlassLateralShift(10.0, half_pi, 2.0, true), 10.0, 1e-9) && Near18(GlassLateralShift(10.0, half_pi, 1.33, true), 10.0, 1e-9), "glass shift: at grazing incidence the displacement is the full thickness for n = 1.5, 2 and 1.33");
  const double none = GlassLateralShift(10.0, half_pi, 1.0, true);
  d8test::Check(!std::isnan(none) && Near18(none, 0.0, 1e-9), "glass shift: an index of 1 gives no displacement even at grazing incidence (0, not NaN)");
  d8test::Check(!Near18(GlassLateralShift(10.0, half_pi, 1.5, true), 3.291423081773203, 1.0), "glass shift negative control: the grazing value is not the 45 degree value");
}

}  // namespace
