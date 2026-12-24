#include "dino8/kernel/colornodes_sq29.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace dino8::kernel::colornodes {
namespace {

void Need(bool ok, const char* what) {
  if (!ok) throw std::invalid_argument(what);
}

void CheckImage(const Image& img) {
  Need(img.w >= 1 && img.h >= 1, "image size must be at least 1 x 1");
  Need(img.data.size() == static_cast<std::size_t>(img.w) * static_cast<std::size_t>(img.h) * 4, "image data does not match its size");
}

Image Like(const Image& img) {
  Image out;
  out.w = img.w;
  out.h = img.h;
  out.data.assign(img.data.size(), 0.0);
  return out;
}

double Clamp01(double v) { return std::min(1.0, std::max(0.0, v)); }
double Lerp(double a, double b, double t) { return a + (b - a) * t; }
double Luma709(double r, double g, double b) { return 0.2126 * r + 0.7152 * g + 0.0722 * b; }
int ClampIndex(int i, int n) { return std::min(std::max(i, 0), n - 1); }

struct Hsx {
  double h, s, x;
};

double HueOf(double mx, double d, double r, double g, double b) {
  double h = 0.0;
  if (d != 0.0) {
    if (mx == r) h = (g - b) / d;
    else if (mx == g) h = (b - r) / d + 2.0;
    else h = (r - g) / d + 4.0;
  }
  h /= 6.0;
  return h < 0.0 ? h + 1.0 : h;
}

Hsx RgbToHsv(double r, double g, double b) {
  const double mx = std::max(r, std::max(g, b)), mn = std::min(r, std::min(g, b)), d = mx - mn;
  return {HueOf(mx, d, r, g, b), mx > 0.0 ? d / mx : 0.0, mx};
}

Hsx RgbToHsl(double r, double g, double b) {
  const double mx = std::max(r, std::max(g, b)), mn = std::min(r, std::min(g, b)), d = mx - mn, l = (mx + mn) / 2.0;
  return {HueOf(mx, d, r, g, b), d == 0.0 ? 0.0 : d / (1.0 - std::fabs(2.0 * l - 1.0)), l};
}

// chroma c, hue in turns, offset m: the sector colour of the hexagon
Rgba FromChroma(double h, double c, double m) {
  const double h6 = (h - std::floor(h)) * 6.0;
  const int sector = static_cast<int>(h6);  // 0..5 (6 only when rounding lifts a hue just below 0 to 1: the last case then)
  const double f = h6 - sector;
  const double x = (sector & 1) == 0 ? c * f : c * (1.0 - f);
  double r = 0, g = 0, b = 0;
  switch (sector) {
    case 0: r = c; g = x; break;
    case 1: r = x; g = c; break;
    case 2: g = c; b = x; break;
    case 3: g = x; b = c; break;
    case 4: r = x; b = c; break;
    default: r = c; b = x; break;
  }
  return Rgba{r + m, g + m, b + m};
}

Rgba HsvToRgb(double h, double s, double v) { return FromChroma(h, v * s, v - v * s); }
Rgba HslToRgb(double h, double s, double l) {
  const double c = (1.0 - std::fabs(2.0 * l - 1.0)) * s;
  return FromChroma(h, c, l - c / 2.0);
}

void KrKb(ColorModel m, double* kr, double* kb) {
  if (m == ColorModel::YCbCr709) {
    *kr = 0.2126;
    *kb = 0.0722;
  } else {
    *kr = 0.299;
    *kb = 0.114;
  }
}

double ApplyCurveChannel(const Curve& all, const Curve& ch, double v) { return CurveEval(ch, CurveEval(all, v)); }

std::vector<double> MaskCombine(const std::vector<double>& in, const std::vector<double>& m, MaskOp op) {
  std::vector<double> out(m.size());
  for (std::size_t i = 0; i < m.size(); ++i) {
    if (op == MaskOp::Add) out.at(i) = std::min(in[i] + m[i], 1.0);
    else if (op == MaskOp::Subtract) out.at(i) = std::max(in[i] - m[i], 0.0);
    else out.at(i) = in[i] * m[i];
  }
  return out;
}

// shared walk of the box and ellipse masks: the shape test gets the rotated offset from the centre
template <typename Inside>
std::vector<double> ShapeMask(int w, int h, double cx, double cy, double rotation, double value, const std::vector<double>& in, MaskOp op, Inside inside) {
  Need(w >= 1 && h >= 1, "mask size must be at least 1 x 1");
  Need(in.size() == static_cast<std::size_t>(w) * static_cast<std::size_t>(h), "input mask does not match the size");
  const double cs = std::cos(rotation), sn = std::sin(rotation);
  std::vector<double> m(in.size());
  for (int y = 0; y < h; ++y) {
    for (int x = 0; x < w; ++x) {
      const double dx = (x + 0.5) / w - cx, dy = (y + 0.5) / h - cy;
      m.at(static_cast<std::size_t>(y) * w + x) = inside(dx * cs + dy * sn, -dx * sn + dy * cs) ? value : 0.0;
    }
  }
  return MaskCombine(in, m, op);
}

std::vector<double> Weights(int radius, bool tent) {
  std::vector<double> wgt;
  double sum = 0.0;
  for (int i = -radius; i <= radius; ++i) {
    const double v = tent ? static_cast<double>(radius + 1 - std::abs(i)) : 1.0;
    wgt.push_back(v);
    sum += v;
  }
  for (double& v : wgt) v /= sum;
  return wgt;
}

}  // namespace

