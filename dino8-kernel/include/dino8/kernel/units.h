#pragma once

// Length unit systems and exact unit-to-unit scale factors, shared by the
// .3dm Model wrapper (file_io.h) and the IGES / STEP curve exchange
// (curve.h: SaveIges/LoadIges/SaveStep/LoadStep with a UnitSystem).

#include <string>
#include <vector>

namespace dino8::kernel {

// The length unit a Model's / exchange file's coordinates are measured in,
// kept independent of ON::LengthUnitSystem for the same reason Color/
// LinetypeSegment are kept independent of their own OpenNURBS counterparts.
enum class UnitSystem {
  Millimeters,
  Centimeters,
  Meters,
  Kilometers,
  Microns,
  Inches,
  Feet,
  Yards,
  Miles,
  None,
  // Added after None so the values of the first ten entries do not move.
  Angstroms,
  Nanometers,
  Decimeters,
  Dekameters,
  Hectometers,
  Megameters,
  Gigameters,
  Microinches,
  Mils,
  NauticalMiles,
  AstronomicalUnits,
  LightYears,
  Parsecs,
};

// Exact metres per one unit of `u` (units.cpp): international inch = 0.0254 m by definition; foot = 12 in, yard = 3 ft, mile = 5280 ft;
// nautical mile = 1852 m; astronomical unit = 149597870700 m (IAU 2012); light year = c x 365.25 d = 9460730472580800 m; parsec = 648000/pi
// astronomical units (IAU 2015). 0.0 for UnitSystem::None, which has no length.
double MetersPerUnit(UnitSystem u);

// Every unit that has a length (all but None) in declaration order.
const std::vector<UnitSystem>& AllLengthUnits();

// The English name of the unit in the plural ("Parsecs") and its abbreviation ("pc"; micron "um", microinch "uin"); both empty for an
// unknown value. UnitSystem::None is named "None" with an empty abbreviation.
const char* UnitName(UnitSystem u);
const char* UnitAbbreviation(UnitSystem u);

// Reads a unit from text: the plural or singular name in any letter case ("parsec", "Parsecs", "FEET", "foot"), or the abbreviation spelled
// exactly (case matters there: "mm" millimetre, "Mm" megametre, "m" metre). Leading and trailing blanks are ignored. False (and `out`
// untouched) for text that names no unit.
bool ParseUnit(const std::string& text, UnitSystem& out);

// The factor that converts a length measured in `from` into the same length
// measured in `to` (`from` metres-per-unit over `to` metres-per-unit). 0.0
// if either side is UnitSystem::None.
double UnitScaleFactor(UnitSystem from, UnitSystem to);

}  // namespace dino8::kernel
