// SQ26 bim: D8-GH-SPLITB-1603 (include/dino8/kernel/sq26_bim_units.h, src/sq26_bim_units.cpp).
// Row statement: "converting data-type units outside the supported table (conductivity, specific heat, flow, efficacy) and choosing the
// target unit from a data type for a whole data collection."
// Clauses: (1) conductivity units W/m-K, Btu/h-ft-F, Btu-in/h-ft2-F; (2) specific heat J/kg-K, kJ/kg-K, Wh/kg-K, Btu/lb-F; (3) flow rate
// m3/s, L/s, L/min, m3/h, ft3/min, gal/min; (4) efficacy lm/W, lm/kW, lm/(Btu/h); (5) units of two families are refused, an unknown unit is
// refused, earlier families still work through the same call; (6) the data type fixes the SI and the inch-pound target unit (table of 18
// types); (7) a whole collection is converted to the target of its type, from any unit of the family; (8) a source unit of another
// family, or an unknown data type, is refused with the output untouched.
// Oracle: exact rational arithmetic on the defining constants, worked in this comment (nothing taken from the code):
//   ft = 0.3048 m, in = 0.0254 m, lb = 0.45359237 kg, 1 F interval = 5/9 K, Btu(IT) = 1055.05585262 J, US gal = 3.785411784 L.
//   1 Btu/h-ft-F = (1055.05585262/3600) / (0.3048 x 5/9) = 1.7307346663713912 W/m-K (textbook 1.7307347); 1 Btu-in/h-ft2-F = 1/12 of it
//   = 0.1442278888642826. 1 Btu/lb-F = 1055.05585262 / (0.45359237 x 5/9) = 4186.8 J/kg-K exactly (the definition of the IT calorie
//   scale). 1 ft3/min = 0.3048^3/60 = 4.719474432e-4 m3/s; 1 gal/min = 3.785411784e-3/60 = 6.30901964e-5 m3/s. 1 lm/(Btu/h) = 3600/1055.05585262
//   = 3.4121416331279417 lm/W.
#include <cmath>
#include <string>
#include <vector>

#include "dino8/kernel/sq26_bim_units.h"
#include "test_registry.h"

namespace {
using namespace dino8::kernel;

bool Near(double a, double b, double rel = 1e-12) { return std::fabs(a - b) <= rel * std::fabs(b) + 1e-300; }

bool Conv(double v, const char* from, const char* to, double want, double rel = 1e-12) {
  double out = -999.0;
  return ConvertUnitExt(v, from, to, out, nullptr) && Near(out, want, rel);
}
bool Refused(const char* from, const char* to) {
  double out = -999.0;
  std::string err;
  return !ConvertUnitExt(1.0, from, to, out, &err) && out == -999.0 && !err.empty();
}
}  // namespace

D8_EXTRA_TEST(Sq26UnitsConductivityAndSpecificHeat) {
  d8test::Check(Conv(1.0, "Btu/h-ft-F", "W/m-K", 1.7307346663713912) && Conv(1.0, "W/m-K", "Btu/h-ft-F", 0.5777893165429981), "conductivity: 1 Btu/h-ft-F = 1.730735 W/m-K, both ways");
  d8test::Check(Conv(1.0, "Btu-in/h-ft2-F", "W/m-K", 0.1442278888642826) && Conv(12.0, "Btu-in/h-ft2-F", "Btu/h-ft-F", 1.0), "conductivity: 1 Btu-in/h-ft2-F = 0.1442279 W/m-K, 12 of them are 1 Btu/h-ft-F");
  d8test::Check(Conv(2.5, "W/m-K", "W/m-K", 2.5, 0.0), "conductivity: the same unit leaves the value alone");
  d8test::Check(Conv(1.0, "Btu/lb-F", "J/kg-K", 4186.8, 1e-12) && Conv(0.24, "Btu/lb-F", "J/kg-K", 1004.832, 1e-12), "specific heat: 1 Btu/lb-F = 4186.8 J/kg-K, 0.24 gives 1004.832");
  d8test::Check(Conv(4.186, "kJ/kg-K", "J/kg-K", 4186.0) && Conv(1.0, "Wh/kg-K", "J/kg-K", 3600.0) && Conv(4186.8, "J/kg-K", "Btu/lb-F", 1.0), "specific heat: kJ is 1000 J, Wh is 3600 J, and 4186.8 J/kg-K is 1 Btu/lb-F");
  double a = 0, b = 0;
  d8test::Check(ConvertUnitExt(37.0, "Btu/h-ft-F", "W/m-K", a) && ConvertUnitExt(a, "W/m-K", "Btu/h-ft-F", b) && Near(b, 37.0, 1e-12), "conductivity: a round trip returns the value");
  d8test::Check(Conv(-3.0, "Btu/h-ft-F", "W/m-K", -3 * 1.7307346663713912) && Conv(0.0, "Btu/h-ft-F", "W/m-K", 0.0, 0.0), "conductivity: linear through zero, negative values allowed");
  // refusals and the older families
  d8test::Check(Refused("W/m-K", "J/kg-K") && Refused("J/kg-K", "W/m-K") && Refused("Btu/h-ft-F", "Btu/lb-F"), "families do not mix: conductivity and specific heat are refused");
  d8test::Check(Refused("W/m-K", "W/m2-K") && Refused("W", "Btu/lb-F"), "an older family against an added one is refused as different kinds");
  d8test::Check(Refused("W/m-K", "parsec") && Refused("furlong", "J/kg-K") && Refused("furlong", "parsec"), "an unknown unit is refused");
  std::string e1, e2;
  double o = 0;
  ConvertUnitExt(1, "W/m-K", "W/m2-K", o, &e1);
  ConvertUnitExt(1, "W/m-K", "parsec", o, &e2);
  d8test::Check(e1 != e2 && !e1.empty() && !e2.empty(), "the two refusals carry different messages");
  d8test::Check(Conv(100.0, "C", "F", 212.0) && Conv(1.0, "ft", "m", 0.3048) && Conv(1.0, "psi", "Pa", 0.45359237 * 9.80665 / (0.0254 * 0.0254), 1e-12) && Conv(1.0, "Btu/h-ft2-F", "W/m2-K", 1055.05585262 / 3600.0 / (0.3048 * 0.3048) / (5.0 / 9.0)), "the earlier families still convert (temperature offset, length, pressure, U value)");
}