Image AlphaOver(const Image& bg, const Image& fg, double fac) {
  CheckImage(bg);
  CheckImage(fg);
  Need(bg.w == fg.w && bg.h == fg.h, "images differ in size");
  const double k = Clamp01(fac);
  Image out = Like(bg);
  for (std::size_t i = 0; i < bg.data.size(); i += 4) {
    const double fa = fg.data[i + 3] * k, ba = bg.data[i + 3];
    const double ao = fa + ba * (1.0 - fa);
    if (ao <= 0.0) continue;
    out.data[i + 3] = ao;
    for (int c = 0; c < 3; ++c) out.data[i + c] = (fg.data[i + c] * fa + bg.data[i + c] * ba * (1.0 - fa)) / ao;
  }
  return out;
}

Image BlankImage(int w, int h, const Rgba& color) {
  Need(w >= 1 && h >= 1, "image size must be at least 1 x 1");
  Image out;
  out.w = w;
  out.h = h;
  out.data.resize(static_cast<std::size_t>(w) * static_cast<std::size_t>(h) * 4);
  for (std::size_t i = 0; i < out.data.size(); i += 4) {
    out.data[i] = color.r;
    out.data[i + 1] = color.g;
    out.data[i + 2] = color.b;
    out.data[i + 3] = color.a;
  }
  return out;
}

Image Blur(const Image& img, int radiusX, int radiusY, bool tent) {
  CheckImage(img);
  Need(radiusX >= 0 && radiusY >= 0, "blur radius must not be negative");
  const std::vector<double> wx = Weights(radiusX, tent), wy = Weights(radiusY, tent);
  Image tmp = Like(img), out = Like(img);
  for (int y = 0; y < img.h; ++y) {
    for (int x = 0; x < img.w; ++x) {
      for (int c = 0; c < 4; ++c) {
        double s = 0.0;
        for (int k = -radiusX; k <= radiusX; ++k) s += wx[static_cast<std::size_t>(k + radiusX)] * img.data.at(4 * (static_cast<std::size_t>(y) * img.w + ClampIndex(x + k, img.w)) + c);
        tmp.data.at(4 * (static_cast<std::size_t>(y) * img.w + x) + c) = s;
      }
    }
  }
  for (int y = 0; y < img.h; ++y) {
    for (int x = 0; x < img.w; ++x) {
      for (int c = 0; c < 4; ++c) {
        double s = 0.0;
        for (int k = -radiusY; k <= radiusY; ++k) s += wy[static_cast<std::size_t>(k + radiusY)] * tmp.data.at(4 * (static_cast<std::size_t>(ClampIndex(y + k, img.h)) * img.w + x) + c);
        out.data.at(4 * (static_cast<std::size_t>(y) * img.w + x) + c) = s;
      }
    }
  }
  return out;
}

