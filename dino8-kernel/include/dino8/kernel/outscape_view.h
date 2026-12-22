#pragma once

// Outscape camera geometry: the pinhole camera with its sensor, aspect ratio, lens shift, roll and radial lens distortion,
// the orthographic camera, and the panorama mappings (equirectangular and cube faces). Header-only and free of the
// document model, like outscape_calc.h, so the GL rasteriser, the path tracer and the tests share one definition.
//
// Camera-space convention used throughout: +x to the right of the image, +y up, +z along the viewing direction (a point
// in front of the camera has z > 0). Image convention: pixel (0, 0) is the top-left corner, x grows to the right and y
// grows downwards; "normalised device" (ndc) coordinates run from -1 (left / bottom) to +1 (right / top).

#include <cmath>
#include <limits>

namespace dino8::kernel::outscape {

struct Dir3 { double x = 0.0, y = 0.0, z = 0.0; };

// ---- Frame size from the aspect ratio -----------------------------------------------------------------------------
// The common ratios offered as presets (width : height).
enum class AspectPreset { k16x9, k3x2, k4x3, k5x4, k1x1, k21x9 };
inline double AspectOfPreset(AspectPreset p) {
  switch (p) {
    case AspectPreset::k16x9: return 16.0 / 9.0;
    case AspectPreset::k3x2: return 3.0 / 2.0;
    case AspectPreset::k4x3: return 4.0 / 3.0;
    case AspectPreset::k5x4: return 5.0 / 4.0;
    case AspectPreset::k1x1: return 1.0;
    case AspectPreset::k21x9: return 21.0 / 9.0;
  }
  return 1.0;
}
// Pixel width that follows from a chosen pixel height and aspect ratio: round-half-up of aspect * height, at least one
// pixel. A non-positive height or aspect (or a non-finite one) is refused with 0.
inline int PixelWidthForHeight(int heightPx, double aspect) {
  if (heightPx <= 0 || !(aspect > 0.0) || !std::isfinite(aspect)) return 0;
  const double w = std::floor(aspect * heightPx + 0.5);
  return w < 1.0 ? 1 : static_cast<int>(w);
}
inline double AspectOfSize(int widthPx, int heightPx) { return heightPx > 0 ? static_cast<double>(widthPx) / heightPx : 0.0; }

// ---- Pinhole camera -------------------------------------------------------------------------------------------------
constexpr double kDefaultSensorWidthMm = 36.0;  // the full-frame sensor width the focal length is read against
struct PinholeCamera {
  double focalMm = 24.0;
  double sensorWidthMm = kDefaultSensorWidthMm;
  double aspect = 16.0 / 9.0;  // width / height of the image (the sensor height is sensorWidthMm / aspect)
  double shiftX = 0.0;         // lens shift, fraction of the frame WIDTH; positive moves the image centre to the right
  double shiftY = 0.0;         // lens shift, fraction of the frame HEIGHT; positive moves the image centre up
  double rollRad = 0.0;        // positive rotates the image counter-clockwise on screen about the frame centre
};

// Horizontal field of view across the sensor width: 2 atan(sensor / (2 f)).
inline double HorizontalFov(const PinholeCamera& c) { return 2.0 * std::atan(c.sensorWidthMm / (2.0 * c.focalMm)); }
// Vertical field of view from the horizontal one and the aspect ratio: tan(v/2) = tan(h/2) / aspect.
inline double VerticalFovFromHorizontal(double horizontalFov, double aspect) { return 2.0 * std::atan(std::tan(horizontalFov / 2.0) / aspect); }
inline double HorizontalFovFromVertical(double verticalFov, double aspect) { return 2.0 * std::atan(std::tan(verticalFov / 2.0) * aspect); }
inline double VerticalFov(const PinholeCamera& c) { return VerticalFovFromHorizontal(HorizontalFov(c), c.aspect); }

struct Ndc { double x = 0.0, y = 0.0; bool inFront = false; };
// Projects a camera-space point to normalised device coordinates. The pure pinhole image is (x/z)/tan(h/2), (y/z)/tan(v/2);
// the lens shift then moves the whole image (a shift of s of the frame width is 2 s in ndc), and the roll rotates the
// shifted image about the frame centre, counter-clockwise for a positive angle, in PIXEL space (so a square stays square
// on a non-square frame): the ndc offset is converted to a frame measured in half-heights, rotated, and converted back.
inline Ndc ProjectPinhole(const PinholeCamera& c, double x, double y, double z) {
  Ndc out;
  if (!(z > 0.0)) return out;
  out.inFront = true;
  const double th = std::tan(HorizontalFov(c) / 2.0);
  const double tv = th / c.aspect;
  double nx = (x / z) / th + 2.0 * c.shiftX;
  double ny = (y / z) / tv + 2.0 * c.shiftY;
  // roll in a space with equal units on both axes (half-heights): px = nx * aspect, py = ny
  const double px = nx * c.aspect, py = ny;
  const double cs = std::cos(c.rollRad), sn = std::sin(c.rollRad);
  const double rx = px * cs - py * sn, ry = px * sn + py * cs;
  out.x = rx / c.aspect;
  out.y = ry;
  return out;
}
// ndc -> top-down pixel coordinates of a width x height frame (pixel edges, so the centre of the frame is (w/2, h/2)).
inline void NdcToPixel(const Ndc& n, int widthPx, int heightPx, double* px, double* py) {
  *px = (n.x + 1.0) * 0.5 * widthPx;
  *py = (1.0 - n.y) * 0.5 * heightPx;
}
// Vertical shift that makes a camera held level (no tilt, so vertical lines stay vertical) frame what a camera tilted up by
// `pitchRad` (negative: down) looks at: the direction at the pitch angle hits the level image plane at tan(pitch) / tan(v/2)
// in vertical ndc, so the image has to move by the opposite amount to bring it to the frame centre: a shift of
// -tan(pitch) / (2 tan(v/2)) frame heights (looking up moves the image down).
inline double VerticalShiftForPitch(const PinholeCamera& c, double pitchRad) {
  const double tv = std::tan(HorizontalFov(c) / 2.0) / c.aspect;
  return -0.5 * std::tan(pitchRad) / tv;
}

// ---- Radial lens distortion -----------------------------------------------------------------------------------------
// Brown-Conrady radial terms on ndc coordinates normalised so that the frame corner has radius 1 (half diagonal):
// r_d = r (1 + k1 r^2 + k2 r^4). k1 < 0 pulls points toward the centre (barrel), k1 > 0 pushes them out (pincushion). The
// centre is a fixed point and the displacement is purely radial.
inline void DistortRadial(double k1, double k2, double aspect, double ndcX, double ndcY, double* outX, double* outY) {
  // Convert to half-diagonal units: the half diagonal in half-height units is sqrt(aspect^2 + 1).
  const double halfDiag = std::sqrt(aspect * aspect + 1.0);
  const double ux = ndcX * aspect / halfDiag, uy = ndcY / halfDiag;
  const double r2 = ux * ux + uy * uy;
  const double f = 1.0 + k1 * r2 + k2 * r2 * r2;
  *outX = ndcX * f;
  *outY = ndcY * f;
}

// ---- Orthographic camera --------------------------------------------------------------------------------------------
struct OrthoCamera {
  double widthUnits = 10.0;  // model units across the full image width
  double aspect = 1.0;       // width / height
};
// Parallel projection: the depth is ignored. Returns ndc; the height in model units is widthUnits / aspect.
inline Ndc ProjectOrtho(const OrthoCamera& c, double x, double y, double z) {
  (void)z;  // parallel projection: the depth does not matter
  Ndc out;
  out.inFront = true;
  out.x = x / (c.widthUnits * 0.5);
  out.y = y / (c.widthUnits / c.aspect * 0.5);
  return out;
}
// The ray through pixel (px, py) (continuous top-down pixel coordinates) of a width x height orthographic image: every ray
// has the same direction (the view direction, +z) and the origins lie on the plane z = 0 at the model-unit position of the pixel.
struct Ray3 { Dir3 origin, dir; };
inline Ray3 OrthoPixelRay(const OrthoCamera& c, double px, double py, int widthPx, int heightPx) {
  Ray3 r;
  r.origin = {(px / widthPx - 0.5) * c.widthUnits, (0.5 - py / heightPx) * (c.widthUnits / c.aspect), 0.0};
  r.dir = {0.0, 0.0, 1.0};
  return r;
}
// Pixels per model unit of an orthographic image of the given pixel width.
inline double OrthoPixelsPerUnit(const OrthoCamera& c, int widthPx) { return widthPx / c.widthUnits; }

// ---- Panoramas ------------------------------------------------------------------------------------------------------
struct PanoSize { int width = 0, height = 0; };
// An equirectangular panorama covers 360 x 180 degrees, so it is twice as wide as it is tall. A height that is not positive, or whose double does
// not fit an int (above 1073741823), is refused with a size of 0 x 0.
inline PanoSize PanoramaSizeForHeight(int heightPx) {
  return heightPx > 0 && heightPx <= std::numeric_limits<int>::max() / 2 ? PanoSize{2 * heightPx, heightPx} : PanoSize{};
}
// Direction through the centre of pixel (px, py) (integer indices, top-down) of an equirectangular panorama in camera
// space (+z the view direction, +x right, +y up): longitude grows to the right from the centre column, latitude falls
// from +90 degrees at the top edge to -90 at the bottom edge.
inline Dir3 EquirectPixelDirection(int px, int py, int widthPx, int heightPx) {
  const double kPi = 3.14159265358979323846;
  const double lon = ((px + 0.5) / widthPx - 0.5) * 2.0 * kPi;
  const double lat = (0.5 - (py + 0.5) / heightPx) * kPi;
  return {std::sin(lon) * std::cos(lat), std::sin(lat), std::cos(lon) * std::cos(lat)};
}
// Inverse: continuous pixel coordinates (not rounded) of a direction.
inline void EquirectDirectionToPixel(const Dir3& d, int widthPx, int heightPx, double* px, double* py) {
  const double kPi = 3.14159265358979323846;
  const double len = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
  const double lon = std::atan2(d.x, d.z);
  const double lat = std::asin(d.y / len);
  *px = (lon / (2.0 * kPi) + 0.5) * widthPx;
  *py = (0.5 - lat / kPi) * heightPx;
}

// Cube faces in the order +x, -x, +y, -y, +z, -z. FaceOf picks the face of the largest absolute component and returns
// the face texture coordinates (s, t) in [0, 1] with the origin at the top-left of the face as seen from inside the cube
// looking out through it with the face's "up" at the top (the conventional cube-map layout).
enum CubeFace { kFacePosX = 0, kFaceNegX = 1, kFacePosY = 2, kFaceNegY = 3, kFacePosZ = 4, kFaceNegZ = 5 };
inline int CubeFaceOf(const Dir3& d, double* s, double* t) {
  const double ax = std::fabs(d.x), ay = std::fabs(d.y), az = std::fabs(d.z);
  int face;
  double sc, tc, ma;
  if (ax >= ay && ax >= az) {
    ma = ax;
    if (d.x > 0) { face = kFacePosX; sc = -d.z; tc = -d.y; }
    else { face = kFaceNegX; sc = d.z; tc = -d.y; }
  } else if (ay >= az) {
    ma = ay;
    if (d.y > 0) { face = kFacePosY; sc = d.x; tc = d.z; }
    else { face = kFaceNegY; sc = d.x; tc = -d.z; }
  } else {
    ma = az;
    if (d.z > 0) { face = kFacePosZ; sc = d.x; tc = -d.y; }
    else { face = kFaceNegZ; sc = -d.x; tc = -d.y; }
  }
  *s = 0.5 * (sc / ma + 1.0);
  *t = 0.5 * (tc / ma + 1.0);
  return face;
}
// Direction through the face coordinates (s, t) in [0, 1] of face `face`: the inverse of CubeFaceOf (not normalised).
inline Dir3 CubeFaceDirection(int face, double s, double t) {
  const double sc = 2.0 * s - 1.0, tc = 2.0 * t - 1.0;
  switch (face) {
    case kFacePosX: return {1.0, -tc, -sc};
    case kFaceNegX: return {-1.0, -tc, sc};
    case kFacePosY: return {sc, 1.0, tc};
    case kFaceNegY: return {sc, -1.0, -tc};
    case kFacePosZ: return {sc, -tc, 1.0};
    default: return {-sc, -tc, -1.0};
  }
}

}  // namespace dino8::kernel::outscape
