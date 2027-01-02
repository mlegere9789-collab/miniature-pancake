#pragma once

// Outscape direct sunlight: the air mass along the line to the sun, the illuminance the sun gives on a surface facing it, and
// the dimming by cloud along that line. Header-only and free of the document model, like outscape_calc.h. Angles in degrees where
// the name says so; illuminance in lux.

#include <algorithm>
#include <cmath>
#include <limits>

#include "dino8/kernel/outscape_calc.h"

namespace dino8::kernel::outscape {

// Illuminance of the sun outside the atmosphere on a surface facing it, 133 800 lx (the CIE / Darula-Kittler solar illuminance
// constant, luminous efficacy 98 lm/W of the 1367 W/m2 solar constant).
constexpr double kSolarIlluminanceConstantLux = 133800.0;
// Luminous optical depth of a clear atmosphere at one air mass, chosen so that a clear sun at the zenith gives about 100 klx.
constexpr double kClearSkyOpticalDepth = 0.29;

// Relative optical air mass along the line to a sun at `elevationDeg` above the horizon (Kasten and Young, 1989):
// m = 1 / (sin h + 0.50572 (h + 6.07995)^-1.6364), h in degrees; 1 at the zenith, 38 at the horizon. A sun below the horizon (or
// an unknown elevation) has no line through the air to the surface: +infinity.
inline double AirMassKastenYoung(double elevationDeg) {
  if (!(elevationDeg >= 0.0)) return std::numeric_limits<double>::infinity();
  const double h = std::min(elevationDeg, 90.0);
  return 1.0 / (std::sin(h * kDegToRad) + 0.50572 * std::pow(h + 6.07995, -1.6364));
}

// Direct sun illuminance (lux) on a surface that faces the sun: E = E0 exp(-tau m), with E0 the solar illuminance constant, m the
// air mass above and tau the luminous optical depth of the air (larger is hazier). Zero for a sun below the horizon.
inline double SunNormalIlluminance(double elevationDeg, double opticalDepth = kClearSkyOpticalDepth) {
  if (!(elevationDeg >= 0.0)) return 0.0;
  return kSolarIlluminanceConstantLux * std::exp(-opticalDepth * AirMassKastenYoung(elevationDeg));
}

// Fraction of the direct sun that passes a cloud layer of vertical optical thickness `tauVertical`: the line to the sun crosses
// the layer over 1 / sin(elevation) of its thickness, and the Beer-Lambert law gives exp(-tau / sin h). 1 for no cloud, 0 for a
// sun at or below the horizon.
inline double CloudSunTransmittance(double tauVertical, double elevationDeg) {
  if (!(elevationDeg > 0.0)) return 0.0;
  if (!(tauVertical > 0.0)) return 1.0;
  return std::exp(-tauVertical / std::sin(std::min(elevationDeg, 90.0) * kDegToRad));
}

}  // namespace dino8::kernel::outscape
