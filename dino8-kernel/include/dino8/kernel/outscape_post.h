#pragma once

// Outscape post-processing controls: white balance (temperature and tint), vibrance, the display-referred brightness control, the
// shadows and highlights controls, the exposure bias limit, and the lens effects vignette, chromatic aberration and film grain with
// the stack that applies them. Header-only and free of the document model, like outscape_calc.h. Colours are scene-linear Rec.709 RGB
// unless a function says it works on display values (0..1).

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "dino8/kernel/outscape_calc.h"
#include "dino8/kernel/outscape_light.h"
#include "dino8/kernel/outscape_shade.h"

namespace dino8::kernel::outscape {

// ---- White balance ----------------------------------------------------------------------------------------------------
// The temperature setting says what source lights the scene. The reference temperature is the source that already renders as the
// display white, so it changes nothing; any other source is corrected to look like the reference source does.
constexpr double kWhiteBalanceReferenceKelvin = 6500.0;
constexpr double kWhiteBalanceMinKelvin = 2000.0;   // the range of the temperature control (the blackbody fit is good there)
constexpr double kWhiteBalanceMaxKelvin = 12000.0;
constexpr double kWhiteBalanceTintLimit = 1.0;      // the tint control runs from -1 (green) to +1 (magenta)

// Per-channel gains of the white balance stage for a source of `kelvin` and a tint. Temperature: the colour of a blackbody at that
// temperature (BlackbodyRgb) taken relative to its green channel, I = (r/g, 1, b/g); the gains are (I_ref / I) per channel with the
// reference I_ref of kWhiteBalanceReferenceKelvin, so a neutral surface lit by the source comes out as it does under the reference
// source, and the green gain is 1. Warmer sources (lower kelvin) are corrected toward blue, cooler ones toward red. Tint: only the green
// gain changes, by 2^(-tint) with the tint limited to -1..+1 (positive tint removes green, which is the magenta direction, negative
// adds it), so the tint moves the result along the green-magenta axis and leaves the red to blue balance alone. A kelvin below 2000
// or above 12000 counts as the nearest limit; an unknown (NaN) kelvin or tint counts as the reference temperature or zero tint.
inline Rgb3 WhiteBalanceGains(double kelvin, double tint) {
  Rgb3 gain{1.0, 1.0, 1.0};
  if (std::isfinite(kelvin)) {
    const double k = std::min(std::max(kelvin, kWhiteBalanceMinKelvin), kWhiteBalanceMaxKelvin);
    const Rgb3 ill = BlackbodyRgb(k), ref = BlackbodyRgb(kWhiteBalanceReferenceKelvin);
    gain.r = (ref.r / ref.g) / (ill.r / ill.g);
    gain.b = (ref.b / ref.g) / (ill.b / ill.g);
  }
  if (std::isfinite(tint)) gain.g = std::exp2(-std::min(std::max(tint, -kWhiteBalanceTintLimit), kWhiteBalanceTintLimit));
  return gain;
}
inline Rgb3 ApplyWhiteBalance(const Rgb3& c, double kelvin, double tint) {
  const Rgb3 g = WhiteBalanceGains(kelvin, tint);
  return {c.r * g.r, c.g * g.g, c.b * g.b};
}

// ---- Vibrance ---------------------------------------------------------------------------------------------------------
// Vibrance v (limited to -1..1) changes the saturation of a colour by a factor k = 1 + v (1 - s) that is larger for duller colours:
// s = (max - min) / max is the saturation of the colour (0 for grey and black, 1 for a pure primary), and the colour moves along the
// line from its Rec.709 luminance Y = 0.2126 R + 0.7152 G + 0.0722 B, c' = Y + k (c - Y). So a fully saturated colour and every grey
// stay as they are, the luminance is the same at every vibrance, vibrance 0 is the identity, and positive vibrance boosts a dull colour
// by up to a factor 1 + v while a saturated one hardly changes (a negative value mutes dull colours first).
inline Rgb3 ApplyVibrance(const Rgb3& c, double vibrance) {
  const double v = std::isfinite(vibrance) ? std::min(std::max(vibrance, -1.0), 1.0) : 0.0;
  const double hi = std::max(c.r, std::max(c.g, c.b)), lo = std::min(c.r, std::min(c.g, c.b));
  const double s = hi > 0.0 ? (hi - lo) / hi : 0.0;
  const double k = 1.0 + v * (1.0 - s);
  const double y = 0.2126 * c.r + 0.7152 * c.g + 0.0722 * c.b;
  return {y + (c.r - y) * k, y + (c.g - y) * k, y + (c.b - y) * k};
}

// ---- Brightness, shadows and highlights (display-referred, after tone mapping) -------------------------------------------
// Brightness b on a display value x in 0..1: x^(2^-b). The exponent is below 1 for a positive b (lighter) and above 1 for a negative
// one (darker); 0 and 1 are fixed points at every b, so black and the white point of the tone curve do not move, and b = 0 is the
// identity. The input is limited to 0..1 and an unknown b counts as 0.
inline double BrightnessCurve(double x, double brightness) {
  const double v = std::min(1.0, std::max(0.0, x));
  if (!std::isfinite(brightness) || brightness == 0.0) return v;
  return std::pow(v, std::exp2(-brightness));
}
constexpr double kMiddleGreyDisplay = 0.18;
// Shadows s and highlights h (each limited to -1..1) reshape a display value x in 0..1 around the middle grey m = 0.18:
//   x < m:  x + s m u (1 - u),  u = x / m             (positive s lifts the dark regions, negative s deepens them)
//   x > m:  x - h (1 - m) w (1 - w), w = (x - m) / (1 - m)   (positive h darkens the bright regions, negative h brightens them)
// The bumps vanish at 0, at m and at 1, so black, middle grey and white do not move, the shadows control leaves everything from m
// up alone and the highlights control everything from m down; for |s|, |h| <= 1 the curve stays increasing.
inline double ShadowsHighlightsCurve(double x, double shadows, double highlights, double mid = kMiddleGreyDisplay) {
  const double v = std::min(1.0, std::max(0.0, x));
  const double s = std::isfinite(shadows) ? std::min(std::max(shadows, -1.0), 1.0) : 0.0;
  const double h = std::isfinite(highlights) ? std::min(std::max(highlights, -1.0), 1.0) : 0.0;
  if (v < mid) {
    const double u = v / mid;
    return v + s * mid * u * (1.0 - u);
  }
  const double w = (v - mid) / (1.0 - mid);
  return v - h * (1.0 - mid) * w * (1.0 - w);
}

// ---- Exposure bias --------------------------------------------------------------------------------------------------
// The exposure bias slider is limited to +-5 stops (a factor of 32 either way); outside values count as the nearest limit and an
// unknown value as 0.
constexpr double kExposureBiasLimitStops = 5.0;
inline double ClampExposureBias(double stops) {
  if (!std::isfinite(stops)) return 0.0;
  return std::min(std::max(stops, -kExposureBiasLimitStops), kExposureBiasLimitStops);
}
// The exposure scale applied to the scene-linear image: the automatic scale times 2^bias, so the bias stacks on top of automatic
// exposure (each stop doubles the brightness of the metered result) instead of replacing it.
inline double ExposureScaleWithBias(double autoScale, double biasStops) { return autoScale * std::exp2(ClampExposureBias(biasStops)); }

// ---- Lens effects ----------------------------------------------------------------------------------------------------
// Artistic vignette: a pixel (x, y) of a w x h image (pixel centres at x + 1/2) is darkened by the gain 1 - s rn^2, where s is the
// strength limited to 0..1 and rn is the distance of the pixel centre from the middle of the frame in units of the half width and
// half height, rn^2 = (dx^2 + dy^2) / 2 with dx = (x + 1/2 - w/2) / (w/2) and dy likewise, so the corners are at rn = 1 and get the
// gain 1 - s, the middle gets 1, and strength 0 changes nothing.
inline double ArtisticVignetteGain(int x, int y, int w, int h, double strength) {
  if (w < 1 || h < 1) return 1.0;
  const double s = std::isfinite(strength) ? std::min(std::max(strength, 0.0), 1.0) : 0.0;
  const double dx = (x + 0.5 - 0.5 * w) / (0.5 * w), dy = (y + 0.5 - 0.5 * h) / (0.5 * h);
  return 1.0 - s * 0.5 * (dx * dx + dy * dy);
}

// Film grain: a uniform noise in [-1, 1) (mean 0, variance 1/3) from an integer hash of the pixel position and a seed, the same for
// the same pixel and seed every time. The hash: h = x * 0x9E3779B1 xor (y + 0x7F4A7C15) * 0x85EBCA77 xor seed * 0xC2B2AE3D (32 bits), then h ^= h >> 16, h *= 0x7feb352d,
// h ^= h >> 15, h *= 0x846ca68b, h ^= h >> 16 (the "lowbias32" finaliser), and the noise is (h >> 8) / 2^23 - 1.
inline double FilmGrainNoise(int x, int y, uint32_t seed = 0u) {
  uint32_t h = static_cast<uint32_t>(x) * 0x9E3779B1U ^ (static_cast<uint32_t>(y) + 0x7F4A7C15U) * 0x85EBCA77U ^ (seed * 0xC2B2AE3DU);
  h ^= h >> 16;
  h *= 0x7feb352dU;
  h ^= h >> 15;
  h *= 0x846ca68bU;
  h ^= h >> 16;
  return (h >> 8) * (1.0 / 8388608.0) - 1.0;  // 24 random bits: [0, 2) - 1
}
// A pixel value with grain of strength g (limited to 0..1): v (1 + g n) with n the noise above. The multiplier has the mean 1, so the
// average brightness of a flat area is the same with and without grain, its spread is v g / sqrt(3), strength 0 changes nothing and
// a value never turns negative.
inline double ApplyFilmGrain(double v, double strength, int x, int y, uint32_t seed = 0u) {
  const double g = std::isfinite(strength) ? std::min(std::max(strength, 0.0), 1.0) : 0.0;
  if (g == 0.0) return v;
  return v * (1.0 + g * FilmGrainNoise(x, y, seed));
}

// Chromatic aberration of strength a (limited to -0.2..0.2): the red part of the image is magnified about the middle of the frame by
// 1 + a and the blue part by 1 - a (green stays), so red moves outward and blue inward with the distance from the middle (a
// negative strength swaps them) and nothing moves at the middle. The output pixel at p takes red from the source at c + (p - c) /
// (1 + a) and blue from c + (p - c) / (1 - a), c the middle of the frame, in pixel units with pixel centres at i + 1/2.
struct ChromaSource { double rx, ry, bx, by; };
inline ChromaSource ChromaticAberrationSource(int x, int y, int w, int h, double strength) {
  const double a = std::isfinite(strength) ? std::min(std::max(strength, -0.2), 0.2) : 0.0;
  const double cx = 0.5 * w, cy = 0.5 * h, px = x + 0.5, py = y + 0.5;
  return {cx + (px - cx) / (1.0 + a), cy + (py - cy) / (1.0 + a), cx + (px - cx) / (1.0 - a), cy + (py - cy) / (1.0 - a)};
}
// Bilinear sample of one channel of an image (row-major, w x h, pixel centres at i + 1/2, coordinates beyond the first and last centre
// use the edge value) at the continuous position (u, v).
inline double SampleChannelBilinear(const std::vector<double>& plane, int w, int h, double u, double v) {
  const double fu = std::min(std::max(u - 0.5, 0.0), static_cast<double>(w - 1)), fv = std::min(std::max(v - 0.5, 0.0), static_cast<double>(h - 1));
  const int x0 = static_cast<int>(std::floor(fu)), y0 = static_cast<int>(std::floor(fv));
  const int x1 = std::min(x0 + 1, w - 1), y1 = std::min(y0 + 1, h - 1);
  const double tx = fu - x0, ty = fv - y0;
  const double a = plane[static_cast<size_t>(y0) * w + x0] * (1.0 - tx) + plane[static_cast<size_t>(y0) * w + x1] * tx;
  const double b = plane[static_cast<size_t>(y1) * w + x0] * (1.0 - tx) + plane[static_cast<size_t>(y1) * w + x1] * tx;
  return a * (1.0 - ty) + b * ty;
}

// The artistic vignette applied to a scene-linear image (row-major, w x h): every pixel (all three channels) times ArtisticVignetteGain. Strength 0 or less leaves the
// image untouched.
inline void ApplyArtisticVignette(std::vector<Rgb3>* image, int w, int h, double strength) {
  if (!image || w < 1 || h < 1 || image->size() != static_cast<size_t>(w) * static_cast<size_t>(h) || !(strength > 0.0)) return;
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      const double g = ArtisticVignetteGain(x, y, w, h, strength);
      Rgb3& p = (*image)[static_cast<size_t>(y) * w + x];
      p = {p.r * g, p.g * g, p.b * g};
    }
}
// The film grain applied to a scene-linear image: the three channels of a pixel get the same grain (the noise of that pixel position). Strength 0 or less leaves the
// image untouched.
inline void ApplyFilmGrainToImage(std::vector<Rgb3>* image, int w, int h, double strength, uint32_t seed) {
  if (!image || w < 1 || h < 1 || image->size() != static_cast<size_t>(w) * static_cast<size_t>(h) || !(strength > 0.0)) return;
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      Rgb3& p = (*image)[static_cast<size_t>(y) * w + x];
      p = {ApplyFilmGrain(p.r, strength, x, y, seed), ApplyFilmGrain(p.g, strength, x, y, seed), ApplyFilmGrain(p.b, strength, x, y, seed)};
    }
}
// The chromatic aberration applied to a scene-linear image: red and blue of every pixel are read (bilinearly) from the positions ChromaticAberrationSource gives, green
// stays. A strength of 0 returns the image as it is.
inline std::vector<Rgb3> ApplyChromaticAberration(const std::vector<Rgb3>& image, int w, int h, double strength) {
  std::vector<Rgb3> out = image;
  const size_t n = image.size();
  if (w < 1 || h < 1 || n != static_cast<size_t>(w) * static_cast<size_t>(h) || strength == 0.0) return out;
  std::vector<double> rp(n), bp(n);
  for (size_t i = 0; i < n; ++i) { rp[i] = image[i].r; bp[i] = image[i].b; }
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      const ChromaSource s = ChromaticAberrationSource(x, y, w, h, strength);
      Rgb3& p = out[static_cast<size_t>(y) * w + x];
      p.r = SampleChannelBilinear(rp, w, h, s.rx, s.ry);
      p.b = SampleChannelBilinear(bp, w, h, s.bx, s.by);
    }
  return out;
}
// Bloom on the three channels of a scene-linear image, the glow reaching radiusFractionOfHeight x h pixels (so its size follows the image height; a radius of 0 adds the
// glow in place) and starting above `threshold`, scaled by `intensity` (0 or less: nothing).
inline void ApplyBloomToImage(std::vector<Rgb3>* image, int w, int h, double threshold, double intensity, double radiusFractionOfHeight) {
  if (!image || w < 1 || h < 1 || image->size() != static_cast<size_t>(w) * static_cast<size_t>(h) || !(intensity > 0.0)) return;
  const size_t n = image->size();
  std::vector<double> pl[3];
  for (int c = 0; c < 3; ++c) pl[c].resize(n);
  for (size_t i = 0; i < n; ++i) { pl[0][i] = (*image)[i].r; pl[1][i] = (*image)[i].g; pl[2][i] = (*image)[i].b; }
  const double radius = radiusFractionOfHeight * h;
  for (int c = 0; c < 3; ++c) {
    if (!(radius > 0.0)) {
      for (double& v : pl[c]) v += intensity * std::max(v - threshold, 0.0);
    } else {
      BloomAdd(pl[c], w, h, threshold, radius / 3.0, static_cast<int>(std::ceil(radius)), intensity);
    }
  }
  for (size_t i = 0; i < n; ++i) (*image)[i] = {pl[0][i], pl[1][i], pl[2][i]};
}