std::vector<double> BoxMask(int w, int h, double cx, double cy, double sizeX, double sizeY, double rotation, double value, const std::vector<double>& in, MaskOp op) {
  Need(sizeX > 0.0 && sizeY > 0.0, "mask size must be positive");
  const double hx = sizeX / 2.0, hy = sizeY / 2.0;
  return ShapeMask(w, h, cx, cy, rotation, value, in, op, [hx, hy](double lx, double ly) { return std::fabs(lx) <= hx && std::fabs(ly) <= hy; });
}

std::vector<double> EllipseMask(int w, int h, double cx, double cy, double sizeX, double sizeY, double rotation, double value, const std::vector<double>& in, MaskOp op) {
  Need(sizeX > 0.0 && sizeY > 0.0, "mask size must be positive");
  const double hx = sizeX / 2.0, hy = sizeY / 2.0;
  return ShapeMask(w, h, cx, cy, rotation, value, in, op, [hx, hy](double lx, double ly) { return (lx / hx) * (lx / hx) + (ly / hy) * (ly / hy) <= 1.0; });
}

Image BrightnessContrast(const Image& img, double brightness, double contrast) {
  CheckImage(img);
  Image out = img;
  for (std::size_t i = 0; i < out.data.size(); i += 4)
    for (int c = 0; c < 3; ++c) out.data[i + c] = (img.data[i + c] - 0.5) * (1.0 + contrast) + 0.5 + brightness;
  return out;
}

Image ColorBalanceLgg(const Image& img, const Rgba& lift, const Rgba& gamma, const Rgba& gain, double fac) {
  CheckImage(img);
  Need(gamma.r > 0.0 && gamma.g > 0.0 && gamma.b > 0.0, "gamma must be positive");
  const double l[3] = {lift.r, lift.g, lift.b}, gm[3] = {gamma.r, gamma.g, gamma.b}, gn[3] = {gain.r, gain.g, gain.b};
  Image out = img;
  for (std::size_t i = 0; i < out.data.size(); i += 4) {
    for (int c = 0; c < 3; ++c) {
      const double v = img.data[i + c];
      const double base = std::max(gn[c] * (v + l[c] * (1.0 - v)), 0.0);
      out.data[i + c] = Lerp(v, std::pow(base, 1.0 / gm[c]), fac);
    }
  }
  return out;
}

Image ColorBalanceCdl(const Image& img, const Rgba& slope, const Rgba& offset, const Rgba& power, double fac) {
  CheckImage(img);
  const double s[3] = {slope.r, slope.g, slope.b}, o[3] = {offset.r, offset.g, offset.b}, p[3] = {power.r, power.g, power.b};
  Image out = img;
  for (std::size_t i = 0; i < out.data.size(); i += 4) {
    for (int c = 0; c < 3; ++c) {
      const double v = img.data[i + c];
      out.data[i + c] = Lerp(v, std::pow(std::max(v * s[c] + o[c], 0.0), p[c]), fac);
    }
  }
  return out;
}

Rgba SeparateColor(ColorModel model, const Rgba& c) {
  if (model == ColorModel::Hsv) {
    const Hsx v = RgbToHsv(c.r, c.g, c.b);
    return {v.h, v.s, v.x, c.a};
  }
  if (model == ColorModel::Hsl) {
    const Hsx v = RgbToHsl(c.r, c.g, c.b);
    return {v.h, v.s, v.x, c.a};
  }
  if (model == ColorModel::Yuv) {
    const double y = 0.299 * c.r + 0.587 * c.g + 0.114 * c.b;
    return {y, 0.492 * (c.b - y), 0.877 * (c.r - y), c.a};
  }
  if (model == ColorModel::Rgb) return c;
  double kr, kb;
  KrKb(model, &kr, &kb);
  const double y = kr * c.r + (1.0 - kr - kb) * c.g + kb * c.b;
  return {y, 0.5 + (c.b - y) / (2.0 * (1.0 - kb)), 0.5 + (c.r - y) / (2.0 * (1.0 - kr)), c.a};
}

