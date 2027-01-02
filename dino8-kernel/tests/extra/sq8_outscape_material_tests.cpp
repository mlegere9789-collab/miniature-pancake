// SQ8 outscape: tests of the material parameter functions of include/dino8/kernel/outscape_shade.h for the Register rows D8-ENSCAPE-MATERIAL-0002/0003/0004/0005/0006/
// 0009/0010/0013/0021/0029. Expected values are hand derivations in the comment above each test (IEC 61966-2-1 sRGB, the closed form of the GGX half-maximum angle, rotation by
// tangent frames, simple arithmetic), never taken from the code under test, and each test has a negative control.
#include <cmath>

#include "dino8/kernel/outscape_shade.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel::outscape;

bool Near(double a, double b, double tol) { return std::fabs(a - b) <= tol; }

// D8-ENSCAPE-MATERIAL-0002. Statement: colour textures are decoded from sRGB to linear before shading (IEC 61966-2-1: c <= 0.04045 -> c/12.92, else ((c + 0.055)/1.055)^2.4), while
// data textures such as roughness and normals are read as they are (code/255); alpha is coverage and is never decoded. Hand values: code 128 -> 128/255 = 0.50196 -> ((0.50196 + 0.055)/1.055)^2.4 =
// 0.2158605001; code 10 -> 10/255 = 0.039216 <= 0.04045 -> 0.039216/12.92 = 0.0030352698; code 200 -> 0.5775804404; code 30 -> 0.012983032; code 255 -> 1; code 0 -> 0. The same codes as data
// are 128/255 = 0.5019608, 10/255 = 0.0392157, 255/255 = 1. Alpha code 128 stays 0.5019608 in a colour texture. The toe is continuous at the threshold: code 11 (0.043137 > 0.04045) uses the power
// branch: ((0.043137 + 0.055)/1.055)^2.4 = 0.0033465. Negative control: a plain 2.2 power of 128/255 gives 0.2195 (not 0.21586) and decoding a data texture would turn 128 into 0.2159.
D8_EXTRA_TEST(Sq8OutscapeColourTexturesDecodedDataTexturesRaw) {
  const Texel c = DecodeTexel(128, 10, 200, 128, TextureKind::Colour);
  d8test::Check(Near(c.r, 0.21586050011389926, 1e-12) && Near(c.g, 0.003035269835488375, 1e-12) && Near(c.b, 0.5775804404296506, 1e-12), "texture: colour codes 128, 10 and 200 decode to 0.215861, 0.003035 and 0.577580");
  d8test::Check(Near(c.a, 128.0 / 255.0, 1e-15), "texture: alpha is coverage, not decoded");
  const Texel d = DecodeTexel(128, 10, 255, 0, TextureKind::Data);
  d8test::Check(Near(d.r, 128.0 / 255.0, 1e-15) && Near(d.g, 10.0 / 255.0, 1e-15) && d.b == 1.0 && d.a == 0.0, "texture: data codes are read as code / 255");
  d8test::Check(TexelChannelToShading(255, TextureKind::Colour) == 1.0 && TexelChannelToShading(0, TextureKind::Colour) == 0.0 && Near(TexelChannelToShading(30, TextureKind::Colour), 0.012983032342173012, 1e-12), "texture: black, white and code 30 decode exactly");
  d8test::Check(Near(TexelChannelToShading(11, TextureKind::Colour), std::pow((11.0 / 255.0 + 0.055) / 1.055, 2.4), 1e-12) && Near(TexelChannelToShading(11, TextureKind::Colour), 0.0033465357638991, 1e-9), "texture: code 11 is just past the linear toe and uses the power branch");
  d8test::Check(TexelChannelToShading(-5, TextureKind::Colour) == 0.0 && TexelChannelToShading(300, TextureKind::Data) == 1.0 && DecodeTexel(0, 0, 0, 300, TextureKind::Colour).a == 1.0 && DecodeTexel(0, 0, 0, -9, TextureKind::Data).a == 0.0, "texture: out-of-range codes (alpha too) clamp to 0 and 255");
  d8test::Check(!Near(std::pow(128.0 / 255.0, 2.2), c.r, 0.002) && !Near(DecodeTexel(128, 0, 0, 255, TextureKind::Data).r, c.r, 0.1), "texture negative control: a plain 2.2 power is not the standard curve and a data texture is not decoded");
}

