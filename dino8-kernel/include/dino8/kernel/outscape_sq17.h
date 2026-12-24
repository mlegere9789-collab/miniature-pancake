#pragma once

// Outscape camera and light settings, part three: the clip range of a camera and the culling of objects outside the view, the
// aperture value, the sample points of a jittered lens for depth of field, the blend (edge softness) of a spot light, the diffuse and
// specular multipliers of a light, the extraction of a sun from a bright environment map, the waveform scope of an image and the
// texture coordinates of a real-world tile size. Header-only and free of the document model, like outscape_calc.h.
//
// Camera space is the one of outscape_view.h: +x to the right, +y up, +z along the viewing direction; lengths in one unit.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <vector>

#include "dino8/kernel/outscape_anim.h"
#include "dino8/kernel/outscape_brdf.h"
#include "dino8/kernel/outscape_calc.h"
#include "dino8/kernel/outscape_scatter.h"
#include "dino8/kernel/outscape_shade.h"
#include "dino8/kernel/outscape_view.h"

namespace dino8::kernel::outscape {

// ---- Clip range ---------------------------------------------------------------------------------------------------------
// A camera draws what lies between its clip start (near) and clip end (far) along the viewing axis. A range is valid when both are finite,
// the start is positive and the end is greater than the start.
struct ClipRange {
  double nearDist = 0.1, farDist = 1000.0;
};
inline bool ClipRangeValid(const ClipRange& c) {
  return std::isfinite(c.nearDist) && std::isfinite(c.farDist) && c.nearDist > 0.0 && c.farDist > c.nearDist;
}
// A point at depth z (its distance along the viewing axis) is drawn when near <= z <= far: both limits belong to the range. An invalid range
// draws nothing.
inline bool InsideClipRange(const ClipRange& c, double z) { return ClipRangeValid(c) && z >= c.nearDist && z <= c.farDist; }
// The depth-buffer value in [0, 1] of a point inside the range: 0 at the clip start, 1 at the clip end, and the perspective divide in between,
// d = far (z - near) / (z (far - near)), so that 1/z is linear in d. NaN for a point outside the range or an invalid range.
inline double ClipDepth01(const ClipRange& c, double z) {
  if (!InsideClipRange(c, z)) return std::numeric_limits<double>::quiet_NaN();
  return c.farDist * (z - c.nearDist) / (z * (c.farDist - c.nearDist));
}
// The part of a line segment whose end depths are z0 (at parameter 0) and z1 (at parameter 1) that lies inside the range, as the parameter
// interval [*t0, *t1] (t0 <= t1). False when nothing of the segment is inside (or the range is invalid).
inline bool ClipSegmentDepth(const ClipRange& c, double z0, double z1, double* t0, double* t1) {
  if (!ClipRangeValid(c)) return false;
  double lo = 0.0, hi = 1.0;
  if (z0 == z1) {
    if (!(z0 >= c.nearDist && z0 <= c.farDist)) return false;
  } else {
    double ta = (c.nearDist - z0) / (z1 - z0), tb = (c.farDist - z0) / (z1 - z0);
    if (ta > tb) std::swap(ta, tb);
    lo = std::max(lo, ta);
    hi = std::min(hi, tb);
  }
  if (lo > hi) return false;
  *t0 = lo;
  *t1 = hi;
  return true;
}

// ---- Culling of objects outside the camera view -----------------------------------------------------------------------------
// Whether a bounding sphere (centre x, y, z in camera space, radius r) must be kept: false only when the sphere lies wholly outside one of the
// six planes of the view volume (left, right, bottom, top, clip start, clip end). `margin` widens every plane outwards by that distance, so an
// object that is just outside the frame is still kept. The side planes follow the field of view and the lens shift of the camera (the image of
// a point at depth z spans x / z in [-t (1 + 2 sx), t (1 - 2 sx)], t = tan(half horizontal fov), likewise for y with the vertical half angle).
// A camera with a roll is never culled by the side planes (the pyramid is not axis aligned then): only the clip range applies.
inline bool SphereIntersectsView(const PinholeCamera& cam, const ClipRange& clip, double x, double y, double z, double r, double margin = 0.0) {
  if (!ClipRangeValid(clip) || !(r >= 0.0) || !(margin >= 0.0)) return false;
  const double rr = r + margin;
  if (z + rr < clip.nearDist || z - rr > clip.farDist) return false;
  if (cam.rollRad != 0.0) return true;
  const double th = std::tan(HorizontalFov(cam) / 2.0), tv = th / cam.aspect;
  // inward-pointing plane through the camera origin with slope a: (a z -+ x) / sqrt(1 + a^2) is the signed distance to the plane
  auto outside = [&](double a, double signedCoord) { return (a * z + signedCoord) / std::sqrt(1.0 + a * a) < -rr; };
  if (outside(th * (1.0 - 2.0 * cam.shiftX), -x)) return false;  // right plane
  if (outside(th * (1.0 + 2.0 * cam.shiftX), x)) return false;   // left plane
  if (outside(tv * (1.0 - 2.0 * cam.shiftY), -y)) return false;  // top plane
  if (outside(tv * (1.0 + 2.0 * cam.shiftY), y)) return false;   // bottom plane
  return true;
}

// ---- Aperture value ---------------------------------------------------------------------------------------------------------
// The aperture (entrance pupil) diameter of a lens of focal length f at f-number N is f / N, in the unit of f. Refused with -1 for a focal
// length or f-number that is not positive and finite.
inline double ApertureDiameter(double focal, double fNumber) {
  if (!std::isfinite(focal) || !std::isfinite(fNumber) || !(focal > 0.0) || !(fNumber > 0.0)) return -1.0;
  return focal / fNumber;
}

// ---- Depth of field by a jittered lens ---------------------------------------------------------------------------------------
// n sample points on a lens disc of the given radius (the aperture radius): the points of a Vogel spiral, r_i = R sqrt((i + 1/2) / n) at the
// angle i * golden angle (pi (3 - sqrt 5)), which cover the disc evenly. An empty list for n < 1 or a radius that is not positive and finite.
inline std::vector<Pt2> ApertureSamples(int n, double radius) {
  std::vector<Pt2> out;
  if (n < 1 || !std::isfinite(radius) || !(radius > 0.0)) return out;
  const double golden = 3.14159265358979323846 * (3.0 - std::sqrt(5.0));
  out.reserve(static_cast<size_t>(n));
  for (int i = 0; i < n; ++i) {
    const double rr = radius * std::sqrt((i + 0.5) / n);
    out.push_back({rr * std::cos(i * golden), rr * std::sin(i * golden)});
  }
  return out;
}
// Where on the sensor a lateral object position `objectLateral` at distance `objectDistance` is imaged through the lens point at offset
// `lensOffset` from the lens centre (all in one length unit), for a thin lens of focal length f focused at `focusDistance` (the sensor sits at
// v_f = f s_f / (s_f - f) behind the lens). The lens makes the image point of the object at v = f s / (s - f) with lateral position
// -X v / s; the ray through the lens point reaches the sensor plane at  p = d + (x_img - d) v_f / v. Needs focusDistance, objectDistance > f.
inline double LensSensorPosition(double focal, double focusDistance, double objectDistance, double objectLateral, double lensOffset) {
  const double v = focal * objectDistance / (objectDistance - focal);
  const double vf = focal * focusDistance / (focusDistance - focal);
  const double xImg = -objectLateral * v / objectDistance;
  return lensOffset + (xImg - lensOffset) * vf / v;
}

// ---- Sun as one parallel light -----------------------------------------------------------------------------------------------
// The sun is one parallel light: every point of the model is lit from the same direction `towardSun` (a unit vector from the model toward the sun,
// z up). The shadow of a point on the ground plane z = 0 is where the ray from the point away from the sun meets the plane:
// shadow = point - towardSun * (point.z / towardSun.z). False when the sun is not above the horizon (towardSun.z <= 0) or the point is below the ground.
inline bool ShadowOnGroundPlane(const Pt3& point, const Pt3& towardSun, Pt3* shadow) {
  if (!(towardSun.z > 0.0) || !(point.z >= 0.0)) return false;
  const double k = point.z / towardSun.z;
  *shadow = {point.x - towardSun.x * k, point.y - towardSun.y * k, 0.0};
  return true;
}

// ---- Spot light blend -------------------------------------------------------------------------------------------------------
// The blend of a spot light (0 hard edge .. 1 softest, clamped to that range) sets how much of the cone is soft: the inner angle, up to which
// the light is at full strength, is outer * (1 - blend).
inline double SpotInnerAngleForBlend(double outerAngle, double blend) { return outerAngle * (1.0 - std::min(1.0, std::max(0.0, blend))); }
// Relative strength at angle theta from the spot axis: 1 inside the inner angle, 0 beyond the outer angle, the smoothstep between.
inline double SpotStrengthWithBlend(double theta, double outerAngle, double blend) {
  return SpotConeFalloff(theta, SpotInnerAngleForBlend(outerAngle, blend), outerAngle);
}

// ---- Diffuse and specular multipliers of a light -------------------------------------------------------------------------
// Every light has a diffuse and a specular multiplier (default 1) that scale how much of the surface's diffuse lobe and of its specular lobe
// that light adds. A negative multiplier counts as 0, a value that is not finite counts as the default 1.
struct LightMultipliers {
  double diffuse = 1.0, specular = 1.0;
};
inline double SanitiseLightMultiplier(double m) { return std::isfinite(m) ? std::max(m, 0.0) : 1.0; }
// Reflected radiance of a surface lit with the irradiance E (the light's strength times the cosine of the incidence, not negative): the diffuse
// lobe times its multiplier plus the specular lobe times its multiplier, times E.
inline Rgb3 ShadeLobesWithMultipliers(const BrdfLobes& lobes, const LightMultipliers& m, double irradiance) {
  const double e = std::max(irradiance, 0.0), md = SanitiseLightMultiplier(m.diffuse), ms = SanitiseLightMultiplier(m.specular);
  return {e * (md * lobes.diffuse.r + ms * lobes.specular.r), e * (md * lobes.diffuse.g + ms * lobes.specular.g),
          e * (md * lobes.diffuse.b + ms * lobes.specular.b)};
}

// ---- Sun extraction from an environment map -------------------------------------------------------------------------------
// An equirectangular environment of w x h luminance values (row-major, top row first; the pixel directions of EquirectPixelDirection). A
// positive sun threshold caps every pixel at the threshold and moves the excess into one sun light: sunIrradiance is the sum over the pixels of
// the excess times the solid angle of the pixel, sunDirection the unit direction of the excess-weighted sum of the pixel directions. A threshold
// that is not positive (or not finite) switches the extraction off and leaves the map unchanged. Excesses that cancel in direction (the weighted
// direction sum is below 1e-9 of the irradiance, as for two opposite pixels of equal excess) give the irradiance but no direction: hasSun stays false.
// A size that does not match the data gives an empty result. The solid angle of a pixel row is the band 2 pi / w (sin(lat_top) - sin(lat_bottom)).
struct SunExtraction {
  std::vector<double> clamped;
  double sunIrradiance = 0.0;
  Dir3 sunDirection{0.0, 1.0, 0.0};
  bool hasSun = false;
};
inline double EnvironmentPixelSolidAngle(int py, int w, int h) {
  const double kPiLocal = 3.14159265358979323846;
  const double latTop = (0.5 - static_cast<double>(py) / h) * kPiLocal, latBottom = (0.5 - static_cast<double>(py + 1) / h) * kPiLocal;
  return 2.0 * kPiLocal / w * (std::sin(latTop) - std::sin(latBottom));
}
inline SunExtraction ExtractSunFromEnvironment(const std::vector<double>& lum, int w, int h, double threshold) {
  SunExtraction out;
  if (w < 1 || h < 1 || lum.size() != static_cast<size_t>(w) * static_cast<size_t>(h)) return out;
  out.clamped = lum;
  if (!std::isfinite(threshold) || !(threshold > 0.0)) return out;
  double sx = 0.0, sy = 0.0, sz = 0.0;
  for (int py = 0; py < h; ++py) {
    const double omega = EnvironmentPixelSolidAngle(py, w, h);
    for (int px = 0; px < w; ++px) {
      const double l = lum[static_cast<size_t>(py) * w + px];
      if (!(l > threshold)) continue;
      const double excess = l - threshold;
      out.clamped[static_cast<size_t>(py) * w + px] = threshold;
      const Dir3 d = EquirectPixelDirection(px, py, w, h);
      out.sunIrradiance += excess * omega;
      sx += excess * omega * d.x;
      sy += excess * omega * d.y;
      sz += excess * omega * d.z;
    }
  }
  const double n = std::sqrt(sx * sx + sy * sy + sz * sz);
  if (out.sunIrradiance > 0.0 && n > 1e-9 * out.sunIrradiance) {  // pixels that cancel in direction (opposite, equal excess) leave no direction to report
    out.hasSun = true;
    out.sunDirection = {sx / n, sy / n, sz / n};
  }
  return out;
}

// ---- Waveform scope --------------------------------------------------------------------------------------------------------
// The waveform of a w x h luminance plane (row-major): for every image column, a histogram of the column's values over `bins` equal bins of
// [0, 1]: result[column * bins + bin] is the number of pixels of that column whose value falls in the bin. A value v goes to bin floor(v bins);
// a value of 1 or more goes to the top bin and a value below 0 (or NaN) to the bottom bin. Empty for a size that does not match, w or h below 1
// or bins below 1.
inline std::vector<int> WaveformScope(const std::vector<double>& lum, int w, int h, int bins) {
  std::vector<int> out;
  if (w < 1 || h < 1 || bins < 1 || lum.size() != static_cast<size_t>(w) * static_cast<size_t>(h)) return out;
  out.assign(static_cast<size_t>(w) * static_cast<size_t>(bins), 0);
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      const double v = lum[static_cast<size_t>(y) * w + x];
      int b = 0;
      if (v >= 1.0) b = bins - 1;
      else if (v > 0.0) b = std::min(bins - 1, static_cast<int>(std::floor(v * bins)));
      ++out[static_cast<size_t>(x) * bins + b];
    }
  return out;
}

// ---- Texture tile size -----------------------------------------------------------------------------------------------------
// A material texture covers a real-world tile of tileWidth x tileHeight (model units) and repeats across the surface: a surface point at (x, y)
// has the texture coordinates u = x / tileWidth, v = y / tileHeight, and the part of them inside the tile is the fractional part. A tile side
// that is not positive and finite gives NaN coordinates.
struct TextureUv {
  double u = 0.0, v = 0.0;
};
inline TextureUv TileTextureCoordinates(double x, double y, double tileWidth, double tileHeight) {
  const double nan = std::numeric_limits<double>::quiet_NaN();
  if (!(tileWidth > 0.0) || !(tileHeight > 0.0) || !std::isfinite(tileWidth) || !std::isfinite(tileHeight)) return {nan, nan};
  return {x / tileWidth, y / tileHeight};
}
inline TextureUv TileTextureWrapped(double x, double y, double tileWidth, double tileHeight) {
  const TextureUv t = TileTextureCoordinates(x, y, tileWidth, tileHeight);
  return {WrapRepeat(t.u), WrapRepeat(t.v)};
}

}  // namespace dino8::kernel::outscape
