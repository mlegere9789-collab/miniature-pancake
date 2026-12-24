#include "dino8/kernel/units.h"

#include <cctype>
#include <cmath>

namespace dino8::kernel {

namespace {

struct UnitRow {
  UnitSystem unit;
  const char* plural;
  const char* singular;
  const char* abbreviation;
};

// Declaration order of the enum (None excluded).
const UnitRow kRows[] = {
    {UnitSystem::Millimeters, "Millimeters", "Millimeter", "mm"},
    {UnitSystem::Centimeters, "Centimeters", "Centimeter", "cm"},
    {UnitSystem::Meters, "Meters", "Meter", "m"},
    {UnitSystem::Kilometers, "Kilometers", "Kilometer", "km"},
    {UnitSystem::Microns, "Microns", "Micron", "um"},
    {UnitSystem::Inches, "Inches", "Inch", "in"},
    {UnitSystem::Feet, "Feet", "Foot", "ft"},
    {UnitSystem::Yards, "Yards", "Yard", "yd"},
    {UnitSystem::Miles, "Miles", "Mile", "mi"},
    {UnitSystem::Angstroms, "Angstroms", "Angstrom", "\xC3\x85"},
    {UnitSystem::Nanometers, "Nanometers", "Nanometer", "nm"},
    {UnitSystem::Decimeters, "Decimeters", "Decimeter", "dm"},
    {UnitSystem::Dekameters, "Dekameters", "Dekameter", "dam"},
    {UnitSystem::Hectometers, "Hectometers", "Hectometer", "hm"},
    {UnitSystem::Megameters, "Megameters", "Megameter", "Mm"},
    {UnitSystem::Gigameters, "Gigameters", "Gigameter", "Gm"},
    {UnitSystem::Microinches, "Microinches", "Microinch", "uin"},
    {UnitSystem::Mils, "Mils", "Mil", "mil"},
    {UnitSystem::NauticalMiles, "Nautical miles", "Nautical mile", "nmi"},
    {UnitSystem::AstronomicalUnits, "Astronomical units", "Astronomical unit", "au"},
    {UnitSystem::LightYears, "Light years", "Light year", "ly"},
    {UnitSystem::Parsecs, "Parsecs", "Parsec", "pc"},
};

bool EqualNoCase(const std::string& a, const char* b) {
  size_t i = 0;
  for (; i < a.size() && b[i] != '\0'; ++i) {
    if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i]))) return false;
  }
  return i == a.size() && b[i] == '\0';
}

}  // namespace

double MetersPerUnit(UnitSystem u) {
  switch (u) {
    case UnitSystem::Millimeters: return 0.001;
    case UnitSystem::Centimeters: return 0.01;
    case UnitSystem::Meters: return 1.0;
    case UnitSystem::Kilometers: return 1000.0;
    case UnitSystem::Microns: return 1e-6;
    case UnitSystem::Inches: return 0.0254;
    case UnitSystem::Feet: return 0.3048;
    case UnitSystem::Yards: return 0.9144;
    case UnitSystem::Miles: return 1609.344;
    case UnitSystem::Angstroms: return 1e-10;
    case UnitSystem::Nanometers: return 1e-9;
    case UnitSystem::Decimeters: return 0.1;
    case UnitSystem::Dekameters: return 10.0;
    case UnitSystem::Hectometers: return 100.0;
    case UnitSystem::Megameters: return 1e6;
    case UnitSystem::Gigameters: return 1e9;
    case UnitSystem::Microinches: return 2.54e-8;
    case UnitSystem::Mils: return 2.54e-5;
    case UnitSystem::NauticalMiles: return 1852.0;
    case UnitSystem::AstronomicalUnits: return 149597870700.0;
    case UnitSystem::LightYears: return 299792458.0 * 365.25 * 86400.0;
    case UnitSystem::Parsecs: return 648000.0 / 3.14159265358979323846 * 149597870700.0;
    case UnitSystem::None: return 0.0;
  }
  return 0.0;
}

double UnitScaleFactor(UnitSystem from, UnitSystem to) {
  const double a = MetersPerUnit(from), b = MetersPerUnit(to);
  return (a > 0.0 && b > 0.0) ? a / b : 0.0;
}

const std::vector<UnitSystem>& AllLengthUnits() {
  static const std::vector<UnitSystem> all = [] {
    std::vector<UnitSystem> v;
    for (const UnitRow& r : kRows) v.push_back(r.unit);
    return v;
  }();
  return all;
}

const char* UnitName(UnitSystem u) {
  if (u == UnitSystem::None) return "None";
  for (const UnitRow& r : kRows) if (r.unit == u) return r.plural;
  return "";
}

const char* UnitAbbreviation(UnitSystem u) {
  for (const UnitRow& r : kRows) if (r.unit == u) return r.abbreviation;
  return "";
}

bool ParseUnit(const std::string& text, UnitSystem& out) {
  size_t b = 0, e = text.size();
  while (b < e && std::isspace(static_cast<unsigned char>(text[b]))) ++b;
  while (e > b && std::isspace(static_cast<unsigned char>(text[e - 1]))) --e;
  const std::string t = text.substr(b, e - b);
  if (t.empty()) return false;
  for (const UnitRow& r : kRows) {
    if (t == r.abbreviation || EqualNoCase(t, r.plural) || EqualNoCase(t, r.singular)) {
      out = r.unit;
      return true;
    }
  }
  // The micro sign spelling of "um" and "uin".
  if (t == "\xC2\xB5m") { out = UnitSystem::Microns; return true; }
  if (t == "\xC2\xB5in") { out = UnitSystem::Microinches; return true; }
  return false;
}

}  // namespace dino8::kernel
