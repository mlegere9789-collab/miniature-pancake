#pragma once

// Outscape camera model, part two: the sensor fit rule, the equidistant fisheye map, the stereo rig for the three
// convergence modes, the passepartout and the composition guides. Header-only and free of the document model, like
// outscape_view.h whose camera-space convention it shares: +x to the right of the image, +y up, +z along the viewing
// direction; ndc runs from -1 (left / bottom) to +1 (right / top); pixel (0, 0) is the top-left corner.

#include <algorithm>
#include <cmath>
#include <vector>

#include "dino8/kernel/outscape_view.h"

namespace dino8::kernel::outscape {

// ---- Sensor fit ---------------------------------------------------------------------------------------------------
// The one sensor size of a camera is laid along ONE image dimension: the width (Horizontal), the height (Vertical) or,
// for Auto, the longer of the two (the width when the frame is square). The other dimension then covers the same length
// per pixel, so its sensor extent is the sensor size times (its pixels / the fitted dimension's pixels).
enum class SensorFit { Auto, Horizontal, Vertical };
struct SensorExtent {
  double widthMm = 0.0, heightMm = 0.0;
  bool fitsWidth = true;  // true when the sensor size was laid along the width
};
inline SensorExtent SensorExtentForFit(double sensorMm, int widthPx, int heightPx, SensorFit fit) {
  SensorExtent e;
  if (widthPx <= 0 || heightPx <= 0) return e;
  bool alongWidth = fit == SensorFit::Horizontal || (fit == SensorFit::Auto && widthPx >= heightPx);
  e.fitsWidth = alongWidth;
  if (alongWidth) {
    e.widthMm = sensorMm;
    e.heightMm = sensorMm * heightPx / widthPx;
  } else {
    e.heightMm = sensorMm;
    e.widthMm = sensorMm * widthPx / heightPx;
  }
  return e;
}
struct FovPair {
  double horizontal = 0.0, vertical = 0.0;  // radians
};
inline FovPair FieldOfViewForFit(double sensorMm, double focalMm, int widthPx, int heightPx, SensorFit fit) {
  const SensorExtent e = SensorExtentForFit(sensorMm, widthPx, heightPx, fit);
  return {2.0 * std::atan(e.widthMm / (2.0 * focalMm)), 2.0 * std::atan(e.heightMm / (2.0 * focalMm))};
}

// ---- Equidistant fisheye -------------------------------------------------------------------------------------------
// The image is a circle inscribed in the frame; the image radius grows in proportion to the angle theta from the view
// axis (r = f theta), and the field of view `fov` is the full angle across the circle, so the circle edge is theta =
// fov / 2. The ndc radius is theta / (fov / 2) and the azimuth of the direction is kept.
struct FisheyePoint {
  double x = 0.0, y = 0.0;   // ndc on the image circle (radius 1 = the circle edge)
  bool inside = false;       // false beyond the field of view
};
inline FisheyePoint FisheyeProject(double fovRad, double dx, double dy, double dz) {
  FisheyePoint p;
  const double rho = std::sqrt(dx * dx + dy * dy);
  if (rho == 0.0 && dz == 0.0) return p;
  const double theta = std::atan2(rho, dz);
  const double r = theta / (fovRad / 2.0);
  if (rho > 0.0) {
    p.x = r * dx / rho;
    p.y = r * dy / rho;
  }
  p.inside = r <= 1.0;
  return p;
}
// The unit direction seen at an ndc point of the circle; false outside it.
inline bool FisheyeDirection(double fovRad, double ndcX, double ndcY, Dir3* out) {
  const double r = std::sqrt(ndcX * ndcX + ndcY * ndcY);
  if (r > 1.0) return false;
  const double theta = r * (fovRad / 2.0);
  if (r == 0.0) {
    *out = {0.0, 0.0, 1.0};
    return true;
  }
  const double s = std::sin(theta);
  *out = {s * ndcX / r, s * ndcY / r, std::cos(theta)};
  return true;
}

// ---- Stereo rig: the three convergence modes ---------------------------------------------------------------------
// The two eyes sit half the interocular distance to the left and right of the rig centre. Zero parallax (a point that
// has the same image position in both eyes) is at the convergence distance D straight ahead:
//   Parallel: both eyes look straight ahead, nothing converges (a point at infinity has zero parallax).
//   OffAxis:  both look straight ahead, each image is shifted (a lens shift of a fraction of the frame width) so that
//             the point at D lands at the image centre: shift = e f / (D sensorWidth) for the eye at x = e.
//   ToeIn:    each eye turns toward the point at D: a yaw of atan(-e / D) (positive turns toward +x).
enum class ConvergenceMode { Parallel, OffAxis, ToeIn };
struct StereoEye {
  double x = 0.0;       // position across the rig, in the unit of the distances
  double yawRad = 0.0;  // rotation about the vertical axis, positive turns the view toward +x
  double shiftX = 0.0;  // lens shift as a fraction of the frame width, positive moves the image to the right
};
inline StereoEye StereoEyeFor(ConvergenceMode mode, bool rightEye, double interocular, double convergenceDistance,
                              double focalMm, double sensorWidthMm) {
  StereoEye e;
  e.x = (rightEye ? 0.5 : -0.5) * interocular;
  if (mode == ConvergenceMode::OffAxis) e.shiftX = e.x * focalMm / (convergenceDistance * sensorWidthMm);
  if (mode == ConvergenceMode::ToeIn) e.yawRad = std::atan2(-e.x, convergenceDistance);
  return e;
}

// ---- Passepartout ------------------------------------------------------------------------------------------------
// Outside the camera frame the view is darkened by `opacity` (0 leaves it, 1 makes it black): value * (1 - opacity);
// inside the frame (edges included) nothing changes. The frame is the pixel rectangle [x0, x1] x [y0, y1], inclusive.
inline double PassepartoutValue(double value, double opacity, int px, int py, int x0, int y0, int x1, int y1) {
  const double a = std::min(std::max(opacity, 0.0), 1.0);
  const bool inside = px >= x0 && px <= x1 && py >= y0 && py <= y1;
  return inside ? value : value * (1.0 - a);
}

// ---- Composition guides --------------------------------------------------------------------------------------------
// Line segments in ndc of the camera frame: (x0, y0) to (x1, y1).
struct GuideLine {
  double x0, y0, x1, y1;
};
enum class GuideKind { Center, CenterDiagonal, Thirds, GoldenRatio };
inline std::vector<GuideLine> CompositionGuide(GuideKind kind) {
  constexpr double kPhi = 1.6180339887498948482;
  switch (kind) {
    case GuideKind::Center: return {{0, -1, 0, 1}, {-1, 0, 1, 0}};
    case GuideKind::CenterDiagonal: return {{-1, -1, 1, 1}, {-1, 1, 1, -1}};
    case GuideKind::Thirds: {  // the frame is cut into thirds: ndc +-1/3
      const double t = 1.0 / 3.0;
      return {{-t, -1, -t, 1}, {t, -1, t, 1}, {-1, -t, 1, -t}, {-1, t, 1, t}};
    }
    case GuideKind::GoldenRatio: {  // the larger part is 1/phi of the side: lines at 0.618 and 0.382 of the frame
      const double a = 2.0 / kPhi - 1.0, b = 1.0 - 2.0 / kPhi;  // ndc of 1/phi and 1 - 1/phi of the side
      return {{b, -1, b, 1}, {a, -1, a, 1}, {-1, b, 1, b}, {-1, a, 1, a}};
    }
  }
  return {};
}

}  // namespace dino8::kernel::outscape