// D8-ENSCAPE-MATERIAL-0003. Statement: a tint colour multiplies the texture per channel, and white leaves the texture unchanged (alpha is never tinted). Hand values: texel (0.8, 0.5, 0.25, a 0.7) times tint
// (0.5, 1, 0) = (0.4, 0.5, 0, 0.7); times white (1, 1, 1) = the texel exactly; times (0.25, 0.5, 2) = (0.2, 0.25, 0.5, 0.7); a tint of black gives black with the alpha kept. Negative control: a tint
// applied as a single average factor (0.5 for the first tint) would give (0.4, 0.25, 0.125).
D8_EXTRA_TEST(Sq8OutscapeTintMultipliesTexturePerChannel) {
  const Texel t{0.8, 0.5, 0.25, 0.7};
  const Texel a = TintTexel(t, {0.5, 1.0, 0.0});
  d8test::Check(Near(a.r, 0.4, 1e-15) && Near(a.g, 0.5, 1e-15) && a.b == 0.0 && a.a == 0.7, "tint: (0.8, 0.5, 0.25) times (0.5, 1, 0) is (0.4, 0.5, 0) with alpha 0.7");
  const Texel w = TintTexel(t, {1.0, 1.0, 1.0});
  d8test::Check(w.r == t.r && w.g == t.g && w.b == t.b && w.a == t.a, "tint: white leaves the texture exactly unchanged");
  const Texel b = TintTexel(t, {0.25, 0.5, 2.0});
  d8test::Check(Near(b.r, 0.2, 1e-15) && Near(b.g, 0.25, 1e-15) && Near(b.b, 0.5, 1e-15) && b.a == 0.7, "tint: each channel has its own factor");
  const Texel k = TintTexel(t, {0.0, 0.0, 0.0});
  d8test::Check(k.r == 0.0 && k.g == 0.0 && k.b == 0.0 && k.a == 0.7, "tint: black gives black and keeps the alpha");
  d8test::Check(!Near(a.g, 0.25, 0.01), "tint negative control: a single averaged factor would not leave the green channel at 0.5");
}

// D8-ENSCAPE-MATERIAL-0004. Statement: a roughness value multiplies the roughness map and the perceptual roughness (the product, within 0..1) is squared to give the microfacet width alpha. Hand values:
// value 0.5 x map 0.8 = 0.4 -> alpha 0.16; value 1 x map 0.5 = 0.5 -> 0.25; value 0.6 x map 1 (white) = 0.6 -> 0.36; any value x map 0 = 0; value 1 x map 1 = 1 -> 1;
// value 2 x map 0.8 = 1.6 -> clamped 1 -> 1; a negative product clamps to 0. Negative control: adding instead of multiplying (0.5 + 0.8 -> 1 -> 1) and using the perceptual roughness
// directly as alpha (0.4) both differ from 0.16.
D8_EXTRA_TEST(Sq8OutscapeRoughnessValueMultipliesMapAndIsSquared) {
  d8test::Check(Near(MicrofacetAlpha(0.5, 0.8), 0.16, 1e-15) && Near(MicrofacetAlpha(1.0, 0.5), 0.25, 1e-15) && Near(MicrofacetAlpha(0.6, 1.0), 0.36, 1e-15), "roughness: 0.5 x 0.8 gives alpha 0.16, 1 x 0.5 gives 0.25, 0.6 x white gives 0.36");
  d8test::Check(MicrofacetAlpha(0.9, 0.0) == 0.0 && MicrofacetAlpha(1.0, 1.0) == 1.0 && MicrofacetAlpha(2.0, 0.8) == 1.0 && MicrofacetAlpha(-0.5, 0.8) == 0.0, "roughness: a black map gives 0, white times 1 gives 1, products above 1 clamp to 1, negative ones to 0");
  d8test::Check(!Near(MicrofacetAlpha(0.5, 0.8), 0.4, 0.05) && !Near(MicrofacetAlpha(0.5, 0.8), 1.0, 0.05), "roughness negative control: neither the unsquared product nor a sum is the microfacet width");
}

