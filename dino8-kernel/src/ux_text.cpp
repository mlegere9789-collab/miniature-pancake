#include "dino8/kernel/ux_text.h"

#include <cstdio>

namespace dino8::kernel::ux {

std::string FormatLength(double value, UnitSystem unit, int decimals) {
  if (decimals < 0) decimals = 0;
  if (decimals > 12) decimals = 12;
  char buf[64];
  std::snprintf(buf, sizeof buf, "%.*f", decimals, value);
  std::string s = buf;
  if (unit != UnitSystem::None) {
    s += " ";
    s += UnitAbbreviation(unit);
  }
  return s;
}

std::string CurveLengthReadout(const NurbsCurve& curve, UnitSystem model_unit, UnitSystem display_unit, int decimals) {
  const double length = curve.LengthToTolerance(1e-9);
  if (model_unit == UnitSystem::None || display_unit == UnitSystem::None) return FormatLength(length, UnitSystem::None, decimals);
  return FormatLength(length * UnitScaleFactor(model_unit, display_unit), display_unit, decimals);
}

}  // namespace dino8::kernel::ux
