#pragma once

// Wave 29 colour-node family: pixel-wise and value-wise maths of compositor and shader nodes, written from public definitions
// (alpha compositing, HSV / HSL / YCbCr conversions, ASC colour decision list, W3C separable blend formulas, Reinhard tone mapping,
// piecewise-linear curves, tangent-space normal mapping). Headless; nothing here changes its input. Images are RGBA, straight (not
// premultiplied) alpha, scene-linear doubles, row-major with row 0 first; pixel i holds data[4i .. 4i+3].
// Every function states its own formula; none claims equality with any other application's image.

#include <cstddef>
#include <vector>

namespace dino8::kernel::colornodes {

struct Image {
  int w = 0, h = 0;
  std::vector<double> data;  // 4 * w * h values
};

struct Rgba {
  double r = 0, g = 0, b = 0, a = 0;
};

struct Curve {
  std::vector<double> x, y;  // control points, x strictly increasing
};

struct Vec3 {
  double x = 0, y = 0, z = 0;
};

enum class ColorModel { Rgb, Hsv, Hsl, YCbCr601, YCbCr709, Yuv };
enum class BlendMode { Mix, Add, Multiply, Screen, Overlay, Subtract, Divide, Difference, Darken, Lighten, Dodge, Burn, SoftLight, LinearLight };
enum class FilterKind { Soften, Sharpen, Laplace, Sobel, Prewitt };
enum class MaskOp { Add, Subtract, Multiply };

// All throw std::invalid_argument for an input listed in the comment; nothing else throws.

// Porter-Duff "over" of fg on bg with fg alpha scaled by clamp(fac, 0, 1). Images must have the same size.
Image AlphaOver(const Image& bg, const Image& fg, double fac);
// w x h image of one colour; w and h at least 1.
Image BlankImage(int w, int h, const Rgba& color);
// Separable blur, per-axis radius in pixels (0 = none), flat or triangular weights, edge pixels repeated. Negative radius is refused.
Image Blur(const Image& img, int radiusX, int radiusY, bool tent);
// Box and ellipse masks over the pixel centres ((x + 0.5) / w, (y + 0.5) / h): value inside (edge inclusive), 0 outside, combined with the input mask.
std::vector<double> BoxMask(int w, int h, double cx, double cy, double sizeX, double sizeY, double rotation, double value, const std::vector<double>& in, MaskOp op);
std::vector<double> EllipseMask(int w, int h, double cx, double cy, double sizeX, double sizeY, double rotation, double value, const std::vector<double>& in, MaskOp op);
// (c - 0.5) * (1 + contrast) + 0.5 + brightness on the colour channels.
Image BrightnessContrast(const Image& img, double brightness, double contrast);
// Lift / gamma / gain: (gain * (c + lift * (1 - c))) ^ (1 / gamma), the base floored at 0; gamma must be positive.
Image ColorBalanceLgg(const Image& img, const Rgba& lift, const Rgba& gamma, const Rgba& gain, double fac);
// ASC colour decision list: max(c * slope + offset, 0) ^ power.
Image ColorBalanceCdl(const Image& img, const Rgba& slope, const Rgba& offset, const Rgba& power, double fac);
// Colour channels to model channels and back (alpha passes through). Hue in turns [0, 1); YCbCr full range with Cb and Cr offset by 0.5; Yuv analog.
Rgba SeparateColor(ColorModel model, const Rgba& c);
Rgba CombineColor(ColorModel model, const Rgba& c);
// Sub-rectangle [x0, x1) x [y0, y1); empty or outside rectangles are refused.
Image Crop(const Image& img, int x0, int y0, int x1, int y1);
// Piecewise-linear curve through its control points, constant outside; at least one point, x strictly increasing, else refused.
double CurveEval(const Curve& curve, double x);
// Per-channel curves: out = curveChannel(curveAll(c)); then lerp from the input by fac.
Image CurvesRgb(const Image& img, const Curve& all, const Curve& cr, const Curve& cg, const Curve& cb, double fac);
// Morphology on all four channels over the (2d + 1)^2 window, edge pixels repeated; d negative is refused.
Image DilateErode(const Image& img, bool erode, int distance);
// 3x3 kernel filters on the colour channels (alpha kept), edge pixels repeated, then lerp from the input by fac.
Image Filter(const Image& img, FilterKind kind, double fac);
Image Flip(const Image& img, bool flipX, bool flipY);
// Per-channel gamma: c > 0 gives c ^ gamma, c <= 0 stays; negative gamma is refused.
Image Gamma(const Image& img, double gamma);
// Hue shift in turns, saturation and value multipliers (saturation result clamped to [0, 1]), then lerp from the input by fac.
Image HueSaturationValue(const Image& img, double hueShift, double saturation, double value, double fac);
// Per selected group, c + (1 - 2c) * fac.
Image InvertColor(const Image& img, bool invertRgb, bool invertAlpha, double fac);
// (v - min) / (max - min); all zero when max equals min; empty stays empty.
std::vector<double> NormalizeValues(const std::vector<double>& v);
// floor(clamp(c, 0, 1) * steps) / steps on the colour channels; steps in [2, 1024] else refused.
Image Posterize(const Image& img, int steps);
// Premultiply (rgb * a) or unpremultiply (rgb / a, rgb 0 where a is 0); alpha unchanged.
Image AlphaConvert(const Image& img, bool premultiply);
// Rec.709 luma into all three colour channels, alpha kept.
Image RgbToBw(const Image& img);
// Replace: a' = alpha[i]; apply: a' = a * alpha[i]. alpha needs one value per pixel.
Image SetAlpha(const Image& img, const std::vector<double>& alpha, bool replace);
// Reinhard global operator: key a, burn-out luminance lwhite. Needs at least one pixel, a > 0 and lwhite > 0.
Image TonemapReinhard(const Image& img, double a, double lwhite);
// Integer shift; a wrapped axis wraps around, an unwrapped one fills with transparent black.
Image Translate(const Image& img, int dx, int dy, bool wrapX, bool wrapY);

// Shader side.
Rgba MixLegacy(BlendMode mode, double fac, const Rgba& a, const Rgba& b, bool clampResult);
// 1 / (1 + exp(-(v - center) * width)).
double SqueezeValue(double v, double width, double center);
// Tangent-space normal map: m = 2c - 1, n = m.x T + m.y B + m.z N with B = sign * (N x T), result normalise(N + (n - N) * strength); zero N or T or negative strength refused.
Vec3 NormalMap(const Rgba& c, const Vec3& normal, const Vec3& tangent, double sign, double strength);
// Checker colour: parity of floor(x s) + floor(y s) + floor(z s), even gives c1, odd gives c2.
Rgba CheckerColor(const Vec3& p, double scale, const Rgba& c1, const Rgba& c2);

}  // namespace dino8::kernel::colornodes