D8_EXTRA_TEST(Sq26UnitsFlowAndEfficacy) {
  d8test::Check(Conv(1.0, "ft3/min", "m3/s", 4.719474432e-4) && Conv(100.0, "ft3/min", "L/s", 47.19474432), "flow: 1 cfm = 4.719474432e-4 m3/s, 100 cfm = 47.1947 L/s");
  d8test::Check(Conv(1.0, "gal/min", "m3/s", 6.30901964e-5) && Conv(1.0, "gal/min", "L/min", 3.785411784), "flow: 1 gpm = 6.30901964e-5 m3/s = 3.785411784 L/min");
  d8test::Check(Conv(1.0, "L/s", "m3/s", 1e-3) && Conv(1.0, "m3/h", "m3/s", 1.0 / 3600.0) && Conv(60.0, "L/min", "L/s", 1.0) && Conv(3.6, "m3/h", "L/s", 1.0), "flow: L/s, m3/h (1/3600), L/min (60 per L/s), 3.6 m3/h = 1 L/s");
  d8test::Check(Conv(1.0, "m3/s", "gal/min", 15850.323141488905) && Conv(1.0, "m3/s", "ft3/min", 2118.8800032893166), "flow: 1 m3/s = 15850.32 gpm = 2118.88 cfm");
  d8test::Check(Conv(1.0, "lm/(Btu/h)", "lm/W", 3.4121416331279417) && Conv(100.0, "lm/W", "lm/kW", 100000.0) && Conv(1.0, "lm/W", "lm/(Btu/h)", 0.29307107017222223), "efficacy: 1 lm/(Btu/h) = 3.41214 lm/W, 100 lm/W = 100000 lm/kW");
  d8test::Check(Refused("ft3/min", "lm/W") && Refused("m3/s", "W/m-K") && Refused("lm/W", "lux") && Refused("gal/min", "gal"), "flow and efficacy do not mix with other families (not even gal/min and gal)");
  double out = 0;
  d8test::Check(ConvertUnitExt(0.0, "gal/min", "ft3/min", out) && out == 0.0 && ConvertUnitExt(-2.0, "L/s", "m3/s", out) && Near(out, -2e-3), "flow: zero stays zero, a negative flow is converted");
}