// D8-ENSCAPE-MATERIAL-0005. Statement: a fully metallic surface reflects its base colour at normal incidence while a non-metal reflects about four percent (0.04 at the default specular 0.5, in every
// channel, whatever the base colour); in between the two blend linearly with the metallic amount. Hand values for base (0.9, 0.6, 0.2) at specular 0.5: metallic 1 -> (0.9, 0.6, 0.2); metallic 0 -> (0.04, 0.04, 0.04);
// metallic 0.5 -> (0.5 * 0.04 + 0.5 * 0.9, 0.5 * 0.04 + 0.5 * 0.6, 0.5 * 0.04 + 0.5 * 0.2) = (0.47, 0.32, 0.12); metallic 0.25 -> (0.75 * 0.04 + 0.25 * 0.9, ...) = (0.255, 0.18, 0.08). A metal does not depend on the
// specular control (0 and 1 give the same colour); metallic outside 0..1 clamps. Negative control: a swapped blend would give the base colour for a non-metal.
D8_EXTRA_TEST(Sq8OutscapeMetalReflectsBaseColourNonMetalFourPercent) {
  const Rgb3 base{0.9, 0.6, 0.2};
  const Rgb3 m1 = MaterialF0(base, 1.0, 0.5), m0 = MaterialF0(base, 0.0, 0.5), mh = MaterialF0(base, 0.5, 0.5), mq = MaterialF0(base, 0.25, 0.5);
  d8test::Check(Near(m1.r, 0.9, 1e-15) && Near(m1.g, 0.6, 1e-15) && Near(m1.b, 0.2, 1e-15), "F0: a fully metallic surface reflects its base colour");
  d8test::Check(Near(m0.r, 0.04, 1e-15) && Near(m0.g, 0.04, 1e-15) && Near(m0.b, 0.04, 1e-15), "F0: a non-metal reflects 4 percent in every channel regardless of its base colour");
  d8test::Check(Near(mh.r, 0.47, 1e-12) && Near(mh.g, 0.32, 1e-12) && Near(mh.b, 0.12, 1e-12) && Near(mq.r, 0.255, 1e-12) && Near(mq.g, 0.18, 1e-12) && Near(mq.b, 0.08, 1e-12), "F0: metallic 0.5 and 0.25 blend linearly");
  const Rgb3 a = MaterialF0(base, 1.0, 0.0), b = MaterialF0(base, 1.0, 1.0);
  d8test::Check(a.r == 0.9 && b.r == 0.9 && a.g == b.g && a.b == b.b, "F0: a metal ignores the specular control");
  const Rgb3 lo = MaterialF0(base, -3.0, 0.5), hi = MaterialF0(base, 7.0, 0.5);
  d8test::Check(Near(lo.r, 0.04, 1e-15) && Near(hi.r, 0.9, 1e-15), "F0: metallic outside 0..1 clamps");
  d8test::Check(!Near(m0.r, 0.9, 0.1), "F0 negative control: a non-metal does not reflect its base colour");
}

