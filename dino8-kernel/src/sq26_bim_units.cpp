#include "dino8/kernel/sq26_bim_units.h"

#include "dino8/kernel/sq24_bim_climate.h"

namespace dino8::kernel {
namespace {
enum Fam { kConductivity, kSpecificHeat, kFlow, kEfficacy };
struct UnitDef {
  const char* name;
  Fam fam;
  double factor;  // value in the base unit of the family = value * factor
};
constexpr double kFt = 0.3048;
constexpr double kIn = 0.0254;
constexpr double kBtu = 1055.05585262;
constexpr double kLb = 0.45359237;
constexpr double kDegF = 5.0 / 9.0;
constexpr double kGal = 0.003785411784;
const UnitDef kUnits[] = {
    {"W/m-K", kConductivity, 1.0},
    {"Btu/h-ft-F", kConductivity, kBtu / 3600.0 / kFt / kDegF},
    {"Btu-in/h-ft2-F", kConductivity, kBtu / 3600.0 * kIn / (kFt * kFt) / kDegF},
    {"J/kg-K", kSpecificHeat, 1.0},
    {"kJ/kg-K", kSpecificHeat, 1e3},
    {"Wh/kg-K", kSpecificHeat, 3600.0},
    {"Btu/lb-F", kSpecificHeat, kBtu / kLb / kDegF},
    {"m3/s", kFlow, 1.0},
    {"L/s", kFlow, 1e-3},
    {"L/min", kFlow, 1e-3 / 60.0},
    {"m3/h", kFlow, 1.0 / 3600.0},
    {"ft3/min", kFlow, kFt * kFt * kFt / 60.0},
    {"gal/min", kFlow, kGal / 60.0},
    {"lm/W", kEfficacy, 1.0},
    {"lm/kW", kEfficacy, 1e-3},
    {"lm/(Btu/h)", kEfficacy, 3600.0 / kBtu},
};
const UnitDef* Find(const std::string& name) {
  const UnitDef* found = nullptr;
  for (const UnitDef& u : kUnits) {
    if (name == u.name) found = &u;
  }
  return found;
}
constexpr double kProbe = 1.0;  // any finite value: conversions are only attempted to learn whether two units are compatible
// Whether ConvertUnit of the earlier families knows the unit.
bool KnownEarlier(const std::string& name) {
  double ignored{};
  return ConvertUnit(kProbe, name, name, ignored);
}
struct TypeDef {
  const char* name;
  const char* si;
  const char* ip;
};
const TypeDef kTypes[] = {
    {"Temperature", "C", "F"}, {"TemperatureDifference", "dC", "dF"}, {"Length", "m", "ft"}, {"Area", "m2", "ft2"}, {"Volume", "m3", "ft3"},
    {"Mass", "kg", "lb"}, {"Speed", "m/s", "mph"}, {"Energy", "kWh", "kBtu"}, {"Power", "W", "Btu/h"}, {"Irradiance", "W/m2", "Btu/h-ft2"},
    {"EnergyIntensity", "kWh/m2", "kBtu/ft2"}, {"Illuminance", "lux", "fc"}, {"Pressure", "Pa", "psi"}, {"UValue", "W/m2-K", "Btu/h-ft2-F"},
    {"Conductivity", "W/m-K", "Btu/h-ft-F"}, {"SpecificHeat", "J/kg-K", "Btu/lb-F"}, {"FlowRate", "m3/s", "ft3/min"}, {"Efficacy", "lm/W", "lm/W"},
};
}  // namespace

bool ConvertUnitExt(double value, const std::string& from, const std::string& to, double& out, std::string* error) {
  const UnitDef* a = Find(from);
  const UnitDef* b = Find(to);
  if (!a && !b) return ConvertUnit(value, from, to, out, error);
  if (!a || !b) {
    const std::string& other = a ? to : from;  // the unit that is not in the added table: known to ConvertUnit or not
    if (error) *error = KnownEarlier(other) ? "units of different kinds" : "unknown unit";
    return false;
  }
  if (a->fam != b->fam) {
    if (error) *error = "units of different kinds";
    return false;
  }
  out = value * a->factor / b->factor;
  return true;
}

bool DataTypeUnitsOf(const std::string& data_type, DataTypeUnits& out) {
  for (const TypeDef& t : kTypes) {
    if (data_type == t.name) {
      out.si = t.si;
      out.ip = t.ip;
      return true;
    }
  }
  return false;
}

bool ConvertCollectionToSystem(const std::vector<double>& values, const std::string& data_type, const std::string& from, bool to_ip, std::vector<double>& out, std::string* error) {
  DataTypeUnits u;
  if (!DataTypeUnitsOf(data_type, u)) {
    if (error) *error = "unknown data type";
    return false;
  }
  const std::string& target = to_ip ? u.ip : u.si;
  double family_probe{};  // the family of `from` must be the family of the data type: test it against the type's SI unit
  if (!ConvertUnitExt(kProbe, from, u.si, family_probe, error)) return false;
  std::vector<double> r(values.size());
  for (size_t i = 0; i < values.size(); ++i) ConvertUnitExt(values[i], from, target, r[i], error);
  out = r;
  return true;
}

}  // namespace dino8::kernel
