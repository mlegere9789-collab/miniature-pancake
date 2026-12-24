#pragma once

// Outscape image grading and output: eye adaptation, automatic-exposure metering and limits, saturation and contrast controls, the
// colour lookup table (.cube text format), dithered eight-bit quantisation and the final display/linear encoding. Header-only and free of
// the document model. Colours are scene-linear Rec.709 RGB unless a function says it works on display values.

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

#include "dino8/kernel/outscape_calc.h"
#include "dino8/kernel/outscape_shade.h"

namespace dino8::kernel::outscape {

// ---- Eye adaptation ---------------------------------------------------------------------------------------------------
// The exposure scale moves from `current` toward `target` exponentially with the time constant tau (seconds): after a step dt it is
// target + (current - target) exp(-dt / tau). A non-positive tau adapts instantly (the target); a non-positive dt changes nothing.
inline double AdaptExposureScale(double current, double target, double dtSeconds, double tauSeconds) {
  if (tauSeconds <= 0.0) return target;
  if (dtSeconds <= 0.0) return current;
  return target + (current - target) * std::exp(-dtSeconds / tauSeconds);
}

// ---- Metering and exposure limits -------------------------------------------------------------------------------------
enum class MeteringMode { WholeFrame, CentreRegion, Spot };
// Log-average luminance exp(mean ln(delta + L)) over the pixels selected by the mode of a width x height luminance image (row-major,
// top-down). WholeFrame uses every pixel; CentreRegion the pixels whose centre lies inside the middle half of the frame in both directions
// (0.25 <= x / width <= 0.75, the same for y, boundaries included); Spot the pixels whose centre lies within 0.1 x min(width, height) of the
// frame centre (the pixel nearest the centre when none does). -1 when the image size does not match its buffer or is empty.
inline double MeteredLogAverage(const std::vector<double>& luminance, int width, int height, MeteringMode mode, double delta = 1e-4) {
  if (width <= 0 || height <= 0 || luminance.size() != static_cast<size_t>(width) * static_cast<size_t>(height)) return -1.0;
  const double radius = 0.1 * std::min(width, height);
  double sum = 0.0;
  long count = 0;
  for (int y = 0; y < height; ++y)
    for (int x = 0; x < width; ++x) {
      const double px = x + 0.5, py = y + 0.5;
      bool use = true;
      if (mode == MeteringMode::CentreRegion) {
        const double fx = px / width, fy = py / height;
        use = fx >= 0.25 && fx <= 0.75 && fy >= 0.25 && fy <= 0.75;
      } else if (mode == MeteringMode::Spot) {
        const double dx = px - 0.5 * width, dy = py - 0.5 * height;
        use = dx * dx + dy * dy <= radius * radius;
      }
      if (use) {
        sum += std::log(delta + luminance[static_cast<size_t>(y) * width + x]);
        ++count;
      }
    }
  if (count == 0) {
    const int cx = std::min(width - 1, width / 2), cy = std::min(height - 1, height / 2);
    return delta + luminance[static_cast<size_t>(cy) * width + cx];
  }
  return std::exp(sum / count);
}
// An exposure value limited to [evMin, evMax] (the bounds may be given in either order).
inline double ClampExposureValue(double ev, double evMin, double evMax) {
  const double lo = std::min(evMin, evMax), hi = std::max(evMin, evMax);
  return std::min(hi, std::max(lo, ev));
}
// The EV100 automatic exposure picks for an average luminance (the reflected-light meter equation of Ev100ForAverageLuminance), kept
// inside the limits so a pitch-dark or blown-out frame is not normalised.
inline double AutoExposureEv(double averageLuminance, double evMin, double evMax) {
  return ClampExposureValue(Ev100ForAverageLuminance(averageLuminance), evMin, evMax);
}

// ---- Colour controls --------------------------------------------------------------------------------------------------
// Saturation: mixes between the Rec.709 luminance Y = 0.2126 R + 0.7152 G + 0.0722 B and the colour, c' = Y + s (c - Y): s = 0 is the grey
// of equal luminance, s = 1 the identity, s > 1 exaggerates; the luminance is the same at every s (no clamping at this stage).
inline Rgb3 AdjustSaturation(const Rgb3& c, double saturation) {
  const double y = 0.2126 * c.r + 0.7152 * c.g + 0.0722 * c.b;
  return {y + (c.r - y) * saturation, y + (c.g - y) * saturation, y + (c.b - y) * saturation};
}
// Contrast: an S-shaped curve on a value in 0..1 that keeps middle grey `mid` (0.18) and both ends fixed. With k = 2^contrast the part below mid is
// mid (x / mid)^k and the part above is 1 - (1 - mid) ((1 - x) / (1 - mid))^k: contrast 0 is the identity, a positive contrast darkens below and
// brightens above middle grey, a negative one does the opposite, and contrast -c is the inverse curve of +c. The input is clamped to 0..1.
inline double ContrastCurve(double x, double contrast, double mid = 0.18) {
  const double k = std::exp2(contrast);
  const double v = std::min(1.0, std::max(0.0, x));
  if (v <= mid) return mid * std::pow(v / mid, k);
  return 1.0 - (1.0 - mid) * std::pow((1.0 - v) / (1.0 - mid), k);
}

// ---- Colour lookup table (.cube) --------------------------------------------------------------------------------------
// The common text format of a three-dimensional lookup table (Adobe Cube LUT specification, version 1.0): '#' comment lines, an optional
// TITLE "name", LUT_3D_SIZE N (2 .. 256), optional DOMAIN_MIN / DOMAIN_MAX with three numbers each (default 0 0 0 and 1 1 1), then N^3 lines of three
// numbers with the RED index running fastest, then green, then blue. One-dimensional tables (LUT_1D_SIZE), a wrong number of data lines,
// unparsable numbers, a size outside 2..256 and a domain whose maximum is not above its minimum are rejected.
struct Lut3D {
  int size = 0;
  std::string title;
  Rgb3 domainMin{0.0, 0.0, 0.0}, domainMax{1.0, 1.0, 1.0};
  std::vector<Rgb3> table;  // index r + size * (g + size * b)
};
inline bool ParseCubeLut(const std::string& text, Lut3D* lut, std::string* error) {
  Lut3D out;
  std::istringstream in(text);
  std::string line;
  auto fail = [&](const std::string& why) { if (error) *error = why; return false; };
  auto readThree = [](std::istringstream& ls, Rgb3* v) {
    double a, b, c;
    if (!(ls >> a >> b >> c)) return false;
    std::string rest;
    if (ls >> rest) return false;
    *v = {a, b, c};
    return std::isfinite(a) && std::isfinite(b) && std::isfinite(c);
  };
  while (std::getline(in, line)) {
    while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t')) line.pop_back();
    size_t s = 0;
    while (s < line.size() && (line[s] == ' ' || line[s] == '\t')) ++s;
    line = line.substr(s);
    if (line.empty() || line[0] == '#') continue;
    std::istringstream ls(line);
    std::string key;
    ls >> key;
    if (key == "TITLE") {
      const size_t a = line.find('"'), b = line.rfind('"');
      if (a == std::string::npos || b == a) return fail("TITLE needs a quoted name");
      out.title = line.substr(a + 1, b - a - 1);
    } else if (key == "LUT_1D_SIZE") {
      return fail("one-dimensional tables are not supported");
    } else if (key == "LUT_3D_SIZE") {
      int n = 0;
      std::string rest;
      if (!(ls >> n) || (ls >> rest) || n < 2 || n > 256) return fail("LUT_3D_SIZE must be an integer from 2 to 256");
      out.size = n;
    } else if (key == "DOMAIN_MIN") {
      if (!readThree(ls, &out.domainMin)) return fail("DOMAIN_MIN needs three numbers");
    } else if (key == "DOMAIN_MAX") {
      if (!readThree(ls, &out.domainMax)) return fail("DOMAIN_MAX needs three numbers");
    } else if (std::isalpha(static_cast<unsigned char>(key[0]))) {
      return fail("unknown keyword " + key);
    } else {
      if (out.size == 0) return fail("data before LUT_3D_SIZE");
      std::istringstream ds(line);
      Rgb3 v;
      if (!readThree(ds, &v)) return fail("a data line needs exactly three numbers");
      out.table.push_back(v);
    }
  }
  if (out.size == 0) return fail("LUT_3D_SIZE is missing");
  if (!(out.domainMax.r > out.domainMin.r && out.domainMax.g > out.domainMin.g && out.domainMax.b > out.domainMin.b)) return fail("DOMAIN_MAX must be above DOMAIN_MIN");
  const size_t expected = static_cast<size_t>(out.size) * out.size * out.size;
  if (out.table.size() != expected) return fail("expected " + std::to_string(expected) + " data lines");
  *lut = out;
  return true;
}
// Trilinear lookup: the input is clamped to the domain, mapped to 0..size-1 on each axis and interpolated between the eight surrounding entries.
inline Rgb3 ApplyLut3D(const Lut3D& lut, const Rgb3& c) {
  const int n = lut.size;
  const double in[3] = {c.r, c.g, c.b}, lo[3] = {lut.domainMin.r, lut.domainMin.g, lut.domainMin.b}, hi[3] = {lut.domainMax.r, lut.domainMax.g, lut.domainMax.b};
  int i0[3], i1[3];
  double f[3];
  for (int a = 0; a < 3; ++a) {
    const double u = std::min(1.0, std::max(0.0, (in[a] - lo[a]) / (hi[a] - lo[a]))) * (n - 1);
    i0[a] = std::min(n - 1, static_cast<int>(std::floor(u)));
    i1[a] = std::min(n - 1, i0[a] + 1);
    f[a] = u - i0[a];
  }
  auto at = [&](int r, int g, int b) -> const Rgb3& { return lut.table[static_cast<size_t>(r) + static_cast<size_t>(n) * (g + static_cast<size_t>(n) * b)]; };
  Rgb3 out;
  for (int corner = 0; corner < 8; ++corner) {
    const int dr = corner & 1, dg = (corner >> 1) & 1, db = (corner >> 2) & 1;
    const double w = (dr ? f[0] : 1.0 - f[0]) * (dg ? f[1] : 1.0 - f[1]) * (db ? f[2] : 1.0 - f[2]);
    const Rgb3& e = at(dr ? i1[0] : i0[0], dg ? i1[1] : i0[1], db ? i1[2] : i0[2]);
    out.r += w * e.r;
    out.g += w * e.g;
    out.b += w * e.b;
  }
  return out;
}

// ---- Output encoding --------------------------------------------------------------------------------------------------
// Triangular-distribution noise in (-1, 1) (the sum of two uniform values of width 1, zero mean) from an integer hash of the pixel position, the same
// for the same pixel every time so a still image is repeatable.
inline double DitherNoise(int x, int y) {
  auto mix = [](uint32_t h) {
    h ^= h >> 16;
    h *= 0x7feb352dU;
    h ^= h >> 15;
    h *= 0x846ca68bU;
    h ^= h >> 16;
    return h;
  };
  const uint32_t base = static_cast<uint32_t>(x) * 0x9E3779B1U ^ (static_cast<uint32_t>(y) + 0x7F4A7C15U) * 0x85EBCA77U;
  const double u1 = (mix(base) >> 8) * (1.0 / 16777216.0), u2 = (mix(base ^ 0xC2B2AE35U) >> 8) * (1.0 / 16777216.0);
  return u1 + u2 - 1.0;
}
// Eight-bit code of a display value in 0..1: v * 255 plus the triangular noise, rounded to the nearest code and limited to 0..255. Exactly 0 and 1
// (and anything beyond) give the pure black and white codes without noise, so the dither has zero mean error for every value a whole code or more
// away from the ends.
inline int QuantizeDithered8(double v, int x, int y) {
  if (!(v > 0.0)) return 0;
  if (v >= 1.0) return 255;
  const double code = std::floor(v * 255.0 + DitherNoise(x, y) + 0.5);
  return static_cast<int>(std::min(255.0, std::max(0.0, code)));
}

enum class OutputEncoding { SrgbDisplay, LinearScene };
enum class ToneCurve { Reinhard, Aces };
// A scene value made safe: NaN and negative values become 0, values above 1e30 (and +infinity) become 1e30.
inline double SanitizeScene(double v) {
  if (std::isnan(v) || v < 0.0) return 0.0;
  return v > 1e30 ? 1e30 : v;
}
// A display value made safe: NaN becomes 0, the rest is limited to 0..1.
inline double SanitizeDisplay(double v) { return std::isnan(v) ? 0.0 : std::min(1.0, std::max(0.0, v)); }
inline double ApplyToneCurve(ToneCurve c, double x) { return c == ToneCurve::Reinhard ? ToneReinhard(x) : ToneAcesFit(x); }
// The saved pixel of one scene-linear channel: the exposed value x * scale (sanitised) goes through the tone curve and the sRGB transfer curve in
// display mode (result always within 0..1, never NaN); in linear mode it is saved as the exposed linear scene value, with neither tone mapping nor the
// transfer curve and without clamping the top end.
inline double EncodeOutputChannel(OutputEncoding enc, ToneCurve curve, double sceneLinear, double exposureScale) {
  const double exposed = SanitizeScene(SanitizeScene(sceneLinear) * exposureScale);
  if (enc == OutputEncoding::LinearScene) return exposed;
  const double tone = SanitizeDisplay(ApplyToneCurve(curve, exposed));
  return tone >= 1.0 ? 1.0 : SanitizeDisplay(rendermath::LinearToSrgb(tone));  // white stays exactly 1 (the curve gives 0.99999999999999989 at 1)
}

}  // namespace dino8::kernel::outscape