// D8-ENSCAPE-MATERIAL-0006. Statement: a specular control scales the reflectance of non-metals around the default four percent: F0 = 0.08 x specular (0.5 gives 0.04). Hand values: specular 0 -> 0, 0.25 -> 0.02,
// 0.5 -> 0.04, 0.75 -> 0.06, 1 -> 0.08; above 1 clamps to 0.08, below 0 to 0; the base colour does not matter for a non-metal; doubling the specular doubles the reflectance (linear). A metal does not move
// with it. Negative control: an offset instead of a scale (specular 0 -> 0.04) is rejected.
D8_EXTRA_TEST(Sq8OutscapeSpecularScalesNonMetalReflectance) {
  const Rgb3 base{0.3, 0.7, 0.9};
  d8test::Check(Near(MaterialF0(base, 0.0, 0.0).r, 0.0, 1e-15) && Near(MaterialF0(base, 0.0, 0.25).g, 0.02, 1e-15) && Near(MaterialF0(base, 0.0, 0.5).b, 0.04, 1e-15) && Near(MaterialF0(base, 0.0, 0.75).r, 0.06, 1e-15) && Near(MaterialF0(base, 0.0, 1.0).g, 0.08, 1e-15), "specular: 0, 0.25, 0.5, 0.75, 1 give 0, 0.02, 0.04, 0.06, 0.08");
  d8test::Check(Near(MaterialF0(base, 0.0, 5.0).r, 0.08, 1e-15) && MaterialF0(base, 0.0, -1.0).r == 0.0, "specular: values outside 0..1 clamp");
  d8test::Check(Near(MaterialF0(base, 0.0, 0.4).r, 2.0 * MaterialF0(base, 0.0, 0.2).r, 1e-15), "specular: linear (doubling the control doubles the reflectance)");
  d8test::Check(!Near(MaterialF0(base, 0.0, 0.0).r, 0.04, 0.01), "specular negative control: specular 0 does not leave 4 percent");
}

