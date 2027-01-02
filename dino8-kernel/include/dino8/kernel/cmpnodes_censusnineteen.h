#pragma once

// Compositor-node pixel maths, census19 batch: keying, spill, display transform, convolution, directional blur, despeckle, hue correction,
// id mask, level statistics, vector normalisation, pixelation, quarter-turn rotation, nearest scaling, split, switch, depth combine and
// relative-to-pixel conversion. Written from public definitions (Rec. 709 luma and chroma, sRGB transfer function, HSV hexcone, discrete
// convolution, arithmetic mean and population standard deviation). Each function states its own formula and claims nothing about any other
// application's image. Headless; no input is modified. Planes hold `c` interleaved channels per pixel, row-major, row 0 first.
// Every function throws std::invalid_argument for an input listed in its comment; nothing else throws.

#include <vector>

namespace dino8::kernel::cmpnineteen {

struct Plane {
  int w = 0, h = 0, c = 1;
  std::vector<double> d;  // c * w * h values
};

struct Rgb {
  double r = 0, g = 0, b = 0;
};

enum class KeyModel { Rgb, Hsv, YCbCr709 };

// Linear ramp: 0 at or below lo, 1 at or above hi, linear between; hi must exceed lo.
double KeyRamp(double v, double lo, double hi);
// Channel key matte: KeyRamp of the chosen channel (0..2) of the colour in the chosen model (hue in turns; Cb, Cr offset by 0.5).
double ChannelKey(const Rgb& c, KeyModel model, int channel, double lo, double hi);
// Luminance key matte: KeyRamp of Y = 0.2126 R + 0.7152 G + 0.0722 B.
double LuminanceKey(const Rgb& c, double lo, double hi);
// Chroma key matte: distance of (Cb, Cr) (Rec. 709, full range) from the key's; 0 within `tolerance`, rising linearly to 1 over `falloff`
// (falloff 0 gives a hard edge). Negative tolerance or falloff is refused.
double ChromaKey(const Rgb& c, const Rgb& key, double tolerance, double falloff);
// Colour key matte: 0 when the circular hue difference (turns), saturation difference and value difference are all within their
// thresholds (+ 1e-9 slack), else 1. Negative thresholds are refused.
double ColorKey(const Rgb& c, const Rgb& key, double hueTol, double satTol, double valTol);
// Difference key matte: largest absolute RGB difference d; 0 for d <= tolerance, linear to 1 over `falloff` (0 = hard edge).
double DifferenceKey(const Rgb& c, const Rgb& key, double tolerance, double falloff);
// Spill suppression of channel `channel` (0..2): reference = mean (mode 0) or maximum (mode 1) of the other two channels;
// out = c - strength * max(0, c - reference) on that channel only. Negative strength or another mode is refused.
Rgb ColorSpill(const Rgb& c, int channel, int mode, double strength);
// sRGB transfer (IEC 61966-2-1) of one scene-linear value: negatives clamp to 0; no upper clamp.
double LinearToSrgb(double v);
// Same function on the three colour channels of an RGBA pixel array; alpha is untouched.
Plane ConvertToDisplay(const Plane& img);
// Full 3x3 convolution with a row-major kernel (kernel flipped, i.e. true convolution), edge pixels replicated; every channel.
Plane Convolve3x3(const Plane& img, const std::vector<double>& kernel);
// Mean of the n + 1 samples at (x + k dx, y + k dy), k = 0..n, coordinates clamped to the plane; n >= 0.
Plane DirectionalBlur(const Plane& img, int dx, int dy, int n);
// Pixel replaced (all channels) by the mean of its 8 edge-replicated neighbours when any channel differs from that mean by more than threshold.
Plane Despeckle(const Plane& img, double threshold);
// Hue correction in HSV with three cyclic piecewise-linear curves of n >= 2 samples at x = i / n: hue' = hue + (hueCurve(hue) - 0.5),
// saturation' = clamp(sat * satCurve(hue), 0, 1), value' = value * valCurve(hue); result mixed from the input by fac.
Rgb HueCorrect(const Rgb& c, const std::vector<double>& hueCurve, const std::vector<double>& satCurve, const std::vector<double>& valCurve, double fac);
// 1 where the id rounded to the nearest integer equals `index`, else 0 (single-channel plane).
Plane IdMask(const Plane& ids, int index);
// Mean and population standard deviation of one channel (0..3 = R, G, B, Rec. 709 luma of the first three); a plane with fewer than three channels is refused.
struct LevelStats {
  double mean = 0, stddev = 0;
};
LevelStats Levels(const Plane& img, int channel);
// Unit vector of v and the dot product of that unit vector with n; a zero-length v is refused.
struct NormalResult {
  double x = 0, y = 0, z = 0, dot = 0;
};
NormalResult NormalNode(double vx, double vy, double vz, double nx, double ny, double nz);
// Every s x s block (blocks anchored at the top-left, smaller at the right and bottom edges) replaced by its channel-wise mean; s >= 1.
Plane Pixelate(const Plane& img, int s);
// Rotation by `turns` quarter turns clockwise (any integer, taken modulo 4); width and height swap for odd counts.
Plane RotateQuarter(const Plane& img, int turns);
// Nearest-pixel resample to dw x dh: source index floor((2 i + 1) * sw / (2 dw)); both sizes at least 1.
Plane ScaleNearest(const Plane& img, int dw, int dh);
// Split: axis 0 = vertical dividing line, 1 = horizontal one, at fraction pos in [0,1] of the extent; pixel centres before the line take a, others b.
// Planes must have the same size and channel count.
Plane SplitAt(const Plane& a, const Plane& b, int axis, double pos);
// Switch: a when !second, b when second (same size and channels required).
Plane SwitchImage(const Plane& a, const Plane& b, bool second);
// Depth combine: per pixel the colour (4 channels) and depth (1 channel) of b where b's depth is strictly smaller, else of a.
struct DepthResult {
  Plane color, depth;
};
DepthResult DepthCombine(const Plane& ca, const Plane& za, const Plane& cb, const Plane& zb);
// Relative position (0..1 of the extent) to pixels: (rx * w, ry * h); w and h at least 1.
struct PixelPos {
  double x = 0, y = 0;
};
PixelPos RelativeToPixel(double rx, double ry, int w, int h);

}  // namespace dino8::kernel::cmpnineteen
