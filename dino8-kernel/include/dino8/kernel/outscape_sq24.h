#pragma once

// Outscape part five (wave 24): the rotation and flip of a texture about its centre, the normal of a bump (height) map, the lighting of the back of a single
// sided surface, the ghost images of a bright lens source, a photometric pattern with a light colour, and the drift, apparent size and parallax of a cloud
// layer. Header-only and free of the document model, like outscape_calc.h. Colours are scene-linear Rec.709 RGB; angles are in degrees where the name or
// the comment says so.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <vector>

#include "dino8/kernel/outscape_anim.h"
#include "dino8/kernel/outscape_calc.h"
#include "dino8/kernel/outscape_light.h"
#include "dino8/kernel/outscape_shade.h"
#include "dino8/kernel/outscape_sq21.h"

namespace dino8::kernel::outscape {

// ---- Texture rotation and flip ----------------------------------------------------------------------------------------------
// A texture coordinate pair (u, v) in 0..1 across the image; the centre of the texture is (1/2, 1/2).
struct TexCoord { double u = 0.0, v = 0.0; };
// The placement of a texture on a surface: first the flips (u -> 1 - u, v -> 1 - v: a mirror through the centre line), then a counter-clockwise rotation by
// `rotationDeg` about the centre of the texture (u, v measured with v up, so 90 degrees takes the offset (du, dv) from the centre to (-dv, du)).
struct TexTransform {
  double rotationDeg = 0.0;
  bool flipU = false, flipV = false;
};
namespace detail24 {
// cos and sin of an angle in degrees, exact for the multiples of 90 degrees (so a quarter turn moves the coordinates without rounding error).
inline void CosSinDeg(double deg, double* c, double* s) {
  double r = std::isfinite(deg) ? deg - 360.0 * std::floor(deg / 360.0) : 0.0;  // 0 <= r < 360
  if (r == 90.0) { *c = 0.0; *s = 1.0; }
  else if (r == 180.0) { *c = -1.0; *s = 0.0; }
  else if (r == 270.0) { *c = 0.0; *s = -1.0; }
  else { *c = std::cos(r * kDegToRad); *s = std::sin(r * kDegToRad); }
}
}  // namespace detail24
// Where the image point (u, v) shows up on the surface once the texture is flipped and rotated: the flip first, then the rotation about (1/2, 1/2). An angle that
// is not a number counts as 0.
inline TexCoord TransformTexCoord(const TexCoord& p, const TexTransform& t) {
  double du = p.u - 0.5, dv = p.v - 0.5;
  if (t.flipU) du = -du;
  if (t.flipV) dv = -dv;
  double c, s;
  detail24::CosSinDeg(t.rotationDeg, &c, &s);
  return {0.5 + c * du - s * dv, 0.5 + s * du + c * dv};
}
// The inverse: the image point that shows at the surface point (u, v) (what a renderer reads the image at): the rotation back by the angle, then the flips.
inline TexCoord InverseTransformTexCoord(const TexCoord& q, const TexTransform& t) {
  double du = q.u - 0.5, dv = q.v - 0.5;
  double c, s;
  detail24::CosSinDeg(t.rotationDeg, &c, &s);
  const double ru = c * du + s * dv, rv = -s * du + c * dv;
  return {0.5 + (t.flipU ? -ru : ru), 0.5 + (t.flipV ? -rv : rv)};
}

// ---- Bump map ----------------------------------------------------------------------------------------------------------------
struct BumpVec { double x = 0.0, y = 0.0, z = 1.0; };
// The tangent-space unit normal of a height map at pixel (x, y). The map holds heights (in length units) row-major, `w` columns by `rows` rows; a pixel is
// `texelW` long along +x (increasing column) and `texelH` along +y (increasing row). The slope is the central difference of the two neighbours along each axis (a
// neighbour beyond the edge is replaced by the edge pixel itself, so at an edge the difference is one sided over one pixel), the slope is multiplied by
// `heightScale` and the normal is (-sx, -sy, 1) / length: a surface that rises along +x leans its normal toward -x. A map that does not match its size, a pixel
// outside it, a pixel size that is not positive or a scale that is not a finite number gives the flat normal (0, 0, 1).
inline BumpVec BumpNormalFromHeightMap(const std::vector<double>& height, int w, int rows, int x, int y, double texelW, double texelH, double heightScale) {
  if (height.size() != static_cast<size_t>(w) * static_cast<size_t>(rows) || x < 0 || y < 0 || x >= w || y >= rows) return {};  // (a pixel exists only when the size is positive)
  if (!(texelW > 0.0) || !(texelH > 0.0) || !std::isfinite(texelW) || !std::isfinite(texelH) || !std::isfinite(heightScale)) return {};
  const int x0 = std::max(x - 1, 0), x1 = std::min(x + 1, w - 1), y0 = std::max(y - 1, 0), y1 = std::min(y + 1, rows - 1);
  const double dhdx = x1 > x0 ? (height[static_cast<size_t>(y) * w + x1] - height[static_cast<size_t>(y) * w + x0]) / ((x1 - x0) * texelW) : 0.0;
  const double dhdy = y1 > y0 ? (height[static_cast<size_t>(y1) * w + x] - height[static_cast<size_t>(y0) * w + x]) / ((y1 - y0) * texelH) : 0.0;
  const double sx = dhdx * heightScale, sy = dhdy * heightScale;
  const double len = std::sqrt(sx * sx + sy * sy + 1.0);
  return {-sx / len, -sy / len, 1.0 / len};
}

// ---- Two sided surfaces ------------------------------------------------------------------------------------------------------
// The normal used for shading a surface that has no closed volume behind it: the stored unit normal `n` when the viewer is on its front side, and the
// reversed normal when the viewer is behind the surface (the dot product with the direction to the viewer is negative). At exactly grazing view the normal is kept.
inline Pt3 TwoSidedNormal(const Pt3& n, const Pt3& toViewer) { return Dot(n, toViewer) < 0.0 ? n * -1.0 : n; }
// The diffuse cosine factor of a point of such a surface: the cosine between the normal chosen for the viewer and the unit direction to the light, 0 when the light is
// on the other side of the surface from the viewer.
inline double TwoSidedDiffuseFactor(const Pt3& n, const Pt3& toLight, const Pt3& toViewer) {
  return std::max(0.0, Dot(TwoSidedNormal(n, toViewer), toLight));
}

// ---- Lens ghosts -------------------------------------------------------------------------------------------------------------
struct GhostPoint { double x = 0.0, y = 0.0; };
// The ghost offsets used when none are given: three images on the far side of the frame centre from the source (-1.2, -0.7, -0.3 of the way from the centre to the
// source, mirrored through the centre) and one on the source's own side (0.5). A source at or beyond the frame size is outside, so a frame without size has no ghosts.
inline std::vector<double> DefaultGhostOffsets() { return {-1.2, -0.7, -0.3, 0.5}; }
// The ghost images of a bright source at the pixel position (sx, sy) of a w x h frame (continuous coordinates, 0..w by 0..h, the frame centre at (w/2, h/2)):
// ghost k sits at the centre plus offsets[k] times the vector from the centre to the source, so every ghost lies on the straight line through the centre and the
// source. A source outside the frame (x or y below 0 or at or beyond the size, or not a number) makes no ghosts.
inline std::vector<GhostPoint> LensGhostPositions(double sx, double sy, int w, int h, const std::vector<double>& offsets) {
  std::vector<GhostPoint> out;
  if (!(sx >= 0.0) || !(sy >= 0.0) || !(sx < w) || !(sy < h)) return out;  // (a frame without size has no pixel that the source could be in)
  const double cx = 0.5 * w, cy = 0.5 * h;
  for (double t : offsets) out.push_back({cx + t * (sx - cx), cy + t * (sy - cy)});
  return out;
}

// ---- Photometric pattern with a light colour -------------------------------------------------------------------------------
// The luminous intensity (cd) of a photometric light in the direction (vDeg, hDeg) of the file's table, turned by `rotationDeg` about its axis, per colour
// channel: the candela of the pattern times the colour of the light (so the pattern keeps its shape in every channel and the channels differ by the colour).
inline Rgb3 IesIntensityWithColour(const IesProfile& p, double vDeg, double hDeg, double rotationDeg, const Rgb3& colour) {
  const double cd = IesCandelaRotated(p, vDeg, hDeg, rotationDeg);
  return {cd * colour.r, cd * colour.g, cd * colour.b};
}
// The same with the colour of a blackbody at `kelvin` (BlackbodyRgb: the largest channel 1, so the candela of the file is kept in the strongest channel).
inline Rgb3 IesIntensityAtTemperature(const IesProfile& p, double vDeg, double hDeg, double rotationDeg, double kelvin) {
  return IesIntensityWithColour(p, vDeg, hDeg, rotationDeg, BlackbodyRgb(kelvin));
}

// ---- Cloud layer -------------------------------------------------------------------------------------------------------------
// A layer of clouds is a horizontal plane `altitude` above the camera (a length above 0). A point of it is (x, y) in the horizontal plane with the camera at (camX, camY)
// directly below the origin of the layer's coordinates when camX = camY = 0.
// The position of a cloud feature that was at (x0, y0) after `seconds` of drift at `speed` (length per second) toward the compass-free direction `directionDeg`
// (counter-clockwise from +x): (x0 + speed t cos d, y0 + speed t sin d).
inline GhostPoint CloudDriftPosition(double x0, double y0, double speed, double directionDeg, double seconds) {
  double c, s;
  detail24::CosSinDeg(directionDeg, &c, &s);
  return {x0 + speed * seconds * c, y0 + speed * seconds * s};
}
// The unit direction (x east-like, y, z up) from a camera at (camX, camY, 0) to the point (x, y) of a cloud layer at height `altitude`; the zero vector for an altitude
// that is not above the camera.
inline Pt3 CloudLayerDirection(double x, double y, double altitude, double camX = 0.0, double camY = 0.0) {
  if (!(altitude > 0.0) || !std::isfinite(altitude)) return {0.0, 0.0, 0.0};
  const Pt3 d{x - camX, y - camY, altitude};
  return d * (1.0 / Norm(d));
}
// The angle (radians) between the directions to two points of the layer, as seen from the camera.
inline double CloudAngularSeparation(double x1, double y1, double x2, double y2, double altitude, double camX = 0.0, double camY = 0.0) {
  if (!(altitude > 0.0) || !std::isfinite(altitude)) return 0.0;
  const Pt3 a = CloudLayerDirection(x1, y1, altitude, camX, camY), b = CloudLayerDirection(x2, y2, altitude, camX, camY);
  return std::acos(std::min(1.0, std::max(-1.0, Dot(a, b))));
}

}  // namespace dino8::kernel::outscape
