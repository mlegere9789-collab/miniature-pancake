#pragma once

// Length readouts as text (namespace dino8::kernel::ux): a length in some unit written as fixed-point text with its unit abbreviation, and the
// readout of the length of an edge or curve.

#include <string>

#include "dino8/kernel/curve.h"
#include "dino8/kernel/units.h"

namespace dino8::kernel::ux {

// `value` (already measured in `unit`) as fixed-point text with `decimals` digits after the point (0 to 12; a smaller count is taken as 0, a larger as
// 12), then a blank and the abbreviation of the unit: FormatLength(1.5, UnitSystem::Feet, 2) = "1.50 ft". With UnitSystem::None only the number is
// written. The number is rounded to the nearest digit; a negative value keeps its sign.
std::string FormatLength(double value, UnitSystem unit, int decimals);

// The length of a curve (an edge is a straight curve) as text. The length is measured in `model_unit`, converted to `display_unit` by the exact ratio of
// the unit definitions (units.h) and written with FormatLength. If either unit is UnitSystem::None no conversion is possible: the number is the length in
// model units and no unit text is added.
std::string CurveLengthReadout(const NurbsCurve& curve, UnitSystem model_unit, UnitSystem display_unit, int decimals);

}  // namespace dino8::kernel::ux