Rgba CombineColor(ColorModel model, const Rgba& c) {
  if (model == ColorModel::Hsv || model == ColorModel::Hsl) {
    Rgba o = model == ColorModel::Hsv ? HsvToRgb(c.r, c.g, c.b) : HslToRgb(c.r, c.g, c.b);
    o.a = c.a;
    return o;
  }
  if (model == ColorModel::Yuv) {
    const double r = c.r + c.b / 0.877, b = c.r + c.g / 0.492;
    return {r, (c.r - 0.299 * r - 0.114 * b) / 0.587, b, c.a};
  }
  if (model == ColorModel::Rgb) return c;
  double kr, kb;
  KrKb(model, &kr, &kb);
  const double r = c.r + 2.0 * (1.0 - kr) * (c.b - 0.5), b = c.r + 2.0 * (1.0 - kb) * (c.g - 0.5);
  return {r, (c.r - kr * r - kb * b) / (1.0 - kr - kb), b, c.a};
}

Image Crop(const Image& img, int x0, int y0, int x1, int y1) {
  CheckImage(img);
  Need(x0 >= 0 && y0 >= 0 && x1 <= img.w && y1 <= img.h && x0 < x1 && y0 < y1, "crop rectangle is empty or outside the image");
  Image out;
  out.w = x1 - x0;
  out.h = y1 - y0;
  for (int y = y0; y < y1; ++y) {
    const auto first = img.data.begin() + static_cast<std::ptrdiff_t>(4 * (static_cast<std::size_t>(y) * img.w + x0));
    out.data.insert(out.data.end(), first, first + 4 * (x1 - x0));
  }
  return out;
}

double CurveEval(const Curve& curve, double x) {
  const std::size_t n = curve.x.size();
  Need(n >= 1 && curve.y.size() == n, "a curve needs matching control point lists");
  for (std::size_t i = 1; i < n; ++i) Need(curve.x[i] > curve.x[i - 1], "curve x values must be strictly increasing");
  if (x <= curve.x[0]) return curve.y[0];
  if (x >= curve.x[n - 1]) return curve.y[n - 1];
  const std::size_t i = static_cast<std::size_t>(std::lower_bound(curve.x.begin(), curve.x.end(), x) - curve.x.begin());
  return Lerp(curve.y.at(i - 1), curve.y.at(i), (x - curve.x.at(i - 1)) / (curve.x.at(i) - curve.x.at(i - 1)));
}

Image CurvesRgb(const Image& img, const Curve& all, const Curve& cr, const Curve& cg, const Curve& cb, double fac) {
  CheckImage(img);
  const Curve* const ch[] = {&cr, &cg, &cb};
  Image out = img;
  for (std::size_t i = 0; i < out.data.size(); i += 4)
    for (int c = 0; c < 3; ++c) out.data[i + c] = Lerp(img.data[i + c], ApplyCurveChannel(all, *ch[c], img.data[i + c]), fac);
  return out;
}

Image DilateErode(const Image& img, bool erode, int distance) {
  CheckImage(img);
  Need(distance >= 0, "distance must not be negative");
  Image out = Like(img);
  for (int y = 0; y < img.h; ++y) {
    for (int x = 0; x < img.w; ++x) {
      for (int c = 0; c < 4; ++c) {
        double best = img.data.at(4 * (static_cast<std::size_t>(y) * img.w + x) + c);
        for (int j = -distance; j <= distance; ++j) {
          for (int i = -distance; i <= distance; ++i) {
            const double v = img.data.at(4 * (static_cast<std::size_t>(ClampIndex(y + j, img.h)) * img.w + ClampIndex(x + i, img.w)) + c);
            best = erode ? std::min(best, v) : std::max(best, v);
          }
        }
        out.data.at(4 * (static_cast<std::size_t>(y) * img.w + x) + c) = best;
      }
    }
  }
  return out;
}

