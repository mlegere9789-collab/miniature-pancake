#pragma once

// Outscape part eight (wave 26): camera and output settings. The polygon aperture and its rotation, the fields of view of a sensor of a given width and height, the clip
// planes chosen from a scene box, the largest image a memory budget allows, frame-rate stretching of an output range, file names with the format extension, and the
// date and render-time stamps. Header-only and free of the document model, like outscape_calc.h.

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace dino8::kernel::outscape {

constexpr double kCamPi = 3.14159265358979323846;

// ---- Polygon aperture ------------------------------------------------------------------------------------------------------
// The opening of a lens with `blades` straight blades is the regular polygon with that many corners inscribed in the unit circle, one corner at the angle `rotation` (radians,
// counter-clockwise) and the others every 2 pi / blades after it. Fewer than 3 blades give the full circle. The radius of its edge in the direction `angle` is cos(pi / n)
// / cos(phi - pi / n) with phi the angle past the nearest corner at or before the direction (0 <= phi < 2 pi / n).
inline double ApertureRadius(int blades, double rotation, double angle) {
  if (blades < 3) return 1.0;
  const double sector = 2.0 * kCamPi / blades;
  double phi = std::fmod(angle - rotation, sector);
  if (phi < 0.0) phi += sector;
  return std::cos(kCamPi / blades) / std::cos(phi - kCamPi / blades);
}
struct Pt2 { double x = 0.0, y = 0.0; };
// The corners of the polygon, counter-clockwise from the one at the rotation angle (empty for fewer than 3 blades).
inline std::vector<Pt2> ApertureCorners(int blades, double rotation) {
  std::vector<Pt2> c;
  if (blades < 3) return c;
  for (int k = 0; k < blades; ++k) {
    const double a = rotation + 2.0 * kCamPi * k / blades;
    c.push_back({std::cos(a), std::sin(a)});
  }
  return c;
}
// Whether the point (x, y) of the unit disc plane lies inside the opening (the edge counts as inside); the centre is always inside.
inline bool ApertureContains(int blades, double rotation, double x, double y) {
  const double r = std::hypot(x, y);
  if (r == 0.0) return true;
  return r <= ApertureRadius(blades, rotation, std::atan2(y, x));
}

// ---- Sensor fields of view -------------------------------------------------------------------------------------------------
// The angles of view of a sensor of `widthMm` by `heightMm` behind a lens of focal length `focalMm`: 2 atan(size / (2 f)) across the width, the height and the diagonal
// (radians). Refused (false, nothing written) for a size or focal length that is not a positive finite number.
struct SensorAngles { double horizontal = 0.0, vertical = 0.0, diagonal = 0.0; };
inline bool SensorFieldsOfView(double widthMm, double heightMm, double focalMm, SensorAngles* out) {
  if (!(widthMm > 0.0) || !(heightMm > 0.0) || !(focalMm > 0.0) || !std::isfinite(widthMm) || !std::isfinite(heightMm) || !std::isfinite(focalMm)) return false;
  out->horizontal = 2.0 * std::atan(widthMm / (2.0 * focalMm));
  out->vertical = 2.0 * std::atan(heightMm / (2.0 * focalMm));
  out->diagonal = 2.0 * std::atan(std::hypot(widthMm, heightMm) / (2.0 * focalMm));
  return true;
}

// ---- Clip planes -------------------------------------------------------------------------------------------------------------
// The near and far clip distances for a camera at (px, py, pz) looking along (dx, dy, dz) (any length above 0) at a scene whose bounding box has the corners lo and hi: the depth
// of a point is its distance along the viewing direction; the far distance is the greatest depth of a box corner and the near distance is the least, but not below `minNear`
// (a box that reaches the camera or surrounds it gets minNear). A box wholly behind the camera (greatest depth not above 0), a viewing direction of length 0, a box with a
// corner below its other corner, or a minNear that is not above 0 is refused (ok = false); a box that lies partly behind the camera still gets its far distance.
struct ClipPlanes { bool ok = false; double nearDist = 0.0, farDist = 0.0; };
inline ClipPlanes ClipPlanesForBox(const double* p, const double* dir, const double* lo, const double* hi, double minNear = 0.01) {
  ClipPlanes out;
  const double len = std::sqrt(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
  if (!(len > 0.0) || !(minNear > 0.0) || lo[0] > hi[0] || lo[1] > hi[1] || lo[2] > hi[2]) return out;
  // The depth of a point c is (c - p) . dir / len, linear in c, so over the box its least and greatest values are the sums of the per-axis extremes.
  const double base = -(p[0] * dir[0] + p[1] * dir[1] + p[2] * dir[2]) / len;
  const double a0 = lo[0] * dir[0] / len, b0 = hi[0] * dir[0] / len;
  const double a1 = lo[1] * dir[1] / len, b1 = hi[1] * dir[1] / len;
  const double a2 = lo[2] * dir[2] / len, b2 = hi[2] * dir[2] / len;
  const double dmin = base + std::min(a0, b0) + std::min(a1, b1) + std::min(a2, b2);
  const double dmax = base + std::max(a0, b0) + std::max(a1, b1) + std::max(a2, b2);
  out.ok = dmax > 0.0;
  if (out.ok) {
    out.nearDist = std::max(dmin, minNear);
    out.farDist = std::max(dmax, out.nearDist);
  }
  return out;
}

// ---- Largest image for a memory budget ------------------------------------------------------------------------------------
// The largest image of a given aspect ratio (width over height) whose buffers fit in `budgetBytes`, each pixel needing `bytesPerPixel` (the buffers of all passes together):
// the greatest width w from 1 up to `maxSide` such that w x h x bytesPerPixel <= budgetBytes with h = floor(w / aspect + 1/2) (at least 1, and at most maxSide). Refused
// (ok = false) for a budget, pixel size or aspect ratio that is not a positive finite number, or when not even one pixel fits (a maxSide below 1 admits none).
struct LargestImage { bool ok = false; int width = 0, height = 0; double megapixels = 0.0; };
inline LargestImage LargestImageForMemory(double budgetBytes, double bytesPerPixel, double aspect, int maxSide = 16384) {
  LargestImage out;
  if (!(bytesPerPixel > 0.0) || !(aspect > 0.0) || !std::isfinite(budgetBytes) || !std::isfinite(bytesPerPixel) || !std::isfinite(aspect)) return out;
  auto heightFor = [&](long long w) { return std::max<long long>(1, static_cast<long long>(std::floor(static_cast<double>(w) / aspect + 0.5))); };
  auto fits = [&](long long w) {
    const long long h = heightFor(w);
    return h <= maxSide && static_cast<double>(w) * static_cast<double>(h) * bytesPerPixel <= budgetBytes;
  };
  out.ok = fits(1);  // a budget that is 0, negative or too small for one pixel (and a side limit below 1) fits nothing
  if (out.ok) {
    long long lo = 1, hi = maxSide;
    while (lo < hi) {
      const long long mid = (lo + hi + 1) / 2;
      if (fits(mid)) lo = mid;
      else hi = mid - 1;
    }
    out.width = static_cast<int>(lo);
    out.height = static_cast<int>(heightFor(lo));
    out.megapixels = static_cast<double>(out.width) * out.height / 1e6;
  }
  return out;
}
// The line shown before an export: "Largest image: W x H pixels (M.M megapixels)", or "Largest image: none fits" when ok is false; megapixels with one decimal.
inline std::string LargestImageReport(const LargestImage& l) {
  if (!l.ok) return "Largest image: none fits";
  char buf[96];
  std::snprintf(buf, sizeof buf, "Largest image: %d x %d pixels (%.1f megapixels)", l.width, l.height, l.megapixels);
  return buf;
}

// ---- Frame-rate stretching ------------------------------------------------------------------------------------------------
// An output range stretched in time by the ratio new / old (new above old plays slower and gives more frames): the frames start..end of the source (inclusive) become
// round((end - start + 1) new / old) output frames (halves round up), and output frame f (counted from `start` as well) shows the source time start + (f - start) old / new.
// An old or new range that is not above 0, or an end before the start, gives 0 frames (and the source time of the start for any frame).
inline long long StretchedFrameCount(long long start, long long end, long long oldRange, long long newRange) {
  if (oldRange < 1 || newRange < 1 || end < start) return 0;
  return static_cast<long long>(std::floor(static_cast<double>(end - start + 1) * static_cast<double>(newRange) / static_cast<double>(oldRange) + 0.5));
}
inline double SourceTimeForOutputFrame(long long outFrame, long long start, long long oldRange, long long newRange) {
  if (oldRange < 1 || newRange < 1) return static_cast<double>(start);
  return static_cast<double>(start) + static_cast<double>(outFrame - start) * static_cast<double>(oldRange) / static_cast<double>(newRange);
}

// ---- File names with extension -----------------------------------------------------------------------------------------------
enum class OutputFormat { Png, Jpeg, Tga, Exr, Bmp, Tiff, Hdr };
inline const char* OutputFormatExtension(OutputFormat f) {
  switch (f) {
    case OutputFormat::Png: return ".png";
    case OutputFormat::Jpeg: return ".jpg";
    case OutputFormat::Tga: return ".tga";
    case OutputFormat::Exr: return ".exr";
    case OutputFormat::Bmp: return ".bmp";
    case OutputFormat::Tiff: return ".tif";
    case OutputFormat::Hdr: return ".hdr";
  }
  return "";
}
// The output file name for a base name: with `useExtension` the extension of the format is appended (lower case, JPEG ".jpg", TIFF ".tif"), unless the name already ends with
// it, compared without regard to case (a JPEG name may also end with ".jpeg", a TIFF name with ".tiff"); without it the name is returned as given. An empty name stays empty.
inline std::string OutputFileName(const std::string& name, OutputFormat format, bool useExtension) {
  if (!useExtension || name.empty()) return name;
  auto endsWith = [&](const std::string& ext) {
    if (name.size() < ext.size()) return false;
    for (size_t i = 0; i < ext.size(); ++i)
      if (std::tolower(static_cast<unsigned char>(name[name.size() - ext.size() + i])) != ext[i]) return false;
    return true;
  };
  const std::string ext = OutputFormatExtension(format);
  if (endsWith(ext)) return name;
  if (format == OutputFormat::Jpeg && endsWith(".jpeg")) return name;
  if (format == OutputFormat::Tiff && endsWith(".tiff")) return name;
  return name + ext;
}

// ---- Stamps ---------------------------------------------------------------------------------------------------------------------
// The date stamp: the civil date (proleptic Gregorian calendar, UTC) of a time given as seconds since 1970-01-01 00:00:00 UTC, written "YYYY-MM-DD" (ISO 8601; the year has at
// least 4 digits), by the days-to-civil algorithm for a day count taken with floor division.
inline std::string StampDate(long long unixSeconds) {
  long long days = unixSeconds / 86400;
  if (unixSeconds % 86400 < 0) --days;
  days += 719468;
  const long long era = (days >= 0 ? days : days - 146096) / 146097;
  const long long doe = days - era * 146097;
  const long long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  const long long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const long long mp = (5 * doy + 2) / 153;
  const long long d = doy - (153 * mp + 2) / 5 + 1;
  const long long m = mp < 10 ? mp + 3 : mp - 9;
  const long long y = yoe + era * 400 + (m <= 2 ? 1 : 0);
  char buf[48];
  std::snprintf(buf, sizeof buf, "%04lld-%02lld-%02lld", y, m, d);
  return buf;
}
// The render-time stamp: a duration in seconds written "HH:MM:SS.cc" (hours at least two digits, hundredths of a second rounded to the nearest, carrying into the seconds). A
// duration that is negative, not a number or infinite is written as 00:00:00.00; one above 1e12 seconds counts as 1e12.
inline std::string StampRenderTime(double seconds) {
  long long cs = 0;
  if (seconds > 0.0 && std::isfinite(seconds)) cs = static_cast<long long>(std::floor(std::min(seconds, 1e12) * 100.0 + 0.5));
  const long long h = cs / 360000, m = (cs / 6000) % 60, s = (cs / 100) % 60, c = cs % 100;
  char buf[64];
  std::snprintf(buf, sizeof buf, "%02lld:%02lld:%02lld.%02lld", h, m, s, c);
  return buf;
}

}  // namespace dino8::kernel::outscape