// D8-ENSCAPE-MATERIAL-0009. Statement: a tangent-space normal map perturbs the shading normal (n = 2 c - 1 in the frame of the tangent T, bitangent B and normal N, so the world normal is x T + y B + z N), and the flat
// value (0.5, 0.5, 1) leaves shading unchanged (the world normal is N exactly). Hand values with the frame T = (0, 1, 0), B = (0, 0, 1), N = (1, 0, 0) (right-handed: T x B = N): flat -> (1, 0, 0); the texel (0.8, 0.5, 0.9)
// is n = (0.6, 0, 0.8) -> world 0.6 T + 0.8 N = (0.8, 0.6, 0); the texel (0.5, 0.85, 0.5 + 0.5 * 0.6) is n = (0, 0.7, 0.6)/|.|: |.| = sqrt(0.49 + 0.36) = 0.921954 -> n = (0, 0.759257, 0.650791) -> world (0.650791, 0, 0.759257).
// An 8-bit flat texel (128, 128, 255) is within 0.004 of the unperturbed normal. Every result has unit length. Negative control: the non-flat texels do move the normal away from N.
D8_EXTRA_TEST(Sq8OutscapeTangentSpaceNormalMap) {
  const Vec3d T{0, 1, 0}, B{0, 0, 1}, N{1, 0, 0};
  const Vec3d flat = TangentToWorld(T, B, N, TangentSpaceNormal({0.5, 0.5, 1.0}, 1.0));
  d8test::Check(flat.x == 1.0 && flat.y == 0.0 && flat.z == 0.0, "normal map: the flat texel leaves the normal exactly unchanged");
  const Vec3d a = TangentToWorld(T, B, N, TangentSpaceNormal({0.8, 0.5, 0.9}, 1.0));
  d8test::Check(Near(a.x, 0.8, 1e-12) && Near(a.y, 0.6, 1e-12) && Near(a.z, 0.0, 1e-12), "normal map: texel (0.8, 0.5, 0.9) tilts the normal 0.6 along the tangent");
  const Vec3d b = TangentToWorld(T, B, N, TangentSpaceNormal({0.5, 0.85, 0.8}, 1.0));
  d8test::Check(Near(b.x, 0.6507913734559685, 1e-12) && Near(b.y, 0.0, 1e-12) && Near(b.z, 0.7592566023652966, 1e-12), "normal map: a green tilt moves the normal along the bitangent");
  // a frame that is not axis-aligned (right-handed, orthonormal): T = (1/3, 2/3, 2/3), B = (2/3, 1/3, -2/3), N = T x B = (-2/3, 2/3, -1/3); n = (0.6, 0, 0.8) gives 0.6 T + 0.8 N =
  // (0.2 - 0.533333, 0.4 + 0.533333, 0.4 - 0.266667) = (-1/3, 14/15, 2/15); n = (0, 0.6, 0.8) gives 0.6 B + 0.8 N = (0.4 - 0.533333, 0.2 + 0.533333, -0.4 - 0.266667) = (-2/15, 11/15, -2/3)
  const Vec3d gT{1.0 / 3.0, 2.0 / 3.0, 2.0 / 3.0}, gB{2.0 / 3.0, 1.0 / 3.0, -2.0 / 3.0}, gN{-2.0 / 3.0, 2.0 / 3.0, -1.0 / 3.0};
  const Vec3d g1 = TangentToWorld(gT, gB, gN, TangentSpaceNormal({0.8, 0.5, 0.9}, 1.0)), g2 = TangentToWorld(gT, gB, gN, TangentSpaceNormal({0.5, 0.8, 0.9}, 1.0));
  d8test::Check(Near(g1.x, -1.0 / 3.0, 1e-12) && Near(g1.y, 14.0 / 15.0, 1e-12) && Near(g1.z, 2.0 / 15.0, 1e-12) && Near(g2.x, -2.0 / 15.0, 1e-12) && Near(g2.y, 11.0 / 15.0, 1e-12) && Near(g2.z, -2.0 / 3.0, 1e-12), "normal map: in a general rotated frame every world component mixes T, B and N correctly");
  const Vec3d f8 = TangentToWorld(T, B, N, TangentSpaceNormal({128.0 / 255.0, 128.0 / 255.0, 1.0}, 1.0));
  d8test::Check(Near(f8.x, 1.0, 1e-4) && std::fabs(f8.y) < 0.004 && std::fabs(f8.z) < 0.004, "normal map: an 8-bit flat texel (128, 128, 255) is within 0.004 of flat");
  bool unit = true;
  for (double r : {0.0, 0.3, 0.9}) for (double g : {0.1, 0.5, 1.0}) for (double bl : {0.6, 0.8, 1.0}) {
    const Vec3d w = TangentToWorld(T, B, N, TangentSpaceNormal({r, g, bl}, 1.0));
    if (!Near(w.x * w.x + w.y * w.y + w.z * w.z, 1.0, 1e-12)) unit = false;
  }
  d8test::Check(unit, "normal map: the perturbed normal always has unit length");
  const Vec3d zero = TangentSpaceNormal({0.5, 0.5, 0.5}, 1.0);
  d8test::Check(zero.x == 0.0 && zero.y == 0.0 && zero.z == 1.0, "normal map: a degenerate (zero-length) texel falls back to the flat normal");
  d8test::Check(!Near(a.x, 1.0, 0.1) && !Near(b.x, 1.0, 0.1), "normal map negative control: a non-flat texel does change the normal");
}