Image Filter(const Image& img, FilterKind kind, double fac) {
  CheckImage(img);
  static const double kSoften[9] = {1 / 16.0, 2 / 16.0, 1 / 16.0, 2 / 16.0, 4 / 16.0, 2 / 16.0, 1 / 16.0, 2 / 16.0, 1 / 16.0};
  static const double kSharpen[9] = {0, -1, 0, -1, 5, -1, 0, -1, 0};
  static const double kLaplace[9] = {-1, -1, -1, -1, 8, -1, -1, -1, -1};
  static const double kSobelX[9] = {-1, 0, 1, -2, 0, 2, -1, 0, 1}, kSobelY[9] = {-1, -2, -1, 0, 0, 0, 1, 2, 1};
  static const double kPrewittX[9] = {-1, 0, 1, -1, 0, 1, -1, 0, 1}, kPrewittY[9] = {-1, -1, -1, 0, 0, 0, 1, 1, 1};
  const bool gradient = kind == FilterKind::Sobel || kind == FilterKind::Prewitt;
  const double* kx = kind == FilterKind::Soften ? kSoften : kind == FilterKind::Sharpen ? kSharpen : kind == FilterKind::Laplace ? kLaplace : kind == FilterKind::Sobel ? kSobelX : kPrewittX;
  const double* ky = kind == FilterKind::Sobel ? kSobelY : kPrewittY;
  Image out = img;
  for (int y = 0; y < img.h; ++y) {
    for (int x = 0; x < img.w; ++x) {
      for (int c = 0; c < 3; ++c) {
        double gx = 0.0, gy = 0.0;
        for (int j = 0; j < 3; ++j) {
          for (int i = 0; i < 3; ++i) {
            const double v = img.data[4 * (static_cast<std::size_t>(ClampIndex(y + j - 1, img.h)) * img.w + ClampIndex(x + i - 1, img.w)) + c];
            gx += kx[3 * j + i] * v;
            gy += ky[3 * j + i] * v;
          }
        }
        const std::size_t at = 4 * (static_cast<std::size_t>(y) * img.w + x) + c;
        out.data[at] = Lerp(img.data[at], gradient ? std::sqrt(gx * gx + gy * gy) : gx, fac);
      }
    }
  }
  return out;
}

Image Flip(const Image& img, bool flipX, bool flipY) {
  CheckImage(img);
  Image out = Like(img);
  for (int y = 0; y < img.h; ++y) {
    for (int x = 0; x < img.w; ++x) {
      const int sx = flipX ? img.w - 1 - x : x, sy = flipY ? img.h - 1 - y : y;
      for (int c = 0; c < 4; ++c) out.data.at(4 * (static_cast<std::size_t>(y) * img.w + x) + c) = img.data.at(4 * (static_cast<std::size_t>(sy) * img.w + sx) + c);
    }
  }
  return out;
}

Image Gamma(const Image& img, double gamma) {
  CheckImage(img);
  Need(gamma >= 0.0, "gamma must not be negative");
  Image out = img;
  for (std::size_t i = 0; i < out.data.size(); i += 4)
    for (int c = 0; c < 3; ++c)
      if (img.data[i + c] > 0.0) out.data[i + c] = std::pow(img.data[i + c], gamma);
  return out;
}

Image HueSaturationValue(const Image& img, double hueShift, double saturation, double value, double fac) {
  CheckImage(img);
  Image out = img;
  for (std::size_t i = 0; i < out.data.size(); i += 4) {
    const Hsx v = RgbToHsv(img.data[i], img.data[i + 1], img.data[i + 2]);
    const Rgba c = HsvToRgb(v.h + hueShift, Clamp01(v.s * saturation), v.x * value);
    out.data[i] = Lerp(img.data[i], c.r, fac);
    out.data[i + 1] = Lerp(img.data[i + 1], c.g, fac);
    out.data[i + 2] = Lerp(img.data[i + 2], c.b, fac);
  }
  return out;
}

Image InvertColor(const Image& img, bool invertRgb, bool invertAlpha, double fac) {
  CheckImage(img);
  Image out = img;
  for (std::size_t i = 0; i < out.data.size(); i += 4) {
    for (int c = 0; c < 4; ++c) {
      if (c < 3 ? invertRgb : invertAlpha) out.data[i + c] = img.data[i + c] + (1.0 - 2.0 * img.data[i + c]) * fac;
    }
  }
  return out;
}

