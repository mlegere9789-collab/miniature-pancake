#pragma once

// Outscape wave 27, time and units: the shutter window of motion blur and the blur of a moving object, the camera-motion blur switch, the angle unit of the scene (degrees or radians), the frame stamp
// of an output image, and the sum of many lights. Header-only and free of the document model, like outscape_calc.h.

#include <algorithm>
#include <cmath>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace dino8::kernel::outscape {

// ---- Shutter window -----------------------------------------------------------------------------------------------------------------------
// The shutter stays open for `fraction` of one frame interval (negative or not-a-number fractions count as 0, there is no upper limit: 2 spans two frames). Where the window lies around the frame time t
// (in frames): Start [t, t + f], Center [t - f/2, t + f/2], End [t - f, t].
enum class ShutterPosition { Start, Center, End };
struct ShutterWindow { double open = 0.0, close = 0.0; };
inline double ShutterFractionClean(double fraction) { return std::isnan(fraction) ? 0.0 : std::max(fraction, 0.0); }
inline ShutterWindow ComputeShutterWindow(double frame, double fraction, ShutterPosition pos) {
  const double f = ShutterFractionClean(fraction);
  switch (pos) {
    case ShutterPosition::Start: return {frame, frame + f};
    case ShutterPosition::Center: return {frame - 0.5 * f, frame + 0.5 * f};
    case ShutterPosition::End: return {frame - f, frame};
  }
  return {frame, frame};
}
// The n sample times (n below 1 counts as 1) of the window: the midpoints of n equal parts, open + (i + 1/2) (close - open) / n, in increasing order; a window of zero length (fraction 0) gives n times
// at the frame time itself.
inline std::vector<double> ShutterSampleTimes(double frame, double fraction, ShutterPosition pos, int n) {
  const int count = std::max(n, 1);
  const ShutterWindow w = ComputeShutterWindow(frame, fraction, pos);
  std::vector<double> t(static_cast<size_t>(count));
  for (int i = 0; i < count; ++i) t[static_cast<size_t>(i)] = w.open + (i + 0.5) * (w.close - w.open) / count;
  return t;
}
// The length in pixels of the streak of an object that moves `pixelsPerFrame` (the sign is the direction) while the shutter is open: |v| f.
inline double ShutterStreakPixels(double pixelsPerFrame, double fraction) { return std::fabs(pixelsPerFrame) * ShutterFractionClean(fraction); }

// A line of `width` pixels (pixel i covers [i, i + 1)) on which an opaque object `objectWidth` pixels wide, whose left edge is at x0 at the frame time, moves with `velocity` pixels per frame. Each of the n
// shutter samples draws the object with exact coverage (the overlap of the object with the pixel, 0 .. 1) at its position x0 + velocity (t - frame); the result is the mean of the n pictures.
inline std::vector<double> ShutterBlurLine(int width, double x0, double objectWidth, double velocity, double fraction, ShutterPosition pos, int n) {
  std::vector<double> line(static_cast<size_t>(std::max(width, 0)), 0.0);
  const std::vector<double> times = ShutterSampleTimes(0.0, fraction, pos, n);
  for (double t : times) {
    const double left = x0 + velocity * t, right = left + objectWidth;
    for (int i = 0; i < width; ++i) {
      const double cover = std::max(std::min(right, i + 1.0) - std::max(left, static_cast<double>(i)), 0.0);
      line.at(static_cast<size_t>(i)) += cover / static_cast<double>(times.size());
    }
  }
  return line;
}

// ---- Camera motion blur switch ---------------------------------------------------------------------------------------------------------------
// Motion blur is applied to a clip (an animation) when the switch is on: to the camera motion when the camera moves and to the assets when some asset moves, and not at all to a still image, whatever is moving
// and whatever the switch says. With the switch off nothing is blurred.
struct MotionBlurRequest { bool switchedOn = false, isClip = false, cameraMoves = false, assetMoves = false; };
struct MotionBlurPlan { bool blurCamera = false, blurAssets = false; };
inline MotionBlurPlan PlanMotionBlur(const MotionBlurRequest& r) {
  MotionBlurPlan p;
  if (!r.switchedOn || !r.isClip) return p;
  p.blurCamera = r.cameraMoves;
  p.blurAssets = r.assetMoves;
  return p;
}
// The horizontal smear at the image centre of a camera that turns about its vertical axis at `degreesPerSecond` while the shutter is open `shutterSeconds`: the central ray sweeps the angle a = rate time,
// from -a/2 to +a/2 about its mean direction, and a pinhole camera with the horizontal field of view `fovDegrees` over `widthPx` pixels maps an angle to f tan(angle) with f = (widthPx / 2) / tan(fov / 2), so
// the smear is 2 f tan(a / 2) pixels. Refused (0) for a width, field of view (valid 0 .. 180 exclusive) or shutter time that is not positive, or a sweep of 180 degrees or more.
inline double CameraPanSmearPixels(double degreesPerSecond, double shutterSeconds, double fovDegrees, double widthPx) {
  const double kPi = 3.14159265358979323846;
  if (!(widthPx > 0.0) || !(fovDegrees > 0.0) || !(fovDegrees < 180.0) || !(shutterSeconds > 0.0)) return 0.0;
  const double a = std::fabs(degreesPerSecond) * shutterSeconds * kPi / 180.0;
  if (!(a < kPi)) return 0.0;
  const double f = 0.5 * widthPx / std::tan(0.5 * fovDegrees * kPi / 180.0);
  return 2.0 * f * std::tan(0.5 * a);
}