// D8-ENSCAPE-MATERIAL-0010. Statement: a normal map strength scales the tilt of the perturbed normal (the tangent of the tilt angle is multiplied by the strength), zero removing it. Hand values for the texel
// (0.8, 0.5, 0.9) = n (0.6, 0, 0.8), tan(tilt) = 0.75: strength 0 -> (0, 0, 1); 0.5 -> tan = 0.375 -> (0.375, 0, 1)/1.068 = (0.3511234, 0, 0.9363292); 1 -> (0.6, 0, 0.8); 2 -> tan = 1.5 -> (1.5, 0, 1)/1.8028 =
// (0.8320503, 0, 0.5547002). A flat texel stays flat at every strength. The ratio z/x of the result is 1/(strength x 0.75) in every case. Negative control: scaling the angle instead of the tangent would give
// strength 0.5 -> 18.435 degrees (0.3162, 0, 0.9487), not 20.556 degrees (0.3511, 0, 0.9363).
D8_EXTRA_TEST(Sq8OutscapeNormalMapStrengthScalesTilt) {
  const Rgb3 tex{0.8, 0.5, 0.9};
  const Vec3d s0 = TangentSpaceNormal(tex, 0.0), s5 = TangentSpaceNormal(tex, 0.5), s1 = TangentSpaceNormal(tex, 1.0), s2 = TangentSpaceNormal(tex, 2.0);
  d8test::Check(s0.x == 0.0 && s0.y == 0.0 && s0.z == 1.0, "normal strength: zero removes the perturbation");
  d8test::Check(Near(s5.x, 0.3511234415883917, 1e-12) && Near(s5.z, 0.9363291775690445, 1e-12), "normal strength: half strength halves the tangent of the tilt");
  d8test::Check(Near(s1.x, 0.6, 1e-12) && Near(s1.z, 0.8, 1e-12) && Near(s2.x, 0.8320502943378437, 1e-12) && Near(s2.z, 0.5547001962252291, 1e-12), "normal strength: strength 1 is the map as authored, strength 2 doubles the tangent of the tilt");
  d8test::Check(Near(s5.x / s5.z, 0.375, 1e-12) && Near(s2.x / s2.z, 1.5, 1e-12), "normal strength: x / z is strength times 0.75");
  const Vec3d flat = TangentSpaceNormal({0.5, 0.5, 1.0}, 3.0);
  d8test::Check(flat.x == 0.0 && flat.y == 0.0 && flat.z == 1.0, "normal strength: a flat texel stays flat at any strength");
  // a tilt along the green axis scales the same way: texel (0.5, 0.8, 0.9) is n = (0, 0.6, 0.8): strength 0.5 -> (0, 0.3, 0.8)/0.854400 = (0, 0.3511234, 0.9363292); strength 2 -> (0, 1.2, 0.8)/1.44222 = (0, 0.8320503, 0.5547002)
  const Vec3d g5 = TangentSpaceNormal({0.5, 0.8, 0.9}, 0.5), g2 = TangentSpaceNormal({0.5, 0.8, 0.9}, 2.0);
  d8test::Check(Near(g5.x, 0.0, 1e-12) && Near(g5.y, 0.3511234415883917, 1e-12) && Near(g5.z, 0.9363291775690445, 1e-12) && Near(g2.y, 0.8320502943378437, 1e-12) && Near(g2.z, 0.5547001962252291, 1e-12), "normal strength: the green tilt scales like the red one");
  // both axes together: texel (0.7, 0.2, 0.9) is n = (0.4, -0.6, 0.8); strength 0.5 -> (0.2, -0.3, 0.8)/0.877496 = (0.2279212, -0.3418817, 0.9116846)
  const Vec3d mix = TangentSpaceNormal({0.7, 0.2, 0.9}, 0.5);
  d8test::Check(Near(mix.x, 0.22792115, 1e-7) && Near(mix.y, -0.34188173, 1e-7) && Near(mix.z, 0.91168461, 1e-7), "normal strength: a tilt along both axes scales as one vector");
  d8test::Check(!Near(s5.x, 0.3162277660168379, 0.01), "normal strength negative control: scaling the angle instead of its tangent gives a different normal");
}