std::vector<double> NormalizeValues(const std::vector<double>& v) {
  std::vector<double> out(v.size(), 0.0);
  double mn = std::numeric_limits<double>::infinity(), mx = -std::numeric_limits<double>::infinity();
  for (double x : v) {
    mn = std::min(mn, x);
    mx = std::max(mx, x);
  }
  if (!(mx > mn)) return out;  // empty list (inf, -inf) or all values equal
  for (std::size_t i = 0; i < v.size(); ++i) out[i] = (v[i] - mn) / (mx - mn);
  return out;
}

Image Posterize(const Image& img, int steps) {
  CheckImage(img);
  Need(steps >= 2 && steps <= 1024, "steps must be between 2 and 1024");
  Image out = img;
  for (std::size_t i = 0; i < out.data.size(); i += 4)
    for (int c = 0; c < 3; ++c) out.data[i + c] = std::floor(Clamp01(img.data[i + c]) * steps) / steps;
  return out;
}

Image AlphaConvert(const Image& img, bool premultiply) {
  CheckImage(img);
  Image out = img;
  for (std::size_t i = 0; i < out.data.size(); i += 4) {
    const double a = img.data[i + 3];
    for (int c = 0; c < 3; ++c) out.data[i + c] = premultiply ? img.data[i + c] * a : (a > 0.0 ? img.data[i + c] / a : 0.0);
  }
  return out;
}

Image RgbToBw(const Image& img) {
  CheckImage(img);
  Image out = img;
  for (std::size_t i = 0; i < out.data.size(); i += 4) {
    const double y = Luma709(img.data[i], img.data[i + 1], img.data[i + 2]);
    out.data[i] = out.data[i + 1] = out.data[i + 2] = y;
  }
  return out;
}

Image SetAlpha(const Image& img, const std::vector<double>& alpha, bool replace) {
  CheckImage(img);
  Need(alpha.size() == img.data.size() / 4, "alpha needs one value per pixel");
  Image out = img;
  for (std::size_t i = 0; i < alpha.size(); ++i) out.data.at(4 * i + 3) = replace ? alpha.at(i) : img.data.at(4 * i + 3) * alpha.at(i);
  return out;
}

Image TonemapReinhard(const Image& img, double a, double lwhite) {
  CheckImage(img);
  Need(a > 0.0 && lwhite > 0.0, "key and white point must be positive");
  const std::size_t n = img.data.size() / 4;
  double logSum = 0.0;
  for (std::size_t i = 0; i < n; ++i) logSum += std::log(1e-6 + std::max(Luma709(img.data[4 * i], img.data[4 * i + 1], img.data[4 * i + 2]), 0.0));
  const double scale = a / std::exp(logSum / static_cast<double>(n));
  Image out = img;
  for (std::size_t i = 0; i < n; ++i) {
    const double lm = scale * std::max(Luma709(img.data[4 * i], img.data[4 * i + 1], img.data[4 * i + 2]), 0.0);
    const double k = scale * (1.0 + lm / (lwhite * lwhite)) / (1.0 + lm);
    for (int c = 0; c < 3; ++c) out.data[4 * i + c] = img.data[4 * i + c] * k;
  }
  return out;
}

Image Translate(const Image& img, int dx, int dy, bool wrapX, bool wrapY) {
  CheckImage(img);
  Image out = Like(img);
  for (int y = 0; y < img.h; ++y) {
    for (int x = 0; x < img.w; ++x) {
      int sx = x - dx, sy = y - dy;
      if (wrapX) sx = ((sx % img.w) + img.w) % img.w;
      if (wrapY) sy = ((sy % img.h) + img.h) % img.h;
      if (sx < 0 || sx >= img.w || sy < 0 || sy >= img.h) continue;
      for (int c = 0; c < 4; ++c) out.data.at(4 * (static_cast<std::size_t>(y) * img.w + x) + c) = img.data.at(4 * (static_cast<std::size_t>(sy) * img.w + sx) + c);
    }
  }
  return out;
}