// ---- Angle unit ---------------------------------------------------------------------------------------------------------------------------------
// The scene shows angles in degrees or radians. Text: the number with `decimals` decimals (limited to 0 .. 9) and the suffix " deg" or " rad" ("0 deg" for a value that rounds to a negative zero). Parsing: an optional
// sign, a decimal number (digits with at most one point; an exponent is not accepted), optional blanks, then an optional suffix "deg", "degrees", "rad" or "radians" in any letter case, or the degree sign (UTF-8
// C2 B0); a number without a suffix is in the scene unit, one with a suffix is in that unit; the result is in radians. Blanks around the whole text are skipped. An empty text, other text and a value that is
// not finite are refused (the output stays as it was).
enum class AngleUnit { Degrees, Radians };
inline std::string AngleText(double radians, AngleUnit unit, int decimals) {
  const double kPi = 3.14159265358979323846;
  const int d = std::min(std::max(decimals, 0), 9);
  double v = unit == AngleUnit::Degrees ? radians * 180.0 / kPi : radians;
  char buf[64];
  std::snprintf(buf, sizeof buf, "%.*f", d, v);
  std::string s = buf;
  bool allZero = true;
  for (char c : s) if (c != '0' && c != '.' && c != '-') allZero = false;
  if (allZero && !s.empty() && s[0] == '-') s.erase(0, 1);
  return s + (unit == AngleUnit::Degrees ? " deg" : " rad");
}
inline bool ParseAngle(const std::string& text, AngleUnit sceneUnit, double* radians) {
  const double kPi = 3.14159265358979323846;
  const size_t b = text.find_first_not_of(" \t");
  if (b == std::string::npos) return false;
  const size_t e = text.find_last_not_of(" \t") + 1;
  const bool negative = text[b] == '-';
  const size_t first = b + ((text[b] == '+' || text[b] == '-') ? 1 : 0);
  const size_t end = std::min(text.find_first_not_of("0123456789.", first), e);
  double value = 0.0, place = 1.0;
  size_t digits = 0, points = 0;
  for (size_t k = first; k < end; ++k) {
    if (text[k] == '.') {
      ++points;
      continue;
    }
    ++digits;
    const double digit = static_cast<double>(text[k] - '0');
    if (points == 0) {
      value = value * 10.0 + digit;
    } else {
      place /= 10.0;
      value += digit * place;
    }
  }
  if (digits == 0 || points > 1) return false;
  if (negative) value = -value;
  const size_t s0 = text.find_first_not_of(" \t", end);
  std::string suffix = s0 == std::string::npos ? std::string() : text.substr(s0, e - s0);
  for (char& c : suffix) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  AngleUnit unit = sceneUnit;
  if (suffix.empty()) {
  } else if (suffix == "deg" || suffix == "degrees" || suffix == "\xC2\xB0") {
    unit = AngleUnit::Degrees;
  } else if (suffix == "rad" || suffix == "radians") {
    unit = AngleUnit::Radians;
  } else {
    return false;
  }
  const double rad = unit == AngleUnit::Degrees ? value * kPi / 180.0 : value;
  if (!std::isfinite(rad)) return false;
  *radians = rad;
  return true;
}

// ---- Frame stamp ----------------------------------------------------------------------------------------------------------------------------------
// The text stamped on an output image for the frame number: "Frame " and the number written with at least `padding` digits (padding below 1 adds no zeros, above 9 counts as 9; zero padded; a negative frame has its minus sign in front of the
// padded digits: "Frame -0007").
inline std::string FrameStampText(long long frame, int padding) {
  const int p = std::min(padding, 9);
  const bool negative = frame < 0;
  const unsigned long long mag = negative ? 0ULL - static_cast<unsigned long long>(frame) : static_cast<unsigned long long>(frame);
  const std::string digits = std::to_string(mag);
  const int zeros = std::max(p - static_cast<int>(digits.size()), 0);
  return std::string("Frame ") + (negative ? "-" : "") + std::string(static_cast<size_t>(zeros), '0') + digits;
}

}  // namespace dino8::kernel::outscape