// D8-ENSCAPE-MATERIAL-0013. Statement: texture scale is entered in model units, so a 0.5 m tile repeats twice across a 1 m surface at any zoom: u = position / tile size, wrapped into [0, 1) with the fractional part.
// Hand values: tile 0.5 over the positions 0, 0.25, 0.5, 0.75, 1.0 -> u 0, 0.5, 1, 1.5, 2 -> wrapped 0, 0.5, 0, 0.5, 0; a tile of 2 over 1 m -> u spans 0.5 (a half tile); in millimetre documents the same tile is
// 500 and the same surface 1000 -> u = 2 again; a negative position -0.25 on a 0.5 tile -> u -0.5 -> wrapped 0.5; a tile of 0 or less is refused (NaN). Negative control: dividing by the surface size (position / 1.0)
// would not repeat.
D8_EXTRA_TEST(Sq8OutscapeTextureScaleInModelUnits) {
  d8test::Check(Near(TextureCoordinate(1.0, 0.5), 2.0, 1e-15) && Near(TextureCoordinate(0.25, 0.5), 0.5, 1e-15) && Near(TextureCoordinate(0.75, 0.5), 1.5, 1e-15) && TextureCoordinate(0.0, 0.5) == 0.0, "texture scale: a 0.5 m tile repeats twice over 1 m");
  d8test::Check(Near(WrapRepeat(TextureCoordinate(0.75, 0.5)), 0.5, 1e-15) && Near(WrapRepeat(TextureCoordinate(1.0, 0.5)), 0.0, 1e-15) && Near(WrapRepeat(TextureCoordinate(0.5, 0.5)), 0.0, 1e-15), "texture scale: the coordinate wraps with its fractional part");
  d8test::Check(Near(TextureCoordinate(1.0, 2.0), 0.5, 1e-15) && Near(TextureCoordinate(1000.0, 500.0), 2.0, 1e-15), "texture scale: a 2 m tile covers half over 1 m; in millimetres 500 over 1000 is again 2 repeats");
  d8test::Check(Near(WrapRepeat(TextureCoordinate(-0.25, 0.5)), 0.5, 1e-15), "texture scale: negative positions wrap into [0, 1)");
  d8test::Check(std::isnan(TextureCoordinate(1.0, 0.0)) && std::isnan(TextureCoordinate(1.0, -0.5)), "texture scale: a non-positive tile size is refused");
  d8test::Check(!Near(TextureCoordinate(1.0, 0.5), 1.0, 0.5), "texture scale negative control: the coordinate is not position / surface size");
}

// D8-ENSCAPE-MATERIAL-0021. Statement: a texture alpha channel cuts out parts of a surface, with pixels whose alpha is below the threshold discarded (a pixel exactly at the threshold is kept). Hand values with
// threshold 0.5: alpha 0.49 discarded, 0.5 kept, 0.51 kept, 0 discarded, 1 kept; an 8-bit alpha of 127 (0.498) is discarded while 128 (0.50196) is kept; threshold 0 keeps every pixel (even alpha 0); a threshold
// above 1 discards every pixel (alpha 1 < 1.01). Negative control: a strict greater-than test would discard alpha exactly 0.5.
D8_EXTRA_TEST(Sq8OutscapeAlphaCutoutDiscardsBelowThreshold) {
  d8test::Check(!AlphaCutoutKeeps(0.49, 0.5) && AlphaCutoutKeeps(0.5, 0.5) && AlphaCutoutKeeps(0.51, 0.5) && !AlphaCutoutKeeps(0.0, 0.5) && AlphaCutoutKeeps(1.0, 0.5), "cutout: 0.49 discarded, 0.5 and 0.51 kept, 0 discarded, 1 kept at threshold 0.5");
  d8test::Check(!AlphaCutoutKeeps(127.0 / 255.0, 0.5) && AlphaCutoutKeeps(128.0 / 255.0, 0.5), "cutout: 8-bit alpha 127 is discarded and 128 is kept at threshold 0.5");
  d8test::Check(AlphaCutoutKeeps(0.0, 0.0) && AlphaCutoutKeeps(0.3, 0.0), "cutout: threshold 0 keeps every pixel");
  d8test::Check(!AlphaCutoutKeeps(1.0, 1.01), "cutout: a threshold above 1 discards every pixel");
  d8test::Check(AlphaCutoutKeeps(0.5, 0.5) != (0.5 > 0.5), "cutout negative control: a strict greater-than test would discard alpha exactly at the threshold");
}