namespace {

double BlendChannel(BlendMode mode, double a, double b) {
  switch (mode) {
    case BlendMode::Mix: return b;
    case BlendMode::Add: return a + b;
    case BlendMode::Multiply: return a * b;
    case BlendMode::Screen: return 1.0 - (1.0 - a) * (1.0 - b);
    case BlendMode::Overlay: return a <= 0.5 ? 2.0 * a * b : 1.0 - 2.0 * (1.0 - a) * (1.0 - b);
    case BlendMode::Subtract: return a - b;
    case BlendMode::Divide: return b != 0.0 ? a / b : 0.0;
    case BlendMode::Difference: return std::fabs(a - b);
    case BlendMode::Darken: return std::min(a, b);
    case BlendMode::Lighten: return std::max(a, b);
    case BlendMode::Dodge: return a == 0.0 ? 0.0 : (b >= 1.0 ? 1.0 : std::min(1.0, a / (1.0 - b)));
    case BlendMode::Burn: return a >= 1.0 ? 1.0 : (b <= 0.0 ? 0.0 : 1.0 - std::min(1.0, (1.0 - a) / b));
    case BlendMode::SoftLight: {
      if (b <= 0.5) return a - (1.0 - 2.0 * b) * a * (1.0 - a);
      const double d = a <= 0.25 ? ((16.0 * a - 12.0) * a + 4.0) * a : std::sqrt(a);
      return a + (2.0 * b - 1.0) * (d - a);
    }
    default: return a + 2.0 * b - 1.0;  // LinearLight
  }
}

}  // namespace

Rgba MixLegacy(BlendMode mode, double fac, const Rgba& a, const Rgba& b, bool clampResult) {
  const double k = Clamp01(fac);
  const double in[3] = {a.r, a.g, a.b}, other[3] = {b.r, b.g, b.b};
  double o[3];
  for (int c = 0; c < 3; ++c) {
    o[c] = Lerp(in[c], BlendChannel(mode, in[c], other[c]), k);
    if (clampResult) o[c] = Clamp01(o[c]);
  }
  return {o[0], o[1], o[2], a.a};
}

double SqueezeValue(double v, double width, double center) { return 1.0 / (1.0 + std::exp(-(v - center) * width)); }

Vec3 NormalMap(const Rgba& c, const Vec3& normal, const Vec3& tangent, double sign, double strength) {
  Need(strength >= 0.0, "strength must not be negative");
  const double nl = std::sqrt(normal.x * normal.x + normal.y * normal.y + normal.z * normal.z);
  const double tl = std::sqrt(tangent.x * tangent.x + tangent.y * tangent.y + tangent.z * tangent.z);
  const Vec3 n{normal.x / nl, normal.y / nl, normal.z / nl}, t{tangent.x / tl, tangent.y / tl, tangent.z / tl};
  const Vec3 b{sign * (n.y * t.z - n.z * t.y), sign * (n.z * t.x - n.x * t.z), sign * (n.x * t.y - n.y * t.x)};
  const double mx = 2.0 * c.r - 1.0, my = 2.0 * c.g - 1.0, mz = 2.0 * c.b - 1.0;
  const Vec3 d{mx * t.x + my * b.x + mz * n.x, mx * t.y + my * b.y + mz * n.y, mx * t.z + my * b.z + mz * n.z};
  const Vec3 r{n.x + (d.x - n.x) * strength, n.y + (d.y - n.y) * strength, n.z + (d.z - n.z) * strength};
  const double rl = std::sqrt(r.x * r.x + r.y * r.y + r.z * r.z);
  // a zero normal or tangent leaves NaN here, so one check refuses it together with a result that cancels to zero length
  Need(rl > 0.0, "the normal and tangent must be non-zero and the perturbed normal must not cancel to zero");
  return {r.x / rl, r.y / rl, r.z / rl};
}

Rgba CheckerColor(const Vec3& p, double scale, const Rgba& c1, const Rgba& c2) {
  const long long cells = static_cast<long long>(std::floor(p.x * scale)) ^ static_cast<long long>(std::floor(p.y * scale)) ^ static_cast<long long>(std::floor(p.z * scale));
  return (cells & 1) == 0 ? c1 : c2;  // the low bit of the xor is the parity of the sum
}

}  // namespace dino8::kernel::colornodes
