#pragma once

// Outscape stereo panorama: the image layout of the two eyes and the eye positions of an omnidirectional stereo projection. Header-only and free
// of the document model, like outscape_calc.h. Lengths in metres; directions in the camera frame (+x right, +y up, +z along the view direction).

#include <cmath>

#include "dino8/kernel/outscape_view.h"

namespace dino8::kernel::outscape {

// The average human distance between the eyes, 64 mm.
constexpr double kDefaultEyeSeparationMetres = 0.064;
enum class StereoLayout { Stacked, SideBySide };
// The settings of a stereo panorama: the eye separation (settable, 64 mm unless set) and how the two eye images share the file.
struct StereoPanoSettings {
  double separationMetres = kDefaultEyeSeparationMetres;
  StereoLayout layout = StereoLayout::Stacked;
};
struct StereoPanoImage {
  int width = 0, height = 0;                       // size of the whole file
  int leftX = 0, leftY = 0, rightX = 0, rightY = 0;  // top-left corner of each eye's image in the file
  int eyeWidth = 0, eyeHeight = 0;
};
// The file that holds both eyes of a panorama whose single-eye image is eyeWidth x eyeHeight: stacked puts the left eye on top and the right eye
// below it (file eyeWidth x 2 eyeHeight), side by side the left eye on the left and the right eye to its right (2 eyeWidth x eyeHeight). A size
// below 1 x 1 gives an all-zero result.
inline StereoPanoImage StereoPanoLayoutFor(StereoLayout layout, int eyeWidth, int eyeHeight) {
  StereoPanoImage r;
  if (eyeWidth < 1 || eyeHeight < 1) return r;
  r.eyeWidth = eyeWidth;
  r.eyeHeight = eyeHeight;
  if (layout == StereoLayout::Stacked) {
    r.width = eyeWidth; r.height = 2 * eyeHeight; r.rightY = eyeHeight;
  } else {
    r.width = 2 * eyeWidth; r.height = eyeHeight; r.rightX = eyeWidth;
  }
  return r;
}
// Where the eye sits for the panorama pixel column that looks along longitude `lonRad` (0 along +z, growing toward +x): the rig centre moved by half the
// eye separation to the side of that viewing direction, the right eye toward (cos lon, 0, -sin lon) (the horizontal right of the ray) and the left eye
// the other way (the omnidirectional stereo projection). The two eyes of a column are exactly one separation apart, on the line at right angles to
// the ray, and the rig centre is halfway between them.
inline Dir3 StereoEyeOrigin(double lonRad, bool rightEye, double separationMetres) {
  const double half = 0.5 * separationMetres * (rightEye ? 1.0 : -1.0);
  return {half * std::cos(lonRad), 0.0, -half * std::sin(lonRad)};
}

}  // namespace dino8::kernel::outscape