// The lens effects of one frame. Every strength 0 (or intensity 0) means that effect is off.
struct LensEffects {
  double bloomIntensity = 0.0, bloomThreshold = 1.0, bloomRadiusFractionOfHeight = 0.02;
  double chromaticAberration = 0.0;
  double vignette = 0.0;
  double grain = 0.0;
  uint32_t grainSeed = 0u;
};
// The four effects as stages the lens-effect stage calls (the real ones unless a test puts others in their place).
struct LensStageOps {
  void (*bloom)(std::vector<Rgb3>*, int, int, double, double, double) = &ApplyBloomToImage;
  std::vector<Rgb3> (*aberration)(const std::vector<Rgb3>&, int, int, double) = &ApplyChromaticAberration;
  void (*vignette)(std::vector<Rgb3>*, int, int, double) = &ApplyArtisticVignette;
  void (*grain)(std::vector<Rgb3>*, int, int, double, uint32_t) = &ApplyFilmGrainToImage;
};
// The lens-effect stage on a scene-linear image (row-major pixels, w x h): it runs the effects in this fixed order, every time: bloom (when its intensity is above 0),
// chromatic aberration (when its strength is not 0), vignette (strength above 0), grain (strength above 0); each stage gets the result of the one before and the
// settings of its own effect. An effect that is off is not run at all, so an image with every effect off is returned bit for bit as it is, and so is one whose
// size does not match its buffer or that has no pixels.
inline std::vector<Rgb3> ApplyLensStage(const std::vector<Rgb3>& image, int w, int h, const LensEffects& fx, const LensStageOps& ops) {
  std::vector<Rgb3> out = image;
  if (w < 1 || h < 1 || out.size() != static_cast<size_t>(w) * static_cast<size_t>(h)) return out;
  if (fx.bloomIntensity > 0.0) ops.bloom(&out, w, h, fx.bloomThreshold, fx.bloomIntensity, fx.bloomRadiusFractionOfHeight);
  if (fx.chromaticAberration != 0.0) out = ops.aberration(out, w, h, fx.chromaticAberration);
  if (fx.vignette > 0.0) ops.vignette(&out, w, h, fx.vignette);
  if (fx.grain > 0.0) ops.grain(&out, w, h, fx.grain, fx.grainSeed);
  return out;
}
inline std::vector<Rgb3> ApplyLensEffects(const std::vector<Rgb3>& image, int w, int h, const LensEffects& fx) { return ApplyLensStage(image, w, h, fx, LensStageOps{}); }

}  // namespace dino8::kernel::outscape