D8_EXTRA_TEST(Sq26UnitsDataTypeSelectsTheTarget) {
  // the table of the statement: type -> (SI unit, inch-pound unit)
  struct Row { const char* type; const char* si; const char* ip; };
  const Row table[] = {
      {"Temperature", "C", "F"}, {"TemperatureDifference", "dC", "dF"}, {"Length", "m", "ft"}, {"Area", "m2", "ft2"}, {"Volume", "m3", "ft3"},
      {"Mass", "kg", "lb"}, {"Speed", "m/s", "mph"}, {"Energy", "kWh", "kBtu"}, {"Power", "W", "Btu/h"}, {"Irradiance", "W/m2", "Btu/h-ft2"},
      {"EnergyIntensity", "kWh/m2", "kBtu/ft2"}, {"Illuminance", "lux", "fc"}, {"Pressure", "Pa", "psi"}, {"UValue", "W/m2-K", "Btu/h-ft2-F"},
      {"Conductivity", "W/m-K", "Btu/h-ft-F"}, {"SpecificHeat", "J/kg-K", "Btu/lb-F"}, {"FlowRate", "m3/s", "ft3/min"}, {"Efficacy", "lm/W", "lm/W"}};
  bool all = true;
  for (const Row& r : table) {
    DataTypeUnits u;
    all = all && DataTypeUnitsOf(r.type, u) && u.si == r.si && u.ip == r.ip;
  }
  d8test::Check(all, "data types: all 18 types name their SI and inch-pound units");
  DataTypeUnits u;
  d8test::Check(!DataTypeUnitsOf("conductivity", u) && !DataTypeUnitsOf("Colour", u) && !DataTypeUnitsOf("", u), "data types: names are case sensitive and unknown names are refused");

  std::vector<double> out;
  // conductivity: SI -> IP is the inverse factor 0.5777893165429981
  const std::vector<double> k = {0.1, 1.0, 1.7307346663713912, 0.0};
  d8test::Check(ConvertCollectionToSystem(k, "Conductivity", "W/m-K", true, out) && out.size() == 4 && Near(out[0], 0.05777893165429981) && Near(out[1], 0.5777893165429981) && Near(out[2], 1.0) && out[3] == 0.0, "collection: conductivity to inch-pound units");
  d8test::Check(ConvertCollectionToSystem({1.0, 0.5}, "Conductivity", "Btu/h-ft-F", false, out) && out.size() == 2 && Near(out[0], 1.7307346663713912) && Near(out[1], 0.8653673331856956), "collection: conductivity from Btu/h-ft-F to SI");
  d8test::Check(ConvertCollectionToSystem({12.0, 24.0}, "Conductivity", "Btu-in/h-ft2-F", true, out) && Near(out[0], 1.0) && Near(out[1], 2.0), "collection: a third conductivity unit goes to the type's inch-pound unit");
  d8test::Check(ConvertCollectionToSystem({0.24, 1.0}, "SpecificHeat", "Btu/lb-F", false, out) && Near(out[0], 1004.832) && Near(out[1], 4186.8), "collection: specific heat to J/kg-K");
  d8test::Check(ConvertCollectionToSystem({0.01, 0.02}, "FlowRate", "m3/s", true, out) && Near(out[0], 0.01 / 4.719474432e-4) && Near(out[1], 0.02 / 4.719474432e-4), "collection: flow rate to ft3/min");
  d8test::Check(ConvertCollectionToSystem({10.0, 20.0}, "FlowRate", "gal/min", false, out) && Near(out[0], 6.30901964e-4) && Near(out[1], 1.261803928e-3), "collection: flow rate from gal/min to m3/s");
  d8test::Check(ConvertCollectionToSystem({80.0, 120.0}, "Efficacy", "lm/kW", true, out) && Near(out[0], 0.08) && Near(out[1], 0.12), "collection: efficacy, whose customary unit is lm/W in both systems, ends in lm/W");
  d8test::Check(ConvertCollectionToSystem({0.0, 100.0, -40.0}, "Temperature", "C", true, out) && Near(out[0], 32.0) && Near(out[1], 212.0) && Near(out[2], -40.0), "collection: an older type, temperature, to F");
  d8test::Check(ConvertCollectionToSystem({273.15, 373.15}, "Temperature", "K", false, out) && std::fabs(out[0]) < 1e-12 && Near(out[1], 100.0), "collection: kelvin goes to the SI unit C of the type");
  d8test::Check(ConvertCollectionToSystem({5.0, 7.0}, "Length", "ft", true, out) && Near(out[0], 5.0) && Near(out[1], 7.0), "collection: values already in the target unit stay unchanged");
  d8test::Check(ConvertCollectionToSystem({}, "Pressure", "psi", false, out) && out.empty(), "collection: an empty collection converts to an empty one");
  // refusals leave the output alone
  out = {42.0};
  std::string err;
  d8test::Check(!ConvertCollectionToSystem({1.0}, "Conductivity", "J/kg-K", true, out, &err) && out.size() == 1 && out[0] == 42.0 && !err.empty(), "collection: a unit of another family is refused and the output is untouched");
  err.clear();
  d8test::Check(!ConvertCollectionToSystem({1.0}, "Colour", "W/m-K", true, out, &err) && out.size() == 1 && out[0] == 42.0 && !err.empty(), "collection: an unknown data type is refused");
  d8test::Check(!ConvertCollectionToSystem({}, "FlowRate", "W", false, out) && out.size() == 1, "collection: even an empty collection is refused for a unit of the wrong family");
  d8test::Check(!ConvertCollectionToSystem({1.0}, "Efficacy", "furlong", false, out) && out[0] == 42.0, "collection: an unknown unit is refused");
}
