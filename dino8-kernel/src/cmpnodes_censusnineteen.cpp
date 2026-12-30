#include "dino8/kernel/cmpnodes_censusnineteen.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>

namespace dino8::kernel::cmpnineteen {

namespace {

constexpr double kSlack = 1e-9;

void Require(bool ok, const char* what) {
  if (!ok) throw std::invalid_argument(what);
}

void CheckPlane(const Plane& p) {
  Require(p.w >= 1 && p.h >= 1 && p.c >= 1, "plane size");
  Require(p.d.size() == static_cast<std::size_t>(p.w) * static_cast<std::size_t>(p.h) * static_cast<std::size_t>(p.c), "plane data");
}

Plane Blank(int w, int h, int c) {
  Plane o;
  o.w = w;
  o.h = h;
  o.c = c;
  o.d.assign(static_cast<std::size_t>(w) * h * c, 0.0);
  return o;
}

double At(const Plane& p, int x, int y, int ch) {
  x = std::min(std::max(x, 0), p.w - 1);
  y = std::min(std::max(y, 0), p.h - 1);
  return p.d[(static_cast<std::size_t>(y) * p.w + x) * p.c + ch];
}

double& Ref(Plane& p, int x, int y, int ch) { return p.d[(static_cast<std::size_t>(y) * p.w + x) * p.c + ch]; }

void SameShape(const Plane& a, const Plane& b) {
  CheckPlane(a);
  CheckPlane(b);
  Require(a.w == b.w && a.h == b.h && a.c == b.c, "planes differ in shape");
}

double Luma(const Rgb& c) { return 0.2126 * c.r + 0.7152 * c.g + 0.0722 * c.b; }

struct Hsv {
  double h, s, v;
};

Hsv ToHsv(const Rgb& c) {
  const double mx = std::max(c.r, std::max(c.g, c.b));
  const double mn = std::min(c.r, std::min(c.g, c.b));
  const double d = mx - mn;
  Hsv o{0.0, 0.0, mx};
  if (mx > 0.0) o.s = d / mx;
  if (d > 0.0) {
    double h;
    if (mx == c.r)
      h = (c.g - c.b) / d;
    else if (mx == c.g)
      h = 2.0 + (c.b - c.r) / d;
    else
      h = 4.0 + (c.r - c.g) / d;
    h /= 6.0;
    if (h < 0.0) h += 1.0;
    o.h = h;
  }
  return o;
}

Rgb FromHsv(const Hsv& c) {
  const double h6 = (c.h - std::floor(c.h)) * 6.0;
  const int i = static_cast<int>(std::floor(h6)) % 6;
  const double f = h6 - std::floor(h6);
  const double p = c.v * (1.0 - c.s);
  const double q = c.v * (1.0 - c.s * f);
  const double t = c.v * (1.0 - c.s * (1.0 - f));
  switch (i) {
    case 0: return {c.v, t, p};
    case 1: return {q, c.v, p};
    case 2: return {p, c.v, t};
    case 3: return {p, q, c.v};
    case 4: return {t, p, c.v};
    default: return {c.v, p, q};
  }
}

void ChromaOf(const Rgb& c, double& cb, double& cr) {
  const double y = Luma(c);
  cb = (c.b - y) / 1.8556;
  cr = (c.r - y) / 1.5748;
}

double Ramp2(double d, double tolerance, double falloff) {
  Require(tolerance >= 0.0 && falloff >= 0.0, "negative tolerance or falloff");
  if (falloff == 0.0) return d > tolerance ? 1.0 : 0.0;
  return std::min(std::max((d - tolerance) / falloff, 0.0), 1.0);
}

double CyclicCurve(const std::vector<double>& y, double x) {
  Require(y.size() >= 2, "curve needs two samples");
  const double n = static_cast<double>(y.size());
  const double t = (x - std::floor(x)) * n;
  const std::size_t i = static_cast<std::size_t>(std::floor(t)) % y.size();
  const double f = t - std::floor(t);
  return y[i] + (y[(i + 1) % y.size()] - y[i]) * f;
}

}  // namespace

double KeyRamp(double v, double lo, double hi) {
  Require(hi > lo, "ramp needs hi above lo");
  return std::min(std::max((v - lo) / (hi - lo), 0.0), 1.0);
}

double ChannelKey(const Rgb& c, KeyModel model, int channel, double lo, double hi) {
  Require(channel >= 0 && channel <= 2, "channel");
  double v[3];
  if (model == KeyModel::Rgb) {
    v[0] = c.r;
    v[1] = c.g;
    v[2] = c.b;
  } else if (model == KeyModel::Hsv) {
    const Hsv h = ToHsv(c);
    v[0] = h.h;
    v[1] = h.s;
    v[2] = h.v;
  } else {
    double cb, cr;
    ChromaOf(c, cb, cr);
    v[0] = Luma(c);
    v[1] = cb + 0.5;
    v[2] = cr + 0.5;
  }
  return KeyRamp(v[channel], lo, hi);
}

double LuminanceKey(const Rgb& c, double lo, double hi) { return KeyRamp(Luma(c), lo, hi); }

double ChromaKey(const Rgb& c, const Rgb& key, double tolerance, double falloff) {
  double cb, cr, kb, kr;
  ChromaOf(c, cb, cr);
  ChromaOf(key, kb, kr);
  return Ramp2(std::hypot(cb - kb, cr - kr), tolerance, falloff);
}

double ColorKey(const Rgb& c, const Rgb& key, double hueTol, double satTol, double valTol) {
  Require(hueTol >= 0.0 && satTol >= 0.0 && valTol >= 0.0, "negative threshold");
  const Hsv a = ToHsv(c);
  const Hsv b = ToHsv(key);
  double dh = std::fabs(a.h - b.h);
  dh = std::min(dh, 1.0 - dh);
  const bool inside = dh <= hueTol + kSlack && std::fabs(a.s - b.s) <= satTol + kSlack && std::fabs(a.v - b.v) <= valTol + kSlack;
  return inside ? 0.0 : 1.0;
}

double DifferenceKey(const Rgb& c, const Rgb& key, double tolerance, double falloff) {
  const double d = std::max(std::fabs(c.r - key.r), std::max(std::fabs(c.g - key.g), std::fabs(c.b - key.b)));
  return Ramp2(d, tolerance, falloff);
}

Rgb ColorSpill(const Rgb& c, int channel, int mode, double strength) {
  Require(channel >= 0 && channel <= 2, "channel");
  Require(mode == 0 || mode == 1, "mode");
  Require(strength >= 0.0, "strength");
  double v[3] = {c.r, c.g, c.b};
  const double a = v[(channel + 1) % 3];
  const double b = v[(channel + 2) % 3];
  const double ref = mode == 0 ? 0.5 * (a + b) : std::max(a, b);
  v[channel] -= strength * std::max(0.0, v[channel] - ref);
  return {v[0], v[1], v[2]};
}

double LinearToSrgb(double v) {
  if (v <= 0.0) return 0.0;
  if (v <= 0.0031308) return 12.92 * v;
  return 1.055 * std::pow(v, 1.0 / 2.4) - 0.055;
}

Plane ConvertToDisplay(const Plane& img) {
  CheckPlane(img);
  Require(img.c == 4, "RGBA plane expected");
  Plane o = img;
  for (std::size_t i = 0; i < o.d.size(); ++i)
    if (i % 4 != 3) o.d[i] = LinearToSrgb(o.d[i]);
  return o;
}

Plane Convolve3x3(const Plane& img, const std::vector<double>& kernel) {
  CheckPlane(img);
  Require(kernel.size() == 9, "kernel size");
  Plane o = Blank(img.w, img.h, img.c);
  for (int y = 0; y < img.h; ++y)
    for (int x = 0; x < img.w; ++x)
      for (int ch = 0; ch < img.c; ++ch) {
        double s = 0.0;
        for (int j = -1; j <= 1; ++j)
          for (int i = -1; i <= 1; ++i) s += kernel[static_cast<std::size_t>((j + 1) * 3 + (i + 1))] * At(img, x - i, y - j, ch);
        Ref(o, x, y, ch) = s;
      }
  return o;
}

Plane DirectionalBlur(const Plane& img, int dx, int dy, int n) {
  CheckPlane(img);
  Require(n >= 0, "sample count");
  Plane o = Blank(img.w, img.h, img.c);
  for (int y = 0; y < img.h; ++y)
    for (int x = 0; x < img.w; ++x)
      for (int ch = 0; ch < img.c; ++ch) {
        double s = 0.0;
        for (int k = 0; k <= n; ++k) s += At(img, x + k * dx, y + k * dy, ch);
        Ref(o, x, y, ch) = s / (n + 1);
      }
  return o;
}

Plane Despeckle(const Plane& img, double threshold) {
  CheckPlane(img);
  Require(threshold >= 0.0, "threshold");
  Plane o = img;
  std::vector<double> mean(static_cast<std::size_t>(img.c));
  for (int y = 0; y < img.h; ++y)
    for (int x = 0; x < img.w; ++x) {
      bool speck = false;
      for (int ch = 0; ch < img.c; ++ch) {
        double s = 0.0;
        for (int j = -1; j <= 1; ++j)
          for (int i = -1; i <= 1; ++i)
            if (i != 0 || j != 0) s += At(img, x + i, y + j, ch);
        mean[static_cast<std::size_t>(ch)] = s / 8.0;
        if (std::fabs(At(img, x, y, ch) - mean[static_cast<std::size_t>(ch)]) > threshold) speck = true;
      }
      if (speck)
        for (int ch = 0; ch < img.c; ++ch) Ref(o, x, y, ch) = mean[static_cast<std::size_t>(ch)];
    }
  return o;
}

Rgb HueCorrect(const Rgb& c, const std::vector<double>& hueCurve, const std::vector<double>& satCurve, const std::vector<double>& valCurve, double fac) {
  const Hsv a = ToHsv(c);
  Hsv b = a;
  b.h = a.h + (CyclicCurve(hueCurve, a.h) - 0.5);
  b.s = std::min(std::max(a.s * CyclicCurve(satCurve, a.h), 0.0), 1.0);
  b.v = a.v * CyclicCurve(valCurve, a.h);
  const Rgb r = FromHsv(b);
  return {c.r + fac * (r.r - c.r), c.g + fac * (r.g - c.g), c.b + fac * (r.b - c.b)};
}

Plane IdMask(const Plane& ids, int index) {
  CheckPlane(ids);
  Require(ids.c == 1, "single channel expected");
  Plane o = Blank(ids.w, ids.h, 1);
  for (std::size_t i = 0; i < ids.d.size(); ++i) o.d[i] = std::floor(ids.d[i] + 0.5) == static_cast<double>(index) ? 1.0 : 0.0;
  return o;
}

LevelStats Levels(const Plane& img, int channel) {
  CheckPlane(img);
  Require(channel >= 0 && channel <= 3, "channel");
  Require(img.c >= 3, "colour plane expected");
  const std::size_t n = static_cast<std::size_t>(img.w) * img.h;
  std::vector<double> v(n);
  for (std::size_t i = 0; i < n; ++i) {
    const double* p = &img.d[i * img.c];
    v[i] = channel < 3 ? p[channel] : Luma({p[0], p[1], p[2]});
  }
  double s = 0.0;
  for (double x : v) s += x;
  LevelStats o;
  o.mean = s / static_cast<double>(n);
  double q = 0.0;
  for (double x : v) q += (x - o.mean) * (x - o.mean);
  o.stddev = std::sqrt(q / static_cast<double>(n));
  return o;
}

NormalResult NormalNode(double vx, double vy, double vz, double nx, double ny, double nz) {
  const double len = std::sqrt(vx * vx + vy * vy + vz * vz);
  Require(len > 0.0, "zero vector");
  NormalResult o;
  o.x = vx / len;
  o.y = vy / len;
  o.z = vz / len;
  o.dot = o.x * nx + o.y * ny + o.z * nz;
  return o;
}

Plane Pixelate(const Plane& img, int s) {
  CheckPlane(img);
  Require(s >= 1, "block size");
  Plane o = Blank(img.w, img.h, img.c);
  for (int by = 0; by < img.h; by += s)
    for (int bx = 0; bx < img.w; bx += s) {
      const int x1 = std::min(bx + s, img.w);
      const int y1 = std::min(by + s, img.h);
      for (int ch = 0; ch < img.c; ++ch) {
        double sum = 0.0;
        for (int y = by; y < y1; ++y)
          for (int x = bx; x < x1; ++x) sum += At(img, x, y, ch);
        const double m = sum / static_cast<double>((x1 - bx) * (y1 - by));
        for (int y = by; y < y1; ++y)
          for (int x = bx; x < x1; ++x) Ref(o, x, y, ch) = m;
      }
    }
  return o;
}

Plane RotateQuarter(const Plane& img, int turns) {
  CheckPlane(img);
  const int t = ((turns % 4) + 4) % 4;
  const bool swap = (t % 2) == 1;
  Plane o = Blank(swap ? img.h : img.w, swap ? img.w : img.h, img.c);
  for (int y = 0; y < img.h; ++y)
    for (int x = 0; x < img.w; ++x) {
      int nx, ny;
      if (t == 0) {
        nx = x;
        ny = y;
      } else if (t == 1) {
        nx = img.h - 1 - y;
        ny = x;
      } else if (t == 2) {
        nx = img.w - 1 - x;
        ny = img.h - 1 - y;
      } else {
        nx = y;
        ny = img.w - 1 - x;
      }
      for (int ch = 0; ch < img.c; ++ch) Ref(o, nx, ny, ch) = At(img, x, y, ch);
    }
  return o;
}

Plane ScaleNearest(const Plane& img, int dw, int dh) {
  CheckPlane(img);
  Require(dw >= 1 && dh >= 1, "target size");
  Plane o = Blank(dw, dh, img.c);
  for (int y = 0; y < dh; ++y)
    for (int x = 0; x < dw; ++x) {
      const long long sx = (2LL * x + 1) * img.w / (2LL * dw);
      const long long sy = (2LL * y + 1) * img.h / (2LL * dh);
      for (int ch = 0; ch < img.c; ++ch) Ref(o, x, y, ch) = At(img, static_cast<int>(sx), static_cast<int>(sy), ch);
    }
  return o;
}

Plane SplitAt(const Plane& a, const Plane& b, int axis, double pos) {
  SameShape(a, b);
  Require(axis == 0 || axis == 1, "axis");
  Require(pos >= 0.0 && pos <= 1.0, "position");
  Plane o = Blank(a.w, a.h, a.c);
  for (int y = 0; y < a.h; ++y)
    for (int x = 0; x < a.w; ++x) {
      const bool first = axis == 0 ? (x + 0.5) < pos * a.w : (y + 0.5) < pos * a.h;
      for (int ch = 0; ch < a.c; ++ch) Ref(o, x, y, ch) = first ? At(a, x, y, ch) : At(b, x, y, ch);
    }
  return o;
}

Plane SwitchImage(const Plane& a, const Plane& b, bool second) {
  SameShape(a, b);
  return second ? b : a;
}

DepthResult DepthCombine(const Plane& ca, const Plane& za, const Plane& cb, const Plane& zb) {
  SameShape(ca, cb);
  SameShape(za, zb);
  Require(ca.c == 4 && za.c == 1 && za.w == ca.w && za.h == ca.h, "colour must be RGBA and depth single channel of the same size");
  DepthResult o;
  o.color = ca;
  o.depth = za;
  const std::size_t n = static_cast<std::size_t>(ca.w) * ca.h;
  for (std::size_t i = 0; i < n; ++i) {
    if (zb.d[i] < za.d[i]) {
      o.depth.d[i] = zb.d[i];
      for (std::size_t k = 0; k < 4; ++k) o.color.d[i * 4 + k] = cb.d[i * 4 + k];
    }
  }
  return o;
}

PixelPos RelativeToPixel(double rx, double ry, int w, int h) {
  Require(w >= 1 && h >= 1, "image size");
  return {rx * w, ry * h};
}

}  // namespace dino8::kernel::cmpnineteen
