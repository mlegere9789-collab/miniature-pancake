#pragma once

#include <string>
#include <vector>

namespace dino8::kernel {

// SQ26 bim: the unit families that ConvertUnit (sq24_bim_climate.h) does not know, and the choice of the target unit from a data type for a
// whole collection of values. Every factor comes from an exact definition (ft = 0.3048 m, in = 0.0254 m, lb = 0.45359237 kg, US gallon
// = 3.785411784 L, International Table Btu = 1055.05585262 J, a temperature interval of 1 F = 5/9 K).
//
// Added unit families (name: unit list):
//   conductivity     W/m-K  Btu/h-ft-F  Btu-in/h-ft2-F
//   specific heat    J/kg-K  kJ/kg-K  Wh/kg-K  Btu/lb-F
//   flow rate        m3/s  L/s  L/min  m3/h  ft3/min  gal/min
//   efficacy         lm/W  lm/kW  lm/(Btu/h)
// Units of the families of ConvertUnit are accepted too (the call is forwarded). False with `error` for an unknown unit or units of two
// different families.
bool ConvertUnitExt(double value, const std::string& from, const std::string& to, double& out, std::string* error = nullptr);

struct DataTypeUnits {
  std::string si, ip;  // the SI and the inch-pound unit of the data type
};
// The data types: Temperature C F; TemperatureDifference dC dF; Length m ft; Area m2 ft2; Volume m3 ft3; Mass kg lb; Speed m/s mph;
// Energy kWh kBtu; Power W Btu/h; Irradiance W/m2 Btu/h-ft2; EnergyIntensity kWh/m2 kBtu/ft2; Illuminance lux fc; Pressure Pa psi;
// UValue W/m2-K Btu/h-ft2-F; Conductivity W/m-K Btu/h-ft-F; SpecificHeat J/kg-K Btu/lb-F; FlowRate m3/s ft3/min; Efficacy lm/W lm/W (the
// customary unit is the same in both systems). False for an unknown data type name (names are case sensitive).
bool DataTypeUnitsOf(const std::string& data_type, DataTypeUnits& out);

// Converts a whole collection from `from` to the SI unit (to_ip false) or the inch-pound unit (to_ip true) of the data type. False (out
// untouched, `error` set) for an unknown data type, or a `from` unit that does not belong to the data type's family.
bool ConvertCollectionToSystem(const std::vector<double>& values, const std::string& data_type, const std::string& from, bool to_ip, std::vector<double>& out, std::string* error = nullptr);

}  // namespace dino8::kernel