// D8-ENSCAPE-MATERIAL-0029. Statement: a rougher surface spreads its highlight over a wider angle, and the highlight width (the half-vector angle at which the GGX distribution falls to half its peak) grows monotonically with
// roughness. Closed form: D(theta) = a^2 / (pi (cos^2 theta (a^2 - 1) + 1)^2); half of the peak 1/(pi a^2) means (1 + cos^2 theta (a^2 - 1))^2 = 2 a^4, i.e. cos^2 theta = (1 - sqrt2 a^2) / (1 - a^2). Hand values: a = 0.04 ->
// 1.4763542 deg, 0.1 -> 3.7086898 deg, 0.25 -> 9.5655181 deg, 0.5 -> 21.8130508 deg, 0.7 -> 39.1127548 deg, 0.84 -> 85.1195302 deg; for a^4 >= 1/2 (a >= 0.8409) the half maximum is never reached inside the hemisphere:
// 90 degrees; a = 0 (a mirror) 0. Perceptual roughness 0.5 (alpha = 0.25) gives 9.5655 degrees. Monotonic: strictly increasing over alpha = 0.01 .. 0.84. Negative control: a width that shrinks with roughness (the reciprocal)
// fails the monotonic sweep.
D8_EXTRA_TEST(Sq8OutscapeHighlightWidthGrowsWithRoughness) {
  const double deg = 180.0 / 3.14159265358979323846;
  d8test::Check(Near(GgxHighlightHalfWidth(0.04) * deg, 1.476354167459681, 1e-6) && Near(GgxHighlightHalfWidth(0.1) * deg, 3.708689753085014, 1e-6) && Near(GgxHighlightHalfWidth(0.25) * deg, 9.56551808731733, 1e-6), "highlight: alpha 0.04, 0.1, 0.25 give 1.4764, 3.7087 and 9.5655 degrees");
  d8test::Check(Near(GgxHighlightHalfWidth(0.5) * deg, 21.813050755382047, 1e-6) && Near(GgxHighlightHalfWidth(0.7) * deg, 39.11275481160759, 1e-6) && Near(GgxHighlightHalfWidth(0.84) * deg, 85.11953015687537, 1e-6), "highlight: alpha 0.5, 0.7, 0.84 give 21.8131, 39.1128 and 85.1195 degrees");
  d8test::Check(Near(GgxHighlightHalfWidth(0.85) * deg, 90.0, 1e-9) && Near(GgxHighlightHalfWidth(1.0) * deg, 90.0, 1e-9) && GgxHighlightHalfWidth(0.0) == 0.0 && GgxHighlightHalfWidth(-1.0) == 0.0, "highlight: past alpha^4 = 1/2 the width is the whole hemisphere, a mirror has none");
  d8test::Check(Near(GgxHighlightHalfWidth(MicrofacetAlpha(1.0, 0.5)) * deg, 9.56551808731733, 1e-6), "highlight: perceptual roughness 0.5 is alpha 0.25 and gives 9.5655 degrees");
  bool increasing = true;
  double prev = 0.0;
  for (int i = 1; i <= 84; ++i) {
    const double w = GgxHighlightHalfWidth(i * 0.01);
    if (!(w > prev)) increasing = false;
    prev = w;
  }
  d8test::Check(increasing, "highlight: the width strictly increases for alpha = 0.01 .. 0.84");
  d8test::Check(GgxHighlightHalfWidth(0.5) > GgxHighlightHalfWidth(0.1) && !(1.0 / GgxHighlightHalfWidth(0.5) > 1.0 / GgxHighlightHalfWidth(0.1)), "highlight negative control: the reciprocal of the width does not grow with roughness");
}

}  // namespace
