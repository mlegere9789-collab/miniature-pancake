#pragma once

// Render-settings, frame-arithmetic and sampling closed forms behind a batch of render-anim census rows (CENSUS4).
// Header-only, no document model.  Every function states the formula it implements.  A function that can refuse
// says how: a size of 0, a ratio of 0, a quiet NaN or an ok flag.

#include <cmath>
#include <cstddef>
#include <limits>
#include <vector>

#include "dino8/kernel/render_math.h"

namespace dino8::kernel::rendercensus4 {

namespace rm = dino8::kernel::rendermath;

// ---- Output size: pixels along one axis scaled by a percentage ---------------------------------------------------
constexpr int kMaxAxisPixels = 65536;
constexpr double kMaxPercent = 10000.0;
// base in 1..65536 pixels, percent finite and in (0, 10000]: max(1, floor(base * percent / 100 + 1/2)); 0 refuses.
inline int ScaledSize(int base, double percent) {
  if (base < 1 || base > kMaxAxisPixels) return 0;
  if (!std::isfinite(percent) || !(percent > 0.0) || percent > kMaxPercent) return 0;
  const double scaled = std::floor(base * percent / 100.0 + 0.5);
  return scaled < 1.0 ? 1 : static_cast<int>(scaled);
}

// ---- Pixel aspect: each of the two numbers is finite and in 1..200 ------------------------------------------------
inline bool ValidAspect(double a) { return std::isfinite(a) && a >= 1.0 && a <= 200.0; }
// Shape of one pixel, width over height = ax / ay; 0 refuses.
inline double PixelAspectRatio(double ax, double ay) { return ValidAspect(ax) && ValidAspect(ay) ? ax / ay : 0.0; }
// Shape of the displayed picture, width over height = (w / h) * (ax / ay); 0 refuses (w or h under 1, or a refused aspect).
inline double DisplayAspect(int w, int h, double ax, double ay) {
  const double pixel = PixelAspectRatio(ax, ay);
  if (w < 1 || h < 1 || pixel == 0.0) return 0.0;
  return static_cast<double>(w) / h * pixel;
}

// ---- Frame range with a step -------------------------------------------------------------------------------------
constexpr int kMaxFrame = 1000000;
// Valid when step >= 1, start <= end, start >= -1000000 and end <= 1000000.
inline bool ValidFrameRange(int start, int end, int step) { return step >= 1 && start <= end && start >= -kMaxFrame && end <= kMaxFrame; }
// start, start + step, ... while not above end: (end - start) / step + 1 frames; 0 for a refused range.
inline long long FrameCount(int start, int end, int step) {
  return ValidFrameRange(start, end, step) ? (static_cast<long long>(end) - start) / step + 1 : 0;
}
inline std::vector<int> FrameList(int start, int end, int step) {
  std::vector<int> frames;
  if (!ValidFrameRange(start, end, step)) return frames;
  for (long long f = start; f <= end; f += step) frames.push_back(static_cast<int>(f));
  return frames;
}

// ---- Frame rate: fps / base frames per second, fps in 1..1000, base in 0.01..120 ------------------------------------
constexpr double kFrameSnap = 1e-9;  // a time within this many frames below a frame boundary belongs to that frame
inline bool ValidFrameRate(double fps, double base) {
  return std::isfinite(fps) && std::isfinite(base) && fps >= 1.0 && fps <= 1000.0 && base >= 0.01 && base <= 120.0;
}
// Time of a frame in seconds = frame * base / fps; quiet NaN for a refused rate.
inline double FrameSeconds(int frame, double fps, double base) {
  if (!ValidFrameRate(fps, base)) return std::numeric_limits<double>::quiet_NaN();
  return frame * base / fps;
}
struct FrameAt {
  bool ok = false;
  int frame = 0;
};
// The frame that holds a time: floor(seconds * fps / base + 1e-9); refused for a refused rate, a non-finite time or a frame beyond +-1000000.
inline FrameAt FrameAtSeconds(double seconds, double fps, double base) {
  FrameAt r;
  if (!ValidFrameRate(fps, base) || !std::isfinite(seconds)) return r;
  const double f = std::floor(seconds * fps / base + kFrameSnap);
  if (f < -kMaxFrame || f > kMaxFrame) return r;
  r.ok = true;
  r.frame = static_cast<int>(f);
  return r;
}

// ---- Display gamma: colour ^ (1 / gamma) per channel, a channel at or below 0 stays; gamma must be finite and > 0 --------
inline rm::Rgb DisplayGamma(const rm::Rgb& c, double gamma) {
  if (!std::isfinite(gamma) || !(gamma > 0.0)) return c;
  return rm::Gamma(c, 1.0 / gamma);
}

// ---- Map Value: (v + offset) * size, then raised to the minimum when enabled, then lowered to the maximum when enabled ---
struct MapValueSettings {
  double offset = 0.0, size = 1.0, minimum = 0.0, maximum = 1.0;
  bool use_minimum = false, use_maximum = false;
};
inline double MapValue(double v, const MapValueSettings& s) {
  double r = (v + s.offset) * s.size;
  if (s.use_minimum && r < s.minimum) r = s.minimum;
  if (s.use_maximum && r > s.maximum) r = s.maximum;
  return r;
}

// ---- Mist: 1 up to the start distance, falling to 0 at start + depth; start >= 0 and depth > 0 finite --------------------
enum class MistFalloff { Quadratic, Linear, InverseQuadratic };
inline bool ValidMist(double start, double depth) { return std::isfinite(start) && std::isfinite(depth) && start >= 0.0 && depth > 0.0; }
// t = clamp((z - start) / depth, 0, 1); value = 1 - t^2 (Quadratic), 1 - t (Linear), 1 - sqrt(t) (InverseQuadratic); NaN refuses.
inline double MistValue(double z, double start, double depth, MistFalloff falloff) {
  if (!ValidMist(start, depth) || std::isnan(z)) return std::numeric_limits<double>::quiet_NaN();
  const double t = rm::Clamp((z - start) / depth, 0.0, 1.0);
  switch (falloff) {
    case MistFalloff::Quadratic: return 1.0 - t * t;
    case MistFalloff::Linear: return 1.0 - t;
    case MistFalloff::InverseQuadratic: return 1.0 - std::sqrt(t);
  }
  return std::numeric_limits<double>::quiet_NaN();
}

// ---- Motion blur: the open shutter as a span of frame time around a frame ---------------------------------------------
enum class ShutterPosition { Start, Center, End };
struct ShutterSpan {
  bool ok = false;
  double t0 = 0.0, t1 = 0.0;
};
// shutter (a fraction of one frame) finite in 0..10; Start: [frame, frame + shutter], Center: [frame - shutter/2, frame + shutter/2], End: [frame - shutter, frame].
inline ShutterSpan ShutterInterval(double frame, double shutter, ShutterPosition position) {
  ShutterSpan s;
  if (!std::isfinite(frame) || !std::isfinite(shutter) || shutter < 0.0 || shutter > 10.0) return s;
  s.ok = true;
  switch (position) {
    case ShutterPosition::Start: s.t0 = frame; s.t1 = frame + shutter; break;
    case ShutterPosition::Center: s.t0 = frame - shutter * 0.5; s.t1 = frame + shutter * 0.5; break;
    case ShutterPosition::End: s.t0 = frame - shutter; s.t1 = frame; break;
  }
  return s;
}
// steps in 1..256 sample times, the midpoints of that many equal parts of the span: t0 + (i + 1/2) * (t1 - t0) / steps; none for a refused span or step count.
inline std::vector<double> ShutterSamples(const ShutterSpan& span, int steps) {
  std::vector<double> t;
  if (!span.ok || steps < 1 || steps > 256) return t;
  for (int i = 0; i < steps; ++i) t.push_back(span.t0 + (i + 0.5) * (span.t1 - span.t0) / steps);
  return t;
}

// ---- Sample clamp: the largest channel is scaled down to the limit; a limit that is not above 0 switches clamping off ---------
inline rm::Rgb ClampSample(const rm::Rgb& c, double limit) {
  if (!(limit > 0.0)) return c;
  const double m = std::fmax(c.r, std::fmax(c.g, c.b));
  if (!(m > limit)) return c;
  const double k = limit / m;
  return {c.r * k, c.g * k, c.b * k};
}
// Direct light is clamped with its limit, indirect light with its own, and the two are added.
inline rm::Rgb ClampedLight(const rm::Rgb& direct, double direct_limit, const rm::Rgb& indirect, double indirect_limit) {
  const rm::Rgb d = ClampSample(direct, direct_limit), i = ClampSample(indirect, indirect_limit);
  return {d.r + i.r, d.g + i.g, d.b + i.b};
}

}  // namespace dino8::kernel::rendercensus4
